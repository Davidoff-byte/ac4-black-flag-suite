# X2b — puppet with collision ON is still ignored: collision hypothesis REFUTED. 2026-11-10

```
CLAIM  : enabling the puppet's physics/collision (PuppetPhysics=1) does not make rooftop guards detect it.
METHOD : build EXP-19788a1 (pin cddbc41 + flagged tests), ini next-live.ini (PuppetPhysics=1, local peer), pid 20460,
         world 0x34CD5B00. Log confirms "[Pup] mode=physics physics=1 collision=untouched". guardwatch (<=45 m, 4 Hz).
         peer9 --pos -57.86,-33.32,16.58 --walk (3 m circle 8 m in front of rooftop guard 433883E0). Player hidden
         on a higher roof. Control: round 3 (same mechanics: rooftop guard detects the player at 21 m, +0x7C 4->12,
         +0x7E pulse 10); the user declined a fresh control as redundant.
COVERED: 2 rooftop guards, ~57 s; guard 433883E0 faced the puppet head-on (cos 0.92) at 11.0 m, dz 0.0;
         432BDAF0 at 17.7 m facing away. 12-14 fighter bodies tracked.
VERDICT: NEGATIVE. Supersedes the collision hypothesis of stealth-puppet-invisible-static-2026-11-10.md.
```

Observed: `+0x7C` 4 and `CharacterAI+0xA0` 0 on every tracked guard for the whole run; only the routine `+0x7E` 0->1->0
pulses seen on calm guards at all distances. User: "he doesn't give a fuck about the puppet, like he's not there".

## What remains (ranked)

1. **Detection is driven per player by a player-centric system** (rooftop/restricted zones warn and attack *the player*;
   the zone logic may track the local player/gamer's position, not bodies seen). Static: who posts to the perception
   `Channel` subscribed by `0x174AF70`, and what entity those events carry.
2. **The puppet's pad/gamer slot is not "the local player"** - enrolled (own pad) but if detection asks "is this the
   gamer on the active pad / the camera's player", the puppet fails.
3. Visual-only checks (line of sight against the render mesh) - least likely given facing 0.92 at 11 m.

Practical consequence for co-op: on the host, guards will not react to the guest by default. Stealth parity needs the
engine's detection to be told about the guest's body explicitly (find the poster), or a mod-side relay (host decides
"guest detected" by its own cone/distance test and drives the guard's reaction through the reaction stack found at
`CharacterAI+0xA0` / its push function `sub_154D2E0`).
