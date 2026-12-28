// AC4LivingCaribbean - Phase-1/2 core probe plugin shared declarations.
// Probe-only: no gameplay features. See work\phase1\plugin\IMPLEMENTATION-NOTES.md (P1 v1 contract)
// and work\phase2\core\CORE-V2-NOTES.md (CORE-V2 additions: P1-4 fix, P2 clone spawn + pad hook,
// Observer hooks/binding/snapshot, P4 read, P6 sidecar).
#pragma once

#include <windows.h>
#include <stdint.h>
#include <stddef.h>

#include "state_features.h"

// N29q: a lock taken this way is given back also when a fault unwinds the function (needs /EHa, which the project has)
struct SharedLock { SRWLOCK* l; explicit SharedLock(SRWLOCK* p) : l(p) { AcquireSRWLockShared(l); } ~SharedLock() { ReleaseSRWLockShared(l); } SharedLock(const SharedLock&) = delete; SharedLock& operator=(const SharedLock&) = delete; };
struct WriteLock { SRWLOCK* l; explicit WriteLock(SRWLOCK* p) : l(p) { AcquireSRWLockExclusive(l); } ~WriteLock() { ReleaseSRWLockExclusive(l); } WriteLock(const WriteLock&) = delete; WriteLock& operator=(const WriteLock&) = delete; };

#define ALC_KEY(vk) ((void)(vk), (SHORT)0)   // N27a: the release polls no keyboard keys
#define ACLC_MODULE_NAME   "AC4LivingCaribbean"
#define ACLC_CARD_NAME     "P1"
#define ACLC_EXE_BASENAME  L"AC4BFSP.exe"
#define ACLC_KNOWN_EXE_SHA256 \
    "bc11ad7924e1eca7363ee86aa3332c05386d0a05896c0b7370131daee9ab5150"
#define ACLC_ZERO_SHA256 \
    "0000000000000000000000000000000000000000000000000000000000000000"
// All static engine VAs in this project assume the non-ASLR image base 0x00400000.
#define ACLC_EXE_STATIC_BASE 0x00400000u

enum CandidateId {
    CAND_NONE = 0,
    CAND_EVENT_SEND = 1,          // 0x00A014A0
    CAND_DAMAGE_REACTION = 2,     // 0x0173E190
    CAND_HEALTH_SETTER = 3,       // 0x019FB4C0
    CAND_PLAYER_HEALTH_SETTER = 4 // 0x0115ACC0
};

// Detour targets (one detour per target ever; P1-3 candidate, pad hook and Observer hooks share
// the same verified-prologue / E9 trampoline machinery).
enum HookTarget {
    HT_NONE = 0,
    HT_EVENT_SEND = 1,            // 0x00A014A0
    HT_DAMAGE_REACTION = 2,       // 0x0173E190
    HT_NPC_HEALTH = 3,            // 0x019FB4C0
    HT_PLAYER_HEALTH = 4,         // 0x0115ACC0
    HT_PAD = 5,                   // 0x00744CF0 (PlayerPadManager::GetUnusedPadID)
    HT_P5C_EVENT_PUMP = 6         // 0x0045C130 (Engine::StepDispatchEvents thunk; P5c probe only)
};

struct Config {
    bool ok;
    char card[32];
    char expectedExeSha[65];   // [Core] ExpectedExeSha256 (validated 64 hex, else empty)
    char overrideSha[65];      // [Core] ExpectedExeSha256Override (validated 64 hex)
    bool hasOverride;
    bool gateTestMismatch;     // GateTestMismatch || P1_2_GateMismatch
    bool p1_1;                 // P1_1_Enable
    bool p1_4;                 // P1_4_Enable
    bool allFeatureSubsystems; // AllFeatureSubsystems (must be 0)
    int actionKeyVk;           // optional ActionKeyVK (0 = disabled)
    int candidate;             // CandidateId
    char candidateRaw[64];

    // ---- CORE-V2 keys (all default off / safe) --------------------------------------------
    bool p2Enable;             // P2_Enable
    bool p2AutoSpawn;          // P2_AutoSpawn
    int p2SpawnKeyVk;          // P2_SpawnKeyVK (0 = off)
    int p2DespawnKeyVk;        // P2_DespawnKeyVK (0 = off)
    float p2OffsetX;           // P2_OffsetX (default 2.0)
    float p2OffsetY;           // P2_OffsetY (default 0.0)
    float p2OffsetZ;           // P2_OffsetZ (default 0.0)

    bool observeEnable;        // Observe_Enable (health setters)
    bool observeEventSend;     // Observe_EventSend (optional event_send in addition)
    bool snapshotEnable;       // Snapshot_Enable (optional entity_snapshot without Observe_Enable)

    bool p4Enable;             // P4_Enable
    int p4ReadKeyVk;           // P4_ReadKeyVK (0 = off)

    bool p6Enable;             // P6_Enable
    bool p6AutoSave;           // P6_AutoSave
    int p6SaveKeyVk;           // P6_SaveKeyVK (0 = off)
    char p6Note[128];          // P6_Note (optional)
    bool hasStatePath;         // [Core] StatePath present
    wchar_t statePathW[MAX_PATH * 2]; // resolved sidecar path (config or default <asi dir>\state\...)

    // ---- CORE-V2B P5 overlay keys (frozen P5 card names + aliases) -------------------------
    bool p5Enable;             // P5_Enable / Overlay_Enable / P5_Adapter present (not none/off)
    bool p5AdapterSupported;   // P5_Adapter == imgui_present (or empty when P5_Enable=1)
    char p5Adapter[32];        // P5_Adapter raw (lower-cased)
    int p5AutoTriggerMs;       // P5_1_AutoTriggerAtInWorldMs
    int p5TriggerKey;          // P5_TriggerKey (default 0x4E; Ctrl+Alt+VK)
    char p5NoticeText[192];    // P5_NoticeText
    int p5NoticeDurationMs;    // P5_NoticeDurationMs
    int p5NoticeFadeMs;        // P5_NoticeFadeMs
    int p5Cycles;              // P5_2_Cycles
    int p5CyclesDurationMs;    // P5_2_NoticeDurationMs
    int p5CyclesFadeMs;        // P5_2_NoticeFadeMs

    // ---- CORE-V4 P5c native-HUD live-probe keys (P5c-only mode; default off) ----------------
    bool p5cEnable;              // P5c_Enable (default 0; P5c-only probe mode)
    wchar_t p5cText[128];        // P5c_Text raw UTF-16LE notice text (default "WANTED: Tier 1 heat 19")
    float p5cDurationSec;        // P5c_DurationSec (clamped 0.5..30.0; default 4.0)
    int p5cDelayAfterWorldSec;   // P5c_DelayAfterWorldSec (clamped 0..120; default 3)
    int p5cReadyTimeoutSec;      // P5c_ReadyTimeoutSec (clamped 10..600; default 120)
    char p5cScreenshotNote[160]; // P5c_ScreenshotNote (executor metadata only)
    char p5cHookSite[32];        // P5c_HookSite (default "0x45C130"; only this site allowed)
    bool p5cConfigConflict;      // derived: P5c enabled with conflicting/non-P5c mode
    char p5cConflictReason[64];  // derived short reason

    // ---- CORE-V2B frozen-card key aliases / gap tracking -----------------------------------
    char p2Route[64];          // P2_1_Route
    bool p2RoutePresent;
    bool p2CardRequested;      // any frozen P2 card key present
    int p2HoldSeconds;         // P2_1_HoldSeconds
    int p2FightSettingsProbe;  // P2_2_FightSettingsProbe
    int p2Cycles;              // P2_3_Cycles
    int legacyPadIdHook;       // LegacyPadIdHook (default 1)
    bool legacyPadIdHookPresent;
    bool p3Requested;          // P3_1_Enable
    int p3ObserveSeconds;      // P3_1_ObserveSeconds
    int p3ScriptedAggro;       // P3_2_ScriptedAggro
    int p3PatrolObserve;       // P3_3_PatrolObserve
    char p3ObserveMethod[32];  // P3_ObserveMethod
    char p3SpawnRoute[64];     // P3_SpawnRoute
    bool p4ReadRequested;      // P4_1_ReadNotoriety
    bool p4WriteRequested;     // P4_2_WriteNotoriety
    int p4WriteDelta;          // P4_2_Delta
    bool p4FactionRequested;   // P4_3_FactionRead
    bool p4TimeRequested;      // P4_4_TimeRoundTrip
    float p4DeltaHours;        // P4_4_DeltaHours
    bool p6SidecarPathAlias;   // P6_SidecarPath used as StatePath
    char p6FallbackCase[32];   // P6_2_FallbackCase
    bool p6SaveSlotHint;       // P6_3_SaveSlotHint
    bool p6HashOnly;           // P6_4_HashOnly
    bool p6TriggerIsCardKey;   // P6_TriggerKey (Ctrl+Alt+VK semantics) vs P6_SaveKeyVK (plain VK)

    // ---- CORE-V3 Phase 3 [Features] keys (all default off / safe) ---------------------------
    bool featureAny;           // any of Manhunt/Nemesis/Contracts/Empire Enable = 1
    int featureSeed;           // Feature_Seed (default 7331)
    int featurePanelKeyVk;     // Feature_PanelKeyVK (Ctrl+Alt+VK; 0 = disabled)
    int featureNoticeDurationMs; // Feature_NoticeDurationMs (default 4000)
    int featureNoticeFadeMs;   // Feature_NoticeFadeMs (default 500)
    int featurePanelLines;     // Feature_PanelLines (default 64, clamped 1..64)

    bool manhuntEnable;
    char manhuntHeatSource[32];      // observer_hp (default) | notoriety
    float manhuntHeatPerNpcDamage;   // default 1.0 (clamped 0.0..10.0)
    float manhuntHeatPerKillBonus;   // default 0.0 (clamped 0.0..100.0)
    float manhuntHeatPerNotoriety;   // default 10
    int manhuntNotorietyDeltaMin;    // default 1
    float manhuntTier2Heat;          // default 35
    float manhuntTier3Heat;          // default 70
    int manhuntCalmSeconds;          // default 45
    float manhuntCalmDecayPerSec;    // default 0.5
    int manhuntCooldownSeconds;      // default 90
    int manhuntDispatchDelaySeconds; // default 5
    int manhuntMaxActiveTier1;       // default 1
    int manhuntMaxActiveTier2;       // default 2
    int manhuntMaxActiveTier3;       // default 3
    char manhuntHunterSource[32];    // conscript | clone (default conscript)
    float manhuntConscriptMinDistM;  // default 4.0
    float manhuntConscriptMaxDistM;  // default 60.0
    int manhuntHunterTimeoutSeconds; // default 90

    bool nemesisEnable;
    int nemesisSeed;                 // default 7331
    char nemesisHunterSource[32];    // conscript | clone (default conscript)
    bool nemesisPromoteOnPlayerDeath; // default 1
    bool nemesisPromoteOnEscape;      // default 1
    int nemesisAmbushCooldownSeconds; // default 120
    float nemesisAmbushMinDistM;      // default 4.0
    float nemesisAmbushMaxDistM;      // default 60.0
    int nemesisMaxActive;             // default 1
    bool nemesisRetireOnKill;         // default 1
    int nemesisShipVariant;           // default 0 (nonzero => feature_error ship_unproven)

    bool contractsEnable;
    int contractsSeed;                // default 4242
    bool contractsLand;               // the contract on land, default 0: its count is not proven (N29-SO1)
    int contractsRewardSoldiers;      // default 400
    int contractsAcceptKeyVk;         // default 0 (Ctrl+Alt+VK)
    int contractsAbandonKeyVk;        // default 0 (Ctrl+Alt+VK)

    bool empireEnable;
    char empireCurrentTerritory[64];  // default havana
    int empireFlipThreshold;          // default 100
    int empireInfluencePerContract;   // default 40
    int empireInfluencePerHunterKill; // default 25
    float empireBrotherhoodHeatDecayMult; // default 0.5
    float empireBrotherhoodRewardMult;    // default 1.25
    int empireCycleKeyVk;             // default 0 (Ctrl+Alt+VK)
    bool empireShowPanelOnFlip;       // default 1

    // Presence flags for the three read/observer dependency keys (used by feature auto-wire
    // conflict detection; existing probe semantics unaffected).
    bool observeEnablePresent;
    bool snapshotEnablePresent;
    bool p4EnablePresent;
    bool p2EnablePresent;
};

// Global state (defined in probe.cpp / log.cpp / state.cpp).
// ---- CORE-V4 P5c pure helpers (shared with offline selftests; no engine access) ------------
inline float P5c_ClampDurationSec(float v)
{
    if (v != v) return 4.0f;              // NaN -> default
    if (v < 0.5f) return 0.5f;
    if (v > 30.0f) return 30.0f;
    return v;
}
inline int P5c_ClampDelaySec(int v)
{
    if (v < 0) return 0;
    if (v > 120) return 120;
    return v;
}
inline int P5c_ClampReadyTimeoutSec(int v)
{
    if (v < 10) return 10;
    if (v > 600) return 600;
    return v;
}
enum P5cPhase {
    P5C_PHASE_IDLE = 0,
    P5C_PHASE_DRIVING = 1,
    P5C_PHASE_DONE = 2,
    P5C_PHASE_FAULT = 3
};
enum P5cPhaseEvent {
    P5C_EV_CLAIM = 1,
    P5C_EV_FAULT = 2,
    P5C_EV_QUEUE_DRAINED = 3,
    P5C_EV_BOUND = 4,
    P5C_EV_QUEUE_NOT_EMPTY = 5
};
// Pure probe state machine: IDLE -> DRIVING (claim) -> DONE (queue drained or bound); any
// active phase -> FAULT on exception; DONE/FAULT are terminal. Used by probe.cpp + selftests.
inline int P5c_PhaseNext(int phase, int ev)
{
    if (phase == P5C_PHASE_DONE) return P5C_PHASE_DONE;
    if (phase == P5C_PHASE_FAULT) return P5C_PHASE_FAULT;
    if (ev == P5C_EV_FAULT) return P5C_PHASE_FAULT;
    if (phase == P5C_PHASE_IDLE) return (ev == P5C_EV_CLAIM) ? P5C_PHASE_DRIVING : P5C_PHASE_IDLE;
    if (phase == P5C_PHASE_DRIVING) {
        if (ev == P5C_EV_QUEUE_DRAINED || ev == P5C_EV_BOUND) return P5C_PHASE_DONE;
        return P5C_PHASE_DRIVING;
    }
    return phase;
}

extern Config g_cfg;
extern wchar_t g_asiPathW[MAX_PATH * 2];
extern wchar_t g_exePathW[MAX_PATH * 2];
extern wchar_t g_iniPathW[MAX_PATH * 2];
extern wchar_t g_logDirW[MAX_PATH * 2];
extern char g_logDirUtf8[MAX_PATH * 4];
extern char g_asiSha[65];
extern char g_exeSha[65];
extern char g_commit[64];
extern char g_tree[64];
extern uintptr_t g_exeBase;
extern volatile LONG g_stop;
extern volatile LONG g_gateMatched;
extern volatile LONG g_cleanExitWritten;
extern volatile LONG g_playerHp;
extern volatile LONG g_playerHpValid;
extern volatile LONG g_padBlock;   // nonzero while the spawned clone owns a forced empty pad slot

inline uintptr_t VaFromAbs(uint32_t staticVa)
{
    return (uintptr_t)(g_exeBase + (uintptr_t)(staticVa - ACLC_EXE_STATIC_BASE));
}

// ---- log.cpp -------------------------------------------------------------------------------
void Log_InitCs();
bool Log_OpenW(const wchar_t* logDirW);
void Log_Close();
bool Log_IsOpen();

void Log_Plain(const char* fmt, ...);
int Ini_Int(const wchar_t* section, const wchar_t* key, int def);   // the ini, then (module only) the release values, then def
void Ini_ReleaseDefaults(bool on);
#ifdef ALC_TESTBUILD
void Ini_WriteUsed();
#endif
bool Module_OldNow();   // cp_module.cpp: an older AC4LivingCaribbean.asi is loaded or lies in the game folder
// Emits one JSON object line to oracle-journal.jsonl. fieldsJson is a comma-separated list of
// already-serialised "key":value pairs (may be ""). tsOverride may be NULL (use current UTC).
void Journal_Emit(const char* check, const char* event, const char* outcome,
                  const char* fieldsJson, const char* tsOverride);
// CORE-V3: explicit card field ("O2".."O5") for feature journal events; Journal_Emit keeps
// the legacy ACLC_CARD_NAME card unchanged.
void Journal_EmitCard(const char* card, const char* check, const char* event,
                      const char* outcome, const char* fieldsJson, const char* tsOverride);
// Best-effort emit from DllMain detach (TryEnterCriticalSection; never blocks).
bool Journal_TryDirect(const char* check, const char* event, const char* outcome,
                       const char* fieldsJson);
void Log_WriteRawFromDetach(const char* line);

bool Sha256FileW(const wchar_t* path, char hex[65]);
void Utf8FromWide(const wchar_t* in, char* out, size_t cap);
void JsonEscape(const char* in, char* out, size_t cap);
void UtcNowIso(char out[32]);
void FileTimeToIso(const FILETIME* ft, char out[32]);
bool Config_Load();
bool CreateDirRecursiveW(const wchar_t* path);
bool IsValidSha256Hex(const char* s);
void NormaliseHexLower(const char* in, char out[65]);
// Exe-sha gate decision (pure logic; no engine access). Returns true iff expected == actual (64-hex).
bool Gate_Decide(const Config& cfg, const char* actualExeSha, char expectedOut[65],
                 const char** sourceOut);

// ---- hooks.cpp -----------------------------------------------------------------------------
struct HookVerifyResult {
    bool verified;
    bool installed;
    bool already;          // target was already installed by an earlier request
    int stolenLen;
    uint32_t vaAbs;
    char bytesHex[33];
    char expectedHex[33];
    char reason[96];
};

const char* CandidateName(int cand);
int CandidateToTarget(int cand);
const char* HookTargetName(int target);
HookVerifyResult Hooks_VerifyAndInstallTarget(int target);
HookVerifyResult Hooks_VerifyAndInstall(int cand);   // P1-3 single-candidate wrapper
bool Hooks_TargetInstalled(int target);
void Hooks_Restore();
int Hooks_InstalledCount();
void Hooks_DrainRing(int maxPerTick);
int Hooks_RingDropped();
uint32_t Hooks_InstalledVa();

// ---- CORE-V4 P5c hook stub/trampoline (probe.cpp; hooked by hooks.cpp at 0x0045C130) --------
extern "C" {
extern void* g_p5cPumpTrampoline;
void __cdecl P5c_EventPumpStub(void);
}

// ---- state.cpp (P6 sidecar) ----------------------------------------------------------------
struct StateInfo {
    bool loaded;
    bool corruptFallback;
    unsigned long long runCount;
    unsigned long long p6Counter;
    char sessionId[48];
    char note[128];
};
void State_InitLock();
bool State_LoadAndLog();
bool State_Save(const char* reason);
bool State_TrySaveDirect(const char* reason);
bool State_IsDirty();
void State_MarkDirty();
void State_GetInfo(StateInfo* out);
// CORE-V3 schema v2 feature APIs (worker thread only).
void State_LoadFeatures(FeatureState* out);         // copy loaded feature state + clear session pointers
void State_PeekFeatures(FeatureState* out);         // raw copy without clearing session pointers
void State_StoreFeatures(const FeatureState* in);   // copy into sidecar state (does not mark dirty)
int State_LoadedSchema();                           // 1 or 2 (actual loaded/written schema)
bool State_HadValidFile();                          // a valid schema 1/2 sidecar existed at load
bool State_WasSchema2();                            // loaded file was schema 2
bool State_PathCheckFlags(const wchar_t* pathW, int* insideSaves, int* insideGameDir, int* isForge);

// ---- CORE-V3 features (features.cpp) -------------------------------------------------------
// Hook-ring health record forward (worker thread only; queue structs, no engine calls/file I/O).
void Feature_OnHookRecord(int cand, uint32_t selfPtr, int lifeArg, int lifeBefore, bool okBefore,
                          int lifeAfter, bool okAfter, int maxLife, bool okMax,
                          uint32_t playerHp, bool playerHpValid);

// ---- probe.cpp -----------------------------------------------------------------------------
unsigned __stdcall ProbeThreadEntry(void* arg);
void Probe_WriteCleanExitDirect();
// Health-service -> entity binding lookup (built by the worker thread; read by ring-drain emit).
bool Probe_LookupHealthBinding(uint32_t healthPtr, uint32_t* entityPtr, int* kind, int* role,
                               int* isPlayer);

// ---- small memory helpers (probe.cpp, shared with hooks.cpp) ------------------------------
bool ReadableMem(const void* p, size_t n);
bool ReadMemGuarded(uintptr_t addr, void* out, size_t n);

// native.cpp (CORE-V5)
void Native_Start(bool overlayInitOk);
void Native_Stop();
