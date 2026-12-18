// [AC4Main] Loads the [World] section (fog, volumetric fog, shadows, water, lens flare, time of day).
// AC4Gfx saves [World] into presets, but overlay.cpp LoadState (used by preset Load) reads only Tonemap/Lighting/
// Switches. bf-gfx f62dd2c fixed startup / hot-reload / Revert in lighting.cpp; preset Load is still patched here
// (sync.ps1 'loadstate-world', optional: skipped automatically if that line changes upstream).
// Missing keys keep the value passed in, so older presets without [World] leave the world settings as they are.
#include <windows.h>
#include <cstdio>
#include <cstdlib>
#include "gfx.h"

static void RdF(const char* path, const char* k, float* v) {
    char b[64]; GetPrivateProfileStringA("World", k, "", b, sizeof b, path);
    if (b[0]) *v = (float)atof(b);
}
static void RdV(const char* path, const char* k, float* v) {
    char b[96]; GetPrivateProfileStringA("World", k, "", b, sizeof b, path);
    float x, y, z; if (b[0] && sscanf_s(b, "%f,%f,%f", &x, &y, &z) == 3) { v[0] = x; v[1] = y; v[2] = z; }
}
static void RdI(const char* path, const char* k, int* v) {
    char b[16]; GetPrivateProfileStringA("World", k, "", b, sizeof b, path);
    if (b[0]) *v = atoi(b) ? 1 : 0;
}
WorldParams AC4Main_LoadWorld(const char* path, WorldParams w) {
    RdI(path, "Enabled", &w.on);
    RdF(path, "FogStart", &w.fogStart); RdF(path, "FogDensity", &w.fogDensity); RdF(path, "FogHeight", &w.fogHeight);
    RdF(path, "VolumetricFog", &w.volFog); RdV(path, "VolumetricFogTint", w.volFogT);
    RdF(path, "ShadowContrast", &w.shadowContrast); RdF(path, "LensFlare", &w.flare);
    RdF(path, "WaterSun", &w.waterSun); RdF(path, "WaterBumpiness", &w.waterBump);
    RdI(path, "TimeOfDay", &w.todOn);
    RdV(path, "TodSun", w.todSun); RdV(path, "TodFill", w.todFill); RdV(path, "TodFog", w.todFog);
    return w;
}
