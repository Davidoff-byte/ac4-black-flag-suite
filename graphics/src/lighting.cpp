// AC4Gfx G2: scale the frame's lighting inputs on their way to the GPU.
// 682 of 942 game shaders share cbuffer $Globals at b0 with a fixed first 2 KB (data/shaders.json, survey §1):
//   0   g_AmbientCube[3] (float4)        128 g_SunColor          960 g_FogColor       976 g_FogSunBackColor
//   1152 g_DirectLights[2] {float3 dir; float4 color@+16}   1344 g_ShadowedDirect {float3 dir; float4 color@1360}
//   1520/1536/1552 g_LightingIrradianceCoeffsR/G/B (SH ambient)
// Only that shared region (< 2048) is touched; per-pass data above it differs between shaders.
// A buffer counts as "$Globals" if it is bound at PS or VS slot 0 and is >= 1584 bytes.
// Writes go to the mapped GPU memory / a temp copy, never to the engine's own CPU data, so nothing compounds.
#include <windows.h>
#include <d3d11.h>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <cstdlib>

void Log(const char* fmt, ...);
extern char g_ini[MAX_PATH];

typedef void(__stdcall* SetCB_t)(ID3D11DeviceContext*, UINT, UINT, ID3D11Buffer* const*);
typedef HRESULT(__stdcall* Map_t)(ID3D11DeviceContext*, ID3D11Resource*, UINT, D3D11_MAP, UINT, D3D11_MAPPED_SUBRESOURCE*);
typedef void(__stdcall* Unmap_t)(ID3D11DeviceContext*, ID3D11Resource*, UINT);
typedef void(__stdcall* UpdSub_t)(ID3D11DeviceContext*, ID3D11Resource*, UINT, const D3D11_BOX*, const void*, UINT, UINT);

struct CtxHooks { void** vt; SetCB_t vsSetCB, psSetCB; Map_t map; Unmap_t unmap; UpdSub_t upd; };
static CtxHooks g_h[2];   // [0] immediate, [1] deferred (same table if the vtables match)

// ---- tiny open-addressing set of known $Globals buffers + pending maps ----
static const int HS = 1024;
static ID3D11Buffer* volatile g_glob[HS];
static SRWLOCK g_mapLock = SRWLOCK_INIT;
// Keyed by (context, resource): with Community Patches' Performance module the game records on deferred contexts from
// several worker threads, and the same dynamic buffer can be mapped on two contexts at once (each gets its own pData).
struct Pend { ID3D11DeviceContext* c; ID3D11Resource* r; void* p; int cls; };
static Pend g_pend[64];

static bool IsGlobals(ID3D11Resource* r) {
    uintptr_t h = ((uintptr_t)r >> 4) % HS;
    for (int i = 0; i < HS; i++) { ID3D11Buffer* b = g_glob[(h + i) % HS]; if (!b) return false; if ((void*)b == (void*)r) return true; }
    return false;
}
static void NoteBound(ID3D11Buffer* b) {
    if (!b || IsGlobals(b)) return;
    D3D11_BUFFER_DESC d; b->GetDesc(&d);
    if (!(d.BindFlags & D3D11_BIND_CONSTANT_BUFFER) || d.ByteWidth < 1584) return;
    uintptr_t h = ((uintptr_t)b >> 4) % HS;
    for (int i = 0; i < HS; i++) {
        if (InterlockedCompareExchangePointer((PVOID volatile*)&g_glob[(h + i) % HS], b, nullptr) == nullptr) {
            static LONG n; LONG k = InterlockedIncrement(&n);
            if (k <= 8) Log("[light] $Globals buffer #%ld: %p, %u bytes, usage %d", k, (void*)b, d.ByteWidth, (int)d.Usage);
            return;
        }
        if (g_glob[(h + i) % HS] == b) return;
    }
}

// ---- parameters ----
#include "gfx.h"
typedef LightParams Params;
static Params g_p = {1, 1, {1, 1, 1}, 1, {1, 1, 1}, 1, {1, 1, 1}};
static volatile LONG g_on = 1;
static float IniF(const char* k, float d) {
    char b[64], def[32]; sprintf_s(def, "%g", d);
    GetPrivateProfileStringA("Lighting", k, def, b, 64, g_ini); return (float)atof(b);
}
static void IniV(const char* k, float* v) {
    char b[96]; GetPrivateProfileStringA("Lighting", k, "1,1,1", b, 96, g_ini);
    float x = 1, y = 1, z = 1; if (sscanf_s(b, "%f,%f,%f", &x, &y, &z) == 3) { v[0] = x; v[1] = y; v[2] = z; }
}
static void World_LoadIni();
void Lighting_LoadIni() {
    World_LoadIni();   // [World] lives in the same reload path (startup, ini hot-reload, panel Revert)
    Params p;
    p.on = GetPrivateProfileIntA("Lighting", "Enabled", 1, g_ini);
    p.sun = IniF("SunStrength", 1); IniV("SunTint", p.sunT);
    p.amb = IniF("AmbientStrength", 1); IniV("AmbientTint", p.ambT);
    p.fog = IniF("FogColorStrength", 1); IniV("FogTint", p.fogT);
    g_p = p; g_on = p.on;
    Log("[light] Enabled=%d Sun=%.2f (%.2f,%.2f,%.2f) Ambient=%.2f (%.2f,%.2f,%.2f) FogColor=%.2f (%.2f,%.2f,%.2f)",
        p.on, p.sun, p.sunT[0], p.sunT[1], p.sunT[2], p.amb, p.ambT[0], p.ambT[1], p.ambT[2], p.fog, p.fogT[0], p.fogT[1], p.fogT[2]);
}
void Lighting_Get(LightParams* o) { *o = g_p; o->on = g_on ? 1 : 0; }
void Lighting_Set(const LightParams& p) { g_p = p; g_on = p.on ? 1 : 0; }
static void WV(const char* k, const float* v) { char b[64]; sprintf_s(b, "%.3f,%.3f,%.3f", v[0], v[1], v[2]); WritePrivateProfileStringA("Lighting", k, b, g_ini); }
static void WL(const char* k, float v) { char b[32]; sprintf_s(b, "%.3f", v); WritePrivateProfileStringA("Lighting", k, b, g_ini); }
void Lighting_SaveIni() {
    LightParams p; Lighting_Get(&p);
    WritePrivateProfileStringA("Lighting", "Enabled", p.on ? "1" : "0", g_ini);
    WL("SunStrength", p.sun); WV("SunTint", p.sunT); WL("AmbientStrength", p.amb); WV("AmbientTint", p.ambT);
    WL("FogColorStrength", p.fog); WV("FogTint", p.fogT);
}
void Lighting_Toggle() { g_on = !g_on; Log("[light] Ctrl+L lighting sliders %s", g_on ? "ON" : "OFF (game values)"); }

// ---- the edit ----
static float g_seen[24]; static volatile LONG g_seenValid, g_uploads;
static void Rgb(float* f, float m, const float* t) { f[0] *= m * t[0]; f[1] *= m * t[1]; f[2] *= m * t[2]; }
// Deferred sun pass (lights land/buildings; the forward SunColor above only reaches water/transparents):
// g_DeferredDirectLight { float3 m_Direction @2080; float4 m_Color @2096 } in the per-pass part of $Globals
// [RDEF of PS 0x2287680; its code: dp3 cb0[130].xyz,N then mul by cb0[131].xyz]. 84 PS read it. Offsets >= 2048 are
// reused by other passes, so it is only touched when the vector at 2080 is unit length AND parallel to one of the
// frame's directional lights (SunDirection @144, DirectLights[0/1].dir @1152/1184, ShadowedDirect.dir @1344).
static volatile LONG g_defHit, g_defMiss;
static float g_defSeen[8];
static bool Parallel(const float* a, const float* b) {
    float la = a[0] * a[0] + a[1] * a[1] + a[2] * a[2], lb = b[0] * b[0] + b[1] * b[1] + b[2] * b[2];
    if (la < 0.98f || la > 1.02f || lb < 0.98f || lb > 1.02f) return false;
    float d = a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
    return d > 0.999f || d < -0.999f;
}
static bool IsDeferredSun(const float* f, UINT bytes) {
    if (bytes < 2112) return false;
    const float* dir = f + 2080 / 4;
    float l = dir[0] * dir[0] + dir[1] * dir[1] + dir[2] * dir[2];
    if (l < 0.98f || l > 1.02f) return false;
    if (Parallel(dir, f + 144 / 4) || Parallel(dir, f + 1152 / 4) || Parallel(dir, f + 1184 / 4) || Parallel(dir, f + 1344 / 4)) {
        InterlockedIncrement(&g_defHit); memcpy(g_defSeen, dir, 32); return true;
    }
    InterlockedIncrement(&g_defMiss); return false;
}

static volatile LONG g_szN[64]; static volatile UINT g_szW[64];   // constant-buffer upload sizes (diagnostic)
// ---- world controls (fog, volumetric fog, shadows, water, lens flare, time of day) ----
// Evidence (RDEF + disassembly of the game's own shaders, tools/cbuse.py and data/dis_*.txt):
//  g_FogParams @592 ($Globals, shared part): PS 0x1e97ab8 / VS 0x2374d18: fog = curve(saturate((dist - x)/(y - x)))
//      * height term using z (base) and w (falloff). So x = start distance, y = full-fog distance, w = height falloff.
//  VolumetricFogConstants (cbuffer, 880 B): m_FogValue @196 multiplies the fog opacity (PS 0x2589398:
//      mul_sat r0.w, r0.w, cb2[12].y); m_FogColor/SunOpposite/Ambient @208/224/240 feed the injected colour (CS 0x23a7848).
//  ShadowConsts (320 B): m_ShadowContrast.x @240: shadow = saturate(pcf*C - (C-1)/2) (PS 0x1ed12f0 lines 521-524),
//      so C > 1 = harder edges / darker, C < 1 = softer and lighter.
//  OceanConsts (496 B): m_Bumpiness @4, m_OceanSunColor @368 (rgb multiplied in PS 0x22c8c58).
//  LensFlareConsts (112 B): m_ColorMul @64 (4 of the 5 flare shaders read it).
//  Named cbuffers are recognised by ByteWidth: 112/320/496/880 are unique among the 942 shaders' cbuffer sizes
//  (tools: shaders.json). Live counts per class are shown in the panel so a wrong guess is visible.
static WorldParams g_w = WorldDefaults();
static volatile LONG g_upW[5];
static float g_sunH = 0, g_wt[3] = {1, 0, 0};
void World_Get(WorldParams* o) { *o = g_w; }
// [World] keys: the same names the panel's Save / presets write (overlay.cpp SaveState).
static float WIniF(const char* k, float d) { char b[64], def[32]; sprintf_s(def, "%g", d); GetPrivateProfileStringA("World", k, def, b, 64, g_ini); return (float)atof(b); }
static void WIniV(const char* k, float* v) { char b[96]; GetPrivateProfileStringA("World", k, "1,1,1", b, 96, g_ini);
    float x = 1, y = 1, z = 1; if (sscanf_s(b, "%f,%f,%f", &x, &y, &z) == 3) { v[0] = x; v[1] = y; v[2] = z; } }
static void World_LoadIni() {
    WorldParams w = WorldDefaults();
    w.on = GetPrivateProfileIntA("World", "Enabled", 1, g_ini) ? 1 : 0;
    w.fogStart = WIniF("FogStart", 1); w.fogDensity = WIniF("FogDensity", 1); w.fogHeight = WIniF("FogHeight", 1);
    w.volFog = WIniF("VolumetricFog", 1); WIniV("VolumetricFogTint", w.volFogT);
    w.shadowContrast = WIniF("ShadowContrast", 1); w.flare = WIniF("LensFlare", 1);
    w.waterSun = WIniF("WaterSun", 1); w.waterBump = WIniF("WaterBumpiness", 1);
    w.todOn = GetPrivateProfileIntA("World", "TimeOfDay", 0, g_ini) ? 1 : 0;
    WIniV("TodSun", w.todSun); WIniV("TodFill", w.todFill); WIniV("TodFog", w.todFog);
    g_w = w;
    Log("[world] ini Enabled=%d FogStart=%.2f FogDensity=%.2f FogHeight=%.2f VolFog=%.2f Shadow=%.2f Flare=%.2f WaterSun=%.2f WaterBump=%.2f TimeOfDay=%d",
        w.on, w.fogStart, w.fogDensity, w.fogHeight, w.volFog, w.shadowContrast, w.flare, w.waterSun, w.waterBump, w.todOn);
}
void World_Set(const WorldParams& p) { g_w = p; }
static LONG g_upShown[5];
void World_Stats(WorldStats* o) { o->sunHeight = g_sunH; o->wDay = g_wt[0]; o->wDusk = g_wt[1]; o->wNight = g_wt[2]; for (int i = 0; i < 5; i++) o->up[i] = g_upShown[i]; }
static float Smooth(float a, float b, float x) { float t = (x - a) / (b - a); t = t < 0 ? 0 : t > 1 ? 1 : t; return t * t * (3 - 2 * t); }
enum { CB_NONE = 0, CB_GLOBALS = 1, CB_VOLFOG, CB_SHADOWS, CB_OCEAN, CB_FLARE };
static int ClassBySize(UINT n) { return n == 880 ? CB_VOLFOG : n == 320 ? CB_SHADOWS : n == 496 ? CB_OCEAN : n == 112 ? CB_FLARE : CB_NONE; }
static void EditNamed(int cls, float* f) {
    InterlockedIncrement(&g_upW[cls - 1]);
    const WorldParams w = g_w;
    if (!w.on) return;
    switch (cls) {
    case CB_VOLFOG:
        f[196 / 4] *= w.volFog;
        for (int o = 208; o <= 240; o += 16) { f[o / 4] *= w.volFogT[0]; f[o / 4 + 1] *= w.volFogT[1]; f[o / 4 + 2] *= w.volFogT[2]; }
        break;
    case CB_SHADOWS: f[240 / 4] *= w.shadowContrast; break;
    case CB_OCEAN: f[4 / 4] *= w.waterBump; f[368 / 4] *= w.waterSun; f[368 / 4 + 1] *= w.waterSun; f[368 / 4 + 2] *= w.waterSun; break;
    case CB_FLARE: f[64 / 4] *= w.flare; f[64 / 4 + 1] *= w.flare; f[64 / 4 + 2] *= w.flare; break;
    }
}
static void EditWorldGlobals(float* f) {
    // time of day from the sun's height: g_SunDirection.z (fog shaders use .z as up). Sign not proven: the panel shows it.
    const float* sd = f + 144 / 4;
    float len2 = sd[0] * sd[0] + sd[1] * sd[1] + sd[2] * sd[2];
    if (len2 > 0.98f && len2 < 1.02f) {   // passes without a sun (UI, post) carry 0 here: keep the last scene value
    float h = sd[2];
    g_sunH = h;
    float day = Smooth(0.05f, 0.30f, h), night = Smooth(0.0f, -0.20f, h), dusk = 1 - day - night; if (dusk < 0) dusk = 0;
    g_wt[0] = day; g_wt[1] = dusk; g_wt[2] = night;
    }
    const WorldParams w = g_w;
    if (!w.on) return;
    float* fp = f + 592 / 4;
    if (w.fogStart != 1 || w.fogDensity != 1) {
        float x = fp[0], y = fp[1];
        float nx = x * w.fogStart, span = (y - x) / (w.fogDensity > 0.01f ? w.fogDensity : 0.01f);
        fp[0] = nx; fp[1] = nx + span;
    }
    fp[3] *= w.fogHeight;
}
static void TodMul(float* sun, float* fill, float* fog) {
    const WorldParams w = g_w;
    if (!w.on || !w.todOn) { *sun = *fill = *fog = 1; return; }
    *sun = g_wt[0] * w.todSun[0] + g_wt[1] * w.todSun[1] + g_wt[2] * w.todSun[2];
    *fill = g_wt[0] * w.todFill[0] + g_wt[1] * w.todFill[1] + g_wt[2] * w.todFill[2];
    *fog = g_wt[0] * w.todFog[0] + g_wt[1] * w.todFog[1] + g_wt[2] * w.todFog[2];
}

static void Edit(uint8_t* b, UINT bytes) {
    if (bytes < 1584) return;
    InterlockedIncrement(&g_uploads);
    float* f = (float*)b;
    if (!g_seenValid || (GetTickCount() & 0x3FF) < 20) {   // keep a recent sample of the game's own values
        memcpy(g_seen + 0, f + 128 / 4, 16);    // SunColor
        memcpy(g_seen + 4, f + 1360 / 4, 16);   // ShadowedDirect.color
        memcpy(g_seen + 8, f + 0, 16);          // AmbientCube[0]
        memcpy(g_seen + 12, f + 1520 / 4, 16);  // SH R
        memcpy(g_seen + 16, f + 960 / 4, 16);   // FogColor
        memcpy(g_seen + 20, f + 1168 / 4, 16);  // DirectLights[0].color
        g_seenValid = 1;
    }
    const bool defSun = IsDeferredSun(f, bytes);
    InterlockedIncrement(&g_upW[0]);
    EditWorldGlobals(f);
    if (!g_on) return;
    Params p = g_p;
    {   float ts, tf, tg; TodMul(&ts, &tf, &tg); p.sun *= ts; p.amb *= tf; p.fog *= tg; }
    if (p.sun != 1 || p.sunT[0] != 1 || p.sunT[1] != 1 || p.sunT[2] != 1) {
        if (defSun) Rgb(f + 2096 / 4, p.sun, p.sunT);
        Rgb(f + 128 / 4, p.sun, p.sunT);
        Rgb(f + 1360 / 4, p.sun, p.sunT);
        Rgb(f + 1168 / 4, p.sun, p.sunT); Rgb(f + 1200 / 4, p.sun, p.sunT);
    }
    if (p.amb != 1 || p.ambT[0] != 1 || p.ambT[1] != 1 || p.ambT[2] != 1) {
        for (int i = 0; i < 3; i++) Rgb(f + i * 4, p.amb, p.ambT);
        for (int c = 0; c < 3; c++) { float m = p.amb * p.ambT[c]; float* s = f + (1520 + 16 * c) / 4; s[0] *= m; s[1] *= m; s[2] *= m; s[3] *= m; }
    }
    if (p.fog != 1 || p.fogT[0] != 1 || p.fogT[1] != 1 || p.fogT[2] != 1) {
        Rgb(f + 960 / 4, p.fog, p.fogT); Rgb(f + 976 / 4, p.fog, p.fogT);
    }
}

void Lighting_Seen(float* o) { memcpy(o, g_seen, sizeof(g_seen)); }

void Lighting_Poll() {   // once per second, game thread
    static int n;
    for (int i = 0; i < 5; i++) g_upShown[i] = InterlockedExchange(&g_upW[i], 0);
    if (n < 8 || (n % 30) == 0)
        Log("[world] uploads/s globals %ld volfog %ld shadows %ld ocean %ld flare %ld | sun height %.3f (day %.2f dusk %.2f night %.2f)",
            g_upShown[0], g_upShown[1], g_upShown[2], g_upShown[3], g_upShown[4], g_sunH, g_wt[0], g_wt[1], g_wt[2]);
    if (n == 20 || n == 60 || (n % 120) == 0) {   // which constant-buffer sizes the game uploads (named-cbuffer check)
        char b[1200]; int q = sprintf_s(b, "[world] cbuffer upload sizes (bytes:count since last):");
        for (int i = 0; i < 64; i++) if (g_szW[i]) q += sprintf_s(b + q, sizeof(b) - q, " %u:%ld", g_szW[i], InterlockedExchange(&g_szN[i], 0));
        Log("%s", b);
    }
    LONG up = InterlockedExchange(&g_uploads, 0);
    if (n < 8 || (n % 30) == 0) {
        float* s = g_seen;
        Log("[light] uploads/s %ld | game: Sun %.3f %.3f %.3f | ShadowedSun %.3f %.3f %.3f | Ambient0 %.3f %.3f %.3f | SH.R %.3f %.3f %.3f %.3f | Fog %.3f %.3f %.3f | Dir0 %.3f %.3f %.3f",
            up, s[0], s[1], s[2], s[4], s[5], s[6], s[8], s[9], s[10], s[12], s[13], s[14], s[15], s[16], s[17], s[18], s[20], s[21], s[22]);
        Log("[light] deferred sun pass: matched %ld/s, unit-vector-not-a-light %ld/s | dir %.3f %.3f %.3f colour %.3f %.3f %.3f",
            InterlockedExchange(&g_defHit, 0), InterlockedExchange(&g_defMiss, 0), g_defSeen[0], g_defSeen[1], g_defSeen[2], g_defSeen[4], g_defSeen[5], g_defSeen[6]);
    } else { g_defHit = 0; g_defMiss = 0; }
    n++;
}

// ---- hooks ----
static void __stdcall h_VSSetCB0(ID3D11DeviceContext* c, UINT s, UINT n, ID3D11Buffer* const* b) { if (s == 0 && n && b) NoteBound(b[0]); g_h[0].vsSetCB(c, s, n, b); }
static void __stdcall h_PSSetCB0(ID3D11DeviceContext* c, UINT s, UINT n, ID3D11Buffer* const* b) { if (s == 0 && n && b) NoteBound(b[0]); g_h[0].psSetCB(c, s, n, b); }
static void __stdcall h_VSSetCB1(ID3D11DeviceContext* c, UINT s, UINT n, ID3D11Buffer* const* b) { if (s == 0 && n && b) NoteBound(b[0]); g_h[1].vsSetCB(c, s, n, b); }
static void __stdcall h_PSSetCB1(ID3D11DeviceContext* c, UINT s, UINT n, ID3D11Buffer* const* b) { if (s == 0 && n && b) NoteBound(b[0]); g_h[1].psSetCB(c, s, n, b); }

static void NoteSize(UINT n) {
    UINT h = (n / 16) % 64;
    for (int i = 0; i < 64; i++) { UINT k = (h + i) % 64; if (g_szW[k] == n) { InterlockedIncrement(&g_szN[k]); return; }
        if (!g_szW[k] && InterlockedCompareExchange((volatile LONG*)&g_szW[k], (LONG)n, 0) == 0) { InterlockedIncrement(&g_szN[k]); return; } }
}
static int Classify(ID3D11Resource* r) {
    if (IsGlobals(r)) return CB_GLOBALS;
    D3D11_RESOURCE_DIMENSION dim; r->GetType(&dim);
    if (dim != D3D11_RESOURCE_DIMENSION_BUFFER) return CB_NONE;
    D3D11_BUFFER_DESC d; ((ID3D11Buffer*)r)->GetDesc(&d);
    if (!(d.BindFlags & D3D11_BIND_CONSTANT_BUFFER)) return CB_NONE;
    NoteSize(d.ByteWidth);
    return ClassBySize(d.ByteWidth);
}
static HRESULT MapX(int k, ID3D11DeviceContext* c, ID3D11Resource* r, UINT sub, D3D11_MAP t, UINT fl, D3D11_MAPPED_SUBRESOURCE* m) {
    HRESULT hr = g_h[k].map(c, r, sub, t, fl, m);
    int cls = 0;
    if (SUCCEEDED(hr) && m && (t == D3D11_MAP_WRITE_DISCARD || t == D3D11_MAP_WRITE) && (cls = Classify(r)) != 0) {
        AcquireSRWLockExclusive(&g_mapLock);
        for (int i = 0; i < 64; i++) if (!g_pend[i].r) { g_pend[i].c = c; g_pend[i].r = r; g_pend[i].p = m->pData; g_pend[i].cls = cls; break; }
        ReleaseSRWLockExclusive(&g_mapLock);
    }
    return hr;
}
static void UnmapX(int k, ID3D11DeviceContext* c, ID3D11Resource* r, UINT sub) {
    void* p = nullptr; int cls = 0;
    AcquireSRWLockExclusive(&g_mapLock);
    for (int i = 0; i < 64; i++) if (g_pend[i].r == r && g_pend[i].c == c) { p = g_pend[i].p; cls = g_pend[i].cls; g_pend[i].r = nullptr; break; }
    ReleaseSRWLockExclusive(&g_mapLock);
    if (p) {
        if (cls == CB_GLOBALS) { D3D11_BUFFER_DESC d; ((ID3D11Buffer*)r)->GetDesc(&d); Edit((uint8_t*)p, d.ByteWidth); }
        else EditNamed(cls, (float*)p);
    }
    g_h[k].unmap(c, r, sub);
}
static void UpdX(int k, ID3D11DeviceContext* c, ID3D11Resource* r, UINT sub, const D3D11_BOX* box, const void* src, UINT rp, UINT dp) {
    int cls;
    if (src && !box && (cls = Classify(r)) != 0) {
        D3D11_BUFFER_DESC d; ((ID3D11Buffer*)r)->GetDesc(&d);
        if (d.ByteWidth <= 8192) {
            alignas(16) uint8_t tmp[8192];
            memcpy(tmp, src, d.ByteWidth);
            if (cls == CB_GLOBALS) Edit(tmp, d.ByteWidth); else EditNamed(cls, (float*)tmp);
            g_h[k].upd(c, r, sub, box, tmp, rp, dp);
            return;
        }
    }
    g_h[k].upd(c, r, sub, box, src, rp, dp);
}
static HRESULT __stdcall h_Map0(ID3D11DeviceContext* c, ID3D11Resource* r, UINT s, D3D11_MAP t, UINT f, D3D11_MAPPED_SUBRESOURCE* m) { return MapX(0, c, r, s, t, f, m); }
static HRESULT __stdcall h_Map1(ID3D11DeviceContext* c, ID3D11Resource* r, UINT s, D3D11_MAP t, UINT f, D3D11_MAPPED_SUBRESOURCE* m) { return MapX(1, c, r, s, t, f, m); }
static void __stdcall h_Unmap0(ID3D11DeviceContext* c, ID3D11Resource* r, UINT s) { UnmapX(0, c, r, s); }
static void __stdcall h_Unmap1(ID3D11DeviceContext* c, ID3D11Resource* r, UINT s) { UnmapX(1, c, r, s); }
static void __stdcall h_Upd0(ID3D11DeviceContext* c, ID3D11Resource* r, UINT s, const D3D11_BOX* b, const void* p, UINT rp, UINT dp) { UpdX(0, c, r, s, b, p, rp, dp); }
static void __stdcall h_Upd1(ID3D11DeviceContext* c, ID3D11Resource* r, UINT s, const D3D11_BOX* b, const void* p, UINT rp, UINT dp) { UpdX(1, c, r, s, b, p, rp, dp); }

static void Patch(void** vt, int i, void* fn) {
    DWORD old; VirtualProtect(&vt[i], 4, PAGE_EXECUTE_READWRITE, &old); vt[i] = fn; VirtualProtect(&vt[i], 4, old, &old);
}
// k = 0 immediate, 1 deferred. Called once per distinct vtable from shaders.cpp's device/context hooks.
void Lighting_PatchContext(void** vt, int k) {
    CtxHooks& h = g_h[k];
    h.vt = vt;
    h.vsSetCB = (SetCB_t)vt[7]; h.map = (Map_t)vt[14]; h.unmap = (Unmap_t)vt[15]; h.psSetCB = (SetCB_t)vt[16]; h.upd = (UpdSub_t)vt[48];
    Patch(vt, 7, k ? (void*)&h_VSSetCB1 : (void*)&h_VSSetCB0);
    Patch(vt, 14, k ? (void*)&h_Map1 : (void*)&h_Map0);
    Patch(vt, 15, k ? (void*)&h_Unmap1 : (void*)&h_Unmap0);
    Patch(vt, 16, k ? (void*)&h_PSSetCB1 : (void*)&h_PSSetCB0);
    Patch(vt, 48, k ? (void*)&h_Upd1 : (void*)&h_Upd0);
    Log("[light] context vt %p hooked (%s): VSSetConstantBuffers, Map, Unmap, PSSetConstantBuffers, UpdateSubresource", (void*)vt, k ? "deferred" : "immediate");
}

#ifdef AC4GFX_TEST   // tools/test_lighting.cpp
void World_TestNamed(int cls, float* f) { EditNamed(cls, f); }
void World_TestLoadIni() { World_LoadIni(); }
int World_TestClassBySize(UINT n) { return ClassBySize(n); }
void Lighting_TestEdit(uint8_t* b, UINT n) { Edit(b, n); }
void Lighting_TestSet(float sun, float amb, float fog) { g_p.sun = sun; g_p.amb = amb; g_p.fog = fog; g_on = 1; }
#endif
