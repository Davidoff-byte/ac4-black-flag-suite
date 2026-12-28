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
#include "crash.h"

#include <stdio.h>
#include <string.h>

static void Native_Emit(const char* event, const char* outcome, const char* fields) { Journal_EmitCard("N3", "hunt", event, outcome, fields, nullptr); }

namespace {

const uintptr_t kNotGlobal = 0x04DECBE0u;


bool Rd(uintptr_t a, void* o, size_t n) { __try { memcpy(o, (const void*)a, n); return true; } __except (EXCEPTION_EXECUTE_HANDLER) { return false; } }
uint32_t Rd32(uintptr_t a) { uint32_t v = 0; Rd(a, &v, 4); return v; }

float g_ourRate = 0.0f;
bool g_ours = false;
int g_rateSec = 0;

} // namespace

// N6: heat drives the wave gap. HuntRateSec > 0 = one fixed gap (test value); else HuntHeat=1 uses the per-level
// table g_heatSec[level-1] (ini HuntRateL1..L4, defaults 240/150/90/60 s; the game's own gap here is 500 s).
int g_heatSec[4] = { 240, 150, 90, 60 };
bool g_heat = false;
void Hunt_SetHeat(bool on, const int sec[4]) { g_heat = on; for (int i = 0; i < 4; ++i) g_heatSec[i] = sec[i] < 10 ? 10 : (sec[i] > 600 ? 600 : sec[i]); }
void Hunt_SetRate(int sec) { g_rateSec = sec; }
// N19 fleets: while an encounter runs, its own gap (15 s while our ships are queued, 600 s after); 0 = normal logic
volatile LONG g_fleetRate = 0;
void Hunt_SetFleetRate(int sec) { InterlockedExchange(&g_fleetRate, sec); }
// N20d: the fleet sets its 600 s gap itself on the game tick (Fleet_TakeSwap). That value is ours too: before this, Hunt_Tick took it
// for a mission's, never cleared it, and Hunt_MissionOwnsWaves then blocked every later fleet fight (N20-S1).
volatile LONG g_tickRate = 0;
void Hunt_NoteTickRate(int sec) { InterlockedExchange(&g_tickRate, sec); }
static bool IsTickRate(float ovr) { const LONG r = g_tickRate; return r > 0 && ovr == (float)r; }
// N27a: the wanted object without a hook. IncreaseWantedLevel 0x01398990 -> 0x01271AC0: ecx = [N+0x0C], null-checked at 0x01271A5A, -> 0x013CA070:
// [ecx+0xBC] + 1. The spawner's own object links back to N at +0x10C (same=1 in 672 of 696 log lines, the other 24 were dead pointers the hook had
// kept over a world change). Both links and a sane level are checked, so a dead object reads as "none".
uint32_t Hunt_FreshM()
{
    const uint32_t N = Rd32(kNotGlobal), M = N ? Rd32(N + 0x0C) : 0;
    return M && Rd32(M + 0x10C) == N && Rd32(M + 0xBC) <= 10 ? M : 0;
}
// N29g: M+0x106 = the game's count of its hunter ships out; at most 4 in 8,500 log lines of 57 runs
int Hunt_ShipsOut() { const uint32_t M = Hunt_FreshM(); uint16_t n = 0; if (M) Rd(M + 0x106, &n, 2); return n <= 16 ? n : 0; }
// N20: the wave override byte is set and it is not ours: a mission action (0x01147EE0) runs the hunters now
bool Hunt_MissionOwnsWaves()
{
    const uint32_t N = Rd32(kNotGlobal); if (!N) return false;
    uint8_t flag = 0; float ovr = 0; Rd(N + 0x178, &flag, 1); Rd(N + 0x9C, &ovr, 4);
    return flag != 0 && !(g_ours && ovr == g_ourRate) && !IsTickRate(ovr);
}

// N29q: the wave gap is written on the game tick, by the game's own setter 0x01238FB0 / reset 0x01238FD0 (plain writes); the worker only asks. 0 nothing, 1 set, 2 reset.
// Until it is done the worker does not judge the values (they are still the old ones).
static volatile LONG g_huntAsk = 0, g_huntDone = 0; static float g_askRate = 0; static void AskHunt(int what, float rate) { g_askRate = rate; InterlockedExchange(&g_huntAsk, what); }
// N29r2: hunters that come because of our shorter gap do not sail into a boarding: less than 60 s to go = 60 s again, with the game's own timer call 0x00408D70 (as in Fleet_GameTick)
bool Board_On();
static void HoldWaves()
{
    static DWORD at = 0; if (!Board_On() || GetTickCount() - at < 5000) return; at = GetTickCount();
    const uint32_t M = Hunt_FreshM(), N = M ? Rd32(M + 0x10C) : 0, T = N ? N + 0x260 : 0, clk = T ? Rd32(T + 0x1C) : 0; uint8_t on = 0, flag = 0; float ovr = 0; uint64_t due = 0, held = 0, now = 0; if (!clk || Hunt_MissionOwnsWaves()) return;
    Rd(N + 0x178, &flag, 1); Rd(N + 0x9C, &ovr, 4); if (!flag || !((g_ours && ovr == g_ourRate) || IsTickRate(ovr))) return;
    if (!Rd(T + 0x18, &on, 1) || !on || !Rd(T + 8, &due, 8) || !Rd(T + 0x10, &held, 8) || held || !Rd(clk, &now, 8)) return;
    const double left = due > now ? (double)(due - now) / 30000.0 : 0; if (left >= 60.0) return;
    __try { ((void(__thiscall*)(uint32_t, float))0x00408D70u)(T, 60.0f); } __except (Own_Fault(GetExceptionInformation(), "wave hold")) { return; }
    char f[64]; _snprintf_s(f, sizeof(f), _TRUNCATE, "\"left_s\":%.1f", left); Native_Emit("hunt_wave_held", "info", f);
}
void Hunt_GameTick()
{
    HoldWaves();
    const LONG a = g_huntAsk; if (!a) return;
    const uint32_t N = Rd32(kNotGlobal); uint8_t flag = 0; float ovr = 0; Rd(N + 0x178, &flag, 1); Rd(N + 0x9C, &ovr, 4); const bool mine = flag && g_ours && ovr == g_ourRate;
    if (N && Hunt_FreshM()) {
        if (a == 1 && (!flag || mine)) { g_ourRate = g_askRate; ((void(__thiscall*)(uint32_t, float))0x01238FB0)(N, g_ourRate); g_ours = true; g_huntDone = 1; }
        else if (a == 2 && mine) { ((void(__thiscall*)(uint32_t))0x01238FD0)(N); g_ours = false; g_huntDone = 2; }
        else if (a == 2) g_ours = false;
    }
    InterlockedExchange(&g_huntAsk, 0);
}

// every 2 s from the native worker; logs every 10 s and on any change of level / override
void Hunt_Tick()
{
    char f[1024];
    const uint32_t N = Rd32(kNotGlobal);
    const uint32_t M = Hunt_FreshM();
    const uint32_t S = M ? Rd32(M + 0x10C) : 0;
    uint32_t level = 0; uint16_t active = 0, levels = 0; uint8_t flag = 0, timerOn = 0; float def = 0, ovr = 0;
    if (M) { level = Rd32(M + 0xBC); Rd(M + 0x106, &active, 2); }
    if (N) { Rd(N + 0x98, &def, 4); Rd(N + 0x9C, &ovr, 4); Rd(N + 0x178, &flag, 1); Rd(N + 0x278, &timerOn, 1); Rd(N + 0xA6, &levels, 2); }

    if (flag && IsTickRate(ovr)) { g_ours = true; g_ourRate = ovr; }   // adopt the fleet's own write, so the resets below clear it
    else if (!flag && g_fleetRate == 0) InterlockedExchange(&g_tickRate, 0);

    if (const LONG d = InterlockedExchange(&g_huntDone, 0)) { _snprintf_s(f, sizeof(f), _TRUNCATE, "\"level\":%u,\"rate_s\":%.1f,\"default_s\":%.1f", level, g_ourRate, def); Native_Emit(d == 1 ? "hunt_rate_set" : "hunt_rate_reset", "pass", f); }
    // the single write: our own interval while wanted (level > 0), through the game's own setter / reset
    const int fr = (int)g_fleetRate;
    const int want = fr > 0 ? fr : (g_rateSec > 0 ? g_rateSec : (g_heat && level >= 1 && level <= 4 ? g_heatSec[level - 1] : 0));
    static int s_fleetWas = 0;
    const bool idle = g_huntAsk == 0;   // an order of ours is still on its way: look again in 2 s
    if (idle && N && fr == 0 && s_fleetWas > 0 && g_ours && !(g_rateSec > 0 || g_heat)) {   // N19: the fleet's gap ends, nothing else of ours wants one
        const bool mine = flag && ovr == g_ourRate;
        if (mine) AskHunt(2, 0); else g_ours = false;
    }
    if (idle) s_fleetWas = fr;
    if (idle && N && (g_rateSec > 0 || g_heat || fr > 0)) {
        const bool mineStill = flag && g_ours && ovr == g_ourRate;
        if (level > 0 && level <= 4 && want > 0 && (!flag || (mineStill && (float)want != g_ourRate))) {
            AskHunt(1, (float)want);
        } else if (level == 0 && mineStill) {
            AskHunt(2, 0);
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
                "\"N\":\"%08X\",\"S\":\"%08X\",\"same\":%d,\"M\":\"%08X\",\"level\":%u,\"active\":%u,\"levels\":%u,"
                "\"default_s\":%.2f,\"override_s\":%.2f,\"override_on\":%u,\"timer_on\":%u,\"ours\":%d,\"lists\":[%s]",
                N, S, N && N == S ? 1 : 0, M, level, active, levels, def, ovr, flag, timerOn, g_ours ? 1 : 0, lv);
    Native_Emit("hunt_state", "info", f);
}
