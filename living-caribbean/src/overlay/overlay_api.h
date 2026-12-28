// AC4 Living Caribbean - self-contained in-ASI notice + panel overlay module (TASK OVERLAY-P5).
//
// Public interface for the plugin core. Plain C/C++ (only HMODULE from <windows.h> crosses the boundary).
//
// Design goals
//  - Zero dependency on the plugin core; compiles standalone (x86, MSVC v143, /MT /EHa /O2).
//  - Notice-only mode captures NO input: no WNDPROC subclass, no DirectInput hooking, no mouse/keyboard
//    consumption. The only input-related call is GetAsyncKeyState(panel_toggle_vk), polled inside the
//    Present callback to edge-toggle the optional panel (set panel_toggle_vk = 0 to disable even that).
//  - Fail closed: if IAT capture slot 0x01E3A618 does not verify against dxgi!CreateDXGIFactory1, or
//    anything throws inside Present, the module stays inert / disables itself and never crashes the game.
//  - Zero idle cost: when there are no active notices, no pending notices and the panel is hidden,
//    Present returns after a couple of pointer reads - no ImGui frame, no rendering.
//  - Provenance: DXGI capture sequence ported from the live-proven prior art
//    D:\Work\gh\ac4-black-flag-suite\graphics\src\overlay.cpp; renderer is Dear ImGui 1.92.6
//    (MIT, see imgui\LICENSE.txt and imgui\VERSION.txt in this directory).
#pragma once

#include <windows.h> // HMODULE only; no other Windows/D3D/ImGui types cross this interface
#include "overlay_types.h" // plain structs: tags, chart, land mask

#ifndef OVERLAY_API
#define OVERLAY_API
#endif

#ifdef __cplusplus
extern "C" {
#endif

// Configuration. Use Overlay_DefaultConfig() to fill defaults, then override fields.
// Defaults are documented per field; Overlay_Init() sanitises/clamps all values.
typedef struct OverlayConfig {
    int          enabled;          // default 1. 0 => inert: Overlay_Init returns false, nothing is hooked.
    float        notice_x_pct;     // default 0.02. Fraction of backbuffer width (0..1). <= 0.5: left edge
                                   //               anchor at x_pct*W; > 0.5: right edge anchor (box right
                                   //               edge placed at x_pct*W, e.g. 0.98 = top-right).
    float        notice_y_pct;     // default 0.10. Fraction of backbuffer height from the top (0..1).
    float        font_scale;       // default 1.5. Text size multiplier (ImGui style.FontScaleMain; the module
                                   //               also multiplies by 1.25 when backbuffer height >= 1400).
    int          max_notices;      // default 8. Active notices shown at once, clamped 1..32 (newest kept;
                                   //               oldest active notice is evicted to make room).
    float        default_seconds;  // default 4.0. Full-opacity display time used when PushNotice seconds<=0
                                   //               (clamped 0.05..3600).
    float        fade_seconds;     // default 0.5. Fade-out time after the full-opacity time (clamped 0..60);
                                   //               a notice is removed at (seconds + fade_seconds).
    int          panel_toggle_vk;  // default VK_F10 (0x79). Polled with GetAsyncKeyState() in Present, only
                                   //               counted while the game window is foreground; edge-triggered
                                   //               toggle of panel visibility. 0 disables the hotkey.
    const char*  font_path;        // default NULL. Optional .ttf file path (copied during Overlay_Init; the
                                   //               caller's pointer is not retained). NULL or missing file =>
                                   //               built-in Dear ImGui vector default font (ProggyForever).
    int          debug_log;        // default 0. 1 => OutputDebugStringA("[aclc-overlay] ...") diagnostics.
} OverlayConfig;

// Read-only status snapshot for host-side journal lines. Filled by Overlay_GetStatus().
typedef struct OverlayStatus {
    unsigned int size;                 // sizeof(OverlayStatus), written by Overlay_GetStatus
    int          initialized;          // 1 while Overlay_Init succeeded and Overlay_Shutdown not called
    int          capture_patched;      // 1 if IAT 0x01E3A618 verified == dxgi!CreateDXGIFactory1 and patched
    int          factory_hooked;       // 1 if factory CreateSwapChain (and factory2 CreateSwapChainForHwnd
                                       //               when the object supports IDXGIFactory2) was wrapped
    int          swapchain_hooked;     // 1 if swapchain vt[8] Present + vt[13] ResizeBuffers were patched
    int          imgui_ready;          // 1 once ImGui context + ImGui_ImplDX11 + backbuffer RTV are live
    int          present_seen;         // 1 once our Present hook ran for the tracked swapchain
    int          self_disabled;        // 1 if the overlay disabled itself after exception/device failure
    unsigned int present_count;        // frames where our Present hook ran for the tracked swapchain
    unsigned int notices_shown;        // notices activated from the pending queue
    unsigned int notices_hidden;       // notices expired/evicted
    unsigned int notices_dropped;      // PushNotice calls dropped (queue full or empty text)
    unsigned int swapchain_create_count;
    unsigned int resize_buffers_count;
    unsigned int seh_exception_code;   // SEH exception code that caused self-disable (0 if none)
    char         last_error[160];      // last init failure / self-disable reason ("" if none)
    unsigned int swapchain_adopted;   // N20c: times the overlay moved to the chain the game really presents
} OverlayStatus;

// Fills *cfg with the documented defaults above (no-op if cfg is NULL).
OVERLAY_API void Overlay_DefaultConfig(OverlayConfig* cfg);

// Idempotent initialisation. Copies cfg (NULL => defaults), verifies that IAT slot 0x01E3A618 holds
// dxgi!CreateDXGIFactory1 = GetProcAddress(GetModuleHandleA("dxgi.dll"), "CreateDXGIFactory1"), patches
// the slot so the first factory's CreateSwapChain is wrapped, and returns. Makes no engine calls.
// Recommended call site: plugin worker thread, once the exe gate is MATCH, as early as possible
// (before the game creates its swap chain). Returns true if initialised (or already initialised);
// false if disabled/inert/mismatch (nothing is hooked; reason via Overlay_GetLastError/GetStatus).
OVERLAY_API bool Overlay_Init(HMODULE selfModule, const OverlayConfig* cfg);

// Restores the patched IAT/vtable slots when they still hold our pointers, and tears down ImGui when
// it is safe to do so (not inside Present). Harmless no-op if not initialised. After Shutdown,
// Overlay_Init may be called again.
OVERLAY_API void Overlay_Shutdown();

// Thread-safe; copies text; callable from any thread. Enqueues a notice for the next Present.
// Bounded pending queue (32 entries): when full the new notice is dropped and counted in
// notices_dropped. Text is truncated to 191 bytes; control characters become spaces.
// seconds <= 0 uses default_seconds. color_rgb is 0xRRGGBB (0 => 0xFFFFFF white). The notice is fully
// opaque for `seconds`, then fades out over fade_seconds, then is removed.
// Before Overlay_Init / after a failed init / after Shutdown the notice is only stored in the bounded
// queue (nothing is drawn).
OVERLAY_API void Overlay_PushNotice(const char* text, float seconds, unsigned int color_rgb);

// Panel content; thread-safe snapshot swaps (max 64 lines, each truncated to 159 bytes, control chars
// become spaces). The panel itself is only drawn while panel visibility is on.
//  - Overlay_PanelClear(): clears the title and all lines (visibility unchanged).
//  - Overlay_PanelSetTitle(): sets the panel title (NULL/"" => default title at draw time).
//  - Overlay_PanelAddLine(): appends one line (ignored when 64 lines are already stored).
//  - Overlay_PanelSetLines(): replaces all lines (lines==NULL or count<=0 clears lines; count clamped
//    to 64; NULL entries become empty lines). The title is unchanged.
OVERLAY_API void Overlay_PanelClear();
OVERLAY_API void Overlay_PanelSetTitle(const char* title);
OVERLAY_API void Overlay_PanelAddLine(const char* text);
OVERLAY_API void Overlay_PanelSetLines(const char* const* lines, int count);

// Panel visibility; thread-safe. Also toggled by the edge-triggered panel_toggle_vk poll in Present.
// Panel starts hidden on every successful Overlay_Init.
OVERLAY_API void Overlay_TogglePanel();
OVERLAY_API void Overlay_SetPanelVisible(int visible);
OVERLAY_API int  Overlay_IsPanelVisible();

// Name tags over ships (N20). Copied; thread-safe; call once per game frame. Drawn only while fresh: a set older than 250 ms
// is not drawn (loading screens, pause). n = 0 clears.
OVERLAY_API void Overlay_SetTags(const OverlayTag* tags, int n);
// Sea chart shown in the panel above its lines while chart->on. NULL hides it. The land mask is optional (w = 0: none).
OVERLAY_API void Overlay_SetChart(const OverlayChart* chart);
OVERLAY_API void Overlay_SetLandMask(const OverlayMask* mask);
// Test evidence: write the next presented frame, overlay included, to a 24-bit BMP. Overlay_ShotState: 0 idle, 1 pending,
// 2 written, <0 failed (set back to 0 by the next request).
OVERLAY_API void Overlay_RequestShot(const wchar_t* bmpPath);
OVERLAY_API int  Overlay_ShotState();
// N29o: worker thread; no picture of the game was seen: take the two slots from a swap chain of our own. 1 done, 0 not possible now, -1 exception.
OVERLAY_API int  Overlay_LateAttach();

// Read-only state queries; thread-safe.
// N29r. Overlay_Hold(1): nothing of ours touches the graphics card until Overlay_Hold(0) (a boarding is going on); notices wait.
// Overlay_Frames: pictures that went through the Present hook, whatever the drawing's state. Overlay_Describe: that state in text, safe from any thread.
OVERLAY_API void Overlay_Hold(int on);
OVERLAY_API LONG Overlay_Frames();
OVERLAY_API void Overlay_Describe(char* out, size_t cap);
OVERLAY_API bool Overlay_IsInitialized();
OVERLAY_API bool Overlay_IsPresentSeen();      // true once our Present hook ran for the tracked swapchain
OVERLAY_API bool Overlay_IsImGuiReady();       // true once ImGui context + DX11 backend + RTV exist
OVERLAY_API int  Overlay_PendingNoticeCount(); // notices waiting for the next Present (0..32)
OVERLAY_API int  Overlay_GetPanelLineCount();  // lines in the panel snapshot (0..64)
OVERLAY_API bool Overlay_GetStatus(OverlayStatus* out); // false if out == NULL
OVERLAY_API const char* Overlay_GetLastError(); // "" if none; static buffer, copy promptly

#ifdef __cplusplus
} // extern "C"
#endif
