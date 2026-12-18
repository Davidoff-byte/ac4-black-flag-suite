// Virtual pad + focus keeper for unattended tests (adapted from the co-op branch src/pilot.cpp, read-only copy).
// IAT entries of xinput1_3 ordinals 2/3/4 (XInputGetState/SetState/GetCapabilities) and, with KeepFocus=1,
// user32 GetForegroundWindow/GetActiveWindow are replaced in the main module; the window proc drops focus-loss
// messages so the game keeps running when another window is in front.
// ini [Pad] VPad=1 (default 0), KeepFocus=1, AutoBoot=1 (press A every 4 s until the pump sees the player, max 90).
#include <windows.h>
#include <cstdint>
#include <cstring>
#include <cstdio>
#include "aw.h"

namespace {
typedef DWORD(WINAPI* XGetState_t)(DWORD, void*);
typedef DWORD(WINAPI* XSetState_t)(DWORD, void*);
typedef DWORD(WINAPI* XGetCaps_t)(DWORD, DWORD, void*);
typedef HWND(WINAPI* GetWnd_t)();
XGetState_t g_realGet = nullptr; XSetState_t g_realSet = nullptr; XGetCaps_t g_realCaps = nullptr;
GetWnd_t g_realFg = nullptr, g_realAct = nullptr;
HWND g_wnd = nullptr; WNDPROC g_origProc = nullptr;
volatile LONG g_buttons = 0, g_seq = 1, g_lx = 0, g_ly = 0, g_rx = 0, g_ry = 0, g_rt = 0, g_lt = 0;
volatile LONG g_polls = 0;
bool g_on = false, g_keepFocus = false, g_autoBoot = false, g_iat = false, g_focus = false;

DWORD WINAPI FakeGet(DWORD idx, void* st) {
    if (idx != 0) return g_realGet ? g_realGet(idx, st) : ERROR_DEVICE_NOT_CONNECTED;
    InterlockedIncrement(&g_polls);
    if (!st) return ERROR_SUCCESS;
    uint8_t* b = (uint8_t*)st; memset(b, 0, 16);
    *(DWORD*)b = (DWORD)g_seq; *(WORD*)(b + 4) = (WORD)g_buttons; b[6] = (uint8_t)g_lt; b[7] = (uint8_t)g_rt;
    *(SHORT*)(b + 8) = (SHORT)g_lx; *(SHORT*)(b + 10) = (SHORT)g_ly; *(SHORT*)(b + 12) = (SHORT)g_rx; *(SHORT*)(b + 14) = (SHORT)g_ry;
    return ERROR_SUCCESS;
}
DWORD WINAPI FakeSet(DWORD idx, void* v) { if (idx == 0) return ERROR_SUCCESS; return g_realSet ? g_realSet(idx, v) : ERROR_DEVICE_NOT_CONNECTED; }
DWORD WINAPI FakeCaps(DWORD idx, DWORD f, void* caps) {
    if (idx != 0) return g_realCaps ? g_realCaps(idx, f, caps) : ERROR_DEVICE_NOT_CONNECTED;
    if (caps) { uint8_t* c = (uint8_t*)caps; memset(c, 0, 20); c[0] = 1; c[1] = 1; *(WORD*)(c + 4) = 0xF3FF; c[6] = c[7] = 0xFF;
        *(SHORT*)(c + 8) = *(SHORT*)(c + 10) = *(SHORT*)(c + 12) = *(SHORT*)(c + 14) = (SHORT)0xFFC0; *(WORD*)(c + 16) = *(WORD*)(c + 18) = 0xFFFF; }
    return ERROR_SUCCESS;
}
HWND WINAPI FakeFg() { return g_wnd ? g_wnd : (g_realFg ? g_realFg() : nullptr); }
HWND WINAPI FakeAct() { return g_wnd ? g_wnd : (g_realAct ? g_realAct() : nullptr); }

int PatchIat(void* real, void* repl) {
    if (!real) return 0;
    int n = 0;
    __try {
        char* mod = (char*)GetModuleHandleA(nullptr);
        IMAGE_NT_HEADERS* nt = (IMAGE_NT_HEADERS*)(mod + ((IMAGE_DOS_HEADER*)mod)->e_lfanew);
        IMAGE_DATA_DIRECTORY& dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
        for (IMAGE_IMPORT_DESCRIPTOR* imp = (IMAGE_IMPORT_DESCRIPTOR*)(mod + dir.VirtualAddress); dir.VirtualAddress && imp->Name; ++imp)
            for (IMAGE_THUNK_DATA* t = (IMAGE_THUNK_DATA*)(mod + imp->FirstThunk); t->u1.Function; ++t) {
                if ((void*)t->u1.Function != real) continue;
                DWORD old; if (VirtualProtect(&t->u1.Function, 4, PAGE_READWRITE, &old)) { t->u1.Function = (ULONG_PTR)repl; VirtualProtect(&t->u1.Function, 4, old, &old); ++n; }
            }
    } __except (1) { Log("pad: IAT walk faulted"); }
    return n;
}
void TryIat() {
    HMODULE xi = GetModuleHandleA("xinput1_3.dll");
    if (!xi) return;
    g_realGet = (XGetState_t)GetProcAddress(xi, MAKEINTRESOURCEA(2));
    g_realSet = (XSetState_t)GetProcAddress(xi, MAKEINTRESOURCEA(3));
    g_realCaps = (XGetCaps_t)GetProcAddress(xi, MAKEINTRESOURCEA(4));
    int a = PatchIat((void*)g_realGet, (void*)&FakeGet), b = PatchIat((void*)g_realSet, (void*)&FakeSet), c = PatchIat((void*)g_realCaps, (void*)&FakeCaps), d = 0, e = 0;
    if (g_keepFocus) {
        HMODULE u = GetModuleHandleA("user32.dll");
        g_realFg = (GetWnd_t)GetProcAddress(u, "GetForegroundWindow"); g_realAct = (GetWnd_t)GetProcAddress(u, "GetActiveWindow");
        d = PatchIat((void*)g_realFg, (void*)&FakeFg); e = PatchIat((void*)g_realAct, (void*)&FakeAct);
    }
    g_iat = true;
    Log("pad: imports patched GetState=%d SetState=%d Caps=%d Foreground=%d Active=%d", a, b, c, d, e);
}
LRESULT CALLBACK Sub(HWND w, UINT m, WPARAM wp, LPARAM lp) {
    if ((m == WM_ACTIVATEAPP && wp == FALSE) || (m == WM_ACTIVATE && LOWORD(wp) == WA_INACTIVE) || m == WM_KILLFOCUS) return 0;
    return CallWindowProcA(g_origProc, w, m, wp, lp);
}
BOOL CALLBACK FindWnd(HWND w, LPARAM out) {
    DWORD pid = 0; GetWindowThreadProcessId(w, &pid);
    if (pid == GetCurrentProcessId() && IsWindowVisible(w) && !GetWindow(w, GW_OWNER)) { *(HWND*)out = w; return FALSE; }
    return TRUE;
}
void TryFocus() {
    HWND w = nullptr; EnumWindows(FindWnd, (LPARAM)&w);
    if (!w) return;
    g_wnd = w; g_origProc = (WNDPROC)SetWindowLongPtrA(w, GWLP_WNDPROC, (LONG_PTR)&Sub); g_focus = true;
    Log("pad: focus keeper on window %p", (void*)w);
}
void Press(int buttons, int ms) { InterlockedExchange(&g_buttons, buttons); InterlockedIncrement(&g_seq); Sleep(ms); InterlockedExchange(&g_buttons, 0); InterlockedIncrement(&g_seq); }

DWORD WINAPI PadThread(LPVOID) {
    int taps = 0, shots = 0; DWORD lastTap = GetTickCount(), lastShot = GetTickCount();
    const int shotMs = IniI("Pad", "BootFrameMs", 15000);
    for (;;) {
        Sleep(100);
        if (!g_iat) TryIat();
        if (g_keepFocus && !g_focus) TryFocus();
        if (shotMs > 0 && !aw::PlayerSeen() && shots < 40 && GetTickCount() - lastShot > (DWORD)shotMs) {
            char n[32]; wsprintfA(n, "boot_%02d", ++shots); aw::FrameCmd(n); lastShot = GetTickCount();
        }
        if (g_autoBoot && g_iat && !aw::PlayerSeen() && taps < 90 && GetTickCount() - lastTap > 4000) {
            Press(0x1000, 150); ++taps; lastTap = GetTickCount();
            Log("pad: autoboot A #%d (polls %ld)", taps, g_polls);
        }
    }
}
int ButtonBit(const char* n) {
    static const struct { const char* n; int b; } t[] = {{"UP",1},{"DOWN",2},{"LEFT",4},{"RIGHT",8},{"START",0x10},{"BACK",0x20},{"LS",0x40},{"RS",0x80},
        {"LB",0x100},{"RB",0x200},{"A",0x1000},{"B",0x2000},{"X",0x4000},{"Y",0x8000}};
    for (auto& e : t) if (!_stricmp(e.n, n)) return e.b;
    return 0;
}
}  // namespace

namespace aw {
// Trigger state for the blunderbuss: the virtual pad when VPad=1, else the real pad (xinput1_3 #2) and the mouse
// (right button = aim, left button = fire) while the game window is in front. 0..255.
void ReadTriggers(int& lt, int& rt) {
    if (g_on) { lt = (int)g_lt; rt = (int)g_rt; return; }
    lt = rt = 0;
    static XGetState_t s_get = nullptr; static bool s_tried = false;
    if (!s_tried) { s_tried = true; HMODULE xi = GetModuleHandleA("xinput1_3.dll"); if (xi) s_get = (XGetState_t)GetProcAddress(xi, MAKEINTRESOURCEA(2)); }
    uint8_t st[16] = {};
    if (s_get && s_get(0, st) == ERROR_SUCCESS) { lt = st[6]; rt = st[7]; }
    DWORD pid = 0; GetWindowThreadProcessId(GetForegroundWindow(), &pid);
    if (pid == GetCurrentProcessId()) {
        if (GetAsyncKeyState(VK_RBUTTON) & 0x8000) lt = 255;
        if (GetAsyncKeyState(VK_LBUTTON) & 0x8000) rt = 255;
    }
}
void PadInit() {
    g_on = IniI("Pad", "VPad", 0) != 0;
    if (!g_on) return;
    g_keepFocus = IniI("Pad", "KeepFocus", 1) != 0;
    g_autoBoot = IniI("Pad", "AutoBoot", 1) != 0;
    CreateThread(nullptr, 0, PadThread, nullptr, 0, nullptr);
}
// "pad A [ms]" tap, "pad X 150" ..., "stick lx ly ms" (-1..1), "rt ms" (hold right trigger), "hold <btn> ms"
void PadCmd(const char* verb, const char* rest) {
    if (!g_on) { Log("pad: VPad=0"); return; }
    char b[16] = {}; int ms = 150; float x = 0, y = 0;
    if (!_stricmp(verb, "pad") || !_stricmp(verb, "hold")) {
        sscanf_s(rest, "%15s %d", b, (unsigned)sizeof b, &ms);
        int bit = ButtonBit(b); if (!bit) { Log("pad: unknown button %s", b); return; }
        Press(bit, ms); Log("pad: %s %d ms (polls %ld)", b, ms, g_polls);
    } else if (!_stricmp(verb, "down") || !_stricmp(verb, "up")) {   // "down LB" holds a button until "up LB"
        sscanf_s(rest, "%15s", b, (unsigned)sizeof b);
        int bit = ButtonBit(b); if (!bit) { Log("pad: unknown button %s", b); return; }
        if (!_stricmp(verb, "down")) InterlockedOr(&g_buttons, bit); else InterlockedAnd(&g_buttons, ~bit);
        InterlockedIncrement(&g_seq); Log("pad: %s %s", verb, b);
    } else if (!_stricmp(verb, "rstick")) {   // "rstick rx ry ms": right stick (camera / aim)
        sscanf_s(rest, "%f %f %d", &x, &y, &ms);
        InterlockedExchange(&g_rx, (LONG)(x * 32767)); InterlockedExchange(&g_ry, (LONG)(y * 32767)); InterlockedIncrement(&g_seq);
        Sleep(ms); InterlockedExchange(&g_rx, 0); InterlockedExchange(&g_ry, 0); InterlockedIncrement(&g_seq);
        Log("pad: rstick %.2f %.2f %d ms", x, y, ms);
    } else if (!_stricmp(verb, "stick")) {
        sscanf_s(rest, "%f %f %d", &x, &y, &ms);
        InterlockedExchange(&g_lx, (LONG)(x * 32767)); InterlockedExchange(&g_ly, (LONG)(y * 32767)); InterlockedIncrement(&g_seq);
        Sleep(ms); InterlockedExchange(&g_lx, 0); InterlockedExchange(&g_ly, 0); InterlockedIncrement(&g_seq);
        Log("pad: stick %.2f %.2f %d ms", x, y, ms);
    } else if (!_stricmp(verb, "rt") || !_stricmp(verb, "lt")) {
        sscanf_s(rest, "%d", &ms);
        volatile LONG* t = !_stricmp(verb, "rt") ? &g_rt : &g_lt;
        if (ms < 0) { InterlockedExchange(t, 255); InterlockedIncrement(&g_seq); } else if (ms == 0) { InterlockedExchange(t, 0); InterlockedIncrement(&g_seq); } else { InterlockedExchange(t, 255); InterlockedIncrement(&g_seq); Sleep(ms); InterlockedExchange(t, 0); InterlockedIncrement(&g_seq); }
        Log("pad: %s %d ms", verb, ms);
    }
}
}
