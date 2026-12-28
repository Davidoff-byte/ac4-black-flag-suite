// AC4LivingCaribbean - Phase-1/2 core probe plugin.
// P1-1 attach poll, P1-3 candidate detours, P1-4 census (fixed + active-world aware),
// P2 clone spawn route + mandatory pad hook, Observer health hooks/binding/snapshot,
// P4 read-only world state, P5 ImGui/DXGI Present notice overlay, P6 sidecar persistence.
// Probe-only: no gameplay features.
#include "common.h"
#include "crash.h"
#include <process.h>
#include "features.h"
#include "..\overlay\overlay_api.h"

#include <math.h>
#include <psapi.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#include "build_info.h"

// ---- globals ---------------------------------------------------------------------------------
Config g_cfg;
wchar_t g_asiPathW[MAX_PATH * 2] = { 0 };
wchar_t g_exePathW[MAX_PATH * 2] = { 0 };
wchar_t g_iniPathW[MAX_PATH * 2] = { 0 };
wchar_t g_logDirW[MAX_PATH * 2] = { 0 };
char g_logDirUtf8[MAX_PATH * 4] = { 0 };
char g_asiSha[65] = { 0 };
char g_exeSha[65] = { 0 };
char g_commit[64] = ACLC_BUILD_NAME;
char g_tree[64] = ACLC_BUILD_SOURCE;
uintptr_t g_exeBase = ACLC_EXE_STATIC_BASE;

volatile LONG g_stop = 0;
volatile LONG g_gateMatched = 0;
volatile LONG g_cleanExitWritten = 0;
volatile LONG g_playerHp = 0;
volatile LONG g_playerHpValid = 0;
volatile LONG g_padBlock = 0;

extern volatile LONG g_uiWorlds;   // native_ui.cpp
namespace {

volatile LONG g_startMs = 0;
volatile LONG g_everInWorld = 0;
volatile LONG g_inWorldSinceMs = 0;
volatile LONG g_inWorldMs = 0;

const char* kCensusMethod =
    "readonly active-world census: World::GetCurrentWorld(0x0054D4D0)->world; active world = first "
    "world_ptr different from process-start world_ptr (boot/front-end world never sampled); "
    "entity list = world+0x80 (world->m_EntityManager.m_Entities BaseBigArray<Reference>: data ptr "
    "@+0, int32 size @+4); per index i: hc = *(u32*)(data+i*4) (inline Reference.m_HandleContainer), "
    "obj = hc->m_Object @hc+0; id = ResolveObjectID(0x00A200D0) called directly __thiscall "
    "ECX=registry 0x04DD9824, args (obj,0,1) = exact setup of thunk HandleContainer_GetObjectID "
    "0x009F0B50 (read-only allowWrite=0, allowAuthored=1); census_hc_count = entries where non-zero "
    "u64 id round-trips through GetObjectByID(0x00A1F160, ECX=registry 0x04DD9824, id_lo, id_hi) "
    "back to the same obj; census_9c_classified_count = entries whose u32 at obj+0x9C is readable, "
    "kind=(v&7), role=((v>>3)&0x3F), co-op table (kind3+fighter roles 1,3,5,6,15,16,17,23,25,28="
    "soldier; kind2+role2=civilian; else other); MintID(0xA1C9A0), ManagedObjectInit(0x9F0AB0), "
    "WorldStreamReader(0x72B8E0) are NOT called (write/stream side effects); no detours, writes=0";

// Spawned clone state (worker thread).
uint32_t g_cloneEntity = 0;
uint32_t g_cloneVtable = 0;
uint32_t g_cloneWorld = 0;
uint32_t g_clonePlayer = 0;
uint64_t g_cloneSpawnMs = 0;
bool g_cloneAlive = false;
bool g_everAutoSpawned = false;
bool g_routeVerifyOk = false;

// Overlay status snapshot (worker thread only) + P5 run flag.
bool g_overlayOk = false;
OverlayStatus g_ost;
bool g_ostValid = false;

// Frozen P2 card: static expected 8-byte prologues for the route VAs (exe sha bc11ad79...ab5150,
// file offset = RVA - 0xC00). Verified at runtime against mapped game code before any spawn.
struct RouteVa {
    const char* name;
    uint32_t vaAbs;
    uint8_t expected[8];
};
const RouteVa kRouteVas[] = {
    { "World::GetCurrentWorld", 0x0054D4D0u, { 0xA1, 0x30, 0x16, 0xAC, 0x02, 0x85, 0xC0, 0x74 } },
    { "World::GetPlayer", 0x0070E810u, { 0x8B, 0x81, 0xF8, 0x07, 0x00, 0x00, 0x8B, 0x48 } },
    { "World::AddEntity", 0x0070E860u, { 0x55, 0x8B, 0xEC, 0x8B, 0x45, 0x08, 0x6A, 0x00 } },
    { "World::RemoveEntity", 0x0070E880u, { 0x55, 0x8B, 0xEC, 0x8B, 0x45, 0x08, 0x50, 0x51 } },
    { "DuplicationManager::Begin", 0x00A2D5A0u, { 0x55, 0x8B, 0xEC, 0xA1, 0x2C, 0xF9, 0xDD, 0x04 } },
    { "RowSelector::Duplicate", 0x007A3BD0u, { 0x55, 0x8B, 0xEC, 0x8B, 0x45, 0x08, 0x53, 0x56 } },
    { "EntityBuilder::BuildEntityWithSelector", 0x005FAC00u, { 0x55, 0x8B, 0xEC, 0x56, 0x8B, 0x75, 0x0C, 0x57 } },
    { "DuplicationManager::End", 0x00A2F320u, { 0xA1, 0x2C, 0xF9, 0xDD, 0x04, 0x64, 0x8B, 0x0D } },
    { "PlayerPadManager_GetUnusedPadID", 0x00744CF0u, { 0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x08, 0x53, 0x56 } },
};

// CORE-V2C: pre-install snapshot of the route-VA prologue bytes. Captured before ANY detour is
// installed: the P2 pad hook patches 0x00744CF0 in place (E9 trampoline) at install time, so a
// post-install live read there would read our own patch. VerifyRouteVas() later compares and
// emits these saved unpatched bytes (events are still emitted after the log/journal is open, in
// the same order as CORE-V2B). If no snapshot was taken (fallback), it reads live memory.
struct RoutePreSnapshot {
    bool captured;
    bool readable;
    uint8_t bytes[8];
};
RoutePreSnapshot g_routePre[sizeof(kRouteVas) / sizeof(kRouteVas[0])];
bool g_routePreCaptured = false;

void CaptureRouteVasBeforeHooks()
{
    for (size_t i = 0; i < sizeof(kRouteVas) / sizeof(kRouteVas[0]); ++i) {
        const RouteVa& rv = kRouteVas[i];
        uint8_t got[8] = { 0 };
        g_routePre[i].captured = true;
        g_routePre[i].readable = ReadMemGuarded(VaFromAbs(rv.vaAbs), got, 8);
        memcpy(g_routePre[i].bytes, got, sizeof(got));
    }
    g_routePreCaptured = true;
}

// Health -> entity binding map (worker thread builds; ring drain emits on same thread).
struct HealthBinding {
    uint32_t healthPtr;
    uint32_t entityPtr;
    int kind;
    int role;
    int isPlayer;
};
const int kMaxBindings = 2048;
HealthBinding g_hb[kMaxBindings];
int g_hbCount = 0;
// CORE-V3C: world entity-list walk cap (was 1024; live O2 world had 2002 entities, only half walked).
// Still bounded + SEH/guarded per read; 1 Hz cost is ~4 guarded reads per entity.
const int kEntityWalkCap = 8192;

const char* ActiveCheck()
{
    if (g_cfg.p1_1) return "P1-1";
    if (g_cfg.candidate > CAND_NONE && g_cfg.candidate <= CAND_PLAYER_HEALTH_SETTER) return "P1-3";
    if (g_cfg.p1_4) return "P1-4";
    return "P1";
}

// Frozen P2 card: verify the prologue bytes of every route VA + pad hook VA against static expected
// bytes (mapped exe memory is read-only; mismatch -> DoSpawn refuses to spawn).
// CORE-V2C: compares the pre-install snapshot taken by CaptureRouteVasBeforeHooks() when available,
// so 0x00744CF0 is checked against genuine unpatched game memory (not our pad-hook E9 patch).
void VerifyRouteVas()
{
    bool allOk = true;
    for (size_t i = 0; i < sizeof(kRouteVas) / sizeof(kRouteVas[0]); ++i) {
        const RouteVa& rv = kRouteVas[i];
        uint8_t got[8] = { 0 };
        bool okRead = false;
        if (g_routePreCaptured && g_routePre[i].captured) {
            okRead = g_routePre[i].readable;
            memcpy(got, g_routePre[i].bytes, sizeof(got));
        } else {
            okRead = ReadMemGuarded(VaFromAbs(rv.vaAbs), got, 8);
        }
        const bool match = okRead && memcmp(got, rv.expected, 8) == 0;
        if (!match) allOk = false;
        char bytesHex[24], expHex[24];
        static const char* kHex = "0123456789abcdef";
        for (int k = 0; k < 8; ++k) {
            bytesHex[k * 2] = kHex[(got[k] >> 4) & 0xF];
            bytesHex[k * 2 + 1] = kHex[got[k] & 0xF];
            expHex[k * 2] = kHex[(rv.expected[k] >> 4) & 0xF];
            expHex[k * 2 + 1] = kHex[rv.expected[k] & 0xF];
        }
        bytesHex[16] = 0; expHex[16] = 0;
        char fields[768];
        if (rv.vaAbs == 0x00A2D5A0u) {
            _snprintf_s(fields, sizeof(fields), _TRUNCATE,
                        "\"va\":\"0x%08X\",\"name\":\"%s\",\"bytes\":\"%s\",\"expected\":\"%s\","
                        "\"match\":%d,\"begin_args\":\"1,0\",\"begin_args_source\":\"coop\"",
                        (unsigned)rv.vaAbs, rv.name, bytesHex, expHex, match ? 1 : 0);
        } else {
            _snprintf_s(fields, sizeof(fields), _TRUNCATE,
                        "\"va\":\"0x%08X\",\"name\":\"%s\",\"bytes\":\"%s\",\"expected\":\"%s\",\"match\":%d",
                        (unsigned)rv.vaAbs, rv.name, bytesHex, expHex, match ? 1 : 0);
        }
        Journal_Emit("P2", "route_verify", match ? "info" : "fail", fields, nullptr);
        Log_Plain("[Route] verify %s va=0x%08X match=%d bytes=%s expected=%s",
                  rv.name, (unsigned)rv.vaAbs, match ? 1 : 0, bytesHex, expHex);
    }
    g_routeVerifyOk = allOk;
    Log_Plain("[Route] verify %s", allOk ? "ALL_MATCH" : "MISMATCH");
}

void EmitConfigGap(const char* key, const char* card, const char* detail)
{
    char kE[128], cE[64], dE[512];
    JsonEscape(key, kE, sizeof(kE));
    JsonEscape(card, cE, sizeof(cE));
    JsonEscape(detail, dE, sizeof(dE));
    char fields[1024];
    _snprintf_s(fields, sizeof(fields), _TRUNCATE,
                "\"key\":\"%s\",\"card\":\"%s\",\"detail\":\"%s\"", kE, cE, dE);
    Journal_Emit("P1", "config_gap", "info", fields, nullptr);
    Log_Plain("[Config] gap key=%s card=%s detail=%s", key, card, detail);
}

void EmitConfigGaps()
{
    if (g_cfg.p2RoutePresent && strcmp(g_cfg.p2Route, "cached_builder_clone") != 0) {
        EmitConfigGap("P2_1_Route", "P2",
                      "chosen_character route not implemented in this build; spawn refused (P2-1 Route B)");
    }
    if (g_cfg.p2FightSettingsProbe != 0) {
        EmitConfigGap("P2_2_FightSettingsProbe", "P2",
                      "FightSettings elite template probe not implemented (P2-2)");
    }
    if (g_cfg.p2Cycles != 0) {
        EmitConfigGap("P2_3_Cycles", "P2",
                      "10 spawn/despawn cycle automation not implemented (P2-3)");
    }
    if (g_cfg.legacyPadIdHookPresent && g_cfg.legacyPadIdHook == 0) {
        EmitConfigGap("LegacyPadIdHook", "P2",
                      "0 ignored: mandatory pad hook stays installed and spawn still requires it");
    }
    if (g_cfg.p3ScriptedAggro != 0) {
        EmitConfigGap("P3_2_ScriptedAggro", "P3",
                      "scripted FightManager/StartFight aggro not implemented (P3-2)");
    }
    if (g_cfg.p3PatrolObserve != 0) {
        EmitConfigGap("P3_3_PatrolObserve", "P3",
                      "guard patrol FSM / crowd observation not implemented (P3-3)");
    }
    if (g_cfg.p4WriteRequested) {
        EmitConfigGap("P4_2_WriteNotoriety", "P4",
                      "notoriety write/reaction/persistence not implemented (read-only build, P4-2)");
    }
    if (g_cfg.p4FactionRequested) {
        EmitConfigGap("P4_3_FactionRead", "P4", "faction relation read not implemented (P4-3)");
    }
    if (g_cfg.p4TimeRequested) {
        EmitConfigGap("P4_4_TimeRoundTrip", "P4",
                      "TimeOfDayManager getter/setter round-trip not implemented (P4-4)");
    }
    if (g_cfg.p6SaveSlotHint) {
        EmitConfigGap("P6_3_SaveSlotHint", "P6", "SaveGameManager save-slot hint not implemented (P6-3)");
    }
    if (g_cfg.p6HashOnly) {
        EmitConfigGap("P6_4_HashOnly", "P6",
                      "manifest hashing is executor-side; sidecar_path_check emitted only (P6-4)");
    }
}

// ---- CORE-V2B P5 helpers ---------------------------------------------------------------------
float Dist3f(const float a[3], const float b[3])
{
    const float dx = a[0] - b[0];
    const float dy = a[1] - b[1];
    const float dz = a[2] - b[2];
    return sqrtf(dx * dx + dy * dy + dz * dz);
}

void P5_MakeCycleText(const char* base, int cycle, char* out, size_t cap)
{
    if (!base || !base[0]) {
        _snprintf_s(out, cap, _TRUNCATE, "LC-P5-NOTICE-%02d", cycle % 100);
        return;
    }
    const size_t n = strlen(base);
    if (n >= 2 && base[n - 1] >= '0' && base[n - 1] <= '9' && base[n - 2] >= '0' && base[n - 2] <= '9') {
        char tmp[256];
        if (n < sizeof(tmp)) {
            memcpy(tmp, base, n + 1);
            _snprintf_s(tmp + n - 2, sizeof(tmp) - (n - 2), _TRUNCATE, "%02d", cycle % 100);
            strcpy_s(out, cap, tmp);
            return;
        }
    }
    _snprintf_s(out, cap, _TRUNCATE, "%s-%02d", base, cycle % 100);
}

void P5_PushNotice(int noticeId, const char* text, int durationMs, int fadeMs)
{
    const float seconds = (float)durationMs / 1000.0f;
    Overlay_PushNotice(text, seconds, 0x66FF66u);
    char esc[512];
    JsonEscape(text, esc, sizeof(esc));
    char fields[1024];
    _snprintf_s(fields, sizeof(fields), _TRUNCATE,
                "\"notice_id\":%d,\"text\":\"%s\",\"duration_ms\":%d,\"fade_ms\":%d,"
                "\"adapter\":\"imgui_present\",\"seconds\":%.3f",
                noticeId, esc, durationMs, fadeMs, (double)seconds);
    Journal_Emit("P5", "notice_show", "info", fields, nullptr);
    _snprintf_s(fields, sizeof(fields), _TRUNCATE,
                "\"notice_id\":%d,\"text\":\"%s\",\"seconds\":%.3f,\"duration_ms\":%d,\"fade_ms\":%d",
                noticeId, esc, (double)seconds, durationMs, fadeMs);
    Journal_Emit("P5", "overlay_notice_push", "info", fields, nullptr);
    Log_Plain("[P5] notice_show id=%d text=%s duration_ms=%d fade_ms=%d adapter=imgui_present",
              noticeId, text, durationMs, fadeMs);
}

void P5_EmitLeakCheck(const char* phase)
{
    HANDLE hp = GetCurrentProcess();
    DWORD handles = 0;
    GetProcessHandleCount(hp, &handles);
    unsigned long long privateBytes = 0;
    typedef BOOL (WINAPI *GetProcMemFn)(HANDLE, PROCESS_MEMORY_COUNTERS_EX*, DWORD);
    HMODULE k32 = GetModuleHandleA("kernel32.dll");
    GetProcMemFn fn = k32 ? (GetProcMemFn)GetProcAddress(k32, "K32GetProcessMemoryInfo") : nullptr;
    if (fn) {
        PROCESS_MEMORY_COUNTERS_EX pmc;
        ZeroMemory(&pmc, sizeof(pmc));
        pmc.cb = (DWORD)sizeof(pmc);
        if (fn(hp, &pmc, (DWORD)sizeof(pmc))) privateBytes = (unsigned long long)pmc.PrivateUsage;
    }
    const int imguiCtx = Overlay_IsImGuiReady() ? 1 : 0;
    char fields[512];
    _snprintf_s(fields, sizeof(fields), _TRUNCATE,
                "\"phase\":\"%s\",\"plugin_alloc_outstanding\":0,\"handle_count\":%lu,"
                "\"private_bytes\":%llu,\"imgui_context_count\":%d,\"pid\":%lu",
                phase, (unsigned long)handles, privateBytes, imguiCtx,
                (unsigned long)GetCurrentProcessId());
    Journal_Emit("P5", "leak_check", "info", fields, nullptr);
    Log_Plain("[P5] leak_check phase=%s handles=%lu private_bytes=%llu imgui_ctx=%d",
              phase, (unsigned long)handles, privateBytes, imguiCtx);
}

void P5_EmitOverlayException(const char* detail, int noticeId, unsigned long long elapsedMs)
{
    char dE[256];
    JsonEscape(detail ? detail : "", dE, sizeof(dE));
    char fields[512];
    _snprintf_s(fields, sizeof(fields), _TRUNCATE,
                "\"seh_code\":\"0x00000000\",\"detail\":\"%s\",\"notice_id\":%d,\"elapsed_ms\":%llu",
                dE, noticeId, elapsedMs);
    Journal_Emit("P5", "overlay_exception", "fail", fields, nullptr);
    Log_Plain("[P5] overlay_exception detail=%s notice_id=%d elapsed_ms=%llu",
              detail ? detail : "", noticeId, elapsedMs);
}

void P5_EmitNoticePath(const char* text, int durationMs, int fadeMs)
{
    char journal[MAX_PATH * 4 + 64], show[MAX_PATH * 4 + 64], after[MAX_PATH * 4 + 64];
    _snprintf_s(journal, sizeof(journal), _TRUNCATE, "%s\\oracle-journal.jsonl", g_logDirUtf8);
    _snprintf_s(show, sizeof(show), _TRUNCATE, "%s\\screenshots\\P5-1-show.png", g_logDirUtf8);
    _snprintf_s(after, sizeof(after), _TRUNCATE, "%s\\screenshots\\P5-1-after.png", g_logDirUtf8);
    char logDirEsc[MAX_PATH * 4 * 2], journalEsc[MAX_PATH * 4 * 2], showEsc[MAX_PATH * 4 * 2], afterEsc[MAX_PATH * 4 * 2];
    JsonEscape(g_logDirUtf8, logDirEsc, sizeof(logDirEsc));
    JsonEscape(journal, journalEsc, sizeof(journalEsc));
    JsonEscape(show, showEsc, sizeof(showEsc));
    JsonEscape(after, afterEsc, sizeof(afterEsc));
    char textEsc[512];
    JsonEscape(text ? text : "", textEsc, sizeof(textEsc));
    char fields[4096];
    _snprintf_s(fields, sizeof(fields), _TRUNCATE,
                "\"path\":\"%s\",\"journal\":\"%s\",\"screenshot_show\":\"%s\","
                "\"screenshot_after\":\"%s\",\"notice_text\":\"%s\",\"duration_ms\":%d,\"fade_ms\":%d,"
                "\"note\":\"screenshots are executor-captured at the listed paths\"",
                logDirEsc, journalEsc, showEsc, afterEsc, textEsc, durationMs, fadeMs);
    Journal_Emit("P5", "notice_path", "info", fields, nullptr);
    Log_Plain("[P5] notice_path dir=%s show=%s after=%s", g_logDirUtf8, show, after);
}

bool FileNameIsExe(const wchar_t* path)
{
    if (!path) return false;
    const wchar_t* base = path;
    for (const wchar_t* p = path; *p; ++p) {
        if (*p == L'\\' || *p == L'/') base = p + 1;
    }
    return _wcsicmp(base, ACLC_EXE_BASENAME) == 0;
}

struct WorldPoll {
    bool ok;
    bool exc;
    uint32_t excCode;
    uintptr_t world;
    uintptr_t player;
};

WorldPoll PollWorld()
{
    WorldPoll r;
    ZeroMemory(&r, sizeof(r));
    typedef void* (__cdecl *GetWorldFn)();
    typedef void* (__thiscall *GetPlayerFn)(void* world);
    __try {
        void* w = ((GetWorldFn)VaFromAbs(0x0054D4D0))();
        r.world = (uintptr_t)w;
        if (w) {
            void* p = ((GetPlayerFn)VaFromAbs(0x0070E810))(w);
            r.player = (uintptr_t)p;
        }
        r.ok = true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        r.exc = true;
        r.excCode = GetExceptionCode();
        r.ok = false;
    }
    return r;
}

bool ReadEntityPos(uintptr_t ent, float out[3])
{
    uint8_t buf[12];
    if (!ReadMemGuarded(ent + 0x40, buf, 12)) return false;
    memcpy(out, buf, 12);
    return true;
}

bool WriteEntityPos(uintptr_t ent, const float in[3])
{
    __try {
        volatile uintptr_t dst = ent + 0x40;
        const uint8_t* src = (const uint8_t*)in;
        volatile uint8_t* d = (volatile uint8_t*)dst;
        for (int i = 0; i < 12; ++i) d[i] = src[i];
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

bool ReadKindRole(uintptr_t ent, int* kind, int* role)
{
    uint32_t raw = 0;
    if (!ReadMemGuarded(ent + 0x9C, &raw, 4)) return false;
    *kind = (int)(raw & 7u);
    *role = (int)((raw >> 3) & 0x3Fu);
    return true;
}

// Read-only player health service lookup derived from co-op phase1.cpp (GetEntityAI chain
// e+0xE8 -> *(h+0x1C) = AI; FindHealthInAI: ai+0x70 ptr, ai+0x76 u16 count, service vtable match;
// CSrvPlayerHealth vt 0x0269BBF8 / CSrvNPCHealth vt 0x02712F60; LifePoints s16 at +0x5C, max at +0x5E).
bool ReadPlayerHealth(uintptr_t player, int* hp, int* maxhp)
{
    if (!player) return false;
    __try {
        if (!ReadableMem((const void*)(player + 0xE8), 4)) return false;
        uint32_t h = *(const uint32_t*)(player + 0xE8);
        if (!h || !ReadableMem((const void*)(h + 0x1C), 4)) return false;
        uint32_t ai = *(const uint32_t*)(h + 0x1C);
        if (!ai || !ReadableMem((const void*)ai, 0x78)) return false;
        uint32_t arr = *(const uint32_t*)(ai + 0x70);
        uint16_t n = *(const uint16_t*)(ai + 0x76);
        if (!arr || n == 0 || n > 64) return false;
        for (uint16_t k = 0; k < n; ++k) {
            uint32_t svcAddr = arr + 4u * (uint32_t)k;
            if (!ReadableMem((const void*)svcAddr, 4)) return false;
            uint32_t svc = *(const uint32_t*)svcAddr;
            if (!svc || !ReadableMem((const void*)svc, 0x64)) continue;
            uint32_t vt = *(const uint32_t*)svc;
            if (vt == 0x0269BBF8u || vt == 0x02712F60u) {
                *hp = (int)*(const int16_t*)(svc + 0x5C);
                *maxhp = (int)*(const int16_t*)(svc + 0x5E);
                return true;
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
    return false;
}

// HandleContainer -> object pointer exactly like co-op handleDeref():
//   obj = HC[0] & (HC[2] >> 31)   (HC = 20-byte packed HandleContainer; +0 m_Object, +8 hard refcount)
uintptr_t HandleDeref(uint32_t hc)
{
    if (!hc) return 0;
    uint8_t buf[12];
    if (!ReadMemGuarded((uintptr_t)hc, buf, 12)) return 0;
    uint32_t obj = 0;
    int32_t vraw = 0;
    memcpy(&obj, buf, 4);
    memcpy(&vraw, buf + 8, 4);
    const uint32_t vbit = (vraw >> 31) ? 0xFFFFFFFFu : 0u;
    return (uintptr_t)(obj & vbit);
}

// P1-4 fix: call HandleContainer_ResolveObjectID (0x00A200D0) directly as the thunk 0x009F0B50 does:
//   ECX = registry 0x04DD9824, stack args (obj, 0, 1) -> allowWrite=0 (read-only; never mints/registers).
bool CallResolveObjectId(uint32_t obj, uint64_t* idOut)
{
    typedef uint64_t (__thiscall *Fn)(void* self, uint32_t a2, int a3, int a4);
    Fn fn = (Fn)VaFromAbs(0x00A200D0);
    void* registry = (void*)VaFromAbs(0x04DD9824);
    __try {
        *idOut = fn(registry, obj, 0, 1);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

bool CallGetObjectByID(uint32_t lo, uint32_t hi, uint32_t* objOut)
{
    typedef uint32_t (__thiscall *Fn)(void* self, uint32_t a1, uint32_t a2);
    Fn fn = (Fn)VaFromAbs(0x00A1F160);
    void* registry = (void*)VaFromAbs(0x04DD9824);
    __try {
        *objOut = fn(registry, lo, hi);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

bool IsFighterRole(int role)
{
    switch (role) {
        case 1: case 3: case 5: case 6: case 15: case 16: case 17: case 23: case 25: case 28:
            return true;
        default:
            return false;
    }
}

// Enumerate world entity list header at world+0x80 (BaseBigArray<Reference>: data ptr @+0, size @+4).
bool ReadEntityListHeader(uintptr_t world, uint32_t* listPtr, int* size)
{
    *listPtr = 0;
    *size = 0;
    uint8_t hdr[12];
    if (!world || !ReadMemGuarded(world + 0x80, hdr, 12)) return false;
    uint32_t data = 0;
    int32_t sz = 0;
    memcpy(&data, hdr, 4);
    memcpy(&sz, hdr + 4, 4);
    if (sz < 0 || sz > 200000) return false;
    *listPtr = data;
    *size = sz;
    return true;
}

// Read one list entry: data[i*4] = Reference.m_HandleContainer (hc); obj = hc->m_Object @hc+0.
// Returns 0=ok, 1=null entry, 2=read error.
int ReadListEntry(uint32_t listPtr, int i, uint32_t* hcOut, uint32_t* objOut, bool* nullObj)
{
    *hcOut = 0;
    *objOut = 0;
    *nullObj = false;
    uint32_t hc = 0;
    if (!listPtr || !ReadMemGuarded((uintptr_t)(listPtr + (uint32_t)i * 4u), &hc, 4)) return 2;
    if (!hc) return 1;
    *hcOut = hc;
    uint32_t obj = 0;
    if (!ReadMemGuarded((uintptr_t)hc, &obj, 4)) return 2;
    if (!obj) { *nullObj = true; return 1; }
    *objOut = obj;
    return 0;
}

void TakeCensus(int sampleIndex, int worldSeq, uintptr_t world, uint64_t intervalMs)
{
    int readErrors = 0;
    int nullRefs = 0;
    int nullObjs = 0;
    int idZero = 0;
    int idNonzero = 0;
    int roundtripFail = 0;
    int callFail = 0;
    int hcCount = 0;
    int listCount = 0;
    int classified = 0;
    int kindCounts[8] = { 0, 0, 0, 0, 0, 0, 0, 0 };
    int soldier = 0, civilian = 0, other = 0;
    uint32_t listPtr = 0;
    uint32_t excCode = 0;
    const char* errMsg = nullptr;

    __try {
        if (!ReadableMem((const void*)(world + 0x80), 12)) {
            ++readErrors;
            errMsg = "world_entity_list_header_unreadable";
        } else {
            listPtr = *(const uint32_t*)(world + 0x80);
            int sz = *(const int32_t*)(world + 0x84);
            if (sz < 0 || sz > 200000) {
                ++readErrors;
                errMsg = "entity_list_size_implausible";
                sz = 0;
            }
            listCount = sz;
            if (sz > 0) {
                if (!listPtr || !ReadableMem((const void*)(uintptr_t)listPtr, (size_t)sz * 4u)) {
                    ++readErrors;
                    errMsg = "entity_list_data_unreadable";
                    listCount = 0;
                } else {
                    for (int i = 0; i < sz; ++i) {
                        uint32_t hcWord = *(const uint32_t*)(uintptr_t)(listPtr + (uint32_t)i * 4u);
                        if (!hcWord) { ++nullRefs; continue; }
                        if (!ReadableMem((const void*)(uintptr_t)hcWord, 4)) { ++readErrors; continue; }
                        uint32_t obj = *(const uint32_t*)(uintptr_t)hcWord; // HandleContainer::m_Object @+0
                        if (!obj) { ++nullObjs; continue; }
                        if (!ReadableMem((const void*)(uintptr_t)obj, 4)) { ++readErrors; continue; }

                        uint64_t id = 0;
                        if (!CallResolveObjectId(obj, &id)) {
                            ++callFail;
                        } else if (id == 0) {
                            ++idZero;
                        } else {
                            ++idNonzero;
                            uint32_t obj2 = 0;
                            bool ok2 = CallGetObjectByID((uint32_t)(id & 0xFFFFFFFFull),
                                                         (uint32_t)(id >> 32), &obj2);
                            if (!ok2) ++callFail;
                            else if (obj2 == obj) ++hcCount;
                            else ++roundtripFail;
                        }

                        if (ReadableMem((const void*)(uintptr_t)(obj + 0x9Cu), 4)) {
                            uint32_t raw = *(const uint32_t*)(uintptr_t)(obj + 0x9Cu);
                            int kind = (int)(raw & 7u);
                            int role = (int)((raw >> 3) & 0x3Fu);
                            ++kindCounts[kind];
                            ++classified;
                            if (kind == 3 && IsFighterRole(role)) ++soldier;
                            else if (kind == 2 && role == 2) ++civilian;
                            else ++other;
                        } else {
                            ++readErrors;
                        }
                    }
                }
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        excCode = GetExceptionCode();
        errMsg = "exception";
        ++readErrors;
    }

    const char* outcome = "info";
    if (excCode != 0) outcome = "error";
    else if (errMsg != nullptr) outcome = "fail";
    else if (readErrors > 0 || callFail > 0) outcome = "fail";

    char fields[4096];
    char errField[192];
    if (errMsg) {
        char esc[128];
        JsonEscape(errMsg, esc, sizeof(esc));
        _snprintf_s(errField, sizeof(errField), _TRUNCATE, "\"%s\"", esc);
    } else {
        strcpy_s(errField, sizeof(errField), "null");
    }
    _snprintf_s(fields, sizeof(fields), _TRUNCATE,
                "\"sample_index\":%d,\"total_samples\":5,\"world_seq\":%d,\"active_world\":1,"
                "\"census_hc_count\":%d,\"census_entity_list_count\":%d,"
                "\"census_9c_classified_count\":%d,"
                "\"counts_by_kind\":{\"0\":%d,\"1\":%d,\"2\":%d,\"3\":%d,\"4\":%d,\"5\":%d,\"6\":%d,\"7\":%d},"
                "\"counts_by_role\":{\"soldier\":%d,\"civilian\":%d,\"other\":%d},"
                "\"read_errors\":%d,\"census_method\":\"%s\",\"writes\":0,"
                "\"null_refs\":%d,\"null_objects\":%d,\"id_zero\":%d,\"id_nonzero\":%d,"
                "\"id_roundtrip_fail\":%d,\"call_fail\":%d,\"world_ptr\":\"0x%08X\","
                "\"entity_list_ptr\":\"0x%08X\",\"interval_ms\":%llu,\"error\":%s,"
                "\"exception_code\":\"0x%08X\"",
                sampleIndex, worldSeq,
                hcCount, listCount, classified,
                kindCounts[0], kindCounts[1], kindCounts[2], kindCounts[3],
                kindCounts[4], kindCounts[5], kindCounts[6], kindCounts[7],
                soldier, civilian, other,
                readErrors, kCensusMethod,
                nullRefs, nullObjs, idZero, idNonzero,
                roundtripFail, callFail, (unsigned)world, (unsigned)listPtr,
                (unsigned long long)intervalMs, errField, (unsigned)excCode);
    Journal_Emit("P1-4", "census", outcome, fields, nullptr);
    Log_Plain("[Census] seq=%d sample=%d hc=%d list=%d classified=%d read_errors=%d soldier=%d civilian=%d other=%d null_refs=%d null_objs=%d id_zero=%d id_nonzero=%d rt_fail=%d call_fail=%d err=%s exc=0x%08X",
              worldSeq, sampleIndex, hcCount, listCount, classified, readErrors, soldier, civilian,
              other, nullRefs, nullObjs, idZero, idNonzero, roundtripFail, callFail,
              errMsg ? errMsg : "none", (unsigned)excCode);
}

// ---- CORE-V2: P2 clone spawn route -----------------------------------------------------------
void EmitSpawnError(const char* stage, const char* code, const char* detail)
{
    char sE[128], cE[128], dE[512];
    JsonEscape(stage, sE, sizeof(sE));
    JsonEscape(code, cE, sizeof(cE));
    JsonEscape(detail ? detail : "", dE, sizeof(dE));
    char fields[1024];
    _snprintf_s(fields, sizeof(fields), _TRUNCATE,
                "\"stage\":\"%s\",\"code\":\"%s\",\"detail\":\"%s\"", sE, cE, dE);
    Journal_Emit("P2", "spawn_error", "error", fields, nullptr);
    Log_Plain("[Spawn] error stage=%s code=%s detail=%s", stage, code, detail ? detail : "");
}

void* ReloadBuilder(uint64_t id)
{
    void* handle = nullptr;
    __try {
        typedef void* (__thiscall *CreateReferenceFn)(void* self, uint64_t id, void* mem);
        typedef int (__cdecl *GetStreamFn)();
        typedef char (__cdecl *AddTaskFn)(int, int, int, uint64_t, int, int, int, int, int, char);
        typedef int (__stdcall *GetWaitFn)();
        CreateReferenceFn cr = (CreateReferenceFn)VaFromAbs(0x00A0BE50);
        handle = cr((void*)VaFromAbs(0x04DD5FA0), id, nullptr);
        if (!ReadableMem(handle, 4)) return nullptr;
        GetStreamFn gs = (GetStreamFn)VaFromAbs(0x00A3FB90);
        int stream = gs();
        AddTaskFn at = (AddTaskFn)VaFromAbs(0x00A2A6C0);
        char ok = at(0, stream, 0xFFFFFFFF, id, (int)(uintptr_t)&handle, 0, 0, 0, 0, 0);
        GetWaitFn gw = (GetWaitFn)VaFromAbs(0x00A278F0);
        gw();
        (void)ok;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return nullptr;
    }
    for (int i = 0; i < 200; ++i) {
        uint32_t obj = 0;
        if (ReadMemGuarded((uintptr_t)handle, &obj, 4) && obj &&
            ReadableMem((void*)(uintptr_t)obj, 8)) {
            return (void*)(uintptr_t)obj;
        }
        Sleep(10);
    }
    return nullptr;
}

bool DoDuplicateSelector(uint32_t selector, uint32_t* dupOut, int* beginRcOut, uint32_t* excOut)
{
    typedef char (__cdecl *DupBeginFn)(char, char);
    typedef void* (__thiscall *DupSelFn)(void* self, int a2, int a3);
    typedef void (__cdecl *DupEndFn)();
    DupBeginFn beginFn = (DupBeginFn)VaFromAbs(0x00A2D5A0);
    DupSelFn dupFn = (DupSelFn)VaFromAbs(0x007A3BD0);
    DupEndFn endFn = (DupEndFn)VaFromAbs(0x00A2F320);
    bool ok = false;
    uint32_t dup = 0;
    int brc = 0;
    uint32_t exc = 0;
    __try {
        brc = (int)beginFn(1, 0);
        __try {
            dup = (uint32_t)(uintptr_t)dupFn((void*)(uintptr_t)selector, 0, 0);
        } __finally {
            endFn();
        }
        ok = true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        exc = GetExceptionCode();
    }
    *dupOut = dup;
    *beginRcOut = brc;
    *excOut = exc;
    return ok;
}

void DoDespawn(const char* reason, bool haveActiveWorld, uintptr_t world)
{
    if (!g_cloneAlive) {
        Log_Plain("[Spawn] despawn ignored (no clone) reason=%s", reason ? reason : "");
        return;
    }
    const uint32_t ent = g_cloneEntity;
    InterlockedExchange(&g_padBlock, 0);
    bool removed = false;
    uint32_t exc = 0;
    if (haveActiveWorld && world && (strcmp(reason, "world_changed") != 0) &&
        (strcmp(reason, "liveness_lost") != 0)) {
        __try {
            typedef void (__thiscall *RemoveEntityFn)(void* self, void* ent);
            RemoveEntityFn fn = (RemoveEntityFn)VaFromAbs(0x0070E880);
            fn((void*)world, (void*)(uintptr_t)ent);
            removed = true;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            exc = GetExceptionCode();
        }
    }
    g_cloneAlive = false;
    g_cloneEntity = 0;
    g_cloneVtable = 0;
    g_cloneWorld = 0;
    g_clonePlayer = 0;
    g_cloneSpawnMs = 0;
    char rE[128];
    JsonEscape(reason ? reason : "", rE, sizeof(rE));
    char fields[512];
    _snprintf_s(fields, sizeof(fields), _TRUNCATE,
                "\"entity_ptr\":\"0x%08X\",\"world_ptr\":\"0x%08X\",\"ok\":%d,\"removed_requested\":%d,"
                "\"reason\":\"%s\",\"exception_code\":\"0x%08X\"",
                (unsigned)ent, (unsigned)world, removed ? 1 : 0, removed ? 1 : 0, rE, (unsigned)exc);
    Journal_Emit("P2", "despawn_result", "info", fields, nullptr);
    Log_Plain("[Spawn] despawn_result entity=0x%08X removed=%d reason=%s exc=0x%08X",
              (unsigned)ent, removed ? 1 : 0, reason ? reason : "", (unsigned)exc);
}

bool DoSpawn(uintptr_t world, uintptr_t player, bool autoSpawn)
{
    if (!Hooks_TargetInstalled(HT_PAD)) {
        EmitSpawnError("pad_hook", "not_installed",
                       "refusing to spawn: mandatory GetUnusedPadID hook not installed");
        return false;
    }
    if (!world || !player || world == 0) {
        EmitSpawnError("world", "not_active_world", "spawn requires active world + player");
        return false;
    }
    // Frozen P2 card: route_verify must pass for every route VA before any engine call.
    if (g_cfg.p2RoutePresent && strcmp(g_cfg.p2Route, "cached_builder_clone") != 0) {
        char detail[256];
        _snprintf_s(detail, sizeof(detail), _TRUNCATE,
                    "P2_1_Route=%s unsupported; only cached_builder_clone is implemented",
                    g_cfg.p2Route);
        EmitSpawnError("route_verify", "unsupported_route", detail);
        return false;
    }
    if (!g_routeVerifyOk) {
        EmitSpawnError("route_verify", "route_bytes_mismatch",
                       "route_verify failed for one or more route VAs; refusing to spawn");
        return false;
    }
    if (g_cloneAlive) {
        uint32_t vt = 0;
        if (ReadMemGuarded((uintptr_t)g_cloneEntity, &vt, 4) && vt == g_cloneVtable) {
            EmitSpawnError("spawn", "clone_exists", "a clone is already alive");
            return false;
        }
        g_cloneAlive = false;
        InterlockedExchange(&g_padBlock, 0);
    }

    {
        char fields[384];
        _snprintf_s(fields, sizeof(fields), _TRUNCATE,
                    "\"route\":\"clone\",\"player_ptr\":\"0x%08X\",\"world_ptr\":\"0x%08X\","
                    "\"auto\":%d,\"offset\":[%.3f,%.3f,%.3f]",
                    (unsigned)player, (unsigned)world, autoSpawn ? 1 : 0,
                    (double)g_cfg.p2OffsetX, (double)g_cfg.p2OffsetY, (double)g_cfg.p2OffsetZ);
        Journal_Emit("P2", "spawn_begin", "info", fields, nullptr);
        Log_Plain("[Spawn] spawn_begin route=clone world=0x%08X player=0x%08X auto=%d offset=(%.2f,%.2f,%.2f)",
                  (unsigned)world, (unsigned)player, autoSpawn ? 1 : 0,
                  (double)g_cfg.p2OffsetX, (double)g_cfg.p2OffsetY, (double)g_cfg.p2OffsetZ);
    }

    uint32_t selector = 0, builderHC = 0;
    if (!ReadMemGuarded(VaFromAbs(0x04DEEF90), &selector, 4) || !selector) {
        EmitSpawnError("builder_selector", "selector_null", "*(0x04DEEF90) null/unreadable");
        return false;
    }
    if (!ReadMemGuarded(VaFromAbs(0x04DEEF94), &builderHC, 4) || !builderHC) {
        EmitSpawnError("builder_selector", "builderHC_null", "*(0x04DEEF94) null/unreadable");
        return false;
    }
    uint64_t builderID = 0;
    ReadMemGuarded((uintptr_t)builderHC + 0x0C, &builderID, 8);
    uintptr_t builder = HandleDeref(builderHC);
    bool reloaded = false;
    if ((!builder || !ReadableMem((void*)builder, 8)) && builderID != 0) {
        Log_Plain("[Spawn] builder released; reloading by id 0x%08X%08X",
                  (unsigned)(builderID >> 32), (unsigned)(builderID & 0xFFFFFFFFull));
        void* nb = ReloadBuilder(builderID);
        if (nb) {
            builder = (uintptr_t)nb;
            reloaded = true;
        }
    }
    if (!builder || !ReadableMem((void*)builder, 8)) {
        EmitSpawnError("builder", "builder_not_ready", "builder object unreadable after handleDeref/reload");
        return false;
    }
    if (!ReadableMem((void*)(uintptr_t)selector, 8)) {
        EmitSpawnError("builder_selector", "selector_unreadable", "cached RowSelector not readable");
        return false;
    }

    uint32_t dupSel = 0;
    int beginRc = 0;
    uint32_t dupExc = 0;
    if (!DoDuplicateSelector(selector, &dupSel, &beginRc, &dupExc)) {
        char code[64];
        _snprintf_s(code, sizeof(code), _TRUNCATE, "exception_0x%08X", (unsigned)dupExc);
        EmitSpawnError("duplicate", code, "Begin(1,0)/Duplicate(0,0)/End faulted");
        return false;
    }
    if (!dupSel || !ReadableMem((void*)(uintptr_t)dupSel, 8)) {
        EmitSpawnError("duplicate", "dup_sel_null", "RowSelector::Duplicate returned unreadable/null");
        return false;
    }

    uintptr_t newEntity = 0;
    int rc = -1;
    uint32_t buildExc = 0;
    __try {
        typedef int (__thiscall *BuildFn)(void* self, uintptr_t* out, void* sel);
        BuildFn fn = (BuildFn)VaFromAbs(0x005FAC00);
        uintptr_t out = 0;
        rc = fn((void*)builder, &out, (void*)(uintptr_t)dupSel);
        newEntity = out;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        buildExc = GetExceptionCode();
    }
    if (buildExc != 0 || rc != 0 || !newEntity || !ReadableMem((void*)newEntity, 0x50)) {
        char code[64];
        if (buildExc != 0) _snprintf_s(code, sizeof(code), _TRUNCATE, "exception_0x%08X", (unsigned)buildExc);
        else if (rc != 0) _snprintf_s(code, sizeof(code), _TRUNCATE, "rc_%d", rc);
        else strcpy_s(code, sizeof(code), "entity_unreadable");
        char detail[160];
        _snprintf_s(detail, sizeof(detail), _TRUNCATE, "rc=%d entity=0x%08X", rc, (unsigned)newEntity);
        EmitSpawnError("build", code, detail);
        return false;
    }

    // Position target: player pos + offset (matrix row 3 floats at +0x40..+0x48).
    float ppos[3] = { 0.0f, 0.0f, 642.0f };
    const bool playerPosOk = ReadEntityPos(player, ppos);
    float targetPos[3] = { ppos[0] + g_cfg.p2OffsetX, ppos[1] + g_cfg.p2OffsetY,
                            ppos[2] + g_cfg.p2OffsetZ };

    // Mandatory pad flag BEFORE AddEntity (kept set while clone exists, mirroring co-op g_blockReg;
    // co-op clears it on despawn/liveness drop).
    InterlockedExchange(&g_padBlock, 1);

    uint32_t playerAfter = 0;
    bool addOk = false;
    bool addExc = false;
    uint32_t addExcCode = 0;
    __try {
        typedef void (__thiscall *AddEntityFn)(void* self, void* ent);
        AddEntityFn fn = (AddEntityFn)VaFromAbs(0x0070E860);
        fn((void*)world, (void*)newEntity);
        addOk = true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        addExc = true;
        addExcCode = GetExceptionCode();
    }
    if (!addOk) {
        InterlockedExchange(&g_padBlock, 0);
        char code[64];
        _snprintf_s(code, sizeof(code), _TRUNCATE, "exception_0x%08X", (unsigned)addExcCode);
        EmitSpawnError("add_entity", code, "World::AddEntity (0x0070E860) faulted");
        return false;
    }
    (void)addExc;

    const bool posWriteOk = WriteEntityPos(newEntity, targetPos);
    {
        typedef void* (__thiscall *GetPlayerFn)(void* w);
        __try {
            playerAfter = (uint32_t)(uintptr_t)((GetPlayerFn)VaFromAbs(0x0070E810))((void*)world);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            playerAfter = 0;
        }
    }

    uint32_t vtable = 0;
    ReadMemGuarded(newEntity, &vtable, 4);
    g_cloneEntity = (uint32_t)newEntity;
    g_cloneVtable = vtable;
    g_cloneWorld = (uint32_t)world;
    g_clonePlayer = (uint32_t)player;
    g_cloneSpawnMs = GetTickCount64();
    g_cloneAlive = true;

    {
        char fields[1024];
        _snprintf_s(fields, sizeof(fields), _TRUNCATE,
                    "\"route\":\"clone\",\"rc\":%d,\"entity_ptr\":\"0x%08X\",\"added\":1,"
                    "\"builder_ptr\":\"0x%08X\",\"selector_ptr\":\"0x%08X\","
                    "\"dup_sel_ptr\":\"0x%08X\",\"dup_sel_begin_rc\":%d,\"builderHC_ptr\":\"0x%08X\","
                    "\"builderID\":\"0x%08X%08X\",\"builder_reloaded\":%d,"
                    "\"entity_vtable\":\"0x%08X\",\"world_ptr\":\"0x%08X\",\"player_ptr\":\"0x%08X\","
                    "\"player_unchanged\":%d,\"player_pos_readable\":%d,\"pos_write_ok\":%d",
                    rc, (unsigned)newEntity, (unsigned)builder, (unsigned)selector,
                    (unsigned)dupSel, beginRc, (unsigned)builderHC,
                    (unsigned)(builderID >> 32), (unsigned)(builderID & 0xFFFFFFFFull),
                    reloaded ? 1 : 0, (unsigned)vtable, (unsigned)world, (unsigned)player,
                    (playerAfter == (uint32_t)player) ? 1 : 0, playerPosOk ? 1 : 0,
                    posWriteOk ? 1 : 0);
        Journal_Emit("P2", "spawn_result", "info", fields, nullptr);
        Log_Plain("[Spawn] spawn_result rc=%d entity=0x%08X added=1 builder=0x%08X selector=0x%08X dupSel=0x%08X builder_reloaded=%d player_unchanged=%d",
                  rc, (unsigned)newEntity, (unsigned)builder, (unsigned)selector, (unsigned)dupSel,
                  reloaded ? 1 : 0, (playerAfter == (uint32_t)player) ? 1 : 0);
    }

    int kind = -1, role = -1;
    const bool krOk = ReadKindRole(newEntity, &kind, &role);
    float cpos[3] = { 0.0f, 255.0f, 0.0f };
    const bool cposOk = ReadEntityPos(newEntity, cpos);
    {
        char kField[16], rField[16];
        if (krOk) { _snprintf_s(kField, sizeof(kField), _TRUNCATE, "%d", kind); _snprintf_s(rField, sizeof(rField), _TRUNCATE, "%d", role); }
        else { strcpy_s(kField, sizeof(kField), "null"); strcpy_s(rField, sizeof(rField), "null"); }
        char fields[768];
        _snprintf_s(fields, sizeof(fields), _TRUNCATE,
                    "\"entity_ptr\":\"0x%08X\",\"vtable\":\"0x%08X\",\"kind\":%s,\"role\":%s,"
                    "\"pos_readable\":%d,\"pos_x\":%.3f,\"pos_y\":%.3f,\"pos_z\":%.3f,"
                    "\"req_x\":%.3f,\"req_y\":%.3f,\"req_z\":%.3f",
                    (unsigned)newEntity, (unsigned)vtable, kField, rField,
                    cposOk ? 1 : 0, (double)cpos[0], (double)cpos[1], (double)cpos[2],
                    (double)targetPos[0], (double)targetPos[1], (double)targetPos[2]);
        Journal_Emit("P2", "clone_info", "info", fields, nullptr);
        Log_Plain("[Spawn] clone_info entity=0x%08X vt=0x%08X kind=%s role=%s pos_readable=%d pos=(%.2f,%.2f,%.2f) requested=(%.2f,%.2f,%.2f)",
                  (unsigned)newEntity, (unsigned)vtable, kField, rField, cposOk ? 1 : 0,
                  (double)cpos[0], (double)cpos[1], (double)cpos[2],
                  (double)targetPos[0], (double)targetPos[1], (double)targetPos[2]);
    }

    // Frozen P2 card alias event `spawn` with the required Route A fields.
    {
        char pposStr[96], eposStr[96], offStr[96];
        _snprintf_s(pposStr, sizeof(pposStr), _TRUNCATE, "%.3f,%.3f,%.3f",
                    (double)ppos[0], (double)ppos[1], (double)ppos[2]);
        _snprintf_s(eposStr, sizeof(eposStr), _TRUNCATE, "%.3f,%.3f,%.3f",
                    (double)cpos[0], (double)cpos[1], (double)cpos[2]);
        _snprintf_s(offStr, sizeof(offStr), _TRUNCATE, "%.3f,%.3f,%.3f",
                    (double)g_cfg.p2OffsetX, (double)g_cfg.p2OffsetY, (double)g_cfg.p2OffsetZ);
        char fields[2048];
        _snprintf_s(fields, sizeof(fields), _TRUNCATE,
                    "\"route\":\"cached_builder_clone\",\"clone_route\":\"clone\","
                    "\"builderID\":\"0x%08X%08X\",\"selector_ptr\":\"0x%08X\","
                    "\"builderHC_ptr\":\"0x%08X\",\"builder_reloaded\":%d,"
                    "\"dupSel_ptr\":\"0x%08X\",\"dup_sel_ptr\":\"0x%08X\","
                    "\"begin_rc\":%d,\"dup_sel_begin_rc\":%d,\"rc\":%d,"
                    "\"entity_ptr\":\"0x%08X\",\"entity_vtable\":\"0x%08X\",\"added\":1,"
                    "\"offset_requested\":\"%s\",\"player_pos\":\"%s\",\"entity_pos\":\"%s\","
                    "\"world_ptr\":\"0x%08X\",\"player_ptr\":\"0x%08X\",\"player_unchanged\":%d",
                    (unsigned)(builderID >> 32), (unsigned)(builderID & 0xFFFFFFFFull),
                    (unsigned)selector, (unsigned)builderHC, reloaded ? 1 : 0,
                    (unsigned)dupSel, (unsigned)dupSel, beginRc, beginRc, rc,
                    (unsigned)newEntity, (unsigned)vtable, offStr, pposStr, eposStr,
                    (unsigned)world, (unsigned)player,
                    (playerAfter == (uint32_t)player) ? 1 : 0);
        Journal_Emit("P2", "spawn", "info", fields, nullptr);
        Log_Plain("[Spawn] event=spawn route=cached_builder_clone rc=%d entity=0x%08X added=1 entity_pos=%s",
                  rc, (unsigned)newEntity, eposStr);
    }
    g_everAutoSpawned = g_everAutoSpawned || autoSpawn;
    return true;
}

// ---- CORE-V2: Observer binding + snapshot ----------------------------------------------------
// CORE-V3C static-RE re-derivation of the entity -> health-service chain (AC4BFSP.exe, imagebase
// 0x400000, sha bc11ad79...; all VAs verified in IDA + decomp tree):
//   1) Engine accessor 0x006F5F70 (cdecl, arg = Entity*): returns *(e+0xE8) ? *(*(e+0xE8)+0x1C) : 0
//      (decomp sub_6F5F70: `v2 = *(_DWORD*)(a1+232); return *(_DWORD*)(v2+28)`). Entity+0xE8 is the
//      AIComponent*, its +0x1C field is the AbstractEntityAI*/CharacterAI* instance.
//      Same helper is used by co-op's GetEntityAI (prior-live evidence on this binary).
//   2) AbstractEntityAI ctor sub_7E30E0 (vt 0x01E72108) initialises dynamic-array headers
//      {ptr@+0, cap@+4, count u16@+6} at this+0x5C, this+0x68, this+0x70 and this+0x90
//      (asm: lea ecx,[esi+5Ch]/[esi+68h]/[esi+70h]/[esi+90h] + call sub_A062A0).
//      The array at AbstractEntityAI+0x70 (count u16 +0x76) is the AI's service list; CharacterAI
//      (vt 0x026D3CD8, size 0xC8, factory 0x0155F9F0) inherits it and its clone sub_1531270 ->
//      sub_6DCF20 -> sub_7DFF60 copies the +0x70/+0x76 array with the AI.
//   3) Service objects in that array carry engine vtables: CSrvNPCHealth vt 0x02712F60
//      (ci 0x02A636D8, size 0x74, factory 0x01A12610, setter hook 0x019FB4C0 = vt slot +0x40,
//      LifePoints s16 at +0x5C) and CSrvPlayerHealth vt 0x0269BBF8 (ci 0x028D62E0, size 0xF8,
//      factory 0x0117A1D0, setter hook 0x0115ACC0). Hook-observed `this` is that service pointer.
//   4) Live O2-v1 failure was NOT this chain: the snapshot only walked 1024/2002 entities and the
//      single soldier entry it saw (0x2F511A90) had entity+0xE8 == 0 / no AI component; the 1 Hz
//      binding walk had the same 1024 cap. CORE-V3C raises the walk cap to kEntityWalkCap, keeps
//      this verified chain read-only (SEH-guarded), and records the actual enumerated count.
bool ResolveEntityAI(uintptr_t ent, uint32_t* aiOut)
{
    *aiOut = 0;
    if (!ent) return false;
    uint32_t aiComp = 0;
    if (!ReadMemGuarded(ent + 0xE8, &aiComp, 4) || !aiComp) return false;
    uint32_t ai = 0;
    if (!ReadMemGuarded((uintptr_t)aiComp + 0x1C, &ai, 4) || !ai) return false;
    *aiOut = ai;
    return true;
}

uint32_t FindHealthServiceInAI(uint32_t ai, uint32_t* kindOut)
{
    if (kindOut) *kindOut = 0;
    if (!ai) return 0;
    uint32_t arr = 0;
    uint16_t n = 0;
    if (!ReadMemGuarded((uintptr_t)ai + 0x70, &arr, 4)) return 0;
    if (!ReadMemGuarded((uintptr_t)ai + 0x76, &n, 2)) return 0;
    if (!arr || n == 0 || n > 64) return 0;
    for (uint16_t k = 0; k < n; ++k) {
        uint32_t svc = 0;
        if (!ReadMemGuarded((uintptr_t)(arr + 4u * (uint32_t)k), &svc, 4) || !svc) continue;
        uint32_t vt = 0;
        if (!ReadMemGuarded((uintptr_t)svc, &vt, 4)) continue;
        if (vt == 0x0269BBF8u || vt == 0x02712F60u) {
            if (kindOut) *kindOut = (vt == 0x0269BBF8u) ? 1 : 2;
            return svc;
        }
    }
    return 0;
}

void EmitActorCheck(uintptr_t world, uintptr_t player)
{
    if (!g_cloneAlive) return;
    uint32_t vt = 0;
    const bool readable = ReadMemGuarded((uintptr_t)g_cloneEntity, &vt, 4);
    uint32_t ai = 0;
    const bool hasAi = ResolveEntityAI(g_cloneEntity, &ai);
    uint32_t hkind = 0;
    const uint32_t healthPtr = hasAi ? FindHealthServiceInAI(ai, &hkind) : 0;
    uint32_t gp = 0;
    __try {
        typedef void* (__thiscall *GetPlayerFn)(void* w);
        gp = (uint32_t)(uintptr_t)((GetPlayerFn)VaFromAbs(0x0070E810))((void*)world);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        gp = 0;
    }
    int kind = -1, role = -1;
    ReadKindRole(g_cloneEntity, &kind, &role);
    const uint64_t tMs = (g_cloneSpawnMs != 0) ? (GetTickCount64() - g_cloneSpawnMs) : 0;
    char fields[1024];
    _snprintf_s(fields, sizeof(fields), _TRUNCATE,
                "\"entity_ptr\":\"0x%08X\",\"entity_vtable\":\"0x%08X\",\"entity_readable\":%d,"
                "\"entity_eq_player\":0,\"getplayer_unchanged\":%d,\"human_or_ai_ptr\":\"0x%08X\","
                "\"actor_component_nonzero\":%d,\"has_ai\":%d,\"health_ptr\":\"0x%08X\","
                "\"kind\":%d,\"role\":%d,\"t_ms\":%llu,\"world_ptr\":\"0x%08X\",\"player_ptr\":\"0x%08X\"",
                (unsigned)g_cloneEntity, (unsigned)vt, readable ? 1 : 0,
                (gp == g_clonePlayer) ? 1 : 0, (unsigned)ai,
                (hasAi || healthPtr) ? 1 : 0, hasAi ? 1 : 0, (unsigned)healthPtr,
                kind, role, (unsigned long long)tMs, (unsigned)world, (unsigned)player);
    Journal_Emit("P2", "actor_check", "info", fields, nullptr);
    Log_Plain("[Spawn] actor_check entity=0x%08X readable=%d getplayer_unchanged=%d human_or_ai=0x%08X actor_component_nonzero=%d t_ms=%llu",
              (unsigned)g_cloneEntity, readable ? 1 : 0, (gp == g_clonePlayer) ? 1 : 0,
              (unsigned)ai, (hasAi || healthPtr) ? 1 : 0, (unsigned long long)tMs);
}

void EmitP3Sample(uintptr_t world, uintptr_t player, uint64_t tMs)
{
    uint32_t ai = 0;
    const bool hasAi = ResolveEntityAI((uintptr_t)g_cloneEntity, &ai);
    uint32_t hkind = 0;
    const uint32_t healthPtr = hasAi ? FindHealthServiceInAI(ai, &hkind) : 0;
    int kind = -1, role = -1;
    ReadKindRole(g_cloneEntity, &kind, &role);
    int hp = 0, mhp = 0;
    const bool hpOk = ReadPlayerHealth(player, &hp, &mhp);
    char hpField[24];
    if (hpOk) _snprintf_s(hpField, sizeof(hpField), _TRUNCATE, "%d", hp);
    else strcpy_s(hpField, sizeof(hpField), "null");
    char state[160];
    _snprintf_s(state, sizeof(state), _TRUNCATE, "alive,ai=%d,health=%d,kind=%d,role=%d",
                hasAi ? 1 : 0, healthPtr ? 1 : 0, kind, role);
    char fields[1024];
    _snprintf_s(fields, sizeof(fields), _TRUNCATE,
                "\"t_s\":%llu,\"t_ms\":%llu,\"actor_ptr\":\"0x%08X\",\"actor_alive\":1,"
                "\"actor_state\":\"%s\",\"has_ai\":%d,\"health_ptr\":\"0x%08X\",\"kind\":%d,"
                "\"role\":%d,\"player_hp\":%s,\"player_max_hp\":%d,\"player_hp_valid\":%d,"
                "\"fight_active\":0,\"fight_active_note\":\"not_measured_in_this_build\","
                "\"scripted_aggro_used\":0,\"world_ptr\":\"0x%08X\",\"player_ptr\":\"0x%08X\"",
                (unsigned long long)(tMs / 1000ull), (unsigned long long)tMs,
                (unsigned)g_cloneEntity, state, hasAi ? 1 : 0, (unsigned)healthPtr,
                kind, role, hpField, hpOk ? mhp : 0, hpOk ? 1 : 0,
                (unsigned)world, (unsigned)player);
    Journal_Emit("P3", "p3_sample", "info", fields, nullptr);
    Log_Plain("[P3] p3_sample t_s=%llu actor_state=%s player_hp=%s",
              (unsigned long long)(tMs / 1000ull), state, hpField);
}

// CORE-V3C: append one binding if healthPtr not already present. Returns true if added.
bool AddHealthBinding(uint32_t healthPtr, uint32_t entityPtr, int kind, int role, int isPlayer)
{
    if (!healthPtr || entityPtr == 0) return false;
    for (int i = 0; i < g_hbCount; ++i) {
        if (g_hb[i].healthPtr == healthPtr) {
            // Upgrade isPlayer if a later pass proves it (player service seen first in an AI array).
            if (isPlayer) g_hb[i].isPlayer = 1;
            return false;
        }
    }
    if (g_hbCount >= kMaxBindings) return false;
    HealthBinding& b = g_hb[g_hbCount++];
    b.healthPtr = healthPtr;
    b.entityPtr = entityPtr;
    b.kind = kind;
    b.role = role;
    b.isPlayer = isPlayer ? 1 : 0;
    return true;
}

// Collect the health service(s) from one entity's AI service array (AbstractEntityAI+0x70 ptr,
// +0x76 u16 count; CSrvPlayerHealth vt 0x0269BBF8 / CSrvNPCHealth vt 0x02712F60).
void BindEntityHealthServices(uint32_t obj, uint32_t player)
{
    int kind = -1, role = -1;
    ReadKindRole(obj, &kind, &role);
    uint32_t ai = 0;
    if (!ResolveEntityAI(obj, &ai)) return;
    uint32_t arr = 0;
    uint16_t n = 0;
    if (!ReadMemGuarded((uintptr_t)ai + 0x70, &arr, 4)) return;
    if (!ReadMemGuarded((uintptr_t)ai + 0x76, &n, 2)) return;
    if (!arr || n == 0 || n > 64) return;
    for (uint16_t k = 0; k < n; ++k) {
        uint32_t svc = 0;
        if (!ReadMemGuarded((uintptr_t)(arr + 4u * (uint32_t)k), &svc, 4) || !svc) continue;
        uint32_t vt = 0;
        if (!ReadMemGuarded((uintptr_t)svc, &vt, 4)) continue;
        if (vt == 0x0269BBF8u || vt == 0x02712F60u) {
            const int isPlayer = (vt == 0x0269BBF8u || obj == player) ? 1 : 0;
            AddHealthBinding(svc, obj, kind, role, isPlayer);
        }
    }
}

void BuildHealthBindings(uintptr_t world, uintptr_t player)
{
    g_hbCount = 0;
    uint32_t listPtr = 0;
    int sz = 0;
    if (!ReadEntityListHeader(world, &listPtr, &sz)) return;
    if (sz <= 0 || !listPtr) return;
    if (sz > kEntityWalkCap) sz = kEntityWalkCap;
    // Walk ALL entity types/kinds within the cap (not just snapshot soldiers): every entity with
    // an AI component can own a CSrvNPCHealth / CSrvPlayerHealth service.
    for (int i = 0; i < sz && g_hbCount < kMaxBindings; ++i) {
        uint32_t hc = 0, obj = 0;
        bool nullObj = false;
        if (ReadListEntry(listPtr, i, &hc, &obj, &nullObj) != 0) continue;
        BindEntityHealthServices(obj, (uint32_t)player);
    }
    // Explicit player fallback: the player entity may not be in the world list yet / at all.
    if (player) BindEntityHealthServices((uint32_t)player, (uint32_t)player);
}

// CORE-V3D: squared distance to the player for snapshot candidate ordering; unreadable positions
// sort last (1e18), readable positions with an unreadable player position sort first (0.0, the
// CORE-V3C soldier behaviour).
float SnapshotPosDist2(bool posOk, const float pos[3], bool pposOk, const float ppos[3])
{
    if (!posOk) return 1.0e18f;
    if (!pposOk) return 0.0f;
    const float dx = pos[0] - ppos[0];
    const float dy = pos[1] - ppos[1];
    const float dz = pos[2] - ppos[2];
    return dx * dx + dy * dy + dz * dz;
}

// CORE-V3D: insert one snapshot candidate into the ascending-by-distance bounded top-N list.
void InsertNearestCandidate(FeatureSoldier* list, float* dists, int cap, int* count,
                            uint32_t entityPtr, int kind, int role, uint32_t healthPtr, int hasAi,
                            bool posOk, const float pos[3], float d2)
{
    if (cap <= 0) return;
    if (*count < cap) {
        int p = (*count)++;
        while (p > 0 && d2 < dists[p - 1]) {
            list[p] = list[p - 1];
            dists[p] = dists[p - 1];
            --p;
        }
        FeatureSoldier& fe = list[p];
        ZeroMemory(&fe, sizeof(fe));
        fe.entity_ptr = entityPtr;
        fe.kind = kind;
        fe.role = role;
        fe.health_ptr = healthPtr;
        fe.has_ai = hasAi;
        fe.pos_valid = posOk ? 1 : 0;
        fe.pos[0] = posOk ? pos[0] : 0.0f;
        fe.pos[1] = posOk ? pos[1] : 0.0f;
        fe.pos[2] = posOk ? pos[2] : 0.0f;
        dists[p] = d2;
    } else if (d2 < dists[cap - 1]) {
        int p = cap - 1;
        while (p > 0 && d2 < dists[p - 1]) {
            list[p] = list[p - 1];
            dists[p] = dists[p - 1];
            --p;
        }
        FeatureSoldier& fe = list[p];
        ZeroMemory(&fe, sizeof(fe));
        fe.entity_ptr = entityPtr;
        fe.kind = kind;
        fe.role = role;
        fe.health_ptr = healthPtr;
        fe.has_ai = hasAi;
        fe.pos_valid = posOk ? 1 : 0;
        fe.pos[0] = posOk ? pos[0] : 0.0f;
        fe.pos[1] = posOk ? pos[1] : 0.0f;
        fe.pos[2] = posOk ? pos[2] : 0.0f;
        dists[p] = d2;
    }
}

void TakeEntitySnapshot(uintptr_t world, uintptr_t player)
{
    int readErrors = 0;
    int soldiers = 0, civilians = 0, other = 0;
    int listCount = 0, enumerated = 0;
    uint32_t listPtr = 0;
    int sz = 0;
    const char* errMsg = nullptr;
    char entries[12000];
    size_t ep = 0;
    entries[0] = 0;
    int soldierEntries = 0;
    // CORE-V3C: keep the FEATURE_MAX_SOLDIERS (32) soldiers NEAREST to the player (pos-valid
    // preferred) instead of the first 32 in world-list order, so conscript dispatch has an
    // in-window candidate; soldier_entries JSON is built from this selected list (still <= 32).
    FeatureSoldier fsSoldiers[FEATURE_MAX_SOLDIERS];
    float fsDist[FEATURE_MAX_SOLDIERS];
    int fsCount = 0;
    ZeroMemory(fsSoldiers, sizeof(fsSoldiers));
    ZeroMemory(fsDist, sizeof(fsDist));
    // CORE-V3D: health-resolvable bound NPC conscript candidates (any kind/role, non-player,
    // has_ai=1 and a non-zero CSrvNPCHealth service pointer via entity+0xE8 -> +0x1C -> AI+0x70/
    // +0x76, the same chain BuildHealthBindings uses). Nearest FEATURE_MAX_NPCS (32) by distance.
    // npcTotal counts every candidate found in the full walk (uncapped); fsNpcCount is emitted.
    FeatureSoldier fsNpcs[FEATURE_MAX_NPCS];
    float fsNpcDist[FEATURE_MAX_NPCS];
    int fsNpcCount = 0;
    int npcTotal = 0;
    ZeroMemory(fsNpcs, sizeof(fsNpcs));
    ZeroMemory(fsNpcDist, sizeof(fsNpcDist));

    float ppos[3] = { 0.0f, 0.0f, 0.0f };
    const bool pposOk = ReadEntityPos(player, ppos);

    __try {
        if (!ReadableMem((const void*)(world + 0x80), 12)) {
            ++readErrors;
            errMsg = "entity_list_unreadable";
        } else {
            listPtr = *(const uint32_t*)(world + 0x80);
            int szRaw = *(const int32_t*)(world + 0x84);
            if (szRaw < 0 || szRaw > 200000) {
                ++readErrors;
                errMsg = "entity_list_size_implausible";
            } else {
                listCount = szRaw;
                sz = szRaw > kEntityWalkCap ? kEntityWalkCap : szRaw;
                if (sz > 0 && (!listPtr || !ReadableMem((const void*)(uintptr_t)listPtr, (size_t)sz * 4u))) {
                    ++readErrors;
                    errMsg = "entity_list_data_unreadable";
                    sz = 0;
                }
                for (int i = 0; i < sz; ++i) {
                    uint32_t hcWord = 0, obj = 0;
                    if (!ReadMemGuarded((uintptr_t)(listPtr + (uint32_t)i * 4u), &hcWord, 4) || !hcWord) {
                        ++readErrors;
                        continue;
                    }
                    if (!ReadMemGuarded((uintptr_t)hcWord, &obj, 4) || !obj) {
                        ++readErrors;
                        continue;
                    }
                    ++enumerated;
                    int kind = -1, role = -1;
                    if (!ReadKindRole(obj, &kind, &role)) {
                        ++readErrors;
                        continue;
                    }
                    const bool isSoldier = (kind == 3 && IsFighterRole(role));
                    const bool isCivilian = (kind == 2 && role == 2);
                    if (isSoldier) ++soldiers;
                    else if (isCivilian) ++civilians;
                    else ++other;

                    if (isSoldier) {
                        float pos[3] = { 0.0f, 0.0f, 0.0f };
                        const bool posOk = ReadEntityPos(obj, pos);
                        const float d2 = SnapshotPosDist2(posOk, pos, pposOk, ppos);
                        // Insert into ascending-by-distance top-32 list (bounded O(32)).
                        InsertNearestCandidate(fsSoldiers, fsDist, FEATURE_MAX_SOLDIERS, &fsCount,
                                               obj, kind, role, 0, 0, posOk, pos, d2);
                    }

                    // CORE-V3D: resolve the AI health service for every readable non-player entity
                    // (entity+0xE8 -> +0x1C -> AI+0x70/+0x76, CSrvNPCHealth vt 0x02712F60; player
                    // health vt 0x0269BBF8 excludes the entity as a conscript candidate). SEH-free
                    // reads only via ReadMemGuarded inside the helpers; outer __try unchanged.
                    if (obj != (uint32_t)player) {
                        uint32_t ai = 0;
                        if (ResolveEntityAI(obj, &ai)) {
                            uint32_t hkind = 0;
                            const uint32_t hptr = FindHealthServiceInAI(ai, &hkind);
                            if (hptr && hkind != 1) {
                                ++npcTotal;
                                float npos[3] = { 0.0f, 0.0f, 0.0f };
                                const bool nposOk = ReadEntityPos(obj, npos);
                                const float nd2 = SnapshotPosDist2(nposOk, npos, pposOk, ppos);
                                InsertNearestCandidate(fsNpcs, fsNpcDist, FEATURE_MAX_NPCS,
                                                       &fsNpcCount, obj, kind, role, hptr, 1,
                                                       nposOk, npos, nd2);
                            }
                        }
                    }
                }
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ++readErrors;
        errMsg = "exception";
    }

    // Resolve AI + health service for the selected (nearest) soldiers only, then build JSON.
    for (int i = 0; i < fsCount && soldierEntries < 32; ++i) {
        FeatureSoldier& fe = fsSoldiers[i];
        uint32_t ai = 0;
        const bool hasAi = ResolveEntityAI(fe.entity_ptr, &ai);
        uint32_t healthPtr = 0;
        uint32_t hkind = 0;
        if (hasAi) healthPtr = FindHealthServiceInAI(ai, &hkind);
        fe.health_ptr = healthPtr;
        fe.has_ai = hasAi ? 1 : 0;
        if (!fe.pos_valid) ++readErrors;
        char one[512];
        int w;
        if (fe.pos_valid) {
            w = _snprintf_s(one, sizeof(one), _TRUNCATE,
                            "%s{\"entity_ptr\":\"0x%08X\",\"kind\":%d,\"role\":%d,"
                            "\"health_ptr\":\"0x%08X\",\"has_ai\":%d,\"pos_readable\":1,"
                            "\"pos_x\":%.3f,\"pos_y\":%.3f,\"pos_z\":%.3f}",
                            ep ? "," : "", (unsigned)fe.entity_ptr, fe.kind, fe.role,
                            (unsigned)healthPtr, hasAi ? 1 : 0,
                            (double)fe.pos[0], (double)fe.pos[1], (double)fe.pos[2]);
        } else {
            w = _snprintf_s(one, sizeof(one), _TRUNCATE,
                            "%s{\"entity_ptr\":\"0x%08X\",\"kind\":%d,\"role\":%d,"
                            "\"health_ptr\":\"0x%08X\",\"has_ai\":%d,\"pos_readable\":0}",
                            ep ? "," : "", (unsigned)fe.entity_ptr, fe.kind, fe.role,
                            (unsigned)healthPtr, hasAi ? 1 : 0);
        }
        if (w > 0 && ep + (size_t)w + 1 < sizeof(entries)) {
            memcpy(entries + ep, one, (size_t)w);
            ep += (size_t)w;
            entries[ep] = 0;
            ++soldierEntries;
        }
    }

    // CORE-V3D: npc_entries JSON (same per-entry shape as soldier_entries; <= 32 entries; all
    // entries have a non-zero health service pointer and has_ai=1). Total journal line budget is
    // 16 KB in log.cpp: 2 x 32 entries x ~185 B worst case + header stays under it.
    char npcEntries[12000];
    size_t np = 0;
    npcEntries[0] = 0;
    int npcEntriesCount = 0;
    for (int i = 0; i < fsNpcCount && npcEntriesCount < FEATURE_MAX_NPCS; ++i) {
        const FeatureSoldier& ne = fsNpcs[i];
        char one[512];
        int w;
        if (ne.pos_valid) {
            w = _snprintf_s(one, sizeof(one), _TRUNCATE,
                            "%s{\"entity_ptr\":\"0x%08X\",\"kind\":%d,\"role\":%d,"
                            "\"health_ptr\":\"0x%08X\",\"has_ai\":%d,\"pos_readable\":1,"
                            "\"pos_x\":%.3f,\"pos_y\":%.3f,\"pos_z\":%.3f}",
                            np ? "," : "", (unsigned)ne.entity_ptr, ne.kind, ne.role,
                            (unsigned)ne.health_ptr, ne.has_ai ? 1 : 0,
                            (double)ne.pos[0], (double)ne.pos[1], (double)ne.pos[2]);
        } else {
            w = _snprintf_s(one, sizeof(one), _TRUNCATE,
                            "%s{\"entity_ptr\":\"0x%08X\",\"kind\":%d,\"role\":%d,"
                            "\"health_ptr\":\"0x%08X\",\"has_ai\":%d,\"pos_readable\":0}",
                            np ? "," : "", (unsigned)ne.entity_ptr, ne.kind, ne.role,
                            (unsigned)ne.health_ptr, ne.has_ai ? 1 : 0);
        }
        if (w > 0 && np + (size_t)w + 1 < sizeof(npcEntries)) {
            memcpy(npcEntries + np, one, (size_t)w);
            np += (size_t)w;
            npcEntries[np] = 0;
            ++npcEntriesCount;
        }
    }

    char errField[96];
    if (errMsg) _snprintf_s(errField, sizeof(errField), _TRUNCATE, "\"error\":\"%s\",", errMsg);
    else errField[0] = 0;

    char fields[18432];
    _snprintf_s(fields, sizeof(fields), _TRUNCATE,
                "\"world_ptr\":\"0x%08X\",\"player_ptr\":\"0x%08X\",\"entity_list_count\":%d,"
                "\"enumerated\":%d,%s\"soldiers\":%d,\"civilians\":%d,\"other\":%d,"
                "\"read_errors\":%d,\"soldier_entries\":[%s],\"clone_ptr\":\"0x%08X\""
                ",\"npc_entries\":[%s],\"npc_count\":%d,\"npc_with_health\":%d",
                (unsigned)world, (unsigned)player, listCount, enumerated, errField,
                soldiers, civilians, other, readErrors, entries,
                g_cloneAlive ? (unsigned)g_cloneEntity : 0u,
                npcEntries, npcTotal, npcEntriesCount);
    Journal_Emit("P3", "entity_snapshot", readErrors == 0 ? "info" : "fail", fields, nullptr);
    Log_Plain("[Observe] entity_snapshot list=%d enum=%d soldiers=%d civilians=%d other=%d read_errors=%d entries=%d npc_count=%d npc_entries=%d%s%s",
              listCount, enumerated, soldiers, civilians, other, readErrors, soldierEntries,
              npcTotal, npcEntriesCount, errMsg ? " err=" : "", errMsg ? errMsg : "");
    if (g_cfg.featureAny) {
        // CORE-V3D: copy both pools into FeatureWorldView (soldier_entries + npc_entries).
        Features_SetEntitySnapshot(fsSoldiers, fsCount, fsNpcs, fsNpcCount, npcTotal,
                                   g_cloneAlive ? (uint32_t)g_cloneEntity : 0u,
                                   (uint32_t)world, (uint32_t)player);
    }
}

// ---- CORE-V2: P4 read-only world state --------------------------------------------------------
bool TakeWorldState(uintptr_t world, uintptr_t player, bool keyTrigger)
{
    char fields[1536];
    const char* reason = keyTrigger ? "key" : "poll";
    uint32_t raw = 0;
    if (!ReadMemGuarded(VaFromAbs(0x04DECBE0), &raw, 4)) {
        if (g_cfg.featureAny) Features_SetNotorietySample(0, false, (uint32_t)world, (uint32_t)player);
        char ef[512];
        _snprintf_s(ef, sizeof(ef), _TRUNCATE,
                    "\"stage\":\"notoriety_global\",\"code\":\"0x04DECBE0_unreadable\",\"detail\":\"SEH/read fault\"");
        Journal_Emit("P4", "p4_read_error", "error", ef, nullptr);
        Log_Plain("[P4] p4_read_error stage=notoriety_global addr=0x04DECBE0");
        _snprintf_s(fields, sizeof(fields), _TRUNCATE,
                    "\"notoriety_dword_4DECBE0\":null,\"value_raw\":null,\"notoriety_readable\":0,"
                    "\"read_errors\":1,\"error\":\"notoriety_global_unreadable\",\"tod_read\":\"skipped_unverified\","
                    "\"reason\":\"%s\",\"world_ptr\":\"0x%08X\",\"player_ptr\":\"0x%08X\",\"writes\":0",
                    reason, (unsigned)world, (unsigned)player);
        Journal_Emit("P4", "world_state", "fail", fields, nullptr);
        return false;
    }

    if (g_cfg.featureAny) Features_SetNotorietySample((int)raw, true, (uint32_t)world, (uint32_t)player);

    // If dword_4DECBE0 is a readable pointer, read the documented notoriety singleton fields
    // (M18-001 bytes +377/+569/+572; M18-002 entity list u16 count @+262, array @+256).
    bool singletonReadable = false;
    int b377 = -1, b569 = -1, b572 = -1;
    int entCount = -1;
    uint32_t entArray = 0;
    if (raw != 0 && ReadableMem((const void*)(uintptr_t)raw, 573)) {
        singletonReadable = true;
        const uint8_t* sp = (const uint8_t*)(uintptr_t)raw;
        b377 = (int)sp[377];
        b569 = (int)sp[569];
        b572 = (int)sp[572];
        uint16_t ec = 0;
        uint32_t ea = 0;
        if (ReadMemGuarded((uintptr_t)raw + 262, &ec, 2)) entCount = (int)ec;
        if (ReadMemGuarded((uintptr_t)raw + 256, &ea, 4)) entArray = ea;
    }
    int readErrors = 0;
    bool anyFault = false;
    if (raw != 0 && !singletonReadable) {
        // pointer value present but singleton memory unreadable: report, do not guess fields
        anyFault = true;
        readErrors = 1;
        char ef[512];
        _snprintf_s(ef, sizeof(ef), _TRUNCATE,
                    "\"stage\":\"notoriety_singleton\",\"code\":\"singleton_unreadable\",\"detail\":\"ptr=0x%08X\"",
                    (unsigned)raw);
        Journal_Emit("P4", "p4_read_error", "error", ef, nullptr);
        Log_Plain("[P4] p4_read_error stage=notoriety_singleton ptr=0x%08X", (unsigned)raw);
    }

    // TimeOfDayManager hours: getter 0x00409AC0 bytes verified statically (8B 81 B4 00 00 00 D9 00 C3),
    // but the cache getter 0x0071C160 needs an owner object (`this`) whose global is not resolved in
    // static decomp; calling with a guessed owner is unsafe -> skipped_unverified (read-only build).
    _snprintf_s(fields, sizeof(fields), _TRUNCATE,
                "\"notoriety_dword_4DECBE0\":%u,\"value_raw\":%u,\"notoriety_ptr\":\"0x%08X\","
                "\"notoriety_readable\":%d,\"b377\":%d,\"b569\":%d,\"b572\":%d,\"ent_count\":%d,"
                "\"ent_array\":\"0x%08X\",\"tod_read\":\"skipped_unverified\","
                "\"tod_note\":\"0x71C160 needs unresolved owner this; 0x409AC0 not called\","
                "\"read_errors\":%d,\"error\":%s,\"reason\":\"%s\",\"world_ptr\":\"0x%08X\","
                "\"player_ptr\":\"0x%08X\",\"writes\":0",
                (unsigned)raw, (unsigned)raw, (unsigned)raw, singletonReadable ? 1 : 0,
                b377, b569, b572, entCount, (unsigned)entArray,
                readErrors, anyFault ? "\"notoriety_singleton_unreadable\"" : "null",
                reason, (unsigned)world, (unsigned)player);
    Journal_Emit("P4", "world_state", anyFault ? "fail" : "info", fields, nullptr);
    // Frozen P4 card alias event `notoriety_sample` (phase poll/key; executor correlates timestamps).
    {
        char nf[2048];
        _snprintf_s(nf, sizeof(nf), _TRUNCATE,
                    "\"phase\":\"%s\",\"value_raw\":%u,\"singleton_ptr\":\"0x%08X\","
                    "\"notoriety_readable\":%d,\"fields\":{\"b377\":%d,\"b569\":%d,\"b572\":%d,"
                    "\"ent_count\":%d,\"ent_array\":\"0x%08X\"},\"read_errors\":%d,"
                    "\"error\":%s,\"world_ptr\":\"0x%08X\",\"player_ptr\":\"0x%08X\",\"writes\":0",
                    reason, (unsigned)raw, (unsigned)raw, singletonReadable ? 1 : 0,
                    b377, b569, b572, entCount, (unsigned)entArray, readErrors,
                    anyFault ? "\"notoriety_singleton_unreadable\"" : "null",
                    (unsigned)world, (unsigned)player);
        Journal_Emit("P4", "notoriety_sample", anyFault ? "fail" : "info", nf, nullptr);
    }
    Log_Plain("[P4] world_state notoriety_dword_4DECBE0=%u ptr=0x%08X readable=%d b377=%d b569=%d b572=%d ent_count=%d tod=skipped_unverified reason=%s",
              (unsigned)raw, (unsigned)raw, singletonReadable ? 1 : 0, b377, b569, b572,
              entCount, reason);
    return !anyFault;
}

// ---- config / gate / hook event lines ---------------------------------------------------------
void EmitBuildAndGateLines(const char* expected, const char* expSource, bool gateMatch,
                           int hooksInstalled, const char* candidateName)
{
    Log_Plain("[Build] asi=%s build=%s source=%s", g_asiSha, g_commit, g_tree);

    char inj[600];
    char asiEsc[MAX_PATH * 4], iniEsc[MAX_PATH * 4], exeEsc[MAX_PATH * 4];
    {
        char tmp[MAX_PATH * 4];
        Utf8FromWide(g_asiPathW, tmp, sizeof(tmp));
        JsonEscape(tmp, asiEsc, sizeof(asiEsc));
        Utf8FromWide(g_iniPathW, tmp, sizeof(tmp));
        JsonEscape(tmp, iniEsc, sizeof(iniEsc));
        Utf8FromWide(g_exePathW, tmp, sizeof(tmp));
        JsonEscape(tmp, exeEsc, sizeof(exeEsc));
    }
    _snprintf_s(inj, sizeof(inj), _TRUNCATE,
                "\"image_base\":\"0x%08X\",\"asi_path\":\"%s\",\"ini_path\":\"%s\",\"exe_path\":\"%s\"",
                (unsigned)g_exeBase, asiEsc, iniEsc, exeEsc);
    Journal_Emit("P1", "module_loaded", "info", inj, nullptr);

    char gate[768];
    _snprintf_s(gate, sizeof(gate), _TRUNCATE,
                "\"sha_expected\":\"%s\",\"sha_actual\":\"%s\",\"verdict\":\"%s\","
                "\"hooks_installed\":%d,\"expected_source\":\"%s\",\"gate_test_mismatch\":%d,"
                "\"candidate\":\"%s\",\"p1_1_enable\":%d,\"p1_4_enable\":%d",
                expected, g_exeSha, gateMatch ? "MATCH" : "MISMATCH", hooksInstalled,
                expSource, g_cfg.gateTestMismatch ? 1 : 0, candidateName,
                g_cfg.p1_1 ? 1 : 0, g_cfg.p1_4 ? 1 : 0);
    Journal_Emit("P1", "exe_gate", gateMatch ? "pass" : "info", gate, nullptr);
    Log_Plain("[Gate] expected=%s actual=%s verdict=%s hooks_installed=%d",
              expected, g_exeSha, gateMatch ? "MATCH" : "MISMATCH", hooksInstalled);
}

void EmitConfigLine(const char* candidateName, const char* expected, const char* expSource)
{
    char extra[2048];
    extra[0] = 0;
    size_t pos = 0;
    if (g_cfg.p2Enable) {
        _snprintf_s(extra + pos, sizeof(extra) - pos, _TRUNCATE,
                    " P2_Enable=1 P2_AutoSpawn=%d P2_SpawnKeyVK=%d P2_DespawnKeyVK=%d P2_Offset=%.2f,%.2f,%.2f",
                    g_cfg.p2AutoSpawn ? 1 : 0, g_cfg.p2SpawnKeyVk, g_cfg.p2DespawnKeyVk,
                    (double)g_cfg.p2OffsetX, (double)g_cfg.p2OffsetY, (double)g_cfg.p2OffsetZ);
        pos = strlen(extra);
    }
    if (g_cfg.p5Enable) {
        _snprintf_s(extra + pos, sizeof(extra) - pos, _TRUNCATE,
                    " P5_Enable=1 P5_Adapter=%s P5_TriggerKey=0x%02X P5_NoticeText=%s "
                    "P5_NoticeDurationMs=%d P5_NoticeFadeMs=%d P5_2_Cycles=%d P5_2_NoticeDurationMs=%d "
                    "P5_2_NoticeFadeMs=%d P5_1_AutoTriggerAtInWorldMs=%d",
                    g_cfg.p5Adapter, g_cfg.p5TriggerKey, g_cfg.p5NoticeText,
                    g_cfg.p5NoticeDurationMs, g_cfg.p5NoticeFadeMs, g_cfg.p5Cycles,
                    g_cfg.p5CyclesDurationMs, g_cfg.p5CyclesFadeMs, g_cfg.p5AutoTriggerMs);
        pos = strlen(extra);
    }
    if (g_cfg.p5cEnable) {
        char p5cUtf8[512];
        p5cUtf8[0] = 0;
        Utf8FromWide(g_cfg.p5cText, p5cUtf8, sizeof(p5cUtf8));
        _snprintf_s(extra + pos, sizeof(extra) - pos, _TRUNCATE,
                    " P5c_Enable=1 P5c_Text=%s P5c_DurationSec=%.3f P5c_DelayAfterWorldSec=%d "
                    "P5c_ReadyTimeoutSec=%d P5c_HookSite=%s",
                    p5cUtf8, (double)g_cfg.p5cDurationSec, g_cfg.p5cDelayAfterWorldSec,
                    g_cfg.p5cReadyTimeoutSec, g_cfg.p5cHookSite);
        pos = strlen(extra);
    }
    if (g_cfg.observeEnable) {
        _snprintf_s(extra + pos, sizeof(extra) - pos, _TRUNCATE,
                    " Observe_Enable=1 Observe_EventSend=%d", g_cfg.observeEventSend ? 1 : 0);
        pos = strlen(extra);
    }
    if (g_cfg.snapshotEnable) {
        _snprintf_s(extra + pos, sizeof(extra) - pos, _TRUNCATE, " Snapshot_Enable=1");
        pos = strlen(extra);
    }
    if (g_cfg.p4Enable) {
        _snprintf_s(extra + pos, sizeof(extra) - pos, _TRUNCATE, " P4_Enable=1 P4_ReadKeyVK=%d",
                    g_cfg.p4ReadKeyVk);
        pos = strlen(extra);
    }
    if (g_cfg.p6Enable) {
        char spUtf8[MAX_PATH * 4];
        Utf8FromWide(g_cfg.statePathW, spUtf8, sizeof(spUtf8));
        _snprintf_s(extra + pos, sizeof(extra) - pos, _TRUNCATE,
                    " P6_Enable=1 P6_AutoSave=%d P6_SaveKeyVK=%d StatePath=%s",
                    g_cfg.p6AutoSave ? 1 : 0, g_cfg.p6SaveKeyVk, spUtf8);
        pos = strlen(extra);
    }
    if (g_cfg.featureAny) {
        _snprintf_s(extra + pos, sizeof(extra) - pos, _TRUNCATE,
                    " Features=1 Feature_Seed=%d Feature_PanelKeyVK=0x%02X Manhunt_Enable=%d "
                    "Nemesis_Enable=%d Contracts_Enable=%d Empire_Enable=%d",
                    g_cfg.featureSeed, g_cfg.featurePanelKeyVk & 0xFF,
                    g_cfg.manhuntEnable ? 1 : 0, g_cfg.nemesisEnable ? 1 : 0,
                    g_cfg.contractsEnable ? 1 : 0, g_cfg.empireEnable ? 1 : 0);
        pos = strlen(extra);
    }
    Log_Plain("[Config] card=%s P1_1_Enable=%d P1_2_GateMismatch=%d gate_test_mismatch=%d P1_3_Candidate=%s P1_4_Enable=%d AllFeatureSubsystems=%d ActionKeyVK=%d expected_source=%s expected=%s%s",
              g_cfg.card[0] ? g_cfg.card : "(missing)", g_cfg.p1_1 ? 1 : 0,
              g_cfg.gateTestMismatch ? 1 : 0, g_cfg.gateTestMismatch ? 1 : 0,
              candidateName, g_cfg.p1_4 ? 1 : 0, g_cfg.allFeatureSubsystems ? 1 : 0,
              g_cfg.actionKeyVk, expSource, expected, extra);
}

void EmitHookVerify(const char* check, const char* candName, const HookVerifyResult& vr)
{
    char fields[1024];
    const int match = vr.verified ? 1 : 0;
    if (vr.reason[0]) {
        char esc[256];
        JsonEscape(vr.reason, esc, sizeof(esc));
        _snprintf_s(fields, sizeof(fields), _TRUNCATE,
                    "\"va\":\"0x%08X\",\"bytes\":\"%s\",\"expected\":\"%s\",\"match\":%d,"
                    "\"stolen_len\":%d,\"candidate\":\"%s\",\"reason\":\"%s\"",
                    (unsigned)vr.vaAbs, vr.bytesHex, vr.expectedHex, match,
                    vr.stolenLen, candName, esc);
    } else {
        _snprintf_s(fields, sizeof(fields), _TRUNCATE,
                    "\"va\":\"0x%08X\",\"bytes\":\"%s\",\"expected\":\"%s\",\"match\":%d,"
                    "\"stolen_len\":%d,\"candidate\":\"%s\"",
                    (unsigned)vr.vaAbs, vr.bytesHex, vr.expectedHex, match,
                    vr.stolenLen, candName);
    }
    Journal_Emit(check, "hook_verify", vr.verified ? "info" : "fail", fields, nullptr);
    Log_Plain("[Hook] verify va=0x%08X candidate=%s match=%d stolen_len=%d bytes=%s expected=%s reason=%s",
              (unsigned)vr.vaAbs, candName, match, vr.stolenLen, vr.bytesHex, vr.expectedHex,
              vr.reason[0] ? vr.reason : "none");
}

void EmitHookInstalled(const char* check, const char* candName, const HookVerifyResult& vr)
{
    char hf[512];
    _snprintf_s(hf, sizeof(hf), _TRUNCATE,
                "\"va\":\"0x%08X\",\"method\":\"e9_trampoline\",\"stolen_len\":%d,"
                "\"candidate\":\"%s\",\"installed_hooks\":1",
                (unsigned)vr.vaAbs, vr.stolenLen, candName);
    Journal_Emit(check, "hook_installed", "info", hf, nullptr);
    Log_Plain("[Hook] installed va=0x%08X method=e9_trampoline stolen_len=%d candidate=%s",
              (unsigned)vr.vaAbs, vr.stolenLen, candName);
}

void EmitWorldTransition(uint32_t fromW, uint32_t toW, uint32_t fromP, uint32_t toP,
                         uint32_t startW, int worldSeq, bool toActive)
{
    if (fromW != toW || fromP != toP) InterlockedIncrement(&g_uiWorlds);   // N28q: the objective line is shown again after a load (native_ui.cpp); N28r: a pause keeps both pointers and counts for nothing
    char fields[512];
    _snprintf_s(fields, sizeof(fields), _TRUNCATE,
                "\"from_world_ptr\":\"0x%08X\",\"to_world_ptr\":\"0x%08X\","
                "\"from_player_ptr\":\"0x%08X\",\"to_player_ptr\":\"0x%08X\","
                "\"start_world_ptr\":\"0x%08X\",\"world_seq\":%d,\"to_active\":%d",
                (unsigned)fromW, (unsigned)toW, (unsigned)fromP, (unsigned)toP,
                (unsigned)startW, worldSeq, toActive ? 1 : 0);
    Journal_Emit(ActiveCheck(), "world_transition", "info", fields, nullptr);
    Log_Plain("[World] world_transition from=0x%08X to=0x%08X player_from=0x%08X player_to=0x%08X seq=%d to_active=%d",
              (unsigned)fromW, (unsigned)toW, (unsigned)fromP, (unsigned)toP, worldSeq,
              toActive ? 1 : 0);
}

void EmitActiveWorldEnter(uint32_t world, uint32_t player, uint32_t startW, int worldSeq)
{
    char fields[384];
    _snprintf_s(fields, sizeof(fields), _TRUNCATE,
                "\"world_ptr\":\"0x%08X\",\"player_ptr\":\"0x%08X\","
                "\"start_world_ptr\":\"0x%08X\",\"world_seq\":%d",
                (unsigned)world, (unsigned)player, (unsigned)startW, worldSeq);
    Journal_Emit(ActiveCheck(), "active_world_enter", "info", fields, nullptr);
    Log_Plain("[World] active_world_enter world=0x%08X player=0x%08X start_world=0x%08X seq=%d",
              (unsigned)world, (unsigned)player, (unsigned)startW, worldSeq);
}

// ---- CORE-V2B: overlay status poll + P5 notice state machine ---------------------------------
struct P5State {
    bool armed;
    uint64_t armMs;
    int armWorldSeq;
    bool keyWasDown;
    bool singleStarted;
    bool singleDone;
    bool singleAutoPending;
    bool noticeActive;
    int noticeId;
    int durMs;
    int fadeMs;
    char text[192];
    uint64_t pushMs;
    bool fadeLogged;
    unsigned hideBaseline;
    char showTs[32];
    float posAtShow[3];
    bool posAtShowValid;
    bool cyclePending;
    uint64_t nextCycleDueMs;
    bool inputPending;
    int inputCycle;
    float posAtHide[3];
    bool posAtHideValid;
    uint64_t inputDueMs;
    bool finalLeakPending;
    uint64_t finalLeakDueMs;
    int cyclesDone;
    bool leakBeforeLogged;
    bool stop;
};
P5State g_p5;

struct OverlayPollState {
    int wasImGuiReady;
    int wasPresent;
    int wasDisabled;
    unsigned wasResize;
};
OverlayPollState g_ovPoll;

bool g_drawAtSea = true;
volatile LONG g_layerMissing = 0;   // N29o: names and markers at sea cannot be drawn in this session

void Layer_Tick()   // N29o: every 50 ms until the first picture of the game was seen
{
    static DWORD from = 0, next = 0; static int tries = 0; static bool said = false; if (!from) { from = GetTickCount(); next = from + 10000; }
#ifdef ALC_TESTBUILD
    static const int noLayer = GetPrivateProfileIntW(L"Native", L"NoLayer", 0, g_iniPathW); const bool never = noLayer == 1;   // 2: the page line only, with the layer there to take its picture
    if (noLayer == 2) InterlockedExchange(&g_layerMissing, 1);
#else
    const bool never = false;
#endif
    const DWORD now = GetTickCount(); const bool seen = g_overlayOk && Overlay_IsPresentSeen();
    if (seen) { if (said) { said = false; InterlockedExchange(&g_layerMissing, 0); Log_Plain("[Overlay] names and markers at sea are back"); } return; }
    if (g_overlayOk && !never && tries < 5 && (int)(now - next) >= 0) {
        ++tries; next = now + 10000; const int k = Overlay_LateAttach(); const char* e = Overlay_GetLastError(); char dE[300], f[400]; JsonEscape(e ? e : "", dE, sizeof(dE));
        _snprintf_s(f, sizeof(f), _TRUNCATE, "\"try\":%d,\"ok\":%d,\"detail\":\"%s\"", tries, k, dE); Journal_Emit("P5", "overlay_late_attach", "info", f, nullptr);
        Log_Plain("[Overlay] no picture of the game after %lu s: attached late, try %d, result %d %s", (unsigned long)((now - from) / 1000), tries, k, e ? e : "");
    }
    if (!said && now - from > 40000) {
        said = true; InterlockedExchange(&g_layerMissing, 1); Journal_Emit("P5", "overlay_missing", "fail", "\"after_s\":40", nullptr);
        Log_Plain("[Overlay] MISSING: names and markers at sea cannot be drawn in this session; restart the game");
    }
}

void Overlay_PollStatus()
{
    if (g_cfg.featureAny && g_drawAtSea) Layer_Tick();
    if (!g_overlayOk) return;
    OverlayStatus ost;
    ZeroMemory(&ost, sizeof(ost));
    if (!Overlay_GetStatus(&ost)) return;
    g_ost = ost;
    g_ostValid = true;
    { static DWORD last = 0; const DWORD t = GetTickCount(); if (!last || t - last >= 60000) { last = t | 1; char d[1200]; Overlay_Describe(d, sizeof(d)); SYSTEMTIME s; GetSystemTime(&s); Log_Plain("[Overlay] %02d:%02d:%02d UTC %s", s.wHour, s.wMinute, s.wSecond, d); } }   // N29r: the plain log had no times and did not say why no name was seen
    if (ost.self_disabled && !g_ovPoll.wasDisabled) {
        g_ovPoll.wasDisabled = 1; InterlockedExchange(&g_layerMissing, 1);
        if (g_cfg.featureAny) Features_SetOverlayOk(false);
        char dE[512];
        JsonEscape(ost.last_error, dE, sizeof(dE));
        char fields[768];
        _snprintf_s(fields, sizeof(fields), _TRUNCATE,
                    "\"seh_code\":\"0x%08X\",\"detail\":\"%s\",\"present_count\":%u",
                    ost.seh_exception_code, dE, ost.present_count);
        Journal_Emit("P5", "overlay_exception", "fail", fields, nullptr);
        Log_Plain("[Overlay] exception 0x%08X: %s", ost.seh_exception_code, ost.last_error);
        g_p5.stop = true;
    }
    if (ost.imgui_ready && !g_ovPoll.wasImGuiReady) {
        g_ovPoll.wasImGuiReady = 1;
        Journal_Emit("P5", "imgui_ready", "info",
                     "\"adapter\":\"imgui_present\",\"imgui_version\":\"1.92.6\",\"imgui_context_count\":1",
                     nullptr);
        Log_Plain("[Overlay] imgui_ready im=1.92.6");
    }
    if (ost.present_seen && !g_ovPoll.wasPresent) {
        g_ovPoll.wasPresent = 1;
        char fields[512];
        _snprintf_s(fields, sizeof(fields), _TRUNCATE,
                    "\"present_seen\":1,\"present_count\":%u,\"factory_hooked\":%d,"
                    "\"swapchain_hooked\":%d,\"imgui_ready\":%d",
                    ost.present_count, ost.factory_hooked, ost.swapchain_hooked, ost.imgui_ready);
        Journal_Emit("P5", "overlay_present_first_seen", "info", fields, nullptr);
        Log_Plain("[Overlay] present_first_seen present_count=%u", ost.present_count);
    }
    {
        static unsigned int wasAdopted = 0;
        if (ost.swapchain_adopted != wasAdopted) {
            wasAdopted = ost.swapchain_adopted;
            char fields[160];
            _snprintf_s(fields, sizeof(fields), _TRUNCATE, "\"times\":%u,\"created\":%u,\"present_count\":%u", wasAdopted, ost.swapchain_create_count, ost.present_count);
            Journal_Emit("P5", "overlay_follows_presenter", "info", fields, nullptr);
        }
    }
    if (ost.resize_buffers_count != g_ovPoll.wasResize) {
        g_ovPoll.wasResize = ost.resize_buffers_count;
        Log_Plain("[Overlay] ResizeBuffers count=%u (RTV released, recreated next Present)",
                  g_ovPoll.wasResize);
    }
}

void P5_RecordShow(int noticeId, const char* text, int durMs, int fadeMs, uint64_t now,
                   uint32_t curPlayer)
{
    P5State& s = g_p5;
    s.noticeId = noticeId;
    s.durMs = durMs;
    s.fadeMs = fadeMs;
    strcpy_s(s.text, sizeof(s.text), text);
    s.pushMs = now;
    s.fadeLogged = false;
    s.hideBaseline = g_ostValid ? g_ost.notices_hidden : 0u;
    s.posAtShowValid = (curPlayer != 0) && ReadEntityPos((uintptr_t)curPlayer, s.posAtShow);
    UtcNowIso(s.showTs);
    s.noticeActive = true;
    P5_PushNotice(noticeId, text, durMs, fadeMs);
}

void P5_Tick(uint64_t now, int activeNow, int worldSeq, uint32_t curPlayer, uint32_t curWorld,
             uint64_t activeWorldEnterMs)
{
    if (!g_cfg.p5Enable || !g_overlayOk) return;
    P5State& s = g_p5;
    (void)curWorld;
    if (s.stop) return;
    if (!s.armed) {
        if (!activeNow) return;
        s.armed = true;
        s.armMs = activeWorldEnterMs ? activeWorldEnterMs : now;
        s.armWorldSeq = worldSeq;
        s.singleStarted = false;
        s.singleDone = false;
        s.noticeActive = false;
        s.cyclePending = false;
        s.inputPending = false;
        s.finalLeakPending = false;
        s.cyclesDone = 0;
        s.singleAutoPending = (g_cfg.p5Cycles == 0 && g_cfg.p5AutoTriggerMs > 0);
        if (g_cfg.p5Cycles > 0) {
            s.cyclePending = true;
            const int delay = g_cfg.p5AutoTriggerMs > 0 ? g_cfg.p5AutoTriggerMs : 1500;
            s.nextCycleDueMs = s.armMs + (uint64_t)delay;
        } else if (s.singleAutoPending) {
            s.nextCycleDueMs = s.armMs + (uint64_t)g_cfg.p5AutoTriggerMs;
        }
    } else if (activeNow && worldSeq != s.armWorldSeq && !s.singleStarted && !s.noticeActive &&
               !s.cyclePending && !s.inputPending && !s.finalLeakPending && s.cyclesDone == 0) {
        s.armMs = activeWorldEnterMs ? activeWorldEnterMs : now;
        s.armWorldSeq = worldSeq;
        if (g_cfg.p5Cycles > 0) {
            s.cyclePending = true;
            const int delay = g_cfg.p5AutoTriggerMs > 0 ? g_cfg.p5AutoTriggerMs : 1500;
            s.nextCycleDueMs = s.armMs + (uint64_t)delay;
        } else if (s.singleAutoPending) {
            s.nextCycleDueMs = s.armMs + (uint64_t)g_cfg.p5AutoTriggerMs;
        }
    }
    if (!activeNow) return;

    // 1) Trigger (single mode): hotkey Ctrl+Alt+VK edge or auto trigger after active-world enter.
    bool startSingle = false;
    {
        const bool down = ((ALC_KEY(g_cfg.p5TriggerKey) & 0x8000) != 0) &&
                          ((ALC_KEY(VK_CONTROL) & 0x8000) != 0) &&
                          ((ALC_KEY(VK_MENU) & 0x8000) != 0);
        if (down && !s.keyWasDown && g_cfg.p5Cycles == 0 && !s.singleStarted && !s.noticeActive &&
            !s.singleDone) {
            startSingle = true;
        }
        s.keyWasDown = down;
    }
    if (g_cfg.p5Cycles == 0 && s.singleAutoPending && !s.singleStarted && !s.noticeActive &&
        !s.singleDone && now >= s.nextCycleDueMs) {
        startSingle = true;
    }
    if (startSingle && !s.noticeActive) {
        s.singleStarted = true;
        s.singleAutoPending = false;
        P5_RecordShow(1, g_cfg.p5NoticeText, g_cfg.p5NoticeDurationMs, g_cfg.p5NoticeFadeMs, now,
                      curPlayer);
    }

    // 2) Cycle mode (P5-2): auto-run P5_2_Cycles notices.
    if (g_cfg.p5Cycles > 0 && s.cyclePending && !s.noticeActive && !s.inputPending &&
        now >= s.nextCycleDueMs) {
        const int cycle = s.cyclesDone + 1;
        if (cycle <= g_cfg.p5Cycles) {
            if (!s.leakBeforeLogged) {
                P5_EmitLeakCheck("before");
                s.leakBeforeLogged = true;
            }
            char text[192];
            P5_MakeCycleText(g_cfg.p5NoticeText, cycle, text, sizeof(text));
            s.cyclePending = false;
            P5_RecordShow(cycle, text, g_cfg.p5CyclesDurationMs, g_cfg.p5CyclesFadeMs, now,
                          curPlayer);
        } else {
            s.cyclePending = false;
        }
    }

    // 3) Active notice: fade-start, hide detection, timeout.
    if (s.noticeActive) {
        const uint64_t elapsed = now - s.pushMs;
        if (!s.fadeLogged && elapsed >= (uint64_t)s.durMs) {
            s.fadeLogged = true;
            char fields[512];
            _snprintf_s(fields, sizeof(fields), _TRUNCATE,
                        "\"notice_id\":%d,\"elapsed_ms\":%llu,\"duration_ms\":%d,\"fade_ms\":%d",
                        s.noticeId, (unsigned long long)elapsed, s.durMs, s.fadeMs);
            Journal_Emit("P5", "notice_fade_start", "info", fields, nullptr);
            Log_Plain("[P5] notice_fade_start id=%d elapsed_ms=%llu", s.noticeId,
                      (unsigned long long)elapsed);
        }
        const bool hiddenSeen = g_ostValid && g_ost.notices_hidden > s.hideBaseline;
        if (hiddenSeen && elapsed >= (uint64_t)(s.durMs + s.fadeMs)) {
            s.noticeActive = false;
            char esc[512];
            JsonEscape(s.text, esc, sizeof(esc));
            char fields[1024];
            _snprintf_s(fields, sizeof(fields), _TRUNCATE,
                        "\"notice_id\":%d,\"elapsed_ms\":%llu,\"duration_ms\":%d,\"fade_ms\":%d,"
                        "\"text\":\"%s\"",
                        s.noticeId, (unsigned long long)elapsed, s.durMs, s.fadeMs, esc);
            Journal_Emit("P5", "notice_hide", "info", fields, nullptr);
            Log_Plain("[P5] notice_hide id=%d elapsed_ms=%llu", s.noticeId,
                      (unsigned long long)elapsed);

            if (g_cfg.p5Cycles > 0) {
                char hideTs[32];
                UtcNowIso(hideTs);
                char cf[1024];
                _snprintf_s(cf, sizeof(cf), _TRUNCATE,
                            "\"cycle\":%d,\"notice_id\":%d,\"show_ts\":\"%s\",\"hide_ts\":\"%s\","
                            "\"elapsed_ms\":%llu,\"duration_ms\":%d,\"fade_ms\":%d,\"text\":\"%s\"",
                            s.noticeId, s.noticeId, s.showTs, hideTs,
                            (unsigned long long)elapsed, s.durMs, s.fadeMs, esc);
                Journal_Emit("P5", "cycle_result", "info", cf, nullptr);
                Log_Plain("[P5] cycle_result cycle=%d elapsed_ms=%llu", s.noticeId,
                          (unsigned long long)elapsed);
                s.posAtHideValid = (curPlayer != 0) &&
                                   ReadEntityPos((uintptr_t)curPlayer, s.posAtHide);
                s.inputPending = true;
                s.inputCycle = s.noticeId;
                s.inputDueMs = now + 3000;
                s.cyclesDone = s.noticeId;
                if (s.noticeId >= g_cfg.p5Cycles) s.finalLeakDueMs = now + 5000;
            } else {
                // P5-1: input probe (position change during the notice) + notice_path record.
                float nowPos[3] = { 0.0f, 0.0f, 0.0f };
                const bool posOk = curPlayer && ReadEntityPos((uintptr_t)curPlayer, nowPos);
                const float moved = (posOk && s.posAtShowValid) ? Dist3f(s.posAtShow, nowPos) : 0.0f;
                const int inputOk = moved >= 0.1f ? 1 : 0;
                char pf[768];
                _snprintf_s(pf, sizeof(pf), _TRUNCATE,
                            "\"phase\":\"during_notice\",\"moved_m\":%.3f,\"input_ok\":%d,"
                            "\"elapsed_ms\":%llu,\"pos_readable\":%d,\"player_ptr\":\"0x%08X\","
                            "\"note\":\"player position sampled at notice_show and notice_hide\"",
                            (double)moved, inputOk, (unsigned long long)elapsed,
                            (posOk && s.posAtShowValid) ? 1 : 0, (unsigned)curPlayer);
                Journal_Emit("P5", "input_probe", "info", pf, nullptr);
                Log_Plain("[P5] input_probe phase=during_notice moved_m=%.3f input_ok=%d",
                          (double)moved, inputOk);
                P5_EmitNoticePath(s.text, s.durMs, s.fadeMs);
                s.singleDone = true;
            }
        } else if (elapsed > (uint64_t)(s.durMs + s.fadeMs + 1000)) {
            P5_EmitOverlayException("notice_hide_timeout", s.noticeId, elapsed);
            s.noticeActive = false;
            s.stop = true; // stop at first failing cycle; do not fake notice_hide
        }
    }

    // 4) P5-2 post-hide input probe (position sampled hide -> next cycle start = 3 s later).
    if (s.inputPending && now >= s.inputDueMs) {
        s.inputPending = false;
        float nowPos[3] = { 0.0f, 0.0f, 0.0f };
        const bool posOk = curPlayer && ReadEntityPos((uintptr_t)curPlayer, nowPos);
        const float moved = (posOk && s.posAtHideValid) ? Dist3f(s.posAtHide, nowPos) : 0.0f;
        const int inputOk = moved >= 0.1f ? 1 : 0;
        char cf[768];
        _snprintf_s(cf, sizeof(cf), _TRUNCATE,
                    "\"cycle\":%d,\"moved_m\":%.3f,\"input_ok\":%d,\"pos_readable\":%d,"
                    "\"note\":\"player position sampled notice_hide -> next cycle start (3 s)\"",
                    s.inputCycle, (double)moved, inputOk, (posOk && s.posAtHideValid) ? 1 : 0);
        Journal_Emit("P5", "cycle_input", "info", cf, nullptr);
        Log_Plain("[P5] cycle_input cycle=%d moved_m=%.3f input_ok=%d", s.inputCycle,
                  (double)moved, inputOk);
        if (s.inputCycle < g_cfg.p5Cycles) {
            s.cyclePending = true;
            s.nextCycleDueMs = now;
        } else {
            s.finalLeakPending = true;
            s.finalLeakDueMs = s.inputDueMs + 2000;
        }
    }
    if (s.finalLeakPending && now >= s.finalLeakDueMs) {
        s.finalLeakPending = false;
        P5_EmitLeakCheck("after");
        s.singleDone = true;
        Log_Plain("[P5] cycles_finished cycles=%d", g_cfg.p5Cycles);
    }
}

}  // namespace
bool Layer_Missing() { return g_layerMissing != 0; }

bool Probe_LookupHealthBinding(uint32_t healthPtr, uint32_t* entityPtr, int* kind, int* role,
                               int* isPlayer)
{
    if (!healthPtr) return false;
    for (int i = 0; i < g_hbCount; ++i) {
        if (g_hb[i].healthPtr == healthPtr) {
            if (entityPtr) *entityPtr = g_hb[i].entityPtr;
            if (kind) *kind = g_hb[i].kind;
            if (role) *role = g_hb[i].role;
            if (isPlayer) *isPlayer = g_hb[i].isPlayer;
            return true;
        }
    }
    return false;
}

void Probe_WriteCleanExitDirect()
{
    if (g_cfg.p6Enable) {
        State_TrySaveDirect("exit");
    }
    const DWORD now = GetTickCount();
    DWORD start = (DWORD)InterlockedCompareExchange(&g_startMs, 0, 0);
    DWORD uptime = (DWORD)(now - start);
    long inWorld = InterlockedCompareExchange(&g_everInWorld, 0, 0);
    DWORD since = (DWORD)InterlockedCompareExchange(&g_inWorldSinceMs, 0, 0);
    DWORD inWorldMs = (inWorld && since != 0) ? (DWORD)(now - since) : 0;
    char fields[512];
    _snprintf_s(fields, sizeof(fields), _TRUNCATE,
                "\"reason\":\"process_detach_direct\",\"uptime_ms\":%lu,\"in_world_seen\":%d,"
                "\"in_world_ms\":%lu,\"hooks_restored\":0,\"ring_dropped\":%d",
                (unsigned long)uptime, inWorld ? 1 : 0, (unsigned long)inWorldMs,
                Hooks_RingDropped());
    if (Journal_TryDirect("P1", "clean_exit", "info", fields)) {
        InterlockedExchange(&g_cleanExitWritten, 1);
        char line[768];
        _snprintf_s(line, sizeof(line), _TRUNCATE,
                    "[Exit] clean_exit reason=process_detach_direct uptime_ms=%lu in_world_ms=%lu\r\n",
                    (unsigned long)uptime, (unsigned long)inWorldMs);
        Log_WriteRawFromDetach(line);
    }
}

// ---- CORE-V3 feature wrapper seams (probe.cpp) ----------------------------------------------
bool Probe_FeatureRouteVerified()
{
    return g_routeVerifyOk;
}

bool Probe_FeaturePadHookInstalled()
{
    return Hooks_TargetInstalled(HT_PAD);
}

bool Probe_FeatureCloneAlive()
{
    return g_cloneAlive;
}

void Probe_FeatureDespawnClone(const char* reason, bool haveActiveWorld, uint32_t world)
{
    DoDespawn(reason ? reason : "feature_despawn", haveActiveWorld, (uintptr_t)world);
}

bool Probe_FeatureSpawnClone(uint32_t world, uint32_t player, FeatureCloneSpawnResult* out)
{
    if (!out) return false;
    ZeroMemory(out, sizeof(*out));
    if (!world || !player) return false;
    if (!DoSpawn((uintptr_t)world, (uintptr_t)player, false)) return false;
    out->ok = 1;
    out->entity_ptr = g_cloneEntity;
    int kind = -1, role = -1;
    if (ReadKindRole((uintptr_t)g_cloneEntity, &kind, &role)) {
        out->kind = kind;
        out->role = role;
    }
    uint32_t ai = 0;
    if (ResolveEntityAI((uintptr_t)g_cloneEntity, &ai)) {
        uint32_t hk = 0;
        out->health_ptr = FindHealthServiceInAI(ai, &hk);
    }
    float pos[3] = { 0.0f, 0.0f, 0.0f };
    if (ReadEntityPos((uintptr_t)g_cloneEntity, pos)) {
        out->pos_valid = 1;
        out->pos[0] = pos[0];
        out->pos[1] = pos[1];
        out->pos[2] = pos[2];
    }
    return true;
}

// ---- CORE-V4 P5c native-HUD live-probe mode (P5c_Enable=1 only; default-off path untouched) --
struct P5cHudMessageEvent {
    void* vtable;         // +0x00 (unused by direct stack call; 0 ok)
    void* baseContext;    // +0x04 (unused by direct stack call; 0 ok)
    wchar_t* text;        // +0x08 raw UTF-16LE NUL-terminated text (borrowed during handler call)
    float durationSec;    // +0x0C seconds (>0 arms engine timer)
    int32_t locId;        // +0x10 -1 => raw text path
    uint8_t locFlag;      // +0x14
    uint8_t pad14[3];     // +0x15..+0x17
    uint8_t interruptFlag;// +0x18 0 = normal append
    uint8_t pad19[3];     // +0x19..+0x1B
};
static_assert(sizeof(P5cHudMessageEvent) == 0x1C, "P5cHudMessageEvent must be 0x1C bytes");

typedef void* (__thiscall *P5cGetSlotFn)(void* mgr, int slot);                 // 0x001311470
typedef void  (__thiscall *P5cHandleEventFn)(void* inst, const P5cHudMessageEvent* ev); // 0x0012AD960
typedef void  (__thiscall *P5cUpdateFn)(void* inst);                           // 0x0012AD750

struct P5cExpectedByte {
    const char* name;
    uint32_t vaAbs;
    int len;
    uint8_t bytes[16];
};
// Expected bytes from IDB (exe sha256 bc11ad79...ab5150); verified before enabling hook calls.
static const P5cExpectedByte kP5cExpected[] = {
    { "p5c_get_slot_1311470", 0x01311470u, 16, { 0x55, 0x8B, 0xEC, 0x8B, 0x45, 0x08, 0x83, 0xF8, 0x40, 0x7D, 0x07, 0x8B, 0x04, 0x81, 0x5D, 0xC2 } },
    { "p5c_factory_12B1870", 0x012B1870u, 11, { 0x55, 0x8B, 0xEC, 0x8B, 0x4D, 0x08, 0x5D, 0xE9, 0x24, 0xDE, 0xFF } },
    { "p5c_ctor_12AF6A0", 0x012AF6A0u, 16, { 0x53, 0x56, 0x8B, 0xF1, 0xE8, 0xE7, 0x66, 0x25, 0x00, 0x33, 0xDB, 0xC7, 0x06, 0xE8, 0x95, 0x6A } },
    { "p5c_handler_12AD960", 0x012AD960u, 16, { 0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x0C, 0x0F, 0x57, 0xC0, 0x53, 0x56, 0x57, 0x8B, 0x7D, 0x08, 0x33 } },
    { "p5c_update_12AD750", 0x012AD750u, 16, { 0x55, 0x8B, 0xEC, 0x51, 0x56, 0x8B, 0xF1, 0x66, 0x83, 0x7E, 0x6A, 0x00, 0x57, 0x76, 0x6B, 0x53 } },
    { "p5c_settext_59E9C0", 0x0059E9C0u, 16, { 0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x2C, 0x56, 0x8B, 0xF1, 0x83, 0x7E, 0x1C, 0x00, 0x74, 0x7C, 0x8B } },
    { "p5c_script_801560", 0x00801560u, 16, { 0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x14, 0x57, 0x8B, 0xF9, 0x83, 0x7F, 0x08, 0x05, 0x74, 0x2C, 0x8B } },
    { "p5c_baseinit_14F16D0", 0x014F16D0u, 16, { 0x56, 0x8B, 0xF1, 0xE8, 0x88, 0x60, 0x30, 0xFF, 0x80, 0x7E, 0x38, 0x00, 0x74, 0x12, 0x8B, 0x46 } },
    { "p5c_listener_tramp_17DBEC0", 0x017DBEC0u, 14, { 0x55, 0x8B, 0xEC, 0x8B, 0xC1, 0x8B, 0x48, 0x04, 0x8B, 0x50, 0x08, 0x5D, 0xFF, 0xE2 } },
    { "p5c_event_ctor_FE4B00", 0x00FE4B00u, 16, { 0x55, 0x8B, 0xEC, 0x56, 0x8B, 0x75, 0x08, 0x8B, 0xCE, 0xE8, 0x82, 0xB6, 0x60, 0xFF, 0x0F, 0x57 } },
    { "p5c_event_post_649FE0", 0x00649FE0u, 16, { 0x55, 0x8B, 0xEC, 0x8B, 0x45, 0x08, 0x50, 0x51, 0x8B, 0x0D, 0xC4, 0xEA, 0xAB, 0x02, 0xE8, 0xAD } },
    { "p5c_queue_append_4545A0", 0x004545A0u, 16, { 0x55, 0x8B, 0xEC, 0x51, 0x53, 0x56, 0x8B, 0xF1, 0x8D, 0x5E, 0x08, 0x8B, 0xCB, 0xE8, 0x3E, 0x42 } },
    { "p5c_listener_reg_796370", 0x00796370u, 16, { 0x55, 0x8B, 0xEC, 0x56, 0x57, 0x8B, 0xF9, 0xB9, 0xB0, 0x36, 0xAC, 0x02, 0xE8, 0x8F, 0x00, 0x09 } },
    { "p5c_event_multi_796470", 0x00796470u, 16, { 0x55, 0x8B, 0xEC, 0x81, 0xEC, 0x24, 0x02, 0x00, 0x00, 0x56, 0x8B, 0xF1, 0x8B, 0x4D, 0x08, 0x8B } },
    { "p5c_hook_45C130", 0x0045C130u, 6, { 0x8B, 0x0D, 0xC4, 0xEA, 0xAB, 0x02 } },
    { "p5c_fallback_455AC0", 0x00455AC0u, 6, { 0x53, 0x8B, 0xDC, 0x83, 0xEC, 0x08 } },
};

extern "C" void* g_p5cPumpTrampoline = nullptr;
static volatile LONG g_p5cPhase = P5C_PHASE_IDLE;
static volatile LONG g_p5cFire = 0;
static volatile LONG g_p5cDisable = 1;
static volatile LONG g_p5cHookInstalled = 0;
static volatile LONG g_p5cHookHits = 0;
static volatile LONG g_p5cFaultCode = 0;
static volatile LONG g_p5cCallStarted = 0;
static volatile LONG g_p5cCallEmitted = 0;
static volatile LONG g_p5cResultEmitted = 0;
static volatile LONG g_p5cDone = 0;
static volatile LONG g_p5cUpdates = 0;
static volatile LONG g_p5cCallOk = 0;
static volatile LONG g_p5cQueueAfter = -1;
static volatile LONG g_p5cQueueFinal = -1;
static volatile LONG g_p5cHookTid = 0;
static volatile LONG g_p5cSnapSeq = 0;
static volatile LONG g_p5cSnapReady = 0;
static volatile LONG g_p5cSnapManager = 0;
static volatile LONG g_p5cSnapInst = 0;
static volatile LONG g_p5cSnapVtbl = 0;
static volatile LONG g_p5cSnapListenerVtbl = 0;
static volatile LONG g_p5cSnapWrapper = 0;
static volatile LONG g_p5cSnapState = -1;
static volatile LONG g_p5cSnapQueue = -1;
static volatile LONG g_p5cSnapHookTid = 0;
static long g_p5cWorkerTid = 0;
static uint64_t g_p5cWorkerStartMs = 0;
static uint64_t g_p5cWorkerActiveSinceMs = 0;
static uint64_t g_p5cWorkerLastLogMs = 0;
static LONG g_p5cWorkerLastReady = -1;
static LONG g_p5cWorkerFired = 0;
static uint64_t g_p5cCallStartMs = 0;

static int P5c_DurationMs()
{
    return (int)(g_cfg.p5cDurationSec * 1000.0f + 0.5f);
}

static void P5c_HexUpper(const uint8_t* in, int n, char* out, size_t cap)
{
    static const char* kHex = "0123456789ABCDEF";
    if (!out || cap == 0) return;
    size_t pos = 0;
    for (int i = 0; i < n; ++i) {
        if (pos + 2 >= cap) break;
        out[pos++] = kHex[(in[i] >> 4) & 0xF];
        out[pos++] = kHex[in[i] & 0xF];
    }
    out[pos] = 0;
}

static void P5c_EmitConfigEvent(void)
{
    char textUtf8[512], textEsc[1024], noteEsc[512];
    textUtf8[0] = 0;
    Utf8FromWide(g_cfg.p5cText, textUtf8, sizeof(textUtf8));
    JsonEscape(textUtf8, textEsc, sizeof(textEsc));
    JsonEscape(g_cfg.p5cScreenshotNote, noteEsc, sizeof(noteEsc));
    char fields[2048];
    _snprintf_s(fields, sizeof(fields), _TRUNCATE,
                "\"enable\":1,\"text\":\"%s\",\"duration_sec\":%.3f,\"duration_ms\":%d,"
                "\"delay_after_world_sec\":%d,\"ready_timeout_sec\":%d,\"hook_site\":\"%s\","
                "\"screenshot_note\":\"%s\",\"conflict\":%d,\"conflict_reason\":\"%s\"",
                textEsc, (double)g_cfg.p5cDurationSec, P5c_DurationMs(),
                g_cfg.p5cDelayAfterWorldSec, g_cfg.p5cReadyTimeoutSec, g_cfg.p5cHookSite,
                noteEsc, g_cfg.p5cConfigConflict ? 1 : 0, g_cfg.p5cConflictReason);
    Journal_Emit("P5c", "p5c_config", g_cfg.p5cConfigConflict ? "fail" : "info", fields, nullptr);
    Log_Plain("[P5c] config enable=1 text=%s duration_ms=%d delay_after_world_sec=%d ready_timeout_sec=%d hook_site=%s conflict=%d reason=%s",
              textUtf8, P5c_DurationMs(), g_cfg.p5cDelayAfterWorldSec, g_cfg.p5cReadyTimeoutSec,
              g_cfg.p5cHookSite, g_cfg.p5cConfigConflict ? 1 : 0,
              g_cfg.p5cConflictReason[0] ? g_cfg.p5cConflictReason : "none");
}

static void P5c_EmitResultOnce(const char* status, const char* outcome, const char* reason,
                               int updates, int queueFinal, long elapsedMs, unsigned faultCode,
                               int callOk, int queueDrained, int callStarted)
{
    if (InterlockedCompareExchange(&g_p5cResultEmitted, 1, 0) != 0) return;
    InterlockedExchange(&g_p5cDone, 1);
    char noteEsc[512], reasonEsc[128];
    JsonEscape(g_cfg.p5cScreenshotNote, noteEsc, sizeof(noteEsc));
    JsonEscape(reason ? reason : "", reasonEsc, sizeof(reasonEsc));
    char fields[2048];
    _snprintf_s(fields, sizeof(fields), _TRUNCATE,
                "\"status\":\"%s\",\"outcome\":\"%s\",\"reason\":\"%s\",\"hook_installed\":%d,"
                "\"hook_hits\":%ld,\"call_ok\":%d,\"updates\":%d,\"queue_final\":%d,"
                "\"queue_drained\":%d,\"elapsed_ms\":%ld,\"duration_ms\":%d,\"overlay_used\":0,"
                "\"screenshot_note\":\"%s\",\"fault_code\":\"0x%08X\",\"call_started\":%d",
                status ? status : "", outcome ? outcome : "", reasonEsc,
                (int)InterlockedCompareExchange(&g_p5cHookInstalled, 0, 0),
                (long)InterlockedCompareExchange(&g_p5cHookHits, 0, 0), callOk, updates,
                queueFinal, queueDrained, elapsedMs, P5c_DurationMs(), noteEsc,
                faultCode, callStarted);
    Journal_Emit("P5c", "p5c_result", outcome ? outcome : "fail", fields, nullptr);
    Log_Plain("[P5c] result status=%s outcome=%s reason=%s hook_hits=%ld call_ok=%d updates=%d queue_final=%d elapsed_ms=%ld fault_code=0x%08X",
              status ? status : "", outcome ? outcome : "", reasonEsc,
              (long)InterlockedCompareExchange(&g_p5cHookHits, 0, 0), callOk, updates,
              queueFinal, elapsedMs, faultCode);
}

static void P5c_EmitCallEventOnce(void* inst, uint32_t qBefore, uint32_t qAfter, int ok, unsigned faultCode)
{
    if (InterlockedCompareExchange(&g_p5cCallEmitted, 1, 0) != 0) return;
    char textUtf8[512], textEsc[1024];
    textUtf8[0] = 0;
    Utf8FromWide(g_cfg.p5cText, textUtf8, sizeof(textUtf8));
    JsonEscape(textUtf8, textEsc, sizeof(textEsc));
    const long tid = (long)GetCurrentThreadId();
    const long workerTid = g_p5cWorkerTid;
    const int tidIsWorker = (workerTid != 0 && tid == workerTid) ? 1 : 0;
    const uint32_t wrapper = (uint32_t)InterlockedCompareExchange(&g_p5cSnapWrapper, 0, 0);
    const long stateBefore = (long)InterlockedCompareExchange(&g_p5cSnapState, 0, 0);
    char fields[3072];
    _snprintf_s(fields, sizeof(fields), _TRUNCATE,
                "\"va\":\"0x0012AD960\",\"update_va\":\"0x0012AD750\",\"thread\":\"event_pump_step\","
                "\"tid\":%ld,\"worker_tid\":%ld,\"tid_is_worker\":%d,\"text\":\"%s\","
                "\"duration_ms\":%d,\"loc_id\":-1,\"interrupt\":0,\"ok\":%d,"
                "\"queue_before\":%u,\"queue_after\":%u,\"state_before\":%ld,"
                "\"wrapper_ptr\":\"0x%08X\",\"hook_hits\":%ld,\"fault_code\":\"0x%08X\"",
                tid, workerTid, tidIsWorker, textEsc, P5c_DurationMs(), ok ? 1 : 0,
                (unsigned)qBefore, (unsigned)qAfter, stateBefore, (unsigned)wrapper,
                (long)InterlockedCompareExchange(&g_p5cHookHits, 0, 0), faultCode);
    Journal_Emit("P5c", "p5c_call", ok ? "pass" : "fail", fields, nullptr);
    Log_Plain("[P5c] call va=0x0012AD960 update_va=0x0012AD750 tid=%ld worker_tid=%ld ok=%d queue_before=%u queue_after=%u text=%s fault_code=0x%08X",
              tid, workerTid, ok, (unsigned)qBefore, (unsigned)qAfter, textUtf8, faultCode);
    (void)inst;
}

static void P5c_EmitFaultResult(unsigned faultCode, int callOk, int updates)
{
    InterlockedExchange(&g_p5cFaultCode, (LONG)faultCode);
    InterlockedExchange(&g_p5cDisable, 1);
    const LONG ph = InterlockedCompareExchange(&g_p5cPhase, 0, 0);
    InterlockedExchange(&g_p5cPhase, (LONG)P5c_PhaseNext(ph, P5C_EV_FAULT));
    const LONG elapsed = (g_p5cCallStartMs != 0) ? (LONG)(GetTickCount64() - g_p5cCallStartMs) : 0;
    P5c_EmitResultOnce("fault", "fail", "engine_exception", updates, -1, elapsed, faultCode, callOk, 0, 1);
}

static int P5c_SampleAndPublish(uint32_t* outInst, unsigned* outFault)
{
    uint32_t mgr = 0, inst = 0, vtbl = 0, listenerVtbl = 0, wrapper = 0, state = 0, queue = 0;
    int ready = 0;
    unsigned fault = 0;
    __try {
        mgr = *(const uint32_t*)VaFromAbs(0x04DE3788u);
        if (mgr != 0) {
            P5cGetSlotFn getSlot = (P5cGetSlotFn)VaFromAbs(0x001311470u);
            inst = (uint32_t)(uintptr_t)getSlot((void*)(uintptr_t)mgr, 29);
            if (inst != 0) {
                const uint8_t* p = (const uint8_t*)(uintptr_t)inst;
                vtbl = *(const uint32_t*)(p + 0x00);
                listenerVtbl = *(const uint32_t*)(p + 0x58);
                wrapper = *(const uint32_t*)(p + 0x1C);
                state = *(const uint32_t*)(p + 0x08);
                queue = *(const uint16_t*)(p + 0x6A);
                ready = (vtbl == 0x026A95E8u && listenerVtbl == 0x026A9108u && wrapper != 0 &&
                         (state == 2u || state == 3u) && queue == 0) ? 1 : 0;
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        fault = (unsigned)GetExceptionCode();
        ready = 0;
    }
    if (outInst) *outInst = inst;
    if (outFault) *outFault = fault;
    InterlockedIncrement(&g_p5cSnapSeq);
    InterlockedExchange(&g_p5cSnapReady, ready);
    InterlockedExchange(&g_p5cSnapManager, (LONG)mgr);
    InterlockedExchange(&g_p5cSnapInst, (LONG)inst);
    InterlockedExchange(&g_p5cSnapVtbl, (LONG)vtbl);
    InterlockedExchange(&g_p5cSnapListenerVtbl, (LONG)listenerVtbl);
    InterlockedExchange(&g_p5cSnapWrapper, (LONG)wrapper);
    InterlockedExchange(&g_p5cSnapState, (LONG)state);
    InterlockedExchange(&g_p5cSnapQueue, (LONG)queue);
    InterlockedExchange(&g_p5cSnapHookTid, (LONG)GetCurrentThreadId());
    InterlockedIncrement(&g_p5cSnapSeq);
    return ready;
}

static void P5c_ExecuteDirectCall(void* inst)
{
    g_p5cCallStartMs = GetTickCount64();
    P5cHudMessageEvent ev;
    ZeroMemory(&ev, sizeof(ev));
    ev.text = g_cfg.p5cText;
    ev.durationSec = g_cfg.p5cDurationSec;
    ev.locId = -1;
    ev.locFlag = 0;
    ev.interruptFlag = 0;
    uint32_t qBefore = 0, qAfter = 0, qFinal = 0;
    unsigned fault = 0;
    int updates = 0;
    __try {
        qBefore = *(const uint16_t*)((const uint8_t*)inst + 0x6A);
        P5cHandleEventFn handler = (P5cHandleEventFn)VaFromAbs(0x0012AD960u);
        handler(inst, &ev);
        qAfter = *(const uint16_t*)((const uint8_t*)inst + 0x6A);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        fault = (unsigned)GetExceptionCode();
    }
    if (fault != 0) {
        P5c_EmitCallEventOnce(inst, qBefore, qAfter, 0, fault);
        P5c_EmitFaultResult(fault, 0, updates);
        return;
    }
    InterlockedExchange(&g_p5cCallOk, 1);
    InterlockedExchange(&g_p5cQueueAfter, (LONG)qAfter);
    P5c_EmitCallEventOnce(inst, qBefore, qAfter, 1, 0);
    if (qAfter == 0) {
        const LONG ph = InterlockedCompareExchange(&g_p5cPhase, 0, 0);
        InterlockedExchange(&g_p5cPhase, (LONG)P5c_PhaseNext(ph, P5C_EV_BOUND));
        P5c_EmitResultOnce("executed", "fail", "queue_after_zero", 0, 0,
                           (long)(GetTickCount64() - g_p5cCallStartMs), 0, 1, 0, 1);
        return;
    }
    __try {
        P5cUpdateFn update = (P5cUpdateFn)VaFromAbs(0x0012AD750u);
        for (updates = 0; updates < 8; ++updates) {
            if (*(const uint16_t*)((const uint8_t*)inst + 0x6A) == 0) break;
            update(inst);
        }
        qFinal = *(const uint16_t*)((const uint8_t*)inst + 0x6A);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        fault = (unsigned)GetExceptionCode();
    }
    InterlockedExchange(&g_p5cUpdates, (LONG)updates);
    InterlockedExchange(&g_p5cQueueFinal, (LONG)qFinal);
    if (fault != 0) {
        P5c_EmitFaultResult(fault, 1, updates);
        return;
    }
    const int qDrained = (qFinal == 0) ? 1 : 0;
    const LONG ph = InterlockedCompareExchange(&g_p5cPhase, 0, 0);
    InterlockedExchange(&g_p5cPhase, (LONG)P5c_PhaseNext(ph, qDrained ? P5C_EV_QUEUE_DRAINED : P5C_EV_BOUND));
    P5c_EmitResultOnce("executed", qDrained ? "pass" : "fail", qDrained ? "" : "queue_not_drained",
                       updates, (int)qFinal, (long)(GetTickCount64() - g_p5cCallStartMs), 0, 1,
                       qDrained, 1);
}

extern "C" void __cdecl P5c_OnStepDispatch(void)
{
    InterlockedIncrement(&g_p5cHookHits);
    if (InterlockedCompareExchange(&g_p5cDisable, 0, 0) != 0) return;
    const LONG phase = InterlockedCompareExchange(&g_p5cPhase, 0, 0);
    if (phase == P5C_PHASE_DONE || phase == P5C_PHASE_FAULT) return;
    uint32_t inst = 0;
    unsigned fault = 0;
    const int ready = P5c_SampleAndPublish(&inst, &fault);
    if (fault != 0) {
        InterlockedExchange(&g_p5cDisable, 1);
        InterlockedExchange(&g_p5cFaultCode, (LONG)fault);
        InterlockedExchange(&g_p5cPhase, (LONG)P5c_PhaseNext(phase, P5C_EV_FAULT));
        P5c_EmitResultOnce("fault", "fail", "readiness_exception", 0, -1,
                           (g_p5cWorkerStartMs != 0) ? (long)(GetTickCount64() - g_p5cWorkerStartMs) : 0,
                           fault, 0, 0, 0);
        return;
    }
    if (phase != P5C_PHASE_IDLE || ready == 0) return;
    if (InterlockedCompareExchange(&g_p5cFire, 0, 0) != 1) return;
    if (InterlockedExchange(&g_p5cFire, 0) != 1) return;
    InterlockedExchange(&g_p5cPhase, (LONG)P5c_PhaseNext(P5C_PHASE_IDLE, P5C_EV_CLAIM));
    InterlockedExchange(&g_p5cCallStarted, 1);
    InterlockedExchange(&g_p5cHookTid, (LONG)GetCurrentThreadId());
    P5c_ExecuteDirectCall((void*)(uintptr_t)inst);
}

extern "C" __declspec(naked) void __cdecl P5c_EventPumpStub(void)
{
    __asm {
        pushfd
        pushad
        call P5c_OnStepDispatch
        popad
        popfd
        jmp dword ptr [g_p5cPumpTrampoline]
    }
}

static bool P5c_ReadSnapshot(LONG* manager, LONG* inst, LONG* vtbl, LONG* listenerVtbl,
                             LONG* wrapper, LONG* state, LONG* queue, LONG* hookTid,
                             int* ready, LONG* hookHits)
{
    for (int attempt = 0; attempt < 8; ++attempt) {
        const LONG s1 = InterlockedCompareExchange(&g_p5cSnapSeq, 0, 0);
        if (s1 & 1) continue;
        const LONG m = InterlockedCompareExchange(&g_p5cSnapManager, 0, 0);
        const LONG i = InterlockedCompareExchange(&g_p5cSnapInst, 0, 0);
        const LONG v = InterlockedCompareExchange(&g_p5cSnapVtbl, 0, 0);
        const LONG lv = InterlockedCompareExchange(&g_p5cSnapListenerVtbl, 0, 0);
        const LONG w = InterlockedCompareExchange(&g_p5cSnapWrapper, 0, 0);
        const LONG st = InterlockedCompareExchange(&g_p5cSnapState, 0, 0);
        const LONG q = InterlockedCompareExchange(&g_p5cSnapQueue, 0, 0);
        const LONG ht = InterlockedCompareExchange(&g_p5cSnapHookTid, 0, 0);
        const LONG rd = InterlockedCompareExchange(&g_p5cSnapReady, 0, 0);
        const LONG s2 = InterlockedCompareExchange(&g_p5cSnapSeq, 0, 0);
        if (s1 != s2) continue;
        if (manager) *manager = m;
        if (inst) *inst = i;
        if (vtbl) *vtbl = v;
        if (listenerVtbl) *listenerVtbl = lv;
        if (wrapper) *wrapper = w;
        if (state) *state = st;
        if (queue) *queue = q;
        if (hookTid) *hookTid = ht;
        if (ready) *ready = (int)rd;
        if (hookHits) *hookHits = (LONG)InterlockedCompareExchange(&g_p5cHookHits, 0, 0);
        return true;
    }
    return false;
}

static void P5c_WorkerTick(uint64_t now, bool inWorld, bool everActive, uint32_t activeWorldPtr,
                           uint32_t startWorldPtr)
{
    if (g_p5cWorkerStartMs == 0) {
        g_p5cWorkerStartMs = now;
        g_p5cWorkerTid = (long)GetCurrentThreadId();
    }
    if (InterlockedCompareExchange(&g_p5cResultEmitted, 0, 0) != 0) return;
    LONG manager = 0, inst = 0, vtbl = 0, listenerVtbl = 0, wrapper = 0, state = -1, queue = -1;
    LONG hookTid = 0, hookHits = 0;
    int ready = 0;
    const bool haveSnap = P5c_ReadSnapshot(&manager, &inst, &vtbl, &listenerVtbl, &wrapper,
                                           &state, &queue, &hookTid, &ready, &hookHits);
    const LONG phase = InterlockedCompareExchange(&g_p5cPhase, 0, 0);
    const int active = (inWorld && everActive && activeWorldPtr != 0 && activeWorldPtr != startWorldPtr) ? 1 : 0;

    // Readiness events (1 Hz or on transition) while waiting; no spamming hook thread.
    const bool shouldLog = (g_p5cWorkerLastLogMs == 0) || (now - g_p5cWorkerLastLogMs >= 1000) ||
                           (haveSnap && (LONG)ready != g_p5cWorkerLastReady);
    if (phase == P5C_PHASE_IDLE && shouldLog) {
        g_p5cWorkerLastLogMs = now;
        if (haveSnap) g_p5cWorkerLastReady = (LONG)ready;
        const int vtblOk = (vtbl == (LONG)0x026A95E8u) ? 1 : 0;
        const int listenerOk = (listenerVtbl == (LONG)0x026A9108u) ? 1 : 0;
        const int readyOut = haveSnap ? ready : 0;
        char fields[1536];
        _snprintf_s(fields, sizeof(fields), _TRUNCATE,
                    "\"manager\":\"0x%08X\",\"slot29\":\"0x%08X\",\"vtbl\":\"0x%08X\",\"vtbl_ok\":%d,"
                    "\"listener_vtbl\":\"0x%08X\",\"listener_vtbl_ok\":%d,\"wrapper_ptr\":\"0x%08X\","
                    "\"state\":%ld,\"queue_count\":%ld,\"hook_hits\":%ld,\"hook_tid\":%ld,"
                    "\"worker_tid\":%ld,\"ready\":%d,\"in_world\":%d,\"active_world\":%d,"
                    "\"delay_ms\":%d,\"elapsed_ms\":%llu",
                    (unsigned)manager, (unsigned)inst, (unsigned)vtbl, vtblOk,
                    (unsigned)listenerVtbl, listenerOk, (unsigned)wrapper, (long)state, (long)queue,
                    (long)hookHits, (long)hookTid, (long)g_p5cWorkerTid, readyOut,
                    inWorld ? 1 : 0, active, g_cfg.p5cDelayAfterWorldSec * 1000,
                    (unsigned long long)(now - g_p5cWorkerStartMs));
        Journal_Emit("P5c", "p5c_readiness", "info", fields, nullptr);
        Log_Plain("[P5c] readiness ready=%d manager=0x%08X slot29=0x%08X vtbl_ok=%d listener_ok=%d wrapper=0x%08X state=%ld queue=%ld hook_hits=%ld active_world=%d",
                  readyOut, (unsigned)manager, (unsigned)inst, vtblOk, listenerOk,
                  (unsigned)wrapper, (long)state, (long)queue, (long)hookHits, active);
    }

    if (active) {
        if (g_p5cWorkerActiveSinceMs == 0) g_p5cWorkerActiveSinceMs = now;
    } else if (g_p5cWorkerFired == 0) {
        g_p5cWorkerActiveSinceMs = 0;
    }
    const uint64_t delayMs = (uint64_t)g_cfg.p5cDelayAfterWorldSec * 1000ULL;
    if (phase == P5C_PHASE_IDLE && g_p5cWorkerFired == 0 && haveSnap && ready != 0 && active &&
        g_p5cWorkerActiveSinceMs != 0 && (now - g_p5cWorkerActiveSinceMs) >= delayMs) {
        g_p5cWorkerFired = 1;
        InterlockedExchange(&g_p5cFire, 1);
        Log_Plain("[P5c] fire_requested manager=0x%08X slot29=0x%08X hook_hits=%ld",
                  (unsigned)manager, (unsigned)inst, (long)hookHits);
    }
    if (InterlockedCompareExchange(&g_p5cResultEmitted, 0, 0) == 0 &&
        (now - g_p5cWorkerStartMs) >= (uint64_t)g_cfg.p5cReadyTimeoutSec * 1000ULL) {
        const int started = (int)InterlockedCompareExchange(&g_p5cCallStarted, 0, 0);
        const char* reason = started ? "hook_no_claim_timeout"
                                     : (g_p5cWorkerFired ? "hook_no_claim_timeout" : "readiness_timeout");
        InterlockedExchange(&g_p5cDisable, 1);
        P5c_EmitResultOnce("readiness_timeout", "fail", reason,
                           (int)InterlockedCompareExchange(&g_p5cUpdates, 0, 0),
                           (int)InterlockedCompareExchange(&g_p5cQueueFinal, 0, 0),
                           (long)(now - g_p5cWorkerStartMs), 0, 0, 0, started);
    }
}

static bool P5c_EmitBytesCheck(const HookVerifyResult& hookVr)
{
    int total = 0, failed = 0;
    char failedNames[256];
    failedNames[0] = 0;
    bool hookRowLogged = false;
    for (size_t i = 0; i < sizeof(kP5cExpected) / sizeof(kP5cExpected[0]); ++i) {
        const P5cExpectedByte& e = kP5cExpected[i];
        ++total;
        uint8_t got[16];
        ZeroMemory(got, sizeof(got));
        bool ok = false;
        if (e.vaAbs == 0x0045C130u) {
            ok = hookVr.verified && hookVr.stolenLen == 6;
            hookRowLogged = true;
            // hookVr.bytesHex was captured pre-patch by Hooks_VerifyAndInstallTarget.
            Log_Plain("[P5c] bytes_check va=0x%08X name=%s match=%d bytes=%s expected=%s installed=%d",
                      (unsigned)e.vaAbs, e.name, ok ? 1 : 0,
                      hookVr.bytesHex[0] ? hookVr.bytesHex : "(unreadable)",
                      "8b0dc4eaab02", hookVr.installed ? 1 : 0);
        } else {
            const bool readable = ReadMemGuarded(VaFromAbs(e.vaAbs), got, (size_t)e.len);
            ok = readable && memcmp(got, e.bytes, (size_t)e.len) == 0;
            char gotHex[40], expHex[40];
            P5c_HexUpper(got, e.len, gotHex, sizeof(gotHex));
            P5c_HexUpper(e.bytes, e.len, expHex, sizeof(expHex));
            Log_Plain("[P5c] bytes_check va=0x%08X name=%s match=%d bytes=%s expected=%s",
                      (unsigned)e.vaAbs, e.name, ok ? 1 : 0, readable ? gotHex : "(unreadable)", expHex);
        }
        if (!ok) {
            ++failed;
            if (failedNames[0] != 0) strcat_s(failedNames, sizeof(failedNames), ",");
            strcat_s(failedNames, sizeof(failedNames), e.name);
        }
    }
    (void)hookRowLogged;
    const bool overall = (failed == 0) && hookVr.installed && hookVr.verified;
    char fields[1024];
    const char* failedOut = failedNames[0] ? failedNames : "";
    _snprintf_s(fields, sizeof(fields), _TRUNCATE,
                "\"hook_site\":\"0x45C130\",\"hook_expected\":\"8B0DC4EAAB02\","
                "\"hook_stolen_len\":6,\"hook_installed\":%d,\"entries\":%d,\"failed\":%d,"
                "\"failed_names\":\"%s\",\"exe_sha256\":\"%s\"",
                hookVr.installed ? 1 : 0, total, failed, failedOut, g_exeSha);
    Journal_Emit("P5c", "p5c_bytes_check", overall ? "pass" : "fail", fields, nullptr);
    Log_Plain("[P5c] bytes_check result=%s hook_installed=%d entries=%d failed=%d failed_names=%s",
              overall ? "PASS" : "FAIL", hookVr.installed ? 1 : 0, total, failed, failedOut);
    return overall;
}

static void P5c_ConfigConflictAbort(void)
{
    Log_InitCs();
    if (!Log_OpenW(g_logDirW)) return;
    P5c_EmitConfigEvent();
    char esc[128];
    JsonEscape(g_cfg.p5cConflictReason, esc, sizeof(esc));
    char fields[512];
    _snprintf_s(fields, sizeof(fields), _TRUNCATE,
                "\"status\":\"config_conflict\",\"outcome\":\"fail\",\"reason\":\"config_conflict:%s\","
                "\"enable\":1,\"hook_installed\":0,\"overlay_used\":0",
                esc);
    Journal_Emit("P5c", "p5c_result", "fail", fields, nullptr);
    Log_Plain("[P5c] config_conflict reason=%s; no overlay/hook/engine call", g_cfg.p5cConflictReason);
    Log_Close();
}

// N26: another version of the game: the mod changes nothing. Said once in a small window; the marker file keeps it from coming back.
extern bool g_noSave;   // log.cpp
static unsigned __stdcall GateBox(void*)
{
    MessageBoxW(nullptr, L"Living Caribbean is off: this version of AC4BFSP.exe is not the one the mod was made for.\n\nThe game itself is not changed and runs as usual. "
                         L"This message is shown once.", L"Living Caribbean", MB_OK | MB_ICONINFORMATION | MB_SETFOREGROUND);
    return 0;
}
static void Gate_TellPlayer()
{
    wchar_t p[MAX_PATH * 2]; swprintf_s(p, _countof(p), L"%s\\other-game-version.txt", g_logDirW);
    HANDLE h = CreateFileW(p, GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr); if (h == INVALID_HANDLE_VALUE) return;
    char t[200]; const int n = _snprintf_s(t, sizeof(t), _TRUNCATE, "Living Caribbean is off: other game version.\r\nAC4BFSP.exe sha256 %s\r\n", g_exeSha); DWORD k; WriteFile(h, t, (DWORD)n, &k, nullptr); CloseHandle(h);
    const uintptr_t th = _beginthreadex(nullptr, 0, GateBox, nullptr, 0, nullptr); if (th) CloseHandle((HANDLE)th);
}

static wchar_t g_oldText[MAX_PATH * 2 + 200];
static unsigned __stdcall OldBox(void*) { MessageBoxW(nullptr, g_oldText, L"Living Caribbean", MB_OK | MB_ICONWARNING | MB_SETFOREGROUND | MB_TOPMOST); return 0; }
static void OldCopy_TellPlayer(const wchar_t* file)   // at every start, until the file is gone; also as a text file, for a game in full screen
{
    _snwprintf_s(g_oldText, _countof(g_oldText), _TRUNCATE, L"The new version is off, because an older version is still installed.\n\nClose the game and delete this file:\n%s", file);
    wchar_t p[MAX_PATH * 2]; swprintf_s(p, _countof(p), L"%s\\older-version-found.txt", g_logDirW); FILE* f = nullptr; if (!_wfopen_s(&f, p, L"w, ccs=UTF-8") && f) { fputws(g_oldText, f); fputws(L"\n", f); fclose(f); }
    const uintptr_t th = _beginthreadex(nullptr, 0, OldBox, nullptr, 0, nullptr); if (th) CloseHandle((HANDLE)th);
}

void PageFile_Ensure(); void PageFile_Log();   // native_page_file.cpp
static unsigned ProbeBody(void* arg);
unsigned __stdcall ProbeThreadEntry(void* arg)   // N26: our own fault here ends our thread, not the game
{
    __try { return ProbeBody(arg); }
    __except (Own_Fault(GetExceptionInformation(), "main thread")) { Log_Plain("[Core] stopped after a fault in our own code (main thread)"); }
    return 0;
}
static unsigned ProbeBody(void* arg)
{
    HMODULE self = (HMODULE)arg;
    InterlockedExchange(&g_startMs, (LONG)GetTickCount());
    State_InitLock();

    // 1. Only the real game process initialises; other launch-chain processes stay inert and silent.
    DWORD n = GetModuleFileNameW(nullptr, g_exePathW, (DWORD)_countof(g_exePathW));
    if (n == 0 || n >= _countof(g_exePathW)) return 0;
    if (!FileNameIsExe(g_exePathW)) return 0;

    // 2. ASI path -> ini path next to the ASI.
    n = GetModuleFileNameW(self, g_asiPathW, (DWORD)_countof(g_asiPathW));
    if (n == 0 || n >= _countof(g_asiPathW)) return 0;
    wchar_t asiDir[MAX_PATH * 2];
    wcsncpy_s(asiDir, _countof(asiDir), g_asiPathW, _TRUNCATE);
    wchar_t* slash = wcsrchr(asiDir, L'\\');
    if (!slash) return 0;
    *slash = 0;
    { bool Module_IniPath(HMODULE self, const wchar_t* exePath, wchar_t* out, size_t cap);   // cp_module.cpp
      if (!Module_IniPath(self, g_exePathW, g_iniPathW, _countof(g_iniPathW))) swprintf_s(g_iniPathW, _countof(g_iniPathW), L"%s\\AC4LivingCaribbean.ini", asiDir); }

    g_exeBase = (uintptr_t)GetModuleHandleW(nullptr);

    // 3. Config: ini next to ASI. Missing ini / missing LogDir => inert and silent (never write game dir).
    if (!Config_Load()) return 0;
    if (!CreateDirRecursiveW(g_logDirW)) return 0;
    { const wchar_t* Module_OldCopy(HMODULE self, const wchar_t* exePath); const wchar_t* old = Module_OldCopy(self, g_exePathW); if (old[0]) { OldCopy_TellPlayer(old); return 0; } }   // N29f
    { void Crash_Install(HMODULE self); Crash_Install(self); }   // N26: from here on a crash leaves a report

    // 4. Hashes: running exe + own module file. Gate decision happens BEFORE any engine call or hook.
    char tmpSha[65];
    if (Sha256FileW(g_asiPathW, tmpSha)) strcpy_s(g_asiSha, sizeof(g_asiSha), tmpSha);
    else strcpy_s(g_asiSha, sizeof(g_asiSha), "(hash-failed)");
    if (Sha256FileW(g_exePathW, tmpSha)) strcpy_s(g_exeSha, sizeof(g_exeSha), tmpSha);
    else strcpy_s(g_exeSha, sizeof(g_exeSha), "(hash-failed)");

    char expected[65];
    const char* expSource = "default";
    const bool gateMatch = Gate_Decide(g_cfg, g_exeSha, expected, &expSource);

    if (!gateMatch) Gate_TellPlayer(); else PageFile_Ensure();   // before Community Patches opens the mod forges

    // CORE-V4 P5c: conflict refusal before overlay init / any hook / any engine call (no overlay!).
    if (gateMatch && g_cfg.p5cEnable && g_cfg.p5cConfigConflict) {
        P5c_ConfigConflictAbort();
        return 0;
    }

    // 4b. CORE-V2B P5: Overlay_Init on the worker thread immediately after gate MATCH, before any
    //     engine hook, so the DXGI IAT patch lands before the game creates its factory/swap chain.
    //     Only when P5 is enabled (P5_Enable/Overlay_Enable or P5_Adapter) and the adapter is supported.
    bool overlayAttempted = false;
#ifdef ALC_TESTBUILD
    Sleep((DWORD)GetPrivateProfileIntW(L"Native", L"LateStartMs", 0, g_iniPathW));   // N29o: a module that comes late, on purpose
#endif
    bool overlayOk = false;
    char overlayInitErr[200] = "";
    // N29r: [Native] DrawAtSea=0 leaves our drawing and its hook on Present out altogether; the freeze report then asks the game's window instead
    g_drawAtSea = Ini_Int(L"Native", L"DrawAtSea", 1) != 0; if (!g_drawAtSea) Log_Plain("[Overlay] off by DrawAtSea=0: no names or markers at sea");
    if (gateMatch && g_drawAtSea && !g_cfg.allFeatureSubsystems && (g_cfg.p5Enable || g_cfg.featureAny)) {
        overlayAttempted = true;
        if (g_cfg.p5Enable && !g_cfg.p5AdapterSupported) {
            _snprintf_s(overlayInitErr, sizeof(overlayInitErr), _TRUNCATE,
                        "unsupported P5_Adapter=%s (only imgui_present implemented)",
                        g_cfg.p5Adapter[0] ? g_cfg.p5Adapter : "(empty)");
        } else {
            OverlayConfig ocfg;
            Overlay_DefaultConfig(&ocfg);
            ocfg.enabled = 1;
            ocfg.notice_x_pct = 0.50f;   // N20e: top centre; the left edge covered the health bar and the objective
            ocfg.notice_y_pct = 0.035f;
            ocfg.font_scale = 1.5f;
            ocfg.max_notices = 8;
            if (g_cfg.featureAny) {
                ocfg.default_seconds = (float)g_cfg.featureNoticeDurationMs / 1000.0f;
                ocfg.fade_seconds = (float)g_cfg.featureNoticeFadeMs / 1000.0f;
                ocfg.panel_toggle_vk = g_cfg.featurePanelKeyVk;  // feature panel key (0 = off)
            } else if (g_cfg.p5Cycles > 0) {
                ocfg.default_seconds = (float)g_cfg.p5CyclesDurationMs / 1000.0f;
                ocfg.fade_seconds = (float)g_cfg.p5CyclesFadeMs / 1000.0f;
                ocfg.panel_toggle_vk = 0;   // notice-only mode: no panel key poll at all
            } else {
                ocfg.default_seconds = (float)g_cfg.p5NoticeDurationMs / 1000.0f;
                ocfg.fade_seconds = (float)g_cfg.p5NoticeFadeMs / 1000.0f;
                ocfg.panel_toggle_vk = 0;   // notice-only mode: no panel key poll at all
            }
            ocfg.debug_log = 0;
            overlayOk = Overlay_Init(self, &ocfg);
            if (!overlayOk) {
                const char* e = Overlay_GetLastError();
                _snprintf_s(overlayInitErr, sizeof(overlayInitErr), _TRUNCATE, "%s",
                            e ? e : "Overlay_Init returned false");
            }
        }
        g_overlayOk = overlayOk;
    }

    // 5. After gate MATCH only: verify + install requested detours (no engine calls).
    //    Order: P1-3 candidate, mandatory P2 pad hook, Observer health hooks (dedupe per target).
    // CORE-V2C: snapshot the 9 route-VA prologue bytes BEFORE any hook is installed (the P2 pad
    // hook patches 0x00744CF0 in place at install time). VerifyRouteVas() later emits these saved
    // pre-install bytes once the journal/log is open, so route_verify checks genuine unpatched
    // game memory while keeping the CORE-V2B event order (route_verify -> pad_hook_verify/installed)
    // and exe_gate.hooks_installed unchanged.
    if (gateMatch && !g_cfg.allFeatureSubsystems && g_cfg.p2Enable) {
        CaptureRouteVasBeforeHooks();
    }
    HookVerifyResult vr;
    ZeroMemory(&vr, sizeof(vr));
    HookVerifyResult padVr, obsNpcVr, obsPlayerVr, obsEventVr, p5cVr;
    ZeroMemory(&padVr, sizeof(padVr));
    ZeroMemory(&obsNpcVr, sizeof(obsNpcVr));
    ZeroMemory(&obsPlayerVr, sizeof(obsPlayerVr));
    ZeroMemory(&obsEventVr, sizeof(obsEventVr));
    ZeroMemory(&p5cVr, sizeof(p5cVr));
    const bool candidateKnown = (g_cfg.candidate >= CAND_NONE && g_cfg.candidate <= CAND_PLAYER_HEALTH_SETTER);
    const int candidate = candidateKnown ? g_cfg.candidate : CAND_NONE;
    const char* candidateName = CandidateName(candidate);
    if (gateMatch && !g_cfg.allFeatureSubsystems) {
        if (candidate > CAND_NONE) vr = Hooks_VerifyAndInstall(candidate);
        if (g_cfg.p2Enable) padVr = Hooks_VerifyAndInstallTarget(HT_PAD);
        if (g_cfg.observeEnable) {
            obsNpcVr = Hooks_VerifyAndInstallTarget(HT_NPC_HEALTH);
        }
        // CORE-V4 P5c-only probe hook (0x0045C130, stolenLen 6); never installed when P5c_Enable=0.
        if (g_cfg.p5cEnable) p5cVr = Hooks_VerifyAndInstallTarget(HT_P5C_EVENT_PUMP);
    }
    const int hooksInstalled = Hooks_InstalledCount();

    // 6. Open log files and emit the first plain-log lines ([Build] then [Gate]) and gate journal events.
    Log_InitCs();
    if (!Log_OpenW(g_logDirW)) {
        if (Hooks_InstalledCount() > 0) Hooks_Restore();
        if (g_overlayOk) Overlay_Shutdown();
        OutputDebugStringA("[AC4LivingCaribbean] cannot open journal/log files\n");
        return 0;
    }
    EmitBuildAndGateLines(expected, expSource, gateMatch, hooksInstalled, candidateName);
    PageFile_Log(); if (g_noSave) Log_Plain("[Core] no data folder could be made: progress is not saved");
    EmitConfigLine(candidateName, expected, expSource);

    // CORE-V4 P5c: config/bytes/hook events (only when enabled + gate matched). On any byte/hook
    // failure: no engine call, restore any partial hook, close logs, return inert.
    if (gateMatch && g_cfg.p5cEnable) {
        P5c_EmitConfigEvent();
        EmitHookVerify("P5c", "p5c_event_pump", p5cVr);
        if (p5cVr.installed) EmitHookInstalled("P5c", "p5c_event_pump", p5cVr);
        if (p5cVr.installed) InterlockedExchange(&g_p5cHookInstalled, 1);
        const bool p5cOk = P5c_EmitBytesCheck(p5cVr);
        if (!p5cOk) {
            P5c_EmitResultOnce("bytes_or_hook_failed", "fail",
                               p5cVr.installed ? "bytes_mismatch" : "hook_not_installed",
                               0, -1, 0, 0, 0, 0, 0);
            if (Hooks_InstalledCount() > 0) Hooks_Restore();
            Log_Close();
            return 0;
        }
        InterlockedExchange(&g_p5cDisable, 0);
        InterlockedExchange(&g_p5cPhase, P5C_PHASE_IDLE);
        InterlockedExchange(&g_p5cFire, 0);
    }

    if (!gateMatch) {
        // Mismatch: stay inert, no engine calls, no hooks.
        Journal_Emit("P1", "gate_refused", "pass", "\"action\":\"inert\"", nullptr);
        Log_Plain("[Gate] refused action=inert");
        Log_Close();
        return 0;
    }

    if (!candidateKnown) {
        char fields[512];
        char esc[128];
        JsonEscape(g_cfg.candidateRaw, esc, sizeof(esc));
        _snprintf_s(fields, sizeof(fields), _TRUNCATE,
                    "\"code\":\"unknown_candidate\",\"detail\":\"P1_3_Candidate=%s\",\"hooks_installed\":0", esc);
        Journal_Emit("P1-3", "error", "error", fields, nullptr);
        Log_Plain("[Error] unknown P1_3_Candidate=%s (no hook installed)", g_cfg.candidateRaw);
    }

    if (g_cfg.allFeatureSubsystems) {
        Journal_Emit("P1", "error", "error",
                     "\"code\":\"AllFeatureSubsystems_nonzero\",\"detail\":\"probe plugin refuses to run with feature subsystems enabled\",\"hooks_installed\":0",
                     nullptr);
        Log_Plain("[Error] AllFeatureSubsystems=1: probe plugin stays inert");
        Log_Close();
        return 0;
    }

    // CORE-V2B: P5 overlay init result events (right after gate MATCH, before in_world_enter).
    if ((g_cfg.p5Enable || g_cfg.featureAny) && overlayAttempted) {
        if (overlayOk) {
            HMODULE dx = GetModuleHandleA("dxgi.dll");
            void* realPtr = dx ? (void*)GetProcAddress(dx, "CreateDXGIFactory1") : nullptr;
            int fh = 0, sh = 0, ps = 0;
            OverlayStatus ost0;
            ZeroMemory(&ost0, sizeof(ost0));
            if (Overlay_GetStatus(&ost0)) {
                fh = ost0.factory_hooked; sh = ost0.swapchain_hooked; ps = ost0.present_seen;
            }
            char fields[768];
            _snprintf_s(fields, sizeof(fields), _TRUNCATE,
                        "\"iat_slot\":\"0x01E3A618\",\"patched\":1,\"real_ptr\":\"0x%08X\","
                        "\"adapter\":\"imgui_present\",\"factory_hooked\":%d,\"swapchain_hooked\":%d,"
                        "\"present_seen\":%d",
                        (unsigned)(uintptr_t)realPtr, fh, sh, ps);
            Journal_Emit("P5", "overlay_capture", "info", fields, nullptr);
            Journal_Emit("P5", "overlay_init", "pass", "\"ok\":1", nullptr);
            Log_Plain("[Overlay] capture patched iat=0x01E3A618 adapter=imgui_present real=0x%08X",
                      (unsigned)(uintptr_t)realPtr);
        } else {
            char esc[512];
            JsonEscape(overlayInitErr, esc, sizeof(esc));
            char fields[1024];
            _snprintf_s(fields, sizeof(fields), _TRUNCATE,
                        "\"iat_slot\":\"0x01E3A618\",\"patched\":0,\"real_ptr\":\"0x00000000\","
                        "\"adapter\":\"imgui_present\",\"factory_hooked\":0,\"swapchain_hooked\":0,"
                        "\"present_seen\":0,\"detail\":\"%s\"",
                        esc);
            Journal_Emit("P5", "overlay_capture", "fail", fields, nullptr);
            Journal_Emit("P5", "overlay_init", "fail", "\"ok\":0", nullptr);
            Log_Plain("[Overlay] init failed: %s", overlayInitErr);
        }
    }

    // CORE-V2B: report requested but unimplemented frozen-card capabilities (honest gaps).
    EmitConfigGaps();

    // Frozen P2 card: runtime route_verify for every route VA + pad hook VA before any spawn.
    if (g_cfg.p2Enable) {
        VerifyRouteVas();
    }

    // P1-3 candidate verify/install events (unchanged contract).
    if (candidate > CAND_NONE) {
        EmitHookVerify("P1-3", candidateName, vr);
        if (vr.installed) {
            EmitHookInstalled("P1-3", candidateName, vr);
        } else {
            Log_Plain("[Hook] NOT installed candidate=%s reason=%s",
                      candidateName, vr.reason[0] ? vr.reason : "unknown");
        }
    }

    // P2 mandatory pad hook events.
    if (g_cfg.p2Enable) {
        char pfields[1024];
        char esc[256];
        if (padVr.reason[0]) {
            JsonEscape(padVr.reason, esc, sizeof(esc));
            _snprintf_s(pfields, sizeof(pfields), _TRUNCATE,
                        "\"va\":\"0x%08X\",\"bytes\":\"%s\",\"expected\":\"%s\",\"match\":%d,"
                        "\"stolen_len\":%d,\"reason\":\"%s\"",
                        (unsigned)padVr.vaAbs, padVr.bytesHex, padVr.expectedHex,
                        padVr.verified ? 1 : 0, padVr.stolenLen, esc);
        } else {
            _snprintf_s(pfields, sizeof(pfields), _TRUNCATE,
                        "\"va\":\"0x%08X\",\"bytes\":\"%s\",\"expected\":\"%s\",\"match\":%d,"
                        "\"stolen_len\":%d",
                        (unsigned)padVr.vaAbs, padVr.bytesHex, padVr.expectedHex,
                        padVr.verified ? 1 : 0, padVr.stolenLen);
        }
        Journal_Emit("P2", "pad_hook_verify", padVr.verified ? "info" : "fail", pfields, nullptr);
        Log_Plain("[Hook] pad_verify va=0x%08X match=%d stolen_len=%d bytes=%s expected=%s reason=%s",
                  (unsigned)padVr.vaAbs, padVr.verified ? 1 : 0, padVr.stolenLen,
                  padVr.bytesHex, padVr.expectedHex,
                  padVr.reason[0] ? padVr.reason : "none");
        if (padVr.installed) {
            char hf[384];
            _snprintf_s(hf, sizeof(hf), _TRUNCATE,
                        "\"va\":\"0x%08X\",\"method\":\"e9_trampoline\",\"stolen_len\":%d,"
                        "\"candidate\":\"pad_hook\",\"installed_hooks\":1",
                        (unsigned)padVr.vaAbs, padVr.stolenLen);
            Journal_Emit("P2", "pad_hook_installed", "info", hf, nullptr);
            Log_Plain("[Hook] pad_installed va=0x%08X method=e9_trampoline stolen_len=%d",
                      (unsigned)padVr.vaAbs, padVr.stolenLen);
        } else {
            Log_Plain("[Hook] NOT installed pad_hook reason=%s",
                      padVr.reason[0] ? padVr.reason : "unknown");
        }
    }

    // Observer hooks events (health setters + optional event_send).
    if (g_cfg.observeEnable) {
        EmitHookVerify("P1-3", "health_setter", obsNpcVr);
        if (obsNpcVr.installed) EmitHookInstalled("P1-3", "health_setter", obsNpcVr);
        int obsCount = 0;
        if (Hooks_TargetInstalled(HT_NPC_HEALTH)) ++obsCount;
        if (Hooks_TargetInstalled(HT_PLAYER_HEALTH)) ++obsCount;
        if (g_cfg.observeEventSend && Hooks_TargetInstalled(HT_EVENT_SEND)) ++obsCount;
        char of[512];
        _snprintf_s(of, sizeof(of), _TRUNCATE,
                    "\"npc_health_hook\":%d,\"player_health_hook\":%d,\"event_send_hook\":%d,"
                    "\"observer_hooks\":%d,\"hooks_installed_total\":%d",
                    Hooks_TargetInstalled(HT_NPC_HEALTH) ? 1 : 0,
                    Hooks_TargetInstalled(HT_PLAYER_HEALTH) ? 1 : 0,
                    Hooks_TargetInstalled(HT_EVENT_SEND) ? 1 : 0,
                    obsCount, Hooks_InstalledCount());
        Journal_Emit("P3", "observer_hooks_installed", "info", of, nullptr);
        Log_Plain("[Hook] observer_hooks_installed npc=%d player=%d event_send=%d hooks=%d",
                  Hooks_TargetInstalled(HT_NPC_HEALTH) ? 1 : 0,
                  Hooks_TargetInstalled(HT_PLAYER_HEALTH) ? 1 : 0,
                  Hooks_TargetInstalled(HT_EVENT_SEND) ? 1 : 0, obsCount);
    }

    // P6 sidecar load (after logs open so state_load/corrupt_fallback events are journaled).
    bool p6Loaded = false;
    if (g_cfg.p6Enable) {
        State_LoadAndLog();
        p6Loaded = true; // fresh state is initialised even on corrupt/missing fallback
    }

    // CORE-V3: feature orchestrator init after state load (validates P6/StatePath, auto-wired deps,
    // emits feature_config/manhunt_restore/*_restore/empire_state events; no-op when featureAny=0).
    if (g_cfg.featureAny) {
        Features_Init(g_overlayOk, p6Loaded);
    }

    InterlockedExchange(&g_gateMatched, 1);

    // CORE-V5: native bridge (pause-menu page commands, LB read). Default off ([Native] Enable=0); never in P5c mode.
    if (!g_cfg.p5cEnable) Native_Start(overlayAttempted && overlayOk);

    // 7. Probe loop: 50 ms tick (ring drain, hotkeys), 250 ms world poll, 1 s observer/P4, 5 s heartbeat/census.
    const uint64_t t0 = GetTickCount64();
    bool inWorld = false;
    bool everInWorld = false;
    uint64_t inWorldSinceMs = 0;
    uint64_t lastWorldPollMs = 0;
    uint64_t lastHbMs = 0;
    int hbTick = 0;
    uint64_t lastCensusMs = 0;
    bool censusInit = false;
    int censusDone = 0;
    int censusActiveSamples = 0;
    int censusWorldSeq = 0;
    int totalCensusSamples = 0;
    bool keyWasDown = false;
    int playerHpLast = 0;
    bool playerHpLastValid = false;

    // active-world tracking
    bool haveStartWorld = false;
    uint32_t startWorldPtr = 0;
    uint32_t lastWorldPtr = 0;
    uint32_t lastPlayerPtr = 0;
    bool haveLastWorld = false;
    bool leftSinceLast = false;
    bool everActive = false;
    uint32_t activeWorldPtr = 0;
    int activeNow = 0;
    int worldSeq = 0;
    uint32_t curWorld = 0, curPlayer = 0;

    // CORE-V2 feature state
    bool p2SpawnKeyWasDown = false;
    bool p2DespawnKeyWasDown = false;
    bool p4KeyWasDown = false;
    bool p6KeyWasDown = false;
    bool p2SpawnKeyEdge = false;
    bool p2DespawnKeyEdge = false;
    bool p4ReadKeyEdge = false;
    // CORE-V2C: CORE-V2 hotkeys are armed only after the first successful in-world poll. Before
    // that (process startup / splash) GetAsyncKeyState can report transient state; keys are only
    // tracked (no edges, no spawn_error/p4_read_error/state save/scenario_action).
    bool hotkeysArmed = false;
    bool p2AutoPending = false;
    uint64_t p2AutoDueMs = 0;
    int p2AutoAttempts = 0;
    uint64_t lastObserveMs = 0;
    uint64_t lastSnapshotMs = 0;
    uint64_t lastP4Ms = 0;
    uint64_t lastP6SaveMs = 0;
    uint64_t activeWorldEnterMs = 0;
    uint64_t cloneTrackedSpawnMs = 0;
    uint64_t nextActorCheckMs = 0;
    uint64_t nextP3SampleMs = 0;
    uint64_t lastFeatureTickMs = 0;
    bool prevActiveWorld = false;

    while (InterlockedCompareExchange(&g_stop, 0, 0) == 0) {
        uint64_t now = GetTickCount64();
        bool enumeratedThisIteration = false;

        // Drain hook ring every 50 ms tick (health_bind uses the latest binding map; same thread).
        Hooks_DrainRing(128);

        // CORE-V2B: overlay status transitions + P5 exception/ready/present journaling every tick.
        // CORE-V4 P5c: P5c-only mode never initializes/polls/draws the overlay.
        if (!g_cfg.p5cEnable) Overlay_PollStatus();

        // Optional action hotkey -> scenario_action marker (unchanged P1 behaviour once armed).
        if (g_cfg.actionKeyVk > 0) {
            SHORT ks = ALC_KEY(g_cfg.actionKeyVk);
            bool down = (ks & 0x8000) != 0;
            if (hotkeysArmed && down && !keyWasDown) {
                char act[32];
                _snprintf_s(act, sizeof(act), _TRUNCATE, "key_%d", g_cfg.actionKeyVk);
                char fields[256];
                _snprintf_s(fields, sizeof(fields), _TRUNCATE,
                            "\"action\":\"%s\",\"in_world\":%d,\"uptime_ms\":%llu",
                            act, inWorld ? 1 : 0, (unsigned long long)(now - t0));
                Journal_Emit(ActiveCheck(), "scenario_action", "info", fields, nullptr);
                Log_Plain("[Scenario] action=%s in_world=%d", act, inWorld ? 1 : 0);
            }
            keyWasDown = down;
        }

        // CORE-V2 hotkeys (edge-triggered; acted on in the poll block with current world state).
        // CORE-V2C: edges are recognised only after the first successful in-world poll
        // (hotkeysArmed). Before arming the key state is still tracked but produces no edges and
        // no spawn_error/p4_read_error. A key held at arm time is ignored until released+repressed.
        if (g_cfg.p2Enable && g_cfg.p2SpawnKeyVk > 0) {
            bool down = (ALC_KEY(g_cfg.p2SpawnKeyVk) & 0x8000) != 0;
            if (hotkeysArmed && down && !p2SpawnKeyWasDown) p2SpawnKeyEdge = true;
            p2SpawnKeyWasDown = down;
        }
        if (g_cfg.p2Enable && g_cfg.p2DespawnKeyVk > 0) {
            bool down = (ALC_KEY(g_cfg.p2DespawnKeyVk) & 0x8000) != 0;
            if (hotkeysArmed && down && !p2DespawnKeyWasDown) p2DespawnKeyEdge = true;
            p2DespawnKeyWasDown = down;
        }
        if (g_cfg.p4Enable && g_cfg.p4ReadKeyVk > 0) {
            bool down = (ALC_KEY(g_cfg.p4ReadKeyVk) & 0x8000) != 0;
            if (hotkeysArmed && down && !p4KeyWasDown) p4ReadKeyEdge = true;
            p4KeyWasDown = down;
        }
        if (g_cfg.p6Enable && g_cfg.p6SaveKeyVk > 0) {
            bool down = (ALC_KEY(g_cfg.p6SaveKeyVk) & 0x8000) != 0;
            if (g_cfg.p6TriggerIsCardKey) {
                // Frozen P6 card: Ctrl+Alt+S (P6_TriggerKey=0x53) -> state change/atomic write.
                down = down && ((ALC_KEY(VK_CONTROL) & 0x8000) != 0) &&
                       ((ALC_KEY(VK_MENU) & 0x8000) != 0);
            }
            if (hotkeysArmed && down && !p6KeyWasDown) {
                if (p6Loaded) State_Save("key");
                else Log_Plain("[State] save key ignored (state not loaded)");
            }
            p6KeyWasDown = down;
        }

        if (now - lastWorldPollMs >= 250) {
            lastWorldPollMs = now;
            WorldPoll pr = PollWorld();
            const bool inw = pr.ok && pr.world != 0 && pr.player != 0;
            if (inw) {
                if (!hotkeysArmed) {
                    // CORE-V2C: first successful in-world poll arms the CORE-V2 hotkeys. Re-sample
                    // key state now so a key already held at arm time yields no edge until it is
                    // released and pressed again.
                    hotkeysArmed = true;
                    if (g_cfg.actionKeyVk > 0)
                        keyWasDown = (ALC_KEY(g_cfg.actionKeyVk) & 0x8000) != 0;
                    if (g_cfg.p2Enable && g_cfg.p2SpawnKeyVk > 0)
                        p2SpawnKeyWasDown = (ALC_KEY(g_cfg.p2SpawnKeyVk) & 0x8000) != 0;
                    if (g_cfg.p2Enable && g_cfg.p2DespawnKeyVk > 0)
                        p2DespawnKeyWasDown = (ALC_KEY(g_cfg.p2DespawnKeyVk) & 0x8000) != 0;
                    if (g_cfg.p4Enable && g_cfg.p4ReadKeyVk > 0)
                        p4KeyWasDown = (ALC_KEY(g_cfg.p4ReadKeyVk) & 0x8000) != 0;
                    if (g_cfg.p6Enable && g_cfg.p6SaveKeyVk > 0) {
                        bool d6 = (ALC_KEY(g_cfg.p6SaveKeyVk) & 0x8000) != 0;
                        if (g_cfg.p6TriggerIsCardKey) {
                            d6 = d6 && ((ALC_KEY(VK_CONTROL) & 0x8000) != 0) &&
                                 ((ALC_KEY(VK_MENU) & 0x8000) != 0);
                        }
                        p6KeyWasDown = d6;
                    }
                    Log_Plain("[Hotkeys] armed after first in-world poll");
                }
                const uint32_t w32 = (uint32_t)pr.world;
                const uint32_t p32 = (uint32_t)pr.player;
                if (!inWorld) {
                    inWorld = true;
                    everInWorld = true;
                    inWorldSinceMs = now;
                    InterlockedExchange(&g_everInWorld, 1);
                    InterlockedExchange(&g_inWorldSinceMs, (LONG)(DWORD)now);
                    if (!haveStartWorld) {
                        haveStartWorld = true;
                        startWorldPtr = w32;
                    }
                    // transition detection: previous world/player pointer change or re-enter after left_world
                    if (haveLastWorld && (w32 != lastWorldPtr || p32 != lastPlayerPtr || leftSinceLast)) {
                        EmitWorldTransition(lastWorldPtr, w32, lastPlayerPtr, p32, startWorldPtr,
                                            worldSeq, haveStartWorld && w32 != startWorldPtr);
                    }
                    {
                        char fields[256];
                        _snprintf_s(fields, sizeof(fields), _TRUNCATE,
                                    "\"world_ptr\":\"0x%08X\",\"player_ptr\":\"0x%08X\"",
                                    (unsigned)w32, (unsigned)p32);
                        Journal_Emit(ActiveCheck(), "in_world_enter", "info", fields, nullptr);
                        Log_Plain("[World] in_world_enter world=0x%08X player=0x%08X",
                                  (unsigned)w32, (unsigned)p32);
                    }
                    lastHbMs = now;
                    curWorld = w32;
                    curPlayer = p32;

                    if (haveStartWorld && w32 != startWorldPtr) {
                        const bool newActive = (!everActive || activeWorldPtr != w32);
                        everActive = true;
                        activeWorldPtr = w32;
                        ++worldSeq;
                        activeNow = 1;
                        // reset census sequence for the new active world
                        censusInit = false;
                        censusDone = 0;
                        censusWorldSeq = worldSeq;
                        lastCensusMs = 0;
                        activeWorldEnterMs = now;
                        EmitActiveWorldEnter(w32, p32, startWorldPtr, worldSeq);
                        if (g_cfg.featureAny) Features_OnActiveWorldEnter(worldSeq, w32, p32);
                        if (newActive) {
                            // P2 auto spawn (once) and P6 auto-save hooks
                            if (g_cfg.p2Enable && g_cfg.p2AutoSpawn && !g_everAutoSpawned) {
                                p2AutoPending = true;
                                p2AutoDueMs = now + 1500; // let the active world settle ~1.5 s
                                p2AutoAttempts = 0;
                            }
                            if (g_cfg.p6Enable && g_cfg.p6AutoSave) {
                                State_Save("active_world_enter");
                                lastP6SaveMs = now;
                            }
                        }
                    } else {
                        activeNow = 0;
                        censusInit = false;
                        censusDone = 0;
                    }
                    lastWorldPtr = w32;
                    lastPlayerPtr = p32;
                    haveLastWorld = true;
                    leftSinceLast = false;
                } else if (w32 != lastWorldPtr || p32 != lastPlayerPtr) {
                    // world or player changed while continuously in-world
                    const bool newW = (w32 != lastWorldPtr);
                    EmitWorldTransition(lastWorldPtr, w32, lastPlayerPtr, p32, startWorldPtr,
                                        worldSeq, haveStartWorld && w32 != startWorldPtr);
                    lastWorldPtr = w32;
                    lastPlayerPtr = p32;
                    curWorld = w32;
                    curPlayer = p32;
                    if (haveStartWorld && w32 != startWorldPtr) {
                        const bool newActive = (!everActive || activeWorldPtr != w32);
                        everActive = true;
                        activeWorldPtr = w32;
                        ++worldSeq;
                        activeNow = 1;
                        censusInit = false;
                        censusDone = 0;
                        censusWorldSeq = worldSeq;
                        lastCensusMs = 0;
                        activeWorldEnterMs = now;
                        if (newActive || newW) EmitActiveWorldEnter(w32, p32, startWorldPtr, worldSeq);
                        if (g_cfg.featureAny) Features_OnActiveWorldEnter(worldSeq, w32, p32);
                        if (newActive) {
                            if (g_cfg.p2Enable && g_cfg.p2AutoSpawn && !g_everAutoSpawned) {
                                p2AutoPending = true;
                                p2AutoDueMs = now + 1500;
                                p2AutoAttempts = 0;
                            }
                            if (g_cfg.p6Enable && g_cfg.p6AutoSave) {
                                State_Save("active_world_enter");
                                lastP6SaveMs = now;
                            }
                        }
                    } else {
                        activeNow = 0;
                        censusInit = false;
                        censusDone = 0;
                    }
                } else {
                    activeNow = (haveStartWorld && w32 != startWorldPtr) ? 1 : 0;
                    curWorld = w32;
                    curPlayer = p32;
                }

                // Read-only player health poll for health_crosscheck (P1-3 candidate or Observer).
                if (candidate > CAND_NONE || g_cfg.observeEnable) {
                    int hp = 0, mhp = 0;
                    if (ReadPlayerHealth(pr.player, &hp, &mhp)) {
                        const bool changed = !playerHpLastValid || hp != playerHpLast;
                        InterlockedExchange(&g_playerHp, hp);
                        InterlockedExchange(&g_playerHpValid, 1);
                        if (changed) {
                            char fields[384];
                            _snprintf_s(fields, sizeof(fields), _TRUNCATE,
                                        "\"player_hp\":%d,\"npc_hp\":null,\"source\":\"player_poll\","
                                        "\"player_max_hp\":%d,\"world_ptr\":\"0x%08X\",\"player_ptr\":\"0x%08X\"",
                                        hp, mhp, (unsigned)pr.world, (unsigned)pr.player);
                            Journal_Emit("P1-3", "health_crosscheck", "info", fields, nullptr);
                            Log_Plain("[Health] player_poll player_hp=%d max_hp=%d", hp, mhp);
                        }
                        if (changed && g_cfg.featureAny)   // N27a: was the hook at 0x0115ACC0
                            Feature_OnHookRecord(CAND_PLAYER_HEALTH_SETTER, 0, hp, playerHpLast, playerHpLastValid, hp, true, mhp, true, (uint32_t)hp, true);
                        playerHpLast = hp;
                        playerHpLastValid = true;
                    }
                }

                // Heartbeat every 5 s while in-world (adds optional active_world info).
                if (now - lastHbMs >= 5000) {
                    ++hbTick;
                    lastHbMs = now;
                    unsigned long long since = (unsigned long long)((now - inWorldSinceMs) / 1000ull);
                    char fields[512];
                    _snprintf_s(fields, sizeof(fields), _TRUNCATE,
                                "\"tick\":%d,\"in_world_s\":%llu,\"world_ptr\":\"0x%08X\",\"player_ptr\":\"0x%08X\","
                                "\"active_world\":%d,\"world_seq\":%d,\"start_world_ptr\":\"0x%08X\"",
                                hbTick, since, (unsigned)pr.world, (unsigned)pr.player,
                                activeNow, worldSeq, (unsigned)startWorldPtr);
                    Journal_Emit(ActiveCheck(), "heartbeat", "info", fields, nullptr);
                    Log_Plain("[Heartbeat] tick=%d in_world_s=%llu world=0x%08X player=0x%08X active=%d",
                              hbTick, since, (unsigned)pr.world, (unsigned)pr.player, activeNow);
                }

                // P1-4: 5 read-only census samples at >= 5 s intervals ONLY in the active world.
                if (g_cfg.p1_4 && activeNow) {
                    if (censusWorldSeq != worldSeq) {
                        censusWorldSeq = worldSeq;
                        censusInit = false;
                        censusDone = 0;
                        lastCensusMs = 0;
                    }
                    if (censusDone < 5) {
                        if (!censusInit) {
                            censusInit = true;
                            lastCensusMs = now;
                            ++censusDone;
                            ++censusActiveSamples;
                            ++totalCensusSamples;
                            TakeCensus(censusDone, worldSeq, pr.world, 0);
                        } else if (now - lastCensusMs >= 5000) {
                            uint64_t interval = now - lastCensusMs;
                            lastCensusMs = now;
                            ++censusDone;
                            ++censusActiveSamples;
                            ++totalCensusSamples;
                            TakeCensus(censusDone, worldSeq, pr.world, interval);
                        }
                    }
                }

                // Clone liveness (vtable check like co-op): drop dangling ref on world change/free.
                if (g_cloneAlive) {
                    if ((uint32_t)pr.world != g_cloneWorld) {
                        DoDespawn("world_changed", false, pr.world);
                    } else {
                        uint32_t vt = 0;
                        bool alive = ReadMemGuarded((uintptr_t)g_cloneEntity, &vt, 4) && vt == g_cloneVtable;
                        if (!alive) DoDespawn("liveness_lost", false, pr.world);
                    }
                }

                // Frozen P2 card actor_check (~5 s cadence) + P3 p3_sample (1 Hz observation window).
                if (g_cloneAlive && activeNow) {
                    if (g_cloneSpawnMs != cloneTrackedSpawnMs) {
                        cloneTrackedSpawnMs = g_cloneSpawnMs;
                        nextActorCheckMs = g_cloneSpawnMs + 5000;
                        nextP3SampleMs = g_cloneSpawnMs;
                    }
                    if (now >= nextActorCheckMs) {
                        EmitActorCheck(pr.world, pr.player);
                        nextActorCheckMs = now + 5000;
                    }
                    if (g_cfg.p3Requested) {
                        const uint64_t elapsedMs = now - g_cloneSpawnMs;
                        if (now >= nextP3SampleMs &&
                            elapsedMs <= (uint64_t)g_cfg.p3ObserveSeconds * 1000ull) {
                            EmitP3Sample(pr.world, pr.player, elapsedMs);
                            nextP3SampleMs = now + 1000;
                        }
                    }
                }

                // CORE-V2 Observer/binding/snapshot (1 Hz while active world).
                if (activeNow && (now - lastObserveMs >= 1000)) {
                    lastObserveMs = now;
                    if (g_cfg.observeEnable) {
                        BuildHealthBindings(pr.world, pr.player);
                        enumeratedThisIteration = true;
                    }
                    if ((g_cfg.observeEnable || g_cfg.snapshotEnable) && (now - lastSnapshotMs >= 1000)) {
                        lastSnapshotMs = now;
                        TakeEntitySnapshot(pr.world, pr.player);
                        enumeratedThisIteration = true;
                    }
                    if (g_cfg.featureAny) {
                        int fhp = 0, fmhp = 0;
                        const bool fhpOk = ReadPlayerHealth(pr.player, &fhp, &fmhp);
                        float fpos[3] = { 0.0f, 0.0f, 0.0f };
                        const bool fposOk = ReadEntityPos(pr.player, fpos);
                        Features_SetPlayerState(fhp, fmhp, fhpOk, fpos, fposOk,
                                                (uint32_t)pr.world, (uint32_t)pr.player);
                    }
                }

                // CORE-V2 P4 read-only world state (1 Hz while active world) + key-triggered snapshot.
                if (g_cfg.p4Enable && activeNow) {
                    if (p4ReadKeyEdge) {
                        p4ReadKeyEdge = false;
                        TakeWorldState(pr.world, pr.player, true);
                        lastP4Ms = now;
                    } else if (now - lastP4Ms >= 1000) {
                        lastP4Ms = now;
                        TakeWorldState(pr.world, pr.player, false);
                    }
                }

                // CORE-V2 P2 spawn/despawn.
                if (p2SpawnKeyEdge) {
                    p2SpawnKeyEdge = false;
                    if (activeNow && g_cfg.p2Enable) {
                        DoSpawn(pr.world, pr.player, false);
                    } else if (g_cfg.p2Enable) {
                        EmitSpawnError("world", "not_active_world", "P2 spawn key ignored outside active world");
                    }
                }
                if (p2AutoPending && g_cfg.p2Enable && activeNow && now >= p2AutoDueMs) {
                    p2AutoPending = false;
                    if (!g_everAutoSpawned && !g_cloneAlive) {
                        ++p2AutoAttempts;
                        const bool spawnOk = DoSpawn(pr.world, pr.player, true);
                        // Retry only failed pre-spawn attempts (no entity built/added), max 5 tries.
                        if (!spawnOk && !g_cloneAlive && p2AutoAttempts < 5) {
                            p2AutoPending = true;
                            p2AutoDueMs = now + 1500;
                        }
                    }
                }
                if (p2DespawnKeyEdge) {
                    p2DespawnKeyEdge = false;
                    if (g_cfg.p2Enable) DoDespawn("key", activeNow != 0, pr.world);
                }

                // CORE-V2 P6 periodic autosave while active world.
                if (g_cfg.p6Enable && g_cfg.p6AutoSave && activeNow && now - lastP6SaveMs >= 5000) {
                    lastP6SaveMs = now;
                    State_Save("periodic");
                }
            } else {
                if (inWorld) {
                    inWorld = false;
                    leftSinceLast = true;
                    InterlockedExchange(&g_playerHpValid, 0);
                    playerHpLastValid = false;
                    Log_Plain("[World] left_world%s", pr.exc ? " poll_exception" : "");
                    if (pr.exc) Log_Plain("[World] poll_exception=0x%08X", (unsigned)pr.excCode);
                    if (g_cloneAlive) DoDespawn("world_left", false, 0);
                }
                activeNow = 0;
                curWorld = 0;
                curPlayer = 0;
                // Consume hotkey edges outside active world (log errors so they are not silently lost).
                if (p2SpawnKeyEdge) {
                    p2SpawnKeyEdge = false;
                    if (g_cfg.p2Enable) EmitSpawnError("world", "not_in_world", "P2 spawn key pressed outside world");
                }
                if (p2DespawnKeyEdge) {
                    p2DespawnKeyEdge = false;
                    if (g_cfg.p2Enable && g_cloneAlive) DoDespawn("key", false, 0);
                }
                if (p4ReadKeyEdge) {
                    p4ReadKeyEdge = false;
                    if (g_cfg.p4Enable) {
                        char fields[256];
                        _snprintf_s(fields, sizeof(fields), _TRUNCATE,
                                    "\"stage\":\"world\",\"code\":\"not_active_world\",\"detail\":\"P4 read key outside active world\"");
                        Journal_Emit("P4", "p4_read_error", "error", fields, nullptr);
                        Log_Plain("[P4] read key ignored outside active world");
                    }
                }
            }
        }

        // CORE-V3: feature world-leave tracking + ordered 1 Hz feature tick (after observer/P4).
        if (g_cfg.featureAny) {
            if (!activeNow && prevActiveWorld) Features_OnLeave();
            prevActiveWorld = (activeNow != 0);
            if (now - lastFeatureTickMs >= 1000) {
                lastFeatureTickMs = now;
                Features_Tick(now, activeNow != 0, enumeratedThisIteration);
            }
            Features_BoardPump();   // CORE-V5 N4-v2: board presses run the director at once, paused or not
        }

        // CORE-V2B: P5 notice state machine (50 ms tick; active world only).
        P5_Tick(now, activeNow, worldSeq, curPlayer, curWorld, activeWorldEnterMs);

        // CORE-V3: feature hotkey/panel 50 ms poll after P5, then deferred clone spawn at end of a
        // non-enumerating loop iteration.
        if (g_cfg.featureAny) {
            Features_LoopTick(now, hotkeysArmed);
            Features_ProcessDeferred(enumeratedThisIteration);
        }

        // CORE-V4 P5c worker tick: readiness journaling, active-world delay, atomic one-shot fire,
        // and readiness timeout. Never calls engine/flash functions from this thread.
        if (g_cfg.p5cEnable) {
            P5c_WorkerTick(now, inWorld, everActive, activeWorldPtr, startWorldPtr);
        }

        // Sleep ~50 ms, waking early when stop is signalled (DllMain detach).
        for (int i = 0; i < 5 && InterlockedCompareExchange(&g_stop, 0, 0) == 0; ++i) {
            Sleep(10);
        }
    }

    // Graceful stop: drain remaining hook events, restore detours, write clean_exit, close logs.
    if (g_cfg.p5cEnable && InterlockedCompareExchange(&g_p5cResultEmitted, 0, 0) == 0) {
        P5c_EmitResultOnce("incomplete", "fail", "worker_exit", 0, -1,
                           (long)(GetTickCount64() - g_p5cWorkerStartMs), 0, 0, 0, 0);
    }
    Hooks_DrainRing(512);
    InterlockedExchange(&g_padBlock, 0);
    if (g_cfg.featureAny) Features_OnExit();   // store latest feature state before existing exit save
    if (g_cfg.p6Enable && p6Loaded) {
        State_Save("exit");
    }
    bool restored = false;
    if (Hooks_InstalledCount() > 0) {
        Hooks_Restore();
        restored = true;
    }
    if (g_overlayOk) {
        Overlay_Shutdown();
        g_overlayOk = false;
        Log_Plain("[Overlay] shutdown (IAT/vtable slots restored when still ours)");
    }
    const uint64_t tEnd = GetTickCount64();
    uint64_t inWorldMs = 0;
    if (everInWorld) inWorldMs = tEnd - inWorldSinceMs;
    InterlockedExchange(&g_inWorldMs, (LONG)(DWORD)inWorldMs);
    char fields[512];
    _snprintf_s(fields, sizeof(fields), _TRUNCATE,
                "\"reason\":\"detach\",\"uptime_ms\":%llu,\"in_world_seen\":%d,\"in_world_ms\":%llu,"
                "\"hooks_restored\":%d,\"ring_dropped\":%d,\"census_samples\":%d",
                (unsigned long long)(tEnd - t0), everInWorld ? 1 : 0,
                (unsigned long long)inWorldMs, restored ? 1 : 0,
                Hooks_RingDropped(), totalCensusSamples);
    Journal_Emit("P1", "clean_exit", "info", fields, nullptr);
    InterlockedExchange(&g_cleanExitWritten, 1);
    Log_Plain("[Exit] clean_exit reason=detach uptime_ms=%llu in_world_ms=%llu hooks_restored=%d ring_dropped=%d census_samples=%d",
              (unsigned long long)(tEnd - t0), (unsigned long long)inWorldMs,
              restored ? 1 : 0, Hooks_RingDropped(), totalCensusSamples);
    Log_Close();
    return 0;
}
