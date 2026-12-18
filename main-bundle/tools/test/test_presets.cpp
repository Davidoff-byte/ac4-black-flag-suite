// Headless preset check (PASS = exit 0):
//  combat: every presets\combat\*.ini loads through the panel's ReadCfgFrom with every key present (sentinel test),
//          values in the panel's ranges; "Claude - Krys Current" == AC4Combat.ini as AC4Combat's own LoadCfg reads it;
//          Save-as round trip (SaveCfgTo -> ReadCfgFrom) is exact.
//  gfx:    every Claude gfx preset has every [World] key (AC4Main_LoadWorld sentinel test) and every Tonemap key.
#include "combat_unit.cpp"
#include "gfx.h"
WorldParams AC4Main_LoadWorld(const char* path, WorldParams w);
static int fails = 0;
#define CHECK(x, name) do { if (!(x)) { printf("FAIL %s: %s\n", name, #x); fails++; } } while (0)
static Cfg Sentinel() { Cfg c; memset(&c, 0, sizeof c); int* p = (int*)&c; for (size_t i = 0; i < sizeof c / 4; i++) p[i] = 0x7F7F7F7F; return c; }
static bool AnySentinel(const Cfg& c) { const int* p = (const int*)&c; for (size_t i = 0; i < sizeof c / 4; i++) if (p[i] == 0x7F7F7F7F) return true; return false; }
int main(int argc, char** argv) {
    InitializeCriticalSection(&g_logCs);
    const char* plug = argv[1];   // plugins dir
    sprintf_s(g_ini, "%s\\AC4Combat.ini", plug); sprintf_s(g_logPath, "%s", argv[2]);
    LoadCfg(); Cfg live = CfgNow();
    char pat[MAX_PATH]; sprintf_s(pat, "%s\\presets\\combat\\*.ini", plug);
    WIN32_FIND_DATAA fd; HANDLE h = FindFirstFileA(pat, &fd); int nc = 0;
    if (h != INVALID_HANDLE_VALUE) do {
        char p[MAX_PATH]; sprintf_s(p, "%s\\presets\\combat\\%s", plug, fd.cFileName); nc++;
        Cfg c = ReadCfgFrom(p, Sentinel());
        CHECK(!AnySentinel(c), fd.cFileName);
        CHECK(c.PlayerDamageMult >= 0.1f && c.PlayerDamageMult <= 10 && c.NPCDamageMult >= 0.1f && c.NPCDamageMult <= 10, fd.cFileName);
        CHECK(c.RangedDamageMult >= 0.1f && c.RangedDamageMult <= 5 && c.AttackDelayScale >= 0.05f && c.AttackDelayScale <= 2, fd.cFileName);
        CHECK(c.ParryWindow >= 0.05f && c.ParryWindow <= 1 && c.GuardBreakSpeed >= 0.25f && c.GuardBreakSpeed <= 4, fd.cFileName);
        CHECK(c.CounterBreakSpeed >= 0 && c.CounterBreakSpeed <= 4, fd.cFileName);
        { int st = GetPrivateProfileIntA("GuardBreak", "CounterAnimState", -1, p); CHECK(st == 285 || st == 297, fd.cFileName); }   // the clamp would hide a missing key from the sentinel test
        { int u = GetPrivateProfileIntA("GuardBreak", "UseCounterAnim", -1, p); CHECK(u == 0 || u == 1, fd.cFileName); }
        { char b[64]; GetPrivateProfileStringA("Parry", "RangedWindow", "", b, sizeof b, p); CHECK(b[0] != 0, fd.cFileName); GetPrivateProfileStringA("Finishers", "ExtraStates", "\x01", b, sizeof b, p); CHECK(!(b[0] == 1 && !b[1]), fd.cFileName); char x[256] = ""; ExtraFrom(p, x, sizeof x); CHECK(ExtraValid(x), fd.cFileName); }   // clamps / text would hide a missing key
        CHECK(c.NPCCombos >= -1 && c.NPCCombos <= 1 && c.TotalMaxFighters >= 0 && c.TotalMaxFighters <= 20, fd.cFileName);
        if (strstr(fd.cFileName, "Krys Current")) { Cfg k = c; if (k.CounterBreakSpeed <= 0) k.CounterBreakSpeed = k.GuardBreakSpeed; k.LogDamage = live.LogDamage; k.LogLines = live.LogLines; CHECK(memcmp(&k, &live, sizeof k) == 0, "Krys Current == AC4Combat.ini"); } if (0) { c.LogDamage = live.LogDamage; c.LogLines = live.LogLines; CHECK(memcmp(&c, &live, sizeof c) == 0, "Krys Current == AC4Combat.ini"); }
        char t[MAX_PATH]; sprintf_s(t, "%s.roundtrip.ini", argv[2]); DeleteFileA(t);
        CHECK(SaveCfgTo(c, t), fd.cFileName); Cfg r = ReadCfgFrom(t, Sentinel());
        CHECK(memcmp(&r, &c, sizeof c) == 0, "save-as round trip"); DeleteFileA(t);
        printf("combat ok  %s\n", fd.cFileName);
    } while (FindNextFileA(h, &fd));
    CHECK(nc >= 6, "combat preset count");
    sprintf_s(pat, "%s\\presets\\Claude - *.ini", plug); h = FindFirstFileA(pat, &fd); int ng = 0;
    if (h != INVALID_HANDLE_VALUE) do {
        char p[MAX_PATH]; sprintf_s(p, "%s\\presets\\%s", plug, fd.cFileName); ng++;
        WorldParams s; float* f = (float*)&s; for (size_t i = 0; i < sizeof s / 4; i++) f[i] = -999.f; s.on = s.todOn = 7;
        WorldParams w = AC4Main_LoadWorld(p, s); bool miss = w.on == 7 || w.todOn == 7;
        const float* g = (const float*)&w; for (size_t i = 0; i < sizeof w / 4; i++) if (g[i] == -999.f) miss = true;
        CHECK(!miss, fd.cFileName);
        for (int i = 0; i < kNTm; i++) { char b[32]; GetPrivateProfileStringA("Tonemap", kTmFields[i].key, "", b, 32, p); CHECK(b[0] != 0, kTmFields[i].key); }
        printf("gfx ok     %s\n", fd.cFileName);
    } while (FindNextFileA(h, &fd));
    CHECK(ng >= 8, "gfx preset count");
    printf(fails ? "FAILED %d\n" : "PASS\n", fails);
    return fails ? 1 : 0;
}
// stubs for world_unit.cpp
void World_Get(WorldParams* o) { *o = WorldDefaults(); }
void World_Set(const WorldParams&) {}
