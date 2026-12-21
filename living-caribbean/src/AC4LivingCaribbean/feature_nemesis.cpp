// AC4LivingCaribbean - CORE-V3 feature module: Nemesis Captains (O3).
// Pure director logic: deterministic captain generator (seed + next_seq), promotion from Manhunt
// resolution events (player_defeated / hunter_escaped), ambush dispatch/appearance, encounter
// status, resolution (killed -> retired; wins/escapes/losses), director_mods/stat_delta ledger.
// No engine stat/template/forced-combat/ship/patrol hooks; land-only MVP.
#include "features.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

namespace {

static const char* kNmNames[] = {
    "Rafael", "Diego", "Mateo", "Joaquin", "Tomas", "Andres", "Lucas", "Sancho",
    "Alvaro", "Emilio", "Nestor", "Cristobal", "Balthasar", "Gonzalo", "Ignacio", "Vasco",
    "Rodrigo", "Hernan", "Pascual", "Marcos"
};
static const int kNmNameCount = (int)(sizeof(kNmNames) / sizeof(kNmNames[0]));
static const char* kNmTitles[] = {
    "the Dreaded", "the Unseen", "the Cruel", "the Swift", "the Cunning", "the Butcher",
    "the Ghost", "the Tyrant", "the Sly", "the Warlord", "the Black", "the Merciless"
};
static const int kNmTitleCount = (int)(sizeof(kNmTitles) / sizeof(kNmTitles[0]));
static const char* kNmTraits[] = { "brutal", "swift", "cunning" };

struct NmActiveRT {
    bool used;
    char captain_id[FEAT_STR_LONG];
    char source[32];
    uint32_t entity_ptr;
    uint32_t health_ptr;
    int kind;
    int role;
    int64_t spawnedMs;
    float pos[3];
    float distance_m;
    int hp_last;
    int hp_max;
    bool hpKnown;
    int hp_drop_count;
    int player_hp_drop_count;
    bool killed;
    int missing_ticks;
    bool engaging;
};

NmActiveRT g_nm;
bool g_nmPlayerDeathPending = false;
bool g_nmPlayerHpDropPending = false;
int g_nmLastPlayerHp = 0;
bool g_nmLastPlayerHpValid = false;
char g_nmSource[32] = "conscript";

uint32_t NmHash32(uint32_t x)
{
    x ^= x >> 16;
    x *= 0x7feb352du;
    x ^= x >> 15;
    x *= 0x846ca68bu;
    x ^= x >> 16;
    return x;
}

float NmDist3(const float a[3], const float b[3])
{
    const float dx = a[0] - b[0];
    const float dy = a[1] - b[1];
    const float dz = a[2] - b[2];
    return sqrtf(dx * dx + dy * dy + dz * dz);
}

int NmFindCaptain(const FeatureNemesisState* st, const char* id)
{
    if (!st || !id) return -1;
    for (int i = 0; i < st->roster_count && i < FEAT_ROSTER_CAP; ++i) {
        if (strcmp(st->roster[i].captain_id, id) == 0) return i;
    }
    return -1;
}

bool NmIsRetired(const FeatureNemesisCaptain& c)
{
    return c.status[0] && strcmp(c.status, "retired") == 0;
}

void NmApplyTraitMods(FeatureNemesisCaptain* c)
{
    if (!c) return;
    if (strcmp(c->trait, "brutal") == 0) {
        c->director_cooldown_scale = 1.0;
        c->director_escort_bonus = 1;
        c->stat_hp_bonus = 30;
        c->stat_damage_bonus = 0;
    } else if (strcmp(c->trait, "swift") == 0) {
        c->director_cooldown_scale = 0.75;
        c->director_escort_bonus = 0;
        c->stat_hp_bonus = 0;
        c->stat_damage_bonus = 0;
    } else {
        c->director_cooldown_scale = 1.0;
        c->director_escort_bonus = 0;
        c->stat_hp_bonus = 0;
        c->stat_damage_bonus = 25;
    }
}

void NmGenerateCaptain(int seed, int seq, const char* promotedUtc, const char* promotedReason,
                       FeatureNemesisCaptain* out)
{
    ZeroMemory(out, sizeof(*out));
    _snprintf_s(out->captain_id, sizeof(out->captain_id), _TRUNCATE, "nc-%04d", seq);
    const uint32_t s = (uint32_t)seed;
    const uint32_t q = (uint32_t)seq;
    const uint32_t h1 = NmHash32(s * 2654435761u ^ q * 0x9E3779B1u ^ 0xA5A5A5A5u);
    const uint32_t h2 = NmHash32(h1 ^ 0x5BD1E995u);
    const uint32_t h3 = NmHash32(h2 ^ 0x1B873593u);
    Feature_StrCopy(out->name, sizeof(out->name), kNmNames[h1 % (uint32_t)kNmNameCount]);
    Feature_StrCopy(out->title, sizeof(out->title), kNmTitles[h2 % (uint32_t)kNmTitleCount]);
    Feature_StrCopy(out->trait, sizeof(out->trait), kNmTraits[h3 % 3u]);
    Feature_StrCopy(out->template_name, sizeof(out->template_name), "veteran");
    Feature_StrCopy(out->status, sizeof(out->status), "active");
    Feature_StrCopy(out->promoted_utc, sizeof(out->promoted_utc), promotedUtc ? promotedUtc : "");
    Feature_StrCopy(out->promoted_reason, sizeof(out->promoted_reason), promotedReason ? promotedReason : "");
    Feature_StrCopy(out->last_result, sizeof(out->last_result), "none");
    out->retired_utc[0] = 0;
    NmApplyTraitMods(out);
}

void NmScheduleNextAmbush(FeatureNemesisState* st, int64_t nowMs, double scale)
{
    if (!st) return;
    if (scale <= 0.0 || scale > 10.0) scale = 1.0;
    const int64_t delayMs = (int64_t)((double)g_cfg.nemesisAmbushCooldownSeconds * scale * 1000.0 + 0.5);
    char iso[FEAT_STR_LONG];
    Feature_FormatUtcMs(nowMs + delayMs, iso);
    Feature_StrCopy(st->next_ambush_utc, sizeof(st->next_ambush_utc), iso);
    Feature_StrCopy(st->cooldown_until_utc, sizeof(st->cooldown_until_utc), iso);
}

void NmEmitResolution(const FeatureNemesisCaptain& cap, const char* result, int64_t nowMs)
{
    char idE[300], resE[128], statusE[128], retiredE[300];
    JsonEscape(cap.captain_id, idE, sizeof(idE));
    JsonEscape(result ? result : "", resE, sizeof(resE));
    JsonEscape(cap.status, statusE, sizeof(statusE));
    JsonEscape(cap.retired_utc, retiredE, sizeof(retiredE));
    char fields[1024];
    _snprintf_s(fields, sizeof(fields), _TRUNCATE,
                "\"captain_id\":\"%s\",\"result\":\"%s\",\"status_after\":\"%s\","
                "\"retired_utc\":\"%s\",\"encounters\":%d,\"wins\":%d,\"losses\":%d,\"escapes\":%d",
                idE, resE, statusE, retiredE, cap.encounters, cap.wins, cap.losses, cap.escapes);
    Feature_EmitEvent("O3", "O3-3", "nemesis_resolution", "info", fields);
    (void)nowMs;
    Log_Plain("[Nemesis] resolution id=%s result=%s status=%s encounters=%d wins=%d losses=%d escapes=%d",
              cap.captain_id, result ? result : "", cap.status, cap.encounters, cap.wins,
              cap.losses, cap.escapes);
}

void NmEmitEncounter(const NmActiveRT& a, const FeatureWorldView* wv)
{
    char idE[300];
    JsonEscape(a.captain_id, idE, sizeof(idE));
    char playerHp[32];
    if (wv && wv->player_hp_valid) _snprintf_s(playerHp, sizeof(playerHp), _TRUNCATE, "%d", wv->player_hp);
    else strcpy_s(playerHp, sizeof(playerHp), "null");
    char fields[768];
    _snprintf_s(fields, sizeof(fields), _TRUNCATE,
                "\"captain_id\":\"%s\",\"entity_ptr\":\"0x%08X\",\"state\":\"%s\",\"hp\":%d,"
                "\"hp_max\":%d,\"player_hp\":%s,\"distance_m\":%.3f",
                idE, (unsigned)a.entity_ptr, a.engaging ? "engaging" : "stalking", a.hp_last,
                a.hp_max, playerHp, (double)a.distance_m);
    Feature_EmitEvent("O3", "O3-2", "nemesis_encounter", "info", fields);
    Log_Plain("[Nemesis] encounter id=%s state=%s hp=%d dist=%.2f",
              a.captain_id, a.engaging ? "engaging" : "stalking", a.hp_last, (double)a.distance_m);
}

void NmClearActive(void)
{
    ZeroMemory(&g_nm, sizeof(g_nm));
}

void NmPromoteFromEvent(const FeatureEvent& ev, int64_t nowMs, FeatureState* fs)
{
    if (!fs) return;
    FeatureNemesisState& st = fs->nemesis;
    const bool playerDefeated = (strcmp(ev.result, "player_died") == 0);
    const bool escaped = (strcmp(ev.result, "timeout") == 0 || strcmp(ev.result, "lost") == 0 ||
                          strcmp(ev.result, "despawned") == 0 || strcmp(ev.result, "escaped") == 0);
    if (playerDefeated && !g_cfg.nemesisPromoteOnPlayerDeath) return;
    if (escaped && !g_cfg.nemesisPromoteOnEscape) return;
    if (!playerDefeated && !escaped) return;
    const char* reason = playerDefeated ? "player_defeated" : "hunter_escaped";
    if (st.roster_count < 0) st.roster_count = 0;
    if (st.roster_count >= FEAT_ROSTER_CAP) {
        char fields[512];
        _snprintf_s(fields, sizeof(fields), _TRUNCATE,
                    "\"feature\":\"nemesis\",\"code\":\"roster_full\","
                    "\"detail\":\"nemesis roster cap 64 reached; promotion skipped\"");
        Feature_EmitEvent("O3", "O3-1", "feature_error", "error", fields);
        Log_Plain("[Nemesis] promote skipped roster_full");
        return;
    }
    const int seq = (st.next_seq > 0) ? st.next_seq : 1;
    st.next_seq = seq + 1;
    char iso[FEAT_STR_LONG];
    Feature_FormatUtcMs(nowMs, iso);
    FeatureNemesisCaptain cap;
    NmGenerateCaptain(g_cfg.nemesisSeed, seq, iso, reason, &cap);
    st.roster[st.roster_count++] = cap;
    if (st.active_id[0] == 0) Feature_StrCopy(st.active_id, sizeof(st.active_id), cap.captain_id);
    NmScheduleNextAmbush(&st, nowMs, cap.director_cooldown_scale);

    char idE[300], nameE[300], titleE[300], traitE[96], tplE[96], reasonE[96], srcE[300];
    JsonEscape(cap.captain_id, idE, sizeof(idE));
    JsonEscape(cap.name, nameE, sizeof(nameE));
    JsonEscape(cap.title, titleE, sizeof(titleE));
    JsonEscape(cap.trait, traitE, sizeof(traitE));
    JsonEscape(cap.template_name, tplE, sizeof(tplE));
    JsonEscape(reason, reasonE, sizeof(reasonE));
    JsonEscape(ev.id, srcE, sizeof(srcE));
    char fields[1536];
    _snprintf_s(fields, sizeof(fields), _TRUNCATE,
                "\"captain_id\":\"%s\",\"name\":\"%s\",\"title\":\"%s\",\"trait\":\"%s\","
                "\"template\":\"%s\",\"promoted_reason\":\"%s\",\"source_hunter_id\":\"%s\","
                "\"encounters\":0,\"status\":\"active\","
                "\"director_mods\":{\"cooldown_scale\":%.3f,\"escort_bonus\":%d},"
                "\"stat_delta\":{\"hp_bonus\":%d,\"damage_bonus\":%d}",
                idE, nameE, titleE, traitE, tplE, reasonE, srcE, cap.director_cooldown_scale,
                cap.director_escort_bonus, cap.stat_hp_bonus, cap.stat_damage_bonus);
    Feature_EmitEvent("O3", "O3-1", "nemesis_promote", "info", fields);
    char notice[256], code[192];
    _snprintf_s(notice, sizeof(notice), _TRUNCATE, "NEMESIS: %s, %s \xE2\x80\x94 %s",
                cap.name, cap.title, cap.trait);
    _snprintf_s(code, sizeof(code), _TRUNCATE, "promote_%s", cap.captain_id);
    Feature_Notify("nemesis", "O3-1", code, notice, 0xFF5A5A, g_cfg.featureNoticeDurationMs);
    Log_Plain("[Nemesis] promote id=%s name=%s title=%s trait=%s reason=%s source=%s",
              cap.captain_id, cap.name, cap.title, cap.trait, reason, ev.id);
    Feature_MarkDirty();
    Feature_MarkPanelDirty();
}

}  // namespace

void Nemesis_ResetRuntime()
{
    NmClearActive();
    g_nmPlayerDeathPending = false;
    g_nmPlayerHpDropPending = false;
    g_nmLastPlayerHp = 0;
    g_nmLastPlayerHpValid = false;
}

void Nemesis_Init(FeatureState* fs, bool hadValidFile, const char* effectiveSource)
{
    Nemesis_ResetRuntime();
    Feature_StrCopy(g_nmSource, sizeof(g_nmSource),
                    (effectiveSource && effectiveSource[0]) ? effectiveSource : "conscript");
    if (!fs) return;
    FeatureNemesisState& st = fs->nemesis;
    if (st.version <= 0) st.version = 1;
    if (st.last_result[0] == 0) Feature_StrCopy(st.last_result, sizeof(st.last_result), "none");
    if (st.next_seq <= 0) st.next_seq = 1;
    if (st.roster_count < 0) st.roster_count = 0;
    if (st.roster_count > FEAT_ROSTER_CAP) st.roster_count = FEAT_ROSTER_CAP;
    // active_id is session-local and cleared on feature load (FEATURE-DESIGN section 4).
    st.active_id[0] = 0;
    for (int i = 0; i < st.roster_count; ++i) {
        FeatureNemesisCaptain& c = st.roster[i];
        if (c.status[0] == 0) Feature_StrCopy(c.status, sizeof(c.status), "active");
        if (c.template_name[0] == 0) Feature_StrCopy(c.template_name, sizeof(c.template_name), "veteran");
        if (c.director_cooldown_scale <= 0.0 || c.director_cooldown_scale > 10.0)
            c.director_cooldown_scale = 1.0;
        if (c.last_result[0] == 0) Feature_StrCopy(c.last_result, sizeof(c.last_result), "none");
    }
    if (hadValidFile) {
        char fields[512];
        _snprintf_s(fields, sizeof(fields), _TRUNCATE,
                    "\"roster_count\":%d,\"active_id\":\"%s\",\"schema\":%d",
                    st.roster_count, st.active_id, State_LoadedSchema());
        Feature_EmitEvent("O3", "O3-4", "nemesis_restore", "info", fields);
        Log_Plain("[Nemesis] restore roster=%d active_id=%s", st.roster_count, st.active_id);
    }
    Feature_MarkPanelDirty();
}

void Nemesis_OnWorldLeave(FeatureState* fs)
{
    if (!fs) return;
    FeatureNemesisState& st = fs->nemesis;
    if (!g_nm.used) {
        g_nmPlayerDeathPending = false;
        g_nmPlayerHpDropPending = false;
        g_nmLastPlayerHpValid = false;
        return;
    }
    const int64_t nowMs = Feature_NowUtcMs();
    char iso[FEAT_STR_LONG];
    Feature_FormatUtcMs(nowMs, iso);
    const int idx = NmFindCaptain(&st, g_nm.captain_id);
    if (idx >= 0) {
        FeatureNemesisCaptain& cap = st.roster[idx];
        if (!NmIsRetired(cap)) {
            cap.escapes += 1;
            Feature_StrCopy(cap.last_result, sizeof(cap.last_result), "lost");
            Feature_StrCopy(cap.last_seen_utc, sizeof(cap.last_seen_utc), iso);
            NmScheduleNextAmbush(&st, nowMs, cap.director_cooldown_scale);
            NmEmitResolution(cap, "lost", nowMs);
            char code[192], text[192];
            _snprintf_s(text, sizeof(text), _TRUNCATE, "NEMESIS: %s escaped", cap.name);
            _snprintf_s(code, sizeof(code), _TRUNCATE, "lost_%s_%d", cap.captain_id, cap.escapes);
            Feature_Notify("nemesis", "O3-3", code, text, 0xFF5A5A, g_cfg.featureNoticeDurationMs);
            Feature_MarkDirty();
        }
    }
    NmClearActive();
    g_nmPlayerDeathPending = false;
    g_nmPlayerHpDropPending = false;
    g_nmLastPlayerHpValid = false;
}

void Nemesis_OnHealthRecord(const FeatureHealthRecord& rec)
{
    if (rec.cand == CAND_HEALTH_SETTER) {
        if (!g_nm.used || rec.self_ptr != g_nm.health_ptr) return;
        if (rec.ok_after) {
            if (g_nm.hpKnown && rec.life_after < g_nm.hp_last) g_nm.hp_drop_count += 1;
            g_nm.hp_last = rec.life_after;
            g_nm.hpKnown = true;
            if (rec.ok_max && rec.max_life > 0) g_nm.hp_max = rec.max_life;
            if (rec.life_after <= 0) g_nm.killed = true;
        }
    } else if (rec.cand == CAND_PLAYER_HEALTH_SETTER) {
        if (rec.ok_after && rec.life_after <= 0) g_nmPlayerDeathPending = true;
        if (rec.ok_before && rec.ok_after && rec.life_after < rec.life_before)
            g_nmPlayerHpDropPending = true;
    }
}

void Nemesis_Tick(int64_t nowMs, const FeatureWorldView* wv, FeatureState* fs)
{
    if (!wv || !fs) return;
    FeatureNemesisState& st = fs->nemesis;
    if (st.version <= 0) st.version = 1;
    if (st.last_result[0] == 0) Feature_StrCopy(st.last_result, sizeof(st.last_result), "none");
    if (st.next_seq <= 0) st.next_seq = 1;
    bool dirty = false;

    // 1) Promotion from same-tick Manhunt resolution events (player defeat / escape).
    const int evCount = Feature_EventCount();
    for (int i = 0; i < evCount; ++i) {
        const FeatureEvent* ev = Feature_EventAt(i);
        if (!ev) continue;
        if (ev->kind == FEV_HUNTER_RESOLVED) {
            NmPromoteFromEvent(*ev, nowMs, fs);
        }
    }

    // 2) Player HP poll.
    if (wv->player_hp_valid) {
        if (g_nmLastPlayerHpValid && wv->player_hp < g_nmLastPlayerHp) g_nmPlayerHpDropPending = true;
        if (wv->player_hp <= 0) g_nmPlayerDeathPending = true;
        g_nmLastPlayerHp = wv->player_hp;
        g_nmLastPlayerHpValid = true;
    }

    // 3) Active captain entity status + resolution.
    if (g_nm.used) {
        const int idx = NmFindCaptain(&st, g_nm.captain_id);
        if (idx < 0 || NmIsRetired(st.roster[idx])) {
            NmClearActive();
        } else {
            FeatureNemesisCaptain& cap = st.roster[idx];
            bool found = false;
            for (int s = 0; s < wv->soldier_count && s < FEATURE_MAX_SOLDIERS; ++s) {
                const FeatureSoldier& so = wv->soldiers[s];
                if (so.entity_ptr == g_nm.entity_ptr) {
                    found = true;
                    if (so.pos_valid) {
                        g_nm.pos[0] = so.pos[0];
                        g_nm.pos[1] = so.pos[1];
                        g_nm.pos[2] = so.pos[2];
                    }
                    break;
                }
            }
            // CORE-V3D: a captain dispatched from the bound_npc pool is tracked via npc_entries.
            if (!found) {
                for (int n = 0; n < wv->npc_count && n < FEATURE_MAX_NPCS; ++n) {
                    const FeatureSoldier& no = wv->npcs[n];
                    if (no.entity_ptr == g_nm.entity_ptr) {
                        found = true;
                        if (no.pos_valid) {
                            g_nm.pos[0] = no.pos[0];
                            g_nm.pos[1] = no.pos[1];
                            g_nm.pos[2] = no.pos[2];
                        }
                        break;
                    }
                }
            }
            if (found) g_nm.missing_ticks = 0;
            else if (wv->snapshot_valid) g_nm.missing_ticks += 1;
            if (wv->player_pos_valid) g_nm.distance_m = NmDist3(g_nm.pos, wv->player_pos);
            else g_nm.distance_m = 0.0f;
            g_nm.engaging = (g_nm.hp_drop_count > 0 || g_nm.player_hp_drop_count > 0 ||
                             g_nmPlayerHpDropPending ||
                             (wv->player_pos_valid && g_nm.distance_m <= 10.0f));
            if (g_nmPlayerHpDropPending) g_nm.player_hp_drop_count += 1;
            NmEmitEncounter(g_nm, wv);

            const char* result = nullptr;
            if (g_nm.killed || (g_nm.hpKnown && g_nm.hp_last <= 0)) result = "killed_by_player";
            else if (g_nmPlayerDeathPending) result = "player_died";
            else if (g_nm.spawnedMs > 0 && nowMs > g_nm.spawnedMs &&
                     nowMs - g_nm.spawnedMs >= (int64_t)g_cfg.manhuntHunterTimeoutSeconds * 1000LL)
                result = "timeout";
            else if (wv->snapshot_valid && g_nm.missing_ticks >= 3) result = "lost";
            if (result) {
                char iso[FEAT_STR_LONG];
                Feature_FormatUtcMs(nowMs, iso);
                Feature_StrCopy(cap.last_seen_utc, sizeof(cap.last_seen_utc), iso);
                const bool isKill = (strcmp(result, "killed_by_player") == 0);
                const bool isWin = (strcmp(result, "player_died") == 0);
                char code[192], text[256];
                if (isKill) {
                    cap.losses += 1;
                    Feature_StrCopy(cap.last_result, sizeof(cap.last_result), "killed_by_player");
                    if (g_cfg.nemesisRetireOnKill) {
                        Feature_StrCopy(cap.status, sizeof(cap.status), "retired");
                        Feature_StrCopy(cap.retired_utc, sizeof(cap.retired_utc), iso);
                        if (strcmp(st.active_id, cap.captain_id) == 0) st.active_id[0] = 0;
                        _snprintf_s(text, sizeof(text), _TRUNCATE, "NEMESIS SLAIN: %s", cap.name);
                    } else {
                        NmScheduleNextAmbush(&st, nowMs, cap.director_cooldown_scale);
                        _snprintf_s(text, sizeof(text), _TRUNCATE, "NEMESIS: %s driven off", cap.name);
                    }
                    _snprintf_s(code, sizeof(code), _TRUNCATE, "slain_%s_%d", cap.captain_id, cap.losses);
                } else if (isWin) {
                    cap.wins += 1;
                    cap.stat_hp_bonus += 10;
                    cap.stat_damage_bonus += 5;
                    Feature_StrCopy(cap.last_result, sizeof(cap.last_result), "player_died");
                    NmScheduleNextAmbush(&st, nowMs, cap.director_cooldown_scale);
                    _snprintf_s(text, sizeof(text), _TRUNCATE, "NEMESIS: %s prevails", cap.name);
                    _snprintf_s(code, sizeof(code), _TRUNCATE, "win_%s_%d", cap.captain_id, cap.wins);
                } else {
                    cap.escapes += 1;
                    Feature_StrCopy(cap.last_result, sizeof(cap.last_result), result);
                    NmScheduleNextAmbush(&st, nowMs, cap.director_cooldown_scale);
                    _snprintf_s(text, sizeof(text), _TRUNCATE, "NEMESIS: %s escaped", cap.name);
                    _snprintf_s(code, sizeof(code), _TRUNCATE, "escape_%s_%d", cap.captain_id, cap.escapes);
                }
                NmEmitResolution(cap, result, nowMs);
                Feature_Notify("nemesis", "O3-3", code, text, 0xFF5A5A, g_cfg.featureNoticeDurationMs);
                if (strcmp(g_nm.source, "clone") == 0) {
                    Probe_FeatureDespawnClone("nemesis_resolved", wv->active != 0, wv->world_ptr);
                }
                NmClearActive();
                dirty = true;
            }
        }
    }

    // 4) Dispatch / reappearance when no active captain entity and ambush cooldown elapsed.
    if (!g_nm.used) {
        int capIdx = -1;
        if (st.active_id[0]) {
            const int i = NmFindCaptain(&st, st.active_id);
            if (i >= 0 && !NmIsRetired(st.roster[i])) capIdx = i;
        }
        if (capIdx < 0) {
            for (int i = 0; i < st.roster_count && i < FEAT_ROSTER_CAP; ++i) {
                if (!NmIsRetired(st.roster[i]) && strcmp(st.roster[i].status, "active") == 0) {
                    capIdx = i;
                    break;
                }
            }
            if (capIdx >= 0) {
                Feature_StrCopy(st.active_id, sizeof(st.active_id), st.roster[capIdx].captain_id);
                dirty = true;
            }
        }
        if (capIdx >= 0) {
            FeatureNemesisCaptain& cap = st.roster[capIdx];
            bool cdOk = true;
            if (st.next_ambush_utc[0]) {
                int64_t t = 0;
                cdOk = !Feature_ParseUtcMs(st.next_ambush_utc, &t) || nowMs >= t;
            }
            if (cdOk && st.cooldown_until_utc[0]) {
                int64_t t = 0;
                cdOk = !Feature_ParseUtcMs(st.cooldown_until_utc, &t) || nowMs >= t;
            }
            if (cdOk) {
                if (strcmp(g_nmSource, "clone") == 0) {
                    FeatureCloneSpawnResult cr;
                    ZeroMemory(&cr, sizeof(cr));
                    if (Feature_TakeCloneSpawnResult(REQ_CLONE_NEMESIS, &cr)) {
                        if (cr.ok) {
                            ZeroMemory(&g_nm, sizeof(g_nm));
                            g_nm.used = true;
                            Feature_StrCopy(g_nm.captain_id, sizeof(g_nm.captain_id), cap.captain_id);
                            Feature_StrCopy(g_nm.source, sizeof(g_nm.source), "clone");
                            g_nm.entity_ptr = cr.entity_ptr;
                            g_nm.health_ptr = cr.health_ptr;
                            g_nm.kind = cr.kind;
                            g_nm.role = cr.role;
                            g_nm.spawnedMs = nowMs;
                            g_nm.pos[0] = cr.pos[0]; g_nm.pos[1] = cr.pos[1]; g_nm.pos[2] = cr.pos[2];
                            g_nm.distance_m = wv->player_pos_valid ? NmDist3(g_nm.pos, wv->player_pos) : 0.0f;
                            cap.encounters += 1;
                            char iso[FEAT_STR_LONG];
                            Feature_FormatUtcMs(nowMs, iso);
                            Feature_StrCopy(cap.last_spawn_utc, sizeof(cap.last_spawn_utc), iso);
                            Feature_StrCopy(cap.last_seen_utc, sizeof(cap.last_seen_utc), iso);
                            char idE[300], nameE[300], titleE[300], traitE[96], tplE[96];
                            JsonEscape(cap.captain_id, idE, sizeof(idE));
                            JsonEscape(cap.name, nameE, sizeof(nameE));
                            JsonEscape(cap.title, titleE, sizeof(titleE));
                            JsonEscape(cap.trait, traitE, sizeof(traitE));
                            JsonEscape(cap.template_name, tplE, sizeof(tplE));
                            char fields[1536];
                            _snprintf_s(fields, sizeof(fields), _TRUNCATE,
                                        "\"captain_id\":\"%s\",\"source\":\"clone\",\"entity_ptr\":\"0x%08X\","
                                        "\"kind\":%d,\"role\":%d,\"health_ptr\":\"0x%08X\",\"distance_m\":%.3f,"
                                        "\"pos\":[%.3f,%.3f,%.3f],\"encounters\":%d,\"trait\":\"%s\","
                                        "\"template\":\"%s\",\"pool\":\"clone\",\"conscript_template\":\"clone\","
                                        "\"director_mods\":{\"cooldown_scale\":%.3f,"
                                        "\"escort_bonus\":%d},\"cooldown_scale\":%.3f,\"escort_bonus\":%d",
                                        idE, (unsigned)cr.entity_ptr, cr.kind, cr.role,
                                        (unsigned)cr.health_ptr, (double)g_nm.distance_m,
                                        (double)g_nm.pos[0], (double)g_nm.pos[1], (double)g_nm.pos[2],
                                        cap.encounters, traitE, tplE, cap.director_cooldown_scale,
                                        cap.director_escort_bonus, cap.director_cooldown_scale,
                                        cap.director_escort_bonus);
                            Feature_EmitEvent("O3", "O3-2", "nemesis_dispatch", "info", fields);
                            char notice[256], code[192];
                            _snprintf_s(notice, sizeof(notice), _TRUNCATE,
                                        "NEMESIS: %s, %s \xE2\x80\x94 %s", cap.name, cap.title, cap.trait);
                            _snprintf_s(code, sizeof(code), _TRUNCATE, "dispatch_%s_%d",
                                        cap.captain_id, cap.encounters);
                            Feature_Notify("nemesis", "O3-2", code, notice, 0xFF5A5A,
                                           g_cfg.featureNoticeDurationMs);
                            Log_Plain("[Nemesis] dispatch id=%s source=clone encounters=%d entity=0x%08X",
                                      cap.captain_id, cap.encounters, (unsigned)cr.entity_ptr);
                            dirty = true;
                        } else {
                            Log_Plain("[Nemesis] clone spawn failed; retry next tick");
                        }
                    } else if (!Probe_FeatureCloneAlive()) {
                        Feature_BeginCloneSpawn(REQ_CLONE_NEMESIS, wv->world_ptr, wv->player_ptr);
                    }
                } else {
                    int best = -1;
                    float bestDist = 1e9f;
                    for (int s = 0; s < wv->soldier_count && s < FEATURE_MAX_SOLDIERS; ++s) {
                        const FeatureSoldier& so = wv->soldiers[s];
                        if (!so.entity_ptr || !so.health_ptr || !so.has_ai) continue;
                        if (so.entity_ptr == wv->player_ptr) continue;
                        if (wv->clone_ptr && so.entity_ptr == wv->clone_ptr) continue;
                        if (!so.pos_valid || !wv->player_pos_valid) continue;
                        const float d = NmDist3(so.pos, wv->player_pos);
                        if (d < g_cfg.nemesisAmbushMinDistM || d > g_cfg.nemesisAmbushMaxDistM) continue;
                        if (best < 0 || d < bestDist || (d == bestDist && so.entity_ptr < wv->soldiers[best].entity_ptr)) {
                            best = s;
                            bestDist = d;
                        }
                    }
                    // CORE-V3D fallback: no eligible soldier entry -> health-resolvable bound NPC
                    // pool (npc_entries) in the same ambush distance window.
                    bool usedNpcPool = false;
                    if (best < 0) {
                        usedNpcPool = true;
                        for (int n = 0; n < wv->npc_count && n < FEATURE_MAX_NPCS; ++n) {
                            const FeatureSoldier& no = wv->npcs[n];
                            if (!no.entity_ptr || !no.health_ptr) continue;
                            if (no.entity_ptr == wv->player_ptr) continue;
                            if (wv->clone_ptr && no.entity_ptr == wv->clone_ptr) continue;
                            if (!no.pos_valid || !wv->player_pos_valid) continue;
                            const float d = NmDist3(no.pos, wv->player_pos);
                            if (d < g_cfg.nemesisAmbushMinDistM || d > g_cfg.nemesisAmbushMaxDistM) continue;
                            if (best < 0 || d < bestDist || (d == bestDist && no.entity_ptr < wv->npcs[best].entity_ptr)) {
                                best = n;
                                bestDist = d;
                            }
                        }
                    }
                    if (best >= 0) {
                        const FeatureSoldier& so = usedNpcPool ? wv->npcs[best] : wv->soldiers[best];
                        const char* pool = usedNpcPool ? "bound_npc" : "soldier";
                        const char* ctpl = (so.kind == 3) ? "world_soldier"
                                          : (usedNpcPool ? "world_npc" : "world_soldier");
                        ZeroMemory(&g_nm, sizeof(g_nm));
                        g_nm.used = true;
                        Feature_StrCopy(g_nm.captain_id, sizeof(g_nm.captain_id), cap.captain_id);
                        Feature_StrCopy(g_nm.source, sizeof(g_nm.source), "conscript");
                        g_nm.entity_ptr = so.entity_ptr;
                        g_nm.health_ptr = so.health_ptr;
                        g_nm.kind = so.kind;
                        g_nm.role = so.role;
                        g_nm.spawnedMs = nowMs;
                        g_nm.pos[0] = so.pos[0]; g_nm.pos[1] = so.pos[1]; g_nm.pos[2] = so.pos[2];
                        g_nm.distance_m = bestDist;
                        cap.encounters += 1;
                        char iso[FEAT_STR_LONG];
                        Feature_FormatUtcMs(nowMs, iso);
                        Feature_StrCopy(cap.last_spawn_utc, sizeof(cap.last_spawn_utc), iso);
                        Feature_StrCopy(cap.last_seen_utc, sizeof(cap.last_seen_utc), iso);
                        char idE[300], traitE[96], tplE[96];
                        JsonEscape(cap.captain_id, idE, sizeof(idE));
                        JsonEscape(cap.trait, traitE, sizeof(traitE));
                        JsonEscape(cap.template_name, tplE, sizeof(tplE));
                        char fields[1536];
                        _snprintf_s(fields, sizeof(fields), _TRUNCATE,
                                    "\"captain_id\":\"%s\",\"source\":\"conscript\",\"entity_ptr\":\"0x%08X\","
                                    "\"kind\":%d,\"role\":%d,\"health_ptr\":\"0x%08X\",\"distance_m\":%.3f,"
                                    "\"pos\":[%.3f,%.3f,%.3f],\"encounters\":%d,\"trait\":\"%s\","
                                    "\"template\":\"%s\",\"pool\":\"%s\",\"conscript_template\":\"%s\","
                                    "\"director_mods\":{\"cooldown_scale\":%.3f,"
                                    "\"escort_bonus\":%d},\"cooldown_scale\":%.3f,\"escort_bonus\":%d",
                                    idE, (unsigned)so.entity_ptr, so.kind, so.role,
                                    (unsigned)so.health_ptr, (double)bestDist,
                                    (double)so.pos[0], (double)so.pos[1], (double)so.pos[2],
                                    cap.encounters, traitE, tplE, pool, ctpl,
                                    cap.director_cooldown_scale, cap.director_escort_bonus,
                                    cap.director_cooldown_scale, cap.director_escort_bonus);
                        Feature_EmitEvent("O3", "O3-2", "nemesis_dispatch", "info", fields);
                        char notice[256], code[192];
                        _snprintf_s(notice, sizeof(notice), _TRUNCATE,
                                    "NEMESIS: %s, %s \xE2\x80\x94 %s", cap.name, cap.title, cap.trait);
                        _snprintf_s(code, sizeof(code), _TRUNCATE, "dispatch_%s_%d",
                                    cap.captain_id, cap.encounters);
                        Feature_Notify("nemesis", "O3-2", code, notice, 0xFF5A5A,
                                       g_cfg.featureNoticeDurationMs);
                        Log_Plain("[Nemesis] dispatch id=%s source=conscript pool=%s encounters=%d entity=0x%08X dist=%.2f",
                                  cap.captain_id, pool, cap.encounters, (unsigned)so.entity_ptr,
                                  (double)bestDist);
                        dirty = true;
                    }
                }
            }
        }
    }

    g_nmPlayerDeathPending = false;
    g_nmPlayerHpDropPending = false;
    if (dirty) {
        Feature_MarkDirty();
        Feature_MarkPanelDirty();
    }
}

void Nemesis_DescribePanel(const FeatureState* fs, char* out, size_t cap)
{
    if (!out || cap == 0) return;
    if (!fs) { out[0] = 0; return; }
    const FeatureNemesisState& st = fs->nemesis;
    const FeatureNemesisCaptain* pick = nullptr;
    if (st.active_id[0]) {
        const int idx = NmFindCaptain(&st, st.active_id);
        if (idx >= 0 && !NmIsRetired(st.roster[idx])) pick = &st.roster[idx];
    }
    if (!pick) {
        for (int i = 0; i < st.roster_count && i < FEAT_ROSTER_CAP; ++i) {
            if (!NmIsRetired(st.roster[i]) && strcmp(st.roster[i].status, "active") == 0) {
                pick = &st.roster[i];
                break;
            }
        }
    }
    if (!pick) {
        _snprintf_s(out, cap, _TRUNCATE, "Nemesis: none");
        return;
    }
    _snprintf_s(out, cap, _TRUNCATE, "Nemesis: %s - %s (encounters %d)",
                pick->name, pick->trait, pick->encounters);
}

