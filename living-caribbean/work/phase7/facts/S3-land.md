# S3: land spots, hired men, land hunters (static read, 2026-12-23)

Exe AC4BFSP.exe, base 0x400000. Game not started, no IDA database opened. Tags: LIVE (evidence named) / STATIC / UNKNOWN.
Source lines are those of src\AC4LivingCaribbean as read on 2026-12-23. `AC4BFMP.exe` was not checked for any negative here.

## Verdicts
| part | verdict |
|---|---|
| E position + world | READY. Player entity +0x40 = x,y,z; world object id tells the map. |
| E marker | The game's own "custom marker" (the one the player sets on the map) can be set by a call at any x,y of a world, no entity needed. STATIC; needs one live check. |
| E spots | 54 spots, 44 at sea-world islands, 10 in towns. Coordinates STATIC from the forges. Not walked. |
| G hired men | Leave out. The game's hiring acts only on a hire group that is already in the world; no function found that grants one. |
| H land hunters | Take out the present feature: it labels a nearby person and claims soldiers are searching. An honest small replacement exists (raise the game's own land notoriety), but its effect on guards is UNKNOWN. |

## E1. Where the player is
- Position: 3 floats at player entity +0x40/+0x44/+0x48. LIVE (used by our mod and by the co-op pose stream).
- World: `World*` = player entity +0x5C; id = thiscall `0x009F0B50(World*)` (64 bit, edx:eax). LIVE: 0x373CA8CEE read on two copies
  (AC4-SDK docs/v2/evidence/foot-2026-11-28.md:11); the forge gives that id to CaribbeanSea.
- Compare both halves of the id. Every world has its own origin, so the same x,y exists in several worlds.

| world (forge) | id | what |
|---|---|---|
| CaribbeanSea | 0x373CA8CEE | open sea and every island not listed below, x,y within +-8192 |
| Havana / Kingston / Nassau | 0x29816CCA1 / 0x60B309406 / 0x5F1963B0A | the three cities |
| Hideout | 0x6B39FBC72 | Great Inagua |
| Principe / Cozumel | 0x6B50913C8 / 0x6B39315CB | Principe / Tulum |
| ProvidenciaIsland / Observatory | 0x6B39F8E8C / 0x6B5092C74 | story places; free-roam return UNKNOWN |
| MayanTemple, Charleston, NorthCarolina, Intro, Delirium | 0x6DF01D3C5, 0x66E617C14, 0x74548BF6E, 0x6B1C7FE88, 0x66E614E94 | do not use |

Ids: STATIC, world record (class FBB63E47) of each `DataPC_<world>.forge`.

- Ground height: cdecl bool `0x0047EC30(World*, float p[4], float* outZ, 0, float halfLen)`, as AC4-SDK v2/engine/world.cpp:38 calls it.
  Use only when the player is near (the ground is streamed). Under a roof or in a cave the hit can be the wrong floor: accept it
  only within 3 m of the listed z (my rule, not a game value).

## E2. Marker
**What we have.** `Sea_SetMarker(on,x,y,title,sub)` (native_sea.cpp:154) draws our own tag at a fixed z = 25 m. STATIC: nothing
in it needs a ship; it shows while the player is being updated. But: no height argument, no world check, no minimap, no world map, and the callers
at native_fleet.cpp:1038-1040 rewrite it all the time (gated by g_atSea). For land it needs a z, a world id and its own slot.

**The game's custom marker (recommended).** STATIC, full chain read:
| step | address |
|---|---|
| map screen, player sets a marker | `0x014C82B0`: clears the old one, turns map x,y into world x,y, then calls the setter |
| setter without entity | cdecl `0x018664D0(int 0, float xy[2], HandleCell** world)` |
| setter core | cdecl `0x01860930(0, key, xy, world)` posts an event on the marker manager |
| event handler | `0x014D6E30`: manager +0xA9 = 1, x,y at +0x50/+0x54, world cell at +0x58, key at +0x88 |
| remove | cdecl `0x018609A0(0)`; handler `0x014D6EE0` |
| manager | global `[0x04DFB174]`; +0xA8 != 0 = removal is ignored |
| readers | `0x017499A0` / `0x017497F0` draw icon "CustomMarker" (map widget, clamped to its radius); `0x00FF8840`, `0x00FE4350` HUD icon and "%d m" text |
| automatic removal | `0x014D6B80`: a marker without entity goes away when the player is within 3 m in x,y (distance squared < 9.0) |

Recipe, on the game tick, only when [0x04DFB174] != 0 and the player's world id is the spot's world:
```
World* w = *(World**)(player + 0x5C);
HandleCell* c = thiscall 0x00A0BDE0(ecx=0x04DD5FA0, int64 0, w);   // adds a reference
float xy[2] = { x, y };
cdecl 0x018609A0(0);                 // same order as the map screen
cdecl 0x018664D0(0, xy, &c);
thiscall 0x016A8F70(&c);             // gives our reference back
```
- Read the player's own marker first (manager +0xA9 and +0x50/+0x54): there is only ONE custom marker, ours replaces it.
- Remove ours only if +0x50/+0x54 still hold our x,y. Our "arrived" test must not depend on the marker still being there (3 m rule).
- It has no height and no own title. Put the words in our own text. For another world use: the world object must exist, so set it only after arrival.
- UNKNOWN until one live check: that HUD, minimap and world map all show it when set from our tick. PASS = +0xA9 is 1 the next tick and
  the icon is seen in all three places; control = `0x018609A0(0)` removes it.

**Other marker (needs an entity).** AC4-SDK v2/engine/mapicon.cpp: settings `0x0181A6A0(&out, type)`, add `0x018661B0`, remove
`0x018600E0`. LIVE for a body (docs/v2/STATUS.md:56). For a fixed place it needs an object spawned there first; together UNKNOWN.

## E3. Spots
- Every spot is the place of a normal treasure chest of the base game, so the game's designers put it where a player walks to.
  Reachability is that argument, not a walk: UNKNOWN per spot. Some need a story step or a stealth zone (plantations, warehouses).
- Do not dig exactly there: the chest stands on it. Use 4 to 8 m beside it, ask the ground height, and accept only a small height change.
- Names: game text package 176CE0F5, ids 523970-524013 (STATIC). Which forge word belongs to which name is plain for most. Three are by
  elimination and by map position, UNKNOWN: Bahia = Anotto Bay, MarVerde = Cumberland Bay, NanCaves = Petite Caverne.
- "uncharted" is the game's word for nameless islands (text 546856). They need our own wording, for example "a nameless beach".
- Base-game treasure: positions known only for the bodies that carry the maps (GEN_TreasureMap_OnCadaver_*) and the Mayan steles
  (*Treasure*Digging, *_Buried_*). 3 of my candidates within 20 m of one were dropped. The real dig points of the
  treasure maps: NOT found. METHOD entity-name search; COVERED DataPC_CaribbeanSea.forge, all 70,251 named entities; NAMES dig, burie,
  burri, treasure, shovel, X_mark. So a clash with a real dig point is UNKNOWN.

| place | world | x | y | z | source (cell, entity) | note |
|---|---|---|---|---|---|---|
| Andreas Island | CaribbeanSea | 1839.6 | 5450.7 | 0.4 | Cell13646_DataBlock, GEN_Collectible_TreasureChest_B_Andreas_001 | name game text |
| Arroyos | CaribbeanSea | -5031.4 | 1120.3 | 1.6 | Cell09240_DataBlock, GEN_Collectible_TreasureChest_V_Arroyos_001 | name game text |
| Cat Island | CaribbeanSea | 3938.1 | 3115.6 | 3.5 | Cell11358_DataBlock, GEN_Collectible_TreasureChestShared_CatIsland_01_ID1003 | name game text |
| Cayman Sound | CaribbeanSea | -2716.6 | -2808.6 | 0.0 | Cell05418_DataBlock, GEN_Collectible_TreasureChest_B_Cayman_003 | name game text |
| Corozal | CaribbeanSea | -7508.2 | -3887.0 | 0.2 | Cell04229_DataBlock, GEN_Collectible_TreasureChest_A_Corozal_001 | name game text |
| Crooked Island | CaribbeanSea | 5070.0 | 694.3 | 4.1 | Cell08935_DataBlock, GEN_Collectible_TreasureChestShared_CrookedIsland_01_ID1012 | name game text |
| Florida | CaribbeanSea | -1530.7 | 5163.6 | 1.1 | Cell13364_DataBlock, GEN_Collectible_TreasureChestShared_Florida_01_ID1000 | name game text |
| Grand Cayman | CaribbeanSea | -1785.2 | -2852.0 | 0.7 | Cell05298_DataBlock, GEN_Collectible_TreasureChest_V_GreatCayman_001 | name game text |
| Ile à Vache | CaribbeanSea | 5528.5 | -5960.1 | 2.8 | Cell02283_DataBlock, GEN_Collectible_TreasureChestShared_IleAVache_01_ID1058 | name game text |
| Jiguey | CaribbeanSea | 1062.5 | 643.0 | 0.7 | Cell08904_DataBlock, GEN_Collectible_TreasureChestShared_Jiguey_01_ID1037 | name game text |
| Pinos Isle | CaribbeanSea | -2731.7 | -339.2 | 16.2 | Cell07850_DataBlock, GEN_Collectible_TreasureChestShared_Juventud_01_ID1065 | name game text; 52 m to a base-game treasure entity |
| Abaco Island | CaribbeanSea | 1228.0 | 3604.0 | 2.1 | Cell11849_DataBlock, GEN_Collectible_TreasureChestShared_LittleAbaco_01_ID1013 | name game text; 44 m to a base-game treasure entity |
| Abaco Island | CaribbeanSea | 1212.0 | 3691.3 | 0.3 | Cell11849_DataBlock, GEN_Collectible_TreasureChest_A_LittleAbaco_002 | name game text |
| Mariguana Island | CaribbeanSea | 6235.9 | 673.4 | 0.6 | Cell08944_DataBlock, GEN_Collectible_TreasureChestShared_MariguanaIsland_01_ID1043 | name game text |
| Matanzas | CaribbeanSea | -2731.8 | 2414.3 | 2.4 | Cell10538_DataBlock, GEN_Collectible_TreasureChestShared_Matanzas_01_ID1004 | name game text |
| Misteriosa | CaribbeanSea | -3258.1 | -4922.0 | 5.4 | Cell03238_DataBlock, GEN_Collectible_TreasureChest_R_Misteriosa_001 | name game text; 23 m to a base-game treasure entity |
| New Bone | CaribbeanSea | -1025.6 | -6242.1 | 0.3 | Cell01975_DataBlock, GEN_Collectible_TreasureChest_P_NewBone_002 | name game text |
| Salt Key Bank | CaribbeanSea | -114.9 | 2136.4 | 0.2 | Cell10303_DataBlock, GEN_Collectible_TreasureChest_V_SaltKeyBank_005 | name game text |
| Salt Lagoon | CaribbeanSea | 4098.6 | 2108.9 | 1.0 | Cell10336_DataBlock, GEN_Collectible_TreasureChestShared_SaltLagoon_01_ID1028 | name game text |
| Santanillas | CaribbeanSea | -4611.8 | -4267.3 | 0.3 | Cell03867_DataBlock, GEN_Collectible_TreasureChestShared_Santanillas_01_ID1027 | name game text; 53 m to a base-game treasure entity |
| San Juan | CaribbeanSea | -268.7 | -226.9 | 14.5 | Cell07997_DataBlock, GEN_Collectible_TreasureChestShared_StJuan_01_ID1036 | name game text |
| Tortuga | CaribbeanSea | 6181.4 | -2108.7 | 5.0 | Cell06128_DataBlock, GEN_Collectible_TreasureChest_P_Tortuga_004 | name game text |
| Anotto Bay | CaribbeanSea | 1975.3 | -3765.6 | 1.8 | Cell04431_DataBlock, GEN_Collectible_TreasureChestShared_Bahia_01_ID1034 | name by elimination; 24 m to a base-game treasure entity |
| Cumberland Bay | CaribbeanSea | 2872.0 | -2038.2 | 0.3 | Cell06230_DataBlock, GEN_Collectible_TreasureChest_B_MarVerde_003 | name by elimination |
| Petite Caverne | CaribbeanSea | 6532.9 | -3922.0 | 1.2 | Cell04339_DataBlock, GEN_Collectible_TreasureChestShared_NanCaves_01_ID1035 | name by elimination |
| uncharted | CaribbeanSea | -5306.2 | -5046.7 | 2.1 | Cell03094_DataBlock, GEN_Collectible_TreasureChestShared_Uncharted10_01_ID1016 | name game text |
| uncharted | CaribbeanSea | -6211.2 | -835.0 | 2.9 | Cell07311_DataBlock, GEN_Collectible_TreasureChestShared_Uncharted13_01_ID1055 | name game text |
| uncharted | CaribbeanSea | -3408.3 | -1482.6 | 0.7 | Cell06693_DataBlock, GEN_Collectible_TreasureChestShared_Uncharted15_01_ID1017 | name game text |
| uncharted | CaribbeanSea | -5668.4 | -4155.4 | 0.7 | Cell03987_DataBlock, GEN_Collectible_TreasureChestShared_Uncharted18_01_ID1054 | name game text |
| uncharted | CaribbeanSea | -1488.6 | 60.2 | 2.2 | Cell08244_DataBlock, GEN_Collectible_TreasureChestShared_Uncharted22_01_ID1018 | name game text |
| uncharted | CaribbeanSea | 2781.2 | -3800.4 | 6.3 | Cell04437_DataBlock, GEN_Collectible_TreasureChestShared_Uncharted25_01_ID1053 | name game text |
| uncharted | CaribbeanSea | -2089.7 | -3784.8 | 0.7 | Cell04399_DataBlock, GEN_Collectible_TreasureChestShared_Uncharted2_01_ID1057 | name game text |
| uncharted | CaribbeanSea | 5182.8 | -3135.8 | 0.5 | Cell05096_DataBlock, GEN_Collectible_TreasureChestShared_Uncharted30_01_ID1019 | name game text |
| uncharted | CaribbeanSea | 6582.9 | -211.3 | 2.0 | Cell08051_DataBlock, GEN_Collectible_TreasureChestShared_Uncharted34_01_ID1052 | name game text |
| uncharted | CaribbeanSea | -84.4 | 2856.1 | 2.7 | Cell11071_DataBlock, GEN_Collectible_TreasureChestShared_Uncharted42_01_ID1051 | name game text |
| uncharted | CaribbeanSea | -3782.3 | 3243.1 | 0.8 | Cell11426_DataBlock, GEN_Collectible_TreasureChestShared_Uncharted50_01_ID1050 | name game text |
| uncharted | CaribbeanSea | -7209.7 | 595.2 | 2.8 | Cell08711_DataBlock, GEN_Collectible_TreasureChestShared_Uncharted52_01_ID1022 | name game text |
| uncharted | CaribbeanSea | 1072.0 | 5953.9 | 2.2 | Cell14152_DataBlock, GEN_Collectible_TreasureChestShared_Uncharted57_01_ID1023 | name game text |
| uncharted | CaribbeanSea | -2256.8 | 5178.3 | 2.2 | Cell13358_DataBlock, GEN_Collectible_TreasureChestShared_Uncharted64_01_ID1024 | name game text |
| uncharted | CaribbeanSea | -5845.4 | -6580.0 | 3.2 | Cell01554_DataBlock, GEN_Collectible_TreasureChestShared_Uncharted70_01_ID1046 | name game text |
| uncharted | CaribbeanSea | 4429.2 | -6592.4 | 2.2 | Cell01634_DataBlock, GEN_Collectible_TreasureChestShared_Uncharted72_01_ID1026 | name game text |
| uncharted | CaribbeanSea | 5820.1 | 1589.2 | 0.8 | Cell09837_DataBlock, GEN_Collectible_TreasureChestShared_Uncharted73_01_ID1045 | name game text |
| uncharted | CaribbeanSea | -49.7 | 3755.3 | 3.5 | Cell11967_DataBlock, GEN_Collectible_TreasureChestShared_Uncharted75_01_ID1047 | name game text |
| uncharted | CaribbeanSea | -520.9 | -7491.9 | 4.7 | Cell00699_DataBlock, GEN_Collectible_TreasureChestShared_Uncharted7_01_ID1056 | name game text |
| Great Inagua | Hideout | 170.4 | 89.0 | 0.8 | Cell00597_DataBlock, GEN_Collectible_TreasureChestShared_Hideout_02_ID1068 | name game text |
| Great Inagua | Hideout | 208.0 | -90.8 | 11.0 | Cell00438_DataBlock, GEN_Collectible_TreasureChest_V_HideOut_004 | name game text |
| Principe | Principe | 611.4 | -715.1 | 0.1 | Cell00627_DataBlock, GEN_Collectables_TreasureChest_Principe_005 | name game text |
| Principe | Principe | 814.0 | -706.9 | 4.0 | Cell00633_DataBlock, GEN_Collectible_TreasureChest_Principe_002 | name game text |
| Tulum | Cozumel | 71.8 | -177.0 | 1.1 | Cell00042_DataBlock, GEN_Collectible_TreasureChest_01A_005 | name game text |
| Tulum | Cozumel | 133.5 | -57.9 | 1.0 | Cell00108_DataBlock, GEN_Collectible_TreasureChest_01A_004 | name game text |
| Nassau | Nassau | -90.8 | -286.2 | 0.1 | Cell00237_DataBlock, GEN_Collectible_TreasureChest_NAS_001 | name game text |
| Nassau | Nassau | -283.0 | 177.3 | 0.3 | Cell00679_DataBlock, GEN_Collectible_TreasureChest_NAS_005 | name game text |
| Kingston | Kingston | -118.6 | 32.8 | 3.0 | Cell00556_DataBlock, GEN_Collectible_TreasureChest_Kingston_010 | name game text |
| Havana | Havana | 11.0 | -249.4 | 2.4 | Cell00272_DataBlock, HAV_Collectible_TreasureChest_01A_019 | name game text |

Extra, LIVE: player stood at Dry Tortuga dock, CaribbeanSea (-4027.8, 4089.9, 3.9) (N18 runs). It is a fort dock, poor as a treasure place.

## G. Hired men
**Why it stopped** (work\phase6\followers-route.md, oracles\results\N18*, LIVE): four versions, all FAIL at check F4. Spawn, hire (6683 to
6483 reales), dismiss and despawn at 510 m worked. The walk order `0x01793650` ran 86 to 124 times and the man never moved 0.1 m.
The test limit was reached and the code left the build in N27a (MODLOG.md, "N27a").

**The game's own hire system** (STATIC):
- `GroupManipulationManager` (vt 0x026DACE0) picks the group near the player: `0x0160B930` -> `0x015F3380`, kept at manager +0x100.
- The button goes through `0x0160BA10(mgr, group, target, kind)`, which posts a `PlayerInputGroupManipulationEvent` (vt 0x027251E0;
  kind +8, group +0x10, target +0x14). Kinds sent: 1, 2, 5, 6. Orders to a hired group: `0x01BD2020`, kinds 2 to 6.
- The reaction is inside the group's own behaviour `GcLGroupManipulation` (vt 0x02725CF0): members enter through `0x01BFCFA0`;
  entering "in use" is `0x01BD9A30` (logs FACTION_USE); "Become Unhired" is `0x01BE2CC0`; "Reunite With Player" is `0x01BD1830`.
- These are entries of that object's state machine, reached only through its state tables (0x02724xxx). None creates a group; each needs
  the group object, its members and its settings.
- The bodies are data: `Loader_Gameplay_GroupManip_LoadOnDemand` in Havana, Kingston and Nassau holds CHR_G_Prostitutes
  (0x624FA1A45) and CHR_G_DrunkPirates (0x80DB259CF). The CaribbeanSea world has no such loader, so islands have none of it.

**Verdict: no safe call, leave followers out.** Posting the button event for a group already near the player could at most press the
button for him; that is not our own crew, and which kind means "hire" and where the price is taken are UNKNOWN.
Negative "no function grants a group": METHOD callers and vtable references of the functions above, plus a text search of the decompile;
COVERED 0x015C0000-0x01612000 and 0x01BA0000-0x01C0D000 read in part; NAMES GroupManipulation, FACTION_USE, Unhired, FollowerGroup, Recruit,
HiredFaction, Hire. State tables not walked to the end, so formally UNPROVEN. It would be new research, not a small job.

## H. Land hunters
**What feature_manhunt.cpp does** (STATIC, 900 lines): once a second it adds "heat" when non-player people lose health, with tiers at 35 and 70,
falling after 45 calm seconds. In a tier it picks the nearest existing soldier 4 to 60 m away; if none qualifies, any person with health
(lines 819-840, can be a civilian). It writes that person down as "hunter" and watches his health for up to 90 s. It spawns nobody and makes nobody
hostile or searching. File header: no engine writes.

| line | text | reaches the player |
|---|---|---|
| features.cpp:606 | "Wanted: soldiers are looking for you" | YES, on dispatch, at most every 5 minutes. **False claim.** |
| features.cpp:272 | "The law" / "Manhunt on land: heat %.0f, tier %d" | YES, Empire page. **Misleading.** |
| features.cpp:271 | "Completed contracts win influence. A port the Brotherhood holds pays better and forgets your crimes faster" | YES. Last part is only our heat. |
| feature_manhunt.cpp:341 | "WANTED: Hunter eliminated" | journal only |
| feature_manhunt.cpp:344 | "WANTED: You were killed - hunters pull back" | journal only |
| feature_manhunt.cpp:347 | "WANTED: Hunter lost contact" | journal only |
| feature_manhunt.cpp:407 | "WANTED: Hunter dispatched (Tier %d)" | replaced by features.cpp:606 |
| feature_manhunt.cpp:497 | "WANTED: Hunter lost (world change)" | journal only |
| feature_manhunt.cpp:665 | "WANTED: Tier %d heat %.0f" | journal only |
| feature_manhunt.cpp:896 | "Manhunt: Tier %d heat %.1f (offenses %d)" | never shown: Manhunt_DescribePanel has no caller in src |

The same trick is in feature_nemesis.cpp (land captains are "conscript" people, lines 597-636). Its notices are NOT silenced:
:233 "NEMESIS: name, title - trait", :310 and :451 "escaped", :433 "NEMESIS SLAIN", :436 "driven off", :445 "prevails", and the ones at :539, :630.
They fire only if Nemesis_Enable is 1 (default 0, log.cpp:774). In work\phase6\release\AC4LivingCaribbean-FULL.ini Manhunt_Enable=1 (line 23) and there is no Nemesis_Enable line, so only the manhunt texts are live there.

**Can real ones be made?**
- Spawning: yes in principle. AC4-SDK v2/engine/spawnlib.cpp replays a request the engine itself made: cdecl `0x00569560(spec, owner, ctx, 0, 0)`.
  LIVE T8 (D:\AC4-SPAWN\src\docs\evidence\spawn-lib-2026-11-28.md): 28 host + 27 guest NPC, no crash in 411 s.
  Never shown there: that such a man hunts the player.
- Who is resident (STATIC, `Loader_Character_GamePlay_Enemy_*` in the world files): Havana Spanish, Kingston and Nassau British, CaribbeanSea
  both; Soldier, Gunner, Agile, Brute, Captain. Great Inagua has its own Spanish loader. That a loader keeps them loaded at every moment: UNKNOWN.
- Rules paid for with crashes: use only armed specs (spec +0x1C object valid, else AV 0x6B3CE3); not while the spec's request is in state 1 or 2;
  follow the spec destructor `0x00501DF0` and request destructor `0x0079C640` (else AV 0x69D0A5, 0x198F274); never copy a body
  (world unload crash); never remove a body with World::RemoveEntity (3 of 3 crashed), only through `0x0079B920(req, mode)`.
- Size: about 1,400 lines (spawnlib + spawnkey) and at least 3 hooks. Search and attack orders are still missing after that.
- Guards from data (map editor) are LIVE but are fixed posts and patrols, not hunters.
- No native land bounty hunter: work\phase5\re\MANHUNT-SPAWN-CLOSURE.md, notoriety spawner `0x013CE110` makes ships only (UNPROVEN, not NEGATIVE).

**Cheap honest option: the game's own land notoriety.** Manager `[0x04DECBE0]`, logic at +0x0C, land level at logic +0xD8, points +0xE0.
```
if ([mgr] && [mgr+0x0C] && thiscall 0x01271A30(mgr, 0))           // game allows a change now
    thiscall 0x0126FAC0(mgr, level /*0..3*/, points, 0 /*lock*/, 0 /*land*/, 1, 1);   // retn 18h
```
LIVE that it sets and clears the level (S-notoriety arm 1 PASS, arm 0 control PASS, AC4-SDK docs/v2/evidence/integration-2026-12-05.md).
UNKNOWN what guards do at a higher land level: AC4-SDK docs/v2/design/shared-notoriety.md section 1.3 found no soldier code that reads it.
So the text may say "Your name is known here: wanted level raised", never "soldiers are looking for you".

**Recommendation: take the land manhunt out.** Real hunters are not proven end to end and cost a large, crash-prone port.
Sea hunters (native_hunt.cpp) are real and stay.

What goes:
- feature_manhunt.cpp whole: Manhunt_ResetRuntime, _Init, _OnWorldLeave, _OnHealthRecord, _Tick, _DescribePanel and the Mh* helpers; remove it from the vcxproj and build.cmd.
- features.h: 78 REQ_CLONE_MANHUNT, 87-88 FEV_HUNTER_KILLED / FEV_HUNTER_RESOLVED, 174-180.
- features.cpp: 28 and 78 (index 0 of 4: keep the slot or renumber all), 130-165, 272, the last words of 271, 412, 600-606, 775-835, 957-969, 1068, 1113, 1121; 557 (default name).
- feature_empire.cpp 286-288 (influence per hunter kill) and the heat_decay_mult effect: it has no reader any more.
- feature_nemesis.cpp 349-360: captains are promoted from hunter results, so without the manhunt no new land captain appears; 416 uses the hunter timeout.
  Take the land captain part out in the same step, or it keeps labelling bystanders.
- log.cpp 655-672, 697, 715-772, 841-843, 854, 864; line 607 (test text). Options that go: Manhunt_* (19 keys read there), Empire_InfluencePerHunterKill, Empire_BrotherhoodHeatDecayMult (698, 844-846), Nemesis_HunterSource.
- probe.cpp 1670-1673 (log line).
- state.cpp 467-556, 778, 938 on, 1119: KEEP the reading so old saves still load; write an empty block.
Before removing: check whether Contracts or Empire use the health queue (features.cpp:1113 region) for anything else. Not traced.
