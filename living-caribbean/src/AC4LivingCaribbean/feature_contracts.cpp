// AC4LivingCaribbean - the contract on land: "Defeat 5 soldiers" (N29g). One offer at a time, no time limit, nothing to wait for.
// Fallen soldiers are read from the health records (hook at 0x019FB4C0) and the list of people around the player (soldier_count.h).
// It fails only when the player dies; giving it up costs nothing. [Features] Contracts_Land=0 takes it out: no offer, no row, no goal.
#include "features.h"
#include "soldier_count.h"
#include "native_ask.h"
#include "native_war.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

void Contracts_Pick(const char* id);
bool Native_RealesOn(); bool Tick_Live(); void Tick_RequestMoney(int amount);
namespace {
const char* const kTmpl = "soldiers";
SoldierCount g_men;
struct Rec { uint32_t hp; int before, after; }; Rec g_rec[64]; int g_recN = 0;
char g_pick[FEAT_STR_LONG] = {};   // the row chosen on the pause page (offer id); empty = the first one, as the hotkeys do
volatile LONG g_goal = -1;         // soldiers down in the contract that is on, -1 = none on

int Find(const FeatureContractsState& cs, const char* id) { for (int i = 0; i < cs.offer_count && i < FEAT_OFFERS_CAP; ++i) if (!strcmp(cs.offers[i].id, id)) return i; return -1; }
void Clear(FeatureContractsState& cs) { cs.active_id[0] = 0; cs.active_accepted_utc[0] = 0; cs.active_deadline_utc[0] = 0; }
void Emit(const char* event, const FeatureContractOffer& o, const char* more)
{
    char idE[300], f[700]; JsonEscape(o.id, idE, sizeof(idE));
    _snprintf_s(f, sizeof(f), _TRUNCATE, "\"id\":\"%s\",\"template\":\"%s\",\"down\":%d%s%s", idE, kTmpl, o.duration_s, more[0] ? "," : "", more); Feature_EmitEvent("O4", "O4-2", event, "info", f);
}
void Tell(const char* check, const char* what, const FeatureContractOffer& o, const char* text) { char code[192]; _snprintf_s(code, sizeof(code), _TRUNCATE, "%s_%s", what, o.id); Feature_Notify("contracts", check, code, text, 0x5AD8FFu, g_cfg.featureNoticeDurationMs); }
void Dirty() { Feature_MarkDirty(); Feature_MarkPanelDirty(); }

void NewOffer(FeatureContractsState& cs)
{
    cs.offer_count = 0; ZeroMemory(cs.offers, sizeof(cs.offers)); if (cs.next_seq <= 0) cs.next_seq = 1;
    FeatureContractOffer& o = cs.offers[0]; _snprintf_s(o.id, sizeof(o.id), _TRUNCATE, "ct-%04d", cs.next_seq++);
    strcpy_s(o.template_name, kTmpl); strcpy_s(o.status, "offered"); strcpy_s(o.target.spec, "soldier");
    Feature_StrCopy(o.title, sizeof(o.title), "Defeat 5 soldiers"); Feature_StrCopy(o.desc, sizeof(o.desc), "Defeat 5 soldiers on land. No time limit."); o.reward = g_cfg.contractsRewardSoldiers; o.duration_s = 0;   // duration_s: soldiers down, kept in the saved state
    cs.offer_count = 1; Emit("contracts_generated", o, ""); Dirty();
}
void End(FeatureContractsState& cs, int i, const char* result, int64_t nowMs, FeatureState* fs)
{
    const FeatureContractOffer o = cs.offers[i]; const bool done = !strcmp(result, "completed"); char text[192], more[160];
    Feature_StrCopy(cs.last_result, sizeof(cs.last_result), result); Feature_FormatUtcMs(nowMs, cs.last_result_utc); Clear(cs);
    if (done) {
        const double mult = Feature_IsEnabled("empire") ? Empire_RewardMult(fs) : 1.0; const int before = cs.credits, pay = (int)(o.reward * mult + 0.5); long long c = (long long)before + pay, l = (long long)cs.credits_lifetime + pay;
        cs.credits = (int)(c < 0 ? 0 : c > 1000000000LL ? 1000000000LL : c); cs.credits_lifetime = (int)(l < 0 ? 0 : l > 1000000000LL ? 1000000000LL : l); ++cs.completed_count;
        const bool paid = Native_RealesOn() && Tick_Live() && pay > 0; if (paid) Tick_RequestMoney(pay);   // real reales through the game tick
        _snprintf_s(more, sizeof(more), _TRUNCATE, "\"reward\":%d,\"paid\":%d", pay, paid ? 1 : 0); Emit("contracts_complete", o, more); _snprintf_s(text, sizeof(text), _TRUNCATE, "Contract done: +%d R", pay); Tell("O4-3", "complete", o, text);
        if (mult != 1.0) Empire_OnEffectConsumed(fs, "contract_reward_mult", mult, "contracts", (double)before, (double)cs.credits);
        FeatureEvent ev; ZeroMemory(&ev, sizeof(ev)); ev.kind = FEV_CONTRACT_COMPLETED; Feature_StrCopy(ev.id, sizeof(ev.id), o.id); Feature_StrCopy(ev.source, sizeof(ev.source), "contract"); Feature_StrCopy(ev.template_name, sizeof(ev.template_name), kTmpl); ev.reward_base = o.reward; ev.reward_mult = mult; Feature_QueueEvent(ev);
    } else {
        ++cs.failed_count; _snprintf_s(more, sizeof(more), _TRUNCATE, "\"reason\":\"%s\"", result); Emit("contracts_fail", o, more); Tell("O4-4", "fail", o, "Contract failed: Defeat 5 soldiers");
        FeatureEvent ev; ZeroMemory(&ev, sizeof(ev)); ev.kind = FEV_CONTRACT_FAILED; Feature_StrCopy(ev.id, sizeof(ev.id), o.id); Feature_StrCopy(ev.template_name, sizeof(ev.template_name), kTmpl); Feature_StrCopy(ev.result, sizeof(ev.result), result); Feature_QueueEvent(ev);
    }
    NewOffer(cs);
}
// at sea, on her deck and in a boarding the crew fights too: whoever falls there is not counted
bool Ashore() { GameNow g; if (Game_Now(&g) && g.boarding) return false; FleetNow f; return !Fleet_Now(&f) || !f.live || f.foot; }
void Look(const FeatureWorldView* wv)
{
    if (!wv->snapshot_valid || !wv->player_pos_valid) return;
    SoldierCount::Man m[SoldierCount::CAP]; int n = 0; memset(m, 0, sizeof(m));
    for (int i = 0; i < wv->npc_count && i < FEATURE_MAX_NPCS && n < SoldierCount::CAP; ++i) {
        const FeatureSoldier& s = wv->npcs[i]; if (!s.health_ptr || !s.pos_valid || s.entity_ptr == wv->player_ptr || !SoldierCount::Fights(s.kind, s.role)) continue;
        const float x = s.pos[0] - wv->player_pos[0], y = s.pos[1] - wv->player_pos[1], z = s.pos[2] - wv->player_pos[2]; m[n].hp = s.health_ptr; m[n++].dist = sqrtf(x * x + y * y + z * z);
    }
    g_men.See(m, n);
}
#ifdef ALC_TESTBUILD
volatile LONG g_listAsk = 0;   // TestCommands=1: "men"
void List(const FeatureWorldView* wv)
{
    if (!InterlockedExchange(&g_listAsk, 0)) return; char f[4000] = "\"men\":["; size_t p = strlen(f); int k = 0;
    for (int i = 0; i < wv->npc_count && i < FEATURE_MAX_NPCS && p < sizeof(f) - 200; ++i) { const FeatureSoldier& s = wv->npcs[i]; if (!s.pos_valid || !s.health_ptr) continue;
        const int w = _snprintf_s(f + p, sizeof(f) - p, _TRUNCATE, "%s[%u,%d,%d,%.1f,%.1f,%.1f,%d]", k++ ? "," : "", (unsigned)s.health_ptr, s.kind, s.role, s.pos[0], s.pos[1], s.pos[2], SoldierCount::Fights(s.kind, s.role) ? 1 : 0); if (w > 0) p += (size_t)w; }
    _snprintf_s(f + p, sizeof(f) - p, _TRUNCATE, "],\"down\":%ld", (long)g_goal); Feature_EmitEvent("O4", "O4-2", "land_men", "info", f);
}
#endif
}  // namespace

void Contracts_ResetRuntime() { g_men.Forget(); g_recN = 0; InterlockedExchange(&g_goal, -1); }
void Contracts_Init(FeatureState* fs, bool)
{
    Contracts_ResetRuntime(); if (!fs) return; FeatureContractsState& cs = fs->contracts;
    if (cs.version <= 0) cs.version = 1; if (cs.seed == 0) cs.seed = g_cfg.contractsSeed; if (cs.next_seq <= 0) cs.next_seq = 1; if (!cs.last_result[0]) Feature_StrCopy(cs.last_result, sizeof(cs.last_result), "none");
    if (cs.offer_count < 0) cs.offer_count = 0; if (cs.offer_count > FEAT_OFFERS_CAP) cs.offer_count = FEAT_OFFERS_CAP;
    // contracts of an older version (kill the marked soldier, survive ...) go away without counting as failed
    const int a = cs.active_id[0] ? Find(cs, cs.active_id) : -1;
    if (g_cfg.contractsLand && a >= 0 && !strcmp(cs.offers[a].template_name, kTmpl)) {
        const FeatureContractOffer keep = cs.offers[a]; ZeroMemory(cs.offers, sizeof(cs.offers)); cs.offers[0] = keep; cs.offer_count = 1;
        if (cs.offers[0].duration_s >= SoldierCount::GOAL) cs.offers[0].duration_s = SoldierCount::GOAL - 1; Feature_StrCopy(cs.offers[0].title, sizeof(cs.offers[0].title), "Defeat 5 soldiers"); cs.offers[0].reward = g_cfg.contractsRewardSoldiers; InterlockedExchange(&g_goal, cs.offers[0].duration_s);
    } else { Clear(cs); cs.offer_count = 0; ZeroMemory(cs.offers, sizeof(cs.offers)); }
    Feature_MarkPanelDirty();
}
void Contracts_OnWorldLeave(FeatureState*) { g_men.Forget(); g_recN = 0; }   // the contract and its count stay
void Contracts_OnHealthRecord(const FeatureHealthRecord& r)
{
    if (r.cand != CAND_HEALTH_SETTER || !r.ok_before || !r.ok_after || r.life_before <= 0 || r.life_after > 0) return;
    if (g_recN < 64) { g_rec[g_recN].hp = r.self_ptr; g_rec[g_recN].before = r.life_before; g_rec[g_recN++].after = r.life_after; }
}
void Contracts_Tick(int64_t nowMs, const FeatureWorldView* wv, FeatureState* fs)
{
    if (!wv || !fs) return; FeatureContractsState& cs = fs->contracts;
    const bool accept = Feature_ConsumeKeyEdge(FEAT_KEY_ACCEPT), drop = Feature_ConsumeKeyEdge(FEAT_KEY_ABANDON); (void)Feature_ConsumeKeyEdge(FEAT_KEY_REJECT);
    if (!g_cfg.contractsLand) { g_recN = 0; return; }
    Look(wv);
#ifdef ALC_TESTBUILD
    List(wv);
#endif
    int a = cs.active_id[0] ? Find(cs, cs.active_id) : -1; if (cs.active_id[0] && a < 0) { Clear(cs); Dirty(); }
    if (a < 0 && cs.offer_count == 0) NewOffer(cs);
    if (a >= 0) {
        FeatureContractOffer& o = cs.offers[a];
        const bool ashore = g_recN > 0 && Ashore();
        for (int i = 0; i < g_recN && o.duration_s < SoldierCount::GOAL; ++i) {
            const float d = g_men.Dist(g_rec[i].hp); const bool mine = ashore && g_men.Fell(g_rec[i].hp, g_rec[i].before, g_rec[i].after); if (mine) ++o.duration_s;
            char more[160]; _snprintf_s(more, sizeof(more), _TRUNCATE, "\"counted\":%d,\"health_ptr\":\"0x%08X\",\"before\":%d,\"dist_m\":%.1f,\"ashore\":%d", mine ? 1 : 0, (unsigned)g_rec[i].hp, g_rec[i].before, d, ashore ? 1 : 0); Emit("contracts_progress", o, more); if (mine) Dirty();
        }
        if (o.duration_s >= SoldierCount::GOAL) { End(cs, a, "completed", nowMs, fs); a = -1; }
        else if (wv->player_hp_valid && wv->player_hp <= 0) { End(cs, a, "player_died", nowMs, fs); a = -1; }
        else if (drop) { o.duration_s = 0; strcpy_s(o.status, "offered"); Emit("contracts_drop", o, ""); Clear(cs); Dirty(); a = -1; }
    } else if (accept && cs.offer_count > 0) {
        int i = g_pick[0] ? Find(cs, g_pick) : 0; if (i < 0) i = 0; FeatureContractOffer& o = cs.offers[i]; o.duration_s = 0; strcpy_s(o.status, "accepted");
        Feature_StrCopy(cs.active_id, sizeof(cs.active_id), o.id); Feature_FormatUtcMs(nowMs, cs.active_accepted_utc); cs.active_deadline_utc[0] = 0; Emit("contracts_accept", o, ""); Tell("O4-2", "accept", o, "Contract accepted: Defeat 5 soldiers"); Dirty(); a = i;
    }
    g_recN = 0; InterlockedExchange(&g_goal, a >= 0 ? cs.offers[a].duration_s : -1);
}
#ifdef ALC_TESTBUILD
bool Contracts_Test(const char* t)   // TestCommands=1: "men" lists the people around, "land_take" and "land_drop" act on the contract
{
    if (!strcmp(t, "men")) { InterlockedExchange(&g_listAsk, 1); return true; }
    if (!strcmp(t, "land_take") || !strcmp(t, "land_drop")) { Contracts_Pick(""); Feature_InjectBoardEdge(t[5] == 't' ? FEAT_KEY_ACCEPT : FEAT_KEY_ABANDON); return true; }
    return false;
}
#endif
void Contracts_Pick(const char* id) { strncpy_s(g_pick, id ? id : "", _TRUNCATE); }
LONG Contracts_SoldiersDown() { return g_goal; }
void Contracts_DescribePanel(const FeatureState*, char* out, size_t cap) { if (!out || !cap) return; const LONG k = g_goal; if (k < 0) _snprintf_s(out, cap, _TRUNCATE, "Contracts: none on land"); else _snprintf_s(out, cap, _TRUNCATE, "Contracts: %ld of 5 soldiers", k); }
