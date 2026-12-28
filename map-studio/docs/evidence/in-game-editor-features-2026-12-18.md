# In-game editor: copy, start point, patrol walks, quest goals (2026-12-18)

Test copy `D:\AC4-MAP` (krys's map "Pirate Cove", own map on DataPC_Cozumel). Pad driven with tools/pilot.py (PadIndex 0 during
the runs, 3 afterwards). krys's placed.txt was restored afterwards (identical to scratch/placed.krys2.txt) and the map saved again.

| Feature | Buttons | Check | Verdict |
|---|---|---|---|
| Copy a selected piece | RB + Y while selected | log `copy: 3m rubber pile01 -> tab 4 item 0`, A put a copy 5 m away (111 placed), two B undid both, placed.txt SAME as before | PASS |
| Edward's arrival point | Weather tab, "Edward arrives here", A at the cursor (turned with X/Y) | start.txt 73.709 -35.965 13.479 180, edits.json own.start/turn, after a restart `pilot status` pos (73.71,-35.97,13.55), row0 (-1,0,0) | PASS (`docs/shots/start-point-arrival.png`) |
| Patrol walk | select a placed patrol soldier, RB + X per stop (again on a stop: wait 0/5/10/20 s; on the first stop: round), RB + RS clears | gold lines and stop marks drawn (`docs/shots/patrol-route-editor.png`); route saved as `"route"` | PASS (editor) |
| Soldier walks the drawn route | | Havana soldier 9992F28D7, route 70,-16 -> 70,-20: scan every 3 s for 75 s shuttled 70.0,-17.5 <-> 70.0,-18.5 on x = 70. Without the route the same soldier walked his own way (81.7,-5.3) | PASS (the line); wait times UNVERIFIED |
| Quest goals | Quests tab: Goal: Reach a spot / Find items / Defeat soldiers / Wait 30 s / Reward / Start over | panel "THE MAP'S QUEST" (`docs/shots/quest-q1.png`); quest "go (55,-11.3) r 6, wait 30": on arrival "Get to the marked place", after the walk "Wait here", 34 s later 6333 R -> 6833 R | PASS (go + wait); find / defeat steps written the way Map Studio writes them (proven there 2026-12-16), not run from the in-game editor |

## Findings
- **People only stand on walking ground (navmesh), which the save makes from the land only** (`ground::walk` ->
  `walkland::bodies`). The spot (73.7,-36.8) that looked like raised ground is the top of the cave piece "Tunnel: straight 9 m"
  (68,-32, z 1.02); the walking ground there is the tunnel floor, z 0.82 (example `navat` on the installed forge). No walking
  ground at (86,-9), (80,-10), (70,-12), where StreetDirt / Water Temple TopFloor pieces stand: `in_the_way` marks spots where a
  placed thing's collision is 0.35..1.8 m above the land. (70,-16) has it at z 9.2; (75,-25) at 4.65..7.13.
  A soldier off it never came (73.7,-36.8: a sea-map Brute and a Havana soldier, also in grid cell Cell00106); the Havana soldier at
  (86,-9) came and walked to walking ground; a walk 86,-9 -> 70,-12 stopped him at (80.1,-10.1).
  METHOD pilot `nav` / `navline` (sub_47A980 / sub_47EA80), pilot `scan`, example `navat` on the built forge. COVERED this map,
  two soldiers, 5 builds. NAMES OnNav / NavLine (ac4mapcreator.cpp), in_the_way / walk (ground.rs).
  The editor now says so: placing a soldier or townsfolk off the walking ground gives a red line; a walk stop off it, or not in a
  straight walk from the last stop, is refused. (Caveat: the live check sees the walking ground of the map as it was last saved.)
  Open: walking ground on top of placed floors (walkland makes it from the land only).
- The top cell is fine for characters (soldier B came there); the grid-cell change was reverted.
- Sea-map soldiers ("Brute", "Agile" ...) were not seen on own maps before either (life-on-own-maps-2026-12-16.md); the Brute
  stood off the walking ground here, so this run does not settle it. UNPROVEN.
- A finished quest is remembered by its uid; the test used uid 0, so new quests pick 1..13 and "Start over" picks a new one.

## Files
`asi/ac4mapcreator.cpp` (CopyToHand, LoadStart/KeepStart/WithStart, RouteStops/RouteText/WithField/Walker/OnNav/NavLine,
QStep/LoadQuest/KeepQuest/AddQuestItems, save: route, mark, missions), `asi/overlay.cpp` (quest panel, start icon),
`asi/editor_view.h` (quest lines). Test aid: `find TEXT` in watch.txt now looks in every tab.

## Sets and roads (2026-12-18, later)

| Feature | Controls | Check | Result |
|---|---|---|---|
| Sets (Far Cry collections) | RB+A select, RB+X gather (again: let go), RB+Y makes the set; first tiles of Objects; A puts it down turned by X/Y; B undoes all pieces in one step; RB+B on the tile throws the set away | 3 pieces gathered, set made, put down over water, then B | PASS: 109 -> 112 placed, B -> 109, placed.txt SAME as krys2; sets.txt kept relative offsets; set 1 thrown away from sets.txt |
| Roads | Terrain tab: Road: dirt path / stone road / sand track. A starts, A lays each leg, A on the last point ends | 2 legs (11.6 m + 14.7 m), saved, restarted, Edward placed on the road | PASS (paint only): dark dirt strip in the built map, Edward stands at 8.82 |

Road levelling finding (static + live, not yet understood):
- With a "flatten" touch every metre (radius 3.5, strength 1) the built map DRAWS the road as a ditch with grassy walls, but the ground under it is flat:
  probe grid 54..63 x -16..-8 gives 8.3..9.4 with no step, and Edward walks across at 8.53..8.82.
- Same with level = straight line between points and level = ground height evened over 9 m; same with mud paint. Paint alone (flatten lines removed from ground.txt, same build): no ditch.
- So the visual comes from the builder's sculpt path for these small flatten touches (crates/ac4map/src/ground.rs apply/tile/plant), not from the paint. UNVERIFIED which step.
- Roads ship paint-only; the Flatten brush stays for levelling by hand.

## Free turn, tilt, budget meter, search (2026-12-18)

| Feature | Controls | Check | Result |
|---|---|---|---|
| Fine turn | LB + X / Y: 1 degree (hand and selected) | statue turned with LB+Y | PASS: yaw 0.0 -> 1.0 in placed.txt |
| Tilt | LB + d-pad: 5 degree steps (hand: forward/sideways in its own turn; selected: about its own right side / forward line). RB+RS straightens the hand | statue tilted 30 deg sideways, saved, restarted | PASS: matrix row0 (0.866 0 -0.5), statue leaning in the built map (docs/shots/tilt-saved-map.png); undo back to SAME |
| Budget meter | the rule under MAP CREATOR fills with pieces used of 4096 (amber > 75 %, red > 90 %) | header "109 of 4096 pieces" | PASS (looked at) |
| Search | LB + RS (or F3), type, left/right next/before, A/B/Enter done | "barrel" 21 found, "crate" 22 found; right x3 -> 4 of 21 | PASS |

Tilt applies to objects only (kinds prop, thing); people, animals, ships, quest items stay upright.

## Sets from the map's own objects (2026-12-18)

- RB + X on a selected map object (sea map) gathers it; RB + Y makes the set around the selected one. sets.txt is shared by every map.
- A map object is stored as the catalog piece it copies: instance name "GEN_Barrels_01A_107" -> catalog "GEN_Barrels_01A" (887B04508).
  The library keeps one tile per name, so a catalog piece without a tile of its own is made into an item from its catalog row when the set is put down.
- Check: 4 objects of a Havana dock gathered at -4037,4085 (2 barrel racks, broken items, fish trap) -> set; put down on Pirate Cove at 62,-17; saved; restarted.
  PASS: all 4 in the built map (docs/shots/set-from-havana-in-own-map.png). Then placed.txt restored (SAME, 109) and re-saved.
- Fixed in passing: selecting a map object used to make a no-op "change" (EditSelected called ChangeOf every frame), which a save wrote as a move. Now only an edit makes a change.
- The set is kept in sets.txt as "Havana dock".

## Stale second copy of the editor in the test copy (found 2026-12-18 06:50)

- D:\AC4-MAP\game\plugins\AC4MapCreator.asi (build of Dec 17 12:43) loaded beside game\AC4MapCreator.asi on every start
  (plugins\AC4MapCreator.log: a "loaded" line for every run up to 06:44 today; "editor camera on" 87 times, last Dec 17 17:31).
- Two copies hooked the render camera and the pad; on Dec 17 both opened the editor camera. UNVERIFIED that this caused krys's
  camera / right-stick complaints of Dec 17, but it is a plausible cause: two editors moving one camera.
- Moved out to D:\AC4-MAP\scratch\stale-plugin\ (not deleted). Only game\AC4MapCreator.asi loads now.

## Mood: fog (2026-12-18 07:10)

RE (AC4BFSP.exe, static): sub_914010 (the only caller of sub_932B30, xref 0x913578) takes v3 = *(*(this+136)+0x5C) and passes
v3+192+2016 = +0x8A0 as the fog source to sub_932B30, which copies near +0x58 / far +0x5C (both x +0x60 multiplier), split +0x64,
falloff +0x68, mist +0x70 into the frame's fog constants. Live: *(world+0x5C)+0x8A0 is class "WorldFog" (ClassName read), defaults
near 12 far 4000 mul 1.0 split 0 falloff 12.7 mist 0.2 on the own map. So *(this+136) is the World object: VERIFIED live.

Feature: Weather tab, 6 items "Fog: the game's own / clear air (x3) / light haze (x0.6) / misty (x0.25) / thick (x0.1) / pea soup (x0.04)".
The plug-in writes the multiplier every frame from the render-camera hook. Kept in settings.txt and mapsettings.txt as "fog N" (x1000).
Weather undo (B) covers it.

| Check | Result |
|---|---|
| watch "fog 0.05" in the editor | PASS: mul 0.050 read back, view turns to white haze (shots/fog-pea-soup-live.png) |
| Pick "Fog: thick", save, restart | PASS: "map settings applied: fog 100", thick blue-grey fog in the built map (shots/fog-thick-after-restart.png) |
| Pick "the game's own", save, restart | PASS: mapsettings.txt removed at install, mul 1.000, clear view (shots/fog-back-to-game.png) |

Note: a save is installed on the next start (InstallSavedMap), so mapsettings.txt in Mods changes only after a restart. Not a bug.
krys's map back: placed 109, ground 411, settings all -1.

## Mood: colour of the air (2026-12-18 07:27)

Live dump of WorldFog (own map, noon): +0xAC..+0xB8 = (0.659, 0.812, 0.918, 1), +0xBC..+0xC8 = (0.745, 0.808, 0.859, 1); sub_932B30
copies a2+172..a2+196 (= +0xAC..+0xC8) into the frame's fog constants (this+36..60). Writing both rgb triples every frame turns the haze
that colour (test aid "fogset OFF VAL", then the feature). Note: watch.txt commands sent 0.6 s apart got lost (the file is overwritten
before the plug-in reads it); send one command per ~1.5 s.

Feature: Weather tab, 7 items "Air: the game's own / golden dusk / swamp green / storm grey / cold blue / blood red / night ink".
Kept as "air 0xRRGGBB" in settings.txt / mapsettings.txt; the game's colours are kept on first change and put back on "the game's own".

| Check | Result |
|---|---|
| Each colour with thick fog | PASS: shots/air-colours.png (6 tints, looked at) |
| Swamp green + thick, save, restart | PASS: green haze in the built map (shots/air-swamp-after-restart.png) |
| Back to the game's own air and fog, save, restart | PASS: blue sky live, mapsettings.txt gone after install |

Map picture: skipped. Only one own map can be installed at a time and there is no map list to show it in.

## Walking ground on placed floors (2026-12-18 08:32)

Builder (crates/ac4map): `ground::in_the_way` now also returns the collision triangles of placed scenery, but only of entities
whose CollisionFilterInfo layer byte (the byte after the 0x43EF99C2 hash in the entity body) is 1. `walkland::floors` rasterises
their upward faces (|n.z| >= 0.574) on the 0.5 m grid, keeps the highest face more than 0.35 m above the land, frees cells with
nothing 0.35..1.8 m above the floor, drops floors under 16 cells (4 m2), and `meshes` adds them as their own triangles (grid keys
shifted by UPPER = 1<<26 so they never share points with the land). Floors are not joined to the land yet: a person on a floor
stays on it. Test `walkland::tests::a_floor_on_stilts` (slab 3 m up: 64 cells, crate leaves a hole, land under it whole).

Finding: "Water Temple TopFloor" (8648BA1D5) is collision layer 0x0E. pilot ray at (86.5,-4.5): layer 0 hits it at 9.70,
layer 11 (characters) passes through to the land at 8.48. A first build that used every layer made walking ground there; a
soldier put on it stood on the land below and did not walk. Layer 1 pieces (StreetDirt 40, Tunnel 25, Floortiles 7,
PathTiles 7, AmbreSeabed 4, FloorPiece 1 in this map) are what people stand on. `in_the_way` still blocks the land under
any layer (unchanged; under the TopFloor this hides land people could walk: open).

Sea-map soldier 7CF99622A and guard posts never came on own maps (known, life-on-own-maps doc); tests use Havana 9992F28D7.

| Check | Result |
|---|---|
| navat old vs new build at (62.7,-27.2) | old: none; new: floor at 10.09..10.25 |
| Live OnNav (game navmesh query) on new floors | 4/4 walking ground, 2 controls (mid-air, a gap) none |
| pilot ray layer 11 on the floor tiles | hits 10.15 / 9.65 / 9.89, the same heights as the new walking ground |
| Havana soldier, route 62.7,-27.2 -> 60.7,-25.6, saved, restarted | PASS: scan every 3 s for 60 s: walks 62.2,-26.8 <-> 61.0,-26.0 at z 9.8..10.0 (shots/soldier-on-placed-floor.png) |

krys's map re-saved with the new builder (placed 109 SAME, ground 411, settings all -1); the saved map now has floor walking ground.

## Play area edge (2026-12-18 08:57)

Terrain tab "Play area edge": A lays corners, A within 3 m of the first closes it, B takes a corner back (or opens a closed
edge), RB + B removes it. Orange lines and "Edge N" marks in the editor. MapCreator\edge.txt; a save writes
Mods\MapCreatorMap\edge.txt with "world <id>" (u64 at world+0x20, read live: 0x2D20B3F001 on the own map, the same id hop.sh
travels to; world = *(*(0x2AC1630)+0x50), sub_54D4D0) and installs it with the forge. In play (editor closed) every 100 ms:
Edward outside (even-odd test) -> banner "LEAVING THE PLAY AREA - TURN BACK n" (overlay draws only the banner when the panel
is closed), after 10 s Edward goes back to his last matrix inside (sub_528200, as BACK).

| Check | Result |
|---|---|
| 4 corners laid with A from the editor camera, A at the first closes | PASS: log corners 1-4, "closed, 4 corners", shots/play-area-edge-editor.png |
| Save, restart | PASS: "play area: 4 corners, world 2D20B3F001" |
| pilot teleport to (85,-27), outside | PASS: banner with count (shots/play-area-warning.png), 10.07 s later "Edward back to 68.9 -27.5 2.1" |
| Sea map with the same mod installed, Edward at (-4035,4087) for 60 s | PASS: no "left" line (world id differs) |

Note: pilot `frame` does not show the overlay; use the watch "shot" (edshot.sh). The test edge was removed afterwards (both
edge.txt files deleted); krys's map has no edge. A first test run with the old plug-in (copy refused while the game ran) put
5 Havana dock sets down; placed.txt was restored from placed.krys2 before any save (SAME).

## Ground brushes: rolling hills, rocky crags, weather it (2026-12-18 09:11)

Three new shape brushes on the Terrain tab (kGroundOps 6-8), same maths in the editor preview (ApplyGround) and the builder
(ground.rs): hills = z + s*f*2*noise(p), crags = z + s*f*3*(1-|2*noise(2p+(7,-3))-1|)^2 (ridged), erode = each corner
higher than its lowest neighbour by more than 0.8 m slides down by half the excess. Hills and crags build at the timed rate
of raise/lower. Builder exe rebuilt; lib tests 42 pass / 2 ignored.

| Check | Result |
|---|---|
| create land + hills + crags + erode strokes at (45,-45), live preview | PASS: strokes 370-373 logged, grid changes (shots/hills-brush-editor.png) |
| save (build-mod exit 0, no unknown-brush error), restart | PASS: a new island with an uneven top in the game (shots/hills-crags-saved.png; "looked at it") |
| krys's ground put back | ground.txt = ground.before-road (411 lines), placed SAME, re-saved exit 0 |

## Ponds: water pieces on the Terrain tab (2026-12-18 09:40)

The game's lake/lagoon/canal/waterfall pieces (25 "Water" names in catalog.txt) are plain meshes: NAS_SmallLakeWater_001 =
Entity with Visual, CompiledMeshInstance, RigidBody, MeshShape, CollisionFilterInfo, GameplaySurfaceNavType, InertComponent
(component hashes resolved with Hashes.hl). PropTab now puts names with "Water"/"Lagoon" (not Underwater/Stairs) on Terrain.

| Check | Result |
|---|---|
| First lake at (75,-30,3.0), saved | looked invisible from above: rays show floors at 10-12 m over it; from below (camera 68,-40,6) the water draws (scratch/lake_low.png) |
| Pond: create land + flatten + lower at (45,-45), saved; rays 0.57..1.44 | hollow present |
| SmallLakeWater at (46.1,-44.8), z raised 0.70 -> 1.25, saved, restart | PASS (looked at it): a water pond in the hollow, shots/pond-saved.png |
| Edward teleported to (72,-34) under the first lake surface (3.0) | stands at z 0.82: no swimming, the surface is looks only |
| krys's map put back | placed SAME, ground SAME, re-saved exit 0 |

## Wildlife flocks and place sounds (2026-12-18 10:12)

Map Studio's lending list (catalog.txt via tools/mkcatalog.py) had no ambient life or sound. Found by record name in the
forges (examples/namegrep.rs): GEN_Bulk_Amb_* (Entity, bird/crab/fish/rat/bat flocks) and SND_AMB_* / SND_Amb_Pad_* (Entity,
place sounds). examples/ambcheck.rs runs modmap::decor_problem on every one in Havana, Kingston, Nassau, CaribbeanSea and
Hideout: 741 ok, 1 "works together" (Hideout Mansion GroundLevel). One per kind -> tools/ambient-catalog.txt (75 rows: 29
wildlife, 46 sounds); mkcatalog.py appends it. PropTab: "Wildlife - " -> People tab, "Sound - " -> Objects tab.
SND_Havana_Plantation_WaterStream_01 is refused by build-mod (needs its _Trajectory_01 partner) and is not offered.

| Check | Result |
|---|---|
| seagulls, pigeons, 3 crabs, fish, tavern sound placed, saved, restart | PASS (looked at it): seagulls flying and a pigeon on the grass, shots/wildlife-seagulls-saved.png |
| 40-crab flock, bats, tropic birds, Hideout waterfall sound from the new catalog rows, saved | build-mod exit 0; after restart dark flyers seen (scratch/wl_3.png); crabs not seen at that angle |
| sounds audible | NOT CHECKED: no audio capture in this setup |
| krys's map put back | placed SAME, ground SAME, re-saved exit 0, placed_saved 109 |

## Sharing a map (2026-12-18 10:26)

Weather tab: "Share: copy to send" packs own/placed/ground/settings/title/quest/start/edge/changes.txt (those present) into
MapCreator\shared\<name> <date time>.ac4map ("AC4MAP 1", then "@@ <file> <bytes>\n<bytes>\n"). Each .ac4map there is a
"Load: <name>" item; A, then A again within 5 s: the current files move to MapCreator\backup\<time>\, the pack's files are
written (only names from the fixed list, so a pack cannot write elsewhere), placed_saved/ground_saved set to 0, and the
editor locks (input except START, and the LS save) until a restart, so the old session cannot write over the opened map.

| Check | Result |
|---|---|
| Export krys's map | PASS: "Pirate Cove 2026-12-18 1016.ac4map", 5 files, 34099 bytes |
| Hand-made "Test Cove" pack (title changed, 10 pieces fewer), Load, A twice | PASS: armed toast (shots/share-load.png), then loaded, backup folder with the 5 old files, title.txt "Test Cove", placed 99 lines |
| Restart | PASS: "placed: 99", map name Test Cove, "Unsaved changes" (shots/share-opened.png) |
| krys's map put back from the backup | placed SAME, ground SAME, title Pirate Cove, placed_saved 109, ground_saved 411; restart shows 109 and no unsaved changes |

The export of krys's map stays in MapCreator\shared as a ready example.

## Live people and quick test: what the game allows (static, 2026-12-18 10:40)

Sources: D:\AC4-SPAWN\src\docs\v2\re\spawner-system.md §1, §5, §8 (static map, IDA SP), AC4-SDK v2/engine/spawnlib.*.

- Live people: every AI body enters through one request pipeline (submit sub_79B8D0, build 0x5FAC00). The engine itself
  makes "one more of the NPC entity X is" (sub_1300410: clone X's spec params, new SpawningSpecification type 2, place,
  submit) [V static]. spawnlib (AC4-SDK) learns specs from engine submits and clones them; NPC replicas and ships are
  live-proven there [P]. Limit: a clone needs a loaded spec or template of that kind. On an own map, kinds from other
  maps (the Havana soldier) are only loaded after a save and restart, because the builder copies their data into the
  map's forge. Whether AddLoadTask (sub_A2A6C0) can load a template from another map's forge at runtime: NOT CHECKED.
  So the reachable version is: kinds already in the saved map can be placed live; new kinds stay markers until a save.
- Quick test: the saved map is a forge the game opens at start (InstallSavedMap runs in DllMain before Community
  Patches' ModPackages opens the mod forges). No runtime forge reopen route is known: NOT RESEARCHED. A save-then-
  relaunch helper (what hop.sh does from outside) is the practical route.

### Live people: design notes for the port (2026-12-18 10:50, static)

sub_1300410 disasm (SP): spec alloc sub_A085B0(0x60,4,dword_4DD5EE0) + sub_4061F0(0x60,4,p), ctor sub_501D70(ecx=mem);
register sub_6B0570(ecx = owner+0x30 container, push spec); sub_4FED70(ecx=spec, 2); sub_4FB170(ecx=spec, 1);
sub_4FEE80(ecx=spec, 2, clonedParams); sub_6A8B70(ecx = sub_E10E50(ecx=spec), pos*); req = (*dword_2AC1E88)->vt[0x84/4]
(ecx, ctx = owner+0x160, spec); sub_79C6C0(ecx=req, owner+8, 0, 0); req+0x31 = 1; sub_79B8D0(ecx=req). Params clone:
sub_1300270(templateEntity). It needs a container (vt check) and an owner interface; AC4-SDK spawnlib.cpp PrivateOwner()
(copy of the naval owner vt 0x02708E80 with stub slots 4-8,10,11,17,19) and its ship path (container = owner+0x28 of a
captured engine owner, ctx = World) are the tested pattern. Port = spawnkey factory observer + private owner + a captured
container; not started in code.

## Spawn anything: load an object from any island's archive while the game runs (2026-12-18, live PROVEN)

Shots: `docs/shots/spawn-before-after.png` (top: the Jackdaw's bow at sea; bottom: a Havana haystack cart placed on it),
`spawn-havana-cart-at-sea.png`.

Steps, as run in the test copy (open world at sea, save "sea", editor open):
1. `openforge PC_Havana` -> `sub_A421A0("PC_Havana", 1, 0, 0)` (cdecl) -> group 25. Before it the manager list
   (`*0x04DD9268` +160 entries, u16 count +166; entry +4 group, +8 file object, file +52 name) held 19 forges, no Havana;
   after it entry 19 "DataPC_Havana.forge" group 0x19. This is the world loader's own call: `sub_563970` case 7 ->
   `sub_7188E0(worldId)` -> name "PC" + "_<World>" -> `sub_A421A0` -> mgr vt[22] `sub_A0AB40` (ref-counted, by lower-case name).
2. Hard reference first: `sub_A0BE50(ecx 0x04DD5FA0, lo, hi, 0)` on the datablock id (Cell00232_DataBlock 0x29816D94E).
3. `sub_A2A6C0(0, 25, -1, lo, hi, &holder(0x04DD5F8C), cb, ctx, 0, 0, 0)` -> cb status 1 after 250 ms on the loader thread.
   Datablock object FC268110; the entity GEN_HideSpot_Cart_Group_01A_047 (0xCA777D33F) and its visual (0x6C5D6AF8B) resolve.
4. `Instantiate` (0x527BA0) + `SetPos` + `AddTo` world -> the cart shows at the cursor (bottom shot).

Failures on the way (each is a rule for the build):
- Without step 1 the load goes to the world's group: on the own map (group 0x19 = its forge) the loader thread waits for
  ever in `sub_A258A0` (50 ms poll) and every later load queues behind it; in the open world `sub_A062E0` faults on a
  group not in the list (0x00A06320, read 0x24) while the loader CS is held -> the game freezes.
- Without step 2 the load finishes and `sub_A54430` drops the unreferenced file at once (object 0 after status 1).
- `GetObjectByID 0x00A1F160` faulted at 0x00A1DC18 on the just-loaded datablock id and the fault left the handle lock
  (CS 0x04DD6020, owner = the faulting job thread) held: game frozen. Lookups now go through `sub_A0BE50` only.
- `sub_74EEE0` (spec-loading.md recipe) uses the World's groups (+0x800/+0x804), so it cannot reach another forge.

METHOD:  IDA SP session 700d36ec (decompiles named above) + live runs in D:\AC4-MAP (pid per run), thread stacks
         (scratch/stacks.py), CS owner (scratch/csown.py), forge list (scratch/forges.py).
COVERED: one Havana cell datablock and one entity in it, loaded at sea; not people, ships, or other forges yet.
NAMES:   sub_A421A0, sub_7188E0, sub_A0AB40, sub_A2A6C0, sub_A412C0, sub_A54430, sub_A0BE50, sub_A1F160, sub_A062E0, sub_74EEE0.
VERDICT: VERIFIED-LIVE for this case.

## Two apps, live pieces from any island, AC4-style UI (2026-12-18, afternoon)

### Split
- Projects: `MapCreator\maps\creator\` (own map 0x2D20B3F001, mod MapCreatorMap) and `MapCreator\maps\editor\CaribbeanSea\`
  (live world, mod MapEditorWorld). First start moved the old files to maps\creator (log "projects: moved 10").
  The app is chosen when the editor first opens, by world id. VERIFIED-LIVE: editor save at sea built
  DataPC_MapEditorWorld.forge; after a restart "placed: 4"; creator on the own map "placed: 109" (krys's map, byte-identical).
- Pause menu (menuPausePastRoot via FFDec importScript + ui/tools/packui3.py): "map editor" / "map creator" call
  Scimitar.send("ac4map_editor"/"ac4map_creator") then MenuManager.exit(). Creator off the own map: FastTravelEntry::Travel
  0x01A91BC0 on the manager (*0x04E376F4) entry whose target or reference handle id is 0x2D20B3F001; the editor opens after
  15 s on arrival. VERIFIED-LIVE (log "menu: arrived on the own map - Map Creator open", pos 68.9,-27.5).

### Live pieces from other islands
- Placement and the piece in hand: catalog prop -> cellids.txt -> open "PC_<island>" (sub_A421A0) -> AddLoadTask into that
  group -> CreateReference -> Instantiate 0x527BA0 -> Pose -> AddTo. VERIFIED-LIVE (Havana fountain at sea, in hand and placed).
- Map Editor: the 889 seabad.txt props are offered too; they are never written to the add-on and load live from their island
  each time the world starts (BootLive). Save with only such pieces: build-mod "nothing changed yet" is a good save (EMPTY marker
  removes an old add-on).
- Failure 1: the copy was freed 23 s after it appeared. METHOD: the copy got its own vtable with logging thunks; slot 0 was
  called from 0x00A29E24 (sub_A29D90, the delete queue on the loader thread) <- sub_A0B150 (handle collector: handles whose
  count reached 0, object vt[7], then delete). Fix: one reference on the copy's own handle cell (entity +0xC8, verified: cell[0]
  points back; count = low 24 bits of cell[2], as CreateReference 0x00A0BE50 adds).
- Failure 2: still taken out of the world at 23 s. METHOD: detour on sub_5A8AC0 (only caller of sub_5A8080); caller chain
  0x00562182 (sub_562110: removes every entity of a world) <- sub_718780 <- job. The world was 0x54D4D0's world at that moment,
  id 0: a loading world thrown away after play starts. Fix: BootLive waits for a world with a real id that stays the same 12 s.
  VERIFIED-LIVE: boot into world id 78B3BF749, fountain still in the world at +59.5 s, seen in the editor.
METHOD:  live runs on D:\AC4-MAP\game with the debug thunks/detour; IDA session on AC4BFSP.exe.i64 (decompile A29D90, A0B150,
         A0BE50, 561ED0, 562110, 467CE0).
COVERED: SP binary only. MP not checked (not needed for SP behaviour).
NAMES:   sub_A29D90, sub_A0B150, sub_A26F90, sub_A0BE50, sub_561ED0 (adds entity, handle a2[50] = +0xC8), sub_562110, sub_5A8AC0.
VERDICT: VERIFIED-LIVE

### UI
- overlay.cpp rework in the pause-menu look: lowercase words, teal panels with a thin gold frame, the chosen row a gold bar,
  "in hand" card with picture and settings, framed library strip, hint line along the bottom with "\" between.
  The Map Editor has no ground tools (terrain, paint, caves). Shots: docs/shots/ui2-editor.png, ui2-ghost.png,
  ui2-creator.png, boot-live-editor.png, two-apps-menu.png.
