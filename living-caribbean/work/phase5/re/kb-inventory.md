# KB-INVENTORY — static knowledge-base inventory for 4 vanilla integrations + native HUD

- Task: `NATIVE-KB-INVENTORY` — passed static reconnaissance ONLY (no game launch/install/input; no source/build/frozen-doc edits). Date: 2026-12-21.
- Allowed write: this file only (`work\phase5\re\kb-inventory.md`).
- Read-only budget: 8/8 calls used (1 glob, 1 read, 3 grep, 3 shell read-only queries). Time-box ~10 min.
- **Label convention for this report:**
  - **STATIC CLAIM** = claim/address quoted from a KB/report/claims TSV/index; NOT independently re-verified in IDA by this task.
  - **VERIFIED IN IDA** = already byte/disassembly-verified in `work\phase4\hud-re\HUD-RE-PHASE0.md` §3 (cite that file).
  - **LIVE (prior)** = prior live probe result quoted from `work\STATUS.md` / `work\phase4\hud-re\P5C-*.md`.
  - **UNPROVEN** = claim source itself marks it unverified/unproven/lead.
- `ac4-code-re` claims are `VERIFIED-BINARY` against a fresh decomp tree (`D:\AC4-RE\decomp\sp|mp`, `index\wp3\*`) per Code-RE's own verifier; for this inventory they are still **STATIC CLAIM** (not binary fact proven in this pass, not live).

## 0. Sources actually searched (METHOD / COVERED)

| Source | Method | Hits? |
|---|---|---|
| `projects\ac4-code-re\claims\claims-M*.tsv` | PowerShell Import-Csv, regex over `claim`/`notes`/`related_data` (notori\|bounty\|hunt\|witness\|alert\|pigeon\|contract\|board\|navy\|fleet\|captain\|brotherhood\|recruit\|companion\|escort\|silent\|stealth\|MenuManager\|FireData\|HUDModule\|Flash\|localization\|Request\|assassin) | yes (M01–M18; rows below) |
| `projects\ac4-code-re\PLAN.md`, `MODULES.md` | grep for same tokens | yes (module summaries, lines 15/29–45) |
| `projects\ac4-living-caribbean\work\**` | grep (bounty/hunter/notoriety/witness/stealth/pigeon/contract/boarding/add to navy/fleet/captain/brotherhood/call assassin/recruit/follower/escort/HUDModule/FireData/MenuManager/Flash) | yes (SPEC-NATIVE-INTEGRATION, STATUS, recon-2026-12-20, phase1/reads-summary, probe-targets, phase3/FEATURE-DESIGN, IMPLEMENTATION-NOTES, phase4/hud-re) |
| `projects\ac4-living-caribbean\work\phase4\hud-re\HUD-RE-PHASE0.md` | read lines 1–251 (Phase 0 + part of Phase 1) | yes (verification statuses) |
| `projects\assassins-creed\bf-coop\ops\EVIDENCE-INDEX.md`, `RULES-RE.md` | Select-String keyword | sparse index hits only (4 / 1) |
| `projects\assassins-creed\bf-coop\ops\tools\known.py` | `py -3.14 known.py Hunting\|Fleet\|Contract\|Pigeon\|FireData\|Bounty` | yes (class + hash-dict resolution) |
| `D:\AC4-RE\decomp\index\` (`wp3\class_info_index.tsv`, `function_strings-sp/mp.tsv`, `function_data_refs-sp.tsv`, `wp3\strings.tsv`, `class_service_summary.json`) | grep + Select-String | yes (class rows, strings; no SP strings for "Add to Navy"/"Brotherhood"/"Call Assassin") |
| `D:\AC4-RE\decomp\sp\` | **directory listing only** (130,261 files; confirmed `014063B0.c` exists) — bodies not read in this task | n/a |
| `D:\AC4-RE\clone-final\repo\src\windowed.cpp`, `scimitarCommandLineOptions.h` | Select-String keyword | windowed-only (RVA `0x65A0` CreateWindow style; borderless flag); no gameplay/UI/entity keywords |
| `D:\AC4-RE\ac4tweaker\` | top-level listing only | `hashes\ ida\ related\ scripts\ AC4TWEAKER.md README.md` (not inspected further) |

Not inspected/checked: `reports\S-M13.md` full text (claims TSV + MODULES.md summary read instead), `S-M10.md`/`S-M18.md`/`S-M11.md` full reports, `ops\evidence\boarding-trigger.md`, `ops\evidence\hud-marker-seam.md`, `ops\evidence\stealth-feasibility.md`, `oracles\P5-ui-notifications-v2.md`, `work\phase3\NATIVE-HUD-REQUIREMENT.md`, `D:\AC4-RE\ac4tweaker\*` contents, `D:\AC4-RE\clone-final\repo\` beyond the two named files.

---

## 1. Bounty hunters / notoriety / witness / stealth

### 1.1 Project requirement + honest status (STATIC CLAIM / UNPROVEN)

| File:line | Exact claim/name | Status |
|---|---|---|
| `work\SPEC-NATIVE-INTEGRATION.md:6` | "killing NPCs/guards raises heat; the game **dispatches bounty hunters at you (they exist in the game with full models)**; to decrease heat you must kill a **special NPC without alerting anyone** (stealth/silent condition)." | User requirement (STATIC CLAIM) |
| `work\SPEC-NATIVE-INTEGRATION.md:7` | current build heat from real `health_setter` NPC records (`observer_hp`), tier/notice/decay, conscript dispatch from snapshot; "no engine spawn, no notoriety writes" | verified build status |
| `work\SPEC-NATIVE-INTEGRATION.md:8-9` | "To RE (UNVERIFIED until IDA): vanilla bounty-hunter archetype/spawn path tied to notoriety (AC4BFSP + AC4BFMP), 'alert/witness' state & silent-kill condition, the special NPC identity/role (witness/informer?), engine dispatch call and its thread-safety"; "claims ... are **leads, not evidence**" | **UNPROVEN** |
| `work\recon-2026-12-20.md:69,93` | "Not mentioned anywhere in KB (start from Code-RE descriptors + live probes): damage/death/kill event detection; guard/AI perception control; notoriety/legend/faction state; ... UI notification/Flash/HUD injection; ... ship spawning or ship AI; procedural contracts." | **KB has ZERO prior evidence** |
| `work\phase3\FEATURE-DESIGN.md:35-52` | our own Manhunt Director spec (heat tiers watch/hunt/manhunt, `Manhunt_HeatSource=observer_hp`, ini keys, journal events) — own feature, not vanilla RE | STATIC CLAIM (design) |

### 1.2 Code-RE static claims (STATIC CLAIM; `claims-M18.tsv` unless noted)

| Claim ID | Addresses / names | Claim summary |
|---|---|---|
| M18-001 | `sub_127F100` (ActionNotoriety::vslot_22 candidate; ActionNotoriety ci `0x02907690`) | reads notoriety process singleton `dword_4DECBE0`, applies target/action fields (VERIFIED-BINARY code in Code-RE) |
| M18-002 | `sub_1148EE0` (ActionEnableNotorietySystem::vslot_22) | reads `dword_4DECBE0`: stores old byte `+572` into action `+34`, calls `sub_126F910(byte +32)` |
| M18-003 | `sub_1239080`, `sub_125D030` | serializers register "WorldNotorietyValue" (`0x026A3EFC`) / "WorldNotorietyValues" (`0x026A3EE4`) |
| M18-007 | NotorietyComponent ci `0x02900418` vt `0x026A5F78` size `0xCC` factory `0x0127A440`; NotorietyLogic ci `0x029502E0` vt `0x026BBE68` size `0x160` | descriptor rows |
| M18-008 | "NotorietyManager" SP `0x026A3F10`; MP `0x013EA624`; WorldNotorietyValue(s) strings | strings index |
| M18-015 | `sub_1800540` (ActionHuntingSettings::vslot_22), singleton `dword_4DEEDD0` (+384/+385 bytes) | hunting action (wildlife hunting; NOT bounty) |
| M18-017/018 | `HuntingManagerSaveData` `0x026AA140`; SP hunting keyword 16 vs MP 0 | hunting only |
| M18-031 | ActionNotoriety SP ci `0x02907690` vt `0x026A8280` size `0x40` vs MP `0x0183D308` vt `0x013B8C8C` size `0x18` | SP/MP parity |
| M18-009 | (no address) | **UNVERIFIED/negative**: "Legend/recruit/companion-NPC social mechanics (renown tiers, recruit/assassination recruitment flows, tavern recruit actions, companion behaviour) are not localized beyond action/event/class anchors; no verified runtime chain..." |
| M09-032/033 | `AI_AlertState_IsInConflict 0x01013BA0`, `AI_AlertState_IsAlerted`, `AI_Detection_GetStateName 0x013DD550` | alert-state predicates/labels from world alert object (`world/entity+2272`) — closest "alert" anchors |
| M09-011..015, M09-021, M09-050, M09-053 | `0x0103EC30` sight refresh, `0x0103D5A0` player LOS request, `0x0103D760`, `0x01039070`, `0x0101CAA0`, `0x01340BD0` CanReact, `0x01342F70` | AI perception chain; M09-053 suspicion accumulation model **UNVERIFIED** |
| M07-028 | WitnessEventSeed (`0xFC27D415`, ci `0x029D77F0`, vt ...); FightAttackIntentionUIEvent etc. | event descriptor rows |
| M07-029 / M07-048 | (no addresses) | **UNVERIFIED/negative**: no class_info_index row binds WitnessEvent/FightDamageEvent by the prior-art VAs (`0x029d7790`, `0x02a23c20`, `0x02a23d40`, `0x02a920c0` 0 rows) |
| M07-043 | MP WitnessEvent `0x0138FA98`, FightDamageEvent `0x0138F948` | MP-only strings retained |
| M18-019 | (no address) | **UNVERIFIED/negative**: "hunter spawn rate ... and assassin-contract runtime state are not localized" |
| M18-024 | `FleetProtocol::StartSession_V1` string | (fleet, see §2) |

### 1.3 Index / known.py / strings hits (STATIC, raw index)

- `strings.tsv` SP: `CSrvWitnessPropagation 0x026AFC60`; `ActionDisableWitnessPropagation 0x026D1CA8`; `WitnessPlayerEventSeed 0x026E1C24`; `WitnessEventSeed 0x026E1C3C`; `WitnessEvent 0x026E1C50`; `MissionActionDisableWitnessPropagation 0x02704F6C`; `ModifyNotorietyWantedHunterSpawningRateAction 0x02698C50` (L88510); `PlayerNotorietyCondition 0x0268ACF4`; `NotorietyLogicWantedLevelEntry 0x026A3E98`; `ActionEnableNotorietySystem 0x02698B58`.
- `strings.tsv` "Bounty" (case-insensitive): only MP `TagTickBountyScore 0x013DC02C` in first 6; **no SP "Bounty" name string seen**.
- `known.py Hunting`: classes `HuntingRegionUIInfo` (desc `0x02891B58`, id 688552177, size 0x38), `HuntingManager` (desc `0x02918780`, id 1083235973, size 0x1B8), `HuntingContext` (desc `0x02A65E18`), `MissionActionHuntingSettings` (desc `0x02A64F98`), `ActionHuntingSettings` (desc `0x02A0B9F8`).
- `known.py Bounty`: **0 class rows**; hash dictionary `0x941229B6 Bounty`, `0x1F7950A4 AAE_WorldLogic_PlayerMaxBounty` (contains).
- `known.py Contract`: `ActionAssassinContractFail` (desc `0x029D4F70`, id 87482371), `NavalContractMenuOperator` (desc `0x02A403D8`), `AssassinContractManager` (desc `0x02A874A0`, id 2079151872, size 0x200), `NavalContractManager` (desc `0x02A7A078`), `AssassinContractMenuOperator` (desc `0x029B12D8`).
- `recon-2026-12-20.md:72`: `dword_4DECBE0` writers `0x127F100`/`0x1148EE0`; `ActionFactionStatus 0x01865790`; `ActionNavalCrew 0x0197B110`; `ActionCrewSong 0x01652370`; hunting `0x1800540` + `dword_4DEEDD0` + `HuntingManagerSaveData 0x12DD10`.

---

## 2. Naval ship / boarding / fleet / captains

### 2.1 Project requirement + honest status

| File:line | Exact claim/name | Status |
|---|---|---|
| `work\SPEC-NATIVE-INTEGRATION.md:12` | "sinking a ship or boarding it and choosing any option **other than 'add to navy'** gives a strong chance the captain returns (Nemesis system) with **more ships/bigger fleet, better skills and weaponry, bigger ships in the fleet**." | User requirement (STATIC CLAIM) |
| `work\SPEC-NATIVE-INTEGRATION.md:13-15` | current build land-only MVP, `feature_error{code:"ship_unproven"}`; "To RE (UNVERIFIED): boarding-option UI/event flow ('Add to Navy'/sink/other options), ship sink/despawn signals, fleet composition/spawn APIs, captain template/archetype & skill/weapon/size fields, undefined naval code band `0x105xxxx–0x134xxxx`"; "naval Nemesis, fleet scaling, and engine stat/weapon upgrades are **UNPROVEN**" | **UNPROVEN** |
| `work\phase3\FEATURE-DESIGN.md:54-73` | our own O3 Nemesis Captains spec (persistent captain roster derived from our Manhunt hunters; `Nemesis_HunterSource=conscript`, sidecar `nemesis.roster`, journal `nemesis_promote/dispatch/...`) — own feature | STATIC CLAIM (design) |

### 2.2 Code-RE static claims (STATIC CLAIM; `claims-M10.tsv` unless noted)

| Claim ID | Addresses / names | Claim summary |
|---|---|---|
| M10-043 | NavalConvoyManager id `0xDAA62A73` ci `0x028A6928` vt `0x0268CDD8` size `0xCC` factory `0x01036FE0`; NavalConvoyLogic id `0xE643E22D` ci `0x029253D0` size `0x5C` | convoy/manager descriptors |
| M10-051 | NavalBoardingSettings id `0xDDDD6CB3` ci `0x0294FAA0` vt `0x026BC11C` size `0x890` factory `0x013CC340`; NavalBoardingParams id `0x5E77CA19` ci `0x028FECD8` size `0xBC` factory `0x0126F8F0` | boarding descriptor family |
| M10-057 | `0x014E4A50`, `0x014E4A90` (ActionShipBoardable vslot_22/23 candidates) | fetch target via vt+76, resolve `0x0122BA20`; writes byte `(result+937)` to `this+33` |
| M10-059 | ShipPhysicSettings 0x260, SailSettings 0x13C, ShipPhysicComponent 0x8C0, ShipHealthData 0x48, NavalAmmoSettings 0xE4, ... | tunable/settings descriptors |
| M10-071 | (no address) | **UNVERIFIED/static**: runtime ship AI archetypes, convoy spawning/despawn, aggro/boarding/crew transitions, fleet interactions not proven |
| M10-072 | (no address) | **UNVERIFIED/static**: fort→ship targeting, boarding crew/trapdoor flows, wind mapping not proven |
| M10-073 | (no address) | **UNVERIFIED/static**: runtime hook/override behaviour of static seams (descriptors, vtable slot candidates, factories, Action* naval classes) inferred only |
| M10-074 | (no address) | **UNVERIFIED/static**: stuck/sink-race/boarding-glitch edge handling (sink byte `0x342`→`0x01C804B0`, etc.) |
| SM05-Q6-07 (`claims-parkour.tsv:56`) | `CLBoardingHangRope` ci `0x02A5C438`, `CLBoardingSwingRope` ci `0x029F64F8`, `CLBoardingJumpAcross` ci `0x02A2D600`, subobjects `sub_197D090;sub_146AEB0` | boarding traversal classes; deciding transition function NOT traced |
| M18-022 | `sub_9D9DF0` | SP Fleet protocol client op: builds request buffer, logs/scopes "FleetProtocol::StartSession_V1" (VERIFIED-BINARY code in Code-RE) |
| M18-023/024 | class rows + strings "FleetProtocol::StartSession_V1" / `AccomplishmentManager` etc. | achievement/fleet/online residual rows |
| M18-026 | (no address) | **UNVERIFIED/inference**: fleet metagame state machine/network protocol beyond StartSession logging remains unproven |
| M18-033 | (no address) | **UNVERIFIED/negative**: SP-only residual families absent from MP at exact-name level: `FleetManagementFireComponent`, `FleetMetagameFireComponent`, ... |
| `PLAN.md:35` (S-M10 row) | / | module "done"; 75 claims = 67 VERIFIED-BINARY + 8 UNVERIFIED; gaps: AI/convoy/fleet/aggro/boarding runtime transitions, boarding FSM, sink-race/boarding-glitch unverified |

### 2.3 Index / known.py / strings hits

- `known.py Fleet`: `FleetManagementFireComponent` (desc `0x028F2B58`, id 831876688, size 0x34), `FleetMetagameFireComponent` (desc `0x0289B7C8`, id 880220762, size 0x70), `FleetPlunderFireComponent` (desc `0x0299D6C0`), `FleetRouteDescriptor` (desc `0x02A0C298`), `FleetCollectible` (desc `0x02A0C7D8`).
- `strings.tsv` SP: `CompleteAllNavalContractsDurangoEvent 0x026C16A8`; `NavalContractMenuOperatorData 0x02707394`; `NavalContractMenuOperator 0x027073B4`; `NavalContractManager 0x02717E80`; `NavalContractData 0x02717E98`.
- `strings.tsv` "Add to Navy": **0 hits** (METHOD: Select-String on `index\wp3\strings.tsv`, case-insensitive; COVERED: class/string-name index only — `.forge` localization text was NOT searched).
- `recon-2026-12-20.md:72`: `ActionNavalCrew 0x0197B110`; fleet op `0x9D9DF0` (`FleetProtocol::StartSession_V1`).
- `PLAN.md:35` / `function_strings-sp.tsv` show Fleet/online DDL source paths (`online\fleet\onlinefleetmanager.cpp`, `fleetprotocolddl.h`, `fleetboatddl.cpp`, `fleetrouteddl.cpp`, `fleetrewardddl.cpp`, `fleetmissionddl.cpp`, `fleetplayerddl.cpp`) — string/file metadata only.

---

## 3. Pigeon-coop assassin contracts

### 3.1 Project requirement + honest status

| File:line | Exact claim/name | Status |
|---|---|---|
| `work\SPEC-NATIVE-INTEGRATION.md:17-20` | "RE the vanilla **pigeon coop → interact → little cutscene → popup offers mission with exposition → accept/reject** system"; "To RE (UNVERIFIED): pigeon coop entity/interaction (UI request emitter, `0x1C` menu requests, `MenuManager` slots 2/14/23), contract offer generation/cutscene/popup/accept/reject functions & data, mission objectives/exposition strings, whether repeatable generation is possible offline SP without breaking the game's own save/progress"; our build has own seeded offers only, `engine_reward_written:0` | **UNPROVEN** |
| `work\phase3\FEATURE-DESIGN.md:75-93` | our own O4 Rumor Mill / Infinite Contracts spec (`assassinate|hunt|survive`, `Contracts_Seed=4242`, `Contracts_Offers=3`, sidecar `contracts.offers[]`, `engine_reward_written:0`) — own feature | STATIC CLAIM (design) |
| `work\recon-2026-12-20.md:69,93` | "procedural contracts" / "contracts" listed as **not mentioned anywhere in KB** | **KB has ZERO prior evidence** |

### 3.2 Static claims / anchors (STATIC CLAIM)

| Claim ID / source | Addresses / names | Claim summary |
|---|---|---|
| `strings.tsv` L87778-87779 | `ShowPigeonCoopMenuEventSeed 0x02686788`; `ShowPigeonCoopMenuEvent 0x026867A4` (SP) | the only "pigeon" strings found in `strings.tsv` (2 rows) |
| `strings.tsv` L90815-91289, L92938-92939 | `AssassinContractMenuOperatorData 0x026D7D2C`; `AssassinContractMenuOperator 0x026D7D50`; `ActionAssassinContractFail 0x026E21CC`; `AssassinContractData 0x0271D4E8`; `AssassinContractManager 0x0271D500` | SP contract strings exist (no function/body claim in this pass) |
| `known.py Pigeon` | classes: **0 rows**; hash dict: `0x89EC412E Pigeon` (crc32), `0xD13E82A5 AAE_InteractWithPigeonCoup` (contains) | only hash names + 2 SP event strings exist in KB/tools |
| `known.py Contract` | AssassinContractManager/NavalContractManager/MenuOperator/ActionAssassinContractFail class rows (see §1.3) | descriptor-level only |
| M18-019 | (no address) | **UNVERIFIED/negative**: "assassin-contract runtime state [is] not localized" |
| M18-018 | SP "HuntingManagerSaveData" 0x026AA140 etc. | hunting is wildlife hunting, not contracts |
| M13-009 | ctor `sub_FF7100` 0x1C-byte menu request object (table `off_268A294`, defaults at +8/+0xC/+0x10, arg vector +0x14) | STATIC CLAIM; **VERIFIED IN IDA** (HUD-RE-PHASE0 §3) |
| M13-010 | `sub_FA5B40` request emitter; `sub_FAC4F0`; alloc `sub_FA2180`; enqueue `sub_649FE0(req, sub_6E5470())` | STATIC CLAIM; **VERIFIED IN IDA** |
| M13-011 | MenuManager vt `0x0268D2E8` slot 23 → `0x01030E70`, slot 14 → `0x01034AC0`, slot 2 → `0x01037810`, slot 3 → `0x01040A40`, slot 0 → `0x01040300` (auto-name overlay, exact_vtable_slot) | STATIC CLAIM; **NOT CHECKED in HUD-RE-PHASE0** (§3 row "NOT CHECKED"); role semantics UNPROVEN |
| M13-022 / M13-023 | MenuManager slot 14 `sub_1034AC0` publishes singleton `dword_4DE4D34`, registers callbacks; slot 23 `sub_1030E70` menu frame tick | STATIC CLAIM |
| `recon-2026-12-20.md:75`, `reads-summary.md:334-340` | `MenuManager` slots 2/14/23 `0x1037810`/`0x1034AC0`/`0x1030E70`; Adapter C fallback list | STATIC LEAD |

---

## 4. LB assassin call (call assassins / recruit / follower / escort)

### 4.1 Project requirement + honest status

| File:line | Exact claim/name | Status |
|---|---|---|
| `work\SPEC-NATIVE-INTEGRATION.md:25-26` | "To RE (UNVERIFIED): does vanilla AC4 SP have a 'call assassins'/recruit group ability (LB binding, input/pad hook, `HT_PAD`), assassin archetype/spawn/follow/protect/dismiss APIs, region-ownership gating, thread-safety; controller vs keyboard mapping. Our plugin's existing pad/hook framework (`hooks.cpp`, `HT_PAD`, P2 clone route) is a starting lead only." | **UNPROVEN** |
| `work\recon-2026-12-20.md:69,93` | "recruitment/companions" / "AI perception control ... " nothing in KB; spawning a chosen different character NOT proven (only mission/domino spawners honour chosen character) | **KB has ZERO prior evidence** for LB call-assassin |
| M18-009 (claims-M18.tsv) | (no address) | **UNVERIFIED/negative**: recruit/assassination recruitment flows, tavern recruit actions, companion behaviour not localized; "no verified runtime chain" |
| `strings.tsv` "Call Assassin" / "Brotherhood" | 0 hits each (case-insensitive, first 6; class/string-name index only) | no name-level evidence |
| `strings.tsv` "assassin" (from function_strings/index) | only `assassin.sav` profile file, `BhvAssassin` (M07-027), MP `best_session_assassinate`/`gamemode_assassinate` | no recruit/call-assassin API names |

### 4.2 Adjacent static anchors (NOT the LB feature; STATIC CLAIM / prior KB)

| Source | Addresses / names | Claim |
|---|---|---|
| `work\phase3\FEATURE-DESIGN.md:95-99` + `work\STATUS.md:7` | own Empire "Brotherhood" layer (territories/influence/effect multipliers only; no followers/AI; `Empire_BrotherhoodHeatDecayMult`, `Empire_BrotherhoodRewardMult`) | own feature, not vanilla follower |
| `work\SPEC-NATIVE-INTEGRATION.md:30-32`, `work\phase1\reads-summary.md:334-340` | P5 Adapter C HUD/Flash candidates (`0x45C130`, `0x4545A0`/`0x649FE0`, `0x1505D90`/`0x14F16D0`, `0x17F7F00`/`0xFAA350`, `MenuManager` slots, `FireData 0xAF43CA83`/ci `0x027BE960`, `0xFF7100`/`0xFA2180`, `localization.lang`) | static leads, Adapter C |
| `work\phase1\probe-targets.md:25` (SYN-050, M03-034, M12-017, M03-030) | P2-1 clone route: `World::GetCurrentWorld 0x0054D4D0`; `world->GetPlayer 0x0070E810`; selector `*(void**)0x04DEEF90`; `DuplicationManager::Begin 0x00A2D5A0`; `selector->Duplicate 0x007A3BD0`; `DuplicationManager::End 0x00A2F320`; `builder->BuildEntityWithSelector 0x005FAC00`; `world->AddEntity 0x0070E860`; `world->RemoveEntity 0x0070E880` | STATIC CLAIM (prior KB / Code-RE VERIFIED-BINARY) |
| `work\phase1\probe-targets.md:26` | pad hook `PlayerPadManager_GetUnusedPadID 0x00744CF0` (M16-012), setter `0x00734500` (M16-013), registration caller `0x018317F0` | STATIC CLAIM |
| `work\phase1\probe-targets.md:27-28` | spawning specs `SpawningSpecification ci 0x0275C168`; `SpawnCharacterParams ci 0x02A191A0`; `SpawnShipParams ci 0x02A4A208`; `FightSettings ci 0x02937268` (vt `0x026B5E20`, size `0x808`, factory `0x01383310`, class id `0xC8661671`; offsets +1528, +1592, ... +2003/+2006/+2007, +1604, +1960/+2029/+2030); `WeaponComponent ci 0x02A5E178` size `0x80` | STATIC CLAIM (M07-001, M07-025, M08-003) |
| `claims-M08.tsv` M08-046 / M08-007 | `WeaponComponent` ci `0x02A5E178` vt `0x027106A8` size `0x80` base EquippableComponent; weapon getter `0x019C55B0`; `0x019CED10` ranged props; `0x019CEAE0` clone | STATIC CLAIM |
| `claims-M16.tsv` M16-004/M16-011/M16-012/M16-013/M16-046 | pad/device manager `sub_A0CF40` (DirectInput names L"KeyboardMouse2" etc.); `PlayerPadManager_GetUnusedPadID`; control state machine/input buffering NOT localized | STATIC CLAIM / gap |
| `recon-2026-12-20.md:72` | `ActionFactionStatus 0x01865790` (relation arrays +0x14/+0xC); `ActionNavalCrew 0x0197B110`; `ActionCrewSong 0x01652370` | closest "brotherhood/faction" anchors (no recruit claims) |

---

## 5. Native HUD (framework + P5 Adapter C candidates + verification status)

### 5.1 S-M13 claims (`claims-M13.tsv` / `PLAN.md:40` / `reads-summary.md:334-340`)

| Claim ID | Addresses / names | Status in HUD-RE-PHASE0 (`work\phase4\hud-re\HUD-RE-PHASE0.md` §3) |
|---|---|---|
| M13-001 | MenuManager id `0x99712CA9`, ci `0x028A8048`, vt `0x0268D2E8`, size `0xC50`, factory `0x01040A30`; HUDModuleComponent id `0x5028334A`, ci `0x029917B8`, vt `0x026CF9C8`, size `0x58`, factory `0x01514820` | MenuManager descriptor **VERIFIED IN IDA** (HUD-RE-PHASE0:120: ci `0x028A8048`, name `0x0268A748`, id `0x99712CA9`, base `0xEED18A51`, size `0xC50`, factory `0x01040A30`); HUDModuleComponent ci/ct `0x1505D90` **VERIFIED** (lines 116, 136) |
| M13-002 | `FireData` id `0xAF43CA83`, ci `0x027BE960`, vt `0x01E73360`, size `0x68`, factory `0x00801720`; prior-art T-004 UI/Flash resource | **VERIFIED IN IDA (descriptor only)** (HUD-RE-PHASE0:121); SWF/UEF decode/load **UNPROVEN** |
| M13-003 | HUDModuleComponent base ctor `sub_1505D90` (+0x34 slot field init 64, +0x38=0, +0x44 `off_26CF8C0`, +0x48, +0x4C=0, +0x50=2, +0x54=0x100; calls `sub_7FC660`, `sub_A062A0(0)`) | **VERIFIED IN IDA** (HUD-RE-PHASE0:116) |
| M13-004 | init `sub_14F16D0` registers widget via `sub_133FC60` (byte +0x38 set) / `sub_1343390` (clear); +0x48=self, +0x4C=`sub_14E6750`; feature bit test | **VERIFIED IN IDA + new finding: global manager `dword_4DE3788`** (HUD-RE-PHASE0:117) |
| M13-005 | 64-entry slot table `sub_1343390`/`sub_133FC60`; `sub_133FD00(slot)`; writes 28 at `*(this+211)`; per-slot vector at `this+2*a3+64` | **VERIFIED IN IDA** (HUD-RE-PHASE0:118, 133) |
| M13-007/008 | SP embedded Flash/AS2 runtime: `"http://www.macromedia.com/support/flashplayer/sys/"` `0x025BA900`, `"flash.geom.ColorTransform"` `0x025BEE54`, `"trackAsMenu"`, `"FSCommand:showmenu"`; sub_AE1330/sub_B31EA0/sub_AFF2B0; no Scaleform string | STATIC CLAIM (not re-checked in HUD-RE-PHASE0) |
| M13-009 | 0x1C-byte menu request ctor `sub_FF7100` (calls `sub_5F0190`, table `off_268A294`, host menu class id `-557781975`=`0xDEC0EC29` at +8, `-1` at +0xC, 0 at +0x10, arg vector +0x14) | **VERIFIED IN IDA** (HUD-RE-PHASE0:122) |
| M13-010 | `sub_FA5B40` emitter (`sub_FA2180()` then +8=`0x34771A5A`, `sub_649FE0(req, sub_6E5470())`); `sub_FAC4F0` emitter | **VERIFIED IN IDA** (HUD-RE-PHASE0:124) |
| M13-011 | MenuManager vtable slots: 23→`0x01030E70`, 14→`0x01034AC0`, 2→`0x01037810`, 3→`0x01040A40`, 0→`0x01040300` | **NOT CHECKED** in HUD-RE-PHASE0:120 (slot-role semantics 2/14/23 UNVERIFIED) |
| M13-012 | MenuManager singleton service; MP ci `0x01864198` size `0x1A8` | not checked |
| M13-014 | HUD widget event callback `sub_14E6750` (event id at msg+8 vs this+0x50; calls vt slot 47 = vtable+188) | statistic only (referenced HUD-RE-PHASE0:117) |
| M13-015 | HudReticuleFireComponent tick `sub_17F7F00` (clamps +0x74/+0x78 to [0.1,0.9], base `sub_14E6740`, Flash handle `sub_7FC6E0(&off_26F7B90, this+136)`) | **VERIFIED IN IDA as HUD widget tick** (HUD-RE-PHASE0:119) |
| M13-017/018 | HudStopFightComponent init `sub_1847400`; HUDModuleComponent base slot 19 `sub_7F3820` forwards to vt+76 of object `*(this+0x28)` | not re-checked |
| M13-021 | Mission*UIEvent class rows (MissionStateActivateUIEvent ci `0x02ABB8F0` vt `0x0272BB20` size 0x10 factory `0x01C5D2F0`, etc.) | not re-checked |
| M13-022/023 | MenuManager slot 14 `sub_1034AC0`; slot 23 `sub_1030E70` | not checked |
| `PLAN.md:40` | S-M13 author self-PASS; 52 claims = 47 VERIFIED-BINARY + 5 UNVERIFIED; gaps: live seam safety untested, FireData→SWF linkage lead only, SP HUD health/ammo/minimap unverified; **M13-044**: runtime safety/thread-safety of UI overrides UNVERIFIED | **M13-044 STILL UNVERIFIED** (HUD-RE-PHASE0:128; STATIC only; queue +0x64 has no lock → main/UI-thread-only mandatory but RUNTIME-UNVERIFIED) |

### 5.2 P5 Adapter C candidate verification table (from HUD-RE-PHASE0 §3, lines 109–129)

| Candidate | HUD-RE-PHASE0 verdict | Evidence note |
|---|---|---|
| UI event pump `0x45C130` | **VERIFIED IN IDA (thunk only)** | `sub_45C130`: `mov ecx, dword_2ABEAC4; jmp loc_455AC0`; body not audited (line 111). Later live P5c-v1-1: multi-thread engine step-pool callback (~19 TIDs) — **NOT safe UI/Flash anchor** (`work\STATUS.md:15`; `work\phase4\hud-re\P5C-READINESS-ANALYSIS.md:12`) |
| Listener `0x796370` | **VERIFIED IN IDA** | lock `unk_2AC36B0`, virtual key, map insert (line 112) |
| Multicast `0x796470` | **VERIFIED IN IDA (exists/loop)** | full body not line-audited (line 113) |
| `dword_2ABEAC4` via `0x450EA0` | **VERIFIED IN IDA** | queue object constructed 0x48 B (line 114) |
| Enqueue `0x4545A0` / `0x649FE0` | **VERIFIED IN IDA** | `sub_649FE0(this,a2)=sub_4545A0(this,a2)`; lock `this+8`; append 4-byte entry (HUD-RE-PHASE0:115) — note HUD-RE-PHASE0:224 later describes 3-arg `sub_4545A0(queue,event,ctx)`; argument flow not fully traced |
| `HUDModuleComponent` ctor `0x1505D90` | **VERIFIED IN IDA** | line 116 |
| `HUDModuleComponent` init `0x14F16D0` | **VERIFIED IN IDA + new finding** | manager `dword_4DE3788`, `sub_1343390`/`sub_133FC60`, feature mask `dword_4DEEDDC+88` (line 117) |
| 64-slot table `sub_133FC60`/`sub_1343390` | **VERIFIED IN IDA** | bound 64 hard-coded (line 118) |
| Ticks `0x17F7F00` / `0xFAA350` | **VERIFIED IN IDA (as HUD widget ticks, not base HUDModuleComponent ticks)** | `0x17F7F00` clamps/positions; `0xFAA350` (HudPresentFeedback) builds event `sub_FA3770`, dispatches `sub_649FE0(event, sub_6E5470())` (line 119) |
| `MenuManager` slots 2/14/23 | **NOT CHECKED** (HUD-RE-PHASE0:120) | only descriptor verified |
| `FireData` id `0xAF43CA83`, ci `0x027BE960` | **VERIFIED IN IDA (descriptor only)** | line 121; factory `0x00801720`; SWF/UEF decode/load **UNPROVEN** |
| 0x1C-byte requests `0xFF7100` / `0xFA2180` | **VERIFIED IN IDA** | line 122; `sub_FA2180` lock `unk_2AC1FCC`, appends to `dword_2AC1FBC`/count `word_2AC1FC2` |
| `localization.lang` | **VERIFIED IN IDA** | `sub_48B6A0`; `sub_481A00` returns `"localization_%u_dlc.lang"` (line 123) |
| `sub_FA5B40` / `sub_FAC4F0` | **VERIFIED IN IDA** | line 124 |
| FireData is UI/Flash resource class; SP HUD elements not among verified fire-components | **PARTIAL / UNPROVEN** | line 126 |
| `HudPresentFeedback` ci `0x028916B8`, vt `0x02683AC0`, size `0x88`, factory `0x00FC1300` | **VERIFIED IN IDA** | line 127 |
| M13-044 runtime/thread-safety of UI overrides | **STILL UNVERIFIED** | line 128 |

### 5.3 Native HUD main candidate + live status (STATIC + LIVE prior)

| Source | Exact content | Status |
|---|---|---|
| HUD-RE-PHASE0.md:14, 50–66, 139–151 | `HudMessageComponent` best candidate: ci `0x02909D50`, id `0xA4B32F01`, base `0x5028334A`, size `0x90`, factory `0x012B1870` → ctor `0x012AF6A0`, vtable `off_26A95E8`, listener vtable `off_26A9108`, slot `+0x34=0x1D` (29); handler `sub_12AD960`, append `sub_12A9920`, update `sub_12AD750` (vt slot 29 at +0x74), tick `sub_12AD870`; queue vector `+0x64`, 12-byte entries `{wstr,+4 float dur,+8 byte flag}`; `setText` via `sub_59E9C0`; `HudMessageEvent` 0x1C bytes (ci `0x0289DD68`, ctor `0x00FE4B00`, +0x08 text, +0x0C duration, +0x10 loc id `-1`=raw text, +0x18 interrupt) | **CONFIRMED static** (IDA) but emitter/slot-29 caller/listener-registration **NOT FOUND/UNPROVEN** |
| HUD-RE-PHASE0.md:201–234 | Phase 1: no `HudMessageEvent` emitter (`xrefs_to(0x00FE4B00)=0`), no `sub_796370(comp+0x58)` registration in 529 call sites, no slot-29 caller among 73 `sub_1311470` callers (no 29, no 24) | **UNPROVEN** |
| HUD-RE-PHASE0.md:68–72 | `HudNotificationBarFireComponent` slot 50 (ci `0x0289B6A8`, factory `0x00FFA920`) — destination/objective bar, **REJECTED** for generic notification | VERIFIED IN IDA (in report) |
| HUD-RE-PHASE0.md:74–78 | `HudMessagesWidgetFireComponent` slot 55 (ci `0x02A4B088`, factory `0x01985290`) — LEAD ONLY | UNPROVEN purpose |
| HUD-RE-PHASE0.md:80–83 | `NotificationsComponent` (ci `0x0289AE88`, factory `0x00FFB4A0`) — LEAD ONLY | UNPROVEN |
| HUD-RE-PHASE0.md:85–90, 153–162 | `CriticalMessageComponent` slot 24 (ci `0x02A5E718`, id `0x062D8635`, size `0x100`, factory `0x019E20F0` → ctor `sub_19DE280`, vtable `off_2710788`, `sub_19F3D10` calls `sub_FB3820(L"setMessage", wstr)`, `sub_19F3DD0` queue show, tick `sub_19F82C0`) — CONFIRMED static fallback | static confirmed; handlers not registered in located code (HUD-RE-PHASE0:204) |
| `work\STATUS.md:15` (live P5c-v1-1) | **FAIL readiness**: state 6 hidden; 0 overlay/feature events; "slot29 exists live (0x2BC94440, vtbl 0x026A95E8, listener 0x026A9108, wrapper(+0x1C)=0xFCFAAB6C, state(+8)=6 hidden); 0x0045C130 is a multi-thread engine step-pool callback (~19 TIDs) NOT a safe UI thread; ... native HUD text via slot 29 = UNPROVEN/BLOCKED" | **LIVE (prior)** |
| `work\phase4\hud-re\P5C-READINESS-ANALYSIS.md:10-12` | `inst+0x08` = base HUDModuleComponent lifecycle state; state 6 = hidden; `+0x1C` = `wchar_t*` target-name/script-object pointer (not opaque wrapper); `0x0045C130` NOT safe UI-thread anchor (engine step `Engine::StepDispatchEvents`) | STATIC analysis + LIVE prior |
| `work\phase4\hud-re\P5C-UI-ANCHOR-ANALYSIS.md:11-13` | no show/hide caller of slot 29 located; no statically proven main/UI/Flash-thread anchor; direct `sub_12AD960`+`sub_12AD750` from `0x45C130` not statically supported; v2 should be read-only diagnostic | UNPROVEN |
| `work\SPEC-NATIVE-INTEGRATION.md:31-32` | HUD summary: slot 29 exists live but state 6; `0x45C130` not safe UI/Flash-thread anchor; no direct callers; event-queue route unproven; MenuManager slots 2/14/23, FireData SWF decode unchecked | summary |
| `work\phase4\hud-re\IMPLEMENTATION-NOTES.md:39,63` | worker never calls engine/Flash; hook thread does readiness+direct calls; risks: slot 29/wrapper unproven; `CriticalMessageComponent`, `MenuManager` slots, `FireData` path deferred | implementation notes |
| `work\RUN-PREFS.md:8` | before release notices must be rendered through native game HUD/UI layer (S-M13 seams); no unverified native-UI call may ship without static byte verification + live PASS oracle (incl. M13-044) | policy |
| `work\phase3\FEATURE-DESIGN.md:21,24` | P4 read-only HUD correlation via `0x04DECBE0` -> `notoriety_dword_4DECBE0`/`value_raw` (+377/+569/+572, ent_count u16 +262, ent_array +256) | P4 -v3 pending |
| `work\phase4\hud-re\P5C-PROBE-DESIGN.md:31,52,69,170,178,234` | queue ptr `0x02ABEAC4` (`dword_2ABEAC4`); `0x0014F16D0` bytes `56 8B F1 E8 88 60 30 FF 80 7E 38 00 74 12 8B 46`; `sub_801560(inst, L"Ca", 3, {[inst+0x1C], L"setText", wstr})`, `L"Ca"` at `0x1E53120`; no locks on queue/Flash bridge | STATIC design |

---

## 6. Systems with ZERO prior evidence (explicit negatives)

All negatives below are **METHOD-LIMITED** (searched the files in §0 with the terms listed; a "no hits" does not prove absence from the binary or `.forge` localization data).

| Requested system | Verdict | METHOD | COVERED | NAMES |
|---|---|---|---|---|
| **LB assassin call** (vanilla call-assassins / recruit / follower / escort ability, LB binding) | **No direct hits.** No KB claim, no class/function address, no string for the ability. Only adjacent anchors exist (§4.2: pad hook `0x00744CF0`, P2 clone route, `ActionFactionStatus`/`ActionNavalCrew`/`ActionCrewSong`, `FightSettings`, `WeaponComponent`) and M18-009's UNVERIFIED negative on recruit/companion flows. | `strings.tsv` Select-String 'Call Assassin'/'Brotherhood' (0 hits each); claims TSV regex over all M*.tsv; known.py not run for 'Brotherhood' (not verified); grep over living-caribbean work | `index\wp3\strings.tsv`, `claims-M*.tsv`, `work\**`, `PLAN.md`, `MODULES.md` | `call assassin`, `Brotherhood`, `recruit`, `follower`, `escort`, `companion`, `HT_PAD`, `LB` (no string/claim hit), `ActionFactionStatus 0x01865790`, `ActionNavalCrew 0x0197B110`, `ActionCrewSong 0x01652370` |
| **Bounty hunters** (vanilla bounty-hunter archetype / spawn / dispatch tied to notoriety, special witness NPC, silent-kill condition) | **No dedicated evidence.** Only notoriety subsystem anchors (ActionNotoriety `0x127F100`/`0x1148EE0`, `dword_4DECBE0`, NotorietyComponent/Logic descriptors, `ModifyNotorietyWantedHunterSpawningRateAction` string `0x02698C50`), witness event strings (SP `WitnessEvent*`/`CSrvWitnessPropagation`), alert predicates (`0x01013BA0`, `0x013DD550`), and `dword_4DEEDD0` hunting (wildlife, `sub_1800540`). No claim localizes a bounty-hunter archetype, spawn path, or silent-kill condition; M18-019 explicitly says hunter spawn rate is unlocalized; known.py "Bounty" = 0 classes. SPEC:8-9 labels both user claims **leads, not evidence**. | known.py `Bounty` (0 class rows; only hash dict `0x941229B6 Bounty`, `0x1F7950A4 AAE_WorldLogic_PlayerMaxBounty`); `strings.tsv` 'Bounty' (only MP `TagTickBountyScore 0x013DC02C`); claims M09/M18 regex; work grep | `index\wp3\strings.tsv`, `wp3\class_info_index.tsv` (via known.py), `claims-M07/M09/M18.tsv`, `work\**` | `bounty`, `hunter`, `notoriety`, `witness`, `alert`, `CSLineOfSight`, `silent kill`, `stealth` |
| **Pigeon-coop assassin contracts** (pigeon coop interaction → cutscene → popup offer → accept/reject flow + mission generation) | **Runtime flow: no hits.** Only name/descriptor anchors: 2 SP event strings `ShowPigeonCoopMenuEventSeed 0x02686788`, `ShowPigeonCoopMenuEvent 0x026867A4`; hash dict `0x89EC412E Pigeon`, `0xD13E82A5 AAE_InteractWithPigeonCoup`; contract classes `AssassinContractManager`/`AssassinContractMenuOperator`/`AssassinContractData`/`ActionAssassinContractFail`; MenuManager slot candidates (M13-011, HUD-RE "NOT CHECKED"); M18-019 says assassin-contract runtime state is unlocalized. `known.py Pigeon` = 0 class rows. | known.py `Pigeon`/`Contract`; `strings.tsv` 'pigeon'/'AssassinContract' (2 / 5 SP rows); claims M13/M18 regex; work grep | `index\wp3\strings.tsv`, known.py class+hash catalogs, `claims-M13/M18.tsv`, `work\**` | `pigeon`, `pidgeon`, `ShowPigeonCoopMenuEvent`, `AssassinContract*`, `MenuManager slots 2/14/23`, `mission offer`, `popup`, `cutscene`, `contract offer` (no hits for cutscene/popup/offer logic) |
| **Naval / boarding "Add to Navy" + fleet/captain Nemesis** | **Boarding/fleet/captain runtime: no hits; descriptor-level anchors only.** "Add to Navy" text = 0 hits in `strings.tsv` (localization in `.forge` not searched); no claim covers boarding-option UI/event flow, "add to navy" action, ship sink/despawn signals, captain template/archetype fields, or fleet scaling — M10-071/072 explicitly UNVERIFIED. Anchors: NavalBoardingSettings/Params (M10-051), ActionShipBoardable `0x014E4A50`/`0x014E4A90` (M10-057), NavalConvoyManager (M10-043), `FleetManagementFireComponent`/`FleetMetagameFireComponent`/`FleetPlunderFireComponent`/`FleetRouteDescriptor`/`FleetCollectible` (known.py), `FleetProtocol` `sub_9D9DF0` (M18-022), `NavalContractManager`/`NavalContractMenuOperator` (known.py/strings). Our own Nemesis Captains feature is a land-MVP sidecar design only (SPEC:13). | `strings.tsv` Select-String 'Add to Navy' (0 hits); known.py `Fleet`/`Contract`; claims M10/M18/M05 regex; work grep | `index\wp3\strings.tsv`, known.py, `claims-M10/M18.tsv` + `claims-parkour.tsv`, `work\**` | `Add to Navy`, `boarding`, `board`, `navy`, `fleet`, `captain`, `NavalBoarding*`, `ActionShipBoardable`, `NavalConvoyManager`, `FleetProtocol`, `Nemesis_ShipVariant` |
| **Native HUD** | **Has prior evidence** (not zero): HUD-RE-PHASE0 static IDA verification + Phase 1 deep-dive + P5c-v1-1 live FAIL readiness; see §5. Still UNPROVEN: emitter/trigger wiring for slot 29, safe UI/Flash thread anchor, MenuManager slot roles, FireData SWF decode/load, M13-044 runtime/thread-safety. |  |  |  |

---

## 7. Compact verification table

| System | Candidate addresses / names | Source file:line | Verification status |
|---|---|---|---|
| Bounty hunters / notoriety | ActionNotoriety `sub_127F100`, ActionEnableNotorietySystem `sub_1148EE0`, singleton `dword_4DECBE0`, NotorietyComponent ci `0x02900418`, NotorietyLogic ci `0x029502E0`, `ModifyNotorietyWantedHunterSpawningRateAction` str `0x02698C50`, `CSrvWitnessPropagation` str `0x026AFC60`, `WitnessEvent` str `0x026E1C50`, AI_AlertState `0x01013BA0`/`0x013DD550`, hunting `sub_1800540`/`dword_4DEEDD0` | `claims-M18.tsv` M18-001/002/007/008/015/019; `claims-M09.tsv` M09-032/033; `claims-M07.tsv` M07-028/029; `index\wp3\strings.tsv` L88510/L87931/L89076-L91233; `work\recon-2026-12-20.md:72,93`; `work\SPEC-NATIVE-INTEGRATION.md:6-9` | STATIC CLAIM (Code-RE VERIFIED-BINARY) / hunter spawn + witness/silent-kill **UNPROVEN** / no dedicated KB evidence |
| Naval ship / boarding / fleet captains | NavalBoardingSettings ci `0x0294FAA0` id `0xDDDD6CB3`, NavalBoardingParams ci `0x028FECD8`, ActionShipBoardable `0x014E4A50`/`0x014E4A90`, NavalConvoyManager ci `0x028A6928`, CLBoarding* ci `0x02A5C438`/`0x029F64F8`/`0x02A2D600`, Fleet* components (known.py), `sub_9D9DF0` FleetProtocol StartSession, NavalContractManager ci `0x02A7A078` | `claims-M10.tsv` M10-043/051/057/059/071-074; `claims-parkour.tsv:56` SM05-Q6-07; `claims-M18.tsv` M18-022/026; `known.py Fleet/Contract` output; `work\SPEC-NATIVE-INTEGRATION.md:12-15` | STATIC CLAIM (descriptors/slots) / runtime boarding/fleet/captain/"Add to Navy" flow **UNPROVEN**; "Add to Navy" 0 hits in strings.tsv |
| Pigeon-coop assassin contracts | `ShowPigeonCoopMenuEventSeed 0x02686788`, `ShowPigeonCoopMenuEvent 0x026867A4`, `AssassinContractManager` (desc `0x02A874A0`, id 2079151872), `AssassinContractMenuOperator` (desc `0x029B12D8`), `ActionAssassinContractFail` (desc `0x029D4F70`), `Pigeon 0x89EC412E`, `AAE_InteractWithPigeonCoup 0xD13E82A5`, MenuManager slots 2/14/23 (`0x01037810`/`0x01034AC0`/`0x01030E70`), 0x1C requests `0xFF7100`/`0xFA2180` | `index\wp3\strings.tsv` L87778-87779, L90815-L92939; `known.py Pigeon/Contract`; `claims-M13.tsv` M13-009/010/011/022/023; `claims-M18.tsv` M18-019; `work\SPEC-NATIVE-INTEGRATION.md:17-20`; `HUD-RE-PHASE0.md:122,124` | STATIC CLAIM / name-level only; request ctor/alloc **VERIFIED IN IDA** (HUD-RE-PHASE0 §3); MenuManager slots **NOT CHECKED**; full pigeon-coop offer/cutscene/popup flow **UNPROVEN** |
| LB assassin call | no vanilla address/name; adjacent: `PlayerPadManager_GetUnusedPadID 0x00744CF0`, pad setter `0x00734500`, clone route `0x00A2D5A0`/`0x007A3BD0`/`0x005FAC00`/`0x0070E860`/`0x0070E880`/`0x0054D4D0`/`0x0070E810`, `FightSettings ci 0x02937268`, `WeaponComponent ci 0x02A5E178` | `work\SPEC-NATIVE-INTEGRATION.md:25-26`; `work\phase1\probe-targets.md:25-28`; `claims-M16.tsv` M16-004/011/012/013/046; `claims-M08.tsv` M08-046; `claims-M18.tsv` M18-009; `work\recon-2026-12-20.md:69,93` | **UNPROVEN / no hits** (`Call Assassin`/`Brotherhood` 0 strings; M18-009 UNVERIFIED negative); adjacent anchors STATIC CLAIM |
| Native HUD (P5 Adapter C) | `0x45C130` pump, `0x796370`/`0x796470`, `dword_2ABEAC4`/`0x450EA0`, `0x4545A0`/`0x649FE0`, `0x1505D90`/`0x14F16D0`, `dword_4DE3788`, `0x17F7F00`/`0xFAA350`, `MenuManager` slots 2/14/23 (NOT CHECKED), `FireData` id `0xAF43CA83` ci `0x027BE960` (descriptor only; SWF decode UNPROVEN), `0xFF7100`/`0xFA2180` (VERIFIED), `localization.lang` (VERIFIED), `HudPresentFeedback` ci `0x028916B8` (VERIFIED), `HudMessageComponent` slot 29 ci `0x02909D50` ctor `0x012AF6A0` handler `0x12AD960` update `0x12AD750` tick `0x12AD870` vtable `0x026A95E8`/`0x026A9108`, `CriticalMessageComponent` slot 24 ci `0x02A5E718` ctor `0x19DE280` | `work\phase4\hud-re\HUD-RE-PHASE0.md:14-19,109-129,201-234`; `claims-M13.tsv` M13-001..M13-023; `work\phase1\reads-summary.md:334-340`; `work\STATUS.md:15`; `work\phase4\hud-re\P5C-READINESS-ANALYSIS.md:10-12`; `P5C-UI-ANCHOR-ANALYSIS.md:11-13`; `P5C-PROBE-DESIGN.md:31,52,69,178` | Most Adapter C candidates **VERIFIED IN IDA** (HUD-RE-PHASE0 §3) except MenuManager slots (**NOT CHECKED**); FireData SWF decode **UNPROVEN**; M13-044 runtime/thread-safety **UNVERIFIED**; slot 29 static wiring/emitter **UNPROVEN**; live P5c-v1-1 **FAIL readiness** (state 6 hidden; hook multi-TID unsafe) |

---

## 8. Other files checked (notes)

- `work\phase4\hud-re\` file list: `HUD-RE-PHASE0.md`, `IMPLEMENTATION-NOTES.md`, `P5C-CARD-DRAFT.md`, `P5C-PROBE-DESIGN.md`, `P5C-READINESS-ANALYSIS.md`, `P5C-UI-ANCHOR-ANALYSIS.md`.
- `D:\AC4-RE\clone-final\repo\src\windowed.cpp` (4523 B): windowed/borderless only (`RVA_CreateWindowStyle 0x65A0`, `CreateWindowExA` style replace). `scimitarCommandLineOptions.h` (7714 B): `m_InitializeWindowsThread` etc.; no gameplay/HUD/entity keywords.
- `D:\AC4-RE\ac4tweaker\`: only `hashes\`, `ida\`, `related\`, `scripts\`, `AC4TWEAKER.md`, `README.md` — not opened (time-box); `known.py` already consumes its 820k hash dictionary.
- `bf-coop\ops\EVIDENCE-INDEX.md`: index rows only — `boarding-trigger.md` (L57, CURRENT), `guard-and-exception-policy.md` (L90), `hud-marker-seam.md` (L96), `stealth-feasibility.md` (L168); `RULES-RE.md:10` cautions that silent-empty results from xref tooling were misread as "no caller" (relevant to any "no hits" negative above). Files themselves not read.
