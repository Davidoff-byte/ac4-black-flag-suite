# 27 -- Component* (world/entity components) (derived)

> Owner agent: `.opencode/agents/ac4bf-components-other.md`
> Derived from the `@ac4bf-other` triage cluster "Component* (world/entity components)" -- source `data/other.census.tsv`
> 132 classes -- full list: `../data/components-other.classes.txt`
> **STATUS: in progress 2026-10-27**

## What this subsystem actually does
> Partial, written from COMPONENTS_OTHER-001..080 (first 24 of 132 classes). Extend as the queue drains.

**This bucket is three families, not one.** The class records (`data/components-other.records.tsv`, all 132
rows) separate them without reading a single slot, and the separation matters because their vtables have
different shapes:

**(1) The `Component` root.** Record `0x027A2290`, parent `ManagedObject` (`0xBB96607D`), id `0xCB0F23F4`,
instance size **0xC**, factory `0x0071D000`. Its own vtable is `0x01E66E98`, **44 slots** (slot 44 holds the
float `0x3EAAAAAA`, not a pointer; the head is recovered from `FUN_0070e5b0`, the base dtor every Component
calls). It is the largest single parent in the bucket (47 of 131 records), so this is the real base of most
of the family.

**(2) The `WorldComponent` root.** Record `0x027779F0`, parent `ManagedObject`, size **0x10**, **factory 0**
(abstract, no ctor is registered). 8 classes name `0xDD4B9F35` as parent - every `*WorldComponent` - and
their vtable slots share nothing with family (1). `AbstractGameplayCoordinatorWorldComponent` (27 slots) is
the one read here: it holds a coordinator-action object at `+0x64`, an enable byte at `+0x68` and an
intrusive listener list at `+0x6C`, and it is the only class in this wave with a real **tick** slot (16)
that walks that list.

**(3) The `FireItem`/UI family.** `FireItemBase` (`0x3DF66324`) -> `FireItemComponent` (`0x44CB8949`) ->
`MenuPageManagerComponent` (`0x0D61DFE1`, 50 slots) or `HUDModuleComponent` (`0x5028334A`). These are the
AnvilNext Flash-menu components: they override only the serializer trio plus a couple of handlers
(`AbstergoChallengesFireComponent` overrides 7 of 50 slots and adds none), and their class-specific work is
emitting Flash calls (`addCategory`, `setProgressionLevel`, `disableHacks`, `categorySelected`,
`show`/`hide`) or owning child widgets. `*FireComponent` in this bucket means "Flash page", not "fire".

**The shared object contract (all three families).** Slot 0 is the deleting dtor and stores the class's own
head; slot 1 is `FUN_009f0ab0`, which writes `this` into `param_1+0x30` and calls `FUN_00a51360` with the
literal `"ManagedObject"` and id `0xbb96607d`; slot 2 deserialises (the class's own field reads live here);
slot 3 clones via `FUN_00a38120(descriptor, param_1)` and then the parent clone; slot 5 returns a
**serializer descriptor** that is *not* the class record address (e.g. BallisticTrajectoryComponent record
`0x0277DFD0` vs descriptor `0x0277C6BC`). This is E5 confirmed on a third family, and it is the cheap way to
find a class's fields: read slot 2 and slot 3 only.

**Lengths (8/8 settled, and how).** Only the next table head whose slot-0 installer appears in the corpus
settles a length; the descriptor-getter rule agreed 7/8 and failed on `BallisticTrajectoryComponent`
(72 reported vs 63 real, because the next packed table is a *member sub-object* vtable with no getter in its
own slot 5 - a new measured failure, 12/16 for E3b). Registry-neighbour distance is not a length either:
`AbstractHealthBarComponent` would be 60 by distance but is 52, because the 32 bytes after slot 51 are a
UTF-16 literal. Trailing NULL slots were found in `AbstractWatercraftPhysicComponent` (slot 121) and
`AvelineProgressTrackerFireComponent` (slot 51).

**Abstract vs spawnable is readable from the record alone.** `factory == 0` means no ctor is registered and
the class is an interface: `Abstract3DLayoutComponent`, `AbstractWatercraftPhysicComponent` and
`AbstractGameplayCoordinatorWorldComponent` in this wave, and `AbstractWatercraftPhysicComponent` proves it
by filling nine of its watercraft-only slots with the shared not-implemented stub `0x00F17A13`.
Non-zero factory = spawnable by the reflection loader (E1), and its dtor/clone pair is the whole lifetime.

**What a mod or a co-op sync would want.** (a) `AbstractGameplayCoordinatorWorldComponent`: the `+0x64`
action object, the `+0x68` enable byte and the `+0x6C` listener list are the entire world-coordinator state,
and slot 26 is the setter. (b) `AbstractHealthBarComponent`: two child components by value at `+0x58`/`+0x64`
plus a shared refcount header at `+0x74` - a sync/overlay should not copy those as bytes, it should re-run
the ctor. (c) `BallisticTrajectoryComponent`: the whole trajectory is the 7-float block `+0x30..+0x48`
(`+0x34`/`+0x3C` = 200.0 range, `+0x40` = 0.05 step) plus 8 dwords at `+0x10..+0x2C`, and it is the only
class here with a complete, self-contained serializer. (d) `BarrelSoundComponent` and
`AvelineProgressTrackerFireComponent` hold no gameplay-authoritative state (a lazily built 0xB0 sound
object at `+0x1E8`; two flag bytes at `+0xA8`/`+0xA9`).

**Wave 2 additions (16/132 read).** Five results change how the rest of the bucket should be read:

* **A secondary vtable is laid out immediately *before* its primary head.** The class at primary
  `0x0270AA00` sets `in_ECX[9] = &PTR_LAB_0270a9f0` (`FUN_01985080`, part_00221.c:7149) â€” i.e. its `+0x24`
  sub-object's vptr is the 4-dword table `0x0270A9F0`, which sits at `0x0270AA00 - 0x10`. Its slot 0 is an
  adjustor thunk `sub ecx,0x24; jmp 0x019850B0` (**bdis 0x157C880**), which is *not* a function start in the
  gamedb index. Consequence: `vt.py` over-reads such a table by exactly the secondary's slot count and the
  "slot 44 is not a function" symptom is the tell, not a data blob. This is what
  `BarrelSoundComponent` slots 44-47 are â€” see the correction below; the class is **44 slots, not 48**.
* **The `FireItem` family base is 46 slots and `HUDModuleComponent` is 50** â€” both previous open
  questions are now settled from below by subclasses (see `BootLoadingComponent`, `BreathLevelComponent`).
  `FireItem`-lineage classes (`BigScreensTextSurfaceComponent`'s `AbstractSurfaceComponent`,
  `BootLoadingComponent`) all end at 46 with slots 44/45 = `0x00804BA0`/`0x00804BF0`, and slot 46 is where
  the packed 3-dword `PTR_LAB` interface block starts.
* **`slot[5]` returned the class *record* in all 8 classes of this wave** (`0x029D7BB0`, `0x028A7648`,
  `0x027E5920`, `0x02A92300`, `0x02A2F200`, `0x02A23660`, `0x029E3928`, `0x0279B3E8`), always through a
  global pointer cell (`mov eax,[cell]; ret`) rather than an immediate. It is also exactly what Clone passes
  to `FUN_00a38120` in all 8. So E3b's law holds 8/8 here; the earlier wave's *descriptor â‰  record* cases
  (`BallisticTrajectoryComponent` 0x0277C6BC vs 0x0277DFD0, `BarrelSoundComponent` 0x02A47CA8 vs
  0x02A4AD88) are a second convention, not the rule.
* **Two classes are pure data/geometry and two are pure UI shims.** `BoatAttributeComponent` holds four
  refcounted arrays (element strides `0x30`/`0x40`/`0x40`/`0x40`), one inline element and a byte, and
  `BendingObjectComponent` holds one serialised element plus a vector of **0x110-byte** elements â€” both are
  cloned wholesale, so a sync must copy them (or re-run the ctor), never memcpy.
* **`BreakableComponent` is the only gameplay-authoritative class of the eight**: a 3-state break byte at
  `+0x180`, an event post on the 1->2 transition, and a break handler in slot 44 that decodes the attacker's
  `+0x9C` hit-type bitfield.

**Wave 3 additions (24/132 read).** Five results, each with the tool consequence:

* **In this part of the binary a class head need not be installed by its slot 0.** Four of the eight
  (`BulkComponent`, `BulkFishWorldComponent`, `BulkWorldComponent`, `ChainBladeComponent`) take the head from
  a separate pair - a ctor and a **non-deleting dtor** that both write the head - while slot 0 is a thin
  deleting wrapper (`test byte[ebp+8],1; push this; call 0x00F177AA`) that tail-jumps to the real dtor. The
  other four keep the store inside slot 0's own body, so no single rule covers the family: the length has to
  be settled from `data/vt_refs.tsv` (any function that stores the head is a boundary), which is E3's
  "inherited base dtor" blind spot in its most common local form.
* **Table ends here are often string literals, not zero dwords** - `%s%s%s` ends
  `BulkFishWorldComponent` at 25, `FXPostUpdate` ends `BulkWorldComponent` at 26, `Engine::EndFrame` follows
  the 2-slot class at `0x01E44144` that bounds `BulkComponent` at 45. And `CameraTipComponent` is followed by
  **fifteen 11-slot tables at 0x2C spacing**, which made `vt.py` report 200 slots for a 44-slot class - the
  worst over-read measured in this bucket; the getter rule still reported the right 44.
* **Slot 5 returning the *record* now holds 16/16 across the bucket** (this wave:
  `0x0274BFC0`->`0x0274DF20`, `0x0274C014`->`0x0274E1A0`, `0x0278C52C`->`0x0278E280`,
  `0x027533F8`->`0x02754AD8`, `0x0276BD60`->`0x0276CEB8`, `0x028F62C8`->`0x028FD718`,
  `0x02A5AF58`->`0x02A5DE18`, `0x02981204`->`0x02986880`), always `mov eax,[cell]; ret` and always the same
  value Clone hands to `FUN_00a38120`. The wave-1 descriptor-not-record cases stay a second convention.
* **`0x01243A70` is the family's shared empty stub (`ret 4`), and a slot that points at it is a deliberate
  no-op.** `FUN_01426140` is literally `FUN_01243A70(); return;`, which is why `BulkFishWorldComponent` slot 2
  (`jmp 0x01426140`) reads nothing and the class has no serialised state, and why `BulkWorldComponent` slot 2
  has to do its own 4-byte read after calling it. A "forwarder to a forwarder to ret 4" is the local
  spelling of "this virtual does nothing".
* **`ChainBladeComponent` is the second gameplay class of the bucket**: a five-link chain blade - two
  refcounted handles at `+0x60`/`+0x64`, five 0x18-byte link objects at `+0x84..+0xFB`, two flag bytes at
  `+0xFC`/`+0xFD` (slot 31 requires `+0xFC` non-zero) - whose tick (slot 31) also requires the owner bit
  `0x04000000` and reads `owner+0x5C -> +0x8A0`. Sync target: the five links, the two handles and the two flags.

### Seed questions
1. What is the shared base of this family and what does its vtable dispatch look like?
2. Who owns/ticks these objects (use `who.py`, not `callers`)?
3. Which of them are reachable from gameplay, and which are data-only descriptors?
4. What state do they hold that a mod or a co-op sync would need?

## Class inventory (132 classes)

| class | vtable | class id | slots dumped | slots read | status |
|---|---|---|--:|--:|---|
| `AbstergoChallengesFireComponent` | `0x026C0D98` | 32F85371 | 50 | 12 | read |
| `Abstract3DLayoutComponent` | `0x026F6CE0` | 899A7FB8 | 48 | 10 | read |
| `AbstractGameplayCoordinatorWorldComponent` | `0x01E5DB20` | D4451318 | 27 | 10 | read |
| `AbstractHealthBarComponent` | `0x026CB1F0` | 494006D8 | 52 | 11 | read |
| `AbstractWatercraftPhysicComponent` | `0x026C6EE0` | 342886A8 | 122 | 8 | read |
| `AvelineProgressTrackerFireComponent` | `0x026B19A8` | 1CEFA12B | 52 | 7 | read |
| `BallisticTrajectoryComponent` | `0x01E58448` | 01A1C40E | 63 | 6 | read |
| `BarrelSoundComponent` | `0x0270A940` | 4DC2733D | 44 | 10 | read (len corrected 48->44) |
| `BendingObjectComponent` | `0x01E64E38` | 939B245D | 85 | 9 | read |
| `BigScreensTextSurfaceComponent` | `0x0268C4B0` | 07B316BE | 46 | 6 | read |
| `BillboardComponent` | `0x02594F90` | F73AA9DF | 44 | 7 | read |
| `BoatAttributeComponent` | `0x026EB3A8` | FBDE5036 | 45 | 7 | read |
| `BootLoadingComponent` | `0x02721C98` | 37EE7A4E | 46 | 10 | read |
| `BowComponent` | `0x02703A58` | 5D322445 | 44 | 8 | read |
| `BreakableComponent` | `0x027001C8` | 44F8FD99 | 46 | 11 | read |
| `BreathLevelComponent` | `0x026ED810` | F9B26B8B | 50 | 10 | read |
| `BulkComponent` | `0x01E44090` | 308358A4 | 45 | 12 | read |
| `BulkDepthMapComponent` | `0x01E43C58` | 0CD0830A | 44 | 7 | read |
| `BulkFishAvoidanceComponent` | `0x01E5F018` | 43E5CAF3 | 44 | 6 | read |
| `BulkFishWorldComponent` | `0x01E47170` | 05DB1DEA | 25 | 6 | read |
| `BulkWorldComponent` | `0x01E51128` | 4601ADF1 | 26 | 9 | read |
| `CameraTipComponent` | `0x026A4A50` | 952EC58B | 44 | 9 | read |
| `CannonAttributesComponent` | `0x0270FCF8` | 9B1CF897 | 44 | 7 | read |
| `ChainBladeComponent` | `0x026CB120` | 0654EA7A | 44 | 11 | read |
| `CinematicSceneComponent` | `0x01E46A88` | ED6E8445 |  |  | queued |
| `ClothComponent` | `0x01E61938` | 8321699E |  |  | queued |
| `ClutterComponent` | `0x02593C00` | 2132CC6E |  |  | queued |
| `ConstraintComponent` | `0x01E6F370` | D0345546 |  |  | queued |
| `CriticalMessageComponent` | `0x02710788` | 062D8635 |  |  | queued |
| `DLCLauncherComponent` | `0x0269B088` | C7BEDA51 |  |  | queued |
| `DLCWorldComponent` | `0x01E46480` | B98B6142 |  |  | queued |
| `DestructionComponent` | `0x01E6F208` | 66871E91 |  |  | queued |
| `DivingBellActivationZoneComponent` | `0x0271EA40` | A060FD62 |  |  | queued |
| `EManualFireComponent` | `0x0270FF68` | BD1BA309 |  |  | queued |
| `EagleVisionComponent` | `0x026EE050` | 13E03B07 |  |  | queued |
| `EarthCurvatureWorldComponent` | `0x01E5EBC0` | 5341F992 |  |  | queued |
| `ElevatorComponent` | `0x026ACCE0` | 75CF9C40 |  |  | queued |
| `ElevatorFireComponent` | `0x026D1548` | A0506414 |  |  | queued |
| `EquipmentComponent` | `0x0271C868` | 884A5A82 |  |  | queued |
| `EquippableComponent` | `0x02708F30` | 40A94FC6 |  |  | queued |
| `EventListenerComponent` | `0x01E65930` | 2AA179AB |  |  | queued |
| `ExtraUpgradeAmountComponent` | `0x02706AA8` | CD2F9A00 |  |  | queued |
| `ExtraUpgradeComponent` | `0x02706A50` | 0D5053CC |  |  | queued |
| `FXComponent` | `0x01E5D978` | D2BF93A6 |  |  | queued |
| `FireItemComponent` | `0x01E731E8` | 44CB8949 |  |  | queued |
| `FleetManagementFireComponent` | `0x026A25F8` | 31956E50 |  |  | queued |
| `FleetMetagameFireComponent` | `0x02687F90` | 34771A5A |  |  | queued |
| `FloatingComponent` | `0x01E5B058` | 79B340C9 |  |  | queued |
| `FollowTheLineFireComponent` | `0x0270D860` | 63974D89 |  |  | queued |
| `FreeRunCornerTurnComponent` | `0x0270D0A0` | F8ED7B7B |  |  | queued |
| `GameConventionPressStartComponent` | `0x02727F08` | DAFA1183 |  |  | queued |
| `GenericStoreFireComponent` | `0x026D6E78` | F0FAFD4C |  |  | queued |
| `GuidanceSystemComponent` | `0x01E43F38` | EB482613 |  |  | queued |
| `HUDModuleComponent` | `0x026CF9C8` | 5028334A |  |  | queued |
| `HackingTutorialFireComponent` | `0x026FFC60` | A94144CE |  |  | queued |
| `HayStackComponent` | `0x026EB238` | CA59EAD5 |  |  | queued |
| `HealthBarComponent` | `0x0270D790` | E8E56DB7 |  |  | queued |
| `HealthExtraUpgradeComponent` | `0x02706D18` | 809318C6 |  |  | queued |
| `HidingDoorComponent` | `0x02716F08` | 18876BDD |  |  | queued |
| `IconManagerComponent` | `0x026C0F88` | C31F2782 |  |  | queued |
| `ImpactSplashComponent` | `0x026DB140` | 1724E151 |  |  | queued |
| `InertComponent` | `0x01E59268` | 0E5A450A |  |  | queued |
| `InteractivePhysicComponent` | `0x01E4E158` | 138F82BB |  |  | queued |
| `ItemListBaseComponent` | `0x026A6E60` | 142C68A2 |  |  | queued |
| `LargeMeshChunkComponent` | `0x01E81BA0` | 132FE22D |  |  | queued |
| `LargeMeshComponent` | `0x01E81AD8` | 7E0DCA4C |  |  | queued |
| `Leaderboard3DLayoutComponent` | `0x026BF540` | ADF48302 |  |  | queued |
| `LiteCrewNPCAIComponent` | `0x02722860` | 2851398F |  |  | queued |
| `LoadingScreenComponent` | `0x01E648F8` | 4F2559FF |  |  | queued |
| `LocateZoneComponent` | `0x02689F50` | 240CF071 |  |  | queued |
| `MandatoryWorldComponent` | `0x01E55BB8` | 87DB1FB6 |  |  | queued |
| `MapIconComponent` | `0x026904C0` | 9EF59664 |  |  | queued |
| `MapMarkerComponent` | `0x026A6208` | 5F6E61F0 |  |  | queued |
| `MiniMapComponent` | `0x026EE840` | D53AEA41 |  |  | queued |
| `MovingKeyframeObjectComponent` | `0x01E72500` | 1C084791 |  |  | queued |
| `MultiInertComponent` | `0x01E6D530` | 8BBEEE57 |  |  | queued |
| `NoPauseCommunicatorFireComponent` | `0x02708450` | 4CD93638 |  |  | queued |
| `NotificationsComponent` | `0x0268A4C4` | B0181536 |  |  | queued |
| `OceanWorldComponent` | `0x01E83950` | 6A0DBA4B |  |  | queued |
| `OddZoneComponent` | `0x02728E50` | 60651D59 |  |  | queued |
| `OutOfBoundsComponent` | `0x0269F738` | 3DDBFBF3 |  |  | queued |
| `PauseComponent` | `0x026948A8` | E4348BF9 |  |  | queued |
| `PauseHackingFireComponent` | `0x026CACC0` | 9BE17829 |  |  | queued |
| `PausePresentComponent` | `0x02697818` | 5FB76920 |  |  | queued |
| `PlayModeComponent` | `0x02722390` | F8C59E0D |  |  | queued |
| `PlayModeComponentManager` | `0x0268CE38` | 11055335 |  |  | queued |
| `PlayModeComponentType` | `0x026BA758` | 2CE0EC15 |  |  | queued |
| `PlayerStateComponent` | `0x02691258` | 7714147A |  |  | queued |
| `PresentPauseControlsFireComponent` | `0x026DD8D8` | 9B1A3010 |  |  | queued |
| `PresentPauseOptionsFireComponent` | `0x026B5488` | AA762B61 |  |  | queued |
| `PrimesFireComponent` | `0x026D3A58` | 99049BCE |  |  | queued |
| `ProximityMeterComponent` | `0x0269E840` | 3A240E4D |  |  | queued |
| `PuppeteerComponent` | `0x02725338` | 86EE1CB4 |  |  | queued |
| `PuzzleElementActionsComponent_LGS` | `0x02695838` | 16BFE5F7 |  |  | queued |
| `RagdollComponent` | `0x01E47480` | 9908895A |  |  | queued |
| `RentAVehicleWorldComponent` | `0x01E6A668` | 1340BB05 |  |  | queued |
| `RestObjectAttributeComponent` | `0x026D40E8` | 19BC53F5 |  |  | queued |
| `RopeFXComponent` | `0x026C8778` | 98B8284D |  |  | queued |
| `SceneSpawningComponent` | `0x026900B8` | FD6C1C73 |  |  | queued |
| `SearchPointComponent` | `0x0268B3A8` | 6E1E670F |  |  | queued |
| `ServerNetworkFireComponent` | `0x026C3B00` | 07FB3828 |  |  | queued |
| `SharkComponent` | `0x026C8190` | CF999D3A |  |  | queued |
| `SimpleSoundSubComponent` | `0x01E5EE48` | 4E7C39C3 |  |  | queued |
| `SoftBodyComponent` | `0x01E61868` | B48EBA69 |  |  | queued |
| `SpawnerComponent` | `0x01E6D288` | E2791E7F |  |  | queued |
| `StaticDecalComponent` | `0x02598A20` | 2F3A7F6D |  |  | queued |
| `StoryRecap3DLayoutComponent` | `0x026947E8` | F6A0B180 |  |  | queued |
| `SubtitleComponent` | `0x026F0F60` | 820A663F |  |  | queued |
| `SuspendedObjectComponent` | `0x01E5ECE0` | D4A16D1A |  |  | queued |
| `SwimmingTargetingMagnetComponent` | `0x027211E0` | CF523DB1 |  |  | queued |
| `SwingRopeComponent` | `0x0270B3B0` | 2808AC97 |  |  | queued |
| `TemplateBinderComponent` | `0x02697EF0` | CDD0CF73 |  |  | queued |
| `TerrainLargeMeshChunkComponent` | `0x02597530` | 26644504 |  |  | queued |
| `TorchComponent` | `0x02706638` | 28EEAEA6 |  |  | queued |
| `TrajectoryFollowComponent` | `0x0269BED8` | EB4A829B |  |  | queued |
| `TreasureMapFireComponent` | `0x026F99E8` | C243D0E0 |  |  | queued |
| `TriggerComponent` | `0x01E4FD10` | ADF1D5E6 |  |  | queued |
| `TriggerEventSenderComponent` | `0x01E472E0` | DB883EE3 |  |  | queued |
| `TriggeredSoundSubComponent` | `0x01E64AC8` | 89288371 |  |  | queued |
| `UnderwaterAirBarrelComponent` | `0x026F3FE8` | 75E85857 |  |  | queued |
| `UnderwaterDivingBellComponent` | `0x02712728` | FBB028FD |  |  | queued |
| `UnderwaterInteractableComponent` | `0x0272BFE0` | F90F5BFC |  |  | queued |
| `UnderwaterRopeComponent` | `0x0269AA90` | 67607C0D |  |  | queued |
| `UniverseComponent` | `0x01E5AAE0` | EED18A51 |  |  | queued |
| `VehicleComponent` | `0x01E6EFA0` | 2FE2127D |  |  | queued |
| `VolumetricAmbienceSubComponent` | `0x02689868` | 9AB54D77 |  |  | queued |
| `VolumetricSoundSubComponent` | `0x01E41348` | 33C8CE67 |  |  | queued |
| `WaterExitPointComponent` | `0x026E12D0` | B8249EFC |  |  | queued |
| `WaterSpoutComponent` | `0x026BBD38` | DA12B415 |  |  | queued |
| `WaterWellComponent` | `0x0269C320` | EFACFB68 |  |  | queued |
| `WeaponComponent` | `0x027106A8` | 1C1EEAC3 |  |  | queued |
| `WrinkleComponent` | `0x01E5EA80` | B8998269 |  |  | queued |

## Class notes (waves 1-3)

**Method used for every row.** Class records are read statically from the PE by
`data/components-other.records.py` (finds the record by scanning `.data` for the name-pointer at
record+0x0C and validates record+0x14 == crc32(name), E7). Full 132-row dump: `data/components-other.records.tsv`.
`data/components-other.vt.py diff` prints slot-by-slot differences against a parent vtable.

### Class AbstergoChallengesFireComponent
record rec=0x02960C98 parent=MenuPageManagerComponent (0x0D61DFE1) id=32F85371 size=0x60 factory=0x0141A380.
Parent chain: ManagedObject (0xBB96607D) -> FireItemBase (0x3DF66324) -> FireItemComponent (0x44CB8949) ->
MenuPageManagerComponent (0x0D61DFE1) -> this.
vtable 0x026C0D98 = **50 slots**. Length proof: next head 0x026C0E60 whose slot0 FUN_01416720 is itself a
referencer of 0x026C0E60 (`data/vt_refs.tsv` line 6063, `FUN_01416720` part_00162.c:16065 installs it); the
descriptor-getter boundary also says 50, so the two signals agree here.
Slot map: [00] dtor FUN_014166a0 (stores PTR_FUN_026c0d98, frees +0x50 via FUN_0080ac30 + the
vt[0x14] deallocator of DAT_02ac40f0, then FUN_01613860 = MenuPageManagerComponent dtor) - part_00162.c:16029.
[01] FUN_009f0ab0 = the shared attach slot (writes `this` into param_1+0x30 and calls FUN_00a51360 with the
literal "ManagedObject", 0, 0xbb96607d, this) - part_00064.c:16320. [02] FUN_013ddc00 -> FUN_01a1d660 ->
FUN_007f1b60 = parent deserialise, no own fields read - part_00160.c:91. [03] FUN_013edab0 = clone:
FUN_00a38120(descriptor 0x0295D87C) then parent clone FUN_015d6e40 - part_00160.c:11521. [05] FUN_013ddc40
returns 0x0295D87C = type-descriptor getter (E5) - part_00160.c:115. [07] FUN_019a2000 (not in index).
[29] FUN_01420570 = populate the Flash page: walks the category list off DAT_04de91cc, appends each picked
object to the vector at +0x50/+0x56 (4-byte elements, u16 count at +0x56, capacity bits in the u32 at +0x54,
growth via FUN_00a09ab0), emits L"addCategory", then L"setProgressionLevel" with +0x5C and L"disableHacks" -
part_00163.c:2149. [30] FUN_01420520 = "categorySelected" dispatch, pops one element and deletes it -
part_00163.c:2126. Diff vs MenuPageManagerComponent: overrides only [00],[02],[03],[05],[07],[29],[30];
[44]/[45] are the inherited show/hide handlers FUN_00804ba0 / FUN_00804bf0 (they call the Flash "Call" with
L"show"/L"hide") - part_00046.c:18126 and 18150.
Fields: +0x50 element array, +0x54 capacity/flags u32, +0x56 count u16, +0x5C progression level (u32).
Owner: no static instantiator (reflection, E1); who.py shows the vtable installed only by ctor
FUN_0141a380 (part_00162.c:18992, = the record factory) and the dtor.

### Class Abstract3DLayoutComponent
record rec=0x02A03308 parent=FireItemComponent (0x44CB8949) id=899A7FB8 size=0x70 **factory=0** (abstract: no
ctor registered, E3/E1). vtable 0x026F6CE0 = **48 slots**; next head 0x026F6DA0 (MapIconMetaData) whose slot0
FUN_017d7190 installs it (`vt_refs.tsv` line 8302); getter boundary agrees at 48.
Slot map: [00] dtor FUN_017d7120 (stores PTR_FUN_026f6ce0, decrements the refcount of the shared object at
+0x34, then FUN_007fa430 = parent dtor) - part_00203.c:3130. [02] FUN_01a1d660 -> FUN_007f1b60 (parent
deserialise) - part_00229.c:3801. [03] FUN_017cd8e0 -> FUN_007f7710(param_1,param_2) and returns param_1 =
in-place parent clone - part_00202.c:11708. [05] FUN_017cd8d0 returns descriptor 0x02A013DC - part_00202.c:11699.
[46] FUN_017e2b40 = predicate over the two refcounted handles at +0x34 and +0x38 (true when +0x38 is set and
+0x34 is live) - part_00203.c:14182. [47] 0x017cd940 = a mid-function entry (no FUN_ row in the index) that
tests the byte at +0x68 and the 64-bit value at +0x60/+0x64 (bdis at 0x017cd940).
Diff vs FireItemComponent: overrides [00],[02],[03],[05],[07],[21],[24],[30] and **adds [46],[47]**.
Fields: +0x34 refcounted pointer (released by the dtor), +0x38 handle, +0x60/+0x64 64-bit mask, +0x68 byte.
Owner: who.py returns FUN_017cd900 (ctor path), FUN_017d70d0 and FUN_017d7120 (dtor). factory=0 plus the two
records that name 0x899A7FB8 as parent (Leaderboard3DLayoutComponent, StoryRecap3DLayoutComponent) make this
an abstract UI-layout base, not a spawnable component.

### Class AbstractGameplayCoordinatorWorldComponent
record rec=0x0278AA78 parent=WorldComponent (0xDD4B9F35) id=D4451318 size=0x84 factory=0x00685980.
Parent chain: ManagedObject -> WorldComponent (0x027779F0 record, size 0x10, factory 0) -> this. **This is the
WorldComponent branch, not the Component branch** - its slots 0..26 have nothing in common with the
Component layout.
vtable 0x01E5DB20 = **27 slots**. Proof: the next head 0x01E5DB8C is installed by FUN_00682060 (ctor,
part_00029.c:11441, writes PTR_FUN_01e5db8c at +0x00) and FUN_00682100 (dtor, part_00029.c:11476), and that
table's own slot[5] getter returns 0x027899D8 while this class's returns 0x027899D4 (adjacent but different
descriptors). The getter boundary therefore also reports 27 - it is NOT a false early boundary, because the
head is a distinct class, not an embedded sub-object of this one.
Slot map: [00] FUN_00685990 -> FUN_00681fc0 (stores 0x01E5DB20, sets the secondary base vptr at +0x10 to
0x01E5DAE8, releases the object at +0x64, unlinks the intrusive list at +0x6C..+0x7C, calls FUN_006f50f0 and
FUN_005d16d0) - part_00029.c:14184 and 11403. [02] FUN_0067b680 = deserialise: reads 1 byte into +0x68 then
FUN_009fdbb0(+0x64, descriptor 0x027899D0) - part_00029.c:5029. [03] FUN_006859c0 = clone:
FUN_00a38120(0x027899D4, param_1), copies the +0x68 byte, the +0x64 sub-object (FUN_00411870) and +0x14 -
part_00029.c:14197. [05] FUN_006784e0 returns 0x027899D4 - part_00029.c:2337. [07] FUN_006799c0 calls
(+0x64)->vt[7] then the parent detach - part_00029.c:3463. [15] FUN_006799f0 notify path - part_00029.c:3478.
[16] FUN_0067b6d0 = **tick**: FUN_006f52a0/FUN_006f5230 on +0x64, then walks the list at +0x6C and calls
element vt[1] for each - part_00029.c:5047. [19] FUN_00679a20 = dispatch through the secondary base
(+0x10)->vt[9] when +0x68 is set - part_00029.c:3493. [26] FUN_006784f0 = setter for +0x64 (releases the old
object with FUN_00a1e800, then registers the new one with +0x08) - part_00029.c:2346.
Fields: +0x10 secondary vptr, +0x14 int (ctor writes 1), +0x64 coordinator-action object, +0x68 enable byte,
+0x6C intrusive list head (3 pointers, self-linked by the ctor), +0x7C byte, +0x80 byte = 1 (ctor).
Owner: ctor body FUN_00681f00 (who.py, part_00029.c:11355); registry factory 0x00685980; the object is a
world-level component, ticked through slot [16] by whoever holds it (no call edge, E2).

### Class AbstractHealthBarComponent
record rec=0x02987140 parent=HUDModuleComponent (0x5028334A) id=494006D8 size=0x78 factory=0x014C7870.
Parent chain: ManagedObject -> FireItemBase -> FireItemComponent -> HUDModuleComponent -> this.
vtable 0x026CB1F0 = **52 slots**. Length proof: slot 52 (0x026CB2C0) is not a function at all - it is the
first dword of a UTF-16 literal ("M a i n P l a y e r") that sits between this table and
HudPresentMinigameSphere at 0x026CB2E0. The registry-neighbour distance (60 slots) is therefore NOT a length;
the real end is 52. Slot 51 is FUN_017591a0 (ret 1).
Slot map: [00] dtor FUN_014ba920 (stores PTR_FUN_026cb1f0, decrements the refcount at +0x74, switches the two
child vptrs +0x58/+0x64 back to their base labels 0x026CAD98/0x026CADA4, then FUN_01505de0) - part_00170.c:161.
[02] FUN_00f73820 -> FUN_014f1650 = parent deserialise only - part_00109.c:668. [03] FUN_014b5510 = clone:
FUN_00a38120(0x029843AC) + parent clone FUN_014f1690 - part_00169.c:7817. [05] FUN_014ac930 is literally
`mov eax,[0x29843ac]; ret` (capstone via bdis) = type-descriptor getter, same descriptor as the clone.
[15] FUN_017e7a60 = child registration: appends +0x58 and +0x64 to the caller's pointer array (same grow-by-4
vector as AbstergoChallenges) - part_00204.c:2043. [44] FUN_01522250, [45] FUN_01522290 (small stubs, not read).
[48] FUN_01527340 = availability test against the registry at DAT_04de4d34+0x418, keyed by +0x34 -
part_00174.c:8605. [50] FUN_0169eb60 (ret 0), [51] FUN_017591a0 (ret 1).
Child objects (ctor FUN_014c7870, part_00170.c:11316): +0x58 gets vtable 0x026CB4C0, +0x64 gets 0x026CF8C0,
and +0x74 gets &DAT_04dd5f8c (static refcount header - the dtor decrements it). HealthBarComponent's record
names 0x494006D8 as parent and is 0x90 bytes, so the two child slots are the health-bar gauge/model pair.

### Class AbstractWatercraftPhysicComponent
record rec=0x0297CAA0 parent=RigidBodyComponent (0xC177D702) id=342886A8 size=0x160 **factory=0** (abstract).
vtable 0x026C6EE0 = **122 slots**. Proof: next head 0x026C70C8 (RogueWaveLauncherClip) whose slot0 FUN_014733a0
installs it (`vt_refs.tsv` line 6350); slot 121 is a zero dword (trailing NULL of the table).
Slot map: [00] dtor FUN_01473270 (stores PTR_FUN_026c6ee0, then FUN_007357f0 = RigidBodyComponent dtor) -
part_00166.c:8921. [02] FUN_0146a310 -> FUN_00738900 = parent deserialise, **no own field read** -
part_00166.c:2532. [03] FUN_0146a340 -> FUN_00743c70(param_1,param_2) and returns param_1 = in-place parent
clone, **no own field copied** - part_00166.c:2555. [05] FUN_0146a300 returns descriptor 0x02975F84 -
part_00166.c:2523. [07] FUN_005efdb0 = `jmp 0x00735820` (capstone/bdis) - a pure forwarder.
Slots 0..88 are slot-for-slot identical to RigidBodyComponent's table (which is 89 slots; its own slot 89 is
zero) except [00],[02],[03],[05],[07]. Slots 89..120 are the watercraft interface: **nine of them point at
0x00F17A13**, which bdis shows is the shared "not implemented" stub (`push [0x4de0320]; call [0x1e3a190];
test eax,eax; je; call eax; push 0x19; call 0xf26d71; ...`), plus real overrides at 0x0121BF30/0x0121BF50
(write a 16-byte constant from 0x026A07F0 into the caller's buffer) and 0x004244B0.
Consequence for a mod: the class adds no serialised state over RigidBodyComponent - it is an abstract
interface whose concrete subclasses must fill slots 89..120.

### Class AvelineProgressTrackerFireComponent
record rec=0x029272B0 parent=ProgressTrackerFireComponent (0xB96F7A3A) id=1CEFA12B size=0xAC
factory=0x0131D200. vtable 0x026B19A8 = **52 slots**; next head 0x026B1A78 (InventoryDisableAction) whose
slot0 FUN_0131d2d0 installs it (`vt_refs.tsv` line 5386); slot 51 is zero.
Slot map: [00] dtor FUN_0131d230 (stores PTR_FUN_026b19a8, FUN_00634690 = parent dtor, FUN_0121c9f0) -
part_00150.c:926. [02] FUN_019fc230 -> FUN_013ddc00 -> FUN_01a1d660 -> FUN_007f1b60 = parent deserialise -
part_00227.c:11255. [03] FUN_0131d270 = clone: FUN_00a38120(0x02923C8C) + FUN_011f9c40 - part_00150.c:943.
[05] FUN_01311cd0 returns 0x02923C8C - part_00149.c:5295. [18] FUN_01340770 = gameplay fire: when the byte at
+0xA8 is set it runs FUN_00609670/FUN_0060f440, looks up the object registered under
0x94D6F8F1 = crc32("AssassinSaveGameData") with FUN_006d4df0, and if that object's +0x30 == 100 sets +0xA9 = 1
and posts an event whose payload is 0xE4348BF9 (key) and **0x1CEFA12B (this class id)** before FUN_00649fe0;
it then clears +0xA8 - part_00151.c:16668. [50] FUN_01311ce0 is `return param_1 == 5;` - part_00149.c:5304.
Fields: +0xA8 pending byte, +0xA9 fired byte, inherited ProgressTracker state below.
Note: 0xE4348BF9 is itself a crc32-able class id - it is `PauseComponent`'s id in this same bucket (see the
inventory row 0x026948A8), so the event names a pause action, not an arbitrary hash.

### Class BallisticTrajectoryComponent
record rec=0x0277DFD0 parent=Component (0xCB0F23F4) id=01A1C40E size=0x50 factory=0x0060B800.
vtable 0x01E58448 = **63 slots**. Proof: next head 0x01E58544 whose slot0 FUN_00609ce0 installs it and which
has six referencers (`vt_refs.tsv` line 943). That head is the vtable of an **embedded member at +0x60 of
another object**, not of this class: FUN_0060dd40 (part_00023.c:15561) writes `in_ECX[0x18] =
&PTR_FUN_01e58544` and `*in_ECX = &PTR___purecall_026e4d0c`, i.e. it restores a purecall primary vtable when
destroying that member. The descriptor-getter rule reports 72 instead of 63 because the 63-slot table has no
getter at its own slot[5] (it is not a reflected class), so the scan ran on into the next reflected table -
this is a **new measured failure of the getter rule** (12/16 now, E3b).
Slot map: [00] dtor FUN_0060b870 (stores PTR_FUN_01e58448, FUN_0070e5b0 = Component dtor) - part_00023.c:13284.
[02] FUN_0060b780 = deserialise: parent read FUN_00717c70, then seven dwords from the stream into
+0x30/+0x34/+0x38/+0x3C/+0x40/+0x44/+0x48 (bounds-checked against +0x14/+0x18, size 0x1C) - part_00023.c:13228.
[03] FUN_0060b8a0 = clone: FUN_00a38120(0x0277C6BC), copies +0x30..+0x48 and +0x10..+0x2C - part_00023.c:13300.
[05] FUN_00609b60 returns 0x0277C6BC - part_00023.c:11320.
Ctor FUN_0060b800 (part_00023.c:13257) zeroes +0x10..+0x2C and +0x30..+0x38, then sets +0x30 = 1.0f,
+0x34 = 200.0f, +0x38 = 0, +0x3C = 200.0f, +0x40 = 0.05f, +0x44 = 1.0f, +0x48 = 0.25f, +0x4C = 1.0f.
Read that plainly: a trajectory with 200-unit limits, a 0.05 s step and a 0.25 blend/scale factor.

### Class BarrelSoundComponent
record rec=0x02A4AD88 parent=Component (0xCB0F23F4) id=4DC2733D size=0x1F0 factory=0x01984270.
vtable 0x0270A940 = **48 slots**; next head 0x0270AA00 installed by FUN_01985080/FUN_019850b0
(part_00221.c:7153 and 7169, i.e. its ctor and dtor - this is the check vt_refs.tsv alone misses, it has no
row for 0x0270AA00; the corpus symbol PTR_FUN_0270aa00 is the proof).
Slot map: [00] dtor FUN_019842a0 (stores PTR_FUN_0270a940, FUN_01a87c60, FUN_0054b820, FUN_0070e5b0 =
Component dtor) - part_00221.c:6635. [02] FUN_0197c390 = deserialise: parent read FUN_00717c70 then
FUN_0052d7a0/FUN_009fbbe0 on the reflected member at +0x10 (descriptor 0x02A47C84) - part_00221.c:276.
[03] FUN_019842e0 = clone: FUN_00a38120(0x02A47CA8), parent clone FUN_00717d40, then copies the +0x10 member
with FUN_00a275a0 - part_00221.c:6653. [05] FUN_0197c3c0 (not in index; same getter shape, UNVERIFIED that it
returns 0x02A47CA8). [07] FUN_0197c3d0 (FUN_00533620 + parent detach) - part_00221.c:295.
[14] FUN_0198fe00 (not read). [36] FUN_01989bd0 = lazy 3D-sound init: +0x17C = this+0x10, +0x180 = *(this+8),
allocates a 0xB0-byte object at +0x1E8, writes four -2.0f at +0x10..+0x1C and four 2.0f at +0x20..+0x2C (the
sound's min/max distance box), calls FUN_0060bad0(param_1) and publishes it to *(this+8)+0xE8+0x20 -
part_00221.c:11782. [37] FUN_0197c3f0 - part_00221.c:306.
Slots [44] FUN_0197c880 (not a function start), [45] FUN_00803e50, [46] FUN_00807140, [47] FUN_007fa2c0 -
the last three are large UI/Flash helpers reused as virtuals; their role here is UNVERIFIED.
Owner: ctor FUN_01984270 = record factory (part_00221.c:6626).

**CORRECTION 2026-10-27 (wave 2): this class is 44 slots, not 48; slots 44-47 are not its own.**
`0x0270A9F0` = `0x0270AA00 - 0x10` is the **secondary vtable of the class whose primary head is
`0x0270AA00`**: `FUN_01985080` (part_00221.c:7149) and its dtor `FUN_019850B0` (part_00221.c:7164) both
write `in_ECX[9] = &PTR_LAB_0270a9f0`, i.e. the `+0x24` sub-object's vptr. That 4-dword table's slot 0 is
`0x0197C880` = `sub ecx,0x24; jmp 0x019850b0` (**bdis 0x157C880**) â€” an adjustor thunk into that class's
primary dtor, which is why it "is not a function start" in the gamedb index. So `BarrelSoundComponent` ends
at slot 43 and has the same 44-slot shape as its parent `Component`. (The 48 reading came from taking the
`FUN_01985080`/`FUN_019850B0` installer of `0x0270AA00` as *this* class's boundary while still attributing
the four intervening dwords to this table.)

### Class BendingObjectComponent
record rec=0x0279B3E8 parent=InteractivePhysicComponent (0x138F82BB) id=939B245D size=0x90
factory=0x006F42B0. Family (1): a `Component` descendant through `InteractivePhysicComponent`.
vtable 0x01E64E38 = **85 slots**. Proof: `0x01E64E38 + 0xB4 = 0x01E64F8C` is a real table head â€”
`vt_refs.tsv` line 1399 lists it as installed by FUN_006F4B00 (ctor) and FUN_006F4C50, whose first statement
is `*in_ECX = &PTR_FUN_01e64f8c` (part_00034.c:15308). The parent's table `0x01E4E158` is also 85 slots
(its slot 85 is the ASCII `"::Engine::Init::EngineTaskThread::Thread"`), so this class **adds no virtual**;
it overrides 27 of the 85: [00],[02],[03],[05],[07],[19],[21],[23],[36],[37],[40],[41],[45],[46],[47],
[50],[51],[52],[53],[56],[57],[69],[70],[73],[74],[84].
Slot map: [00] dtor FUN_006F41D0 -> FUN_006F3BD0 which stores `&PTR_FUN_01e64e38`, releases the +0x40
buffer, the +0x58 buffer, both +0x38/+0x3C refcount headers and calls the parent dtor FUN_00530630 -
part_00034.c:14460-14500. [02] FUN_006ED380 = deserialise: one element at +0x4C (descriptor 0x027997F0),
then the vector at +0x50 (u16 count at +0x56, element descriptor 0x027997E8, stride **0x110**), then three
dwords into +0x40/+0x44/+0x48 - part_00034.c:9461. [03] FUN_006F43C0 = clone through descriptor
`PTR_PTR_027997ec` ( = record 0x0279B3E8), copies the +0x4C element, the 0x110-stride vector and the three
dwords - part_00034.c:14919. [05] FUN_006DDE90 returns `PTR_PTR_027997ec` - part_00033.c:12740.
[07] 0x006E0FD0. [21] FUN_006F3CB0 = attach: parent attach FUN_007356D0 then takes a global object's +0x54
into the +0x38 refcounted slot - part_00034.c:14505. [19] FUN_006F4DD0 walks a global's +0x68/+0x6E array
and calls FUN_0049DAD0 per element before releasing/creating handle pairs - part_00034.c:15370.
Ctor FUN_006F4120 (part_00034.c:14773): parent ctor FUN_005330A0, +0x38/+0x3C = `&DAT_04dd5f8c`,
+0x48 = 1.0f, +0xC = 1000, +0x10 = 3, +0x30 = 1, +0x7C = 1.0f, u16 +0x88 = 1; three `FUN_00a062a0`
vector inits. Size 0x90.
Note the field triple (+0xC = 1000, +0x10 = 3) is *not* serialised - only +0x40..+0x4C and the +0x50
vector are - so they are authored defaults. What a 0x110-byte element contains is UNVERIFIED (probe: read
the element descriptor 0x027997E8's record).

### Class BigScreensTextSurfaceComponent
record rec=0x028A7648 parent=AbstractSurfaceComponent (0xB42C323C) id=07B316BE size=0x38
factory=0x01018CD0. Family (3): the `FireItem`/Flash line (parent chain reaches FireItemComponent).
vtable 0x0268C4B0 = **46 slots**. The parent's table is `0x027216B8` (installed by FUN_01B71140 /
FUN_01B71160, part_00241.c:944 and 957); BigScreens is slot-for-slot identical to it over 0..45 except
[00],[02],[03],[05],[07],[18] and both tables are followed at the same relative offset (`+0xB8` = slot 46)
by the packed 3-dword `PTR_LAB` interface block (BigScreens: 0x00FFF9E0 / 0x017DBEC0 / 0x011EBB60, then
0x00FFF960 / ...; the parent: 0x01B87CC0 / 0x01243A70 / 0x01B7AC80). So this class adds no virtual.
Parent record/table are unnamed in `vt_class_map.txt` â€” it is a class with a record but no registry row (E1
caveat), reachable only through `FUN_01B71140`.
Slot map: [00] dtor FUN_01018CF0 stores `0x0268c4b0`, releases the +0x34 string, then parent dtor
FUN_01B71160 - part_00117.c:8757. [02] FUN_013DDC00 is a **pure forwarder** to FUN_01A1D660 (parent
deserialise) - part_00160.c:91: this class serialises nothing of its own. [03] FUN_01008310 = clone with
`PTR_DAT_028a440c` and parent clone FUN_01B7AC50 - part_00116.c:6150. [05] 0x00FFF550 = `mov eax,[0x028a440c];
ret` (**bdis 0xBFF550**), and `PE.dword(0x028A440C) = 0x028A7648` = the record. [18] FUN_01027B80 = the
only real behaviour: resolve FUN_01425640 -> FUN_00718B20, take that object's `+0xB8` string into a
refcounted copy at +0x34, and emit the Flash call `L"setText"` with it (or with `&DAT_01e3e160`, the empty
string, after releasing +0x34) - part_00118.c:7159.
Ctor FUN_01018CD0 (part_00117.c:8745): parent ctor FUN_01B71140, `*this = 0x0268C4B0`, `+0x34 = 0`.
Field: **+0x34 = refcounted string handle**, the entire state.

### Class BillboardComponent
record rec=0x027E5920 parent=Component (0xCB0F23F4) id=F73AA9DF size=0x10 factory=0x0091D7A0.
Family (1), direct `Component` child.
vtable 0x02594F90 = **44 slots** â€” the boundary candidate fires cleanly: `+0xB0` is the next head
`0x02595040`, whose own slot 0 `FUN_0091E010` is its dtor, and `vt_refs.tsv` line 2245 lists both
`0091E010` and `0091F880` for that head; after that table comes the ASCII `"::Graphic::C..."`. Same length
as `Component`, so **no added virtual**; 7 overrides.
Slot map: [00] dtor FUN_0091D7C0 stores `0x02594f90` and calls the Component dtor FUN_0070E5B0 -
part_00055.c:19140. [02] FUN_0091E060 = deserialise of **one flags field**: four separate stream bytes are
masked into bits 0,1,2,3 of the byte at +0xC (`xor`/`and 1`, `and 2`, `and 4`, `and 8`) after the parent
read FUN_00717C70 - part_00056.c:495. [03] FUN_0091D7F0 = clone through the record `PTR_PTR_027e5900`
( = 0x027E5920), copies the same four bits - part_00055.c:19156. [05] 0x0091D630 = `mov eax,[0x027e5900];
ret` (**bdis 0x51D630**) and `PE.dword(0x027E5900) = 0x027E5920` = the record. [07] 0x00408BA0 is
`jmp 0x005B1390` (**bdis 0x8BA0**) â€” an alias of the base slot 7 value, i.e. a non-override. [14]
FUN_00519850 pushes the constant **0x22** onto the caller's array (u16 count at +6, capacity field `+4 &
0x3fff`, same helper shape as `BowComponent` slot 14) - part_00013.c:2802. [31] FUN_0091EFE0 = the
render/submit path: FUN_00634F00([0x2ABE4D0]) gets the context, the owner's `+0xB0` object is the source,
the byte at +0xC selects the branch (bits 1,2,3), and three `movaps` rows of a 4x4 transform are copied -
**bdis 0x51EFE0** (not in the gamedb index).
Ctor FUN_0091D7A0 (part_00055.c:19128): parent ctor FUN_00717CD0, `*this = 0x02594F90`, and the flags byte
`+0xC = 0x0E` (bits 1,2,3 set, bit 0 clear).
Field: **+0xC 4-bit flags**, default 0x0E. Size 0x10 means there is nothing else.

### Class BoatAttributeComponent
record rec=0x029D7BB0 parent=GuidanceBuilderComponent (0x742302D6) id=FBDE5036 size=0x60
factory=0x016F42C0. Family (1) by parent chain, but **data-only**: it is a serialised attribute bag.
vtable 0x026EB3A8 = **45 slots**; both rules agree â€” the descriptor-getter rule reports 45, and `+0xB4` is
the next head `0x026EB45C` whose slot 0 `FUN_016F1040` stores `&PTR_FUN_026eb45c` (part_00193.c:5914).
(`vt.py` also offers `+0x118` = 70 slots; that head `0x026EB4C0` is the *next* class after the 25-slot
table at `0x026EB45C`, i.e. `FUN_016F1170` at part_00193.c:6018.) Slot 44 is `0x01243A70` (the empty
stub), so the class adds one no-op virtual over `Component`'s 44.
Slot map: [00] dtor FUN_016F0EE0 -> FUN_016E47F0: stores `0x026eb3a8`, releases the four refcounted arrays
at +0x10/+0x18/+0x20/+0x50 (their flag dwords at +0x14/+0x1C/+0x24/+0x54, bit 15 = "not mine"), then parent
dtor FUN_005EFBB0 - part_00192.c:26521. [02] FUN_016C9FB0 = deserialise: `FUN_005EFB70` parent read, then
the vector at +0x10 (element descriptor 0x029D2514, **stride 0x30**, count u16 at +0x16) element by
element, then +0x18 (stride 0x40, count +0x1E) - part_00192.c:4094. [03] FUN_016E4600 = clone through
`PTR_PTR_029d25d4` ( = record 0x029D7BB0) and parent clone FUN_005F1300, and it copies **everything**:
+0x10 (0x30 stride, desc 0x029D2514), +0x18 (0x40, desc 0x029D25D0), +0x20 (0x40, desc 0x029D2768),
+0x30 (one inline element, desc 0x029D276C), +0x50 (0x40, desc 0x029D2848), the dword at +0xC and the byte
at +0x58 - part_00192.c:26461. [05] FUN_0169E2A0 returns `PTR_PTR_029d25d4` - part_00190.c:1852.
[07] 0x010A7950 is `jmp 0x0169B590` (**bdis 0xCA7950**) - a forwarder, not a real override.
Ctor FUN_016F0E90 (part_00193.c:5809, reached from the factory FUN_016F42C0 at part_00193.c:8596): parent
ctor FUN_005EFB90, `+0xC = 0`, four `FUN_00a062a0` array inits, +0x30..+0x4F zeroed, byte +0x58 = 0.
Layout: `+0x0C` dword, `+0x10` vec(0x30) + u16 count `+0x16`, `+0x18` vec(0x40) + `+0x1E`, `+0x20` vec(0x40)
+ `+0x26`, `+0x30` inline element, `+0x50` vec(0x40) + `+0x56`, `+0x58` byte. Size 0x60.
This is the cleanest "copy, do not re-derive" target in wave 2: a 4-array attribute block whose element
types are named only by descriptors 0x029D2514/0x029D25D0/0x029D2768/0x029D276C/0x029D2848 (UNVERIFIED
what each element holds).

### Class BootLoadingComponent
record rec=0x02A92300 parent=FireItemComponent (0x44CB8949) id=37EE7A4E size=0x68
factory=0x01B90F10. Family (3), and it reads directly: **the boot loading screen**.
vtable 0x02721C98 = **46 slots** â€” identical in length to FireItemComponent, i.e. it **adds no virtual**;
9 overrides ([00],[02],[03],[05],[07],[18],[29],[30],[37]). The walk continues past slot 46 into a packed
run of 3-dword `PTR_LAB` interface tables (slot 46 = `0x01B71240` = `mov eax,0xEE591554; ret`, **bdis
0x1771240**; slot 48 = `0x01B80940` whose body is `*in_ECX = &PTR_LAB_02721790`), which is why
`vt.py` reports 85. **This settles `FireItemComponent = 46`** (the old "slot-0 installer says 64" candidate
is that interface block); the classes at `0x02721790`, `0x027217CC`, ... are interface tables whose slot 0
is a type-id getter and whose slot 2 is the destructor - *not* the `slot0 = dtor` contract of this bucket.
Slot map: [00] dtor FUN_01B87060 stores `0x02721c98`, releases the +0x34 handle, then the FireItem dtor
FUN_007FA430 - part_00242.c:7296. [02] FUN_01A1D660 (shared parent deserialise). [03] FUN_01B7A7A0 =
clone through `PTR_DAT_02a8fda8` and parent clone FUN_007F7710 - part_00241.c:7593. [05] FUN_01B70E90
returns `PTR_DAT_02a8fda8` - part_00241.c:791; `PE.dword(0x02A8FDA8) = 0x02A92300` = the record.
[18] FUN_01B9C130 = the per-frame loading tick - part_00243.c:6019: if byte +0x60 is set and the
progress pair (+0x58 current, +0x5C total) has reached the thresholds at +0x50/+0x54, it emits the Flash
call `FUN_01275300(L"showLoadingMessage", 0, msgIndex)` where msgIndex is the byte at +0x3C, then sets
+0x3D; separate branches call `vt[0x6C]` (slot 27) when +0x40 (byte) is set and `vt[0x70]` (slot 28) when
+0x3F is set. [29] FUN_01B7A7D0 = detach: FUN_007FA4A0, then if +0x41 FUN_004D1440 / FUN_004D1480 /
FUN_00428790 (restore the hidden subsystem) and clear +0x41 - part_00241.c:7606. [30] 0x01B70EA0 =
`mov eax,[0x4DD5F70]; mov [ecx+0x64],eax; ...+0x48..` (**bdis 0x1770EA0**). [37] FUN_01B70EC0 = the hide
path - part_00241.c:800: snapshots the two dwords behind +0x64 into +0x48..+0x54, zeroes +0x58/+0x5C,
clears +0x60, emits `FUN_00801690(L"hideLoadingMessage")` and sets +0x3F.
Ctor FUN_01B90F10 (part_00242.c:15810): FUN_007FC660 (FireItem ctor), `*this = 0x02721C98`, +0x34 = 0,
`FUN_00406A40(&DAT_01e3e160)`, +0x3C = 0, u16 +0x40 = 0, +0x48..+0x5C = 0, byte +0x60 = 0, +0x64 = 0.
Fields: `+0x34` handle, `+0x3C` message index, `+0x3D` shown flag, `+0x3E` suppress flag, `+0x3F` hide
pending, `+0x40` u16, `+0x41` restore flag, `+0x48..+0x54` a two-float rect, `+0x58/+0x5C` progress,
`+0x60` enabled, `+0x64` source handle. Size 0x68.

### Class BowComponent
record rec=0x02A2F200 parent=Component (0xCB0F23F4) id=5D322445 size=0xB0 factory=0x01912680
(-> FUN_01910D70, part_00216.c:14700). Family (1), direct `Component` child.
vtable 0x02703A58 = **44 slots**: slot 44 is the ASCII `"warehouse"` (`0x65726177` ...) so the table ends
there, and 44 = `Component`'s length, i.e. **no added virtual**; 8 overrides ([00],[02],[03],[05],[07],
[14],[36],[37]).
Slot map: [00] dtor FUN_0190C0E0 -> FUN_019063E0: stores `0x02703a58`, releases the two point arrays at
+0x94 and +0x9C (guard bits 15 of +0x98 and +0xA0, element count u16 at +0xA2), decrements the +0x18
refcount header, then the Component dtor FUN_0070E5B0 - part_00216.c:5510. [02] FUN_018F2EE0 =
deserialise **three dwords** into +0xC/+0x10/+0x14 with a 0xC-byte bounds check - part_00215.c:2962.
[03] FUN_018F2F30 = clone through `PTR_PTR_02a2bc04` ( = record 0x02A2F200) and parent clone FUN_00717D40,
copies the same three dwords - part_00215.c:2983. [05] FUN_018E8040 returns `PTR_PTR_02a2bc04` -
part_00214.c:15239. [07] 0x00408BA0 = `jmp 0x005B1390` (same alias as Billboard, non-override). [14]
FUN_01176720 pushes **0** onto the caller's array (identical helper to Billboard's slot 14, which pushes
0x22) - part_00133.c:5404: so slot 14 is "append this component's render/material id", and the id differs
per class. [36] FUN_019033E0 = attach - part_00216.c:2486: FUN_006C6FA0 -> FUN_005200C0 into +0x20,
FUN_006D7E90(0), FUN_006CDE90(0), clears bit 0 of the render object's +0x14, FUN_006CC150(1.0f), then the
parent attach FUN_00717DF0. [37] FUN_01906710 = detach - part_00216.c:5683: drops the +0x18 refcount,
resets +0x18 to `&DAT_04dd5f8c`, zeroes +0x1C/+0xA4/+0x20, calls FUN_01903470(1).
Ctor defaults: +0xC = **5**, +0x10 = **0.02f** (0x3CA3D70A), +0x14 = **2**, +0x18 = `&DAT_04dd5f8c`,
+0x80 = **100** (an HP/durability style default), +0xA4 = 0.
Fields: `+0x0C/+0x10/+0x14` the only serialised triple; `+0x20` the attached render object; `+0x94` and
`+0x9C` two refcounted point arrays with count `+0xA2`; `+0xA4`. What the arrays hold and what (5, 0.02, 2)
mean is UNVERIFIED (probe: find the writer of +0x94/+0x9C and the reader of +0x10).

### Class BreakableComponent
record rec=0x02A23660 parent=Component (0xCB0F23F4) id=44F8FD99 size=0x1A0 factory=0x018C8FB0
(-> FUN_018BCE20, part_00213.c:7578). Family (1). **The one gameplay-authoritative class of this wave.**
vtable 0x027001C8 = **46 slots**. Proof: a genuine class table starts at `0x027001C8 + 0xB8 = 0x02700280`
â€” `vt_refs.tsv` line 8725 lists it installed by FUN_018B01F0 (its real dtor) and FUN_018B5C20, and its
slot 1 is the attach stub `0x009F0AB0`, its slot 5 a getter; the descriptor-getter rule also reports 46.
So the class adds exactly **two** virtuals over `Component` (slots 44, 45). Do **not** use the `+0x1A0`
candidate (104 slots): that is three packed tables later and only coincides with the instance size.
Slot map: [00] dtor FUN_018B57E0 -> FUN_018AF020: stores `0x027001c8`, resets the two embedded
interface vptrs (+0x190 = `&PTR_LAB_026ffe90`, +0x184 = `&PTR_LAB_026d62ec`), releases +0x54, FUN_00542CC0,
resets +0x14 = `&PTR_FUN_026ff674`, releases +0x10 and +0xC refcount headers, Component dtor -
part_00212.c:6195. [02] FUN_018A6050 (deserialise, not read). [03] FUN_018AEFB0 = clone through
`PTR_PTR_02a20108` ( = record 0x02A23660) plus parent clone FUN_00717D40, and it copies **only four
fields**: +0xC, +0x10 (both refcounted via FUN_00A2D870), +0x14 and +0x2C (single objects via
FUN_00A27530) - part_00212.c:6177. [05] 0x018A60C0 = `mov eax,[0x02a20108]; ret` (**bdis 0x14A60C0**).
[07] 0x018B5810. [14] 0x01176720 (pushes 0). [21] 0x007356D0 = attach. [22] FUN_018DDC20 = reset to
unbroken: if +0x180 != 0 then +0x180 = 0, FUN_018B5750, FUN_00537F20(1) - part_00214.c:7208. [27]
FUN_018D9810 = state 1 -> 2 and **post an event**: allocates via FUN_00FA3590, sets payload +0x18 = owner
(this+8), +8 = 100, +0x10 = 1, and dispatches with FUN_00649FE0 - part_00214.c:3847. [44] FUN_018DFB10 =
the break handler - part_00214.c:8786: requires +0x180 == 0, takes the attack/weapon object at
param_1+0x34, decodes its `+0x9C` bitfield (bits 0..2 = kind, bits 3..8 = sub-id; **0x18/0x1B (24/27)** and
6 are special-cased), and unless the byte at owner+0x70 is set it runs FUN_018DDD00 plus a destruction
chain (FUN_018BD520, FUN_005774E0, FUN_0064A020, FUN_004096F0, FUN_018D3A70, FUN_01541930, FUN_007B0BA0,
FUN_0064D890, FUN_01135B40(0x80,0)) - i.e. instant-break versus damage. [45] FUN_018D95C0 = copies a
handle from the source object's `+0xC8` into a new state object and calls FUN_018C8F10 -
part_00214.c:3713.
Ctor FUN_018BCE20: Component ctor FUN_00717CD0, `*this = 0x027001C8`, +0xC and +0x10 = `&DAT_04dd5f8c`
refcount headers, +0x14 = `&PTR_FUN_026ff674` (embedded object), +0x18..+0x28 zero, +0x54 =
`&DAT_04dd5f8c`, +0x60 = `&PTR_FUN_026ff694`, +0x180 = 0, +0x184 = `&PTR_LAB_026da7e0`,
+0x188 = this, +0x18C = `&LAB_01a1dbd0`, +0x190 = `&PTR_LAB_027005b4`, +0x194 = this,
+0x198 = `&LAB_018a6d30`.
Layout: `+0x0C`/`+0x10` refcounted, `+0x14` and `+0x60` embedded objects, `+0x2C` a copied handle,
**`+0x180` break state (0 = intact, 1 = breaking, 2 = broken)**, `+0x184..+0x198` two `{vptr, this}`
listener blocks, `+0x1A0` instance size exactly. For a co-op sync, `+0x180` and the four cloned fields are
the whole replicated state.

### Class BreathLevelComponent
record rec=0x029E3928 parent=HUDModuleComponent (0x5028334A) id=F9B26B8B size=0x60 factory=0x0171B540.
Family (3), the Flash/HUD line â€” and the code says what it is: **the BreathMeter HUD widget**.
vtable 0x026ED810 = **50 slots**: slot 50 is the UTF-16 literal `"BreathMeter"` (dwords `0x00720042`,
`0x00610065`, ... at `0x026ED8D8`, i.e. `B`,0,`r`,0,`e`,0,`a`,0,`t`,0,`h`,0,`M`,0,`e`,0,`t`,0,`e`,0,`r`).
Because a subclass can never be shorter than its parent, `HUDModuleComponent <= 50`; with the
descriptor-getter rule's 50 this **settles the open question `HUDModuleComponent = 50`**. Overrides 11
slots: [00],[02],[03],[05],[07],[18],[21],[22],[29],[30],[46].
Slot map: [00] dtor FUN_0171B570 (part_00194.c:8773). [02] FUN_00F73820 is a **pure forwarder** to
FUN_014F1650 (HUD deserialise) - part_00109.c:668: no own serialised state. [03] FUN_0171B5A0 = clone
through `PTR_DAT_029e0808` and parent clone FUN_014F1690 - part_00194.c:8789; `PE.dword(0x029E0808) =
0x029E3928` = the record. [05] 0x01711B20 (not in the gamedb index). [07] FUN_0171B5D0 = base teardown
plus `FUN_007FA170(this+0x58)` (release the widget) - part_00194.c:8802. [18] FUN_0174E730 = parent tick,
then if the module state at +0x8 is 2 or 3 call FUN_0174BC30 - part_00196.c:20671. [21] FUN_0171B620 =
**create the widget on demand**: parent, then `if (this+0x58 == 0) FUN_007FC6E0(L"BreathMeter",
this+0x58)` - part_00194.c:8834. [22] FUN_0171B650 = release +0x58 then parent - part_00194.c:8849.
[29] FUN_0174E720 (FUN_0174BC30 + FUN_007FA4A0). [30] FUN_01AFB940. [46] FUN_0171B5F0 =
FUN_007F1B20() then `FUN_01801A80(obj+200) != 0`, a visibility test - part_00194.c:8815.
Field: **`+0x58` = the `BreathMeter` Flash widget handle**, the class's only state; size 0x60 leaves the
rest to `HUDModuleComponent`.

## Class notes (wave 3: 8 classes)

### Class BulkComponent
record rec=0x0274DF20 parent=Component (0xCB0F23F4) id=308358A4 size=0x80 factory=0x0047B8F0
(-> FUN_004709B0). Family (1), Component branch.
vtable 0x01E44090 = **45 slots**. Proof: slot 45 (`0x01E44144`) is a separate class head -- its ctor
FUN_00470160 writes `PTR_FUN_01e44144` and its dtor FUN_00471A40 writes it again (`vt_refs.tsv:215`), and
the two-slot table that head introduces is followed by the ASCII literal `Engine::EndFrame` at
`0x01E4414C`. **Neither head is installed by its own slot 0** (0x00470A50 is the deleting dtor that
tail-jumps to FUN_0046FA30), i.e. this is the E3 "stored by a non-slot-0 function" boundary case.
Slot map: [00] 0x00470A50 -> FUN_0046FA30 (stores `0x01E44090`, releases the +0x2C object, decrements the
refcount header at +0x40, releases +0x34, then FUN_0046DB80 / FUN_0070E5B0 = Component dtor) -
part_00005.c:11236. [01] 0x009F0AB0 attach stub. [02] FUN_004658E0 = deserialise: parent FUN_00717C70,
`FUN_009FBA00(+0x0C, 0x0274BF98)`, `FUN_009FDB00(+0x2C, 0x0274BF9C)`, array at +0x34 (stride 4) via
FUN_0040E400, byte +0x50, `FUN_009F55C0(0x0984415E, +0x40, 0x0274BFB0)`; then re-links the +0x2C object
(sets `obj+0x18 = this+0x0C`, `obj[7] = this`, calls its `vt[15]`) - part_00005.c:2473. [03] FUN_0046D960
= clone through `PTR_PTR_0274BFC0` (`PE.dword(0x0274BFC0) = 0x0274DF20` = this record) plus
FUN_00717D40 parent clone; copies +0x0C, +0x2C, +0x30, the +0x34 array (+0x38 count), +0x50 byte, +0x40 -
part_00005.c:9649. [05] 0x0045B6A0 = `mov eax,[0x0274BFC0]; ret` (**bdis 0x5B6A0**) = descriptor getter
returning the record. [07] FUN_0046DA80. [14] 0x0046AE80, [21] 0x007145C0, [23] 0x00714050 (shared
stubs, not read). [30] FUN_0046FB30 = tick: gated on bit 0x04000000 of +0x04, refreshes +0x48/+0x54/+0x58
then drives the +0x2C object through `vt[0x24]` and `vt[0x54]` - part_00005.c:11292. [35] FUN_00462B40 =
copies 8 dwords from owner(+0x08)+0x7C..+0x98 into the caller buffer and returns 1 - part_00004.c:13477.
[36] FUN_004659A0 and [40] FUN_00465A00 = snapshot owner +0x30/+0x34/+0x38 into +0x60/+0x64/+0x68, zero
+0x6C, and slot 40 additionally sets the byte +0x70 = 1 - part_00005.c:2504 and 2534. [37] FUN_0046FAF0,
[41] FUN_0046AFC0 = forward to the +0x2C object then FUN_0046AEF0. [44] 0x01426100 = `ret 4`, the single
virtual this class adds over Component (44 slots).
Layout: +0x0C embedded object (vptr `0x01E43F14`), +0x10 vector header {ptr, u16 cap +0x14, u16 count
+0x16} with (100, 1.0f) at +0x18/+0x1C, +0x20 second vector, +0x28 self pointer, +0x2C manager object,
+0x30, +0x34 dword array with u32 count +0x38, +0x40 object carrying the static refcount header
`&DAT_04DD5F8C`, +0x48 handle, +0x50 byte = 1, +0x54/+0x58, +0x60..+0x6C position snapshot, +0x70 byte.
Owner: who.py finds only the ctor FUN_004709B0 (part_00005.c:12101) and the vptr-store dtor FUN_0046FA30;
reflection factory 0x0047B8F0. Its immediate neighbour at 0x01E44144 is a 2-slot `Engine::EndFrame` task
table, so this class is a bulk manager, not a leaf component. What (100, 1.0f) on the first vector and the
0x04000000 bit on +0x04 mean is UNVERIFIED (probe: read +0x10/+0x18 on a live instance, watch +0x48/+0x54).

### Class BulkDepthMapComponent
record rec=0x0274E1A0 parent=Component id=0CD0830A size=0x1C factory=0x0046DC60 (= the ctor). Family (1).
vtable 0x01E43C58 = **44 slots**, i.e. Component + 0 new virtuals. Proof: slot 44 (`0x01E43D08`) is the
next class head, installed by FUN_0046B190 (ctor) *and* by its own slot 0 FUN_0046B1B0 (dtor) -
`vt_refs.tsv:204`; the descriptor-getter rule independently reports 44.
Slot map: [00] FUN_0046AFE0 dtor. [01] 0x009F0AB0. [02] FUN_00465B60 = deserialise: parent FUN_00717C70,
one dword into +0x0C, then array at +0x10 (stride 4) via FUN_0040E400 with u32 count +0x14 -
part_00005.c:2613. [03] FUN_0046B040 = clone through `PTR_PTR_0274C014` (`PE.dword = 0x0274E1A0` = this
record) plus FUN_00717D40; copies +0x0C and the +0x10 array - part_00005.c:7368. [05] 0x0045B6C0 =
`mov eax,[0x0274C014]; ret` (**bdis 0x5B6C0**). The rest of the table is the shared family stubs ([04]/[08]/
[09]/[42] 0x01243A70 `ret 4`, [10]/[16]/[43] 0x0169EB60 `ret 0`, [13]/[17] 0x017591A0 ret 1,
[21] 0x007145C0, [23] 0x00714050, [35] 0x009ED490, [36]/[37] 0x00717DF0/0x00717E10).
Ctor FUN_0046DC60: Component ctor FUN_00717CD0, `*this = 0x01E43C58`, +0x0C = 0 then 1.0f; size 0x1C leaves
nothing else. **State = the +0x0C dword/float and the +0x10 array (stride 4, u32 count +0x14)**, and those
are exactly what deserialise and clone touch.
Owner: ctor FUN_0046DC60 (part_00005.c:9809), dtor FUN_0046AFE0 (part_00005.c:7346); no static instantiator
(reflection, E1).

### Class BulkFishAvoidanceComponent
record rec=0x0278E280 parent=Component id=43E5CAF3 size=0x18 factory=0x0069AE80 (= ctor). Family (1).
vtable 0x01E5F018 = **44 slots**. Proof: slot 44 (`0x01E5F0C8`) is a distinct head installed by
FUN_00698C40 and by its own slot 0 FUN_00698C60 - `vt_refs.tsv:1195`; the getter rule agrees at 44.
vt.py's second candidate (62) crosses a *third* packed head (`0x01E5F110`, slot 0 FUN_00698CE0).
Slot map: [00] FUN_00698840 dtor. [01] 0x009F0AB0. [02] FUN_00696670 = deserialise: parent FUN_00717C70,
one dword into +0x0C then four bytes +0x10..+0x13 - part_00030.c:4064. [03] FUN_006966E0 = clone through
`PTR_PTR_0278C52C` (`PE.dword = 0x0278E280` = this record) plus FUN_00717D40, copying +0x0C and
+0x10..+0x13 - part_00030.c:4089. [05] 0x00694D70 = `mov eax,[0x0278C52C]; ret` (**bdis 0x294D70**).
[36] FUN_0069AEC0 and [37] FUN_0069E170 are the only other real overrides.
Ctor FUN_0069AE80: +0x0C = 1.0f, +0x10 = 0x01010101 (four bytes, all 1), +0x14 = `&DAT_04DD5F8C` (static
refcount header); size 0x18 exactly.
State = +0x0C dword, four boolean-ish bytes +0x10..+0x13, +0x14 refcount header. The name and the four
bools suggest per-species/per-school avoidance toggles but that is UNVERIFIED (probe: find the reader of
+0x10..+0x13).
Owner: ctor FUN_0069AE80 (part_00030.c:8513), dtor FUN_00698840 (part_00030.c:6245).

### Class BulkFishWorldComponent
record rec=0x02754AD8 parent=WorldComponent (0xDD4B9F35) id=05DB1DEA size=0x20 factory=0x004C03A0
(= ctor). Family (2), the WorldComponent branch - its slots have nothing to do with the Component layout.
vtable 0x01E47170 = **25 slots**. Proof: the table ends on a string, not on a table -- the dwords at
`0x01E471D4` are the ASCII literal `%s%s%s` (raw PE read) and `vt_refs.tsv` has no head there. The
getter rule's 45 is the E3b interleaved-literal failure mode (it scans past the string into a later table).
Slot map: [00] dtor FUN_004BC4E0. [01] 0x009F0AB0. [02] 0x01A75160 = `push ebp; mov ebp,esp; pop ebp;
jmp 0x01426140` (**bdis 0x1A75160**, part_00232.c:14755) and FUN_01426140 is itself only
`FUN_01243A70()` = `ret 4` (part_00163.c:7084), so **slot 2 reads nothing** - the class has no
deserialised state. [03] FUN_004BC480 = clone through `PTR_PTR_027533F8` (`PE.dword = 0x02754AD8` = this
record), parent clone FUN_00F71710, then `FUN_01455090(u16 at +0x16)` and `FUN_00A2B870(dst+0x10,
src+0x10, count +0x16)` copy the array - part_00008.c:20248. [05] 0x00496210 = `mov eax,[0x027533F8]; ret`
(**bdis 0x96210**). Everything else is a ret-stub.
Ctor FUN_004C03A0: WorldComponent ctor FUN_005D3840, `*this = 0x01E47170`, then two FUN_00A062A0
initialisers at +0x10 and +0x18; FUN_00A062A0 is literally `{ptr = 0; count word = 0}`
(part_00065.c:16576), i.e. each is an 8-byte vector header {data, u16 cap, u16 count}.
Layout: +0x10 and +0x18 two 8-byte vector headers; the +0x10 one is cloned, the +0x18 one is not.
Owner: ctor FUN_004C03A0 (part_00008.c:23755), dtor FUN_004BC4E0 (part_00008.c:20272).

### Class BulkWorldComponent
record rec=0x0276CEB8 parent=WorldComponent id=4601ADF1 size=0xA8 factory=0x00589CB0. Family (2).
vtable 0x01E51128 = **26 slots**. Proof: slot 26 (`0x01E51190`) is the ASCII literal `FXPostUpdate` (raw PE
read) and `vt_refs.tsv` has no head there, so the walk's stop is the table end, not a trailing zero. Again
neither head nor dtor is slot 0 (0x00585DD0 is the deleting dtor): the head is stored by FUN_00585D60
(ctor) and FUN_00583EE0 (dtor) - `vt_refs.tsv:691`.
Slot map: [00] 0x00585DD0 -> FUN_00583EE0: stores `0x01E51128`, frees the +0xA0 array with FUN_00578600
(8-byte stride, u16 count at +0xA6, flag bits 14/15 of the u32 at +0xA4), runs FUN_00576E10 twice (two
sub-object dtors), then the WorldComponent dtor FUN_005D16D0 - part_00017.c:17996. [01] 0x009F0AB0.
[02] FUN_00755FB0 = FUN_01426140 (a `ret 4` no-op) then reads one dword into +0x10 - part_00039.c:9406.
[03] FUN_0056B140 = clone through `PTR_PTR_0276BD60` (`PE.dword = 0x0276CEB8` = this record), parent clone
FUN_00F71710, copies **only +0x10** - part_00016.c:16558. [05] FUN_005698F0 returns `PTR_PTR_0276BD60` -
part_00016.c:15047. [15] FUN_0056D9F0 = if +0x10 != 0 push it through FUN_0070E8A0 then FUN_00917640 -
part_00017.c:1528. [16] FUN_0056B180 = if +0x10 != 0 call FUN_0070E8B0(this). [21] FUN_00585E00 =
FUN_009178A0 + FUN_00583F80. [24] FUN_0056B1A0 = if +0x10 != 0 call FUN_0091A580. [25] 0x0056D9E0 (mid-
function, no FUN_ row) = `mov eax,[ecx+0x10]; push eax; add ecx,0x14; call 0x00917640; ret`
(**bdis 0x16D9E0**) - pushes the count into the +0x14 holder.
Ctor FUN_00585D60: WorldComponent ctor FUN_005D3840, `*this = 0x01E51128`, +0x10 = 0, object at +0x14 via
FUN_0091B670, vector header at +0xA0 via FUN_00A062A0, then `FUN_0045BE70()->+0x324` is read, clamped to
0xFFFF and stored to +0x10 and handed to FUN_00917640.
Layout: +0x10 global-derived count (u32, clamp 0xFFFF), +0x14 count-holder object, +0x54/+0x58,
+0xA0 8-byte-element array (u16 count +0xA6, cap/flags +0xA4). **State worth syncing: +0x10 only.**

### Class CameraTipComponent
record rec=0x028FD718 parent=AbstractCameraTipComponent (0x348BAEE4) id=952EC58B size=0x38
factory=0x0123FC70 (= ctor). Camera branch.
vtable 0x026A4A50 = **44 slots**. Proof: slot 44 (`0x026A4B00`) is a separate class head whose own slot 0
FUN_0123FD40 stores it and calls FUN_009EE680 (base dtor) - part_00140.c:4809, `vt_refs.tsv:4805`; the
getter rule independently reports 44. **vt.py's 200-slot report is the worst over-read of this wave**:
after this table come FIFTEEN 11-slot tables at 0x2C spacing (`0x026A4B00`, `0x026A4B2C`, `0x026A4B58` ...
`0x026A4D68`), each with its own ctor/dtor pair (FUN_0123FD40/FUN_0123FD70/FUN_0123FDD0/...) and none of
them in the class registry.
Slot map: [00] dtor FUN_0123FCA0: stores `0x026A4A50`, FUN_014A9F70, then FUN_010A86C0 base dtor -
part_00140.c:4776. [01] 0x009F0AB0. [02] FUN_0123FC20 = deserialise: parent FUN_01046370,
`FUN_009FBA00(+0x0C, descriptor 0x028F62C0)`, then one byte into +0x34 - part_00140.c:4745. [03]
FUN_0123FCE0 = clone through `PTR_PTR_028F62C8` (`PE.dword = 0x028FD718` = this record), parent clone
FUN_005D1660, copies the +0x0C sub-object (FUN_00A27530) and the +0x34 byte - part_00140.c:4793. [05]
FUN_01238750 returns `PTR_PTR_028F62C8` - part_00139.c:25542. [07] FUN_01238760 = `(this+0x0C)->vt[7]`
then thunk_FUN_009f2eb0 - part_00139.c:25551. [40] FUN_01249D60 = calls **its own slot 42** (`+0xA8`) with
`((+0x04 & 0x04000000) == 0x04000000)` - part_00141.c:689. [41] 0x006DDA60 = `jmp 0x01426100`, a ret-4
no-op forwarder (**bdis 0x2DDA60**).
Ctor FUN_0123FC70: AbstractCameraTipComponent ctor FUN_010A86A0, `*this = 0x026A4A50`, FUN_014A9F00,
byte +0x34 = 1.
State = the +0x0C sub-object, whose descriptor cell `0x028F62C0` holds `0x028F6280` (a type descriptor, not a
class record - it is not in `components-other.records.tsv`), and the single byte +0x34; those are all that
deserialise and clone touch.

### Class CannonAttributesComponent
record rec=0x02A5DE18 parent=EntityAttributesComponent (0x8EDC23F4) id=9B1CF897 size=0x50
factory=0x019CE860. Different root from the rest of this wave: the base ctor is FUN_005D1640
(EntityAttributesComponent), not FUN_00717CD0.
vtable 0x0270FCF8 = **44 slots**. Proof: slot 44 (`0x0270FDA8`) is a separate head installed by
FUN_019CF0B0 (ctor) and by its own slot 0 FUN_019CF0D0 (dtor storing the head, then FUN_004D1590 /
FUN_00A1C980) - `vt_refs.tsv:9417`; the getter rule agrees at 44. vt.py's +0xD0/+0x118/+0x140/+0x168/
+0x190/+0x1E0 candidates are further heads of the same packed family (0x0270FDC8, 0x0270FE10, ...).
Slot map: [00] FUN_019CE870 dtor. [01] 0x009F0AB0. [02] FUN_019CE7C0 = deserialise of exactly **0x35
bytes**: byte +0x44, then three 16-byte blocks into +0x10/+0x20/+0x30, then a dword into +0x40 -
part_00225.c:4368. [03] FUN_019CE8A0 = clone through `PTR_PTR_02A5AF58` (`PE.dword = 0x02A5DE18` = this
record), parent clone FUN_005D1660, copying the same 0x35 bytes - part_00225.c:4432. [05] 0x019C5550 =
`mov eax,[0x02A5AF58]; ret` (**bdis 0x15C5550**). [07] 0x0169B590; [36]/[37] 0x00717DF0/0x00717E10 are
the shared parent stubs.
Ctor FUN_019C5560 defaults: +0x10 = (-2.5f, -2.0f, -1.0f, 0.0f), +0x20 = (2.5f, 4.0f, 2.0f, 0.0f),
+0x30 = (0, -1.0f, 0, 0), +0x40 = 0xFFFFFFFF, byte +0x44 = 0 - part_00224.c:15038.
State worth syncing: the three 4-vectors, the +0x40 handle and the +0x44 byte - exactly the serialised set.
What the vector triple means (limits vs min/max corners vs direction) is UNVERIFIED (probe: resolve the
+0x40 handle to a cannon object at runtime).

### Class ChainBladeComponent
record rec=0x02986880 parent=Component id=0654EA7A size=0x120 factory=0x014C0590. Family (1).
**The gameplay-authoritative class of this wave.**
vtable 0x026CB120 = **44 slots**. Proof: slot 44 (`0x026CB1D0`) is a separate class head - ctor
FUN_014B9AE0 writes `PTR_FUN_026cb1d0`, dtor FUN_014B26A0 writes it again (`vt_refs.tsv:6552`) and its own
slot 0 FUN_014B9B60 only delegates to FUN_014B26A0, so the slot-0 test alone would have missed it (E3
caveat); that 8-slot table then ends exactly at `0x026CB1F0` = AbstractHealthBarComponent's head (proven 52
slots in wave 1), which double-checks the arithmetic. vt.py's 52-slot candidate crosses into
AbstractHealthBarComponent and is wrong; the getter rule's 44 is right.
Slot map: [00] FUN_014B98B0 -> FUN_014B1830: stores `0x026CB120`, releases the +0x100 refcount header, runs
five FUN_006F8E80 sub-object dtors, releases +0x60/+0x64, then the Component dtor FUN_0070E5B0 -
part_00169.c:5186. [01] 0x009F0AB0. [02] FUN_014AA9A0 = deserialise: parent FUN_00717C70,
`FUN_009FC0B0(0x824A23BA, +0x60, 0x02981248)` and `(+0x64, 0x0298124C)`, then five link sub-objects at
+0x84/+0x9C/+0xB4/+0xCC/+0xE4 with descriptors 0x02981288/8C/90/94/98 - part_00168.c:21069. [03]
FUN_014B16D0 = clone through `PTR_PTR_02981204` (`PE.dword = 0x02986880` = this record), parent clone
FUN_00717D40, copies +0x60/+0x64 (FUN_00A2D870), bytes +0xFC/+0xFD, floats +0x68..+0x80, all five 16-byte
blocks +0x10..+0x5C and the five links (FUN_00A275A0) - part_00169.c:5113. [05] FUN_014AAA70 returns
`PTR_PTR_02981204` - part_00168.c:21106. [07] FUN_014B98E0 = reset: releases +0x60/+0x64 back to
`&DAT_04DD5F8C` and clears the five links with FUN_01800FC0 - part_00169.c:11921. [31] FUN_014B9980 = tick:
requires byte +0xFC != 0, owner +0x08 != 0 and bit 0x04000000 of +0x04, then reads `owner+0x5C -> +0x8A0`
and runs FUN_014AAA80 / FUN_014AAB10 / FUN_014B1AD0(v) / FUN_014B1B60(v) / FUN_014B1C00(v) /
FUN_014B1CD0 - part_00169.c:11961. [40] 0x014B1900, [41] 0x014B9970.
Ctor FUN_014B9780: Component ctor FUN_00717CD0, `*this = 0x026CB120`, five 16-byte zero blocks at
+0x10..+0x5F, +0x60/+0x64 = `&DAT_04DD5F8C`, seven floats +0x68..+0x80 (then +0x68 and +0x70 = 1.0f),
five links at +0x84/+0x9C/+0xB4/+0xCC/+0xE4 via FUN_006F79A0, u16 +0xFC = 0, +0x100 = `&DAT_04DD5F8C`,
two 8-byte objects at +0x104/+0x10C via FUN_014B5F30, and a 16-byte constant from `0x026C9880` into +0x50 -
part_00169.c:11841.
Layout: +0x10..+0x5C five 16-byte blocks, +0x60/+0x64 two refcounted handles, +0x68..+0x80 seven floats,
+0x84..+0xFB five 0x18-byte link sub-objects, +0xFC/+0xFD two flag bytes (slot 31 requires +0xFC != 0; the
meaning of +0xFD is UNVERIFIED), +0x100 refcount header, +0x104/+0x10C two objects, size 0x120.
For a co-op sync: the five links, the two handles and the +0xFC/+0xFD flags are the whole replicated state.

## Findings -- claim table
Every row needs an anchor.

| id | claim | evidence | grade |
|----|-------|----------|-------|
| COMPONENTS_OTHER-080 | ChainBladeComponent slot 31 FUN_014B9980 is the tick and it is gated on three things - byte +0xFC set, owner handle +0x08 non-null, and bit 0x04000000 of +0x04 - after which it reads owner+0x5C then +0x8A0 and drives FUN_014AAA80 FUN_014AAB10 FUN_014B1AD0 FUN_014B1B60 FUN_014B1C00 FUN_014B1CD0 | FUN_014B9980 part_00169.c:11961 | VERIFIED-DECOMP |
| COMPONENTS_OTHER-079 | ChainBladeComponent serialises exactly two refcounted handles at +0x60/+0x64 and five link sub-objects at +0x84/+0x9C/+0xB4/+0xCC/+0xE4 with descriptors 0x02981288/8C/90/94/98, and clone (descriptor 0x02981204 = its record) additionally copies the float block +0x68..+0x80, the five 16-byte blocks +0x10..+0x5C and bytes +0xFC/+0xFD | FUN_014AA9A0 part_00168.c:21069; FUN_014B16D0 part_00169.c:5113; FUN_014AAA70 part_00168.c:21106 | VERIFIED-DECOMP |
| COMPONENTS_OTHER-078 | ChainBladeComponent record 0x02986880 parent Component id 0x0654EA7A size 0x120 factory 0x014C0590; vtable 0x026CB120 is 44 slots and not 52 because 0x026CB1D0 at slot 44 is a separate 8-slot class installed by its ctor FUN_014B9AE0 and dtor FUN_014B26A0 while its own slot 0 FUN_014B9B60 only delegates, and that table ends exactly at 0x026CB1F0 = AbstractHealthBarComponent | components-other.records.tsv; vt_refs.tsv:6552; FUN_014B9AE0 part_00169.c:12029; FUN_014B9B60 part_00169.c:12055 | VERIFIED-DECOMP |
| COMPONENTS_OTHER-077 | CannonAttributesComponent serialises exactly 0x35 bytes - byte +0x44, three 16-byte vectors into +0x10/+0x20/+0x30 and a dword into +0x40 - and its ctor defaults them to (-2.5,-2,-1,0), (2.5,4,2,0), (0,-1,0,0), -1 and 0 | FUN_019CE7C0 part_00225.c:4368; FUN_019CE8A0 part_00225.c:4432; FUN_019C5560 part_00224.c:15038 | VERIFIED-DECOMP |
| COMPONENTS_OTHER-076 | CannonAttributesComponent record 0x02A5DE18 parent EntityAttributesComponent 0x8EDC23F4 id 0x9B1CF897 size 0x50 factory 0x019CE860; vtable 0x0270FCF8 is 44 slots because 0x0270FDA8 at slot 44 is installed by FUN_019CF0B0 and by its own slot 0 FUN_019CF0D0, and slot 5 is the getter mov eax,[0x02A5AF58] whose cell holds 0x02A5DE18 | components-other.records.tsv; vt_refs.tsv:9417; bdis 0x15C5550 | VERIFIED-DECOMP |
| COMPONENTS_OTHER-075 | CameraTipComponent holds only two pieces of state - the +0x0C sub-object whose descriptor cell 0x028F62C0 holds descriptor 0x028F6280 (a descriptor, not a class record), and the byte +0x34 (ctor default 1) - both of which are the only things deserialise FUN_0123FC20 and clone FUN_0123FCE0 touch, and its slot 40 FUN_01249D60 forwards the owner bit 0x04000000 to its own slot 42 | FUN_0123FC20 part_00140.c:4745; FUN_0123FCE0 part_00140.c:4793; FUN_01249D60 part_00141.c:689; PE.dword 0x028F62C0 | VERIFIED-DECOMP |
| COMPONENTS_OTHER-074 | CameraTipComponent record 0x028FD718 parent AbstractCameraTipComponent 0x348BAEE4 id 0x952EC58B size 0x38 factory 0x0123FC70; vtable 0x026A4A50 is 44 slots - slot 44 0x026A4B00 is a separate head whose own slot 0 FUN_0123FD40 installs it and calls the base dtor FUN_009EE680 - and the fifteen 11-slot tables packed after it at 0x2C spacing are what made vt.py report 200 | components-other.records.tsv; vt_refs.tsv:4805; FUN_0123FD40 part_00140.c:4809 | VERIFIED-DECOMP |
| COMPONENTS_OTHER-073 | BulkWorldComponent keeps the ONE serialised field at +0x10 - a global value read as FUN_0045BE70()->+0x324 and clamped to 0xFFFF by the ctor - and slot 25 0x0056D9E0 makes the same FUN_00917640(+0x10) call on the +0x14 holder that the ctor makes, while its +0xA0 array uses 8-byte elements with a u16 count at +0xA6 and cap flags at +0xA4 | FUN_00585D60 part_00017.c:18874; bdis 0x16D9E0; FUN_00583EE0 part_00017.c:17996 | VERIFIED-DECOMP |
| COMPONENTS_OTHER-072 | BulkWorldComponent record 0x0276CEB8 parent WorldComponent 0xDD4B9F35 id 0x4601ADF1 size 0xA8 factory 0x00589CB0; vtable 0x01E51128 is 26 slots - slot 26 0x01E51190 is the ASCII literal FXPostUpdate and no head exists there - and the head is installed by FUN_00585D60 (ctor) and FUN_00583EE0 (dtor) rather than by its slot 0 0x00585DD0 | components-other.records.tsv; PE bytes at 0x01E51190; vt_refs.tsv:691 | VERIFIED-DECOMP |
| COMPONENTS_OTHER-071 | BulkFishWorldComponent has no deserialised state at all: its slot 2 0x01A75160 is push ebp; mov ebp,esp; pop ebp; jmp 0x01426140 and FUN_01426140 is just FUN_01243A70 = ret 4, so only clone FUN_004BC480 copies the +0x10 vector (u16 count +0x16) it shares with the ctor | bdis 0x1A75160; FUN_01426140 part_00163.c:7084; FUN_01243A70 part_00140.c:6861; FUN_004BC480 part_00008.c:20248 | VERIFIED-DECOMP |
| COMPONENTS_OTHER-070 | BulkFishWorldComponent record 0x02754AD8 parent WorldComponent 0xDD4B9F35 id 0x05DB1DEA size 0x20 factory 0x004C03A0; vtable 0x01E47170 is 25 slots because the dwords at 0x01E471D4 are the ASCII literal %s%s%s and vt_refs.tsv has no head there, and the getter rule's 45 is an interleaved-literal over-read | components-other.records.tsv; PE bytes at 0x01E471D4; bdis 0x96210 | VERIFIED-DECOMP |
| COMPONENTS_OTHER-069 | BulkFishAvoidanceComponent state is exactly the dword +0x0C, four bytes +0x10..+0x13 (ctor default 0x01010101) and the static refcount header +0x14 - deserialise FUN_00696670 and clone FUN_006966E0 touch nothing else | FUN_00696670 part_00030.c:4064; FUN_006966E0 part_00030.c:4089; FUN_0069AE80 part_00030.c:8513 | VERIFIED-DECOMP |
| COMPONENTS_OTHER-068 | BulkFishAvoidanceComponent record 0x0278E280 parent Component id 0x43E5CAF3 size 0x18 factory 0x0069AE80; vtable 0x01E5F018 is 44 slots because 0x01E5F0C8 at slot 44 is installed by FUN_00698C40 and by its own slot 0 FUN_00698C60, and slot 5 mov eax,[0x0278C52C] returns the record | components-other.records.tsv; vt_refs.tsv:1195; bdis 0x294D70 | VERIFIED-DECOMP |
| COMPONENTS_OTHER-067 | BulkDepthMapComponent state is exactly the dword/float +0x0C (ctor default 1.0f) and the +0x10 array with 4-byte stride and u32 count at +0x14, which are the only fields its deserialise FUN_00465B60 and clone FUN_0046B040 touch | FUN_00465B60 part_00005.c:2613; FUN_0046B040 part_00005.c:7368; FUN_0046DC60 part_00005.c:9809 | VERIFIED-DECOMP |
| COMPONENTS_OTHER-066 | BulkDepthMapComponent record 0x0274E1A0 parent Component id 0x0CD0830A size 0x1C factory 0x0046DC60; vtable 0x01E43C58 is 44 slots (Component plus zero new virtuals) because 0x01E43D08 at slot 44 is installed by FUN_0046B190 and by its own slot 0 FUN_0046B1B0, and slot 5 mov eax,[0x0274C014] returns the record | components-other.records.tsv; vt_refs.tsv:204; bdis 0x5B6C0 | VERIFIED-DECOMP |
| COMPONENTS_OTHER-065 | BulkComponent slots 36 and 40 (FUN_004659A0 and FUN_00465A00) snapshot owner +0x30/+0x34/+0x38 into +0x60/+0x64/+0x68 and zero +0x6C, slot 40 additionally setting byte +0x70 = 1 and calling the +0x2C object vt[11], while slot 35 FUN_00462B40 copies owner +0x7C..+0x98 out into an 8-dword buffer | FUN_004659A0 part_00005.c:2504; FUN_00465A00 part_00005.c:2534; FUN_00462B40 part_00004.c:13477 | VERIFIED-DECOMP |
| COMPONENTS_OTHER-064 | BulkComponent's reflection trio is slot 2 FUN_004658E0 (reads +0x0C, +0x2C, the +0x34 array, byte +0x50 and +0x40 and re-links the +0x2C object), slot 3 FUN_0046D960 (clone through 0x0274BFC0 = record 0x0274DF20, copies the same six) and slot 5 0x0045B6A0 (mov eax,[0x0274BFC0]; ret) | FUN_004658E0 part_00005.c:2473; FUN_0046D960 part_00005.c:9649; bdis 0x5B6A0 | VERIFIED-DECOMP |
| COMPONENTS_OTHER-063 | BulkComponent record 0x0274DF20 parent Component id 0x308358A4 size 0x80 factory 0x0047B8F0 (ctor FUN_004709B0); vtable 0x01E44090 is 45 slots and not 47 because slot 45 0x01E44144 is a separate 2-slot class head installed by its ctor FUN_00470160 and dtor FUN_00471A40 while its slot 47 dword is the ASCII literal Engine::EndFrame at 0x01E4414C | components-other.records.tsv; vt_refs.tsv:215; FUN_00470160 part_00005.c:11604; PE bytes at 0x01E4414C | VERIFIED-DECOMP |
| COMPONENTS_OTHER-062 | A secondary vtable is laid out immediately before its primary head: 0x0270A9F0 is 0x0270AA00 - 0x10 and is installed as the +0x24 sub-object vptr by FUN_01985080, so vt.py over-reads a table that precedes such a class by the secondary slot count | FUN_01985080 part_00221.c:7149; FUN_019850B0 part_00221.c:7164; bdis 0x157C880 | VERIFIED-DECOMP |
| COMPONENTS_OTHER-061 | In this wave all eight classes return the class record itself from slot 5, through a global pointer cell rather than an immediate, and it is the same address their clone passes to FUN_00a38120, so the descriptor-not-record cases seen in wave 1 are a second convention and not the rule | bdis 0x51D630, 0xBFF550, 0x14A60C0 and PE.dword of cells 0x027E5900/0x028a440c/0x02a20108/0x02a8fda8/0x029e0808/0x02a2bc04/0x027997ec | VERIFIED-DECOMP |
| COMPONENTS_OTHER-060 | BreathLevelComponent slot 21 FUN_0171B620 lazily creates the Flash widget named BreathMeter at +0x58, and slots 7 and 22 release it, so +0x58 is the class only state | FUN_0171B620 part_00194.c:8834; FUN_0171B5D0 part_00194.c:8802; FUN_0171B650 part_00194.c:8849 | VERIFIED-DECOMP |
| COMPONENTS_OTHER-059 | BreathLevelComponent record 0x029E3928 parent HUDModuleComponent 0x5028334A id 0xF9B26B8B size 0x60 factory 0x0171B540; vtable 0x026ED810 is 50 slots because the UTF-16 literal BreathMeter starts at 0x026ED8D8 (slot 50), which also proves HUDModuleComponent = 50 | components-other.records.tsv; raw PE dwords at 0x026ED8D8 | VERIFIED-DECOMP |
| COMPONENTS_OTHER-058 | BreakableComponent clones only +0xC, +0x10, +0x14 and +0x2C (descriptor 0x02A23660, its own record); the embedded listener blocks at +0x184..+0x198 are installed by the ctor FUN_018BCE20 and are not cloned | FUN_018AEFB0 part_00212.c:6177; FUN_018BCE20 part_00213.c:7578 | VERIFIED-DECOMP |
| COMPONENTS_OTHER-057 | BreakableComponent slot 44 FUN_018DFB10 is the break handler: it requires +0x180 == 0 and decides instant break versus damage from the attacker +0x9C bitfield (bits 0..2 kind, bits 3..8 sub-id, special-cased 0x18, 0x1B and 6), then runs FUN_018DDD00 plus the destruction chain | FUN_018DFB10 part_00214.c:8786 | VERIFIED-DECOMP |
| COMPONENTS_OTHER-056 | BreakableComponent holds a 3-state break byte at +0x180: slot 27 FUN_018D9810 advances 1 to 2 and posts an event whose payload holds the owner at +0x18, 100 at +8 and 1 at +0x10, and slot 22 FUN_018DDC20 resets the state to 0 | FUN_018D9810 part_00214.c:3847; FUN_018DDC20 part_00214.c:7208 | VERIFIED-DECOMP |
| COMPONENTS_OTHER-055 | BreakableComponent record 0x02A23660 parent Component 0xCB0F23F4 id 0x44F8FD99 size 0x1A0 factory 0x018C8FB0 (FUN_018BCE20); vtable 0x027001C8 is 46 slots because 0x02700280 at +0xB8 is a real head installed by FUN_018B01F0 and FUN_018B5C20 with the attach stub in its slot 1 | components-other.records.tsv; vt_refs.tsv:8725; FUN_018BCE20 part_00213.c:7578 | VERIFIED-DECOMP |
| COMPONENTS_OTHER-054 | BowComponent slot 36 FUN_019033E0 stores the render object at +0x20, clears bit 0 of that object +0x14 and calls FUN_006CC150(1.0f) before the parent attach, while slot 37 FUN_01906710 is the matching detach that releases +0x18 and zeroes +0x1C/+0xA4/+0x20 | FUN_019033E0 part_00216.c:2486; FUN_01906710 part_00216.c:5683 | VERIFIED-DECOMP |
| COMPONENTS_OTHER-053 | BowComponent serialises exactly three dwords at +0xC/+0x10/+0x14 (ctor defaults 5, 0.02f and 2) and keeps two refcounted point arrays at +0x94 and +0x9C with guard bits 15 of +0x98/+0xA0 and a u16 count at +0xA2 | FUN_018F2EE0 part_00215.c:2962; FUN_019063E0 part_00216.c:5510; FUN_01910D70 part_00216.c:14700 | VERIFIED-DECOMP |
| COMPONENTS_OTHER-052 | BowComponent record 0x02A2F200 parent Component 0xCB0F23F4 id 0x5D322445 size 0xB0 factory 0x01912680 (which is FUN_01910D70); vtable 0x02703A58 is 44 slots because the ASCII literal warehouse starts at slot 44, and it adds no virtual over Component | components-other.records.tsv; raw PE dwords at 0x02703A58+0xB0; FUN_01910D70 part_00216.c:14700 | VERIFIED-DECOMP |
| COMPONENTS_OTHER-051 | BootLoadingComponent slot 37 FUN_01B70EC0 emits FUN_00801690 with the literal hideLoadingMessage, snapshots the handle at +0x64 into +0x48..+0x54, clears +0x60 and sets the hide-pending byte +0x3F | FUN_01B70EC0 part_00241.c:800 | VERIFIED-DECOMP |
| COMPONENTS_OTHER-050 | BootLoadingComponent slot 18 FUN_01B9C130 is the loading tick: when the byte at +0x60 is set and the progress pair +0x58/+0x5C reaches the thresholds +0x50/+0x54 it emits FUN_01275300 with the literal showLoadingMessage and the message index byte at +0x3C, then sets +0x3D | FUN_01B9C130 part_00243.c:6019 | VERIFIED-DECOMP |
| COMPONENTS_OTHER-049 | BootLoadingComponent record 0x02A92300 parent FireItemComponent 0x44CB8949 id 0x37EE7A4E size 0x68 factory 0x01B90F10; vtable 0x02721C98 is 46 slots and adds no virtual, which settles FireItemComponent = 46, and slot 46 onwards is a PTR_LAB interface block whose slot 0 is the id getter 0x01B71240 (mov eax,0xEE591554; ret) | components-other.records.tsv; bdis 0x1771240; FUN_01b80940 part_00242.c:1576 | VERIFIED-DECOMP |
| COMPONENTS_OTHER-048 | BoatAttributeComponent whole state is four refcounted arrays at +0x10 (stride 0x30, u16 count +0x16), +0x18 (0x40, +0x1E), +0x20 (0x40, +0x26) and +0x50 (0x40, +0x56), one inline element at +0x30, a dword at +0xC and a byte at +0x58, all copied by clone and all released by the dtor | FUN_016E4600 part_00192.c:26461; FUN_016E47F0 part_00192.c:26521 | VERIFIED-DECOMP |
| COMPONENTS_OTHER-047 | BoatAttributeComponent record 0x029D7BB0 parent GuidanceBuilderComponent 0x742302D6 id 0xFBDE5036 size 0x60 factory 0x016F42C0; vtable 0x026EB3A8 is 45 slots, the descriptor-getter rule and the next head 0x026EB45C installed by its slot-0 dtor FUN_016F1040 agreeing | components-other.records.tsv; FUN_016F1040 part_00193.c:5914 | VERIFIED-DECOMP |
| COMPONENTS_OTHER-046 | Slot 14 of a Component subclass appends one class-specific render id to a caller array (u16 count at +6, capacity bits at +4 and 0x3fff): Billboard FUN_00519850 pushes 0x22 while Bow FUN_01176720 pushes 0, and the Component base slot 14 is the empty stub 0x01243A70 | FUN_00519850 part_00013.c:2802; FUN_01176720 part_00133.c:5404; FUN_01243a70 part_00140.c:6861 | VERIFIED-DECOMP |
| COMPONENTS_OTHER-045 | BillboardComponent slot 31 FUN_0091EFE0 is the submit path: it takes the context from FUN_00634F00([0x2ABE4D0]), gates on bits 1/2/3 of the +0xC flags and the owner +0xB0 object, and copies three XMM rows of a 4x4 transform | bdis 0x51EFE0 | VERIFIED-DECOMP |
| COMPONENTS_OTHER-044 | BillboardComponent has exactly one field, a 4-bit flags byte at +0xC defaulting to 0x0E: slot 2 reads four separate stream bytes into bits 0..3 and slot 3 copies the same bits | FUN_0091D7A0 part_00055.c:19128; FUN_0091E060 part_00056.c:495; FUN_0091D7F0 part_00055.c:19156 | VERIFIED-DECOMP |
| COMPONENTS_OTHER-043 | BillboardComponent record 0x027E5920 parent Component 0xCB0F23F4 id 0xF73AA9DF size 0x10 factory 0x0091D7A0; vtable 0x02594F90 is 44 slots because 0x02595040 at +0xB0 is installed by its own slot-0 dtor FUN_0091E010 and ASCII text follows that second table | components-other.records.tsv; vt_refs.tsv:2245; FUN_0091E010 part_00056.c:472 | VERIFIED-DECOMP |
| COMPONENTS_OTHER-042 | BigScreensTextSurfaceComponent serialises nothing of its own: slot 2 FUN_013DDC00 is a pure forwarder to FUN_01A1D660 and slot 5 0x00FFF550 is mov eax,[0x028a440c] with PE.dword(0x028A440C) = 0x028A7648, the class record | FUN_013DDC00 part_00160.c:91; bdis 0xBFF550 | VERIFIED-DECOMP |
| COMPONENTS_OTHER-041 | BigScreensTextSurfaceComponent slot 18 FUN_01027B80 copies the source object +0xB8 string into a refcounted handle at +0x34 and emits the Flash call LsetText, or releases +0x34 and emits the empty string when there is no source | FUN_01027B80 part_00118.c:7159 | VERIFIED-DECOMP |
| COMPONENTS_OTHER-040 | BigScreensTextSurfaceComponent record 0x028A7648 parent AbstractSurfaceComponent 0xB42C323C id 0x07B316BE size 0x38 factory 0x01018CD0; vtable 0x0268C4B0 is 46 slots, slot-for-slot the parent table 0x027216B8 apart from 6 overrides, and slot 46 starts the packed 3-dword PTR_LAB block | components-other.records.tsv; FUN_01b71140 part_00241.c:944; vtdiff 0x0268C4B0 vs 0x027216B8 | VERIFIED-DECOMP |
| COMPONENTS_OTHER-039 | BendingObjectComponent ctor defaults are +0xC = 1000, +0x10 = 3, +0x30 = 1, +0x48 = 1.0f and refcount headers at +0x38/+0x3C, none of which are serialised | FUN_006F4120 part_00034.c:14773 | VERIFIED-DECOMP |
| COMPONENTS_OTHER-038 | BendingObjectComponent serialises one element at +0x4C (descriptor 0x027997F0) plus a vector at +0x50 with stride 0x110 and u16 count at +0x56 (element descriptor 0x027997E8) and three dwords at +0x40/+0x44/+0x48, and slot 3 clones exactly those | FUN_006ED380 part_00034.c:9461; FUN_006F43C0 part_00034.c:14919 | VERIFIED-DECOMP |
| COMPONENTS_OTHER-037 | BendingObjectComponent record 0x0279B3E8 parent InteractivePhysicComponent 0x138F82BB id 0x939B245D size 0x90 factory 0x006F42B0; vtable 0x01E64E38 is 85 slots because 0x01E64F8C is a real head installed by FUN_006F4B00 and FUN_006F4C50, the latter storing PTR_FUN_01e64f8c | components-other.records.tsv; vt_refs.tsv:1399; FUN_006f4c50 part_00034.c:15308 | VERIFIED-DECOMP |
| COMPONENTS_OTHER-036 | BarrelSoundComponent is 44 slots not 48: the four dwords after slot 43 are the secondary vtable 0x0270A9F0 of the class whose primary head is 0x0270AA00, its slot 0 being the adjustor thunk 0x0197C880 (sub ecx,0x24; jmp 0x019850b0) | FUN_01985080 part_00221.c:7149 writes in_ECX[9] = &PTR_LAB_0270a9f0; FUN_019850B0 part_00221.c:7164; bdis 0x157C880 | VERIFIED-DECOMP |
| COMPONENTS_OTHER-035 | BarrelSoundComponent tail slots 45-47 are the large UI helpers FUN_00803e50, FUN_00807140 and FUN_007fa2c0 while slot 44 FUN_0197c880 is not a function start; their role in this component is UNVERIFIED | vt.py 0x0270A940 slots 44-47; RESOLVED and SUPERSEDED by COMPONENTS_OTHER-036 | UNVERIFIED |
| COMPONENTS_OTHER-034 | BarrelSoundComponent slot 36 FUN_01989bd0 lazily allocates a 0xB0-byte sound object at +0x1E8 with a -2.0f/+2.0f distance box and back-pointers +0x17C = this+0x10 and +0x180 = owner | FUN_01989bd0 part_00221.c:11782-11825 | VERIFIED-DECOMP |
| COMPONENTS_OTHER-033 | BarrelSoundComponent serialises a reflected member at +0x10 (descriptor 0x02A47C84) and clones it through FUN_00a275a0, independently of the Component base fields | FUN_0197c390 part_00221.c:276; FUN_019842e0 part_00221.c:6653 | VERIFIED-DECOMP |
| COMPONENTS_OTHER-032 | BarrelSoundComponent record 0x02A4AD88 parent Component 0xCB0F23F4 id 0x4DC2733D size 0x1F0 factory 0x01984270; vtable 0x0270A940 is 48 slots because the next head 0x0270AA00 is installed by FUN_01985080 and FUN_019850b0 | components-other.records.tsv; part_00221.c:7153 and 7169 store PTR_FUN_0270aa00; LENGTH CORRECTED to 44 by COMPONENTS_OTHER-036 | VERIFIED-DECOMP |
| COMPONENTS_OTHER-031 | BallisticTrajectoryComponent slot 2 FUN_0060b780 reads seven dwords from the stream into +0x30..+0x48 with a bounds check on +0x14/+0x18, and slot 3 FUN_0060b8a0 copies both the +0x30 block and +0x10..+0x2C | FUN_0060b780 part_00023.c:13228; FUN_0060b8a0 part_00023.c:13300 | VERIFIED-DECOMP |
| COMPONENTS_OTHER-030 | BallisticTrajectoryComponent ctor sets +0x30 = 1.0f, +0x34 = 200.0f, +0x38 = 0, +0x3C = 200.0f, +0x40 = 0.05f, +0x44 = 1.0f, +0x48 = 0.25f, +0x4C = 1.0f and zeroes +0x10..+0x2C | FUN_0060b800 part_00023.c:13257-13279 | VERIFIED-DECOMP |
| COMPONENTS_OTHER-029 | BallisticTrajectoryComponent record 0x0277DFD0 parent Component 0xCB0F23F4 id 0x01A1C40E size 0x50 factory 0x0060B800; vtable 0x01E58448 is 63 slots, the next head 0x01E58544 being a member sub-object vtable of another class | components-other.records.tsv; vt_refs.tsv line 943; FUN_0060dd40 part_00023.c:15561 | VERIFIED-DECOMP |
| COMPONENTS_OTHER-028 | AvelineProgressTrackerFireComponent slot 50 FUN_01311ce0 is return param_1 == 5, and the class carries pending and fired bytes at +0xA8 and +0xA9 | FUN_01311ce0 part_00149.c:5304; FUN_01340770 part_00151.c:16668 | VERIFIED-DECOMP |
| COMPONENTS_OTHER-027 | AvelineProgressTrackerFireComponent slot 18 FUN_01340770 posts an event carrying 0xE4348BF9 and its own class id 0x1CEFA12B after looking up the object registered as crc32 AssassinSaveGameData under 0x94D6F8F1 | FUN_01340770 part_00151.c:16668-16698; crc32 of AssassinSaveGameData = 0x94D6F8F1 | VERIFIED-DECOMP |
| COMPONENTS_OTHER-026 | AvelineProgressTrackerFireComponent record 0x029272B0 parent ProgressTrackerFireComponent 0xB96F7A3A id 0x1CEFA12B size 0xAC factory 0x0131D200; vtable 0x026B19A8 is 52 slots because the next head 0x026B1A78 is installed by FUN_0131d2d0 and slot 51 is zero | components-other.records.tsv; FUN_0131d2d0 part_00150.c; vt_refs.tsv line 5386 | VERIFIED-DECOMP |
| COMPONENTS_OTHER-025 | AbstractWatercraftPhysicComponent slot 7 FUN_005efdb0 is a one-instruction forwarder jmp 0x00735820 | bdis 0x005EFDB0 (rva 0x1EFDB0) | VERIFIED-DECOMP |
| COMPONENTS_OTHER-024 | AbstractWatercraftPhysicComponent leaves nine virtuals at the shared not-implemented stub 0x00F17A13, which bdis shows pushing [0x4de0320] and calling [0x1e3a190] before an error path | bdis 0x00F17A13 (rva 0xB17A13); vt.py 0x026C6EE0 slots 90-120 | VERIFIED-DECOMP |
| COMPONENTS_OTHER-023 | AbstractWatercraftPhysicComponent adds no serialised state over RigidBodyComponent: slot 2 FUN_0146a310 and slot 3 FUN_0146a340 delegate to FUN_00738900 and FUN_00743c70, and slot 5 returns descriptor 0x02975F84 | FUN_0146a310 part_00166.c:2532; FUN_0146a340 part_00166.c:2555; FUN_0146a300 part_00166.c:2523 | VERIFIED-DECOMP |
| COMPONENTS_OTHER-022 | AbstractWatercraftPhysicComponent record 0x0297CAA0 parent RigidBodyComponent 0xC177D702 id 0x342886A8 size 0x160 factory 0 (abstract); vtable 0x026C6EE0 is 122 slots because the next head 0x026C70C8 is installed by FUN_014733a0 and slot 121 is zero | components-other.records.tsv; FUN_014733a0 part_00166.c; vt_refs.tsv line 6350 | VERIFIED-DECOMP |
| COMPONENTS_OTHER-021 | AbstractHealthBarComponent slot 15 FUN_017e7a60 registers both children by appending +0x58 and +0x64 to the caller pointer array, and slot 5 FUN_014ac930 is literally mov eax,[0x29843ac]; ret | FUN_017e7a60 part_00204.c:2043-2083; bdis 0x014ac930 | VERIFIED-DECOMP |
| COMPONENTS_OTHER-020 | AbstractHealthBarComponent dtor FUN_014ba920 switches the child vptrs at +0x58 and +0x64 to the base labels 0x026CAD98 and 0x026CADA4 and decrements the refcount at +0x74 | FUN_014ba920 part_00170.c:161-186 | VERIFIED-DECOMP |
| COMPONENTS_OTHER-019 | AbstractHealthBarComponent embeds two child components: ctor FUN_014c7870 writes vtable 0x026CB4C0 at +0x58 and 0x026CF8C0 at +0x64 and a static refcount header &DAT_04dd5f8c at +0x74 | FUN_014c7870 part_00170.c:11316-11330 | VERIFIED-DECOMP |
| COMPONENTS_OTHER-018 | AbstractHealthBarComponent record 0x02987140 parent HUDModuleComponent 0x5028334A id 0x494006D8 size 0x78 factory 0x014C7870; vtable 0x026CB1F0 is 52 slots because slot 52 at 0x026CB2C0 is the first dword of a UTF-16 literal, not a function | components-other.records.tsv; components-other.vt.py head 0x026CB1F0 53 | VERIFIED-DECOMP |
| COMPONENTS_OTHER-017 | AbstractGameplayCoordinatorWorldComponent has a secondary base vptr at +0x10 = 0x01E5DAE8 installed by its ctor, and its dtor FUN_00681fc0 tears the +0x6C list down before FUN_005d16d0 | FUN_00681f00 part_00029.c:11355; FUN_00681fc0 part_00029.c:11403 | VERIFIED-DECOMP |
| COMPONENTS_OTHER-016 | AbstractGameplayCoordinatorWorldComponent clone FUN_006859c0 uses descriptor 0x027899D4, copies the +0x68 byte and the +0x64 sub-object, and slot 26 FUN_006784f0 is the setter that releases and replaces +0x64 | FUN_006859c0 part_00029.c:14197; FUN_006784f0 part_00029.c:2346 | VERIFIED-DECOMP |
| COMPONENTS_OTHER-015 | AbstractGameplayCoordinatorWorldComponent owns an action object at +0x64 plus an enable byte at +0x68, and slot 16 FUN_0067b6d0 ticks an intrusive listener list at +0x6C calling vt[1] of each element | FUN_0067b6d0 part_00029.c:5047-5068; ctor FUN_00681f00 part_00029.c:11355 | VERIFIED-DECOMP |
| COMPONENTS_OTHER-014 | AbstractGameplayCoordinatorWorldComponent record 0x0278AA78 parent WorldComponent 0xDD4B9F35 id 0xD4451318 size 0x84 factory 0x00685980; vtable 0x01E5DB20 is 27 slots because 0x01E5DB8C is a different class table with descriptor 0x027899D8 against this class 0x027899D4 | components-other.records.tsv; FUN_00682060 part_00029.c:11441; FUN_006784e0 part_00029.c:2337 | VERIFIED-DECOMP |
| COMPONENTS_OTHER-013 | Abstract3DLayoutComponent dtor FUN_017d7120 stores 0x026F6CE0, releases the refcounted object at +0x34 and calls the parent dtor FUN_007fa430 | FUN_017d7120 part_00203.c:3130-3153 | VERIFIED-DECOMP |
| COMPONENTS_OTHER-012 | Abstract3DLayoutComponent adds exactly two virtuals over FireItemComponent: slot 46 FUN_017e2b40 tests the handles at +0x34 and +0x38, slot 47 FUN_017cd940 gates on the byte at +0x68 and the 64-bit value at +0x60/+0x64 | FUN_017e2b40 part_00203.c:14182; bdis 0x017cd940; vt.py diff 0x01E731E8 | VERIFIED-DECOMP |
| COMPONENTS_OTHER-011 | Abstract3DLayoutComponent record 0x02A03308 parent FireItemComponent 0x44CB8949 id 0x899A7FB8 size 0x70 factory 0 (abstract); vtable 0x026F6CE0 is 48 slots because the next head 0x026F6DA0 is installed by FUN_017d7190 | components-other.records.tsv; FUN_017d7190 part_00203.c:3170; vt_refs.tsv line 8302 | VERIFIED-DECOMP |
| COMPONENTS_OTHER-010 | AbstergoChallengesFireComponent slot 30 FUN_01420520 dispatches categorySelected and deletes the popped element | FUN_01420520 part_00163.c:2126-2144 | VERIFIED-DECOMP |
| COMPONENTS_OTHER-009 | AbstergoChallengesFireComponent slot 29 FUN_01420570 is the Flash page populate: it appends picked categories to the vector at +0x50 with count u16 at +0x56 and capacity bits at +0x54, then emits addCategory, setProgressionLevel from +0x5C and disableHacks | FUN_01420570 part_00163.c:2149-2243 | VERIFIED-DECOMP |
| COMPONENTS_OTHER-008 | AbstergoChallengesFireComponent overrides only slots 0,2,3,5,7,29,30 of the 50-slot MenuPageManagerComponent layout and adds no new virtual | components-other.vt.py diff 0x026DB570 0x026C0D98 50 | VERIFIED-DECOMP |
| COMPONENTS_OTHER-007 | AbstergoChallengesFireComponent record 0x02960C98 parent MenuPageManagerComponent 0x0D61DFE1 id 0x32F85371 size 0x60 factory 0x0141A380; vtable 0x026C0D98 is 50 slots because the next head 0x026C0E60 is installed by FUN_01416720 | components-other.records.tsv; FUN_01416720 part_00162.c:16065; vt_refs.tsv line 6063 | VERIFIED-DECOMP |
| COMPONENTS_OTHER-006 | Registry-neighbour distance is not a vtable length: AbstractHealthBarComponent would be 60 slots by distance to the next registry head but is 52, because 0x026CB2C0 holds UTF-16 text | vt.py 0x026CB1F0; component-other.vt.py head; HudPresentMinigameSphere head 0x026CB2E0 | VERIFIED-DECOMP |
| COMPONENTS_OTHER-005 | The descriptor-getter length rule fails on BallisticTrajectoryComponent, reporting 72 slots against the real 63, because the next packed table is a member sub-object vtable with no getter in its own slot 5 | vt.py; vt_refs.tsv line 943; FUN_0060dd40 part_00023.c:15561 sets in_ECX[0x18] = 0x01e58544 | VERIFIED-DECOMP |
| COMPONENTS_OTHER-004 | Clone slots allocate through FUN_00a38120 with a serializer descriptor that is a different address from the class record, e.g. BallisticTrajectoryComponent record 0x0277DFD0 vs descriptor 0x0277C6BC | FUN_0060b8a0 part_00023.c:13300; FUN_00609b60 part_00023.c:11320 | VERIFIED-DECOMP |
| COMPONENTS_OTHER-003 | Slot 1 of every table read in this bucket is FUN_009f0ab0, which stores this into param_1+0x30 and calls FUN_00a51360 with the literal ManagedObject and id 0xbb96607d | FUN_009f0ab0 part_00064.c:16320-16332; same address in all 8 vtables | VERIFIED-DECOMP |
| COMPONENTS_OTHER-002 | WorldComponent is a second root of this bucket: record 0x027779F0, parent ManagedObject, size 0x10, factory 0, and its subclasses share no slot values with the Component layout | components-other.records.tsv; AbstractGameplayCoordinatorWorldComponent record 0x0278AA78 parent 0xDD4B9F35 | VERIFIED-DECOMP |
| COMPONENTS_OTHER-001 | The Component family root record is Component at 0x027A2290: parent ManagedObject 0xBB96607D, id 0xCB0F23F4, instance size 0xC, factory 0x0071D000; its vtable 0x01E66E98 is 44 slots, slot 44 holding the float 0x3EAAAAAA rather than a pointer | components-other.records.py static dump; FUN_0070e5b0 part_00035.c:17757 stores 0x01E66e98 | VERIFIED-DECOMP |
| | | | |

## Data layouts (evidence only)
| type | offset | field | size | write site | read site | grade |
|---|---|--:|---|---|---|---|
| | | | | | | |

## Open questions / next probes
- [x] RESOLVED 2026-10-27 (wave 2): `BarrelSoundComponent` slots 44-47 are **not** its own. The two
      getters/helpers belong to the secondary vtable `0x0270A9F0` of the class at `0x0270AA00`, whose
      `+0x24` sub-object uses it; `FUN_01985080` writes `in_ECX[9] = &PTR_LAB_0270a9f0`. The class is
      44 slots. Claim-035/032 are corrected below; the general trap is written up in ENGINE-FACTS E3.
- [x] RESOLVED 2026-10-27 (wave 2): `FireItemComponent` true length is **46**, not 64. Its subclass
      `BootLoadingComponent` is slot-for-slot the same table length with 9 overrides, and slot 46 onward is
      a run of 3-dword `PTR_LAB` interface tables (slot 0 = type-id getter), not class tables.
- [x] RESOLVED 2026-10-27 (wave 2): `HUDModuleComponent` is **50 slots**. `BreathLevelComponent`, a
      subclass, ends at slot 50 where the UTF-16 `"BreathMeter"` literal starts, so the parent cannot be
      longer; the descriptor-getter rule says 50 as well.
- [x] RESOLVED 2026-10-27 (wave 2): `AbstractHealthBarComponent` slots 44/45 (`FUN_01522250`,
      `FUN_01522290`) are **inherited from `HUDModuleComponent`** â€” `BreathLevelComponent`, a sibling, has
      the identical pair at 44/45. They are not part of AbstractHealthBar's own two added slots (50, 51).
- [ ] `SwingRopeComponent` record 0x02A4AA88 parent id `0xFCA6294C` could not be resolved by crc32 over the
      .rdata/.data string set nor by the dictionary tried (`components-other.records.py --resolve`); brute
      force needs a wider name source (all `.rdata` UTF-16 strings too) before the chain can be written.
- [ ] `BendingObjectComponent`: what is in a 0x110-byte element (descriptor 0x027997E8)? Read that
      descriptor's record; also identify who writes the +0x94/+0x9C arrays of `BowComponent`.
- [ ] `BoatAttributeComponent`: five element descriptors (0x029D2514, 0x029D25D0, 0x029D2768, 0x029D276C,
      0x029D2848) name the array types; their records are in the data-params registry, not this bucket.
- [ ] `AbstractWatercraftPhysicComponent` slots 89-120 (33 virtuals): verify they belong to this table and not
      to a packed neighbour - the `0x0121BF30`/`0x0121BF50` pair in the corpus is `part_00139.c:3635/3648`,
      which is a different compilation unit from the rest of the class (part_00166).
- [ ] The 3-dword `PTR_LAB` interface blocks (`0x02721790`, `0x0270A9F0`, `0x01B71240`) are a *second*
      vtable contract: slot 0 = type-id getter, slot 1 = the not-implemented stub, slot 2 = destructor.
      Which engine subsystem consumes them (it is not the `ManagedObject` reflection loader) is unknown.
- [x] RESOLVED 2026-10-27 (wave 3): `BulkComponent` is **45 slots**. Slot 45 (`0x01E44144`) is a two-slot
      class head installed by FUN_00470160/FUN_00471A40, so walk slots 45-46 are the neighbour's own two
      entries, and the literal at slot 47 is `"Engine::EndFrame"` (16 bytes at `0x01E4414C`) - the earlier
      "Engine::EngineFrameGraph..." guess over-read a 16-byte string.
- [ ] `BulkComponent` slot 30 `FUN_0046FB30` reads the flag bit `0x04000000` of `+0x04`, `+0x48`, `+0x54`
      and `+0x58` and then calls `+0x2C`'s `vt[9]`/`vt[21]`; what the +0x2C manager object is (which class
      answers those slots) needs a probe or a vt_refs walk on its ctor, not a guess.
- [ ] `CannonAttributesComponent`: the +0x40 handle (-1 by default) and the three 4-vectors need a live
      read to name (limits vs min/max corners vs direction); the 0x35-byte stream layout is settled.
- [ ] `ChainBladeComponent` slot 40 `0x014B1900` and slot 41 `0x014B9970` are not in the gamedb index -
      disassemble them (bdis 0x10B1900 / 0x10B9970) before claiming what they do; the five link descriptors
      0x02981288/8C/90/94/98 are data-params records, so their element type is outside this bucket.
- [ ] The fifteen 11-slot tables after `CameraTipComponent` (`0x026A4B00` + n*0x2C) have ctors/dtors but
      **no class record** in the registry: are they the concrete camera-tip types (E1 registry gap) or
      sub-object interfaces? Settle by checking whether any of their ctors is reachable from a
      `FUN_00a38120` clone.
