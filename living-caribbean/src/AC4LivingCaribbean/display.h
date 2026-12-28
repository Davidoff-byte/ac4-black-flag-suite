// AC4LivingCaribbean - CORE-V3 borderless-windowed display enabler (own minimal implementation).
// Applied from DllMain on DLL_PROCESS_ATTACH, before the engine reaches scimitar::CreateWindow.
// Facts (prior-art co-op windowed.cpp + scimitarCommandLineOptions.h, read-only reference):
//   - scimitar::CreateWindow style site: module base + RVA 0x65A0, expected 6 bytes
//     81 C6 00 00 CA 00  ("add esi,0x00CA0000"; replaced esi = 0x80000000 WS_POPUP borderless or
//     0x00CA0000 bordered, then jump back to site+6; only patch if the 6 bytes match).
//   - scimitarCommandLineOptions instance: module base + RVA 0x26BECC0; m_FullScreen offset 0x1B13
//     derived with compile-time offsetof from the reference header (see
//     work\phase3\verify\offsetof_windowed.cpp: sizeof=7120, offsetof(m_FullScreen)=0x1B13).
//   - preloaded fullscreen byte: module base + RVA 0x26C07D3 (= 0 windowed).
//   - short-lived thread re-asserts m_FullScreen=false and the byte for ForceWindowedMs.
// Only runs when the host exe basename is AC4BFSP.exe; other exes (AC4BFMP, anything) are untouched.
#pragma once

#include <windows.h>
#include <stdint.h>

#define ACLC_DISPLAY_RVA_CREATE_WINDOW_STYLE 0x65A0u
#define ACLC_DISPLAY_RVA_FULLSCREEN_FLAG     0x26C07D3u
#define ACLC_DISPLAY_RVA_CMDLINE_OPTIONS     0x26BECC0u
#define ACLC_DISPLAY_M_FULLSCREEN_OFFSET     0x1B13u
#define ACLC_DISPLAY_STYLE_STEAL_LEN         6u
#define ACLC_DISPLAY_FORCE_STYLE_BORDERLESS  0x80000000u
#define ACLC_DISPLAY_FORCE_STYLE_BORDERED    0x00CA0000u

struct DisplayState {
    int hostIsAc4;            // 1 only for AC4BFSP.exe host process
    int fullscreenCfg;        // [Display] Fullscreen (default 0)
    int borderlessCfg;        // [Display] Borderless (default 1)
    int forceMs;              // effective ForceWindowedMs (0 when not windowed)
    int windowed;             // 1 when fullscreenCfg == 0
    int styleSiteMatch;       // 1 if the 6 expected bytes at base+0x65A0 matched
    int stylePatched;         // 1 if the E9 style detour was installed
    int forceThreadStarted;   // 1 if ForceWindowedLoop thread was created
    uintptr_t moduleBase;
    uint32_t styleAddr;
    uint32_t fullScreenOffset;
    int fullscreenFlagBefore; // byte at base+0x26C07D3 read before attach (or -1 if unreadable)
    int applyException;       // exception code if a guarded step faulted (0 otherwise)
};

// Called first thing in DllMain(DLL_PROCESS_ATTACH). Reads our own ini ([Display]) next to our
// HMODULE, applies windowed style detour + starts the short fullscreen-flag clearer thread when
// host is AC4BFSP.exe and Fullscreen=0. No file writes, no engine calls.
void Display_OnAttach(HMODULE selfModule);

void Display_GetState(DisplayState* out);

// Worker thread, after plain log is open: emits the deferred plain log line
// "[Display] windowed=1 borderless=1 style_patch=1 force_ms=5000 ...".
void Display_EmitLogLine();
