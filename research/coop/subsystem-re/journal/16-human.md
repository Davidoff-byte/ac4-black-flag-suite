# 16 -- Human

> Owner agent: `.opencode/agents/ac4bf-human.md`
> Registry: `bf-coop/logs/ai/vt_class_map.txt` -- 14 distinct class names, 14 resolved vtables, 0 unresolved (`name=?`)
> **STATUS: done 2026-10-27** (update this line: `in progress <date>` / `done <date>`)


## What this subsystem actually does
> Status note: all 14 classes read (wave 4 closed `HumanSwivelGunData`). Everything below is
> anchored in the claim table or in `data/human.layout.tsv`.
- The 14 registered "Human*Data" classes are **not** a behaviour hierarchy. Twelve of them are tiny
  type-registered blocks - eleven are 8 bytes (`+0x00` vptr, `+0x04` one serialised u32) and
  `HumanSwimData` is 12 (`+0x08` a second u32) - whose whole vtable is the same 8 slots: deleting
  dtor, `ret` stub, base u32 deserialiser (slot [02]), clone (slot [03]), `ret` stub, a 6-byte
  type-descriptor getter (slot [05] = `mov eax,[imm32]; ret`), `return 0`, and a jmp to an empty
  function (HUMAN-009..012, HUMAN-018..020). All twelve are built by the Human ctor.
- The other two are different animals: `HumanFXPack` is 14 slots, `ManagedObject`-derived, a
  generated object with 178 reflected fields at `+0x08..+0x800` that its ctor registers and its
  clone copies (HUMAN-014..016); `HumanAssassinateAnimalExecutionActionMap` is also 14 slots with
  real array fields and is NOT built by the Human ctor (HUMAN-001/002, HUMAN-017).
- The blocks are **composition**: `Human` (vtable 0x026926B4, 0xD30 bytes) is a separate heap
  allocation whose pointer sits at `+0x40` of an owner class (vtable 0x026BC17C) that deletes it
  (HUMAN-007); inside that allocation the twelve blocks are embedded **by value**, and the ctor
  FUN_010a0370 builds all 39 members at `+0x04 .. +0xD24` with `lea ecx,[esi+imm]` + `call` pairs
  (HUMAN-008). Human itself is just another 8-slot type-registered object: dtor, stubs, and three
  list-driven methods (HUMAN-022).
- Those three Human methods are the only per-member machinery found: slot [02] FUN_01042ba0
  registers 38 of the 39 members with a contiguous run of type descriptors
  (PTR_PTR_028A9008..0x028A909C) and lets each member's slot [02] read its own bytes from the stream
  (HUMAN-021/022/023); slot [03] FUN_010473c0 clones the whole object by calling slot [03] of each
  member; slot [07] FUN_01042f00 calls slot [07] of each member on destroy. The `+0xD24`
  sub-object (vtable 0x0268E184) is the one member with no descriptor - built, never reflected.
- What the blocks actually *configure* is not a parameter set: each carries one serialised u32 read
  from the same stream as the Human (the value's meaning is not visible in code, only in the
  data-driven consumers). Ship roles, hang/hang-rope, hiding door, elevator, carried body, swim and
  behaviour transition are all distinguishable only by their descriptor and their Human offset.
- Practical consequence for a co-op/probe: per-human state starts at `[owner+0x40]`; the 38
  reflected members are at the fixed offsets in the layouts table, `HumanSwimData` at `+0xC30` is the
  only one with a second value, and the reflected descriptor run at 0x028A9008.. is the cheapest way
  to name any of them at runtime.

## Scope
Role per `bf-coop/CODE-MAP.md`: Human*Data (hang/swim/ship-role data)

### Seed questions
1. What is the Human object layout relative to Character/AIActor (inheritance vs composition)?
   ANSWERED for the construction path found: composition. Human is a separate 0xD30-byte allocation
   held as `Human *` at `+0x40` of an owner (vtable 0x026BC17C) - HUMAN-007. The Human ctor FUN_010a0370
   calls no base ctor: it writes its own vtable 0x026926B4 first, then constructs 39 embedded members
   starting at `+0x04` - HUMAN-008. Whether vtable 0x026BC17C is Character or AIActor is NOT yet
   established (owner is unregistered; open question).
2. What do Human*Data blocks (hang, swim, ship role) configure and who reads them?
   They are 8-byte (Swim: 12-byte) registered data blocks holding one serialised u32 (Swim: two) -
   HUMAN-010/011, HUMAN-019; FXPack is a 178-field pack (HUMAN-015). Who touches them is now known
   from the Human side: Human slot [02] FUN_01042ba0 registers 38 of the 39 members and lets each
   member's slot [02] deserialise itself; Human slot [03] FUN_010473c0 clones each member through
   its slot [03]; Human slot [07] FUN_01042f00 calls each member's slot [07] (HUMAN-022/023). No
   gameplay consumer of any block's `+0x04` value was located (open question).
3. Where is per-human state stored that a co-op/probe would need?
   `[[owner+0x40]]` is the Human object; the blocks are at Human+0xC30 (Swim), +0xC50 (CarriedBody),
   +0xC80 (HidingDoor), +0xC90 (BehaviorTransition), +0xC98 (Elevator), +0xCA8 (CannonOfficer),
   +0xCB8 (SailingAssistant), +0xCC0 (LookOut), +0xCD8 (Hanging), +0xCE0 (SwivelGun), +0xCE8
   (RowBoat), +0xD1C (HangRope) - each row is VERIFIED-DECOMP in the layouts table, and 38 of the 39
   members are re-listed by three independent Human methods (HUMAN-022).

## Class inventory (14 classes)
Full list: `../data/human.classes.txt` | Vtables: `../data/human.vtables.tsv`

| class | vtable | class id | slots dumped | slots read | status |
|---|---|---|--:|--:|---|
| `HumanAssassinateAnimalExecutionActionMap` | `0x0270B7D4` | 0080F6E7 | 28 | 14 | done |
| `HumanBehaviorTransitionData` | `0x026A09B0` | 29A47120 | 43 | 8 | done |
| `HumanCarriedBodyData` | `0x026E3120` | 80638A8E | 200 | 8 | done |
| `HumanElevatorData` | `0x0271DCA0` | 985B528E | 16 | 8 | done |
| `HumanFXPack` | `0x026A4570` | BA42B58E | 40 | 14 | done |
| `HumanHangRopeData` | `0x026C59F0` | C0E0D4D4 | 16 | 8 | done |
| `HumanHangingData` | `0x02709A30` | 9A4A2E08 | 16 | 8 | done |
| `HumanHidingDoorData` | `0x026D8120` | 60771B9E | 16 | 8 | done |
| `HumanShipCannonOfficerData` | `0x0270C030` | 633F72E1 | 16 | 8 | done |
| `HumanShipLookOutData` | `0x026964A0` | AE801588 | 16 | 8 | done |
| `HumanShipRowBoatData` | `0x02718B10` | F4DB1A40 | 16 | 8 | done |
| `HumanShipSailingAssistantData` | `0x027021D0` | 5FC23551 | 16 | 8 | done |
| `HumanSwimData` | `0x02699BC0` | F56D6848 | 16 | 8 | done |
| `HumanSwivelGunData` | `0x0271B220` | A37D3AF3 | 27 | 8 | done |

## Findings -- claim table
Every row needs an anchor. Grades: `VERIFIED-DECOMP` / `VERIFIED-PROBE` / `UNVERIFIED`.

| id | claim | evidence | grade |
|----|-------|----------|-------|
| HUMAN-006 | vt.py's 200-slot dump for 0x026E3120 is a contiguous-.rdata artifact: the table at 0x026E3140 is never written as a *this vtable anywhere in the corpus, only stored into field +0x10C of an unnamed owner (part_00193.c:20930), so it belongs to an embedded sub-object type; indices [09..199] of the dump are a single non-function-start address 0x00F17A13 | grep PTR_FUN_026e3140 over sp_src: 1 hit, part_00193.c:20930; vt.py --class HumanCarriedBodyData slot list | VERIFIED-DECOMP |
| HUMAN-005 | HumanCarriedBodyData has two construction sites, FUN_0169ee60 and FUN_01699cd0, both of which only run base ctor FUN_0045da70 and write vtable 0x026E3120 - the class declares no data fields of its own | FUN_0169ee60 (part_00190.c:2614-2620); FUN_01699cd0 (part_00189.c:19029-19037); FUN_0045da70 (part_00004.c:8552-8560) | VERIFIED-DECOMP |
| HUMAN-004 | Slot [03] FUN_011ebdf0 is a copy/clone helper: it allocates a new object with FUN_00a38120 using type descriptor PTR_DAT_028e3c64 and copies into it with FUN_005b2db0, returning the new object | FUN_011ebdf0 (part_00137.c:2190-2198) | VERIFIED-DECOMP |
| HUMAN-003 | HumanBehaviorTransitionData is an 8-slot vtable (0x026A09B0) whose ctor FUN_011e8080 writes only the vtable after base ctor FUN_0045da70; the class adds no fields of its own beyond the base's single dword at +0x04 | FUN_011e8080 (part_00136.c:27805-27813); FUN_0045da70 (part_00004.c:8552-8560); FUN_011ebdc0 (part_00137.c:2174-2185) proves vtable start | VERIFIED-DECOMP |
| HUMAN-002 | Slots [02]/[03] of the map operate on a pointer array at this+0x10 with a u16 count at this+0x16 and 0x40-byte elements, and on a second 4-byte member at this+0x20; slot [00] honours bit 15 of this+0x14 before freeing the array | FUN_0198aa00 (part_00221.c:12558-12578); FUN_019975f0 (part_00222.c:10295-10318); FUN_0199b160 (part_00222.c:12964-12981) | VERIFIED-DECOMP |
| HUMAN-001 | HumanAssassinateAnimalExecutionActionMap is constructed by FUN_0199c290, which writes vtable 0x0270B7D4 at this+0x00 and initialises +0x20=0xFFFFFFFF plus two 16-byte blocks at +0x30/+0x40 and a u16 at +0x50 to zero | FUN_0199c290 (part_00222.c:13743-13765); vtable membership 0x0270B7D4 from data/human.vtables.tsv | VERIFIED-DECOMP |
| HUMAN-007 | Every Human object is heap allocated at exactly 0xD30 bytes and stored as a POINTER at +0x40 of its owner, so Human is composed into its owner and not inherited by it | FUN_013cae90 (part_00159.c:4225-4227 alloc, :4231 Human ctor, :4234 store); owner dtor FUN_013c6700 (part_00159.c:1627-1634) deletes via slot 0 of that pointer then frees it | VERIFIED-DECOMP |
| HUMAN-008 | The Human object itself is built by FUN_010a0370 (vtable 0x026926B4, an unregistered class): it constructs 39 embedded members at +0x04 .. +0xD24, each with a `lea ecx,[esi+imm]` then `call rel32` pair whose rel32 resolved to a known function start in all 39 cases | FUN_010a0370 (part_00123.c:17724-17771) plus byte decode of 0x010a0370..0x010a0521 via vt.PE.rd (tool human_vt.py / py -c byte dump) | VERIFIED-DECOMP |
| HUMAN-009 | Every Human*Data block that the Human ctor embeds is an 8-slot vtable (HumanSwimData included); HumanFXPack is 14 and HumanAssassinateAnimalExecutionActionMap is 14. The entries from slot [08] (offset +0x20) on in a vt.py dump belong to a SEPARATE unregistered class, proven for HidingDoor by a ctor writing &PTR_FUN_026d8140 (0x026D8120+0x20) whose dtor chains to a different base ctor FUN_01986dc0 | part_00181.c:3397 and :3409 (writes 0x026D8140); FUN_0114d5a0 (part_00131.c:2364-2375) writes 0x02699BE0 and calls FUN_01986dc0 instead of FUN_0045b060; FUN_0114d510 (part_00131.c:2326-2342) of that sibling deserialises 3 bytes into +0x60/+0x61/+0x62; HUMAN-001 for the 14-slot map | VERIFIED-DECOMP |
| HUMAN-010 | Slot [02] of a Human*Data block is the deserialiser: FUN_005d4c60 bounds-checks the stream (stream+0x18 < stream+0x14+4) and copies one u32 into this+0x04; classes with own data override it, e.g. HumanSwimData slot [02] FUN_01159510 chains to it and then copies a second u32 into this+0x08 | FUN_005d4c60 (part_00021.c:5443-5454); FUN_01159510 (part_00131.c:11541-11553) | VERIFIED-DECOMP |
| HUMAN-011 | Slot [05] of a Human*Data block is a type-descriptor getter: its code is the 6-byte body `A1 <imm32> C3` returning the dword at a per-class global, and the same global is the descriptor argument passed to the allocator by the clone slot [03] (verified for HidingDoor 0x029AA7DC, HangRope 0x0296F760, Hanging 0x02A42044, CannonOfficer 0x02A4B714, LookOut 0x028C35A8, RowBoat 0x02A727A0, SailingAssistant 0x02A24B28, Swim 0x028CC39C, Elevator 0x02A81924) | byte dump at 0x015c3b50 etc. (`A1 DC A7 9A 02 C3`); clone bodies FUN_015cadc0 (part_00181.c:3380-3388), FUN_0146aee0 (part_00166.c:3196-3204), FUN_0197d0c0 (part_00221.c:1020-1028), FUN_019a21c0 (part_00222.c:18213-18221), FUN_011168e0 (part_00128.c:9029-9037), FUN_01a75730 (part_00232.c:15046-15054), FUN_018ea8c0 (part_00214.c:16864-16872), FUN_0114d190 (part_00131.c:2101-2111), FUN_01b250c0 (part_00238.c:8910-8918) | VERIFIED-DECOMP |
| HUMAN-012 | The remaining common slots are stubs: [01] FUN_01243a70 is the 3-byte body `C2 04 00` (ret 4), [06] FUN_006c7780 is `33 C0 C3` (return 0), [07] 0x006DDA60 is `E9 rel32` jumping to FUN_01426100 which is an empty `return`, [00] is the deleting dtor (vtable write + base dtor FUN_0045b060 + conditional free) | byte dumps of 0x006c7780 / 0x006dda60 / 0x01243a70; FUN_01426100 (part_00163.c:7075-7079); FUN_0114d160 (part_00131.c:2085-2096) | VERIFIED-DECOMP |
| HUMAN-013 | The Human*Data type descriptors are registered at startup by FUN_01a66ea0, which fills a 4172-entry descriptor array (indices 0x83a Elevator 0x02A81924, 0x83b FXPack 0x028F4B4C, 0x840 HangRope, 0x841 Hanging, 0x844 HidingDoor, 0x84d CannonOfficer, 0x852 LookOut, 0x853 RowBoat, 0x854 SailingAssistant, 0x858 Swim) and hands each to FUN_00a3f4c0 | FUN_01a66ea0 (part_00232.c:9183-13888, array writes at 11299-11329, registration loop at 13878-13881); FUN_00a3f4c0 (part_00068.c:2942-3104) | VERIFIED-DECOMP |
| HUMAN-014 | HumanFXPack is exactly 14 slots: slot [14] is the deleting dtor FUN_0123d790 which installs &PTR_FUN_026a45a8 (=0x026A4570+0x38), so the next table starts at +0x38 | FUN_0123d790 (part_00140.c:2998-3009); dump of 0x026A4570 | VERIFIED-DECOMP |
| HUMAN-015 | HumanFXPack holds 178 fields at +0x08..+0x800: slot [02] FUN_0123b090 registers 178 (offset, type-descriptor) pairs via FUN_0079be80/FUN_009fbbe0, slot [03] FUN_0123c410 allocates via PTR_PTR_028f4b4c and copies the same 178 fields with FUN_00a275a0, slot [07] FUN_01237520 destroys them with 178 FUN_00873fe0 calls | FUN_0123b090 (part_00140.c:1834-2571); FUN_0123c410 (part_00140.c:2599-2979); FUN_01237520 (part_00139.c:24713-24903) | VERIFIED-DECOMP |
| HUMAN-016 | HumanFXPack has its own base ctor FUN_0061fdc0 (NOT FUN_0045da70) and its ctor additionally constructs 5 members with FUN_007a0620 and ~200 with FUN_014b5f30; slot [05] FUN_01236530 returns descriptor PTR_PTR_028f4b4c; slot [01] FUN_009f0ab0 stores the descriptor at [obj+0x30] and registers the string "ManagedObject" with hash 0xbb96607d | FUN_01236540 (part_00139.c:24321-24512); FUN_01236530 (part_00139.c:24312-24316); FUN_009f0ab0 (part_00064.c:16320-16332) | VERIFIED-DECOMP |
| HUMAN-017 | HumanAssassinateAnimalExecutionActionMap is NOT a member of the Human object: the 39 constructor calls decoded in FUN_010a0370 include no call to its ctors FUN_0199c290 / FUN_0199c2e0 and install no slot for it, so it is owned by something else | FUN_010a0370 call list (data/human.layout.tsv) vs HUMAN-001; who.py --class HumanAssassinateAnimalExecutionActionMap resolves only to FUN_0199c290 / FUN_0199c2e0 | VERIFIED-DECOMP |
| HUMAN-018 | HumanSwivelGunData (vtable 0x0271B220) has exactly 8 slots: the table at +0x20 = 0x0271B240 is a separate class whose own deleting dtor FUN_01afbe60 installs &PTR_FUN_0271b240 and then chains to a different base dtor FUN_01986dc0 (not FUN_0045b060) | vt.py --class HumanSwivelGunData boundary candidate; FUN_01afbe60 (part_00236.c:14549-14561); who.py 0x0271B240 -> only FUN_01afbe30 / FUN_01afbe60 | VERIFIED-DECOMP |
| HUMAN-019 | HumanSwivelGunData declares no data of its own: both ctors are base ctor FUN_0045da70 + vtable write only (FUN_01afa010 in_ECX context, FUN_01afbdb0 with the this pointer as param_1); layout is +0x00 vptr, +0x04 the one u32 the base ctor zeroes and slot [02] FUN_011145e0 deserialises via FUN_005d4c60; clone slot [03] FUN_01afbe00 is FUN_00a38120(PTR_DAT_02a7accc) + FUN_005b2db0 | FUN_01afa010 (part_00236.c:12531-12539); FUN_01afbdb0 (part_00236.c:14495-14501); FUN_011145e0 (part_00128.c:6561-6566); FUN_005d4c60 (part_00021.c:5443-5454); FUN_01afbe00 (part_00236.c:14522-14530); FUN_0045da70 (part_00004.c:8552-8560) | VERIFIED-DECOMP |
| HUMAN-020 | HumanSwivelGunData slot [05] is the 6-byte type-descriptor getter at 0x01AFA000 (`A1 CC AC A7 02 C3` = mov eax,[0x02A7ACCC]; ret), i.e. the same 0x02A7ACCC pointer its clone passes to the allocator; slot [07] 0x006DDA60 is `E9 rel32` jumping to the empty FUN_01426100 | byte dump of 0x01AFA000 and 0x006DDA60 read from the on-disk PE (py -c via vt.PE); FUN_01afbe00 uses PTR_DAT_02a7accc; FUN_01426100 (part_00163.c:7075-7079) | VERIFIED-DECOMP |
| HUMAN-021 | HumanSwivelGunData is embedded by value at Human+0xCE0 (size 8, next member +0xCE8); this is independently confirmed by three Human methods that all use +0xCE0 for the same member: ctor call FUN_01afa010 (HUMAN-008 decode), reflection registration FUN_009fba00(in_ECX+0xce0, PTR_PTR_028a9080) and member-by-member clone FUN_00a27530(iVar1+0xce0, in_ECX+0xce0) | data/human.layout.tsv row 0xCE0; FUN_01042ba0 (part_00119.c:5428-5472, the 31st of its 38 registration lines); FUN_010473c0 (part_00119.c:9448-9496) | VERIFIED-DECOMP |
| HUMAN-022 | The Human object's own vtable 0x026926B4 is 8 slots (slot [08] onward are ASCII bytes 0x00650073 "s e" of a wide string, not code) and its slots confirm the whole 39-member map: [02] FUN_01042ba0 registers 38 of the 39 members (every layout offset EXCEPT +0xD24) with a contiguous descriptor run PTR_PTR_028A9008..0x028A909C; [03] FUN_010473c0 clones the object and copies all 38 members via FUN_00a27530, which calls slot [0xc] (index 3) of each member; [07] FUN_01042f00 calls slot [0x1c] (index 7) of each of the 38 members. The +0xD24 sub-object (vtable 0x0268E184) is constructed but NOT reflected/registered | vt.py 0x026926B4; FUN_01042ba0 (part_00119.c:5428-5472); FUN_010473c0 (part_00119.c:9448-9496); FUN_01042f00 (part_00119.c:5490-5536); FUN_00a27530 (part_00067.c:173-178); FUN_009fba00 (part_00065.c:7528-7562) | VERIFIED-DECOMP |
| HUMAN-023 | Human slot [02] FUN_01042ba0 does not read member values itself: each `FUN_009fba00(member, descriptor)` bounds-checks a serializer object (in_ECX+0x14/+0x18, same layout FUN_005d4c60 uses), consumes 12 stream bytes (two dwords plus one skipped dword) and then dispatches through the member's vtable `*(*member + 0x08)` = member slot [02]; Ghidra does not recover the arguments of that indirect call, so what is proven is the dispatch target, not how the stream reaches the member | FUN_009fba00 (part_00065.c:7528-7562); FUN_01042ba0 (part_00119.c:5428-5472); FUN_005d4c60 (part_00021.c:5443-5454) | VERIFIED-DECOMP |
| | | | |

## Data layouts (evidence only)
| type | offset | field | size | write site | read site | grade |
|---|---|--:|---|---|---|---|
| DataBlock base (vtable 0x01E42D3C) | `+0x00` | vptr | 4 | FUN_0045da70 (part_00004.c:8556) | - | VERIFIED-DECOMP |
| DataBlock base | `+0x04` | u32 serialised | 4 | FUN_0045da70 = 0 (part_00004.c:8557); FUN_005d4c60 deserialises (part_00021.c:5452) | FUN_005b2db0 clone copies it (part_00020.c:124) | VERIFIED-DECOMP |
| `HumanSwimData` | `+0x08` | u32 serialised | 4 | FUN_011477d0 = 0 (part_00130.c:19938); FUN_01159510 deserialises (part_00131.c:11547) | FUN_0114d190 clone (part_00131.c:2110) | VERIFIED-DECOMP |
| `Human` (vtable 0x026926B4) | `+0xC30` | HumanSwimData, size 0x0C | 0x0C | FUN_011477d0 ctor call (byte decode at 0x010a03d7) | - | VERIFIED-DECOMP |
| `Human` | `+0xC50` | HumanCarriedBodyData | 8 | FUN_01699cd0 ctor call | - | VERIFIED-DECOMP |
| `Human` | `+0xC80` | HumanHidingDoorData | 8 | FUN_015c3b60 ctor call | - | VERIFIED-DECOMP |
| `Human` | `+0xC90` | HumanBehaviorTransitionData | 8 | FUN_011e8080 ctor call | - | VERIFIED-DECOMP |
| `Human` | `+0xC98` | HumanElevatorData | 8 | FUN_01b220d0 ctor call | - | VERIFIED-DECOMP |
| `Human` | `+0xCA8` | HumanShipCannonOfficerData | 8 | FUN_019a03a0 ctor call | - | VERIFIED-DECOMP |
| `Human` | `+0xCB8` | HumanShipSailingAssistantData | 8 | FUN_018e60a0 ctor call | - | VERIFIED-DECOMP |
| `Human` | `+0xCC0` | HumanShipLookOutData | 8 | FUN_01114600 ctor call | - | VERIFIED-DECOMP |
| `Human` | `+0xCD8` | HumanHangingData | 8 | FUN_0197a4f0 ctor call | - | VERIFIED-DECOMP |
| `Human` | `+0xCE8` | HumanShipRowBoatData | 8 | FUN_01a628a0 ctor call | - | VERIFIED-DECOMP |
| `Human` | `+0xD1C` | HumanHangRopeData | 8 | FUN_01468240 ctor call | - | VERIFIED-DECOMP |
| `Human` | `+0xCE0` | HumanSwivelGunData, size 8 | 8 | FUN_01afa010 ctor call (byte decode 0x010a0370, layout.tsv) | FUN_01042ba0 registers it with PTR_PTR_028A9080 (part_00119.c:5428-5472); FUN_010473c0 clones it (part_00119.c:9448-9496) | VERIFIED-DECOMP |
| `Human` | `+0xD24` | sub-object, vtable 0x0268E184 | >=4 | FUN_010a0370: in_ECX[0x349] = &PTR_FUN_0268e184 (part_00123.c:17770) | - (the only member of the 39 that FUN_01042ba0 does NOT register) | VERIFIED-DECOMP |
| `HumanSwivelGunData` | `+0x00` | vptr 0x0271B220 | 4 | FUN_01afa010 (part_00236.c:12531-12539) | - | VERIFIED-DECOMP |
| `HumanSwivelGunData` | `+0x04` | u32 serialised (base) | 4 | FUN_0045da70 = 0 (part_00004.c:8552-8560) | FUN_005d4c60 via slot [02] FUN_011145e0 (part_00021.c:5452) | VERIFIED-DECOMP |
| Human owner (vtable 0x026BC17C) | `+0x40` | Human * | 4 | FUN_013cae90 in_ECX[0x10] = Human* (part_00159.c:4234) | FUN_013c6700 dtor (part_00159.c:1627) | VERIFIED-DECOMP |
| `HumanFXPack` | `+0x08`..`+0x800` | 178 typed fields | 0x7F8 | FUN_0123b090 (part_00140.c:1834-2571) | FUN_0123c410 clone (part_00140.c:2599-2979) | VERIFIED-DECOMP |
| `HumanFXPack` | `+0x30` | class descriptor store | 4 | FUN_009f0ab0 (part_00064.c:16322) | - | VERIFIED-DECOMP | |

## Function naming map
| address | old name | new name | evidence |
|---|---|---|---|
| 0x010a0370 | FUN_010a0370 | `Human_Ctor` (vtable 0x026926B4) | writes 0x026926B4, builds 39 members (HUMAN-008) |
| 0x013cae90 | FUN_013cae90 | `HumanOwner_Ctor` (vtable 0x026BC17C) | alloc 0xD30 + store at +0x40 (HUMAN-007) |
| 0x013c6700 | FUN_013c6700 | `HumanOwner_Dtor` | deletes Human* at +0x40 (HUMAN-007) |
| 0x005d4c60 | FUN_005d4c60 | `DataBlock_DeserializeU32` | HUMAN-010 |
| 0x01159510 | FUN_01159510 | `HumanSwimData_Deserialize` | HUMAN-010 |
| 0x0114d190 | FUN_0114d190 | `HumanSwimData_Clone` | HUMAN-011 |
| 0x0123b090 | FUN_0123b090 | `HumanFXPack_RegisterFields` | HUMAN-015 |
| 0x0123c410 | FUN_0123c410 | `HumanFXPack_Clone` | HUMAN-015 |
| 0x01237520 | FUN_01237520 | `HumanFXPack_DestroyFields` | HUMAN-015 |
| 0x01236540 | FUN_01236540 | `HumanFXPack_Ctor` | HUMAN-016 |
| 0x01afa010 | FUN_01afa010 | `HumanSwivelGunData_Ctor` | HUMAN-019 |
| 0x01afbdb0 | FUN_01afbdb0 | `HumanSwivelGunData_CtorPtr` (same body, this as param_1) | HUMAN-019 |
| 0x01afbdd0 | FUN_01afbdd0 | `HumanSwivelGunData_DeleteDtor` | HUMAN-018/020 |
| 0x01afbe00 | FUN_01afbe00 | `HumanSwivelGunData_Clone` | HUMAN-019 |
| 0x01afbe60 | FUN_01afbe60 | `HumanSwivelGunSibling_Dtor` (installs 0x0271B240) | HUMAN-018 |
| 0x01042ba0 | FUN_01042ba0 | `Human_RegisterMembers` (slot [02], 38 members) | HUMAN-021/022/023 |
| 0x010473c0 | FUN_010473c0 | `Human_Clone` (slot [03]) | HUMAN-022 |
| 0x01042f00 | FUN_01042f00 | `Human_DestroyMembers` (slot [07]) | HUMAN-022 |
| 0x009fba00 | FUN_009fba00 | `Reflect_DeserializeMemberFromStream` | HUMAN-023 |
| 0x00a27530 | FUN_00a27530 | `Reflect_CloneMemberInto` (calls member slot [03]) | HUMAN-022 |
| 0x010a0530 | FUN_010a0530 | `Human_DeleteDtor` (slot [00]) | vt.py 0x026926B4 |
| 0x01a66ea0 | FUN_01a66ea0 | `TypeRegistry_RegisterAll` | HUMAN-013 |
| 0x01426100 | FUN_01426100 | `NoOp_Return` | HUMAN-012 |

## Class notes
> One `### Class <Name>` block per class, added as you finish it.
>
> TOOL CAVEAT (found wave 3, FIXED in wave 4): `vt.py` used to report `slots=0` for any vtable whose
> pointers are >= 0x1A39A00, because its `is_code()` compared an RVA against VAs and stopped at the
> on-disk `.text` end. `CORRECTIONS.md` C-002 rebased it by BASE; wave 4 re-ran
> `vt.py --class HumanSwivelGunData` and got a correct 27-slot upper bound with a +0x20 boundary
> candidate. `bf-coop/subsystem-re/tools/human_vt.py` (written in wave 3 as a workaround) is no longer
> needed; the claims in this journal that cite vt.py slot dumps were re-checked against the fixed tool
> and are unchanged.

### Class HumanElevatorData
Vtable 0x0271DCA0, 8 slots. Boundary proof: the ctor at part_00238.c:9291 and :9305 writes &PTR_FUN_0271dcc0 (=0x0271DCA0+0x20), so 0x0271DCC0 is a separate unregistered sibling class and not part of this table. Two ctors, FUN_01b220d0 (part_00238.c:5878-5886) and FUN_01b25070 (part_00238.c:8883-8889), each = FUN_0045da70() then write vtable -> no own fields, sizeof 8 (Human member at +0xC98, next member at +0xCA0). Slots: [00] FUN_01b25090 deleting dtor (vtable write + FUN_0045b060 base dtor + conditional FUN_00f177aa), [01] FUN_01243a70 (`ret 4`) , [02] FUN_011145e0 -> FUN_005d4c60 (base-only deserialise, no class-specific data), [03] FUN_01b250c0 clone = FUN_00a38120(PTR_DAT_02a81924, x) + FUN_005b2db0, [04] FUN_01243a70, [05] 0x01B220C0 = `A1 24 19 A8 02 C3` = mov eax,[0x02A81924]; ret (type-descriptor getter), [06] FUN_006c7780 (`33 C0 C3` return 0), [07] 0x006DDA60 = `E9 ..` jmp FUN_01426100 (empty return). Owner: Human ctor FUN_010a0370 embeds it at +0xC98.

### Class HumanFXPack
Vtable 0x026A4570, exactly 14 slots (slot [14] FUN_0123d790 installs &PTR_FUN_026a45a8 = 0x026A4570+0x38, part_00140.c:2998-3009 -> next table). Different family from the other 13: base ctor is FUN_0061fdc0 (not FUN_0045da70) and slot [01] is FUN_009f0ab0, which stores the class descriptor at [obj+0x30] and registers the string "ManagedObject" with hash 0xbb96607d (part_00064.c:16320-16332). Ctor FUN_01236540 (part_00139.c:24321-24512) = base + vtable + 5 member ctors FUN_007a0620 + ~200 member ctors FUN_014b5f30 (the decompiler unrolled the loop). Dtor FUN_01236d30 (part_00139.c:24517-24708) calls FUN_004d1590 ~200x then FUN_0079df70 5x and FUN_0061ec50. Slot map: [00] FUN_0123c3e0 deleting dtor -> FUN_01236d30, [01] FUN_009f0ab0 ManagedObject/descriptor init, [02] FUN_0123b090 registers 178 (offset, descriptor) field pairs at +0x08..+0x800 via FUN_0079be80 + FUN_009fbbe0, [03] FUN_0123c410 clone: alloc via FUN_00a38120(PTR_PTR_028f4b4c) then FUN_014e6c60 + 178x FUN_00a275a0 field copies, [04] ret4, [05] FUN_01236530 returns descriptor PTR_PTR_028f4b4c, [06] return 0, [07] FUN_01237520 destroys the 178 fields (178x FUN_00873fe0), [08][09][11] ret4, [10] FUN_0169eb60 (`return 0`), [12] FUN_006c7780 (`return 0`), [13] FUN_017591a0 (`return 1`). So HumanFXPack is a generated 0x804+ byte parameter pack with 178 reflected fields; it is NOT embedded in the Human ctor (no call to FUN_01236540 inside FUN_010a0370) -> loaded/owned elsewhere.

### Class HumanHangRopeData
Vtable 0x026C59F0, 8 slots (sibling 0x026C5A10 written by ctor at part_00166.c:3266/3282). Ctors FUN_01468240 (part_00166.c:630-638) and FUN_0146ae90 (part_00166.c:3169-3175): FUN_0045da70 + vtable, no own fields, sizeof 8 (Human +0xD1C, next member +0xD24). Slots: [00] FUN_0146aeb0 dtor, [01] ret4, [02] FUN_011145e0 base deserialise, [03] FUN_0146aee0 clone (PTR_DAT_0296f760), [04] ret4, [05] 0x01468230 = `mov eax,[0x0296F760]; ret` (note: this stub sits 0x10 bytes before the ctor and was merged into the previous function by Ghidra), [06] return 0, [07] jmp FUN_01426100. Owner: Human +0xD1C via FUN_010a0370.

### Class HumanHangingData
Vtable 0x02709A30, 8 slots (sibling 0x02709A50, ctor writes at part_00221.c:1335/1349). Ctors FUN_0197a4f0 (part_00220.c:23714-23722) and FUN_0197d070 (part_00221.c:993-999): FUN_0045da70 + vtable, no own fields, sizeof 8 (Human +0xCD8, next +0xCE0). Slots: [00] FUN_0197d090 dtor, [01] ret4, [02] FUN_011145e0 base deserialise, [03] FUN_0197d0c0 clone (PTR_DAT_02a42044), [04] ret4, [05] 0x0197A4E0 = `A1 44 20 A4 02 C3` (descriptor getter for 0x02A42044), [06] return 0, [07] jmp FUN_01426100. Owner: Human +0xCD8.

### Class HumanHidingDoorData
Vtable 0x026D8120, 8 slots (sibling 0x026D8140, ctor writes at part_00181.c:3397/3409 and part_00180.c:19214/19226). Ctors FUN_015c3b60 (part_00180.c:19182-19190) and FUN_015cad70 (part_00181.c:3353-3359): FUN_0045da70 + vtable, no own fields, sizeof 8 (Human +0xC80, next +0xC88). Slots: [00] FUN_015cad90 dtor, [01] ret4, [02] FUN_011145e0 base deserialise, [03] FUN_015cadc0 clone (PTR_DAT_029aa7dc), [04] ret4, [05] 0x015C3B50 = `mov eax,[0x029AA7DC]; ret`, [06] return 0, [07] jmp FUN_01426100. Owner: Human +0xC80.

### Class HumanShipCannonOfficerData
Vtable 0x0270C030, 8 slots (sibling 0x0270C050, written at part_00222.c:18230/18242 and part_00222.c:16618/16630). Ctors FUN_019a03a0 (part_00222.c:16586-16594) and FUN_019a2170 (part_00222.c:18186-18192): FUN_0045da70 + vtable, no own fields, sizeof 8 (Human +0xCA8, next +0xCB0). Slots: [00] FUN_019a2190 dtor, [01] ret4, [02] FUN_011145e0 base deserialise, [03] FUN_019a21c0 clone (PTR_DAT_02a4b714), [04] ret4, [05] 0x019A0390 = `mov eax,[0x02A4B714]; ret`, [06] return 0, [07] jmp FUN_01426100. Owner: Human +0xCA8.

### Class HumanShipLookOutData
Vtable 0x026964A0, 8 slots (sibling 0x026964C0, written at part_00128.c:6603/6615 and 9046/9058). Ctors FUN_01114600 (part_00128.c:6571-6579) and FUN_01116890 (part_00128.c:9002-9008): FUN_0045da70 + vtable, no own fields, sizeof 8 (Human +0xCC0, next +0xCC8). Slots: [00] FUN_011168b0 dtor, [01] ret4, [02] FUN_011145e0 base deserialise, [03] FUN_011168e0 clone (PTR_DAT_028c35a8), [04] ret4, [05] 0x011145F0 = `mov eax,[0x028C35A8]; ret`, [06] return 0, [07] jmp FUN_01426100. Owner: Human +0xCC0.

### Class HumanShipRowBoatData
Vtable 0x02718B10, 8 slots (sibling 0x02718B30, written at part_00232.c:6241 and 15834). Ctors FUN_01a628a0 (part_00232.c:4677-4685) and FUN_01a756e0 (part_00232.c:15019-15025): FUN_0045da70 + vtable, no own fields, sizeof 8 (Human +0xCE8, next +0xCF0). Slots: [00] FUN_01a75700 dtor, [01] ret4, [02] FUN_011145e0 base deserialise, [03] FUN_01a75730 clone (PTR_DAT_02a727a0), [04] ret4, [05] 0x01A62890 = `mov eax,[0x02A727A0]; ret`, [06] return 0, [07] jmp FUN_01426100. Owner: Human +0xCE8.

### Class HumanShipSailingAssistantData
Vtable 0x027021D0, 8 slots (boundary NOT proven: no function in the corpus writes 0x027021D0+0x20 = 0x027021F0, so the entries vt.py/human_vt.py show from [08] on cannot be attributed either way -- open question). Ctors FUN_018e60a0 (part_00214.c:13356-13364) and FUN_018ea870 (part_00214.c:16837-16843): FUN_0045da70 + vtable, no own fields, sizeof 8 (Human +0xCB8, next +0xCC0). Slots: [00] FUN_018ea890 dtor, [01] ret4, [02] FUN_011145e0 base deserialise, [03] FUN_018ea8c0 clone (PTR_DAT_02a24b28), [04] ret4, [05] 0x018E6090 = `mov eax,[0x02A24B28]; ret`, [06] return 0, [07] jmp FUN_01426100. Owner: Human +0xCB8.

### Class HumanSwimData
Vtable 0x02699BC0, 8 slots (sibling 0x02699BE0, written at part_00131.c:2351/2369; that sibling's dtor FUN_0114d5a0 calls base dtor FUN_01986dc0 and its deserialiser FUN_0114d510 reads 3 bytes into +0x60..+0x62, so it is a materially bigger, different type). Ctors FUN_011477d0 (part_00130.c:19932-19941) and FUN_0114d140 (part_00131.c:2073-2080): FUN_0045da70 + vtable + `in_ECX[2] = 0` -> own u32 at +0x08, sizeof 0x0C (Human +0xC30, next member +0xC3C). Slots: [00] FUN_0114d160 dtor, [01] ret4, [02] FUN_01159510 = FUN_005d4c60 (base u32 at +0x04) then a second u32 read from the stream into this+0x08 (part_00131.c:11541-11553) -> this is the only one of the ten that carries a serialised parameter of its own, [03] FUN_0114d190 clone: alloc via FUN_00a38120(PTR_PTR_028cc39c) + FUN_005b2db0 + copy +0x08 (part_00131.c:2101-2111), [04] ret4, [05] 0x011477C0 = `A1 9C C3 8C 02 C3` (descriptor 0x028CC39C), [06] return 0, [07] jmp FUN_01426100. Owner: Human +0xC30.


### Class HumanSwivelGunData
Vtable 0x0271B220, exactly 8 slots. Boundary PROVEN with the fixed vt.py: candidate +0x20 -> next table 0x0271B240, and slot 0 of that table FUN_01afbe60 writes &PTR_FUN_0271b240 then chains to FUN_01986dc0 (part_00236.c:14549-14561) - a different base dtor from FUN_0045b060 and the same family as the HumanSwimData sibling 0x02699BE0. The class has two ctors: FUN_01afa010 (part_00236.c:12531-12539, in_ECX context) and FUN_01afbdb0 (part_00236.c:14495-14501, this passed as param_1): both = FUN_0045da70() + write vtable -> no own fields, sizeof 8 (Human +0xCE0, next member +0xCE8). Dtors: FUN_01afa030 (part_00236.c:12544-12552, non-deleting: vtable + FUN_0045b060) and slot [00] FUN_01afbdd0 (part_00236.c:14506-14517, deleting: + FUN_00f177aa when param_1&1). Slots: [00] FUN_01afbdd0 dtor, [01] FUN_01243a70 (`ret` = C2 04 00 shared stub), [02] FUN_011145e0 -> FUN_005d4c60 (base u32 into +0x04, no class-specific data), [03] FUN_01afbe00 clone = FUN_00a38120(PTR_DAT_02a7accc) + FUN_005b2db0, [04] FUN_01243a70, [05] 0x01AFA000 = byte dump `A1 CC AC A7 02 C3` = mov eax,[0x02A7ACCC]; ret (descriptor getter, same pointer the clone passes), [06] FUN_006c7780 (`33 C0 C3` return 0), [07] 0x006DDA60 = `E9 9B 86 D4 00` -> 0x01426100 (empty return). Owner: the Human ctor FUN_010a0370 embeds it at Human+0xCE0 (data/human.layout.tsv), cross-confirmed by Human slot [02] FUN_01042ba0 registering +0xce0 with descriptor PTR_PTR_028a9080 and Human slot [03] FUN_010473c0 cloning it.

### Class HumanAssassinateAnimalExecutionActionMap
Registry vtable 0x0270B7D4 has 14 slots. vt.py reports slots=28 because the next 14 entries belong to a SEPARATE adjacent vtable 0x0270B80C (destructor FUN_0199b1c0 writes *ECX=&PTR_FUN_0270b80c, part_00222.c:12993); 0x38 bytes = exactly 14*4. Treat 0x0270B80C as an unregistered sibling class with identical layout (ctor FUN_0199c2e0, array dtor FUN_0198aab0 with its own type descriptors PTR_DAT_02a41e28 / PTR_PTR_02a41d0c). Ctor of the registered class: FUN_0199c290 (part_00222.c:13743-13765). Slot map (0x0270B7D4): [00] FUN_0199b160 dtor, [01] FUN_009f0ab0 type/ManagedObject registration (name string + hash 0xbb96607d), [02] FUN_0198aa00 destroys pointer array at this+0x10, u16 count this+0x16, stride 0x40, then destroys this+0x20, [03] FUN_019975f0 copy/assign of the same array+this+0x20 (FUN_00a275c0 memcpy stride 0x40), [04][08][09][11] FUN_01243a70 trivial, [05][07] not in corpus, [06][12] FUN_006c7780 trivial getter, [10][24] FUN_0169eb60 trivial, [13][27] FUN_017591a0 trivial. Fields seen: +0x00 vtable; +0x10 ptr / +0x14 bitfield (bit15 = do-not-free/ownership) / +0x16 u16 count / elements 0x40 bytes; +0x20 dword set to 0xFFFFFFFF in ctor; +0x30..+0x3F, +0x40..+0x4F two 16-byte blocks and +0x50 u16 all zeroed in ctor. The 0x40-byte element contents were NOT read -> unknown.

### Class HumanBehaviorTransitionData
Registry vtable 0x026A09B0, real slot count 8 (vt.py printed 43 = this vtable + 5 following 8-slot vtables at 0x026A09D0, 0x026A09F0, ...; confirmed because FUN_011ebe40 writes &PTR_FUN_026a09d0, part_00137.c:2218, and 0x026A09D0-0x026A09B0=0x20=8*4). Ctor: FUN_011e8080 (part_00136.c:27805-27813) = FUN_0045da70() + write vtable, no derived fields. Base ctor FUN_0045da70 (part_00004.c:8552-8560) writes vtable 0x01E42D3C and zeroes one dword at +0x04. So own layout = +0x00 vtable, +0x04 dword (base), nothing else written by the class. Slot map: [00] FUN_011ebdc0 deleting dtor, [01] FUN_01243a70 empty stub, [02] FUN_011145e0 tail-call to FUN_005d4c60 (forwarding stub), [03] FUN_011ebdf0 allocates a new instance via FUN_00a38120(PTR_DAT_028e3c64,param_1) and copy-inits with FUN_005b2db0 -> clone/copy helper, [04] empty, [05] not in corpus, [06] FUN_006c7780 trivial getter, [07] not in corpus. There is also a plain non-deleting dtor FUN_011e80a0 at part_00136.c:27818. Note: this class holds NO transition parameters itself; the data must live in the base or be read through the type descriptor PTR_DAT_028e3c64 (not decoded).
WAVE-3 CORRECTION: slots [05] and [07] are not missing - [05] is 0x011E8070, a 6-byte `A1 imm32 C3` returning the descriptor [0x028E3C64] (the same pointer the clone passes to the allocator), and [07] is 0x006DDA60, `E9 rel32` jmp to FUN_01426100 (empty). See HUMAN-011/HUMAN-012.

### Class HumanCarriedBodyData
vt.py reports 200 slots for 0x026E3120; only the first 8 are this class's own entries (ctor and both dtors write exactly 0x026E3120). Ctor FUN_0169ee60 (part_00190.c:2614-2620) and second ctor FUN_01699cd0 (part_00189.c:19029-19037) both = FUN_0045da70() then *this = &PTR_FUN_026e3120 -> identical to HumanBehaviorTransitionData's shape and NO own fields initialised. Base ctor FUN_0045da70 (part_00004.c:8552-8560) writes vtable 0x01E42D3C and +0x04 = 0. Dtors: FUN_0169ee80 (part_00190.c:2623-2636, deleting) and FUN_01699cf0 (part_00189.c:19040-19050, non-deleting). Slot map [00..07]: [00] dtor FUN_0169ee80, [01] FUN_01243a70 empty, [02] FUN_011145e0 fwd->FUN_005d4c60, [03] FUN_0169eeb0 clone/alloc via FUN_00a38120(PTR_DAT_029c8ebc)+FUN_005b2db0, [04] empty, [05] 0x01699CC0 not in corpus, [06] FUN_006c7780 trivial, [07] 0x006DDA60 not in corpus. From index [08] on the dump is contiguous .rdata, NOT this class: [08] is 0x0169EB60 = 'return 0' bodied FUN_0169eb60 (part_00190.c:2396-2400) and [09..199] are all 0x00F17A13 (not a function start). The table at 0x026E3140 (index [08]) is referenced exactly once in the corpus, as a VALUE stored into a field: in_ECX[0x43] = &PTR_FUN_026e3140 (part_00193.c:20930, i.e. offset 0x10C of an unnamed owner) -> it is an embedded sub-object's vtable, a different type. Slot count boundary = 8 slots pending allocation-size confirmation (open question).
WAVE-3 CORRECTION: [05] = 0x01699CC0 is a 6-byte `A1 imm32 C3` returning the descriptor [0x029C8EBC] (the same pointer the clone passes to FUN_00a38120), and [07] = 0x006DDA60 is `E9 rel32` jmp to FUN_01426100 (empty). Slot count is now confirmed at 8 by the Human member layout: the next member starts at Human+0xC58 (size 8).

## Open questions / next probes
- [x] `HumanSwivelGunData` (0x0271B220) - DONE wave 4, see HUMAN-018..021 and the class block.
- [ ] Who consumes the serialised u32 at `+0x04` of each small block after slot [02] fills it? The
  Human-side machinery only deserialises/clones/destroys (HUMAN-022/023). Next: search the corpus for
  reads of `[human+0xCE0]`, `[human+0xC30]` etc. where the base register is the Human pointer taken
  from `[owner+0x40]`; a simple `+ 0xce0` text search is useless (16 unrelated hits, none on a Human -
  the one in FUN_01b1ce50 at part_00238.c:1470 belongs to an object with fields up to +0x11ED, i.e.
  NOT Human's 0xD30). Better: breakpoint on the block descriptor 0x02A7ACCC and record the reader.
- [ ] Does the descriptor run 0x028A9008..0x028A909C (38 pointers, HUMAN-022) map 1:1 onto the type
  descriptors registered by FUN_01a66ea0 (HUMAN-013)? The block classes report their `[05]` globals
  (e.g. 0x02A7ACCC for SwivelGun); dereferencing 0x028A9080 and comparing would settle whether the
  Human's member descriptors ARE those globals or a second layer. Next: read the 38 dwords at
  0x028A9008 with a static PE read and compare with the [05] values in the class blocks.
- [ ] What class owns vtable 0x026BC17C (the Human holder)? Owner ctor FUN_013cae90 / dtor FUN_013c6700 are unregistered. Next: `py "bf-coop\tools\gamedb.py" callers FUN_013cd760` and walk up; also grep the corpus for `PTR_FUN_026bc17c` (2 hits, part_00159.c:1628 and :4146 only) and for the vtable in the .rdata registry run in FUN_01a66ea0.
- [ ] HumanShipSailingAssistantData boundary: no writer of 0x027021F0 exists in the corpus, so slots >= [08] of its dump are unattributed. Next: `py "bf-coop\tools\gamedb.py" func 0x01a1dec0` and check whether it is a function start; check the .rdata dwords at 0x027021F0 for a GETGLOBAL-style 6-byte stub.
- [ ] The `(undefined4 *param_1)` ctor variant of every small block (e.g. FUN_015cad70, FUN_0197d070, FUN_019a2170, FUN_01116890, FUN_01a756e0, FUN_018ea870, FUN_0146ae90, FUN_0114d140) has zero recorded call edges - dead duplicate or a second embedder not yet found. Next: `py "bf-coop\subsystem-re\tools\dbq.py" sql` on the edges table for these names, then byte-scan for direct `E8` calls to them.
- [ ] HumanFXPack's owner: nothing in FUN_010a0370 constructs it and its ctor FUN_01236540's only caller is FUN_0123c3d0 (a 1-line thunk, part_00140.c). Next: `py "bf-coop\tools\gamedb.py" callers FUN_0123c3d0`.

## Verification log
| when | what was checked | tool | result |
|---|---|---|---|
| 2026-10-27 | vt.py returns slots=0 for 0x0271DCA0 although the table is populated | `py tools/vt.py 0x0271DCA0` vs `py -c` PE dword read | vt.py's is_code() stops at .text end 0x1A39A00; slot 0 is 0x01B25090. Wrote tools/human_vt.py (never stops early, classifies GETGLOBAL stubs) |
| 2026-10-27 | boundary of each small vtable | grep PTR_FUN_<vt+0x20> in sp_src | a ctor writes vt+0x20 for Elevator, HangRope, Hanging, HidingDoor, CannonOfficer, LookOut, RowBoat, Swim -> 8 slots; SailingAssistant not found (open question) |
| 2026-10-27 | Human member offsets | byte decode 0x010A0370..0x010A0540 (`lea ecx,[esi+imm]` + `E8 rel32`) | 39 call sites, all rel32 resolve to known FUN_ starts (self-validating); offsets +0x04..+0xD24 |
| 2026-10-27 | Human allocation size | FUN_013cae90 decompile | FUN_00a085b0(0xd30,0x10) + FUN_004061f0(0xd30,0x10) then FUN_010a0370 -> 0xD30 |
| 2026-10-27 | stub bodies | `py -c` PE byte read at 0x006C7780 / 0x006DDA60 / 0x01243A70 / 0x01699CC0 / 0x011E8070 | `33 C0 C3`; `E9 rel32`->FUN_01426100; `C2 04 00`; `A1 ../C3` getters - all match claims |
| 2026-10-27 | FXPack field count | regex over FUN_0123b090 / FUN_0123c410 / FUN_01237520 bodies | 178 registrations, 178 clone copies, 178 dtor calls; offsets +0x08..+0x800 |
| 2026-10-27 | enclosing function of a source line (index has no line->func CLI) | new tool tools/dbq.py (line / SELECT-only sql against index.sqlite, read-only) | FUN_01a66ea0 found as the owner of the 4172-entry descriptor array |
| 2026-10-27 | vt.py after CORRECTIONS.md C-002 (`is_code` rebased by BASE) on 0x0271B220 | `py tools/vt.py --class HumanSwivelGunData` | slots=27 upper bound, boundary candidate +0x20 -> 0x0271B240; [00][01][02][03][04][06] resolved, [05]/[07] gap entries (verified by PE byte read). Old human_vt.py workaround no longer needed |
| 2026-10-27 | Human's own vtable length | `py tools/vt.py` 0x026926B4 | 8 slots then ASCII bytes 0x00650073 etc. -> the 8-slot type-registered shape, not a long API |
| 2026-10-27 | 39-member layout table cross-check | decompile FUN_01042ba0 / FUN_010473c0 / FUN_01042f00 | each lists 38 offsets in the same order as data/human.layout.tsv (+0xD24 omitted); 0xCE0 row = HumanSwivelGunData |
| 2026-10-27 | the 38-offset claim, checked mechanically instead of by eye | py -c regex diff of part_00119.c line ranges 5428-5472 / 9448-9496 / 5490-5536 vs the layout tsv | 38 / 38 / 38 offsets, all three sets equal, `sorted(reg) == sorted(layout minus 0xD24)` True, no duplicates, tsv has 39 rows -> the table above is confirmed |
| 2026-10-27 | py launcher failed transiently mid-run (`py.exe failed to run: disk or diskette cannot be accessed`) | `py -c "print(1+1)"` then `re_subsystem.py setstatus human "done 2026-10-27"` | every py invocation failed for several minutes, so journal + data edits were finished with the file tools; py then recovered and setstatus ran, reporting `STATUS already "done 2026-10-27"` (the line had been set by hand to the same value) |
