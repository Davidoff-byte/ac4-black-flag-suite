# Card L1-v2: the release files on day one
Files: `work/phase7/outgoing/release-N26b` only (no page forge, no Community Patches ini or config from us), on Community Patches Base 1.0.0 from Nexus (set "nexus").
Added for the test: the co-op plugin as a pad only, TestCommands=1, FreezeAnyWindow=1. Data folder = %LOCALAPPDATA%\LivingCaribbean of a new, empty LOCALAPPDATA. krys's last save, a copy. Hidden, muted.
Run: `load_check_v2.sh <run> work\phase7\outgoing\release-N26b nexus` (two starts, five pages each, real close requests).
PASS needs all of:
1. After start 1 the page forge exists with sha256 8c315f81 (first 8), log line `[Page] state=1`; start 2 logs `state=0` and leaves the forge unchanged.
2. Both starts reach the world and are alive after the pages; no CommunityPatches\CrashReport.log; no file in the crash folder; no game_frozen event.
3. In start 2 the pictures show the menu row and all five pages (looked at).
4. Both closes: "closed by itself" within 60 s, and an [Exit] line in each start's log.
5. Journal: the wanted hooks installed (menu_hook, tick_hook, board_choice_hook ok) and waters_fort_taken for Dry Tortuga exactly once over both starts.
6. No feature_error event; the state files are in the data folder, and there is no `state` folder in the game folder.
Also written down, not part of PASS: is the menu row already there in start 1? Nothing here covers boarding.
