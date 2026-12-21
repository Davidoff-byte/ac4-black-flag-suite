// AC4LivingCaribbean - CORE-V3 feature module: Infinite Contracts - Rumor Mill (O4).
// Pure director logic: deterministic offer generation from Contracts_Seed, accept/abandon hotkey
// edges, target binding from the soldier snapshot, progress from queued health records/timer,
// complete (credits ledger + overlay notice; engine_reward_written:0) and fail paths.
// No inventory/economy/progression writes, no ship/Domino/operator VM, no objective injection.
#include "features.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

namespace {

struct CtRuntime {
    bool targetBound;
    uint32_t targetEntity;
    uint32_t targetHealth;
    int targetKind;
    int targetRole;
    bool targetHpKnown;
    int targetHpLast;
    int targetHpMax;
    bool targetDead;
    bool targetDamagePending;
    int targetDamageBefore;
    int targetDamageAfter;
    bool playerDamagePending;
    int playerDamageBefore;
    int playerDamageAfter;
    bool retaliated;
    bool playerDeathPending;
    int progress;
    int64_t acceptedMs;
    int64_t absentSinceMs;
    int lastPlayerHp;
    bool lastPlayerHpValid;
    int playerHpNow;
    bool playerHpNowValid;
};

CtRuntime g_ct;

uint32_t CtHash32(uint32_t x)
{
    x ^= x >> 16;
    x *= 0x7feb352du;
    x ^= x >> 15;
    x *= 0x846ca68bu;
    x ^= x >> 16;
    return x;
}

float CtDist3(const float a[3], const float b[3])
{
    const float dx = a[0] - b[0];
    const float dy = a[1] - b[1];
    const float dz = a[2] - b[2];
    return sqrtf(dx * dx + dy * dy + dz * dz);
}

const char* CtNumOrNull(int v, bool ok, char* buf, size_t cap)
{
    if (!ok) { strcpy_s(buf, cap, "null"); return buf; }
    _snprintf_s(buf, cap, _TRUNCATE, "%d", v);
    return buf;
}

int CtFindOffer(const FeatureContractsState* cs, const char* id)
{
    if (!cs || !id) return -1;
    for (int i = 0; i < cs->offer_count && i < FEAT_OFFERS_CAP; ++i) {
        if (strcmp(cs->offers[i].id, id) == 0) return i;
    }
    return -1;
}

void CtRemoveOffer(FeatureContractsState* cs, int idx)
{
    if (!cs || idx < 0 || idx >= cs->offer_count) return;
    for (int i = idx; i + 1 < cs->offer_count; ++i) cs->offers[i] = cs->offers[i + 1];
    if (cs->offer_count > 0) cs->offer_count -= 1;
    if (cs->offer_count >= 0 && cs->offer_count < FEAT_OFFERS_CAP) {
        ZeroMemory(&cs->offers[cs->offer_count], sizeof(cs->offers[cs->offer_count]));
    }
}

int CtPickTargetSoldier(const FeatureWorldView* wv, float maxDist, float* distOut)
{
    if (!wv) return -1;
    int best = -1;
    float bestDist = 1e9f;
    for (int s = 0; s < wv->soldier_count && s < FEATURE_MAX_SOLDIERS; ++s) {
        const FeatureSoldier& so = wv->soldiers[s];
        if (!so.entity_ptr || !so.health_ptr || !so.has_ai) continue;
        if (so.entity_ptr == wv->player_ptr) continue;
        if (wv->clone_ptr && so.entity_ptr == wv->clone_ptr) continue;
        if (!so.pos_valid || !wv->player_pos_valid) continue;
        const float d = CtDist3(so.pos, wv->player_pos);
        if (d > maxDist) continue;
        if (best < 0 || d < bestDist || (d == bestDist && so.entity_ptr < wv->soldiers[best].entity_ptr)) {
            best = s;
            bestDist = d;
        }
    }
    if (distOut) *distOut = (best >= 0) ? bestDist : 0.0f;
    return best;
}

void CtResetRuntimeExceptServe(void)
{
    const bool keepServe = false;
    (void)keepServe;
    ZeroMemory(&g_ct, sizeof(g_ct));
}

void CtEmitProgress(const char* id, const char* tmpl, int progress, const char* hpBefore,
                    const char* hpAfter, const char* playerHp, int retaliated, const char* event)
{
    char idE[300], tmplE[96], evE[64];
    JsonEscape(id, idE, sizeof(idE));
    JsonEscape(tmpl ? tmpl : "", tmplE, sizeof(tmplE));
    JsonEscape(event, evE, sizeof(evE));
    char fields[1024];
    _snprintf_s(fields, sizeof(fields), _TRUNCATE,
                "\"id\":\"%s\",\"template\":\"%s\",\"progress\":%d,\"target_hp_before\":%s,"
                "\"target_hp_after\":%s,\"player_hp\":%s,\"retaliated\":%d,\"event\":\"%s\"",
                idE, tmplE, progress, hpBefore ? hpBefore : "null", hpAfter ? hpAfter : "null",
                playerHp ? playerHp : "null", retaliated, evE);
    Feature_EmitEvent("O4", "O4-2", "contracts_progress", "info", fields);
    Log_Plain("[Contracts] progress id=%s event=%s progress=%d target_hp=%s->%s",
              id, event, progress, hpBefore ? hpBefore : "null", hpAfter ? hpAfter : "null");
}

void CtEmitFail(const char* id, const char* tmpl, const char* reason)
{
    char idE[300], tmplE[96], reasonE[128];
    JsonEscape(id, idE, sizeof(idE));
    JsonEscape(tmpl ? tmpl : "", tmplE, sizeof(tmplE));
    JsonEscape(reason, reasonE, sizeof(reasonE));
    char fields[512];
    _snprintf_s(fields, sizeof(fields), _TRUNCATE,
                "\"id\":\"%s\",\"template\":\"%s\",\"reason\":\"%s\",\"active_cleared\":1,\"target_cleared\":1",
                idE, tmplE, reasonE);
    Feature_EmitEvent("O4", "O4-4", "contracts_fail", "info", fields);
    Log_Plain("[Contracts] fail id=%s template=%s reason=%s", id, tmpl ? tmpl : "", reason);
}

void CtFailActive(const char* reason, int64_t nowMs, FeatureState* fs)
{
    if (!fs) return;
    FeatureContractsState& cs = fs->contracts;
    if (cs.active_id[0] == 0) return;
    const int idx = CtFindOffer(&cs, cs.active_id);
    char id[FEAT_STR_LONG], tmpl[32];
    Feature_StrCopy(id, sizeof(id), cs.active_id);
    tmpl[0] = 0;
    if (idx >= 0) Feature_StrCopy(tmpl, sizeof(tmpl), cs.offers[idx].template_name);
    CtEmitFail(id, tmpl, reason);
    cs.failed_count += 1;
    Feature_StrCopy(cs.last_result, sizeof(cs.last_result), reason);
    Feature_FormatUtcMs(nowMs, cs.last_result_utc);
    char code[192], text[192];
    _snprintf_s(code, sizeof(code), _TRUNCATE, "fail_%s_%s", id, reason);
    _snprintf_s(text, sizeof(text), _TRUNCATE, "Contract failed: %s", reason);
    Feature_Notify("contracts", "O4-4", code, text, 0x5AD8FFu, g_cfg.featureNoticeDurationMs);
    if (idx >= 0) CtRemoveOffer(&cs, idx);
    cs.active_id[0] = 0;
    cs.active_accepted_utc[0] = 0;
    cs.active_deadline_utc[0] = 0;
    CtResetRuntimeExceptServe();
    FeatureEvent ev;
    ZeroMemory(&ev, sizeof(ev));
    ev.kind = FEV_CONTRACT_FAILED;
    Feature_StrCopy(ev.id, sizeof(ev.id), id);
    Feature_StrCopy(ev.template_name, sizeof(ev.template_name), tmpl);
    Feature_StrCopy(ev.result, sizeof(ev.result), reason);
    Feature_QueueEvent(ev);
    Feature_MarkDirty();
    Feature_MarkPanelDirty();
}

void CtCompleteActive(int64_t nowMs, FeatureState* fs, const FeatureWorldView* wv)
{
    (void)wv;
    if (!fs) return;
    FeatureContractsState& cs = fs->contracts;
    if (cs.active_id[0] == 0) return;
    const int idx = CtFindOffer(&cs, cs.active_id);
    if (idx < 0) {
        cs.active_id[0] = 0;
        CtResetRuntimeExceptServe();
        Feature_MarkDirty();
        return;
    }
    const FeatureContractOffer offer = cs.offers[idx];
    const int rewardBase = offer.reward;
    const double rewardMult = Feature_IsEnabled("empire") ? Empire_RewardMult(fs) : 1.0;
    int applied = (int)((double)rewardBase * rewardMult + 0.5);
    if (rewardBase >= 0 && applied < 0) applied = 0;
    const int creditsBefore = cs.credits;
    long long afterLL = (long long)creditsBefore + (long long)applied;
    if (afterLL < 0) afterLL = 0;
    if (afterLL > 1000000000LL) afterLL = 1000000000LL;
    cs.credits = (int)afterLL;
    long long lifeLL = (long long)cs.credits_lifetime + (long long)applied;
    if (lifeLL < 0) lifeLL = 0;
    if (lifeLL > 1000000000LL) lifeLL = 1000000000LL;
    cs.credits_lifetime = (int)lifeLL;
    cs.completed_count += 1;
    int64_t acceptedMs = 0;
    if (Feature_ParseUtcMs(cs.active_accepted_utc, &acceptedMs) && acceptedMs > 0 && nowMs >= acceptedMs)
        { /* use parsed */ }
    else acceptedMs = g_ct.acceptedMs;
    long long durationMs = (acceptedMs > 0 && nowMs >= acceptedMs) ? (long long)(nowMs - acceptedMs) : 0LL;
    if (durationMs < 0) durationMs = 0;
    Feature_StrCopy(cs.last_result, sizeof(cs.last_result), "completed");
    Feature_FormatUtcMs(nowMs, cs.last_result_utc);

    char idE[300], tmplE[96];
    JsonEscape(offer.id, idE, sizeof(idE));
    JsonEscape(offer.template_name, tmplE, sizeof(tmplE));
    char fields[1024];
    _snprintf_s(fields, sizeof(fields), _TRUNCATE,
                "\"id\":\"%s\",\"template\":\"%s\",\"reward_base\":%d,\"reward_mult\":%.3f,"
                "\"credits_before\":%d,\"credits_after\":%d,\"duration_ms\":%lld,"
                "\"engine_reward_written\":0",
                idE, tmplE, rewardBase, rewardMult, creditsBefore, cs.credits, durationMs);
    Feature_EmitEvent("O4", "O4-3", "contracts_complete", "info", fields);
    char code[192], text[192];
    _snprintf_s(code, sizeof(code), _TRUNCATE, "complete_%s", offer.id);
    _snprintf_s(text, sizeof(text), _TRUNCATE, "Contract complete: +%d credits", cs.credits - creditsBefore);
    Feature_Notify("contracts", "O4-3", code, text, 0x5AD8FFu, g_cfg.featureNoticeDurationMs);
    if (rewardMult != 1.0) {
        Empire_OnEffectConsumed(fs, "contract_reward_mult", rewardMult, "contracts",
                                (double)creditsBefore, (double)cs.credits);
    }
    Log_Plain("[Contracts] complete id=%s template=%s base=%d mult=%.2f credits=%d->%d engine_reward_written=0",
              offer.id, offer.template_name, rewardBase, rewardMult, creditsBefore, cs.credits);

    FeatureEvent ev;
    ZeroMemory(&ev, sizeof(ev));
    ev.kind = FEV_CONTRACT_COMPLETED;
    Feature_StrCopy(ev.id, sizeof(ev.id), offer.id);
    Feature_StrCopy(ev.source, sizeof(ev.source), "contract");
    Feature_StrCopy(ev.template_name, sizeof(ev.template_name), offer.template_name);
    ev.reward_base = rewardBase;
    ev.reward_mult = rewardMult;
    Feature_QueueEvent(ev);

    CtRemoveOffer(&cs, idx);
    cs.active_id[0] = 0;
    cs.active_accepted_utc[0] = 0;
    cs.active_deadline_utc[0] = 0;
    CtResetRuntimeExceptServe();
    Feature_MarkDirty();
    Feature_MarkPanelDirty();
}

void CtGenerateOffers(int64_t nowMs, FeatureState* fs)
{
    if (!fs) return;
    FeatureContractsState& cs = fs->contracts;
    int count = g_cfg.contractsOffers;
    if (count < 1) count = 1;
    if (count > FEAT_OFFERS_CAP) count = FEAT_OFFERS_CAP;
    if (cs.next_seq <= 0) cs.next_seq = 1;
    if (cs.seed == 0) cs.seed = g_cfg.contractsSeed;
    cs.offer_count = 0;
    ZeroMemory(cs.offers, sizeof(cs.offers));
    char expiresIso[FEAT_STR_LONG];
    Feature_FormatUtcMs(nowMs + (int64_t)g_cfg.contractsExpireSeconds * 1000LL, expiresIso);
    char offJson[4096];
    size_t pos = 0;
    offJson[0] = 0;
    for (int i = 0; i < count; ++i) {
        const int seq = cs.next_seq;
        cs.next_seq += 1;
        const uint32_t roll = CtHash32((uint32_t)cs.seed * 2654435761u ^
                                       (uint32_t)seq * 0x9E3779B1u ^
                                       (uint32_t)i * 0x85EBCA6Bu ^ 0x42A5F00Du);
        const int tplIdx = (int)(roll % 3u);
        const char* tmpl = (tplIdx == 0) ? "assassinate" : (tplIdx == 1 ? "hunt" : "survive");
        const char* title = (tplIdx == 0) ? "Assassinate target"
                            : (tplIdx == 1 ? "Hunt the aggressor" : "Lie low");
        int reward = g_cfg.contractsRewardAssassinate;
        char desc[FEAT_STR_LONG];
        int duration = 0;
        const char* spec = "soldier";
        if (strcmp(tmpl, "hunt") == 0) {
            reward = g_cfg.contractsRewardHunt;
            _snprintf_s(desc, sizeof(desc), _TRUNCATE, "Defeat a soldier after it has damaged you.");
        } else if (strcmp(tmpl, "survive") == 0) {
            reward = g_cfg.contractsRewardSurvive;
            duration = g_cfg.contractsSurviveSeconds;
            spec = "survive";
            _snprintf_s(desc, sizeof(desc), _TRUNCATE, "Stay alive for %d seconds.",
                        g_cfg.contractsSurviveSeconds);
        } else {
            reward = g_cfg.contractsRewardAssassinate;
            _snprintf_s(desc, sizeof(desc), _TRUNCATE, "Defeat the marked soldier.");
        }
        FeatureContractOffer& o = cs.offers[i];
        _snprintf_s(o.id, sizeof(o.id), _TRUNCATE, "ct-%04d", seq);
        Feature_StrCopy(o.template_name, sizeof(o.template_name), tmpl);
        Feature_StrCopy(o.status, sizeof(o.status), "offered");
        Feature_StrCopy(o.title, sizeof(o.title), title);
        Feature_StrCopy(o.desc, sizeof(o.desc), desc);
        o.reward = reward;
        Feature_StrCopy(o.expires_utc, sizeof(o.expires_utc), expiresIso);
        o.duration_s = duration;
        Feature_StrCopy(o.target.spec, sizeof(o.target.spec), spec);
        o.target.entity_ptr = 0;
        o.target.health_ptr = 0;
        o.target.kind = 0;
        o.target.role = 0;
        cs.offer_count = i + 1;
        char idE[300], tmplE[96], expE[300];
        JsonEscape(o.id, idE, sizeof(idE));
        JsonEscape(o.template_name, tmplE, sizeof(tmplE));
        JsonEscape(o.expires_utc, expE, sizeof(expE));
        _snprintf_s(offJson + pos, sizeof(offJson) - pos, _TRUNCATE,
                    "%s{\"id\":\"%s\",\"template\":\"%s\",\"reward\":%d,\"roll\":%u,\"expires_utc\":\"%s\"}",
                    pos ? "," : "", idE, tmplE, o.reward, (unsigned)roll, expE);
        pos = strlen(offJson);
    }
    Feature_FormatUtcMs(nowMs, cs.offers_refresh_utc);
    char fields[5120];
    _snprintf_s(fields, sizeof(fields), _TRUNCATE,
                "\"seed\":%d,\"next_seq\":%d,\"count\":%d,\"offers\":[%s]",
                cs.seed, cs.next_seq, cs.offer_count, offJson);
    Feature_EmitEvent("O4", "O4-1", "contracts_generated", "info", fields);
    Log_Plain("[Contracts] generated seed=%d next_seq=%d count=%d", cs.seed, cs.next_seq,
              cs.offer_count);
    char code[128];
    _snprintf_s(code, sizeof(code), _TRUNCATE, "offers_%d", cs.next_seq);
    Feature_Notify("contracts", "O4-1", code, "New contract offers available",
                   0x5AD8FFu, g_cfg.featureNoticeDurationMs);
    Feature_MarkDirty();
    Feature_MarkPanelDirty();
}

void CtEmitError(const char* code, const char* detail, const char* offerId)
{
    char cE[128], dE[512], idE[300];
    JsonEscape(code ? code : "", cE, sizeof(cE));
    JsonEscape(detail ? detail : "", dE, sizeof(dE));
    JsonEscape(offerId ? offerId : "", idE, sizeof(idE));
    char fields[1024];
    if (offerId && offerId[0]) {
        _snprintf_s(fields, sizeof(fields), _TRUNCATE,
                    "\"offer_id\":\"%s\",\"code\":\"%s\",\"detail\":\"%s\"", idE, cE, dE);
    } else {
        _snprintf_s(fields, sizeof(fields), _TRUNCATE, "\"code\":\"%s\",\"detail\":\"%s\"", cE, dE);
    }
    Feature_EmitEvent("O4", "O4-2", "contracts_error", "error", fields);
    Log_Plain("[Contracts] error code=%s detail=%s", code ? code : "", detail ? detail : "");
}

bool CtOfferExpired(const FeatureContractOffer& o, int64_t nowMs)
{
    int64_t exp = 0;
    if (!o.expires_utc[0]) return false;
    if (!Feature_ParseUtcMs(o.expires_utc, &exp)) return false;
    return nowMs >= exp;
}

}  // namespace

void Contracts_ResetRuntime()
{
    ZeroMemory(&g_ct, sizeof(g_ct));
}

void Contracts_Init(FeatureState* fs, bool hadValidFile)
{
    Contracts_ResetRuntime();
    if (!fs) return;
    FeatureContractsState& cs = fs->contracts;
    if (cs.version <= 0) cs.version = 1;
    if (cs.seed == 0) cs.seed = g_cfg.contractsSeed;
    if (cs.next_seq <= 0) cs.next_seq = 1;
    if (cs.last_result[0] == 0) Feature_StrCopy(cs.last_result, sizeof(cs.last_result), "none");
    if (cs.offer_count < 0) cs.offer_count = 0;
    if (cs.offer_count > FEAT_OFFERS_CAP) cs.offer_count = FEAT_OFFERS_CAP;
    for (int i = 0; i < cs.offer_count; ++i) {
        FeatureContractOffer& o = cs.offers[i];
        if (o.status[0] == 0) Feature_StrCopy(o.status, sizeof(o.status), "offered");
        if (o.target.spec[0] == 0) Feature_StrCopy(o.target.spec, sizeof(o.target.spec), "soldier");
    }
    // Restore runtime session pointers for an accepted offer (pointers were zeroed on load; target
    // templates re-acquire an eligible soldier on the next tick or fail target_lost).
    Feature_ParseUtcMs(cs.active_accepted_utc, &g_ct.acceptedMs);
    if (hadValidFile) {
        char fields[768];
        _snprintf_s(fields, sizeof(fields), _TRUNCATE,
                    "\"offers_count\":%d,\"active_id\":\"%s\",\"credits\":%d,\"seed\":%d,"
                    "\"completed_count\":%d,\"failed_count\":%d",
                    cs.offer_count, cs.active_id, cs.credits, cs.seed, cs.completed_count,
                    cs.failed_count);
        Feature_EmitEvent("O4", "O4-5", "contracts_restore", "info", fields);
        Log_Plain("[Contracts] restore offers=%d active=%s credits=%d seed=%d completed=%d failed=%d",
                  cs.offer_count, cs.active_id, cs.credits, cs.seed, cs.completed_count,
                  cs.failed_count);
    }
    Feature_MarkPanelDirty();
}

void Contracts_OnWorldLeave(FeatureState* fs)
{
    if (!fs) return;
    FeatureContractsState& cs = fs->contracts;
    if (cs.active_id[0]) {
        const int idx = CtFindOffer(&cs, cs.active_id);
        const bool isSurvive = (idx >= 0 && strcmp(cs.offers[idx].template_name, "survive") == 0);
        if (!isSurvive) {
            CtFailActive("target_lost", Feature_NowUtcMs(), fs);
        } else {
            g_ct.targetBound = false;
            g_ct.targetDamagePending = false;
            g_ct.playerDamagePending = false;
            g_ct.playerDeathPending = false;
            g_ct.lastPlayerHpValid = false;
            g_ct.absentSinceMs = 0;
        }
    }
    g_ct.targetDamagePending = false;
    g_ct.playerDamagePending = false;
    g_ct.playerDeathPending = false;
    g_ct.lastPlayerHpValid = false;
}

void Contracts_OnHealthRecord(const FeatureHealthRecord& rec)
{
    if (rec.cand == CAND_HEALTH_SETTER) {
        if (!g_ct.targetBound || rec.self_ptr != g_ct.targetHealth) return;
        if (!rec.ok_after) return;
        const int newHp = rec.life_after;
        int prevHp = newHp;
        if (g_ct.targetHpKnown) prevHp = g_ct.targetHpLast;
        else if (rec.ok_before) prevHp = rec.life_before;
        if (newHp < prevHp) {
            if (!g_ct.targetDamagePending) g_ct.targetDamageBefore = prevHp;
            g_ct.targetDamageAfter = newHp;
            g_ct.targetDamagePending = true;
        } else if (!g_ct.targetHpKnown) {
            if (!g_ct.targetDamagePending) {
                g_ct.targetDamageBefore = newHp;
                g_ct.targetDamageAfter = newHp;
            }
            if (newHp <= 0) g_ct.targetDamagePending = true;
        } else if (newHp <= 0 && !g_ct.targetDamagePending) {
            g_ct.targetDamageBefore = g_ct.targetHpLast;
            g_ct.targetDamageAfter = 0;
            g_ct.targetDamagePending = true;
        }
        g_ct.targetHpLast = newHp;
        g_ct.targetHpKnown = true;
        if (rec.ok_max && rec.max_life > 0) g_ct.targetHpMax = rec.max_life;
        if (newHp <= 0) g_ct.targetDead = true;
    } else if (rec.cand == CAND_PLAYER_HEALTH_SETTER) {
        if (rec.ok_after && rec.life_after <= 0) g_ct.playerDeathPending = true;
        if (rec.ok_before && rec.ok_after && rec.life_after < rec.life_before) {
            g_ct.playerDamagePending = true;
            g_ct.playerDamageBefore = rec.life_before;
            g_ct.playerDamageAfter = rec.life_after;
            if (g_ct.targetBound) g_ct.retaliated = true;
        }
    }
}

void Contracts_Tick(int64_t nowMs, const FeatureWorldView* wv, FeatureState* fs)
{
    if (!wv || !fs) return;
    FeatureContractsState& cs = fs->contracts;
    if (cs.version <= 0) cs.version = 1;
    if (cs.seed == 0) cs.seed = g_cfg.contractsSeed;
    if (cs.next_seq <= 0) cs.next_seq = 1;
    if (cs.last_result[0] == 0) Feature_StrCopy(cs.last_result, sizeof(cs.last_result), "none");
    if (cs.active_id[0] == 0) CtResetRuntimeExceptServe();
    bool dirty = false;

    // Player HP poll -> damage/death pending.
    if (wv->player_hp_valid) {
        if (g_ct.lastPlayerHpValid && wv->player_hp < g_ct.lastPlayerHp) {
            g_ct.playerDamagePending = true;
            g_ct.playerDamageBefore = g_ct.lastPlayerHp;
            g_ct.playerDamageAfter = wv->player_hp;
            if (cs.active_id[0]) g_ct.retaliated = true;
        }
        if (wv->player_hp <= 0) g_ct.playerDeathPending = true;
        g_ct.lastPlayerHp = wv->player_hp;
        g_ct.lastPlayerHpValid = true;
        g_ct.playerHpNow = wv->player_hp;
        g_ct.playerHpNowValid = true;
    } else {
        g_ct.playerHpNowValid = false;
    }

    const bool acceptEdge = Feature_ConsumeKeyEdge(FEAT_KEY_ACCEPT);
    const bool abandonEdge = Feature_ConsumeKeyEdge(FEAT_KEY_ABANDON);
    const bool rejectEdge = Feature_ConsumeKeyEdge(FEAT_KEY_REJECT);

    // Drop expired offered offers (accepted active offer handled below by deadline logic).
    {
        int i = 0;
        while (i < cs.offer_count) {
            if (strcmp(cs.offers[i].status, "offered") == 0 && CtOfferExpired(cs.offers[i], nowMs)) {
                CtRemoveOffer(&cs, i);
                dirty = true;
                continue;
            }
            ++i;
        }
    }

    // Reject edge (CORE-V5 contracts board): drop the first valid offered offer; a fresh set is generated when none is left.
    if (rejectEdge) {
        int pick = -1;
        for (int i = 0; i < cs.offer_count && i < FEAT_OFFERS_CAP; ++i)
            if (strcmp(cs.offers[i].status, "offered") == 0 && !CtOfferExpired(cs.offers[i], nowMs)) { pick = i; break; }
        if (pick < 0) {
            CtEmitError("no_offer", "reject refused: no valid offered contract", "");
        } else {
            char fields[512], idE[300], tmplE[96];
            JsonEscape(cs.offers[pick].id, idE, sizeof(idE));
            JsonEscape(cs.offers[pick].template_name, tmplE, sizeof(tmplE));
            _snprintf_s(fields, sizeof(fields), _TRUNCATE, "\"id\":\"%s\",\"template\":\"%s\",\"left\":%d", idE, tmplE, cs.offer_count - 1);
            Feature_EmitEvent("O4", "O4-2", "contracts_reject", "info", fields);
            CtRemoveOffer(&cs, pick);
            dirty = true;
        }
    }

    // Generate offers when none exist and no active contract.
    if (cs.active_id[0] == 0 && cs.offer_count == 0) {
        CtGenerateOffers(nowMs, fs);
        dirty = true;
    }

    // Accept key edge: first offered valid offer.
    if (acceptEdge) {
        if (cs.active_id[0]) {
            CtEmitError("active_exists", "accept ignored: a contract is already active", "");
        } else {
            int pick = -1;
            for (int i = 0; i < cs.offer_count && i < FEAT_OFFERS_CAP; ++i) {
                if (strcmp(cs.offers[i].status, "offered") == 0 && !CtOfferExpired(cs.offers[i], nowMs)) {
                    pick = i;
                    break;
                }
            }
            if (pick < 0) {
                CtEmitError("no_offer", "accept refused: no valid offered contract", "");
            } else {
                FeatureContractOffer& o = cs.offers[pick];
                const bool isSurvive = (strcmp(o.template_name, "survive") == 0);
                bool canAccept = true;
                int targetIdx = -1;
                float targetDist = 0.0f;
                if (!isSurvive) {
                    targetIdx = CtPickTargetSoldier(wv, g_cfg.contractsTargetMaxDistM, &targetDist);
                    if (targetIdx < 0) {
                        char detail[256];
                        _snprintf_s(detail, sizeof(detail), _TRUNCATE,
                                    "accept refused: no eligible soldier within %.1f m; offer remains offered",
                                    (double)g_cfg.contractsTargetMaxDistM);
                        CtEmitError("no_target", detail, o.id);
                        canAccept = false;
                    }
                }
                if (canAccept) {
                    Feature_StrCopy(o.status, sizeof(o.status), "accepted");
                    Feature_StrCopy(cs.active_id, sizeof(cs.active_id), o.id);
                    Feature_FormatUtcMs(nowMs, cs.active_accepted_utc);
                    CtResetRuntimeExceptServe();
                    g_ct.acceptedMs = nowMs;
                    g_ct.retaliated = false;
                    g_ct.progress = 0;
                    if (isSurvive) {
                        o.duration_s = g_cfg.contractsSurviveSeconds;
                        Feature_FormatUtcMs(nowMs + (int64_t)g_cfg.contractsSurviveSeconds * 1000LL,
                                            cs.active_deadline_utc);
                        o.target.entity_ptr = 0;
                        o.target.health_ptr = 0;
                        o.target.kind = 0;
                        o.target.role = 0;
                    } else {
                        const FeatureSoldier& so = wv->soldiers[targetIdx];
                        Feature_StrCopy(o.target.spec, sizeof(o.target.spec), "soldier");
                        o.target.entity_ptr = so.entity_ptr;
                        o.target.health_ptr = so.health_ptr;
                        o.target.kind = so.kind;
                        o.target.role = so.role;
                        g_ct.targetBound = true;
                        g_ct.targetEntity = so.entity_ptr;
                        g_ct.targetHealth = so.health_ptr;
                        g_ct.targetKind = so.kind;
                        g_ct.targetRole = so.role;
                        g_ct.absentSinceMs = 0;
                        if (o.expires_utc[0]) {
                            Feature_StrCopy(cs.active_deadline_utc, sizeof(cs.active_deadline_utc),
                                            o.expires_utc);
                        } else {
                            Feature_FormatUtcMs(nowMs + (int64_t)g_cfg.contractsExpireSeconds * 1000LL,
                                                cs.active_deadline_utc);
                        }
                        (void)targetDist;
                    }
                    char idE[300], tmplE[96], dlE[300];
                    JsonEscape(o.id, idE, sizeof(idE));
                    JsonEscape(o.template_name, tmplE, sizeof(tmplE));
                    JsonEscape(cs.active_deadline_utc, dlE, sizeof(dlE));
                    char fields[1024];
                    _snprintf_s(fields, sizeof(fields), _TRUNCATE,
                                "\"id\":\"%s\",\"template\":\"%s\",\"target\":{\"entity_ptr\":\"0x%08X\","
                                "\"health_ptr\":\"0x%08X\",\"kind\":%d,\"role\":%d},\"active_id\":\"%s\","
                                "\"deadline_utc\":\"%s\"",
                                idE, tmplE, (unsigned)o.target.entity_ptr,
                                (unsigned)o.target.health_ptr, o.target.kind, o.target.role, idE, dlE);
                    Feature_EmitEvent("O4", "O4-2", "contracts_accept", "info", fields);
                    char code[192], text[256];
                    _snprintf_s(code, sizeof(code), _TRUNCATE, "accept_%s", o.id);
                    _snprintf_s(text, sizeof(text), _TRUNCATE, "Contract accepted: %s", o.title);
                    Feature_Notify("contracts", "O4-2", code, text, 0x5AD8FFu,
                                   g_cfg.featureNoticeDurationMs);
                    Log_Plain("[Contracts] accept id=%s template=%s target_entity=0x%08X target_health=0x%08X",
                              o.id, o.template_name, (unsigned)o.target.entity_ptr,
                              (unsigned)o.target.health_ptr);
                    dirty = true;
                }
            }
        }
    }

    // Abandon key edge: fail the active contract.
    if (abandonEdge) {
        if (cs.active_id[0]) {
            CtFailActive("abandoned", nowMs, fs);
            dirty = true;
        } else {
            CtEmitError("no_active", "abandon ignored: no active contract", "");
        }
    }

    // Active contract progress.
    if (cs.active_id[0]) {
        const int idx = CtFindOffer(&cs, cs.active_id);
        if (idx < 0) {
            CtEmitError("active_offer_missing", "active contract offer missing in offers list", cs.active_id);
            cs.active_id[0] = 0;
            cs.active_deadline_utc[0] = 0;
            cs.active_accepted_utc[0] = 0;
            CtResetRuntimeExceptServe();
            dirty = true;
        } else {
            FeatureContractOffer& o = cs.offers[idx];
            const bool isSurvive = (strcmp(o.template_name, "survive") == 0);
            char pbuf[32], tbufBefore[32], tbufAfter[32];
            const char* playerHpStr = CtNumOrNull(g_ct.playerHpNow, g_ct.playerHpNowValid,
                                                  pbuf, sizeof(pbuf));
            if (isSurvive) {
                int64_t deadlineMs = 0;
                if (!Feature_ParseUtcMs(cs.active_deadline_utc, &deadlineMs) || deadlineMs <= 0) {
                    int64_t acc = 0;
                    if (Feature_ParseUtcMs(cs.active_accepted_utc, &acc)) deadlineMs = acc + (int64_t)g_cfg.contractsSurviveSeconds * 1000LL;
                }
                if (g_ct.playerDeathPending || (wv->player_hp_valid && wv->player_hp <= 0)) {
                    CtFailActive("player_died", nowMs, fs);
                    dirty = true;
                } else if (deadlineMs > 0 && nowMs >= deadlineMs) {
                    CtCompleteActive(nowMs, fs, wv);
                    dirty = true;
                } else {
                    int64_t acc = 0;
                    if (!Feature_ParseUtcMs(cs.active_accepted_utc, &acc)) acc = nowMs;
                    int elapsed = (nowMs > acc) ? (int)((nowMs - acc) / 1000LL) : 0;
                    if (elapsed < 0) elapsed = 0;
                    g_ct.progress = elapsed;
                    CtEmitProgress(o.id, o.template_name, elapsed, "0", "0", playerHpStr,
                                   g_ct.retaliated ? 1 : 0, "timer");
                }
            } else {
                // Restored/loaded accepted target templates have zeroed session pointers -> reacquire.
                if (o.target.entity_ptr == 0 && o.target.health_ptr == 0) {
                    const int pick = CtPickTargetSoldier(wv, g_cfg.contractsTargetMaxDistM, nullptr);
                    if (pick < 0) {
                        CtFailActive("target_lost", nowMs, fs);
                        dirty = true;
                    } else {
                        const FeatureSoldier& so = wv->soldiers[pick];
                        Feature_StrCopy(o.target.spec, sizeof(o.target.spec), "soldier");
                        o.target.entity_ptr = so.entity_ptr;
                        o.target.health_ptr = so.health_ptr;
                        o.target.kind = so.kind;
                        o.target.role = so.role;
                        dirty = true;
                    }
                }
                if (cs.active_id[0]) {
                    if (!g_ct.targetBound && (o.target.entity_ptr || o.target.health_ptr)) {
                        g_ct.targetBound = true;
                        g_ct.targetEntity = o.target.entity_ptr;
                        g_ct.targetHealth = o.target.health_ptr;
                        g_ct.targetKind = o.target.kind;
                        g_ct.targetRole = o.target.role;
                    }
                    const bool targetKilled = g_ct.targetDead ||
                        (g_ct.targetHpKnown && g_ct.targetHpLast <= 0) ||
                        (g_ct.targetDamagePending && g_ct.targetDamageAfter <= 0);
                    if (g_ct.playerDeathPending || (wv->player_hp_valid && wv->player_hp <= 0)) {
                        CtFailActive("player_died", nowMs, fs);
                        dirty = true;
                    } else if (targetKilled) {
                        const int before = g_ct.targetDamagePending ? g_ct.targetDamageBefore
                                          : (g_ct.targetHpKnown ? g_ct.targetHpLast : 0);
                        _snprintf_s(tbufBefore, sizeof(tbufBefore), _TRUNCATE, "%d", before);
                        strcpy_s(tbufAfter, sizeof(tbufAfter), "0");
                        g_ct.progress = 100;
                        g_ct.targetDamagePending = false;
                        CtEmitProgress(o.id, o.template_name, g_ct.progress, tbufBefore, tbufAfter,
                                       playerHpStr, g_ct.retaliated ? 1 : 0, "target_killed");
                        CtCompleteActive(nowMs, fs, wv);
                        dirty = true;
                    } else {
                        bool progressed = false;
                        if (g_ct.targetDamagePending) {
                            g_ct.progress += 1;
                            g_ct.targetDamagePending = false;
                            _snprintf_s(tbufBefore, sizeof(tbufBefore), _TRUNCATE, "%d", g_ct.targetDamageBefore);
                            _snprintf_s(tbufAfter, sizeof(tbufAfter), _TRUNCATE, "%d", g_ct.targetDamageAfter);
                            CtEmitProgress(o.id, o.template_name, g_ct.progress, tbufBefore, tbufAfter,
                                           playerHpStr, g_ct.retaliated ? 1 : 0, "target_damaged");
                            progressed = true;
                        }
                        if (g_ct.playerDamagePending) {
                            g_ct.playerDamagePending = false;
                            CtEmitProgress(o.id, o.template_name, g_ct.progress, "0", "0",
                                           playerHpStr, g_ct.retaliated ? 1 : 0, "player_damaged");
                            progressed = true;
                        }
                        // Target liveness: absent from snapshot for > TargetLostSeconds -> target_lost.
                        if (cs.active_id[0] && wv->snapshot_valid) {
                            bool present = false;
                            for (int s = 0; s < wv->soldier_count && s < FEATURE_MAX_SOLDIERS; ++s) {
                                if (wv->soldiers[s].entity_ptr == g_ct.targetEntity) { present = true; break; }
                            }
                            if (present) {
                                g_ct.absentSinceMs = 0;
                            } else {
                                if (g_ct.absentSinceMs == 0) g_ct.absentSinceMs = nowMs;
                                else if (nowMs >= g_ct.absentSinceMs &&
                                         nowMs - g_ct.absentSinceMs >=
                                             (int64_t)g_cfg.contractsTargetLostSeconds * 1000LL) {
                                    CtFailActive("target_lost", nowMs, fs);
                                    dirty = true;
                                }
                            }
                        }
                        // Deadline expiry for active target template.
                        if (cs.active_id[0] && cs.active_deadline_utc[0]) {
                            int64_t deadlineMs = 0;
                            if (Feature_ParseUtcMs(cs.active_deadline_utc, &deadlineMs) &&
                                deadlineMs > 0 && nowMs >= deadlineMs) {
                                CtFailActive("timeout", nowMs, fs);
                                dirty = true;
                            }
                        }
                        if (progressed) dirty = true;
                    }
                }
            }
        }
    }

    g_ct.targetDamagePending = false;
    g_ct.playerDamagePending = false;
    g_ct.playerDeathPending = false;

    if (dirty) {
        Feature_MarkDirty();
        Feature_MarkPanelDirty();
    }
}

void Contracts_DescribePanel(const FeatureState* fs, char* out, size_t cap)
{
    if (!out || cap == 0) return;
    if (!fs) { out[0] = 0; return; }
    const FeatureContractsState& cs = fs->contracts;
    if (cs.active_id[0] == 0) {
        _snprintf_s(out, cap, _TRUNCATE, "Contracts: %d offers / active none", cs.offer_count);
        return;
    }
    const int idx = CtFindOffer(&cs, cs.active_id);
    const char* tmpl = (idx >= 0) ? cs.offers[idx].template_name : "?";
    _snprintf_s(out, cap, _TRUNCATE, "Contracts: %d offers / active %s %s progress %d",
                cs.offer_count, cs.active_id, tmpl, g_ct.progress);
}

