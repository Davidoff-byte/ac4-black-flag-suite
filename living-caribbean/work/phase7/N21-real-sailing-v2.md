# N21-v2: real sailing and a fleet that comes by itself

| | |
|---|---|
| **Frozen UTC** | `@UTC@` |
| **Build** | `@ASI@`, sha256 `@ASISHA@` |
| **Pause page** | `@FORGE@`, sha256 `@FORGESHA@` |
| **Checker** | `work/phase7/tools/check_n21.py <run>`, sha256 `@CHKSHA@` |
| **Run script** | `work/phase7/tools/sail_run_v2.sh <run> <asi> <forge>`, sha256 `@RUNSHA@` |
| **Pinned save** | `work/phase6/saves-pinned/N19-F3-pre` |

Every earlier fleet fight was called up by a test flag with the Jackdaw moored. Here the settings are the release's FULL ini. The one added key,
TestCommands=1, is used for frames only (V1 checks that). Hidden, muted, offline, one copy at a time; all input is the virtual pad.
Fast travel to the helm, "hunt next captain" on the page, sail there.

| | PASS when |
|---|---|
| V1 | the only test key is TestCommands and the only command sent is shot |
| V2 | the route reports the player at sea at the helm |
| V3 | the first fleet_sim line, moored, says at_sea 0 |
| V4 | two or more fleet_sim lines with at_sea 1, the player within 25 m of the Jackdaw and she makes over 1.5 m/s |
| V5 | the page item starts a hunt |
| V6 | a fleet_encounter follows with test 0 |
| V7 | a real ship is bound to it |
| V8 | the game is alive at the end |

By eye, not scored: page at the helm, marker and name tag at sea, bearing words against the game's compass, the pirate livery.

Why v2: v1 (card v59) was not run; it used the same full_ini.py that stopped N17-v2. Criteria unchanged.
