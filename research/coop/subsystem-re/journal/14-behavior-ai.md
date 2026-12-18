# 14 -- Behavior/AI

> Owner agent: `.opencode/agents/ac4bf-behavior-ai.md`
> Registry: `bf-coop/logs/ai/vt_class_map.txt` -- 15 distinct class names, 15 resolved vtables, 0 unresolved (`name=?`)
> **STATUS: done 2026-10-27** (15 of 15 classes done; claims BEHAVIOR_AI-001..056)


## What this subsystem actually does
> Written after all 15 classes. Every sentence is anchored in the claim table below.

The bucket holds two unrelated families that the registry groups by name only.

**(a) `MapIconBehavior*` -- a polymorphic "what does this map icon do" object, 26-95 slots.**
`MapIconBehavior` (`0x027163D8`) is a stand-alone root class of 26 slots whose only member is the
4-byte field at `+0x04`. Twelve of its 26 slots are literal no-op stubs, and every concrete subclass
overrides the same four: **2 = deserialize, 3 = clone, 5 = get class descriptor, 7 = reflection
teardown** (only `WorldGate` adds two more, slots 26 and 28). Slot 5 is the identity virtual: everywhere
in the family it is a 7-byte `mov eax,[global]; ret` that returns the class-descriptor pointer, and
slot 3's clone feeds that same global to the allocation factory `FUN_00a38120`. The descriptor is
`{ [+0x18] = object size, [+0x30] = constructor fn ptr }`, so the family's real "type" is the descriptor
global, not the C++ vtable; the base class's descriptor has `[+0x30] == 0`, i.e. the base itself is never
factory-instantiated. Instance sizes measured this way agree exactly with the fields read out of each
ctor (base/`Stackable`/`InactiveIfFogged` 8 bytes, `WorldGate` 16, `HarborMaster` 32,
`ResetBehaviorClip` 0x78), which is independent confirmation of the field maps.
All of these descriptors are registered at startup by `FUN_01a66ea0` (a single function that walks a
4172-entry descriptor array plus a 510-entry table and registers each entry with `FUN_00a3f4c0` /
`FUN_00a3f420`) -- that registry is why none of the 15 ctors in this bucket has a direct caller.
`MapIconBehaviorGuard`, `FastTravel`, `Stackable` and `InactiveIfFogged` have ctors that are only
base ctor + vptr, i.e. **no fields at all**: they are pure marker types. `HarborMaster` is the only
data-carrying icon behaviour (two u32s, a refcounted handle with tag `0xE9BC901C`, and an array of
8-byte elements), and `WorldGate` carries two u32s. `MapIconBehaviorFastTravel`'s slab runs to 95
slots -- there is no registered vptr head between `0x026F6E18` and `0x026F6F94`, so those trailing 69
pointers are inside its own table.
Slot 7 is not class-specific: `0x00408BA0` -> `0x005B1390` -> `0x009F2EB0`, which just releases the
reflection member table at `[this+4]`.

**(b) `CSrv*` -- replicated "service" payload objects.** `CSrvBehaviorInteraction` (`0x02719CD8`) and
`CSrvAnimalBehaviorInteraction` (`0x026C3818`) both derive from `CSrvAbstract` (vtable `0x01E56900`,
ctor `FUN_005ef750`). Their ctor calls a per-class init that (i) stamps a **class GUID** at `[this+0x0C]`,
(ii) declares four payload buffers of `(elementCount, elementSize)` `(0,4) (0,4) (3,8) (4,1)` by calling
`FUN_00a09ab0` and writing the id into `u16[+0x16]`, `u16[+0x36]`, `u16[+0x1E]`/`u32[+0x48]`,
`u16[+0x46]`, and (iii) sets flag bits in the byte at `[this+0x5C]`. The virtuals then follow a fixed
pattern: slot 2 = deserialize, slot 3 = clone through the descriptor factory, slot 9/11 =
serialize/apply, slot 15 = test one bit of the property bitset at `[this+0x40]`.

**(c) State/behaviour machinery.** `ActivityBehaviorTransition`, `GuidedBehaviorClip` and
`ResetBehaviorClip` are serializable actions; `ResetBehaviorClip`'s ctor proves it is the only one whose
base is visible in the registry: it calls the `Clip` ctor (`FUN_007497d0`, vtable `0x01E690F0`,
id 0D12BB59) and the `Clip` vtable is 35 slots -- the 40 slots `vt.py` reports include the start of the
next table at `0x01E6917C`. **Behaviour decisions land on the entity's action component**, in two
independently verified places with the same shape: `[entity+0xE8] -> [+0x24] -> virtual +0x48
(slot 18) called with an id`, then a boolean query on the returned action object.
`ActivityBehaviorTransition` (slot 15) uses id `0x2B` and drops itself back to state 2;
`ResetBehaviorClip` (slot 16) uses id `0x4F`, and only while its `Clip` state field
`(u32[+0x18] >> 10) & 7 == 2`, then ends the clip with `FUN_007348a0(4)` = `Clip::SetState(4)`.
`CameraPolarBehavior` (3 vptrs, deserialize/clone/release of sub-objects) and
`MainBehaviorTargetTracker` (pure field container) are the same serializable-object shape.

## Scope
Role per `bf-coop/CODE-MAP.md`: CSrv*BehaviorInteraction, MapIconBehavior*

### Seed questions
1. What is the CSrv BehaviourInteraction service model (client/server split, message flow)?
2. How do behaviors bind to interactions and map icons?
3. Where do behavior decisions land (which action/statechart calls)?

Answers (each anchored in the claim table):
1. **CSrv = a replicated payload object, not a client/server service pair.** `CSrvBehaviorInteraction` /
   `CSrvAnimalBehaviorInteraction` : `CSrvAbstract`; a per-class GUID at `+0x0C`, four declared payload
   buffers whose ids/sizes live in `u16`/`u32` fields, and a fixed virtual layout
   (deserialize / clone / serialize / apply / property-bit test). They are created by the reflection
   descriptor factory, never by a direct `new`, and their clone re-creates through the descriptor.
   No message/queue/transport object was found in any of the 15 classes -- the "message flow" is
   stream -> slot 2 -> fields, and fields -> slot 9/11 -> payload. (BEHAVIOR_AI-001..007, 042..044)
2. **Binding is by descriptor identity, not by back-pointer.** An icon behaviour object is a member of
   the icon (it carries no pointer back to the icon, only `+0x04`); its type is the class-descriptor
   global returned by vtable slot 5, and that descriptor is what clones it and what the startup type
   registry (`FUN_01a66ea0`) registers. Concrete types differ only by descriptor unless they carry data
   (`HarborMaster`, `WorldGate`). (BEHAVIOR_AI-040, 043, 044, 046..051)
3. **Decisions land on the entity's action component.** `[entity+0xE8] -> [+0x24] -> virtual +0x48
   (slot 18) called with an action id` (`0x2B` from `ActivityBehaviorTransition`, `0x4F` from
   `ResetBehaviorClip`), followed by a boolean/parameter call on the returned action object; the
   behaviour then writes its own state (`[this+0x08]=2` resp. `Clip::SetState(4)` via
   `FUN_007348a0(4)`). (BEHAVIOR_AI-023, 038, 053, 054)

## Class inventory (15 classes)
Full list: `../data/behavior-ai.classes.txt` | Vtables: `../data/behavior-ai.vtables.tsv`

`slots` here is the **slab length** measured as *this vptr constant -> next vptr constant actually stored
by code* (see "Vtable length method" below), corrected by hand where the slab runs into non-code data.
`read` = slots whose body I opened (the eight generic stubs are counted once, in the "generic slots" row).

| class | vtable | class id | slots | read | status |
|---|---|--:|--:|--:|---|
| `ActivityBehaviorTransition` | `0x0272BED8` | 32375AD9 | 24 | 6 | done |
| `CRLNavalCrewBehaviorReactionParams` | `0x026A2818` | C5676985 | 19 (18 code + 1 null) | 8 | done |
| `CSrvAnimalBehaviorInteraction` | `0x026C3818` | 620D4153 | 16 | 6 | done |
| `CSrvBehaviorInteraction` | `0x02719CD8` | D9BE9799 | 16 | 6 | done |
| `CameraPolarBehavior` | `0x01E45748` | EF8925D5 | 8 (slab 14, 8..13 are data) | 6 | done |
| `GuidedBehaviorClip` | `0x026CB900` | 10EA5CD1 | 37 (slab is 55; see note) | 8 | done |
| `MainBehaviorTargetTracker` | `0x01E65780` | 07894C47 | 36 (slab is 107; see note) | 3 | done |
| `MapIconBehavior` | `0x027163D8` | 3D4E7D51 | 26 | 6 | done |
| `MapIconBehaviorFastTravel` | `0x026F6E18` | 3832FADF | 95 (slab; 26 base + 69 extra, see notes) | 5 | done |
| `MapIconBehaviorGuard` | `0x0269E9D0` | E2194A86 | 26 (slab 34, 26..33 are string data) | 6 | done |
| `MapIconBehaviorHarborMaster` | `0x02710AA8` | 78F7DF49 | 26 | 6 | done |
| `MapIconBehaviorInactiveIfFogged` | `0x026A59A0` | 00914A17 | 26 | 5 | done |
| `MapIconBehaviorStackable` | `0x026972F0` | 0A7A7FF9 | 26 | 5 | done |
| `MapIconBehaviorWorldGate` | `0x0271BF80` | 5673763D | 30 | 5 | done |
| `ResetBehaviorClip` | `0x026F02D0` | 27CAB3D3 | 35 (+1 zero dword) | 9 | done |

### Vtable length method (why the registry numbers disagree)
`vt.py --class` walks until the next **registered** head, and `vt_slots.tsv`'s `slots_upper` walks until
any non-code dword. Both over-read, because unrelated vtables are packed back-to-back and most of them
are *not* in `vt_class_map.txt`. I built the authoritative head set instead:

`../data/behavior-ai.vptr_heads.tsv` -- every address that some decompiled function stores as a **vptr**
(`*obj = &PTR_FUN_xxxxxxxx`), extracted from all 271 `part_*.c` files (10,759 distinct constants).
That set is exactly "the compiler believes a vtable starts here". Slab = `head -> next head`.

`../data/behavior-ai.descriptors.tsv` -- the map-icon behaviour class-descriptor table measured for this
bucket: slot 5 global -> descriptor -> `[+0x18]` object size / `[+0x30]` ctor (BEHAVIOR_AI-043, 044).
Examples of the difference for this bucket: `MapIconBehavior` 26 not 66, `CSrvBehaviorInteraction` 16 not
49, `MapIconBehaviorWorldGate` 30 not 146, `MainBehaviorTargetTracker` 36 not 107.
Where a slab runs past the end of a table into floats/UTF-16/pointers I say so explicitly and reduce it
(`CameraPolarBehavior`: slot 8 = `0xC0800000` = -4.0f; `MapIconBehaviorGuard`: slots 26.. = UTF-16
`%u:%02u:%02u` style string; `CRLNavalCrewBehaviorReactionParams`: slot 19 = 0).

## Findings -- claim table
Every row needs an anchor. Grades: `VERIFIED-DECOMP` / `VERIFIED-PROBE` / `UNVERIFIED`.

| id | claim | evidence | grade |
|----|-------|----------|-------|
| BEHAVIOR_AI-001 | `CSrvBehaviorInteraction` derives from `CSrvAbstract` (vtable `0x01E56900`): its ctor `FUN_01abd5e0` calls `FUN_005ef750`, which installs `0x01E56900`, before installing `0x02719CD8` | `FUN_01abd5e0` (part_00235.c:14109-14117); `FUN_005ef750` (part_00022.c:7049-7057); registry name CSrvAbstract = `0x01E56900` | VERIFIED-DECOMP |
| BEHAVIOR_AI-002 | `CSrvBehaviorInteraction`'s init stamps a per-class GUID at `[this+0x0C]` (`DAT_04e371e0`) and declares four payload buffers by calling `FUN_00a09ab0` with `(0,4) (0,4) (3,8) (4,1)` while writing the same ids into `u16[+0x16]`, `u16[+0x36]`, `u16[+0x1E]`+`u32[+0x48]`, `u16[+0x46]` | `FUN_01aa6fb0` (part_00234.c:26837-26855) | VERIFIED-DECOMP |
| BEHAVIOR_AI-003 | The `CSrv` payload buffer is the pair (pointer `[+0x40]`, `u16` byte count `[+0x46]`): `FUN_00a016c0` memsets `*(u32*)(this+0x40)` for `u16[this+0x46]` bytes and the init writes `u16[+0x46]=4` in the same routine that sizes the buffer | `FUN_00a016c0` (part_00065.c:12309-12340); `FUN_01aa6fb0` writes `u16[+0x46]=4` | VERIFIED-DECOMP |
| BEHAVIOR_AI-004 | `CSrvBehaviorInteraction` slot 2 is the payload **deserialize** hook and slot 3 the **clone** hook: slot 3 allocates through `FUN_00a38120(PTR_PTR_02a74fe8, arg)`, copies the `CSrvAbstract` part with `FUN_00608d80`, then copies bits 0x01,0x02,0x04,0x08,0x10 of `[this+0x5C]` into the new object | `FUN_01a79880` (part_00232.c:18319-18338); `FUN_01a65030` (part_00232.c:7281-7286) calls `FUN_0130e160` for slot 2 | VERIFIED-DECOMP |
| BEHAVIOR_AI-005 | `CSrvBehaviorInteraction` slot 15 tests one bit of the 32-bit-words bitset at `[this+0x40]`; the bit index is the `u16` global `*(PTR_DAT_02a74df0+0x42)` and the test only runs if `u16[this+0x0A] != 0` | `FUN_01a90460` (part_00234.c:6338-6350) | VERIFIED-DECOMP |
| BEHAVIOR_AI-006 | `CSrvAnimalBehaviorInteraction` is the same shape as CSrvBehaviorInteraction but a distinct type: own GUID `DAT_04df8394`, own descriptor `PTR_PTR_029660a4`, and its clone copies only bits 0 and 1 of `[+0x5C]` | `FUN_01459140` (part_00165.c:17078-17086); `FUN_0144fd70` (part_00165.c:10484-10501); `FUN_0142af80` (part_00163.c:10646-10659) | VERIFIED-DECOMP |
| BEHAVIOR_AI-007 | Neither `CSrv` ctor has a direct caller in the corpus, so both are instantiated indirectly; the only construction path visible in code is the descriptor factory `FUN_00a38120` (allocates from `[desc+0x18]` with size `[desc+0x58]` and calls the function pointer at `[desc+0x30]` when the caller passes 0) | `gamedb.py callers FUN_01abd5e0` -> 0; `gamedb.py callers FUN_01459140` -> 0; `FUN_00a38120` (part_00067.c:14768-14781) | VERIFIED-DECOMP |
| BEHAVIOR_AI-008 | Slot 1 of these objects (`0x009F0AB0`) is a reflection hook: it stores its `ECX` into `[arg+0x30]`, calls `FUN_00a51360` with the literal string `ManagedObject`, `0` and hash `0xbb96607d`, and clears bit 3 of `[arg+0x65]` | `FUN_009f0ab0` (part_00064.c:16320-16332) | VERIFIED-DECOMP |
| BEHAVIOR_AI-009 | `MapIconBehavior` is a stand-alone root: its ctor `FUN_01a1d760` calls no base ctor, sets `[this+4]=0` and installs vptr `0x027163D8`; its only data member seen is the 4-byte field at `+0x04` | `FUN_01a1d760` (part_00229.c:3866-3874) | VERIFIED-DECOMP |
| BEHAVIOR_AI-010 | `MapIconBehavior`'s destructor is `FUN_01a283e0` (slot 0: installs `0x027163D8`, calls `FUN_009ee2a0`, then `FUN_00f177aa` when bit 0 of the arg is set); `FUN_01a1d770` is the non-deleting variant | `FUN_01a283e0` (part_00229.c:11673-11684); `FUN_01a1d770` (part_00229.c:3879-3887) | VERIFIED-DECOMP |
| BEHAVIOR_AI-011 | 12 of `MapIconBehavior`'s 26 slots are shared neutral stubs: `0x01243A70` empty, `0x006C7780` returns 0, `0x01426100` empty, `0x0169EB60` returns 0, `0x017591A0` returns 1, `0x01046C30` returns its 2nd argument, `0x0054DEB0` empty | `FUN_01243a70` (part_00140.c:6861); `FUN_006c7780` (part_00032.c:6862); `FUN_01426100` (part_00163.c:7075); `FUN_0169eb60` (part_00190.c:2396); `FUN_017591a0` (part_00196.c:29665); `FUN_01046c30` (part_00119.c:8893); `FUN_0054deb0` (part_00015.c:6344) | VERIFIED-DECOMP |
| BEHAVIOR_AI-012 | `MapIconBehaviorGuard` and `MapIconBehaviorFastTravel` override exactly slots 2, 3, 5 and 7 of the `MapIconBehavior` interface; slots 2 and 7 are identical in both (`0x01A75160`, `0x00408BA0`), so only 3 and 5 are class-specific | slab dumps of `0x027163D8`, `0x0269E9D0`, `0x026F6E18` (vptr_heads.tsv + `vt.py` PE read); `FUN_01a75160` (part_00232.c:14755-14760) | VERIFIED-DECOMP |
| BEHAVIOR_AI-013 | `MapIconBehaviorGuard` adds no fields: its ctor `FUN_011ad4e0` calls the `MapIconBehavior` ctor `FUN_01a1d760` and then only overwrites the vptr with `0x0269E9D0` | `FUN_011ad4e0` (part_00134.c:10403-10409); `FUN_011ad500` (part_00134.c:10414-10425) | VERIFIED-DECOMP |
| BEHAVIOR_AI-014 | `MapIconBehaviorGuard` slot 3 is its clone hook and uses a different class descriptor (`PTR_DAT_028dfe50`) than the base class, so Guard instances are a distinct serialized type | `FUN_011ad530` (part_00134.c:10430-10438) | VERIFIED-DECOMP |
| BEHAVIOR_AI-015 | `MapIconBehaviorFastTravel` has the same 26-slot interface with overrides at 2,3,5,7; its slot 3 clones through class descriptor `PTR_DAT_02a014c4` then calls `FUN_014e6c60` (which calls `FUN_009f0b10` and returns its 1st argument) | `FUN_017d7540` (part_00203.c:3405-3411); `FUN_017d7560` (part_00203.c:3416-3427); `FUN_017d7590` (part_00203.c:3432-3440); `FUN_014e6c60` (part_00171.c:13914-13919) | VERIFIED-DECOMP |
| BEHAVIOR_AI-016 | `MapIconBehavior`'s ctor is called directly from 12 different constructors (including Guard `FUN_011ad4e0` and FastTravel `FUN_017d7540`), which makes it the shared base ctor of the map-icon behaviour family | `gamedb.py callers FUN_01a1d760` -> FUN_01053b30, FUN_0111df60, FUN_011ad4e0, FUN_011f9c70, FUN_011f9cf0, FUN_012476b0, FUN_0139fa50, FUN_017d7540, FUN_019e6e80, FUN_01a7de10, FUN_01b01880, FUN_01bb2360 | VERIFIED-DECOMP |
| BEHAVIOR_AI-017 | `CameraPolarBehavior` is a multiple-inheritance object with three vptr constants: primary `0x01E45748`, sub-object at `+0x04` = `0x01E4555C`, sub-object at `+0x24` = `0x01E44D20` | `FUN_0048aac0` (part_00006.c:6958-6986) | VERIFIED-DECOMP |
| BEHAVIOR_AI-018 | `CameraPolarBehavior` slot 2 deserializes its sub-objects (`FUN_009fba00` on `+0x04`, `+0x24`, `+0x34`; `FUN_009fc0b0(0x11b96f01,...)` on `+0x38`) and slot 3 clones them into a new object obtained from `FUN_00a38120(PTR_PTR_0274fb4c,...)`; slot 7 releases them through their own virtual `+0x1C` | `FUN_00482f60` (part_00005.c:19316-19327); `FUN_0048cc00` (part_00006.c:8913-8928); `FUN_00485c10` (part_00006.c:2190-2214) | VERIFIED-DECOMP |
| BEHAVIOR_AI-019 | `CameraPolarBehavior`'s vtable is 8 slots: slot 8 of the slab is the float constant `0xC0800000` (-4.0f) and slots 9..13 are ASCII (`localiz`, `ation.`, `lang`) | raw dword dump at `0x01E45748`; `vt_slots.tsv` agrees (`slots_upper=8`) | VERIFIED-DECOMP |
| BEHAVIOR_AI-020 | `CameraPolarBehavior` ctor has 6 direct callers, so it is instantiated as a normal sub-object, not through a descriptor factory | `gamedb.py callers FUN_0048aac0` -> FUN_0040c970, FUN_0048cbc0, FUN_00539f30, FUN_0062d780, FUN_007200e0, FUN_0172d960 | VERIFIED-DECOMP |
| BEHAVIOR_AI-021 | `ActivityBehaviorTransition` holds three refcounted object handles at `+0x20`, `+0x24`, `+0x28` (its dtor decrements each refcount at `+4` and frees via `FUN_00a094d0` when it hits 1 with `[obj+8]&0xFFFFFF == 0`), a `u32` at `+0x2C` (ctor writes 10), a byte at `+0x30` and a byte at `+0x31` | `FUN_01c6fc40` (part_00253.c:7493-7504); `FUN_01c56e50` (part_00252.c:352-390); `FUN_01c56d50` (part_00252.c:311-328) | VERIFIED-DECOMP |
| BEHAVIOR_AI-022 | `ActivityBehaviorTransition` slot 2 deserializes: `FUN_006cb180(stream)` then 1 byte -> `+0x30`, three object refs via `FUN_009f55c0(tag,...)` at `+0x20`/`+0x24`/`+0x28` (tags `0x0984415E`, `0x406089A4`, `0x406089A4`) and 4 bytes -> `+0x2C`; slot 3 clones the same six fields | `FUN_01c56d50` (part_00252.c:311-328); `FUN_01c56de0` (part_00252.c:333-347) | VERIFIED-DECOMP |
| BEHAVIOR_AI-023 | `ActivityBehaviorTransition` slot 15 is a validity tick: if `byte[+0x31]` is set it calls its own virtual `+0x54` (slot 21) to get an entity, dereferences `[entity+0xE8]` then `[+0x24]`, calls that object's virtual `+0x48` (slot 18) with argument `0x2B`, and calls virtual `+0x08` on the result; if that returns false it clears `[+0x31]` and sets `[this+0x08]=2` | `FUN_01c56ee0` (part_00252.c:395-415) | VERIFIED-DECOMP |
| BEHAVIOR_AI-024 | `ActivityBehaviorTransition` slots 21 and 22 are bit tests over a table reached from `[this+0x0C]` (word counts at `+0x10`/`+0x12`, bit index from the `>>0x1F` sign word), and slot 21 first re-checks its own virtual `+0x48` | `FUN_01c6fdd0` (part_00253.c:7509-7542); `FUN_00430180` (part_00002.c:12032-12048) | VERIFIED-DECOMP |
| BEHAVIOR_AI-025 | `CRLNavalCrewBehaviorReactionParams` slot 2 deserializes `u32 +0x4C`, `u32 +0x50`, an object ref at `+0x54` (type tag `0x18b9d8b1`), a byte at `+0x78`, two objects at `+0x58` and `+0x70`, and a byte at `+0x79`; every read is bounds-checked against `[stream+0x14]` and `[stream+0x18]` | `FUN_011ec180` (part_00137.c:2426-2462) | VERIFIED-DECOMP |
| BEHAVIOR_AI-026 | `CRLNavalCrewBehaviorReactionParams` slot 3 clones those same fields into an object from `FUN_00a38120(PTR_PTR_028e3da0,...)`, and slot 9 builds a 0x9C-element payload object (`FUN_00a085b0(0x9c,4,...)` + `FUN_004061f0`) and copies fields into it at `+0x5C..+0x98` before `FUN_0128aff0(stream, payload)` | `FUN_011ec240` (part_00137.c:2467-2486); `FUN_01200a70` (part_00138.c:6107-6196) | VERIFIED-DECOMP |
| BEHAVIOR_AI-027 | `CRLNavalCrewBehaviorReactionParams` slot 11 applies itself to an entity argument (`(**(vptr+0x34))(arg)`, `FUN_006f5f70(arg)`, `FUN_00a014a0(DAT_02ac0c0c,0)`) and slot 13 grows a container up to a count read via its own virtual `+0x3C` | `FUN_011e8200` (part_00136.c:27928-27940); `FUN_0127e240` (part_00142.c:21180-21195) | VERIFIED-DECOMP |
| BEHAVIOR_AI-028 | `CRLNavalCrewBehaviorReactionParams` ctor writes `[+0x48]=4`, `[+0x4C]=0xB`, `[+0x50]=0`, `[+0x54]=&DAT_04dd5f8c` (the shared empty handle), `u16[+0x78]=0`; its dtor releases `[+0x54]` and resets it to `&DAT_04dd5f8c` | `FUN_01200a20` (part_00138.c:6089-6102); `FUN_011fa500` (part_00137.c:12253-12278); `FUN_011fa560` (part_00137.c:12283-12304) | VERIFIED-DECOMP |
| BEHAVIOR_AI-029 | `GuidedBehaviorClip` slot 2 deserializes: `FUN_007b6310(stream)`, two typed reads into `+0x74`/`+0x78`, two object refs with tag `0x0984415E` at `+0x7C`/`+0x80`, an array at `+0x84` with `u16` count at `+0x8A`, objects at `+0x8C`/`+0xC8`, and `u32` at `+0xCC`/`+0xD0` | `FUN_014c08e0` (part_00170.c:5342-5383) | VERIFIED-DECOMP |
| BEHAVIOR_AI-030 | `GuidedBehaviorClip` slot 15 is a 4-state machine on `[this+0x70]` (0->1 via `FUN_014cfa00`, 1->2 via `FUN_014cfb50`, 2->3 via `FUN_014d22d0`), gated by a live entity handle taken from `FUN_006f6540` and by the handle at `+0x7C`; falling through calls `FUN_007348a0(4)` | `FUN_014d6640` (part_00171.c:1949-1993) | VERIFIED-DECOMP |
| BEHAVIOR_AI-031 | `GuidedBehaviorClip` slot 16 ("start") attaches itself to every element of the `+0x84` array (`element+0x34 = this`, `element+0x30 = [entity+0xC8]` ref) and to `[this+0xC0]`/`[this+0xBC]`, then zeroes `+0x70`, `+0xD4`, `+0xD8`; on failure it calls `FUN_007348a0(4)` | `FUN_014c6780` (part_00170.c:10623-10703) | VERIFIED-DECOMP |
| BEHAVIOR_AI-032 | `GuidedBehaviorClip` slot 17 is cleanup plus a special case that writes `byte[DAT_04e07f84+0x18]=0`, raises `FUN_01135b40(0xF5,0)` and `FUN_016ebc00(0x191,1,0,0)` when the entity handle at `+0x7C` is live | `FUN_014cae60` (part_00170.c:14307-14353) | VERIFIED-DECOMP |
| BEHAVIOR_AI-033 | `GuidedBehaviorClip` ctor zeroes `+0x70`..`+0x80`, `+0xA0`, `+0xC8`, `+0xCC`, `+0xD0`, `+0xD4`, `+0xD8`, sets byte `+0x18 = 0x10`, clears bits 0..2 of `u16[+0xB4]`, sets float `[+0xCC] = 0x40A00000` (5.0f), and stores `&DAT_04dd5f8c` at `+0x7C`/`+0x80`; its dtor releases `+0xC8`, `+0x84` and the refcounts at `+0x7C`/`+0x80` | `FUN_014cf7c0` (part_00170.c:18023-18050); `FUN_014cad60` (part_00170.c:14258-14302) | VERIFIED-DECOMP |
| BEHAVIOR_AI-034 | `MainBehaviorTargetTracker` is a pure data holder: ctor `FUN_006f6b80` calls `FUN_0073a3d0`, installs `0x01E65780`, zeroes `+0x10..+0x1C` and `+0x20..+0x38`, and sets float `[+0x3C] = 0x3F800000` (1.0f); dtor `FUN_006f6bb0` only reinstalls the vptr and calls `FUN_0073a4f0` | `FUN_006f6b80` (part_00034.c:17535-17553); `FUN_006f6bb0` (part_00034.c:17558-17569) | VERIFIED-DECOMP |
| BEHAVIOR_AI-035 | `MainBehaviorTargetTracker`'s ctor bodies exist twice (`FUN_006f6b80` and `FUN_006f5820`, identical field writes) and its dtor twice (`FUN_006f6bb0`, `FUN_006f5850`), i.e. it is instantiated from two translation units | `FUN_006f5820` (part_00034.c:16136-16156); `FUN_006f5850` (part_00034.c:16161-16169) | VERIFIED-DECOMP |
| BEHAVIOR_AI-036 | The class name strings sit at `vtable+0x0C` in the RTTI structure (`str@+C` in the registry), and each of these classes has exactly 2-4 functions in the corpus that store its vptr, i.e. ctor + dtor(s) | `data/behavior-ai.vtables.tsv`; `who.py --class` output for all 10 classes; name-string check via `vt.py --class MapIconBehaviorGuard` and `vt.py --class CameraPolarBehavior` (str@+0x0C in each RTTI record) | VERIFIED-DECOMP |
| BEHAVIOR_AI-037 | A family-wide `PTR_PTR_<addr>` global is the per-class **class descriptor** used by `FUN_00a38120` to allocate/clone an object of that exact type; each of the 10 classes read so far has its own (e.g. `PTR_PTR_02a74fe8` CSrvBehaviorInteraction, `PTR_PTR_029660a4` CSrvAnimalBehaviorInteraction, `PTR_DAT_028dfe50` MapIconBehaviorGuard, `PTR_DAT_02a014c4` MapIconBehaviorFastTravel, `PTR_PTR_0274fb4c` CameraPolarBehavior, `PTR_PTR_02ab182c` ActivityBehaviorTransition, `PTR_PTR_028e3da0` CRLNavalCrewBehaviorReactionParams) | `FUN_00a38120` (part_00067.c:14768-14781) plus the clone slot of each class (see rows 014/015/018/022/026) | VERIFIED-DECOMP |
| BEHAVIOR_AI-038 | Behaviour decisions reach the action layer through an entity's **action component**: `[entity+0xE8]` -> `[+0x24]` -> virtual `+0x48` (slot 18) called with id `0x2B`, then slot `+0x08` | `FUN_01c56ee0` (part_00252.c:395-415) | VERIFIED-DECOMP |
| BEHAVIOR_AI-039 | `GuidedBehaviorClip` raises game events by id through `FUN_01135b40(0xF5,0)` and `FUN_016ebc00(0x191,1,0,0)` and touches the global flag byte `DAT_04e07f84+0x18` | `FUN_014cae60` (part_00170.c:14307-14353) | VERIFIED-DECOMP |
| BEHAVIOR_AI-040 | Map-icon behaviours bind to an icon by being *members* of it, not by a back-pointer: they carry no icon pointer (their only field is `MapIconBehavior[+0x04]`), so the icon owns the behaviour object and the behaviour's identity is its vptr/class descriptor | `FUN_01a1d760` (part_00229.c:3866-3874); `FUN_011ad4e0` (part_00134.c:10403-10409); `FUN_017d7540` (part_00203.c:3405-3411) | VERIFIED-DECOMP |
| BEHAVIOR_AI-041 | The exact meaning of `FUN_00a09ab0`'s 4th argument and of the `+0x30` field written by slot 1 (`0x009F0AB0`) is not established; slot 1 may be a descriptor-side method called with the object rather than an object method (both readings fit the code) | `FUN_009f0ab0` (part_00064.c:16320-16332) vs `FUN_00a38120` (part_00067.c:14768-14781) | UNVERIFIED |
| BEHAVIOR_AI-042 | `FUN_01a66ea0` is the startup type-registration routine: it fills a 4172-entry array of class-descriptor globals in one function, registers each with `FUN_00a3f4c0`, then registers a second 510-entry table with `FUN_00a3f420`; the bucket's icon descriptors sit at fixed indices (0x912 base MapIconBehavior, 0x914 FastTravel, 0x915 Guard, 0x916 HarborMaster, 0x917 InactiveIfFogged, 0x91D Stackable, 0x91F WorldGate) | `FUN_01a66ea0` (part_00232.c:9183-9191, 11515-11528, 13877-13886); `FUN_00a3f4c0` (part_00068.c:2942) | VERIFIED-DECOMP |
| BEHAVIOR_AI-043 | MapIconBehavior vtable slot 5 is the "get class descriptor" virtual: in all seven read classes it is a 7-byte `mov eax,[global]; ret` and the same global is what slot 3 hands to the allocation factory `FUN_00a38120` -- base 0x01A1D750 -> 0x02A6F614, Guard 0x011A2E50 -> 0x028DFE50, FastTravel 0x017CDBF0 -> 0x02A014C4, HarborMaster 0x019C5E20 -> 0x02A5B74C, InactiveIfFogged 0x0123A470 -> 0x028FCC38, Stackable 0x011160F0 -> 0x028C8828, WorldGate 0x01AFBBA0 -> 0x02A7E3DC | PE bytes `a1 imm32 c3` per data/vt_gap_functions.tsv; clone bodies `FUN_019de4c0`, `FUN_01247700`, `FUN_0111dfb0`, `FUN_01b018d0`, `FUN_01761f80`, `FUN_011ad530`, `FUN_017d7590` | VERIFIED-DECOMP |
| BEHAVIOR_AI-044 | The class descriptor reached from those globals has `[+0x18]` = allocation size and `[+0x30]` = constructor: 0x02A5B74C -> 0x02A5E8F8 (size 0x20, ctor FUN_019e6e80), 0x028FCC38 -> 0x029006B8 (size 8, ctor FUN_012476b0), 0x028C8828 -> 0x028CB848 (size 8, ctor FUN_0111df60), 0x02A7E3DC -> 0x02A81090 (size 0x10, ctor FUN_01b01880), 0x029E8898 -> 0x029EA868 (size 0x78, ctor FUN_01765fb0), base 0x02A6F614 -> 0x02A722A0 (size 8, ctor pointer 0 so the base is never factory-created) | static PE read of the six globals and of each descriptor with vt.py's PE loader 2026-10-27; `FUN_00a38120` (part_00067.c:14768-14781) | VERIFIED-DECOMP |
| BEHAVIOR_AI-045 | Slot 7 of the whole map-icon family is not class-specific: 0x00408BA0 and 0x0169B590 are 5-byte `jmp` thunks into 0x005B1390, which is itself `jmp 0x009F2EB0`; that function is a reflection-table teardown (tests bit 0x10000000 and the 0x3FFFF member count of `[this+4]`, then calls FUN_00a201f0/FUN_00a1f260 and FUN_00a0bb90/FUN_00a0c130) | PE bytes `e9 eb 87 1a 00` at 0x00408BA0, `e9 0b d6 d6 fe` at 0x0169B590, `e9 1b 1b 44 00` at 0x005B1390; `FUN_009f2eb0` (part_00064.c:18478-18499) | VERIFIED-DECOMP |
| BEHAVIOR_AI-046 | MapIconBehaviorHarborMaster is 26 slots (0x02710AA8 up to the next vptr head 0x02710B10) and is a data-carrying icon behaviour: ctor FUN_019e6e80 zeroes +0x08/+0x0C and stores the shared empty handle &DAT_04dd5f8c at +0x10; dtor FUN_019de560 decrements that handle's refcount at [obj+4] and frees the buffer at +0x14 through DAT_02ac40f0's vtable+0x14 | `FUN_019e6e80` (part_00226.c:14265-14275); `FUN_019de560` (part_00226.c:6831-6856); head slab 0x02710AA8..0x02710B10 in data/behavior-ai.vptr_heads.tsv | VERIFIED-DECOMP |
| BEHAVIOR_AI-047 | HarborMaster slot 2 deserializes a frame of at least 0x11 bytes: 8 bytes into +0x08/+0x0C, a typed object ref with tag 0xE9BC901C at +0x10 (descriptor PTR_PTR_02a5b744), then an 8-byte-stride array whose u16 count lands at +0x1A (buffer pointer at +0x14, container prepared by FUN_0040e330 and read by FUN_009f09f0 with stride 8) | `FUN_019de430` (part_00226.c:6776-6794) | VERIFIED-DECOMP |
| BEHAVIOR_AI-048 | HarborMaster slot 3 clones through descriptor PTR_PTR_02a5b74C: base copy FUN_014e6c60, then +0x08/+0x0C, then handle copy FUN_00a2b760(+0x10), then FUN_00a09ab0(u16[+0x1A], 8, DAT_04dd5ee0, 0) followed by a copy of count x 8 bytes -- which fixes FUN_00a09ab0's first two arguments as (element count, element stride) | `FUN_019de4c0` (part_00226.c:6799-6826) | VERIFIED-DECOMP |
| BEHAVIOR_AI-049 | MapIconBehaviorStackable and MapIconBehaviorInactiveIfFogged add no data and override only slots 2, 3, 5, 7: both ctors are just base ctor + vptr, slot 2 is the base deserialize thunk 0x01A75160 (calls only FUN_01426140), slot 3 is a descriptor-driven clone and the descriptor reports an 8-byte object (same as the base), so their only distinguishing state is type identity | `FUN_0111df60` (part_00129.c:1475-1481); `FUN_0111dfb0` (part_00129.c:1502-1510); `FUN_012476b0` (part_00140.c:10515-10521); `FUN_01247700` (part_00140.c:10542-10550); `FUN_01a75160` (part_00232.c:14755-14760); descriptor sizes in BEHAVIOR_AI-044 | VERIFIED-DECOMP |
| BEHAVIOR_AI-050 | MapIconBehaviorWorldGate is 30 slots (0x0271BF80 up to the next vptr head 0x0271BFF8) and adds two 32-bit fields at +0x08 and +0x0C: the ctor zeroes them, slot 2 reads exactly those 8 bytes after the base deserialize, slot 3 copies them, and the dtor is only vptr + base dtor + optional free with no member release | `FUN_01b01880` (part_00236.c:19073-19081); `FUN_01b01840` (part_00236.c:19053-19068); `FUN_01b018d0` (part_00236.c:19102-19113); `FUN_01b018a0` (part_00236.c:19086-19097) | VERIFIED-DECOMP |
| BEHAVIOR_AI-051 | ResetBehaviorClip is a `Clip` subclass: ctor FUN_01765fb0 calls the Clip ctor FUN_007497d0 (which installs vtable 0x01E690F0), then installs 0x026F02D0, sets byte[+0x18]=8, u32[+0x68]=5, byte[+0x70]=0 and the empty handle at +0x6C; dtor FUN_01761f30 releases +0x6C and calls the Clip dtor FUN_0074b4e0. Its table is 35 slots followed by one zero dword -- 0x026F0360 is a different registered class (OverrideWallaDensityAction, A6C162B6) | `FUN_01765fb0` (part_00197.c:10022-10032); `FUN_01761f30` (part_00197.c:6225-6248); `FUN_007497d0` (part_00038.c:15508-15545); registry: Clip = 0x01E690F0 id 0D12BB59, 0x026F0360 = OverrideWallaDensityAction; 0x026F0360 is a vptr head | VERIFIED-DECOMP |
| BEHAVIOR_AI-052 | ResetBehaviorClip slot 2 deserializes a 14-byte frame (guarded by cursor+0xE): byte to +0x70, u32 to +0x68, typed object ref with tag 0x0984415E at +0x6C (descriptor PTR_PTR_029e8834); slot 3 clones those three fields after the Clip copy FUN_00736d90, through descriptor PTR_PTR_029e8898 | `FUN_01761ed0` (part_00197.c:6205-6220); `FUN_01761f80` (part_00197.c:6253-6265); `FUN_00736d90` (part_00037.c:17234-17253) | VERIFIED-DECOMP |
| BEHAVIOR_AI-053 | ResetBehaviorClip slot 16 is its decision virtual and lands on the same action-layer query as ActivityBehaviorTransition: it only runs while the Clip state field (u32[+0x18] >> 10) & 7 equals 2, takes the entity from FUN_004a1750 (refcounted global handle resolved via FUN_006f6540 and FUN_005220d0), calls [entity+0x24]'s virtual +0x48 (slot 18) with id 0x4F, and on success ends the clip with FUN_007348a0(4); with byte[+0x70] set it instead calls slot 0x18/0x1C with +0x6C when u32[+0x68]==9, else slot 0x08/0x0C with u32[+0x68] | `FUN_01770ce0` (part_00198.c:7938-7981); `FUN_004a1750` (part_00007.c:11573-11599) | VERIFIED-DECOMP |
| BEHAVIOR_AI-054 | `FUN_007348a0(n)` is the Clip state setter: it compares n against (u32[+0x18] >> 10) & 7 and writes the new 3-bit value back into the same bits, with a special path for n == 4 that latches float[+0x48] into float[+0x58] | `FUN_007348a0` (part_00037.c:14679-14714) | VERIFIED-DECOMP |
| BEHAVIOR_AI-055 | `Clip` (0x01E690F0, id 0D12BB59) is 35 slots, not the 40 that vt.py's walk reports: slot 36 of that slab is 0x009F0AB0, which is slot 1 (the reflection hook) of every table, and 0x01E6917C is itself a vptr head stored by code, so a second table begins at 0x01E690F0 + 0x8C | `vt.py 0x01E690F0 --max 40` slot dump; 0x01E6917C present in data/behavior-ai.vptr_heads.tsv with 2 sites; `FUN_007497d0` installs 0x01E690F0 | VERIFIED-DECOMP |
| BEHAVIOR_AI-056 | MapIconBehaviorFastTravel's table really is 95 slots: 0x026F6E18 up to the next registered vptr head 0x026F6F94 is 0x17C bytes, so the 69 trailing pointers previously recorded as "unexplained 26..94" are inside its own slab rather than a neighbouring class | head slab 0x026F6E18..0x026F6F94 in data/behavior-ai.vptr_heads.tsv | VERIFIED-DECOMP |

## Data layouts (evidence only)
| type | offset | field | size | write site | read site | grade |
|---|---|--:|---|---|---|---|
| `CSrvBehaviorInteraction` | +0x0A | payload present flag / element count (not 0 -> payload exists) | u16 | `FUN_01aa6fb0` (part_00234.c:26837) writes 0 at +0x16 and +0x36 (different fields) | `FUN_01a84d50` (part_00233.c:9776) tests != 0; `FUN_01a90460` (part_00234.c:6338) | VERIFIED-DECOMP |
| `CSrvBehaviorInteraction` | +0x0C | class GUID (per type) | u32 | `FUN_01aa6fb0` = `DAT_04e371e0` | `FUN_00a016c0` (part_00065.c:12309) dereferences `*(u32*)(this+0xC)+0x2A` | VERIFIED-DECOMP |
| `CSrvBehaviorInteraction` | +0x1E | payload buffer 3 id | u16 | `FUN_01aa6fb0` = 3 | not seen | VERIFIED-DECOMP |
| `CSrvBehaviorInteraction` | +0x46 | buffer 4 element count | u16 | `FUN_01aa6fb0` = 4 | `FUN_00a016c0` memsets `[+0x40]` for this many bytes | VERIFIED-DECOMP |
| `CSrvBehaviorInteraction` | +0x48 | buffer 3 byte size | u32 | `FUN_01aa6fb0` = 3 | not seen | VERIFIED-DECOMP |
| `CSrvBehaviorInteraction` | +0x40 | property bitset words (bit index from global property id) | u32[] | not seen | `FUN_01a90460` (part_00234.c:6338) | VERIFIED-DECOMP |
| `CSrvBehaviorInteraction` | +0x5C | per-class boolean flag byte (clone copies bits 0..4) | u8 | `FUN_01abd5e0` (part_00235.c:14109) = 0; `FUN_01aa6fb0` sets bit1 clears bit0 | `FUN_01a79880` (part_00232.c:18319) | VERIFIED-DECOMP |
| `CSrvAnimalBehaviorInteraction` | +0x5C | same flag byte, only bits 0..1 used | u8 | `FUN_01459140` (part_00165.c:17078) | `FUN_0142af80` (part_00163.c:10646) | VERIFIED-DECOMP |
| `MapIconBehavior` | +0x04 | 4-byte field (only member) | u32 | `FUN_01a1d760` (part_00229.c:3866) = 0 | not seen | VERIFIED-DECOMP |
| `CameraPolarBehavior` | +0x00 | primary vptr `0x01E45748` | u32 | `FUN_0048aac0` (part_00006.c:6958) | `FUN_0048cbd0` (part_00006.c:8900) | VERIFIED-DECOMP |
| `CameraPolarBehavior` | +0x04 | sub-object vptr `0x01E4555C` | u32 | `FUN_0048aac0` | `FUN_00482f60` (part_00005.c:19316), `FUN_00485c10` (part_00006.c:2190) | VERIFIED-DECOMP |
| `CameraPolarBehavior` | +0x24 | sub-object vptr `0x01E44D20` | u32 | `FUN_0048aac0` | `FUN_00485c10` | VERIFIED-DECOMP |
| `CameraPolarBehavior` | +0x34 | pointer to sub-object (null-checked, copied by `FUN_00411870`) | u32 | `FUN_0048aac0` = 0 | `FUN_00485c10` | VERIFIED-DECOMP |
| `CameraPolarBehavior` | +0x38 | refcounted handle, type tag `0x11B96F01` | u32 | `FUN_0048aac0` = `&DAT_04dd5f8c` | `FUN_00482f60`, `FUN_00485c10` | VERIFIED-DECOMP |
| `CameraPolarBehavior` | +0x08 | int state, ctor sets 2 | u32 | `FUN_0048aac0` | not seen | VERIFIED-DECOMP |
| `CameraPolarBehavior` | +0x2C | float 1.1f (`0x3F1CCCCD`) | f32 | `FUN_0048aac0` | not seen | VERIFIED-DECOMP |
| `CameraPolarBehavior` | +0x40 | int 1 | u32 | `FUN_0048aac0` | not seen | VERIFIED-DECOMP |
| `ActivityBehaviorTransition` | +0x08 | state enum (slot 15 forces 2) | u32 | `FUN_01c56ee0` (part_00252.c:395) | `FUN_01c56ee0` | VERIFIED-DECOMP |
| `ActivityBehaviorTransition` | +0x20,+0x24,+0x28 | three refcounted object handles | u32 each | `FUN_01c6fc40` (part_00253.c:7493) = `&DAT_04dd5f8c` | `FUN_01c56e50` (part_00252.c:352) releases | VERIFIED-DECOMP |
| `ActivityBehaviorTransition` | +0x2C | u32, ctor = 10 | u32 | `FUN_01c6fc40` | `FUN_01c56d50` (part_00252.c:311) | VERIFIED-DECOMP |
| `ActivityBehaviorTransition` | +0x30 | byte, deserialized | u8 | `FUN_01c56d50` | `FUN_01c56de0` (part_00252.c:333) | VERIFIED-DECOMP |
| `ActivityBehaviorTransition` | +0x31 | byte gate for the slot-15 validity tick | u8 | `FUN_01c56ee0` clears | `FUN_01c56ee0` tests | VERIFIED-DECOMP |
| `CRLNavalCrewBehaviorReactionParams` | +0x48 | u32, ctor = 4 | u32 | `FUN_01200a20` (part_00138.c:6089) | not seen | VERIFIED-DECOMP |
| `CRLNavalCrewBehaviorReactionParams` | +0x4C | u32, ctor = 0xB, deserialized | u32 | `FUN_01200a20`; `FUN_011ec180` (part_00137.c:2426) | `FUN_011ec240` (part_00137.c:2467) | VERIFIED-DECOMP |
| `CRLNavalCrewBehaviorReactionParams` | +0x50 | u32, ctor = 0 | u32 | `FUN_01200a20` | `FUN_011ec240` | VERIFIED-DECOMP |
| `CRLNavalCrewBehaviorReactionParams` | +0x54 | refcounted object ref, tag `0x18B9D8B1` | u32 | `FUN_01200a20` = `&DAT_04dd5f8c` | `FUN_011fa560` (part_00137.c:12283) releases | VERIFIED-DECOMP |
| `CRLNavalCrewBehaviorReactionParams` | +0x78,+0x79 | two bytes, deserialized | u8 each | `FUN_011ec180` | `FUN_011ec240` | VERIFIED-DECOMP |
| `GuidedBehaviorClip` | +0x18 | byte = 0x10 in ctor | u8 | `FUN_014cf7c0` (part_00170.c:18023) | not seen | VERIFIED-DECOMP |
| `GuidedBehaviorClip` | +0x70 | int state 0..3 | u32 | `FUN_014cf7c0` = 0; `FUN_014d6640` (part_00171.c:1949) transitions | `FUN_014d6640` | VERIFIED-DECOMP |
| `GuidedBehaviorClip` | +0x74,+0x78 | typed object refs, deserialized | u32 each | `FUN_014c08e0` (part_00170.c:5342) | not seen | VERIFIED-DECOMP |
| `GuidedBehaviorClip` | +0x7C,+0x80 | object refs, tag `0x0984415E` | u32 each | `FUN_014c08e0`; ctor = `&DAT_04dd5f8c` | `FUN_014cae60` (part_00170.c:14307) tests `+0x7C` | VERIFIED-DECOMP |
| `GuidedBehaviorClip` | +0x84 | array pointer, element count at +0x8A | ptr + u16 | `FUN_014c08e0` | `FUN_014c6780` (part_00170.c:10623) iterates | VERIFIED-DECOMP |
| `GuidedBehaviorClip` | +0x8A | array element count | u16 | `FUN_014c08e0` | `FUN_014c6780`, `FUN_014cae60` | VERIFIED-DECOMP |
| `GuidedBehaviorClip` | +0xB4 | u16 flags, ctor clears bits 0..2 | u16 | `FUN_014cf7c0` | not seen | VERIFIED-DECOMP |
| `GuidedBehaviorClip` | +0xB8 | byte = 0 in ctor | u8 | `FUN_014cf7c0` | not seen | VERIFIED-DECOMP |
| `GuidedBehaviorClip` | +0xBC,+0xC0 | self/handle pair installed on start | u32 each | `FUN_014c6780` | not seen | VERIFIED-DECOMP |
| `GuidedBehaviorClip` | +0xC8 | refcounted object, released in dtor | u32 | `FUN_014cf7c0` = 0 | `FUN_014cad60` (part_00170.c:14258) | VERIFIED-DECOMP |
| `GuidedBehaviorClip` | +0xCC | float 5.0f (`0x40A00000`) | f32 | `FUN_014cf7c0` | not seen | VERIFIED-DECOMP |
| `GuidedBehaviorClip` | +0xCC,+0xD0 | two u32, deserialized (overlaps the float slot -- read order differs, flagged as open question) | u32 | `FUN_014c08e0` | not seen | UNVERIFIED |
| `GuidedBehaviorClip` | +0xD4,+0xD8 | zeroed on start | u32 each | `FUN_014c6780` | not seen | VERIFIED-DECOMP |
| `MainBehaviorTargetTracker` | +0x10..+0x1C | four zeroed words | u32 x4 | `FUN_006f6b80` (part_00034.c:17535) | not seen | VERIFIED-DECOMP |
| `MainBehaviorTargetTracker` | +0x20..+0x38 | seven zeroed words | u32 x7 | `FUN_006f6b80` | not seen | VERIFIED-DECOMP |
| `MainBehaviorTargetTracker` | +0x3C | float 1.0f | f32 | `FUN_006f6b80` | not seen | VERIFIED-DECOMP |
| `MapIconBehavior` | +0x04 | flags word inspected by the reflection teardown (0x10000000 = has destructor, low 0x3FFFF = member count) | u32 | not seen | `FUN_009f2eb0` (part_00064.c:18478) | VERIFIED-DECOMP |
| `MapIconBehaviorHarborMaster` | +0x08,+0x0C | two u32, deserialized and cloned | u32 x2 | `FUN_019e6e80` (part_00226.c:14265) = 0; `FUN_019de430` | `FUN_019de4c0` (part_00226.c:6799) | VERIFIED-DECOMP |
| `MapIconBehaviorHarborMaster` | +0x10 | refcounted object handle, type tag 0xE9BC901C, descriptor PTR_PTR_02a5b744; ctor stores &DAT_04dd5f8c | u32 | `FUN_019e6e80`; `FUN_019de430`; `FUN_00a2b760` copy in `FUN_019de4c0` | `FUN_019de560` (part_00226.c:6831) decrements [obj+4] and frees via FUN_00a094d0 | VERIFIED-DECOMP |
| `MapIconBehaviorHarborMaster` | +0x14 | array buffer pointer (element stride 8), container prepared by FUN_0040e330 | ptr | `FUN_019de430`; `FUN_019de4c0` | `FUN_019de560` frees it through DAT_02ac40f0 vtable+0x14 | VERIFIED-DECOMP |
| `MapIconBehaviorHarborMaster` | +0x18 | dword whose bit 15 gates the array release in the dtor | u32 | not seen | `FUN_019de560` | VERIFIED-DECOMP |
| `MapIconBehaviorHarborMaster` | +0x1A | u16 element count of that array (read from the stream, written on clone) | u16 | `FUN_019de430`; `FUN_019de4c0` | `FUN_019de430`, `FUN_019de4c0` | VERIFIED-DECOMP |
| `MapIconBehaviorHarborMaster` | +0x1C | no field observed here; the descriptor reports a 0x20-byte object, so 4 bytes at +0x1C..+0x1F are unaccounted for | - | - | - | UNVERIFIED |
| `MapIconBehaviorWorldGate` | +0x08,+0x0C | two u32, deserialized and cloned | u32 x2 | `FUN_01b01880` (part_00236.c:19073) = 0; `FUN_01b01840` (part_00236.c:19053) | `FUN_01b018d0` (part_00236.c:19102) | VERIFIED-DECOMP |
| `ResetBehaviorClip` | +0x18 | Clip flags/state word; ctor sets byte to 8, decision virtual reads (>>10)&7, SetState writes it | u32 | `FUN_01765fb0` (part_00197.c:10022); `FUN_007348a0` | `FUN_01770ce0` (part_00198.c:7938); `FUN_007348a0` | VERIFIED-DECOMP |
| `ResetBehaviorClip` | +0x68 | u32, ctor = 5, deserialized; compared against 9 in the decision virtual and passed as an argument to the action object | u32 | `FUN_01765fb0`; `FUN_01761ed0` (part_00197.c:6205) | `FUN_01770ce0` | VERIFIED-DECOMP |
| `ResetBehaviorClip` | +0x6C | refcounted object handle, type tag 0x0984415E, descriptor PTR_PTR_029e8834 | u32 | `FUN_01765fb0` = &DAT_04dd5f8c; `FUN_01761ed0` | `FUN_01761f30` (part_00197.c:6225) releases; `FUN_01770ce0` passes as argument | VERIFIED-DECOMP |
| `ResetBehaviorClip` | +0x70 | byte gate: 0 = "before" branch, non-zero = "after" branch of the decision virtual | u8 | `FUN_01765fb0` = 0; `FUN_01761ed0` | `FUN_01770ce0` | VERIFIED-DECOMP |

## Function naming map
| address | old name | new name | evidence |
|---|---|---|---|
| `0x01ABD5E0` | FUN_01abd5e0 | CSrv_CSrvBehaviorInteraction_Ctor | part_00235.c:14109 |
| `0x01AA6FB0` | FUN_01aa6fb0 | CSrv_CSrvBehaviorInteraction_InitClassGuidAndBuffers | part_00234.c:26837 |
| `0x01A84D50` | FUN_01a84d50 | CSrv_CSrvBehaviorInteraction_DeleteDtor | part_00233.c:9776 |
| `0x01A79880` | FUN_01a79880 | CSrv_CSrvBehaviorInteraction_Clone | part_00232.c:18319 |
| `0x01A90460` | FUN_01a90460 | CSrv_CSrvBehaviorInteraction_TestPropertyBit | part_00234.c:6338 |
| `0x01459140` | FUN_01459140 | CSrv_CSrvAnimalBehaviorInteraction_Ctor | part_00165.c:17078 |
| `0x0144FD70` | FUN_0144fd70 | CSrv_CSrvAnimalBehaviorInteraction_InitClassGuidAndBuffers | part_00165.c:10484 |
| `0x01434E10` | FUN_01434e10 | CSrv_CSrvAnimalBehaviorInteraction_DeleteDtor | part_00164.c:4372 |
| `0x0142AF80` | FUN_0142af80 | CSrv_CSrvAnimalBehaviorInteraction_Clone | part_00163.c:10646 |
| `0x0143E550` | FUN_0143e550 | CSrv_CSrvAnimalBehaviorInteraction_TestPropertyBit | part_00164.c:12913 |
| `0x01A1D760` | FUN_01a1d760 | MapIcon_MapIconBehavior_Ctor | part_00229.c:3866 |
| `0x01A1D770` | FUN_01a1d770 | MapIcon_MapIconBehavior_Dtor | part_00229.c:3879 |
| `0x01A283E0` | FUN_01a283e0 | MapIcon_MapIconBehavior_DeleteDtor | part_00229.c:11673 |
| `0x011AD4E0` | FUN_011ad4e0 | MapIcon_MapIconBehaviorGuard_Ctor | part_00134.c:10403 |
| `0x011AD500` | FUN_011ad500 | MapIcon_MapIconBehaviorGuard_DeleteDtor | part_00134.c:10414 |
| `0x011AD530` | FUN_011ad530 | MapIcon_MapIconBehaviorGuard_Clone | part_00134.c:10430 |
| `0x017D7540` | FUN_017d7540 | MapIcon_MapIconBehaviorFastTravel_Ctor | part_00203.c:3405 |
| `0x017D7560` | FUN_017d7560 | MapIcon_MapIconBehaviorFastTravel_DeleteDtor | part_00203.c:3416 |
| `0x017D7590` | FUN_017d7590 | MapIcon_MapIconBehaviorFastTravel_Clone | part_00203.c:3432 |
| `0x0048AAC0` | FUN_0048aac0 | Camera_CameraPolarBehavior_Ctor | part_00006.c:6958 |
| `0x0048AB60` | FUN_0048ab60 | Camera_CameraPolarBehavior_Dtor | part_00006.c:6991 |
| `0x0048CBD0` | FUN_0048cbd0 | Camera_CameraPolarBehavior_DeleteDtor | part_00006.c:8900 |
| `0x00482F60` | FUN_00482f60 | Camera_CameraPolarBehavior_Deserialize | part_00005.c:19316 |
| `0x0048CC00` | FUN_0048cc00 | Camera_CameraPolarBehavior_Clone | part_00006.c:8913 |
| `0x00485C10` | FUN_00485c10 | Camera_CameraPolarBehavior_ReleaseSubObjects | part_00006.c:2190 |
| `0x01C6FC40` | FUN_01c6fc40 | Action_ActivityBehaviorTransition_Ctor | part_00253.c:7493 |
| `0x01C56E50` | FUN_01c56e50 | Action_ActivityBehaviorTransition_DeleteDtor | part_00252.c:352 |
| `0x01C56D50` | FUN_01c56d50 | Action_ActivityBehaviorTransition_Deserialize | part_00252.c:311 |
| `0x01C56DE0` | FUN_01c56de0 | Action_ActivityBehaviorTransition_Clone | part_00252.c:333 |
| `0x01C56EE0` | FUN_01c56ee0 | Action_ActivityBehaviorTransition_ValidateTick | part_00252.c:395 |
| `0x01C6FDD0` | FUN_01c6fdd0 | Action_ActivityBehaviorTransition_TestTransitionBit | part_00253.c:7509 |
| `0x00430180` | FUN_00430180 | Action_ActivityBehaviorTransition_TestConditionBit | part_00002.c:12032 |
| `0x01200A20` | FUN_01200a20 | AI_CRLNavalCrewBehaviorReactionParams_Ctor | part_00138.c:6089 |
| `0x011FA500` | FUN_011fa500 | AI_CRLNavalCrewBehaviorReactionParams_DeleteDtor | part_00137.c:12253 |
| `0x011FA560` | FUN_011fa560 | AI_CRLNavalCrewBehaviorReactionParams_ResetRefs | part_00137.c:12283 |
| `0x011EC180` | FUN_011ec180 | AI_CRLNavalCrewBehaviorReactionParams_Deserialize | part_00137.c:2426 |
| `0x011EC240` | FUN_011ec240 | AI_CRLNavalCrewBehaviorReactionParams_Clone | part_00137.c:2467 |
| `0x01200A70` | FUN_01200a70 | AI_CRLNavalCrewBehaviorReactionParams_Serialize | part_00138.c:6107 |
| `0x011E8200` | FUN_011e8200 | AI_CRLNavalCrewBehaviorReactionParams_ApplyToEntity | part_00136.c:27928 |
| `0x0127E240` | FUN_0127e240 | AI_CRLNavalCrewBehaviorReactionParams_EnsureCapacity | part_00142.c:21180 |
| `0x014CF7C0` | FUN_014cf7c0 | Action_GuidedBehaviorClip_Ctor | part_00170.c:18023 |
| `0x014CAD60` | FUN_014cad60 | Action_GuidedBehaviorClip_DeleteDtor | part_00170.c:14258 |
| `0x014C08E0` | FUN_014c08e0 | Action_GuidedBehaviorClip_Deserialize | part_00170.c:5342 |
| `0x014C6780` | FUN_014c6780 | Action_GuidedBehaviorClip_Start | part_00170.c:10623 |
| `0x014D6640` | FUN_014d6640 | Action_GuidedBehaviorClip_StateMachineTick | part_00171.c:1949 |
| `0x014CAE60` | FUN_014cae60 | Action_GuidedBehaviorClip_Stop | part_00170.c:14307 |
| `0x006F6B80` | FUN_006f6b80 | AI_MainBehaviorTargetTracker_Ctor | part_00034.c:17535 |
| `0x006F6BB0` | FUN_006f6bb0 | AI_MainBehaviorTargetTracker_DeleteDtor | part_00034.c:17558 |
| `0x01A1D750` | FUN_01a1d750 | MapIcon_MapIconBehavior_GetClassDescriptor | PE bytes a1 14 f6 a6 02 c3 (returns dword at 0x02A6F614) |
| `0x00408BA0` | FUN_00408ba0 | MapIcon_ReflectionTeardownThunk | PE bytes e9 eb 87 1a 00 -> 0x005B1390 -> 0x009F2EB0 |
| `0x009F2EB0` | FUN_009f2eb0 | Reflection_ReleaseMemberTable | part_00064.c:18478 |
| `0x01A66EA0` | FUN_01a66ea0 | Reflection_RegisterAllTypes | part_00232.c:9183 |
| `0x00A3F4C0` | FUN_00a3f4c0 | Reflection_RegisterClassDescriptor | part_00068.c:2942 |
| `0x019E6E80` | FUN_019e6e80 | MapIcon_MapIconBehaviorHarborMaster_Ctor | part_00226.c:14265 |
| `0x019DE560` | FUN_019de560 | MapIcon_MapIconBehaviorHarborMaster_Dtor | part_00226.c:6831 |
| `0x019E2520` | FUN_019e2520 | MapIcon_MapIconBehaviorHarborMaster_DeleteDtor | part_00226.c:10472 |
| `0x019DE430` | FUN_019de430 | MapIcon_MapIconBehaviorHarborMaster_Deserialize | part_00226.c:6776 |
| `0x019DE4C0` | FUN_019de4c0 | MapIcon_MapIconBehaviorHarborMaster_Clone | part_00226.c:6799 |
| `0x019C5E20` | FUN_019c5e20 | MapIcon_MapIconBehaviorHarborMaster_GetClassDescriptor | PE bytes a1 4c b7 a5 02 c3 (returns dword at 0x02A5B74C) |
| `0x012476B0` | FUN_012476b0 | MapIcon_MapIconBehaviorInactiveIfFogged_Ctor | part_00140.c:10515 |
| `0x012476D0` | FUN_012476d0 | MapIcon_MapIconBehaviorInactiveIfFogged_Dtor | part_00140.c:10526 |
| `0x01247700` | FUN_01247700 | MapIcon_MapIconBehaviorInactiveIfFogged_Clone | part_00140.c:10542 |
| `0x0123A470` | FUN_0123a470 | MapIcon_MapIconBehaviorInactiveIfFogged_GetClassDescriptor | PE bytes a1 38 cc 8f 02 c3 (returns dword at 0x028FCC38) |
| `0x0111DF60` | FUN_0111df60 | MapIcon_MapIconBehaviorStackable_Ctor | part_00129.c:1475 |
| `0x0111DF80` | FUN_0111df80 | MapIcon_MapIconBehaviorStackable_Dtor | part_00129.c:1486 |
| `0x0111DFB0` | FUN_0111dfb0 | MapIcon_MapIconBehaviorStackable_Clone | part_00129.c:1502 |
| `0x011160F0` | FUN_011160f0 | MapIcon_MapIconBehaviorStackable_GetClassDescriptor | PE bytes a1 28 88 8c 02 c3 (returns dword at 0x028C8828) |
| `0x01B01880` | FUN_01b01880 | MapIcon_MapIconBehaviorWorldGate_Ctor | part_00236.c:19073 |
| `0x01B018A0` | FUN_01b018a0 | MapIcon_MapIconBehaviorWorldGate_Dtor | part_00236.c:19086 |
| `0x01B01840` | FUN_01b01840 | MapIcon_MapIconBehaviorWorldGate_Deserialize | part_00236.c:19053 |
| `0x01B018D0` | FUN_01b018d0 | MapIcon_MapIconBehaviorWorldGate_Clone | part_00236.c:19102 |
| `0x01AFBBA0` | FUN_01afbba0 | MapIcon_MapIconBehaviorWorldGate_GetClassDescriptor | PE bytes a1 dc e3 a7 02 c3 (returns dword at 0x02A7E3DC) |
| `0x01765FB0` | FUN_01765fb0 | Action_ResetBehaviorClip_Ctor | part_00197.c:10022 |
| `0x01761F30` | FUN_01761f30 | Action_ResetBehaviorClip_DeleteDtor | part_00197.c:6225 |
| `0x01761ED0` | FUN_01761ed0 | Action_ResetBehaviorClip_Deserialize | part_00197.c:6205 |
| `0x01761F80` | FUN_01761f80 | Action_ResetBehaviorClip_Clone | part_00197.c:6253 |
| `0x01759A60` | FUN_01759a60 | Action_ResetBehaviorClip_GetClassDescriptor | PE bytes a1 98 88 9e 02 c3 (returns dword at 0x029E8898) |
| `0x01770CE0` | FUN_01770ce0 | Action_ResetBehaviorClip_DecisionTick | part_00198.c:7938 |
| `0x00745630` | FUN_00745630 | Action_Clip_TickAccumulator | part_00038.c:12709 |
| `0x00749870` | FUN_00749870 | Action_Clip_ReleaseMembers | part_00038.c:15550 |
| `0x007348A0` | FUN_007348a0 | Action_Clip_SetState | part_00037.c:14679 |
| `0x007497D0` | FUN_007497d0 | Action_Clip_Ctor | part_00038.c:15508 |
| `0x0074B4E0` | FUN_0074b4e0 | Action_Clip_Dtor | part_00039.c:335 |
| `0x00736D90` | FUN_00736d90 | Action_Clip_CopyFields | part_00037.c:17234 |
| `0x01A75160` | FUN_01a75160 | MapIcon_MapIconBehavior_DeserializeNoData | part_00232.c:14755 |
| `0x014E6C60` | FUN_014e6c60 | MapIcon_MapIconBehavior_BaseCopy | part_00171.c:13914 |

## Class notes
> One `### Class <Name>` block per class, added as you finish it.

### Class CSrvBehaviorInteraction -- `0x02719CD8`, id D9BE9799, 16 slots
Vtable (dwords 0..15): `01A84D50, 01243A70, 01A65030, 01A79880, 01243A70, 01A66610(nc), 006C7780,
0138E100(nc), 01426100, 01426100, 01243A70, 01243A70, 006C7780, 0142AFD0(nc), 01A79900(nc), 01A90460`.
Hierarchy: `CSrvBehaviorInteraction : CSrvAbstract` (base vptr `0x01E56900`, base ctor `FUN_005ef750`).
Ctor `FUN_01abd5e0`: base ctor, vptr, `byte[+0x5C]=0`, then `FUN_01aa6fb0`.
Init `FUN_01aa6fb0`: `[+0x0C]=DAT_04e371e0` (class GUID), then `FUN_00a09ab0(0,4,..)`+`u16[+0x16]=0`,
`FUN_00a09ab0(0,4,..)`+`u16[+0x36]=0`, `FUN_00a09ab0(3,8,..)`+`u16[+0x1E]=3`+`u32[+0x48]=3`,
`FUN_00a09ab0(4,1,..)`+`u16[+0x46]=4`, `FUN_00a016c0()`, then `byte[+0x5C] = (byte[+0x5C] & 0xFE) | 2`.
Slots read: 0 deleting dtor (releases payload when `u16[+0x0A]!=0` via `FUN_009fde20`, then `FUN_005ef770`),
1 reflection hook, 2 deserialize (thunk to `FUN_0130e160`), 3 clone, 11/13 neutral, 15 property-bit test.
Owner: no direct caller -- instantiated through the class-descriptor factory (`PTR_PTR_02a74fe8`).
Fields: `+0x0A u16`, `+0x0C u32 GUID`, `+0x16 u16`, `+0x1E u16`, `+0x36 u16`, `+0x40 u32[]`
property bitset, `+0x46 u16`, `+0x48 u32`, `+0x5C u8` flags.

### Class CSrvAnimalBehaviorInteraction -- `0x026C3818`, id 620D4153, 16 slots
Vtable: `01434E10, 01243A70, 01A65030, 0142AF80, 01243A70, 014244C0(nc), 006C7780, 0138E100(nc),
01426100, 01426100, 01243A70, 01243A70, 006C7780, 0142AFD0(nc), 01A79900(nc), 0143E550`.
Structurally the twin of `CSrvBehaviorInteraction`: same base (`CSrvAbstract`), same slot-2 deserialize
thunk (`FUN_01a65030`), same slot-15 property-bit test shape (different global `PTR_DAT_02965fe0`),
same init shape with GUID `DAT_04df8394`. Differences: clone descriptor `PTR_PTR_029660a4`, clone copies
only flag bits 0..1, and the init does **not** set bit 1 of `[+0x5C]`.
Owner: 0 direct callers -> descriptor-factory instantiated. This is the "animal interaction" variant of
the same replicated behaviour-interaction service.

### Class MapIconBehavior -- `0x027163D8`, id 3D4E7D51, 26 slots
Vtable: `01A283E0, 009F0AB0, 01426140, 014E6C60, 01243A70, 01A1D750(nc), 006C7780, 005B1390(nc),
01243A70, 01243A70, 0169EB60, 01243A70, 006C7780, 017591A0, 01046C30 x6 (14..19), 01243A70,
0054DEB0, 01243A70 x4 (22..25)`.
Stand-alone root (ctor `FUN_01a1d760` calls nothing). Only member seen: `[+0x04]`.
12 of 26 slots are the neutral stubs listed in BEHAVIOR_AI-011. Slot 0 = deleting dtor, slot 1 =
reflection hook, slot 2 = `FUN_01426140` -> `FUN_01243A70` (empty), slot 3 = `FUN_014E6C60` ->
`FUN_009F0B10(arg1,arg2); return arg1` (base "copy").
Owner: the map-icon component of the world; 12 subclass ctors call `FUN_01a1d760`, so the icon owns a
behaviour object and the behaviour's identity is the vptr/class descriptor.

### Class MapIconBehaviorGuard -- `0x0269E9D0`, id E2194A86, 26 slots
Ctor `FUN_011ad4e0` = `FUN_01a1d760()` then `vptr = 0x0269E9D0`; dtor `FUN_011ad500` = vptr,
`FUN_01a1d770()`, optional free. No new fields.
Overrides vs base: slot 2 `01A75160` (-> `01426140` -> empty), slot 3 `FUN_011ad530` clone with
descriptor `PTR_DAT_028dfe50`, slot 5 `011A2E50` (not in corpus), slot 7 `00408BA0` (not in corpus).
Conclusion: Guard is a marker behaviour -- its whole "guard-ness" is its type, carried by the class
descriptor used in clone/serialize, not by extra data.

### Class MapIconBehaviorFastTravel -- `0x026F6E18`, id 3832FADF, 95 slots
Ctor `FUN_017d7540` = base ctor + vptr; dtor `FUN_017d7560`.
Overrides: slot 2 `01A75160`, slot 3 `FUN_017d7590` (clone via `PTR_DAT_02a014c4` then `FUN_014e6c60`),
slot 5 `017CDBF0` = `mov eax,[0x02A014C4]; ret`, slot 7 `00408BA0` (nc).
Slab: `0x026F6E18 -> 0x026F6F94` = 0x17C = **95 slots**; there is no registered vptr head in between, so
dwords 26..94 are part of this table, not a neighbouring class (BEHAVIOR_AI-056). The extra 69 slots are
a second interface layer; only the first 26 follow the icon-behaviour layout, and the class's own
constructor installs a single vptr, so the second layer is inherited from a base, not a second vtable.

### Class CameraPolarBehavior -- `0x01E45748`, id EF8925D5, 8 slots
Vtable: `0048CBD0, 01243A70, 00482F60, 0048CC00, 01243A70, 004810D0(nc), 006C7780, 00485C10`.
MI object with three vptrs (see BEHAVIOR_AI-017). Slot 0 = deleting dtor (`FUN_0048AB60` + free),
slot 2 = deserialize (`FUN_009EE1D0(this, FUN_004810E0, &DAT_027f6a3c, 0)` + typed reads),
slot 3 = clone (descriptor `PTR_PTR_0274FB4C`), slot 7 = release sub-objects via their virtual `+0x1C`
and drop the refcounted handle at `+0x38`.
Fields: `+0x04`/`+0x24` sub-object vptrs, `+0x08` int = 2, `+0x2C` float 1.1, `+0x34` ptr, `+0x38`
refcounted handle (tag `0x11B96F01`), `+0x40` int = 1. Ctor has 6 direct callers (normal object).

### Class ActivityBehaviorTransition -- `0x0272BED8`, id 32375AD9, 24 slots
Vtable: `01C62C00, 009F0AB0, 01C56D50, 01C56DE0, 01243A70, 01C50560(nc), 006C7780, 00408BA0(nc),
01243A70, 01243A70, 0169EB60, 01243A70, 006C7780, 017591A0, 01C6FC80(nc), 01C56EE0, 01426100,
00429AF0(nc), 00429B10(nc), 017591A0, 00429B30(nc), 01C6FDD0, 00430180, 006C7780`.
Slot 2 = deserialize (`FUN_01c56d50`), slot 3 = clone (`FUN_01c56de0`), slot 15 =
`ValidateTick` (`FUN_01c56ee0`), slots 21/22 = condition-bit tests against a table at `[+0x0C]`.
This is the clearest evidence for seed Q3: the transition object validates itself against an
**action object fetched from the entity** (`[ent+0xE8]` -> `[+0x24]` -> vtable slot 18 with id `0x2B`)
and drops back to state 2 when that query fails.

### Class CRLNavalCrewBehaviorReactionParams -- `0x026A2818`, id C5676985, 19 slots (18 code + null)
Vtable: `011FA500, 01243A70, 011EC180, 011EC240, 01243A70, 011E81C0(nc), 006C7780, 011FA560,
011E81D0, 01200A70, 0127E220, 011E8200, 01243A70, 0127E240, 00D21D10(nc), 0127E280(nc),
011E8240(nc), 00903370, 006C7780, 00000000`.
Slot 2 deserialize / slot 3 clone / slot 8 helper / slot 9 serialize into a 0x9C-word payload /
slot 11 apply-to-entity / slot 13 ensure-capacity / slot 7 reset refs / slot 17 empty.
This is a **data-driven naval-crew reaction parameter block** (reaction ids at `+0x4C`, a `u32` at
`+0x50`, an object ref at `+0x54`, handles at `+0x58`/`+0x70`, two bools at `+0x78`/`+0x79`) that is
loaded from a serialized stream, cloned, and applied to a crew member entity.

### Class GuidedBehaviorClip -- `0x026CB900`, id 10EA5CD1, 37 slots
Vtable: `014CF870, 009F0AB0, 014C08E0, 014CF8A0, 01243A70, 014AAD90(nc), 006C7780, 014B2720,
01243A70, 01243A70, 0169EB60, 01243A70, 006C7780, 017591A0, 006C7780, 014C6780, 014D6640,
014CAE60, 01426100, 007AA0E0, 0076BF10, 01243A70, 0073C530, 00736EA0(nc), 0040B870(nc),
00734CA0(nc), 007BD480, 01426100, 0176D9D0, 01426100, 00736E30, 00736E60, 00734880, 0054DEB0,
009ED490, 014C0A40, 014C68C0`.
Slot 2 = deserialize, slot 15 = `Start` (attach to array elements), slot 16 = 4-state tick,
slot 17 = `Stop` + event raise. It is a **clip-style behaviour**: a data-loaded list of sub-objects at
`+0x84` (count `+0x8A`), each of which gets `+0x34 = this` and a handle at `+0x30`, driven through
states 0..3 at `+0x70`, and it raises game events `0xF5` and `0x191` on the stop path.

### Class MainBehaviorTargetTracker -- `0x01E65780`, id 07894C47, 36 slots
Ctor `FUN_006f6b80` (and duplicate `FUN_006f5820`), dtor `FUN_006f6bb0` (and duplicate `FUN_006f5850`).
Only field writes: words `+0x10..+0x1C` = 0, `+0x20..+0x38` = 0, float `+0x3C` = 1.0f. Base ctor
`FUN_0073a3d0`, base dtor `FUN_0073a4f0`. 36-slot table with the same neutral-stub backbone, i.e. a
target-tracking object whose real work is in the 20+ overridden slots (not read in this pass --
see open questions).

### Class MapIconBehaviorHarborMaster -- `0x02710AA8`, id 78F7DF49, 26 slots
Length: slab `0x02710AA8..0x02710B10` = 0x68 = 26 slots; the next head `0x02710B10` is a real table whose
slot 0 `0x019E50A0` is a dtor of the same shape (vptr + `FUN_01a1d770` + optional free).
Vtable: `019E2520, 009F0AB0, 019DE430, 019DE4C0, 01243A70, 019C5E20, 006C7780, 00408BA0, 01243A70,
01243A70, 0169EB60, 01243A70, 006C7780, 017591A0, 01046C30 x6 (14..19), 01243A70, 0054DEB0,
01243A70 x4 (22..25)`.
Ctor `FUN_019e6e80`: base ctor, own vptr, `+0x10 = &DAT_04dd5f8c`, `FUN_00a062a0(0)` (zeroes a pair of
dwords, plausibly the container header at `+0x14`/`+0x18` -- the decompile does not show the ECX for that
call, so the target offset is UNVERIFIED, see open questions), `+0x08 = 0`, `+0x0C = 0`.
Dtor `FUN_019de560`: reinstalls the vptr, releases `+0x14` through `DAT_02ac40f0`'s vtable `+0x14` when
bit 15 of the dword at `+0x18` is clear, decrements the refcount of the handle at `+0x10`
(`[obj+4]`, free via `FUN_00a094d0` when it reaches 1 and `[obj+8] & 0xFFFFFF == 0`), then base dtor.
Slot 2 `FUN_019de430` = deserialize (above); slot 3 `FUN_019de4c0` = clone; slot 5
`0x019C5E20` = `mov eax,[0x02A5B74C]; ret`; slot 7 = the family-wide reflection thunk.
Owner: 0 direct callers of the ctor; created by the descriptor factory from
`[0x02A5B74C] -> 0x02A5E8F8` (`[+0x30]` = the ctor, `[+0x18]` = 0x20 = this object's allocation size,
which is consistent with the last field read at `+0x1A`). It is the only icon behaviour in the family
with a refcounted handle and an array payload (2 words + 1 typed handle + 1 array of 8-byte elements).

### Class MapIconBehaviorInactiveIfFogged -- `0x026A59A0`, id 00914A17, 26 slots
Length: slab `0x026A59A0..0x026A5A08` (0x68) = 26 slots; `vt.py`'s own boundary candidate agrees
(`+0x68 -> 0x026A5A08, slot0 FUN_01247750 installs it`).
Vtable: `012476D0, 009F0AB0, 01A75160, 01247700, 01243A70, 0123A470, 006C7780, 00408BA0, 01243A70,
01243A70, 0169EB60, 01243A70, 006C7780, 017591A0, 01046C30 x6, 01243A70, 0054DEB0, 01243A70 x4`.
Ctor `FUN_012476b0` = base ctor + vptr only -> **no new fields**; slot 2 `0x01A75160` only calls the base
deserialize `FUN_01426140` (no bytes read); slot 3 `FUN_01247700` = descriptor clone + base copy;
slot 5 `0x0123A470` = `mov eax,[0x028FCC38]; ret`; slot 7 = family reflection thunk.
Descriptor `[0x028FCC38] -> 0x029006B8`: `[+0x30]` = ctor, `[+0x18]` = 8 = exactly the base object size.
Conclusion: the "inactive while fogged" rule is **type identity only** -- there is no per-instance state
in the object, so whatever reads it must compare the descriptor (slot 5) rather than read a field.
Who does that comparison is an open question (see below).

### Class MapIconBehaviorStackable -- `0x026972F0`, id 0A7A7FF9, 26 slots
Length: slab `0x026972F0..0x02697358` (0x68) = 26 slots; boundary candidate agrees
(`slot0 FUN_0111dfe0` installs the next table).
Vtable: `0111DF80, 009F0AB0, 01A75160, 0111DFB0, 01243A70, 011160F0, 006C7780, 00408BA0, 01243A70,
01243A70, 0169EB60, 01243A70, 006C7780, 017591A0, 01046C30 x6, 01243A70, 0054DEB0, 01243A70 x4`.
Ctor `FUN_0111df60` = base ctor + vptr only -> no new fields; slot 3 `FUN_0111DFB0` clone through
`PTR_DAT_028c8828`; slot 5 `0x011160F0` = `mov eax,[0x028C8828]; ret`; descriptor `[+0x18]` = 8.
Same verdict as `InactiveIfFogged`: a pure marker type.

### Class MapIconBehaviorWorldGate -- `0x0271BF80`, id 5673763D, 30 slots
Length: slab `0x0271BF80..0x0271BFF8` (0x78) = 30 slots; both `vt.py` candidate (`+0x78`, slot 0
`FUN_01b019a0`) and the head table agree. `vt.py` also offers `+0x144`; that is wrong because the head
`0x0271BFF8` sits in between.
Vtable: `01B018A0, 009F0AB0, 01B01840, 01B018D0, 01243A70, 01AFBBA0, 006C7780, 00408BA0, 01243A70,
01243A70, 0169EB60, 01243A70, 006C7780, 017591A0, 01046C30 x6, 01243A70, 0054DEB0, 01243A70 x4,
01AFBDA0(nc), 00803E50, 00807140(nc), 007FA2C0`.
So WorldGate is the only icon behaviour with **two extra behaviour slots after the base 26**: 26 and 28
(and 27/29 helpers). Ctor `FUN_01b01880`: base + vptr + `+0x08 = 0`, `+0x0C = 0`.
Slot 2 `FUN_01b01840`: base deserialize, bounds check `end < cursor + 8`, read 8 bytes into `+0x08`/`+0x0C`.
Slot 3 `FUN_01b018d0`: descriptor `PTR_PTR_02a7e3dc`, base copy `FUN_014e6c60`, then `+0x08`/`+0x0C`.
Slot 5 `0x01AFBBA0` = `mov eax,[0x02A7E3DC]; ret`; slot 7 = family reflection thunk.
Dtor `FUN_01b018a0`: vptr, base dtor, optional free -- it owns no members, so the two words are plain
scalars (ids/handles, not pointers with ownership). Descriptor `[+0x18]` = 0x10 = 16 bytes, i.e.
vptr + `+0x04` + `+0x08` + `+0x0C` exactly.

### Class ResetBehaviorClip -- `0x026F02D0`, id 27CAB3D3, 35 slots (+ 1 zero dword)
Length: 35 code slots (`0x026F02D0..0x026F035C`), then a zero dword at `0x026F035C`, then the next
registered table `0x026F0360` = `OverrideWallaDensityAction` (A6C162B6). Do **not** read the 0x90 head
delta as 36 slots.
Hierarchy: `ResetBehaviorClip : Clip`. Ctor `FUN_01765fb0` calls `FUN_007497d0`, which installs
`0x01E690F0` (registry name `Clip`, id 0D12BB59, itself 35 slots -- see BEHAVIOR_AI-055).
Ctor then: own vptr, `+0x6C = &DAT_04dd5f8c`, `byte[+0x18] = 8`, `byte[+0x70] = 0`, `u32[+0x68] = 5`.
Dtor `FUN_01761f30`: releases `+0x6C`, then `FUN_0074b4e0` (Clip dtor), optional free.
Slots read: 2 (`FUN_01761ed0`) deserialize 14-byte frame; 3 (`FUN_01761f80`) clone;
5 (`0x01759A60`, `mov eax,[0x029E8898]; ret`); 16 (`FUN_01770ce0`) **decision tick**; 19
(`FUN_00745630`, inherited `Clip_TickAccumulator`: copies float `+0x48` to `+0x44`, walks the member
array at `+0x5C`/u16 `+0x62` calling each element's virtual `+0xC`, and accumulates `[g+0x8A0]` -- a
frame delta -- into `+0x48`); 20 (`0x0076BF10` = `return 1`); 26 (`FUN_00749870`, inherited
`Clip_ReleaseMembers`, which calls its own virtuals `+0x54` and `+0x74`).
Decision tick, in full: gate `(u32[+0x18] >> 10) & 7 == 2` and `[+0x1C] != 0` and `FUN_006e5550()`
(a two-`u16` coordinate comparison, likely "same sector") and `(ent = FUN_004a1750()) != 0`; then
`act = ent->[0x24]->slot18(0x4F)`; if `byte[+0x70] == 0` it calls `act->slot0()` (valid?) then
`act->slot1()` and finishes the clip with `FUN_007348a0(4)`; if `byte[+0x70] != 0` it branches on
`u32[+0x68] == 9` (then `act->slot0x18(+0x6C)`, `act->slot0x1C(+0x6C)`) or calls `act->slot8()` then
`act->slot0xC(u32[+0x68])`, finishing with state 4 in both success paths.
This is a **reset/replay clip**: it holds an action id (`+0x68`, default 5), an object handle
(`+0x6C`), and a phase flag (`+0x70`), and on a validated condition asks the entity's action component
(id `0x4F`) to reset either "the whole action" or "one specific action id".


## Open questions / next probes
- [x] RESOLVED: `MapIconBehavior` slots 5 and 7 -- slot 5 is `mov eax,[0x02A6F614]; ret` and slot 7 is a
      thunk chain to `0x009F2EB0` (BEHAVIOR_AI-043, 045). Same for Guard `0x011A2E50` and FastTravel
      `0x017CDBF0`, which are also 7-byte descriptor getters.
- [x] RESOLVED: `MapIconBehaviorFastTravel` 26..94 -- no registered head before `0x026F6F94`, so the slab
      is 95 slots (BEHAVIOR_AI-056).
- [x] RESOLVED: `FUN_00a09ab0`'s first two arguments are (element count, element stride): the clone in
      `FUN_019de4c0` passes `(u16[+0x1A], 8)` and then copies exactly count x 8 bytes
      (BEHAVIOR_AI-048). Its 3rd/4th arguments are still not established.
- [ ] **Who ever calls vtable slot 5 (+0x14) on a map-icon behaviour?** Statically the only references to
      the descriptor globals are (a) the startup registry `FUN_01a66ea0` and (b) each class's own slot 3
      and slot 5. Nothing in the corpus compares a descriptor to a constant, so the consumer must call
      slot 5 virtually. Concrete probe: live breakpoint on `0x0123A470` (InactiveIfFogged) or
      `0x011160F0` (Stackable) with an icon of that type on screen, then walk the return address.
      Same probe answers "how does 'inactive if fogged' actually get applied", because
      `MapIconBehaviorInactiveIfFogged` has no fields and no data-reading slots at all.
- [ ] `FUN_00a062a0(0)` inside `FUN_019e6e80` (HarborMaster ctor) has no visible ECX in the decompile;
      the zeroed dword pair is *probably* the container header at `+0x14`/`+0x18` but that is not shown.
      Check with IDA `disasm` on 0x019e6e80 for the `lea ecx,[...]` immediately before the call, or
      decompile `FUN_00a062a0` callers that pass an explicit sub-object.
- [ ] `MapIconBehaviorWorldGate` slots 26 (`0x01AFBDA0`) and 28 (`0x00807140`) are not function starts in
      the index and are not in `vt_gap_functions.tsv` as recognised prologues; they are the only
      behaviour slots this family adds beyond the base 26 -- dump their PE bytes and identify what the
      gate actually gates (world gate = a map-to-world transition?).
- [ ] `FUN_006e5550` (the gate used by `ResetBehaviorClip`'s decision tick) compares two `u16` pairs at
      `[+0x2C]`/`[+0x2E]` of two objects; the meaning (sector id? zone? distance bucket?) is not
      established -- read `FUN_00495d90` and the virtual `+0x14` it compares against.
- [ ] `HarborMaster`'s 8-byte array elements at `+0x14` and its typed handle at `+0x10`
      (tag `0xE9BC901C`, descriptor `PTR_PTR_02a5b744`) have no reader in the corpus -- only the ctor,
      deserialize, clone and dtor touch them. Find the consumer via `0xE9BC901C` in a live probe or by
      reading `PTR_PTR_02a5b744`'s descriptor `[+0x30]` ctor and its class name string.
- [ ] `MapIconBehavior` slots 5/7 for the two classes not re-read in this pass (`Guard` `0x011A2E50`,
      `FastTravel` `0x017CDBF0`) were identified from PE bytes only; they are consistent with the family
      but their clone bodies (`FUN_011ad530`, `FUN_017d7590`) were read before the descriptor rule was
      known -- re-check that each passes exactly the global its slot 5 returns (done for the five
      classes of this wave, not for those two).
- [ ] Still open from the first pass: whether slot 1 (`0x009F0AB0`) is a descriptor-side method or an
      object method (BEHAVIOR_AI-041), and the 3rd/4th arguments of `FUN_00a09ab0`.
- [ ] Still open from the first pass: `py "...re_subsystem.py" fn 0x006f6cb0` and neighbours -- read
      MainBehaviorTargetTracker's own slots (3, 14, 16, 17, 20, 22, 24, 27, 29, 31, 34, 35, 39) to see
      what it actually tracks; its field layout holds no pointers, so the tracking state is probably in
      the base `FUN_0073a3d0` object (unverified).
- [ ] Still open from the first pass: `GuidedBehaviorClip` has both a float `+0xCC = 5.0f` (ctor) and a
      deserialized `u32 +0xCC` (slot 2); settle which writer wins (`fn 0x014c08e0` call order).
- [ ] `py -c` intermittently fails in this environment with
      `Program 'py.exe' failed to run: The specified disk or diskette cannot be accessed` (the `py`
      launcher is the WindowsApps shim `C:\Users\Administrator\AppData\Local\Microsoft\WindowsApps\py.exe`).
      Retrying after a second works. Noted so the next agent does not assume the tool is gone.

## Verification log
| when | what was checked | tool | result |
|---|---|---|---|
| 2026-10-27 | vtable lengths for the whole bucket | `vt.py` + custom vptr-constant scan over all 271 `part_*.c` | `data/behavior-ai.vptr_heads.tsv`, 10,759 heads; per-class slabs recorded in the inventory table |
| 2026-10-27 | `vt.py --class CSrvBehaviorInteraction` reports `slots=0` while a direct `dump()` on the same address reports 49 | `vt.py` CLI vs `vt.py` API in one process | CLI and API disagree on the same input; neither is authoritative, the vptr-head slab (16) is what I used and what the ctor/dtor self-install evidence supports |
| 2026-10-27 | who.py owner/instantiator for all 10 classes | `who.py --class` | each class resolves to its ctor+dtor pair; MapIconBehavior resolves to 3 functions (ctor, dtor, deleting dtor) |
| 2026-10-27 | direct-caller counts | `gamedb.py callers` | CSrv/Activity/CRLNaval/MainBehaviorTargetTracker ctors = 0 (factory-instantiated); CameraPolarBehavior = 6; GuidedBehaviorClip = 1; MapIconBehavior ctor = 12 |
| 2026-10-27 | vtable lengths of the last 5 classes | `vt.py --class` + head slab | HarborMaster 26, InactiveIfFogged 26, Stackable 26, WorldGate 30, ResetBehaviorClip 35 (+1 zero dword); each boundary confirmed by a next head whose slot 0 is a dtor of the same family shape, except ResetBehaviorClip whose next head is the registered class `OverrideWallaDensityAction` |
| 2026-10-27 | slot 5 / slot 3 descriptor identity for 5 classes | PE bytes at the slot target + the clone body of the same class | all five match: 0x019C5E20/0x02A5B74C, 0x0123A470/0x028FCC38, 0x011160F0/0x028C8828, 0x01AFBBA0/0x02A7E3DC, 0x01759A60/0x029E8898 |
| 2026-10-27 | descriptor struct contents (`[+0x18]` size, `[+0x30]` ctor) | static PE read through `vt.py`'s `PE` class, six globals | every `[+0x30]` equals the class's own ctor (0x019E6E80, 0x012476B0, 0x0111DF60, 0x01B01880, 0x01765FB0) and the base's is 0; `[+0x18]` = 0x20, 8, 8, 0x10, 0x78, 8 and matches the observed field extent of each class |
| 2026-10-27 | Clip vtable length (reported 40 by the walk) | `vt.py 0x01E690F0` + heads | slot 36 = 0x009F0AB0 (the family reflection hook = slot 1 of a table) and 0x01E6917C is a distinct head with 2 sites -> Clip is 35 slots |
| 2026-10-27 | `py -c` / `py -V` failures | shell | intermittent `The specified disk or diskette cannot be accessed` from the WindowsApps `py.exe` shim; retrying succeeds. All results above were obtained after a successful retry |
