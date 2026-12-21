// AC4LivingCaribbean CORE-V5 - Naval Nemesis v2, read-only first slice ([Native] NavalOutcome / NavalCensus, default 0).
//
// Boarding outcome (AC4BFSP.exe, capstone reads of the exe 2026-12-21, work\phase6\tools\disasm.py):
//   sub_12EE300 thiscall(X, int flag), ret 4, prologue 55 8B EC 83 EC 08 (6 bytes, no relative operands). ctx = [X+0x0C].
//   It allocates the NavalOrderEvent (sub_10828B0), stores handle containers [ctx+0xD0] (own ship) at event+0x30 and
//   [ctx+0xD4] (the other ship) at event+0xA8, event+0x34 = 12, event+0xCC = flag; when flag != 0 it copies the token
//   [X+0x10] (char*, "Free"/"Seize"/"Sink"; null -> the string at 0x01E3E570) and stores sub_12CA530(X) (1 Free, 2 Seize,
//   4 Sink, 8, 9) at event+0x98, then posts it (sub_649FE0). Callers: 0x012FED88, 0x012FEFEE (sub_12FEB00, the executor)
//   and 0x01302B68 (sub_1302B30). We read X / ctx at entry and call the original unchanged.
// Ships (ports of the co-op v2 engine/ship.cpp reads, each re-read from the exe 2026-12-21):
//   World::GetCurrentWorld 0x0054D4D0 = [0x02AC1630]+0x50; World::GetWorldComponentByType 0x00718B20 thiscall(world, desc),
//   walks world+0x28 (u16 count +0x2E) asking each component's descriptor (vt+0x14) via sub_A1F100; naval descriptor held at
//   0x028B168C; naval list mgr+0x3E8, u16 count mgr+0x3EE, stride 0xD0, entry = handle container, entity = [hc] while
//   [hc+8] < 0. Ship class (sub_11AA850): f = [ent+0x9C]; (f&7)==3 && (f&0x1F8)==0xE8 -> (f>>9)&0x3F: 1 GunBoat 2 Schooner
//   3 Brig 4 Frigate 6 ManOfWar 7 Jackdaw 8-11 SuperShip 12 Qar 13 Revenge 14 Begin 15 NossoSenhor 16 Eldorado (names from
//   the co-op table, UNVERIFIED here beyond the bit layout). Ship entity vtable 0x01E4A128. Position = matrix row 3, ent+0x40.
// The census runs on our worker thread: memory reads inside __try plus the two getters above, as the Map Creator's watch
// thread does with GetCurrentWorld/GetPlayer (UNVERIFIED as thread-safe: the list can change under us; reads only).
#include "common.h"
#include "../overlay/overlay_api.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

void Native_Emit(const char* event, const char* outcome, const char* fields);

namespace {

const uintptr_t kOutcome = 0x012EE300u;
const uint8_t kOutcomePro[6] = { 0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x08 };
const uint32_t kShipVt = 0x01E4A128u;

typedef void(__fastcall* OutcomeFn)(void* x, void* edx, int flag);
OutcomeFn g_outOrig = nullptr;

struct OutEv { volatile LONG ready; DWORD tick; int flag; char token[16]; uint32_t own, other; int ownCls, otherCls; };
OutEv g_out[32];
volatile LONG g_outW = 0;
LONG g_outR = 0;

bool Rd(uintptr_t a, void* o, size_t n) { __try { memcpy(o, (const void*)a, n); return true; } __except (EXCEPTION_EXECUTE_HANDLER) { return false; } }
uint32_t Rd32(uintptr_t a) { uint32_t v = 0; Rd(a, &v, 4); return v; }

uint32_t EntityOfHc(uint32_t hc)
{
    if (!hc || hc == 0x04DD5F8Cu) return 0;
    int32_t valid = 0;
    if (!Rd(hc + 8, &valid, 4) || valid >= 0) return 0;
    return Rd32(hc);
}

int ClassOf(uint32_t ent)
{
    if (!ent || Rd32(ent) != kShipVt) return -1;
    const uint32_t f = Rd32(ent + 0x9C);
    return ((f & 7u) == 3u && (f & 0x1F8u) == 0xE8u) ? (int)((f >> 9) & 0x3Fu) : 0;
}

void __fastcall OutcomeHook(void* x, void* edx, int flag)
{
    const LONG i = InterlockedIncrement(&g_outW) - 1;
    OutEv& e = g_out[i % 32];
    if (!e.ready) {
        e.tick = GetTickCount(); e.flag = flag; e.token[0] = 0;
        const uint32_t ctx = Rd32((uintptr_t)x + 0x0C);
        const uint32_t tok = Rd32((uintptr_t)x + 0x10);
        if (tok) { char t[16] = {}; if (Rd(tok, t, 15)) { t[15] = 0; for (int k = 0; t[k]; ++k) if (t[k] < 0x20 || t[k] > 0x7E) { t[k] = 0; break; } strcpy_s(e.token, t); } }
        e.own = ctx ? EntityOfHc(Rd32(ctx + 0xD0)) : 0;
        e.other = ctx ? EntityOfHc(Rd32(ctx + 0xD4)) : 0;
        e.ownCls = ClassOf(e.own); e.otherCls = ClassOf(e.other);
        InterlockedExchange(&e.ready, 1);
    }
    g_outOrig(x, edx, flag);
}

// ---- captains (sidecar only; nothing is written into the game) -----------------------------------------------------
const char* kFirst[] = { "Diego", "Mateo", "Rafael", "Luis", "Esteban", "Thomas", "William", "Edmund", "Josiah", "Hector", "Benedict", "Alonso" };
const char* kLast[] = { "de Vargas", "Morrow", "Calloway", "Ibarra", "Thorne", "Salcedo", "Ashby", "Quintero", "Blackwood", "Urrutia", "Pike", "Mendoza" };
const char* kTitle[] = { "the Iron", "the Unbowed", "Red-Hand", "the Patient", "Saltblood", "the Gentleman", "Cannon-Mad", "the Hound" };
const char* kTrait[] = { "heavy broadsides", "fast in a chase", "boards early", "mortar barrages", "rams", "fights to the last" };
const char* kFaction[] = { "Spanish Navy", "British Navy" };

struct Captain { bool used; uint32_t ent; int cls; int rank; char name[48]; char title[24]; char trait[32]; const char* faction; DWORD seenAt; bool announced; int state; int returns; };
Captain g_cap[16];
int g_capSeq = 0;
uint32_t g_seed = 7331;
float g_rangeM = 400.0f;

uint32_t Mix(uint32_t a) { a ^= a >> 16; a *= 0x7FEB352Du; a ^= a >> 15; a *= 0x846CA68Bu; a ^= a >> 16; return a; }
bool HighLevel(int cls) { return cls == 4 || cls == 6 || (cls >= 8 && cls <= 16); }
const char* ClassName(int c)
{
    switch (c) { case 1: return "gunboat"; case 2: return "schooner"; case 3: return "brig"; case 4: return "frigate"; case 6: return "man o' war";
    case 7: return "jackdaw"; default: return c >= 8 && c <= 16 ? "legendary ship" : "ship"; }
}

Captain* CaptainFor(uint32_t ent, int cls, bool make)
{
    for (Captain& c : g_cap) if (c.used && c.ent == ent && c.cls == cls) return &c;
    if (!make) return nullptr;
    for (Captain& c : g_cap) if (!c.used) {
        const uint32_t h = Mix(g_seed ^ (uint32_t)(++g_capSeq * 2654435761u) ^ (uint32_t)cls);
        c = Captain{};
        c.used = true; c.ent = ent; c.cls = cls; c.rank = cls >= 8 ? 3 : (cls == 6 ? 2 : 1);
        _snprintf_s(c.name, sizeof(c.name), _TRUNCATE, "%s %s", kFirst[h % 12], kLast[(h >> 8) % 12]);
        strcpy_s(c.title, kTitle[(h >> 16) % 8]);
        strcpy_s(c.trait, kTrait[(h >> 20) % 6]);
        c.faction = kFaction[(h >> 28) & 1];
        return &c;
    }
    return nullptr;
}

void EmitCaptain(const char* event, const Captain& c, const char* extra)
{
    char f[512];
    _snprintf_s(f, sizeof(f), _TRUNCATE, "\"ent\":\"%08X\",\"class\":%d,\"ship\":\"%s\",\"name\":\"%s\",\"title\":\"%s\",\"faction\":\"%s\",\"trait\":\"%s\",\"rank\":%d,\"returns\":%d%s%s",
                c.ent, c.cls, ClassName(c.cls), c.name, c.title, c.faction, c.trait, c.rank, c.returns, extra && extra[0] ? "," : "", extra ? extra : "");
    Native_Emit(event, "info", f);
}

bool g_ovl = false;
int g_returnPct = 50;

} // namespace

// mode 1 = detour installed, <0 refused (bytes in how)
int Naval_Install(int seed, int rangeM, int returnPct, bool overlayOk, char* how, size_t cap)
{
    g_seed = (uint32_t)seed; g_rangeM = (float)rangeM; g_returnPct = returnPct; g_ovl = overlayOk;
    uint8_t cur[6];
    if (!Rd(kOutcome, cur, 6)) { strcpy_s(how, cap, "unreadable"); return -1; }
    _snprintf_s(how, cap, _TRUNCATE, "%02X %02X %02X %02X %02X %02X", cur[0], cur[1], cur[2], cur[3], cur[4], cur[5]);
    if (memcmp(cur, kOutcomePro, 6)) return -4;
    uint8_t* tr = (uint8_t*)VirtualAlloc(nullptr, 32, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!tr) return -2;
    memcpy(tr, kOutcomePro, 6);
    tr[6] = 0xE9; *(int32_t*)(tr + 7) = (int32_t)(kOutcome + 6 - ((uintptr_t)tr + 11));
    g_outOrig = (OutcomeFn)(void*)tr;
    DWORD old;
    if (!VirtualProtect((void*)kOutcome, 6, PAGE_EXECUTE_READWRITE, &old)) return -3;
    uint8_t patch[6] = { 0xE9, 0, 0, 0, 0, 0x90 };
    *(int32_t*)(patch + 1) = (int32_t)((uintptr_t)&OutcomeHook - (kOutcome + 5));
    memcpy((void*)kOutcome, patch, 6);
    VirtualProtect((void*)kOutcome, 6, old, &old);
    FlushInstructionCache(GetCurrentProcess(), (void*)kOutcome, 6);
    return 1;
}

void Naval_SetOverlay(bool ok) { g_ovl = ok; }

// Drains boarding outcomes (any time) and, when census is on, walks the naval list (call about every 2 s).
void Naval_Tick(bool census)
{
    char f[512];
    for (int n = 0; n < 8; ++n) {
        OutEv& e = g_out[g_outR % 32];
        if (!e.ready) break;
        Captain* c = nullptr;
        for (Captain& k : g_cap) if (k.used && k.ent && (k.ent == e.other || k.ent == e.own)) { c = &k; break; }
        _snprintf_s(f, sizeof(f), _TRUNCATE, "\"tick\":%lu,\"flag\":%d,\"token\":\"%s\",\"own\":\"%08X\",\"own_class\":%d,\"other\":\"%08X\",\"other_class\":%d,\"captain\":\"%s\"",
                    e.tick, e.flag, e.token, e.own, e.ownCls, e.other, e.otherCls, c ? c->name : "");
        Native_Emit("boarding_outcome", "info", f);
        if (c && e.flag) {
            const bool seize = !strcmp(e.token, "Seize");
            const bool spare = !strcmp(e.token, "Free") || !strcmp(e.token, "Sink");
            if (seize) {
                c->state = 2; EmitCaptain("captain_retired", *c, "\"why\":\"seize\"");
                if (g_ovl) { char t[128]; _snprintf_s(t, sizeof(t), _TRUNCATE, "%s %s is finished: you took the %s", c->name, c->title, ClassName(c->cls)); Overlay_PushNotice(t, 5.0f, 0xC0D0FF); }
            } else if (spare) {
                const uint32_t roll = Mix(g_seed ^ e.tick ^ c->ent) % 100;
                char x[96]; _snprintf_s(x, sizeof(x), _TRUNCATE, "\"why\":\"%s\",\"roll\":%u,\"return_pct\":%d,\"will_return\":%d", e.token, roll, g_returnPct, roll < (uint32_t)g_returnPct ? 1 : 0);
                if (roll < (uint32_t)g_returnPct) { c->state = 1; c->returns++; c->rank++; EmitCaptain("captain_will_return", *c, x); }
                else { c->state = 2; EmitCaptain("captain_lost", *c, x); }
                if (g_ovl && roll < (uint32_t)g_returnPct) { char t[128]; _snprintf_s(t, sizeof(t), _TRUNCATE, "%s %s swears revenge", c->name, c->title); Overlay_PushNotice(t, 5.0f, 0xFFB060); }
            }
        }
        InterlockedExchange(&e.ready, 0);
        ++g_outR;
    }
    if (!census) return;
    int byCls[20] = {}; int total = 0; int bad = 0;
    float pp[3] = {}; bool havePlayer = false;
    __try {
        void* w = ((void*(__cdecl*)())0x0054D4D0)();
        if (!w) return;
        uint8_t* pl = ((uint8_t*(__thiscall*)(void*))0x0070E810)(w);
        if (pl) { memcpy(pp, pl + 0x40, 12); havePlayer = true; }
        void* desc = (void*)(uintptr_t)Rd32(0x028B168Cu);
        if (!desc) return;
        uint8_t* mgr = ((uint8_t*(__thiscall*)(void*, void*))0x00718B20)(w, desc);
        if (!mgr) return;
        const uint32_t list = Rd32((uintptr_t)mgr + 0x3E8);
        uint16_t cnt = 0; Rd((uintptr_t)mgr + 0x3EE, &cnt, 2);
        for (int i = 0; i < cnt && i < 256 && list; ++i) {
            const uint32_t ent = EntityOfHc(Rd32(list + (uint32_t)i * 0xD0u));
            const int cls = ClassOf(ent);
            if (cls < 0) { ++bad; continue; }
            ++total; if (cls < 20) byCls[cls]++;
            if (!HighLevel(cls) || !havePlayer) continue;
            float p[3]; if (!Rd(ent + 0x40, p, 12)) continue;
            const float d = sqrtf((p[0] - pp[0]) * (p[0] - pp[0]) + (p[1] - pp[1]) * (p[1] - pp[1]));
            if (d > g_rangeM) continue;
            Captain* c = CaptainFor(ent, cls, true);
            if (!c) continue;
            c->seenAt = GetTickCount();
            if (!c->announced) {
                c->announced = true;
                char x[64]; _snprintf_s(x, sizeof(x), _TRUNCATE, "\"dist_m\":%.0f", d);
                EmitCaptain("captain_sighted", *c, x);
                if (g_ovl) { char t[160]; _snprintf_s(t, sizeof(t), _TRUNCATE, "%s %s (%s) commands the %s nearby", c->name, c->title, c->faction, ClassName(cls)); Overlay_PushNotice(t, 6.0f, 0xFFE080); }
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        Native_Emit("naval_census", "fail", "\"reason\":\"exception\"");
        return;
    }
    static DWORD lastAt; const DWORD now = GetTickCount();
    if (now - lastAt >= 10000) {
        lastAt = now;
        _snprintf_s(f, sizeof(f), _TRUNCATE, "\"ships\":%d,\"bad\":%d,\"gunboat\":%d,\"schooner\":%d,\"brig\":%d,\"frigate\":%d,\"manowar\":%d,\"jackdaw\":%d,\"legendary\":%d,\"player\":[%.1f,%.1f,%.1f]",
                    total, bad, byCls[1], byCls[2], byCls[3], byCls[4], byCls[6], byCls[7], byCls[8] + byCls[9] + byCls[10] + byCls[11] + byCls[12] + byCls[13] + byCls[14] + byCls[15] + byCls[16], pp[0], pp[1], pp[2]);
        Native_Emit("naval_census", "info", f);
    }
}
