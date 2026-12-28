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
