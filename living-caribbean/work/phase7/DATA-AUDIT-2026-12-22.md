# Data audit of N26c, 2026-12-22

By reading only: no game start, krys's play set untouched. D:\AC4-DOMINO, D:\AC4-ROPE and the blunderbuss notes were read, not changed.
Evidence: **game** = seen working in the game; **data** = read in the game's files or code, not tried; **guess** = not checked.
A data pack is not free of DLLs: Community Patches (`dinput8.dll` + `ModPackages.dll`) must load it.

## A. The features
| Feature | Today | Could game data do it? | Evidence | The player would lose | Work |
|---|---|---|---|---|---|
| Hunter waves: gap | code calls the game's own setter: 240/150/90/60 s | Yes, but ONE gap for all levels. Record 118 of the start-up settings, value 500.0 at 0xAA7 | data | the gap shrinking with the wanted level | small |
| Hunter waves: ship classes per level | game's own lists, except captain fights | Yes. The 7 ship ids in record 118 are the 7 read live (7 of 7 equal) | data | nothing; could add bigger ships | small |
| Captain fights with named ship and escorts | code swaps the next wave's ships | Fixed ambushes only: the game's scripts `NavalAmbush`, `wave_watcher`, SpawnOperator (a rope spawned that way) | game for the rope, data for ships | the fight fitting this captain, his place, his history | large |
| Hull per ship class | game's own; captains' ships toughened by code | Per class yes (ShipHealthData, 200/350/600...), per captain no | data | tougher ships for one captain only | small per class |
| Pirate flags on ships | not in the mod | Perhaps: the sea keeps only 10 navy models loaded; a world-record change would be needed | data, not proven | - | large |
| Royal convoys / patrols of the game | game's own | Yes (chance 40, cooldown 600, 2 at once) | data | - | small |
| Crown patrols, sieges, waters changing hands | code (simulation) | No: needs memory and saving. Saving from game scripts was never shown to work | data | the empire part | - |
| Captains who remember, spare or kill, return | code | No, same reason | data | the heart of the mod | - |
| Free / Seize / Sink / "Kill Captain" choice | code answers the game's own menu | The menu itself is a script (`BOARDING_Domino_BoardingEnd`, 102 parts). A 4th choice there: not tried | data | the result reaching the captain's memory | large |
| Contracts | code | A fixed list could be game missions (NavalContractManager, 16 entries, rewards 200-2400) | data | new contracts each time, survive/hunt goals | large |
| Money rewards | code calls the game's own money function | Only fixed mission rewards | data | rewards that depend on what happened | - |
| The page in the pause menu | our code makes a mod pack on the player's PC | Yes, as a ready pack; an earlier version ran that way | game | nothing, but a ready pack carries edited copies of the game's own menu records in a public file | small |
| Live words on the page | code answers the page's text questions | No: a pack holds fixed text only | data | names, hulls, who holds which water | - |
| Name tags, hull bars, sea chart, marker | code draws | No route found for drawing on moving ships | data | the tags and the chart | - |
| Messages | code uses the game's own box | Fixed texts perhaps (ActionAFSMessage). A debug text script stalled in the game | game: stalled | names in messages | medium |
| LB: weaken the nearest ship | code | Button reading in scripts works. Finding and hurting a ship from a script: health change stalled | game: half | the feature | large |
| "WANTED: tier" on land | code reads enemy health | Texts only today, names an existing soldier | - | little; see list 2 | - |
| Freeze and crash reports, crash guards | code | No: they are repairs in the game's code | - | protection and reports | - |

## B. Every hook and patch in N26c
| # | Place in the game | Feeds | Verdict |
|---|---|---|---|
| 1 | window style 0x004065A0 + a 5 s thread | windowed mode | OUT. Our patch never went in (style_patch=0 in 6 of 6 logs) and in the 4 logs of the N26 builds the thread did not run either. Community Patches' WindowMode sets the borderless window (its log line says so) |
| 2 | player health 0x0115ACC0 | contracts, land heat | OUT. The same value was already read 4 times a second; that reading does the job now |
| 3 | hunter spawner 0x013CE110 | only remembered an address | OUT. The game keeps it at [[0x04DECBE0]+0x0C]. Repairs a fault: after a world load the hook gave dead values (levels like 2,506,090,526; 24 of 696 lines) |
| 4 | event 0x00A014A0, damage 0x0173E190, pad 0x00744CF0, event pump 0x0045C130 | old probes | OUT. Never installed, but an ini line could switch them on |
| 5 | enemy health 0x019FB4C0 | land heat texts, assassinate and hunt contracts | list 2 |
| 6 | menu 0x00803E50, page text 0x00807140 | our page | stays |
| 7 | pad 0x025A5490 (one table entry) | LB | stays with the LB feature |
| 8 | boarding choice 0x0130CA30, outcome 0x012EE300 | spare / kill, captains | stays |
| 9 | ship selection 0x012FBD20 | captains' ships | stays |
| 10 | game tick 0x016FA7D0 | money, hulls, messages at a safe moment | stays |
| 11 | camera 0x0040C1E0, display table (Present, ResizeBuffers) | tags, chart | stays |
| 12 | 9 crash guards | known crash places | stay |
| 13 | crash and freeze report | reports on this PC | stays |

`ZZ_AC4Mods.dll`: no game hook of its own. It only loads `.asi` files and shows a settings page. If our file is made a Community Patches module, this DLL is not needed for this mod. Read in its source, not tried.

## C. The three lists
**1. Can go, nothing lost (done in N27a):** hooks 1 to 4; thread census; test commands and frame shots; money, wanted, assist, charge, captain and fleet test options; followers and their probe; keyboard polling (every key was off; `GetAsyncKeyState` is gone from the file); log lines that only watched (about 88 % of the log size; `[Core] VerboseLog=1` brings them back).

**2. Data or less code could replace, needs proof in the game:**
1. One file instead of two: our mod as a Community Patches module, without `ZZ_AC4Mods.dll`. Proof: a start, the page, one boarding.
2. Enemy health hook: read only the contract's target instead. Proof: one assassinate and one hunt contract. Land "WANTED" texts would go or be read once a second.
3. Wave ship classes and one shorter gap as a data pack. Proof: a wave at level 1 and 4. Catch: a pack replaces the WHOLE start-up settings file (a 75 MB pack). krys's blunderbuss selector pack (FcWheel) replaces the same one, so only one of them would win. The two must be merged.
4. The page as a ready pack: krys decides about edited game records in a public file. Today's way avoids that.
5. Hull values, convoys: same file, same catch.

**3. Must stay code:** captains with memory, names and saving; live page words; waters and sieges; rewards tied to them; spare or kill reaching the captain; tags and chart; LB; crash guards and reports.

## D. Proposed order
1. krys plays N26c (boardings), because that is what is being decided now.
2. N27a in the start file, one short play. 3. Item 2.1, one file less. 4. Item 2.2, one hook less.
5. Item 2.3 only if krys wants wave changes that work without our code; the merge with the blunderbuss pack comes first.
