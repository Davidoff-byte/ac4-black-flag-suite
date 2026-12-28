// AC4LivingCaribbean - CORE-V3 feature module: Wanted: Live Manhunt (O2).
// Pure director logic driven by the copied FeatureWorldView (P4 notoriety sample, snapshot
// soldiers, player HP/pos) and queued health records. Heat/tier/decay/cooldown, conscript hunter
// dispatch (default; clone optional via the existing worker spawn route), status/resolution.
// CORE-V3B: heat source `Manhunt_HeatSource=observer_hp` (default) raises heat from queued
// non-player health-setter observer records (life_before -> life_after drop) instead of the
// failed P4 world_state notoriety fields; `notoriety` keeps the old delta path.
// CORE-V3E: resolution applies the heat reduction first, emits `manhunt_resolution` (heat_before/
// heat_after as %.3f of state before/after, tier_after = MhCalcTier(heat_after)) followed by
// `manhunt_heat_update` reason kill|death|timeout carrying the same heat/tier, and the dispatch
// block is skipped on any tick where a resolution occurred (no same-tick re-dispatch with stale
// tier/residual heat).
// No engine writes, no forced-combat manager calls, no stat/economy edits.
#include "features.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

namespace {

const int kMhMaxSlots = 8;
const int kMhKillHeatDrop = 10;
const int kMhSurviveHeatDrop = 5;
const int kMhMaxPendingHp = 256;

// CORE-V3B observer_hp heat source: health-setter records queued between 1 Hz ticks.
struct MhPendingHpRec {
    uint32_t self_ptr;
    int life_before;
    int life_after;
};

struct MhHunterRT {
    bool used;
    char hunter_id[FEAT_STR_LONG];
    char source[32];
    char pool[16];        // CORE-V3D: soldier | bound_npc | clone (runtime only)
    uint32_t entity_ptr;
    uint32_t health_ptr;
    int kind;
    int role;
    int64_t spawnedMs;
    int64_t lastSeenMs;
    char spawned_utc[FEAT_STR_LONG];
    char last_seen_utc[FEAT_STR_LONG];
    float pos[3];
    float distance_m;
    int hp_last;
    int hp_max;
    bool hpKnown;
    int hp_drop_count;
    int player_hp_drop_count;
    int hp_drop_delta;
    int player_hp_drop_delta;
    bool killed;
    int missing_ticks;
    bool engaging;
};

MhHunterRT g_mh[kMhMaxSlots];
MhPendingHpRec g_mhPendingHp[kMhMaxPendingHp];
int g_mhPendingHpCount = 0;
bool g_mhPlayerDeathPending = false;
bool g_mhPlayerHpDropPending = false;
int g_mhLastPlayerHp = 0;
bool g_mhLastPlayerHpValid = false;
int64_t g_mhLastTickMs = 0;
int64_t g_mhLastDispatchSkipMs = 0;
char g_mhSource[32] = "conscript";

int MhCalcTier(double heat)
{
    if (heat <= 0.0) return 0;
    if (heat < (double)g_cfg.manhuntTier2Heat) return 1;
    if (heat < (double)g_cfg.manhuntTier3Heat) return 2;
    return 3;
}

int MhMaxActive(int tier)
{
    if (tier <= 1) return g_cfg.manhuntMaxActiveTier1;
    if (tier == 2) return g_cfg.manhuntMaxActiveTier2;
    return g_cfg.manhuntMaxActiveTier3;
}

float MhDist3(const float a[3], const float b[3])
{
    const float dx = a[0] - b[0];
    const float dy = a[1] - b[1];
    const float dz = a[2] - b[2];
    return sqrtf(dx * dx + dy * dy + dz * dz);
}

void MhEmitHeatUpdate(const char* reason, int ns, long long delta, const FeatureState* fs,
                      double decayMult, const char* terrId)
{
    if (!fs) return;
    const FeatureManhuntState& st = fs->manhunt;
    char terrE[300];
    JsonEscape(terrId ? terrId : "", terrE, sizeof(terrE));
    char fields[1024];
    _snprintf_s(fields, sizeof(fields), _TRUNCATE,
                "\"reason\":\"%s\",\"notoriety_sig\":%d,\"notoriety_delta\":%lld,\"heat\":%.3f,"
                "\"tier\":%d,\"offense_count\":%d,\"decay_mult\":%.3f,\"empire_territory\":\"%s\"",
                reason, ns, delta, st.heat, st.tier, st.offense_count, decayMult, terrE);
    const char* check = (strcmp(reason, "notoriety_delta") == 0) ? "O2-1" : "O2-3";
    Feature_EmitEvent("O2", check, "manhunt_heat_update", "info", fields);
    Log_Plain("[Manhunt] heat_update reason=%s heat=%.2f tier=%d offenses=%d decay_mult=%.2f",
              reason, st.heat, st.tier, st.offense_count, decayMult);
}

// CORE-V3B: observer_hp heat_update keeps every existing field/type and adds the health-record
// fields (source, life_before/after, hp_delta, health_this, bound_entity/entity_ptr).
void MhEmitHeatUpdateHp(const char* reason, int ns, long long delta, const FeatureState* fs,
                        double decayMult, const char* terrId, const MhPendingHpRec& pr,
                        uint32_t boundEntity)
{
    if (!fs) return;
    const FeatureManhuntState& st = fs->manhunt;
    char terrE[300];
    JsonEscape(terrId ? terrId : "", terrE, sizeof(terrE));
    const int hpDelta = pr.life_before - pr.life_after;
    char fields[1024];
    _snprintf_s(fields, sizeof(fields), _TRUNCATE,
                "\"reason\":\"%s\",\"source\":\"observer_hp\",\"notoriety_sig\":%d,"
                "\"notoriety_delta\":%lld,\"life_before\":%d,\"life_after\":%d,\"hp_delta\":%d,"
                "\"health_this\":\"0x%08X\",\"bound_entity\":\"0x%08X\",\"entity_ptr\":\"0x%08X\","
                "\"heat\":%.3f,\"tier\":%d,\"offense_count\":%d,\"decay_mult\":%.3f,"
                "\"empire_territory\":\"%s\"",
                reason, ns, delta, pr.life_before, pr.life_after, hpDelta,
                (unsigned)pr.self_ptr, (unsigned)boundEntity, (unsigned)boundEntity,
                st.heat, st.tier, st.offense_count, decayMult, terrE);
    Feature_EmitEvent("O2", "O2-1", "manhunt_heat_update", "info", fields);
    Log_Plain("[Manhunt] heat_update reason=%s source=observer_hp hp=%d->%d delta=%d health=0x%08X "
              "entity=0x%08X heat=%.2f tier=%d offenses=%d",
              reason, pr.life_before, pr.life_after, hpDelta, (unsigned)pr.self_ptr,
              (unsigned)boundEntity, st.heat, st.tier, st.offense_count);
}

uint32_t MhLookupBoundEntity(const FeatureWorldView* wv, uint32_t healthPtr)
{
    if (!wv || !healthPtr) return 0;
    for (int s = 0; s < wv->soldier_count && s < FEATURE_MAX_SOLDIERS; ++s) {
        if (wv->soldiers[s].health_ptr == healthPtr && wv->soldiers[s].entity_ptr != 0)
            return wv->soldiers[s].entity_ptr;
    }
    // CORE-V3D: bound NPC candidates (health-resolvable kind:2/other entities) are tracked too.
    for (int n = 0; n < wv->npc_count && n < FEATURE_MAX_NPCS; ++n) {
        if (wv->npcs[n].health_ptr == healthPtr && wv->npcs[n].entity_ptr != 0)
            return wv->npcs[n].entity_ptr;
    }
    return 0;
}

bool MhObserverHpSource()
{
    return strcmp(g_cfg.manhuntHeatSource, "notoriety") != 0;
}

void MhEmitHunterStatus(const MhHunterRT& h, const FeatureWorldView* wv, int playerDropTick)
{
    char idE[300];
    JsonEscape(h.hunter_id, idE, sizeof(idE));
    char playerHp[32];
    if (wv && wv->player_hp_valid) _snprintf_s(playerHp, sizeof(playerHp), _TRUNCATE, "%d", wv->player_hp);
    else strcpy_s(playerHp, sizeof(playerHp), "null");
    char fields[1024];
    _snprintf_s(fields, sizeof(fields), _TRUNCATE,
                "\"hunter_id\":\"%s\",\"entity_ptr\":\"0x%08X\",\"state\":\"%s\",\"hp\":%d,"
                "\"hp_max\":%d,\"distance_m\":%.3f,\"player_hp\":%s,\"hp_drop_delta\":%d,"
                "\"player_hp_drop_delta\":%d,\"pool\":\"%s\"",
                idE, (unsigned)h.entity_ptr, h.engaging ? "engaging" : "stalking", h.hp_last,
                h.hp_max, (double)h.distance_m, playerHp, h.hp_drop_delta, playerDropTick,
                h.pool[0] ? h.pool : "soldier");
    Feature_EmitEvent("O2", "O2-2", "manhunt_hunter_status", "info", fields);
    Log_Plain("[Manhunt] hunter_status id=%s state=%s hp=%d hp_max=%d dist=%.2f hp_drop=%d player_drop=%d pool=%s",
              h.hunter_id, h.engaging ? "engaging" : "stalking", h.hp_last, h.hp_max,
              (double)h.distance_m, h.hp_drop_delta, playerDropTick, h.pool[0] ? h.pool : "soldier");
}

// CORE-V3E: heatBefore/heatAfter are emitted as %.3f of the real state values (no int truncation;
// previously (int) casts printed 5.290/0.290 as 5.000/0.000 while tier_after came from 0.290).
void MhEmitResolution(const char* result, const char* hunterId, const char* source,
                      const FeatureManhuntState& st, double heatBefore, double heatAfter,
                      int tierBefore, int tierAfter, int cooldownSec, int64_t nowMs)
{
    char resE[128], idE[300], srcE[128];
    JsonEscape(result, resE, sizeof(resE));
    JsonEscape(hunterId ? hunterId : "", idE, sizeof(idE));
    JsonEscape(source ? source : "", srcE, sizeof(srcE));
    char iso[FEAT_STR_LONG];
    Feature_FormatUtcMs(nowMs, iso);
    char fields[1024];
    _snprintf_s(fields, sizeof(fields), _TRUNCATE,
                "\"result\":\"%s\",\"hunter_id\":\"%s\",\"source\":\"%s\","
                "\"heat_before\":%.3f,\"heat_after\":%.3f,\"tier_before\":%d,\"tier_after\":%d,"
                "\"cooldown_seconds\":%d,\"spawn_count\":%d,\"kill_count\":%d,"
                "\"player_death_count\":%d,\"survived_count\":%d,\"last_result_utc\":\"%s\"",
                resE, idE, srcE, heatBefore, heatAfter, tierBefore, tierAfter,
                cooldownSec, st.spawn_count, st.kill_count, st.player_death_count,
                st.survived_count, iso);
    Feature_EmitEvent("O2", "O2-2", "manhunt_resolution", "info", fields);
    Log_Plain("[Manhunt] resolution result=%s id=%s heat=%.2f->%.2f tier=%d->%d cooldown=%d",
              result, hunterId ? hunterId : "", (double)heatBefore, (double)heatAfter,
              tierBefore, tierAfter, cooldownSec);
}

void MhFreeSlot(int idx)
{
    if (idx >= 0 && idx < kMhMaxSlots) ZeroMemory(&g_mh[idx], sizeof(g_mh[idx]));
}

int MhActiveCount()
{
    int n = 0;
    for (int i = 0; i < kMhMaxSlots; ++i) if (g_mh[i].used) ++n;
    return n;
}

bool MhEntityTracked(uint32_t entityPtr, uint32_t healthPtr)
{
    for (int i = 0; i < kMhMaxSlots; ++i) {
        if (!g_mh[i].used) continue;
        if (entityPtr && g_mh[i].entity_ptr == entityPtr) return true;
        if (healthPtr && g_mh[i].health_ptr == healthPtr) return true;
    }
    return false;
}

void MhMirrorState(FeatureManhuntState* st)
{
    if (!st) return;
    int pick = -1;
    for (int i = 0; i < kMhMaxSlots; ++i) {
        if (g_mh[i].used) { pick = i; break; }
    }
    if (pick < 0) {
        st->has_active_hunter = 0;
        ZeroMemory(&st->active_hunter, sizeof(st->active_hunter));
        return;
    }
    const MhHunterRT& h = g_mh[pick];
    FeatureActiveHunter& a = st->active_hunter;
    st->has_active_hunter = 1;
    ZeroMemory(&a, sizeof(a));
    Feature_StrCopy(a.hunter_id, sizeof(a.hunter_id), h.hunter_id);
    Feature_StrCopy(a.source, sizeof(a.source), h.source);
    a.entity_ptr = h.entity_ptr;
    a.kind = h.kind;
    a.role = h.role;
    a.health_ptr = h.health_ptr;
    a.hp_last = h.hp_last;
    a.hp_max = h.hp_max;
    Feature_StrCopy(a.state, sizeof(a.state), h.engaging ? "engaging" : "stalking");
    Feature_StrCopy(a.spawned_utc, sizeof(a.spawned_utc), h.spawned_utc);
    Feature_StrCopy(a.last_seen_utc, sizeof(a.last_seen_utc), h.last_seen_utc);
    a.pos[0] = h.pos[0];
    a.pos[1] = h.pos[1];
    a.pos[2] = h.pos[2];
    a.distance_m = h.distance_m;
    a.hp_drop_count = h.hp_drop_count;
    a.player_hp_drop_count = h.player_hp_drop_count;
}

// CORE-V3E: apply a resolution heat reduction clamped to [0,100]; a residual below 0.0005 collapses
// to 0 so the %.3f journal heat and MhCalcTier(journal heat) always agree (0.000 -> tier 0).
double MhApplyHeatDelta(double heat, double delta)
{
    heat += delta;
    if (heat < 0.0005) heat = 0.0;
    if (heat > 100.0) heat = 100.0;
    return heat;
}

void MhResolveOne(int idx, const char* result, int64_t nowMs, const FeatureWorldView* wv,
                  FeatureState* fs, double decayMult, int notorietySig)
{
    if (idx < 0 || idx >= kMhMaxSlots || !g_mh[idx].used || !fs) return;
    MhHunterRT h = g_mh[idx];
    FeatureManhuntState& st = fs->manhunt;
    char iso[FEAT_STR_LONG];
    Feature_FormatUtcMs(nowMs, iso);
    const double heatBefore = st.heat;
    const int tierBefore = MhCalcTier(heatBefore);
    int cooldownSec = 0;
    const bool isKill = (strcmp(result, "killed_by_player") == 0);
    const bool isDeath = (strcmp(result, "player_died") == 0);
    if (isKill) {
        st.kill_count += 1;
        st.heat = MhApplyHeatDelta(st.heat, -(double)kMhKillHeatDrop);
        cooldownSec = g_cfg.manhuntCooldownSeconds;
        if (cooldownSec > 0) {
            Feature_FormatUtcMs(nowMs + (int64_t)cooldownSec * 1000LL, st.cooldown_until_utc);
            Feature_StrCopy(st.next_spawn_utc, sizeof(st.next_spawn_utc), st.cooldown_until_utc);
        }
        FeatureEvent ev;
        ZeroMemory(&ev, sizeof(ev));
        ev.kind = FEV_HUNTER_KILLED;
        Feature_StrCopy(ev.id, sizeof(ev.id), h.hunter_id);
        Feature_StrCopy(ev.source, sizeof(ev.source), h.source);
        Feature_StrCopy(ev.result, sizeof(ev.result), result);
        ev.heat = (int)st.heat;
        Feature_QueueEvent(ev);
    } else if (isDeath) {
        st.player_death_count += 1;
        cooldownSec = g_cfg.manhuntCooldownSeconds;
        if (cooldownSec > 0) {
            Feature_FormatUtcMs(nowMs + (int64_t)cooldownSec * 1000LL, st.cooldown_until_utc);
            Feature_StrCopy(st.next_spawn_utc, sizeof(st.next_spawn_utc), st.cooldown_until_utc);
        }
    } else {
        st.survived_count += 1;
        st.heat = MhApplyHeatDelta(st.heat, -(double)kMhSurviveHeatDrop);
    }
    st.tier = MhCalcTier(st.heat);
    Feature_StrCopy(st.last_result, sizeof(st.last_result), result);
    Feature_StrCopy(st.last_result_utc, sizeof(st.last_result_utc), iso);

    // Resolution event (hunter source/id) for Nemesis promotion + Empire bookkeeping.
    if (!isKill) {
        FeatureEvent ev;
        ZeroMemory(&ev, sizeof(ev));
        ev.kind = FEV_HUNTER_RESOLVED;
        Feature_StrCopy(ev.id, sizeof(ev.id), h.hunter_id);
        Feature_StrCopy(ev.source, sizeof(ev.source), h.source);
        Feature_StrCopy(ev.result, sizeof(ev.result), result);
        Feature_QueueEvent(ev);
    }

    // CORE-V3E: resolution first, then the heat_update carrying the same post-reduction heat
    // (resolution.heat_after == heat_update.heat, resolution.tier_after == heat_update.tier ==
    // MhCalcTier(heat_after)); resolution.heat_before is the pre-reduction heat of this tick.
    MhEmitResolution(result, h.hunter_id, h.source, st, heatBefore, st.heat,
                     tierBefore, st.tier, cooldownSec, nowMs);
    const char* reasonStr = isKill ? "kill" : (isDeath ? "death" : "timeout");
    MhEmitHeatUpdate(reasonStr, notorietySig, 0, fs, decayMult, nullptr);

    char code[192], text[192];
    if (isKill) {
        _snprintf_s(text, sizeof(text), _TRUNCATE, "WANTED: Hunter eliminated");
        _snprintf_s(code, sizeof(code), _TRUNCATE, "resolution_killed_%s", h.hunter_id);
    } else if (isDeath) {
        _snprintf_s(text, sizeof(text), _TRUNCATE, "WANTED: You were killed - hunters pull back");
        _snprintf_s(code, sizeof(code), _TRUNCATE, "resolution_death_%s", h.hunter_id);
    } else {
        _snprintf_s(text, sizeof(text), _TRUNCATE, "WANTED: Hunter lost contact");
        _snprintf_s(code, sizeof(code), _TRUNCATE, "resolution_%s_%s", result, h.hunter_id);
    }
    Feature_Notify("manhunt", "O2-2", code, text, 0xFFC83Cu, g_cfg.featureNoticeDurationMs);

    if (strcmp(h.source, "clone") == 0) {
        Probe_FeatureDespawnClone("manhunt_resolved", wv && wv->active, wv ? wv->world_ptr : 0);
    }
    MhFreeSlot(idx);
    (void)decayMult;
}

void MhDispatchHunter(int slot, const char* source, const char* templateName, const char* pool,
                      uint32_t entityPtr, uint32_t healthPtr, int kind, int role, const float pos[3],
                      float distance, int64_t nowMs, FeatureState* fs)
{
    if (slot < 0 || slot >= kMhMaxSlots || !fs) return;
    FeatureManhuntState& st = fs->manhunt;
    MhHunterRT& h = g_mh[slot];
    ZeroMemory(&h, sizeof(h));
    h.used = true;
    st.spawn_count += 1;
    _snprintf_s(h.hunter_id, sizeof(h.hunter_id), _TRUNCATE, "mh-%04d", st.spawn_count);
    Feature_StrCopy(h.source, sizeof(h.source), source ? source : "conscript");
    Feature_StrCopy(h.pool, sizeof(h.pool), pool ? pool : "soldier");
    h.entity_ptr = entityPtr;
    h.health_ptr = healthPtr;
    h.kind = kind;
    h.role = role;
    h.spawnedMs = nowMs;
    h.lastSeenMs = nowMs;
    Feature_FormatUtcMs(nowMs, h.spawned_utc);
    Feature_StrCopy(h.last_seen_utc, sizeof(h.last_seen_utc), h.spawned_utc);
    h.pos[0] = pos ? pos[0] : 0.0f;
    h.pos[1] = pos ? pos[1] : 0.0f;
    h.pos[2] = pos ? pos[2] : 0.0f;
    h.distance_m = distance;
    h.hp_last = 0;
    h.hp_max = 0;
    h.hpKnown = false;
    h.killed = false;
    h.engaging = false;

    char idE[300], srcE[128], tplE[128], poolE[64];
    JsonEscape(h.hunter_id, idE, sizeof(idE));
    JsonEscape(h.source, srcE, sizeof(srcE));
    JsonEscape(templateName ? templateName : "world_soldier", tplE, sizeof(tplE));
    JsonEscape(h.pool, poolE, sizeof(poolE));
    const int activeCount = MhActiveCount();
    char fields[1280];
    _snprintf_s(fields, sizeof(fields), _TRUNCATE,
                "\"hunter_id\":\"%s\",\"source\":\"%s\",\"entity_ptr\":\"0x%08X\",\"kind\":%d,"
                "\"role\":%d,\"health_ptr\":\"0x%08X\",\"distance_m\":%.3f,"
                "\"pos\":[%.3f,%.3f,%.3f],\"heat\":%.3f,\"tier\":%d,\"active_count\":%d,"
                "\"template\":\"%s\",\"pool\":\"%s\",\"reason\":\"tier_dispatch\"",
                idE, srcE, (unsigned)entityPtr, kind, role, (unsigned)healthPtr, (double)distance,
                (double)h.pos[0], (double)h.pos[1], (double)h.pos[2], st.heat, st.tier,
                activeCount, tplE, poolE);
    Feature_EmitEvent("O2", "O2-1", "manhunt_dispatch", "info", fields);
    char text[192], code[192];
    _snprintf_s(text, sizeof(text), _TRUNCATE, "WANTED: Hunter dispatched (Tier %d)", st.tier);
    _snprintf_s(code, sizeof(code), _TRUNCATE, "dispatch_%s", h.hunter_id);
    Feature_Notify("manhunt", "O2-4", code, text, 0xFFC83Cu, g_cfg.featureNoticeDurationMs);
    Log_Plain("[Manhunt] dispatch id=%s source=%s pool=%s template=%s tier=%d heat=%.2f active=%d dist=%.2f entity=0x%08X",
              h.hunter_id, h.source, h.pool, templateName ? templateName : "world_soldier", st.tier,
              st.heat, activeCount, (double)distance, (unsigned)entityPtr);
}

}  // namespace

void Manhunt_ResetRuntime()
{
    ZeroMemory(g_mh, sizeof(g_mh));
    ZeroMemory(g_mhPendingHp, sizeof(g_mhPendingHp));
    g_mhPendingHpCount = 0;
    g_mhPlayerDeathPending = false;
    g_mhPlayerHpDropPending = false;
    g_mhLastPlayerHp = 0;
    g_mhLastPlayerHpValid = false;
    g_mhLastTickMs = 0;
    g_mhLastDispatchSkipMs = 0;
}

void Manhunt_Init(FeatureState* fs, bool hadValidFile, const char* effectiveSource)
{
    Manhunt_ResetRuntime();
    Feature_StrCopy(g_mhSource, sizeof(g_mhSource),
                    (effectiveSource && effectiveSource[0]) ? effectiveSource : "conscript");
    if (!fs) return;
    FeatureManhuntState& st = fs->manhunt;
    if (st.version <= 0) st.version = 1;
    if (st.last_result[0] == 0) Feature_StrCopy(st.last_result, sizeof(st.last_result), "none");
    if (st.heat < 0.0) st.heat = 0.0;
    if (st.heat > 100.0) st.heat = 100.0;
    // Session-local active hunter pointers are never restored (FEATURE-DESIGN section 3).
    st.has_active_hunter = 0;
    ZeroMemory(&st.active_hunter, sizeof(st.active_hunter));
    st.tier = MhCalcTier(st.heat);
    if (hadValidFile) {
        const int64_t nowMs = Feature_NowUtcMs();
        int64_t cdMs = 0;
        int cdSec = 0;
        if (Feature_ParseUtcMs(st.cooldown_until_utc, &cdMs) && cdMs > nowMs)
            cdSec = (int)((cdMs - nowMs) / 1000LL);
        char heatStr[32], cooldownEsc[300];
        _snprintf_s(heatStr, sizeof(heatStr), _TRUNCATE, "%.3f", st.heat);
        JsonEscape(st.cooldown_until_utc, cooldownEsc, sizeof(cooldownEsc));
        char fields[768];
        _snprintf_s(fields, sizeof(fields), _TRUNCATE,
                    "\"heat\":%s,\"tier\":%d,\"offense_count\":%d,\"cooldown\":%d,"
                    "\"cooldown_until_utc\":\"%s\",\"notoriety_last\":%d",
                    heatStr, st.tier, st.offense_count, cdSec, cooldownEsc, st.notoriety_last);
        Feature_EmitEvent("O2", "O2-5", "manhunt_restore", "info", fields);
        Log_Plain("[Manhunt] restore heat=%.2f tier=%d offenses=%d cooldown_s=%d",
                  st.heat, st.tier, st.offense_count, cdSec);
    }
    Feature_MarkPanelDirty();
}

void Manhunt_OnWorldLeave(FeatureState* fs)
{
    if (!fs) return;
    FeatureManhuntState& st = fs->manhunt;
    const int64_t nowMs = Feature_NowUtcMs();
    char iso[FEAT_STR_LONG];
    Feature_FormatUtcMs(nowMs, iso);
    bool any = false;
    for (int i = 0; i < kMhMaxSlots; ++i) {
        if (!g_mh[i].used) continue;
        MhHunterRT h = g_mh[i];
        const double heatBefore = st.heat;
        const int tierBefore = MhCalcTier(heatBefore);
        st.survived_count += 1;
        st.heat = MhApplyHeatDelta(st.heat, -(double)kMhSurviveHeatDrop);
        st.tier = MhCalcTier(st.heat);
        Feature_StrCopy(st.last_result, sizeof(st.last_result), "lost");
        Feature_StrCopy(st.last_result_utc, sizeof(st.last_result_utc), iso);
        FeatureEvent ev;
        ZeroMemory(&ev, sizeof(ev));
        ev.kind = FEV_HUNTER_RESOLVED;
        Feature_StrCopy(ev.id, sizeof(ev.id), h.hunter_id);
        Feature_StrCopy(ev.source, sizeof(ev.source), h.source);
        Feature_StrCopy(ev.result, sizeof(ev.result), "lost");
        Feature_QueueEvent(ev);
        // CORE-V3E: same order/values as MhResolveOne (resolution then heat_update, %.3f state).
        MhEmitResolution("lost", h.hunter_id, h.source, st, heatBefore, st.heat,
                         tierBefore, st.tier, 0, nowMs);
        MhEmitHeatUpdate("timeout", st.notoriety_last, 0, fs, 1.0, nullptr);
        char code[192];
        _snprintf_s(code, sizeof(code), _TRUNCATE, "resolution_lost_%s", h.hunter_id);
        Feature_Notify("manhunt", "O2-2", code, "WANTED: Hunter lost (world change)",
                       0xFFC83Cu, g_cfg.featureNoticeDurationMs);
        MhFreeSlot(i);
        any = true;
    }
    st.has_active_hunter = 0;
    ZeroMemory(&st.active_hunter, sizeof(st.active_hunter));
    g_mhPendingHpCount = 0;
    g_mhPlayerDeathPending = false;
    g_mhPlayerHpDropPending = false;
    g_mhLastPlayerHpValid = false;
    g_mhLastTickMs = 0;
    if (any) {
        Feature_MarkDirty();
        Feature_MarkPanelDirty();
    }
}

void Manhunt_OnHealthRecord(const FeatureHealthRecord& rec)
{
    if (rec.cand == CAND_HEALTH_SETTER) {
        // CORE-V3B observer_hp: any non-player health-setter record with a numeric life drop
        // queues heat for the next tick. The hook ring is seq-drained, so duplicates should not
        // occur; still collapse only an immediately repeated identical (self, before, after)
        // record (never distinct drops from the same or another health service).
        if (MhObserverHpSource() && rec.ok_before && rec.ok_after &&
            rec.life_after < rec.life_before) {
            const bool dup = (g_mhPendingHpCount > 0 &&
                              g_mhPendingHp[g_mhPendingHpCount - 1].self_ptr == rec.self_ptr &&
                              g_mhPendingHp[g_mhPendingHpCount - 1].life_before == rec.life_before &&
                              g_mhPendingHp[g_mhPendingHpCount - 1].life_after == rec.life_after);
            if (!dup) {
                if (g_mhPendingHpCount >= kMhMaxPendingHp) {
                    memmove(&g_mhPendingHp[0], &g_mhPendingHp[1],
                            (size_t)(kMhMaxPendingHp - 1) * sizeof(g_mhPendingHp[0]));
                    g_mhPendingHpCount = kMhMaxPendingHp - 1;
                }
                MhPendingHpRec& pr = g_mhPendingHp[g_mhPendingHpCount++];
                pr.self_ptr = rec.self_ptr;
                pr.life_before = rec.life_before;
                pr.life_after = rec.life_after;
            }
        }
        for (int i = 0; i < kMhMaxSlots; ++i) {
            if (!g_mh[i].used) continue;
            if (rec.self_ptr != g_mh[i].health_ptr) continue;
            if (rec.ok_after) {
                if (g_mh[i].hpKnown && rec.life_after < g_mh[i].hp_last) {
                    g_mh[i].hp_drop_count += 1;
                    g_mh[i].hp_drop_delta += g_mh[i].hp_last - rec.life_after;
                }
                g_mh[i].hp_last = rec.life_after;
                g_mh[i].hpKnown = true;
                if (rec.ok_max && rec.max_life > 0) g_mh[i].hp_max = rec.max_life;
                if (rec.life_after <= 0) g_mh[i].killed = true;
            }
        }
    } else if (rec.cand == CAND_PLAYER_HEALTH_SETTER) {
        if (rec.ok_after && rec.life_after <= 0) g_mhPlayerDeathPending = true;
        if (rec.ok_before && rec.ok_after && rec.life_after < rec.life_before)
            g_mhPlayerHpDropPending = true;
    }
}

void Manhunt_Tick(int64_t nowMs, const FeatureWorldView* wv, FeatureState* fs)
{
    if (!wv || !fs) return;
    FeatureManhuntState& st = fs->manhunt;
    if (st.version <= 0) st.version = 1;
    if (st.last_result[0] == 0) Feature_StrCopy(st.last_result, sizeof(st.last_result), "none");
    if (st.tier < 0 || st.tier > 3) st.tier = MhCalcTier(st.heat);
    bool dirty = false;
    bool resolvedThisTick = false;  // CORE-V3E: no dispatch on a tick where a hunter resolved
    const int oldTier = st.tier;

    const bool empEn = Feature_IsEnabled("empire");
    double decayMult = 1.0;
    char terrId[FEAT_STR_LONG] = "";
    if (empEn) {
        decayMult = Empire_HeatDecayMult(fs);
        char owner[32];
        Empire_GetCurrent(fs, terrId, sizeof(terrId), owner, sizeof(owner));
    }

    // 1) Heat source. observer_hp (default): queued non-player health-setter life drops; the P4
    //    world_state/notoriety sample is ignored for heat (it never changes in live runs).
    //    notoriety: legacy P4 delta path unchanged.
    const bool observerHp = MhObserverHpSource();
    int ns = st.notoriety_last;
    long long delta = 0;
    if (wv->notoriety_valid) {
        ns = wv->notoriety_sig;
        delta = (long long)ns - (long long)st.notoriety_last;
        st.notoriety_last = ns;
    }
    int64_t lastOffenseMs = 0;
    if (!observerHp && delta > 0 && delta >= (long long)g_cfg.manhuntNotorietyDeltaMin) {
        st.heat += (double)delta * (double)g_cfg.manhuntHeatPerNotoriety;
        if (st.heat < 0.0) st.heat = 0.0;
        if (st.heat > 100.0) st.heat = 100.0;
        st.offense_count += 1;
        Feature_FormatUtcMs(nowMs, st.last_offense_utc);
        st.tier = MhCalcTier(st.heat);
        MhEmitHeatUpdate("notoriety_delta", ns, delta, fs, decayMult, terrId);
        dirty = true;
        lastOffenseMs = nowMs;
    } else if (st.last_offense_utc[0]) {
        int64_t t = 0;
        if (Feature_ParseUtcMs(st.last_offense_utc, &t)) lastOffenseMs = t;
    }
    if (observerHp && g_mhPendingHpCount > 0) {
        for (int i = 0; i < g_mhPendingHpCount; ++i) {
            const MhPendingHpRec pr = g_mhPendingHp[i];
            int hpDrop = pr.life_before - pr.life_after;
            if (hpDrop <= 0) continue;
            if (hpDrop > 100) hpDrop = 100;
            const bool isKill = (pr.life_after <= 0);
            double add = (double)hpDrop * (double)g_cfg.manhuntHeatPerNpcDamage;
            if (isKill) add += (double)g_cfg.manhuntHeatPerKillBonus;
            if (add < 0.0) add = 0.0;
            st.heat += add;
            if (st.heat < 0.0) st.heat = 0.0;
            if (st.heat > 100.0) st.heat = 100.0;
            st.offense_count += 1;
            Feature_FormatUtcMs(nowMs, st.last_offense_utc);
            st.tier = MhCalcTier(st.heat);
            const uint32_t bound = MhLookupBoundEntity(wv, pr.self_ptr);
            MhEmitHeatUpdateHp(isKill ? "npc_kill" : "npc_damage", ns, delta, fs, decayMult,
                               terrId, pr, bound);
            dirty = true;
            lastOffenseMs = nowMs;
        }
    }
    g_mhPendingHpCount = 0;

    // 2) Calm decay (scaled by territory heat_decay_mult when brotherhood owns current territory).
    bool calm = false;
    if (lastOffenseMs == 0) calm = (st.heat > 0.0);
    else if (nowMs >= lastOffenseMs) calm = (nowMs - lastOffenseMs >= (int64_t)g_cfg.manhuntCalmSeconds * 1000LL);
    else calm = true;
    double dt = 1.0;
    if (g_mhLastTickMs != 0 && nowMs > g_mhLastTickMs) {
        dt = (double)(nowMs - g_mhLastTickMs) / 1000.0;
        if (dt > 60.0) dt = 60.0;
    }
    g_mhLastTickMs = nowMs;
    if (calm && st.heat > 0.0) {
        const double before = st.heat;
        double dec = (double)g_cfg.manhuntCalmDecayPerSec * dt * decayMult;
        if (dec < 0.0) dec = 0.0;
        double after = before - dec;
        if (after < 0.0005) after = 0.0;
        if (after < before) {
            st.heat = after;
            st.tier = MhCalcTier(st.heat);
            MhEmitHeatUpdate("decay", ns, 0, fs, decayMult, terrId);
            if (decayMult != 1.0) {
                Empire_OnEffectConsumed(fs, "heat_decay_mult", decayMult, "manhunt", before, after);
            }
            if (after == 0.0) MhEmitHeatUpdate("calm_reset", ns, 0, fs, decayMult, terrId);
            dirty = true;
        }
    }

    // 3) Tier change notification (once per change) after all heat sources this tick.
    const int newTier = MhCalcTier(st.heat);
    if (newTier != oldTier) {
        char text[192], code[128];
        _snprintf_s(text, sizeof(text), _TRUNCATE, "WANTED: Tier %d heat %.0f", newTier, st.heat);
        _snprintf_s(code, sizeof(code), _TRUNCATE, "tier_change_%d", newTier);
        Feature_Notify("manhunt", "O2-4", code, text, 0xFFC83Cu, g_cfg.featureNoticeDurationMs);
        Log_Plain("[Manhunt] tier_change %d -> %d", oldTier, newTier);
        dirty = true;
    }
    st.tier = newTier;

    // 4) Player HP poll (drops/death also come from player health hook records).
    if (wv->player_hp_valid) {
        if (g_mhLastPlayerHpValid && wv->player_hp < g_mhLastPlayerHp) g_mhPlayerHpDropPending = true;
        if (wv->player_hp <= 0) g_mhPlayerDeathPending = true;
        g_mhLastPlayerHp = wv->player_hp;
        g_mhLastPlayerHpValid = true;
    }

    // 5) Active hunters: status, liveness, resolution.
    const bool playerDropTick = g_mhPlayerHpDropPending;
    for (int i = 0; i < kMhMaxSlots; ++i) {
        if (!g_mh[i].used) continue;
        MhHunterRT& h = g_mh[i];
        bool found = false;
        for (int s = 0; s < wv->soldier_count && s < FEATURE_MAX_SOLDIERS; ++s) {
            const FeatureSoldier& so = wv->soldiers[s];
            if (so.entity_ptr == h.entity_ptr) {
                found = true;
                if (so.pos_valid) {
                    h.pos[0] = so.pos[0];
                    h.pos[1] = so.pos[1];
                    h.pos[2] = so.pos[2];
                }
                break;
            }
        }
        // CORE-V3D: a hunter dispatched from the bound_npc pool is tracked via npc_entries.
        if (!found) {
            for (int n = 0; n < wv->npc_count && n < FEATURE_MAX_NPCS; ++n) {
                const FeatureSoldier& no = wv->npcs[n];
                if (no.entity_ptr == h.entity_ptr) {
                    found = true;
                    if (no.pos_valid) {
                        h.pos[0] = no.pos[0];
                        h.pos[1] = no.pos[1];
                        h.pos[2] = no.pos[2];
                    }
                    break;
                }
            }
        }
        if (found) {
            h.missing_ticks = 0;
            h.lastSeenMs = nowMs;
            Feature_FormatUtcMs(nowMs, h.last_seen_utc);
        } else if (wv->snapshot_valid) {
            h.missing_ticks += 1;
        }
        if (wv->player_pos_valid) {
            h.distance_m = MhDist3(h.pos, wv->player_pos);
        } else {
            h.distance_m = 0.0f;
        }
        h.engaging = (h.hp_drop_count > 0 || h.player_hp_drop_count > 0 ||
                      (wv->player_pos_valid && h.distance_m <= 10.0f));
        if (playerDropTick) {
            h.player_hp_drop_count += 1;
            h.player_hp_drop_delta = 1;
        }
        MhEmitHunterStatus(h, wv, playerDropTick ? 1 : 0);
        h.hp_drop_delta = 0;
        h.player_hp_drop_delta = 0;

        const char* result = nullptr;
        if (h.killed || (h.hpKnown && h.hp_last <= 0)) result = "killed_by_player";
        else if (g_mhPlayerDeathPending) result = "player_died";
        else if (h.spawnedMs > 0 && nowMs > h.spawnedMs &&
                 nowMs - h.spawnedMs >= (int64_t)g_cfg.manhuntHunterTimeoutSeconds * 1000LL)
            result = "timeout";
        else if (wv->snapshot_valid && h.missing_ticks >= 3) result = "lost";
        if (result) {
            MhResolveOne(i, result, nowMs, wv, fs, decayMult, ns);
            resolvedThisTick = true;
            dirty = true;
        }
    }

    // CORE-V3E: after any resolution recompute tier from the post-reduction heat_after so no stale
    // tier survives, and skip the dispatch block for the rest of this tick (a timeout leaves
    // residual heat e.g. 0.290 tier 1 that decays to 0 on the next tick; re-dispatching mh-0002 in
    // the same tick produced a second resolution and spawn_count 2 in the O2-v3-1 live run).
    st.tier = MhCalcTier(st.heat);

    // 6) Dispatch (one per tick; conscript default, optional clone via worker route).
    const int dispatchTier = MhCalcTier(st.heat);
    const int activeCount = MhActiveCount();
    if (!resolvedThisTick && dispatchTier >= 1 && st.heat > 0.0 &&
        activeCount < MhMaxActive(dispatchTier) && activeCount < kMhMaxSlots) {
        bool cdOk = true;
        if (st.cooldown_until_utc[0]) {
            int64_t t = 0;
            cdOk = !Feature_ParseUtcMs(st.cooldown_until_utc, &t) || nowMs >= t;
        }
        bool nextOk = true;
        if (st.next_spawn_utc[0]) {
            int64_t t = 0;
            nextOk = !Feature_ParseUtcMs(st.next_spawn_utc, &t) || nowMs >= t;
        }
        bool delayOk = true;
        if (lastOffenseMs > 0) {
            delayOk = (nowMs >= lastOffenseMs + (int64_t)g_cfg.manhuntDispatchDelaySeconds * 1000LL);
        } else if (st.heat <= 0.0) {
            delayOk = false;
        }
        if (cdOk && nextOk && delayOk) {
            int slot = -1;
            for (int i = 0; i < kMhMaxSlots; ++i) { if (!g_mh[i].used) { slot = i; break; } }
            if (slot >= 0) {
                if (strcmp(g_mhSource, "clone") == 0) {
                    FeatureCloneSpawnResult cr;
                    ZeroMemory(&cr, sizeof(cr));
                    if (Feature_TakeCloneSpawnResult(REQ_CLONE_MANHUNT, &cr)) {
                        if (cr.ok) {
                            float ppos[3] = { cr.pos[0], cr.pos[1], cr.pos[2] };
                            float dist = wv->player_pos_valid ? MhDist3(ppos, wv->player_pos) : 0.0f;
                            MhDispatchHunter(slot, "clone", "clone", "clone", cr.entity_ptr,
                                             cr.health_ptr, cr.kind, cr.role, ppos, dist, nowMs, fs);
                            dirty = true;
                        } else {
                            Feature_FormatUtcMs(nowMs + 5000, st.next_spawn_utc);
                            Log_Plain("[Manhunt] clone spawn failed; retry scheduled");
                            dirty = true;
                        }
                    } else if (!Probe_FeatureCloneAlive()) {
                        Feature_BeginCloneSpawn(REQ_CLONE_MANHUNT, wv->world_ptr, wv->player_ptr);
                    }
                } else {
                    int best = -1;
                    float bestDist = 1e9f;
                    int nWithHealth = 0, nInWindow = 0;
                    for (int s = 0; s < wv->soldier_count && s < FEATURE_MAX_SOLDIERS; ++s) {
                        const FeatureSoldier& so = wv->soldiers[s];
                        if (!so.entity_ptr || !so.health_ptr || !so.has_ai) continue;
                        ++nWithHealth;
                        if (so.entity_ptr == wv->player_ptr) continue;
                        if (wv->clone_ptr && so.entity_ptr == wv->clone_ptr) continue;
                        if (MhEntityTracked(so.entity_ptr, so.health_ptr)) continue;
                        if (!so.pos_valid || !wv->player_pos_valid) continue;
                        const float d = MhDist3(so.pos, wv->player_pos);
                        if (d < g_cfg.manhuntConscriptMinDistM || d > g_cfg.manhuntConscriptMaxDistM) continue;
                        ++nInWindow;
                        if (best < 0 || d < bestDist || (d == bestDist && so.entity_ptr < wv->soldiers[best].entity_ptr)) {
                            best = s;
                            bestDist = d;
                        }
                    }
                    // CORE-V3D: when no kind-3 soldier entry is eligible (live Havana soldier
                    // entries carry health_ptr 0 / has_ai 0), fall back to the health-resolvable
                    // bound NPC pool (npc_entries: kind:2 role:17 etc.) in the same distance window.
                    bool usedNpcPool = false;
                    int nNpcWithHealth = 0, nNpcInWindow = 0;
                    if (best < 0) {
                        usedNpcPool = true;
                        for (int n = 0; n < wv->npc_count && n < FEATURE_MAX_NPCS; ++n) {
                            const FeatureSoldier& no = wv->npcs[n];
                            if (!no.entity_ptr || !no.health_ptr) continue;
                            ++nNpcWithHealth;
                            if (no.entity_ptr == wv->player_ptr) continue;
                            if (wv->clone_ptr && no.entity_ptr == wv->clone_ptr) continue;
                            if (MhEntityTracked(no.entity_ptr, no.health_ptr)) continue;
                            if (!no.pos_valid || !wv->player_pos_valid) continue;
                            const float d = MhDist3(no.pos, wv->player_pos);
                            if (d < g_cfg.manhuntConscriptMinDistM || d > g_cfg.manhuntConscriptMaxDistM) continue;
                            ++nNpcInWindow;
                            if (best < 0 || d < bestDist || (d == bestDist && no.entity_ptr < wv->npcs[best].entity_ptr)) {
                                best = n;
                                bestDist = d;
                            }
                        }
                    }
                    if (best >= 0) {
                        const FeatureSoldier& so = usedNpcPool ? wv->npcs[best] : wv->soldiers[best];
                        const char* pool = usedNpcPool ? "bound_npc" : "soldier";
                        const char* tpl = (so.kind == 3) ? "world_soldier"
                                        : (usedNpcPool ? "world_npc" : "world_soldier");
                        MhDispatchHunter(slot, "conscript", tpl, pool, so.entity_ptr,
                                         so.health_ptr, so.kind, so.role, so.pos, bestDist, nowMs, fs);
                        dirty = true;
                        g_mhLastDispatchSkipMs = 0;
                    } else if (g_mhLastDispatchSkipMs == 0 || nowMs - g_mhLastDispatchSkipMs >= 3000) {
                        // CORE-V3C/V3D diagnostic: tier window is open (dispatch delay/cooldown
                        // passed) but no soldier or bound NPC passed the eligibility filters.
                        // Rate-limited 3 s. Existing fields/types kept; new pool fields appended.
                        g_mhLastDispatchSkipMs = nowMs;
                        char skipFields[768];
                        _snprintf_s(skipFields, sizeof(skipFields), _TRUNCATE,
                                    "\"reason\":\"no_eligible_soldier\",\"soldiers\":%d,"
                                    "\"with_health\":%d,\"in_window\":%d,\"eligible\":0,"
                                    "\"npcs\":%d,\"npc_with_health\":%d,\"npc_in_window\":%d,"
                                    "\"eligible_soldiers\":0,\"eligible_npcs\":0,"
                                    "\"pool\":\"none\",\"pool_tried\":\"soldier,bound_npc\","
                                    "\"snapshot_valid\":%d,\"player_pos_valid\":%d,"
                                    "\"min_dist_m\":%.1f,\"max_dist_m\":%.1f,\"tier\":%d,\"heat\":%.3f",
                                    wv->soldier_count, nWithHealth, nInWindow,
                                    wv->npc_count, nNpcWithHealth, nNpcInWindow,
                                    wv->snapshot_valid ? 1 : 0, wv->player_pos_valid ? 1 : 0,
                                    (double)g_cfg.manhuntConscriptMinDistM,
                                    (double)g_cfg.manhuntConscriptMaxDistM, st.tier, st.heat);
                        Feature_EmitEvent("O2", "O2-4", "manhunt_dispatch_skip", "info", skipFields);
                        Log_Plain("[Manhunt] dispatch_wait reason=no_eligible_soldier soldiers=%d with_health=%d in_window=%d npcs=%d npc_with_health=%d pool_tried=soldier,bound_npc snapshot_valid=%d player_pos_valid=%d",
                                  wv->soldier_count, nWithHealth, nInWindow,
                                  wv->npc_count, nNpcWithHealth,
                                  wv->snapshot_valid ? 1 : 0, wv->player_pos_valid ? 1 : 0);
                    }
                }
            }
        }
    }

    MhMirrorState(&st);
    g_mhPlayerDeathPending = false;
    g_mhPlayerHpDropPending = false;

    if (dirty) {
        Feature_MarkDirty();
        Feature_MarkPanelDirty();
    }
}

void Manhunt_DescribePanel(const FeatureState* fs, char* out, size_t cap)
{
    if (!out || cap == 0) return;
    if (!fs) { out[0] = 0; return; }
    _snprintf_s(out, cap, _TRUNCATE, "Manhunt: Tier %d heat %.1f (offenses %d)",
                fs->manhunt.tier, fs->manhunt.heat, fs->manhunt.offense_count);
}


