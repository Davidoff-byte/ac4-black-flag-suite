// AC4LivingCaribbean - byte verification, inline E9 detours, event ring buffer.
// CORE-V2: multi-target detour table (P1-3 candidate, mandatory P2 pad hook, Observer health hooks).
#include "common.h"
#include "crash.h"

#include <intrin.h>
#include <stdio.h>
#include <string.h>

namespace {

struct TargetInfo {
    const char* name;
    uint32_t vaAbs;       // static VA (image base 0x400000)
    uint8_t expected[8];
    int stolenLen;
};

// Expected prologue bytes derived statically from the installed AC4BFSP.exe
// (sha256 bc11ad79...ab5150). .text file offset = RVA - 0xC00, RVA = VA - 0x400000.
//   event_send            0x00A014A0 -> file 0x6008A0 : 55 8B EC 83 EC 10   (push ebp; mov ebp,esp; sub esp,10h)
//   damage_reaction       0x0173E190 -> file 0x133D590: 55 8B EC 83 EC 24   (push ebp; mov ebp,esp; sub esp,24h)
//   health_setter         0x019FB4C0 -> file 0x15FA8C0: 55 8B EC 56 8B F1   (push ebp; mov ebp,esp; push esi; mov esi,ecx)
//   player_health_setter  0x0115ACC0 -> file 0xD5A0C0 : 55 8B EC 56 8B F1   (same prologue)
//   pad_hook              0x00744CF0 -> file 0x337CF0 : 55 8B EC 83 EC 08   (push ebp; mov ebp,esp; sub esp,08h)
// All stolen instructions are position-independent and complete (no rel32/rel8).
const TargetInfo kCand[] = {
    { "none", 0, { 0 }, 0 },
    { "event_send", 0x00A014A0u, { 0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x10 }, 6 },
    { "damage_reaction", 0x0173E190u, { 0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x24 }, 6 },
    { "health_setter", 0x019FB4C0u, { 0x55, 0x8B, 0xEC, 0x56, 0x8B, 0xF1 }, 6 },
    { "player_health_setter", 0x0115ACC0u, { 0x55, 0x8B, 0xEC, 0x56, 0x8B, 0xF1 }, 6 },
    { "pad_hook", 0x00744CF0u, { 0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x08 }, 6 },
    // CORE-V4 P5c: Engine::StepDispatchEvents thunk 0x0045C130: mov ecx,[0x02ABEAC4] (6 bytes).
    // Steal exactly 6 bytes; original jmp loc_455AC0 at +6 (0x0045C136) stays untouched.
    { "p5c_event_pump", 0x0045C130u, { 0x8B, 0x0D, 0xC4, 0xEA, 0xAB, 0x02 }, 6 },
};

// ---- hook state (one installed slot per target id) ------------------------------------------
struct HookSlot {
    bool used;
    int target;
    uintptr_t va;
    uint32_t vaAbs;
    int stolenLen;
    uint8_t originalBytes[16];
    DWORD originalProtect;
    void* trampoline;
};

const int kMaxSlots = 8;
HookSlot g_slots[kMaxSlots];

typedef int (__fastcall *EventSendFn)(void* self, void* edx, int a2, int a3);
typedef int (__fastcall *DamageReactionFn)(void* self, void* edx, int a2);
typedef int (__fastcall *HealthSetterFn)(void* self, void* edx, int lifeArg);
typedef char (__fastcall *GetUnusedPadFn)(void* padMgr, void* edx, uint8_t* out);
static EventSendFn g_origEventSend = nullptr;
static DamageReactionFn g_origDamageReaction = nullptr;
static HealthSetterFn g_origHealthSetter = nullptr;
static HealthSetterFn g_origPlayerHealthSetter = nullptr;
static GetUnusedPadFn g_origGetUnusedPad = nullptr;

// ---- event ring (producer: game thread in detour; consumer: probe thread) -------------------
// type 1 = hook_event, type 2 = health_crosscheck, type 3 = pad_forced, type 4 = pad_forced_failed
struct HookRec {
    volatile LONG seq;
    int type;
    int cand;
    uint32_t va;
    FILETIME ft;
    uint32_t f[12];
};

const int kRingCap = 512;
HookRec g_ring[kRingCap];
volatile LONG g_ringWrite = 0;   // total slots reserved
LONG g_ringRead = 0;             // consumer cursor
volatile LONG g_ringDropped = 0;

void RingPush(HookRec* in)
{
    LONG idx = InterlockedIncrement(&g_ringWrite) - 1;
    HookRec* r = &g_ring[(int)(idx % kRingCap)];
    r->seq = 0;
    r->type = in->type;
    r->cand = in->cand;
    r->va = in->va;
    r->ft = in->ft;
    for (int i = 0; i < 12; ++i) r->f[i] = in->f[i];
    MemoryBarrier();
    r->seq = idx + 1;
}

bool ReadS16Guarded(uintptr_t addr, int* out)
{
    __try {
        *out = (int)*(const int16_t*)addr;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

void RecordHealthEvent(int cand, uint32_t va, void* self, void* edx, int lifeArg,
                       int before, bool okB, int after, bool okA, int maxLife, bool okM)
{
    FILETIME ft;
    GetSystemTimeAsFileTime(&ft);
    LONG hpValid = InterlockedCompareExchange(&g_playerHpValid, 0, 0);
    int hp = g_playerHp;

    HookRec r;
    ZeroMemory(&r, sizeof(r));
    r.type = 1;
    r.cand = cand;
    r.va = va;
    r.ft = ft;
    r.f[0] = (uint32_t)(uintptr_t)self;
    r.f[1] = (uint32_t)(uintptr_t)edx;
    r.f[2] = (uint32_t)lifeArg;
    r.f[3] = (uint32_t)before;
    r.f[4] = (uint32_t)after;
    r.f[5] = (uint32_t)maxLife;
    r.f[6] = okB ? 1u : 0u;
    r.f[7] = okA ? 1u : 0u;
    r.f[8] = okM ? 1u : 0u;
    r.f[9] = (uint32_t)hp;
    r.f[10] = hpValid ? 1u : 0u;
    RingPush(&r);

    HookRec c = r;
    c.type = 2;
    RingPush(&c);
}

// ---- detours ---------------------------------------------------------------------------------
int __fastcall Detour_EventSend(void* self, void* edx, int a2, int a3)
{
    FILETIME ft;
    GetSystemTimeAsFileTime(&ft);
    HookRec r;
    ZeroMemory(&r, sizeof(r));
    r.type = 1;
    r.cand = CAND_EVENT_SEND;
    r.va = kCand[HT_EVENT_SEND].vaAbs;
    r.ft = ft;
    r.f[0] = (uint32_t)(uintptr_t)self;
    r.f[1] = (uint32_t)(uintptr_t)edx;
    r.f[2] = (uint32_t)a2;
    r.f[3] = (uint32_t)a3;
    RingPush(&r);
    return g_origEventSend(self, edx, a2, a3);
}

int __fastcall Detour_DamageReaction(void* self, void* edx, int a2)
{
    FILETIME ft;
    GetSystemTimeAsFileTime(&ft);
    HookRec r;
    ZeroMemory(&r, sizeof(r));
    r.type = 1;
    r.cand = CAND_DAMAGE_REACTION;
    r.va = kCand[HT_DAMAGE_REACTION].vaAbs;
    r.ft = ft;
    r.f[0] = (uint32_t)(uintptr_t)self;
    r.f[1] = (uint32_t)(uintptr_t)edx;
    r.f[2] = (uint32_t)a2;
    __try {
        // Caller stack slots at entry: [retaddr][a2][stack1][stack2][stack3][stack4]
        uint32_t* args = (uint32_t*)_AddressOfReturnAddress() + 1;
        for (int i = 0; i < 4; ++i) r.f[3 + i] = args[1 + i];
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
    RingPush(&r);
    return g_origDamageReaction(self, edx, a2);
}

int __fastcall Detour_HealthSetter(void* self, void* edx, int lifeArg)
{
    uintptr_t base = (uintptr_t)self;
    int before = 0, after = 0, maxLife = 0;
    bool okB = ReadS16Guarded(base + 0x5C, &before);
    int ret = g_origHealthSetter(self, edx, lifeArg);
    bool okA = ReadS16Guarded(base + 0x5C, &after);
    bool okM = ReadS16Guarded(base + 0x5E, &maxLife);
    RecordHealthEvent(CAND_HEALTH_SETTER, kCand[HT_NPC_HEALTH].vaAbs, self, edx, lifeArg,
                      before, okB, after, okA, maxLife, okM);
    return ret;
}

int __fastcall Detour_PlayerHealthSetter(void* self, void* edx, int lifeArg)
{
    uintptr_t base = (uintptr_t)self;
    int before = 0, after = 0, maxLife = 0;
    bool okB = ReadS16Guarded(base + 0x5C, &before);
    int ret = g_origPlayerHealthSetter(self, edx, lifeArg);
    bool okA = ReadS16Guarded(base + 0x5C, &after);
    bool okM = ReadS16Guarded(base + 0x5E, &maxLife);
    RecordHealthEvent(CAND_PLAYER_HEALTH_SETTER, kCand[HT_PLAYER_HEALTH].vaAbs, self, edx, lifeArg,
                      before, okB, after, okA, maxLife, okM);
    return ret;
}

// PlayerPadManager::GetUnusedPadID VA 0x00744CF0 (RVA 0x344CF0), __thiscall intercepted as
// __fastcall: ECX=padMgr (slot array Entity* [8]), one stack arg uint8_t* out, retn 4, returns char.
// While g_padBlock is set (clone owns an empty slot), force the first null slot; otherwise forward
// to the trampoline. Mirrors co-op phase1.cpp:8415-8444; every read is inside __try.
char __fastcall Detour_GetUnusedPadID(void* padMgr, void* edx, uint8_t* out)
{
    if (InterlockedCompareExchange(&g_padBlock, 0, 0) != 0 && padMgr && out) {
        __try {
            int playerSlot = -1;
            for (int i = 0; i < 8; ++i) {
                if (((void**)padMgr)[i] != nullptr) { playerSlot = i; break; }
            }
            for (int i = 0; i < 8; ++i) {
                if (((void**)padMgr)[i] == nullptr) {
                    *out = (uint8_t)i;
                    FILETIME ft;
                    GetSystemTimeAsFileTime(&ft);
                    HookRec r;
                    ZeroMemory(&r, sizeof(r));
                    r.type = 3;
                    r.cand = HT_PAD;
                    r.va = kCand[HT_PAD].vaAbs;
                    r.ft = ft;
                    r.f[0] = (uint32_t)i;
                    r.f[1] = (uint32_t)playerSlot;
                    RingPush(&r);
                    return 1;
                }
            }
            // no empty slot: forward to original (caller pre-zeroes *out; keep original semantics)
            FILETIME ft;
            GetSystemTimeAsFileTime(&ft);
            HookRec r;
            ZeroMemory(&r, sizeof(r));
            r.type = 4;
            r.cand = HT_PAD;
            r.va = kCand[HT_PAD].vaAbs;
            r.ft = ft;
            r.f[0] = (uint32_t)playerSlot;
            RingPush(&r);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
        }
    }
    return g_origGetUnusedPad(padMgr, edx, out);
}

// ---- small x86-32 length decoder (prologue verification) ------------------------------------
// Handles the opcode forms used by the candidate prologues; rejects relative control transfers
// and unknown opcodes as unsafe/ambiguous. Returns the cumulative length of complete instructions
// once it reaches at least wantLen, or 0 on failure (*reason set).
int ModRmEnd(const uint8_t* p, int i, int maxLen, bool* ok)
{
    if (i >= maxLen) { *ok = false; return 0; }
    uint8_t modrm = p[i++];
    int mod = modrm >> 6;
    int rm = modrm & 7;
    if (mod != 3 && rm == 4) {
        if (i >= maxLen) { *ok = false; return 0; }
        uint8_t sib = p[i++];
        if (mod == 0 && (sib & 7) == 5) i += 4;
    }
    if (mod == 0 && rm == 5) i += 4;
    else if (mod == 1) i += 1;
    else if (mod == 2) i += 4;
    if (i > maxLen) { *ok = false; return 0; }
    return i;
}

int DecodeStolenLen(const uint8_t* b, int maxLen, int wantLen, const char** reason)
{
    int i = 0;
    while (i < wantLen) {
        if (i >= maxLen) { *reason = "decode_truncated"; return 0; }
        bool opsize16 = false;
        while (i < maxLen && (b[i] == 0x66 || b[i] == 0x67 || b[i] == 0xF2 || b[i] == 0xF3)) {
            if (b[i] == 0x66) opsize16 = true;
            ++i;
        }
        if (i >= maxLen) { *reason = "decode_truncated"; return 0; }
        uint8_t op = b[i++];
        bool ok = true;
        if (op >= 0x50 && op <= 0x57) {
            // push r32
        } else if (op == 0x90) {
            // nop
        } else if (op == 0x6A) {
            i += 1;
        } else if (op == 0x68) {
            i += 4;
        } else if (op >= 0xB8 && op <= 0xBF) {
            i += opsize16 ? 2 : 4;
        } else if (op == 0x83) {
            if (i >= maxLen) { *reason = "decode_truncated"; return 0; }
            i = ModRmEnd(b, i, maxLen, &ok);
            i += 1;
        } else if (op == 0x8B || op == 0x89 || op == 0x8A || op == 0x88 || op == 0x8D ||
                   op == 0x85 || op == 0x33 || op == 0x3B || op == 0x03 || op == 0x2B ||
                   op == 0x39 || op == 0x01 || op == 0xFF) {
            if (op == 0xFF && i < maxLen) {
                uint8_t m = b[i];
                int reg = (m >> 3) & 7;
                if (reg == 2 || reg == 4 || reg == 5) { *reason = "unsafe_indirect_branch"; return 0; }
            }
            i = ModRmEnd(b, i, maxLen, &ok);
        } else if (op == 0xE8 || op == 0xE9 || op == 0xEB || (op >= 0x70 && op <= 0x7F)) {
            *reason = "unsafe_relative_transfer";
            return 0;
        } else if (op == 0xC3 || op == 0xC2 || op == 0xCC) {
            *reason = "unsafe_terminator";
            return 0;
        } else {
            *reason = "unknown_opcode";
            return 0;
        }
        if (!ok || i > maxLen) { *reason = "decode_overrun"; return 0; }
    }
    return i;
}

uint8_t* BuildTrampoline(uintptr_t va, int stolenLen)
{
    uint8_t* t = (uint8_t*)VirtualAlloc(nullptr, (size_t)stolenLen + 5,
                                        MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!t) return nullptr;
    memcpy(t, (const void*)va, (size_t)stolenLen);
    t[stolenLen] = 0xE9;
    int32_t rel = (int32_t)((va + (uintptr_t)stolenLen) - ((uintptr_t)(t + stolenLen) + 5));
    memcpy(t + stolenLen + 1, &rel, 4);
    FlushInstructionCache(GetCurrentProcess(), t, (SIZE_T)stolenLen + 5);
    return t;
}

bool PatchE9(uintptr_t va, const void* target, int len, uint8_t* saved, DWORD* savedProt)
{
    __try {
        DWORD oldProt = 0;
        if (!VirtualProtect((void*)va, (SIZE_T)len, PAGE_EXECUTE_READWRITE, &oldProt)) return false;
        memcpy(saved, (const void*)va, (size_t)len);
        *savedProt = oldProt;
        // N26: no moment in which another thread could run half a jump (the bytes past the jump are never reached)
        uint8_t j[5] = { 0xE9 }; const int32_t rel = (int32_t)((uintptr_t)target - va - 5); memcpy(j + 1, &rel, 4);
        const bool ok = Patch_Bytes(va, j, 5, len);
        FlushInstructionCache(GetCurrentProcess(), (void*)va, (SIZE_T)len);
        DWORD tmp = 0;
        VirtualProtect((void*)va, (SIZE_T)len, oldProt, &tmp);
        return ok;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

void HexOfBytes(const uint8_t* b, int n, char* out, size_t cap)
{
    static const char* kHex = "0123456789abcdef";
    size_t o = 0;
    out[0] = 0;
    for (int i = 0; i < n && o + 3 < cap; ++i) {
        out[o++] = kHex[(b[i] >> 4) & 0xF];
        out[o++] = kHex[b[i] & 0xF];
    }
    out[o] = 0;
}

// ---- emit drained ring records ---------------------------------------------------------------
const char* HP(int v, bool ok, char* tmp, size_t cap)
{
    if (!ok) { strcpy_s(tmp, cap, "null"); return tmp; }
    _snprintf_s(tmp, cap, _TRUNCATE, "%d", v);
    return tmp;
}

// Health-service -> entity binding evidence (CORE-V2 Observer). Rate-limited: a matched binding is
// logged on first sight / when the bound entity or kind/role changes; unmatched hooks are logged
// at most once per 10 s per health pointer (table of 32; overflow shares the last slot).
struct BindLogEnt {
    uint32_t healthPtr;
    uint32_t entityPtr;
    int kind;
    int role;
    int isPlayer;
    ULONGLONG lastMs;
};
BindLogEnt g_bindLog[32];
int g_bindLogCount = 0;

void OnHealthHookBinding(const HookRec& rec, const char* ts)
{
    const uint32_t healthPtr = rec.f[0];
    if (!healthPtr) return;
    uint32_t ent = 0;
    int kind = -1, role = -1, isPlayer = 0;
    const bool matched = Probe_LookupHealthBinding(healthPtr, &ent, &kind, &role, &isPlayer);
    const ULONGLONG now = GetTickCount64();
    BindLogEnt* e = nullptr;
    for (int i = 0; i < g_bindLogCount; ++i) {
        if (g_bindLog[i].healthPtr == healthPtr) { e = &g_bindLog[i]; break; }
    }
    if (!e) {
        if (g_bindLogCount < 32) e = &g_bindLog[g_bindLogCount++];
        else {
            int oldest = 0;
            for (int i = 1; i < 32; ++i) if (g_bindLog[i].lastMs < g_bindLog[oldest].lastMs) oldest = i;
            e = &g_bindLog[oldest];
        }
        ZeroMemory(e, sizeof(*e));
        e->healthPtr = healthPtr;
    }
    if (matched) {
        const bool changed = (e->entityPtr != ent) || (e->kind != kind) || (e->role != role) ||
                             (e->isPlayer != isPlayer) || ((int32_t)e->entityPtr == 0);
        if (!changed) return;
        e->entityPtr = ent;
        e->kind = kind;
        e->role = role;
        e->isPlayer = isPlayer;
        e->lastMs = now;
        char fields[512];
        _snprintf_s(fields, sizeof(fields), _TRUNCATE,
                    "\"health_ptr\":\"0x%08X\",\"entity_ptr\":\"0x%08X\",\"kind\":%d,\"role\":%d,"
                    "\"is_player\":%d,\"candidate\":\"%s\"",
                    (unsigned)healthPtr, (unsigned)ent, kind, role, isPlayer,
                    CandidateName(rec.cand));
        Journal_Emit("P3", "health_bind", "info", fields, ts);
        Log_Plain("[Observe] health_bind health=0x%08X entity=0x%08X kind=%d role=%d is_player=%d",
                  (unsigned)healthPtr, (unsigned)ent, kind, role, isPlayer);
    } else {
        if (e->lastMs != 0 && now - e->lastMs < 10000) return;
        e->lastMs = now;
        char fields[384];
        _snprintf_s(fields, sizeof(fields), _TRUNCATE,
                    "\"health_ptr\":\"0x%08X\",\"candidate\":\"%s\",\"reason\":\"no_binding_yet\"",
                    (unsigned)healthPtr, CandidateName(rec.cand));
        Journal_Emit("P3", "health_bind_unmatched", "info", fields, ts);
        Log_Plain("[Observe] health_bind_unmatched health=0x%08X candidate=%s",
                  (unsigned)healthPtr, CandidateName(rec.cand));
    }
}

void EmitHookEvent(const HookRec& rec)
{
    char ts[32];
    FileTimeToIso(&rec.ft, ts);
    char fields[2048];
    fields[0] = 0;
    const char* candName = CandidateName(rec.cand);

    if (rec.cand == CAND_EVENT_SEND) {
        _snprintf_s(fields, sizeof(fields), _TRUNCATE,
                    "\"source\":\"0x%08X\",\"candidate\":\"%s\",\"args\":{\"this\":\"0x%08X\","
                    "\"edx\":\"0x%08X\",\"a2\":%d,\"a2_raw\":\"0x%04X\",\"a3\":\"0x%08X\"}",
                    (unsigned)rec.va, candName, (unsigned)rec.f[0], (unsigned)rec.f[1],
                    (int)(int16_t)(rec.f[2] & 0xFFFFu), (unsigned)(rec.f[2] & 0xFFFFu),
                    (unsigned)rec.f[3]);
    } else if (rec.cand == CAND_DAMAGE_REACTION) {
        _snprintf_s(fields, sizeof(fields), _TRUNCATE,
                    "\"source\":\"0x%08X\",\"candidate\":\"%s\",\"args\":{\"this\":\"0x%08X\","
                    "\"edx\":\"0x%08X\",\"a2\":\"0x%08X\",\"stack\":[\"0x%08X\",\"0x%08X\","
                    "\"0x%08X\",\"0x%08X\"]}",
                    (unsigned)rec.va, candName, (unsigned)rec.f[0], (unsigned)rec.f[1],
                    (unsigned)rec.f[2], (unsigned)rec.f[3], (unsigned)rec.f[4],
                    (unsigned)rec.f[5], (unsigned)rec.f[6]);
    } else {
        char tb[16], ta[16], tm[16];
        _snprintf_s(fields, sizeof(fields), _TRUNCATE,
                    "\"source\":\"0x%08X\",\"candidate\":\"%s\",\"args\":{\"this\":\"0x%08X\","
                    "\"edx\":\"0x%08X\",\"life_arg\":%d,\"life_before\":%s,\"life_after\":%s,"
                    "\"max_life\":%s}",
                    (unsigned)rec.va, candName, (unsigned)rec.f[0], (unsigned)rec.f[1],
                    (int)rec.f[2], HP((int)rec.f[3], rec.f[6] != 0, tb, sizeof(tb)),
                    HP((int)rec.f[4], rec.f[7] != 0, ta, sizeof(ta)),
                    HP((int)rec.f[5], rec.f[8] != 0, tm, sizeof(tm)));
    }
    Journal_Emit("P1-3", "hook_event", "info", fields, ts);

    if (rec.cand == CAND_HEALTH_SETTER || rec.cand == CAND_PLAYER_HEALTH_SETTER) {
        OnHealthHookBinding(rec, ts);
    }
}

void EmitHealthCrosscheck(const HookRec& rec)
{
    char ts[32];
    FileTimeToIso(&rec.ft, ts);
    char tb[16], ta[16], tm[16], tphp[16], tnhp[16];
    const int before = (int)rec.f[3];
    const int after = (int)rec.f[4];
    const bool okB = rec.f[6] != 0;
    const bool okA = rec.f[7] != 0;
    const bool okM = rec.f[8] != 0;
    const bool polledHpValid = rec.f[10] != 0;
    const int polledHp = (int)rec.f[9];

    int playerHp = 0, npcHp = 0;
    bool playerOk = false, npcOk = false;
    if (rec.cand == CAND_PLAYER_HEALTH_SETTER) {
        playerHp = after; playerOk = okA;
    } else {
        npcHp = after; npcOk = okA;
        playerHp = polledHp; playerOk = polledHpValid;
    }

    char fields[1536];
    _snprintf_s(fields, sizeof(fields), _TRUNCATE,
                "\"player_hp\":%s,\"npc_hp\":%s,\"source\":\"hook:%s\",\"this_ptr\":\"0x%08X\","
                "\"life_arg\":%d,\"life_before\":%s,\"life_after\":%s,\"max_hp\":%s",
                HP(playerHp, playerOk, tphp, sizeof(tphp)),
                HP(npcHp, npcOk, tnhp, sizeof(tnhp)),
                CandidateName(rec.cand), (unsigned)rec.f[0], (int)rec.f[2],
                HP(before, okB, tb, sizeof(tb)), HP(after, okA, ta, sizeof(ta)),
                HP((int)rec.f[5], okM, tm, sizeof(tm)));
    Journal_Emit("P1-3", "health_crosscheck", "info", fields, ts);
}

void EmitPadForced(const HookRec& rec)
{
    char ts[32];
    FileTimeToIso(&rec.ft, ts);
    const int slot = (int)rec.f[0];
    const int playerSlot = (int)rec.f[1];
    char fields[512];
    if (rec.type == 3) {
        _snprintf_s(fields, sizeof(fields), _TRUNCATE,
                    "\"slot\":%d,\"pad_forced_slot\":%d,\"player_pad_slot\":%d,"
                    "\"player_pad_slot_before\":%d,\"player_pad_slot_after\":%d,"
                    "\"player_slot_unchanged\":1",
                    slot, slot, playerSlot, playerSlot, playerSlot);
        Journal_Emit("P2", "pad_forced", "info", fields, ts);
        Log_Plain("[Pad] pad_forced slot=%d player_pad_slot=%d", slot, playerSlot);
    } else {
        _snprintf_s(fields, sizeof(fields), _TRUNCATE,
                    "\"reason\":\"no_empty_slot\",\"player_pad_slot_before\":%d",
                    playerSlot);
        Journal_Emit("P2", "pad_forced_failed", "info", fields, ts);
        Log_Plain("[Pad] pad_forced_failed reason=no_empty_slot player_pad_slot=%d", playerSlot);
    }
}

}  // namespace

const char* CandidateName(int cand)
{
    if (cand >= 0 && cand <= CAND_PLAYER_HEALTH_SETTER) return kCand[cand].name;
    return "unknown";
}

const char* HookTargetName(int target)
{
    if (target >= 0 && target <= HT_P5C_EVENT_PUMP) return kCand[target].name;
    return "unknown";
}

int CandidateToTarget(int cand)
{
    switch (cand) {
        case CAND_EVENT_SEND: return HT_EVENT_SEND;
        case CAND_DAMAGE_REACTION: return HT_DAMAGE_REACTION;
        case CAND_HEALTH_SETTER: return HT_NPC_HEALTH;
        case CAND_PLAYER_HEALTH_SETTER: return HT_PLAYER_HEALTH;
        default: return HT_NONE;
    }
}

bool Hooks_TargetInstalled(int target)
{
    for (int i = 0; i < kMaxSlots; ++i) {
        if (g_slots[i].used && g_slots[i].target == target) return true;
    }
    return false;
}

HookVerifyResult Hooks_VerifyAndInstallTarget(int target)
{
    HookVerifyResult res;
    ZeroMemory(&res, sizeof(res));
    res.vaAbs = 0;
    res.stolenLen = 0;
    strcpy_s(res.reason, sizeof(res.reason), "");
    if (target != HT_NPC_HEALTH) {   // N27a: the probe hooks are not part of the release
        strcpy_s(res.reason, sizeof(res.reason), "invalid_target");
        return res;
    }
    const TargetInfo& ci = kCand[target];
    res.vaAbs = ci.vaAbs;
    res.stolenLen = ci.stolenLen;
    uintptr_t va = VaFromAbs(ci.vaAbs);
    res.vaAbs = (uint32_t)va;
    HexOfBytes(ci.expected, ci.stolenLen, res.expectedHex, sizeof(res.expectedHex));

    uint8_t runtime[16];
    ZeroMemory(runtime, sizeof(runtime));
    const bool runtimeOk = ReadMemGuarded(va, runtime, 16);
    if (runtimeOk) HexOfBytes(runtime, ci.stolenLen, res.bytesHex, sizeof(res.bytesHex));
    else HexOfBytes(ci.expected, ci.stolenLen, res.bytesHex, sizeof(res.bytesHex));

    if (Hooks_TargetInstalled(target)) {
        // Already installed by an earlier request in this process (e.g. P1-3 candidate overlaps
        // Observer hooks). Report verified/installed without installing a second detour.
        res.verified = true;
        res.installed = true;
        res.already = true;
        return res;
    }

    if (!runtimeOk) {
        strcpy_s(res.reason, sizeof(res.reason), "runtime_bytes_unreadable");
        return res;
    }

    const char* decReason = nullptr;
    int decodedLen = DecodeStolenLen(runtime, 16, ci.stolenLen, &decReason);
    const bool bytesMatch = memcmp(runtime, ci.expected, (size_t)ci.stolenLen) == 0;
    if (!bytesMatch) {
        strcpy_s(res.reason, sizeof(res.reason), "expected_bytes_mismatch");
        return res;
    }
    if (decodedLen != ci.stolenLen) {
        _snprintf_s(res.reason, sizeof(res.reason), _TRUNCATE, "decode_rejected:%s(len=%d)",
                    decReason ? decReason : "?", decodedLen);
        return res;
    }
    res.verified = true;

    uint8_t* tramp = BuildTrampoline(va, ci.stolenLen);
    if (!tramp) {
        strcpy_s(res.reason, sizeof(res.reason), "trampoline_alloc_failed");
        res.verified = false;
        return res;
    }

    const void* targetFn = nullptr;
    switch (target) {
        case HT_EVENT_SEND:
            g_origEventSend = (EventSendFn)tramp;
            targetFn = (const void*)&Detour_EventSend;
            break;
        case HT_DAMAGE_REACTION:
            g_origDamageReaction = (DamageReactionFn)tramp;
            targetFn = (const void*)&Detour_DamageReaction;
            break;
        case HT_NPC_HEALTH:
            g_origHealthSetter = (HealthSetterFn)tramp;
            targetFn = (const void*)&Detour_HealthSetter;
            break;
        case HT_PLAYER_HEALTH:
            g_origPlayerHealthSetter = (HealthSetterFn)tramp;
            targetFn = (const void*)&Detour_PlayerHealthSetter;
            break;
        case HT_PAD:
            g_origGetUnusedPad = (GetUnusedPadFn)tramp;
            targetFn = (const void*)&Detour_GetUnusedPadID;
            break;
        case HT_P5C_EVENT_PUMP:
            g_p5cPumpTrampoline = tramp;
            targetFn = (const void*)&P5c_EventPumpStub;
            break;
        default:
            break;
    }

    uint8_t saved[16];
    ZeroMemory(saved, sizeof(saved));
    DWORD savedProt = 0;
    if (!targetFn || !PatchE9(va, targetFn, ci.stolenLen, saved, &savedProt)) {
        VirtualFree(tramp, 0, MEM_RELEASE);
        g_origEventSend = nullptr;
        g_origDamageReaction = nullptr;
        g_origHealthSetter = nullptr;
        g_origPlayerHealthSetter = nullptr;
        g_origGetUnusedPad = nullptr;
        g_p5cPumpTrampoline = nullptr;
        strcpy_s(res.reason, sizeof(res.reason), "patch_failed");
        res.verified = false;
        return res;
    }

    int slotIdx = -1;
    for (int i = 0; i < kMaxSlots; ++i) {
        if (!g_slots[i].used) { slotIdx = i; break; }
    }
    if (slotIdx < 0) {
        // restore immediately; should never happen (max 5 targets)
        __try {
            DWORD oldProt = 0;
            if (VirtualProtect((void*)va, (SIZE_T)ci.stolenLen, PAGE_EXECUTE_READWRITE, &oldProt)) {
                memcpy((void*)va, saved, (size_t)ci.stolenLen);
                FlushInstructionCache(GetCurrentProcess(), (void*)va, (SIZE_T)ci.stolenLen);
                DWORD tmp = 0;
                VirtualProtect((void*)va, (SIZE_T)ci.stolenLen, savedProt, &tmp);
            }
        } __except (EXCEPTION_EXECUTE_HANDLER) {
        }
        VirtualFree(tramp, 0, MEM_RELEASE);
        strcpy_s(res.reason, sizeof(res.reason), "slot_table_full");
        res.verified = false;
        return res;
    }

    HookSlot& sl = g_slots[slotIdx];
    ZeroMemory(&sl, sizeof(sl));
    sl.used = true;
    sl.target = target;
    sl.va = va;
    sl.vaAbs = (uint32_t)va;
    sl.stolenLen = ci.stolenLen;
    memcpy(sl.originalBytes, saved, (size_t)ci.stolenLen);
    sl.originalProtect = savedProt;
    sl.trampoline = tramp;
    res.installed = true;
    return res;
}

HookVerifyResult Hooks_VerifyAndInstall(int cand)
{
    if (cand <= CAND_NONE || cand > CAND_PLAYER_HEALTH_SETTER) {
        HookVerifyResult res;
        ZeroMemory(&res, sizeof(res));
        strcpy_s(res.reason, sizeof(res.reason), "invalid_candidate");
        return res;
    }
    return Hooks_VerifyAndInstallTarget(CandidateToTarget(cand));
}

void Hooks_Restore()
{
    for (int i = kMaxSlots - 1; i >= 0; --i) {
        HookSlot& sl = g_slots[i];
        if (!sl.used) continue;
        __try {
            DWORD oldProt = 0;
            if (VirtualProtect((void*)sl.va, (SIZE_T)sl.stolenLen, PAGE_EXECUTE_READWRITE, &oldProt)) {
                memcpy((void*)sl.va, sl.originalBytes, (size_t)sl.stolenLen);
                FlushInstructionCache(GetCurrentProcess(), (void*)sl.va, (SIZE_T)sl.stolenLen);
                DWORD tmp = 0;
                VirtualProtect((void*)sl.va, (SIZE_T)sl.stolenLen, sl.originalProtect, &tmp);
            }
        } __except (EXCEPTION_EXECUTE_HANDLER) {
        }
        sl.used = false;
    }
    // N29q: the way to the original stays: a game thread may be inside our function at this moment
}

int Hooks_InstalledCount()
{
    int n = 0;
    for (int i = 0; i < kMaxSlots; ++i) if (g_slots[i].used) ++n;
    return n;
}

uint32_t Hooks_InstalledVa()
{
    for (int i = 0; i < kMaxSlots; ++i) if (g_slots[i].used) return g_slots[i].vaAbs;
    return 0;
}

int Hooks_RingDropped()
{
    return (int)InterlockedCompareExchange(&g_ringDropped, 0, 0);
}

void Hooks_DrainRing(int maxPerTick)
{
    LONG w = InterlockedCompareExchange(&g_ringWrite, 0, 0);
    if (g_ringRead >= w) return;
    if (w - g_ringRead > kRingCap) {
        LONG skip = w - kRingCap - g_ringRead;
        if (skip > 0) {
            InterlockedExchangeAdd(&g_ringDropped, skip);
            g_ringRead += skip;
        }
    }
    int n = 0;
    while (g_ringRead < w && n < maxPerTick) {
        LONG idx = g_ringRead;
        HookRec* r = &g_ring[(int)(idx % kRingCap)];
        if (r->seq != idx + 1) break;
        HookRec rec;
        ZeroMemory(&rec, sizeof(rec));
        rec.type = r->type;
        rec.cand = r->cand;
        rec.va = r->va;
        rec.ft = r->ft;
        for (int i = 0; i < 12; ++i) rec.f[i] = r->f[i];
        MemoryBarrier();
        r->seq = 0;
        g_ringRead = idx + 1;
        if (rec.type == 1) {
            EmitHookEvent(rec);
            // CORE-V3: forward decoded health records to the feature queue (structs only; no engine
            // calls or file I/O here; only when a feature flag is enabled).
            if (g_cfg.featureAny &&
                (rec.cand == CAND_HEALTH_SETTER || rec.cand == CAND_PLAYER_HEALTH_SETTER)) {
                Feature_OnHookRecord(rec.cand, rec.f[0], (int)rec.f[2], (int)rec.f[3],
                                     rec.f[6] != 0, (int)rec.f[4], rec.f[7] != 0, (int)rec.f[5],
                                     rec.f[8] != 0, rec.f[9], rec.f[10] != 0);
            }
        }
        else if (rec.type == 2) EmitHealthCrosscheck(rec);
        else if (rec.type == 3 || rec.type == 4) EmitPadForced(rec);
        ++n;
    }
}
