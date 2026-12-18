// AC4Combat.asi - combat tuning for Assassin's Creed IV Black Flag (AC4BFSP.exe 1.08, imagebase 0x400000).
// Separate workstream from AC4Coop / AC4Gfx. Loaded only in D:\AC4-COMBAT\game.
// Every hook site and its expected bytes are listed in HOOKS.md with the decompile evidence.
// Each feature has its own ini toggle; plugins\AC4Combat.ini is re-read when it changes (hot reload).
#include <windows.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <intrin.h>

// ---------------------------------------------------------------- log
static char g_ini[MAX_PATH], g_logPath[MAX_PATH];
static CRITICAL_SECTION g_logCs;
static void Log(const char* fmt, ...) {
    EnterCriticalSection(&g_logCs);
    FILE* f = fopen(g_logPath, "a");
    if (f) {
        SYSTEMTIME t; GetLocalTime(&t);
        fprintf(f, "%02d:%02d:%02d.%03d ", t.wHour, t.wMinute, t.wSecond, t.wMilliseconds);
        va_list a; va_start(a, fmt); vfprintf(f, fmt, a); va_end(a);
        fputc('\n', f); fclose(f);
    }
    LeaveCriticalSection(&g_logCs);
}

// ---------------------------------------------------------------- config
struct Cfg {
    int Enabled;
    // 2. lethal
    int Lethal; float PlayerDamageMult, NPCDamageMult, RangedDamageMult;
    int NoPlayerRegen;
    // 3. aggression
    int Aggro; float AttackDelayScale, DecisionDelayScale;
    int TotalMaxFighters, MaxFightersPlayerInner, MaxFightersNPCInner; int NPCCombos;
    // 4. chain kills / double counters
    int NoChainKills; int DoubleCounters, DCInitialEvery, DCEvery;
    // 1. parry window
    int Parry; float ParryWindow; int ParryLogOnly;
    // 1b. no normal block
    int BlockDisable;
    // (defaults here = LoadCfg defaults, so a `Cfg c;` built elsewhere, e.g. the AC4-MAIN panel, is sane)
    float ParryMissLockout = 0.5f; float RangedWindow = 0.35f;
    // 6. per-state speeds
    int GuardBreak = 1; float GuardBreakSpeed = 1.15f; float CounterBreakSpeed = 1.15f; int UseCounterAnim = 1; int CounterAnimState = 297;
    int Finishers = 1; float FinisherSpeed = 1.15f; int FinisherSyncVictim = 1;
    // 7. guard defence
    int GuardDefense = 1; float DefenselessScale = 0.5f;
    int LateComboBlock = 1; float BlockChance = 0.75f; int BlockEarlier = 0;
    int LogStates = 1;
    // 5. slow motion
    int NoSlowMo, NoKillCam;
    // diagnostics
    int LogDamage, LogLines;
};
static volatile Cfg g_cfg;

static float IniF(const char* sec, const char* key, float def) {
    char b[64], d[64]; sprintf(d, "%g", def);
    GetPrivateProfileStringA(sec, key, d, b, sizeof b, g_ini);
    return (float)atof(b);
}
static int IniI(const char* sec, const char* key, int def) { return GetPrivateProfileIntA(sec, key, def, g_ini); }

static void LoadCfg() {
    Cfg c;
    c.Enabled = IniI("General", "Enabled", 1);
    c.LogDamage = IniI("General", "LogDamage", 1);
    c.LogLines = IniI("General", "LogLines", 400);
    c.Lethal = IniI("Lethal", "Enabled", 1);
    c.PlayerDamageMult = IniF("Lethal", "PlayerDamageMult", 3.0f);
    c.NPCDamageMult = IniF("Lethal", "NPCDamageMult", 3.0f);
    c.RangedDamageMult = IniF("Lethal", "RangedDamageMult", 2.0f);
    c.NoPlayerRegen = IniI("Lethal", "NoPlayerRegen", 1);
    c.Aggro = IniI("Aggression", "Enabled", 1);
    c.AttackDelayScale = IniF("Aggression", "AttackDelayScale", 0.4f);
    c.DecisionDelayScale = IniF("Aggression", "DecisionDelayScale", 0.5f);
    c.TotalMaxFighters = IniI("Aggression", "TotalMaxFighters", 0);
    c.MaxFightersPlayerInner = IniI("Aggression", "MaxFightersPlayerInner", 0);
    c.MaxFightersNPCInner = IniI("Aggression", "MaxFightersNPCInner", 0);
    c.NPCCombos = IniI("Aggression", "NPCCombos", -1);
    c.NoChainKills = IniI("ChainKills", "Disable", 1);
    c.DoubleCounters = IniI("DoubleCounters", "Enabled", 1);
    c.DCInitialEvery = IniI("DoubleCounters", "InitialEvery", 0);
    c.DCEvery = IniI("DoubleCounters", "Every", 0);
    c.Parry = IniI("Parry", "Enabled", 1);
    c.ParryWindow = IniF("Parry", "Window", 0.30f);
    c.ParryLogOnly = IniI("Parry", "LogOnly", 0);
    c.BlockDisable = IniI("Block", "Disable", 1);
    c.ParryMissLockout = IniF("Parry", "MissLockout", 0.5f);
    c.RangedWindow = IniF("Parry", "RangedWindow", 0.35f);
    if (c.RangedWindow < 0.05f) c.RangedWindow = 0.05f; if (c.RangedWindow > 1.0f) c.RangedWindow = 1.0f;
    c.GuardBreak = IniI("GuardBreak", "Enabled", 1);
    c.Finishers = IniI("Finishers", "Enabled", 1);
    c.FinisherSpeed = IniF("Finishers", "Speed", 1.15f);
    if (c.FinisherSpeed < 0.25f) c.FinisherSpeed = 0.25f; if (c.FinisherSpeed > 4.0f) c.FinisherSpeed = 4.0f;
    c.FinisherSyncVictim = IniI("Finishers", "SyncVictim", 1);
    c.GuardDefense = IniI("GuardDefense", "Enabled", 1);
    c.DefenselessScale = IniF("GuardDefense", "DefenselessScale", 0.5f);
    if (c.DefenselessScale < 0.0f) c.DefenselessScale = 0.0f; if (c.DefenselessScale > 4.0f) c.DefenselessScale = 4.0f;
    c.LateComboBlock = IniI("GuardDefense", "LateComboBlock", 1);
    c.BlockChance = IniF("GuardDefense", "BlockChance", 0.75f);
    if (c.BlockChance < 0.0f) c.BlockChance = 0.0f; if (c.BlockChance > 1.0f) c.BlockChance = 1.0f;
    c.BlockEarlier = IniI("GuardDefense", "BlockEarlier", 0);
    if (c.BlockEarlier < 0) c.BlockEarlier = 0; if (c.BlockEarlier > 8) c.BlockEarlier = 8;
    c.LogStates = IniI("General", "LogStates", 1);
    c.GuardBreakSpeed = IniF("GuardBreak", "Speed", 1.15f);
    if (c.GuardBreakSpeed < 0.25f) c.GuardBreakSpeed = 0.25f; if (c.GuardBreakSpeed > 4.0f) c.GuardBreakSpeed = 4.0f;
    c.UseCounterAnim = IniI("GuardBreak", "UseCounterAnim", 1);
    c.CounterAnimState = IniI("GuardBreak", "CounterAnimState", 297);
    if (c.CounterAnimState != 285 && c.CounterAnimState != 297) c.CounterAnimState = 297;
    c.CounterBreakSpeed = IniF("GuardBreak", "CounterBreakSpeed", 0.0f);   // 0 / missing = same as Speed
    if (c.CounterBreakSpeed <= 0.0f) c.CounterBreakSpeed = c.GuardBreakSpeed;
    if (c.CounterBreakSpeed < 0.25f) c.CounterBreakSpeed = 0.25f; if (c.CounterBreakSpeed > 4.0f) c.CounterBreakSpeed = 4.0f;
    c.NoSlowMo = IniI("SlowMo", "Disable", 1);
    c.NoKillCam = IniI("SlowMo", "DisableKillCam", 1);
    memcpy((void*)&g_cfg, &c, sizeof c);
    Log("ini: Enabled=%d Lethal=%d P=%.2f N=%.2f R=%.2f NoRegen=%d | Aggro=%d atk=%.2f dec=%.2f caps=%d/%d/%d combos=%d | NoChain=%d DC=%d (%d/%d) | Parry=%d win=%.2f logOnly=%d | NoBlock=%d lockout=%.2f rangedWin=%.2f | GuardBreak=%d x%.2f counterBreak x%.2f counterAnim=%d from %d Finishers=%d x%.2f sync=%d | GuardDefense=%d defenseless x%.2f lateCombo=%d chance=%.2f earlier=%d | NoSlowMo=%d NoKillCam=%d | LogDamage=%d",
        c.Enabled, c.Lethal, c.PlayerDamageMult, c.NPCDamageMult, c.RangedDamageMult, c.NoPlayerRegen,
        c.Aggro, c.AttackDelayScale, c.DecisionDelayScale, c.TotalMaxFighters, c.MaxFightersPlayerInner, c.MaxFightersNPCInner, c.NPCCombos,
        c.NoChainKills, c.DoubleCounters, c.DCInitialEvery, c.DCEvery, c.Parry, c.ParryWindow, c.ParryLogOnly, c.BlockDisable, c.ParryMissLockout, c.RangedWindow, c.GuardBreak, c.GuardBreakSpeed, c.CounterBreakSpeed, c.UseCounterAnim, c.CounterAnimState, c.Finishers, c.FinisherSpeed, c.FinisherSyncVictim, c.GuardDefense, c.DefenselessScale, c.LateComboBlock, c.BlockChance, c.BlockEarlier, c.NoSlowMo, c.NoKillCam, c.LogDamage);
}
#define ON(x) (g_cfg.Enabled && g_cfg.x)

static volatile LONG g_logBudget = 400;
#define DLOG(...) do { if (g_cfg.LogDamage && InterlockedDecrement(&g_logBudget) >= 0) Log(__VA_ARGS__); } while (0)

// ---------------------------------------------------------------- hook helpers
static bool BytesAre(uintptr_t at, const uint8_t* b, int n) {
    __try { return memcmp((void*)at, b, n) == 0; } __except (1) { return false; }
}
// Inline hook for a prologue of n relocation-free bytes (checked against `expect`). Returns trampoline.
static void* InlineHook(const char* name, uintptr_t at, const uint8_t* expect, int n, void* fn) {
    if (!BytesAre(at, expect, n)) { Log("HOOK FAIL %s @%08X: bytes differ", name, (unsigned)at); return 0; }
    uint8_t* tr = (uint8_t*)VirtualAlloc(0, 64, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    memcpy(tr, (void*)at, n);
    tr[n] = 0xE9; *(int32_t*)(tr + n + 1) = (int32_t)(at + n - (uintptr_t)(tr + n + 5));
    DWORD op; VirtualProtect((void*)at, n, PAGE_EXECUTE_READWRITE, &op);
    uint8_t* p = (uint8_t*)at;
    *(int32_t*)(p + 1) = (int32_t)((uintptr_t)fn - (at + 5)); p[0] = 0xE9;
    for (int i = 5; i < n; i++) p[i] = 0x90;
    VirtualProtect((void*)at, n, op, &op); FlushInstructionCache(GetCurrentProcess(), (void*)at, n);
    Log("hook ok %s @%08X", name, (unsigned)at);
    return tr;
}
static bool SlotHook(const char* name, uintptr_t slot, uintptr_t expect, void* fn) {
    uintptr_t cur; __try { cur = *(uintptr_t*)slot; } __except (1) { cur = 0; }
    if (cur != expect) { Log("SLOT FAIL %s @%08X: %08X != %08X", name, (unsigned)slot, (unsigned)cur, (unsigned)expect); return false; }
    DWORD op; VirtualProtect((void*)slot, 4, PAGE_READWRITE, &op);
    *(uintptr_t*)slot = (uintptr_t)fn;
    VirtualProtect((void*)slot, 4, op, &op);
    Log("slot ok %s @%08X (%08X -> %p)", name, (unsigned)slot, (unsigned)expect, fn);
    return true;
}
static void WriteCode(uintptr_t at, const uint8_t* b, int n) {
    DWORD op; VirtualProtect((void*)at, n, PAGE_EXECUTE_READWRITE, &op);
    memcpy((void*)at, b, n);
    VirtualProtect((void*)at, n, op, &op); FlushInstructionCache(GetCurrentProcess(), (void*)at, n);
}

// ---------------------------------------------------------------- 2. lethal: damage compute
// 0x173E7C0 = DamageEvent/ExplosionDamageEvent "compute" (vtable 0x26EE204 slot 0), thiscall
// (event, target, char* killed, int* newLife, bool). It takes damage from event+0x0C (DamageLife) or from
// sub_199A160 (damage lookup), then newLife = life - dmg, or newLife=-1 & killed=1 when dmg >= life.
// Scaling the damage *before* that decision keeps the game's own kill path (no zombie writes).
typedef int(__thiscall* ComputeFn)(void*, uint8_t*, uint8_t*, char*, int*, int);
typedef int(__thiscall* LookupFn)(void*, unsigned, int, int, int, int, void*);
static ComputeFn oCompute = (ComputeFn)0x173E7C0;
static LookupFn oLookup;
static volatile float g_dmgScale = 1.0f;
static volatile int g_inCompute = 0;
static volatile LONG g_nCompute = 0, g_nLookupScaled = 0;

static int ScaleDmg(int d, float m) {
    if (d <= 0 || m == 1.0f) return d;
    double r = (double)d * m + 0.5; if (r < 1) r = 1; if (r > 30000) r = 30000;
    return (int)r;
}
static void LearnKillState();
static int __fastcall hkCompute(void* self, void*, uint8_t* ev, uint8_t* target, char* killed, int* life, int flag) {
    InterlockedIncrement(&g_nCompute);
    if (!ON(Lethal) || !ev || !target) return oCompute(self, ev, target, killed, life, flag);
    int ttype = *(int*)(target + 0x9C) & 7;           // 1 = player, 2 = NPC (entity+0x9C, as read by 0x173E7C0)
    bool ranged = (ev[0x1C] & 0x20) != 0;              // DamageEvent bitfield +0x1C, IsRanged = bit5 (reflection desc +0x10 bit index 5)
    float m = (ttype == 1 ? g_cfg.PlayerDamageMult : g_cfg.NPCDamageMult) * (ranged ? g_cfg.RangedDamageMult : 1.0f);
    int* dl = (int*)(ev + 0x0C); int saved = *dl;
    *dl = ScaleDmg(saved, m);
    g_dmgScale = m; g_inCompute = 1;
    int r = oCompute(self, ev, target, killed, life, flag);
    g_inCompute = 0; *dl = saved;
    if (ttype == 2 && killed && *killed && *(int*)(ev + 0x20) == 5) LearnKillState();
    DLOG("dmg target=%s atk=%d wpn=%d kind=%d ranged=%d evDmg=%d x%.2f -> newLife=%d killed=%d",
        ttype == 1 ? "PLAYER" : ttype == 2 ? "npc" : "other", *(int*)(ev + 8), *(int*)(ev + 0x10), *(int*)(ev + 0x20),
        ranged, saved, m, life ? *life : -999, killed ? *killed : -1);
    return r;
}
static int __fastcall hkLookup(void* self, void*, unsigned a2, int a3, int a4, int a5, int a6, void* a7) {
    int r = oLookup(self, a2, a3, a4, a5, a6, a7);
    if (g_inCompute && r > 0) { int s = ScaleDmg(r, g_dmgScale); DLOG("  lookup dmg %d -> %d", r, s); r = s; InterlockedIncrement(&g_nLookupScaled); }
    return r;
}

// Player SetLife: CSrvPlayerHealth vtable 0x269BBF8 slot +0x40 = 0x115ACC0, thiscall(this, int newLife).
// Life is s16 at +0x5C, MaxLife s16 at +0x5E (CSrvHealth reflection + 0x1BFF520/0x1BFF530).
typedef int(__thiscall* SetLifeFn)(void*, int);
static SetLifeFn oPlayerSetLife = (SetLifeFn)0x115ACC0;
static volatile LONG g_nPlayerSet = 0, g_nRegenBlocked = 0;
static int __fastcall hkPlayerSetLife(void* self, void*, int nl) {
    InterlockedIncrement(&g_nPlayerSet);
    int old = *(int16_t*)((uint8_t*)self + 0x5C), mx = *(int16_t*)((uint8_t*)self + 0x5E);
    if (ON(NoPlayerRegen) && old > 0 && nl > old && nl < mx) {
        InterlockedIncrement(&g_nRegenBlocked);
        DLOG("player life %d -> %d blocked (regen), max %d", old, nl, mx);
        nl = old;
    } else if (nl != old) DLOG("player life %d -> %d (max %d)", old, nl, mx);
    return oPlayerSetLife(self, nl);
}

// ---------------------------------------------------------------- 3. aggression: attack / decision delay
// 0x15D1080 FightManager next-attack delay, thiscall(this,a,b,c) -> double (retn 0Ch)
// 0x15D1150 FightManager next-decision delay, thiscall(this) -> double (retn)
typedef double(__thiscall* Delay3Fn)(void*, int, int, int);
typedef double(__thiscall* Delay0Fn)(void*);
static Delay3Fn oAtkDelay; static Delay0Fn oDecDelay;
static volatile LONG g_nAtk = 0, g_nDec = 0;
static double __fastcall hkAtkDelay(void* self, void*, int a, int b, int c) {
    double r = oAtkDelay(self, a, b, c);
    if (InterlockedIncrement(&g_nAtk) <= 20) DLOG("attack delay %.3f (scale %.2f)", r, ON(Aggro) ? g_cfg.AttackDelayScale : 1.0f);
    if (ON(Aggro)) r *= g_cfg.AttackDelayScale;
    return r;
}
static double __fastcall hkDecDelay(void* self, void*) {
    double r = oDecDelay(self);
    if (InterlockedIncrement(&g_nDec) <= 20) DLOG("decision delay %.3f (scale %.2f)", r, ON(Aggro) ? g_cfg.DecisionDelayScale : 1.0f);
    if (ON(Aggro)) r *= g_cfg.DecisionDelayScale;
    return r;
}

// ---------------------------------------------------------------- 5. slow motion
// 0x1260540 cdecl(outHandle, entity, a3, accessor): get-or-create a per-entity sub-object chosen by `accessor`.
// accessor 0x17FCCB0 (`this+0x1D4`) is the object both slow-mo senders write their intensity into:
//   0x184D460 (counter, FightSettings+0x638 CounterSlowMotionIntensity) and 0x1805CC0 (final kill, +0x4C0).
// Passing entity=NULL takes the function's own null branch (empty handle) so no slow-mo is applied.
typedef int(__cdecl* GetModFn)(int, void*, int, int);
static GetModFn oGetMod;
static volatile LONG g_nSlowBlocked = 0;
static int __cdecl hkGetMod(int out, void* ent, int a3, int acc) {
    if (acc == 0x17FCCB0 && ON(NoSlowMo) && ent) {
        if (InterlockedIncrement(&g_nSlowBlocked) <= 30) Log("slow-mo blocked (caller %p)", _ReturnAddress());
        ent = 0;
    }
    return oGetMod(out, ent, a3, acc);
}

// ---------------------------------------------------------------- 4. chain kills (double counters kept)
// 0x1529890 = KillStreak::IsActive: `mov al,[ecx+230h]; ret` (8A 81 30 02 00 00 C3). Every streak query goes
// through it: directly from FightManager pacing (0x15D1080/0x15D1150) and via the leaf 0x15C6FF0
// (`mov ecx,[ecx+304h]; test; jz; jmp 1529890`, no frame) from:
//   0x13DBBF0 (cdecl, push ebp frame) <- 0x18057F0 double-counter check (calls at 0x18058AA, 0x18059B2),
//                                        targeting 0x1AB6F30/0x1AC2870, kill actions 0x183F8B0/0x1854DF0 ...
//   0x13F2940 (cdecl, push ebp frame) "player in streak" <- 26 sites (streak behaviour); 0x1804CA0 is the
//                                        streak-exit check (call at 0x1804CBA) used by 0x1D41D40
//   0x13F2980 start-if-inactive (call 0x13F299E), 0x13F2A20 stop-if-active (call 0x13F2A3E).
// Double counters need the streak (0x18057F0: active && streakCount % FS+0x7D6/0x7D7 == 0), so a blanket
// "never active" also kills double counters. Mode 2 keeps the real state for streak start/stop bookkeeping
// and the double-counter check only; every other query (the chain-kill behaviour) reads "not active".
// Stack at entry (reached by jmp from 0x15C6FF0): [esp]=ret into 13DBBF0/13F2940/..., [esp+4]=their saved ebp,
// [esp+8]=their caller's return address. All call sites are 5-byte E8 calls (bytes checked in IDA).
static volatile int g_streakMode = 0;   // 0 vanilla, 1 never active, 2 never active except double-counter path
static volatile LONG g_nStreakBlocked = 0, g_nStreakAllowed = 0;
static const uint8_t kStreakOrig[7] = { 0x8A, 0x81, 0x30, 0x02, 0x00, 0x00, 0xC3 };
static const uint8_t kStreakOld[7] = { 0x30, 0xC0, 0xC3, 0xCC, 0xCC, 0xCC, 0xCC };  // v1 patch, never in a fresh process
__declspec(naked) static void hkStreak() {
    __asm {
        mov al, byte ptr [ecx + 230h]
        test al, al
        jz done
        cmp g_streakMode, 0
        je done
        cmp g_streakMode, 2
        jne off
        push edx
        mov edx, [esp + 4]
        cmp edx, 013F29A3h          // 0x13F2980 start-if-inactive
        je allow
        cmp edx, 013F2A43h          // 0x13F2A20 stop-if-active
        je allow
        cmp edx, 013DBBFFh          // via 0x13DBBF0
        jne chk2
        mov edx, [esp + 12]
        cmp edx, 018058AFh          // 0x18057F0 double-counter check, 1st call
        je allow
        cmp edx, 018059B7h          // 0x18057F0 2nd call
        je allow
        jmp offp
    chk2:
        cmp edx, 013F2962h          // via 0x13F2940
        jne offp
        mov edx, [esp + 12]
        cmp edx, 01804CBFh          // 0x1804CA0 streak-exit check (lets the streak end normally)
        je allow
    offp:
        pop edx
    off:
        lock inc g_nStreakBlocked
        xor al, al
    done:
        ret
    allow:
        pop edx
        lock inc g_nStreakAllowed
        mov al, 1
        ret
    }
}
static bool g_streakHooked = false;
static void InstallStreak() {
    uintptr_t at = 0x1529890;
    if (!BytesAre(at, kStreakOrig, 7)) { Log("HOOK FAIL KillStreakIsActive @%08X: bytes differ", (unsigned)at); return; }
    uint8_t b[7] = { 0xE9, 0, 0, 0, 0, 0xCC, 0xCC };
    *(int32_t*)(b + 1) = (int32_t)((uintptr_t)hkStreak - (at + 5));
    WriteCode(at, b, 7);
    g_streakHooked = true;
    Log("hook ok KillStreakIsActive @%08X", (unsigned)at);
}
static void ApplyStreak() {
    int m = ON(NoChainKills) ? (g_cfg.DoubleCounters ? 2 : 1) : 0;
    if (m != g_streakMode) { g_streakMode = m; Log("kill-streak mode %d (%s)", m, m == 0 ? "vanilla" : m == 1 ? "chain kills + double counters off" : "chain kills off, double counters kept"); }
}

// ---------------------------------------------------------------- 1. parry window
// 0x1862530 = player defence/counter response to an incoming FightDamageEvent (a3 = [ebx+8], kept in edi).
// It sets the fight move to 8 (counter) when `counterOK` holds:
//   0x1862601: call 0x17FCAD0  (counter input timer running: D42020(this)+0xC28 flag && now < deadline)
//   && !0x1711500(...) && !event+0x147 (CanOnlyBeBlockedToStun)
// otherwise it takes the game's own non-counter branch (moves 20/16/15/18 - the same branch an
// uncounterable attack takes). The player only enters this state with the counter input running
// (0x184C9D0: v32 = 0x17FCAD0, player path returns 2 only when v32).
// We retarget the 5-byte call at 0x1862601 (E8 CA A4 F9 FF -> 0x17FCAD0) to hkCounterInput: same result, plus
// "time to impact <= Window". TimeOfImpact = FightDamageEvent+0x5C (reflection: Float TimeOfImpact @0x5C);
// 0x184AA80 uses it as seconds left (divides by the speed factor, clamps <=0 to 0.0161).
// [U] runtime-only: whether +0x5C is still fresh when the counter press is resolved. The log line
// "parry ..." prints it on every decision so the live test can tell.
typedef BOOL(__thiscall* CounterInFn)(void*);
static CounterInFn oCounterIn = (CounterInFn)0x17FCAD0;
static volatile LONG g_nParryOk = 0, g_nParryFail = 0;
static int __cdecl ParryCheck(void* self, uint8_t* evt) {
    BOOL r = oCounterIn(self);
    if (!r || !ON(Parry) || !evt) return r;
    float toi = -1.0f; __try { toi = *(float*)(evt + 0x5C); } __except (1) { return r; }
    bool in = toi <= g_cfg.ParryWindow;
    if (in) InterlockedIncrement(&g_nParryOk); else InterlockedIncrement(&g_nParryFail);
    DLOG("parry: timeToImpact=%.3f window=%.2f -> %s%s", toi, g_cfg.ParryWindow, in ? "COUNTER" : "too early, hit lands",
        g_cfg.ParryLogOnly ? " (LogOnly, not applied)" : "");
    if (g_cfg.ParryLogOnly) return r;
    return in ? r : FALSE;
}
__declspec(naked) static void hkCounterInput() {
    __asm {
        push edi            // FightDamageEvent* (edi = [ebx+8] in 0x1862530)
        push ecx            // this
        call ParryCheck
        add esp, 8
        ret
    }
}
static void InstallParry() {
    uintptr_t at = 0x1862601;
    static const uint8_t orig[5] = { 0xE8, 0xCA, 0xA4, 0xF9, 0xFF };
    if (!BytesAre(at, orig, 5)) { Log("HOOK FAIL ParryCall @%08X: bytes differ", (unsigned)at); return; }
    uint8_t b[5] = { 0xE8, 0, 0, 0, 0 };
    *(int32_t*)(b + 1) = (int32_t)((uintptr_t)hkCounterInput - (at + 5));
    WriteCode(at, b, 5);
    Log("hook ok ParryCall @%08X", (unsigned)at);
}

// ---------------------------------------------------------------- 1b. no normal block (parry only)
// 0x184C9D0 (thiscall(fightState, FightDamageEvent*), retn 4) decides whether an incoming hit sends the
// defender into the defence state: 2 = defend, 3 = not. For the player (0x169F240 != 0) it returns 2 when the
// counter input is live (D42020+0xB28 || 0x17FCAD0) and on two "last hit of the attacker's combo" paths
// (0x184CA67 / 0x184CB04). The defence state's Do (0x1867360/0x18672D0 -> 0x1862530) then picks COUNTER
// (move 8) or the block branch (moves 20/16/15/18, ResponseType 23/17/16/18 -> block states 434/436).
// Live log 04:42-04:47: 0x1862530 ran at timeToImpact 0.05..0.55 s, i.e. at the press, not at impact.
// With [Block] Disable=1 we let 0x184C9D0 return 2 for the player only when 0x1862530 would counter:
//   counter input live && !fde+0x147 (CanOnlyBeBlockedToStun) && !0x1711500(attacker, human)
//   && (Parry off || LogOnly || timeToImpact <= Window).
// Otherwise it returns 3 (no defence state -> the game's normal hit path) and an early press is consumed
// (D42020+0xC28 = 0, the flag 0x17FCAD0 tests first; 0x1862530 clears the same flag after a decision).
typedef int(__fastcall* DefEvalFn)(void*, void*, uint8_t*);
typedef uint8_t*(__thiscall* IntentFn)(void*);
typedef char(__cdecl* NoCounterFn)(uintptr_t, uintptr_t);
static DefEvalFn oDefEval;
static IntentFn oIntent = (IntentFn)0x1D42020;
static NoCounterFn oNoCounter = (NoCounterFn)0x1711500;
static volatile LONG g_nBlockDenied = 0, g_nDefAllowed = 0;
static uintptr_t HumanOf(void* fight) {   // *(*(entity+0x108)+4), entity = fight[0] (0x169F240, 0x1862554)
    __try {
        uintptr_t ent = *(uintptr_t*)fight; if (!ent) return 0;
        uintptr_t p = *(uintptr_t*)(ent + 0x108); if (!p) return 0;
        return *(uintptr_t*)(p + 4);
    } __except (1) { return 0; }
}
static bool IsPlayerHuman(uintptr_t h) {
    __try { return h && (*(uint32_t*)(h + 0x9C) & 7) == 1; } __except (1) { return false; }
}
static volatile DWORD g_lockUntil = 0;   // GetTickCount() ms; player counter presses ignored until then
static volatile LONG g_nLocked = 0;
static void ConsumePress(void* self) { __try { oIntent(self)[0xC28] = 0; } __except (1) {} }
// Guards block more (NPC side of 0x184C9D0). The game's one-on-one fighters (FightDataItem flag 0x10 =
// IsOneOnOneFighter, or FightSettings+0x7AA AllNPCsOneOnOne; tests 0x133F030 / 0x13DC1D0->0x10AE2F0) defend
// first thing, before every other gate, when the hit is not an open-defence attack (FDE+0x143) and
// FDE+0x149 StreakAttackCount >= ComboLength-1, ComboLength = thiscall 0x184B2C0(fight, FDE+0x10, 1) (`retn 8`,
// FightSettings ComboLength* bytes 0x7B7..). Ordinary guards only defend when the hit IsDeflectPossible (FDE+0x14A).
// This applies the duelist rule to every NPC hit by the player, with a chance per hit, and keeps the defenceless
// timer (fight+0xDD0) meaningful.
typedef int(__thiscall* ComboLenFn)(void*, int, char);
static ComboLenFn oComboLen = (ComboLenFn)0x184B2C0;
static volatile LONG g_nNpcBlock = 0, g_nNpcBlockRoll = 0;
static uint8_t* g_lastFde = 0; static DWORD g_lastFdeAt = 0; static int g_lastFdeRes = 3;
static uint32_t g_rng = 0x9E3779B9;
static float Rand01() { g_rng ^= g_rng << 13; g_rng ^= g_rng >> 17; g_rng ^= g_rng << 5; return (g_rng >> 8) * (1.0f / 16777216.0f); }
static int NpcLateComboBlock(void* self, uint8_t* fde) {
    if (!ON(GuardDefense) || !g_cfg.LateComboBlock || g_cfg.BlockChance <= 0) return 3;
    int streak, wtype; bool openDef, defenceless; uintptr_t attHuman = 0;
    __try {
        openDef = fde[0x143] != 0;
        streak = fde[0x149];
        wtype = *(int*)(fde + 0x10);
        defenceless = *((uint8_t*)self + 0xDD0) != 0;
        uintptr_t* h = *(uintptr_t**)(fde + 0x58);
        uintptr_t att = h ? (((int32_t)h[2] >> 31) & h[0]) : 0;
        if (att) { void* p = *(void**)(att + 0x108); if (p) attHuman = *(uintptr_t*)((uintptr_t)p + 4); }
    } __except (1) { return 3; }
    if (openDef || defenceless || !IsPlayerHuman(attHuman)) return 3;
    int len;
    __try { len = oComboLen(self, wtype, 1) - 1; } __except (1) { return 3; }
    if (len <= 0 || streak < len - g_cfg.BlockEarlier) return 3;
    // one roll per hit: the evaluator runs more than once for the same damage event
    if (fde == g_lastFde && GetTickCount() - g_lastFdeAt < 1500) return g_lastFdeRes;
    InterlockedIncrement(&g_nNpcBlockRoll);
    int res = Rand01() < g_cfg.BlockChance ? 2 : 3;
    g_lastFde = fde; g_lastFdeAt = GetTickCount(); g_lastFdeRes = res;
    if (res == 2) InterlockedIncrement(&g_nNpcBlock);
    DLOG("npc late-combo block: streak=%d comboLen=%d earlier=%d chance=%.2f -> %s", streak, len + 1, g_cfg.BlockEarlier, g_cfg.BlockChance, res == 2 ? "DEFEND" : "hit lands");
    return res;
}
static int __fastcall hkDefEval(void* self, void*, uint8_t* fde) {
    int r = oDefEval(self, 0, fde);
    if (!fde || !g_cfg.Enabled) return r;
    uintptr_t human = HumanOf(self);
    if (!IsPlayerHuman(human)) return r == 3 ? NpcLateComboBlock(self, fde) : r;
    if (r != 2) return r;
    BOOL in = oCounterIn(self);
    // anti-spam: a press during the lockout after a missed parry does nothing (the hit lands)
    if (in && ON(Parry) && g_cfg.ParryMissLockout > 0 && (int)(g_lockUntil - GetTickCount()) > 0) {
        ConsumePress(self);
        InterlockedIncrement(&g_nLocked);
        DLOG("parry locked out (%d ms left) -> hit lands", (int)(g_lockUntil - GetTickCount()));
        return 3;
    }
    if (!ON(BlockDisable)) return r;
    float toi = -1.0f; bool onlyStun = false, noCounter = false;
    __try {
        toi = *(float*)(fde + 0x5C);
        onlyStun = fde[0x147] != 0;
        uintptr_t* h = *(uintptr_t**)(fde + 0x58);
        uintptr_t att = h ? (((int32_t)h[2] >> 31) & h[0]) : 0;
        if (in && !onlyStun) noCounter = oNoCounter(att, human) != 0;
    } __except (1) { return r; }
    bool inWin = !ON(Parry) || g_cfg.ParryLogOnly || toi <= g_cfg.ParryWindow;
    if (in && !onlyStun && !noCounter && inWin) { InterlockedIncrement(&g_nDefAllowed); return r; }
    if (in) {
        ConsumePress(self);
        if (ON(Parry) && g_cfg.ParryMissLockout > 0) g_lockUntil = GetTickCount() + (DWORD)(g_cfg.ParryMissLockout * 1000.0f);
    }
    InterlockedIncrement(&g_nBlockDenied);
    DLOG("block denied: press=%d timeToImpact=%.3f window=%.2f onlyStun=%d uncounterable=%d -> hit lands%s",
        in, toi, g_cfg.ParryWindow, onlyStun, noCounter, in && ON(Parry) && g_cfg.ParryMissLockout > 0 ? " (lockout started)" : "");
    return 3;
}

// ---------------------------------------------------------------- 6. per-state playback speed (guard break, finishers)
// 0x1D5E6E0 = Ground-chart state ENTER dispatcher: thiscall(chart, u16 state), `retn 4`, 643-case switch
// (jump table 0x1D604A8, index = state-1). Handlers take the fight state from [chart+0x74] (e.g. case 191:
// `mov ecx,[ecx+74h]; call 0x182D460`). Some handlers read edi from the caller, so the hook is naked and
// leaves edi alone.
// State ids are DFS-numbered: node 173 children 178,180,183,186,190,198,204; 186's children 188/189 are
// tested in 0x1D1E0A0, so 190's subtree is 191..197. Node 190 = the player's guard break (open-defence attack):
// both its transition tests 0x1814050 / 0x18140B0 compare the player's own anim progress with
// FightSettings+0x5E8 OpenDefenseOpenWindowRatio; 0x1814050 then goes to 535 (no input test), so 535 is the
// tail of the same move. 191 enter = 0x182D460 (plays the guard-break node via 0x6625D0, distance variant).
// Counter sequence (krys's AC4-MAIN log 06:16-06:21, player): parry -> 268 -> 269 -> 280 (counter pose, enter 0x1859690)
// then one of: 282 -> 283 (enter 0x183F8B0: sends GADGET_USED "counterkill", anim from 0x1829040 = COUNTER KILL),
// 284 -> 285 (enter 0x182EE50: per-move speed 1.0 or FS+0xF4 via 0x1811BE0, partner synced with 0x1829FF0) -> 286,
// 296 -> 297 (enter 0x185A430: event 20, damage event attack type 8 on the target). 285/297 = the counter follow-ups
// that are not the kill; which one is the "counter break" is [U] - both get CounterBreakSpeed.
// Victim: 283/297 target handle at fight+0x1B8 (the GADGET_USED target), 285 partner at fight+0x7DC. Its anim is scaled
// right away and again on each of its own state enters for 3 s (its state ids are logged), then put back.
// (State 435 / 528 from the previous build never fired in the log: dropped.)
// Rate = the game's own per-move method (0x1811BE0): 0x6528B0(anim, rate,0,0,0); 0x652A40(anim,2,0,0).
// Before entering a state outside the scaled set the old rate is put back (before the new state's own setup).
typedef void*(__thiscall* AnimOfFn)(void*);
typedef float(__thiscall* GetRateFn)(void*, int, int);
typedef void(__thiscall* SetRateFn)(void*, float, int, int, int);
typedef void(__thiscall* SetModeFn)(void*, int, int, int);
static AnimOfFn oAnimOf = (AnimOfFn)0x5FC110;
static GetRateFn oGetRate = (GetRateFn)0x667540;
static SetRateFn oSetRate = (SetRateFn)0x6528B0;
static SetModeFn oSetMode = (SetModeFn)0x652A40;
static void* oEnter;
static void SetRate(void* anim, float v) { oSetRate(anim, v, 0, 0, 0); oSetMode(anim, 2, 0, 0); }
struct Scaled { void* anim; float base, set; uintptr_t victimEnt; DWORD until; };
static Scaled g_sc[8];
static volatile LONG g_nGB = 0, g_nFin = 0, g_nFinVictim = 0, g_nRestore = 0, g_nCB = 0;
static bool g_killState[700];          // finisher states learned from real kills (AC4Combat.learned.ini [KillStates]) + ExtraStates
static int StateKind(int st) {         // 1 guard break, 2 finisher, 4 counter follow-up (break) - all player only
    if ((st >= 190 && st <= 197) || st == 535) return 1;
    if (st == 283) return 2;
    if (st == 285 || st == 286 || st == 297) return 4;
    if (st > 0 && st < 700 && g_killState[st]) return 2;
    return 0;
}
static bool KillLearnable(int st) {    // fight move states only (186..457: combo / special / counter range of the jump table),
    // not plain attacks or hubs (173-185: 173 fight root, 174 ranged dagger, 180 plain attack), not chart-level nodes
    // (458+ seen in idle play), not guard break, not the counter pose chain (268-281), not 283 (already a finisher)
    if (st < 186 || st > 457) return false;
    if ((st >= 190 && st <= 197) || st == 535 || (st >= 268 && st <= 281) || st == 283) return false;
    return !g_killState[st];
}
static const char* KindName(int k) { return k == 1 ? "guard break" : k == 2 ? "finisher" : "counter break"; }
static Scaled* FindSc(void* anim) { for (int i = 0; i < 8; i++) if (g_sc[i].anim == anim) return &g_sc[i]; return 0; }
static bool AnimOfEnt(uintptr_t ent, void** anim, bool* player) {
    __try {
        if (!ent) return false;
        void* p = *(void**)(ent + 0x108); if (!p) return false;
        uintptr_t h = *(uintptr_t*)((uintptr_t)p + 4);
        *player = h && (*(uint32_t*)(h + 0x9C) & 7) == 1;
        *anim = oAnimOf(p);
        return *anim != 0;
    } __except (1) { return false; }
}
static uintptr_t EntOf(void* fight) { __try { return *(uintptr_t*)fight; } __except (1) { return 0; } }
static uintptr_t HandleEnt(void* fight, int off) {
    __try { uintptr_t* h = *(uintptr_t**)((uintptr_t)fight + off); return h ? (((int32_t)h[2] >> 31) & h[0]) : 0; }
    __except (1) { return 0; }
}
static void* FightOfChart(void* chart) { __try { return *(void**)((uintptr_t)chart + 0x74); } __except (1) { return 0; } }
// scale `anim` by sp (on top of whatever rate the state just set); victimEnt != 0 marks a victim entry
static Scaled* ScaleAnim(void* anim, float sp, uintptr_t victimEnt, float* from) {
    float cur = oGetRate(anim, 0, 0);
    Scaled* sc = FindSc(anim);
    if (!sc) { for (int i = 0; i < 8; i++) if (!g_sc[i].anim) { sc = &g_sc[i]; break; } if (!sc) return 0; sc->anim = anim; sc->base = cur; }
    else if (cur != sc->set) sc->base = cur;   // the state set its own rate: scale that one
    sc->set = sc->base * sp; sc->victimEnt = victimEnt; sc->until = victimEnt ? GetTickCount() + 3000 : 0;
    SetRate(anim, sc->set);
    *from = sc->base;
    return sc;
}
static int g_lastState = -1; static volatile DWORD g_lastStateAt = 0;
static volatile LONG g_stateBudget = 600;   // refilled on every ini save
// Player states being entered (stack: enters nest, and the victim's own enter can run inside the player's).
struct PEnter { int st; void* anim; void* fight; };
static PEnter g_pStack[16]; static int g_pDepth = 0;
// Pending paired victims: the target handle object (same kind as *(*(entity+0x108)+4)) of a scaled finisher /
// counter follow-up; the victim's own state enters within 3 s get the same rate.
struct PendingVictim { uintptr_t human; float sp; DWORD until; };
static PendingVictim g_pv[4];
static uintptr_t HumanOfEnt(uintptr_t ent) {
    __try { void* p = *(void**)(ent + 0x108); return p ? *(uintptr_t*)((uintptr_t)p + 4) : 0; } __except (1) { return 0; }
}
static float SpeedForKind(int k) {
    if (k == 1) return g_cfg.GuardBreak ? g_cfg.GuardBreakSpeed : 1.0f;
    if (k == 4) return g_cfg.GuardBreak ? g_cfg.CounterBreakSpeed : 1.0f;
    if (k == 2) return g_cfg.Finishers ? g_cfg.FinisherSpeed : 1.0f;
    return 1.0f;
}
static void __cdecl EnterBefore(void* chart, int st) {
    void* fight = FightOfChart(chart); if (!fight) return;
    void* anim; bool player;
    if (!AnimOfEnt(EntOf(fight), &anim, &player)) return;
    if (player) {
        if (g_pDepth < 16) { g_pStack[g_pDepth].st = st; g_pStack[g_pDepth].anim = anim; g_pStack[g_pDepth].fight = fight; }
        g_pDepth++;
        g_lastStateAt = GetTickCount();
        if (g_cfg.LogStates && st != g_lastState && InterlockedDecrement(&g_stateBudget) >= 0) Log("state %d (player)", st);
        g_lastState = st;
        // register the paired victim before the enter runs (the game tells the victim inside the enter)
        int k = StateKind(st);
        if (g_cfg.Enabled && (k == 2 || k == 4) && (k == 4 || g_cfg.FinisherSyncVictim)) {
            float sp = SpeedForKind(k);
            uintptr_t vh = HandleEnt(fight, st == 285 ? 0x7DC : 0x1B8);
            if (sp != 1.0f && vh && vh != HumanOfEnt(EntOf(fight))) {
                PendingVictim* pv = &g_pv[0];
                for (int i = 0; i < 4; i++) { if (g_pv[i].human == vh || (int)(GetTickCount() - g_pv[i].until) > 0) { pv = &g_pv[i]; break; } }
                pv->human = vh; pv->sp = sp; pv->until = GetTickCount() + 3000;
            }
        }
    }
    Scaled* sc = FindSc(anim); if (!sc) return;
    bool leave = sc->victimEnt ? (int)(GetTickCount() - sc->until) > 0 : (player && StateKind(st) == 0);
    if (leave) {    // leaving the scaled move: put the rate back before the new state sets up
        __try { if (oGetRate(anim, 0, 0) == sc->set) SetRate(anim, sc->base); } __except (1) {}
        sc->anim = 0; InterlockedIncrement(&g_nRestore);
    }
}
static void __cdecl EnterAfter(void* chart, int st) {
    void* fight = FightOfChart(chart); if (!fight) return;
    uintptr_t ent = EntOf(fight);
    void* anim; bool player;
    if (!AnimOfEnt(ent, &anim, &player)) return;
    if (player && g_pDepth > 0) g_pDepth--;
    if (!g_cfg.Enabled) return;
    __try {
        if (!player) {    // a paired victim of a scaled finisher / counter follow-up: same rate for 3 s
            uintptr_t h = HumanOfEnt(ent);
            for (int i = 0; i < 4; i++) {
                PendingVictim* pv = &g_pv[i];
                if (!pv->human || pv->human != h || (int)(GetTickCount() - pv->until) > 0) continue;
                float from;
                Scaled* sc = ScaleAnim(anim, pv->sp, ent, &from);
                if (sc) sc->until = pv->until;
                if (InterlockedIncrement(&g_nFinVictim) <= 40) DLOG("  victim (npc) state %d rate %.2f -> %.2f", st, from, from * pv->sp);
                return;
            }
            return;
        }
        int k = StateKind(st); if (!k) return;
        float sp = SpeedForKind(k);
        if (sp == 1.0f) return;
        float from;
        if (!ScaleAnim(anim, sp, 0, &from)) return;
        LONG n = InterlockedIncrement(k == 1 ? &g_nGB : k == 2 ? &g_nFin : &g_nCB);
        if (n <= 60) DLOG("%s (player) state %d rate %.2f -> %.2f", KindName(k), st, from, from * sp);
    } __except (1) { Log("state speed faulted (state %d)", st); }
}
__declspec(naked) static void hkEnter() {
    __asm {
        push ecx
        movzx eax, word ptr [esp + 8]
        push eax
        push ecx
        call EnterBefore
        add esp, 8
        mov ecx, [esp]
        push dword ptr [esp + 8]     // state arg for the original
        call dword ptr [oEnter]      // retn 4; edi untouched
        pop ecx
        movzx eax, word ptr [esp + 4]
        push eax
        push ecx
        call EnterAfter
        add esp, 8
        ret 4
    }
}

// ---------------------------------------------------------------- 7. guards defend more
// 0x17FD410 thiscall(fight, float seconds): fight+0xDD0 = 1 ("defenceless") and a timer at +0xDD8. While +0xDD0
// is set, 0x184C9D0's NPC branch refuses the defence state (0x184CC34 / 0x184CCBB), i.e. the NPC can't block
// or counter; 0x18134A0 clears the flag when the timer runs out. Callers: 0x1D3DC40 / 0x1D50F60 (interface
// wrappers). Scaling the duration down = guards get their guard back sooner.
typedef void(__fastcall* DefenselessFn)(void*, void*, float);   // thiscall 1 arg, retn 4
static DefenselessFn oDefenseless;
static volatile LONG g_nDefenseless = 0;
static void __fastcall hkDefenseless(void* fight, void*, float sec) {
    float s = sec;
    if (ON(GuardDefense) && !IsPlayerHuman(HumanOf(fight))) s = sec * g_cfg.DefenselessScale;
    if (InterlockedIncrement(&g_nDefenseless) <= 20) DLOG("npc defenceless %.2f s -> %.2f s", sec, s);
    oDefenseless(fight, 0, s);
}

// ---------------------------------------------------------------- 6b. normal guard break plays the counter-break anim
// State -> enter handler, read from the 0x1D5E6E0 jump table (0x1D604A8, index = state-1; `movzx eax,[ebp+8]; dec eax`):
// 189 = 0x182D370 (lead-in, 0x1811BE0), 190 = chart -> 0x1869080 (GADGET_USED "open defense"), 191 = 0x182D460 (close-in,
// 0x6625D0, align 2.0), 192 = 0x183B7A0 (GADGET_USED "Open Attack": strike from 0x1828D80, the guard is told with
// 0x181E8D0 / 0x181E7B0 (victim handle fight+0x1C8), strike played with 0x1811BE0 -> 0x6625D0, align 1.5), 193 = 0x1852C70.
// Counter follow-ups: 293 = "Counter Throw" (0x186F430), 296 = "Counter Disarm" (0x186F4C0) -> 297 = 0x185A430 (plays
// 0x6625D0 direct, victim told with 0x181E5D0), 284 -> 285 = 0x182EE50, 300 = "Counter Range" (0x186F550).
// krys's 12-14 log: counter + break defence went 296 -> 297, so 297 is "the guard break after a counter".
// The anim id the game picks in 285/297 is learned per move type (fight+0x1D8) into AC4Combat.learned.ini, and played
// instead of the 192 strike. The guard is still told the normal "open attack", so the guard-break gameplay (open window,
// damage) stays the game's own. [U] the guard's reaction is paired with the normal strike: visual sync not verified.
// (Build a629e07 swapped at 193 - one state late - so it never fired.)
typedef void(__fastcall* AnimPlayFn)(void*, void*, int, int, int, int, int);   // thiscall, `retn 14h`
static AnimPlayFn oAnimPlay;
static int g_learnedAnim[2][32];       // [0]=285, [1]=297; by move type
static char g_learnedPath[MAX_PATH];
static volatile LONG g_nAnimSwap = 0, g_nAnimNoLearn = 0, g_nKillLearned = 0;
static int MoveTypeOf(void* fight) { __try { return *(int*)((uintptr_t)fight + 0x1D8); } __except (1) { return -1; } }
static void LoadLearned() {
    strcpy_s(g_learnedPath, g_ini); char* q = strrchr(g_learnedPath, '\\'); if (q) q[1] = 0;
    strcat_s(g_learnedPath, "AC4Combat.learned.ini");
    for (int k = 0; k < 2; k++) for (int t = 0; t < 32; t++) {
        char key[16]; sprintf_s(key, "s%d_t%d", k ? 297 : 285, t);
        g_learnedAnim[k][t] = GetPrivateProfileIntA("CounterAnim", key, 0, g_learnedPath);
    }
    int n = 0; memset(g_killState, 0, sizeof g_killState);
    for (int st = 170; st < 700; st++) {
        char key[16]; sprintf_s(key, "s%d", st);
        if (GetPrivateProfileIntA("KillStates", key, 0, g_learnedPath)) { g_killState[st] = true; n++; }
    }
    char extra[256]; GetPrivateProfileStringA("Finishers", "ExtraStates", "", extra, sizeof extra, g_ini);
    if (char* sc = strchr(extra, ';')) *sc = 0;
    for (char* t = strtok(extra, " ,;"); t; t = strtok(0, " ,;")) { int st = atoi(t); if (st > 0 && st < 700) { g_killState[st] = true; n++; } }
    Log("finisher states: 283 + %d learned/extra", n);
}
// Called from the damage hook: an NPC died from kill-move damage (DamageEvent +0x20 == 5: every logged counter-kill
// death so far; plain hits that kill log 1) while the player's last entered state is recent -> that state is a finisher.
static void LearnKillState() {
    int st = g_lastState;
    if (!ON(Finishers) || GetTickCount() - g_lastStateAt > 2500 || !KillLearnable(st)) return;
    // two sightings before it counts: one kill can land while an unrelated state was entered last
    char key[16]; sprintf_s(key, "s%d", st);
    int seen = GetPrivateProfileIntA("KillCandidates", key, 0, g_learnedPath) + 1;
    char v[16]; sprintf_s(v, "%d", seen); WritePrivateProfileStringA("KillCandidates", key, v, g_learnedPath);
    if (seen < 2) { Log("finisher candidate: state %d (player state at a kill-move death, 1st time)", st); return; }
    g_killState[st] = true;
    WritePrivateProfileStringA("KillStates", key, "1", g_learnedPath);
    InterlockedIncrement(&g_nKillLearned);
    Log("finisher state learned: %d (seen at %d kill-move deaths); scaled from the next one", st, seen);
}
static void __fastcall hkAnimPlay(void* anim, void*, int id, int a3, int a4, int a5, int a6) {
    if (g_pDepth > 0 && g_pDepth <= 16) {
        PEnter* pe = &g_pStack[g_pDepth - 1];
        int st = pe->st;
        if (anim == pe->anim) {
            if (st == 285 || st == 297) {
                int k = st == 297, t = MoveTypeOf(pe->fight);
                if (t >= 0 && t < 32 && id && g_learnedAnim[k][t] != id) {
                    g_learnedAnim[k][t] = id;
                    char key[16], v[16]; sprintf_s(key, "s%d_t%d", st, t); sprintf_s(v, "%d", id);
                    WritePrivateProfileStringA("CounterAnim", key, v, g_learnedPath);
                    Log("counter-break anim learned: state %d move type %d id %d", st, t, id);
                }
            } else if (st == 192 && ON(GuardBreak) && g_cfg.UseCounterAnim) {
                int k = g_cfg.CounterAnimState == 285 ? 0 : 1, t = MoveTypeOf(pe->fight);
                int nid = 0;
                if (t >= 0 && t < 32) { nid = g_learnedAnim[k][t]; if (!nid) nid = g_learnedAnim[1 - k][t]; }
                if (nid && nid != id) {
                    if (InterlockedIncrement(&g_nAnimSwap) <= 40) DLOG("guard break anim swapped: move type %d id %d -> %d", t, id, nid);
                    id = nid;
                } else if (!nid && InterlockedIncrement(&g_nAnimNoLearn) <= 3) {
                    DLOG("guard break anim: nothing learned yet for move type %d (do one counter + break defence first)", t);
                }
            }
        }
    }
    oAnimPlay(anim, 0, id, a3, a4, a5, a6);
}

// ---------------------------------------------------------------- 1d. ranged / event counter gate
// 0x1804CD0 thiscall(fight, event) `retn 4`: returns 2 (go) when event+0x34 == 3, intent+0xB28 == 0 and the counter
// press is live (0x17FCAD0). 18 call sites, all in the event handler 0x1D42330 (e.g. 163/166/167 -> state 468). This is
// a counter path that never reaches 0x184C9D0, so the parry window there does not cover it. The press timer is the
// engine timer struct (0x408D70: start u64 +0, deadline +8, 30000 ticks/s, clock ptr +0x1C): counter press start at
// intent+0xC10, deadline +0xC18 (= press + 1.0 s, 0x17FCFB0), clock at *(intent+0xC2C). Gate: the press must be at most
// [Parry] RangedWindow s old when the event arrives, and not inside the miss lockout. [U] which threat event +0x34==3 is.
typedef int(__fastcall* EvCounterFn)(void*, void*, uint8_t*);
static EvCounterFn oEvCounter;
static volatile LONG g_nRangedOk = 0, g_nRangedDenied = 0;
static int __fastcall hkEvCounter(void* self, void*, uint8_t* ev) {
    int r = oEvCounter(self, 0, ev);
    if (r != 2 || !ON(Parry) || g_cfg.ParryLogOnly) return r;
    if (!IsPlayerHuman(HumanOf(self))) return r;
    double age = -1;
    __try {
        uint8_t* in = oIntent(self);
        unsigned long long start = *(unsigned long long*)(in + 0xC10);
        unsigned long long now = **(unsigned long long**)(in + 0xC2C);
        age = now >= start ? (double)(now - start) / 30000.0 : 0.0;
    } __except (1) { return r; }
    bool locked = g_cfg.ParryMissLockout > 0 && (int)(g_lockUntil - GetTickCount()) > 0;
    if (!locked && age <= g_cfg.RangedWindow) {
        InterlockedIncrement(&g_nRangedOk);
        DLOG("ranged counter: press age %.2f s <= %.2f -> allowed", age, g_cfg.RangedWindow);
        return r;
    }
    ConsumePress(self);
    if (!locked && g_cfg.ParryMissLockout > 0) g_lockUntil = GetTickCount() + (DWORD)(g_cfg.ParryMissLockout * 1000.0f);
    InterlockedIncrement(&g_nRangedDenied);
    DLOG("ranged counter denied: press age %.2f s window %.2f%s", age, g_cfg.RangedWindow, locked ? " (locked out)" : " (lockout started)");
    return 3;
}

static void InstallBlockAndStates() {
    static const uint8_t pDef[6] = { 0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x0C };
    static const uint8_t pEnter[7] = { 0x55, 0x8B, 0xEC, 0x0F, 0xB7, 0x45, 0x08 };
    static const uint8_t pDl[8] = { 0x55, 0x8B, 0xEC, 0xF3, 0x0F, 0x10, 0x45, 0x08 };
    oDefEval = (DefEvalFn)InlineHook("DefenceEval", 0x184C9D0, pDef, 6, (void*)hkDefEval);
    oEnter = InlineHook("StateEnter", 0x1D5E6E0, pEnter, 7, (void*)hkEnter);
    static const uint8_t pPlay[6] = { 0x55, 0x8B, 0xEC, 0x8B, 0x41, 0x08 };
    LoadLearned();
    oAnimPlay = (AnimPlayFn)InlineHook("AnimPlay", 0x6625D0, pPlay, 6, (void*)hkAnimPlay);
    static const uint8_t pEv[6] = { 0x55, 0x8B, 0xEC, 0x8B, 0x45, 0x08 };
    oEvCounter = (EvCounterFn)InlineHook("EventCounter", 0x1804CD0, pEv, 6, (void*)hkEvCounter);
    oDefenseless = (DefenselessFn)InlineHook("NpcDefenceless", 0x17FD410, pDl, 8, (void*)hkDefenseless);
}

// ---------------------------------------------------------------- FightSettings data writes
// FightSettings* = *(*(0x4DE6D48) + 0x834)  (readers 0x15C7140, 0x15D0F20, 0x15DA300, 0x15C5280, 0x15DA270 ...)
struct Field { const char* name; int off; int size; };
static const Field kF[] = {
    { "TotalMaxFightersInPlayerInnerANDOuterRing", 0x498, 4 },
    { "MaxFightersInPlayerInnerRing", 0x49C, 4 },
    { "MaxFightersInNPCsInnerRing", 0x4A0, 4 },
    { "EnableNPCCombos", 0x7E1, 1 },
    { "EnableDoubleComboKills", 0x7D3, 1 },
    { "NumKillStreaksForInitialDoubleCounter", 0x7D6, 1 },
    { "NumKillStreaksForDoubleCounter", 0x7D7, 1 },
    { "MinTargetsForKillCam", 0x7AB, 1 },
    { "DisableSpecialCameras", 0x7CA, 1 },
};
enum { F_TOT, F_PIN, F_NIN, F_COMBO, F_DC, F_DC0, F_DCN, F_KCMIN, F_SPCAM };
static const int NF = sizeof kF / sizeof kF[0];
static uint8_t* g_fs = 0; static uint32_t g_orig[NF];

static uint8_t* GetFS() {
    __try { uint8_t* g = *(uint8_t**)0x4DE6D48; if (!g) return 0; return *(uint8_t**)(g + 0x834); }
    __except (1) { return 0; }
}
static uint32_t RdF(uint8_t* fs, const Field& f) { return f.size == 4 ? *(uint32_t*)(fs + f.off) : fs[f.off]; }
static void WrF(uint8_t* fs, const Field& f, uint32_t v) { if (f.size == 4) *(uint32_t*)(fs + f.off) = v; else fs[f.off] = (uint8_t)v; }

static void ApplyFS() {
    uint8_t* fs = GetFS();
    if (!fs) return;
    __try {
        if (fs != g_fs) {
            g_fs = fs;
            for (int i = 0; i < NF; i++) g_orig[i] = RdF(fs, kF[i]);
            Log("FightSettings at %p; originals:", fs);
            for (int i = 0; i < NF; i++) Log("  +%03X %s = %u", kF[i].off, kF[i].name, g_orig[i]);
        }
        uint32_t want[NF];
        for (int i = 0; i < NF; i++) want[i] = g_orig[i];
        if (ON(Aggro)) {
            if (g_cfg.TotalMaxFighters > 0) want[0] = g_cfg.TotalMaxFighters;
            if (g_cfg.MaxFightersPlayerInner > 0) want[1] = g_cfg.MaxFightersPlayerInner;
            if (g_cfg.MaxFightersNPCInner > 0) want[2] = g_cfg.MaxFightersNPCInner;
            if (g_cfg.NPCCombos >= 0) want[3] = g_cfg.NPCCombos ? 1 : 0;
        }
        if (g_cfg.Enabled && !g_cfg.DoubleCounters) want[F_DC] = 0;
        if (g_cfg.Enabled && g_cfg.DoubleCounters) {   // 0x18057F0 divides by these: never write 0
            if (g_cfg.DCInitialEvery > 0) want[F_DC0] = g_cfg.DCInitialEvery > 255 ? 255 : g_cfg.DCInitialEvery;
            if (g_cfg.DCEvery > 0) want[F_DCN] = g_cfg.DCEvery > 255 ? 255 : g_cfg.DCEvery;
        }
        if (ON(NoKillCam)) { want[F_KCMIN] = 255; want[F_SPCAM] = 1; }
        for (int i = 0; i < NF; i++) if (RdF(fs, kF[i]) != want[i]) { WrF(fs, kF[i], want[i]); Log("  set +%03X %s = %u (orig %u)", kF[i].off, kF[i].name, want[i], g_orig[i]); }
    } __except (1) { Log("FightSettings write faulted at %p", fs); g_fs = 0; }
}

// ---------------------------------------------------------------- main thread
static FILETIME IniTime() {
    WIN32_FILE_ATTRIBUTE_DATA d; FILETIME z = { 0, 0 };
    return GetFileAttributesExA(g_ini, GetFileExInfoStandard, &d) ? d.ftLastWriteTime : z;
}
static DWORD WINAPI Main(LPVOID) {
    Log("AC4Combat start, ini %s", g_ini);
    LoadCfg(); g_logBudget = g_cfg.LogLines;
    // wait for the image to be the expected 1.08 code (prologue of 0x15D1080)
    static const uint8_t pDelay[6] = { 0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x08 };
    for (int i = 0; i < 600 && !BytesAre(0x15D1080, pDelay, 6); i++) Sleep(100);
    static const uint8_t pLookup[6] = { 0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x10 };
    static const uint8_t pGetMod[7] = { 0x55, 0x8B, 0xEC, 0x56, 0x8B, 0x75, 0x0C };
    SlotHook("DamageCompute", 0x26EE204, 0x173E7C0, (void*)hkCompute);
    oLookup = (LookupFn)InlineHook("DamageLookup", 0x199A160, pLookup, 6, (void*)hkLookup);
    SlotHook("PlayerSetLife", 0x269BC38, 0x115ACC0, (void*)hkPlayerSetLife);
    oAtkDelay = (Delay3Fn)InlineHook("AttackDelay", 0x15D1080, pDelay, 6, (void*)hkAtkDelay);
    oDecDelay = (Delay0Fn)InlineHook("DecisionDelay", 0x15D1150, pDelay, 6, (void*)hkDecDelay);
    oGetMod = (GetModFn)InlineHook("SlowMoGetMod", 0x1260540, pGetMod, 7, (void*)hkGetMod);
    InstallStreak();
    InstallParry();
    InstallBlockAndStates();
    FILETIME last = IniTime();
    DWORD lastStat = GetTickCount();
    for (;;) {
        Sleep(500);
        FILETIME t = IniTime();
        if (CompareFileTime(&t, &last)) { last = t; Sleep(100); LoadCfg(); g_logBudget = g_cfg.LogLines; g_stateBudget = 600; LoadLearned(); }
        ApplyStreak();
        ApplyFS();
        if (GetTickCount() - lastStat > 30000) {
            lastStat = GetTickCount();
            Log("stats: compute=%ld lookupScaled=%ld playerSetLife=%ld regenBlocked=%ld atkDelay=%ld decDelay=%ld slowBlocked=%ld streakBlocked=%ld streakAllowed=%ld parryOk=%ld parryFail=%ld blockDenied=%ld defAllowed=%ld lockedOut=%ld gb=%ld counterBreak=%ld fin=%ld finVictim=%ld restore=%ld defenceless=%ld npcBlock=%ld/%ld animSwap=%ld killLearned=%ld ranged=%ld/%ld",
                g_nCompute, g_nLookupScaled, g_nPlayerSet, g_nRegenBlocked, g_nAtk, g_nDec, g_nSlowBlocked,
                g_nStreakBlocked, g_nStreakAllowed, g_nParryOk, g_nParryFail, g_nBlockDenied, g_nDefAllowed, g_nLocked, g_nGB, g_nCB, g_nFin, g_nFinVictim, g_nRestore, g_nDefenseless, g_nNpcBlock, g_nNpcBlockRoll, g_nAnimSwap, g_nKillLearned, g_nRangedOk, g_nRangedDenied);
        }
    }
}

BOOL WINAPI DllMain(HINSTANCE h, DWORD r, LPVOID) {
    if (r == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(h);
        InitializeCriticalSection(&g_logCs);
        char p[MAX_PATH]; GetModuleFileNameA(h, p, MAX_PATH);
        char* s = strrchr(p, '\\'); if (s) s[1] = 0;
        sprintf(g_ini, "%sAC4Combat.ini", p);
        sprintf(g_logPath, "%sAC4Combat.log", p);
        DeleteFileA(g_logPath);
        CreateThread(0, 0, Main, 0, 0, 0);
    }
    return TRUE;
}
