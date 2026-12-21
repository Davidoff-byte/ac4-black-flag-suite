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
#include "features.h"
#include "../overlay/overlay_api.h"

#include <process.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>

extern bool g_overlayOk;
static bool g_ovl = false;   // overlay really initialised (set by Native_Start's caller)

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
int g_huntTelemetry = 0, g_huntRateSec = 0, g_contractsMenu = 0;
int g_navalOutcome = 0, g_navalCensus = 0, g_navalSeed = 7331, g_navalRangeM = 400, g_navalReturnPct = 50;

// ---- event ring: producers are game threads (menu handler, pad poll), consumer is our thread --------------------
enum { EV_MENU = 1, EV_LB_DOWN, EV_LB_HOLD, EV_LB_UP };
struct Ev { volatile LONG ready; int type; uint32_t pad; DWORD tick; DWORD a; char text[64]; };
const int kRing = 256;
Ev g_ring[kRing];
volatile LONG g_w = 0;
LONG g_r = 0;
volatile LONG g_dropped = 0;

void Push(int type, uint32_t pad, DWORD a, const char* text)
{
    LONG i = InterlockedIncrement(&g_w) - 1;
    Ev& e = g_ring[i % kRing];
    if (e.ready) { InterlockedIncrement(&g_dropped); return; }
    e.type = type; e.pad = pad; e.tick = GetTickCount(); e.a = a;
    e.text[0] = 0;
    if (text) strncpy_s(e.text, sizeof(e.text), text, _TRUNCATE);
    InterlockedExchange(&e.ready, 1);
}

// ---- menu ----------------------------------------------------------------------------------------------------
volatile LONG g_pageOpen = 0;
volatile LONG g_shownByPage = 0;

void Command(const wchar_t* id)
{
    char a[64];
    WideCharToMultiByte(CP_UTF8, 0, id, -1, a, sizeof(a), nullptr, nullptr);
    a[sizeof(a) - 1] = 0;
    // one press can arrive more than once (menu key repeat, Map Creator 2026-12-17): the same id within 400 ms is one
    static char last[64]; static DWORD lastAt;
    const DWORD now = GetTickCount();
    if (!strcmp(a, last) && now - lastAt < 400) { lastAt = now; return; }
    strcpy_s(last, sizeof(last), a); lastAt = now;
    if (!strcmp(a, "alc_page_open")) {
        InterlockedExchange(&g_pageOpen, 1);
        if (g_ovl && !Overlay_IsPanelVisible()) { InterlockedExchange(&g_shownByPage, 1); Overlay_SetPanelVisible(1); }
        Feature_MarkPanelDirty();
    } else if (!strcmp(a, "alc_page_close")) {
        InterlockedExchange(&g_pageOpen, 0);
        if (g_ovl && InterlockedExchange(&g_shownByPage, 0)) Overlay_SetPanelVisible(0);
    } else {
        // contracts board (step 4): the page's items become the O4 director's own key edges ([Native] Contracts=1)
        if (g_contractsMenu) {
            if (!strcmp(a, "alc_contract_accept")) Feature_InjectKeyEdge(FEAT_KEY_ACCEPT);
            else if (!strcmp(a, "alc_contract_reject")) Feature_InjectKeyEdge(FEAT_KEY_REJECT);
            else if (!strcmp(a, "alc_contract_abandon")) Feature_InjectKeyEdge(FEAT_KEY_ABANDON);
        }
        if (g_ovl && !Overlay_IsPanelVisible()) { InterlockedExchange(&g_shownByPage, 1); Overlay_SetPanelVisible(1); }
        Feature_MarkPanelDirty();
    }
    Push(EV_MENU, 0, 0, a);
}

int* __fastcall MenuHook(void* self, void* edx, int* out, int a3, int count, wchar_t** args, int a6)
{
    const wchar_t* id = nullptr;
    __try { if ((uint16_t)count && args) id = args[0]; } __except (EXCEPTION_EXECUTE_HANDLER) { id = nullptr; }
    if (id) {
        bool ours = false;
        __try { ours = !wcsncmp(id, L"alc_", 4); } __except (EXCEPTION_EXECUTE_HANDLER) { ours = false; }
        if (ours) {
            Command(id);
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
    if (!memcmp(cur, kMenuPro, 6)) {
        uint8_t* tr = (uint8_t*)VirtualAlloc(nullptr, 32, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
        if (!tr) return -2;
        memcpy(tr, kMenuPro, 6);
        tr[6] = 0xE9; *(int32_t*)(tr + 7) = (int32_t)(kMenuCmd + 6 - ((uintptr_t)tr + 11));
        g_menuOrig = (MenuCmdFn)(void*)tr;
        if (!VirtualProtect(p, 6, PAGE_EXECUTE_READWRITE, &old)) return -3;
        uint8_t patch[6] = { 0xE9, 0, 0, 0, 0, 0x90 };
        *(int32_t*)(patch + 1) = (int32_t)((uintptr_t)&MenuHook - (kMenuCmd + 5));
        memcpy(p, patch, 6);
        VirtualProtect(p, 6, old, &old);
        FlushInstructionCache(GetCurrentProcess(), p, 6);
        return 1;
    }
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

// ---- pad -----------------------------------------------------------------------------------------------------
struct PadTrack { void* pad; DWORD downAt; bool down; bool holdSent; };
PadTrack g_pads[4];

void __fastcall PadPollHook(void* self, void* edx)
{
    g_padOrig(self, edx);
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
int Naval_Install(int seed, int rangeM, int returnPct, bool overlayOk, char* how, size_t cap);
void Naval_Tick(bool census);
int Hunt_Install(char* how, size_t cap);
void Hunt_SetRate(int sec);
void Hunt_Tick();
void Native_Emit(const char* event, const char* outcome, const char* fields) { Journal_EmitCard("N2", "naval", event, outcome, fields, nullptr); }
namespace {

unsigned __stdcall Thread(void*)
{
    char f[512];
    for (int waited = 0; waited < g_installDelayMs && !InterlockedCompareExchange(&g_stop, 0, 0); waited += 100) Sleep(100);
    if (InterlockedCompareExchange(&g_stop, 0, 0)) return 0;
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
        char how[128];
        const int m = Hunt_Install(how, sizeof(how));
        _snprintf_s(f, sizeof(f), _TRUNCATE, "\"va\":\"0x013CE110\",\"mode\":%d,\"bytes\":\"%s\",\"rate_s\":%d", m, how, g_huntRateSec);
        Journal_EmitCard("N3", "hunt", "spawner_hook", m > 0 ? "pass" : "fail", f, nullptr);
        Hunt_SetRate(g_huntRateSec);
    }
    LONG lastDropped = 0;
    DWORD lastNaval = 0, lastHunt = 0;
    while (!InterlockedCompareExchange(&g_stop, 0, 0)) {
        for (int n = 0; n < 64; ++n) {
            Ev& e = g_ring[g_r % kRing];
            if (!e.ready) break;
            switch (e.type) {
            case EV_MENU:
                _snprintf_s(f, sizeof(f), _TRUNCATE, "\"id\":\"%s\",\"tick\":%lu,\"page_open\":%ld,\"panel_visible\":%d",
                            e.text, e.tick, g_pageOpen, g_ovl ? Overlay_IsPanelVisible() : -1);
                Emit("menu_cmd", "info", f);
                break;
            case EV_LB_DOWN:
                _snprintf_s(f, sizeof(f), _TRUNCATE, "\"pad\":\"%08X\",\"tick\":%lu", e.pad, e.tick);
                Emit("lb_down", "info", f);
                break;
            case EV_LB_HOLD:
                _snprintf_s(f, sizeof(f), _TRUNCATE, "\"pad\":\"%08X\",\"tick\":%lu,\"held_ms\":%lu,\"hold_ms\":%d", e.pad, e.tick, e.a, g_holdMs);
                Emit("lb_hold", "info", f);
                break;
            case EV_LB_UP:
                _snprintf_s(f, sizeof(f), _TRUNCATE, "\"pad\":\"%08X\",\"tick\":%lu,\"held_ms\":%lu,\"kind\":\"%s\",\"hold_ms\":%d",
                            e.pad, e.tick, e.a, e.text, g_holdMs);
                Emit("lb_release", "info", f);
                break;
            }
            InterlockedExchange(&e.ready, 0);
            ++g_r;
        }
        const LONG d = InterlockedCompareExchange(&g_dropped, 0, 0);
        if (d != lastDropped) { _snprintf_s(f, sizeof(f), _TRUNCATE, "\"dropped\":%ld", d); Emit("ring_dropped", "warn", f); lastDropped = d; }
        if ((g_navalOutcome || g_navalCensus) && GetTickCount() - lastNaval >= 2000) { lastNaval = GetTickCount(); Naval_Tick(g_navalCensus != 0); }
        if (g_huntTelemetry && GetTickCount() - lastHunt >= 2000) { lastHunt = GetTickCount(); Hunt_Tick(); }
        Sleep(50);
    }
    return 0;
}

int IniInt(const wchar_t* key, int def) { return (int)GetPrivateProfileIntW(L"Native", key, def, g_iniPathW); }

} // namespace

void Native_Start(bool overlayInitOk)
{
    g_ovl = overlayInitOk;
    g_enable = IniInt(L"Enable", 0) ? 1 : 0;
    g_menuEnable = g_enable && IniInt(L"Menu", 0);
    g_padEnable = g_enable && IniInt(L"PadLB", 0);
    g_contractsMenu = g_enable && IniInt(L"Contracts", 0);
    g_huntTelemetry = g_enable && IniInt(L"HuntTelemetry", 0);
    g_huntRateSec = g_huntTelemetry ? IniInt(L"HuntRateSec", 0) : 0;
    if (g_huntRateSec < 0) g_huntRateSec = 0;
    if (g_huntRateSec > 600) g_huntRateSec = 600;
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
    char f[512];
    _snprintf_s(f, sizeof(f), _TRUNCATE, "\"enable\":%d,\"menu\":%d,\"pad_lb\":%d,\"install_delay_ms\":%d,\"hold_ms\":%d,\"overlay_ok\":%d,\"naval_outcome\":%d,\"naval_census\":%d,\"naval_seed\":%d,\"naval_range_m\":%d,\"naval_return_pct\":%d,\"hunt_telemetry\":%d,\"hunt_rate_s\":%d,\"contracts\":%d",
                g_enable, g_menuEnable, g_padEnable, g_installDelayMs, g_holdMs, g_ovl ? 1 : 0, g_navalOutcome, g_navalCensus, g_navalSeed, g_navalRangeM, g_navalReturnPct, g_huntTelemetry, g_huntRateSec, g_contractsMenu);
    Emit("native_config", "info", f);
    if (!g_enable || (!g_menuEnable && !g_padEnable && !g_navalOutcome && !g_navalCensus && !g_huntTelemetry)) return;
    uintptr_t h = _beginthreadex(nullptr, 0, Thread, nullptr, 0, nullptr);
    if (h) CloseHandle((HANDLE)h);
}

// Puts the pad slot back (the menu detour stays: the process is ending and another hook may sit on top of ours).
void Native_Stop()
{
    if (!g_padSwapped) return;
    DWORD old;
    if (VirtualProtect((void*)kPadPollSlot, 4, PAGE_READWRITE, &old)) {
        InterlockedCompareExchange((volatile LONG*)kPadPollSlot, (LONG)kPadPoll, (LONG)(uintptr_t)&PadPollHook);
        VirtualProtect((void*)kPadPollSlot, 4, old, &old);
    }
    g_padSwapped = false;
}
