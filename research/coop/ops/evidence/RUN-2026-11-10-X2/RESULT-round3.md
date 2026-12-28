# X2 round 3 (rooftops) — puppet NOT perceived; control positive. 2026-11-10

```
CLAIM  : a rooftop guard that detects the player at ~21 m does not detect the puppet at ~7-8 m on the same roof.
METHOD : pin cddbc41, ini solo-peer-x2 (local peer, StageLog=1), pid 19124, world 0x31804C10.
         guardwatch r3 (all fighter bodies <=45 m, 4 Hz: behaviour +0x7C/+0x7E, CharacterAI+0xA0).
         Rooftop guards detect on sight without instigation (user's game knowledge; confirmed by the control).
         Control: player walks along the roof toward guard 4A751350. Test: player hidden below the roofline (z 20.4 vs
         roof 23.4); peer9 --pos -137.06,-56.75,23.38 --walk (3 m circle 8 m in front of the second rooftop guard
         4488D2B0, which was still unalerted). Puppet visible in the player's scene (log) and to the user.
COVERED: 1 roof, 1 control guard, 1 test guard, ~71 s of puppet presence (tracker 41.9 -> 112.9 s) at 6.9-8 m, same
         height (dz 0.0). Facing NOT controlled continuously (one sample: puppet at cos -0.23, i.e. to the side).
         AC4BFSP only. Puppet = player-selector body built by TrySpawnPuppet with g_blockReg set.
VERDICT: NEGATIVE for this setup. Mechanism UNPROVEN.
```

| | control (player) | test (puppet, player hidden) |
|---|---|---|
| guard | `4A751350` | `4488D2B0` |
| distance at the event | 21.0 m | 6.9-8.0 m for 71 s |
| behaviour `+0x7C` | **4 -> 12** at 23.0 s (latched) | **4 throughout** |
| behaviour `+0x7E` pulse | **10** (new value, only at detection) | only 0->2->0 once (85.6 s) - the routine pulse also seen on calm guards 20-40 m away |
| `CharacterAI+0xA0` | 0 (detected, no conflict) | 0 |
| user, watching | detection bar filled | "doesn't look like the guard registers the puppet" |

New signature from the control: rooftop detection = `+0x7C` 4 -> **12** with a `+0x7E` **10** pulse. (Earlier "12 = joined
a fight" is therefore also "detected from range"; 8 was seen for close detection and for fighting. +0x7C is a latched
"how this guard has engaged the player" marker, not a live alert level.)

> **Update (same day, static):** candidate 1 below is **retracted** - the mod gives the puppet its own empty pad slot,
> it is enrolled. Leading hypothesis now: the puppet's collision layer is set to Disabled (PuppetPhysics=0) and
> perception candidates arrive as events on a `Channel`, not from a spatial scan. Decisive config-only test:
> `PuppetPhysics=1`. See `ops/evidence/stealth-puppet-invisible-static-2026-11-10.md`.

## Mechanism candidates (ranked; not tested) — superseded, see the update above

1. **The mod's own `g_blockReg`** makes `BhvAssassin::AddToWorldInternal` skip player/gamer/pad enrollment for the
   puppet (phase1.cpp, TrySpawnPuppet step 5). If guard detection enumerates registered gamers/players, the puppet
   is excluded by construction - reversible behind a flag, at the risk the block exists for (pad/camera hijack).
2. Detection keyed on the player through another path (target list built from the player/gamer manager rather than
   from the spatial query the perception-* notes read).
3. Facing/occlusion during the 71 s - weakest given distance, height and duration, but not excluded.

## Next

1. Static (IDA): from the detection signature, find the writer of behaviour `+0x7C` = 12 / `+0x7E` = 10 and walk back
   to the candidate list it consumed (dispsweep disp=0x7C / 0x7E in the behaviour band, like the CharacterAI+0xA0 hunt).
2. Static: what `g_blockReg` suppresses (`BhvAssassin::AddToWorldInternal`) and whether that registry feeds detection.
3. Live, only after 1-2: a flagged build that lets the puppet enroll (no pad), re-run this exact rooftop protocol.
