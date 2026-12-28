# N20-living-sea-v7: name tags, sea chart, bounties, real sinkings

| | |
|---|---|
| **Frozen UTC** | `@UTC@` |
| **Build** | CORE-V6-N20 `@ASI@`, sha256 `@ASISHA@` |
| **Pause page** | `@FORGE@`, sha256 `@FORGESHA@` |
| **Checker** | `work/phase7/tools/check_n20_v6.py <run>`, sha256 `@CHKSHA@` |
| **Run script** | `work/phase7/tools/n20run_v6.sh <run> <asi> <forge>`, sha256 `@RUNSHA@` |
| **Pinned save** | `work/phase6/saves-pinned/N19-F3-pre` |

Hidden, muted, offline, pinned save, `FleetTest=2` (counts as at sea on the moored Jackdaw), `TestCommands=1`.
Two fights are called: strength 5 (brig + schooner), then strength 8 (frigate + 2 brigs). Ships are sunk by setting their hull
with the engine's own setter 0x01225A10 in two blows: the first 0 is held at 1.0 by the engine (0x01225BC2, the ship is
disabled), the second 0 posts its sinking event. Everything after that is the game's own sinking and our reading of it.

Why v2 (never run, replaced by v3): v1 FAILED (results/N20-v1.md). It struck once, which only disables a ship; and the overlay drew on a freed swap chain,
so no frame was written. N20c follows the chain the game presents.
Why v3: S1 also showed that no second fight could start. The fleet's own 600 s wave gap was taken for a mission's and never
cleared. N20d clears it; S17 checks that.
Why v4: v3 FAILED (results/N20-v3.md). A pause of more than 4 s called the fight off, and the pause page kept showing the sea
chart whatever was picked, because the panel was only redrawn on the play tick. N20e fixes both (S18, S19), moves the notices
from the health bar to the top centre, and the damaged flagship is photographed from six sides.
Why v5: v4 FAILED (results/N20-v4.md). S5 took it for granted that nobody else shoots: in S3 other guns had the flagship down to 353
before the first blow, so that blow already sank it. S5 checks the test's own tool, not the mod; it now asks that each struck ship was
afloat, at 1.0 or less after the first blow and at 0 after the second. Every check on the mod is unchanged. N20f lines up the
right-hand column on the page, wraps long lines, keeps chart labels off the Jackdaw's arrow; the chart gets land (chart-land.bin).

| Check | Passes when |
|---|---|
| S1 | the render-camera hook installs (own detour or chained) |
| S2 | camera frames rise by more than 500 |
| S3 | every ship of both fleets binds to its slot |
| S4 | more than 200 frames carry a name tag |
| S5 | each of the three ships struck was afloat, is at 1.0 or less after the first blow and at 0 or less after the second |
| S6 | both fights end as "flagship sunk" |
| S7 | at least three ships are seen to sink |
| S8 | one escort counted sunk in fight 1, none in fight 2 |
| S9 | bounty = (250 + 150 x strength + 100 x escorts), double for a rich captain, double for the pirate king; paid whole when the captain is lost or broken, half when the captain got away |
| S10 | the purse rises by exactly what was paid |
| S11 | wanted +1 and -1 once for each fight |
| S12 | around the 45 s pause the fight clock grows by less than 15 s while 45 s or more pass |
| S13 | every frame asked for is written, 23 or more |
| S14 | the page's new items reach the mod |
| S15 | no fight is called off |
| S16 | the game runs to the end |
| S17 | the last hunt_state line between a fight's end and the next fight, and every one from 6 s after it, has override_on 0 (v3 had no line in its window) |
| S18 | each page item shows its own view within 1.5 s, while paused |
| S19 | after the pause the fight goes on: every fleet_resumed line has same 1 |
| S20 | no ship of a fleet is named again as a navy captain's (captain_sighted), during or after its fight |

If an escort's own guns or the save's own ships change a count, the run is still a FAIL and is recorded. The frames are then judged
by eye: tags sit over the right ships, text is readable, the chart and lists fit the page. That judgement is written in the
result, apart from the checks. Not covered here: a boarding, an escape, krys's own play.

Why v6: same criteria, same checker and run script as v5, new build N20g. The only source change is in overlay_sea.h: with land present the
chart's frame is the mapped square itself, and the land is darker so labels on it read better. By eye: no coast may end inside the frame.

Why v7: krys played N20g on 2026-12-22 and the log showed a spared flagship named again as a navy captain's one second after the fight. S20 looks
for that; krys's own journal must FAIL it. S1 to S19 are unchanged. No boarding happens in this run: that case itself is covered by the simulator only.
