#include "../src/source/Modules/Wait/WaitCore.h"
#include <cstdio>
using namespace WaitCore; int bad = 0;
#define T(x) do { bool ok = (x); printf("%s %s\n", ok ? "PASS" : "FAIL", #x); bad += !ok; } while (0)
using Fn = int(__fastcall*)(void*, void*, int, int); Fn n1, n2, n3; int calls = 0;
int __fastcall H1(void* s, void* e, int a, int b) { calls |= 1; return a == 99 ? -1 : n1(s, e, a, b); }
int __fastcall H2(void* s, void* e, int a, int b) { calls |= 2; return a == 98 ? -2 : n2(s, e, a, b); }
int main() {
    const uint8_t pro[6] = { 0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x7C };
    // push ebp; mov ebp,esp; sub esp,7Ch; mov eax,[ebp+8]; add eax,[ebp+0Ch]; add eax,ecx; mov esp,ebp; pop ebp; ret 8
    const uint8_t body[] = { 0x55,0x8B,0xEC,0x83,0xEC,0x7C, 0x8B,0x45,0x08, 0x03,0x45,0x0C, 0x03,0xC1, 0x8B,0xE5, 0x5D, 0xC2,0x08,0x00 };
    uint8_t* m = (uint8_t*)VirtualAlloc(0, 64, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE); memcpy(m, body, sizeof body); DWORD old; VirtualProtect(m, 64, PAGE_EXECUTE_READ, &old); Fn f = (Fn)m;
    T(f((void*)100, 0, 1, 2) == 103);
    T(Install((uintptr_t)m, pro, (void*)&H1, (void**)&n1) == HookFresh); T(f((void*)100, 0, 1, 2) == 103 && calls == 1); T(f(0, 0, 99, 0) == -1); T(!memcmp(m + 6, body + 6, sizeof body - 6));
    calls = 0; T(Install((uintptr_t)m, pro, (void*)&H2, (void**)&n2) == HookChained); T(f((void*)100, 0, 1, 2) == 103 && calls == 3); T(f(0, 0, 98, 0) == -2); T(f(0, 0, 99, 0) == -1); T((void*)n2 == (void*)&H1);
    uint8_t* o = m + 32; VirtualProtect(m, 64, PAGE_EXECUTE_READWRITE, &old); memset(o, 0x90, 16); T(Install((uintptr_t)o, pro, (void*)&H1, (void**)&n3) == HookRefused && o[0] == 0x90); T(Install((uintptr_t)o + 4, pro, (void*)&H1, (void**)&n3) == HookRefused);
    MEMORY_BASIC_INFORMATION q; VirtualQuery(m, &q, sizeof q);
    bool land = true, fwd = true, range = true;
    for (int h = 1; h <= 24; h++) for (float s = 0; s < 24; s += 0.37f) { float d = Duration(h, 4); range &= d >= 1.5f && d <= 6;
        land &= Apart(HourAt(s, h, d, d), Wrap(s + h)) < 0.001f && Apart(HourAt(s, h, 0, d), s) < 0.001f && HourAt(s, h, d + 9, d) == HourAt(s, h, d, d);
        float p = s, sum = 0; for (int i = 1; i <= 400; i++) { float x = HourAt(s, h, d * i / 400, d); range &= x >= 0 && x < 24; float step = x - p; if (step < -12) step += 24; fwd &= step > -0.0001f && step < 0.2f; sum += step; p = x; } land &= std::fabs(sum - h) < 0.01f; }
    T(land); T(fwd); T(range);
    T(Wrap(24) == 0); T(Wrap(23.9999999999) == 0 || Wrap(23.9999999999) < 24); T(Apart(23.9f, 0.1f) < 0.21f);
    T(ParseGo(L"ac4wait_go_1") == 1); T(ParseGo(L"ac4wait_go_24") == 24); T(!ParseGo(L"ac4wait_go_25")); T(!ParseGo(L"ac4wait_go_0")); T(!ParseGo(L"ac4wait_go_")); T(!ParseGo(L"ac4wait_go_8x")); T(!ParseGo(L"ac4wait_go_99999999999")); T(!ParseGo(L"alc_pick_1"));
    printf("%d failed\n", bad); return bad; }
