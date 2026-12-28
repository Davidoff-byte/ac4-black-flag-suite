// AC4LivingCaribbean - CORE-V3 borderless-windowed display enabler (own minimal implementation).
// Runs at DLL_PROCESS_ATTACH before the engine reaches scimitar::CreateWindow. No file writes;
// only a small guarded style detour and a short-lived flag-loop thread, both only in AC4BFSP.exe.
#include "display.h"
#include "common.h"

#include <stdio.h>
#include <string.h>

// Detour-resume and borderless flag for the naked style detour (extern "C" for stable asm names).
extern "C" {
uint32_t g_dispJmpBack = 0;
uint32_t g_dispBorderless = 0;
}

namespace {

DisplayState g_disp;
volatile LONG g_dispForceError = 0;
volatile LONG g_dispApplyError = 0;
volatile LONG g_dispForceLoops = 0;

// Expected bytes at base + 0x65A0 (scimitar::CreateWindow style site): 81 C6 00 00 CA 00
// ("add esi,0x00CA0000"). Only patch when these 6 bytes match.
const uint8_t kDispStyleExpect[6] = { 0x81, 0xC6, 0x00, 0x00, 0xCA, 0x00 };

bool DisplayMemReadable(const void* p, size_t n)
{
    if (!p || n == 0) return false;
    __try {
        volatile unsigned char a = ((const volatile unsigned char*)p)[0];
        volatile unsigned char b = ((const volatile unsigned char*)p)[n - 1];
        (void)a;
        (void)b;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

void DisplayPatchJump(uint8_t* at, void* to, size_t len)
{
    DWORD oldProt = 0;
    if (!VirtualProtect(at, len, PAGE_EXECUTE_READWRITE, &oldProt)) return;
    at[0] = 0xE9;
    const int32_t rel = (int32_t)((uintptr_t)(uint8_t*)to - (uintptr_t)at - 5);
    memcpy(at + 1, &rel, 4);
    for (size_t i = 5; i < len; ++i) at[i] = 0x90;
    FlushInstructionCache(GetCurrentProcess(), at, len);
    DWORD tmp = 0;
    VirtualProtect(at, len, oldProt, &tmp);
}

bool DispStylePatch(const uint8_t* site, void* detour, size_t len)
{
    __try {
        DisplayPatchJump((uint8_t*)site, detour, len);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        InterlockedExchange(&g_dispApplyError, (LONG)GetExceptionCode());
        return false;
    }
}

// Tiny naked detour following the co-op pattern: replaces esi at the CreateWindow site with the
// requested style (borderless WS_POPUP 0x80000000 or bordered 0x00CA0000), then resumes at site+6.
void __declspec(naked) DispStyleDetour()
{
    __asm {
        cmp dword ptr [g_dispBorderless], 0
        jne disp_set_borderless
        mov esi, 0x00CA0000
        jmp disp_done
    disp_set_borderless:
        mov esi, 0x80000000
    disp_done:
        jmp dword ptr [g_dispJmpBack]
    }
}

// Short-lived helper thread: the engine parses its command line after attach and could overwrite
// the options struct, so re-assert m_FullScreen=false and the preloaded fullscreen byte = 0 for
// ForceWindowedMs (default 5000) while the engine parses/initialises display.
DWORD WINAPI DispForceWindowedLoop(LPVOID param)
{
    const DWORD durationMs = (DWORD)(uintptr_t)param;
    const uintptr_t base = (uintptr_t)GetModuleHandleW(nullptr);
    if (!base) return 0;
    volatile uint8_t* fsFlag = (volatile uint8_t*)(base + ACLC_DISPLAY_RVA_FULLSCREEN_FLAG);
    volatile uint8_t* fsOpt = (volatile uint8_t*)(base + ACLC_DISPLAY_RVA_CMDLINE_OPTIONS +
                                                  ACLC_DISPLAY_M_FULLSCREEN_OFFSET);
    const DWORD start = GetTickCount();
    do {
        __try {
            *fsOpt = 0;    // scimitarCommandLineOptions::m_FullScreen = false
            *fsFlag = 0;   // preloaded fullscreen byte
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            InterlockedExchange(&g_dispForceError, (LONG)GetExceptionCode());
            break;
        }
        InterlockedIncrement(&g_dispForceLoops);
        Sleep(15);
    } while (GetTickCount() - start < durationMs);
    return 0;
}

bool DispHostIsAc4(void)
{
    wchar_t exePath[MAX_PATH * 2];
    const DWORD n = GetModuleFileNameW(nullptr, exePath, (DWORD)_countof(exePath));
    if (n == 0 || n >= _countof(exePath)) return false;
    const wchar_t* base = exePath;
    for (const wchar_t* p = exePath; *p; ++p) {
        if (*p == L'\\' || *p == L'/') base = p + 1;
    }
    return _wcsicmp(base, ACLC_EXE_BASENAME) == 0;
}

void DispIniPathFromModule(HMODULE self, wchar_t* out, size_t cap)
{
    out[0] = 0;
    wchar_t path[MAX_PATH * 2];
    const DWORD n = GetModuleFileNameW(self, path, (DWORD)_countof(path));
    if (n == 0 || n >= _countof(path)) return;
    // Replace the ASI file extension with ".ini" (same ini the worker reads: <asi dir>\AC4LivingCaribbean.ini).
    wchar_t* lastSlash = nullptr;
    for (wchar_t* p = path; *p; ++p) if (*p == L'\\' || *p == L'/') lastSlash = p;
    wchar_t* dot = nullptr;
    for (wchar_t* p = path; *p; ++p) if (*p == L'.' && (!lastSlash || p > lastSlash)) dot = p;
    if (dot) *dot = 0;
    swprintf_s(out, cap, L"%s.ini", path);
}

int DispIniClamp(int v, int lo, int hi)
{
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

}  // namespace

void Display_OnAttach(HMODULE selfModule)
{
    ZeroMemory(&g_disp, sizeof(g_disp));
    g_disp.fullscreenFlagBefore = -1;
    if (!DispHostIsAc4()) {
        g_disp.hostIsAc4 = 0;
        return;
    }
    g_disp.hostIsAc4 = 1;

    wchar_t iniPath[MAX_PATH * 2];
    DispIniPathFromModule(selfModule, iniPath, _countof(iniPath));
    int fsCfg = 0, borderless = 1, forceMs = 5000;
    if (iniPath[0]) {
        fsCfg = GetPrivateProfileIntW(L"Display", L"Fullscreen", 0, iniPath);
        borderless = GetPrivateProfileIntW(L"Display", L"Borderless", 1, iniPath);
        forceMs = GetPrivateProfileIntW(L"Display", L"ForceWindowedMs", 5000, iniPath);
    }
    fsCfg = (fsCfg != 0) ? 1 : 0;
    borderless = (borderless != 0) ? 1 : 0;
    forceMs = DispIniClamp(forceMs, 1000, 15000);
    g_disp.fullscreenCfg = fsCfg;
    g_disp.borderlessCfg = borderless;
    g_disp.fullScreenOffset = ACLC_DISPLAY_M_FULLSCREEN_OFFSET;

    const uintptr_t base = (uintptr_t)GetModuleHandleW(nullptr);
    if (!base) return;
    g_disp.moduleBase = base;
    // N26: the addresses below belong to one build of the game. Another build: touch nothing (the full hash check comes later, on our thread).
    __try {
        const IMAGE_NT_HEADERS* nt = (const IMAGE_NT_HEADERS*)(base + ((const IMAGE_DOS_HEADER*)base)->e_lfanew);
        if (base != 0x400000u || nt->FileHeader.TimeDateStamp != 0x64A813D4u || nt->OptionalHeader.SizeOfImage != 0x4E7E000u ||
            memcmp((const void*)(base + ACLC_DISPLAY_RVA_CREATE_WINDOW_STYLE), kDispStyleExpect, 6)) return;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return; }

    if (fsCfg != 0) {
        // Fullscreen override: leave the game's normal fullscreen path untouched.
        g_disp.windowed = 0;
        g_disp.forceMs = 0;
        return;
    }

    g_disp.windowed = 1;
    g_disp.forceMs = forceMs;

    // Read (guarded) the preloaded fullscreen byte for the deferred log line (no write yet).
    {
        __try {
            g_disp.fullscreenFlagBefore = (int)(*(const volatile uint8_t*)(base + ACLC_DISPLAY_RVA_FULLSCREEN_FLAG));
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            g_disp.fullscreenFlagBefore = -1;
        }
    }

    // 1) Style detour at base + 0x65A0 only if the 6 expected bytes match.
    const uint8_t* site = (const uint8_t*)(base + ACLC_DISPLAY_RVA_CREATE_WINDOW_STYLE);
    bool match = false;
    bool readable = DisplayMemReadable(site, 6);
    if (readable) {
        uint8_t got[6] = { 0, 0, 0, 0, 0, 0 };
        bool readOk = false;
        __try {
            memcpy(got, site, 6);
            readOk = true;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            readOk = false;
        }
        match = readOk && memcmp(got, kDispStyleExpect, sizeof(kDispStyleExpect)) == 0;
    }
    g_disp.styleSiteMatch = match ? 1 : 0;
    g_disp.styleAddr = (uint32_t)(uintptr_t)site;
    if (match) {
        g_dispBorderless = borderless ? 1u : 0u;
        g_dispJmpBack = (uint32_t)((uintptr_t)site + ACLC_DISPLAY_STYLE_STEAL_LEN);
        if (DispStylePatch(site, (void*)&DispStyleDetour, ACLC_DISPLAY_STYLE_STEAL_LEN)) {
            g_disp.stylePatched = 1;
        }
    }

    // 2) Short-lived thread re-asserting m_FullScreen=false + fullscreen byte=0 after attach.
    HANDLE th = CreateThread(nullptr, 0, DispForceWindowedLoop, (LPVOID)(uintptr_t)forceMs, 0, nullptr);
    if (th) {
        CloseHandle(th);
        g_disp.forceThreadStarted = 1;
    }
}

void Display_GetState(DisplayState* out)
{
    if (!out) return;
    *out = g_disp;
}

void Display_EmitLogLine()
{
    const int stylePatch = (g_disp.stylePatched != 0) ? 1 : 0;
    const int borderless = (g_disp.windowed && g_disp.borderlessCfg) ? 1 : 0;
    Log_Plain("[Display] windowed=%d borderless=%d style_patch=%d force_ms=%d host_ac4=%d "
              "style_site_match=%d force_thread=%d base=0x%08X style_va=0x%08X "
              "m_FullScreen_offset=0x%X fsflag_before=%d force_error=0x%08X apply_exc=0x%08X",
              g_disp.windowed ? 1 : 0, borderless, stylePatch, g_disp.forceMs,
              g_disp.hostIsAc4 ? 1 : 0, g_disp.styleSiteMatch,
              g_disp.forceThreadStarted ? 1 : 0, (unsigned)g_disp.moduleBase,
              (unsigned)g_disp.styleAddr, (unsigned)g_disp.fullScreenOffset,
              g_disp.fullscreenFlagBefore, (unsigned)InterlockedCompareExchange(&g_dispForceError, 0, 0),
              (unsigned)InterlockedCompareExchange(&g_dispApplyError, 0, 0));
}

