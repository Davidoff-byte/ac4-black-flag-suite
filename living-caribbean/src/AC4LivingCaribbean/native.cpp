// AC4LivingCaribbean CORE-V5 - native bridge, step 1 (pause-menu page + LB input, log only).
//
// Every flag here is default OFF ([Native] Enable=0): with it off this file installs nothing and writes nothing.
//
// 1a. Pause menu. The menu mod forge Mods\LivingCaribbeanUI (work\phase6\ui\build_ui.py) adds "living caribbean" to the
//     pause root; it opens our page menuLivingCaribbean, whose items call Scimitar.send("alc_...") -> fscommand2("Send", id).
//     The game hands every page command to the menu handler base sub_803E50 (AC4BFSP.exe, thiscall(this, int* out, int,
//     int count (low word), wchar_t** args, int), retn 14h, args[0] = command id; proven live by the Map Creator 2026-12-17,
//     prologue read from the exe 2026-12-21: 55 8B EC 83 EC 7C). We take ids that start with "alc_" and pass the rest on.
//     The Map Creator detours the same function from its DllMain; we install later (InstallDelayMs) and, when the first
//     byte is already an E9, chain onto it (its jump now targets us, we call where it pointed). The page's preShow /
//     preHide send alc_page_open / alc_page_close; while the page is open the Director panel (overlay text) is shown.
// 1b. LB. The XInput pad poll sub_A28A50 (thiscall, no args, plain ret; its only reference is the vtable slot 0x025A5490,
//     no direct E8/E9 caller in .text - exe scan 2026-12-21) copies the current button bytes pad+0x1D0..0x1DF to the
//     previous ones pad+0x1C0..0x1CF and then sets byte 0x1DB = (wButtons & 0x0100) = LEFT_SHOULDER (button index 11,
//     "ShoulderLeft2"; TARGETED-NAMES-2026-12-21.md). We swap that vtable slot, call the original first, then READ
//     0x1DB. Nothing is written to the pad. Tap = released before HoldMs, hold = still down at HoldMs.
#include "common.h"
#include "native_fx.h"
#include "crash.h"
#include "features.h"
#include "native_pages.h"
#include "native_ask.h"
#include "native_world_menu.h"
#include "native_war.h"
#include "../overlay/overlay_api.h"
#include "native_sea.h"
#include "ring.h"

#include <process.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>

extern bool g_overlayOk;
static bool g_ovl = false;   // overlay really initialised (set by Native_Start's caller)

void Fleet_KillChosen(bool on); void Fleet_Stop();
const char* PageFile_Notice(bool ask); extern bool g_noSave; LONG Tick_PlayerTicks();
void Guards_Install(); void Guards_Report();   // guards.cpp

namespace {

const uintptr_t kMenuCmd = 0x00803E50u;
const uint8_t kMenuPro[6] = { 0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x7C };
const uintptr_t kPadPollSlot = 0x025A5490u;
const uintptr_t kPadPoll = 0x00A28A50u;
const uint32_t kLbCur = 0x1DB, kLbPrev = 0x1CB;

typedef int* (__fastcall* MenuCmdFn)(void* self, void* edx, int* out, int a3, int count, wchar_t** args, int a6);
typedef void(__fastcall* PadPollFn)(void* self, void* edx);
MenuCmdFn g_menuOrig = nullptr;
PadPollFn g_padOrig = nullptr;
bool g_padSwapped = false;

int g_enable = 0, g_menuEnable = 0, g_padEnable = 0, g_installDelayMs = 8000, g_holdMs = 500;
int g_captainReturn = 0, g_captainTest = 0;
int g_shipTags = 0, g_testCommands = 0, g_fleetGapS = 480;
int g_fleets = 0, g_fleetTest = 0, g_fleetCaptains = 30, g_fleetPirate = 0;
int g_followers = 0, g_followerHire = 200, g_followerBhv = 1, g_followerXdm = -40278, g_followerYdm = 40899, g_followerBindM = 3;
int g_gameTick = 0, g_moneyTest = 0, g_reales = 0, g_chargeTest = 0;
int g_huntTelemetry = 0, g_huntRateSec = 0, g_contractsMenu = 0, g_huntHeat = 0, g_huntL[4] = { 240, 150, 90, 60 };
int g_navalOutcome = 0, g_navalCensus = 0, g_navalSeed = 7331, g_navalRangeM = 400, g_navalReturnPct = 50;

// ---- event ring: producers are game threads (menu handler, pad poll), consumer is our thread --------------------
enum { EV_MENU = 1, EV_LB_DOWN, EV_LB_HOLD, EV_LB_UP };
struct Ev { int type; uint32_t pad; DWORD tick; DWORD a; char text[64];  LONG ran; };
Ring<Ev, 256> g_ring = {};

void Push(int type, uint32_t pad, DWORD a, const char* text)
{
    Ev* const slot = g_ring.Claim(); if (!slot) return;
    Ev& e = *slot;
    e.type = type; e.pad = pad; e.tick = GetTickCount(); e.ran = Tick_PlayerTicks(); e.a = a;
    e.text[0] = 0;
    if (text) strncpy_s(e.text, sizeof(e.text), text, _TRUNCATE);
    g_ring.Publish(slot);
}

// ---- menu ----------------------------------------------------------------------------------------------------
volatile LONG g_pageOpen = 0;
volatile LONG g_shownByPage = 0;
volatile LONG g_view = 0;   // what the page shows: 0 sea chart, 1 captains, 2 contracts, 3 ports, 4 word at sea
int ViewOf(const char* id)
{
    static const struct { const char* id; int view; } k[] = { { "alc_chart", 0 }, { "alc_status", 0 }, { "alc_hunt_next", 0 }, { "alc_hunt_king", 0 }, { "alc_hunt_off", 0 },
        { "alc_nemesis", 1 }, { "alc_contracts", 2 }, { "alc_contract_accept", 2 }, { "alc_contract_reject", 2 }, { "alc_contract_abandon", 2 }, { "alc_empire", 3 }, { "alc_news", 4 } };
    for (const auto& e : k) if (!strcmp(id, e.id)) return e.view;
    return -1;
}

void Command(const wchar_t* id)
{
    char a[64];
    WideCharToMultiByte(CP_UTF8, 0, id, -1, a, sizeof(a), nullptr, nullptr);
    a[sizeof(a) - 1] = 0;
    if (!strncmp(a, "alc_p_", 6)) { Push(EV_MENU, 0, 0, a); return; }   // reports of the test page: journal only, no panel
    if (!strncmp(a, "alc_at_", 7) || !strncmp(a, "alc_do_", 7)) {   // the game-made page: the row krys is on, or a choice
        int tab = 0, row = 0; char b = 0;
        if (Pages_Send(a, &tab, &row, &b) && b) {
            static char lastDo[64]; static DWORD lastDoAt; const DWORD t = GetTickCount();
            if (!strcmp(a, lastDo) && t - lastDoAt < 400) { lastDoAt = t; return; }
            strcpy_s(lastDo, a); lastDoAt = t; Push(EV_MENU, 0, 0, a);
        }
        return;
    }
    if (!strncmp(a, "alc_pick_", 9) && a[9] >= '0' && a[9] <= '4') { Ask_Picked(a[9] - '0'); Push(EV_MENU, 0, 0, a); return; }   // N28: the answer to a question of ours
    if (!strcmp(a, "alc_kill_1") || !strcmp(a, "alc_kill_0")) { Fleet_KillChosen(a[9] == '1'); Push(EV_MENU, 0, 0, a); return; }   // the choice page, just before selectChoice
    if (!strcmp(a, "alc_ui_open") || !strcmp(a, "alc_ui_close")) { InterlockedExchange(&g_pageOpen, a[7] == 'o'); Pages_Opened(a[7] == 'o'); Push(EV_MENU, 0, 0, a); return; }
    // one press can arrive more than once (menu key repeat, Map Creator 2026-12-17): the same id within 400 ms is one
    static char last[64]; static DWORD lastAt;
    const DWORD now = GetTickCount();
    if (!strcmp(a, last) && now - lastAt < 400) { lastAt = now; return; }
    strcpy_s(last, sizeof(last), a); lastAt = now;
    if (!strcmp(a, "alc_page_open")) {
        InterlockedExchange(&g_pageOpen, 1);
        InterlockedExchange(&g_view, 0);
        if (g_ovl && !Overlay_IsPanelVisible()) { InterlockedExchange(&g_shownByPage, 1); Overlay_SetPanelVisible(1); }
        Feature_MarkPanelDirty();
    } else if (!strcmp(a, "alc_page_close")) {
        InterlockedExchange(&g_pageOpen, 0);
        if (g_ovl && InterlockedExchange(&g_shownByPage, 0)) Overlay_SetPanelVisible(0);
    } else {
        // contracts board (step 4): the page's items become the O4 director's own key edges ([Native] Contracts=1)
        // N4-v3: the press is handed to the director by the worker AFTER it journals menu_cmd (see EV_MENU below), so a
        // director answer can never be journaled ahead of the command it answers (N4-v2 run G2: reject answered 7 ms early).
        { const int v = ViewOf(a); if (v >= 0) InterlockedExchange(&g_view, v); }
        if (g_ovl && !Overlay_IsPanelVisible()) { InterlockedExchange(&g_shownByPage, 1); Overlay_SetPanelVisible(1); }
        Feature_MarkPanelDirty();
    }
    Push(EV_MENU, 0, 0, a);
}

}  // namespace
namespace {
int* __fastcall MenuHook(void* self, void* edx, int* out, int a3, int count, wchar_t** args, int a6)
{
    Hook_Seen(HK_MENU);
    const wchar_t* id = nullptr;
    __try { if ((uint16_t)count && args) id = args[0]; } __except (EXCEPTION_EXECUTE_HANDLER) { id = nullptr; }
    if (id) {
        bool ours = false;
        __try { ours = !wcsncmp(id, L"alc_", 4); } __except (EXCEPTION_EXECUTE_HANDLER) { ours = false; }
        if (ours) {
            __try { Command(id); } __except (Own_Fault(GetExceptionInformation(), "menu command")) {}
            if (out) *out = 0;
            return out;
        }
    }
    return g_menuOrig(self, edx, out, a3, count, args, a6);
}

// mode: 1 = fresh detour (stolen 6 bytes), 2 = chained onto an existing E9, <0 = refused
int InstallMenu(char* how, size_t cap)
{
    uint8_t* p = (uint8_t*)kMenuCmd;
    uint8_t cur[6];
    if (!ReadMemGuarded(kMenuCmd, cur, 6)) { strcpy_s(how, cap, "unreadable"); return -1; }
    _snprintf_s(how, cap, _TRUNCATE, "%02X %02X %02X %02X %02X %02X", cur[0], cur[1], cur[2], cur[3], cur[4], cur[5]);
    DWORD old;
    if (!memcmp(cur, kMenuPro, 6)) return Patch_Jump(kMenuCmd, kMenuPro, 6, (void*)&MenuHook, (void**)&g_menuOrig, how, cap);
    if (cur[0] == 0xE9) {
        const uintptr_t prev = kMenuCmd + 5 + *(int32_t*)(cur + 1);
        g_menuOrig = (MenuCmdFn)(void*)prev;
        if (!VirtualProtect(p, 5, PAGE_EXECUTE_READWRITE, &old)) return -3;
        InterlockedExchange((volatile LONG*)(p + 1), (LONG)((uintptr_t)&MenuHook - (kMenuCmd + 5)));
        VirtualProtect(p, 5, old, &old);
        FlushInstructionCache(GetCurrentProcess(), p, 5);
        char t[48]; _snprintf_s(t, sizeof(t), _TRUNCATE, " chained-to %08X", (unsigned)prev);
        strcat_s(how, cap, t);
        return 2;
    }
    return -4;
}

void Emit(const char* event, const char* outcome, const char* fields);
LONG Frames() { return Overlay_Frames(); }   // N29r: every picture, also with our drawing switched off

// ---- pad -----------------------------------------------------------------------------------------------------
struct PadTrack { void* pad; DWORD downAt; bool down; bool holdSent; };
PadTrack g_pads[4];

void __fastcall PadPollHook(void* self, void* edx)
{
    Hook_Seen(HK_PAD); g_padOrig(self, edx);
    uint8_t cur = 0, prev = 0;
    __try { cur = *((uint8_t*)self + kLbCur); prev = *((uint8_t*)self + kLbPrev); }
    __except (EXCEPTION_EXECUTE_HANDLER) { return; }
    (void)prev;
    PadTrack* t = nullptr;
    for (int i = 0; i < 4 && !t; ++i) if (g_pads[i].pad == self) t = &g_pads[i];
    for (int i = 0; i < 4 && !t; ++i) if (!g_pads[i].pad) { g_pads[i].pad = self; t = &g_pads[i]; }
    if (!t) return;
    const DWORD now = GetTickCount();
    if (cur && !t->down) {
        t->down = true; t->holdSent = false; t->downAt = now;
        Push(EV_LB_DOWN, (uint32_t)(uintptr_t)self, 0, nullptr);
    } else if (cur && t->down && !t->holdSent && now - t->downAt >= (DWORD)g_holdMs) {
        t->holdSent = true;
        Push(EV_LB_HOLD, (uint32_t)(uintptr_t)self, now - t->downAt, nullptr);
    } else if (!cur && t->down) {
        t->down = false;
        Push(EV_LB_UP, (uint32_t)(uintptr_t)self, now - t->downAt, t->holdSent ? "hold" : "tap");
    }
}

bool InstallPad(char* how, size_t cap)
{
    uint32_t v = 0;
    if (!ReadMemGuarded(kPadPollSlot, &v, 4)) { strcpy_s(how, cap, "slot unreadable"); return false; }
    _snprintf_s(how, cap, _TRUNCATE, "slot %08X = %08X", (unsigned)kPadPollSlot, (unsigned)v);
    if (v != kPadPoll) return false;
    g_padOrig = (PadPollFn)(uintptr_t)v;
    DWORD old;
    if (!VirtualProtect((void*)kPadPollSlot, 4, PAGE_READWRITE, &old)) return false;
    InterlockedExchange((volatile LONG*)kPadPollSlot, (LONG)(uintptr_t)&PadPollHook);
    VirtualProtect((void*)kPadPollSlot, 4, old, &old);
    g_padSwapped = true;
    return true;
}

void Emit(const char* event, const char* outcome, const char* fields) { Journal_EmitCard("N1", "native", event, outcome, fields, nullptr); }
}  // namespace
#include "native_ask.h"
#include "native_war.h"
int Naval_Install(int seed, int rangeM, int returnPct, bool overlayOk, char* how, size_t cap);
void Naval_Tick(bool census);
void Naval_Drain();
int Naval_Watches(SeaWatch* w, int cap);
int Fleet_Watches(SeaWatch* w, int cap);
void Fleet_Hunt(int how);
void Fleet_BuildPages();
void Fleet_PageAct(int row, char button);
void Contracts_PageAct(int row, char button);
bool Contracts_Test(const char* t);
void Fleet_TestCommand(const char* t);
int Ui_InstallGet(int test, char* how, size_t cap);
bool Ui_TestCommand(const char* t); bool Fx_Test(const char* t); bool Heap_Test(const char* t);
void Ui_Report();
void Hunt_SetRate(int sec);
int Tick_Install(int moneyTest, char* how, size_t cap);
LONG Tick_PlayerTicks();
void Tick_SetFollowerProbe(int on);
int Return_Install(char* how, size_t cap);
void Naval_ReturnArmedEmit();
void Naval_SeedTestCaptain();
int Follow_Install(int on, int hire, float postX, float postY, int bhvMask, char* how, size_t cap);
void Follow_Call();
void Follow_Dismiss();
void Tick_SetWantedTest(int on);
bool Tick_RequestCharge(int amount);
int Tick_ChargeResult();
void Hunt_SetHeat(bool on, const int sec[4]);
void Hunt_Tick();
int g_mostShips = 15; void Fleet_SetMost(int n);
int Fleet_Install(int seed, int test, bool overlayOk, int captains, int pirate, int gapS);
void Fleet_Tick();
extern int g_returnOn;
extern bool g_fleetsOn;
void Native_Emit(const char* event, const char* outcome, const char* fields) { Journal_EmitCard("N2", "naval", event, outcome, fields, nullptr); }
#ifdef ALC_TESTBUILD
void Tick_RequestAssist(int pm);   // native_tick.cpp, test tool: the nearest AI ship's hull to this share, in permille
#endif
namespace {

int IniInt(const wchar_t* key, int def);
#ifdef ALC_TESTBUILD
static bool TestCommands() { static int on = -1; if (on < 0) on = IniInt(L"TestCommands", 0); return on == 1; }
#endif
#ifdef ALC_TESTBUILD   // never in a release: <state folder>\alc-cmd.txt holds one line, taken once and deleted
void TestFile()
{
    if (!g_cfg.statePathW[0]) return;
    wchar_t p[MAX_PATH * 2 + 64]; wcscpy_s(p, g_cfg.statePathW); wchar_t* s = wcsrchr(p, L'\\'); if (!s) return; s[1] = 0; wcscat_s(p, L"alc-cmd.txt");
    FILE* fp = nullptr; if (_wfopen_s(&fp, p, L"r") || !fp) return;
    char t[512] = {}; const bool got = fgets(t, sizeof(t), fp) != nullptr; fclose(fp); if (!got || !DeleteFileW(p)) return;
    for (char* c = t; *c; ++c) if (*c == '\r' || *c == '\n') { *c = 0; break; }
    char name[48] = {};
    if (sscanf_s(t, "shot %47[0-9A-Za-z_-]", name, (unsigned)sizeof(name)) == 1) {
        s[1] = 0; wcscat_s(p, L"shots"); CreateDirectoryW(p, nullptr); s[1] = 0; _snwprintf_s(s + 1, _countof(p) - (s + 1 - p), _TRUNCATE, L"shots\\%hs.bmp", name); Overlay_RequestShot(p);
        for (int i = 0; i < 40 && Overlay_ShotState() == 1; ++i) Sleep(50);
        char f[96]; _snprintf_s(f, sizeof(f), _TRUNCATE, "\"name\":\"%s\",\"state\":%d,\"player_ticks\":%ld", name, Overlay_ShotState(), Tick_PlayerTicks()); Emit("test_shot", "info", f); return;
    }
    int pm = 0; if (sscanf_s(t, "assist %d", &pm) == 1) { if (TestCommands()) Tick_RequestAssist(pm); Emit("assist_request", TestCommands() ? "info" : "skip", "\"via\":\"command\""); return; }
    if (!Heap_Test(t) && !Fx_Test(t) && !Ask_Test(t) && !WMenu_Test(t) && !Contracts_Test(t) && !War_TestCommand(t) && !Ui_TestCommand(t)) Fleet_TestCommand(t);
}
#endif
DWORD g_loopFrom = 0;
unsigned ThreadBody()
{
    g_loopFrom = GetTickCount();
    char f[512];
    for (int waited = 0; waited < g_installDelayMs && !InterlockedCompareExchange(&g_stop, 0, 0); waited += 100) Sleep(100);
    if (InterlockedCompareExchange(&g_stop, 0, 0)) return 0;
    { if (Module_OldNow()) { Emit("native_refused", "fail", "\"reason\":\"an older AC4LivingCaribbean.asi was loaded after this copy\""); return 0; } }
    if (g_exeBase != ACLC_EXE_STATIC_BASE) {
        _snprintf_s(f, sizeof(f), _TRUNCATE, "\"reason\":\"exe base %08X != 00400000\"", (unsigned)g_exeBase);
        Emit("native_refused", "fail", f);
        return 0;
    }
    if (g_menuEnable) {
        char how[128];
        const int m = InstallMenu(how, sizeof(how));
        _snprintf_s(f, sizeof(f), _TRUNCATE, "\"va\":\"0x00803E50\",\"mode\":%d,\"bytes\":\"%s\"", m, how);
        Emit("menu_hook", m > 0 ? "pass" : "fail", f);
    }
    if (IniInt(L"UiGet", 1) && g_menuEnable) {
        char how[128];
        const int m = Ui_InstallGet(g_testCommands, how, sizeof(how));
        _snprintf_s(f, sizeof(f), _TRUNCATE, "\"va\":\"0x00807140\",\"mode\":%d,\"bytes\":\"%s\"", m, how);
        Emit("get_hook", m > 0 ? "pass" : "fail", f);
    }
    if (g_padEnable) {
        char how[128];
        const bool ok = InstallPad(how, sizeof(how));
        _snprintf_s(f, sizeof(f), _TRUNCATE, "\"slot\":\"0x025A5490\",\"expect\":\"0x00A28A50\",\"found\":\"%s\"", how);
        Emit("pad_hook", ok ? "pass" : "fail", f);
    }
    if (g_navalOutcome) {
        char how[128];
        const int m = Naval_Install(g_navalSeed, g_navalRangeM, g_navalReturnPct, g_ovl, how, sizeof(how));
        _snprintf_s(f, sizeof(f), _TRUNCATE, "\"va\":\"0x012EE300\",\"mode\":%d,\"bytes\":\"%s\"", m, how);
        Native_Emit("outcome_hook", m > 0 ? "pass" : "fail", f);
    }
    if (g_huntTelemetry) {
        Hunt_SetRate(g_huntRateSec);
        Hunt_SetHeat(g_huntHeat != 0, g_huntL);
    }
    if (g_gameTick) {
        char how[96];
        const int m = Tick_Install(g_moneyTest, how, sizeof(how));
        if ((g_captainReturn || g_fleets) && g_navalOutcome && g_navalCensus) {
            char h2[64];
            g_returnOn = g_captainReturn;
            const int rm = Return_Install(h2, sizeof(h2));
            _snprintf_s(f, sizeof(f), _TRUNCATE, "\"site\":\"0x012FBD20\",\"mode\":%d,\"bytes\":\"%s\",\"captain_test\":%d", rm, h2, g_captainTest);
            Journal_EmitCard("N12", "return", "return_hook", rm > 0 ? "pass" : "fail", f, nullptr);
            if (rm > 0 && g_fleets && g_huntTelemetry) { Fleet_Install(g_navalSeed, g_fleetTest, g_ovl, g_fleetCaptains, g_fleetPirate, g_fleetGapS); g_fleetsOn = true; }
            else if (g_fleets) Journal_EmitCard("N19", "fleet", "fleet_refused", "fail", "\"why\":\"needs the 0x012FBD20 detour and HuntTelemetry\"", nullptr);
        }
        _snprintf_s(f, sizeof(f), _TRUNCATE, "\"site\":\"0x016FA7D0\",\"mode\":%d,\"how\":\"%s\",\"money_test\":%d", m, how, g_moneyTest);
        Journal_EmitCard("N7", "tick", "tick_hook", m > 0 ? "pass" : "fail", f, nullptr);
    }
    if (g_shipTags) {   // N20: name tags over the captains' ships
        char how[96];
        const int m = g_gameTick ? Sea_Install(g_ovl, 1, how, sizeof(how)) : -9;
        if (!g_gameTick) strcpy_s(how, "needs GameTick=1");
        _snprintf_s(f, sizeof(f), _TRUNCATE, "\"va\":\"0x0040C1E0\",\"mode\":%d,\"bytes\":\"%s\"", m, how);
        Journal_EmitCard("N20", "sea", "camera_hook", m > 0 ? "pass" : "fail", f, nullptr);
    }
    if (g_fleetsOn) { War_Install((uint32_t)g_navalSeed); War_OwnForts(g_gameTick && IniInt(L"OwnForts", 1) != 0); War_WorldMenus(g_gameTick && IniInt(L"WorldMenus", 1) != 0); }
    Sea_LoadMask();
    Fx_Enable(IniInt(L"SkyFights", 1) != 0);   // N29i: fights at night and in storms
    if (IniInt(L"Guards", 1)) Guards_Install();
    if (const int fs = IniInt(L"FreezeReportSec", 5)) Freeze_Watch(Frames, (DWORD)(fs < 2 ? 2 : fs) * 1000, IniInt(L"FreezeAnyWindow", 0) != 0);   // a game that stands still leaves a report too
    Crash_Reassert();
#ifdef ALC_TESTBUILD
    Ini_WriteUsed();
#endif
    LONG lastDropped = 0;
    DWORD lastNaval = 0, lastHunt = 0, lastWatch = 0;
    while (!InterlockedCompareExchange(&g_stop, 0, 0)) {
        for (int n = 0; n < 64; ++n) {
            Ev* const front = g_ring.Front(); if (!front) break;
            Ev& e = *front;
            switch (e.type) {
            case EV_MENU:
                _snprintf_s(f, sizeof(f), _TRUNCATE, "\"id\":\"%s\",\"tick\":%lu,\"page_open\":%ld,\"panel_visible\":%d",
                            e.text, e.tick, g_pageOpen, g_ovl ? Overlay_IsPanelVisible() : -1);
                Emit("menu_cmd", "info", f);
                { int tab = 0, row = 0; char b = 0;
                  if (!strncmp(e.text, "alc_do_", 7) && Pages_Send(e.text, &tab, &row, &b) && b) {
                    if (g_fleetsOn && ((tab == PAGE_CONTRACTS && War_Row(row)) || tab == PAGE_EMPIRE || tab == PAGE_WORD)) War_PageAct(tab, row, b);
                    else if (tab == PAGE_CONTRACTS && g_contractsMenu) Contracts_PageAct(row, b);
                    else if ((tab == PAGE_SEA || tab == PAGE_CAPTAINS) && g_fleetsOn) Fleet_PageAct(row, tab == PAGE_SEA && b == 'x' ? 'e' : b);
                  } }
                if (g_contractsMenu) {
                    if (!strcmp(e.text, "alc_contract_accept")) Feature_InjectBoardEdge(FEAT_KEY_ACCEPT);
                    else if (!strcmp(e.text, "alc_contract_reject")) Feature_InjectBoardEdge(FEAT_KEY_REJECT);
                    else if (!strcmp(e.text, "alc_contract_abandon")) Feature_InjectBoardEdge(FEAT_KEY_ABANDON);
                }
                if (g_fleetsOn) {
                    if (!strcmp(e.text, "alc_hunt_next")) Fleet_Hunt(1);
                    else if (!strcmp(e.text, "alc_hunt_king")) Fleet_Hunt(2);
                    else if (!strcmp(e.text, "alc_hunt_off")) Fleet_Hunt(0);
                }
                break;
            case EV_LB_DOWN:
                _snprintf_s(f, sizeof(f), _TRUNCATE, "\"pad\":\"%08X\",\"tick\":%lu", e.pad, e.tick);
                Emit("lb_down", "info", f);
                break;
            case EV_LB_HOLD:
                _snprintf_s(f, sizeof(f), _TRUNCATE, "\"pad\":\"%08X\",\"tick\":%lu,\"held_ms\":%lu,\"hold_ms\":%d", e.pad, e.tick, e.a, g_holdMs);
                Emit("lb_hold", "info", f);
                War_HoldLB();
                break;
            case EV_LB_UP:
                _snprintf_s(f, sizeof(f), _TRUNCATE, "\"pad\":\"%08X\",\"tick\":%lu,\"held_ms\":%lu,\"kind\":\"%s\",\"hold_ms\":%d",
                            e.pad, e.tick, e.a, e.text, g_holdMs);
                Emit("lb_release", "info", f);
#ifdef ALC_TESTBUILD
                // N8: two taps within 400 ms (release to release) = the nearest AI ship's hull to a quarter. A test tool: not in a release, and in the test build with TestCommands=1 only (krys, 2026-12-26)
                if (TestCommands() && !strcmp(e.text, "tap")) {
                    // krys, KRYS-2: flipping menu pages with LB counted too. Only while the world runs: no page open, and the player updated between the taps
                    static DWORD lastTapUp = 0; static LONG lastTapTicks = 0; const LONG ticks = e.ran; const bool ran = ticks - lastTapTicks >= 2; lastTapTicks = ticks;
                    if (g_pageOpen || !ran) lastTapUp = 0;
                    if (lastTapUp && e.tick - lastTapUp <= 400) { lastTapUp = 0; Tick_RequestAssist(250); Emit("assist_request", "info", "\"via\":\"lb_double_tap\""); }
                    else lastTapUp = e.tick;
                }
#endif
                break;
            }
            g_ring.Pop();
        }
        const LONG d = InterlockedCompareExchange(&g_ring.dropped, 0, 0);
        if (d != lastDropped) { _snprintf_s(f, sizeof(f), _TRUNCATE, "\"dropped\":%ld", d); Emit("ring_dropped", "warn", f); lastDropped = d; }
        Ui_Report();
        Guards_Report();
        { char of[200]; if (Own_NextFault(of, sizeof(of))) Emit("own_fault", "fail", of); while (Freeze_Next(of, sizeof(of))) Emit("game_frozen", "fail", of); }
        { static bool again = false; if (!again && GetTickCount() - g_loopFrom > 60000) { again = true; Crash_Reassert(); } }
        if (Tick_PlayerTicks() > 300) {   // in the world: the set-up messages, each once
            const char* pn = PageFile_Notice(GetTickCount() - g_loopFrom > 30000); if (pn[0]) Overlay_PushNotice(pn, 12.0f, 0xFFE080);
            static bool ns = false; if (g_noSave && !ns) { ns = true; Overlay_PushNotice("Living Caribbean could not make its data folder: progress will not be saved", 12.0f, 0xFF7050); }
        }
        if (g_navalOutcome) Naval_Drain();
        if ((g_navalOutcome || g_navalCensus) && GetTickCount() - lastNaval >= 2000) { lastNaval = GetTickCount(); Naval_Tick(g_navalCensus != 0); if (g_captainReturn) Naval_ReturnArmedEmit(); }
        if (g_huntTelemetry && GetTickCount() - lastHunt >= 2000) { lastHunt = GetTickCount(); Hunt_Tick(); }
        if (g_fleetsOn) Fleet_Tick();
        War_Tick();   // takes the test answers with the fleets off too
#ifdef ALC_TESTBUILD
        { static DWORD last = 0; if (GetTickCount() - last >= 500) { last = GetTickCount(); TestFile(); } }
#endif
        if (g_gameTick && GetTickCount() - lastWatch >= 500) {   // hull readings also tell a sinking from a ship that sailed away, so this runs with the tags off too
            lastWatch = GetTickCount();
            SeaWatch w[kSeaWatchMax]; int n = g_fleetsOn ? Fleet_Watches(w, kSeaWatchMax) : 0;
            if (g_navalCensus) n += Naval_Watches(w + n, kSeaWatchMax - n);
            Sea_SetWatches(w, n);
        }
        Sleep(50);
    }
    return 0;
}

int IniInt(const wchar_t* key, int def) { return Ini_Int(L"Native", key, def); }

} // namespace
bool Native_RealesOn() { return g_reales != 0; }
int Native_View() { return (int)g_view; }

// N26: a fault in our own code on this thread ends the thread (our sea features stop), not the game. The game's faults go on.
static unsigned __stdcall Thread(void*)
{
    __try { return ThreadBody(); }
    __except (Own_Fault(GetExceptionInformation(), "sea thread")) {
        char f[200]; while (Own_NextFault(f, sizeof(f))) Emit("own_fault", "fail", f);
        Emit("sea_thread_stopped", "fail", "\"why\":\"fault in our own code\"");
    }
    return 0;
}

void Native_Start(bool overlayInitOk)
{
    g_ovl = overlayInitOk;
    g_enable = IniInt(L"Enable", 0) ? 1 : 0;
    g_menuEnable = g_enable && IniInt(L"Menu", 0);
    g_padEnable = g_enable && IniInt(L"PadLB", 0); War_PadLB(g_padEnable != 0);
    g_contractsMenu = g_enable && IniInt(L"Contracts", 0);
    g_huntTelemetry = g_enable && IniInt(L"HuntTelemetry", 0);
    g_huntRateSec = g_huntTelemetry ? IniInt(L"HuntRateSec", 0) : 0;
    if (g_huntRateSec < 0) g_huntRateSec = 0;
    if (g_huntRateSec > 600) g_huntRateSec = 600;
    g_huntHeat = g_huntTelemetry ? IniInt(L"HuntHeat", 0) : 0;
    g_gameTick = IniInt(L"GameTick", 0);
    g_moneyTest = 0;
    g_reales = g_gameTick ? IniInt(L"Reales", 0) : 0;
    g_captainReturn = g_gameTick ? IniInt(L"CaptainReturn", 0) : 0;
    g_captainTest = 0;
    g_fleets = g_gameTick ? IniInt(L"Fleets", 0) : 0;
    g_fleetTest = 0;
    g_fleetCaptains = IniInt(L"FleetCaptains", 20); Fleet_SetMost(g_mostShips = IniInt(L"MostShips", 15));
    g_fleetGapS = IniInt(L"FleetGapS", 480); if (g_fleetGapS < 60) g_fleetGapS = 60; if (g_fleetGapS > 7200) g_fleetGapS = 7200;
    g_shipTags = g_enable ? IniInt(L"ShipTags", 0) : 0;
    g_testCommands = 0;
    g_fleetPirate = g_fleets ? IniInt(L"FleetPirate", 0) : 0;
    g_followers = 0;
    g_followerHire = IniInt(L"FollowerHire", 200);
    g_followerBhv = IniInt(L"FollowerBhvOff", 1);
    g_followerXdm = IniInt(L"FollowerPostXdm", -40278); g_followerYdm = IniInt(L"FollowerPostYdm", 40899); g_followerBindM = IniInt(L"FollowerBindM", 3);
    g_chargeTest = 0; if (g_chargeTest < 0 || g_chargeTest > 5000) g_chargeTest = 0;
    if (g_moneyTest < -5000) g_moneyTest = -5000;
    if (g_moneyTest > 5000) g_moneyTest = 5000;
    g_huntL[0] = IniInt(L"HuntRateL1", 240); g_huntL[1] = IniInt(L"HuntRateL2", 150); g_huntL[2] = IniInt(L"HuntRateL3", 90); g_huntL[3] = IniInt(L"HuntRateL4", 60);
    g_navalOutcome = g_enable && IniInt(L"NavalOutcome", 0);
    g_navalCensus = g_enable && IniInt(L"NavalCensus", 0);
    g_navalSeed = IniInt(L"NavalSeed", 7331);
    g_navalRangeM = IniInt(L"NavalRangeM", 400);
    if (g_navalRangeM < 50) g_navalRangeM = 50;
    if (g_navalRangeM > 3000) g_navalRangeM = 3000;
    g_navalReturnPct = IniInt(L"NavalReturnPct", 50);
    if (g_navalReturnPct < 0) g_navalReturnPct = 0;
    if (g_navalReturnPct > 100) g_navalReturnPct = 100;
    g_installDelayMs = IniInt(L"InstallDelayMs", 8000);
    if (g_installDelayMs < 0) g_installDelayMs = 0;
    if (g_installDelayMs > 60000) g_installDelayMs = 60000;
    g_holdMs = IniInt(L"HoldMs", 500);
    if (g_holdMs < 100) g_holdMs = 100;
    if (g_holdMs > 5000) g_holdMs = 5000;
    char f[1024];
    _snprintf_s(f, sizeof(f), _TRUNCATE, "\"enable\":%d,\"menu\":%d,\"pad_lb\":%d,\"install_delay_ms\":%d,\"hold_ms\":%d,\"overlay_ok\":%d,\"naval_outcome\":%d,\"naval_census\":%d,\"naval_seed\":%d,\"naval_range_m\":%d,\"naval_return_pct\":%d,\"hunt_telemetry\":%d,\"hunt_rate_s\":%d,\"contracts\":%d,\"hunt_heat\":%d,\"hunt_l\":[%d,%d,%d,%d],\"game_tick\":%d,\"money_test\":%d,\"reales\":%d,\"captains\":%d,\"most_ships\":%d,\"charge_test\":%d",
                g_enable, g_menuEnable, g_padEnable, g_installDelayMs, g_holdMs, g_ovl ? 1 : 0, g_navalOutcome, g_navalCensus, g_navalSeed, g_navalRangeM, g_navalReturnPct, g_huntTelemetry, g_huntRateSec, g_contractsMenu, g_huntHeat, g_huntL[0], g_huntL[1], g_huntL[2], g_huntL[3], g_gameTick, g_moneyTest, g_reales, g_fleetCaptains, g_mostShips, g_chargeTest);
    Emit("native_config", "info", f);
    if (!g_enable || (!g_menuEnable && !g_padEnable && !g_navalOutcome && !g_navalCensus && !g_huntTelemetry)) return;
    uintptr_t h = _beginthreadex(nullptr, 0, Thread, nullptr, 0, nullptr);
    if (h) CloseHandle((HANDLE)h);
}

// Puts the pad slot back (the menu detour stays: the process is ending and another hook may sit on top of ours).
void Native_Stop()
{
    Fleet_Stop();
    if (!g_padSwapped) return;
    DWORD old;
    if (VirtualProtect((void*)kPadPollSlot, 4, PAGE_READWRITE, &old)) {
        InterlockedCompareExchange((volatile LONG*)kPadPollSlot, (LONG)kPadPoll, (LONG)(uintptr_t)&PadPollHook);
        VirtualProtect((void*)kPadPollSlot, 4, old, &old);
    }
    g_padSwapped = false;
}
