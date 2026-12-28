# C. Forts: what the game exposes (static work, 2026-12-22)

Binary: AC4BFSP.exe, base 0x400000, copy in D:/AC4-ALC/game. Nothing was launched for this file.
Tags: VERIFIED-LIVE (seen in a running game by the co-op project, not re-run here), VERIFIED-STATIC (read here in
the exe, forge data or a save copy), NOTE-ONLY (from a note, not re-checked), UNKNOWN.
SDK paths are under D:/AC4-SDK. "S:" = docs/v2/re/fort-state.md, "D:" = docs/v2/design/forts.md,
"E:" = docs/v2/evidence/forts-2026-12-01.md.

## Short answer
- There are 11 forts. Names, positions and district ids are fixed game data, so a mod can ship them as a table.
- The live objects (FortTowerManager, towers) exist only while the fort is streamed in.
- "Captured" is mission progress: missions NGL_F_<fort>_Naval, then _Land, then _Friendly. No fort-owner field was found.
- Runtime hostility can be set on a loaded fort by sub_1B9B3E0. It lasts until the fort streams out.
- Turning a captured fort back to Spanish for real means changing missions and data layers. Not proven, save risk.

## 1. List, names, positions
Position = live map icon (VERIFIED-LIVE, 11 found, E:). FastTravel point = CaribbeanSea.csv in D:/AC4-MAP/cat (VERIFIED-STATIC).
The two agree one to one. Land = cell of work/phase7/land/chart-land.bin (64 m cells, +x east, +y north).

| Data name | Icon x, y | FastTravel x, y | chart-land |
|---|---|---|---|
| CastiloJagua | -2365, 974 | -2382.2, 973.6 | land |
| Charlotte | -495, -3737 | -509.8, -3736.3 | land |
| Chinchorro | -6160, -2349 | -6132.6, -2346.0 | land |
| Conttoyor | -6524.3, 770.8 | -6528.6, 783.5 | land |
| Cruz | 1087, -1797 | 1086.7, -1784.4 | land |
| DryTortuga | -4031, 4083 (z 12.6) | -4044.2, 4099.6 | land |
| Elenthera | 3698, 4650 | 3714.7, 4645.2 | land |
| Gibara | 2577, 348 | 2563.5, 348.1 | land |
| Navassa | 3729, -4603 | 3712.9, -4602.4 | land |
| PotGuarico | 4516, -1649 | 4524.0, -1664.4 | land |
| Seranillia | -2501, -5894 | -2497.9, -5915.7 | sea, nearest land cell 64 m |

With y mirrored only 2 of 11 land on land, which confirms the chart's orientation. VERIFIED-STATIC.
Data names keep the game's own spelling. The display string is UIDistrictInfo.DistrictName (section 6); its
localisation id and text were not read: UNKNOWN.

Runtime listing:
- MapIconFort, vt 0x026C3A88, size 0x60: +0x04 position, +0x50 PlayerAtLocation. All 11 exist whether or not the
  fort is loaded. Found by memory scan; checks +0x54==0x026CB5F8 and +0x58==self (v2/engine/fort.cpp IconScan). VERIFIED-LIVE.
  Icon flags do not show capture (0x23081009 vs 0x23081809 differ only in HideIfUnknown). VERIFIED-LIVE.
- Loaded forts: walk World entities and call GetComponentByType 0x005200C0 (thiscall entity, class info 0x02A911C0)
  (fort.cpp Census). VERIFIED-LIVE. Towers unload at about 1.3 km. NOTE-ONLY.

## 2. Classes and fields (loaded forts only)
FortTowerManager, vt 0x02722048, class info 0x02A911C0, id 0x4E1E3FFE, size 0xF0. Class info, vtable and size
VERIFIED-STATIC; fields from S:, NOTE-ONLY unless marked:
- +0x08 entity, +0x0C FortRange (500 at one fort), +0x2C tower pointers with u16 count at +0x32 (offsets VERIFIED-STATIC)
- +0x3C hits, +0x40 accumulated damage, +0x60 target type (0 PlayerShip, 1 None, 2 Faction), +0x64 factions
- +0x81 PlayerShipInFortRange, +0x83 FortIsDestroyed
GcLNavalTowerACGA, vt 0x026F7AC0, class info 0x02A020C8, size 0x4F0 (S:, NOTE-ONLY):
- +0x16C health float; settings weak pointer +0x138 leads to max +0xCC and min +0xD0; +0x174 entity
- +0x2E3 disabled; +0x80 type (CannonWall, HeavyCannon, MortarTower); sub_17DE930(tower, 6) = destroyed
- entity to tower: sub_1092CD0(entity, 0) cdecl, then check +0x174 == entity
- Example, Conttoyor: 8 towers: 3 x 300, 4 x 900, core 1,000,000. VERIFIED-LIVE. Other forts' tower counts: UNKNOWN.
- Health returns to max on spawn (sub_17FC230) and is not saved. NOTE-ONLY.
GcLNavalFort (vt 0x026FD400) exists in the exe but was never seen live. Do not build on it. NOTE-ONLY.
AC4BFMP.exe has no fort code. METHOD: byte search for id FE 3F 1E 4E and text search for forttower/navalfort.
COVERED: whole 30,269,344-byte file, 0 hits each (SP: 1 and 11). NAMES: those two words only. VERIFIED-STATIC.
S: N1 quotes the id as 0x4E1E2FFE; the correct id is 0x4E1E3FFE. The result is the same.

## 3. Captured or not
Fort state is mission data. Mission ids (DataPC.forge, class 0x5FDACBA0). VERIFIED-STATIC:

| Fort | Naval | Land | Friendly |
|---|---|---|---|
| CastiloJagua | 81D96F544 | 7B76D297F | 81D96F545 |
| Charlotte | 81D96F546 | 7B76D2980 | 81D96F547 |
| Chinchorro | 81D96F548 | 7B76D2981 | 81D96F549 |
| Conttoyor | 81D96F54A | 7B76D2982 | 81D96F54B |
| Cruz | 81DF6F816 | 7B76D2983 | 81DF6F817 |
| DryTortuga | 80F6A776C | 78A271D38 | 81D96F54C |
| Elenthera | 81D96F54D | 7B76D2984 | 81D96F54E |
| Gibara | 81D96F54F | 7B76D2985 | 81D96F550 |
| Navassa | 81D96F551 | 7B76D2986 | 81D96F552 |
| Seranillia | 81DF6F818 | 78A271D39 | 7D86EA7ED |
| PotGuarico | story mission SQ05M10_The_Forts 669E09E42 | Inactive 8C3AF77FC | 896956A31 |

- Unlock chain read for Dry Tortuga: Friendly tests the state of Land, Land tests Naval, Naval tests SQ02M60_Spanish_Wreck.
  The exact state each test requires was not decoded. The other forts' chains were not opened.
- Mission state = (u64 at mission+0x20 >> 10) & 0xF. 2 LoadingIntroStep, 3 Available, 4 LoadingBodyStep, 5 InProgress,
  6 Completed. Code: MissionStateCondition check sub_4F6630 (thiscall condition, returns al); enum table 0x0279F070. VERIFIED-STATIC.
  So "Land mission state is 6" is the best captured test. Inference; not checked live.
- Second candidate: UIDistrictInfo.IsLiberated +0x3C, next to DistrictLiberationMission +0x0C (section 6).
  Fields VERIFIED-STATIC. Who writes the flag, and whether it is current for unloaded forts: UNKNOWN.
- Third candidate: the fort's Friendly data layer is active (section 5). Inference, only while the fort is active.
- For a loaded fort: sub_1B84CC0 (thiscall manager, al = 1 means it spares the player) VERIFIED-STATIC; after a capture
  it read 1 with 3 towers, none destroyed. VERIFIED-LIVE (E:).
- UNKNOWN: how to get a Mission object from its id at runtime. Settle by reading the MissionManager (class info
  0x0277F648, Root +0x0C) tree walk, then one read-only live check on a captured and an uncaptured fort.
- ACGA_Completed_F_<fort> is 100% completion (chests, fragments and similar), not capture. VERIFIED-STATIC (Dry Tortuga record).

## 4. Capture sequence, commander, hook points
- Observed: defences down, about 6 s later the old manager and towers leave the world, kill officers, war-room door,
  kill the commander, cinematic, autosave, then a new friendly manager with 3 towers. VERIFIED-LIVE (E:).
- Dry Tortuga Land mission steps: Enter_Fort, Kill_Captains (Captain A), Warroom_Door, Warroom_Kill_Governor
  (coordinator AF2EEC034), SyncCamera. VERIFIED-STATIC. The commander is a spawned NPC (entity AF2EEC035, script
  CAR_F_Commander_Surrender 96446EB46). His health or name as data: UNKNOWN.
- No commander class in the exe: NOTE-ONLY (D: section 6, four name hashes, both binaries).

| Address | What | Convention |
|---|---|---|
| 0x017FA3D0 | tower event handler; type at event +0x40: 3 damage, 4 kill, 25/26 player enters friendly/enemy range | thiscall, 1 arg, ret 4; prologue 53 8B DC 83 EC 08 |
| 0x017F8BF0 | ActionFortTowerManager Execute, vtable slot 0x026F7A50; case 2 set target, case 4 destroy towers | thiscall |
| 0x01B84CC0 | friendly test | thiscall, no args, al |
| 0x01B94710 | manager code that calls the friendly test (role not named) | thiscall, 1 arg, ret 4 |

Prologues and returns VERIFIED-STATIC here; event type meanings NOTE-ONLY (S:).
There is no single proven "fort captured" function. sub_18A3300 (event 0x212 via sub_1135B40 at 0x018A337C) belongs
to the unused GcLNavalFort. Lowest-risk signal: poll for a friendly manager at a fort position, or the Land mission
state once it can be read.

## 5. Changing owner or hostility
- **Setter sub_1B9B3E0**: thiscall manager; 12-byte target params by value {type, array pointer, cap/count} plus an
  interrupt flag; ret 0x10. Convention VERIFIED-STATIC. Its only native caller is 0x017F8BF0. NOTE-ONLY.
  Runtime only: init sub_1B9B230 resets it on stream-in, so it must be reapplied. NOTE-ONLY.
  Saves nothing itself. Inference from the above. Never tried on a hostile manager: UNKNOWN.
- **Destroy all towers sub_1B94670**: thiscall manager, no args. VERIFIED-STATIC. Can start the capture sequence.
- **Data layers**: manager *(0x02AC1E08); get sub_5FAD50 (thiscall, pointer to layer handle cell, ret 4, al);
  set sub_606B50 (thiscall, handle cell pointer, bool, ret 8). VERIFIED-STATIC, never called by a mod.
  Dry Tortuga: Friendly_Land 7F7E5966C, Friendly_Body 7F7E5966B, Hostile_Land_Body 7F7E5966A,
  Hostile_Naval_Body 6C3EB81BC, Naval_Intro 7A0E2B877, Land_Intro 81916D4FD. Object from id: UNKNOWN.
- **Captured fort back to hostile**
  - Light version: on the loaded friendly manager call the setter with type 0 (PlayerShip). Its towers should then
    target the player, but flags, garrison and gunboats stay the player's. UNKNOWN until tried.
  - Full version: no native path found. The missions reset themselves by distance through ActionResetMission
    (vt 0x02689710), but whether that can undo a completed mission is UNKNOWN. It would touch saved mission progress.
- **Save**: missions are stored as MissionSaveData records keyed by mission id. Copies of krys's 2.save were decoded
  (XOR, LZO chunks): both contain Conttoyor_Naval and DryTortuga_Naval; the earlier one also contains DryTortuga_Land,
  the later one does not. Neither has a Friendly record. VERIFIED-STATIC.
  Which field means completed, and why the Land record went away: UNKNOWN. So these saves neither prove nor disprove
  that Dry Tortuga is captured. Notes conflict: oracles/results/N18-v3.md says captured, SDK notes say mid-capture.
- **Risk**: the setter is lowest (loaded fort, resets itself). Layers and missions are high: they drive autosaves and
  story content, and PotGuarico is a story mission. Teleporting onto a hostile fort reloaded the world 2 of 2 times. NOTE-ONLY.
- For the empire, keep fort ownership in our own save and use only the runtime setter for visible effect.

## 6. What a captured fort does, and its district
- Friendly block of Dry Tortuga: own manager with 3 towers (2 heavy, 1 wall) targeting 3 factions, 5 gunboats,
  black flags, open war room. VERIFIED-STATIC. Which factions: UNKNOWN (selectors not decoded).
- It fires at ships: event PlayerOwnedNavalFortSunkShip 0x2C4 in sub_1235600 at 0x01235904. VERIFIED-STATIC (code exists).
- Map reveal: the Land mission has ActionUpdateMapFog on CAR_f_DryTortuga_POI. VERIFIED-STATIC. Start or end of step: UNKNOWN.
  The same mission also has money and fast-travel actions.
- **District table**: record UiDistrictWorldInfo_CaribbeanSea AEAEABA87 (2746 bytes, DataPC.forge, Game Bootstrap Settings).
  It references the Dry Tortuga district trajectory. VERIFIED-STATIC. Not decoded yet.
  UIDistrictWorldInfo (class info 0x02ABC0D0): +0x08 world, +0x0C district list.
  UIDistrictInfo (class info 0x02891A98, vt 0x02684510, size 0x40): +0x08 Difficulty, +0x0C DistrictLiberationMission,
  +0x10 TrajectoryEntity, +0x14 Outline (Vec2 array), +0x1C Mins, +0x24 Maxs, +0x2C DistrictName, +0x34 Triangles,
  +0x3C IsLiberated. VERIFIED-STATIC (reflection data).
- All 11 forts have a CAR_WorldDistrict_Traj_<fort> entity in CaribbeanSea. Dry Tortuga (AEAEABA7B) as world x,y,
  entity origin plus local points: (-7715,7759) (-7741,3438) (-4987,1742) (-2660,2443) (-228,1083) (373,3782) (197,8020).
  It contains the fort. No entity rotation was applied; not confirmed. The other ten were not decoded.

## 7. Is the player inside a fort's zone?
Yes, three ways:
1. Own test: player position (entity +0x40) against the table above, or against district polygons. Works for all forts, loaded or not.
2. Manager +0x81 PlayerShipInFortRange, or events 25/26 in 0x017FA3D0. Loaded forts only. NOTE-ONLY.
3. MapIconFort +0x50 PlayerAtLocation. NOTE-ONLY; its radius is UNKNOWN.

## 8. Open points and what settles each
| UNKNOWN | Settled by |
|---|---|
| Mission object from id | static read of the MissionManager tree walk, then a read-only live check |
| Who writes IsLiberated | xrefs on UIDistrictInfo +0x3C; or a live compare of two forts |
| All 11 polygons, difficulty, name ids | decode record AEAEABA87 (one export, no game) |
| Setter on hostile and friendly managers | one live test on a throwaway save: call, watch firing, stream out and back |
| Can a completed Land mission be reset | read ActionResetMission execute, then a throwaway save |
| Completed marker in the save | compare saves just before and just after one capture |
| Is Dry Tortuga captured in krys's save | live read of sub_1B84CC0 or the Land mission state there |
| Tower counts and types, other forts | decode each fort's Hostile_Naval_Body block |
| Factions a friendly fort shoots | decode the 3 FactionSelectors in the Friendly block |
