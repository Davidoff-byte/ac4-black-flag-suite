// Headless check of the overlay panel: 480 frames of Dear ImGui with asserts ON (no NDEBUG), every section forced open,
// mouse swept across the panel with wheel/clicks. Catches push/pop imbalance, ID clashes and other ImGui asserts.
#include <windows.h>
#include <cstdio>
#include <cassert>
#include <cstring>
#include "../src/gfx.h"
#include "../third_party/imgui/imgui.h"
char g_ini[MAX_PATH], g_dir[MAX_PATH];
void Log(const char* f, ...) {}
void Gfx_ReloadIni() {}
static TmParams T = TmDefaults(); static WorldParams W = WorldDefaults(); static LightParams L = {1, 1, {1, 1, 1}, 1, {1, 1, 1}, 1, {1, 1, 1}};
static int SW[16] = {-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1};
void Shaders_GetTm(TmParams* o) { *o = T; } void Shaders_SetTm(const TmParams& p) { T = p; } void Shaders_SaveIni() {}
void Shaders_Status(char* o, int n, int* b) { strcpy_s(o, n, "ok"); *b = 0; }
void Lighting_Get(LightParams* o) { *o = L; } void Lighting_Set(const LightParams& p) { L = p; } void Lighting_SaveIni() {}
void World_Get(WorldParams* o) { *o = W; } void World_Set(const WorldParams& p) { W = p; }
void World_Stats(WorldStats* o) { *o = WorldStats{}; }
void Lighting_Seen(float* o) { for (int i = 0; i < 24; i++) o[i] = 0.5f; }
int Switches_Count() { return 12; } const char* Switches_Name(int i) { static char b[16][16]; sprintf_s(b[i], "Sw%d", i); return b[i]; }
int Switches_Get(int i) { return SW[i]; } int Switches_GameValue(int) { return 0; } void Switches_Set(int i, int v) { SW[i] = v; } void Switches_SaveIni() {}
const char* Switches_CpLabel(int) { return nullptr; }
#include "../src/sunlight_table.h"
static SunParams SU; void Sun_Defaults(SunParams* o) { o->enabled = 1; for (int i = 0; i < kNSun; i++) o->v[i] = kSunFields[i].def; }
void Sun_Get(SunParams* o) { if (!SU.v[0]) Sun_Defaults(&SU); *o = SU; } void Sun_Set(const SunParams& p) { SU = p; } void Sun_Status(char* o, int n, int* b) { strcpy_s(o, n, "ok"); *b = 0; }
#include "../src/clouds_table.h"
static SkyParams SK; static int skyChanged; void Sky_Defaults(SkyParams* o) { o->enabled = 1; for (int i = 0; i < kNSky; i++) o->v[i] = kSkyFields[i].def; }
void Sky_Get(SkyParams* o) { if (!SK.v[11]) Sky_Defaults(&SK); *o = SK; } void Sky_Set(const SkyParams& p) { SK = p; skyChanged++; } void Sky_Status(char* o, int n) { strcpy_s(o, n, "ok"); }
void Overlay_TestPanel();
int main() {
    GetTempPathA(MAX_PATH, g_dir); sprintf_s(g_ini, "%sac4gfx_test.ini", g_dir); DeleteFileA(g_ini);
    ImGui::CreateContext(); ImGuiIO& io = ImGui::GetIO();
    io.DisplaySize = ImVec2(1920, 2600); io.IniFilename = nullptr;
    unsigned char* px; int w, h; io.Fonts->GetTexDataAsRGBA32(&px, &w, &h);
    SunParams sd; Sun_Defaults(&sd); SU = sd; int y0 = 40, changed = 0, sunChanged = 0; float before = 0, after = 0;
    for (int f = 0; f < 480; f++) {
        io.DeltaTime = 1.f / 60;
        float x = 300, y = (float)(y0 + (f * 7) % 2440);
        io.AddMousePosEvent(x, y);
        if (f % 10 == 5) io.AddMouseWheelEvent(0, 1);
        if (f % 37 == 3) io.AddMouseButtonEvent(1, true); if (f % 37 == 4) io.AddMouseButtonEvent(1, false);
        if (f == 440) { io.AddKeyEvent(ImGuiMod_Ctrl, true); io.AddKeyEvent(ImGuiKey_Z, true); }
        if (f == 441) { io.AddKeyEvent(ImGuiKey_Z, false); io.AddKeyEvent(ImGuiMod_Ctrl, false); }
        ImGui::NewFrame(); Overlay_TestPanel(); ImGui::Render();
        if (memcmp(SU.v, sd.v, sizeof(sd.v))) sunChanged++;
        if (T.exposure != -0.1f || T.contrast != 1.05f || L.sun != 1 || L.amb != 1) changed++;
        if (f == 439) before = T.exposure + T.contrast + T.saturation + T.blacks + L.sun + L.amb + L.fog;
        if (f == 479) after = T.exposure + T.contrast + T.saturation + T.blacks + L.sun + L.amb + L.fog;
    }
    printf("frames with a non-default value: %d; sum before undo %.3f after %.3f\n", changed, before, after);
    printf("frames with a changed sunlight slider: %d\n", sunChanged);
    if (!skyChanged) { printf("TEST FAIL: wheel never changed a sky slider\n"); return 1; }
    if (!sunChanged) { printf("TEST FAIL: wheel never changed a sunlight slider\n"); return 1; }
    if (!changed) { printf("TEST FAIL: wheel never changed a slider\n"); return 1; }
    bool vis = Gfx_PanelVisible(); Sleep(400); if (!vis || Gfx_PanelVisible()) { printf("TEST FAIL: Ctrl+Y guard: panel visible %d right after a draw, %d after 0.4 s\n", vis, Gfx_PanelVisible()); return 1; }
    printf("frames 480 ok; exposure %.3f sun %.3f (wheel/right-click/undo exercised)\nTEST PASS\n", T.exposure, L.sun);
    DeleteFileA(g_ini); return 0;
}
