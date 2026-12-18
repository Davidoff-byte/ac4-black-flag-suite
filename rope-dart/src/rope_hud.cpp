// AC4Rope crosshair: drawn in the game's own Present, chained like the healing mod's flask HUD (D:\AC4-HEAL\src\hud.cpp):
// AC4Main patches the swap chain vtable slot 8 (Present), AC4Hotswap / AC4Healing chain onto it; we chain in front of
// the newest. ImGui 1.91.5 (AC4Main's copy) in its own context. State comes from the game-thread pump in rope.cpp.
#include <windows.h>
#include <d3d11.h>
#include <dxgi.h>
#include <stdint.h>
#include <math.h>
#include <string.h>
#include "imgui.h"
#include "backends/imgui_impl_dx11.h"

void Log(const char* fmt, ...);
namespace rhud {
volatile LONG g_state = 0; volatile DWORD g_tick = 0;
struct Cfg { int enabled; float size; };
Cfg cfg = {1, 1.0f};

typedef HRESULT(STDMETHODCALLTYPE* Present_t)(IDXGISwapChain*, UINT, UINT);
static Present_t o_Present = nullptr;
static IDXGISwapChain* g_sc = nullptr;
static ID3D11Device* g_dev = nullptr; static ID3D11DeviceContext* g_ctx = nullptr;
static bool g_init = false, g_failed = false;
static volatile LONG g_in = 0;

static void Draw(float W, float H) {
    const DWORD now = GetTickCount();
    const LONG st = g_state;
    if (st <= 0 || now - g_tick > 300) return;   // only while the player updates (in world, not paused) with the rope dart
    ImDrawList* dl = ImGui::GetForegroundDrawList();
    const ImVec2 c(W * 0.5f, H * 0.5f);
    const float r = H * 0.011f * cfg.size, t = H > 1200 ? 2.0f : 1.5f;
    const ImU32 shadow = IM_COL32(0, 0, 0, 110);
    if (st == 2) {   // a shot here makes a rope: bright ring with a filled dot, slow pulse
        const float pulse = 0.5f + 0.5f * sinf(now * 0.008f);
        const ImU32 col = IM_COL32(255, 214, 90, 235), glow = IM_COL32(255, 214, 90, (int)(50 + 60 * pulse));
        dl->AddCircle(c, r * 1.15f + 1, shadow, 32, t + 1.5f);
        dl->AddCircle(c, r * (1.35f + 0.25f * pulse), glow, 32, t);
        dl->AddCircle(c, r * 1.15f, col, 32, t);
        dl->AddCircleFilled(c, r * 0.28f, col, 16);
    } else {         // nothing to swing from here: a small dim cross
        const ImU32 col = IM_COL32(230, 230, 230, 120);
        const float g = r * 0.35f, l = r * 0.9f;
        const ImVec2 d[4][2] = {{{c.x - l, c.y}, {c.x - g, c.y}}, {{c.x + g, c.y}, {c.x + l, c.y}}, {{c.x, c.y - l}, {c.x, c.y - g}}, {{c.x, c.y + g}, {c.x, c.y + l}}};
        for (auto& s : d) dl->AddLine(s[0], s[1], shadow, t + 1.5f);
        for (auto& s : d) dl->AddLine(s[0], s[1], col, t);
    }
}

static void OnPresent(IDXGISwapChain* sc) {
    if (g_failed) return;
    if (!g_sc) {
        DXGI_SWAP_CHAIN_DESC d{};
        if (FAILED(sc->GetDesc(&d)) || d.BufferDesc.Width < 640 || !d.OutputWindow) return;
        g_sc = sc;
    }
    if (sc != g_sc) return;
    if (!g_init) {
        if (FAILED(sc->GetDevice(__uuidof(ID3D11Device), (void**)&g_dev)) || !g_dev) { g_failed = true; Log("crosshair: no D3D11 device"); return; }
        g_dev->GetImmediateContext(&g_ctx);
        ImGui::CreateContext();
        ImGuiIO& io = ImGui::GetIO(); io.IniFilename = nullptr; io.LogFilename = nullptr;
        if (!ImGui_ImplDX11_Init(g_dev, g_ctx)) { g_failed = true; Log("crosshair: ImGui DX11 init failed"); return; }
        g_init = true; Log("crosshair: ready on swap chain %p", (void*)sc);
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
}
static void SafeOnPresent(IDXGISwapChain* sc) { __try { OnPresent(sc); } __except (1) { g_failed = true; Log("crosshair: exception 0x%08X - crosshair off", GetExceptionCode()); } }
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
        for (uintptr_t a = b + 32; a + 20 <= e; a += 4) {
            uintptr_t v; __try { v = *(uintptr_t*)a; } __except (1) { break; }
            if (!InModule(v, owner)) continue;
            const uintptr_t* vt = (const uintptr_t*)(a - 32);
            bool ok = true;
            __try { for (int k = 0; k < 13 && ok; ++k) if (k != 8 && !InModule(vt[k], dxgi)) ok = false; } __except (1) { ok = false; }
            if (ok) return a;
        }
    }
    return 0;
}
// Present owners in chain order (each chains in front of the previous one). We go in front of the newest one
// present; the slot is written with a compare-exchange so another mod writing it at the same time is not lost.
static DWORD WINAPI InstallThread(LPVOID) {
    static const char* kOwners[] = {"AC4Healing.asi", "AC4Hotswap.asi", "AC4Main.asi"};
    for (int i = 0; i < 6000; ++i) {
        HMODULE dxgi = GetModuleHandleA("dxgi.dll");
        HMODULE owner = nullptr;
        for (const char* n : kOwners) if ((owner = GetModuleHandleA(n)) != nullptr) break;
        if (dxgi && owner) {
            uintptr_t slot = 0;
            // AC4Hotswap loaded = wait until it has chained onto AC4Main (going in front of AC4Main first would hide
            // AC4Main's slot from it); AC4Main alone = chain onto AC4Main.
            const bool hs = GetModuleHandleA("AC4Hotswap.asi") != nullptr;
            for (int k = 0; k < 3; ++k) {
                if (hs && k == 2) break;
                HMODULE m = GetModuleHandleA(kOwners[k]);
                if (m && (slot = FindPresentSlot(dxgi, m)) != 0) { owner = m; break; }
            }
            if (slot) {
                const Present_t cur = *(Present_t*)slot;
                o_Present = cur;
                DWORD old; VirtualProtect((void*)slot, 4, PAGE_READWRITE, &old);
                const bool won = InterlockedCompareExchange((volatile LONG*)slot, (LONG)(uintptr_t)&h_Present, (LONG)(uintptr_t)cur) == (LONG)(uintptr_t)cur;
                VirtualProtect((void*)slot, 4, old, &old);
                if (won) {
                    char nm[MAX_PATH]; GetModuleFileNameA(owner, nm, MAX_PATH);
                    Log("crosshair: Present chained at dxgi slot %08X in front of %p (%s)", (unsigned)slot, (void*)o_Present, strrchr(nm, '\\') ? strrchr(nm, '\\') + 1 : nm);
                    return 0;
                }
            }
        }
        if (dxgi && !owner && i == 300) { Log("crosshair: no AC4Main/AC4Hotswap/AC4Healing Present hook to chain onto - crosshair off"); return 0; }
        Sleep(100);
    }
    Log("crosshair: Present slot not found in 10 min - crosshair off");
    return 0;
}
void Start() { CreateThread(nullptr, 0, InstallThread, nullptr, 0, nullptr); }
}  // namespace rhud
