# AI ship identity across machines — live read, 2026-11-12

```
CLAIM  : AI (naval traffic) ships cannot be matched across machines by object id.
METHOD : read-only live walk of World+0x80 (pid 27036, world 0x2FCF4090): for every entity with vtable 0x01E4A128 the
         HandleContainer's u64 id at hc+0x0C (same field phase1.cpp:2909 reads). Mint band rule from
         ghost-liveness-r4.md: hi == 0 && lo in [0xF0000000, 0xF7FFFFFF] = minted at runtime; otherwise data-defined.
COVERED: 1 session, 1 location (near the boarding test). Raw: RUN-2026-11-12-shipids-session1.txt.
NAMES  : none relied on.
VERDICT: the naval-list ship tested is MINTED (one sample, plus every 0x01E4A128 body within 30 m). Cross-machine
         equality of minted ids is NOT measured; it is not expected (mint order = spawn order) - UNPROVEN either way.
```

Observations:
- vtable `0x01E4A128` is the generic **`EntityGroup`** class, not "ship": 606 bodies matched (ships and their sub-groups,
  other groups). Classify ships by the naval list (`GetShipEntity`), not by this vtable alone.
- The ship boarded today (`3F329940`, chosen from the naval list by BoardableTest) has id `0xF000353B` - **minted**.
  Every `0x01E4A128` body within 30 m of the player was minted (50 total). 556 bodies carry data ids, the nearest at 560 m
  (static set pieces - unverified what they are).
- Consequence: the entity lane's current ship key (naval-manager index, CLAIMS C13 "not portable") cannot be replaced by
  the object id for traffic ships. There is no shared identity to find - it has to be **created** by one authority.

## Design that follows (host-authoritative naval traffic) - parts that exist, parts to verify

| step | existing code | to verify (solo-checkable unless marked) |
|---|---|---|
| guest spawns no traffic of its own | `[Coop] DisableSpawns` hooks `SpawningRequest::Spawn` (RVA 0x39B8D0) during live play; its comment says naval spawns funnel through it | **not verified for naval**: solo run with DisableSpawns=1, count naval-list ships over time |
| host sends each nearby AI ship with **its own id** as the key (host minted id, class, pos/quat, hull, boardable) | entity lane kind 1 + `shipClass` decode + hull read | wire: key = host objId instead of index (record already carries `wireId`); boardable byte = 1 new field -> proto bump |
| guest creates one proxy per host ship and drives it | ghost ship / GhostProxy (`DuplicateShip`, hull raw write, class-exact pick) for the peer's ship | N proxies instead of 1; despawn when the host stops sending |
| boarding mirror | `SetBoardable` + hull write (F8, verified today) | apply on the proxy |

Cheapest next measurement: DisableSpawns=1 solo - does the naval list stop growing / drain? That decides whether step 1 exists.
**DONE 2026-11-12 (`RUN-2026-11-12-naval-spawn.md`): yes** - 8 new ship ids in 180 s with spawns allowed, 0 in the next 130+ s
with the gate on; the list drained 5 -> 1. Step 1 exists.
