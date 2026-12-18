# physics-char.md — character controller & collision

**Question:** is the player's movement a kinematic character controller (capsule + collision filter),
and where would a second capsule have to be registered so the two players collide correctly?

**Answer so far:** Havok is statically linked and *named* (`hkcdShapeType::CAPSULE`, `TtrcCapsule`,
`TtSCS::getCollisionFilterInfo`). Characters are capsules registered through a
`"Capsule with crc found in add_capsule call"` path. The physics world is `FUN_0044C220`
(`PhysicWorldUpdate`, `Physic::UpdateBroadphase`), stepped from the frame graph node `0x5863D0`
(`Physic::BeforeSimulation` → `PhysicUpdate` → `Physic::UpdateAfterPhysicsRagdoll`).

## Key evidence (verbatim)

```
FUN_0044C220  part_00003.c:18959  "PhysicWorldUpdate" / "Physic::UpdateBroadphase"
FUN_0044B950  part_00003.c:18502  "Initialize_Physic"
FUN_0042DD00  part_00002.c:9690   "::Physic::Init::Thread" / "PhysicThread"
FUN_0044B6C0  part_00003.c:18370  "Havok %s: %s, Line: %i, File: %s\n"
FUN_008601D0  part_00050.c:7933   "ERROR : Capsule with crc found in add_capsule call. Use Ch..."
FUN_00C8F7A0  part_00085.c:29001  "TtSCS::getCollisionFilterInfo"
FUN_00C189E0  part_00082.c:4308   "hkcdShapeType::CAPSULE"
```

Frame-graph order owned by `FUN_005863D0` (`part_00017.c:19243`), quoted from its strings:

```
Physic::PreBeforeSimulation / BeforePhysicUpdate
Physic::BeforeSimulation / PhysicUpdate
Physic::UpdateAfterAnimUpdate / PhysicForRagdollUpdate
Physic::UpdateAfterPhysicsRagdoll / PinocchioAfterPhysicsBeforeIK
```

Physics init is called from `FUN_0047F950`; the physics thread start from `FUN_0052DB20`
(`edges` results below) — i.e. init happens in the boot path, not per-level.

## Candidates

| # | Address | Name | File:line | Why | Conf |
|---|---|---|---|---|---|
| 1 | `0x0044C220` | FUN_0044c220 | part_00003.c:18959 | `PhysicWorldUpdate` / `Physic::UpdateBroadphase` — the world step; where a 2nd capsule's contacts are solved | 3 |
| 2 | `0x0044B950` | FUN_0044b950 | part_00003.c:18502 | `Initialize_Physic` — world creation; the place filters/groups are configured | 3 |
| 3 | `0x0042DD00` | FUN_0042dd00 | part_00002.c:9690 | `::Physic::Init::Thread` / `PhysicThread` — the physics thread entry | 3 |
| 4 | `0x0044B6C0` | FUN_0044b6c0 | part_00003.c:18370 | Havok error handler (`"Havok %s[0x%x]: %s..."`) — best debug hook when a 2nd body misbehaves | 3 |
| 5 | `0x008601D0` | FUN_008601d0 | part_00050.c:7933 | `"ERROR : Capsule with crc found in add_capsule call"` — the character-capsule registration path | 3 |
| 6 | `0x00C8F7A0` | FUN_00c8f7a0 | part_00085.c:29001 | `TtSCS::getCollisionFilterInfo` — **the collision filter query**: decides what collides with what | 3 |
| 7 | `0x00C189E0` | FUN_00c189e0 | part_00082.c:4308 | `hkcdShapeType::CAPSULE` — shape-type dispatch for capsules | 3 |
| 8 | `0x00C1CB30` | FUN_00c1cb30 | part_00082.c:8893 | `TtrcCapsule` — capsule shape record | 3 |
| 9 | `0x00C08A60` | FUN_00c08a60 | part_00081.c:30918 | `TtCapsuleTri` — capsule-vs-triangle collision (character vs world geometry) | 3 |
| 10 | `0x00C0B7E0` | FUN_00c0b7e0 | part_00081.c:33527 | `TtSphereCapsule` — character-vs-character/limb contacts | 3 |
| 11 | `0x00C0BBA0` | FUN_00c0bba0 | part_00081.c:33624 | `TtSphereCapsule` variant | 3 |
| 12 | `0x00C0BE60` | FUN_00c0be60 | part_00081.c:33810 | `TtSphereCapsule` variant | 3 |
| 13 | `0x00C0C220` | FUN_00c0c220 | part_00081.c:34057 | `TtSphereCapsule` variant | 3 |
| 14 | `0x005863D0` | FUN_005863d0 | part_00017.c:19243 | Owns the `Physic::*` step strings — the tick order a puppet's body must join | 3 |
| 15 | `0x00427DA0` | FUN_00427da0 | — (unverified) | Callee of `PhysicWorldUpdate` | 1 |
| 16 | `0x00447100` | FUN_00447100 | — (unverified) | Callee of `PhysicWorldUpdate` | 1 |
| 17 | `0x00AC6580` | FUN_00ac6580 | part_00071.c:27493 | Callee of `PhysicWorldUpdate`; **2085 callers**, 0 callees — very hot leaf | 2 |
| 18 | `0x00D587F0` | FUN_00d587f0 | part_00093.c:348 | Callee of `PhysicWorldUpdate`; **2087 callers**, 0 callees — very hot leaf | 2 |
| 19 | `0x0042E030` | FUN_0042e030 | — (unverified) | Callee of `Initialize_Physic` | 1 |
| 20 | `0x00435DF0` | FUN_00435df0 | — (unverified) | Callee of `Initialize_Physic` | 1 |
| 21 | `0x005B6F80` | FUN_005b6f80 | — (unverified) | Callee of **both** `Initialize_Physic` and the physics thread init — shared subsystem bring-up | 2 |
| 22 | `0x00BA2F60` | FUN_00ba2f60 | — (unverified) | Callee of `Initialize_Physic` (Havok 0xBAxxxx block) | 1 |
| 23 | `0x00BA8550` | FUN_00ba8550 | — (unverified) | Callee of `Initialize_Physic` (Havok block) | 1 |
| 24 | `0x00BA2800` | FUN_00ba2800 | — (unverified) | Callee of the physics thread init | 1 |
| 25 | `0x00BA35E0` | FUN_00ba35e0 | — (unverified) | Callee of the physics thread init | 1 |
| 26 | `0x00BA36B0` | FUN_00ba36b0 | — (unverified) | Callee of the physics thread init | 1 |
| 27 | `0x00A085B0` | FUN_00a085b0 | part_00065.c:18322 | Callee of the physics thread init **and** 3679-caller input helper — the input/physics bridge | 2 |
| 28 | `0x004061F0` | FUN_004061f0 | part_00000.c:2414 | Callee of the physics thread init; 3780 callers | 1 |
| 29 | `0x010FA3E0` | FUN_010fa3e0 | part_00127.c:18642 | `"No NavMesh Triangles in the Zone!"` — nav mesh, which a 2nd character must also be registered in | 3 |
| 30 | `0x013831D0` | FUN_013831d0 | part_00155.c:2174 | `"No Guidances in the Zone!"` — nav guidance data | 3 |
| 31 | `0x0072A160` | FUN_0072a160 | part_00037.c:5970 | Zones covered by `TriggerComponent` entities — collision/trigger locality | 3 |
| 32 | `0x005883A0` | FUN_005883a0 | part_00017.c:19912 | `Ai::UpdateAfterPhysics` — first consumer of the new physics state | 3 |

## Queries used

```powershell
gamedb sql -r . --json --sql "SELECT substr(s.text,1,58) t,f.name fn,f.start_line ln,p.path \
  FROM strings s JOIN functions f ON f.file_id=s.file_id AND s.line BETWEEN f.start_line AND f.end_line \
  JOIN files p ON p.id=s.file_id \
  WHERE s.text LIKE '%Physic%' OR s.text LIKE '%Havok%' OR s.text LIKE '%Collision%' OR s.text LIKE '%Collider%' LIMIT 25"

gamedb sql -r . --json --sql "SELECT substr(s.text,1,58) t,f.name fn,f.start_line ln,p.path \
  FROM strings s JOIN functions f ON f.file_id=s.file_id AND s.line BETWEEN f.start_line AND f.end_line \
  JOIN files p ON p.id=s.file_id \
  WHERE s.text LIKE '%CharacterController%' OR s.text LIKE '%Capsule%' OR s.text LIKE '%CollisionFilter%' \
     OR s.text LIKE '%NavMesh%' OR s.text LIKE '%Motor%' LIMIT 25"
-- -> no CharacterController, no Motor; capsule + collision-filter + NavMesh hits only

gamedb sql -r . --json --sql "SELECT sd.name src,sd2.name dst FROM edges e \
  JOIN symbols sd ON sd.id=e.src_id JOIN symbols sd2 ON sd2.id=e.dst_id \
  WHERE sd.name IN ('FUN_0044c220','FUN_0044b950','FUN_0042dd00') LIMIT 15"

gamedb sql -r . --json --sql "SELECT sd.name dst,sf.name src FROM edges e \
  JOIN symbols sd ON sd.id=e.dst_id JOIN symbols sf ON sf.id=e.src_id \
  WHERE sd.name IN ('FUN_0044c220','FUN_0044b950','FUN_0042dd00')"
-- -> FUN_0044b950 <- FUN_0047f950 ; FUN_0042dd00 <- FUN_0052db20
```

## Evidence gaps

- **`PhysicComponent`**: no string, no symbol — "no evidence found". The component is reachable only
  structurally (entity component table).
- **`CharacterController` / `Motor`**: no strings. This build's character motion is Havok
  `hkpCharacterProxy`-style but the class name is stripped; work from `add_capsule`
  (`0x8601D0`) and `getCollisionFilterInfo` (`0xC8F7A0`) instead.
- Nav is a separate system (`0x10FA3E0`, `0x13831D0`) inside the 0x10–0x13 block, i.e. per-world,
  not per-character.
