// Unit check for lighting.cpp Edit(): (1) all strengths 1.0 -> buffer byte-identical; (2) each slider changes ONLY
// its documented float4 slots (rgb of sun/ambient/fog, all 4 of SH), by exactly the factor; nothing >= 2048 moves.
#include <windows.h>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <cmath>
char g_ini[MAX_PATH] = "nul";
char g_dir[MAX_PATH] = "";
void Log(const char*, ...) {}
void Lighting_TestEdit(uint8_t* b, UINT n);
void Lighting_TestSet(float sun, float amb, float fog);
#include "../src/gfx.h"
void World_TestNamed(int cls, float* f);
int World_TestClassBySize(UINT n);
void World_TestLoadIni();
int main() {
    const UINT N = 3072; float a[N / 4], b[N / 4];
    for (UINT i = 0; i < N / 4; i++) a[i] = 0.1f + (i % 97) * 0.013f;
    int fails = 0;
    memcpy(b, a, N); Lighting_TestSet(1, 1, 1); Lighting_TestEdit((uint8_t*)b, N);
    if (memcmp(a, b, N)) { printf("FAIL identity: buffer changed with all strengths 1.0\n"); fails++; } else printf("PASS identity\n");
    struct C { const char* name; float s, am, f; int offs[12]; int n; int comps; } cs[] = {
        {"sun", 2, 1, 1, {128, 1360, 1168, 1200}, 4, 3},
        {"ambient", 1, 2, 1, {0, 16, 32}, 3, 3},
        {"fog", 1, 1, 2, {960, 976}, 2, 3},
    };
    for (auto& c : cs) {
        memcpy(b, a, N); Lighting_TestSet(c.s, c.am, c.f); Lighting_TestEdit((uint8_t*)b, N);
        bool expect[N / 4] = {};
        for (int i = 0; i < c.n; i++) for (int k = 0; k < c.comps; k++) expect[c.offs[i] / 4 + k] = true;
        if (c.am != 1) for (int o = 1520; o < 1568; o += 4) expect[o / 4] = true;   // SH: all 4 comps x 3
        int bad = 0;
        for (UINT i = 0; i < N / 4; i++) {
            float want = expect[i] ? a[i] * 2 : a[i];
            if (fabsf(b[i] - want) > 1e-6f) { if (bad < 3) printf("  %s: float @%u = %f want %f\n", c.name, i * 4, b[i], want); bad++; }
        }
        printf("%s %s (%d wrong)\n", bad ? "FAIL" : "PASS", c.name, bad); fails += bad != 0;
    }
    // deferred sun: unit dir @2080 parallel to SunDirection @144 -> colour @2096 scaled; not parallel -> untouched
    for (int par = 0; par < 2; par++) {
        memcpy(b, a, N);
        float* f = b;
        auto set3 = [&](int off, float x, float y, float z) { f[off / 4] = x; f[off / 4 + 1] = y; f[off / 4 + 2] = z; };
        set3(144, 0.6f, 0.8f, 0); set3(1152, 0, 0, 0); set3(1184, 0, 0, 0); set3(1344, 0, 0, 0);
        if (par) set3(2080, -0.6f, -0.8f, 0); else set3(2080, 0, 0, 1);
        float c0 = f[2096/4], c3 = f[2096/4 + 3];
        Lighting_TestSet(2, 1, 1); Lighting_TestEdit((uint8_t*)b, N);
        bool ok = par ? (fabsf(f[2096/4] - 2 * c0) < 1e-6f && f[2096/4 + 3] == c3) : (f[2096/4] == c0);
        printf("%s deferred sun %s\n", ok ? "PASS" : "FAIL", par ? "(parallel: scaled)" : "(not a light: untouched)"); fails += !ok;
    }
    // named cbuffers: class by size; defaults = byte-identical; each slider touches only its documented floats
    {
        int ok = World_TestClassBySize(880) == 2 && World_TestClassBySize(320) == 3 && World_TestClassBySize(496) == 4 &&
                 World_TestClassBySize(112) == 5 && World_TestClassBySize(256) == 0 && World_TestClassBySize(48) == 0;
        printf("%s cbuffer classes by size\n", ok ? "PASS" : "FAIL"); fails += !ok;
        Lighting_TestSet(1, 1, 1);
        float g[220], h[220]; for (int i = 0; i < 220; i++) g[i] = 0.3f + i * 0.01f;
        int bad = 0;
        for (int cls = 2; cls <= 5; cls++) { memcpy(h, g, sizeof(g)); World_TestNamed(cls, h); bad += memcmp(g, h, sizeof(g)) != 0; }
        printf("%s named cbuffers unchanged at defaults\n", bad ? "FAIL" : "PASS"); fails += bad != 0;
        WorldParams w = WorldDefaults(); w.volFog = 2; w.shadowContrast = 2; w.waterBump = 2; w.waterSun = 2; w.flare = 2; World_Set(w);
        struct { int cls; int offs[16]; int n; } cs[] = {{2, {196, 208, 212, 216, 224, 228, 232, 240, 244, 248}, 1}, {3, {240}, 1}, {4, {4, 368, 372, 376}, 4}, {5, {64, 68, 72}, 3}};
        for (auto& c : cs) {
            memcpy(h, g, sizeof(g)); World_TestNamed(c.cls, h);
            int wrong = 0;
            for (int i = 0; i < 220; i++) {
                bool hit = false; for (int k = 0; k < 16 && (k == 0 || c.offs[k]); k++) if (c.offs[k] / 4 == i) hit = true;
                float want = (hit && (c.cls != 2 || i == 196 / 4)) ? g[i] * 2 : g[i];   // volfog tint stays 1 here
                if (fabsf(h[i] - want) > 1e-6f) wrong++;
            }
            printf("%s named class %d scaling (%d wrong)\n", wrong ? "FAIL" : "PASS", c.cls, wrong); fails += wrong != 0;
        }
        World_Set(WorldDefaults());
    }
    {   // [World] ini round trip: keys written like the panel's Save are read back at load
        char tmp[MAX_PATH], old[MAX_PATH]; GetTempPathA(MAX_PATH, tmp); strcat_s(tmp, "ac4gfx_world_test.ini"); strcpy_s(old, g_ini); strcpy_s(g_ini, tmp);
        DeleteFileA(tmp);
        WritePrivateProfileStringA("World", "FogDensity", "2.500", tmp); WritePrivateProfileStringA("World", "ShadowContrast", "1.700", tmp);
        WritePrivateProfileStringA("World", "TimeOfDay", "1", tmp); WritePrivateProfileStringA("World", "TodSun", "1.100,0.900,0.500", tmp);
        WritePrivateProfileStringA("World", "LensFlare", "0.250", tmp);
        World_TestLoadIni(); WorldParams w; World_Get(&w);
        bool ok = fabsf(w.fogDensity - 2.5f) < 1e-5f && fabsf(w.shadowContrast - 1.7f) < 1e-5f && w.todOn == 1 && fabsf(w.todSun[2] - 0.5f) < 1e-5f
                  && fabsf(w.flare - 0.25f) < 1e-5f && w.fogStart == 1 && w.waterSun == 1;
        printf("%s [World] ini read back\n", ok ? "PASS" : "FAIL"); fails += !ok;
        DeleteFileA(tmp); strcpy_s(g_ini, old); World_Set(WorldDefaults());
    }
    printf(fails ? "TEST FAIL\n" : "TEST PASS\n"); return fails;
}
