// AC4Healing HUD: rum flask counter drawn in the game's own Present.
// No dummy device / window: AC4Main (graphics overlay) patches the swap chain vtable slot 8 (Present) when the game
// creates its swap chain, and AC4Hotswap chains onto that. This file waits until the slot points into the last of those
// modules, then chains in front of it (our draw, then theirs, then the game's). The vtable is found by scanning dxgi.dll
// for a pointer table whose slots 0-7 and 9-12 are dxgi code and whose slot 8 is that module's Present hook.
#include <windows.h>
#include <d3d11.h>
#include <dxgi.h>
#include <stdint.h>
#include <math.h>
#include <string.h>
#include <stdlib.h>
#include "imgui.h"
#include "backends/imgui_impl_dx11.h"

void Log(const char* fmt, ...);
namespace hud {
struct State { volatile LONG flasks, maxFlasks; volatile DWORD lastTick, lastChange; };
State g = {-1, 3, 0, 0};
struct Cfg { int enabled; float x, y, scale, fadeAfter; };
Cfg cfg = {1, 0.123f, 0.122f, 0.9f, 0.0f};

typedef HRESULT(STDMETHODCALLTYPE* Present_t)(IDXGISwapChain*, UINT, UINT);
static Present_t o_Present = nullptr;
static IDXGISwapChain* g_sc = nullptr;
static ID3D11Device* g_dev = nullptr; static ID3D11DeviceContext* g_ctx = nullptr;
static bool g_init = false, g_failed = false;
static volatile LONG g_in = 0;

static void DrawBottle(ImDrawList* dl, ImVec2 p, float h, bool full, float a) {
    const float w = h * 0.46f, neckW = w * 0.36f, neckH = h * 0.26f, corkH = h * 0.1f;
    const ImU32 shadow = IM_COL32(0, 0, 0, (int)(150 * a));
    const ImU32 line = IM_COL32(235, 232, 220, (int)((full ? 235 : 110) * a));
    const ImU32 fill = IM_COL32(196, 120, 34, (int)(225 * a));        // rum amber
    const ImU32 fillHi = IM_COL32(242, 186, 92, (int)(200 * a));
    const ImU32 cork = IM_COL32(150, 110, 70, (int)((full ? 230 : 90) * a));
    const float th = h * 0.06f > 1.5f ? h * 0.06f : 1.5f;
    ImVec2 b0(p.x, p.y + corkH + neckH), b1(p.x + w, p.y + h);
    ImVec2 n0(p.x + (w - neckW) * 0.5f, p.y + corkH), n1(n0.x + neckW, b0.y + th);
    ImVec2 c0(n0.x - th * 0.3f, p.y), c1(n1.x + th * 0.3f, p.y + corkH);
    ImVec2 o(th * 0.7f, th * 0.7f);
    // drop shadow, like the game's HUD glyphs
    dl->AddRectFilled(ImVec2(b0.x + o.x, b0.y + o.y), ImVec2(b1.x + o.x, b1.y + o.y), shadow, w * 0.3f);
    dl->AddRectFilled(ImVec2(n0.x + o.x, n0.y + o.y), ImVec2(n1.x + o.x, n1.y + o.y), shadow);
    if (full) {
        dl->AddRectFilled(ImVec2(b0.x + th, b0.y + h * 0.12f), ImVec2(b1.x - th, b1.y - th), fill, w * 0.25f);
        dl->AddRectFilled(ImVec2(b0.x + th * 1.8f, b0.y + h * 0.16f), ImVec2(b0.x + th * 1.8f + w * 0.14f, b1.y - h * 0.12f), fillHi, w * 0.1f);
    }
    dl->AddRect(b0, b1, line, w * 0.3f, 0, th);
    dl->AddRect(n0, n1, line, 0, 0, th);
    dl->AddRectFilled(c0, c1, cork, th * 0.5f);
}

static void Draw(float W, float H) {
    const DWORD now = GetTickCount();
    if (!cfg.enabled || g.flasks < 0 || now - g.lastTick > 400) return;   // only while the player updates (in world, not paused)
    float a = 1.0f;
    if (cfg.fadeAfter > 0) { const float t = (now - g.lastChange) / 1000.0f; a = t < cfg.fadeAfter ? 1.0f : t < cfg.fadeAfter + 1 ? 1.0f - (t - cfg.fadeAfter) : 0.0f; }
    if (a <= 0) return;
    ImDrawList* dl = ImGui::GetForegroundDrawList();
    const float h = H * 0.034f * cfg.scale, gap = h * 0.22f;
    ImVec2 p(W * cfg.x, H * cfg.y);
    const int n = g.maxFlasks > 12 ? 12 : g.maxFlasks;
    for (int i = 0; i < n; ++i) { DrawBottle(dl, p, h, i < g.flasks, a); p.x += h * 0.46f + gap; }
}

static void Grab(IDXGISwapChain* sc);
static void OnPresent(IDXGISwapChain* sc) {
    if (g_failed) return;
    if (!g_sc) {
        DXGI_SWAP_CHAIN_DESC d{};
        if (FAILED(sc->GetDesc(&d)) || d.BufferDesc.Width < 640 || !d.OutputWindow) return;
        g_sc = sc;
    }
    if (sc != g_sc) return;
    if (!g_init) {
        if (FAILED(sc->GetDevice(__uuidof(ID3D11Device), (void**)&g_dev)) || !g_dev) { g_failed = true; Log("hud: no D3D11 device"); return; }
        g_dev->GetImmediateContext(&g_ctx);
        ImGui::CreateContext();
        ImGuiIO& io = ImGui::GetIO(); io.IniFilename = nullptr; io.LogFilename = nullptr;
        if (!ImGui_ImplDX11_Init(g_dev, g_ctx)) { g_failed = true; Log("hud: ImGui DX11 init failed"); return; }
        g_init = true; Log("hud: ready on swap chain %p", (void*)sc);
    }
    ID3D11Texture2D* bb = nullptr;
    if (FAILED(sc->GetBuffer(0, __uuidof(ID3D11Texture2D), (void**)&bb)) || !bb) return;
    D3D11_TEXTURE2D_DESC td; bb->GetDesc(&td);
    ID3D11RenderTargetView* rtv = nullptr;
    const HRESULT hr = g_dev->CreateRenderTargetView(bb, nullptr, &rtv);
    bb->Release();
    if (FAILED(hr) || !rtv) return;
    ImGuiIO& io = ImGui::GetIO();
    io.DisplaySize = ImVec2((float)td.Width, (float)td.Height);
    static LARGE_INTEGER f, last; LARGE_INTEGER t; if (!f.QuadPart) QueryPerformanceFrequency(&f); QueryPerformanceCounter(&t);
    io.DeltaTime = last.QuadPart ? (float)(t.QuadPart - last.QuadPart) / f.QuadPart : 1.0f / 60; if (io.DeltaTime <= 0) io.DeltaTime = 1.0f / 60; last = t;
    ImGui_ImplDX11_NewFrame();
    ImGui::NewFrame();
    Draw(io.DisplaySize.x, io.DisplaySize.y);
    ImGui::Render();
    ID3D11RenderTargetView* oldRtv[D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT] = {}; ID3D11DepthStencilView* oldDsv = nullptr;
    g_ctx->OMGetRenderTargets(D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT, oldRtv, &oldDsv);
    g_ctx->OMSetRenderTargets(1, &rtv, nullptr);
    ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
    g_ctx->OMSetRenderTargets(D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT, oldRtv, oldDsv);
    for (auto* r : oldRtv) if (r) r->Release();
    if (oldDsv) oldDsv->Release();
    rtv->Release();
    Grab(sc);
}
// test aid: if plugins\AC4Healing.grab exists, the next frame (after the HUD) is saved to plugins\AC4Healing_shot.bmp (half size)
static void Grab(IDXGISwapChain* sc) {
    static DWORD lastCheck = 0; const DWORD now = GetTickCount();
    if (now - lastCheck < 500) return; lastCheck = now;
    char dir[MAX_PATH]; HMODULE me = nullptr;
    GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCSTR)&Grab, &me);
    GetModuleFileNameA(me, dir, MAX_PATH); if (char* e = strrchr(dir, '\\')) e[1] = 0;
    char flag[MAX_PATH], out[MAX_PATH]; wsprintfA(flag, "%sAC4Healing.grab", dir); wsprintfA(out, "%sAC4Healing_shot.bmp", dir);
    if (GetFileAttributesA(flag) == INVALID_FILE_ATTRIBUTES) return;
    DeleteFileA(flag);
    ID3D11Texture2D *bb = nullptr, *st = nullptr;
    if (FAILED(sc->GetBuffer(0, __uuidof(ID3D11Texture2D), (void**)&bb)) || !bb) return;
    D3D11_TEXTURE2D_DESC d; bb->GetDesc(&d);
    D3D11_TEXTURE2D_DESC sd = d; sd.Usage = D3D11_USAGE_STAGING; sd.BindFlags = 0; sd.CPUAccessFlags = D3D11_CPU_ACCESS_READ; sd.MiscFlags = 0;
    sd.SampleDesc.Count = 1; sd.SampleDesc.Quality = 0; sd.MipLevels = 1; sd.ArraySize = 1;
    if (SUCCEEDED(g_dev->CreateTexture2D(&sd, nullptr, &st)) && st) {
        if (d.SampleDesc.Count > 1) g_ctx->ResolveSubresource(st, 0, bb, 0, d.Format); else g_ctx->CopyResource(st, bb);
        D3D11_MAPPED_SUBRESOURCE m;
        if (SUCCEEDED(g_ctx->Map(st, 0, D3D11_MAP_READ, 0, &m))) {
            const int w = (int)d.Width / 2, h = (int)d.Height / 2, row = (w * 3 + 3) & ~3;
            const bool bgra = d.Format == DXGI_FORMAT_B8G8R8A8_UNORM || d.Format == DXGI_FORMAT_B8G8R8A8_UNORM_SRGB;
            uint8_t* px = (uint8_t*)malloc((size_t)row * h);
            for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) {
                const uint8_t* s4 = (const uint8_t*)m.pData + (size_t)(y * 2) * m.RowPitch + (size_t)(x * 2) * 4;
                uint8_t* o = px + (size_t)(h - 1 - y) * row + x * 3;
                if (bgra) { o[0] = s4[0]; o[1] = s4[1]; o[2] = s4[2]; } else { o[0] = s4[2]; o[1] = s4[1]; o[2] = s4[0]; }
            }
            g_ctx->Unmap(st, 0);
            BITMAPFILEHEADER fh{}; BITMAPINFOHEADER ih{};
            ih.biSize = sizeof ih; ih.biWidth = w; ih.biHeight = h; ih.biPlanes = 1; ih.biBitCount = 24; ih.biSizeImage = row * h;
            fh.bfType = 0x4D42; fh.bfOffBits = sizeof fh + sizeof ih; fh.bfSize = fh.bfOffBits + ih.biSizeImage;
            HANDLE f = CreateFileA(out, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
            if (f != INVALID_HANDLE_VALUE) { DWORD wr; WriteFile(f, &fh, sizeof fh, &wr, 0); WriteFile(f, &ih, sizeof ih, &wr, 0); WriteFile(f, px, ih.biSizeImage, &wr, 0); CloseHandle(f); }
            free(px); Log("hud: frame saved %dx%d (format %d)", w, h, (int)d.Format);
        }
        st->Release();
    }
    bb->Release();
}
static void SafeOnPresent(IDXGISwapChain* sc) { __try { OnPresent(sc); } __except (1) { g_failed = true; Log("hud: exception 0x%08X - HUD off", GetExceptionCode()); } }
static HRESULT STDMETHODCALLTYPE h_Present(IDXGISwapChain* sc, UINT sync, UINT flags) {
    if (InterlockedIncrement(&g_in) == 1) SafeOnPresent(sc);
    InterlockedDecrement(&g_in);
    return o_Present(sc, sync, flags);
}

static bool InModule(uintptr_t v, HMODULE m) {
    if (!m) return false;
    auto* dos = (IMAGE_DOS_HEADER*)m; auto* nt = (IMAGE_NT_HEADERS*)((uint8_t*)m + dos->e_lfanew);
    return v >= (uintptr_t)m && v < (uintptr_t)m + nt->OptionalHeader.SizeOfImage;
}
// finds the dxgi vtable whose slot 8 points into `owner`; returns the slot address or 0
static uintptr_t FindPresentSlot(HMODULE dxgi, HMODULE owner) {
    auto* dos = (IMAGE_DOS_HEADER*)dxgi; auto* nt = (IMAGE_NT_HEADERS*)((uint8_t*)dxgi + dos->e_lfanew);
    auto* sec = IMAGE_FIRST_SECTION(nt);
    for (int s = 0; s < nt->FileHeader.NumberOfSections; ++s, ++sec) {
        // dxgi keeps its vtables in .text (live: CDXGISwapChain vtable at dxgi+0x20C4), so every section is scanned
        const uintptr_t b = (uintptr_t)dxgi + sec->VirtualAddress, e = b + sec->Misc.VirtualSize;
        for (uintptr_t a = b + 32; a + 24 <= e; a += 4) {
            uintptr_t v; __try { v = *(uintptr_t*)a; } __except (1) { break; }
            if (!InModule(v, owner)) continue;
            const uintptr_t* vt = (const uintptr_t*)(a - 32);
            bool ok = true;
            // swap chain shape: slot 8 (Present) and slot 13 (ResizeBuffers, AC4Main hooks both) outside dxgi, every other
            // slot 0..12 inside. Without the slot-13 test the DXGI factory vtable also matched (AC4Gfx hooks its CreateSwapChain
            // in that table's slot 10 = this layout's slot 8): a 4-arg call landed in our 3-arg Present hook -> 0xC0000409
            // (compat thread, cdb on the AC4-MAIN dump, 2026-12-14).
            __try { for (int k = 0; k < 14 && ok; ++k) { if (k == 8) continue; if (k == 13) { if (InModule(vt[13], dxgi)) ok = false; } else if (!InModule(vt[k], dxgi)) ok = false; } } __except (1) { ok = false; }
            if (ok) return a;
        }
    }
    return 0;
}
static DWORD WINAPI InstallThread(LPVOID) {
    // wait (max 10 min: the swap chain exists only after the game window is up) for the Present owner
    for (int i = 0; i < 6000; ++i) {
        HMODULE dxgi = GetModuleHandleA("dxgi.dll");
        // The slot points into whichever of our overlays hooked Present last (AC4Rope chains in front of AC4Hotswap,
        // which chains in front of AC4Main); try each that is loaded.
        HMODULE owners[3] = { GetModuleHandleA("AC4Rope.asi"), GetModuleHandleA("AC4Hotswap.asi"), GetModuleHandleA("AC4Main.asi") };
        HMODULE owner = owners[0] ? owners[0] : owners[1] ? owners[1] : owners[2];
        uintptr_t slot = 0;
        // AC4Hotswap loaded = never take AC4Main's slot directly (wait for Hotswap to chain onto it), as AC4Rope does
        for (int k = 0; k < 3; ++k) { if (k == 2 && owners[1]) break; if (dxgi && owners[k] && (slot = FindPresentSlot(dxgi, owners[k])) != 0) { owner = owners[k]; break; } }
        if (dxgi && owner) {
            if (slot) {
                o_Present = *(Present_t*)slot;
                DWORD old; VirtualProtect((void*)slot, 4, PAGE_READWRITE, &old);
                *(void**)slot = (void*)&h_Present;
                VirtualProtect((void*)slot, 4, old, &old);
                char nm[MAX_PATH]; GetModuleFileNameA(owner, nm, MAX_PATH);
                Log("hud: Present chained at dxgi slot %08X in front of %p (%s)", (unsigned)slot, (void*)o_Present, strrchr(nm, '\\') ? strrchr(nm, '\\') + 1 : nm);
                return 0;
            }
        }
        if (dxgi && !owner && i == 300) { Log("hud: no AC4Main/AC4Hotswap/AC4Rope Present hook to chain onto - flask HUD off"); return 0; }
        Sleep(100);
    }
    Log("hud: Present slot not found in 10 min - flask HUD off");
    return 0;
}
void Start() { CreateThread(nullptr, 0, InstallThread, nullptr, 0, nullptr); }
}  // namespace hud
