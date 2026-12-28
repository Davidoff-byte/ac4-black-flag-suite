// AC4LivingCaribbean N30 - see native_world_menu.h. Approved by krys 2026-12-26. No hook: two of the game's own events are made and put in the game's own queue.
// Read in AC4BFSP.exe 1.08 (static, WORLD-MENUS.md section 13); not run yet when this was written:
//   open   r = 0x00FA2180() ShowUIMenuEvent, +8 the pause menu's class 0xE4348BF9, +0xC -1 and +0x10 0 as made; on the game tick, as the game's own callers do
//   close  0x005F2B40 cdecl(memory) makes a UIPauseMenuEvent, +8 = 1 close, +0xC = 0 the pause menu; receiver 0x01B913D0 calls the menu's own close (slot 26, "unload"),
//          the same end as the START button. Made in memory of ours that is never given back: the worker sends it, and the game's event memory is emptied every frame.
//   queue  0x00649FE0 thiscall(event, 0x006E5470()); it takes its own lock (0x004545A0)
//   gate   0x01007EE0() may the game be paused; [[0x04DE4D34]+0xBF8] == 0x04DD5F8C nothing is open
#include "common.h"
#include "crash.h"
#include "native_pages.h"
#include "native_world_menu.h"
#include "world_menu.h"
#include <stdio.h>
#include <string.h>
#include <wchar.h>

extern volatile LONG g_uiWorlds;   // native_ui.cpp: counts loads and world changes, a pause is none
namespace {
WorldMenu g_wm; SRWLOCK g_wmL = SRWLOCK_INIT; volatile LONG g_wmWant = 0; bool g_wmOn = false; LONG g_wmWorlds = 0; int g_wmTestNo = 0;
void Emit(const char* e, const char* o, const char* f) { Journal_EmitCard("N30", "world_menu", e, o, f, nullptr); }
bool Rd(uintptr_t a, void* o, size_t n) { __try { memcpy(o, (const void*)a, n); return true; } __except (EXCEPTION_EXECUTE_HANDLER) { return false; } }
uint32_t R4(uintptr_t a) { uint32_t v = 0; Rd(a, &v, 4); return v; }
struct Entry { uint32_t at; uint8_t b[12]; };
const Entry kCode[] = {
    { 0x00FA2180u, { 0x56, 0x57, 0xB9, 0xCC, 0x1F, 0xAC, 0x02, 0xE8, 0x64, 0x66, 0xDB, 0xFF } }, { 0x00FF7100u, { 0x56, 0x8B, 0xF1, 0xE8, 0x88, 0x90, 0x5F, 0xFF, 0x6A, 0x00, 0x8D, 0x4E } },
    { 0x005F2B40u, { 0x55, 0x8B, 0xEC, 0x56, 0x8B, 0x75, 0x08, 0x8B, 0xCE, 0xE8, 0xA2, 0xE2 } }, { 0x006E5470u, { 0xA1, 0x94, 0x26, 0xAC, 0x02, 0x85, 0xC0, 0x75, 0x4E, 0xA1, 0xE0, 0x5E } },
    { 0x00649FE0u, { 0x55, 0x8B, 0xEC, 0x8B, 0x45, 0x08, 0x50, 0x51, 0x8B, 0x0D, 0xC4, 0xEA } }, { 0x004545A0u, { 0x55, 0x8B, 0xEC, 0x51, 0x53, 0x56, 0x8B, 0xF1, 0x8D, 0x5E, 0x08, 0x8B } },
    { 0x01B9C2B0u, { 0x55, 0x8B, 0xEC, 0x51, 0x53, 0x56, 0x57, 0x8B, 0x7D, 0x08, 0x8B, 0x47 } }, { 0x01B913D0u, { 0x55, 0x8B, 0xEC, 0x8B, 0x45, 0x08, 0x8B, 0x50, 0x0C, 0x8B, 0x40, 0x08 } },
    { 0x010ABCC0u, { 0x33, 0xC0, 0x38, 0x05, 0xE0, 0x07, 0xAC, 0x02, 0x0F, 0x95, 0xC0, 0x40 } }, { 0x01134B70u, { 0x56, 0x57, 0x8B, 0xF9, 0x8B, 0x77, 0x28, 0x85, 0xF6, 0x74, 0x26, 0x8B } },
    { 0x01B91250u, { 0x55, 0x8B, 0xEC, 0xA1, 0x34, 0x4D, 0xDE, 0x04, 0x8B, 0x80, 0x0C, 0x04 } }, { 0x0133FE20u, { 0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x14, 0x56, 0x8B, 0xF1, 0x57, 0xC6, 0x46 } },
    { 0x01007EE0u, { 0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x0C, 0x56, 0x8B, 0x35, 0x34, 0x4D, 0xDE } } };
bool CodeOk()
{
    static int ok = -1; if (ok >= 0) return ok == 1; ok = 1;
    for (const Entry& k : kCode) { uint8_t b[12]; if (Rd(k.at, b, 12) && !memcmp(b, k.b, 12)) continue; char f[60]; _snprintf_s(f, sizeof(f), _TRUNCATE, "\"at\":\"%08X\"", k.at); Emit("code_check", "fail", f); ok = 0; break; }
    return ok == 1;
}
const uint32_t kNone = 0x04DD5F8Cu;
bool SomethingOpen() { const uint32_t m = R4(0x04DE4D34u); return !m || R4(m + 0xBF8) != kNone; }
void Post(void* e) { void* q = ((void*(__cdecl*)())0x006E5470u)(); ((void(__thiscall*)(void*, void*))0x00649FE0u)(e, q); }
bool PostOpen()
{
    __try { uint32_t* r = ((uint32_t*(__cdecl*)())0x00FA2180u)(); if (!r) return false; r[2] = 0xE4348BF9u; r[4] = 0; Post(r); return true; }
    __except (Own_Fault(GetExceptionInformation(), "open menu")) { return false; }
}
bool PostClose()   // worker
{
    __try { uint32_t* r = (uint32_t*)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, 0x20); if (!r) return false; ((void(__cdecl*)(void*))0x005F2B40u)(r); r[2] = 1; r[3] = 0; Post(r); return true; }
    __except (Own_Fault(GetExceptionInformation(), "close menu")) { return false; }
}
bool MayPause() { __try { return ((char(__cdecl*)())0x01007EE0u)() != 0; } __except (Own_Fault(GetExceptionInformation(), "may pause")) { return false; } }
void Worlds() { if (g_uiWorlds != g_wmWorlds) { g_wmWorlds = g_uiWorlds; g_wm.Clear(); g_wmWant = 0; } }   // under the lock
}  // namespace

void WMenu_Enable(bool on) { g_wmOn = on; }
bool WMenu_Ready() { SharedLock h(&g_wmL); return g_wmOn && g_wm.Works() && CodeOk(); }
bool WMenu_Busy() { SharedLock h(&g_wmL); return g_wm.Busy(); }
void WMenu_Free(bool calm) { WriteLock h(&g_wmL); g_wm.Free(calm, GetTickCount()); }
bool WMenu_Ask(int spot, int tab, int row)
{
    if (!g_wmOn || !CodeOk()) return false; bool ok; { WriteLock h(&g_wmL); Worlds(); ok = g_wm.Ask(spot, tab, row, GetTickCount()); if (ok) InterlockedExchange(&g_wmWant, 1); }
    char f[80]; _snprintf_s(f, sizeof(f), _TRUNCATE, "\"spot\":%d,\"tab\":%d,\"row\":%d,\"ok\":%d", spot, tab, row, ok); Emit("menu_asked", "info", f); return ok;
}
bool WMenu_Want() { return g_wmWant != 0; }
void WMenu_GameTick()
{
    if (!g_wmWant || SomethingOpen() || !MayPause()) return;
    { WriteLock h(&g_wmL); Worlds(); if (g_wm.st != WorldMenu::WANT) { g_wmWant = 0; return; } if (!g_wm.Send(GetTickCount())) return; g_wmWant = 0; }
    const bool ok = PostOpen(); if (!ok) { WriteLock h(&g_wmL); g_wm.SendFailed(GetTickCount()); }
    Emit("menu_sent", ok ? "pass" : "fail", nullptr);
}
int WMenu_Worker(bool fight)
{
    const bool open = SomethingOpen(), page = Pages_IsOpen(); int act, spot; WorldMenu::State was, is; WorldMenu::End end; uint32_t took; int fails, closes;
    { WriteLock h(&g_wmL); was = g_wm.st; Worlds(); if (fight && !open) g_wm.Clear(); g_wm.PageOpen(page); act = g_wm.Tick(open, GetTickCount()); is = g_wm.st; end = g_wm.end; spot = g_wm.spot; took = g_wm.took; fails = g_wm.fails; closes = g_wm.closes; if (is != WorldMenu::WANT) g_wmWant = 0; }
    bool closed = true; if (act == WorldMenu::A_CLOSE) closed = PostClose();
    if (was != is || act) {
        static const char* const kS[] = { "idle", "want", "sent", "page open", "closing", "settle" }; static const char* const kE[] = { "", "ok", "choice window instead", "left open", "not free, dropped", "cleared", "closed by the player" };
        char f[200]; _snprintf_s(f, sizeof(f), _TRUNCATE, "\"spot\":%d,\"from\":\"%s\",\"to\":\"%s\",\"end\":\"%s\",\"ms\":%u,\"fails\":%d,\"closes\":%d", spot, kS[was], kS[is], is == WorldMenu::IDLE ? kE[end] : "", took, fails, closes);
        Emit("menu_state", !closed || (is == WorldMenu::IDLE && (end == WorldMenu::E_CHOICE || end == WorldMenu::E_LEFT_OPEN)) ? "fail" : "pass", f);
    }
    return act == WorldMenu::A_CHOICE ? spot : -1;
}
bool WMenu_Page(const wchar_t* name, wchar_t* out, size_t cap)
{
    if (!wcscmp(name, L"ALC_FROM")) { SharedLock h(&g_wmL); wcscpy_s(out, cap, g_wm.FromWorld() ? L"1" : L"0"); return true; }
    if (wcscmp(name, L"ALC_DIRECT")) return false;
    bool yes = false; int tab = 0, row = -1; { WriteLock h(&g_wmL); Worlds(); if (g_wmTestNo > 0 && g_wm.st == WorldMenu::SENT) --g_wmTestNo; else yes = g_wm.Direct(GetTickCount()); tab = g_wm.tab; row = g_wm.row; }
    if (yes) Pages_Start(tab, row);
    Emit("root_asked", "info", yes ? "\"direct\":1" : "\"direct\":0"); wcscpy_s(out, cap, yes ? L"1" : L"0"); return true;
}
#ifdef ALC_TESTBUILD
bool WMenu_Test(const char* t) { int n = 0; if (sscanf_s(t, "wmenu fail %d", &n) == 1) { g_wmTestNo = n; return true; } if (!strcmp(t, "wmenu again")) { WriteLock h(&g_wmL); g_wm.fails = 0; return true; } return false; }
#endif
