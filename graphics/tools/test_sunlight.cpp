// Runs the real sunlight.cpp against a WARP device with the game's own bytecode: swap, toggle, slider recompile,
// deferred context, and a freed shader address reused by an unrelated shader.
#include <windows.h>
#include <d3d11.h>
#include <cstdio>
#include <cstdarg>
#include <vector>
#include "../src/gfx.h"
#include "../src/sunlight_table.h"
#pragma comment(lib, "d3d11.lib")
char g_dir[MAX_PATH], g_ini[MAX_PATH];
void Log(const char* f, ...) { va_list a; va_start(a, f); vprintf(f, a); va_end(a); puts(""); }
typedef HRESULT(__stdcall* CreatePS_t)(ID3D11Device*, const void*, SIZE_T, ID3D11ClassLinkage*, ID3D11PixelShader**);
void Sun_Init(CreatePS_t); void Sun_OnCreate(ID3D11Device*, uintptr_t, ID3D11PixelShader*); ID3D11PixelShader* Sun_OnBind(ID3D11DeviceContext*, ID3D11PixelShader*);
static int fails; static void Check(bool ok, const char* w) { printf("%s %s\n", ok ? "PASS" : "FAIL", w); if (!ok) fails++; }
int main(int argc, char** argv) {
    FILE* f; fopen_s(&f, argv[1], "rb"); fseek(f, 0, SEEK_END); std::vector<char> d(ftell(f)); fseek(f, 0, SEEK_SET); fread(d.data(), 1, d.size(), f); fclose(f);
    strcpy_s(g_dir, argv[2]); sprintf_s(g_ini, "%snone.ini", g_dir); Sun_LoadIni();
    ID3D11Device* dev; ID3D11DeviceContext *imm, *def; D3D_FEATURE_LEVEL fl = D3D_FEATURE_LEVEL_11_0; D3D11CreateDevice(0, D3D_DRIVER_TYPE_WARP, 0, 0, &fl, 1, D3D11_SDK_VERSION, &dev, 0, &imm); dev->CreateDeferredContext(0, &def);
    CreatePS_t cps = (CreatePS_t)(*(void***)dev)[15]; Sun_Init(cps);
    auto* nt = (IMAGE_NT_HEADERS32*)(d.data() + ((IMAGE_DOS_HEADER*)d.data())->e_lfanew); const int N = sizeof(kSunVariants) / sizeof(kSunVariants[0]); std::vector<ID3D11PixelShader*> g(N);
    for (int i = 0; i < N; i++) { uint32_t rva = kSunVariants[i].va - 0x400000, off = 0; auto* s = IMAGE_FIRST_SECTION(nt); for (int k = 0; k < nt->FileHeader.NumberOfSections; k++, s++) if (rva >= s->VirtualAddress && rva < s->VirtualAddress + s->SizeOfRawData) off = rva - s->VirtualAddress + s->PointerToRawData;
        cps(dev, d.data() + off, *(uint32_t*)(d.data() + off + 24), 0, &g[i]); Sun_OnCreate(dev, kSunVariants[i].va, g[i]); }
    int same = 0; for (int i = 0; i < N; i++) same += Sun_OnBind(imm, g[i]) == g[i]; Check(same == N, "first bind keeps the game's shader");
    DWORD t = GetTickCount(); int ready = 0; while (GetTickCount() - t < 50000) { ready = 0; for (int i = 0; i < N; i++) ready += Sun_OnBind(i & 1 ? def : imm, g[i]) != g[i]; if (ready == N) break; Sleep(50); }
    printf("%d of %d replaced after %lu ms\n", ready, N, GetTickCount() - t); Check(ready == N, "every variant is replaced");
    Sun_OnBind(imm, nullptr); Check(Sun_OnBind(imm, nullptr) == nullptr, "null bind passes through");
    Sun_Toggle(); Check(Sun_OnBind(imm, g[5]) == g[5], "toggle off gives the game's shader back"); Sun_Toggle();
    ID3D11PixelShader* r = Sun_OnBind(imm, g[40]); SunParams p; Sun_Get(&p); p.v[9] = 2; Sun_Set(p); t = GetTickCount(); while (Sun_OnBind(imm, g[40]) == r && GetTickCount() - t < 50000) Sleep(20); Check(Sun_OnBind(imm, g[40]) != r, "slider change recompiles");
    Sun_OnCreate(dev, 0, g[7]); Check(Sun_OnBind(imm, g[7]) == g[7], "reused address is not replaced");
    puts(fails ? "TEST FAIL" : "TEST PASS"); return fails;
}
