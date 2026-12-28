// AC4LivingCaribbean - CORE-V3 Phase 3 feature sidecar schema v2 structures.
// Plain POD types shared by state.cpp (JSON v1/v2 load/save) and features/feature_*.cpp
// (director logic). Caps follow work\phase3\FEATURE-DESIGN.md section 2:
//   roster 64, offers 16, territories 16, strings 96 B (names/titles) / 128 B (ids/utc).
#pragma once

#include <stdint.h>
#include <string.h>

#define FEAT_ROSTER_CAP 64
#define FEAT_OFFERS_CAP 16
#define FEAT_TERR_CAP 16
#define FEAT_STR_TITLE 96
#define FEAT_STR_LONG 128

struct FeatureActiveHunter {
    char hunter_id[FEAT_STR_LONG];
    char source[32];                 // conscript | clone
    uint32_t entity_ptr;             // session-local (zeroed on feature load)
    int kind;
    int role;
    uint32_t health_ptr;             // session-local (zeroed on feature load)
    int hp_last;
    int hp_max;
    char state[32];                  // stalking | engaging | dead | despawned
    char spawned_utc[FEAT_STR_LONG];
    char last_seen_utc[FEAT_STR_LONG];
    float pos[3];
    float distance_m;
    int hp_drop_count;
    int player_hp_drop_count;
};

struct FeatureManhuntState {
    int version;
    double heat;
    int tier;
    int offense_count;
    int notoriety_last;
    char last_offense_utc[FEAT_STR_LONG];
    int spawn_count;
    int kill_count;
    int player_death_count;
    int survived_count;
    char next_spawn_utc[FEAT_STR_LONG];
    char cooldown_until_utc[FEAT_STR_LONG];
    int has_active_hunter;           // 0 => JSON active_hunter:null
    FeatureActiveHunter active_hunter;
    char last_result[32];            // none | killed_by_player | player_died | timeout | despawned | lost | error
    char last_result_utc[FEAT_STR_LONG];
};

struct FeatureNemesisCaptain {
    char captain_id[FEAT_STR_LONG];
    char name[FEAT_STR_TITLE];
    char title[FEAT_STR_TITLE];
    char trait[32];                  // brutal | swift | cunning
    char template_name[32];          // veteran
    char status[32];                 // active | retired
    char promoted_utc[FEAT_STR_LONG];
    char promoted_reason[48];        // player_defeated | hunter_escaped
    int encounters;
    int wins;
    int losses;
    int escapes;
    int stat_hp_bonus;
    int stat_damage_bonus;
    double director_cooldown_scale;
    int director_escort_bonus;
    char last_seen_utc[FEAT_STR_LONG];
    char last_spawn_utc[FEAT_STR_LONG];
    char last_result[32];
    char retired_utc[FEAT_STR_LONG];
};

struct FeatureNemesisState {
    int version;
    int next_seq;
    char active_id[FEAT_STR_LONG];   // session-local (cleared on feature load)
    char next_ambush_utc[FEAT_STR_LONG];
    char cooldown_until_utc[FEAT_STR_LONG];
    char last_result[32];
    int roster_count;
    FeatureNemesisCaptain roster[FEAT_ROSTER_CAP];
};

struct FeatureContractTarget {
    char spec[48];                   // soldier
    uint32_t entity_ptr;             // session-local (zeroed on feature load)
    uint32_t health_ptr;             // session-local (zeroed on feature load)
    int kind;
    int role;
};

struct FeatureContractOffer {
    char id[FEAT_STR_LONG];
    char template_name[32];          // assassinate | hunt | survive
    char status[32];                 // offered | accepted
    char title[FEAT_STR_TITLE];
    char desc[FEAT_STR_LONG];
    int reward;
    char expires_utc[FEAT_STR_LONG];
    int duration_s;
    FeatureContractTarget target;
};

struct FeatureContractsState {
    int version;
    int seed;
    int next_seq;
    int offer_count;
    FeatureContractOffer offers[FEAT_OFFERS_CAP];
    char active_id[FEAT_STR_LONG];
    char active_accepted_utc[FEAT_STR_LONG];
    char active_deadline_utc[FEAT_STR_LONG];
    char offers_refresh_utc[FEAT_STR_LONG];
    int completed_count;
    int failed_count;
    int credits;
    int credits_lifetime;
    char last_result[32];            // none|completed|expired|target_lost|player_died|timeout|abandoned
    char last_result_utc[FEAT_STR_LONG];
};

struct FeatureEmpireTerritory {
    char id[FEAT_STR_LONG];
    char name[FEAT_STR_TITLE];
    char owner[32];                  // navy | brotherhood
    int influence;
    int flips;
    char last_flip_utc[FEAT_STR_LONG];
    char last_flip_by[FEAT_STR_LONG];
    double heat_decay_mult;
    double contract_reward_mult;
};

struct FeatureEmpireState {
    int version;
    char current_territory[FEAT_STR_LONG];
    int ownership_rev;
    char last_result[32];            // none | influence | flip | noop
    char last_result_utc[FEAT_STR_LONG];
    int territory_count;
    FeatureEmpireTerritory territories[FEAT_TERR_CAP];
};

struct FeatureState {
    FeatureManhuntState manhunt;
    FeatureNemesisState nemesis;
    FeatureContractsState contracts;
    FeatureEmpireState empire;
};

inline void FeatureState_ResetDefaults(FeatureState* s)
{
    if (!s) return;
    memset(s, 0, sizeof(*s));
    s->manhunt.version = 1;
    strcpy_s(s->manhunt.last_result, sizeof(s->manhunt.last_result), "none");
    s->nemesis.version = 1;
    s->nemesis.next_seq = 1;
    strcpy_s(s->nemesis.last_result, sizeof(s->nemesis.last_result), "none");
    s->contracts.version = 1;
    s->contracts.next_seq = 1;
    strcpy_s(s->contracts.last_result, sizeof(s->contracts.last_result), "none");
    s->empire.version = 1;
    strcpy_s(s->empire.current_territory, sizeof(s->empire.current_territory), "havana");
    strcpy_s(s->empire.last_result, sizeof(s->empire.last_result), "none");
    s->empire.territory_count = 0;
}

// Clear session-local pointers/ids on feature load (FEATURE-DESIGN sections 3-5):
//  - manhunt active_hunter is nulled (entity_ptr/health_ptr are session-local)
//  - nemesis active_id is cleared (entity/health pointers are session-local)
//  - contracts offer target entity/health pointers are zeroed (offers/credits/active_id restore)
inline void FeatureState_ClearSessionPointers(FeatureState* s)
{
    if (!s) return;
    s->manhunt.has_active_hunter = 0;
    memset(&s->manhunt.active_hunter, 0, sizeof(s->manhunt.active_hunter));
    s->nemesis.active_id[0] = 0;
    for (int i = 0; i < FEAT_OFFERS_CAP; ++i) {
        s->contracts.offers[i].target.entity_ptr = 0;
        s->contracts.offers[i].target.health_ptr = 0;
    }
}

