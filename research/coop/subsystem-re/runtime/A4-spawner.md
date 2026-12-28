# A4 — the spawner that actually creates the entity

Task: find the **consumer** of `SpawnCharacterParams` (`0xFB7FF6A5`) and `SpawnNPCParams`
(`0x94D05600`) that actually creates the entity. Binary: `AC4BFSP.exe` (base `0x400000`,
`.text` `0x00401000..0x01E39AF2`). Corpus: `C:\Users\Administrator\bf4_re\sp_src\part_*.c`
(271 parts, IDA pseudocode). Raw scans: `runtime/a4_*.py`.

## Falsifier (stated before the answer, run afterwards)

> If the two ids occur as a 32-bit constant anywhere in `.text`, or if either class
> record/handle (`0x02A191A0`/`0x02A16650`, `0x02A19260`/`0x02A166A0`) is referenced
> by a fourth code site, or if the params constructors (`0x0189DE50`, `0x018A0380`) are
> called directly, then a spawner consumer exists and the verdict below is wrong.

All three were run; output is in the tables and in "Falsifier output" at the end.

## 1. Id literals: 8 of 8 accounted for, 0 in code

`bdis`-style raw sweep of the **whole PE image** for the little-endian dwords
(`a4_scan.py`, `a4_find.py`):

| id | class | `.text` | `.rdata` | `.data` | total |
|---|---|---|---|---|---|
| `FB7FF6A5` | SpawnCharacterParams | **0** | 0 | 3 | 3 |
| `94D05600` | SpawnNPCParams | **0** | 0 | 5 | 5 |

Both ids are validated as `crc32(class name)` (`zlib.crc32`, 4/4 MATCH including
SpawnPlayerParams `0x51BA3541` and SpawnNPCInfo `0xEC820A84`). No `68 A5 F6 7F FB`
(`push imm32`) or any other immediate form exists, because the ids are **hash keys that
live in data**, never in instructions.

### Id-reference table (the required oracle)

`data/a4_spawn_ids.tsv` is the machine-readable copy.

| # | occurrence | class | container | field | class |
|---|---|---|---|---|---|
| 1 | `0x02A191B4` | SpawnCharacterParams | class record `0x02A191A0` | +0x14 own id | (a) descriptor/record |
| 2 | `0x02A19210` | SpawnCharacterParams | record `0x02A19200` = SpawnPlayerParams | +0x10 parent id | (a) descriptor/record |
| 3 | `0x02A19270` | SpawnCharacterParams | record `0x02A19260` = SpawnNPCParams | +0x10 parent id | (a) descriptor/record |
| 4 | `0x02A093D8` | SpawnNPCParams | property-descriptor entry `0x02A093D0` | +0x08 property type id | (a) descriptor/record |
| 5 | `0x02A093F8` | SpawnNPCParams | property-descriptor entry `0x02A093F0` | +0x08 property type id | (a) descriptor/record |
| 6 | `0x02A09418` | SpawnNPCParams | property-descriptor entry `0x02A09410` | +0x08 property type id | (a) descriptor/record |
| 7 | `0x02A09660` | SpawnNPCParams | property-descriptor entry `0x02A09658` | +0x08 property type id | (a) descriptor/record |
| 8 | `0x02A19274` | SpawnNPCParams | class record `0x02A19260` | +0x14 own id | (a) descriptor/record |

**Counts by class: (a) descriptor/record = 8, (b) deserialiser = 0, (c) spawner consumer = 0.**
8 of 8 accounted for; none is a code reference.

There *are* per-class serialiser entry points, but they are keyed by the **record**, not
by the id, so they are not id references: `[record+0x4C]` load / `[record+0x50]` save —
SpawnEntityParams `0x0054DEB0` / `0x00A27040`; SpawnCharacterParams and SpawnNPCParams
share `0x014E52F0` / `0x00A27040`. That is category (b), reached by pointer, so it does
not appear in the id table above.

## 2. Is the absence specific? Yes — 0 of 41 spawn classes vs 359 of 6,342 ids

`.text` aligned-dword sweep against all 6,342 reflection ids (`a4_id_sweep2.py`):

```
.text aligned hits: 918 over 6342 ids (chance ~10)
distinct ids referenced in .text: 359 of 6342
spawn family: 41 classes listed, every one  .text hits: 0
   SpawnCharacterParams FB7FF6A5 0 / SpawnNPCParams 94D05600 0 / SpawnEntityParams 423C7BFE 0
   SpawningSpecification FC668456 0 / Spawner 32018E95 0 / SpawnerComponent E2791E7F 0 / ...
top: Entity 169, CustomActionPack 52, Action 50, World 35, EntityBuilder 7
```

So class ids *are* used as immediates in code in general (Entity 169×, EntityBuilder 7×);
the entire spawn family is a structural exception. This is not a scanner blind spot.

## 3. Class-record consumers: 3 of 3 per class, all reflection

Backward pointer walk (`a4_bfs.py`) from each record reaches exactly three code sites:

| record | handle global | site 1 | site 2 | site 3 |
|---|---|---|---|---|
| SpawnCharacterParams `0x02A191A0` | `0x02A16650` | `FUN_01877940` — `return PTR_PTR_02A16650` (GetStaticClassDescriptor) | `FUN_01898B20` — calls `FUN_00A38120(handle, src)` then copies fields (Duplicate) | `FUN_01A66EA0` — 4,172+510-entry static descriptor array (registrar) |
| SpawnNPCParams `0x02A19260` | `0x02A166A0` | `FUN_018779E0` — `return PTR_DAT_02A166A0` (GetStaticClassDescriptor) | `FUN_01898F90` — `FUN_00A38120(handle, src)` + `FUN_01898B20` (Duplicate) | `FUN_01A66EA0` — same static array |

Direct calls to the param constructors: **0** — `a4_calls.py 0x0189DE50 0x0189FDD0
0x0189FE00 0x018A0380` returns 5 sites, *all* inside the ctor family itself
(`0x0189DFA0`, `0x0189E010`, `0x0189FDD7`, `0x0189FE09`, `0x018A0389`). Objects can only
be made through the generic factory.

### The only factory that exists

`FUN_00A38120(record, existing)` — generic instantiator:

```
if (existing == 0) {
    size = *(u32*)(record + 0x18);                 // = 0xE4 for both params classes
    heap = FUN_00A085B0(size, *(u8*)(record+0x58) & 0x7f, DAT_04DD5EE0);
    obj  = FUN_004061F0(size, 1, heap);
    (**(code**)(record + 0x30))(obj);              // ctor
}
return obj;
```

There is no caller that passes a *gameplay* argument; it is the reflection allocator.

## 4. Params vtables: 40 slots each, nothing that creates an entity

`FUN_0189DE50` (SpawnCharacterParams ctor) writes vtable `0x026FD4F0`;
`FUN_018A0380` (SpawnNPCParams) writes `0x026FD610`; `FUN_0189FE00`
(SpawnPlayerParams) writes `0x026FD580`. All 40 slots of `0x026FD4F0` were resolved
(`a4_vt.py`); the class-specific ones are:

| slot | offset | function | what it does |
|---|---|---|---|
| 3 | +0x0C | `FUN_01898B20` / `FUN_01898F90` | Duplicate (copy ctor) |
| 5 | +0x14 | `FUN_01877940` / `FUN_018779E0` | GetStaticClassDescriptor |
| 10, 20 | +0x28, +0x50 | `FUN_0045B5A0` | `IsReadyToSpawn`-shaped predicate (`if (this[0x23]==0) call vt[0x80],vt[0x84]`) |
| 21 | +0x54 | `FUN_018A18D0` | reads `+0x98,+0xAC,+0xC4,+0xCC(count +0xD2),+0x94`; rewrites each extra-object entry and calls `FUN_0045E330` |
| 22 | +0x58 | `FUN_018A19D0` | reads `+0xCC/+0xD2`; calls `FUN_01588240(client, entity, id, x)` per entry, then zeroes the count |
| 8 | +0x20 | `FUN_00422EA0` / `FUN_018A0460` | per-class override (release/hook) |

Slots 21/22 are the **only** params methods that touch world state. They walk an
`0x20`-stride array of already-existing extra objects and hand them to a spawning
*client* (`FUN_01588240`). They register companions of a spawn — they do not create the
principal entity, and they require an already-constructed params instance.

### Params fields actually read (from the corpus, not guessed)

`FUN_01898B20` (Duplicate) copies: `+0x98` (ref, via `FUN_00A27550`), `+0xA0` (handle,
via `FUN_00A2B760`), `+0xA4` (array, count `u16 +0xAA`, via `FUN_00A09AB0`), `+0xAC`
(handle, via `FUN_00A275A0`), and frees `+0xD4/+0xDC` buffers (flags `+0xD8/+0xE0`,
`u16 +0xE2`). Slots 21/22 additionally read `+0xC4`, `+0xCC`, `+0xD2`, `+0x94`.
No function reads those offsets to feed a character factory.

## 5. Where the engine's spawner actually is

`FUN_005FAC00` is `EntityBuilder::BuildEntityWithSelector` (the live-proven PC address,
`AC4-CAPABILITY-MATRIX.md:51`). It has **0 direct call/jmp xrefs** — it is entered only
through vtable slot `+0x44` (slot 17), as the capability matrix says. It calls the
builder's own virtuals `+0x4C` and `+0x40` and returns an entity handle in `*param_1`.
Nothing in it, or in its arguments, is a `SpawnCharacterParams`.

Naming evidence for who owns the step *above* it (PS3 `pubnames`, 467,566 symbols; names
only — these offsets are **not** PC addresses):

```
scimitar::SpawnEntityParams::GenerateEntity / GenerateEntityInternal / SelectEntity /
          SelectInternal / SetSelector / RegisterSpawnedEntity / SpawnExtraObjects /
          RegisterExtraObjects / IsReadyToSpawn / ValidateEntityBuilder / FastLoad
scimitar::SpawningClient::PreSpawnProcess / PreAcquireProcess / AddSpawnRequest /
          HandleSpawningRequestSuccess / GetSpawnedEntityRequest
scimitar::SpawnCharacterParams::{GetClassDescriptor, Destruct, GetItemSourceID, AddTo_ColumnTags}
scimitar::SpawnNPCParams::{GetClassDescriptor, Destruct}          (no spawn method at all)
```

So the spawner is the **base** class `SpawnEntityParams`; the derived classes are pure
data (`GetItemSourceID`, column tags) plus their base copy ctor. The id-keyed lookup
never appears in that chain.

## Verdict

**A complete character cannot be spawned through this path, statically.**

Reasoning, in the order the evidence forces it:

1. The two ids are inert data keys (8/8 occurrences are record/property descriptors;
   0/8 are code). There is no `if (id == 0xFB7FF6A5)`-style consumer anywhere.
2. The only way to obtain a typed params object is `FUN_00A38120(record, 0)` (reflection
   factory) or the Duplicate slots. Both produce a params *record*; both are only
   reachable from the three reflection sites per class.
3. No function reads the params' fields (`+0x94,+0x98,+0xA0,+0xA4,+0xAA,+0xAC,+0xC4,
   +0xCC,+0xD2`) to feed a factory. The only readers are the copy ctor and the
   extra-object registration slots.
4. Entity creation in this build is `EntityBuilder::BuildEntityWithSelector`
   (`FUN_005FAC00`, vtable slot `+0x44`), fed a *selector*, and the selector path is
   owned by `SpawnEntityParams::SelectEntity/GenerateEntity` (named in symbols, not
   id-keyed, and not resolvable to a PC address from this corpus).

The callable path that exists is: `FUN_00A38120(class_record, 0)` → params object →
`EntityBuilder` selector (built by `SpawnEntityParams::Select*`) → `FUN_005FAC00` →
entity. The `SpawnCharacterParams`/`SpawnNPCParams` **id** is not part of it.

## Falsifier output

```
$ py a4_scan.py                          # whole-image dword scan
FB7FF6A5 (SpawnCharacterParams): 3 raw occurrences  -> .data only
94D05600 (SpawnNPCParams):       5 raw occurrences  -> .data only

$ py a4_find.py 0x026FD4F0 0x026FD580 0x026FD610 --sections=.text
VA 0x026fd4f0 : 2 hit(s)   [FUN_01898C20 dtor, FUN_0189DE50 ctor]
VA 0x026fd580 : 3 hit(s)   [FUN_0189DFA0, FUN_0189DFD0, FUN_0189FE00 - all ctor/dtor]
VA 0x026fd610 : 4 hit(s)   [FUN_01898FC0, FUN_0189E010, FUN_0189E030, FUN_018A0380 - ctor/dtor]

$ py a4_calls.py 0x0189DE50 0x0189FDD0 0x0189FE00 0x018A0380
call/jmp -> 0x0189de50 : 5 site(s), all in 0x0189xxxx ctor family
call/jmp -> 0x0189fdd0 : 0 site(s)
call/jmp -> 0x0189fe00 : 0 site(s)
call/jmp -> 0x018a0380 : 0 site(s)

$ py a4_calls.py 0x005FAC00 0x0030E860
call/jmp -> 0x005fac00 : 0 site(s)        # virtual-only, slot +0x44
call/jmp -> 0x0030e860 : 0 site(s)        # virtual-only

$ py a4_id_sweep2.py
.text aligned hits: 918 over 6342 ids (chance ~10)
distinct ids referenced in .text: 359 of 6342
41/41 spawn-family ids: .text hits 0
```

Reconciliation: **8 of 8 id dwords accounted for** (8 (a), 0 (b), 0 (c));
**6 of 6 class-record code sites** accounted for (2 getters, 2 duplicate, 2 static
arrays); **0 direct ctor calls**; **0 id immediates in `.text`**.

## Limits (not softened)

* The PS3 symbol table gives names, not PC addresses; I did **not** map
  `GenerateEntity` to an RVA, so the selector path above `FUN_005FAC00` is named,
  not address-resolved.
* `FUN_005FAC00` is reachable only by virtual dispatch; 663 `(*x+0x44)(...)` call sites
  exist in the corpus and cannot be type-attributed statically. This does not rescue the
  id path: no such site can hold a params object, because no code outside the three
  reflection sites ever obtains its type handle.
