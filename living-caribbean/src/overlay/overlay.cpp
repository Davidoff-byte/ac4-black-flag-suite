// AC4 Living Caribbean - self-contained in-ASI notice + panel overlay module (TASK OVERLAY-P5).
//
// Capture path (source-pattern port from the live-proven prior art
// D:\Work\gh\ac4-black-flag-suite\graphics\src\overlay.cpp; no prior-art code linked or reused as a
// binary, no dependency on AC4Gfx.asi / Community Patches):
//   - IAT slot __imp_CreateDXGIFactory1 = 0x01E3A618 (static VA in AC4BFSP.exe, non-ASLR image base
//     0x400000). Overlay_Init() runtime-checks that the slot holds
//     GetProcAddress(GetModuleHandleA("dxgi.dll"), "CreateDXGIFactory1") before patching; on mismatch
//     it does not patch and returns false (fail closed).
//   - factory vtable[10] CreateSwapChain wrapped (plus vtable[15] CreateSwapChainForHwnd if the factory
//     object also supports IDXGIFactory2) -> swap chain vtable[8] Present, [13] ResizeBuffers patched.
//     (Indices checked against the Windows SDK x86 headers: IDXGISwapChain Present=8, ResizeBuffers=13;
//      IDXGIFactory CreateSwapChain=10; IDXGIFactory2 CreateSwapChainForHwnd=15.)
//   - Dear ImGui 1.92.6 context + ImGui_ImplDX11 backend are created lazily on the first Present that
//     actually has something to draw (pending/active notice or visible panel). Own RTV from the
//     swap chain back buffer (ID3D11Device via IDXGISwapChain::GetDevice); the game's render target /
//     depth-stencil bindings are saved and restored around ImGui_ImplDX11_RenderDrawData (which also
//     restores the other D3D11 pipeline state it touches).
//   - Present runs inside __try/__except (SafeOnPresent); any exception disables the overlay (self
//     disabled, error recorded) and the game continues untouched.
//   - Notice-only mode captures NO input: no WNDPROC subclass, no DirectInput hooking. The only input
//     call is GetAsyncKeyState(panel_toggle_vk) for the optional panel hotkey.
//
// Threading: notice queue + panel snapshot are guarded by an SRWLOCK; Present-thread-only state
// (active notices, RTV, ImGui context, device) is touched only inside OnPresent / Shutdown.
#include "overlay_api.h"

#include <windows.h>
#include <d3d11.h>
#include <dxgi.h>
#include <dxgi1_2.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "imgui/imgui.h"
#include "imgui/backends/imgui_impl_dx11.h"
#include "overlay_sea.h"

namespace {

// ---------------------------------------------------------------------------------------------
// Constants
// ---------------------------------------------------------------------------------------------
void** const kIatCreateDXGIFactory1 = (void**)0x01E3A618; // __imp_CreateDXGIFactory1 in AC4BFSP.exe

const UINT kVtSwapChainPresent = 8;        // IDXGISwapChain::Present
const UINT kVtSwapChainResizeBuffers = 13; // IDXGISwapChain::ResizeBuffers
const UINT kVtFactoryCreateSwapChain = 10; // IDXGIFactory::CreateSwapChain
const UINT kVtFactory2CreateForHwnd = 15;  // IDXGIFactory2::CreateSwapChainForHwnd

const int kPendingCap = 32;     // pending notice ring (PushNotice -> Present)
const int kActiveCapMax = 32;   // hard cap of active notices (max_notices is clamped to this)
const int kNoticeTextCap = 192; // 191 chars + NUL
const int kPanelTitleCap = 96;
const int kPanelMaxLines = 64;
const int kPanelLineCap = 160;

enum {
    ST_UNINIT = 0,
    ST_INITING = 1,
    ST_ACTIVE = 2,
    ST_SHUTDOWN = 4
};

// ---------------------------------------------------------------------------------------------
// Config + shared state
// ---------------------------------------------------------------------------------------------
// Must match Overlay_DefaultConfig().
OverlayConfig g_cfg = { 1, 0.02f, 0.10f, 1.5f, 8, 4.0f, 0.5f, VK_F10, nullptr, 0 };
char g_fontPath[260] = { 0 };

volatile LONG g_state = ST_UNINIT;
volatile LONG g_failed = 0;        // runtime self-disable (exception / device failure)
volatile LONG g_selfDisabled = 0;  // sticky status flag
volatile LONG g_shutdown = 0;
volatile LONG g_iatPatched = 0;
volatile LONG g_factoryHooked = 0;
volatile LONG g_factory2Hooked = 0;
volatile LONG g_scVtHooked = 0;
volatile LONG g_imguiReady = 0;
volatile LONG g_presentSeen = 0;
volatile LONG g_presentCount = 0;
// N29r: what the hook sees, kept apart from whether we draw
volatile LONG g_allPresents = 0, g_hold = 0, g_heldFrames = 0, g_rtvStale = 0, g_stage = 0, g_drawTid = 0, g_presentTid = 0, g_tidChanges = 0, g_otherThread = 0, g_oldTags = 0, g_drawn = 0;
volatile LONG g_lastHr = 0, g_badHr = 0, g_badHrN = 0, g_removedWhy = 0, g_longestMs = 0; volatile DWORD g_stageAt = 0;
enum { S_OUTSIDE = 0, S_FOLLOW, S_DRAW, S_PRESENT, S_RESIZE };
void Stage(LONG s) { g_stageAt = GetTickCount(); InterlockedExchange(&g_stage, s); }
volatile LONG g_adoptCount = 0;   // times the overlay moved to the chain the game presents
volatile LONG g_swapchainCreateCount = 0;
volatile LONG g_resizeCount = 0;
volatile LONG g_noticesShown = 0;
volatile LONG g_noticesHidden = 0;
volatile LONG g_noticesDropped = 0;
volatile LONG g_exceptionCode = 0;
volatile LONG g_panelVisible = 0;
volatile LONG g_keyWas = 0;
volatile LONG g_inPresent = 0;
volatile LONG g_ctxSwapped = 0;

LARGE_INTEGER g_qpf = {};
long long g_qpcLast = 0;
bool g_hasLastQpc = false;

// Guarded by g_dataLock.
SRWLOCK g_dataLock = SRWLOCK_INIT;
char g_lastError[160] = { 0 };

struct PendingNotice {
    char text[kNoticeTextCap];
    float seconds;
    unsigned int color;
};
PendingNotice g_pending[kPendingCap];
int g_pendingHead = 0;
int g_pendingCount = 0;

char g_panelTitle[kPanelTitleCap] = { 0 };
char g_panelLines[kPanelMaxLines][kPanelLineCap];
int g_panelLineCount = 0;
OverlayTag g_tags[OVERLAY_TAGS_MAX];
int g_tagCount = 0;
DWORD g_tagTick = 0;
OverlayChart g_chart = {};
OverlayMask g_mask = {};
wchar_t g_shotPath[MAX_PATH * 2] = {};
volatile LONG g_shot = 0;   // 0 idle, 1 pending, 2 written, <0 failed

// Present-thread-only state.
struct ActiveNotice {
    char text[kNoticeTextCap];
    float seconds;
    unsigned int color;
    long long startQpc;
};
ActiveNotice g_active[kActiveCapMax];
int g_activeCount = 0;

typedef HRESULT(WINAPI* CreateDXGIFactory1_t)(REFIID, void**);
typedef HRESULT(STDMETHODCALLTYPE* CreateSwapChain_t)(IDXGIFactory*, IUnknown*, DXGI_SWAP_CHAIN_DESC*, IDXGISwapChain**);
typedef HRESULT(STDMETHODCALLTYPE* CreateSwapChainForHwnd_t)(IDXGIFactory2*, IUnknown*, HWND, const DXGI_SWAP_CHAIN_DESC1*,
                                                              const DXGI_SWAP_CHAIN_FULLSCREEN_DESC*, IDXGIOutput*,
                                                              IDXGISwapChain1**);
typedef HRESULT(STDMETHODCALLTYPE* Present_t)(IDXGISwapChain*, UINT, UINT);
typedef HRESULT(STDMETHODCALLTYPE* ResizeBuffers_t)(IDXGISwapChain*, UINT, UINT, UINT, DXGI_FORMAT, UINT);

CreateDXGIFactory1_t o_CreateFactory1 = nullptr;
CreateSwapChain_t o_CreateSwapChain = nullptr;
CreateSwapChainForHwnd_t o_CreateSwapChainForHwnd = nullptr;
Present_t o_Present = nullptr;
ResizeBuffers_t o_ResizeBuffers = nullptr;

IDXGISwapChain* volatile g_sc = nullptr;
HWND g_hwnd = nullptr;
void** g_factoryVt = nullptr;
void** g_factory2Vt = nullptr;
void** g_scVt = nullptr;

ID3D11RenderTargetView* g_rtv = nullptr;
ID3D11Device* g_imguiDev = nullptr;   // raw; the ImGui DX11 backend AddRefs the device itself
ImGuiContext* g_imguiCtx = nullptr;
bool g_backendUp = false;
ImGuiContext* g_prevCtx = nullptr;    // context that was current before we switched to ours
ID3D11Device* g_frameDev = nullptr;   // our per-frame AddRef'd device/context (released in filter on SEH)
ID3D11DeviceContext* g_frameCtx = nullptr;

// ---------------------------------------------------------------------------------------------
// Small helpers
// ---------------------------------------------------------------------------------------------
void CopySanitized(char* dst, size_t cap, const char* src, bool keepTab = false)
{
    if (!dst || cap == 0) return;
    dst[0] = 0;
    if (!src) return;
    size_t i = 0;
    for (; src[i] != 0 && i + 1 < cap; ++i) {
        const unsigned char c = (unsigned char)src[i];
        dst[i] = ((c < 0x20 && !(keepTab && c == '\t')) || c == 0x7F) ? ' ' : (char)c;   // N20f: a panel line's tab starts its right-hand column
    }
    dst[i] = 0;
}

float ClampF(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
int ClampI(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }
bool IsFiniteF(float v) { return (v == v) && v > -1.0e30f && v < 1.0e30f; }

void SanitizeConfig(OverlayConfig* c)
{
    if (!IsFiniteF(c->notice_x_pct)) c->notice_x_pct = 0.02f;
    if (!IsFiniteF(c->notice_y_pct)) c->notice_y_pct = 0.10f;
    if (!IsFiniteF(c->font_scale)) c->font_scale = 1.5f;
    if (!IsFiniteF(c->default_seconds)) c->default_seconds = 4.0f;
    if (!IsFiniteF(c->fade_seconds)) c->fade_seconds = 0.5f;
    c->notice_x_pct = ClampF(c->notice_x_pct, 0.0f, 1.0f);
    c->notice_y_pct = ClampF(c->notice_y_pct, 0.0f, 1.0f);
    c->font_scale = ClampF(c->font_scale, 0.25f, 8.0f);
    c->max_notices = ClampI(c->max_notices, 1, kActiveCapMax);
    c->default_seconds = ClampF(c->default_seconds, 0.05f, 3600.0f);
    c->fade_seconds = ClampF(c->fade_seconds, 0.0f, 60.0f);
    if (c->panel_toggle_vk < 0 || c->panel_toggle_vk > 0xFF) c->panel_toggle_vk = 0;
    c->enabled = c->enabled ? 1 : 0;
    c->debug_log = c->debug_log ? 1 : 0;
    c->font_path = nullptr; // copied into g_fontPath; caller pointer never retained
}

void DebugLog(const char* fmt, ...)
{
    if (!g_cfg.debug_log) return;
    char msg[384];
    va_list ap;
    va_start(ap, fmt);
    _vsnprintf_s(msg, sizeof(msg), _TRUNCATE, fmt, ap);
    va_end(ap);
    char line[448];
    _snprintf_s(line, sizeof(line), _TRUNCATE, "[aclc-overlay] %s\n", msg);
    OutputDebugStringA(line);
}

void SetError(const char* fmt, ...)
{
    char msg[160];
    va_list ap;
    va_start(ap, fmt);
    _vsnprintf_s(msg, sizeof(msg), _TRUNCATE, fmt, ap);
    va_end(ap);
    AcquireSRWLockExclusive(&g_dataLock);
    strncpy_s(g_lastError, sizeof(g_lastError), msg, _TRUNCATE);
    ReleaseSRWLockExclusive(&g_dataLock);
    DebugLog("error: %s", msg);
}

void ClearError()
{
    AcquireSRWLockExclusive(&g_dataLock);
    g_lastError[0] = 0;
    ReleaseSRWLockExclusive(&g_dataLock);
}

// SEH-guarded pointer read (no local objects with destructors in functions containing __try).
bool SafeReadPtr(const void* addr, void** out)
{
    __try {
        *out = *(void* volatile*)addr;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        if (out) *out = nullptr;
        return false;
    }
}

// Patches one vtable/IAT slot; verifies the write landed. Fails closed (returns false) if the slot is
// unreadable or VirtualProtect fails. *orig (if non-NULL) receives the previous value.
bool PatchSlot(void** vt, unsigned int index, void* fn, void** orig)
{
    if (!vt || !fn) return false;
    void* cur = nullptr;
    if (!SafeReadPtr(&vt[index], &cur)) return false;
    DWORD oldProt = 0;
    if (!VirtualProtect(&vt[index], sizeof(void*), PAGE_EXECUTE_READWRITE, &oldProt)) return false;
    if (orig) *orig = cur;
    vt[index] = fn;
    DWORD tmp = 0;
    VirtualProtect(&vt[index], sizeof(void*), oldProt, &tmp);
    void* now = nullptr;
    if (!SafeReadPtr(&vt[index], &now)) return false;
    return now == fn;
}

// Restores one slot only if it still holds our hook pointer (so we never clobber another mod's hook).
bool RestoreSlot(void** vt, unsigned int index, void* expectedOurs, void* original)
{
    if (!vt || !expectedOurs || !original) return false;
    void* cur = nullptr;
    if (!SafeReadPtr(&vt[index], &cur)) return false;
    if (cur != expectedOurs) return false;
    DWORD oldProt = 0;
    if (!VirtualProtect(&vt[index], sizeof(void*), PAGE_EXECUTE_READWRITE, &oldProt)) return false;
    vt[index] = original;
    DWORD tmp = 0;
    VirtualProtect(&vt[index], sizeof(void*), oldProt, &tmp);
    return true;
}

long long QpcNow()
{
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    return t.QuadPart;
}

float QpcElapsedSec(long long start, long long now)
{
    long long f = g_qpf.QuadPart;
    if (f <= 0) f = 1;
    return (float)((double)(now - start) / (double)f);
}

// ---------------------------------------------------------------------------------------------
// Hook forward declarations
// ---------------------------------------------------------------------------------------------
HRESULT WINAPI h_CreateDXGIFactory1(REFIID riid, void** pp);
HRESULT STDMETHODCALLTYPE h_CreateSwapChain(IDXGIFactory* fac, IUnknown* dev, DXGI_SWAP_CHAIN_DESC* d, IDXGISwapChain** out);
HRESULT STDMETHODCALLTYPE h_CreateSwapChainForHwnd(IDXGIFactory2* fac, IUnknown* dev, HWND hwnd, const DXGI_SWAP_CHAIN_DESC1* d,
                                                    const DXGI_SWAP_CHAIN_FULLSCREEN_DESC* fs, IDXGIOutput* ro,
                                                    IDXGISwapChain1** out);
HRESULT STDMETHODCALLTYPE h_Present(IDXGISwapChain* sc, UINT sync, UINT flags);
HRESULT STDMETHODCALLTYPE h_ResizeBuffers(IDXGISwapChain* sc, UINT n, UINT w, UINT h, DXGI_FORMAT f, UINT fl);

// ---------------------------------------------------------------------------------------------
// ImGui backend lifecycle (Present thread only)
// ---------------------------------------------------------------------------------------------
// Creates our ImGui context (isolated from any other ImGui user: we save/restore the thread's current
// context around our frame) and initialises ImGui_ImplDX11. On entry the thread's current context is
// g_prevCtx; on success our context is left current for the frame (g_ctxSwapped tracks restore).
bool InitImGuiBackend(ID3D11Device* dev, ID3D11DeviceContext* ctx)
{
    IMGUI_CHECKVERSION();
    ImGuiContext* ourCtx = ImGui::CreateContext();
    if (!ourCtx) {
        ImGui::SetCurrentContext(g_prevCtx);
        return false;
    }
    g_imguiCtx = ourCtx;
    InterlockedExchange(&g_ctxSwapped, (g_prevCtx != ourCtx) ? 1 : 0);

    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.LogFilename = nullptr;
    io.MouseDrawCursor = false;
    io.ConfigFlags = 0;
    ImGui::StyleColorsDark();
    ImGuiStyle& st = ImGui::GetStyle();
    st.WindowRounding = 6.0f;
    st.WindowBorderSize = 1.0f;
    st.Alpha = 0.95f;

    // Optional TTF, else the embedded scalable Dear ImGui default font (13 px base; scaled per frame
    // via style.FontScaleMain).
    ImFont* font = nullptr;
    if (g_fontPath[0] && GetFileAttributesA(g_fontPath) != INVALID_FILE_ATTRIBUTES) {
        ImFontConfig fc;
        fc.SizePixels = 14.0f;
        fc.Flags |= ImFontFlags_NoLoadError; // return NULL instead of asserting on a bad TTF
        font = io.Fonts->AddFontFromFileTTF(g_fontPath, 14.0f, &fc);
    }
    if (!font) {   // the clean Windows sans nearest to the game's own menu face
        char win[MAX_PATH] = {}, ttf[MAX_PATH + 40];
        GetWindowsDirectoryA(win, MAX_PATH);
        static const char* const kFaces[3] = { "seguisb.ttf", "segoeui.ttf", "arial.ttf" };
        for (const char* name : kFaces) {
            _snprintf_s(ttf, sizeof(ttf), _TRUNCATE, "%s\\Fonts\\%s", win, name);
            if (GetFileAttributesA(ttf) == INVALID_FILE_ATTRIBUTES) continue;
            ImFontConfig fc;
            fc.SizePixels = 13.0f;
            fc.Flags |= ImFontFlags_NoLoadError;
            font = io.Fonts->AddFontFromFileTTF(ttf, 13.0f, &fc);
            if (font) break;
        }
    }
    if (!font) {
        ImFontConfig fc;
        fc.SizePixels = 13.0f;
        font = io.Fonts->AddFontDefaultVector(&fc);
        if (!font) font = io.Fonts->AddFontDefault();
    }
    if (font) io.FontDefault = font;

    if (!ImGui_ImplDX11_Init(dev, ctx)) {
        ImGui::DestroyContext(ourCtx);
        g_imguiCtx = nullptr;
        InterlockedExchange(&g_ctxSwapped, 0);
        ImGui::SetCurrentContext(g_prevCtx);
        return false;
    }
    g_imguiDev = dev;
    g_backendUp = true;
    InterlockedExchange(&g_imguiReady, 1);
    DebugLog("imgui ready (ImGui %s, ImGui_ImplDX11)", IMGUI_VERSION);
    return true;
}

void DestroyImGuiBackend()
{
    ImGuiContext* our = g_imguiCtx;
    if (!our) {
        g_backendUp = false;
        g_imguiDev = nullptr;
        InterlockedExchange(&g_imguiReady, 0);
        return;
    }
    ImGuiContext* cur = ImGui::GetCurrentContext();
    ImGui::SetCurrentContext(our);
    if (g_backendUp) {
        ImGui_ImplDX11_Shutdown();
        g_backendUp = false;
    }
    ImGui::DestroyContext(our);
    g_imguiCtx = nullptr;
    g_imguiDev = nullptr;
    InterlockedExchange(&g_imguiReady, 0);
    ImGui::SetCurrentContext(cur == our ? g_prevCtx : cur);
}

// ---------------------------------------------------------------------------------------------
// Present rendering (inside SEH: SafeOnPresent)
// ---------------------------------------------------------------------------------------------
void MarkSelfDisabled(const char* msg)
{
    InterlockedExchange(&g_failed, 1);
    InterlockedExchange(&g_selfDisabled, 1);
    InterlockedExchange(&g_panelVisible, 0);
    SetError("%s", msg);
}

void DrawNotices(ImDrawList* fg, ImFont* font, float fontSize, float W, float H, long long now)
{
    const float padX = fontSize * 0.65f;
    const float padY = fontSize * 0.35f;
    const float accentW = fontSize * 0.18f > 3.0f ? fontSize * 0.18f : 3.0f;
    const float gap = fontSize * 0.35f;
    const float rounding = fontSize * 0.25f;
    const float border = fontSize * 0.06f > 1.0f ? fontSize * 0.06f : 1.0f;
    float xPct = g_cfg.notice_x_pct;
    const bool band = xPct > 0.35f && xPct < 0.65f;
    if (band && Overlay_IsPanelVisible()) xPct = 0.29f;   // over the menu column, left of the panel
    const float fade = g_cfg.fade_seconds;

    float y = g_cfg.notice_y_pct * H;
    if (y < 0.0f) y = 0.0f;
    if (y > H) y = H;

    int out = 0;
    for (int i = 0; i < g_activeCount; ++i) {
        const ActiveNotice& n = g_active[i];
        const float age = QpcElapsedSec(n.startQpc, now);
        const bool expired = (fade <= 0.0f) ? (age >= n.seconds) : (age >= n.seconds + fade);
        if (expired) {
            InterlockedIncrement(&g_noticesHidden);
            DebugLog("notice hidden age=%.3fs text='%s'", (double)age, n.text);
            continue;
        }
        float alpha = 1.0f;
        if (fade > 0.0f && age > n.seconds) {
            alpha = 1.0f - (age - n.seconds) / fade;
            if (alpha < 0.0f) alpha = 0.0f;
            if (alpha > 1.0f) alpha = 1.0f;
        }
        // Compact still-active notices in place.
        if (out != i) g_active[out] = g_active[i];
        const ActiveNotice& a = g_active[out];
        ++out;

        if (band) {
            // N20e: centred, on a dark band that fades out to both sides like the game's own money line. The old box at the top
            // left lay over the health bar and the objective (N20-S2 frame "resolved").
            float fs = fontSize; ImVec2 cs = font->CalcTextSizeA(fs, 1.0e9f, 0.0f, a.text);
            const float room = xPct < 0.35f ? W * 0.46f : W * 0.86f;
            if (cs.x > room) { fs *= room / cs.x; cs = font->CalcTextSizeA(fs, 1.0e9f, 0.0f, a.text); }
            const float in = age < 0.25f ? age / 0.25f : 1.0f, al = alpha * in;
            const float cx = xPct * W, half = cs.x * 0.5f + fs * 2.6f, bh = cs.y + padY * 1.3f, mid = cs.x * 0.5f;
            const ImU32 dark = IM_COL32(8, 18, 24, (int)(200.0f * al + 0.5f)), none = IM_COL32(8, 18, 24, 0);
            fg->AddRectFilledMultiColor(ImVec2(cx - half, y), ImVec2(cx - mid, y + bh), none, dark, dark, none);
            fg->AddRectFilled(ImVec2(cx - mid, y), ImVec2(cx + mid, y + bh), dark);
            fg->AddRectFilledMultiColor(ImVec2(cx + mid, y), ImVec2(cx + half, y + bh), dark, none, none, dark);
            const ImVec2 tp(cx - mid, y + padY * 0.65f);
            fg->AddText(font, fs, ImVec2(tp.x + 1.0f, tp.y + 1.0f), IM_COL32(0, 0, 0, (int)(200.0f * al + 0.5f)), a.text);
            fg->AddText(font, fs, tp, IM_COL32((a.color >> 16) & 0xFFu, (a.color >> 8) & 0xFFu, a.color & 0xFFu, (int)(255.0f * al + 0.5f)), a.text);
            y += bh + gap * 0.5f;
            continue;
        }
        const ImVec2 ts = font->CalcTextSizeA(fontSize, 1.0e9f, 0.0f, a.text);
        const float boxW = accentW + padX + ts.x + padX;
        const float textH = ts.y > fontSize ? ts.y : fontSize;
        const float boxH = textH + padY * 2.0f + fontSize * 0.15f; // small extra room for descenders
        float x = xPct * W;
        if (xPct > 0.5f) x -= boxW; // right-edge anchor
        if (x < 0.0f) x = 0.0f;
        if (boxW < W && x + boxW > W) x = W - boxW;

        const float top = y;
        const float bot = y + boxH;
        const unsigned int rgb = a.color;
        const int r = (int)((rgb >> 16) & 0xFFu);
        const int g = (int)((rgb >> 8) & 0xFFu);
        const int b = (int)(rgb & 0xFFu);
        const ImU32 bgCol = IM_COL32(10, 12, 16, (int)(190.0f * alpha + 0.5f));
        const ImU32 borderCol = IM_COL32(r, g, b, (int)(210.0f * alpha + 0.5f));
        const ImU32 accentCol = IM_COL32(r, g, b, (int)(255.0f * alpha + 0.5f));
        const ImU32 textCol = IM_COL32(r, g, b, (int)(255.0f * alpha + 0.5f));

        fg->AddRectFilled(ImVec2(x, top), ImVec2(x + boxW, bot), bgCol, rounding);
        fg->AddRect(ImVec2(x, top), ImVec2(x + boxW, bot), borderCol, rounding, ImDrawFlags_None, border);
        fg->AddRectFilled(ImVec2(x, top), ImVec2(x + accentW, bot), accentCol, rounding, ImDrawFlags_RoundCornersLeft);
        fg->AddText(font, fontSize, ImVec2(x + accentW + padX, top + padY), textCol, a.text);

        y = bot + gap;
    }
    g_activeCount = out;
}

// Snapshot buffers for the panel (Present thread only; static to keep them off the stack).
char s_panelTitleSnap[kPanelTitleCap];
char s_panelLinesSnap[kPanelMaxLines][kPanelLineCap];
int s_panelLineCountSnap = 0;
OverlayChart s_chartSnap;
OverlayTag s_tagSnap[OVERLAY_TAGS_MAX];

void DrawPanel(float W, float H)
{
    AcquireSRWLockShared(&g_dataLock);
    memcpy(s_panelTitleSnap, g_panelTitle, sizeof(s_panelTitleSnap));
    s_panelLineCountSnap = g_panelLineCount;
    if (s_panelLineCountSnap > 0) {
        memcpy(s_panelLinesSnap, g_panelLines, (size_t)s_panelLineCountSnap * (size_t)kPanelLineCap);
    }
    s_chartSnap = g_chart;
    ReleaseSRWLockShared(&g_dataLock);

    seaui::DrawPage(ImGui::GetBackgroundDrawList(), ImGui::GetFont(), s_panelTitleSnap[0] ? s_panelTitleSnap : "living caribbean",
                    s_panelLinesSnap, s_panelLineCountSnap, &s_chartSnap, &g_mask, W, H);
}

// 24-bit BMP of the back buffer as it is now (the game's frame with our overlay on it). Test evidence only.
int WriteShot(IDXGISwapChain* sc, ID3D11Device* dev, ID3D11DeviceContext* ctx, const wchar_t* path)
{
    ID3D11Texture2D* bb = nullptr;
    if (FAILED(sc->GetBuffer(0, __uuidof(ID3D11Texture2D), (void**)&bb)) || !bb) return -1;
    D3D11_TEXTURE2D_DESC d = {};
    bb->GetDesc(&d);
    const int kind = (d.Format == DXGI_FORMAT_R8G8B8A8_UNORM || d.Format == DXGI_FORMAT_R8G8B8A8_UNORM_SRGB || d.Format == DXGI_FORMAT_R8G8B8A8_TYPELESS) ? 1 :
                     (d.Format == DXGI_FORMAT_B8G8R8A8_UNORM || d.Format == DXGI_FORMAT_B8G8R8A8_UNORM_SRGB || d.Format == DXGI_FORMAT_B8G8R8A8_TYPELESS) ? 2 :
                     (d.Format == DXGI_FORMAT_R10G10B10A2_UNORM) ? 3 : 0;
    if (!kind || d.SampleDesc.Count != 1) { bb->Release(); return -2; }
    D3D11_TEXTURE2D_DESC sd = d;
    sd.MipLevels = 1; sd.ArraySize = 1; sd.Usage = D3D11_USAGE_STAGING; sd.BindFlags = 0; sd.CPUAccessFlags = D3D11_CPU_ACCESS_READ; sd.MiscFlags = 0;
    ID3D11Texture2D* st = nullptr;
    if (FAILED(dev->CreateTexture2D(&sd, nullptr, &st)) || !st) { bb->Release(); return -3; }
    ctx->CopyResource(st, bb);
    bb->Release();
    D3D11_MAPPED_SUBRESOURCE m = {};
    if (FAILED(ctx->Map(st, 0, D3D11_MAP_READ, 0, &m))) { st->Release(); return -4; }
    int r = -5;
    FILE* f = nullptr;
    const UINT row = (d.Width * 3 + 3) & ~3u;
    unsigned char* line = (unsigned char*)malloc(row);
    if (line && !_wfopen_s(&f, path, L"wb") && f) {
        BITMAPFILEHEADER fh = {}; BITMAPINFOHEADER ih = {};
        fh.bfType = 0x4D42; fh.bfOffBits = sizeof(fh) + sizeof(ih); fh.bfSize = fh.bfOffBits + row * d.Height;
        ih.biSize = sizeof(ih); ih.biWidth = (LONG)d.Width; ih.biHeight = (LONG)d.Height; ih.biPlanes = 1; ih.biBitCount = 24;
        fwrite(&fh, sizeof(fh), 1, f); fwrite(&ih, sizeof(ih), 1, f);
        memset(line, 0, row);
        for (UINT y = 0; y < d.Height; ++y) {
            const unsigned char* s = (const unsigned char*)m.pData + (size_t)(d.Height - 1 - y) * m.RowPitch;
            for (UINT x = 0; x < d.Width; ++x) {
                unsigned char* o = line + x * 3;
                if (kind == 1) { o[0] = s[x * 4 + 2]; o[1] = s[x * 4 + 1]; o[2] = s[x * 4]; }
                else if (kind == 2) { o[0] = s[x * 4]; o[1] = s[x * 4 + 1]; o[2] = s[x * 4 + 2]; }
                else { const unsigned v = *(const unsigned*)(s + x * 4); o[2] = (unsigned char)((v >> 2) & 255); o[1] = (unsigned char)((v >> 12) & 255); o[0] = (unsigned char)((v >> 22) & 255); }
            }
            fwrite(line, row, 1, f);
        }
        r = ferror(f) ? -6 : 2;
        fclose(f);
    }
    free(line);
    ctx->Unmap(st, 0);
    st->Release();
    return r;
}

void TakeShot(IDXGISwapChain* sc, ID3D11Device* dev, ID3D11DeviceContext* ctx)
{
    wchar_t path[MAX_PATH * 2];
    AcquireSRWLockShared(&g_dataLock);
    wcscpy_s(path, g_shotPath);
    ReleaseSRWLockShared(&g_dataLock);
    InterlockedExchange(&g_shot, WriteShot(sc, dev, ctx, path));
}

void DropRtv()   // the view may be broken after a fault: a fault in here must not come through
{
    ID3D11RenderTargetView* r = g_rtv; g_rtv = nullptr;
    if (r) { __try { r->Release(); } __except (EXCEPTION_EXECUTE_HANDLER) {} }
}

// N29r: ImGui's backend empties the hull, domain and compute shaders, and binding our view alone drops the unordered access views. All of it goes back.
struct Bound {
    ID3D11RenderTargetView* rtv[8]; ID3D11DepthStencilView* dsv; ID3D11UnorderedAccessView* uav[8]; ID3D11HullShader* hs; ID3D11DomainShader* ds; ID3D11ComputeShader* cs; bool fl11;
    void Save(ID3D11Device* dev, ID3D11DeviceContext* c)
    {
        memset(this, 0, sizeof(*this)); fl11 = dev->GetFeatureLevel() >= D3D_FEATURE_LEVEL_11_0;
        if (!fl11) { c->OMGetRenderTargets(8, rtv, &dsv); return; }
        c->OMGetRenderTargetsAndUnorderedAccessViews(8, rtv, &dsv, 0, 8, uav);
        c->HSGetShader(&hs, nullptr, nullptr); c->DSGetShader(&ds, nullptr, nullptr); c->CSGetShader(&cs, nullptr, nullptr);
    }
    void Back(ID3D11DeviceContext* c)
    {
        int n = 8, u = 8; while (n > 0 && !rtv[n - 1]) --n; for (int i = 7; i >= n; --i) if (uav[i]) u = i;
        if (u < 8) { const UINT keep[8] = { ~0u, ~0u, ~0u, ~0u, ~0u, ~0u, ~0u, ~0u }; c->OMSetRenderTargetsAndUnorderedAccessViews((UINT)u, rtv, dsv, (UINT)u, (UINT)(8 - u), uav + u, keep); }
        else c->OMSetRenderTargets(8, rtv, dsv);
        if (fl11) { c->HSSetShader(hs, nullptr, 0); c->DSSetShader(ds, nullptr, 0); c->CSSetShader(cs, nullptr, 0); }
        for (int i = 0; i < 8; ++i) { if (rtv[i]) rtv[i]->Release(); if (uav[i]) uav[i]->Release(); }
        if (dsv) dsv->Release(); if (hs) hs->Release(); if (ds) ds->Release(); if (cs) cs->Release();
    }
};

void OnPresent(IDXGISwapChain* sc)
{
    if (!sc) return;
    if (InterlockedCompareExchange(&g_failed, 0, 0) != 0) return;
    if (InterlockedCompareExchange(&g_shutdown, 0, 0) != 0) return;
    if (InterlockedCompareExchange(&g_state, ST_ACTIVE, ST_ACTIVE) != ST_ACTIVE) return;
    if (sc != g_sc) return;

    InterlockedExchange(&g_presentSeen, 1);
    InterlockedIncrement(&g_presentCount);
    if (InterlockedCompareExchange(&g_hold, 0, 0)) { InterlockedIncrement(&g_heldFrames); return; }   // N29r: a boarding: no call to the card at all
    if (InterlockedExchange(&g_rtvStale, 0)) DropRtv();   // N29r: the view belongs to a chain that is no longer ours

    // Optional panel hotkey: edge-triggered poll only (no WndProc subclass, no input consumption).
    const int vk = g_cfg.panel_toggle_vk;
    if (vk > 0) {
        bool down = false; (void)vk;   // N27a: the release polls no keyboard keys
        if (down && g_hwnd && GetForegroundWindow() != g_hwnd) down = false;
        if (down && InterlockedCompareExchange(&g_keyWas, 0, 0) == 0) {
            InterlockedXor(&g_panelVisible, 1);
            DebugLog("panel %s (key 0x%X)", InterlockedCompareExchange(&g_panelVisible, 0, 0) ? "open" : "closed", vk);
        }
        InterlockedExchange(&g_keyWas, down ? 1 : 0);
    }

    // Idle fast path: nothing pending, nothing active, panel hidden -> no ImGui frame, no rendering.
    int pending = 0;
    AcquireSRWLockShared(&g_dataLock);
    pending = g_pendingCount;
    ReleaseSRWLockShared(&g_dataLock);
    const bool panelVisible = InterlockedCompareExchange(&g_panelVisible, 0, 0) != 0;
    int tagN = 0;
    if (!panelVisible) {
        AcquireSRWLockShared(&g_dataLock);
        if (g_tagCount > 0 && GetTickCount() - g_tagTick <= 250) { tagN = g_tagCount; memcpy(s_tagSnap, g_tags, sizeof(OverlayTag) * (size_t)tagN); }
        else if (g_tagCount > 0) InterlockedIncrement(&g_oldTags);
        ReleaseSRWLockShared(&g_dataLock);
    }
    const bool shot = InterlockedCompareExchange(&g_shot, 0, 0) == 1;
    if (pending == 0 && g_activeCount == 0 && !panelVisible && tagN == 0 && !shot) return;

    // N29r: the immediate context has no lock, in the game or in Community Patches. We use it only on the one thread that presents: the first drawing waits until the same
    // thread has presented 120 times in a row, and should another thread ever present after that, we never draw again.
    const LONG tid = (LONG)GetCurrentThreadId();
    if (!g_drawTid) { static LONG who = 0; static int run = 0; if (who != tid) { who = tid; run = 0; } if (++run < 120) return; InterlockedExchange(&g_drawTid, tid); }
    if (g_drawTid != tid || g_otherThread) { InterlockedExchange(&g_otherThread, 1); return; }

    DXGI_SWAP_CHAIN_DESC d = {};
    if (FAILED(sc->GetDesc(&d))) return;
    const UINT bw = d.BufferDesc.Width;
    const UINT bh = d.BufferDesc.Height;
    if (bw == 0 || bh == 0) return;
    if (!g_hwnd && d.OutputWindow) g_hwnd = d.OutputWindow;

    ID3D11Device* dev = nullptr;
    if (FAILED(sc->GetDevice(__uuidof(ID3D11Device), (void**)&dev)) || !dev) {
        MarkSelfDisabled("IDXGISwapChain::GetDevice(ID3D11Device) failed");
        return;
    }
    g_frameDev = dev;
    ID3D11DeviceContext* ctx = nullptr;
    dev->GetImmediateContext(&ctx);
    if (!ctx) {
        g_frameDev = nullptr;
        dev->Release();
        MarkSelfDisabled("ID3D11Device::GetImmediateContext failed");
        return;
    }
    g_frameCtx = ctx;

    // Device recreated (e.g. fullscreen mode switch): rebuild the backend against the new device.
    if (g_backendUp && g_imguiDev != dev) {
        if (g_rtv) { g_rtv->Release(); g_rtv = nullptr; }
        DestroyImGuiBackend();
    }

    // Own render target view on the swap chain back buffer (recreated after ResizeBuffers).
    if (!g_rtv) {
        ID3D11Texture2D* bb = nullptr;
        HRESULT hr = sc->GetBuffer(0, __uuidof(ID3D11Texture2D), (void**)&bb);
        if (SUCCEEDED(hr) && bb) {
            hr = dev->CreateRenderTargetView(bb, nullptr, &g_rtv);
            bb->Release();
        } else {
            hr = E_FAIL;
        }
        if (FAILED(hr) || !g_rtv) {
            if (g_rtv) { g_rtv->Release(); g_rtv = nullptr; }
            g_frameCtx = nullptr; ctx->Release();
            g_frameDev = nullptr; dev->Release();
            MarkSelfDisabled("swap chain back buffer RTV creation failed");
            return;
        }
    }

    // Lazy ImGui context + DX11 backend; isolate our context from any other ImGui user on this thread.
    g_prevCtx = ImGui::GetCurrentContext();
    InterlockedExchange(&g_ctxSwapped, 0);
    if (!g_backendUp) {
        if (!InitImGuiBackend(dev, ctx)) {
            g_frameCtx = nullptr; ctx->Release();
            g_frameDev = nullptr; dev->Release();
            MarkSelfDisabled("ImGui / ImGui_ImplDX11 init failed");
            return;
        }
    } else if (ImGui::GetCurrentContext() != g_imguiCtx) {
        ImGui::SetCurrentContext(g_imguiCtx);
        InterlockedExchange(&g_ctxSwapped, (g_prevCtx != g_imguiCtx) ? 1 : 0);
    }

    const long long now = QpcNow();
    float dt = 0.016f;
    if (g_hasLastQpc && g_qpf.QuadPart > 0) {
        dt = (float)((double)(now - g_qpcLast) / (double)g_qpf.QuadPart);
        if (!(dt > 0.0001f)) dt = 0.0001f;
        if (dt > 0.25f) dt = 0.25f;
    }
    g_qpcLast = now;
    g_hasLastQpc = true;

    const float W = (float)bw;
    const float H = (float)bh;
    ImGuiIO& io = ImGui::GetIO();
    io.DisplaySize = ImVec2(W, H);
    io.DeltaTime = dt;
    ImGuiStyle& style = ImGui::GetStyle();
    style.FontScaleMain = g_cfg.font_scale * (H >= 1400.0f ? 1.25f : 1.0f);
    // No input events are ever fed (io.MousePos stays -FLT_MAX, no keys): nothing can consume game input.

    ImGui_ImplDX11_NewFrame();
    ImGui::NewFrame();

    // Activate pending notices (start time = this frame, so timing starts at first visible frame).
    {
        AcquireSRWLockExclusive(&g_dataLock);
        while (g_pendingCount > 0) {
            const PendingNotice p = g_pending[g_pendingHead];
            if (g_activeCount >= g_cfg.max_notices) {
                // Evict the oldest active notice to make room (newest kept).
                for (int i = 1; i < g_activeCount; ++i) g_active[i - 1] = g_active[i];
                --g_activeCount;
                InterlockedIncrement(&g_noticesHidden);
            }
            ActiveNotice& a = g_active[g_activeCount++];
            memcpy(a.text, p.text, sizeof(a.text));
            a.seconds = p.seconds;
            a.color = p.color;
            a.startQpc = now;
            InterlockedIncrement(&g_noticesShown);
            g_pendingHead = (g_pendingHead + 1) % kPendingCap;
            --g_pendingCount;
        }
        ReleaseSRWLockExclusive(&g_dataLock);
    }

    if (tagN > 0) seaui::DrawTags(ImGui::GetBackgroundDrawList(), ImGui::GetFont(), s_tagSnap, tagN, W, H);

    if (g_activeCount > 0) {
        ImDrawList* fg = ImGui::GetForegroundDrawList();
        ImFont* font = ImGui::GetFont();
        const float fontSize = ImGui::GetFontSize();
        if (fg && font && fontSize > 0.0f) DrawNotices(fg, font, fontSize, W, H, now);
    }

    if (panelVisible) DrawPanel(W, H);

    ImGui::Render();
    ImDrawData* dd = ImGui::GetDrawData();
    Bound was; was.Save(dev, ctx);
    ctx->OMSetRenderTargets(1, &g_rtv, nullptr);
    ImGui_ImplDX11_RenderDrawData(dd);
    if (shot) TakeShot(sc, dev, ctx);
    was.Back(ctx); InterlockedIncrement(&g_drawn);

    if (InterlockedExchange(&g_ctxSwapped, 0)) ImGui::SetCurrentContext(g_prevCtx);
    g_frameCtx = nullptr;
    ctx->Release();
    g_frameDev = nullptr;
    dev->Release();
}

void SehFilterResetState(DWORD code);
int SehFilter(DWORD code)
{
    SehFilterResetState(code);
    return EXCEPTION_EXECUTE_HANDLER;
}

void SafeOnPresent(IDXGISwapChain* sc)
{
    __try {
        OnPresent(sc);
    } __except (SehFilter(GetExceptionCode())) {
        // State (failed / selfDisabled / error / frame refs / context) already reset in SehFilter.
    }
}

// Defined after MarkSelfDisabled so it can reuse it; contains no local objects with destructors.
void SehFilterResetState(DWORD code)
{
    InterlockedExchange(&g_exceptionCode, (LONG)code);
    if (InterlockedExchange(&g_ctxSwapped, 0)) ImGui::SetCurrentContext(g_prevCtx);
    ID3D11DeviceContext* fctx = g_frameCtx;
    g_frameCtx = nullptr;
    ID3D11Device* fdev = g_frameDev;
    g_frameDev = nullptr;
    if (fctx) fctx->Release();
    if (fdev) fdev->Release();
    // N29r: g_rtv stays. It holds the back buffer, and with it the game's next ResizeBuffers would fail: h_ResizeBuffers lets it go, guarded
    char msg[128];
    _snprintf_s(msg, sizeof(msg), _TRUNCATE, "overlay exception 0x%08lX in Present - overlay disabled",
                (unsigned long)code);
    MarkSelfDisabled(msg);
}

// ---------------------------------------------------------------------------------------------
// DXGI hooks
// ---------------------------------------------------------------------------------------------
void AttachSwapChainImpl(IDXGISwapChain* sc, HWND hwnd, const char* path)
{
    if (!sc) return;
    InterlockedIncrement(&g_swapchainCreateCount);
    if (g_sc != sc) InterlockedExchange(&g_rtvStale, 1);   // N29r
    g_sc = sc;
    if (hwnd) g_hwnd = hwnd;
    DebugLog("swapchain created via %s sc=%p hwnd=%p", path ? path : "?", (void*)sc, (void*)hwnd);

    if (InterlockedCompareExchange(&g_scVtHooked, 1, 0) != 0) return; // vtable already handled

    void* vtp = nullptr;
    if (!SafeReadPtr(sc, &vtp) || !vtp) {
        InterlockedExchange(&g_scVtHooked, 0);
        DebugLog("swapchain vtable unreadable - not hooked");
        return;
    }
    void** vt = (void**)vtp;
    void* curPresent = nullptr;
    if (!SafeReadPtr(&vt[kVtSwapChainPresent], &curPresent)) {
        InterlockedExchange(&g_scVtHooked, 0);
        DebugLog("swapchain Present slot unreadable - not hooked");
        return;
    }
    if (curPresent == (void*)&h_Present) {
        g_scVt = vt;
        return;
    }
    bool okPresent = PatchSlot(vt, kVtSwapChainPresent, (void*)&h_Present, (void**)&o_Present);
    bool okResize = false;
    if (okPresent) {
        okResize = PatchSlot(vt, kVtSwapChainResizeBuffers, (void*)&h_ResizeBuffers, (void**)&o_ResizeBuffers);
    }
    if (!okPresent || !okResize) {
        // Leave the Present hook chained if it landed (o_Present valid) but disable drawing.
        InterlockedExchange(&g_scVtHooked, 0);
        if (okPresent) g_scVt = vt;
        InterlockedExchange(&g_failed, 1);
        InterlockedExchange(&g_selfDisabled, 1);
        SetError("swapchain vtable patch failed (present=%d resize=%d)", okPresent ? 1 : 0, okResize ? 1 : 0);
        return;
    }
    g_scVt = vt;
    DebugLog("swapchain vt=%p patched present=1 resize=1", (void*)vt);
}

void AttachSwapChainSafe(IDXGISwapChain* sc, HWND hwnd, const char* path)
{
    __try {
        AttachSwapChainImpl(sc, hwnd, path);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        InterlockedExchange(&g_scVtHooked, 0);
        DebugLog("exception while attaching swapchain - not hooked");
    }
}

void PatchFactoryImpl(void* fac)
{
    if (!fac) return;
    void* vtp = nullptr;
    if (!SafeReadPtr(fac, &vtp) || !vtp) return;
    void** vt = (void**)vtp;

    // Prior-art proven path: IDXGIFactory::CreateSwapChain (vt[10]).
    if (InterlockedCompareExchange(&g_factoryHooked, 1, 0) == 0) {
        void* cur = nullptr;
        bool patched = false;
        if (SafeReadPtr(&vt[kVtFactoryCreateSwapChain], &cur)) {
            if (cur == (void*)&h_CreateSwapChain) {
                g_factoryVt = vt;
                patched = true;
                DebugLog("factory vt=%p CreateSwapChain already wrapped", (void*)vt);
            } else if (PatchSlot(vt, kVtFactoryCreateSwapChain, (void*)&h_CreateSwapChain, (void**)&o_CreateSwapChain)) {
                g_factoryVt = vt;
                patched = true;
                DebugLog("factory vt=%p CreateSwapChain wrapped", (void*)vt);
            }
        }
        if (!patched) {
            InterlockedExchange(&g_factoryHooked, 0);
            DebugLog("factory CreateSwapChain wrap failed (will retry on next factory)");
        }
    }

    // Bonus path (not used by prior art): IDXGIFactory2::CreateSwapChainForHwnd (vt[15]). Only touched
    // when the factory object really supports IDXGIFactory2, so the vtable is guaranteed long enough.
    if (InterlockedCompareExchange(&g_factory2Hooked, 1, 0) == 0) {
        IDXGIFactory2* f2 = nullptr;
        HRESULT hr = ((IUnknown*)fac)->QueryInterface(__uuidof(IDXGIFactory2), (void**)&f2);
        if (SUCCEEDED(hr) && f2) {
            void* vtp2 = nullptr;
            bool done = false;
            if (SafeReadPtr(f2, &vtp2) && vtp2) {
                void** vt2 = (void**)vtp2;
                void* cur = nullptr;
                if (SafeReadPtr(&vt2[kVtFactory2CreateForHwnd], &cur)) {
                    if (cur == (void*)&h_CreateSwapChainForHwnd) {
                        g_factory2Vt = vt2;
                        done = true;
                    } else if (PatchSlot(vt2, kVtFactory2CreateForHwnd, (void*)&h_CreateSwapChainForHwnd,
                                         (void**)&o_CreateSwapChainForHwnd)) {
                        g_factory2Vt = vt2;
                        done = true;
                        DebugLog("factory2 vt=%p CreateSwapChainForHwnd wrapped", (void*)vt2);
                    }
                }
            }
            f2->Release();
            if (!done) InterlockedExchange(&g_factory2Hooked, 0);
        } else {
            InterlockedExchange(&g_factory2Hooked, 0); // not an IDXGIFactory2: harmless, retry next factory
        }
    }
}

void PatchFactorySafe(void* fac)
{
    __try {
        PatchFactoryImpl(fac);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        DebugLog("exception while wrapping factory - factory hook skipped");
    }
}

HRESULT WINAPI h_CreateDXGIFactory1(REFIID riid, void** pp)
{
    if (!o_CreateFactory1) return E_FAIL;
    HRESULT hr = o_CreateFactory1(riid, pp);
    if (SUCCEEDED(hr) && pp && *pp && InterlockedCompareExchange(&g_shutdown, 0, 0) == 0) {
        PatchFactorySafe(*pp);
    }
    return hr;
}

HRESULT STDMETHODCALLTYPE h_CreateSwapChain(IDXGIFactory* fac, IUnknown* dev, DXGI_SWAP_CHAIN_DESC* d, IDXGISwapChain** out)
{
    if (!o_CreateSwapChain) return E_FAIL;
    if (g_rtv && (LONG)GetCurrentThreadId() == g_presentTid) DropRtv();   // N29r: our hold on the old back buffer must not outlive the old chain
    HRESULT hr = o_CreateSwapChain(fac, dev, d, out);
    if (SUCCEEDED(hr) && out && *out && InterlockedCompareExchange(&g_shutdown, 0, 0) == 0) {
        DebugLog("CreateSwapChain path succeeded");
        AttachSwapChainSafe(*out, d ? d->OutputWindow : nullptr, "CreateSwapChain");
    }
    return hr;
}

HRESULT STDMETHODCALLTYPE h_CreateSwapChainForHwnd(IDXGIFactory2* fac, IUnknown* dev, HWND hwnd, const DXGI_SWAP_CHAIN_DESC1* d,
                                                    const DXGI_SWAP_CHAIN_FULLSCREEN_DESC* fs, IDXGIOutput* ro,
                                                    IDXGISwapChain1** out)
{
    if (!o_CreateSwapChainForHwnd) return E_FAIL;
    HRESULT hr = o_CreateSwapChainForHwnd(fac, dev, hwnd, d, fs, ro, out);
    if (SUCCEEDED(hr) && out && *out && InterlockedCompareExchange(&g_shutdown, 0, 0) == 0) {
        DebugLog("CreateSwapChainForHwnd path succeeded (non-prior-art path)");
        AttachSwapChainSafe((IDXGISwapChain*)*out, hwnd, "CreateSwapChainForHwnd");
    }
    return hr;
}

// N20c: draw on the chain the game really presents. The last chain created is not always that one (N20-S1: ours was a freed
// chain, the game presented another, so nothing was ever drawn). Three presents in a row without one from ours: follow it.
void FollowPresenter(IDXGISwapChain* sc)
{
    static IDXGISwapChain* cand = nullptr; static int n = 0;
    if (sc == g_sc) { cand = nullptr; n = 0; return; }
    if (sc != cand) { cand = sc; n = 1; return; }
    if (++n < 3) return;
    cand = nullptr; n = 0;
    DXGI_SWAP_CHAIN_DESC d = {};
    if (FAILED(sc->GetDesc(&d)) || d.BufferDesc.Width < 320 || d.BufferDesc.Height < 200) return;
    InterlockedExchange(&g_rtvStale, 1);   // belongs to the old chain's buffer; let go before the next drawing (N29r: not during a boarding)
    g_sc = sc;
    if (d.OutputWindow) g_hwnd = d.OutputWindow;
    InterlockedIncrement(&g_adoptCount);
    DebugLog("following the presented swapchain sc=%p %ux%u", (void*)sc, d.BufferDesc.Width, d.BufferDesc.Height);
}

HRESULT STDMETHODCALLTYPE h_Present(IDXGISwapChain* sc, UINT sync, UINT flags)
{
    const bool real = sc && !(flags & DXGI_PRESENT_TEST);
    if (real) {   // N29r: counted before any test of ours: a drawing that switched itself off looked like a frozen game to the freeze watch
        InterlockedIncrement(&g_allPresents); const LONG tid = (LONG)GetCurrentThreadId();
        if (g_presentTid != tid) { if (g_presentTid) InterlockedIncrement(&g_tidChanges); InterlockedExchange(&g_presentTid, tid); }
        Stage(S_FOLLOW);
    }
    if (sc && !(flags & DXGI_PRESENT_TEST) && InterlockedCompareExchange(&g_failed, 0, 0) == 0 && InterlockedCompareExchange(&g_shutdown, 0, 0) == 0) {
        __try { FollowPresenter(sc); } __except (EXCEPTION_EXECUTE_HANDLER) {}
    }
    if (sc && sc == g_sc && InterlockedCompareExchange(&g_failed, 0, 0) == 0 &&
        InterlockedCompareExchange(&g_shutdown, 0, 0) == 0) {
        if (InterlockedIncrement(&g_inPresent) == 1) {
            Stage(S_DRAW); SafeOnPresent(sc);
        }
        InterlockedDecrement(&g_inPresent);
    }
    if (!o_Present) return E_FAIL; // never expected: we only patch after saving the original
    if (!real) return o_Present(sc, sync, flags);
    Stage(S_PRESENT); const DWORD t0 = GetTickCount(); const HRESULT hr = o_Present(sc, sync, flags); const LONG ms = (LONG)(GetTickCount() - t0);
    Stage(S_OUTSIDE); if (ms > g_longestMs) InterlockedExchange(&g_longestMs, ms);
    InterlockedExchange(&g_lastHr, hr);
    if (hr != S_OK) {
        InterlockedIncrement(&g_badHrN); InterlockedExchange(&g_badHr, hr);
        if ((hr == DXGI_ERROR_DEVICE_REMOVED || hr == DXGI_ERROR_DEVICE_RESET) && !g_removedWhy) __try {
            ID3D11Device* dv = nullptr; if (SUCCEEDED(sc->GetDevice(__uuidof(ID3D11Device), (void**)&dv)) && dv) { InterlockedExchange(&g_removedWhy, dv->GetDeviceRemovedReason()); dv->Release(); }
        } __except (EXCEPTION_EXECUTE_HANDLER) {}
    }
    return hr;
}

HRESULT STDMETHODCALLTYPE h_ResizeBuffers(IDXGISwapChain* sc, UINT n, UINT w, UINT h, DXGI_FORMAT f, UINT fl)
{
    if (!o_ResizeBuffers) return E_FAIL;
    if (sc && sc == g_sc) {
        InterlockedIncrement(&g_resizeCount);
        DropRtv();   // N29r: also after the drawing switched itself off
        DebugLog("ResizeBuffers %ux%u (RTV released)", w, h);
    }
    Stage(S_RESIZE); HRESULT hr = o_ResizeBuffers(sc, n, w, h, f, fl); Stage(S_OUTSIDE);
    if (FAILED(hr)) DebugLog("ResizeBuffers failed hr=0x%08lX", (unsigned long)hr);
    return hr;
}

void ResetRuntimeState()
{
    InterlockedExchange(&g_shutdown, 0);
    InterlockedExchange(&g_failed, 0);
    InterlockedExchange(&g_selfDisabled, 0);
    InterlockedExchange(&g_exceptionCode, 0);
    InterlockedExchange(&g_iatPatched, 0);
    InterlockedExchange(&g_factoryHooked, 0);
    InterlockedExchange(&g_factory2Hooked, 0);
    InterlockedExchange(&g_scVtHooked, 0);
    InterlockedExchange(&g_imguiReady, 0);
    InterlockedExchange(&g_presentSeen, 0);
    InterlockedExchange(&g_presentCount, 0);
    InterlockedExchange(&g_swapchainCreateCount, 0);
    InterlockedExchange(&g_resizeCount, 0);
    InterlockedExchange(&g_noticesShown, 0);
    InterlockedExchange(&g_noticesHidden, 0);
    InterlockedExchange(&g_noticesDropped, 0);
    InterlockedExchange(&g_panelVisible, 0);
    InterlockedExchange(&g_keyWas, 0);
    InterlockedExchange(&g_inPresent, 0);
    InterlockedExchange(&g_ctxSwapped, 0);
    g_activeCount = 0;
    g_hasLastQpc = false;
    g_qpcLast = 0;
    g_sc = nullptr;
    g_hwnd = nullptr;
    g_factoryVt = nullptr;
    g_factory2Vt = nullptr;
    g_scVt = nullptr;
    o_CreateFactory1 = nullptr;
    o_CreateSwapChain = nullptr;
    o_CreateSwapChainForHwnd = nullptr;
    o_Present = nullptr;
    o_ResizeBuffers = nullptr;
    g_rtv = nullptr;
    g_imguiCtx = nullptr;
    g_imguiDev = nullptr;
    g_backendUp = false;
    g_prevCtx = nullptr;
    g_frameDev = nullptr;
    g_frameCtx = nullptr;
}

// N29o: the game made its swap chain before we came (N29n-G: no names and markers at sea in that session). All swap chains share the function table of
// dxgi.dll: a small one of our own shows where it is; the same two slots as always are taken there, and FollowPresenter finds the game's chain.
// Returns 1 when the slots are ours, 0 when no swap chain could be made, -1 on an exception.
int LateAttachImpl()
{
    typedef HRESULT(WINAPI* CreateDS_t)(IDXGIAdapter*, D3D_DRIVER_TYPE, HMODULE, UINT, const D3D_FEATURE_LEVEL*, UINT, UINT, const DXGI_SWAP_CHAIN_DESC*, IDXGISwapChain**, ID3D11Device**, D3D_FEATURE_LEVEL*, ID3D11DeviceContext**);
    HMODULE d11 = GetModuleHandleA("d3d11.dll"); CreateDS_t mk = d11 ? (CreateDS_t)GetProcAddress(d11, "D3D11CreateDeviceAndSwapChain") : nullptr;
    if (!mk) { SetError("late attach: no d3d11.dll"); return 0; }
    HWND w = CreateWindowExW(0, L"STATIC", L"", WS_POPUP, 0, 0, 16, 16, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);   // never shown
    if (!w) { SetError("late attach: no window (%lu)", GetLastError()); return 0; }
    DXGI_SWAP_CHAIN_DESC d = {}; d.BufferDesc.Width = d.BufferDesc.Height = 16; d.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM; d.SampleDesc.Count = 1; d.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT; d.BufferCount = 1; d.OutputWindow = w; d.Windowed = TRUE;
    const D3D_DRIVER_TYPE kind[] = { D3D_DRIVER_TYPE_NULL, D3D_DRIVER_TYPE_WARP, D3D_DRIVER_TYPE_HARDWARE };
    IDXGISwapChain* sc = nullptr; ID3D11Device* dev = nullptr; ID3D11DeviceContext* ctx = nullptr; HRESULT hr = E_FAIL; int k = 0;
    for (; k < 3; ++k) { hr = mk(nullptr, kind[k], nullptr, 0, nullptr, 0, D3D11_SDK_VERSION, &d, &sc, &dev, nullptr, &ctx); if (SUCCEEDED(hr) && sc) break; }
    if (sc) {
        AttachSwapChainSafe(sc, nullptr, "late attach");
        InterlockedCompareExchangePointer((void* volatile*)&g_sc, nullptr, sc);   // ours goes; the game's is found by FollowPresenter
        sc->Release();
    } else SetError("late attach: no swap chain (0x%08lX)", (unsigned long)hr);
    if (ctx) ctx->Release(); if (dev) dev->Release(); DestroyWindow(w);
    return InterlockedCompareExchange(&g_scVtHooked, 0, 0) != 0 && g_scVt ? 1 : 0;
}

} // namespace

// =============================================================================================
// Public API
// =============================================================================================
extern "C" {

void Overlay_DefaultConfig(OverlayConfig* cfg)
{
    if (!cfg) return;
    cfg->enabled = 1;
    cfg->notice_x_pct = 0.02f;
    cfg->notice_y_pct = 0.10f;
    cfg->font_scale = 1.5f;
    cfg->max_notices = 8;
    cfg->default_seconds = 4.0f;
    cfg->fade_seconds = 0.5f;
    cfg->panel_toggle_vk = VK_F10;
    cfg->font_path = nullptr;
    cfg->debug_log = 0;
}

bool Overlay_Init(HMODULE selfModule, const OverlayConfig* cfg)
{
    (void)selfModule;
    for (;;) {
        LONG s = InterlockedCompareExchange(&g_state, 0, 0);
        if (s == ST_ACTIVE) return true;   // idempotent
        if (s == ST_INITING) return false;
        if (InterlockedCompareExchange(&g_state, ST_INITING, s) == s) break;
    }

    OverlayConfig c;
    Overlay_DefaultConfig(&c);
    if (cfg) c = *cfg;
    if (c.font_path) strncpy_s(g_fontPath, sizeof(g_fontPath), c.font_path, _TRUNCATE);
    else g_fontPath[0] = 0;
    c.font_path = nullptr;
    SanitizeConfig(&c);
    ClearError();

    if (!c.enabled) {
        InterlockedExchange(&g_state, ST_UNINIT);
        return false; // disabled by config: inert
    }
    g_cfg = c;

    ResetRuntimeState();
    QueryPerformanceFrequency(&g_qpf);

    HMODULE dx = GetModuleHandleA("dxgi.dll");
    void* real = dx ? (void*)GetProcAddress(dx, "CreateDXGIFactory1") : nullptr;
    if (!real) {
        SetError("dxgi.dll not loaded or dxgi!CreateDXGIFactory1 not found");
        InterlockedExchange(&g_state, ST_UNINIT);
        return false;
    }
    void* cur = nullptr;
    if (!SafeReadPtr((const void*)kIatCreateDXGIFactory1, &cur)) {
        SetError("IAT slot 0x01E3A618 unreadable in this process");
        InterlockedExchange(&g_state, ST_UNINIT);
        return false;
    }
    // N29o: when another module holds this slot, or it cannot be patched, it is left alone: Overlay_LateAttach finds the output later.
    if (cur == real) {
        o_CreateFactory1 = (CreateDXGIFactory1_t)real;
        if (PatchSlot((void**)kIatCreateDXGIFactory1, 0, (void*)&h_CreateDXGIFactory1, nullptr)) InterlockedExchange(&g_iatPatched, 1);
        else SetError("VirtualProtect/patch of IAT slot 0x01E3A618 failed");
    } else SetError("IAT 0x01E3A618=%p != dxgi!CreateDXGIFactory1=%p (not patched)", cur, real);
    DebugLog("capture patched: IAT 0x01E3A618 -> dxgi!CreateDXGIFactory1 (%p)", real);
    InterlockedExchange(&g_state, ST_ACTIVE);
    return true;
}

int Overlay_LateAttach()
{
    if (InterlockedCompareExchange(&g_state, ST_ACTIVE, ST_ACTIVE) != ST_ACTIVE || InterlockedCompareExchange(&g_presentSeen, 0, 0)) return 1;
    __try { return LateAttachImpl(); } __except (EXCEPTION_EXECUTE_HANDLER) { return -1; }
}

void Overlay_Shutdown()
{
    const LONG prev = InterlockedCompareExchange(&g_state, ST_SHUTDOWN, ST_ACTIVE);
    if (prev != ST_ACTIVE) return; // not initialised: harmless no-op

    InterlockedExchange(&g_shutdown, 1);

    // Restore IAT slot only if it still holds our wrapper.
    if (InterlockedCompareExchange(&g_iatPatched, 0, 0) != 0 && o_CreateFactory1) {
        RestoreSlot((void**)kIatCreateDXGIFactory1, 0, (void*)&h_CreateDXGIFactory1, (void*)o_CreateFactory1);
        InterlockedExchange(&g_iatPatched, 0);
    }
    if (g_factoryVt && o_CreateSwapChain) {
        RestoreSlot(g_factoryVt, kVtFactoryCreateSwapChain, (void*)&h_CreateSwapChain, (void*)o_CreateSwapChain);
    }
    if (g_factory2Vt && o_CreateSwapChainForHwnd) {
        RestoreSlot(g_factory2Vt, kVtFactory2CreateForHwnd, (void*)&h_CreateSwapChainForHwnd, (void*)o_CreateSwapChainForHwnd);
    }
    if (g_scVt && o_Present) {
        RestoreSlot(g_scVt, kVtSwapChainPresent, (void*)&h_Present, (void*)o_Present);
    }
    if (g_scVt && o_ResizeBuffers) {
        RestoreSlot(g_scVt, kVtSwapChainResizeBuffers, (void*)&h_ResizeBuffers, (void*)o_ResizeBuffers);
    }

    const bool selfDisabled = InterlockedCompareExchange(&g_selfDisabled, 0, 0) != 0;
    // Only tear down D3D/ImGui state when no Present is in flight; after a runtime self-disable leave
    // the (possibly mid-frame) objects alone rather than risk touching inconsistent state.
    if (InterlockedCompareExchange(&g_inPresent, 0, 0) == 0) {
        if (!selfDisabled) {
            if (g_rtv) { g_rtv->Release(); g_rtv = nullptr; }
            DestroyImGuiBackend();
        } else {
            g_rtv = nullptr;
            g_imguiCtx = nullptr;
            g_imguiDev = nullptr;
            g_backendUp = false;
            InterlockedExchange(&g_imguiReady, 0);
        }
    }

    g_activeCount = 0;
    g_hasLastQpc = false;
    g_sc = nullptr;
    g_hwnd = nullptr;
    g_factoryVt = nullptr;
    g_factory2Vt = nullptr;
    g_scVt = nullptr;
    // N29q: the originals stay known: a call that came in just before the slots were put back still needs them
    InterlockedExchange(&g_presentSeen, 0);
    InterlockedExchange(&g_scVtHooked, 0);
    InterlockedExchange(&g_factoryHooked, 0);
    InterlockedExchange(&g_factory2Hooked, 0);
    // state stays ST_SHUTDOWN; a later Overlay_Init() transitions it back through ST_INITING.
}

void Overlay_PushNotice(const char* text, float seconds, unsigned int color_rgb)
{
    if (!text || !text[0]) {
        InterlockedIncrement(&g_noticesDropped);
        return;
    }
    PendingNotice n = {};
    CopySanitized(n.text, sizeof(n.text), text);
    if (!n.text[0]) {
        InterlockedIncrement(&g_noticesDropped);
        return;
    }
    if (!IsFiniteF(seconds) || seconds <= 0.0f) seconds = g_cfg.default_seconds;
    if (!IsFiniteF(seconds)) seconds = 4.0f;
    seconds = ClampF(seconds, 0.05f, 3600.0f);
    n.seconds = seconds;
    n.color = color_rgb & 0x00FFFFFFu;
    if (n.color == 0) n.color = 0x00FFFFFFu;

    AcquireSRWLockExclusive(&g_dataLock);
    if (g_pendingCount >= kPendingCap) {
        ReleaseSRWLockExclusive(&g_dataLock);
        InterlockedIncrement(&g_noticesDropped);
        return;
    }
    const int idx = (g_pendingHead + g_pendingCount) % kPendingCap;
    g_pending[idx] = n;
    ++g_pendingCount;
    ReleaseSRWLockExclusive(&g_dataLock);
}

void Overlay_PanelClear()
{
    AcquireSRWLockExclusive(&g_dataLock);
    g_panelTitle[0] = 0;
    g_panelLineCount = 0;
    ReleaseSRWLockExclusive(&g_dataLock);
}

void Overlay_PanelSetTitle(const char* title)
{
    AcquireSRWLockExclusive(&g_dataLock);
    CopySanitized(g_panelTitle, sizeof(g_panelTitle), title);
    ReleaseSRWLockExclusive(&g_dataLock);
}

void Overlay_PanelAddLine(const char* text)
{
    if (!text) return;
    AcquireSRWLockExclusive(&g_dataLock);
    if (g_panelLineCount < kPanelMaxLines) {
        CopySanitized(g_panelLines[g_panelLineCount], sizeof(g_panelLines[0]), text, true);
        ++g_panelLineCount;
    }
    ReleaseSRWLockExclusive(&g_dataLock);
}

void Overlay_PanelSetLines(const char* const* lines, int count)
{
    if (count < 0) count = 0;
    if (count > kPanelMaxLines) count = kPanelMaxLines;
    if (!lines) count = 0;
    AcquireSRWLockExclusive(&g_dataLock);
    g_panelLineCount = 0;
    for (int i = 0; i < count; ++i) {
        CopySanitized(g_panelLines[i], sizeof(g_panelLines[0]), lines[i] ? lines[i] : "", true);
        ++g_panelLineCount;
    }
    ReleaseSRWLockExclusive(&g_dataLock);
}

void Overlay_TogglePanel()
{
    InterlockedXor(&g_panelVisible, 1);
}

void Overlay_SetPanelVisible(int visible)
{
    InterlockedExchange(&g_panelVisible, visible ? 1 : 0);
}

int Overlay_IsPanelVisible()
{
    return InterlockedCompareExchange(&g_panelVisible, 0, 0) ? 1 : 0;
}

bool Overlay_IsInitialized()
{
    return InterlockedCompareExchange(&g_state, ST_ACTIVE, ST_ACTIVE) == ST_ACTIVE;
}

void Overlay_Hold(int on) { InterlockedExchange(&g_hold, on ? 1 : 0); }
LONG Overlay_Frames() { return InterlockedCompareExchange(&g_allPresents, 0, 0); }
void Overlay_Describe(char* out, size_t cap)   // no lock: it is read while the game stands still
{
    static const char* const k[] = { "outside our hook", "choosing the chain", "in our drawing", "inside the system's Present", "inside ResizeBuffers" }; const LONG s = g_stage;
    char e[160]; memcpy(e, g_lastError, sizeof(e)); e[159] = 0;
    _snprintf_s(out, cap, _TRUNCATE, "now %s for %lu ms; pictures %ld, drawn by us %ld, held back in boardings %ld; hook %s, drawing %s%s%s; present thread %ld (changed %ld times), draw thread %ld%s; "
        "longest Present %ld ms, last result 0x%08lX, others than 0: %ld, latest 0x%08lX, device removed 0x%08lX; chains made %ld, followed %ld, resized %ld; names too old %ld",
        s >= 0 && s < 5 ? k[s] : "?", (unsigned long)(GetTickCount() - g_stageAt), g_allPresents, g_drawn, g_heldFrames, g_scVtHooked ? "in" : "not in", g_failed ? "OFF" : g_imguiReady ? "ready" : "never used", e[0] ? ", last error: " : "", e,
        g_presentTid, g_tidChanges, g_drawTid, g_otherThread ? " (another thread presented: no more drawing)" : "", g_longestMs, (unsigned long)g_lastHr, g_badHrN, (unsigned long)g_badHr, (unsigned long)g_removedWhy, g_swapchainCreateCount, g_adoptCount, g_resizeCount, g_oldTags);
}

bool Overlay_IsPresentSeen()
{
    return InterlockedCompareExchange(&g_presentSeen, 0, 0) != 0;
}

bool Overlay_IsImGuiReady()
{
    return InterlockedCompareExchange(&g_imguiReady, 0, 0) != 0;
}

int Overlay_PendingNoticeCount()
{
    AcquireSRWLockShared(&g_dataLock);
    const int n = g_pendingCount;
    ReleaseSRWLockShared(&g_dataLock);
    return n;
}

int Overlay_GetPanelLineCount()
{
    AcquireSRWLockShared(&g_dataLock);
    const int n = g_panelLineCount;
    ReleaseSRWLockShared(&g_dataLock);
    return n;
}

bool Overlay_GetStatus(OverlayStatus* out)
{
    if (!out) return false;
    memset(out, 0, sizeof(*out));
    out->size = (unsigned int)sizeof(OverlayStatus);
    out->initialized = Overlay_IsInitialized() ? 1 : 0;
    out->capture_patched = InterlockedCompareExchange(&g_iatPatched, 0, 0) ? 1 : 0;
    out->factory_hooked = (InterlockedCompareExchange(&g_factoryHooked, 0, 0) || InterlockedCompareExchange(&g_factory2Hooked, 0, 0)) ? 1 : 0;
    out->swapchain_hooked = InterlockedCompareExchange(&g_scVtHooked, 0, 0) ? 1 : 0;
    out->imgui_ready = InterlockedCompareExchange(&g_imguiReady, 0, 0) ? 1 : 0;
    out->present_seen = InterlockedCompareExchange(&g_presentSeen, 0, 0) ? 1 : 0;
    out->self_disabled = InterlockedCompareExchange(&g_selfDisabled, 0, 0) ? 1 : 0;
    out->present_count = (unsigned int)InterlockedCompareExchange(&g_presentCount, 0, 0);
    out->notices_shown = (unsigned int)InterlockedCompareExchange(&g_noticesShown, 0, 0);
    out->notices_hidden = (unsigned int)InterlockedCompareExchange(&g_noticesHidden, 0, 0);
    out->notices_dropped = (unsigned int)InterlockedCompareExchange(&g_noticesDropped, 0, 0);
    out->swapchain_create_count = (unsigned int)InterlockedCompareExchange(&g_swapchainCreateCount, 0, 0);
    out->resize_buffers_count = (unsigned int)InterlockedCompareExchange(&g_resizeCount, 0, 0);
    out->swapchain_adopted = (unsigned int)InterlockedCompareExchange(&g_adoptCount, 0, 0);
    out->seh_exception_code = (unsigned int)InterlockedCompareExchange(&g_exceptionCode, 0, 0);
    AcquireSRWLockShared(&g_dataLock);
    strncpy_s(out->last_error, sizeof(out->last_error), g_lastError, _TRUNCATE);
    ReleaseSRWLockShared(&g_dataLock);
    return true;
}

const char* Overlay_GetLastError()
{
    return g_lastError;
}

} // extern "C"

void Overlay_SetTags(const OverlayTag* tags, int n)
{
    n = !tags || n < 0 ? 0 : (n > OVERLAY_TAGS_MAX ? OVERLAY_TAGS_MAX : n);
    AcquireSRWLockExclusive(&g_dataLock);
    if (n) memcpy(g_tags, tags, sizeof(OverlayTag) * (size_t)n);
    g_tagCount = n;
    g_tagTick = GetTickCount();
    ReleaseSRWLockExclusive(&g_dataLock);
}

void Overlay_SetChart(const OverlayChart* chart)
{
    AcquireSRWLockExclusive(&g_dataLock);
    if (chart) { g_chart = *chart; if (g_chart.n > OVERLAY_MARKS_MAX) g_chart.n = OVERLAY_MARKS_MAX; if (g_chart.places > OVERLAY_PLACES_MAX) g_chart.places = OVERLAY_PLACES_MAX; }
    else g_chart.on = 0;
    ReleaseSRWLockExclusive(&g_dataLock);
}

// Set once at start-up, before the panel is first shown (the drawing reads it without the lock).
void Overlay_SetLandMask(const OverlayMask* mask)
{
    if (mask && mask->w > 0 && mask->h > 0 && mask->w * mask->h <= 256 * 256 && mask->maxx > mask->minx && mask->maxy > mask->miny) g_mask = *mask;
}

void Overlay_RequestShot(const wchar_t* bmpPath)
{
    if (!bmpPath || !bmpPath[0]) return;
    AcquireSRWLockExclusive(&g_dataLock);
    wcsncpy_s(g_shotPath, bmpPath, _TRUNCATE);
    ReleaseSRWLockExclusive(&g_dataLock);
    InterlockedExchange(&g_shot, 1);
}

int Overlay_ShotState() { return (int)InterlockedCompareExchange(&g_shot, 0, 0); }
