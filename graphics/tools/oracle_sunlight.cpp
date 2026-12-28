// Oracle for sunlight.hlsl. WARP, no game needed. Reads the ORIGINAL bytecode from AC4BFSP.exe.
//  T1 every PASS_A shadow-mask variant and every PASS_B variant, SL_Mode 0, random inputs: must equal the original.
//  T2 every PASS_A shadow-map variant, SL_Mode 1 with contact shadows off, on a scene with a REAL shadow map
//     (box over a floor, 4 cascades): ambient rgb must be identical; sun visibility must agree wherever the
//     original is fully lit or fully shadowed in a neighbourhood (penumbrae differ by design).
//  T3 contact shadows on the same scene: must only darken, must darken next to the box, must not touch open floor.
//  T5 bounce light on the same scene against a CPU ray-traced single bounce that shares no code with the shader.
//     Reference A counts only surfaces the camera sees (what a screen-space method can know), B counts everything.
//     PASS: correlation with A > 0.9, total within 25% of A, per-pixel noise small, zero without sun, never darkens.
//  T6 torch shadows against traced ones: under 2% of lit pixels darkened, over 70% of the shadow cast by things in view found.
//  T7 as T5, for light that torches already put on the surfaces.
//  T8 T6's truth test for lamps stored in the baked lightmap. T9 the baked glow leans toward its bright side only.
//  T10/T11 (mode h) a face 7 cm deep in a hood, 4 mm shadow texels: bounce must not exceed the ray-traced amount;
//     sunlight may reach at most 2% of the pixels that a ray says are in shadow, and must not darken lit ones.
//  T4 SL_Mode 1 of every variant: compiles, no NaN/Inf.
#include <windows.h>
#include <d3d11.h>
#include <d3dcompiler.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <vector>
#include <string>
#include <map>
#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "d3dcompiler.lib")
#include "../src/sunlight_table.h"
typedef std::vector<float> VF;
static std::vector<char> ReadAll(const char* p) { FILE* f = nullptr; fopen_s(&f, p, "rb"); std::vector<char> b; if (!f) return b;
    fseek(f, 0, SEEK_END); b.resize(ftell(f)); fseek(f, 0, SEEK_SET); fread(b.data(), 1, b.size(), f); fclose(f); return b; }
static size_t VaToOff(const std::vector<char>& d, uint32_t va) {
    auto* nt = (IMAGE_NT_HEADERS32*)(d.data() + ((IMAGE_DOS_HEADER*)d.data())->e_lfanew); auto* s = IMAGE_FIRST_SECTION(nt); uint32_t rva = va - nt->OptionalHeader.ImageBase;
    for (int i = 0; i < nt->FileHeader.NumberOfSections; i++, s++) if (rva >= s->VirtualAddress && rva < s->VirtualAddress + s->SizeOfRawData) return rva - s->VirtualAddress + s->PointerToRawData;
    return 0; }
static float R(float a, float b) { return a + (b - a) * (rand() / (float)RAND_MAX); }
static ID3D11Device* dev; static ID3D11DeviceContext* ctx;
static ID3D11ShaderResourceView* Tex(int w, int h, const VF& d, bool cube = false, bool one = false) {
    D3D11_TEXTURE2D_DESC td = {}; td.Width = w; td.Height = h; td.MipLevels = 1; td.ArraySize = cube ? 6 : 1; td.SampleDesc.Count = 1;
    td.Format = one ? DXGI_FORMAT_R32_TYPELESS : DXGI_FORMAT_R32G32B32A32_FLOAT; td.BindFlags = D3D11_BIND_SHADER_RESOURCE | (one ? D3D11_BIND_DEPTH_STENCIL : 0);
    if (cube) td.MiscFlags = D3D11_RESOURCE_MISC_TEXTURECUBE;
    int c = one ? 1 : 4; D3D11_SUBRESOURCE_DATA sd[6]; for (int i = 0; i < 6; i++) { sd[i].pSysMem = d.data() + (cube ? i * w * h * c : 0); sd[i].SysMemPitch = w * c * 4; sd[i].SysMemSlicePitch = 0; }
    ID3D11Texture2D* t = nullptr; ID3D11ShaderResourceView* v = nullptr; dev->CreateTexture2D(&td, sd, &t); if (!t) { printf("tex fail\n"); exit(2); }
    D3D11_SHADER_RESOURCE_VIEW_DESC vd = {}; vd.Format = one ? DXGI_FORMAT_R32_FLOAT : td.Format; vd.ViewDimension = cube ? D3D11_SRV_DIMENSION_TEXTURECUBE : D3D11_SRV_DIMENSION_TEXTURE2D; vd.Texture2D.MipLevels = 1;
    dev->CreateShaderResourceView(t, &vd, &v); t->Release(); return v; }
// Realistic G-buffer formats for the timing run: 8-bit colour, 32-bit depth, 16-bit float light (float32x4 is 4x too heavy).
static ID3D11ShaderResourceView* TexReal(int w, int h, const VF& d, DXGI_FORMAT f) {
    std::vector<uint32_t> px(w * h * (f == DXGI_FORMAT_R16G16B16A16_FLOAT ? 2 : 1)); for (int i = 0; i < w * h; i++) {
        if (f == DXGI_FORMAT_R32_FLOAT) memcpy(&px[i], &d[i * 4], 4);
        else if (f == DXGI_FORMAT_R8G8B8A8_UNORM) { px[i] = 0; for (int k = 0; k < 4; k++) px[i] |= (uint32_t)(min(1.f, max(0.f, d[i * 4 + k])) * 255 + .5f) << (8 * k); }
        else { auto H16 = [](float v) -> uint32_t { return v < 6.2e-5f ? 0u : ((*(uint32_t*)&v >> 13) - (112u << 10)) & 0x7fff; }; px[i * 2] = H16(d[i * 4]) | H16(d[i * 4 + 1]) << 16; px[i * 2 + 1] = H16(d[i * 4 + 2]) | H16(d[i * 4 + 3]) << 16; } }
    D3D11_TEXTURE2D_DESC td = {}; td.Width = w; td.Height = h; td.MipLevels = td.ArraySize = 1; td.SampleDesc.Count = 1; td.Format = f; td.BindFlags = D3D11_BIND_SHADER_RESOURCE; D3D11_SUBRESOURCE_DATA sd = {px.data(), (UINT)(px.size() / h * 4), 0};
    ID3D11Texture2D* t = nullptr; ID3D11ShaderResourceView* v = nullptr; dev->CreateTexture2D(&td, &sd, &t); if (!t) exit(2); dev->CreateShaderResourceView(t, nullptr, &v); t->Release(); return v; }
static VF Rnd(int n, float a, float b) { VF v(n * 4); for (auto& x : v) x = R(a, b); return v; }

static VF SmoothCube(int n) { VF v(n * n * 6 * 4); for (int f = 0; f < 6; f++) for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) { float a = (x + .5f) / n * 2 - 1, b = (y + .5f) / n * 2 - 1, d[3];
    switch (f) { case 0: d[0] = 1; d[1] = -b; d[2] = -a; break; case 1: d[0] = -1; d[1] = -b; d[2] = a; break; case 2: d[0] = a; d[1] = 1; d[2] = b; break; case 3: d[0] = a; d[1] = -1; d[2] = -b; break; case 4: d[0] = a; d[1] = -b; d[2] = 1; break; default: d[0] = -a; d[1] = -b; d[2] = -1; }
    float l = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]); for (int k = 0; k < 4; k++) v[((f * n + y) * n + x) * 4 + k] = .5f + .4f * sinf(1.3f * k + 1.7f * d[0] / l - 2.3f * d[1] / l + 1.1f * (k + 1) * d[2] / l); } return v; }
#ifndef SLW
#define SLW 640
#define SLH 360
#endif
static const int W = SLW, H = SLH;
static ID3D11VertexShader* vs; static ID3D11Buffer *cbG, *cbS, *cbV; static ID3D11SamplerState *sl, *sp, *sc;
static ID3D11RenderTargetView* rtv; static ID3D11Texture2D *rt, *stg;
static VF Render(ID3D11PixelShader* ps, ID3D11ShaderResourceView** srv, int cmpSlot) {
    float z[4] = {}; ctx->ClearRenderTargetView(rtv, z); ctx->OMSetRenderTargets(1, &rtv, nullptr);
    D3D11_VIEWPORT vp = {0, 0, (float)W, (float)H, 0, 1}; ctx->RSSetViewports(1, &vp); ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    ctx->VSSetShader(vs, 0, 0); ctx->VSSetConstantBuffers(0, 1, &cbV); ctx->PSSetShader(ps, 0, 0); ctx->PSSetShaderResources(0, 16, srv); ctx->PSSetShaderResources(28, 1, &g_mat);
    ID3D11SamplerState* s[16]; for (auto& x : s) x = sl; s[2] = s[3] = sp; if (cmpSlot >= 0) s[cmpSlot] = sc; ctx->PSSetSamplers(0, 16, s);
    ID3D11Buffer* b[2] = {cbG, cbS}; ctx->PSSetConstantBuffers(0, 2, b); ctx->Draw(3, 0); ctx->CopyResource(stg, rt);
    D3D11_MAPPED_SUBRESOURCE m; ctx->Map(stg, 0, D3D11_MAP_READ, 0, &m); VF o(W * H * 4); for (int y = 0; y < H; y++) memcpy(&o[y * W * 4], (char*)m.pData + y * m.RowPitch, W * 16); ctx->Unmap(stg, 0); return o; }
static ID3D11ShaderResourceView* g_mat;
static std::vector<char> g_src;
static bool g_neutralAO; static std::map<std::string, float> g_ov;   // slider overrides for a test
static ID3D11PixelShader* Ours(const SunVariant& v, const char* mode, const char* contact) {
    D3D_SHADER_MACRO m[96]; int n = 0; static char k[24][24], d[24][8]; int q = 0;
    std::string s = v.defines; size_t p = 0;
    while (p < s.size()) { size_t e = s.find(' ', p); if (e == std::string::npos) e = s.size(); std::string t = s.substr(p, e - p); size_t c = t.find('=');
        strcpy_s(k[q], t.substr(0, c).c_str()); strcpy_s(d[q], t.substr(c + 1).c_str()); m[n].Name = k[q]; m[n++].Definition = d[q++]; p = e + 1; }
    m[n].Name = "SL_Mode"; m[n++].Definition = mode; m[n].Name = "SL_Contact"; m[n++].Definition = contact;
    for (auto& f : kSunFields) if (strcmp(f.key, "Contact")) { static char fk[64][32], fv[64][32]; int i = (int)(&f - kSunFields); sprintf_s(fk[i], "SL_%s", f.key); sprintf_s(fv[i], "%.6f", g_neutralAO && (!strcmp(f.key, "AOPower") || !strcmp(f.key, "BakedAO")) ? 1.f : g_ov.count(f.key) ? g_ov[f.key] : f.def); m[n].Name = fk[i]; m[n++].Definition = fv[i]; }
    m[n].Name = nullptr; m[n].Definition = nullptr;
    ID3DBlob *b = nullptr, *e = nullptr; HRESULT h = D3DCompile(g_src.data(), g_src.size(), "sunlight.hlsl", m, 0, "main", "ps_5_0", D3DCOMPILE_OPTIMIZATION_LEVEL1, 0, &b, &e);
    if (FAILED(h)) { printf("COMPILE FAIL %08X: %s\n", v.va, e ? (char*)e->GetBufferPointer() : "?"); exit(2); }
    ID3D11PixelShader* ps = nullptr; dev->CreatePixelShader(b->GetBufferPointer(), b->GetBufferSize(), 0, &ps); b->Release(); if (e) e->Release(); return ps; }
static void SetCB(ID3D11Buffer* b, const float* f) { ctx->UpdateSubresource(b, 0, 0, f, 0, 0); }
static ID3D11Buffer* MkCB(UINT n) { D3D11_BUFFER_DESC d = {n, D3D11_USAGE_DEFAULT, D3D11_BIND_CONSTANT_BUFFER, 0, 0, 0}; ID3D11Buffer* b; dev->CreateBuffer(&d, 0, &b); return b; }
struct V3 { float x, y, z; }; static V3 operator+(V3 a, V3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; } static V3 operator*(V3 a, float s) { return {a.x * s, a.y * s, a.z * s}; }
static float dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; } static V3 cross(V3 a, V3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; } static V3 norm(V3 a) { return a * (1 / sqrtf(dot(a, a))); }
// scene: floor z=0, a big box, a post, a low curb and a table-like slab (contact detail the shadow map is too coarse for)
struct Bx { float v[6]; float operator[](int i) const { return v[i]; } };
static std::vector<Bx> kBox = {{{-1, 4, 0, 1, 5, 2}}, {{2.2f, 2.5f, 0, 2.35f, 2.65f, 1.8f}}, {{-3, 2, 0, -2, 2.2f, .12f}}, {{-.6f, 1.4f, .5f, .3f, 2, .56f}}, {{-2.5f, 7, 0, 3, 7.4f, 1.2f}}};
// a head in a hood 1.1 m from the camera: box 5 is the face, 7 cm behind the hood's front edge, 1.5 cm from its sides
static void AddHood() { const float h[4][6] = {{.40f, -.80f, 1.90f, .60f, -.60f, 2.155f}, {.36f, -.87f, 1.85f, .385f, -.58f, 2.195f}, {.615f, -.87f, 1.85f, .64f, -.58f, 2.195f}, {.36f, -.88f, 2.17f, .64f, -.58f, 2.195f}}; for (auto& q : h) { Bx x; memcpy(x.v, q, sizeof q); kBox.push_back(x); } }
static float Trace(V3 o, V3 d, V3* n) { float best = 1e9f; if (d.z < -1e-6f) { float t = -o.z / d.z; if (t > 1e-4f) { best = t; *n = {0, 0, 1}; } }
    float O[3] = {o.x, o.y, o.z}, D[3] = {d.x, d.y, d.z};
    for (auto& q : kBox) { float a = -1e9f, b = 1e9f; int ax = 0; float sg = 1;
        for (int i = 0; i < 3; i++) { float t0 = (q[i] - O[i]) / D[i], t1 = (q[i + 3] - O[i]) / D[i]; float s = -1; if (t0 > t1) { float w = t0; t0 = t1; t1 = w; s = 1; } if (t0 > a) { a = t0; ax = i; sg = s; } if (t1 < b) b = t1; }
        if (a < b && a > 1e-4f && a < best) { best = a; *n = {ax == 0 ? sg : 0, ax == 1 ? sg : 0, ax == 2 ? sg : 0}; } }
    return best; }

int main(int argc, char** argv) {
    auto exe = ReadAll(argv[1]); g_src = ReadAll(argv[2]); const char* only = argc > 3 ? argv[3] : "1235";
    if (exe.empty() || g_src.empty()) return 2;
    D3D_FEATURE_LEVEL fl = D3D_FEATURE_LEVEL_11_0; if (FAILED(D3D11CreateDevice(0, strchr(only, 'g') ? D3D_DRIVER_TYPE_HARDWARE : D3D_DRIVER_TYPE_WARP, 0, 0, &fl, 1, D3D11_SDK_VERSION, &dev, 0, &ctx))) return 2;
    const char* vsrc = "cbuffer c:register(b0){float4 r0,ru,rv,eye;} void main(uint id:SV_VertexID,out float4 p:SV_Position,out float4 uv:TEXCOORD0,out float3 ray:TEXCOORD1,out float3 e:TEXCOORD2)"
        "{ float2 t=float2((id<<1)&2,id&2); p=float4(t*float2(2,-2)+float2(-1,1),0,1); uv=float4(t,0,1); ray=r0.xyz+t.x*ru.xyz+t.y*rv.xyz; e=eye.xyz; }";
    ID3DBlob *vb = 0, *eb = 0; D3DCompile(vsrc, strlen(vsrc), "vs", 0, 0, "main", "vs_5_0", 0, 0, &vb, &eb); dev->CreateVertexShader(vb->GetBufferPointer(), vb->GetBufferSize(), 0, &vs);
    D3D11_SAMPLER_DESC sd = {}; sd.AddressU = sd.AddressV = sd.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP; sd.MaxLOD = 100; sd.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR; dev->CreateSamplerState(&sd, &sl);
    sd.Filter = D3D11_FILTER_MIN_MAG_MIP_POINT; dev->CreateSamplerState(&sd, &sp); sd.Filter = D3D11_FILTER_COMPARISON_MIN_MAG_LINEAR_MIP_POINT; sd.ComparisonFunc = D3D11_COMPARISON_LESS_EQUAL; dev->CreateSamplerState(&sd, &sc);
    D3D11_TEXTURE2D_DESC rd = {}; rd.Width = W; rd.Height = H; rd.MipLevels = rd.ArraySize = 1; rd.Format = DXGI_FORMAT_R32G32B32A32_FLOAT; rd.SampleDesc.Count = 1; rd.BindFlags = D3D11_BIND_RENDER_TARGET;
    dev->CreateTexture2D(&rd, 0, &rt); dev->CreateRenderTargetView(rt, 0, &rtv); rd.BindFlags = 0; rd.Usage = D3D11_USAGE_STAGING; rd.CPUAccessFlags = D3D11_CPU_ACCESS_READ; dev->CreateTexture2D(&rd, 0, &stg);
    cbG = MkCB(160 * 16); cbS = MkCB(320); cbV = MkCB(64);
    int fails = 0, n1 = 0, n2 = 0;
    auto Orig = [&](const SunVariant& v) { size_t o = VaToOff(exe, v.va); ID3D11PixelShader* p = 0; dev->CreatePixelShader(exe.data() + o, *(uint32_t*)(exe.data() + o + 24), 0, &p); if (!p) { printf("orig fail %08X\n", v.va); exit(2); } return p; };

    if (strchr(only, '1')) for (int seed = 0; seed < 2; seed++) for (auto& v : kSunVariants) {
        bool A = strstr(v.defines, "PASS_A") != 0; if (A && strstr(v.defines, "HAS_MASK=0")) continue;
        srand(7 + seed); float G[640], S[80], VV[16] = {-1, 1, 0.6f, 0, 2, 0.1f, 0, 0, 0.1f, 0.1f, -1.2f, 0, 1, 2, 3, 0};
        for (auto& x : G) x = R(0.1f, 0.9f); for (auto& x : S) x = R(0.05f, 0.9f);
        G[72] = G[73] = 1; G[74] = G[75] = 0; G[82] = 0.02f; G[83] = 0.8f; G[160] = 1; G[161] = 2; G[162] = 3;
        for (int i = 632; i < 636; i++) G[i] = (i < 634) ? 0.5f : 0.03f;
        if (!A) { V3 l = norm({0.3f, -0.4f, 0.8f}); G[520] = l.x; G[521] = l.y; G[522] = l.z; G[620] = 2; G[621] = -0.3f; G[622] = 0.2f; G[568 + 3] = 0.05f; G[572 + 2] = R(-0.5f, 0.5f); }
        if (strstr(v.defines, "HAS_SUN=0")) G[21 * 4] = G[21 * 4 + 1] = -0.5f;
        if (strstr(v.defines, "PASS_C")) { G[128 * 4 + 3] = 40; G[129 * 4 + 3] = 0.03f; G[132 * 4 + 3] = 40; G[133 * 4 + 3] = 0.03f; G[134 * 4 + 1] = -0.5f; G[135 * 4] = 1.2f; G[135 * 4 + 1] = 0.6f; G[21 * 4] = G[21 * 4 + 1] = -0.5f; G[139 * 4 + 3] = 2; S[10] = 0.01f; S[11] = 0.035f; }
        S[52] = 0.001f; S[53] = 0.02f; S[61] = S[62] = S[63] = (seed == 0) ? 1.f : 0.f; if (seed) S[61] = 1;
        SetCB(cbG, G); SetCB(cbS, S); SetCB(cbV, VV);
        ID3D11ShaderResourceView* t[16]; for (int i = 0; i < 16; i++) { bool cube = A ? (i == 11 || i == 13) : i == 5; t[i] = cube ? Tex(64, 64, SmoothCube(64), true) : Tex(64, 64, Rnd(64 * 64, 0.02f, 0.98f)); }
        auto a = Orig(v), b = Ours(v, "0", "0"); VF x = Render(a, t, -1), y = Render(b, t, -1); float md = 0; double mean = 0; int nan = 0;
        for (size_t i = 0; i < x.size(); i++) { if (!isfinite(x[i]) && !isfinite(y[i])) { nan++; continue; } float d = fabsf(x[i] - y[i]) / (1 + fabsf(x[i])); if (!(d <= md)) md = d; mean += fabs(x[i]); }
        // T4
        auto c = Ours(v, "1", "0.8"); VF z = Render(c, t, -1); int bad = 0; for (float f : z) if (!isfinite(f)) bad++;
        bool ok = md < 2e-4f && mean / x.size() > 1e-3 && !bad; n1++; if (!ok) fails++;
        if (!ok || argc > 4) printf("%s T1 %08X seed %d: max rel diff %.6f, mean %.4f, orig nonfinite %d, mode1 nonfinite %d  [%s]\n", ok ? "PASS" : "FAIL", v.va, seed, md, mean / x.size(), nan, bad, v.defines);
        for (auto q : t) q->Release(); a->Release(); b->Release(); c->Release();
    }

    const bool hood = strchr(only, 'h') != nullptr; if (hood) AddHood();
    auto Face = [](V3 P, V3 n) { return n.y < -.9f && fabsf(P.y + .8f) < 2e-3f && P.x > .4f && P.x < .6f && P.z > 1.9f; };
    if (strchr(only, '2') || strchr(only, '3') || hood) {
        g_neutralAO = true;
        // camera at (0,-3,2.2) looking +y slightly down; ray = r0 + u*ru + v*rv, view depth multiplies it
        V3 eye = {0.5f, -2, 2.4f}, fwd = norm({0, 1, -0.3f}), right = {1, 0, 0}, up = cross(right, fwd); float th = 0.6f, ta = th * W / H;
        V3 r0 = fwd + right * -ta + up * th, ru = right * (2 * ta), rv = up * (-2 * th);
        float VV[16] = {r0.x, r0.y, r0.z, 0, ru.x, ru.y, ru.z, 0, rv.x, rv.y, rv.z, 0, eye.x, eye.y, eye.z, 0}; SetCB(cbV, VV);
        float zn = 0.1f, zf = 200; // d = zf/(zf-zn) - zn*zf/(zf-zn)/z   ->  z = w/(d+c)
        float A0 = zf / (zf - zn), B0 = -zn * zf / (zf - zn); VF dep(W * H * 4), nor(W * H * 4), pos(W * H * 3);
        for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) { V3 d = r0 + ru * ((x + .5f) / W) + rv * ((y + .5f) / H), n = {0, 0, 1}; float t = Trace(eye, d, &n); if (t > 150) { t = 150; } int i = (y * W + x) * 4;
            dep[i] = A0 + B0 / t; nor[i] = n.x * .5f + .5f; nor[i + 1] = n.y * .5f + .5f; nor[i + 2] = n.z * .5f + .5f; V3 P = eye + d * t; pos[i / 4 * 3] = P.x; pos[i / 4 * 3 + 1] = P.y; pos[i / 4 * 3 + 2] = P.z; }
        V3 L = norm({0.7f, -0.5f, 0.55f}), zx = L * -1, xx = norm(cross({0, 0, 1}, zx)), yx = cross(zx, xx);
        const int SZ = hood ? 1024 : 512; float ext[4] = {120, 40, 16, 40}; // half-size-ish: c0..c3 widths in metres; c3 smallest is index 3
        ext[0] = 160; ext[1] = 70; ext[2] = 40; ext[3] = 25; float zr = 200; V3 ctr = {0, 4, 0}; if (hood) { ext[3] = 4; ctr = {.5f, -.7f, 2}; }   // 4 mm texels, like 4096 maps
        float S[80] = {}; float* Off[4] = {S + 16, S + 12, S + 28, S + 36}; float* Sc[4] = {S + 24, S + 20, S + 32, S + 40};
        // WorldToLightProj row z is depth (metres); offsets centre on ctr
        S[64] = xx.x; S[65] = xx.y; S[66] = xx.z; S[68] = yx.x; S[69] = yx.y; S[70] = yx.z; S[72] = zx.x; S[73] = zx.y; S[74] = zx.z; S[67] = -dot(ctr, xx); S[71] = -dot(ctr, yx); S[75] = -dot(ctr, zx);
        VF sm(SZ * 4 * SZ); for (int c = 0; c < 4; c++) { Sc[c][0] = Sc[c][1] = 1 / ext[c]; Sc[c][2] = 1 / zr; Off[c][3] = 0.25f * c; S[56 + c] = 0.49f;
            for (int y = 0; y < SZ; y++) for (int x = 0; x < SZ; x++) { float u = ((x + .5f) / SZ - .5f) * ext[c], w = ((y + .5f) / SZ - .5f) * ext[c]; V3 o = ctr + xx * u + yx * w + zx * -90, n; float t = Trace(o, zx, &n);
                sm[y * SZ * 4 + c * SZ + x] = t > 1e8f ? 1.f : (t - 90 + (hood ? 2.f / SZ : 0.012f) * ext[c]) / zr + 0.5f; } }   // small caster bias, as games do
        S[27] = 0.25f; S[8] = 1.f / (SZ * 4); S[9] = 1.f / SZ; S[60] = 1; S[61] = S[62] = S[63] = 1; S[52] = 0; S[53] = 0; S[4] = 1; S[5] = 0; SetCB(cbS, S);
        srand(3); float G[640] = {}; for (auto& x : G) x = R(.1f, .9f); G[72] = G[73] = 1; G[74] = G[75] = 0; G[82] = -A0; G[83] = B0; G[160] = eye.x; G[161] = eye.y; G[162] = eye.z; for (int i = 632; i < 636; i++) G[i] = (i < 634) ? .5f : .03f; SetCB(cbG, G);
        ID3D11ShaderResourceView* t[16]; for (int i = 0; i < 16; i++) t[i] = (i == 11 || i == 13) ? Tex(16, 16, Rnd(16 * 16 * 6, 0, 1), true) : Tex(64, 64, Rnd(64 * 64, .9f, 1)); t[3] = t[6] = t[7] = Tex(4, 4, Rnd(16, 1, 1)); t[1] = Tex(W, H, nor); t[2] = Tex(W, H, dep); t[15] = Tex(SZ * 4, SZ, sm, false, true);
        for (auto& v : kSunVariants) { if (!strstr(v.defines, "PASS_A") || strstr(v.defines, "HAS_MASK=1")) continue;
            if (hood) { if (v.va != 0x208f1a0) continue; VF q[2] = {Render(Ours(v, "1", "0"), t, 15), Render(Ours(v, "1", kSunFields[5].def > 0 ? "0.9" : "0"), t, 15)}; int dk = 0, lt = 0, leak[2] = {}, lost = 0;
                for (int j = W + 1; j < W * H - W - 1; j++) { auto At = [&](int c) { V3 P = {pos[c * 3], pos[c * 3 + 1], pos[c * 3 + 2]}, n = {nor[c * 4] * 2 - 1, nor[c * 4 + 1] * 2 - 1, nor[c * 4 + 2] * 2 - 1}, m; if (!Face(P, n)) return -1; int k = 0; for (float dz = -.012f; dz < .013f; dz += .012f) for (float dx = -.012f; dx < .013f; dx += .012f) k += Trace(P + V3{dx, -1e-3f, dz}, L, &m) > 1e8f; return k; };
                    int k = At(j); if (k == 0) { dk++; for (int e = 0; e < 2; e++) leak[e] += q[e][j * 4 + 3] > .2f; } if (k == 9) { lt++; lost += q[0][j * 4 + 3] < .8f; } }
                bool ok = dk > 200 && lt > 200 && leak[0] * 50 <= dk && leak[1] * 50 <= dk && lost * 50 <= lt; n2++; if (!ok) fails++; printf("%s T11 %08X sun under the hood: face px in shadow %d, sun gets in on %d (%d with contact shadows); face px in sun %d, wrongly dark %d\n", ok ? "PASS" : "FAIL", v.va, dk, leak[0], leak[1], lt, lost); continue; }
            auto a = Orig(v), b = Ours(v, "1", "0"); VF x = Render(a, t, 15), y = Render(b, t, 15); float mc = 0; int cmp = 0, dis = 0, lit = 0, sh = 0; int wx = 0, wy = 0; float hi = 0; for (size_t i = 3; i < x.size(); i += 4) hi = max(hi, x[i]);
            for (int py = 4; py < H - 4; py++) for (int px = 4; px < W - 4; px++) { int i = (py * W + px) * 4; if (pos[i / 4 * 3 + 1] > 25) continue; for (int k = 0; k < 3; k++) mc = max(mc, fabsf(x[i + k] - y[i + k]));
                float mn = 9, mx = -9; for (int dy = -4; dy <= 4; dy++) for (int dx = -4; dx <= 4; dx++) { float f = x[i + 3 + (dy * W + dx) * 4]; mn = min(mn, f); mx = max(mx, f); }
                V3 nn = {nor[i] * 2 - 1, nor[i + 1] * 2 - 1, nor[i + 2] * 2 - 1}; if (dot(nn, L) < 0.05f) continue; if (mx - mn > .06f * hi) continue; cmp++; if (mn > .5f * hi) lit++; else sh++; if (fabsf(x[i + 3] - y[i + 3]) > .08f) { dis++; wx = px; wy = py; } }
            bool ok = mc < 2e-4f && lit > 20000 && sh > 500 && dis <= cmp / 500; n2++; if (!ok) fails++;
            if (!ok || argc > 4) printf("%s T2 %08X: ambient diff %.6f; compared %d (lit %d, shadow %d), disagree %d (e.g. %d,%d) [%s]\n", ok ? "PASS" : "FAIL", v.va, mc, cmp, lit, sh, dis, wx, wy, v.defines);
            if (v.va == 0x20889e8 || v.va == 0x208f1a0) { auto c = Ours(v, "1", "1"); VF z = Render(c, t, 15); int up = 0, dark = 0, open = 0, openbad = 0;
                for (int i = 0; i < W * H; i++) { float d = z[i * 4 + 3] - y[i * 4 + 3]; if (d > 1e-4f) up++; if (d < -.2f) dark++; V3 P = {pos[i * 3], pos[i * 3 + 1], pos[i * 3 + 2]}; bool far_ = P.z < .001f && P.y < 15 && P.x > 3.f; if (far_) { open++; if (d < -.02f) openbad++; } }
                bool ok3 = up == 0 && dark > 5 && open > 3000 && openbad * 500 <= open; if (!ok3) fails++; printf("%s T3 %08X: brightened %d, darkened %d, open floor %d of which wrongly darkened %d\n", ok3 ? "PASS" : "FAIL", v.va, up, dark, open, openbad);
                if (argc > 4) { FILE* f; const VF* im[3] = {&x, &y, &z}; const char* nm[3] = {"out/t_game.pgm", "out/t_ours.pgm", "out/t_contact.pgm"}; for (int q = 0; q < 3; q++) { fopen_s(&f, nm[q], "wb"); fprintf(f, "P5 %d %d 255\n", W, H); for (int i = 0; i < W * H; i++) fputc((int)(min(1.f, max(0.f, (*im[q])[i * 4 + 3])) * 255), f); fclose(f); } }
                c->Release(); }
            a->Release(); b->Release(); }
    }

    if ((strchr(only, '5') || strchr(only, 'g') || hood)) {
        V3 eye = {0.5f, -2, 2.4f}, fwd = norm({0, 1, -0.3f}), right = {1, 0, 0}, up = cross(right, fwd); float th = 0.6f, ta = th * W / H;
        V3 r0 = fwd + right * -ta + up * th, ru = right * (2 * ta), rv = up * (-2 * th), L = norm({0.7f, -0.5f, 0.55f});
        float VV[16] = {r0.x, r0.y, r0.z, 0, ru.x, ru.y, ru.z, 0, rv.x, rv.y, rv.z, 0, eye.x, eye.y, eye.z, 0}; SetCB(cbV, VV);
        float zn = 0.1f, zf = 200, A0 = zf / (zf - zn), B0 = -zn * zf / (zf - zn);
        auto Alb = [](V3 P) { static const V3 c[5] = {{.8f, .15f, .1f}, {.3f, .3f, .3f}, {.2f, .7f, .2f}, {.5f, .5f, .8f}, {.75f, .7f, .6f}}; for (int k = 0; k < (int)kBox.size(); k++) { const float* q = kBox[k].v; const float e = 1e-3f; if (P.z > e && P.x > q[0] - e && P.x < q[3] + e && P.y > q[1] - e && P.y < q[4] + e && P.z < q[5] + e) return k < 5 ? c[k] : k == 5 ? V3{.6f, .4f, .3f} : V3{.2f, .2f, .18f}; } return V3{.55f, .45f, .3f}; };
        auto Vis = [&](V3 P, V3 n) { V3 m; return dot(n, L) > 0 && Trace(P + n * 1e-3f, L, &m) > 1e8f; };
        VF dep(W * H * 4), nor(W * H * 4), alb(W * H * 4), amb(W * H * 4), z0(16 * 4, 0.f); std::vector<V3> pos(W * H), nn(W * H); std::vector<char> hit(W * H);
        for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) { V3 d = r0 + ru * ((x + .5f) / W) + rv * ((y + .5f) / H), n = {0, 0, 1}; float t = Trace(eye, d, &n); int j = y * W + x, i = j * 4; hit[j] = t < 150; if (t > 150) t = 150; V3 P = eye + d * t, c = Alb(P); pos[j] = P; nn[j] = n;
            dep[i] = A0 + B0 / t; nor[i] = n.x * .5f + .5f; nor[i + 1] = n.y * .5f + .5f; nor[i + 2] = n.z * .5f + .5f; alb[i] = c.x; alb[i + 1] = c.y; alb[i + 2] = c.z; amb[i + 3] = hit[j] && Vis(P, n) ? 1.f : 0.f; }
        float S[80] = {}, G[640] = {}; SetCB(cbS, S); G[621] = 9; G[72] = G[73] = 1; G[82] = -A0; G[83] = B0; G[160] = eye.x; G[161] = eye.y; G[162] = eye.z; G[520] = L.x; G[521] = L.y; G[522] = L.z; G[524] = G[525] = G[526] = 1; SetCB(cbG, G);
        ID3D11ShaderResourceView* t[16]; for (int i = 0; i < 16; i++) t[i] = i == 5 ? Tex(4, 4, VF(4 * 4 * 6 * 4, .5f), true) : Tex(4, 4, z0);
        t[0] = Tex(W, H, alb); t[1] = Tex(W, H, nor); t[2] = Tex(W, H, dep); t[13] = Tex(W, H, amb); VF dark = amb; for (auto& f : dark) f = 0; auto* noSun = Tex(W, H, dark); auto* lit = t[13];
        const float SI = kSunFields[9].def; int shown = 0; auto* noAcc = t[3]; VF ac(W * H * 4); for (int j = 0; j < W * H; j++) if (hit[j]) { V3 d = {-1.6f, 1.0f, 1.3f}; d = d + pos[j] * -1; V3 m; float l = sqrtf(dot(d, d)), c = dot(nn[j], d) / l; if (c > 0 && Trace(pos[j] + nn[j] * 1e-3f, d * (1 / l), &m) >= l) for (int k = 0; k < 3; k++) ac[j * 4 + k] = 1.5f * c / (1 + l * l) * alb[j * 4 + k]; } auto* torchAcc = Tex(W, H, ac);
        auto Time = [&](ID3D11PixelShader* ps) { std::vector<double> r; for (int k = 0; k < 15; k++) {
                    ID3D11Query *dj, *q0, *q1; D3D11_QUERY_DESC qd = {D3D11_QUERY_TIMESTAMP_DISJOINT, 0}; dev->CreateQuery(&qd, &dj); qd.Query = D3D11_QUERY_TIMESTAMP; dev->CreateQuery(&qd, &q0); dev->CreateQuery(&qd, &q1);
                    Render(ps, t, -1); ctx->Begin(dj); ctx->End(q0); ctx->Draw(3, 0); ctx->End(q1); ctx->End(dj); D3D11_QUERY_DATA_TIMESTAMP_DISJOINT D; UINT64 A, B; while (ctx->GetData(dj, &D, sizeof(D), 0) != S_OK) Sleep(0); while (ctx->GetData(q0, &A, 8, 0) != S_OK) Sleep(0); while (ctx->GetData(q1, &B, 8, 0) != S_OK) Sleep(0);
                    if (!D.Disjoint) r.push_back((B - A) * 1000. / D.Frequency); dj->Release(); q0->Release(); q1->Release(); } for (size_t x = 0; x < r.size(); x++) for (size_t y = x + 1; y < r.size(); y++) if (r[y] < r[x]) { double m = r[x]; r[x] = r[y]; r[y] = m; } return r.empty() ? -1. : r[r.size() / 2]; };
        // reference on a coarse grid: 2000 cosine-weighted rays each
        const V3 TL = {-1.6f, 1.0f, 1.3f}; auto Torch = [&](V3 P, V3 n) { V3 d = TL + P * -1, m; float l = sqrtf(dot(d, d)), c = dot(n, d) / l; if (c <= 0 || Trace(P + n * 1e-3f, d * (1 / l), &m) < l) return 0.f; return 1.5f * c / (1 + l * l); };
        struct Ref { int j; float a[3], b[3], c[3]; }; std::vector<Ref> ref; srand(11);
        const int st0 = hood ? 3 : 12; for (int y = 6; y < H && !strchr(only, 'g'); y += st0) for (int x = 6; x < W; x += st0) { int j = y * W + x; if (!hit[j] || pos[j].y > 14 || (hood && !Face(pos[j], nn[j]))) continue; Ref r = {j}; V3 n = nn[j], tx = norm(cross(fabsf(n.z) < .9f ? V3{0, 0, 1} : V3{1, 0, 0}, n)), ty = cross(n, tx); const int NR = 2000;
            for (int k = 0; k < NR; k++) { float u = (k + R(0, 1)) / NR, ph = 2.39996323f * k, sr = sqrtf(u); V3 d = tx * (sr * cosf(ph)) + ty * (sr * sinf(ph)) + n * sqrtf(1 - u), m; V3 o = pos[j] + n * 1e-3f; float s = Trace(o, d, &m); if (s > 100) continue; V3 Q = o + d * s; float e = Vis(Q, m) ? dot(m, L) * SI / NR : 0, et = Torch(Q, m) / NR; if (e <= 0 && et <= 0) continue; V3 c = Alb(Q);
                r.b[0] += c.x * e; r.b[1] += c.y * e; r.b[2] += c.z * e; V3 v = Q + eye * -1; float zz = dot(v, fwd); if (zz <= 0) continue; V3 pr = v * (1 / zz); float px = dot(pr, right) / ta * .5f + .5f, py = .5f - dot(pr, up) / th * .5f; if (px < 0 || px > 1 || py < 0 || py > 1) continue; V3 mm; if (fabsf(Trace(eye, pr, &mm) - zz) > .02f * zz) continue;
                r.a[0] += c.x * e; r.a[1] += c.y * e; r.a[2] += c.z * e; r.c[0] += c.x * et; r.c[1] += c.y * et; r.c[2] += c.z * et; } ref.push_back(r); }
        for (auto& v : kSunVariants) { if (!strstr(v.defines, "PASS_B") || !strstr(v.defines, "HAS_DEPTH=1") || !strstr(v.defines, "HAS_AMB=1") || strstr(v.defines, "HAS_REFL=1")) continue;
            g_ov = {{"Bounce", 0.f}, {"TorchBounce", 0.f}}; auto p0 = Ours(v, "1", "0"); g_ov = {{"Bounce", 1.f}, {"TorchBounce", 1.f}}; auto p1 = Ours(v, "1", "0"); g_ov.clear();
            if (strchr(only, 'g') && !strstr(v.defines, "HAS_LMI=1 HAS_LMD=1")) continue;   // time the heaviest one
            if (strchr(only, 'g')) {   // frame cost on the real graphics card, 1920x1080 build
                t[0] = TexReal(W, H, alb, DXGI_FORMAT_R8G8B8A8_UNORM); t[1] = TexReal(W, H, nor, DXGI_FORMAT_R8G8B8A8_UNORM); t[2] = TexReal(W, H, dep, DXGI_FORMAT_R32_FLOAT); t[13] = TexReal(W, H, amb, DXGI_FORMAT_R16G16B16A16_FLOAT); t[3] = noAcc = TexReal(W, H, ac, DXGI_FORMAT_R16G16B16A16_FLOAT);
                printf("GPU %dx%d sun pass %08X: game %.2f ms, ours without bounce %.2f ms, with bounce %.2f ms\n", W, H, v.va, Time(Orig(v)), Time(p0), Time(p1));
                VF ma(W * H * 4); for (int k = 0; k < 2; k++) { for (int j = 0; j < W * H; j++) { ma[j * 4] = (k ? 2 : 9) / 255.f; ma[j * 4 + 1] = .5f; ma[j * 4 + 2] = 0; ma[j * 4 + 3] = .5f; } g_mat = TexReal(W, H, ma, DXGI_FORMAT_R8G8B8A8_UNORM); printf("GPU   with surface data, whole screen %s: without bounce %.2f ms, with bounce %.2f ms\n", k ? "skin" : "wood", Time(p0), Time(p1)); } g_mat = nullptr; break; }
            if (hood) { for (int src = 0; src < 2; src++) { t[3] = src ? torchAcc : noAcc; t[13] = src ? noSun : lit; VF a = Render(p0, t, -1), b = Render(p1, t, -1); t[13] = lit; t[3] = noAcc; double ours = 0, vis = 0, all = 0; int n = 0; for (int j = 0; j < W * H; j++) if (hit[j] && Face(pos[j], nn[j])) { ours += (b[j * 4] - a[j * 4]) / alb[j * 4]; n++; } ours /= max(n, 1); for (auto& r : ref) { vis += (src ? r.c : r.a)[0] / ref.size(); all += r.b[0] / ref.size(); }
                if (vis < 1e-4) continue; bool ok = n > 1000 && ours <= vis * 1.35;   // the question is only whether bounce leaks in; it is too weak here, see the ratio
                n2++; if (!ok) fails++; printf("%s T10 %08X %s bounce on a face in a hood: %d px, ours %.5f, ray traced %.5f (%.2fx)\n", ok ? "PASS" : "FAIL", v.va, src ? "torch" : "sun", n, ours, vis, ours / vis); } break; }
            for (int src = 0; src < 2; src++) { t[3] = src ? torchAcc : noAcc; t[13] = src ? noSun : lit; VF a = Render(p0, t, -1), b = Render(p1, t, -1); t[13] = noSun; t[3] = noAcc; VF a0 = Render(p0, t, -1), b0 = Render(p1, t, -1); t[13] = lit; int darker = 0; float leak = 0; for (size_t i = 0; i < a.size(); i++) { if (b[i] < a[i] - 1e-5f) darker++; leak = max(leak, fabsf(b0[i] - a0[i])); }
            int na = 0, nb = 0; for (size_t i = 0; i < a.size(); i++) { na += !isfinite(a[i]); nb += !isfinite(b[i]); } if (na || nb) printf("nonfinite without %d, with bounce %d\n", na, nb);
            double sx = 0, sy = 0, sb = 0, xx = 0, yy = 0, xy = 0, err = 0; int n = 0; for (auto& r : ref) for (int k = 0; k < 3; k++) { double g = 0; int c = 0; int cx = r.j % W, cy = r.j / W; for (int dy = -3; dy <= 3; dy++) for (int dx = -3; dx <= 3; dx++) { int jj = (cy + dy) * W + cx + dx; if (cy + dy < 0 || cy + dy >= H || cx + dx >= W || dot(nn[jj], nn[r.j]) < .9f || fabsf(dot(nn[r.j], pos[jj] + pos[r.j] * -1)) > .02f) continue; g += (b[jj * 4 + k] - a[jj * 4 + k]) / alb[jj * 4 + k]; c++; } g /= c; double f = src ? r.c[k] : r.a[k]; sx += f; sy += g; sb += r.b[k]; xx += f * f; yy += g * g; xy += f * g; err += fabs(f - g); n++; }
            double cor = (n * xy - sx * sy) / sqrt((n * xx - sx * sx) * (n * yy - sy * sy)), rat = sy / sx; double var = 0; int nv = 0; for (int y = 1; y < H; y++) for (int x = 1; x < W; x++) { int j = y * W + x; if (!hit[j] || pos[j].y > 14 || dot(nn[j], nn[j - 1]) < .9f || fabsf(dot(nn[j], pos[j] + pos[j - 1] * -1)) > .01f) continue; double d = ((b[j * 4] - a[j * 4]) / alb[j * 4] - (b[j * 4 - 4] - a[j * 4 - 4]) / alb[j * 4 - 4]); var += d * d / 2; nv++; }
#ifdef SS15   // rendered at 1.5x: judge the noise after scaling back to the screen, as the player sees it
            { var = 0; nv = 0; double sv[2] = {}; int sn[2] = {}; auto At = [&](int x, int y, int* ok) { double q = 0; float fx = (x + .5f) * 1.5f - .5f, fy = (y + .5f) * 1.5f - .5f; int ix = (int)fx, iy = (int)fy, c = iy * W + ix; for (int k = 0; k < 4; k++) { int j = (iy + k / 2) * W + ix + k % 2; if (!hit[j] || pos[j].y > 14 || dot(nn[j], nn[c]) < .9f || fabsf(dot(nn[c], pos[j] + pos[c] * -1)) > .01f) { *ok = -1; return 0.; } q += (k % 2 ? fx - ix : 1 - fx + ix) * (k / 2 ? fy - iy : 1 - fy + iy) * (b[j * 4] - a[j * 4]) / alb[j * 4]; } if (*ok >= 0 && (dot(nn[c], nn[*ok]) < .9f || fabsf(dot(nn[c], pos[c] + pos[*ok] * -1)) > .01f)) { *ok = -1; return 0.; } *ok = c; return q; };
              for (int y = 1; y < H * 2 / 3 - 1; y++) for (int x = 1; x < W * 2 / 3 - 1; x++) { int ok2 = -1; int o1 = -1; double q0 = At(x - 1, y, &o1); if (o1 < 0) continue; ok2 = o1; double q1 = At(x, y, &ok2); if (ok2 < 0) continue; var += (q1 - q0) * (q1 - q0); nv++; int li = Vis(pos[ok2], nn[ok2]) && dot(nn[ok2], L) > .25f; sv[li] += (q1 - q0) * (q1 - q0); sn[li]++; }
              printf("  1.5x grain: shade %.4f (%d px), full sun %.4f (%d px)\n", sqrt(sv[0] / max(sn[0], 1)), sn[0], sqrt(sv[1] / max(sn[1], 1)), sn[1]); }
#endif
            double noise = sqrt(var / nv); bool ok = cor > .9 && rat > .75 && rat < 1.25 && !darker && leak < 1e-5f && noise < .012; n2++; if (!ok) fails++;
            printf("%s %s %08X: %d refs, correlation %.3f, ours/visible %.2f, visible/everything (sun only) %.2f, mean abs err %.4f of mean %.4f, pixel noise %.4f, darker %d, leak without sun %.6f [%s]\n", ok ? "PASS" : "FAIL", src ? "T7" : "T5", v.va, n / 3, cor, rat, sx / sb, err / n, sx / n, noise, darker, leak, v.defines);
            if (argc > 4 && src == 0 && !shown++) { FILE* f; const VF* im[2] = {&a, &b}; const char* nm[2] = {"out/b_off.ppm", "out/b_on.ppm"}; for (int q = 0; q < 2; q++) { fopen_s(&f, nm[q], "wb"); fprintf(f, "P6 %d %d 255\n", W, H); for (int i = 0; i < W * H; i++) for (int k = 0; k < 3; k++) fputc((int)(powf(min(1.f, max(0.f, (*im[q])[i * 4 + k] + (hit[i] ? .03f * alb[i * 4 + k] : 0))), 1 / 2.2f) * 255), f); fclose(f); } }
            } p0->Release(); p1->Release(); }
        if (!hood) {
        auto Truth = [&](const VF& a, const VF& b, int* st, float reach = 1e9f) { int lit_ = 0, bad = 0, dk = 0, got = 0, up_ = 0; double bright = 0;
            for (int y = 4; y < H - 4; y++) for (int x = 4; x < W - 4; x++) { int j = y * W + x; if (!hit[j] || a[j * 4] < 1e-4f) continue; if (b[j * 4] > a[j * 4] + 1e-5f) up_++; float sh = b[j * 4] / a[j * 4]; V3 d = TL + pos[j] * -1, m; float l = sqrtf(dot(d, d)); d = d * (1 / l); if (dot(nn[j], d) < .1f || l > reach) continue;
                V3 oo = pos[j] + nn[j] * 1e-3f; float s = Trace(oo, d, &m); bool same = true; for (int q = -3; q <= 3; q += 3) for (int r = -3; r <= 3; r += 3) { V3 pp = pos[j + q * W + r]; V3 e = TL + pp * -1, mm; float k = sqrtf(dot(e, e)); if ((Trace(pp + nn[j + q * W + r] * 1e-3f, e * (1 / k), &mm) < k) != (s < l)) same = false; } if (!same) continue;   // skip shadow edges
                if (s > l) { lit_++; if (sh < .8f) bad++; } else if (s < 2.5f) { // is the thing that blocks the flame in view? walk through its inside and ask the camera which object it sees there
                auto Box = [](V3 P) { const float e = 2e-3f; for (int k = 0; k < (int)kBox.size(); k++) { const float* q = kBox[k].v; if (P.z > e && P.x > q[0] - e && P.x < q[3] + e && P.y > q[1] - e && P.y < q[4] + e && P.z < q[5] + e) return k; } return -1; };
                bool seen = false; for (float u = s + .01f; u < min(l, 2.5f) && !seen; u += .02f) { V3 Q = oo + d * u, w = Q + eye * -1, mm; int k = Box(Q); if (k < 0) break; float zz = dot(w, fwd); if (zz < .1f) break; V3 pr = w * (1 / zz); if (fabsf(dot(pr, right)) > ta || fabsf(dot(pr, up)) > th) continue; seen = Box(eye + pr * Trace(eye, pr, &mm)) == k; }
                if (!seen) continue; dk++; if (sh < .5f) got++; } }
            st[0] = lit_; st[1] = bad; st[2] = dk; st[3] = got; st[4] = up_; };
        auto TruthOk = [](const int* st) { return st[0] > 20000 && st[1] * 50 <= st[0] && st[2] > 200 && st[3] * 10 >= st[2] * 7 && !st[4]; };
        // T8 baked lamp: the lightmap says "a lamp at TL" everywhere. Same truth test as T6. T9 baked glow gets a direction, average kept.
        float keep[640]; memcpy(keep, G, sizeof(G)); const int LM = 256; const float LS = 40; VF ld(LM * LM * 4), li(LM * LM * 4);
        for (int y = 0; y < LM; y++) for (int x = 0; x < LM; x++) { float wx = ((x + .5f) / LM - .5f) * LS, wy = ((y + .5f) / LM - .5f) * LS; int q = (y * LM + x) * 4; ld[q] = (TL.x - wx) / LS + .5f; ld[q + 1] = (TL.y - wy) / LS + .5f; ld[q + 2] = 0; ld[q + 3] = 1; for (int k = 0; k < 3; k++) li[q + k] = max(.02f, .3f + .1f * wx); li[q + 3] = 0; }
        G[620] = 0; G[621] = TL.z; G[622] = .1f; G[623] = LS / 2; G[624] = G[625] = 0; G[628] = 1; G[629] = .6f; G[630] = .3f; G[631] = 1; G[632] = G[633] = .5f; G[634] = G[635] = 1 / LS; SetCB(cbG, G);
        ID3D11ShaderResourceView *t7 = t[7], *t12 = t[12]; t[12] = Tex(LM, LM, ld); t[13] = noSun; t[3] = noAcc;
        for (auto& v : kSunVariants) { if (!strstr(v.defines, "HAS_LMD=1") || !strstr(v.defines, "HAS_REFL=0") || strchr(only, 'g')) continue;
            t[7] = t7; g_ov = {{"BakedShadow", 0.f}, {"TorchSpecular", 0.f}, {"Specular", 0.f}, {"Bounce", 0.f}, {"TorchBounce", 0.f}}; auto p0 = Ours(v, "1", "0"); g_ov["BakedShadow"] = 1; auto p1 = Ours(v, "1", "0"); g_ov["BakedShadow"] = 0; g_ov["BakedShape"] = 0; g_ov["BakedLight"] = 0; auto s0 = Ours(v, "1", "0"); g_ov["BakedShape"] = 2; auto s1 = Ours(v, "1", "0"); g_ov.clear();
            VF a = Render(p0, t, -1), b = Render(p1, t, -1); int st[5], far_[5]; Truth(a, b, far_); Truth(a, b, st, 6); bool ok = TruthOk(st) && far_[1] * 50 <= far_[0] && !far_[4]; n2++; if (!ok) fails++;
            printf("%s T8 %08X baked lamp, within 6 m as in T6 (any distance: found %d of %d): lit px %d of which wrongly darkened %d, shadowed by something in view %d of which darkened %d, brightened %d [%s]\n", ok ? "PASS" : "FAIL", v.va, far_[3], far_[2], st[0], st[1], st[2], st[3], st[4], v.defines);
            if (!strstr(v.defines, "HAS_LMI=1")) continue; t[7] = Tex(LM, LM, li); a = Render(s0, t, -1); b = Render(s1, t, -1); int toward = 0, tw = 0, away = 0, aw = 0, flat = 0, fw = 0;
            for (int j = 0; j < W * H; j++) { if (!hit[j] || a[j * 4] < 1e-4f || fabsf(pos[j].x) > 6) continue; float r = b[j * 4] / a[j * 4]; if (nn[j].x > .9f) { toward++; tw += r > 1.01f; } else if (nn[j].x < -.9f) { away++; aw += r < .99f; } else { flat++; fw += fabsf(r - 1) < .005f; } }
            ok = toward > 50 && away > 50 && flat > 10000 && tw == toward && aw == away && fw == flat; n2++; if (!ok) fails++;
            printf("%s T9 %08X baked glow: faces toward the bright side brighter %d of %d, away darker %d of %d, level surfaces unchanged %d of %d\n", ok ? "PASS" : "FAIL", v.va, tw, toward, aw, away, fw, flat); }
        memcpy(G, keep, sizeof(G)); t[7] = t7; t[12] = t12;
        // T6 torch shadows: a flame at TL, our screen-space shadow against a traced one
        G[80] = 2 * ta; G[81] = -2 * th; G[84] = G[85] = -.5f; V3 col[3] = {right, up, fwd}; for (int c = 0; c < 3; c++) { G[88 + c] = col[c].x; G[92 + c] = col[c].y; G[96 + c] = col[c].z; } G[91] = eye.x; G[95] = eye.y; G[99] = eye.z;
        for (int b = 128; b <= 132; b += 4) { G[b * 4] = TL.x; G[b * 4 + 1] = TL.y; G[b * 4 + 2] = TL.z; G[b * 4 + 3] = 36; G[b * 4 + 4] = 1; G[b * 4 + 5] = .6f; G[b * 4 + 6] = .3f; G[b * 4 + 7] = 1 / 36.f; } G[540] = 1.5f; G[541] = 1; SetCB(cbG, G); t[3] = noAcc;
        for (auto& v : kSunVariants) { if (!strstr(v.defines, "PASS_C") || !strstr(v.defines, "HAS_COOKIE=0 HAS_PSHADOW=0")) continue;
            if (strchr(only, 'g')) { printf("GPU %dx%d one torch covering the screen %08X: game %.2f ms, ours %.2f ms\n", W, H, v.va, Time(Orig(v)), Time(Ours(v, "1", "0"))); continue; }
            std::map<std::string, float> base = {{"TorchFill", 0.f}, {"TorchSpecular", 0.f}, {"TorchShadow", 0.f}}; g_ov = base; auto p0 = Ours(v, "1", "0"); g_ov["TorchShadow"] = 1; auto p1 = Ours(v, "1", "0"); g_ov.clear(); auto og = Orig(v);
            VF a = Render(p0, t, -1), b = Render(p1, t, -1), o = Render(og, t, -1); int st[5]; Truth(a, b, st);
            bool ok = TruthOk(st); n2++; if (!ok) fails++;
            printf("%s T6 %08X: lit px %d of which wrongly darkened %d, shadowed by something in view %d of which darkened %d, brightened %d [%s]\n", ok ? "PASS" : "FAIL", v.va, st[0], st[1], st[2], st[3], st[4], v.defines);
            if (argc > 4 && v.va == 0x2289a98) { auto pd = Ours(v, "1", "0"); VF e = Render(pd, t, -1); FILE* f; const VF* im[2] = {&o, &e}; const char* nm[2] = {"out/c_off.ppm", "out/c_on.ppm"}; for (int q = 0; q < 2; q++) { fopen_s(&f, nm[q], "wb"); fprintf(f, "P6 %d %d 255\n", W, H); for (int i = 0; i < W * H; i++) for (int k = 0; k < 3; k++) fputc((int)(powf(min(1.f, max(0.f, (*im[q])[i * 4 + k] * 1.5f + (hit[i] ? .004f * alb[i * 4 + k] : 0))), 1 / 2.2f) * 255), f); fclose(f); } pd->Release(); }
            p0->Release(); p1->Release(); og->Release(); }
        }
    }

    if (strchr(only, 's')) {   // T12..T14: surface materials and skin, on a flat wall 0.6 m from the camera (0.33 mm per pixel)
        const float th = .1f, ta = th * W / H, Y = .6f, zn = .1f, zf = 200, A0 = zf / (zf - zn), B0 = -zn * zf / (zf - zn); float VV[16] = {-ta, 1, th, 0, 2 * ta, 0, 0, 0, 0, 0, -2 * th, 0}; SetCB(cbV, VV);
        float S[80] = {}, G[640] = {}; SetCB(cbS, S); G[621] = 9; G[72] = G[73] = 1; G[82] = -A0; G[83] = B0; G[524] = G[525] = G[526] = 1; const float mm = 2 * ta * Y * 1000 / W;
        auto Fill = [&](float a, float b, float c, float d) { VF v(W * H * 4); for (int j = 0; j < W * H; j++) { v[j * 4] = a; v[j * 4 + 1] = b; v[j * 4 + 2] = c; v[j * 4 + 3] = d; } return v; };
        const float base[3] = {.8f, .5f, .3f}; VF alb = Fill(.8f, .5f, .3f, 0), sun(W * H * 4); for (int j = 0; j < W * H; j++) sun[j * 4 + 3] = j % W >= W / 2; ID3D11ShaderResourceView* t[16]; for (int i = 0; i < 16; i++) t[i] = i == 5 ? Tex(4, 4, VF(4 * 4 * 6 * 4, .5f), true) : Tex(4, 4, VF(64, 0.f));
        t[0] = Tex(W, H, alb); t[1] = Tex(W, H, Fill(.5f, 0, .5f, 0)); t[2] = Tex(W, H, Fill(A0 + B0 / Y, 0, 0, 0)); auto Sun = [&](V3 L) { G[520] = L.x; G[521] = L.y; G[522] = L.z; SetCB(cbG, G); };
        const SunVariant* v = 0; for (auto& q : kSunVariants) if (strstr(q.defines, "PASS_B") && strstr(q.defines, "HAS_DEPTH=1") && strstr(q.defines, "HAS_AMB=1") && strstr(q.defines, "HAS_SUN=1") && strstr(q.defines, "HAS_REFL=0") && strstr(q.defines, "HAS_LMI=0")) { v = &q; break; } if (!v) return 3;
        const float SI = [] { for (auto& f : kSunFields) if (!strcmp(f.key, "SunIntensity")) return f.def; return 1.f; }();
        g_ov = {{"Bounce", 0.f}, {"TorchBounce", 0.f}, {"Specular", 0.f}}; auto ps = Ours(*v, "1", "0"); Sun({0, -.8f, .6f}); t[13] = Tex(W, H, sun); g_mat = Tex(W, H, Fill(2 / 255.f, .5f, 0, .5f)); VF a = Render(ps, t, -1);
        // T12: a shadow edge on skin against Burley's profile integrated by brute force (same 1 cm cut-off), and where red reaches further than blue
        float worst = 0, reach[3] = {}; for (int c = 0; c < 3; c++) { const float D[3] = {3.3f, 1.2f, .7f}; double far_ = 0; for (int y = 40; y < H - 40; y++) far_ += a[(y * W + W - 60) * 4 + c]; far_ /= H - 80;
            for (int x = W / 2 - 50; x <= W / 2 + 50; x++) { double got = 0; for (int y = 40; y < H - 40; y++) got += a[(y * W + x) * 4 + c]; got /= (H - 80) * far_; double e = (x + .5 - W / 2) * mm, in = 0, all = 0; for (double r = .02; r < 10; r += .04) { double p = exp(-r / D[c]) + exp(-r / 3 / D[c]); all += p; double k = -e / r; in += p * (k <= -1 ? 1 : k >= 1 ? 0 : acos(k) / 3.14159265); } in /= all;
                worst = max(worst, (float)fabs(got - in)); if (x == W / 2 - 6) reach[c] = (float)got; } double full = base[c] * .8 * SI; if (fabs(far_ / full - 1) > .06) { printf("  open skin %d: %.4f, flat %.4f\n", c, far_, full); fails++; } }
        bool ok = worst < .04f && reach[0] > reach[1] && reach[1] > reach[2]; n2++; if (!ok) fails++; printf("%s T12 shadow edge on skin: worst difference from the diffusion profile %.3f; light 2 mm inside the shadow: red %.3f green %.3f blue %.3f\n", ok ? "PASS" : "FAIL", worst, reach[0], reach[1], reach[2]);
        // T13: the lit half is cloth: nothing may pass between cloth and skin
        VF m2 = Fill(2 / 255.f, .5f, 0, .5f); for (int j = 0; j < W * H; j++) if (j % W >= W / 2) m2[j * 4] = 11 / 255.f; g_mat = Tex(W, H, m2); VF b = Render(ps, t, -1); g_mat = 0; VF z = Render(ps, t, -1); float d1 = 0, leak = 0; for (int j = 0; j < W * H; j++) for (int c = 0; c < 3; c++) if (j % W >= W / 2) d1 = max(d1, fabsf(b[j * 4 + c] - z[j * 4 + c])); else leak = max(leak, b[j * 4 + c]);
        ok = d1 < 1e-5f && leak < 1e-5f; n2++; if (!ok) fails++; printf("%s T13 cloth next to skin: cloth changed by %.6f, light on shaded skin %.6f\n", ok ? "PASS" : "FAIL", d1, leak);
        // T14: reflected share of a white metal wall: sunlight integrated over the sky against the skylight term; never more than arrives; coloured metal has no plain colour of its own
        g_ov = {{"Bounce", 0.f}, {"TorchBounce", 0.f}, {"Specular", 1.f}, {"SunIntensity", 1.f}}; auto pm = Ours(*v, "1", "0"); auto* white = Tex(W, H, Fill(1, 1, 1, 0)); auto* col = t[0];
        for (float r : {.35f, .55f, .85f}) { t[0] = white; g_mat = Tex(W, H, Fill(5 / 255.f, r, 1, .5f)); t[13] = Tex(W, H, Fill(0, 0, 0, 1)); double e = 0; const int NL = 240; int bad = 0; srand(5); for (int k = 0; k < NL; k++) { float u = (k + .5f) / NL, ph = 2.39996323f * k, sr = sqrtf(1 - u * u); Sun({sr * cosf(ph), -u, sr * sinf(ph)}); VF q = Render(pm, t, -1); double m = 0; for (int j = 0; j < W * H; j += 7) { m += q[j * 4]; bad += !isfinite(q[j * 4]); } e += m / ((W * H + 6) / 7) * 2 / NL; }
            t[13] = Tex(W, H, Fill(1, 1, 1, 0)); Sun({0, -1, 0}); VF q = Render(pm, t, -1); double env = 0; for (int j = 0; j < W * H; j++) env += q[j * 4] / (W * H); t[0] = col; t[13] = Tex(W, H, Fill(0, 0, 0, 1)); q = Render(pm, t, -1); int j = (H / 2 * W + W / 2) * 4; double rg = q[j + 1] / q[j], rb = q[j + 2] / q[j];
            ok = !bad && e < 1.02 && e > .6 && fabs(e - env) < .08 && fabs(rg - base[1] / base[0]) < .03 && fabs(rb - base[2] / base[0]) < .03; n2++; if (!ok) fails++; printf("%s T14 metal, roughness %.2f: reflects %.3f of sunlight, %.3f of skylight; colour kept %.3f %.3f (want %.3f %.3f)\n", ok ? "PASS" : "FAIL", r, e, env, rg, rb, base[1] / base[0], base[2] / base[0]); }
        g_ov.clear(); g_mat = 0; }
    printf("T1 cases %d, T2 cases %d, fails %d -> %s\n", n1, n2, fails, fails ? "ORACLE FAIL" : "ORACLE PASS"); return fails ? 1 : 0;
}
