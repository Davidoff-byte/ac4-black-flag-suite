// AC4Weapons - tomahawk and bow layers on top of the machete:
//   * alias remap (plugins\AC4BBLab_remap.txt, mode tomahawk / bow), applied inside the 0x65DCB0 hook; a remapped alias
//     the character cannot play (ret 0) is replayed as the original, so a wrong row costs nothing.
//   * visual swap: the weapon entity's Visual component (vtable 0x01E7F568) +0xC handle -> another mesh / LOD selector,
//     assigned by hand with the container refcount (+8), as co-op engine/gear does after sub_A2D870 faulted in run s18. The new object is held through our own reference (HandleManager::CreateReference
//     0xA0BE50) and, with LoadAsk=1, loaded once with the loader's own call (0xA2A6C0, stream 0xA3FB90, 0xA3FBA0), the
//     way co-op engine/puppet Held() loads a builder. The id asked for must be a forge DATAFILE id (a nested resource id
//     crashed the co-op run s18 inside sub_A2A6C0), so the ini gives LoadId (datafile) and MeshId (object) separately.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <initializer_list>
#include <stdlib.h>
#include "aw.h"

namespace aw {
uint32_t g_flagAnd = 0xFFFFFFFF, g_flagOr = 0; int g_flagOff = -1;
// from aw_game.cpp
uint32_t PlayerHuman();
uint32_t HumanSlot(uint32_t h, int s);
int TypeOf(uint32_t ent);
bool GiveItem(uint64_t id);
int SelectEquip(uint32_t h, int v);
uint32_t WeaponComp(uint32_t ent);
int Selected(uint32_t h);
bool SelectType(uint32_t h, int t);
uint64_t g_macheteLoadId = 0, g_blowLoadId = 0;
int g_macheteRoute = 1;
void StartGiveAndSelect(const char* name, uint64_t item, int type);
bool JobBusy();
void LogStatus(const char* why);

namespace {
template <class T> bool Rd(uintptr_t a, T& out) {
    if (a < 0x10000) return false;
    __try { out = *(const T*)a; return true; } __except (1) { return false; }
}
template <class T> T RdOr(uintptr_t a, T d) { T v; return Rd(a, v) ? v : d; }
uint32_t HcObject(uint32_t hc) { uint32_t o = 0; int32_t f = 0; if (!hc || !Rd(hc, o) || !Rd(hc + 8, f)) return 0; return o & (uint32_t)(f >> 31); }
uint64_t HcId(uint32_t hc) { return hc ? ((uint64_t)RdOr<uint32_t>(hc + 0x10, 0) << 32) | RdOr<uint32_t>(hc + 0xC, 0) : 0; }

constexpr uintptr_t kHandleMgr = 0x04DD5FA0;
constexpr uintptr_t kCreateRef = 0x00A0BE50;   // thiscall(mgr, u64 id, void* mem) -> HC* (reference, +1)
constexpr uintptr_t kLoadTask = 0x00A2A6C0;    // cdecl(a, stream, c, u64 id, HC** slot, f, g, h, i, char j)
constexpr uintptr_t kFastStream = 0x00A3FB90;  // cdecl()
constexpr uintptr_t kLoadArgC = 0x00A3FBA0;    // cdecl()
constexpr uintptr_t kSetHidden = 0x0050EA80;   // Entity::SetIsHidden thiscall(Entity*, bool) (co-op engine/gear)
constexpr uint32_t  kVisualVt = 0x01E7F568;

// ---------------------------------------------------------------- remap
struct Row { int mode; uint32_t from, to; };
Row* g_rows = nullptr; int g_nRows = 0;
volatile LONG g_mode = 0;   // 0 none, 1 tomahawk, 2 bow
int g_remapNpc = 1;
volatile LONG g_remapHits = 0, g_remapFallbacks = 0;

void LoadRemap() {
    char p[MAX_PATH]; sprintf_s(p, "%s" BB_NAME "_remap.txt", g_dir);
    FILE* f = nullptr;
    if (fopen_s(&f, p, "rb") != 0 || !f) { Log("remap: %s missing", p); return; }
    int cap = 256, n = 0; Row* v = (Row*)malloc(cap * sizeof(Row));
    char line[512];
    while (fgets(line, sizeof line, f)) {
        if (line[0] == '#' || line[0] < ' ') continue;
        char mode[32] = {}; unsigned a = 0, b = 0;
        if (sscanf_s(line, "%31s %x %x", mode, (unsigned)sizeof mode, &a, &b) != 3) continue;
        int m = !_stricmp(mode, "tomahawk") ? 1 : !_stricmp(mode, "bow") ? 2 : !_stricmp(mode, "machete") ? 3 : 0;
        if (!m) continue;
        if (n == cap) { cap *= 2; v = (Row*)realloc(v, cap * sizeof(Row)); }
        v[n++] = Row{m, a, b};
    }
    fclose(f);
    g_rows = v; g_nRows = n;
    Log("remap: %d rows", n);
}

// ---------------------------------------------------------------- held resources + visual swap
// struct Held: aw.h
Held g_held[48]; int g_nHeld = 0;
int g_loadAsk = 0;

uint32_t CallCreateRef(uint64_t id) {
    typedef uint32_t(__thiscall * F)(void*, uint32_t, uint32_t, void*);
    __try { return ((F)kCreateRef)((void*)kHandleMgr, (uint32_t)id, (uint32_t)(id >> 32), nullptr); } __except (1) { return 0; }
}
bool CallLoad(uint64_t id, uint32_t* slot) {
    __try {
        int stream = ((int(__cdecl*)())kFastStream)();
        int c = ((int(__cdecl*)())kLoadArgC)();
        ((char(__cdecl*)(int, int, int, uint64_t, int, int, int, int, int, char))kLoadTask)(0, stream, c, id, (int)(uintptr_t)slot, 0, 0, 0, 0, 0);
        return true;
    } __except (1) { return false; }
}
// Our reference on `id` (object id); the object or 0 while not loaded. `loadId` (a datafile id) is asked once when LoadAsk=1.
Held* HeldOf(uint64_t id) {
    for (int i = 0; i < g_nHeld; ++i) if (g_held[i].id == id) return &g_held[i];
    if (g_nHeld == 48) return nullptr;
    Held& h = g_held[g_nHeld];
    h.id = id; h.hc = CallCreateRef(id);
    if (!h.hc) return nullptr;
    ++g_nHeld;
    Log("held: reference on %llX -> container %08X (object %08X)", (unsigned long long)id, h.hc, HcObject(h.hc));
    return &h;
}
uint32_t ObjectOf(uint64_t id, uint64_t loadId) {
    Held* h = HeldOf(id);
    if (!h) return 0;
    uint32_t o = HcObject(h->hc);
    if (o) return o;
    if (loadId && g_loadAsk) {
        Held* l = HeldOf(loadId);
        if (l && !l->asked && !HcObject(l->hc)) {
            l->asked = true;
            bool ok = CallLoad(loadId, &l->hc);
            Log("load asked for datafile %llX (for %llX): %s", (unsigned long long)loadId, (unsigned long long)id, ok ? "queued" : "EXCEPTION");
        }
    }
    return 0;
}

uint32_t VisualOf(uint32_t ent) {
    uint32_t arr = 0; uint16_t n = 0;
    if (!ent || !Rd(ent + 0x60, arr) || !arr || !Rd(ent + 0x66, n) || n > 96) return 0;
    for (uint16_t i = 0; i < n; ++i) { uint32_t c = RdOr<uint32_t>(arr + 4u * i, 0); if (c && RdOr<uint32_t>(c, 0) == kVisualVt) return c; }
    return 0;
}
void DescribeVisual(const char* tag, uint32_t ent) {
    const uint32_t v = VisualOf(ent);
    const uint32_t hc = v ? RdOr<uint32_t>(v + 0xC, 0) : 0, o = HcObject(hc);
    Log("%s: entity %08X visual %08X  +0xC container %08X id %llX object %08X vtable %08X  +0x10 %08X", tag, ent, v, hc,
        (unsigned long long)HcId(hc), o, RdOr<uint32_t>(o, 0), v ? RdOr<uint32_t>(v + 0x10, 0) : 0);
}
// The handle assignment by hand, as co-op engine/gear does since run s18: there the engine's handle copy sub_A2D870
// faulted in its duplication-scope record (sub_A2AA00). New container's count (+8, low 24 bits) up, old one's down,
// never to zero by us (a container at 0 would need sub_A0C160: at worst a leak).
bool CallHandleCopy(uint32_t dst, uint32_t* src) {
    __try {
        const uint32_t nh = *src;
        if (!nh) return false;
        InterlockedIncrement((volatile LONG*)(uintptr_t)(nh + 8));
        const uint32_t oh = (uint32_t)InterlockedExchange((volatile LONG*)(uintptr_t)dst, (LONG)nh);
        if (oh && (*(volatile uint32_t*)(uintptr_t)(oh + 8) & 0xFFFFFFu) > 1) InterlockedDecrement((volatile LONG*)(uintptr_t)(oh + 8));
        return true;
    } __except (1) { return false; }
}
bool CallSetHidden(uint32_t ent, bool h) {
    __try { ((void(__fastcall*)(uint32_t, void*, int))kSetHidden)(ent, nullptr, h ? 1 : 0); return true; } __except (1) { return false; }
}

struct Swap {
    const char* name; int slot; uint64_t meshId, loadId; int toggleHidden;
    int state = 0;            // 0 idle, 1 waiting for the weapon + mesh, 2 done
    int ticks = 0;
    uint32_t ent = 0, visual = 0, origHc = 0;   // origHc: a reference of ours on the original object, for the restore
};
Swap g_tom{"tomahawk", 9, 0, 0, 1}, g_bow{"bow", 18, 0, 0, 1};
// machete style (fight type 2) draws Edward's LEFT sword (WeaponType 8, slot 6) alone; this puts the machete mesh on it.
Swap g_mlook{"machete-look", 8, 0, 0, 1};

void TickSwap(Swap& s) {
    if (s.state != 1) return;
    if (++s.ticks % 15) return;   // twice a second
    const uint32_t h = PlayerHuman();
    const uint32_t e = h ? HumanSlot(h, s.slot) : 0;
    if (!e) { if (s.ticks > 30 * 60) { Log("%s swap: slot %d empty for 60 s - dropped", s.name, s.slot); s.state = 0; } return; }
    const uint32_t mesh = ObjectOf(s.meshId, s.loadId);
    if (!mesh) {
        if (s.ticks % 150 == 0) Log("%s swap: waiting for %llX (loaded: no, LoadAsk=%d, datafile %llX)", s.name, (unsigned long long)s.meshId, g_loadAsk, (unsigned long long)s.loadId);
        if (s.ticks > 30 * 60) { Log("%s swap: %llX never loaded - dropped (the weapon keeps its own look)", s.name, (unsigned long long)s.meshId); s.state = 0; }
        return;
    }
    const uint32_t v = VisualOf(e);
    if (!v) { Log("%s swap: entity %08X has no Visual", s.name, e); s.state = 0; return; }
    DescribeVisual("before swap", e);
    const uint32_t cur = RdOr<uint32_t>(v + 0xC, 0);
    const uint32_t curObj = HcObject(cur);
    Log("%s swap: new object %08X vtable %08X; current object vtable %08X%s", s.name, mesh, RdOr<uint32_t>(mesh, 0), RdOr<uint32_t>(curObj, 0),
        RdOr<uint32_t>(mesh, 0) == RdOr<uint32_t>(curObj, 0) ? " (same class)" : " (CLASS DIFFERS - may not draw)");
    s.origHc = cur; if (cur) InterlockedIncrement((volatile LONG*)(uintptr_t)(cur + 8));   // keep the original alive for the restore (count = +8 low 24 bits, co-op gear)
    Held* hd = HeldOf(s.meshId);
    uint32_t src = hd ? hd->hc : 0;
    const bool ok = src && CallHandleCopy(v + 0xC, &src);
    if (s.toggleHidden) { CallSetHidden(e, true); CallSetHidden(e, false); }
    DescribeVisual(ok ? "after swap" : "swap FAILED", e);
    s.ent = e; s.visual = v; s.state = 2;
}
void Restore(Swap& s) {
    if (s.state == 2 && s.visual && s.origHc && HumanSlot(PlayerHuman(), s.slot) == s.ent) {
        uint32_t src = s.origHc;
        CallHandleCopy(s.visual + 0xC, &src);
        if (s.toggleHidden) { CallSetHidden(s.ent, true); CallSetHidden(s.ent, false); }
        DescribeVisual("restored", s.ent);
    }
    s.state = 0; s.ent = s.visual = 0;
}

struct ExCfg { uint64_t macheteItem; int macheteType; uint64_t blowpipeItem; int tomSwap, bowSwap, bowEquip; } g_x;
}  // namespace

void ExtrasInit() {
    LoadRemap();
    g_remapNpc = IniI("General", "RemapNpcAliases", 1);
    g_loadAsk = IniI("General", "LoadAsk", 1);
    g_x.macheteItem = IniU64("Machete", "Item", 0x76816FFF9ull);
    g_x.macheteType = IniI("Machete", "WeaponType", 9);
    g_x.blowpipeItem = IniU64("Bow", "BlowpipeItem", 0x6F83746AEull);   // ACGA_DW_Blowpipe_Edwards
    g_x.tomSwap = IniI("Tomahawk", "SwapVisual", 1);
    g_x.bowSwap = IniI("Bow", "SwapVisual", 1);
    g_macheteRoute = IniI("Machete", "Route", 1);
    g_macheteLoadId = IniU64("Machete", "LoadId", 0x76816FFB8ull);
    g_blowLoadId = IniU64("Bow", "BlowpipeLoadId", 0);
    g_x.bowEquip = IniI("Bow", "Equipment", 16);
    g_tom.meshId = IniU64("Tomahawk", "MeshId", 0x1F4B39952ull);   // AC3_CHR_W_Tomahawk LODSelector (WhiteRoom datablock)
    g_tom.loadId = IniU64("Tomahawk", "LoadId", 0x2A32E22Full);    // DataBlock_WhiteRoom_MenuStart_3D
    g_tom.slot = g_x.macheteType;
    g_bow.meshId = IniU64("Bow", "MeshId", 0x43D1EA31Dull);        // UI-HudObject_Rambow_01_LOD0 (its own datafile)
    g_bow.loadId = IniU64("Bow", "LoadId", 0x43D1EA31Dull);
    g_bow.slot = IniI("Bow", "Slot", 18);
    g_mlook.meshId = IniU64("Machete", "LookMeshId", 0x76816FFF0ull);   // CHR_W_P_AvelineMachete_LOD0 (Mesh, same class as the sword mesh)
    g_mlook.loadId = IniU64("Machete", "LookLoadId", 0x76816FFB8ull);   // datafile ACGA_W_P_AvelineMachete
    g_mlook.slot = IniI("Machete", "LookWeaponType", 8);
    g_mlook.toggleHidden = g_tom.toggleHidden = g_bow.toggleHidden = IniI("General", "ToggleHiddenAfterSwap", 1);
    Log("extras: tomahawk mesh %llX (datafile %llX) swap %d | bow mesh %llX (datafile %llX) slot %d swap %d | LoadAsk %d RemapNpc %d",
        (unsigned long long)g_tom.meshId, (unsigned long long)g_tom.loadId, g_x.tomSwap, (unsigned long long)g_bow.meshId,
        (unsigned long long)g_bow.loadId, g_bow.slot, g_x.bowSwap, g_loadAsk, g_remapNpc);
}

// ---------------------------------------------------------------- machete as an entity (no item record needed)
// [L run 4] the save has no InventoryItemData for SW_Machete, so the inventory add cannot build it. Instead:
//  1. EconomicSystemSettings at [0x04E3C820] (vt 0x02729190, repository vt 0x0271CF3C at +0x3C; co-op itemtable, from
//     sub_12FA080 0x012FA15B): PlayerWeapons +0x50/+0x56, then all entities +0x48/+0x4E, InventoryItemSettingsEntity
//     {+0 HC item, +4 RefEntity, +8 HandleEntity, +0xC AlwaysLoaded}; the template = the loaded entity of the row whose
//     item id is SW_Machete. Not loaded -> ask the ini LoadId (a datafile id, ACGA_W_P_AvelineMachete) once.
//  2. sub_527BA0 thiscall(template, Entity** out) instantiates it (co-op engine/gear clone call); World::AddEntity
//     0x0070E860 thiscall(World*, Entity*) puts it in the world (deferred to the next frame).
//  3. the game's weapon pick-up sub_1D44B40 thiscall(this, Entity* weapon): [V decompile] it reads `this` only as *this
//     (= Human*: (*this)[66] = Human+0x108, (*this)[67] = the +0x10C interface vtable 0x026EB840), so `this` is a one-word
//     block holding the Human. It is what the "pick-up weapon" gadget sub_1D49600 calls on a weapon from the ground.
//     [U] that it gives a weapon the player never owned; the log shows the slots before and after.
//  4. select WeaponType 9 through sub_16A1000 (-> AssassinSelectedWeapon 10 Machete).
constexpr uintptr_t kEssGlobal = 0x04E3C820;
constexpr uint32_t kEssVt = 0x02729190, kRepoVt = 0x0271CF3C;
uint32_t EssDirect() {
    const uint32_t o = RdOr<uint32_t>(kEssGlobal, 0);
    return o && RdOr<uint32_t>(o, 0) == kEssVt && RdOr<uint32_t>(o + 0x3C, 0) == kRepoVt ? o : 0;
}
uint32_t IseOf(uint64_t item) {
    const uint32_t ess = EssDirect();
    if (!ess) return 0;
    for (uint32_t off : {0x50u, 0x48u}) {
        const uint32_t arr = RdOr<uint32_t>(ess + off, 0); const uint16_t n = RdOr<uint16_t>(ess + off + 6, 0);
        if (!arr || n > 4096) continue;
        for (uint16_t i = 0; i < n; ++i) { const uint32_t ise = RdOr<uint32_t>(arr + 4u * i, 0); if (ise && HcId(RdOr<uint32_t>(ise, 0)) == item) return ise; }
    }
    return 0;
}
uint32_t CallInstantiate(uint32_t tpl) {
    uint32_t out = 0;
    __try { ((int(__fastcall*)(uint32_t, void*, uint32_t*))0x00527BA0)(tpl, nullptr, &out); } __except (1) { return 0; }
    return out;
}
bool CallAddEntity(uint32_t ent) {
    __try {
        const uint32_t w = ((uint32_t(__cdecl*)())0x0054D4D0)();
        if (!w) return false;
        ((void(__fastcall*)(uint32_t, void*, uint32_t))0x0070E860)(w, nullptr, ent);
        return true;
    } __except (1) { return false; }
}
bool CallPickup(uint32_t human, uint32_t ent) {
    static uint32_t self[4];
    self[0] = human;
    __try { ((void(__fastcall*)(uint32_t*, void*, uint32_t))0x01D44B40)(self, nullptr, ent); return true; } __except (1) { return false; }
}
struct MacheteGive { int st = 0, ticks = 0; uint32_t ise = 0, made = 0; const char* why = ""; uint64_t item = 0, loadId = 0; int type = 0; bool select = true; } g_mg;
void TickMachete() {
    if (!g_mg.st) return;
    ++g_mg.ticks;
    const uint32_t h = PlayerHuman();
    if (!h) return;
    if (g_mg.st == 1) {   // template
        if (!g_mg.ise) {
            g_mg.ise = IseOf(g_mg.item);
            if (!g_mg.ise) { if (g_mg.ticks > 90) { Log("%s: item %llX not in EconomicSystemSettings (ESS %08X) - FAIL", g_mg.why, (unsigned long long)g_mg.item, EssDirect()); g_mg.st = 0; } return; }
            Log("%s: ESS %08X row %08X: ref %llX handle %llX alwaysLoaded %u", g_mg.why, EssDirect(), g_mg.ise, (unsigned long long)HcId(RdOr<uint32_t>(g_mg.ise + 4, 0)),
                (unsigned long long)HcId(RdOr<uint32_t>(g_mg.ise + 8, 0)), RdOr<uint8_t>(g_mg.ise + 0xC, 0));
        }
        uint32_t tpl = HcObject(RdOr<uint32_t>(g_mg.ise + 8, 0));
        if (!tpl) tpl = HcObject(RdOr<uint32_t>(g_mg.ise + 4, 0));
        if (!tpl && g_mg.loadId) tpl = ObjectOf(g_mg.loadId, g_mg.loadId);
        if (!tpl) { if (g_mg.ticks % 60 == 0) Log("%s: template not loaded yet (%d ticks)", g_mg.why, g_mg.ticks); if (g_mg.ticks > 30 * 30) { Log("%s: template never loaded - FAIL", g_mg.why); g_mg.st = 0; } return; }
        const uint32_t w = WeaponComp(tpl);
        Log("%s: template %08X vt %08X weaponType %d", g_mg.why, tpl, RdOr<uint32_t>(tpl, 0), w ? (int)RdOr<uint32_t>(w + 0x30, 0) : -1);
        if (!w) { Log("%s: template has no WeaponComponent - FAIL", g_mg.why); g_mg.st = 0; return; }
        g_mg.made = CallInstantiate(tpl);
        Log("%s: instantiate -> %08X (weaponType %d)", g_mg.why, g_mg.made, g_mg.made ? TypeOf(g_mg.made) : -1);
        if (!g_mg.made) { g_mg.st = 0; return; }
        Log("%s: AddEntity %s", g_mg.why, CallAddEntity(g_mg.made) ? "called" : "EXCEPTION");
        g_mg.st = 2; g_mg.ticks = 0;
    } else if (g_mg.st == 2 && g_mg.ticks >= 10) {   // in the world since the next frame
        LogStatus("before pickup");
        Log("%s: pick-up sub_1D44B40(human %08X, entity %08X) %s", g_mg.why, h, g_mg.made, CallPickup(h, g_mg.made) ? "returned" : "EXCEPTION");
        g_mg.st = 3; g_mg.ticks = 0;
    } else if (g_mg.st == 3 && g_mg.ticks >= 30) {
        LogStatus("after pickup");
        const uint32_t e = HumanSlot(h, g_mg.type);
        const int before = Selected(h);
        const bool ok = e && g_mg.select && SelectType(h, g_mg.type);
        Log("%s: weapon type %d in a slot: %08X (%s); select %s; selected %d -> %d", g_mg.why, g_mg.type, e, e ? "PASS" : "FAIL",
            !g_mg.select ? "not asked" : e ? (ok ? "called" : "EXCEPTION") : "skipped", before, Selected(h));
        g_mg.st = 0;
    }
}
bool MacheteByEntity() { return g_macheteRoute == 1; }
void GiveEntityStart(const char* why, uint64_t item, uint64_t loadId, int type, bool select) {
    if (g_mg.st) { Log("%s: giver busy", why); return; }
    const uint32_t h = PlayerHuman();
    if (h && HumanSlot(h, type)) {
        const int b = Selected(h); if (select) SelectType(h, type);
        Log("%s: Edward already holds weapon type %d: selected %d -> %d", why, type, b, Selected(h)); return;
    }
    g_mg = MacheteGive{}; g_mg.st = 1; g_mg.why = why; g_mg.item = item; g_mg.loadId = loadId; g_mg.type = type; g_mg.select = select;
    Log("==== %s: weapon type %d by entity (ESS template of item %llX -> instantiate -> pick-up)", why, type, (unsigned long long)item);
}
void LogEss() {
    const uint32_t ess = EssDirect();
    Log("---- ESS %08X: player weapons %u, entities %u", ess, ess ? RdOr<uint16_t>(ess + 0x56, 0) : 0, ess ? RdOr<uint16_t>(ess + 0x4E, 0) : 0);
    if (!ess) return;
    const uint32_t arr = RdOr<uint32_t>(ess + 0x50, 0); const uint16_t n = RdOr<uint16_t>(ess + 0x56, 0);
    for (uint16_t i = n > 40 ? n - 40 : 0; arr && i < n; ++i) {
        const uint32_t ise = RdOr<uint32_t>(arr + 4u * i, 0);
        if (!ise) continue;
        uint32_t ent = HcObject(RdOr<uint32_t>(ise + 8, 0)); if (!ent) ent = HcObject(RdOr<uint32_t>(ise + 4, 0));
        Log("  pw %3u item %llX ref %llX handle %llX always %u loaded %08X type %d", i, (unsigned long long)HcId(RdOr<uint32_t>(ise, 0)),
            (unsigned long long)HcId(RdOr<uint32_t>(ise + 4, 0)), (unsigned long long)HcId(RdOr<uint32_t>(ise + 8, 0)), RdOr<uint8_t>(ise + 0xC, 0), ent, ent ? TypeOf(ent) : -1);
    }
}
void MacheteGiveStart(const char* why) { GiveEntityStart(why, g_x.macheteItem, g_macheteLoadId, g_x.macheteType, true); }
void TomahawkStart() {
    Restore(g_bow);
    InterlockedExchange(&g_mode, 1);
    Log("==== tomahawk mode: machete + tomahawk kills%s", g_x.tomSwap ? " + tomahawk visual" : "");
    if (MacheteByEntity()) MacheteGiveStart("tomahawk"); else StartGiveAndSelect("tomahawk", g_x.macheteItem, g_x.macheteType);
    if (g_x.tomSwap) { g_tom.state = 1; g_tom.ticks = 0; }
}
void BowStart() {
    Restore(g_tom);
    InterlockedExchange(&g_mode, 2);
    const uint32_t h = PlayerHuman();
    const uint32_t e = h ? HumanSlot(h, g_bow.slot) : 0;
    Log("==== bow mode: blowpipe (slot %d: entity %08X type %d) with bow animations%s", g_bow.slot, e, e ? TypeOf(e) : -1, g_x.bowSwap ? " + bow visual" : "");
    if (!e && g_x.blowpipeItem && !GiveItem(g_x.blowpipeItem)) GiveEntityStart("bow", g_x.blowpipeItem, g_blowLoadId, g_bow.slot, false);
    if (g_x.bowEquip >= 0 && h) Log("bow: equip %d -> statechart result %d", g_x.bowEquip, SelectEquip(h, g_x.bowEquip));
    if (g_x.bowSwap) { g_bow.state = 1; g_bow.ticks = 0; }
    LogStatus("bow");
}
// game thread: run a pending look swap now (before the draw), and ask for the machete mesh early
void MacheteLookNow() { if (g_mlook.state == 1) { g_mlook.ticks = 14; TickSwap(g_mlook); } }
void MachetePreload() { if (g_mlook.meshId) ObjectOf(g_mlook.meshId, g_mlook.loadId); }
uint32_t MacheteLookEntity() { return g_mlook.state == 2 ? g_mlook.ent : 0; }
void MacheteLook(bool on) {
    if (on) { if (g_mlook.state == 0) { g_mlook.state = 1; g_mlook.ticks = 0; Log("machete look: waiting for WeaponType %d + mesh %llX", g_mlook.slot, (unsigned long long)g_mlook.meshId); } }
    else if (g_mlook.state) Restore(g_mlook);
}
void ModeOff() {
    InterlockedExchange(&g_mode, 0);
    Restore(g_tom); Restore(g_bow);
    Log("==== weapon modes off (remap off, visuals restored)");
}
void TickExtras() {
    TickMachete();
    if (JobBusy() || g_mg.st) return;
    TickSwap(g_tom);
    TickSwap(g_bow);
    TickSwap(g_mlook);
}

// called from the 0x65DCB0 hook (any thread the engine plays from); pure table lookup
uint32_t RemapAlias(uint32_t comp, uint32_t alias, uint32_t playerComp) {
    const int m = g_mode;
    if (!m || (!g_remapNpc && comp != playerComp)) return alias;
    for (int i = 0; i < g_nRows; ++i)
        if (g_rows[i].from == alias && g_rows[i].mode == m) { InterlockedIncrement(&g_remapHits); return g_rows[i].to; }
    return alias;
}
void NoteRemapFallback() { InterlockedIncrement(&g_remapFallbacks); }


// fcvis: the Visual of the player's weapon entity of WeaponType `type` (and every component vtable) to the log.
void DescribeTypeVisual(int type) {
    const uint32_t h = PlayerHuman(); const uint32_t e = h ? HumanSlot(h, type) : 0;
    if (!e) { Log("fcvis: no entity of type %d", type); return; }
    char tag[32]; sprintf_s(tag, "fcvis type %d", type);
    DescribeVisual(tag, e);
    uint32_t arr = RdOr<uint32_t>(e + 0x60, 0); uint16_t n = RdOr<uint16_t>(e + 0x66, 0);
    char line[1024]; int o = sprintf_s(line, "  components (%u):", n);
    for (uint16_t i = 0; i < n && i < 40 && o < 980; ++i) { const uint32_t cc = RdOr<uint32_t>(arr + 4u * i, 0); o += sprintf_s(line + o, sizeof line - o, " %08X:%08X", cc, RdOr<uint32_t>(cc, 0)); }
    Log("%s", line);
    const uint32_t v = VisualOf(e);
    if (v) { char l2[512]; int k = sprintf_s(l2, "  visual words:"); for (int i = 0; i < 24; ++i) k += sprintf_s(l2 + k, sizeof l2 - k, " %08X", RdOr<uint32_t>(v + 4u * i, 0)); Log("%s", l2); }
    char l3[512]; int k3 = sprintf_s(l3, "  entity words:"); for (int i = 0; i < 32; ++i) k3 += sprintf_s(l3 + k3, sizeof l3 - k3, " %08X", RdOr<uint32_t>(e + 4u * i, 0)); Log("%s", l3);
}
void HideType(int type, bool hide) {
    const uint32_t h = PlayerHuman(); const uint32_t e = h ? HumanSlot(h, type) : 0;
    Log("fchide type %d entity %08X -> %d: %s", type, e, hide ? 1 : 0, e && CallSetHidden(e, hide) ? "ok" : "FAILED");
}
// fcswap: put mesh `mesh` (already loaded) on the Visual of the player's weapon of WeaponType `type` now; type < 0 restores.
void SwapLookOnto(int type, uint64_t mesh) {
    if (type < 0) { Restore(g_mlook); return; }
    if (g_mlook.state) Restore(g_mlook);
    g_mlook.slot = type; g_mlook.meshId = mesh; g_mlook.loadId = 0; g_mlook.state = 1; g_mlook.ticks = 14; TickSwap(g_mlook);
}
// fcflag: every render entry (vtable 0x02596100) inside the Visual of WeaponType `type`: flags word (+0xC) = (f & and) | or.
void FlagTypeVisual(int type, uint32_t andm, uint32_t orm) {
    const uint32_t h = PlayerHuman(); const uint32_t e = h ? HumanSlot(h, type) : 0; const uint32_t v = VisualOf(e);
    if (!v) { Log("fcflag: type %d no visual", type); return; }
    if (type & 0x10000) { }
    extern int g_flagOff;
    if (g_flagOff >= 0) {
        const uint32_t a = v + (uint32_t)g_flagOff, f = RdOr<uint32_t>(a, 0), nf = (f & andm) | orm;
        __try { *(volatile uint32_t*)(uintptr_t)a = nf; } __except (1) {}
        Log("fcflag type %d visual %08X +%02X: %08X -> %08X", type, v, g_flagOff, f, nf);
        return;
    }
    for (int i = 0; i < 64; ++i) {
        const uint32_t a = v + 4u * i;
        if (RdOr<uint32_t>(a, 0) != 0x02596100) continue;
        const uint32_t f = RdOr<uint32_t>(a + 0xC, 0), nf = (f & andm) | orm;
        __try { *(volatile uint32_t*)(uintptr_t)(a + 0xC) = nf; } __except (1) {}
        Log("fcflag type %d visual %08X entry +%02X: flags %08X -> %08X (mesh %08X)", type, v, 4 * i, f, nf, RdOr<uint32_t>(a + 0x10, 0));
    }
}
uint32_t KitHc(uint64_t id) { Held* h = HeldOf(id); return h ? h->hc : 0; }
bool KitLoad(uint64_t id) { Held* h = HeldOf(id); return h && CallLoad(id, &h->hc); }
uint32_t KitObj(uint32_t hc) { return HcObject(hc); }
}  // namespace aw
