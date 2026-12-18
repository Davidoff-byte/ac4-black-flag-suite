# 17 -- Physics/Collision

> Owner agent: `.opencode/agents/ac4bf-physics-collision.md`
> Registry: `bf-coop/logs/ai/vt_class_map.txt` -- 9 distinct class names, 9 resolved vtables, 0 unresolved (`name=?`)
> **STATUS: done 2026-10-27**


## What this subsystem actually does
The bucket is a thin game-side wrapper over **Havok 2011_3_1 "Tango"** (hkp), not a physics engine of its
own: the strings `World\\hkpWorld.cpp`, `Collide\\StaticCompound\\hkpStaticCompoundShape.cpp` and
`Product:hkp Key Code ... No simulation possible.` are in the image (FUN_00c3f950, FUN_00c8fac0, FUN_01e27490),
and the workspace's world object at +0x88 is a 0xe0-byte Havok world wrapper (vtable 0x01E58508); entity
membership is a hash set keyed on the entity pointer (receiver+0x98 array, 16-bit index at +0x9e, claim 023).

There are three layers:
1. **Data/property objects** -- `RigidBody` (8 slots), `PhysicStats` (8 slots),
   `CollisionRatioModifier` (21 slots), `FreeRoamingCollisionModifier` (21 slots), `CSCollision` (2 slots).
   Four of them are serialisation-shaped (dtor / Read / Clone triple, with no transform or tick work of their
   own) -- authored data consumed by the serialisation path; `CSCollision` is only a dtor plus a no-op slot.
   Layouts: `RigidBody` = a 4x4 transform + a reference-counted shape handle + three floats defaulting to
   10.0, 0.1, 0.1 (their meaning is UNVERIFIED); `PhysicStats` = counter pairs plus a variable-length element
   array; both modifiers = a handful of flags plus three 12-byte nested parameter records.
2. **Components** -- `RigidBodyComponent` (89 slots) and `PhysicComponent` (82 slots). Both derive from the same
   serialised entity-component base: slots 1 (0x009F0AB0 deleting-dtor), 6 (FUN_006c7780), 13 (0x017591A0),
   14 (FUN_007436c0), 15 (0x004092c0), 17 (0x00AEC440), 22 and 24..34 (0x01426100) and 43/71/72 (0x0169EB60)
   hold identical addresses in both tables. Both keep their owning object at +0x08 and are reached through a
   **type-keyed component registry**
   (`GetType()` returns a class descriptor; the destruction manager looks components back up with
   `FUN_00528140(GetType())`, claim 010). `RigidBodyComponent` *contains* a whole `RigidBody` at +0xa0
   (claim 025) plus a 0x30-byte callback adapter at +0x118 whose +0x20 points back at the component.
   `PhysicComponent` instead owns a lazily created 0x80-byte body proxy at +0x24 and pushes the owner's
   world matrix into it (claim 030).
3. **Simulation context** -- `PhysicWorkspace` (8 slots) is the `TtWorkspace`: the per-owner Havok world
   holder. It is created **lazily by each owner** and stored in that owner's member (global manager +0x2c,
   actor +0x10c, or the workspace being a base sub-object of the class at vtable 0x02729308), one world per
   workspace, chainable through +0xa4 (claim 021/020). It exposes add/remove/has-entity (claim 023) and the
   query API `TtWorkspace linearCastFunc` / `TtWorkspace ShapeShapeRayCast` (claim 024), which dispatches
   through a per-shape-type-pair callback table.

No slot of the 9 classes that was read performs a world step: the only per-frame entry points found are singletons
that *create/refresh* a workspace (FUN_00636360 -> FUN_0060bad0) or *tear it down* (FUN_00634ed0 -> FUN_00609be0,
which removeRefs every world in the +0xa4 chain). Who calls `hkpWorld::stepSimulation` per frame is still
open (see Open questions).

## Seed questions -- answers

**1. PhysicWorkspace ownership/step model.** Ownership is per-owner and lazy, not a global singleton:
`FUN_006161e0` (ctor, part_00024.c:5454-5578) is called from at least 7 sites; the verified owners store the
pointer in a member (`DAT_02abe4d0+0x2c` in FUN_00648020, `this+0x10c` in FUN_014d14c0, `this+0xa4` in the
unreferenced FUN_006163c0) or construct it as a base sub-object (FUN_01c4b490, vtable 0x02729308). Allocation
is always 0xb0 bytes / 0x10 align. A workspace owns exactly one 0xe0-byte world object at +0x88 (vtable
0x01E58508) and can chain further workspaces at +0xa4; the teardown walk FUN_00609be0 iterates that chain and
removeRefs every world. The workspace's live simulation context pointer is +0x8c (set by FUN_0060bad0 from
`*(owner+0x7f4)`). Per-frame callbacks registered by the manager FUN_00648020 are FUN_00636360
(refresh: FUN_0060bad0) and FUN_00634ed0 (teardown if +0x8c is non-null). The world's own `+0xd0` slot holds a
listener proxy embedded in the workspace at +0x90 (vtable 0x01E58660), whose slots 0/1 add/remove entities.

**2. How a RigidBody/PhysicComponent attaches to a Ship or CharacterController.** Not by type: both components
carry the owning object at **+0x08** and read the owner's world matrix through it
(`o = *(this+8); if (*(o+8) == 0) matrix = o+0x10; else matrix = FUN_006bc3a0()`,
FUN_0074daa0 part_00039.c:2086-2146; the same access
appears in RigidBodyComponent slot 47 FUN_0073f150 part_00038.c:7696-7919). Component lookup is by class
descriptor (`GetType` = FUN_007357e0 returning PTR_PTR_027a43f0) through the registry helper FUN_00528140, the
same mechanism the destruction manager uses (claim 010). `RigidBodyComponent` embeds its RigidBody at +0xa0 and
forwards lifecycle to it (slot 7 FUN_00735820 calls `(*(this+0xa0))->vtable[7]`; the dtor FUN_00738a70 destroys
it at the same offset).

**3. Collision materials and queries.** Materials/shapes are serialised by 32-bit type hash: `RigidBody` reads
its +0x50 shape reference with tag `0x5a5d1303` (claim 014), `RigidBodyComponent` reads +0x128 with
PTR_PTR_027a4398 and its embedded RigidBody with PTR_PTR_027a439c (claim 026), `FreeRoamingCollisionModifier`
stamps `0xA0584203` at +0x100. Queries: `TtWorkspace::linearCastFunc` FUN_006133b0 builds the swept AABB
(minps/maxps of the two corner offsets), iterates the entity array at workspace+0x98 (count = u16 at +0x9e),
and for each candidate picks a callback from a **2-D shape-type-pair table** at
`ctx = **(void***)(workspace+0x8c) ; table = *(void**)(ctx+0x78) ; classIndex = *(u8*)(table + 0x1a0 + row*0x23 + col) ; cb = table[classIndex*5 + 0x2d0]`
(part_00024.c:3210-3426, the row/col bytes come from the two shapes' first type bytes); `ShapeShapeRayCast`
FUN_006130b0 is the sibling entry point with its own assert string.

## Scope
Role per `bf-coop/CODE-MAP.md`: RigidBody, RigidBodyComponent, PhysicComponent, PhysicWorkspace

### Seed questions
1. What is the PhysicWorkspace ownership/step model (who advances simulation)?
2. How does a RigidBody/PhysicComponent attach to a Ship or CharacterController?
3. How do collision materials and queries resolve (CollisionMaterial, raycast API)?

## Class inventory (9 classes)
Full list: `../data/physics-collision.classes.txt` | Vtables: `../data/physics-collision.vtables.tsv`

| class | vtable | class id | slots dumped | slots read | status |
|---|---|---|--:|--:|---|
| `CSCollision` | `0x026D69A8` | 493B46FA | 2 | 2 | done |
| `CollisionRatioModifier` | `0x01E47FA0` | 93618328 | 21 | 8 | done |
| `DestructionRigidBodyComponent` | `0x01E56CE0` | D730F3E0 | 90 | 12 | done |
| `FreeRoamingCollisionModifier` | `0x01E5C1E8` | 8D313D22 | 21 | 8 | done |
| `PhysicComponent` | `0x01E69390` | B4347336 | 82 | 14 | done |
| `PhysicStats` | `0x01E45780` | 6F3C00C0 | 8 | 5 | done |
| `PhysicWorkspace` | `0x01E58730` | 705ED278 | 8 | 6 | done |
| `RigidBody` | `0x01E546E8` | 228F402A | 8 | 7 | done |
| `RigidBodyComponent` | `0x01E68760` | C177D702 | 89 | 9 | done |

## Findings -- claim table
Every row needs an anchor. Grades: `VERIFIED-DECOMP` / `VERIFIED-PROBE` / `UNVERIFIED`.

| id | claim | evidence | grade |
|----|-------|----------|-------|
| PHYSICS_COLLISION-011 | DestructionRigidBodyComponent slot 19 (FUN_005f3910) copies a 2-float vector from the object at (this+0x190)->0x3c->0x08->0x5c +0x888 into this+0x170..+0x17c and caches its address at this+0x18c, gated on (that object)->0x50 > 0.0. | FUN_005f3910 part_00022.c:11058-11090 | VERIFIED-DECOMP |
| PHYSICS_COLLISION-010 | DestructionRigidBodyComponent is created only from the manager update FUN_004c58b0 -> FUN_004c2d10, which stores the creator pointer in this+0x190 and later refinds the component with FUN_00528140(GetType()). | FUN_004c2d10 part_00008.c:26017-26082; gamedb callers FUN_004c2d10 = FUN_004c58b0 | VERIFIED-DECOMP |
| PHYSICS_COLLISION-009 | DestructionRigidBodyComponent::Read (FUN_005f1580) deserialises u8->+0x16c, u8->+0x16d, u32->+0x168 after base Read FUN_00738900; Clone (FUN_005f1620) copies +0x160,+0x164,+0x168,+0x16c,+0x16d. | FUN_005f1580 part_00022.c:9075-9091; FUN_005f1620 part_00022.c:9122-9136 | VERIFIED-DECOMP |
| PHYSICS_COLLISION-008 | DestructionRigidBodyComponent's vtable 0x01E56CE0 holds 90 slots; its object size is 0x1a0 bytes and its ctor FUN_005efd40 defaults this+0x168 to 10. | FUN_005efd40 part_00022.c:7531-7556; FUN_004c2d10 allocates 0x1a0 (part_00008.c:26026-26028); vt.py 0x01E56E48 boundary probe | VERIFIED-DECOMP |
| PHYSICS_COLLISION-007 | CollisionRatioModifier::Clone (FUN_004d21e0) allocates through class-registry pointer PTR_PTR_027569a0, base-copies via FUN_00a1cd90, then copies +0x18/+0x1c/+0x20. | FUN_004d21e0 part_00009.c:1670-1682 | VERIFIED-DECOMP |
| PHYSICS_COLLISION-006 | CollisionRatioModifier::Read (FUN_004d2130) deserialises three fields -- u32 to +0x18, u32 to +0x1c, u8 to +0x20 -- from a length-checked stream (cursor +0x14, end +0x18, 9-byte minimum). | FUN_004d2130 part_00009.c:1619-1635 | VERIFIED-DECOMP |
| PHYSICS_COLLISION-005 | CollisionRatioModifier is constructed by FUN_004d2180, which calls base ctor FUN_005921e0 and zero-initialises this+0x18, this+0x1c and the byte at this+0x20. | FUN_004d2180 part_00009.c:1640-1651 | VERIFIED-DECOMP |
| PHYSICS_COLLISION-004 | CollisionRatioModifier's real vtable is 0x01E47FA0 and holds 21 slots; the 14 slots vt.py reports after it belong to a separate vtable that begins at 0x01E47FF4. | vt.py --class CollisionRatioModifier; vt.py 0x01E47FF4 (slot0=0x004D2470, 14 slots) | VERIFIED-DECOMP |
| PHYSICS_COLLISION-003 | CSCollision destructor frees a member when the short at this+0xA is non-zero and re-initialises five 12-byte embedded sub-objects whose vptrs sit at this+0x68,0x74,0x80,0x8C,0x98. | FUN_0159bec0 part_00179.c:7778-7787 | VERIFIED-DECOMP |
| PHYSICS_COLLISION-002 | CSCollision is constructed by FUN_015aea70, which writes the vtable, calls base ctor FUN_00608d60, then FUN_015e31e0 and FUN_015a7e30; it has no direct caller, so instantiation goes through a factory/keyed by class id. | FUN_015aea70 part_00180.c:2258-2268; gamedb callers FUN_015aea70 = none | VERIFIED-DECOMP |
| PHYSICS_COLLISION-001 | CSCollision primary vtable is 0x026D69A8 with 2 slots: a destructor FUN_0159bec0 and a no-op FUN_01243A70. | vt.py 0x026D69A8; FUN_0159bec0 part_00179.c:7775-7794; FUN_01243A70 part_00140.c:6861-6865 | VERIFIED-DECOMP |
| PHYSICS_COLLISION-012 | RigidBody's vtable 0x01E546E8 holds 8 slots, not 30: 0x01E54708 is the head of a different vtable because FUN_005bd4a0 writes &PTR_FUN_01e54708 (then &PTR_FUN_01e5420c) as its own vptr, and the walk stops on the float constant 0x3F866666 at 0x01E54760. | FUN_005bd4a0 part_00020.c:8726-8746; FUN_005ba8e0 also refs 0x01e54708; vt.py 0x01E546E8 | VERIFIED-DECOMP |
| PHYSICS_COLLISION-013 | RigidBody ctor FUN_005b6fe0 installs 0x01E546E8, sets a 4x4 identity matrix at +0x10..+0x4f, the refcounted sentinel &DAT_04dd5f8c at +0x50, floats 10.0 at +0x54, 0.1 at +0x58 and +0x5c, int 2 at +0x60, byte 3 at +0x70 and nulls at +0x74/+0x78. | FUN_005b6fe0 part_00020.c:4482-4599 | VERIFIED-DECOMP |
| PHYSICS_COLLISION-014 | RigidBody::Read FUN_005bb340 deserialises its +0x50 member as a 32-bit-type-hash object with tag 0x5a5d1303, then 4 dwords into +0x54/+0x58/+0x5c/+0x60, 2 separate bit-writes into +0x70, then calls FUN_004090d0 on the matrix at +0x10; it requires 0x52 bytes. | FUN_005bb340 part_00020.c:6788-6824 | VERIFIED-DECOMP |
| PHYSICS_COLLISION-015 | RigidBody copy-ctor FUN_006dfc80 copies the matrix +0x10..+0x4c, the +0x50 handle with an atomic increment at handle+8, +0x54..+0x60, an 8-byte block at +0x64, +0x6c, the byte at +0x70 and the two pointers +0x74/+0x78. | FUN_006dfc80 part_00034.c:60-116 | VERIFIED-DECOMP |
| PHYSICS_COLLISION-016 | PhysicStats' vtable 0x01E45780 holds 8 slots (0x01E457A0 is a separate vtable installed by FUN_0048f3c0/FUN_0048f2d0); its ctor FUN_00490c90 zeroes +0x04/+0x08/+0x14/+0x5c, inits the array at +0x0c via FUN_00a062a0 and registers itself with FUN_008fc620(self, FUN_01426100, 0, 0). | FUN_00490c90 part_00006.c:11858-11873; FUN_0048f3c0 part_00006.c:10816-10834 | VERIFIED-DECOMP |
| PHYSICS_COLLISION-017 | PhysicStats::Read FUN_0048b850 reads u32 into +0x04, u32 into +0x08, then a dynamic array (registry PTR_PTR_02750c5c, 4-byte elements, 16-bit count at +0x12) via FUN_0040e330/FUN_009f09f0, then u32 into +0x14. | FUN_0048b850 part_00006.c:7759-7779 | VERIFIED-DECOMP |
| PHYSICS_COLLISION-018 | PhysicStats::Clone FUN_00488530 allocates through PTR_PTR_02750c68, copies +0x04 and +0x08, reallocates the element array from the u16 count at +0x12 and copies every element, then copies +0x14. | FUN_00488530 part_00006.c:4968-4995 | VERIFIED-DECOMP |
| PHYSICS_COLLISION-019 | PhysicWorkspace ctor FUN_006161e0 installs 0x01E58730, zeroes +0x10..+0x5c and +0x88..+0xa8, puts the embedded listener proxy {vptr 0x01E58660, self} at +0x90/+0x94, allocates a 0xe0-byte world object at +0x88 with vtable 0x01E58508 and stores &this->+0x90 into world+0xd0. | FUN_006161e0 part_00024.c:5454-5578 | VERIFIED-DECOMP |
| PHYSICS_COLLISION-020 | PhysicWorkspace's live-context pointer at +0x8c is written by FUN_0060bad0 as *(owner+0x7f4); the same function sums the two 4-float corner vectors (+0x10,+0x30) and (+0x20,+0x30), calls FUN_00c4d550 with them, and recurses into the chained workspace at +0xa4. | FUN_0060bad0 part_00023.c:13492-13523; caller FUN_014d14c0 part_00170.c:19596-19613 | VERIFIED-DECOMP |
| PHYSICS_COLLISION-021 | PhysicWorkspace is instantiated lazily per owner and stored in that owner's member: FUN_00648020 -> global DAT_02abe4d0+0x2c (then registers FUN_00636360 and FUN_00634ed0 via FUN_0054d6f0 + FUN_01b1d740), FUN_014d14c0 -> this+0x10c, FUN_01c4b490 -> constructed in place (workspace is the base of the class with vtable 0x02729308), FUN_006163c0 -> this+0xa4 (dead: address occurs nowhere in the PE). | FUN_00648020 part_00026.c:12531-12584; FUN_014d14c0 part_00170.c:19583-19614; FUN_01c4b490 part_00251.c:9752-9786; FUN_006163c0 part_00024.c:5596-5646 | VERIFIED-DECOMP |
| PHYSICS_COLLISION-022 | PhysicWorkspace::Clone FUN_0060b980 allocates through PTR_PTR_0277c6dc and copies +0x10..+0x5c as five 16-byte blocks plus the +0x60 member via FUN_00a275a0. | FUN_0060b980 part_00023.c:13382-13432 | VERIFIED-DECOMP |
| PHYSICS_COLLISION-023 | The workspace's listener slots 0/1 (FUN_006161c0/FUN_006161d0) are 8-byte thunks (mov ecx,[ecx+4]; jmp) into FUN_00612a00/FUN_00612ab0, which insert/remove an entity in a hash set at receiver+0x98 with the 16-bit bucket index at +0x9e; the ctor initialises the listener's +4 to the workspace base, and the world table's slots 8/10 (FUN_0061a5c0/FUN_0061a600) call the same two routines with the world as receiver. FUN_00612b30 is the membership test (returns 1 when the key is in the set, else 0). | FUN_006161c0 part_00024.c:5434-5439 (bytes 55 8b ec 8b 49 04 5d e9); FUN_00612a00 part_00024.c:2673-2702; FUN_00612ab0 part_00024.c:2705-2726; FUN_00612b30 part_00024.c:2731-2753; FUN_0061a5c0 part_00024.c:8338-8352 | VERIFIED-DECOMP |
| PHYSICS_COLLISION-024 | TtWorkspace::linearCastFunc FUN_006133b0 (assert string) sweeps an AABB with minps/maxps over two corner offsets, iterates the array at workspace+0x98 (u16 count at +0x9e), and per candidate resolves a class index from a byte table at (*(*(workspace+0x8c))+0x78) + 0x1a0 + row*0x23 + col, then takes the callback from that table's 5-dword records at +0x2d0; TtWorkspace::ShapeShapeRayCast FUN_006130b0 is the sibling entry point. | FUN_006133b0 part_00024.c:3210-3426; FUN_006130b0 part_00024.c:3046-3430 | VERIFIED-DECOMP |
| PHYSICS_COLLISION-025 | RigidBodyComponent's vtable 0x01E68760 holds 89 slots (slot 89 is a zero pad, 0x01E688C8 is a separate vtable installed by FUN_007392a0/FUN_00735d50); its ctor FUN_0073eef0 sets an identity matrix at +0x40, two vec4 of 1.0 at +0x80/+0x90, constructs an embedded RigidBody at +0xa0 (disasm lea ecx,[esi+0xa0] at 0x73ef99, call 0x73efaa), allocates a 0x30-byte adapter at +0x118 with +0x20=self, and defaults 8.0f at +0x120, 5.0f at +0x124, 0xffffffff at +0x150, 0x100 at +0x154. | FUN_0073eef0 part_00038.c:7518-7689; PE bytes 0x73ef99-0x73efaf; FUN_007392a0 refs 0x01e688c8 | VERIFIED-DECOMP |
| PHYSICS_COLLISION-026 | RigidBodyComponent::Read FUN_00738900 calls base FUN_005305a0, deserialises +0x128 with registry PTR_PTR_027a4398 and the embedded RigidBody at +0xa0 with PTR_PTR_027a439c, then reads byte +0x129, bits 0/2/3/4 of byte +0x12a, the matrix +0x40, u32 +0x120, u32 +0x124, two 16-byte vectors +0x80/+0x90 and byte +0x12b (0x6e-byte minimum). | FUN_00738900 part_00038.c:1551-1608 | VERIFIED-DECOMP |
| PHYSICS_COLLISION-027 | RigidBodyComponent keeps its owning object at +0x08: slot 47 FUN_0073f150 dereferences (this+8)->+8 for the world matrix, and slot 7 FUN_00735820 calls vtable slot 7 of the embedded RigidBody at +0xa0 then base FUN_00533120. | FUN_0073f150 part_00038.c:7696-7770; FUN_00735820 part_00037.c:15720-15728 | VERIFIED-DECOMP |
| PHYSICS_COLLISION-028 | RigidBodyComponent's GetType slot 5 FUN_007357e0 returns the class descriptor PTR_PTR_027a43f0. | FUN_007357e0 part_00037.c:15696-15700 | VERIFIED-DECOMP |
| PHYSICS_COLLISION-029 | PhysicComponent's vtable 0x01E69390 holds 82 slots; 0x01E694D8 is a separate vtable installed by FUN_0074f9e0/FUN_007504f0. Its ctor FUN_0074f700 calls base FUN_00717cd0, sets +0x0c=1, +0x10=0, byte +0x14=0, byte +0x15=1, zeroes +0x18..+0x28 and puts the refcounted sentinel &DAT_04dd5f8c at +0x2c. | FUN_0074f700 part_00039.c:3531-3550; FUN_0074f9e0 and FUN_007504f0 ref 0x01e694d8 | VERIFIED-DECOMP |
| PHYSICS_COLLISION-030 | PhysicComponent slot 75 FUN_0074daa0 lazily allocates a 0x80-byte body at +0x24 via FUN_0074b300, resolves the owner transform from (this+8) (inline at owner+0x10 when owner->+8==0, otherwise FUN_006bc3a0) and copies 16 floats into body+0x30..+0x6c, then calls FUN_00743630 and FUN_00ac6580. | FUN_0074daa0 part_00039.c:2086-2146 | VERIFIED-DECOMP |
| PHYSICS_COLLISION-031 | PhysicComponent slot 37 FUN_00750440 releases the +0x24 body (FUN_0074b060 + smart-pointer free) and calls base FUN_00717e10; its dtor FUN_00750380 does the same and frees the array at +0x18 of 0x40-byte elements (count = u16 at +0x1e) gated on bits 14 and 15 of the dword at +0x1c. | FUN_00750440 part_00039.c:4259-4277; FUN_00750380 part_00039.c:4220-4254 | VERIFIED-DECOMP |
| PHYSICS_COLLISION-032 | PhysicComponent::Read FUN_0074d9f0 calls base FUN_00717c70, reads a 1-byte id through FUN_0074b100, then u32 into +0x0c and u32 into +0x10; Clone FUN_0074da50 re-applies the id from (*(this+0x1c) & 0x3fff) and copies +0x0c/+0x10/+0x14/+0x15. | FUN_0074d9f0 part_00039.c:2046-2064; FUN_0074da50 part_00039.c:2069-2081 | VERIFIED-DECOMP |
| PHYSICS_COLLISION-033 | FreeRoamingCollisionModifier's vtable 0x01E5C1E8 holds 21 slots (slot 21 at 0x01E5C23C is the non-code dword 0x61); its ctor FUN_00650370 calls base FUN_005921e0, zeroes +0x18/+0x1c, builds three 0x20-byte modifier sub-objects at +0x160/+0x180/+0x1a0 with vtable 0x01E3FDB8 and default float 1e-5 (0x3727c5ac), and sets +0x1c0 = this+0x18. | FUN_00650370 part_00027.c:5123-5164; vt.py 0x01E5C1E8 | VERIFIED-DECOMP |
| PHYSICS_COLLISION-034 | FreeRoamingCollisionModifier::Read FUN_0064c6d0 calls base FUN_00a1d950, reads bytes +0x11c and +0x11d, u32 +0x18, u32 +0x1c, three 12-byte sub-objects at +0x20/+0x2c/+0x38 (registries PTR_PTR_02785bd0/d4/d8) and byte +0x11e, with a 10-byte minimum. | FUN_0064c6d0 part_00027.c:1656-1682 | VERIFIED-DECOMP |
| PHYSICS_COLLISION-035 | FreeRoamingCollisionModifier::Clone FUN_0064c790 allocates through PTR_PTR_02785a7c, base-copies with FUN_00a1cd90, then copies +0x11c, +0x11d, +0x18, +0x1c, the three 12-byte sub-objects via FUN_00a27530 and +0x11e. | FUN_0064c790 part_00027.c:1687-1704 | VERIFIED-DECOMP |
| PHYSICS_COLLISION-036 | FreeRoamingCollisionModifier slot 17 FUN_0064c880 binds each modifier sub-object to its serialised parameter record (+0x190=this+0x2c, +0x1b0=this+0x20, +0x170=this+0x38), queries each sub-object's vtable slots +0x10/+0x14 (two values, meaning UNVERIFIED), and writes 0xA0584203 at +0x100, 4 at +0x104, 2 at +0x108, byte 1 at +0x10c and byte 1 at +0x1d0. | FUN_0064c880 part_00027.c:1731-1770 | VERIFIED-DECOMP |

## Data layouts (evidence only)
Citation convention for this table: the site column names the function and its corpus line range
(function-level evidence); it does not claim a specific instruction line inside it.

| type | offset | field | size | write site | read site | grade |
|---|---|--:|---|---|---|---|
| RigidBody | +0x10 | 4x4 float transform (identity in ctor) | 0x40 | FUN_005b6fe0 part_00020.c:4482-4599 | FUN_005c3d70 part_00020.c:13884-13938 (copy); FUN_005bb340 part_00020.c:6788-6824 | VERIFIED-DECOMP |
| RigidBody | +0x50 | reference-counted shape/handle (atomic refcount at handle+8) | 4 | FUN_005bb340 part_00020.c:6788-6824 (typed read, tag 0x5a5d1303) | FUN_005b72e0 part_00020.c:4688-4707 (release) | VERIFIED-DECOMP |
| RigidBody | +0x54 | float, ctor default 10.0 | 4 | FUN_005b6fe0 part_00020.c:4482-4599 | FUN_005bb340 part_00020.c:6788-6824 | VERIFIED-DECOMP |
| RigidBody | +0x58 | float, ctor default 0.1 | 4 | FUN_005b6fe0 part_00020.c:4482-4599 | FUN_005bb340 part_00020.c:6788-6824 | VERIFIED-DECOMP |
| RigidBody | +0x5c | float, ctor default 0.1 | 4 | FUN_005b6fe0 part_00020.c:4482-4599 | FUN_005bb340 part_00020.c:6788-6824 | VERIFIED-DECOMP |
| RigidBody | +0x60 | u32, ctor default 2 | 4 | FUN_005b6fe0 part_00020.c:4482-4599 | FUN_005bb340 part_00020.c:6788-6824 | VERIFIED-DECOMP |
| RigidBody | +0x64 | nested serialised member (registry PTR_PTR_02773350) | 8 | FUN_006dfc80 part_00034.c:60-116 | FUN_005bb340 part_00020.c:6788-6824 | VERIFIED-DECOMP |
| RigidBody | +0x6c | u32 | 4 | FUN_006dfc80 part_00034.c:60-116 | FUN_005c3d70 part_00020.c:13884-13938 | VERIFIED-DECOMP |
| RigidBody | +0x70 | bit flags byte (bits 0 and 1 written separately by Read) | 1 | FUN_005b6fe0 part_00020.c:4482-4599 (default 3); FUN_005bb340 part_00020.c:6788-6824 | FUN_005c3d70 part_00020.c:13884-13938 | VERIFIED-DECOMP |
| RigidBody | +0x74 | pointer, released with FUN_00ba31a0 | 4 | FUN_006dfc80 part_00034.c:60-116 | FUN_005bb420 part_00020.c:6839-6870 | VERIFIED-DECOMP |
| RigidBody | +0x78 | pointer, released through DAT_02ac40f0 vtable +0x14 | 4 | FUN_006dfc80 part_00034.c:60-116 | FUN_005bb420 part_00020.c:6839-6870 | VERIFIED-DECOMP |
| PhysicStats | +0x04 | u32 counter | 4 | FUN_00490c90 part_00006.c:11858-11873 | FUN_0048b850 part_00006.c:7759-7779 | VERIFIED-DECOMP |
| PhysicStats | +0x08 | u32 counter | 4 | FUN_00490c90 part_00006.c:11858-11873 | FUN_0048b850 part_00006.c:7759-7779 | VERIFIED-DECOMP |
| PhysicStats | +0x0c | dynamic array of 4-byte elements (registry PTR_PTR_02750c5c) | 4 | FUN_0048b850 part_00006.c:7759-7779 | FUN_00488530 part_00006.c:4968-4995 | VERIFIED-DECOMP |
| PhysicStats | +0x12 | u16 element count | 2 | FUN_0048b850 part_00006.c:7759-7779 | FUN_00488530 part_00006.c:4968-4995 | VERIFIED-DECOMP |
| PhysicStats | +0x14 | u32 | 4 | FUN_00490c90 part_00006.c:11858-11873 | FUN_0048b850 part_00006.c:7759-7779 | VERIFIED-DECOMP |
| PhysicStats | +0x5c | u32 cleared by ctor | 4 | FUN_00490c90 part_00006.c:11858-11873 | (none observed) | VERIFIED-DECOMP |
| PhysicWorkspace | +0x10 | vec4 float block A (corner offset) | 0x10 | FUN_006161e0 part_00024.c:5454-5578; FUN_00648020 part_00026.c:12531-12584 | FUN_0060bad0 part_00023.c:13492-13523 | VERIFIED-DECOMP |
| PhysicWorkspace | +0x20 | vec4 float block B (corner offset) | 0x10 | FUN_006161e0 part_00024.c:5454-5578; FUN_00648020 part_00026.c:12531-12584 | FUN_0060bad0 part_00023.c:13492-13523 | VERIFIED-DECOMP |
| PhysicWorkspace | +0x30 | vec4 float translation added to both blocks | 0x10 | FUN_006161e0 part_00024.c:5454-5578; FUN_006163c0 part_00024.c:5596-5646 | FUN_0060bad0 part_00023.c:13492-13523 | VERIFIED-DECOMP |
| PhysicWorkspace | +0x40 | vec4 float block D | 0x10 | FUN_006161e0 part_00024.c:5454-5578 | FUN_0060b980 part_00023.c:13382-13432 (copy) | VERIFIED-DECOMP |
| PhysicWorkspace | +0x50 | vec4 float block E | 0x10 | FUN_006161e0 part_00024.c:5454-5578 | FUN_0060b980 part_00023.c:13382-13432 (copy) | VERIFIED-DECOMP |
| PhysicWorkspace | +0x88 | Havok world object (0xe0 bytes, vtable 0x01E58508) | 4 | FUN_006161e0 part_00024.c:5454-5578 | FUN_00609be0 part_00023.c:11371-11390 | VERIFIED-DECOMP |
| PhysicWorkspace | +0x8c | live physics-context pointer (gate for teardown AND raycast root) | 4 | FUN_0060bad0 part_00023.c:13492-13523 | FUN_006133b0 part_00024.c:3210-3426; FUN_00634ed0 part_00025.c:13620-13631 | VERIFIED-DECOMP |
| PhysicWorkspace | +0x90 | embedded entity-listener proxy {vptr 0x01E58660, world-or-self at +4} | 8 | FUN_006161e0 part_00024.c:5454-5578 | FUN_006161c0/006161d0 part_00024.c:5434-5449 (thunks load [ecx+4]) | VERIFIED-DECOMP |
| PhysicWorkspace | +0x98 | entity/collision-object array pointer | 4 | not seen (ctor only sizes it) | FUN_006133b0 part_00024.c:3210-3426 | VERIFIED-DECOMP |
| PhysicWorkspace | +0x9c | packed dword: 14-bit capacity + flags | 4 | FUN_006161e0 part_00024.c:5454-5578 | FUN_006133b0 part_00024.c:3210-3426 (via +0x9e) | VERIFIED-DECOMP |
| PhysicWorkspace | +0x9e | u16 element count (upper half of +0x9c) | 2 | not seen | FUN_006133b0 part_00024.c:3210-3426; FUN_00612a00 part_00024.c:2673-2702 | VERIFIED-DECOMP |
| PhysicWorkspace | +0xa4 | chained/child workspace | 4 | FUN_006161e0 part_00024.c:5454-5578 (zero) | FUN_00609be0 part_00023.c:11371-11390; FUN_006133b0 part_00024.c:3210-3426 | VERIFIED-DECOMP |
| RigidBodyComponent | +0x08 | object pointer dereferenced for the world matrix | 4 | not seen (set by the attaching code) | FUN_0073f150 part_00038.c:7696-7919 | VERIFIED-DECOMP |
| RigidBodyComponent | +0x40 | 4x4 float transform (identity in ctor) | 0x40 | FUN_0073eef0 part_00038.c:7518-7689 | FUN_00738900 part_00038.c:1551-1608; FUN_0073f150 part_00038.c:7696-7919 | VERIFIED-DECOMP |
| RigidBodyComponent | +0x80 | vec4 floats (ctor 1,1,1,1) | 0x10 | FUN_0073eef0 part_00038.c:7518-7689 | FUN_00738900 part_00038.c:1551-1608 (read back into the same offsets) | VERIFIED-DECOMP |
| RigidBodyComponent | +0x90 | vec4 floats (ctor 1,1,1,1) | 0x10 | FUN_0073eef0 part_00038.c:7518-7689 | FUN_00738900 part_00038.c:1551-1608 | VERIFIED-DECOMP |
| RigidBodyComponent | +0xa0 | embedded RigidBody object | 0x80 | FUN_0073eef0 part_00038.c:7518-7689, via lea ecx,[esi+0xa0] at 0x73ef99 then call at 0x73efaa | FUN_00735820 part_00037.c:15720-15728 | VERIFIED-DECOMP |
| RigidBodyComponent | +0x118 | 0x30-byte adapter struct, +0x20 = component, +0x24 = 0 | 4 | FUN_0073eef0 part_00038.c:7518-7689 | (none observed) | VERIFIED-DECOMP |
| RigidBodyComponent | +0x120 | float, ctor 8.0f | 4 | FUN_0073eef0 part_00038.c:7518-7689 | FUN_00738900 part_00038.c:1551-1608 | VERIFIED-DECOMP |
| RigidBodyComponent | +0x124 | float, ctor 5.0f | 4 | FUN_0073eef0 part_00038.c:7518-7689 | FUN_00738900 part_00038.c:1551-1608 | VERIFIED-DECOMP |
| RigidBodyComponent | +0x128 | nested serialised member (registry PTR_PTR_027a4398) | 4 | FUN_00738900 part_00038.c:1551-1608 | FUN_00738900 part_00038.c:1551-1608 | VERIFIED-DECOMP |
| RigidBodyComponent | +0x129 | byte | 1 | FUN_0073eef0 part_00038.c:7518-7689 | FUN_00738900 part_00038.c:1551-1608 | VERIFIED-DECOMP |
| RigidBodyComponent | +0x12a | bit flags byte (bits 0, 2, 3, 4) | 1 | FUN_0073eef0 part_00038.c:7518-7689 | FUN_00738900 part_00038.c:1551-1608 | VERIFIED-DECOMP |
| RigidBodyComponent | +0x12b | byte | 1 | (not seen) | FUN_00738900 part_00038.c:1551-1608 | VERIFIED-DECOMP |
| RigidBodyComponent | +0x150 | u32, ctor 0xffffffff | 4 | FUN_0073eef0 part_00038.c:7518-7689 | (none observed) | VERIFIED-DECOMP |
| RigidBodyComponent | +0x154 | u32, ctor 0x100 | 4 | FUN_0073eef0 part_00038.c:7518-7689 | (none observed) | VERIFIED-DECOMP |
| PhysicComponent | +0x08 | object pointer dereferenced for the world matrix | 4 | not seen | FUN_0074daa0 part_00039.c:2086-2146 | VERIFIED-DECOMP |
| PhysicComponent | +0x0c | u32 (serialised) | 4 | FUN_0074f700 part_00039.c:3531-3550 | FUN_0074d9f0 part_00039.c:2046-2064 | VERIFIED-DECOMP |
| PhysicComponent | +0x10 | u32 (serialised) | 4 | FUN_0074f700 part_00039.c:3531-3550 | FUN_0074d9f0 part_00039.c:2046-2064 | VERIFIED-DECOMP |
| PhysicComponent | +0x14 | byte (written together with +0x15 as the 16-bit store 0x0100) | 1 | FUN_0074f700 part_00039.c:3531-3550 | FUN_0074da50 part_00039.c:2069-2081 | VERIFIED-DECOMP |
| PhysicComponent | +0x15 | byte, ctor default 1 | 1 | FUN_0074f700 part_00039.c:3531-3550 | FUN_0074da50 part_00039.c:2069-2081 | VERIFIED-DECOMP |
| PhysicComponent | +0x18 | array of 0x40-byte elements | 4 | FUN_0074f700 part_00039.c:3531-3550 | FUN_00750380 part_00039.c:4220-4254 | VERIFIED-DECOMP |
| PhysicComponent | +0x1c | packed dword: 14-bit id/capacity (Clone masks 0x3fff) + bits 14/15 ownership flags | 4 | FUN_0074f700 part_00039.c:3531-3550 | FUN_0074da50 part_00039.c:2069-2081; FUN_00750380 part_00039.c:4220-4254 | VERIFIED-DECOMP |
| PhysicComponent | +0x1e | u16 element count (upper half of the dword at +0x1c) | 2 | not seen | FUN_00750380 part_00039.c:4220-4254 | VERIFIED-DECOMP |
| PhysicComponent | +0x24 | 0x80-byte body proxy (lazily created) | 4 | FUN_0074daa0 part_00039.c:2086-2146 | FUN_00750440 part_00039.c:4259-4277 | VERIFIED-DECOMP |
| PhysicComponent | +0x2c | reference-counted sentinel pointer &DAT_04dd5f8c | 4 | FUN_0074f700 part_00039.c:3531-3550 | FUN_00750380 part_00039.c:4220-4254 | VERIFIED-DECOMP |
| FreeRoamingCollisionModifier | +0x18 | u32 (serialised) | 4 | FUN_00650370 part_00027.c:5123-5164 | FUN_0064c6d0 part_00027.c:1656-1682 | VERIFIED-DECOMP |
| FreeRoamingCollisionModifier | +0x1c | u32 (serialised) | 4 | FUN_00650370 part_00027.c:5123-5164 | FUN_0064c6d0 part_00027.c:1656-1682 | VERIFIED-DECOMP |
| FreeRoamingCollisionModifier | +0x20 | 12-byte nested parameter record (registry PTR_PTR_02785bd0) | 0xc | FUN_0064c6d0 part_00027.c:1656-1682 | FUN_0064c880 part_00027.c:1731-1770 (+0x1b0) | VERIFIED-DECOMP |
| FreeRoamingCollisionModifier | +0x2c | 12-byte nested parameter record (PTR_PTR_02785bd4) | 0xc | FUN_0064c6d0 part_00027.c:1656-1682 | FUN_0064c880 part_00027.c:1731-1770 (+0x190) | VERIFIED-DECOMP |
| FreeRoamingCollisionModifier | +0x38 | 12-byte nested parameter record (PTR_PTR_02785bd8) | 0xc | FUN_0064c6d0 part_00027.c:1656-1682 | FUN_0064c880 part_00027.c:1731-1770 (+0x170) | VERIFIED-DECOMP |
| FreeRoamingCollisionModifier | +0x100 | u32 class id 0xA0584203 | 4 | FUN_0064c880 part_00027.c:1731-1770 | (none observed) | VERIFIED-DECOMP |
| FreeRoamingCollisionModifier | +0x104 | u32 = 4 | 4 | FUN_0064c880 part_00027.c:1731-1770 | (none observed) | VERIFIED-DECOMP |
| FreeRoamingCollisionModifier | +0x108 | u32 = 2 | 4 | FUN_0064c880 part_00027.c:1731-1770 | (none observed) | VERIFIED-DECOMP |
| FreeRoamingCollisionModifier | +0x10c | byte = 1 | 1 | FUN_0064c880 part_00027.c:1731-1770 | (none observed) | VERIFIED-DECOMP |
| FreeRoamingCollisionModifier | +0x11c | byte (serialised) | 1 | FUN_0064c6d0 part_00027.c:1656-1682 | FUN_0064c790 part_00027.c:1687-1704 | VERIFIED-DECOMP |
| FreeRoamingCollisionModifier | +0x11d | byte (serialised) | 1 | FUN_0064c6d0 part_00027.c:1656-1682 | FUN_0064c790 part_00027.c:1687-1704 | VERIFIED-DECOMP |
| FreeRoamingCollisionModifier | +0x11e | byte (serialised) | 1 | FUN_0064c6d0 part_00027.c:1656-1682 | FUN_0064c790 part_00027.c:1687-1704 | VERIFIED-DECOMP |
| FreeRoamingCollisionModifier | +0x160 | 0x20-byte modifier sub-object (vtable 0x01E3FDB8) | 0x20 | FUN_00650370 part_00027.c:5123-5164 | FUN_0064c880 part_00027.c:1731-1770 | VERIFIED-DECOMP |
| FreeRoamingCollisionModifier | +0x180 | 0x20-byte modifier sub-object (vtable 0x01E3FDB8) | 0x20 | FUN_00650370 part_00027.c:5123-5164 | FUN_0064c880 part_00027.c:1731-1770 | VERIFIED-DECOMP |
| FreeRoamingCollisionModifier | +0x1a0 | 0x20-byte modifier sub-object (vtable 0x01E3FDB8) | 0x20 | FUN_00650370 part_00027.c:5123-5164 | FUN_0064c880 part_00027.c:1731-1770 | VERIFIED-DECOMP |
| FreeRoamingCollisionModifier | +0x1c0 | pointer to this+0x18 | 4 | FUN_00650370 part_00027.c:5123-5164 | (none observed) | VERIFIED-DECOMP |
| FreeRoamingCollisionModifier | +0x1d0 | byte = 1 | 1 | FUN_0064c880 part_00027.c:1731-1770 | (none observed) | VERIFIED-DECOMP |

## Function naming map
| address | old name | new name | evidence |
|---|---|---|---|
| 0x005B6FE0 | FUN_005b6fe0 | RigidBody_Init | ctor: writes vtable 0x01E546E8, identity transform, defaults (part_00020.c:4482-4599) |
| 0x005BB420 | FUN_005bb420 | RigidBody_Destroy | dtor: installs vtable, releases +0x50/+0x74/+0x78 (part_00020.c:6839-6870) |
| 0x005BB340 | FUN_005bb340 | RigidBody_Read | deserialises +0x50 (tag 0x5a5d1303) and +0x54..+0x70 (part_00020.c:6788-6824) |
| 0x005C3D70 | FUN_005c3d70 | RigidBody_Clone | allocates via PTR_PTR_0277339c, copies all fields (part_00020.c:13884-13938) |
| 0x005B72E0 | FUN_005b72e0 | RigidBody_ReleaseShape | slot 7: decrements handle refcount, resets +0x50 to sentinel (part_00020.c:4688-4707) |
| 0x006DFC80 | FUN_006dfc80 | RigidBody_CopyFrom | copy-ctor from another RigidBody (part_00034.c:60-116) |
| 0x00490C90 | FUN_00490c90 | PhysicStats_Init | ctor: vtable 0x01E45780 + FUN_008fc620 registration (part_00006.c:11858-11873) |
| 0x0048B8E0 | FUN_0048b8e0 | PhysicStats_Destroy | dtor (part_00006.c:7784-7804) |
| 0x0048B850 | FUN_0048b850 | PhysicStats_Read | reads +0x04/+0x08/array/+0x14 (part_00006.c:7759-7779) |
| 0x00488530 | FUN_00488530 | PhysicStats_Clone | clones counters + element array (part_00006.c:4968-4995) |
| 0x006161E0 | FUN_006161e0 | PhysicWorkspace_Init | ctor: allocates the 0xe0-byte world at +0x88 (part_00024.c:5454-5578) |
| 0x00616390 | FUN_00616390 | PhysicWorkspace_Destroy | slot 0 dtor -> FUN_00612910 (part_00024.c:5583-5591) |
| 0x00612910 | FUN_00612910 | PhysicWorkspace_Teardown | destroys world/refcounted members (part_00024.c:2630-2668) |
| 0x0060B980 | FUN_0060b980 | PhysicWorkspace_Clone | slot 3 clone via PTR_PTR_0277c6dc (part_00023.c:13382-13432) |
| 0x006161C0 | FUN_006161c0 | WorkspaceListener_AddEntity | thunk: ecx=[ecx+4]; jmp FUN_00612a00 (part_00024.c:5434-5439) |
| 0x006161D0 | FUN_006161d0 | WorkspaceListener_RemoveEntity | thunk: ecx=[ecx+4]; jmp FUN_00612ab0 (part_00024.c:5444-5449) |
| 0x00612A00 | FUN_00612a00 | Physics_EntitySetInsert | hash-set insert at receiver+0x98 (part_00024.c:2673-2702) |
| 0x00612AB0 | FUN_00612ab0 | Physics_EntitySetErase | hash-set erase (part_00024.c:2705-2726) |
| 0x00612B30 | FUN_00612b30 | Physics_EntitySetHas | membership test (part_00024.c:2731-2753) |
| 0x0061A5C0 | FUN_0061a5c0 | TtWorld_AddEntity_v | slot 8 of world vtable 0x01E58508 (part_00024.c:8338-8352) |
| 0x0061A600 | FUN_0061a600 | TtWorld_RemoveEntity_v | slot 10 of world vtable 0x01E58508 (part_00024.c:8357-8371) |
| 0x00616190 | FUN_00616190 | TtWorld_HasEntity_v | slot 9 of world vtable 0x01E58508 (part_00024.c:5416-5429) |
| 0x0060BAD0 | FUN_0060bad0 | PhysicWorkspace_SetContext | sets +0x8c from (owner+0x7f4), rebuilds world corners (part_00023.c:13492-13523) |
| 0x00609BE0 | FUN_00609be0 | PhysicWorkspace_ReleaseChain | removeRefs the world and every +0xa4 chained workspace (part_00023.c:11371-11390) |
| 0x006133B0 | FUN_006133b0 | TtWorkspace_LinearCast | assert-named linear cast query (part_00024.c:3210-3426) |
| 0x006130B0 | FUN_006130b0 | TtWorkspace_ShapeShapeRayCast | assert-named shape/shape raycast (part_00024.c:3046-3430) |
| 0x00636360 | FUN_00636360 | PhysicManager_RefreshCallback | per-frame: get dt, FUN_0060bad0 (part_00025.c:15135-15146) |
| 0x00634ED0 | FUN_00634ed0 | PhysicManager_TeardownCallback | per-frame: if +0x8c != 0 -> FUN_00609be0 (part_00025.c:13620-13631) |
| 0x0073EEF0 | FUN_0073eef0 | RigidBodyComponent_Init | ctor, embeds RigidBody at +0xa0 (part_00038.c:7518-7689) |
| 0x00738900 | FUN_00738900 | RigidBodyComponent_Read | part_00038.c:1551-1608 |
| 0x00743C70 | FUN_00743c70 | RigidBodyComponent_Clone | part_00038.c:11245-11380 |
| 0x00738A70 | FUN_00738a70 | RigidBodyComponent_Destroy | part_00038.c:1613-1626 |
| 0x007357E0 | FUN_007357e0 | RigidBodyComponent_GetType | returns PTR_PTR_027a43f0 (part_00037.c:15696-15700) |
| 0x00735820 | FUN_00735820 | RigidBodyComponent_ReleaseBody | forwards slot 7 to the embedded RigidBody then base (part_00037.c:15720-15728) |
| 0x0073F150 | FUN_0073f150 | RigidBodyComponent_UpdateTransform | slot 47: reads (this+8)->+8 (part_00038.c:7696-7919) |
| 0x0074F700 | FUN_0074f700 | PhysicComponent_Init | ctor (part_00039.c:3531-3550) |
| 0x00750380 | FUN_00750380 | PhysicComponent_Destroy | dtor (part_00039.c:4220-4254) |
| 0x0074D9F0 | FUN_0074d9f0 | PhysicComponent_Read | part_00039.c:2046-2064 |
| 0x0074DA50 | FUN_0074da50 | PhysicComponent_Clone | part_00039.c:2069-2081 |
| 0x0074DAA0 | FUN_0074daa0 | PhysicComponent_SyncBodyTransform | slot 75: lazily creates +0x24 body, pushes owner matrix (part_00039.c:2086-2146) |
| 0x00750440 | FUN_00750440 | PhysicComponent_ReleaseBody | slot 37 (part_00039.c:4259-4277) |
| 0x00650370 | FUN_00650370 | FreeRoamingCollisionModifier_Init | ctor, three sub-objects at +0x160/+0x180/+0x1a0 (part_00027.c:5123-5164) |
| 0x0064C820 | FUN_0064c820 | FreeRoamingCollisionModifier_Teardown | dtor body (part_00027.c:1709-1726) |
| 0x0064C6D0 | FUN_0064c6d0 | FreeRoamingCollisionModifier_Read | part_00027.c:1656-1682 |
| 0x0064C790 | FUN_0064c790 | FreeRoamingCollisionModifier_Clone | part_00027.c:1687-1704 |
| 0x0064C880 | FUN_0064c880 | FreeRoamingCollisionModifier_BindRanges | slot 17 (part_00027.c:1731-1770) |

## Class notes
> One `### Class <Name>` block per class, added as you finish it.

### Class CSCollision
vtable 0x026D69A8 (2 primary slots). [0]=FUN_0159bec0 dtor, [1]=FUN_01243A70 ret-only stub (part_00140.c:6861-6865, shared by 30+ unrelated classes => default no-op slot). Ctor FUN_015aea70 (part_00180.c:2258-2268): writes *this=&vtable 0x026D69A8, calls FUN_00608d60 (base ctor), FUN_015e31e0, FUN_015a7e30. Neither ctor nor dtor has direct callers in the index => instance is created through the class-hash factory, not a direct call. Dtor FUN_0159bec0: if *(short*)(this+0xA)!=0 then FUN_009fde20() (free of a member buffer); then re-points FIVE supplementary vptrs at this+0x68, +0x74, +0x80, +0x8c, +0x98 to 0x026d62ec/0x026d62f8/0x026d6304/0x026d6310/0x026d631c. Those five are 3-slot vtables spaced exactly 0xC apart (0x62ec,0x62f8,0x6304,0x6310,0x631c), i.e. five embedded 12-byte polymorphic sub-objects, each {vptr, 8 bytes}. Their dtor-slot bodies (FUN_015dfd60, FUN_015dfd90, FUN_015dfdc0, FUN_015dfdf0, FUN_015dfe20) are identical-shaped: set own vptr then optional free via FUN_00f177aa.

### Class CollisionRatioModifier
vtable 0x01E47FA0, 21 slots (slot 0..20). PROOF of the boundary: 0x01E47FA0+21*4 = 0x01E47FF4 is itself a vtable (vt.py 0x01E47FF4 => 14 slots starting 0x004D2470), so vt.py's '35 slots' is two adjacent vtables read as one. Slot map: [00] FUN_004d21b0 dtor (sets vptr, base dtor FUN_0058aa30, optional free FUN_00f17aa); [01] 0x009F0AB0 deleting-dtor shared; [02] FUN_004d2130 Read(stream); [04] no-op; [05] 0x004D0C20 not in corpus; [06] 0x006C7780 returns 0; [07] 0x00408BA0 not in corpus; [10] 0x0169EB60; [13] 0x017591a0; [14] 0x01426100; [18] 0x004D4110 not in corpus. Ctor FUN_004d2180 (part_00009.c:1640-1651): base ctor FUN_005921e0, vptr, then zeroes this+0x18, this+0x1c and byte this+0x20. Read FUN_004d2130 pulls u32->+0x18, u32->+0x1c, u8->+0x20 out of a bounds-checked stream whose cursor is at stream+0x14 and end at stream+0x18 (throws via FUN_009f0990 when fewer than 9 bytes remain). Clone FUN_004d21e0 allocates through the class registry PTR_PTR_027569a0, base-copies with FUN_00a1cd90, then copies +0x18/+0x1c/+0x20. Base ctor FUN_005921e0 (vtable 0x01E52AB8) is shared by 32 unrelated ctors => it is a common serialized-object base with a small inline buffer (+0x8 in_ECX[3] points at +0x8 buffer, +0x10 length, bool at +0x15). NOTE: this class is serialisation-shaped (Read/Clone/dtor triple), not simulation-shaped: it is a data/property object, and its two u32+u8 payload are the only modifier state.

### Class DestructionRigidBodyComponent
vtable 0x01E56CE0, 90 slots (0..89); vt.py's '108 slots' merges the next vtable which starts at 0x01E56E48 (vt.py 0x01E56E48 => 18 slots, slot0=0x005F1920). Object size is 0x1a0 (the factory allocates 0x1a0 bytes and the ctor writes up to +0x190). Slot map (own implementations live in part_00022.c 0x005EFD30-0x005FDA00): [00] FUN_005f15f0 dtor, [01] shared deleting-dtor, [02] FUN_005f1580 Read, [03] FUN_005f1620 Clone, [05] FUN_005efd30 GetType -> PTR_PTR_02778688 (its class descriptor), [07] 0x005EFDB0 thunk_FUN_00735820, [19] FUN_005f3910 ApplyWind/CacheVel, [46] FUN_005efdc0, [82] FUN_005fa920, [89] FUN_005f3990. Base class: ctor calls FUN_0073eef0 as base ctor and Read/Clone call base FUN_00738900 / FUN_00743c70 (part_00038/part_00022) => the class derives from the RigidBodyComponent family, and most of the 90 slots are inherited body/transform virtuals implemented in part_00037/38/39. Ctor FUN_005efd40 (part_00022.c:7531-7556): base ctor FUN_0073eef0, vptr, then zero-init: +0x160=0, +0x164=0, +0x168=10 (default), +0x170,+0x174,+0x178,+0x17c,+0x180,+0x184=0, byte +0x188=0, +0x18c=0, 16-bit clear at +0x16c (covers +0x16c and +0x16d), +0x190=0. Read FUN_005f1580 (6-byte minimum): u8->+0x16c, u8->+0x16d, u32->+0x168. Clone FUN_005f1620: FUN_00a38120(PTR_PTR_02778688) + base copy FUN_00743c70, then copies +0x16c, +0x16d, +0x160, +0x164, +0x168. Attachment/ownership: factory FUN_004c2d10 (part_00008.c:26017-26082) allocates 0x1a0, calls FUN_005efd40, then writes +0x190 = the creating object (the destruction manager), byte +0x155 = 1, and reads it back later with FUN_00528140(GetType()) => components are fetched from a type-keyed registry, not from a hard C++ member. FUN_004c2d10 is called only from FUN_004c58b0 (part_00008.c:28385-28486), a per-frame manager update that also calls FUN_007357e0/FUN_00528140 and toggles manager+0x69.

### Class RigidBody
vtable 0x01E546E8, **8 slots** (0..7). LENGTH PROOF: slot 8 would be 0x01E54708, and FUN_005bd4a0 (and FUN_005ba8e0) write `&PTR_FUN_01e54708` as a vptr -- so 0x01E54708 is a different class's table; the dword after slot 7 is the float constant 0x3F866666 at 0x01E54760. vt.py's "30 slots" is RigidBody + that neighbour + another. Slot map: [0] FUN_005bdf60 dtor (calls FUN_005bb420, optional free FUN_00f177aa); [1] 0x01243A70 no-op (shared ret stub); [2] FUN_005bb340 Read; [3] FUN_005c3d70 Clone; [4] no-op; [5] 0x005B0F70 (not in corpus, GETGLOBAL-shaped candidate -- not claimed); [6] FUN_006c7780 returns 0; [7] FUN_005b72e0 ReleaseShape.
LAYOUT (ctor FUN_005b6fe0 / copy-ctor FUN_006dfc80 / dtor FUN_005bb420): +0x00 vptr; +0x10..+0x4f 4x4 float transform (identity in ctor); +0x50 reference-counted shape handle (atomic counter at handle+8; Read uses type tag 0x5a5d1303; slot 7 resets it to &DAT_04dd5f8c); +0x54 float 10.0; +0x58 float 0.1; +0x5c float 0.1; +0x60 u32 = 2; +0x64 8-byte nested serialised member (registry PTR_PTR_02773350); +0x6c u32; +0x70 flags byte = 3 (Read writes bit0 and bit1 separately); +0x74 pointer freed with FUN_00ba31a0; +0x78 pointer released through DAT_02ac40f0 vtable +0x14. Object size >= 0x7c.
OWNER: RigidBody has no ctor callers in the index -- it is only ever constructed as an *embedded* sub-object (proven for RigidBodyComponent at +0xa0, claims 025/027) or via the serialisation factory (Clone uses PTR_PTR_0277339c). Its lifetime therefore belongs to whatever embeds it; it is not a manager-owned heap object.

### Class PhysicStats
vtable 0x01E45780, **8 slots**. LENGTH PROOF: slot 8 = 0x01E457A0, installed as a vptr by FUN_0048f3c0 (*in_ECX = &PTR_FUN_01e457a0) and FUN_0048f2d0. Slot map: [0] 0x0048E090 (installs 0x01E45780 per who.py; dtor-shaped, body not read); [1] no-op; [2] FUN_0048b850 Read; [3] FUN_00488530 Clone; [4] no-op; [5] 0x00481C80 (not in corpus); [6] FUN_006c7780 returns 0; [7] 0x01426100 no-op.
LAYOUT: +0x04 u32; +0x08 u32; +0x0c dynamic array (registry PTR_PTR_02750c5c, 4-byte elements); +0x12 u16 element count; +0x14 u32; +0x5c u32 cleared in ctor. The fields reachable from ctor/Read/Clone are counters plus one variable-length array: no transform, no shape handle and no callback target appears in them (slot [5] 0x00481C80 is not in the corpus and is not claimed).
OWNER: ctor FUN_00490c90 is an in-place initialiser (no allocation, no factory) that ends with FUN_008fc620(self, FUN_01426100, 0, 0), i.e. it subscribes the object to a global signal with a stub callback; dtor FUN_0048b8e0 chains four base dtors. It is a per-object statistics record, created by whatever owns it (no callers in the index, so the creation site is in a class this bucket does not cover).

### Class PhysicWorkspace
vtable 0x01E58730, **8 slots**. LENGTH PROOF: the dword at slot 8 (0x01E58750) is the ASCII string `TtWorkspace ShapeShapeRayCast` (read from the image), so the table ends at 8; the strings right after it are `TtWorkspace ShapeShapeRayCast` and `TtWorkspace linearCastFunc`, which name the class `TtWorkspace` in engine terms. Slot map: [0] FUN_00616390 dtor -> FUN_00612910; [1][2][4] no-ops; [3] FUN_0060b980 Clone (allocates via PTR_PTR_0277c6dc); [5] 0x00609B90 (mid-function, NOT claimed); [6] FUN_006c7780 returns 0; [7] 0x01426100 no-op. Note there is **no Read slot** -- a workspace is never deserialised, it is built by its owner.
LAYOUT (ctor FUN_006161e0): +0x00 vptr; +0x10,+0x20,+0x30,+0x40,+0x50 five 16-byte float blocks (owners write them: FUN_00648020 writes sign-flipped global vector to +0x10 and the raw one to +0x20, FUN_006163c0 writes two caller matrices to +0x10/+0x20; FUN_0060bad0 builds two corners as (+0x10 + +0x30) and (+0x20 + +0x30)); +0x88 pointer to a 0xe0-byte Havok world object (vtable 0x01E58508, allocated by the ctor); +0x8c live physics-context pointer (written by FUN_0060bad0 from *(owner+0x7f4)); +0x90 embedded 2-slot listener proxy with vtable 0x01E58660 and +0x94 = self; +0x98 entity-array pointer / +0x9c packed 14-bit capacity+flags / +0x9e u16 count; +0xa4 chained (child/parent) workspace; +0xa8 refcounted sentinel &DAT_04dd5f8c. Allocation size is 0xb0 bytes / 0x10 align at every creation site.
OWNER (claim 021): FUN_00648020 -> global DAT_02abe4d0+0x2c and registers two update callbacks (FUN_00636360 refresh, FUN_00634ed0 teardown-if-live); FUN_014d14c0 -> this+0x10c of an actor that owns the model at +0x888; FUN_01c4b490 -> constructs it in place (PhysicWorkspace is the base sub-object of the class with vtable 0x02729308); FUN_01547fe0 / FUN_01989bd0 also construct it; FUN_006163c0 -> this+0xa4 is dead (its address appears nowhere in the image). The world's +0xd0 field is set to the embedded listener, and slot 0/1 of that listener are tail-call thunks (mov ecx,[ecx+4]; jmp) into the world's add/remove-entity hash-set routines FUN_00612a00/FUN_00612ab0.

### Class RigidBodyComponent
vtable 0x01E68760, **89 slots** (0..88; slot 89 at 0x01E688C4 is a zero pad and 0x01E688C8 is a separate vtable installed by FUN_007392a0/FUN_00735d50 -- vt.py's "89" walk is right, its earlier "108" family reports were not). Slot map, own implementations: [00] FUN_00738a70 dtor (installs 0x01E68760, then calls FUN_005bb420 with ecx = this+0xa0 -- the embedded RigidBody destructor -- and base FUN_00530630); [01] 0x009F0AB0 shared deleting-dtor; [02] FUN_00738900 Read; [03] FUN_00743c70 Clone; [05] FUN_007357e0 GetType -> PTR_PTR_027a43f0; [07] FUN_00735820 ReleaseBody (forwards slot 7 to the embedded RigidBody, then base FUN_00533120); [35] FUN_0073f510; [36] FUN_007358c0; [37] FUN_007504b0; [42] FUN_007359b0; [45] FUN_00738d30; [46] FUN_0074f7a0; [47] FUN_0073f150 UpdateTransform; [48] FUN_00735a90; [58] FUN_00735c30; [64] FUN_0074db40; [68] FUN_00735a50; [69] FUN_00735b40; [70] FUN_00735a70; [74] FUN_007359f0; [75] FUN_0074daa0; [76] FUN_00747ce0; [82] FUN_00537540; [87] FUN_00747d20; [88] FUN_00738b50. The slots that are not class-specific carry the same addresses as PhysicComponent's table (1, 6, 13, 14, 15, 17, 22, 24-34, 43, 71, 72) -> shared serialised-component base.
LAYOUT (ctor FUN_0073eef0, Read FUN_00738900): +0x08 object pointer (dereferenced as (this+8)->+8 for the world matrix); +0x40 4x4 float transform; +0x80 and +0x90 two vec4 (ctor 1,1,1,1); **+0xa0 an embedded RigidBody** (ctor does `lea ecx,[esi+0xa0]` at 0x73ef99 then call FUN_005b6fe0; dtor FUN_00738a70 does `lea ecx,[esi+0xa0]` at 0x738a87 then call FUN_005bb420); +0x118 pointer to a 0x30-byte adapter whose +0x20 = the component and +0x24 = 0; +0x120 float 8.0f; +0x124 float 5.0f; +0x128 nested serialised member (registry PTR_PTR_027a4398); +0x129 byte; +0x12a flag byte (bits 0,2,3,4); +0x12b byte; +0x150 u32 0xffffffff; +0x154 u32 0x100. Read requires 0x6e bytes and deserialises the embedded RigidBody through PTR_PTR_027a439c.
OWNER: no ctor callers -> created through the class registry/factory like every other component; found again through GetType (PTR_PTR_027a43f0). Slot 47 FUN_0073f150 reads the owner's world matrix off (this+8) and gates its branch on `*(int*)(this+0x100) == 1` plus a byte at +0xe8 of the object returned by FUN_01588540(); what that mode means is UNVERIFIED (+0x100 is RigidBody's +0x60, ctor default 2 -- how to check: read the enum at the RigidBody read site in a live probe).

### Class PhysicComponent
vtable 0x01E69390, **82 slots** (0..81). LENGTH PROOF: 0x01E694D8 is installed as a vptr by FUN_0074f9e0 and FUN_007504f0, so slots 82..95 that vt.py printed belong to that next class. Own slots: [00] FUN_00751240 dtor (calls FUN_00750380, optional free FUN_00f177aa); [01] 0x009F0AB0 deleting-dtor; [02] FUN_0074d9f0 Read; [03] FUN_0074da50 Clone; [05] FUN_00735670 GetType -> PTR_PTR_027a4300; [07] FUN_007356b0; [21] FUN_007356d0; [23] FUN_00714050; [35] FUN_009ed490; [36] FUN_007356e0; [37] FUN_00750440 ReleaseBody; [64] FUN_00487330; [68] FUN_007356f0; [69]/[70] FUN_006f5580; [75] FUN_0074daa0 SyncBodyTransform; [76] FUN_00747ce0; [77] FUN_0054deb0; [80]/[81] FUN_0054deb0. Slots 1, 6, 13, 14, 15, 17, 22, 24-34, 43, 71 and 72 hold the same addresses as in RigidBodyComponent's table -> same serialised-component base; the remaining slots are class-specific.
LAYOUT (ctor FUN_0074f700, dtor FUN_00750380): +0x08 object pointer (owner transform source); +0x0c u32 and +0x10 u32 (both serialised); +0x14 byte; +0x15 byte (ctor stores the 16-bit value 0x0100 over +0x14/+0x15, so +0x14=0, +0x15=1); +0x18 array of 0x40-byte elements; +0x1c packed dword (Clone masks 0x3fff for the id, dtor tests bits 14/15 before running element destructors and freeing); +0x1e u16 element count; +0x24 0x80-byte body proxy, lazily created by slot 75 via FUN_0074b300; +0x2c refcounted sentinel &DAT_04dd5f8c.
OWNER: no ctor callers -> class-registry/factory created. Slot 75 is the attach/update path: it takes the owner's world matrix from (this+8) (inline at owner+0x10 when owner->+8 == 0, else FUN_006bc3a0) and writes all 16 floats into body+0x30..+0x6c, then calls FUN_00743630 and FUN_00ac6580 (which is paired with FUN_00d587f0, an acquire/release pair whose lock object was not identified). Slot 37 and the dtor release the body again.

### Class FreeRoamingCollisionModifier
vtable 0x01E5C1E8, **21 slots** (0..20). LENGTH PROOF: the dword at slot 21 (0x01E5C23C) is 0x00000061, not a code pointer. Slot map: [00] FUN_006504a0 dtor -> FUN_0064c820; [01] 0x009F0AB0 deleting-dtor; [02] FUN_0064c6d0 Read; [03] FUN_0064c790 Clone; [05] FUN_00649b80 GetType -> PTR_PTR_02785a7c (the same descriptor its Clone FUN_0064c790 allocates through); [07] FUN_00649b90; [17] FUN_0064c880 BindRanges; [18] 0x0066F930, [19] 0x006505F0, [20] 0x0064C9C0 (not function starts in the index -- not claimed).
LAYOUT: base ctor FUN_005921e0 -- the *same* base as CollisionRatioModifier, i.e. both modifiers are the same serialised-object family. +0x18 u32 and +0x1c u32 (serialised); +0x20, +0x2c, +0x38 three 12-byte nested parameter records (registries PTR_PTR_02785bd0/d4/d8); +0x11c, +0x11d, +0x11e bytes (serialised); +0x160, +0x180, +0x1a0 three 0x20-byte modifier sub-objects with vtable 0x01E3FDB8, each defaulting its float to 0x3727c5ac (~1e-5); +0x170/+0x190/+0x1b0 back-pointers from those sub-objects to the records at +0x38/+0x2c/+0x20; +0x1c0 pointer to this+0x18; +0x100/0x104/0x108 = 0xA0584203 / 4 / 2 (class-id triple written by slot 17); +0x10c byte 1; +0x1c8 zero; +0x1d0 byte 1. Size >= 0x1d1.
OWNER: no ctor callers (class-registry/factory created; GetType returns PTR_PTR_02785a7c, the same descriptor Clone allocates through). Slot 17 re-binds the three sub-objects to the serialised records and, for each, zeroes a 2-dword pair (+0x164/+0x168, +0x184/+0x188, +0x1a4/+0x1a8) before calling that sub-object's vtable slots +0x14 and +0x10 with pointers to a local. The three 12-byte records plus the 1e-5 default indicate per-zone tuning data (three ranges), but what the two pulled values mean is UNVERIFIED (how to check: decompile the three sub-object vtables 0x01E3FDB8 slots +0x10/+0x14).

## Open questions / next probes
- [ ] **Who calls hkpWorld::stepSimulation?** Not a slot of any of the 9 classes and not reachable from the workspace's +0x88 world through the bucket. Next probe: `gamedb.py callers` on the Havok step candidates in part_00080-00083 (the block containing `World\\hkpWorld.cpp` / FUN_00c3f950) and intersect with callers of FUN_00648020's registered update callback FUN_00636360.
- [ ] **Write site of PhysicComponent +0x08 / RigidBodyComponent +0x08** (the owner back-pointer) is not in any decompiled function of this bucket. Next probe: `gdb.py callers` on the two ctors (FUN_0074f700 / FUN_0073eef0) and read the caller that allocates the component after attaching the entity.
- [ ] **Slots reported as mid-function / not in the index** and deliberately not claimed: RigidBody [05] 0x005B0F70; RigidBodyComponent [49] 0x00735B20, [50] 0x00735B30, [52] 0x0073F540, [53] 0x00735AE0, [56] 0x00735AF0, [77] 0x0073F560, [83] 0x00748460, [84] 0x00547EB0, [86] 0x0073B740; PhysicComponent [51]/[52] 0x00F17A13; FreeRoamingCollisionModifier [18] 0x0066F930, [19] 0x006505F0, [20] 0x0064C9C0; PhysicWorkspace [05] 0x00609B90. Next probe: `py bf-coop\subsystem-re\tools\gaps.py` and check data/vt_gap_functions.tsv for each.
- [ ] **Meaning of the 2-D dispatch table** used by FUN_006133b0: base `*(*(workspace+0x8c)+0x78)`, byte lookup at +0x1a0 with row stride 0x23, handler dwords at +0x2d0 in 5-dword records. The 0x23 stride plus the 5-dword record suggests a per-shape-pair handler list, but that is UNVERIFIED. Next probe: read that table base from a live workspace and name the 5 entries.
- [ ] **CSCollision's five 12-byte sub-objects** (vptrs 0x026D62EC..0x026D631C) and the class's real consumer: the class has 2 slots only and a factory-only construction. Next probe: who.py on 0x026D69A8 plus `gamedb.py str Collision` to find the caller that looks the class up by id.

## Verification log
| when | what was checked | tool | result |
|---|---|---|---|
| 2026-10-27 | vtable lengths of all 9 bucket classes (terminator dword or next-head installer) | vt.py 0x<VT>; corpus grep for PTR_FUN_01e694d8 / 01e688c8 / 01e54708 / 01e457a0 | RigidBody 8, PhysicStats 8, PhysicWorkspace 8, FreeRoamingCollisionModifier 21, PhysicComponent 82, RigidBodyComponent 89; CSCollision 2, CollisionRatioModifier 21, DestructionRigidBodyComponent 90 |
| 2026-10-27 | owners of all 6 remaining classes | who.py --class <Class> | RigidBody -> FUN_005b6fe0/005bb420/006dfc80; RigidBodyComponent -> FUN_0073eef0/00738a70; PhysicComponent -> FUN_0074f700/00750380; PhysicWorkspace -> FUN_006161e0/00612910; PhysicStats -> FUN_00490c90/0048b8e0; FreeRoamingCollisionModifier -> FUN_00650370/0064c820 |
| 2026-10-27 | embedded RigidBody at RigidBodyComponent+0xa0 | PE byte scan around 0x73ef99 and 0x738a87 | `8d 8e a0 00 00 00` (lea ecx,[esi+0xa0]) directly before call FUN_005b6fe0 and call FUN_005bb420 |
| 2026-10-27 | Havok provenance of the subsystem | `gamedb.py str hkp` | hkpWorld.cpp / hkpStaticCompoundShape.cpp / hkpContinuousSimulation.cpp asserts + the hkp licence string; version path 2011_3_1_Tango |
| 2026-10-27 | PhysicWorkspace vtable is 8 slots | image dword at 0x01E58750 | ASCII `TtWorkspace ShapeShapeRayCast` immediately after slot 7 |

## RigidBodyComponent — static map (2026-10-27)

- **Identity**: `ClassInfo` `0x27A6D10`, size `0x160`. Ctor thunk `0x743C60` (`push ebp; mov ecx,[ebp+8]; jmp`)
  → **real ctor `sub_73EEF0`** (`__thiscall`, `this`). Derived ctor `sub_5EFD40` installs vtable `off_1E56CE0`.
- **Create/attach**: `sub_4C2D10(owner, a2, a3)` (`0x4C2D10`, 0x169 bytes) — allocates `0x1A0` via
  `sub_A085B0`/`sub_4061F0`, calls `sub_5EFD40`, then `mov [comp+0x190], owner` (`0x4C2D87`) — the only owner
  link. Called from `sub_4C58B0` (`0x4C5977`), the duplication path.
- **The body is embedded, not heap-allocated**: `comp+0xA0` sub-object opened by `sub_4C0780`, closed by
  `sub_4C0400`, pose fed by `sub_499270(…, comp+0xA0)` (`0x4C2DD3`/`0x4C2E4C`/`0x4C2E5C`). `xrefs_to 0x5BB410`
  (`RigidBody` ctor) = **0** — there is no body pointer to null out.
- **There is no fixed entity slot for the component.** Reach it through the owner's component map:
  `map = sub_4B7C70(owner)` then `comp = sub_5200C0(map, &ClassInfo)` — `sub_5200C0` is a hash-map `find`
  (`+0x60` buckets, u16 count at `+0x66`), `__thiscall`, key is a `ClassInfo**`. Call site `0x73FA5A` passes
  `off_27A43F0` (= `0x027A6D10`).
  **Both the player and the puppet resolve through this same call**, so any write must be keyed off the *owner*
  pointer, never off the ClassInfo alone — otherwise it hits the player too.
- **Flag application is set-then-commit**: `sub_5BE170(body, on)` toggles bit 0 at `body+0x70` (`0x5BE17B`),
  then `sub_5BB6C0()` commits (`0x5BE183`). Setting the bit without the commit does nothing.
- **World body registry**: `[[[owner+0x5C]+0x5C]+0x7F4]`. Detach is `sub_43CC90(registry, comp)`, used at
  `0x73FAC0` immediately after clearing `comp+0x154`.

### Field semantics — three corrections to earlier readings
- `comp+0x150 = 0xFFFFFFFF` is an **invalid handle/id**, not a collision mask.
- `comp+0x154` is a **1-byte registered/enqueued flag** (the ctor writes the dword `0x100`, i.e. byte 0 = 0,
  byte 1 = 1). `comp+0x155` is a small mode enum; `comp+0x158` is a mode/state dword copied from the source
  object's `+0x100` in `sub_73F9F0` (`0x73FA74`–`0x73FA7A`).
- The only per-component enum the create path actually varies is **`comp+0x104`**, written as `1` (shared path),
  `3` (when `*(*(owner+0x3C)+0x54) == 0`) or `8` (non-zero), via setter `sub_636480`
  (`__thiscall`, `this = comp+0x104`, one int mode; 6-bit field `*this & 0x3F`; `40` = leave unchanged).
  **Semantics of 1/3/8 are UNRESOLVED.**

### Refuted seams
- `vtable+0x90` on this class is **not** an interface-id dispatcher: it is `sub_7358C0`, a forwarder that calls
  `sub_717DF0(a2)` then tail-calls `[vtable+0x15C]`.
- `vtable+0x340` → `0x169EB60`, which is literally `return 0`; `vtable+0x154` slot → `0x54DEB0` = `nullsub_1`.
  Both are unoverridden hooks, **not** enable/registration switches. Note the trap: `+0x154` as a *byte field*
  and `+0x154` as a *vtable slot* share the same number and are unrelated.

### CollisionPreventionModifier — declared but never instantiated
`ClassInfo` `0x27B0850` (name `0x1E6D080`, hash `26375B2A:79CC93B4`, `+0x1C` size `0xB0`, `+0x34` ctor thunk
`0x7A7660`). The thunk jumps to `loc_7A5A60`, **mid-function** — do not call the thunk. `xrefs_to 0x7A7660` = 0;
the ClassInfo is referenced only from the pointer array at `0x27AF5F4` (six sibling modifier ClassInfos).
No generic create-by-ClassInfo factory was found: creation is hardcoded per class with a literal size.

### Open
- Who ticks `sub_5BB6C0` (solver-owned vs node-owned ground contact).
- Meaning of `comp+0x104` modes 1/3/8.
- Whether anything consumes the modifier ClassInfo array at `0x27AF5F4`.
