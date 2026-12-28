# 12 -- Crowd

> Owner agent: `.opencode/agents/ac4bf-crowd.md`
> Registry: `bf-coop/logs/ai/vt_class_map.txt` -- 17 distinct class names, 17 resolved vtables, 0 unresolved (`name=?`)
> **STATUS: done 2026-10-27**
>
> Wave 4: all 17 classes journaled. 7 done in wave 2 (CrowdActor, CrowdEntitySelector, CrowdDensityGrid,
> ActionCrowdDensity, ActionCrowdComposition, CameraCrowdDensityParameter, CrowdAcquisitionParams) and the
> remaining 10 in wave 4 (CrowdDensityMap, CrowdDutyRegion, CrowdFractionCharacterGroup,
> CrowdInfectionSettings, CrowdLifeConfigurationPatrolPath, CrowdLifePickupItemStation, CrowdLifeStation,
> FakeCrowdComponent, FakeCrowdHerder, GcLComplexCrowdLife). Claims CROWD-001..CROWD-047.

## What this subsystem actually does
Read end-to-end. The bucket is **four** layers, not three:

1. **Data/parameter classes** (reflection trio per ENGINE-FACTS E5: slot[02] read, slot[03] clone,
   slot[05] descriptor getter): `ActionCrowdDensity`, `ActionCrowdComposition`,
   `CameraCrowdDensityParameter`, `CrowdAcquisitionParams`, `CrowdEntitySelector`, `CrowdActor`,
   `CrowdInfectionSettings` (6 scalars), `CrowdDutyRegion`, `CrowdFractionCharacterGroup`,
   `CrowdDensityMap`, `CrowdLifeStation`, `CrowdLifePickupItemStation`,
   `CrowdLifeConfigurationPatrolPath`. Every one is authored in the level/world data and created only from
   its own clone slot -- there is no `new`, no spawner and no free-list anywhere in the subsystem
   (CROWD-020, CROWD-021). Where the clone was read it allocates through `FUN_00a38120(descriptor, 0)`
   (CROWD-011, CROWD-034, CROWD-037, and `CrowdLifePickupItemStation`'s `FUN_016e29e0`); the one exception
   in shape is `CrowdLifeStation`'s base clone `FUN_016e27d0`, which only reallocates the point array
   (`FUN_00f9ffb0` + `FUN_00a27550`) because it is called on an already-constructed `param_1`.
2. **Station containers**: `CrowdLifeStation` is a 16-slot base holding an array of *station points*
   at `+0x2c` (u16 count `+0x32`); `CrowdLifePickupItemStation` derives from it and its extra slot[09]
   is the only code in the bucket that builds entities -- one 0x60-byte pickup object per station point,
   stored at `point+0x80` (CROWD-026). `CrowdDutyRegion` is the same shape with 0x14-byte points
   (`+0x44`, count `+0x4a`) and `CrowdFractionCharacterGroup` with pointer elements (`+0x0c`, count `+0x12`).
3. **Runtime crowd**: `FakeCrowdComponent` is an entity component (base `FUN_005D3840`) that holds the
   member list `+0x10` (count `+0x16`) and forwards attach/detach/notify to every member through member
   vtable slots `+0x20`, `+0x28`, `+0x1c` (CROWD-038). `FakeCrowdHerder` is the authored settings +
   flat store object: the members themselves are **0x110-byte records** contiguous at `+0xac`
   (count u16 `+0xb2`, verified stride 0x110), and the ctor logs `"FakeCrowdMember size: %d"` with 0x110
   from `FakeCrowdComponent` (CROWD-036/039). `GcLComplexCrowdLife` is the entity-side component that
   registers itself with the ref-counted owner at `+0x60` and adds/removes entities from `+0x6c`/`+0x274`.
4. **Density**: `CrowdDensityMap` (14 slots, a `+0x10..+0x1c` block, a ref-counted `+0x20`, an array
   `+0x28`) and `CrowdDensityGrid` (60 slots, three parallel arrays) are the containers; the map's
   slot[07] resolves the `FakeCrowdComponent` type descriptor and hands it to `FUN_00718b20`
   (CROWD-029) -- that is the only static link between the density half and the fake-crowd half.

**Who ticks what (seed Q2/Q3 answer as far as the binary shows).** No class in the bucket has a tick/update
slot: every non-serialization slot is either an empty stub (`FUN_01243a70`,
`FUN_006c7780`, `FUN_0169eb60`, `FUN_017591a0`, `FUN_01426100`) or a slot[07]/slot[08] pair that is a
*synchronous* fan-out over the owned element array calling element vtable `+0x1c`
(`FUN_016a79a0`, `FUN_0139d070`, `FUN_013a3a90`, `FUN_011a9e40`, `FUN_011b2300`). So the stations are
passive: an owner outside the bucket calls the slot. That owner is not statically visible because every
one of those entry points is a vtable slot (ENGINE-FACTS E2) and the ctors have 0 callers (E1) -- the
remaining link is the descriptor registration table (`FUN_01a66ea0` -> `FUN_00a3f4c0`, CROWD-021), which
stores descriptors in a registry and does not create anything.

**Fleet-level spin-off recorded in `../ENGINE-FACTS.md`:** E7 (class id = `crc32(name)`, CROWD-019) and
the E1 addendum (the descriptor table is a registry insert, not a factory, CROWD-021).

**Class ids** are `crc32(class name)` for all 17 (CROWD-019), so the registry id column is a hash, not an
independent key -- useful when matching a record found elsewhere in the binary.

## Scope
Role per `bf-coop/CODE-MAP.md`: CrowdActor, CrowdLife*, FakeCrowd*, CrowdEntitySelector

### Seed questions
1. How is a CrowdActor created and recycled vs a full NPC? -- **answered (CROWD-020)**: the *only*
   allocation site for `CrowdActor` in the whole corpus is its own clone `FUN_017e7740`, which goes
   through the descriptor factory `FUN_00a38120(PTR_PTR_02a007d8, param_1)`. There is no spawner, no pool,
   no free-list; the actor tree is data-authored and cloned, and its parent link is the container object
   at `+0x38` read with descriptor `PTR_PTR_02a007d0`. The only entity *creation* in the bucket is
   `CrowdLifePickupItemStation::SpawnPickups` (`FUN_016b3d60`), which builds 0x60-byte pickup objects, not
   CrowdActors. What is still missing: who calls the clone (vtable, so no call edge -- ENGINE-FACTS E2).
2. What is CrowdLife* (stations, patrol paths, duty regions) and who ticks it? -- **answered as far as
   the binary shows**: `CrowdLifeStation` (16 slots) is the shared *base* of a station family, holding
   station points at `+0x2c`; `CrowdLifePickupItemStation` (16) derives from it and spawns one pickup per
   point; `CrowdDutyRegion` (16 slots, 0x14-byte points at `+0x44`) and `CrowdFractionCharacterGroup`
   (16 slots, pointers at `+0x0c`) are the same container shape; `CrowdLifeConfigurationPatrolPath`
   (24 slots, two vtables) is the authored path descriptor. **None of them has a tick slot.** Their
   slot[07]/[08] pair is a synchronous fan-out that calls element vtable `+0x1c`; the caller is outside
   the bucket and invisible statically (vtable dispatch). Details in the summary and CROWD-022..026/030/031/032/033/045/046.
3. What does CrowdEntitySelector choose from, and where is the density map sampled? -- **answered
   structurally, open semantically**: the selector is a data blob with three 0x110 `FakeCrowdMember`
   blocks plus five u32 limits (CROWD-001) -- i.e. it carries *preselected* member records, the selection
   algorithm itself is not in this class. The density side: `CrowdDensityMap` is 14 slots of container
   data (`+0x10..+0x1c`, `+0x20`, `+0x28`) whose slot[07] `FUN_01452db0` resolves the
   `FakeCrowdComponent` type descriptor and calls `FUN_00718b20` on it (CROWD-027..029); `CrowdDensityGrid`
   holds the three parallel arrays. The actual *sample point* math is not in any slot read here -- see
   open question Q3.

## Class inventory (17 classes)
Full list: `../data/crowd.classes.txt` | Vtables: `../data/crowd.vtables.tsv`

| class | vtable | class id | slots dumped | slots read | status |
|---|---|---|--:|--:|---|
| `ActionCrowdComposition` | `0x027122F8` | 047F2A30 | 14 | 4 | done (trivial) |
| `ActionCrowdDensity` | `0x026D5468` | 90B918EF | 14 | 4 | done |
| `CameraCrowdDensityParameter` | `0x01E4D764` | AE8C0691 | 18 | 5 | done |
| `CrowdAcquisitionParams` | `0x026F3758` | 14B7ACBD | 23 | 5 | done |
| `CrowdActor` | `0x026F7660` | B8A5A098 | 31 | 11 | done |
| `CrowdDensityGrid` | `0x026C4628` | 41657042 | 60 | 5 | partial (core slots done) |
| `CrowdDensityMap` | `0x026C3E40` | 66733E6D | 14 | 5 | done |
| `CrowdDutyRegion` | `0x026BC278` | 5B8B9990 | 16 | 5 | done |
| `CrowdEntitySelector` | `0x02694E6C` | 33EE0158 | 8 | 7 | done (length 22->8, CROWD-048) |
| `CrowdFractionCharacterGroup` | `0x026BBEA0` | 4375ADBE | 16 | 6 | done |
| `CrowdInfectionSettings` | `0x026B5060` | 2527A70F | 22 | 4 | done (trivial) |
| `CrowdLifeConfigurationPatrolPath` | `0x02691CC0` | D1AE41F1 | 24 | 4 | done (API slots listed, 8 read) |
| `CrowdLifePickupItemStation` | `0x026EB008` | 91E4644D | 16 | 6 | done |
| `CrowdLifeStation` | `0x026EAF88` | F8779824 | 16 | 6 | done (base class of the station family) |
| `FakeCrowdComponent` | `0x0269FB18` | AA2FFE0B | 25 | 9 | done |
| `FakeCrowdHerder` | `0x0269F6F8` | 0ADBDCB6 | 15 | 7 | done |
| `GcLComplexCrowdLife` | `0x026922C8` | F701188F | 30 | 5 | done (length disagreement journaled) |

## Findings -- claim table
Every row needs an anchor. Grades: `VERIFIED-DECOMP` / `VERIFIED-PROBE` / `UNVERIFIED`.

| id | claim | evidence | grade |
|----|-------|----------|-------|
| CROWD-001 | `CrowdEntitySelector` embeds three 0x110-byte member blocks at `+0x10`, `+0x120` and `+0x230` -- the same stride as the engine's own `FakeCrowdMember` (logged size 0x110) -- plus ref-counted objects at `+0x08`/`+0x358` and five u32 params at `+0x344..+0x354`. | `FUN_010b5970` (part_00124.c:10307-10333) and `FUN_010b5a70` (part_00124.c:10338-10358) read/copy `+0x10`, `+0x120`, `+0x230`, `+0x344..+0x354`; `"FakeCrowdMember size: %d\n",0x110` at part_00136.c:25145 | VERIFIED-DECOMP |
| CROWD-002 | `CrowdEntitySelector` has two independent serialization groups: slots[02]/[03] (`FUN_010b56d0`/`FUN_010b5730`) cover only `+0x08`, `+0x0c` and `+0x10`; slots[10]/[11] (`FUN_010b5970`/`FUN_010b5a70`) cover the whole object. | `FUN_010b56d0` (part_00124.c:10144-10164); `FUN_010b5730` (part_00124.c:10169-10184); `FUN_010b5970` (part_00124.c:10307-10333); `FUN_010b5a70` (part_00124.c:10338-10358) | VERIFIED-DECOMP |
| CROWD-003 | `CrowdEntitySelector` is built in place by `FUN_010c5a70`, which zeroes `+0x04`, `+0x08`, `+0x0c` and points `+0x14` and `+0x18` both at the ref-counted empty sentinel `&DAT_04dd5f8c`; the dtor `FUN_010b5790` releases `+0x14` and `+0x18` through their refcount words. | `FUN_010c5a70` (part_00125.c:14136-14151); `FUN_010b5790` (part_00124.c:10189-10219) | VERIFIED-DECOMP |
| CROWD-004 | `CrowdActor` is a reflection-described object: vtable slot[05] `FUN_017cd610` returns type descriptor `PTR_PTR_02a007d8`, and instances are allocated by the generic factory `FUN_00a38120(desc,0)`, which reads size from `desc+0x18`, stride from `desc+0x58 & 0x7f` and calls `desc+0x30(instance)`. | `FUN_017cd610` (part_00202.c:11514-11518); `FUN_017e7740` (part_00204.c:1859-1894) uses that descriptor; `FUN_00a38120` (part_00067.c:14768-14781) | VERIFIED-DECOMP |
| CROWD-005 | `CrowdActor` owns a ref-counted array at `+0x30` with u16 count at `+0x36` and u32 flags/capacity at `+0x34` (bits 0xe/0xf gate element destruction); slot[15] `FUN_017ebd40` appends every element yielded by the `+0x38` container's enumerator (vtable `+0x70`) into it. | `FUN_017ebd40` (part_00204.c:5748-5823); `FUN_017e78c0` (part_00204.c:1929-1970) filters the same array in place; dtor `FUN_017e7820` (part_00204.c:1899-1924) frees it | VERIFIED-DECOMP |
| CROWD-006 | `CrowdActor`'s ctor `FUN_017ebcd0` sets `+0x04 = 0x78`, `+0x38 = 0`, `+0x3c` (byte) = 1 and is reached only via the global descriptor table entry at part_00232.c:10299, not by a direct call edge (`gamedb callers` returns 0). | `FUN_017ebcd0` (part_00204.c:5720-5730); `FUN_017e7820` (part_00204.c:1899-1924); descriptor slot `local_4934[0x452] = PTR_PTR_02a007d8` at part_00232.c:10299; `gamedb.py callers FUN_017ebcd0` -> none | VERIFIED-DECOMP |
| CROWD-007 | `CrowdDensityGrid` ctor `FUN_014606c0` writes `+0x04 = 0` then `0x0b` after `FUN_00ac70e0`, `+0x34 = 0` and byte `+0x38 = 0`; the dtor `FUN_0145b710` frees two pointer/handle pairs at `+0x10/+0x14` and `+0x18/+0x1c` and the array `+0x08` (count u16 at `+0x0e`). | `FUN_014606c0` (part_00165.c:23399-23412); `FUN_0145b710` (part_00165.c:18890-18916) | VERIFIED-DECOMP |
| CROWD-008 | `CrowdDensityGrid` slot[09] `FUN_01453170` re-binds three parallel reference arrays from the load stream: `+0x20` ptr / `+0x26` u16 count / `+0x24` u32 cap-mask, same for `+0x28/+0x2e/+0x2c` and `+0x38/+0x3e/+0x3c`; each grow uses `(cap & 0x3fff)` and an 0x18-element threshold. | `FUN_01453170` (part_00165.c:12744-12893) | VERIFIED-DECOMP |
| CROWD-009 | `CrowdDensityGrid` slot[21] `FUN_01453660` appends a ref-counted object to the `+0x20` array and de-duplicates through `FUN_017f0500(object, this+0x40)`; slot[49] `FUN_01453e50` wraps it and then special-cases `param_1 == 9` by touching the appended element's `+0x1c` before `FUN_012d55c0`. | `FUN_01453660` (part_00165.c:12926-12964); `FUN_01453e50` (part_00165.c:13348-13364) | VERIFIED-DECOMP |
| CROWD-010 | `ActionCrowdDensity` stores exactly 0x1e bytes of authored parameters and its defaults are `+0x2c = 1.0f`, `+0x30 = 1.0f`, `+0x34 = 20.0f`, `+0x38 = 0`, `+0x3c = 1.0f`, `+0x40..+0x49` bytes = 0, read back field-by-field in slot[02]. | ctor `FUN_0158da00` (part_00178.c:7884-7900); read `FUN_0158d920` (part_00178.c:7839-7879) | VERIFIED-DECOMP |
| CROWD-011 | `ActionCrowdDensity` slot[03] `FUN_0158da90` clones the whole parameter block into a new `PTR_PTR_029a126c` instance via the descriptor factory, and its type descriptor is `PTR_PTR_029a126c`. | `FUN_0158da90` (part_00178.c:7921-7945) | VERIFIED-DECOMP |
| CROWD-012 | `ActionCrowdComposition` carries no authorable parameters: its ctor only sets `+0x08 = 1`, byte `+0x10 = 0`, slot[02] is a bare forward to the base read `FUN_018ff030`, and slot[03] clones by descriptor only. | ctor `FUN_019fea00` (part_00227.c:13213-13221); `FUN_019fb590` (part_00227.c:10445-10450); `FUN_019fea60` (part_00227.c:13242-13250) | VERIFIED-DECOMP |
| CROWD-013 | `CameraCrowdDensityParameter` is five scalars read as 0x14 contiguous bytes at `+0x04..+0x14`, defaulting to `1.0f, 0.2f, 2, 5, 2.0f`. | ctor `FUN_0052ea90` (part_00014.c:341-351); read `FUN_0052ea30` (part_00014.c:317-336); clone `FUN_0052eb10` (part_00014.c:372-387) | VERIFIED-DECOMP |
| CROWD-014 | `CameraCrowdDensityParameter` slot[16] `FUN_0053d310` builds a 0xc-byte list element (`PTR_FUN_01e4d784`) holding a ref-counted pointer copied from `this+0x04` and the value at `this+0x08`, with refcount taken on both. | `FUN_0053d310` (part_00014.c:12808-12847) | VERIFIED-DECOMP |
| CROWD-015 | `CrowdAcquisitionParams` ctor `FUN_0178f4d0` chains `FUN_007ca5a0` (base, installs `PTR_FUN_01e6f638` and two 0x20 sentinel nodes), installs `PTR_FUN_026f3758`, calls the ctor body `FUN_010c5a70` that also installs the `CrowdEntitySelector` vtable `PTR_FUN_02694e6c`, then sets u16 `+0x58 = 200`. | `FUN_0178f4d0` (part_00199.c:8835-8843); `FUN_007ca5a0` (part_00044.c:2967-3013); `FUN_010c5a70` (part_00125.c:14136-14151) | VERIFIED-DECOMP |
| CROWD-016 | `CrowdAcquisitionParams` fields are `+0x0c` object + `+0x11` u8 (from the base read `FUN_007add10`), `+0x3c` ref-counted object, and u16 `+0x58` packing 2 bits (value & 3) plus 7 bits (`(b & 0x7f) << 2`); its own type descriptor is `PTR_PTR_029f5268`. | `FUN_0178f450` (part_00199.c:8810-8830); `FUN_0178f540` (part_00199.c:8865-8880); `FUN_007add10` (part_00043.c:4494-4507); `FUN_01782920` (part_00199.c:3-7) | VERIFIED-DECOMP |
| CROWD-017 | The `local_4934[...]` block in `FUN_*` at part_00232.c:~10000-10320 is a global ordered table of type descriptors (0x452 = `PTR_PTR_02a007d8` = CrowdActor, 0x451 = `PTR_PTR_029f5268` = CrowdAcquisitionParams, 0x457 = `PTR_PTR_028bdb58` = CrowdEntitySelector clone descriptor). | part_00232.c:10298-10305 (static table), vs descriptor returns `FUN_017cd610`, `FUN_01782920`, `FUN_010b5730` | UNVERIFIED -- the table is clearly ordered-by-insertion and holds descriptor pointers, but I have not read the function that consumes it. Check: decompile the enclosing function of part_00232.c:10299 and its callers. |
| CROWD-018 | Recycling of a `CrowdActor` reuses the same descriptor factory path rather than a pool: no free-list, no `FUN_00a38120`-bypassing allocation appears in the ctor/dtor pair. | `FUN_017ebcd0` (part_00204.c:5720-5730) ctor and `FUN_017e7740` (part_00204.c:1859-1894) clone are the only allocation paths; grep PTR_PTR_02a007d8 finds the descriptor table use at part_00232.c:10299; absence of a pool field is not negative evidence. check: find the consumer of descriptor PTR_PTR_02a007d8 and read its create/destroy calls, or probe allocation counts live | UNVERIFIED -- absence of evidence |
| CROWD-019 | Every class id in this bucket is exactly `crc32(class name)` -- recomputing over all 17 names reproduces all 17 ids in `data/crowd.vtables.tsv` (e.g. `CrowdDutyRegion` -> 0x5B8B9990, `CrowdLifeStation` -> 0xF8779824). So the id column is a name hash, not an independent key. | recomputed with `zlib.crc32` over the 17 names in `data/crowd.classes.txt` vs the id column of `data/crowd.vtables.tsv` (17/17 match, 2026-10-27); `vt.py --class CrowdDutyRegion` -> 0x5B8B9990 and `vt.py --class CrowdLifeStation` -> 0xF8779824 | VERIFIED-DECOMP |
| CROWD-020 | `CrowdActor` is never allocated by anything except its own clone: the only use of its type descriptor `PTR_PTR_02a007d8` outside the getter and the registration table is `FUN_00a38120(PTR_PTR_02a007d8, param_1)` inside the clone `FUN_017e7740`; there is no spawner, pool or free-list. The parent link is the container object at `+0x38`, itself read from the stream with descriptor `PTR_PTR_02a007d0`. | `grep 02a007d8` over sp_src -> only part_00204.c:1870 (`FUN_017e7740`), part_00202.c:11517 (getter), part_00232.c:10299 (table); `FUN_017e2230` (part_00203.c:13819) reads `+0x38` with `PTR_PTR_02a007d0` | VERIFIED-DECOMP |
| CROWD-021 | The `local_4934` table in `FUN_01a66ea0` is a 4172-entry static list of type descriptors that is only *registered*: the function ends by walking it and calling `FUN_00a3f4c0(descriptor)` per entry, and `FUN_00a3f4c0` inserts each descriptor's attribute entries (`+0x56` byte count, `+0x04` entry array) into the registry object in ECX. It is not a creation path. | `FUN_01a66ea0` (part_00232.c:9183-13888, loop at 13877-13881); `FUN_00a3f4c0` (part_00068.c:2942-3104); `FUN_00a3f4c0` also called from `FUN_0058aac0`, `FUN_007f1880`, `FUN_0090cca0`, `FUN_0097cf50`, `FUN_009ef730`, `FUN_00a1d0b0`, `FUN_00a1d990`, `FUN_00a47de0` | VERIFIED-DECOMP |
| CROWD-022 | `0x026EAF88` (`CrowdLifeStation`) is a 16-slot **base** table: the ctor `FUN_016f3ea0` of `CrowdLifePickupItemStation` stores `&PTR_FUN_026eaf88` then overwrites `[this+0]` with `&PTR_FUN_026eb008`, and `FUN_016f00f0` stores `&PTR_FUN_026eaf88` then overwrites with `&PTR_FUN_026eafc8`; the dtor `FUN_016e2820` re-installs `&PTR_FUN_026eaf88` and is called by both derived dtors. | `FUN_016f3ea0` (part_00193.c:8358-8368); `FUN_016f00f0` (part_00193.c:5139-5184); `FUN_016e2820` (part_00192.c:24834-24855); `who.py 0x026EAFC8` -> `FUN_016e2970` + `FUN_016f00f0` | VERIFIED-DECOMP |
| CROWD-023 | `CrowdLifeStation` holds a ref-counted array at `+0x2c` (u16 count `+0x32`) of station-point objects (element descriptor `PTR_DAT_029cdb3c`); slot[02] `FUN_016c6c70` re-reads it from the stream, slot[03] `FUN_016e27d0` clones it, slot[05] `FUN_0169d370` returns `PTR_PTR_029cdb48`, slot[07] `FUN_016a79a0` calls vtable `+0x1c` on every element, and slot[08] `FUN_016d56c0` appends every element pointer into a caller-supplied array. | `FUN_016c6c70` (part_00192.c:1580-1603); `FUN_016e27d0` (part_00192.c:24818-24829); `FUN_0169d370` (part_00190.c:853-857); `FUN_016a79a0` (part_00190.c:9706-9722); `FUN_016d56c0` (part_00192.c:13976-14010) | VERIFIED-DECOMP |
| CROWD-024 | `CrowdLifeStation` is 16 slots: the table at `0x026EAF88+0x40 = 0x026EAFC8` is a different class (its ctor `FUN_016f00f0` and dtor body `FUN_016e2970` install it), and `0x026EAFC8+0x40 = 0x026EB008` is `CrowdLifePickupItemStation`. All three tables are 16 slots. | `FUN_016e2970` (part_00192.c:24896-24915) stores `&PTR_FUN_026eafc8`; `vt.py --class CrowdLifeStation` candidate +0x80; `vt.py --class CrowdLifePickupItemStation` candidate +0x40 | VERIFIED-DECOMP |
| CROWD-025 | `CrowdLifePickupItemStation` (head `0x026EB008`, 16 slots) derives from `CrowdLifeStation`: its ctor `FUN_016f3ea0` is the base ctor body plus a vtable swap, its slot[02] `FUN_016c6da0` is a bare forward to the base read `FUN_016c6c70`, its slot[03] `FUN_016e29e0` allocates `PTR_DAT_029cdb6c` and calls the base clone, and it only *adds* slots[09] `FUN_016b3d60`, [10] `FUN_016a7a70`, [11] `FUN_016d5bc0`; slots[07]/[08] are inherited unchanged. | `FUN_016f3ea0` (part_00193.c:8358-8368); `FUN_016c6da0` (part_00192.c:1642-1647); `FUN_016e29e0` (part_00192.c:24920-24928); vtable dump `0x026EB008` slots 7/8 = 0x016A79A0/0x016D56C0 | VERIFIED-DECOMP |
| CROWD-026 | `CrowdLifePickupItemStation` slot[09] `FUN_016b3d60` is the only place in the bucket that *creates* entities: per station point it allocates a 0x60-byte object (`FUN_00a085b0(0x60,4,..)` + `FUN_004061f0(0x60,4,..)` + `FUN_00501d70`), hands it to the allocator callback at `param_1[1]`, moves the ref-counted object from `point+0x88` into the new object's `+0xa0`, sets bit 0 of its `+0x38`, and stores the new object at `point+0x80`. | `FUN_016b3d60` (part_00191.c:8978-9032) | VERIFIED-DECOMP |
| CROWD-027 | `CrowdDensityMap` is 14 slots: slot[14] (`0x026C3E78`) is a different class whose dtor body `FUN_014450e0` installs that head; ctor `FUN_01449fd0` sets `+0x04 = 0`, `+0x10..+0x1c = 0`, `+0x20 = &DAT_04dd5f8c`, `+0x24 = 0`, and dtor `FUN_01440bf0` frees `+0x28` (guarded by bit 0x1e of `+0x30`) and drops the refcount on `+0x20`. | `FUN_01449fd0` (part_00165.c:5123-5136); `FUN_01440bf0` (part_00164.c:14527-14552); `FUN_0144eae0` (part_00165.c:9563-9571) + `who.py 0x026C3E78` -> `FUN_014450e0` | VERIFIED-DECOMP |
| CROWD-028 | `CrowdDensityMap` slot[02] `FUN_0145d380` reads a 4-dword block into `+0x10..+0x1c`, a u32 into `+0x24`, a ref-counted object into `+0x20` (hash 0xfbb63e47, descriptor `PTR_PTR_0296add4`) and a counted array into `+0x28` (u16 count `+0x2c`, descriptor `PTR_PTR_0296ade0`). | `FUN_0145d380` (part_00165.c:20296-20328) | VERIFIED-DECOMP |
| CROWD-029 | `CrowdDensityMap` slot[07] `FUN_01452db0` calls the `FakeCrowdComponent` type-descriptor getter `FUN_011a1ce0` (which returns `PTR_PTR_028de6cc`) and feeds that descriptor to `FUN_00718b20`, after testing the word pair at `+0x20`; the semantics of `FUN_00718b20` are not established. | `FUN_01452db0` (part_00165.c:12605-12626); `FUN_011a1ce0` (part_00134.c:1162-1166) is FakeCrowdComponent slot[05] | VERIFIED-DECOMP (call only; meaning of `FUN_00718b20` UNVERIFIED) |
| CROWD-030 | `CrowdDutyRegion` is 16 slots -- the following dwords at `0x026BC2B8` are not code pointers (0x004244B0 then the UTF-16 pairs 0x006F0067/0x006F0074/0x00610050/0x00730075, i.e. odd addresses that cannot be function starts, and `vt.py` resolves none of them). Ctor `FUN_013cec20` sets `+0x40 = 0`, byte `+0x4c = 1`; dtor `FUN_013ca230` destroys the 0x14-stride array at `+0x44` (u16 count `+0x4a`) and frees `+0x48`. | `FUN_013cec20` (part_00159.c:6960-6970); `FUN_013ca230` (part_00159.c:3478-3495); `vt.py --class CrowdDutyRegion` slots [16..20] | VERIFIED-DECOMP |
| CROWD-031 | `CrowdDutyRegion` slot[02] `FUN_013b1810` reads u32 `+0x40`, byte `+0x4c`, then deserialises the array at `+0x44` of 0x14-byte elements (element descriptor `PTR_PTR_029469c0`); slot[07] `FUN_0139d070` walks that array and calls vtable `+0x1c` on each element's `+0xc` pointer. | `FUN_013b1810` (part_00158.c:2432-2476); `FUN_0139d070` (part_00156.c:8511-8527) | VERIFIED-DECOMP |
| CROWD-032 | `CrowdFractionCharacterGroup` is 16 slots (next head `0x026BBEE0` at +0x40, whose slot-0 `FUN_013c4190` installs it). Ctor `FUN_013c3dc0` sets `+0x04 = 0`, `+0x08 = 0` and calls `FUN_006ade00(3)`; dtor body `FUN_013bb230` frees the array at `+0x0c` (flags `+0x10`) and then swaps to the base table `PTR_FUN_026b98a0` before the base dtor `FUN_009ee2a0`. | `FUN_013c3dc0` (part_00158.c:16861-16871); `FUN_013bb230` (part_00158.c:9891-9908); `vt.py` candidate +0x40 | VERIFIED-DECOMP |
| CROWD-033 | `CrowdFractionCharacterGroup` slot[02] `FUN_013ad890` re-reads the array at `+0x0c` (u16 count `+0x12`, element descriptor `PTR_PTR_029469a0`) plus a sub-object at `+0x14` (descriptor `PTR_PTR_029469a4`); slot[07] `FUN_013a3a90` either calls vtable `+0x3c` on each element or `FUN_006abf60(elem,0)` depending on `FUN_0194afb0(this+0x08)`, then calls vtable `+0x1c` on each element; slot[14] `FUN_017fd890` returns the constant 2; slot[15] `FUN_013a3b30` runs `FUN_006b0570` over the array when `+0x08 != 0`. | `FUN_013ad890` (part_00157.c:13849-13879); `FUN_013a3a90` (part_00157.c:4799-4835); `FUN_017fd890` (part_00204.c:20451-20455); `FUN_013a3b30` (part_00157.c:4840-4859) | VERIFIED-DECOMP |
| CROWD-034 | `CrowdInfectionSettings` is 22 slots (the walk stops at a zero dword at `0x026B50B8`) and is a pure 6-dword parameter block: ctor `FUN_01358500` defaults `+0x10 = 5`, `+0x14 = 10`, `+0x18 = 0`, `+0x1c = 10.0f`, `+0x20 = 0.5f`, `+0x24 = 1.0f`; slot[02] reads exactly 6 dwords into those offsets; slot[03] clones them with `FUN_00a38120(PTR_PTR_029322d8, param_1)` and slot[05] is the 6-byte getter `mov eax,[0x029322d8]; ret`, i.e. the same descriptor. | `FUN_01358500` (part_00153.c:1307-1319); `FUN_01358490` (part_00153.c:1280-1302); `FUN_01358590` (part_00153.c:1340-1355); bytes `a1 d8229302 c3` for `0x0134C930` in `data/vt_gap_functions.tsv` | VERIFIED-DECOMP |
| CROWD-035 | `FakeCrowdComponent` is 25 slots: slots[25..30] decode as UTF-16 text (0x00640061, 0x00430064, 0x006E0061, 0x006F006E, 0x0041006E, 0x006D006D = 'd','a','d','C','a','n','n','o','n','A','m','m'), not function starts. | `vt.py --class FakeCrowdComponent` slots [25..30]; `data/vt_gap_functions.tsv` has no entry for those addresses | VERIFIED-DECOMP |
| CROWD-036 | `FakeCrowdComponent` ctor `FUN_011e45f0` (base `FUN_005d3840`, a component) sets `+0x80 = 400.0f` and `+0x8c/+0x90/+0x94 = 0` and prints `"FakeCrowdMember size: %d\n"` with 0x110 -- the member record size -- on construction. | `FUN_011e45f0` (part_00136.c:25131-25147) | VERIFIED-DECOMP |
| CROWD-037 | `FakeCrowdComponent` owns an array of member-object pointers at `+0x10` (flags `+0x14`, u16 count `+0x16`, element descriptor `PTR_PTR_028de6c0`) plus a ref-counted object at `+0x20` (descriptor `PTR_PTR_028de6c4`); slot[02] `FUN_011bb600` reads both, slot[03] `FUN_011d4030` clones both into a new `PTR_PTR_028de6cc` instance (its own type, also returned by slot[05] `FUN_011a1ce0`), and the dtor `FUN_011e4670` frees `+0x10`, runs `FUN_011d6620` and the `CrowdDensityGrid` dtor body `FUN_0145b710`. | `FUN_011bb600` (part_00135.c:12238-12262); `FUN_011d4030` (part_00136.c:12895-12909); `FUN_011e4670` (part_00136.c:25152-25169); `FUN_011a1ce0` (part_00134.c:1162-1166) | VERIFIED-DECOMP |
| CROWD-038 | `FakeCrowdComponent` forwards entity lifecycle calls to every member: slot[07] `FUN_011a9e40` calls member vtable `+0x1c` on all members and on the `+0x20` object; slot[14] `FUN_011c4a40(param)` stores `param` at `+0x90`, copies `FUN_0194afb0(param)+0x6c` into `+0x94`, then calls member vtable `+0x20(param)`; slot[16] `FUN_011c4ab0(param)` calls `FUN_0070e8b0(this)` and member vtable `+0x28(param)`. | `FUN_011a9e40` (part_00134.c:7385-7402); `FUN_011c4a40` (part_00136.c:687-709); `FUN_011c4ab0` (part_00136.c:714-730) | VERIFIED-DECOMP |
| CROWD-039 | `FakeCrowdHerder` owns a **flat array of 0x110-byte `FakeCrowdMember` records** at `+0xac` with u16 count at `+0xb2`: slot[07] `FUN_011b2300` walks it with stride 0x110 (base `+0xac`, end = base + count*0x110). The dtor `FUN_011d38b0` does not touch that array; it destroys the stride-8 array at `+0x248` (u16 count `+0x24e`, flags `+0x24c`, elements via `FUN_00578600`) and frees `+0x240`, `+0x238`, `+0x230`, `+0x64`, `+0x0c`, `+0x04` and the ref-counted `+0x280`, `+0x70`. | `FUN_011b2300` (part_00135.c:4220-4272, loop `iVar4 = *(ushort*)(in_ECX+0xb2) * 0x110 + *(int*)(in_ECX+0xac)`); `FUN_011d38b0` (part_00136.c:12543-12612) | VERIFIED-DECOMP |
| CROWD-040 | `FakeCrowdHerder` slot[07] `FUN_011b2300` is a full teardown: notify array `+0x04` (u16 count `+0x0a`) and `+0x0c` (u16 count `+0x12`) elements via vtable `+0x1c`, reset `+0x70` back to `&DAT_04dd5f8c`, destroy the 0x110-stride array at `+0xac`, and call `FUN_0054b3e0` only if bit 10 of the u16 at `+0xc0` is set. | `FUN_011b2300` (part_00135.c:4220-4272) | VERIFIED-DECOMP |
| CROWD-041 | `FakeCrowdHerder` slot[08] `FUN_011a1c50` writes two caller values to `+0x278`/`+0x27c`; slot[09] `FUN_011cc4f0` writes one to `+0x278` then calls `FUN_011c3a40`; slot[10] `FUN_011cc510` zeroes u16 `+0x236`, `+0x23e`, `+0x246` and u32 `+0x270`, `+0x274`, `+0x278`. | `FUN_011a1c50` (part_00134.c:1116-1124); `FUN_011cc4f0` (part_00136.c:7076-7084); `FUN_011cc510` (part_00136.c:7089-7102) | VERIFIED-DECOMP |
| CROWD-042 | `FakeCrowdHerder` ctor `FUN_011d71d0` initialises a large authored block, not a reflection trio: verified defaults include `+0x14 = 0x118`, `+0x1c = 0.9f`, `+0x20 = 0.4f`, `+0x3c = 2.5f`, `+0x40 = 5.0f`, `+0x4c = 0.95f`, `+0x54 = 35.0f`, u16 `+0xb4 = 0x100`, `+0xb8 = 0x100`, `+0xba = 0x100`, byte `+0xb6 = 1`, `+0xb7 = 1`, byte `+0xbc = 1`; slot[02] is a 143-line loader (`FUN_011b9c80`) that was not read in full. | `FUN_011d71d0` (part_00136.c:15721-15843); `FUN_011b9c80` (part_00135.c:11002-11145) listed but unread | VERIFIED-DECOMP (defaults) ; slot[02] content UNVERIFIED |
| CROWD-043 | `GcLComplexCrowdLife` ctor `FUN_01094000` sets `+0x64 = 0.1f`, byte `+0x6b = 0`, u16 `+0x68 = 0`, `+0x60 = 0`, masks byte `+0x6a` with 0xf8, and calls `FUN_01135490(1)` twice; the dtor `FUN_0108f6f0` frees arrays at `+0x484` (u16 count `+0x48a`, stride 4), `+0x47c` (flags `+0x480`), `+0x274` (flags `+0x278`), `+0x6c` (flags `+0x70`) and the ref-counted `+0x60`, so instances are at least 0x48c bytes. | `FUN_01094000` (part_00123.c:8114-8135); `FUN_0108f6f0` (part_00123.c:4229-4269) | VERIFIED-DECOMP |
| CROWD-044 | `GcLComplexCrowdLife` slot[23] `FUN_01078d10(entity*, x)` forwards to `(+0x60)->vtable+0x34`, calls the base `FUN_0064aae0(param_1,param_2)`, then searches the arrays at `+0x6c` (u16 count `+0x72`) and `+0x274` (u16 count `+0x27a`) for `*entity` and removes the match with `FUN_01072cb0`; slot[26] `FUN_01078ca0` first stores `this` at `(+0x60)[3]` and then calls `(+0x60)->vtable+0x28(param)`. | `FUN_01078d10` (part_00122.c:10959-11033); `FUN_01078ca0` (part_00122.c:10930-10954) | VERIFIED-DECOMP |
| CROWD-045 | `CrowdLifeConfigurationPatrolPath` ctor `FUN_0107a4f0` installs **two** vtables -- `0x02691CC0` at `+0x00` and `0x0268F3D0` at `+0x04` -- plus a member vtable `0x02691C10` at `+0xb4`, and defaults `+0x34 = &DAT_04dd5f8c`, `+0x38 = 0.5f`, `+0x3c = 4.0f`, u16 `+0xb2 = 0x100`, u16 `+0xb0` bits 4-8 set from separate bytes. | `FUN_0107a4f0` (part_00122.c:12258-12287) | VERIFIED-DECOMP |
| CROWD-046 | `CrowdLifeConfigurationPatrolPath` slot[02] `FUN_01064800` reads the array at `+0x10` (u16 count `+0x16`, element descriptor `PTR_PTR_028af28c`), a ref-counted object at `+0x18` (`PTR_PTR_028af290`), an object at `+0x34` (hash 0xe9bc901c, `PTR_PTR_028af294`), packs 4 low bits plus 5 one-bit flags into u16 `+0xb0`, reads u32 `+0x38`/`+0x3c` and a sub-object at `+0x98` (`PTR_PTR_028af2bc`). | `FUN_01064800` (part_00121.c:12210-12267) | VERIFIED-DECOMP |
| CROWD-047 | `GcLComplexCrowdLife` vtable length is **disputed**: `vt.py` walks 30 slots and stops at a zero dword, but slot[29] `0x01098760(byte)` is dtor-shaped (`byte param_1` + delete) and its own table head `0x0269231C` has 0 references anywhere, so 29 and 30 are both consistent with the evidence. Not resolved. | `vt.py --class GcLComplexCrowdLife` (slots=30, no candidate); `who.py 0x0269231C` -> 0 references | **SETTLED 2026-10-27 (C2): 29.** The head is 0x0269233C, not 0x0269231C (+0x74, not +0x54); `FUN_01091ff0` stores it at `0x01091FF8`, and slot 29's `FUN_01098760` only defers to that dtor. `LENGTHS.tsv`. |
| CROWD-048 | `CrowdEntitySelector` vtable 0x02694E6C is **8 slots**, not the 22 the walk reports: ctor `FUN_010c5a70` stores the head at `0x010C5A79` and its last field write is `+0x18`, matching the 0x1C class record; the next dword head 0x02694E8C (+0x20) is a different class installed by its own ctor at `0x010C5AE9` (three 0x110 members, getter 0x028BDB88 vs 0x028BDB58). CROWD-001 and CROWD-002 attribute that neighbour's fields to this class; CROWD-003 is unaffected. | `data/disva.py installs 0x02694E6C` (3 sites: 0x010B579A dtor, 0x010C5A79 ctor, 0x010D7FDD factory) and `installs 0x02694E8C` (0x010B5B5D, 0x010C5AE9); `data/lengths_probe.py 0x02694E6C 30` | VERIFIED-STATIC |

## Data layouts (evidence only)
| type | offset | field | size | write site | read site | grade |
|---|---|--:|---|---|---|---|
| CrowdActor | +0x04 | constant 0x78 (class/type tag) | u32 | `FUN_017ebcd0` | - | VERIFIED-DECOMP |
| CrowdActor | +0x18 | value copied from stream | u32 | `FUN_017e7740` / `FUN_017e2230` | `FUN_017ebd40` (as arg to vtable+0x74) | VERIFIED-DECOMP |
| CrowdActor | +0x30 | owned array of ref-counted ptr | ptr | `FUN_017e2230`, `FUN_017ebd40` | `FUN_017e78c0`, dtor | VERIFIED-DECOMP |
| CrowdActor | +0x34 | flags + 0x3fff capacity mask | u32 | `FUN_017ebd40` | dtor, `FUN_017e22e0` | VERIFIED-DECOMP |
| CrowdActor | +0x36 | element count | u16 | `FUN_017ebd40` | `FUN_017e78c0`, `FUN_017e22e0` | VERIFIED-DECOMP |
| CrowdActor | +0x38 | container/owner object (ref-counted) | ptr | ctor=0, `FUN_017e2230` | `FUN_017ebd40`, slots 17/18 | VERIFIED-DECOMP |
| CrowdActor | +0x3c | flag byte | u8 | ctor=1, `FUN_017e2230` | `FUN_017e7740` | VERIFIED-DECOMP |
| CrowdEntitySelector | +0x08 | ref-counted object | ptr | ctor=0 | dtor `FUN_010c5bc0` | VERIFIED-DECOMP |
| CrowdEntitySelector | +0x0c | u32 | u32 | `FUN_010b56d0` | `FUN_010b5730` | VERIFIED-DECOMP |
| CrowdEntitySelector | +0x10 | FakeCrowdMember #1 (0x110) | 0x110 | `FUN_010b5970` | `FUN_010c5bc0` | VERIFIED-DECOMP |
| CrowdEntitySelector | +0x120 | FakeCrowdMember #2 | 0x110 | `FUN_010b5970` | `FUN_010c5bc0` | VERIFIED-DECOMP |
| CrowdEntitySelector | +0x230 | FakeCrowdMember #3 | 0x110 | `FUN_010b5970` | `FUN_010c5bc0` | VERIFIED-DECOMP |
| CrowdEntitySelector | +0x344..+0x354 | five u32 params | 5*u32 | `FUN_010b5970` | `FUN_010b5a70` | VERIFIED-DECOMP |
| CrowdEntitySelector | +0x358 | ref-counted object | ptr | `FUN_010b5970` | dtor `FUN_010c5bc0` | VERIFIED-DECOMP |
| CrowdDensityGrid | +0x20 / +0x24 / +0x26 | array ptr / cap-mask / u16 count | - | `FUN_01453170`, `FUN_01453660` | `FUN_01453170` | VERIFIED-DECOMP |
| CrowdDensityGrid | +0x28 / +0x2c / +0x2e | array ptr / cap-mask / u16 count | - | `FUN_01453170` | `FUN_01453170` | VERIFIED-DECOMP |
| CrowdDensityGrid | +0x38 / +0x3c / +0x3e | array ptr / cap-mask / u16 count | - | `FUN_01453170` | `FUN_01453170` | VERIFIED-DECOMP |
| CrowdDensityGrid | +0x40 | de-dup container | object | - | `FUN_01453660` | VERIFIED-DECOMP |
| ActionCrowdDensity | +0x2c,+0x30,+0x34,+0x3c | floats (1.0, 1.0, 20.0, 1.0) | f32 | ctor / `FUN_0158da90` | `FUN_0158d920` (stream) | VERIFIED-DECOMP |
| ActionCrowdDensity | +0x40..+0x49 | 10 flag bytes | u8 | ctor / `FUN_0158da90` | `FUN_0158d920` (stream) | VERIFIED-DECOMP |
| CameraCrowdDensityParameter | +0x04,+0x08,+0x14 | 1.0f, 0.2f, 2.0f | f32 | ctor | `FUN_0052ea30` | VERIFIED-DECOMP |
| CameraCrowdDensityParameter | +0x0c,+0x10 | 2, 5 | i32 | ctor | `FUN_0052ea30` | VERIFIED-DECOMP |
| CrowdAcquisitionParams | +0x3c | ref-counted object | ptr | `FUN_0178f450` | `FUN_0178f540` | VERIFIED-DECOMP |
| CrowdAcquisitionParams | +0x58 | u16 bitfield: bits0-1, bits2-8 | u16 | ctor=200, `FUN_0178f450` | `FUN_0178f540` | VERIFIED-DECOMP |
| CrowdLifeStation | +0x2c / +0x30 / +0x32 | station-point array ptr / cap-flags / u16 count | - | `FUN_016c6c70` | `FUN_016a79a0`, `FUN_016d56c0`, `FUN_016e2820` | VERIFIED-DECOMP |
| CrowdLifePickupItemStation | point +0x80 / +0x84 / +0x88 | spawned pickup object / copied value / ref-counted source | - | `FUN_016b3d60` | - | VERIFIED-DECOMP |
| CrowdDensityMap | +0x10..+0x1c | 4 dwords read from stream | 0x10 | `FUN_0145d380` | - | VERIFIED-DECOMP |
| CrowdDensityMap | +0x20 | ref-counted object (descriptor PTR_PTR_0296add4) | ptr | ctor = sentinel, `FUN_0145d380` | `FUN_01440bf0`, `FUN_01452db0` | VERIFIED-DECOMP |
| CrowdDensityMap | +0x24 | u32 | u32 | `FUN_0145d380` | - | VERIFIED-DECOMP |
| CrowdDensityMap | +0x28 / +0x2c | array ptr / u16 count (PTR_PTR_0296ade0) | - | `FUN_0145d380` | `FUN_01440bf0` | VERIFIED-DECOMP |
| CrowdDensityMap | +0x30 | flags, bit 0x1e gates freeing +0x28 | u32 | - | `FUN_01440bf0` | VERIFIED-DECOMP |
| CrowdDutyRegion | +0x40 | u32 authored value | u32 | ctor=0, `FUN_013b1810` | `FUN_013b1810` | VERIFIED-DECOMP |
| CrowdDutyRegion | +0x44 / +0x48 / +0x4a | 0x14-stride element array ptr / cap-flags / u16 count | - | `FUN_013b1810` | `FUN_0139d070`, `FUN_013ca230` | VERIFIED-DECOMP |
| CrowdDutyRegion | +0x4c | flag byte (ctor 1, read from stream) | u8 | ctor=1, `FUN_013b1810` | `FUN_013b1810` | VERIFIED-DECOMP |
| CrowdFractionCharacterGroup | +0x0c / +0x10 / +0x12 | member-pointer array / cap-flags / u16 count | - | `FUN_013ad890` | `FUN_013a3a90`, `FUN_013a3b30`, `FUN_013bb230` | VERIFIED-DECOMP |
| CrowdFractionCharacterGroup | +0x14 | sub-object (descriptor PTR_PTR_029469a4) | - | `FUN_013ad890` | - | VERIFIED-DECOMP |
| CrowdInfectionSettings | +0x10,+0x14,+0x18 | 5, 10, 0 | i32 | ctor, `FUN_01358490` | `FUN_01358490` | VERIFIED-DECOMP |
| CrowdInfectionSettings | +0x1c,+0x20,+0x24 | 10.0f, 0.5f, 1.0f | f32 | ctor, `FUN_01358490` | `FUN_01358490` | VERIFIED-DECOMP |
| FakeCrowdComponent | +0x10 / +0x14 / +0x16 | member-pointer array / cap-flags / u16 count | - | `FUN_011bb600` | `FUN_011a9e40`, `FUN_011e4670` | VERIFIED-DECOMP |
| FakeCrowdComponent | +0x20 | ref-counted object (descriptor PTR_PTR_028de6c4) | ptr | `FUN_011bb600` | `FUN_011a9e40` | VERIFIED-DECOMP |
| FakeCrowdComponent | +0x80 | 400.0f | f32 | ctor | - | VERIFIED-DECOMP |
| FakeCrowdComponent | +0x90 / +0x94 | attach context / copied from entity+0x6c | u32 | `FUN_011c4a40`, `FUN_011a1cf0` | - | VERIFIED-DECOMP |
| FakeCrowdHerder | +0xac / +0xb2 | array of 0x110-byte FakeCrowdMember / u16 count | - | - | `FUN_011b2300` | VERIFIED-DECOMP |
| FakeCrowdHerder | +0x248 / +0x24c / +0x24e | stride-8 array / cap-flags / u16 count | - | - | `FUN_011d38b0` | VERIFIED-DECOMP |
| FakeCrowdHerder | +0x278 / +0x27c | two caller-supplied dwords | u32 | `FUN_011a1c50`, `FUN_011cc4f0` | - | VERIFIED-DECOMP |
| FakeCrowdHerder | +0x236,+0x23e,+0x246 / +0x270,+0x274 | u16 counters / u32 values reset together | - | `FUN_011cc510` | - | VERIFIED-DECOMP |
| FakeCrowdHerder | +0xc0 | flags, bit 10 gates `FUN_0054b3e0` | u16 | - | `FUN_011b2300` | VERIFIED-DECOMP |
| GcLComplexCrowdLife | +0x60 | ref-counted owner object (vtable +0x28/+0x34 used) | ptr | ctor=0 | `FUN_01078ca0`, `FUN_01078d10`, `FUN_0108f6f0` | VERIFIED-DECOMP |
| GcLComplexCrowdLife | +0x6c / +0x70 / +0x72 | entity array / cap-flags / u16 count | - | - | `FUN_01078d10`, `FUN_0108f6f0` | VERIFIED-DECOMP |
| GcLComplexCrowdLife | +0x274 / +0x278 / +0x27a | entity array / cap-flags / u16 count | - | - | `FUN_01078d10`, `FUN_0108f6f0` | VERIFIED-DECOMP |
| GcLComplexCrowdLife | +0x484 / +0x488 / +0x48a | array / cap-flags / u16 count (stride 4) | - | - | `FUN_0108f6f0` | VERIFIED-DECOMP |
| CrowdLifeConfigurationPatrolPath | +0x04 | second vtable PTR_FUN_0268F3D0 | ptr | ctor | - | VERIFIED-DECOMP |
| CrowdLifeConfigurationPatrolPath | +0x10 / +0x16 | point array / u16 count (PTR_PTR_028af28c) | - | `FUN_01064800` | - | VERIFIED-DECOMP |
| CrowdLifeConfigurationPatrolPath | +0x34 | object (descriptor PTR_PTR_028af294, hash 0xe9bc901c) | - | ctor = sentinel, `FUN_01064800` | - | VERIFIED-DECOMP |
| CrowdLifeConfigurationPatrolPath | +0x38 / +0x3c | 0.5f / 4.0f then stream dwords | f32 | ctor, `FUN_01064800` | - | VERIFIED-DECOMP |
| CrowdLifeConfigurationPatrolPath | +0xb0 | u16 bitfield: bits0-3 value, bits4-8 five flags | u16 | ctor, `FUN_01064800` | - | VERIFIED-DECOMP |
| CrowdLifeConfigurationPatrolPath | +0xb2 | u16 = 0x100 | u16 | ctor | - | VERIFIED-DECOMP |
| CrowdLifeConfigurationPatrolPath | +0xb4 | member-object vtable PTR_FUN_02691C10 | ptr | ctor | - | VERIFIED-DECOMP |

## Function naming map
| address | old name | new name | evidence |
|---|---|---|---|
| 0x017EBCD0 | FUN_017ebcd0 | `Crowd_CrowdActor_Construct` | part_00204.c:5720-5730 |
| 0x017E7820 | FUN_017e7820 | `Crowd_CrowdActor_Destruct` | part_00204.c:1899-1924 |
| 0x017EBD10 | FUN_017ebd10 | `Crowd_CrowdActor_Delete` | part_00204.c:5735-5743 |
| 0x017E2230 | FUN_017e2230 | `Crowd_CrowdActor_ReadStream` | part_00203.c:13795-13826 |
| 0x017E7740 | FUN_017e7740 | `Crowd_CrowdActor_Clone` | part_00204.c:1859-1894 |
| 0x017EBD40 | FUN_017ebd40 | `Crowd_CrowdActor_CopyContainerChildren` | part_00204.c:5748-5823 |
| 0x017E78C0 | FUN_017e78c0 | `Crowd_CrowdActor_CollectLiveChildren` | part_00204.c:1929-1970 |
| 0x017E22E0 | FUN_017e22e0 | `Crowd_CrowdActor_ClearChildren` | part_00203.c:13831-13845 |
| 0x017CD610 | FUN_017cd610 | `Crowd_CrowdActor_GetTypeDescriptor` | part_00202.c:11514-11518 |
| 0x010C5A70 | FUN_010c5a70 | `Crowd_CrowdEntitySelector_Construct` | part_00125.c:14136-14151 |
| 0x010B5790 | FUN_010b5790 | `Crowd_CrowdEntitySelector_Destruct` | part_00124.c:10189-10219 |
| 0x010B56D0 | FUN_010b56d0 | `Crowd_CrowdEntitySelector_ReadStreamShort` | part_00124.c:10144-10164 |
| 0x010B5730 | FUN_010b5730 | `Crowd_CrowdEntitySelector_CloneShort` | part_00124.c:10169-10184 |
| 0x010B5970 | FUN_010b5970 | `Crowd_CrowdEntitySelector_ReadStream` | part_00124.c:10307-10333 |
| 0x010B5A70 | FUN_010b5a70 | `Crowd_CrowdEntitySelector_Clone` | part_00124.c:10338-10358 |
| 0x010C5BC0 | FUN_010c5bc0 | `Crowd_CrowdEntitySelector_Reset` | part_00125.c:14214-14247 |
| 0x014606C0 | FUN_014606c0 | `Crowd_CrowdDensityGrid_Construct` | part_00165.c:23399-23412 |
| 0x0145B710 | FUN_0145b710 | `Crowd_CrowdDensityGrid_Destruct` | part_00165.c:18890-18916 |
| 0x01453170 | FUN_01453170 | `Crowd_CrowdDensityGrid_BindRefArrays` | part_00165.c:12744-12893 |
| 0x01453660 | FUN_01453660 | `Crowd_CrowdDensityGrid_AddUniqueRef` | part_00165.c:12926-12964 |
| 0x01453E50 | FUN_01453e50 | `Crowd_CrowdDensityGrid_AddRefAndClassify` | part_00165.c:13348-13364 |
| 0x0158DA00 | FUN_0158da00 | `Crowd_ActionCrowdDensity_Construct` | part_00178.c:7884-7900 |
| 0x0158D920 | FUN_0158d920 | `Crowd_ActionCrowdDensity_ReadStream` | part_00178.c:7839-7879 |
| 0x0158DA90 | FUN_0158da90 | `Crowd_ActionCrowdDensity_Clone` | part_00178.c:7921-7945 |
| 0x019FEA00 | FUN_019fea00 | `Crowd_ActionCrowdComposition_Construct` | part_00227.c:13213-13221 |
| 0x0052EA90 | FUN_0052ea90 | `Crowd_CameraCrowdDensityParameter_Construct` | part_00014.c:341-351 |
| 0x0052EA30 | FUN_0052ea30 | `Crowd_CameraCrowdDensityParameter_ReadStream` | part_00014.c:317-336 |
| 0x0052EB10 | FUN_0052eb10 | `Crowd_CameraCrowdDensityParameter_Clone` | part_00014.c:372-387 |
| 0x0053D310 | FUN_0053d310 | `Crowd_CameraCrowdDensityParameter_MakeListElement` | part_00014.c:12808-12847 |
| 0x0178F4D0 | FUN_0178f4d0 | `Crowd_CrowdAcquisitionParams_Construct` | part_00199.c:8835-8843 |
| 0x0178F450 | FUN_0178f450 | `Crowd_CrowdAcquisitionParams_ReadStream` | part_00199.c:8810-8830 |
| 0x0178F540 | FUN_0178f540 | `Crowd_CrowdAcquisitionParams_Clone` | part_00199.c:8865-8880 |
| 0x01782920 | FUN_01782920 | `Crowd_CrowdAcquisitionParams_GetTypeDescriptor` | part_00199.c:3-7 |
| 0x016E2820 | FUN_016e2820 | `Crowd_CrowdLifeStation_Destruct` | part_00192.c:24834-24855 |
| 0x016C6C70 | FUN_016c6c70 | `Crowd_CrowdLifeStation_ReadStream` | part_00192.c:1580-1603 |
| 0x016E27D0 | FUN_016e27d0 | `Crowd_CrowdLifeStation_Clone` | part_00192.c:24818-24829 |
| 0x0169D370 | FUN_0169d370 | `Crowd_CrowdLifeStation_GetTypeDescriptor` | part_00190.c:853-857 |
| 0x016A79A0 | FUN_016a79a0 | `Crowd_CrowdLifeStation_NotifyPoints` | part_00190.c:9706-9722 |
| 0x016D56C0 | FUN_016d56c0 | `Crowd_CrowdLifeStation_CollectPoints` | part_00192.c:13976-14010 |
| 0x016F3EA0 | FUN_016f3ea0 | `Crowd_CrowdLifePickupItemStation_ConstructBase` | part_00193.c:8358-8368 |
| 0x016F01D0 | FUN_016f01d0 | `Crowd_CrowdLifePickupItemStation_Destruct` | part_00193.c:5202-5213 |
| 0x016E29E0 | FUN_016e29e0 | `Crowd_CrowdLifePickupItemStation_Clone` | part_00192.c:24920-24928 |
| 0x016B3D60 | FUN_016b3d60 | `Crowd_CrowdLifePickupItemStation_SpawnPickups` | part_00191.c:8978-9032 |
| 0x01449FD0 | FUN_01449fd0 | `Crowd_CrowdDensityMap_Construct` | part_00165.c:5123-5136 |
| 0x01440BF0 | FUN_01440bf0 | `Crowd_CrowdDensityMap_Destruct` | part_00164.c:14527-14552 |
| 0x0145D380 | FUN_0145d380 | `Crowd_CrowdDensityMap_ReadStream` | part_00165.c:20296-20328 |
| 0x01452DB0 | FUN_01452db0 | `Crowd_CrowdDensityMap_ResolveFakeCrowdComponent` | part_00165.c:12605-12626 |
| 0x013CEC20 | FUN_013cec20 | `Crowd_CrowdDutyRegion_Construct` | part_00159.c:6960-6970 |
| 0x013CA230 | FUN_013ca230 | `Crowd_CrowdDutyRegion_Destruct` | part_00159.c:3478-3495 |
| 0x013B1810 | FUN_013b1810 | `Crowd_CrowdDutyRegion_ReadStream` | part_00158.c:2432-2476 |
| 0x0139D070 | FUN_0139d070 | `Crowd_CrowdDutyRegion_NotifyElements` | part_00156.c:8511-8527 |
| 0x013C3DC0 | FUN_013c3dc0 | `Crowd_CrowdFractionCharacterGroup_Construct` | part_00158.c:16861-16871 |
| 0x013BB230 | FUN_013bb230 | `Crowd_CrowdFractionCharacterGroup_Destruct` | part_00158.c:9891-9908 |
| 0x013AD890 | FUN_013ad890 | `Crowd_CrowdFractionCharacterGroup_ReadStream` | part_00157.c:13849-13879 |
| 0x013A3A90 | FUN_013a3a90 | `Crowd_CrowdFractionCharacterGroup_UpdateMembers` | part_00157.c:4799-4835 |
| 0x013A3B30 | FUN_013a3b30 | `Crowd_CrowdFractionCharacterGroup_ReleaseMembers` | part_00157.c:4840-4859 |
| 0x01358500 | FUN_01358500 | `Crowd_CrowdInfectionSettings_Construct` | part_00153.c:1307-1319 |
| 0x01358490 | FUN_01358490 | `Crowd_CrowdInfectionSettings_ReadStream` | part_00153.c:1280-1302 |
| 0x01358590 | FUN_01358590 | `Crowd_CrowdInfectionSettings_Clone` | part_00153.c:1340-1355 |
| 0x011E45F0 | FUN_011e45f0 | `Crowd_FakeCrowdComponent_Construct` | part_00136.c:25131-25147 |
| 0x011E4670 | FUN_011e4670 | `Crowd_FakeCrowdComponent_Destruct` | part_00136.c:25152-25169 |
| 0x011BB600 | FUN_011bb600 | `Crowd_FakeCrowdComponent_ReadStream` | part_00135.c:12238-12262 |
| 0x011D4030 | FUN_011d4030 | `Crowd_FakeCrowdComponent_Clone` | part_00136.c:12895-12909 |
| 0x011A1CE0 | FUN_011a1ce0 | `Crowd_FakeCrowdComponent_GetTypeDescriptor` | part_00134.c:1162-1166 |
| 0x011A9E40 | FUN_011a9e40 | `Crowd_FakeCrowdComponent_NotifyMembers` | part_00134.c:7385-7402 |
| 0x011C4A40 | FUN_011c4a40 | `Crowd_FakeCrowdComponent_AttachMembers` | part_00136.c:687-709 |
| 0x011A1CF0 | FUN_011a1cf0 | `Crowd_FakeCrowdComponent_AttachNoForward` | part_00134.c:1171-1186 |
| 0x011C4AB0 | FUN_011c4ab0 | `Crowd_FakeCrowdComponent_DetachMembers` | part_00136.c:714-730 |
| 0x011D71D0 | FUN_011d71d0 | `Crowd_FakeCrowdHerder_Construct` | part_00136.c:15721-15843 |
| 0x011D38B0 | FUN_011d38b0 | `Crowd_FakeCrowdHerder_Destruct` | part_00136.c:12543-12612 |
| 0x011B2300 | FUN_011b2300 | `Crowd_FakeCrowdHerder_Teardown` | part_00135.c:4220-4272 |
| 0x011A1C50 | FUN_011a1c50 | `Crowd_FakeCrowdHerder_SetTwoParams` | part_00134.c:1116-1124 |
| 0x011CC4F0 | FUN_011cc4f0 | `Crowd_FakeCrowdHerder_SetParam` | part_00136.c:7076-7084 |
| 0x011CC510 | FUN_011cc510 | `Crowd_FakeCrowdHerder_ResetCounters` | part_00136.c:7089-7102 |
| 0x01094000 | FUN_01094000 | `Crowd_GcLComplexCrowdLife_Construct` | part_00123.c:8114-8135 |
| 0x0108F6F0 | FUN_0108f6f0 | `Crowd_GcLComplexCrowdLife_Destruct` | part_00123.c:4229-4269 |
| 0x01078D10 | FUN_01078d10 | `Crowd_GcLComplexCrowdLife_RemoveEntity` | part_00122.c:10959-11033 |
| 0x01078CA0 | FUN_01078ca0 | `Crowd_GcLComplexCrowdLife_RegisterWithOwner` | part_00122.c:10930-10954 |
| 0x0107A4F0 | FUN_0107a4f0 | `Crowd_CrowdLifeConfigurationPatrolPath_Construct` | part_00122.c:12258-12287 |
| 0x01064800 | FUN_01064800 | `Crowd_CrowdLifeConfigurationPatrolPath_ReadStream` | part_00121.c:12210-12267 |

## Class notes
> One `### Class <Name>` block per class, added as you finish it.

### Class ActionCrowdComposition
vt `0x027122F8`, id 047F2A30, 14 slots. Ctor `FUN_019FEA00` (part_00227.c:13213-13221): base ctor
`FUN_0190E1C0`, vtable, `+0x08 = 1`, byte `+0x10 = 0` -- nothing else. Slot[02] `FUN_019FB590` is a bare
forward to base read `FUN_018FF030`. Slot[03] `FUN_019FEA60` allocates `PTR_DAT_02A60458` and calls base
clone `FUN_01909CE0`. ⇒ marker/typed action with no parameters. Other slots empty stubs.

### Class ActionCrowdDensity
vt `0x026D5468`, id 90B918EF, 14 slots. Ctor `FUN_0158DA00` (part_00178.c:7884-7900) after base ctor
`FUN_0190E1C0`: `+0x08 = 1`, `+0x2c = 1.0f`, `+0x30 = 1.0f`, `+0x34 = 20.0f`, `+0x38 = 0`,
`+0x3c = 1.0f`, byte `+0x40 = 0`, `+0x44 = 0`, u16 `+0x48 = 0`. Slot[02] `FUN_0158D920`
(part_00178.c:7839-7879) reads exactly 0x1e bytes: `+0x40` u8, `+0x2c` u32, `+0x41` u8, `+0x30` u32,
`+0x42` u8, `+0x34` u32, `+0x43..+0x47` u8, `+0x38` u32, `+0x3c` u32, `+0x48` u8, `+0x49` u8.
Slot[03] `FUN_0158DA90` clones all of them into a new `PTR_PTR_029a126c` instance. Slots[05]/[07] are not
function starts in the index (thunks/imports) -- not interpreted.

### Class CameraCrowdDensityParameter
vt `0x01E4D764`, id AE8C0691, 18 slots. Ctor `FUN_0052EA90` (part_00014.c:341-351): `+0x04 = 1.0f`,
`+0x08 = 0.2f`, `+0x0c = 2`, `+0x10 = 5`, `+0x14 = 2.0f`. Slot[02] `FUN_0052EA30` reads exactly those five
dwords (0x14 bytes). Slot[03] `FUN_0052EB10` clones them into a `PTR_PTR_02762fb4` instance.
Slot[16] `FUN_0053D310` builds a 0xc-byte list node (`PTR_FUN_01e4d784`, not this class) with a ref-counted
copy of `this+0x04` and `this+0x08`. Slot[17] `FUN_0064A080` not read. Note `0x01E4D784` is a *different*
vtable that lives 0x20 bytes after this class's, belonging to that node type.

### Class CrowdAcquisitionParams
vt `0x026F3758`, id 14B7ACBD, 23 slots. Ctor `FUN_0178F4D0` (part_00199.c:8835-8843): base ctor
`FUN_007CA5A0` (installs `PTR_FUN_01E6F638`; allocates two 0x20-node sentinel lists into `+0x20`/`+0x30`;
zeroes `+0x10` u16, `+0x14`, `+0x18`, `+0x24`, `+0x34`, `+0x0c`), installs `PTR_FUN_026F3758`, calls
`FUN_010c5a70` (the body registered as the `CrowdEntitySelector` ctor), then u16 `+0x58 = 200`.
Slot[05] `FUN_01782920` returns `PTR_PTR_029f5268` (own descriptor; same descriptor used by the clone
path `FUN_0178F540`). Slot[02] `FUN_0178F450` = base read `FUN_007ADD10` (`+0x0c` object, `+0x11` u8),
then `+0x3c` ref-counted object (`FUN_009FBA00`/`PTR_PTR_029f525c`), then `+0x58` u16 bitfield
(`bits0-1 = v & 3`, `bits2-8 = (b & 0x7f) << 2`). Slots[13..21] are overrides out of part_00039/part_00044
(shared with the base). **Open:** which `this` `FUN_010c5a70` receives (base subobject at +0 or a second
subobject) is not determinable from the decompile text -- the call shows no arguments.

### Class CrowdActor
vt `0x026F7660`, id B8A5A098, 31 slots. Type descriptor slot[05] `FUN_017CD610` -> `PTR_PTR_02a007d8`.
Slot[02] `FUN_017E2230` read-stream; slot[03] `FUN_017E7740` clone. Ctor `FUN_017EBCD0`
(part_00204.c:5720-5730): `+0x04 = 0x78`, `+0x38 = 0`, `+0x3c` byte = 1. Dtor `FUN_017E7820`
(part_00204.c:1899-1924) releases `+0x38` via `FUN_0080AC30` + allocator vtable[0x14], frees array `+0x30`
(`+0x36` u16 count, `+0x34` u32 ownership bits 0xe/0xf). Slot[15] `FUN_017EBD40` copies every element of
the `+0x38` container (enumerator = container vtable+0x70, element handle at elem+0xc8) into `+0x30`,
passing `this+0x18` to container vtable+0x74 first. Slot[17] `FUN_017E22E0` clears `+0x30`/`+0x36` via
container vtable+0x78. Slot[30] `FUN_017E78C0` filters live children into another array.
Slot[05] = descriptor getter, slots[10]/[19]/[20]/[21] are not function starts in the index.
`gamedb callers FUN_017ebcd0` = 0: owned only through the descriptor table (part_00232.c:10299).

### Class CrowdDensityGrid
vt `0x026C4628`, id 41657042, 60 slots (the largest in the bucket). Ctor `FUN_014606C0`
(part_00165.c:23399-23412): `+0x04 = 0` -> `0x0b` after `FUN_00AC70E0`, `+0x34 = 0`, byte `+0x38 = 0`.
Dtor `FUN_0145B710` (part_00165.c:18890-18916) frees `+0x18/+0x1c`, `+0x10/+0x14` and array `+0x08`
(u16 count `+0x0e`, ownership bit 0xe/0xf of `+0x0c`). Slot[09] `FUN_01453170`
(part_00165.c:12744-12893) re-binds three reference arrays after load: `+0x20/+0x26/+0x24`,
`+0x28/+0x2e/+0x2c`, `+0x38/+0x3e/+0x3c`. Slot[21] `FUN_01453660` appends a ref-counted object to `+0x20`
with de-dup via `FUN_017F0500(obj, this+0x40)`. Slot[49] `FUN_01453E50` wraps it and special-cases
`param_1 == 9`. Slots[37]/[38]/[50]/[57] (the other large bodies) not read yet.

### Class CrowdEntitySelector
**LENGTH CORRECTED 2026-10-27 (C2): 8 slots, not 22 (CROWD-048).** `0x010C5A79 mov dword ptr [esi],0x02694E6C`
is the ctor `FUN_010C5A70`, whose last field write is `+0x18`, and the class record 33EE0158 is **0x1C**
bytes. The walk continues past slot 7 only because the *next* class's table (`0x02694E8C`) is packed
immediately after this one: its own ctor `0x010C5AE0` stores it at `0x010C5AE9` and builds three 0x110
member blocks at `+0x10`/`+0x120`/`+0x230`, and its slot-5 getter is `0x028BDB88` against this class's
`0x028BDB58`. So the paragraph below about slots[10]/[11] and the 3x0x110 members describes that
neighbour (0x02694E8C), not CrowdEntitySelector; CROWD-001 and CROWD-002 are mis-attributed on that point.
Evidence: `LENGTHS.tsv`, `data/lengths_probe.py 0x02694E6C 30`.

vt `0x02694E6C`, id 33EE0158, 8 slots. Ctor `FUN_010C5A70` (part_00125.c:14136-14151): `+0x04`,
`+0x08`, `+0x0c` = 0; `+0x14` and `+0x18` both = `&DAT_04dd5f8c` (ref-counted empty sentinel).
Two serialization groups: slots[02] `FUN_010B56D0` / [03] `FUN_010B5730` (short: `+0x08`, `+0x0c`,
`+0x10`) and slots[10] `FUN_010B5970` / [11] `FUN_010B5A70` (full: `+0x08`, `+0x10`, `+0x120`, `+0x230`,
`+0x340`, `+0x344..+0x354`, `+0x358`). Slot[15] `FUN_010C5BC0` resets: releases `+0x08`, calls vtable+0x1c
on `+0x10`/`+0x120`/`+0x230`, releases `+0x358`. The 0x110 spacing of the three member blocks matches the
engine's logged `FakeCrowdMember size: 0x110` (part_00136.c:25145).

### Class CrowdLifeStation
vt `0x026EAF88`, id F8779824, **16 slots** (base of the station family -- see CROWD-022/024). Ctor body
`FUN_016E2820` is the *base* ctor/dtor pair partner: it stores `&PTR_FUN_026eaf88`, destroys `+0x2c`
(u16 count `+0x32`, ownership bit 0xf of `+0x30`) and calls the base `FUN_00682100`. The two funnels that
install this table are `FUN_016f3ea0` (PickupItemStation ctor: base part, then `&PTR_FUN_026eb008`) and
`FUN_016f00f0` (ctor of the unnamed class at `0x026EAFC8`). Slot[02] `FUN_016C6C70` (part_00192.c:1580-1603)
re-reads `+0x2c` as an array of 4-byte station-point handles (`PTR_DAT_029cdb3c`), slot[03]
`FUN_016E27D0` (24818-24829) clones it, slot[05] `FUN_0169D370` returns `PTR_PTR_029cdb48`, slot[07]
`FUN_016A79A0` (part_00190.c:9706-9722) calls vtable `+0x1c` on every station point, slot[08]
`FUN_016D56C0` (part_00192.c:13976-14010) appends every point into a caller array with the standard
`cap & 0x3fff` growth. **The class has no tick of its own** -- see the subsystem summary.

### Class CrowdLifePickupItemStation
vt `0x026EB008`, id 91E4644D, 16 slots. Derived from `CrowdLifeStation`; ctor `FUN_016F3EA0`
(part_00193.c:8358-8368) = `FUN_00682060` + `&PTR_FUN_026eaf88` + `FUN_00A062A0(0)` + `+0x34 = 0` +
byte `+0x38 = 0`, then `&PTR_FUN_026eb008`. Dtor `FUN_016F01D0` re-installs the table and calls the base
dtor body `FUN_016E2820`. Slot[02] `FUN_016C6DA0` is a bare forward to the base read, slot[03]
`FUN_016E29E0` allocates `PTR_DAT_029cdb6c` then calls the base clone. Its own API is slots[09]
`FUN_016B3D60` (the pickup spawner, CROWD-026), [10] `FUN_016A7A70` and [11] `FUN_016D5BC0` (not read).

### Class CrowdDensityMap
vt `0x026C3E40`, id 66733E6D, 14 slots. Ctor `FUN_01449FD0` (part_00165.c:5123-5136): `+0x04 = 0`,
`+0x10/+0x14/+0x18/+0x1c = 0`, `+0x20 = &DAT_04dd5f8c`, `+0x24 = 0`, then `FUN_00A062C0(0)`.
Dtor body `FUN_01440BF0` (part_00164.c:14527-14552): frees `+0x28` when bit 0x1e of `+0x30` is set, then
drops the refcount of `+0x20` (refcount word at `+0x04` of the target, masked flags at `+0x08`).
Slot[02] `FUN_0145D380` is the stream read (4-dword block `+0x10..+0x1c`, u32 `+0x24`, ref-counted
`+0x20` hash 0xfbb63e47, array `+0x28`/`+0x2c`); slot[05] `0x01425220` is the 6-byte getter
`mov eax,[0x0296ae68]; ret`; slot[07] `FUN_01452DB0` pulls the `FakeCrowdComponent` descriptor and calls
`FUN_00718B20` (CROWD-029). Slots[03] `0x0145B5D0` (clone) is a real function that the corpus does not
contain (`data/vt_gap_functions.tsv`: `538bdc83ec0883e4`, normal prologue).

### Class CrowdDutyRegion
vt `0x026BC278`, id 5B8B9990, 16 slots. Ctor `FUN_013CEC20` (part_00159.c:6960-6970): `+0x40 = 0`,
byte `+0x4c = 1`; dtor body `FUN_013CA230` (3478-3495) destroys the array at `+0x44` -- **stride 0x14**,
u16 count at `+0x4a`, ownership bits 0xe/0xf at `+0x48` -- then calls base `FUN_0074AF10`.
Slot[02] `FUN_013B1810` reads `+0x40`, byte `+0x4c` and the 0x14-byte element array (element descriptor
`PTR_PTR_029469c0`); slot[05] `FUN_0138FC20` is the descriptor getter (corpus body truncated -- only the
signature line is present at part_00155.c:12907-12911, so the returned descriptor is **not** established);
slot[07] `FUN_0139D070` walks the array and calls vtable `+0x1c` on each element's `+0xc` pointer -- the
same per-point notify as the station and the fake-crowd component. Slot[08] `FUN_013AD930` forwards to
`FUN_013A3C20`.

### Class CrowdFractionCharacterGroup
vt `0x026BBEA0`, id 4375ADBE, 16 slots. Ctor `FUN_013C3DC0` (part_00158.c:16861-16871): `+0x04 = 0`,
`+0x08 = 0`, `FUN_006AB630`, `FUN_006ADE00(3)`. Dtor body `FUN_013BB230` (9891-9908) frees the array at
`+0x0c` (ownership bit 0xf of `+0x10`), then *swaps the vtable down* to `PTR_FUN_026B98A0` (its base) and
calls the base dtor `FUN_009EE2A0` -- so `0x026BBEA0` is a derived table, not a root. Slot[02]
`FUN_013AD890` reads array `+0x0c` (u16 count `+0x12`, element descriptor `PTR_PTR_029469a0`) plus the
sub-object `+0x14` (`PTR_PTR_029469a4`); slot[05] `0x0138FC10` = `mov eax,[0x029469a8]; ret`;
slot[07] `FUN_013A3A90` branches on `FUN_0194AFB0(this+0x08)`, calling vtable `+0x3c` or
`FUN_006ABF60(elem,0)`, then vtable `+0x1c` on each element; slot[14] `FUN_017FD890` returns constant 2;
slot[15] `FUN_013A3B30` runs `FUN_006B0570` over the array only when `+0x08 != 0`.

### Class CrowdInfectionSettings
vt `0x026B5060`, id 2527A70F, 22 slots, pure data. Ctor `FUN_01358500` (part_00153.c:1307-1319):
base `FUN_005D3840`, then `+0x10 = 5`, `+0x14 = 10`, `+0x18 = 0`, `+0x1c = 10.0f`, `+0x20 = 0.5f`,
`+0x24 = 1.0f`. Slot[02] `FUN_01358490` reads exactly 6 dwords into `+0x10..+0x24`; slot[03]
`FUN_01358590` allocates `FUN_00a38120(PTR_PTR_029322d8, param_1)` and copies the 6 dwords; slot[05]
`0x0134C930` = `mov eax,[0x029322d8]; ret` (bytes `a1 d8229302 c3`). Slots[16..21] are empty stubs.

### Class FakeCrowdComponent
vt `0x0269FB18`, id AA2FFE0B, **25 slots** (25+ is text data, CROWD-035). This is an entity *component*
(base ctor `FUN_005D3840`, same base as `CrowdInfectionSettings`). Ctor `FUN_011E45F0`
(part_00136.c:25131-25147): `FUN_005D3840`, table, `FUN_00A062A0(0)`, `FUN_0145D460()`, `+0x80 = 400.0f`,
`FUN_00A062A0(0)`, `+0x8c = +0x90 = +0x94 = 0`, then `FUN_01426100("FakeCrowdMember size: %d\n",0x110)`.
Dtor `FUN_011E4670` (25152-25169): `FUN_011D6620`, then the `CrowdDensityGrid` dtor body `FUN_0145B710`,
then frees `+0x10` and calls base `FUN_005D16D0`. Slot[02] `FUN_011BB600` reads the member-pointer array
`+0x10` (u16 count `+0x16`, `PTR_PTR_028de6c0`) and the ref-counted `+0x20` (`PTR_PTR_028de6c4`);
slot[03] `FUN_011D4030` clones both into a `PTR_PTR_028de6cc` (its own type). Runtime slots: [07]
`FUN_011A9E40` (notify members, vtable `+0x1c`), [14] `FUN_011C4A40` (attach: `+0x90`, `+0x94`, member
vtable `+0x20`), [15] `FUN_011A1CF0` (attach: `+0x90`, `+0x94`, `FUN_0070E8A0`, `FUN_01425240`), [16]
`FUN_011C4AB0` (detach: member vtable `+0x28`). Slots[19] `0x011C4AF0` (real prologue, not in corpus),
[20] `0x011C4BC0` and [22] `0x011C4BF0` (not in corpus, unknown bytes) are **not** interpreted.

### Class FakeCrowdHerder
vt `0x0269F6F8`, id 0ADBDCB6, 15 slots. Not a reflection parameter class: no descriptor getter, slot[02]
is a 143-line loader `FUN_011B9C80` (not read in full) and slot[03] a handwritten clone `FUN_011D35D0`
(not read). Ctor `FUN_011D71D0` (part_00136.c:15721-15843) initialises a large authored block (verified
defaults in CROWD-042: `+0x14 = 0x118`, `+0x1c = 0.9f`, `+0x20 = 0.4f`, `+0x3c = 2.5f`, `+0x40 = 5.0f`,
`+0x4c = 0.95f`, `+0x54 = 35.0f`, u16 `+0xb4/+0xb8/+0xba = 0x100`, bytes `+0xb6/+0xb7/+0xbc = 1`).
Dtor body `FUN_011D38B0` (12543-12612) is a ~30-field teardown, all offsets in bytes:
`+0x280` refcount, `+0x248` stride-8 array (u16 count `+0x24e`, flags `+0x24c`, elements destroyed with
`FUN_00578600`), `+0x240` (flags `+0x244`), `+0x238` (`+0x23c`), `+0x230` (`+0x234`), `+0x70` refcount,
`+0x64` (`+0x68`), `+0x0c` (`+0x10`), `+0x04` (`+0x08`).
**The 0x110-byte member store is `+0xac` / u16 `+0xb2`** (CROWD-039) and slot[07] `FUN_011B2300` wipes
the whole object (CROWD-040). Slots[08]/[09]/[10] are small setters/resetters (CROWD-041). Slot[05]
`0x011A1C40` is not in the corpus (no gap entry found by `grep 0x011A1C40`), so the class descriptor is
not established.

### Class GcLComplexCrowdLife
vt `0x026922C8`, id F701188F, **29 slots** (settled 2026-10-27, C2: the walk's 30 stops past the next head 0x0269233C at +0x74, installed by `FUN_01091ff0` at `0x01091FF8`; CROWD-047 carries the resolution). Ctor
`FUN_01094000` (part_00123.c:8114-8135): base `FUN_00648E20`, table, `+0x64 = 0.1f`, byte `+0x6b = 0`,
`FUN_01135490(1)` twice, `+0x60 = 0`, u16 `+0x68 = 0`, `FUN_01078A30`, byte `+0x6a &= 0xf8`. Dtor
`FUN_0108F6F0` (4229-4269) frees `+0x484` (u16 count `+0x48a`, stride 4), `+0x47c`, `+0x274`, `+0x6c`
and the ref-counted `+0x60`; if the u16 at `+0x0a` is non-zero it runs `FUN_009FDE20`. The runtime API is
the pair [23] `FUN_01078D10` (entity remove: forwards to `(+0x60)->vtable+0x34`, then base
`FUN_0064AAE0`, then removes the entity from `+0x6c`/`+0x274`) and [26] `FUN_01078CA0` (registers `this`
into `(+0x60)[3]` and asks `(+0x60)->vtable+0x28`). Slots[19] `FUN_0106DF70`, [20] `FUN_01093D50`,
[21] `FUN_006537B0`, [22] `FUN_0064AAC0`, [24] `FUN_0106E000`, [25] `FUN_00648E50` not read.

### Class CrowdLifeConfigurationPatrolPath
vt `0x02691CC0`, id D1AE41F1, 24 slots -- the richest of the data classes. Ctor `FUN_0107A4F0`
(part_00122.c:12258-12287) is a **multiple-inheritance** ctor: it installs `0x02691CC0` at `+0x00`,
`0x0268F3D0` at `+0x04` (second sub-object, i.e. slot[01] is the second table's `this`-adjusted dtor) and a
member-object vtable `0x02691C10` at `+0xb4`; defaults `+0x34 = &DAT_04dd5f8c`, `+0x38 = 0.5f`,
`+0x3c = 4.0f`, u16 `+0xb2 = 0x100`. Slot[02] `FUN_01064800` reads `+0x10` array (u16 count `+0x16`),
`+0x18`, `+0x34`, the packed u16 `+0xb0`, `+0x38`, `+0x3c` and `+0x98`. Slots[07]..[23] are the real
patrol-path API: [07] `FUN_0104F010`, [08] `FUN_0106EA30`, [09] `FUN_0107A8C0`, [10] `FUN_010908D0`
(returns a value, 72 lines), [12] `FUN_0107A970`, [13] `FUN_0107AAA0`, [14] `FUN_01090AF0`, [15]
`FUN_01090B70`, [16] `FUN_01090CB0`, [18] `FUN_0107AB20`, [19] `FUN_0197AE90`, [20] `FUN_0107AB80`,
[21] `FUN_00872950`, [22] `FUN_0106EAA0`, [23] `FUN_0104F160` -- enumerated but not read in this wave.
Slot[05] `0x01045080` and slots[11] `0x0104F050`, [17] `0x01089580` are not function starts in the index.


## Open questions / next probes
- [x] **Q1 recycling**: answered for creation (CROWD-020: clone-only, no pool). Still open: *who* calls the
      clone slot and whether instances are reused. Next probe: hook `FUN_00a38120` live and count
      `PTR_PTR_02a007d8` allocations across a crowd-heavy scene; or find the reader of the registry that
      `FUN_00a3f4c0` fills (CROWD-021) and see whether it can instantiate.
- [x] **Q2 CrowdLife tick**: answered negatively -- no tick slot in any class of the bucket; slot[07] is a
      synchronous fan-out that calls element vtable `+0x1c` (CROWD-023/031/033/038/040). Still open: the
      *owner*. Next probe: breakpoint on `FUN_016d56c0` (CollectPoints) and `FUN_011a9e40`
      (NotifyMembers) and walk the return stack -- that names the ticker without needing a call edge.
- [ ] **Q3 selection/density sampling**: `CrowdDensityMap` container fields are known (CROWD-027/028) and
      its only outgoing type query is `FUN_00718b20(FakeCrowdComponent descriptor)` (CROWD-029,
      semantics UNVERIFIED). The sampling math was **not** found: candidates are `CrowdDensityGrid`
      slot[37] `FUN_01453950`, [38] `FUN_014414F0`, [50] `FUN_01441900`, [57] `FUN_0145BD30` (unread) and
      the `FUN_00718b20` callee. Read `FUN_00718b20` next.
- [ ] `FUN_01453950` (grid slot[37]) opens with `FUN_00a51370("PlayerProgressionCharacterData",0,0xa288e89f,this)`
      -- a *different* class name than the grid. Since class ids are `crc32(name)` (CROWD-019) that string
      is a real class lookup, so either `0x026C4628` is not `CrowdDensityGrid` or this slot is a shared
      schema path. Unresolved -- do not use grid slot[37] as evidence until re-checked with
      `vt.py 0x026C4628` plus the ctor `FUN_014606c0`'s slot[05] descriptor.
- [ ] `CrowdDensityGrid` slot[09] `FUN_01453170` shows three arrays `+0x20 / +0x28 / +0x38` but their
      element types were not resolved -- read `FUN_01453660`'s element vtable (from `+0x40` container)
      to name them.
- [ ] `FUN_017e2230` (CrowdActor read) calls `FUN_017DB1E0(var)` on the first stream dword and
      `FUN_009FDBB0(this+0x38, PTR_PTR_02a007d0)` -- resolve those two to name the container type.
- [ ] `GcLComplexCrowdLife` slots [23]/[26] take an entity and talk to the owner object at `+0x60`; the
      owner's *type* is unidentified (the ctor sets `+0x60 = 0`, something else attaches it later).
- [ ] `CrowdLifeConfigurationPatrolPath` slots[07]..[23] are enumerated with addresses but only slot[02]
      was read; the patrol-path evaluation API (waypoint lookup, spline advance) is still unread.
- [ ] `FakeCrowdHerder` slot[02] `FUN_011b9c80` (143 lines) and slot[03] `FUN_011d35d0` (84 lines) were not
      read -- they are the load/clone path for the 0x310-byte settings block and would confirm whether
      the `+0xac` member array is part of the authored data or built at runtime.
- [ ] Corpus holes in this bucket that need IDA/capstone: `0x0145B5D0` (CrowdDensityMap clone, real
      prologue), `0x011C4AF0` (FakeCrowdComponent slot[19], real prologue), `0x011C4BC0`/`0x011C4BF0`
      (FakeCrowdComponent slots[20]/[22]), the `a1 <imm32> c3` descriptor getters
      `0x0134C930`/`0x0138FC10`/`0x01425220`, and `0x011A1C40` (FakeCrowdHerder slot[05], absent from
      `vt_gap_functions.tsv` entirely).

## Verification log
| when | what was checked | tool | result |
|---|---|---|---|
| 2026-10-27 | vtable slot lists + ctor discovery for 7 classes | `vt.py --class`, `who.py --class` | 7 vtables enumerated; ctors found via `who.py` (2 refs each = ctor + dtor) |
| 2026-10-27 | `gamedb.py callers FUN_017ebcd0` | gamedb | 0 callers -- object is created through a descriptor table, not a direct call (CROWD-006) |
| 2026-10-27 | descriptor factory `FUN_00a38120` | `re_subsystem.py fn` | size `desc+0x18`, stride `desc+0x58 & 0x7f`, ctor `desc+0x30` |
| 2026-10-27 | `FakeCrowdMember size` string | `grep` over sp_src | part_00136.c:25145, 0x110 -- matches the 0x110 spacing in CrowdEntitySelector (CROWD-001) |
| 2026-10-27 | wave 4: `vt.py --class` + `who.py --class` for the 10 remaining classes | `vt.py`, `who.py` | 10 vtables enumerated; lengths settled for 9 (16/16/16/14/16/25/15/22/24) and disputed for `GcLComplexCrowdLife` (29 vs 30, CROWD-047) |
| 2026-10-27 | C2: both length disputes in this bucket re-checked from the PE | `data/lengths_probe.py 0x026922C8 34`, `data/lengths_probe.py 0x02694E6C 30`, `data/disva.py installs <head>` | `GcLComplexCrowdLife` = **29** (next head 0x0269233C at +0x74); `CrowdEntitySelector` = **8**, not 22 (its 22 included the neighbour class 0x02694E8C). `LENGTHS.tsv` |
| 2026-10-27 | class id = crc32(name) | `python zlib.crc32` over `data/crowd.classes.txt` | 17/17 match against `data/crowd.vtables.tsv` (CROWD-019) |
| 2026-10-27 | `grep 02a007d8` / `grep 02a007d0` over sp_src | grep | 4 hits total: getter, table entry, clone allocation, container read -- no spawner (CROWD-020) |
| 2026-10-27 | enclosing function of the `local_4934` descriptor table | line scan of part_00232.c + `gamedb` | `FUN_01a66ea0` (9183-13888), ends by registering each descriptor through `FUN_00a3f4c0`; that function has 9 callers (CROWD-021) |
| 2026-10-27 | `FakeCrowdHerder` 0x110 stride claim | `fn FUN_011b2300` | loop end = `*(ushort*)(this+0xb2) * 0x110 + *(int*)(this+0xac)` -- stride and offsets read directly (CROWD-039) |
| 2026-10-27 | `FakeCrowdComponent` table tail | `vt.py` slots[25..30] | dwords decode as UTF-16 text, so the table stops at 25 (CROWD-035) |
| 2026-10-27 | `CrowdDutyRegion` table tail | `vt.py` slots[16..20] | odd addresses (0x006F0067, ...) cannot be function starts; length 16 (CROWD-030) |
| 2026-10-27 | corpus-hole slots of this bucket | `grep data/vt_gap_functions.tsv` | `0x0145B5D0` + `0x011C4AF0` real prologues (recoverable), `0x0134C930`/`0x0138FC10`/`0x01425220` = `a1 <imm32> c3` getters, `0x011A1C40` absent from the file |
| 2026-10-27 | tooling outage mid-wave | `py --version` | `py.exe` (WindowsApps alias) started failing with "The specified disk or diskette cannot be accessed"; used `C:\Users\Administrator\AppData\Local\Python\bin\python.exe <tool>` for the rest of the wave. All tools behaved identically; no claim was downgraded because of it |
