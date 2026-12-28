// AC4LivingCaribbean N26 - guards against known crashes of the game itself ([Native] Guards=1).
//
// Taken from the co-op project (bf-coop v2/engine: actguard, sense, naval, fight, spawnlib, spawnkey; addresses, bytes and
// crash records there). krys's games always had them, through the test plugin; a player with only this mod did not. All the
// crash records are from co-op runs: that plain play reaches any of these is UNPROVEN, so every guard counts the times it
// kept the game from a bad pointer and the journal says so ("game_guard"). A place that another module has already patched is
// left alone. All run on engine threads: reads and counters only, no log, no engine call.
#include "common.h"
#include "crash.h"

#include <stdio.h>
#include <string.h>

bool Board_On();   // native_tick.cpp
namespace {

enum { G_SHIPNAV, G_PROP, G_LISTENER, G_ACTION, G_SIGHTNAV, G_SIGHTOWNER, G_PLACE, G_LOOKUP, G_N };
const char* const kName[G_N] = { "ship_navigation", "prop_cache", "dead_listener", "action_node", "sight_navigation", "sight_owner", "null_place", "spawn_lookup" };
volatile LONG g_hit[G_N] = {};
LONG g_told[G_N] = {};
int g_mode[G_N] = {};

uint32_t R(uintptr_t a) { uint32_t v = 0; ReadMemGuarded(a, &v, 4); return v; }

// 0x01A64AD0: a ship's navigation signal before SSrvNavigation +0xEC is set. 0 is the handler's own skip result.
void* g_oNav = nullptr;
int __fastcall Nav(void* self, void*)
{
    if (!self || !R((uintptr_t)self + 0xEC)) { InterlockedIncrement(&g_hit[G_SHIPNAV]); return 0; }
    return ((int(__thiscall*)(void*))g_oNav)(self);
}

// 0x013EE7A0 / 0x013F8850: a character's prop uses a component remembered at +0xB0 that is never refreshed. Clearing it makes the
// engine look it up again; a hit is counted when the fresh answer is another one (the old one was stale).
void* g_oProp = nullptr; void* g_oPropSet = nullptr;
void PropRun(void* self, void* fn)
{
    const uintptr_t s = (uintptr_t)self; uint32_t was = 0;
    if (s && R(s + 0x88) == 4 && ReadMemGuarded(s + 0xB0, &was, 4) && was) { __try { *(volatile uint32_t*)(s + 0xB0) = 0; } __except (EXCEPTION_EXECUTE_HANDLER) { was = 0; } } else was = 0;
    ((void(__thiscall*)(void*))fn)(self);
    if (was) { const uint32_t now = R(s + 0xB0); if (now && now != was) InterlockedIncrement(&g_hit[G_PROP]); }
}
void __fastcall Prop(void* self, void*) { PropRun(self, g_oProp); }
void __fastcall PropSet(void* self, void*) { PropRun(self, g_oPropSet); }

// 0x0064A080: an event told to a body the engine has already freed. 0 is the engine's own answer for no receiver.
void* g_oListen = nullptr;
int __fastcall Listen(void* ev, void*, void* recv)
{
    if (recv) {
        uint32_t vt = 0, comps = 0;
        if (!ReadMemGuarded((uintptr_t)recv, &vt, 4) || vt < 0x01E3A000u || vt >= 0x0527E000u || !ReadMemGuarded((uintptr_t)recv + 0x60, &comps, 4) || !comps) { InterlockedIncrement(&g_hit[G_LISTENER]); return 0; }
    }
    return ((int(__thiscall*)(void*, void*))g_oListen)(ev, recv);
}

// 0x00681AC9 in AnimNode_Dispatch: the switch calls +0x114 / +0x118 of a node without a test; its default case tests both.
void* g_rAct = nullptr; uintptr_t g_actDefault = 0x00681B75u;
int __cdecl ActDecide(uintptr_t node, uint32_t v)
{
    const uint32_t st = *(const volatile uint16_t*)(node + 0xFC) & 7u;
    const bool a = *(const volatile uint32_t*)(node + 0x114) != 0, b = *(const volatile uint32_t*)(node + 0x118) != 0, w = (uint16_t)v != 0;
    const bool bad = (st == 1 || st == 6) ? (!a || !b) : st == 2 ? !b : st == 3 ? (!a || (w && !b)) : st == 4 ? (w && (!a || !b)) : false;
    if (bad) InterlockedIncrement(&g_hit[G_ACTION]);
    return bad ? 1 : 0;   // only what the switch would really read through a null
}
__declspec(naked) void Act()
{
    __asm {
        push dword ptr [ebp - 4]
        push esi
        call ActDecide
        add esp, 8
        test eax, eax
        jnz skip
        jmp dword ptr [g_rAct]         // the trampoline runs the stolen movzx eax, [esi+0FCh]
    skip:
        mov edi, [ebp + 10h]           // 0x00681AD0, which every case runs before the switch
        jmp dword ptr [g_actDefault]
    }
}

// 0x01780647: a sight check on a body without its navigation; al = 0 is sub_1780610's own early exit.
void* g_rSNav = nullptr;
__declspec(naked) void SNav()
{
    __asm {
        mov ecx, [esi + 84h]
        test ecx, ecx
        jz bad
        cmp dword ptr [ecx + 14h], 0
        jz bad
        jmp dword ptr [g_rSNav]
    bad:
        lock inc dword ptr [g_hit + 16]    // G_SIGHTNAV
        xor al, al
        pop esi
        pop ebp
        ret 10h
    }
}
static_assert(G_SIGHTNAV == 4, "the offset in SNav");

// 0x0101CAA0: a sight check whose owner is gone.
void* g_rOwner = nullptr;
int __cdecl OwnerBad(uintptr_t self)
{
    uint32_t e = 0, vt = 0;
    const bool bad = !ReadMemGuarded(self + 0x78, &e, 4) || e < 0x10000u || !ReadMemGuarded(e, &vt, 4) || vt < 0x01E3A000u || vt >= 0x02743000u;
    if (bad) InterlockedIncrement(&g_hit[G_SIGHTOWNER]);
    return bad ? 1 : 0;
}
__declspec(naked) void Owner()
{
    __asm {
        pushad
        push ecx
        call OwnerBad
        add esp, 4
        test eax, eax
        popad
        jnz skip
        jmp dword ptr [g_rOwner]
    skip:
        xor al, al
        ret 4
    }
}

// 0x0056AD00 cdecl(matrix, entity): places a body whose spawn request is already empty; 0 is its own failure result.
void* g_oPlace = nullptr;
int __cdecl Place(void* m, void* ent)
{
    if (!ent) { InterlockedIncrement(&g_hit[G_PLACE]); return 0; }
    return ((int(__cdecl*)(void*, void*))g_oPlace)(m, ent);
}

// 0x005BC9D0: the spawner's search for a request by its body, under its own lock; a request without a handle is skipped.
// Crash 0x005BC9F8, 50 s after a boarding capture (co-op, 2026-12-07; the bad request was not one of the co-op mod's).
uintptr_t __fastcall Lookup(uintptr_t client, void*, uint32_t id, const uintptr_t* list)
{
    CRITICAL_SECTION* cs = *(CRITICAL_SECTION**)(client + 4);
    if (cs) EnterCriticalSection(cs);
    const uintptr_t* p = (const uintptr_t*)list[0]; const uintptr_t* end = p + *(const uint16_t*)((const uint8_t*)list + 6);
    uintptr_t found = 0;
    for (; p != end; ++p) {
        const uintptr_t q = *p, h = q ? R(q + 0x34) : 0; uint32_t b[3];
        if (!h || !ReadMemGuarded(h, b, 12)) { InterlockedIncrement(&g_hit[G_LOOKUP]); continue; }
        if ((((int32_t)b[2] < 0) ? b[0] : 0u) == id) { found = q; break; }
    }
    if (cs) LeaveCriticalSection(cs);
    return found;
}

void One(int g, uintptr_t va, const uint8_t* b, int len, const void* to, void** back)
{
    char how[64], f[200];
    const int m = Patch_Jump(va, b, len, to, back, how, sizeof(how));
    g_mode[g] = m;
    _snprintf_s(f, sizeof(f), _TRUNCATE, "\"guard\":\"%s\",\"va\":\"%08X\",\"mode\":%d,\"bytes\":\"%s\"%s", kName[g], (unsigned)va, m, how, m == -4 ? ",\"why\":\"already patched by another module, left alone\"" : "");
    Journal_EmitCard("N26", "guards", "guard_hook", m > 0 ? "pass" : (m == -4 ? "skip" : "fail"), f, nullptr);
}

}  // namespace

void Guards_Install()
{
    static const uint8_t bNav[] = { 0x56, 0x8B, 0xF1, 0x57, 0x8B, 0xBE, 0xEC, 0, 0, 0 }, bProp[] = { 0x83, 0xB9, 0x88, 0, 0, 0, 0x04 }, bSet[] = { 0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x5C },
        bAct[] = { 0x0F, 0xB7, 0x86, 0xFC, 0, 0, 0 }, bSNav[] = { 0x8B, 0x8E, 0x84, 0, 0, 0 }, bOwn[] = { 0x55, 0x8B, 0xEC, 0x53, 0x57 }, bPlace[] = { 0x55, 0x8B, 0xEC, 0x56, 0x8B, 0x75, 0x0C },
        bLook[] = { 0x55, 0x8B, 0xEC, 0x53, 0x56, 0x57, 0x8D, 0x79, 0x04 }, bListen[] = { 0x55, 0x8B, 0xEC, 0x8B, 0x4D, 0x08 };
    One(G_SHIPNAV, 0x01A64AD0u, bNav, sizeof(bNav), (void*)&Nav, &g_oNav);
    One(G_PROP, 0x013EE7A0u, bProp, sizeof(bProp), (void*)&Prop, &g_oProp);
    One(G_PROP, 0x013F8850u, bSet, sizeof(bSet), (void*)&PropSet, &g_oPropSet);
    One(G_LISTENER, 0x0064A080u, bListen, sizeof(bListen), (void*)&Listen, &g_oListen);
    One(G_ACTION, 0x00681AC9u, bAct, sizeof(bAct), (void*)&Act, &g_rAct);
    One(G_SIGHTNAV, 0x01780647u, bSNav, sizeof(bSNav), (void*)&SNav, &g_rSNav);
    One(G_SIGHTOWNER, 0x0101CAA0u, bOwn, sizeof(bOwn), (void*)&Owner, &g_rOwner);
    One(G_PLACE, 0x0056AD00u, bPlace, sizeof(bPlace), (void*)&Place, &g_oPlace);
    One(G_LOOKUP, 0x005BC9D0u, bLook, sizeof(bLook), (void*)&Lookup, nullptr);
}

void Guards_Report()   // worker
{
    for (int g = 0; g < G_N; ++g) {
        static DWORD at[G_N] = {}; const LONG n = g_hit[g], more = n - g_told[g];
        if (!more || (n > 50 && at[g] && GetTickCount() - at[g] < 10000)) continue;   // N29r2: every time; a guard that steps in all the time gets one line in ten seconds with the number
        g_told[g] = n; at[g] = GetTickCount() | 1;
        char f[160]; _snprintf_s(f, sizeof(f), _TRUNCATE, "\"guard\":\"%s\",\"count\":%ld,\"more\":%ld,\"boarding\":%d", kName[g], n, more, Board_On() ? 1 : 0);
        Journal_EmitCard("N26", "guards", "game_guard", "info", f, nullptr);
    }
}

void Guards_Describe(char* out, size_t cap)
{
    size_t p = 0; out[0] = 0;
    for (int g = 0; g < G_N; ++g) { const int w = _snprintf_s(out + p, cap - p, _TRUNCATE, "%s%s %s %ld", p ? ", " : "", kName[g], g_mode[g] > 0 ? "on" : (g_mode[g] == -4 ? "theirs" : "off"), g_hit[g]); if (w < 0) break; p += (size_t)w; }
}
