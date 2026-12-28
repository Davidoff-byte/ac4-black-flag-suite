// AC4Gfx.asi — graphics/lighting mod for AC4BFSP.exe 1.08 (x86). Graphics install only, never the co-op one.
// G1: the renderer's own debug switches (lightmap, world AO, SSAO, ambient cube, sun bounce, fog...) on hotkeys.
//
// Evidence (LIGHTING-SURVEY-2026-12-13.md + SWITCHES.md):
//  - sub_8A26A0 (thiscall, this = renderer) reads settings = *(*(renderer+0x2860)+0x1C8)   [decompiled]
//  - settings byte layout follows the engine's own property table at 0x27D0DC0.. (crc32 names), and matches
//    AC4Tweaker's offsets at 12 anchors (0x69,0x6B,0x70..0x75,0x82,0x84,0x88,0x8C,0x91,0x92,0x94).
#include <windows.h>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include "gfx.h"
#include "ac4mods_host.h"

static const uintptr_t kHookAt = 0x8A26A0;          // renderer per-frame settings apply
static const uintptr_t kHookRet = 0x8A26A5;         // after the 5 relocated bytes
static const uint8_t kExpect[8] = {0x55, 0x8B, 0xEC, 0x51, 0x56, 0x8B, 0xF1, 0x57};

struct Flag { const char* name; uint16_t off; int vk; };  // vk: Ctrl+<vk> toggles; 0 = ini only
static Flag g_flags[] = {
    {"NoWorldLightMap",    0x7C, VK_F1},   // baked world lighting (lightmaps)
    {"NoWorldAO",          0x7D, VK_F2},
    {"NoSSAO",             0x7F, VK_F3},
    {"NoAmbientCube",      0x81, VK_F4},
    {"NoAmbientSunBounce", 0x82, VK_F5},
    {"NoDynamicLights",    0x80, VK_F6},
    {"NoShadows",          0x69, VK_F7},
    {"CloudShadows",       0x6B, VK_F8},
    {"NoFog",              0x74, VK_F9},
    {"NoPostEffects",      0x70, VK_F10},
    {"NoWeatherExposed",   0x7E, VK_F11},
    {"NoSkyDome",          0x72, VK_F12},
    {"NoReflections",      0x7B, 0},
    {"NoLayers",           0x75, 0},
    {"NoTransparency",     0x71, 0},
    {"SpecularEnable",     0x90, 0},
    {"DisableEarthCurvature", 0x94, 0},
};
static const int N = sizeof(g_flags) / sizeof(g_flags[0]);
static int g_force[N];          // -1 = game value, 0/1 = forced
static int g_orig[N];           // game value seen before we first forced it (-1 = unknown)
static volatile LONG g_restore[N];   // overlay set "game value": put the original back on the next frame
static int g_seenVal[N];        // live engine value while not forced (for the overlay)
static bool g_keyDown[N + 1];

char g_dir[MAX_PATH], g_ini[MAX_PATH]; static char g_log[MAX_PATH];
bool Shaders_Init(); void Shaders_Poll(); void Shaders_OnIniChanged(); void Shaders_Toggle();
void Lighting_LoadIni(); void Lighting_Poll(); void Lighting_Toggle();
static FILETIME g_iniTime;
static CRITICAL_SECTION g_logCs;
static volatile LONG g_calls;
static DWORD g_lastTick, g_rateTicks;

void Log(const char* fmt, ...) {
    EnterCriticalSection(&g_logCs);
    FILE* f = nullptr;
    if (fopen_s(&f, g_log, "a") == 0 && f) {
        SYSTEMTIME t; GetLocalTime(&t);
        fprintf(f, "%02d:%02d:%02d.%03d ", t.wHour, t.wMinute, t.wSecond, t.wMilliseconds);
        va_list a; va_start(a, fmt); vfprintf(f, fmt, a); va_end(a);
        fputc('\n', f); fclose(f);
    }
    LeaveCriticalSection(&g_logCs);
}

static void LoadIni(bool first) {
    WIN32_FILE_ATTRIBUTE_DATA fa;
    if (!GetFileAttributesExA(g_ini, GetFileExInfoStandard, &fa)) return;
    if (!first && CompareFileTime(&fa.ftLastWriteTime, &g_iniTime) == 0) return;
    g_iniTime = fa.ftLastWriteTime;
    if (!first) { Shaders_OnIniChanged(); Lighting_LoadIni(); Sun_LoadIni(); Sky_LoadIni(); }
    for (int i = 0; i < N; i++) {
        int v = GetPrivateProfileIntA("Switches", g_flags[i].name, -1, g_ini);
        if (v < -1 || v > 1) v = -1;
        if (v != g_force[i] || first) {
            if (!first || v != -1) Log("ini %s = %d", g_flags[i].name, v);
            g_force[i] = v;
        }
    }
}

void Gfx_ReloadIni() {   // overlay "Revert to saved"
    Shaders_OnIniChanged(); Lighting_LoadIni(); Sun_LoadIni(); Sky_LoadIni();
    for (int i = 0; i < N; i++) {
        int v = GetPrivateProfileIntA("Switches", g_flags[i].name, -1, g_ini); if (v < -1 || v > 1) v = -1;
        Switches_Set(i, v);
    }
}

static bool GameFocused() {
    DWORD pid = 0; GetWindowThreadProcessId(GetForegroundWindow(), &pid);
    return pid == GetCurrentProcessId();
}

// Switch hotkeys with Kamzik's Community Patches loaded: its keybinds fire from its window procedure on the bare key
// and ignore Ctrl (source/Core/Gui.cpp WndProc -> RunKeybinds), so Ctrl+F9 here would also toggle Cheats' noclip.
// Its default keys are F2, F6, F9 (Cheats), F4 (Graphics HUD), F5 (Freecam), F7 (FirstPerson), F10, F11 (DebugTools),
// F12 (Inspector). Those switches keep working from the graphics panel; only Ctrl+F1, Ctrl+F3 and Ctrl+F8 stay as keys.
// The numpad is not an option: the game's own "Keyboard" binding set uses Numpad0..9 (DefaultBindings.map).
// [Keys] SwitchKeys = 0 auto (default), 1 always Ctrl+F1..F12.
static bool g_cpKeys;
// Bytes Community Patches Graphics.dll rewrites every frame after our entry hook (Graphics.cpp Toggles[]), with its
// label. Its labels for 0x7B / 0x7C / 0x7E are one slot off: the engine's planar-reflection pass sub_8A3C40 is gated
// by +0x7B and reads ReflectionCullDistanceScale +0x84 / ReflectionMinSize +0x88, and the reflection table at
// 0x27D0F80.. lists NoBulks, NoReflections, NoWorldLightMap, NoWorldAO, NoWeatherExposed, NoSSAO in that order
// (SWITCHES.md, 2026-12-14). So its "NoWorldLightmap" sets NoReflections, "NoWorldAO" NoWorldLightMap, "NoSSAO"
// NoWeatherExposed.
static const struct { uint16_t off; const char* label; } kCpOwned[] = {
    {0x69, "NoShadows"}, {0x6A, "CastShadowsUsingBackface"}, {0x6B, "CloudShadows"}, {0x70, "NoPostFX"},
    {0x71, "NoTransparency"}, {0x72, "NoSkybox"}, {0x74, "NoFog"}, {0x75, "NoLayers"},
    {0x7B, "NoWorldLightmap (sets NoReflections)"}, {0x7C, "NoWorldAO (sets NoWorldLightMap)"},
    {0x7E, "NoSSAO (sets NoWeatherExposed)"}, {0x82, "NoAmbientSunBounce"}, {0x91, "Clutter"}, {0x92, "Decals"},
    {0x94, "NoEarthCurvature"}, {0x97, "AmbientOcclusion"},
};
static const char* g_cpLabel[32];   // per g_flags index; set once in ResolveSwitchKeys when Graphics.dll is loaded
static void ResolveSwitchKeys() {
    int mode = GetPrivateProfileIntA("Keys", "SwitchKeys", 0, g_ini);
    bool cp = GetModuleHandleA("CommunityPatches.dll") != nullptr;
    g_cpKeys = mode == 0 && cp;
    Log("switch keys: %s (SwitchKeys=%d, Community Patches %s)", AC4Mods_Hosted() ? "none, every switch is in the Community Patches window (Insert > AC4 Mods > Graphics)" : g_cpKeys ? "Ctrl+F1/F3/F8 only, the rest in the panel" : "Ctrl+F1..F12", mode, cp ? "loaded" : "not loaded");
    // Community Patches' Graphics module rewrites 19 renderer settings bytes every frame at 0x8A2713, inside the same
    // function our 0x8A26A0 entry hook forces them in, so for those bytes its value wins (source/Modules/Graphics
    // Graphics.cpp ApplySettings, Toggles[]). Ours still apply to the others. Set the shared ones in its panel (Insert).
    const bool gfx = GetModuleHandleA("Graphics.dll") != nullptr;
    for (int i = 0; i < N && i < 32; i++) {
        g_cpLabel[i] = nullptr;
        if (gfx) for (const auto& o : kCpOwned) if (o.off == g_flags[i].off) g_cpLabel[i] = o.label;
        if (g_cpLabel[i]) { g_force[i] = -1; Log("%s +0x%02X: left to Community Patches Graphics (its \"%s\")", g_flags[i].name, g_flags[i].off, g_cpLabel[i]); }
    }
    if (gfx)
        Log("Community Patches Graphics.dll is loaded: it rewrites settings bytes 0x69 0x6A 0x6B 0x70 0x71 0x72 0x74 0x75 0x7B 0x7C 0x7E 0x82 0x91 0x92 0x94 0x97 0xC5 0x1C6 0x1E9 every frame after us; "
            "we leave those bytes alone (set them in its Graphics panel, Insert). Still ours: 0x7D 0x7F 0x80 0x81 0x90");
}
static int SwitchVk(int i) {
    int vk = g_flags[i].vk;
    if (!vk || !g_cpKeys) return vk;
    if (i < 32 && g_cpLabel[i]) return 0;   // its byte is Community Patches Graphics'
    return (vk == VK_F1 || vk == VK_F3 || vk == VK_F8) ? vk : 0;
}

static void PollKeys(volatile uint8_t* s) {
    if (!GameFocused()) return;
    bool ctrl = (GetAsyncKeyState(VK_CONTROL) & 0x8000) != 0;
    static bool yDown;
    bool y = ctrl && (GetAsyncKeyState('Y') & 0x8000);
    if (y && !yDown && !Gfx_PanelVisible()) Sun_Toggle();
    yDown = y;
    static bool uDown; bool u = ctrl && (GetAsyncKeyState('U') & 0x8000); if (u && !uDown) Sky_Toggle(); uDown = u;
    if (AC4Mods_Hosted()) return;   // with Community Patches every other switch is in its window (Insert)
    for (int i = 0; i < N; i++) {
        int vk = SwitchVk(i);
        if (!vk || (i < 32 && g_cpLabel[i])) continue;
        bool down = ctrl && (GetAsyncKeyState(vk) & 0x8000);
        if (down && !g_keyDown[i]) {
            int cur = s[g_flags[i].off] ? 1 : 0;
            g_force[i] = cur ? 0 : 1;
            Log("key Ctrl+F%d %s: %d -> %d", g_flags[i].vk - VK_F1 + 1, g_flags[i].name, cur, g_force[i]);
        }
        g_keyDown[i] = down;
    }
    bool rst = ctrl && (GetAsyncKeyState(VK_BACK) & 0x8000);
    if (rst && !g_keyDown[N]) {
        for (int i = 0; i < N; i++) {
            if (g_orig[i] >= 0 && !(i < 32 && g_cpLabel[i])) { s[g_flags[i].off] = (uint8_t)g_orig[i]; }
            g_force[i] = -1; g_orig[i] = -1;
        }
        Log("key Ctrl+Backspace: all switches back to game values");
    }
    g_keyDown[N] = rst;
    static bool tDown;
    bool t = ctrl && (GetAsyncKeyState('T') & 0x8000);
    if (t && !tDown) Shaders_Toggle();
    tDown = t;
    static bool lDown;
    bool l = ctrl && (GetAsyncKeyState('L') & 0x8000);
    if (l && !lDown) Lighting_Toggle();
    lDown = l;
}

static void __stdcall OnRender(uintptr_t renderer) {
    InterlockedIncrement(&g_calls);
    __try {
        uintptr_t a = *(uintptr_t*)(renderer + 0x2860);
        if (!a) return;
        volatile uint8_t* s = *(volatile uint8_t**)(a + 0x1C8);
        if (!s) return;

        DWORD now = GetTickCount();
        if (now - g_lastTick >= 1000) {
            g_lastTick = now;
            LoadIni(false);
            Shaders_Poll();
            Lighting_Poll();
            Sun_Poll(); Sky_Poll();
            if (g_rateTicks < 6) {    // first ~6 s: prove the hook runs once per frame
                Log("hook rate %ld calls/s renderer=%08X settings=%08X", InterlockedExchange(&g_calls, 0),
                    (unsigned)renderer, (unsigned)(uintptr_t)s);
                g_rateTicks++;
            }
        }
        PollKeys(s);
        for (int i = 0; i < N; i++) {
            if (InterlockedExchange(&g_restore[i], 0) && g_force[i] < 0 && g_orig[i] >= 0) { s[g_flags[i].off] = (uint8_t)g_orig[i]; g_orig[i] = -1; }
            if (g_orig[i] < 0) g_seenVal[i] = s[g_flags[i].off] ? 1 : 0;
            if (g_force[i] < 0 || (i < 32 && g_cpLabel[i])) continue;
            uint8_t* p = (uint8_t*)&s[g_flags[i].off];
            if (g_orig[i] < 0) { g_orig[i] = *p; Log("%s +0x%02X game value %d", g_flags[i].name, g_flags[i].off, *p); }
            if (*p != (uint8_t)g_force[i]) *p = (uint8_t)g_force[i];
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        static bool once; if (!once) { once = true; Log("fault reading renderer settings (renderer=%08X)", (unsigned)renderer); }
    }
}

int Switches_Count() { return N; }
const char* Switches_Name(int i) { return g_flags[i].name; }
int Switches_Get(int i) { return g_force[i]; }
int Switches_GameValue(int i) { return g_orig[i] >= 0 ? g_orig[i] : g_seenVal[i]; }
const char* Switches_CpLabel(int i) { return i >= 0 && i < 32 ? g_cpLabel[i] : nullptr; }
void Switches_Set(int i, int v) { if (i < 32 && g_cpLabel[i]) v = -1; if (v == g_force[i]) return; g_force[i] = v; if (v < 0) g_restore[i] = 1; Log("overlay %s = %d", g_flags[i].name, v); }
void Switches_SaveIni() { char b[8]; for (int i = 0; i < N; i++) { sprintf_s(b, "%d", g_force[i]); WritePrivateProfileStringA("Switches", g_flags[i].name, b, g_ini); } }

static uintptr_t g_ret = kHookRet;
__declspec(naked) static void Stub() {
    __asm {
        pushad
        pushfd
        push ecx
        call OnRender
        popfd
        popad
        push ebp            // relocated: 55 8B EC 51 56
        mov ebp, esp
        push ecx
        push esi
        jmp dword ptr [g_ret]
    }
}

static DWORD WINAPI Init(LPVOID) {
    for (int t = 0; t < 600; t++) {                    // up to 60 s for the image to be ready
        if (memcmp((void*)kHookAt, kExpect, sizeof(kExpect)) == 0) {
            DWORD old;
            VirtualProtect((void*)kHookAt, 5, PAGE_EXECUTE_READWRITE, &old);
            uint8_t j[5] = {0xE9};
            *(int32_t*)(j + 1) = (int32_t)((uintptr_t)&Stub - (kHookAt + 5));
            memcpy((void*)kHookAt, j, 5);
            VirtualProtect((void*)kHookAt, 5, old, &old);
            FlushInstructionCache(GetCurrentProcess(), (void*)kHookAt, 5);
            Log("hook installed at %08X (after %d ms)", (unsigned)kHookAt, t * 100);
            return 0;
        }
        Sleep(100);
    }
    uint8_t b[8]; memcpy(b, (void*)kHookAt, 8);
    Log("NOT installed: bytes at %08X are %02X %02X %02X %02X %02X %02X %02X %02X (wrong exe build?)",
        (unsigned)kHookAt, b[0], b[1], b[2], b[3], b[4], b[5], b[6], b[7]);
    return 0;
}

BOOL WINAPI DllMain(HINSTANCE h, DWORD r, LPVOID) {
    if (r != DLL_PROCESS_ATTACH) return TRUE;
    DisableThreadLibraryCalls(h);
    InitializeCriticalSection(&g_logCs);
    GetModuleFileNameA(h, g_dir, MAX_PATH);
    char* sl = strrchr(g_dir, '\\'); if (sl) sl[1] = 0;
    sprintf_s(g_ini, "%sAC4Gfx.ini", g_dir);
    sprintf_s(g_log, "%sAC4Gfx.log", g_dir);
    for (int i = 0; i < N; i++) { g_force[i] = -1; g_orig[i] = -1; g_seenVal[i] = -1; }
    char exe[MAX_PATH]; GetModuleFileNameA(nullptr, exe, MAX_PATH);
    Log("---- AC4Gfx G1+G4a+G2+overlay loaded into %s", exe);
    if (!strstr(_strlwr(exe), "ac4bfsp.exe")) { Log("not AC4BFSP.exe, staying idle"); return TRUE; }
    LoadIni(true);
    ResolveSwitchKeys();
    Lighting_LoadIni();
    Sun_LoadIni(); Sky_LoadIni();
    Overlay_InstallEarly();
    Overlay_Start();
    Shaders_Init();   // IAT hook only (no LoadLibrary): safe inside DllMain, and in place before the game makes its device
    CreateThread(nullptr, 0, Init, nullptr, 0, nullptr);
    return TRUE;
}
