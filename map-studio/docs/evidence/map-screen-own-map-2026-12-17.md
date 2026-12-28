# The map screen on an own map, and the minimap pictures (2026-12-17)

## The map screen hangs on an own map (BUG, found 2026-12-17)
- Own map (MapCreatorMap, world slot AI_Integration 0x608B0FF8): Back opens the map screen's loading picture and it never
  leaves it (waited 70 s; B does nothing; the pilot's frame counter stops). Two runs: with test minimap tiles and without
  (control). Retail world (sea save, Dry Tortuga): the map opens in under 30 s. VERIFIED-LIVE (evidence/mm_t6.png,
  mm_c1.png, mm_r1.png).
- What the map screen reads (DataPC.forge, file "Game Bootstrap Settings"; `examples/hashscan.rs`, `mentions.rs`):
  - `MapContext` (0xB39EE3B6) lists 12 `UIMapTileTable` (0x842B79C7) ids at +0xCEC (count, then 1-byte tag + u64 each),
    and 20 `UIWorldInfo` (0x3DB5EC93) entries from +0x6B7E: a world file id and the id of a `<World>_MapWorldInfo`
    (0x8F7EBC62; display name in UTF-16, e.g. "Mayan Temple").
  - A table (e.g. `UIMapTileTable_LGS_MayanTemple`, 1057 B) names its world (0x6DF01D3C5 at +0x25), holds a tile-set
    name ("MayanTemple" at +0x89), levels of tile ids (2x2 then 4x4 `<Name>_<level>_<x>_<y>_MapDesc`, missing ones
    `MapTile_Empty_MapDesc` 0x83BE08AFD), and bounds -256,-256,256,256 at +0x24A.
  - Cozumel (world 0x6B39315CB) has a MapWorldInfo but no table of its own; its tiles sit in `UIMapTileTable_CaribbeanSea`.
  - The own world 0x608B0FF8 is in none of these. HYPOTHESIS: the map screen waits for a table or world info that never
    comes.
- Minimap tiles: `Cozumel_6_x_y_MapDesc` (2x2) and `Cozumel_7_x_y_MapDesc` (4x4) in DataPC_extra; each a 102-byte
  descriptor + TextureMap 256x256 BC1, no mips (last 32768 bytes). Picture: top-down photo of the old island
  (`examples/minimap.rs`). Code: `src/minimap.rs` (reader, BC1 writer, test pattern behind AC4MAP_MMTEST, temporary).

## Fix (2026-12-17, later)

- Freedom Cry's route (a `MapContextDLCAddon` in the map's content pack, install 0x1AD7F40) opened the own map's screen but
  left the main game's map screen on its loading picture. Bisect, 7 runs: even an addon that only repeats the retail 12
  tables, with no world info, does it. Live memory (MapContext object `[0x4E18A60]`): the table list +0x20 (count +0x26)
  holds 12 loaded handles normally, 13 loaded with the addon, nothing else differs in the first 0x1A0 bytes. Cause not found.
  VERDICT: UNPROVEN (cause); the addon route is dropped.
- Working route: re-send DataPC file 0x800 "Game Bootstrap Settings" (13,458 records; parse + serialize + parse gives the
  same records) with MapContext's table list 12 -> 13 (+0xCEC, 10-byte entries from +0xCF0) and world infos 20 -> 21
  (+0x6B71, inline from +0x6B75), plus our table and MapWorldInfo as records of that file. Live: list count 13, world
  infos 21. Main game map screen opens (evidence own_retail.png, ms_set_r.png); own map opens (ms_set_own.png).
- Own picture tiles: copies of the place's 4 + 16 MapDesc files under ids in steps of 4 (a table lists a tile as id and
  as id - 1: MayanTemple's 4 and Cozumel_7_0_0 in CaribbeanSea's), drawn from the ground heights (sea see-through).
  The map screen and the corner minimap draw the island's outline (own_map2.png, own_hud.png). Drawn with +y first the
  island was upside down against the player's mark (own_map.png); tile row 0 and block row 0 are at -y.
- Limits: one own map at a time (each sends the whole settings file); the area name still comes from Cozumel ("Tulum").
METHOD: in-game runs (pilot frame, pad BACK), pilot mem reads, IDA 0x1AD7F40 / 0x176AAD0 / 0x19D55C0.
- Name: the MapWorldInfo copy's text number (u32 at +0x19, inside its 0x81A7045D object; Cozumel's is 523975 "Tulum",
  found by `examples/findu32.rs` in DataPC 0x800) is set to a line of the map's own text package: `own.title` in
  edits.json, else the mod name split at capitals. In game: "Map Creator Map" at the top of the map screen (own_map3.png).
- In-game editor: Weather tab, first item "Map name": A starts typing (keyboard via GetAsyncKeyState: letters, digits,
  space, backspace), Enter/Esc/A ends; kept in MapCreator\title.txt, the save writes it as own.title. Test (watch.txt
  "type" feeds the same buffer as the keyboard): typed "Pirate Cove", saved, restarted: the map screen reads
  "Pirate Cove" (name_map.png). The keyboard path itself was not driven by a test (no key injection): UNVERIFIED-LIVE.
- Box: the table's bounds (4 floats at +0x249, -256..256 in MayanTemple's) follow the map: 256 for an island map, the
  farthest shore (steps of 64 m) for a sea map. Pirate Isles (sea map, box ~±2.9 km): map screen named "Pirate Isles",
  island outlines where the shore circles are (pir_map.png). Every own map uses world 0x608B0FF8, so only one is
  installed at a time anyway; the settings-file route adds no new limit.

## Polish pass (2026-12-17 evening, paused mid-way)
- Reviews: in-game editor 40 items, Map Studio 30, build tool 28 (subagent reports, in the session transcript).
- In-game editor DONE + live-tested: toasts, per-action undo (moves/deletes too), LS hold save, save status + reason,
  START exit, panel always closes, gated painting, per-mode legend, tile words/swatches, gold selection ring, baked markers.
- Build tool DONE: embedded name list, game dir = base forge folder, MapCreator/Mods allowed, .part + rename write,
  stale build deleted before a save. Oracle: old vs new build of the same edits.json = identical except 1 timestamp
  byte per 192-byte info record (1426 bytes, gap 192). Phase timings added: halves 0.6, other maps 3.7, objects 5.1,
  own map 41.3, written 49.0 s (running totals) -> the own-map step (36 s) is the target for speed.
- Not done yet: build speed, Map Studio fixes.

## Polish pass, part 2 (2026-12-18, after krys's hands-on test)
- krys's real pad: a held button read as a fresh press about every 0.2 s (log: one stroke / placement / undo per
  10-12 frames while held: 17 tunnel pieces in 9 s, 34 ground strokes undone by one held B). ReadPad now debounces:
  a button counts as up only after 6 up-reads in a row; a failed read keeps the last state for up to 30 reads.
  Pilot check: A held 2.0 s on Objects = 1 placement; raise held 2.5 s = 1 stroke, 10 touches, 3.84 m.
- Camera: base = identity, local +Y forward (live-derived frame), yaw from the game camera's +Y. Log "forward = +Y".
- Undo: RB + B redo (tested: undo -> redo -> undo, placed.txt back to 109); work older than this session asks first.
- Raise / lower / rough: 1.5 m per second of holding (was 0.5 m a touch every 8 frames -> 8 m needles).
- Placed-piece silhouettes: alpha 175 (110 for r > 15 m, 45 when known ground blocks the line to the camera).
- Unsaved work from an earlier session marks the map unsaved at open.
- Select your own pieces: RB + A picks the nearest placed record (ties within 1 m^2 go to yours); a saved one finds its
  world entity by exact position (0.05 m). Move / turn / raise / detail / delete edit record + placed.txt line + entity;
  undo by serial. Test: select -> 3x turn -> delete -> 4x B: placed.txt identical to the copy taken before (diff empty).
- Save speed oracle: same edits.json, baseline build vs optimised build -> same size (1,056,833,536 bytes), 2,948
  differing bytes, all at offsets 0/1 mod 192 inside 101,374..384,191 (the info records' build time stamp). PASS.
  Time 53.1 s -> 30.9 s. Changes: a 22-bit low-bits filter before every per-offset id map lookup (Low16, exact), the
  per-listed-file replace pass only over records holding that file, needs() filtered, own_looks' id list filtered to ids
  it can use, tiles' file-type lookup through a map. Left: other maps 3.5 s, tiles 3.6, reshape 2.3, write ~10 (1 GB + fsync).

## Polish pass, part 3 (2026-12-18, Map Studio desktop app + in-game list figures)

Map Studio (crates/ac4map-studio), every item checked in the browser pane at 127.0.0.1:8748:

| Change | Check | Result |
|---|---|---|
| `/api/install` builds on its own thread; page polls `/api/build` and shows seconds taken | Boat Test put in game: build 4 s, `ok: true`, header locked during the build, unlocked after | PASS |
| `catch_unwind` around every request: a panic answers 400 with a message instead of closing the app | code path only (no known panicking request to trigger it) | UNVERIFIED live |
| `/api/save` refuses to replace a different map with the same file key (`conflict:<name>`), page asks | name "BoatTest" vs saved "Boat Test": prompt shown, declined = "Not saved" | PASS |
| `/api/projects` returns `{key, name}`, list shows the names people typed | list shows "Boat Test", "Dock Test" | PASS |
| Remove from game enabled only when the opened map is installed, with a confirm | Dock Test: disabled ("This map is not in the game"); Boat Test: enabled | PASS |
| Own-map room: install asks before swapping out the other own map (`room:<name>`, `replace=1`) | code path; Boat Test had no conflict | UNVERIFIED live |
| `/api/quit` + Quit button (refused while a build runs) | POST /api/quit returned `{"bye":true}`, process exited, exe rebuilt over it | PASS |
| pointercancel / lostpointercapture / blur end a brush stroke or drag | raise stroke on bare island, pointercancel: `brush.on` true -> false | PASS |
| Undo restores only what changed (no rebuild of every added piece) | paint stroke, Ctrl+Z equals before, Ctrl+Y equals after (JSON compare) | PASS |
| Failed mesh / prop / cell loads are not cached | code path | UNVERIFIED live |
| Map loads: generation token, all first requests at once, progress panel | Havana, Dock Test, Boat Test, bare island opened | PASS |
| Clicking the ground deselects; keys ignored while a button/list has focus | W on a focused button moved the camera 0 m, on the page 4.4 m | PASS |
| "300 of N shown", kind tabs only when the map has some, with counts | Havana: 11 of 13 tabs, "300 of 511 shown" | PASS |
| Floating status toast (news 6 s, errors until clicked), unsaved dot on Save, AC4 look (gold serif headings, square gold-edged controls) | screenshots | looked at |

In-game editor (overlay.cpp `LifeIcon`): People / Ships tiles had only initials. Now drawn figures: townsfolk pair, soldier with
musket in the side's colour (British red, Spanish gold, pirate dark), four-legged animal, birds, powder keg, and ships with 1-3
sails by class and a side flag. Checked in game (screenshots people.png / people2.png in D:/AC4-MAP/scratch): PASS (looked at).
Note: presses during the first-open picture tour only skip the tour (the header says so); that was why a first batch of pilot
presses did nothing, not a pad fault.

More in-game checks (2026-12-18, pilot pad, test copy D:/AC4-MAP):
- Caves tab: 44 tunnel pieces with pictures. PASS (looked at).
- Quests tab: tiles showed "QI". tools/thumbs.js `looks()` now renders each quest look via `/api/look` into pics/<LOOK>.png
  (11 of 12; Golden light has no model and gets a drawn glow), and the tile uses the look id. PASS (screenshot quest2.png).
- Weather tab: A sets weather/clock (log "weather: preset 2 set"). Bug found: B did not take a weather or clock change back; it went
  on to the "older work" prompt, so a second B would have removed placed pieces. Fixed: a weather/clock undo stack that B on the
  Weather tab uses first. Check: Sunny, Wet, B -> "weather: preset 0 set", "Undone: weather back", rain gone. PASS.
  My first (pre-fix) test had left settings.txt at weather 2; restored to "hour -1 hold 0 weather -1" (no mapsettings.txt was
  ever saved, so -1 was the saved state).
- Moving a piece placed this session (marker, not saved yet): place, RB+A select, fly 5 m, A -> "moved to 73.71 -35.97",
  placed.txt line updated; B, B -> placed.txt identical to the pre-test copy. PASS.
- Typing the map name: needs the game window to have the keyboard (foreground check); not run so as not to take focus from
  krys's desktop. UNVERIFIED.
