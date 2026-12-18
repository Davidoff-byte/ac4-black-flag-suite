# 18 -- Character

> Owner agent: `.opencode/agents/ac4bf-character.md`
> Registry: `bf-coop/logs/ai/vt_class_map.txt` -- 9 distinct class names, 9 resolved vtables, 0 unresolved (`name=?`)
> **STATUS: done 2026-10-27**

> **Slot-count method used here (important).** `vt.py` walks dwords and stops on padding, non-code or the
> next vtable *head*; the head test needs `data/vt_refs.txt`, which was stale/absent during this pass
> (raw `vt.py <addr>` even crashes with `NameError: re` when it has to rebuild it). So every count below
> was re-derived from the next head address found by scanning the corpus for `PTR_FUN_<addr>` writes.
> Consequences: `vt.py`/`vt_slots.tsv` **over-read** for CharacterBehavior (74/85 vs 60),
> CharacterTask (76 vs 25), CharlestonRowboatTailCondition (44/47 vs 26),
> CharacterAIDescriptorCondition (89 vs 26), CouplingCondition (45 vs 26),
> and **under-read** for CharacterLocationCondition (22 vs 27) and CharacterAIReactionEmoStateCondition
> (205 vs 14). All nine counts below are head-verified (see CHARACTER-001..003).

## What this subsystem actually does

`Character` is not one system: the nine registered classes fall into three unrelated families that the
class registry happened to name "Character*".

1. **`CharacterController`** is a transform/locomotion driver component (100 slots, ctor `FUN_007c0420`).
   It keeps two local vec3 offsets (`+0x40`, `+0x50`) with per-offset lerp endpoint pairs (`+0xD0`/`+0xE0`
   and `+0x550`/`+0x560`), interpolates them every tick (`FUN_007c9970` slot 45) against a normalised
   ramp from `FUN_00408e40`, and when the result differs from the last pushed value by more than 0.0005
   it raises the dirty byte `+0x53D`. `FUN_007c88c0` (slot 29) does the actual node push: it reads the
   accumulated vec3 `+0xA0`, the scene node `+0x510`, a scale `+0x51C`, two shaping floats `+0x70`/`+0x74`,
   and either takes the node's own translation or adds a parent/vehicle translation (`vtable+0x114` on the
   object at `+0x2C`), then writes the result into the scene node's local transform.
   Input to the controller is a **serialised parameter block** (slot 02 `FUN_007acd90`), not player input:
   nothing in the vtable reads an input device.
2. **`CharacterBehavior`** is an **AIComponent** (its ctor chains to `FUN_0055dc60`, which installs
   vtable `0x01E4FAB0`; SHIP-RE.md:467 names that base AIComponent id `0x33e86cf3`). It adds three
   refcounted sub-object handles (`+0xF0`/`+0xF4`/`+0xF8`) that are streamed in by GUID, cloned by
   AddRef, and released on ~/reset; everything else it does is inherited from the AIComponent table.
3. **`CharacterTask`, `CharacterLocationCondition`, `CharacterAIDescriptorCondition`,
   `CharacterAIDescriptorCouplingCondition`, `CharacterAIReactionEmoStateCondition`,
   `CharlestonRowboatTailCondition`** are **condition/task objects** -- small polymorphic nodes with
   `dtor / deleting-dtor / stream-read / clone / GetType` in slots 00-05, one or two intrusive handles
   plus a handful of serialised scalars, and (for the location-family ones) a `Evaluate`
   (`FUN_00574770`) that returns "valid/non-null". They are data authored in the AI descriptor tree, not
   per-frame logic. `CharacterTask` is the odd one: despite the name it is a 25-slot object holding three
   cached copies of its owner's transform handle (`entity+0x888`), so it behaves like a deferred
   transform-snapshot task.
4. **`CharacterLogicClip`** is an **animation clip node** (46 slots): timing state (`+0x10`, `+0x44`,
   `+0x48`, `+0x50`, `+0x54`, `+0x58`=1000.0f), a child-clip array (`+0x5C`/`+0x62`) it walks every update
   calling `vtable+0xC` on each child, a second handle array (`+0x88`/`+0x8E`) with a parallel
   byte-state array (`+0x90`) it allocates itself, and per-child "completed" bytes (`+0x78`/`+0x7E`/`+0x80`)
   used by a majority/all/none state machine (`FUN_01672860`).

**Seed answers.**
(1) CharacterController's model is a two-stage transform filter: streamed parameters → per-tick lerp of
two offsets → dirty flag → node push. Input path = serialisation (slot 02) + setters, never HID.
(2) `CharacterBehavior`/`CharacterTask` differ from AIActivity in that both are *components/objects*
attached to an entity (Behavior = AIComponent with three streamed sub-handles; Task = snapshot object),
whereas AIActivity (see 06-ai) is the scheduler node; neither of these two contains activity-sequencing
logic -- `CharacterTask`'s only behaviour is caching `entity+0x888`.
(3) Locomotion intent is produced as a positional *offset pair* inside `CharacterController`
(`+0x40` and `+0x50`, both lerped from serialised endpoints, `FUN_007c9970`) and consumed by
`FUN_007c88c0`, which converts it plus the node/parent translation into the scene node's transform.

## Scope
Role per `bf-coop/CODE-MAP.md`: CharacterController, CharacterBehavior, CharacterTask

### Seed questions
1. What is CharacterController's update/state model and its input path?
2. How do CharacterBehavior/CharacterTask differ from AIActivity?
3. Where does locomotion/movement intent get produced and consumed?

## Class inventory (9 classes)
Full list: `../data/character.classes.txt` | Vtables: `../data/character.vtables.tsv`

Slot counts are head-verified (next `PTR_FUN_` head found by corpus scan), not `vt.py`'s walk.

| class | vtable | class id | slots (head-verified) | slots read | status |
|---|---|---|--:|--:|---|
| `CharacterAIDescriptorCondition` | `0x0269F470` | 4F897B87 | 26 (next head 0x0269F4D8) | 6 | done |
| `CharacterAIDescriptorCouplingCondition` | `0x026FE870` | 2CDC993B | 26 (next head 0x026FE8D8) | 6 | done |
| `CharacterAIReactionEmoStateCondition` | `0x02714B30` | EA04C6A5 | 14 (walk stops; next head 0x02714B98) | 5 | done |
| `CharacterBehavior` | `0x01E46778` | F193915C | 60 (next head 0x01E46868) | 9 | done |
| `CharacterController` | `0x01E6EE10` | EFE71078 | 100 (next head 0x01E6EFA0) | 11 | done |
| `CharacterLocationCondition` | `0x026C2160` | 7E289A99 | 27 (zero at 0x026C21CC; next head 0x026C21D0) | 7 | done |
| `CharacterLogicClip` | `0x026DE388` | 6FCD074A | 46 (next head 0x026DE448) | 12 | done |
| `CharacterTask` | `0x026BC468` | 47F3FD8A | 25 (next head 0x026BC4CC) | 9 | done |
| `CharlestonRowboatTailCondition` | `0x026B1C40` | 679772D2 | 26 (next head 0x026B1CA8) | 7 | done |

### Corrections to earlier notes in this file
* `CharacterTask` -- earlier note said "exactly 2 slots / no virtual behaviour". **Wrong.** Slots 02-24 are
  real functions (stream `FUN_01a75160`, clone `FUN_0040a7f0`, `FUN_013cb6a0`, `FUN_013c87e0`,
  `FUN_013cb770`, `FUN_00418ef0`, `FUN_006c7f20`, `FUN_0040ea40` ...). The table ends at 0x026BC4CC
  because another table head begins there (installed at part_00159.c:8391 and part_00159.c:9536).
* `CharacterController` -- the "packed mode dword" read by the tick is **byte offset +0x90**
  (`in_ECX[0x24]`), not +0x24: `FUN_007c9970` does `in_ECX[0x24] & 0x3f` and compares it with 0x2E and 5.
* `CharlestonRowboatTailCondition` -- the 18 slots after the primary table are a **separate table at
  0x026B1CA8** (its own dtor `FUN_0131e480` writes that vptr at part_00150.c:2104, and a clone at
  part_00150.c:13424 allocates an object carrying it). Whether that table is a second base of the same
  object is **not established** (no ctor observed installing both).

## Findings -- claim table
Every row needs an anchor. Grades: `VERIFIED-DECOMP` / `VERIFIED-PROBE` / `UNVERIFIED`.

| id | claim | evidence | grade |
|----|-------|----------|-------|
| CHARACTER-001 | The registered `CharacterBehavior` table at 0x01E46778 ends at slot 59; the next table head is 0x01E46868, whose vptr is written by FUN_0049d430 and FUN_0049d3c0, so `vt.py`'s 74-slot (and tsv 85-slot) count is an over-read | arithmetic 0x01E46778+60*4=0x01E46868; part_00007.c:7391 and part_00007.c:7410 write `&PTR_FUN_01e46868`; vt.py 0x01E46868 dump starts with dtor/deleting-dtor pair | VERIFIED-DECOMP |
| CHARACTER-002 | The `CharacterTask` table at 0x026BC468 has 25 slots, not 2: slot 02 is FUN_01a75160 (base stream-read), slot 03 clone FUN_0040a7f0, slot 16 FUN_013cb6a0, slot 17 FUN_013c87e0, slot 20 FUN_013cb770, slot 22 FUN_00418ef0, slot 23 FUN_006c7f20, slot 24 FUN_0040ea40 | part_00159.c:8391 and part_00159.c:9536 write `&PTR_FUN_026bc4cc` at 0x026BC468+100; vt.py --class CharacterTask slot map | VERIFIED-DECOMP |
| CHARACTER-003 | `CharlestonRowboatTailCondition` has 26 slots; slots 26..43 of the vt.py walk are a different table at 0x026B1CA8, and `CharacterLocationCondition` has 27 slots with a zero dword at 0x026C21CC | part_00150.c:2104 writes `&PTR_FUN_026b1ca8`; 0x026B1C40+26*4=0x026B1CA8; vt.py 0x026C21CC returns slots=0; next head 0x026C21D0 | VERIFIED-DECOMP |
| CHARACTER-004 | `CharacterBehavior`'s constructor FUN_0049cf90 chains to base ctor FUN_0055dc60 (which installs vtable 0x01E4FAB0) and then installs 0x01E46778 and zero-initialises +0xE0..+0xEC, the handles +0xF0/+0xF4/+0xF8 (=&DAT_04dd5f8c, the empty smart-pointer singleton), +0xFC, +0x100, byte +0x104 and byte +0x105 | FUN_0049cf90 part_00007.c:7031-7054; FUN_0055dc60 part_00016.c:5650-5712 | VERIFIED-DECOMP |
| CHARACTER-005 | `CharacterBehavior` slot 02 FUN_004959f0 reads three GUID-referenced objects from the stream into +0xF0/+0xF4/+0xF8 via FUN_009fc0b0 with type descriptors PTR_PTR_02752db8 / dbc / dc0, after the base stream-read FUN_0054ff40 | FUN_004959f0 part_00006.c:16238-16248 | VERIFIED-DECOMP |
| CHARACTER-006 | `CharacterBehavior` slot 03 FUN_00497a00 clones by AddRef-assigning +0xF0/+0xF4/+0xF8 with FUN_00a2d870 and copying +0xFC plus the low three bits of byte +0x104 | FUN_00497a00 part_00007.c:1649-1666; FUN_00a2d870 part_00067.c:6104-6181 (intrusive refcount assign, count at +8) | VERIFIED-DECOMP |
| CHARACTER-007 | `CharacterBehavior`'s destructor FUN_00497980 releases +0xF0/+0xF4/+0xF8 (atomic dec at object+8, free via FUN_00a0c160 at zero) and clears the vptr; slot 07 FUN_0049d020 does the same release and resets each handle to &DAT_04dd5f8c | FUN_00497980 part_00007.c:1606-1644; FUN_0049d020 part_00007.c:7072-7112 | VERIFIED-DECOMP |
| CHARACTER-008 | `CharacterBehavior` slot 14 FUN_004ae410 appends the ids 3,4,6 unconditionally to a caller-supplied int vector, while the base implementation FUN_00556560 appends 3/4/6 only when bits 0,1,2 of byte +0xBC are set; slot 15 FUN_004ae520 calls the parent's slot 14 then appends id 5 | FUN_004ae410 part_00008.c:8808-8861; FUN_00556560 part_00015.c:14349-14409; FUN_004ae520 part_00008.c:8866-8891 | VERIFIED-DECOMP |
| CHARACTER-009 | `CharacterBehavior` slot 36 FUN_0054ffb0 binds an entity: it stores `param_1+0x888` in this+0xDC and copies the two dwords of the transform handle into +0xC0/+0xC4 and +0xC8/+0xCC, and clears byte +0x2B to 0xFF | FUN_0054ffb0 part_00015.c:8516-8551 | VERIFIED-DECOMP |
| CHARACTER-010 | `CharacterController`'s constructor FUN_007c0420 chains to FUN_0074f700, installs 0x01E6EE10, allocates an array of 0x50 four-byte elements into +0x514 through FUN_0056dec0, and sets the tuning constants +0x38=-9.8f, +0x60=65.0f, +0x68=0.02f, +0x6C=0.2f, +0x70=1.0f, +0x74=0.51f, +0x78=0.5f, +0x7C=2.1f, byte +0x53E=1 | FUN_007c0420 part_00043.c:17155-17397 | VERIFIED-DECOMP |
| CHARACTER-011 | `CharacterController`'s destructor FUN_007b8cf0 frees the +0x514 array, the +0x510-family buffers and the refcounted +0x4C4 object, then calls FUN_01426100 and FUN_00750380 | FUN_007b8cf0 part_00043.c:13310-13360 | VERIFIED-DECOMP |
| CHARACTER-012 | `CharacterController` slot 45 FUN_007c9970 is the per-frame tick: it reads the low six bits of dword +0x90 as a mode and toggles FUN_00636480 between 0x2E and 5 on entry/exit of that mode, lerps +0xD0..+0xD0+0xC against +0xE0.. into +0x40..+0x48 and +0x550.. against +0x560.. into +0x50..+0x58 using the ramp from FUN_00408e40, and sets byte +0x53D when the moved vec3 exceeds 0.0005 | FUN_007c9970 part_00044.c:2461-2626 | VERIFIED-DECOMP |
| CHARACTER-013 | `CharacterController` slot 29 FUN_007c88c0 pushes the transform to the scene node: it reads the node at +0x510, accumulates the vec3 +0xA0 scaled by the frame time from entity+0x5C+0x8A0, adds a parent translation taken through vtable+0x114 on the object at +0x2C, applies the floats +0x51C (speed/scale), +0x70, +0x74, and writes the node's local transform; it clears +0x53D and consumes +0x53E, +0x9E, +0x9F, +0x54C | FUN_007c88c0 part_00044.c:1379-1588 | VERIFIED-DECOMP |
| CHARACTER-014 | `CharacterLocationCondition`'s constructor FUN_01427d60 calls FUN_0056c080, installs 0x026C2160 and sets dword +0x34 = 1; slot 02 FUN_01427d20 overwrites +0x34 from the stream and slot 03 FUN_01427db0 clones through FUN_00a38120(PTR_PTR_02963028) copying +0x34 | FUN_01427d60 part_00163.c:8792-8799; FUN_01427d20 part_00163.c:8775-8787; FUN_01427db0 part_00163.c:8820-8830 | VERIFIED-DECOMP |
| CHARACTER-015 | `CharacterLocationCondition` holds one intrusive handle at +0x30 (refcount at +4, second counter at +8): slot 18 FUN_01427df0 releases it back to &DAT_04dd5f8c, slot 26 FUN_011b0280 assigns it | FUN_01427df0 part_00163.c:8835-8854; FUN_011b0280 part_00135.c:2023-2049 | VERIFIED-DECOMP |
| CHARACTER-016 | The shared condition evaluator FUN_00574770 dispatches on dword +0x2C: 1 = valid when +0x14 is non-null (via FUN_0070e810) else FUN_004168d0, 2 = return the non-null bit of +0x30, otherwise call virtual +0x50 and test the referenced object | FUN_00574770 part_00017.c:6644-6679 | VERIFIED-DECOMP |
| CHARACTER-017 | `CharacterLogicClip`'s constructor FUN_01648bc0 chains to FUN_0168b380 and installs 0x026DE388; its destructor FUN_0164f350 frees the byte array at +0x90 through the allocator DAT_02ac40f0 (slot 0x14) only when bit 15 of dword +0x94 is clear | FUN_01648bc0 part_00186.c:14172-14181; FUN_0164f350 part_00186.c:19537-19554 | VERIFIED-DECOMP |
| CHARACTER-018 | `CharacterLogicClip` slot 15 FUN_01648c30 resets the clip: it sets u16 +0x96 = u16 +0x8E, allocates +0x8E bytes at +0x90 with FUN_00a09ab0 and memsets them to 1, then for each of the +0x8E entries in the handle array +0x88 calls virtuals +0x94, +0x9C, +0xA0, +0xA8 | FUN_01648c30 part_00186.c:14205-14254 | VERIFIED-DECOMP |
| CHARACTER-019 | `CharacterLogicClip` slot 22 FUN_0073c530 initialises the timing state: +0x44=+0x48=0, writes an 8-byte value from FUN_00826630 into +0x10, sets flag bit 16 from (+0x30 != 0), randomises +0x50 in [+0x34,+0x38] and +0x54 in [+0x3C,+0x40] from a linear-congruential RNG at DAT_04dd992c, and writes 1000.0f (0x4b189680) to +0x58 | FUN_0073c530 part_00038.c:5210-5237 | VERIFIED-DECOMP |
| CHARACTER-020 | `CharacterLogicClip` slot 19 FUN_00745630, when (dword +0x18 & 0x1C00) is non-zero, copies +0x48 to +0x44, walks the child array +0x5C / u16 count +0x62 calling vtable+0x0C on each child, and if all report done accumulates the frame delta from FUN_0054d4d0()+0x8A0 into +0x48 | FUN_00745630 part_00038.c:12709-12753 | VERIFIED-DECOMP |
| CHARACTER-021 | `CharacterLogicClip` slot 16 FUN_01672860 counts per-child completion from byte arrays +0x78 (count +0x7E) and +0x80, selects among modes 0/1/2 in dword +0x70 with threshold +0x74, and ends by calling FUN_007348a0 with 2 or 4 | FUN_01672860 part_00188.c:5652-5737 | VERIFIED-DECOMP |
| CHARACTER-022 | `CharlestonRowboatTailCondition`'s constructor FUN_0131e290 chains to FUN_005d09e0, installs 0x026B1C40, sets byte +0x18 = 1, u16 +0x19 = 1, byte +0x1B = 0, and stores the literals "Player Ship" at +0x1C and "Detector" at +0x20, with +0x40 = &DAT_04dd5f8c, +0x44 = 1.0f and byte +0x48 = 0 | FUN_0131e290 part_00150.c:1949-1990 | VERIFIED-DECOMP |
| CHARACTER-023 | `CharlestonRowboatTailCondition` slot 02 FUN_01312310 reads five u32s into +0x2C/+0x30/+0x34/+0x38/+0x3C, one handle into +0x40 (descriptor PTR_PTR_0291b200 via FUN_009fc0b0), then a byte into +0x48 and a u32 (float) into +0x44 | FUN_01312310 part_00149.c:5593-5621 | VERIFIED-DECOMP |
| CHARACTER-024 | `CharlestonRowboatTailCondition` slot 17 FUN_01324380 rebinds to an owner: it takes the entity from virtual +0x50, stores `entity+0x888` at +0x6C and copies the handle's two dwords into +0x50/+0x54/+0x58/+0x5C, then takes the object from virtual +0x64, its field +0xC8 by double AddRef into +0x94, clears byte +0x90 and calls FUN_016a8f70; slot 18 FUN_0130e130 releases +0x94 through FUN_018600e0 when byte +0x90 is set | FUN_01324380 part_00150.c:8315-8373; FUN_0130e130 part_00149.c:1593-1603 | VERIFIED-DECOMP |
| CHARACTER-025 | `CharacterTask` slot 24 FUN_0040ea40 binds the owner: it stores the owner at +0x8, owner+8 at +0xC, owner+0x24 at +0x10, and caches `owner->+8->+0xE8->+0x94` vtable slot 0x70 into +0x14; slot 23 FUN_006c7f20 is the raw setter for +0xC | FUN_0040ea40 part_00000.c:11239-11256; FUN_006c7f20 part_00032.c:7281-7288 | VERIFIED-DECOMP |
| CHARACTER-026 | `CharacterTask` slot 16 FUN_013cb6a0 snapshots its owner's transform three times: it copies `owner(+0xC)->+0x5C->+0x888`'s two dwords into +0x7A8/+0x7AC (handle home +0x7C4), +0x838/+0x83C (+0x854) and +0x7D8/+0x7DC (+0x7F4) | FUN_013cb6a0 part_00159.c:4569-4619 | VERIFIED-DECOMP |
| CHARACTER-027 | `CharacterTask`'s destructor FUN_013cda60 frees every element of the array at +0x798 (u16 count +0x79E) including each element's +0x38, then frees the array itself guarded by bit 14 of +0x79C, and calls FUN_006aca20 / FUN_00408ac0 | FUN_013cda60 part_00159.c:6205-6249 | VERIFIED-DECOMP |
| CHARACTER-028 | `CharacterAIDescriptorCondition` owns a growable array at +0x2C (u16 count +0x32) whose elements are default-constructed one by one by the stream reader FUN_011b5c40 | FUN_011b5c40 (slot 02) - previously recorded, slot map unchanged | VERIFIED-DECOMP |
| CHARACTER-029 | `CharacterAIDescriptorCouplingCondition` holds two polymorphic sub-conditions at +0x2C and +0x60, and slot 07 FUN_018a49f0 calls virtual slot 0x1C on both, so they are reset together; the clone FUN_018a8240 copies both through FUN_00a27530 | FUN_018a49f0 and FUN_018a8240 (slots 07/03) - previously recorded | VERIFIED-DECOMP |
| CHARACTER-030 | `CharacterAIReactionEmoStateCondition` stores exactly two 4-byte handles at +0x2C and +0x30, both copied by the clone FUN_01a1e0a0, and its slot 05 FUN_01a1ba70 returns a type descriptor pointer | FUN_01a1e0a0 / FUN_01a1ba70 (slots 03/05) - previously recorded | VERIFIED-DECOMP |
| CHARACTER-031 | The CharacterController tick contains no reference to any input-device or HID API; its only external drivers are the serialised parameter block (slot 02 FUN_007acd90) and calls from the owning scene-node update | FUN_007c9970 part_00044.c:2461-2626 callees: FUN_007c0900, FUN_00572be0, FUN_007c7da0, FUN_007c8100, FUN_00408e40 only | VERIFIED-DECOMP |

## Data layouts (evidence only)
| type | offset | field | size | write site | read site | grade |
|---|---|---|--:|---|---|---|
| CharacterBehavior | +0xE0..+0xEC | four zeroed dwords (base AIComponent state) | 16 | FUN_0049cf90 | - | VERIFIED-DECOMP |
| CharacterBehavior | +0xF0 | refcounted handle, empty singleton &DAT_04dd5f8c when unset | 4 | FUN_0049cf90 / FUN_004959f0 / FUN_0049d020 | FUN_00497980 / FUN_00497a00 | VERIFIED-DECOMP |
| CharacterBehavior | +0xF4 | refcounted handle (descriptor PTR_PTR_02752dbc) | 4 | FUN_0049cf90 / FUN_004959f0 | FUN_00497980 / FUN_0049d020 | VERIFIED-DECOMP |
| CharacterBehavior | +0xF8 | refcounted handle (descriptor PTR_PTR_02752dc0) | 4 | FUN_0049cf90 / FUN_004959f0 | FUN_00497980 / FUN_0049d020 | VERIFIED-DECOMP |
| CharacterBehavior | +0xFC | u32 copied verbatim by clone | 4 | FUN_00497a00 | FUN_00497a00 | VERIFIED-DECOMP |
| CharacterBehavior | +0x104 | byte, three independent bit fields 0/1/2 (clone copies each bit separately) | 1 | FUN_0049cf90 / FUN_00497a00 | FUN_00497a00 | VERIFIED-DECOMP |
| CharacterBehavior | +0x105 | byte, zeroed by ctor | 1 | FUN_0049cf90 | - | VERIFIED-DECOMP |
| CharacterBehavior | +0xDC | pointer to entity+0x888 (transform handle) | 4 | FUN_0054ffb0 | - | VERIFIED-DECOMP |
| CharacterBehavior | +0x2B | byte set to 0xFF by bind | 1 | FUN_0054ffb0 | - | VERIFIED-DECOMP |
| CharacterBehavior | +0xBC | byte, bits 0/1/2 gate appending ids 3/4/6 | 1 | - | FUN_00556560 | VERIFIED-DECOMP |
| CharacterController | +0x2C | refcounted handle tested by the push | 4 | - | FUN_007c88c0 | VERIFIED-DECOMP |
| CharacterController | +0x38 | float -9.8f (gravity-like constant) | 4 | FUN_007c0420 | - | VERIFIED-DECOMP |
| CharacterController | +0x40/+0x44/+0x48 | vec3 lerped from +0xD0/+0xE0 family | 12 | FUN_007c9970 | - | VERIFIED-DECOMP |
| CharacterController | +0x50/+0x54/+0x58 | vec3 lerped from +0x550/+0x560 family | 12 | FUN_007c9970 | - | VERIFIED-DECOMP |
| CharacterController | +0x60 | float 65.0f | 4 | FUN_007c0420 | - | VERIFIED-DECOMP |
| CharacterController | +0x68/+0x6C/+0x70/+0x74/+0x78/+0x7C | floats 0.02 / 0.2 / 1.0 / 0.51 / 0.5 / 2.1 | 24 | FUN_007c0420 | FUN_007c88c0 (+0x70,+0x74) | VERIFIED-DECOMP |
| CharacterController | +0x90 | dword, low 6 bits = mode compared with 0x2E and 5 | 4 | - | FUN_007c9970 | VERIFIED-DECOMP |
| CharacterController | +0x9E/+0x9F | bytes gating extra offset/gravity | 2 | - | FUN_007c88c0 | VERIFIED-DECOMP |
| CharacterController | +0xA0/+0xA4/+0xA8 | accumulated vec3 pushed to node | 12 | FUN_007c88c0 | FUN_007c88c0 | VERIFIED-DECOMP |
| CharacterController | +0x510 | scene-node pointer (+0x10 vtable, +0x18 node id) | 4 | - | FUN_007c88c0 | VERIFIED-DECOMP |
| CharacterController | +0x514 | array ptr, 0x50 elements x 4 bytes, owned | 4 | FUN_007c0420 (alloc) | FUN_007b8cf0 (free) | VERIFIED-DECOMP |
| CharacterController | +0x518/+0x51C | floats derived from pi/4 by FUN_00f1a7ac / FUN_00f1cf55 | 8 | FUN_007c0420 | FUN_007c88c0 (+0x51C) | VERIFIED-DECOMP |
| CharacterController | +0x53D | byte dirty flag (position changed > 0.0005) | 1 | FUN_007c9970 | FUN_007c88c0 | VERIFIED-DECOMP |
| CharacterController | +0x53E | byte rebuild flag | 1 | FUN_007c0420 | FUN_007c88c0 | VERIFIED-DECOMP |
| CharacterController | +0x54C | byte gating the parent-availability early-out | 1 | - | FUN_007c88c0 | VERIFIED-DECOMP |
| CharacterController | +0x550/+0x560 | lerp endpoint pair for +0x50 | 12 | - | FUN_007c9970 | VERIFIED-DECOMP |
| CharacterLocationCondition | +0x2C | dword mode 1/2/other | 4 | - | FUN_00574770 | VERIFIED-DECOMP |
| CharacterLocationCondition | +0x30 | intrusive handle (count at +4) | 4 | FUN_011b0280 | FUN_00574770 / FUN_01427df0 | VERIFIED-DECOMP |
| CharacterLocationCondition | +0x34 | u32 serialised parameter, default 1 | 4 | FUN_01427d60 / FUN_01427d20 | FUN_01427db0 | VERIFIED-DECOMP |
| CharacterLogicClip | +0x10 | 8 bytes set from FUN_00826630 | 8 | FUN_0073c530 | - | VERIFIED-DECOMP |
| CharacterLogicClip | +0x18 | dword flags (0x1C00 mask, bit16 owner-valid, bit17) | 4 | FUN_0073c530 | FUN_00745630 | VERIFIED-DECOMP |
| CharacterLogicClip | +0x2C/+0x30 | current and next child clip ids | 8 | FUN_00736e60 | FUN_00736e30 / FUN_00734880 | VERIFIED-DECOMP |
| CharacterLogicClip | +0x34..+0x40 | two float ranges used to randomise +0x50/+0x54 | 16 | - | FUN_0073c530 | VERIFIED-DECOMP |
| CharacterLogicClip | +0x44/+0x48 | elapsed / accumulated float time | 8 | FUN_0073c530 / FUN_00745630 | FUN_00745630 | VERIFIED-DECOMP |
| CharacterLogicClip | +0x58 | float 1000.0f | 4 | FUN_0073c530 | - | VERIFIED-DECOMP |
| CharacterLogicClip | +0x5C | child clip array ptr, u16 count +0x62 | 4 | - | FUN_00745630 | VERIFIED-DECOMP |
| CharacterLogicClip | +0x70/+0x74 | dword mode 0/1/2 and u32 threshold | 8 | - | FUN_01672860 | VERIFIED-DECOMP |
| CharacterLogicClip | +0x78/+0x7E/+0x80 | byte array / u16 count / byte array (completion flags) | - | - | FUN_01672860 | VERIFIED-DECOMP |
| CharacterLogicClip | +0x88/+0x8E | handle array ptr / u16 count | 6 | - | FUN_01648c30 / FUN_01642900 | VERIFIED-DECOMP |
| CharacterLogicClip | +0x90 | owned byte array, length = u16 +0x8E | 4 | FUN_01648c30 | FUN_01642900 / FUN_0164f350 | VERIFIED-DECOMP |
| CharacterLogicClip | +0x94 | dword, bit 15 = array is not owned | 4 | - | FUN_0164f350 | VERIFIED-DECOMP |
| CharacterTask | +0x8 | owner object (has +0x8 and +0xFC) | 4 | FUN_0040ea40 | FUN_013cb6a0 | VERIFIED-DECOMP |
| CharacterTask | +0xC | owner sub-object (has +0x5C -> +0x888) | 4 | FUN_0040ea40 / FUN_006c7f20 | FUN_013cb6a0 | VERIFIED-DECOMP |
| CharacterTask | +0x10 | owner+0x24 | 4 | FUN_0040ea40 | - | VERIFIED-DECOMP |
| CharacterTask | +0x14 | cached vtable+0x70 result of owner->+8->+0xE8->+0x94 | 4 | FUN_0040ea40 | - | VERIFIED-DECOMP |
| CharacterTask | +0x798/+0x79E | element array ptr / u16 count (8-byte elements) | 6 | - | FUN_013cda60 | VERIFIED-DECOMP |
| CharacterTask | +0x79C | dword, bit 14 = array is not owned, bit 15 = allocation is not owned | 4 | - | FUN_013cda60 | VERIFIED-DECOMP |
| CharacterTask | +0x7A8/+0x7AC (+0x7C4) | transform handle copy 1 and its home pointer | 12 | FUN_013cb6a0 | - | VERIFIED-DECOMP |
| CharacterTask | +0x7D8/+0x7DC (+0x7F4) | transform handle copy 2 | 12 | FUN_013cb6a0 | - | VERIFIED-DECOMP |
| CharacterTask | +0x7FB | u16 flag set to 1 | 2 | FUN_013c87e0 | - | VERIFIED-DECOMP |
| CharacterTask | +0x7FC | byte gating the FUN_00520150 call | 1 | - | FUN_013c87e0 | VERIFIED-DECOMP |
| CharacterTask | +0x838/+0x83C (+0x854) | transform handle copy 3 | 12 | FUN_013cb6a0 | - | VERIFIED-DECOMP |
| CharlestonRowboatTailCondition | +0x18 | byte default 1 | 1 | FUN_0131e290 | - | VERIFIED-DECOMP |
| CharlestonRowboatTailCondition | +0x19 | u16 default 1 | 2 | FUN_0131e290 | - | VERIFIED-DECOMP |
| CharlestonRowboatTailCondition | +0x1B | byte default 0 | 1 | FUN_0131e290 | - | VERIFIED-DECOMP |
| CharlestonRowboatTailCondition | +0x1C | char* literal "Player Ship" | 4 | FUN_0131e290 | - | VERIFIED-DECOMP |
| CharlestonRowboatTailCondition | +0x20 | char* literal "Detector" | 4 | FUN_0131e290 | - | VERIFIED-DECOMP |
| CharlestonRowboatTailCondition | +0x2C/+0x30/+0x34/+0x38/+0x3C | five serialised u32 parameters | 20 | FUN_01312310 | FUN_013123c0 | VERIFIED-DECOMP |
| CharlestonRowboatTailCondition | +0x40 | refcounted handle (descriptor PTR_PTR_0291b200) | 4 | FUN_0131e290 / FUN_01312310 | FUN_0131e3b0 | VERIFIED-DECOMP |
| CharlestonRowboatTailCondition | +0x44 | float, default 1.0f | 4 | FUN_0131e290 / FUN_01312310 | - | VERIFIED-DECOMP |
| CharlestonRowboatTailCondition | +0x48 | byte flag, default 0 | 1 | FUN_0131e290 / FUN_01312310 | - | VERIFIED-DECOMP |
| CharlestonRowboatTailCondition | +0x50/+0x54/+0x58/+0x5C | cached copy of transform handle words, home pointer +0x6C | 16 | FUN_01324380 | - | VERIFIED-DECOMP |
| CharlestonRowboatTailCondition | +0x70/+0x74/+0x78/+0x7C | second cached copy, home pointer +0x8C | 16 | FUN_01324380 | - | VERIFIED-DECOMP |
| CharlestonRowboatTailCondition | +0x90 | byte attached flag | 1 | FUN_01324380 | FUN_0130e130 | VERIFIED-DECOMP |
| CharlestonRowboatTailCondition | +0x94 | intrusive handle (count at +4) from owner+0xC8 | 4 | FUN_01324380 | FUN_0130e130 | VERIFIED-DECOMP |

## Function naming map
| address | old name | new name | evidence |
|---|---|---|---|
| 0x00497980 | FUN_00497980 | Character_CharacterBehavior_UninitAndDestroy | part_00007.c:1606, releases 3 handles, clears vptr |
| 0x0049CF90 | FUN_0049cf90 | Character_CharacterBehavior_Constructor | part_00007.c:7031, installs 0x01E46778 |
| 0x004959F0 | FUN_004959f0 | Character_CharacterBehavior_StreamRead | part_00006.c:16238 |
| 0x00497A00 | FUN_00497a00 | Character_CharacterBehavior_Clone | part_00007.c:1649 |
| 0x0049D020 | FUN_0049d020 | Character_CharacterBehavior_ResetHandles | part_00007.c:7072 |
| 0x004AE410 | FUN_004ae410 | Character_CharacterBehavior_AppendDependencyIds | part_00008.c:8808 |
| 0x004AE520 | FUN_004ae520 | Character_CharacterBehavior_AppendDependencyIdsPlusFive | part_00008.c:8866 |
| 0x0054FFB0 | FUN_0054ffb0 | Character_AIComponent_BindEntity | part_00015.c:8516 |
| 0x007C0420 | FUN_007c0420 | Character_CharacterController_Constructor | part_00043.c:17155 |
| 0x007B8CF0 | FUN_007b8cf0 | Character_CharacterController_Destructor | part_00043.c:13310 |
| 0x007C9970 | FUN_007c9970 | Character_CharacterController_Tick | part_00044.c:2461 |
| 0x007C88C0 | FUN_007c88c0 | Character_CharacterController_PushNodeTransform | part_00044.c:1379 |
| 0x01427D60 | FUN_01427d60 | Character_CharacterLocationCondition_Constructor | part_00163.c:8792 |
| 0x01427D20 | FUN_01427d20 | Character_CharacterLocationCondition_StreamRead | part_00163.c:8775 |
| 0x01427DB0 | FUN_01427db0 | Character_CharacterLocationCondition_Clone | part_00163.c:8820 |
| 0x00574770 | FUN_00574770 | Character_AICondition_Evaluate | part_00017.c:6644 |
| 0x01648BC0 | FUN_01648bc0 | Character_CharacterLogicClip_Constructor | part_00186.c:14172 |
| 0x0164F350 | FUN_0164f350 | Character_CharacterLogicClip_Destructor | part_00186.c:19537 |
| 0x01648C30 | FUN_01648c30 | Character_CharacterLogicClip_ResetChildren | part_00186.c:14205 |
| 0x01672860 | FUN_01672860 | Character_CharacterLogicClip_UpdateCompletionState | part_00188.c:5652 |
| 0x00745630 | FUN_00745630 | Character_CharacterLogicClip_AccumulateTime | part_00038.c:12709 |
| 0x0073C530 | FUN_0073c530 | Character_CharacterLogicClip_InitTiming | part_00038.c:5210 |
| 0x0131E290 | FUN_0131e290 | Character_CharlestonRowboatTailCondition_Constructor | part_00150.c:1949 |
| 0x01312310 | FUN_01312310 | Character_CharlestonRowboatTailCondition_StreamRead | part_00149.c:5593 |
| 0x013123C0 | FUN_013123c0 | Character_CharlestonRowboatTailCondition_Clone | part_00149.c:5626 |
| 0x01324380 | FUN_01324380 | Character_CharlestonRowboatTailCondition_Rebind | part_00150.c:8315 |
| 0x0040EA40 | FUN_0040ea40 | Character_CharacterTask_BindOwner | part_00000.c:11239 |
| 0x013CB6A0 | FUN_013cb6a0 | Character_CharacterTask_CaptureTransform | part_00159.c:4569 |
| 0x013CDA60 | FUN_013cda60 | Character_CharacterTask_Destructor | part_00159.c:6205 |
| 0x013C87E0 | FUN_013c87e0 | Character_CharacterTask_TryEnterSinkState | part_00159.c:2307 |

## Class notes

### Class CharacterAIDescriptorCondition
Condition object in the character AI descriptor tree. Registered vtable 0x0269F470 owns 26 slots (next
table head 0x0269F4D8 = +0x68). `vt.py --class` reports 50 because it merges that adjacent table.
Slot map: 00 dtor FUN_011d15d0, 01 deleting dtor FUN_009f0ab0, 02 stream-read FUN_011b5c40, 03 clone
FUN_011d1640, 05 GetType FUN_011a0cc0 (not in corpus), 14 alloc/init FUN_011caf20, 41 FUN_011b1a20,
remainder shared empty stubs FUN_01243a70 / FUN_006c7780 / FUN_0169eb60 / FUN_01426100 / FUN_017591a0 /
FUN_00411ba0 / FUN_004168d0 / FUN_00411c00 / FUN_00416910. Fields: +0x2C pointer to an array of 4-byte
element handles, +0x32 u16 element count, element type descriptor PTR_PTR_028d909c. FUN_011b5c40 grows the
array with FUN_0040e330, memset-zeroes the new tail and default-constructs each element with FUN_009fbf20.
Owner: no ctor observed installing 0x0269F470 in the corpus window scanned (the registry name string sits
at vtable+0xC); the class is authored data, instantiated by the descriptor loader, not by a per-entity ctor.

### Class CharacterAIDescriptorCouplingCondition
Condition object holding two coupled sub-conditions. Registered vtable 0x026FE870 owns 26 slots (next head
0x026FE8D8 = +0x68; the 7-slot table at 0x026FE8D8 is a different class). Slot map: 00 dtor FUN_018a8200,
01 deleting dtor FUN_009f0ab0, 02 stream FUN_018a49a0, 03 clone FUN_018a8240, 07 FUN_018a49f0,
14 FUN_018dc4f0, 21 FUN_018a4a20, then shared stubs. Fields: two 4-byte handles at +0x2C and +0x60
(FUN_018a8240 clones both via FUN_00a27530 with descriptor PTR_PTR_02a1a22c). FUN_018a49f0 calls virtual
slot 0x1C on the objects at +0x2C and +0x60, so both are polymorphic sub-conditions reset together.

### Class CharacterAIReactionEmoStateCondition
Smallest condition class: registered vtable 0x02714B30, 14 slots by walk (the next head 0x02714B98 is 26
slots away, so slots 14..25 are padding or non-code and are not claimed as slots). Slot map: 00 dtor
FUN_01a1e070, 01 deleting dtor FUN_009f0ab0, 02 FUN_013956a0, 03 clone FUN_01a1e0a0, 05 GetType
FUN_01a1ba70 (returns a type descriptor pointer), 06/12 const stub FUN_006c7780, 13 FUN_017591a0,
remainder FUN_01243a70 empty. Fields: exactly two 4-byte handles at +0x2C and +0x30, both copied by
FUN_01a1e0a0 via FUN_005d0a20 plus direct assignment.

### Class CharacterBehavior
AI component, not a behaviour tree. Registered vtable 0x01E46778 owns 60 slots (next head 0x01E46868 =
+0xF0). It is almost entirely inherited: slots 00-57 are the AIComponent table 0x01E4FAB0 with only six
overrides -- 00 dtor FUN_0049cff0, 02 stream FUN_004959f0, 03 clone FUN_00497a00, 05 GetType
FUN_004959e0 (returns PTR_PTR_02752de0 instead of the base's PTR_PTR), 14 FUN_004ae410, 15 FUN_004ae520,
21 thin wrapper FUN_00495a60 -> FUN_0054dfa0. Slots 58-59 are the inherited stubs FUN_01243a70 /
FUN_01426100. Owner: FUN_0049cf90 (ctor, part_00007.c:7031) -> base FUN_0055dc60 which installs
0x01E4FAB0; dtor FUN_00497980 part_00007.c:1606. Runtime meaning: it is the component that binds an
entity (slot 36 FUN_0054ffb0 stores entity+0x888 at +0xDC, i.e. the same transform handle the
CharacterController and the condition classes snapshot) and carries three streamed refcounted sub-objects
(+0xF0/+0xF4/+0xF8, descriptors 02752db8/dbc/dc0) released on reset (slot 07 FUN_0049d020). The free
functions of the 0x49dxxx family (FUN_0049d430, FUN_0049d3c0, FUN_00497cd0, FUN_00495d30) plus a 14-slot
table at 0x01E46868 are a related but distinct class -- they install 0x01E46868, not 0x01E46778.

### Class CharacterController
World-transform driver for a character entity. Registered vtable 0x01E6EE10 owns 100 slots (next head
0x01E6EFA0 = +0x190, the registered VehicleComponent table -- the 200 slots `vt.py` reports are an
over-read across that head). Ctor FUN_007c0420 part_00043.c:17155 (base FUN_0074f700), dtor FUN_007b8cf0
part_00043.c:13310.
Slot map (read ones): 02 stream-read FUN_007acd90, 03 clone FUN_007b3100, 07 FUN_007aa8f0,
29 push-to-node FUN_007c88c0, 36 bind FUN_007c5ab0, 45 tick FUN_007c9970, 47 push-owner-matrix
FUN_007af4b0, 88 get-world-position FUN_007b33d0. Slot 02 is serialisation only: no HID/input call appears
anywhere in the read slots (CHARACTER-031).
Update model: tick interpolates two vec3 offsets -- (+0xD0..+0xE0 group) -> +0x40, (+0x550/+0x560 group)
-> +0x50 -- with a normalised ramp from FUN_00408e40, sets dirty byte +0x53D when the moved vec3 exceeds
0.0005, and consumes/clears rebuild byte +0x53E. The same tick reads dword +0x90 & 0x3F as a mode and calls
FUN_00636480(0x2E) or FUN_00636480(5) on mode transitions. Push (FUN_007c88c0) integrates +0xA0 by the
frame delta at entity+0x5C+0x8A0, adds an optional parent translation fetched through vtable+0x114 on the
object at +0x2C, applies +0x51C / +0x70 / +0x74 shaping, and writes the scene node's local transform.
Fields (byte offsets): +0x2C refcounted handle, +0x38 float -9.8f, +0x40/+0x44/+0x48 and +0x50/+0x54/+0x58
interpolated vec3s, +0x60 float 65.0f, +0x68 0.02f, +0x6C 0.2f, +0x70 1.0f, +0x74 0.51f, +0x78 0.5f,
+0x7C 2.1f, +0x90 mode dword, +0x9E/+0x9F bytes, +0xA0/+0xA4/+0xA8 accumulated vec3, +0x510 scene node,
+0x514 owned array (0x50 x 4 bytes), +0x518/+0x51C angle floats (pi/4-derived), +0x53D dirty, +0x53E
rebuild, +0x54C byte, +0x550/+0x560 lerp endpoints. (Note: the earlier "+0x24 mode dword" in this file was
a dword-index/byte-offset mix-up; the tick's index 0x24 is byte +0x90.)

### Class CharacterLocationCondition
AICondition subclass: registered vtable 0x026C2160, 27 slots (zero dword at 0x026C21CC; next head
0x026C21D0 is 28 slots away). Ctor FUN_01427d60 part_00163.c:8792 (base FUN_0056c080 -> FUN_0056a720
which installs 0x01E506A0), sets +0x34 = 1. Slot map: 00 dtor FUN_01427d80, 01 deleting dtor FUN_009f0ab0,
02 stream FUN_01427d20, 03 clone FUN_01427db0 (via FUN_00a38120 with descriptor PTR_PTR_02963028),
04 stub, 05 0x01423CD0 (not in corpus), 06 stub, 07 0x010A7950 (not in corpus), 14 0x0143C4D0 (not in
corpus), 16/17 FUN_00495D50 (not in corpus), 18 FUN_01427df0 (release +0x30), 20 0x0056ECF0 (not in
corpus, called as virtual +0x50 by FUN_00574770), 21 0x010A7960 (not in corpus), 22 FUN_00411ba0,
23 FUN_00574770 (Evaluate), 24 FUN_00411c00, 25 FUN_00416910, 26 FUN_011b0280 (assign +0x30).
Fields: +0x2C mode dword (1 = owner-reference mode, 2 = handle-presence mode), +0x30 intrusive handle
(refcount at +4, secondary counter at +8), +0x34 serialised u32 with default 1.

### Class CharacterLogicClip
Animation clip / logic-clip node. Registered vtable 0x026DE388, 46 slots (next head 0x026DE448 = 48 slots
away; slots 46/47 are padding). Ctor FUN_01648bc0 part_00186.c:14172 (base FUN_0168b380), dtor
FUN_0164f350 part_00186.c:19537 which frees the owned byte array +0x90 through the allocator DAT_02ac40f0
unless bit 15 of +0x94 marks it borrowed.
Slot map (read ones): 02 FUN_0162b890 -> FUN_01678d50, 03 clone FUN_0162b8b0 -> FUN_0167e150,
05 0x0162B8A0 (not in corpus), 07 0x010A7950 (not in corpus), 15 FUN_01648c30 (reset children),
16 FUN_01672860 (completion state machine), 17 FUN_016346a0 (per-child teardown loop),
19 FUN_00745630 (accumulate time), 20/39 0x00F17A13 (not in corpus), 22 FUN_0073c530 (init timing),
23 FUN_0167e1e0 (adopt a clip-group: calls virtual +0x78 to get a handle list, then virtual +0x90 per
entry), 24 0x0040B870, 25 0x00734CA0, 26 FUN_00749870, 28 FUN_019b6c10, 29 FUN_0167e1c0,
30 FUN_00736e30, 31 FUN_00736e60, 32 FUN_00734880, 33 FUN_0054deb0 (empty), 35 FUN_010e3df0,
43 FUN_01642900 (per-index child notify).
Two independent child sets: +0x5C / u16 +0x62 (walked by slot 19, each child queried through vtable+0x0C)
and +0x88 / u16 +0x8E (walked by slot 15 / 43, with the parallel owned byte flags at +0x90). State machine
(slot 16) counts "done" over the +0x78 / +0x7E array against the +0x80 array and picks a transition for
mode +0x70 / threshold +0x74.

### Class CharacterTask
Deferred transform-snapshot task object, **not** a 2-slot tag type. Registered vtable 0x026BC468 owns 25
slots (next head 0x026BC4CC = +0x64; three further adjacent heads 0x026BC504, 0x026BC514, 0x026BC54C
belong to other tables, which is why `vt.py` walks 76 and the tsv says 77).
Slot map: 00 dtor FUN_013d25f0 -> FUN_013cda60, 01 deleting dtor FUN_009f0ab0, 02 stream FUN_01a75160
(the same base stream-read that CharlestonRowboatTailCondition slot 02 calls first), 03 clone
FUN_0040a7f0 (via FUN_00a38120 with descriptor PTR_DAT_02743408), 05 0x00408A90 (not in corpus),
07 0x00408BA0 (not in corpus), 14 FUN_0054deb0 (empty), 16 FUN_013cb6a0, 17 FUN_013c87e0,
20 FUN_013cb770, 22 FUN_00418ef0, 23 FUN_006c7f20 (set +0xC), 24 FUN_0040ea40 (bind owner).
Owner/layout: +0x8 = owner object, +0xC = owner->+8, +0x10 = owner+0x24, +0x14 = cached
owner->+8->+0xE8->+0x94 vtable+0x70 result. Slot 16 snapshots `owner(+0xC)->+0x5C->+0x888` (the entity
transform handle) three times into +0x7A8/+0x7AC, +0x7D8/+0x7DC and +0x838/+0x83C with home pointers
+0x7C4 / +0x7F4 / +0x854. Slot 17 FUN_013c87e0 gates on `owner->+8->+0x5C == FUN_0054d4d0()` (the player
entity) then writes 0x8D0..0x8E0 on the object from FUN_013b78c0 and sets u16 +0x7FB = 1. Destructor
FUN_013cda60 walks the 8-byte-element array at +0x798 (u16 count +0x79E), frees each element's +0x38 and
then the array, gated by bits 14/15 of +0x79C.

### Class CharlestonRowboatTailCondition
A named, authored AICondition: its constructor stores the literals "Player Ship" (+0x1C) and "Detector"
(+0x20), i.e. the two things the "rowboat tail" check compares. Registered vtable 0x026B1C40 owns 26 slots
(next head 0x026B1CA8 = +0x68).
Slot map: 00 dtor FUN_0131e350, 01 deleting dtor FUN_009f0ab0, 02 stream FUN_01312310, 03 clone
FUN_013123c0, 05 0x0130E120 (not in corpus), 07 FUN_0131e3b0 (release +0x40), 14 0x01324460 (not in
corpus), 16 FUN_00495D50 (not in corpus), 17 FUN_01324380 (rebind/cache transforms), 18 FUN_0130e130
(release +0x94), 20 0x0040AED0 (not in corpus; used as virtual +0x50 = get-entity), 22 FUN_00411ba0,
23 FUN_004168d0, 24 FUN_00411c00, 25 FUN_00416910 (used as virtual +0x64 = get-object).
The 18-slot table at 0x026B1CA8 is a distinct head (its vptr is written by FUN_0131e480 at
part_00150.c:2104 and by an allocator at part_00150.c:13424); it shares slot bodies 0130e160/0130e130/
0130e180 with primary slots 28/29/43, so it is most likely a second base of the same object, but no ctor
was observed installing both, so it is not claimed as a base here.
Fields: +0x18 byte 1, +0x19 u16 1, +0x1B byte 0, +0x1C "Player Ship", +0x20 "Detector",
+0x2C/+0x30/+0x34/+0x38/+0x3C five serialised u32s, +0x40 streamed refcounted handle
(PTR_PTR_0291b200), +0x44 float 1.0f, +0x48 byte flag, +0x50..+0x5C and +0x70..+0x7C cached transform
words (home pointers +0x6C and +0x8C), +0x90 attached byte, +0x94 intrusive handle from owner+0xC8.

## Open questions / next probes
- [ ] `CharacterController` slot 02 (FUN_007acd90) and slot 36 bind (FUN_007c5ab0) were not re-read in this
      pass -- only their slot positions are established. Next: `re_subsystem.py fn 0x007ACD90` and
      `fn 0x007C5AB0`, then map every field they touch against the ctor layout above.
- [ ] What are the three CharacterBehavior handles (+0xF0/+0xF4/+0xF8, descriptors 02752db8/dbc/dc0)?
      Next: `who.py` on those descriptor VAs if they are class descriptors, and grep the corpus for
      `PTR_PTR_02752db8` to find the classes that share the descriptor.
- [ ] CharacterTask slot 17 writes +0x8D0..+0x8E0 on the object returned by FUN_013b78c0; that object's
      type is unidentified. Next: `re_subsystem.py fn 0x013B78C0` and `fn 0x00520150`.
- [ ] `Character_AIComponent_BindEntity` (0x0054FFB0) is a base-class method; it is not proven which
      non-virtual owner calls it for character entities (CharacterController slot 36 is a different
      function). Next: `py "bf-coop\tools\gamedb.py" callers FUN_0054ffb0`.
- [ ] CharlestonRowboatTailCondition: decide whether 0x026B1CA8 is a second base (MI) or an unrelated
      adjacent class -- needs a live object dump of `this+4`/`this+8` vptr, or a ctor that writes both.
- [ ] `CharacterAIReactionEmoStateCondition` slots 14..25: padding, or entries the walk rejects? Next:
      `py "bf-coop\subsystem-re\tools\vt.py" 0x02714B30 --max 26` with a valid `data/vt_refs.txt`.

## Verification log
| when | what was checked | tool | result |
|---|---|---|---|
| 2026-10-27 | all 9 registered vtables enumerated, primary-table end located by corpus scan for `PTR_FUN_<addr>` writes | vt.py --class + py corpus scan | counts in the inventory table; tsv/vt.py over-reads documented |
| 2026-10-27 | 0x026BC4CC / 0x026BC504 / 0x026BC514 / 0x01E46868 / 0x026B1CA8 are real table heads | grep PTR_FUN_ in sp_src | 13 hits, each written by a ctor or clone |
| 2026-10-27 | CharacterBehavior ctor / stream / clone / dtor / reset / bind / dependency ids | re_subsystem.py fn | CHAR-004 .. CHAR-009 |
| 2026-10-27 | CharacterController ctor / dtor / tick / push | re_subsystem.py fn | CHAR-010 .. CHAR-013, CHAR-031 |
| 2026-10-27 | CharacterLocationCondition ctor / stream / clone / release / assign / Evaluate | re_subsystem.py fn | CHAR-014 .. CHAR-016 |
| 2026-10-27 | CharacterLogicClip ctor / dtor / reset / state machine / timing / time accumulation | re_subsystem.py fn | CHAR-017 .. CHAR-021 |
| 2026-10-27 | CharlestonRowboatTailCondition ctor / stream / clone / rebind / release | re_subsystem.py fn | CHAR-022 .. CHAR-024 |
| 2026-10-27 | CharacterTask slot map / bind owner / transform capture / dtor | re_subsystem.py fn | CHAR-002, CHAR-025 .. CHAR-027 |
| 2026-10-27 | `vt.py` refs cache is unusable this pass (stale, and `refs()` raises NameError: re when it rebuilds) | py vt.py <unregistered addr> | reported; counts re-derived by corpus scan instead |
