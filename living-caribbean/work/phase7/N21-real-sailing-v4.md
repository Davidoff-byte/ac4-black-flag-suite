# N21-v4: real sailing and a fleet that comes by itself

| | |
|---|---|
| **Frozen UTC** | `@UTC@` |
| **Build** | `@ASI@`, sha256 `@ASISHA@` |
| **Pause page** | `@FORGE@`, sha256 `@FORGESHA@` |
| **Checker** | `work/phase7/tools/check_n21_v3.py <run>`, sha256 `@CHKSHA@` |
| **Run script** | `work/phase7/tools/sail_run_v4.sh <run> <asi> <forge>`, sha256 `@RUNSHA@` |
| **Pinned save** | `work/phase6/saves-pinned/N19-F3-pre` |

Every earlier fleet fight was called up by a test flag with the Jackdaw moored. Here the settings are the release's FULL ini. The one added key,
TestCommands=1, is used for frames only (V1 checks that). Hidden, muted, offline, one copy at a time; all input is the virtual pad.
Fast travel to the helm, "hunt next captain" on the page, sail there.

| | PASS when |
|---|---|
| V1 | the only test key in [Native] is TestCommands and the only command sent is shot |
| V2 | the route reports the player at sea at the helm |
| V3 | every fleet_sim line before the route that knows where the Jackdaw is says at_sea 0, and there is at least one |
| V4 | two or more fleet_sim lines with at_sea 1, the player within 25 m of the Jackdaw and she makes over 1.5 m/s |
| V5 | the page item starts a hunt |
| V6 | a fleet_encounter follows with test 0 |
| V7 | a real ship is bound to it |
| V8 | the game is alive at the end |
| V9 | the one hunt chosen on land, before any sailing, is the captain nearest to the moored Jackdaw |

By eye, not scored: page at the helm, marker and name tag at sea, bearing words against the game's compass, the pirate livery.

Why v2: v1 (card v59) was not run; it used the same full_ini.py that stopped N17-v2. 
Why v3: v2 FAILED (run N21-S1) on a rig error. The pause menu starts one item lower at sea, so the script opened the quit question instead of
the page. Now 7 steps, and nothing is pressed on the page unless the journal shows it open.
Checker: V1 counted GateTestMismatch=0, a line of the release ini outside [Native]; it now reads [Native] only. V3 had passed on a line written
before the Jackdaw was loaded; it is stricter now. V2 and V4 to V8 are unchanged.

Why v4: krys's first "hunt next captain", chosen on the dock, was the pirate king and not the nearest captain. The hunt is chosen on land now (V9);
at sea the page is only looked at. V1 to V8 are unchanged.
