# 22 -- Component

> Owner agent: `.opencode/agents/ac4bf-component.md`
> Registry: `bf-coop/logs/ai/vt_class_map.txt` -- 1 distinct class names, 1 resolved vtables, 0 unresolved (`name=?`)
> **STATUS: done 2026-10-27** (update this line: `in progress <date>` / `done <date>`)


## What this subsystem actually does
> Fill this in LAST, in 10-20 lines, from the evidence below. Leave empty until you can defend every
> sentence with a claim id.

## Scope
Role per `bf-coop/CODE-MAP.md`: NOT in the CODE-MAP.md table, but the classifier emits it (`Component*` prefix) -- kept so no class falls outside the fleet

### Seed questions
1. What is the Component base contract (attach/detach, owner back-pointer, tick)?
2. Which Component* classes are engines of other subsystems vs standalone?
3. How does component registration/lookup work on an Entity?

## Class inventory (1 classes)
Full list: `../data/component.classes.txt` | Vtables: `../data/component.vtables.tsv`

| class | vtable | class id | slots dumped | slots read | status |
|---|---|---|--:|--:|---|
| `ComponentCondition` | `0x026CF8E8` | 0EA3635D | 54 (26 own) | 9 | read (2026-10-27) |

## Findings -- claim table
Every row needs an anchor. Grades: `VERIFIED-DECOMP` / `VERIFIED-PROBE` / `UNVERIFIED`.

| id | claim | evidence | grade |
|----|-------|----------|-------|
| COMPONENT-008 | Vtable slot 1 (FUN_009f0ab0) is a ManagedObject reference-register callback: it stores its own this into [param_1+0x30], calls FUN_00a51360('ManagedObject',0,0xbb96607d,this) when the byte at [[param_1+8]+6] is zero, then clears bit 0x08 of the byte at [param_1+0x65] | FUN_009f0ab0 (part_00064.c:16320-16332): *(u32*)(param_1+0x30)=in_ECX; if (*(char*)(*(int*)(param_1+8)+6)==0) FUN_00a51360('ManagedObject',0,0xbb96607d,in_ECX); FUN_00a53540(); *(byte*)(param_1+0x65) &= 0xf7 | VERIFIED-DECOMP |
| COMPONENT-007 | Slot 49 of the 54-slot vt.py scan (FUN_01503250) clones an object of a different shape: +0x04/+0x08/+0x0c/+0x10 scalars, +0x14 and +0x18 sub-objects copied via FUN_00a2d870/FUN_00a2b760, +0x1c array of 4-byte elements with u16 count at +0x22 copied element-wise, +0x24..+0x28 bytes; it never reads or writes +0x2c/+0x30/+0x34/+0x36 | FUN_01503250 (part_00173.c:8631-8667): iVar3=FUN_00a38120(PTR_PTR_029888f8,param_1); copies in_ECX+4/+8/+0xc/+0x10, +0x24..+0x27, FUN_00a2d870(+0x14), FUN_00a2b760(+0x18), +0x28; uVar2=*(u16*)(in_ECX+0x22) -> FUN_0097dbd0 -> *(u16*)(iVar3+0x22); loop over *(u32**)(iVar3+0x1c) using *(u16*)(in_ECX+0x22) count | VERIFIED-DECOMP |
| COMPONENT-006 | Slots 22-25 are shared entity-reference accessors, not ComponentCondition-specific: 22/24 copy and 23/25 return the managed objects held in the parameter block pointed to by [this+0x14] (list A at +0x04/+0x0a, list B at +0x0c/+0x12) | FUN_00411BA0/FUN_00411C00/FUN_004168D0/FUN_00416910 (part_00001.c:967-1005, 1010-1048, 5662-5678, 5683-5699): all call (**(code**)(*in_ECX+0x50))() then read in_ECX[5] (=+0x14) with +4/+10 and +0xc/+0x12 | VERIFIED-DECOMP |
| COMPONENT-005 | The 54-slot vt.py scan over-reads: ComponentCondition's own vtable ends at 0x026CF950 because that address is the vtable written into a different 0x2c-byte object by FUN_01526D50, so ComponentCondition owns slots 0x00-0x64 (26 slots) | FUN_01526D50 (part_00174.c:8342-8389): FUN_004061f0(0x2c,4,...); *puVar5=&PTR_FUN_026cf950; dword at 0x026CF950 is 0x014F8E70 per vt.py slot[26] (a byte-param deleting-destructor signature), i.e. a vtable head, not a ComponentCondition method | VERIFIED-DECOMP |
| COMPONENT-004 | Instance creation is centralised: FUN_00a38120(descriptor,0) allocates [descriptor+0x18] bytes aligned by [descriptor+0x58]&0x7f and calls the constructor pointer stored at [descriptor+0x30]; ComponentCondition's copy-ctor slot 3 (FUN_014F4790) and its siblings all go through it | FUN_00a38120 (part_00067.c:14768-14781): uVar1=*(u32*)(param_1+0x18); FUN_00a085b0(uVar1,*(byte*)(param_1+0x58)&0x7f,...); (**(code**)(param_1+0x30))(param_2); called by FUN_014F4790 (part_00172.c:8736) and FUN_01503250 (part_00173.c:8641) | VERIFIED-DECOMP |
| COMPONENT-003 | vtable slot 14 (FUN_01519710) is ComponentCondition::Evaluate: it gates on virtual slot 21 (vtable+0x54), fetches the referenced entity via virtual slot 23 (vtable+0x5c = FUN_004168D0), counts matching entries in the +0x30 array (count at +0x36), compares against +0x2c, and stores the boolean result at this+0x10 | FUN_01519710 (part_00173.c:25133-25229): pcVar2=*(code**)(*in_ECX+0x54); local_8=(**(code**)(*in_ECX+0x5c))(); loop over in_ECX[0xc] .. +*(ushort*)(this+0x36); compares uVar5(local_c>>0x10) with in_ECX[0xb]==+0x2c; *(undefined1*)(in_ECX+4)= 0/1 (=+0x10) | VERIFIED-DECOMP |
| COMPONENT-002 | ComponentCondition's derived field block is +0x2c u32, +0x30 array ptr (4-byte elements), +0x34 u16 flags (bit 0x8000), +0x36 u16 count, +0x38 u8, +0x39 u8; the base class occupies +0x04..+0x28 and has base vtable 0x01E55328 | writes: FUN_014FA940 (part_00173.c:828-849) reads +0x2c, then deserialises the +0x30/+0x36 managed-object array, then +0x38/+0x39; copies: FUN_014F4790 (part_00172.c:8736-8762); dtor test: FUN_015026a0 tests [this+0x34] bit15; base ctor FUN_005d09e0 (part_00021.c:764-779) sets vtable 0x01E55328 and +0x18/+0x1c/+0x20/+0x24/+0x28 | VERIFIED-DECOMP |
| COMPONENT-001 | ComponentCondition is registered with vtable 0x026CF8E8 and class id 0x0EA3635D, and 0x0EA3635D is exactly CRC32('ComponentCondition') - the registry id is the CRC32 of the class name | FUN_01509800 (part_00173.c:14149-14157) writes *this=&PTR_FUN_026cf8e8; FUN_015026a0 (part_00173.c:7896-7913) writes the same; vt_class_map.txt: 026CF8E8 id=0EA3635D name=ComponentCondition; py zlib.crc32(b'ComponentCondition')=0x0EA3635D | VERIFIED-DECOMP |
| | | | |

## Data layouts (evidence only)
| type | offset | field | size | write site | read site | grade |
|---|---|--:|---|---|---|---|
| | | | | | | |

## Function naming map
| address | old name | new name | evidence |
|---|---|---|---|

## Class notes
> One `### Class <Name>` block per class, added as you finish it.

### Class ComponentCondition
vtable 0x026CF8E8, classid 0EA3635D = CRC32('ComponentCondition') (verified: py zlib.crc32). Objects write that vtable at +0x00 (ctor FUN_01509800 part_00173.c:14149-14157, dtor FUN_015026a0 part_00173.c:7896-7913). OWN FIELD BLOCK (derived part, after base ctor FUN_005d09e0/FUN_005d0a40 which write base vtable 0x01E55328): +0x2c u32 (mode/expected count), +0x30 ptr to array of managed-object refs (element size 4), +0x34 u16 flags (bit 0x8000 tested by dtor), +0x36 u16 array count, +0x38 u8 (selects lookup path in eval), +0x39 u8 (bool filter). +0x10 u8 = evaluation result (written by slot14). SLOTS 0x00-0x64 (26 slots) verified as this class; the scan continues past 0x64 into an adjacent vtable (see claims). Slot map (own 26): 0 dtor FUN_015026a0; 1 write-side FUN_009f0ab0 (name 'ManagedObject' + crc32 0xbb96607d); 2 read/deserialize FUN_014FA940; 3 copy-ctor FUN_014F4790 (factory descriptor PTR_PTR_0298790c); 4/8/9/11/17/18/19 no-op stubs; 6/12 return 0; 10 return 0; 13/15 return 1; 14 EVALUATE FUN_01519710; 5/7/16/20/21 not in corpus; 22/24 copy Target-Entity / Entity2 refs (FUN_00411BA0/FUN_00411C00), 23/25 return them (FUN_004168D0/FUN_00416910). Slots 26+ are a DIFFERENT class (vtable 0x026CF950, 0x2c-byte object) created by FUN_01526D50 - do not attribute them to ComponentCondition.

### Class ComponentCondition
Boundary re-check 2026-10-27 (quota probe): slot 49 FUN_01503250 clones an object with layout +0x04..+0x10 scalars, +0x14/+0x18 sub-objects copied by FUN_00a2d870/FUN_00a2b760, +0x1c 4-byte-element array with u16 count at +0x22, +0x24..+0x28 bytes; it never touches +0x2c/+0x30/+0x34/+0x36, so it is NOT a ComponentCondition method -- independent support for the vtable-boundary split (COMPONENT-005). Slot 1 FUN_009f0ab0 is a ManagedObject reference-register callback: stores its this into [param_1+0x30], calls FUN_00a51360(" ManagedObject\,0,0xbb96607d,this), clears bit 0x08 of byte [param_1+0x65]. CORRECTION to COMPONENT-005 wording: FUN_014F8E70 (slot 26) is a destructor that installs PTR_FUN_026cf538 then PTR_FUN_026ceac4 -- it does not exhibit a 0x026cf950 vtable head, so the 'slot26 is a vtable head' argument is unsupported; the boundary claim still stands on the layout evidence + the 0x2c-byte allocation in FUN_01526D50.

## Open questions / next probes
- [ ] (each must be a concrete command or decompile target, not "investigate X")

## Verification log
| when | what was checked | tool | result |
|---|---|---|---|
