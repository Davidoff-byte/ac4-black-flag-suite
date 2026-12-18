# ai-targeting.md — can guards perceive the puppet?

**Question:** where do guards acquire targets, and does anything in that path require the target to be
"the local player" rather than "an entity"?

**Answer so far:** acquisition is manager-driven (`Ai::UpdatePerceptionManager`), and targets are
**entities** addressed by handle, not by player index. The strongest evidence is the `Target Entity`
property vocabulary plus `PerceptionManager` / `TargetingManager` strings. This is good news for a
puppet: if the puppet is a real entity with the player's components, perception should pick it up.

## Key evidence (verbatim)

`FUN_006626c0` — `Ai::UpdatePerceptionManager`, `part_00028.c:5327-5496`:

```
5447: "Ai::UpdatePerceptionManager"
5448: "PerceptionManager"
```

`FUN_0071d340` registers the whole class family by name in one place — it is the single caller of
all four managers:

```c
FUN_0071b8f0  "TargetingManager"        part_00036.c:12102
FUN_0071ba10  "FocusCameraManager"      part_00036.c:12168
FUN_0071bc50  "SpawnSettings"           part_00036.c:12300
FUN_0071be90  "EagleVisionManager"      part_00036.c:12432
```

`Ai::UpdateAISetup` / `Ai::UpdateAIMultiThreaded` live in `FUN_00584db0` (`part_00017.c:18412`),
i.e. the AI tick is itself multi-threaded — relevant for a 2nd entity (thread-affinity hazards).

## Candidates

| # | Address | Name | File:line | Why | Conf |
|---|---|---|---|---|---|
| 1 | `0x006626C0` | FUN_006626c0 | part_00028.c:5327 | `Ai::UpdatePerceptionManager` + `PerceptionManager` strings inside it — the perception update entry | 3 |
| 2 | `0x0071B8F0` | FUN_0071b8f0 | part_00036.c:12102 | `"TargetingManager"` string; registered by `0x71D340` | 3 |
| 3 | `0x0071BE90` | FUN_0071be90 | part_00036.c:12432 | `"EagleVisionManager"` string — eagle vision enumerates visible entities, i.e. a ready-made visibility oracle | 3 |
| 4 | `0x0071D340` | FUN_0071d340 | part_00036.c | Sole caller of the four manager registrations — the AI manager registry/factory | 2 |
| 5 | `0x0071BA10` | FUN_0071ba10 | part_00036.c:12168 | `"FocusCameraManager"` — camera-side target focus (what the player is aiming at) | 2 |
| 6 | `0x0071BC50` | FUN_0071bc50 | part_00036.c:12300 | `"SpawnSettings"` — spawn configuration registration in the same table | 2 |
| 7 | `0x007211C0` | FUN_007211c0 | part_00036.c:16104 | `"DominoTargetTracker"` string — script-side target tracking (Domino = mission graph) | 3 |
| 8 | `0x005863D0` | FUN_005863d0 | part_00017.c:19243 | Frame node with `Ai::UpdatePreActionGather`, `Ai::ActionGatherComponents`, `Ai::UpdateCharacterActionSet`, `Anim::ActionUpdateEvents` — where AI+anim+physics converge per entity | 3 |
| 9 | `0x00584DB0` | FUN_00584db0 | part_00017.c:18412 | `Ai::UpdateAIMultiThreaded` / `UpdateAIInteractionMultiThreaded` / `UpdateAILimitCountLOD` — the AI scheduler | 3 |
| 10 | `0x005883A0` | FUN_005883a0 | part_00017.c:19912 | `Ai::UpdateAfterPhysics` — AI decides after the physics step; second player collision state is settled here | 3 |
| 11 | `0x00588A10` | FUN_00588a10 | part_00017.c:20065 | `Ai::UpdatePreAI` / `UpdatePreAIGather` | 3 |
| 12 | `0x00470B00` | FUN_00470b00 | part_00005.c:12178 | Engine frame step owning `Ai::UpdateCamera`, `Ai::UpdateCinematicManager`, `Ai::AccomplishmentManagerUpdate`, `Anim::ActionManagerUpdate` | 3 |
| 13 | `0x01833840` | FUN_01833840 | part_00207.c:21397 | `"A Target Filter (%s) is invalid"` — target-filter validation; tells us filters are data-driven and named | 3 |
| 14 | `0x012E01C0` | FUN_012e01c0 | part_00147.c:15976 | Dense block of AI predicate names: `IsEnemyFocusedOnMe`, `IsEnemyOutOfRange`, `IsEnemyAttackIncoming`, `IsTargetBusy OR IsTargetOnGround` — a condition/ability spec table | 2 |
| 15 | `0x0144FF00` | FUN_0144ff00 | part_00165.c:10550 | Same predicate vocabulary (`IsEnemyArmed`, `IsEnemyInDefenseStance`, …) for a second AI family | 2 |
| 16 | `0x013343E0` | FUN_013343e0 | part_00151.c:6426 | `IsEnemyAimingRangedWeaponAtMe`, `IsEnemyInDefenseStance` | 2 |
| 17 | `0x006CBC60` | FUN_006cbc60 | part_00032.c:11254 | Binds `"Target Entity"` + `"Entity2"` — target-as-entity property binding | 2 |
| 18 | `0x006CDBF0` | FUN_006cdbf0 | part_00032.c:13067 | Same `"Target Entity"`/`"Entity2"` binding pair | 2 |
| 19 | `0x007C3330` | FUN_007c3330 | part_00043.c:18485 | Same binding pair | 2 |
| 20 | `0x007CE5F0` | FUN_007ce5f0 | part_00044.c:6222 | Same binding pair | 2 |
| 21 | `0x005D09E0` | FUN_005d09e0 | part_00021.c:764 | Same binding pair, earliest occurrence in the corpus | 2 |
| 22 | `0x005D7A50` | FUN_005d7a50 | part_00021.c:7935 | Same binding pair | 2 |
| 23 | `0x006C80D0` | FUN_006c80d0 | part_00032.c:7399 | Same binding pair; also a 375-caller hot function | 2 |
| 24 | `0x01646FF0` | FUN_01646ff0 | part_00186.c:12737 | `"Target Entity"` binding in the late-address (mission/AI data) block | 1 |
| 25 | `0x017484B0` | FUN_017484b0 | part_00196.c:16464 | `"Target Entity"` binding | 1 |
| 26 | `0x01302700` | FUN_01302700 | part_00148.c:19809 | `"Target"` spec string — AI node parameter named Target | 1 |
| 27 | `0x0142B5C0` | FUN_0142b5c0 | part_00163.c:11019 | `"Target"` spec string | 1 |
| 28 | `0x0143ED20` | FUN_0143ed20 | part_00164.c:13002 | `"Target"` spec string | 1 |
| 29 | `0x017BAEE0` | FUN_017baee0 | part_00201.c:17810 | `"Target"` spec string | 1 |
| 30 | `0x01BA6720` | FUN_01ba6720 | part_00243.c:14694 | `"Target"` spec string (late block = mission/objective data) | 1 |
| 31 | `0x01097D10` | FUN_01097d10 | part_00123.c:11186 | `MAXENEMY` / `TOTALENEMY` — enemy bookkeeping constants, likely a spawn budget | 1 |
| 32 | `0x010B4940` | FUN_010b4940 | part_00124.c:9579 | `ENEMY_SHIPS` — naval enemy table | 1 |
| 33 | `0x00A36E40` | FUN_00a36e40 | part_00067.c:13777 | Embedded SQL over `ObjectDirTAB`/`CrossRefTAB` with `TargetObject` — the object DB has a *cross-reference* target relation | 2 |
| 34 | `0x00A36F70` | FUN_00a36f70 | part_00067.c:13843 | Same `CrossRefTAB … TargetObject` query, container variant | 2 |
| 35 | `0x00A37090` | FUN_00a37090 | part_00067.c:13900 | `SELECT COUNT(*) … ObjectDirTAB … CrossRefTAB` — relationship counting | 1 |
| 36 | `0x00A37700` | FUN_00a37700 | part_00067.c:14191 | `SELECT os.ObjectID FROM ObjectDirTAB ot INNER JOIN CrossRefTAB c ON c.TargetObject = ot.ObjectID` | 2 |
| 37 | `0x00E38090` | FUN_00e38090 | part_00099.c:20636 | `"HostTarget"` — host/session target concept (relevant to designating the puppet as host target) | 2 |
| 38 | `0x00E31E60` | FUN_00e31e60 | part_00099.c:15187 | `"Target Environment: "` — env/target debug dump | 1 |

## Queries used

```powershell
gamedb sql -r . --json --sql "SELECT count(*) c FROM strings WHERE text LIKE '%Target%'"      # 88
gamedb sql -r . --json --sql "SELECT count(*) c FROM strings WHERE text LIKE '%Enemy%'"       # 115
gamedb sql -r . --json --sql "SELECT count(*) c FROM strings WHERE text LIKE '%Threat%'"      # 0
gamedb sql -r . --json --sql "SELECT count(*) c FROM strings WHERE text LIKE '%Senses%'"      # 0
gamedb sql -r . --json --sql "SELECT count(*) c FROM strings WHERE text LIKE '%Perception%'"  # 2
gamedb sql -r . --json --sql "SELECT count(*) c FROM strings WHERE text LIKE '%Awareness%'"   # 2
gamedb sql -r . --json --sql "SELECT count(*) c FROM strings WHERE text LIKE '%Combat%'"      # 3

-- string -> owning function (the core discovery query)
gamedb sql -r . --json --sql "SELECT substr(s.text,1,55) t,f.name fn,f.start_line ln,p.path \
  FROM strings s JOIN functions f ON f.file_id=s.file_id AND s.line BETWEEN f.start_line AND f.end_line \
  JOIN files p ON p.id=s.file_id WHERE s.text LIKE '%Perception%' OR s.text LIKE '%Awareness%' LIMIT 15"
-- -> FUN_004255d0 (Awareness Setup/Update), FUN_006626c0 (Ai::UpdatePerceptionManager, PerceptionManager)

gamedb sql -r . --json --sql "SELECT sd.name dst,sf.name src,count(*) c FROM edges e \
  JOIN symbols sd ON sd.id=e.dst_id JOIN symbols sf ON sf.id=e.src_id \
  WHERE sd.name IN ('FUN_0071b8f0','FUN_0071ba10','FUN_0071bc50','FUN_0071be90','FUN_007211c0') GROUP BY e.dst_id,e.src_id"
-- -> all four manager registrations <- FUN_0071d340
```

## Evidence gaps (stated, not guessed)

- **`VisualTargetingComponent`**: no such string and no named symbol in the corpus — "no evidence
  found". The closest real anchors are `TargetingManager` (`0x71B8F0`) and the `Target Entity`
  property bindings.
- **`Threat`**: zero strings. There is no threat-list vocabulary in this build; targeting appears to
  be direct entity handles, not an aggro table.
- **`0x004255D0` `"Awareness Setup"` / `"Awareness Update"`** (`part_00002.c:2105-2113`) was found
  but is not a strong candidate (file block 0x42xxxx is engine/core, not AI); listed for completeness
  in the query output only.
