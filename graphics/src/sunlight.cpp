// Sunlight rework: swaps the game's "lighting start" pass (shadow + ambient) and its deferred sun pass for
// shaders/sunlight.hlsl. Evidence and maths: SUNLIGHT.md; proof against the game's bytecode: tools/oracle_sunlight.cpp.
// Only the non-MSAA (ps_4_0) shaders are replaced; with MSAA on, the game keeps its own.
// A variant is compiled the first time the game binds it, on a worker thread; until then the game's shader runs.
#include <windows.h>
#include <d3d11.h>
#include <d3dcompiler.h>
#include <cstdio>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include "gfx.h"
#include "sunlight_table.h"
void Log(const char* fmt, ...);
extern char g_dir[MAX_PATH];
extern char g_ini[MAX_PATH];
static_assert(sizeof(kSunFields) / sizeof(kSunFields[0]) == sizeof(SunParams::v) / sizeof(float), "SunParams size");

typedef HRESULT(__stdcall* CreatePS_t)(ID3D11Device*, const void*, SIZE_T, ID3D11ClassLinkage*, ID3D11PixelShader**);
static const int NV = sizeof(kSunVariants) / sizeof(kSunVariants[0]);
struct Slot { ID3D11PixelShader* volatile game; ID3D11PixelShader* volatile rep; volatile LONG want, binds, logged; LONG total; };
static Slot g_slot[NV];
static volatile LONG g_filter[1024];          // quick reject: almost every bind is not one of ours
static CreatePS_t g_create; static ID3D11Device* g_dev;
static volatile LONG g_on = 1, g_busy; static HANDLE g_wake;
static SunParams g_p; static SRWLOCK g_lock = SRWLOCK_INIT;
static char g_status[200] = "waiting for the game to draw sunlight"; static FILETIME g_time;

static unsigned Hash(void* p) { return ((uintptr_t)p >> 4) & 1023; }
void Sun_Defaults(SunParams* o) { o->enabled = 1; for (int i = 0; i < kNSun; i++) o->v[i] = kSunFields[i].def; }
void Sun_Get(SunParams* o) { AcquireSRWLockShared(&g_lock); *o = g_p; ReleaseSRWLockShared(&g_lock); o->enabled = g_on ? 1 : 0; }
static void QueueAll() { for (auto& s : g_slot) if (s.total || s.want) InterlockedExchange(&s.want, 1); if (g_wake) SetEvent(g_wake); }
void Sun_Set(const SunParams& p) {
    SunParams cur; Sun_Get(&cur); g_on = p.enabled ? 1 : 0;
    AcquireSRWLockExclusive(&g_lock); g_p = p; ReleaseSRWLockExclusive(&g_lock);
    if (memcmp(cur.v, p.v, sizeof(p.v))) QueueAll();
}
void Sun_LoadIni() {
    SunParams p; Sun_Defaults(&p); p.enabled = GetPrivateProfileIntA("Sunlight", "Enabled", 1, g_ini) ? 1 : 0;
    for (int i = 0; i < kNSun; i++) { char b[64], d[32]; sprintf_s(d, "%g", kSunFields[i].def); GetPrivateProfileStringA("Sunlight", kSunFields[i].key, d, b, 64, g_ini);
        float v = (float)atof(b); p.v[i] = v < kSunFields[i].lo ? kSunFields[i].lo : v > kSunFields[i].hi ? kSunFields[i].hi : v; }
    Sun_Set(p); Log("[sun] Enabled=%d SunIntensity=%.2f Ambient=%.2f Contact=%.2f", p.enabled, p.v[9], p.v[10], p.v[5]);
}
void Sun_Toggle() { g_on = !g_on; Log("[sun] Ctrl+Y sunlight rework %s", g_on ? "ON" : "OFF (game shaders)"); }
void Sun_Status(char* o, int n, int* busy) { strncpy_s(o, n, g_status, _TRUNCATE); *busy = g_busy; }

static void Compile(int i, const char* src, DWORD len) {
    SunParams p; Sun_Get(&p);
    D3D_SHADER_MACRO m[48]; char name[48][24], val[48][24]; int n = 0;
    auto add = [&](const char* k, const char* v) { strcpy_s(name[n], k); strcpy_s(val[n], v); m[n].Name = name[n]; m[n].Definition = val[n]; n++; };
    char d[256]; strcpy_s(d, kSunVariants[i].defines); char* ctx = nullptr;
    for (char* t = strtok_s(d, " ", &ctx); t; t = strtok_s(nullptr, " ", &ctx)) { char* e = strchr(t, '='); *e = 0; add(t, e + 1); }
    add("SL_Mode", "1");
    for (int k = 0; k < kNSun; k++) { char a[24], b[24]; sprintf_s(a, "SL_%s", kSunFields[k].key); sprintf_s(b, "%.6f", p.v[k]); add(a, b); }
    m[n].Name = nullptr; m[n].Definition = nullptr;
    static HRESULT(WINAPI * comp)(LPCVOID, SIZE_T, LPCSTR, const D3D_SHADER_MACRO*, ID3DInclude*, LPCSTR, LPCSTR, UINT, UINT, ID3DBlob**, ID3DBlob**);
    if (!comp) { HMODULE h = LoadLibraryA("d3dcompiler_47.dll"); if (h) *(FARPROC*)&comp = GetProcAddress(h, "D3DCompile"); }
    if (!comp) { strcpy_s(g_status, "d3dcompiler_47.dll not found"); Log("[sun] %s", g_status); return; }
    ID3DBlob *code = nullptr, *err = nullptr; DWORD t0 = GetTickCount();
    HRESULT hr = comp(src, len, "sunlight.hlsl", m, nullptr, "main", "ps_5_0", D3DCOMPILE_OPTIMIZATION_LEVEL2, 0, &code, &err);
    if (FAILED(hr)) { sprintf_s(g_status, "compile FAILED %08X: %.150s", kSunVariants[i].va, err ? (char*)err->GetBufferPointer() : "?"); Log("[sun] %s", g_status); if (err) err->Release(); return; }
    if (err) err->Release();
    ID3D11PixelShader* ps = nullptr; hr = g_create(g_dev, code->GetBufferPointer(), code->GetBufferSize(), nullptr, &ps); code->Release();
    if (FAILED(hr)) { sprintf_s(g_status, "CreatePixelShader %08X failed %08X", kSunVariants[i].va, (unsigned)hr); Log("[sun] %s", g_status); return; }
    InterlockedExchangePointer((PVOID volatile*)&g_slot[i].rep, ps);   // the old one is leaked on purpose: a context may still hold it
    sprintf_s(g_status, "running"); Log("[sun] ready %08X in %lu ms [%s]", kSunVariants[i].va, GetTickCount() - t0, kSunVariants[i].defines);
}
static DWORD WINAPI Worker(LPVOID) {
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
    for (;;) {
        WaitForSingleObject(g_wake, INFINITE); Sleep(80);              // let a slider drag settle
        char path[MAX_PATH]; sprintf_s(path, "%sshaders\\sunlight.hlsl", g_dir);
        HANDLE h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
        if (h == INVALID_HANDLE_VALUE) { sprintf_s(g_status, "cannot read shaders\\sunlight.hlsl"); Log("[sun] %s", g_status); continue; }
        DWORD len = GetFileSize(h, nullptr), rd = 0; char* src = (char*)malloc(len + 1); ReadFile(h, src, len, &rd, nullptr); CloseHandle(h);
        InterlockedExchange(&g_busy, 1);
        for (int i = 0; i < NV; i++) if (InterlockedExchange(&g_slot[i].want, 0)) Compile(i, src, rd);
        InterlockedExchange(&g_busy, 0); free(src);
    }
}
void Sun_Init(CreatePS_t c) { g_create = c; if (!g_wake) { g_wake = CreateEventA(nullptr, FALSE, FALSE, nullptr); CreateThread(nullptr, 0, Worker, nullptr, 0, nullptr); } }

void Sun_OnCreate(ID3D11Device* dev, uintptr_t va, ID3D11PixelShader* ps) {
    if (g_filter[Hash(ps)]) for (auto& s : g_slot) if (s.game == ps) s.game = nullptr;   // address reused by another shader
    for (int i = 0; i < NV; i++) if (kSunVariants[i].va == va) { g_dev = dev; g_slot[i].game = ps; g_filter[Hash(ps)] = 1; }
}

// Runtime facts that cannot be read from the exe: logged once per variant, from the state left by its draw.
static void LogState(ID3D11DeviceContext* c, int i) {
    const bool passA = strstr(kSunVariants[i].defines, "PASS_A") != nullptr;
    ID3D11RenderTargetView* rtv = nullptr; c->OMGetRenderTargets(1, &rtv, nullptr); int fmt = -1; if (rtv) { D3D11_RENDER_TARGET_VIEW_DESC d; rtv->GetDesc(&d); fmt = d.Format; rtv->Release(); }
    ID3D11BlendState* bs = nullptr; float bf[4]; UINT sm; c->OMGetBlendState(&bs, bf, &sm); D3D11_BLEND_DESC bd = {}; if (bs) { bs->GetDesc(&bd); bs->Release(); }
    D3D11_VIEWPORT vp = {}; UINT nv = 1; c->RSGetViewports(&nv, &vp);
    UINT w = 0, h = 0, sf = 0; int cmp = -1;
    if (passA) { ID3D11ShaderResourceView* v = nullptr; c->PSGetShaderResources(15, 1, &v); if (v) { D3D11_SHADER_RESOURCE_VIEW_DESC vd; v->GetDesc(&vd); sf = vd.Format; ID3D11Resource* r = nullptr; v->GetResource(&r); ID3D11Texture2D* t = nullptr;
            if (r && SUCCEEDED(r->QueryInterface(__uuidof(ID3D11Texture2D), (void**)&t))) { D3D11_TEXTURE2D_DESC td; t->GetDesc(&td); w = td.Width; h = td.Height; t->Release(); } if (r) r->Release(); v->Release(); }
        ID3D11SamplerState* s = nullptr; c->PSGetSamplers(15, 1, &s); if (s) { D3D11_SAMPLER_DESC sd; s->GetDesc(&sd); cmp = sd.ComparisonFunc; s->Release(); } }
    const auto& b = bd.RenderTarget[0];
    Log("[sun] state %08X: target format %d, viewport %.0fx%.0f, blend %d (src %d dst %d op %d, mask %X); shadow input %ux%u format %u, compare %d", kSunVariants[i].va, fmt, vp.Width, vp.Height,
        b.BlendEnable, b.SrcBlend, b.DestBlend, b.BlendOp, b.RenderTargetWriteMask, w, h, sf, cmp);
}

ID3D11PixelShader* Sun_OnBind(ID3D11DeviceContext* c, ID3D11PixelShader* ps) {
    static __declspec(thread) ID3D11DeviceContext* lastC; static __declspec(thread) int lastI;
    if (lastC) { if (lastC == c && !InterlockedExchange(&g_slot[lastI].logged, 1)) LogState(c, lastI); lastC = nullptr; }
    if (!ps || !g_filter[Hash(ps)]) return ps;
    for (int i = 0; i < NV; i++) if (g_slot[i].game == ps) {
        Slot& s = g_slot[i]; InterlockedIncrement(&s.binds);
        if (!s.total) { s.total = 1; InterlockedExchange(&s.want, 1); SetEvent(g_wake); }
        if (!s.logged) { lastC = c; lastI = i; }
        ID3D11PixelShader* r = s.rep; return g_on && r ? r : ps;
    }
    return ps;
}
void Sun_Poll() {   // once per second, game thread
    char path[MAX_PATH]; sprintf_s(path, "%sshaders\\sunlight.hlsl", g_dir); WIN32_FILE_ATTRIBUTE_DATA fa;
    if (GetFileAttributesExA(path, GetFileExInfoStandard, &fa) && CompareFileTime(&fa.ftLastWriteTime, &g_time)) { bool first = !g_time.dwLowDateTime; g_time = fa.ftLastWriteTime; if (!first) QueueAll(); }
    static int n; bool show = n < 5 || n % 60 == 0; n++; char b[700]; int q = 0; b[0] = 0;
    for (int i = 0; i < NV; i++) { LONG k = InterlockedExchange(&g_slot[i].binds, 0); if (k && q < 640) q += sprintf_s(b + q, sizeof(b) - q, " %08X=%ld%s", kSunVariants[i].va, k, g_slot[i].rep ? "" : "(game's)"); }
    if (show && q) Log("[sun] binds/s%s | %s", b, g_on ? "on" : "off"); else if (!q && n < 1000 && show) n--;   // keep the first lines for real scenes
}
