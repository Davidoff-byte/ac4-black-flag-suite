# mission-save.md — mission / Domino / save

**Question:** is mission state a coherent, inspectable machine — and is it per-save-slot state that a
second player could be coherently written into? Or is mission co-op structurally impossible?

**Answer so far:** mission state is a **Domino graph** (`Engine::DominoStep`, `DominoTargetTracker`,
per-node `Mission*SaveData` objects) owned by `Ai::Mission::MissionManager`, and every piece of it
serialises through named save-data classes. That is the best news in this whole survey: mission
progress is *data*, not scattered booleans, so "one shared mission, two players" is at least
representable. The risk is that mission conditions are evaluated against **one** player handle.

## Key evidence (verbatim)

```
FUN_00632BF0  part_00025.c:11671  "::Ai::Mission::MissionManager::Init"
FUN_00633480  part_00025.c:12142  "::Ai::MissionManager::Update"
FUN_00470B00  part_00005.c:12178  "DominoStep" / "Engine::DominoStep"
FUN_007211C0  part_00036.c:16104  "DominoTargetTracker"
FUN_0051AF60  part_00013.c:4328   "Invalid Domino Entity %s. Entity must either be INSIDE ..."
FUN_0043D1B0  part_00003.c:8678   "::Engine::SaveGame::SaveToFile"
FUN_00447DB0  part_00003.c:15439  "SaveGameManagerBackgroundThread"
FUN_009924A0  part_00060.c:10319  "missionState", "missionConstaints", "missionConstaintValues",
                                  "SecondsPlayedCurrentMainMission"
```

`FUN_00633480` (MissionManager::Update) calls, in order:

```
FUN_00632C80, FUN_0062FD50, FUN_0062FA10, FUN_0062F8E0, FUN_00623AA0
```

Save-data class family (each is a distinct serialiser):

```
FUN_007896B0  part_00041.c:14140  "MissionSaveData"
FUN_00785BC0  part_00041.c:11051  "MissionHistory"
FUN_00785A10  part_00041.c:10975  "MissionGroupSaveData"
FUN_00778510  part_00040.c:15938  "MissionConditionSaveData"
FUN_007785B0  part_00040.c:15974  "MissionStepSaveData"
FUN_00789440  part_00041.c:14039  "MissionConstraintSaveData"
```

`FUN_009924A0` / `FUN_00995C70` are the JSON/save-key serialisers (`missionState`,
`missionConstaints`, `missionConstaintValues`) — the exact keys a co-op harness would have to keep in
sync.

## Candidates

| # | Address | Name | File:line | Why | Conf |
|---|---|---|---|---|---|
| 1 | `0x00633480` | FUN_00633480 | part_00025.c:12142 | `Ai::MissionManager::Update` — the mission tick; 5 callees, whole mission graph advances here | 3 |
| 2 | `0x00632BF0` | FUN_00632bf0 | part_00025.c:11671 | `::Ai::Mission::MissionManager::Init` | 3 |
| 3 | `0x00632C80` | FUN_00632c80 | part_00025.c | First callee of the mission tick — likely condition evaluation | 2 |
| 4 | `0x0062FD50` | FUN_0062fd50 | part_00025.c | Mission tick callee | 1 |
| 5 | `0x0062FA10` | FUN_0062fa10 | part_00025.c | Mission tick callee | 1 |
| 6 | `0x0062F8E0` | FUN_0062f8e0 | part_00025.c | Mission tick callee | 1 |
| 7 | `0x00623AA0` | FUN_00623aa0 | part_00025.c | Mission tick callee (earliest address — likely the objective state push) | 1 |
| 8 | `0x00470B00` | FUN_00470b00 | part_00005.c:12178 | `Engine::DominoStep` owner — the Domino graph is stepped from the engine frame | 3 |
| 9 | `0x007211C0` | FUN_007211c0 | part_00036.c:16104 | `"DominoTargetTracker"` — Domino's notion of "the target entity" | 3 |
| 10 | `0x0051AF60` | FUN_0051af60 | part_00013.c:4328 | `"Invalid Domino Entity %s"` — Domino entity validation; enumerates what a Domino node may point at | 3 |
| 11 | `0x007896B0` | FUN_007896b0 | part_00041.c:14140 | `"MissionSaveData"` — top-level mission serialiser | 3 |
| 12 | `0x00785BC0` | FUN_00785bc0 | part_00041.c:11051 | `"MissionHistory"` — completed/attempted mission record | 3 |
| 13 | `0x00785A10` | FUN_00785a10 | part_00041.c:10975 | `"MissionGroupSaveData"` — mission grouping | 3 |
| 14 | `0x00778510` | FUN_00778510 | part_00040.c:15938 | `"MissionConditionSaveData"` — condition state is saved per-node | 3 |
| 15 | `0x007785B0` | FUN_007785b0 | part_00040.c:15974 | `"MissionStepSaveData"` — step cursor is saved | 3 |
| 16 | `0x00789440` | FUN_00789440 | part_00041.c:14039 | `"MissionConstraintSaveData"` | 3 |
| 17 | `0x0043D1B0` | FUN_0043d1b0 | part_00003.c:8678 | `::Engine::SaveGame::SaveToFile` — the actual write path | 3 |
| 18 | `0x00447DB0` | FUN_00447db0 | part_00003.c:15439 | `"SaveGameManagerBackgroundThread"` — saves happen off-thread (a co-op sync hazard) | 3 |
| 19 | `0x004EBCD0` | FUN_004ebcd0 | part_00010.c:6488 | `"SaveGameObject"` — the object being written | 3 |
| 20 | `0x006C7990` | FUN_006c7990 | part_00032.c:6950 | `"SaveGame"` string; resolves entities via `ManagedObject` | 3 |
| 21 | `0x006C7AB0` | FUN_006c7ab0 | part_00032.c:6983 | `"SaveGameDataObject"` | 3 |
| 22 | `0x009924A0` | FUN_009924a0 | part_00060.c:10319 | Emits `missionState` / `missionConstaints` / `missionConstaintValues` keys — the co-op sync vocabulary | 3 |
| 23 | `0x00995C70` | FUN_00995c70 | part_00060.c:13219 | Same key set, second serialiser (load or alternate slot) | 3 |
| 24 | `0x0079C0B0` | FUN_0079c0b0 | part_00042.c:7108 | `"AccomplishmentEntrySavegame"` | 3 |
| 25 | `0x007A2C20` | FUN_007a2c20 | part_00042.c:13092 | `"AccomplishmentManagerSavegameData"` | 3 |
| 26 | `0x006BBD80` | FUN_006bbd80 | part_00031.c:18578 | `"::Engine::DLC::AddPackage::OnPackageAdded::GameBootstrap…"` — boot sequence that gates mission availability | 2 |
| 27 | `0x0071B8F0` | FUN_0071b8f0 | part_00036.c:12102 | `"TargetingManager"` — mission targets are resolved through it | 3 |
| 28 | `0x0072A160` | FUN_0072a160 | part_00037.c:5970 | Trigger-zone entity enumeration — mission triggers are zone-indexed | 3 |
| 29 | `0x00663590` | FUN_00663590 | part_00028.c:5839 | `Ai::SpawningManagerUpdate` — mission-driven spawns | 3 |
| 30 | `0x01BA6720` | FUN_01ba6720 | part_00243.c:14694 | `"Target"` spec in the late (mission/data) block | 1 |
| 31 | `0x0040E330` | FUN_0040e330 | part_00000.c:10780 | 927 callers, 4 callees — core allocator/init adjacent to the save block | 1 |

## Queries used

```powershell
gamedb sql -r . --json --sql "SELECT substr(s.text,1,55) t,f.name fn,f.start_line ln,p.path \
  FROM strings s JOIN functions f ON f.file_id=s.file_id AND s.line BETWEEN f.start_line AND f.end_line \
  JOIN files p ON p.id=s.file_id \
  WHERE s.text LIKE '%Domino%' OR s.text LIKE '%SaveGame%' OR s.text LIKE '%Mission%' OR s.text LIKE '%Objective%' LIMIT 35"

gamedb sql -r . --json --sql "SELECT sd.name dst,sf.name src,count(*) c FROM edges e \
  JOIN symbols sd ON sd.id=e.dst_id JOIN symbols sf ON sf.id=e.src_id \
  WHERE sd.name IN ('FUN_00632bf0','FUN_00633480','FUN_007896b0','FUN_00785bc0','FUN_00778510') \
  GROUP BY e.dst_id,e.src_id LIMIT 20"
-- -> [] : no in-corpus callers. MissionManager is reached by name/vtable, not by direct call.

gamedb sql -r . --json --sql "SELECT sd2.name dst,count(*) c FROM edges e \
  JOIN symbols sd ON sd.id=e.src_id JOIN symbols sd2 ON sd2.id=e.dst_id \
  WHERE sd.name='FUN_00633480' GROUP BY e.dst_id ORDER BY c DESC LIMIT 12"
-- -> FUN_00632c80, FUN_0062fd50, FUN_0062fa10, FUN_0062f8e0, FUN_00623aa0
```

## Evidence gaps

- `"Objective"` produced **zero** mission-objective strings; objectives are called *steps* and
  *conditions* in this engine (`MissionStepSaveData`, `MissionConditionSaveData`).
- `Sync` (as in sync points / viewpoints) produced no mission-relevant hit — the only `Sync` strings
  are `XInputSetState`-adjacent (`S2C_…`) and thread sync in the MP corpus.
- `MissionManager` has **no direct callers** in the SP corpus, so its update is dispatched by
  registration/vtable; expect to find it via the frame step `0x470B00` slot, not via `edges`.
