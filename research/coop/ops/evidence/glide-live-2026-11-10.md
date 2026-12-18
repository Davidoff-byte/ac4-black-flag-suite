# F2 "glide" — live test, 2026-11-10: the puppet already HAS a live skeleton and animates

Status: **RESOLVED for build `1eb652d` (= pin `cddbc41` + SkelAttach code, which did not need to act).**
Supersedes the premise of HANDOFF-2026-11-10 §3 ("the builder attaches no skeleton; the body glides") for the
current code path. The fix code is kept on branch `feat/skel-attach` (default off, harmless); it is not needed.

```
RUN    : host A, solo, pid 22520, EXP-1eb652d-skel-AFAED97E.asi, ini ops/deploy/solo-peer-skel.ini (SkelAttach=1,
         PeerIP=127.0.0.1, PeerPort=47802), synthetic peer: peer9.py --walk --echo-pos --duration 300
METHOD : [Skel] log lines from the mod; component scan by vtable 0x01E41E58; 1-second read-only differentials of the
         skeleton (0x340) and of every heap block its fields point to (0x400 each), player as positive control;
         visual confirmation by the user.
```

## Observations

1. `[Net] peer in world -> spawning puppet` then `[Skel] puppet already has a SkeletonComponent - nothing to do`:
   `ghost skel=44A4B790 owner(+8)=446C2BF0 (the puppet) model(+0x20)=30EBC494 +0x124=446C2BF0 +0x128=314B44A0
   +0x134=242FC390 flags(+0x335)=84` - created, attached, model set, M3 build bit (0x04) set. The builder DID attach it.
2. User, looking at the puppet: **"its walking"** (animated legs, not a gliding pose).
3. Skeleton flags `+0x335` = `9C` on both player and puppet a few seconds later.
4. Pose activity, words changed in 1 s (player walking / puppet walking): `*(+0x1EC)` 140/140, `*(+0x1E8)` 118/118,
   `*(+0x4C)` 127/99, `*(+0x144)` 81/53; `*(+0x134)` 208 on the player, small on the puppet (local-simulation buffer
   vs the puppet's replayed action/blend drive - interpretation, not proven).

## Consequences

- O4/O5 (glide) close: no engine work required on the current path. The recipe in
  `skeleton-attach-recipe-2026-11-10.md` stays valid (verified in IDA) for any FUTURE body that is built without a
  skeleton (e.g. a guard-shaped spawn, F9).
- The glide reports in the corpus predate the action/blend drive (`DriveActions=1`, blend + timescale on the wire,
  phase1.cpp ApplyRemoteState). Which change removed it is not established.
- Next for animation quality is F3 (pose parity by bone hash), not F2.
