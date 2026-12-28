# N22-v1: can the game's own pages and messages carry our live text

| | |
|---|---|
| **Frozen UTC** | `@UTC@` |
| **Build** | `@ASI@`, sha256 `@ASISHA@` (N20h plus native_ui.cpp, all new parts behind UiGet and TestCommands) |
| **Pause page** | `@FORGE@`, sha256 `@FORGESHA@` (test page, not for release) |
| **Checker** | `work/phase7/tools/check_n22_v1.py <run>`, sha256 `@CHKSHA@` |
| **Run script** | `work/phase7/tools/ui_probe_run_v1.sh <run> <asi> <forge>`, sha256 `@RUNSHA@` |
| **Pinned save** | `work/phase6/saves-pinned/N19-F3-pre` |

Hidden, muted, offline, one copy at a time. The page asks, and reports what it received through the Send route that is already proven live.

| | PASS when |
|---|---|
| U1 | the hook at 0x00807140 is installed fresh |
| U2 | a fixed answer with an accent and markup arrives whole |
| U3 | answers of 100 and 255 letters arrive whole; the longest whole one is recorded |
| U4 | a page that asks 4 times a second sees at least 10 changes in 12 questions |
| U5 | message box, objective line, its removal and item line are called without a fault |
| U6 | the page opens and closes |
| U7 | the game is alive at the end |

By eye, not scored, from the frames: are the message box, objective and item line on screen with our text; is every letter drawn in a field made
at run time; does the sea map art, the tracker, the shop and the map icon set load, and which icon is which number.
Not covered: the same at sea, the boarding menu, the fort setter 0x01B9B3E0, text above a distant ship.
