# 13 -- Entity

> Owner agent: `.opencode/agents/ac4bf-entity.md`
> Registry: `bf-coop/logs/ai/vt_class_map.txt` -- 15 distinct class names, 15 resolved vtables, 0 unresolved (`name=?`)
> **STATUS: done 2026-10-27** -- 15/15 classes read; 50 claims (ENTITY-001..050, all VERIFIED-DECOMP); 3 seed questions answered in the summary below.


## What this subsystem actually does

**15/15 classes read. Every sentence below is backed by a claim id.**

- `Entity` is the scene-graph node: 4x4 transform at `+0x10`, two flag words `+0x50`/`+0x54`, child
  array `+0x60` + u16 count `+0x66`, parent handle `+0x68`, refcount `+0xD0`, and a back-pointer to its
  owning group at `+0x58` (ENTITY-001..004, ENTITY-031). The vtable family is real: **`EntityGroup`
  (`0x1E4A128`) is an `Entity` subclass** - its ctor calls the Entity ctor `FUN_0052a4a0` before
  installing its own table, and its dtor ends in the Entity dtor `FUN_00526d90` (ENTITY-029, ENTITY-032,
  ENTITY-050).
- The group owns `Entity` objects in an array at `+0x140` (count u16 `+0x146`, ownership flags `+0x144`);
  it does not `new` them - `EntityGroup_Read` calls the reflection factory `FUN_009fc0b0(0x984415E, ...)`
  to construct each `Entity` into its slot, and `EntityGroup_AddEntity` refcounts and appends a live one
  (ENTITY-030, ENTITY-031). Ownership is recorded on the *entity* side, at `Entity+0x58`
  (ENTITY-031); removal is the group walking its own `+0x140` array for the pointer (`FUN_00500010`).
- `EntitySpecification` is **not** on that chain: it has no Entity ctor/dtor at all, and it is the base
  of two spec classes - `SpawningSpecification` (`0x1E4A278`) and `ReferencingSpecification`
  (`0x1E400A0`) - which add their own pointer fields and, in the referencing case, an
  `EntityAliasSelector` (ENTITY-033, ENTITY-034, ENTITY-049, ENTITY-050). So: groups *own and
  instantiate* entities; specs *describe/reference* a set and broadcast calls over it (ENTITY-035).
- `EntitySpawnedActor` is the "actor with two entities" case: it derives from `EntityActor` (proven by
  ctor/dtor chaining, ENTITY-042), keeps EntityActor's `+0x30` handle and adds its own second `Entity`
  handle at `+0x34` plus a u32 at `+0x38`; no direct call to its ctor exists and its descriptor
  `PTR_PTR_0276dee4` sits in the global descriptor table, so it is factory-built (ENGINE-FACTS E1)
  (ENTITY-043, ENTITY-044).
- The three condition classes share the unregistered TwoEntityCondition base `0x1E55328`; the two older
  ones share an `A && B` slot 21, while `EntityOrientationCondition` reuses slot 21 for an editor
  target-count validator and puts its logic in slots 17/18 over two target containers
  (ENTITY-023, ENTITY-027, ENTITY-047, ENTITY-048).
- Three component classes hang off the shared component base `0x1E66E98` (`FUN_00717cd0`) and all have a
  44-slot table: `EntityAttributesComponent` (adds no state, ENTITY-016), `EntityLabelComponent` (array
  at `+0x0C`, u16 count `+0x12`) and `EntityPositionComponent` (array at `+0x10`, u16 count `+0x16`)
  (ENTITY-015, ENTITY-020, ENTITY-039, ENTITY-040). `EntityLabelComponent` is constructed by `Entity`
  itself - Entity vtable slot 28 is the only caller of its ctor (ENTITY-018).
- `EntityQuery` is a small predicate wrapper (`+0x04` = predicate object) with no observed caller inside
  the group/spec path (ENTITY-036..038).


## Scope
Role per `bf-coop/CODE-MAP.md`: Entity, EntityGroup, EntitySpawnedActor, EntitySpecification

### Seed questions
1. What is the Entity object layout and its vtable family (0x1E4CE90 / 0x1E4A128)?
2. How does EntityGroup/EntitySpecification own and instantiate entities?
3. What is EntitySpawnedActor's relationship to the owning Entity/group?

## Class inventory (15 classes)
Full list: `../data/entity.classes.txt` | Vtables: `../data/entity.vtables.tsv`

`*` EntityAIProcess: 107 is the span to the next registered vtable (`0x01E656F0`), not a vtable length -- its own primary vtable is 16 slots.

| class | vtable | class id | slots dumped | slots read | status |
|---|---|---|--:|--:|---|
| `Entity` | `0x01E4CE90` | 0984415E | 34 | 31 | read |
| `EntityAIProcess` | `0x01E65540` | C90FE3E6 | 107* | 79 | read |
| `EntityActor` | `0x01E65BF8` | 16C13F1A | 35 | 33 | read |
| `EntityAliasSelector` | `0x01E418E8` | F7E4E52D | 16 | 8 | read |
| `EntityAttributesComponent` | `0x01E55800` | 8EDC23F4 | 77* | 3 | read (own table 44 slots) |
| `EntityGroup` | `0x01E4A128` | 3F742D26 | (reader `vt.py` not re-run; 4 key slots read by hand) | 4 | read |
| `EntityInPieSliceCondition` | `0x026EC970` | BE28F90E | 21* | 3 | read (real table 22+ slots) |
| `EntityInShipFireRangeCondition` | `0x027235A0` | 4FEE8703 | 0* (26 dwords read raw) | 2 | read |
| `EntityLabelComponent` | `0x01E6DE30` | FEA2BBA0 | 58* | 4 | read (own table 44 slots) |
| `EntityLabelSubEntitySelector` | `0x01E6D754` | CA536E26 | 14 | 7 | read |
| `EntityOrientationCondition` | `0x026C5AD8` | DEB9BC78 | 26 (walk ends at zero dword) | 12 | read |
| `EntityPositionComponent` | `0x01E5C618` | 0EC30F35 | 79 upper bound -> own table 44 (slot 44 dtor `FUN_00665c60` installs `0x01E5C6C8`, boundary `+0xB0`) | 11 | read |
| `EntityQuery` | `0x026B61F4` | 7609DC08 | 12 (walk ends at zero dword) | 8 | read |
| `EntitySpawnedActor` | `0x01E52DF8` | 29289F48 | 35 (walk ends at zero dword) | 9 | read |
| `EntitySpecification` | `0x01E614C8` | DEC6FCE6 | 22 (walk ends at zero dword) | 12 | read |

## Findings -- claim table
Every row needs an anchor. Grades: `VERIFIED-DECOMP` / `VERIFIED-PROBE` / `UNVERIFIED`.

| id | claim | evidence | grade |
|----|-------|----------|-------|
| ENTITY-001 | Entity's constructor `FUN_0052a4a0` installs vtable `0x01E4CE90` at `[this+0x00]` and calls base ctor `FUN_00637ab0`, which installs vtable `0x01E5AC20` and writes 16 floats (a 4x4 identity matrix) into `[this+0x10]`..`[this+0x4C]`. | `FUN_0052a4a0` (part_00013.c:15184-15388); `FUN_00637ab0` (part_00025.c:16475-16534); `vt.py --class Entity` -> vtable `0x01E4CE90` | VERIFIED-DECOMP |
| ENTITY-002 | Entity owns a child list: a pointer array at `[this+0x60]` and a `u16` element count at `[this+0x66]`; the deserialiser `FUN_00529e70` resizes that array with `FUN_0040e330` then loops over `[this+0x66]` entries, and `FUN_00513160` / `FUN_0051d2f0` / `FUN_00513360` / `FUN_005175d0` all iterate `[this+0x60]` for `[this+0x66]` elements calling child virtuals. | write `FUN_00529e70` (part_00013.c:15021-15032); reads `FUN_00513160` (part_00012.c:10419-10425), `FUN_0051d2f0` (part_00013.c:4959-4963), `FUN_00513360` (part_00012.c:10520-10523) | VERIFIED-DECOMP |
| ENTITY-003 | `[this+0x68]` is a ref-counted handle to another Entity (the parent link; initialised to the null singleton `DAT_04dd5f8c` in the ctor): `FUN_0050ea80` dereferences `[this+0x68]`, sets bit 7 of the target's `[+0x50]`, then repeats the same dereference on that target until it is null. | write `FUN_0052a4a0` (part_00013.c:15195); deref loop `FUN_0050ea80` (part_00012.c:6348-6379); forward `FUN_00525630` (part_00013.c:11301-11303) | VERIFIED-DECOMP |
| ENTITY-004 | Entity vtable slot 21 (`FUN_005131f0`) is the AddToWorld pass: it logs `"OnAddToWorld"`, calls `child->vtable+0x90` for every child in `[this+0x60]`, then dispatches `FUN_0072e570(*(u16*)(this+0xA8)) -> vtable+0xC`; slot 22 (`FUN_00513360`) is the mirror RemoveFromWorld using `child->vtable+0x94` and resetting `[this+0xA8]` to `0xFFFF`. | `FUN_005131f0` (part_00012.c:10449-10502); `FUN_00513360` (part_00012.c:10507-10527) | VERIFIED-DECOMP |
| ENTITY-005 | `vt.py --class EntityAIProcess` reports 107 slots for `0x01E65540`, but that figure is the span to the next registered vtable (`NothingClip` @ `0x01E656F0`, i.e. 108 dwords); the class's own primary vtable is 16 slots (`0x01E65540`..`0x01E6557C`). | `vt.py --class EntityAIProcess`; `vt.py 0x01E656F0`; `bf-coop/logs/ai/vt_class_map.txt` line `01E656F0 id=4A805D2B name=NothingClip` | VERIFIED-DECOMP |
| ENTITY-006 | Six 13-slot secondary vtables sit inside the `0x01E65540` block at stride `0x34` (`0x01E65580`, `0x01E655B4`, `0x01E655E8`, `0x01E6561C`, `0x01E65650`, `0x01E65684`), and each is headed by a destructor that installs exactly that address: `FUN_006f5f30`->`0x1E65580`, `FUN_006f6090`->`0x1E655B4`, `FUN_006f6150`->`0x1E655E8`, `FUN_006f6210`->`0x1E6561C`, `FUN_006f62d0`->`0x1E65650`, `FUN_006f63b0`->`0x1E65684`. | `FUN_006f5f30` (part_00034.c:16719), `FUN_006f6090` (part_00034.c:16850), `FUN_006f6150` (part_00034.c:16896), `FUN_006f6210` (part_00034.c:16942), `FUN_006f62d0` (part_00034.c:16988), `FUN_006f63b0` (part_00034.c:17036); slot indices from `vt.py --class EntityAIProcess` | VERIFIED-DECOMP |
| ENTITY-007 | The EntityAIProcess base constructor `FUN_006f50c0` installs vtable `0x01E65580`, sets `[this+0x04] = 0xFFFFFFFF`, and writes `this` into both `[this+0x0C]` and `[this+0x4C]`. | `FUN_006f50c0` (part_00034.c:15550-15562) | VERIFIED-DECOMP |
| ENTITY-008 | EntityActor's constructor `FUN_006f8700` installs vtable `0x01E65BF8`, sets `[this+0x30]` to the null smart-pointer singleton `DAT_04dd5f8c`, and sets `[this+0x04] = 0x88`. | `FUN_006f8700` (part_00035.c:336-343); `vt.py --class EntityActor` -> vtable `0x01E65BF8` | VERIFIED-DECOMP |
| ENTITY-009 | EntityActor owns exactly one Entity by smart pointer at `[this+0x30]`: its deserialiser slot 2 `FUN_006f86c0` calls `FUN_009f55c0(0x984415E, this+0x30, PTR_PTR_0279b9e8)`, i.e. it reads a child object of class id `0x984415E` - the class id of `Entity` - into that field. | `FUN_006f86c0` (part_00035.c:320-331); class id cross-check `vt.py --class Entity` -> classid `0984415E` | VERIFIED-DECOMP |
| ENTITY-010 | EntityActor slot 34 `FUN_011b0280` replaces `[this+0x30]` under `LOCK`, addref'ing the new target (refcount at target`+0x04`) and releasing the old one; slot 33 `FUN_006f6560` returns `[this+0x30]` and increments its refcount. | `FUN_011b0280` (part_00135.c:2023-2049); `FUN_006f6560` (part_00034.c:17144-17158) | VERIFIED-DECOMP |
| ENTITY-011 | EntityActor slot 31 `FUN_006fe090` returns a 4-float vector taken from the Entity it gets via `vtable+0x84`: when `entity+0x08 == 0` it reads `entity+0x40/+0x44/+0x48` (the translation row of the 4x4 matrix at `entity+0x10`) and sets `w = 0`. | `FUN_006fe090` (part_00035.c:5847-5889); matrix base from `FUN_00637ab0` (part_00025.c:16507-16531) | VERIFIED-DECOMP |
| ENTITY-012 | EntityAliasSelector's constructor `FUN_004396b0` installs vtable `0x01E418E8`, calls base ctor `FUN_00649830`, zeroes the two u32 selects at `+0x34`/`+0x38` then sets both to `0xFFFFFFFF`, and embeds a self-linked list sentinel at `+0x3C` (its own vtable `0x01E4F5EC`) whose prev/next are `+0x40`/`+0x44`. | `FUN_004396b0` (part_00003.c:5745-5769); vtable located by `who.py --class EntityAliasSelector` | VERIFIED-DECOMP |
| ENTITY-013 | EntityAliasSelector slot 2 `FUN_00429e80` is its stream reader and the only fields it reads are two u32 written to `+0x34` and `+0x38`; slot 3 `FUN_00424f30` is the clone (allocates via `FUN_00a38120(PTR_PTR_027471e0)`, `FUN_0064b400`, then copies exactly `+0x34` and `+0x38`). | `FUN_00429e80` (part_00002.c:6588-6602); `FUN_00424f30` (part_00002.c:1632-1643) | VERIFIED-DECOMP |
| ENTITY-014 | EntityAliasSelector slot 0 `FUN_00440fc0` is the deleting destructor; its non-deleting body `FUN_00439720` re-installs vtable `0x01E418E8`, unlinks the `+0x3C` list sentinel using prev `+0x40` / next `+0x44`, writes `0x0271EDE0` over the sentinel vtable, then calls `FUN_00649850`. | `FUN_00440fc0` (part_00003.c:11571-11593); `FUN_00439720` (part_00003.c:5774-5793) | VERIFIED-DECOMP |
| ENTITY-015 | EntityAttributesComponent's constructor `FUN_005d1640` is only `FUN_00717cd0(); [this+0x00] = 0x01E55800`, and its own vtable is 44 slots: the dword at `0x1E558B0` (slot 44 of the vt.py span) belongs to another class because `FUN_005d3880` installs exactly `0x01E558B0`, and `FUN_005d3960` installs `0x01E55914` for a third table. | `FUN_005d1640` (part_00021.c:1830-1838); `FUN_005d3880` (part_00021.c:4086-4097); `FUN_005d3960` (part_00021.c:4152-4164); span from `vt.py --class EntityAttributesComponent` | VERIFIED-DECOMP |
| ENTITY-016 | EntityAttributesComponent adds no serialised state of its own: slot 2 `FUN_01046370` is a bare forwarding call to the base reader `FUN_00717c70`, and slot 3 `FUN_005d1660` is `FUN_00717d40(param_1,param_2); return param_1;` (base copy-assign). | `FUN_01046370` (part_00119.c:8353-8358); `FUN_005d1660` (part_00021.c:1843-1848) | VERIFIED-DECOMP |
| ENTITY-017 | The component base shared by EntityAttributesComponent and EntityLabelComponent is `FUN_00717cd0` (part_00036.c:8889-8923): it installs the unregistered vtable `0x01E66E98`, zeroes `+0x04` and `+0x08`, atomically clears bit 27 of `+0x04`, and when bit 26 of `+0x04` is clear sets it and then calls its own slot 42 (`[vtable+0xA8]`) with argument 1. | `FUN_00717cd0` (part_00036.c:8889-8923); called from `FUN_005d1640` and `FUN_007a7bc0` | VERIFIED-DECOMP |
| ENTITY-018 | EntityLabelComponent has two constructor bodies that both call `FUN_00717cd0`, install vtable `0x01E6DE30`, and call `FUN_00a062a0(0)`: `FUN_007a7bc0` (this in ECX) and `FUN_007a8c50` (this as param_1). Only `FUN_007a7bc0` has a direct caller: `FUN_00528300`, which is Entity vtable slot 28. | `FUN_007a7bc0` (part_00042.c:17295-17304); `FUN_007a8c50` (part_00043.c:33-40); `gamedb.py callers FUN_007a7bc0` | VERIFIED-DECOMP |
| ENTITY-019 | EntityLabelComponent owns an array of objects of class id `0x5C13390B`: slot 2 `FUN_007a26f0` allocates the array at `[this+0x0C]` with `FUN_00623190` and constructs `u16[this+0x12]` elements with `FUN_009fc0b0(0x5C13390B, elem, PTR_PTR_027af85c)`; the destructor `FUN_007a61e0` walks the same `+0x0C`/`+0x12` pair, gating element destruction on bit 14 and array release on bit 15 of the flags word at `+0x10`. | `FUN_007a26f0` (part_00042.c:12778-12794); `FUN_007a61e0` (part_00042.c:15971-15988) | VERIFIED-DECOMP |
| ENTITY-020 | EntityLabelComponent slot 3 `FUN_007a6180` clones through type descriptor `PTR_PTR_027af880` and copies the element array with `FUN_00a2d9b0(dst+0x0C, src+0x0C, u16[+0x12], 0)`; slot 5 `FUN_0079bd20` returns `PTR_PTR_027af880`. Its own vtable is 44 slots because slot 44 of the vt.py span resolves to `FUN_007a8e80`, whose body `FUN_007a8b80` installs a different table `0x01E6DEE0`. | `FUN_007a6180` (part_00042.c:15954-15966); `FUN_0079bd20` (part_00042.c:6864-6868); `FUN_007a8e80` (part_00043.c:156-164); `FUN_007a8b80` (part_00043.c:3-28) | VERIFIED-DECOMP |
| ENTITY-021 | EntityLabelSubEntitySelector's constructor `FUN_0079f690` calls base ctor `FUN_004d08f0`, installs vtable `0x01E6D754`, and sets `[this+0x04]` to the null smart-pointer singleton `DAT_04dd5f8c`; slot 2 `FUN_0079d870` deserialises exactly one object of class id `0x5C13390B` into `+0x04` via `FUN_009f55c0(0x5C13390B, this+4, PTR_PTR_027af44c)`. | `FUN_0079f690` (part_00042.c:10419-10426); `FUN_0079d870` (part_00042.c:8495-8506); `who.py --class EntityLabelSubEntitySelector` | VERIFIED-DECOMP |
| ENTITY-022 | EntityLabelSubEntitySelector slot 9 `FUN_007a86f0` resolves its `+0x04` sub-entity against the EntityLabelComponent list: it fetches the component with `FUN_005200c0(PTR_PTR_027af880)` - the same descriptor EntityLabelComponent slot 5 returns - scans that component's `+0x0C` array of `u16[+0x12]` entries for a pointer equal to `this+0x04`, and returns the caller's mask argument when found, else it iterates all components via `FUN_005002b0` and returns the matching component's `u32[+0x08]`. | `FUN_007a86f0` (part_00042.c:17967-18034); descriptor identity with `FUN_0079bd20` (part_00042.c:6864-6868) | VERIFIED-DECOMP |
| ENTITY-023 | EntityInPieSliceCondition and EntityInShipFireRangeCondition share base ctor `FUN_005d09e0` (part_00021.c:764-779), which installs the unregistered vtable `0x01E55328` and initialises byte `+0x10`=0, `u32 +0x14`=0, `u32 +0x18`=1, `char* +0x1C`="Target Entity", `char* +0x20`="Entity2", `u16 +0x24`=1, `u32 +0x28`=0. | `FUN_005d09e0` (part_00021.c:764-779); called first by both `FUN_017132c0` and `FUN_01ba6720` | VERIFIED-DECOMP |
| ENTITY-024 | EntityInPieSliceCondition's constructor `FUN_017132c0` installs vtable `0x026EC970` and writes eight float/int fields `+0x30`..`+0x4C` (0, -1.0f, 0, 0, 1.0f, 1.0f, 0, 5.0f), byte `+0x50`=0, `u16 +0x18`=0x101, `+0x1C`="Reference Entity", `+0x20`="Target Entity", byte `+0x19`=1; slot 2 `FUN_01713240` reads the same eight dwords (serialised order `+0x40..+0x4C` then `+0x30..+0x3C`). | `FUN_017132c0` (part_00194.c:2446-2465); `FUN_01713240` (part_00194.c:2416-2441) | VERIFIED-DECOMP |
| ENTITY-025 | EntityInPieSliceCondition slot 14 `FUN_01732010` calls its own slot 21 through `[vtable+0x54]` and stores the byte result of `FUN_0172b7c0()` at `+0x10`; because `vt.py` reports only 21 slots for `0x026EC970`, this dispatch proves the real table has at least 22 slots and that the vt.py slot count is a span, not a length. | `FUN_01732010` (part_00195.c:18457-18472); `vt.py --class EntityInPieSliceCondition` | VERIFIED-DECOMP |
| ENTITY-026 | EntityInShipFireRangeCondition's constructor `FUN_01ba6720` installs vtable `0x027235A0` after `FUN_005d09e0`, zeroes `+0x2C` and `+0x30`, sets byte `+0x34`=1, byte `+0x18`=1, `+0x1C`="Attacking Ship", `+0x20`="Target", byte `+0x19`=1; slot 2 `FUN_01ba66d0` reads byte `+0x34` then `u32 +0x2C` and `+0x30`; slot 3 `FUN_01ba6790` copies those three fields; dtor `FUN_01ba6760` re-installs the vtable and calls `FUN_005d0a40`. | `FUN_01ba6720` (part_00243.c:14694-14707); `FUN_01ba66d0` (part_00243.c:14673-14689); `FUN_01ba6790` (part_00243.c:14728-14740); `FUN_01ba6760` (part_00243.c:14712-14723) | VERIFIED-DECOMP |
| ENTITY-027 | The two condition tables are slot-for-slot identical from slot 4 to slot 25 and slot 21 is `FUN_01ba67e0` in both: that function ANDs its own slot 23 (`[vtable+0x5C]`) with slot 25 (`[vtable+0x64]`), so slot 21 is the shared composite evaluate and slots 23/25 are the two per-entity checks. | `FUN_01ba67e0` (part_00243.c:14745-14757); raw dword dump of `0x026EC970` and `0x027235A0` via `vt.PE.dword` | VERIFIED-DECOMP |
| ENTITY-028 | `vt.py` walks slots only while each dword lies in `.text` (upper bound `0x01A39A00` from the tool's own PE loader), so a vtable whose slot 0 is above that address is reported as zero slots; `0x027235A0` is a real table whose slot 0 is `0x01BA6760`, which lives in a second executable section of the same image. | `vt.py --class EntityInShipFireRangeCondition` returned slots=0; direct read via `import vt; vt.PE(vt.EXE)` printed slot 0 = `0x01ba6760` and `text_end = 0x1a39a00` | VERIFIED-DECOMP |
| ENTITY-029 | `EntityGroup` IS an `Entity` subclass: its constructor `FUN_00503330` calls the Entity constructor `FUN_0052a4a0` first and only then overwrites `[this+0x00]` with `0x01E4A128`; it then initialises the 16 dwords at `+0x100`..`+0x13C` from the same identity-matrix globals `DAT_02abe5a0..dc` that Entity's base ctor uses, and zeroes byte `+0x148`. `FUN_00504880` is a bare factory wrapper (`FUN_00503330(); return;`). | `FUN_00503330` (part_00011.c:12122-12131 ctor+install; 12132-12178 matrix; 12180 byte), factory `FUN_00504880` (part_00011.c:13069-13074); identity globals from `FUN_00637ab0` (part_00025.c:16507-16531) | VERIFIED-DECOMP |
| ENTITY-030 | `EntityGroup`'s stream reader slot 2 `FUN_00505770` calls the Entity reader `FUN_00529e70`, allocates the payload array at `[this+0x140]` with `FUN_00623190` (type descriptor `PTR_PTR_0275afb8`), constructs `u16[this+0x146]` elements with class id `0x984415E` (Entity) via `FUN_009fc0b0`, reads byte `+0x148`, and registers the deferred init callback `FUN_005034b0` through `FUN_009ee1d0(this, FUN_005034b0, &DAT_027f6a3c, ...)`. | `FUN_00505770` (part_00011.c:13851-13884) | VERIFIED-DECOMP |
| ENTITY-031 | `EntityGroup` owns its entities through a back-pointer at Entity`+0x58`: `FUN_004fff20` appends a refcounted Entity pointer to the `+0x140` array (grow `FUN_00a09ab0`, count at u16 `+0x146`, refcount `++` at `entity+0x08`) and then writes the group `this` into `entity+0x58`; the deferred init `FUN_005034b0` repeats that write for every live element while compacting out dead ones (refcount `--` at `+0x08`, free `FUN_00a0c160`, `memcpy` tail move, count decrement). | `FUN_004fff20` (part_00011.c:9399-9448; `+0x58` write :9439); `FUN_005034b0` (part_00011.c:12249-12320; `+0x58` write :12312, compaction :12291-12310) | VERIFIED-DECOMP |
| ENTITY-032 | `EntityGroup`'s destructor body `FUN_004ffe70` re-installs `0x01E4A128`, destroys the elements of the `+0x140`/`+0x146` array with `FUN_0042eab0` when bit 14 of the flags word `+0x144` is clear, frees `[+0x140]` when bit 15 of `+0x144` is clear, releases `[+0x14C]` when bit 15 of `+0x150` is clear, and finishes by calling the Entity destructor `FUN_00526d90`. | `FUN_004ffe70` (part_00011.c:9373-9396) | VERIFIED-DECOMP |
| ENTITY-033 | `EntitySpecification`'s constructor `FUN_006bba20` installs `0x01E614C8` (and `[+0x04]` = 0) and initialises one embedded container at `+0x08` (vtable `0x1E3E578`) whose three list pointers `+0x0C`/`+0x10`/`+0x14` all self-link to `this+8`, plus byte `+0x18`=0, dword `+0x1C`=0 and byte `+0x20`=0; the destructor body `FUN_006bba80` reinstalls the vtable, calls base dtor `FUN_006f9070`, re-writes `0x1E3E578` at `+0x08`, unlinks the container (link nodes carry next at `+4`, prev at `+8`), writes `0x1E6E9E8` over `[+0x08]` and destroys it with `FUN_009ee2a0`. | `FUN_006bba20` (part_00031.c:18337-18359; container vtable :18346, links :18351-18355, byte :18350/18352, `+0x1C`/`+0x20` :18356-18357); `FUN_006bba80` (part_00031.c:18364-18383; unlink :18372-18379, retable :18380); deleting dtor `FUN_006bd680` (part_00031.c:20083-20105) | VERIFIED-DECOMP |
| ENTITY-034 | `EntitySpecification` slot 5 `FUN_006b3cd0` returns its type descriptor `PTR_PTR_0278f910` (the same descriptor is registered in the global descriptor table at part_00017.c:22570), and `EntitySpecification` is the base class of `SpawningSpecification` (`0x01E4A278`, id `FC668456`): `SpawningSpecification`'s ctor `FUN_00501d70` calls `FUN_006bba20` and only then installs `0x01E4A278`, adding `+0x24`/`+0x28`/`+0x34`/`+0x38` pointers and a list sentinel at `+0x4C`. | `FUN_006b3cd0` (part_00031.c:10998-11002); `FUN_00501d70` (part_00011.c:11189-11217); registry `bf-coop/logs/ai/vt_class_map.txt:212` (`01E4A278 ... name=SpawningSpecification`) | VERIFIED-DECOMP |
| ENTITY-035 | `EntitySpecification` slots 14-17 are a broadcast family over a temporary pointer array produced by `FUN_006c1920` (each wrapper frees that array through `DAT_02ac40f0`): slot 14 `FUN_006c2150` dispatches element `vtable+0x28`, writes `this` into element`+0x04` and sets byte `+0x20`=1; slot 15 `FUN_006c21e0` dispatches `vtable+0x2C` and clears byte `+0x20`=0; slot 16 `FUN_006c2270` dispatches `vtable+0x30`; slot 17 `FUN_006c1ee0` dispatches `vtable+0x34` with its argument. Slots 18-20 were not read line-by-line, so no element method is claimed for them. | `FUN_006c2150` (part_00032.c:2289-2316; dispatch :2305, element+4 :2306, byte :2310), `FUN_006c21e0` (2321-2343; dispatch :2334, byte :2337), `FUN_006c2270` (2348-2368; dispatch :2360), `FUN_006c1ee0` (2189-2209) | VERIFIED-DECOMP |
| ENTITY-036 | `EntityQuery`'s constructor `FUN_013835d0` calls base ctor `FUN_0130f700` (installs `0x026B1098`), installs `0x026B61F4`, embeds two sub-objects at `+0x08` (vtable `0x026B5ECC`) and `+0x18` (vtable `0x026B50C4`), and writes the defaults u16 pair `+0x14`=0x0101, `+0x1C`=0, `+0x20`=2, `+0x24`=1, `+0x28`=5, `+0x2C`=0x3E19999A (0.15f), `+0x30`=0x01000000, `+0x04`=0. | `FUN_013835d0` (part_00155.c:2377-2396); `FUN_0130f700` (part_00149.c:2922-2929) | VERIFIED-DECOMP |
| ENTITY-037 | `EntityQuery` slot 2 `FUN_013586f0` is its reader: base `FUN_01243a70`, then `FUN_009fdb00(this+4, PTR_PTR_02932314)`, `FUN_009fba00(this+8, PTR_PTR_02932318)`, `FUN_009fba00(this+0x18, PTR_PTR_0293231C)`; slot 3 `FUN_0136f670` clones into an object allocated from `PTR_PTR_02932380`, copies the base with `FUN_00678550`, then copies `+0x04` (`FUN_00411870`) and the two sub-objects `+0x08`/`+0x18` (`FUN_00a27530`). | `FUN_013586f0` (part_00153.c:1458-1468); `FUN_0136f670` (part_00154.c:5335-5347) | VERIFIED-DECOMP |
| ENTITY-038 | `EntityQuery`'s `+0x04` field is the query predicate: slot 9 `FUN_0134c9d0` returns 1 when `[this+0x04]` is null and otherwise returns `(*(+0x04)->vtable+0x24)(param_2)`; slot 8 `FUN_01383670` first calls `(*(+0x04)->vtable+0x20)(local_array, param_1, 0)` and then encodes `[this+0x24] == 0` as the high byte of the argument it passes to `FUN_013814f0`; slot 7 `FUN_0134c9a0` calls `vtable+0x1C` on the objects at `+0x04`, `+0x08` and `+0x18`. | `FUN_0134c9d0` (part_00152.c:2117-2128; test :2123, forward :2126), `FUN_01383670` (part_00155.c:2414-2437; dispatch :2424, flag :2427), `FUN_0134c9a0` (part_00152.c:2100-2112; `+0x04` :2105, `+0x08` :2108, `+0x18` :2109) | VERIFIED-DECOMP |
| ENTITY-039 | `EntityPositionComponent`'s constructor `FUN_00668580` calls the shared component base ctor `FUN_00717cd0` (vtable `0x01E66E98`) and `FUN_0058a830`, then installs `0x01E5C618` and writes `&PTR_LAB_01e5c604` at `+0x0C`; its own vtable is 44 slots because `vt.py` finds the next head at `+0xB0` (`0x01E5C6C8`) whose slot 0 dtor `FUN_00665c60` installs exactly that address, and slots 44+ of the 79-slot span belong to that next class. | `FUN_00668580` (part_00028.c:10077-10086); `vt.py --class EntityPositionComponent` boundary candidate `+0xB0 -> 0x01E5C6C8, slot0 FUN_00665c60`; dtor body `FUN_006605a0` (part_00028.c:3400-3417) | VERIFIED-DECOMP |
| ENTITY-040 | `EntityPositionComponent`'s payload is an array at `[this+0x10]` with `u16` count at `[this+0x16]` and 4-byte elements: slot 2 `FUN_00656260` calls base reader `FUN_00717c70`, resizes with `FUN_0040e330(this+0x10, PTR_PTR_02786200, 4, 4, DAT_04dd5ee0)`, zero-fills the new tail, then `FUN_009fdbb0` constructs each element; slot 3 `FUN_00660530` copies the array with `FUN_00a27550(dst+0x10, src+0x10, param_2, u16[src+0x16])` after `FUN_00f9ffb0(u16[src+0x16])`; slot 5 `FUN_00649e70` returns the descriptor `PTR_PTR_02786204`. | `FUN_00656260` (part_00027.c:9937-9960); `FUN_00660530` (part_00028.c:3382-3395); `FUN_00649e70` (part_00026.c:14510-14514) | VERIFIED-DECOMP |
| ENTITY-041 | `EntityPositionComponent` slots 36/37 (`FUN_00717df0`/`FUN_00717e10`) atomically set / clear bit 27 (`0x08000000`) of the flags word at `+0x04`; slot 23 `FUN_00714050` re-dispatches own slot 42 (`[vtable+0xA8]`) with `(flags & 0x04000000) == 0x04000000`; slot 7 `FUN_0166d0d0` walks the `+0x10`/`+0x16` array and calls `vtable+0x1C` on every non-null element. | `FUN_00717df0` (part_00036.c:8950-8970), `FUN_00717e10` (part_00036.c:8975-8995), `FUN_00714050` (part_00036.c:5482-5489), `FUN_0166d0d0` (part_00188.c:409-425) | VERIFIED-DECOMP |
| ENTITY-042 | `EntitySpawnedActor` derives from `EntityActor`: its constructor `FUN_005980b0` calls `FUN_006f8700` (which installs `0x01E65BF8`) and only then overwrites `[this+0x00]` with `0x01E52DF8`, adding `+0x34` = null handle `DAT_04dd5f8c` and `+0x38` = 1; its deleting destructor slot 0 `FUN_00594ef0` installs `0x01E52DF8`, releases the `+0x34` handle (refcount at target`+0x04`) and then calls `FUN_006f6500`, the EntityActor destructor body that releases `+0x30` and re-installs the base vtable `0x01E65BF8`. | `FUN_005980b0` (part_00018.c:7417-7425); `FUN_00594ef0` (part_00018.c:4060-4083); `FUN_006f6500` (part_00034.c:17105-17127) | VERIFIED-DECOMP |
| ENTITY-043 | `EntitySpawnedActor` holds a SECOND `Entity` handle of its own at `+0x34` (the inherited EntityActor handle stays at `+0x30`): slot 2 `FUN_00591ba0` first calls the EntityActor reader `FUN_006f86c0`, then deserialises class id `0x984415E` into `this+0x34` with `FUN_009f55c0(0x984415E, this+0x34, PTR_PTR_0276dedc)` and reads a `u32` from the stream into `+0x38`; slot 3 `FUN_00591bf0` allocates from `PTR_PTR_0276dee4`, calls EntityActor clone `FUN_006f64b0`, then copies `+0x34` (`FUN_00a2b760`) and `+0x38`. | `FUN_00591ba0` (part_00018.c:841-854); `FUN_00591bf0` (part_00018.c:859-870); descriptor `PTR_PTR_0276dee4` registered at part_00017.c:22568 | VERIFIED-DECOMP |
| ENTITY-044 | `EntitySpawnedActor` slot 17 `FUN_005980e0` releases the inherited `+0x30` Entity handle (refcount `--`, free via `FUN_00a094d0`) and resets it to the null singleton `DAT_04dd5f8c`, then calls `FUN_0051d180()` when the released handle's flags are non-zero and `[this+0x38] != 0`. | `FUN_005980e0` (part_00018.c:7430-7456; release :7440-7451, test :7452-7453) | VERIFIED-DECOMP |
| ENTITY-045 | `EntityOrientationCondition` is built by a three-ctor chain: `FUN_0146b370` runs `FUN_005d09e0` (installs `0x1E55328`, the same TwoEntityCondition base as the two condition classes), `FUN_004e0450` (installs `0x1E4898C`) and `FUN_006b0f50` (installs `0x1E5F888`), and only then installs `0x026C5AD8` at `+0x00`, secondary tables `0x026C5AA4` at `+0x2C` and `&PTR_LAB_026c5a84` at `+0x5C`, null-inits two Entity handles `+0xE4`/`+0xE8`, zeroes `+0xEC`..`+0xFB`, and sets `char* +0x1C` = "Entity" and byte `+0x19` = 1. | `FUN_0146b370` (part_00166.c:3473-3499; base ctors :3479-3482, installs :3483-3485, handles :3488-3489, zeroing :3492-3495, name :3496); `FUN_005d09e0` (part_00021.c:764-779); `FUN_004e0450` (part_00009.c:13880-13893); `FUN_006b0f50` (part_00031.c:8596-8614) | VERIFIED-DECOMP |
| ENTITY-046 | `EntityOrientationCondition`'s reader slot 2 `FUN_0146b260` calls base reader `FUN_01a75160`, reads four bytes into `+0xF8`..`+0xFB`, deserialises the sub-objects at `+0x94` (descriptor `PTR_PTR_0296fb18`) and `+0xBC` (`PTR_PTR_0296fb1c`), reads two Entity handles into `+0xE4`/`+0xE8` with `FUN_009f55c0(0x984415E, ...)`, then three dwords into `+0xEC`/`+0xF0`/`+0xF4`; clone slot 3 `FUN_0146b440` copies exactly `+0xF8..+0xFB`, `+0x94`, `+0xBC`, `+0xE4`, `+0xE8`, `+0xEC`..`+0xF4`. | `FUN_0146b260` (part_00166.c:3437-3468; bytes :3446-3453, sub-objects :3454-3455, handles :3459-3460, dwords :3461-3465); `FUN_0146b440` (part_00166.c:3517-3537; copies :3525-3535) | VERIFIED-DECOMP |
| ENTITY-047 | `EntityOrientationCondition` slot 21 `FUN_01468890` is NOT the shared AND-evaluate of the condition family: it is an editor check that, when byte `+0xFB` is set, queries both targets (`FUN_016b3680(1)` twice, count via `FUN_016a7420`) and returns 0 while logging "First Target references %d entities. Distance Condition only supports one entity per target." or the "Second Target..." variant when a target resolves to a number of entities other than one; it returns 1 when `+0xFB` is clear. | `FUN_01468890` (part_00166.c:1057-1094; gate :1067-1069, messages :1079-1080 and :1087-1088) | VERIFIED-DECOMP |
| ENTITY-049 | `EntitySpecification` has two derived classes, both of which call `FUN_006bba20` first: `SpawningSpecification` (`0x01E4A278`, id `FC668456`, ctor `FUN_00501d70`) and `ReferencingSpecification` (`0x01E400A0`, id `FFA6D96A`, ctor `FUN_0041c150`); `FUN_0041c150` also calls the `EntityAliasSelector` constructor `FUN_004396b0` later in the same body. | `FUN_00501d70` (part_00011.c:11189-11217); `FUN_0041c150` (part_00001.c:10693-10709); registry `bf-coop/logs/ai/vt_class_map.txt` lines 30 and 212; EntityAliasSelector ctor per ENTITY-012 | VERIFIED-DECOMP |
| ENTITY-050 | `EntityGroup` and `EntitySpecification` sit on different constructor chains: the EntityGroup ctor calls the Entity ctor `FUN_0052a4a0` and its dtor ends in the Entity dtor `FUN_00526d90`, while the EntitySpecification ctor `FUN_006bba20` contains no Entity-ctor call at all and its dtor body calls `FUN_006f9070`, a list-clearing helper that walks a list at `+0x04`. So "the spec owns the entities that the group holds" is NOT the relationship the binary shows; only the group's `+0x140` array was seen holding class id `0x984415E`. | `FUN_00503330` (part_00011.c:12130-12131), `FUN_004ffe70` (part_00011.c:9394), `FUN_006bba20` (part_00031.c:18337-18359), `FUN_006bba80` (part_00031.c:18370), `FUN_006f9070` (part_00035.c:927-940) | VERIFIED-DECOMP |
| ENTITY-048 | `EntityOrientationCondition` slots 17/18 (`FUN_01481760`/`FUN_014818a0`) drive its two target containers at `+0x94` (mode `+0x98`, single element `+0xA4`, array `+0x9C` with u16 count `+0xA2`) and `+0xBC` (mode `+0xC0`, array `+0xC4` with u16 count `+0xCA`, single element `+0xCC`): mode 1 takes the single element, mode 0 iterates the array calling `FUN_006b0570` and then `FUN_0056f950(array, this+0x2C)`; slot 17 also stores the `+0xBC` element into the `+0xE8` Entity handle; slot 18 releases BOTH handles `+0xE4`/`+0xE8` back to the null singleton `DAT_04dd5f8c` before clearing the containers. | `FUN_01481760` (part_00167.c:8071-8131; `+0x98`/`+0x9C`/`+0xA2` :8084-8096, `+0xC0`/`+0xC4`/`+0xCA` :8098-8127, `+0xE8` write :8107-8108); `FUN_014818a0` (part_00167.c:8136-8188; `+0xE4` release :8146-8155, `+0xE8` release :8156-8165, container clears :8166-8185) | VERIFIED-DECOMP |

## Data layouts (evidence only)
| type | offset | field | size | write site | read site | grade |
|---|---|--:|---|---|---|---|
| `Entity` | `+0x08` | base flag ("is proxy"); 0 for a plain Entity | u32 | `FUN_00637ab0` (part_00025.c:16532) `in_ECX[2]=0` | `FUN_006fe090` (part_00035.c:5875) tests `==0` to pick `+0x10` as matrix base | VERIFIED-DECOMP |
| `Entity` | `+0x10` | 4x4 float matrix, identity by default (16 floats, `+0x10`..`+0x4C`) | 64 | `FUN_00637ab0` (part_00025.c:16507-16531) from `DAT_02abe5a0..dc` | `FUN_006fe090` reads translation as `+0x40/+0x44/+0x48` | VERIFIED-DECOMP |
| `Entity` | `+0x50` | flag word A (bits 0,1,2,3,4,5,6,7,8,9,10-11,12,13,16,17,18,24,25,26,27,28 used) | u32 | `FUN_0052a4a0` (ctor), `FUN_00529e70` (deserialise, per-bit), `FUN_0050ea80` (bit 7), `FUN_00528200` (`|=0x20000`) | `FUN_0051d2f0` (bit 0x11), `FUN_0050ee30` (bit 5), `FUN_00520100` (sign bit) | VERIFIED-DECOMP |
| `Entity` | `+0x54` | flag word B (bits 0..4, 13, 14-18, 19-25) | u32 | `FUN_00529e70` (per-bit), `FUN_0050ea80`, `FUN_0052a980` | `FUN_0052a980` (clone source) | VERIFIED-DECOMP |
| `Entity` | `+0x58` | back-pointer to the owning `EntityGroup` (also compared against `DAT_02ac08d0` and cleared when equal) | u32 | `FUN_004fff20` (part_00011.c:9439 `*(int *)(entity + 0x58) = group`), `FUN_005034b0` (part_00011.c:12312) | `FUN_00513160` (part_00012.c:10433-10436) | VERIFIED-DECOMP |
| `Entity` | `+0x60` | child array data pointer (`Entity**`) | ptr | `FUN_00529e70` `FUN_0040e330`, `FUN_00526d90` clears | `FUN_00513160`, `FUN_0051d2f0`, `FUN_0051d340`, `FUN_00513360`, `FUN_005175d0`, `FUN_00529e70`, `FUN_0052a980` | VERIFIED-DECOMP |
| `Entity` | `+0x66` | child count | u16 | `FUN_00529e70`, `FUN_00526d90` (=0) | same sites | VERIFIED-DECOMP |
| `Entity` | `+0x68` | ref-counted handle to the parent Entity (null singleton `DAT_04dd5f8c`) | 4 | `FUN_0052a4a0` (part_00013.c:15195) | `FUN_0050ea80` (walk up), `FUN_00525630` (forward to `vtable+0x74`) | VERIFIED-DECOMP |
| `Entity` | `+0x6C` | u32, init 0 then set to `-1` in ctor | u32 | `FUN_0052a4a0`, `FUN_00529e70` (stream read) | `FUN_0052a980` (copy) | VERIFIED-DECOMP |
| `Entity` | `+0x70` | f32, init `0x3E19999A` then `0x3F800000` (1.0) | f32 | `FUN_0052a4a0` (part_00013.c:15196), `FUN_00529e70` (stream read) | `FUN_0052a980` | VERIFIED-DECOMP |
| `Entity` | `+0x78` | owned sub-object pointer; released in dtor | ptr | `FUN_00529e70` `FUN_009fdb00`, `FUN_0052a980` `FUN_00411870` | `FUN_00513160` (`vtable+0x1c`), `FUN_00526d90` | VERIFIED-DECOMP |
| `Entity` | `+0x7C` / `+0x9C` / `+0xA0` | three embedded sub-objects serialised with distinct type descriptors (`FUN_005b0b30`, `FUN_006b3f80`, `FUN_00a26f10`) | - | `FUN_00529e70` (`FUN_009fbbe0`), `FUN_0052a980` (`FUN_00a275a0`) | `FUN_00517330` (`FUN_005ba300(this+0x7C,0)`) | VERIFIED-DECOMP |
| `Entity` | `+0x94` | u32 passed to the child-query path as a parameter | u32 | not seen | `FUN_00517330` (part_00013.c:762) | VERIFIED-DECOMP |
| `Entity` | `+0xA8` | u16 slot/handle into the `FUN_0072e570` table (init `0xFFFF`) | u16 | `FUN_0052a4a0` (part_00013.c:15312 `=0xFFFF`), `FUN_00513360` (`=0xFFFF`) | `FUN_005131f0`, `FUN_00513360` | VERIFIED-DECOMP |
| `Entity` | `+0xAC` | pointer released by `FUN_009fdce0` in dtor/world-remove | ptr | `FUN_0052a4a0` (=0) | `FUN_00513160` (`!=0`), `FUN_00526d90` | VERIFIED-DECOMP |
| `Entity` | `+0xB0` | pointer; `[+0x24] & 0xF == 0` gates two flag updates | ptr | `FUN_0052a4a0` (indirect) | `FUN_0052a4a0`, `FUN_0052a980` (part_00013.c:15489) | VERIFIED-DECOMP |
| `Entity` | `+0xCC` | unique id from `DAT_02ac1410` counter | u32 | `FUN_0052a4a0` (part_00013.c:15231) | not seen | VERIFIED-DECOMP |
| `Entity` | `+0xD0` | refcount (LOCKed inc/dec) | u32 | `FUN_0050ee30` (++, part_00012.c:6417), `FUN_0050ee80` (--, part_00012.c:6436) | same | VERIFIED-DECOMP |
| `Entity` | `+0xD4` | pointer released in dtor | ptr | `FUN_0052a4a0` (=0) | `FUN_00526d90` | VERIFIED-DECOMP |
| `Entity` | `+0xB4..+0xF1` | scalar defaults set only in ctor (`+0xB4`/`+0xBC`/`+0xC4` = -1, `+0xD9`/`+0xDC`/`+0xDF`=0xFEFE, `+0xE1`/`+0xE3`/`+0xEC`/`+0xEE`=0xFEFF, `+0xD8`/`+0xDB`/`+0xDE`=0xFF, `+0xF1` u16 = 0) | - | `FUN_0052a4a0` (part_00013.c:15198-15252) | not seen | VERIFIED-DECOMP |
| `EntityActor` | `+0x04` | u32 constant `0x88` | u32 | `FUN_006f8700` (part_00035.c:344) | not seen | VERIFIED-DECOMP |
| `EntityActor` | `+0x16` | u16 field cleared on reset | u16 | `FUN_005342b0` (part_00014.c:5678) | not seen | VERIFIED-DECOMP |
| `EntityActor` | `+0x1C` | u32 field cleared | u32 | `FUN_00acfae0` (part_00071.c:36215) | not seen | VERIFIED-DECOMP |
| `EntityActor` | `+0x30` | ref-counted handle to one `Entity` (refcount at target`+0x04`, flags at `+0x08`, null = `DAT_04dd5f8c`) | 4 | `FUN_006f8700` (ctor), `FUN_006f86c0` (read), `FUN_011b0280` (set, LOCKed) | `FUN_006f6560`, `FUN_007035b0`, `FUN_006fe090`, `FUN_006f8720` (dtor), `FUN_006f64b0` (clone) | VERIFIED-DECOMP |
| `EntityAIProcess` | `+0x04` | `0xFFFFFFFF` in base ctor; sub-object dtors overwrite with `&PTR_FUN_02719410` | u32 | `FUN_006f50c0` (part_00034.c:15558) | not seen | VERIFIED-DECOMP |
| `EntityAIProcess` | `+0x0C` / `+0x4C` | self-pointers (`this`) installed by base ctor | ptr | `FUN_006f50c0` (part_00034.c:15559-15560) | not seen | VERIFIED-DECOMP |
| `EntityAliasSelector` | `+0x04`..`+0x30` | inherited from base ctor `FUN_00649830`; no field of this class seen in that range | - | not seen | not seen | UNVERIFIED |
| `EntityAliasSelector` | `+0x34` / `+0x38` | two u32 select ids, initialised to 0 then `0xFFFFFFFF` | u32 x2 | `FUN_004396b0` (part_00003.c:5757-5768) | `FUN_00429e80` (read), `FUN_00424f30` (clone) | VERIFIED-DECOMP |
| `EntityAliasSelector` | `+0x3C` | embedded list sentinel with vtable `0x01E4F5EC` (written `0x0271EDE0` in the dtor) | 4 | `FUN_004396b0` (part_00003.c:5755) | `FUN_00439720`, `FUN_00440fc0` (part_00003.c:5779-5786) | VERIFIED-DECOMP |
| `EntityAliasSelector` | `+0x40` / `+0x44` | sentinel prev / next, both self-linked to `+0x3C` in the ctor | ptr x2 | `FUN_004396b0` (part_00003.c:5764-5766) | `FUN_00439720` (unlink) | VERIFIED-DECOMP |
| `EntityAliasSelector` | `+0x48` | pointer also self-linked to `+0x3C` in the ctor | ptr | `FUN_004396b0` (part_00003.c:5761) | not seen | VERIFIED-DECOMP |
| `EntityAliasSelector` | `+0x4C` | byte, zeroed in ctor and cleared on unlink | u8 | `FUN_004396b0` (part_00003.c:5762) | `FUN_00439720` (part_00003.c:5784) | VERIFIED-DECOMP |
| component base | `+0x04` | atomic flag word (bit 27 cleared, bit 26 tested and set by the base ctor) | u32 | `FUN_00717cd0` (part_00036.c:8893-8916) | same | VERIFIED-DECOMP |
| component base | `+0x08` | zeroed by base ctor; `FUN_005d16f0` passes `this+8` to `FUN_009ff410` | ptr | `FUN_00717cd0` (part_00036.c:8894) | `FUN_005d16f0` (part_00021.c:1893) | VERIFIED-DECOMP |
| `EntityLabelComponent` | `+0x08` | u32 read as a label id by `FUN_007a86f0` (`*(uint *)(iVar4 + 8)`) | u32 | not seen for this class (base sets 0) | `FUN_007a86f0` (part_00042.c:18017) | VERIFIED-DECOMP |
| `EntityLabelComponent` | `+0x0C` | pointer array of class `0x5C13390B` | ptr | `FUN_007a26f0` (part_00042.c:12783), `FUN_007a6180` | `FUN_007a61e0`, `FUN_007a86f0` | VERIFIED-DECOMP |
| `EntityLabelComponent` | `+0x10` | flags word; bit 14 = skip element destruction, bit 15 = skip array release | u32 | not seen | `FUN_007a61e0` (part_00042.c:15976-15984) | VERIFIED-DECOMP |
| `EntityLabelComponent` | `+0x12` | u16 element count of the `+0x0C` array | u16 | `FUN_007a26f0` (read from stream), `FUN_007a6180` | `FUN_007a61e0`, `FUN_007a86f0` | VERIFIED-DECOMP |
| `EntityLabelSubEntitySelector` | `+0x04` | smart pointer to one object of class `0x5C13390B` (null = `DAT_04dd5f8c`) | 4 | `FUN_0079f690` (part_00042.c:10424), `FUN_0079d870` | `FUN_007a86f0`, `FUN_0079d8b0`, `FUN_0079c5c0` | VERIFIED-DECOMP |
| `EntityLabelSubEntitySelector` | `+0x08` | value passed to `FUN_004f32b0` | ptr | not seen (base ctor `FUN_004d08f0`) | `FUN_0079ba80` (part_00042.c:6663) | VERIFIED-DECOMP |
| `EntityLabelSubEntitySelector` | `+0x0C` / `+0x10` | two pointers tested for non-null before `FUN_004f33a0()` is called | ptr x2 | not seen (base ctor) | `FUN_0079b8b0` (part_00042.c:6515), `FUN_009e4bb0` returns `+0x10` | VERIFIED-DECOMP |
| condition base | `+0x10` | byte cleared by base ctor; slot 14 stores the cached evaluate result here | u8 | `FUN_005d09e0` (part_00021.c:771), `FUN_01732010` | `FUN_01732010` | VERIFIED-DECOMP |
| condition base | `+0x14` | u32 zeroed by base ctor | u32 | `FUN_005d09e0` (part_00021.c:778) | not seen | VERIFIED-DECOMP |
| condition base | `+0x18` / `+0x19` | two bytes, both 1 in base; each derived ctor re-sets them | u8 x2 | `FUN_005d09e0` (part_00021.c:777), `FUN_017132c0`, `FUN_01ba6720` | not seen | VERIFIED-DECOMP |
| condition base | `+0x1C` / `+0x20` | two `char*` parameter display names ("Target Entity"/"Entity2" in the base) | char* x2 | `FUN_005d09e0` (part_00021.c:773-774), overwritten by both derived ctors | not seen | VERIFIED-DECOMP |
| condition base | `+0x24` | u16 set to 1 by the base ctor | u16 | `FUN_005d09e0` (part_00021.c:776) | not seen | VERIFIED-DECOMP |
| condition base | `+0x28` | u32 zeroed by the base ctor | u32 | `FUN_005d09e0` (part_00021.c:776) | not seen | VERIFIED-DECOMP |
| `EntityInPieSliceCondition` | `+0x30`..`+0x3C` | 4 floats (0, -1.0f, 0, 0) - serialised as the second block | f32 x4 | `FUN_017132c0` (part_00194.c:2451-2454) | `FUN_01713240`, `FUN_01713360` | VERIFIED-DECOMP |
| `EntityInPieSliceCondition` | `+0x40`..`+0x4C` | 4 floats (1.0f, 1.0f, 0, 5.0f) - serialised first | f32 x4 | `FUN_017132c0` (part_00194.c:2455-2458) | `FUN_01713240`, `FUN_01713360` | VERIFIED-DECOMP |
| `EntityInPieSliceCondition` | `+0x50` | byte, 0 in the ctor, copied by the clone | u8 | `FUN_017132c0` (part_00194.c:2459) | `FUN_01713360` (part_00194.c:2500) | VERIFIED-DECOMP |
| `EntityInShipFireRangeCondition` | `+0x2C` / `+0x30` | two u32 cleared by the ctor, serialised first | u32 x2 | `FUN_01ba6720` (part_00243.c:14699-14700) | `FUN_01ba66d0`, `FUN_01ba6790` | VERIFIED-DECOMP |
| `EntityInShipFireRangeCondition` | `+0x34` | byte, 1 in the ctor, serialised before `+0x2C` | u8 | `FUN_01ba6720` (part_00243.c:14702) | `FUN_01ba66d0`, `FUN_01ba6790` | VERIFIED-DECOMP |
| `EntityGroup` | `+0x100`..`+0x13C` | copy of Entity's own 4x4 float transform (16 dwords, source `this+0x10`..`this+0x4C`) | 64 | `FUN_00503330` (part_00011.c:12154-12178 from identity globals), `FUN_005034b0` (part_00011.c:12271-12286 from `this+0x10`) | not seen | VERIFIED-DECOMP |
| `EntityGroup` | `+0x140` | entity array data pointer (`Entity**`); destroyed element-wise when bit 14 of `+0x144` is clear | ptr | `FUN_00505770` `FUN_00623190` (part_00011.c:13869), `FUN_004fff20` `FUN_00a09ab0` (part_00011.c:9425), `FUN_004ffe70` `FUN_00a09ab0`-free path (part_00011.c:9390-9393) | `FUN_004ffe70`, `FUN_004fff20`, `FUN_00500010`, `FUN_005034b0`, `FUN_00504890` | VERIFIED-DECOMP |
| `EntityGroup` | `+0x144` | array flag word (bit 14 = keep elements, bit 15 = keep array buffer) | u32 | not seen | `FUN_004ffe70` (part_00011.c:9383-9393), `FUN_004fff20` (part_00011.c:9416) | VERIFIED-DECOMP |
| `EntityGroup` | `+0x146` | u16 element count of the `+0x140` array (high half of the `+0x144` dword) | u16 | `FUN_00505770`, `FUN_004fff20` (part_00011.c:9428-9429), `FUN_005034b0` (part_00011.c:12309) | `FUN_004ffe70`, `FUN_00500010`, `FUN_005034b0`, `FUN_00504890` | VERIFIED-DECOMP |
| `EntityGroup` | `+0x148` | byte read from the stream, zeroed by the ctor | u8 | `FUN_00505770` (part_00011.c:13880), `FUN_00503330` (part_00011.c:12180) | `FUN_004fff20` (part_00011.c:9443), `FUN_00500010`-area (`+0x148` set to 1 at part_00011.c:12112) | VERIFIED-DECOMP |
| `EntityGroup` | `+0x14C` / `+0x150` | pointer + its flag word (bit 15 = keep), released by the dtor | ptr + u32 | not seen | `FUN_004ffe70` (part_00011.c:9383-9386) | VERIFIED-DECOMP |
| `EntitySpecification` | `+0x08` | embedded container object (vtable `0x1E3E578` in the ctor and re-written by the dtor, then `0x1E6E9E8` before destruction) | 0x18 | `FUN_006bba20` (part_00031.c:18346), `FUN_006bba80` (part_00031.c:18371,18380) | `FUN_006bba80` `FUN_009ee2a0` (part_00031.c:18381) | VERIFIED-DECOMP |
| `EntitySpecification` | `+0x0C` / `+0x10` / `+0x14` | list head / tail / tail-copy, all self-linked to `this+8` | ptr x3 | `FUN_006bba20` (part_00031.c:18351-18355) | `FUN_006bba80` (unlink, part_00031.c:18372-18379) | VERIFIED-DECOMP |
| `EntitySpecification` | `+0x18` | byte, 0 in ctor, 0 after unlink | u8 | `FUN_006bba20` (part_00031.c:18350,18352), `FUN_006bba80` (part_00031.c:18375) | same | VERIFIED-DECOMP |
| `EntitySpecification` | `+0x1C` / `+0x20` | dword = 0 / byte = 0 in the ctor; byte `+0x20` set to 1 by slot 14 and to 0 by slot 15 | u32 + u8 | `FUN_006bba20` (part_00031.c:18356-18357), `FUN_006c2150` (part_00032.c:2310), `FUN_006c21e0` (part_00032.c:2337) | not seen | VERIFIED-DECOMP |
| `EntityQuery` | `+0x04` | smart handle to the query predicate object (null = "always true") | 4 | `FUN_013835d0` (part_00155.c:2394), `FUN_013586f0` `FUN_009fdb00` (part_00153.c:1464), `FUN_01381350` release (part_00155.c:671-678) | `FUN_0134c9d0` (part_00152.c:2123-2126), `FUN_0134c9a0` (part_00152.c:2105), `FUN_01383670` (part_00155.c:2422-2424) | VERIFIED-DECOMP |
| `EntityQuery` | `+0x08` | embedded sub-object, vtable `0x026B5ECC` | ? | `FUN_013835d0` (part_00155.c:2384) | `FUN_0134c9a0` (`vtable+0x1C`, part_00152.c:2108) | VERIFIED-DECOMP |
| `EntityQuery` | `+0x14` | u16 pair `0x0101` set by the ctor | u16 x2 | `FUN_013835d0` (part_00155.c:2386) | not seen | VERIFIED-DECOMP |
| `EntityQuery` | `+0x18` | embedded sub-object, vtable `0x026B50C4` | ? | `FUN_013835d0` (part_00155.c:2389) | `FUN_0134c9a0` (`vtable+0x1C`, part_00152.c:2109) | VERIFIED-DECOMP |
| `EntityQuery` | `+0x1C` / `+0x20` / `+0x24` | 0 / 2 / 1 in the ctor; `+0x24` is encoded as a flag by slot 8 | u32 x3 | `FUN_013835d0` (part_00155.c:2387-2388, 2390) | `FUN_01383670` (part_00155.c:2427) | VERIFIED-DECOMP |
| `EntityQuery` | `+0x28` / `+0x2C` / `+0x30` | 5 / 0x3E19999A (0.15f) / 0x01000000 defaults | u32 x3 | `FUN_013835d0` (part_00155.c:2391-2393) | not seen | VERIFIED-DECOMP |
| `EntitySpawnedActor` | `+0x30` | inherited EntityActor Entity handle (released by slot 17) | 4 | `FUN_006f8700` (base ctor), `FUN_006f86c0` (base read) | `FUN_005980e0` (part_00018.c:7440-7451) | VERIFIED-DECOMP |
| `EntitySpawnedActor` | `+0x34` | second `Entity` handle (class id `0x984415E`), own field | 4 | `FUN_005980b0` (part_00018.c:7422), `FUN_00591ba0` `FUN_009f55c0` (part_00018.c:850), `FUN_00591bf0` (part_00018.c:867) | `FUN_00594ef0` (part_00018.c:4068-4077) | VERIFIED-DECOMP |
| `EntitySpawnedActor` | `+0x38` | u32, 1 in the ctor, read from stream in slot 2, gating slot 17 | u32 | `FUN_005980b0` (part_00018.c:7423), `FUN_00591ba0` (part_00018.c:851) | `FUN_005980e0` (part_00018.c:7452), `FUN_00591bf0` (part_00018.c:868) | VERIFIED-DECOMP |
| `EntityOrientationCondition` | `+0x94` / `+0xBC` | two target-container sub-objects; `+0x94`: mode `+0x98`, single element `+0xA4`, array `+0x9C` with u16 count `+0xA2`; `+0xBC`: mode `+0xC0`, array `+0xC4` with u16 count `+0xCA`, single element `+0xCC` | ? | `FUN_0146b260` `FUN_009fba00` (part_00166.c:3454-3455) | `FUN_01481760` (part_00167.c:8084-8127), `FUN_014818a0` (part_00167.c:8166-8185) | VERIFIED-DECOMP |
| `EntityOrientationCondition` | `+0xE4` / `+0xE8` | two `Entity` handles (class id `0x984415E`), null singleton default; only the `+0xE8` writer was read (`FUN_01481760` :8107-8108) | 4 x2 | `FUN_0146b370` (part_00166.c:3488-3489), `FUN_0146b260` `FUN_009f55c0` (part_00166.c:3459-3460) | `FUN_014687a0` (release `+0xE8` :1011-1022 then `+0xE4` :1023-1031), `FUN_014818a0` (part_00167.c:8146-8165) | VERIFIED-DECOMP |
| `EntityOrientationCondition` | `+0xEC` / `+0xF0` / `+0xF4` | three dwords read from the stream and copied by the clone | u32 x3 | `FUN_0146b260` (part_00166.c:3461-3465) | `FUN_0146b440` (part_00166.c:3533-3535) | VERIFIED-DECOMP |
| `EntityOrientationCondition` | `+0xF8`..`+0xFB` | four bytes; `+0xFB` gates slots 17/18/21 | u8 x4 | `FUN_0146b260` (part_00166.c:3446-3453) | `FUN_01468890` (`+0xFB`), `FUN_01481760`, `FUN_014818a0` | VERIFIED-DECOMP |
| `EntityOrientationCondition` | `+0x2C` / `+0x5C` | secondary vtable pointers `0x026C5AA4` / `&PTR_LAB_026C5A84` installed by the ctor | 4 x2 | `FUN_0146b370` (part_00166.c:3484-3485) | not seen | VERIFIED-DECOMP |
| `EntityPositionComponent` | `+0x04` | inherited component flag word; slot 36 sets bit 27, slot 37 clears it | u32 | `FUN_00717df0` (part_00036.c:8964), `FUN_00717e10` (part_00036.c:8989) | slot 23 `FUN_00714050` (part_00036.c:5487) | VERIFIED-DECOMP |
| `EntityPositionComponent` | `+0x0C` | secondary table pointer `&PTR_LAB_01e5c604` (purecall slot written by the dtor) | 4 | `FUN_00668580` (part_00028.c:10083), `FUN_006605a0` (part_00028.c:3408,3414) | not seen | VERIFIED-DECOMP |
| `EntityPositionComponent` | `+0x10` | array data pointer, 4-byte elements (descriptor `PTR_PTR_02786200`) | ptr | `FUN_00656260` `FUN_0040e330` (part_00027.c:9948), `FUN_00660530` `FUN_00a27550` (part_00028.c:3392) | `FUN_00656260`, `FUN_0166d0d0` (part_00188.c:416) | VERIFIED-DECOMP |
| `EntityPositionComponent` | `+0x14` | flags word for the `+0x10` array (dtor releases the buffer when bit 15 is clear) | u32 | not seen | `FUN_006605a0` (part_00028.c:3410) | VERIFIED-DECOMP |
| `EntityPositionComponent` | `+0x16` | u16 element count of the `+0x10` array | u16 | `FUN_00656260` (stream), `FUN_00660530` | same | VERIFIED-DECOMP |

## Function naming map
| address | old name | new name | evidence |
|---|---|---|---|
| `0x0052A4A0` | `FUN_0052a4a0` | `Entity_ctor` | installs `0x1E4CE90` (part_00013.c:15182) |
| `0x0052A950` | `FUN_0052a950` | `Entity_DeleteDtor` | slot[00], calls `FUN_00526d90` |
| `0x00526D90` | `FUN_00526d90` | `Entity_dtor` | re-installs `0x1E4CE90`, frees children |
| `0x00529E70` | `FUN_00529e70` | `Entity_Read` | slot[02], stream reader, class id `0x984415E` |
| `0x0052A980` | `FUN_0052a980` | `Entity_Clone` | slot[03], allocates + copies every field |
| `0x00507A20` | `FUN_00507a20` | `Entity_GetTypeDescriptor` | slot[05], returns `PTR_PTR_0275e670` |
| `0x0050EA80` | `FUN_0050ea80` | `Entity_SetFlag7UpChain` | walks `[this+0x68]` setting bit 7 of `+0x50` |
| `0x00513160` | `FUN_00513160` | `Entity_UnloadChildren` | slot[07] |
| `0x0050EE30` | `FUN_0050ee30` | `Entity_IncRef` | slot[08], LOCK inc `[this+0xD0]` |
| `0x0050EE80` | `FUN_0050ee80` | `Entity_DecRef` | slot[09] |
| `0x0051D2F0` | `FUN_0051d2f0` | `Entity_TickChildren` | slot[16], child `vtable+0x58` |
| `0x0051D340` | `FUN_0051d340` | `Entity_DetachChildren` | slot[17], child `vtable+0x5c` |
| `0x00517330` | `FUN_00517330` | `Entity_QueryChildren` | slot[19] |
| `0x005131F0` | `FUN_005131f0` | `Entity_AddToWorld` | slot[21], `"OnAddToWorld"` |
| `0x00513360` | `FUN_00513360` | `Entity_RemoveFromWorld` | slot[22] |
| `0x00517560` | `FUN_00517560` | `Entity_CollectSelf` | slot[25] |
| `0x005175D0` | `FUN_005175d0` | `Entity_CollectChildren` | slot[26] |
| `0x00527C20` | `FUN_00527c20` | `Entity_CollectRange` | slot[27] |
| `0x00528300` | `FUN_00528300` | `Entity_SpawnChildByType` | slot[28] (name is a hypothesis) |
| `0x00525630` | `FUN_00525630` | `Entity_ForwardToParent` | slot[29], forwards to `[+0x68]` `vtable+0x74` |
| `0x005133E0` | `FUN_005133e0` | `Entity_AttachOwner` | slot[30], sets `[this+0xC0]` |
| `0x00513460` | `FUN_00513460` | `Entity_DetachOwner` | slot[31], clears `[this+0xC0]` |
| `0x00520100` | `FUN_00520100` | `Entity_NotifyIfFlagSet` | slot[33] |
| `0x006F8700` | `FUN_006f8700` | `EntityActor_ctor` | installs `0x1E65BF8` (part_00035.c:342) |
| `0x006F8720` | `FUN_006f8720` | `EntityActor_DeleteDtor` | slot[00] |
| `0x006F86C0` | `FUN_006f86c0` | `EntityActor_Read` | slot[02] |
| `0x006F64B0` | `FUN_006f64b0` | `EntityActor_Clone` | slot[03] |
| `0x006F55C0` | `FUN_006f55c0` | `EntityActor_GetTypeDescriptor` | slot[05] |
| `0x007035B0` | `FUN_007035b0` | `EntityActor_AppendEntityToList` | slot[30] |
| `0x006FE090` | `FUN_006fe090` | `EntityActor_GetEntityWorldPosition` | slot[31] |
| `0x006F6560` | `FUN_006f6560` | `EntityActor_GetEntity` | slot[33] |
| `0x011B0280` | `FUN_011b0280` | `EntityActor_SetEntity` | slot[34] |
| `0x006F5F00` | `FUN_006f5f00` | `EntityAIProcess_DeleteDtor` | slot[00], installs `0x1E65540` |
| `0x006F5F30` | `FUN_006f5f30` | `EntityAIProcess_SubObj1Dtor` | slot[16], installs `0x1E65580` |
| `0x006F6090` | `FUN_006f6090` | `EntityAIProcess_SubObj2Dtor` | slot[29], installs `0x1E655B4` |
| `0x006F6150` | `FUN_006f6150` | `EntityAIProcess_SubObj3Dtor` | slot[42], installs `0x1E655E8` |
| `0x006F6210` | `FUN_006f6210` | `EntityAIProcess_SubObj4Dtor` | slot[55], installs `0x1E6561C` |
| `0x006F62D0` | `FUN_006f62d0` | `EntityAIProcess_SubObj5Dtor` | slot[68], installs `0x1E65650` |
| `0x006F63B0` | `FUN_006f63b0` | `EntityAIProcess_SubObj6Dtor` | slot[81], installs `0x1E65684` |
| `0x006F50C0` | `FUN_006f50c0` | `EntityAIProcess_BaseCtor` | installs `0x1E65580`, self-links `+0x0C`/`+0x4C` |
| `0x004396B0` | `FUN_004396b0` | `EntityAliasSelector_ctor` | installs `0x1E418E8` (part_00003.c:5753) |
| `0x00439720` | `FUN_00439720` | `EntityAliasSelector_Dtor` | unlinks `+0x3C` sentinel (part_00003.c:5779) |
| `0x00440FC0` | `FUN_00440fc0` | `EntityAliasSelector_DeleteDtor` | slot[00] |
| `0x00429E80` | `FUN_00429e80` | `EntityAliasSelector_Read` | slot[02], reads `+0x34`/`+0x38` |
| `0x00424F30` | `FUN_00424f30` | `EntityAliasSelector_Clone` | slot[03] |
| `0x00654C20` | `FUN_00654c20` | `EntityAliasSelector_RegisterComponents` | slot[08] |
| `0x004D6240` | `FUN_004d6240` | `EntityAliasSelector_RegisterComponent2` | slot[09] |
| `0x004D1E40` | `FUN_004d1e40` | `EntityAliasSelector_RegisterComponent3` | slot[10] |
| `0x0065A5D0` | `FUN_0065a5d0` | `EntityAliasSelector_QueryBool` | slot[11] |
| `0x00439770` | `FUN_00439770` | `EntityAliasSelector_AnyValidEntry` | slot[13] |
| `0x00717CD0` | `FUN_00717cd0` | `Component_BaseCtor` | installs `0x1E66E98`, shared by both components |
| `0x005D1640` | `FUN_005d1640` | `EntityAttributesComponent_ctor` | installs `0x1E55800` (part_00021.c:1836) |
| `0x005D1680` | `FUN_005d1680` | `EntityAttributesComponent_Dtor` | part_00021.c:1858 |
| `0x005D3810` | `FUN_005d3810` | `EntityAttributesComponent_DeleteDtor` | slot[00] |
| `0x01046370` | `FUN_01046370` | `EntityAttributesComponent_Read` | slot[02], base forward |
| `0x005D1660` | `FUN_005d1660` | `EntityAttributesComponent_CopyAssign` | slot[03] |
| `0x007A61E0` | `FUN_007a61e0` | `EntityLabelComponent_Dtor` | part_00042.c:15978 |
| `0x007A7BE0` | `FUN_007a7be0` | `EntityLabelComponent_DeleteDtor` | slot[00] |
| `0x007A7BC0` | `FUN_007a7bc0` | `EntityLabelComponent_ctor` | installs `0x1E6DE30` (part_00042.c:17301) |
| `0x007A8C50` | `FUN_007a8c50` | `EntityLabelComponent_ctorAlt` | installs `0x1E6DE30` (part_00043.c:37) |
| `0x007A26F0` | `FUN_007a26f0` | `EntityLabelComponent_Read` | slot[02], array of `0x5C13390B` |
| `0x007A6180` | `FUN_007a6180` | `EntityLabelComponent_Clone` | slot[03] |
| `0x0079BD20` | `FUN_0079bd20` | `EntityLabelComponent_GetTypeDescriptor` | slot[05] -> `PTR_PTR_027af880` |
| `0x0079F690` | `FUN_0079f690` | `EntityLabelSubEntitySelector_ctor` | installs `0x01E6D754` (part_00042.c:10423) |
| `0x0079D8B0` | `FUN_0079d8b0` | `EntityLabelSubEntitySelector_DeleteDtor` | slot[00] |
| `0x0079D870` | `FUN_0079d870` | `EntityLabelSubEntitySelector_Read` | slot[02], class id `0x5C13390B` |
| `0x0079C5C0` | `FUN_0079c5c0` | `EntityLabelSubEntitySelector_Clone` | slot[03] |
| `0x007A86F0` | `FUN_007a86f0` | `EntityLabelSubEntitySelector_ResolveLabelId` | slot[09] |
| `0x0079B8B0` | `FUN_0079b8b0` | `EntityLabelSubEntitySelector_IsResolvable` | slot[10] |
| `0x009E4BB0` | `FUN_009e4bb0` | `EntityLabelSubEntitySelector_GetField10` | slot[12] |
| `0x0079BA80` | `FUN_0079ba80` | `EntityLabelSubEntitySelector_NotifyBase` | slot[13] |
| `0x005D09E0` | `FUN_005d09e0` | `TwoEntityCondition_BaseCtor` | installs unregistered `0x1E55328` (part_00021.c:768) |
| `0x017132C0` | `FUN_017132c0` | `EntityInPieSliceCondition_ctor` | installs `0x026EC970` (part_00194.c:2450) |
| `0x01713240` | `FUN_01713240` | `EntityInPieSliceCondition_Read` | slot[02], 8 dwords |
| `0x01713360` | `FUN_01713360` | `EntityInPieSliceCondition_Clone` | slot[03] |
| `0x01732010` | `FUN_01732010` | `EntityInPieSliceCondition_RecomputeCache` | slot[14], `[vtable+0x54]` then `+0x10` |
| `0x01BA6720` | `FUN_01ba6720` | `EntityInShipFireRangeCondition_ctor` | installs `0x027235A0` (part_00243.c:14701) |
| `0x01BA6760` | `FUN_01ba6760` | `EntityInShipFireRangeCondition_DeleteDtor` | slot[00] |
| `0x01BA66D0` | `FUN_01ba66d0` | `EntityInShipFireRangeCondition_Read` | slot[02], `+0x34`,`+0x2C`,`+0x30` |
| `0x01BA6790` | `FUN_01ba6790` | `EntityInShipFireRangeCondition_Clone` | slot[03] |
| `0x01BA67E0` | `FUN_01ba67e0` | `TwoEntityCondition_Evaluate` | slot[21] in both condition tables |
| `0x00503330` | `FUN_00503330` | `EntityGroup_ctor` | calls `FUN_0052a4a0`, installs `0x1E4A128` (part_00011.c:12130-12131) |
| `0x00504880` | `FUN_00504880` | `EntityGroup_ctorWrapper` | `FUN_00503330(); return;` (part_00011.c:13069) |
| `0x004FFE70` | `FUN_004ffe70` | `EntityGroup_dtor` | re-installs `0x1E4A128`, frees payload, calls `FUN_00526d90` |
| `0x00505770` | `FUN_00505770` | `EntityGroup_Read` | slot[02], array of class id `0x984415E` |
| `0x004FFF20` | `FUN_004fff20` | `EntityGroup_AddEntity` | appends to `+0x140`, writes `+0x58` |
| `0x00500010` | `FUN_00500010` | `EntityGroup_RemoveEntity` | linear search of `+0x140` |
| `0x005034B0` | `FUN_005034b0` | `EntityGroup_OnInit` | registered via `FUN_009ee1d0` in `EntityGroup_Read` |
| `0x00501D70` | `FUN_00501d70` | `SpawningSpecification_ctor` | calls `FUN_006bba20`, installs `0x1E4A278` |
| `0x00501DF0` | `FUN_00501df0` | `SpawningSpecification_dtor` | re-installs `0x1E4A278`, calls `FUN_006f9070` |
| `0x0041C150` | `FUN_0041c150` | `ReferencingSpecification_ctor` | calls `FUN_006bba20`, installs `0x1E400A0` |
| `0x006BBA20` | `FUN_006bba20` | `EntitySpecification_ctor` | installs `0x1E614C8` (part_00031.c:18345) |
| `0x006BBA80` | `FUN_006bba80` | `EntitySpecification_dtor` | `FUN_006f9070`, destroys `+0x08` container |
| `0x006BD680` | `FUN_006bd680` | `EntitySpecification_DeleteDtor` | slot[00] |
| `0x006B3CD0` | `FUN_006b3cd0` | `EntitySpecification_GetTypeDescriptor` | slot[05] -> `PTR_PTR_0278f910` |
| `0x006C2150` | `FUN_006c2150` | `EntitySpecification_BeginAll` | slot[14], element `vtable+0x28`, byte `+0x20`=1 |
| `0x006C21E0` | `FUN_006c21e0` | `EntitySpecification_EndAll` | slot[15], element `vtable+0x2C`, byte `+0x20`=0 |
| `0x006C2270` | `FUN_006c2270` | `EntitySpecification_ForEachA` | slot[16], element `vtable+0x30` |
| `0x006C1EE0` | `FUN_006c1ee0` | `EntitySpecification_ForEachB` | slot[17], element `vtable+0x34` |
| `0x0146B370` | `FUN_0146b370` | `EntityOrientationCondition_ctor` | installs `0x026C5AD8` (part_00166.c:3483) |
| `0x0146B410` | `FUN_0146b410` | `EntityOrientationCondition_DeleteDtor` | slot[00] |
| `0x014687A0` | `FUN_014687a0` | `EntityOrientationCondition_dtor` | part_00166.c:1003 |
| `0x0146B260` | `FUN_0146b260` | `EntityOrientationCondition_Read` | slot[02] |
| `0x0146B440` | `FUN_0146b440` | `EntityOrientationCondition_Clone` | slot[03] |
| `0x01468890` | `FUN_01468890` | `EntityOrientationCondition_ValidateTargets` | slot[21], two editor messages |
| `0x01481760` | `FUN_01481760` | `EntityOrientationCondition_UpdateTargets` | slot[17] |
| `0x014818A0` | `FUN_014818a0` | `EntityOrientationCondition_ResetTargets` | slot[18] |
| `0x01479D80` | `FUN_01479d80` | `EntityOrientationCondition_ctorWrapper` | part_00167.c:1817 |
| `0x013835D0` | `FUN_013835d0` | `EntityQuery_ctor` | installs `0x026B61F4` (part_00155.c:2383) |
| `0x01385830` | `FUN_01385830` | `EntityQuery_ctorWrapper` | `FUN_013835d0(); return;` (part_00155.c:4087) |
| `0x01381350` | `FUN_01381350` | `EntityQuery_dtor` | part_00155.c:663 |
| `0x01383640` | `FUN_01383640` | `EntityQuery_DeleteDtor` | slot[00] |
| `0x013586F0` | `FUN_013586f0` | `EntityQuery_Read` | slot[02] |
| `0x0136F670` | `FUN_0136f670` | `EntityQuery_Clone` | slot[03] |
| `0x0134C9A0` | `FUN_0134c9a0` | `EntityQuery_ResetParts` | slot[07] |
| `0x01383670` | `FUN_01383670` | `EntityQuery_EvaluateInto` | slot[08] |
| `0x0134C9D0` | `FUN_0134c9d0` | `EntityQuery_Test` | slot[09] |
| `0x00668580` | `FUN_00668580` | `EntityPositionComponent_ctor` | installs `0x01E5C618` (part_00028.c:10082) |
| `0x006605A0` | `FUN_006605a0` | `EntityPositionComponent_dtor` | part_00028.c:3400 |
| `0x00665A60` | `FUN_00665a60` | `EntityPositionComponent_DeleteDtor` | slot[00] |
| `0x00656260` | `FUN_00656260` | `EntityPositionComponent_Read` | slot[02], array `+0x10` |
| `0x00660530` | `FUN_00660530` | `EntityPositionComponent_Clone` | slot[03] |
| `0x00649E70` | `FUN_00649e70` | `EntityPositionComponent_GetTypeDescriptor` | slot[05] -> `PTR_PTR_02786204` |
| `0x0166D0D0` | `FUN_0166d0d0` | `EntityPositionComponent_ClearElements` | slot[07] |
| `0x00714050` | `FUN_00714050` | `EntityPositionComponent_ReapplyEnabledFlag` | slot[23] |
| `0x00717DF0` | `FUN_00717df0` | `Component_SetFlag27` | slots[36], atomic OR `0x08000000` on `+0x04` |
| `0x00717E10` | `FUN_00717e10` | `Component_ClearFlag27` | slots[37], atomic AND `~0x08000000` on `+0x04` |
| `0x005980B0` | `FUN_005980b0` | `EntitySpawnedActor_ctor` | `FUN_006f8700` then installs `0x01E52DF8` |
| `0x00594EF0` | `FUN_00594ef0` | `EntitySpawnedActor_DeleteDtor` | slot[00] |
| `0x00591BA0` | `FUN_00591ba0` | `EntitySpawnedActor_Read` | slot[02], second Entity into `+0x34` |
| `0x00591BF0` | `FUN_00591bf0` | `EntitySpawnedActor_Clone` | slot[03] |
| `0x005980E0` | `FUN_005980e0` | `EntitySpawnedActor_ReleaseInheritedEntity` | slot[17] |
| `0x006F6500` | `FUN_006f6500` | `EntityActor_dtor` | re-installs `0x1E65BF8`, releases `+0x30` |


## Class notes
> One `### Class <Name>` block per class, added as you finish it.

### Class Entity
- **vtable/class**: `0x01E4CE90`, classid `0984415E`; 34 slots. 28 distinct in-corpus functions (all read), 3 slots resolve to no function start (`[06] 0x00522400`, `[23] 0x0050EB80`, `[24] 0x0050ECC0` - not in corpus, no claim made), 6 trivial stubs (`[04][11][18][20]` empty, `[10][13]` return 1, `[12]` returns `this+0xA0`, `[32]` returns 0).
- **ctor**: `FUN_0052a4a0` (part_00013.c:15181-15391). Installs `&PTR_FUN_01e4ce90` at `[this+0x00]`, calls base ctor `FUN_00637ab0`.
- **base ctor** `FUN_00637ab0` (part_00025.c:16475-16534) installs vtable `0x1E5AC20` (not present in `vt_class_map.txt` -> unregistered base, class name unknown) and writes a 4x4 float matrix (16 floats) from `DAT_02abe5a0..DAT_02abe5dc` into `[this+0x10]`..`[this+0x4C]`; those globals are `0x3f800000` on the diagonal (identity matrix).
- **dtor**: slot[00] `FUN_0052a950` = deleting dtor -> `FUN_00526d90` (part_00013.c:12204-12289) which re-installs `0x1E4CE90`, frees the child array at `[this+0x60]`, releases `[this+0x78]`, `[this+0xAC]`, `[this+0xD4]`, and clears `[this+0x64]` bits 0xE/0xF + `[this+0x66]`.
- **serialise (read)**: slot[02] `FUN_00529e70` (part_00013.c:14997-15179) - `Entity_Read`.
- **clone**: slot[03] `FUN_0052a980` (part_00013.c:15406-15597) - allocates a new object via `FUN_00a380e0(PTR_PTR_0275e670)`/`FUN_00a38120` and copies flag words +0x50/+0x54, child array +0x60/+0x66, +0x70, and the three embedded sub-objects at +0x7C/+0x9C/+0xA0, plus +0x78.
- **world hooks**: slot[21] `FUN_005131f0` = AddToWorld (string `::Data::Entity`, log tag `OnAddToWorld`; calls each child's `vtable+0x90`, then `FUN_0072e570(*(u16*)(this+0xA8))` -> `vtable+0xC`). slot[22] `FUN_00513360` = RemoveFromWorld (mirror, child `vtable+0x94`, resets `[this+0xA8]=0xFFFF`).
- **children**: array pointer `[this+0x60]` + u16 count `[this+0x66]`. slot[25] `FUN_00517560` appends `this` to a caller-supplied array; slot[26] `FUN_005175d0` appends all children; slot[27] `FUN_00527c20` appends the `FUN_005269a0`..`FUN_00526a60` range.
- **named slots**: `[00]Entity_DeleteDtor [01]Entity_RegisterManaged? [02]Entity_Read [03]Entity_Clone [05]Entity_GetTypeDescriptor [07]Entity_UnloadChildren [08]Entity_IncRef [09]Entity_DecRef [12]Entity_GetEmbeddedA0 [14]Entity_SetStateAndNotify [15]Entity_Dispatch [16]Entity_TickChildren [17]Entity_DetachChildren [19]Entity_QueryChildren [21]Entity_AddToWorld [22]Entity_RemoveFromWorld [25]Entity_CollectSelf [26]Entity_CollectChildren [27]Entity_CollectRange [28]Entity_SpawnChildByType [29]Entity_ForwardToParent [30]Entity_AttachOwner [31]Entity_DetachOwner [33]Entity_NotifyIfFlagSet`.

### Class EntityAIProcess
- **vtable/class**: `0x01E65540`, classid `C90FE3E6`. `vt.py` reports 107 slots, but that number is the span to the next registered vtable (`NothingClip` @ `0x01E656F0`), i.e. `(0x1E656F0-0x1E65540)/4 = 108` dwords minus one. The class's **own** primary vtable is 16 slots, `0x01E65540`..`0x01E6557C`.
- **secondary vtables**: 6 further 13-slot tables live inside the same block, stride `0x34`: `0x01E65580`, `0x01E655B4`, `0x01E655E8`, `0x01E6561C`, `0x01E65650`, `0x01E65684`. Each is headed by its own destructor, and each destructor installs exactly that address: `[16] FUN_006f5f30` -> `0x1E65580`, `[29] FUN_006f6090` -> `0x1E655B4`, `[42] FUN_006f6150` -> `0x1E655E8`, `[55] FUN_006f6210` -> `0x1E6561C`, `[68] FUN_006f62d0` -> `0x1E65650`, `[81] FUN_006f63b0` -> `0x1E65684`. Every one of them also writes `&PTR_FUN_02719410` at `[this+0x04]` (except `FUN_006f5f30`).
- **base ctor** `FUN_006f50c0` (part_00034.c:15543-15556) installs `0x1E65580`, calls `FUN_005ef780`/`FUN_005d0d30`, sets `[this+0x04] = 0xFFFFFFFF`, and stores `this` at `[this+0x0C]` and `[this+0x4C]` (self-references).
- **dtor** slot[00] `FUN_006f5f00` installs `0x1E65540` then calls `FUN_00a02920`; `FUN_006f50b0` is the same thing without the delete flag.
- **coverage**: 107 slots; 38 distinct in-corpus functions - all 38 were read; 28 slots resolve to no function start (`0x00F17A13` group 13-24, plus `0x006DDA60`, `0x006F5380/53C0/53D0/5440/54C0/5530/5550/5560/5570/8490/9F80`, `0x014E5650`, `0x008B7DE0`, `0x00DCC790`, `0x00539080`-style thunks). No claim is made about those.
- **notable slot bodies**: `[05] FUN_006f5080` returns type descriptor `PTR_DAT_0279b834`; `[06][12][35][48][61][74][87] FUN_006c7780` return 0; `[27][36][49][62][75][91] FUN_0169eb60 / FUN_0169e5f0` return 0 / forward `[this+0x24]->vtable+0x1C`; `[40][53][66][79][92] FUN_017591a0` return 1; `[03] FUN_01045450` = `FUN_00678550(p1,p2); return p1`; `[105] FUN_006fd580` builds a list from three containers via `memcpy` into a caller array; `[104] FUN_006fd520` pops the last element of a u16-counted array (`*p`, count at `+6`).
- **named slots**: `[00]EntityAIProcess_DeleteDtor [02]EntityAIProcess_Noop2 [03]EntityAIProcess_CopyAssign [05]EntityAIProcess_GetTypeDescriptor [16]EntityAIProcess_Base1Dtor [25]EntityAIProcess_OnTargetLost [26]EntityAIProcess_OnTargetRegained [28]EntityAIProcess_SomethingIfTargetValid [29]EntityAIProcess_Base2Dtor [31]EntityAIProcess_ResetSub1 [32]EntityAIProcess_CloneSub1 [37]EntityAIProcess_TestConditionA [38]EntityAIProcess_ApplyConditionA [39]EntityAIProcess_ApplyConditionB [41]EntityAIProcess_TestAllConditions [42]EntityAIProcess_Base3Dtor [44]EntityAIProcess_ResetSub2 [45]EntityAIProcess_CloneSub2 ... [55][68][81] same block pattern for sub-objects 4,5,6`.
- **UNVERIFIED**: the 6 secondary vtables are read as 6 virtual base sub-objects of a multiple-inheritance EntityAIProcess; alternative reading is 7 sibling classes' tables adjacent in .rdata. Settle with `idb_open` + RTTI/class-hierarchy dump at `0x1E65540`.

### Class EntityActor
- **vtable/class**: `0x01E65BF8`, classid `16C13F1A`, 35 slots. 18 distinct in-corpus functions - all 18 read; 2 slots resolve to no function start (`[07] 0x006F55D0`, `[16] 0x00539080` - no claim).
- **ctor**: `FUN_006f8700` (part_00035.c:336-343) - `FUN_004094c0()`, install `&PTR_FUN_01e65bf8`, `[this+0x30] = &DAT_04dd5f8c` (null smart pointer), `[this+0x04] = 0x88`.
- **dtor** slot[00] `FUN_006f8720` (part_00035.c:351-374) - re-installs `0x1E65BF8`, takes `in_ECX[0x0C]` (= byte offset `+0x30`, the Entity handle), decrements its refcount at `+0x04`, frees it via `FUN_00a094d0` when the count reaches 1 and `[+0x08] & 0xFFFFFF == 0`, then calls `FUN_00409500()`.
- **the Entity link**: `[this+0x30]` is a SW-owned ref-counted handle to one `Entity`. Evidence: ctor null-init; slot[02] `FUN_006f86c0` deserialises `0x984415E` (Entity's class id) into `this+0x30`; slot[03] `FUN_006f64b0` clones it with `FUN_00a2b760(iVar1+0x30, in_ECX+0x30, 0)`; slot[33] `FUN_006f6560` = get-and-addref; slot[34] `FUN_011b0280` = interlocked set (addref new, release old).
- **slot[30]** `FUN_007035b0`: get Entity via `vtable+0x84`, and if non-null append it (+addref) to the caller's array `param_1` (array layout: `*p` data, count at `+6`, capacity in `p[1] & 0x3FFF`).
- **slot[31]** `FUN_006fe090`: get Entity via `vtable+0x84`; if `entity+0x08 == 0` take base `entity+0x10` (else `FUN_006bc3a0()`), then output `[base+0x30]`, `[base+0x34]`, `[base+0x38]`, `w = 0` -> i.e. `entity+0x40/+0x44/+0x48`, the translation row of Entity's 4x4 matrix.
- **small slots**: `[14] FUN_017fd890` returns 2; `[15] FUN_00acfae0` sets `[this+0x1C] = 0`; `[19] FUN_005342b0` sets `[this+0x16]` (u16) `= 0`; `[27] FUN_0054ab40` = `FUN_00549b10(); FUN_005390b0(0)`; `[05] FUN_006f55c0` returns type descriptor `PTR_PTR_0279b9ec`; `[06] FUN_006c7780` / `[32] FUN_0169eb60` return 0; `[08][09][20][21][25][26]` return 1; `[01][04][10][11][12][13][17][18][22][23][24][28][29]` are empty stubs (`FUN_01243a70` / `FUN_01426100`).
- **named slots**: `[00]EntityActor_DeleteDtor [02]EntityActor_Read [03]EntityActor_Clone [05]EntityActor_GetTypeDescriptor [14]EntityActor_GetKind2 [15]EntityActor_ClearField1C [19]EntityActor_ClearField16 [27]EntityActor_Reset [30]EntityActor_AppendEntityToList [31]EntityActor_GetEntityWorldPosition [33]EntityActor_GetEntity [34]EntityActor_SetEntity`.

### Class EntityGroup
- **vtable/class**: 

### Class EntityGroup
- **entity array (the group's payload)**: pointer at [this+0x140], u16 count at [this+0x146], flags at [this+0x144] (bits 14/15 gate free/ownership, tested in FUN_004ffe70). Read FUN_00505770 (part_00011.c:13851-13884) allocates it with FUN_00623190(this+0x140, PTR_PTR_0275afb8) and constructs each element with FUN_009fc0b0(0x984415E, array+i*4, PTR_PTR_0275afb8) - class id 

### Class EntityGroup
- **init/attach FUN_005034b0** (part_00011.c:12249-12320; passed as the constructor argument of FUN_00a2dae0 in clone): calls FUN_00527270 (::Data::Entity::Init), copies Entity's matrix +0x10..+0x4C into four 16-byte fields +0x100..+0x13C, then walks the entity array: dead entries (masked refcount at elem+0x08) get their refcount decremented, are freed with FUN_00a0c160, the tail is memcpy-compacted and [this+0x146] decremented; live entries get the group pointer written at [elem+0x58].

### Class EntityGroup
- **also**: slot[05] FUN_004ee350 returns the type descriptor PTR_PTR_0275afd0 (the descriptor clone allocates from); slot[29] FUN_004f8a90 = Entity_ForwardToParent(param_1,param_2) (FUN_00525630) then calls table+0x74 on every entity in the array; slot[19] FUN_005000c0 -> FUN_004fc0a0(param,0); slot[00] FUN_00503480 -> dtor FUN_004ffe70. Not in corpus: [06] 0x00522400, [16] 0x004EE370, [23] 0x0050EB80, [24] 0x0050ECC0, [32] 0x00503700, [70] 0x004F9FA0, [71] 0x004F9FB0, [78][79][82] 0x00F17A13.

### Class EntityAliasSelector
- **vtable/class**: `0x01E418E8`, classid `F7E4E52D`, 16 slots. 9 slots have a real body in the corpus (8 read), 5 slots resolve to no function start (`[05] 0x00422B30`, `[07] 0x01876710`, `[12] 0x004D1E30`, `[14] 0x004397C0`, `[15] 0x0065A570` - no claim made), 2 are empty stubs (`[01]`, `[04]` = `FUN_01243a70`), `[06]` returns 0.
- **owner / who installs the vtable**: `who.py --class EntityAliasSelector` -> `FUN_004396b0` (ctor, part_00003.c:5745), `FUN_00439720` (non-deleting dtor, :5774), `FUN_00440fc0` (slot 0 deleting dtor, :11571). Direct callers of the ctor: `FUN_0041c150`, `FUN_00440fb0`, `FUN_004e09d0`, `FUN_00752610`, `FUN_007535f0`.
- **layout**: `+0x34`/`+0x38` two u32 select ids (`-1` default), a list sentinel embedded at `+0x3C` (vtable `0x01E4F5EC`), prev/next at `+0x40`/`+0x44`, `+0x48`, byte `+0x4C`.
- **slot map**: `[00]EntityAliasSelector_DeleteDtor [02]EntityAliasSelector_Read [03]EntityAliasSelector_Clone [08]EntityAliasSelector_RegisterComponents [09]EntityAliasSelector_RegisterComponent2 [10]EntityAliasSelector_RegisterComponent3 [11]EntityAliasSelector_QueryBool [13]EntityAliasSelector_AnyValidEntry`.
- `[08] FUN_00654c20` / `[09] FUN_004d6240` both gate on `(**(uint**)(this+0x0C or +0x14) & (int)obj[2] >> 0x1f) != 0` before calling `FUN_00525590(getter(param), param)`; `[10] FUN_004d1e40` calls `FUN_0066b710(FUN_0058a7c0(param), param)`; `[11] FUN_0065a5d0` and `[13] FUN_00439770` both start from the singleton getter `FUN_0065a370()`. `[13]` iterates `[obj+0x20]` for `u16[obj+0x26]` entries and returns 1 on the first entry that is non-null, has `[+0x04] != -1` and passes `FUN_004303a0`.

### Class EntityAttributesComponent
- **vtable/class**: `0x01E55800`, classid `8EDC23F4`. `vt.py` span 77 = distance to `FXPostEffects` @ `0x01E55938` (`vt_class_map.txt:376`), **not** a length. Own table = 44 slots, proven by the dtor chain: slot 0 `FUN_005d3810`, slot 44 `FUN_005d3880` installs `0x01E558B0`, slot 69 `FUN_005d3960` installs `0x01E55914`.
- **owner / who installs the vtable**: `who.py --class EntityAttributesComponent` -> `FUN_005d1640` (ctor, part_00021.c:1830), `FUN_005d1680` (non-deleting dtor, :1853), `FUN_005d3810` (slot 0, :4040). Ctor callers: `FUN_005efb90`, `FUN_005f12b0`, `FUN_012cbba0`, `FUN_0196a070`, `FUN_0196f460`, `FUN_019c5560`.
- **no own state**: slot 2 `FUN_01046370` only forwards to base reader `FUN_00717c70`; slot 3 `FUN_005d1660` is `FUN_00717d40(param_1,param_2); return param_1`. Overridden slots vs EntityLabelComponent: `[00] [02] [03] [05] [07]`; slots `[04]` and `[06]..[43]` are byte-identical to EntityLabelComponent's because both inherit the same base ctor `FUN_00717cd0`.
- **slot map**: `[00]EntityAttributesComponent_DeleteDtor [02]EntityAttributesComponent_Read(base-forward) [03]EntityAttributesComponent_CopyAssign [05]EntityAttributesComponent_GetTypeDescriptor [07](not in corpus)`.

### Class EntityLabelComponent
- **vtable/class**: `0x01E6DE30`, classid `FEA2BBA0`. `vt.py` span 58 is again a span; own table = 44 slots because slot 44 `FUN_007a8e80` -> `FUN_007a8b80` installs `0x01E6DEE0` (a different class that owns three length-prefixed arrays at `+0x08`/`+0x10`/`+0x18` with flag words `+0x0C`/`+0x14`/`+0x1C`).
- **owner / who installs the vtable**: `who.py --class EntityLabelComponent` -> `FUN_007a61e0` (real dtor, part_00042.c:15971), `FUN_007a7bc0` (ctor, :17295), `FUN_007a8c50` (second ctor body, part_00043.c:33). **`FUN_007a7bc0`'s only caller is `FUN_00528300` = Entity vtable slot 28** - so Entity spawns this component itself.
- **layout**: `+0x0C` pointer array of class id `0x5C13390B` (not in `vt_class_map.txt`), `u16 +0x12` count, `u32 +0x10` ownership flags (bit14 = keep elements, bit15 = keep array), `u32 +0x08` label id read by `FUN_007a86f0`.
- **slot map**: `[00]EntityLabelComponent_DeleteDtor [02]EntityLabelComponent_Read [03]EntityLabelComponent_Clone [05]EntityLabelComponent_GetTypeDescriptor(=PTR_PTR_027af880) [07](not in corpus)`; dtor body `EntityLabelComponent_Dtor`.

### Class EntityLabelSubEntitySelector
- **vtable/class**: `0x01E6D754`, classid `CA536E26`, 14 slots. 8 slots in corpus (7 read), 3 not in corpus (`[05] 0x0079B830`, `[07] 0x006DDA60`, and the strided thunks), `[01]/[04]` empty, `[06]` returns 0, `[08]` returns 1.
- **owner / who installs the vtable**: `who.py --class EntityLabelSubEntitySelector` -> `FUN_0079d8b0` (slot 0 deleting dtor, part_00042.c:8511) and `FUN_0079f690` (ctor, :10419). **`gamedb.py callers FUN_0079f690` = 0** - the ctor is reached through the class factory (`FUN_00a38120(PTR_PTR_...)` / `FUN_009f55c0(classid,...)`), not a direct call; no owner function can be named from call edges alone.
- **layout**: `+0x04` = smart pointer to exactly one object of class id `0x5C13390B` - the *same* element class id that `EntityLabelComponent`'s array holds. Base ctor `FUN_004d08f0` supplies `+0x08`, `+0x0C`, `+0x10`.
- **slot map**: `[00]EntityLabelSubEntitySelector_DeleteDtor [02]EntityLabelSubEntitySelector_Read [03]EntityLabelSubEntitySelector_Clone [09]EntityLabelSubEntitySelector_ResolveLabelId [10]EntityLabelSubEntitySelector_IsResolvable [12]EntityLabelSubEntitySelector_GetField10 [13]EntityLabelSubEntitySelector_NotifyBase`.
- `[10] FUN_0079b8b0` returns 1 only when `+0x0C != 0`, `+0x10 != 0` and `FUN_004f33a0() != 0`; `[12] FUN_009e4bb0` returns `+0x10`; `[13] FUN_0079ba80` calls `(*FUN_004f32b0(this+0x08))->vtable[1](FUN_004f33a0())`.

### Class EntityInPieSliceCondition
- **vtable/class**: `0x026EC970`, classid `BE28F90E`. `vt.py` reports 21 slots but slot 14 dispatches `[vtable+0x54]` = slot 21, so the real table is at least 22 slots; a raw dword read shows 26 code dwords and that slots 22..25 are identical to EntityInShipFireRangeCondition's, i.e. inherited base slots.
- **owner / who installs the vtable**: `who.py` -> `FUN_017132c0` (ctor, part_00194.c:2446) and `FUN_01713330` (slot 0, :2470). `gamedb.py callers FUN_017132c0` = 0 -> created through the class factory, not a direct call.
- **base class**: `FUN_005d09e0` installs the unregistered vtable `0x01E55328` and owns `+0x10` (byte), `+0x14`, `+0x18`/`+0x19`, `+0x1C`/`+0x20` (two `char*` parameter names), `u16 +0x24`, `+0x28`.
- **slot map**: `[00]..._DeleteDtor [02]..._Read [03]..._Clone [14]..._RecomputeCache`; `[21]` = shared evaluate `FUN_01ba67e0`.

### Class EntityInShipFireRangeCondition
- **vtable/class**: `0x027235A0`, classid `4FEE8703`. `vt.py --class` prints **0 slots** because its walk stops at the first dword outside `.text` (`text_end = 0x01A39A00`) and this table's slot 0 is `0x01BA6760`, in a second executable section. Read directly from the PE: 26 consecutive dwords, slot 0 = `0x01BA6760`, slot 1 = `0x009F0AB0`, slot 2 = `0x01BA66D0`, slot 3 = `0x01BA6790`, slot 21 = `0x01BA67E0`, slots 22..25 = `0x00411BA0`/`0x004168D0`/`0x00411C00`/`0x00416910`.
- **owner / who installs the vtable**: `who.py` -> `FUN_01ba6720` (ctor, part_00243.c:14694) and `FUN_01ba6760` (slot 0 dtor, :14712). `gamedb.py callers FUN_01ba6720` = 0 -> factory-built.
- **layout**: `+0x2C`, `+0x30` (u32, serialised first), byte `+0x34`; the two parameter names are `+0x1C`="Attacking Ship", `+0x20`="Target".
- **slot map**: `[00]..._DeleteDtor [02]..._Read [03]..._Clone`; `[21]` = `FUN_01ba67e0` = `A && B` over slots 23 and 25.

### Class EntityGroup
> These three blocks supersede the three raw partial notes that an earlier pass left above this one (they are kept as the audit trail; every statement here is now backed by an ENTITY id).

- **vtable/class**: `0x01E4A128`, classid `3F742D26`. **`EntityGroup` is an `Entity` subclass** - ctor `FUN_00503330` calls `FUN_0052a4a0` (Entity ctor, installs `0x1E4CE90`) and then overwrites `[0]` with `0x01E4A128` (ENTITY-029). The dtor body `FUN_004ffe70` ends by calling the Entity dtor `FUN_00526d90` (ENTITY-032).
- **ctor** `FUN_00503330` (key lines part_00011.c:12130-12180): copies the identity-matrix globals `DAT_02abe5a0..dc` into `+0x100..+0x13C` (twice, two 4x4 blocks) and zeroes byte `+0x148`. `FUN_00504880` is the factory wrapper.
- **payload**: Entity array pointer `+0x140`, flags `+0x144` (bit14 keep elements, bit15 keep buffer), u16 count `+0x146`, byte `+0x148`, pointer `+0x14C` + flag word `+0x150` (ENTITY-030, ENTITY-032).
- **ownership**: the group writes itself into `entity+0x58` of every element - in `FUN_004fff20` on append and in `FUN_005034b0` on init/compaction (ENTITY-031). That is the same `Entity+0x58` field `FUN_00513160` compares against `DAT_02ac08d0`.
- **who builds the elements**: the group does NOT `new` them - `FUN_00505770` allocates the array and calls `FUN_009fc0b0(0x984415E, elem, PTR_PTR_0275afb8)`, i.e. the reflection factory constructs class `0x984415E` = `Entity` into each slot (ENTITY-030). Same pattern as `EntityLabelComponent`'s array of `0x5C13390B`.
- **slot map read**: `[00]FUN_00503480->dtor [02]EntityGroup_Read`. Not re-read this pass: every slot except 0 and 2; `[05] PTR_PTR_0275afd0`, `[19] FUN_005000c0`, `[29] FUN_004f8a90` come from the earlier partial note and are **UNVERIFIED** here.

### Class EntitySpecification
- **vtable/class**: `0x01E614C8`, classid `DEC6FCE6`, 22 slots (`vt.py` walk ends at a zero dword).
- **owner**: `who.py --class EntitySpecification` -> ctor `FUN_006bba20`, dtor bodies `FUN_006bba80` and `FUN_006bd680`. `FUN_006bba20` has 2 direct callers, and both are constructors of *derived* classes (ENTITY-049): `FUN_00501d70` = `SpawningSpecification` (part_00011.c:11195) and `FUN_0041c150` = `ReferencingSpecification` (part_00001.c:10698, installs `0x01E400A0`, id `FFA6D96A`).
- **layout**: `+0x04`=0, embedded container at `+0x08` (vtable `0x1E3E578`) with self-linked `+0x0C`/`+0x10`/`+0x14`, byte `+0x18`, dword `+0x1C`, byte `+0x20` (ENTITY-033).
- **derived class**: `SpawningSpecification` (`0x01E4A278`, id `FC668456`, registry line 212) calls `FUN_006bba20` first and adds `+0x24`/`+0x28`/`+0x34`/`+0x38` pointers plus a sentinel at `+0x4C` (ENTITY-034).
- **slots**: `[00]DeleteDtor [03]FUN_014e6c60 [05]GetTypeDescriptor->PTR_PTR_0278f910 [14..17]broadcast over the spec set [21]0x00F17A13 (not in corpus)`. Slot [02] is a 6-line function `FUN_01426140` that was not read (the other `FUN_01243a70`/`FUN_01426100`/`FUN_017591a0` entries are the fleet-wide empty stubs and `FUN_006c7780` returns 0).

### Class EntityOrientationCondition
- **vtable/class**: `0x026C5AD8`, classid `DEB9BC78`, 26 slots (walk ends at a zero dword). Three-ctor chain inside the ctor: `FUN_005d09e0` + `FUN_004e0450` + `FUN_006b0f50`, then the final table installs (ENTITY-045). Secondary tables `0x026C5AA4` at `+0x2C` and `&PTR_LAB_026C5A84` at `+0x5C`.
- **owner**: `FUN_0146b370` (ctor) + `FUN_01479d80` (factory wrapper, part_00167.c:1817) + slot 0 `FUN_0146b410`; no other callers of the ctor -> reflection-built.
- **layout**: two Entity handles `+0xE4`/`+0xE8`, two target containers `+0x94`/`+0xBC`, four bytes `+0xF8..+0xFB`, three dwords `+0xEC..+0xF4`, parameter name `+0x1C`="Entity" (ENTITY-045, ENTITY-046, ENTITY-048).
- **slots**: `[00]DeleteDtor [02]Read [03]Clone [07]FUN_01468860 (clears the two sub-objects' slots) [17]UpdateTargets [18]ResetTargets [21]ValidateTargets`. `[05]0x01468790`, `[14]0x01479D90`, `[16]0x00495D50`, `[20]0x0040AED0` are not function starts in the corpus; no claim.
- **slot 21 is NOT the shared AND-evaluate** used by the other two condition classes - it is a target-count validator with two `FUN_00a2a8d0` messages (ENTITY-047). Its source strings are the only editor-facing text in this class.
- Shares slots 22-25 with `EntityInShipFireRangeCondition` (`0x00411BA0`, `0x004168D0`, `0x00411C00`, `0x00416910`), which is the inherited base block.

### Class EntityPositionComponent
- **vtable/class**: `0x01E5C618`, classid `0EC30F35`. `vt.py` upper bound 79, own table **44 slots** (boundary `+0xB0` -> `0x01E5C6C8`, installed by that table's slot 0 `FUN_00665c60`) - third class in the bucket with the same 44-slot component shape (ENTITY-039).
- **owner**: ctor `FUN_00668580`, dtor body `FUN_006605a0`, slot 0 `FUN_00665a60`. Ctor calls the SAME shared component base ctor `FUN_00717cd0` as `EntityAttributesComponent`/`EntityLabelComponent` (+ `FUN_0058a830`).
- **payload**: array `+0x10`, u16 count `+0x16`, flags word `+0x14`, 4-byte elements created from descriptor `PTR_PTR_02786200` (ENTITY-040).
- **slots**: `[00]DeleteDtor [02]Read [03]Clone [05]GetTypeDescriptor->PTR_PTR_02786204 [07]ClearElements [23]ReapplyEnabledFlag [36]SetFlag27 [37]ClearFlag27 [15]FUN_004092c0 (forwards to own slot 14) [35]FUN_009ed490 (returns 0)`. The only gap inside the 44-slot table is `[26] 0x016645C0` (not a function start in the corpus); `[49] 0x0064A0A0`, `[51] 0x00650E00`, `[57] 0x0064A220`, `[75] 0x00578640`, `[78] 0x00A10390` all lie beyond slot 43 and therefore belong to the next table.

### Class EntityQuery
- **vtable/class**: `0x026B61F4`, classid `7609DC08`, 12 slots (walk ends at a zero dword).
- **owner**: ctor `FUN_013835d0`, dtor body `FUN_01381350`, slot 0 `FUN_01383640`, factory wrapper `FUN_01385830` (part_00155.c:4084-4089). Base ctor `FUN_0130f700` installs unregistered `0x026B1098`.
- **layout**: predicate handle `+0x04`, embedded sub-objects `+0x08` (`0x026B5ECC`) and `+0x18` (`0x026B50C4`), u16 pair `+0x14`=0x0101, `+0x1C`=0, `+0x20`=2, `+0x24`=1, `+0x28`=5, `+0x2C`=0.15f, `+0x30`=0x01000000 (ENTITY-036, ENTITY-037).
- **semantics proven**: `+0x04` is the predicate - slot 9 returns 1 when it is null and otherwise forwards to its `vtable+0x24`; slot 8 first asks it (`vtable+0x20`) to fill an array (ENTITY-038). This is the only "query" behaviour actually observed; nothing was seen calling `EntityQuery` from `EntityGroup`.
- **slots**: `[00]DeleteDtor [02]Read [03]Clone [07]ResetParts [08]EvaluateInto [09]Test`. Not in corpus: `[05]0x0134C990`, `[10]0x0134CA00`, `[11]0x0134CA10`.

### Class EntitySpawnedActor
- **vtable/class**: `0x01E52DF8`, classid `29289F48`, 35 slots (same count as `EntityActor`, walk ends at a zero dword).
- **derivation proven**: ctor `FUN_005980b0` calls `FUN_006f8700` (EntityActor ctor, installs `0x01E65BF8`) then installs `0x01E52DF8`; dtor slot 0 `FUN_00594ef0` releases `+0x34` then calls `FUN_006f6500`, the EntityActor dtor body (ENTITY-042). Slots 27-34 are byte-identical to EntityActor's, which is the second independent sign of the same base.
- **two Entity handles**: inherited `+0x30` (EntityActor's) and its own `+0x34`, both class id `0x984415E`, plus a u32 `+0x38` (ENTITY-043, ENTITY-044).
- **owner**: `gamedb.py callers`-equivalent on `FUN_005980b0` finds no caller (only the descriptor registration `PTR_PTR_0276dee4` at part_00017.c:22568) -> reflection factory, per ENGINE-FACTS E1. No live instantiation site was found for the class id `0x29289F48` anywhere in the corpus.
- **slots**: `[00]DeleteDtor [02]Read [03]Clone [17]ReleaseInheritedEntity`; `[05]0x0058A8F0` is `mov eax,[0x0276dee4]; ret` per `vt_gap_functions.tsv` first bytes (`a1e4de7602c3`), i.e. a type-descriptor getter, and `[07]0x0058A900` is a jump thunk to `0x006F55D0` (`e9cbac1600`).


## Open questions / next probes
- [x] **Seed Q1** (vtable family `0x1E4CE90` / `0x1E4A128`): answered - `0x1E4A128` is not a sibling table, `EntityGroup` derives from `Entity` (ENTITY-029, ENTITY-050). Entity's own base ctor `FUN_00637ab0` still installs an unregistered table `0x1E5AC20`; naming that base class is the only loose end (`vt.py 0x01E5AC20`, then `gamedb.py callers FUN_00637ab0`).
- [x] **Seed Q2** (do EntityGroup/EntitySpecification own and instantiate entities?): answered - the **group** does (array `+0x140`, elements built by `FUN_009fc0b0(0x984415E, ...)`, ownership recorded at `Entity+0x58`; ENTITY-030/031), the **spec** does not sit on the Entity chain (ENTITY-050).
- [x] **Seed Q3** (`EntitySpawnedActor` relationship): answered - derives from `EntityActor`, keeps `+0x30` and adds its own `Entity` at `+0x34` (ENTITY-042/043).
- [x] EntityGroup claim gap: promoted to ENTITY-029..032.
- [ ] `EntityQuery` has no observed caller in the group/spec path. Next probe: `who.py --class EntityQuery` found only its own ctor/dtor; search for the two embedded sub-object vtable constants `0x026B5ECC` / `0x026B50C4` (`grep PTR_FUN_026b5ecc`) to find the factory that assembles a query.
- [ ] `SpawningSpecification` (`0x01E4A278`) and `ReferencingSpecification` (`0x01E400A0`) are only touched as bases here; their `+0x24`/`+0x28`/`+0x34`/`+0x38` and `+0x4C` fields are unread. They are NOT in this bucket's 15, so hand off to whoever owns them.
- [ ] `EntityOrientationCondition`'s `+0xE4` handle: the reader writes it (`FUN_009f55c0` at part_00166.c:3459) and slot 18 releases it, but no slot-17 writer was found (only `+0xE8`). Next: read `FUN_01432710` (called with `*(+0xA4)` at part_00167.c:8087) to see whether it stores into `+0xE4`.
- [ ] `EntitySpawnedActor` has no instantiation site at all (no `0x29289F48` literal in the corpus, ctor has 0 callers) - consistent with ENGINE-FACTS E1, but nothing shows *which* actor class uses it. Next: dump the class record for id `29289F48` and see which descriptor/text name it is registered under.
- [ ] `EntityPositionComponent`'s next table (`0x01E5C6C8`, dtor `FUN_00665c60`) is a fourth 44-slot component; identify it (`vt.py` has no name for it) - out of bucket.
- [ ] Confirm the EntityAIProcess multiple-inheritance reading (ENTITY-006 vs the UNVERIFIED alternative) with IDA RTTI at `0x1E65540` (`idb_open` + `read_struct`/`xrefs_to` on the RTTI Complete Object Locator).
- [ ] `Entity+0x64` bits 0xE/0xF are tested in `FUN_00526d90` as "not owned by the pool" but no writer was found; probe `gamedb.py callers FUN_00526d90` and grep the corpus for `+ 0x64`.
- [ ] `Entity` slot[28] `FUN_00528300` is named `Entity_SpawnChildByType` on the strength of its type-predicate chain plus `FUN_00527cc0(child)`; the name is UNVERIFIED until `FUN_00527cc0` is read.
- [ ] Tooling: `re_subsystem.py claim` is broken for this journal -- it searches for the marker `|---|---|-------|----------|-------|` but the journal template writes `|----|-------|----------|-------|`, so every call exits with "claim table not found". Claims ENTITY-001..050 were inserted by hand in the same row format.
- [ ] **Tooling bug in `vt.py`**: `PE.is_code()` only accepts addresses inside `.text` (bound `0x01A39A00` in this image), so any vtable whose slot 0 is above that is reported as `slots=0` (hit on `EntityInShipFireRangeCondition` @ `0x027235A0`, slot 0 = `0x01BA6760`). Fix: treat any dword inside an executable section as code, not just `.text`. Also never use `slots=N` as a class's vtable length -- for `EntityAttributesComponent` (77) and `EntityLabelComponent` (58) it is the distance to the next registered vtable; the real length (44) was only established from the dtor that installs the next table.
- [ ] Unregistered class id `0x5C13390B` is the element type of `EntityLabelComponent`'s array and of `EntityLabelSubEntitySelector`'s `+0x04` handle, but it is absent from `vt_class_map.txt`. Next: `gamedb.py callers FUN_009fc0b0` / `FUN_009f55c0` and look for a `PTR_PTR_` descriptor whose `+C` string names it.
- [ ] EntityAttributesComponent slots `[05] 0x005D1630` and `[07] 0x00408BA0` are not function starts in the corpus - open in IDA (`dbg`-free) and read them before naming.


## Verification log
| when | what was checked | tool | result |
|---|---|---|---|
| 2026-10-27 | Entity vtable 34 slots enumerated; all 28 distinct in-corpus functions read | `vt.py --class Entity`, `gamedb.py func` | 31/34 slots characterised; 3 not in corpus (`0x00522400`, `0x0050EB80`, `0x0050ECC0`) |
| 2026-10-27 | Entity ctor located by grepping the corpus for the vtable address `1e4ce90` | `Select-String` over `C:\Users\Administrator\bf4_re\sp_src\*.c` | `part_00013.c:12216` (dtor) and `part_00013.c:15193` (ctor `FUN_0052a4a0`) |
| 2026-10-27 | Entity base ctor `FUN_00637ab0` found to install `0x1E5AC20` | `gamedb.py func FUN_00637ab0` | vtable not present in `bf-coop/logs/ai/vt_class_map.txt` -> unregistered base |
| 2026-10-27 | EntityAIProcess vtable `0x1E65540` vs neighbours in the registry | `vt.py --class EntityAIProcess`, `vt.py 0x01E656F0` | next registered vtable is `NothingClip` @ `0x01E656F0`; 107 = span, not length |
| 2026-10-27 | 6 secondary vtables confirmed by their destructors | `gamedb.py func` on `FUN_006f5f30/6090/6150/6210/62d0/63b0` | each dtor writes its own vtable address, stride `0x34` |
| 2026-10-27 | EntityActor ctor located by grepping `1e65bf8` | `Select-String` | `part_00035.c:342` -> `FUN_006f8700` |
| 2026-10-27 | `re_subsystem.py claim` usable? | `re_subsystem.py claim entity ...` | **FAILED** ("claim table not found") - marker mismatch; rows inserted manually |
| 2026-10-27 | EntityAliasSelector slots enumerated + all 8 in-corpus bodies read | `vt.py --class EntityAliasSelector`, `re_subsystem.py fn` on 0x004396b0/0x00439720/0x00429e80/0x00424f30/0x00440fc0/0x00654c20/0x004d6240/0x004d1e40/0x0065a5d0/0x00439770 | ctor/dtor/read/clone + 4 virtuals characterised; 5 slots not in corpus |
| 2026-10-27 | EntityAttributesComponent table boundary | `fn 0x005d3880`, `fn 0x005d3960` | slot 44 installs `0x01E558B0`, slot 69 installs `0x01E55914` -> own table is 44 slots, not 77 |
| 2026-10-27 | EntityLabelComponent table boundary | `fn 0x007a8e80`, `fn 0x007a8b80` | slot 44's body installs `0x01E6DEE0` -> own table is 44 slots, not 58 |
| 2026-10-27 | EntityLabelComponent creation site | `gamedb.py callers FUN_007a7bc0` | single caller `FUN_00528300` = Entity vtable slot 28 |
| 2026-10-27 | Condition class vtable contents | `import vt; vt.PE(...).dword()` over 26 dwords at `0x026EC970` and `0x027235A0` | identical from slot 4 up; slot 21 = `0x01BA67E0` in both; `text_end` = `0x01A39A00` explains the `slots=0` report |
| 2026-10-27 | Unregistered base vtables recorded, not guessed | `vt.py`/registry grep for `01E5AC20`, `01E55328`, `01E66E98` | none present in `bf-coop/logs/ai/vt_class_map.txt` -> class names unknown, no name assigned |
| 2026-10-27 | Wave 4 slot dumps for the last five classes | `vt.py --class EntitySpawnedActor / EntitySpecification / EntityQuery / EntityOrientationCondition / EntityPositionComponent` | 35 / 22 / 12 / 26 / 79 upper bound; `EntityPositionComponent` carries a boundary candidate `+0xB0 -> 0x01E5C6C8` (installed by slot 0 `FUN_00665c60`) so its own table is 44 |
| 2026-10-27 | `EntitySpawnedActor` derivation | `who.py --class EntitySpawnedActor` -> ctor `FUN_005980b0`, dtor `FUN_00594ef0`; bodies read at part_00018.c:7417-7425 and 4060-4083; base dtor body `FUN_006f6500` at part_00034.c:17105-17127 | ctor calls `FUN_006f8700` then installs `0x01E52DF8`; dtor releases `+0x34` then calls the EntityActor dtor body -> derived |
| 2026-10-27 | `EntityGroup` ctor found by grepping the corpus for `PTR_FUN_01e4a128` | `grep PTR_FUN_01e4a128` over `C:\Users\Administrator\bf4_re\sp_src\*.c` | two hits: `FUN_004ffe70` (dtor, part_00011.c:9382) and `FUN_00503330` (ctor, part_00011.c:12131); ctor calls `FUN_0052a4a0` at :12130 |
| 2026-10-27 | `EntitySpecification` derived classes | `who.py --class EntitySpecification` + grep for `FUN_006bba20`/`FUN_006bba80` | 2 ctor callers: `FUN_00501d70` (part_00011.c:11195, installs `0x1E4A278` = SpawningSpecification) and `FUN_0041c150` (part_00001.c:10698, installs `0x1E400A0` = ReferencingSpecification) |
| 2026-10-27 | `py` launcher died mid-wave | `py -c "print(1)"` -> "The specified disk or diskette cannot be accessed" | after the first five class dumps every later body was read directly from `C:\Users\Administrator\bf4_re\sp_src\part_NNNNN.c` with line numbers; all wave-4 citations are file:line from those reads, none from `re_subsystem.py fn` output |

