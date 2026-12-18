# Ship Sync — Final Handoff (overnight RE pass, 2026-10-14)

## Goal
Two-player co-op: each player's ship is **spawned** in the other's world and **synced**
(position/heading/HP), so both see each other's Jackdaw in the right place.

## What is DONE (proven live, in the ASI)
### 1. Render sync — the apply seam (WORKS)
- `Entity::SetGlobalMatrixInternal` = VA **`0x00528200`** (Entity vtable slot `+0x38`).
- The ship's world matrix is written every frame by the transform-propagation
  (`FUN_00637b70` → slot `+0x38`). I hooked it (`SgmDetour`/`LogSetGlobalMatrix`) and can override
  the ship's X/Y (leaving Z for waves) per frame → the ship visually holds/mirrors. Proven live (F5).
- The ship's `m_GlobalMatrix` is at `+0x10` (pos `+0x40`); local `m_Hierarchy->Matrix` is identity
  (the world matrix is set directly by the naval sim, NOT propagated from a local).

### 2. Ship state read (for the relay)
- Ship entity = `handleResolve(h->m_IsOnShipEntity)` (fallback `h->m_Data.m_Vehicle`), vtable `0x01E4A128`.
- Position/rotation = `ship->m_GlobalMatrix` (rot 3x3 `+0x10`, pos `+0x40`).
- Hull HP: not yet found. The old pointer `*(ship+0x5C)+0x84` is **not** hull HP — it regenerates +6/tick and the HUD bar does not move; see `MODLOG.md:2702` and `audit/report/AUDIT-REPORT-2026-10-29.md` §8 (X-03).

## What is BLOCKED (the spawn — mapped, not cracked)
The ship has **no single spawn function**. It is the reflection "instantiate":
```
SpawnEntityParams → CreateEntityOperation → ClassDescriptor (dynamic, crc32→ctor)
  → CreateObject() (alloc+ctor 0x503330 → EMPTY shell) → FUN_009f55c0 (deserialize the forge
  reflection blob — a bytecode interpreter) → FUN_00a0bbf0(hash) (resolve meshes by 64-bit forge hash)
```
- `ctor 0x503330` + `AddEntity` → CRASH (empty shell).
- `Entity::Duplicate()` (0x0052A980) → base Entity (vt 0x01E4CE90), loses Ship vtable → crash.
- Ship `ClassDescriptor` is dynamically registered (no static ctor refs) → no static seam.
- The ship model is a COMPOSITE: hull + 3 masts (rigging component `ship+0x78`, vt 0x01E5870C =
  3 sub-objects) + sails; each is a `Mesh` resolved through the render pool.
- **There is no standalone `ShipData`/`NavalShip` forge resource** — the ship's reflection blob is
  embedded in the scenario World/Entity files. So "spawn the other's ship" = re-drive the full
  scenario-based reflection pipeline, OR capture the already-loaded ship's blob at runtime.

### Spawn routes exhausted
1. ctor + AddEntity → crash.  2. Duplicate → base Entity → crash.  3. spawn request (0xDD0 type 0x13) → crew only.
4. reflection m_Duplicate → ClassDescriptor dynamic.  5. nested-visual @+0x1C8 → wrong offset (vt 0x50).
6. hijack NPC ship → user rejected.

## Key addresses (all VAs, image base 0x400000)
- `SetGlobalMatrixInternal` 0x00528200 (the render-sync hook, installed).
- deserialize `FUN_009f55c0`; forge resource resolver `FUN_00a0bbf0` (load by 64-bit hash); `FUN_00a0bde0`.
- `CreateObject` = ClassDescriptor::m_InplaceConstructor (alloc + ctor); ClassDescriptor::m_Duplicate @ +0x38.
- ship ctor 0x503330 / 0x6DEFA0; components: ship-ctrl 0x55DC60 (vt 0x01E4FAB0), rigging 0x6117C0 (vt 0x01E5870C), +0xF4 0x8BD6C0.

## AC4 forge format + ship class hashes (see SHIP-RE.md §C)
- Parser: `bf-coop/tools/ac4_forge.py` (version 27, works — lists entries + resources).
- Ship classes: NavalShip=0x878c54ba, ShipData=0xfc7e14d2, ShipSpawnedActor=0xcbdebb70, Mesh=0x415d9568, Entity=0x0984415e.
- Jackdaw meshes in DataPC_CaribbeanSea.forge: `SHP_BRG_Jackdaw_Cabin_*`, `GEN_Sail_02A_*`, `GEN_MT_Cannon_01A_*`, `GFX_SHP_BRG_Jackdaw_RopeSwingAttached_LOD0`.

## The two remaining paths (in order of tractability)
1. **Render sync only (shippable now):** relay ship pos/heading/HP over the wire; on the peer,
   override THEIR OWN ship's render — but that moves their ship, not a second one. So render sync
   alone can't show a *second* ship; it needs a ghost entity (spawn).
2. **Ship ghost spawn (the real fix):** capture the player's loaded ship reflection blob at runtime
   (find where the ship's serialized data lives after load), then re-run CreateObject+deserialize with it
   to build a second, render-only ship entity. This is the concrete next deep-dive.

## Recommended next step
Ship the render-sync + ship presence/HP relay (works), then pursue the ghost-spawn by capturing the
loaded ship's reflection blob (the one remaining seam).
