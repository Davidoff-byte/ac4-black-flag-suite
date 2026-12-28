// AC4LivingCaribbean CORE-V5 - Naval Nemesis v2, read-only first slice ([Native] NavalOutcome / NavalCensus, default 0).
//
// Boarding outcome (AC4BFSP.exe, capstone reads of the exe 2026-12-21, work\phase6\tools\disasm.py):
//   sub_12EE300 thiscall(X, int flag), ret 4, prologue 55 8B EC 83 EC 08 (6 bytes, no relative operands). ctx = [X+0x0C].
//   It allocates the NavalOrderEvent (sub_10828B0), stores handle containers [ctx+0xD0] (own ship) at event+0x30 and
//   [ctx+0xD4] (the other ship) at event+0xA8, event+0x34 = 12, event+0xCC = flag; when flag != 0 it copies the token
//   [X+0x10] (char*, "Free"/"Seize"/"Sink"; null -> the string at 0x01E3E570) and stores sub_12CA530(X) (1 Free, 2 Seize,
//   4 Sink, 8, 9) at event+0x98, then posts it (sub_649FE0). Callers: 0x012FED88, 0x012FEFEE (sub_12FEB00, the executor)
//   and 0x01302B68 (sub_1302B30). We read X / ctx at entry and call the original unchanged.
// Ships (ports of the co-op v2 engine/ship.cpp reads, each re-read from the exe 2026-12-21):
//   World::GetCurrentWorld 0x0054D4D0 = [0x02AC1630]+0x50; World::GetWorldComponentByType 0x00718B20 thiscall(world, desc),
//   walks world+0x28 (u16 count +0x2E) asking each component's descriptor (vt+0x14) via sub_A1F100; naval descriptor held at
//   0x028B168C; naval list mgr+0x3E8, u16 count mgr+0x3EE, stride 0xD0, entry = handle container, entity = [hc] while
//   [hc+8] < 0. Ship class (sub_11AA850): f = [ent+0x9C]; (f&7)==3 && (f&0x1F8)==0xE8 -> (f>>9)&0x3F: 1 GunBoat 2 Schooner
//   3 Brig 4 Frigate 6 ManOfWar 7 Jackdaw 8-11 SuperShip 12 Qar 13 Revenge 14 Begin 15 NossoSenhor 16 Eldorado (names from
//   the co-op table, UNVERIFIED here beyond the bit layout). Ship entity vtable 0x01E4A128. Position = matrix row 3, ent+0x40.
// The census runs on our worker thread: memory reads inside __try plus the two getters above, as the Map Creator's watch
// thread does with GetCurrentWorld/GetPlayer (UNVERIFIED as thread-safe: the list can change under us; reads only).
#include "common.h"
#include "crash.h"
#include "../overlay/overlay_api.h"
#include "features.h"
#include "fleet_rules.h"
#include "native_sea.h"
#include "native_pages.h"
#include "ring.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

void Native_Emit(const char* event, const char* outcome, const char* fields);
bool Game_Look(uint32_t* world, uint32_t* player, uint32_t* ships);   // native_tick.cpp

namespace {

const uintptr_t kOutcome = 0x012EE300u;
const uint8_t kOutcomePro[6] = { 0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x08 };
const uint32_t kShipVt = 0x01E4A128u;

typedef void(__fastcall* OutcomeFn)(void* x, void* edx, int flag);
OutcomeFn g_outOrig = nullptr;

struct OutEv { DWORD tick; int flag; char token[16]; uint32_t own, other; int ownCls, otherCls; uint64_t otherObj; };
Ring<OutEv, 32> g_out = {};

bool Rd(uintptr_t a, void* o, size_t n) { __try { memcpy(o, (const void*)a, n); return true; } __except (EXCEPTION_EXECUTE_HANDLER) { return false; } }
uint32_t Rd32(uintptr_t a) { uint32_t v = 0; Rd(a, &v, 4); return v; }

uint32_t EntityOfHc(uint32_t hc)
{
    if (!hc || hc == 0x04DD5F8Cu) return 0;
    int32_t valid = 0;
    if (!Rd(hc + 8, &valid, 4) || valid >= 0) return 0;
    return Rd32(hc);
}

int ClassOf(uint32_t ent)
{
    if (!ent || Rd32(ent) != kShipVt) return -1;
    const uint32_t f = Rd32(ent + 0x9C);
    return ((f & 7u) == 3u && (f & 0x1F8u) == 0xE8u) ? (int)((f >> 9) & 0x3Fu) : 0;
}

}  // namespace
void Fleet_KillChosen(bool on);   // native_fleet.cpp
namespace {
static void NoteOutcome(void* x, int flag)
{
    OutEv* const slot = g_out.Claim(); if (!slot) return;
    __try {
        OutEv& e = *slot; e = OutEv{};
        e.tick = GetTickCount(); e.flag = flag; e.token[0] = 0;
        const uint32_t ctx = Rd32((uintptr_t)x + 0x0C);
        const uint32_t tok = Rd32((uintptr_t)x + 0x10);
        if (tok) { char t[16] = {}; if (Rd(tok, t, 15)) { t[15] = 0; for (int k = 0; t[k]; ++k) if (t[k] < 0x20 || t[k] > 0x7E) { t[k] = 0; break; } strcpy_s(e.token, t); } }
        e.own = ctx ? EntityOfHc(Rd32(ctx + 0xD0)) : 0;
        e.other = ctx ? EntityOfHc(Rd32(ctx + 0xD4)) : 0;
        e.ownCls = ClassOf(e.own); e.otherCls = ClassOf(e.other);
        if (e.other) Rd(Rd32(ctx + 0xD4) + 0x0C, &e.otherObj, 8);   // the ship's own id: an address alone can belong to another ship by the time the worker looks
    } __except (Own_Fault(GetExceptionInformation(), "boarding outcome")) {}
    g_out.Publish(slot);
}
volatile DWORD g_outcomeAt = 0;
void __fastcall OutcomeHook(void* x, void* edx, int flag)
{
    Hook_Seen(HK_OUTCOME); g_outcomeAt = GetTickCount() | 1;
    NoteOutcome(x, flag);
    g_outOrig(x, edx, flag);   // outside our own guard: a fault of the game stays the game's
}

// The choices of a boarding are built by sub_130CA30 thiscall(X), X+0x0C = ctx, [ctx+0xD4] = the other ship (exe read 2026-12-22, facts B). We note
// that ship and call the original unchanged. Prologue 55 8B EC 83 EC 58.
typedef char(__fastcall* ChoiceFn)(void* x, void* edx);
ChoiceFn g_chOrig = nullptr;
volatile LONG g_boardEnt = 0; volatile DWORD g_boardAt = 0;
static void NoteChoice(void* x)
{
    __try {
        Fleet_KillChosen(false);   // a new boarding menu: a "Kill Captain" from one that was broken off must not count here
        const uint32_t ctx = Rd32((uintptr_t)x + 0x0C);
        g_boardAt = GetTickCount(); InterlockedExchange(&g_boardEnt, (LONG)(ctx ? EntityOfHc(Rd32(ctx + 0xD4)) : 0));
    } __except (Own_Fault(GetExceptionInformation(), "boarding menu")) { InterlockedExchange(&g_boardEnt, 0); }
}
char __fastcall ChoiceHook(void* x, void* edx)
{
    Hook_Seen(HK_CHOICE);
    NoteChoice(x);
    return g_chOrig(x, edx);   // outside our own guard: a fault of the game goes on to the crash report
}

// ---- captains (sidecar only; nothing is written into the game) -----------------------------------------------------
const char* kFirst[] = { "Diego", "Mateo", "Rafael", "Luis", "Esteban", "Thomas", "William", "Edmund", "Josiah", "Hector", "Benedict", "Alonso" };
const char* kLast[] = { "de Vargas", "Morrow", "Calloway", "Ibarra", "Thorne", "Salcedo", "Ashby", "Quintero", "Blackwood", "Urrutia", "Pike", "Mendoza" };
const char* kTrait[] = { "heavy broadsides", "fast in a chase", "boards early", "mortar barrages", "rams", "fights to the last" };
const char* kFaction[] = { "Spanish Navy", "British Navy" };
struct Captain;
void EmitCaptain(const char* event, const Captain& c, const char* extra);

struct Captain { bool used; uint32_t ent; uint64_t obj; DWORD nearAt; bool inRange; int cls; int rank; char name[48]; char title[24]; char trait[32]; const char* faction; DWORD seenAt; bool announced; int state; int returns; float hull, mx; DWORD goneAt; };
Captain g_cap[16];
int g_capSeq = 0;
uint32_t g_seed = 7331;
float g_rangeM = 400.0f;

uint32_t Mix(uint32_t a) { a ^= a >> 16; a *= 0x7FEB352Du; a ^= a >> 15; a *= 0x846CA68Bu; a ^= a >> 16; return a; }
bool HighLevel(int cls) { return cls == 4 || cls == 6 || (cls >= 8 && cls <= 16); }
const char* ClassName(int c)
{
    switch (c) { case 1: return "gunboat"; case 2: return "schooner"; case 3: return "brig"; case 4: return "frigate"; case 6: return "man o' war";
    case 7: return "jackdaw"; default: return c >= 8 && c <= 16 ? "legendary ship" : "ship"; }
}

// N2b: captains are keyed by the ship's object id (HandleContainer+0x0C, u64: co-op v1 Scimitar/BaseTypes.h layout, used
// live there as the cross-copy ship key) so a world reload (death, 21:03 run D) can find the same ship again, and are kept
// in captains.txt beside the plugin state file. Whether the id survives a reload is runtime-only: captain_rebound says so.
wchar_t g_capPath[MAX_PATH * 2] = {};
bool g_capDirty = false;
const char* StateName(int s) { return s == 1 ? "will return" : (s == 2 ? "finished" : "at sea"); }
// The game's own labels for the three outcome tokens: Sink = "repair the Jackdaw" (live pair, run D 21:08:55 + krys's own
// report), Free = "lower wanted level" (static: sub_130CA30 gates Free on notoriety dword_4DECBE0), Seize = "send to fleet"
// (static: Seize -> sub_10A9420 -> sub_1801550 appends a FleetSaveGameData boat record). The last two are not seen live yet.
const char* GameLabel(const char* tok)
{
    if (!strcmp(tok, "Sink")) return "repair the Jackdaw";
    if (!strcmp(tok, "Free")) return "lower wanted level";
    if (!strcmp(tok, "Seize")) return "send to fleet";
    return tok;
}

void SaveCaptains()
{
    if (!g_capPath[0]) return;
    wchar_t tmp[MAX_PATH * 2 + 4]; wcscpy_s(tmp, g_capPath); wcscat_s(tmp, L".tmp");   // N29q: a side file first, then swapped in, so a crash while saving never leaves half a file
    FILE* f = nullptr;
    if (_wfopen_s(&f, tmp, L"w") || !f) return;
    fprintf(f, "# AC4LivingCaribbean captains v1: obj cls rank state returns faction|name|title|trait\n");
    for (const Captain& c : g_cap) if (c.used)
        fprintf(f, "%016llX %d %d %d %d %d|%s|%s|%s\n", (unsigned long long)c.obj, c.cls, c.rank, c.state, c.returns,
                c.faction == kFaction[1] ? 1 : 0, c.name, c.title, c.trait);
    const bool ok = !ferror(f);
    if (fclose(f) == 0 && ok && MoveFileExW(tmp, g_capPath, MOVEFILE_REPLACE_EXISTING)) g_capDirty = false;   // else it is tried again
}

int LoadCaptains()
{
    if (!g_capPath[0]) return 0;
    FILE* f = nullptr;
    if (_wfopen_s(&f, g_capPath, L"r") || !f) return 0;
    char line[256]; int n = 0;
    while (fgets(line, sizeof(line), f) && n < 16) {
        if (line[0] == '#') continue;
        unsigned long long obj = 0; int cls = 0, rank = 0, state = 0, ret = 0, fac = 0; char rest[200] = {};
        if (sscanf_s(line, "%llX %d %d %d %d %d|%199[^\n]", &obj, &cls, &rank, &state, &ret, &fac, rest, (unsigned)sizeof(rest)) < 7) continue;
        if (cls < 1 || cls > 16 || state < 0 || state > 2) continue;   // N29q: a damaged line
        rank = rank < 0 ? 0 : rank > 20 ? 20 : rank; ret = ret < 0 ? 0 : ret > 1000 ? 1000 : ret;
        Captain c = {}; c.used = true; c.hull = c.mx = -1; c.obj = obj; c.cls = cls; c.rank = rank; c.state = state; c.returns = ret;
        c.faction = kFaction[fac & 1]; c.announced = true;
        char* a = rest; char* b = strchr(a, '|'); if (!b) continue; *b++ = 0;
        char* d = strchr(b, '|'); if (!d) continue; *d++ = 0;
        strncpy_s(c.name, a, _TRUNCATE); strncpy_s(c.title, b, _TRUNCATE); strncpy_s(c.trait, d, _TRUNCATE); if (!c.name[0]) continue;
        g_cap[n++] = c; ++g_capSeq;
    }
    fclose(f);
    return n;
}

Captain* CaptainFor(uint32_t ent, uint64_t obj, int cls, bool make)
{
    for (Captain& c : g_cap) if (c.used && c.ent == ent && c.cls == cls) {
        if (c.state == 0 && (!obj || !c.obj || c.obj == obj)) return &c;
        if (c.state != 0 && c.obj == obj && obj) return make ? nullptr : &c;   // the ship krys boarded, still afloat: no new captain on it
        c.ent = 0;   // the engine gave this address to another ship
    }
    if (obj) for (Captain& c : g_cap) if (c.used && c.obj == obj && c.cls == cls && c.state == 0) {
        char x[64]; _snprintf_s(x, sizeof(x), _TRUNCATE, "\"old_ent\":\"%08X\"", c.ent);
        c.ent = ent; EmitCaptain("captain_rebound", c, x); return &c;
    }
    if (!make) return nullptr;
    {   // N20: a full book frees its oldest finished captain, else the one not seen for longest (never one who is due back)
        bool room = false; for (const Captain& c : g_cap) room = room || !c.used;
        if (!room) {
            Captain* o = nullptr;
            for (Captain& c : g_cap) if (c.state == 2 && (!o || c.seenAt < o->seenAt)) o = &c;
            if (!o) for (Captain& c : g_cap) if (c.state == 0 && !c.inRange && (!o || c.seenAt < o->seenAt)) o = &c;
            if (o) { EmitCaptain("captain_forgotten", *o, nullptr); *o = Captain{}; }
        }
    }
    for (Captain& c : g_cap) if (!c.used) {
        const uint32_t h = Mix(g_seed ^ (uint32_t)(++g_capSeq * 2654435761u) ^ (uint32_t)cls);
        c = Captain{};
        c.used = true; c.ent = ent; c.obj = obj; c.cls = cls; c.hull = c.mx = -1; g_capDirty = true; c.rank = cls >= 8 ? 3 : (cls == 6 ? 2 : 1);
        _snprintf_s(c.name, sizeof(c.name), _TRUNCATE, "%s %s", kFirst[h % 12], kLast[(h >> 8) % 12]);
        strcpy_s(c.trait, kTrait[(h >> 20) % 6]);
        c.faction = kFaction[(h >> 28) & 1];
        return &c;
    }
    return nullptr;
}

void EmitCaptain(const char* event, const Captain& c, const char* extra)
{
    char f[512];
    _snprintf_s(f, sizeof(f), _TRUNCATE, "\"ent\":\"%08X\",\"obj\":\"%016llX\",\"class\":%d,\"ship\":\"%s\",\"name\":\"%s\",\"title\":\"%s\",\"faction\":\"%s\",\"trait\":\"%s\",\"rank\":%d,\"returns\":%d%s%s",
                c.ent, (unsigned long long)c.obj, c.cls, ClassName(c.cls), c.name, c.title, c.faction, c.trait, c.rank, c.returns, extra && extra[0] ? "," : "", extra ? extra : "");
    Native_Emit(event, "info", f);
}

bool g_ovl = false;
int g_returnPct = 50;
// ---- N12 returning captains (native_return.cpp swaps one hunter wave's selection to the next level) -----------------
volatile LONG g_retIdx = -1;      // captain index whose return is in flight (armed by a swapped wave), -1 none
volatile DWORD g_retAt = 0;       // GetTickCount when the wave was swapped
int g_retFrom = 0, g_retTo = 0;
uint32_t g_known[256]; int g_knownN = 0; bool g_knownInit = false;   // ships seen by the last scan
int g_captainTest = 0;

// a 6-byte jump over a prologue without relative operands; 1 = installed, <0 refused (the bytes found in how)
int Detour6(uintptr_t at, const uint8_t* pro, void* hook, void** orig, char* how, size_t cap) { return Patch_Jump(at, pro, 6, hook, orig, how, cap); }
const uintptr_t kChoice = 0x0130CA30u;
const uint8_t kChoicePro[6] = { 0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x58 };

} // namespace

// mode 1 = detour installed, <0 refused (bytes in how)
int Naval_Install(int seed, int rangeM, int returnPct, bool overlayOk, char* how, size_t cap)
{
    g_seed = (uint32_t)seed; g_rangeM = (float)rangeM; g_returnPct = returnPct; g_ovl = overlayOk;
    if (g_cfg.statePathW[0]) {
        wcscpy_s(g_capPath, g_cfg.statePathW);
        if (wchar_t* s = wcsrchr(g_capPath, L'\\')) wcscpy_s(s + 1, MAX_PATH * 2 - (s + 1 - g_capPath), L"captains.txt");
        else g_capPath[0] = 0;
    }
    { const int n = LoadCaptains(); char x[48]; _snprintf_s(x, sizeof(x), _TRUNCATE, "\"loaded\":%d", n); Native_Emit("captains_loaded", "info", x); }
    const int r = Detour6(kOutcome, kOutcomePro, (void*)&OutcomeHook, (void**)&g_outOrig, how, cap);
    if (r == 1) { char h2[40]; const int c = Detour6(kChoice, kChoicePro, (void*)&ChoiceHook, (void**)&g_chOrig, h2, sizeof(h2)); char x[96]; _snprintf_s(x, sizeof(x), _TRUNCATE, "\"mode\":%d,\"bytes\":\"%s\"", c, h2); Native_Emit("board_choice_hook", c == 1 ? "info" : "error", x); }
    return r;
}

bool Naval_BoardingMenu() { const DWORD now = GetTickCount(); return (g_boardAt && (int)(now - g_boardAt) < 10000) || (g_outcomeAt && (int)(now - g_outcomeAt) < 10000); }   // N29r: the menu or the result was there in the last ten seconds
uint32_t Naval_BoardedShip() { return g_boardEnt && (int)(GetTickCount() - g_boardAt) < 120000 ? (uint32_t)g_boardEnt : 0; }

void Naval_SetOverlay(bool ok) { g_ovl = ok; }

void Tick_RequestMoney(int amount);
bool Native_RealesOn();
void War_ShipTaken(int power, int rank);   // native_war.cpp
static int PowerOf(const char* f) { return strstr(f, "pan") ? 0 : strstr(f, "rit") ? 1 : 3; }   // war.h Power
// A navy captain beaten: 200 R and 150 more for each rank.
static int PayFor(const Captain& c)
{
    const int pay = Native_RealesOn() ? 200 + 150 * c.rank : 0;
    War_ShipTaken(PowerOf(c.faction), c.rank);
    if (pay > 0) { Tick_RequestMoney(pay); { char t[64]; _snprintf_s(t, sizeof(t), _TRUNCATE, "Bounty: %d R", pay); Ui_Notice(t, 5.0f, 0xE8C878); } }
    return pay;
}

// N20: boarding outcomes, drained every worker loop, so a fleet hears of a boarding before it sees the ship leave.
void Naval_Drain()
{
    char f[512];
    for (int n = 0; n < 8; ++n) {
        OutEv* const front = g_out.Front(); if (!front) break;
        OutEv& e = *front;
        Captain* c = nullptr;
        for (Captain& k : g_cap) if (k.used && k.ent && ((k.ent == e.other && (!k.obj || !e.otherObj || k.obj == e.otherObj)) || k.ent == e.own)) { c = &k; break; }
        _snprintf_s(f, sizeof(f), _TRUNCATE, "\"tick\":%lu,\"flag\":%d,\"token\":\"%s\",\"label\":\"%s\",\"own\":\"%08X\",\"own_class\":%d,\"other\":\"%08X\",\"other_class\":%d,\"captain\":\"%s\"",
                    e.tick, e.flag, e.token, GameLabel(e.token), e.own, e.ownCls, e.other, e.otherCls, c ? c->name : "");
        Native_Emit("boarding_outcome", "info", f);
        { void Fleet_OnBoarding(uint32_t other, uint32_t own, const char* token, uint64_t obj); if (e.flag) Fleet_OnBoarding(e.other, e.own, e.token, e.otherObj); }
        if (c && e.flag) {
            const bool seize = !strcmp(e.token, "Seize");
            const bool spare = !strcmp(e.token, "Free") || !strcmp(e.token, "Sink");
            if (seize) {
                c->state = 2; g_capDirty = true; PayFor(*c); EmitCaptain("captain_retired", *c, "\"why\":\"seize\",\"label\":\"send to fleet\"");
                { char t[128]; _snprintf_s(t, sizeof(t), _TRUNCATE, "%s defeated: the %s joins your fleet", c->name, ClassName(c->cls)); Ui_Notice(t, 5.0f, 0xC0D0FF); }
            } else if (spare) {
                const uint32_t roll = Mix(g_seed ^ e.tick ^ c->ent) % 100;
                g_capDirty = true;
                char x[128]; _snprintf_s(x, sizeof(x), _TRUNCATE, "\"why\":\"%s\",\"label\":\"%s\",\"roll\":%u,\"return_pct\":%d,\"will_return\":%d", e.token, GameLabel(e.token), roll, g_returnPct, roll < (uint32_t)g_returnPct ? 1 : 0);
                if (roll < (uint32_t)g_returnPct) { c->state = 1; c->returns++; c->rank++; EmitCaptain("captain_will_return", *c, x); }
                else { c->state = 2; EmitCaptain("captain_lost", *c, x); }
                if (roll < (uint32_t)g_returnPct) { char t[128]; _snprintf_s(t, sizeof(t), _TRUNCATE, "%s survived (%s) and wants revenge", c->name, GameLabel(e.token)); Ui_Notice(t, 5.0f, 0xFFB060); }
            }
        }
        g_out.Pop();
    }
    static LONG told = 0; if (g_out.dropped != told) { told = g_out.dropped; char x[48]; _snprintf_s(x, sizeof(x), _TRUNCATE, "\"dropped\":%ld", told); Native_Emit("boarding_dropped", "warn", x); }
}

// N20: a tagged navy captain whose ship left the list with a broken hull, near krys and while the game was running, was sunk.
// The usual roll decides whether the captain lives to come back.
static void SunkCaptains(const uint32_t* now, int nn)
{
    for (Captain& c : g_cap) {
        if (!c.used || c.state != 0 || !c.ent) continue;
        float h, m; if (Sea_Hull(c.ent, &h, &m)) { c.hull = h; c.mx = m; }
        bool there = false; for (int i = 0; i < nn && !there; ++i) there = now[i] == c.ent;
        if (there || !Sea_Playing()) { c.goneAt = 0; continue; }
        if (!c.inRange || !fleet::WasSunk(c.hull, c.mx, true, nn == 0)) continue;
        if (!c.goneAt) { c.goneAt = GetTickCount(); continue; }
        if (GetTickCount() - c.goneAt < 8000) continue;   // a boarding result may still be on its way
        const uint32_t roll = Mix(g_seed ^ GetTickCount() ^ c.ent) % 100; const bool back = roll < (uint32_t)g_returnPct;
        const int pay = PayFor(c);
        c.state = back ? 1 : 2; c.inRange = false; c.ent = 0; c.goneAt = 0; if (back) { c.returns++; c.rank++; }
        g_capDirty = true;
        char x[96]; _snprintf_s(x, sizeof(x), _TRUNCATE, "\"roll\":%u,\"will_return\":%d,\"paid\":%d", roll, back ? 1 : 0, pay); EmitCaptain("captain_sunk", c, x);
        { char t[128]; _snprintf_s(t, sizeof(t), _TRUNCATE, back ? "%s survived and wants revenge" : "%s killed: ship sunk", c.name); Ui_Notice(t, 5.0f, 0xFFB060); }
        Feature_MarkPanelDirty();
    }
}

// Navy captains near krys who carry a name tag now.
int Naval_Watches(SeaWatch* w, int cap)
{
    int n = 0;
    for (const Captain& c : g_cap) if (n < cap && c.used && c.state == 0 && c.ent && c.announced && c.inRange) {
        SeaWatch& o = w[n++]; o = SeaWatch{}; o.ent = c.ent; o.cls = c.cls; o.color = c.returns ? 0xFF8A62 : 0xF0DDA0;
        _snprintf_s(o.title, sizeof(o.title), _TRUNCATE, "%s", c.name); _snprintf_s(o.sub, sizeof(o.sub), _TRUNCATE, "%s, %s", c.faction, ClassName(c.cls));
    }
    return n;
}

// Walks the naval list (call about every 2 s); census = also greet and name the captains near krys.
void Naval_Tick(bool census)
{
    char f[512];
    // N12: bind the swapped wave's new ship to the returning captain (first ship not seen by the previous scan, within
    // 2 km, not the Jackdaw), then queue the tougher hull on the game tick. Gives up after 90 s (captain stays due).
    {
        uint32_t now[256]; int nn = 0; float pp[3] = {}; bool hp = false;
        uint32_t bestE = 0; int bestC = -1; float bestD = 0; uint64_t bestO = 0;
        const LONG ri = g_retIdx;
        { void Naval_ReturnArmedEmit(); Naval_ReturnArmedEmit(); }   // the armed line before any bind (N12-v1 FAIL)
        __try {
            uint32_t w = 0, pl = 0, mgr = 0; Game_Look(&w, &pl, &mgr);
            if (pl) hp = Rd(pl + 0x40, pp, 12);
            const uint32_t list = mgr ? Rd32(mgr + 0x3E8) : 0;
            uint16_t cnt = 0; if (mgr) Rd((uintptr_t)mgr + 0x3EE, &cnt, 2);
            for (int i = 0; i < cnt && i < 256 && list; ++i) {
                const uint32_t hc = Rd32(list + (uint32_t)i * 0xD0u);
                const uint32_t ent = EntityOfHc(hc);
                const int cls = ClassOf(ent);
                if (cls < 0) continue;
                now[nn++] = ent;
                if (ri < 0 || !g_knownInit || cls == 7 || !hp) continue;
                bool seen = false; for (int k = 0; k < g_knownN && !seen; ++k) seen = g_known[k] == ent;
                if (seen) continue;
                float p[3]; if (!Rd(ent + 0x40, p, 12)) continue;
                const float d = sqrtf((p[0] - pp[0]) * (p[0] - pp[0]) + (p[1] - pp[1]) * (p[1] - pp[1]));
                if (d > 2000.0f || cls < bestC) continue;
                bestE = ent; bestC = cls; bestD = d; bestO = 0; Rd(hc + 0x0C, &bestO, 8);
            }
        } __except (EXCEPTION_EXECUTE_HANDLER) { nn = 0; bestE = 0; }
        if (ri >= 0 && ri < 16 && g_cap[ri].used) {
            Captain& c = g_cap[ri];
            if (bestE) {
                c.ent = bestE; c.hull = c.mx = -1; c.goneAt = 0; c.obj = bestO; c.cls = bestC; c.state = 0; c.inRange = true; c.nearAt = GetTickCount(); c.seenAt = GetTickCount();
                g_capDirty = true;
                char x[160]; _snprintf_s(x, sizeof(x), _TRUNCATE, "\"dist_m\":%.0f,\"from_level\":%d,\"to_level\":%d,\"bind_s\":%.1f", bestD, g_retFrom, g_retTo, (GetTickCount() - g_retAt) / 1000.0);
                EmitCaptain("captain_returned", c, x);
                { char t[160]; _snprintf_s(t, sizeof(t), _TRUNCATE, "%s returns for revenge: %s", c.name, ClassName(bestC)); Ui_Notice(t, 7.0f, 0xFF7050); }
                void Tick_RequestToughen(uint32_t ent, int pct); Tick_RequestToughen(bestE, 100 + 25 * (c.rank > 4 ? 4 : c.rank));
                InterlockedExchange(&g_retIdx, -1);
                Feature_MarkPanelDirty();
            } else if (GetTickCount() - g_retAt > 90000) {
                EmitCaptain("captain_return_missed", c, "\"why\":\"no new ship within 2 km in 90 s\"");
                InterlockedExchange(&g_retIdx, -1);
            }
        }
        if (nn) { memcpy(g_known, now, nn * 4); g_knownN = nn; g_knownInit = true; }
        SunkCaptains(now, nn);
    }
    if (g_capDirty) SaveCaptains();
    if (!census) return;
    int byCls[20] = {}; int total = 0; int bad = 0;
    float pp[3] = {}; bool havePlayer = false;
    __try {
        uint32_t w = 0, pl = 0, mgr = 0;
        if (!Game_Look(&w, &pl, &mgr) || !mgr) return;
        if (pl) havePlayer = Rd(pl + 0x40, pp, 12);
        const uint32_t list = Rd32((uintptr_t)mgr + 0x3E8);
        uint16_t cnt = 0; Rd((uintptr_t)mgr + 0x3EE, &cnt, 2);
        for (int i = 0; i < cnt && i < 256 && list; ++i) {
            const uint32_t hc = Rd32(list + (uint32_t)i * 0xD0u);
            const uint32_t ent = EntityOfHc(hc);
            const int cls = ClassOf(ent);
            if (cls < 0) { ++bad; continue; }
            ++total; if (cls < 20) byCls[cls]++;
            if (!HighLevel(cls) || !havePlayer) continue;
            { bool Fleet_Owns(uint32_t ent); if (Fleet_Owns(ent)) continue; }   // N19: a pirate fleet's ship is not a navy nemesis
            float p[3]; if (!Rd(ent + 0x40, p, 12)) continue;
            const float d = sqrtf((p[0] - pp[0]) * (p[0] - pp[0]) + (p[1] - pp[1]) * (p[1] - pp[1]));
            if (d > g_rangeM) { for (Captain& k : g_cap) if (k.used && k.ent == ent) k.inRange = false; continue; }
            uint64_t obj = 0; Rd(hc + 0x0C, &obj, 8);
            Captain* c = CaptainFor(ent, obj, cls, true);
            if (!c) continue;
            c->seenAt = GetTickCount();
            // N2b: the notice comes back each time the ship comes into range again (at most once a minute)
            if (c->announced && !c->inRange && c->state != 2 && GetTickCount() - c->nearAt >= 60000) {
                c->nearAt = GetTickCount();
                char x[64]; _snprintf_s(x, sizeof(x), _TRUNCATE, "\"dist_m\":%.0f", d);
                EmitCaptain("captain_near", *c, x);
                { char t[160]; _snprintf_s(t, sizeof(t), _TRUNCATE, "%s (%s), %s", c->name, c->faction, ClassName(cls)); Ui_Notice(t, 6.0f, 0xFFE080); }
                Feature_MarkPanelDirty();
            }
            c->inRange = true;
            if (!c->announced) {
                c->announced = true; c->nearAt = GetTickCount(); Feature_MarkPanelDirty();
                char x[64]; _snprintf_s(x, sizeof(x), _TRUNCATE, "\"dist_m\":%.0f", d);
                EmitCaptain("captain_sighted", *c, x);
                { char t[160]; _snprintf_s(t, sizeof(t), _TRUNCATE, "%s (%s), %s", c->name, c->faction, ClassName(cls)); Ui_Notice(t, 6.0f, 0xFFE080); }
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        Native_Emit("naval_census", "fail", "\"reason\":\"exception\"");
        return;
    }
    if (g_capDirty) { SaveCaptains(); Feature_MarkPanelDirty(); }
    static DWORD lastAt; const DWORD now = GetTickCount();
    if (now - lastAt >= 10000) {
        lastAt = now;
        _snprintf_s(f, sizeof(f), _TRUNCATE, "\"ships\":%d,\"bad\":%d,\"gunboat\":%d,\"schooner\":%d,\"brig\":%d,\"frigate\":%d,\"manowar\":%d,\"jackdaw\":%d,\"legendary\":%d,\"player\":[%.1f,%.1f,%.1f]",
                    total, bad, byCls[1], byCls[2], byCls[3], byCls[4], byCls[6], byCls[7], byCls[8] + byCls[9] + byCls[10] + byCls[11] + byCls[12] + byCls[13] + byCls[14] + byCls[15] + byCls[16], pp[0], pp[1], pp[2]);
        Native_Emit("naval_census", "info", f);
        // N16: the nearest AI ship (not the Jackdaw) and where it is
        uint32_t Naval_NearestShip(const float pp[3], float rangeM, int* clsOut, uint64_t* objOut, float* dOut);
        int nc = -1; uint64_t no = 0; float nd = 0, np[3] = {};
        const uint32_t ne = Naval_NearestShip(pp, 1.0e6f, &nc, &no, &nd);
        if (ne && Rd(ne + 0x40, np, 12)) {
            _snprintf_s(f, sizeof(f), _TRUNCATE, "\"ent\":\"%08X\",\"class\":%d,\"dist_m\":%.0f,\"pos\":[%.1f,%.1f,%.1f]", ne, nc, nd, np[0], np[1], np[2]);
            Native_Emit("naval_nearest", "info", f);
        }
    }
}

// the pause page: navy captains, the ones due back first, then those still sailing, then the finished. Returns lines written.
int Naval_PanelLines(char lines[][160], int maxLines)
{
    int n = 0;
    static const int kOrder[3] = { 1, 0, 2 };
    for (int st : kOrder) for (int i = 15; i >= 0 && n + 2 <= maxLines; --i) {
        const Captain& c = g_cap[i];
        if (!c.used || c.state != st) continue;
        _snprintf_s(lines[n++], 160, _TRUNCATE, "%s%s\t%s", st == 1 ? "! " : "", c.name, st == 1 ? "wants revenge" : (st == 2 ? "finished" : "at sea"));
        _snprintf_s(lines[n++], 160, _TRUNCATE, "~ %s, %s, rank %d%s", c.faction, ClassName(c.cls), c.rank, c.returns ? ", returned" : "");
    }
    return n;
}

// the nearest AI ship (any class but the Jackdaw, 7) within rangeM of pp; reads only (any thread).
uint32_t Naval_NearestShip(const float pp[3], float rangeM, int* clsOut, uint64_t* objOut, float* dOut)
{
    uint32_t best = 0; float bd = rangeM;
    __try {
        uint32_t w = 0, pl = 0, mgr = 0;
        if (!Game_Look(&w, &pl, &mgr) || !mgr) return 0;
        const uint32_t list = Rd32((uintptr_t)mgr + 0x3E8);
        uint16_t cnt = 0; Rd((uintptr_t)mgr + 0x3EE, &cnt, 2);
        for (int i = 0; i < cnt && i < 256 && list; ++i) {
            const uint32_t hc = Rd32(list + (uint32_t)i * 0xD0u);
            const uint32_t ent = EntityOfHc(hc);
            const int cls = ClassOf(ent);
            if (cls < 0 || cls == 7) continue;
            float p[3]; if (!Rd(ent + 0x40, p, 12)) continue;
            const float d = sqrtf((p[0] - pp[0]) * (p[0] - pp[0]) + (p[1] - pp[1]) * (p[1] - pp[1]));
            if (d >= bd) continue;
            bd = d; best = ent; *clsOut = cls; *dOut = d; uint64_t obj = 0; Rd(hc + 0x0C, &obj, 8); *objOut = obj;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) { return 0; }
    return best;
}

// N12 hooks for native_return.cpp (spawner job thread): is a captain due, and claim one for this wave
bool Naval_ReturnWanted()
{
    if (g_retIdx >= 0) return false;
    for (const Captain& c : g_cap) if (c.used && c.state == 1) return true;
    return false;
}
void Naval_ReturnArmed(int fromLevel, int toLevel)
{
    for (int i = 0; i < 16; ++i) if (g_cap[i].used && g_cap[i].state == 1) {
        g_retFrom = fromLevel; g_retTo = toLevel; g_retAt = GetTickCount();
        InterlockedExchange(&g_retIdx, i);
        return;
    }
}
void Naval_ReturnArmedEmit()   // worker: log the armed wave once
{
    static LONG last = -2;
    const LONG ri = g_retIdx;
    if (ri == last) return;
    last = ri;
    if (ri >= 0 && ri < 16) { char x[96]; _snprintf_s(x, sizeof(x), _TRUNCATE, "\"from_level\":%d,\"to_level\":%d", g_retFrom, g_retTo); EmitCaptain("captain_return_armed", g_cap[ri], x); }
}
// N12 test driver (CaptainTest=1): one due captain (state "will return", a frigate's rank) made at install when none is
// due, so a hidden run can show the return without a boarding. Labelled test_seed in the journal.
void Naval_SeedTestCaptain()
{
    for (const Captain& c : g_cap) if (c.used && c.state == 1) return;
    Captain* c = CaptainFor(0xFFFFFFF0u, 0, 4, true);
    if (!c) return;
    c->state = 1; c->returns = 1; c->rank = 2; c->ent = 0; c->announced = true; g_capDirty = true;
    EmitCaptain("captain_will_return", *c, "\"why\":\"test_seed\"");
    SaveCaptains();
}
