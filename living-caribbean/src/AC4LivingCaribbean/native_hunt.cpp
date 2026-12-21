// AC4LivingCaribbean CORE-V5 - step 3 Manhunt at sea: the wanted-level hunter-ship spawner ([Native] HuntTelemetry /
// HuntRateSec, default 0). Static reads of AC4BFSP.exe 2026-12-21 (work\phase6\tools\disasm.py / exe_bytes.py):
//
//   ModifyNotorietyWantedHunterSpawningRateAction (vtable 0x02699C30, class map row) execute sub_1147EE0:
//     N = [0x04DECBE0]; sub_1238FB0(N, float this+0x20): N+0x178 = 1, N+0x9C = rate (thiscall, ret 4);
//     if this+0x24 and N+0x278: restart the wave timer N+0x260 with sub_1238FF0(N) seconds (sub_408D70).
//   undo slot sub_1147F60 -> sub_1238FD0(N): N+0x178 = 0, N+0x9C = 0.
//   sub_1238FF0(N) = N+0x178 ? N+0x9C : N+0x98 (st0): the hunter-wave interval in seconds (timer sub_408D70: end =
//     now + s * 30000 ticks).
//   Callers (E8/E9 rel32 scan of .text): sub_1238FB0 only from 0x01147EF7, sub_1238FD0 only from 0x01147F66. Other
//     families (indirect calls, direct byte writes to +0x178) NOT covered: the "single writer" claim is UNPROVEN beyond
//     the call family; at run time we only write when +0x178 is 0 or still holds our own value.
//   Spawner sub_13CE110 (aligned frame, prologue 53 8B DC 83 EC 08, thiscall no args; only reference: wrapper 0x013D2620
//     in the job table at 0x02945C6C): M = [this+0x0C]; S = [M+0x10C] (the same fields +0x260..+0x27C as N: equality
//     N == S is checked live here, not assumed); wanted level u32 M+0xBC; per-level lists [S+0xA0][level-1], level count
//     u16 S+0xA6; a level entry has elements at +0x08 (u16 count +0x0E), each element's [e]+4 copied into the new AI ship
//     params (vtable 0x0270A538, sub_12FBD20 -> params+0x30); active hunters array M+0x100, u16 count M+0x106; at most
//     4 hunters (cmp 4 at 0x013CE325).
#include "common.h"

#include <stdio.h>
#include <string.h>

static void Native_Emit(const char* event, const char* outcome, const char* fields) { Journal_EmitCard("N3", "hunt", event, outcome, fields, nullptr); }

namespace {

const uintptr_t kSpawner = 0x013CE110u, kNotGlobal = 0x04DECBE0u;
const uint8_t kSpawnerPro[6] = { 0x53, 0x8B, 0xDC, 0x83, 0xEC, 0x08 };

volatile LONG g_spawnThis = 0, g_spawnCalls = 0;
uint8_t* g_tramp = nullptr;

bool Rd(uintptr_t a, void* o, size_t n) { __try { memcpy(o, (const void*)a, n); return true; } __except (EXCEPTION_EXECUTE_HANDLER) { return false; } }
uint32_t Rd32(uintptr_t a) { uint32_t v = 0; Rd(a, &v, 4); return v; }

// naked entry: record ecx, then run the stolen bytes and jump back (no C frame: the original builds an aligned frame
// from esp itself)
__declspec(naked) void SpawnerHook()
{
    __asm {
        mov g_spawnThis, ecx
        lock inc g_spawnCalls
        jmp dword ptr [g_tramp]
    }
}

float g_ourRate = 0.0f;
bool g_ours = false;
int g_rateSec = 0;

} // namespace

int Hunt_Install(char* how, size_t cap)
{
    uint8_t cur[6];
    if (!Rd(kSpawner, cur, 6)) { strcpy_s(how, cap, "unreadable"); return -1; }
    _snprintf_s(how, cap, _TRUNCATE, "%02X %02X %02X %02X %02X %02X", cur[0], cur[1], cur[2], cur[3], cur[4], cur[5]);
    if (memcmp(cur, kSpawnerPro, 6)) return -4;
    uint8_t* tr = (uint8_t*)VirtualAlloc(nullptr, 32, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!tr) return -2;
    memcpy(tr, kSpawnerPro, 6);
    tr[6] = 0xE9; *(int32_t*)(tr + 7) = (int32_t)(kSpawner + 6 - ((uintptr_t)tr + 11));
    g_tramp = tr;
    DWORD old;
    if (!VirtualProtect((void*)kSpawner, 6, PAGE_EXECUTE_READWRITE, &old)) return -3;
    uint8_t patch[6] = { 0xE9, 0, 0, 0, 0, 0x90 };
    *(int32_t*)(patch + 1) = (int32_t)((uintptr_t)&SpawnerHook - (kSpawner + 5));
    memcpy((void*)kSpawner, patch, 6);
    VirtualProtect((void*)kSpawner, 6, old, &old);
    FlushInstructionCache(GetCurrentProcess(), (void*)kSpawner, 6);
    return 1;
}

void Hunt_SetRate(int sec) { g_rateSec = sec; }

// every 2 s from the native worker; logs every 10 s and on any change of level / override
void Hunt_Tick()
{
    char f[1024];
    const uint32_t N = Rd32(kNotGlobal);
    const uint32_t thisP = (uint32_t)g_spawnThis;
    const uint32_t M = thisP ? Rd32(thisP + 0x0C) : 0;
    const uint32_t S = M ? Rd32(M + 0x10C) : 0;
    uint32_t level = 0; uint16_t active = 0, levels = 0; uint8_t flag = 0, timerOn = 0; float def = 0, ovr = 0;
    if (M) { level = Rd32(M + 0xBC); Rd(M + 0x106, &active, 2); }
    if (N) { Rd(N + 0x98, &def, 4); Rd(N + 0x9C, &ovr, 4); Rd(N + 0x178, &flag, 1); Rd(N + 0x278, &timerOn, 1); Rd(N + 0xA6, &levels, 2); }

    // the single write: our own interval while wanted (level > 0), through the game's own setter / reset
    if (N && g_rateSec > 0) {
        const bool mineStill = flag && g_ours && ovr == g_ourRate;
        if (level > 0 && !flag) {
            g_ourRate = (float)g_rateSec;
            __try { ((void(__thiscall*)(uint32_t, float))0x01238FB0)(N, g_ourRate); g_ours = true; }
            __except (EXCEPTION_EXECUTE_HANDLER) { g_ours = false; }
            _snprintf_s(f, sizeof(f), _TRUNCATE, "\"level\":%u,\"rate_s\":%.1f,\"default_s\":%.1f", level, g_ourRate, def);
            Native_Emit("hunt_rate_set", g_ours ? "pass" : "fail", f);
        } else if (level == 0 && mineStill) {
            __try { ((void(__thiscall*)(uint32_t))0x01238FD0)(N); } __except (EXCEPTION_EXECUTE_HANDLER) {}
            g_ours = false;
            Native_Emit("hunt_rate_reset", "pass", "\"why\":\"level 0\"");
        } else if (g_ours && !mineStill) {
            g_ours = false;   // someone else (a mission action) took the override: never fight it
            _snprintf_s(f, sizeof(f), _TRUNCATE, "\"flag\":%u,\"override_s\":%.1f", flag, ovr);
            Native_Emit("hunt_rate_yield", "info", f);
        }
    }

    static DWORD lastAt; static uint32_t lastLevel = 0xFFFFFFFF; static uint8_t lastFlag = 0xFF;
    const DWORD now = GetTickCount();
    if (now - lastAt < 10000 && level == lastLevel && flag == lastFlag) return;
    lastAt = now; lastLevel = level; lastFlag = flag;
    // per-level list sizes and the first element's raw ref (the dword at [e]+4) for each level
    char lv[512] = ""; size_t p = 0;
    const uint32_t arr = S ? Rd32(S + 0xA0) : 0;
    uint16_t sl = 0; if (S) Rd(S + 0xA6, &sl, 2);
    for (int i = 0; i < sl && i < 8 && arr; ++i) {
        const uint32_t ent = Rd32(arr + i * 4);
        uint16_t n = 0; const uint32_t els = ent ? Rd32(ent + 8) : 0; if (ent) Rd(ent + 0x0E, &n, 2);
        const uint32_t e0 = els && n ? Rd32(els) : 0;
        p += _snprintf_s(lv + p, sizeof(lv) - p, _TRUNCATE, "%s{\"n\":%u,\"e0\":\"%08X\",\"ref\":\"%08X\"}", i ? "," : "", n, e0, e0 ? Rd32(e0 + 4) : 0);
    }
    _snprintf_s(f, sizeof(f), _TRUNCATE,
                "\"N\":\"%08X\",\"S\":\"%08X\",\"same\":%d,\"spawner_this\":\"%08X\",\"spawner_calls\":%ld,\"level\":%u,\"active\":%u,\"levels\":%u,"
                "\"default_s\":%.2f,\"override_s\":%.2f,\"override_on\":%u,\"timer_on\":%u,\"ours\":%d,\"lists\":[%s]",
                N, S, N && N == S ? 1 : 0, thisP, (long)g_spawnCalls, level, active, levels, def, ovr, flag, timerOn, g_ours ? 1 : 0, lv);
    Native_Emit("hunt_state", "info", f);
}
