# Wait (pause menu), 2026-12-28
Not run in game yet. Test copy only; D:\AC4-MAIN was only read.
- Data: `game\Mods\EditorMenuUI\DataPC_EditorMenuUI.forge` = MAIN's merged pause root + "wait" item, menuMaster (Living Caribbean's, 83 -> 84 page rows), new page menuAnimusWait 0x3EA0C1D001 (row ..D002). Source `ui\MenuAnimusWait.as`, `ui\build_wait_ui.py`. Rebuild when MAIN's EditorMenuUI or LivingCaribbeanUI changes.
- Code: `CommunityPatches\modules\ZZ_Wait.dll`, source `src\source\Modules\Wait`, `build.bat`. Must load after ZZ_AC4Mods (the name does it).
- Clock 0x27485B8: +0 hour, +8 pause count, +0xC stops-at-hour, +0x58 held by story. The story action ActionTimeOfDay (0x1002C90) writes the same hour. Living Caribbean must hook 0x807140 first, so ours goes in on the first `ac4wait_open`.
- Checks: `test\build_test.bat` (sums, both hook modes), `test\verify.py` + `tags.py` (menu diff), `test\compare_main.py`.
- UNVERIFIED in game: page layout, hour jump under the full menu stack, whether the pause menu raises the pause count (logged as "pause count" by the Wait module), missions. There is no fight check.
- To install in MAIN: those two files, nothing else.
