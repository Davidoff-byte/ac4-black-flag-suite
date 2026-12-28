// AC4LivingCaribbean - CORE-V3 Phase 3 feature orchestrator + feature module interfaces.
// All engine-facing code stays in probe.cpp/features.cpp; feature_*.cpp modules are pure director
// logic driven by the copied FeatureWorldView + queued health records (offline selftestable).
#pragma once

#include "common.h"

#include <stdint.h>
#include <stddef.h>

// ---- shared world view / records ------------------------------------------------------------
#define FEATURE_MAX_SOLDIERS 32
// CORE-V3D: health-resolvable bound NPC conscript candidates copied from entity_snapshot
// npc_entries (any kind/role with an AI health service, nearest 32).
#define FEATURE_MAX_NPCS 32
#define FEATURE_MAX_HEALTH_QUEUE 256

struct FeatureSoldier {
    uint32_t entity_ptr;
    int kind;
    int role;
    uint32_t health_ptr;
    int has_ai;
    int pos_valid;
    float pos[3];
};

struct FeatureHealthRecord {
    int cand;              // CAND_HEALTH_SETTER or CAND_PLAYER_HEALTH_SETTER
    uint32_t self_ptr;     // health service pointer
    int life_arg;
    int life_before;
    int life_after;
    int max_life;
    int ok_before;
    int ok_after;
    int ok_max;
    uint32_t player_hp;
    int player_hp_valid;
};

struct FeatureWorldView {
    int active;
    int world_seq;
    uint32_t world_ptr;
    uint32_t player_ptr;
    int notoriety_valid;
    int notoriety_sig;        // P4 world_state value_raw sample
    int notoriety_readable;
    int snapshot_valid;
    int soldier_count;
    FeatureSoldier soldiers[FEATURE_MAX_SOLDIERS];
    // CORE-V3D: npc_entries copy (health-bound NPC candidates, nearest 32); npc_count = copied
    // entries, npc_total = uncapped count found in the full entity walk.
    int npc_count;
    int npc_total;
    FeatureSoldier npcs[FEATURE_MAX_NPCS];
    uint32_t clone_ptr;
    int player_hp_valid;
    int player_hp;
    int player_hp_max;
    int player_pos_valid;
    float player_pos[3];
};

struct FeatureCloneSpawnResult {
    int ok;
    uint32_t entity_ptr;
    uint32_t health_ptr;
    int kind;
    int role;
    int pos_valid;
    float pos[3];
};

enum FeatureCloneRequester {
    REQ_CLONE_NONE = 0,
    REQ_CLONE_MANHUNT = 1,
    REQ_CLONE_NEMESIS = 2
};

// ---- feature event queue (in-tick Manhunt -> Nemesis/Contracts -> Empire) -------------------
enum FeatureEventKind {
    FEV_NONE = 0,
    FEV_CONTRACT_COMPLETED = 1,
    FEV_CONTRACT_FAILED = 2,
    FEV_HUNTER_KILLED = 3,
    FEV_HUNTER_RESOLVED = 4
};

struct FeatureEvent {
    int kind;
    char id[FEAT_STR_LONG];
    char source[32];
    char result[48];
    char template_name[32];
    int reward_base;
    double reward_mult;
    int heat;
};

// Feature hotkey edge ids (consumed once per tick by the owning module).
enum FeatureKeyEdge {
    FEAT_KEY_ACCEPT = 1,
    FEAT_KEY_ABANDON = 2,
    FEAT_KEY_EMPIRE_CYCLE = 3,
    FEAT_KEY_PANEL = 4,
    FEAT_KEY_REJECT = 5                // CORE-V5 native contracts board only (no hotkey)
};

// ---- features.cpp helpers shared by feature modules ----------------------------------------
int64_t Feature_NowUtcMs();
void Feature_FormatUtcMs(int64_t ms, char out[FEAT_STR_LONG]);
bool Feature_ParseUtcMs(const char* iso, int64_t* outMs);
void Feature_StrCopy(char* dst, size_t cap, const char* src);
const char* Feature_CardForFeature(const char* feature);
const char* Feature_CardForCheck(const char* check);
bool Feature_IsEnabled(const char* feature);

void Feature_EmitEvent(const char* card, const char* check, const char* event,
                       const char* outcome, const char* fieldsJson);
bool Feature_Notify(const char* feature, const char* check, const char* code, const char* text,
                    unsigned int colorRgb, int durationMs);
void Feature_MarkDirty();
void Feature_MarkPanelDirty();
bool Layer_Missing();   // N29o: names and markers at sea cannot be drawn in this session (probe.cpp)
void Feature_RequestShowPanel(const char* reason);

void Feature_ClearEvents();
void Feature_QueueEvent(const FeatureEvent& ev);
int Feature_EventCount();
const FeatureEvent* Feature_EventAt(int i);

bool Feature_ConsumeKeyEdge(int which);
void Feature_InjectKeyEdge(int which);
void Feature_InjectBoardEdge(int which);   // CORE-V5 board: edge + run the director now (probe loop)
void Features_BoardPump();                  // probe loop, every iteration   // test/helper: enqueue an edge (used by selftest)

// Pure Ctrl+Alt+VK modifier edge helper (armed-gated): returns true on a fresh combo edge.
bool Feature_HotkeyStep(bool armed, bool keyDown, bool ctrlDown, bool altDown, bool* wasDown);

// Clone spawn request plumbing (worker thread; never while enumerating entities in same tick).
bool Feature_TakeCloneSpawnResult(int requester, FeatureCloneSpawnResult* out);
void Feature_BeginCloneSpawn(int requester, uint32_t world, uint32_t player);

// ---- features.cpp orchestrator API (called from probe.cpp) ---------------------------------
void Features_Init(bool overlayOk, bool p6Loaded);
void Features_SetOverlayOk(bool ok);
void Features_Tick(uint64_t nowMonoMs, bool activeNow, bool enumeratedThisTick);
void Features_LoopTick(uint64_t nowMonoMs, bool hotkeysArmed);
void Features_ProcessDeferred(bool enumeratedThisIteration);
void Features_OnActiveWorldEnter(int worldSeq, uint32_t world, uint32_t player);
void Features_OnLeave();
void Features_OnExit();
void Features_SetNotorietySample(int valueRaw, bool readable, uint32_t world, uint32_t player);
void Features_SetSoldierSnapshot(const FeatureSoldier* arr, int count, uint32_t clonePtr,
                                 uint32_t world, uint32_t player);
// CORE-V3D: combined entity snapshot copy (soldier_entries + npc_entries). Passing npcs=nullptr,
// npcCount=0 clears the npc pool (Features_SetSoldierSnapshot delegates here).
void Features_SetEntitySnapshot(const FeatureSoldier* soldiers, int soldierCount,
                                const FeatureSoldier* npcs, int npcCount, int npcTotal,
                                uint32_t clonePtr, uint32_t world, uint32_t player);
void Features_SetPlayerState(int hp, int maxHp, bool hpValid, const float pos[3], bool posValid,
                             uint32_t world, uint32_t player);
void Features_ResetNotifyForTest();       // selftest helper: clear dedupe/notice seq/panel flags
void Features_ResetAllForTest();          // selftest helper: reset orchestrator runtime state

// ---- probe.cpp wrapper seams (implemented in probe.cpp; stubbed in selftest) ---------------
bool Probe_FeatureRouteVerified();
bool Probe_FeatureSpawnClone(uint32_t world, uint32_t player, FeatureCloneSpawnResult* out);
bool Probe_FeatureCloneAlive();
void Probe_FeatureDespawnClone(const char* reason, bool haveActiveWorld, uint32_t world);

// ---- module interfaces ---------------------------------------------------------------------
// Manhunt (O2)
void Manhunt_ResetRuntime();
void Manhunt_Init(FeatureState* fs, bool hadValidFile, const char* effectiveSource);
void Manhunt_OnWorldLeave(FeatureState* fs);
void Manhunt_OnHealthRecord(const FeatureHealthRecord& rec);
void Manhunt_Tick(int64_t nowMs, const FeatureWorldView* wv, FeatureState* fs);
void Manhunt_DescribePanel(const FeatureState* fs, char* out, size_t cap);

// Nemesis (O3)
void Nemesis_ResetRuntime();
void Nemesis_Init(FeatureState* fs, bool hadValidFile, const char* effectiveSource);
void Nemesis_OnWorldLeave(FeatureState* fs);
void Nemesis_OnHealthRecord(const FeatureHealthRecord& rec);
void Nemesis_Tick(int64_t nowMs, const FeatureWorldView* wv, FeatureState* fs);
void Nemesis_DescribePanel(const FeatureState* fs, char* out, size_t cap);

// Contracts (O4)
void Contracts_ResetRuntime();
void Contracts_Init(FeatureState* fs, bool hadValidFile);
void Contracts_OnWorldLeave(FeatureState* fs);
void Contracts_OnHealthRecord(const FeatureHealthRecord& rec);
void Contracts_Tick(int64_t nowMs, const FeatureWorldView* wv, FeatureState* fs);
void Contracts_DescribePanel(const FeatureState* fs, char* out, size_t cap);

// Empire (O5)
void Empire_ResetRuntime();
void Empire_Init(FeatureState* fs, bool hadValidFile);
void Empire_EnsureSeeded(FeatureState* fs);
void Empire_OnWorldLeave(FeatureState* fs);
void Empire_Tick(int64_t nowMs, const FeatureWorldView* wv, FeatureState* fs);
double Empire_HeatDecayMult(const FeatureState* fs);
double Empire_RewardMult(const FeatureState* fs);
void Empire_GetCurrent(const FeatureState* fs, char* idOut, size_t idCap, char* ownerOut, size_t ownerCap);
void Empire_OnEffectConsumed(const FeatureState* fs, const char* effectName, double value,
                             const char* consumedBy, double before, double after);

bool Probe_FeaturePadHookInstalled();
