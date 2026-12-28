// AC4LivingCaribbean CORE-V5 N12 - returning captains through the game's own hunter waves ([Native] CaptainReturn=1,
// default 0).
//
// Static (AC4-ALC exe, disasm.py, 2026-12-22):
// - The hunter spawner sub_13CE110 takes the list for the current wanted level: entry = [[M+0x10C]+0xA0][level-1]
//   (0x013CE2C1..0x013CE2D3); elements = [entry+8], count = u16 [entry+0xE] (0x013CE2E5..0x013CE2EF, 4-byte elements).
//   Per element it builds a SpawnShipParams (sub_197B9A0, 0x013CE3EE) and calls sub_12FBD20(params, [element]+4)
//   (0x013CE3FF..0x013CE40B), then submits with sub_569560 (0x013CE438).
// - sub_12FBD20 thiscall(params, src) ret 4: if &params+0x30 != src, array-assign src into params+0x30 (sub_A09B60):
//   the ship-selection tags the build reads (co-op spawnlib: tags count u16 params+0x36).
// - Run N10-W1 read 4 levels with 1/2/2/2 elements; element values FFC3DEF0.. are pointers (the exe is large-address-aware).
// Route: when a captain is due (state "will return") and a wave is built, the FIRST element of that wave gets the
// selection of the next level's first element instead: the game builds its own hunter ship of the higher level.
// Data only: the swapped argument points at the game's own list data; no list is written.
// Detour: entry of sub_12FBD20, 6 bytes 55 8B EC 8B 45 08 (no relative operand), refused if different; acts only when
// the return address is 0x013CE410 (the spawner's call); the other caller (0x0156ED51) passes untouched.
#include "common.h"
#include "crash.h"

#include <stdio.h>
#include <string.h>

void Native_Emit(const char* event, const char* outcome, const char* fields);
bool Naval_ReturnWanted();                       // a captain is due and none is in flight
void Naval_ReturnArmed(int fromLevel, int toLevel);
uint32_t Fleet_TakeSwap(int* cls);               // N19: our next one-tag array (native_fleet.cpp), 0 none
int g_returnOn = 0;                              // CaptainReturn=1 (the detour is also installed for Fleets=1)

namespace {

const uintptr_t kSel = 0x012FBD20u;
const uint8_t kSelPro[6] = { 0x55, 0x8B, 0xEC, 0x8B, 0x45, 0x08 };
const uint32_t kSpawnerRet = 0x013CE410u;
uint8_t* g_tr = nullptr;
volatile LONG g_swaps = 0, g_seen = 0;

bool Rd(uintptr_t a, void* o, size_t n) { __try { memcpy(o, (const void*)a, n); return true; } __except (EXCEPTION_EXECUTE_HANDLER) { return false; } }
uint32_t Rd32(uintptr_t a) { uint32_t v = 0; Rd(a, &v, 4); return v; }

// edi = the spawner's M at that call (0x013CE2C1 reads [edi+0x10C], [edi+0xBC]); slot = &[esp+4] = the src argument
static void Select(uint32_t M, uint32_t* slot)
{
    InterlockedIncrement(&g_seen);
    { int cls = 0; const uint32_t a = Fleet_TakeSwap(&cls); if (a) { *slot = a; InterlockedIncrement(&g_swaps); return; } }
    if (!g_returnOn || !Naval_ReturnWanted()) return;
    const uint32_t S = M ? Rd32(M + 0x10C) : 0;
    if (!S) return;
    const uint32_t level = Rd32(M + 0xBC);
    uint16_t levels = 0; Rd(S + 0xA6, &levels, 2);
    const uint32_t arr = Rd32(S + 0xA0);
    if (!arr || level < 1 || level > levels) return;
    const uint32_t to = level < levels ? level + 1 : level;
    const uint32_t entry = Rd32(arr + (to - 1) * 4);
    uint16_t n = 0; if (!entry || !Rd(entry + 0x0E, &n, 2) || !n) return;
    const uint32_t els = Rd32(entry + 8);
    const uint32_t e0 = els ? Rd32(els) : 0;
    if (!e0) return;
    *slot = e0 + 4;
    InterlockedIncrement(&g_swaps);
    Naval_ReturnArmed((int)level, (int)to);
}
void __cdecl OnSel(uint32_t ret, uint32_t M, uint32_t* slot)
{
    if (ret != kSpawnerRet) return;
    __try { Select(M, slot); } __except (Own_Fault(GetExceptionInformation(), "spawner")) {}
}

__declspec(naked) void SelStub()
{
    __asm {
        pushad
        pushfd
        lea eax, [esp + 0x24 + 4]     // &src: pushfd (4) + pushad (32) above the return address
        push eax
        push edi
        push dword ptr [esp + 0x24 + 8]   // return address (two pushes above)
        call OnSel
        add esp, 12
        popfd
        popad
        jmp dword ptr [g_tr]
    }
}

} // namespace

int Return_Install(char* how, size_t cap)
{
    return Patch_Jump(kSel, kSelPro, 6, (void*)&SelStub, (void**)&g_tr, how, cap);
}

LONG Return_Seen() { return g_seen; }
LONG Return_Swaps() { return g_swaps; }
