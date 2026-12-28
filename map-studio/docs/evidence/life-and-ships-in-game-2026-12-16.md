# Ships and townspeople placed with Map Studio, in game (2026-12-16)

Test copy `D:\AC4-MAP`, sea save, run hidden on its own Windows desktop and muted (`D:\AC4-MAP\hidden.ps1`). Oracle: live ship and
character entities read from memory with position, against the placed positions, and the same trip without the map (control).

## Ships

| Run | Placed | Launched at the placed spot (first seen) |
|---|---|---|
| fleet of 11 | 4 NAV_BRG_Rank02, 4 NAV_GUN_SFleet_Rank02, 3 NAV_Abandoned_Brig | abandoned brigs only |
| control, no ships placed | - | none; two gunboats near (-5400,2480) are retail traffic |
| one of each retail kind | 10 kinds | GUN_BFleet_Rank01, SCH_SFleet_Rank01, FSH_Civilian, Abandoned_Frigate |
| ten Rank01 models | `SHIP_MODELS` | all ten, within 4 m; 8 in the first second, 2 at 38 s |

- NAV_SCH_SFleet_Rank01 (launched) and Rank02 (not) differ in the `BuildTag` (0x31EEE7A5 / 0x0863DB60) and one AI float (100 / 75).
- The world record `CaribbeanSea` (class 0xFBB63E47) lists 27 tags; eleven are ship models: gunboat, schooner, brig, frigate, man o'
  war for BFleet and SFleet at Rank01, and the civilian boat (`examples/worldtags.rs`). Every ship seen launching has its first tag there.
- Faction-less tags (NAV_BRG_Rank02, NAV_SCH_Rank02) appear in `GenericToSpanish/British_BuildTagRules`, which only some cells hold (`examples/tagwhere.rs`).
- UNVERIFIED: that list membership is the engine's own test (not traced in the binary; inferred from the table and the ten-model run).
- The builder launches any of the ten by changing the tag of one NAV_SCH_SFleet_Rank01 placement (`Add.ship`). Others are no longer offered.
- Not seen: Abandoned_Schooner; in each run one of the abandoned brigs stayed away.

## Townspeople

Groups: 3ppl_socialize_DIALOG_Spanish_A (3), chilling_stand_couple (2), orator_and_people (1 speaker; the audience is recruited from passers-by).

| Place | With the map | Control |
|---|---|---|
| yard (-95,-231) | 3 retail people + 2 of 3 + 1 of 2 + speaker missing | the 3 retail people |
| beach (-34,-318), ankle-deep water | nobody | not run |
| field (-150,-254) | all six, within 0.1 m of the blob positions in the record | not run |

- UNVERIFIED: why some stay away in the yard (their spots have walkable ground) and all on the beach.
- The editor checks ground within 0.6 m for every person of a group (`modmap::stand_points`).

## Shared files

Mods replaced files that other worlds hold in their own version (grey objects on the hill by Havana). Carried files whose content
differs in another forge now get their own id. Hill normal with three maps installed, one editing that very cell (163).
