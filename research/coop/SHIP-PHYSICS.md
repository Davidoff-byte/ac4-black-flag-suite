# Ship Physics Clone — Route A (Havok deep-clone) — RE Journal

Goal: make the ghost-ship clone have a **real Havok rigid body** instead of a nulled one, so that
(a) `SetGlobalMatrixInternal(updatePhysics=true)` stops crashing, (b) the masts/sails skeleton follows,
and (c) the ghost has collision + wave bobbing.

Status: **IN PROGRESS** — crash + slide fully understood, clone stubbed, constructor located.
Next: cinfo layout + hkpWorld addEntity + rewrite `DuplicateShip`.

Companion: `SHIP-RE.md` (esp. §7 "render vs logic matrix", §B2 "SetGlobalMatrixInternal", §C7–C8
"ShipPhysicComponent"). Image base 0x400000; Ghidra VAs. gamedb at
`C:\Users\Administrator\bf4_re\sp_src\.gamedb\index.sqlite` (decompiled AC4BFSP.exe, 134,020 functions).

---

## 1. The crash (VERIFIED — decompiled)

`SetGlobalMatrixInternal` = `FUN_00528200` (`Entity::SetGlobalMatrixInternal`, Entity vtable slot +0x38):

```c
void FUN_00528200(matrix* m, updatePhysics) {
    FUN_0063c2d0(m, ...);              // memcpy m -> this->m_GlobalMatrix (render) at +0x10
    this->flags |= 0x20000;
    FUN_00520f80(this);                // first physics component? -> FUN_00423470 if present
    (**(this->vt + 0x80))(updatePhysics);  // entity handler slot 0x80
    if (updatePhysics) {
        for (comp in [this+0x60] list):   // physics-components cache, begin/end = FUN_005269a0/FUN_00526a60
            (**(comp->vt + 0xBC))(&this->m_GlobalMatrix);  // slot 0xBC on each physics component
    }
}
```

`updatePhysics=true` → iterates the physics-component list and calls **vtable slot 0xBC** on each. For the
ghost's `RigidBodyComponent` (ShipPhysicComponent) that slot writes the Havok body's keyframed motion state;
`m_RigidBody.m_HKRigidBody` is **null** (we null it in `DuplicateShip`), so it derefs null → 0xC0000005.

## 2. Why the skeleton slides (VERIFIED)

The ship has two transform consumers:
- **Hull** → `m_GlobalMatrix` (the render matrix; what `FUN_0063c2d0` writes).
- **Masts/sails skeleton** → the **Havok motion state** ("logic matrix" per SHIP-RE §B2: the live sim pos
  lives in `m_RigidBody.m_HKRigidBody` keyframed motion state).

With a null Havok body, the skeleton has no motion state to read, so it stays at the spawn pose while the
hull moves → "sliding". This is the same render-vs-logic split SHIP-RE §7 documented for the real ship.

## 3. The clone is stubbed (VERIFIED — read the vtable bytes)

The ship's physics body is an `hkpRigidBody`; its component clone `FUN_01c8ee10` (vtable[3]) **shallow-copies**
`m_HKRigidBody` — that's exactly why `DuplicateShip` nulls it (sharing would let the ghost stomp the source's
body, and removal would double-free).

`hkpRigidBody` vtable = **0x025DBDA4** (from live F12 probe; object +0x00). Only 8 real slots, then floats
(class defaults for the reflection system):

| slot | addr | bytes | meaning |
|------|------|-------|---------|
| 0 | 0x00C4F870 | `55 8B EC ...` | destructor (real) |
| **1** | **0x01426100** | **`C3` = `ret`** | **`clone()` — STUBBED (no-op)** |
| 2 | 0x00BA2F40 | `33 C0 C3` = `xor eax,eax;ret` | `getType()` → null |
| 3–7 | 0x00C4EB20/0x00C4EC80/0x00C4E4B0/0x00C41D10/0x00C4F5A0 | real code | other methods |

=> "call clone()" is dead. Must **construct** a fresh body.

## 4. The constructor (VERIFIED — decompiled + xref'd)

Searching `.text` for the vtable immediate (`A4 BD 5D 02`) found 3 writes, all in:
- **`FUN_00c4f2a0`** — the full constructor, takes a **`hkpRigidBodyCinfo*`** (`param_1`). Sets
  `*this = hkpRigidBody::vftable` then copies shape/mass/motionType/constraints/inertia from the cinfo.
  Calls base ctor `FUN_00c42170(param_1[1])`, then a "motion setup" `FUN_00c4e320(...)` for non-keyframed
  (keyframed = motionType 0x05 takes the `in_ECX+0x38`/`FUN_00c61d70` path).
- **`FUN_00c4e280`** — a minimal constructor (`FUN_00c422b0` base + vtable only; 1 arg).

## 5. Physics manager / add (partial — needs more RE)

- `FUN_01588540` = physics-manager getter: `return [this + 0x74]` (thiscall).
- `FUN_0044be50` = `TtAddRigidBody` (telemetry-wrapped add). NOT the core hkpWorld add — it's the
  **turbulence manager** path (see below).
- `FUN_00865400` = `"Havok requested APEX to remove a rigid body with NULL pointer"` — **turbulence
  manager** remove (`turbulencemanager.cpp`), also not the core hkpWorld.
- `FUN_00c39fb0` = complex add/commit op (locks, refcounts, broadphase-ish work).

**Still to find:** the core `hkpWorld` instance + its `addEntity` (the body must be registered to collide).

## 6. hkpRigidBody live layout (F12 probe dump — the source ship, at sea)

```
[Phys] ship=437F2100 rbComp=43A3FB80 hkBody=43775330 driveMode=1 mass=1200000.0 linDamp=0.1
[Phys] hkBody vtable=025DBDA4
+00: A4 BD 5D 02 20 02 02 00 C0 97 87 41 80 FB A3 43
+10: E0 F5 A3 43 FF FF FF FF 20 54 77 43 00 00 00 00
+20: F0 08 00 00 E9 03 00 00 01 EC 09 09 21 00 00 1C
+30: 80 69 30 37 80 3E F0 45 80 15 EE 3E 0D 02 AC 0A
+40: 00 AC 3D 37 80 63 05 46 80 C9 08 42 02 20 91 00
...
+E0: DC B3 5D 02 20 01 01 00 04 FF 00 C0 00 C0 F6 09
+F0: 80 93 67 BF F2 B8 C9 BE 20 A2 26 3E 00 00 00 00
```
- +0x00 vtable 0x025DBDA4; +0x04 refcount(0x0002)/memSize(0x0220); +0x0C = 0x43A3FB80 = **rbComp back-pointer**
  (the RigidBodyComponent — the engine stores it in the body's userData).
- driveMode=1 = `KeyFramed`; mass 1,200,000 kg.
- The hkpWorld pointer was NOT unambiguously identified in the first 0x100 bytes (candidates +0x08/+0x10/+0x18
  need a wider dump or the class-layout RE below).

## 7. Remaining work (the actual build)

1. **Reverse `hkpRigidBodyCinfo`** (the `param_1` struct `FUN_00c4f2a0` reads) — shape ptr, mass,
   motionType(0x05=keyframed), position/rotation (the `param_1+0x2b/0x2c` pointers), inertia.
2. **Locate `hkpWorld` + `addEntity`** (and/or the engine's "add body to world" wrapper that calls it).
3. **Rewrite `DuplicateShip`**: after the EntityGroup + component clones, construct a fresh `hkpRigidBody`
   from a cinfo built off the source body, add it to the world, and store it into the clone's
   `RigidBodyComponent->m_RigidBody.m_HKRigidBody` (replacing the current null+disable).

## 8. Where the code lives

- `bf-coop\ref\AC4Coop\src\phase1.cpp` — `DuplicateShip` (~L1398, nulls Havok + disables),
  `TryShipDupProbe` (~L1480, has the `[Phys]` F12 probe), the direct-drive in `OnFrame` (~L2436,
  currently `SetGlobalMatrixInternal(&m, true)`), `DespawnGhostShip` (hides via far transform).
- `bf-coop\ref\AC4Coop\src\Scimitar\Components\PhysicComponent.h` — `RigidBody`, `RigidBodyComponent`
  (m_RigidBody.m_HKRigidBody, m_DrivingMode, m_Mass).
- Tools: `C:\Users\Administrator\AppData\Local\Temp\opencode\{vt_dump,thunk,ctor,find_ctor2}.py` +
  gamedb decompile scripts; python via `uv run --with pefile`.
