// clouds.cpp against the real sky shader bytecode on a real device: recognised by checksum, swapped once ready, the cloud
// map gets marched and shows up in the picture, state is put back, the second cloud mesh is skipped, toggle works.
#include <windows.h>
#include <d3d11.h>
#include <d3dcompiler.h>
#include <cstdio>
#include <cstdlib>
#include <cstdarg>
#include <cstring>
#include <cmath>
#include <vector>
#include <algorithm>
#include "../src/gfx.h"
#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "d3dcompiler.lib")
char g_dir[MAX_PATH] = "src\\", g_ini[MAX_PATH] = ".\\out\\none.ini";
void Log(const char* f, ...) { va_list a; va_start(a, f); vprintf(f, a); va_end(a); printf("\n"); }
typedef HRESULT(__stdcall* CreatePS_t)(ID3D11Device*, const void*, SIZE_T, ID3D11ClassLinkage*, ID3D11PixelShader**);
void Sky_OnCreate(CreatePS_t, ID3D11Device*, const void*, size_t, ID3D11PixelShader*); ID3D11PixelShader* Sky_OnBind(ID3D11PixelShader*); bool Sky_Active(); bool Sky_BeforeDraw(ID3D11DeviceContext*); void Sky_AfterDraw(ID3D11DeviceContext*);
static int fails; static void Check(bool ok, const char* n) { if (!ok) fails++; printf("%s %s\n", ok ? "PASS" : "FAIL", n); }
int main(int ac, char** av) { const char* id = ac > 1 ? av[1] : "39";
    ID3D11Device* d; ID3D11DeviceContext* c; D3D_FEATURE_LEVEL fl = D3D_FEATURE_LEVEL_11_0; if (FAILED(D3D11CreateDevice(0, D3D_DRIVER_TYPE_HARDWARE, 0, 0, &fl, 1, D3D11_SDK_VERSION, &d, 0, &c))) return 2; Sky_LoadIni();
    FILE* f; char fn[99]; sprintf_s(fn, "out/sky/368E53C18_%s.dxbc", id); fopen_s(&f, fn, "rb"); fseek(f, 0, SEEK_END); std::vector<char> b(ftell(f)); rewind(f); fread(b.data(), 1, b.size(), f); fclose(f); ID3D11PixelShader* ps; d->CreatePixelShader(b.data(), b.size(), 0, &ps); CreatePS_t cr = (CreatePS_t)(*(void***)d)[15];
    Check(Sky_OnBind(ps) == ps, "game shader before anything is ready"); Sky_OnCreate(cr, d, b.data(), b.size(), ps); for (int i = 0; i < 400 && (Sky_OnBind(ps), !Sky_Active()); i++) Sleep(50); Check(Sky_Active(), "recognised and compiled");
    const char* V = "struct O{float4 p:SV_Position;float4 u:TEXCOORD0;float4 l:TEXCOORD1;float4 c:COLOR0;float4 a:TEXCOORD2;float4 b:TEXCOORD3;float4 n:TEXCOORD4;float3 m:TEXCOORD5;};O main(uint i:SV_VertexID){float2 t=float2((i<<1)&2,i&2);O o;o.p=float4(t*float2(2,-2)+float2(-1,1),0,1);o.l=float4(t.x-.5,1,.9-t.y*.8,1);o.u=float4(t.x,.3,0,0);o.c=1;o.a=o.b=0;o.n=1;o.m=1;return o;}";
    ID3DBlob *vb, *e; D3DCompile(V, strlen(V), 0, 0, 0, "main", "vs_5_0", 0, 0, &vb, &e); ID3D11VertexShader* vs; d->CreateVertexShader(vb->GetBufferPointer(), vb->GetBufferSize(), 0, &vs);
    float G[1024] = {}; G[160] = 500; G[161] = -900; G[162] = 3; G[12] = G[13] = G[14] = G[23] = 1; G[36] = .5f; G[37] = .5f; G[38] = .7f; memcpy(G + 48, G + 36, 12); G[32] = 1.6f; G[33] = 1.5f; G[34] = 1.4f; G[25] = .8f; D3D11_BUFFER_DESC bd = {4096, D3D11_USAGE_DEFAULT, D3D11_BIND_CONSTANT_BUFFER, 0, 0, 0}; D3D11_SUBRESOURCE_DATA sd = {G, 0, 0}; ID3D11Buffer* cb; d->CreateBuffer(&bd, &sd, &cb);
    auto Tex = [&](UINT w, UINT col) { std::vector<UINT> p(w * w, col); D3D11_TEXTURE2D_DESC t = {w, w, 1, 1, DXGI_FORMAT_R8G8B8A8_UNORM, {1, 0}, D3D11_USAGE_DEFAULT, D3D11_BIND_SHADER_RESOURCE, 0, 0}; D3D11_SUBRESOURCE_DATA s = {p.data(), w * 4, 0}; ID3D11Texture2D* x; d->CreateTexture2D(&t, &s, &x); ID3D11ShaderResourceView* v; d->CreateShaderResourceView(x, 0, &v); return v; };
    ID3D11ShaderResourceView *big = Tex(256, 0xffa06020), *tiny = Tex(4, 0xff808080), *mark = Tex(8, 0xff0000ff); D3D11_TEXTURE2D_DESC td = {640, 360, 1, 1, DXGI_FORMAT_R8G8B8A8_UNORM, {1, 0}, D3D11_USAGE_DEFAULT, D3D11_BIND_RENDER_TARGET, 0, 0}; ID3D11Texture2D *rt[4], *st; ID3D11RenderTargetView* rv[4]; for (int i = 0; i < 4; i++) { d->CreateTexture2D(&td, 0, &rt[i]); d->CreateRenderTargetView(rt[i], 0, &rv[i]); } td.BindFlags = 0; td.Usage = D3D11_USAGE_STAGING; td.CPUAccessFlags = D3D11_CPU_ACCESS_READ; d->CreateTexture2D(&td, 0, &st);
    D3D11_SAMPLER_DESC smd = {D3D11_FILTER_MIN_MAG_MIP_LINEAR, D3D11_TEXTURE_ADDRESS_WRAP, D3D11_TEXTURE_ADDRESS_WRAP, D3D11_TEXTURE_ADDRESS_WRAP, 0, 1, D3D11_COMPARISON_NEVER, {}, 0, 1e9f}; ID3D11SamplerState *sm, *sm2; d->CreateSamplerState(&smd, &sm); smd.MaxLOD = 5; d->CreateSamplerState(&smd, &sm2);
    auto Draw = [&](ID3D11ShaderResourceView* storm) { float z[4] = {0, 0, 0, 0}; for (auto r : rv) c->ClearRenderTargetView(r, z); c->OMSetRenderTargets(4, rv, 0); D3D11_VIEWPORT vp = {0, 0, 640, 360, 0, 1}; c->RSSetViewports(1, &vp); c->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST); c->VSSetShader(vs, 0, 0); for (UINT i = 0; i < 6; i++) { c->PSSetShaderResources(i, 1, i == 2 ? &storm : &big); c->PSSetSamplers(i, 1, &sm); }
        c->PSSetConstantBuffers(0, 1, &cb); c->PSSetShaderResources(20, 1, &mark); c->PSSetSamplers(13, 1, &sm2); c->CSSetShaderResources(1, 1, &mark); c->PSSetShader(Sky_OnBind(ps), 0, 0); bool a = Sky_Active() && Sky_BeforeDraw(c); c->Draw(3, 0); if (a) Sky_AfterDraw(c);
        c->CopyResource(st, rt[0]); D3D11_MAPPED_SUBRESOURCE m; c->Map(st, 0, D3D11_MAP_READ, 0, &m); double s = 0, q = 0; for (int y = 0; y < 360; y++) for (int x = 0; x < 640; x++) { double g = ((BYTE*)m.pData)[y * m.RowPitch + x * 4 + 1]; s += g; q += g * g; } c->Unmap(st, 0); s /= 230400; return sqrt(max(0., q / 230400 - s * s)) + (s < .01 ? -1 : 0); };
    double dev0 = Draw(big); Sleep(5); double dev1 = Draw(big); for (int i = 0; i < 100; i++) { Sleep(3); Draw(big); } double dev2 = Draw(big); printf("contrast: game sky %.1f, clouds %.1f, 100 frames later %.1f\n", dev0, dev1, dev2); Check(dev0 < 8 && dev1 > 15 && dev2 > 15, "clouds appear in the picture");
    { auto Row = [&] { std::vector<BYTE> r; D3D11_MAPPED_SUBRESOURCE m; c->Map(st, 0, D3D11_MAP_READ, 0, &m); for (int y = 0; y < 360; y += 3) r.insert(r.end(), (BYTE*)m.pData + y * m.RowPitch, (BYTE*)m.pData + y * m.RowPitch + 2560); c->Unmap(st, 0); return r; };
        auto D = [](std::vector<BYTE>& a, std::vector<BYTE>& b) { double s = 0; for (size_t i = 0; i < a.size(); i++) s += abs(a[i] - b[i]); return s / a.size(); }; Draw(big); auto a = Row(); double jump = 0; std::vector<double> all; std::vector<BYTE> last = a; DWORD t0 = GetTickCount(); int n = 0; while (GetTickCount() - t0 < 5000) { Sleep(8); Draw(big); auto b = Row(); double j = D(last, b); if (j > jump) jump = j; all.push_back(j); last = b; n++; } double moved = D(a, last); std::sort(all.begin(), all.end()); double mid = all[all.size() / 2];
        printf("5 s, %d frames: picture changed by %.2f of 255, usual step %.2f, biggest single frame %.2f\n", n, moved, mid, jump); Check(moved > 2 && jump < moved / 6 && jump < mid * 2.5, "clouds drift smoothly"); }
    ID3D11ShaderResourceView *v = 0, *w = 0; ID3D11SamplerState* s = 0; ID3D11Buffer* bb = 0; ID3D11ComputeShader* cs = 0; ID3D11UnorderedAccessView* u = 0; c->PSGetShaderResources(20, 1, &v); c->CSGetShaderResources(1, 1, &w); c->PSGetSamplers(13, 1, &s); c->PSGetConstantBuffers(13, 1, &bb); c->CSGetShader(&cs, 0, 0); c->CSGetUnorderedAccessViews(0, 1, &u); Check(v == mark && w == mark && s == sm2 && !bb && !cs && !u, "state put back");
    Check(Draw(tiny) == -1, "second cloud mesh skipped"); Sky_Toggle(); Check(Draw(big) == dev0, "off = the game's sky"); Sky_Toggle(); Check(Draw(big) > 15, "on again"); Check(d->GetDeviceRemovedReason() == S_OK, "device healthy");
    printf("%s\n", fails ? "TEST FAIL" : "TEST PASS"); return fails;
}
