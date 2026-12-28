// Headless check of the F9 combat panel unit: renders the panel (no D3D), and checks that Save writes every
// value into a copy of AC4Combat.ini while keeping the comments, and that LoadCfg reads the same values back.
// PASS = exit 0. Built and run by tools\test\run_tests.cmd against a temp copy of the ini (never the live one).
#include "combat_unit.cpp"
#include <assert.h>
static int fails = 0;
#define CHECK(x) do { if (!(x)) { printf("FAIL %s (line %d)\n", #x, __LINE__); fails++; } } while (0)
int main(int argc, char** argv) {
    InitializeCriticalSection(&g_logCs);
    strcpy_s(g_ini, argv[1]); strcpy_s(g_logPath, argv[2]);
    LoadCfg();
    Cfg orig = CfgNow();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO(); io.DisplaySize = ImVec2(1920, 1080); io.IniFilename = nullptr;
    unsigned char* px; int w, h; io.Fonts->GetTexDataAsRGBA32(&px, &w, &h);
    for (int f = 0; f < 3; f++) { io.DeltaTime = 1.0f / 60; ImGui::NewFrame(); MainCombat_Panel(); ImGui::Render(); }
    CHECK(memcmp(&orig, &g_cSaved, sizeof orig) == 0);           // panel opened with the ini's values
    Cfg c = orig;
    c.PlayerDamageMult = 1.75f; c.ParryWindow = 0.45f; c.NPCCombos = 1; c.TotalMaxFighters = 6; c.NoKillCam = 0; c.GuardBreakSpeed = 2.5f;
    c.ParryMissLockout = 0.8f; c.FinisherSpeed = 1.5f; c.FinisherSyncVictim = 0; c.GuardDefense = 0; c.DefenselessScale = 0.7f; c.LogStates = 0; c.UseCounterAnim = 0; c.CounterAnimState = 285; c.RangedWindow = 0.6f; strcpy_s(g_extraStates, "470,471");
    CfgSet(c);
    CHECK(g_cfg.ParryWindow == 0.45f);                            // live apply path
    CHECK(SaveCfgToIni(c));
    LoadCfg(); Cfg r = CfgNow();
    CHECK(r.PlayerDamageMult == 1.75f); CHECK(r.ParryWindow == 0.45f); CHECK(r.NPCCombos == 1);
    CHECK(r.TotalMaxFighters == 6); CHECK(r.NoKillCam == 0); CHECK(r.GuardBreakSpeed == 2.5f);
    CHECK(r.ParryMissLockout == 0.8f); CHECK(r.FinisherSpeed == 1.5f); CHECK(r.FinisherSyncVictim == 0); CHECK(r.GuardDefense == 0);
    CHECK(r.DefenselessScale == 0.7f); CHECK(r.LogStates == 0); CHECK(r.UseCounterAnim == 0); CHECK(r.CounterAnimState == 285); CHECK(r.RangedWindow == 0.6f);
    { char x[64] = "?"; ExtraFrom(g_ini, x, sizeof x); CHECK(!strcmp(x, "470,471")); char raw[256]; GetPrivateProfileStringA("Finishers", "ExtraStates", "", raw, sizeof raw, g_ini); CHECK(strstr(raw, "; more finisher state ids") != nullptr); }
    CHECK(ExtraValid("") && ExtraValid("470, 471") && !ExtraValid("12x") && !ExtraValid("700"));
    { char m[256]; GetPrivateProfileStringA("Parry", "MissLockout", "", m, sizeof m, g_ini); CHECK(strstr(m, "0.80") == m && strstr(m, "; seconds") != nullptr); }
    CHECK(r.NPCDamageMult == orig.NPCDamageMult && r.Enabled == orig.Enabled && r.DCEvery == orig.DCEvery);
    char b[256]; GetPrivateProfileStringA("Parry", "Window", "", b, sizeof b, g_ini);
    CHECK(strstr(b, "0.45") == b && strstr(b, "; seconds before impact") != nullptr);   // comment kept
    // 2 more frames after the change: no crash, dirty title path exercised
    for (int f = 0; f < 2; f++) { ImGui::NewFrame(); MainCombat_Panel(); ImGui::Render(); }
    ImGui::DestroyContext();
    printf(fails ? "FAILED %d\n" : "PASS\n", fails);
    return fails ? 1 : 0;
}

bool g_combatLoaded = true;   // main.cpp owns it in the plugin (added there 2026-12-23)
