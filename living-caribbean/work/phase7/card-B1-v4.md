# Card B1-v4: can the friend's crash while boarding a captain's ship be repeated?
Build N20g and the page, settings and Community Patches files of the friend's zip, no config folder, no version.dll. Added: the co-op plugin as a pad only (all of
its game changes and crash guards off) and TestCommands=1. Hidden, muted, 1280x720. Save N19-F3-pre.
Plan: `friend_hold_v2.sh <run> friend hold, then plan.txt with 3:0,5:1,3:2,5:0,4:1,6:2,3:0,5:0`: schooners and brigs. Each is crippled by a real shot, boarded with B, 40 s of open fight on the
deck, then the enemies are killed one after another; a choice is made with the pad. The practice run B1-T1 (not counted) set the script up: 2 boardings, no crash.
Read from the run: the number of boarding_outcome events with their class and token; process alive to the end; no new CommunityPatches\CrashReport.log.
- CRASH = process gone or a crash report written. The report's address and stack are the evidence.
- NO CRASH = at least 4 boardings with an outcome token and alive at the end. This does not prove the friend's PC cannot crash.
- NOT DECIDED = anything else (too few boardings).
Not covered: frigates and men o' war (their flag has to be cut down by climbing), the friend's PC, graphics card, overlays and save.
