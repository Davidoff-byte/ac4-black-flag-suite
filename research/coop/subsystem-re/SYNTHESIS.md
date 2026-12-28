# SYNTHESIS -- what the RE fleet has established

Digest of `journal/*.md` + `ENGINE-FACTS.md` + `CORRECTIONS.md`, 2026-10-27. **No new reverse engineering here.** Every bullet restates a journal claim and ends with its source. Where a journal's summary section carries no per-sentence claim ids, that is stated rather than invented. 23 buckets, **1,081 claims** total.

---

## 1. What this binary is

`AC4BFSP.exe` is AC IV Black Flag on AnvilNext. Its object model is reflection-based, not C++ `new`: `FUN_0058AAC0` registers ~1,800 static class records carrying a name pointer (`+0x0C`), kind (`+0x10` = 2), 32-bit class id (`+0x14`), instance size (`+0x18`) and factory (`+0x30`), and `FUN_00a38120(descriptor, 0)` allocates and constructs from that record -- so a constructor with zero static callers is normal, not dead code (ENGINE-FACTS E1). Each class id is exactly `crc32(class name)`, hash-verified 2,380/2,380, so a bare 32-bit id resolves to a name offline (E7). Dispatch is vtable-based and leaves no call edge: slots are reached through `[reg+0xNN]`, so "who owns or installs this class" is answered by scanning for the vtable constant, not by callers (E2). All vtables live in `.rdata` (`0x01E3A000`, vsize `0x90874A`, rawsize `0x908800`), fully raw-backed; the only zero-filled region in the image is `.data` above VA `0x02ABDA00` (E6). A separate reflection/stream family serialises through a fixed slot trio: `slot[2]` read, `slot[3]` clone, `slot[5]` type descriptor (E5).

---

## 2. Per-subsystem digest

| # | journal | status | classes read / total | claims | summary? |
|---|---|---|---:|---:|---|
| 01 | `action-anim.md` | in progress | 46 / 180 | 83 | partial |
| 02 | `ui-hud.md` | in progress | 77 / 138 | 123 | yes |
| 03 | `mission-domino.md` | in progress | 88 / 89 | 226 | yes |
| 04 | `gameplay-fsm.md` | done | 17 / 17 | 56 | yes |
| 05 | `ai-navigation.md` | in progress | 31 / 55 | 71 | partial |
| 06 | `animation-skeleton.md` | in progress | 34 / 52 | 51 | partial |
| 07 | `naval.md` | done | 47 / 47 | 104 | yes |
| 08 | `graphics-render.md` | done | 29 / 29 | 109 | yes |
| 09 | `world.md` | done | 26 / 26 | 59 | partial |
| 10 | `ship.md` | done | 25 / 25 | 67 | yes |
| 11 | `audio.md` | done | 24 / 24 | 85 | yes |
| 12 | `crowd.md` | done | 17 / 17 | 47 | yes |
| 13 | `entity.md` | done | 19 / 15 | 50 | yes |
| 14 | `behavior-ai.md` | done | 15 / 15 | 56 | yes |
| 15 | `fx-particles.md` | done | 14 / 14 | 45 | yes |
| 16 | `human.md` | done | 14 / 14 | 23 | yes |
| 17 | `physics-collision.md` | done | 9 / 9 | 36 | yes |
| 18 | `character.md` | done | 9 / 9 | 31 | yes |
| 19 | `net-mp.md` | done | 8 / 8 | 28 | yes |
| 20 | `forge-streaming.md` | done | 5 / 5 | 20 | yes |
| 21 | `other.md` | in progress | 5 / 1483 | 20 | partial |
| 22 | `component.md` | done | 2 / 1 | 8 | partial |
| 23 | `camera.md` | in progress | 10 / 74 | 32 | yes |

### 01 -- Action/Anim (in progress, 36/180)

- `Action*` classes are **not** executable statechart nodes: every table read is a 25-slot table on unnamed base `0x01E62558`, and wave 1's "14 slots" was a `vt.py` truncation artefact (01-action-anim.md ACTION_ANIM-022..023).
- Only slot 22 = Execute and slot 23 = Revert touch world state; slots 18-21 are shared accessors for two named entity references and slot 15 is their validity predicate (01-action-anim.md ACTION_ANIM-002, ..024).
- Base ctor `FUN_006c80d0` stores the strings `Target Entity` (+0x14) and `Entity2` (+0x18): an action is a serialised parameter blob with two entity handles plus a numeric payload (01-action-anim.md ACTION_ANIM-002, ..004..005).
- Objects are created from a reflected type descriptor via `FUN_00a38120`, so an action is clone/compare-able across the save or network boundary (01-action-anim.md ACTION_ANIM-009).
- Measured exceptions to 25 slots: `ActionCinematicLookAt` is 26, and some actions derive from intermediate base `0x01E56FF8` (01-action-anim.md ACTION_ANIM-038..039).
- Four Execute paths are proven: icon insertion, watercraft anchoring, animation-set assignment, camera override install/uninstall (01-action-anim.md ACTION_ANIM-025..028).

### 02 -- UI/HUD (in progress) -- **no summary yet**; read count not stated in the status line (138-class inventory, 63 claims)

- `DAT_02AC1FBC` is drained only by `FUN_0043a360`, which destroys each entry through vtable slot 0 with argument 0 and zeroes the count; `FUN_0043bbe0` is the frame pump (02-ui-hud.md UI_HUD-042..043).
- Delivery is separate: `FUN_00796370` registers an `{interface, self, callback}` record and `FUN_00796470` walks the event's type-id chain calling interface slot 1 (02-ui-hud.md UI_HUD-044..045).
- FireComponent message layout: id at +8, arguments at +0xC/+0x10, inline payload at +0x14, byte at +0x18 (02-ui-hud.md UI_HUD-050).
- The wave-3 claim that vtables above `0x026BDA00` are unreadable is withdrawn (02-ui-hud.md UI_HUD-015; CORRECTIONS C-001).

### 03 -- Mission/Domino (in progress, 15/89)

- A Domino script is a graph of nodes whose vtables come in 12- or 13-slot interface blocks: slot 0 dtor, slot 2 deserialise, slot 3 clone, slot 4 evaluate, slot 8 enumerate children (03-mission-domino.md MISSION_DOMINO-021..022).
- Two child-storage schemes coexist: the older condition base `0x01E58900` keeps a flat element-pointer array at +0x08 with a u16 count at +0x0E, while `DominoAndCondition` keeps exactly two refcounted children at +0x10/+0x14 (03-mission-domino.md MISSION_DOMINO-004, ..022).
- Evaluation takes a context struct, not a value: operands by index (+0x1C array stride 0x18, +0x20 pointer array, +0x26 count), one boolean result, sticky error byte at +0x0C (03-mission-domino.md MISSION_DOMINO-020).
- `DominoPort` is a 0x24-byte record embedded four times at +0x40/+0x64/+0x88/+0xAC, each paired with a serialised reference to another port (class id `0x49BA9EDD`) (03-mission-domino.md MISSION_DOMINO-023..024).
- A script is referenced, not embedded (sub-script +0x40, ref +0x1C, class id `0xE802B9DA` absent from the class map) and `DominoScriptInstance` refuses to validate without one (03-mission-domino.md MISSION_DOMINO-033, ..048..049).

### 04 -- Gameplay/FSM (done, 17/17)

- `GameplayCoordinatorManager` (`0x01E42330`, 28 slots) is a process singleton: slot 14 stores `this` into `DAT_02abe8b8`, read back by `FUN_00422b50` (04-gameplay-fsm.md GAMEPLAY_FSM-002).
- It is an entity registry, not a state machine: eleven `(ptr,u16 count)` arrays from +0x8 to +0x58, and the AI task-graph node `Ai::CoordinatorUpdate` calls callbacks instead of a tick method (04-gameplay-fsm.md GAMEPLAY_FSM-006, ..020..021).
- Per-entity dispatch is by type dword at +4 (types 1/3/5/6/7); type 7 calls a stored function pointer at +0x64 (04-gameplay-fsm.md GAMEPLAY_FSM-004).
- There is no generic `Statechart::Tick`: each authored chart is compiled into its own class (10 heads, all id `63CDD027`, 13-slot base `0x025A50CC`), created only by `FUN_005a6dc0` (04-gameplay-fsm.md GAMEPLAY_FSM-037..039).
- Runtime instance state is an event ring at +0x4c, drained by `FUN_00a00e30` and dispatched by `FUN_00a00470`: guard at entry+8, action at entry+0xc, target via node+0x48 (04-gameplay-fsm.md GAMEPLAY_FSM-040, ..044).
- A runtime "state" is a 0x10-byte `{vtable, owner, p3, p2}` record adding only slots 8/9 to an 11-slot shared core (04-gameplay-fsm.md GAMEPLAY_FSM-045..048).

### 05 -- AI/Navigation (in progress) -- **no summary yet**; read count not stated (55-class inventory, 49 claims)

- Conditions are trees: `AIConditionContainer` (two arrays +0x04/+0x0c plus two named entity slots), `AIEntityDescriptorCondition` (conjunction of negated descriptor tests), `AIEntityDescriptorCouplingCondition` (AND of exactly two) (05-ai-navigation.md AI_NAVIGATION-017, ..023, ..025..026).
- The three concrete 26-slot condition classes (`AIEntityGroupStatusCondition`, `AIFightCondition`, `AILockCondition`) share one 26-slot base whose slot 23 `FUN_004168D0` hands out the current target descriptor (05-ai-navigation.md AI_NAVIGATION-049).
- `AILockCondition` is the concrete "AI is locked into an animation" gate: shared `AILock` valid, enabled (bit0 of +0x08) and its clip list (+0x0c, u16 count +0x12) empty or non-empty by mode (05-ai-navigation.md AI_NAVIGATION-036).
- `AIActor+0x04` holds the vptr of an embedded sub-object, which resolved the conflicting readings of that field (05-ai-navigation.md AI_NAVIGATION-048); the 14-slot `AISerializedManager` base is layout-identity only (05-ai-navigation.md AI_NAVIGATION-031).

### 06 -- Animation/Skeleton (in progress, 23/52 class blocks) -- **no summary yet** -- 23 classes read

- The attack/interaction classes derive from one small common base whose ctor installs unnamed table `0x026CE3F8` (dtor `FUN_014ecbb0`), with intrusive refcounted members on sentinel `&DAT_04dd5f8c`; clone reduces to `FUN_00a38120(desc)` + base copy + N fields (06-animation-skeleton.md class notes).
- All 52 class records were dumped as a third independent check of E1's layout: name `+0x00`, id `+0x08`, size `+0x0C`, factory `+0x24` off the name pointer (ENGINE-FACTS E1 addendum).
- This bucket produced the E3 blind spot: `AnimalJumpAttackEntry` measured 27 slots, truth 10 (`0x026CF140` has its own ctor `FUN_014f61f0` plus Clone) (ENGINE-FACTS E3).
- Class-record `rec+0x04` is not the class id here (`AnimalAI 0x516CC959`, `AnimalJumpAttackEntry 0x471C5DAB`, two classes sharing `0x47C0C658`); candidate base/parent hash, UNVERIFIED (06-animation-skeleton.md ANIMATION_SKELETON-033).

### 07 -- Naval (in progress, 20/47)

- The bucket is dominated by AnvilNext reflection data objects, not simulation code: nine of the first ten share slot 0 dtor, slot 1 `ManagedObject` init `0x009F0AB0`, slot 2 stream Read, slot 3 Clone (07-naval.md NAVAL-004, ..008, ..011, ..014, ..017, ..021, ..028, ..032).
- One shared empty singleton blob `&DAT_04DD5F8C` initialises every refcounted member; members are copy-on-write with the count inside the blob (07-naval.md NAVAL-008, ..018, ..023).
- `NavalShip` (80 slots) is a serialised ship definition, not the runtime actor: no tick, no world transform (07-naval.md NAVAL-021..023).
- `NavalManager` is a >=0x1BD4-byte aggregate (eight hash packs +0xB0..+0xCC, embedded `NavalMeshStruct` +0x194, 0xD0-stride array +0x1000); slot count 25 vs 26 unproven (07-naval.md NAVAL-024..027).
- `NavalUniverseManager` is a process singleton via `DAT_04E3D9D0` holding thirteen parallel 4-byte arrays (07-naval.md NAVAL-028..030).
- The boarding family is definition data, not the resolver: positions, a 12-slot data base with three loaded subclasses, and a >=0x804-byte settings blob whose Read is the bucket's largest deserialiser at 815 lines (07-naval.md NAVAL-050..054).

### 08 -- Graphics/Render (provisional, 20/29) -- summary carries **no claim ids**; table is GRAPHICS_RENDER-001..074

- Two parallel "polymorphic value object" families: `GraphicObject` (`0x02595350`, 24 slots, minimal: vfptr, u32 +0x0C, byte +0x10, descriptor seam at slot 5) and `Visual` (`0x01E7F568`, >=48 slots, the renderable base with a refcounted handle tagged `0xEC6AC357`).
- The serialisable value-object family has dtor 0 / stream hook 1 / reset 2 / clone 3 / descriptor getter 5 / constant-0 6; nine of the ten classes read in that wave are that shape.
- Clone slot 3 is always `FUN_00a38120(<descriptor global>, this)` and that global is the pointer slot 5 returns, so slot 5 is the reflection type seam (10/10, decompiled and disassembled).
- Class record verified functionally through `FUN_00a38120`: `+0x18` size, `+0x30` ctor, `+0x58` alignment byte, `+0x0C` name, `+0x14` id -- 10/10 exact, an independent cross-check of E1.
- Shader-graph nodes all evaluate through `[child_vptr + 0x1C]` from a member holding a polymorphic child: the stable hook point for the expression graph.
- (08-graphics-render.md GRAPHICS_RENDER-001..074 claim table; caveat: the summary text itself carries no per-sentence ids.)

### 09 -- World (done, 26/26, final)

- The bucket is four unrelated clusters sharing the name, not one system (09-world.md WORLD-046..059).
- Ambiance is a serialised lookup table, not a renderer: a 4x`u16` key into a growable cell table at +0x20, a parallel intern table to 0x10-byte records, and a rebuild pass refilling 0x400-byte buffers gated on bit 1 of +0x60 (09-world.md WORLD-004..006).
- `WorldAmbiance` embeds the `WorldFog` parameter block; fog is 13 scalars, two float4s and two handle arrays (09-world.md WORLD-026..029).
- Space conversion (`WorldToScreen`, `WorldToLocalTransform`, `WorldToParentPosition`, `WorldToParentRotation` plus four non-`World` siblings) is one 17-slot operator-node family with a 0x0c-byte base and 2-3 accessor members; the maths is not here (09-world.md WORLD-024..025, ..046..047, ..049..050).
- Containers are separate small managers: `WorldDataLayerManager` (0x14-stride layer array), `WorldEntityGroup` (18-dword block + 16-byte vector), `WorldTagRules` (two rule tables + four typed handles), `WorldPortalManager` (nearest-portal query only) (09-world.md WORLD-014, ..035..038, ..045).
- Seven `WorldUpgrade*` classes are pure reflection data -- no world pointer, no back-pointer -- sharing one type table and built by `FUN_00a38120` (09-world.md WORLD-048, ..051..059).

### 10 -- Ship (done, 25/25)

- ~25 reflected parameter/event objects plus a few runtime components; the reflection trio (slot 02 read / 03 clone / 05 pool descriptor) appears wherever those slots are non-empty (10-ship.md SHIP-040, ..044, ..046, ..051, ..053, ..055).
- `ShipPhysicComponent` is the real simulation object and the biggest table: 128 slots, >=0x5c4 bytes, twelve 4x4 identity matrices, defaults for 9.81, a 50/150 pair and 1028.0 (10-ship.md SHIP-029..031).
- Its tuning is not inline: +0x278 references `ShipPhysicSettings` (hash `0xf2f5bd2a`), a flat multi-hundred-byte float block (10-ship.md SHIP-032, ..035..037).
- Cannon banks split the same way: `ShipCannonBankComponent` is a 44-slot wrapper with one id (+0x0c) and one settings sub-object (+0x24) (10-ship.md SHIP-064..065, ..009, ..011).
- Navigation logic is only a lazily latched stamp (+0xb4 with latch byte +0x70) and a bitmap flag query; `ShipAI` has no tick of its own and is driven from outside (10-ship.md SHIP-001..003, ..039).
- Conflict and leash behaviour is data: `ShipConflictLoopCondition` compares one u32 against `*(*(entity+0x8f4)+0x1cc)`; `ShipLeash` pulls four 2D homes from the owning ship entity (10-ship.md SHIP-022..023, ..025).

### 11 -- Audio (in progress, 20/24)

- Reflection-record classes, not a mixer: `{slot0 dtor, slot1/slot4 shared ret-4 stub FUN_01243a70, slot2 read, slot3 clone, slot5 descriptor getter, slot6 xor eax,eax}` -- E5's trio plus two stubs (11-audio.md AUDIO-056..067).
- They are allocated by the reflection factory with the same global the slot-5 getter returns, and their constructors have zero static callers (11-audio.md AUDIO-059, ..063).
- `.rdata` packs these 10-slot tables back to back, which is what broke `vt.py`'s length walk (11-audio.md AUDIO-027; ENGINE-FACTS E3b).
- Two event roots: `AudioBaseEvent` (`0x01E53068`, ctor `FUN_00756120`, three serialised members) and the `AIAction` base `0x01e62558` (11-audio.md AUDIO-001..004, ..020).
- Sound events carry handles, not samples (11-audio.md AUDIO-020..027).
- The bucket supplied the decisive length test: descriptor getter in slot[5], `xor eax,eax` in slot[6] (11-audio.md AUDIO-027, ..041, ..048, ..056, ..065).

### 12 -- Crowd (done, 17/17)

- Four layers: data/parameter classes using the E5 trio; a selector; the density grid; and the life/station configuration (12-crowd.md CROWD-020..023, ..031..040).
- Every data class is authored in level/world data and created only from its own clone slot: no `new`, no spawner, no free-list anywhere in the subsystem; clone allocates through `FUN_00a38120(descriptor, 0)` (12-crowd.md CROWD-011, ..020, ..034, ..037).
- There is no tick slot in any class of the bucket; slot[07] is a synchronous fan-out that calls element vtable `+0x1c` (12-crowd.md CROWD-023, ..031, ..033, ..038, ..040).
- Several classes embed the same delegate sub-object (vtable `0x0272888C`) with owner back-pointer plus callback, instead of a separate listener class (12-crowd.md CROWD-017).
- Class ids are `crc32(name)`, verified 17/17 here -- the origin of E7, including the `PlayerProgressionCharacterData` / `0xa288e89f` check (12-crowd.md CROWD-019).

### 13 -- Entity (done, 15/15)

- `Entity` is the scene-graph node: 4x4 transform +0x10, flag words +0x50/+0x54, child array +0x60 with u16 count +0x66, parent handle +0x68, refcount +0xD0, owning-group back-pointer +0x58 (13-entity.md ENTITY-001..004, ..031).
- `EntityGroup` (`0x1E4A128`) is an `Entity` subclass, not a sibling table: its ctor calls `FUN_0052a4a0` then installs its own table (13-entity.md ENTITY-029, ..032, ..050).
- The group owns entities in an array at +0x140 (count +0x146, ownership flags +0x144) and constructs each through the reflection factory `FUN_009fc0b0(0x984415E, ...)`; it does not `new` them (13-entity.md ENTITY-030..031).
- `EntitySpawnedActor` derives from `EntityActor`, keeps +0x30 and adds its own `Entity` at +0x34 (13-entity.md ENTITY-042..043).
- Entity's own base ctor `FUN_00637ab0` installs unregistered table `0x1E5AC20`; naming that base class is the only loose end (13-entity.md ENTITY-050).

### 14 -- Behavior/AI (done, 15/15)

- Two unrelated families grouped only by name: `MapIconBehavior*` (a polymorphic "what does this icon do" object, 26-95 slots) and the behaviour clips/trackers (14-behavior-ai.md BEHAVIOR_AI-043..056).
- `MapIconBehavior` (`0x027163D8`) is a stand-alone 26-slot root whose only member is a 4-byte field at +0x04; twelve of its 26 slots are literal no-op stubs.
- Every concrete subclass overrides the same four slots: 2 deserialise, 3 clone, 5 class descriptor, 7 reflection teardown (only `WorldGate` adds slots 26 and 28).
- Slot 5 is a 7-byte `mov eax,[global]; ret` returning the class descriptor, and slot 3's clone feeds the same global to `FUN_00a38120`; the descriptor is `{+0x18 size, +0x30 ctor}` -- an independent confirmation of E1 from the behaviour side.
- `MapIconBehaviorFastTravel` is a 95-slot slab ending at `0x026F6F94` (14-behavior-ai.md BEHAVIOR_AI-056).

### 15 -- FX/Particles (done, 14/14)

- Serialisable data records plus thin operator wrappers: seven of fourteen classes expose the identical record API (dtor 0, no-op 1, deserialise 2, clone 3, no-op 4, descriptor 5/6, clear 7) (15-fx-particles.md FX_PARTICLES-043).
- Every record is created through a per-class factory table handed to `FUN_00a38120` by its own clone; none has a named static instantiator (15-fx-particles.md FX_PARTICLES-019, ..026, ..030, ..043).
- Wire form is a sequence of length-checked groups: `FUN_009f0990` aborts on a short stream; scalars read in place, sub-objects and asset references rebuilt by class id.
- `FxOperator`'s own record is only 5 bytes, and nothing in its slots decrements a lifetime or walks a next-pointer: the chain/expire model is not proven (15-fx-particles.md FX_PARTICLES-008).
- `ParticleSystem`'s table tail is unresolved: 48 slots by registry spacing vs 53 by raw walk (15-fx-particles.md FX_PARTICLES-031).

### 16 -- Human (done, 14/14)

- The 14 registered `Human*Data` classes are not a behaviour hierarchy: twelve are tiny type-registered blocks -- eleven are 8 bytes (+0x00 vptr, +0x04 one serialised u32) and `HumanSwimData` is 12 -- all with the same 8-slot table (16-human.md HUMAN-009..012, ..018..020).
- All twelve are built by the Human ctor (16-human.md HUMAN-009..012).
- The other two differ: `HumanFXPack` is 14 slots, `ManagedObject`-derived, with 178 reflected fields at +0x08..+0x800 (16-human.md HUMAN-018..021).
- The Human-side machinery only deserialises/clones/destroys; no consumer of the serialised u32 was found in the bucket (16-human.md HUMAN-022..023).

### 17 -- Physics/Collision (done, 9/9)

- A thin game-side wrapper over Havok 2011_3_1 "Tango" (hkp): the strings `World\hkpWorld.cpp` and `hkpStaticCompoundShape.cpp` are in the image (17-physics-collision.md PHYSICS_COLLISION-023).
- The workspace's world object at +0x88 is a 0xe0-byte Havok world wrapper (vtable `0x01E58508`); entity membership is a hash set keyed on the entity pointer (receiver+0x98 array, u16 index +0x9e) (17-physics-collision.md PHYSICS_COLLISION-023).
- Three layers: data/property objects (`RigidBody` 8 slots, `PhysicStats` 8, `CollisionRatioModifier` 21, `FreeRoamingCollisionModifier` 21, `CSCollision` 2), the components, and the workspace (17-physics-collision.md PHYSICS_COLLISION-001..036).
- `RigidBody` is embedded by value in `RigidBodyComponent` at +0xa0, proven by `lea ecx,[esi+0xa0]` before both ctor and dtor (ENGINE-FACTS E9; 17-physics-collision.md PHYSICS_COLLISION-001..036).
- Residual: the `hkpWorld::stepSimulation` caller is not in the bucket (17-physics-collision.md open questions).

### 18 -- Character (done, 9/9) -- summary carries **no claim ids**; table is CHARACTER-001..031

- Not one system: the nine classes fall into three unrelated families the registry happened to name "Character*".
- `CharacterController` is a transform/locomotion driver component (100 slots, ctor `FUN_007c0420`) keeping two local vec3 offsets (+0x40, +0x50) with per-offset lerp endpoint pairs +0xD0/+0xE0 and +0x550/+0x560.
- It interpolates them every tick (slot 45 `FUN_007c9970`) against a normalised ramp from `FUN_00408e40`, and raises dirty byte +0x53D when the result differs from the last pushed value by more than 0.0005.
- Slot 29 `FUN_007c88c0` does the node push: reads accumulated vec3 +0xA0, scene node +0x510, scale +0x51C, shaping floats +0x70/+0x74, then writes the scene node's local transform.
- (18-character.md CHARACTER-001..031 claim table; caveat: the summary text itself carries no per-sentence ids.)

### 19 -- Net/MP (done, 8/8)

- All 8 classes are first-class entries of the reflection/class registry, each with a 0x34-byte record carrying name, id, exact instance size and factory: not stripped dead code (19-net-mp.md NET_MP-001).
- The reflection root every object registers with is `ManagedObject` (id `0xBB96607D`) via vtable slot 1 (19-net-mp.md NET_MP-025).
- Three engine families: three `OnlineEvent` subclasses (queued engine events), two `UniverseComponent`/`MandatoryUniverseComponent` subclasses, and the rest (19-net-mp.md NET_MP-005..008).
- The three `OnlineEvent` classes each have a spawn helper pushing onto `DAT_02AC1FBC` -- one half of E10 (19-net-mp.md NET_MP-005..008; ENGINE-FACTS E10).
- Supplied the record-base offsets that settled E1 (`name+0x0C, kind+0x10, id+0x14, size+0x18, factory+0x30`) (ENGINE-FACTS E1).

### 20 -- Forge/Streaming (done, 5/5)

- All five are reflected/serialised objects registered by the single registrar `FUN_0058AAC0` (`part_00017.c:21888-23936`, 1,823 descriptor pointers): the origin of E1 (20-forge-streaming.md FORGE_STREAMING-015, ..018..019).
- `StreamableObject` (`0x01E63C98`, 8 slots, instance size 0x60) is the base class of the streamed-asset family: three inline dynamic arrays, one refcounted pointer, three 0x14-byte embedded polymorphic containers, u32 context id at +0x5C (20-forge-streaming.md FORGE_STREAMING-012..013).
- Its whole virtual set is lifecycle plumbing (dtor, no-op, Deserialize, Clone and so on) (20-forge-streaming.md FORGE_STREAMING-012).
- This bucket proved every ctor in a reflected family has 0 static callers (20-forge-streaming.md FORGE_STREAMING-015..019; ENGINE-FACTS E1).
- Internal disagreement: `vt_slots.tsv` says 19 slots for `CinematicStreamingOperator`, `vt.py` verified 7; unresolved, and the 7 may be an under-count (20-forge-streaming.md open questions).

### 21 -- Other (in progress, 5/1483, triage level)

- "Other" is not a subsystem: 1,483 unclaimed polymorphic classes in 41 name-morphology families, 27 with >=15 classes (21-other.md OTHER-001..002).
- Two thirds is framework, not content: `*Operator` 153, `*Component` 100, `*Data/*Params/*Settings` 89, `*Event` 59, `*Condition` 50, `*Action` 24; content-shaped are the behaviour nodes (`CL*` 60, `Activity*` 25, `Gc*` 45) and 68 map markers (21-other.md OTHER-001..002).
- The engine half is instantiated by one function, `FUN_0047f950` (`Engine_Bootstrap_InitSubsystems`), which emits the `::Engine::Init` marker and creates ~30 managers in fixed order (21-other.md summary item 3, which attaches no claim id; the census claims are OTHER-001..002).
- Six name bindings in the census are bogus and need re-derivation (21-other.md OTHER-003).
- `Spawn*Params` is config-only as far as read (21-other.md OTHER-020).

### 22 -- Component (done, 1/1) -- **no summary yet** -- 1 class read (two `ComponentCondition` class blocks, 8 claims)

- Only `ComponentCondition` is in scope; the bucket's inventory is a single class name (22-component.md COMPONENT-001..008).
- The summary section is still the template placeholder, so nothing in it is citable as a finding.

### 23 -- Camera / Cinematic (in progress, 10/74)

- Not one hierarchy but two, and vtable addresses alone do not separate them (23-camera.md CAMERA-001..032).
- The runtime camera rooted at `Camera2` (`0x01E40298`, 46 slots) is hand-built: it has no class record at all (23-camera.md CAMERA-011).
- Its ctor `FUN_0041c2a0` initialises >=0x1E0 bytes: two vec4 poses +0x10/+0x20, blend weights +0x50/+0x54/+0x58, vector +0x48 (u16 count +0x4E), lazy 0x1A0-byte state object +0x68, embedded sub-object +0x88, time-source block +0x1C0..+0x1D8 (23-camera.md CAMERA-003, ..032).
- The vtable is the whole camera API: slot 22 = get pose, slots 15/16 = lazy-init and reset, slot 43 = push FOV/depth (23-camera.md CAMERA-004).
- Everything else is class-record-bearing parameter/policy objects keyed by base ids, several with no descriptor yet (23-camera.md open questions).
- `vt.py` boundary candidates were wrong or incomplete in 5 of 10 classes here, consistent with E3's "no automatic rule" (23-camera.md open questions; ENGINE-FACTS E3).

---

## 3. Cross-cutting mechanisms (E1-E10, restated)

| id | mechanism | evidence anchor |
|---|---|---|
| E1 | Creation is reflection-based: `FUN_0058AAC0` registers ~1,800 class records, `FUN_00a38120(descriptor, 0)` allocates and constructs. Every ctor in a reflected family has 0 static callers -- not dead code. Offsets settle as `name+0x0C, kind+0x10, id+0x14, size+0x18, factory+0x30` from the record base; Forge's `+0x0C`/`+0x24` are the same record anchored at the name pointer. | `20-forge-streaming.md`, `12-crowd.md`, `06-animation-skeleton.md` (52 records) |
| E1b | The descriptor table is a registry insert, not a factory: `FUN_00a3f4c0` inserts attribute entries into a registry and has 9 callers incl. `FUN_0058AAC0`; nothing on that path allocates. | `12-crowd.md` CROWD-021 |
| E2 | Vtable dispatch (`[reg+0xNN]`) leaves no call edge; ownership is found by scanning for `&PTR_FUN_<addr>` (`tools/who.py`), validated on `Entity` `0x01E4CE90` -> `FUN_0052a4a0`. | `13-entity.md` pilot |
| E3 | Vtable lengths have no automatic rule. A length is settled only by the next head whose own slot 0 stores it, plus the record's instance size. Blind spot: an inherited base dtor makes the walk over-read (`AnimalJumpAttackEntry` 27 vs truth 10); second instance `AILockCondition` 64 vs truth 26. | `06-animation-skeleton.md`, `05-ai-navigation.md` |
| E3b | Reflection-record families pack 8-10-slot tables back to back sharing one slot-0 dtor, so `vt.py slots=` over-reads: `SoundRTPC` 80->10, `SoundPlayClip` 49->37, `SoundWeaponsEvent` 120->10. Decisive static test: descriptor getter in slot[5] plus `xor eax,eax` in slot[6]. 11 of 14 lengths then matched hand verification. | `11-audio.md` AUDIO-027, ..041, ..048, ..056, ..065 |
| E4 | The corpus has holes: 1,704 vtable slot targets are real functions absent from the index, 680 referenced by 2+ tables (`data/vt_gap_functions.tsv`, `tools/gaps.py`). "Not in corpus" must never be written as "thunk/import"; recover with `bf-coop\tools\bdis.py`. | `06-animation-skeleton.md` (`FUN_006D3750`), `23-camera.md` |
| E5 | The reflection/stream family serialises through `slot[02]` read, `slot[03]` clone, `slot[05]` type descriptor. | `12-crowd.md`, `20-forge-streaming.md` |
| E6 | Section layout: `.text` `0x00401000` (raw-backed), `.rdata` `0x01E3A000` (vtables, raw-backed, no BSS tail), `.data` `0x02743000` raw-backed only to VA `0x02ABDA00`, `.shared` `0x04E42000`. Header fields are RVAs -- add `0x400000`. Only zero-filled region: `.data` above `0x02ABDA00`. | `CORRECTIONS.md` C-001 |
| E7 | Class ids are exactly `crc32(name)`: 2,380/2,380 named rows match. Of 866 `name=?` rows, 727 carry id 0 (not class entries) and 139 are genuinely unnamed tables, so affected bucket counts are "vtable rows", not classes. The `name=` field is hash-verified and trustworthy; the `str@+off` payload beside a table can be junk. | `12-crowd.md` CROWD-019, `tools/namecheck.py` |
| E8 | Entity-AI contract: `entity+0xa0` = `AIActivity*`, `entity+0xac` = `AICondition*`, both proven by engine failure strings; `AIActivityOperator` slot 16 steps `vt[17]` -> `vt[15]`. The only entity-relative "what is this NPC doing" handle pair found so far. | `05-ai-navigation.md` wave 3 |
| E9 | Physics is Havok 2011_3_1 behind a thin wrapper: `PhysicWorkspace` owns a 0xe0-byte Havok world at +0x88 (vtable `0x01E58508`), listener proxy +0x90 wired to world +0xd0, context +0x8c from `*(owner+0x7f4)`, chain +0xa4; `RigidBody` is 8 slots embedded in `RigidBodyComponent` at +0xa0, transform +0x10, refcounted shape +0x50 (tag `0x5a5d1303`). | `17-physics-collision.md` (9/9, 36 claims) |
| E10 | `DAT_02AC1FBC` (+`DAT_02AC1FC0` count/capacity) is one global event vector shared by UI and Online events, filled by a run of near-identical spawners. Correction: it is a deferred-destruction list, not a dispatch queue -- `FUN_0043a360` destroys each element via vtable slot 0 with arg 0 and zeroes the count, and its only caller `FUN_0043bbe0` has no static callers. Delivery is separate: `FUN_00796370` registers `{interface, self, callback}`, `FUN_00796470` calls interface slot 1 per delegate. | `19-net-mp.md`, `02-ui-hud.md` UI_HUD-042..045 |

---

## 4. Open questions that block modding

Deduplicated from the journals' "Open questions" sections; the journal in parentheses is the origin.

1. **Nothing has a static call edge to its driver.** The per-frame owner is unknown for: the UI frame pump `FUN_0043bbe0` (`02-ui-hud.md`), the `Camera2` family (`23-camera.md`), `StreamableObject` slots 2/7 (`20-forge-streaming.md`), `hkpWorld::stepSimulation` (`17-physics-collision.md`), and the creation of `NavalManager`/`NavalUniverseManager`/`NavalConvoyManager` (`07-naval.md`). Biggest blocker for any per-frame mod.
2. **The statechart event enqueue is unfound.** Drain is `FUN_00a00e30`, but no corpus function increments the ring count at `(chart+0x4c)+4`; the only 16-byte-record builder is a test (`04-gameplay-fsm.md`). Blocks driving missions/charts from code.
3. **Who calls the clone slot.** Creation is clone-only in Crowd and reflection-only in Forge/Audio, but the caller of clone and any instance reuse is unproven (`12-crowd.md`, `20-forge-streaming.md`, `11-audio.md`). Blocks spawning anything at runtime.
4. **Entity-component attach and back-pointers.** The write site of `PhysicComponent+0x08`/`RigidBodyComponent+0x08` is in no decompiled function (`17-physics-collision.md`); `EntityQuery` has no observed caller (`13-entity.md`). Blocks attaching a mod-owned component.
5. **Action base member `+0xC` is only ever read.** Slot 15 and `ActionDangerEvent.Execute` read it as a guard; no ctor in 10 read writes it (`01-action-anim.md`). Blocks hand-constructing actions.
6. **Unresolved vtable lengths where slot identity matters:** `ParticleSystem` 48 vs 53 (`15-fx-particles.md`), `CinematicStreamingOperator` 19 vs 7 (`20-forge-streaming.md`), `NavalManager` 25 vs 26 (`07-naval.md`), the `SurfaceRenderingMaster`/`OffscreenRenderingMaster` terminators (`08-graphics-render.md`).
7. **Two length disputes cross buckets, both still live:** `SoundPlayClip` getter-rule 49 vs hand-verified 37 (ENGINE-FACTS E3b vs `11-audio.md` AUDIO-056); `CrowdEntitySelector` getter-rule 8 vs hand-verified 22 because an embedded sub-object fakes an early boundary (ENGINE-FACTS E3b vs `12-crowd.md`).
8. **Unnamed but real classes:** `0x026CF140` has a full class (ctor `FUN_014f61f0` + Clone) and no located record (`06-animation-skeleton.md`); the Domino script-definition id `0xE802B9DA` is absent from the class map (`03-mission-domino.md`). Blocks addressing those objects by name.
9. **Interpretation gaps, not offsets:** how a Domino script is loaded from a forge resource and bound to a Mission (`03-mission-domino.md`); the naval boarding hit/board decision, which is not in the definition classes (`07-naval.md`); the `FxOperator` chain/expire model (`15-fx-particles.md`).

---

## 5. Corrections

- **C-001** -- `UI_HUD-015` (`02-ui-hud.md`): RVA/VA unit error, claim withdrawn; the listed vtables are raw-backed `.rdata` below VA `0x02ABDA00`, and the original `slots=0` came from a `vt.py` `.text`-end bug.
- **C-002** -- `NameError: re` reports (`07-naval.md`, `09-world.md`, `02-ui-hud.md`): a real transient from editing `vt.py` in place mid-fleet; current `vt.py` imports `re` and runs clean, and no journal needs rewriting beyond the pointer line.
- **C-003** -- `SHIP-017` (`10-ship.md`): the length is right (`ShipPhysicComponent` = 128 slots, slot 128 = `0xBEE66666`), the stated cause wrong -- `0x01C9DFE0` is below `.text` end `0x01E39A00`, so nothing truncated; the agent was running a stale `vt.py`.
