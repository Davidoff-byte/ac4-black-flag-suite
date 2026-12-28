// AC4LivingCaribbean CORE-V5 N18 - Tulum assassin followers ([Native] Followers=1, default 0).
//
// Bodies: built by the game itself from mod data (N14-v4 PASS): Mods/ALCAssassins makes the open world load the Tulum
// assassin templates, Mods/ALCAssassinCell places a guard post with the assassin BuildTag at the post (FollowerPostX/Y,
// default the Dry Tortuga copy at -4027.77, 4089.92). The game spawns two role-2 bodies there.
// Bind: on the game tick, the world entity list (world+0x80: data, size; entry = handle container, object = [hc]; probe.cpp
// ReadEntityListHeader) is walked for kind 2 / role 2 bodies (dword ent+0x9C: kind = &7, role = (&0x1F8)>>3, pilot.py
// describe) within 3 m (x,y) of the post: up to two.
// Drive: the engine's own NPC locomotion, ported from the co-op movement SDK (D:\AC4-SDK v2/engine/movesdk.cpp, measured
// there 4/4): CSrvNavigation = *(*(ent+0xE8)+0x94) with vtable 0x026F4B70; start 0x00A011D0 when never started; slot 49
// NavigateToPosition 0x01793650 (thiscall, 12 args, retn 30h) with the engine caller 0x01282FD0's template; both of v1's
// crash guards on the nav context. Gate at install: entry bytes (movesdk_sigs.h prefixes) and the two vtable slots.
// Pad (N1 LB events, worker thread): LB tap near a body (30 m) or once hired = call / regroup; LB hold = dismiss (back to
// the post). Hire: the first call charges FollowerHire reales through the N8 charge path (Tick_RequestCharge); refused when
// the purse is short. Game tick only for every engine call; no SEH around engine calls.
#include "common.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

void Native_Emit(const char* event, const char* outcome, const char* fields);
bool Tick_RequestCharge(int amount);
int Tick_ChargeResult();

namespace {

bool Rd(uintptr_t a, void* o, size_t n) { __try { memcpy(o, (const void*)a, n); return true; } __except (EXCEPTION_EXECUTE_HANDLER) { return false; } }
uint32_t Rd32(uintptr_t a) { uint32_t v = 0; Rd(a, &v, 4); return v; }

const uint32_t kNavVt = 0x026F4B70u, kNavTo = 0x01793650u, kNavStart = 0x00A011D0u, kNavLocate = 0x0179CDF0u;
struct alignas(16) V4 { float x, y, z, w; };

int g_on = 0, g_hire = 200, g_gate = 0;
float g_post[2] = { -4027.77f, 4089.92f };
struct Body { uint32_t ent; DWORD navAt; int navs; int lastRet; bool started; int bhvOff; };
float g_bindM = 3.0f;
int g_bhvMask = 1;   // FollowerBhvOff: bit k = turn slot k's behaviour off while following
Body g_b[2] = {};
int g_n = 0;
volatile LONG g_callReq = 0, g_dismissReq = 0;
int g_state = 0;          // 0 at post, 1 following, 2 hire pending
bool g_hired = false;
DWORD g_last = 0, g_lastScan = 0, g_lastLog = 0;
float g_pp[3] = {};

uint32_t Flags(uint32_t ent) { return Rd32(ent + 0x9C); }
int Kind(uint32_t f) { return (int)(f & 7); }
int Role(uint32_t f) { return (int)((f & 0x1F8) >> 3); }

uint32_t NavSvc(uint32_t ent)
{
    const uint32_t aic = Rd32(ent + 0xE8);
    const uint32_t svc = aic ? Rd32(aic + 0x94) : 0;
    return svc && Rd32(svc) == kNavVt ? svc : 0;
}
bool NavAlive(uint32_t svc)
{
    const uint32_t nctx = Rd32(svc + 0x84), n4 = nctx ? Rd32(nctx + 4) : 0, h40 = n4 ? Rd32(n4 + 0x40) : 0;
    if (!h40) return false;
    const uint32_t obj = Rd32(nctx + 0xC), c8 = obj ? Rd32(obj + 0xC8) : 0;
    return c8 != 0;
}
// game tick: walk toward pos at speed (movesdk Speed: 4 Regular, 6 Fast)
int NavTo(Body& b, const float pos[3], int speed, const float face[2])
{
    const uint32_t svc = NavSvc(b.ent);
    if (!svc) return -1;
    uint16_t started = 0xFFFF; uint32_t owner = 1;
    Rd(svc + 0xA, &started, 2); Rd(svc + 0x88, &owner, 4);
    if (started == 0 && owner == 0) { ((int(__thiscall*)(void*))kNavStart)((void*)(uintptr_t)svc); b.started = true; }
    if (!NavAlive(svc)) return -2;
    alignas(16) V4 p = { pos[0], pos[1], pos[2], 1.0f };
    alignas(16) V4 d = { face[0], face[1], 0.0f, 0.0f };
    typedef int(__thiscall * NavTo_t)(void*, const V4*, int, int, int, float, int, const V4*, void*, float, int, float, float);
    const int r = ((NavTo_t)kNavTo)((void*)(uintptr_t)svc, &p, speed, 0, 1, 0.5f, 0, &d, nullptr, 0.985f, -1, 4.5f, 1.0f);
    b.lastRet = r & 0xFF; b.navs++;
    return 1;
}

void* Bhv(uint32_t ent) { return ((void*(__thiscall*)(void*))0x005220D0u)((void*)(uintptr_t)ent); }
// game tick: engine Component::SetEnabled 0x007130C0 (flag 0x4000000 at comp+4) on the body's behaviour component
void SetBhv(Body& b, bool off)
{
    if (!(g_bhvMask & (1 << (int)(&b - g_b)))) return;
    if ((b.bhvOff != 0) == off) return;
    void* c = Bhv(b.ent);
    if (!c) return;
    ((void(__thiscall*)(void*, bool))0x007130C0u)(c, !off);
    b.bhvOff = off ? 1 : 0;
    char x[120]; _snprintf_s(x, sizeof(x), _TRUNCATE, "\"ent\":\"%08X\",\"behaviour\":\"%s\",\"flags\":\"%08X\"", b.ent, off ? "off" : "on", Rd32((uintptr_t)c + 4));
    Native_Emit("follower_behaviour", "info", x);
}

bool InWorld(uint32_t ent)
{
    void* w = ((void*(__cdecl*)())0x0054D4D0)();
    if (!w) return false;
    const uint32_t list = Rd32((uintptr_t)w + 0x80); int32_t sz = 0; Rd((uintptr_t)w + 0x84, &sz, 4);
    if (!list || sz <= 0 || sz > 200000) return false;
    for (int i = 0; i < sz && i < 20000; ++i) { const uint32_t hc = Rd32(list + i * 4u); if (hc && Rd32(hc) == ent) return true; }
    return false;
}

void Scan()
{
    void* w = ((void*(__cdecl*)())0x0054D4D0)();
    if (!w) return;
    const uint32_t list = Rd32((uintptr_t)w + 0x80); int32_t sz = 0; Rd((uintptr_t)w + 0x84, &sz, 4);
    if (!list || sz <= 0 || sz > 200000) return;
    for (int i = 0; i < sz && i < 20000 && g_n < 2; ++i) {
        const uint32_t hc = Rd32(list + i * 4u); const uint32_t ent = hc ? Rd32(hc) : 0;
        if (!ent) continue;
        const uint32_t f = Flags(ent);
        if (Kind(f) != 2 || Role(f) != 2) continue;
        float p[3]; if (!Rd(ent + 0x40, p, 12)) continue;
        if (hypotf(p[0] - g_post[0], p[1] - g_post[1]) > g_bindM) continue;
        bool have = false; for (int k = 0; k < g_n; ++k) have |= g_b[k].ent == ent;
        if (have) continue;
        g_b[g_n] = Body{ ent, 0, 0, 0, false, 0 };
        ++g_n;
        char x[200]; _snprintf_s(x, sizeof(x), _TRUNCATE, "\"ent\":\"%08X\",\"slot\":%d,\"pos\":[%.1f,%.1f,%.1f],\"nav\":\"%08X\"", ent, g_n - 1, p[0], p[1], p[2], NavSvc(ent));
        Native_Emit("follower_bound", "info", x);
    }
}

void SendHome()
{
    for (int k = 0; k < g_n; ++k) {
        float bp[3] = {}; Rd(g_b[k].ent + 0x40, bp, 12);
        const float pos[3] = { g_post[0] + (k ? 1.2f : -1.2f), g_post[1], bp[2] };
        const float face[2] = { 0.0f, 1.0f };
        NavTo(g_b[k], pos, 4, face);
    }
}

} // namespace

int Follow_Install(int on, int hire, float postX, float postY, int bhvMask, char* how, size_t cap)
{
    g_bhvMask = bhvMask / 1000; g_bindM = (float)(bhvMask % 1000);
    g_on = on; g_hire = hire; g_post[0] = postX; g_post[1] = postY;
    // gate: entry prefixes from movesdk_sigs.h (non-wildcard heads) and the two CSrvNavigation slots
    const uint8_t navTo[15] = { 0x53, 0x8B, 0xDC, 0x83, 0xEC, 0x08, 0x83, 0xE4, 0xF0, 0x83, 0xC4, 0x04, 0x55, 0x8B, 0x6B };
    const uint8_t navStart[5] = { 0x56, 0x57, 0x8B, 0xF1, 0xE8 };
    uint8_t a[15] = {}, b[5] = {};
    const bool okA = Rd(kNavTo, a, 15) && !memcmp(a, navTo, 15);
    const bool okB = Rd(kNavStart, b, 5) && !memcmp(b, navStart, 5);
    const bool okS49 = Rd32(kNavVt + 4 * 49) == kNavTo, okS45 = Rd32(kNavVt + 4 * 45) == kNavLocate;
    // behaviour getter 0x005220D0 (push ecx; add ecx,0E3h; call 0x521010; ret) and SetEnabled 0x007130C0 (55 8B EC 80 7D 08 00)
    const uint8_t bg[7] = { 0x51, 0x81, 0xC1, 0xE3, 0x00, 0x00, 0x00 }, se[7] = { 0x55, 0x8B, 0xEC, 0x80, 0x7D, 0x08, 0x00 };
    uint8_t c[7] = {}, e[7] = {};
    const bool okC = Rd(0x005220D0u, c, 7) && !memcmp(c, bg, 7), okE = Rd(0x007130C0u, e, 7) && !memcmp(e, se, 7);
    g_gate = okA && okB && okS49 && okS45 && okC && okE;
    _snprintf_s(how, cap, _TRUNCATE, "navto %d start %d slot49 %d slot45 %d bhv %d setenabled %d", okA, okB, okS49, okS45, okC, okE);
    if (!g_gate) g_on = 0;
    return g_gate ? 1 : -1;
}

bool Follow_Want() { return g_on && GetTickCount() - g_last >= 500; }

void Follow_Call() { if (g_on) InterlockedExchange(&g_callReq, 1); }
void Follow_Dismiss() { if (g_on) InterlockedExchange(&g_dismissReq, 1); }

// game tick (player Human update, player = the current player entity)
void Follow_Tick(uint32_t player)
{
    if (!g_on) return;
    const DWORD now = GetTickCount();
    g_last = now;
    Rd(player + 0x40, g_pp, 12);
    char x[320];
    {
        for (int k = 0; k < g_n; ++k) if (!InWorld(g_b[k].ent)) {
            _snprintf_s(x, sizeof(x), _TRUNCATE, "\"ent\":\"%08X\",\"slot\":%d,\"state\":%d,\"navs\":%d", g_b[k].ent, k, g_state, g_b[k].navs);
            Native_Emit("follower_lost", "info", x);
            g_b[k] = g_b[g_n - 1]; --g_n; --k;
        }
        if (g_n < 2 && now - g_lastScan >= 2000) { g_lastScan = now; Scan(); }
    }
    float nearest = 1e9f;
    for (int k = 0; k < g_n; ++k) { float p[3] = {}; if (Rd(g_b[k].ent + 0x40, p, 12)) nearest = fminf(nearest, hypotf(p[0] - g_pp[0], p[1] - g_pp[1])); }
    if (InterlockedExchange(&g_callReq, 0)) {
        if (!g_n) Native_Emit("follower_call", "skip", "\"reason\":\"no body bound\"");
        else if (!g_hired && nearest > 30.0f) { _snprintf_s(x, sizeof(x), _TRUNCATE, "\"reason\":\"too far to hire\",\"nearest_m\":%.0f", nearest); Native_Emit("follower_call", "skip", x); }
        else if (!g_hired && g_state != 2) {
            if (Tick_RequestCharge(g_hire)) { g_state = 2; _snprintf_s(x, sizeof(x), _TRUNCATE, "\"cost\":%d,\"nearest_m\":%.0f", g_hire, nearest); Native_Emit("follower_hire_asked", "info", x); }
        } else if (g_hired) { g_state = 1; for (int k = 0; k < g_n; ++k) SetBhv(g_b[k], true); _snprintf_s(x, sizeof(x), _TRUNCATE, "\"bodies\":%d,\"nearest_m\":%.0f", g_n, nearest); Native_Emit("follower_call", "info", x); }
    }
    if (g_state == 2 && Tick_ChargeResult() != 0) {
        const int r = Tick_ChargeResult();
        g_hired = r == 1; g_state = g_hired ? 1 : 0;
        if (g_hired) for (int k = 0; k < g_n; ++k) SetBhv(g_b[k], true);
        _snprintf_s(x, sizeof(x), _TRUNCATE, "\"cost\":%d,\"result\":%d,\"bodies\":%d", g_hire, r, g_n);
        Native_Emit(g_hired ? "follower_hired" : "follower_hire_refused", "info", x);
    }
    if (InterlockedExchange(&g_dismissReq, 0) && g_state == 1) {
        g_state = 0; SendHome();
        for (int k = 0; k < g_n; ++k) SetBhv(g_b[k], false);   // its own guard behaviour takes it back to the post
        _snprintf_s(x, sizeof(x), _TRUNCATE, "\"bodies\":%d", g_n);
        Native_Emit("follower_dismissed", "info", x);
    }
    if (g_state == 1) {
        for (int k = 0; k < g_n; ++k) {
            Body& b = g_b[k];
            if (now - b.navAt < 1000) continue;
            float p[3] = {}; if (!Rd(b.ent + 0x40, p, 12)) continue;
            const float dx = g_pp[0] - p[0], dy = g_pp[1] - p[1], d = hypotf(dx, dy);
            if (d < 3.5f) continue;
            b.navAt = now;
            const float side = k ? 1.5f : -1.5f;
            const float tgt[3] = { g_pp[0] - dx / d * 2.0f + (-dy / d) * side, g_pp[1] - dy / d * 2.0f + (dx / d) * side, g_pp[2] };
            const float face[2] = { dx / d, dy / d };
            const int r = NavTo(b, tgt, d > 12.0f ? 6 : 4, face);
            if (r < 0) { _snprintf_s(x, sizeof(x), _TRUNCATE, "\"ent\":\"%08X\",\"reason\":\"%s\"", b.ent, r == -1 ? "no nav service" : "nav context not ready"); Native_Emit("follower_nav", "skip", x); }
        }
    }
    if (now - g_lastLog >= 5000 && g_n) {
        g_lastLog = now;
        int len = _snprintf_s(x, sizeof(x), _TRUNCATE, "\"state\":%d,\"hired\":%d,\"player\":[%.1f,%.1f],\"bodies\":[", g_state, g_hired ? 1 : 0, g_pp[0], g_pp[1]);
        for (int k = 0; k < g_n && len > 0; ++k) {
            float p[3] = {}; Rd(g_b[k].ent + 0x40, p, 12); for (float& v : p) if (!(v == v) || fabsf(v) > 1e6f) v = 0.0f;   // never print nan (N18-v1 line 930)
            const uint32_t f = Flags(g_b[k].ent);
            len += _snprintf_s(x + len, sizeof(x) - len, _TRUNCATE, "%s{\"ent\":\"%08X\",\"d\":%.1f,\"pos\":[%.1f,%.1f,%.1f],\"role\":%d,\"navs\":%d,\"ret\":%d,\"bhv_off\":%d}",
                               k ? "," : "", g_b[k].ent, hypotf(p[0] - g_pp[0], p[1] - g_pp[1]), p[0], p[1], p[2], Role(f), g_b[k].navs, g_b[k].lastRet, g_b[k].bhvOff);
        }
        if (len > 0) _snprintf_s(x + len, sizeof(x) - len, _TRUNCATE, "]");
        Native_Emit("follower_state", "info", x);
    }
}
