# Ship combat / spawn / sync — RE journal (WIP)

Status: IN PROGRESS. Companion to `SHIP-COMBAT-PLAN.md`. Target binary: AC4BFSP.exe (SP) +
AC4BFMP.exe (MP), image base 0x400000, AnvilNext. All addresses are VAs (RVA = VA - 0x400000).

## 0. Tooling

> **Tooling note (2026-10):** IDA Pro 9.3 via the `ida` MCP server is now the preferred tool for new
> analysis (see the project `AGENTS.md`). The Ghidra projects and recipe below still apply to the
> existing pre-analysed projects.

- Ghidra 12.1.4 headless (`C:\Users\Administrator\ghidra\ghidra_12.1.4_PUBLIC\support\analyzeHeadless.bat`).
- Projects: `ghidra-bf4sp\BF4SP` (program `/AC4BFSP.exe`), `ghidra-bf\AC4BFMP` (program `/AC4BFMP.exe`).
- Decompile by address: `DecList.java <targets.txt> <out.txt>` (targets = one hex VA per line).
- AC Rogue (ACC) full decomp `ghidra-acc\acc-decomp\*.c` = structure/logic reference (same engine).

## 1. Ship class / entity vocabulary (string addresses, SP)
- NavalShip 0x2681290, GcLShip 0x26a04d4, GcLShipAbstract 0x26bd290, GameplayShipActor 0x270e2b8,
  AbstractShipPhysicDriver 0x26eed94, GetPlayerShipEntityData 0x26ec43c, GetPlayerShipEntityOperator 0x26ec454.
- Health: ShipHealthData 0x26a7540, ShipHealthCondition 0x2701fac, ActionShipHealth 0x26d7b88,
  GcLNavalHealth 0x268136c, NavalHealthBarComponent 0x26a9c00.
- Events: ShipDamageEvent 0x26a0340, ShipInfoEvent 0x26d1a28 (+Condition 0x268acdc, Seed 0x26d1a14),
  SuperShipInfoEvent 0x26af8a8, SpawnShipInfo 0x26f807c, CannonballHitEvent 0x26c94b4.
- Helm/Sail: HumanShipWheelData 0x268ad68, ActionPlayerTakeShipWheel 0x26ef058, SailManager 0x2686d30,
  SailSettings 0x26ec1ec, ActionSetSailState 0x26d7b9c, WatercraftSail 0x26dedbc, WatercraftMast 0x27261b0.
- Cannon: CannonActor 0x26d4898, CannonFirePattern 0x26814d8, ShipCannonBankComponent 0x271af2c,
  ShipCannonGroupLogic 0x272996c, ShipCannonTargetTracker 0x26c512c.
- Boarding/Sink: GcLBoardingBattle 0x26aa294, ShipBoardingEvent 0x26d1a00, BoardingResolutionEvent 0x26ebe4c, ActionSink 0x26a7824.
- Crew: HumanShipDeckData 0x26d4c90, HumanShipGunnerData 0x270beb8, HumanShipCannonOfficerData 0x270becc,
  HumanShipCannonOperatorData 0x269301c, HumanShipSailingAssistantData 0x2701ff0. Jackdaw 0x268fd10.

## 2. Key SP functions (decoded)
- `FUN_013d2cb0` (0x13d2cb0, 6316B) = the full debug CHEAT MENU. Its "Naval ..." entries name the real handlers:
  - "Naval Sink player ship" -> `FUN_0138e730`
  - "Naval Damage player ship" -> `LAB_013bfb40`
  - "Naval Incapacitate nearby Enemy/Ally ships" -> `FUN_013c86f0` / `FUN_013c8710`
  - "Naval Invisible" -> `FUN_013cb520`; "Naval Crew Mode" -> `FUN_013aa3f0`
  - "Naval Add/Remove Crew" -> `FUN_013c08a0` / `FUN_013c08d0`
  - "Spawn Ship Dude" -> `FUN_013bfa30`
- Ship resolution path (used by all naval cheats):  `ship = [ [ctx+0xC] + 0x5C ] + 0x8F4`, then `FUN_0105b470()`.
- `FUN_0138e730` (sink): resolves ship, then `FUN_01096420(ship)` = **SINK A SHIP**.
- `FUN_013bfa30` (spawn ship dude): resolves ship, `FUN_01082810()` = **spawn ship NPC**, writes type `0x13` to `[out+0xC]`, refcount bump on `[out+0xC8]`.
- `FUN_013c86f0/013c8710` (incapacitate): `FUN_013c1040(ctx, 0|1, 1)` = **incapacitate ship (enemy=0/ally=1)**.
- `FUN_013cb520` (naval invisible): `FUN_00fb3220(ship, 0)` -> toggle flag at **+0x54C**.
- `FUN_013aa3f0` (crew mode): `FUN_0079b6f0(0x7bb9ac89 /*CRC32 class*/, [mgr+0xA8])`.
- `FUN_013c08a0/013c08d0` (add/remove crew): `FUN_0121d180()` = crew manager; remove sets `[crew+8]=1`.
- `FUN_015d5ea0` (860B) = naval-combat TELEMETRY (events SHIPCLOSERANGEKILLED, SHIPTANKKILLED, CBPLAYERFIRED,
  CBPLAYERHITHEAVYCANNON, CBHEAVYCANNONFIRED, ...). Stats struct fields: +0x24 flag, +0x28..+0x3C kill counters,
  +0x50 CBPLAYERFIRED, +0x54/+0x58/+0x5C/+0x60 hit counters, +0x6C/+0x70 mortar, +0x74/+0x78 heavy cannon, +0x134.
  -> This is the hook surface to DETECT a broadside/hit (for relay), not the damage logic itself.
- `FUN_016f1670` = Human sub-component resolver (switch on component id). Offsets (Human+):
  HumanActorContext +0x750/+0x740/+0x744, HumanCarriedBody +0x76C, HumanBehaviorTransition +0x770,
  HumanElevator +0x774, HumanHanging +0x794, **HumanShipRowBoat +0x780**, HumanLockpick +0x798, HumanBoardgame +0x79C.
- `FUN_01045c70` = naval activity type name (PlunderShip/Plantation/SeaPackages/Hunting/Selling/Harpooning/None) — not ship type.
- `FUN_01a4f090` = CannonOperator component register (+0x88).

## 3. MP ship replication (the sync reference — DECODED at registration layer)
- `S2C_ChangeEngineSpeed` (str 0x1396188): handler `FUN_013710e7`; **apply `FUN_0139a238`**; decode `FUN_004c1c36` / `FUN_004ca6c5`.
- `S2C_ResetEngineSpeed` (0x1396170): handler `FUN_0137112c`; **apply `FUN_01399f74`**; decode `LAB_004c1be6` / `FUN_004ca815`.
- `S2C_SetMoveReplicationMode` (0x1396a44): handler `FUN_0136f74c`; **apply `FUN_0139a118`**; decode `FUN_004bfcd3` / `FUN_004ca68d`.
- `FUN_004bf90e` registers move-replication mementos via `FUN_00c2fdfc` (field/memento register) and events via
  `FUN_00c3348c`, ids via `FUN_0122d3a0`. => the engine syncs ship movement by REPLICATING FIELDS (mementos),
  not raw transforms. Only S2C_/C2S_/M2R_/R2M_ exist in MP; NONE in SP (compiled out).

## 4. Human ship-related fields (Scimitar headers, already mapped)
m_IsOnShip bool, m_IsOnShipEntity Handle, m_IsOnOcean bool, m_ExitShipTimer, m_Vehicle Handle,
m_DrivableShipWheel Handle, m_DrivableRowBoatControlPoint Handle, m_HumanShipWheel/SwivelGun/RowBoat/Gunner/
SailingAssistant/CannonOfficer/CustomAction/LookOut/CannonOperator/Deck pointers.
ActorStateIDs: ShipWheel 0x111, ShipRowboat 0x134, Boarding 0x195, ShipSink 0x1D6, NavalRamming 0x1E4,
CannonReload/Mounted/PreFire. CharacterController.m_IsNavalWorld; PhysicComponent.m_AttachToKeyframeShip.

## 5. Open questions / next decompile
1. `FUN_01096420` (sink) — what it does to the ship (HP write? sink state?).
2. `FUN_0105b470` — what manager it returns (ship manager singleton).
3. `FUN_01082810` / `FUN_013bc090` — the actual ship-NPC spawn (spawn request fields).
4. `FUN_013c1040` — incapacitate = set ship HP/state?
5. Ship HP field offset (ShipHealthData layout) — resolve the class descriptor.
6. Ship transform field (for transform sync).
7. MP apply fns FUN_0139a238 / FUN_01399f74 / FUN_0139a118 — what field/state each writes (the exact memento payload).
8. `FUN_00c2fdfc` memento register — the replicated-field list for move replication.

## 6. Batch-3 decoded (2026-10-13)
- FUN_01096420 (sink): piVar1 = FUN_00fb3220(ship,0); calls vtable slot 0x1B4 on it; if result>=0 -> FUN_011fe720().
  => real sink work = FUN_011fe720 (and/or the +0x1B4 method on the ship sub-object).
- FUN_0105b470 (mgr): handleDeref of [arg+0x1674] (Handle), checks sentinel DAT_04dd5f8c. => ship manager holds player-ship Handle at +0x1674.
- FUN_01082810 (spawn ship dude): FUN_00d587f0(); FUN_00418a80(0xdd0,0x10) = alloc 0xdd0-byte spawn request; FUN_015666e0();
  push to global pending list DAT_02ac1fc0 (ptr DAT_02ac1fbc, count in bits16-31). FUN_00ac6580(). type written by caller to [req+0xC]=0x13.
- FUN_013bc090 (spawn fight/follow dude): same, but 0x40-byte request (different spawn kind).
- FUN_013c1040 (incapacitate ships, big): case2 does radius search (FUN_017ff690) then per-ship apply via
  FUN_01b86e40(5,0,ship,0,1,0x23,0,0) and FUN_018bd690(...); fast path FUN_010964f0 / FUN_01096740 (single ship).
- FUN_00fb3220 (ship sub-object getter): container iterate (FUN_0079b5e0/FUN_00525590); returns ship gameplay sub-entity.
- FUN_0079b6f0: returns &DAT_01e3e570 (empty-string global) => it is a CRC32->object resolver stub (0x7bb9ac89 not found at decompile time).
- MP FUN_004c1c36 (ChangeEngineSpeed handler): toggles flag at +0x48 of two objects (DAT_01b083dc + FUN_00b03a5a()),
  calls FUN_00e94793(1,..). => engine-speed change = a STATE FLAG at +0x48, not a transform stream.
- MP FUN_00c2fdfc -> FUN_00c2a66a (memento register); FUN_00c3348c -> FUN_00c3233a (event register).
- MP apply ptrs FUN_0139a238/01399f74/0139a118 are DATA pointers (not function starts); real fns are at *PTR_FUN_*.

## 7. SYNTHESIS — what the static RE establishes (2026-10-13)

### Ship entity + access
- Ships are entities with a "ship gameplay/physics sub-object" via FUN_00fb3220(ship, 0).
- Ship vtable methods used by the game: slot 0x1B4 (a float "sink readiness" gate), 0x14/0x48/0x68/0xC.
- Nearby-ship list: [shipManager+0x3E8] array, stride 0xD0, count u16 @ +0x3EE.
- Player-ship Handle: [shipManager+0x1674] (handleDeref; sentinel 0x04DD5F8C).

### Ship-manager getter (VERIFIED live 2026-10-14)
- NavalManager ClassDescriptor = `*(void**)0x028b168c` (RVA 0x24b168c) = 0x028b6b48; classID `0xAC23FDEE`,
  name "NavalManager" (confirmed via Ghidra read + live probe).
  - NavalManager vtable = 0x02692740; slot[5] GetStaticClassDescriptor = `mov eax,[0x028b168c]; ret` (VA 0x01045830).
  - GetWorldComponentByType (VA 0x718B20) matches on descriptor `+0x2C/+0x2E` = m_RangeInheritance{Min,Max} (NOT the
    class ID). ClassDescriptor layout: +0x0C m_ClassName, +0x10 m_ParentID, +0x14 m_ClassID, +0x2C/+0x2E range.
- `mgr = world->GetWorldComponentByType(*(ClassDescriptor**)0x028b168c)` → NavalManager (live = non-zero).
- `[mgr+0x3E8]` is an array of HANDLE CONTAINERS (stride 0xD0), count u16 @ +0x3EE. Each entry: deref +0x00
  (HandleContainer->m_Object) = the ship ENTITY (vt 0x01E4A128). Live: 10 ships at sea, all vt 0x01E4A128.
  The player's ship is NOT in the list — it's [mgr+0x1674] (a separate handle).
- Ship type enum via FUN_01045cd0 (confirmed name map).
- ALSO: player Human already carries m_IsOnShipEntity / m_Vehicle / m_DrivableShipWheel Handles.

### Ship deep-copy = DEAD END (VERIFIED 2026-10-14)
- `DuplicateShip` (EntityGroup::Duplicate FUN_00503600 + component clone + disable + AddEntity) does NOT produce
  a valid ship. Two distinct crashes:
  - 9 clones at once -> crash in the recursive bone update FUN_004ad990 -> FUN_0075a1f0 -> FUN_005d55c0 (a
    skinned-mesh bone write). `Entity::Duplicate` (FUN_0052a980) copies flags +0x50/+0x54, component array +0x60,
    refs +0x70/+0x78/+0x7c/+0x9c/+0xa0 — but NEVER copies m_GraphicNode (the streamed skeleton).
  - 1 clone -> crash in FUN_005559f0 (a refcounted-array erase), during the rigging/AI component clone
    (rigging clone FUN_0060af90 = memcpy + base clone FUN_01426100; AI clone FUN_005560f0 copies +0xc/+0x1c/+0x24).
- The Jackdaw "ghost" rendered its HULL only (sub-entities @ +0x140 cloned) — it never had the skeleton/masts/sails,
  which is why it "worked". A real NPC ship mirror is NOT achievable by deep-copy; the ship is a composite (base +
  streamed model + skeleton) assembled by the reflection/streaming pipeline, not a flat clone.

### Ship mirror = BLOCKED (all three approaches fail, VERIFIED 2026-10-14)
The ship has TWO transform paths — logic/physics (the naval sim, which the skinned skeleton/masts read) and
render (SetGlobalMatrixInternal 0x00528200). No seam moves both without the sim fighting it:
1. Deep-copy (DuplicateShip) -> crash (skeleton not cloned: FUN_005d55c0 bone write; refcount array FUN_005559f0).
2. Drive-own (disable original + write) -> crash (killing the original's RigidBodyComponent breaks the naval sim FUN_018e33f0).
3. Render-override the original (SetGlobalMatrixInternal, with updatePhysics cleared so the matrix doesn't feed
   physics — verified: FUN_00528200 always writes the matrix via FUN_0063c2d0, then only updates physics when
   updatePhysics!=0) -> no crash, but the HULL follows the override while the MASTS/SAILS (skeleton) follow the
   logic matrix -> "going all over the place then back to spot" (visual mismatch, not sync).
- updatePhysics is arg2 of SetGlobalMatrixInternal @ [esp+0x28] (captured as g_sgmPhysPtr in SgmDetour); the
  matrix (arg1) is @ [esp+0x24], return @ [esp+0x20], this/ECX @ [esp+0x18] (after pushad).
- The skeleton (masts/sails) reads the LOGIC matrix, not the render override; to sync it I'd have to drive the
  logic matrix (which the naval sim overwrites -> flicker). A real ship mirror needs the skeleton cloned/streamed,
  i.e. the reflection/streaming pipeline, not a transform override.

### Ship spawn
- Mechanism = "spawn request": alloc a struct, set a type field, push to a GLOBAL pending list
  (ptr DAT_02AC1FBC, count in DAT_02AC1FC0 bits16-31); the engine's spawn manager drains it each frame.
- Ship-NPC spawn: FUN_01082810 allocs a 0xDD0-byte request; caller sets [req+0xC] = 0x13 (ship dude template).
- Other NPC spawn: FUN_013bc090 allocs a 0x40-byte request (different kind).

### Ship damage / sink / incapacitate
- "Sink" cheat (FUN_01096420) -> FUN_011fe720 = actually DESPAWN the ship entity (null its handle @0x174, vtable destroy).
- Incapacitate nearby enemy/ally (FUN_013c86f0/013c8710) -> FUN_013c1040 -> per-ship FUN_010964f0/FUN_01096740
  (iterate ship list, radius check, then FUN_011fe720 / FUN_011fe630).
- Ship damage/kill EVENT builder = FUN_01b86e40 (maps ship type -> kill type; event type 0x23 = "ship kill");
  dispatch via FUN_018bd690. Telemetry (hits/fires/kills) = FUN_015d5ea0.

### How the ENGINE syncs a ship (the answer, from MP)
- Only 3 ship events exist, ALL MP-only (compiled out of SP): S2C_ChangeEngineSpeed, S2C_ResetEngineSpeed,
  S2C_SetMoveReplicationMode. Apply fns via PTR_FUN_0139a238/01399f74/0139a118.
- ChangeEngineSpeed handler = toggles a STATE FLAG at +0x48 (not a transform stream).
- Move replication is registered as MEMENTOS (FUN_00c2a66a) via FUN_00c2fdfc.
- => The engine syncs a ship by replicating CONTROL STATE (engine speed + move mode), never raw transform.
   This is the Lefebvre "replicate logic, not state" rule, applied to ships.

### Passenger / crew (for passenger mode)
- Human sub-components: HumanShipRowBoat +0x780, HumanShipDeckData (string), m_IsOnShip/m_IsOnShipEntity.
- Crew manager = FUN_0121d180; "Naval Add/Remove Crew" = FUN_013c08a0/013c08d0.
- "Spawn Ship Dude" (FUN_01082810) = the crew/NPC-on-ship spawner.
- PhysicComponent.m_AttachToKeyframeShip (bit) + CharacterController.m_IsNavalWorld = the ship-attach flags.

### STILL UNKNOWN (next step = dynamic confirm)
1. Ship HP field offset (ShipHealthData / ShipHealthCondition / GcLNavalHealth layout) — not yet resolved statically.
2. Ship TRANSFORM field offset (the ship entity matrix, for transform sync).
3. Ship entity vtable value (to fingerprint the ship class like entity-node 0x1E4CE90).
These are fastest confirmed LIVE with an F10 ship probe (resolve ship via Human::m_IsOnShipEntity, dump vt +
scan for a u16 HP field + the matrix). Static paths exist but are slower.

## 8. F10 ship probe — live (2026-10-13)
- Ship entity = handleResolve(h->m_IsOnShipEntity). Fingerprint: ship vtable = **0x01E4A128** (distinct from entity-node 0x1E4CE90).
- Ship transform = same layout as player m_GlobalMatrix: rotation 3x3 @ +0x10..+0x3C (row-major), position xyz @ +0x40/+0x44/+0x48 (w @ +0x4C = 1.0). Confirmed: pos tracked ship movement across 3 presses (-4441.5 -> -4498.8).
- Ship HP NOT in entity header +0x00..+0x100 -> lives in a sub-object (ShipHealthData / GcLNavalHealth component).
- FUN_00fb3220(ship,0) sub-object getter AV'd (0xC0000005): tried __fastcall (flag in DL); should be __thiscall (flag on stack). Fix = __thiscall typedef.
- h->m_Data.m_Vehicle empty; h->m_Data.m_DrivableShipWheel resolved (48ABD840).
- Note: ship header +0x94 = 00000002 (not the Jackdaw type 7; likely faction/class, not ShipType). Ship type likely in the sub-object too.

## 9. Ship HP — class descriptors decoded (2026-10-13)
- Class id = crc32(name) (reflection): ShipHealthData=0x4B426FC9 (size 0x48), GcLNavalHealth=0x62DE8EDD (0x1B0), ShipHealthCondition=0xBC6F9125 (0x40).
- Descriptor layout (name string at [0]): [-0x0C]=ClassInfo ptr, [+0x04]=hash1, [+0x08]=crc32(name)=class id, [+0x0C]=class size.
- ShipHealthData is a MEMBER FIELD (reflection-serialized via FUN_009f55c0(0x4b426fc9, field, ...)) of several classes, embedded at:
    +0x30  (FUN_012e56c0 = PlayerCharacterData)
    +0x74  (FUN_01453950 = PlayerProgressionCharacterData; FUN_014414f0)
    +0xC   (FUN_012d4520), +0xE4 (FUN_012d4ca0), +0x68 (FUN_010b5110)
- HP value inside the 0x48-byte ShipHealthData NOT pinned statically (needs field schema). Runtime ship health
  sub-object is reachable via FUN_00fb3220(ship,0) — which needs the __thiscall fix (flag on stack, not DL).
  To pin the HP: fix FUN_00fb3220 + dump its result, then shoot the ship and diff two F10 dumps.

## 10. Ship HP — LOCATED (live, 2026-10-13, wide dump)
- Ship status sub-object: ship+0x5C (also +0xC0) -> component, vtable 0x01E67CD8.
  Contains 96.0 float @+0x08 (constant on damage = a MAX/base stat, NOT current HP), 0x00250025 (37,37) @+0x2C,
  1000.0 float @+0x78, self-ptr @+0x7C.
- HULL HP (raw points, int): component+0x84 = 0x0DAC (3500) -> 0x0DA6 (3494) after one hit (delta -6).
- HULL HP (percent-style, int): ship entity +0xB8 = 0x5E (94) -> 0x58 (88) (delta -6).
- Also component+0x94 = 0x118 (280) -> 0x117 (279) (delta -1; likely crew/armor, not hull).
- READ PATH: ship = handleResolve(h->m_IsOnShipEntity); hp = *(int*)( *(void**)((char*)ship+0x5C) + 0x84 ).
- ~90% confirmed (one damage event). One more hit would lock it and reveal MAX (for % math).
- FUN_00fb3220(ship,0) still AVs with BOTH __thiscall and __fastcall -> it wants a different 	his; dead end.
- Ship components (from 0x400 walk): +0x5C/+0xC0=status(vt 01E67CD8), +0x78=rigging(vt 01E5870C),
  +0xE8=ship-ctrl(vt 01E4FAB0), +0xF4=?(vt 01E817A0), +0x184=name-tag text(vt 02595040),
  +0x278/+0x288/+0x298=grid-cells(vt 01E5CDC4), +0x28C/+0x29C=nav cells(vt 01E7FF38).

## 10b. Ship HP — CONFIRMED with 3rd data point (2026-10-13)
- component(ship+0x5C, vt 0x01E67CD8)+0x84: 3500 -> 3494 (hit, -6) -> 3853 (repair, +359). DOWN on damage, UP on repair => hull HP confirmed.
- entity+0xB8 (%-style mirror): 94 -> 88 -> 120 (same down/up shape).
- component+0x94: 280 -> 279 -> 298 (secondary stat, likely crew/armor).
- READ PATH (final): ship = handleResolve(h->m_IsOnShipEntity); stat = *(void**)(ship+0x5C); hull = *(int*)(stat+0x84).
- Note: ship+0x5C == ship+0xC0 (same status object referenced twice).

## A-progress (ship spawn) — 2026-10-13
- Ship spawn request = 0xDD0-byte struct, vtable PTR_FUN_026d423c, TYPE field @ +0xC (0x13 = "ship dude").
  Init = FUN_015666e0. Pushed to a global list DAT_02AC1FBC (ptr) / DAT_02AC1FC0 (count<<16|cap), under a
  critical section (FUN_00d587f0 enter / FUN_00ac6580 leave).
- "Dude" spawn request = 0x40-byte struct, vtable PTR_FUN_026f6ba0, TYPE @ +0x30 (0=follow, 4=fight). Init FUN_017cd590.
- FUN_01082810 = alloc+push the 0xDD0 ship request (returns req ptr). FUN_013bc090 = alloc+push 0x40 dude request.
- "Spawn Ship Dude" cheat (FUN_013bfa30) resolves the CURRENT ship first (m_IsOnShipEntity -> [ship+0x8f4] ->
  FUN_0105b470), THEN queues the 0xDD0 request type 0x13, then FUN_01a88ba0/FUN_0128c9b0/FUN_00649fe0 (trigger/crew).
  => type 0x13 is likely a crew/boat-on-ship, NOT a full ship. UNCONFIRMED (needs live F11).
- 0x39B8D0 (SpawningRequest::Spawn, the ambient-crowd spawner the mod hooks) is MID-function (NOFUNC in Ghidra).
- Class-id getters (0x10AC120 etc.) reached via data pointers only (reflection) -> static ship-spawn tracing walls out.
- F11 probe (build B3C3C65D) queued: FUN_01082810 + type 0x13, to see live what spawns. NEXT: user observes.

## B-progress (ship drive) — 2026-10-13
- FUN_0105b470(mgr) = handleDeref([mgr+0x1674]) = the PLAYER SHIP (sentinel 0x04DD5F8C = none).
  The ship manager is reachable; the player ship = handleDeref([shipManager+0x1674]).
- FUN_00fb3220(ship, flag) = ship SUB-OBJECT getter (iterates a container via FUN_0079b5e0/FUN_00525590;
  returns the physics/gameplay sub-object). My probe's calls to it AV'd with BOTH __thiscall and __fastcall —
  because its 	his is NOT the ship entity (it expects the ship manager / a different object). Dead end for now.
- Ship transform WRITE (B1) still untested — needs a live probe (write pos @+0x40, observe snap-back).
- Ship entity components (from F10 wide dump): +0xE8 vt 0x01E4FAB0, +0xF4 vt 0x01E817A0 (drive/physics candidates).

## A3/A4 — ship entity construction (2026-10-13)
- Ship CLASS HIERARCHY (via vtable 0x01E4A128 xrefs):
  - Entity (vt 0x1E4CE90) -> Ship (vt 0x01E4A128, ctor 0x503330) -> DerivedShip (vt 0x1E64680, ctor 0x6DEFA0, dtor 0x6DEFC0).
  - 0x503330 = ship ctor: mov [esi],0x1E4A128, base ctor 0x52A4A0, inits matrix @+0x100..0x130 from global 0x2ABE5A0, array @+0x140, flag @+0x148.
  - 0x4FFE70 = ship "release/re-init" ctor (releases handle @+0x14C, array @+0x140, then jmp base 0x526D90).
- KEY: the ship constructors have NO direct call sites -> invoked via the REFLECTION OBJECT FACTORY (class-id -> descriptor -> ctor). Same wall as before.
- Reflection descriptors (name -> ClassInfo -> size): SpawnShipVehicleParams size 0xA0, SpawnPlayerShipParams 0xA4, SpawnShipParams 0x98, ShipSpawnedActor 0x50, GameplayShipActor 0x44, NavalShip 0x18. ClassInfo holds crc32 ids + packed size/offset pairs (not yet fully decoded).
- CONCLUSION (honest): the full ship is a COMPOSITE (base entity + streamed model + sub-entities/hull/masts + physics), built by a multi-step reflection/streaming pipeline — there is NO single "BuildShip(selector)" analog to Kamzik's BuildEntityWithSelector. The constructor alone yields an EMPTY/invisible ship.

## A-status: what remains to "write" a ship spawn
1. How the ship's VISUAL is built/streamed (the ShipSpawnedActor / GetShipSubEntitiesData pipeline) — load hull/masts/sails/cannons from the forge template.
2. How the physics is attached (AbstractShipPhysicDriver / the +0xE8/+0xF4 components).
3. How to register the ship in the ship list [shipManager+0x3E8] + World::AddEntity.
## Experiment (NOTED FOR LATER, per user)
- Construct the ship entity directly (0x6DEFA0 derived ctor) + World::AddEntity + set ship type, and observe
  whether the engine streams the rest (model/physics) on its own, or yields an invisible/half-built ship.
  Do this AFTER the full-pipeline RE, or if the pipeline RE stalls.

## A — FULL PIPELINE MAP (complete, 2026-10-13)
Ship = composite entity assembled INCREMENTALLY by the reflection object factory. No single spawn function exists.

### Object hierarchy (vtable chain)
- Entity 0x1E4CE90 -> Ship 0x01E4A128 (ctor 0x503330) -> DerivedShip 0x1E64680 (ctor 0x6DEFA0, dtor 0x6DEFC0).
- Ship components (each has base ctor + derived ctor, all via reflection):
  - ship-ctrl   vt 0x01E4FAB0 base-ctor 0x55DC60  -> derived vt 0x1E46778 (ctor 0x49CF90)
  - +0xF4       vt 0x01E817A0 base-ctor 0x8BD6C0  -> factory 0x8BDBF0
  - rigging     vt 0x01E5870C base-ctor 0x6117C0  -> factory 0x615C70
  - status      vt 0x01E67CD8 (ctor ~0x731A90, reached via reflection)
  - grid cells  vt 0x01E5CDC4 ; nav cells vt 0x01E7FF38
  - nested VISUAL ship @ ship+0x1C8 (vt 0x01E4A128, identity local transform = the model root)

### Key facts
- Ship entity constructor (0x503330) makes an EMPTY ship (vtable + matrix + empty arrays) — NO model.
- The VISUAL is a separate nested ship entity (@+0x1C8) + grid/nav cell components, STREAMED from the forge template.
- All constructors are invoked via the reflection object factory (class-id crc32 -> descriptor -> ctor); zero direct "build ship" call sites.
- The only DIRECTLY-reachable spawn is "ship dude" (crew NPC, FUN_01082810 + type 0x13 + ship-context), NOT a ship.
- No "BuildShip"/"ShipBuilder"/"CreateShip" function exists (only PlayerShipAttributesBuilder = ship STATS).

### Conclusion for "write a ship spawn"
There is NO single function to call. Writing a spawn requires re-driving the whole incremental assembly:
  construct base ship (0x503330) -> construct ~8 components (0x55DC60/0x8BD6C0/0x6117C0/...) ->
  build nested visual ship -> trigger MODEL STREAMING (the hardest part, tied to the engine's resource streamer)
  -> attach physics (AbstractShipPhysicDriver) -> register in [shipManager+0x3E8] -> World::AddEntity.
The model-streaming trigger is the one remaining unknown, and it is only answerable DYNAMICALLY
(does the engine stream the model when a ship entity is added, or does it need the SpawnShipParams/streamer call?).
=> This is exactly the "construct + AddEntity" EXPERIMENT (noted for later). The static pipeline RE is complete.
## Experiment RUN (F12) — 2026-10-13
- Build 1CB5BB02. F12 = construct ship entity (ctor 0x503330, __thiscall, zeroed 0x800 buf) + World::AddEntity + SetPosition(player+offset).
- Oracle: [ShipCtor] vt should be 0x01E4A128; USER observes whether hull/masts render (streaming) or entity is invisible/empty.
## Experiment RESULT (F12) — 2026-10-13 — DECISIVE
- Ship ctor (0x503330) WORKS from the mod: entity vt = 0x01E4A128 confirmed (real ship entity constructed).
- World::AddEntity of the half-built ship -> ENGINE CRASH (null physics/components/model in the ship update path).
- CONCLUSION: the model does NOT stream on its own; a half-built ship crashes. NO "construct+AddEntity" shortcut.
  Full ship spawn = the ENTIRE incremental pipeline (base + components + nested visual + physics + streamer +
  ship-list registration), every intermediate state crashes. This is a genuine wall for "real ship sync".
## B1 RESULT (F5 ship-drive test) — 2026-10-13 — DECISIVE
- Writing ship m_GlobalMatrix position (+50 X) SUCCEEDS (no crash) but is OVERWRITTEN next frame by the ship's
  movement simulation (log: press1 wrote -4469.6->-4419.6; press2 before=-4472.4,2592.0 = its SAILING position).
- => ship position is NOT drivable by direct write; the engine's ship physics/navigation owns it.
- Shared-ship ("one drives, other's ship mirrors") needs driving the ship's VELOCITY/propulsion (helm+sails),
  another deep physics integration. Same wall family as spawn (A).
- SEPARATE issue: window lost focus/tab after F5 (windowed-mode/focus hook), not the ship probe.
## B1b RESULT (F5 per-frame hold test) — 2026-10-13
- Per-frame writing of ship m_GlobalMatrix (render transform) does NOT freeze the ship; the ship kept sailing.
- BUT the crew "fell off" => my write DID land on the render transform (crew are parented to it) and it jittered
  against the physics's own SIMULATION transform. Render transform (m_GlobalMatrix) != sim transform.
- => To drive the ship, write the PHYSICS SIM transform / VELOCITY (the PhysicComponent / AbstractShipPhysicDriver),
  not the render cache. Next: locate the ship's sim transform + velocity fields.
## B1c RESULT (F5 hold + ship-ctrl disable) — 2026-10-13
- Disabled ship-ctrl (ship+0xE8, vt 0x01E4FAB0 confirmed) via SetEnabled(false) + held render transform every frame.
- USER: "nothing" -> the ship still sailed. Disabling the CONTROL component does NOT stop the ship's motion.
- => The ship's movement is driven by its PHYSICS (CharacterController / PhysicComponent), a SEPARATE component.
  Next: locate the ship's CharacterController and zero/disable it (its m_Velocity is the ship velocity, already mapped
  in Scimitar\Components\CharacterController.h).
## B1d RESULT (F5 + CharacterController) — 2026-10-14
- GetComponentByType(CharacterController) returned NULL -> the SHIP has NO standard CharacterController;
  it uses the CUSTOM AbstractShipPhysicDriver (0x26eed94), not the mapped CharacterController/PhysicComponent.
- Disabling ship-ctrl (vt 0x01E4FAB0) caused the CREW to die/despawn -> the ship-ctrl owns crew state; disabling it is harmful.
- Ship still sailed (no freeze/slow) with ship-ctrl disabled + render transform held.
- => Ship movement = custom AbstractShipPhysicDriver (tightly coupled to crew/streaming). Every external lever
  (render-write, disable ship-ctrl, zero CC) either fails to stop it or breaks the ship (crew despawn).
## B1e RESULT (F5 + RigidBodyComponent DrivingMode=Fixed) — 2026-10-14
- GetComponentByType(RigidBodyComponent) FOUND it (vt 0x0272D378). Set m_RigidBody.m_DrivingMode = Fixed.
- Ship STILL sailed. => the ship is KEYFRAMED (m_AttachToKeyframeShip): its transform is SET directly by the
  naval sim (ship-ctrl -> impl) each frame, NOT integrated by the rigid body. DrivingMode=Fixed is ignored.
- The ship's movement = a custom keyframed naval sim, reflection-only, tightly coupled to crew/streaming.
  All levers exhausted: render-write (overwritten), disable ship-ctrl (crew dies), CC (none), DrivingMode (ignored).
- To truly drive it "from scratch" = hook the naval sim's per-frame transform write (the ship's Update/Tick),
  the same find-the-ship-tick problem that has walled every path. OR build our own ship visual (forge-streaming wall).
## B2 RESULT (render override + physics hunt) - 2026-10-14 - DECISIVE
- SetGlobalMatrixInternal (VA 0x00528200, Entity vtable slot +0x38) = the world-transform write. Hooked + traced.
- Its callers are all the transform PROPAGATION (FUN_00637b70 et al): world = parent x local, written each frame.
- Overriding the world matrix arg inside SetGlobalMatrixInternal FREEZES the ship's RENDER (proven: F5 hold works,
  incl. travel speed once I restricted to the main ship + left Z free for waves).
- BUT the physics/naval sim keeps sailing underneath (render is a COPY): Edward + camera drift, snap on release.
- m_Hierarchy->Matrix (ship+0x08 -> Matrix) = IDENTITY -> the ship's world pos is set DIRECTLY by the naval sim via
  SetGlobalMatrixInternal, not propagated from a local matrix. My 'local transform' write was a no-op.
- The live sim position lives in the Havok rigid body (m_RigidBody.m_HKRigidBody, keyframed motion state) at an
  undecoded offset > 0x40 (first 16 floats = motion-state garbage, not the position).
- => RENDER ship sync is ACHIEVABLE now (override world matrix X/Y per frame). PHYSICS ship sync requires decoding
  the Havok keyframed motion state (the real position/velocity), the same reflection-only wall as before.
## B3 RESULT (ship spawn via Duplicate) - 2026-10-14 - DEAD END
- Entity::Duplicate() (VA 0x0052A980, DuplicationManager::Begin(1,0)/End scope) on the player ship returns a
  fresh pointer, but the clone's vtable = 0x01E4CE90 (BASE Entity), NOT 0x01E4A128 (Ship). AddEntity of that
  base-entity clone CRASHES (missing ship components/visual). => Duplicate does NOT preserve the Ship class.
- Ship spawn is now blocked from FOUR angles: (1) ctor 0x503330 + AddEntity -> crash; (2) Entity::Duplicate ->
  base Entity -> crash; (3) spawn request (0xDD0 type 0x13) -> crew only, no ship; (4) reflection factory ->
  re-drive the full composite + model streaming (the documented wall).
- RENDER sync (SetGlobalMatrixInternal override) WORKS and is the ship sync seam. To show the OTHER player's
  ship in each world, the only remaining routes are: (a) HIJACK an existing NPC ship from the ship list
  ([shipManager+0x3E8], stride 0xD0) and override its render, or (b) solve the full reflection/streaming assembly.
## B4 PROGRESS (Option A: forge model streaming) - 2026-10-14
- Ship spawn pipeline CONFIRMED as: ctor (empty shell: 0x503330/0x6DEFA0 only set vtable+fields) ->
  reflection DESERIALIZE (FUN_009f55c0, a bytecode interpreter) -> FUN_00a0bde0(hash1,hash2) = the forge
  resource resolver (loads the model by 64-bit forge hash).
- The model's 64-bit forge hash lives in the ship's forge data blob (SpawnShipParams/ShipData reflection data).
- Component ctors (0x8BDBF0, 0x615C70, 0x49CF90) are empty shells too (vtable + zeroed fields).
- Ship ClassDescriptor is dynamically registered (no static refs to its ctor) -> no static GetStaticClassDescriptor.
- NEXT: decompile FUN_00a0bde0 (forge resource resolver) to learn how to load the hull/mast model directly,
  and find where the ship's model hash is stored in the forge data.
## B5 (Option A continued) - resource resolver mapped - 2026-10-14
- FUN_00a0bde0(hashLow,hashHigh,0) -> FUN_00a0bbf0 = HandleManager resource resolver:
  FUN_00a07560(hash) lookup; if absent, alloc handle + async-load (FUN_00a0ba60). This is the primitive
  that streams ANY forge resource by 64-bit hash, and LoadingThread::AddLoadTask_Callback sits on it.
- So "stream the ship model" = FUN_00a0bbf0(modelHashLow, modelHashHigh). Two remaining unknowns:
  1) the ship model's 64-bit forge hash (stored in the ship's forge data / reflection blob),
  2) building a GraphicNode hierarchy from the resolved model resource (the render side).
- Model is ALREADY resident in the player's own ship (its nested visual ship @+0x1C8 has the GraphicNode),
  so a second route is to re-reference the already-loaded model instead of re-streaming.
## B6 (Option A) - spawn = reflection "instantiate", NO single spawn function - 2026-10-14
- Model confirmed a COMPOSITE: rigging component (ship+0x78, vt 0x01E5870C) = 3 mast sub-objects (vt at +0x00/+0x18/+0x30);
  GraphicNode (m_GraphicNode) = bounding box (-2019,4277,-85)->(-1848,4447,85) + render-pool addr (0xFFFFFFFF = not pooled yet).
  Hull/mast/sail meshes resolve through the render pool via the reflection load, NOT a single pointer.
- Entity spawn = reflection "instantiate": strings SpawnEntityParams (0x1e428f8), CreateEntityOperation (0x259eb14,
  resolved via FUN_0081c560 string->classid), SpawnEntityOperatorData (0x270ba44). FUN_009b4c70 = "is it CreateEntityOperation" check.
  => NO single "SpawnShip" function; spawn = CreateEntityOperation -> ClassDescriptor (dynamic) -> CreateObject(ctor) ->
  FUN_009f55c0 deserialize -> FUN_00a0bbf0 resolve meshes by 64-bit forge hash.
- REMAINING to spawn a ship: (1) ship's forge data blob (has the model hashes), (2) the reflection "instantiate" entry
  (create+deserialize). Both are the deepest part (bytecode interpreter + forge data).
## C — AC4 forge format + ship class hashes (2026-10-14, overnight RE)
### AC4 forge format (AnvilNext, version 27) — REVERSE-ENGINEERED, parser at bf-coop/tools/ac4_forge.py
Differences from AC1 (RE/tools/forge.py v25):
- header "scimitar\0" + version 27; FileDataHeader first-index-block at +0x24 (AC1: +0x20).
- IndexBlock {i32 count, i32, u64 indexTable, u64 nextBlock, i32 firstIdx, i32 lastIdx, u64 nameTable(+0x20), u64 rawTable(+0x28)}.
- index entry = 20 bytes {u64 offset, u32 fileId, u32 ?, u32 size}.
- name entry = 0xC0 bytes, name at +0x2C, 64-bit hash at +0x04/+0x08.
- file payload = 8-byte header (u64) + LZO container (magic 0x1004FA9957FBAA33, same as AC1).
- class hash = CRC32(plain class name) — same as AC1 (crc32("Entity")=0x0984415E confirmed).
### Ship class hashes (CRC32)
NavalShip=0x878c54ba  Ship=0x5a02441a  GameplayShipActor=0x87bdd4b2  AbstractShipPhysicDriver=0x96cdc05e
ShipSpawnedActor=0xcbdebb70  SpawnShipParams=0x8cb9375d  SpawnShipInfo=0x71361869  SpawnShipVehicleParams=0x0d530ad2
ShipData=0xfc7e14d2  ShipHealthData=0x4b426fc9  GcLNavalHealth=0x62de8edd  GcLShip=0x74e5c733  GcLShipAbstract=0xc4600452
ShipInfoEvent=0xd2633bd5  PlayerShipSpawnEvent=0x6c09fac3  Mesh=0x415d9568  Entity=0x0984415e  MeshShape=0xb22b3e61
### Ship model resources (DataPC_CaribbeanSea.forge etc.)
- Player ship = brig "BRG_Jackdaw": SHP_BRG_Jackdaw_Cabin_* (interior meshes), GFX_SHP_BRG_Jackdaw_RopeSwingAttached_LOD0.
- Shared ship parts: GEN_Sail_02A_LOD0/1/2, GEN_MT_Cannon_01A_LOD0/1/2, GEN_Ship_PlainSail_* (textures),
  SHP_SHR_Cannon_Main_01_* (textures), GEN_Boat_01A/02A, GEN_Rowboat_01A, GEN_Shipwreck_03A.
- NO standalone ShipData/NavalShip resource -> the ship reflection blob is EMBEDDED in the scenario World/Entity files.
  => the reflection "instantiate" (CreateObject + FUN_009f55c0 deserialize) needs that embedded blob; there is no
     single spawn function. The ship model is a composite (hull + masts + sails), each a Mesh resolved by 64-bit forge hash.
## C2 — ship data is NOT a serialized forge resource (2026-10-14)
- Scanned every forge resource payload for the ship class hashes (NavalShip/Ship/ShipData/ShipSpawnedActor/
  GameplayShipActor/GcLShip as little-endian u32) — 0 hits. The class hashes appear only in the resource
  HEADERS (the class field), never in payloads.
- => The ship has NO serialized data blob in the forge. It is built PROCEDURALLY at runtime: the game
  constructs a SpawnShipParams/SpawnShipInfo (reflection classes, no forge resources) and drives the
  reflection factory (CreateObject + deserialize + resolve) from in-memory params, not a forge blob.
- So "spawn the other's ship" = re-drive the procedural reflection build, OR capture the loaded ship's
  in-memory reflection state + re-instantiate. No forge blob to copy. This closes the forge-data route.
## C3 — m_Duplicate route is LIVE (corrects §B3/HANDOFF "ClassDescriptor dynamic") — 2026-10-14
- Object::GetClassDescriptor() (Object.h) = calls vftable[5] -> the class's static descriptor getter.
  So the ship's ClassDescriptor is reachable DIRECTLY from the ship entity — NOT only via the dynamic
  reflection index. This overrides the earlier "no static seam" conclusion.
- ClassDescriptor has m_InplaceConstructor (+0x30), m_Serialize (+0x34), m_Duplicate (+0x38,
  duplicateBaseObjectMemberPtr = void*(*)(void* this, void* dest, DuplicateMode)), m_FastLoad (+0x40).
- Reflection duplicate (m_Duplicate, mode=DuplicateMode_Clone=0) differs from Entity::Duplicate()
  (0x0052A980, which clones only the BASE Entity). m_Duplicate clones the FULL object (Ship vtable +
  components + model). This is the spawn route.
- F12 probe (build A2437510) = GetClassDescriptor() -> m_Duplicate(ship,null,Clone) -> AddEntity.
  Awaiting in-game test: does the clone have vt 0x01E4A128 and render?
## C4 — ship-sync feature WRITTEN (netcode + ghost override) — 2026-10-14
- netstate.h: added ShipState fields to PlayerState (shipValid, shipPos[3], shipQuat[4], shipHP); NET_PROTO_VER 2->3.
- CaptureLocalState: fills ship state (pos from m_GlobalMatrix, quat via HookMath::FromMatrix, HP from [ship+0x5C]+0x84).
- ApplyRemoteState: stores peer ship pos into g_ghostSyncPos + g_ghostHasSync.
- LogSetGlobalMatrix: when g_ghostShip exists + has sync, overrides the ghost's X/Y to the peer pos (Z = waves).
- TryShipDupProbe (F12): on m_Duplicate + AddEntity success, sets g_ghostShip (registers the ghost).
- All inert until the ghost spawns (g_ghostShip set), so the existing co-op is unaffected. Build 24CAD018.
## C5 — ship = "EntityGroup"; reflection duplicate/fastload are NULL (2026-10-14)
- Ship entity vtable 0x01E4A128 -> GetStaticClassDescriptor (slot[5]) = 0x4ee350 -> ClassDescriptor @0x275cd28.
- ClassDescriptor: m_ClassName="EntityGroup" (NOT Ship/NavalShip), m_ParentID=0x0984415E (crc32 Entity),
  m_ClassID=0x3F742D26, m_ClassSize=0x160, m_InplaceConstructor(+0x30)=0x00504880 (wrapper -> 0x503330 real ctor),
  m_Duplicate(+0x38)=0, m_FastLoad(+0x40)=0, m_DestructObject(+0x4C)=0x014E52F0.
- => m_Duplicate route DEAD (null fn); m_FastLoad DEAD (no reflection load). The ship is built PROCEDURALLY
  (spawn manager), NOT via reflection duplicate/fastload. The F12 probe will log "m_Duplicate EXCEPTION".
- The ship is an EntityGroup (composite): hull + 3 masts + sails are SEPARATE entities it groups. ctor 0x503330
  sets vtable 0x01E4A128 + an identity-ish matrix @+0x100..+0x13F + flag @+0x148, and that's ALL (empty shell).
- ClassDescriptor layout VERIFIED (static .data): props +0x00, className +0x0C, parentID +0x10, classID +0x14,
  classSize +0x18, classFlags +0x1C, ctor +0x30, serialize +0x34, duplicate +0x38, fastload +0x40, dtor +0x4C.
  GetStaticClassDescriptor = vftable[5]; the descriptor pointer lives in a .data global (e.g. ship @0x0275afd0).
## C6 — CLONE ROUTE FOUND: EntityGroup vtable[3] = its own Duplicate (deep copy) — 2026-10-14
- The ship is EntityGroup (vt 0x01E4A128). Its vtable slot [3] (FUN_00503600) is the EntityGroup's OWN
  Duplicate override — it creates a NEW EntityGroup (FUN_00a38120 = CreateObject) and DEEP-copies the
  sub-entity array (+0x140, count +0x146) via FUN_004f9870 (which clones each sub-entity through ITS
  vtable[3]). Unlike the base Entity::Duplicate (0x0052A980, clones only the base -> vt 0x01E4CE90).
- => The spawn is: vtable[3](ship, 0, 1) under DuplicationManager::Begin/End -> full ship clone (hull+masts+sails).
- My earlier Duplicate test called 0x0052A980 DIRECTLY (the base), bypassing vtable[3] — that was the bug.
- F12 probe now calls vtable[3] (build pending deploy). Awaiting in-game test: dup vt should be 0x01E4A128.
## C7 — ship component classes (via vtable[5] -> ClassDescriptor) — 2026-10-14
- ship+0xE8 ship-ctrl = AIComponent (0x33e86cf3, size 0xe0, ctor 0x5608c0).
- ship+0xF4 = Material (0x85c817c3, size 0x70) — a Handle, not a component (matches the live 0xC0000024 sentinel).
- ship+0x5C (also +0xC0) = World (0xfbb63e47, size 0xae0, ctor 0x733d90) — NOT "status"; HP reads [ship+0x5C]+0x84.
- RigidBodyComponent subclass (vt 0x0272D378) = ShipPhysicComponent (0x795ceea3, size 0x8c0, ctor 0x1cb09b0) —
  the concrete AbstractShipPhysicDriver (the ship's real physics driver). Key target for physics sync.
- All: m_Duplicate=0, m_FastLoad=0 (no reflection clone/load). dtor 0x14e52f0 shared (ManagedObject dtor).
## C8 — ShipPhysicComponent (the ship's physics driver) — 2026-10-14
- ShipPhysicComponent (0x795ceea3, size 0x8c0, vt 0x0272D378) = the concrete AbstractShipPhysicDriver.
- vtable: [0] dtor 0x1cab3a0, [3] clone 0x1c8ee10 (deep-copies ALL fields), [7] release 0x1c66740,
  [14] serialize 0x7436c0, [35..37] 0x73f510/0x7358c0/0x7504b0.
- Its clone (0x1c8ee10) copies ~50 fields: Vector4 groups at +0x160,+0x170,+0x180,+0x1a0,+0x1b0,+0x1c0,
  +0x1d0,+0x1e0,+0x1f0,+0x200,+0x210,+0x220,+0x230,+0x240,+0x250,+0x260 (the physics state: position/
  velocity/angular/forces), arrays @+0x270/+0x278/+0x2e0/+0x2e8/+0x300, bools @+0x330..+0x356.
- => EntityGroup vtable[3] (FUN_00503600) -> FUN_004f9870 -> sub-entity vtable[3] clones -> this ShipPhysic
  clone. The clone route deep-copies the WHOLE ship incl. physics. Exact velocity/position field IDs still
  need a live diff (dump the Vector4 groups while sailing vs stopped).
## C9 — AIComponent (ship-ctrl = the ship's logic) — 2026-10-14
- ship+0xE8 ship-ctrl = AIComponent (0x33e86cf3, size 0xe0, vt 0x01E4FAB0, ctor 0x5608c0 -> base 0x55DC60).
- vtable: [2] deserialize 0x54ff40, [3] clone 0x5560f0 (deep-copies +0xc/+0x1c/+0x24 sub-objects + flags),
  [7] release 0x54e050.
- Fields: +0x0C/+0x1C/+0x24 = sub-objects (helm/sail/throttle state), +0x28/+0x2B/+0x2C = flags.
- SHIP STRUCTURE (complete): EntityGroup (vt 0x01E4A128) = the entity; sub-entities = hull + 3 masts + sails;
  components: AIComponent (ship+0xE8, logic), ShipPhysicComponent (physics), World (ship+0x5C), Material (ship+0xF4 handle).
## C10 — note: AC4 resource payloads read 0B for the Jackdaw meshes — 2026-10-14
- The Jackdaw mesh resources (SHP_BRG_Jackdaw_*, GEN_Sail_*, GEN_MT_Cannon_*, class 0x415d9568) exist in
  DataPC_CaribbeanSea.forge but read 0B payloads -> the AC4 resource header likely differs slightly from
  the AC1 layout used in ac4_forge.py (u32 classHash, u32 dataSize, u32 nameLen, name, flag). The mesh
  data is probably at a different offset / the "file" holds it. Open: re-derive the AC4 resource header
  (dump a known large resource's raw bytes) before mesh extraction. NOT needed for the clone route (which
  copies the in-memory model), only for a from-scratch visual fallback.
## C11 — clone WORKS (vt 0x01E4A128), crashed on null components — 2026-10-14
- F12 vtable[3] Duplicate -> dup vt = 0x01E4A128 (FULL Ship, the spawn mechanism is PROVEN). It's the real clone.
- Crash: 0xc0000005 at AC4BFSP.exe+0x01664ada = FUN_01664a90 (a release freeing sub-objects at +0x20..+0x34).
- Cause: FUN_00503600 copies base Entity + sub-entity array (+0x140) but NOT the ship's direct component fields
  (+0x5C World, +0x78 rigging, +0xE8 AIComponent, +0xF4 Material) -> left null -> release null-derefs.
- Fix: deep-copy each component via its vtable[3] clone + set on the clone (deployed, pending test).
## C12 — SHIP SPAWN CRACKED (second Jackdaw spawned) — 2026-10-14
- The spawn: vtable[3](ship,0,1) = EntityGroup Duplicate (full clone, vt 0x01E4A128) + deep-copy the 3
  components (World +0x5C, rigging +0x78, AIComponent +0xE8, each via ITS vtable[3]) + AddEntity.
- +0xF4 is a Material HANDLE (not a ptr) -> must be skipped (it crashed the 4th copy).
- RESULT: a SECOND Jackdaw spawns and renders. The ship-spawn wall is DOWN.
- Remaining to wire: (1) auto-spawn the ghost (currently F12) when the peer is aboard; (2) add ROTATION/heading
  to the render override (currently X/Y only); (3) verify the deep-clone is stable over time (no double-free).
- The sync data layer is already in (PlayerState carries ship pos/quat/HP, proto v3; ApplyRemoteState sets
  g_ghostSyncPos; LogSetGlobalMatrix drives the ghost X/Y). So two-machine ship sync is one auto-spawn step away.
## C13 — auto-spawn + rotation sync (ship sync feature) — 2026-10-14
- SpawnGhostShip() = the spawn primitive (EntityGroup vtable[3] deep-copy + 3 direct component clones +
  physics disabled via null Havok body + SetEnabled(false)). Reusable.
- Auto-spawn: in OnFrame, when g_ghostHasSync (peer aboard) && !g_ghostShip -> SpawnGhostShip().
- Rotation: PlayerState.shipQuat -> g_ghostSyncQuat -> LogSetGlobalMatrix writes the full 3x3 + translation
  (ghost now points the same way as the peer, not just position).
- Still TODO: ghost despawn on peer disembark (g_ghostHasSync==0), and the contact-crash (physics) — the
  cannonball still crashes via the damage path even with the Havok body nulled (next: fully remove/disable
  the ghost's ShipPhysicComponent + its collision shape).
