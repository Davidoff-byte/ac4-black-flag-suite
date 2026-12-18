# X2 round 1 — INCONCLUSIVE (no positive control), 2026-11-10

Build pin `cddbc41`, ini `ops/deploy/solo-peer-x2.ini` (local peer, StageLog=1), pid 19124, world 0x31804C10.
Puppet `447E6280` spawned by peer9 (`--pos ... --walk`, 3 m circle), shown in the player's scene (log), visible to the user
once the user left the closet; memory position matched the commanded circle.

Observed: guardwatch over 8-10 fighter bodies within 40 m: `CharacterAI+0xA0` = 0 and `+0x7C` = 4 throughout, both with
the puppet ~9 m (wrong floor, z 16.6) and later 2.5 m in front of guard `43C01700` at ground level; `[G10] aggro=0` on
every guard line.

Why it proves nothing (user's game knowledge, confirmed): in an open/unrestricted area AC4 guards are not suspicious of
the player by default - no detection bar fills until the player draws a weapon, shoves, or does something illegal. A
calm puppet walking past a guard would get no reaction even if perception sees it perfectly. Without a positive
control (the same stimulus by the player producing a reaction) "no reaction" is not a negative.

## Round 2 design
- Location: a **restricted area** (red zone - guards detect on sight) with a guard in view of open ground.
- Positive control first: player steps into the guard's view inside the zone -> detection bar fills -> log the
  signal sequence (guardwatch: `CharacterAI+0xA0`, `+0x7C`; `[G10] aggro`). Escape, wait for calm.
- Test: player hidden, puppet placed on the same spot inside the zone (peer9 --pos, --walk).
- PASS (perception sees the puppet): same signal sequence as the control, with the player hidden.
  FAIL (NEGATIVE with method): no change over >= 60 s with the puppet in the guard's view cone at <= 10 m.
