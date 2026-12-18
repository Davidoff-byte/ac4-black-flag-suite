# 20 -- Forge/Streaming

> Owner agent: `.opencode/agents/ac4bf-forge-streaming.md`
> Registry: `bf-coop/logs/ai/vt_class_map.txt` -- 5 distinct class names, 5 resolved vtables, 0 unresolved (`name=?`)
> **STATUS: done 2026-10-27**


## What this subsystem actually does

Five classes, all of them reflected/serialised AnvilNext objects registered in the global class
table by the one registration function `FUN_0058AAC0` (`part_00017.c:21888-23936`, 1823 descriptor
pointers in `local_1f6c`, registered with `FUN_00A3F4C0`, plus a second list with `FUN_00A3F420`).
None of them has a static call site for its constructor: each is created by the engine's reflection
factory from a static class record (name pointer, kind=2, 32-bit class id, instance size, factory).
(`FORGE_STREAMING-015`, `-018`, `-019`)

* `StreamableObject` (`0x01E63C98`, 8 slots, instance size **0x60**) is the **base class** of the
  streamed-asset family: three inline dynamic arrays (+ typed element descriptors), one refcounted
  pointer, three 0x14-byte embedded polymorphic containers and a u32 context id at `+0x5C`
  (`-012`, `-013`). Its whole virtual set is lifecycle plumbing: dtor, no-op, Deserialize, Clone,
  no-op, (not in corpus), returns-0, Clear. `StreamableAnimationData`'s ctor calls this ctor
  directly (`FORGE_STREAMING-005`), so `StreamableAnimationData` (0x80 bytes) is a derived payload.
* `StreamableAnimationData` (`0x01E50C2C`, 8 slots, 0x80) is the streamed animation asset: it
  deserialises a polymorphic handle at +0x04, a 4-byte-element array at +0x64, a managed-object
  pointer at +0x70/+0x74 and a refcounted pointer at +0x78; slot 7 is its Release path
  (`FORGE_STREAMING-006`, `-007`).
* `StreamableAnimationDataBlock` (`0x01E50EC0`, 14 slots, **0x10** bytes) is the dynamic array of
  8-byte refcounted animation references that the payload wraps; the count at +0x0E bounds
  every loop, ownership of the buffer is bit 14/15 of the u16 at +0x0C
  (`FORGE_STREAMING-008`, `-009`, `-010`).
* `CinematicStreamingOperator` (`0x01E61118`, **19 slots** — settled 2026-10-27, C2; the earlier 7 was the record-API prefix only, 0xA4) is the cutscene-side operator object:
  three 0x24-byte inline reference objects (+0x30/+0x54/+0x78), a u32 at +0x9C and two bytes at
  +0xA0/+0xA1 read verbatim from the stream (`FORGE_STREAMING-001`..`-004`).
* `StreamingInstallWorldAvailableEvent` (`0x01E6A1F4`, 10 slots, **0x18**) is a flat event
  payload: base event ctor installs vtable `0x01E56EFC` and an 8x4 refcounted payload array at
  +0x04 (`FUN_00650DF0`); the event adds two u32s at +0x08/+0x0C and a u8 at +0x10, i.e. the
  (world/install id, id, available-flag) triple that gives the class its name (`-016`, `-017`).

Lifecycle answer (seed 1): the chain is descriptor -> factory -> ctor (`FUN_006DADD0` /
`FUN_00754550`) -> `Deserialize` (slot 2, which fills the arrays and the refcounted pointer from
the byte stream, with an explicit remaining-bytes check) -> resident (arrays/pointers held, id in
+0x5C) -> `Release`/`Clear` (StreamableObject slot 7, StreamableAnimationData slot 7) which drops
refcounts and zeroes the counts, and `dtor` which frees the buffers. There is **no** "request"
virtual in this family: requesting/residency is driven from outside by whoever owns the object.

Injection answer (seed 2/3): every one of these objects is reached through the class table, and the
`Deserialize` slots are the single funnel where bytes become fields; a mod that wants to inject data
intercepts (a) `FUN_0058AAC0` to swap a class descriptor/factory, (b) the per-class
`Deserialize` slot (`0x006D8D50`, `0x00575BB0`, `0x00754500`, `0x006B5BA0`, `0x005712B0`) or
(c) the element descriptors passed to `FUN_009FBBE0` / `FUN_009FC0B0` / `FUN_009F54F0`. All three
are plain `__thiscall` and patchable; none of them is inlined into a caller.

## Scope
Role per `bf-coop/CODE-MAP.md`: StreamableObject, StreamableAnimationData

### Seed questions
1. What is the streamable object lifecycle (request, resident, release)?
2. How does a streamable animation/data object reference a forge resource?
3. What are the blocking points a mod could intercept to inject data?

## Class inventory (5 classes)
Full list: `../data/forge-streaming.classes.txt` | Vtables: `../data/forge-streaming.vtables.tsv`

| class | vtable | class id | slots dumped | slots read | status |
|---|---|---|--:|--:|---|
| `CinematicStreamingOperator` | `0x01E61118` | 0E3C2900 | 19 (was 7) | 19 | done |
| `StreamableAnimationData` | `0x01E50C2C` | B215B1D3 | 8 | 8 | done |
| `StreamableAnimationDataBlock` | `0x01E50EC0` | E55F39F1 | 14 | 8 | done |
| `StreamableObject` | `0x01E63C98` | BDD97252 | 8 | 8 | done |
| `StreamingInstallWorldAvailableEvent` | `0x01E6A1F4` | C09E1477 | 10 | 10 | done |

## Findings -- claim table
Every row needs an anchor. Grades: `VERIFIED-DECOMP` / `VERIFIED-PROBE` / `UNVERIFIED`.

| id | claim | evidence | grade |
|----|-------|----------|-------|
| FORGE_STREAMING-010 | StreamableAnimationDataBlock stream/copy uses reflection descriptors 0x0276B834 (element header), 0x0276B830 (element type) and 0x0276B858 (block class); deserialize reads the u16 count at +0x0E then reads count 8-byte elements, clone reallocates to the source count and copies count*8 bytes | FUN_005712B0 (part_00017.c:3926-3942) loop bound *(ushort*)(in_ECX+0xe); FUN_0057F2B0 (part_00017.c:14573-14601) FUN_00A275C0(...,8,count) | VERIFIED-DECOMP |
| FORGE_STREAMING-009 | Each StreamableAnimationDataBlock element is 8 bytes holding a refcounted pointer (refcount at target+8, LOCK-decrement + free via FUN_00A0C160 on zero) plus a u32; slot 7 FUN_0056D550 releases every element to sentinel &DAT_04DD5F8C and then frees the array with FUN_009F2EB0 | FUN_0056D550 (part_00017.c:1300-1326), loop stride piVar5+2 dwords, decref at :1310-:1318 | VERIFIED-DECOMP |
| FORGE_STREAMING-008 | StreamableAnimationDataBlock layout: +0x04=0 (ctor), +0x08 = array base pointer, +0x0C = u16 flags (bits 14/15 ownership tests), +0x0E = u16 element count, stride 8 bytes; proven by ctor FUN_00585D40, dtor body FUN_0057F350, deserialize FUN_005712B0 and clone FUN_0057F2B0 | FUN_00585D40 (part_00017.c:18862-18869); FUN_0057F350 (part_00017.c:14606-14618); FUN_005712B0 (part_00017.c:3926-3942); FUN_0057F2B0 (part_00017.c:14573-14601) | VERIFIED-DECOMP |
| FORGE_STREAMING-007 | StreamableAnimationData instances are created via the reflection class descriptor 0x0276B85C (FUN_00A38120: size = [descr+0x18], ctor = [descr+0x30]) and not by any direct call; clone slot 3 FUN_0056B040 allocates through the same descriptor then copies with FUN_00A2B630/FUN_01426100 | FUN_00A38120 (part_00067.c:14768-14781); FUN_0056B040 (part_00016.c:16492-16501); callers FUN_0057F3C0 = 0 | VERIFIED-DECOMP |
| FORGE_STREAMING-006 | StreamableAnimationData::Release (vtable slot 7 = FUN_00575C60) is the unload path: it releases the pointer at +0x7C through the global singleton at DAT_02AC40F0 (vtable+0x14), zeroes +0x7C, then invokes vtable+0x1C on the +0x04 handle | FUN_00575C60 (part_00017.c:7700-7719); slot table vt.py 0x01E50C2C | VERIFIED-DECOMP |
| FORGE_STREAMING-005 | StreamableAnimationData ctor FUN_0057F3C0 sets +0x6C=0, +0x70=&DAT_04DD5F8C, +0x74=0xFFFFFFFF, +0x78=&DAT_04DD5F8C; its dtor body FUN_0057B950 LOCK-decrements the refcount at [this+0x78 +8] and at [this+0x70 +4] and frees on zero | FUN_0057F3C0 (part_00017.c:14628-14639); FUN_0057B950 (part_00017.c:12178-12204); FUN_0057F400 (part_00017.c:14644-14652) | VERIFIED-DECOMP |
| FORGE_STREAMING-004 | The three inline objects at +0x30/+0x54/+0x78 are the same 0x24-byte polymorphic reference type used by 107 other classes (vtable 0x01E66080, fields [0]vtable [4]=1 [7]=0 u16[8]=0), i.e. a shared 'serialized object/resource handle' embedded by value | FUN_00707480 (part_00035.c:11936-11948); callers FUN_00707480 = 107 functions incl. FUN_006B5C30 | VERIFIED-DECOMP |
| FORGE_STREAMING-003 | CinematicStreamingOperator::Deserialize FUN_006B5BA0 reads exactly 6 trailing bytes into this+0x9C (u32), +0xA0 (u8), +0xA1 (u8) after deserializing the three ref objects at +0x30/+0x54/+0x78, with a bounds check (end < cursor+6 -> FUN_009F0990) | FUN_006B5BA0 (part_00031.c:12952-12971), bound check at :12961, reads at :12964-:12969 | VERIFIED-DECOMP |
| FORGE_STREAMING-002 | CinematicStreamingOperator constructor is FUN_006B5C30: base ctor FUN_005A4610, writes vtable 0x01E61118, constructs three 0x24-byte inline reference objects at +0x30/+0x54/+0x78 via FUN_00707480, sets +0x9C=0 and u16 at +0xA0=0x0100 | FUN_006B5C30 (part_00031.c:12976-12987); grep PTR_FUN_01e61118 -> only part_00031.c:12980 and :12997; FUN_00707480 (part_00035.c:11936-11948) | VERIFIED-DECOMP |
| FORGE_STREAMING-001 | CinematicStreamingOperator vtable 0x01E61118 has **19 slots** (slots 0..6 are the record-API prefix listed here; the earlier "7" stopped at that prefix, and slots 7..18 are this class's own overrides: 0x01A64690, no-ops, 0x006C0290, 0x006BEC60, 0x006BBF70, 0x00A02B10). Slot 19 is the next table's deleting dtor. Prefix: dtor 0x006B5C70, ManagedObject registrar 0x009F0AB0, stream-deserialize 0x006B5BA0, clone 0x006B5CC0, no-op 0x01243A70, 0x006B41D0 (not in corpus), returns-0 0x006C7780 | vt.py 0x01E61118; FUN_006B5C70 (part_00031.c:12992-13006); FUN_009F0AB0 (part_00064.c:16320-16332); FUN_006B5BA0 (part_00031.c:12952-12971); FUN_006B5CC0 (part_00031.c:13011-13026); FUN_01243A70 (part_00140.c:6861-6865); FUN_006C7780 (part_00032.c:6862-6866). Length: FORGE_STREAMING-021 | VERIFIED-DECOMP |
| FORGE_STREAMING-011 | StreamableObject (vtable 0x01E63C98, class id BDD97252) has exactly 8 vtable slots, not the 89 that `vt.py` walks: the run continues straight into the next class's table head 0x01E63CB8 (= 0x01E63C98 + 8*4), whose destructor body FUN_006DA9F0 rewrites its own vtable 0x01E63CB8 and touches fields up to +0x204, and the class record at 0x02797644 gives instance size 0x60 which matches the last field the ctor writes (+0x5C) | FUN_006DA9F0 part_00033.c:9860-9875; FUN_006DA0A0 part_00033.c:9637-9683; raw record at 0x02797644 dword +0x0C = 0x60; vt.py 0x01E63C98; vt_slots.tsv slots_walk = 8 | VERIFIED-DECOMP |
| FORGE_STREAMING-012 | StreamableObject slot map: [0] 0x006DA1B0 destructor (body FUN_006D8F70 + conditional free FUN_00F177AA), [1] 0x01243A70 empty, [2] 0x006D8D50 Deserialize, [3] 0x006D8EB0 Clone, [4] 0x01243A70 empty, [5] 0x006C7970 not in corpus (no function start in the index), [6] 0x006C7780 returns 0, [7] 0x006D4D10 Clear | vt.py 0x01E63C98 slots 0-7; FUN_006DA1B0 part_00033.c:9688-9696; FUN_006D8F70 part_00033.c:8722-8797; FUN_006D8D50 part_00033.c:8619-8693; FUN_006D8EB0 part_00033.c:8698-8717; FUN_006D4D10 part_00033.c:5528-5546 | VERIFIED-DECOMP |
| FORGE_STREAMING-013 | StreamableObject layout (0x60 bytes, every offset seen in ctor FUN_006DA0A0 and reused by the slot bodies): +0x00 vtable, +0x04 array A base with u16 flags at +0x08 and u16 count at +0x0A (element descriptor 0x02794780), +0x0C array B base whose elements are refcounted pointers, u16 flags at +0x10 (bits 14/15 = buffer ownership) and u16 count at +0x12, +0x14 array C base with u16 flags at +0x18 and u16 count at +0x1A (element descriptor 0x02794788), +0x1C refcounted pointer (sentinel DAT_04DD5F8C when empty, descriptor 0x0279478C), +0x20 / +0x34 / +0x48 three 0x14-byte embedded containers each initialised to vtable 0x01E52FC0 with three self-referencing pointers and a trailing byte, +0x5C u32 context id (ctor writes 0xFFFFFFFF) | FUN_006DA0A0 part_00033.c:9637-9683; FUN_006D8D50 part_00033.c:8624-8652; FUN_006D8F70 part_00033.c:8738-8790 | VERIFIED-DECOMP |
| FORGE_STREAMING-014 | StreamableObject stream semantics: Deserialize FUN_006D8D50 requires at least 9 remaining bytes and throws FUN_009F0990 otherwise, releases elements of all three arrays first, then reads array A element by element (FUN_009F54F0), array C element by element (FUN_009FC0B0) and the +0x1C pointer (FUN_009F55C0), and finally copies the u32 at [*(stream+4)+0x180] into +0x5C; Clone FUN_006D8EB0 allocates through class descriptor 0x02794790 (FUN_00A38120) and copies A, B and C (FUN_00A2B870 / FUN_00A2D9B0); Clear FUN_006D4D10 only frees array B and array C and zeroes their counts; dtor body FUN_006D8F70 frees A (FUN_00681570), B (FUN_0042EAB0 plus release through DAT_02AC40F0 vtable+0x14) and C, LOCK-decrements the refcount at [+0x1C+4], then runs base dtor FUN_00A1C980 | FUN_006D8D50 part_00033.c:8639-8656; FUN_006D8EB0 part_00033.c:8702-8714; FUN_006D4D10 part_00033.c:5532-5544; FUN_006D8F70 part_00033.c:8738-8796 | VERIFIED-DECOMP |
| FORGE_STREAMING-015 | StreamableObject is never constructed by a direct call: its class record 0x02797644 holds +0x0C = 0x60 instance size and +0x24 = 0x006DADD0, a factory whose whole body is one call to ctor FUN_006DA0A0; the only two callers of FUN_006DA0A0 are FUN_0057F3C0 (StreamableAnimationData ctor) and FUN_006DADD0 | record 0x02797644; FUN_006DADD0 part_00033.c:10064-10069; gamedb callers FUN_006DA0A0 = 2 (FUN_0057f3c0, FUN_006dadd0) | VERIFIED-DECOMP |
| FORGE_STREAMING-016 | StreamingInstallWorldAvailableEvent (vtable 0x01E6A1F4, class id C09E1477) has exactly 10 vtable slots: the next table head is 0x01E6A21C (= 0x01E6A1F4 + 10*4) and its destructor FUN_00754620 rewrites 0x01E6A21C; the class record at 0x027A97DC gives instance size 0x18 | FUN_00754620 part_00039.c:8197-8208; raw record at 0x027A97DC dword +0x0C = 0x18 and +0x24 = 0x00754550; vt.py 0x01E6A1F4; vt_slots.tsv slots_walk = 10 | VERIFIED-DECOMP |
| FORGE_STREAMING-017 | StreamingInstallWorldAvailableEvent slot map: [0] 0x00754580 destructor (rewrites vtable, base dtor FUN_005F01B0, conditional free), [1] 0x01243A70 empty, [2] 0x00754500 Deserialize, [3] 0x007545B0 Clone, [4] 0x01243A70 empty, [5] 0x00752B70 GetTypeDescriptor returning 0x027A7C38, [6] 0x006C7780 returns 0, [7] 0x01876710 not in corpus, [8] 0x0043A2E0, [9] 0x0064A080 | vt.py 0x01E6A1F4 slots 0-9; FUN_00754580 part_00039.c:8152-8163; FUN_00754500 part_00039.c:8116-8133; FUN_007545B0 part_00039.c:8168-8180; FUN_00752B70 part_00039.c:6291-6295 | VERIFIED-DECOMP |
| FORGE_STREAMING-018 | StreamingInstallWorldAvailableEvent payload is 9 bytes: Deserialize FUN_00754500 needs at least 9 remaining bytes (else FUN_009F0990) and writes u32 to +0x08, u32 to +0x0C and u8 to +0x10 after base deserialize FUN_01BFFD00; Clone FUN_007545B0 allocates via descriptor 0x027A7C38 (FUN_00A38120), runs FUN_007CC4E0 then copies +0x08, +0x0C, +0x10; ctor FUN_00754550 calls base ctor FUN_005F0190 (installs vtable 0x01E56EFC and calls FUN_00650DF0, which builds the 8-by-4-element refcounted payload array that slot 8 duplicates) and zeroes +0x08, +0x0C, +0x10; neither ctor nor the event has a static caller, it is created from class record 0x027A97DC whose +0x24 factory is the ctor itself | FUN_00754550 part_00039.c:8138-8147; FUN_00754500 part_00039.c:8122-8131; FUN_007545B0 part_00039.c:8171-8178; FUN_005F0190 part_00022.c:7809-7817; FUN_0043A2E0 part_00003.c:6517-6541; gamedb callers FUN_00754550 = 0 | VERIFIED-DECOMP |
| FORGE_STREAMING-019 | Method correction for the whole bucket: a single `vt.py` walk over-reads when class tables are packed back to back in .rdata because a table has no terminator; the reliable per-class test is that the next class's slot 0 is a destructor storing its own vtable constant, which equals (this table head + 4 * real slot count). Applied here: StreamableObject 8 not 89, StreamingInstallWorldAvailableEvent 10 not 44, and both match the `slots_walk` column of vt_slots.tsv | FUN_006DA9F0 part_00033.c:9862 stores &PTR_FUN_01e63cb8; FUN_00754620 part_00039.c:8199 stores &PTR_FUN_01e6a21c; vt.py 0x01E63C98 and 0x01E6A1F4 | VERIFIED-DECOMP |
| FORGE_STREAMING-020 | All five constructors in this bucket have zero static callers (FUN_006B5C30, FUN_0057F3C0, FUN_00585D40, FUN_006DA0A0, FUN_00754550 -> 0 each except FUN_006DA0A0 which has 2 base-ctor callers); every class record in .data stores its own constructor at +0x24, so instances are created only by the reflection factory reading that record, never by an explicit `new` in code | gamedb callers for 006b5c30, 0057f3c0, 00585d40, 00754550 all 0; class records 0x27920E4, 0x0276CD04, 0x0276CCA4, 0x027A97DC all have +0x24 = their ctor; registration by FUN_0058AAC0 part_00017.c:21888-23936 | VERIFIED-DECOMP |
| FORGE_STREAMING-021 | CinematicStreamingOperator vtable 0x01E61118 is **19 slots**, not 7: the next head is 0x01E61164 (+0x4C, slot 19), whose deleting dtor 0x006B6190 stores it at 0x006B6196 and whose ctor 0x006B6150 stores it at 0x006B615E after base ctor 0x650DF0; its slot-5 getter is 0x02790888 against this class's 0x02790608. The dword at 0x01E61134 (slot 7) is a plain slot (0x01A64690), so the earlier 7 was the record-API prefix only | `data/lengths_probe.py 0x01E61118 26`; `data/disva.py installs 0x01E61164`; record 0x027920D8 size 0xA4 factory 0x006B5C30 | VERIFIED-STATIC |
| | | | |

## Data layouts (evidence only)
| type | offset | field | size | write site | read site | grade |
|---|---|--:|---|---|---|---|
| `StreamableObject` | +0x00 | vtable 0x01E63C98 | 4 | FUN_006DA0A0 :9643 | - | VERIFIED-DECOMP |
| `StreamableObject` | +0x04 | array A base | 4 | FUN_006DA0A0 :9644 (FUN_00A062A0 zeroes ptr + flags) | FUN_006D8D50 :8624 (FUN_009F54F0 per element) | VERIFIED-DECOMP |
| `StreamableObject` | +0x08 / +0x0A | u16 flags A / u16 count A | 2 + 2 | FUN_006DA0A0 :9644 | FUN_006D8D50 :8626 loop bound; FUN_006D8F70 :8754 | VERIFIED-DECOMP |
| `StreamableObject` | +0x0C | array B base (elements are refcounted pointers) | 4 | FUN_006DA0A0 :9645 | FUN_006D8D50 :8664 resize, :8669 refcount dec | VERIFIED-DECOMP |
| `StreamableObject` | +0x10 / +0x12 | u16 flags B (bits 14/15 ownership) / u16 count B | 2 + 2 | FUN_006DA0A0 :9645 | FUN_006D8D50 :8657, :8663; FUN_006D4D10 :5532 | VERIFIED-DECOMP |
| `StreamableObject` | +0x14 | array C base | 4 | FUN_006DA0A0 :9646 | FUN_006D8D50 :8639; FUN_006D4D10 :5538 | VERIFIED-DECOMP |
| `StreamableObject` | +0x18 / +0x1A | u16 flags C / u16 count C | 2 + 2 | FUN_006DA0A0 :9646 | FUN_006D8D50 :8641; FUN_006D8F70 :8766 | VERIFIED-DECOMP |
| `StreamableObject` | +0x1C | refcounted pointer (sentinel DAT_04DD5F8C when empty) | 4 | FUN_006DA0A0 :9648 | FUN_006D8D50 :8654 (FUN_009F55C0); FUN_006D8F70 :8740 | VERIFIED-DECOMP |
| `StreamableObject` | +0x20 | embedded container 1, 0x14 bytes: vtable 0x01E52FC0 + 3 self-referencing pointers + trailing byte | 0x14 | FUN_006DA0A0 :9647-9658 | FUN_006D8F70 :8758-8763 | VERIFIED-DECOMP |
| `StreamableObject` | +0x34 | embedded container 2, same shape | 0x14 | FUN_006DA0A0 :9659-9669 | FUN_006D8F70 :8746-8751 | VERIFIED-DECOMP |
| `StreamableObject` | +0x48 | embedded container 3, same shape | 0x14 | FUN_006DA0A0 :9670-9680 | FUN_006D8F70 :8734-8744 | VERIFIED-DECOMP |
| `StreamableObject` | +0x5C | u32 context id (ctor 0xFFFFFFFF; deserialize overwrites) | 4 | FUN_006DA0A0 :9681 | FUN_006D8D50 :8656 writes from [*(stream+4)+0x180] | VERIFIED-DECOMP |
| `StreamingInstallWorldAvailableEvent` | +0x00 | vtable 0x01E6A1F4 | 4 | FUN_00754550 :8141 | - | VERIFIED-DECOMP |
| `StreamingInstallWorldAvailableEvent` | +0x08 | u32 id 1 | 4 | FUN_00754550 :8142 | FUN_00754500 :8128 | VERIFIED-DECOMP |
| `StreamingInstallWorldAvailableEvent` | +0x0C | u32 id 2 | 4 | FUN_00754550 :8143 | FUN_00754500 :8129 | VERIFIED-DECOMP |
| `StreamingInstallWorldAvailableEvent` | +0x10 | u8 flag | 1 | FUN_00754550 :8144 | FUN_00754500 :8131 | VERIFIED-DECOMP |

## Function naming map
| address | old name | new name | evidence |
|---|---|---|---|
| 0x006DA0A0 | FUN_006da0a0 | Stream_StreamableObject_Ctor | writes vtable 0x01E63C98, called as base ctor by FUN_0057F3C0; ctor of the 0x60-byte base (FORGE_STREAMING-013) |
| 0x006DA1B0 | FUN_006da1b0 | Stream_StreamableObject_Dtor | slot 0 of 0x01E63C98; calls body FUN_006D8F70 then conditional free (FORGE_STREAMING-012) |
| 0x006D8F70 | FUN_006d8f70 | Stream_StreamableObject_DtorBody | frees the three arrays, releases +0x1C, destroys +0x20/+0x34/+0x48 (FORGE_STREAMING-014) |
| 0x006D8D50 | FUN_006d8d50 | Stream_StreamableObject_Deserialize | slot 2; reads arrays A/C, +0x1C and +0x5C from the stream (FORGE_STREAMING-014) |
| 0x006D8EB0 | FUN_006d8eb0 | Stream_StreamableObject_Clone | slot 3; FUN_00A38120 on descriptor 0x02794790 then copies A/B/C |
| 0x006D4D10 | FUN_006d4d10 | Stream_StreamableObject_Clear | slot 7; frees +0x0C and +0x14 arrays and zeroes counts |
| 0x006DADD0 | FUN_006dadd0 | Stream_StreamableObject_Factory | class-record 0x02797644 +0x24; body is a single call to FUN_006DA0A0 |
| 0x00754550 | FUN_00754550 | Stream_StreamingInstallWorldAvailableEvent_Ctor | writes vtable 0x01E6A1F4 after base ctor FUN_005F0190 |
| 0x00754580 | FUN_00754580 | Stream_StreamingInstallWorldAvailableEvent_Dtor | slot 0; stores vtable, base dtor FUN_005F01B0, conditional free |
| 0x00754500 | FUN_00754500 | Stream_StreamingInstallWorldAvailableEvent_Deserialize | slot 2; 9-byte payload into +0x08/+0x0C/+0x10 |
| 0x007545B0 | FUN_007545b0 | Stream_StreamingInstallWorldAvailableEvent_Clone | slot 3; FUN_00A38120 on descriptor 0x027A7C38 |
| 0x00752B70 | FUN_00752b70 | Stream_StreamingInstallWorldAvailableEvent_GetTypeDescriptor | slot 5; returns PTR_PTR_027A7C38 |
| 0x0058AAC0 | FUN_0058aac0 | Engine_ClassRegistry_RegisterAll | registers 1823 + 185 class descriptors via FUN_00A3F4C0 / FUN_00A3F420 |


## Class notes
> One `### Class <Name>` block per class, added as you finish it.

### Class CinematicStreamingOperator
Serializable operator object that lives inside the cinematic/cutscene streaming path. vtable 0x01E61118, 7 slots. Slot map: [0] 0x006B5C70 destructor (re-writes vtable, destroys 3 inline ref objects via FUN_00704BD0 x3, then base dtor FUN_0059FD90, conditional free FUN_00F177AA); [1] 0x009F0AB0 managed-object registration (writes this ptr at arg+0x30, calls FUN_00A51360('ManagedObject',0,0xbb96607d,this) when the factory flag byte at *(arg+8)+6 is 0); [2] 0x006B5BA0 deserialize from a byte stream; [3] 0x006B5CC0 clone/copy; [4] 0x01243A70 empty no-op; [5] 0x006B41D0 NOT IN CORPUS (no function start in index); [6] 0x006C7780 returns 0. ctor = FUN_006B5C30 (only writer of the vtable besides slot0): calls base ctor FUN_005A4610, then 3x FUN_00707480 on this+0x30 / this+0x54 / this+0x78, then this[0x27]=0 (+0x9C) and u16 at +0xA0 = 0x0100. Fields seen: +0x30,+0x54,+0x78 = three 0x24-byte inline reference objects (ctor FUN_00707480 sets vtable 0x01E66080, [4]=1, [7]=0, u16[8]=0); +0x9C u32; +0xA0 u8; +0xA1 u8. Deserialize (FUN_006B5BA0) reads 6 bytes: u32 -> +0x9C, u8 -> +0xA0, u8 -> +0xA1, after calling FUN_009FBAD0 on each of the three ref objects (each of those consumes 1 byte + 8-byte id + 4 bytes = 13 bytes and calls vtable+8 of the ref object).

### Class StreamableAnimationData
The streamed animation asset payload object (one animation/anim-data resource instance). vtable 0x01E50C2C, 8 slots: [0] 0x0057F400 dtor -> FUN_0057B950 dtor body (re-writes vtable, LOCK-decrements refcount at [obj+8] of this+0x78 and [obj+4] of this+0x70, freeing when it hits 0) + conditional free; [1] 0x01243A70 empty; [2] 0x00575BB0 Deserialize; [3] 0x0056B040 clone (FUN_00A38120 type-descriptor alloc + FUN_01426100 copy); [4] 0x01243A70 empty; [5] 0x005698B0 NOT IN CORPUS; [6] 0x006C7780 returns 0; [7] 0x00575C60 release/unload. ctor = FUN_0057F3C0: writes vtable, base ctor FUN_006DA0A0, FUN_00A062A0(0), +0x6C=0, +0x70=&DAT_04DD5F8C (shared sentinel), +0x74=0xFFFFFFFF, +0x78=&DAT_04DD5F8C. Fields seen: +0x04 polymorphic handle deserialized by FUN_009FBA00(this+4, descr 0x0276B8E0) and invoked at vtable+0x1C by slot7; +0x64 pointer to a 4-byte-element array built by FUN_0040E330(this+0x64, descr, 4,4) sized from the u16 count at +0x6A (FUN_009F09F0(ptr,4,1,count,1)); +0x6C u32 (deser reads it first); +0x70 managed-object pointer + +0x74 u32 id (FUN_009F55C0(0xbb96607d, this+0x70, descr)); +0x78 refcounted pointer; +0x7C pointer released by slot7 through the global singleton at DAT_02AC40F0 vtable+0x14. Deserialize bound-checks for >= 0xD (13) bytes. Neither ctor nor slot7 has any static caller: the object is created through the reflection class descriptor at 0x0276B85C (size at +0x18, ctor at +0x30, per FUN_00A38120) and driven purely through its vtable.

### Class StreamableAnimationDataBlock
A small dynamic array (block) of 8-byte animation references; the container StreamableAnimationData wraps. vtable 0x01E50EC0, 14 slots: [0] 0x00583700 dtor (calls dtor body FUN_0057F350, which walks this+0x08 .. this+0x08+count*8 and frees the buffer when flag bits 14/15 of the dword at +0x0C are clear) + conditional free; [1] 0x009F0AB0 ManagedObject registrar; [2] 0x005712B0 Deserialize (FUN_0056E4A0 array header into this+8, then per-element FUN_009FBBE0(descr 0x0276B830, array+i*8, 0x0276B834)); [3] 0x0057F2B0 clone (alloc via descriptor 0x0276B858, base copy FUN_009F0B10, resize to count, per-element FUN_00A275C0 with stride 8); [4] 0x01243A70 empty; [5] 0x005698A0 NOT IN CORPUS; [6] 0x006C7780 returns 0; [7] 0x0056D550 clear/release; [8] 0x01243A70 empty; [9] 0x01243A70 empty; [10] 0x0169EB60 returns 0; [11] 0x01243A70 empty; [12] 0x006C7780 returns 0; [13] 0x017591A0 returns 1. ctor = FUN_00585D40: this+0x04=0, writes vtable, FUN_00A062A0(0). Fields proven by use sites: +0x08 void* array base; +0x0C u16 flags (bits 14/15 tested in the dtor); +0x0E u16 element count (loop bound everywhere, multiplied by 8); element = 8 bytes {ptr to refcounted animation object (refcount at obj+8, LOCK-dec, freed via FUN_00A0C160 at zero), u32}. Slot7 releases every element (sets the pointer field to the shared sentinel &DAT_04DD5F8C) then FUN_009F2EB0 frees the buffer.

### Class StreamableObject
Base class of the streamed-asset family; instance size **0x60** (class record 0x02797644, +0x0C = 0x60), so it is *not* the 89-slot monster `vt.py` reports (see FORGE_STREAMING-019). Real vtable 0x01E63C98, **8 slots**, proven by the next table head 0x01E63CB8 whose dtor body FUN_006DA9F0 stores 0x01E63CB8. Slot map: [0] 0x006DA1B0 destructor -> body FUN_006D8F70, conditional free FUN_00F177AA; [1] 0x01243A70 empty; [2] 0x006D8D50 Deserialize; [3] 0x006D8EB0 Clone; [4] 0x01243A70 empty; [5] 0x006C7970 NOT IN CORPUS (no function start in index); [6] 0x006C7780 returns 0; [7] 0x006D4D10 Clear (frees +0x0C and +0x14 arrays, zeroes counts). Ctor FUN_006DA0A0 (called by StreamableAnimationData's ctor FUN_0057F3C0 and by the class-record factory FUN_006DADD0, which is literally `FUN_006DA0A0(); return;`). Layout: +0x04 array A (descriptor 0x02794780, u16 flags +0x08, u16 count +0x0A, stride 4), +0x0C array B (elements are refcounted pointers, u16 flags +0x10 with bits 14/15 = buffer ownership, u16 count +0x12), +0x14 array C (descriptor 0x02794788, u16 flags +0x18, u16 count +0x1A), +0x1C refcounted pointer (descriptor 0x0279478C, sentinel &DAT_04DD5F8C), +0x20/+0x34/+0x48 three 0x14-byte embedded containers (vtable 0x01E52FC0, three self ptrs, trailing byte), +0x5C u32 context id. Deserialize bound-checks >= 9 bytes, and after the three arrays + the +0x1C pointer it copies `*(u32*)(*(stream+4)+0x180)` into +0x5C - i.e. the object records the identity of the stream context (world/section) it was loaded from. Owner: no static callers at all - created from the class record via the reflection factory; in practice only ever constructed as a base sub-object of StreamableAnimationData (0x80 bytes) and of the class whose table head is 0x01E63CB8.

### Class StreamingInstallWorldAvailableEvent
Serialisable world-streaming event ("the world <id> is now installed/available for streaming"). vtable 0x01E6A1F4, **10 slots** (proven: next table head 0x01E6A21C = head + 0x28, its dtor FUN_00754620 stores 0x01E6A21C), instance size **0x18** (class record 0x027A97DC). Slot map: [0] 0x00754580 destructor (stores vtable, base dtor FUN_005F01B0, conditional free); [1] 0x01243A70 empty; [2] 0x00754500 Deserialize; [3] 0x007545B0 Clone; [4] 0x01243A70 empty; [5] 0x00752B70 GetTypeDescriptor, returns PTR_PTR_027A7C38; [6] 0x006C7780 returns 0; [7] 0x01876710 NOT IN CORPUS; [8] 0x0043A2E0 (builds a fresh 8x4-element refcounted packet via FUN_00A085B0(8,4,...) / FUN_004061F0 / FUN_00650DF0 and refcount-swaps it into [this+0x04], i.e. a generic event-payload duplicate, the +0x04 pointer comes from the base event); [9] 0x0064A080 (forwards to FUN_005220E0 when its arg is non-null, else returns 0). Ctor FUN_00754550: base ctor FUN_005F0190 (installs base event vtable 0x01E56EFC and calls FUN_00650DF0 to build the 8x4 payload array), then vtable 0x01E6A1F4, +0x08 = 0, +0x0C = 0, byte +0x10 = 0. Deserialize reads exactly 9 bytes after the base deserialise FUN_01BFFD00: u32 -> +0x08, u32 -> +0x0C, u8 -> +0x10. Clone re-allocates through type descriptor 0x027A7C38 with FUN_00A38120 and copies the same three fields. Owner: zero static callers of the ctor; it is instantiated through the class table (record 0x027A97DC, +0x24 = the ctor itself) which is populated by the single global registration function FUN_0058AAC0 (part_00017.c:21888-23936, 1823 descriptor pointers registered with FUN_00A3F4C0, second list with FUN_00A3F420) - that registration function references both this class's descriptor 0x027A7C38 and StreamableAnimationData's 0x0276B85C.


## Open questions / next probes
- [ ] StreamableObject slot 5 (0x006C7970) and StreamableAnimationData slot 5 (0x005698B0) and StreamingInstallWorldAvailableEvent slot 7 (0x01876710) are thunks with no function row in index.sqlite. Concrete probe: `py "bf-coop\tools\gamedb.py" func 006c7970` to confirm absence, then read the 3 raw dwords at each VA out of the exe to see which target they jump to (they are very likely linker thunks to the ManagedObject registrar, same role as 0x009F0AB0 in the sibling tables).
- [ ] The three 0x14-byte embedded containers at StreamableObject +0x20/+0x34/+0x48 hold vtable 0x01E52FC0 in the ctor but the dtor re-points them at 0x01E630EC before unlinking; both vtables are unregistered in vt_class_map. Concrete probe: `py "bf-coop\subsystem-re\tools\who.py" 0x01E52FC0` and read its slot-0 dtor to name the container type (candidate: engine intrusive list header with a vtable, 5-slot element table in 0x01E630EC).
- [ ] Who *drives* these objects (the manager that calls slot 2 Deserialize and slot 7 Release) is not proven: probing `py "bf-coop\tools\gamedb.py" callers 00575bb0` and `callers 00575c60` returns 0 because the calls are virtual. Concrete probe: scan .text for the class ids 0xB215B1D3 / 0xC09E1477 (already done: only the descriptor records contain them) and scan for dword 0x0276B85C / 0x027A7C38 - the latter is referenced by FUN_0058AAC0 (registration), FUN_00752B70, FUN_007545B0 only, so ownership is by type descriptor, not by a named manager.
- [x] CLOSED 2026-10-27 (C2, FORGE_STREAMING-021): `vt_slots.tsv` 19 vs 7 -- **19 is right**. The dword at 0x01E61118 + 7*4 (0x01E61134) is `0x01A64690`, not a dtor; the real boundary is slot 19 (0x01E61164), whose deleting dtor 0x006B6190 stores it at 0x006B6196 and whose ctor 0x006B6150 stores it at 0x006B615E after base ctor 0x650DF0.

## Verification log
| when | what was checked | tool | result |
|---|---|---|---|
| 2026-10-27 wave3 | StreamableObject vtable 0x01E63C98 slot count | `vt.py --class StreamableObject` vs class record 0x02797644 + dtor boundary | walk said 89; real 8 (next head 0x01E63CB8 stored by FUN_006DA9F0); NOT a truncation - slot 89 of the walk is a null dword followed by the next table |
| 2026-10-27 wave3 | StreamableObject layout | `fn 0x006DA0A0`, `fn 0x006D8D50`, `fn 0x006D8EB0`, `fn 0x006D4D10`, `fn 0x006D8F70` | field writes/reads agree across ctor, deser, clone, clear, dtor; last write +0x5C == size-4 |
| 2026-10-27 wave3 | StreamableObject owner | `who.py --class StreamableObject`, `gamedb callers 006da0a0`, `fn 0x006DADD0` | only writers are ctor and dtor; ctor called by FUN_0057F3C0 and FUN_006DADD0 (record factory that is a bare call) |
| 2026-10-27 wave3 | StreamingInstallWorldAvailableEvent slot count | `vt.py --class StreamingInstallWorldAvailableEvent` vs `fn 0x00754620` | walk said 44; real 10 (next head 0x01E6A21C stored by FUN_00754620) |
| 2026-10-27 wave3 | StreamingInstallWorldAvailableEvent payload and creation | `fn 0x00754550`, `fn 0x00754500`, `fn 0x007545B0`, `fn 0x00752B70`, `fn 0x005F0190`, class record 0x027A97DC | 9-byte payload, 0x18 bytes, factory = ctor, no static callers |
| 2026-10-27 wave3 | class record layout used for sizes/factories | raw PE reads of records for all 5 class ids | record +0x00 name ptr, +0x04 kind (2), +0x08 class id, +0x0C instance size, +0x24 factory; sizes 0xA4 (CinematicStreamingOperator), 0x80 (StreamableAnimationData), 0x10 (StreamableAnimationDataBlock), 0x60 (StreamableObject), 0x18 (StreamingInstallWorldAvailableEvent) |
| 2026-10-27 wave3 | class registration point | `gamedb func FUN_0058aac0` | one function fills 1823 descriptor pointers (local_1f6c) and 185 (local_2ec) and registers them with FUN_00A3F4C0 / FUN_00A3F420 |
| 2026-10-27 | FORGE_STREAMING-021: CinematicStreamingOperator extent, 19 vs 7 | `data/lengths_probe.py 0x01E61118 26`, `data/disva.py installs 0x01E61164`, `data/disva.py dis 0x006B6150` | **19 slots.** Slot 19 (0x01E61164) is the next class's head: its dtor 0x006B6190 stores it at 0x006B6196 and its ctor 0x006B6150 at 0x006B615E (base ctor 0x650DF0), getter 0x02790888 vs 0x02790608. 0x01E61134 is a plain slot. `LENGTHS.tsv` |

