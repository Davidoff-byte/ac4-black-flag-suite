# Card B2-v1: scripted boardings on the new build N26a with the friend's Community Patches files
Files: release-N26a on the set "friend2" (the friend's Community Patches files). Added: the co-op plugin as a pad only, TestCommands=1, FreezeAnyWindow=1. Hidden, muted, 1280x720. Save N19-F3-pre.
Run: `new_hold_v2.sh <run> work\phase7\outgoing\release-N26a friend2`, then plan.txt = 3:0,5:1,3:2,5:0,4:1,6:2,3:0,5:0,4:2,6:1,3:1,5:2 (board_many_v4.py: real shot, B, 40 s of open fight, enemies killed two at a time, choice with the pad). A flagship that turns out to be a gunboat is not a boarding.
- PASS = at least 10 boardings with an outcome token in one start; alive at the end; closed by itself; no CrashReport.log, no file in the crash folder, no game_frozen event.
- FAIL = process gone, a crash report, or a freeze report.
- NOT DECIDED = anything else.
Also written down: per boarding class, choice and token; how often each guard stepped in; escorts there or not.
Not covered: frigates and men o' war, a high frame rate, the friend's PC.
