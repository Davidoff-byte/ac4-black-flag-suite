// Headless check of the overlay panel: 120 frames of Dear ImGui with asserts ON (no NDEBUG), every section forced open,
// mouse swept across the panel with wheel/clicks. Catches push/pop imbalance, ID clashes and other ImGui asserts.
#include <windows.h>
#include <cstdio>
#include <cassert>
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
void Overlay_TestPanel();
int main() {
    GetTempPathA(MAX_PATH, g_dir); sprintf_s(g_ini, "%sac4gfx_test.ini", g_dir); DeleteFileA(g_ini);
    ImGui::CreateContext(); ImGuiIO& io = ImGui::GetIO();
    io.DisplaySize = ImVec2(1920, 1080); io.IniFilename = nullptr;
    unsigned char* px; int w, h; io.Fonts->GetTexDataAsRGBA32(&px, &w, &h);
    int y0 = 40, changed = 0; float before = 0, after = 0;
    for (int f = 0; f < 240; f++) {
        io.DeltaTime = 1.f / 60;
        float x = 300, y = (float)(y0 + (f * 7) % 1000);
        io.AddMousePosEvent(x, y);
        if (f % 10 == 5) io.AddMouseWheelEvent(0, 1);
        if (f % 37 == 3) io.AddMouseButtonEvent(1, true); if (f % 37 == 4) io.AddMouseButtonEvent(1, false);
        if (f == 200) { io.AddKeyEvent(ImGuiMod_Ctrl, true); io.AddKeyEvent(ImGuiKey_Z, true); }
        if (f == 201) { io.AddKeyEvent(ImGuiKey_Z, false); io.AddKeyEvent(ImGuiMod_Ctrl, false); }
        ImGui::NewFrame(); Overlay_TestPanel(); ImGui::Render();
        if (T.exposure != -0.1f || T.contrast != 1.05f || L.sun != 1 || L.amb != 1) changed++;
        if (f == 199) before = T.exposure + T.contrast + T.saturation + T.blacks + L.sun + L.amb + L.fog;
        if (f == 239) after = T.exposure + T.contrast + T.saturation + T.blacks + L.sun + L.amb + L.fog;
    }
    printf("frames with a non-default value: %d; sum before undo %.3f after %.3f\n", changed, before, after);
    if (!changed) { printf("TEST FAIL: wheel never changed a slider\n"); return 1; }
    printf("frames 240 ok; exposure %.3f sun %.3f (wheel/right-click/undo exercised)\nTEST PASS\n", T.exposure, L.sun);
    DeleteFileA(g_ini); return 0;
}
