// AC4Healing.asi - healing for the lethal-combat playthrough (AC4BFSP.exe 1.08, imagebase 0x400000).
// Three sources, each with its own ini switch (plugins\AC4Healing.ini, re-read when it changes):
//   1. Tavern drink: the game's own tavern drink interaction runs the AIAction ActionPlayerDrink. Its execute slot is
//      swapped; a drink heals.
//   2. Campfire: standing near a campfire prop heals over time (out of combat).
//   3. Rum: O (ini [Rum] Key) drinks one rum from Edward's cargo rum (the game's own inventory item ACGA_Resource_Rum, category 44), or
//      for free when standing next to rum barrels / crates.
// Heals call the player's SetLife original 0x115ACC0 directly, so AC4Combat's NoPlayerRegen (a vtable-slot hook in
// front of it) stays on for the game's own regen. All engine calls run on the game thread (player Human update).
// Evidence: D:\AC4-HEAL\HEALING-RE.md.
#include <windows.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <math.h>
#include <stdlib.h>

// ---------------------------------------------------------------- log
static char g_dir[MAX_PATH], g_ini[MAX_PATH], g_logPath[MAX_PATH], g_propsPath[MAX_PATH];
static CRITICAL_SECTION g_logCs;
void Log(const char* fmt, ...) {
    EnterCriticalSection(&g_logCs);
    FILE* f = nullptr;
    if (fopen_s(&f, g_logPath, "a") == 0 && f) {
        SYSTEMTIME t; GetLocalTime(&t);
        fprintf(f, "%02d:%02d:%02d.%03d ", t.wHour, t.wMinute, t.wSecond, t.wMilliseconds);
        va_list a; va_start(a, fmt); vfprintf(f, fmt, a); va_end(a);
        fputc('\n', f); fclose(f);
    }
    LeaveCriticalSection(&g_logCs);
}

namespace hud { struct State { volatile LONG flasks, maxFlasks; volatile DWORD lastTick, lastChange; }; extern State g;
struct Cfg { int enabled; float x, y, scale, fadeAfter; }; extern Cfg cfg; void Start(); }

// ---------------------------------------------------------------- config
struct Cfg {
    int Enabled = 1;
    int Tavern = 1; float TavernHeal = 1.0f;                       // fraction of max life
    int Campfire = 1; float CampfireRadius = 5.0f, CampfirePerSec = 0.04f, CampfireCombatDelay = 6.0f;
    int RumKey = 0x4F; uint32_t PadDrink = 0x8100; int FlaskMax = 3; int CargoPerFlask = 0; float RumHeal = 0.5f, RumCooldown = 3.0f;
    int RumProps = 1; float RumPropRadius = 3.0f; int HurtKey = 0x49; float HurtAmount = 0.25f; int WheelRefill = 1; float WheelCooldown = 300.0f, WheelRadius = 25.0f;
    int Bottle = 1, BottleAdd = 0; uint32_t BottleBone = 0x3FB256E5; float SceneSpeed = 1.57f; int SceneMoves = 1, SceneUpper = 1; uint32_t UpperRef = 0x875FB862; uint32_t SceneAlias = 0x5265A179; float SceneSeconds = 3.1f; uint64_t SceneBlock = 0x8C7F3D31Aull;
    uint64_t BottleEntity = 0x1000E7431ull, BottlePrefer = 0x797BCB4C3ull, BottleScene = 0x8E3CEE2F3ull, SceneLoad = 0x32E21F7Full;
    int DrinkAnim = 1, AnimMoveCancel = 1; float AnimSeconds = 1.6f; uint32_t DrinkAlias = 0x8176F2F4;
    int DrunkEffect = 0; float DrunkSeconds = 20.0f;
    int ProbeOnKey = 1; float ProbeRadius = 4.0f;
    int LogHeals = 1;
};
static Cfg g_cfg;
static float IniF(const char* s, const char* k, float d) { char b[64], dd[64]; sprintf_s(dd, "%g", d); GetPrivateProfileStringA(s, k, dd, b, sizeof b, g_ini); return (float)atof(b); }
static int IniI(const char* s, const char* k, int d) { char b[64], dd[64]; sprintf_s(dd, "%d", d); GetPrivateProfileStringA(s, k, dd, b, sizeof b, g_ini); return (int)strtol(b, nullptr, 0); }
static void LoadCfg() {
    Cfg c;
    c.Enabled = IniI("General", "Enabled", 1);
    c.LogHeals = IniI("General", "LogHeals", 1);
    c.Tavern = IniI("Tavern", "Enabled", 1);
    c.TavernHeal = IniF("Tavern", "Heal", 1.0f);
    c.Campfire = IniI("Campfire", "Enabled", 1);
    c.CampfireRadius = IniF("Campfire", "Radius", 5.0f);
    c.CampfirePerSec = IniF("Campfire", "HealPerSecond", 0.04f);
    c.CampfireCombatDelay = IniF("Campfire", "DelayAfterHit", 6.0f);
    c.RumKey = IniI("Rum", "Key", 0x4F);   // O: H is Community Patches Cheats ToggleHood
    c.PadDrink = (uint32_t)IniI("Rum", "PadDrink", 0x8100);   // XInput button mask, all bits held (0x8100 = LB+Y; D-pad = inventory, krys)
    c.FlaskMax = IniI("Rum", "Flasks", 3);
    c.CargoPerFlask = IniI("Rum", "CargoPerFlask", 0);
    c.RumHeal = IniF("Rum", "Heal", 0.5f);
    c.RumCooldown = IniF("Rum", "Cooldown", 3.0f);
    c.RumProps = IniI("Rum", "BarrelsRefill", 1);
    c.RumPropRadius = IniF("Rum", "BarrelRadius", 3.0f);
    c.HurtKey = IniI("Test", "HurtKey", 0x49);   // I
    c.HurtAmount = IniF("Test", "HurtAmount", 0.25f);
    c.WheelRefill = IniI("Rum", "WheelRefill", 1);
    c.WheelCooldown = IniF("Rum", "WheelCooldown", 300.0f);
    c.WheelRadius = IniF("Rum", "WheelRadius", 25.0f);
    c.DrinkAnim = IniI("Rum", "Animation", 1);
    c.AnimSeconds = IniF("Rum", "AnimSeconds", 1.6f);
    c.AnimMoveCancel = IniI("Rum", "AnimMoveCancel", 1);
    c.Bottle = IniI("Rum", "Bottle", 1);
    c.SceneMoves = IniI("Rum", "SceneMoves", 1);
    c.SceneUpper = IniI("Rum", "SceneUpper", 1);
    c.SceneSpeed = IniF("Rum", "SceneSpeed", 1.57f);
    c.SceneSeconds = IniF("Rum", "SceneSeconds", 3.1f);
    { char b[40]; GetPrivateProfileStringA("Rum", "SceneAlias", "0x5265A179", b, sizeof b, g_ini); c.SceneAlias = strtoul(b, nullptr, 0);
      GetPrivateProfileStringA("Rum", "SceneBlock", "0x8C7F3D31A", b, sizeof b, g_ini); c.SceneBlock = _strtoui64(b, nullptr, 0); }
    c.BottleAdd = IniI("Rum", "BottleAdd", 0);
    { char b[40]; GetPrivateProfileStringA("Rum", "BottleBone", "0x3FB256E5", b, sizeof b, g_ini); c.BottleBone = strtoul(b, nullptr, 0);
      GetPrivateProfileStringA("Rum", "BottleEntity", "0x1000E7431", b, sizeof b, g_ini); c.BottleEntity = _strtoui64(b, nullptr, 0);
      GetPrivateProfileStringA("Rum", "BottlePrefer", "0x797BCB4C3", b, sizeof b, g_ini); c.BottlePrefer = _strtoui64(b, nullptr, 0);
      GetPrivateProfileStringA("Rum", "BottleScene", "0x8E3CEE2F3", b, sizeof b, g_ini); c.BottleScene = _strtoui64(b, nullptr, 0);
      GetPrivateProfileStringA("Rum", "SceneLoad", "0x32E21F7F", b, sizeof b, g_ini); c.SceneLoad = _strtoui64(b, nullptr, 0); }
    { char b[32]; GetPrivateProfileStringA("Rum", "AnimAlias", "0x8176F2F4", b, sizeof b, g_ini); c.DrinkAlias = strtoul(b, nullptr, 0); }
    c.DrunkEffect = IniI("Rum", "DrunkEffect", 0);
    c.DrunkSeconds = IniF("Rum", "DrunkSeconds", 20.0f);
    c.ProbeOnKey = IniI("Rum", "ProbeOnKey", 1);
    c.ProbeRadius = IniF("Rum", "ProbeRadius", 4.0f);
    g_cfg = c;
    hud::cfg.enabled = IniI("Hud", "Enabled", 1);
    hud::cfg.x = IniF("Hud", "X", 0.123f); hud::cfg.y = IniF("Hud", "Y", 0.122f);
    hud::cfg.scale = IniF("Hud", "Scale", 0.9f); hud::cfg.fadeAfter = IniF("Hud", "FadeAfter", 0.0f);
    hud::g.maxFlasks = c.FlaskMax;
    Log("ini: Enabled=%d | Tavern=%d heal %.2f | Campfire=%d r %.1f %.3f/s delay %.1f | RumKey=0x%X flasks=%d cargo/flask=%d heal %.2f cd %.1f barrels=%d r %.1f drunk=%d %.0fs probe=%d r %.1f",
        c.Enabled, c.Tavern, c.TavernHeal, c.Campfire, c.CampfireRadius, c.CampfirePerSec, c.CampfireCombatDelay, c.RumKey,
        c.FlaskMax, c.CargoPerFlask, c.RumHeal, c.RumCooldown, c.RumProps, c.RumPropRadius, c.DrunkEffect, c.DrunkSeconds, c.ProbeOnKey, c.ProbeRadius);
}
static FILETIME g_iniTime;
static bool IniChanged() {
    WIN32_FILE_ATTRIBUTE_DATA a;
    if (!GetFileAttributesExA(g_ini, GetFileExInfoStandard, &a)) return false;
    if (CompareFileTime(&a.ftLastWriteTime, &g_iniTime) == 0) return false;
    g_iniTime = a.ftLastWriteTime; return true;
}

// ---------------------------------------------------------------- props (Visual mesh ids)
struct Prop { uint64_t id; char role; };   // 'f' fire, 'r' rum
static Prop g_props[512]; static int g_nProps = 0;
static void LoadProps() {
    g_nProps = 0;
    FILE* f = nullptr;
    if (fopen_s(&f, g_propsPath, "rb") != 0 || !f) { Log("props: %s missing (campfire / barrel detection off)", g_propsPath); return; }
    char line[256];
    while (fgets(line, sizeof line, f) && g_nProps < 512) {
        if (line[0] == ';' || line[0] == '#') continue;
        char role[16] = {0}; unsigned long long id = 0;
        if (sscanf_s(line, "%llx %15s", &id, role, (unsigned)sizeof role) != 2 || !id) continue;
        g_props[g_nProps].id = id; g_props[g_nProps].role = role[0] == 'f' ? 'f' : role[0] == 'r' ? 'r' : 0;
        if (g_props[g_nProps].role) ++g_nProps;
    }
    fclose(f);
    Log("props: %d rows", g_nProps);
}
static char RoleOf(uint64_t id) { for (int i = 0; i < g_nProps; ++i) if (g_props[i].id == id) return g_props[i].role; return 0; }

// ---------------------------------------------------------------- memory helpers
template <class T> static T RdOr(uintptr_t a, T d) { __try { return *(const T*)a; } __except (1) { return d; } }
static bool BytesAre(uintptr_t a, const uint8_t* b, size_t n) { __try { return memcmp((void*)a, b, n) == 0; } __except (1) { return false; } }
static uint64_t HcId(uint32_t hc) { return hc ? ((uint64_t)RdOr<uint32_t>(hc + 0x10, 0) << 32) | RdOr<uint32_t>(hc + 0xC, 0) : 0; }

// ---------------------------------------------------------------- engine (addresses: HEALING-RE.md)
constexpr uintptr_t kGetWorld = 0x0054D4D0;      // cdecl() -> World*
constexpr uintptr_t kWorldPlayer = 0x0070E810;   // thiscall(World*) -> player entity
constexpr uintptr_t kGetHuman = 0x013905A0;      // cdecl(entity) -> Human
constexpr uintptr_t kGetAI = 0x006F5F70;         // cdecl(entity) -> AI ( *(e+0xE8) ? *(*(e+0xE8)+0x1C) : 0 )
constexpr uintptr_t kSetLife = 0x0115ACC0;       // CSrvPlayerHealth SetLife, thiscall(health, int) retn 4
constexpr uint32_t  kPlayerHealthVt = 0x0269BBF8;
constexpr uintptr_t kInvCount = 0x019DB9B0;      // thiscall(&ai, category, int* out) retn 8
constexpr uintptr_t kInvRemove = 0x019DB5C0;     // thiscall(&ai, count, category, 0, 0, 1) retn 14h, 0 = done
constexpr uintptr_t kDrunkOn = 0x01952F00;       // thiscall(&ai) - event 0x4E24A04 (ActionPlayerDrink flag 0)
constexpr uintptr_t kDrunkOff = 0x01952F80;      // thiscall(&ai) - event 0x4E24A08 (flag 1; also the mission reset)
constexpr uint32_t  kVisualVt = 0x01E7F568;
constexpr int kRumCategory = 44;                 // ACGA_Resource_Rum Categorization {44, 0}; telemetry "CARGORUM" reads 44

static uint32_t CallGetPlayer() {
    __try { const uint32_t w = ((uint32_t(__cdecl*)())kGetWorld)(); return w ? ((uint32_t(__fastcall*)(uint32_t, void*))kWorldPlayer)(w, nullptr) : 0; }
    __except (1) { return 0; }
}
static uint32_t CallGetHuman(uint32_t e) { __try { return e ? ((uint32_t(__cdecl*)(uint32_t))kGetHuman)(e) : 0; } __except (1) { return 0; } }
static uint32_t CallGetAI(uint32_t e) { __try { return e ? ((uint32_t(__cdecl*)(uint32_t))kGetAI)(e) : 0; } __except (1) { return 0; } }
static uint32_t FindPlayerHealth(uint32_t ai) {
    if (!ai) return 0;
    const uint32_t arr = RdOr<uint32_t>(ai + 0x70, 0); const uint16_t n = RdOr<uint16_t>(ai + 0x76, 0);
    if (!arr || n == 0 || n > 64) return 0;
    for (uint16_t k = 0; k < n; ++k) { const uint32_t s = RdOr<uint32_t>(arr + 4u * k, 0); if (s && RdOr<uint32_t>(s, 0) == kPlayerHealthVt) return s; }
    return 0;
}
static int Life(uint32_t h) { return RdOr<int16_t>(h + 0x5C, 0); }
static int MaxLife(uint32_t h) { return RdOr<int16_t>(h + 0x5E, 0); }
static bool CallSetLife(uint32_t h, int v) { __try { ((int(__fastcall*)(uint32_t, void*, int))kSetLife)(h, nullptr, v); return true; } __except (1) { return false; } }
static int RumCount(uint32_t ai) {
    uint32_t a = ai; int out = 0;
    __try { ((int(__fastcall*)(uint32_t*, void*, int, int*))kInvCount)(&a, nullptr, kRumCategory, &out); } __except (1) { return -1; }
    return out;
}
static int RumRemove(uint32_t ai, int n) {
    uint32_t a = ai;
    __try { return ((int(__fastcall*)(uint32_t*, void*, int, int, int, int, int))kInvRemove)(&a, nullptr, n, kRumCategory, 0, 0, 1); } __except (1) { return -2; }
}
static bool CallDrunk(uint32_t ai, bool on) {
    uint32_t a = ai;
    __try { ((int(__fastcall*)(uint32_t*, void*))(on ? kDrunkOn : kDrunkOff))(&a, nullptr); return true; } __except (1) { return false; }
}
static bool EntPos(uint32_t e, float p[3]) {
    __try { memcpy(p, (const void*)(e + 0x40), 12); } __except (1) { return false; }
    return isfinite(p[0]) && isfinite(p[1]) && isfinite(p[2]);
}
static uint32_t VisualOf(uint32_t e) {
    const uint32_t arr = RdOr<uint32_t>(e + 0x60, 0); const uint16_t n = RdOr<uint16_t>(e + 0x66, 0);
    if (!arr || n > 96) return 0;
    for (uint16_t i = 0; i < n; ++i) { const uint32_t c = RdOr<uint32_t>(arr + 4u * i, 0); if (c && RdOr<uint32_t>(c, 0) == kVisualVt) return c; }
    return 0;
}

// ---------------------------------------------------------------- world scan
struct ScanResult { float fireD = -1, rumD = -1; int scanned = 0; };
struct Near { float d; uint32_t e; uint64_t id; };
// Walks World +0x7C EntityManager -> +0x80 entity array (HandleContainer*; +0 = object), size +0x84.
static ScanResult Scan(uint32_t player, const float pp[3], float radius, Near* probe, int* nProbe, float probeR) {
    ScanResult r;
    const uint32_t w = ((uint32_t(__cdecl*)())kGetWorld)();
    if (!w) return r;
    const uint32_t list = RdOr<uint32_t>(w + 0x80, 0); int n = RdOr<int>(w + 0x84, 0);
    if (!list || n <= 0) return r;
    if (n > 60000) n = 60000;
    const float r2 = radius * radius, pr2 = probeR * probeR;
    int np = 0;
    for (int i = 0; i < n; ++i) {
        const uint32_t hc = RdOr<uint32_t>(list + 4u * i, 0); if (!hc) continue;
        const uint32_t e = RdOr<uint32_t>(hc, 0); if (!e || e == player) continue;
        float p[3]; if (!EntPos(e, p)) continue;
        const float dx = p[0] - pp[0], dy = p[1] - pp[1], dz = p[2] - pp[2], d2 = dx * dx + dy * dy + dz * dz;
        if (d2 > r2 && (!probe || d2 > pr2)) continue;
        ++r.scanned;
        const uint32_t v = VisualOf(e); if (!v) continue;
        const uint64_t id = HcId(RdOr<uint32_t>(v + 0xC, 0)); if (!id) continue;
        const float d = sqrtf(d2);
        if (probe && d2 <= pr2) {
            if (np < 8) { probe[np++] = Near{d, e, id}; }
            else { int fi = 0; for (int k = 1; k < 8; ++k) if (probe[k].d > probe[fi].d) fi = k; if (d < probe[fi].d) probe[fi] = Near{d, e, id}; }
        }
        if (d2 > r2) continue;
        const char role = RoleOf(id);
        if (role == 'f' && (r.fireD < 0 || d < r.fireD)) r.fireD = d;
        if (role == 'r' && (r.rumD < 0 || d < r.rumD)) r.rumD = d;
    }
    if (nProbe) *nProbe = np;
    return r;
}

// ---------------------------------------------------------------- 1. tavern drink: ActionPlayerDrink execute slot
// vtable 0x026D87A0 (class info 0x029B1D78 "ActionPlayerDrink", base AIAction), slot 22 at 0x026D87F8 = 0x015C5170
// thiscall(action) retn: world handle *(this+0xC) -> player -> AI; byte +0x20 == 0 -> 0x1952F00 else 0x1952F80.
constexpr uintptr_t kDrinkSlot = 0x026D87F8, kDrinkExec = 0x015C5170;
typedef void(__fastcall* ExecFn)(uint32_t, void*);
static volatile LONG g_tavernPending = 0, g_nDrinkActions = 0;
static void __fastcall HkDrinkExec(uint32_t self, void* edx) {
    const uint8_t flag = RdOr<uint8_t>(self + 0x20, 0xFF);
    InterlockedIncrement(&g_nDrinkActions);
    Log("tavern drink action %08X flag %u%s", self, flag, flag == 0 ? " -> heal queued" : "");
    if (flag == 0) InterlockedExchange(&g_tavernPending, 1);
    ((ExecFn)kDrinkExec)(self, edx);
}
static bool InstallDrinkSlot() {
    if (RdOr<uint32_t>(kDrinkSlot, 0) == (uint32_t)(uintptr_t)&HkDrinkExec) return true;
    if (RdOr<uint32_t>(kDrinkSlot, 0) != kDrinkExec) { Log("SLOT FAIL ActionPlayerDrink @%08X holds %08X (want %08X)", (unsigned)kDrinkSlot, RdOr<uint32_t>(kDrinkSlot, 0), (unsigned)kDrinkExec); return false; }
    DWORD old;
    if (!VirtualProtect((void*)kDrinkSlot, 4, PAGE_READWRITE, &old)) return false;
    *(uint32_t*)kDrinkSlot = (uint32_t)(uintptr_t)&HkDrinkExec;
    VirtualProtect((void*)kDrinkSlot, 4, old, &old);
    Log("slot ok ActionPlayerDrink @%08X", (unsigned)kDrinkSlot);
    return true;
}

// ---------------------------------------------------------------- 3c. refill at the Jackdaw's wheel
// 0x11FE840 thiscall(GcLShip, char flag) retn 4 = take (1) / leave (0) the helm: writes GcLShip+0x39A only when it changes
// (co-op evidence helm-state-2026-11-21 + IDA here). GcLShip+0xA4 = the ship entity. Hook: 6-byte inline
// (55 8B EC 8B 45 08, no relative operands) -> trampoline. Only a 0 -> 1 change is queued; the tick checks that the
// player stands within WheelRadius of that ship entity.
constexpr uintptr_t kHelmSet = 0x011FE840;
static const uint8_t kHelmBytes[6] = {0x55, 0x8B, 0xEC, 0x8B, 0x45, 0x08};
typedef int(__fastcall* HelmFn)(uint32_t, void*, int);
static HelmFn oHelmSet = nullptr;
static volatile LONG g_helmShipEnt = 0;
static int __fastcall HkHelmSet(uint32_t gcl, void* edx, int flag) {
    if ((uint8_t)flag == 1 && RdOr<uint8_t>(gcl + 0x39A, 1) == 0) InterlockedExchange(&g_helmShipEnt, (LONG)RdOr<uint32_t>(gcl + 0xA4, 0));
    return oHelmSet(gcl, edx, flag);
}
static bool InstallHelmHook() {
    if (!BytesAre(kHelmSet, kHelmBytes, 6)) { Log("HOOK FAIL HelmSet @%08X (bytes differ)", (unsigned)kHelmSet); return false; }
    uint8_t* tr = (uint8_t*)VirtualAlloc(nullptr, 16, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!tr) return false;
    memcpy(tr, (void*)kHelmSet, 6); tr[6] = 0xE9; *(int32_t*)(tr + 7) = (int32_t)((kHelmSet + 6) - ((uintptr_t)tr + 11));
    oHelmSet = (HelmFn)tr;
    DWORD old; VirtualProtect((void*)kHelmSet, 6, PAGE_EXECUTE_READWRITE, &old);
    uint8_t* p = (uint8_t*)kHelmSet; p[0] = 0xE9; *(int32_t*)(p + 1) = (int32_t)((uintptr_t)&HkHelmSet - (kHelmSet + 5)); p[5] = 0x90;
    VirtualProtect((void*)kHelmSet, 6, old, &old); FlushInstructionCache(GetCurrentProcess(), (void*)kHelmSet, 6);
    Log("hook ok HelmSet @%08X", (unsigned)kHelmSet);
    return true;
}

// ---------------------------------------------------------------- game-thread tick
static volatile uint32_t g_playerHuman = 0;
static volatile DWORD g_lastResolve = 0;
static volatile LONG g_inTick = 0;
static uint32_t g_player = 0, g_ai = 0, g_hp = 0;
static int g_lastLife = 0; static DWORD g_lastHitAt = 0, g_lastTick = 0, g_lastScan = 0, g_lastDrink = 0, g_drunkUntil = 0, g_lastIni = 0;
static float g_fireAcc = 0, g_fireD = -1, g_rumD = -1; static bool g_hurtDown = false, g_keyDown = false, g_drunk = false;
static LONG g_nHeal = 0; static DWORD g_lastWheelRefill = 0;

static bool GameFocused() {
    HWND f = GetForegroundWindow(); DWORD pid = 0;
    if (f) GetWindowThreadProcessId(f, &pid);
    return pid == GetCurrentProcessId();
}
// Drink animation = the game's own ActivityPlayAnimation start / stop sequences (0x161C990 / 0x15DDBE0), as ported and
// run live by AC4Anims (D:\AC4-RE\anims\src\ac4anims.cpp ActivityStart / ActivityStop, README F3 row). Plain
// 0x6625D0 left Edward stuck in the last pose (krys 2026-12-14); the stop sequence hands him back to normal behaviour.
namespace anim {
#define VF(obj, off) ((*(void***)(obj))[(off) / 4])
typedef void* (__fastcall* BhvOfFn)(void*, void*);
typedef void (__cdecl* HollyFn)(void*, char);
typedef void* (__thiscall* GetIFn)(void*, int);
typedef uint8_t (__thiscall* B0Fn)(void*);
typedef uint8_t (__thiscall* B1Fn)(void*, int);
typedef int (__thiscall* V0Fn)(void*);
typedef int (__thiscall* V1Fn)(void*, int);
typedef int (__thiscall* Play14Fn)(void*, uint32_t, int, int, int, void*, int, int, void*, int, int, int, int, int, int);
typedef int (__fastcall* PlayAliasFn)(void*, void*, uint32_t, int, int, int, int);
static void* Bhv(void* ent) { void* x = ((BhvOfFn)0x5220D0)(ent, 0); return x ? *(void**)((uint8_t*)x + 0x24) : 0; }
static void* Inter(void* bhv, int id) { return ((GetIFn)VF(bhv, 0x48))(bhv, id); }
static int Start(uint32_t ent, uint32_t alias, const char** path) {
    *path = "none";
    void* bhv = Bhv((void*)ent);
    if (!bhv) { *path = "no behaviour"; return 0; }
    void* i73 = Inter(bhv, 0x49);
    int r = 0;
    if (i73) {
        void* i17 = Inter(bhv, 0x11);
        if (i17) ((V1Fn)VF(i17, 0xBD8))(i17, 0);
        if (((B1Fn)VF(i73, 0))(i73, 1)) { r = ((Play14Fn)VF(i73, 4))(i73, alias, 1, 1, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0); *path = "A"; }
        else *path = "A refused";
        ((HollyFn)0x144E960)(bhv, 1);
    } else if (void* i112 = Inter(bhv, 0x70)) {
        if (((B0Fn)VF(i112, 0))(i112)) {
            ((V0Fn)VF(i112, 4))(i112);
            const uint32_t comp = ((uint32_t(__fastcall*)(uint32_t, void*, uint32_t))0x005200C0)(ent, nullptr, *(uint32_t*)0x0278480C);
            r = comp ? ((PlayAliasFn)0x6625D0)((void*)comp, 0, alias, 0x0B, 0, 0xFFFF, 3) : 0; *path = "B";
        } else *path = "B refused";
        ((HollyFn)0x144E960)(bhv, 1);
    } else *path = "no 0x49/0x70";
    if (void* i92 = Inter(bhv, 0x5C)) ((V1Fn)VF(i92, 0x34))(i92, 0);
    return r;
}
static void Stop(uint32_t ent, const char** path) {
    *path = "none";
    void* bhv = Bhv((void*)ent);
    if (!bhv) { *path = "no behaviour"; return; }
    if (void* i73 = Inter(bhv, 0x49)) {
        if (void* i17 = Inter(bhv, 0x11)) ((V1Fn)VF(i17, 0xBD8))(i17, 1);
        if (((B1Fn)VF(i73, 0x18))(i73, 0)) ((V0Fn)VF(i73, 0x1C))(i73);
        *path = "A";
    } else if (void* i112 = Inter(bhv, 0x70)) { if (((B0Fn)VF(i112, 8))(i112)) ((V0Fn)VF(i112, 0xC))(i112); *path = "B"; }
    ((HollyFn)0x144E960)(bhv, 0);
}
#undef VF
}  // namespace anim
static uint32_t g_animEnt = 0; static DWORD g_animStopAt = 0; static float g_animSecs = 1.6f; static bool g_animUpper = false;

static void Heal(float frac, const char* why) {
    if (!g_hp || RdOr<uint32_t>(g_hp, 0) != kPlayerHealthVt) return;
    const int life = Life(g_hp), mx = MaxLife(g_hp);
    if (life <= 0 || mx <= 0 || life >= mx) { if (g_cfg.LogHeals) Log("heal %s: skipped (life %d / %d)", why, life, mx); return; }
    int add = (int)ceilf(frac * mx); if (add < 1) add = 1;
    const int nl = life + add > mx ? mx : life + add;
    const bool ok = CallSetLife(g_hp, nl);
    g_lastLife = Life(g_hp);
    ++g_nHeal;
    if (g_cfg.LogHeals) Log("heal %s: life %d -> %d (max %d)%s", why, life, g_lastLife, mx, ok ? "" : " EXCEPTION");
}
// Rum flasks: Edward carries a few (ini Flasks). The rum key (O) drinks one. Refills: rum barrels / crates (the key next to them fills
// every flask), a tavern drink (fills every flask), and optionally cargo rum (CargoPerFlask > 0: the key with no flask left
// fills one flask for that many cargo rum). The count is kept in plugins\AC4Healing.state.
static char g_statePath[MAX_PATH];
static int g_flasks = -1;
static void SaveFlasks() { hud::g.flasks = g_flasks; hud::g.lastChange = GetTickCount(); char b[16]; sprintf_s(b, "%d", g_flasks); WritePrivateProfileStringA("Flasks", "Count", b, g_statePath); }
static void LoadFlasks() { g_flasks = GetPrivateProfileIntA("Flasks", "Count", g_cfg.FlaskMax, g_statePath); if (g_flasks > g_cfg.FlaskMax) g_flasks = g_cfg.FlaskMax; hud::g.flasks = g_flasks; hud::g.lastChange = GetTickCount(); Log("flasks: %d / %d", g_flasks, g_cfg.FlaskMax); }
static void RefillFlasks(const char* why) {
    if (g_flasks < g_cfg.FlaskMax) { Log("flasks refilled (%s): %d -> %d", why, g_flasks, g_cfg.FlaskMax); g_flasks = g_cfg.FlaskMax; SaveFlasks(); MessageBeep(MB_ICONASTERISK); }
}
// ---------------------------------------------------------------- bottle in hand
// Model: TPL_Props_Bottle (Entity 0x1000E7431, DataPC entry 51 "Game Bootstrap Settings", resident from boot; crowd-life
// prop, CrowdLifeProp_AlwaysUnlocked_Bottle). Reached through our reference 0xA0BE50(HandleMgr 0x4DD5FA0, id); NO loader call. Copy: 0x527BA0 (Instantiate), world add
// 0x70E860, removed with 0x70E880 (objsdk, live 8/8). Hand attach = the game's own sequence in sub_19064C0 [V disasm]:
// comp = 0x5220C0(character); 0x4234A0(comp, &bone, hash); valid = 0x49DAD0(&bone); arg = 0x4D4D10(copy of bone ref,
// 16 B on the stack); 0x6352C0(item, arg, &identity, 0, 0, 1) (callee destroys arg); 0x16A8F70(&bone) releases ours.
// Bones: 0xA9611103 LeftHand_Weapon_Ref, 0x3FB256E5 RightHand_Weapon_Ref (crc32, AC4Tweaker dictionary).
namespace bottle {
struct Arg16 { uint32_t d[4]; };
static uint32_t g_ent = 0; static bool g_asked = false;
__declspec(align(16)) static float g_ident[16] = {1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1};
static uint32_t HcObj(uint32_t hc) { if (!hc) return 0; uint32_t o = RdOr<uint32_t>(hc, 0); int32_t f = (int32_t)RdOr<uint32_t>(hc + 8, 0); return o & (uint32_t)(f >> 31); }
static uint32_t CreateRef(uint64_t id) { __try { return ((uint32_t(__thiscall*)(void*, uint32_t, uint32_t, void*))0x00A0BE50)((void*)0x04DD5FA0, (uint32_t)id, (uint32_t)(id >> 32), nullptr); } __except (1) { return 0; } }
// Candidates in order: the textured crowd-life bottle CHR_CWL_OnionBottle_01A (0x797BCB4C3, CaribbeanSea forge) only
// when something else already loaded it (tavern drinkers), else BottleEntity (TPL_Props_Bottle 0x1000E7431, resident from
// boot, renders untextured white [live 2026-12-14]). Never a loader call (0xA2A6C0 hung the game, 2026-12-14).
static uint64_t g_ids[3]; static uint32_t g_refs[3]; static uint64_t g_lastId = 0;
static uint32_t Template() {
    g_ids[0] = g_cfg.BottleScene; g_ids[1] = g_cfg.BottlePrefer; g_ids[2] = g_cfg.BottleEntity;
    for (int i = 0; i < 3; ++i) {
        if (!g_ids[i]) continue;
        if (!g_refs[i]) g_refs[i] = CreateRef(g_ids[i]);
        if (const uint32_t o = HcObj(g_refs[i])) {
            if (g_lastId != g_ids[i]) { g_lastId = g_ids[i]; Log("bottle: using template %llX (%08X)", (unsigned long long)g_ids[i], o); }
            return o;
        }
    }
    if (!g_asked) { g_asked = true; Log("bottle: no bottle template in memory - bottle skipped until one is"); }
    return 0;
}
static int Attach(uint32_t item, uint32_t ch, uint32_t bone) {
    __try {
        const uint32_t comp = ((uint32_t(__thiscall*)(uint32_t))0x005220C0)(ch);
        if (!comp) return -2;
        uint32_t ref[2] = {};   // bone ref: ptr + index byte at +4 (ctor 0x49DA40) = 8 bytes
        ((void(__thiscall*)(uint32_t, uint32_t*, uint32_t))0x004234A0)(comp, ref, bone);
        int r = -3;
        if (((char(__thiscall*)(uint32_t*))0x0049DAD0)(ref)) {
            Arg16 a = {};
            ((void(__thiscall*)(Arg16*, uint32_t*))0x004D4D10)(&a, ref);
            ((void(__thiscall*)(uint32_t, Arg16, void*, int, int, int))0x006352C0)(item, a, g_ident, 0, 0, 1);
            r = 1;
        }
        ((void(__thiscall*)(uint32_t*))0x016A8F70)(ref);
        return r;
    } __except (1) { return -1; }
}
static void Show(uint32_t ch) {
    if (g_ent) return;
    const uint32_t tpl = Template();
    if (!tpl) { Log("bottle: model not loaded yet"); return; }
    uint32_t e = 0; int add = 0;
    __try { ((int(__thiscall*)(uint32_t, uint32_t*))0x00527BA0)(tpl, &e); } __except (1) { e = 0; }
    if (!e) { Log("bottle: copy failed"); return; }
    // Same order as the game's sub_19064C0 [V disasm]: copy, attach (queued on the global world-op queue dword_2AC17A0,
    // ring +120), then switch off the copy's component of type 0x7357E0() (sub_5281A0 get; 0x735890 active? -> 0x738AB0(0);
    // byte +0x155 = 0). The game adds nothing to the world itself. Run 1 (world add BEFORE attach, component left on):
    // the bottle snapped to the hand once and then stayed there in the world, and RemoveEntity did not take it away.
    const int at = Attach(e, ch, g_cfg.BottleBone);
    int phys = 0;
    __try {
        const uint32_t type = ((uint32_t(__cdecl*)())0x007357E0)();
        const uint32_t c = ((uint32_t(__thiscall*)(uint32_t, uint32_t))0x005281A0)(e, type);
        if (c) { phys = 1; if (((char(__thiscall*)(uint32_t))0x00735890)(c)) { ((void(__thiscall*)(uint32_t, char))0x00738AB0)(c, 0); phys = 2; } *(uint8_t*)(c + 0x155) = 0; }
    } __except (1) { phys = -1; }
    if (g_cfg.BottleAdd) __try { const uint32_t w = ((uint32_t(__cdecl*)())0x0054D4D0)(); if (w) { ((void(__thiscall*)(uint32_t, uint32_t))0x0070E860)(w, e); add = 1; } } __except (1) { add = -1; }
    g_ent = e;
    Log("bottle: copy %08X of %08X, attach bone %08X -> %d, component off %d, world add %d", e, tpl, g_cfg.BottleBone, at, phys, add);
}
static void Hide() {
    if (!g_ent) return;
    int r = 0;
    __try { const uint32_t w = RdOr<uint32_t>(g_ent + 0x5C, 0); if (w) { ((void(__thiscall*)(uint32_t, uint32_t))0x0070E880)(w, g_ent); r = 1; } } __except (1) { r = -1; }
    Log("bottle: removed %08X (%d)", g_ent, r); g_ent = 0;
}
}  // namespace bottle

// ---------------------------------------------------------------- loader test (see Tick)
namespace loadtest {
static uint32_t g_slot = 0, g_objRef = 0; static uint64_t g_obj = 0; static int g_polls = 0;
static int Filter(EXCEPTION_POINTERS* x) {
    const CONTEXT* c = x->ContextRecord;
    Log("loadtest: EXCEPTION %08X at %08X (eax %08X ebx %08X ecx %08X edx %08X esi %08X edi %08X esp %08X) - not handled, game will crash",
        (unsigned)x->ExceptionRecord->ExceptionCode, (unsigned)(uintptr_t)x->ExceptionRecord->ExceptionAddress, c->Eax, c->Ebx, c->Ecx, c->Edx, c->Esi, c->Edi, c->Esp);
    return EXCEPTION_CONTINUE_SEARCH;
}
static void Run(uint64_t id, uint64_t obj) {
    if (!id) { Log("loadtest: no id"); return; }
    g_slot = bottle::CreateRef(id);
    Log("loadtest: datafile %llX ref %08X (object %08X before)", (unsigned long long)id, g_slot, bottle::HcObj(g_slot));
    if (!g_slot) return;
    const int stream = ((int(__cdecl*)())0x00A3FB90)(), cc = ((int(__cdecl*)())0x00A3FBA0)();
    Log("loadtest: stream %08X c %08X - calling 0xA2A6C0", stream, cc);
    char r = 0;
    __try { r = ((char(__cdecl*)(int, int, int, uint64_t, int, int, int, int, int, char))0x00A2A6C0)(0, stream, cc, id, (int)(uintptr_t)&g_slot, 0, 0, 0, 0, 0); }
    __except (Filter(GetExceptionInformation())) {}
    Log("loadtest: 0xA2A6C0 returned %d", (int)r);
    g_obj = obj; g_polls = 0; if (obj) g_objRef = bottle::CreateRef(obj);
}
static void Poll() {
    const uint32_t a = bottle::HcObj(g_slot), b = g_objRef ? bottle::HcObj(g_objRef) : 0;
    if (++g_polls <= 20 || a || b) Log("loadtest: poll %d datafile object %08X, %llX object %08X", g_polls, a, (unsigned long long)g_obj, b);
    if (b || g_polls > 60) g_obj = 0;
}
}  // namespace loadtest

// ---------------------------------------------------------------- white-room scene moves
// ActionBlock SQ11_M20_SC005 0x8C7F3D31A (in the SceneLoad data block) holds 3 actions [animscan actions.tsv]:
// 0x5265A0E2 Trip, 0x5265A0E3 IdleDrunk, 0x5265A179 DrinkBRK. Pushed into Edward's ActionKit the way the game's
// DynamicActionBlockLoaderOperator does it [V decompile]: 0x148B630 -> 0x194FEE0 -> 0x4914D0 thiscall(kit, &blockHandle)
// (locks kit+72, adds a dynamic block; FindAction 0x489970 walks dynamic blocks first). Kit = ActionComponent+92, else
// HcObj(ActionComponent+12) (as 0x65DCB0 does).
namespace scene {
static uint32_t g_hc = 0, g_kitDone = 0;
static bool Ready() { return g_kitDone && g_kitDone == g_player; }
static void Push() {
    if (!g_cfg.SceneMoves || !g_player || g_kitDone == g_player) return;
    if (!g_hc) g_hc = bottle::CreateRef(g_cfg.SceneBlock);
    const uint32_t blk = bottle::HcObj(g_hc);
    if (!blk) return;
    uint32_t comp = 0, kit = 0; int r = 0;
    __try {
        comp = ((uint32_t(__fastcall*)(uint32_t, void*, uint32_t))0x005200C0)(g_player, nullptr, *(uint32_t*)0x0278480C);
        if (comp) { kit = *(uint32_t*)(comp + 92); if (!kit) kit = bottle::HcObj(*(uint32_t*)(comp + 12)); }
        if (kit) { ((void(__thiscall*)(uint32_t, uint32_t*))0x004914D0)(kit, &g_hc); r = 1; }
    } __except (1) { r = -1; }
    g_kitDone = g_player;
    Log("scene: block %08X pushed into kit %08X (component %08X) -> %d", blk, kit, comp, r);
}
static uint32_t Kit() {
    __try {
        const uint32_t comp = ((uint32_t(__fastcall*)(uint32_t, void*, uint32_t))0x005200C0)(g_player, nullptr, *(uint32_t*)0x0278480C);
        if (!comp) return 0; uint32_t kit = *(uint32_t*)(comp + 92); return kit ? kit : bottle::HcObj(*(uint32_t*)(comp + 12));
    } __except (1) { return 0; }
}
// 0x489970 ActionKit::FindAction thiscall(kit, alias) -> Action*
static uint32_t Find(uint32_t alias) { const uint32_t k = Kit(); if (!k) return 0; __try { return ((uint32_t(__thiscall*)(uint32_t, uint32_t))0x00489970)(k, alias); } __except (1) { return 0; } }
static void Dump(uint32_t alias) {
    const uint32_t a = Find(alias);
    char line[600]; int n = sprintf_s(line, "actdump %08X action %08X:", alias, a);
    for (int i = 0; a && i < 0x40; i += 4) n += sprintf_s(line + n, sizeof line - n, " %08X", RdOr<uint32_t>(a + i, 0));
    Log("%s", line);
}
// Upper body only (krys: legs free). Live dump 2026-12-14 of Edward's kit actions: the upper-body ones (smoke bomb
// 0x875FB862, poison walk 0x2991CF2F, smoke-bomb beam 0xA6D8D1D2) have Action+0x0C = layer entry FE972E8C and +0x10 = 1;
// full-body ones (DrinkBRK, guard scold) have FE972E80 and 0. +0x2C flag byte: 0x4A on the two that play while walking.
// So the drink action gets the smoke bomb's +0x0C/+0x10 (copied at runtime, not hard-coded) and +0x2C |= 0x40.
static bool g_upper = false;
static void MakeUpper() {
    if (g_upper || !g_cfg.SceneUpper) return;
    const uint32_t a = Find(g_cfg.SceneAlias), ref = Find(g_cfg.UpperRef);
    if (!a || !ref) return;
    __try {
        const uint32_t lay = *(uint32_t*)(ref + 0x0C), w = *(uint32_t*)(ref + 0x10);
        const uint8_t was = *(uint8_t*)(a + 0x2C);
        Log("scene: upper body: drink action %08X layer %08X->%08X, +10 %u->%u, flags %02X->%02X (from %08X)", a,
            *(uint32_t*)(a + 0x0C), lay, *(uint32_t*)(a + 0x10), w, was, was | 0x40, g_cfg.UpperRef);
        *(uint32_t*)(a + 0x0C) = lay; *(uint32_t*)(a + 0x10) = w; *(uint8_t*)(a + 0x2C) = was | 0x40;
        g_upper = true;
    } __except (1) { Log("scene: upper body patch EXCEPTION"); g_upper = true; }
}
// Upper layer slots (verified 2026-12-14, IDA + live): ActionComponent+76 = layer table, 8 bytes per layer
// {slots*, ?, u16 count at +6}; layer 1 = upper. Slot = 124 bytes, slot+40 = anim node (736 bytes, 0x4BAD00),
// node+680 = playing Action*, node+0x250/+0x254 = clip time (s, live: rises 1.0/s, clamps at clip length node+0x234 and
// HOLDS - the drink never ends by itself). 0x4C7700 thiscall(slot, char, int) retn 8 = the game's slot stop (blends the
// slot back to the layer below; called by 0x651FE0 with (0,0)).
static uint32_t Comp() { return ((uint32_t(__fastcall*)(uint32_t, void*, uint32_t))0x005200C0)(g_player, nullptr, *(uint32_t*)0x0278480C); }
template <class F> static int ForDrinkSlots(F f) {
    int n = 0; const uint32_t act = Find(g_cfg.SceneAlias); if (!act) return 0;
    __try {
        const uint32_t comp = Comp(); if (!comp) return 0;
        const uint32_t lay = *(uint32_t*)(comp + 76); if (!lay) return 0;
        const uint32_t sl = *(uint32_t*)(lay + 8); const uint16_t cnt = *(uint16_t*)(lay + 14);
        for (uint16_t i = 0; sl && i < cnt && i < 16; ++i) {
            const uint32_t slot = sl + 124 * i, node = *(uint32_t*)(slot + 40);
            if (node && *(uint32_t*)(node + 680) == act) { f(slot, node); ++n; }
        }
    } __except (1) { return -1; }
    return n;
}
static int Advance(float extra) { return ForDrinkSlots([&](uint32_t, uint32_t node) {
    // node vtable +92 = 0x7343B0 SeekNormalized(frac, int): time = vfunc+84 length * frac, then vfunc+60 seek (live: the
    // upper-layer nodes carry 0x7343B0 there, checked before every call): moves the
    // node AND its clip players (node+688, 656 bytes each). Writing node+0x250 alone was overwritten (live 2026-12-14).
    const float len = *(float*)(node + 0x234); float t = *(float*)(node + 0x250) + extra; if (t > len - 0.001f) t = len - 0.001f;
    const uint32_t fn = (*(uint32_t**)node)[92 / 4]; if (fn == 0x007343B0 && len > 0) ((void(__thiscall*)(uint32_t, float, int))fn)(node, t / len, 0); else { static int w = 0; if (w++ < 3) Log("scene: node %08X seek slot is %08X, not 007343B0: skipped", node, fn); } }); }
static float Time() { float t = -1; ForDrinkSlots([&](uint32_t, uint32_t node) { if (t < 0) t = *(float*)(node + 0x250) / (*(float*)(node + 0x234) > 0 ? *(float*)(node + 0x234) : 1); }); return t; }
static int StopSlots() { return ForDrinkSlots([](uint32_t slot, uint32_t) { ((void(__thiscall*)(uint32_t, char, int))0x004C7700)(slot, 0, 0); }); }
}  // namespace scene

static void DrinkRum() {
    const DWORD now = GetTickCount();
    if (now - g_lastDrink < (DWORD)(g_cfg.RumCooldown * 1000)) { Log("rum: cooldown"); return; }
    if (g_flasks < 0) LoadFlasks();
    if (g_cfg.RumProps && g_rumD >= 0 && g_rumD <= g_cfg.RumPropRadius) { RefillFlasks("rum barrel"); return; }
    if (g_flasks <= 0 && g_cfg.CargoPerFlask > 0) {
        const int before = RumCount(g_ai);
        if (before >= g_cfg.CargoPerFlask) {
            const int rc = RumRemove(g_ai, g_cfg.CargoPerFlask);
            const int after = RumCount(g_ai);
            Log("rum: cargo %d -> %d for one flask (remove rc %d)", before, after, rc);
            if (after < before) { g_flasks = 1; SaveFlasks(); }
        } else Log("rum: cargo has %d rum, a flask needs %d", before, g_cfg.CargoPerFlask);
    }
    if (g_flasks <= 0) { Log("rum: no flask left (refill at a tavern or rum barrels)"); MessageBeep(MB_ICONHAND); return; }
    --g_flasks; SaveFlasks();
    g_lastDrink = now;
    char why[40]; sprintf_s(why, "rum flask (%d left)", g_flasks);
    Heal(g_cfg.RumHeal, why);
    // Drink animation: HumanGround_Heal is a block in Edward's Human_ActionKit (DataPC "Game Fix", never played in the
    // shipped game): alias 2E9CCABF = xx_heal_using_drug_footl, 2E9CCAC0 = _footr (AC4-RE\anims out2\actions.tsv).
    // Played like AC4Weapons / AC4Anims: ActionComponent = 0x5200C0(player, [0x278480C]), then 0x6625D0(comp, alias,
    // 0x0B, 0, 0xFFFF, 3) (the ActivityPlayAnimation fallback args). Returns 0 when the alias is not in the kit.
    if (g_cfg.DrinkAnim && g_player) {
        const char* path = "-"; int r = -2;
        if (g_cfg.Bottle) bottle::Show(g_player);
        const bool sc = scene::Ready(); const uint32_t al = sc ? g_cfg.SceneAlias : g_cfg.DrinkAlias; const float secs = sc ? g_cfg.SceneSeconds : g_cfg.AnimSeconds;
        if (sc && scene::g_upper) {
            path = "upper";
            __try { const uint32_t comp = ((uint32_t(__fastcall*)(uint32_t, void*, uint32_t))0x005200C0)(g_player, nullptr, *(uint32_t*)0x0278480C);
                r = comp ? ((int(__fastcall*)(void*, void*, uint32_t, int, int, int, int))0x006625D0)((void*)comp, 0, al, 0x0B, 0, 0xFFFF, 3) : 0; } __except (1) { r = -1; }
        } else __try { r = anim::Start(g_player, al, &path); } __except (1) { r = -1; }
        if (r != -1) { g_animEnt = g_player; g_animStopAt = now + (DWORD)(secs * 1000); g_animSecs = secs; g_animUpper = (strcmp(path, "upper") == 0); }
        Log("drink anim %08X%s -> %d (path %s), stop in %.1f s", al, sc ? " (scene)" : "", r, path, secs);
    }
    if (g_cfg.DrunkEffect && g_ai) { g_drunk = CallDrunk(g_ai, true); g_drunkUntil = now + (DWORD)(g_cfg.DrunkSeconds * 1000); Log("drunk on (%d)", g_drunk); }
}
static void Probe(const float pp[3]) {
    Near nb[8]; int n = 0;
    Scan(g_player, pp, g_cfg.CampfireRadius > g_cfg.RumPropRadius ? g_cfg.CampfireRadius : g_cfg.RumPropRadius, nb, &n, g_cfg.ProbeRadius);
    Log("probe at %.1f %.1f %.1f: %d props with a mesh within %.1f m", pp[0], pp[1], pp[2], n, g_cfg.ProbeRadius);
    for (int i = 0; i < n; ++i) Log("  %.2f m entity %08X mesh 0x%llx %s", nb[i].d, nb[i].e, (unsigned long long)nb[i].id, RoleOf(nb[i].id) == 'f' ? "(fire)" : RoleOf(nb[i].id) == 'r' ? "(rum)" : "");
}
// Controller: XInput (the game's own xinput1_3.dll, loaded dynamically, as AC4Rope does). [Rum] PadDrink = XINPUT_GAMEPAD
// button mask (wButtons, plus 0x10000 LT / 0x20000 RT past half travel); every bit must be held, the drink fires once when
// the whole mask goes down. 0 = no pad button. Only while the game window is focused.
namespace pad {
struct State { DWORD packet; WORD buttons; BYTE lt, rt; SHORT lx, ly, rx, ry; };
typedef DWORD(WINAPI* GetState_t)(DWORD, State*);
static GetState_t g_get = nullptr; static bool g_tried = false;
static uint32_t Buttons() {
    if (!g_tried) { g_tried = true; const char* dlls[] = {"xinput1_3.dll", "xinput1_4.dll", "xinput9_1_0.dll"};
        for (const char* d : dlls) { HMODULE m = GetModuleHandleA(d); if (!m) m = LoadLibraryA(d); if (m && (g_get = (GetState_t)GetProcAddress(m, "XInputGetState")) != nullptr) { Log("pad: XInput from %s", d); break; } } }
    if (!g_get) return 0;
    for (DWORD i = 0; i < 4; ++i) { State st{}; if (g_get(i, &st) == 0) return st.buttons | (st.lt > 127 ? 0x10000u : 0) | (st.rt > 127 ? 0x20000u : 0); }
    return 0;
}
}  // namespace pad
static bool g_padDown = false;
static void Tick() {
    const DWORD now = GetTickCount();
    if (now - g_lastIni > 1000) { g_lastIni = now; if (IniChanged()) { LoadCfg(); LoadProps(); } }
    if (!g_cfg.Enabled) return;
    const float dt = g_lastTick ? (now - g_lastTick) / 1000.0f : 0; g_lastTick = now;
    // player, AI, health (re-resolved every 500 ms; the game rebuilds the player on reloads / outfit changes)
    static DWORD lastRes = 0;
    if (!g_hp || now - lastRes > 500) {
        lastRes = now;
        g_player = CallGetPlayer(); g_ai = CallGetAI(g_player);
        const uint32_t hp = FindPlayerHealth(g_ai);
        if (hp != g_hp) { g_hp = hp; g_lastLife = hp ? Life(hp) : 0; Log("player %08X ai %08X health %08X life %d/%d rum %d", g_player, g_ai, hp, hp ? Life(hp) : 0, hp ? MaxLife(hp) : 0, g_ai ? RumCount(g_ai) : -1); }
    }
    if (!g_hp) return;
    if (g_flasks < 0) LoadFlasks();
    hud::g.lastTick = now;
    { static DWORD lastPre = 0; if (g_cfg.Bottle && g_cfg.DrinkAnim && now - lastPre > 1000) { lastPre = now; bottle::Template(); } }
    const int life = Life(g_hp);
    if (life < g_lastLife) g_lastHitAt = now;
    g_lastLife = life;
    float pp[3]; const bool havePos = EntPos(g_player, pp);
    if (havePos && (g_cfg.Campfire || g_cfg.RumProps) && g_nProps && now - g_lastScan > 500) {
        g_lastScan = now;
        const float rr = g_cfg.CampfireRadius > g_cfg.RumPropRadius ? g_cfg.CampfireRadius : g_cfg.RumPropRadius;
        ScanResult s = Scan(g_player, pp, rr, nullptr, nullptr, 0);
        const bool wasFire = g_fireD >= 0 && g_fireD <= g_cfg.CampfireRadius;
        g_fireD = s.fireD; g_rumD = s.rumD;
        const bool isFire = g_fireD >= 0 && g_fireD <= g_cfg.CampfireRadius;
        if (isFire != wasFire) Log(isFire ? "campfire near (%.1f m)" : "campfire left", g_fireD);
    }
    if (InterlockedExchange(&g_tavernPending, 0) && g_cfg.Tavern) { Heal(g_cfg.TavernHeal, "tavern drink"); if (g_flasks < 0) LoadFlasks(); RefillFlasks("tavern"); }
    if (const uint32_t ship = (uint32_t)InterlockedExchange(&g_helmShipEnt, 0)) {
        float sp[3]; const bool aboard = havePos && EntPos(ship, sp)
            && (sp[0] - pp[0]) * (sp[0] - pp[0]) + (sp[1] - pp[1]) * (sp[1] - pp[1]) + (sp[2] - pp[2]) * (sp[2] - pp[2]) <= g_cfg.WheelRadius * g_cfg.WheelRadius;
        const bool ready = !g_lastWheelRefill || now - g_lastWheelRefill >= (DWORD)(g_cfg.WheelCooldown * 1000);
        Log("helm taken: ship %08X, player %s, refill %s", ship, aboard ? "aboard" : "not near", !g_cfg.WheelRefill ? "off" : ready ? "ready" : "on cooldown");
        if (g_cfg.WheelRefill && aboard && ready) { if (g_flasks < 0) LoadFlasks(); if (g_flasks < g_cfg.FlaskMax) { g_lastWheelRefill = now; RefillFlasks("ship's wheel"); } }
    }
    if (g_cfg.Campfire && g_fireD >= 0 && g_fireD <= g_cfg.CampfireRadius && life > 0 && life < MaxLife(g_hp)
        && now - g_lastHitAt > (DWORD)(g_cfg.CampfireCombatDelay * 1000)) {
        g_fireAcc += dt * g_cfg.CampfirePerSec * MaxLife(g_hp);
        if (g_fireAcc >= 1.0f) { const int add = (int)g_fireAcc; g_fireAcc -= add; Heal((float)add / MaxLife(g_hp) - 1e-4f, "campfire"); }
    } else g_fireAcc = 0;
    const bool down = g_cfg.RumKey && GameFocused() && (GetAsyncKeyState(g_cfg.RumKey) & 0x8000)
        && !(GetAsyncKeyState(VK_CONTROL) & 0x8000) && !(GetAsyncKeyState(VK_MENU) & 0x8000) && !(GetAsyncKeyState(VK_SHIFT) & 0x8000);
    { const bool pd = g_cfg.PadDrink && GameFocused() && (pad::Buttons() & g_cfg.PadDrink) == g_cfg.PadDrink;
      if (pd && !g_padDown) { Log("drink (pad %X)", g_cfg.PadDrink); DrinkRum(); } g_padDown = pd; }
    if (down && !g_keyDown) { if (g_cfg.ProbeOnKey && havePos) Probe(pp); DrinkRum(); }
    g_keyDown = down;
    // test aid (2026-12-14): plugins\AC4Healing.loadtest holding "<datafile id hex> [<object id hex>]" asks the loader once.
    // The first bottle run threw inside 0xA2A6C0 and the game then hung (most likely a lock left held when we swallowed the
    // exception). Here the exception is NOT swallowed: the filter logs code + address and lets the game crash cleanly.
    { static DWORD lastL = 0; if (now - lastL > 1000) { lastL = now; char f[MAX_PATH]; strcpy_s(f, g_ini); if (char* e = strrchr(f, '\\')) strcpy_s(e + 1, MAX_PATH - (e + 1 - f), "AC4Healing.loadtest");
        FILE* lf = nullptr; if (fopen_s(&lf, f, "rb") == 0 && lf) { char b[80] = {}; fread(b, 1, sizeof b - 1, lf); fclose(lf); DeleteFileA(f);
            unsigned long long id = 0, obj = 0; sscanf_s(b, "%llx %llx", &id, &obj); loadtest::Run(id, obj); } } }
    // SQ11_M20 white-room data block (DataPC_WhiteRoom entry 135: CIN_Onion_Bottle_01A, IdleDrunk/DrinkBRK clips + packs).
    // Live 2026-12-14: 0xA2A6C0 on 0x32E21F7F from this tick, 2 min after load, returned 1 and every object resolved.
    // Asked once, 15 s after the player is first seen (the hang was a call during world load).
    { static DWORD seen = 0; static bool done = false;
      if (!done && g_cfg.SceneLoad && g_cfg.Bottle && g_player) { if (!seen) seen = now; else if (now - seen > 15000) { done = true; loadtest::Run(g_cfg.SceneLoad, g_cfg.BottleScene); } } }
    { static DWORD lastS = 0; if (now - lastS > 1000) { lastS = now; scene::Push(); if (scene::Ready()) scene::MakeUpper();
        char f[MAX_PATH]; strcpy_s(f, g_ini); if (char* e = strrchr(f, '\\')) strcpy_s(e + 1, MAX_PATH - (e + 1 - f), "AC4Healing.actdump");
        FILE* af = nullptr; if (fopen_s(&af, f, "rb") == 0 && af) { char b[400] = {}; fread(b, 1, sizeof b - 1, af); fclose(af); DeleteFileA(f);
            for (char* t = strtok(b, " \r\n,"); t; t = strtok(nullptr, " \r\n,")) scene::Dump(strtoul(t, nullptr, 16)); } } }
    if (loadtest::g_obj) { static DWORD lastO = 0; if (now - lastO > 1000) { lastO = now; loadtest::Poll(); } }
    // test aid: plugins\AC4Healing.drink present = one drink (same path as the key), file removed
    if (now - g_lastScan < 0x7FFFFFFF) { static DWORD lastF = 0; if (now - lastF > 500) { lastF = now; char f[MAX_PATH]; strcpy_s(f, g_ini); if (char* e = strrchr(f, '\\')) strcpy_s(e + 1, MAX_PATH - (e + 1 - f), "AC4Healing.drink");
        if (GetFileAttributesA(f) != INVALID_FILE_ATTRIBUTES) { DeleteFileA(f); Log("test drink (file)"); if (g_flasks == 0) RefillFlasks("test file"); DrinkRum(); } } }
    // test key: takes HurtAmount of max health through the same SetLife (never below 1, so it cannot kill)
    const bool hd = g_cfg.HurtKey && GameFocused() && (GetAsyncKeyState(g_cfg.HurtKey) & 0x8000)
        && !(GetAsyncKeyState(VK_CONTROL) & 0x8000) && !(GetAsyncKeyState(VK_MENU) & 0x8000) && !(GetAsyncKeyState(VK_SHIFT) & 0x8000);
    if (hd && !g_hurtDown && life > 1) {
        const int mx = MaxLife(g_hp); int nl = life - (int)ceilf(g_cfg.HurtAmount * mx); if (nl < 1) nl = 1;
        const bool ok = CallSetLife(g_hp, nl);
        Log("test hurt: life %d -> %d (max %d)%s", life, Life(g_hp), mx, ok ? "" : " EXCEPTION");
    }
    g_hurtDown = hd;
    // moving (W A S D, the game's LeftStick keys in DefaultBindings.map: 17/31/30/32) ends the drink at once
    if (g_animEnt && !g_animUpper && g_cfg.AnimMoveCancel && GameFocused() && ((GetAsyncKeyState('W') | GetAsyncKeyState('A') | GetAsyncKeyState('S') | GetAsyncKeyState('D')) & 0x8000)
        && (LONG)(now - (g_animStopAt - (DWORD)(g_animSecs * 1000))) > 150) { g_animStopAt = now; Log("drink anim: movement key, ending early"); }
    if (bottle::g_ent) { static DWORD lastB = 0; if (now - lastB > 250) { lastB = now; float bp[3], hp[3];
        if (EntPos(bottle::g_ent, bp) && EntPos(g_player, hp)) Log("bottle at %.2f %.2f %.2f (player +%.2f %.2f %.2f)", bp[0], bp[1], bp[2], bp[0] - hp[0], bp[1] - hp[1], bp[2] - hp[2]); } }
    if (g_animEnt && g_animUpper) {
        static DWORD lastT = 0; const DWORD dt = lastT ? now - lastT : 0; lastT = now;
        int adv = -9; if (g_cfg.SceneSpeed > 1.0f && dt && dt < 200) adv = scene::Advance(dt / 1000.0f * (g_cfg.SceneSpeed - 1.0f));
        const float tt = scene::Time();
        if (tt >= 0.999f) g_animStopAt = now;   // clip reached its end: stop now
    }
    if (g_animEnt && (LONG)(now - g_animStopAt) >= 0) {
        const char* path = "-";
        if (g_animUpper) { const int n = scene::StopSlots(); static char b[48]; sprintf_s(b, "upper: %d slot(s) stopped", n); path = b; } else if (g_animEnt == g_player) { __try { anim::Stop(g_animEnt, &path); } __except (1) { path = "EXCEPTION"; } }
        Log("drink anim stopped (path %s)", path); g_animEnt = 0;
        bottle::Hide();
    }
    if (g_drunk && now > g_drunkUntil) { CallDrunk(g_ai, false); g_drunk = false; Log("drunk off"); }
}
void __cdecl Pump(uint32_t human) {
    const DWORD now = GetTickCount();
    if (human != g_playerHuman) {   // the site runs for every Human, on several threads: only the player's runs the tick
        if (now - g_lastResolve < 250) return;
        g_lastResolve = now;
        const uint32_t ph = CallGetHuman(CallGetPlayer());
        g_playerHuman = ph;
        if (human != ph) return;
    }
    if (InterlockedCompareExchange(&g_inTick, 1, 0) != 0) return;
    __try { Tick(); } __except (1) { Log("exception 0x%08X in the tick", GetExceptionCode()); }
    InterlockedExchange(&g_inTick, 0);
}

// ---------------------------------------------------------------- pump: chained at 0x016FAACD (Human update)
// Shared with Community Patches' Cheats module and AC4Weapons / AC4Hotswap / AC4Rope; whoever comes later chains in front
// of the jmp+nop that is there (stolen bytes 8B 8E 08 01 00 00 = mov ecx,[esi+108h]). At the site esi = the Human.
constexpr uintptr_t kSite = 0x016FAACD;
static const uint8_t kExpect[6] = {0x8B, 0x8E, 0x08, 0x01, 0x00, 0x00};
static uintptr_t g_chain = 0, g_back = 0;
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
__declspec(naked) void PumpOwnDetour() {
    __asm {
        pushad
        pushfd
        push esi
        call Pump
        add esp, 4
        popfd
        popad
        mov ecx, [esi + 108h]
        jmp dword ptr [g_back]
    }
}
static bool WriteJump(uintptr_t to) {
    DWORD old;
    if (!VirtualProtect((void*)kSite, 6, PAGE_EXECUTE_READWRITE, &old)) return false;
    uint8_t* p = (uint8_t*)kSite;
    p[0] = 0xE9; *(int32_t*)(p + 1) = (int32_t)(to - (kSite + 5)); p[5] = 0x90;
    VirtualProtect((void*)kSite, 6, old, &old);
    FlushInstructionCache(GetCurrentProcess(), (void*)kSite, 6);
    return true;
}
static HMODULE OwnerOf(uintptr_t va) {
    HMODULE m = nullptr;
    GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCSTR)va, &m);
    return m;
}
static DWORD WINAPI InstallThread(LPVOID) {
    // the drink slot is data: patch it at once (retry while the image is not mapped yet, it always is for an ASI)
    for (int i = 0; i < 50 && !InstallDrinkSlot(); ++i) Sleep(100);
    InstallHelmHook();
    // 2026-12-14: every mod at this site now chains through a jmp+nop (Community Patches' Cheats, which loads before
    // every ASI, and AC4Weapons / AC4Hotswap / AC4Rope), so there is nobody to wait for: chain at once, swapping only the
    // rel32 with a compare-exchange (another mod may be chaining at the same moment). Original bytes: wait 3 s for
    // someone else to take the site (nothing updates this early), then patch them ourselves.
    // 2026-12-14 test run: AC4Hotswap writes its chain jmp without a compare-exchange; it read the site before our swap and
    // wrote over us 0 ms later (both logged 18:00:46, our pump never ran). So we go LAST: wait until the site has not
    // changed for 6 s (every other mod chains within ~5 s of load; Humans update only once a save is loading, much later).
    {
        uint8_t last[6]; memcpy(last, (void*)kSite, 6); DWORD stable = GetTickCount();
        for (int i = 0; i < 600 && GetTickCount() - stable < 6000; ++i) {
            Sleep(100);
            if (memcmp(last, (void*)kSite, 6)) { memcpy(last, (void*)kSite, 6); stable = GetTickCount(); }
        }
    }
    const DWORD t0 = GetTickCount() - 3000;
    for (;;) {
        uint8_t* p = (uint8_t*)kSite;
        if (p[0] == 0xE9 && p[5] == 0x90) {
            const LONG rel = *(volatile LONG*)(p + 1);
            const uintptr_t dest = kSite + 5 + rel;
            g_chain = dest;
            const LONG mine = (LONG)((uintptr_t)&PumpChainDetour - (kSite + 5));
            DWORD old;
            if (!VirtualProtect(p, 6, PAGE_EXECUTE_READWRITE, &old)) { Log("pump: VirtualProtect failed"); return 0; }
            const LONG was = InterlockedCompareExchange((volatile LONG*)(p + 1), mine, rel);
            VirtualProtect(p, 6, old, &old);
            FlushInstructionCache(GetCurrentProcess(), p, 6);
            if (was == rel) {
                const HMODULE owner = OwnerOf(dest);
                char nm[MAX_PATH] = "?"; if (owner) GetModuleFileNameA(owner, nm, MAX_PATH);
                Log("pump chained at 0x016FAACD in front of %08X (%s)", (unsigned)dest, strrchr(nm, '\\') ? strrchr(nm, '\\') + 1 : nm);
                return 0;
            }
            continue;   // changed between our read and our write: read it again
        } else if (BytesAre(kSite, kExpect, 6)) {
            if (GetTickCount() - t0 > 3000) {
                g_back = kSite + 6;
                if (WriteJump((uintptr_t)&PumpOwnDetour)) Log("pump installed at 0x016FAACD (no other pump owner)");
                return 0;
            }
        } else {
            Log("pump site 0x016FAACD holds %02X %02X %02X %02X %02X %02X (unknown) - healing ticks disabled", p[0], p[1], p[2], p[3], p[4], p[5]);
            return 0;
        }
        Sleep(100);
    }
}

// ---------------------------------------------------------------- entry
static bool CheckBytes() {
    struct { uintptr_t a; uint8_t b[8]; size_t n; const char* name; } c[] = {
        {kSetLife, {0x55, 0x8B, 0xEC, 0x56, 0x8B, 0xF1}, 6, "SetLife 0x115ACC0"},
        {kInvCount, {0x55, 0x8B, 0xEC, 0x8B, 0x01, 0x85, 0xC0, 0x74}, 8, "InvCount 0x19DB9B0"},
        {kInvRemove, {0x53, 0x8B, 0xDC, 0x83, 0xEC, 0x08}, 6, "InvRemove 0x19DB5C0"},
        {kGetAI, {0x55, 0x8B, 0xEC, 0x8B, 0x45, 0x08, 0x85, 0xC0}, 8, "GetEntityAI 0x6F5F70"},
    };
    bool ok = true;
    for (auto& x : c) { const bool m = BytesAre(x.a, x.b, x.n); Log("%s %s", m ? "bytes ok" : "BYTES FAIL", x.name); ok &= m; }
    return ok;
}
BOOL APIENTRY DllMain(HMODULE h, DWORD r, LPVOID) {
    if (r != DLL_PROCESS_ATTACH) return TRUE;
    DisableThreadLibraryCalls(h);
    InitializeCriticalSection(&g_logCs);
    GetModuleFileNameA(h, g_dir, MAX_PATH);
    if (char* s = strrchr(g_dir, '\\')) s[1] = 0;
    sprintf_s(g_ini, "%sAC4Healing.ini", g_dir); sprintf_s(g_logPath, "%sAC4Healing.log", g_dir); sprintf_s(g_propsPath, "%sAC4Healing_props.txt", g_dir); sprintf_s(g_statePath, "%sAC4Healing.state", g_dir);
    Log("---- AC4Healing loaded (%s %s)", __DATE__, __TIME__);
    // AC4BFSP.exe 1.08 only: the pump site bytes or a jmp must be there and the engine functions must match
    if (!CheckBytes()) { Log("not AC4BFSP.exe 1.08 (or a function is patched) - plugin stays off"); return TRUE; }
    IniChanged(); LoadCfg(); LoadProps();
    CreateThread(nullptr, 0, InstallThread, nullptr, 0, nullptr);
    hud::Start();
    return TRUE;
}
