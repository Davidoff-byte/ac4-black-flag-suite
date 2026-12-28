// The editor's screens as pictures, without the game: editor_ui.inl drawn by a small software rasteriser.
//   g++ -O2 -std=c++17 -I../third_party/imgui ui_shots.cpp ../third_party/imgui/imgui*.cpp -o ui_shots
//   ./ui_shots <Cinzel.ttf> <Inter.ttf> <Inter-SemiBold.ttf> <backdrop.ppm or -> <out dir>      -> <out dir>/<screen>.ppm
#include <float.h>
#include <math.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <algorithm>
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>
#include "imgui.h"
#include "../editor_view.h"
#include "../editor_flow.h"
#include "../editor_names.h"
#include "../maps.h"
#ifndef _WIN32
#define _TRUNCATE ((size_t)-1)
template <size_t N> int sprintf_s(char (&o)[N], const char* f, ...) { va_list a; va_start(a, f); const int n = vsnprintf(o, N, f, a); va_end(a); return n; }
static void strncpy_s(char* o, size_t n, const char* t, size_t) { snprintf(o, n, "%s", t); }
static void strcpy_s(char* o, size_t n, const char* t) { snprintf(o, n, "%s", t); }
template <size_t N> void strcpy_s(char (&o)[N], const char* t) { snprintf(o, N, "%s", t); }
#endif
namespace {
struct UiTex { void* srv; float w, h; };
const UiTex* Ui(const char*) { return nullptr; }                       // the pad's button pictures come from the game: drawn ones here
std::unordered_map<int, void*> g_thumbs; void* Pic(unsigned long long, int&) { return nullptr; } void* LookPic(int) { return nullptr; }
ImFont *g_fTitle, *g_fGlyph, *g_fCin, *g_fCinXL, *g_fCinM, *g_fUi, *g_fUiB, *g_fUiS;
ImU32 Col(int r, int g, int b, int a = 255) { return IM_COL32(r, g, b, a); }
#include "../editor_glyphs.inl"
#include "../editor_ui.inl"

struct Img { int w, h; std::vector<uint8_t> p; };
Img g_atlas;
void Raster(Img& o, const ImDrawData* dd) {
    for (int l = 0; l < dd->CmdListsCount; ++l) { const ImDrawList* cl = dd->CmdLists[l];
        for (const ImDrawCmd& c : cl->CmdBuffer) for (unsigned i = 0; i + 2 < c.ElemCount; i += 3) {
            const ImDrawVert* v[3]; for (int k = 0; k < 3; ++k) v[k] = &cl->VtxBuffer[c.VtxOffset + cl->IdxBuffer[c.IdxOffset + i + k]];
            const float ax = v[0]->pos.x, ay = v[0]->pos.y, bx = v[1]->pos.x, by = v[1]->pos.y, cx = v[2]->pos.x, cy = v[2]->pos.y, area = (bx - ax) * (cy - ay) - (by - ay) * (cx - ax); if (fabsf(area) < 1e-6f) continue;
            const int x0 = std::max((int)c.ClipRect.x, (int)floorf(std::min({ ax, bx, cx }))), x1 = std::min({ (int)c.ClipRect.z, o.w, (int)ceilf(std::max({ ax, bx, cx })) }), y0 = std::max((int)c.ClipRect.y, (int)floorf(std::min({ ay, by, cy }))), y1 = std::min({ (int)c.ClipRect.w, o.h, (int)ceilf(std::max({ ay, by, cy })) });
            for (int y = std::max(0, y0); y < y1; ++y) for (int x = std::max(0, x0); x < x1; ++x) {
                const float px = x + 0.5f, py = y + 0.5f, w1 = ((px - ax) * (cy - ay) - (py - ay) * (cx - ax)) / area, w2 = ((bx - ax) * (py - ay) - (by - ay) * (px - ax)) / area, w0 = 1 - w1 - w2;
                // a shared edge belongs to one triangle only
                auto in = [](float w, float dx, float dy) { return w > 0 || (w == 0 && (dy > 0 || (dy == 0 && dx < 0))); };
                const float sg = area > 0 ? 1.0f : -1.0f; if (!in(w0, sg * (cx - bx), sg * (cy - by)) || !in(w1, sg * (ax - cx), sg * (ay - cy)) || !in(w2, sg * (bx - ax), sg * (by - ay))) continue;
                float q[4]; for (int k = 0; k < 4; ++k) q[k] = w0 * ((v[0]->col >> 8 * k) & 255) + w1 * ((v[1]->col >> 8 * k) & 255) + w2 * ((v[2]->col >> 8 * k) & 255);
                const float u = (w0 * v[0]->uv.x + w1 * v[1]->uv.x + w2 * v[2]->uv.x) * g_atlas.w - 0.5f, t = (w0 * v[0]->uv.y + w1 * v[1]->uv.y + w2 * v[2]->uv.y) * g_atlas.h - 0.5f;
                const int ui = (int)floorf(u), ti = (int)floorf(t); const float fu = u - ui, ft = t - ti; auto A = [&](int a, int b) { a = std::clamp(a, 0, g_atlas.w - 1); b = std::clamp(b, 0, g_atlas.h - 1); return (float)g_atlas.p[b * g_atlas.w + a]; };
                const float al = q[3] / 255 * ((A(ui, ti) * (1 - fu) + A(ui + 1, ti) * fu) * (1 - ft) + (A(ui, ti + 1) * (1 - fu) + A(ui + 1, ti + 1) * fu) * ft) / 255;
                uint8_t* d = &o.p[(y * o.w + x) * 3]; for (int k = 0; k < 3; ++k) d[k] = (uint8_t)(d[k] + (q[k] - d[k]) * al + 0.5f);
            } } }
}
bool ReadPpm(const char* f, Img& o) { FILE* in = fopen(f, "rb"); if (!in) return false; int m = 0; const bool ok = fscanf(in, "P6 %d %d %d", &o.w, &o.h, &m) == 3; fgetc(in); if (ok) { o.p.resize(o.w * o.h * 3); if (fread(o.p.data(), 1, o.p.size(), in) != o.p.size()) o.p.clear(); } fclose(in); return ok && !o.p.empty(); }
}
int main(int n, char** a) {
    if (n < 6) { puts("ui_shots <Cinzel> <Inter> <Inter-SemiBold> <backdrop.ppm or -> <out dir>"); return 64; }
    Img back{ 1920, 1080, std::vector<uint8_t>(1920 * 1080 * 3, 110) }; if (strcmp(a[4], "-") && !ReadPpm(a[4], back)) { puts("backdrop?"); return 1; }
    ImGui::CreateContext(); ImGuiIO& io = ImGui::GetIO(); io.IniFilename = nullptr; io.DisplaySize = ImVec2((float)back.w, (float)back.h); const float s = back.h / 1080.0f;
    static const ImWchar ranges[] = { 0x20, 0xFF, 0x2014, 0x2014, 0x203A, 0x203A, 0 }; auto F = [&](const char* f, float px) { return io.Fonts->AddFontFromFileTTF(f, px * s, nullptr, ranges); };
    g_fCin = F(a[1], 34); g_fCinM = F(a[1], 28); g_fCinXL = F(a[1], 54); g_fUi = F(a[2], 21); g_fUiB = F(a[3], 21); g_fUiS = F(a[2], 19); g_fGlyph = F(a[3], 17); g_fTitle = F(a[2], 34);
    unsigned char* px; io.Fonts->GetTexDataAsAlpha8(&px, &g_atlas.w, &g_atlas.h); g_atlas.p.assign(px, px + g_atlas.w * g_atlas.h); io.Fonts->SetTexID((ImTextureID)1);
    static EditorView v; std::vector<std::pair<const char*, std::function<void()>>> shots;
    auto hint = [&](const char* g, const char* t) { strcpy_s(v.hints[v.nHints].g, g); strcpy_s(v.hints[v.nHints].t, t); ++v.nHints; };
    auto row = [&](const char* l, const char* val, bool more, bool set) { RowView& r = v.rows[v.nRows++]; r = {}; strcpy_s(r.label, l); strcpy_s(r.value, val); r.more = more; r.set = set; };
    auto tile = [&](const char* nm, int looks, unsigned col = 0) { const int j = v.nItems++; strcpy_s(v.items[j], nm); v.looks[j] = looks; v.keys[j] = 100 + j; v.tileCol[j] = col; v.tabs[j] = kTabObjects; };
    auto base = [&] { v = EditorView{}; v.open = true; v.app = 1; v.cursorOk = true; strcpy_s(v.mapName, "Pirate Cove"); v.toastAge = 1 << 30; };
    static const int cats[] = { cRecent, cGround, cNature, cBuildings, cHarbour, cProps, cPeople, cShips, cSets }; auto lib = [&](int at) { v.mode = fLibrary; v.nCats = 9; for (int i = 0; i < 9; ++i) v.cats[i] = cats[i]; v.cat = at; hint("A", "Take"); hint("LB RB", "Kind"); hint("Y", "Search"); hint("B", "Close"); };
    shots.push_back({ "1-empty-hand", [&] { base(); v.hoverOk = true; strcpy_s(v.hoverName, "Barrel"); hint("A", "Pick up"); hint("X", "Delete"); hint("Y", "Copy"); hint("RS", "Adjust"); hint("LEFT", "Undo"); } });
    shots.push_back({ "2-piece-in-hand", [&] { base(); v.unsaved = true; v.hand = hPiece; strcpy_s(v.handName, "Wooden fence"); strcpy_s(v.handSub, "Turned 45\xC2\xB0"); hint("A", "Put down"); hint("X Y", "Turn"); hint("UP DOWN", "Height"); hint("RS", "Adjust"); hint("B", "Put away"); } });
    shots.push_back({ "3-ground", [&] { base(); v.unsaved = true; v.hand = hBrush; strcpy_s(v.handName, "Sand"); strcpy_s(v.handSub, "8 m wide"); v.handCol = IM_COL32(235, 215, 160, 255); v.nRing = kRing; for (int k = 0; k < kRing; ++k) { v.ring[k][0] = 0.24f * cosf(6.2832f * k / (kRing - 1)); v.ring[k][1] = 0.09f * sinf(6.2832f * k / (kRing - 1)); } hint("A", "Hold to add ground"); hint("X", "Dig"); hint("Y", "Smooth"); hint("UP DOWN", "Size"); hint("RS", "More"); hint("B", "Put away"); } });
    shots.push_back({ "4-library", [&] { base(); lib(3); static const struct { const char* n; int k; } T[] = { { "House", 43 }, { "Roof", 17 }, { "Wooden fence", 16 }, { "Awning", 13 }, { "Extension", 10 }, { "Balcony", 6 }, { "Barracks roof", 2 }, { "Church wall", 4 }, { "Door", 5 }, { "Floor", 8 }, { "Mansion door", 1 }, { "Mansion roof corner", 3 }, { "Mansion wall", 9 }, { "Pillar", 4 }, { "Ruins platform", 5 }, { "Ruins wall", 12 }, { "Staircase", 3 }, { "Wooden staircase 3x3", 1 } }; for (auto& t : T) tile(t.n, t.k); v.item = 2; } });
    shots.push_back({ "5-library-ground", [&] { base(); lib(1); static const struct { const char* n; unsigned c; } G[] = { { "Grass and moss", IM_COL32(120,190,90,255) }, { "Dirt path", IM_COL32(190,150,100,255) }, { "Stone", IM_COL32(185,185,180,255) }, { "Sand", IM_COL32(235,215,160,255) }, { "Mud", IM_COL32(130,100,70,255) }, { "Dead leaves", IM_COL32(170,120,60,255) }, { "Cliff rock", IM_COL32(150,140,125,255) } }; for (auto& g : G) tile(g.n, 1, g.c); tile("Dirt road", 1); v.item = 3; } });
    shots.push_back({ "6-adjust", [&] { base(); v.mode = fAdjust; v.hand = hPiece; strcpy_s(v.handName, "Wooden fence"); strcpy_s(v.handSub, "Turned 46\xC2\xB0"); strcpy_s(v.title, "Adjust"); row("Fine turn", "46\xC2\xB0", false, true); row("Height", "0.25 m", false, true); row("Lean forward", "0\xC2\xB0", false, true); row("Lean sideways", "5\xC2\xB0", false, true); row("Grid", "Off", false, true); row("Seen from far", "Normal", false, true); row("Stand straight again", "", false, false); v.rowAt = 1; hint("UP DOWN", "Choose"); hint("LEFT RIGHT", "Change"); hint("B", "Done"); } });
    shots.push_back({ "7-menu", [&] { base(); v.mode = fMenu; v.unsaved = true; strcpy_s(v.title, "Pirate Cove"); row("Try it here", "", false, false); row("Save and restart the game", "", false, false); row("Save and go on building", "", false, false); row("Time and weather", "", true, false); row("Map setup", "", true, false); row("Quest", "2 steps", true, false); row("My maps", "", true, false); row("Go back to the Caribbean", "", false, false); row("Leave the editor", "", false, false); strcpy_s(v.note, "Saving takes two to three minutes. You can go on building meanwhile."); hint("A", "Choose"); hint("B", "Back");
        for (int i = 0; i < 40; ++i) { const float t = i * 0.7f; v.mini[v.nMini++] = { 40 * cosf(t) * (0.3f + 0.02f * i), 30 * sinf(t) * (0.3f + 0.02f * i), 14, IM_COL32(200, 176, 122, 255) }; } for (int i = 0; i < 30; ++i) v.mini[v.nMini++] = { 20 * sinf(i * 1.7f), 18 * cosf(i * 2.3f), -1, 0 }; v.camDir[1] = 1; } });
    shots.push_back({ "8-menu-weather", [&] { base(); v.mode = fMenu; strcpy_s(v.title, "Time and weather"); row("Time", "18:30, sunset", false, true); row("Clock", "Stands still", false, true); row("Weather", "Fair", false, true); row("Fog", "Light haze", false, true); row("Colour of the haze", "Golden dusk", false, true); strcpy_s(v.note, "Kept with the map when you save."); hint("UP DOWN", "Choose"); hint("LEFT RIGHT", "Change"); hint("B", "Back"); strcpy_s(v.toast, "Undone: Barrel"); v.toastAge = 500; } });
    auto dots = [&](const char* g) { char w[4], op[16]; float x, y, r, q, z; int st, n; for (const char* c = g; *c && sscanf(c, "%3s %15s %f %f %f %f %f %d\n%n", w, op, &x, &y, &r, &q, &z, &st, &n) == 8; c += n) if (strcmp(op, "smooth")) v.mini[v.nMini++] = { x, y, w[0] == 'P' ? r * 0.8f : r, !strcmp(op, "moss") ? IM_COL32(120, 190, 90, 255) : !strcmp(op, "sand") ? IM_COL32(235, 215, 160, 255) : IM_COL32(200, 176, 122, 255) }; };
    auto maps = [&](int at) { base(); v.mode = fMaps; strcpy_s(v.title, "My maps"); row("Caribbean Sea", "The game's own map. You are here", false, true); row("Pirate Cove", "Ready. You go straight there", false, false); row("Small island", "Ready. The game restarts to open it", false, false); row("Open sea", "Being built, about a minute. You can play on", false, false); row("New map", "Pick how it starts", true, false); row("Deleted maps", "1 can be brought back", true, false); v.rowAt = at; hint("A", "Go there"); hint("X", "Go there and edit"); if (at) hint("Y", "Rename, copy, delete"); hint("B", "Close"); };
    shots.push_back({ "9-maps", [&] { maps(0); v.mapsPic = 2; strcpy_s(v.note, "The whole game as you know it. Your story, your ship and everything you own stay the same."); } });
    shots.push_back({ "10-maps-own", [&] { maps(2); v.mapsPic = 1; dots(kMapKinds[0].ground); strcpy_s(v.note, "0 pieces, 10 touches of ground"); } });
    shots.push_back({ "11-maps-new", [&] { base(); v.mode = fMaps; strcpy_s(v.title, "New map"); for (auto& k : kMapKinds) row(k.name, "", false, false); v.mapsPic = 1; v.rowAt = 0; dots(kMapKinds[0].ground); strcpy_s(v.note, kMapKinds[0].about); hint("A", "Make it"); hint("B", "Back"); } });
    for (auto& sh : shots) {
        Img o = back; sh.second(); for (int k = 0; k < 40; ++k) { io.DeltaTime = 1 / 60.0f; ImGui::NewFrame(); Draw(v); ImGui::Render(); } Raster(o, ImGui::GetDrawData());
        const std::string f = std::string(a[5]) + "/" + sh.first + ".ppm"; FILE* out = fopen(f.c_str(), "wb"); if (!out) return 1; fprintf(out, "P6 %d %d 255\n", o.w, o.h); fwrite(o.p.data(), 1, o.p.size(), out); fclose(out); puts(f.c_str());
    }
}
