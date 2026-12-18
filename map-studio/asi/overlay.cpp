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
#include "third_party/imgui/imgui.h"
#include "third_party/imgui/backends/imgui_impl_dx11.h"
#pragma comment(lib, "d3d11.lib")

void OverlayLog(const char* fmt, ...);

namespace {
using PresentFn = HRESULT(STDMETHODCALLTYPE*)(IDXGISwapChain*, UINT, UINT);
PresentFn g_prevPresent;
bool g_ready, g_failed;
ID3D11Device* g_dev; ID3D11DeviceContext* g_ctx; ID3D11RenderTargetView* g_rtv; IDXGISwapChain* g_sc;
UINT g_bw, g_bh;
std::unordered_map<int, ID3D11ShaderResourceView*> g_thumbs;   // library key -> picture taken in the game
std::unordered_map<unsigned long long, ID3D11ShaderResourceView*> g_pics;   // catalog id -> MapCreator\pics picture (null: none)
char g_picDir[MAX_PATH];
IWICImagingFactory* g_wic;
// One picture from disk (PNG, any size) as a texture; at most two a frame so scrolling stays smooth.
ID3D11ShaderResourceView* Pic(unsigned long long id, int& budget) {
    auto it = g_pics.find(id); if (it != g_pics.end()) return it->second;
    if (!id || !g_picDir[0] || budget <= 0) return nullptr;
    --budget; g_pics[id] = nullptr;
    if (!g_wic) { CoInitializeEx(nullptr, COINIT_MULTITHREADED); if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&g_wic)))) return nullptr; }
    wchar_t path[MAX_PATH]; swprintf_s(path, L"%S%llX.png", g_picDir, id);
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
        }
        free(px);
    }
    if (cv) cv->Release(); if (fr) fr->Release(); if (dec) dec->Release();
    g_pics[id] = srv; return srv;
}
ImFont *g_fTitle, *g_fBody, *g_fSmall, *g_fGlyph;

const char* const kTabNames[kTabs] = { "TERRAIN", "PAINT", "CAVES", "PLANTS", "OBJECTS", "PEOPLE", "SHIPS", "QUESTS", "WEATHER" };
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
    g_fBody = io.Fonts->AddFontFromFileTTF(segoe, 22.0f * s);
    g_fTitle = io.Fonts->AddFontFromFileTTF(georgia, 34.0f * s);
    g_fSmall = io.Fonts->AddFontFromFileTTF(segoe, 17.0f * s);
    g_fGlyph = io.Fonts->AddFontFromFileTTF(segoeb, 17.0f * s);
    if (!g_fBody || !g_fTitle || !g_fSmall || !g_fGlyph) { OverlayLog("overlay: a font is missing"); return false; }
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
        size_t k = 0; for (const char* q = c + 2; *q && k + 1 < n && k < 16; ++q) out[k++] = (char)toupper((unsigned char)*q); out[k] = 0;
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

    // ---- AC4 look (2026-12-18 rework): the pause menu's frames - dark teal panels, a thin gold border, lowercase words,
    // the chosen row a gold bar - and its hint line ("(B) resume simulation \ simulation paused") along the bottom.
    const ImU32 ink = Col(10, 20, 26, 205), ink2 = Col(16, 30, 38, 215), frame = Col(201, 168, 92, 200), soft = Col(214, 208, 190);
    auto Lower = [](const char* in, char* out, size_t n) { size_t i = 0; for (; in[i] && i + 1 < n; ++i) out[i] = (char)tolower((unsigned char)in[i]); out[i] = 0; };
    auto Panel = [&](ImVec2 a, ImVec2 b) {
        dl->AddRectFilledMultiColor(a, b, ink2, ink2, ink, ink);
        dl->AddRect(a, b, frame, 0, 0, 1.2f * s);
    };
    auto GoldBar = [&](ImVec2 a, ImVec2 b) {
        dl->AddRectFilledMultiColor(a, b, Col(150, 124, 66, 235), Col(70, 58, 30, 225), Col(70, 58, 30, 225), Col(150, 124, 66, 235));
        dl->AddRect(a, b, Col(235, 205, 130, 255), 0, 0, 1.5f * s);
    };
    auto Section = [&](ImVec2 c, const char* t) {   // "- side activities -": a small gold heading with a dash each side
        ImGui::PushFont(g_fSmall); const ImVec2 ts = ImGui::CalcTextSize(t);
        dl->AddText(ImVec2(c.x - ts.x / 2, c.y), gold, t);
        dl->AddLine(ImVec2(c.x - ts.x / 2 - 22 * s, c.y + ts.y / 2 + 1), ImVec2(c.x - ts.x / 2 - 6 * s, c.y + ts.y / 2 + 1), gold, 1.2f * s);
        dl->AddLine(ImVec2(c.x + ts.x / 2 + 6 * s, c.y + ts.y / 2 + 1), ImVec2(c.x + ts.x / 2 + 22 * s, c.y + ts.y / 2 + 1), gold, 1.2f * s);
        ImGui::PopFont();
    };
    // Header: the app's name, the map's budget as the rule under it, then the save state.
    dl->AddRectFilledMultiColor(ImVec2(0, 0), ImVec2(1000 * s, 150 * s), Col(6, 12, 16, 185), Col(6, 12, 16, 0), Col(6, 12, 16, 0), Col(6, 12, 16, 120));
    ImGui::PushFont(g_fTitle);
    dl->AddText(ImVec2(60 * s, 34 * s), white, v.app ? "map creator" : "map editor");
    const float titleW = ImGui::CalcTextSize("map creator").x;
    ImGui::PopFont();
    ImGui::PushFont(g_fSmall);
    SText(ImVec2(60 * s + titleW + 24 * s, 50 * s), soft, v.app ? "your own map" : "the world Edward is in");
    {
        const float f = v.placed <= 0 ? 0.0f : v.placed >= 4096 ? 1.0f : v.placed / 4096.0f, x0 = 60 * s, x1 = 480 * s;
        dl->AddRectFilled(ImVec2(x0, 86 * s), ImVec2(x1, 89 * s), Col(220, 220, 220, 55));
        const ImU32 fc = f > 0.9f ? Col(220, 80, 60, 255) : f > 0.75f ? Col(235, 160, 60, 255) : gold;
        if (f > 0) dl->AddRectFilled(ImVec2(x0, 86 * s), ImVec2((std::max)(x0 + (x1 - x0) * f, x0 + 2 * s), 89 * s), fc);
        if (v.changes) sprintf_s(buf, "%d of 4096 pieces   \\   %d change%s to the map's own objects", v.placed, v.changes, v.changes == 1 ? "" : "s");
        else sprintf_s(buf, "%d of 4096 pieces", v.placed);
        SText(ImVec2(x0, 96 * s), soft, buf);
        const char* st = nullptr; ImU32 sc = gold;
        if (v.saveState == 1) st = "saving the map...";
        else if (v.saveState == 3) { sprintf_s(buf, "saving failed: %s", v.saveWhy[0] ? v.saveWhy : "see build.log"); st = buf; sc = red; }
        else if (v.unsaved) { st = "unsaved changes  \\  hold LS to save"; sc = dim; }
        else if (v.saveState == 2) st = "map saved  \\  it loads the next time the game starts";
        if (st) SText(ImVec2(x0, 118 * s), sc, st);
    }
    ImGui::PopFont();
    if (v.sel) {
        ImGui::PushFont(g_fBody);
        char ln[64]; Lower(v.selName, ln, sizeof ln);
        sprintf_s(buf, "selected:  %s   (detail %s)", ln, kDetailNames[v.selDetail < kDetails ? v.selDetail : 0]);
        const ImVec2 ts = ImGui::CalcTextSize(buf);
        const ImVec2 a(W / 2 - ts.x / 2 - 26 * s, 150 * s), b(W / 2 + ts.x / 2 + 26 * s, 150 * s + ts.y + 16 * s);
        GoldBar(a, b); dl->AddText(ImVec2(a.x + 26 * s, a.y + 8 * s), white, buf);
        ImGui::PopFont();
    }

    // Tools down the left, as the pause menu's list: lowercase rows, the chosen one a gold bar. The Map Editor works on a
    // world that is not its own, so it has no ground tools (terrain, paint, caves).
    const int firstTab = v.app ? 0 : kTabPlants, nShown = kTabs - firstTab;
    const float tx = 60 * s, ty = 170 * s, th = 46 * s, tw = 300 * s;
    Panel(ImVec2(tx, ty), ImVec2(tx + tw, ty + 54 * s + th * nShown + 70 * s));
    Section(ImVec2(tx + tw / 2, ty + 14 * s), "tools");
    ImGui::PushFont(g_fBody);
    for (int i = firstTab; i < kTabs; ++i) {
        const float y = ty + 44 * s + th * (i - firstTab);
        const bool on = i == v.tab;
        char ln[24]; Lower(kTabNames[i], ln, sizeof ln);
        if (on) { GoldBar(ImVec2(tx - 6 * s, y), ImVec2(tx + tw + 6 * s, y + th)); }
        dl->AddText(ImVec2(tx + 30 * s, y + (th - ImGui::GetTextLineHeight()) / 2), on ? white : soft, ln);
    }
    ImGui::PopFont();
    ImGui::PushFont(g_fSmall);
    {
        const float hy = ty + 44 * s + th * nShown + 22 * s;
        Glyph(dl, ImVec2(tx + 30 * s, hy + 8 * s), 12 * s, "+", white);
        dl->AddText(ImVec2(tx + 50 * s, hy), soft, "tool");
        dl->AddText(ImVec2(tx + 110 * s, hy), dim, "\\   fly  L   \\   look  R");
    }
    ImGui::PopFont();

    // Right: what is in hand (the chosen piece, brush or setting) - or the map's quest on the Quests tab.
    if (!v.touring) {
        const float pw = 420 * s, px = W - pw - 60 * s, py = 170 * s;
        if (v.tab == kTabQuests) {
            const float lh = 30 * s; const int rows = v.nQuest ? v.nQuest : 1;
            Panel(ImVec2(px, py), ImVec2(px + pw, py + 96 * s + rows * lh));
            Section(ImVec2(px + pw / 2, py + 14 * s), "the map's quest");
            ImGui::PushFont(g_fSmall);
            if (!v.nQuest) dl->AddText(ImVec2(px + 24 * s, py + 50 * s), dim, "no steps yet  \\  pick a goal below and press A");
            for (int i = 0; i < v.nQuest; ++i) { char ln[64]; Lower(v.quest[i], ln, sizeof ln); dl->AddText(ImVec2(px + 24 * s, py + 50 * s + i * lh), white, ln); }
            sprintf_s(buf, "reward at the end: %d reales", v.questReward);
            dl->AddText(ImVec2(px + 24 * s, py + 58 * s + rows * lh), gold, buf);
            ImGui::PopFont();
        } else if (v.nItems) {
            const int j = v.item - v.winFirst;
            const float ph = 180 * s;
            float y = py + 44 * s;
            int budget = 1; ID3D11ShaderResourceView* pic = (j >= 0 && j < kWin) ? Pic(v.ids[j], budget) : nullptr;
            auto th2 = (j >= 0 && j < kWin) ? g_thumbs.find(v.keys[j]) : g_thumbs.end(); if (th2 != g_thumbs.end()) pic = th2->second;
            const float rowsH = 4 * 28 * s + 20 * s;
            Panel(ImVec2(px, py), ImVec2(px + pw, py + 44 * s + (pic ? ph + 12 * s : 0) + 70 * s + rowsH));
            Section(ImVec2(px + pw / 2, py + 14 * s), "in hand");
            if (pic) { dl->AddRectFilled(ImVec2(px + 20 * s, y), ImVec2(px + pw - 20 * s, y + ph), Col(0, 0, 0, 90)); dl->AddImage((ImTextureID)pic, ImVec2(px + pw / 2 - ph / 2, y), ImVec2(px + pw / 2 + ph / 2, y + ph)); y += ph + 12 * s; }
            ImGui::PushFont(g_fBody);
            if (j >= 0 && j < kWin) { char ln[64]; Lower(v.items[j], ln, sizeof ln); dl->AddText(g_fBody, g_fBody->FontSize, ImVec2(px + 24 * s, y), white, ln, nullptr, pw - 48 * s); }
            ImGui::PopFont();
            y += 70 * s;
            ImGui::PushFont(g_fSmall);
            auto Row = [&](const char* k, const char* val, bool hi) { dl->AddText(ImVec2(px + 24 * s, y), dim, k); const ImVec2 ts = ImGui::CalcTextSize(val); dl->AddText(ImVec2(px + pw - 24 * s - ts.x, y), hi ? gold : white, val); dl->AddLine(ImVec2(px + 24 * s, y + 24 * s), ImVec2(px + pw - 24 * s, y + 24 * s), Col(255, 255, 255, 22)); y += 28 * s; };
            char t[48];
            if (v.brushName[0]) { sprintf_s(t, "%.1f m", v.brushR); Row("size  (RB + triggers)", t, false); sprintf_s(t, "%.0f\xC2\xB0", v.yawDeg); Row("turn", t, false); }
            else if (v.tab == kTabWeather) {
                static const char* const WN[5] = { "sunny", "fair", "wet", "storm", "rain" };
                const int hh = (int)v.hour, mm = (int)((v.hour - hh) * 60 + 0.5f);
                sprintf_s(t, "%02d:%02d", hh % 24, mm % 60); Row("time", t, false); Row("clock", v.hold ? "held" : "running", v.hold);
                Row("weather", v.weather >= 0 && v.weather < 5 ? WN[v.weather] : "the game's", v.weather >= 0);
            } else {
                Row("detail  (RS)", kDetailNames[v.detail < kDetails ? v.detail : 0], v.detail != 0);
                sprintf_s(t, "%.0f\xC2\xB0", v.yawDeg); Row("turn  (X / Y)", t, false);
                sprintf_s(t, "%.2f m", v.lift); Row("raise  (RB + triggers)", t, v.lift > 0.005f || v.lift < -0.005f);
                if (v.snap) sprintf_s(t, "%d m", v.snap); else strcpy_s(t, "off"); Row("snap  (RB + X)", t, v.snap != 0);
            }
            ImGui::PopFont();
        }
    }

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
    ImGui::PushFont(g_fSmall);
    for (int i = 0; i < v.nMarks; ++i) {
        const Mark& m = v.marks[i];
        const ImVec2 p(W / 2 + m.nx * H / 2, H / 2 - m.ny * H / 2);
        if (p.x < 0 || p.x > W || p.y < 0 || p.y > H) continue;
        const float r = 9 * s;
        dl->AddTriangleFilled(ImVec2(p.x, p.y), ImVec2(p.x - r, p.y - 2 * r), ImVec2(p.x + r, p.y - 2 * r), gold);
        dl->AddTriangle(ImVec2(p.x, p.y), ImVec2(p.x - r, p.y - 2 * r), ImVec2(p.x + r, p.y - 2 * r), Col(20, 20, 20, 220), 1.5f * s);
        char b[80]; sprintf_s(b, "%s  %.0f m", m.label, m.dist);
        const ImVec2 ts = ImGui::CalcTextSize(b);
        dl->AddRectFilled(ImVec2(p.x - ts.x / 2 - 6 * s, p.y - 2 * r - ts.y - 8 * s), ImVec2(p.x + ts.x / 2 + 6 * s, p.y - 2 * r - 4 * s), Col(10, 10, 10, 170), 3 * s);
        dl->AddText(ImVec2(p.x - ts.x / 2, p.y - 2 * r - ts.y - 6 * s), white, b);
    }
    ImGui::PopFont();

    // The library strip along the bottom, framed like the pause menu: a heading, then one card per piece.
    const float sy = H - 236 * s, sh = 150 * s;
    dl->AddRectFilledMultiColor(ImVec2(0, sy - 60 * s), ImVec2(W, H), Col(8, 16, 20, 150), Col(8, 16, 20, 150), Col(6, 12, 16, 235), Col(6, 12, 16, 235));
    dl->AddLine(ImVec2(60 * s, sy - 60 * s), ImVec2(W - 60 * s, sy - 60 * s), frame, 1.2f * s);
    ImGui::PushFont(g_fBody);
    { char ln[24]; Lower(kTabNames[v.tab], ln, sizeof ln);
      if (v.touring) sprintf_s(buf, "%s   \\   %d piece%s   (taking pictures, any button skips)", ln, v.nItems, v.nItems == 1 ? "" : "s");
      else sprintf_s(buf, "%s   \\   %d of %d", ln, v.nItems ? v.item + 1 : 0, v.nItems); }
    dl->AddText(ImVec2(60 * s, sy - 46 * s), gold, buf);
    float hx = 60 * s + ImGui::CalcTextSize(buf).x + 30 * s;
    ImGui::PopFont();
    ImGui::PushFont(g_fSmall);
    if (!v.touring && v.nItems > 8) dl->AddText(ImVec2(hx, sy - 42 * s), dim, "hold left / right to scroll   \\   RB + left / right: next letter   \\   type on the keyboard to search");
    (void)hx;
    ImGui::PopFont();
    if (!v.nItems) {
        ImGui::PushFont(g_fBody);
        dl->AddText(ImVec2(60 * s, sy + 50 * s), dim, v.tab == kTabObjects || v.tab == kTabPlants ? "Nothing loaded near the camera" : "Nothing in this tab for this map");
        ImGui::PopFont();
    } else {
        const float tile = 230 * s, gap = 16 * s;
        const int per = (int)((W - 120 * s) / (tile + gap));
        const int first = v.item - per / 2 < 0 ? 0 : (v.item - per / 2 + per > v.nItems ? (v.nItems - per > 0 ? v.nItems - per : 0) : v.item - per / 2);
        int budget = 2;
        for (int k = 0; k < per && first + k < v.nItems; ++k) {
            const int i = first + k, j = i - v.winFirst; const bool sel = i == v.item;
            if (j < 0 || j >= kWin) continue;
            const ImVec2 a(60 * s + k * (tile + gap), sy), b(a.x + tile, sy + sh);
            if (sel) dl->AddRectFilledMultiColor(a, b, Col(110, 92, 52, 235), Col(110, 92, 52, 235), Col(40, 36, 24, 235), Col(40, 36, 24, 235));
            else dl->AddRectFilledMultiColor(a, b, Col(22, 38, 46, 215), Col(22, 38, 46, 215), Col(10, 20, 26, 215), Col(10, 20, 26, 215));
            auto th = g_thumbs.find(v.keys[j]);
            ID3D11ShaderResourceView* pic = th != g_thumbs.end() ? th->second : Pic(v.ids[j], budget);
            const float nameH = 44 * s;
            if (pic) {
                const float ph = sh - nameH - 4 * s, pw = ph;   // square picture, centred above the name
                const ImVec2 pa(a.x + (tile - pw) / 2, a.y + 6 * s);
                dl->AddImage((ImTextureID)pic, pa, ImVec2(pa.x + pw, pa.y + ph));
            } else {
                // No picture: a colour swatch (surfaces) and the item's big word.
                float wy = a.y + 30 * s;
                const float ir = (sh - nameH) * 0.3f;
                if (!v.tileCol[j] && LifeIcon(dl, ImVec2(a.x + tile / 2, a.y + (sh - nameH) * 0.52f), ir, v.items[j], v.tab, sel ? gold : Col(170, 168, 158))) goto named;
                if (v.tileCol[j]) { dl->AddRectFilled(ImVec2(a.x + 14 * s, a.y + 12 * s), ImVec2(b.x - 14 * s, a.y + 54 * s), v.tileCol[j], 3 * s); wy = a.y + 62 * s; }
                char big[24]; BigWord(v.items[j], big, sizeof big);
                ImGui::PushFont(v.tileCol[j] || strlen(big) > 10 ? g_fBody : g_fTitle);
                const ImVec2 is = ImGui::CalcTextSize(big);
                dl->AddText(ImVec2(a.x + (tile - is.x) / 2, wy), sel ? gold : Col(130, 130, 120), big);
                ImGui::PopFont();
            }
            named:
            // the name: up to two lines, cut with "..." when longer
            ImGui::PushFont(g_fSmall);
            const float wrap = tile - 20 * s, lh = ImGui::GetTextLineHeight();
            const char* name = v.items[j]; char cut[80]; strcpy_s(cut, name);
            while (strlen(cut) > 3 && ImGui::CalcTextSize(cut, nullptr, false, wrap).y > 2 * lh + 1) { size_t n = strlen(cut); cut[n - 4] = 0; strcat_s(cut, "..."); if (n - 1 <= 3) break; }
            const float tyy = ImGui::CalcTextSize(cut, nullptr, false, wrap).y > lh + 1 ? b.y - 2 * lh - 6 * s : b.y - lh - 8 * s;
            dl->AddText(g_fSmall, g_fSmall->FontSize, ImVec2(a.x + 10 * s, tyy), sel ? white : dim, cut, nullptr, wrap);
            ImGui::PopFont();
            dl->AddRect(a, b, sel ? Col(235, 205, 130, 255) : Col(201, 168, 92, 70), 0, 0, sel ? 2.5f * s : 1.0f);
            if (sel) dl->AddRect(ImVec2(a.x - 4 * s, a.y - 4 * s), ImVec2(b.x + 4 * s, b.y + 4 * s), Col(214, 178, 96, 90), 0, 0, 1.5f * s);
        }
    }

    // The hint line along the bottom, as the pause menu's: glyph, lowercase words, a "\" between.
    ImGui::PushFont(g_fSmall);
    {
        float lx = 60 * s; const float ly = H - 40 * s;
        for (int i = 0; i < v.nLegend; ++i) {
            char ln[48]; Lower(v.legend[i].t, ln, sizeof ln);
            ImGui::PushFont(g_fGlyph); const float gw = strlen(v.legend[i].g) > 1 ? ImGui::CalcTextSize(v.legend[i].g).x + 14 * s * 1.1f : 28 * s; ImGui::PopFont();
            const float need = gw + 8 * s + ImGui::CalcTextSize(ln).x + 40 * s; if (lx + need > W - 40 * s) break;
            if (i) { dl->AddText(ImVec2(lx - 22 * s, ly - ImGui::GetTextLineHeight() / 2), dim, "\\"); }
            Glyph(dl, ImVec2(lx + gw / 2, ly), 14 * s, v.legend[i].g, GlyphCol(v.legend[i].g)); lx += gw + 8 * s;
            const ImVec2 ts = ImGui::CalcTextSize(ln); dl->AddText(ImVec2(lx, ly - ts.y / 2), soft, ln); lx += ts.x + 40 * s;
        }
    }
    // Holding LS: a ring filling up.
    if (v.saveHold > 0.05f) {
        const ImVec2 hc(W / 2, H / 2 + 60 * s); const float r = 20 * s, f = v.saveHold > 1 ? 1 : v.saveHold;
        dl->PathArcTo(hc, r, -1.5708f, -1.5708f + 6.2832f * f, 32); dl->PathStroke(gold, 0, 4 * s);
        const char* t = "saving..."; const ImVec2 ts = ImGui::CalcTextSize(t); dl->AddText(ImVec2(hc.x - ts.x / 2, hc.y + r + 6 * s), gold, t);
    }
    ImGui::PopFont();

    // Search: a banner with what is typed and how much is found.
    if (v.searching) {
        ImGui::PushFont(g_fBody);
        char t[160]; if (!v.query[0]) sprintf_s(t, "SEARCH  -  type a word on the keyboard_");
        else if (!v.nHits) sprintf_s(t, "SEARCH:  %s_     nothing found", v.query);
        else sprintf_s(t, "SEARCH:  %s_     %d of %d   (left / right: next)", v.query, v.hitAt + 1, v.nHits);
        const ImVec2 ts = ImGui::CalcTextSize(t); const float y = 230 * s;
        dl->AddRectFilled(ImVec2(W / 2 - ts.x / 2 - 30 * s, y - 12 * s), ImVec2(W / 2 + ts.x / 2 + 30 * s, y + ts.y + 12 * s), Col(10, 10, 10, 200));
        dl->AddLine(ImVec2(W / 2 - ts.x / 2 - 30 * s, y - 12 * s), ImVec2(W / 2 + ts.x / 2 + 30 * s, y - 12 * s), gold, 1.5f * s);
        dl->AddLine(ImVec2(W / 2 - ts.x / 2 - 30 * s, y + ts.y + 12 * s), ImVec2(W / 2 + ts.x / 2 + 30 * s, y + ts.y + 12 * s), gold, 1.5f * s);
        dl->AddText(ImVec2(W / 2 - ts.x / 2, y), gold, t);
        ImGui::PopFont();
    }
    // Typing the map's name: a banner.
    if (v.naming) {
        ImGui::PushFont(g_fBody);
        const char* t = "TYPING THE MAP NAME  -  press Enter (or A) when done";
        const ImVec2 ts = ImGui::CalcTextSize(t); const float y = 230 * s;
        dl->AddRectFilled(ImVec2(W / 2 - ts.x / 2 - 30 * s, y - 12 * s), ImVec2(W / 2 + ts.x / 2 + 30 * s, y + ts.y + 12 * s), Col(10, 10, 10, 200));
        dl->AddLine(ImVec2(W / 2 - ts.x / 2 - 30 * s, y - 12 * s), ImVec2(W / 2 + ts.x / 2 + 30 * s, y - 12 * s), gold, 1.5f * s);
        dl->AddLine(ImVec2(W / 2 - ts.x / 2 - 30 * s, y + ts.y + 12 * s), ImVec2(W / 2 + ts.x / 2 + 30 * s, y + ts.y + 12 * s), gold, 1.5f * s);
        dl->AddText(ImVec2(W / 2 - ts.x / 2, y), gold, t);
        ImGui::PopFont();
    }
    // The last action's line, top middle, fading out after 2.5 s.
    if (v.toast[0] && v.toastAge < 3000) {
        const float a = v.toastAge < 2500 ? 1.0f : 1.0f - (v.toastAge - 2500) / 500.0f;
        ImGui::PushFont(g_fBody);
        const ImVec2 ts = ImGui::CalcTextSize(v.toast); const float y = (v.naming || v.searching) ? 290 * s : 230 * s;
        dl->AddRectFilled(ImVec2(W / 2 - ts.x / 2 - 24 * s, y - 10 * s), ImVec2(W / 2 + ts.x / 2 + 24 * s, y + ts.y + 10 * s), Col(10, 10, 10, (int)(190 * a)));
        dl->AddLine(ImVec2(W / 2 - ts.x / 2 - 24 * s, y + ts.y + 10 * s), ImVec2(W / 2 + ts.x / 2 + 24 * s, y + ts.y + 10 * s), v.toastBad ? Col(230, 90, 70, (int)(255 * a)) : Col(214, 178, 96, (int)(255 * a)), 2 * s);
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
volatile LONG g_shotReq; char g_shotPath[MAX_PATH];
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

HRESULT STDMETHODCALLTYPE PresentHook(IDXGISwapChain* sc, UINT sync, UINT flags) {
    __try { Frame(sc); } __except (1) { if (!g_failed) OverlayLog("overlay: fault in the panel - panel off"); g_failed = true; }
    if (g_shotReq && (sc == g_sc || !g_sc)) { __try { SaveShot(sc); } __except (1) {} g_shotReq = 0; }
    return g_prevPresent(sc, sync, flags);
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

void OverlayShot(const char* path) { strcpy_s(g_shotPath, path); InterlockedExchange(&g_shotReq, 1); }
void OverlayPicDir(const char* dir) { strcpy_s(g_picDir, dir); }
void OverlayStart() { CreateThread(nullptr, 0, InstallThread, nullptr, 0, nullptr); }
