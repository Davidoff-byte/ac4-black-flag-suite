# Editor deep pass, 2026-12-28

Status of everything here: built, unit tests pass, **nothing run in the game yet**. Binary: AC4BFSP.exe (static, IDA). AC4BFMP.exe not looked at.

## Changing own maps without a restart (`asi/swap_game.inl`)
- All own maps share one world id, arrival point and mod name, so the game sees one place with other files. [static, builder]
- Open archives: manager `*0x04DD9268`, entries +0xA0 (u16 count +0xA6), entry +4 number, +8 archive object; object +0x30 table (0 = closed), +0x34 name, +0x2D0 folder. [static]
- `sub_A3EF40` thiscall() closes; `sub_A3F020` thiscall(name, 1, 0, 0) opens in the same object, closing first if open. `sub_A0A380` reopens an archive with +0x30 == 0 the same way. [static]
- Loading thread `*0x04DD98E0`, +432 open tasks (`sub_A26F70`). [static]
- UNVERIFIED: no stale object of the old map is handed out; the loader does not touch the archive in the milliseconds between close and open; the settings file 0x800 read at the start fits every own map (the map screen's name and picture stay the first map's).

## People, guards and animals without a save (`asi/life_game.inl`, off by default)
- They are invisible spawner objects in island cells; adding an entity (`sub_561ED0`) activates every component (`sub_5619D0`). [static]
- UNVERIFIED: that the spawner then makes the body, and that the body leaves with it. Ships are not done.

## Map check (`asi/check.h`, `check_game.inl`)
- Rules are pure and tested (40 checks). The ground under a piece is asked with five rays down, 24 pieces a frame; pieces over 400 m away or on ground changed since the last save get no word.

## Friend's map as a new map (`asi/maps.h` openShared)
- The file now carries the build list. It can come from anyone: known parts only, each once, no paths; every word in the build list except texts is refused if it could be a path. 64 checks, two real build lists accepted.

## Levelled roads
- Off by default. Touches of 8 m at 0.35: 4 cm left at 2.6 m from the middle on a 20 % cross slope, banks 39 % (computed, not measured in the game). Why the 3.5 m touches of 2026-12-18 drew as a ditch is still not known; `Ground::tile` writes the same corners and heights as the solid.

## Game tests, 2026-12-28 (test copy, hidden and muted)

Changing between own maps without a restart (`swap_game.inl`):

| Run | What was done | Result |
|---|---|---|
| 1 | Pirate Cove to a new small island, editor not opened before | Works: files changed in 74 ms, 45 s from button to editor. Editor showed the OLD map's edits (its folder was not switched): fixed |
| 2 | small island to Pirate Cove, from the editor | Crash on the loading thread at 0094810A (sub_9480E0, reached through a virtual call in sub_93A910 on the wrong kind of object) |
| 3 | the same, now counting the old map's objects | 366 objects of the old map still in memory on arrival home, 65 half a second later, then no change: restart |
| 4 | nothing of the own map held by the plug-in any more | 43 left, no change in 25 s: the plug-in restarts the game by itself. No crash |

- Counting: object table 0x04DD5FA0, pages at +0x98 (12 bytes each: cells, count, first free), count u16 +0x9E, cells of 20 bytes
  (+0 object, +8 flags, 0x4000000 = free, low 24 bits the count; +0xC id). [V static sub_A0BBF0 / sub_A08810, V live]
- 20 objects in the mods' id range are there from the start of the game, before any visit: 12 with other mods' tags, 8 of the own
  map's start-up entry (2C..0001, E001, E002, E012, E014; 2D..F003 to F005). [V live]
- DEAD END: "the editor holds the 43". They are pictures (2B20B3....) used by materials that carry the game's own ids (7E0F08C92,
  719430E87): the Caribbean asks for the same material ids, finds the own map's and goes on using them. Shown by a memory search for
  the cells and the objects around them. Pirate Cove (built 2026-12-19) left none after a visit without the editor; both new maps from
  the start templates left 43 to 45.
- Fix (built, NOT YET run in the game): those pictures keep their object and get another id (sub_A1DC40 / sub_A097D0 on table +0xA4,
  lock +0x7C), so the next map's files with the same ids load as new ones.
- After the fix of run 4 the way back is always safe: if the old map does not leave memory, the game restarts, as before this work.

Ships right after placing (static): the ship's navigation object GcLShipNavigation has SpawningSpecificationList at +0x180 and
DelayVirtualPatrolActivation (bool, what the builder sets to 1 for own maps) at +0x644, from the property table at 0x02A22EA4 to 0x02A22FE4.
Where the BuildTag sits in a live copy: not measured yet.

Run 5, 20:42 to 20:54, with the new ids: Caribbean to Big island, to Pirate Cove, to Big island, always into the editor. 43 and 22 leftovers got
another id, the count went to 0, each new map opened with its own edits (173 pieces / 3054 touches, then 0 / 34). 48 s and 71 s from
editor to editor. No crash. [V live] Not compared: Pirate Cove after a change against Pirate Cove after a normal start.
Map check on Pirate Cove: 173 pieces, one note (Conttoyor floor and 6 more, 8.0 m in the air at 75.5 7.4 -0.2). Whether that is right was not looked at.
Ship tag: the ship's spawner 9035E5396 loads on an own map (block D24B3206A, 406 ms), but none of the ten ship tags was found in 45,677 objects
within 5 steps of it. METHOD pointer walk, 0x700 bytes each; the walk stops at 60,000 objects, so this is UNPROVEN, not a negative.

## Whole buildings, and why they could not be climbed (krys, 2026-12-28)

- Cause: city blocks bake their parts' collision into one shape per block (MultiInertComponent). A part in it has InertComponent (vtable 01E59268)
  +0xB5 bit 2 set, read by sub_625C70 from the byte that `own_collision` clears in a build. With it sub_6228F0, sub_622960 and sub_625D70 leave the
  part out of the physics world and sub_5C7AA0 drops its body; sub_621400 (clone) copies the bit. The live copies of the editor kept it, so a
  freshly placed city part was only drawn until save and load. [V static, AC4BFSP.exe] AC4BFMP.exe not looked at.
- Fix: `InstantiateSolid` clears the bit on the source while it is cloned. Seen in the game, see below.
- Survey (`examples/bldsurvey.rs`): 308 buildings of Havana, Kingston, Nassau, 2,806 parts: 2,777 with a shape, 2,513 with a GuidanceSystem, 2,670 in a merged shape.
- First list (350 buildings, grouped as stamps.rs does) was wrong for many: neighbours' roofs taken in, upper floors missing, hollow churches. Seen on pictures.
- Library now: `examples/parts.rs` + `tools/mkbuildings.py`: a base block, the floors on it, the roofs over it, and what touches it. 762 of the game's
  houses pass `whole()` (rays from above meet 90 %, from each side 80 %); at most five of one design are kept. 23 larger ones were picked by eye.
  292 buildings, 1,947 parts, all catalog pieces. The rays do not prove a wall can be climbed.
- Build check (`examples/solidcheck.rs`): a town of 73 of them on an own map: 649 bodies, 0 still merged, 649 with a shape, 575 with holds;
  built in 66 s, 1.2 GB forge. Not loaded in the game.

### In the game, 2026-12-29 (test copy, map Big island)

- A Havana house put down with one press is solid at once, without a save; Edward climbed its front from z 2.4 to 13.3, up to the eave. [V live]
- Six houses saved with "Save and see it": in without a restart. [V live]
- Plain grey and dark walls, roofs and trims, also after a save and a fresh start. Cause in the files: a city keeps the materials many houses share
  in <Map>_Fakes (always loaded there) and its biggest place. `own_looks` brought them to every place of the own map but its biggest one, and a large
  piece lands there. After the fix a build of the same map names no Havana or Kingston material it does not hold (22 before); a town of 73
  buildings from six islands neither. [V files] In the game after a save and a fresh start: Havana and Kingston houses with their walls, columns,
  bricks and roofs. [V live]
- The same for pieces that are not saved: `examples/livelooks.rs` counts 11,237 names of looks in the catalog's blocks that only the _Fakes file
  holds, 2,141 in the biggest place. The plug-in now loads those two of an island before its first block (`LiveBase`, cellids.txt has the _Fakes rows).
  A Nassau house just put down has its real looks. A Havana one (tall house 1) still had dark columns and roof and
  plain window panels until it was saved, although both files had loaded. [V live, FAIL]
- Edward climbed a Nassau house just put down (z 2.8 to 13.4) and a saved Kingston house (1.8 to 10.8), each over the roof and down the other side. [V live]
- After Caribbean, Big island, home, Pirate Cove, Big island, home, Big island the solid ground was flat at z 2.00 under drawn ground at 2.47; right
  after a fresh start. The solid has the base island's own id on every own map (74B8EBBF8), and `TerrObj` took a reference on it for the whole
  session. Now it only looks (`PeekObj`). Whether that is the whole cause: to be repeated in the game.
- Unsaved pieces were gone after Edward died until the editor was opened. `BootLive` now also runs on an own map that was edited in this session.
  At first that came too early in the game: the copies went in 3 s after the world named its new arrival point, Edward was back on his feet 6 to 13 s later and
  the copies were not there. `LiveLost` now looks for them among the world's objects and makes missing ones again.
- After a death Edward came back in the sea at (179, 60, 0): every own map kept Cozumel's `COZ_spawn` (0x6B39315CE) in its world file. The builder
  now moves it to the start point. Found by the work on the vertical city; seen at that spot in the test copy too. The fix is not seen in the game yet.
- 139 looks on Big island were a file of their own and also a record of the biggest place. In the city such palms and trees were plain grey, and right
  once they were only files that place lists (`looks_once`, taken over for every own map). Not seen on a small map yet.
- Just placed Havana houses: `HoldLooks` takes a reference on the looks before the two files load. In the game: 305 of 305 there, and Havana tall
  house 1 has its columns, doors, windows and roof right after placing. [V live]
- Unsaved houses after a death: six pieces were missed 2 s after Edward was back and made again; rays hit both roofs (z 15.88 and 12.81). [V live]
- A swap to a map with a time of day set while the game ran: its quest objects (2E20B3F000 and four more) stayed in memory, and after 25 s the game
  restarted. The game reads the quest file once, at its start, so new quests would not have come either. The builder now writes "at start: <number>"
  into build.log and the plug-in swaps only between maps with the same number, otherwise it restarts at once (`SwapFits`).
  In the game: same time of day, swap in 34 s after the build, 0 objects left; 18.5 h to 23 h, restart, back in the editor at 23 h. [V live]
- The restart helper came up once in no time at all: the game had ended 0.3 s after starting it and reload.log was never written. The game now waits
  until the helper has written that file (about 7 s in the next run) and stays open if it does not come up. Two restarts since, both fine. [V live]; why
  the helper did not come up is not proven (the hidden test desktop goes away with its last program, which fits).
- Edward came back at the start point (-5, -34.5) after a death, no longer at (179, 60) in the sea. [V live]
- Five map changes without a restart (Pirate Cove, Small island, Caribbean Sea): 0 objects left each time, the ground at three points the same to 1 cm on each visit. [V live]

## Stalls from the log (2026-12-29)

`Log` opened, wrote and closed AC4MapCreator.log in the calling thread, and the camera hook wrote "render camera fov" nearly every frame: 87,519 of about
88,000 lines in one log. The lighting work measured single writes of 30 to 90 ms on the hard disk. The line is gone, and `asi/log.h` hands every other line to
a thread of its own (at most ten writes a second, 1 MB of waiting lines, flushed before the game ends itself). `asi/test/log_test.cpp`: 4 threads, 8,001 lines
once and in order; with the file held by another program the slowest line cost the caller 0.049 ms. Not run in the game yet.
