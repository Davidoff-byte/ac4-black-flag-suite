// Ray-marched clouds: replaces the sky dome material's pixel shader (MSC_Sky_01, found in the forge by tools/sky_dump.py)
// with shaders/clouds.hlsl, and marches a sky map with a compute shader right before the dome is drawn, so the game's own
// constants (sun, time of day, storm blend, eye) and colour ramp are the ones bound for that draw.
// The shaders come from game data, not the exe, so they are recognised by their DXBC checksum.
#include <windows.h>
#include <d3d11.h>
#include <d3dcompiler.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdint>
#include <cmath>
#include "gfx.h"
#include "clouds_table.h"
void Log(const char* fmt, ...);
extern char g_dir[MAX_PATH];
extern char g_ini[MAX_PATH];
struct SkyVar { uint32_t sum[4]; uint32_t len; int out4, alpha, dissolve; const char* id; };
static const SkyVar kV[] = {
    {{0xCAC285AE, 0xDA34D9A9, 0xF2796507, 0x0E3D240E}, 6516, 1, 1, 1, "36"},
    {{0x5BA95A36, 0x22395639, 0x1CC6D5C4, 0xFCF4660B}, 6240, 1, 1, 0, "39"},
    {{0x5653B1D7, 0x8DC538F9, 0xE821406E, 0x48D580B0}, 6240, 1, 0, 0, "40"},
    {{0xB8B1E342, 0xE6CFAD0E, 0x73F47352, 0xDA8C97FA}, 6516, 1, 0, 1, "42"},
    {{0xF2792D80, 0x1FE47914, 0xD4D82A11, 0x598FDF52}, 5576, 0, 1, 0, "43"},
};
static const int NV = sizeof(kV) / sizeof(kV[0]), MAP = 3072, CYCLE = 128;   // map size, frames per map
static_assert(sizeof(SkyParams::v) / sizeof(float) == kNSky, "SkyParams size");
struct Slot { ID3D11PixelShader* volatile game; ID3D11PixelShader* volatile rep; volatile LONG binds; };
static Slot g_s[NV]; static SkyParams g_p; static SRWLOCK g_lock = SRWLOCK_INIT; static ID3D11Device* g_dev;
typedef HRESULT(__stdcall* CreatePS_t)(ID3D11Device*, const void*, SIZE_T, ID3D11ClassLinkage*, ID3D11PixelShader**);
static CreatePS_t g_createPS;
static ID3D11ComputeShader *volatile g_march, *g_n1, *g_n2, *g_gradCs; static volatile LONG g_state;   // 0 idle, 1 compiling, 2 shaders ready, 3 failed
struct Cb { float a[4], b[4], c[4]; UINT d[4]; float e[4], f[4], g[4]; };
struct Res { ID3D11Texture2D* t; ID3D11Texture3D* v; ID3D11UnorderedAccessView* u; ID3D11ShaderResourceView* s; };
static Res g_map[3], g_dist[3], g_grad, g_base, g_det; static ID3D11Buffer* g_cb; static ID3D11SamplerState *g_wrap, *g_clamp;
static volatile LONG g_built, g_marches, g_valid; static UINT g_frame, g_cycles; static LARGE_INTEGER g_last; static double g_wind[2], g_time;
// g_map: [g_work] is being marched, [g_cur] and [g_prev] are finished and shown. g_org = eye + wind when each was begun.
static int g_prev = 0, g_cur = 1, g_work = 2; static double g_org[3][2]; static float g_evo;
static ID3D11Buffer* g_rb[3]; static UINT g_rbLen; static int g_rbN; static double g_eye[2]; static bool g_eyeOk;
static char g_status[200] = "waiting for the game's sky";
static __declspec(thread) int t_cur = -1;

void Sky_Defaults(SkyParams* o) { o->enabled = 1; for (int i = 0; i < kNSky; i++) o->v[i] = kSkyFields[i].def; }
void Sky_Get(SkyParams* o) { AcquireSRWLockShared(&g_lock); *o = g_p; ReleaseSRWLockShared(&g_lock); }
void Sky_Set(const SkyParams& p) { AcquireSRWLockExclusive(&g_lock); g_p = p; ReleaseSRWLockExclusive(&g_lock); }
void Sky_Toggle() { SkyParams p; Sky_Get(&p); p.enabled = !p.enabled; Sky_Set(p); Log("[sky] Ctrl+U clouds %s", p.enabled ? "ON" : "OFF (game sky)"); }
void Sky_Status(char* o, int n) { strncpy_s(o, n, g_status, _TRUNCATE); }
void Sky_LoadIni() {
    SkyParams p; Sky_Defaults(&p); p.enabled = GetPrivateProfileIntA("Sky", "Enabled", 1, g_ini) ? 1 : 0;
    for (int i = 0; i < kNSky; i++) { char b[64], d[32]; sprintf_s(d, "%g", kSkyFields[i].def); GetPrivateProfileStringA("Sky", kSkyFields[i].key, d, b, 64, g_ini); float v = (float)atof(b); p.v[i] = v < kSkyFields[i].lo ? kSkyFields[i].lo : v > kSkyFields[i].hi ? kSkyFields[i].hi : v; }
    Sky_Set(p); Log("[sky] Enabled=%d Coverage=%.2f Steps=%.0f", p.enabled, p.v[0], p.v[11]);
}

static ID3DBlob* Comp(const char* src, DWORD n, const D3D_SHADER_MACRO* m, const char* prof) {
    static HRESULT(WINAPI * f)(LPCVOID, SIZE_T, LPCSTR, const D3D_SHADER_MACRO*, ID3DInclude*, LPCSTR, LPCSTR, UINT, UINT, ID3DBlob**, ID3DBlob**);
    if (!f) { HMODULE h = LoadLibraryA("d3dcompiler_47.dll"); if (h) *(FARPROC*)&f = GetProcAddress(h, "D3DCompile"); } if (!f) return nullptr;
    ID3DBlob *b = nullptr, *e = nullptr; if (FAILED(f(src, n, "clouds.hlsl", m, nullptr, "main", prof, D3DCOMPILE_OPTIMIZATION_LEVEL2, 0, &b, &e))) { sprintf_s(g_status, "compile FAILED: %.150s", e ? (char*)e->GetBufferPointer() : "?"); Log("[sky] %s", g_status); b = nullptr; }
    if (e) e->Release(); return b;
}
static DWORD WINAPI Build(LPVOID) {
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL); DWORD t0 = GetTickCount(); LONG res = 3;
    char path[MAX_PATH]; sprintf_s(path, "%sshaders\\clouds.hlsl", g_dir); HANDLE h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) { sprintf_s(g_status, "cannot read shaders\\clouds.hlsl"); Log("[sky] %s", g_status); }
    else {
        DWORD n = GetFileSize(h, nullptr), rd = 0; char* src = (char*)malloc(n + 1); ReadFile(h, src, n, &rd, nullptr); CloseHandle(h); bool ok = true;
        ID3D11ComputeShader* cs[4] = {}; const char* def[4][2] = {{"CS_NOISE", "1"}, {"CS_NOISE", "2"}, {"CS_MARCH", "1"}, {"CS_GRAD", "1"}};
        for (int i = 0; i < 4 && ok; i++) { D3D_SHADER_MACRO m[2] = {{def[i][0], def[i][1]}, {}}; ID3DBlob* b = Comp(src, rd, m, "cs_5_0"); ok = b && SUCCEEDED(g_dev->CreateComputeShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &cs[i])); if (b) b->Release(); }
        ID3D11PixelShader* ps[NV] = {};
        for (int i = 0; i < NV && ok; i++) { D3D_SHADER_MACRO m[6] = {{"PS_SKY", "1"}, {"CP_Mode", "1"}, {"OUT4", kV[i].out4 ? "1" : "0"}, {"ALPHA", kV[i].alpha ? "1" : "0"}, {"DISSOLVE", kV[i].dissolve ? "1" : "0"}, {}}; ID3DBlob* b = Comp(src, rd, m, "ps_5_0"); ok = b && SUCCEEDED(g_createPS(g_dev, b->GetBufferPointer(), b->GetBufferSize(), nullptr, &ps[i])); if (b) b->Release(); }
        if (ok) { g_n1 = cs[0]; g_n2 = cs[1]; g_march = cs[2]; g_gradCs = cs[3]; for (int i = 0; i < NV; i++) g_s[i].rep = ps[i]; res = 2; Log("[sky] shaders ready in %lu ms", GetTickCount() - t0); } else if (!strstr(g_status, "FAILED")) { sprintf_s(g_status, "could not create the shaders"); Log("[sky] %s", g_status); }
        free(src);
    }
    InterlockedExchange(&g_state, res); return 0;
}
void Sky_OnCreate(CreatePS_t create, ID3D11Device* dev, const void* code, size_t len, ID3D11PixelShader* ps) {
    for (auto& s : g_s) if (s.game == ps) s.game = nullptr;   // address reused by another shader
    if (len < 20) return; const uint32_t* w = (const uint32_t*)code;
    for (int i = 0; i < NV; i++) if (kV[i].len == len && w[0] == 0x43425844 && !memcmp(w + 1, kV[i].sum, 16)) {
        g_createPS = create; g_dev = dev; g_s[i].game = ps; Log("[sky] game created sky shader %s", kV[i].id);
        if (!InterlockedCompareExchange(&g_state, 1, 0)) { HANDLE h = CreateThread(nullptr, 0, Build, nullptr, 0, nullptr); if (h) CloseHandle(h); }
    }
}
ID3D11PixelShader* Sky_OnBind(ID3D11PixelShader* ps) {
    t_cur = -1; if (!ps || g_state != 2) return ps;
    for (int i = 0; i < NV; i++) if (g_s[i].game == ps) { InterlockedIncrement(&g_s[i].binds); if (!g_p.enabled) return ps; t_cur = i; return g_valid ? (ID3D11PixelShader*)g_s[i].rep : ps; }
    return ps;
}
static bool Create() {   // once, on the render thread
    auto map = [&](Res& r, UINT w = MAP, UINT h = MAP, DXGI_FORMAT f = DXGI_FORMAT_R16G16B16A16_FLOAT) { D3D11_TEXTURE2D_DESC d = {w, h, 1, 1, f, {1, 0}, D3D11_USAGE_DEFAULT, D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_UNORDERED_ACCESS, 0, 0}; return SUCCEEDED(g_dev->CreateTexture2D(&d, nullptr, &r.t)) && SUCCEEDED(g_dev->CreateUnorderedAccessView(r.t, nullptr, &r.u)) && SUCCEEDED(g_dev->CreateShaderResourceView(r.t, nullptr, &r.s)); };
    auto vol = [&](Res& r, UINT n) { D3D11_TEXTURE3D_DESC d = {n, n, n, 1, DXGI_FORMAT_R8G8B8A8_UNORM, D3D11_USAGE_DEFAULT, D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_UNORDERED_ACCESS, 0, 0}; return SUCCEEDED(g_dev->CreateTexture3D(&d, nullptr, &r.v)) && SUCCEEDED(g_dev->CreateUnorderedAccessView(r.v, nullptr, &r.u)) && SUCCEEDED(g_dev->CreateShaderResourceView(r.v, nullptr, &r.s)); };
    D3D11_BUFFER_DESC b = {sizeof(Cb), D3D11_USAGE_DEFAULT, D3D11_BIND_CONSTANT_BUFFER, 0, 0, 0}; D3D11_SAMPLER_DESC s = {D3D11_FILTER_MIN_MAG_MIP_LINEAR, D3D11_TEXTURE_ADDRESS_WRAP, D3D11_TEXTURE_ADDRESS_WRAP, D3D11_TEXTURE_ADDRESS_WRAP, 0, 1, D3D11_COMPARISON_NEVER, {}, 0, D3D11_FLOAT32_MAX}; D3D11_SAMPLER_DESC c = s; c.AddressU = c.AddressV = c.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
    for (auto& r : g_dist) if (!map(r, MAP, MAP, DXGI_FORMAT_R16_FLOAT)) return false;
    return map(g_grad, 128, 256) && map(g_map[0]) && map(g_map[1]) && map(g_map[2]) && vol(g_base, 128) && vol(g_det, 32) && SUCCEEDED(g_dev->CreateBuffer(&b, nullptr, &g_cb)) && SUCCEEDED(g_dev->CreateSamplerState(&s, &g_wrap)) && SUCCEEDED(g_dev->CreateSamplerState(&c, &g_clamp));
}
// The game's constants, a few frames late: the eye (row 40) moves the clouds past us, the rest is for the log.
static void ReadEye(ID3D11DeviceContext* c, ID3D11Buffer* game) {
    if (!game) return; D3D11_BUFFER_DESC d; game->GetDesc(&d); if (d.ByteWidth < 41 * 16) return;
    if (d.ByteWidth != g_rbLen) { for (auto& b : g_rb) { if (b) b->Release(); b = nullptr; } g_rbLen = d.ByteWidth; g_rbN = 0; D3D11_BUFFER_DESC s = {d.ByteWidth, D3D11_USAGE_STAGING, 0, D3D11_CPU_ACCESS_READ, 0, 0}; for (auto& b : g_rb) if (FAILED(g_dev->CreateBuffer(&s, nullptr, &b))) { b = nullptr; return; } }
    for (auto* b : g_rb) if (!b) return;
    D3D11_MAPPED_SUBRESOURCE m; if (g_rbN >= 3) { ID3D11Buffer* b = g_rb[g_rbN % 3]; if (c->Map(b, 0, D3D11_MAP_READ, D3D11_MAP_FLAG_DO_NOT_WAIT, &m) != S_OK) return;   // still busy: keep the last eye
        const float* G = (const float*)m.pData; if (fabsf(G[160]) < 1e6f && fabsf(G[161]) < 1e6f) { g_eye[0] = G[160]; g_eye[1] = G[161]; g_eyeOk = true; }
        static ULONGLONG next; static int n; ULONGLONG t = GetTickCount64(); if (t > next) { next = t + (n++ < 3 ? 5000 : 60000); Log("[sky] game: tint %.2f %.2f %.2f storm %.2f | bias %.2f sat %.2f | time %.3f horizon %.2f | sun %.2f %.2f %.2f dir %.2f %.2f %.2f / %.2f %.2f %.2f | eye %.0f %.0f %.0f", G[12], G[13], G[14], G[15], G[19], G[23], G[25], G[28], G[32], G[33], G[34], G[36], G[37], G[38], G[48], G[49], G[50], G[160], G[161], G[162]); }
        c->Unmap(b, 0); }
    c->CopyResource(g_rb[g_rbN % 3], game); g_rbN++;
}
static void March(ID3D11DeviceContext* c) {
    LARGE_INTEGER now, fq; QueryPerformanceCounter(&now); QueryPerformanceFrequency(&fq); double dt = g_last.QuadPart ? (now.QuadPart - g_last.QuadPart) / (double)fq.QuadPart : 0; if (g_last.QuadPart && dt < 0.004) return;   // a second dome draw in the same frame
    g_last = now; bool fresh = !g_valid || dt > 20; if (dt > 0.5) dt = 0; SkyParams p; Sky_Get(&p); const float* v = p.v; g_wind[0] += v[6] * dt * 0.8; g_wind[1] += v[6] * dt * 0.6; g_time += v[6] * dt;
    // everything the compute stage holds is put back afterwards: the game caches its own state
    ID3D11ComputeShader* os = nullptr; ID3D11ClassInstance* ci[1]; UINT nc = 0; ID3D11ShaderResourceView* ot[4] = {}; ID3D11SamplerState* om[2] = {}; ID3D11Buffer *ob0 = nullptr, *ob13 = nullptr; ID3D11UnorderedAccessView* ou[2] = {};
    c->CSGetShader(&os, ci, &nc); c->CSGetShaderResources(0, 4, ot); c->CSGetSamplers(0, 2, om); c->CSGetConstantBuffers(0, 1, &ob0); c->CSGetConstantBuffers(13, 1, &ob13); c->CSGetUnorderedAccessViews(0, 2, ou);
    ID3D11UnorderedAccessView *nu = nullptr, *nu2[2] = {}; ID3D11ShaderResourceView* lut = nullptr; ID3D11Buffer* game = nullptr; c->PSGetShaderResources(1, 1, &lut); c->PSGetConstantBuffers(0, 1, &game);
    ReadEye(c, game); double org[2] = {g_wind[0] + g_eye[0], g_wind[1] + g_eye[1]};
    static bool had; if (g_eyeOk && !had) { had = true; for (auto& o : g_org) { o[0] += g_eye[0]; o[1] += g_eye[1]; } }   // the eye is only known a few frames in
    if (fabs(org[0] - g_org[g_cur][0]) + fabs(org[1] - g_org[g_cur][1]) > 1500) fresh = true;                              // travelled: new sky at once
    if (!g_marches) { c->CSSetShader(g_n1, nullptr, 0); c->CSSetUnorderedAccessViews(0, 1, &g_base.u, nullptr); c->Dispatch(16, 16, 16); c->CSSetShader(g_n2, nullptr, 0); c->CSSetUnorderedAccessViews(0, 1, &g_det.u, nullptr); c->Dispatch(4, 4, 4); c->CSSetUnorderedAccessViews(0, 1, &nu, nullptr); }
    c->CSSetShader(g_march, nullptr, 0); ID3D11SamplerState* sm[2] = {g_wrap, g_clamp}; c->CSSetSamplers(0, 2, sm); c->CSSetConstantBuffers(0, 1, &game); c->CSSetConstantBuffers(13, 1, &g_cb);
    if (fresh) { g_frame = 0; g_cycles = 0; }
    {   // the painted skies without their clouds: one of the four per frame, all at first
        ID3D11ShaderResourceView* ps[4] = {}; const UINT slot[4] = {0, 2, 4, 5}; for (int i = 0; i < 4; i++) c->PSGetShaderResources(slot[i], 1, &ps[i]);
        c->CSSetShader(g_gradCs, nullptr, 0); c->CSSetShaderResources(0, 4, ps); c->CSSetUnorderedAccessViews(0, 1, &g_grad.u, nullptr); static UINT turn;
        for (int k = fresh ? 4 : 1; k > 0; k--) { Cb q = {}; q.d[0] = turn++ & 3; c->UpdateSubresource(g_cb, 0, nullptr, &q, 0, 0); c->Dispatch(16, 8, 1); }
        c->CSSetUnorderedAccessViews(0, 1, &nu, nullptr); c->CSSetShader(g_march, nullptr, 0); for (auto* x : ps) if (x) x->Release();
    }
    for (int k = fresh ? 2 * CYCLE + 1 : 1; k > 0; k--) {   // the first time: two whole maps at once
        UINT f = g_frame % CYCLE;
        if (!f) {   // the map being marched is finished: show it, reuse the oldest one for the next
            if (g_cycles) { int o = g_prev; g_prev = g_cur; g_cur = g_work; g_work = o; }
            if (g_cycles == 1) g_prev = g_cur == 0 ? 1 : 0, g_work = 3 - g_cur - g_prev, g_org[g_prev][0] = g_org[g_cur][0], g_org[g_prev][1] = g_org[g_cur][1];
            g_cycles++; g_org[g_work][0] = org[0]; g_org[g_work][1] = org[1]; g_evo = (float)(g_time * 0.12);
        }
        auto wrap = [](double x) { return (float)fmod(x, 1.0e6); };
        Cb q = {{v[0], v[1], v[2], v[3]}, {v[4], wrap(g_org[g_work][0]), wrap(g_org[g_work][1]), v[5]}, {v[7], v[8], v[9], v[10]}, {(g_cycles << 6) | (f & 63), MAP, (UINT)v[11], 5}, {1, (float)f / CYCLE, g_evo, v[12]}, {f < 64 ? 0.f : MAP / 16.f},
            {(float)(org[0] - g_org[g_prev][0]), (float)(org[1] - g_org[g_prev][1]), (float)(org[0] - g_org[g_cur][0]), (float)(org[1] - g_org[g_cur][1])}};
        g_frame++; c->UpdateSubresource(g_cb, 0, nullptr, &q, 0, 0);
        c->CSSetUnorderedAccessViews(0, 2, nu2, nullptr); ID3D11ShaderResourceView* sr[4] = {g_base.s, g_det.s, lut, g_grad.s}; c->CSSetShaderResources(0, 4, sr);
        ID3D11UnorderedAccessView* out[2] = {g_map[g_work].u, g_dist[g_work].u}; c->CSSetUnorderedAccessViews(0, 2, out, nullptr); c->Dispatch(MAP / 64, MAP / 128, 1);
    }
    c->CSSetUnorderedAccessViews(0, 2, nu2, nullptr); c->CSSetShaderResources(0, 4, ot); c->CSSetSamplers(0, 2, om); c->CSSetConstantBuffers(0, 1, &ob0); c->CSSetConstantBuffers(13, 1, &ob13); if (ou[0] || ou[1]) { UINT keep[2] = {(UINT)-1, (UINT)-1}; c->CSSetUnorderedAccessViews(0, 2, ou, keep); } c->CSSetShader(os, ci, 0);
    IUnknown* rel[] = {os, ot[0], ot[1], ot[2], ot[3], om[0], om[1], ob0, ob13, ou[0], ou[1], lut, game}; for (auto* x : rel) if (x) x->Release();
    if (!InterlockedExchange(&g_valid, 1)) { sprintf_s(g_status, "running"); Log("[sky] first cloud map marched"); } InterlockedIncrement(&g_marches);
}
static void LogDraw(ID3D11DeviceContext* c, UINT w, UINT h) {
    ID3D11RenderTargetView* r[4] = {}; ID3D11DepthStencilView* z = nullptr; c->OMGetRenderTargets(4, r, &z); char b[200]; int q = 0; b[0] = 0; for (auto* x : r) if (x) { D3D11_RENDER_TARGET_VIEW_DESC d; x->GetDesc(&d); q += sprintf_s(b + q, sizeof(b) - q, " %d", (int)d.Format); x->Release(); } if (z) z->Release();
    ID3D11BlendState* bs = nullptr; float bf[4]; UINT sm; c->OMGetBlendState(&bs, bf, &sm); D3D11_BLEND_DESC bd = {}; if (bs) { bs->GetDesc(&bd); bs->Release(); } D3D11_VIEWPORT vp = {}; UINT n = 1; c->RSGetViewports(&n, &vp);
    Log("[sky] draw with shader %s: storm texture %ux%u, targets%s, viewport %.0fx%.0f, blend %d (src %d dst %d), %s context", kV[t_cur].id, w, h, b, vp.Width, vp.Height, bd.RenderTarget[0].BlendEnable, bd.RenderTarget[0].SrcBlend, bd.RenderTarget[0].DestBlend, c->GetType() == D3D11_DEVICE_CONTEXT_IMMEDIATE ? "immediate" : "deferred");
}
// Around every draw: true = our sky shader is bound and needs its inputs; the caller draws, then calls Sky_AfterDraw.
struct Keep { ID3D11ShaderResourceView* t[5]; ID3D11SamplerState* s; ID3D11Buffer* b; }; static __declspec(thread) Keep t_keep;
bool Sky_Active() { return t_cur >= 0; }
bool Sky_BeforeDraw(ID3D11DeviceContext* c) {
    UINT w = 0, h = 0; ID3D11ShaderResourceView* sv = nullptr; c->PSGetShaderResources(2, 1, &sv); if (sv) { ID3D11Resource* r = nullptr; ID3D11Texture2D* t = nullptr; sv->GetResource(&r); if (r && SUCCEEDED(r->QueryInterface(__uuidof(ID3D11Texture2D), (void**)&t))) { D3D11_TEXTURE2D_DESC d; t->GetDesc(&d); w = d.Width; h = d.Height; t->Release(); } if (r) r->Release(); sv->Release(); }
    static volatile LONG logged[NV * 2]; if (!InterlockedExchange(&logged[t_cur * 2 + (w >= 64)], 1)) LogDraw(c, w, h);
    if (c->GetType() != D3D11_DEVICE_CONTEXT_IMMEDIATE) { static volatile LONG once; if (!InterlockedExchange(&once, 1)) Log("[sky] the sky is drawn on a deferred context: clouds stay off there"); if (!g_valid) return false; }
    else { if (!g_built) { g_built = Create() ? 1 : -1; if (g_built < 0) { sprintf_s(g_status, "could not create the cloud textures"); Log("[sky] %s", g_status); } } if (g_built < 0) return false; D3D11_VIEWPORT vp = {}; UINT nv = 1; c->RSGetViewports(&nv, &vp); if (w >= 64 && vp.Width >= 600) March(c); }   // any variant: the game's main view uses 43 (1 target); small = water reflection
    if (!g_valid) return false;
    c->PSGetShaderResources(20, 5, t_keep.t); c->PSGetSamplers(13, 1, &t_keep.s); c->PSGetConstantBuffers(13, 1, &t_keep.b); { ID3D11ShaderResourceView* two[5] = {g_map[g_prev].s, g_map[g_cur].s, g_dist[g_prev].s, g_dist[g_cur].s, g_grad.s}; c->PSSetShaderResources(20, 5, two); } c->PSSetSamplers(13, 1, &g_clamp); c->PSSetConstantBuffers(13, 1, &g_cb); return true;
}
void Sky_AfterDraw(ID3D11DeviceContext* c) {
    c->PSSetShaderResources(20, 5, t_keep.t); c->PSSetSamplers(13, 1, &t_keep.s); c->PSSetConstantBuffers(13, 1, &t_keep.b);
    for (auto* x : t_keep.t) if (x) x->Release(); if (t_keep.s) t_keep.s->Release(); if (t_keep.b) t_keep.b->Release(); t_keep = {};
}
void Sky_Poll() {   // once per second
    static int n; char b[200]; int q = 0; b[0] = 0; for (int i = 0; i < NV; i++) { LONG k = InterlockedExchange(&g_s[i].binds, 0); if (k) q += sprintf_s(b + q, sizeof(b) - q, " %s=%ld", kV[i].id, k); }
    static LONG last; LONG m = g_marches; if (q && (n < 5 || n % 60 == 0)) Log("[sky] binds/s%s | marches/s %ld | %s", b, m - last, g_p.enabled ? "on" : "off"); last = m; if (q) n++;
}
