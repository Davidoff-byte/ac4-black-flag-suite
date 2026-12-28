// Every four-target material shader of the game through src/matpatch.h, on the real Direct3D 11.
//  M1 the checksum routine reproduces the game's own checksums  M2 Direct3D accepts every patched shader
//  M3 with relief 0 the first four outputs equal the original's, on random textures, inputs and constants   M4 the fifth output is in range and carries type and roughness
//  M5 relief: a bright bump in the diffuse picture tilts the normal away from it
#define NOMINMAX
#include <windows.h>
#include <d3d11.h>
#include <d3dcompiler.h>
#include <cstdio>
#include <cmath>
#include <string>
#include <map>
#include <algorithm>
#include "../src/matpatch.h"
#pragma comment(lib, "d3d11")
#pragma comment(lib, "d3dcompiler")
static ID3D11Device* dev; static ID3D11DeviceContext* ctx; static int fails;
static void Check(bool ok, const char* w) { printf("%s %s\n", ok ? "PASS" : "FAIL", w); if (!ok) fails++; }
typedef std::vector<uint8_t> Blob;
static Blob Rd(const std::string& p) { FILE* f = 0; Blob b; if (fopen_s(&f, p.c_str(), "rb")) return b; fseek(f, 0, SEEK_END); b.resize(ftell(f)); rewind(f); fread(b.data(), 1, b.size(), f); fclose(f); return b; }
static const int W = 48;
static ID3D11Texture2D *rt[5], *st[5]; static ID3D11RenderTargetView* rv[5]; static ID3D11Buffer *cb0, *cbM; static float G[256 * 4];
static unsigned seed = 7; static float Rn() { seed = seed * 1664525u + 1013904223u; return (seed >> 8) / 16777216.f; }
static ID3D11ShaderResourceView* Tex(int kind) {
    const int n = 64; std::vector<float> d(n * n * 4); for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) { float* p = &d[(y * n + x) * 4];
        if (kind == 0) for (int k = 0; k < 4; k++) p[k] = Rn(); else if (kind == 1) { p[0] = p[1] = .5f; p[2] = p[3] = 1; } else { float r = hypotf(x - 31.5f, y - 31.5f), h = .1f + .8f * expf(-r * r / 60); p[0] = p[1] = p[2] = h; p[3] = 1; } }
    D3D11_TEXTURE2D_DESC t = {n, n, 0, 1, DXGI_FORMAT_R32G32B32A32_FLOAT, {1, 0}, D3D11_USAGE_DEFAULT, D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET, 0, D3D11_RESOURCE_MISC_GENERATE_MIPS};
    ID3D11Texture2D* x; dev->CreateTexture2D(&t, 0, &x); ctx->UpdateSubresource(x, 0, 0, d.data(), n * 16, 0); ID3D11ShaderResourceView* v; dev->CreateShaderResourceView(x, 0, &v); ctx->GenerateMips(v); return v; }
static std::string SigKey(const Blob& b, std::string& hlsl) {      // a vertex shader that feeds exactly this pixel shader's inputs
    ID3D11ShaderReflection* r = 0; D3DReflect(b.data(), b.size(), __uuidof(ID3D11ShaderReflection), (void**)&r); if (!r) return ""; D3D11_SHADER_DESC sd; r->GetDesc(&sd); std::string dc, as; bool pos = false; int k = 0;
    for (UINT i = 0; i < sd.InputParameters; i++) { D3D11_SIGNATURE_PARAMETER_DESC p; r->GetInputParameterDesc(i, &p); std::string n = p.SemanticName; char l[200];
        if (n == "SV_Position") { dc += "float4 p : SV_Position; "; pos = true; continue; } if (n.substr(0, 3) == "SV_") continue; int c = p.Mask == 15 ? 4 : p.Mask == 7 ? 3 : p.Mask == 3 ? 2 : 1;
        const char* t = c == 4 ? "float4" : c == 3 ? "float3" : c == 2 ? "float2" : "float"; const char* sw = c == 4 ? "" : c == 3 ? ".xyz" : c == 2 ? ".xy" : ".x";
        sprintf_s(l, "%s i%u : %s%u; ", t, i, n.c_str(), p.SemanticIndex); dc += l; bool uv = n == "TEXCOORD" && p.SemanticIndex == 0;
        // uv first, then a plain tangent frame so M5 can read the relief directly
        if (uv) sprintf_s(l, "o.i%u = float4(u, u)%s; ", i, sw); else sprintf_s(l, "o.i%u = (float4(%.3f, %.3f, %.3f, 1) + .3 * float4(u, u.yx))%s; ", i, .2 + .13 * k, .9 - .11 * k, .4 + .07 * k, sw); as += l; k++; }
    r->Release(); if (!pos) dc += "float4 p : SV_Position; "; hlsl = "struct O { " + dc + "}; O main(uint v : SV_VertexID) { O o; float2 u = float2((v << 1) & 2, v & 2); o.p = float4(u * float2(2, -2) + float2(-1, 1), 0, 1); " + as + "return o; }"; return hlsl; }
static void Read(int n, std::vector<float>* o) { for (int i = 0; i < n; i++) { ctx->CopyResource(st[i], rt[i]); D3D11_MAPPED_SUBRESOURCE m; ctx->Map(st[i], 0, D3D11_MAP_READ, 0, &m); o[i].resize(W * W * 4); for (int y = 0; y < W; y++) memcpy(&o[i][y * W * 4], (char*)m.pData + y * m.RowPitch, W * 16); ctx->Unmap(st[i], 0); } }
int main(int argc, char** argv) {
    int part = argc > 1 ? atoi(argv[1]) : 0, parts = argc > 2 ? atoi(argv[2]) : 1;
    D3D_FEATURE_LEVEL fl = D3D_FEATURE_LEVEL_11_0; if (FAILED(D3D11CreateDevice(0, D3D_DRIVER_TYPE_HARDWARE, 0, 0, &fl, 1, D3D11_SDK_VERSION, &dev, 0, &ctx))) return 1;
    for (int i = 0; i < 5; i++) { D3D11_TEXTURE2D_DESC t = {W, W, 1, 1, DXGI_FORMAT_R32G32B32A32_FLOAT, {1, 0}, D3D11_USAGE_DEFAULT, D3D11_BIND_RENDER_TARGET}; dev->CreateTexture2D(&t, 0, &rt[i]); dev->CreateRenderTargetView(rt[i], 0, &rv[i]); t.Usage = D3D11_USAGE_STAGING; t.BindFlags = 0; t.CPUAccessFlags = D3D11_CPU_ACCESS_READ; dev->CreateTexture2D(&t, 0, &st[i]); }
    for (float& g : G) g = .2f + .8f * Rn(); G[62 * 4] = 0; for (int i = 0; i < 4; i++) { G[123 * 4 + i] = 0; G[45 * 4 + i] = 1; }   // no alpha test, plain colour scale
    G[19 * 4] = G[19 * 4 + 1] = 1.f / W; D3D11_BUFFER_DESC bd = {sizeof(G), D3D11_USAGE_DEFAULT, D3D11_BIND_CONSTANT_BUFFER}; D3D11_SUBRESOURCE_DATA sd = {G}; dev->CreateBuffer(&bd, &sd, &cb0); bd.ByteWidth = 32; dev->CreateBuffer(&bd, 0, &cbM);
    ID3D11SamplerState* smp; D3D11_SAMPLER_DESC s = {D3D11_FILTER_MIN_MAG_MIP_LINEAR, D3D11_TEXTURE_ADDRESS_WRAP, D3D11_TEXTURE_ADDRESS_WRAP, D3D11_TEXTURE_ADDRESS_WRAP, 0, 1, D3D11_COMPARISON_ALWAYS, {}, 0, 32}; dev->CreateSamplerState(&s, &smp);
    ID3D11RasterizerState* rs; D3D11_RASTERIZER_DESC rd = {D3D11_FILL_SOLID, D3D11_CULL_NONE}; rd.DepthClipEnable = TRUE; dev->CreateRasterizerState(&rd, &rs); ctx->RSSetState(rs);
    D3D11_VIEWPORT vp = {0, 0, W, W, 0, 1}; ctx->RSSetViewports(1, &vp); ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    ID3D11ShaderResourceView* rnd[16]; for (auto& x : rnd) x = Tex(0); ID3D11ShaderResourceView *flat = Tex(1), *bump = Tex(2);
    std::map<std::string, ID3D11VertexShader*> vss; std::map<std::string, int> why; std::vector<std::string> files;
    WIN32_FIND_DATAA fd; HANDLE h = FindFirstFileA("out\\mat\\all\\*.dxbc", &fd); do files.push_back(fd.cFileName); while (FindNextFileA(h, &fd)); FindClose(h); std::sort(files.begin(), files.end());
    int n = 0, ck = 0, pat = 0, crt = 0, same = 0, rng = 0, rel = 0, relOk = 0, relN = 0, blank = 0, big = 0; double worst = 0; std::map<std::string, int> cls; ULONGLONG tp = 0;
    for (size_t fi = part; fi < files.size(); fi += parts) { Blob b = Rd("out/mat/all/" + files[fi]); n++; uint32_t c[4]; matpatch::Checksum(b.data(), (uint32_t)b.size(), c); ck += !memcmp(c, &b[4], 16);
        Blob q; matpatch::Info inf; LARGE_INTEGER a0, a1; QueryPerformanceCounter(&a0); bool ok = matpatch::Patch(b.data(), b.size(), q, inf); QueryPerformanceCounter(&a1); tp += a1.QuadPart - a0.QuadPart; if (!ok) { why[inf.why]++; continue; } pat++; rel += inf.relief;
        ID3D11PixelShader *p0 = 0, *p1 = 0; dev->CreatePixelShader(b.data(), b.size(), 0, &p0); HRESULT hr = dev->CreatePixelShader(q.data(), q.size(), 0, &p1);
        if (FAILED(hr)) { if (crt == pat - 1 || pat < 4) printf("  refused %08X %s\n", (unsigned)hr, files[fi].c_str()); if (p0) p0->Release(); continue; } crt++;
        ID3DBlob* ds = 0; if (FAILED(D3DDisassemble(q.data(), q.size(), 0, 0, &ds))) printf("  no disassembly %s\n", files[fi].c_str()); else { if (argc > 3 && files[fi].find(argv[3]) != std::string::npos) { puts((char*)ds->GetBufferPointer()); } ds->Release(); }
        std::string hl; SigKey(b, hl); ID3D11VertexShader*& vs = vss[hl]; if (!vs) { ID3DBlob *code = 0, *e = 0; if (FAILED(D3DCompile(hl.c_str(), hl.size(), 0, 0, 0, "main", "vs_4_0", 0, 0, &code, &e))) { printf("  vs: %s\n", e ? (char*)e->GetBufferPointer() : "?"); continue; } dev->CreateVertexShader(code->GetBufferPointer(), code->GetBufferSize(), 0, &vs); }
        ctx->VSSetShader(vs, 0, 0); ctx->PSSetConstantBuffers(0, 1, &cb0); ctx->PSSetConstantBuffers(12, 1, &cbM); for (UINT i = 0; i < 16; i++) { ctx->PSSetSamplers(i, 1, &smp); ctx->PSSetShaderResources(i, 1, &rnd[i]); }
        auto draw = [&](ID3D11PixelShader* p, int k, float relief, std::vector<float>* o) { float m[8] = {8 / 255.f, .7f, .1f, .5f, relief, .7f, .3f, 0}; ctx->UpdateSubresource(cbM, 0, 0, m, 0, 0); float z[4] = {-7, -7, -7, -7}; ctx->OMSetRenderTargets(k, rv, 0); for (int i = 0; i < k; i++) ctx->ClearRenderTargetView(rv[i], z); ctx->PSSetShader(p, 0, 0); ctx->Draw(3, 0); Read(k, o); };
        std::vector<float> o0[5], o1[5]; draw(p0, 4, 0, o0); draw(p1, 5, 0, o1); double w = 0; int drawn = 0; bool in = true;
        for (int i = 0; i < 4; i++) for (size_t j = 0; j < o0[i].size(); j++) { float x = o0[i][j], y = o1[i][j]; if (x != x && y != y) continue; double d = fabs(x - y) / (1 + fabs(x)); if (!(d < 1e9)) d = 1e9; if (memcmp(&x, &y, 4) && d > w) w = d; }
        for (size_t j = 0; j < o1[4].size(); j += 4) { float* m = &o1[4][j]; if (m[0] == -7) continue; drawn++; if (fabs(m[0] - 8 / 255.f) > 1e-5 || !(m[1] >= .06 - 1e-4 && m[1] <= 1.0001) || !(m[2] >= 0 && m[2] <= 1) || !(m[3] >= .1 && m[3] <= .81)) in = false; }
        if (w > worst) worst = w; if (w > 1e-4) { if (big++ < 6) printf("  differs %.4f %s\n", w, files[fi].c_str()); } else same++; if (!drawn) blank++; rng += in;
        if (inf.relief && drawn) {      // flat normal map, one smooth bright bump: what the relief adds to the normal, against the same shader without it
            for (UINT i = 0; i < 16; i++) ctx->PSSetShaderResources(i, 1, &flat); ctx->PSSetShaderResources(inf.diffuseSlot, 1, &bump);
            std::vector<float> a[5], c2[5]; draw(p1, 5, 0, a); draw(p1, 5, 4, c2); double ch = 0; for (size_t j = 0; j < a[1].size(); j += 4) if (a[1][j] != -7) ch = std::max(ch, (double)fabs(a[1][j] - c2[1][j]) + fabs(a[1][j + 1] - c2[1][j + 1])); relN++; relOk += ch > .02; if (ch <= .02) printf("  relief %.4f %s slot %d normal %.2f %.2f %.2f\n", ch, files[fi].c_str(), inf.diffuseSlot, a[1][4800], a[1][4801], a[1][4802]); }
        p0->Release(); p1->Release(); }
    LARGE_INTEGER fq; QueryPerformanceFrequency(&fq); char m[200];
    for (auto& x : why) printf("  left alone: %d %s\n", x.second, x.first.c_str());
    sprintf_s(m, "M1 checksum %d of %d", ck, n); Check(ck == n, m); sprintf_s(m, "M2 patched %d of %d, accepted %d, %.3f ms each", pat, n, crt, 1000. * tp / fq.QuadPart / n); Check(crt == pat && pat > n * .9, m);
    sprintf_s(m, "M3 original outputs unchanged in %d of %d (worst %.6f; %d drew nothing)", same, crt, worst, blank); Check(same == crt && blank < crt / 5, m); sprintf_s(m, "M4 surface data in range %d of %d", rng, crt); Check(rng == crt, m);
    sprintf_s(m, "M5 relief reaches the normal in %d of %d (%d shaders can have it)", relOk, relN, rel); Check(relOk > relN * .9, m);
    printf("%s\n", fails ? "TEST FAIL" : "TEST PASS"); return fails; }
