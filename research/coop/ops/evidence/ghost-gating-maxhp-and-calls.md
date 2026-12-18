# N2 + N6 + F5 — closing audit: ghost gating, max HP on the wire, engine-call inventory

Scope: `ref/AC4Coop/src/*.cpp`, `*.h`, `ref/AC4Coop/decomp/units.json`, `ref/AC4Coop/tools/spine_gate.py`,
`ops/tools/wire_model_test.py`. Read-only audit; no code changed. Every claim below is anchored to a
symbol in the tree. Items I could not settle from the source alone are in **UNPROVEN**.

---

## PART A — N2: is the ghost ship's visibility gated like the player lane?

**Answer: no. The ghost has no `worldId` / `sceneKey` comparison of its own.** It inherits the gate only
*indirectly and latched*, through `Phase1::ApplyRemoteState`, and the latch is never cleared by a world
change. See A.3 for the concrete failure.

### A.1 What gates the player lane (symbols)

Capture side (`Phase1::CaptureLocalState`):

| symbol | origin |
|---|---|
| `local.worldId` | `world->GetObjectID()` — `ManagedObject::GetObjectID` |
| `local.sceneKey` | `computeSceneKey(World*, Entity*)` — packed world-cell of the player (0 = unknown) |
| `local.sceneCellId` | engine's own last-load cell id (diagnosis only) |
| `world` | `World::GetCurrentWorld()` |
| `player` | `world->GetPlayer()` |

Receive/drive side (`Phase1::EntitySyncTick`), three independent tests:

| test | expression |
|---|---|
| `protoOk` | `gotRaw && raw.protoVer == NET_PROTO_VER` |
| `sameScene` | `(s_sceneAware == 0) \|\| !sceneKnown \|\| (raw.sceneKey == local.sceneKey)` |
| `rawSameWorld` | `gotRaw && localOk && raw.worldId == local.worldId && protoOk && sameScene` |
| `peerPresent` | `rawSameWorld && (now - lastFreshMs) < 2000 && timerOk` |
| `remoteSceneOk` | `(s_sceneAware == 0) \|\| remote.sceneKey == 0 \|\| local.sceneKey == 0 \|\| remote.sceneKey == local.sceneKey` |

`Phase1::ApplyRemoteState` is called **only** behind
`haveRemote && remote.valid && remote.worldId == local.worldId && remote.protoVer == NET_PROTO_VER && remoteSceneOk`.
`localOk` is set from `Phase1::CaptureLocalState` succeeding this tick. `s_sceneAware` is the
`[Coop] SceneAware` ini flag; `s_netStrictPeer` (`[Coop] NetStrictPeer`) arms the 2 s receive-timer term.

The puppet additionally has its own recorded id: `g_puppetWorldId` (set at spawn, compared in the D3
world-change gate `puppetSameWorld = (local.worldId == g_puppetWorldId)`).

### A.2 What the ghost consults instead

| ghost symbol | role | gated by |
|---|---|---|
| `g_ghostShip` | the spawned clone (`EntityGroup::Duplicate` of the **local** Jackdaw) | nothing |
| `g_ghostObjId` | liveness probe via `ResolveEntityById(g_ghostObjId)` | entity identity only — **no world check** |
| `g_ghostHasSync` | `1` = drive the ghost to `g_ghostSyncPos` / `g_ghostSyncQuat` | a **latch**, set/cleared inside `ApplyRemoteState` |
| `g_ghostAuto` | `1` = spawned by the net path, so disembark despawns it | nothing |
| `g_ghostSyncHP` / `g_ghostAppliedHP` | ShipHPSync value + change guard | nothing |
| `g_localShipZ` | local wave height used as the ghost's Z | nothing |
| `s_shipGhost` | `[Coop] ShipGhost` ini flag | nothing |

- `g_ghostHasSync = 1` sits in the `if (s.valid && s.shipValid)` arm of `ApplyRemoteState`; `= 0` in the
  `else`. Because `ApplyRemoteState` is only reachable through the `remoteSceneOk` / `remote.worldId ==
  local.worldId` guard, the *position source* is gated. The *consumer* is not:
  - auto-spawn: `if (s_shipGhost && g_ghostHasSync && !g_ghostShip) GhostTrack(SpawnGhostShip());` — latch only;
  - auto-despawn: `else if (!g_ghostHasSync && g_ghostAuto && g_ghostShip) Phase1::DespawnGhostShip();`
  - direct drive: `if (g_ghostShip && g_ghostHasSync) { ... SetGlobalMatrixInternal(..., false) ... }` — every frame, unconditional;
  - render override: `if (g_ghostShip && g_ghostHasSync && thisEnt == (uint32_t)g_ghostShip)` inside `LogSetGlobalMatrix`.
- `SpawnGhostShip()` calls `World::GetCurrentWorld()` and `world->GetPlayer()` — the **local** world — and
  never compares the peer's `worldId`.
- `Phase1::DespawnGhostShip()` is the only removal path and hides by writing the matrix far away
  (`M42 = -100000`) rather than `World::RemoveEntity` (SHIP-RE C11 crash).

### A.3 Table — `ghost aspect | gated by | where`

| ghost aspect | gated by | where |
|---|---|---|
| ghost X/Y/quaternion source | **indirect + latched** — `g_ghostHasSync` set only under `remote.worldId == local.worldId && protoOk && remoteSceneOk` | `Phase1::ApplyRemoteState` |
| ghost X/Y/quaternion drive (render) | **nothing** — `g_ghostShip && g_ghostHasSync` | `Phase1::EntitySyncTick`, `LogSetGlobalMatrix` |
| ghost Z | **nothing** — `g_localShipZ` (local wave height), by design (authority model C4) | `LogSetGlobalMatrix` |
| ghost auto-spawn | **latch only** — `s_shipGhost && g_ghostHasSync && !g_ghostShip`; no `worldId`/`sceneKey` | `Phase1::EntitySyncTick` |
| ghost auto-despawn | **latch only** — `!g_ghostHasSync && g_ghostAuto`; needs a packet with `s.valid && !s.shipValid` to be *applied* | `Phase1::EntitySyncTick` |
| ghost liveness | `ResolveEntityById(g_ghostObjId)` — identity, not world | `Phase1::EntitySyncTick` |
| ghost hull HP (ShipHPSync) | **indirect** — `s.shipHP` inside `ApplyRemoteState`, then `WriteShipHullHPRaw(g_ghostShip, ...)` with no world check | `Phase1::ApplyRemoteState` |
| manual ghost (F12) | **nothing** — `g_ghostAuto = false`, persists until F11 | `Phase1::TryShipDupProbe`, `Phase1::RequestGhostDespawn` |

**Defect N2 (static reading, not yet reproduced live):** `g_ghostHasSync` is a latch with no world
epoch. If the peer changes world/scene, `ApplyRemoteState` stops being called, nothing clears the latch,
and the ghost keeps being driven at the peer's last known ship position — *in the local world*. The
liveness probe actively makes the spawn case worse: the streamer freeing the clone on a world change
nulls `g_ghostShip`, so `s_shipGhost && g_ghostHasSync && !g_ghostShip` then auto-spawns a fresh ghost in
the new world. The fix shape is to AND the ghost drive/spawn with the same `peerPresent` /
`rawSameWorld` predicate the puppet uses, or to clear `g_ghostHasSync` from the `!rawSameWorld` branch.

---

## PART B — N6: does max hull HP (`GcLShip+0xB4`) need to be transmitted?

**Decision: `send max HP: no` (for the current consumer set).**

### B.1 Every consumer of absolute hull value for a ghost

| consumer | needs max? | evidence |
|---|---|---|
| `WriteShipHullHPRaw(void*, float)` — the only writer on the ghost | **no** | writes `*(float*)(hobj + 0xD0) = hp` directly; the only clamp is a sanity window `hp >= -1.0e6f && hp <= 1.0e7f`. No `+0xB4` read. |
| damage-aware setter, vtable slot `0x12C` (thunk to `sub_1225A10`) | **would** need it (it clamps + zero-event + republishes the HUD fraction) — but it is **not** used on the ghost: *"NEVER use this on a real ship"* / the raw write is chosen precisely because it *"sets the value the ghost carries without firing events or republishing the HUD fraction"* | comment on `WriteShipHullHPRaw`; `ReadShipHullHP` uses slot `0x1B4` |
| ghost HUD / bar | **none exists** — the ghost is a render-only duplicate and the raw path deliberately does not republish the HUD fraction | same comment; no bar/hud symbol reads `g_ghostSyncHP` |
| `EntityState::hullHP` (legacy int, `EF_HULLHP`) | **no** — integer copy on the entity lane, not converted to/from `PlayerState::shipHP` (wire-audit M5), and no fraction is computed | `netstate.h` `EntityState` / `EntityField::EF_HULLHP` |
| `ShipTest` harness (mode 1/2) | **no** — reads `+0xB4` from the **local** `ShipGcLObj(se)` for the ship it is damaging, never from the ghost | `Phase1::CaptureShips` |

Is a bare `shipHP` interpretable without the max? **Yes, absolutely.** `+0xD0` is an absolute point
count in the same units as `+0xB4`, and `WriteShipHullHPRaw` writes absolute→absolute with no ratio. No
current code divides ghost HP by anything.

**The latent issue, not a reason to send it yet:** the ghost is a deep copy of the *local* Jackdaw, so
its own `+0xB4` is the *local* ship's max, not the peer's. It is wrong for the peer whenever the two
ships differ (different upgrades). That is inert today because nothing reads the ghost's `+0xB4`. It
becomes live the moment a ghost health bar, a fraction, or the damage-aware setter is used on the ghost
— that is exactly when `shipMaxHP` must be added.

### B.2 Cost of adding it

- `PlayerState` is `#pragma pack(1)`; a `float shipMaxHP` appended next to `shipHP` makes it
  **560 → 564 bytes**.
- `ops/tools/wire_model_test.py` asserts 560 in two independent places (`c_total != 560` and
  `py_total != 560`), so the test must be updated in the same commit as the struct.
- **A proto bump is required: `NET_PROTO_VER` 10 → 11.** Two reasons, both in `net.cpp`:
  1. `net.cpp` demuxes by length: `bool playerPkt = (magic == NET_MAGIC && n == (int)sizeof(PlayerState));`
     A 564-byte datagram from a new peer would fail demux on an old peer (and vice versa) *before* any
     version check, so the bump is what turns a silent drop into the logged `DEC_PROTO` path.
  2. The player lane now rejects on version: `const bool playerOk = playerPkt && peerProto == NET_PROTO_VER;`
     followed by `LogProtoMismatch("player", peerProto)` / `g_rxProtoMismatch`. Without the bump, a peer
     whose struct shifted would be parsed as garbage. Precedent: 9 → 10 changed `shipHP` int32→float
     **without** changing `sizeof` and still bumped.

Note the existing per-`EntityState` legacy `hullHP` is *not* a substitute: it is an int copy with no
defined unit relationship to `shipHP` (wire-audit M5), so promoting it would be a different, larger change.

### B.3 Wire consequence

**Banner (2026-11-08):** this option was superseded -- the send path landed at proto 11 (`PlayerState` 576 B, `shipMaxHP` @556); the 560 B / proto-10 figures below are the rejected option, not current.

Not sending: wire stays **560 B/player packet**, `NET_PROTO_VER` stays **10**, `wire_model_test.py` stays
green, and `ShipHPSync` remains a whole-number-free absolute mirror with no HUD effect. Sending would cost
**+4 B per player datagram (~0.7 %)** at the current packet rate — trivially cheap, but it buys nothing
until a ghost-side consumer of the max exists.

---

## PART C — F5: engine-call inventory in `ref/AC4Coop/src/*.cpp`

Method: independent re-implementation of the cast-and-call form `)0xADDR)(`, 6–8 hex digits, scanning
`src/*.cpp` and `src/*.h` (the gate scans both; every hit is in a `.cpp`), then normalised to 8 hex and
matched against `decomp/units.json`.

**Total: 7 unique addresses, all with a unit, all called from `phase1.cpp`.**

| addr | unit present? | symbol (`units.json`) |
|---|---|---|
| `0x00636480` | YES | `StateBitfieldSetter` |
| `0x00A1D0D0` | YES | `ComponentClassId` |
| `0x01038330` | YES | `ComponentTargetFromEntity` |
| `0x010EF8C0` | YES | `GetComponentByCrc1588608236` |
| `0x0133F550` | YES | `IsAliveByCrcService` |
| `0x01719FF0` | YES | `IsEnemyOfOwner` |
| `0x019FB4C0` | YES | `SetLife` |

### C.2 Cross-check against `tools/spine_gate.py`

`spine_gate.py` `CALL_RE = re.compile(r"\)\s*0x([0-9A-Fa-f]{6,8})\s*\)\s*\(")` over `src/*.cpp, *.h`,
keyed on `addr.upper().lstrip("0").zfill(8)`, reporting `engine_calls = len(calls)` and
`calls_without_unit`.

| metric | gate (`spine_gate.py`) | this audit | drift |
|---|---|---|---|
| unique engine calls | 7 | 7 | **0** |
| calls without a unit | 0 | 0 | **0** |
| gate verdict | `receipts: OK` + `without a unit: 0` → exit 0 | — | **0** |

**Agreement.** Caveat on the strength of that agreement: the check is pattern-identical by construction,
so it proves the two scanners read the tree the same way, **not** that the pattern catches every engine
call.

### C.3 Addresses of 7 or 9 hex digits — the known invisible-call class

Scanned with a deliberately loose pattern `)\s*0x([0-9A-Fa-f]+)\s*\)\s*\(` (any digit count) across the
same files:

- **found: 0** calls with 5, 7, or 9+ hex digits. Every cast-and-call address in the tree is 6–8 digits,
  so this bug class is **not present today**.
- The class is still live as a regression risk: the gate's `{6,8}` quantifier is a silent filter, which is
  how it went unnoticed once before. A cheap hardening is to make the loose pattern the primary one and
  reject any match whose digit count is not 6–8, instead of letting it fall out of the regex.

**Form gap (separate from the digit gap, and real):** the gate only recognises the inline
cast-and-call `((T)0xADDR)(...)`. Calls routed through a helper, e.g.
`Hook::CallClassMethod<void, void*, void*>(0x00C4F2A0, body, cinfo)` in `ConstructGhostBody`, pass the
address as an *argument* and never match `CALL_RE`. `Hook::CallClassMethod` / `Hook::Call*` sites are
therefore outside the spine gate by construction, whatever their address length. I observed at least one
such call (`0x00C4F2A0`, Havok body ctor); I did **not** enumerate the class, so its size is unknown.

---

## UNPROVEN

1. **N2 defect is read from source only.** The "ghost persists / re-spawns in a world the peer has left"
   sequence is what the code says (`g_ghostHasSync` latch + no world predicate on the drive), but it has
   **not** been reproduced in-game and no live trace of `[ShipSync]` lines across a world change was
   inspected. Needs one F11-free world-change run with the X21 health line to confirm.
2. **"No ghost HUD/bar exists."** Inferred from the `WriteShipHullHPRaw` comment ("without firing events
   or republishing the HUD fraction") and from the absence of any consumer of `g_ghostSyncHP` in `src/`.
   The engine's naval UI is not in this tree, so I cannot prove the engine itself never renders a hull bar
   for a duplicated, non-local ship entity.
3. **`GcLShip+0xB4` is the max** is taken from the in-tree comments and `ops/evidence/hull-hp-found.md`
   (`fld; ret` getters at `+0xD0`/`+0xB4`). Not re-derived here — no IDA in this dispatch by instruction.
4. **Gate count of 7 is a pattern agreement, not a completeness proof.** The helper-call form
   (`Hook::CallClassMethod<...>(0xADDR, ...)`) is outside the gate; I counted one instance and did not
   enumerate the rest, so the true number of engine entry points used by the plugin is ≥ 7 and unknown.
5. **No build, test or gate run was executed** in this dispatch — `py -3.14 ops/tools/wire_model_test.py`
   and `py ref/AC4Coop/tools/spine_gate.py` were not run (spine_gate also shells out to `decomp.py check`,
   which needs the pinned binary). All numbers above come from reading the source and re-implementing the
   scan; the 560-byte figure is the test's own assertion, not a measurement made here.
