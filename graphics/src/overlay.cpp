// AC4Gfx in-game overlay: live sliders for the tonemap, lighting and renderer switches (Dear ImGui 1.92.6).
// With Community Patches (ZZ_AC4Mods.dll loaded) the same panel is drawn inside its window (Insert > AC4 Mods >
// Graphics) through Gfx_HostPanel, and this overlay never opens (no key, no window of its own).
// F10 opens/closes (ini [Overlay] Key). Nothing is drawn or hooked into the frame while it is closed.
//
// Capture path (same as the co-op overlay, which was verified live on this exe):
//  - IAT slot __imp_CreateDXGIFactory1 = 0x1E3A618 [IDA gfx idb: data xref from thunk 0x976220 "CreateDXGIFactory1"];
//    runtime-checked to hold dxgi!CreateDXGIFactory1 before patching -> factory vtable[10] CreateSwapChain ->
//    swap chain vtable [8] Present, [13] ResizeBuffers.
//  - Input while open: the game window is subclassed (messages queued for the panel, not passed to the game) and the
//    game's DirectInput reads are zeroed. The co-op run found this game may deliver no WM_MOUSEMOVE, so the mouse falls
//    back to DirectInput deltas driving a software cursor (ImGui draws the cursor).
#define DIRECTINPUT_VERSION 0x0800
#include <windows.h>
#include <d3d11.h>
#include <dxgi.h>
#include <dinput.h>
#include <cstdio>
#include <cstring>
#include "gfx.h"
#include "sunlight_table.h"
#include "../third_party/imgui/imgui.h"
#include "../third_party/imgui/imgui_internal.h"
#include <cmath>
#include <cstdarg>
#include "../third_party/imgui/backends/imgui_impl_dx11.h"
#include "ac4mods_host.h"
#pragma comment(lib, "dxguid.lib")

void Log(const char* fmt, ...);
extern char g_ini[MAX_PATH];
extern char g_dir[MAX_PATH];
void Gfx_ReloadIni();

namespace {

bool PatchSlot(void** vt, int i, void* fn, void** orig) {
    DWORD old;
    if (!VirtualProtect(&vt[i], 4, PAGE_EXECUTE_READWRITE, &old)) return false;
    if (orig) *orig = vt[i];
    vt[i] = fn; VirtualProtect(&vt[i], 4, old, &old); return true;
}

// ---- shared state ----
CRITICAL_SECTION g_cs;
int g_key = VK_F10;
volatile bool g_open = false;
bool g_ready = false, g_failed = false, g_keyWas = false;
IDXGISwapChain* volatile g_sc = nullptr;
HWND g_hwnd = nullptr;
WNDPROC g_origWndProc = nullptr;
ID3D11RenderTargetView* g_rtv = nullptr;
struct QMsg { UINT m; WPARAM w; LPARAM l; };
QMsg g_q[256]; int g_qn = 0;
bool g_sawWmMouse = false;
int g_diDz = 0; int g_diDx = 0, g_diDy = 0; BYTE g_diBtn[3] = {}; bool g_diBtnSeen = false;
float g_cx = 0, g_cy = 0;   // software cursor, back-buffer pixels
LARGE_INTEGER g_qpf, g_last;

// ---- DXGI ----
typedef HRESULT(WINAPI* CreateDXGIFactory1_t)(REFIID, void**);
typedef HRESULT(STDMETHODCALLTYPE* CreateSwapChain_t)(IDXGIFactory*, IUnknown*, DXGI_SWAP_CHAIN_DESC*, IDXGISwapChain**);
typedef HRESULT(STDMETHODCALLTYPE* Present_t)(IDXGISwapChain*, UINT, UINT);
typedef HRESULT(STDMETHODCALLTYPE* ResizeBuffers_t)(IDXGISwapChain*, UINT, UINT, UINT, DXGI_FORMAT, UINT);
CreateDXGIFactory1_t o_CreateFactory1; CreateSwapChain_t o_CreateSwapChain; Present_t o_Present; ResizeBuffers_t o_ResizeBuffers;
void** const kIatCreateDXGIFactory1 = (void**)0x01E3A618;

HRESULT STDMETHODCALLTYPE h_Present(IDXGISwapChain* sc, UINT sync, UINT flags);
HRESULT STDMETHODCALLTYPE h_ResizeBuffers(IDXGISwapChain* sc, UINT n, UINT w, UINT h, DXGI_FORMAT f, UINT fl);

HRESULT STDMETHODCALLTYPE h_CreateSwapChain(IDXGIFactory* fac, IUnknown* dev, DXGI_SWAP_CHAIN_DESC* d, IDXGISwapChain** out) {
    HRESULT hr = o_CreateSwapChain(fac, dev, d, out);
    if (SUCCEEDED(hr) && out && *out) {
        if (!o_Present) {
            void** vt = *(void***)*out;
            bool a = PatchSlot(vt, 8, (void*)&h_Present, (void**)&o_Present);
            bool b = PatchSlot(vt, 13, (void*)&h_ResizeBuffers, (void**)&o_ResizeBuffers);
            Log("[overlay] swap chain vt %p patched present=%d resize=%d", (void*)vt, a, b);
        }
        g_sc = *out;
        if (d) { g_hwnd = d->OutputWindow;
            Log("[overlay] swap chain %p hwnd %p %ux%u fmt=%d windowed=%d", (void*)*out, (void*)d->OutputWindow,
                d->BufferDesc.Width, d->BufferDesc.Height, (int)d->BufferDesc.Format, d->Windowed); }
    }
    return hr;
}
HRESULT WINAPI h_CreateDXGIFactory1(REFIID riid, void** pp) {
    HRESULT hr = o_CreateFactory1(riid, pp);
    if (SUCCEEDED(hr) && pp && *pp && !o_CreateSwapChain) {
        bool ok = PatchSlot(*(void***)*pp, 10, (void*)&h_CreateSwapChain, (void**)&o_CreateSwapChain);
        Log("[overlay] factory CreateSwapChain wrapped=%d", ok);
    }
    return hr;
}

// ---- window messages ----
bool IsInputMsg(UINT m) {
    switch (m) {
    case WM_MOUSEMOVE: case WM_LBUTTONDOWN: case WM_LBUTTONUP: case WM_RBUTTONDOWN: case WM_RBUTTONUP: case WM_MBUTTONDOWN:
    case WM_MBUTTONUP: case WM_MOUSEWHEEL: case WM_LBUTTONDBLCLK: case WM_KEYDOWN: case WM_KEYUP: case WM_CHAR:
    case WM_SYSKEYDOWN: case WM_SYSKEYUP: case WM_INPUT: return true;
    }
    return false;
}
LRESULT CALLBACK WndProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (g_open && IsInputMsg(m)) {
        if ((m == WM_KEYDOWN || m == WM_SYSKEYDOWN) && (int)w == g_key) return 0;
        EnterCriticalSection(&g_cs);
        if (m == WM_MOUSEMOVE) g_sawWmMouse = true;
        if (m != WM_INPUT && g_qn < 256) g_q[g_qn++] = QMsg{m, w, l};
        LeaveCriticalSection(&g_cs);
        if (m == WM_INPUT) return DefWindowProcA(h, m, w, l);
        return 0;
    }
    return CallWindowProcA(g_origWndProc, h, m, w, l);
}

ImGuiKey VkToKey(WPARAM vk) {
    switch (vk) {
    case VK_BACK: return ImGuiKey_Backspace; case VK_RETURN: return ImGuiKey_Enter; case VK_ESCAPE: return ImGuiKey_Escape;
    case VK_LEFT: return ImGuiKey_LeftArrow; case VK_RIGHT: return ImGuiKey_RightArrow; case VK_UP: return ImGuiKey_UpArrow;
    case VK_DOWN: return ImGuiKey_DownArrow; case VK_DELETE: return ImGuiKey_Delete; case VK_HOME: return ImGuiKey_Home;
    case VK_END: return ImGuiKey_End; case VK_TAB: return ImGuiKey_Tab; case 'A': return ImGuiKey_A; case 'C': return ImGuiKey_C;
    case 'V': return ImGuiKey_V; case 'S': return ImGuiKey_S; case 'Y': return ImGuiKey_Y; case 'X': return ImGuiKey_X; case 'Z': return ImGuiKey_Z;
    }
    return ImGuiKey_None;
}

void SetOpen(bool v) {
    if (v == g_open) return;
    EnterCriticalSection(&g_cs);
    g_open = v; g_qn = 0; g_diDx = g_diDy = 0; memset(g_diBtn, 0, 3); g_sawWmMouse = false;
    LeaveCriticalSection(&g_cs);
    Log("[overlay] panel %s", v ? "open" : "closed");
}

// ---- the panel ----
const char* kModes[] = {"Game original (exact)", "ACES filmic", "AgX", "Soft Reinhard"};
const TmParams kTmDef = TmDefaults();
const WorldParams kWoDef = WorldDefaults();
const LightParams kLiDef = {1, 1, {1, 1, 1}, 1, {1, 1, 1}, 1, {1, 1, 1}};
const int MAXSW = 32;

struct State { TmParams t; LightParams l; WorldParams w; SunParams sun; SkyParams sky; int sw[MAXSW]; };
State Capture() { State s{}; Shaders_GetTm(&s.t); Lighting_Get(&s.l); World_Get(&s.w); Sun_Get(&s.sun); Sky_Get(&s.sky); for (int i = 0; i < Switches_Count() && i < MAXSW; i++) s.sw[i] = Switches_Get(i); return s; }
void Apply(const State& s) { Shaders_SetTm(s.t); Lighting_Set(s.l); World_Set(s.w); Sun_Set(s.sun); Sky_Set(s.sky); for (int i = 0; i < Switches_Count() && i < MAXSW; i++) Switches_Set(i, s.sw[i]); }
bool Same(const State& a, const State& b) { return !memcmp(&a, &b, sizeof(State)); }

// ini-format state files (the main ini and presets\*.ini share the format)
void WFp(const char* path, const char* sec, const char* k, float v) { char b[32]; sprintf_s(b, "%.3f", v); WritePrivateProfileStringA(sec, k, b, path); }
void WVp(const char* path, const char* k, const float* v) { char b[64]; sprintf_s(b, "%.3f,%.3f,%.3f", v[0], v[1], v[2]); WritePrivateProfileStringA("Lighting", k, b, path); }
float RFp(const char* path, const char* sec, const char* k, float d) { char b[64], def[32]; sprintf_s(def, "%g", d); GetPrivateProfileStringA(sec, k, def, b, 64, path); return (float)atof(b); }
void RVp(const char* path, const char* k, float* v) { char b[96]; GetPrivateProfileStringA("Lighting", k, "1,1,1", b, 96, path); float x = 1, y = 1, z = 1; if (sscanf_s(b, "%f,%f,%f", &x, &y, &z) == 3) { v[0] = x; v[1] = y; v[2] = z; } }
void WV3(const char* path, const char* sec, const char* k, const float* v) { char b[64]; sprintf_s(b, "%.3f,%.3f,%.3f", v[0], v[1], v[2]); WritePrivateProfileStringA(sec, k, b, path); }
void RV3(const char* path, const char* sec, const char* k, float* v) { char b[96]; GetPrivateProfileStringA(sec, k, "1,1,1", b, 96, path); float x = 1, y = 1, z = 1; if (sscanf_s(b, "%f,%f,%f", &x, &y, &z) == 3) { v[0] = x; v[1] = y; v[2] = z; } }
void SaveState(const char* path, const State& s) {
    char b[16];
    sprintf_s(b, "%d", s.t.enabled); WritePrivateProfileStringA("Tonemap", "Enabled", b, path);
    sprintf_s(b, "%d", s.t.mode); WritePrivateProfileStringA("Tonemap", "Mode", b, path);
    for (int i = 0; i < kNTm; i++) WFp(path, "Tonemap", kTmFields[i].key, TmF(s.t, i));
    WritePrivateProfileStringA("Lighting", "Enabled", s.l.on ? "1" : "0", path);
    WFp(path, "Lighting", "SunStrength", s.l.sun); WVp(path, "SunTint", s.l.sunT); WFp(path, "Lighting", "AmbientStrength", s.l.amb);
    WVp(path, "AmbientTint", s.l.ambT); WFp(path, "Lighting", "FogColorStrength", s.l.fog); WVp(path, "FogTint", s.l.fogT);
    for (int i = 0; i < Switches_Count() && i < MAXSW; i++) { sprintf_s(b, "%d", s.sw[i]); WritePrivateProfileStringA("Switches", Switches_Name(i), b, path); }
    sprintf_s(b, "%d", s.sun.enabled); WritePrivateProfileStringA("Sunlight", "Enabled", b, path);
    for (int i = 0; i < kNSun; i++) WFp(path, "Sunlight", kSunFields[i].key, s.sun.v[i]);
    sprintf_s(b, "%d", s.sky.enabled); WritePrivateProfileStringA("Sky", "Enabled", b, path);
    for (int i = 0; i < kNSky; i++) WFp(path, "Sky", kSkyFields[i].key, s.sky.v[i]);
    const WorldParams& w = s.w;
    WritePrivateProfileStringA("World", "Enabled", w.on ? "1" : "0", path);
    WFp(path, "World", "FogStart", w.fogStart); WFp(path, "World", "FogDensity", w.fogDensity); WFp(path, "World", "FogHeight", w.fogHeight);
    WFp(path, "World", "VolumetricFog", w.volFog); WV3(path, "World", "VolumetricFogTint", w.volFogT);
    WFp(path, "World", "ShadowContrast", w.shadowContrast); WFp(path, "World", "LensFlare", w.flare);
    WFp(path, "World", "WaterSun", w.waterSun); WFp(path, "World", "WaterBumpiness", w.waterBump);
    WritePrivateProfileStringA("World", "TimeOfDay", w.todOn ? "1" : "0", path);
    WV3(path, "World", "TodSun", w.todSun); WV3(path, "World", "TodFill", w.todFill); WV3(path, "World", "TodFog", w.todFog);
}
State LoadState(const char* path) {
    State s = Capture();
    s.t.enabled = GetPrivateProfileIntA("Tonemap", "Enabled", 1, path) ? 1 : 0;
    s.t.mode = GetPrivateProfileIntA("Tonemap", "Mode", 1, path);
    for (int i = 0; i < kNTm; i++) TmF(s.t, i) = RFp(path, "Tonemap", kTmFields[i].key, kTmFields[i].def);
    s.sun.enabled = GetPrivateProfileIntA("Sunlight", "Enabled", s.sun.enabled, path) ? 1 : 0;
    for (int i = 0; i < kNSun; i++) s.sun.v[i] = RFp(path, "Sunlight", kSunFields[i].key, s.sun.v[i]);
    s.sky.enabled = GetPrivateProfileIntA("Sky", "Enabled", s.sky.enabled, path) ? 1 : 0;
    for (int i = 0; i < kNSky; i++) s.sky.v[i] = RFp(path, "Sky", kSkyFields[i].key, s.sky.v[i]);
    s.l.on = GetPrivateProfileIntA("Lighting", "Enabled", 1, path) ? 1 : 0;
    s.l.sun = RFp(path, "Lighting", "SunStrength", 1); RVp(path, "SunTint", s.l.sunT);
    s.l.amb = RFp(path, "Lighting", "AmbientStrength", 1); RVp(path, "AmbientTint", s.l.ambT);
    s.l.fog = RFp(path, "Lighting", "FogColorStrength", 1); RVp(path, "FogTint", s.l.fogT);
    for (int i = 0; i < Switches_Count() && i < MAXSW; i++) { int v = GetPrivateProfileIntA("Switches", Switches_Name(i), -1, path); s.sw[i] = (v < -1 || v > 1) ? -1 : v; }
    return s;
}

// presets: <plugins>\presets\<name>.ini
char g_presets[64][64]; int g_npresets = 0, g_presetSel = -1; char g_presetName[64] = "";
void PresetPath(const char* name, char* out) { sprintf_s(out, MAX_PATH, "%spresets\\%s.ini", g_dir, name); }
void ScanPresets() {
    char pat[MAX_PATH]; sprintf_s(pat, "%spresets\\*.ini", g_dir);
    g_npresets = 0; WIN32_FIND_DATAA fd; HANDLE h = FindFirstFileA(pat, &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do { if (g_npresets < 64) { strncpy_s(g_presets[g_npresets], fd.cFileName, _TRUNCATE); char* e = strrchr(g_presets[g_npresets], '.'); if (e) *e = 0; g_npresets++; } } while (FindNextFileA(h, &fd));
    FindClose(h);
}

// undo / redo: a step is recorded when an edit is finished (no widget held)
State g_hist[64]; int g_hn = 0, g_hpos = -1;   // g_hist[0..g_hn) ; g_hpos = current
State g_saved; bool g_savedInit = false;
bool g_comparing = false; State g_cmpBack;
DWORD g_hideUntil = 0;
float g_uiScale = 1.0f, g_alpha = 0.92f;
char g_note[128] = ""; DWORD g_noteAt = 0;
void Note(const char* fmt, ...) { va_list a; va_start(a, fmt); vsprintf_s(g_note, fmt, a); va_end(a); g_noteAt = GetTickCount(); Log("[overlay] %s", g_note); }
void HistReset() { g_hist[0] = Capture(); g_hn = 1; g_hpos = 0; }
void HistTrack() {
    if (g_comparing || ImGui::IsAnyItemActive()) return;
    State cur = Capture();
    if (g_hpos >= 0 && Same(cur, g_hist[g_hpos])) return;
    if (g_hpos + 1 >= 64) { memmove(g_hist, g_hist + 1, sizeof(State) * 63); g_hpos--; }
    g_hist[++g_hpos] = cur; g_hn = g_hpos + 1;
}
void Undo() { if (g_hpos > 0) { Apply(g_hist[--g_hpos]); Note("Undo"); } }
void Redo() { if (g_hpos + 1 < g_hn) { Apply(g_hist[++g_hpos]); Note("Redo"); } }

void Tip(const char* t) { if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort)) ImGui::SetTooltip("%s", t); }
// slider + reset button. Right-click the slider also resets; mouse wheel nudges (Shift = fine).
bool Slider(const char* label, float* v, float lo, float hi, const char* fmt, float def, float step, const char* tip = nullptr) {
    ImGui::PushID(label);
    bool changed = false;
    const bool isDef = fabsf(*v - def) < 1e-4f;
    ImGui::BeginDisabled(isDef);
    if (ImGui::SmallButton("R")) { *v = def; changed = true; }
    ImGui::EndDisabled();
    if (!isDef && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) ImGui::SetTooltip("Reset to %.3f", def);
    ImGui::SameLine();
    if (!isDef) ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.85f, 0.4f, 1));
    changed |= ImGui::SliderFloat(label, v, lo, hi, fmt);
    if (!isDef) ImGui::PopStyleColor();
    if (ImGui::IsItemHovered()) {
        ImGuiIO& io = ImGui::GetIO();
        ImGui::SetItemKeyOwner(ImGuiKey_MouseWheelY);
        if (io.MouseWheel != 0) { *v += io.MouseWheel * step * (io.KeyShift ? 0.1f : 1.0f); if (*v < lo) *v = lo; if (*v > hi) *v = hi; changed = true; }
        if (ImGui::IsMouseClicked(ImGuiMouseButton_Right)) { *v = def; changed = true; }
        if (tip) ImGui::SetTooltip("%s\nWheel: nudge (Shift = fine) | Right-click: reset | Ctrl+click: type a value", tip);
    }
    ImGui::PopID();
    return changed;
}
bool Tint(const char* label, float* v, const char* tip) {
    ImGui::PushID(label);
    bool changed = false;
    const bool isDef = v[0] == 1 && v[1] == 1 && v[2] == 1;
    ImGui::BeginDisabled(isDef);
    if (ImGui::SmallButton("R")) { v[0] = v[1] = v[2] = 1; changed = true; }
    ImGui::EndDisabled();
    ImGui::SameLine();
    float col[3] = {v[0] * 0.5f, v[1] * 0.5f, v[2] * 0.5f};   // swatch shows the multiplier (1.0 = mid grey)
    ImGui::ColorButton("##sw", ImVec4(col[0], col[1], col[2], 1), ImGuiColorEditFlags_NoTooltip, ImVec2(ImGui::GetFrameHeight(), ImGui::GetFrameHeight()));
    ImGui::SameLine();
    if (!isDef) ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.85f, 0.4f, 1));
    changed |= ImGui::SliderFloat3(label, v, 0.0f, 2.0f, "%.2f");
    if (!isDef) ImGui::PopStyleColor();
    if (ImGui::IsItemHovered()) {
        if (ImGui::IsMouseClicked(ImGuiMouseButton_Right)) { v[0] = v[1] = v[2] = 1; changed = true; }
        ImGui::SetTooltip("%s\nR, G, B multipliers (1 = game). Right-click: reset", tip);
    }
    ImGui::PopID();
    return changed;
}
bool SectionReset(const char* id) {
    ImGui::SameLine(ImGui::GetWindowWidth() - ImGui::CalcTextSize("Reset section").x - ImGui::GetStyle().FramePadding.x * 2 - ImGui::GetStyle().WindowPadding.x);
    ImGui::PushID(id); bool r = ImGui::SmallButton("Reset section"); ImGui::PopID(); return r;
}

#ifdef AC4GFX_TEST
#define TEST_OPEN() ImGui::SetNextItemOpen(true)
#else
#define TEST_OPEN() ((void)0)
#endif
volatile DWORD g_panelDrawn = 0;   // tick of the last Panel() draw
bool g_drawHosted = false;   // Panel() is drawing inside the Community Patches window
void Panel() {
    if (!g_savedInit) { g_saved = LoadState(g_ini); g_savedInit = true; HistReset(); ScanPresets(); }
    ImGuiIO& io = ImGui::GetIO();
    // keyboard shortcuts inside the panel
    g_panelDrawn = GetTickCount() | 1;
    if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_Z, false)) { if (io.KeyShift) Redo(); else Undo(); }
    if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_Y, false)) Redo();
    if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_S, false)) { State s = Capture(); SaveState(g_ini, s); g_saved = s; Note("Saved to AC4Gfx.ini"); }

    const bool dirty = !Same(Capture(), g_saved) && !g_comparing;
    char title[96]; sprintf_s(title, "AC4 Graphics%s  (F10 closes)###ac4gfx", dirty ? "  *unsaved*" : "");
    if (g_drawHosted) ImGui::BeginChild("##ac4gfx", ImVec2(0, 0), ImGuiChildFlags_None, ImGuiWindowFlags_MenuBar);
    else {
        ImGui::SetNextWindowPos(ImVec2(30, 30), ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowSize(ImVec2(560, 0), ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowBgAlpha(g_alpha);
        ImGui::Begin(title, nullptr, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_MenuBar);
    }

    // ---- top bar ----
    if (ImGui::BeginMenuBar()) {
        if (ImGui::MenuItem("Save", "Ctrl+S")) { State s = Capture(); SaveState(g_ini, s); g_saved = s; Note("Saved to AC4Gfx.ini"); }
        if (ImGui::MenuItem("Revert", nullptr, false, dirty)) { Apply(g_saved); Note("Reverted to the saved settings"); }
        if (ImGui::MenuItem("Undo", "Ctrl+Z", false, g_hpos > 0)) Undo();
        if (ImGui::MenuItem("Redo", "Ctrl+Y", false, g_hpos + 1 < g_hn)) Redo();
        if (ImGui::BeginMenu("Reset")) {
            if (ImGui::MenuItem("Everything to defaults")) { State s = Capture(); s.t = kTmDef; s.l = kLiDef; s.w = kWoDef; for (int& v : s.sw) v = -1; Apply(s); Note("All defaults"); }
            if (ImGui::MenuItem("Game look (all effects off)")) { State s = Capture(); s.t.enabled = 0; s.l.on = 0; s.w.on = 0; for (int& v : s.sw) v = -1; Apply(s); Note("Game's own look"); }
            ImGui::EndMenu();
        }
        if (g_drawHosted && dirty) ImGui::TextColored(ImVec4(1.0f, 0.8f, 0.3f, 1), "*unsaved*");
        if (!g_drawHosted && ImGui::BeginMenu("View")) {
            ImGui::SetNextItemWidth(160); ImGui::SliderFloat("Panel size", &g_uiScale, 0.7f, 2.0f, "%.2f");
            ImGui::SetNextItemWidth(160); ImGui::SliderFloat("Panel opacity", &g_alpha, 0.3f, 1.0f, "%.2f");
            ImGui::EndMenu();
        }
        ImGui::EndMenuBar();
    }

    // ---- compare / peek ----
    ImGui::Button("Hold: compare with game look");
    const bool hold = ImGui::IsItemActive();
    Tip("While held: the game's original tonemap and lighting");
    if (hold && !g_comparing) { g_cmpBack = Capture(); State s = g_cmpBack; s.t.enabled = 0; s.l.on = 0; s.w.on = 0; Apply(s); g_comparing = true; }
    if (!hold && g_comparing) { Apply(g_cmpBack); g_comparing = false; }
    if (!g_drawHosted) {
        ImGui::SameLine();
        if (ImGui::Button("Hide panel 3 s")) g_hideUntil = GetTickCount() + 3000;
        Tip("Look at the full screen for 3 seconds");
    }
    ImGui::SameLine(); ImGui::TextDisabled("%.0f fps", io.Framerate);

    // ---- presets ----
    TEST_OPEN();
    if (ImGui::CollapsingHeader("Presets")) {
        ImGui::SetNextItemWidth(220);
        if (ImGui::BeginCombo("##preset", g_presetSel >= 0 && g_presetSel < g_npresets ? g_presets[g_presetSel] : "(choose a preset)")) {
            for (int i = 0; i < g_npresets; i++) if (ImGui::Selectable(g_presets[i], i == g_presetSel)) g_presetSel = i;
            ImGui::EndCombo();
        }
        const bool sel = g_presetSel >= 0 && g_presetSel < g_npresets;
        ImGui::SameLine(); ImGui::BeginDisabled(!sel);
        if (ImGui::Button("Load")) { char p[MAX_PATH]; PresetPath(g_presets[g_presetSel], p); Apply(LoadState(p)); Note("Loaded preset %s (not saved as default yet)", g_presets[g_presetSel]); }
        ImGui::SameLine();
        if (ImGui::Button("Overwrite")) { char p[MAX_PATH]; PresetPath(g_presets[g_presetSel], p); SaveState(p, Capture()); Note("Preset %s updated", g_presets[g_presetSel]); }
        ImGui::SameLine();
        if (ImGui::Button("Delete")) { char p[MAX_PATH]; PresetPath(g_presets[g_presetSel], p); DeleteFileA(p); Note("Deleted preset %s", g_presets[g_presetSel]); g_presetSel = -1; ScanPresets(); }
        ImGui::EndDisabled();
        ImGui::SetNextItemWidth(220); ImGui::InputTextWithHint("##newname", "new preset name", g_presetName, sizeof(g_presetName));
        ImGui::SameLine();
        ImGui::BeginDisabled(!g_presetName[0]);
        if (ImGui::Button("Save current as preset")) {
            for (char* c = g_presetName; *c; c++) if (strchr("\\/:*?\"<>|", *c)) *c = '_';
            char d[MAX_PATH]; sprintf_s(d, "%spresets", g_dir); CreateDirectoryA(d, nullptr);
            char p[MAX_PATH]; PresetPath(g_presetName, p); SaveState(p, Capture());
            Note("Saved preset %s", g_presetName); ScanPresets();
            for (int i = 0; i < g_npresets; i++) if (!_stricmp(g_presets[i], g_presetName)) g_presetSel = i;
            g_presetName[0] = 0;
        }
        ImGui::EndDisabled();
        ImGui::TextDisabled("Presets are files in plugins\\presets\\ - share them by copying.");
    }

    // ---- sunlight rework ----
    SunParams su; Sun_Get(&su); SunParams su0 = su;
    TEST_OPEN();
    bool suOpen = ImGui::CollapsingHeader("Lighting rework: sun, bounce, torches", ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_AllowOverlap);
    if (SectionReset("su")) { int en = su.enabled; Sun_Defaults(&su); su.enabled = en; }
    if (suOpen) {
        bool en = su.enabled != 0; if (ImGui::Checkbox("Enabled##su", &en)) su.enabled = en; Tip("Off = the game's own sun and shadow shaders (Ctrl+Y)");
        ImGui::BeginDisabled(!su.enabled);
        for (int i = 0; i < kNSun; i++) {
            if (!strcmp(kSunFields[i].key, "Bounce")) ImGui::SeparatorText("Bounce light");
            if (!strcmp(kSunFields[i].key, "TorchIntensity")) ImGui::SeparatorText("Torches and lamps");
            if (!strcmp(kSunFields[i].key, "BakedLight")) ImGui::SeparatorText("Baked lighting");
            Slider(kSunFields[i].key, &su.v[i], kSunFields[i].lo, kSunFields[i].hi, "%.2f", kSunFields[i].def, (kSunFields[i].hi - kSunFields[i].lo) / 50, kSunFields[i].help);
        }
        ImGui::EndDisabled();
        char ss[256]; int sb = 0; Sun_Status(ss, sizeof(ss), &sb); ImGui::TextDisabled("%s%s", sb ? "compiling... " : "", ss);
    }
    if (!g_comparing && memcmp(&su, &su0, sizeof(su))) Sun_Set(su);

    // ---- sky and clouds ----
    SkyParams sk; Sky_Get(&sk); SkyParams sk0 = sk;
    TEST_OPEN();
    bool skOpen = ImGui::CollapsingHeader("Sky: volumetric clouds", ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_AllowOverlap);
    if (SectionReset("sk")) { int en = sk.enabled; Sky_Defaults(&sk); sk.enabled = en; }
    if (skOpen) {
        bool en = sk.enabled != 0; if (ImGui::Checkbox("Enabled##sk", &en)) sk.enabled = en; Tip("Off = the game's own painted sky (Ctrl+U)");
        ImGui::BeginDisabled(!sk.enabled);
        for (int i = 0; i < kNSky; i++) { char id[40]; sprintf_s(id, "%s##sk", kSkyFields[i].key); Slider(id, &sk.v[i], kSkyFields[i].lo, kSkyFields[i].hi, kSkyFields[i].hi >= 80 ? "%.0f" : "%.3f", kSkyFields[i].def, (kSkyFields[i].hi - kSkyFields[i].lo) / 50, kSkyFields[i].help); }
        ImGui::EndDisabled();
        char ss[200]; Sky_Status(ss, sizeof(ss)); ImGui::TextDisabled("%s", ss);
    }
    if (!g_comparing && memcmp(&sk, &sk0, sizeof(sk))) Sky_Set(sk);

    // ---- tonemap ----
    TmParams t; Shaders_GetTm(&t); TmParams t0 = t;
    TEST_OPEN();
    bool tmOpen = ImGui::CollapsingHeader("Tonemap (final colour)", ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_AllowOverlap);
    if (SectionReset("tm")) { int en = t.enabled; t = kTmDef; t.enabled = en; }
    if (tmOpen) {
        bool en = t.enabled != 0; if (ImGui::Checkbox("Enabled##tm", &en)) t.enabled = en; Tip("Off = the game's own shader (Ctrl+T)");
        ImGui::SameLine(); ImGui::SetNextItemWidth(220); ImGui::Combo("Curve", &t.mode, kModes, 4);
        ImGui::BeginDisabled(t.mode == 0 || !t.enabled);
        Slider("Exposure", &t.exposure, -2.0f, 2.0f, "%.2f stops", kTmDef.exposure, 0.05f, "+1 = twice as bright");
        Slider("Contrast", &t.contrast, 0.7f, 1.5f, "%.2f", kTmDef.contrast, 0.01f, "Around mid-grey, on brightness only");
        Slider("Saturation", &t.saturation, 0.0f, 2.0f, "%.2f", kTmDef.saturation, 0.02f, "0 = black and white");
        Slider("Blacks", &t.blacks, 0.0f, 0.1f, "%.3f", kTmDef.blacks, 0.002f, "Higher = deeper blacks (soft toe)");
        Slider("White point", &t.whitePoint, 1.0f, 16.0f, "%.1f", kTmDef.whitePoint, 0.25f, "Higher = more highlight detail, flatter brights");
        Slider("Game colour curves", &t.lutMix, 0.0f, 1.0f, "%.2f", kTmDef.lutMix, 0.05f, "Blend in the game's own colour curves");
        Slider("Area colour grade", &t.colourMix, 0.0f, 1.0f, "%.2f", kTmDef.colourMix, 0.05f, "The game's per-area colour matrix");
        Slider("Gamma", &t.gamma, 1.8f, 2.6f, "%.2f", kTmDef.gamma, 0.02f, "Decode/encode gamma around the curve");
        ImGui::EndDisabled();
        ImGui::BeginDisabled(!t.enabled);
        ImGui::SeparatorText("Final image (works with every curve, also Game original)");
        Slider("Bloom / glow", &t.bloom, 0.0f, 3.0f, "%.2f", kTmDef.bloom, 0.05f, "Strength of the glow layer around bright things");
        Slider("Sharpen", &t.sharpen, 0.0f, 1.5f, "%.2f", kTmDef.sharpen, 0.05f, "Unsharp mask; counters the game's soft AA");
        Slider("Vignette", &t.vignette, 0.0f, 1.0f, "%.2f", kTmDef.vignette, 0.05f, "Darker screen edges");
        Slider("Temperature", &t.temperature, -1.0f, 1.0f, "%.2f", kTmDef.temperature, 0.05f, "- cooler / + warmer white balance");
        Slider("Tint", &t.tint, -1.0f, 1.0f, "%.2f", kTmDef.tint, 0.05f, "- green / + magenta");
        Slider("Vibrance", &t.vibrance, -1.0f, 1.0f, "%.2f", kTmDef.vibrance, 0.05f, "Boosts dull colours more than already-strong ones");
        Slider("Shadows lift", &t.lift, -0.1f, 0.1f, "%.3f", kTmDef.lift, 0.005f, "+ lifts the darkest areas, - crushes them");
        Slider("Highlights gain", &t.gain, 0.5f, 1.5f, "%.2f", kTmDef.gain, 0.02f, "Multiplier on the bright end");
        ImGui::EndDisabled();
        char st[256]; int busy = 0; Shaders_Status(st, sizeof(st), &busy);
        if (busy) ImGui::TextColored(ImVec4(1, 0.85f, 0.4f, 1), "compiling...");
        else if (strstr(st, "FAILED")) ImGui::TextColored(ImVec4(1, 0.4f, 0.4f, 1), "%s", st);
        else ImGui::TextDisabled("%s", st);
    }
    if (!g_comparing && memcmp(&t, &t0, sizeof(t))) Shaders_SetTm(t);

    // ---- lighting ----
    LightParams l; Lighting_Get(&l); LightParams l0 = l;
    TEST_OPEN();
    bool liOpen = ImGui::CollapsingHeader("Lighting", ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_AllowOverlap);
    if (SectionReset("li")) { int on = l.on; l = kLiDef; l.on = on; }
    if (liOpen) {
        bool en = l.on != 0; if (ImGui::Checkbox("Enabled##li", &en)) l.on = en; Tip("Off = game values (Ctrl+L)");
        ImGui::BeginDisabled(!l.on);
        ImGui::SeparatorText("Sun");
        Slider("Sun strength", &l.sun, 0.0f, 3.0f, "%.2f", 1, 0.05f, "Direct sunlight on land, ships and water");
        Tint("Sun tint", l.sunT, "Colour of the sunlight");
        if (ImGui::SmallButton("Warm sun")) { l.sunT[0] = 1.06f; l.sunT[1] = 1.0f; l.sunT[2] = 0.9f; } ImGui::SameLine();
        if (ImGui::SmallButton("Neutral sun")) { l.sunT[0] = l.sunT[1] = l.sunT[2] = 1; } ImGui::SameLine();
        if (ImGui::SmallButton("Cool sun")) { l.sunT[0] = 0.94f; l.sunT[1] = 1.0f; l.sunT[2] = 1.08f; }
        ImGui::SeparatorText("Shadows / sky fill");
        Slider("Fill strength", &l.amb, 0.0f, 3.0f, "%.2f", 1, 0.05f, "Ambient light in shadows: lower = darker, moodier");
        Tint("Fill tint", l.ambT, "Colour of the light in shadows");
        if (ImGui::SmallButton("Blue shadows")) { l.ambT[0] = 0.92f; l.ambT[1] = 1.0f; l.ambT[2] = 1.12f; } ImGui::SameLine();
        if (ImGui::SmallButton("Neutral shadows")) { l.ambT[0] = l.ambT[1] = l.ambT[2] = 1; }
        ImGui::SeparatorText("Fog");
        Slider("Fog colour strength", &l.fog, 0.0f, 3.0f, "%.2f", 1, 0.05f, "Brightness of the fog colour");
        Tint("Fog tint", l.fogT, "Colour of the fog");
        ImGui::EndDisabled();
        if (ImGui::TreeNode("Game's live values")) {
            float s[24]; Lighting_Seen(s);
            ImGui::Text("Sun colour    %.2f %.2f %.2f", s[0], s[1], s[2]);
            ImGui::Text("Shadowed sun  %.2f %.2f %.2f", s[4], s[5], s[6]);
            ImGui::Text("Fog colour    %.2f %.2f %.2f", s[16], s[17], s[18]);
            ImGui::TextDisabled("(before your sliders are applied)");
            ImGui::TreePop();
        }
    }
    if (!g_comparing && memcmp(&l, &l0, sizeof(l))) Lighting_Set(l);

    // ---- world ----
    WorldParams w; World_Get(&w); WorldParams w0 = w;
    WorldStats ws; World_Stats(&ws);
    TEST_OPEN();
    bool woOpen = ImGui::CollapsingHeader("Fog, shadows, water, flare", ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_AllowOverlap);
    if (SectionReset("wo")) { WorldParams d = kWoDef; d.on = w.on; d.todOn = w.todOn; memcpy(d.todSun, w.todSun, sizeof(float) * 9); w = d; }
    if (woOpen) {
        bool en = w.on != 0; if (ImGui::Checkbox("Enabled##wo", &en)) w.on = en; Tip("Off = game values for this section and Time of day");
        ImGui::BeginDisabled(!w.on);
        ImGui::SeparatorText("Distance fog");
        Slider("Fog start", &w.fogStart, 0.0f, 3.0f, "x%.2f", 1, 0.05f, "Where the haze begins: higher = clearer near the camera");
        Slider("Fog thickness", &w.fogDensity, 0.1f, 4.0f, "x%.2f", 1, 0.05f, "How quickly it reaches full fog: higher = thicker");
        Slider("Fog height falloff", &w.fogHeight, 0.1f, 4.0f, "x%.2f", 1, 0.05f, "How fast fog thins with height");
        ImGui::SeparatorText("Volumetric fog");
        Slider("Volumetric amount", &w.volFog, 0.0f, 3.0f, "x%.2f", 1, 0.05f, "The light-scattering fog volume (game clamps the result)");
        Tint("Volumetric tint", w.volFogT, "Colour of the volumetric fog light");
        ImGui::SeparatorText("Shadows");
        Slider("Shadow edge contrast", &w.shadowContrast, 0.3f, 3.0f, "x%.2f", 1, 0.05f, "Higher = crisper, darker shadow edges; lower = softer, lighter shadows");
        ImGui::SeparatorText("Water");
        Slider("Sun glint on water", &w.waterSun, 0.0f, 3.0f, "x%.2f", 1, 0.05f, "Sun colour used by the ocean surface");
        Slider("Wave bumpiness", &w.waterBump, 0.0f, 3.0f, "x%.2f", 1, 0.05f, "Normal-map strength of the ocean surface");
        ImGui::SeparatorText("Sun glare");
        Slider("Lens flare", &w.flare, 0.0f, 3.0f, "x%.2f", 1, 0.05f, "Lens flare brightness (bloom/glow is in Final image)");
        ImGui::EndDisabled();
        ImGui::TextDisabled("Hooked uploads/s: fog %ld | volumetric %ld | shadows %ld | water %ld | flare %ld", ws.up[0], ws.up[1], ws.up[2], ws.up[3], ws.up[4]);
        Tip("0 for a group while it is on screen = that control can't reach the game; tell Claude");
    }

    TEST_OPEN();
    bool todOpen = ImGui::CollapsingHeader("Time of day", ImGuiTreeNodeFlags_AllowOverlap);
    if (SectionReset("tod")) { for (int i = 0; i < 3; i++) w.todSun[i] = w.todFill[i] = w.todFog[i] = 1; }
    if (todOpen) {
        bool en = w.todOn != 0; if (ImGui::Checkbox("Separate day / dusk / night settings", &en)) w.todOn = en;
        Tip("Multiplies the Lighting section by the values below, blended by the sun's height");
        ImGui::Text("Now: sun height %.2f  ->  day %.0f%%  dusk %.0f%%  night %.0f%%", ws.sunHeight, ws.wDay * 100, ws.wDusk * 100, ws.wNight * 100);
        Tip("If this says night at noon, tell Claude (the sign of the sun height is not proven yet)");
        ImGui::BeginDisabled(!w.todOn || !w.on);
        static const char* ph[3] = {"Day", "Dusk", "Night"};
        for (int i = 0; i < 3; i++) {
            ImGui::SeparatorText(ph[i]); ImGui::PushID(i);
            Slider("Sun", &w.todSun[i], 0.0f, 3.0f, "x%.2f", 1, 0.05f, "Sun strength in this phase");
            Slider("Shadow fill", &w.todFill[i], 0.0f, 3.0f, "x%.2f", 1, 0.05f, "Fill light in shadows in this phase");
            Slider("Fog colour", &w.todFog[i], 0.0f, 3.0f, "x%.2f", 1, 0.05f, "Fog colour brightness in this phase");
            ImGui::PopID();
        }
        ImGui::EndDisabled();
    }
    if (!g_comparing && memcmp(&w, &w0, sizeof(w))) World_Set(w);

    // ---- switches ----
    TEST_OPEN();
    bool swOpen = ImGui::CollapsingHeader("Renderer switches", ImGuiTreeNodeFlags_AllowOverlap);
    if (SectionReset("sw")) for (int i = 0; i < Switches_Count(); i++) Switches_Set(i, -1);
    if (swOpen) {
        static const char* opts[] = {"game", "off (0)", "on (1)"};
        ImGui::TextDisabled("\"No...\" switches: on (1) = that effect is removed.");
        for (int i = 0; i < Switches_Count(); i++) {
            if (const char* cp = Switches_CpLabel(i)) {   // Community Patches Graphics.dll rewrites this byte every frame
                int gv = Switches_GameValue(i);
                ImGui::TextDisabled("%-22s now %s - Community Patches panel (Insert > Graphics): %s", Switches_Name(i), gv < 0 ? "?" : gv ? "1" : "0", cp);
                continue;
            }
            int v = Switches_Get(i) + 1;
            ImGui::PushID(i); ImGui::SetNextItemWidth(110);
            const bool forced = v != 0;
            if (forced) ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.85f, 0.4f, 1));
            if (ImGui::Combo("##sw", &v, opts, 3)) Switches_Set(i, v - 1);
            ImGui::SameLine(); int gv = Switches_GameValue(i);
            ImGui::Text("%s  (game: %s)", Switches_Name(i), gv < 0 ? "?" : gv ? "1" : "0");
            if (forced) ImGui::PopStyleColor();
            ImGui::PopID();
        }
    }

    // ---- help ----
    TEST_OPEN();
    if (ImGui::CollapsingHeader("Help")) {
        if (g_drawHosted) ImGui::BulletText("This panel lives in the Community Patches window (Insert). The game gets no input while it is open.");
        else ImGui::BulletText("F10: open/close this panel. The game gets no input while it is open.");
        ImGui::BulletText("R or right-click a slider: back to default. Yellow = changed from default.");
        ImGui::BulletText("Mouse wheel over a slider: nudge (hold Shift for fine). Ctrl+click: type a value.");
        ImGui::BulletText("Ctrl+Z / Ctrl+Y: undo / redo. Ctrl+S: save as the startup settings.");
        if (g_drawHosted) ImGui::BulletText("Outside this window: Ctrl+Y turns the lighting rework on/off."); else ImGui::BulletText("Outside the panel: Ctrl+Y lighting rework on/off, Ctrl+T tonemap on/off, Ctrl+L lighting on/off, Ctrl+F1..F12 switches.");
        ImGui::BulletText("Nothing is kept for the next launch until you Save (or load + save a preset).");
        ImGui::BulletText("Sky and clouds come from textures, not adjustable numbers; Temperature/Exposure still affect them.");
    }

    if (g_note[0] && GetTickCount() - g_noteAt < 4000) { ImGui::Separator(); ImGui::TextColored(ImVec4(0.5f, 1, 0.6f, 1), "%s", g_note); }
    if (g_drawHosted) ImGui::EndChild(); else ImGui::End();
    HistTrack();
}

// ---- per frame ----
void OnPresent(IDXGISwapChain* sc) {
    if (g_failed || AC4Mods_Hosted()) return;   // the panel lives in the Community Patches window
    const bool ctrl = (GetAsyncKeyState(VK_CONTROL) & 0x8000) != 0;
    const bool down = (GetAsyncKeyState(g_key) & 0x8000) && !ctrl && GetForegroundWindow() == g_hwnd;
    if (down && !g_keyWas) SetOpen(!g_open);
    g_keyWas = down;
    if (!g_open) return;

    DXGI_SWAP_CHAIN_DESC d{}; if (FAILED(sc->GetDesc(&d))) return;
    ID3D11Device* dev = nullptr; ID3D11DeviceContext* ctx = nullptr;
    if (FAILED(sc->GetDevice(__uuidof(ID3D11Device), (void**)&dev)) || !dev) { g_failed = true; Log("[overlay] GetDevice failed"); return; }
    dev->GetImmediateContext(&ctx);
    if (!g_ready) {
        IMGUI_CHECKVERSION();
        ImGui::CreateContext();
        ImGuiIO& io = ImGui::GetIO();
        io.IniFilename = nullptr; io.MouseDrawCursor = true;
        io.BackendFlags |= ImGuiBackendFlags_HasMouseCursors;
        ImGui::StyleColorsDark();
        ImGui::GetStyle().WindowRounding = 6; ImGui::GetStyle().Alpha = 0.95f;
        if (!ImGui_ImplDX11_Init(dev, ctx)) { g_failed = true; Log("[overlay] ImGui DX11 init failed"); ctx->Release(); dev->Release(); return; }
        g_hwnd = d.OutputWindow;
        g_origWndProc = (WNDPROC)SetWindowLongPtrA(g_hwnd, GWLP_WNDPROC, (LONG_PTR)&WndProc);
        QueryPerformanceFrequency(&g_qpf); QueryPerformanceCounter(&g_last);
        g_ready = true;
        Log("[overlay] ready: %ux%u fmt=%d hwnd %p subclassed=%d", d.BufferDesc.Width, d.BufferDesc.Height, (int)d.BufferDesc.Format, (void*)g_hwnd, g_origWndProc != nullptr);
        g_cx = d.BufferDesc.Width * 0.5f; g_cy = d.BufferDesc.Height * 0.5f;
    }
    if (!g_rtv) {
        ID3D11Texture2D* bb = nullptr;
        if (SUCCEEDED(sc->GetBuffer(0, __uuidof(ID3D11Texture2D), (void**)&bb)) && bb) { dev->CreateRenderTargetView(bb, nullptr, &g_rtv); bb->Release(); }
    }

    ImGuiIO& io = ImGui::GetIO();
    const float W = (float)d.BufferDesc.Width, H = (float)d.BufferDesc.Height;
    io.DisplaySize = ImVec2(W, H);
    io.FontGlobalScale = (H >= 1400 ? 1.6f : H >= 1000 ? 1.3f : 1.0f) * g_uiScale;
    LARGE_INTEGER now; QueryPerformanceCounter(&now);
    io.DeltaTime = (float)(now.QuadPart - g_last.QuadPart) / (float)g_qpf.QuadPart; if (io.DeltaTime <= 0) io.DeltaTime = 1e-3f;
    g_last = now;

    QMsg q[256]; int qn; int dx, dy; BYTE btn[3]; bool btnSeen, sawWm;
    EnterCriticalSection(&g_cs);
    qn = g_qn; memcpy(q, g_q, qn * sizeof(QMsg)); g_qn = 0;
    dx = g_diDx; dy = g_diDy; g_diDx = g_diDy = 0; int dz = g_diDz; g_diDz = 0; memcpy(btn, g_diBtn, 3); btnSeen = g_diBtnSeen; sawWm = g_sawWmMouse;
    LeaveCriticalSection(&g_cs);
    RECT r{}; GetClientRect(g_hwnd, &r);
    const float cw = (float)(r.right > 0 ? r.right : 1), ch = (float)(r.bottom > 0 ? r.bottom : 1);
    for (int i = 0; i < qn; i++) {
        UINT m = q[i].m; WPARAM w = q[i].w; LPARAM l = q[i].l;
        if (m == WM_MOUSEMOVE) { g_cx = (short)LOWORD(l) * W / cw; g_cy = (short)HIWORD(l) * H / ch; io.AddMousePosEvent(g_cx, g_cy); }
        else if (m == WM_LBUTTONDOWN || m == WM_LBUTTONDBLCLK) io.AddMouseButtonEvent(0, true);
        else if (m == WM_LBUTTONUP) io.AddMouseButtonEvent(0, false);
        else if (m == WM_RBUTTONDOWN) io.AddMouseButtonEvent(1, true);
        else if (m == WM_RBUTTONUP) io.AddMouseButtonEvent(1, false);
        else if (m == WM_MOUSEWHEEL) io.AddMouseWheelEvent(0, (float)GET_WHEEL_DELTA_WPARAM(w) / WHEEL_DELTA);
        else if (m == WM_CHAR) { if (w >= 32 && w < 0x10000) io.AddInputCharacter((unsigned)w); }
        else if (m == WM_KEYDOWN || m == WM_KEYUP || m == WM_SYSKEYDOWN || m == WM_SYSKEYUP) {
            bool dn = (m == WM_KEYDOWN || m == WM_SYSKEYDOWN);
            if (w == VK_CONTROL || w == VK_SHIFT || w == 'Z' || w == 'Y' || w == 'S') {}
            else { ImGuiKey k = VkToKey(w); if (k != ImGuiKey_None) io.AddKeyEvent(k, dn); }
        }
    }
    io.AddKeyEvent(ImGuiMod_Ctrl, (GetAsyncKeyState(VK_CONTROL) & 0x8000) != 0);   // modifiers polled: works even if
    io.AddKeyEvent(ImGuiMod_Shift, (GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0);    // the game swallows WM_KEY*
    {   // shortcut letters polled too (same reason); WM_CHAR still feeds text boxes
        static bool was[3]; const int vk[3] = {'Z', 'Y', 'S'}; const ImGuiKey k[3] = {ImGuiKey_Z, ImGuiKey_Y, ImGuiKey_S};
        for (int i = 0; i < 3; i++) { bool d = (GetAsyncKeyState(vk[i]) & 0x8000) != 0; if (d != was[i]) io.AddKeyEvent(k[i], d); was[i] = d; }
    }
    if (!sawWm && (dx || dy || btnSeen)) {   // DirectInput-only mouse
        g_cx = g_cx + dx * W / cw; g_cy = g_cy + dy * H / ch;
        if (g_cx < 0) g_cx = 0; if (g_cy < 0) g_cy = 0; if (g_cx > W - 1) g_cx = W - 1; if (g_cy > H - 1) g_cy = H - 1;
        io.AddMousePosEvent(g_cx, g_cy);
        if (dz) io.AddMouseWheelEvent(0, (float)dz / WHEEL_DELTA);
        static BYTE last[3];
        for (int b = 0; b < 2; b++) if ((btn[b] & 0x80) != (last[b] & 0x80)) io.AddMouseButtonEvent(b, (btn[b] & 0x80) != 0);
        memcpy(last, btn, 3);
    }

    ImGui_ImplDX11_NewFrame();
    ImGui::NewFrame();
    if (GetTickCount() >= g_hideUntil) Panel();
    ImGui::Render();
    if (g_rtv) {
        ID3D11RenderTargetView* rtv[8] = {}; ID3D11DepthStencilView* dsv = nullptr;
        ctx->OMGetRenderTargets(8, rtv, &dsv);
        ctx->OMSetRenderTargets(1, &g_rtv, nullptr);
        ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
        ctx->OMSetRenderTargets(8, rtv, dsv);
        for (auto* p : rtv) if (p) p->Release();
        if (dsv) dsv->Release();
    }
    ctx->Release(); dev->Release();
}

volatile LONG g_inPresent = 0;
int SehFilter(unsigned code) { Log("[overlay] exception 0x%08X in the overlay - overlay disabled", code); return EXCEPTION_EXECUTE_HANDLER; }
void SafeOnPresent(IDXGISwapChain* sc) { __try { OnPresent(sc); } __except (SehFilter(GetExceptionCode())) { g_failed = true; g_open = false; } }
HRESULT STDMETHODCALLTYPE h_Present(IDXGISwapChain* sc, UINT sync, UINT flags) {
    if (sc == g_sc) { if (InterlockedIncrement(&g_inPresent) == 1) SafeOnPresent(sc); InterlockedDecrement(&g_inPresent); }
    return o_Present(sc, sync, flags);
}
HRESULT STDMETHODCALLTYPE h_ResizeBuffers(IDXGISwapChain* sc, UINT n, UINT w, UINT h, DXGI_FORMAT f, UINT fl) {
    if (sc == g_sc && g_rtv) { g_rtv->Release(); g_rtv = nullptr; }
    HRESULT hr = o_ResizeBuffers(sc, n, w, h, f, fl);
    Log("[overlay] ResizeBuffers %ux%u hr=%08X", w, h, (unsigned)hr);
    return hr;
}

// ---- DirectInput: the game sees no keyboard/mouse while the panel is open ----
struct DiOrig { void* state; void* data; };
DiOrig g_diA{}, g_diW{};
struct DevType { void* dev; BYTE type; } g_devs[16]; int g_ndev = 0;
BYTE DeviceType(IDirectInputDevice8A* d, bool wide) {
    for (int i = 0; i < g_ndev; i++) if (g_devs[i].dev == d) return g_devs[i].type;
    HRESULT hr; DWORD t = 0;
    if (wide) { DIDEVICEINSTANCEW di{}; di.dwSize = sizeof(di); hr = ((IDirectInputDevice8W*)d)->GetDeviceInfo(&di); t = di.dwDevType; }
    else { DIDEVICEINSTANCEA di{}; di.dwSize = sizeof(di); hr = d->GetDeviceInfo(&di); t = di.dwDevType; }
    BYTE b = SUCCEEDED(hr) ? (BYTE)(t & 0xFF) : 0;
    if (g_ndev < 16) g_devs[g_ndev++] = DevType{d, b};
    Log("[overlay] dinput device %p type 0x%02X", (void*)d, b);
    return b;
}
template <DiOrig* O> struct DiHooks {
    static HRESULT STDMETHODCALLTYPE GetState(IDirectInputDevice8A* d, DWORD n, LPVOID p) {
        HRESULT hr = ((HRESULT(STDMETHODCALLTYPE*)(IDirectInputDevice8A*, DWORD, LPVOID))O->state)(d, n, p);
        if (g_open && SUCCEEDED(hr) && p) {
            if (DeviceType(d, O == &g_diW) == DI8DEVTYPE_MOUSE && n >= sizeof(DIMOUSESTATE)) {
                const DIMOUSESTATE* ms = (const DIMOUSESTATE*)p;
                EnterCriticalSection(&g_cs); g_diDx += ms->lX; g_diDy += ms->lY; g_diDz += ms->lZ; memcpy(g_diBtn, ms->rgbButtons, 3); g_diBtnSeen = true; LeaveCriticalSection(&g_cs);
            }
            memset(p, 0, n);
        }
        return hr;
    }
    static HRESULT STDMETHODCALLTYPE GetData(IDirectInputDevice8A* d, DWORD cb, LPDIDEVICEOBJECTDATA od, LPDWORD n, DWORD f) {
        HRESULT hr = ((HRESULT(STDMETHODCALLTYPE*)(IDirectInputDevice8A*, DWORD, LPDIDEVICEOBJECTDATA, LPDWORD, DWORD))O->data)(d, cb, od, n, f);
        if (g_open && SUCCEEDED(hr) && n && *n && od && !(f & DIGDD_PEEK)) {
            if (DeviceType(d, O == &g_diW) == DI8DEVTYPE_MOUSE && cb >= sizeof(DIDEVICEOBJECTDATA)) {
                EnterCriticalSection(&g_cs);
                for (DWORD i = 0; i < *n; i++) {
                    const DIDEVICEOBJECTDATA* e = (const DIDEVICEOBJECTDATA*)((const BYTE*)od + i * cb);
                    if (e->dwOfs == DIMOFS_Z) g_diDz += (int)e->dwData; else if (e->dwOfs == DIMOFS_X) g_diDx += (int)e->dwData; else if (e->dwOfs == DIMOFS_Y) g_diDy += (int)e->dwData;
                    else if (e->dwOfs >= DIMOFS_BUTTON0 && e->dwOfs <= DIMOFS_BUTTON2) { g_diBtn[e->dwOfs - DIMOFS_BUTTON0] = (BYTE)e->dwData; g_diBtnSeen = true; }
                }
                LeaveCriticalSection(&g_cs);
            }
            *n = 0;
        }
        return hr;
    }
};
typedef HRESULT(WINAPI* DirectInput8Create_t)(HINSTANCE, DWORD, REFIID, LPVOID*, LPUNKNOWN);
template <DiOrig* O> void HookDi(void** vt, const char* tag) {
    bool a = PatchSlot(vt, 9, (void*)&DiHooks<O>::GetState, &O->state);
    bool b = PatchSlot(vt, 10, (void*)&DiHooks<O>::GetData, &O->data);
    Log("[overlay] dinput %s device vt %p patched state=%d data=%d", tag, (void*)vt, a, b);
}
DWORD WINAPI DiThread(LPVOID) {
    char p[MAX_PATH]; GetSystemDirectoryA(p, MAX_PATH); strcat_s(p, "\\dinput8.dll");   // System32 copy, not the ASI loader proxy
    HMODULE m = LoadLibraryA(p);
    auto create = m ? (DirectInput8Create_t)GetProcAddress(m, "DirectInput8Create") : nullptr;
    if (!create) { Log("[overlay] DirectInput8Create not found"); return 0; }
    HMODULE self = GetModuleHandleA(nullptr);
    IDirectInput8A* a = nullptr; IDirectInput8W* w = nullptr;
    if (SUCCEEDED(create(self, DIRECTINPUT_VERSION, IID_IDirectInput8A, (void**)&a, nullptr))) {
        IDirectInputDevice8A* k = nullptr;
        if (SUCCEEDED(a->CreateDevice(GUID_SysKeyboard, &k, nullptr))) { HookDi<&g_diA>(*(void***)k, "A"); k->Release(); }
        a->Release();
    }
    if (SUCCEEDED(create(self, DIRECTINPUT_VERSION, IID_IDirectInput8W, (void**)&w, nullptr))) {
        IDirectInputDevice8W* k = nullptr;
        if (SUCCEEDED(w->CreateDevice(GUID_SysKeyboard, &k, nullptr))) {
            void** vt = *(void***)k;
            if (g_diA.state && vt[9] == (void*)&DiHooks<&g_diA>::GetState) Log("[overlay] dinput W shares the A vtable");
            else HookDi<&g_diW>(vt, "W");
            k->Release();
        }
        w->Release();
    }
    return 0;
}

}  // namespace
// Community Patches window (ZZ_AC4Mods.dll): draws the panel into its ImGui context. False if the layouts differ.
bool Gfx_PanelVisible() { return g_panelDrawn && (int)(GetTickCount() - g_panelDrawn) < 250; }   // Ctrl+Y is Redo while it shows
bool Gfx_HostPanel(const AC4ModsUi* ui) {
    return AC4Mods_InHost(ui, [] { g_drawHosted = true; Panel(); g_drawHosted = false; });
}
#ifdef AC4GFX_TEST
void Overlay_TestPanel() { Panel(); }
#endif

void Overlay_InstallEarly() {
    InitializeCriticalSection(&g_cs);
    g_key = GetPrivateProfileIntA("Overlay", "Key", VK_F10, g_ini);
    if (!GetPrivateProfileIntA("Overlay", "Enabled", 1, g_ini)) { Log("[overlay] disabled in ini"); return; }
    HMODULE dx = GetModuleHandleA("dxgi.dll");
    void* real = dx ? (void*)GetProcAddress(dx, "CreateDXGIFactory1") : nullptr;
    void* cur = *kIatCreateDXGIFactory1;
    if (!real || cur != real) { Log("[overlay] IAT 0x1E3A618 = %p, dxgi!CreateDXGIFactory1 = %p: not patched (overlay off)", cur, real); return; }
    o_CreateFactory1 = (CreateDXGIFactory1_t)real;
    bool ok = PatchSlot(kIatCreateDXGIFactory1, 0, (void*)&h_CreateDXGIFactory1, nullptr);
    Log("[overlay] IAT CreateDXGIFactory1 patched=%d, key=0x%X", ok, g_key);
}
void Overlay_Start() {
    if (o_CreateFactory1) CreateThread(nullptr, 0, DiThread, nullptr, 0, nullptr);
}
