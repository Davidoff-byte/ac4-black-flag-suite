# Ship-combat co-op — engineering plan (2026-10-13)

Status: PLAN (not implemented). Companion to `COOP-ROADMAP.md` ("Ship co-op (passenger mode)") and the
Lefebvre reference now filed in `RE-NOTES.md`. Read this before spending any RE time on ships.

## 0. Goal and scope

"Ship combat in some form." Two viable forms, in increasing difficulty:

- **(A) Passenger/crew presence** — the partner visibly rides *your* ship while you both sail.
- **(B) Naval result relay** — host-authoritative ship HP / sink / fire events, so both players see the
  same naval battle (the host sails and fights; the guest's world replays the results).

Explicitly OUT of scope (stated so nobody re-litigates it): spawning a *second full ship* entity, full
cannon/physics sync, boarding sync, two-player same-ship gunnery, and naval PvP with both ships simulated.
The engine's own replication for ships ("type + seed", split mastering — see RE-NOTES.md) is not reachable
from single-player; that is the same wall that closed the ambient-NPC-sync thread.

## 1. What we already know (grounding — do not re-derive)

- **Ship handle on the player.** `Scimitar\AI\Human.h`: `m_IsOnShipEntity` (Handle, :788), `m_Vehicle`
  (Handle, :618), `m_DrivableShipWheel` (Handle, :619), `m_IsOnShip` (:787), `m_IsOnOcean` (:789), plus
  `m_HumanShipWheel` / `m_HumanSwivelGun` / `m_HumanShipCannonOfficer` etc. (action pointers :517-532).
  This is the entry point: we can resolve the player's ship entity from the Human, no new global needed.
- **Ship type map.** `FUN_01045cd0` = `ShipTypeName(type, allyFlag)` (1 Gun Boat, 2 Schooner, 3 Brig,
  4 Frigate, 6 Man Of War, 7 Jackdaw, 8-0xB Super Ship, 0xC Qar, 0xD The Revenge, 0xF-0x10 legendaries).
- **Enums already mapped.** `Enums.h`: `ShipSide`, `NavalAmmoType` (Round/Chain/Grape/Grappling/Piercing/
  NavalMortar/Smoke/Heavy/NavalMine/Blank/Harpoon/Cluster/Empty). `CollisionFilterInfo.h`: `ShipHull 0x21`,
  `ShipPart 0x22`, `ShipPartNoCharacter 0x23`, `NavalMine 0x24`.
- **Damage event classes.** `SPAWN-RETHINK.md:355-358`: `ShipInfoEvent (0xdd0)`, `ShipDamageEvent (0x160,
  0x28F1978)`, `FightDamageEvent (0x170)` — event classes, not actors.
- **Ship HP classes (named, unexplored).** `MODLOG.md:1013-1014`: `ShipHealthData`, `GcLNavalHealth`
  (vtables seen in the class map, not cracked). The NPC-health pattern is proven for `CSrvNPCHealth`
  (`instance+0x5C u16 = LIFE, +0x5E u16 = MAX`; MODLOG 972-1014) — ships MAY use the same layout (TBD).
- **Actor states (naval).** `AIActor.h`: `ShipWheel 0x111`, `CannonReload 0xC6`, `CannonMounted 0xC8`,
  `CannonPreFire 0xE2`, `Boarding 0x195`, `ShipSink 0x1D6`, `NavalRamming 0x1E4`.
- **MP-only speed events (compiled out of SP).** `S2C_ChangeEngineSpeed` / `S2C_ResetEngineSpeed`,
  registered in `FUN_004c0463` (RE-CANDIDATES.md P5).
- **The mod already sends** `isOnShip` / `isOnOcean` booleans only (phase1.cpp:798-799 / 998-999). No ship
  transform/type/HP/helm is captured. Wire is a fixed-size `#pragma pack(1)` `PlayerState` (protocol v2).
- **Crew def-swap already works.** `Jackdaw_Sailors 0xE78D9C36`, `Generic_Sailors 0x8FB6DABC` (MODLOG 2097).

## 2. The hard wall (be explicit)

We cannot spawn a second *full* ship (the peer's Jackdaw) in our world. Ships are complex vehicle entities,
not in any SP spawn path we have mapped, and the engine's "type + seed / echo" replication is gone from SP.
Therefore this plan delivers shared *results* and shared *presence*, never a shared ship simulation.
Full cannon/physics sync is out (roadmap already says so).

## 3. Phased plan

### Phase S1 — Ship link discovery (one RE probe build, ~days)
Hotkey **F10** -> `Phase1::TryShipProbe()` (same queued-request pattern as F7/F9; observation only):
- Resolve the player's ship entity from the Human (`m_IsOnShipEntity` / `m_Vehicle` handle deref, guarded).
- Log: ship entity pointer + vtable, transform (position/heading), and a ship-type field (raw +, if
  callable, `FUN_01045cd0`).
- Log candidate HP fields: scan the resolved ship entity (and the `ShipHealthData` / `GcLNavalHealth`
  vtable family) for the proven `+0x5C u16` / `+0x5E u16` LIFE/MAX pattern.
- **Oracle (numbered, no opinion):** aboard the Jackdaw, press F10 -> a valid ship entity + transform +
  an HP value is logged; then take a broadside hit and press F10 again -> the HP value DROPPED.

### Phase S2 — Ship presence sync, passenger form (CONCRETE SPEC, rewritten 2026-10-13)
Grounded in the confirmed live offsets (`SHIP-RE.md` §1-7). First cut ships with **no new wire fields**.
- **WIRE:** `isOnShip` is already in `PlayerState` (`phase1.cpp` 798-799 / 998-999) — that flag alone
  drives the passenger form. **No new wire fields for the first cut:** the ship transform is read
  **locally** on each machine, never sent. (A `ShipBlock` is deferred to a later cut if ever needed.)
- **CAPTURE:** nothing new — the peer's `isOnShip` bool already arrives on the wire.
- **APPLY (passenger form):** in `ApplyRemoteState`, when the remote state reports `isOnShip` **AND** the
  local player is also aboard (local `human->m_IsOnShip`), override the puppet's placement: instead of
  the peer's raw world position, set the puppet position = **LOCAL ship transform × deck offset** (a
  fixed offset near the helm, e.g. a few metres behind the ship's origin). Re-applied each frame while
  both are aboard. When the peer disembarks (or the local player leaves their ship), revert to the
  normal ground-follow.
- **SHIP RESOLUTION (confirmed live):** `void* ship = handleResolve(h->m_IsOnShipEntity)` — add a
  `handleResolve(const Handle&)` helper; `Handle` is a 4-byte wrapper over a `HandleContainer`.
  - Ship entity vtable fingerprint = **`0x01E4A128`**.
  - Ship transform = same layout as the player `m_GlobalMatrix`: rotation 3×3 @ `+0x10`..`+0x3C`,
    position xyz @ `+0x40`/`+0x44`/`+0x48` (w @ `+0x4C` = 1.0).
- **ORACLE (numbered):** peer aboard their ship -> the partner puppet appears **standing on the LOCAL
  player's deck**; peer disembarks -> the puppet returns to normal follow. Flag `ShipPassenger`
  (default 0 until verified). Numbered two-machine check.
- **ROLLBACK:** flag-gated (`ShipPassenger`); known-good `.asi` backup; both machines on the same build
  (protocol already v2).

### Phase S3 — Naval combat result relay, host-authoritative (~weeks, needs S1 RE)
- Host reads its ship HP and enemy ship HP (from S1), and detects fire/sink (`ShipDamageEvent`,
  `ShipSink` actor state 0x1D6).
- Relay a small host-authoritative "naval event" (enemy ship type/id + HP + sunk flag) at low rate.
  Guest applies: hide/remove the matching enemy ship when sunk (via `World::RemoveEntity` if safe) and
  reflect HP on the HUD.
- **Oracle:** host sinks an enemy ship -> the guest's world shows the same ship sinking/disappearing, and
  both report the same enemy HP before the kill. Numbered two-machine check.

## 4. Open RE questions (cheapest first)

1. Shape of `m_IsOnShipEntity` / `m_Vehicle` Handle -> the `Ship` object; is there a stable ship vtable to
   fingerprint (analogous to the entity-node vtable 0x1E4CE90)?
2. Does `ShipHealthData` / `GcLNavalHealth` use the same `+0x5C/+0x5E` u16 LIFE/MAX layout as
   `CSrvNPCHealth`?
3. Payload of `ShipDamageEvent` (0x160) / `ShipInfoEvent` (0xdd0) — enough to relay a sink/damage.
4. Can an enemy ship be cleanly hidden/removed from the guest's world without destabilising naval AI?

## 5. Effort / risk / rollback

- S1: 1 build, days; observation-only, no crash surface beyond guarded reads.
- S2: 1-2 builds, days; reuses the existing puppet + wire; only new risk is the re-parenting math.
- S3: weeks; "high risk" for sink relay (naval AI may react), "moderate" for HP relay. Every event relay
  is host-authoritative and idempotent (re-broadcast safe).
- Rollback: each phase behind its own ini flag; known-good `.asi` backups in `dist\archive\`; both
  machines must run the same build (protocol bump is part of S2).

## 6. Recorded so the decision is not re-made

Chosen: (A) passenger presence first, then (B) host-authoritative naval result relay. Rejected: second
full ship entity, full physics/cannon/boarding sync, two-player gunnery, naval PvP — all out of reach for
the reasons in section 2. This mirrors the Lefebvre model (replicate results + presence, never simulation).
