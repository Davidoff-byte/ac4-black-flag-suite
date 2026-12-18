# Does DisableSpawns stop naval traffic? — self-controlled live test, 2026-11-12

```
BUILD  : EXP-cf06134-naval-149D64FB (feat/live-tests), ini ops/deploy/naval-test.ini (A.ini + NavalCountLog=1), pid 3256
METHOD : [Coop] NavalCountLog: every 10 s, naval-list count (mgr+0x3EE) + ship ids (hc+0x0C) never seen before.
         Phase A 180 s spawns allowed (SpawningRequest gate installed pass-through); phase B 180 s g_disableSpawns=1
         (MySpawnRequest declines SpawningRequest::Spawn, RVA 0x39B8D0, while the player is in world).
COVERED: 1 session at sea, user sailing; 16 distinct ship ids seen. AC4BFSP only.
```

| phase | spawning | new ids (after each phase's first window) | naval-list count |
|---|---|---|---|
| A, 0-181 s | allowed | **8** (t=20,30,51,101,111,131 +1 each; 151 +2) | 8 -> 10, 5 after t=161 (user moved) |
| B, 191-321 s+ | **declined** | **0** in 14 windows | 5 -> 4 -> 2 -> **1** (ships leave range, none replace them) |

**Result: DisableSpawns blocks naval traffic spawns** (positive control in the same session). Oracle line, verbatim:
`[E] ev=naval-spawn verdict=PASS newA=8 newB=0 (DisableSpawns restored to 0)` (phase B: 17 windows, t=191-361 s, 0 new).

Side effect (from the hook's own documented scope, phase1.cpp:115-125): the gate declines **every** ambient spawn
(crowd, blob NPCs, guards, naval) during live play. A guest running it presents an empty world unless the host fills it.

Unverified: which ship the remaining n=1 is (expected: the player's own ship, which sits in the naval list).

Consequence for ship identity (`ship-identity-2026-11-12.md`): step 1 of host-authoritative traffic exists - the guest
can be made to spawn no traffic of its own.
