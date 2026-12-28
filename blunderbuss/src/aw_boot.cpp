// AutoContinue for the weapons test copy: press start + continue the save slot.
// Ported from the co-op branch src/auto_continue.cpp (feature/customization-relay 92de014, read-only copy);
// evidence and addresses are documented there (AC4BFSP.exe 1.08, IDA + two live MenuProbe captures).
// ini [General] AutoContinue=1 (default 0), AutoContinueSlot=-1 (highlighted, else first slot with a save).
#include <windows.h>
#include <cstdint>
#include <cstring>
#include "aw.h"

namespace {
constexpr uintptr_t kStartUpdate = 0x017B4840;   // TitleMenuPressStartComponent vt 0x026F4148 slot 18
constexpr uintptr_t kSlotHover   = 0x018E2390;   // TitleMenuSavegame "slot highlighted"
const uint8_t kStartBytes[16] = {0x56,0x8B,0xF1,0x8B,0x46,0x08,0x83,0xF8,0x02,0x74,0x05,0x83,0xF8,0x03,0x75,0x3B};
const uint8_t kHoverBytes[16] = {0x55,0x8B,0xEC,0x83,0xEC,0x28,0xA1,0x24,0xE5,0xAB,0x02,0x8A,0x80,0x8A,0x00,0x00};

typedef int  (__thiscall* StartUpdate_t)(void*, int);
typedef char (__thiscall* SlotHover_t)(void*, uint32_t);
typedef unsigned char (__thiscall* EntCheck_t)(void*);
typedef int  (__thiscall* EntStart_t)(void*);
typedef int  (__thiscall* Choose_t)(void*, uint32_t);
StartUpdate_t oStart = nullptr;
SlotHover_t oHover = nullptr;
int g_want = -1;
volatile LONG g_starts = 0, g_lastTick = 0, g_done = 0;
volatile DWORD g_continued = 0;
bool g_bootOn = false;

bool Rd32(uint32_t a, uint32_t* o) { __try { if (a < 0x10000) return false; *o = *(volatile uint32_t*)a; return true; } __except (1) { return false; } }
bool Rd8(uint32_t a, uint32_t* o) { __try { if (a < 0x10000) return false; *o = *(volatile uint8_t*)a; return true; } __except (1) { return false; } }

int SlotHasSave(int i) {
    uint32_t mgr, arr, h, p, f, idx, b64, b65, b66;
    if (!Rd32(0x04E38128u, &mgr) || !Rd32(mgr + 4484, &arr) || !Rd32(arr + 4 * (uint32_t)i, &h) || !Rd32(h, &p) || !Rd32(h + 8, &f)) return -1;
    uint32_t obj = (uint32_t)(((int32_t)f >> 31) & (int32_t)p);
    if (!obj || !Rd32(obj + 36, &idx) || idx != (uint32_t)i) return -1;
    if (!Rd8(obj + 64, &b64) || !Rd8(obj + 65, &b65) || !Rd8(obj + 66, &b66)) return -1;
    return (b64 | b65 | b66) ? 1 : 0;
}

void TryStart(void* self) {
    if (g_starts >= 3) return;
    uint32_t st, ent, d8;
    if (!Rd32((uint32_t)self + 8, &st) || (st != 2 && st != 3)) return;
    if (!Rd32((uint32_t)self + 0x28, &ent) || !ent || !Rd32(ent + 0xD8, &d8) || d8 != 2) return;
    LONG now = (LONG)GetTickCount(), last = g_lastTick;
    if (last && now - last < 700) return;
    if (InterlockedCompareExchange(&g_lastTick, now, last) != last) return;
    __try {
        if (!((EntCheck_t)0x00F91B20)((void*)ent)) return;
        LONG n = InterlockedIncrement(&g_starts);
        Log("boot: press-start entity %08X attempt %ld", ent, n);
        ((EntStart_t)0x014ACD10)((void*)ent);
    } __except (1) { Log("boot: press-start EXCEPTION"); }
}
int __fastcall HkStart(void* self, void*, int a2) { TryStart(self); return oStart(self, a2); }

void TryContinue(void* self, uint32_t hovered) {
    uint32_t g, g138;
    if (!Rd32(0x02ABE524u, &g) || !Rd8(g + 138, &g138) || !g138) return;
    if (InterlockedCompareExchange(&g_done, 1, 0) != 0) return;
    int s[3] = {SlotHasSave(0), SlotHasSave(1), SlotHasSave(2)}, slot = -1;
    if (g_want >= 0 && g_want <= 2) { if (s[g_want] == 1) slot = g_want; }
    else if (hovered <= 2 && s[hovered] == 1) slot = (int)hovered;
    else for (int i = 0; i < 3 && slot < 0; ++i) if (s[i] == 1) slot = i;
    if (slot < 0) { Log("boot: no slot with a save (%d %d %d), staying in menu", s[0], s[1], s[2]); return; }
    g_continued = GetTickCount();
    Log("boot: continue slot %d (records %d %d %d, highlighted %u)", slot, s[0], s[1], s[2], hovered);
    __try { ((Choose_t)0x018DAC60)(self, (uint32_t)slot); } __except (1) { Log("boot: continue EXCEPTION"); }
}
char __fastcall HkHover(void* self, void*, uint32_t slot) { char r = oHover(self, slot); TryContinue(self, slot); return r; }

void* Detour(const char* name, uintptr_t at, const uint8_t* expect, void* fn, void** out) {
    __try { if (memcmp((void*)at, expect, 16) != 0) { return nullptr; } }
    __except (1) { return nullptr; }
    uint8_t* tr = (uint8_t*)VirtualAlloc(0, 32, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!tr) return nullptr;
    memcpy(tr, (void*)at, 6);
    tr[6] = 0xE9; *(int32_t*)(tr + 7) = (int32_t)(at + 6 - (uintptr_t)(tr + 11));
    FlushInstructionCache(GetCurrentProcess(), tr, 32);
    *out = tr;
    DWORD op; VirtualProtect((void*)at, 6, PAGE_EXECUTE_READWRITE, &op);
    uint8_t* p = (uint8_t*)at; *(int32_t*)(p + 1) = (int32_t)((uintptr_t)fn - (at + 5)); p[5] = 0x90; p[0] = 0xE9;
    VirtualProtect((void*)at, 6, op, &op); FlushInstructionCache(GetCurrentProcess(), (void*)at, 6);
    Log("boot: hooked %s @%08X", name, (unsigned)at);
    return tr;
}
}  // namespace

namespace aw {
// ms since the save was continued, or -1 while AutoContinue is on and has not continued yet; 1e9 when AutoContinue is off
long SinceContinue() { if (!g_bootOn) return 1000000000L; return g_continued ? (long)(GetTickCount() - g_continued) : -1; }
bool BootInit() {   // true when done (disabled or both hooks placed); retried until the engine is unpacked
    if (!IniI("General", "AutoContinue", 0)) return true;
    g_bootOn = true;
    g_want = IniI("General", "AutoContinueSlot", -1);
    if (!oStart) Detour("press-start", kStartUpdate, kStartBytes, (void*)HkStart, (void**)&oStart);
    if (!oHover) Detour("slot-hover", kSlotHover, kHoverBytes, (void*)HkHover, (void**)&oHover);
    return oStart && oHover;
}
}
