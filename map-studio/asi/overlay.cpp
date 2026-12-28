#include <array>
#include <vector>
#include <algorithm>
// Map creator overlay: the editor's on-screen panel, drawn over the game's frame while the editor camera is on.
// Layout after Far Cry 4's map editor (tool tabs down the left, a library strip along the bottom, the cursor in the
// middle, a control legend bottom right) in AC4's own look (dark translucent panels, thin light rules, white capitals,
// round button glyphs in the pad's colours).
//
// Hook: IDXGISwapChain::Present, vtable slot 8. The vtable lives in dxgi.dll and is shared by every swap chain, so a
// throwaway swap chain on a hidden window gives its address (as AU-RW's focus shim and the AC4-SDK pilot do); the
// slot's current value is kept and called, so another plug-in's hook on the same slot stays in the chain.
// Drawing: Dear ImGui 1.91.5 (MIT, third_party/imgui, unmodified) with its DX11 backend; render targets are saved and
// restored around it (the backend restores the rest of the pipeline state itself).
#include <windows.h>
#include <d3d11.h>
#include <dxgi.h>
#include <stdio.h>
#include <math.h>
#include <ctype.h>
#include "editor_view.h"
#include "editor_flow.h"
#include "editor_names.h"
#include <wincodec.h>
#pragma comment(lib, "windowscodecs.lib")
#pragma comment(lib, "ole32.lib")
#include <unordered_map>
#include <cstdint>
#include <string>
#include "third_party/imgui/imgui.h"
#include "third_party/imgui/backends/imgui_impl_dx11.h"
#pragma comment(lib, "d3d11.lib")

void OverlayLog(const char* fmt, ...);

namespace {
using PresentFn = HRESULT(STDMETHODCALLTYPE*)(IDXGISwapChain*, UINT, UINT);
PresentFn g_prevPresent;
volatile LONGLONG g_presentTicks;
bool g_ready, g_failed;
ID3D11Device* g_dev; ID3D11DeviceContext* g_ctx; ID3D11RenderTargetView* g_rtv; IDXGISwapChain* g_sc;
UINT g_bw, g_bh;
std::unordered_map<int, ID3D11ShaderResourceView*> g_thumbs;   // library key -> picture taken in the game
std::unordered_map<unsigned long long, ID3D11ShaderResourceView*> g_pics;   // catalog id -> MapCreator\pics picture (null: none)
char g_picDir[MAX_PATH];
IWICImagingFactory* g_wic;
// A PNG from disk as a texture (null: none); w, h: its size.
ID3D11ShaderResourceView* LoadPng(const wchar_t* path, UINT* pw, UINT* ph) {
    if (!g_wic) { CoInitializeEx(nullptr, COINIT_MULTITHREADED); if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&g_wic)))) return nullptr; }
    IWICBitmapDecoder* dec = nullptr; IWICBitmapFrameDecode* fr = nullptr; IWICFormatConverter* cv = nullptr; ID3D11ShaderResourceView* srv = nullptr;
    if (SUCCEEDED(g_wic->CreateDecoderFromFilename(path, nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &dec)) && SUCCEEDED(dec->GetFrame(0, &fr))
        && SUCCEEDED(g_wic->CreateFormatConverter(&cv)) && SUCCEEDED(cv->Initialize(fr, GUID_WICPixelFormat32bppRGBA, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom))) {
        UINT w = 0, h = 0; cv->GetSize(&w, &h);
        void* px = malloc((size_t)w * h * 4);
        if (px && SUCCEEDED(cv->CopyPixels(nullptr, w * 4, w * h * 4, (BYTE*)px))) {
            D3D11_TEXTURE2D_DESC td{}; td.Width = w; td.Height = h; td.MipLevels = 1; td.ArraySize = 1; td.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
            td.SampleDesc.Count = 1; td.Usage = D3D11_USAGE_IMMUTABLE; td.BindFlags = D3D11_BIND_SHADER_RESOURCE;
            D3D11_SUBRESOURCE_DATA sd{ px, w * 4, 0 }; ID3D11Texture2D* t = nullptr;
            if (SUCCEEDED(g_dev->CreateTexture2D(&td, &sd, &t)) && t) { g_dev->CreateShaderResourceView(t, nullptr, &srv); t->Release(); }
            if (pw) *pw = w; if (ph) *ph = h;
        }
        free(px);
    }
    if (cv) cv->Release(); if (fr) fr->Release(); if (dec) dec->Release();
    return srv;
}
// The ground materials' own textures, out of the game's files (MapCreator\looks\<kind>_n.dds, _d.dds, _s.dds: normal, diffuse,
// specular; written by "ac4map ground-looks"). A block-compressed DDS with its mips, as a texture and two views of it.
struct Look { ID3D11Texture2D* tex = nullptr; ID3D11ShaderResourceView *srv = nullptr, *ui = nullptr, *gamma = nullptr; std::vector<uint8_t> tail; UINT tailW = 0; int fam = 0; };   // srv: as the game reads it, ui: without gamma (our own panel), gamma: with it (BC1 to BC3); tail: its 8 x 8 mip's bytes; fam: 1 BC1, 2 BC2, 3 BC3 ...
struct KindLook { bool asked = false, ok = false; Look t[3]; };
std::vector<std::string> g_lookNames; std::unordered_map<int, KindLook> g_looks;
bool LoadDds(const char* path, Look& o) {
    FILE* f = nullptr; if (fopen_s(&f, path, "rb") || !f) return false;
    std::vector<uint8_t> b; fseek(f, 0, SEEK_END); const long n = ftell(f); fseek(f, 0, SEEK_SET); if (n > 128 && n < 64 << 20) { b.resize(n); if (fread(b.data(), 1, n, f) != (size_t)n) b.clear(); } fclose(f);
    auto U = [&](size_t at) { uint32_t v; memcpy(&v, &b[at], 4); return v; }; if (b.size() < 148 || U(0) != 0x20534444) return false;
    const UINT h = U(12), w = U(16); UINT mips = U(28); if (!mips) mips = 1; const uint32_t cc = U(84); size_t at = 128; int fam = 0; bool srgb = false;
    if (cc == 0x30315844) { const UINT q = U(128); at = 148; fam = q >= 70 && q <= 84 ? (q - 70) / 3 + 1 : 0; srgb = fam >= 1 && fam <= 3 && (q - 70) % 3 == 2; }   // "DX10": DXGI BC1..BC5, each typeless, plain, sRGB (or signed)
    else fam = cc == 0x31545844 ? 1 : cc == 0x33545844 ? 2 : cc == 0x35545844 ? 3 : cc == 0x31495441 ? 4 : cc == 0x32495441 ? 5 : 0;
    if (!fam || !w || !h || w > 4096 || h > 4096 || mips > 13) return false; const UINT blk = fam == 1 || fam == 4 ? 8 : 16;
    std::vector<D3D11_SUBRESOURCE_DATA> sd; for (UINT m = 0; m < mips; ++m) { const UINT mw = (std::max)(1u, w >> m), mh = (std::max)(1u, h >> m), pitch = (mw + 3) / 4 * blk; const size_t sz = (size_t)pitch * ((mh + 3) / 4);
        if (at + sz > b.size()) return false; sd.push_back({ &b[at], pitch, 0 }); if (mw == 8 && mh == 8) { o.tail.assign(&b[at], &b[at] + sz); o.tailW = 8; } at += sz; }
    const int base = 70 + (fam - 1) * 3; D3D11_TEXTURE2D_DESC td{}; td.Width = w; td.Height = h; td.MipLevels = mips; td.ArraySize = 1; td.Format = (DXGI_FORMAT)base; td.SampleDesc.Count = 1; td.Usage = D3D11_USAGE_IMMUTABLE; td.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    if (FAILED(g_dev->CreateTexture2D(&td, sd.data(), &o.tex)) || !o.tex) return false;
    D3D11_SHADER_RESOURCE_VIEW_DESC vd{}; vd.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D; vd.Texture2D.MipLevels = mips; vd.Format = (DXGI_FORMAT)(base + 1); g_dev->CreateShaderResourceView(o.tex, &vd, &o.ui);
    vd.Format = (DXGI_FORMAT)(base + (srgb ? 2 : 1)); g_dev->CreateShaderResourceView(o.tex, &vd, &o.srv); if (fam <= 3) { vd.Format = (DXGI_FORMAT)(base + 2); g_dev->CreateShaderResourceView(o.tex, &vd, &o.gamma); } o.fam = fam; return o.srv && o.ui;
}
KindLook* LooksOf(int kind) {   // null: not known. On the presenting thread.
    if (kind < 0 || kind >= (int)g_lookNames.size() || !g_picDir[0] || !g_dev) return nullptr;
    KindLook& k = g_looks[kind]; if (k.asked) return k.ok ? &k : nullptr; k.asked = true;
    char d[MAX_PATH]; strcpy_s(d, g_picDir); const size_t n = strlen(d); if (n > 5) d[n - 5] = 0;   // pics folder -> looks folder
    for (int i = 0; i < 3; ++i) { char p[MAX_PATH]; sprintf_s(p, "%slooks\\%s_%c.dds", d, g_lookNames[kind].c_str(), "nds"[i]); LoadDds(p, k.t[i]); }
    k.ok = k.t[0].srv && k.t[1].srv; OverlayLog("looks: %s normal %d diffuse %d specular %d", g_lookNames[kind].c_str(), k.t[0].fam, k.t[1].fam, k.t[2].fam); return k.ok ? &k : nullptr;
}
void* LookPic(int kind) { KindLook* k = LooksOf(kind); return k ? k->t[1].ui : nullptr; }
// The game's own menu pieces, taken out of its UI files (MapCreator\ui\, made by tools/ui_assets.py): textures and the
// pad's button pictures.
struct UiTex { ID3D11ShaderResourceView* srv; float w, h; };
std::unordered_map<std::string, UiTex> g_ui;
const UiTex* Ui(const char* name) {
    auto it = g_ui.find(name); if (it != g_ui.end()) return it->second.srv ? &it->second : nullptr;
    UiTex t{}; if (g_picDir[0]) { char d[MAX_PATH]; strcpy_s(d, g_picDir); size_t n = strlen(d); if (n > 5) d[n - 5] = 0;   // pics folder -> ui folder
        wchar_t path[MAX_PATH]; swprintf_s(path, L"%Sui\\%S.png", d, name); UINT w = 0, h = 0; t.srv = LoadPng(path, &w, &h); t.w = (float)w; t.h = (float)h; }
    g_ui[name] = t; return t.srv ? &g_ui[name] : nullptr;
}
// One picture from disk (PNG, any size) as a texture; at most two a frame so scrolling stays smooth.
ID3D11ShaderResourceView* Pic(unsigned long long id, int& budget) {
    auto it = g_pics.find(id); if (it != g_pics.end()) return it->second;
    if (!id || !g_picDir[0] || budget <= 0) return nullptr;
    --budget; g_pics[id] = nullptr;
    if (!g_wic) { CoInitializeEx(nullptr, COINIT_MULTITHREADED); if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&g_wic)))) return nullptr; }
    wchar_t path[MAX_PATH]; swprintf_s(path, L"%S%llX.png", g_picDir, id);
    ID3D11ShaderResourceView* srv = LoadPng(path, nullptr, nullptr);
    g_pics[id] = srv; return srv;
}
ImFont *g_fTitle, *g_fBody, *g_fSmall, *g_fGlyph, *g_fList, *g_fSel, *g_fBig;
ImFont *g_fCin, *g_fCinXL, *g_fCinM, *g_fUi, *g_fUiB, *g_fUiS, *g_fCaps;   // Map Studio: Cinzel names, Inter text

const char* const kTabNames[kTabs] = { "TERRAIN", "PAINT", "CAVES", "PLANTS", "OBJECTS", "MISC", "PEOPLE", "SHIPS", "QUESTS", "WEATHER" };
const char* const kTabSoon[kTabs] = {
    nullptr, nullptr, nullptr, nullptr, nullptr,
    nullptr, nullptr,
    nullptr, nullptr };

ImU32 Col(int r, int g, int b, int a = 255) { return IM_COL32(r, g, b, a); }

bool Init(IDXGISwapChain* sc) {
    DXGI_SWAP_CHAIN_DESC d{};
    if (FAILED(sc->GetDesc(&d)) || FAILED(sc->GetDevice(__uuidof(ID3D11Device), (void**)&g_dev))) return false;
    g_dev->GetImmediateContext(&g_ctx);
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO(); io.IniFilename = nullptr; io.LogFilename = nullptr;
    const float s = d.BufferDesc.Height / 1080.0f < 0.8f ? 0.8f : d.BufferDesc.Height / 1080.0f;   // text stays readable below 1080p
    char win[MAX_PATH]; GetWindowsDirectoryA(win, MAX_PATH);
    char georgia[MAX_PATH], segoe[MAX_PATH], segoeb[MAX_PATH];
    sprintf_s(georgia, "%s\\Fonts\\georgia.ttf", win); sprintf_s(segoe, "%s\\Fonts\\segoeui.ttf", win); sprintf_s(segoeb, "%s\\Fonts\\segoeuib.ttf", win);
    // AC4's own menu font (Eagle Sans, from the game's UI files); Segoe if it is not there.
    char eagle[MAX_PATH] = ""; if (g_picDir[0]) { strcpy_s(eagle, g_picDir); size_t n = strlen(eagle); if (n > 5) eagle[n - 5] = 0; strcat_s(eagle, "ui\\EagleSans-Regular.ttf"); }
    const char* f = (eagle[0] && GetFileAttributesA(eagle) != INVALID_FILE_ATTRIBUTES) ? eagle : segoe;
    OverlayLog("overlay: font %s", f);
    static const ImWchar ranges[] = { 0x0020, 0x00FF, 0x2190, 0x2193, 0x2014, 0x2014, 0x00B7, 0x00B7, 0x203A, 0x203A, 0 };
    g_fBody = io.Fonts->AddFontFromFileTTF(f, 27.0f * s, nullptr, ranges);
    g_fTitle = io.Fonts->AddFontFromFileTTF(f, 34.0f * s, nullptr, ranges);
    g_fSmall = io.Fonts->AddFontFromFileTTF(f, 23.0f * s, nullptr, ranges);
    g_fGlyph = io.Fonts->AddFontFromFileTTF(segoeb, 17.0f * s);
    g_fList = io.Fonts->AddFontFromFileTTF(f, 30.0f * s, nullptr, ranges);
    g_fSel = io.Fonts->AddFontFromFileTTF(f, 40.0f * s, nullptr, ranges);
    g_fBig = io.Fonts->AddFontFromFileTTF(f, 50.0f * s, nullptr, ranges);
    (void)georgia;
    // Map Studio fonts (MapCreator\ui: Cinzel Bold, Inter; SIL Open Font License), Segoe if missing
    char ui[MAX_PATH] = ""; if (g_picDir[0]) { strcpy_s(ui, g_picDir); size_t n = strlen(ui); if (n > 5) ui[n - 5] = 0; strcat_s(ui, "ui\\"); }
    auto UF = [&](const char* file, const char* fb) { static char p[8][MAX_PATH]; static int k; char* q = p[k++ & 7]; sprintf_s(q, MAX_PATH, "%s%s", ui, file); return GetFileAttributesA(q) != INVALID_FILE_ATTRIBUTES ? (const char*)q : fb; };
    const char* cin = UF("Cinzel-Bold.ttf", georgia); const char* inr = UF("Inter-Regular.ttf", segoe); const char* inb = UF("Inter-SemiBold.ttf", segoeb);
    g_fCin = io.Fonts->AddFontFromFileTTF(cin, 34.0f * s, nullptr, ranges);
    g_fCinM = io.Fonts->AddFontFromFileTTF(cin, 28.0f * s, nullptr, ranges);
    g_fCinXL = io.Fonts->AddFontFromFileTTF(cin, 54.0f * s, nullptr, ranges);
    g_fUi = io.Fonts->AddFontFromFileTTF(inr, 21.0f * s, nullptr, ranges);
    g_fUiB = io.Fonts->AddFontFromFileTTF(inb, 21.0f * s, nullptr, ranges);
    g_fUiS = io.Fonts->AddFontFromFileTTF(inr, 19.0f * s, nullptr, ranges);
    g_fCaps = io.Fonts->AddFontFromFileTTF(inb, 16.0f * s, nullptr, ranges);
    if (!g_fCin || !g_fCinM || !g_fUi || !g_fUiB || !g_fUiS || !g_fCaps) { OverlayLog("overlay: a studio font is missing"); return false; }
    if (!g_fBody || !g_fTitle || !g_fSmall || !g_fGlyph || !g_fList || !g_fSel || !g_fBig) { OverlayLog("overlay: a font is missing"); return false; }
    if (!ImGui_ImplDX11_Init(g_dev, g_ctx)) return false;
    g_sc = sc; g_bw = d.BufferDesc.Width; g_bh = d.BufferDesc.Height;
    OverlayLog("overlay: ready on %ux%u", g_bw, g_bh);
    return true;
}

#include "editor_glyphs.inl"
#include "editor_ui.inl"

void Frame(IDXGISwapChain* sc) {
    if (!EditorViewOpen() || g_failed) return;   // closed: no copy of the shared state at all
    static EditorView v; EditorViewCopy(v);
    if (!v.open && !v.banner[0]) return;
    if (!g_ready) { g_ready = Init(sc); if (!g_ready) { g_failed = true; OverlayLog("overlay: init failed - panel off"); return; } }
    if (sc != g_sc) return;
    DXGI_SWAP_CHAIN_DESC d{}; sc->GetDesc(&d);
    if (!g_rtv || d.BufferDesc.Width != g_bw || d.BufferDesc.Height != g_bh) {
        if (g_rtv) { g_rtv->Release(); g_rtv = nullptr; }
        ID3D11Texture2D* bb = nullptr;
        if (SUCCEEDED(sc->GetBuffer(0, __uuidof(ID3D11Texture2D), (void**)&bb)) && bb) { g_dev->CreateRenderTargetView(bb, nullptr, &g_rtv); bb->Release(); }
        g_bw = d.BufferDesc.Width; g_bh = d.BufferDesc.Height;
        if (!g_rtv) return;
    }
    // The preview's picture: a square around the screen centre (where the preview sits), taken before the panel is drawn.
    if (v.previewKey >= 0 && v.stable >= 8 && !g_thumbs.count(v.previewKey)) {
        ID3D11Texture2D* bb = nullptr;
        if (SUCCEEDED(sc->GetBuffer(0, __uuidof(ID3D11Texture2D), (void**)&bb)) && bb) {
            D3D11_TEXTURE2D_DESC td; bb->GetDesc(&td);
            const UINT side = g_bh / 3;
            td.Width = td.Height = side; td.MipLevels = 1; td.ArraySize = 1; td.SampleDesc.Count = 1; td.SampleDesc.Quality = 0;
            td.Usage = D3D11_USAGE_DEFAULT; td.BindFlags = D3D11_BIND_SHADER_RESOURCE; td.CPUAccessFlags = 0; td.MiscFlags = 0;
            ID3D11Texture2D* t = nullptr; ID3D11ShaderResourceView* srv = nullptr;
            if (SUCCEEDED(g_dev->CreateTexture2D(&td, nullptr, &t)) && t) {
                D3D11_BOX box{ g_bw / 2 - side / 2, g_bh / 2 - side / 2, 0, g_bw / 2 + side / 2, g_bh / 2 + side / 2, 1 };
                g_ctx->CopySubresourceRegion(t, 0, 0, 0, 0, bb, 0, &box);
                if (SUCCEEDED(g_dev->CreateShaderResourceView(t, nullptr, &srv))) g_thumbs[v.previewKey] = srv;
                t->Release();
            }
            bb->Release();
        }
    }
    ImGuiIO& io = ImGui::GetIO();
    io.DisplaySize = ImVec2((float)g_bw, (float)g_bh); io.DeltaTime = 1.0f / 60.0f;
    ImGui_ImplDX11_NewFrame();
    ImGui::NewFrame();
    Draw(v);
    ImGui::Render();
    ID3D11RenderTargetView* oldRtv[8] = {}; ID3D11DepthStencilView* oldDsv = nullptr;
    g_ctx->OMGetRenderTargets(8, oldRtv, &oldDsv);
    g_ctx->OMSetRenderTargets(1, &g_rtv, nullptr);
    ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
    g_ctx->OMSetRenderTargets(8, oldRtv, oldDsv);
    for (auto* r : oldRtv) if (r) r->Release();
    if (oldDsv) oldDsv->Release();
    g_rtv->Release(); g_rtv = nullptr;   // no hold on the back buffer between frames (the game can resize it)
}

// Screenshot of the finished frame, panel included (MapCreator\watch.txt "shot"): back buffer -> staging -> BMP.
volatile LONG g_shotReq, g_shotClean; char g_shotPath[MAX_PATH];
void SaveShot(IDXGISwapChain* sc) {
    ID3D11Texture2D* bb = nullptr; if (FAILED(sc->GetBuffer(0, __uuidof(ID3D11Texture2D), (void**)&bb)) || !bb) return;
    D3D11_TEXTURE2D_DESC td; bb->GetDesc(&td);
    td.Usage = D3D11_USAGE_STAGING; td.BindFlags = 0; td.CPUAccessFlags = D3D11_CPU_ACCESS_READ; td.MiscFlags = 0; td.SampleDesc.Count = 1; td.SampleDesc.Quality = 0;
    ID3D11Device* dev = nullptr; bb->GetDevice(&dev); ID3D11DeviceContext* ctx = nullptr; dev->GetImmediateContext(&ctx);
    ID3D11Texture2D* st = nullptr;
    if (SUCCEEDED(dev->CreateTexture2D(&td, nullptr, &st)) && st) {
        ctx->CopyResource(st, bb);
        D3D11_MAPPED_SUBRESOURCE m;
        if (SUCCEEDED(ctx->Map(st, 0, D3D11_MAP_READ, 0, &m))) {
            FILE* f = nullptr;
            if (!fopen_s(&f, g_shotPath, "wb") && f) {
                const int w = td.Width, h = td.Height; const DWORD img = w * h * 4;
                BITMAPFILEHEADER fh{ 0x4D42, (DWORD)(sizeof(BITMAPFILEHEADER) + sizeof(BITMAPINFOHEADER) + img), 0, 0, sizeof(BITMAPFILEHEADER) + sizeof(BITMAPINFOHEADER) };
                BITMAPINFOHEADER ih{ sizeof(BITMAPINFOHEADER), w, -h, 1, 32, BI_RGB, img };
                fwrite(&fh, sizeof fh, 1, f); fwrite(&ih, sizeof ih, 1, f);
                const bool bgra = td.Format == DXGI_FORMAT_B8G8R8A8_UNORM || td.Format == DXGI_FORMAT_B8G8R8A8_UNORM_SRGB;
                unsigned char* row = (unsigned char*)malloc(w * 4);
                for (int y = 0; y < h; ++y) {
                    const unsigned char* src = (const unsigned char*)m.pData + y * m.RowPitch;
                    for (int x = 0; x < w; ++x) { row[x * 4] = src[x * 4 + (bgra ? 0 : 2)]; row[x * 4 + 1] = src[x * 4 + 1]; row[x * 4 + 2] = src[x * 4 + (bgra ? 2 : 0)]; row[x * 4 + 3] = 255; }
                    fwrite(row, 1, w * 4, f);
                }
                free(row); fclose(f); OverlayLog("shot: %s (%dx%d)", g_shotPath, w, h);
            }
            ctx->Unmap(st, 0);
        }
        st->Release();
    }
    ctx->Release(); dev->Release(); bb->Release();
}

// GPU load meter ("perf"): the device's pipeline statistics (triangles in, vertex and pixel shader runs) from one Present to
// the next, and the number of draw calls (the immediate context's draw methods counted). Queries are issued on the thread
// that presents, which is the one that owns the immediate context.
volatile LONG g_gpuOn, g_unsync;
volatile LONG g_gpuOn2; double g_gpuSum[5]; long g_gpuN; volatile LONG g_draws;
ID3D11Query* g_pq[4]; int g_pqAt; bool g_pqBusy[4];
ID3D11Query *g_tsDis[4], *g_tsA[4], *g_tsB[4]; double g_gpuMs; std::vector<float> g_gpuMsList;
using DrawIdxFn = void(STDMETHODCALLTYPE*)(ID3D11DeviceContext*, UINT, UINT, INT); DrawIdxFn g_drawIdx;
using DrawFn = void(STDMETHODCALLTYPE*)(ID3D11DeviceContext*, UINT, UINT); DrawFn g_draw;
using DrawIdxInstFn = void(STDMETHODCALLTYPE*)(ID3D11DeviceContext*, UINT, UINT, UINT, INT, UINT); DrawIdxInstFn g_drawIdxInst;
using DrawInstFn = void(STDMETHODCALLTYPE*)(ID3D11DeviceContext*, UINT, UINT, UINT, UINT); DrawInstFn g_drawInst;
bool g_drawHooked; }  void PaintDrawSeen(ID3D11DeviceContext* c); namespace {
volatile LONG g_paintWatch;   // live paint: look at each draw's vertex buffer and pixel textures
void STDMETHODCALLTYPE DrawIdxHook(ID3D11DeviceContext* c, UINT a, UINT b, INT d) { InterlockedIncrement(&g_draws); if (g_paintWatch) PaintDrawSeen(c); g_drawIdx(c, a, b, d); }
void STDMETHODCALLTYPE DrawHook(ID3D11DeviceContext* c, UINT a, UINT b) { InterlockedIncrement(&g_draws); g_draw(c, a, b); }
void STDMETHODCALLTYPE DrawIdxInstHook(ID3D11DeviceContext* c, UINT a, UINT b, UINT d, INT e, UINT f) { InterlockedIncrement(&g_draws); if (g_paintWatch) PaintDrawSeen(c); g_drawIdxInst(c, a, b, d, e, f); }
void STDMETHODCALLTYPE DrawInstHook(ID3D11DeviceContext* c, UINT a, UINT b, UINT d, UINT e) { InterlockedIncrement(&g_draws); g_drawInst(c, a, b, d, e); }
static void PatchDraws(void** vt) {   // slots: 12 DrawIndexed, 13 Draw, 20 DrawIndexedInstanced, 21 DrawInstanced
    DWORD old; if (!VirtualProtect(&vt[12], 10 * sizeof(void*), PAGE_EXECUTE_READWRITE, &old)) return;
    if (vt[12] != (void*)&DrawIdxHook) { g_drawIdx = (DrawIdxFn)vt[12]; vt[12] = (void*)&DrawIdxHook; g_draw = (DrawFn)vt[13]; vt[13] = (void*)&DrawHook;
        g_drawIdxInst = (DrawIdxInstFn)vt[20]; vt[20] = (void*)&DrawIdxInstHook; g_drawInst = (DrawInstFn)vt[21]; vt[21] = (void*)&DrawInstHook; }
    VirtualProtect(&vt[12], 10 * sizeof(void*), old, &old);
}
void HookDraws(ID3D11DeviceContext* ctx) {
    if (g_drawHooked) return; g_drawHooked = true;
    void** vt = *(void***)ctx; PatchDraws(vt);
    // The game records most of its frame on deferred contexts (seen 2026-12-19: hooked draws on the immediate one stop
    // after loading). Ours shows their vtable; if it is another one, it gets the same hooks. (Same functions behind both:
    // checked by comparing, else deferred draws are left alone.)
    ID3D11Device* dev = nullptr; ctx->GetDevice(&dev); ID3D11DeviceContext* dc = nullptr;
    if (dev && SUCCEEDED(dev->CreateDeferredContext(0, &dc)) && dc) { void** dvt = *(void***)dc;
        if (dvt != vt) { if (dvt[12] == (void*)g_drawIdx && dvt[20] == (void*)g_drawIdxInst) PatchDraws(dvt); else OverlayLog("draws: deferred contexts draw through other functions (%p %p) - not hooked", dvt[12], dvt[20]); }
        OverlayLog("draws hooked (immediate vtable %p, deferred %p)", vt, dvt); dc->Release(); }
    if (dev) dev->Release();
}
void GpuStatsFrame(IDXGISwapChain* sc) {
    static ID3D11Device* dev; static ID3D11DeviceContext* ctx;
    if (!g_gpuOn) return;
    if (!dev) { if (FAILED(sc->GetDevice(__uuidof(ID3D11Device), (void**)&dev))) return; dev->GetImmediateContext(&ctx);
        D3D11_QUERY_DESC qd{ D3D11_QUERY_PIPELINE_STATISTICS, 0 }; for (auto& q : g_pq) dev->CreateQuery(&qd, &q);
        D3D11_QUERY_DESC qa{ D3D11_QUERY_TIMESTAMP_DISJOINT, 0 }, qb{ D3D11_QUERY_TIMESTAMP, 0 };
        for (int i = 0; i < 4; ++i) { dev->CreateQuery(&qa, &g_tsDis[i]); dev->CreateQuery(&qb, &g_tsA[i]); dev->CreateQuery(&qb, &g_tsB[i]); }
        HookDraws(ctx);
        InterlockedExchange(&g_draws, 0); }
    // the query begun last frame ends now; the oldest finished one is read
    if (g_pqBusy[g_pqAt]) { ctx->End(g_pq[g_pqAt]); ctx->End(g_tsB[g_pqAt]); ctx->End(g_tsDis[g_pqAt]); }
    const LONG draws = InterlockedExchange(&g_draws, 0);
    for (int k = 1; k <= 3; ++k) { const int i = (g_pqAt + k) % 4; if (!g_pqBusy[i]) continue;
        D3D11_QUERY_DATA_PIPELINE_STATISTICS st; if (ctx->GetData(g_pq[i], &st, sizeof st, D3D11_ASYNC_GETDATA_DONOTFLUSH) == S_OK) {
            D3D11_QUERY_DATA_TIMESTAMP_DISJOINT dj; UINT64 a = 0, b = 0;
            if (ctx->GetData(g_tsDis[i], &dj, sizeof dj, D3D11_ASYNC_GETDATA_DONOTFLUSH) == S_OK && !dj.Disjoint &&
                ctx->GetData(g_tsA[i], &a, sizeof a, D3D11_ASYNC_GETDATA_DONOTFLUSH) == S_OK && ctx->GetData(g_tsB[i], &b, sizeof b, D3D11_ASYNC_GETDATA_DONOTFLUSH) == S_OK && b > a)
                g_gpuMsList.push_back((float)((b - a) * 1000.0 / dj.Frequency));
            g_pqBusy[i] = false; g_gpuSum[0] += (double)st.IAPrimitives; g_gpuSum[1] += (double)st.VSInvocations; g_gpuSum[2] += (double)st.PSInvocations; g_gpuSum[3] += (double)st.CPrimitives; ++g_gpuN; } }
    if (g_gpuN || draws) g_gpuSum[4] += draws;
    g_pqAt = (g_pqAt + 1) % 4; if (!g_pqBusy[g_pqAt]) { ctx->Begin(g_tsDis[g_pqAt]); ctx->End(g_tsA[g_pqAt]); ctx->Begin(g_pq[g_pqAt]); g_pqBusy[g_pqAt] = true; }
}

}  // namespace (the live ground block below is called from ac4mapcreator.cpp)
// ---- Live ground tiles (probe 2026-12-18, D:\AC4-MAP2 run): a TerrainChunkMesh object +0x44 -> P, P+0x34 -> Q, and
// Q+0x0C / Q+0x3C hold its vertex buffer (IMMUTABLE, 20 bytes a corner, the file's own layout: 289 x 20 = 5780 bytes for
// a 32 m tile); P+0x74 -> a second Q of the same mesh. An IMMUTABLE buffer can't be written, so the first change makes a
// DEFAULT one with the new corners and puts it in every slot that held the old one; later changes update ours. All of it
// here, on the thread that presents (the one that owns the immediate context). The game thread asks for a tile's
// corners (OverlayTileOrig) and hands back new ones (OverlayTileUpload).
#include <unordered_map>
bool OverlayBufferInfo(void* p, unsigned* bytes, unsigned* usage, unsigned* cpu, unsigned* bind);
static SRWLOCK g_tileL = SRWLOCK_INIT;
static std::vector<void*> g_tileReadReq;
static std::unordered_map<void*, std::vector<uint8_t>> g_tileOrig;
struct TileUp { void* mesh; std::vector<uint8_t> data; };
static std::vector<TileUp> g_tileUp;
static std::unordered_map<void*, ID3D11Buffer*> g_tileMine;
static unsigned g_tileSwaps, g_tileUpdates, g_tileFails;
// The places in a loaded tile that hold its vertex buffer (or `match`). Returns how many went into `out`, all of it cleared first.
// Each group is read on its own: a tile whose second one points nowhere still has its first.
static int TileSlotsAt(void* mesh, int q, ID3D11Buffer* match, ID3D11Buffer*** out, int max) {
    int n = 0;
    __try {
        uint8_t* P = *(uint8_t**)((uint8_t*)mesh + 0x44); if (!P) return 0;
        uint8_t* Q = *(uint8_t**)(P + q); if (!Q) return 0;
        for (int k : { 0x0C, 0x3C }) { ID3D11Buffer** sl = (ID3D11Buffer**)(Q + k); if (*sl && (!match || *sl == match) && n < max) out[n++] = sl; }
    } __except (1) {}
    return n;
}
static int TileSlots(void* mesh, ID3D11Buffer* match, ID3D11Buffer*** out, int max) {
    for (int i = 0; i < max; ++i) out[i] = nullptr;
    int n = 0; for (int q : { 0x34, 0x74 }) n += TileSlotsAt(mesh, q, match, out + n, max - n);
    return n;
}
bool OverlayTileOrig(void* mesh, std::vector<uint8_t>& out) {
    AcquireSRWLockExclusive(&g_tileL);
    auto it = g_tileOrig.find(mesh); bool ok = it != g_tileOrig.end(); if (ok) out = it->second;
    else if (std::find(g_tileReadReq.begin(), g_tileReadReq.end(), mesh) == g_tileReadReq.end()) g_tileReadReq.push_back(mesh);
    ReleaseSRWLockExclusive(&g_tileL); return ok;
}
void OverlayTileForget(void* mesh) { AcquireSRWLockExclusive(&g_tileL); g_tileOrig.erase(mesh); g_tileMine.erase(mesh); ReleaseSRWLockExclusive(&g_tileL); }
void OverlayTileUpload(void* mesh, std::vector<uint8_t>&& data) { AcquireSRWLockExclusive(&g_tileL); g_tileUp.push_back({ mesh, std::move(data) }); ReleaseSRWLockExclusive(&g_tileL); }
bool OverlayTileIsMine(void* mesh) {   // false once the engine streamed the tile out and back in with its saved shape
    AcquireSRWLockExclusive(&g_tileL); auto it = g_tileMine.find(mesh); ID3D11Buffer* b = it != g_tileMine.end() ? it->second : nullptr; ReleaseSRWLockExclusive(&g_tileL);
    ID3D11Buffer** sl[4]; return b && TileSlots(mesh, b, sl, 4);
}
void OverlayTileStats(unsigned* swaps, unsigned* updates, unsigned* fails) { *swaps = g_tileSwaps; *updates = g_tileUpdates; *fails = g_tileFails; }
static void TileFailLog(void* mesh, const char* why) {
    static std::vector<void*> seen; if (seen.size() >= 40 || std::find(seen.begin(), seen.end(), mesh) != seen.end()) return; seen.push_back(mesh);
    uint32_t d[4] = {}; __try { uint8_t* P = *(uint8_t**)((uint8_t*)mesh + 0x44); d[0] = (uint32_t)(uintptr_t)P; if (P) { d[1] = *(uint32_t*)(P + 0x34); d[2] = *(uint32_t*)(P + 0x74); } } __except (1) {}
    OverlayLog("live ground: tile %p: %s (+44 %08X, its +34 %08X, +74 %08X)", mesh, why, d[0], d[1], d[2]);
}
// The corners as the game has them: copied to a staging buffer and read into `st`, which the caller maps. Null: `why`.
static ID3D11Buffer* TileRead(void* mesh, unsigned* bytes, const char** why) {
    ID3D11Buffer* st = nullptr;
    __try {
        ID3D11Buffer** sl[4]; if (!TileSlots(mesh, nullptr, sl, 4)) { *why = "no buffer slots yet"; return nullptr; }   // loaded but too far off to be drawn: LiveTiles asks again
        ID3D11Buffer* b = *sl[0]; unsigned us, cpu, bind;
        if (!OverlayBufferInfo(b, bytes, &us, &cpu, &bind) || !(bind & D3D11_BIND_VERTEX_BUFFER) || *bytes % 20) { *why = "its first slot is not a vertex buffer"; return nullptr; }
        D3D11_BUFFER_DESC d{}; d.ByteWidth = *bytes; d.Usage = D3D11_USAGE_STAGING; d.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
        if (FAILED(g_dev->CreateBuffer(&d, nullptr, &st)) || !st) { *why = "no staging buffer"; return nullptr; }
        g_ctx->CopyResource(st, b);
    } __except (1) { *why = "fault while reading"; if (st) st->Release(); return nullptr; }
    return st;
}
// New corners into the tile: into our own buffer if it has one, else a new buffer in the place of the game's.
// Returns null and `made` = our new buffer (if one was made), or why it failed.
static const char* TilePut(void* mesh, const uint8_t* data, unsigned bytes, ID3D11Buffer* mine, ID3D11Buffer** made) {
    __try {
        ID3D11Buffer** sl[4];
        if (mine && TileSlots(mesh, mine, sl, 4)) { g_ctx->UpdateSubresource(mine, 0, nullptr, data, 0, 0); return nullptr; }
        if (!TileSlots(mesh, nullptr, sl, 4)) return "no buffer slots";
        ID3D11Buffer* old = *sl[0]; const int n = TileSlots(mesh, old, sl, 4);
        D3D11_BUFFER_DESC d{}; d.ByteWidth = bytes; d.Usage = D3D11_USAGE_DEFAULT; d.BindFlags = D3D11_BIND_VERTEX_BUFFER;
        D3D11_SUBRESOURCE_DATA sd{ data, 0, 0 }; ID3D11Buffer* nb = nullptr;
        if (FAILED(g_dev->CreateBuffer(&d, &sd, &nb)) || !nb) return "no new vertex buffer";
        for (int i = 0; i < n; ++i) nb->AddRef();   // one for each slot the engine will release; the one it was made with is ours
        old->AddRef();   // the engine's releases of the old one never free it from under a frame in flight
        for (int i = 0; i < n; ++i) *sl[i] = nb;
        *made = nb; return nullptr;
    } __except (1) { return "fault while writing"; }
}
static void TilesFrame() {
    if (!g_dev || !g_ctx) return;
    std::vector<void*> reads; std::vector<TileUp> ups;
    AcquireSRWLockExclusive(&g_tileL); reads.swap(g_tileReadReq); ups.swap(g_tileUp); ReleaseSRWLockExclusive(&g_tileL);
    for (void* mesh : reads) {
        unsigned by = 0; const char* why = "";
        ID3D11Buffer* st = TileRead(mesh, &by, &why);
        if (!st) { TileFailLog(mesh, why); if (strcmp(why, "no buffer slots yet")) ++g_tileFails; continue; }
        D3D11_MAPPED_SUBRESOURCE m{};
        if (SUCCEEDED(g_ctx->Map(st, 0, D3D11_MAP_READ, 0, &m))) { std::vector<uint8_t> v((uint8_t*)m.pData, (uint8_t*)m.pData + by); g_ctx->Unmap(st, 0);
            AcquireSRWLockExclusive(&g_tileL); g_tileOrig[mesh] = std::move(v); ReleaseSRWLockExclusive(&g_tileL); }
        else { ++g_tileFails; TileFailLog(mesh, "its copy could not be opened"); }
        st->Release();
    }
    for (auto& u : ups) {
        AcquireSRWLockExclusive(&g_tileL); auto it = g_tileMine.find(u.mesh); ID3D11Buffer* mine = it != g_tileMine.end() ? it->second : nullptr; ReleaseSRWLockExclusive(&g_tileL);
        ID3D11Buffer* made = nullptr;
        if (const char* why = TilePut(u.mesh, u.data.data(), (unsigned)u.data.size(), mine, &made)) { ++g_tileFails; TileFailLog(u.mesh, why); continue; }
        if (!made) { ++g_tileUpdates; continue; }
        AcquireSRWLockExclusive(&g_tileL); g_tileMine[u.mesh] = made; ReleaseSRWLockExclusive(&g_tileL); ++g_tileSwaps;
    }
}
static void LpFrame(); static void LpDumpFrame();
namespace {
HRESULT STDMETHODCALLTYPE PresentHook(IDXGISwapChain* sc, UINT sync, UINT flags) {
    __try { TilesFrame(); } __except (1) { ++g_tileFails; }
    __try { LpDumpFrame(); } __except (1) {}
    __try { LpFrame(); } __except (1) { static bool once; if (!once) OverlayLog("live paint: fault"); once = true; }
    if (!(g_shotReq && g_shotClean)) { __try { Frame(sc); } __except (1) { if (!g_failed) OverlayLog("overlay: fault in the panel - panel off"); g_failed = true; } }   // "cleanshot": the game alone
    if (g_shotReq && (sc == g_sc || !g_sc)) { __try { SaveShot(sc); } __except (1) {} g_shotReq = 0; g_shotClean = 0; }
    GpuStatsFrame(sc);
    LARGE_INTEGER t0, t1; QueryPerformanceCounter(&t0);
    const HRESULT hr = g_prevPresent(sc, g_unsync ? 0 : sync, flags);   // "perf N free": no frame cap, so the frame rate shows the real cost
    QueryPerformanceCounter(&t1); InterlockedExchangeAdd64(&g_presentTicks, t1.QuadPart - t0.QuadPart);
    return hr;
}

DWORD WINAPI InstallThread(LPVOID) {
    Sleep(8000);   // after the game and other plug-ins made their swap chains
    WNDCLASSA wc{}; wc.lpfnWndProc = DefWindowProcA; wc.hInstance = GetModuleHandleA(nullptr); wc.lpszClassName = "AC4MapCreatorDummy";
    RegisterClassA(&wc);
    HWND hw = CreateWindowA(wc.lpszClassName, "", WS_OVERLAPPED, 0, 0, 8, 8, nullptr, nullptr, wc.hInstance, nullptr);
    DXGI_SWAP_CHAIN_DESC d{}; d.BufferCount = 1; d.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM; d.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    d.OutputWindow = hw; d.SampleDesc.Count = 1; d.Windowed = TRUE; d.BufferDesc.Width = 8; d.BufferDesc.Height = 8;
    IDXGISwapChain* sc = nullptr; ID3D11Device* dev = nullptr; ID3D11DeviceContext* ctx = nullptr;
    const HRESULT hr = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, nullptr, 0, D3D11_SDK_VERSION, &d, &sc, &dev, nullptr, &ctx);
    if (FAILED(hr) || !sc) { OverlayLog("overlay: throwaway swap chain failed 0x%08lx - panel off", hr); if (hw) DestroyWindow(hw); return 0; }
    void** vt = *(void***)sc; DWORD old;
    if (VirtualProtect(&vt[8], 4, PAGE_EXECUTE_READWRITE, &old)) {
        g_prevPresent = (PresentFn)vt[8]; vt[8] = (void*)&PresentHook; VirtualProtect(&vt[8], 4, old, &old);
        OverlayLog("overlay: Present hooked (vtable %p, previous %p)", (void*)vt, (void*)g_prevPresent);
    }
    sc->Release(); ctx->Release(); dev->Release(); DestroyWindow(hw);
    return 0;
}
}  // namespace

void OverlayUnsync(bool on) { InterlockedExchange(&g_unsync, on); }
void OverlayGpuStats(bool on) {   // on: start counting; off: log the averages
    if (on) { memset(g_gpuSum, 0, sizeof g_gpuSum); g_gpuN = 0; g_gpuMsList.clear(); InterlockedExchange(&g_gpuOn, 1); return; }
    InterlockedExchange(&g_gpuOn, 0); const double n = g_gpuN ? g_gpuN : 1;
    OverlayLog("perf: gpu per frame (%ld frames): %.0f k triangles in, %.0f k drawn, %.0f k vertex runs, %.2f M pixel runs, %.0f draw calls",
        g_gpuN, g_gpuSum[0] / n / 1000, g_gpuSum[3] / n / 1000, g_gpuSum[1] / n / 1000, g_gpuSum[2] / n / 1e6, g_gpuSum[4] / n);
    Sleep(200); auto v = g_gpuMsList; std::sort(v.begin(), v.end()); double t = 0; for (float x : v) t += x;
    if (!v.empty()) OverlayLog("perf: gpu time per frame (%u frames, start of frame to Present): avg %.2f ms, median %.2f ms, p99 %.2f ms",
        (unsigned)v.size(), t / v.size(), v[v.size() / 2], v[(size_t)(v.size() * 0.99)]);
}
long long OverlayPresentTicks() { return InterlockedExchange64(&g_presentTicks, 0); }   // time spent inside Present (waiting) since the last call
void OverlayShot(const char* path) { strcpy_s(g_shotPath, path); InterlockedExchange(&g_shotReq, 1); }
void OverlayCleanShot(const char* path) { strcpy_s(g_shotPath, path); InterlockedExchange(&g_shotClean, 1); InterlockedExchange(&g_shotReq, 1); }
void OverlayPicDir(const char* dir) { strcpy_s(g_picDir, dir); }
void OverlayStart() { CreateThread(nullptr, 0, InstallThread, nullptr, 0, nullptr); }

// Live ground probe: is p a D3D11 buffer (its vtable inside d3d11.dll)? Fills its description.
#include <psapi.h>
// A D3D11 texture or shader view behind a pointer (live paint probe): 1 = Texture2D, 2 = view of one; its size, mips, format.
int OverlayTexInfo(void* p, unsigned* w, unsigned* h, unsigned* mips, unsigned* fmt, unsigned* usage) {
    static uintptr_t lo, hi;
    if (!lo) { HMODULE m = GetModuleHandleA("d3d11.dll"); MODULEINFO mi{}; if (!m || !GetModuleInformation(GetCurrentProcess(), m, &mi, sizeof mi)) return 0; lo = (uintptr_t)mi.lpBaseOfDll; hi = lo + mi.SizeOfImage; }
    __try {
        if ((uintptr_t)p < 0x10000) return 0;
        const uintptr_t vt = *(uintptr_t*)p; if (vt < lo || vt >= hi) return 0;
        IUnknown* u = (IUnknown*)p; ID3D11Texture2D* t = nullptr; int kind = 1;
        if (FAILED(u->QueryInterface(__uuidof(ID3D11Texture2D), (void**)&t)) || !t) {
            ID3D11ShaderResourceView* v = nullptr; if (FAILED(u->QueryInterface(__uuidof(ID3D11ShaderResourceView), (void**)&v)) || !v) return 0;
            ID3D11Resource* r = nullptr; v->GetResource(&r); v->Release(); if (!r) return 0;
            const HRESULT hr = r->QueryInterface(__uuidof(ID3D11Texture2D), (void**)&t); r->Release(); if (FAILED(hr) || !t) return 0; kind = 2; }
        D3D11_TEXTURE2D_DESC d{}; t->GetDesc(&d); t->Release();
        *w = d.Width; *h = d.Height; *mips = d.MipLevels; *fmt = d.Format; *usage = d.Usage; return kind;
    } __except (1) { return 0; }
}
bool OverlayBufferInfo(void* p, unsigned* bytes, unsigned* usage, unsigned* cpu, unsigned* bind) {
    static uintptr_t lo, hi;
    if (!lo) { HMODULE m = GetModuleHandleA("d3d11.dll"); MODULEINFO mi{}; if (!m || !GetModuleInformation(GetCurrentProcess(), m, &mi, sizeof mi)) return false; lo = (uintptr_t)mi.lpBaseOfDll; hi = lo + mi.SizeOfImage; }
    __try {
        const uintptr_t vt = *(uintptr_t*)p; if (vt < lo || vt >= hi) return false;
        ID3D11Buffer* b = nullptr; IUnknown* u = (IUnknown*)p;
        if (FAILED(u->QueryInterface(__uuidof(ID3D11Buffer), (void**)&b)) || !b) return false;
        D3D11_BUFFER_DESC d{}; b->GetDesc(&d); b->Release();
        *bytes = d.ByteWidth; *usage = d.Usage; *cpu = d.CPUAccessFlags; *bind = d.BindFlags; return true;
    } __except (1) { return false; }
}

// ---- Live paint probe (2026-12-19): which pixel textures a ground tile is drawn with. The tiles' vertex buffers are
// given (OverlayPaintProbe); each draw with one of them bound logs its pixel shader's textures once.
#include <set>
static SRWLOCK g_ppL = SRWLOCK_INIT; static std::unordered_map<void*, int> g_ppVB; static std::set<int> g_ppDone;
int OverlayTexInfo(void* p, unsigned* w, unsigned* h, unsigned* mips, unsigned* fmt, unsigned* usage);
static void LpDraw(ID3D11DeviceContext* c);
void PaintDrawSeen(ID3D11DeviceContext* c) {
    __try {
        if (g_ppVB.empty()) return;
        ID3D11Buffer* vb = nullptr; UINT st = 0, of = 0; c->IAGetVertexBuffers(0, 1, &vb, &st, &of); if (!vb) return; vb->Release();
        AcquireSRWLockExclusive(&g_ppL); auto it = g_ppVB.find(vb); const int t = it != g_ppVB.end() && !g_ppDone.count(it->second) ? it->second : -1; if (t >= 0) g_ppDone.insert(t); ReleaseSRWLockExclusive(&g_ppL);
        if (t < 0) return;
        ID3D11ShaderResourceView* v[16] = {}; c->PSGetShaderResources(0, 16, v);
        for (int i = 0; i < 16; ++i) { if (!v[i]) continue; unsigned w, h, m, f, u; if (OverlayTexInfo(v[i], &w, &h, &m, &f, &u)) OverlayLog("paintprobe: tile %d slot %d view %p %ux%u mips %u format %u usage %u", t, i, v[i], w, h, m, f, u); v[i]->Release(); }
        ID3D11Buffer* cb[4] = {}; c->PSGetConstantBuffers(0, 4, cb);
        for (int i = 0; i < 4; ++i) if (cb[i]) { D3D11_BUFFER_DESC d{}; cb[i]->GetDesc(&d); OverlayLog("paintprobe: tile %d ps cbuffer %d %u bytes usage %u", t, i, d.ByteWidth, d.Usage); cb[i]->Release(); }
    } __except (1) {}
}
void OverlayPaintProbe(void* const* vbs, const int* tiles, int n) {
    AcquireSRWLockExclusive(&g_ppL); g_ppVB.clear(); g_ppDone.clear(); for (int i = 0; i < n; ++i) g_ppVB[vbs[i]] = tiles[i]; ReleaseSRWLockExclusive(&g_ppL);
    if (g_ctx) HookDraws(g_ctx); InterlockedExchange(&g_paintWatch, n ? 1 : 0); OverlayLog("paintprobe: watching %d tile buffers", n);
}
void* OverlayTileVB(void* mesh) { ID3D11Buffer** sl[4]; return TileSlots(mesh, nullptr, sl, 4) ? (void*)*sl[0] : nullptr; }

// ---- Live paint (2026-12-19, probe in D:\AC4-MAP2): a ground tile is drawn with pixel textures 0-3, 4-7 and 9-12 = three
// pictures of each of its square's four materials, and 8 = the square's blend picture (256 x 256, 9 mips, B8G8R8A8,
// IMMUTABLE). Texture slot j of a group shows layer kLayerOfSlot[j] of the square (crates/ac4map paint.rs order);
// the blend picture holds layer k's weight in byte kByte[k] (paint.rs BYTE). Seen on 7 squares, all agree.
// Live: each painted square gets a DEFAULT copy of its blend picture, changed here as paint.rs changes the file's, and
// put in slot 8 when one of its tiles is drawn; a material it lacks goes into its least used layer, by putting that
// material's three pictures (seen on another square) in that layer's slots. The game's own state is never written.
static const int kLayerOfSlot[4] = { 3, 2, 0, 1 }, kByte[4] = { 3, 0, 1, 2 };
struct LpDab { int sq, kind; float x, y, r, s; };
struct LpSquare { int kinds[4]; ID3D11ShaderResourceView* orig = nullptr; ID3D11Texture2D* tex = nullptr; ID3D11ShaderResourceView* mine = nullptr;
    std::vector<float> w;   // 256 x 256 x 4 layer weights (0..255)
    std::vector<float> base;   // the game's own weights, read once (its picture can be emptied later: seen 2026-12-19, 94% zero on a second read)
    int over[4] = { -1, -1, -1, -1 };   // a layer showing another material: its kind
    std::vector<int> pending; bool dirty = false; DWORD seen = 0; volatile LONG creating = 0, needFill = 0; bool painted[4] = {}, wasOver[4] = {}; std::vector<LpDab> waiting; };
static SRWLOCK g_lpBL = SRWLOCK_INIT; static std::unordered_map<void*, bool> g_lpBlend;
static bool LpIsBlend(ID3D11ShaderResourceView* v) {   // a ground blend picture: 256 x 256, B8G8R8A8, 9 mips
    AcquireSRWLockShared(&g_lpBL); auto it = g_lpBlend.find(v); const int r = it == g_lpBlend.end() ? -1 : it->second; ReleaseSRWLockShared(&g_lpBL);
    if (r >= 0) return r != 0;
    unsigned w, h, m, f, u; const bool ok = OverlayTexInfo(v, &w, &h, &m, &f, &u) && w == 256 && h == 256 && m == 9 && f == DXGI_FORMAT_B8G8R8A8_UNORM;
    AcquireSRWLockExclusive(&g_lpBL); g_lpBlend[v] = ok; ReleaseSRWLockExclusive(&g_lpBL); return ok;
}
static SRWLOCK g_lpL = SRWLOCK_INIT; static std::unordered_map<void*, int> g_lpVB; static std::vector<LpSquare> g_lpSq; static std::vector<std::pair<int, int>> g_lpXY;
static std::vector<LpDab> g_lpDabs; static std::unordered_map<int, ID3D11ShaderResourceView*> g_lpKindSrv[3]; static volatile LONG g_lpOn, g_lpReset;
static unsigned g_lpMissing, g_lpGaveWay; static bool g_lpCountGave, g_lpReplaying; static SRWLOCK g_lpKL = SRWLOCK_INIT; static std::vector<LpDab> g_lpKeep;   // every dab of a square, so a square the game loads again is painted again
static std::vector<LpDab> g_lpEarly;   // dabs from before the squares were read (the unsaved paint, replayed at load)
void OverlayPaintDab(int kind, float x, float y, float r, float s);
void OverlayPaintSquares(const int* sx, const int* sy, const int* kinds, int n) {   // the squares (and their four kinds) as livetiles.txt has them
    AcquireSRWLockExclusive(&g_lpL); g_lpSq.clear(); g_lpXY.clear();
    for (int i = 0; i < n; ++i) { LpSquare q; memcpy(q.kinds, kinds + i * 4, sizeof q.kinds); g_lpSq.push_back(std::move(q)); g_lpXY.push_back({ sx[i], sy[i] }); }
    std::vector<LpDab> early; early.swap(g_lpEarly);
    ReleaseSRWLockExclusive(&g_lpL);
    for (auto& d : early) OverlayPaintDab(d.kind, d.x, d.y, d.r, d.s);
}
void OverlayPaintTiles(void* const* vbs, const int* squares, int n) {   // the loaded tiles' vertex buffers and their squares
    AcquireSRWLockExclusive(&g_lpL); g_lpVB.clear(); for (int i = 0; i < n; ++i) g_lpVB[vbs[i]] = squares[i]; ReleaseSRWLockExclusive(&g_lpL);
    if (g_ctx) HookDraws(g_ctx); InterlockedExchange(&g_lpOn, 1); InterlockedExchange(&g_paintWatch, 1);
}

void OverlayPaintDab(int kind, float x, float y, float r, float s) {
    AcquireSRWLockExclusive(&g_lpL);
    if (g_lpXY.empty()) { g_lpEarly.push_back({ -1, kind, x, y, r, s }); ReleaseSRWLockExclusive(&g_lpL); return; }
    for (int i = 0; i < (int)g_lpXY.size(); ++i) { const float lx = g_lpXY[i].first * 64.0f, ly = g_lpXY[i].second * 64.0f;
        if (x + r >= lx && x - r <= lx + 64 && y + r >= ly && y - r <= ly + 64) { g_lpDabs.push_back({ i, kind, x, y, r, s }); } }
    ReleaseSRWLockExclusive(&g_lpL);
}
void OverlayPaintReset() { AcquireSRWLockExclusive(&g_lpL); g_lpDabs.clear(); g_lpEarly.clear(); InterlockedExchange(&g_lpReset, 1); ReleaseSRWLockExclusive(&g_lpL); }   // undo: back to the game's own pictures (the game thread sends the remaining dabs again)
void OverlayLookNames(const char* const* names, int n) { g_lookNames.assign(names, names + n); }
unsigned OverlayPaintMissing() { return g_lpMissing; }
unsigned OverlayPaintGaveWay() { return g_lpGaveWay; }
// Called for every draw while live paint is on: a tile of a known square gets its square's pictures.
volatile LONG g_lpPass; static volatile LONG g_lpCalls, g_lpStride20, g_lpHits; static void* g_lpLastVB;
// d3d11 (Windows 11) changes a context's table of functions between frames (seen 2026-12-19: our entries back to d3d11's
// own after each frame), so the draw functions themselves are hooked at their start: 8B FF 55 8B EC (mov edi,edi; push
// ebp; mov ebp,esp), copied to a trampoline. Up to 4 functions of each kind (a table may hold another variant).
using DIx = void(STDMETHODCALLTYPE*)(ID3D11DeviceContext*, UINT, UINT, INT);
using DIIx = void(STDMETHODCALLTYPE*)(ID3D11DeviceContext*, UINT, UINT, UINT, INT, UINT);
static DIx g_dIx[4]; static DIIx g_dIIx[4]; static void* g_dAt[8]; static int g_dN;
static void LpDraw(ID3D11DeviceContext* c);
template <int N> void STDMETHODCALLTYPE DIxHook(ID3D11DeviceContext* c, UINT a, UINT b, INT d) { if (g_lpOn) __try { LpDraw(c); } __except (1) {} g_dIx[N](c, a, b, d); }
template <int N> void STDMETHODCALLTYPE DIIxHook(ID3D11DeviceContext* c, UINT a, UINT b, UINT d, INT e, UINT f) { if (g_lpOn) __try { LpDraw(c); } __except (1) {} g_dIIx[N](c, a, b, d, e, f); }
static void* const kDIx[4] = { (void*)&DIxHook<0>, (void*)&DIxHook<1>, (void*)&DIxHook<2>, (void*)&DIxHook<3> };
static void* const kDIIx[4] = { (void*)&DIIxHook<0>, (void*)&DIIxHook<1>, (void*)&DIIxHook<2>, (void*)&DIIxHook<3> };
static bool DetourAt(void* at, void* hook, void** orig) {
    static const uint8_t pro[5] = { 0x8B, 0xFF, 0x55, 0x8B, 0xEC };
    __try { if (memcmp(at, pro, 5)) return false; } __except (1) { return false; }
    uint8_t* tr = (uint8_t*)VirtualAlloc(nullptr, 32, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE); if (!tr) return false;
    memcpy(tr, pro, 5); tr[5] = 0xE9; *(int32_t*)(tr + 6) = (int32_t)((uintptr_t)at + 5 - ((uintptr_t)tr + 10)); *orig = tr;
    DWORD old; if (!VirtualProtect(at, 5, PAGE_EXECUTE_READWRITE, &old)) return false;
    uint8_t* p = (uint8_t*)at; *(int32_t*)(p + 1) = (int32_t)((uintptr_t)hook - ((uintptr_t)at + 5)); p[0] = 0xE9;
    VirtualProtect(at, 5, old, &old); FlushInstructionCache(GetCurrentProcess(), at, 5); return true;
}
static void DetourDraws(void** vt) {
    static int nI, nII;
    for (int k : { 12, 20 }) { void* f = vt[k]; bool have = false; for (int i = 0; i < g_dN; ++i) have |= g_dAt[i] == f; if (have || g_dN >= 8) continue;
        if (f == (void*)&DrawIdxHook || f == (void*)&DrawIdxInstHook) continue;
        bool ok = false;
        if (k == 12 && nI < 4) { ok = DetourAt(f, kDIx[nI], (void**)&g_dIx[nI]); if (ok) ++nI; }
        if (k == 20 && nII < 4) { ok = DetourAt(f, kDIIx[nII], (void**)&g_dIIx[nII]); if (ok) ++nII; }
        g_dAt[g_dN++] = f; OverlayLog("live paint: draw function %p (table slot %d) %s", f, k, ok ? "hooked at its start" : "has another start - not hooked"); }
}
static void LpDraw(ID3D11DeviceContext* c) {
    if (!g_lpOn) return;
    InterlockedIncrement(&g_lpCalls);
    ID3D11Buffer* vb = nullptr; UINT st = 0, of = 0; c->IAGetVertexBuffers(0, 1, &vb, &st, &of); if (!vb) return; vb->Release();
    if (st == 20) { InterlockedIncrement(&g_lpStride20); g_lpLastVB = vb; }
    AcquireSRWLockShared(&g_lpL); auto it = g_lpVB.find(vb); const int si = it != g_lpVB.end() ? it->second : -1; ReleaseSRWLockShared(&g_lpL);
    if (si >= 0) InterlockedIncrement(&g_lpHits);
    if (si < 0 || si >= (int)g_lpSq.size()) return;   // (the squares are set once, before live paint is on)
    ID3D11ShaderResourceView* v[13] = {}; c->PSGetShaderResources(0, 13, v);
    LpSquare& q = g_lpSq[si];
    // Any blend picture a tile of this square is drawn with is the square's (near and far pieces can hold their own copy
    // of the same picture, seen 2026-12-19): the first one seen is read back once; ours replaces each of them.
    if (g_lpPass) {   // test aid: the passes a ground tile is drawn in (render targets, and the pixel textures bound)
        ID3D11RenderTargetView* rt[4] = {}; ID3D11DepthStencilView* ds = nullptr; c->OMGetRenderTargets(4, rt, &ds);
        char sig[512]; int n = 0; n += sprintf_s(sig + n, sizeof sig - n, "rt");
        for (auto* r : rt) { if (!r) continue; ID3D11Resource* rs = nullptr; r->GetResource(&rs); ID3D11Texture2D* t = nullptr; if (rs && SUCCEEDED(rs->QueryInterface(__uuidof(ID3D11Texture2D), (void**)&t)) && t) { D3D11_TEXTURE2D_DESC d{}; t->GetDesc(&d); n += sprintf_s(sig + n, sizeof sig - n, " %ux%u/%u", d.Width, d.Height, d.Format); t->Release(); } if (rs) rs->Release(); r->Release(); }
        if (ds) ds->Release();
        n += sprintf_s(sig + n, sizeof sig - n, " ps");
        for (int i = 0; i < 13; ++i) { unsigned w, h, m, f, u; if (v[i] && OverlayTexInfo(v[i], &w, &h, &m, &f, &u)) n += sprintf_s(sig + n, sizeof sig - n, " %d:%ux%u/%u", i, w, h, f); }
        static std::set<std::string> seen; static SRWLOCK l = SRWLOCK_INIT; AcquireSRWLockExclusive(&l); const bool first = seen.insert(sig).second && seen.size() < 60; ReleaseSRWLockExclusive(&l);
        if (first) OverlayLog("live paint pass: square %d %s", si, sig);
    }
    // (ours can still be bound from this square's last draw: the context skips binding what it believes is there)
    const bool blend = v[8] && (v[8] == q.mine || LpIsBlend(v[8]));
    if (blend && !q.orig && v[8] != q.mine) { q.orig = v[8]; q.orig->AddRef(); }
    if (!blend) { for (auto* t : v) if (t) t->Release(); return; }   // another pass: left alone
    AcquireSRWLockExclusive(&g_lpKL);
    for (int g = 0; g < 3; ++g) for (int j = 0; j < 4; ++j) {   // what each material looks like, for squares that lack it
        ID3D11ShaderResourceView* s = v[g < 2 ? g * 4 + j : 9 + j]; const int layer = kLayerOfSlot[j], kind = q.kinds[layer];
        if (s && q.over[layer] < 0 && !q.wasOver[layer] && v[8] != q.mine && !g_lpKindSrv[g].count(kind)) { s->AddRef(); g_lpKindSrv[g][kind] = s; } }
    ReleaseSRWLockExclusive(&g_lpKL);
    for (auto* s : v) if (s) s->Release();
    // Ours is made the first time the square is drawn, there and then (the device makes textures on any thread), so the
    // game's recorded drawing - which it keeps and replays while the view stays put (seen 2026-12-19: paint showed only after
    // the camera went away and back) - holds ours from the start. Its picture is copied in on the next present.
    if (!q.mine && InterlockedCompareExchange(&q.creating, 1, 0) == 0) {
        ID3D11Resource* r = nullptr; q.orig->GetResource(&r); ID3D11Texture2D* t = nullptr;
        if (r && SUCCEEDED(r->QueryInterface(__uuidof(ID3D11Texture2D), (void**)&t)) && t) {
            D3D11_TEXTURE2D_DESC d{}; t->GetDesc(&d); d.Usage = D3D11_USAGE_DEFAULT; d.CPUAccessFlags = 0; ID3D11Texture2D* nt = nullptr; ID3D11ShaderResourceView* nv = nullptr;
            ID3D11Device* dev = nullptr; c->GetDevice(&dev);
            if (dev && SUCCEEDED(dev->CreateTexture2D(&d, nullptr, &nt)) && nt && SUCCEEDED(dev->CreateShaderResourceView(nt, nullptr, &nv)) && nv) { q.tex = nt; InterlockedExchange(&q.needFill, 1); MemoryBarrier(); q.mine = nv; }
            else if (nt) nt->Release();
            if (dev) dev->Release(); t->Release(); }
        if (r) r->Release();
    }
    if (!q.mine) return;
    { static std::set<int> seen; static SRWLOCK l = SRWLOCK_INIT; AcquireSRWLockExclusive(&l); const bool first = seen.insert(si).second; ReleaseSRWLockExclusive(&l);
      if (first) { ID3D11ShaderResourceView* b8 = nullptr; c->PSGetShaderResources(8, 1, &b8); OverlayLog("live paint: square %d drawn with its own blend picture (ctx %p, slot 8 was %p, ours %p)", si, c, b8, q.mine); if (b8) b8->Release(); } }
    c->PSSetShaderResources(8, 1, &q.mine);
    AcquireSRWLockShared(&g_lpKL);
    // a layer that had another material: its own one set again (a recorded drawing can still hold the other)
    for (int j = 0; j < 4; ++j) { const int layer = kLayerOfSlot[j]; const int k = q.over[layer] >= 0 ? q.over[layer] : q.wasOver[layer] ? q.kinds[layer] : -1; if (k < 0) continue;
        for (int g = 0; g < 3; ++g) { auto f = g_lpKindSrv[g].find(k); if (f != g_lpKindSrv[g].end()) c->PSSetShaderResources(g < 2 ? g * 4 + j : 9 + j, 1, &f->second); } }
    ReleaseSRWLockShared(&g_lpKL);
}
static void LpClearOver(LpSquare& q) {   // a layer that holds another material: the old one is gone from the square (where only it was: the square's main one)
    double tot[4] = {}; for (size_t i = 0; i < q.w.size(); i += 4) for (int k = 0; k < 4; ++k) tot[k] += q.w[i + k];
    for (int layer = 0; layer < 4; ++layer) { if (q.over[layer] < 0) continue;
        int keep = -1; for (int k = 0; k < 4; ++k) if (q.over[k] < 0 && (keep < 0 || tot[k] > tot[keep])) keep = k; if (keep < 0) keep = layer == 0 ? 1 : 0;
        for (size_t i = 0; i < q.w.size(); i += 4) { q.w[i + layer] = 0; if (q.w[i] + q.w[i + 1] + q.w[i + 2] + q.w[i + 3] < 1) q.w[i + keep] = 255; } }
}
static bool LpFill(LpSquare& q) {   // the game's picture copied into ours, and its weights read back
    if (!q.orig || !q.tex) return false;
    if (!q.base.empty()) { q.w = q.base; LpClearOver(q); return true; }   // undo: from the first read
    ID3D11Resource* r = nullptr; q.orig->GetResource(&r); if (!r) return false;
    ID3D11Texture2D* t = nullptr; const HRESULT hr = r->QueryInterface(__uuidof(ID3D11Texture2D), (void**)&t); r->Release(); if (FAILED(hr) || !t) return false;
    D3D11_TEXTURE2D_DESC d{}; t->GetDesc(&d);
    D3D11_TEXTURE2D_DESC sd = d; sd.Usage = D3D11_USAGE_STAGING; sd.BindFlags = 0; sd.CPUAccessFlags = D3D11_CPU_ACCESS_READ; sd.MiscFlags = 0; sd.MipLevels = 1;
    ID3D11Texture2D* stg = nullptr; if (FAILED(g_dev->CreateTexture2D(&sd, nullptr, &stg)) || !stg) { t->Release(); return false; }
    g_ctx->CopySubresourceRegion(stg, 0, 0, 0, 0, t, 0, nullptr);
    D3D11_MAPPED_SUBRESOURCE m{}; if (FAILED(g_ctx->Map(stg, 0, D3D11_MAP_READ, 0, &m))) { stg->Release(); t->Release(); return false; }
    q.w.assign(256 * 256 * 4, 0);
    for (int y = 0; y < 256; ++y) { const uint8_t* row = (const uint8_t*)m.pData + y * m.RowPitch;
        for (int x = 0; x < 256; ++x) for (int k = 0; k < 4; ++k) q.w[(y * 256 + x) * 4 + k] = row[x * 4 + kByte[k]]; }
    g_ctx->Unmap(stg, 0); stg->Release();
    size_t empty = 0; for (size_t i = 0; i < q.w.size(); i += 4) if (q.w[i] + q.w[i + 1] + q.w[i + 2] + q.w[i + 3] < 128) ++empty;
    if (empty * 2 > q.w.size() / 4) { t->Release(); q.w.clear(); return false; }   // not a whole picture (yet): later
    q.base = q.w;
    g_ctx->CopyResource(q.tex, t); t->Release();
    return true;
}
static void LpUpload(LpSquare& q) {   // every mip, averaged down as paint.rs does
    std::vector<float> lv = q.w; int wide = 256; std::vector<uint8_t> px;
    for (UINT mip = 0;; ++mip) {
        px.assign((size_t)wide * wide * 4, 0);
        for (int i = 0; i < wide * wide; ++i) { float s = 0; for (int k = 0; k < 4; ++k) s += lv[i * 4 + k];
            int sum = 0, big = 0; uint8_t b[4];
            for (int k = 0; k < 4; ++k) { const float v = s > 0 ? lv[i * 4 + k] * 255.0f / s : (k == 0 ? 255.0f : 0.0f); b[k] = (uint8_t)lroundf(v < 0 ? 0 : v > 255 ? 255 : v); sum += b[k]; if (b[k] > b[big]) big = k; }
            b[big] = (uint8_t)(b[big] + (255 - sum));   // add up to 255, as the game's own pictures do
            for (int k = 0; k < 4; ++k) px[i * 4 + kByte[k]] = b[k]; }
        g_ctx->UpdateSubresource(q.tex, mip, nullptr, px.data(), wide * 4, 0);
        if (wide == 1) break;
        const int half = wide / 2; std::vector<float> nx((size_t)half * half * 4);
        for (int y = 0; y < half; ++y) for (int x = 0; x < half; ++x) for (int k = 0; k < 4; ++k)
            nx[(y * half + x) * 4 + k] = (lv[((y * 2) * wide + x * 2) * 4 + k] + lv[((y * 2) * wide + x * 2 + 1) * 4 + k] + lv[((y * 2 + 1) * wide + x * 2) * 4 + k] + lv[((y * 2 + 1) * wide + x * 2 + 1) * 4 + k]) / 4;
        lv.swap(nx); wide = half;
    }
}
// A material no ground on screen has shown yet: its textures from our own copies. Which of a tile's three groups of slots takes
// the normal, the diffuse and the specular one is read off a material the game does show: the same small mip, byte for byte.
static int g_lpGroup[3] = { -1, -1, -1 };   // slot group -> 0 normal, 1 diffuse, 2 specular
static bool g_lpSrgb[3];   // slot group -> the game reads it with gamma: ours is read the same way
static bool SrgbView(ID3D11ShaderResourceView* v) { D3D11_SHADER_RESOURCE_VIEW_DESC d{}; v->GetDesc(&d); return d.Format == DXGI_FORMAT_BC1_UNORM_SRGB || d.Format == DXGI_FORMAT_BC2_UNORM_SRGB || d.Format == DXGI_FORMAT_BC3_UNORM_SRGB || d.Format == DXGI_FORMAT_BC7_UNORM_SRGB; }
static bool LpGroups() {
    if (g_lpGroup[0] >= 0) return true; static DWORD at; if (GetTickCount() - at < 500) return false; at = GetTickCount();
    std::vector<std::pair<int, std::array<ID3D11ShaderResourceView*, 3>>> seen;
    AcquireSRWLockShared(&g_lpKL); for (auto& e : g_lpKindSrv[0]) if (g_lpKindSrv[1].count(e.first) && g_lpKindSrv[2].count(e.first)) seen.push_back({ e.first, { e.second, g_lpKindSrv[1][e.first], g_lpKindSrv[2][e.first] } }); ReleaseSRWLockShared(&g_lpKL);
    for (auto& e : seen) {
        KindLook* k = LooksOf(e.first); if (!k) continue; int got[3] = { -1, -1, -1 };
        for (int g = 0; g < 3; ++g) {
            ID3D11Resource* r = nullptr; e.second[g]->GetResource(&r); ID3D11Texture2D* t = nullptr; if (r) { r->QueryInterface(__uuidof(ID3D11Texture2D), (void**)&t); r->Release(); } if (!t) continue;
            D3D11_TEXTURE2D_DESC d{}; t->GetDesc(&d); UINT mip = 0; while (mip < d.MipLevels && (d.Width >> mip) > 8) ++mip;
            if (mip < d.MipLevels && (d.Width >> mip) == 8 && (d.Height >> mip) == 8) {
                D3D11_TEXTURE2D_DESC sd = d; sd.Width = sd.Height = 8; sd.MipLevels = sd.ArraySize = 1; sd.Usage = D3D11_USAGE_STAGING; sd.BindFlags = sd.MiscFlags = 0; sd.CPUAccessFlags = D3D11_CPU_ACCESS_READ; ID3D11Texture2D* st = nullptr;
                if (SUCCEEDED(g_dev->CreateTexture2D(&sd, nullptr, &st)) && st) { g_ctx->CopySubresourceRegion(st, 0, 0, 0, 0, t, mip, nullptr); D3D11_MAPPED_SUBRESOURCE m{};
                    if (SUCCEEDED(g_ctx->Map(st, 0, D3D11_MAP_READ, 0, &m))) {
                        for (int i = 0; i < 3; ++i) { const auto& tl = k->t[i].tail; if (tl.empty()) continue; const size_t row = tl.size() / 2; if (!memcmp(m.pData, tl.data(), row) && !memcmp((const uint8_t*)m.pData + m.RowPitch, tl.data() + row, row)) got[g] = i; }
                        g_ctx->Unmap(st, 0); } st->Release(); } }
            t->Release();
        }
        { static int n; if (n++ < 12) OverlayLog("looks: %s in the game: slot groups hold %d %d %d (0 normal, 1 diffuse, 2 specular)", g_lookNames[e.first].c_str(), got[0], got[1], got[2]); }
        int miss = -1, have = 0; bool used[3] = {}; for (int g = 0; g < 3; ++g) if (got[g] >= 0 && !used[got[g]]) { used[got[g]] = true; ++have; } else miss = g;
        if (have == 2) for (int i = 0; i < 3; ++i) if (!used[i]) got[miss] = i;   // two known: the third is what is left
        if (have >= 2) { memcpy(g_lpGroup, got, sizeof got); for (int g = 0; g < 3; ++g) g_lpSrgb[g] = SrgbView(e.second[g]); OverlayLog("looks: the game reads its slot groups with gamma %d %d %d", g_lpSrgb[0], g_lpSrgb[1], g_lpSrgb[2]); return true; }
    }
    return false;
}
static bool LpLoadKind(int kind) {
    KindLook* k = LooksOf(kind); if (!k || !LpGroups()) return false;
    static ID3D11ShaderResourceView* dull; if (!dull) {   // four materials (cliff, darkrock, eroded, wetsand) have no specular texture
        // Mid grey, the ground shader's own default. Not black: the shader weighs each material by its specular green ^ 1.5, so with
        // black a fully painted cliff was only a quarter cliff (seen 2026-12-28, read in the ground's pixel shaders).
        uint32_t px[16]; for (auto& v : px) v = 0xFF808080; D3D11_TEXTURE2D_DESC td{}; td.Width = td.Height = 4; td.MipLevels = td.ArraySize = 1; td.Format = DXGI_FORMAT_R8G8B8A8_UNORM; td.SampleDesc.Count = 1; td.Usage = D3D11_USAGE_IMMUTABLE; td.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        D3D11_SUBRESOURCE_DATA sd{ px, 16, 0 }; ID3D11Texture2D* t = nullptr; if (SUCCEEDED(g_dev->CreateTexture2D(&td, &sd, &t)) && t) { g_dev->CreateShaderResourceView(t, nullptr, &dull); t->Release(); } if (!dull) return false; }
    AcquireSRWLockExclusive(&g_lpKL);
    for (int g = 0; g < 3; ++g) if (!g_lpKindSrv[g].count(kind)) { Look& lk = k->t[g_lpGroup[g]]; ID3D11ShaderResourceView* v = !lk.srv ? dull : lk.fam > 3 ? lk.srv : g_lpSrgb[g] ? lk.gamma : lk.ui; if (!v) v = lk.srv; v->AddRef(); g_lpKindSrv[g][kind] = v; }
    ReleaseSRWLockExclusive(&g_lpKL); OverlayLog("live paint: %s from our own copies", g_lookNames[kind].c_str()); return true;
}
// A square shows four materials. The first four painted on it keep their place and a fifth is turned down (it used to turn
// the least used one into itself, seen 2026-12-28: half a cliff became sand); one painted over all but wholly (under
// 64 pixels = 4 m2 left; a fresh 8 m hill is some 650) makes room.
// paint.rs builds the map by the same rule, so what is seen here is what a save gives.
static bool LpApply(LpSquare& q, int sx, int sy, const LpDab& d) {
    int layer = -1;
    const float ox = (std::max)(sx * 64.0f, (std::min)(sx * 64.0f + 64, d.x)) - d.x, oy = (std::max)(sy * 64.0f, (std::min)(sy * 64.0f + 64, d.y)) - d.y;
    if (hypotf(ox, oy) >= d.r * 0.95f) return true;   // only its faint rim reaches this square
    if (d.s < 0) { for (int k = 0; k < 4; ++k) if ((q.over[k] >= 0 ? q.over[k] : q.kinds[k]) == d.kind) { q.painted[k] = true; break; } return true; }   // paint the saved map has already: only its place is kept
    for (int k = 0; k < 4; ++k) if ((q.over[k] >= 0 ? q.over[k] : q.kinds[k]) == d.kind) { layer = k; break; }
    if (layer < 0) {   // the square lacks it: the layer used least takes it, if the game has shown that material somewhere
        AcquireSRWLockShared(&g_lpKL); const bool seen = g_lpKindSrv[0].count(d.kind) && g_lpKindSrv[1].count(d.kind) && g_lpKindSrv[2].count(d.kind); ReleaseSRWLockShared(&g_lpKL);
        if (!seen && !LpLoadKind(d.kind)) { ++g_lpMissing; q.waiting.push_back(d); return false; }   // tried again once the game has drawn that material
        double tot[4] = {}; for (size_t i = 0; i < q.w.size(); i += 4) for (int k = 0; k < 4; ++k) tot[k] += q.w[i + k];
        double all = 0; for (double t : tot) all += t;
        for (int k = 0; k < 4; ++k) if (!q.painted[k] && (layer < 0 || tot[k] < tot[layer])) layer = k;   // the least used one nobody painted
        if (layer < 0) { layer = 0; for (int k = 1; k < 4; ++k) if (tot[k] < tot[layer]) layer = k; if (tot[layer] >= 64 * 255.0) { if (g_lpCountGave) ++g_lpGaveWay; return false; } }
        int keep = layer == 0 ? 1 : 0; for (int k = 0; k < 4; ++k) if (k != layer && tot[k] > tot[keep]) keep = k;
        for (size_t i = 0; i < q.w.size(); i += 4) { q.w[i + layer] = 0;   // where only the old material was, the square's main one (not the new one)
            if (q.w[i] + q.w[i + 1] + q.w[i + 2] + q.w[i + 3] < 1) q.w[i + keep] = 255; }
        q.over[layer] = d.kind;
        { static int n; if (n++ < 60) OverlayLog("live paint: square %d,%d layer %d now holds kind %d (used %.0f%%)", sx, sy, layer, d.kind, all > 0 ? tot[layer] * 100 / all : 0.0); }
    }
    const float lx = sx * 64.0f, ly = sy * 64.0f;
    auto span = [&](float c, float low, int& a, int& b) { auto i = [&](float v) { float f = (v - low) / 64.0f * 256.0f; return (int)(f < 0 ? 0 : f > 256 ? 256 : f); }; a = i(c - d.r); b = i(c + d.r + 0.25f); };
    int x0, x1, y0, y1; span(d.x, lx, x0, x1); span(d.y, ly, y0, y1);
    for (int y = y0; y < y1; ++y) for (int x = x0; x < x1; ++x) {
        const float mx = lx + (x + 0.5f) * 64.0f / 256, my = ly + (y + 0.5f) * 64.0f / 256;
        const float fr = hypotf(mx - d.x, my - d.y) / d.r; float s = 2.0f * (1.0f - fr); s = s < 0 ? 0 : s > 1 ? 1 : s;
        const float by = s * s * (3 - 2 * s) * (d.s < 0 ? 0 : d.s > 1 ? 1 : d.s); if (by <= 0) continue;
        float* w = &q.w[(y * 256 + x) * 4]; for (int k = 0; k < 4; ++k) w[k] *= 1.0f - by; w[layer] += 255.0f * by;
    }
    q.painted[layer] = true;
    q.dirty = true;   // (stood after the return until 2026-12-23: paint only showed after an undo)
    return true;
}
static void LpFrame() {   // on the presenting thread: the dabs since last frame
    if (!g_lpOn || !g_dev || !g_ctx) return;
    { static DWORD at; if (GetTickCount() - at > 1000) { at = GetTickCount(); AcquireSRWLockShared(&g_lpL); const size_t n = g_lpVB.size(); const bool in = g_lpVB.count(g_lpLastVB) != 0; ReleaseSRWLockShared(&g_lpL);
        void** vt = *(void***)g_ctx;
        DetourDraws(vt);   // d3d11 itself swaps this table now and then: its draw functions get the hook at their start
        (void)n; (void)in; } }
    std::vector<LpDab> ds; AcquireSRWLockExclusive(&g_lpL); const bool reset = InterlockedExchange(&g_lpReset, 0) != 0; ds.swap(g_lpDabs); ReleaseSRWLockExclusive(&g_lpL);
    static DWORD resetAt; if (reset) resetAt = GetTickCount(); g_lpReplaying = GetTickCount() - resetAt < 500;   // the dabs right after an undo are its replay
    if (reset) { g_lpKeep.clear(); for (auto& q : g_lpSq) { q.pending.clear(); q.waiting.clear(); memset(q.painted, 0, sizeof q.painted); if (q.tex) InterlockedExchange(&q.needFill, 1); } }   // undo: the game's picture and the dabs left; a layer given another material keeps it, so the rest looks as before   // undo: back to the game's picture, then what is left is painted again
    for (auto& d : ds) g_lpSq[d.sq].pending.push_back((int)(&d - ds.data()));
    if (!ds.empty()) { static int n; if (n++ < 5) OverlayLog("live paint: %u dabs, first kind %d at %.1f %.1f r %.1f, square %d,%d (seen: %s)", (unsigned)ds.size(), ds[0].kind, ds[0].x, ds[0].y, ds[0].r, g_lpXY[ds[0].sq].first, g_lpXY[ds[0].sq].second, g_lpSq[ds[0].sq].orig ? "yes" : "no"); }
    for (size_t i = 0; i < g_lpSq.size(); ++i) {
        LpSquare& q = g_lpSq[i];
        for (int p : q.pending) g_lpKeep.push_back(ds[p]);
        if (q.tex && q.needFill) {   // made (or undone): the game's picture, then every dab of this square again
            if (!LpFill(q)) { static int n; if (n++ < 10) OverlayLog("live paint: square %d,%d: game picture not whole yet", g_lpXY[i].first, g_lpXY[i].second); q.pending.clear(); continue; }
            InterlockedExchange(&q.needFill, 0);
            q.dirty = true;
            { static int n; if (n++ < 60) OverlayLog("live paint: square %d,%d: own blend picture filled", g_lpXY[i].first, g_lpXY[i].second); }
            memset(q.painted, 0, sizeof q.painted);
            for (auto& d : g_lpKeep) if (d.sq == (int)i) LpApply(q, g_lpXY[i].first, g_lpXY[i].second, d);
            q.pending.clear();
        }
        if (!q.tex || q.w.empty()) { q.pending.clear(); continue; }   // not drawn yet: painted when it is (from the kept dabs)
        if (!q.waiting.empty()) { const LONG m = g_lpMissing; std::vector<LpDab> wt; wt.swap(q.waiting); for (auto& d : wt) LpApply(q, g_lpXY[i].first, g_lpXY[i].second, d); g_lpMissing = m; }   // (counted once)
        g_lpCountGave = !g_lpReplaying; for (int p : q.pending) LpApply(q, g_lpXY[i].first, g_lpXY[i].second, ds[p]); g_lpCountGave = false;   // (not for an undo's replay)
        q.pending.clear();
        if (q.dirty) { LpUpload(q); q.dirty = false; static int n; if (n++ < 10) OverlayLog("live paint: square %d,%d updated, layers now %d %d %d %d", g_lpXY[i].first, g_lpXY[i].second,
            q.over[0] >= 0 ? q.over[0] : q.kinds[0], q.over[1] >= 0 ? q.over[1] : q.kinds[1], q.over[2] >= 0 ? q.over[2] : q.kinds[2], q.over[3] >= 0 ? q.over[3] : q.kinds[3]); }
    }
}

// test aid: the weights of one square's own blend picture (4 bytes a pixel, layer order) to a file
volatile LONG g_lpDumpSq = -1; char g_lpDumpPath[MAX_PATH];
void OverlayPaintDump(int sx, int sy, const char* path) { AcquireSRWLockShared(&g_lpL); int f = -1; for (int i = 0; i < (int)g_lpXY.size(); ++i) if (g_lpXY[i].first == sx && g_lpXY[i].second == sy) f = i; ReleaseSRWLockShared(&g_lpL);
    strcpy_s(g_lpDumpPath, path); InterlockedExchange(&g_lpDumpSq, f); }
static void LpDumpFrame() {
    const LONG i = InterlockedExchange(&g_lpDumpSq, -1); if (i < 0 || i >= (LONG)g_lpSq.size()) return; LpSquare& q = g_lpSq[i];
    FILE* o = nullptr; if (fopen_s(&o, g_lpDumpPath, "wb") || !o) return;
    for (float v : q.w) { const uint8_t b = (uint8_t)(v < 0 ? 0 : v > 255 ? 255 : v); fwrite(&b, 1, 1, o); }
    fclose(o); OverlayLog("live paint: square %ld weights written (%u values, own picture %p, orig %p)", i, (unsigned)q.w.size(), q.mine, q.orig);
}
