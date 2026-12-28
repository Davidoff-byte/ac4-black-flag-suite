# 26 -- Event / EventSeed (derived)

> Owner agent: `.opencode/agents/ac4bf-events.md`
> Derived from the `@ac4bf-other` triage cluster "Event / EventSeed" -- source `data/other.census.tsv`
> 108 classes -- full list: `../data/events.classes.txt`
> **STATUS: in progress 2026-10-27**

## What this subsystem actually does
> Partial (first 24 of 108 classes, 2026-10-27). The spine below is proven; per-class detail is in the
> `### Class` blocks and the claim table.

**Two different things live in this bucket, and they are not the same kind of object.**

1. **Event** -- a *transient handle*: 8 bytes (`vptr`, refcounted payload pointer at `+0x04`), base
   vtable **`0x01E52FC8`**, base ctor `FUN_00650DF0` (`part_00027.c:5740`). It carries nothing but a
   reference to a shared payload; its virtuals are lifecycle only (dtor / no-op / read / clone /
   no-op / type-descriptor getter / returns-0 / bit-0 thunk / **clone handle** / id hash). Slot 8 in
   this family *clones the handle* (`FUN_0043A2E0`, `part_00003.c:6506`) -- it does not send anything.
2. **EventSeed** -- a *reflected, serialisable description* you can post repeatedly: 0x14 bytes, base
   vtable **`0x01E6872C`** (unregistered, no class id), base ctor `FUN_00735500`
   (`part_00037.c:15469`), fields `+0x04` refcounted payload, `+0x08` u32 (delay, seconds as float),
   `+0x0C` serialised object, `+0x10` flag byte. Registered subclasses add fields (`0x1C` when the
   unregistered second-level base `0x01E68E78`/`FUN_0073E590` is used). Slot 8 in this family
   *publishes* the seed into the engine dispatcher (`FUN_00FC8D30`, `part_00112.c:23355`).

**Reflection contract (E5) holds for every class read here, 16/16:** slot 2 = deserialise from the byte
stream (always with a remaining-bytes check), slot 3 = clone through `FUN_00A38120(class descriptor,
allocator)`, slot 5 = `mov eax,[descriptor]; ret` type-descriptor getter, slot 6 = `return 0`. The
class descriptor's `+0x0C` string, `+0x14` id (== `crc32(name)`, E7) and `+0x18` instance size all
cross-check against the ctor field writes, and the record's `+0x30` factory is exactly the ctor
`who.py` finds (16/16) -- with the refinement that two of them are one-jump thunks to the ctor body
(`0x01904C20` = `jmp 0x018FC0A0`, `0x01305D70` = `call 0x01302700`), which re-confirms E1 for this bucket.

**Transport.** Publishing goes through `FUN_007431E0` (`part_00038.c:10733`, 16 static callers) into
`DAT_02ABEAC4`, a 0x120-byte **global event dispatcher allocated by `FUN_00450EA0`**
(`part_00003.c:22797`) with three vectors: 4-byte handles at `+0x00` (immediate), a sorted
`(event class id -> bucket)` map at `+0x08` (u16 count at `+0x0E`), and 0x30-byte **timed entries** at
`+0x40` (u16 count at `+0x46`). Delivery to subscribers is `FUN_00796470(listener, event, flag)`
(`part_00042.c:1888`): it takes the event's **slot 5 type descriptor**, reads the class id from
descriptor `+0x14`, binary-searches the listener's id map and calls **slot 1 of every registered
callback with the event**. That is why slot 5 must be a real descriptor getter: it is the dispatch
key. `FUN_006E5470` (`part_00034.c:4304`, 323 callers) returns a singleton **`Channel`**
(vtable `0x01E5CBD0`, class id `6D44B7DB`, 0x80 bytes, ctor `FUN_006687F0`) that publish uses as the
routing channel.

**The tick (E12 closed).** `DAT_02ABEAC4` is driven once per frame by the engine task list:
`FUN_00470B00` (`part_00005.c:12178`) is the whole frame-task registration table, and it registers the
task **`Engine::StepDispatchEvents`** (strings `0x01E44234` / `0x01E44250`) with the function pointer
`0x0045C130`, which is only `mov ecx,[0x2abeac4]; jmp 0x00455AC0` and has **zero** direct call sites.
`FUN_00455AC0` (not in the C corpus) is the dispatcher's step: it walks the `0x30`-byte timed entries at
`+0x40` (count `+0x46`), drops cancelled entries, copies expired ones into a local vector and dispatches
them, then drains the immediate 4-byte handle vector at `+0x00` (count `+0x06`) by calling **slot 1 of
every handle**. So slot 1, not slot 8, is what an *event handle* does when it is actually consumed.

**THE TWO BASES ARE NAMED (wave 3).** The class record's `+0x10` is the parent class id (E1 correction),
and it resolves the two unregistered bases by crc32 (E7): `crc32("Event") = 0xFA6F25A3` is the `+0x10` of
`CinematicEvent` and `CoordinatorBaseTestEvent`, and `crc32("EventSeed") = 0x3AE012B2` is the `+0x10` of
`CriticalMessageClearMessageEventSeed`. So vtable `0x01E52FC8` is class **`Event`** and `0x01E6872C` is
class **`EventSeed`**. `CustomActionDangerEvent` carries `0x0FC1F98C` there, which is exactly
`CustomActionReactionEvent`'s id and exactly the table its dtor chains to -- the record and the code agree.

**A THIRD base nobody had listed: `UIEvent`** (vtable `0x01E56EFC`, descriptor `0x02778D40`, id
`F89B9074` == `crc32("UIEvent")`, size 8, **no factory**, 10 slots, ctor `FUN_005F0190`). It is missing
from `vt_class_map.txt`, so it is missing from the 108-class census -- but **353 constructors call
`FUN_005F0190`**, so 353 classes in this binary are UIEvent descendants. `CinematicEvent`'s neighbour
`SyncPointReachedEvent` (`0x01E56ED4`) is a second such invisible class. Lesson: this bucket's census is
*vtable-registry* based and the registry omits base classes.

**`slot[2]` stream tags are class ids, not magic numbers (wave 3).** The u32 "tag" a slot-2 reader
compares against is `crc32` of the payload's class name, so it names the payload with no symbols:
`0x0984415E` = **Entity** (`BendingObjectSoundEvent +8`, `CannonballHitEventCondition +0x34`),
`0x5FDACBA0` = **Mission** (`CameraControlPanelStartEavesdropEvent +8`), `0xBB96607D` =
**ManagedObject** (`AccomplishmentEvent +4`). This retro-names payload types that earlier waves could only
call "an object with tag X".

**The "+0x08 lane" of `DAT_02ABEAC4` DOES NOT EXIST (wave 3, closes the last gap).** `FUN_00450EA0`
`bdis` proves the dispatcher is `0x48` bytes, not `0x120`: vector header at `+0x00`, a **0x1C-byte lock**
at `+0x08`, a **second 0x1C-byte lock** at `+0x24`, vector header at `+0x40`. The lock ctor
`FUN_00AC70E0` writes `self+4` into `+0` and calls `InitializeCriticalSectionAndSpinCount(+4, 0x1000)`, so
the bytes at `+0x08` look exactly like an empty vector (pointer `->` itself, count 0) -- which is what
both this bucket (EVENTS-006) and `@ac4bf-ui-hud` read as "an id->bucket map with count at `+0x0E`". They
were reading a `CRITICAL_SECTION` (`+0x0C` DebugInfo, `+0x10` LockCount, `+0x20` SpinCount = 0x1000). That
is why 19 references turn up and **none iterates it: there is nothing there to drain.**
The real array-at-`+8` / count-at-`+0x0E` structure is the **listener map object** consumed by
`FUN_00454710`. And the request path is not a separate lane at all: publishing pushes a **0xC request
node** onto the same `+0x00` vector, whose slot 1 (`0x00455F30`) unwraps the node and calls
`FUN_00454710(event, node+4)` -- delivered by the very pump drain that was already mapped.

**Lifetime.** No event here is a long-lived world object: the "Event" classes are 8-0x1C-byte transient
handles, produced by per-class helpers that do `FUN_00418A80(size, 4)` -> ctor -> append into the global
object list `DAT_02AC1FBC` (count in the low u16 of `DAT_02AC1FC0`), which is the deferred-destruction
list (E10), not a queue. `AttackPacingEvent` and `BendingObjectSoundEvent` were both traced to such a
helper (`FUN_01938FE0`, `FUN_006EDA60`), and the two are byte-for-byte the same boilerplate with a
different size/ctor. The counters that actually *look* at event data are separate `...Monitor` objects
(`AccomplishmentEventMonitor` is a match-and-accumulate counter, claim EVENTS-013).

### Seed questions (state after 24 classes)
1. **Shared base / dispatch** -- answered above: two bases (`0x01E52FC8` Event, `0x01E6872C` Seed),
   dispatch is by slot-5 type descriptor plus a per-listener id map.
2. **Owner** -- constructors have 0 static callers as expected (E1); allocation is the reflection
   factory in slot 3 and, for the Event handles, 8x4 pool blocks in slot 8
   (`FUN_0043A2E0`, `FUN_00744C10`). The dispatcher is a boot-time singleton (`FUN_00450EA0`), and the
   per-class *producer* helpers exist as `FUN_00418A80(size,4)` + ctor + append into the global
   object list `DAT_02AC1FBC` (count low u16 of `DAT_02AC1FC0`), e.g. `FUN_01938FE0` for
   `AttackPacingEvent` and `FUN_006EDA60` for `BendingObjectSoundEvent`.
3. **Gameplay vs data-only** -- Seeds and Monitors are reachable config objects (they appear in
   `Accomplishment*` gameplay tables and are cloned per instance); plain "Event" classes are the
   transient handles the gameplay code posts. Of the 16 read: `AttackPacingEvent` (fight pacing),
   `BendingObjectSoundEvent` (audio), `BloodSplatterEvent` (combat FX), the four
   `CameraControlPanel*` events (camera/eavesdropping UI) and the two `...EventCondition` classes
   (`CannonballHitEventCondition` is an AI condition bound to `Attacker`/`Target`).
4. **State for a mod / co-op sync** -- a Seed's identity is (class id from slot 5, `+0x04` payload,
   `+0x08` delay, `+0x0C` object); a Monitor's is (id `+0x08`, sub-id `+0x0C`, two flags `+0x10`/
   `+0x11`, counter `+0x14`); an Event handle's is the class id plus its value fields, which are all
   plain u32/object slots at `+0x08`..`+0x18` (see the data-layout table). Those are the fields a sync
   layer would have to reproduce.

## Class inventory (108 classes)

| class | vtable | class id | slots dumped | slots read | status |
|---|---|---|--:|--:|---|
| `AFSEventSeed` | `0x02688BFC` | 6024D50B | 200 | 13 | read |
| `AccomplishmentActionSendEvent` | `0x01E5A4E0` | 799939E6 | 9 | 9 | read |
| `AccomplishmentEvent` | `0x01E68380` | 4836F507 | 10 | 10 | read |
| `AccomplishmentEventMonitor` | `0x026A7CF0` | DE912BC9 | 55 | 22 | read |
| `AccomplishmentStateUpdateEvent` | `0x01E40C30` | 90CEB731 | 32 | 10 | read |
| `ActivateEvent` | `0x01E5C570` | B0011C8A | 41 | 10 | read |
| `AssassinAccomplishmentEventCondition` | `0x02710150` | 218EEC30 | 45 | 26 | read |
| `AssassinAccomplishmentEventSeed` | `0x026C1FE0` | ED892953 | 23 | 14 | read |
| `AttackPacingEvent` | `0x02724BEC` | 71B761ED | 10 | 10 | read |
| `BendingObjectSoundEvent` | `0x01E41668` | 0D30A3BD | 10 | 10 | read |
| `BloodSplatterEvent` | `0x026A8BD0` | D84E267F | 10 | 10 | read |
| `BroadcastingEventCondition` | `0x027038A0` | D64A941F | 26 | 12 | read |
| `CameraControlPanelInputEvent` | `0x02697158` | AEF2217A | 10 | 10 | read |
| `CameraControlPanelStartEavesdropEvent` | `0x0271C3F8` | 8FB4D164 | 10 | 10 | read |
| `CameraControlPanelToggleCameraStateEvent` | `0x02689178` | AD3F54D2 | 10 | 10 | read |
| `CannonballHitEventCondition` | `0x026AD2E8` | 8C9BCE6C | 26 | 13 | read |
| `CinematicEvent` | `0x01E56EAC` | 6EFDDD06 | 184 | 10 | read |
| `ConvoyTravelResultEvent` | `0x026890F4` | 11E49CE3 | 200 | 10 | read |
| `CoordinatorBaseTestEvent` | `0x01E5C494` | CEEEC763 | 10 | 10 | read |
| `CrewEvent` | `0x026F0164` | 1C873104 | 40 | 10 | read |
| `CriticalMessageBaseUIEvent` | `0x026C355C` | 9B091C03 | 106 | 10 | read |
| `CriticalMessageClearMessageEventSeed` | `0x026C3608` | 7057E680 | 63 | 14 | read |
| `CustomActionDangerEvent` | `0x0269F2E4` | 769F485A | 24 | 9 | read |
| `CustomActionReactionEvent` | `0x0269D520` | 0FC1F98C | 200 | 9 | read |
| `DeadBodyEvent` | `0x026A874C` | 1DD13482 |  |  | queued |
| `DeferredCastResultEvent` | `0x01E4B138` | 75451017 |  |  | queued |
| `DisplayLoadingIconEvent` | `0x02688A30` | 1A4B6990 |  |  | queued |
| `DistractedEvent` | `0x026E4840` | 36949D96 |  |  | queued |
| `DropObjectEvent` | `0x0270A6E0` | 46D8B31E |  |  | queued |
| `EngineEvent` | `0x01E3F8FC` | 4BED1C90 |  |  | queued |
| `EngineLoadWorldEvent` | `0x01E3FC4C` | 56F6A62D |  |  | queued |
| `FacialCustomActionSoundEndedEvent` | `0x026E48EC` | 46F595EF |  |  | queued |
| `FallEvent` | `0x01E55238` | 58ADF508 |  |  | queued |
| `FightEvent` | `0x027254D0` | 4E671E27 |  |  | queued |
| `FightPerformActionsPatternEvent` | `0x026DD5C4` | DC106002 |  |  | queued |
| `FightSuggestActionEvent` | `0x026F38A8` | B824AF26 |  |  | queued |
| `GaugeIconEvent` | `0x026889D4` | 8B7A0FDA |  |  | queued |
| `GlyphContinueEvent` | `0x02688678` | 2984DC0F |  |  | queued |
| `GrabMoneyChestEvent` | `0x026B1580` | 0D54905F |  |  | queued |
| `HackingOutroHUDAnimationFinishedEvent` | `0x026CECEC` | 4313A169 |  |  | queued |
| `HideCrewMeterEventSeed` | `0x026F3ADC` | C509111A |  |  | queued |
| `HideQTEIconEvent` | `0x02688978` | 4B05FFAE |  |  | queued |
| `HideReticuleIconEvent` | `0x02688B6C` | 882A48D6 |  |  | queued |
| `HideWantedLevelEvent` | `0x026A5944` | B83B1710 |  |  | queued |
| `InventoryItemContainerUpgradeFinishedEvent` | `0x027219C4` | C9610F30 |  |  | queued |
| `MTScriptedCommandEvent` | `0x027034CC` | A185D5CD |  |  | queued |
| `MapElementActivateEventSeed` | `0x026C7BD0` | D04256ED |  |  | queued |
| `MapElementPositionRotationEventSeed` | `0x026C7E74` | 6561E047 |  |  | queued |
| `MapIconAddEntityEvent` | `0x026C72C8` | 6EBB9CF8 |  |  | queued |
| `MapIconAddEntityEventSeed` | `0x026C7374` | FE5508C8 |  |  | queued |
| `MapIconAddMetaDataEvent` | `0x026C74FC` | 2875E3BF |  |  | queued |
| `MapIconAddZonePrimitivesEventSeed` | `0x026C7D3C` | 2D14E1A8 |  |  | queued |
| `MapIconClearCustomMarkerEventSeed` | `0x026C7DD8` | 86D05B2E |  |  | queued |
| `MapIconClearEntitiesEventSeed` | `0x026C7CD4` | 86323F77 |  |  | queued |
| `MapIconDeactivateEventSeed` | `0x026C7C04` | E71C4342 |  |  | queued |
| `MapIconDisplayHudIconEventSeed` | `0x026C7E0C` | 3115D5F5 |  |  | queued |
| `MapIconLayerEventSeed` | `0x026C7E40` | 5B9208C9 |  |  | queued |
| `MapIconManualPositionEventSeed` | `0x026C7D70` | 8512BDC5 |  |  | queued |
| `MapIconRemoveEntityEventSeed` | `0x026C73A8` | 47AA6A67 |  |  | queued |
| `MapIconRemoveMetaDataEventSeed` | `0x026C7580` | E7DE40E9 |  |  | queued |
| `MapIconSetCustomMarkerEventSeed` | `0x026C7DA4` | F70FEC89 |  |  | queued |
| `MapIconSetEntitiesEventSeed` | `0x026C7CA0` | 7C70F3B7 |  |  | queued |
| `MapIconSetEntityEventSeed` | `0x026C7C6C` | B4A3CA8E |  |  | queued |
| `MapIconSetFieldsEventSeed` | `0x026C7C38` | 88F5567A |  |  | queued |
| `MapIconStackEvent` | `0x026C7EA8` | 14DD756F |  |  | queued |
| `MapIconStackEventSeed` | `0x026C73DC` | FB866EF9 |  |  | queued |
| `MapIconTreasureMovingEvent` | `0x026C7478` | FD46E74D |  |  | queued |
| `MapIconWorldGateEventSeed` | `0x026C7410` | 731BCE26 |  |  | queued |
| `MapIconWorldGateIconEventSeed` | `0x026C7444` | F4B248FD |  |  | queued |
| `MapIconZoneAddTriggerEventSeed` | `0x026C7D08` | 8F7BB58C |  |  | queued |
| `MapIconZoneScaleEvent` | `0x026C75B4` | 6A3F6EA0 |  |  | queued |
| `MayanPuzzleSelectLeverEventMonitor` | `0x026DF390` | 6065A0C2 |  |  | queued |
| `MiniFightEvent` | `0x0270A73C` | E9894F21 |  |  | queued |
| `OverrideAmbienceBoxWallaEvent` | `0x026B5944` | 172DB613 |  |  | queued |
| `OverrideWallaDensityEvent` | `0x026B9FA8` | 38D836EC |  |  | queued |
| `PickPocketStoppedEvent` | `0x026FF920` | 83D9BB78 |  |  | queued |
| `PlayerEnterDockMusicEvent` | `0x0269E684` | 2EFA1BAC |  |  | queued |
| `PlayerShipRespawnRequestEvent` | `0x0271614C` | C6A53F19 |  |  | queued |
| `PlayerWealthEvent` | `0x02689D84` | 13107B62 |  |  | queued |
| `PresentDayBigScreensFxEndedEvent` | `0x0269AB9C` | DA7F9648 |  |  | queued |
| `PresentDayBigScreensFxTextFadeOutStartEvent` | `0x0269AC7C` | FDAF0B0D |  |  | queued |
| `PresentDayElevatorResponseEvent` | `0x026CEB20` | E39F0EBD |  |  | queued |
| `PresentDayMinigameBaseEvent` | `0x026CF538` | 7E9BF588 |  |  | queued |
| `PresentDayMinigameLinesEventSeed` | `0x026CF504` | 5C551BC1 |  |  | queued |
| `PresentDayMinigamePrimesEventSeed` | `0x026CEBA4` | FE568A7A |  |  | queued |
| `PresentDaySoundMessageEvent` | `0x026CEBD8` | 1E7DE8E7 |  |  | queued |
| `ProgressEvent` | `0x025AA648` | 14BD3184 |  |  | queued |
| `ProximityEvent` | `0x01E5D8F0` | 7502B30C |  |  | queued |
| `QuickTimeEventIcon` | `0x026E0D78` | D55DBC98 |  |  | queued |
| `ReferencingEvent` | `0x01E5C4C0` | CB9B3D2F |  |  | queued |
| `RepairArmorEvent` | `0x0271F164` | 1BDE20D0 |  |  | queued |
| `SceneStartedEvent` | `0x01E68450` | 5E1A6903 |  |  | queued |
| `SendEventAction` | `0x01E625C0` | F950075E |  |  | queued |
| `SendEventClip` | `0x01E692C0` | E425EE6C |  |  | queued |
| `SendSoundEventAction` | `0x01E66F70` | FEBD2C9C |  |  | queued |
| `ShowDateTimeLocationInformationEventSeed` | `0x02688BC8` | 7DCE9DBC |  |  | queued |
| `ShowQTEIconEvent` | `0x026888C0` | D5611919 |  |  | queued |
| `ShowWantedLevelEvent` | `0x026A58E8` | 83D7DDC1 |  |  | queued |
| `SkipCinematicEvent` | `0x01E572F8` | 82FC8077 |  |  | queued |
| `SourceMusicSceneControlEvent` | `0x0269E5A4` | 56C5DBF8 |  |  | queued |
| `SpawnerActionEvent` | `0x01E5EA54` | D7284586 |  |  | queued |
| `SpeechEvent` | `0x01E6A2F4` | 90D9EC94 |  |  | queued |
| `SpeechEventSeed` | `0x01E69FE4` | D69AFE1D |  |  | queued |
| `TargetingEvent` | `0x0270D074` | 2AF79ED3 |  |  | queued |
| `TriggerEnterEvent` | `0x01E6474C` | 7754F346 |  |  | queued |
| `UniqueEventIDEvent` | `0x026EC930` | 4FB6E364 |  |  | queued |
| `UpdateQTEIconEvent` | `0x0268891C` | CDE3A004 |  |  | queued |
| `ZoneMusicEvent` | `0x0269E628` | B248D843 |  |  | queued |

## Findings -- claim table
Every row needs an anchor.

| id | claim | evidence | grade |
|----|-------|----------|-------|
| EVENTS-063 | Vtable 0x026C36B4 is the concrete class AssassinAccomplishmentEvent (descriptor 0x02962CB8, record 0x0296BD28, id 25AC3F0A, size 0x14, factory FUN_0143ACB0), the object clause EVENTS-021 saw AssassinAccomplishmentEventSeed slot 9 materialise: its read slot 2 FUN_01432AB0 is a 17-byte-check read of u32 +8, u32 +0xC and an object at +0x10 with tag 0x60B663FB | py events.pe.py desc 0x02962CB8; py events.pe.py vt 0x026C36B4 6 (slot5 0x01423400 = mov eax,[0x2962cb8]; ret); FUN_01432ab0 part_00164.c:2159-2174; data/vt_refs.tsv 026C36B4 -> 01426B00,01432B10,01432B40,0143ACB0 | VERIFIED-DECOMP |
| EVENTS-062 | The stream tags in slot 2 are crc32 class ids of the payload type, so a payload class is recoverable offline without symbols: 0x0984415E = Entity (BendingObjectSoundEvent +8 and CannonballHitEventCondition +0x34 are Entity handles), 0x5FDACBA0 = Mission (CameraControlPanelStartEavesdropEvent +8 is a Mission) and 0xBB96607D = ManagedObject (AccomplishmentEvent +4) | registry ids in bf-coop/logs/ai/vt_class_map.txt (Entity, Mission, ManagedObject) looked up against the tags quoted in EVENTS-010 and EVENTS-032 and EVENTS-037; ENGINE-FACTS E7 (id == crc32(name)); class lookup `vt.py --class Entity` and `vt.py --class Mission` | VERIFIED-PROBE |
| EVENTS-061 | The two unregistered bases now have names, read off the record parent-id field and resolved by crc32: crc32(Event)=0xFA6F25A3 is the +0x10 of CinematicEvent and CoordinatorBaseTestEvent, and crc32(EventSeed)=0x3AE012B2 is the +0x10 of CriticalMessageClearMessageEventSeed - so the Event base vtable 0x01E52FC8 is class Event and the seed base 0x01E6872C is class EventSeed | py events.pe.py desc 0x02778B68 and desc 0x02784E98 and desc 0x0296BB20 (record +0x10 field printed as kind); py -c zlib.crc32 gives 0xfa6f25a3 for 'Event' and 0x3ae012b2 for 'EventSeed'; ENGINE-FACTS E1 field correction (+0x10 = parent class id) | VERIFIED-DECOMP |
| EVENTS-060 | CustomActionDangerEvent is 9 slots and 0xC bytes deriving from CustomActionReactionEvent and holding a single 4-byte-element vector at +4 (u16 count +0xA, bit 15 of +8 = owns the buffer); its read slot 2 FUN_011B58E0 resizes via FUN_0040E330 and reads count elements, its clone slot 3 FUN_011C1A90 copies them, and its slot 8 0x011A3470 is the predicate return count != 0 | FUN_011d1590 part_00136.c:11090-11096 (bdis: lea ecx,[eax+4]; call 0xa062a0); FUN_011b58e0 part_00135.c:7744-7765; FUN_011c1a90 part_00135.c:17695-17718; bdis 0x011A3470 cmp word ptr [ecx+0xa],0; setne al | VERIFIED-DECOMP |
| EVENTS-059 | CustomActionReactionEvent is a 9-slot 0x4-byte marker base with no data and no constructor at all (record 0x028E0118 id 0FC1F98C size 4 factory 0 parent id 2), its dtor FUN_011A3440 only stores its table and calls FUN_00A1C980 and its read slot is the empty FUN_01243A70 | FUN_011a3440 part_00134.c:2688-2699; py events.pe.py desc 0x028D8ED8; vt.py candidate +0x24 = 9 slots with next head 0x0269D544; FUN_011b5950 part_00135.c:7770-7791 stores 0x0269D544 then chains to 0x0269D520 | VERIFIED-DECOMP |
| EVENTS-058 | The exact end of the CriticalMessageClearMessageEventSeed table is not terminator-proven: vt.py's 43-slot +0xAC candidate and its 63-slot walk cross a packed cluster of 3-4 slot tables (slots 15-42 are triplets ending in 0x00F17A13) and the nearest independently confirmed head inside the walk is 0x026C3658 (slot 20); 14 slots is read from the seed map (13 base slots plus the slot-13 constant getter) and matches sibling AssassinAccomplishmentEventSeed | UNVERIFIED - settle with a dynamic probe (break on FUN_014321F0 and read the object's vptr through the ctor's caller) or by finding the ctor that installs 0x026C3640/0x026C3644; data/vt_refs.tsv 026C3658 -> 0144F8B0,01458CD0; vt.py --class CriticalMessageClearMessageEventSeed | UNVERIFIED |
| EVENTS-057 | CriticalMessageClearMessageEventSeed slot 9 (FUN_0143A150) materialises its concrete event: it allocates 8 bytes, runs the UIEvent base ctor FUN_005F0190, stores table 0x026C35AC (CriticalMessageClearMessageUIEvent, desc 0x0296BB18, id 745B0CA6) and assigns the object to seed +4, while the seed's slot 13 (0x01426530) just returns the constant 0xF71162CB, which is neither that id nor in the registry | py bdis 0x0143A150 (push 8 then FUN_00a085b0/FUN_004061f0, call 0x5f0190, mov [esi],0x26c35ac, mov [edi+4],esi); py events.pe.py desc 0x0296BB18; py bdis 0x01426530 (mov eax,0xF71162CB; ret) | VERIFIED-DECOMP |
| EVENTS-056 | CriticalMessageClearMessageEventSeed adds no field to the seed base: its record size 0x14 equals the base seed size, its ctor FUN_014321F0 is only FUN_00735500 plus the table store, its read slot 2 is the inherited FUN_00752930 and its clone slot 3 FUN_01432240 is FUN_00A38120(0x0296BB20) plus the seed base copy FUN_00743070 | FUN_014321f0 part_00164.c:1509-1515; FUN_01432240 part_00164.c:1536-1544; FUN_00735500 part_00037.c:15469-15480; py events.pe.py desc 0x0296BB20 (id 7057E680 size 0x14 factory 0x014321f0) | VERIFIED-DECOMP |
| EVENTS-055 | The critical-message event cluster has three concrete sibling classes that the 108-class census only partly sees: 0x026C3584 CriticalMessageShowMessageUIEvent (size 0x1C, ctor FUN_01432010 writes +8 = 5.0f duration, +0xC = 0, a UIString at +0x10 and a byte at +0x18) and 0x026C35AC CriticalMessageClearMessageUIEvent (size 0x8, desc 0x0296BB18 id 745B0CA6, ctor FUN_014320F0 = FUN_005F0190 plus table store), both UIEvent-derived, next to the seed at 0x026C3608 | FUN_01432010 part_00164.c:1375-1386; py events.pe.py vt 0x026C35AC 8 and desc 0x0296BB18 and desc 0x0296BA84; FUN_014320f0 part_00164.c:1429-1435; py events.pe.py vt 0x026C3618 24 for the packed layout | VERIFIED-DECOMP |
| EVENTS-054 | CriticalMessageBaseUIEvent is 10 slots and 0x8 bytes and deliberately adds nothing to UIEvent: its ctor FUN_01431F60 is FUN_005F0190 plus the own table store, its read slot 2 FUN_009AB370 only forwards to the base read FUN_01BFFD00 and its clone slot 3 FUN_01431F80 is FUN_00A38120(0x0296BA80) plus the base copy FUN_007CC4E0 | FUN_01431f60 part_00164.c:1325-1331; FUN_009ab370 part_00061.c:10902-10907; FUN_01431f80 part_00164.c:1336-1344; py events.pe.py desc 0x0296BA80 (id 9B091C03 size 0x8 factory 0x01431f60); vt.py boundary +0x28 with slot0 FUN_01432050 | VERIFIED-DECOMP |
| EVENTS-053 | CrewEvent has a traced producer: FUN_0121D180 locks the global object list, allocates 0x14 from FUN_00418A80(0x14,4), runs the inline ctor FUN_01759960 (identical to the factory) and appends the pointer to DAT_02AC1FBC with the count in the high u16 of DAT_02AC1FC0, so a CrewEvent is a transient handle queued for end-of-pass destruction rather than a queued message | FUN_0121d180 part_00139.c:4408-4438; FUN_01759960 part_00196.c:30150-30161; py gamedb.py callers FUN_01759960 returns exactly FUN_0121d180; ENGINE-FACTS E10 (deferred destruction) | VERIFIED-DECOMP |
| EVENTS-052 | CrewEvent is 10 slots and 0x14 bytes carrying a u32 at +8, a u32 at +0xC (ctor default 1) and a byte at +0x10; slot 2 FUN_00426FC0 reads them in that order after a 9-byte bounds check and slot 3 FUN_01761CA0 clones them through FUN_00A38120(0x029E8770) | FUN_01761c40 part_00197.c:6013-6022; FUN_00426fc0 part_00002.c:3672-3688; FUN_01761ca0 part_00197.c:6043-6055; py events.pe.py desc 0x029E8770 (id 1C873104 size 0x14 factory 0x01761c40) | VERIFIED-DECOMP |
| EVENTS-051 | The CoordinatorBaseTestEvent table really ends at slot 10: the dword at 0x01E5C4BC is the float literal 0x4123D70B between the tables and the next head 0x01E5C4C0 is stored only by the unrelated ctor FUN_0065A330, so vt.py's 11-slot descriptor-getter boundary is the interleaved-literal failure mode | py events.pe.py vt 0x01E5C494 16 (slot 10 = 0x4123D70B code=False, slot 11 = 0x00653710); data/vt_refs.tsv 01E5C4C0 -> 0065A330 and 01E5C494 -> 00653700,00659870; ENGINE-FACTS E3b failure mode 'interleaved float/string literals' | VERIFIED-DECOMP |
| EVENTS-050 | CoordinatorBaseTestEvent is 10 slots and 0x8 bytes: a bare Event handle with no own field, ctor/factory FUN_00659870 writes +4 = &DAT_04dd5f8c and stores 0x01E5C494, dtor FUN_00653710 releases +4 by lock xadd and chains FUN_00A1C980, slot 3 FUN_0064F5C0 clones through FUN_00A38120(0x02784E98) and slot 5 FUN_00648DF0 returns that descriptor | FUN_00659870 part_00027.c:13138-13144; FUN_00653710 part_00027.c:8346-8369; FUN_0064f5c0 part_00027.c:4402-4410; py events.pe.py desc 0x02784E98 (id CEEEC763 size 0x8 factory 0x00659870) | VERIFIED-DECOMP |
| EVENTS-049 | The +0xC payload of ConvoyTravelResultEvent is a serialised value type, not an object handle: its type descriptor is record 0x02798438 UIString (id 81A7045D, size 8, factory 0x006CB080, kind 1), reached through the getter FUN_006C7ED0 and copied with FUN_00A275A0, while the ctor FUN_006C7EE0 initialises it to id -1 and a zero byte | FUN_006c7ed0 part_00032.c:7244-7248 (return PTR_PTR_02794e54); py events.pe.py desc 0x02794E54; FUN_006c7ee0 part_00032.c:7253-7261; FUN_009fbbe0 part_00065.c:7620-7656 (8-byte bounded read) | VERIFIED-DECOMP |
| EVENTS-048 | ConvoyTravelResultEvent is 10 slots and 0x14 bytes and derives from the unregistered UIEvent base 0x01E56EFC (ctor FUN_00FD5E50 calls FUN_005F0190 before storing its own table), holding a u32 result at +8 and an embedded UIString value at +0xC | FUN_00fd5e50 part_00114.c:831-839; FUN_005f0190 part_00022.c:7809-7817; py events.pe.py desc 0x028985B0 (id 11E49CE3 size 0x14 factory 0x00fd5e50); vt.py candidate +0x28 = 10 slots | VERIFIED-DECOMP |
| EVENTS-047 | UIEvent (vtable 0x01E56EFC, descriptor 0x02778D40, record id F89B9074, size 0x8, no factory, 10 slots, ctor FUN_005F0190, dtor FUN_005F4070) is the real root of the UI event family and is missing from the registry, so it is missing from the census: 353 constructors call FUN_005F0190, i.e. 353 classes are UIEvent descendants | FUN_005f0190 part_00022.c:7809-7817 (FUN_00650df0 then store 0x01e56efc); py events.pe.py desc 0x02778D40; py gamedb.py callers FUN_005f0190 returns 353 names; ConvoyTravelResultEvent ctor FUN_00fd5e50 is one of them | VERIFIED-DECOMP |
| EVENTS-046 | The table immediately after CinematicEvent at 0x01E56ED4 is a different class, SyncPointReachedEvent (descriptor 0x02778B6C, record id 6B86D45A, size 0x10, factory FUN_005F2290 which calls FUN_00650DF0 then stores 0x01E56ED4 and zeroes +8/+0xC) - so vt.py's 20-slot candidate at +0x50 and its 184-slot walk are both over-reads and CinematicEvent is 10 slots; SyncPointReachedEvent has a descriptor but no registry row, so the 108-class census cannot see it | py events.pe.py desc 0x02778B6C; py events.pe.py vt 0x01E56EAC 24 (slot 10 + 0x005F22B0 again, slot 15 + 0x005F00F0 returning the other descriptor); FUN_005f2290 part_00022.c:9819-9827; data/vt_refs.tsv 01E56ED4 -> 005F0100,005F2290 | VERIFIED-DECOMP |
| EVENTS-045 | CinematicEvent is 10 slots and 0x8 bytes with no reflection factory (record 0x0277AFF8 id 6EFDDD06 size 0x8 factory 0) and adds no field to the Event base: slot 2 0x01BFFD00 base read, slot 3 FUN_007CC4E0 generic base copy via FUN_0064D7D0, slot 5 0x005F00E0 getter for descriptor 0x02778B68, slot 8 FUN_005FC380 clones the 8-byte handle sharing +4, slot 0 FUN_005F22B0 is the deleting dtor | py events.pe.py desc 0x02778B68; FUN_005fc380 part_00023.c:1494-1531 (FUN_00a085b0(8,4) then FUN_00650df0 then store 0x01e56eac and refcount-share +4); FUN_007cc4e0 part_00044.c:4507-4512; FUN_005f22b0 part_00022.c:9832-9843 | VERIFIED-DECOMP |
| EVENTS-044 | The immediate +0x00 lane carries 0xC-byte request nodes (vtable 0x01E418D4, unregistered) from pool DAT_02ABEAC0: node +4 is the listener-map token and +8 a refcounted event holder; node slot 1 = 0x00455F30 unwraps node+8 and calls FUN_00454710(event, node+4), so requests are delivered through the same lane the pump drains (slot 1 per element) | FUN_004526A0 part_00003.c:23845-23937 allocates the 0xC node and writes &PTR_FUN_01e418d4 / &DAT_04dd5f8c; bdis 0x00455F30 (mov edx,[ecx+8]; mov eax,[edx+8]; and edx,eax; push [ecx+4]; call 0x454710); FUN_00454710 part_00004.c:1016-1037 walks count u16 +0xE and array +8 calling FUN_00796470 per listener; bdis 0x00455E10-0x00455E17 = mov edx,[eax+4]; call edx | VERIFIED-DECOMP |
| EVENTS-043 | The +0x08 and +0x24 fields of the dispatcher are lock objects, not lanes: FUN_00AC70E0 stores self+4 into +0 and calls InitializeCriticalSectionAndSpinCount(+4, 0x1000), so '+0x08 array with count +0x0E' is the CRITICAL_SECTION at +0x0C and there is nothing to drain there - this closes the ui-hud open gap by falsification | py bdis 0x00AC70E0 (lea eax,[esi+4]; mov [esi],eax; push 0x1000; push eax; call [0x1e3a308]) plus FUN_00d587f0 part_00093.c:348-355 = EnterCriticalSection(*ecx) and FUN_00ac6580 part_00071.c:27493-27500 = LeaveCriticalSection(*ecx); 19 refs to 0x2ABEAC4 enumerated by data/events.lane.py 0x02ABEAC4 | VERIFIED-DECOMP |
| EVENTS-042 | DAT_02ABEAC4 is a 0x48-byte object, not 0x120: vector header at +0x00 (u16 count +0x06), a 0x1C-byte lock at +0x08, a second 0x1C-byte lock at +0x24 and the vector header of the 0x30-byte timed entries at +0x40 (u16 count +0x46) | bdis 0x00450EA0: push 0x48 for FUN_00a085b0/FUN_004061f0 then call 0xa062a0(ecx=esi), call 0xac70e0(ecx=esi+8), call 0xac70e0(ecx=esi+0x24), call 0xa062a0(ecx=esi+0x40); FUN_00450ea0 part_00003.c:22797-22821; supersedes EVENTS-006 size/field claim | VERIFIED-DECOMP |
| EVENTS-001 | AFSEventSeed is a registered reflection class of 0x14 bytes: factory FUN_00fd4b50 installs vtable 0x02688BFC over the unregistered seed base 0x01E6872C | FUN_00fd4b50 part_00113.c:9597-9603; record 0x0289DA08 name AFSEventSeed id 6024D50B size 0x14 factory 0x00fd4b50 (data/events.pe.py desc 0x02897D78) | VERIFIED-DECOMP |
| EVENTS-002 | The E5 trio plus the slot-5 getter holds for all 8 classes read: slot 2 deserialises with a remaining-bytes check, slot 3 clones through FUN_00a38120(descriptor, alloc), slot 5 is mov eax,[descriptor];ret and slot 6 returns 0 | FUN_00738600 part_00038.c:1357-1372; FUN_00fd4ba0 part_00113.c:9624-9632; getters 0x01423410 0x00649f20 0x0127dec0 0x019c3f40 0x00422a00 0x00733f40 all mov eax,[descriptor];ret (bdis) | VERIFIED-DECOMP |
| EVENTS-003 | AFSEventSeed layout is vptr +0, refcounted payload +4, u32 read as float delay +8, serialised object +0xC and a flag byte +0x10 that the base ctor sets to 1 | FUN_00735500 part_00037.c:15469-15480; dtor FUN_0073e520 part_00038.c:6872-6896 frees +4 with a virtual delete and deallocates +0xC; record size 0x14 | VERIFIED-DECOMP |
| EVENTS-004 | AFSEventSeed slot 8 (FUN_00fc8d30, ret 0xc) is the publish path: it takes the global Channel from FUN_006e5470 and calls FUN_007431e0 with the seed as this | FUN_00fc8d30 part_00112.c:23355-23365; bdis 0x00FC8D30 shows mov ecx,esi immediately before call 0x7431e0 | VERIFIED-DECOMP |
| EVENTS-005 | Publishing routes into the global dispatcher DAT_02abeac4 and picks one of three sinks: an immediate 4-byte handle push, a channel listener notification, or a 0x30-byte timed entry when the float at +8 is above zero | FUN_007431e0 part_00038.c:10733-10782 calling FUN_00649fe0, FUN_0064d890, FUN_0064a000 which tail into FUN_004545a0 part_00004.c:942, FUN_00454640 part_00004.c:978 and FUN_0044b090 part_00003.c:18081 | VERIFIED-DECOMP |
| EVENTS-006 | DAT_02abeac4 is the global event dispatcher: one 0x120-byte object allocated by FUN_00450ea0 (0x48 x 4) with a 4-byte handle vector at +0x00, a sorted event-class-id to bucket map at +0x08 (u16 count at +0x0E) and 0x30-byte timed entries at +0x40 (u16 count at +0x46) | FUN_00450ea0 part_00003.c:22797-22821; FUN_004545a0 part_00004.c:942-973; FUN_0044b090 part_00003.c:18081-18131; FUN_00796470 part_00042.c:1888 | VERIFIED-DECOMP |
| EVENTS-007 | Event delivery is type-keyed: FUN_00796470 takes the event slot-5 type descriptor, reads the class id from descriptor +0x14, binary-searches a sorted id to bucket array at the listener +0x08 and calls slot 1 of every bucket entry with the event as argument | FUN_00796470 part_00042.c:1888-1999 (local_10 = (*param_1)[5](), uVar7 = *(local_10+0x14), then (*(*local_14+4))(param_1)) | VERIFIED-DECOMP |
| EVENTS-008 | The E1 class record layout reproduces for this bucket: record +0x0C name pointer, +0x14 id equal to crc32(name), +0x18 instance size and +0x30 factory equal to the ctor who.py reports, 8 of 8 classes | data/events.pe.py desc on 0x02897d78 0x027a3298 0x027809d4 0x02900c78 0x02747008 0x02786314 0x02a555c8 0x02962cbc | VERIFIED-PROBE |
| EVENTS-009 | AccomplishmentEvent is the bare 8-byte Event handle (base vtable 0x01E52FC8, ctor FUN_00650df0) and its slot 8 FUN_00744c10 allocates a fresh instance from the 8x4 pool and shares the +4 payload with a refcount bump, so slot 8 clones a handle rather than sending | FUN_00736030 part_00037.c:16346-16352; FUN_00744c10 part_00038.c:12183-12220; FUN_00650df0 part_00027.c:5740-5748; record size 0x8 | VERIFIED-DECOMP |
| EVENTS-010 | AccomplishmentEvent slot 7 is a thunk to the empty function FUN_01426100 and slot 9 FUN_0064a080 returns the payload id through FUN_005220e0 | bdis 0x006DDA60 = jmp 0x1426100; thunk_FUN_01426100 part_00033.c:12422-12426; FUN_0064a080 part_00026.c:14700-14710; FUN_005220e0 part_00013.c:9333-9344 | VERIFIED-DECOMP |
| EVENTS-011 | AccomplishmentActionSendEvent is 9 slots and 0xC bytes: +8 holds a refcounted action object (slot 2 FUN_00635750 deserialises it via FUN_009fdb00, slot 3 FUN_0063fb00 clones it via FUN_00411870) and slot 8 0x006344b0 forwards to that object vt[8] with three zero arguments | FUN_00635780 part_00025.c:14302-14309; FUN_00635750 part_00025.c:14289-14297; FUN_0063fb00 part_00026.c:7308-7318; bdis 0x006344B0; record size 0xC | VERIFIED-DECOMP |
| EVENTS-012 | AccomplishmentActionSendEvent slot 7 FUN_006357a0 invokes the payload vt[7] and then a no-op, so slots 7 and 8 are the two operations the class exists for | FUN_006357a0 part_00025.c:14314-14324 | VERIFIED-DECOMP |
| EVENTS-013 | AccomplishmentEventMonitor is 22 slots and 0x18 bytes and is a match-and-accumulate counter: slot 9 FUN_0129dd00 rejects null, compares the incoming event +8 with its own +8 and (if +0x10 is set) +0xC with +0xC, then adds the incoming +0xC (if +0x11) or 1 to its +0x14 counter and sets +4 | FUN_0129dd00 part_00144.c:12452-12475; FUN_01281070 part_00143.c:279-289; record size 0x18 | VERIFIED-DECOMP |
| EVENTS-014 | AccomplishmentEventMonitor serialises exactly +0x08 u32, +0x0C u32, +0x10 byte and +0x11 byte (slot 2 FUN_01289010 reads them after a 10-byte bounds check, slot 3 FUN_012810d0 copies them), slot 11 FUN_01148380 clears +4, slot 17 FUN_00ac57b0 returns +0x14, slot 20 FUN_00d229e0 zeroes +0x14 and slots 10 and 18 return 0 | FUN_01289010 part_00143.c:7119-7137; FUN_012810d0 part_00143.c:310-323; FUN_01148380 part_00130.c:20713-20720; FUN_00ac57b0 part_00071.c:26470-26476; FUN_00d229e0 part_00090.c:14568-14575 | VERIFIED-DECOMP |
| EVENTS-015 | AccomplishmentEventMonitor is 22 slots: the next head 0x026A7D48 is installed by its own slot 0 FUN_01281140 and the getter rule agrees, while slots 45 and up of the vt.py walk (0x004244B0 then repeated 0x00F17A13) are over-read | vt.py --class AccomplishmentEventMonitor; FUN_01281140 part_00143.c:340-351 | VERIFIED-DECOMP |
| EVENTS-016 | AccomplishmentStateUpdateEvent is 10 slots and 0x10 bytes: Event base plus two u32 at +8 and +0xC, read by slot 2 FUN_01786970 and copied by slot 3 FUN_00424be0, while slot 8 FUN_0043a2e0 allocates an 8-byte handle and shares the +4 payload | FUN_00424b90 part_00002.c:1395-1403; FUN_01786970 part_00199.c:3404-3418; FUN_00424be0 part_00002.c:1424-1435; FUN_0043a2e0 part_00003.c:6506-6542; record size 0x10 | VERIFIED-DECOMP |
| EVENTS-017 | ActivateEvent is the head of its own cluster (next head 0x01E5C598 installed by FUN_006641b0) and is 10 slots and 0x1C bytes: +4 refcounted, +8 u32 which the ctor sets to 2, +0xC refcounted, +0x10 vector of 4-byte elements (capacity +0x14, u16 count +0x16) and +0x18 byte | FUN_00660600 part_00028.c:3422-3433; FUN_00657110 part_00027.c:10785-10802; vt.py candidate at +0x28; record size 0x1c | VERIFIED-DECOMP |
| EVENTS-018 | ActivateEvent slot 3 FUN_006571a0 clones deeply: factory allocation from descriptor 0x02786314, then copies +8, the object at +0xC with FUN_00a2b760, the byte at +0x18 and the vector at +0x10 element by element | FUN_006571a0 part_00027.c:10807-10833 | VERIFIED-DECOMP |
| EVENTS-019 | AssassinAccomplishmentEventSeed is 14 slots and 0x1C bytes and derives from an unregistered second-level seed base 0x01E68E78 whose ctor FUN_0073e590 adds a u32 mode at +0x14 (default 1) and a refcounted payload at +0x18 to the 0x01E6872C field set | FUN_01426a30 part_00163.c:7564-7570; FUN_0073e590 part_00038.c:6901-6914; record size 0x1c | VERIFIED-DECOMP |
| EVENTS-020 | AssassinAccomplishmentEventSeed slot 8 FUN_00743380 publishes the seed payload: the mode at +0x14 selects which handle to post (0 = caller argument, 1 = payload at +0x18, 2 = third argument), then slot 13 supplies a channel and FUN_007431e0 hands the handle to the dispatcher | FUN_00743380 part_00038.c:10829-10861 | VERIFIED-DECOMP |
| EVENTS-021 | AssassinAccomplishmentEventSeed slot 9 0x01432b90 materialises a concrete sendable event object of the AccomplishmentEvent-derived class at vtable 0x026C36B4 (pool allocation, inline ctor FUN_00733f50, vtable store) and assigns it to +4 | bdis 0x01432B90 and 0x01432B10 (same ctor shape); FUN_00733f50 part_00037.c:13957-13965 | VERIFIED-DECOMP |
| EVENTS-022 | AssassinAccomplishmentEventCondition is 26 slots and 0x3C bytes and derives from the generic Condition root FUN_005d09e0 (vtable 0x01E55328, entity-binding strings Target Entity and Entity2 at +0x1C and +0x20), adding a u32 at +0x2C and an embedded polymorphic member at +0x30 (table 0x02691694, self pointer +0x34, callback +0x38) registered by FUN_00796370 | FUN_019e00d0 part_00226.c:8451-8464; FUN_005d09e0 part_00021.c:764-779; record size 0x3c | VERIFIED-DECOMP |
| EVENTS-023 | AssassinAccomplishmentEventCondition slots 22 and 24 (FUN_00411ba0, FUN_00411c00) copy a refcounted handle out of the +0x14 handle container into a caller slot and slots 23 and 25 (FUN_004168d0, FUN_00416910) return that handle masked id, both gated by the virtual at slot 20 | FUN_00411ba0 part_00001.c:967-1005; FUN_004168d0 part_00001.c:5662-5678 | VERIFIED-DECOMP |
| EVENTS-024 | FUN_006e5470 is a lazy singleton returning a 0x80-byte Channel (vtable 0x01E5CBD0, class id 6D44B7DB, ctor FUN_006687f0) and is used by 323 functions, so it is the shared routing object publish takes as its channel argument | FUN_006e5470 part_00034.c:4304-4325; FUN_006687f0 part_00028.c:10280-10292; registry row 01E5CBD0 id=6D44B7DB name=Channel | VERIFIED-DECOMP |
| EVENTS-025 | Which code ticks the 0x30-byte timed entries at DAT_02abeac4 +0x40 and turns an expired entry into a dispatch is not established; only the producer and the entry builder are proven | UNVERIFIED - probe: break on FUN_0044b090 to catch the producer, then find the reader of the u16 count at dispatcher +0x46; note the corpus C text drops ECX-based reads of DAT_02abeac4 (bdis 0x0064D890 shows mov ecx,[0x2abeac4] that the C listing omits) -- RESOLVED by EVENTS-026..030 | UNVERIFIED |
| EVENTS-026 | The 0x30-byte timed entries at dispatcher +0x40 are drained once per frame by FUN_00455ac0, reached only through the thunk 0x0045c130 (mov ecx,[0x2abeac4]; jmp 0x00455ac0); the frame-task table stores that pointer (mov edx,0x45c130 at 0x0047173a, then movq into the task block at [esi+0x16b8]) and registers the two names StepDispatchEvents and Engine::StepDispatchEvents within the next 0x60 bytes, and a scan of every e8/e9 rel32 in .text finds zero call sites for the thunk | FUN_00470b00 part_00005.c:12178 (registration strings 0x01e44250 and 0x01e44234); bdis 0x0047173a and 0x0045c130 | VERIFIED-DECOMP |
| EVENTS-027 | The timed-entry scan is fixed stride 0x30 over [dispatcher+0x40] with the count as a u16 at +0x46, and compares each entry time at +8/+0xC (64-bit) against the entry deadline at +0x10/+0x14 or, when both deadline dwords are zero, against the 64-bit value pointed to by +0x1C | bdis 0x00455b01 cmp cx,word ptr [edi+0x46]; 0x00455b15 mov esi,[edi+0x40]; 0x00455b92-0x00455b97 lea ecx,[esi+esi*2]; add ecx,ecx; lea edx,[eax+ecx*8-0x30] (=index*0x30); 0x00455c08-0x00455c2a the compare chain | VERIFIED-DECOMP |
| EVENTS-028 | Before the deadline check the same walk can drop a timed entry: if the byte at +0x28 is zero the entry is removed when ([entry+0x20] AND the sign-mask of [[entry+0x20]+8]) is zero, and if the byte is non-zero it is removed when the masked weak pointer built from [[entry+0x24]] and [[entry+0x24]+8] is null. Removal dispatches nothing: it releases the object at +0x2C through the global vt[0x14] path, releases the refcounts held at +0x20 and +0x24 of the shifted-out tail slot, memmoves the tail down and decrements the count | bdis 0x00455b1b-0x00455b4c predicate, 0x00455b52-0x00455b86 release of the +0x2C object, 0x00455b86-0x00455ba1 shift via FUN_00436d70, 0x00455ba6-0x00455c03 release of +0x24/+0x20 and add word ptr [edi+0x46],0xffff | VERIFIED-DECOMP |
| EVENTS-029 | Expired entries are copied into a local 0x30-byte vector, the tail of the array is memmoved down over them (FUN_00436d70) and the count is decremented; after the scan each copied entry is dispatched - with +0x28 non-zero through FUN_00454710(event, listener map at +0x24) which walks that map's u16 count at +0xE and calls FUN_00796470 per listener, otherwise through FUN_00796470 directly with the single listener at +0x20 - and the event object at +0x2C is then released | bdis 0x00455c30-0x00455c63 append via FUN_0043eec0, 0x00455b9e/0x00455ca3 call FUN_00436d70, 0x00455d46 call 0x454710, 0x00455d71 call 0x796470, 0x00455d7f-0x00455db5 release of [esi]; FUN_00454710 0x00454710-0x0045476e | VERIFIED-DECOMP |
| EVENTS-030 | The same step also drains the dispatcher's immediate handle vector at +0x00 (u16 count at +0x06): it copies the handles into a temporary vector under the lock at +0x24, zeroes the source count, releases the lock and calls slot 1 of every handle, then re-copies and re-dispatches any handles appended while dispatching until the count stays zero | bdis 0x00455dd4-0x00455e21 (copy via FUN_00a09b60, lock release FUN_00ac6580, count from [edi+6]), 0x00455e03-0x00455e17 (mov ecx,[esi]; mov edx,[eax+4]; call edx = slot 1), 0x00455e21-0x00455ed7 loop | VERIFIED-DECOMP |
| EVENTS-031 | AttackPacingEvent is a 10-slot 0x10-byte Event (base FUN_00650df0, vtable 0x01E52fc8) adding u32 mode at +8 (ctor default 5) and u32 at +0xC (default 0); slot 2 FUN_01786970, slot 3 FUN_01bb1bb0, slot 5 getter FUN_01ba4dc0, factory FUN_01bb1b50, producers allocate through FUN_01938fe0 (FUN_00418a80(0x10,4) + ctor + append to DAT_02ac1fbc) | FUN_01ba4dd0 part_00243.c:13069-13079; FUN_01bb1b50 part_00244.c:6206-6214; FUN_01bb1bb0 part_00244.c:6235-6246; record 0x02a9fa50 name AttackPacingEvent id 71B761ED size 0x10 factory 0x01bb1b50; FUN_01938fe0 part_00218.c:12408-12438 | VERIFIED-DECOMP |
| EVENTS-032 | BendingObjectSoundEvent is a 10-slot 0xC-byte Event holding one refcounted payload at +8 (default &DAT_04dd5f8c): slot 2 FUN_00428370 reads it with stream tag 0x984415e after a 9-byte check, slot 3 FUN_004283b0 deep-copies it with FUN_00a2b760, slot 0 FUN_0042e410 releases it by lock xadd on +0xC of the payload | FUN_0042e3f0 part_00002.c:10106-10115; FUN_00428370 part_00002.c:4995-5006; FUN_004283b0 part_00002.c:5011-5021; FUN_0042e410 part_00002.c:10120-10143; record 0x0274a940 id 0D30A3BD size 0xc factory 0x00436130 | VERIFIED-DECOMP |
| EVENTS-033 | BloodSplatterEvent is a 10-slot 0x1C-byte Event with three u32 at +8/+0xC/+0x10, a refcounted object at +0x14 (stream tag 0x824a23ba) and a byte at +0x18; slot 7 FUN_0194ed00 clears +0x14 back to &DAT_04dd5f8c and slot 8 FUN_0129d110 allocates 0x1c, ctor-initialises it inline and copy-constructs it | FUN_01298870 part_00144.c:7432-7443; FUN_01287cf0 part_00143.c:5887-5906; FUN_01287d60 part_00143.c:5911-5925; FUN_0194ed00 part_00219.c:8391-8411; bdis 0x0129d110 (push 0x1c, call 0x4061f0, inline ctor, call 0x12987d0); record 0x02909930 size 0x1c | VERIFIED-DECOMP |
| EVENTS-034 | BroadcastingEventCondition is a 26-slot 0xB8-byte Condition (root FUN_005d09e0 plus FUN_004e0450 and FUN_006b0f50) with three embedded member objects at +0x2C (0x0270386c), +0x5C (0x0270384c) and +0xA8 (0x01e4c5f4, self +0xAC, callback FUN_018eacd0, registered by FUN_00796370), state objects at +0x94/+0x9C and refcounted values at +0xA0/+0xA4, and a u32 mode at +0x98 | FUN_018fc0a0 part_00215.c:10909-10932; FUN_018f5f30 part_00215.c:5366-5417; FUN_018eac40 part_00214.c:17119-17137; record 0x02a2d220 name BroadcastingEventCondition id D64A941F size 0xb8 factory 0x01904c20 (= jmp 0x18fc0a0) | VERIFIED-DECOMP |
| EVENTS-035 | BroadcastingEventCondition slots 17 and 18 are the start and the stop of a broadcast switch: slot 17 clears +0x10, and on mode +0x98 == 1 copies +0xA0 into +0xA4 while on == 2 it calls FUN_006b1190/FUN_005695d0, then pushes the +0x5C member slot 2 into slot 0x34 of the +0x94 object and notifies FUN_00777350; slot 18 undoes it for mode 2 and notifies FUN_00777360 | FUN_018f6160 part_00215.c:5502-5540; FUN_018f6200 part_00215.c:5545-5575 | VERIFIED-DECOMP |
| EVENTS-036 | CameraControlPanelInputEvent is a 10-slot 0xC-byte Event carrying a u32 at +8 (ctor default 0); the dword at 0x02697180 is FUN_0111d4e0, a second 10-slot quartet whose slot-5 getter FUN_01115c70 returns descriptor 0x028c81e8, so the class ends at slot 10 even though vt.py reported a 20-slot boundary | FUN_01115c50 part_00128.c:8120-8129; FUN_019cbe90 part_00225.c:2227-2239; FUN_0111d420 part_00129.c:714-724; events.pe.py vt 0x02697158 12; record 0x028cab28 size 0xc | VERIFIED-DECOMP |
| EVENTS-037 | CameraControlPanelStartEavesdropEvent is a 10-slot 0xC-byte Event holding one object at +8 read with stream tag 0x5fdacba0 after a 9-byte check and deep-copied by FUN_00a2b760; the following quartet at 0x0271c420 (dtor FUN_01b05ab0, getter FUN_01afb7c0 returning 0x02a7e22c) belongs to the next class | FUN_01b05a10 part_00237.c:2974-2983; FUN_01b00c40 part_00236.c:18372-18383; FUN_01b00c80 part_00236.c:18388-18398; events.pe.py vt 0x0271c3f8 12; record 0x02a80850 size 0xc | VERIFIED-DECOMP |
| EVENTS-038 | CameraControlPanelToggleCameraStateEvent is a 10-slot 0x10-byte Event whose base chain is FUN_00650df0 then FUN_005f0190 (installing the intermediate table 0x01e56efc) before its own table; it adds a u32 at +8 and a byte at +0xC, read in that stream order by FUN_00fd6680 after the base read FUN_01bffd00 | FUN_00fd6110 part_00114.c:1016-1024; FUN_005f0190 part_00022.c:7809-7817; FUN_00fd6680 part_00114.c:1428-1442; FUN_00fd6160 part_00114.c:1045-1056; bdis 0x00fd61c0 stores 0x026891a0; record 0x0289e7e8 size 0x10 | VERIFIED-DECOMP |
| EVENTS-039 | CannonballHitEventCondition is a 26-slot 0x68-byte Condition bound to the entities Attacker (+0x1C) and Target (+0x20), holding a u32 at +0x2C (0), a u32 at +0x30 (1), a refcounted object at +0x34, a 4-byte element vector at +0x38 (u16 count +0x3E, allocator DAT_04dd5ee0), bytes at +0x40/+0x41/+0x42 and three registered embedded members at +0x44/+0x50/+0x5C (tables 0x026ad0f4, 0x026ad100, 0x026ad10c with callbacks LAB_012d9a70, LAB_012d9b60, FUN_012fc540) | FUN_01302700 part_00148.c:19809-19843; FUN_012cdf50 part_00147.c:446-485; FUN_012d9820 part_00147.c:10188-10217; record 0x02916fa0 name CannonballHitEventCondition size 0x68 factory 0x01305d70 (= call 0x1302700) | VERIFIED-DECOMP |
| EVENTS-040 | CannonballHitEventCondition slot 18 resolves its bound handle through its own slot 25 (offset 0x64), then FUN_006f5f70/FUN_011ea7b0/FUN_00a00810(entity+0x2e, this) and notifies FUN_00777360, while slot 17 clears +0x10 and notifies FUN_00777350 plus FUN_012f4c50 - i.e. slots 17 and 18 are the begin/end of the condition evaluation and slots 22-25 are the generic Condition handle accessors | FUN_012c5290 part_00146.c:3684-3699; FUN_012fc4d0 part_00148.c:14929-14940; FUN_00411ba0 part_00001.c:967-1005 | VERIFIED-DECOMP |
| EVENTS-041 | The two Condition classes here use the same 10-slot Event quartet for their embedded members: each member is {vtable, self pointer, callback} registered by FUN_00796370, mirroring the AssassinAccomplishmentEventCondition member at +0x30 - so a member is a dispatched sub-object, not a plain field | FUN_01302700 part_00148.c:19809-19843 (three members at +0x44/+0x50/+0x5C); FUN_018fc0a0 part_00215.c:10909-10932 (member at +0xA8); FUN_00796370 used by both | VERIFIED-DECOMP |
| | | | |

## Data layouts (evidence only)
| type | offset | field | size | write site | read site | grade |
|---|---|--:|---|---|---|---|
| AFSEventSeed base 0x01E6872C | +0x04 | refcounted payload pointer | 4 | FUN_00735500 | FUN_007431e0 | DECOMP |
| AFSEventSeed base 0x01E6872C | +0x08 | delay, u32 read as float seconds | 4 | FUN_00738600 stream | FUN_007431e0 | DECOMP |
| AFSEventSeed base 0x01E6872C | +0x0C | serialised object | 4 | FUN_009fbf20 | FUN_00743070 | DECOMP |
| AFSEventSeed base 0x01E6872C | +0x10 | flag byte, ctor writes 1 | 1 | FUN_00735500 | FUN_00738600 | DECOMP |
| seed base 2 0x01E68E78 | +0x14 | publish mode u32, default 1 | 4 | FUN_0073e590 | FUN_00743380 | DECOMP |
| seed base 2 0x01E68E78 | +0x18 | refcounted payload, default &DAT_04dd5f8c | 4 | FUN_0073e590 | FUN_00743380 | DECOMP |
| Event base 0x01E52FC8 | +0x04 | refcounted payload, default &DAT_04dd5f8c | 4 | FUN_00650df0 | FUN_0043a2e0 | DECOMP |
| AccomplishmentEventMonitor | +0x04 | matched flag | 1 | FUN_0129dd00 | FUN_01148380 | DECOMP |
| AccomplishmentEventMonitor | +0x08 | event id | 4 | FUN_01289010 | FUN_0129dd00 | DECOMP |
| AccomplishmentEventMonitor | +0x0C | sub-id | 4 | FUN_01289010 | FUN_0129dd00 | DECOMP |
| AccomplishmentEventMonitor | +0x10 | compare sub-id flag | 1 | FUN_01289010 | FUN_0129dd00 | DECOMP |
| AccomplishmentEventMonitor | +0x11 | add sub-id instead of 1 | 1 | FUN_01289010 | FUN_0129dd00 | DECOMP |
| AccomplishmentEventMonitor | +0x14 | counter | 4 | FUN_0129dd00 | FUN_00ac57b0 | DECOMP |
| AccomplishmentActionSendEvent | +0x08 | refcounted action object | 4 | FUN_00635750 | 0x006344b0 | DECOMP |
| ActivateEvent | +0x08 | u32 mode, ctor writes 2 | 4 | FUN_00660600 | FUN_00657110 | DECOMP |
| ActivateEvent | +0x0C | refcounted object, stream tag 0xcb0f23f4 | 4 | FUN_00657110 | FUN_006571a0 | DECOMP |
| ActivateEvent | +0x10 | vector of 4-byte elements, capacity +0x14, u16 count +0x16 | 4 | FUN_0040e330 | FUN_00657110 | DECOMP |
| ActivateEvent | +0x18 | flag byte | 1 | FUN_00657110 | FUN_006571a0 | DECOMP |
| AssassinAccomplishmentEventCondition | +0x2C | u32 | 4 | FUN_019e00d0 | FUN_019c7e50 | DECOMP |
| AssassinAccomplishmentEventCondition | +0x30 | embedded member (table 0x02691694, self +0x34, callback +0x38) | 0xC | FUN_019e00d0 | FUN_00796370 | DECOMP |
| dispatcher DAT_02abeac4 | +0x00 | 4-byte request-node vector, u16 count at +0x06 | 8 | FUN_00454460 / FUN_004545a0 | FUN_00455ac0 | DECOMP |
| dispatcher DAT_02abeac4 | +0x08 | LOCK object: CRITICAL_SECTION pointer at +0x08 (self+0x0C) and the section at +0x0C - NOT a map (EVENTS-042/043); +0x0E is inside the CRITICAL_SECTION | 0x1C | FUN_00AC70E0 | FUN_00D587F0 / FUN_00AC6580 | DECOMP |
| dispatcher DAT_02abeac4 | +0x24 | second LOCK object, same shape as +0x08 | 0x1C | FUN_00AC70E0 | FUN_00454710 / FUN_00455ac0 | DECOMP |
| dispatcher DAT_02abeac4 | +0x40 | 0x30-byte timed entries, u16 count at +0x46 | 0x30 | FUN_0044b090 | FUN_00455ac0 | DECOMP |
| dispatcher DAT_02abeac4 | +0x06 | u16 count of the immediate 4-byte handle vector at +0x00 | 2 | FUN_004545a0 | FUN_00455ac0 | DECOMP |
| timed entry (stride 0x30) | +0x08 | entry time, low dword of a 64-bit value | 4 | not read | FUN_00455ac0 | DECOMP |
| timed entry (stride 0x30) | +0x0C | entry time, high dword | 4 | not read | FUN_00455ac0 | DECOMP |
| timed entry (stride 0x30) | +0x10 | deadline low dword; 0 with +0x14 selects the pointer at +0x1C | 4 | not read | FUN_00455ac0 | DECOMP |
| timed entry (stride 0x30) | +0x14 | deadline high dword | 4 | not read | FUN_00455ac0 | DECOMP |
| timed entry (stride 0x30) | +0x1C | pointer to an alternative 64-bit deadline | 4 | not read | FUN_00455ac0 | DECOMP |
| timed entry (stride 0x30) | +0x20 | refcounted object whose [obj] AND signmask(obj+8) decides cancellation when +0x28 is 0 | 4 | not read | FUN_00455ac0 | DECOMP |
| timed entry (stride 0x30) | +0x24 | listener map object (u16 count at +0x0E) consumed by FUN_00454710 | 4 | not read | FUN_00455ac0 | DECOMP |
| timed entry (stride 0x30) | +0x28 | flag byte: non-zero = listener-map dispatch path and weak-pointer cancellation, zero = single-listener dispatch path and object-validity cancellation | 1 | not read | FUN_00455ac0 | DECOMP |
| timed entry (stride 0x30) | +0x2C | event object dispatched and then released | 4 | not read | FUN_00455ac0 | DECOMP |
| AttackPacingEvent | +0x08 | u32 mode, ctor writes 5 | 4 | FUN_01ba4dd0 | FUN_01786970 | DECOMP |
| AttackPacingEvent | +0x0C | u32, ctor writes 0 | 4 | FUN_01ba4dd0 | FUN_01786970 | DECOMP |
| BendingObjectSoundEvent | +0x08 | refcounted object, stream tag 0x984415e | 4 | FUN_0042e3f0 | FUN_00428370 | DECOMP |
| BloodSplatterEvent | +0x08 | u32 | 4 | FUN_01298870 | FUN_01287cf0 | DECOMP |
| BloodSplatterEvent | +0x0C | u32 | 4 | FUN_01298870 | FUN_01287cf0 | DECOMP |
| BloodSplatterEvent | +0x10 | u32 | 4 | FUN_01298870 | FUN_01287cf0 | DECOMP |
| BloodSplatterEvent | +0x14 | refcounted object, stream tag 0x824a23ba | 4 | FUN_01298870 | FUN_01287cf0 | DECOMP |
| BloodSplatterEvent | +0x18 | byte | 1 | FUN_01298870 | FUN_01287cf0 | DECOMP |
| BroadcastingEventCondition | +0x98 | u32 broadcast mode (1 = copy handle, 2 = scene/audio broadcast) | 4 | FUN_018eac40 | FUN_018f6160 | DECOMP |
| BroadcastingEventCondition | +0xA0 | refcounted source value | 4 | FUN_018fc0a0 | FUN_018f6160 | DECOMP |
| BroadcastingEventCondition | +0xA4 | refcounted value copied from +0xA0 while broadcasting | 4 | FUN_018f6160 | FUN_018f6200 | DECOMP |
| CameraControlPanelInputEvent | +0x08 | u32, ctor writes 0 | 4 | FUN_01115c50 | FUN_019cbe90 | DECOMP |
| CameraControlPanelStartEavesdropEvent | +0x08 | object, stream tag 0x5fdacba0 | 4 | FUN_01b05a10 | FUN_01b00c40 | DECOMP |
| CameraControlPanelToggleCameraStateEvent | +0x08 | u32, ctor writes 0 | 4 | FUN_00fd6110 | FUN_00fd6680 | DECOMP |
| CameraControlPanelToggleCameraStateEvent | +0x0C | byte, ctor writes 0 | 1 | FUN_00fd6110 | FUN_00fd6680 | DECOMP |
| CannonballHitEventCondition | +0x2C | u32, ctor writes 0 | 4 | FUN_01302700 | FUN_012cdf50 | DECOMP |
| CannonballHitEventCondition | +0x30 | u32, ctor writes 1 | 4 | FUN_01302700 | FUN_012cdf50 | DECOMP |
| CannonballHitEventCondition | +0x34 | refcounted object, stream tag 0x984415e | 4 | FUN_012cdf50 | FUN_012d9820 | DECOMP |
| CannonballHitEventCondition | +0x38 | vector of 4-byte elements, u16 count at +0x3E, allocator DAT_04dd5ee0 | 8 | FUN_0040e330 | FUN_012cdf50 | DECOMP |
| CannonballHitEventCondition | +0x40 | byte, echoed into the base byte at +0x18 after read | 1 | FUN_012cdf50 | FUN_012cdf50 | DECOMP |
| CannonballHitEventCondition | +0x41 | byte | 1 | FUN_012cdf50 | FUN_012d9820 | DECOMP |
| CannonballHitEventCondition | +0x42 | byte | 1 | FUN_01302700 | FUN_012cdf50 | DECOMP |
| CinematicEvent | - | no own field (size 0x8 = Event base only) | 0 | n/a | n/a | DECOMP |
| ConvoyTravelResultEvent | +0x08 | u32 result, ctor writes 0 | 4 | FUN_00fd5e50 | FUN_00fd5e00 | DECOMP |
| ConvoyTravelResultEvent | +0x0C | UIString value {s32 id = -1, byte}, copied as blob | 8 | FUN_006c7ee0 | FUN_009fbbe0 | DECOMP |
| CoordinatorBaseTestEvent | - | no own field (size 0x8 = Event base only) | 0 | n/a | n/a | DECOMP |
| CrewEvent | +0x08 | u32, ctor writes 0 | 4 | FUN_01761c40 | FUN_00426fc0 | DECOMP |
| CrewEvent | +0x0C | u32, ctor writes 1 | 4 | FUN_01761c40 | FUN_00426fc0 | DECOMP |
| CrewEvent | +0x10 | byte, ctor writes 0 | 1 | FUN_01761c40 | FUN_00426fc0 | DECOMP |
| CriticalMessageBaseUIEvent | - | no own field (size 0x8 = UIEvent base only) | 0 | n/a | n/a | DECOMP |
| CriticalMessageClearMessageEventSeed | - | no own field (size 0x14 = EventSeed base only) | 0 | n/a | n/a | DECOMP |
| CustomActionDangerEvent | +0x04 | vector of 4-byte elements: data +0x04, cap OR flags +0x08 (bit 15 = own the buffer), u16 count +0x0A | 8 | FUN_00a062a0 | FUN_011b58e0 | DECOMP |
| CustomActionReactionEvent | - | no own field (size 0x4 = vptr only, no ctor) | 0 | n/a | n/a | DECOMP |
| request node (0xC, pool DAT_02ABEAC0) | +0x00 | next-free link while pooled, otherwise vtable 0x01E418D4 | 4 | FUN_004526a0 | FUN_004526a0 | DECOMP |
| request node (0xC, pool DAT_02ABEAC0) | +0x04 | listener-map token passed to FUN_00454710 | 4 | FUN_00434df0 | 0x00455f30 | DECOMP |
| request node (0xC, pool DAT_02ABEAC0) | +0x08 | refcounted event holder, default &DAT_04dd5f8c | 4 | FUN_004526a0 | 0x00455f30 | DECOMP |
| listener map object | +0x08 | array of listener-slot pointers | 4 | not read | FUN_00454710 | DECOMP |
| listener map object | +0x0E | u16 listener count | 2 | not read | FUN_00454710 | DECOMP |
| listener map object | +0x10 | dispatch counter incremented under the lock | 4 | FUN_00454710 | FUN_00454710 | DECOMP |
| | | | | | | |

### Class AFSEventSeed
`0x02688BFC`, **13 slots**, 0x14 bytes, factory/ctor `FUN_00fd4b50` (`part_00113.c:9597`).

The base of the whole *seed* family: a reflected, serialisable event description. Ctor chain is
`FUN_00fd4b50` -> `FUN_00735500` (unregistered base, vtable `0x01E6872C`), which zeroes `+4`/`+8`/`+0xC`
and sets the byte at `+0x10` to 1. Dtor `FUN_00fd4b70` -> `FUN_0073e520` deletes the payload at `+4`
through its own vtable, deallocates `+0xC`, then chains to `FUN_00a1c980`.

Slot map: `[0]` deleting dtor, `[1]` empty (`FUN_01243a70`), `[2]` read (`FUN_00752930` ->
`FUN_00738600`: u32 -> `+8`, byte -> `+0x10`, objects -> `+4` and `+0xC`, after a 5-byte remaining
check), `[3]` clone (`FUN_00fd4ba0` -> factory `FUN_00a38120` + `FUN_00743070`), `[4]` empty,
`[5]` descriptor getter, `[6]` `return 0`, `[7]` `0x01423420` (thunk), **`[8]` publish**
(`FUN_00fc8d30`, `ret 0xc`), `[9]` not in corpus, `[10]` `FUN_01243a70` empty, `[11]`/`[12]` not in corpus.

Length settled three ways: the next head `0x02688C30` (`HudBowlsUpdatePlayerEvent`) is installed by its
own slot 0 `FUN_00fd4c60`, the slot-5 getter rule says 13, and record size 0x14 leaves no room for
more state. Owner: reflection factory only -- the ctor has 0 static callers (E1).
Claims EVENTS-001..004, 025.

### Class AccomplishmentActionSendEvent
`0x01E5A4E0`, **9 slots**, 0xC bytes, factory/ctor `FUN_00635780` (`part_00025.c:14302`).

An "Event" (not a seed): base is `FUN_005f0350` (the class layout is vptr, `+4` inherited refcounted
slot, `+8` own refcounted object). It carries one action object at `+8`; the class exists to *send* it.

Slot map: `[0]` dtor `FUN_0063d340` (virtual-deletes `+8`, then `FUN_005ef630`), `[1]` empty, `[2]`
read `FUN_00635750` (base read then `FUN_009fdb00` polymorphic read into `+8`), `[3]` clone
`FUN_0063fb00` (factory + `FUN_00411870` copy of `+8`), `[4]` empty, `[5]` getter
`mov eax,[0x27809d4]`, `[6]` `return 0`, `[7]` `FUN_006357a0` (calls payload vt[7]), `[8]` `0x006344b0`
(calls payload vt[8] with three zeros -- the send).

Length: the walk ends on a non-code dword after slot 8 and record size 0xC matches `+8` being the last
field, so 9 slots is exact. Claims EVENTS-011, 012.

### Class AccomplishmentEvent
`0x01E68380`, **10 slots**, **0x8 bytes**, factory/ctor `FUN_00736030`
(`part_00037.c:16346`), also inlined as `FUN_00733f50` (4 callers) with dtor `FUN_00733f70`.

The purest "Event" in the bucket: base ctor `FUN_00650df0` installs vtable `0x01E52FC8` and only sets
`+4 = &DAT_04dd5f8c` (the empty refcounted value). Nothing else is added, which is why the record size is
0x8. It is a *handle* to an `AccomplishmentEvent` payload, not the payload.

Slot map: `[0]` dtor `FUN_00736050`, `[1]` empty, `[2]` read `FUN_01bffd00` -> `FUN_0064d790`
(9-byte check then a tagged read of `+4`, tag `0xbb96607d`), `[3]` clone `FUN_00736080` (factory +
`FUN_0064d7d0`), `[4]` empty, `[5]` getter `0x00733f40` = `mov eax,[0x27a3298]`, `[6]` `return 0`,
`[7]` `jmp 0x01426100` (empty), `[8]` `FUN_00744c10` (allocate 8x4-pool block, base-ctor it, share
`+4` with a refcount bump = clone handle), `[9]` `FUN_0064a080` -> id via `FUN_005220e0`.

Owner: reflection factory (`FUN_00736030` has 0 static callers); real producers use the inline
`FUN_00733f50` from 4 sites (`FUN_01432b10`, `FUN_0143acb0`, `FUN_0143ace0`, `FUN_0144cd20`).
Claims EVENTS-009, 010.

### Class AccomplishmentEventMonitor
`0x026A7CF0`, **22 slots**, 0x18 bytes, factory/ctor `FUN_01281070`
(`part_00143.c:279`), base `FUN_006791c0` (vtable `0x01E5D500`, sets the byte at `+4` to 0).

This is the *consumer side* of the bucket: a small counter that recognises an event by its
(id `+0x08`, sub-id `+0x0C`) pair and accumulates.

Slot map: `[0]` dtor `FUN_012810a0`, `[1]` empty, `[2]` read `FUN_01289010` (base read then 10-byte
check, u32 -> `+8`, u32 -> `+0xC`, byte -> `+0x10`, byte -> `+0x11`), `[3]` clone `FUN_012810d0`
(factory + `FUN_005d23f0`, then copies `+8`/`+0xC`/`+0x10`/`+0x11`), `[4]` empty, `[5]` getter
`mov eax,[0x2900c78]`, `[6]` `return 0`, `[7]` `jmp 0x01426100`, `[8]` `return 0` (`FUN_009ed490`),
**`[9]` `FUN_0129dd00` match-and-accumulate**, `[10]` `return 0` (`FUN_0169eb60`), `[11]`
clear `+4` (`FUN_01148380`), `[12]`-`[16]` empty, `[17]` get `+0x14` (`FUN_00ac57b0`),
`[18]` `return 0`, `[19]`/`[21]` `return 1` (`FUN_0076bf10`), `[20]` clear `+0x14` (`FUN_00d229e0`).

Length: next head `0x026A7D48` (unnamed sibling, same 22-slot shape) is installed by its own slot 0
`FUN_01281140`; the getter rule independently says 22; slots 45+ are over-read. Claims EVENTS-013..015.

### Class AccomplishmentStateUpdateEvent
`0x01E40C30`, **10 slots**, 0x10 bytes, factory/ctor
`FUN_00424b90` (`part_00002.c:1395`), also inlined as `FUN_00422a10`.

An Event (base `FUN_00650df0`, vtable `0x01E52FC8`) with exactly two u32 fields at `+8` and `+0xC` --
most likely a (state id, value) pair.

Slot map: `[0]` dtor `FUN_00424bb0`, `[1]` empty, `[2]` read `FUN_01786970` (base read, 8-byte check,
u32 -> `+8`, u32 -> `+0xC`), `[3]` clone `FUN_00424be0` (factory descriptor `0x02747008` +
`FUN_0064d7d0`, then copies both u32s), `[4]` empty, `[5]` getter `mov eax,[0x2747008]`, `[6]`
`return 0`, `[7]` `jmp 0x01426100`, `[8]` clone handle `FUN_0043a2e0`, `[9]` `FUN_0064a080` id.

Length: next head `0x01E40C58` installed by its own slot 0 `FUN_00424c40`; getter rule also 10.
Claim EVENTS-016.

### Class ActivateEvent
`0x01E5C570`, **10 slots**, 0x1C bytes, factory/ctor `FUN_00660600`
(`part_00028.c:3422`).

The head of a packed cluster of "activate" events: its ctor does not call a base ctor at all -- it
installs the vtable, sets `+4 = &DAT_04dd5f8c`, `+8 = 2` (a mode/enum), `+0xC = &DAT_04dd5f8c`, builds a
vector at `+0x10` (`FUN_00a062a0`, capacity at `+0x14`, u16 count at `+0x16`) and clears the byte at
`+0x18`. Dtor `FUN_00660640` -> `FUN_0065c150` (vtable store, then releases `+4`/`+0xC` and the object at
`+0x10` if bit 15 of `+0x14` says it is owned).

Slot map: `[0]` dtor, `[1]` empty, `[2]` read `FUN_00657110` (base read, 14-byte check, u32 -> `+8`,
object tag `0xcb0f23f4` -> `+0xC`, byte -> `+0x18`, then rebuilds the vector at `+0x10`), `[3]` clone
`FUN_006571a0` (deep copy), `[4]` empty, `[5]` getter `mov eax,[0x2786314]`, `[6]` `return 0`, `[7]`
empty, `[8]` `0x00668f40` (not in corpus), `[9]` `FUN_0064a080` id.

Length: next head `0x01E5C598` is installed by its own slot 0 `FUN_006641b0`; the getter rule's 23 is
wrong here because it walked into the sibling tables. Claims EVENTS-017, 018.

### Class AssassinAccomplishmentEventCondition
`0x02710150`, **26 slots**, 0x3C bytes, factory/ctor
`FUN_019e00d0` (`part_00226.c:8451`).

Not an event at all -- an AI **Condition** (the `FUN_005d09e0` root also seen in the AI/navigation
family, vtable `0x01E55328`, with the entity-binding fields and the literal strings `Target Entity` and
`Entity2` at `+0x1C`/`+0x20`). It is in this cluster because its job is to test whether an
accomplishment event happened: the ctor sets `+0x2C = 0`, builds an embedded polymorphic member at
`+0x30` (vtable `0x02691694`, self pointer at `+0x34`, callback `FUN_019c3f90` at `+0x38`) and registers
it with `FUN_00796370`, then clears the byte at `+0x18`.

Slot map (partial read): `[0]` dtor `FUN_019d1fc0`, `[1]` `FUN_009f0ab0`, `[2]` read `FUN_01c04b50`,
`[3]` clone `FUN_019c7e50` (factory `0x02a555c8`, copies `+0x2C`), `[4]` empty, `[5]` getter
`mov eax,[0x2a555c8]`, `[6]` `return 0`, `[17]` `FUN_019c3f50` clears `+0x10` then calls
`FUN_00712390`/`FUN_00777350`, `[18]` `FUN_019c3f70` (not read), **`[22]`/`[24]` handle write (`FUN_00411ba0`/`FUN_00411c00`),
`[23]`/`[25]` handle id read (`FUN_004168d0`/`FUN_00416910`)**, `[41]`/`[42]` large functions (not read).

Length: next head `0x027101b8` is installed by its own slot 0 `FUN_019d2000`; the getter rule agrees at
26. Claims EVENTS-022, 023.

### Class AssassinAccomplishmentEventSeed
`0x026C1FE0`, **14 slots**, 0x1C bytes, factory/ctor
`FUN_01426a30` (`part_00163.c:7564`).

The concrete *seed* for the accomplishment system: base is the unregistered second-level seed
`FUN_0073e590` (vtable `0x01E68E78`), which is the `0x01E6872C` field set plus a u32 mode at `+0x14`
(default 1) and a refcounted payload at `+0x18` (default `&DAT_04dd5f8c`).

Slot map: `[0]` dtor `FUN_01426a50`, `[1]` empty, `[2]` read `FUN_019fbeb0` (returns a table pointer --
the only stub read in this set, not yet characterised), `[3]` clone `FUN_01426a80` (factory `0x02962cbc`
+ `FUN_00743340`), `[4]` empty, `[5]` getter `mov eax,[0x2962cbc]`, `[6]` `return 0`, `[7]` `jmp
0x00735520`, **`[8]` publish `FUN_00743380`**, `[9]` `0x01432b90` (materialise the concrete event object
of vtable `0x026C36B4` into `+4`), `[10]` empty, `[11]`/`[12]` `0x00409d20`/`0x00409d30` (stubs),
`[13]` `0x01423430` (thunk to `FUN_00712390`).

Length: next head `0x026C2018` installed by its own slot 0 `FUN_01426d30`; getter rule says 14.
Claims EVENTS-019..021.

### Class AttackPacingEvent
`0x02724BEC`, **10 slots**, 0x10 bytes, factory `FUN_01bb1b50` (`part_00244.c:6206`), ctor
`FUN_01ba4dd0` (`part_00243.c:13069`).

An Event handle (base `FUN_00650df0`) that carries an attack *pacing* selection: `+8 = 5` and `+0xC = 0`
out of the ctor. There is no payload object, so both fields are values, not handles.

Slot map: `[0]` dtor `FUN_01bb1b80` (chains `FUN_0064d820`), `[1]` empty, `[2]` read `FUN_01786970`
(Event base read, 8-byte check, u32 -> `+8`, u32 -> `+0xC`), `[3]` clone `FUN_01bb1bb0` (factory
descriptor `0x02a9d7f0` + copy of both u32), `[4]` empty, `[5]` getter `FUN_01ba4dc0` =
`mov eax,[0x2a9d7f0]`, `[6]` `return 0`, `[7]` `0x006dda60` (`jmp 0x01426100`, empty), `[8]` clone handle
`FUN_0043a2e0`, `[9]` id `FUN_0064a080`.

Length 10 settled twice: the dword at `0x02724c14` is `FUN_01bb1c60`, whose body stores `0x02724c14` (the
next class's dtor), and the slot-5 rule also says 10; the record size 0x10 equals the 8-byte Event base
plus exactly two u32. Producer: `FUN_01938fe0` (`part_00218.c:12408`) does
`FUN_00418a80(0x10,4)` -> this ctor -> append into the global object list `DAT_02ac1fbc`.
Claims EVENTS-031.

### Class BendingObjectSoundEvent
`0x01E41668`, **10 slots**, 0xC bytes, factory `FUN_00436130` (`part_00003.c:2568`), ctor
`FUN_0042e3f0` (`part_00002.c:10106`).

Event handle plus **one** refcounted payload at `+8` (default `&DAT_04dd5f8c`). This is the "an object
finished bending / creaking" audio cue: the payload is a sound-event object.

Slot map: `[0]` dtor `FUN_0042e410` (lock-xadd release of `+8`, then `FUN_0064d820`), `[1]` empty,
`[2]` read `FUN_00428370` (base read `FUN_0064d790`, 9-byte check, `FUN_009f55c0` tag `0x984415e` into
`+8`), `[3]` clone `FUN_004283b0` (factory `0x02748448` + `FUN_00a2b760` deep copy), `[4]` empty,
`[5]` getter `0x00424480` = `mov eax,[0x2748448]`, `[6]` `return 0`, `[7]` `0x006dda60` (empty thunk),
`[8]` `FUN_0043a2e0`, `[9]` `FUN_0064a080`.

Length 10: dword at `0x01e41690` is `FUN_0042e460`, which stores `0x01e41690`; the slot-5 rule agrees and
the record size is 0xc. Producer `FUN_006eda60` (`part_00034.c:9781`) has the same
`FUN_00418a80(0xc,4)` + ctor + `DAT_02ac1fbc` shape as AttackPacingEvent's.
Claims EVENTS-032.

### Class BloodSplatterEvent
`0x026A8BD0`, **10 slots**, 0x1C bytes, factory `FUN_01298870` (`part_00144.c:7432`).

Event handle with the richest payload of the six Event classes read here: three u32 at `+8`, `+0xC`,
`+0x10`, one refcounted object at `+0x14` and a byte at `+0x18`. A blood-spatter cue (impact position /
damage numbers / decal id) is the natural reading, but the three u32 are only proven to be u32s.

Slot map: `[0]` dtor `FUN_0128d910`, `[1]` empty, `[2]` read `FUN_01287cf0` (base read, **13-byte** check,
u32/u32/u32, byte, then `FUN_009fc0b0` tag `0x824a23ba` into `+0x14`), `[3]` clone `FUN_01287d60`
(factory `0x02906a50`, copies the three u32 and the byte, `FUN_00a2d870` copies `+0x14`), `[4]` empty,
`[5]` getter `FUN_012806c0`, `[6]` `return 0`, **`[7]` `FUN_0194ed00`** (releases `+0x14` and resets it to
`&DAT_04dd5f8c` = "clear"), **`[8]` `FUN_0129d110`** (new 0x1c, inline ctor writes vtable `0x026a8bd0` and
the defaults, then `FUN_012987d0` copies the source = clone with a fresh allocation), `[9]` `FUN_0064a080`.

Length 10: dword at `0x026a8bf8` is `FUN_0128da80`, which stores `0x026a8bf8`; record size 0x1c.
Claims EVENTS-033.

### Class BroadcastingEventCondition
`0x027038A0`, **26 slots**, 0xB8 bytes, factory `0x01904C20` (`jmp 0x018fc0a0`), ctor
`FUN_018fc0a0` (`part_00215.c:10909`), dtor `FUN_018f5f30` (`part_00215.c:5366`).

A Condition (root `FUN_005d09e0`, plus `FUN_004e0450` and `FUN_006b0f50`) that starts and stops a
*broadcast* of some state: three embedded dispatched members at `+0x2C` (table `0x0270386c`), `+0x5C`
(table `0x0270384c`) and `+0xA8` (table `0x01e4c5f4`, self `+0xAC`, callback `FUN_018eacd0`, registered by
`FUN_00796370`), two state objects at `+0x94`/`+0x9C`, two refcounted values at `+0xA0`/`+0xA4`, the mode
at `+0x98` and a cleared byte at `+0x18`.

Slot map (read): `[0]` deleting dtor `FUN_018fc120` -> `FUN_018f5f30`, `[1]` `FUN_009f0ab0`, `[2]` read
`FUN_018eac40` (base read `FUN_01a75160`, tagged object -> `+0x94`, u32 -> `+0x98`, object -> `+0x9C`,
`0x984415e` -> `+0xA0`), `[3]` clone `FUN_01904c30`, `[4]` empty, `[5]` getter `0x018e6740` (record
`0x02a2d220`), `[6]` `return 0`, `[7]` `FUN_018e6750` (calls slot 7 of `+0x94` and `+0x9C`, then
`thunk_FUN_009f2eb0`), `[17]`/`[18]` broadcast start/stop, `[22]`-`[25]` the generic Condition handle
accessors (`FUN_00411ba0`/`FUN_004168d0`/`FUN_00411c00`/`FUN_00416910`).

Length 26 is hard: the dword at `0x02703908` (+0x68) is not code, it is the first 4 bytes of the string
`BroadcastingEventCondition_ID_0x%l8lX`, and the slot-5 rule independently stops at 26.
Claims EVENTS-034, 035, 041.

### Class CameraControlPanelInputEvent
`0x02697158`, **10 slots**, 0xC bytes, factory `FUN_0111d3d0` (`part_00129.c:690`), ctor
`FUN_01115c50` (`part_00128.c:8120`).

Event handle plus one u32 at `+8` (ctor writes 0) - the camera-control-panel path turns a panel input into
a one-word event. Reader `FUN_019cbe90` does the Event base read then a 4-byte-checked u32 into `+8`.

Slots: `[0]` `FUN_0111d3f0`, `[1]` empty, `[2]` `FUN_019cbe90`, `[3]` `FUN_0111d420`, `[4]` empty,
`[5]` getter `FUN_01115c40` (`mov eax,[0x28c8130]`, record `0x028cab28`), `[6]` `return 0`, `[7]` empty
thunk, `[8]` `FUN_0043a2e0`, `[9]` `FUN_0064a080`.

Length 10 -- **and vt.py's 20-slot candidate is wrong**: the dword at `0x02697180` is `FUN_0111d4e0`, a
dtor that delegates to `FUN_01115c80` instead of storing its own table address, so the boundary heuristic
missed it; that second quartet's getter (slot 15 = `FUN_01115c70`) returns a *different* descriptor
`0x028c81e8`. Producer `FUN_01686140`. Claims EVENTS-036.

### Class CameraControlPanelStartEavesdropEvent
`0x0271C3F8`, **10 slots**, 0xC bytes, factory `FUN_01b0b530` (`part_00237.c:8113`), ctor
`FUN_01b05a10` (`part_00237.c:2974`).

Event handle plus one object at `+8` (stream tag `0x5fdacba0`, 9-byte check, deep-copied by
`FUN_00a2b760`). The camera panel's "start eavesdropping" command.

Slots: `[0]` `FUN_01b05a30`, `[1]` empty, `[2]` `FUN_01b00c40`, `[3]` `FUN_01b00c80`, `[4]` empty,
`[5]` getter `FUN_01afb6f0` (`mov eax,[0x2a7dd70]`, record `0x02a80850`), `[6]` `return 0`, `[7]` empty
thunk, `[8]` `FUN_0043a2e0`, `[9]` `FUN_0064a080`.

Length 10: `0x0271c420` holds `FUN_01b05ab0` and its quartet's getter `FUN_01afb7c0` returns
`0x02a7e22c`, so the table ends at slot 10 despite vt.py's 54-slot candidate. Producer `FUN_01a4cb20`.
Claims EVENTS-037.

### Class CameraControlPanelToggleCameraStateEvent
`0x02689178`, **10 slots**, 0x10 bytes, factory `FUN_00fd6110` (`part_00114.c:1016`).

The only one of the four camera-panel classes with a **two-level** base: `FUN_00650df0` (Event,
`0x01e52fc8`) then `FUN_005f0190` (`part_00022.c:7809`, installs the intermediate table `0x01e56efc`), then
its own table. Fields: u32 at `+8` (0), byte at `+0xC` (0) - and note the stream order is byte `+0xC`
first, then u32 `+8`.

Slots: `[0]` `FUN_00fd6130`, `[1]` empty, `[2]` `FUN_00fd6680` (base read `FUN_01bffd00`), `[3]`
`FUN_00fd6160` (factory `0x028986c0`, base copy `FUN_007cc4e0`), `[4]` empty, `[5]` getter `0x00fc8fe0`
(record `0x0289e7e8`), `[6]` `return 0`, `[7]` `0x01876710` = `jmp 0x006dda60` (empty), `[8]`
`FUN_0043a2e0`, `[9]` `FUN_0064a080`.

Length 10: slot 10 is `FUN_00fd61c0`, which stores `0x026891a0`. Claims EVENTS-038.

### Class CannonballHitEventCondition
`0x026AD2E8`, **26 slots**, 0x68 bytes, factory `0x01305D70` (`call 0x01302700`), ctor `FUN_01302700`
(`part_00148.c:19809`), dtor `FUN_012d98d0` (`part_00147.c:10222`).

A Condition bound to the two entities **`Attacker`** (string at `+0x1C`) and **`Target`** (`+0x20`), i.e.
"did a cannonball hit X". Layout: u32 `+0x2C` (0), u32 `+0x30` (1), refcounted object `+0x34`
(tag `0x984415e`), 4-byte-element vector at `+0x38` (u16 count `+0x3E`, allocator `DAT_04dd5ee0`), bytes
`+0x40`/`+0x41`/`+0x42`, and **three** registered embedded members at `+0x44` (table `0x026ad0f4`, cb
`LAB_012d9a70`), `+0x50` (`0x026ad100`, cb `LAB_012d9b60`) and `+0x5C` (`0x026ad10c`, cb `FUN_012fc540`).

Slot map (read): `[0]` deleting dtor `FUN_012df990` -> `FUN_012d98d0`, `[1]` `FUN_009f0ab0`, `[2]` read
`FUN_012cdf50` (0x14-byte check: byte `+0x40`, byte `+0x41`, u32 `+0x2C`, u32 `+0x30`, tagged object
`+0x34`, byte `+0x42`, then fills the vector's `+0x3E` elements and finally copies `+0x40` into the base
byte `+0x18`), `[3]` clone `FUN_012d9820`, `[4]` empty, `[5]` getter `0x012b25d0` (record `0x02916fa0`),
`[6]` `return 0`, `[7]` `FUN_0169b590` (not read), `[17]`/`[18]` begin/end of the evaluation, `[22]`-`[25]`
the generic handle accessors.

Length 26: the dword at `+0x68` is not code. Claims EVENTS-039, 040, 041.

## LANE-AUDIT 2026-10-27 -- the +0x08 lane of DAT_02ABEAC4 does not exist

FUN_00450EA0 (bdis 0x00450EC3-0x00450EE1) builds a 0x48-byte object: vector header at +0x00 (count u16 +0x06), a 0x1C-byte lock at +0x08, a second 0x1C-byte lock at +0x24, vector header at +0x40 (count u16 +0x46). FUN_00AC70E0 = lock ctor (ptr at +0 -> self+4, InitializeCriticalSectionAndSpinCount(self+4, 0x1000)); FUN_00D587F0 = Enter (part_00093.c:348), FUN_00AC6580 = Leave (part_00071.c:27493). So the '+0x08 vector, count +0x0E' E12/ui-hud both recorded is the CRITICAL_SECTION at +0x0C (DebugInfo at +0x0C, LockCount at +0x10, SpinCount 0x1000 at +0x20) - an empty-vector look-alike, which is why nothing ever iterates it. The array-at-+8/count-at-+0x0E structure they were both describing is the listener map object consumed by FUN_00454710 (part_00004.c:1016-1037: count u16 at +0xE, pointer array at +8). The immediate lane at +0x00 holds 4-byte pointers to 0xC request nodes (vtable 0x01E418D4, unregistered) allocated from pool DAT_02ABEAC0 by FUN_004526A0 / FUN_00452320; node +4 = listener-map token, node +8 = refcounted event holder. Node slot 1 = 0x00455F30, which unwraps node+8 and calls FUN_00454710(event, node+4), i.e. the request lane IS the immediate lane. The pump FUN_00455AC0 calls slot 1 on each element at bdis 0x00455E10-0x00455E17.


### Class CinematicEvent 0x01E56EAC, 10 slots, 0x8 bytes, descriptor 0x02778B68 (record 0x0277AFF8, id 6EFDDD06, size 8, factory 0). A bare Event handle with no own state: it is CinematicEvent purely by identity (slot 5 descriptor). Slot map: [0] FUN_005F22B0 deleting dtor (stores own table, FUN_0064d820 base dtor, optional FUN_00f177aa free), [1]/[4] empty, [2] 0x01BFFD00 base read, [3] FUN_007CC4E0 base copy, [5] 0x005F00E0 descriptor getter, [6] FUN_006C7780 return 0, [7] 0x006DDA60 -> jmp 0x01426100 empty, [8] FUN_005FC380 clone handle, [9] FUN_0064A080 id. Length is 10: the next head 0x01E56ED4 belongs to SyncPointReachedEvent (desc 0x02778B6C, ctor FUN_005F2290) whose slot 15 getter returns that other descriptor, so vt.py's 20-slot candidate is the packed-sibling trap of E3b. Owner: reflection has no factory here, so instances only come from FUN_005FC380 (slot 8) and from derived ctors - e.g. the dtor FUN_005F3E60 chains a derived class with table 0x01E572CC down through this dtor. Producer hunt for a plain CinematicEvent allocation found none (vt_refs 01E56EAC -> 005F22B0, 005F3E60, 005FC380 only).


### Class ConvoyTravelResultEvent 0x026890F4, 10 slots, 0x14 bytes, descriptor 0x028985B0 (record 0x0289E608, id 11E49CE3, size 0x14, factory FUN_00FD5E50). A UIEvent (base vtable 0x01E56EFC via FUN_005F0190) carrying a u32 result at +8 and an embedded UIString at +0xC. The member at +0xC is a reflected *value type*, not an object: its descriptor getter FUN_006C7ED0 returns PTR_PTR_02794E54 = record 0x02798438 name UIString id 81A7045D size 8 factory 0x006CB080 kind 1; the ctor initialises it to {id=-1, byte 0} via FUN_006C7EE0. Slot map: [0] FUN_00FD5E80 dtor (own table, FUN_01426100 empty, FUN_005F01B0 UIEvent dtor, optional free), [1]/[4] empty, [2] FUN_00FD5E00 read (base read FUN_01BFFD00 then UIString via FUN_009FBBE0 after a 4-byte check, then u32 into +8), [3] FUN_00FD5EC0 clone (FUN_00A38120(0x028985B0) + FUN_007CC4E0 base copy + FUN_00A275A0 UIString copy + u32 copy), [5] 0x00FC8F90 getter, [6] return 0, [7] 0x01876710 -> jmp 0x006DDA60 -> jmp 0x01426100 empty, [8] FUN_0043A2E0 clone handle, [9] FUN_0064A080 id. Length 10 by both the +0x28 boundary candidate (next head 0x0268911C installed by its own slot 0 FUN_00FD5F70) and the descriptor-getter rule. Owner: factory FUN_00FD5E50, which has 0 static callers (E1) - the class is a UI notification posted by gameplay code, and it is the only event in this wave whose payload is player-visible text.


### Class CoordinatorBaseTestEvent 0x01E5C494, 10 slots, 0x8 bytes, descriptor 0x02784E98 (record 0x02786D68, id CEEEC763, size 0x8, factory FUN_00659870). The simplest event in the bucket: a bare Event handle (base 0x01E52FC8) with no field of its own - ctor FUN_00659870/FUN_00653700 only writes +4 = &DAT_04dd5f8c and stores the table, dtor FUN_00653710 resets to the base table, releases +4 by lock-xadd and chains FUN_00A1C980. Slot 2 0x01BFFD00 base read, slot 3 FUN_0064F5C0 = FUN_00A38120(PTR_DAT_02784E98) + FUN_0064D7D0 base copy, slot 5 FUN_00648DF0 returns descriptor 0x02784E98, slot 6 return 0, slot 7 the empty FUN_01426100, slot 8 FUN_0043A2E0 clone handle, slot 9 FUN_0064A080 id. Length is 10: the dword at 0x01E5C4BC is the float literal 0x4123D70B (10.24) sitting between the tables, and the real next head 0x01E5C4C0 is stored only by the unrelated ctor FUN_0065A330 - so vt.py's 11-slot getter boundary is the interleaved-literal artifact of E3b. Name says test scaffolding: no producer found (vt_refs 01E5C494 -> 00653700, 00659870, both constructors).


### Class CrewEvent 0x026F0164, 10 slots, 0x14 bytes, descriptor 0x029E8770 (record 0x029EA688, id 1C873104, size 0x14, factory FUN_01761C40). An Event handle (base 0x01E52FC8) with a two-word + flag payload: +8 u32 (ctor 0), +0xC u32 (ctor 1), +0x10 byte (ctor 0) - most plausibly a crew/member id, a crew state and a bool, but only the u32/u32/byte widths are proven. Slot map: [0] FUN_01761C70 dtor (FUN_0064D820 base dtor, optional free), [1]/[4] empty, [2] FUN_00426FC0 read (FUN_0064D790 base read, 9-byte bounds check, then +8, +0xC, +0x10 in stream order), [3] FUN_01761CA0 clone (FUN_00A38120(0x029E8770) + FUN_0064D7D0 base copy + the three fields), [5] 0x01759950 getter, [6] return 0, [7] 0x006DDA60 -> jmp 0x01426100, [8] FUN_0043A2E0 clone handle, [9] FUN_0064A080 id. Length 10: the next head 0x026F018C is stored by its own ctor FUN_01761CF0 and by the dtor pair FUN_01761D10/FUN_017599A0, and the descriptor-getter rule agrees. Owner: this is one of the few events with a real producer helper - FUN_0121D180 (part_00139.c:4408-4438) locks, does FUN_00418A80(0x14,4), runs the alternate inline ctor FUN_01759960 (same body as the factory) and appends the pointer to DAT_02AC1FBC, i.e. it is queued for end-of-pass destruction (E10).


### Class CriticalMessageBaseUIEvent 0x026C355C, 10 slots, 0x8 bytes, descriptor 0x0296BA80 (record 0x0296F008, id 9B091C03, size 0x8, factory FUN_01431F60). A stateless base for the critical-message UI events: ctor FUN_01431F60 is only FUN_005F0190 (UIEvent base 0x01E56EFC) + own table store, dtor FUN_01432110 stores its table then FUN_0073E520, slot 2 is FUN_009AB370 = 'call base read and return' with no own field, slot 3 FUN_01431F80 = FUN_00A38120(0x0296BA80) + FUN_007CC4E0 base copy. So the class exists only to give 'any critical message' a type. Length 10: the next head 0x026C3584 is a different class (CriticalMessageShowMessageUIEvent, desc 0x0296BA84, id 34A52917, size 0x1C, ctor FUN_01432010 which sets +8 = 5.0f, +0xC = 0, a UIString at +0x10 and a byte at +0x18), and the descriptor-getter rule agrees. The whole family in this cluster is: 0x026C355C BaseUIEvent -> 0x026C3584 ShowMessageUIEvent (0x1C bytes, float duration + UIString) and 0x026C35AC ClearMessageUIEvent (0x8 bytes), both UIEvent-derived, plus the seed 0x026C3608 that materialises the clear event.


### Class CriticalMessageClearMessageEventSeed 0x026C3608, 14 slots read (0..13), 0x14 bytes, descriptor 0x0296BB20 (record 0x0296F188, id 7057E680, size 0x14, factory FUN_014321F0). A registration-class EventSeed (base 0x01E6872C via FUN_00735500) that adds no field: size 0x14 equals the base seed size and slot 2 is the *inherited* base read FUN_00752930, which is exactly why the class needs no new serialisation. Slot map read: [0] FUN_01432210 dtor (own table then seed base dtor FUN_0073E520, optional free), [1]/[4] empty, [2] FUN_00752930 base read, [3] FUN_01432240 clone = FUN_00A38120(0x0296BB20) + FUN_00743070 seed-base copy, [5] 0x014264E0 getter, [6] return 0, [7] 0x01423420 (to FUN_01243A70 empty), [8] FUN_00FC8D30 publish, [9] FUN_0143A150 materialise, [10] empty, [11]/[12] 0x00409D20/0x00409D30 stubs, [13] 0x01426530 = mov eax,0xF71162CB; ret (an opaque constant, NOT the id of the event it materialises - that one is 0x745B0CA6, and 0xF71162CB is not in the registry). Slot 9 FUN_0143A150 allocates 8 bytes, runs FUN_005F0190 (UIEvent base) and stores table 0x026C35AC = CriticalMessageClearMessageUIEvent, then assigns the object to seed +4: so the seed's whole job is 'publish a clear-critical-message UI event'. LENGTH CAVEAT: vt.py's 43-slot verdict and its +0xAC candidate are an over-read of a packed cluster of 3-4 slot tables (slots 15+ are triplets ending in 0x00F17A13, and the nearest independently confirmed head inside the walk is 0x026C3658 = slot 20); the class map I read is 14 slots, which matches its sibling AssassinAccomplishmentEventSeed (14), but the exact end between 14 and 20 is not terminator-proven.


### Class CustomActionReactionEvent 0x0269D520, 9 slots, 0x4 bytes, descriptor 0x028D8ED8 (record 0x028E0118, id 0FC1F98C, size 0x4, factory 0, parent id 2 = no parent). A pure marker base: the whole object is a vptr, there is no ctor in the image (factory 0), no read, no fields. Slot map: [0] FUN_011A3440 dtor (own table then FUN_00A1C980), [1]/[2]/[4] empty FUN_01243A70, [3] FUN_00678550 = FUN_00A2B630 + empty, [5] 0x011A0A40 getter, [6] return 0, [7] empty, [8] 0x00F17A13 (a real body, push [0x4de0320]; call [0x1e3a190]). Length 9: the next head 0x0269D544 is CustomActionPlayerSocialInteraction (record id A62CEB3B, size 0x10, factory FUN_011A34D0) whose own slot 0 FUN_011B5950 stores 0x0269D544 and then chains down to 0x0269D520, which is that class's proof of descent from this one.


### Class CustomActionDangerEvent 0x0269F2E4, 9 slots, 0xC bytes, descriptor 0x028D8F00 (record 0x028E0178, id 769F485A, size 0xC, factory FUN_011D1590, parent id 0FC1F98C = CustomActionReactionEvent). A CustomAction event carrying ONE variable-length list and nothing else: an 8-byte vector header at +4 (data +4, capacity|flags +8 with bit 15 = own-the-buffer, u16 count +0xA), i.e. 4-byte elements. The ctor FUN_011D1590 is only 'store own table; FUN_00A062A0(ecx = this+4)' - it never calls a base ctor because the base has none. Slot map: [0] FUN_011CADB0 dtor (own table, release the vector when bit 15 of +8 is clear and data non-null, then store the BASE table 0x0269D520 and FUN_00A1C980), [1]/[4] empty, [2] FUN_011B58E0 read (FUN_0040E330 resizes the vector then reads count 4-byte elements), [3] FUN_011C1A90 clone (FUN_00A38120(0x028D8F00) + FUN_00678550 base copy + element copy), [5] FUN_011A0A50 getter, [6] return 0, [7] empty, [8] 0x011A3470 = 'return count != 0' (has-any-entries predicate). Length 9: next head 0x0269F308 is installed by its own slot 0 FUN_011C1BA0 (a dtor that releases a vector with the count at +0xA), and the descriptor-getter rule agrees. Parentage is double-anchored: the dtor's table store AND the record's +0x10 parent id both name 0FC1F98C.


## Open questions / next probes
- [x] **Resolved (EVENTS-026..030).** The 0x30-byte timed entries at `DAT_02abeac4 + 0x40` are drained
      by `FUN_00455AC0`, entered from the frame task `Engine::StepDispatchEvents` via the thunk
      `0x0045C130`. Remaining sub-question: who *writes* an entry (the field writes at entry `+0x1C`,
      `+0x20`, `+0x24`, `+0x28` are still unread) -- probe `FUN_0044B090` and read its stores.
- [x] **Resolved (EVENTS-042/043/044).** There is no `+0x08` lane and no `+0x08` listener map on the
      dispatcher: `+0x08` and `+0x24` are 0x1C-byte `CRITICAL_SECTION` objects and the "count at `+0x0E`"
      is inside the section. The `array at +8 / u16 count at +0x0E / counter at +0x10` object is the
      **listener map** consumed by `FUN_00454710`, one of which hangs off each timed entry's `+0x24` and
      off each request node's `+4`. Subscribe writes that map, not the dispatcher.
- [ ] Still open: who fills the listener map (the writer of its `+0x0E` count) and whether a listener
      entry is the `{refcounted handle, flags}` pair the `FUN_00454710` loop tests
      (`(*[*piVar2] & signmask((*piVar2)[2]))`). Probe: break on `FUN_00454710` and dump `param_2`.
- [x] **Resolved (EVENTS-063).** Vtable `0x026C36B4` is `AssassinAccomplishmentEvent` (record
      `0x0296BD28`, id `25AC3F0A`, size `0x14`, factory `FUN_0143ACB0`); its read slot 2
      `FUN_01432AB0` takes u32 `+8`, u32 `+0xC` and an object at `+0x10` (tag `0x60B663FB`).
- [ ] `CriticalMessageClearMessageEventSeed` slot 13 returns the constant `0xF71162CB`, which is neither
      the id of the event it materialises (`0x745B0CA6`) nor in the registry. Same shape as
      `AssassinAccomplishmentEventSeed` slot 13 (a `FUN_00712390` singleton getter), so slot 13 is not one
      consistent role. Probe: disassemble the callers of the two slot-13 bodies.
- [ ] `FUN_019fbeb0` (AssassinAccomplishmentEventSeed slot 2) is not a deserialiser -- read it before
      deciding whether that class really follows the E5 trio in slot 2.
- [ ] Channel (`0x01E5CBD0`, singleton `DAT_02ac2694`) vs dispatcher (`DAT_02abeac4`): which one owns
      the listener list used by `FUN_00454640`, and are there several channels? Probe: break on
      `FUN_006687f0`, count invocations.
- [ ] Do the other `Engine::Step*` task entries in `FUN_00470B00` (`part_00005.c:12178`) also take a
      global singleton as `this` via a two-instruction thunk (the `0x0045C130` shape)? If so, this
      function is the authoritative frame order for the whole engine and should be published to
      ENGINE-FACTS. Probe: read the `mov edx, 0x...` values in 0x00470c99..0x004719f3.
- [ ] `vt.py`'s "boundary candidate" heuristic under-reports when the next table's slot 0 is a dtor that
      delegates instead of storing its own address (EVENTS-036/037). Probe: for every class in this
      bucket whose first candidate is >= 20 slots, dump 32 dwords raw and check the slot-15 getter.
