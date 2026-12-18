# Real Ship Sync — exhaustive research agenda (2026-10-13)

Goal: the peer's ship (Jackdaw or whatever they sail) is a **real, rendered, moving entity** in your
world at matching coordinates, so you can genuinely sail alongside it — and eventually fight it.

This is the full research surface. Items marked UNKNOWN are open; items marked SOLVED are ground truth
(do not re-derive). Each item has a METHOD and an ORACLE (how we know the answer is right).

---

## SOLVED — ground truth (from SHIP-RE.md §1–10)

- **Ship entity access**: `ship = handleResolve(h->m_IsOnShipEntity)`; ship vtable = `0x01E4A128`.
- **Ship transform (read)**: rotation 3x3 (row-major) @ `+0x10..+0x3C`; position xyz @ `+0x40/+0x44/+0x48`; w @ `+0x4C` = 1.0. Same layout as `BaseEntity::m_GlobalMatrix`.
- **Ship HP**: `*(int*)(*(void**)(ship+0x5C) + 0x84)` (raw hull points; verified down-on-hit / up-on-repair). Status component @ ship+0x5C (also +0xC0), vtable `0x01E67CD8`.
- **Ship list**: `[shipManager + 0x3E8]` array, stride `0xD0`, count `u16 @ +0x3EE`.
- **Ship manager getter**: `FUN_0105b470` = handleDeref of `[obj+0x1674]`.
- **Ship type enum**: `FUN_01045cd0` (1 Gun Boat, 2 Schooner, 3 Brig, 4 Frigate, 6 Man Of War, 7 Jackdaw, 8-0xB Super Ship, 0xC Qar, 0xD The Revenge, 0xF/0x10 legendaries).
- **Combat**: sink = `FUN_01096420` -> `FUN_011fe720` (despawn/null-handle); incapacitate = `FUN_013c1040` -> per-ship `FUN_010964f0`/`FUN_01096740`; ship damage/kill event builder = `FUN_01b86e40` (type 0x23 = "ship kill"), dispatch `FUN_018bd690`; combat telemetry = `FUN_015d5ea0` (CBPLAYERFIRED, CBHEAVYCANNONFIRED, SHIPTANKKILLED…).
- **Spawn mechanism (partial)**: spawn-request list = `DAT_02AC1FBC` (array ptr) / `DAT_02AC1FC0` (count<<16|cap). `FUN_01082810` allocs a **0xDD0-byte** request + pushes it (caller sets type @ +0xC = 0x13, "ship dude"). `FUN_013bc090` allocs a 0x40-byte "dude" request (type @ +0x30).
- **MP sync reference (partial)**: only 3 ship events exist, MP-only: `S2C_ChangeEngineSpeed` (apply `FUN_0139a238`), `S2C_ResetEngineSpeed` (`FUN_01399f74`), `S2C_SetMoveReplicationMode` (`FUN_0139a118`) — apply fns reached via `PTR_FUN_*`; memento register `FUN_00c2a66a`; event register `FUN_00c3348c`; `FUN_004bf90e` registers the move-replication mementos.
- **Ship/vehicle flags**: `CharacterController::m_IsNavalWorld`; `PhysicComponent::m_AttachToKeyframeShip`.
- **Ship-spawn class ids (crc32)**: SpawnPlayerShipParams 0xB65E7BCD, SpawnShipParams 0x8CB9375D, SpawnShipVehicleParams 0x0D530AD2, SpawnNPCParams 0x94D05600, SpawnShipInfo 0x71361869, PlayerShipSpawnEvent 0x6C09FAC3, PlayerShipRespawnRequestEvent 0xC6A53F19, PlayerShipRespawnRequestStartedEvent 0xFF170E55, ShipSpawnedActor 0xCBDEBB70. Class-id getter stubs at 0x10AC120 / 0x10AC130 / 0x1666230.
- Wire already has `isOnShip`; proto v2.

---

## A — SHIP SPAWN  (the gate; everything else depends on this)

**A1. What does the 0xDD0 "ship" request (type 0x13) actually spawn?** — UNKNOWN (ship? rowboat? crew dude?)
  - METHOD: dynamic probe — hotkey calls `FUN_01082810`, sets type 0x13, observe in-game.
  - ORACLE: a visible entity appears; classify it (full ship vs small boat vs person).

**A2. Full spawn-request "type" table (each value -> what entity).** — UNKNOWN
  - METHOD: decompile the spawn-list DRAINER (narrow the broad `DAT_02AC1FC0` xrefs by the decrement + `FUN_00ac6580` notify signature), and cross-ref the known types (0x13 ship dude; 0/4 fight/follow dudes).
  - ORACLE: type -> entity mapping documented.

**A3. The "spawn a FULL ship (Jackdaw/frigate/...)" entry point.** — UNKNOWN
  - METHOD: decompile the constructors/senders of `PlayerShipSpawnEvent` / `PlayerShipRespawnRequestEvent` / `PlayerShipRespawnRequestStartedEvent` (their class-id getters are at 0x10AC120/0x1666230; find who CALLS those getters and what they do with the result), plus the `SpawnPlayerShipParams`/`SpawnShipParams`/`SpawnShipVehicleParams` constructors + the functions that fill them.
  - ORACLE: a callable "spawn ship(type, transform)" path with concrete args.

**A4. The 0xDD0 spawn-request struct layout** (which fields = ship type, position, heading, template id, owner). — UNKNOWN
  - METHOD: decompile `FUN_01082810`'s init (`FUN_015666e0`) + caller `FUN_013bfa30` + the drainer.
  - ORACLE: field offsets documented.

**A5. Can we spawn at an ARBITRARY world position** (vs fixed spawn points)? — UNKNOWN
  - METHOD: same as A4 + live probe (spawn at player position + offset).
  - ORACLE: entity appears at the requested coordinates.

**A6. Ship model/template selection** (how to spawn a Jackdaw-looking ship, or a chosen type). — UNKNOWN
  - METHOD: trace the ship template id through the spawn path; cross-ref ShipTypeName `FUN_01045cd0`.
  - ORACLE: spawn -> correct model renders.

**A7. Is a SECOND "player ship" safe?** (single-player assumptions, save/load, naval AI, crew requirements). — UNKNOWN
  - METHOD: live probe + stress test (spawn, despawn, world transition, save/load).
  - ORACLE: no crash/softlock; behaves on reload.

**A8. ALTERNATIVE to spawning fresh: reuse an existing ship** (hijack an enemy/neutral ship from the ship list, re-position + re-skin). — UNKNOWN
  - METHOD: enumerate `[shipManager+0x3E8]`, pick a non-player ship, attempt re-position/drive.
  - ORACLE: an existing ship can be relocated and driven (fallback if A3/A5 fail).

**A9. How the engine spawns ENEMY/ambient ships** (the naval spawner), as the canonical recipe. — UNKNOWN
  - METHOD: trace the naval ambient spawn path (NavalManager; `SpawnNPCParams` with ship types).
  - ORACLE: the canonical ship-spawn call sequence.

---

## B — SHIP DRIVE (writing transform)

**B1. Can we write the ship transform directly** (pos +0x40 / rot +0x10) without physics snapping back? — UNKNOWN
  - METHOD: live probe (write transform, observe over N frames).
  - ORACLE: transform stays where written; if it snaps back -> B2.

**B2. The correct "set ship transform" API** (if direct write fails). — UNKNOWN
  - METHOD: decompile the ship physics driver (`AbstractShipPhysicDriver` / `ShipPhysicDriver`) for a SetTransform/Teleport.
  - ORACLE: a callable "move ship" function.

**B3. Which component owns ship movement** — `CharacterController::m_IsNavalWorld` vs `PhysicComponent::m_AttachToKeyframeShip` vs a dedicated driver? — UNKNOWN
  - METHOD: decompile the ship entity components (ship+0xE8 vt 0x01E4FAB0, ship+0xF4 vt 0x01E817A0).
  - ORACLE: the transform/physics owner identified.

**B4. Does a relocated ship's water/buoyancy/wake/sail animation stay correct** (not static/broken)? — UNKNOWN
  - METHOD: live probe.
  - ORACLE: relocated ship looks plausible (floats, sails billow, wake trails).

**B5. The engine's own helm->sim->transform chain** (to replicate or bypass). — UNKNOWN
  - METHOD: decompile helm path (`HumanShipWheelData`, `ActionPlayerTakeShipWheel`, `SailManager`, `ActionEngineSpeed`).
  - ORACLE: documented.

---

## C — SYNC PROTOCOL (wire + interpolation)

**C1. What to replicate** — minimum: ship transform (pos + heading) + ship type + HP. — DESIGN
  - ORACLE: two ships stay visually in sync.

**C2. The MP reference, fully decoded** — decompile the MP apply fns `FUN_0139a238`/`FUN_01399f74`/`FUN_0139a118` (via `PTR_FUN_*` in AC4BFMP) to see the EXACT field/state each writes. — UNKNOWN
  - METHOD: MP Ghidra project (AC4BFMP), decompile + follow the PTR_FUN pointers.
  - ORACLE: the engine's own ship-sync field documented.

**C3. The MP memento list** — what ship fields `FUN_00c2a66a` registered for replication (from `FUN_004bf90e`). — UNKNOWN
  - ORACLE: the replicated ship field set.

**C4. Rate + interpolation** — ship transform Hz, and lerp (like the puppet's `lerpState`). — DESIGN + MEASURE
  - ORACLE: smooth remote ship motion.

**C5. Wire struct change** — add a ShipBlock, bump proto v2 -> v3 (both machines same build). — DESIGN.

---

## D — INTERACTION / COMBAT SYNC (the full vision, after A-C)

**D1. Ship HP relay** — read local HP (SOLVED offset) -> send -> apply. — mostly SOLVED offset; DESIGN for wire.
**D2. Sink/damage event relay** — `ShipDamageEvent`/`ShipInfoEvent` payloads; `FUN_01b86e40` builder; `FUN_018bd690` dispatch. — UNKNOWN (payload layouts).
**D3. Cannon-fire detection** — hook the `CBPLAYERFIRED` telemetry (`FUN_015d5ea0`). — METHOD known, needs live verify.
**D4. Can the peer FIGHT the spawned ship?** (is a mod-spawned ship a valid target?) — UNKNOWN, live probe.

---

## E — CROSS-CUTTING

**E1.** Does a mod-spawned ship need registration in `[shipManager+0x3E8]` (vs just `World::AddEntity`)? — UNKNOWN.
**E2.** World-streaming/transition safety (despawn on unload; re-spawn on reload). — tied to A7.
**E3.** Crash surface + SEH guards (ship spawn/despawn is riskier than NPCs).

---

## DEPENDENCY ORDER
A (spawn) -> B (drive) -> C (sync) -> D (interaction); E throughout.
**A is the gate**: if we cannot spawn/represent a full ship, B-D are moot and the fallback is a
ship-presence marker (E-level). A1 and B1 are the two single highest-value dynamic probes.

## TOOLING
- Ghidra 12.1.4: `BF4SP.rep` (SP), `AC4BFMP.rep` (MP netcode), `ACC.Rogue.rep` + `acc-decomp` (same-engine structure).
- Dynamic probes (F-key hotkeys) to test spawn (A1/A5/A7) and drive (B1/B4) live.
- capstone for raw disassembly where Ghidra has function gaps.
