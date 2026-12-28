// AC4LivingCaribbean N28 - see native_ask.h. Read from the exe 2026-12-23, not run yet when this was written:
//   0x00FC4500 cdecl(DecisionMenu*, char 0) posts the event that opens the game's choice window, as the boarding does at 0x0130D6C0.
//   DecisionMenu 0x4C bytes: ctor 0x017BD3F0, dtor 0x017B4910 (thiscall); 0x017CA4E0(this, 2) = two plain answers; +0x0C kind (1 = the paused
//   page with the HUD hidden, what boarding uses), +0x10 the answer that starts selected, +0x48 = 0: no "back" button.
//   Our copy of the page asks ALC_ASK when it opens, shows our text and answers, sends "alc_pick_<n>" and closes with the game's own selectChoice -1.
// The game's state: work\phase7\facts\S2-state-and-changes.md.
#include "common.h"
#include "crash.h"
#include "features.h"
#include "native_ask.h"

#include <stdio.h>
#include <string.h>
#include <wchar.h>

LONG Tick_PlayerTicks();
bool Hunt_MissionOwnsWaves();
bool Fleet_Active();
bool Pages_IsOpen();
namespace {
enum { A_NONE = 0, A_WAIT = 1, A_OPEN = 2, A_SHOWN = 3, A_DONE = 4, A_FAILED = 5 };
volatile LONG g_st = A_NONE, g_pick = -1, g_openAt = 0, g_failed = 0, g_kind = 1;
AskText g_ask; SRWLOCK g_lock = SRWLOCK_INIT; LONG g_ticksAtOpen = 0, g_ticksAtShown = 0; int g_why = -1; DWORD g_freeSince = 0;
GameNow g_now = {}; DWORD g_nowAt = 0; SRWLOCK g_nowLock = SRWLOCK_INIT;
void Emit(const char* e, const char* o, const char* f) { Journal_EmitCard("N28", "ask", e, o, f, nullptr); }
bool Rd(uintptr_t a, void* o, size_t n) { __try { memcpy(o, (const void*)a, n); return true; } __except (EXCEPTION_EXECUTE_HANDLER) { return false; } }
uint32_t R4(uintptr_t a) { uint32_t v = 0; Rd(a, &v, 4); return v; }
uint8_t R1(uintptr_t a, uint8_t bad) { uint8_t v = bad; return Rd(a, &v, 1) ? v : bad; }
float RF(uintptr_t a, float bad) { float v = bad; return Rd(a, &v, 4) && v == v ? v : bad; }

struct Entry { uint32_t at; uint8_t b[6]; };
bool Same(const Entry* k, int n, const char* what)
{
    for (int i = 0; i < n; ++i) { uint8_t b[6]; if (Rd(k[i].at, b, 6) && !memcmp(b, k[i].b, 6)) continue;
        char f[80]; _snprintf_s(f, sizeof(f), _TRUNCATE, "\"for\":\"%s\",\"at\":\"%08X\"", what, k[i].at); Emit("code_check", "fail", f); return false; }
    return true;
}
bool AskCode()
{
    static const Entry k[] = { { 0x00FC4500u, { 0x55, 0x8B, 0xEC, 0x56, 0xE8, 0x17 } }, { 0x017BD3F0u, { 0x53, 0x33, 0xDB, 0x56, 0x8B, 0xF1 } },
        { 0x017B4910u, { 0x55, 0x8B, 0xEC, 0x51, 0x56, 0x8B } }, { 0x017CA4E0u, { 0x55, 0x8B, 0xEC, 0x81, 0xEC, 0xB4 } } };
    static int ok = -1; if (ok < 0) ok = Same(k, 4, "choice window") ? 1 : 0; return ok == 1;
}
bool Open(int kind)
{
    __declspec(align(8)) uint8_t d[0x60] = {};
    __try {
        ((void*(__thiscall*)(void*))0x017BD3F0u)(d); ((void(__thiscall*)(void*, int))0x017CA4E0u)(d, 2);
        *(int*)(d + 0x0C) = kind; *(int*)(d + 0x10) = 0; d[0x48] = 0;
        ((void(__cdecl*)(void*, char))0x00FC4500u)(d, 0);
        ((void(__thiscall*)(void*))0x017B4910u)(d);
        return true;
    } __except (Own_Fault(GetExceptionInformation(), "choice window")) { return false; }
}
enum { B_FREE = 0, B_NOWORLD, B_PAGE, B_HUD, B_STACK, B_REBUILD, B_REPLAY, B_MISSION, B_FIGHT, B_ALERT, B_LOOK, B_SEA, B_BOARD, B_OURFIGHT, B_JUST, B_COUNT };
int Blocked(uint32_t W)   // game tick
{
    const uint32_t H = R4(0x04DE3788u), U = R4(0x04DE4D34u), MM = R4(0x02AC1E8Cu); if (!W || !H || !U || !MM) return B_NOWORLD;
    const uint32_t NM = R4(W + 0x8F4), CLM = R4(W + 0x8E0); if (!NM || !CLM) return B_NOWORLD;
    if (R4(U + 0xBF8) != 0x04DD5F8Cu || R4(U + 0xBBC) || Pages_IsOpen()) return B_PAGE;
    const uint32_t mode = R4(H + 0x350); if (mode != 2 && mode != 3) return B_HUD;   // scripted scene, spyglass, travel speed, loading, a small game
    const int top = (int)R4(H + 0x3C0); for (int i = 0; i <= top && i < 27; ++i) { const uint32_t m = R4(H + 0x354 + 4 * i); if (m == 0 || m == 14 || m == 25) return B_STACK; }
    if (R1(MM + 0x131, 2) & 2) return B_REBUILD;
    if (R1(MM + 0x2E, 1)) return B_REPLAY;
    if (Hunt_MissionOwnsWaves()) return B_MISSION;
    __try {
        if (((bool(__thiscall*)(void*))0x00623C70u)((void*)(uintptr_t)MM)) return B_MISSION;
        if (((bool(__cdecl*)(uint32_t))0x01310590u)(W)) return B_FIGHT;
        if (((bool(__thiscall*)(void*))0x01002E20u)((void*)(uintptr_t)CLM)) return B_ALERT;
        if (((bool(__thiscall*)(void*))0x01013D20u)((void*)(uintptr_t)CLM)) return B_LOOK;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return B_NOWORLD; }
    const int sea = (int)R4(NM + 0x1CC); if (sea >= 1 && sea <= 3) return B_SEA;
    if (R4(NM + 0x304) || R1(NM + 0x404, 1) || R1(NM + 0x40F, 1)) return B_BOARD;
    if (Fleet_Active()) return B_OURFIGHT;
    return B_FREE;
}
}  // namespace

const char* Game_BusyText(int w)
{
    static const char* const k[B_COUNT] = { "free", "no world", "a page is open", "hud mode", "scripted scene", "mission rebuild", "replay", "mission", "fight", "guards alerted", "guards looking", "sea fight near", "boarding", "our fleet fight", "just now" };
    return w >= 0 && w < B_COUNT ? k[w] : "?";
}
void Game_Read(uint32_t W)
{
    GameNow g = {}; g.busy = Blocked(W); g.where = -1; g.hour = -1; g.weather = -1; g.hull = -1;
    const uint32_t NM = W ? R4(W + 0x8F4) : 0, TM = W ? R4(W + 0x8F0) : 0;
    if (NM) { g.helm = R1(NM + 0x425, 0) == 1; g.boarding = R4(NM + 0x304) || R1(NM + 0x404, 1) || R1(NM + 0x40F, 1); g.fire = g.helm && (g.busy == B_FIGHT || g.busy == B_SEA); const int w = (int)R4(NM + 0x290); g.where = w >= 0 && w <= 4 ? w : -1; const float h = RF(NM + 0x32C, -1); g.hull = h >= 0 && h <= 1.01f ? h : -1; }
    if (TM && R4(TM) == 0x01E3F878u) { const float h = RF(R4(TM + 0xB4), -1); g.hour = h >= 0 && h <= 24.0f ? h : -1; }
    { const uint32_t c = R4(0x02748600u); uint32_t o = 0; int32_t f = 0; if (c && Rd(c, &o, 4) && Rd(c + 8, &f, 4) && f < 0 && o) { const int k = (int)R4(o + 0x118); g.weather = k >= 0 && k <= 5 ? k : -1; } }
    g.storm = g.weather == 4 || (NM && (int)R4(NM + 0x198) > 0 && (int)R4(NM + 0x198) < 1000);
    static int last = -1; if (g.busy != last) { last = g.busy; char f[160]; _snprintf_s(f, sizeof(f), _TRUNCATE, "\"why\":\"%s\",\"helm\":%d,\"where\":%d,\"hour\":%.1f,\"weather\":%d,\"storm\":%d,\"hull\":%.2f", Game_BusyText(g.busy), g.helm, g.where, g.hour, g.weather, g.storm, g.hull); Emit("game_state", "info", f); }
    AcquireSRWLockExclusive(&g_nowLock); g_now = g; g_nowAt = GetTickCount() | 1; ReleaseSRWLockExclusive(&g_nowLock);
}
bool Game_Now(GameNow* g) { AcquireSRWLockShared(&g_nowLock); *g = g_now; const DWORD at = g_nowAt; ReleaseSRWLockShared(&g_nowLock); return at && (int)(GetTickCount() - at) <= 1000; }   // signed: at can be 1 ms ahead (| 1), unsigned that was "no world" (N28-U5)

bool Ask_Ready() { return !g_failed && AskCode(); }
bool Ask_Busy() { return g_st != A_NONE; }
bool Ask_Post(const AskText& a)
{
    if (!Ask_Ready() || a.n < 1 || a.n > 4 || g_st != A_NONE) return false;
    AcquireSRWLockExclusive(&g_lock); g_ask = a; ReleaseSRWLockExclusive(&g_lock);
    g_pick = -1; g_why = -1; g_freeSince = 0; InterlockedExchange(&g_st, A_WAIT); return true;
}
const LONG kLater = 4;   // N28g: B, or the window closed some other way: no answer, the story asks again
int Ask_Take()   // -1 nothing yet, -2 the window does not work, -3 later, else the answer
{
    if (g_st == A_OPEN && GetTickCount() - (DWORD)g_openAt > 15000 && InterlockedCompareExchange(&g_st, A_FAILED, A_OPEN) == A_OPEN) { InterlockedExchange(&g_failed, 1); Emit("ask_not_shown", "fail", "\"why\":\"the page never asked\""); }
    if (g_st == A_SHOWN && Tick_PlayerTicks() - g_ticksAtShown > 120) {   // the world runs again, so the window is gone: closed some other way = later, nothing is chosen for the player
        InterlockedExchange(&g_pick, kLater);
        if (InterlockedCompareExchange(&g_st, A_DONE, A_SHOWN) == A_SHOWN) Emit("ask_closed", "warn", "\"why\":\"no answer came, asked again later\"");
    }
    if (InterlockedCompareExchange(&g_st, A_NONE, A_FAILED) == A_FAILED) return -2;
    if (InterlockedCompareExchange(&g_st, A_NONE, A_DONE) != A_DONE) return -1;
    char f[96]; _snprintf_s(f, sizeof(f), _TRUNCATE, "\"pick\":%ld,\"ticks_while_open\":%ld", g_pick, Tick_PlayerTicks() - g_ticksAtOpen); Emit("ask_answer", "pass", f);
    return g_pick == kLater ? -3 : (int)g_pick;
}
bool Ask_Want() { return g_st == A_WAIT; }
void Ask_GameTick()
{
    if (g_st != A_WAIT) return;
    const DWORD now = GetTickCount(); GameNow g; int w = Game_Now(&g) ? g.busy : B_NOWORLD;
    if (w) g_freeSince = 0; else { if (!g_freeSince) g_freeSince = now | 1; if ((int)(now - g_freeSince) < 2000) w = B_JUST; }   // free for two seconds
    if (w != g_why) { g_why = w; char f[96]; _snprintf_s(f, sizeof(f), _TRUNCATE, "\"why\":\"%s\"", Game_BusyText(w)); Emit("ask_wait", "info", f); }
    if (w || InterlockedCompareExchange(&g_st, A_OPEN, A_WAIT) != A_WAIT) return;
    g_ticksAtOpen = Tick_PlayerTicks(); InterlockedExchange(&g_openAt, (LONG)now);
    const uint32_t hud = R4(R4(0x04DE3788u) + 0x350); const bool ok = Open((int)g_kind);
    char f[120]; _snprintf_s(f, sizeof(f), _TRUNCATE, "\"kind\":%ld,\"hud_mode\":%u,\"answers\":%d", g_kind, hud, g_ask.n); Emit("ask_open", ok ? "pass" : "fail", f);
    if (!ok) { InterlockedExchange(&g_failed, 1); InterlockedExchange(&g_st, A_FAILED); }
}
static size_t Esc(char* o, size_t n, size_t cap, const char* s)   // the page writes html; "~" and new lines are our separators
{
    for (; *s && n + 8 < cap; ++s) { const char* r = *s == '&' ? "&amp;" : *s == '<' ? "&lt;" : *s == '>' ? "&gt;" : *s == '\n' || *s == '~' ? " " : nullptr; if (r) { strcpy_s(o + n, cap - n, r); n += strlen(r); } else o[n++] = *s; }
    o[n] = 0; return n;
}
bool Ask_Page(wchar_t* out, size_t cap)   // menu thread; page: line 1 title, line 2 text, then one line per answer
{
    out[0] = 0;
    if (InterlockedCompareExchange(&g_st, A_SHOWN, A_OPEN) != A_OPEN) return true;
    g_ticksAtShown = Tick_PlayerTicks();
    char t[2400]; SharedLock held(&g_lock);
    size_t n = Esc(t, 0, sizeof(t), g_ask.title); t[n++] = '\n'; n = Esc(t, n, sizeof(t), g_ask.text);
    for (int i = 0; i < g_ask.n; ++i) { t[n++] = '\n'; n = Esc(t, n, sizeof(t), g_ask.name[i]); }
    if (!MultiByteToWideChar(CP_UTF8, 0, t, -1, out, (int)cap)) out[0] = 0;
    return true;
}
void Ask_Picked(int n) { if (n < 0 || n > kLater) return; InterlockedExchange(&g_pick, n); InterlockedCompareExchange(&g_st, A_DONE, A_SHOWN); }
bool Ask_Test(const char* t)
{
    int k = 0; if (sscanf_s(t, "ask %d", &k) != 1) return false;
    InterlockedExchange(&g_kind, k); AskText a = {}; strcpy_s(a.title, "A merchant with sweating hands");
    strcpy_s(a.text, "The last piece was never cut from the map. It was a rhyme, and the old sailor has been singing it in taverns for thirty years for drinks. Nobody ever listened to the second verse. One of your crew did, once, and has been waiting ever since for somebody to ask what it said. You ask.");
    a.n = 4; strcpy_s(a.name[0], "Hear the captain out, then decide it."); strcpy_s(a.name[1], "Take the cargo"); strcpy_s(a.name[2], "Give them water and sail on"); strcpy_s(a.name[3], "Sail past");
    const bool ok = Ask_Post(a); Emit("ask_test", ok ? "pass" : "fail", nullptr); return true;
}
