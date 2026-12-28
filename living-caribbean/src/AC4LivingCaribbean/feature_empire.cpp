// AC4LivingCaribbean - CORE-V3 feature module: Empire of the Brotherhood (O5).
// Pure sidecar/director political layer: four seeded territories, influence from resolved contracts
// and hunter kills, flips navy -> brotherhood, and two consumed director effects:
//   heat_decay_mult        consumed by Manhunt calm decay
//   contract_reward_mult   consumed by Contracts reward payout
// No engine memory/region/faction/fort/ship/forge writes.
#include "features.h"

#include <stdio.h>
#include <string.h>

namespace {

struct EmSeed {
    const char* id;
    const char* name;
};

const EmSeed kEmSeeds[] = {
    { "havana", "Havana" },
    { "nassau", "Nassau" },
    { "kingston", "Kingston" },
    { "charlestown", "Charlestown" },
};
const int kEmSeedCount = (int)(sizeof(kEmSeeds) / sizeof(kEmSeeds[0]));

int EmFindTerritory(const FeatureEmpireState* e, const char* id)
{
    if (!e || !id) return -1;
    for (int i = 0; i < e->territory_count && i < FEAT_TERR_CAP; ++i) {
        if (strcmp(e->territories[i].id, id) == 0) return i;
    }
    return -1;
}

int EmConfigSeedIndex(void)
{
    for (int i = 0; i < kEmSeedCount; ++i) {
        if (strcmp(kEmSeeds[i].id, g_cfg.empireCurrentTerritory) == 0) return i;
    }
    return 0;
}

void EmUppercase(const char* in, char* out, size_t cap)
{
    if (!out || cap == 0) return;
    size_t o = 0;
    if (in) {
        for (; *in && o + 1 < cap; ++in) {
            char c = *in;
            if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
            out[o++] = c;
        }
    }
    out[o] = 0;
}

}  // namespace

void Empire_ResetRuntime()
{
    // Empire has no engine/session runtime state; sidecar only.
}

void Empire_EnsureSeeded(FeatureState* fs)
{
    if (!fs) return;
    FeatureEmpireState& e = fs->empire;
    if (e.version <= 0) e.version = 1;
    if (e.territory_count < 0 || e.territory_count > FEAT_TERR_CAP) e.territory_count = 0;
    if (e.territory_count == 0) {
        ZeroMemory(&e.territories, sizeof(e.territories));
        for (int i = 0; i < kEmSeedCount && i < FEAT_TERR_CAP; ++i) {
            FeatureEmpireTerritory& t = e.territories[i];
            Feature_StrCopy(t.id, sizeof(t.id), kEmSeeds[i].id);
            Feature_StrCopy(t.name, sizeof(t.name), kEmSeeds[i].name);
            Feature_StrCopy(t.owner, sizeof(t.owner), "navy");
            t.influence = 0;
            t.flips = 0;
            t.last_flip_utc[0] = 0;
            t.last_flip_by[0] = 0;
            t.heat_decay_mult = 1.0;
            t.contract_reward_mult = 1.0;
        }
        e.territory_count = kEmSeedCount;
        e.current_territory[0] = 0;
    }
    for (int i = 0; i < e.territory_count; ++i) {
        FeatureEmpireTerritory& t = e.territories[i];
        if (t.influence < 0) t.influence = 0;
        if (t.flips < 0) t.flips = 0;
        if (t.owner[0] == 0) Feature_StrCopy(t.owner, sizeof(t.owner), "navy");
        if (t.heat_decay_mult < 0.0 || t.heat_decay_mult > 10.0) t.heat_decay_mult = 1.0;
        if (t.contract_reward_mult < 0.0 || t.contract_reward_mult > 10.0) t.contract_reward_mult = 1.0;
    }
    if (e.current_territory[0] == 0 || EmFindTerritory(&e, e.current_territory) < 0) {
        const int seedIdx = EmConfigSeedIndex();
        const char* pick = (seedIdx >= 0 && seedIdx < kEmSeedCount) ? kEmSeeds[seedIdx].id
                                                                    : e.territories[0].id;
        if (EmFindTerritory(&e, pick) >= 0) Feature_StrCopy(e.current_territory, sizeof(e.current_territory), pick);
        else Feature_StrCopy(e.current_territory, sizeof(e.current_territory), e.territories[0].id);
    }
}

void Empire_Init(FeatureState* fs, bool hadValidFile)
{
    if (!fs) return;
    Empire_ResetRuntime();
    FeatureEmpireState& e = fs->empire;
    if (e.version <= 0) e.version = 1;
    if (e.last_result[0] == 0) Feature_StrCopy(e.last_result, sizeof(e.last_result), "none");
    // Honor the configured cursor for freshly seeded data; loaded data keeps its restored cursor.
    const bool wasEmpty = (e.territory_count == 0);
    if (wasEmpty) {
        // EnsureSeeded picks the configured territory id when valid.
        Feature_StrCopy(e.current_territory, sizeof(e.current_territory), g_cfg.empireCurrentTerritory);
    }
    Empire_EnsureSeeded(fs);
    if (wasEmpty) {
        // Defensive: configured cursor must be a seeded id (EmConfigSeedIndex validated by caller).
        const int seedIdx = EmConfigSeedIndex();
        if (seedIdx >= 0 && seedIdx < kEmSeedCount) {
            Feature_StrCopy(e.current_territory, sizeof(e.current_territory), kEmSeeds[seedIdx].id);
        }
    }

    // empire_state (O5-1)
    char terrList[4096];
    size_t pos = 0;
    terrList[0] = 0;
    for (int i = 0; i < e.territory_count && i < FEAT_TERR_CAP; ++i) {
        const FeatureEmpireTerritory& t = e.territories[i];
        char idE[128], ownerE[128];
        JsonEscape(t.id, idE, sizeof(idE));
        JsonEscape(t.owner, ownerE, sizeof(ownerE));
        _snprintf_s(terrList + pos, sizeof(terrList) - pos, _TRUNCATE,
                    "%s{\"id\":\"%s\",\"owner\":\"%s\",\"influence\":%d,\"flips\":%d,"
                    "\"effects\":{\"heat_decay_mult\":%.3f,\"contract_reward_mult\":%.3f}}",
                    pos ? "," : "", idE, ownerE, t.influence, t.flips,
                    t.heat_decay_mult, t.contract_reward_mult);
        pos = strlen(terrList);
    }
    char idE[128], curE[128];
    JsonEscape(e.current_territory, idE, sizeof(idE));
    char fields[8192];
    _snprintf_s(fields, sizeof(fields), _TRUNCATE,
                "\"territory_count\":%d,\"current_territory\":\"%s\",\"ownership_rev\":%d,"
                "\"territories\":[%s],\"last_result\":\"%s\"",
                e.territory_count, idE, e.ownership_rev, terrList, e.last_result);
    Feature_EmitEvent("O5", "O5-1", "empire_state", "info", fields);
    JsonEscape(e.current_territory, curE, sizeof(curE));
    Log_Plain("[Empire] state territories=%d current=%s rev=%d", e.territory_count,
              e.current_territory, e.ownership_rev);

    if (hadValidFile) {
        char owners[1024];
        size_t op = 0;
        owners[0] = 0;
        for (int i = 0; i < e.territory_count && i < FEAT_TERR_CAP; ++i) {
            char ownerE[128];
            JsonEscape(e.territories[i].owner, ownerE, sizeof(ownerE));
            _snprintf_s(owners + op, sizeof(owners) - op, _TRUNCATE, "%s\"%s\"", op ? "," : "", ownerE);
            op = strlen(owners);
        }
        char rf[2048];
        _snprintf_s(rf, sizeof(rf), _TRUNCATE,
                    "\"territories_count\":%d,\"current_territory\":\"%s\",\"ownership_rev\":%d,"
                    "\"owners\":[%s]",
                    e.territory_count, curE, e.ownership_rev, owners);
        Feature_EmitEvent("O5", "O5-2", "empire_restore", "info", rf);
        Log_Plain("[Empire] restore territories=%d current=%s rev=%d", e.territory_count,
                  e.current_territory, e.ownership_rev);
    }
    Feature_MarkPanelDirty();
}

void Empire_OnWorldLeave(FeatureState* fs)
{
    (void)fs;
}

double Empire_HeatDecayMult(const FeatureState* fs)
{
    if (!fs) return 1.0;
    if (!Feature_IsEnabled("empire")) return 1.0;
    const FeatureEmpireState& e = fs->empire;
    const int idx = EmFindTerritory(&e, e.current_territory);
    if (idx < 0) return 1.0;
    const double v = e.territories[idx].heat_decay_mult;
    if (v < 0.0 || v > 10.0) return 1.0;
    return v;
}

double Empire_RewardMult(const FeatureState* fs)
{
    if (!fs) return 1.0;
    if (!Feature_IsEnabled("empire")) return 1.0;
    const FeatureEmpireState& e = fs->empire;
    const int idx = EmFindTerritory(&e, e.current_territory);
    if (idx < 0) return 1.0;
    const double v = e.territories[idx].contract_reward_mult;
    if (v < 0.0 || v > 10.0) return 1.0;
    return v;
}

void Empire_GetCurrent(const FeatureState* fs, char* idOut, size_t idCap, char* ownerOut, size_t ownerCap)
{
    if (idOut && idCap) idOut[0] = 0;
    if (ownerOut && ownerCap) ownerOut[0] = 0;
    if (!fs) return;
    const FeatureEmpireState& e = fs->empire;
    const int idx = EmFindTerritory(&e, e.current_territory);
    if (idOut && idCap) Feature_StrCopy(idOut, idCap, e.current_territory);
    if (ownerOut && ownerCap) {
        Feature_StrCopy(ownerOut, ownerCap, idx >= 0 ? e.territories[idx].owner : "navy");
    }
}

void Empire_OnEffectConsumed(const FeatureState* fs, const char* effectName, double value,
                             const char* consumedBy, double before, double after)
{
    if (!fs || !effectName) return;
    char id[FEAT_STR_LONG], owner[32];
    Empire_GetCurrent(fs, id, sizeof(id), owner, sizeof(owner));
    const int isHeat = (strcmp(effectName, "heat_decay_mult") == 0);
    const char* check = isHeat ? "O5-3" : "O5-4";
    char idE[256], ownerE[128], effE[64], byE[64];
    JsonEscape(id, idE, sizeof(idE));
    JsonEscape(owner, ownerE, sizeof(ownerE));
    JsonEscape(effectName, effE, sizeof(effE));
    JsonEscape(consumedBy ? consumedBy : "", byE, sizeof(byE));
    char fields[512];
    _snprintf_s(fields, sizeof(fields), _TRUNCATE,
                "\"territory_id\":\"%s\",\"owner\":\"%s\",\"effect\":\"%s\",\"value\":%.3f,"
                "\"consumed_by\":\"%s\",\"sample_before\":%.3f,\"sample_after\":%.3f",
                idE, ownerE, effE, value, byE, before, after);
    Feature_EmitEvent("O5", check, "empire_effect", "info", fields);
    Log_Plain("[Empire] effect territory=%s owner=%s effect=%s value=%.3f consumed_by=%s before=%.3f after=%.3f",
              id, owner, effectName, value, consumedBy ? consumedBy : "", before, after);
}

void Empire_Tick(int64_t nowMs, const FeatureWorldView* wv, FeatureState* fs)
{
    (void)wv;
    if (!fs) return;
    FeatureEmpireState& e = fs->empire;
    if (e.version <= 0) e.version = 1;
    if (e.last_result[0] == 0) Feature_StrCopy(e.last_result, sizeof(e.last_result), "none");
    Empire_EnsureSeeded(fs);
    if (e.territory_count <= 0) return;
    char nowIso[FEAT_STR_LONG];
    Feature_FormatUtcMs(nowMs, nowIso);
    bool changed = false;

    // 1) Territory cursor cycle key (Ctrl+Alt+VK edge).
    if (Feature_ConsumeKeyEdge(FEAT_KEY_EMPIRE_CYCLE)) {
        const int curIdx = EmFindTerritory(&e, e.current_territory);
        const int nextIdx = (curIdx >= 0) ? ((curIdx + 1) % e.territory_count) : 0;
        char from[FEAT_STR_LONG];
        Feature_StrCopy(from, sizeof(from), e.current_territory);
        Feature_StrCopy(e.current_territory, sizeof(e.current_territory), e.territories[nextIdx].id);
        Feature_StrCopy(e.last_result, sizeof(e.last_result), "noop");
        Feature_StrCopy(e.last_result_utc, sizeof(e.last_result_utc), nowIso);
        char fromE[256], toE[256], keyStr[64];
        JsonEscape(from, fromE, sizeof(fromE));
        JsonEscape(e.current_territory, toE, sizeof(toE));
        _snprintf_s(keyStr, sizeof(keyStr), _TRUNCATE, "key_0x%02X", g_cfg.empireCycleKeyVk & 0xFF);
        char fields[512];
        _snprintf_s(fields, sizeof(fields), _TRUNCATE,
                    "\"from\":\"%s\",\"to\":\"%s\",\"key\":\"%s\"", fromE, toE, keyStr);
        Feature_EmitEvent("O5", "O5-1", "empire_select", "info", fields);
        Log_Plain("[Empire] select from=%s to=%s key=%s", from, e.current_territory, keyStr);
        changed = true;
    }

    // 2) Consume resolved feature events from this tick (contracts -> influence, hunter kill -> influence).
    const int evCount = Feature_EventCount();
    for (int i = 0; i < evCount; ++i) {
        const FeatureEvent* ev = Feature_EventAt(i);
        if (!ev) continue;
        const char* source = nullptr;
        int delta = 0;
        if (ev->kind == FEV_CONTRACT_COMPLETED) {
            source = "contract";
            delta = g_cfg.empireInfluencePerContract;
        } else if (ev->kind == FEV_HUNTER_KILLED) {
            source = "hunter_kill";
            delta = g_cfg.empireInfluencePerHunterKill;
        } else {
            continue;
        }
        if (delta <= 0) continue;
        const int idx = EmFindTerritory(&e, e.current_territory);
        if (idx < 0) continue;
        FeatureEmpireTerritory& t = e.territories[idx];
        const int before = t.influence;
        long long afterLL = (long long)before + (long long)delta;
        if (afterLL < 0) afterLL = 0;
        if (afterLL > 1000000000LL) afterLL = 1000000000LL;
        t.influence = (int)afterLL;
        Feature_StrCopy(e.last_result, sizeof(e.last_result), "influence");
        Feature_StrCopy(e.last_result_utc, sizeof(e.last_result_utc), nowIso);
        char tidE[256];
        JsonEscape(t.id, tidE, sizeof(tidE));
        char fields[768];
        _snprintf_s(fields, sizeof(fields), _TRUNCATE,
                    "\"territory_id\":\"%s\",\"source\":\"%s\",\"delta\":%d,\"influence_before\":%d,"
                    "\"after\":%d,\"influence_after\":%d,\"threshold\":%d",
                    tidE, source, delta, before, t.influence, t.influence, g_cfg.empireFlipThreshold);
        Feature_EmitEvent("O5", "O5-2", "empire_influence", "info", fields);
        Log_Plain("[Empire] influence territory=%s source=%s delta=%d before=%d after=%d threshold=%d",
                  t.id, source, delta, before, t.influence, g_cfg.empireFlipThreshold);
        changed = true;
        if (t.owner[0] && strcmp(t.owner, "navy") != 0) continue;

        // 3) Flip any navy territory that reached the threshold.
        const int curIdx = EmFindTerritory(&e, e.current_territory);
        for (int k = 0; k < e.territory_count && k < FEAT_TERR_CAP; ++k) {
            FeatureEmpireTerritory& ft = e.territories[k];
            if (strcmp(ft.owner, "navy") != 0) continue;
            if (ft.influence < g_cfg.empireFlipThreshold) continue;
            Feature_StrCopy(ft.owner, sizeof(ft.owner), "brotherhood");
            ft.flips += 1;
            e.ownership_rev += 1;
            Feature_StrCopy(ft.last_flip_utc, sizeof(ft.last_flip_utc), nowIso);
            Feature_StrCopy(ft.last_flip_by, sizeof(ft.last_flip_by), source);
            ft.heat_decay_mult = (double)g_cfg.empireBrotherhoodHeatDecayMult;
            ft.contract_reward_mult = (double)g_cfg.empireBrotherhoodRewardMult;
            Feature_StrCopy(e.last_result, sizeof(e.last_result), "flip");
            Feature_StrCopy(e.last_result_utc, sizeof(e.last_result_utc), nowIso);
            char ftE[256];
            JsonEscape(ft.id, ftE, sizeof(ftE));
            char ff[768];
            _snprintf_s(ff, sizeof(ff), _TRUNCATE,
                        "\"territory_id\":\"%s\",\"owner_before\":\"navy\",\"owner_after\":\"brotherhood\","
                        "\"influence\":%d,\"ownership_rev\":%d,\"flips\":%d,"
                        "\"effects\":{\"heat_decay_mult\":%.3f,\"contract_reward_mult\":%.3f}",
                        ftE, ft.influence, e.ownership_rev, ft.flips, ft.heat_decay_mult,
                        ft.contract_reward_mult);
            Feature_EmitEvent("O5", "O5-2", "empire_flip", "info", ff);
            char upper[FEAT_STR_TITLE], notice[256];
            EmUppercase(ft.name[0] ? ft.name : ft.id, upper, sizeof(upper));
            _snprintf_s(notice, sizeof(notice), _TRUNCATE, "%s LIBERATED \xE2\x80\x94 Brotherhood control",
                        upper);
            char code[160];
            _snprintf_s(code, sizeof(code), _TRUNCATE, "flip_%s_%d", ft.id, e.ownership_rev);
            Feature_Notify("empire", "O5-2", code, notice, 0x7CFF7Cu, g_cfg.featureNoticeDurationMs);
            Log_Plain("[Empire] flip territory=%s owner=brotherhood influence=%d rev=%d flips=%d",
                      ft.id, ft.influence, e.ownership_rev, ft.flips);
            if (g_cfg.empireShowPanelOnFlip) Feature_RequestShowPanel("flip");
            changed = true;
            (void)curIdx;
        }
    }

    if (changed) {
        Feature_MarkDirty();
        Feature_MarkPanelDirty();
    }
}
