#include <intrin.h>
// AC4Weapons - game side. All engine calls run on the game thread (pump at the Human update site 0x016FAACD, the same
// site and stolen bytes as AC4Hotswap / co-op v2 core/tick.cpp). See aw_main.cpp for the address evidence.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <deque>
#include <mutex>
#include "aw.h"

namespace aw {
// implemented in aw_extras.cpp
void TomahawkStart();
bool MacheteByEntity();
void LogEss();
void MacheteGiveStart(const char* why);
void BowStart();
void ExtrasInit();
void TickExtras();
uint32_t RemapAlias(uint32_t comp, uint32_t alias, uint32_t playerComp);
void ModeOff();
void NoteRemapFallback();
void StyleInit();
bool StyleHooks();
void SetStyle(int s, const char* why);
void ToggleStyle(int s);
void ToolsStatus();
void TickTools();
void TickStyle();

namespace {

// ---------------------------------------------------------------- addresses
constexpr uintptr_t kPpmGlobal = 0x04DEEDDC;   // PlayerProgressionManager*
constexpr uint32_t  kPpmVt = 0x026AF650;
constexpr uint32_t  kItemSettingsVt = 0x02710484;
constexpr uint32_t  kPpmItemRepo = 0x214;      // InventoryItemDataRepository; SmallArray at +4
// Player: World::GetPlayer 0x0070E810 thiscall(World*) on World::GetCurrentWorld 0x0054D4D0 cdecl() (co-op scimitar/World,
// fed to AIEntityHelper::GetHuman there). NOT 0x00550D80: [V] its first branch returns [0x2AC1630+0x50], the same World
// pointer 0x54D4D0 returns (run 3: "player" stayed 2DA27F80 and GetHuman gave 0 while Edward was on screen).
constexpr uintptr_t kGetWorld = 0x0054D4D0;
constexpr uintptr_t kWorldPlayer = 0x0070E810;
constexpr uintptr_t kGetHuman = 0x013905A0;    // cdecl(Entity*) -> Human*
constexpr uintptr_t kSelectType = 0x016A1000;  // thiscall(Human*, WeaponType, bool force) retn 8
constexpr uintptr_t kGetSelected = 0x016A11F0; // thiscall(Human*) -> AssassinSelectedWeapon
constexpr uint32_t  kHumanInvIface = 0x10C;    // Human+0x10C, vt+0x170 = slot getter (0x0169A430)
constexpr uintptr_t kHandleMgr = 0x04DD5FA0;
constexpr uintptr_t kMakeHandle = 0x00A0BDE0;  // thiscall(mgr, idLo, idHi, obj) -> HC* (+1 ref)
constexpr uintptr_t kFreeHandle = 0x00A094D0;
constexpr uintptr_t kInvAdd = 0x017F11E0;
constexpr uintptr_t kInvRemove = 0x017F1440;
constexpr uint32_t  kWeaponVt = 0x027106A8;    // WeaponComponent; +0x30 WeaponType, +0x38 ItemSettings handle
constexpr uintptr_t kGetComp = 0x005200C0;     // thiscall(Entity*, classinfo) -> component
constexpr uintptr_t kActionCompCi = 0x0278480C;// [ ] = ActionComponent class info (AC4Anims)
constexpr uintptr_t kPlayAlias = 0x006625D0;   // thiscall(ActionComponent*, alias, flags, blend, a5, a6) retn 14h
constexpr uintptr_t kPlayByAlias = 0x0065DCB0; // hooked (log only)

const char* const kSelName[] = {"Unarmed", "AssassinBlade", "Sword", "Heavy", "Dagger", "Long", "CrossBow", "Musket",
                                "Blunt", "DualWield", "Machete", "SwivelGun", "COUNT"};
const char* SelName(int s) { return s >= 0 && s <= 12 ? kSelName[s] : "?"; }

// ---------------------------------------------------------------- safe memory
template <class T> bool Rd(uintptr_t a, T& out) {
    if (a < 0x10000) return false;
    __try { out = *(const T*)a; return true; } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
template <class T> T RdOr(uintptr_t a, T d) { T v; return Rd(a, v) ? v : d; }
uint32_t HcObject(uint32_t hc) {
    uint32_t o = 0; int32_t f = 0;
    if (!hc || !Rd(hc, o) || !Rd(hc + 8, f)) return 0;
    return o & (uint32_t)(f >> 31);
}
uint64_t HcId(uint32_t hc) { return hc ? ((uint64_t)RdOr<uint32_t>(hc + 0x10, 0) << 32) | RdOr<uint32_t>(hc + 0xC, 0) : 0; }

// ---------------------------------------------------------------- engine calls (SEH wrapped)
uint32_t CallGetPlayer() {
    __try {
        const uint32_t w = ((uint32_t(__cdecl*)())kGetWorld)();
        return w ? ((uint32_t(__fastcall*)(uint32_t, void*))kWorldPlayer)(w, nullptr) : 0;
    } __except (1) { return 0; }
}
uint32_t CallGetHuman(uint32_t ent) { __try { return ent ? ((uint32_t(__cdecl*)(uint32_t))kGetHuman)(ent) : 0; } __except (1) { return 0; } }
int CallGetSelected(uint32_t human) {
    __try { return ((int(__fastcall*)(uint32_t, void*))kGetSelected)(human, nullptr); } __except (1) { return -99; }
}
bool CallSelectType(uint32_t human, int type, int force) {
    __try { ((int(__fastcall*)(uint32_t, void*, int, int))kSelectType)(human, nullptr, type, force); return true; }
    __except (1) { return false; }
}
// [L run 4] the slot index is NOT the WeaponType (slot 3 = type 7, 6 = 8, 17 = 26, 18 = 14, 19 = 30): find by type.
uint32_t SlotEntity(uint32_t human, int slot);
int WeaponTypeOf(uint32_t ent);
uint32_t EntityOfType(uint32_t human, int type) {
    for (int s = 0; s < 40; ++s) { const uint32_t e = SlotEntity(human, s); if (e && WeaponTypeOf(e) == type) return e; }
    return 0;
}
// Equipment select [V call pattern, AC4BFSP 1.08]: as sub_16A1000 finds the statechart handle (Human+0x108 -> +4 ->
// state byte +0x9C &7 == 1 -> sub_5220D0 thiscall -> +0x1C), then sub_13AB140 thiscall(&handle, value) retn 4 runs the
// statechart method of dword_4DF29B8 (the one sub_1936BC0 feeds with its equipment field next to SetSelectedWeapon's
// weapon field; name SetSelectedEquipment unverified) and sub_13AAAF0 thiscall(&handle) applies. Returns the method's
// result (3 = not handled) or -1 / -2.
int CallSelectEquip(uint32_t human, int value) {
    __try {
        const uint32_t e = *(uint32_t*)(human + 0x108), c = e ? *(uint32_t*)(e + 4) : 0;
        if (!c || (*(uint8_t*)(c + 0x9C) & 7) != 1) return -1;
        const uint32_t v5 = ((uint32_t(__fastcall*)(uint32_t, void*))0x005220D0)(c, nullptr);
        if (!v5) return -1;
        int h = *(int*)(v5 + 0x1C);
        int r = ((int(__fastcall*)(int*, void*, int))0x013AB140)(&h, nullptr, value);
        ((int(__fastcall*)(int*, void*))0x013AAAF0)(&h, nullptr);
        return r;
    } __except (1) { return -2; }
}
// The entity in a Human inventory slot (slot = WeaponType; 0x0169A430 sends 14/26/30/31 to the holster getter).
uint32_t SlotEntity(uint32_t human, int slot) {
    __try {
        uint32_t iface = human + kHumanInvIface;
        uint32_t vt = *(uint32_t*)iface;
        typedef uint32_t*(__fastcall * Get)(uint32_t, void*, int);
        uint32_t* r = ((Get)(*(uint32_t*)(vt + 0x170)))(iface, nullptr, slot);
        return r ? HcObject(*r) : 0;
    } __except (1) { return 0; }
}
uint32_t CallMakeHandle(uint32_t obj) {
    typedef uint32_t(__thiscall * MakeHc)(void*, uint32_t, uint32_t, uint32_t);
    __try { return ((MakeHc)kMakeHandle)((void*)kHandleMgr, 0, 0, obj); } __except (1) { return 0; }
}
void CallFreeHandle(uint32_t hc) {
    typedef void(__thiscall * FreeHc)(void*, uint32_t);
    __try { ((FreeHc)kFreeHandle)((void*)kHandleMgr, hc); } __except (1) {}
}
bool CallInventory(bool add, uint32_t itemHcSlot, uint32_t* ownerHc, int count) {
    __try {
        if (add) ((void(__cdecl*)(void*, void*, int, int, int, int))kInvAdd)((void*)(uintptr_t)itemHcSlot, ownerHc, count, 1, 0, 1);
        else ((void(__cdecl*)(void*, void*, int, int, int))kInvRemove)((void*)(uintptr_t)itemHcSlot, ownerHc, count, 1, 0);
        return true;
    } __except (1) { return false; }
}
uint32_t CallGetComp(uint32_t ent, uint32_t ci) {
    __try { return ((uint32_t(__fastcall*)(uint32_t, void*, uint32_t))kGetComp)(ent, nullptr, ci); } __except (1) { return 0; }
}
int CallPlayAlias(uint32_t comp, uint32_t alias) {
    __try { return ((int(__fastcall*)(uint32_t, void*, uint32_t, int, int, int, int))kPlayAlias)(comp, nullptr, alias, 0x0B, 0, 0xFFFF, 3); }
    __except (1) { return -1; }
}

uint32_t WeaponCompOf(uint32_t ent) {
    uint32_t arr = 0; uint16_t n = 0;
    if (!ent || !Rd(ent + 0x60, arr) || !arr || !Rd(ent + 0x66, n) || n > 96) return 0;
    for (uint16_t i = 0; i < n; ++i) {
        uint32_t c = RdOr<uint32_t>(arr + 4u * i, 0);
        if (c && RdOr<uint32_t>(c, 0) == kWeaponVt) return c;
    }
    return 0;
}
int WeaponTypeOf(uint32_t ent) { uint32_t w = WeaponCompOf(ent); return w ? (int)RdOr<uint32_t>(w + 0x30, 0xFFFFFFFF) : -1; }
uint64_t ItemIdOf(uint32_t ent) { uint32_t w = WeaponCompOf(ent); return w ? HcId(RdOr<uint32_t>(w + 0x38, 0)) : 0; }
uint64_t EntityId(uint32_t ent) { return HcId(RdOr<uint32_t>(ent + 0xC8, 0)); }   // entity +0xC8 = its own handle container (0x14F4E98)

// ---------------------------------------------------------------- inventory by item object id
uint32_t FindItemData(uint64_t objId, uint32_t* settingsOut) {
    const uint32_t ppm = RdOr<uint32_t>(kPpmGlobal, 0);
    if (!ppm || RdOr<uint32_t>(ppm, 0) != kPpmVt) return 0;
    uint32_t d = RdOr<uint32_t>(ppm + kPpmItemRepo + 4, 0); uint16_t n = RdOr<uint16_t>(ppm + kPpmItemRepo + 4 + 6, 0);
    if (!d || n > 20000) return 0;
    for (uint16_t i = 0; i < n; ++i) {
        uint32_t data = RdOr<uint32_t>(d + 4u * i, 0);
        if (!data) continue;
        uint32_t hc = RdOr<uint32_t>(data + 4, 0);
        if (HcId(hc) != objId) continue;
        uint32_t st = HcObject(hc);
        if (settingsOut) *settingsOut = st;
        return data;
    }
    return 0;
}
bool Inventory(bool add, uint64_t objId, int n) {
    uint32_t st = 0;
    const uint32_t data = FindItemData(objId, &st);
    if (!data) { Log("%s %llX: not in the item repository (PlayerProgressionManager +0x214)", add ? "add" : "remove", (unsigned long long)objId); return false; }
    const uint32_t player = CallGetPlayer();
    if (!player) { Log("%s: no player", add ? "add" : "remove"); return false; }
    uint32_t hc = CallMakeHandle(player);
    if (!hc) return false;
    const bool ok = CallInventory(add, data + 4, &hc, n);
    if (InterlockedDecrement((volatile LONG*)(uintptr_t)(hc + 4)) == 0 && (RdOr<uint32_t>(hc + 8, 1) & 0xFFFFFF) == 0) CallFreeHandle(hc);
    Log("%s x%d item %llX (data %08X settings %08X cat %d sub %d locked %d avail %d)%s", add ? "inventory add" : "inventory remove", n,
        (unsigned long long)objId, data, st, RdOr<int>(st + 0x18, -1), RdOr<int>(st + 0x1C, -1), RdOr<uint8_t>(st + 0x38, 0),
        RdOr<uint8_t>(data + 0x11, 0), ok ? "" : " -> EXCEPTION");
    return ok;
}

// ---------------------------------------------------------------- status
void Status(const char* why) {
    const uint32_t p = CallGetPlayer(), h = CallGetHuman(p);
    Log("---- status (%s): player %08X human %08X selected %d %s", why, p, h, h ? CallGetSelected(h) : -1, h ? SelName(CallGetSelected(h)) : "");
    if (!h) return;
    for (int s = 0; s < 40; ++s) {
        const uint32_t e = SlotEntity(h, s);
        if (!e) continue;
        const uint32_t w = WeaponCompOf(e);
        Log("  slot %2d: entity %08X id %llX  weaponType %d  item %llX  stats %02X %02X %02X  hidden %u", s, e,
            (unsigned long long)EntityId(e), w ? (int)RdOr<uint32_t>(w + 0x30, 0) : -1, (unsigned long long)ItemIdOf(e),
            w ? RdOr<uint8_t>(w + 0x58, 0) : 0, w ? RdOr<uint8_t>(w + 0x59, 0) : 0, w ? RdOr<uint8_t>(w + 0x5A, 0) : 0,
            (RdOr<uint32_t>(e + 0x50, 0) >> 7) & 1);
    }
}

// ---------------------------------------------------------------- jobs (one at a time)
struct Job {
    const char* name = nullptr;
    int phase = 0, ticks = 0;
    uint64_t item = 0;  // InventoryItemSettings object id to give
    int type = 0;       // WeaponType = inventory slot = the type passed to the select call
};
Job g_job;

struct Cfg {
    uint64_t macheteItem; int macheteType; int selectWait; int selectEvenIfEmpty; int sworditem; int pumpMinMs = 33;
    int logAliases; int logAllPlayerAliases; int macheteRoute;
} g_cfg;

void StartJob(const char* name, uint64_t item, int type) {
    g_job = Job{}; g_job.name = name; g_job.item = item; g_job.type = type; g_job.phase = 1;
    Log("==== job %s: item %llX, weapon type %d", name, (unsigned long long)item, type);
}

void TickJob() {
    if (!g_job.phase) return;
    const uint32_t p = CallGetPlayer(), h = CallGetHuman(p);
    if (!h) { if (++g_job.ticks > 300) { Log("job %s: no Human for 300 ticks - dropped", g_job.name); g_job.phase = 0; } return; }
    switch (g_job.phase) {
    case 1: {   // give the item unless the slot already holds a weapon of this type
        const uint32_t e = EntityOfType(h, g_job.type);
        if (e && WeaponTypeOf(e) == g_job.type) { Log("job %s: slot %d already holds %08X (type %d, item %llX)", g_job.name, g_job.type, e, WeaponTypeOf(e), (unsigned long long)ItemIdOf(e)); g_job.phase = 3; break; }
        Status("before add");
        if (g_job.item) Inventory(true, g_job.item, 1);
        g_job.phase = 2; g_job.ticks = 0;
        break;
    }
    case 2: {   // wait for the weapon entity to appear in its slot
        const uint32_t e = EntityOfType(h, g_job.type);
        ++g_job.ticks;
        if (e) { Log("job %s: slot %d filled after %d ticks: entity %08X type %d item %llX", g_job.name, g_job.type, g_job.ticks, e, WeaponTypeOf(e), (unsigned long long)ItemIdOf(e)); g_job.phase = 3; }
        else if (g_job.ticks >= g_cfg.selectWait) {
            Log("job %s: slot %d still empty after %d ticks (FAIL: the inventory add did not build the weapon)", g_job.name, g_job.type, g_job.ticks);
            Status("slot empty");
            g_job.phase = g_cfg.selectEvenIfEmpty ? 3 : 0;
        }
        break;
    }
    case 3: {   // select it the way the game does (0x016A1000)
        const int before = CallGetSelected(h);
        const bool ok = CallSelectType(h, g_job.type, 1);
        Log("job %s: select type %d: %s; selected %d %s -> %d %s", g_job.name, g_job.type, ok ? "called" : "EXCEPTION", before, SelName(before),
            CallGetSelected(h), SelName(CallGetSelected(h)));
        g_job.phase = 4; g_job.ticks = 0;
        break;
    }
    case 4:   // read back a second later (the statechart may apply on a later tick)
        if (++g_job.ticks >= 30) { Status(g_job.name); g_job.phase = 0; }
        break;
    }
}

// ---------------------------------------------------------------- requests + pump
struct Req { Op op; uint64_t arg; int n; };
std::mutex g_mx;
std::deque<Req> g_reqs;
uintptr_t g_back = 0;
volatile LONG g_ticks = 0;
uint32_t g_playerComp = 0;

void RunReq(const Req& r) {
    switch (r.op) {
    case Op::Status: Status("request"); ToolsStatus(); break;
    case Op::Style: SetStyle((int)r.arg, "cmd"); break;
    case Op::StyleToggle: ToggleStyle((int)r.arg); break;
    case Op::Machete: if (g_cfg.macheteRoute == 2) ToggleStyle(2); else if (MacheteByEntity()) MacheteGiveStart("machete"); else StartJob("machete", g_cfg.macheteItem, g_cfg.macheteType); break;
    case Op::Tomahawk: TomahawkStart(); break;
    case Op::Bow: BowStart(); break;
    case Op::Sword: {
        SetStyle(0, "sword");
        ModeOff();
        const uint32_t h = CallGetHuman(CallGetPlayer());
        if (h) { int b = CallGetSelected(h); bool ok = CallSelectType(h, 7, 1); Log("sword: select type 7 (DualWield) %s; %d -> %d", ok ? "called" : "EXCEPTION", b, CallGetSelected(h)); }
        break;
    }
    case Op::Ess: LogEss(); break;
    case Op::FcHolders: case Op::FcAddon: case Op::FcGive: case Op::FcStatus: case Op::FcInv: case Op::FcCont: case Op::FcSlot: case Op::FcMode: case Op::FcDraw: case Op::FcVis: case Op::FcHide: case Op::FcSwap: case Op::FcFlag: case Op::FcPeek: case Op::FcShot: case Op::FcAsBB: case Op::FcDump: case Op::FcBone: case Op::FcKit: case Op::FcIcon: case Op::FcWheel: case Op::FcMat: FcRun((int)r.op, r.arg, r.n); break;
    case Op::Equip: {
        const uint32_t h = CallGetHuman(CallGetPlayer());
        if (h) Log("equip %d -> statechart result %d", (int)r.arg, CallSelectEquip(h, (int)r.arg));
        break;
    }
    case Op::Select: {
        const uint32_t h = CallGetHuman(CallGetPlayer());
        if (h) { int b = CallGetSelected(h); bool ok = CallSelectType(h, (int)r.arg, 1); Log("select type %d %s; %d %s -> %d %s", (int)r.arg, ok ? "called" : "EXCEPTION", b, SelName(b), CallGetSelected(h), SelName(CallGetSelected(h))); }
        break;
    }
    case Op::Add: Inventory(true, r.arg, r.n); break;
    case Op::Remove: Inventory(false, r.arg, r.n); break;
    case Op::PlayAlias: {
        const uint32_t p = CallGetPlayer();
        const uint32_t c = p ? CallGetComp(p, RdOr<uint32_t>(kActionCompCi, 0)) : 0;
        Log("play alias %08X on player comp %08X -> %d", (uint32_t)r.arg, c, c ? CallPlayAlias(c, (uint32_t)r.arg) : -2);
        break;
    }
    }
}

}  // namespace
static bool PopReq(Req& r) {
    std::unique_lock<std::mutex> l(g_mx, std::try_to_lock);
    if (!l.owns_lock() || g_reqs.empty()) return false;
    r = g_reqs.front(); g_reqs.pop_front();
    return true;
}
static volatile LONG g_playerSeen = 0;
volatile uint32_t g_pumpPlayer = 0;
static volatile uint32_t g_playerHuman = 0;
static volatile LONG g_inTick = 0;
static volatile DWORD g_lastResolve = 0;
// [L run 4] the Human update site 0x016FAACD runs on several worker threads at once (one Human each): 13 pumps ran in the
// same millisecond. As co-op v2 core/tick.cpp does: the work runs only inside the PLAYER's own Human update, one at a time.
// The player Human is resolved with read-only getters at most every 250 ms (any thread) and re-validated every 500 ms.
void __cdecl Pump(uint32_t human) {
    if (InterlockedIncrement(&g_ticks) == 1) Log("pump: first Human update seen");
    const DWORD now = GetTickCount();
    if (human != g_playerHuman) {
        if (now - g_lastResolve < 250) return;
        g_lastResolve = now;
        const uint32_t p = CallGetPlayer(), ph = p ? CallGetHuman(p) : 0;
        if (ph != g_playerHuman) { g_playerHuman = ph; g_pumpPlayer = p; }
        if (human != ph) return;
    }
    if (InterlockedCompareExchange(&g_inTick, 1, 0) != 0) return;
    if (now - g_lastResolve > 500) {   // the game replaces the player's Human on reloads / equipment changes
        g_lastResolve = now;
        const uint32_t p = CallGetPlayer(), ph = p ? CallGetHuman(p) : 0;
        g_pumpPlayer = p; g_playerHuman = ph;
        if (ph != human) { InterlockedExchange(&g_inTick, 0); return; }
    }
    // Every tick count below (job waits, swap timeouts, the 300-tick "in world" check) was tuned at the game's ~30
    // player updates per second. Community Patches' FrameRate module removes the 60 FPS cap, and the player's Human
    // update runs once per rendered frame, so at 144 FPS those waits would be ~5x shorter. Run the work at most once
    // per [General] PumpMinMs (default 33 ms = 30 Hz) of real time: ticks stay ~real time at any frame rate.
    static LARGE_INTEGER s_qpf{}, s_lastWork{};
    if (!s_qpf.QuadPart) QueryPerformanceFrequency(&s_qpf);
    LARGE_INTEGER q; QueryPerformanceCounter(&q);
    if (s_lastWork.QuadPart && (q.QuadPart - s_lastWork.QuadPart) * 1000 < (LONGLONG)g_cfg.pumpMinMs * s_qpf.QuadPart) {
        InterlockedExchange(&g_inTick, 0); return;
    }
    s_lastWork = q;
    // [L run 5] a player Human already updates at the title screen (4 s): "in world" = the save was continued (AutoContinue)
    // and the same player Human has had its own updates for 300 ticks since then.
    static uint32_t s_seenHuman = 0; static LONG s_seenTicks = 0;
    if (!g_playerSeen) {
        if (SinceContinue() < 0 || human != s_seenHuman) { s_seenHuman = human; s_seenTicks = 0; }
        if (SinceContinue() >= 8000 && ++s_seenTicks >= 300) {
            g_playerSeen = 1; Log("pump: player in world (human %08X, %ld ms after continue)", human, SinceContinue());
            Req d{}; int n = 0; while (PopReq(d)) ++n;   // key presses made during loading are not replayed (log 102.1 s)
            if (n) Log("pump: dropped %d key requests made before the world", n);
        }
        if (!g_playerSeen) { __try { FcPreWorld(); } __except (1) { Log("exception 0x%08X in FcPreWorld", GetExceptionCode()); } InterlockedExchange(&g_inTick, 0); return; }   // no work before the world (requests wait)
    }
    Req r{};
    const bool have = PopReq(r);
    __try {
        if (have) RunReq(r);
        TickJob();
        TickExtras();
        TickTools();
        TickStyle();
        FcTick();
    } __except (1) { Log("exception 0x%08X in the game-thread pump (job dropped)", GetExceptionCode()); g_job.phase = 0; }
    InterlockedExchange(&g_inTick, 0);
}
namespace {
__declspec(naked) void PumpDetour() {
    __asm {
        pushad
        pushfd
        push esi            // esi = the Human being updated
        call Pump
        add esp, 4
        popfd
        popad
        mov ecx, [esi + 108h]
        jmp dword ptr [g_back]
    }
}
// Chained variant: another mod's jmp+nop was already at 0x016FAACD (Kamzik's Community Patches Cheats module, AC4Hotswap,
// AC4Rope, AC4Healing). Our pump runs, then the jump that was there, which runs the stolen mov itself.
uintptr_t g_chain = 0;
__declspec(naked) void PumpChainDetour() {
    __asm {
        pushad
        pushfd
        push esi
        call Pump
        add esp, 4
        popfd
        popad
        jmp dword ptr [g_chain]
    }
}

// ---------------------------------------------------------------- alias logger (0x65DCB0, read only)
struct NameRow { uint32_t alias; char* text; };
NameRow* g_names = nullptr; int g_nNames = 0;
int CmpName(const void* a, const void* b) { uint32_t x = ((const NameRow*)a)->alias, y = ((const NameRow*)b)->alias; return x < y ? -1 : x > y; }
void LoadNames() {
    char path[MAX_PATH]; sprintf_s(path, "%s" BB_NAME "_names.tsv", g_dir);
    FILE* f = nullptr;
    if (fopen_s(&f, path, "rb") != 0 || !f) { Log("names: %s missing (aliases logged as hex only)", path); return; }
    int cap = 16384, n = 0; NameRow* v = (NameRow*)malloc(cap * sizeof(NameRow));
    char line[512];
    while (fgets(line, sizeof line, f)) {
        char* t1 = strchr(line, '\t'); if (!t1) continue; *t1 = 0;
        char* e = t1 + 1 + strcspn(t1 + 1, "\r\n"); *e = 0;
        if (char* t2 = strchr(t1 + 1, '\t')) *t2 = '/';
        if (n == cap) { cap *= 2; v = (NameRow*)realloc(v, cap * sizeof(NameRow)); }
        v[n].alias = strtoul(line, 0, 16); v[n].text = _strdup(t1 + 1); ++n;
    }
    fclose(f);
    qsort(v, n, sizeof(NameRow), CmpName);
    g_names = v; g_nNames = n;
    Log("names: %d aliases", n);
}
const char* NameOf(uint32_t a) {
    int lo = 0, hi = g_nNames - 1;
    while (lo <= hi) { int m = (lo + hi) / 2; if (g_names[m].alias == a) return g_names[m].text; if (g_names[m].alias < a) lo = m + 1; else hi = m - 1; }
    return "?";
}

typedef int(__fastcall* PlayByAliasFn)(uint32_t comp, void*, uint32_t alias, int, int, int, int, int);
PlayByAliasFn oPlayByAlias = nullptr;
DWORD g_tls = TLS_OUT_OF_INDEXES;
DWORD g_playerAt = 0;
LONG g_aliasSeen[4096];   // first-seen filter (hash), player only
int __fastcall HkPlayByAlias(uint32_t comp, void* edx, uint32_t alias, int a, int b, int c, int d, int e2) {
    if (TlsGetValue(g_tls)) return oPlayByAlias(comp, edx, alias, a, b, c, d, e2);
    TlsSetValue(g_tls, (void*)1);
    const DWORD now = GetTickCount();
    if (now - g_playerAt > 500) {
        g_playerAt = now;
        const uint32_t p = g_pumpPlayer;   // cached on the game thread by Pump (no engine call from this worker thread)
        g_playerComp = p ? CallGetComp(p, RdOr<uint32_t>(kActionCompCi, 0)) : 0;
    }
    const uint32_t orig = alias;
    alias = RemapAlias(comp, alias, g_playerComp);
    int r = oPlayByAlias(comp, edx, alias, a, b, c, d, e2);
    if (!r && alias != orig) {   // the remapped clip is not in this character's kit: play the original
        NoteRemapFallback();
        if (g_cfg.logAliases) Log("%s %08X -> %08X not playable (ret 0): original played | %s", comp == g_playerComp ? "P" : "N", orig, alias, NameOf(alias));
        alias = orig;
        r = oPlayByAlias(comp, edx, alias, a, b, c, d, e2);
    }
    if (orig != alias && comp != g_playerComp && g_cfg.logAliases) Log("N %08X -> %08X ret %d | %s -> %s", orig, alias, r, NameOf(orig), NameOf(alias));
    if (g_cfg.logAliases && comp == g_playerComp) {
        LONG& s = g_aliasSeen[(alias * 2654435761u) >> 20];
        if (g_cfg.logAllPlayerAliases || InterlockedIncrement(&s) <= 2) {
            if (orig != alias) Log("P %08X -> %08X ret %d | %s -> %s", orig, alias, r, NameOf(orig), NameOf(alias));
            else Log("P %08X ret %d | %s", alias, r, NameOf(alias));
            if (GetPrivateProfileIntA("FC", "AliasStack", 0, g_ini)) {
                char sb[600]; int o = 0; const uint32_t* sp = (const uint32_t*)_AddressOfReturnAddress();
                NT_TIB* tib = (NT_TIB*)NtCurrentTeb(); for (int i = 0; i < 160 && o < 560 && (uintptr_t)(sp + i + 1) <= (uintptr_t)tib->StackBase; ++i) { const uint32_t v = sp[i]; if (v > 0x401000 && v < 0x1E3A000) o += sprintf_s(sb + o, sizeof sb - o, " %X", v); }
                Log("  stack:%s", sb);
            }
        }
    }
    TlsSetValue(g_tls, nullptr);
    return r;
}

bool BytesAre(uintptr_t at, const uint8_t* b, int n) { __try { return memcmp((void*)at, b, n) == 0; } __except (1) { return false; } }
void* InlineHook(const char* name, uintptr_t at, const uint8_t* expect, int n, void* fn) {
    if (!BytesAre(at, expect, n)) return nullptr;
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
bool g_pumpOk = false, g_aliasOk = false;

}  // namespace

// ---------------------------------------------------------------- public
void Init() {
    g_cfg.macheteItem = IniU64("Machete", "Item", 0x76816FFF9ull);      // SW_Machete (sp/DataPC, Game Bootstrap Settings)
    g_cfg.macheteType = IniI("Machete", "WeaponType", 9);
    g_cfg.selectWait = IniI("General", "SelectWaitTicks", 90);
    g_cfg.pumpMinMs = IniI("General", "PumpMinMs", 33);   // 0 = every player update (old behaviour)
    g_cfg.selectEvenIfEmpty = IniI("General", "SelectEvenIfSlotEmpty", 0);
    g_cfg.logAliases = IniI("General", "LogPlayerAliases", 1);
    g_cfg.logAllPlayerAliases = IniI("General", "LogEveryPlayerAlias", 0);
    g_cfg.macheteRoute = IniI("Machete", "Route", 2);
    g_tls = TlsAlloc();
    LoadNames();
    ExtrasInit();
    StyleInit();
    Log("ini: machete item %llX type %d wait %d selectEvenIfEmpty %d logAliases %d/%d", (unsigned long long)g_cfg.macheteItem,
        g_cfg.macheteType, g_cfg.selectWait, g_cfg.selectEvenIfEmpty, g_cfg.logAliases, g_cfg.logAllPlayerAliases);
}

bool InstallHooks() {
    if (!g_pumpOk) {
        // The game's bytes: patch them. A jmp+nop of another mod (Community Patches' Cheats, which loads before every ASI,
        // or one of our other ASIs): chain through it, swapping only the rel32 with a compare-exchange so two mods
        // chaining at the same moment cannot lose one another. Anything else: retry (Boot loops for 60 s) and log once.
        constexpr uintptr_t kSite = 0x016FAACD;
        static const uint8_t kExpect[6] = {0x8B, 0x8E, 0x08, 0x01, 0x00, 0x00};
        static bool loggedOdd = false;
        uint8_t* p = (uint8_t*)kSite;
        if (BytesAre(kSite, kExpect, 6)) {
            g_back = kSite + 6;
            DWORD old;
            VirtualProtect((void*)kSite, 6, PAGE_EXECUTE_READWRITE, &old);
            p[0] = 0xE9; *(int32_t*)(p + 1) = (int32_t)((uintptr_t)&PumpDetour - (kSite + 5)); p[5] = 0x90;
            VirtualProtect((void*)kSite, 6, old, &old);
            FlushInstructionCache(GetCurrentProcess(), (void*)kSite, 6);
            g_pumpOk = true;
            Log("pump installed at 0x016FAACD");
        } else if (p[0] == 0xE9 && p[5] == 0x90) {
            const LONG rel = *(volatile LONG*)(p + 1);
            const uintptr_t dest = kSite + 5 + rel;
            if (dest == (uintptr_t)&PumpDetour || dest == (uintptr_t)&PumpChainDetour) { g_pumpOk = true; }
            else {
                char who[MAX_PATH] = "?"; HMODULE m = nullptr;
                if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCSTR)dest, &m) && m) {
                    char path[MAX_PATH]; GetModuleFileNameA(m, path, MAX_PATH); const char* leaf = strrchr(path, '\\'); strcpy_s(who, leaf ? leaf + 1 : path);
                }
                g_chain = dest;
                const LONG mine = (LONG)((uintptr_t)&PumpChainDetour - (kSite + 5));
                DWORD old;
                VirtualProtect((void*)kSite, 6, PAGE_EXECUTE_READWRITE, &old);
                const LONG was = InterlockedCompareExchange((volatile LONG*)(p + 1), mine, rel);
                VirtualProtect((void*)kSite, 6, old, &old);
                FlushInstructionCache(GetCurrentProcess(), (void*)kSite, 6);
                if (was == rel) { g_pumpOk = true; Log("pump chained at 0x016FAACD: our pump, then the jump that was there (%08X in %s)", (unsigned)dest, who); }
                // else another mod changed it between our read and our write: next Boot pass reads it again
            }
        } else if (!loggedOdd) {
            loggedOdd = true;
            Log("pump site 0x016FAACD holds %02X %02X %02X %02X %02X %02X (not the game's bytes, not a jmp+nop): retrying", p[0], p[1], p[2], p[3], p[4], p[5]);
        }
    }
    if (!g_aliasOk) {
        static const uint8_t pPlay[10] = {0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x0C, 0x53, 0x8B, 0x5D, 0x08};
        if (BytesAre(kPlayByAlias, pPlay, 10)) {
            oPlayByAlias = (PlayByAliasFn)InlineHook("PlayByAlias", kPlayByAlias, pPlay, 6, (void*)HkPlayByAlias);
            g_aliasOk = oPlayByAlias != nullptr;
        }
    }
    static bool styleOk = false;
    if (!styleOk) styleOk = StyleHooks();
    return g_pumpOk && g_aliasOk && styleOk;
}

void Request(Op op, uint64_t arg, int n) {
    std::lock_guard<std::mutex> l(g_mx);
    if (g_reqs.size() < 64) g_reqs.push_back(Req{op, arg, n});
}

// helpers exported to aw_extras.cpp
int SelectEquip(uint32_t h, int v) { return CallSelectEquip(h, v); }
bool PlayerSeen() { return g_playerSeen != 0; }
uint32_t PlayerEntity() { return CallGetPlayer(); }
uint32_t PlayerHuman() { return CallGetHuman(CallGetPlayer()); }
uint32_t HumanSlot(uint32_t h, int type) { return EntityOfType(h, type); }   // by WeaponType (run 4: slot index != type)
int TypeOf(uint32_t ent) { return WeaponTypeOf(ent); }
uint32_t WeaponComp(uint32_t ent) { return WeaponCompOf(ent); }
int Selected(uint32_t h) { return CallGetSelected(h); }
bool SelectType(uint32_t h, int t) { return CallSelectType(h, t, 1); }
bool GiveItem(uint64_t id) { return Inventory(true, id, 1); }
// add n of the item whose Handle<InventoryItemSettings> slot is `slot` (an InventoryItemList entry or the ESS knife field),
// owner = the player entity handle, as Inventory() does. [U] for items the save has no record of.
bool GiveBySlot(uint32_t slot, int n) {
    const uint32_t player = CallGetPlayer();
    if (!player || !slot) return false;
    uint32_t hc = CallMakeHandle(player);
    if (!hc) return false;
    const bool ok = CallInventory(true, slot, &hc, n);
    if (InterlockedDecrement((volatile LONG*)(uintptr_t)(hc + 4)) == 0 && (RdOr<uint32_t>(hc + 8, 1) & 0xFFFFFF) == 0) CallFreeHandle(hc);
    Log("give by slot %08X (item %llX) x%d%s", slot, (unsigned long long)HcId(RdOr<uint32_t>(slot, 0)), n, ok ? "" : " -> EXCEPTION");
    return ok;
}
void StartGiveAndSelect(const char* name, uint64_t item, int type) { StartJob(name, item, type); }
bool JobBusy() { return g_job.phase != 0; }
void LogStatus(const char* why) { Status(why); }
const char* AliasName(uint32_t a) { return NameOf(a); }
uint32_t PlayerActionComp() { return g_playerComp; }
uint32_t CachedPlayerHuman() { return g_playerHuman; }


// [V hotswap RE-NOTES, live outfit PASS 2026-12-13; IDA here] owner cell = sub_12C20A0 thiscall(PPM [0x4DEEDDC], HC** out)
// retn 4 (adds a ref; the game's own call at 0x12FEC93); sub_12E7CE0 thiscall(PPM, HC** owner) retn 4 -> the entity the
// cell maps to (the lookup sub_17F11E0 runs first). Add only when it maps to the player.
bool ItemByCell(bool add, uint32_t slot, int n, const char* why);
bool GiveByCell(uint32_t slot, int n, const char* why) { return ItemByCell(true, slot, n, why); }
bool TakeByCell(uint32_t slot, int n, const char* why) { return ItemByCell(false, slot, n, why); }
// remove = 0x017F1440 cdecl(itemSlot, ownerCell, n, a4, a5): same owner lookup (0x12E7CE0) as the add 0x17F11E0 [V IDA]
bool ItemByCell(bool add, uint32_t slot, int n, const char* why) {
    const uint32_t ppm = RdOr<uint32_t>(kPpmGlobal, 0), player = CallGetPlayer();
    if (!ppm || RdOr<uint32_t>(ppm, 0) != kPpmVt || !player || !slot) { Log("give %s: no PPM/player/slot", why); return false; }
    uint32_t cell = 0, mapped = 0;
    __try { ((void*(__fastcall*)(uint32_t, void*, uint32_t*))0x012C20A0)(ppm, nullptr, &cell); } __except (1) { cell = 0; }
    if (!cell) { Log("give %s: no owner cell", why); return false; }
    __try { mapped = ((uint32_t(__fastcall*)(uint32_t, void*, uint32_t*))0x012E7CE0)(ppm, nullptr, &cell); } __except (1) { mapped = 0; }
    bool ok = false;
    if (mapped == player) ok = CallInventory(add, slot, &cell, n);
    Log("%s %s: item %llX x%d, owner cell %08X -> entity %08X (player %08X) %s", add ? "give" : "take", why, (unsigned long long)HcId(RdOr<uint32_t>(slot, 0)), n, cell,
        mapped, player, mapped != player ? "REFUSED (cell is not the player)" : ok ? (add ? "added" : "removed") : "EXCEPTION");
    if (InterlockedDecrement((volatile LONG*)(uintptr_t)(cell + 4)) == 0 && (RdOr<uint32_t>(cell + 8, 1) & 0xFFFFFF) == 0) CallFreeHandle(cell);
    return ok;
}
bool OwnsItem(uint64_t id) { uint32_t s = 0; return FindItemData(id, &s) != 0; }
uint64_t EquippedItemOfType(uint32_t h, int type) { return ItemIdOf(EntityOfType(h, type)); }
uint32_t EntOfTypeX(uint32_t h, int type) { return EntityOfType(h, type); }
int WeaponTypeOfX(uint32_t e) { return WeaponTypeOf(e); }
uint64_t ItemIdOfEnt(uint32_t e) { __try { return ItemIdOf(e); } __except (1) { return 0; } }
}  // namespace aw
