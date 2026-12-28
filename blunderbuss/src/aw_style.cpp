// AC4Weapons - fight style (one sword / machete) and infinite tools. AC4BFSP.exe 1.08, VAs (imagebase 0x400000).
//
// Static facts (IDA, own IDB copy D:\AC4-WEAPONS\ida\AC4BFSP.exe.i64, 2026-12-13):
//   0x01310B30 cdecl WeaponType -> AssassinSelectedWeapon: 1 -> 2 Sword, 2 -> 4, 7/8 -> 9 DualWield, 9 -> 10 Machete.
//   0x01310AA0 cdecl AssassinSelectedWeapon -> "fight" WeaponType: 2 -> 1, 4 -> 2, 9 -> 7, 10 -> 9.
//              (the same two tables as AC Rogue's FUN_1414a6300 / FUN_1414a6270; the Rogue one-handed-sword mod that the
//              owner confirmed working remaps 7 -> 1 at Rogue's FUN_141807200 and FUN_141715160 = AC4 0x018112D0, 0x016A1000)
//   0x018588C0 player fight weapon setup (sets action 38): fight type = 0x1310AA0(0x16A11F0(Human)); if != 0 and != 11:
//              0x01D44570(fightComp, type, hand 1) draws it, then this+0x1D8 = type; 0x018112D0 stores/applies it.
//   0x01D44570 userpurge(ecx = fightComp, esi, [esp+4] type, [esp+8] hand): *fightComp = Human. Item slot of the type =
//              0x01801C50(type): 1/3/6/7 -> slot 3, 2/8 -> slot 6, 9 -> slot 7. Equips that slot's weapon in `hand`;
//              ONLY for type 7 it also equips slot 6 in hand 2 (`if (a3 == 7) vt+0x1F0(6, 2)`) = the left sword.
//              Then 0x016A1000(Human, type, 1).
//              => fight type 1: Edward's right sword (slot 3, WeaponType 7) alone, Medium (single-sword) fight data.
//              => fight type 2: his left sword (slot 6, WeaponType 8) alone, "Small" fight data (AC3 tomahawk class).
//   0x018112D0 thiscall(fightComp, type) retn 4: *fightComp = Human; stores the type at +0x1D8 then 0x18055F0 applies.
//   0x016A1000 thiscall(Human, WeaponType, bool) retn 8: selects the weapon class through 0x1310B30.
//   Human+0x10C interface vtable 0x026EB840:
//     +0x20 = 0x0169F7E0 thiscall(iface, inv, WeaponType) retn 8 -> bool: removes ONE of the ammo inventory category
//           0x014AA260(WeaponType) (25 RopeDart -> 32, 19/20/21 darts -> 34/35/36, pistols 5/14/26/30/31 -> 11 bullets,
//           15 Bow -> 31, 33 -> 77) with 0x019DB5C0(inv, cat, 1, 0, 1); true = removed.
//     +0x8C = 0x0169F9E0 thiscall(iface, WeaponType) retn 4 -> ammo count of that category (0x019DB9B0).
//   Throwing knives: NOT an ammo WeaponType; they are TOOL 7 (0x014AA130: tool 7 -> category 8), consumed by 0x013FAB80.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include "aw.h"

namespace aw {
uint32_t CachedPlayerHuman();
uint32_t PlayerHuman();
int Selected(uint32_t h);
bool SelectType(uint32_t h, int t);
bool GiveItem(uint64_t id);
bool GiveBySlot(uint32_t slot, int n);
bool GiveByCell(uint32_t slot, int n, const char* why);
bool TakeByCell(uint32_t slot, int n, const char* why);
uint64_t EquippedItemOfType(uint32_t h, int type);
uint32_t HumanSlot(uint32_t h, int type);
void MacheteLook(bool on);
void MacheteLookNow();
void MachetePreload();
uint32_t MacheteLookEntity();

namespace {
template <class T> bool Rd(uintptr_t a, T& out) {
    if (a < 0x10000) return false;
    __try { out = *(const T*)a; return true; } __except (1) { return false; }
}
template <class T> T RdOr(uintptr_t a, T d) { T v; return Rd(a, v) ? v : d; }

bool BytesAre(uintptr_t at, const uint8_t* b, int n) { __try { return memcmp((void*)at, b, n) == 0; } __except (1) { return false; } }
void* Hook(const char* name, uintptr_t at, const uint8_t* expect, int n, void* fn) {
    if (!BytesAre(at, expect, n)) { Log("style: hook %s @%08X NOT placed (bytes differ)", name, (unsigned)at); return nullptr; }
    uint8_t* tr = (uint8_t*)VirtualAlloc(0, 64, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    memcpy(tr, (void*)at, n);
    tr[n] = 0xE9; *(int32_t*)(tr + n + 1) = (int32_t)(at + n - (uintptr_t)(tr + n + 5));
    DWORD op; VirtualProtect((void*)at, n, PAGE_EXECUTE_READWRITE, &op);
    uint8_t* p = (uint8_t*)at;
    *(int32_t*)(p + 1) = (int32_t)((uintptr_t)fn - (at + 5)); p[0] = 0xE9;
    for (int i = 5; i < n; i++) p[i] = 0x90;
    VirtualProtect((void*)at, n, op, &op); FlushInstructionCache(GetCurrentProcess(), (void*)at, n);
    Log("style: hook ok %s @%08X", name, (unsigned)at);
    return tr;
}

// ---------------------------------------------------------------- fight style
volatile LONG g_style = 0;          // 0 game default (dual), 1 one sword (fight type 1), 2 machete style (fight type 2)
volatile LONG g_remaps[3] = {};     // select / draw / fight-type store
int g_styleType[3] = {0, 1, 2};
int g_styleType2Ini = 2;
int g_hideLook = 1;

int g_macheteFt = 2;   // the real machete (WeaponType 9) fights with this fight type (owner: type 9's Aveline set freezes Edward)
volatile LONG g_mfLogs = 0;
inline int Remap(uint32_t human, int type, int which) {
    if (which == 2 && type == 9 && g_macheteFt && human && human == CachedPlayerHuman()) {
        if (InterlockedIncrement(&g_mfLogs) <= 20) Log("machete: fight-type 9 -> %d (store)", g_macheteFt);
        return g_macheteFt;
    }
    const LONG s = g_style;
    if (!s || (type != 7 && type != 8) || !human || human != CachedPlayerHuman()) return type;
    const LONG k = InterlockedIncrement(&g_remaps[which]);
    const int to = g_styleType[s];
    if (k <= 6 || (k % 200) == 0) Log("style %ld: %s type %d -> %d (#%ld)", s, which == 0 ? "select" : which == 1 ? "draw" : "fight-type", type, to, k);
    return to;
}

typedef int(__fastcall* SelectFn)(uint32_t, void*, int, int);
SelectFn oSelect = nullptr;
int __fastcall HkSelect(uint32_t human, void* edx, int type, int force) { return oSelect(human, edx, Remap(human, type, 0), force); }

typedef int(__fastcall* FightTypeFn)(uint32_t, void*, int);
FightTypeFn oFightType = nullptr;
int __fastcall HkFightType(uint32_t comp, void* edx, int type) { return oFightType(comp, edx, Remap(RdOr<uint32_t>(comp, 0), type, 2)); }

void* g_drawTramp = nullptr;
volatile LONG g_drawLogs = 0, g_ftLogs = 0;
int __cdecl DrawRemap(uint32_t comp, int type, int hand) {
    const uint32_t h = RdOr<uint32_t>(comp, 0);
    const int to = Remap(h, type, 1);
    if (h && h == CachedPlayerHuman() && InterlockedIncrement(&g_drawLogs) <= 60)
        Log("draw: player type %d -> %d, hand %d (style %ld)", type, to, hand, g_style);
    return to;
}
// 0x01D44570 thiscall(X, type, hand) retn 8 (esi is saved/restored inside, not an argument): a naked shim keeps every
// register, rewrites only the stacked type.
__declspec(naked) void HkDraw() {
    __asm {
        push eax
        push ecx
        push edx
        mov eax, [esp + 20]     // hand (return address at +12, type at +16)
        push eax
        mov eax, [esp + 20]     // type (one more push)
        push eax
        push ecx
        call DrawRemap
        add esp, 12
        mov [esp + 16], eax
        pop edx
        pop ecx
        pop eax
        jmp dword ptr [g_drawTramp]
    }
}

// ---------------------------------------------------------------- draw now
// [V] 0x01D54FD0 thiscall(action) -> X: v1 = action+0xC (0xA80 container, ctor 0x1D22EC0); if !v1[3] 0x1D49ED0(v1, 0)
//     (allocates 0x1E00, 0x1D47180 copies X[0..2] from the container's context = Human first); returns v1[3]. 24 bytes,
//     called by 60+ action methods. Replaced whole by HkGetX (same logic) to remember the player's X.
// [V] 0x01D44570 draw: thiscall(X, type, hand) retn 8; self-guarded (returns if `hand` holds anything or the type's slot
//     0x1801C50(type) is empty); equips slot -> hand via iface vt+0x1F0, type 7 also slot 6 -> hand 2; then 0x16A1000.
// [V] 0x01D447A0 sheathe: thiscall(X, force, hand) retn 8: if !iface vt+0x2B4 (byte +0xE8): 0x1D334A0(X),
//     iface vt+0x1D4(hand, 1, 1), 0x1D416A0(X, 0), 0x16A1000(Human, 0, force) (selects type 0 -> re-select after).
//     Game use: 0x1073E90 calls it as (0, 1).
// [V] iface vt+0x170 = 0x0169A530 (index) -> 0x1433390 pure getter of the handle in slot/hand `index` (hands are 1, 2).
volatile uint32_t g_x = 0; volatile DWORD g_xAt = 0; volatile LONG g_xCaps = 0;
uint32_t __fastcall GetXImpl(uint32_t self) {
    const uint32_t v1 = *(uint32_t*)(self + 0xC);
    if (!*(uint32_t*)(v1 + 0xC)) ((uint32_t(__fastcall*)(uint32_t, void*, int))0x01D49ED0)(v1, nullptr, 0);
    const uint32_t x = *(uint32_t*)(v1 + 0xC);
    const uint32_t ph = CachedPlayerHuman();
    if (x && ph && *(uint32_t*)x == ph) {
        if (x != g_x && InterlockedIncrement(&g_xCaps) <= 10) Log("draw: weapon context X %08X for player Human %08X", x, ph);
        g_x = x; g_xAt = GetTickCount();
    }
    return x;
}
__declspec(naked) void HkGetX() {
    __asm {
        push ecx
        push edx
        call GetXImpl           // fastcall: ecx = action
        pop edx
        pop ecx
        ret
    }
}
bool HandHas(uint32_t h, int idx) {
    __try {
        const uint32_t iface = h + 0x10C;
        int** r = ((int**(__fastcall*)(uint32_t, void*, int))(*(uint32_t*)(*(uint32_t*)iface + 0x170)))(iface, nullptr, idx);
        const int* p = *r;
        return (p[0] & (p[2] >> 31)) != 0;
    } __except (1) { return false; }
}
uint32_t HandObj(uint32_t h, int idx) {
    __try {
        const uint32_t iface = h + 0x10C;
        int** r = ((int**(__fastcall*)(uint32_t, void*, int))(*(uint32_t*)(*(uint32_t*)iface + 0x170)))(iface, nullptr, idx);
        const int* p = *r;
        return (uint32_t)(p[0] & (p[2] >> 31));
    } __except (1) { return 0; }
}
uint32_t FreshX(uint32_t h) {
    const uint32_t x = g_x;
    if (!x || GetTickCount() - g_xAt > 3000 || RdOr<uint32_t>(x, 0) != h) return 0;
    return x;
}
bool CallDraw(uint32_t x, int type, int hand) {
    __try { ((void(__fastcall*)(uint32_t, void*, int, int))0x01D44570)(x, nullptr, type, hand); return true; } __except (1) { return false; }
}
bool CallSheathe(uint32_t x, int hand) {
    __try { ((int(__fastcall*)(uint32_t, void*, int, int))0x01D447A0)(x, nullptr, 0, hand); return true; } __except (1) { return false; }
}
int g_drawNow = 0;
int g_items = 1, g_oneAuto = 0, g_removeMachete = 0; uint64_t g_macheteItem = 0, g_onePri = 0, g_oneSec = 0, g_ropeWeapon = 0, g_ropePouch = 0, g_ropeAmmo = 0;
// [V IDA] the game's unlock ActionSetInventoryItemSettingsAvailable apply sub_10A84C0: entry = sub_116CB60 thiscall(PPM+0x214,
// HC* settings) (find or create; a new entry gets +0x10 New = 1, +0x11 Available = 1), then writes +0x11 Available.
// Hypothesis [U] (hand-test-5: all adds accepted, only the machete shows): shop weapons have an entry with Available 0.
void MakeAvailable(uint32_t slot, const char* nm) {
    const uint32_t ppm = RdOr<uint32_t>(0x04DEEDDC, 0);
    if (!ppm || !slot) return;
    uint32_t e = 0;
    __try { e = ((uint32_t(__fastcall*)(uint32_t, void*, uint32_t*))0x0116CB60)(ppm + 0x214, nullptr, (uint32_t*)slot); } __except (1) { e = 0; }
    if (!e) { Log("items: %s progression entry EXCEPTION/none", nm); return; }
    const uint8_t nw = RdOr<uint8_t>(e + 0x10, 0xFF), av = RdOr<uint8_t>(e + 0x11, 0xFF);
    __try { *(uint8_t*)(e + 0x11) = 1; if (!av) *(uint8_t*)(e + 0x10) = 1; } __except (1) {}
    Log("items: %s progression entry %08X New %d Available %d -> Available 1", nm, e, nw, av);
}
volatile LONG g_autoStyle = 0;   // 1 = style set because the one-sword pair is equipped
struct Pending { int style = -1; DWORD at = 0; bool seen = false; } g_pend;

// [V IDA] 0x018588C0 fight setup: after the draw, `mov [esi+1D8h], edi` (0x01858953, 6 bytes) stores the fight type
// directly (not through 0x18112D0); then `cmp byte [esi+1DEh],0` at 0x01858959. eax/ecx/edx are dead there (0x1858983
// reloads ecx, edx is loaded before use, the next call writes eax). The stub stores the remapped type.
int __cdecl SetupFt(uint32_t fight, int type) {
    if (type == 9 && g_macheteFt && RdOr<uint32_t>(fight, 0) == CachedPlayerHuman()) {
        if (InterlockedIncrement(&g_mfLogs) <= 20) Log("machete: fight setup type 9 -> %d (machete stays in hand)", g_macheteFt);
        return g_macheteFt;
    }
    return type;
}
__declspec(naked) void HkSetupStore() {
    __asm {
        push edi
        push esi
        call SetupFt
        add esp, 8
        mov [esi + 0x1D8], eax
        mov eax, 0x01858959
        jmp eax
    }
}

// ---------------------------------------------------------------- rechargeable capacity (rope darts)
// [V IDA] InventoryRechargeableContainer (vt 0x0269E140, size 0x28): +4 type id, +8 level, +0xC count. Every add/set caps
// the count at 0x014E4E90 thiscall(container) = ESS+0x60 level table[type][level] + upgrade bonus (0x105A580 + 0x1065CE0):
// merge 0x11A1FC0, add 0x11A1F20, set 0x11A1ED0. Max 0 = every add lands as 0 (main-test-1: rope darts "added" x3,
// tool 4 count stays 0). Hook: a rechargeable container whose max is 0 gets [Tools] RechargeMin instead.
int g_rechargeMin = 0;
typedef int(__fastcall* CapFn)(uint32_t, void*);
CapFn oCap = nullptr;
// containers of the kept-full type (rope darts = 0x20 = category of tool 4, 0x14AA130(4)) seen through the cap call
uint32_t g_keepType = 0x20; volatile uint32_t g_keepC[8] = {}; volatile LONG g_keepN = 0;
void NoteKeep(uint32_t c) {
    for (LONG i = 0; i < g_keepN && i < 8; ++i) if (g_keepC[i] == c) return;
    const LONG i = InterlockedIncrement(&g_keepN) - 1;
    if (i < 8) { g_keepC[i] = c; Log("tools: keep-full container #%ld %08X (type %X, level %u, count %u)", i, c, g_keepType, RdOr<uint32_t>(c + 8, 0), RdOr<uint32_t>(c + 0xC, 0)); }
}
// game thread, every second: [V IDA] 0x011A1ED0 thiscall(container, n) = the container's own set-count (caps at 0x14E4E90)
void TickKeepFull() {
    if (!g_keepType) return;
    static DWORD s_at = 0; const DWORD now = GetTickCount(); if (now - s_at < 1000) return; s_at = now;
    for (LONG i = 0; i < g_keepN && i < 8; ++i) {
        const uint32_t c = g_keepC[i];
        if (!c || RdOr<uint32_t>(c, 0) != 0x0269E140 || RdOr<uint32_t>(c + 4, 0) != g_keepType) continue;
        const uint32_t before = RdOr<uint32_t>(c + 0xC, 0);
        uint32_t mx = 0; __try { mx = (uint32_t)((int(__fastcall*)(uint32_t, void*))0x014E4E90)(c, nullptr); } __except (1) { continue; }
        if (before >= mx) continue;
        __try { ((uint32_t(__fastcall*)(uint32_t, void*, uint32_t))0x011A1ED0)(c, nullptr, mx); } __except (1) {}
        static LONG n = 0;
        if (++n <= 30 || (n % 100) == 0) Log("tools: keep-full %08X count %u -> %u (max %u) (#%ld)", c, before, RdOr<uint32_t>(c + 0xC, 0), mx, n);
    }
}
int __fastcall HkCap(uint32_t c, void* edx) {
    const int r = oCap(c, edx);
    if (g_keepType && RdOr<uint32_t>(c, 0) == 0x0269E140 && RdOr<uint32_t>(c + 4, 0) == g_keepType) NoteKeep(c);
    if (r > 0 || g_rechargeMin <= 0 || RdOr<uint32_t>(c, 0) != 0x0269E140) return r;
    static uint32_t s_seen[16] = {}; static int s_n = 0;
    const uint32_t type = RdOr<uint32_t>(c + 4, 0);
    bool seen = false; for (int i = 0; i < s_n; ++i) if (s_seen[i] == type) seen = true;
    if (!seen && s_n < 16) { s_seen[s_n++] = type; Log("tools: rechargeable container %08X type %08X level %u count %u max 0 -> %d", c, type, RdOr<uint32_t>(c + 8, 0), RdOr<uint32_t>(c + 0xC, 0), g_rechargeMin); }
    return g_rechargeMin;
}

// ---------------------------------------------------------------- infinite tools
constexpr uintptr_t kIfaceVt = 0x026EB840;
constexpr uintptr_t kConsumeSlot = kIfaceVt + 0x20;   // 0x0169F7E0
constexpr uintptr_t kCountSlot = kIfaceVt + 0x8C;     // 0x0169F9E0
bool g_inf[40] = {};
volatile LONG g_consumeCalls = 0, g_consumeSkipped = 0;
typedef bool(__fastcall* ConsumeFn)(uint32_t, void*, int, int);
ConsumeFn oConsume = nullptr;
bool __fastcall HkConsume(uint32_t iface, void* edx, int inv, int type) {
    const uint32_t human = iface - 0x10C;
    const bool player = human == CachedPlayerHuman();
    if (player && type >= 0 && type < 40 && g_inf[type]) {
        const LONG k = InterlockedIncrement(&g_consumeSkipped);
        if (k <= 20 || (k % 50) == 0) Log("tools: consume WeaponType %d skipped (infinite) #%ld", type, k);
        return true;
    }
    const bool r = oConsume(iface, edx, inv, type);
    const LONG k = InterlockedIncrement(&g_consumeCalls);
    if (player && (k <= 20 || (k % 50) == 0)) Log("tools: consume WeaponType %d -> %d (not infinite) #%ld", type, r, k);
    return r;
}
int AmmoCount(uint32_t human, int type) {
    __try {
        const uint32_t iface = human + 0x10C;
        return ((int(__fastcall*)(uint32_t, void*, int))(*(uint32_t*)(*(uint32_t*)iface + 0x8C)))(iface, nullptr, type);
    } __except (1) { return -999; }
}

// Tool count by TOOL id (0x1310BF0 enum: 4 RopeDart, 7 Throwing Knife, 5 Smoke, 16-18 darts): iface vt+0x90 = 0x0169F960,
// category 0x014AA130(tool) (4 -> 32, 7 -> 8, 5 -> 5, 16-18 -> 34-36).
int ToolCount(uint32_t human, int tool) {
    __try {
        const uint32_t iface = human + 0x10C;
        return ((int(__fastcall*)(uint32_t, void*, int))(*(uint32_t*)(*(uint32_t*)iface + 0x90)))(iface, nullptr, tool);
    } __except (1) { return -999; }
}
// Tool consume [V] 0x013FAB80 thiscall(this, tool, bool deselectWhenEmpty, count) retn 0Ch (vtable slot 0x02953C3C): for tools
// 1,4,5,6,8-11,13,15-18 removes `count` of category 0x14AA130(tool) (0x19DB5C0); for 7 (Throwing Knife) also removes the
// item in the ESS field +0x84 (0x19DB520). Infinite = return 0 for the chosen tools without removing anything.
bool g_infTool[24] = {};
volatile LONG g_toolCalls = 0, g_toolSkipped = 0;
volatile uint32_t g_toolOwner = 0;
typedef int(__fastcall* ToolUseFn)(uint32_t, void*, int, int, int);
ToolUseFn oToolUse = nullptr;
int __fastcall HkToolUse(uint32_t self, void* edx, int tool, int deselect, int count) {
    const uint32_t owner = RdOr<uint32_t>(self + 0xC, 0);
    g_toolOwner = owner;
    if (tool >= 0 && tool < 24 && g_infTool[tool]) {
        const LONG k = InterlockedIncrement(&g_toolSkipped);
        if (k <= 30 || (k % 50) == 0) Log("tools: use tool %d x%d skipped (infinite), owner %08X #%ld", tool, count, owner, k);
        return 0;
    }
    const LONG k = InterlockedIncrement(&g_toolCalls);
    if (k <= 30 || (k % 50) == 0) Log("tools: use tool %d x%d (not infinite), owner %08X #%ld", tool, count, owner, k);
    return oToolUse(self, edx, tool, deselect, count);
}

// Give when none: knife item slot = ESS +0x84 (what 0x13FAB80 removes); other tools: their entry in the ESS
// InventoryItemList (+0x40 array of Handle<InventoryItemSettings>, u16 count +0x46) by item id.
constexpr uintptr_t kEssGlobal = 0x04E3C820;
uint32_t EssSlotOf(uint64_t item) {
    const uint32_t ess = RdOr<uint32_t>(kEssGlobal, 0);
    if (!ess || RdOr<uint32_t>(ess, 0) != 0x02729190) return 0;
    const uint32_t arr = RdOr<uint32_t>(ess + 0x40, 0); const uint16_t n = RdOr<uint16_t>(ess + 0x46, 0);
    for (uint16_t i = 0; arr && i < n && i < 8000; ++i) {
        const uint32_t hc = RdOr<uint32_t>(arr + 4u * i, 0);
        if (hc && (((uint64_t)RdOr<uint32_t>(hc + 0x10, 0) << 32) | RdOr<uint32_t>(hc + 0xC, 0)) == item) return arr + 4u * i;
    }
    return 0;
}
// ---------------------------------------------------------------- menu name of the one-sword pair
// [V IDA] 0x006B1270 thiscall(LocMgr, int lineId, wstring* out, flag) retn 0Ch: the game's own text lookup; its special
// cases write `out` with 0x00406A40 thiscall(wstring*, const wchar_t*) (frees the old buffer with the engine allocator,
// allocates + copies; e.g. 0x6B1339: mov ecx,[ebp+0Ch]; push str; call 0x406A40). We do the same after the original.
// InventoryItemSettings (vt 0x02710484) +0x28 ItemName UIString, +0 OasisLineID (hotswap RE-NOTES).
volatile LONG g_nameIds[2] = {0, 0};
wchar_t g_oneName[64] = L"";
typedef char(__fastcall* LocFn)(uint32_t, void*, int, void*, int);
LocFn oLoc = nullptr;
volatile LONG g_locHits = 0;
char __fastcall HkLoc(uint32_t self, void* edx, int id, void* out, int flag) {
    const char r = oLoc(self, edx, id, out, flag);
    if (id && out && (id == g_nameIds[0] || id == g_nameIds[1]) && g_oneName[0]) {
        __try { ((void(__fastcall*)(void*, void*, const wchar_t*))0x00406A40)(out, nullptr, g_oneName); } __except (1) {}
        if (InterlockedIncrement(&g_locHits) <= 5) Log("items: menu name of line %d -> \"%ls\"", id, g_oneName);
    }
    return r;
}
uint32_t SettingsObjOf(uint64_t id) {
    const uint32_t slot = EssSlotOf(id); if (!slot) return 0;
    const uint32_t hc = RdOr<uint32_t>(slot, 0); if (!hc) return 0;
    const uint32_t o = RdOr<uint32_t>(hc, 0); const int32_t f = RdOr<int32_t>(hc + 8, 0);
    return o & (uint32_t)(f >> 31);
}
void ReadOneSwordNames() {
    for (int k = 0; k < 2; ++k) {
        const uint64_t id = k ? g_oneSec : g_onePri;
        const uint32_t o = id ? SettingsObjOf(id) : 0;
        if (!o || RdOr<uint32_t>(o, 0) != 0x02710484) { Log("items: one-sword %s settings %08X not an InventoryItemSettings - no rename", k ? "secondary" : "primary", o); continue; }
        g_nameIds[k] = (LONG)RdOr<uint32_t>(o + 0x28, 0);
        Log("items: one-sword %s name line %ld -> shown as \"%ls\"", k ? "secondary" : "primary", g_nameIds[k], g_oneName);
    }
}
struct TopUp { int tool; uint64_t item; bool essKnife; int hi = -1; DWORD at = 0; int grants = 0; } g_top[4];
int g_nTop = 0, g_topUp = 1, g_grantIfNone = 0, g_grantCount = 3, g_settleMs = 20000;
bool g_hooksDone = false;
}  // namespace

void StyleInit() {
    g_styleType[1] = IniI("OneSword", "FightType", 1);
    g_styleType[2] = g_styleType2Ini = IniI("Machete", "FightType", 2);
    g_hideLook = IniI("Machete", "Look", 1);
    if (IniI("Tools", "InfiniteRopeDarts", 1)) g_inf[25] = true;
    if (IniI("Tools", "InfiniteBlowpipeDarts", 0)) g_inf[19] = g_inf[20] = g_inf[21] = true;
    if (IniI("Tools", "InfiniteBullets", 0)) g_inf[5] = g_inf[14] = g_inf[26] = g_inf[30] = g_inf[31] = g_inf[33] = true;
    g_topUp = IniI("Tools", "TopUp", 1);
    g_grantIfNone = IniI("Tools", "GrantIfNone", 1);
    g_grantCount = IniI("Tools", "GrantCount", 3);
    g_settleMs = IniI("Tools", "SettleMs", 20000);
    g_drawNow = IniI("OneSword", "DrawNow", 0);
    g_items = IniI("Items", "Enabled", 1);
    g_macheteItem = IniU64("Items", "Machete", 0x76816FFF9ull);              // SW_Machete (WeaponType 9)
    g_onePri = IniU64("Items", "OneSwordPrimary", 0x7815404F7ull);          // ACGA_MW_Officer_Smallswords_Primary
    g_oneSec = IniU64("Items", "OneSwordSecondary", 0x781540F19ull);        // ACGA_MW_Officer_Smallswords_Secondary
    { char b[64] = {}; GetPrivateProfileStringA("Items", "OneSwordName", "", b, sizeof b, g_ini);
      char* sc = strchr(b, ';'); if (sc) *sc = 0; for (int n = (int)strlen(b); n > 0 && b[n - 1] == ' '; --n) b[n - 1] = 0;
      MultiByteToWideChar(CP_UTF8, 0, b, -1, g_oneName, 64); }
    g_oneAuto = IniI("Items", "OneSwordAuto", 0);
    g_macheteFt = IniI("Machete", "RealFightType", 2);
    g_rechargeMin = IniI("Tools", "RechargeMin", 5);
    g_keepType = (uint32_t)IniI("Tools", "KeepFullType", 0x20);   // rechargeable container type kept full (0x20 rope darts; 0 = off)   // capacity for rechargeable tools (rope darts) whose max is 0
    g_removeMachete = IniI("Items", "RemoveMachete", 0);   // real machete fights as this type; 0 = game default (9)
    g_ropeWeapon = IniU64("Items", "RopeDartWeapon", 0x10DA4FB8Eull);       // ACGA_WR_Player-RopeDart
    g_ropePouch = IniU64("Items", "RopeDartPouch", 0x9428E04C9ull);         // ACGA_Upgrade_RopeDart_Pouch_1
    g_ropeAmmo = IniU64("Tools", "RopeDartItem", 0x329B20B6Aull);           // ACGA_Rechargeable_Rope_Darts
    if (g_inf[25]) { g_infTool[4] = true; g_top[g_nTop++] = TopUp{4, IniU64("Tools", "RopeDartItem", 0x329B20B6Aull), false}; }   // ACGA_Rechargeable_Rope_Darts
    if (IniI("Tools", "InfiniteKnives", 1)) { g_infTool[7] = true; g_top[g_nTop++] = TopUp{7, 0, true}; }
    if (g_inf[19]) g_infTool[16] = g_infTool[17] = g_infTool[18] = true;
    if (IniI("Tools", "InfiniteSmokeBombs", 0)) g_infTool[5] = true;
    Log("style: one-sword fight type %d, machete fight type %d (look %d) | infinite rope darts %d, blowpipe darts %d, bullets %d | topup %d grantIfNone %d x%d",
        g_styleType[1], g_styleType[2], g_hideLook, g_inf[25], g_inf[19], g_inf[14], g_topUp, g_grantIfNone, g_grantCount);
}

bool StyleHooks() {
    if (g_hooksDone) return true;
    static const uint8_t pSel[9] = {0x55, 0x8B, 0xEC, 0x8B, 0x81, 0x08, 0x01, 0x00, 0x00};
    static const uint8_t pFt[6] = {0x55, 0x8B, 0xEC, 0x8B, 0x45, 0x08};
    static const uint8_t pDraw[6] = {0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x08};
    if (!BytesAre(0x016A1000, pSel, 9) || !BytesAre(0x018112D0, pFt, 6) || !BytesAre(0x01D44570, pDraw, 6)) return false;
    if (IniI("OneSword", "Enabled", 1) || IniI("Machete", "Enabled", 1)) {
        oSelect = (SelectFn)Hook("Select 16A1000", 0x016A1000, pSel, 9, (void*)HkSelect);
        oFightType = (FightTypeFn)Hook("FightType 18112D0", 0x018112D0, pFt, 6, (void*)HkFightType);
        g_drawTramp = Hook("Draw 1D44570", 0x01D44570, pDraw, 6, (void*)HkDraw);
        static const uint8_t pGx[8] = {0x56, 0x8B, 0x71, 0x0C, 0x83, 0x7E, 0x0C, 0x00};
        if (g_drawNow && BytesAre(0x01D54FD0, pGx, 8)) {
            DWORD op; VirtualProtect((void*)0x01D54FD0, 8, PAGE_EXECUTE_READWRITE, &op);
            uint8_t* q = (uint8_t*)0x01D54FD0; *(int32_t*)(q + 1) = (int32_t)((uintptr_t)&HkGetX - (0x01D54FD0 + 5)); q[0] = 0xE9;
            VirtualProtect((void*)0x01D54FD0, 8, op, &op); FlushInstructionCache(GetCurrentProcess(), (void*)0x01D54FD0, 8);
            Log("style: hook ok GetX 1D54FD0 (draw now on)");
        } else if (g_drawNow) { g_drawNow = 0; Log("style: GetX 1D54FD0 bytes differ - draw now OFF"); }
    }
    bool anyInf = false; for (bool b : g_inf) anyInf |= b;
    if (anyInf && RdOr<uint32_t>(kConsumeSlot, 0) == 0x0169F7E0) {
        oConsume = (ConsumeFn)0x0169F7E0;
        DWORD op; VirtualProtect((void*)kConsumeSlot, 4, PAGE_READWRITE, &op);
        *(uint32_t*)kConsumeSlot = (uint32_t)(uintptr_t)&HkConsume;
        VirtualProtect((void*)kConsumeSlot, 4, op, &op);
        Log("style: Human iface vt+0x20 (ammo consume 0x0169F7E0) -> infinite filter");
    } else if (anyInf) Log("style: ammo consume slot holds %08X, not 0x0169F7E0 - infinite tools OFF", RdOr<uint32_t>(kConsumeSlot, 0));
    static const uint8_t pTool[6] = {0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x08};
    bool anyTool = false; for (bool b : g_infTool) anyTool |= b;
    static const uint8_t pCap[7] = {0x53, 0x8B, 0x1D, 0x20, 0xC8, 0xE3, 0x04};
    if (g_rechargeMin > 0 || g_keepType) oCap = (CapFn)Hook("Cap 14E4E90", 0x014E4E90, pCap, 7, (void*)HkCap);
    static const uint8_t pStore[6] = {0x89, 0xBE, 0xD8, 0x01, 0x00, 0x00};
    if (g_macheteFt) {
        if (BytesAre(0x01858953, pStore, 6)) {
            DWORD op; VirtualProtect((void*)0x01858953, 6, PAGE_EXECUTE_READWRITE, &op);
            uint8_t* q = (uint8_t*)0x01858953; *(int32_t*)(q + 1) = (int32_t)((uintptr_t)&HkSetupStore - (0x01858953 + 5)); q[0] = 0xE9; q[5] = 0x90;
            VirtualProtect((void*)0x01858953, 6, op, &op); FlushInstructionCache(GetCurrentProcess(), (void*)0x01858953, 6);
            Log("style: hook ok SetupStore 1858953 (real machete fights as type %d)", g_macheteFt);
        } else Log("style: SetupStore 1858953 bytes differ - machete remap only through 18112D0");
    }
    static const uint8_t pLoc[6] = {0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x14};
    if (g_items && g_oneName[0] && g_onePri) oLoc = (LocFn)Hook("Loc 6B1270", 0x006B1270, pLoc, 6, (void*)HkLoc);
    if (anyTool) oToolUse = (ToolUseFn)Hook("ToolUse 13FAB80", 0x013FAB80, pTool, 6, (void*)HkToolUse);
    g_hooksDone = true;
    return true;
}

// game thread
void DrawNow(uint32_t h, int s) {
    const uint32_t x = FreshX(h);
    const bool h1 = HandHas(h, 1), h2 = HandHas(h, 2);
    if (!x) { Log("draw now: no weapon context yet (hands %d/%d) - the style applies at the next fight draw", h1, h2); return; }
    if (h1) CallSheathe(x, 1);
    if (h2) CallSheathe(x, 2);
    SelectType(h, s ? g_styleType[s] : 7);   // sheathe selected type 0
    const int t = s ? g_styleType[s] : 7;
    bool ok = true;
    if (s || h1 || h2) ok = CallDraw(x, t, 1);
    Log("draw now: style %d X %08X hands before %d/%d, draw type %d %s, hands now %d/%d, selected %d | right-hand object %08X, machete-look entity %08X",
        s, x, h1, h2, t, ok ? "called" : "EXCEPTION", HandHas(h, 1), HandHas(h, 2), Selected(h), HandObj(h, 1), MacheteLookEntity());
    if (s) { g_pend.style = s; g_pend.at = GetTickCount(); g_pend.seen = HandHas(h, 1); }
}
void SetStyle(int s, const char* why) {
    const uint32_t h = PlayerHuman();
    g_styleType[2] = (h && HumanSlot(h, 9)) ? 9 : g_styleType2Ini;   // the real machete (SW_Machete) when he has it
    if (strcmp(why, "auto")) g_autoStyle = 0;
    const LONG old = InterlockedExchange(&g_style, s);
    const int b = h ? Selected(h) : -1;
    if (h) SelectType(h, s ? g_styleType[s] : 7);
    if (g_hideLook) { const bool look = s == 2 && g_styleType[2] != 9; MacheteLook(look); if (look) MacheteLookNow(); }
    Log("==== style %ld -> %d (%s): selected %d -> %d (2 Sword, 4 Small, 9 DualWield)", old, s, why, b, h ? Selected(h) : -1);
    if (h && g_drawNow && (s || old)) DrawNow(h, s);
}
// game thread: real items. Once per player Human, after SettleMs: add SW_Machete and the one-sword pair through the owner
// cell (GiveByCell). Then follow the equipped sword pair: the one-sword pair equipped -> style 1 (fight type 1 at the
// game's own fight draw); another pair -> back to 0 if we set it.
void TickItems(uint32_t h, DWORD now) {
    if (!g_items) return;
    static uint32_t s_h = 0; static DWORD s_since = 0; static bool s_done = false; static DWORD s_check = 0;
    if (h != s_h) { s_h = h; s_since = now; s_done = false; }
    if (now - s_since < (DWORD)g_settleMs) return;
    if (!s_done) {
        s_done = true;
        static bool s_given = false;   // once per game session (a load gives a new Human; the save keeps what was added)
        if (!s_given) {
            s_given = true;
            struct It { uint64_t id; const char* nm; int add; } its[7] = {
                {g_macheteItem, "machete", 1}, {g_onePri, "one-sword primary", 1}, {g_oneSec, "one-sword secondary", 1},
                {g_ropeWeapon, "rope dart weapon", 1}, {g_ropePouch, "rope dart pouch", 1}, {g_ropeAmmo, "rope darts", 0}, {0, 0, 0}};
            for (int i = 0; its[i].nm; ++i) {
                if (!its[i].id) continue;
                const uint32_t slot = EssSlotOf(its[i].id);
                if (!slot) { Log("items: %s %llX not in the item list - skipped", its[i].nm, (unsigned long long)its[i].id); continue; }
                char key[32]; sprintf_s(key, "%llX", (unsigned long long)its[i].id);
                if (its[i].add && !GetPrivateProfileIntA("Given", key, 0, g_ini)) {
                    if (GiveByCell(slot, 1, its[i].nm)) WritePrivateProfileStringA("Given", key, "1", g_ini);
                } else if (its[i].add) Log("items: %s %llX already given ([Given] in the ini; delete the line to give again)", its[i].nm, (unsigned long long)its[i].id);
                MakeAvailable(slot, its[i].nm);
            }
        }
        if (g_removeMachete && !GetPrivateProfileIntA("Removed", "76816FFF9", 0, g_ini)) {
            const uint32_t slot = EssSlotOf(0x76816FFF9ull);
            if (Selected(h) == 10) { SelectType(h, 9); Log("items: machete selected - back to dual swords (selected %d)", Selected(h)); }
            if (!slot) Log("items: machete not in the item list - nothing to remove");
            else if (!HumanSlot(h, 9)) { Log("items: no machete entity on Edward - nothing to remove"); WritePrivateProfileStringA("Removed", "76816FFF9", "1", g_ini); }
            else if (TakeByCell(slot, 1, "machete (owner: out)")) WritePrivateProfileStringA("Removed", "76816FFF9", "1", g_ini);
        }
        ReadOneSwordNames();
        s_check = now + 3000;
    }
    if (s_check && now >= s_check) {
        s_check = 0;
        Log("items: after 3 s - machete entity (type 9) %08X | sword pair equipped %llX/%llX (one-sword pair %llX)",
            HumanSlot(h, 9), (unsigned long long)EquippedItemOfType(h, 7), (unsigned long long)EquippedItemOfType(h, 8), (unsigned long long)g_onePri);
    }
    static DWORD s_eq = 0; if (now - s_eq < 1000) return; s_eq = now;
    const uint64_t pri = EquippedItemOfType(h, 7);
    static uint64_t s_last = ~0ull;
    if (pri != s_last) { Log("items: equipped sword pair %llX", (unsigned long long)pri); s_last = pri; }
    if (g_oneAuto && g_onePri && pri == g_onePri && g_style == 0) { g_autoStyle = 1; SetStyle(1, "auto"); g_autoStyle = 1; Log("items: one-sword pair equipped -> one-sword style"); }
    else if (pri && pri != g_onePri && g_autoStyle && g_style == 1) { SetStyle(0, "auto"); g_autoStyle = 0; Log("items: other sword pair equipped -> dual swords"); }
}
// game thread: hand monitor (evidence) + fallback when a draw did not land
void TickStyle() {
    const uint32_t h = PlayerHuman();
    if (!h) return;
    static DWORD s_at = 0; const DWORD now = GetTickCount();
    if (now - s_at < 200) return;
    s_at = now;
    TickItems(h, now);
    TickKeepFull();
    static bool s_pre = false;
    if (!s_pre && g_hideLook) { s_pre = true; MachetePreload(); }
    // keep the style's selection: the game re-selects dual swords (9) after some tools (knife throw, log 211.5 s)
    if (g_style && Selected(h) == 9 && !HandHas(h, 2)) {   // left hand busy = a knife throw in progress: leave it
        static LONG k = 0;
        SelectType(h, g_styleType[g_style]);
        if (++k <= 20 || (k % 50) == 0) Log("style %ld: game re-selected dual swords - selection back to %d (#%ld)", g_style, Selected(h), k);
    }
    static int s_h1 = -1, s_h2 = -1; static uint32_t s_hum = 0;
    const int h1 = HandHas(h, 1), h2 = HandHas(h, 2);
    if (h != s_hum || h1 != s_h1 || h2 != s_h2) {
        static LONG n = 0;
        if (++n <= 400) Log("hands: right %d left %d (style %ld, selected %d)", h1, h2, g_style, Selected(h));
        s_hum = h; s_h1 = h1; s_h2 = h2;
    }
    if (g_pend.style > 0 && h1) g_pend.seen = true;
    if (g_pend.style > 0 && now - g_pend.at > 1500) {
        const int ps = g_pend.style; g_pend.style = -1;
        if (!g_pend.seen && g_style == ps) {
            Log("draw now: style %d weapon never reached the hand in 1.5 s - back to dual swords (fallback)", ps);
            SetStyle(0, "fallback");
        }
    }
}
void ToggleStyle(int s) { SetStyle(g_style == s ? 0 : s, "key"); }
int Style() { return g_style; }

void ToolsStatus() {
    const uint32_t h = PlayerHuman();
    if (!h) return;
    Log("tools: TOOL counts rope dart %d, throwing knife %d, smoke %d, darts %d/%d/%d | tool uses %ld skipped %ld",
        ToolCount(h, 4), ToolCount(h, 7), ToolCount(h, 5), ToolCount(h, 16), ToolCount(h, 17), ToolCount(h, 18), g_toolCalls, g_toolSkipped);
    Log("tools: ammo rope dart %d | throwing dagger (type 16) %d | darts %d/%d/%d | pistol %d | consume calls %ld skipped %ld | style %ld remaps %ld/%ld/%ld",
        AmmoCount(h, 25), AmmoCount(h, 16), AmmoCount(h, 19), AmmoCount(h, 20), AmmoCount(h, 21), AmmoCount(h, 14), g_consumeCalls, g_consumeSkipped,
        g_style, g_remaps[0], g_remaps[1], g_remaps[2]);
}

// Fallback for an ammo path that does not go through vt+0x20: keep the count at the highest value seen (add by item).
void TickTools() {
    if (!g_topUp && !g_grantIfNone) return;
    const DWORD now = GetTickCount();
    const uint32_t h = PlayerHuman();
    if (!h) return;
    // the player Human is replaced on a load (and one already exists at the title screen): start over on a new Human and
    // read the first count only after it has been the same for SettleMs
    static uint32_t s_h = 0; static DWORD s_since = 0;
    if (h != s_h) { s_h = h; s_since = now; for (int i = 0; i < g_nTop; ++i) g_top[i].hi = -1; Log("tools: player Human %08X - counts reset", h); }
    if (now - s_since < (DWORD)g_settleMs) return;
    for (int i = 0; i < g_nTop; ++i) {
        TopUp& t = g_top[i];
        if (now - t.at < 2000) continue;
        t.at = now;
        const int c = ToolCount(h, t.tool);
        if (c < 0) continue;
        uint32_t slot = 0;
        if (t.essKnife) { const uint32_t ess = RdOr<uint32_t>(kEssGlobal, 0); slot = ess && RdOr<uint32_t>(ess, 0) == 0x02729190 ? ess + 0x84 : 0; }
        else if (t.item) slot = EssSlotOf(t.item);
        if (t.hi < 0) {
            Log("tools: tool %d count at start %d (item slot %08X)", t.tool, c, slot);
            if (c == 0 && g_grantIfNone && slot && t.grants < 50) { Log("tools: none owned - add %d", g_grantCount); GiveByCell(slot, g_grantCount, t.tool == 4 ? "rope darts" : "knives"); t.grants += g_grantCount; }
            t.hi = c; continue;
        }
        if (c > t.hi) { t.hi = c; continue; }
        if (g_topUp && c < t.hi && slot && t.grants < 500) {
            Log("tools: tool %d count %d < %d: top up", t.tool, c, t.hi);
            GiveByCell(slot, t.hi - c, "top up"); t.grants += t.hi - c;
        }
    }
}

}  // namespace aw
