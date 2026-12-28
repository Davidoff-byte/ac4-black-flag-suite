// AC4LivingCaribbean CORE-V5 N7 - a game-thread tick for engine calls ([Native] GameTick, default 0).
//
// Why: the N6 thread probe (oracles/results/N6-v1.md) showed our pad-poll and menu hooks run on 4+ job threads each,
// never on the HumanUpdate thread where the engine's own setters run (bf-coop OnFrame does hull/spawn work there).
// Route (AC4-SDK docs/v2/re/coop-classes.md, re-read 2026-12-21 from the AC4-ALC exe): Human primary vtable 0x026EBBB0,
// slot 14 at 0x026EBBE8 = 0x016FA7D0 (Human update: thiscall, no stack argument, plain retn; reached only through
// that slot). We swap that one shared slot (a data word, not code: the inline detours inside the function, the test
// pilot's and Community Patches', keep running) and call the original first. Only when `this` is the player do we run
// our queued engine work, at most once per frame, outside any __try (the engine calls may take locks).
// The swap is refused unless the slot holds exactly 0x016FA7D0 (another mod already owns it otherwise).
#include "native_fx.h"
#include "common.h"
#include "native_world_menu.h"
#include "native_ask.h"
#include "crash.h"
#include <math.h>
#include "../overlay/overlay_api.h"

#include <stdio.h>
#include <string.h>

void Native_Emit(const char* event, const char* outcome, const char* fields);

namespace {

const uintptr_t kSlot = 0x026EBBE8u;
const uintptr_t kHumanUpdate = 0x016FA7D0u;
volatile LONG g_lookWorld = 0, g_lookPlayer = 0, g_lookMgr = 0, g_lookAt = 0;
volatile LONG g_installed = 0;
volatile LONG g_playerTicks = 0;
volatile LONG g_lastPlayer = 0;
volatile LONG g_allCalls = 0;   // every Human update through our slot (any Human)

// ---- money (ActionMoney::Execute 0x010A8280, static read 2026-12-21) ---------------------------------------------
// holder = [[entity+0xE8]+0x1C] (sub_6F5F70); getter 0x019DB9B0 thiscall(&holder, kind, int* out) ret 8 (kind 1 =
// money, Community Patches Cheats AdjustResource type 1); changer 0x019DB360 thiscall(&holder, amount, 1, 1, 0, 1)
// ret 0x14 (ActionMoney mode 2 / sub 0). Whether 0x019DB360 adds or takes is measured by money_test.
const uintptr_t kMoneyGet = 0x019DB9B0u;
const uintptr_t kMoneyChange = 0x019DB360u;
volatile LONG g_moneyReq = 0;      // pending payout sum (adds; 0 = none)
volatile LONG g_chargeReq = 0;     // pending charge (> 0), one at a time
volatile float g_repairTo = 1.0f; volatile LONG g_takeReq = 0, g_repairReq = 0;   // N28: money to take (never more than there is), the Jackdaw to mend
volatile LONG g_chargeResult = 0;  // 0 none/pending, 1 paid, -1 not enough reales, -2 no purse
volatile LONG g_purse = -1;        // last balance read on the game tick (about 1 Hz), -1 unknown
DWORD g_lastPurseRead = 0;
volatile LONG g_moneyTestArmed = 0;
int g_moneyTestAmount = 0;
#ifdef ALC_TESTBUILD
// ---- N8 assist, a test tool since N29s (not in a release): nearest AI ship's hull to a share of its max --------------------
// Port of co-op ShipHurtFire (bf-coop ref/AC4Coop-sail/src/phase1.cpp:6472-6540, live: ops/evidence/
// ship-hull-live-write-2026-11-21.md): ent -> GcLShip via 0x01038330 cdecl(ent, 0); vtable gate 0x026A34E8; hull +0xD0,
// max +0xB4; damage entry 0x01225A10 thiscall(gcl, float) (GcLShip vt +0x12C thunk, read 2026-12-21), then the +0xD4
// regen cap held at the target. On the game tick, outside any __try (the setter dispatches the statechart).
volatile LONG g_assistReq = 0;      // permille to apply (1..1000), 0 none
const int g_assistRangeM = 400;
#endif
// N12: tougher hull for a returning captain's ship: max *= pct/100 via the max-hull setter 0x0121F2F0 (GcLShip vt +0x130:
// [this+0xB4] = max(a, 1.0); read 2026-12-22; co-op WriteShipHullMax), then the hull to the new max via 0x01225A10.
volatile LONG g_toughEnt = 0, g_toughPct = 0;
}  // namespace
bool Fleet_Want();
void Hunt_GameTick();   // native_hunt.cpp
void Fleet_GameTick(uint32_t player);
extern bool g_fleetsOn;
void Sea_NoteTick();
bool Sea_Want();
void Sea_GameTick();
bool Ui_Want();
void Ui_GameTick();
namespace {
DWORD g_firstTickAt = 0;

bool Rd(uintptr_t a, void* o, size_t n) { __try { memcpy(o, (const void*)a, n); return true; } __except (EXCEPTION_EXECUTE_HANDLER) { return false; } }
uint32_t Rd32(uintptr_t a) { uint32_t v = 0; Rd(a, &v, 4); return v; }

uint32_t MoneyHolder(uint32_t player)
{
    const uint32_t a = player ? Rd32(player + 0xE8) : 0;
    return a ? Rd32(a + 0x1C) : 0;
}

int MoneyRead(uint32_t holder, int* out)
{
    uint32_t h = holder; int v = -1;
    const int r = ((int(__thiscall*)(uint32_t*, int, int*))kMoneyGet)(&h, 1, &v);
    *out = v;
    return r;
}

void RunMoney(uint32_t player, int amount, const char* why)
{
    const uint32_t holder = MoneyHolder(player);
    char f[256];
    if (!holder) { _snprintf_s(f, sizeof(f), _TRUNCATE, "\"why\":\"%s\",\"amount\":%d,\"reason\":\"no holder\"", why, amount); Native_Emit("money_change", "fail", f); return; }
    int before = -1, after = -1;
    const int rb = MoneyRead(holder, &before);
    uint32_t h = holder;
    const int rc = ((int(__thiscall*)(uint32_t*, int, int, int, int, int))kMoneyChange)(&h, amount, 1, 1, 0, 1);
    const int ra = MoneyRead(holder, &after);
    _snprintf_s(f, sizeof(f), _TRUNCATE, "\"why\":\"%s\",\"amount\":%d,\"holder\":\"%08X\",\"before\":%d,\"after\":%d,\"delta\":%d,\"r_get\":%d,\"r_change\":%d,\"r_get2\":%d",
                why, amount, holder, before, after, after - before, rb, rc, ra);
    Native_Emit("money_change", "info", f);
}

// N7d: run N7D-v1 (D1) measured the player Human's vtable = 0x026EBBB0 with slot 14 = our hook, and 0 calls through
// it in 60 s while the Human update ran (the test pilot's detour inside it ticked): the engine does not reach the
// update through that slot at call time. So the tick is now an entry detour on 0x016FA7D0 itself: 6 stolen bytes
// 53 8B DC 83 EC 08 (push ebx / mov ebx,esp / sub esp,8; no relative operand), refused unless they match exactly
// (another mod there). The test pilot and Community Patches detour 0x016FAACD, inside the body, not the entry.
}  // namespace
bool Naval_BoardingMenu();
uint32_t Naval_NearestShip(const float pp[3], float rangeM, int* clsOut, uint64_t* objOut, float* dOut);
// GcLShip +0x40 -> the active states as bits: 95 crippled (can be boarded), 94 sinking, 93 sunk, 49 being boarded (co-op
// v2/engine/naval.cpp States, checked there against the state descriptors)
bool Ship_Busy(uint32_t gcl)
{
    const uint32_t bm = Rd32(gcl + 0x40); uint32_t w[3] = {};
    if (!bm || !Rd(bm, w, sizeof(w))) return false;
    return (w[2] & 0xE0000000u) != 0 || (w[1] & (1u << 17)) != 0;
}
bool Ship_OnDeck(uint32_t gcl) { const uint32_t bm = Rd32(gcl + 0x40); return bm && (Rd32(bm + 4) & (1u << 17)) != 0; }   // bit 49: being boarded
// N29q, game tick only: is this address still a ship of the game's own list?
bool Ship_Listed(uint32_t ent)
{
    const uint32_t mgr = (uint32_t)g_lookMgr, list = mgr ? Rd32(mgr + 0x3E8) : 0; uint16_t n = 0; if (!ent || !list || !Rd(mgr + 0x3EE, &n, 2)) return false;
    for (int i = 0; i < n && i < 256; ++i) { const uint32_t hc = Rd32(list + (uint32_t)i * 0xD0u); int32_t on = 0; if (hc && hc != 0x04DD5F8Cu && Rd32(hc) == ent && Rd(hc + 8, &on, 4) && on < 0) return true; }
    return false;
}
// N29q, game tick only: a ship's GcLShip, 0 = this is no ship any more. The game's getter 0x01038330 takes and frees memory, so it gets only a ship that is
// checked first, and a fault in it is not swallowed: swallowed, it could leave the game's memory lock taken and the game standing still.
uint32_t Ship_Gcl(uint32_t ent, bool listed)
{
    if (!ent || Rd32(ent) != 0x01E4A128u || (Rd32(ent + 0x9C) & 0x1FFu) != 0xEBu || (listed && !Ship_Listed(ent))) return 0;
    const uint32_t g = (uint32_t)(uintptr_t)((void*(__cdecl*)(void*, char))0x01038330)((void*)(uintptr_t)ent, 0);
    return g && Rd32(g) == 0x026A34E8u ? g : 0;
}
// the ship list as the player's update last saw it; false = no world, or nobody has looked for a second
bool Game_Look(uint32_t* world, uint32_t* player, uint32_t* ships)
{
    *world = *player = *ships = 0;
    if (!g_lookAt || GetTickCount() - (DWORD)g_lookAt > 1000) return false;
    *world = (uint32_t)g_lookWorld; *player = (uint32_t)g_lookPlayer; *ships = (uint32_t)g_lookMgr;
    return *world != 0;
}
namespace {
#ifdef ALC_TESTBUILD
void RunAssist(uint32_t player, int pm, const char* why)
{
    char f[400];
    float pp[3] = {}; Rd(player + 0x40, pp, 12);
    int cls = -1; uint64_t obj = 0; float d = 0.0f;
    const uint32_t ent = Naval_NearestShip(pp, (float)g_assistRangeM, &cls, &obj, &d);
    const uint32_t gcl = Ship_Gcl(ent, true);
    float hull = -1.0f, mx = -1.0f;
    if (gcl) { Rd(gcl + 0xD0, &hull, 4); Rd(gcl + 0xB4, &mx, 4); }
    if (gcl && Ship_Busy(gcl)) {   // N26: crippled, being boarded or going down: hands off
        _snprintf_s(f, sizeof(f), _TRUNCATE, "\"why\":\"%s\",\"pm\":%d,\"cls\":%d,\"dist_m\":%.0f,\"reason\":\"the ship can be boarded or is sinking\"", why, pm, cls, d);
        Native_Emit("assist", "skip", f); return;
    }
    if (!gcl || !(mx > 0.0f) || !(hull >= 0.0f)) {
        _snprintf_s(f, sizeof(f), _TRUNCATE, "\"why\":\"%s\",\"pm\":%d,\"range_m\":%d,\"ship\":\"%08X\",\"reason\":\"no AI ship in range\"", why, pm, g_assistRangeM, ent);
        Native_Emit("assist", "skip", f); return;
    }
    const float target = mx * (float)pm / 1000.0f;
    if (hull <= target) {
        _snprintf_s(f, sizeof(f), _TRUNCATE, "\"why\":\"%s\",\"pm\":%d,\"cls\":%d,\"obj\":\"%016llX\",\"dist_m\":%.0f,\"hull\":%.1f,\"max\":%.1f,\"reason\":\"already at or below\"", why, pm, cls, obj, d, hull, mx);
        Native_Emit("assist", "skip", f); return;
    }
    ((void(__thiscall*)(void*, float))0x01225A10)((void*)(uintptr_t)gcl, target);   // outside any __try (co-op NavPost rule)
    float after = -1.0f;
    __try { *(float*)(uintptr_t)(gcl + 0xD4) = target; after = *(float*)(uintptr_t)(gcl + 0xD0); } __except (EXCEPTION_EXECUTE_HANDLER) { after = -1.0f; }
    _snprintf_s(f, sizeof(f), _TRUNCATE, "\"why\":\"%s\",\"pm\":%d,\"cls\":%d,\"obj\":\"%016llX\",\"dist_m\":%.0f,\"hull_before\":%.1f,\"hull_after\":%.1f,\"target\":%.1f,\"max\":%.1f",
                why, pm, cls, obj, d, hull, after, target, mx);
    Native_Emit("assist", "info", f);
}
#endif
// ---- N9 F1: are the Tulum assassin templates resident here? (FollowerProbe=1, default 0) ----------------------------
// Handle by id: sub_A0BE50 thiscall(0x04DD5FA0, id lo, id hi, 0) -> handle container, a hard ref (+8 count +1);
// resident = [hc] != 0 && [hc+8] < 0; release the engine's way: lock dec [hc+8], at 0 in the low 24 bits
// sub_A0C160 thiscall(0x04DD5FA0, hc) (co-op v2/engine/spawnlib.cpp:656-664, 0x0040E72D..0x0040E745). Loads nothing.
// Ids: CHR_G_M_Assassin 0x7815F7672, CHR_G_F_Assassin 0x7815F7677 (bf-coop P3-SPAWN-REPORT.md:24).
int g_followerProbe = 0;
// ---- N10 test driver: wanted level up/down through the game's own calls (WantedTest=1, test only, default 0) ---------
// Community Patches Cheats (D:\Work\cp-ac4mods source/Modules/Cheats/Cheats.cpp:334-342): on the player's Human update,
// IncreaseWantedLevel 0x01398990 / DecreaseWantedLevel 0x013989B0 cdecl(1, player entity). Schedule after the first
// player tick: +20 s up, +50 s up, +80 s down, +85 s down.
int g_wantedTest = 0, g_wantedStep = 0;
const DWORD kWantedAt[4] = { 20000, 50000, 80000, 85000 };
DWORD g_lastFollowerProbe = 0;
void ProbeTemplate(uint64_t id, const char* name)
{
    const uint32_t hc = ((uint32_t(__thiscall*)(uint32_t, uint32_t, uint32_t, uint32_t))0x00A0BE50)(0x04DD5FA0u, (uint32_t)id, (uint32_t)(id >> 32), 0);
    uint32_t obj = 0; int32_t cnt = 0; uint32_t vt = 0;
    if (hc && hc != 0x04DD5F8Cu) { Rd(hc, &obj, 4); Rd(hc + 8, &cnt, 4); if (obj) vt = Rd32(obj); }
    char f[256];
    _snprintf_s(f, sizeof(f), _TRUNCATE, "\"name\":\"%s\",\"id\":\"%llX\",\"hc\":\"%08X\",\"obj\":\"%08X\",\"obj_vt\":\"%08X\",\"count\":\"%08X\",\"resident\":%d",
                name, (unsigned long long)id, hc, obj, vt, (uint32_t)cnt, (obj && cnt < 0) ? 1 : 0);
    if (hc && hc != 0x04DD5F8Cu) {
        const LONG left = InterlockedDecrement((volatile LONG*)(uintptr_t)(hc + 8));
        if ((left & 0xFFFFFF) == 0) ((void(__thiscall*)(uint32_t, uint32_t))0x00A0C160)(0x04DD5FA0u, hc);
    }
    Native_Emit("follower_template", "info", f);
}

const uint8_t kEntry[6] = { 0x53, 0x8B, 0xDC, 0x83, 0xEC, 0x08 };
uint8_t* g_tickTramp = nullptr;

// N26: the worker used to ask the engine for the world, the player and the ship list itself, while the game could be taking them
// apart. Now the player's own update asks (4 times a second) and the worker reads the answer; one that is over a second old
// (pause, loading, no world) counts as "nothing there".
void Look(uint32_t player)
{
    if (g_lookAt && GetTickCount() - (DWORD)g_lookAt < 250 && (LONG)player == g_lookPlayer && Rd32(Rd32(0x02AC1630u) + 0x50) == (uint32_t)g_lookWorld) return;   // N29q: at once when the world or the player is another one
    uint32_t w = 0, m = 0;
    __try {
        w = (uint32_t)(uintptr_t)((void*(__cdecl*)())0x0054D4D0)();
        const uint32_t desc = Rd32(0x028B168Cu);
        if (w && desc) m = (uint32_t)(uintptr_t)((void*(__thiscall*)(void*, void*))0x00718B20)((void*)(uintptr_t)w, (void*)(uintptr_t)desc);
    } __except (EXCEPTION_EXECUTE_HANDLER) { w = m = 0; }
    InterlockedExchange(&g_lookWorld, (LONG)w); InterlockedExchange(&g_lookPlayer, (LONG)player); InterlockedExchange(&g_lookMgr, (LONG)m);
    InterlockedExchange(&g_lookAt, (LONG)GetTickCount());
    Game_Read(w);
}

// N28: the Jackdaw's hull to its maximum: her cell [NM+0x1674], the ship object by its known vtable, not while she is sinking or boarded
void RunRepair()
{
    const uint32_t NM = g_lookWorld ? Rd32((uint32_t)g_lookWorld + 0x8F4) : 0, cell = NM ? Rd32(NM + 0x1674) : 0; uint32_t ent = 0, gcl = 0; int32_t valid = 0;
    if (cell && cell != 0x04DD5F8Cu && Rd(cell + 8, &valid, 4) && valid < 0) ent = Rd32(cell);
    gcl = Ship_Gcl(ent, false);   // her own cell says that she is there
    float h = -1, mx = -1, a = -1; if (gcl) { Rd(gcl + 0xD0, &h, 4); Rd(gcl + 0xB4, &mx, 4); }
    const bool go = mx > 0 && h > 0 && (h < mx || g_repairTo < 1.0f) && !Ship_Busy(gcl);
    if (go) { ((void(__thiscall*)(void*, float))0x01225A10)((void*)(uintptr_t)gcl, mx * g_repairTo); __try { *(float*)(uintptr_t)(gcl + 0xD4) = mx * g_repairTo; } __except (EXCEPTION_EXECUTE_HANDLER) {} Rd(gcl + 0xD0, &a, 4); }
    char f[160]; _snprintf_s(f, sizeof(f), _TRUNCATE, "\"ship\":\"%08X\",\"hull\":%.1f,\"max\":%.1f,\"after\":%.1f,\"done\":%d", ent, h, mx, a, go ? 1 : 0); Native_Emit("jackdaw_repair", go && g_repairTo == 1.0f && a < mx * 0.99f ? "fail" : "info", f);
}
volatile LONG g_tickOff = 0;
void HumanEntry(void* self);
// N29r2: what a boarding was like, in the release's own log too, so that a world that is loaded anew in the middle of one can be explained afterwards.
// Reads only. Life: CSrvPlayerHealth (0x0269BBF8) +0x5C, highest +0x5E, in the list of the player's AI object ([[player+0xE8]+0x1C]+0x70, count +0x76), read in the test runs.
// The game's own reasons for a forced reload: CSrvDesynchronization (0x02711720) in the same list (native_fleet.cpp reads it there too): the countdowns at +0xB0, how many +0xB6, 56 bytes each, +0x18 = 1 while one counts, +0x2C its reason, a bit (static: 0x019F7B80).
volatile LONG g_boardOn = 0;
struct BoardLook { uint32_t world, player, ship; DWORD from, at, told, crewAt; int life, top, low, toldLife, crew, crewMax, own; uint32_t why, toldWhy; bool srv, noCrew; float hull; int cls, count; };
BoardLook g_bl = {};
void Board_Read(uint32_t player, BoardLook& b)
{
    const uint32_t ai = Rd32(Rd32(player + 0xE8) + 0x1C), a = ai ? Rd32(ai + 0x70) : 0; uint16_t n = 0; if (a) Rd(ai + 0x76, &n, 2);
    for (int i = 0; a && i < n && i < 64; ++i) {
        const uint32_t s = Rd32(a + 4u * i), vt = s ? Rd32(s) : 0;
        if (vt == 0x0269BBF8u) { int16_t v[2]; if (Rd(s + 0x5C, v, 4)) { b.life = v[0]; b.top = v[1]; if (b.low < 0 || v[0] < b.low) b.low = v[0]; } }
        else if (vt == 0x02711720u) { b.srv = true; const uint32_t e = Rd32(s + 0xB0); uint16_t m = 0; Rd(s + 0xB6, &m, 2); for (int k = 0; e && k < m && k < 16; ++k) if (Rd32(e + 56u * k + 0x18) & 0xFFu) b.why |= Rd32(e + 56u * k + 0x2C); }
    }
    GameNow g; if (Game_Now(&g)) b.hull = g.hull;
}
void Board_Crew(uint32_t player, BoardLook& b)   // people within 60 m: strangers (crew), and ours (flag 0x80; so the test runs tell them apart)
{
    const uint32_t w = (uint32_t)g_lookWorld, list = w ? Rd32(w + 0x80) : 0; int32_t sz = 0; float me[3], p[3]; b.crew = b.own = 0; if (!w || !Rd(w + 0x84, &sz, 4) || (sz && !list) || !Rd(player + 0x40, me, 12)) { b.crew = -1; return; }
    for (int i = 0; i < sz && i < 20000; ++i) {
        const uint32_t hc = Rd32(list + 4u * i), e = hc ? Rd32(hc) : 0; if (!e || e == player) continue; const uint32_t f = Rd32(e + 0x9C), k = f & 7u;
        if ((k == 2 || k == 3) && Rd(e + 0x40, p, 12) && (p[0] - me[0]) * (p[0] - me[0]) + (p[1] - me[1]) * (p[1] - me[1]) < 3600.0f) { if (f & 0x80u) ++b.own; else ++b.crew; }
    }
    if (b.crew > b.crewMax) b.crewMax = b.crew;
}
void Board_Line(const BoardLook& b, char* f, size_t cap)
{
    _snprintf_s(f, cap, _TRUNCATE, "\"ship\":\"%08X\",\"class\":%d,\"s\":%lu,\"life\":%d,\"of\":%d,\"lowest\":%d,\"crew\":%d,\"crew_most\":%d,\"ours\":%d,\"jackdaw\":%.2f,\"reload_reasons\":\"%X\",\"srv\":%d",
                b.ship, b.cls, b.from ? (b.at - b.from) / 1000 : 0, b.life, b.top, b.low, b.crew, b.crewMax, b.own, b.hull, b.why, b.srv ? 1 : 0);
}
void Board_Watch(uint32_t player, DWORD now, uint32_t ship)   // game tick, four times a second
{
    BoardLook& b = g_bl; char f[420]; const uint32_t w = (uint32_t)g_lookWorld;
    if (b.from && (b.world != w || b.player != player)) {   // another world or another Edward: before a choice this is the case to explain
        if ((int)(now - b.at) < 30000) { Board_Line(b, f, sizeof(f) - 60); strcat_s(f, b.low == 0 || (b.low < 0 && b.top > 0) ? ",\"cause\":\"Edward died\"" : b.why ? ",\"cause\":\"the game's own reload\"" : b.hull >= 0 && b.hull <= 0.01f ? ",\"cause\":\"Jackdaw lost\"" : ",\"cause\":\"not known\""); Native_Emit("board_world_change", "warn", f); }
        b.from = 0;
    }
    if (ship && (!b.from || b.ship != ship)) {
        const int c = b.count + 1; b = BoardLook{}; b.count = c; b.world = w; b.player = player; b.ship = ship; b.from = b.at = b.crewAt = now | 1; b.low = b.life = b.top = b.crewMax = -1; b.hull = -1; b.cls = (int)((Rd32(ship + 0x9C) >> 9) & 0x3Fu);
        Board_Read(player, b); Board_Crew(player, b); b.told = now; b.toldLife = b.life; b.toldWhy = b.why; Board_Line(b, f, sizeof(f)); Native_Emit("board_start", "info", f); return;
    }
    if (!b.from) return;
    if (!ship && (int)(now - b.at) > 10000) { Board_Line(b, f, sizeof(f)); Native_Emit("board_end", "info", f); b.from = 0; return; }
    if (ship) b.at = now;
    Board_Read(player, b); if ((int)(now - b.crewAt) >= 2000) { b.crewAt = now; Board_Crew(player, b); }
    const bool none = !b.noCrew && ship && now - b.from > 20000 && b.crewMax == 0; if (none) b.noCrew = true;
    if (now - b.told >= 10000 || none || b.why != b.toldWhy || (b.life <= 0) != (b.toldLife <= 0) || abs(b.life - b.toldLife) * 4 >= (b.top > 0 ? b.top : 1)) {
        b.told = now; b.toldLife = b.life; b.toldWhy = b.why; Board_Line(b, f, sizeof(f)); Native_Emit(none ? "board_no_crew" : "board_look", none ? "warn" : "info", f);
    }
}
// N29r: no work for the graphics card from us while a ship near the player is being boarded (bit 49 of that ship), and ten seconds after: any ship, not only a captain's
void Board_Quiet(uint32_t player)
{
    static DWORD at = 0, seen = 0; static bool on = false; const DWORD now = GetTickCount(); if (now - at < 250) return; at = now;
    const uint32_t mgr = (uint32_t)g_lookMgr, list = mgr ? Rd32(mgr + 0x3E8) : 0; uint16_t n = 0; float me[3], p[3]; bool deck = false; uint32_t ship = 0;
    if (list && Rd(mgr + 0x3EE, &n, 2) && Rd(player + 0x40, me, 12)) for (int i = 0; i < n && i < 256 && !deck; ++i) {
        const uint32_t hc = Rd32(list + (uint32_t)i * 0xD0u); int32_t live = 0; if (!hc || hc == 0x04DD5F8Cu || !Rd(hc + 8, &live, 4) || live >= 0) continue;
        const uint32_t e = Rd32(hc); if (!e || !Rd(e + 0x40, p, 12) || hypotf(p[0] - me[0], p[1] - me[1]) > 300.0f) continue;
        const uint32_t g = Ship_Gcl(e, false); deck = g && Ship_OnDeck(g); if (deck) ship = e;
    }
    Board_Watch(player, now, ship);
    if (deck || Naval_BoardingMenu()) seen = now | 1;
    InterlockedExchange(&g_boardOn, seen && (int)(now - seen) < 10000);   // signed: `now | 1` can lie one ahead of now, and unsigned that is "long ago" (N29r drew names again every other look)
    const bool want = seen && (int)(now - seen) < 10000; if (want == on) return;
    on = want; Overlay_Hold(on ? 1 : 0); char f[60]; _snprintf_s(f, sizeof(f), _TRUNCATE, "\"quiet\":%d,\"pictures\":%ld", on ? 1 : 0, Overlay_Frames()); Native_Emit("boarding_quiet", "info", f);
}
}  // namespace
bool Board_On() { return g_boardOn != 0; }   // a boarding near the player now, or in the last ten seconds
void Board_Describe(char* o, size_t cap) { const BoardLook b = g_bl; if (!b.count) { strncpy_s(o, cap, "none yet", _TRUNCATE); return; } _snprintf_s(o, cap, _TRUNCATE, "no. %d, %s, class %d, %lu s ago, life %d of %d (lowest %d), crew %d (most %d), Jackdaw %.2f, reload reasons %X", b.count, b.from ? "on" : "over", b.cls, (GetTickCount() - b.at) / 1000, b.life, b.top, b.low, b.crew, b.crewMax, b.hull, b.why); }
namespace {
void __cdecl OnHumanEntry(void* self)
{
    if (g_tickOff) return;
    __try { HumanEntry(self); }
    __except (Own_Fault(GetExceptionInformation(), "game tick")) { if (Own_FaultCount() >= 3) InterlockedExchange(&g_tickOff, 1); }   // ours: skip it, and after three stop for good
}

void HumanEntry(void* self)
{
    InterlockedIncrement(&g_allCalls);
    // `self` is a Human component; the player entity's Human = AIEntityHelper::GetHuman 0x013905A0 (cdecl(entity),
    // read 2026-12-21: GetEntityAI -> sub_7026E0 -> vslot 0x48 - 0x10C), as the co-op tick resolves it (v2/engine/world.cpp).
    // Resolved at most every 250 ms (any Human's update), then matched per call.
    static volatile LONG s_ph = 0, s_pe = 0; static volatile DWORD s_lastResolve = 0;
    if ((uint32_t)(uintptr_t)self != (uint32_t)s_ph) {
        const DWORD now = GetTickCount();
        if (now - s_lastResolve < 250) return;
        s_lastResolve = now;
        uint32_t pe = 0, ph = 0;
        __try {
            void* w = ((void*(__cdecl*)())0x0054D4D0)();
            if (w && Rd32((uintptr_t)w + 0x7F8)) pe = (uint32_t)(uintptr_t)((void*(__thiscall*)(void*))0x0070E810)(w);
            if (pe) ph = (uint32_t)(uintptr_t)((void*(__cdecl*)(void*))0x013905A0)((void*)(uintptr_t)pe);
        } __except (EXCEPTION_EXECUTE_HANDLER) { pe = ph = 0; }
        InterlockedExchange(&s_pe, (LONG)pe); InterlockedExchange(&s_ph, (LONG)ph);
        return;   // its own next update runs our work
    }
    uint32_t player = (uint32_t)s_pe;
    if (!player) return;
    const bool work = (g_wantedTest && g_wantedStep < (g_wantedTest == 2 ? 1 : 4) && GetTickCount() - g_firstTickAt >= kWantedAt[g_wantedStep]) || (g_followerProbe && GetTickCount() - g_firstTickAt >= 15000 && GetTickCount() - g_lastFollowerProbe >= 15000) || (g_moneyTestArmed && GetTickCount() - g_firstTickAt >= 20000) || g_moneyReq != 0 || g_chargeReq != 0 || GetTickCount() - g_lastPurseRead >= 1000
#ifdef ALC_TESTBUILD
        || g_assistReq != 0
#endif
        || g_takeReq != 0 || g_repairReq != 0 || Ask_Want() || WMenu_Want() || g_toughEnt != 0 || Ui_Want() || Fx_Want() || Sea_Want() || (g_fleetsOn && Fleet_Want());
    if (work) {   // before any engine write: re-resolve now and require the same Human (no stale entity after a world change)
        uint32_t pe = 0, ph = 0;
        __try {
            void* w = ((void*(__cdecl*)())0x0054D4D0)();
            if (w && Rd32((uintptr_t)w + 0x7F8)) pe = (uint32_t)(uintptr_t)((void*(__thiscall*)(void*))0x0070E810)(w);
            if (pe) ph = (uint32_t)(uintptr_t)((void*(__cdecl*)(void*))0x013905A0)((void*)(uintptr_t)pe);
        } __except (EXCEPTION_EXECUTE_HANDLER) { pe = ph = 0; }
        if (!pe || ph != (uint32_t)(uintptr_t)self) { InterlockedExchange(&s_ph, 0); return; }
        player = pe;
    }
    Hook_Seen(HK_TICK); InterlockedExchange(&g_lastPlayer, (LONG)player);
    const LONG n = InterlockedIncrement(&g_playerTicks);
    Sea_NoteTick();
    Look(player);
    Hunt_GameTick(); Board_Quiet(player);
    if (Sea_Want()) Sea_GameTick();   // N20: hull readings for the name tags
    if (n == 1) g_firstTickAt = GetTickCount();
    // the one-shot money test, 20 s after the first player tick
    if (g_moneyTestArmed && GetTickCount() - g_firstTickAt >= 20000) {
        g_moneyTestArmed = 0;
        RunMoney(player, g_moneyTestAmount, "money_test");
    }
    const LONG req = InterlockedExchange(&g_moneyReq, 0);
    if (req) RunMoney(player, (int)req, "payout");
    if (const LONG take = InterlockedExchange(&g_takeReq, 0)) {   // a negative change larger than the purse would fill it (S2): cut to what is there
        const uint32_t holder = MoneyHolder(player); int bal = -1; if (holder && MoneyRead(holder, &bal) == 0 && bal > 0) RunMoney(player, -(int)(take < bal ? take : bal), "story");
    }
    if (InterlockedExchange(&g_repairReq, 0)) RunRepair();
    if (Ask_Want()) Ask_GameTick();
    if (WMenu_Want()) WMenu_GameTick();   // N30
    if (Ui_Want()) Ui_GameTick();
    if (Fx_Want()) Fx_GameTick(player);
    if (g_fleetsOn && Fleet_Want()) Fleet_GameTick(player);   // N19 fleets: wanted, gate, hulls (game tick)
    if (g_followerProbe && GetTickCount() - g_firstTickAt >= 15000 && GetTickCount() - g_lastFollowerProbe >= 15000) {
        g_lastFollowerProbe = GetTickCount();
        float pp[3] = {}; Rd(player + 0x40, pp, 12);
        char f[96]; _snprintf_s(f, sizeof(f), _TRUNCATE, "\"player\":[%.1f,%.1f,%.1f]", pp[0], pp[1], pp[2]);
        Native_Emit("follower_probe_at", "info", f);
        ProbeTemplate(0x7815F7672ull, "CHR_G_M_Assassin");
        ProbeTemplate(0x7815F7677ull, "CHR_G_F_Assassin");
    }
    if (g_wantedTest && g_wantedStep < (g_wantedTest == 2 ? 1 : 4) && GetTickCount() - g_firstTickAt >= kWantedAt[g_wantedStep]) {   // WantedTest=2: one step up only
        const bool up = g_wantedStep < 2;
        const int r = ((int(__cdecl*)(int, int))(up ? 0x01398990u : 0x013989B0u))(1, (int)player);
        char f[96]; _snprintf_s(f, sizeof(f), _TRUNCATE, "\"step\":%d,\"dir\":\"%s\",\"ret\":%d", g_wantedStep, up ? "up" : "down", r);
        Native_Emit("wanted_test", "info", f);
        ++g_wantedStep;
    }
    const LONG tEnt = InterlockedExchange(&g_toughEnt, 0);
    if (tEnt) {
        const uint32_t gcl = Ship_Gcl((uint32_t)tEnt, true);   // asked for by the worker a tick ago: is she still a ship?
        float hull = -1, mx = -1;
        char f[256];
        if (gcl && !Ship_Busy(gcl) && Rd(gcl + 0xD0, &hull, 4) && Rd(gcl + 0xB4, &mx, 4) && mx > 0) {
            const float nm = mx * (float)g_toughPct / 100.0f;
            ((void(__thiscall*)(void*, float))0x0121F2F0)((void*)(uintptr_t)gcl, nm);
            ((void(__thiscall*)(void*, float))0x01225A10)((void*)(uintptr_t)gcl, nm);   // outside any __try
            float h2 = -1, m2 = -1; Rd(gcl + 0xD0, &h2, 4); Rd(gcl + 0xB4, &m2, 4);
            _snprintf_s(f, sizeof(f), _TRUNCATE, "\"ent\":\"%08X\",\"pct\":%ld,\"max_before\":%.1f,\"max_after\":%.1f,\"hull_before\":%.1f,\"hull_after\":%.1f", (uint32_t)tEnt, g_toughPct, mx, m2, hull, h2);
            Native_Emit("captain_toughened", "info", f);
        } else {
            _snprintf_s(f, sizeof(f), _TRUNCATE, "\"ent\":\"%08X\",\"reason\":\"no ship, or she can be boarded or is sinking\"", (uint32_t)tEnt);
            Native_Emit("captain_toughened", "fail", f);
        }
    }
#ifdef ALC_TESTBUILD
    const LONG apm = InterlockedExchange(&g_assistReq, 0);
    if (apm > 0) RunAssist(player, (int)apm, "test");
#endif
    const LONG chg = InterlockedExchange(&g_chargeReq, 0);
    if (chg > 0) {
        const uint32_t holder = MoneyHolder(player);
        int bal = -1;
        if (!holder || MoneyRead(holder, &bal) != 0 || bal < 0) InterlockedExchange(&g_chargeResult, -2);
        else if (bal < chg) {
            char f[128]; _snprintf_s(f, sizeof(f), _TRUNCATE, "\"why\":\"charge\",\"amount\":%ld,\"before\":%d,\"reason\":\"not enough reales\"", chg, bal);
            Native_Emit("money_change", "refused", f);
            InterlockedExchange(&g_chargeResult, -1);
        } else { RunMoney(player, -(int)chg, "charge"); InterlockedExchange(&g_chargeResult, 1); }
    }
    if (GetTickCount() - g_lastPurseRead >= 1000) {
        g_lastPurseRead = GetTickCount();
        const uint32_t holder = MoneyHolder(player);
        int bal = -1;
        if (holder && MoneyRead(holder, &bal) == 0) InterlockedExchange(&g_purse, bal);
    }
}

__declspec(naked) void HumanEntryStub()
{
    __asm {
        pushad
        pushfd
        push ecx
        call OnHumanEntry
        add esp, 4
        popfd
        popad
        jmp dword ptr [g_tickTramp]
    }
}

} // namespace

// mode 2 = entry detour installed; <0 refused
int Tick_Install(int moneyTest, char* how, size_t cap)
{
    g_moneyTestAmount = moneyTest; g_moneyTestArmed = moneyTest != 0;
    const int m = Patch_Jump(kHumanUpdate, kEntry, 6, (void*)&HumanEntryStub, (void**)&g_tickTramp, how, cap);
    if (m != 1) return m;
    InterlockedExchange(&g_installed, 1);
    return 2;
}

LONG Tick_PlayerTicks() { return g_playerTicks; }
LONG Tick_AllCalls() { return g_allCalls; }
DWORD Tick_PlayerPtr() { return (DWORD)g_lastPlayer; }
void Tick_RequestTake(int amount) { if (amount > 0) InterlockedExchangeAdd(&g_takeReq, amount); }
void Tick_RequestRepair() { g_repairTo = 1.0f; InterlockedExchange(&g_repairReq, 1); }
void Tick_TestHull(int pm) { g_repairTo = (float)pm / 1000.0f; InterlockedExchange(&g_repairReq, 1); }   // test only: the Jackdaw almost sunk, the enemy does the rest
int Tick_PurseSoon() { const int p = (int)g_purse; if (p < 0) return -1; const int v = p + (int)g_moneyReq - (int)g_takeReq - (int)g_chargeReq; return v < 0 ? 0 : v; }   // what it will be once the game runs
void Tick_RequestMoney(int amount) { if (amount > 0) InterlockedExchangeAdd(&g_moneyReq, amount); }
// a charge: false if one is already pending. Poll Tick_ChargeResult(): 0 pending, 1 paid, -1 not enough, -2 no purse
bool Tick_RequestCharge(int amount)
{
    if (amount <= 0 || g_chargeReq != 0 || !g_installed) return false;
    InterlockedExchange(&g_chargeResult, 0);
    InterlockedExchange(&g_chargeReq, amount);
    return true;
}
void Tick_RequestToughen(uint32_t ent, int pct) { InterlockedExchange(&g_toughPct, pct); InterlockedExchange(&g_toughEnt, (LONG)ent); }
void Tick_SetFollowerProbe(int on) { g_followerProbe = on; }
void Tick_SetWantedTest(int on) { g_wantedTest = on; }
#ifdef ALC_TESTBUILD
void Tick_RequestAssist(int pm) { if (pm > 0 && pm <= 1000) InterlockedExchange(&g_assistReq, pm); }
#endif
int Tick_ChargeResult() { return (int)g_chargeResult; }
int Tick_Purse() { return (int)g_purse; }
bool Tick_Live() { return g_installed && g_playerTicks > 0; }
