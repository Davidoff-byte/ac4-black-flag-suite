# ShipMirror self-test — crash near the mirrored ships, 2026-11-12

```
BUILD  : EXP-c82a696-shipmirror-3245D510, ini shipmirror-selftest.ini (EntitySelfTest=1, Max=4, Offset=60, ShipMirror=1,
         ShipMirrorForceProxy=1), pid 19552 (0x4C60). Log phase1_log_19552.txt, last write 10:32:18.
CRASH  : WER 10:32:18, AC4BFSP.exe, 0xC0000005, offset 0x0035A1F8 = VA 0x0075A1F8.
```

Before the crash (log): 4 proxies created, classMiss=0 (class 2 x3, class 4 x1; sources same-class AI ships). **Source
`4368ECA0` was cloned twice** (proxies 2 and 3). 4 stat windows (~20 s) with live=4. The logged `meanErr=0.00` is
**tautological** (measured right after the write) - it proves only that the write happened. Fix: measure the proxy's
position at the NEXT apply against the previous command.

## The faulting code (IDA, instructions)

```
sub_75A1F0 (29 B):  0075A1F8  mov ecx,[ecx+0A0h]  ; <- fault: `this` invalid
                    0075A1FE  mov ecx,[ecx+4] / add ecx,0Ch / call sub_5D55C0
sub_5D55C0: writes a float4 (or 4 x int16 normalised) into a packed buffer at *(a2+164) by format *(a2+144) - per-instance
            render data.
callers: sub_4AD990 (recursive over a node hierarchy, child count u16 at +0x7A; calls sub_75A1F0(&rec[2]) when *(node+32)==0)
         <- sub_65DDC0; sub_6CDEC0 <- sub_6D99E0; sub_423500 (jump).
```

So: a hierarchy walk propagating a transform into each node's render instance dereferenced an invalid render-instance
pointer.

## Hypothesis (UNVERIFIED) and the evidence for it

The clone shares render-side objects with its source (DuplicateShip deep-copies the EntityGroup and only +0x78 / +0xE8
components explicitly); when the player approached, the SOURCE AI ship changed LOD/streaming state and rebuilt its
render objects, leaving the clone's references dangling; the next transform push through the clone's hierarchy faulted.
Supporting: timing ("crashed when I got near them"); the working single ghost always clones the player's own ship, which
never streams out; `ghost-identity-implementation.md` §3.1 ties a duplicate's streaming/LOD state to its source; the
GhostProxy route never clones one source twice (`ProxySrcUsed`) and this pool did.

## Ways forward (ranked)

1. **Do not clone streaming AI ships.** Make proxies the engine's own way - a real ship spawn (F11 probe
   `ShipSpawnReq` 0x01082810 / the naval spawner) or an EntityBuilder build as the character puppet does - then disable
   its AI and drive it. No shared render state. Static RE required first.
2. Interim mitigation only: one clone per source + prefer the player's own ship / sources that stay loaded. Does not
   remove the failure mode.
