# In-game editor, Far Cry 4 flow (2026-12-17)

Binary: AC4BFSP.exe 1.08 (IDA `D:\AC4-RE\ida\AC4BFSP.exe.i64`). Code: `asi/ac4mapcreator.cpp`, `asi/overlay.cpp`.
Test copy `D:\AC4-MAP\game`, sea save at the Dry Tortuga fort. Frames in `D:\AC4-MAP\evidence\` (edcam_*, ghost_*, ui_*, pt_*, pk_*).

## Render camera (C90)
METHOD: differential scan for the camera position (work/cam/camscan.py), owner classes by vtable slot-5 getter (who.py)
-> AC2FreeRoamingCamera object +0x10 pos, +0x20 quat. A debugger attach hung the game (twice), so writers were found
with an in-process DR0 write watch in the plug-in (watch.txt <hex>): sub_41A060 / sub_417650 copy the active camera into
0x2ABE530/0x2ABE540; sub_413C00 (render frame, from sub_4EE150 <- sub_636340 <- frame function sub_46FDF0) blends them and
calls sub_40C1E0 (stdcall pos*, quat*, fov*; camera shake), then builds the view (sub_5B9DB0).
Hook: detour sub_40C1E0 (prologue 53 8B DC 83 EC 08), overwrite pos+quat after the original.
COVERED: AC4BFSP.exe only; AC4BFMP.exe not checked. VERDICT: VERIFIED-LIVE (edcam_1..4: view leaves Edward, flies, turns).

## Pad
The exe's XInputGetState IAT slot is wrapped when the editor opens (chained over whatever is there, e.g. the test pilot).
While editing the game sees a neutral pad (minimap stops turning, Edward stands). VERIFIED-LIVE.

## Cursor
Engine ray (AC4-SDK pilot_world.cpp recipe) from the camera along its forward axis (+Y local), layer 11 (= OnlyStatic in
CollisionFilterInfo, so the preview never hits itself). Called on the frame function's thread: no fault in 6 runs.
Preview sits at the screen centre (ghost_c, ghost_d). VERIFIED-LIVE.

## Preview, place, turn, undo
objsdk recipe (Instantiate 0x527BA0, SetPosition 0x431490, AddEntity 0x70E860, RemoveEntity 0x70E880) from the same thread.
Turn: rows +0x10..+0x3F rewritten, then SetPosition (calls sub_637B40). Placed props visible (ghost_e), undo removes (ghost_f),
45 degree turn visible (ui_7). Solidity of placed props in this path: NOT TESTED.

## Library
Entities in the world list (world+0x80 / +0x84) whose components are only Visual / RigidBodyComponent / GuidanceSystem /
InertComponent / VisualProxyComponent, named through the world record's u64 at +0xC (live: record of 34C860A0 held
0x092072C590 = CAR_F_Debris_SmallBrickPile_01A_009 in the CaribbeanSea catalog). 736 candidates -> 48 objects, 3 plants at the fort.
Pictures: back-buffer crops while each item hangs 7 m in front of the camera (photo tour on first open).

## HUD (C92)
String "ToggleHud" (0x26BC970) registered at 0x13D3C2B with handler sub_13A22A0: push/pop HUD mode 14 on *0x4DE3788 via
sub_1343680 -> sub_133FD70 / sub_1346460 -> sub_1345150. Called from the frame thread: HUD gone (ui_3), back after play-test (pt_3).

## Play-test
BACK: SetGlobalMatrixInternal sub_528200(player, matrix, 1) to the cursor, editor off. Edward stood on the fort wall (pt_3).
First version also let the game see BACK (world map opened, pt_2); fixed by holding the button from the game until released.

## Pack (C91)
placed.txt lines carry the source id and the posed matrix; tools/packplaced.py maps id -> cell from the catalog CSV and writes
build-mod adds; `ac4map build-mod DataPC_CaribbeanSea.forge` -> Mods/MapCreatorPlaced (Cell12192_DataBlock 1132 -> 1135 records).
Run with the mod, editor placed nothing (pk_3, "0 placed"): the cannonball crate and the cargo bundle are where they were placed
(pk_1). Control, same view without the mod (pk_4_control): both absent. VERDICT: VERIFIED-LIVE for 2 visible of 3 adds
(the third, the shipping crate, sits under the view centre and is not distinguishable from the preview in pk_3).
NAMES: the mod carries Ubisoft companion files - share placed.txt / the edits, not the forge.

## Save map button (left stick click)
SaveThread: placed.txt -> MapCreator\edits.json -> MapCreator\ac4map.exe build-mod (hidden, below-normal priority) into
MapCreator\build; next start, DllMain moves the forge to Mods\MapCreatorMap (before ModPackages opens mod forges: its log
line "[ModPackages] Mods\MapCreatorMap overrides file 31471913259" came after the move).
Run 02:08: 2 placed, save took 13 s (exit 0, Cell12192_DataBlock 1132 -> 1134). Next start, no editor placements: world list
holds entities at exactly the placed points with build-mod's new ids 0x2A20B30001 (-4027.77, 4089.92, 3.53) and
0x2A20B30012 (-4025.25, 4087.55, 3.72) (work/cam/near.py). VERDICT: VERIFIED-LIVE. Forge is fixed to DataPC_CaribbeanSea.

## People / Ships / Quests tabs (life from spawner copies)
List: `examples/lifelist.rs` -> MapCreator\life.txt (273 lines: 38 guard, 79 people, 12 animal, 24 birds, 9 keg, 101 pickup,
10 ship models). Same filters as Map Studio (life_kind + life_problem, no own-cell-only, no SQ/AVT/ASC mission sources; ships:
the NAV_SCH_SFleet_Rank01 spawner with the models in the world's build tags). Nothing spawns while editing: a marker + a placed.txt line.
Save writes `into` = the cell under the placement (Map Studio cellAt), falling back to the source cell.

Guards, run 02:38: 2 guard spawners from Cell10538 copied into Cell12192 at the wall (-4027.77,4089.92,3.53) and (-4025.25,4087.55,3.72).
After a restart: 3 role-1 characters at (-4027.2,4088.7,1.9), (-4025.2,4086.9,3.7), (-4025.2,4088.2,3.8) (pilot scan; 61 chars).
Control without the mod: 0 role-1 characters near, 58 chars. Picture guard_zoom.png: Spanish soldiers on the wall. VERIFIED-LIVE.

Ships: a copy written into Cell00196_LongRange (the fort's sea area, where the save starts) kept the game on the loading screen:
3 of 3 runs (-4015,4102,-1.8 / z 0 / -4035,4390). Into Cell00162 (-5400,2480) and Cell00163 (-4900,2400; -4035,4390; -4600,4180)
it loaded (4 of 4). Control without any ship: loads. Cause NOT KNOWN. Editor now writes every ship into Cell00163_LongRange.
The spawner record is in the world at the placed spot (around.py), but no ship was seen at (-4600,4180) with Edward on foot 570 m
away (ship_3.png). Map Studio's ship runs were checked while sailing; launching here is UNVERIFIED until a sailing run.
Ships, sailing run (shiprun.sh, travel goref D01347272, steer): spawner copied into Cell00163 at (-4900,2400): "new schooner (-4900, 2400, 0)"
at 0 s (shipwatch). VERIFIED-LIVE for that spot. Copy at (-4600,4180) into Cell00163: steered to 180 m; a schooner first seen at (-4601,4742) at 94 s,
x within 1 m, y 562 m off. Whether that is ours (sailing off) is UNVERIFIED.

## Quests tab (quest items + goal)
life.txt "quest" lines: Map Studio's pickup source (first pickup passing life_problem + fit_pickup: Cell02951 0x8807C314C) x the 12 LOOKS the
Caribbean forge holds (light + 11 objects). Placement stores a uid (kept for good) and the look; save writes Add.quest {uid, name, word
"piece of art", goal 1, look} and goals [{id 1, reward 500}]; build log "2 quest items, 1 goals".
Run 03:20: light at (-4027.77,4089.92,3.53), machete at (-4029.19,4086.32,1.66), both into Cell12192. After a restart: runtime entities at both
spots (light hovering at z 4.8). Edward teleported next to the machete and walked: its entity gone. Then onto the wall by the light and walked:
light gone, HUD 6333 R -> 6833 R (q_7.png, "upgrades available" note), = the goal's 500 reales once both are owned. VERIFIED-LIVE.
Not seen: the "piece of art" line (frames missed it), save + reload.

## Weather tab: time of day
World component list (world+0x28, u16 count +0x2E): #36 TimeOfDayManager = *(world+0x8F0) (wcomps.py, live). Differential 10 s: mgr+0x18C
14.388 -> 14.468 (hour). Writing it: overwritten at once. DR watch on it: writer 0x414C18 in sub_414B30 (thiscall mgr), which copies
**(float**)(mgr+0xB4) into mgr+0x18C. mgr+0xB4 = 0x27485B8 (static .data float). Writing 22.0 there: read back 22.02, 22.04, 22.06 and the
fort went to night (tod_22.png vs q_8.png). Editor: Weather tab, 8 times + "keep this time" (rewrites the hour each frame from the camera
hook) + "let time run". Night and Sunset taken from the tab (w_night.png, w_sunset.png). VERIFIED-LIVE. Rain / storm: NOT FOUND yet
(strings ActionWeatherPreset, WeatherPreset, SeasonWeatherSaveData have no code xrefs in the idb; method: find_regex + pointer search).
The chosen time is not saved into the map yet (a data-only map has no clock setting found).
AC4BFMP.exe not checked for any of this.

## Weather tab: weather presets
SeasonWeatherSaveData serializer 0x6B4300 (defined as a function this session) saves SeasonDescriptor (0x9D5EE15D, AC4Tweaker dictionary)
and WeatherPreset (crc32 0x3BF20C6F). Weather code band 0x6C0000: sub_6C3370 thiscall(season, preset, float blend) sets the preset
(called by the game with 1.0 in sub_6C49E0), reads world+0x91C (= TimeOfDayManager live) whose +0x28 handle is the Season.
Live: Season 34A30750, Season+0x3C/+0x42 = 5 WeatherPreset objects (file ids 3683240DE, 6A96F8141, 5F28214CD, 6065B965A, 804660F94).
Calling it from the editor frame for each: log "preset N set", look changes at once: 0 sunny and dry, 2 wet shine, 3 dark storm with rain
(wx_s.png: same view, 0 vs 3). VERIFIED-LIVE. Names in the tab are from those pictures, not from data. A rain shower that came on its own
(ts_all.png, 4 min) changed no field of the TimeOfDayManager (differential of 16 dumps) - the state is in Season, not there.

## Terrain on the Caribbean Sea (static survey, not built)
`examples/islandground.rs` over DataPC_CaribbeanSea.forge: 0 records match ground::is_solid (`_Terrain_` + `_LargeMesh_`, the Cozumel form
the ground tool reshapes). The islands use per-island chunks instead: MeshShape `<island>_Terrain_LOD0_Chunk_NNNN_MeshShape` in cells
(139 B22B3E61 terrain records) and TerrainChunkMesh `<island>_Terrain_LOD1_Chunk_NNNN` as entries of their own (350 E1C72FA2).
So Terrain/Paint on the sea map need the ground tool extended to these chunk shapes first. Whether the chunk MeshShape body uses
the same layout as the LargeMesh: UNVERIFIED.

## Library: every object in the game (2026-12-17)
Source list: Map Studio `/api/guests` (props, town people, guards, animals of Havana, Kingston, Caribbean Sea, Hideout, Nassau,
Principe that pass the studio's copy checks), `tools/mkcatalog.py` -> MapCreator/catalog.txt, 2006 rows. Pictures: `tools/thumbs.js`
run on the studio page (its /api/prop, /api/mesh, /api/mat) with `tools/thumbserve.py` saving MapCreator/pics/<HEXID>.png.
In game (run 04:04): "catalog: 1505 more (objects 1346, plants 88, people 284)" after the 48 live items; strip shows "N of 1347",
pictures from disk (WIC), hold to scroll, RB + left/right by letter (cat_strip.png, cat_5.png).
Catalog items are not loaded, so a placement is a marker; the save copies from the source map (build-mod `from`, nearest
sea-map cell when the cell under the spot has no file).
Run 04:09: placed "BenchPub (Havana)" (7DB27F9E0, Havana Cell00236) and "ALL Barrel Net" (B00AD38D7, Caribbean Cell04338, not
loaded at the fort), saved (build-mod exit 0, 8 s, into Cell12192). Restart 04:10: world entities 2A20B30001 at
(-4056.94, 4057.12, 24.47) and 2A20B3000C at (-4065.61, 4055.88, 22.08), the placed spots; bench seen in picture cat_after2.png.
VERDICT: VERIFIED-LIVE (2 of 2). NOT covered: people/guards/animals from towns placed on the sea map.

## Terrain and Paint tabs as land pieces and ground covers (2026-12-17)
Around the fort (-4035, 4087, 400 m, catalog CSV) the island is placed pieces: CAR_N_Islet_*, CAR_F_Islet_Tropical_*, CliffRocks,
CliffCoastBeach, SF_PH_Ground plates. No `_Terrain_` record there. Chunked height ground (MeshShape `_Terrain_LOD0_Chunk_`) exists
for 16 small islands only (103 shapes; they parse with ground::solid_mesh, 99%+ points on the 2 m grid) - NOT edited yet.
So: Terrain tab = land pieces (IsLand: islet, cliff, coast, beach, sandbank, boulder...), 83 items; Paint tab = ground covers
(IsCover: ground, floor, sand, grass, seabed...), 79 items (ter_1.png, paint_1.png).
Run 04:19: placed "Islet Medium Bottom (Principe)" in the bay at (-4094.87, 4077.00, -3.44), saved (exit 0). Restart 04:20:
entity 2A20B30001 at that spot; picture ter_after.png shows the bay filled by the new islet (before: paint_1.png).
Walk: play-test put Edward on it at (-4098.32, 4080.25, 2.80); stick forward 3 s -> (-4094.98, 4077.10, 2.78), standing on it (islet_walk.png).
VERDICT: VERIFIED-LIVE. NOT: a height brush; guards walking on it (navmesh).

## Detail level (LOD) per placed piece (2026-12-17)
Data: an entity's Visual names a LODSelector (class 0x51DC6B80) that is a record of the cell (CAR_C_ALL_Barrel_Net_002 in Cell04338:
selector 0xABEECE04E, levels mesh 0xA7E17644A @20 m, 0xABEECE05A @40 m, 0xD33441E3F @80 m, none @160/320; examples/lodinfo.rs).
build-mod `Add.lod` (modmap::set_detail): the copy gets its own selector under a new id: "full" = level 0 switch = last level's
switch; "low" = every level's model = the last one; "far2"/"far4" = every switch distance x2/x4. Editor: RS cycles Normal/Full/Low/
Far x2/Far x4 (shown bottom right, saved as l:N in placed.txt).
Run 07:56: three barrel nets saved Normal / Full / Low; restart: entities 2A20B30001, 2A20B3000D, 2A20B3001A at the spots.
Runtime (work/cam/lodrt.py, Visual -> LODSelector objects): retail selector 3726FB10 distances 20/40/80/160/320, level models
2D9BBFF0, 2D9BC158, 2D9BC928; copy "Full" has selector 372D33D0 with distances 80/40/80/160/320 (since changed to 80/80/80/160/320 so the order holds; unit test detail_modes) and level 0 = 2D9BBFF0; copy "Low"
has 372D3480 with all three level models = 2D9BC928. VERDICT: VERIFIED-LIVE that the game loads each copy's own levels.
NOT verified: how the game picks a level with that data (no picture comparison yet; the "Full" order 80/40/80 is not checked against the
selection code), Far x2/x4 in game (placement in that run missed the ground).

## Select and change the map's own objects (2026-12-17)
RB + A picks the nearest world entity (world list +0x80/+0x84) within 6 m of the cursor that is in names.txt, lives in a Cell
datafile (not a mission layer) and has only scenery components (IsScenery, the library's rule). A moves it to the cursor, X/Y turn
15 deg (rows of +0x10.., then SetPos 0x431490), RB + triggers raise, RS detail, B delete (500 m down live), RB + B done.
MapCreator/changes.txt; save writes build-mod moves / hides, and for a detail change hides the original and adds a copy with `lod`.
First try picked a dead body and a mission marker (DataBlock_NGL_F_DryTortuga_Hostile_Land_Body): fixed by the Cell + scenery rule.
Run 08:25: moved CAR_F_SmallRocks_03_016 (AD5887DA7) to (-4035.82, 4037.32, 13.24) and turned it; deleted GEN_PlantVineWallFlat_02_077
(AD5887DED), gone on screen at once (select_edit.png, bottom pair); CAR_F_SmallRocks_01_028 (AD5887D8D) set to Low. Saved 08:29
(1 moved, 1 added, 2 removed). Restart: AD5887DA7 at (-4035.82, 4037.32, 13.24); AD5887DED at z -481.05; AD5887D8D at z -486.77 and
its copy 2A20B30001 at (-4038.12, 4030.37, 13.23). VERDICT: VERIFIED-LIVE.
Found: that rock has one Mesh and no LODSelector (examples/lodinfo.rs), so its detail had nothing to change; the copy keeps the one model.
Fixed: saving with changes only (no placed.txt) failed ("cannot open placed.txt") - placed.txt is now optional.

## Time and weather saved with the map (2026-12-17)
Weather tab picks are kept (MapCreator/settings.txt) and the save writes Mods/MapCreatorMap/mapsettings.txt
("hour H hold 0|1 weather N"); the plug-in applies it ~10 s (600 frames) after a world with a player is up. Plug-in needed: no
data-only way to fix the clock or the weather was found (not searched beyond SeasonWeatherSaveData, which is save-game data).
Run 08:41: Night, Storm, "keep this time" -> settings hour 2313 hold 1 weather 3, saved. Restart 08:42: "map settings applied: hour 23.13
hold 2313 weather 3"; game hour 0x27485B8 read 23.131 twice 30 s apart (held). map_settings.png (night). VERDICT: VERIFIED-LIVE.

## Picture preview for items not loaded here (2026-12-17)
tools/thumbs.js radii() measured 1824 catalog objects (bounding sphere r, zmin, zmax from the studio meshes) into MapCreator/radii.txt.
The overlay draws the item's picture centred on the cursor + bbox centre height, 2r / (z tan(fov/2)) half-heights wide (the picture
was rendered with the sphere filling it). Run 08:54: "sizes: 1824"; islet (Principe) and Havana bench shown at the cursor at their size
(picture_preview.png; the islet's size matches the islet placed in the 04:19 run). A flat picture, not a 3D model: it does not turn
with the camera or with X/Y. VERDICT: VERIFIED-LIVE (drawn, size plausible; size not measured against the placed object).

## Performance: saved map vs none (2026-12-17)
Meter: `perf N` in watch.txt; frame time = time between render-camera calls (sub_40C1E0 hook), avg fps / median / p99 / worst.
Stress map: 300 objects (60 kinds of Caribbean props) in rings 20-136 m around (-4040, 4060); mod forge 296 MB (751 companion files copied,
192 MB). Same save, same start spot, player idle, game window shown (show.flag), other test mods present in both.
- With map: 27.0 / 27.3 / 27.3 fps; median 36.39 / 36.08 / 36.11 ms; worst 45.5 / 45.8 / 46.3 ms. Memory 841 MB private.
- Without (MapCreatorMap parked): 28.0 / 28.1 fps; median 34.79 / 34.54 ms; worst 49.9 / 49.9 ms. Memory 830 MB private.
(A first "without" run was void: the mod folder was still locked by the running game, so it ran with the map.)
VERDICT: 300 added objects cost ~1.5 ms median (~4%) and 11 MB; worst frame not worse. That 300 retail objects would cost the same:
NOT measured. The low base rate (28 fps) holds in both runs; its cause is not looked into. "perf: first world with a player" fires
during loading (5 s) and is not a load time.
