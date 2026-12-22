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

// A pad button as the game draws it: a dark disc with a coloured letter; longer names (RB, BACK) in a pill.
float Glyph(ImDrawList* dl, ImVec2 c, float r, const char* t, ImU32 col) {   // returns its width
    ImGui::PushFont(g_fGlyph);
    const ImVec2 ts = ImGui::CalcTextSize(t);
    float w = 2 * r;
    if (strlen(t) > 1) {
        w = ts.x + r * 1.1f; if (w < 2 * r) w = 2 * r;
        dl->AddRectFilled(ImVec2(c.x - w / 2, c.y - r), ImVec2(c.x + w / 2, c.y + r), Col(20, 20, 20, 210), r);
        dl->AddRect(ImVec2(c.x - w / 2, c.y - r), ImVec2(c.x + w / 2, c.y + r), Col(200, 200, 200, 160), r, 0, 1.2f);
    } else {
        dl->AddCircleFilled(c, r, Col(20, 20, 20, 210), 24);
        dl->AddCircle(c, r, Col(200, 200, 200, 160), 24, 1.2f);
    }
    dl->AddText(ImVec2(c.x - ts.x / 2, c.y - ts.y / 2), col, t);
    ImGui::PopFont();
    return w;
}
ImU32 GlyphCol(const char* g) {
    if (!strcmp(g, "A")) return Col(110, 200, 90);
    if (!strcmp(g, "B")) return Col(230, 80, 70);
    if (!strcmp(g, "X")) return Col(80, 150, 240);
    if (!strcmp(g, "Y")) return Col(240, 200, 60);
    return Col(235, 235, 230);
}
// People, ships and kegs have no model of their own to photograph (they are spawners): a drawn figure instead, coloured by side.
// Returns false for anything else.
static bool LifeIcon(ImDrawList* dl, ImVec2 c, float r, const char* n, int tab, ImU32 ink) {
    auto has = [&](const char* w) { return strstr(n, w) != nullptr; };
    const ImU32 side = has("British") ? Col(196, 58, 48) : has("Spanish") ? Col(222, 184, 70) : has("Pirate") ? Col(70, 70, 70) : ink;
    auto person = [&](ImVec2 p, float k, ImU32 body, ImU32 trim) {
        dl->AddCircleFilled(ImVec2(p.x, p.y - 0.62f * k), 0.16f * k, ink, 20);                                  // head
        dl->AddQuadFilled(ImVec2(p.x - 0.26f * k, p.y - 0.42f * k), ImVec2(p.x + 0.26f * k, p.y - 0.42f * k),
                          ImVec2(p.x + 0.20f * k, p.y + 0.12f * k), ImVec2(p.x - 0.20f * k, p.y + 0.12f * k), body);   // coat
        dl->AddRectFilled(ImVec2(p.x - 0.18f * k, p.y + 0.12f * k), ImVec2(p.x - 0.04f * k, p.y + 0.62f * k), ink);   // legs
        dl->AddRectFilled(ImVec2(p.x + 0.04f * k, p.y + 0.12f * k), ImVec2(p.x + 0.18f * k, p.y + 0.62f * k), ink);
        dl->AddLine(ImVec2(p.x - 0.26f * k, p.y - 0.42f * k), ImVec2(p.x + 0.20f * k, p.y + 0.12f * k), trim, 0.05f * k);   // belt
    };
    if (tab == kTabShips || has("schooner") || has("brig") || has("frigate") || has("gunboat") || has("man o'")) {
        const float w = r * 1.5f;
        dl->AddQuadFilled(ImVec2(c.x - w, c.y + 0.25f * r), ImVec2(c.x + w, c.y + 0.25f * r), ImVec2(c.x + 0.7f * w, c.y + 0.7f * r), ImVec2(c.x - 0.8f * w, c.y + 0.7f * r), ink);   // hull
        dl->AddLine(ImVec2(c.x - 0.05f * r, c.y + 0.25f * r), ImVec2(c.x - 0.05f * r, c.y - 1.0f * r), ink, 0.07f * r);   // mast
        const int sails = has("man o'") || has("frigate") ? 3 : has("brig") ? 2 : 1;
        for (int i = 0; i < sails; ++i) {
            const float y0 = c.y - 0.95f * r + i * (1.1f * r / sails), y1 = y0 + 0.9f * r / sails;
            dl->AddQuadFilled(ImVec2(c.x - 0.75f * r, y0), ImVec2(c.x + 0.65f * r, y0), ImVec2(c.x + 0.75f * r, y1), ImVec2(c.x - 0.85f * r, y1), Col(225, 218, 196));
        }
        dl->AddRectFilled(ImVec2(c.x - 0.05f * r, c.y - 1.25f * r), ImVec2(c.x + 0.4f * r, c.y - 1.02f * r), side);   // flag
        return true;
    }
    if (has("Townsfolk")) { person(ImVec2(c.x - 0.5f * r, c.y + 0.1f * r), r * 1.35f, Col(120, 104, 84), ink); person(ImVec2(c.x + 0.45f * r, c.y), r * 1.5f, Col(150, 130, 96), ink); return true; }
    if (has("patrol") || has("guard post") || has("soldiers")) {
        person(ImVec2(c.x - 0.2f * r, c.y), r * 1.6f, side, Col(235, 235, 230));
        dl->AddLine(ImVec2(c.x + 0.35f * r, c.y + 0.5f * r), ImVec2(c.x + 0.35f * r, c.y - 1.05f * r), ink, 0.08f * r);   // musket
        dl->AddLine(ImVec2(c.x + 0.35f * r, c.y - 1.05f * r), ImVec2(c.x + 0.35f * r, c.y - 1.3f * r), Col(200, 200, 200), 0.05f * r);   // bayonet
        return true;
    }
    if (has("Animal")) {   // a four-legged animal side on
        dl->AddEllipseFilled(ImVec2(c.x, c.y), ImVec2(0.7f * r, 0.32f * r), ink, 0, 24);
        dl->AddCircleFilled(ImVec2(c.x + 0.78f * r, c.y - 0.3f * r), 0.2f * r, ink, 16);
        for (float x : { -0.5f, -0.25f, 0.25f, 0.5f }) dl->AddRectFilled(ImVec2(c.x + x * r - 0.06f * r, c.y + 0.15f * r), ImVec2(c.x + x * r + 0.06f * r, c.y + 0.7f * r), ink);
        return true;
    }
    if (has("Birds")) {
        for (int i = 0; i < 3; ++i) {
            const ImVec2 b(c.x + (i - 1) * 0.75f * r, c.y + (i == 1 ? -0.35f : 0.2f) * r); const float k = 0.5f * r;
            dl->AddBezierQuadratic(ImVec2(b.x - k, b.y - 0.3f * k), ImVec2(b.x - 0.4f * k, b.y - k), b, ink, 0.12f * k);
            dl->AddBezierQuadratic(b, ImVec2(b.x + 0.4f * k, b.y - k), ImVec2(b.x + k, b.y - 0.3f * k), ink, 0.12f * k);
        }
        return true;
    }
    if (has("Edward arrives")) { person(c, r * 1.6f, Col(70, 90, 140), Col(214, 178, 96)); dl->AddTriangleFilled(ImVec2(c.x - 0.3f * r, c.y + 1.15f * r), ImVec2(c.x + 0.3f * r, c.y + 1.15f * r), ImVec2(c.x, c.y + 0.85f * r), Col(214, 178, 96)); return true; }
    if (has("Golden light")) {   // the game's glowing pickup light: no model, so a glow
        for (int i = 6; i >= 1; --i) dl->AddCircleFilled(c, r * 0.15f * i, Col(255, 214, 110, 26 + (6 - i) * 20), 28);
        dl->AddCircleFilled(c, r * 0.16f, Col(255, 244, 210), 20);
        return true;
    }
    if (has("Powder keg")) {
        dl->AddRectFilled(ImVec2(c.x - 0.45f * r, c.y - 0.6f * r), ImVec2(c.x + 0.45f * r, c.y + 0.6f * r), Col(150, 40, 30), 0.15f * r);
        for (float y : { -0.35f, 0.35f }) dl->AddLine(ImVec2(c.x - 0.45f * r, c.y + y * r), ImVec2(c.x + 0.45f * r, c.y + y * r), ink, 0.08f * r);
        return true;
    }
    return false;
}
// The big word of a tile with no picture: what comes after "Kind: " ("Ground: raise" -> RAISE), a time ("Noon 12:00" -> 12:00),
// else the initials.
void BigWord(const char* name, char* out, size_t n) {
    out[0] = 0;
    if (const char* c = strstr(name, ": ")) {
        size_t k = 0; for (const char* q = c + 2; *q && k + 1 < n && k < 40; ++q) out[k++] = (char)toupper((unsigned char)*q); out[k] = 0;
        return;
    }
    const char* sp = strrchr(name, ' ');
    if (sp && strchr(sp, ':') && isdigit((unsigned char)sp[1])) { strncpy_s(out, n, sp + 1, _TRUNCATE); return; }
    int k = 0; for (const char* q = name; *q && k < 2; ++q) if ((q == name || q[-1] == ' ' || q[-1] == '_') && isalpha((unsigned char)*q)) out[k++] = (char)toupper(*q);
    out[k] = 0;
}

void Draw(const EditorView& v) {
    ImGuiIO& io = ImGui::GetIO();
    const float W = io.DisplaySize.x, H = io.DisplaySize.y, s = H / 1080.0f;
    ImDrawList* dl = ImGui::GetForegroundDrawList();
    const ImU32 white = Col(235, 235, 230), dim = Col(160, 160, 150), gold = Col(214, 178, 96), red = Col(230, 90, 70), panel = Col(8, 10, 12, 170);
    if (!v.open) {   // play: only the play-area banner, in the game's desync-warning style (red rules)
        ImGui::PushFont(g_fTitle); const ImVec2 ts = ImGui::CalcTextSize(v.banner); const float y = 200 * s;
        dl->AddRectFilled(ImVec2(0, y - 22 * s), ImVec2(W, y + ts.y + 22 * s), Col(10, 6, 6, 170));
        dl->AddLine(ImVec2(W * 0.2f, y - 22 * s), ImVec2(W * 0.8f, y - 22 * s), red, 2.0f * s);
        dl->AddLine(ImVec2(W * 0.2f, y + ts.y + 22 * s), ImVec2(W * 0.8f, y + ts.y + 22 * s), red, 2.0f * s);
        dl->AddText(ImVec2(W / 2 - ts.x / 2, y), white, v.banner); ImGui::PopFont();
        return;
    }
    char buf[256];
    // Small text over the game picture: a dark copy 1.5 px down-right first, so it reads over sand and sky alike.
    auto SText = [&](ImVec2 p, ImU32 col, const char* t) { dl->AddText(ImVec2(p.x + 1.5f * s, p.y + 1.5f * s), Col(0, 0, 0, 200), t); dl->AddText(p, col, t); };

    // ---- Map Studio look (2026-12-18, krys's pick: the four-screen proposal, made stronger). Night-ink panels with a thin
    // gold rule, Cinzel for names, Inter for everything else, the pad's real button pictures. Top bar: app, where, tool tabs,
    // the map's budget. Right: the "in hand" card. Bottom: the dock (the library strip with pictures, then the buttons).
    const ImU32 cInk = Col(8, 12, 16, 214), cInk2 = Col(14, 20, 26, 232), cGoldF = Col(201, 168, 92), cGoldL = Col(227, 194, 122), cGoldR = Col(201, 168, 92, 128),
                cText = Col(239, 230, 210), cSoft = Col(216, 204, 180), cMute = Col(185, 173, 149), cGreen = Col(79, 184, 106), cWhite = Col(250, 248, 242);
    const ImU32 cGold = cGoldL, cDim = cMute; (void)cGold; (void)cDim;
    auto Lower = [](const char* in, char* out, size_t n) { size_t i = 0; for (; in[i] && i + 1 < n; ++i) out[i] = (char)tolower((unsigned char)in[i]); out[i] = 0; };
    auto Title = [](const char* in, char* out, size_t n) {   // "SACKSSTACK 01A" / "sacksstack 01a" -> "Sacksstack 01a"
        size_t i = 0; for (; in[i] && i + 1 < n; ++i) out[i] = (char)tolower((unsigned char)in[i]); out[i] = 0;
        for (size_t k = 0; out[k]; ++k) if (isalpha((unsigned char)out[k])) { out[k] = (char)toupper((unsigned char)out[k]); break; }
    };
    auto TW = [](ImFont* f, const char* t) { return f->CalcTextSizeA(f->FontSize, FLT_MAX, 0, t).x; };
    auto T = [&](ImFont* f, ImVec2 p, ImU32 col, const char* t) { dl->AddText(f, f->FontSize, p, col, t); };
    auto TS = [&](ImFont* f, ImVec2 p, ImU32 col, const char* t) {   // with a soft shadow, for text over the world
        dl->AddText(f, f->FontSize, ImVec2(p.x + 1.5f * s, p.y + 1.5f * s), Col(0, 0, 0, (int)(150 * ((col >> 24) & 255) / 255)), t); dl->AddText(f, f->FontSize, p, col, t); };
    // Small capitals with wide spacing ("IN HAND", "RECENT"); returns the width.
    auto Caps = [&](ImVec2 p, ImU32 col, const char* t, float spacing) -> float {
        ImFont* f = g_fCaps; float x = p.x; char ch[2] = { 0, 0 };
        for (const char* q = t; *q; ++q) { ch[0] = (char)toupper((unsigned char)*q); dl->AddText(f, f->FontSize, ImVec2(x, p.y), col, ch); x += TW(f, ch) + spacing * s; }
        return x - p.x;
    };
    auto CapsW = [&](const char* t, float spacing) { float w = 0; char ch[2] = { 0, 0 }; for (const char* q = t; *q; ++q) { ch[0] = (char)toupper((unsigned char)*q); w += TW(g_fCaps, ch) + spacing * s; } return w; };
    auto Panel = [&](ImVec2 a, ImVec2 b) {   // ink, a gold hairline, a faint inner glow at the top
        dl->AddRectFilled(a, b, cInk);
        dl->AddRectFilledMultiColor(a, ImVec2(b.x, a.y + 40 * s), Col(201, 168, 92, 22), Col(201, 168, 92, 22), Col(201, 168, 92, 0), Col(201, 168, 92, 0));
        dl->AddRect(a, b, Col(201, 168, 92, 102), 0, 0, 1.2f * s);
    };
    auto GlyphFile = [](const char* g) -> const char* {
        static const char* const m[][2] = { { "A", "A" }, { "B", "B" }, { "X", "X" }, { "Y", "Y" }, { "LB", "LB" }, { "RB", "RB" }, { "LT", "LT" }, { "RT", "RT" },
            { "LS", "LS" }, { "RS", "RS" }, { "START", "Start" }, { "BACK", "Back" }, { "UP", "Up" }, { "DOWN", "Down" }, { "LEFT", "Left" }, { "RIGHT", "Right" },
            { "+", "Dpad" }, { "pad", "Dpad" } };
        for (auto& e : m) if (!_stricmp(g, e[0])) return e[1];
        return nullptr;
    };
    auto GlyphImg = [&](const char* g, float x, float yc, float hgt) -> float {   // the pad's own button picture; returns its width
        char n[32]; const char* f = GlyphFile(g);
        const UiTex* ref = Ui("glyphs\\A");
        if (f) { sprintf_s(n, "glyphs\\%s", f); if (const UiTex* t = Ui(n)) { const float k = hgt / (ref ? ref->h : t->h), w = t->w * k, h = t->h * k;
            dl->AddImage((ImTextureID)t->srv, ImVec2(x, yc - h / 2), ImVec2(x + w, yc + h / 2)); return w; } }
        return Glyph(dl, ImVec2(x + hgt / 2, yc), hgt / 2, g, GlyphCol(g));
    };
    const float tick = (float)(GetTickCount() % 100000) / 1000.0f;
    auto BigFit = [&](ImVec2 a, ImVec2 b, const char* name, ImU32 col) {
        char bw[64]; BigWord(name, bw, sizeof bw); if (char* p = strchr(bw, '(')) { *p = 0; } size_t n = strlen(bw); while (n && bw[n - 1] == ' ') bw[--n] = 0;
        const float mw = b.x - a.x - 16 * s;
        for (ImFont* f : { g_fCin, g_fCinM, g_fUiB }) {
            const ImVec2 ts = f->CalcTextSizeA(f->FontSize, FLT_MAX, mw, bw);
            if (ts.x <= mw && ts.y <= (b.y - a.y) - 8 * s || f == g_fUiB) {
                // centre each wrapped line
                const char* q = bw; float y = (a.y + b.y) / 2 - ts.y / 2;
                while (*q) { const char* e = f->CalcWordWrapPositionA(1.0f, q, q + strlen(q), mw); if (e == q) e = q + 1;
                    const float lw = f->CalcTextSizeA(f->FontSize, FLT_MAX, 0, q, e).x; dl->AddText(f, f->FontSize, ImVec2((a.x + b.x) / 2 - lw / 2, y), col, q, e); y += f->FontSize; q = e; while (*q == ' ') ++q; }
                return;
            }
        }
    };
    static float animTab = -1, animSel = -1, animFirst = -1;   // eased positions: the tab highlight, the chosen tile, the strip's scroll
    auto Ease = [](float& a, float target) { if (a < -0.5f || fabsf(a - target) > 40) a = target; else a += (target - a) * 0.28f; if (fabsf(a - target) < 0.002f) a = target; };

    // ---- The Library, full screen (RS): kinds down the left with their counts, the picture grid, the chosen piece's card,
    // the buttons along the bottom. The world stays faintly behind it.
    auto LibraryScreen = [&]() {
        dl->AddRectFilled(ImVec2(0, 0), ImVec2(W, H), Col(10, 16, 21, 236));
        dl->AddRectFilledMultiColor(ImVec2(0, 0), ImVec2(W, 260 * s), Col(201, 168, 92, 16), Col(201, 168, 92, 16), Col(201, 168, 92, 0), Col(201, 168, 92, 0));
        const float L0 = 60 * s, top = 42 * s;
        T(g_fCinXL, ImVec2(L0, top), cText, "Library");
        int total = 0; for (int i = (v.app ? 0 : kTabPlants); i < kTabs; ++i) total += v.tabCount[i];
        char hd[96]; sprintf_s(hd, "%d pieces from every island  \xC2\xB7  green dot: loads live", total);
        T(g_fUi, ImVec2(L0 + TW(g_fCinXL, "Library") + 28 * s, top + g_fCinXL->FontSize * 0.5f - g_fUi->FontSize * 0.45f), cGoldF, hd);
        {   // search field, right
            const float sw = 430 * s, sx = W - L0 - sw, sy = top + 6 * s, sh = 52 * s;
            dl->AddRectFilled(ImVec2(sx, sy), ImVec2(sx + sw, sy + sh), Col(201, 168, 92, 20)); dl->AddRect(ImVec2(sx, sy), ImVec2(sx + sw, sy + sh), cGoldF, 0, 0, 1.3f * s);
            const ImVec2 mc(sx + 26 * s, sy + sh / 2); dl->AddCircle(ImVec2(mc.x - 2 * s, mc.y - 2 * s), 8 * s, cGoldL, 20, 2 * s); dl->AddLine(ImVec2(mc.x + 4 * s, mc.y + 4 * s), ImVec2(mc.x + 10 * s, mc.y + 10 * s), cGoldL, 2 * s);
            char q[96]; if (v.searching) sprintf_s(q, "%s_", v.query); else strcpy_s(q, "LB + RS or F3, then type");
            T(g_fUi, ImVec2(sx + 50 * s, sy + sh / 2 - g_fUi->FontSize * 0.52f), v.searching ? cText : cMute, q);
        }
        const float bodyY = top + 110 * s, legendY = H - 60 * s, bodyB = legendY - 30 * s;
        // kinds
        const float kw = 290 * s; float y = bodyY;
        Caps(ImVec2(L0, y), cGoldF, "kinds", 3.5f); y += g_fCaps->FontSize + 14 * s;
        for (int i = (v.app ? 0 : kTabPlants); i < kTabs; ++i) {
            char ln[24]; Title(kTabNames[i], ln, sizeof ln); char c[16]; sprintf_s(c, "%d", v.tabCount[i]);
            const bool on = i == v.tab; const float rh = 48 * s;
            if (on) dl->AddRectFilled(ImVec2(L0, y), ImVec2(L0 + kw, y + rh), cGoldF);
            T(on ? g_fUiB : g_fUi, ImVec2(L0 + 16 * s, y + rh / 2 - g_fUi->FontSize * 0.52f), on ? Col(16, 24, 30) : cSoft, ln);
            T(g_fUiS, ImVec2(L0 + kw - 16 * s - TW(g_fUiS, c), y + rh / 2 - g_fUiS->FontSize * 0.52f), on ? Col(40, 44, 40) : cMute, c);
            y += rh + 4 * s;
        }
        y += 14 * s; GlyphImg("LB", L0, y + 16 * s, 30 * s); GlyphImg("RB", L0 + 54 * s, y + 16 * s, 30 * s); T(g_fUiS, ImVec2(L0 + 112 * s, y + 16 * s - g_fUiS->FontSize / 2), cMute, "change kind");
        // details card, right
        const float dw = 400 * s, dx = W - L0 - dw;
        const int j = v.item - v.winFirst; const bool hasSel = v.nItems && j >= 0 && j < kWin;
        Panel(ImVec2(dx, bodyY), ImVec2(dx + dw, bodyB));
        if (hasSel) {
            const float pad = 24 * s; float cy = bodyY + pad; const float ph = 300 * s;
            const ImVec2 a(dx + pad, cy), b(dx + dw - pad, cy + ph);
            dl->AddRectFilledMultiColor(a, b, Col(44, 54, 58, 255), Col(44, 54, 58, 255), Col(20, 26, 32, 255), Col(20, 26, 32, 255));
            int budget = 1; ID3D11ShaderResourceView* pic = Pic(v.ids[j], budget); auto th = g_thumbs.find(v.keys[j]); if (th != g_thumbs.end()) pic = th->second;
            if (pic) { const float side = ph - 12 * s, mx = (a.x + b.x) / 2; dl->AddImage((ImTextureID)pic, ImVec2(mx - side / 2, a.y + 6 * s), ImVec2(mx + side / 2, a.y + 6 * s + side)); }
            else if (v.tileCol[j]) dl->AddRectFilled(ImVec2(a.x + 50 * s, a.y + 50 * s), ImVec2(b.x - 50 * s, b.y - 50 * s), v.tileCol[j]);
            else if (!LifeIcon(dl, ImVec2((a.x + b.x) / 2, (a.y + b.y) / 2), ph * 0.25f, v.items[j], v.tab, cGoldL)) BigFit(a, b, v.items[j], cGoldL);
            cy += ph + 20 * s;
            char nm[96]; Title(v.items[j], nm, sizeof nm);
            dl->AddText(g_fCinM, g_fCinM->FontSize, ImVec2(dx + pad, cy), cText, nm, nullptr, dw - 2 * pad);
            cy += g_fCinM->CalcTextSizeA(g_fCinM->FontSize, FLT_MAX, dw - 2 * pad, nm).y + 10 * s;
            char tn[24]; Title(kTabNames[v.tab], tn, sizeof tn); char ln[128];
            sprintf_s(ln, "%s  \xC2\xB7  %d of %d", tn, v.item + 1, v.nItems); T(g_fUiS, ImVec2(dx + pad, cy), cMute, ln); cy += g_fUiS->FontSize + 16 * s;
            const ImU32 lc = v.live[j] ? cGreen : cMute;
            dl->AddCircleFilled(ImVec2(dx + pad + 5 * s, cy + g_fUiS->FontSize / 2), 4.5f * s, lc);
            T(g_fUiS, ImVec2(dx + pad + 18 * s, cy), lc, v.live[j] ? "loads live: shows the moment you place it" : "a ghost for now: real after a save + reload"); cy += g_fUiS->FontSize + 18 * s;
            char dn[16]; Lower(kDetailNames[v.detail < kDetails ? v.detail : 0], dn, sizeof dn);
            const ImVec2 ca(dx + pad, cy), cb(dx + dw - pad, cy + 50 * s);
            dl->AddRectFilled(ca, cb, Col(239, 230, 210, 15));
            T(g_fUiS, ImVec2(ca.x + 14 * s, ca.y + 25 * s - g_fUiS->FontSize / 2), cMute, "detail when placed");
            const float gx = cb.x - 14 * s - TW(g_fUiB, dn); T(g_fUiB, ImVec2(gx, ca.y + 25 * s - g_fUiB->FontSize / 2), v.detail ? cGoldL : cText, dn);
            GlyphImg("X", gx - 40 * s, ca.y + 25 * s, 28 * s);
        }
        // the grid
        const float gx0 = L0 + kw + 40 * s, gx1 = dx - 40 * s, gw = gx1 - gx0, gapG = 14 * s;
        const float tw = (gw - gapG * (kLibCols - 1)) / kLibCols, th = tw * 0.78f;
        char sub[96]; char tn2[24]; Title(kTabNames[v.tab], tn2, sizeof tn2);
        if (v.searching && v.query[0]) sprintf_s(sub, "%s  \xE2\x80\xBA  matching \"%s\"  \xC2\xB7  %d found", tn2, v.query, v.nHits); else sprintf_s(sub, "%s  \xC2\xB7  %d pieces", tn2, v.nItems);
        T(g_fUiS, ImVec2(gx0, bodyY - 2 * s), cMute, sub);
        const float gy0 = bodyY + 36 * s; const int rowsVis = (int)((bodyB - gy0 + gapG) / (th + gapG));
        if (!v.nItems) T(g_fUi, ImVec2(gx0, gy0 + 20 * s), cMute, v.tab == kTabObjects || v.tab == kTabPlants ? "Nothing loaded near the camera yet: fly closer to an island" : "Nothing in this kind for this map");
        else {
            const int selRow = v.item / kLibCols; int row0 = selRow - rowsVis / 2; if (row0 < 0) row0 = 0;
            const int lastRow = (v.nItems - 1) / kLibCols; if (row0 > lastRow - rowsVis + 1) row0 = (std::max)(0, lastRow - rowsVis + 1);
            static float animRow = -1; Ease(animRow, (float)row0);
            int budget = 3;
            dl->PushClipRect(ImVec2(gx0 - 6 * s, gy0 - 6 * s), ImVec2(gx1 + 6 * s, bodyB), true);
            for (int r = (int)floorf(animRow) - 1; r <= (int)ceilf(animRow) + rowsVis; ++r) for (int c = 0; c < kLibCols; ++c) {
                const int i = r * kLibCols + c, jj = i - v.winFirst; if (r < 0 || i >= v.nItems || jj < 0 || jj >= kWin) continue;
                const ImVec2 a(gx0 + c * (tw + gapG), gy0 + (r - animRow) * (th + gapG)), b(a.x + tw, a.y + th);
                if (b.y < gy0 - 6 * s || a.y > bodyB) continue;
                auto thp = g_thumbs.find(v.keys[jj]); ID3D11ShaderResourceView* pic = thp != g_thumbs.end() ? thp->second : Pic(v.ids[jj], budget);
                dl->AddRectFilledMultiColor(a, b, Col(44, 54, 58, 255), Col(44, 54, 58, 255), Col(22, 28, 34, 255), Col(22, 28, 34, 255));
                if (pic) { const float side = th - 8 * s, mx = (a.x + b.x) / 2; dl->AddImage((ImTextureID)pic, ImVec2(mx - side / 2, a.y + 2 * s), ImVec2(mx + side / 2, a.y + 2 * s + side)); }
                else if (v.tileCol[jj]) dl->AddRectFilled(ImVec2(a.x + 30 * s, a.y + 20 * s), ImVec2(b.x - 30 * s, b.y - 46 * s), v.tileCol[jj]);
                else if (!LifeIcon(dl, ImVec2((a.x + b.x) / 2, a.y + th * 0.4f), th * 0.24f, v.items[jj], v.tab, cGoldL)) BigFit(ImVec2(a.x + 4 * s, a.y + 4 * s), ImVec2(b.x - 4 * s, b.y - 44 * s), v.items[jj], Col(227, 194, 122, 190));
                dl->AddRectFilledMultiColor(ImVec2(a.x, b.y - 50 * s), b, Col(8, 12, 16, 0), Col(8, 12, 16, 0), Col(8, 12, 16, 240), Col(8, 12, 16, 240));
                char nm[64]; Title(v.items[jj], nm, sizeof nm);
                dl->PushClipRect(a, b, true); T(g_fUiS, ImVec2(a.x + 10 * s, b.y - g_fUiS->FontSize - 9 * s), cText, nm); dl->PopClipRect();
                if (v.live[jj]) dl->AddCircleFilled(ImVec2(b.x - 13 * s, a.y + 13 * s), 5 * s, cGreen);
                dl->AddRect(a, b, Col(239, 230, 210, 46), 0, 0, 1.0f * s);
            }
            const float sr = (animSel < 0 ? (float)v.item : animSel); Ease(animSel, (float)v.item);
            const int si = v.item; const float scx = gx0 + (si % kLibCols) * (tw + gapG), scy = gy0 + (si / kLibCols - animRow) * (th + gapG); (void)sr;
            const float pulse = 0.75f + 0.25f * sinf(tick * 4.0f);
            dl->AddRect(ImVec2(scx - 3 * s, scy - 3 * s), ImVec2(scx + tw + 3 * s, scy + th + 3 * s), Col(227, 194, 122, (int)(255 * pulse)), 0, 0, 3.0f * s);
            dl->PopClipRect();
            // scroll bar
            if (lastRow + 1 > rowsVis) { const float f0 = animRow / (lastRow + 1), f1 = (animRow + rowsVis) / (lastRow + 1);
                dl->AddRectFilled(ImVec2(gx1 + 14 * s, gy0), ImVec2(gx1 + 17 * s, bodyB), Col(239, 230, 210, 30));
                dl->AddRectFilled(ImVec2(gx1 + 14 * s, gy0 + (bodyB - gy0) * f0), ImVec2(gx1 + 17 * s, gy0 + (bodyB - gy0) * (std::min)(1.0f, f1)), cGoldF); }
        }
        // buttons
        float x = L0; const float gyc = H - 42 * s;
        for (int i = 0; i < v.nLegend; ++i) {
            const char* tx = v.legend[i].t; char g2[8] = ""; if (tx[0] == '+' && tx[1] == ' ') { const char* c = strchr(tx, ':'); if (c && c - tx - 2 < 7) { memcpy(g2, tx + 2, c - tx - 2); g2[c - tx - 2] = 0; tx = c + 1; while (*tx == ' ') ++tx; } }
            x += GlyphImg(v.legend[i].g, x, gyc, 32 * s) + 4 * s; if (g2[0]) x += GlyphImg(g2, x, gyc, 32 * s) + 4 * s;
            char t[48]; Title(tx, t, sizeof t); T(g_fUi, ImVec2(x + 6 * s, gyc - g_fUi->FontSize * 0.52f), cSoft, t); x += TW(g_fUi, t) + 40 * s;
        }
    };

    if (v.libOpen) LibraryScreen(); else {
    // Cursor in the middle of the screen: a ring with a dot, white when it is on the ground.
    const ImVec2 c(W / 2, H / 2);
    const ImU32 cc = v.cursorOk ? Col(255, 255, 255, 220) : Col(220, 80, 60, 220);
    dl->AddCircle(c, 14 * s, cc, 32, 2.0f * s);
    dl->AddCircleFilled(c, 2.5f * s, cc);

    // Gray silhouette (an item that is not loaded here): its own triangles, shaded gray, far to near.
    for (int i = 0; i < v.nSil; ++i) {
        const float (*q)[2] = &v.silXY[i * 3];
        dl->AddTriangleFilled(ImVec2(W / 2 + q[0][0] * H / 2, H / 2 - q[0][1] * H / 2), ImVec2(W / 2 + q[1][0] * H / 2, H / 2 - q[1][1] * H / 2),
                              ImVec2(W / 2 + q[2][0] * H / 2, H / 2 - q[2][1] * H / 2), v.silCol[i]);
    }
    for (int i = 0; i < v.nLines; ++i)   // the reshaped ground
        dl->AddLine(ImVec2(W / 2 + v.lines[i][0][0] * H / 2, H / 2 - v.lines[i][0][1] * H / 2), ImVec2(W / 2 + v.lines[i][1][0] * H / 2, H / 2 - v.lines[i][1][1] * H / 2), v.lineCol[i], 1.3f * s);
    for (int i = 0; i + 1 < v.nRing; ++i)   // brush circle
        dl->AddLine(ImVec2(W / 2 + v.ring[i][0] * H / 2, H / 2 - v.ring[i][1] * H / 2), ImVec2(W / 2 + v.ring[i + 1][0] * H / 2, H / 2 - v.ring[i + 1][1] * H / 2), gold, 2.5f * s);
    // Picture preview of an item that is not loaded here and has no silhouette: its picture at the cursor, at its real size.
    if (v.pv && !v.pvSil) {
        int budget = 1; ID3D11ShaderResourceView* pic = Pic(v.pvId, budget);
        const float side = v.pvSize * H / 2;
        if (pic && side > 4 && side < 4 * H) {
            const ImVec2 pc(W / 2 + v.pvX * H / 2, H / 2 - v.pvY * H / 2);
            dl->AddImage((ImTextureID)pic, ImVec2(pc.x - side / 2, pc.y - side / 2), ImVec2(pc.x + side / 2, pc.y + side / 2), ImVec2(0, 0), ImVec2(1, 1), IM_COL32(255, 255, 255, 215));
        }
    }
    // The selected object: a gold ring with a pin over it.
    if (v.sel && v.selOk) {
        const ImVec2 p(W / 2 + v.selX * H / 2, H / 2 - v.selY * H / 2);
        if (p.x > 0 && p.x < W && p.y > 0 && p.y < H) {
            dl->AddCircle(p, 22 * s, gold, 40, 3.0f * s);
            dl->AddCircle(p, 26 * s, Col(20, 20, 20, 160), 40, 1.5f * s);
            const float r = 9 * s; const ImVec2 t(p.x, p.y - 30 * s);
            dl->AddTriangleFilled(t, ImVec2(t.x - r, t.y - 2 * r), ImVec2(t.x + r, t.y - 2 * r), gold);
        }
    }
    // Markers for People / Ships / Quests placements (they come to life in the saved map): on top of everything in the world.
    ImGui::PushFont(g_fUiS);
    for (int i = 0; i < v.nMarks; ++i) {
        const Mark& m = v.marks[i];
        const ImVec2 p(W / 2 + m.nx * H / 2, H / 2 - m.ny * H / 2);
        if (p.x < 0 || p.x > W || p.y < 0 || p.y > H) continue;
        const float r = 9 * s;
        dl->AddTriangleFilled(ImVec2(p.x, p.y), ImVec2(p.x - r, p.y - 2 * r), ImVec2(p.x + r, p.y - 2 * r), gold);
        dl->AddTriangle(ImVec2(p.x, p.y), ImVec2(p.x - r, p.y - 2 * r), ImVec2(p.x + r, p.y - 2 * r), Col(20, 20, 20, 220), 1.5f * s);
        char b[80]; sprintf_s(b, "%s  %.0f m", m.label, m.dist);
        const ImVec2 ts = ImGui::CalcTextSize(b);
        dl->AddRectFilled(ImVec2(p.x - ts.x / 2 - 6 * s, p.y - 2 * r - ts.y - 8 * s), ImVec2(p.x + ts.x / 2 + 6 * s, p.y - 2 * r - 4 * s), Col(8, 12, 16, 220), 0);
        dl->AddText(ImVec2(p.x - ts.x / 2, p.y - 2 * r - ts.y - 6 * s), white, b);
    }
    ImGui::PopFont();

    // ---- Top bar
    const float barH = 80 * s;
    dl->AddRectFilled(ImVec2(0, 0), ImVec2(W, barH), cInk);
    dl->AddRectFilledMultiColor(ImVec2(0, barH), ImVec2(W, barH + 26 * s), Col(8, 12, 16, 120), Col(8, 12, 16, 120), Col(8, 12, 16, 0), Col(8, 12, 16, 0));
    dl->AddLine(ImVec2(0, barH), ImVec2(W, barH), cGoldR, 1.5f * s);
    float bx = 36 * s; const float byc = barH / 2;
    {
        const char* app = v.app ? "Map Creator" : "Map Editor";
        T(g_fCin, ImVec2(bx, byc - g_fCin->FontSize * 0.56f), cText, app); bx += TW(g_fCin, app) + 20 * s;
        const char* where = v.app ? "your own sea" : "the live world";
        T(g_fUi, ImVec2(bx, byc - g_fUi->FontSize * 0.5f), cGoldF, where); bx += TW(g_fUi, where) + 34 * s;
    }
    // tool tabs: segments, the chosen one solid gold (it slides there)
    const int firstTab = v.app ? 0 : kTabPlants; float tabsEnd = 0;
    {
        float x = bx; x += GlyphImg("LEFT", x, byc, 34 * s) + 10 * s;
        float tx[kTabs], tw[kTabs];
        for (int i = firstTab; i < kTabs; ++i) { char ln[24]; Title(kTabNames[i], ln, sizeof ln); tx[i] = x; tw[i] = TW(g_fUiB, ln) + 36 * s; x += tw[i] + 4 * s; }
        Ease(animTab, (float)v.tab);
        const int t0 = (int)floorf(animTab); const float fr = animTab - t0;
        const int ta = t0 < firstTab ? firstTab : t0 >= kTabs ? kTabs - 1 : t0, tb = ta + 1 < kTabs ? ta + 1 : ta;
        const float hx = tx[ta] + (tx[tb] - tx[ta]) * fr, hw = tw[ta] + (tw[tb] - tw[ta]) * fr, th = 40 * s;
        dl->AddRectFilled(ImVec2(hx, byc - th / 2), ImVec2(hx + hw, byc + th / 2), cGoldF);
        for (int i = firstTab; i < kTabs; ++i) {
            char ln[24]; Title(kTabNames[i], ln, sizeof ln);
            const bool on = i == v.tab;
            T(on ? g_fUiB : g_fUi, ImVec2(tx[i] + 18 * s, byc - g_fUi->FontSize * 0.52f), on ? Col(16, 24, 30) : cSoft, ln);
        }
        tabsEnd = x + 6 * s + GlyphImg("RIGHT", x + 6 * s, byc, 34 * s);
    }
    // budget: "Budget [bar] 34%" then the count
    {
        const float f = v.placed <= 0 ? 0.0f : v.placed >= 4096 ? 1.0f : v.placed / 4096.0f;
        char cnt[48]; sprintf_s(cnt, "%d / 4096", v.placed);
        float x = W - 36 * s - TW(g_fUiB, cnt);
        T(g_fUiB, ImVec2(x, byc - g_fUiB->FontSize * 0.52f), f > 0.9f ? Col(224, 106, 90) : cText, cnt);
        const float bw = 190 * s; x -= bw + 18 * s;
        dl->AddRectFilled(ImVec2(x, byc - 4 * s), ImVec2(x + bw, byc + 4 * s), Col(239, 230, 210, 50));
        if (f > 0) dl->AddRectFilled(ImVec2(x, byc - 4 * s), ImVec2(x + (std::max)(bw * f, 3 * s), byc + 4 * s), f > 0.9f ? Col(224, 106, 90) : f > 0.75f ? Col(230, 160, 70) : cGoldF);
        x -= TW(g_fUi, "budget") + 14 * s; if (x > tabsEnd + 10 * s) T(g_fUi, ImVec2(x, byc - g_fUi->FontSize * 0.52f), cSoft, "budget");   // the Map Creator's ten tabs leave no room for the word
        // save state under the bar, right
        const char* st = nullptr; ImU32 sc = cGoldL; char sb[200];
        if (v.saveState == 1) st = "saving the map...";
        else if (v.saveState == 3) { sprintf_s(sb, "saving failed: %s", v.saveWhy[0] ? v.saveWhy : "see build.log"); st = sb; sc = Col(224, 106, 90); }
        else if (v.unsaved) { st = "unsaved changes  \xC2\xB7  hold LS to save"; sc = cSoft; }
        else if (v.saveState == 2) st = "map saved";
        if (v.changes) { sprintf_s(sb, "%s%s%d change%s to the world's own", st ? st : "", st ? "  \xC2\xB7  " : "", v.changes, v.changes == 1 ? "" : "s"); st = sb; }
        if (st) {
            const float w = TW(g_fUiS, st) + 28 * s, y0 = barH + 12 * s;
            dl->AddRectFilled(ImVec2(W - 36 * s - w, y0), ImVec2(W - 36 * s, y0 + g_fUiS->FontSize + 12 * s), cInk);
            dl->AddRectFilled(ImVec2(W - 36 * s - w, y0), ImVec2(W - 36 * s - w + 3 * s, y0 + g_fUiS->FontSize + 12 * s), sc);
            T(g_fUiS, ImVec2(W - 36 * s - w + 15 * s, y0 + 6 * s), sc, st);
        }
    }

    // ---- Map Creator: your map from above, left (land, surfaces, pieces, the play area, the camera)
    if (v.app && !v.touring && (v.nMini || v.nEdge)) {
        const float mw = 330 * s, mx = 36 * s, my = barH + 70 * s, pad = 18 * s, mh = mw + g_fCaps->FontSize + 18 * s;
        Panel(ImVec2(mx, my), ImVec2(mx + mw, my + mh));
        Caps(ImVec2(mx + pad, my + pad - 4 * s), cGoldF, "your map", 3.5f);
        const ImVec2 a(mx + pad, my + pad + g_fCaps->FontSize + 8 * s), b(mx + mw - pad, my + mh - pad);
        dl->AddRectFilledMultiColor(a, b, Col(29, 74, 98), Col(23, 64, 88), Col(18, 52, 70), Col(23, 64, 88));
        float x0 = v.camXY[0], x1 = x0, y0 = v.camXY[1], y1 = y0;
        auto grow = [&](float x, float y, float r) { x0 = (std::min)(x0, x - r); x1 = (std::max)(x1, x + r); y0 = (std::min)(y0, y - r); y1 = (std::max)(y1, y + r); };
        for (int i = 0; i < v.nMini; ++i) grow(v.mini[i].x, v.mini[i].y, v.mini[i].r > 0 ? v.mini[i].r : 2);
        for (int i = 0; i < v.nEdge; ++i) grow(v.edge[i][0], v.edge[i][1], 0);
        const float span = (std::max)((std::max)(x1 - x0, y1 - y0) * 1.12f, 60.0f), cxw = (x0 + x1) / 2, cyw = (y0 + y1) / 2, k = (b.x - a.x) / span;
        auto P = [&](float x, float y) { return ImVec2((a.x + b.x) / 2 + (x - cxw) * k, (a.y + b.y) / 2 - (y - cyw) * k); };
        dl->PushClipRect(a, b, true);
        for (int i = 0; i < v.nMini; ++i) if (v.mini[i].r > 0) dl->AddCircleFilled(P(v.mini[i].x, v.mini[i].y), (std::max)(v.mini[i].r * k, 1.5f * s), v.mini[i].col | 0xB4000000u, 12);
        for (int i = 0; i < v.nMini; ++i) if (v.mini[i].r <= 0) dl->AddCircleFilled(P(v.mini[i].x, v.mini[i].y), 2.6f * s, v.mini[i].col | 0xFF000000u, 8);
        for (int i = 0; i + 1 < v.nEdge || (v.edgeClosed && i < v.nEdge && v.nEdge > 2); ++i) {
            const int n2 = (i + 1) % v.nEdge; dl->AddLine(P(v.edge[i][0], v.edge[i][1]), P(v.edge[n2][0], v.edge[n2][1]), Col(224, 106, 90, 220), 2.0f * s);
            if (i + 1 >= v.nEdge) break; }
        const ImVec2 c = P(v.camXY[0], v.camXY[1]); const float dx = v.camDir[0], dyv = -v.camDir[1], r = 11 * s;
        dl->AddTriangleFilled(ImVec2(c.x + dx * r, c.y + dyv * r), ImVec2(c.x - dx * r * 0.6f - dyv * r * 0.55f, c.y - dyv * r * 0.6f + dx * r * 0.55f),
                              ImVec2(c.x - dx * r * 0.6f + dyv * r * 0.55f, c.y - dyv * r * 0.6f - dx * r * 0.55f), cWhite);
        dl->PopClipRect();
        dl->AddRect(a, b, Col(239, 230, 210, 40), 0, 0, 1.0f * s);
        char sc[32]; sprintf_s(sc, "%.0f m across", span); T(g_fUiS, ImVec2(b.x - TW(g_fUiS, sc) - 8 * s, b.y - g_fUiS->FontSize - 6 * s), Col(239, 230, 210, 170), sc);
    }
    // ---- The "in hand" card, right
    if (!v.touring) {
        const float cw = 430 * s, cx = W - 36 * s - cw, cy = barH + 70 * s, pad = 24 * s;
        struct Chip { const char* k; char v[48]; bool hi; }; Chip chips[8]; int nc = 0;
        auto C = [&](const char* k, const char* val, bool hi) { if (nc < 8) { chips[nc].k = k; strcpy_s(chips[nc].v, val); chips[nc].hi = hi; ++nc; } };
        const char* label = nullptr; char name[96] = "", sub[128] = ""; ID3D11ShaderResourceView* pic = nullptr; int j = v.item - v.winFirst; char t[48];
        const char* qlines[12]; int nq = 0; const char* status = nullptr; ImU32 statusCol = cGreen;
        if (v.sel) {
            label = "selected"; Title(v.selName, name, sizeof name); strcpy_s(sub, "in the world  \xC2\xB7  A: move it here, B: done");
            char dn[16]; Lower(kDetailNames[v.selDetail < kDetails ? v.selDetail : 0], dn, sizeof dn); C("detail", dn, v.selDetail != 0);
        } else if (v.tab == kTabQuests) {
            label = "the map's quest"; strcpy_s(name, nq || v.nQuest ? "Your quest" : "No steps yet");
            for (int i = 0; i < v.nQuest && nq < 12; ++i) qlines[nq++] = v.quest[i];
            sprintf_s(sub, "reward at the end: %d reales", v.questReward);
        } else if (v.nItems && j >= 0 && j < kWin) {
            label = v.brushName[0] ? "brush" : "in hand";
            Title(v.items[j], name, sizeof name);
            char tn[24]; Title(kTabNames[v.tab], tn, sizeof tn);
            sprintf_s(sub, "%s  \xC2\xB7  %d of %d", tn, v.item + 1, v.nItems);
            int budget = 1; pic = Pic(v.ids[j], budget); auto th = g_thumbs.find(v.keys[j]); if (th != g_thumbs.end()) pic = th->second;
            if (!strcmp(v.items[j], "Delete tool")) {   // the Delete tool: what it is aimed at
                label = "delete tool"; pic = nullptr;
                if (v.hoverOk) { sprintf_s(sub, "aimed at: %.70s", v.hoverName[0] ? v.hoverName : "an object"); status = "A deletes it (red)  \xC2\xB7  B undoes"; statusCol = Col(235, 90, 80); }
                else { strcpy_s(sub, "aim at an object to light it up"); status = "nothing under the cursor"; statusCol = cMute; }
            }
            else if (v.brushName[0]) { sprintf_s(t, "%.1f m", v.brushR); C("size", t, false); sprintf_s(t, "%.0f\xC2\xB0", v.yawDeg); C("turn", t, false); }
            else if (v.tab == kTabWeather) {
                static const char* const WN[5] = { "sunny", "fair", "wet", "storm", "rain" };
                const int mins = (int)(v.hour * 60 + 0.5f), hh = mins / 60, mm = mins;
                sprintf_s(t, "%02d:%02d", hh % 24, mm % 60); C("time", t, false); C("clock", v.hold ? "held" : "running", v.hold);
                C("weather", v.weather >= 0 && v.weather < 5 ? WN[v.weather] : "default", v.weather >= 0);
            } else {
                sprintf_s(t, "%.0f\xC2\xB0", v.yawDeg); C("turn", t, false);
                sprintf_s(t, "%.2f m", v.lift); C("raise", t, v.lift > 0.005f || v.lift < -0.005f);
                char dn[16]; Lower(kDetailNames[v.detail < kDetails ? v.detail : 0], dn, sizeof dn); C("detail", dn, v.detail != 0);
                if (v.snap) sprintf_s(t, "%d m", v.snap); else strcpy_s(t, "off"); C("snap", t, v.snap != 0);
                if (v.live[j]) status = "loads live: shows now, no save needed";
                else { status = "a ghost for now: real after a save + reload"; statusCol = cMute; }
            }
        }
        if (label) {
            const float iw = cw - 2 * pad;
            const float nameH = g_fCinM->CalcTextSizeA(g_fCinM->FontSize, FLT_MAX, iw, name).y;
            const float picH = (pic || (j >= 0 && j < kWin && !v.sel && v.tab != kTabQuests)) ? 210 * s : 0;
            const float chipH = 50 * s, rowsC = (float)((nc + 1) / 2);
            const float qH = nq * 36 * s;
            const float h = (v.brushName[0] && !v.sel ? 22 * s : 0) + pad + g_fCaps->FontSize + 12 * s + nameH + 6 * s + g_fUiS->FontSize + 16 * s + (picH ? picH + 16 * s : 0) + qH + rowsC * (chipH + 8 * s) + (status ? g_fUiS->FontSize + 12 * s : 0) + pad;
            Panel(ImVec2(cx, cy), ImVec2(cx + cw, cy + h));
            float y = cy + pad;
            Caps(ImVec2(cx + pad, y), cGoldF, label, 3.5f); y += g_fCaps->FontSize + 12 * s;
            dl->AddText(g_fCinM, g_fCinM->FontSize, ImVec2(cx + pad, y), cText, name, nullptr, iw); y += nameH + 6 * s;
            T(g_fUiS, ImVec2(cx + pad, y), cMute, sub); y += g_fUiS->FontSize + 16 * s;
            if (picH) {
                const ImVec2 a(cx + pad, y), b(cx + cw - pad, y + picH);
                dl->AddRectFilledMultiColor(a, b, Col(40, 50, 56, 200), Col(40, 50, 56, 200), Col(18, 24, 30, 220), Col(18, 24, 30, 220));
                if (pic) { const float side = picH - 10 * s, mx = (a.x + b.x) / 2; dl->AddImage((ImTextureID)pic, ImVec2(mx - side / 2, a.y + 5 * s), ImVec2(mx + side / 2, a.y + 5 * s + side)); }
                else if (j >= 0 && j < kWin && !(v.tileCol[j] == 0 && LifeIcon(dl, ImVec2((a.x + b.x) / 2, (a.y + b.y) / 2), picH * 0.28f, v.items[j], v.tab, cGoldL))) {
                    if (v.tileCol[j]) dl->AddRectFilled(ImVec2(a.x + 40 * s, a.y + 40 * s), ImVec2(b.x - 40 * s, b.y - 40 * s), v.tileCol[j]);
                    else BigFit(ImVec2(a.x + 20 * s, a.y), ImVec2(b.x - 20 * s, b.y), v.items[j], cGoldL);
                }
                dl->AddRect(a, b, Col(239, 230, 210, 30), 0, 0, 1.0f * s);
                y += picH + 16 * s;
            }
            for (int i = 0; i < nq; ++i) {
                char ln[64]; Lower(qlines[i], ln, sizeof ln);
                dl->AddCircleFilled(ImVec2(cx + pad + 12 * s, y + 14 * s), 12 * s, Col(201, 168, 92, 60)); char nb[8]; sprintf_s(nb, "%d", i + 1);
                T(g_fUiS, ImVec2(cx + pad + 12 * s - TW(g_fUiS, nb) / 2, y + 14 * s - g_fUiS->FontSize / 2), cGoldL, nb);
                T(g_fUiS, ImVec2(cx + pad + 36 * s, y + 3 * s), cText, ln); y += 36 * s;
            }
            const float chw = (iw - 8 * s) / 2;
            for (int i = 0; i < nc; ++i) {
                const ImVec2 a(cx + pad + (i % 2) * (chw + 8 * s), y + (i / 2) * (chipH + 8 * s)), b(a.x + chw, a.y + chipH);
                dl->AddRectFilled(a, b, chips[i].hi ? Col(201, 168, 92, 40) : Col(239, 230, 210, 15));
                if (chips[i].hi) dl->AddRectFilled(a, ImVec2(a.x + 3 * s, b.y), cGoldF);
                T(g_fUiS, ImVec2(a.x + 14 * s, a.y + chipH / 2 - g_fUiS->FontSize / 2), cMute, chips[i].k);
                T(g_fUiB, ImVec2(b.x - 14 * s - TW(g_fUiB, chips[i].v), a.y + chipH / 2 - g_fUiB->FontSize / 2), chips[i].hi ? cGoldL : cText, chips[i].v);
            }
            y += rowsC * (chipH + 8 * s);
            if (v.brushName[0] && !v.sel) {   // brush size as a bar (1-60 m)
                const float f = (v.brushR - 1) / 59.0f, bw = iw;
                dl->AddRectFilled(ImVec2(cx + pad, y + 4 * s), ImVec2(cx + pad + bw, y + 10 * s), Col(239, 230, 210, 40));
                dl->AddRectFilled(ImVec2(cx + pad, y + 4 * s), ImVec2(cx + pad + bw * (f < 0.02f ? 0.02f : f > 1 ? 1 : f), y + 10 * s), cGoldF);
                y += 22 * s;
            }
            if (status) { dl->AddCircleFilled(ImVec2(cx + pad + 5 * s, y + 6 * s + g_fUiS->FontSize / 2), 4.5f * s, statusCol); T(g_fUiS, ImVec2(cx + pad + 18 * s, y + 6 * s), statusCol, status); }
        }
    }
    // the buttons: picture then words, in one row (two if they do not fit); worked out first, the dock grows for two
        struct Hint { const char* g[3]; int ng; char t[48]; float w; } hs[kLegend + 1]; int nh = 0;
        for (int i = 0; i < v.nLegend && nh < kLegend; ++i) {
            Hint& h = hs[nh]; h.ng = 0; h.g[h.ng++] = v.legend[i].g;
            const char* tx = v.legend[i].t; static char extra[kLegend][2][8];
            if (tx[0] == '+' && tx[1] == ' ') {
                const char* c = strchr(tx, ':'); char tok[24] = ""; if (c && c - tx - 2 < 23) { memcpy(tok, tx + 2, c - tx - 2); tok[c - tx - 2] = 0; }
                if (!strcmp(tok, "X/Y")) { strcpy_s(extra[nh][0], "X"); strcpy_s(extra[nh][1], "Y"); h.g[h.ng++] = extra[nh][0]; h.g[h.ng++] = extra[nh][1]; }
                else if (!strcmp(tok, "triggers")) { strcpy_s(extra[nh][0], "LT"); strcpy_s(extra[nh][1], "RT"); h.g[h.ng++] = extra[nh][0]; h.g[h.ng++] = extra[nh][1]; }
                else if (tok[0] && strlen(tok) < 8) { strcpy_s(extra[nh][0], tok); h.g[h.ng++] = extra[nh][0]; }
                if (c) tx = c + 1; while (*tx == ' ') ++tx;
            }
            Title(tx, h.t, sizeof h.t); if (char* c = strstr(h.t, "old:")) { memmove(c + 3, c + 4, strlen(c + 4) + 1); }
            h.w = TW(g_fUi, h.t) + 10 * s; for (int q = 0; q < h.ng; ++q) h.w += 38 * s;
            ++nh;
        }
        const float gy = H - 34 * s, gh = 32 * s, sp = 34 * s;
        float total = 0; for (int i = 0; i < nh; ++i) total += hs[i].w + sp;
        int split = nh; if (total > W - 72 * s) { float acc = 0; for (int i = 0; i < nh; ++i) { acc += hs[i].w + sp; if (acc > (W - 72 * s) * 0.55f) { split = i; break; } } }
    // ---- The dock, bottom: heading, the library strip with pictures (the chosen one gold-framed and lifted), the buttons.
    const float dockH = (split < nh ? 276 : 236) * s, dy = H - dockH;
    dl->AddRectFilledMultiColor(ImVec2(0, dy - 30 * s), ImVec2(W, dy), Col(8, 12, 16, 0), Col(8, 12, 16, 0), Col(8, 12, 16, 120), Col(8, 12, 16, 120));
    dl->AddRectFilled(ImVec2(0, dy), ImVec2(W, H), Col(8, 12, 16, 228));
    dl->AddLine(ImVec2(0, dy), ImVec2(W, dy), cGoldR, 1.5f * s);
    {
        float x = 36 * s; const float hy = dy + 16 * s;
        char tn[24]; Title(kTabNames[v.tab], tn, sizeof tn);
        x += Caps(ImVec2(x, hy + 2 * s), cGoldF, tn, 3.5f) + 14 * s;
        char b[160];
        if (v.touring) sprintf_s(b, "taking a picture of each piece  \xC2\xB7  any button skips");
        else if (v.nItems) sprintf_s(b, "%d of %d", v.item + 1, v.nItems); else b[0] = 0;
        T(g_fUiS, ImVec2(x, hy), cSoft, b); x += TW(g_fUiS, b) + 28 * s;
        if (!v.touring && v.nItems > 8) T(g_fUiS, ImVec2(x, hy), cMute, "up / down: browse   \xC2\xB7   LB + RS: search");
    }
    const float tileW = 186 * s, tileH = 118 * s, gap = 14 * s, ty0 = dy + 54 * s;
    if (!v.nItems) {
        T(g_fUi, ImVec2(36 * s, ty0 + tileH / 2 - g_fUi->FontSize / 2), cMute, v.tab == kTabObjects || v.tab == kTabPlants ? "Nothing loaded near the camera yet: fly closer to an island" : "Nothing in this tab for this map");
    } else {
        const int per = (int)((W - 72 * s + gap) / (tileW + gap));
        int first = v.item - per / 2; if (first + per > v.nItems) first = v.nItems - per; if (first < 0) first = 0;
        Ease(animFirst, (float)first); Ease(animSel, (float)v.item);
        int budget = 2;
        dl->PushClipRect(ImVec2(0, dy), ImVec2(W, H), true);
        for (int i = (int)floorf(animFirst) - 1; i <= (int)ceilf(animFirst) + per; ++i) {
            const int jj = i - v.winFirst; if (i < 0 || i >= v.nItems || jj < 0 || jj >= kWin) continue;
            const float x = 36 * s + (i - animFirst) * (tileW + gap);
            if (x > W || x + tileW < 0) continue;
            const ImVec2 a(x, ty0), b(x + tileW, ty0 + tileH);
            auto th = g_thumbs.find(v.keys[jj]);
            ID3D11ShaderResourceView* pic = th != g_thumbs.end() ? th->second : Pic(v.ids[jj], budget);
            dl->AddRectFilledMultiColor(a, b, Col(44, 54, 58, 255), Col(44, 54, 58, 255), Col(22, 28, 34, 255), Col(22, 28, 34, 255));
            if (pic) { const float side = tileH - 8 * s, mx = (a.x + b.x) / 2; dl->AddImage((ImTextureID)pic, ImVec2(mx - side / 2, a.y + 2 * s), ImVec2(mx + side / 2, a.y + 2 * s + side)); }
            else if (v.tileCol[jj]) dl->AddRectFilled(ImVec2(a.x + 30 * s, a.y + 18 * s), ImVec2(b.x - 30 * s, b.y - 40 * s), v.tileCol[jj]);
            else if (!LifeIcon(dl, ImVec2((a.x + b.x) / 2, a.y + 44 * s), 30 * s, v.items[jj], v.tab, cGoldL)) {
                BigFit(ImVec2(a.x + 4 * s, a.y + 4 * s), ImVec2(b.x - 4 * s, b.y - 40 * s), v.items[jj], Col(227, 194, 122, 190));
            }
            dl->AddRectFilledMultiColor(ImVec2(a.x, b.y - 44 * s), b, Col(8, 12, 16, 0), Col(8, 12, 16, 0), Col(8, 12, 16, 235), Col(8, 12, 16, 235));
            char nm[64]; Title(v.items[jj], nm, sizeof nm);
            dl->PushClipRect(a, b, true); T(g_fUiS, ImVec2(a.x + 9 * s, b.y - g_fUiS->FontSize - 7 * s), cText, nm); dl->PopClipRect();
            if (v.live[jj]) dl->AddCircleFilled(ImVec2(b.x - 12 * s, a.y + 12 * s), 5 * s, cGreen);
            dl->AddRect(a, b, Col(239, 230, 210, 50), 0, 0, 1.0f * s);
        }
        // the chosen tile's frame glides to it
        const float sx = 36 * s + (animSel - animFirst) * (tileW + gap);
        const float pulse = 0.75f + 0.25f * sinf(tick * 4.0f);
        dl->AddRect(ImVec2(sx - 2 * s, ty0 - 2 * s), ImVec2(sx + tileW + 2 * s, ty0 + tileH + 2 * s), Col(227, 194, 122, (int)(255 * pulse)), 0, 0, 3.0f * s);
        dl->PopClipRect();
    }
    {
        float x = 36 * s, y = split < nh ? gy - 40 * s : gy;
        for (int i = 0; i < nh; ++i) {
            if (i == split) { x = 36 * s; y = gy; }
            for (int q = 0; q < hs[i].ng; ++q) x += GlyphImg(hs[i].g[q], x, y, gh) + 4 * s;
            T(g_fUi, ImVec2(x + 6 * s, y - g_fUi->FontSize * 0.52f), cSoft, hs[i].t); x += TW(g_fUi, hs[i].t) + 6 * s + sp;
        }
    }
    // Holding LS: a ring filling up.
    if (v.saveHold > 0.05f) {
        const ImVec2 hc(W / 2, H / 2 + 60 * s); const float r = 20 * s, f = v.saveHold > 1 ? 1 : v.saveHold;
        dl->PathArcTo(hc, r, -1.5708f, -1.5708f + 6.2832f * f, 32); dl->PathStroke(cGoldL, 0, 4 * s);
        const char* t = "saving..."; T(g_fUiS, ImVec2(hc.x - TW(g_fUiS, t) / 2, hc.y + r + 6 * s), cGoldL, t);
    }
    }   // not the Library
    // Search: a banner with what is typed and how much is found.
    if (v.searching && !v.libOpen) {
        ImGui::PushFont(g_fUi);
        char t[160]; if (!v.query[0]) sprintf_s(t, "search  \\  type a word on the keyboard_");
        else if (!v.nHits) sprintf_s(t, "search:  %s_     nothing found", v.query);
        else sprintf_s(t, "search:  %s_     %d of %d   (up / down: next)", v.query, v.hitAt + 1, v.nHits);
        const ImVec2 ts = ImGui::CalcTextSize(t); const float y = 230 * s;
        dl->AddRectFilled(ImVec2(W / 2 - ts.x / 2 - 30 * s, y - 12 * s), ImVec2(W / 2 + ts.x / 2 + 30 * s, y + ts.y + 12 * s), Col(8, 12, 16, 220));
        dl->AddLine(ImVec2(W / 2 - ts.x / 2 - 30 * s, y - 12 * s), ImVec2(W / 2 + ts.x / 2 + 30 * s, y - 12 * s), gold, 1.5f * s);
        dl->AddLine(ImVec2(W / 2 - ts.x / 2 - 30 * s, y + ts.y + 12 * s), ImVec2(W / 2 + ts.x / 2 + 30 * s, y + ts.y + 12 * s), gold, 1.5f * s);
        dl->AddText(ImVec2(W / 2 - ts.x / 2, y), gold, t);
        ImGui::PopFont();
    }
    // Typing the map's name: a banner.
    if (v.naming) {
        ImGui::PushFont(g_fUi);
        const char* t = "typing the map name  \\  press enter (or A) when done";
        const ImVec2 ts = ImGui::CalcTextSize(t); const float y = 230 * s;
        dl->AddRectFilled(ImVec2(W / 2 - ts.x / 2 - 30 * s, y - 12 * s), ImVec2(W / 2 + ts.x / 2 + 30 * s, y + ts.y + 12 * s), Col(8, 12, 16, 220));
        dl->AddLine(ImVec2(W / 2 - ts.x / 2 - 30 * s, y - 12 * s), ImVec2(W / 2 + ts.x / 2 + 30 * s, y - 12 * s), gold, 1.5f * s);
        dl->AddLine(ImVec2(W / 2 - ts.x / 2 - 30 * s, y + ts.y + 12 * s), ImVec2(W / 2 + ts.x / 2 + 30 * s, y + ts.y + 12 * s), gold, 1.5f * s);
        dl->AddText(ImVec2(W / 2 - ts.x / 2, y), gold, t);
        ImGui::PopFont();
    }
    // The last action's line, top middle, fading out after 2.5 s.
    if (v.toast[0] && v.toastAge < 3000) {
        const float a = v.toastAge < 2500 ? 1.0f : 1.0f - (v.toastAge - 2500) / 500.0f;
        ImGui::PushFont(g_fUi);
        const ImVec2 ts = ImGui::CalcTextSize(v.toast); const float y = (v.naming || v.searching) ? 290 * s : 230 * s;
        dl->AddRectFilled(ImVec2(W / 2 - ts.x / 2 - 24 * s, y - 10 * s), ImVec2(W / 2 + ts.x / 2 + 24 * s, y + ts.y + 10 * s), Col(10, 10, 10, (int)(190 * a)));
        dl->AddLine(ImVec2(W / 2 - ts.x / 2 - 24 * s, y + ts.y + 10 * s), ImVec2(W / 2 + ts.x / 2 + 24 * s, y + ts.y + 10 * s), v.toastBad ? Col(230, 90, 70, (int)(255 * a)) : Col(201, 168, 92, (int)(255 * a)), 2 * s);
        dl->AddText(ImVec2(W / 2 - ts.x / 2, y), v.toastBad ? Col(240, 140, 120, (int)(255 * a)) : Col(235, 235, 230, (int)(255 * a)), v.toast);
        ImGui::PopFont();
    }
}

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
static bool LpApply(LpSquare& q, int sx, int sy, const LpDab& d) {
    int layer = -1;
    for (int k = 0; k < 4; ++k) if ((q.over[k] >= 0 ? q.over[k] : q.kinds[k]) == d.kind) { layer = k; break; }
    if (layer < 0) {   // the square lacks it: the layer used least takes it, if the game has shown that material somewhere
        AcquireSRWLockShared(&g_lpKL); const bool seen = g_lpKindSrv[0].count(d.kind) && g_lpKindSrv[1].count(d.kind) && g_lpKindSrv[2].count(d.kind); ReleaseSRWLockShared(&g_lpKL);
        if (!seen) { ++g_lpMissing; q.waiting.push_back(d); return false; }   // tried again once the game has drawn that material
        double tot[4] = {}; for (size_t i = 0; i < q.w.size(); i += 4) for (int k = 0; k < 4; ++k) tot[k] += q.w[i + k];
        // the least used layer; one painted here already counts as much more used (its fresh patch would turn into this material),
        // but never more than ground that covers much of the square (seen 2026-12-19: a whole grass mound turned to sand)
        double all = 0; for (double t : tot) all += t;
        auto score = [&](int k) { return q.painted[k] ? tot[k] * 4 + all * 0.03 : tot[k]; };
        layer = 0; for (int k = 1; k < 4; ++k) if (score(k) < score(layer)) layer = k;
        int keep = layer == 0 ? 1 : 0; for (int k = 0; k < 4; ++k) if (k != layer && tot[k] > tot[keep]) keep = k;
        for (size_t i = 0; i < q.w.size(); i += 4) { q.w[i + layer] = 0;   // where only the old material was, the square's main one (not the new one)
            if (q.w[i] + q.w[i + 1] + q.w[i + 2] + q.w[i + 3] < 1) q.w[i + keep] = 255; }
        if (g_lpCountGave && (q.painted[layer] || q.over[layer] >= 0)) ++g_lpGaveWay;   // an earlier painted material of this square changes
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
    return true;
    q.dirty = true;
}
static void LpFrame() {   // on the presenting thread: the dabs since last frame
    if (!g_lpOn || !g_dev || !g_ctx) return;
    { static DWORD at; if (GetTickCount() - at > 1000) { at = GetTickCount(); AcquireSRWLockShared(&g_lpL); const size_t n = g_lpVB.size(); const bool in = g_lpVB.count(g_lpLastVB) != 0; ReleaseSRWLockShared(&g_lpL);
        void** vt = *(void***)g_ctx;
        DetourDraws(vt);   // d3d11 itself swaps this table now and then: its draw functions get the hook at their start
        (void)n; (void)in; } }
    std::vector<LpDab> ds; AcquireSRWLockExclusive(&g_lpL); const bool reset = InterlockedExchange(&g_lpReset, 0) != 0; ds.swap(g_lpDabs); ReleaseSRWLockExclusive(&g_lpL);
    static DWORD resetAt; if (reset) resetAt = GetTickCount(); g_lpReplaying = GetTickCount() - resetAt < 500;   // the dabs right after an undo are its replay
    if (reset) { g_lpKeep.clear(); for (auto& q : g_lpSq) { q.pending.clear(); q.waiting.clear(); if (q.tex) InterlockedExchange(&q.needFill, 1); } }   // undo: the game's picture and the dabs left; a layer given another material keeps it, so the rest looks as before   // undo: back to the game's picture, then what is left is painted again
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
