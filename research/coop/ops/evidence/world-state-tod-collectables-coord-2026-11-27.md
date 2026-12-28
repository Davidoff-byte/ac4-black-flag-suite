# World state for co-op: time of day, collectables, the remaining coordinator classes (2026-11-27)

STATIC ONLY. Nothing was built or run. Binaries: `AC4BFSP.exe` (IDA session `4b0f0b4a`, imagebase 0x400000) and
`AC4BFMP.exe` (session `a779cbe8`, read-only). Nothing was renamed or commented in either idb. Every hash below was
resolved with `ops/tools/known.py` / the AC4Tweaker dictionary `D:\AC4-RE\ac4tweaker\hashes\Hashes.hl` (820,037
names). Where a hash did not resolve, it says so.

Tags: **[V]** = read in the idb (address quoted). **[UNVERIFIED]** = inference, test it before you build on it.
**[UNPROVEN]** = a negative or completeness claim that does not have full METHOD/COVERED/NAMES.

---

## Q1 — time of day (I-344)

### Q1.1 MP: `S2C_NotifySetTimeOfDay`, from string to handler [V]

| step | address (MP) | what it is |
|---|---|---|
| string | `0x013963F8` `"S2C_NotifySetTimeOfDay"` | `find_regex` found exactly 1 hit |
| registration | `0x004C0D3E` in `sub_4C0463` | `mov edi, offset aS2cNotifysetti; push edi; call sub_11FC7E0; call sub_122D3A0; push edi; ...; push offset dword_1A1BE28; push esi; mov dword_1A1BE34, eax; call sub_C3348C`. Message descriptor = `dword_1A1BE28`, runtime type id = `dword_1A1BE34` |
| static init | `sub_1370A6F` | `dword_1A1BE2C = sub_4C1D1E; dword_1A1BE30 = 0; dword_1A1BE34 = -1; dword_1A1BE28 = &off_139A160; dword_1A1BE3C = sub_4CA591; dword_1A1BE38 = off_17E54AC[0]` |
| dispatcher | `sub_4CA591` → `sub_4C4D53` | `movzx ecx, byte [eax+19h]; movss xmm0, [eax+14h]; push ecx; movzx ecx, byte [eax+18h]; push ecx; push ecx; mov ecx, [ebp+arg_8]; add ecx, [ebp+arg_0]; movss [esp], xmm0; call [ebp+arg_4]`. This calls a member function taken from descriptor `+4/+8` = `dword_1A1BE2C/30` as `thiscall(obj, float time, u8 b18, u8 b19)` |
| **client handler** | `sub_4C1D1E` = descriptor `+4` | bytes `E8 A0 9D 64 00 C2 0C 00` = `call sub_B0BAC3` (GetWorld) then `retn 0Ch`. **The retail MP handler applies nothing**: it fetches the world, drops the result, and pops its three arguments |
| message object | vtable `off_139A16C`, ctor `sub_5D79D1` | `+0x14` float time, `+0x18` u8, `+0x19` u8. Serialise `sub_4DAE70`: `sub_C18841(this+20, 32, 1); sub_C18841(this+24, 16, 1)` (32 bits time, 16 bits for the two bytes) |
| sender (server) | `sub_5E44B4` | `v2 = sub_B0D9E2(world, sub_CBCE7E()); v9 = sub_CBCE84(v2); LOBYTE(v10) = *(v2+292)` (MP layout, ToD+0x124); then `sub_5E2D41(...)` builds the message and `sub_C31951(v5, &dword_1A1BE28, v6)` sends it |

Verdict: in MP the server sends `{float hours, u8 = ToD+0x124 (MP layout, meaning UNVERIFIED), u8 = 0}`, but the
shipped client handler is an empty stub. MP code that really writes the time:

* `sub_CBCE8D` (MP) = `mov eax,[ecx]; push ecx; movss [esp], xmm0; call dword ptr [eax+44h]; retn 4`, i.e. the ToD
  manager virtual SetCurrentTime (MP vtable slot 0x44). Callers: `sub_498A91` and `sub_6A91A4` (ActionTimeOfDay-style),
  plus the reflection setter `0x484DA8`.
* `sub_498A91` (MP) is the template the guest should copy: `v4 = *(float*)(... + 0xC); if (v4 >= 0.0 && v4 < 24.0)
  { sub_B0D9E2(world, ToD type); sub_CBCE8D(v4); sub_CC3F8B(1); }`.
* The MP reflection table at `0x019016A4` holds CurrentTime (`0x0DAD5E60`) getter `0x5CF1F8` and setter `0x484DA8`,
  and Paused (`0x411D4BAD`) getter `0xCC3CA9` and setter `0x484DBF` (`jmp sub_CC3F8B`).

### Q1.2 SP equivalent [V]

`TimeOfDayManager`: vtable `0x01E3F878` (ctor `0x409A00`: `mov dword ptr [esi], offset off_1E3F878`; dtor
`0x40D000`), class-info `0x02746710` (`+0x0C` name `0x01E3E970`, `+0x14` id `0xD1510422`, size `0x190`).

The SP reflection property table at `0x02746610` (0x20-byte records) has the same layout as the MP table:

| record | hash → name | SP getter | SP setter |
|---|---|---|---|
| `0x02746610` | `0x0DAD5E60` CurrentTime | `0x409AC0` | `0x40A820` |
| `0x02746630` | `0xC85128D4` CycleTime (stored field: `+0x10` = `0x05000000` >> 18 = **`+0x140`**; ctor writes `movss [esi+140h], xmm0` at `0x409A13`) | — | — |
| `0x02746650` / `0x02746670` | `0x75CF0F9A` TimeTransitions, `0x0678EFCD` ActiveTimeTransitions (type `0xAAA36030` TimeOfDayTransition) | — | — |
| `0x02746690` | `0x411D4BAD` Paused | `0x409B80` | `0x40A840` |
| `0x027466B0` | `0xA4057A53` CurrentTransitionType (type `0x27396E4A`) | `0x40A860` | — |

**Getter (where the time lives):**

```
0x54D4D0  mov eax, dword_2AC1630 ; test eax,eax ; jz → 0 ; mov eax, [eax+50h] ; retn      ; World*
0x71C160  ... *(this + 2288) = component matching "TimeOfDayManager"                     ; World+0x8F0 = TimeOfDayManager*
0x409AC0  mov eax, [ecx+0B4h] ; fld dword ptr [eax] ; retn                                ; CurrentTime
```

So **hours = `*(float*)*(uint32_t*)(ToD + 0xB4)`**, where `ToD = *(World + 0x8F0)` and
`World = *(*(dword_2AC1630) + 0x50)`. The cache at World+0x8F0 is filled by `sub_71C160`, which is called once from
`sub_71D340` (the World's component-cache builder). Two other readers of the same path are `sub_61F840` (`mov ecx,
[eax+8F0h]; test; call sub_434570`) and `sub_621500`. Correction: AC4-CAPABILITY-MATRIX B9 says "acquired via
`FUN_00a1c970`", but `0xA1C970` is `sub_A061D0(name)`, the name → type-id lookup (241 callers). It is not a
manager getter.

**Setter:** `TimeOfDayManager::SetCurrentTime` = vtable slot **+0x6C = `0x40D0C0`** (its only xref is the
vtable cell `0x1E3F8E4`). The reflection setter `0x40A820` reaches it through the vtable: `mov eax,[ecx]; movss
xmm0,[ebp+8]; mov edx,[eax+6Ch]; push ecx; movss [esp],xmm0; call edx; retn 4`.

```
0x40D0C0  void __thiscall SetCurrentTime(TimeOfDayManager* this, float hours)      ; retn 4
  0x40D0CF  call __CIfmod (hours, 24.0)  ; if < 0 → += 24.0
  0x40D0ED  mov ecx, [esi+0B4h] ; call sub_45ED50   ; sub_45ED50 = `*this = a2` (plain store into the clock)
  0x40D103.. recompute the nearest transition from +0x144 / +0x148
  0x40D16C  cmp eax, [esi+178h] ; jz → done ; else +0x178 = -1, +0x17C = 0
```

Note: in SP vtable slot 0x44 is **not** the setter. `0x409AD0` is a lifecycle hook (`sub_777DE0(1.0); ...;
sub_43B870(a2)`). The MP slot number must not be carried over to SP (rule 5).

* **Lock-taking:** no. `0x40D0C0` and `0x45ED50` contain no lock or interlocked instruction (read in full above).
  The only `_InterlockedExchange` nearby is in `0x40D190` (another slot, `+0xD4 = 1`), not on this path.
* **Thread:** [UNVERIFIED] which engine thread ticks the ToD manager. Rule for us: call it **only on the game thread**,
  from the same consumer that applies IC_COORD (`FightIntentDrain` → `CoordSyncApplyMsg`; coord_sync.h:22 "Every
  callback runs on the game thread only").
* **Paused:** do not touch it. Setter `0x40A840` → `sub_427200(clock, on)`, which does `++/--*(clock+8)`: a
  **counter**, not a flag. One unbalanced call leaks a pause or un-pauses a scripted freeze.
* **Writer completeness [UNPROVEN]:** `xref_query 0x45ED50` returns 1 caller (`0x40D0F8`). Not covered: inlined
  `movss [reg], xmm` stores into the clock object from the per-frame advance (not searched). So it is unproven
  that only one writer exists. This does not block adopting the host's time, because the setter is the engine's
  own route and the advance continues from the value it writes.

### Q1.3 Design — `[Coop] TimeOfDaySync` (default 0)

* Wire: a new `CoordField CF_TOD_HOURS = 19` on IC_COORD with key `kCoordKeyLocal` (the world is one shared object).
  The payload is the existing `(u8 field, float)`. No schema row is needed (it is not a GcL). Add a small
  `TodTick()` beside `CoordSyncTick()`.
* Host: every 1 s, and also on a change of more than 0.05 h, publish `hours` (read through 0x54D4D0 → +0x8F0 →
  +0xB4 → float, with Readable() on every hop).
* Guest: apply when `|guest - host|` is more than 0.02 h, taking wrap-around into account (`d = fmod(h-g+36,24)-12`).
  Apply = `((void(__thiscall*)(void*,float))(*(uint32_t**)tod)[0x6C/4])(tod, h)`. Gate it on
  `*(uint32_t*)tod == 0x01E3F878` and on `0 <= h < 24`, as MP `sub_498A91` does.
* Thread: game thread only (the IC_COORD consumer).
* Persistence: [UNVERIFIED] the time is part of the save (`m_bTimeOfDayCached` in `logs\dwarf\stream_save_types.txt`
  hints at it). Adopting the host's time then changes the time in the guest's next save, which is harmless (it is
  not progression).
* Oracle: `[ToD] apply host=%.3f before=%.3f after=%.3f ok=%d`. PASS: 10 consecutive guest lines with
  `|after-host| < 0.01` and, 5 s later, `|guest-host| < 0.05` on the `[ToD] report` line. Negative control: flag
  on with the host paused (no IC_COORD sent), or host publishing disabled. The guest must log 0 applies and its
  drift must grow beyond 0.05 h within 60 s of in-game time skew. Second control: force-wait (sleep at a
  campfire/scripted ToD change) on the host. The guest must jump within 1 s.

---

## Q2 — collectables (I-324 / I-343 / R-501)

### Q2.1 Class layout [V]

`GcLCollectable`: vtable `0x02716B00`, class-info `0x02A70340` (`+0x10` base `0x7FE3107E` GcLAbstract, `+0x14` id
`0x462FE9AD`, size `0x7C`). The deserialiser `0x1A24150` reads `this+24..this+30` (dwords) in this order:

| off | hash → name | type |
|---|---|---|
| `+0x60` | `0x239C8187` CollectableInventoryItem | handle → `0xC69075AB` InventoryItemSettings |
| `+0x64` | `0xC77431C3` MapIconData | handle → `0xE9BC901C` MapIconSettingsData |
| `+0x68` | `0x1CA7A2CB` MapItem | handle → InventoryItemSettings |
| `+0x6C` | `0x21AC184E` UnlockedByMission | handle → `0x5FDACBA0` Mission |
| `+0x70` | `0xB89D0A3A` ConcreteLogic | owned ptr → `0x7D4D4DCD` GcLConcreteCollectable subclass |
| `+0x74` | `0x048CB868` NormalVisionDiscoveryDistance | float |
| `+0x78` | `0x724960A7` EagleVisionDiscoveryDistance | float |

The dtor `0x1A2CFB0` releases `+0x60..+0x6C` as ref-counted handles (`_InterlockedDecrement(v+4)`) and destroys
`+0x70`. All behaviour is forwarded to `+0x70`: `0x1A1CA40` → `ConcreteLogic->vt[0x1C]`, `0x1A2CF50` → `vt[0x34]`,
`0x1A2CF80` → `vt[0x38]`, `0x1A1C9B0` → `vt[0x44](a2)`, `0x1A1CA00` = `sub_648E50(this) && ConcreteLogic &&
ConcreteLogic->vt[0x3C]()`.

The concrete subclasses all have base `0x7D4D4DCD` GcLConcreteCollectable (class-info `0x0289A648`, base
`0x63CDD027` **Statechart**). Their reflected fields (offset = record `+0x10` >> 18) are authored configuration
only:

* Chest `0x0272BF68` (0x370): ChestEntity@0xC0, **Locked@0x360**, ChestKey@0xC4, GcLSrvInteract@0xE0, …
* Spawned `0x026F7290` (0x140): CollectableSpecification@0x88, CollectableEntity@0xE8, CollectionRadius@0xEC,
  CollectedFX@0xF4, SFX_Play_OnCollection@0x128.
* Page `0x026FA2B8`, Domino `0x026F0AF0`, NavalSupplyDrop `0x026F76E0`, SpawnedInteractable `0x027135E8`.

InventoryItemSettings (class-info `0x02A5CDE4`, size 0x40) holds shared item data: Locked@0x38, Sellable,
StoreInInventory@0x3C, InitialLocked@0x3D, …. It has **no per-instance "collected" field**.

### Q2.2 The "collected" state is a statechart state, not a field [V for the mechanism, UNVERIFIED for which trigger is which]

The `IGcLCollectable` interface is registered in `sub_19CD3A0` (5 ids through `sub_9F17B0(hash)`):

| global | hash | name |
|---|---|---|
| `dword_4E2725C` | `0x85F92C07` | unresolved by the dictionary. **Trigger** (fired via `sub_A014A0` in 12 places, e.g. `sub_17CC7A0`: `sub_A014A0(*(this+3), dword_4E2725C, 0); return 2;`) |
| `dword_4E27260` | `0x5CD2744E` | unresolved. Trigger (`sub_1A0EEA0`) |
| `dword_4E27264` | `0xC616E960` | unresolved. Trigger (7 refs, e.g. `sub_180D4E0`) |
| `dword_4E27268` | `0x8DD79939` | **HasBeenCollected** (PS3 `MethodId_HasBeenCollected_0x8DD79939`). Queried by `sub_19DC7D0` |
| `dword_4E2726C` | `0x96C2E916` | **GetCollectableInventoryItem** (PS3 `..._0x96C2E916`). Queried by `sub_19DC860` |

The PS3 symbol names (`D:\AC4-RE\symbols\ps3_pubnames.txt`) list the IGcLCollectable reactions as
**Collected / ItemCollected / Lost** (`Reaction_On_IGcLCollectable_Collected_Action`, `…_ItemCollected_…`,
`…_Lost_Action`, and `IGcLCollectable::Triggers::ItemCollected`). So the three unresolved ids are those three
triggers, **in an order that is not yet verified**. crc32 of the plain names does not match (Collected
`0x42112A34`, ItemCollected `0xB3A2EC6A`, Lost `0xE0772B94`). The ids are not plain crc32 of these names.

The statechart trigger routine is `sub_A014A0` = `int __thiscall(void* owner, u16 triggerIndex, int arg)`, `retn 8`.
It does `mov ecx, [ecx+20h]` (the owner's statechart runtime) and calls `sub_A00FD0`. It has 6,751 callers. The
query routine `sub_19DC7D0(&handle, out)` runs method `dword_4E27268` through `sub_A00CB0`/`sub_9F6260` and returns
3 when it is not handled.

`GcLCollectable`'s own statechart (`sub_1A23AE0`) reacts to those triggers. PS3:
`Started_CompletionHandler_CollectionHandler_CollectionComplete::Reaction_On_IGcLCollectable_Collected_Action`,
`…ItemAndCollectionComplete::Reaction_On_InventoryItemSettingsUpdateEvent_Action`. Progression side effects named
on PS3: `PlayerProgressionManager::IncrementQuestItemCollectedAmount` (SP class `0x026AF650`, size 0x5A0) and
`InventoryContainer::AddItem`. **[UNVERIFIED]** that the Collected action in SP calls these (the SP action bodies
were not decompiled).

Persistence: SP `PersistenceObject` (class-info `0x027F6C78`) has fields `Object`, `PropertyPath`,
`InitialValueAcquired`, `Values`, `InitialValues`/`DynamicPropertiesSet`, i.e. a generic per-object
property-value snapshot. **[UNVERIFIED]** that collectables persist through it, as opposed to the inventory count
or progression. Both stores are per-save on the guest.

### Q2.3 Identity

* For data-placed collectables (chests, pages, dominoes), use the owning entity's 64-bit id through
  `CoordSyncObjectId` (GetObjectID `0x9F0B50`, already used by BoardIdentity). **[UNVERIFIED]** that these ids are
  data-defined, i.e. high dword outside `0xF0000000..0xF7FFFFFF`. This needs one probe that logs the id of every
  live `GcLCollectable` on both machines (8 live per the census) and compares them.
* For `GcLCollectableSpawned` / `SpawnedInteractable` (CollectableEntity spawned at runtime): the spawned entity's
  id is expected to be minted, so fall back to the *owner* GcL's entity id (the coordinator's entity, data-placed),
  never the spawned child. [UNVERIFIED]

### Q2.4 Stance and design — `[Coop] CollectableSync` (default 0)

The engine path that marks a collectable collected is the trigger fire on the concrete statechart. On the guest,
that path **runs the guest's own Collected reaction**: it credits the guest's inventory and progression, and both
persist in the guest's save. Raw writes are worse, because there is no "collected" field to write.

Stances:

| option | effect on guest save | verdict |
|---|---|---|
| A. Mirror through the engine trigger (`sub_A014A0(concrete, idx, 0)`) | guest gets the item and the progress (the same as having picked it up) | only as an explicit owner choice: "shared loot" |
| B. Visual-only: hide the guest's instance (unspawn the CollectableEntity / disable the map icon) | none persisted [UNVERIFIED: depends on whether entity visibility is a PersistenceObject property] | **recommended default** |
| C. Do nothing; each player collects their own | none | the zero-risk baseline (flag 0) |

Recommended: ship **C as default**, build **B** behind `CollectableSync=1`, and gate **A** on `CollectableSync=2`.

* Wire: IC_COORD row `CoordRowCollectable` (vt `0x02716B00`). Field `CF_COLL_DONE = 20`, value 1.0 = host's
  `HasBeenCollected` returned true.
* Host extract: `sub_19DC7D0(&handle_of_gcl, &out)`. **[UNVERIFIED]** the exact argument shape: `a1` is a
  pointer to a handle (`if (!*a1) return 3`), and `a3` is passed through to the method. Decompile the
  `Started::Method_HasBeenCollected` body before calling it. Fallback (read-only): poll the guest-side discovery
  state. Do not invent a field.
* Apply (A): carry the **hash** of the trigger, not `dword_4E2725C`'s value. The index comes from `sub_9F17B0` at
  lazy static-init time (`if (!dword_4E27270) {...}`), so its value is not guaranteed to be equal across processes.
  Resolve it on the guest by reading `dword_4E2725C` after `sub_19CD3A0` has run (non-zero `dword_4E27270`).
* Oracle: `[Coll] host key=%016llx done=1` / guest `[Coll] apply key=%016llx mode=B ok=%d`. PASS: the host picks
  up chest X, and within 1 s the guest logs apply ok=1 for the same key, and the guest's instance no longer
  renders/interacts (numbered in-game check). Negative control: the guest picks up chest Y alone. The host must
  log nothing for Y in mode B (guest→host is not a path). Save control: compare the guest save's collectible count
  before and after a mode-B session. It must be unchanged.

---

## Q3 — remaining coordinator classes (I-325)

Live counts are from `classes-vs-instances-2026-11-21.md:7`. Each class's reflected fields were read from its
class-info property table, resolved through the dictionary (every hash listed resolved), with offset = record
`+0x10` >> 18. **All of them are authored configuration.** The runtime state of every one of these classes is
its **statechart** (base `0x7FE3107E` GcLAbstract, which drives a statechart through `owner+0x20` → `sub_A014A0`).
No class has a reflected "state" field to mirror. "Minimal state" is therefore "which trigger fired", not a field
value. **[UNVERIFIED]** where the active-state index is stored in the runtime at `owner+0x20`.

| class (vt, size, live) | reflected config (offset) | verdict | identity | apply path |
|---|---|---|---|---|
| `GcLShipNavigation` (`0x02700988`, 0x1A0, 35) — "Nav" | SpawningSpecificationList@0x60 (getter `0x18D02B0` / setter `0x18D0280`), CompositionList@0x68 (setter `0x18D9330`) | **LOCAL-ONLY on host / SUPPRESS on guest**: fleet spawn+patrol composition; the guest sees host ships through ShipMirror (IC_SHIP), so no row. [UNVERIFIED] that guest-side instances do not spawn duplicate fleets; this is the R-501 class of bug | n/a | none needed |
| `GcLDockingLocation` (`0x02728CB0`, 0xD4, 8) | ResetTimer@0x9C, RequiredProximityToLand@0xA0, RequiredMinimumSailState@0xA4, PeriodicChecking@0xA8, DockingCondition@0xAC, DockingAction@0xB0, ExtraConditions@0xB4, DockingZoneFXEntity@0xBC, DockingZoneFX@0xC0, DockingStarted@0xC4 (output), ForceExitShipWheel@0xD0, CheckSpawnedAtDock@0xD1, IsDisabledWhenPlayerInOddZone@0xD2, …NearIncapacitatedShip@0xD3 | **SYNC-NEEDED** (one shared Jackdaw, key-0 model: docking must happen once, driven by the host's helm holder) | entity `GetObjectID` (data-placed docks) [UNVERIFIED data-defined] | trigger relay (below); the helm holder already decides who steers ([Coop] HelmSync) |
| `GcLHarpooning` (`0x026DE470`, 0x7E8, 7) | TargetContainer@0x60, ContainerUpdateType@0x64, SharkBaseSpawnSpec@0x68, Normal/RopedHarpoonSpawningSpecs@0x6C/0x74, TargetRowBoatSpawnSpecs@0x7C, SharkEntity@0x84, Intro/Outro*ScriptInstance@0x90..0x4D0, GameEndWaitingTime*@0x5E0..0x5E8, BeginActivityCondition@0x5EC, BoatHP@0x698, HarpoonRopeLength@0x6C4, ActionOnWon@0x6D0, InventoryItemAction@0x6D8 | **LOCAL-ONLY** (single-player activity with its own scripts and reward `InventoryItemAction`; the reward is per-save) | — | — |
| `GcLInteract` (`0x026C08E0`, 0x310, 6) | PlayerInteractedOutput@0x60, EntitySelector@0x6C, EagleVision@0x94, Invincible@0x2F8, KeepInvincible@0x2F9, MakeTargetable@0x2FA, IsShop@0x2FB, ScriptingType@0x9C, ScriptEntity@0xA0, SceneComponent@0xA4, CompletedOutput@0xA8, NotReadyOutput@0xAC, DominoComponent@0xB0, MapIconSettingsData@0xBC, HideMapMarkerOnInteract@0x2FE, MusicState@0x2E0, GcLSrvInteract@0xD0 | **SYNC-NEEDED for non-shop** (mission/story interaction: completion on host must complete on guest), **LOCAL-ONLY for IsShop=1** | entity `GetObjectID` | trigger relay; guest must NOT complete it locally (suppress = UNKNOWN mechanism) |
| `GcLMiniFight` (`0x026E1040`, 0x410, 3) | GameMode@0x80, CrewFights@0xC0, DefenderSpawnSpec@0xC8, AllySpawnSpec@0xCC, CrewStartPoints@0xD4, OneHitKill@0x3A0, DeactivateCrewFights@0x3A1, ActivateKillManager@0x3A7, MiniFightCreationPosition@0x70, … | **SYNC-NEEDED** (host spawns defenders/allies; guest copies would double the crew — same class of problem as boarding) | parent GcLBoardingBattle id or entity id | trigger relay + spawn funnel (Phase 3), not a field write |
| `GcLEntice` (`0x026B5A18`, 0x138, 2) | EnticerSpawnSpecification@0x60, UnspawnMode@0xC0, TargetReferenceSpecification@0xC4, Far/Close/VeryCloseDistance@0xC8..0xD0, Entice*CustomActionPack@0xD4..0xE0, EnableRuntimeTargetSelection@0x128, NavigationSpeedCondition@0xF0 | **SYNC-NEEDED** (host-spawned enticer NPC) | entity id | spawn funnel; no direct setter |
| `GcLMCPlayerGoto` (`0x0269BE60`, 0x190, 1) | GotoZone@0x70, ZoneEntitiesRef@0xF8, AnonymousRequired@0x179, VehicleRequired@0x17A, BehaviorState@0x110, BehaviorStateCheckType@0x114, BehaviorStateMinimumDuration@0x118, MusicState@0x120, ActionStart@0xA3 (getter `0x28D3008` / setter `0x28D3028`), messages @0x168/0x170 | **LOCAL-ONLY** for evaluation ("main character goes to zone" is a per-player condition); its *completion* should follow the host via mission sync, not this row | — | — |
| `GcLMilitaryTrap` (`0x026D3F98`, 0xC8, 1) | ConcreteLogic@0x60 (setter `0x15472C0`) → `GcLConcreteMilitaryTrap` (`0x026CE370`, 0x60, base Statechart, **no reflected fields**) | **UNKNOWN** (a trap triggered once in the world should be host-authoritative, but no state field and no setter were found) | entity id | none found [UNPROVEN: METHOD = class-info property table only; COVERED = reflected fields; NAMES = all resolved; the statechart actions were not decompiled] |

### Q3 design — one generic lane instead of N field rows: `[Coop] CoordTriggerRelay` (default 0)

Because the state is a statechart, the minimal mirrored state is "trigger T fired on object K".

* Host: detour `sub_A014A0` (thiscall, `retn 8`, 6,751 callers, so it is **hot**) with a cheap filter: `owner`'s
  vtable ∈ {DockingLocation, Interact, MiniFight, Entice, MilitaryTrap, Collectable concretes} and an allow-list
  of trigger hashes. Publish `(key = owner entity id, field = CF_TRIGGER = 21, value = trigger hash as u32 bits)`.
  This needs an 8-byte payload. The current IC_COORD payload is `(u8, float)`, so **a new intent type is
  needed** (`IC_COORD_TRIG`, payload `u64 key, u32 hash, u16 seq`).
* Guest: resolve the hash to an index **in the guest process** (the indices are lazily minted by `sub_9F17B0`),
  find the object by identity, and call `sub_A014A0(owner, idx, 0)` on the game thread.
* Suppress the guest's own firing of the same allow-listed triggers on SYNC-NEEDED classes (host authority).
  [UNVERIFIED] that suppression does not deadlock a statechart waiting on it.
* Oracle: `[CTrig] host fire vt=%08x key=%016llx hash=%08x` ↔ `[CTrig] guest apply … idx=%u ok=%d`. PASS = a 1:1
  pairing within 1 s over a docking and an Interact completion (numbered check). Negative control: flag 0 → 0
  `[CTrig]` lines on both sides. With the vtable filter emptied → 0 publishes, which proves the filter is what
  selects.

---

## Implementation plan (no `src/` edits made)

| item | flag | lane / row | wire | thread | first build step |
|---|---|---|---|---|---|
| ToD | `[Coop] TimeOfDaySync=0` | IC_COORD field `CF_TOD_HOURS=19`, key 0 | (u8 field, float hours) | game thread (IC_COORD consumer) | add `CoordSyncTodRead/Apply` glue in phase1.cpp with a `decomp/units.json` receipt for `0x40D0C0` and `0x54D4D0` |
| Collectables | `[Coop] CollectableSync=0` (1 = visual, 2 = engine trigger) | `CoordRowCollectable` vt `0x02716B00`, `CF_COLL_DONE=20` | (u8, float 1.0) | game thread | first a **read-only probe**: log `GetObjectID` and `sub_19DC7D0` result for the 8 live instances on both machines |
| Coordinator triggers | `[Coop] CoordTriggerRelay=0` | new `IC_COORD_TRIG` | u64 key, u32 hash, u16 seq | game thread | read-only host hook logging (vt, hash) counts for 60 s to size the allow-list |
| Docking / Interact / MiniFight / Entice / MilitaryTrap | `CoordRow<Name>` (identity only) | identity rows feeding the trigger relay | — | — | — |
| ShipNavigation / Harpooning / MCPlayerGoto | none | LOCAL-ONLY | — | — | — |

## UNVERIFIED / UNPROVEN list

1. MP `S2C_NotifySetTimeOfDay` byte 1 (`ToD+0x124`, MP layout) meaning; byte 2 always 0 in `sub_5E44B4`.
2. Which engine thread ticks SP `TimeOfDayManager`; calling `0x40D0C0` from the IC_COORD consumer is assumed safe
   only because that consumer already calls other engine setters on the game thread.
3. The clock at `*(ToD+0xB4)` having one writer (`sub_45ED50`), [UNPROVEN]: inlined stores were not swept.
4. ToD persisted in the save (DWARF `m_bTimeOfDayCached` hint only).
5. The mapping of the three IGcLCollectable trigger ids `0x85F92C07 / 0x5CD2744E / 0xC616E960` to
   Collected / ItemCollected / Lost. The dictionary did not resolve them, and crc32 of the plain names does not match.
6. The argument shape of `sub_19DC7D0` (HasBeenCollected query) and the SP body of `Started::Method_HasBeenCollected`.
7. Whether collected state is persisted through `PersistenceObject`, the inventory count, or
   `PlayerProgressionManager`. All three are per-save.
8. Collectable entity ids being data-defined (outside `0xF0000000..0xF7FFFFFF`) and equal on both machines.
9. Where the active state of a GcL statechart lives (`owner+0x20` runtime layout).
10. That trigger indices from `sub_9F17B0` differ between processes. Treated as possible, so the design uses hashes.
11. GcLMilitaryTrap: no state field and no setter found, [UNPROVEN] (METHOD: class-info tables; COVERED:
    reflected fields of `GcLMilitaryTrap` and `GcLConcreteMilitaryTrap`; NAMES: all resolved; NOT COVERED:
    statechart action bodies).
12. Not checked in MP for Q2/Q3: the MP strings `CollectibleComponent`, `PersistenceManager` and `PersistentInfo`
    exist (`find_regex` in session `a779cbe8`) but were not followed. Rule 4: every Q2/Q3 absence claim above
    covers **SP only**.
