# X2 round 2 — INCONCLUSIVE (corrected same day). 2026-11-10

> **CORRECTION (user, immediately after):** the player was **not** in a restricted area. The control's 75 % bar came from
> the player instigating at 1.1 m in an open area; the puppet only walked and instigated nothing. The control and the
> test therefore did not apply the same stimulus, and everything below that calls this a restricted-zone NEGATIVE is
> withdrawn. The measurements stand; the verdict is **INCONCLUSIVE**. Round 3 = a real restricted area (detection on
> sight, no instigation needed), control and test at the same spot.

# (original text, verdict withdrawn) X2 round 2 — puppet NOT detected in a restricted zone (control positive)

```
CLAIM  : a guard in a restricted zone does not react to the puppet the way it reacts to the player.
METHOD : pin cddbc41, ini solo-peer-x2 (local peer, StageLog=1), pid 19124. guardwatch.py r2 (all fighter bodies
         <=45 m, 4 Hz: behaviour +0x7C, CharacterAI+0xA0) + the mod's [G10] lines (HumanGroundStage, aggro, dPeer,
         dPlayer). Control: player walks into the guards' view inside the zone. Test: player hidden 10-13 m away and
         ~9 m above; peer9 --pos -84.63,-91.45,11.89 --walk (3 m circle centred 2.5 m in front of guard 446C4770).
COVERED: 1 location, 2 guards (G10 keys 8 and 10), ~31 s of puppet presence at 3.6-5.4 m (dPeer), puppet shown in the
         player's scene (log). Single machine, AC4BFSP only. Puppet = player-selector body built by TrySpawnPuppet.
VERDICT: NEGATIVE for this setup (control positive, test silent). Mechanism UNPROVEN.
```

| | control (player) | test (puppet, player hidden) |
|---|---|---|
| nearest guard distance | 1.1-3.1 m (dPlayer) | 3.6-5.4 m (dPeer) |
| `[G10] stage` keys 8/10 | **1 -> 3** (alias 801FC82C) | **1 throughout** |
| behaviour `+0x7C` | 4 -> **8** on `446C4770` | no change (the 8 is left over from the control) |
| `CharacterAI+0xA0` | 0 (75 % bar only, no conflict) | 0 |
| user | bar filled to 75 % quickly | no reaction reported |

## Reading (hypotheses, ranked; none proven)

1. **Restricted-zone detection is player-centric**: trespass detection may be driven by the player's zone state, not
   by a guard seeing an arbitrary body. Then the perception chain (no "is player" gate, per perception-* evidence) is
   never asked about the puppet.
2. **The puppet is deliberately kept out of player/gamer enrollment**: `TrySpawnPuppet` sets `g_blockReg` so
   `BhvAssassin::AddToWorldInternal` skips player/gamer/pad registration (phase1.cpp:556-559). If detection targets
   come from that registry, the puppet is invisible to it by construction - a mod choice, reversible.
3. Line of sight / facing: the circle passes in front of the guard, but facing was not measured continuously.

## Next (cheap first)

- Static: what the zone/trespass check enumerates (the "detection target" source) - xrefs from the perception
  manager step (`perception-manager-step.md`) and the gamer registry that `g_blockReg` suppresses.
- Live: same test with the puppet *attacking* (peer action alias) - a shove/weapon draws suspicion in open areas
  too (user's game knowledge) and removes the zone question.
- Live: a build with `g_blockReg` disabled for the puppet behind a flag (risk: the puppet may take pad/camera
  ownership - the reason the block exists).
