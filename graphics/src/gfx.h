// Shared state between the AC4Gfx modules (overlay <-> shaders / lighting / switches).
#pragma once
#include <cstddef>
struct TmParams {
    int enabled, mode;
    float exposure, whitePoint, contrast, saturation, lutMix, colourMix, gamma, blacks;
    // final-image extras (composite.hlsl; neutral values compile them out, so Mode 0 stays exact)
    float bloom, sharpen, vignette, temperature, tint, vibrance, lift, gain;
};
// every float of TmParams: ini key, offset, default. Shared by ini load/save, presets and the shader defines (TM_<key>).
struct TmField { const char* key; size_t off; float def; };
static const TmField kTmFields[] = {
    {"Exposure", offsetof(TmParams, exposure), -0.1f}, {"WhitePoint", offsetof(TmParams, whitePoint), 6.0f},
    {"Contrast", offsetof(TmParams, contrast), 1.05f}, {"Saturation", offsetof(TmParams, saturation), 1.0f},
    {"LutMix", offsetof(TmParams, lutMix), 0.0f},     {"ColourMix", offsetof(TmParams, colourMix), 1.0f},
    {"Gamma", offsetof(TmParams, gamma), 2.2f},       {"Blacks", offsetof(TmParams, blacks), 0.01f},
    {"Bloom", offsetof(TmParams, bloom), 1.0f},       {"Sharpen", offsetof(TmParams, sharpen), 0.0f},
    {"Vignette", offsetof(TmParams, vignette), 0.0f}, {"Temperature", offsetof(TmParams, temperature), 0.0f},
    {"Tint", offsetof(TmParams, tint), 0.0f},         {"Vibrance", offsetof(TmParams, vibrance), 0.0f},
    {"Lift", offsetof(TmParams, lift), 0.0f},         {"Gain", offsetof(TmParams, gain), 1.0f},
};
static const int kNTm = sizeof(kTmFields) / sizeof(kTmFields[0]);
inline float& TmF(TmParams& t, int i) { return *(float*)((char*)&t + kTmFields[i].off); }
inline float TmF(const TmParams& t, int i) { return *(const float*)((const char*)&t + kTmFields[i].off); }
inline TmParams TmDefaults() { TmParams t{}; t.enabled = 1; t.mode = 1; for (int i = 0; i < kNTm; i++) TmF(t, i) = kTmFields[i].def; return t; }
struct LightParams { int on; float sun, sunT[3], amb, ambT[3], fog, fogT[3]; };
// World controls: scale the engine's own constants on upload (lighting.cpp has the evidence for each offset).
struct WorldParams {
    int on;
    float fogStart, fogDensity, fogHeight;      // distance/height fog: $Globals g_FogParams @592 (x start, y end, w falloff)
    float volFog, volFogT[3];                   // volumetric fog: VolumetricFogConstants m_FogValue @196, colours @208/224/240
    float shadowContrast;                       // ShadowConsts m_ShadowContrast.x @240
    float flare;                                // LensFlareConsts m_ColorMul @64
    float waterSun, waterBump;                  // OceanConsts m_OceanSunColor @368, m_Bumpiness @4
    int todOn;                                  // time of day: extra multipliers by sun height (day / dusk / night)
    float todSun[3], todFill[3], todFog[3];
};
inline WorldParams WorldDefaults() { WorldParams w{}; w.on = 1; w.fogStart = w.fogDensity = w.fogHeight = 1; w.volFog = 1;
    w.volFogT[0] = w.volFogT[1] = w.volFogT[2] = 1; w.shadowContrast = 1; w.flare = 1; w.waterSun = w.waterBump = 1; w.todOn = 0;
    for (int i = 0; i < 3; i++) w.todSun[i] = w.todFill[i] = w.todFog[i] = 1; return w; }
void World_Get(WorldParams* out);
void World_Set(const WorldParams& p);
struct WorldStats { float sunHeight, wDay, wDusk, wNight; long up[5]; };   // up: globals, volfog, shadows, ocean, flare per s
void World_Stats(WorldStats* out);

void Shaders_GetTm(TmParams* out);
void Shaders_SetTm(const TmParams& p);      // queues a background recompile (debounced)
void Shaders_SaveIni();
void Lighting_Get(LightParams* out);
void Lighting_Set(const LightParams& p);     // applied from the next constant-buffer upload
void Lighting_SaveIni();
int  Switches_Count();
const char* Switches_Name(int i);
int  Switches_Get(int i);                    // -1 game value, 0 off, 1 on
int  Switches_GameValue(int i);              // last value seen in the engine (-1 unknown)
void Switches_Set(int i, int v);
void Switches_SaveIni();
struct AC4ModsUi;
bool Gfx_HostPanel(const AC4ModsUi* ui);       // draws the panel in the Community Patches window (overlay.cpp)
const char* Switches_CpLabel(int i);        // non-null: Community Patches Graphics.dll owns this byte (its label)
bool Gfx_PanelVisible();
void Overlay_InstallEarly();                 // DllMain: IAT CreateDXGIFactory1
void Overlay_Start();                        // DllMain: DirectInput hooks thread
void Shaders_Status(char* out, int n, int* busy);
void Lighting_Seen(float* out24);           // game values: Sun, ShadowedSun, Ambient0, SH.R, Fog, Dir0 (float4 each)

// Sunlight rework (sunlight.cpp, shaders/sunlight.hlsl): replaces the game's shadow/ambient start pass and its deferred sun pass.
struct SunParams { int enabled; float v[32]; };   // v[i] <-> kSunFields[i] (sunlight_table.h)
void Sun_Get(SunParams* out);
void Sun_Set(const SunParams& p);
void Sun_Defaults(SunParams* out);
void Sun_LoadIni();
void Sun_Toggle();
void Sun_Poll();
void Sun_Status(char* out, int n, int* busy);

// Ray-marched clouds (clouds.cpp, shaders/clouds.hlsl): replaces the sky dome material.
static const int kNSky = 13;
struct SkyParams { int enabled; float v[kNSky]; };   // v[i] <-> kSkyFields[i]
struct SkyField { const char* key; float def, lo, hi; const char* help; };
extern const SkyField kSkyFields[kNSky];
void Sky_Get(SkyParams* out);
void Sky_Set(const SkyParams& p);
void Sky_Defaults(SkyParams* out);
void Sky_LoadIni();
void Sky_Toggle();
void Sky_Poll();
void Sky_Status(char* out, int n);
