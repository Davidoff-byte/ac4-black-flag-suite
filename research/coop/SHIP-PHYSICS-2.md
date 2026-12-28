## 9. Body construction — full path (append, 2026-10-16)

Constructor chain (all verified):
- `FUN_00c4f2a0` = `hkpRigidBody` ctor, `this` = the body, `param_1` = `hkpRigidBodyCinfo*`.
- `FUN_00c42170` = `hkpEntity` base ctor → writes `hkpEntity::vftable` AND **`hkpMaxSizeMotion::vftable` at `body+0xE0`**
  (the motion is EMBEDDED at +0xE0; `m_motion` at +0x18 points to the motion *state* at +0xF0).

Body allocation: `alloc(0x220)` (memSize field `+0x04`=0x0220) then `FUN_00c4f2a0(cinfo)`, then back-pointer
`body+0x0C = RigidBodyComponent` (== the probe's rbComp). Create-body wrappers:
- `FUN_004bdf10` — capsule body (calls `FUN_00c1c990` = `hkpCapsuleShape` ctor).
- `FUN_0050cbf0` — minimal keyframed body (motionType=5), cinfo from `[in_ECX+0x78]`(shape)+`[in_ECX+0xF0]`.

**The ship is a COMPOSITE of several bodies** — `FUN_004c1c80` loops `FUN_004bdf10` over a list (stride 0x60,
count `[in_ECX+0x3E]`). The hull shape is a convex/mesh built in `FUN_00519290` (large, ~250 lines), NOT the
simple capsule. So cloning the ship's physics = recreating the whole composite, not one body.

hkpRigidBody layout (from the full 0x220 F12 dump):
```
+0x00 vtable 0x025DBDA4   +0x04 refcount(0x0002)/memSize(0x0220)
+0x08 m_world (heap ptr)  +0x0C m_userData = rbComp   +0x10 ptr(near ship)
+0x14 0xFFFFFFFF (broadphase not-added)               +0x18 m_motion -> body+0xF0 (motion state)
+0xE0 hkpMaxSizeMotion::vftable (embedded motion)     +0xF0 motion state (rotation quat +0xF0, pos +0x120)
```
RigidBody struct (engine wrapper, probe "@ 4404C6E0"): `m_Shape`(Reference) at +0x38 = 0x4D186774,
`m_HKRigidBody` at +0x6C = the body ptr. So the shape to SHARE in the cinfo is `rbComp->m_RigidBody.m_Shape`.

## 10. Remaining
1. Full `hkpRigidBodyCinfo` layout (read off `FUN_0051e0d0`'s defaults + `FUN_00c4f2a0`'s reads) so we can build one.
2. The hull's real shape (convex mesh) + which body in the composite the skeleton reads (likely the main hull body).
3. `hkpWorld` add (the body must register to collide; broadphase handle +0x14 = 0xFFFFFFFF = not added yet).
4. Rewrite `DuplicateShip` to build the composite bodies + share shapes + add to world, replacing the null+disable.
