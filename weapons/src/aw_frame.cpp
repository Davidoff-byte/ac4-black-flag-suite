// Game-only frame grab: Present hook (IDXGISwapChain vtable slot 8, found through a dummy swap chain) copies the next
// presented back buffer to plugins\frames\<name>.bmp (halved above 1280 wide). Adapted from the co-op branch
// src/pilot.cpp GrabFrame/TryPatchPresent (read-only copy). Cmd verb: "frame <name>". ini [General] FrameGrab=1.
#include <windows.h>
#include <d3d11.h>
#include <cstdio>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include "aw.h"

namespace {
typedef HRESULT(STDMETHODCALLTYPE* Present_t)(IDXGISwapChain*, UINT, UINT);
Present_t g_real = nullptr;
volatile LONG g_req = 0, g_tried = 0;
char g_name[64] = "frame";

void Grab(IDXGISwapChain* chain) {
    ID3D11Texture2D *bb = nullptr, *st = nullptr; ID3D11Device* dev = nullptr; ID3D11DeviceContext* ctx = nullptr;
    if (FAILED(chain->GetBuffer(0, __uuidof(ID3D11Texture2D), (void**)&bb)) || !bb) { Log("frame: no back buffer"); return; }
    bb->GetDevice(&dev); dev->GetImmediateContext(&ctx);
    D3D11_TEXTURE2D_DESC d; bb->GetDesc(&d);
    D3D11_TEXTURE2D_DESC sd = d; sd.Usage = D3D11_USAGE_STAGING; sd.BindFlags = 0; sd.CPUAccessFlags = D3D11_CPU_ACCESS_READ; sd.MiscFlags = 0;
    sd.SampleDesc.Count = 1; sd.SampleDesc.Quality = 0; sd.MipLevels = 1; sd.ArraySize = 1;
    if (SUCCEEDED(dev->CreateTexture2D(&sd, nullptr, &st)) && st) {
        if (d.SampleDesc.Count > 1) ctx->ResolveSubresource(st, 0, bb, 0, d.Format); else ctx->CopyResource(st, bb);
        D3D11_MAPPED_SUBRESOURCE m;
        if (SUCCEEDED(ctx->Map(st, 0, D3D11_MAP_READ, 0, &m))) {
            const int step = d.Width > 1280 ? 2 : 1, w = (int)d.Width / step, h = (int)d.Height / step, row = (w * 3 + 3) & ~3;
            const bool bgra = d.Format == DXGI_FORMAT_B8G8R8A8_UNORM || d.Format == DXGI_FORMAT_B8G8R8A8_UNORM_SRGB;
            char dir[MAX_PATH], path[MAX_PATH];
            sprintf_s(dir, "%sframes", g_dir); CreateDirectoryA(dir, nullptr);
            sprintf_s(path, "%s\\%s.bmp", dir, g_name);
            FILE* f = nullptr;
            if (fopen_s(&f, path, "wb") == 0 && f) {
                const uint32_t img = (uint32_t)(row * h), fsz = 54 + img, off = 54, hs = 40; int32_t ww = w, hh = -h; uint16_t pl = 1, bpp = 24;
                uint8_t hd[54] = {'B', 'M'};
                memcpy(hd + 2, &fsz, 4); memcpy(hd + 10, &off, 4); memcpy(hd + 14, &hs, 4); memcpy(hd + 18, &ww, 4); memcpy(hd + 22, &hh, 4);
                memcpy(hd + 26, &pl, 2); memcpy(hd + 28, &bpp, 2); memcpy(hd + 34, &img, 4);
                fwrite(hd, 1, 54, f);
                uint8_t* line = (uint8_t*)malloc(row);
                for (int y = 0; y < h && line; ++y) {
                    const uint8_t* src = (const uint8_t*)m.pData + (size_t)(y * step) * m.RowPitch;
                    memset(line, 0, row);
                    for (int x = 0; x < w; ++x) { const uint8_t* px = src + (size_t)(x * step) * 4;
                        line[x * 3] = bgra ? px[0] : px[2]; line[x * 3 + 1] = px[1]; line[x * 3 + 2] = bgra ? px[2] : px[0]; }
                    fwrite(line, 1, row, f);
                }
                free(line); fclose(f);
                Log("frame: %ux%u fmt %u -> %s", d.Width, d.Height, (unsigned)d.Format, path);
            }
            ctx->Unmap(st, 0);
        }
        st->Release();
    }
    ctx->Release(); dev->Release(); bb->Release();
}
HRESULT STDMETHODCALLTYPE FakePresent(IDXGISwapChain* c, UINT sync, UINT flags) {
    if (!(flags & DXGI_PRESENT_TEST) && InterlockedExchange(&g_req, 0)) { __try { Grab(c); } __except (1) { Log("frame: EXCEPTION 0x%08X", GetExceptionCode()); } }
    return g_real(c, sync, flags);
}
void Patch() {
    if (InterlockedExchange(&g_tried, 1)) return;
    HMODULE d3d = GetModuleHandleA("d3d11.dll");
    typedef HRESULT(WINAPI * Create_t)(IDXGIAdapter*, D3D_DRIVER_TYPE, HMODULE, UINT, const D3D_FEATURE_LEVEL*, UINT, UINT,
        const DXGI_SWAP_CHAIN_DESC*, IDXGISwapChain**, ID3D11Device**, D3D_FEATURE_LEVEL*, ID3D11DeviceContext**);
    Create_t create = d3d ? (Create_t)GetProcAddress(d3d, "D3D11CreateDeviceAndSwapChain") : nullptr;
    if (!create) { g_tried = 0; return; }
    HWND dummy = CreateWindowExA(0, "STATIC", "aw-dummy", WS_OVERLAPPED, 0, 0, 64, 64, nullptr, nullptr, nullptr, nullptr);
    if (!dummy) return;
    DXGI_SWAP_CHAIN_DESC d = {};
    d.BufferCount = 1; d.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM; d.BufferDesc.Width = d.BufferDesc.Height = 64;
    d.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT; d.OutputWindow = dummy; d.SampleDesc.Count = 1; d.Windowed = TRUE;
    IDXGISwapChain* chain = nullptr; ID3D11Device* dev = nullptr; ID3D11DeviceContext* ctx = nullptr;
    if (SUCCEEDED(create(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, nullptr, 0, D3D11_SDK_VERSION, &d, &chain, &dev, nullptr, &ctx)) && chain) {
        void** t = *(void***)chain; DWORD old;
        if (VirtualProtect(t + 8, 4, PAGE_READWRITE, &old)) { g_real = (Present_t)t[8]; t[8] = (void*)&FakePresent; VirtualProtect(t + 8, 4, old, &old); }
    }
    if (chain) chain->Release(); if (ctx) ctx->Release(); if (dev) dev->Release();
    DestroyWindow(dummy);
    Log("frame: Present patched=%d", g_real ? 1 : 0);
}
}  // namespace

namespace aw {
void FrameCmd(const char* name) {
    if (!IniI("General", "FrameGrab", 1)) return;
    Patch();
    if (!g_real) { Log("frame: Present not patched"); return; }
    strncpy_s(g_name, name && *name ? name : "frame", _TRUNCATE);
    InterlockedExchange(&g_req, 1);
}
}
