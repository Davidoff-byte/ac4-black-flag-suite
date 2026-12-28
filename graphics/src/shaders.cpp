// AC4Gfx shader layer: swap the game's final colour (composite) pixel shaders for our own HLSL, live.
// Game shaders are DXBC blobs inside AC4BFSP.exe .rdata, so the bytecode pointer passed to CreatePixelShader
// gives the shader's VA directly (see data/shaders.json, LIGHTING-SURVEY §1).
//
// Hooks (vtable entries of d3d11.dll's classes, found via a throwaway device created here):
//   ID3D11Device::CreatePixelShader [15], ID3D11DeviceContext::PSSetShader [9], ::Draw [13]
// Immediate and deferred context vtables are both patched if they differ.
#include <windows.h>
#include <d3d11.h>
#include <d3dcompiler.h>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <cmath>

void Log(const char* fmt, ...);
void Lighting_PatchContext(void** vt, int k);
extern char g_dir[MAX_PATH];
extern char g_ini[MAX_PATH];
#include "gfx.h"
void Sun_Init(HRESULT(__stdcall* createPS)(ID3D11Device*, const void*, SIZE_T, ID3D11ClassLinkage*, ID3D11PixelShader**));
void Sun_OnCreate(ID3D11Device* dev, uintptr_t va, ID3D11PixelShader* ps);
ID3D11PixelShader* Sun_OnBind(ID3D11DeviceContext* c, ID3D11PixelShader* ps);
void Sky_OnCreate(HRESULT(__stdcall* createPS)(ID3D11Device*, const void*, SIZE_T, ID3D11ClassLinkage*, ID3D11PixelShader**), ID3D11Device* dev, const void* code, size_t len, ID3D11PixelShader* ps);
ID3D11PixelShader* Sky_OnBind(ID3D11PixelShader* ps); bool Sky_Active(); bool Sky_BeforeDraw(ID3D11DeviceContext* c); void Sky_AfterDraw(ID3D11DeviceContext* c);

typedef HRESULT(__stdcall* CreatePS_t)(ID3D11Device*, const void*, SIZE_T, ID3D11ClassLinkage*, ID3D11PixelShader**);
typedef void(__stdcall* PSSet_t)(ID3D11DeviceContext*, ID3D11PixelShader*, ID3D11ClassInstance* const*, UINT);
typedef void(__stdcall* Draw_t)(ID3D11DeviceContext*, UINT, UINT);
typedef HRESULT(WINAPI* D3DCompile_t)(LPCVOID, SIZE_T, LPCSTR, const D3D_SHADER_MACRO*, ID3DInclude*, LPCSTR, LPCSTR,
                                     UINT, UINT, ID3DBlob**, ID3DBlob**);

static CreatePS_t o_CreatePS;
static PSSet_t o_PSSetImm, o_PSSetDef;
static Draw_t o_DrawImm, o_DrawDef;
static D3DCompile_t p_D3DCompile;
static ID3D11Device* g_dev;
static uintptr_t g_imgLo, g_imgHi;

// The composite variants (all read g_PreLutScale/Offset + 3 curve textures + g_ColourControl).
struct Rep {
    uintptr_t va; const char* name; const char* define;
    ID3D11PixelShader* game; ID3D11PixelShader* volatile rep; volatile LONG binds; bool fmtLogged;
};
static Rep g_reps[] = {
    {0x1EBD978, "composite+bloom", "HAS_COMBINE=1"},   // FrameBuffer + CombineTexture
    {0x1EBEEF8, "composite",       "HAS_COMBINE=0"},   // FrameBuffer only
    {0x1EBC1D8, "composite+depth", nullptr},           // depth-faded variant: watched, not replaced yet
    {0x1EC1B20, "composite+stencil", nullptr},         // stencil-masked variant: watched, not replaced yet
    {0x1EC0608, "composite(no tex)", nullptr},
};
static const int NREP = sizeof(g_reps) / sizeof(g_reps[0]);
static volatile LONG g_tmOn = 1;
static volatile LONG g_wantRecompile = 1;
static FILETIME g_hlslTime;
static Rep* volatile g_lastBound;   // composite last bound on the immediate context (for format logging)
static FILE* g_psList;
static volatile LONG g_fbFloat = 0, g_outSrgb = 0;   // set from the first composite draw

static Rep* FindByGame(ID3D11PixelShader* ps) {
    if (!ps) return nullptr;
    for (int i = 0; i < NREP; i++) if (g_reps[i].game == ps) return &g_reps[i];
    return nullptr;
}

static HRESULT __stdcall h_CreatePS(ID3D11Device* dev, const void* code, SIZE_T len, ID3D11ClassLinkage* cl,
                                    ID3D11PixelShader** out) {
    HRESULT hr = o_CreatePS(dev, code, len, cl, out);
    uintptr_t va = (uintptr_t)code;
    if (SUCCEEDED(hr) && out && *out) { Sun_OnCreate(dev, va, *out); Sky_OnCreate(o_CreatePS, dev, code, len, *out); }
    if (SUCCEEDED(hr) && out && *out && va >= g_imgLo && va < g_imgHi) {
        if (!g_dev) { g_dev = dev; }
        if (g_psList) { fprintf(g_psList, "%08X %u %p\n", (unsigned)va, (unsigned)len, (void*)*out); fflush(g_psList); }
        for (int i = 0; i < NREP; i++) if (g_reps[i].va == va) {
            g_reps[i].game = *out;
            Log("[shader] game created %s (VA %08X) -> %p", g_reps[i].name, (unsigned)va, (void*)*out);
            InterlockedExchange(&g_wantRecompile, 1);
        }
    }
    return hr;
}

static void SetPS(PSSet_t orig, ID3D11DeviceContext* c, ID3D11PixelShader* ps, ID3D11ClassInstance* const* ci, UINT n,
                  bool imm) {
    Rep* r = FindByGame(ps);
    if (r) {
        InterlockedIncrement(&r->binds);
        if (imm) g_lastBound = r;
        ID3D11PixelShader* rep = r->rep;
        if (g_tmOn && rep) ps = rep;
    } else { if (imm) g_lastBound = nullptr; ps = Sky_OnBind(Sun_OnBind(c, ps)); }
    orig(c, ps, ci, n);
}
static void __stdcall h_PSSetImm(ID3D11DeviceContext* c, ID3D11PixelShader* ps, ID3D11ClassInstance* const* ci, UINT n) { SetPS(o_PSSetImm, c, ps, ci, n, true); }
static void __stdcall h_PSSetDef(ID3D11DeviceContext* c, ID3D11PixelShader* ps, ID3D11ClassInstance* const* ci, UINT n) { SetPS(o_PSSetDef, c, ps, ci, n, false); }

static const char* FmtName(DXGI_FORMAT f) {
    switch (f) {
    case DXGI_FORMAT_R8G8B8A8_UNORM: return "R8G8B8A8_UNORM";
    case DXGI_FORMAT_R8G8B8A8_UNORM_SRGB: return "R8G8B8A8_UNORM_SRGB";
    case DXGI_FORMAT_B8G8R8A8_UNORM: return "B8G8R8A8_UNORM";
    case DXGI_FORMAT_R10G10B10A2_UNORM: return "R10G10B10A2_UNORM";
    case DXGI_FORMAT_R11G11B10_FLOAT: return "R11G11B10_FLOAT";
    case DXGI_FORMAT_R16G16B16A16_FLOAT: return "R16G16B16A16_FLOAT";
    case DXGI_FORMAT_R32G32B32A32_FLOAT: return "R32G32B32A32_FLOAT";
    default: return "other";
    }
}
static void LogSlot(ID3D11DeviceContext* c, UINT slot, const char* label) {
    ID3D11ShaderResourceView* srv = nullptr;
    c->PSGetShaderResources(slot, 1, &srv);
    if (!srv) { Log("[shader]   t%u %s: none", slot, label); return; }
    D3D11_SHADER_RESOURCE_VIEW_DESC d; srv->GetDesc(&d);
    ID3D11Resource* res = nullptr; srv->GetResource(&res);
    UINT w = 0, h = 0;
    ID3D11Texture2D* t = nullptr;
    if (res && SUCCEEDED(res->QueryInterface(__uuidof(ID3D11Texture2D), (void**)&t))) {
        D3D11_TEXTURE2D_DESC td; t->GetDesc(&td); w = td.Width; h = td.Height; t->Release();
    }
    if (res) res->Release();
    Log("[shader]   t%u %s: format %d (%s) %ux%u", slot, label, (int)d.Format, FmtName(d.Format), w, h);
    if (slot == 0) {
        bool fl = d.Format == DXGI_FORMAT_R11G11B10_FLOAT || d.Format == DXGI_FORMAT_R16G16B16A16_FLOAT ||
                  d.Format == DXGI_FORMAT_R32G32B32A32_FLOAT || d.Format == DXGI_FORMAT_R16G16B16A16_TYPELESS;
        if (fl != (g_fbFloat != 0)) { g_fbFloat = fl; g_wantRecompile = 1; }
    }
    srv->Release();
}
static void Draw(Draw_t orig, ID3D11DeviceContext* c, UINT n, UINT s, bool imm) {
    if (imm) {
        Rep* r = g_lastBound;
        if (r && !r->fmtLogged) {
            r->fmtLogged = true;
            Log("[shader] first draw with %s:", r->name);
            LogSlot(c, 0, "FrameBuffer");
            LogSlot(c, 4, "CombineTexture");
            LogSlot(c, 5, "ColorBalanceR (curve)");
            ID3D11RenderTargetView* rtv = nullptr; c->OMGetRenderTargets(1, &rtv, nullptr);
            if (rtv) { D3D11_RENDER_TARGET_VIEW_DESC d; rtv->GetDesc(&d);
                Log("[shader]   output RT format %d (%s)", (int)d.Format, FmtName(d.Format));
                bool srgb = d.Format == DXGI_FORMAT_R8G8B8A8_UNORM_SRGB || d.Format == DXGI_FORMAT_B8G8R8A8_UNORM_SRGB;
                if (srgb != (g_outSrgb != 0)) { g_outSrgb = srgb; g_wantRecompile = 1; }
                rtv->Release(); }
        }
    }
    orig(c, n, s);
}
static void __stdcall h_DrawImm(ID3D11DeviceContext* c, UINT n, UINT s) { Draw(o_DrawImm, c, n, s, true); }
static void __stdcall NoDraw(ID3D11DeviceContext*, UINT, UINT) {}
typedef void(__stdcall* DrawIdx_t)(ID3D11DeviceContext*, UINT, UINT, INT);
static DrawIdx_t o_DrawIdxImm;
// Direct3D rewrites the draw entries of the immediate context's vtable while it runs, which silently drops the hooks above
// (seen in the running game: 12 and 13 were d3d11's own again, 9 was still ours). The game's indexed draws all go through
// one place, OglESState::DrawIndexed: at 0x87730F "mov eax,[edx+30h]; push ecx; call eax" becomes "push ecx; call h_DrawIdxGame".
static bool g_gameDraw;
static void __stdcall h_DrawIdxGame(ID3D11DeviceContext* c, UINT n, UINT s, INT b) {
    bool sky = Sky_Active() && Sky_BeforeDraw(c);
    ((DrawIdx_t)(*(void***)c)[12])(c, n, s, b);
    if (sky) Sky_AfterDraw(c);
}
static void HookGameDraw() {
    BYTE* p = (BYTE*)0x87730F; static const BYTE was[6] = {0x8B, 0x42, 0x30, 0x51, 0xFF, 0xD0}; DWORD old; MEMORY_BASIC_INFORMATION mi;
    if (!VirtualQuery(p, &mi, sizeof(mi)) || mi.State != MEM_COMMIT || (mi.Protect & (PAGE_NOACCESS | PAGE_GUARD)) || memcmp(p, was, 6)) { Log("[shader] the game's draw call is not where it was: clouds rely on the Direct3D hook"); return; }
    BYTE now[6] = {0x51, 0xE8}; *(INT32*)(now + 2) = (INT32)((BYTE*)&h_DrawIdxGame - (p + 6));
    if (!VirtualProtect(p, 6, PAGE_EXECUTE_READWRITE, &old)) return;
    memcpy(p, now, 6); VirtualProtect(p, 6, old, &old); FlushInstructionCache(GetCurrentProcess(), p, 6); g_gameDraw = true; Log("[shader] game draw call hooked");
}
static void __stdcall h_DrawIdxImm(ID3D11DeviceContext* c, UINT n, UINT s, INT b) {
    Rep* r = g_lastBound;
    if (r && !r->fmtLogged) Draw(&NoDraw, c, 0, 0, true);   // log formats only
    bool sky = !g_gameDraw && Sky_Active() && Sky_BeforeDraw(c);
    o_DrawIdxImm(c, n, s, b);
    if (sky) Sky_AfterDraw(c);
}
static DrawIdx_t o_DrawIdxDef;
static void __stdcall h_DrawIdxDef(ID3D11DeviceContext* c, UINT n, UINT s, INT b) {
    bool sky = !g_gameDraw && Sky_Active() && Sky_BeforeDraw(c);
    o_DrawIdxDef(c, n, s, b);
    if (sky) Sky_AfterDraw(c);
}
static void __stdcall h_DrawDef(ID3D11DeviceContext* c, UINT n, UINT s) { Draw(o_DrawDef, c, n, s, false); }

static void* PatchVt(void** vt, int idx, void* fn) {
    DWORD old; void* prev = vt[idx];
    if (prev == fn) return nullptr;
    VirtualProtect(&vt[idx], sizeof(void*), PAGE_EXECUTE_READWRITE, &old);
    vt[idx] = fn;
    VirtualProtect(&vt[idx], sizeof(void*), old, &old);
    return prev;
}

// ---------- replacement compile ----------
static char* ReadFileA(const char* path, DWORD* size) {
    HANDLE h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) return nullptr;
    DWORD s = GetFileSize(h, nullptr); char* b = (char*)malloc(s + 1); DWORD rd = 0;
    ReadFile(h, b, s, &rd, nullptr); CloseHandle(h); b[rd] = 0; *size = rd; return b;
}
static void StartWorker();
static void IniStr(const char* key, const char* def, char* out, int n) {
    GetPrivateProfileStringA("Tonemap", key, def, out, n, g_ini);
    char* sc = strchr(out, ';'); if (sc) *sc = 0;
    for (int i = (int)strlen(out) - 1; i >= 0 && (out[i] == ' ' || out[i] == '\t'); i--) out[i] = 0;
}

// ---------- tonemap parameters (ini or overlay) ----------
static TmParams g_tm = TmDefaults();
static SRWLOCK g_tmLock = SRWLOCK_INIT;
static float IniTmF(const char* k, float d) { char b[32], def[32]; sprintf_s(def, "%g", d); IniStr(k, def, b, 32); return (float)atof(b); }
static void LoadTmIni() {
    TmParams t = TmDefaults();
    t.enabled = GetPrivateProfileIntA("Tonemap", "Enabled", 1, g_ini) ? 1 : 0;
    t.mode = GetPrivateProfileIntA("Tonemap", "Mode", 1, g_ini);
    for (int i = 0; i < kNTm; i++) TmF(t, i) = IniTmF(kTmFields[i].key, kTmFields[i].def);
    AcquireSRWLockExclusive(&g_tmLock); g_tm = t; ReleaseSRWLockExclusive(&g_tmLock);
    g_tmOn = t.enabled;
}
void Shaders_GetTm(TmParams* o) { AcquireSRWLockShared(&g_tmLock); *o = g_tm; ReleaseSRWLockShared(&g_tmLock); o->enabled = g_tmOn ? 1 : 0; }
void Shaders_SetTm(const TmParams& p) {
    TmParams cur; Shaders_GetTm(&cur);
    g_tmOn = p.enabled ? 1 : 0;
    AcquireSRWLockExclusive(&g_tmLock); g_tm = p; ReleaseSRWLockExclusive(&g_tmLock);
    if (memcmp(&cur.mode, &p.mode, sizeof(TmParams) - sizeof(int))) { InterlockedExchange(&g_wantRecompile, 1); StartWorker(); }
}
static void WF(const char* sec, const char* k, float v) { char b[32]; sprintf_s(b, "%.3f", v); WritePrivateProfileStringA(sec, k, b, g_ini); }
void Shaders_SaveIni() {
    TmParams t; Shaders_GetTm(&t); char b[16];
    sprintf_s(b, "%d", t.enabled); WritePrivateProfileStringA("Tonemap", "Enabled", b, g_ini);
    sprintf_s(b, "%d", t.mode); WritePrivateProfileStringA("Tonemap", "Mode", b, g_ini);
    for (int i = 0; i < kNTm; i++) WF("Tonemap", kTmFields[i].key, TmF(t, i));
}

static void Recompile();
// Compiles run on their own thread (a slider drag must never stall a frame). Debounce: wait until no new request
// has arrived for 60 ms, then compile once with the latest values.
static HANDLE g_wake;
static DWORD WINAPI Worker(LPVOID) {
    for (;;) {
        WaitForSingleObject(g_wake, 1000);
        while (g_wantRecompile) {
            InterlockedExchange(&g_wantRecompile, 0);
            Sleep(60);
            if (g_wantRecompile) continue;
            Recompile();
        }
    }
}
static void StartWorker() {
    static volatile LONG started;
    if (!InterlockedExchange(&started, 1)) { g_wake = CreateEventA(nullptr, FALSE, FALSE, nullptr); CreateThread(nullptr, 0, Worker, nullptr, 0, nullptr); }
    if (g_wake) SetEvent(g_wake);
}

static char g_status[256] = "not compiled yet"; static volatile LONG g_busy;
void Shaders_Status(char* out, int n, int* busy) { strncpy_s(out, n, g_status, _TRUNCATE); *busy = g_busy || g_wantRecompile; }
static void Recompile();
static void RecompileBody();
static void Recompile() { g_busy = 1; DWORD t = GetTickCount(); RecompileBody(); g_busy = 0; (void)t; }
static void RecompileBody() {
    if (!p_D3DCompile) {   // loaded lazily: Shaders_Init runs inside DllMain where LoadLibrary is unsafe
        HMODULE dc = LoadLibraryA("d3dcompiler_47.dll");
        p_D3DCompile = dc ? (D3DCompile_t)GetProcAddress(dc, "D3DCompile") : nullptr;
        if (!p_D3DCompile) { Log("[shader] d3dcompiler_47 not found: replacements disabled"); return; }
    }
    if (!g_dev) return;
    char path[MAX_PATH]; sprintf_s(path, "%sshaders\\composite.hlsl", g_dir);
    DWORD sz = 0; char* src = ReadFileA(path, &sz);
    if (!src) { Log("[shader] cannot read %s", path); return; }
    TmParams tp; Shaders_GetTm(&tp);
    // defines: TM_Mode + one TM_<key> per float + TM_PostOn (any final-image extra away from neutral) + 4 per variant
    static char vals[kNTm + 2][32], names[kNTm + 2][24];
    D3D_SHADER_MACRO m[kNTm + 8] = {};
    int nm = 0;
    sprintf_s(names[nm], "TM_Mode"); sprintf_s(vals[nm], "%d", tp.mode); m[nm].Name = names[nm]; m[nm].Definition = vals[nm]; nm++;
    bool post = false;
    for (int i = 0; i < kNTm; i++) {
        float v = TmF(tp, i);
        sprintf_s(names[nm], "TM_%s", kTmFields[i].key); sprintf_s(vals[nm], "%.6g", v);
        if (!strchr(vals[nm], '.') && !strchr(vals[nm], 'e')) strcat_s(vals[nm], ".0");
        m[nm].Name = names[nm]; m[nm].Definition = vals[nm]; nm++;
        if (i >= 9 && fabsf(v - kTmFields[i].def) > 1e-6f) post = true;   // Sharpen.. Gain (Bloom handled on its own)
    }
    const bool bloomOn = fabsf(tp.bloom - 1.0f) > 1e-6f;
    sprintf_s(names[nm], "TM_PostOn"); sprintf_s(vals[nm], "%d", post ? 1 : 0); m[nm].Name = names[nm]; m[nm].Definition = vals[nm]; nm++;
    m[nm].Name = "TM_BloomOn"; m[nm].Definition = bloomOn ? "1" : "0"; nm++;
    const int base = nm;
    Log("[shader] FrameBuffer float=%ld, output sRGB=%ld", g_fbFloat, g_outSrgb);
    {   char b[600]; int p = sprintf_s(b, "[shader] params Enabled=%ld", g_tmOn);
        for (int i = 0; i < base; i++) p += sprintf_s(b + p, sizeof(b) - p, " %s=%s", m[i].Name, m[i].Definition);
        Log("%s", b); }
    for (int i = 0; i < NREP; i++) {
        Rep& r = g_reps[i];
        if (!r.define || !r.game) continue;
        char dn[32], dv[8]; const char* eq = strchr(r.define, '=');
        memcpy(dn, r.define, eq - r.define); dn[eq - r.define] = 0; strcpy_s(dv, eq + 1);
        m[base].Name = dn; m[base].Definition = dv;
        m[base + 1].Name = "TM_FBFLOAT"; m[base + 1].Definition = g_fbFloat ? "1" : "0";
        m[base + 2].Name = "TM_OUTSRGB"; m[base + 2].Definition = g_outSrgb ? "1" : "0";
        m[base + 3].Name = nullptr;
        ID3DBlob *code = nullptr, *err = nullptr;
        HRESULT hr = p_D3DCompile(src, sz, path, m, nullptr, "main", "ps_5_0", D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &code, &err);
        if (FAILED(hr)) {
            Log("[shader] compile FAILED for %s: %s", r.name, err ? (const char*)err->GetBufferPointer() : "?");
            sprintf_s(g_status, "compile FAILED (%s): %.180s", r.name, err ? (const char*)err->GetBufferPointer() : "?");
            if (err) err->Release();
            continue;
        }
        if (err) err->Release();
        ID3D11PixelShader* ps = nullptr;
        hr = o_CreatePS(g_dev, code->GetBufferPointer(), code->GetBufferSize(), nullptr, &ps);
        code->Release();
        if (FAILED(hr)) { Log("[shader] CreatePixelShader failed %08X for %s", (unsigned)hr, r.name); continue; }
        ID3D11PixelShader* old = (ID3D11PixelShader*)InterlockedExchangePointer((PVOID volatile*)&r.rep, ps);
        (void)old;   // left alive on purpose: a context may still hold it this frame (a few KB per reload)
        Log("[shader] replacement ready for %s", r.name);
        SYSTEMTIME st; GetLocalTime(&st); sprintf_s(g_status, "shader OK (compiled %02d:%02d:%02d)", st.wHour, st.wMinute, st.wSecond);
    }
    free(src);
}

void Shaders_Poll() {   // called once per second from the renderer hook (game thread)
    char path[MAX_PATH]; sprintf_s(path, "%sshaders\\composite.hlsl", g_dir);
    WIN32_FILE_ATTRIBUTE_DATA fa;
    if (GetFileAttributesExA(path, GetFileExInfoStandard, &fa) && CompareFileTime(&fa.ftLastWriteTime, &g_hlslTime)) {
        g_hlslTime = fa.ftLastWriteTime; g_wantRecompile = 1;
    }
    if (g_wantRecompile) StartWorker();
    static int n; static DWORD last;
    if (n < 10) {
        n++;
        char b[256]; int p = 0;
        for (int i = 0; i < NREP; i++) p += sprintf_s(b + p, sizeof(b) - p, " %s=%ld", g_reps[i].name, InterlockedExchange(&g_reps[i].binds, 0));
        Log("[shader] binds/s%s", b);
    }
}
void Shaders_OnIniChanged() { LoadTmIni(); InterlockedExchange(&g_wantRecompile, 1); }
void Shaders_Toggle() { g_tmOn = !g_tmOn; g_tm.enabled = g_tmOn; Log("[shader] Ctrl+T replacement %s", g_tmOn ? "ON" : "OFF (game shader)"); }

typedef HRESULT(WINAPI* CreateDev_t)(IDXGIAdapter*, D3D_DRIVER_TYPE, HMODULE, UINT, const D3D_FEATURE_LEVEL*, UINT, UINT,
                                     ID3D11Device**, D3D_FEATURE_LEVEL*, ID3D11DeviceContext**);
typedef HRESULT(__stdcall* CreateDef_t)(ID3D11Device*, UINT, ID3D11DeviceContext**);
static CreateDev_t o_CreateDevice;
static CreateDef_t o_CreateDef;
static void** g_vtImm;

static HRESULT __stdcall h_CreateDef(ID3D11Device* d, UINT f, ID3D11DeviceContext** out) {
    HRESULT hr = o_CreateDef(d, f, out);
    if (SUCCEEDED(hr) && out && *out && !o_PSSetDef) {
        void** vt = *(void***)*out;
        if (vt == g_vtImm) { o_PSSetDef = o_PSSetImm; o_DrawDef = o_DrawImm; }
        else {
            o_PSSetDef = (PSSet_t)vt[9]; o_DrawDef = (Draw_t)vt[13];
            PatchVt(vt, 9, (void*)&h_PSSetDef); PatchVt(vt, 13, (void*)&h_DrawDef);
            o_DrawIdxDef = (DrawIdx_t)vt[12]; PatchVt(vt, 12, (void*)&h_DrawIdxDef);
            Lighting_PatchContext(vt, 1);
        }
        Log("[shader] deferred context created (vt %p, %s)", (void*)vt, vt == g_vtImm ? "same as immediate" : "patched");
    }
    return hr;
}

static HRESULT WINAPI h_CreateDevice(IDXGIAdapter* a, D3D_DRIVER_TYPE t, HMODULE s, UINT flags, const D3D_FEATURE_LEVEL* fl,
                                     UINT nfl, UINT sdk, ID3D11Device** pd, D3D_FEATURE_LEVEL* pfl, ID3D11DeviceContext** pc) {
    HRESULT hr = o_CreateDevice(a, t, s, flags, fl, nfl, sdk, pd, pfl, pc);
    Log("[shader] game D3D11CreateDevice flags=%08X hr=%08X", flags, (unsigned)hr);
    if (SUCCEEDED(hr) && pd && *pd && pc && *pc && !o_CreatePS) {
        void** vtDev = *(void***)*pd; void** vtImm = *(void***)*pc; g_vtImm = vtImm;
        g_dev = *pd;
        o_CreatePS = (CreatePS_t)vtDev[15]; Sun_Init(o_CreatePS); o_CreateDef = (CreateDef_t)vtDev[27];
        o_PSSetImm = (PSSet_t)vtImm[9]; o_DrawImm = (Draw_t)vtImm[13]; o_DrawIdxImm = (DrawIdx_t)vtImm[12];
        PatchVt(vtDev, 15, (void*)&h_CreatePS); PatchVt(vtDev, 27, (void*)&h_CreateDef);
        PatchVt(vtImm, 9, (void*)&h_PSSetImm); PatchVt(vtImm, 13, (void*)&h_DrawImm); PatchVt(vtImm, 12, (void*)&h_DrawIdxImm);
        Lighting_PatchContext(vtImm, 0); HookGameDraw();
        Log("[shader] device vt %p, immediate vt %p patched", (void*)vtDev, (void*)vtImm);
    }
    return hr;
}

bool Shaders_Init() {
    HMODULE exe = GetModuleHandleA(nullptr);
    IMAGE_NT_HEADERS* nt = (IMAGE_NT_HEADERS*)((uint8_t*)exe + ((IMAGE_DOS_HEADER*)exe)->e_lfanew);
    g_imgLo = (uintptr_t)exe; g_imgHi = g_imgLo + nt->OptionalHeader.SizeOfImage;
    char lp[MAX_PATH]; sprintf_s(lp, "%sAC4Gfx_shaders.log", g_dir);
    fopen_s(&g_psList, lp, "w");
    if (g_psList) fprintf(g_psList, "# VA size object — every pixel shader the game created from the exe\n");

    // The game imports D3D11CreateDevice statically: IAT slot __imp_D3D11CreateDevice = 0x1E3A600 [IDA, thunk 0x976214].
    // Hook the slot, then patch the vtables of the REAL device/context the game gets (no dummy device: flags such
    // as SINGLETHREADED can select different d3d11 classes).
    void** slot = (void**)0x1E3A600;
    HMODULE d3d = GetModuleHandleA("d3d11.dll");
    uintptr_t cur = (uintptr_t)*slot;
    IMAGE_NT_HEADERS* dnt = d3d ? (IMAGE_NT_HEADERS*)((uint8_t*)d3d + ((IMAGE_DOS_HEADER*)d3d)->e_lfanew) : nullptr;
    if (!d3d || cur < (uintptr_t)d3d || cur >= (uintptr_t)d3d + dnt->OptionalHeader.SizeOfImage ||
        cur != (uintptr_t)GetProcAddress(d3d, "D3D11CreateDevice")) {
        Log("[shader] IAT slot 0x1E3A600 = %p is not d3d11!D3D11CreateDevice: shader layer disabled", (void*)cur);
        return false;
    }
    LoadTmIni();
    o_CreateDevice = (CreateDev_t)cur;
    DWORD old; VirtualProtect(slot, 4, PAGE_READWRITE, &old); *slot = (void*)&h_CreateDevice; VirtualProtect(slot, 4, old, &old);
    Log("[shader] D3D11CreateDevice IAT hooked");
    return true;
}
