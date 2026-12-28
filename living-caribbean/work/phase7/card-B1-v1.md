# Card B1-v1: can the friend's crash while boarding a captain's ship be repeated?
Build N20g and the page, settings and Community Patches files of the friend's zip, no config folder, no version.dll. Added: the co-op plugin as a pad only (all of
its game changes and crash guards off) and TestCommands=1. Hidden, muted, 1280x720. Save N19-F3-pre.
Plan: `friend_run_v1.sh <run> friend 3:0,5:1,7:2,10:0,3:1,7:1` = schooner, brig, frigate, man o' war, schooner, frigate; each weakened with the engine's own hull
setter, boarded with B, the deck cleared, a choice made.
Read from the run: the number of fleet_boarded events with their ship and token; process alive to the end; no new CommunityPatches\CrashReport.log.
- CRASH = process gone or a crash report written. The report's address and stack are the evidence.
- NO CRASH = at least 4 boardings with an outcome token and alive at the end. This does not prove the friend's PC cannot crash.
- NOT DECIDED = anything else (too few boardings).
Not covered: the friend's PC, speed, graphics card, overlays and save; a real gun fight before the boarding.
