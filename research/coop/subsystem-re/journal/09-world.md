# 09 -- World

> Owner agent: `.opencode/agents/ac4bf-world.md`
> Registry: `bf-coop/logs/ai/vt_class_map.txt` -- 26 distinct class names, 26 resolved vtables, 0 unresolved (`name=?`)
> **STATUS: done 2026-10-27** (26/26 classes read: WorldAmbiance, WorldAmbianceEventSeed,
> WorldAmbianceFogModifierEvent, WorldAmbianceManager, WorldAreaParticleData, WorldDataLayerManager,
> WorldEntityGroup, WorldFog, WorldGateMapMarkerComponent, WorldLightMapDynamicSettings,
> WorldLightMapSettings, WorldParticleSettings, WorldParticleSystem, WorldPortalManager, WorldTagRules,
> WorldToLocalTransform, WorldToParentPosition, WorldToParentRotation, WorldToScreen,
> WorldUpgradeInventorySettings, WorldUpgradeMapMarker, WorldUpgradeRuleSettings, WorldUpgradeRuleTree,
> WorldUpgradeSettingsEffectiveCondition, WorldUpgradeTypeLevelSettings, WorldUpgradeValueSettings)
>
> **TOOL RULE (read before using `vt.py`) -- see WORLD-019/020.** `vt.py`'s slot count is the length of
> the contiguous run of dwords that land inside `.text`; it stops only at the first non-code dword.
> AnvilNext packs consecutive class vtables back-to-back with no gap, so a long run can contain
> several classes' tables. Cross-check every dump against `vt_class_map.txt` addresses and against
> `who.py`, which shows which function stores `&PTR_FUN_<addr>` (that store proves a vtable head).


## What this subsystem actually does
> Fill this in LAST, in 10-20 lines, from the evidence below. Leave empty until you can defend every
> sentence with a claim id.
>
> **(final -- 26/26 classes, wave 4)**
> The `World` bucket is not one system; it is four unrelated clusters that happen to share the name.
>
> 1. **Ambiance and fog (a data pipeline, not a renderer).** `WorldAmbiance` is a serialized lookup
>    table: a 4x`u16` key resolves into a growable cell table at `+0x20` whose cells own `(u32,u32)`
>    pairs (WORLD-005), a parallel intern table maps `u32` keys to 0x10-byte records (WORLD-004), and a
>    rebuild pass refills 0x400-byte buffers gated on bit 1 of `+0x60` (WORLD-006). It **embeds** a
>    `WorldFog` parameter block (WORLD-029), so per-area fog values live inside the ambiance object;
>    fog itself is 13 scalars, two float4s and two handle arrays (WORLD-026/027/028). The two event
>    classes are 20-byte reference-counted carriers (WORLD-007..010) and `WorldAmbianceManager` holds
>    the list and dispatches spatially by `u16` grid cell (WORLD-011/012/013). What is proven is
>    parameterisation and routing; the blend/apply order is still unproven (open question).
>
> 2. **Space conversion.** `WorldToScreen`, `WorldToLocalTransform`, `WorldToParentPosition` and
>    `WorldToParentRotation` (plus the non-`World` siblings VectorToFloat, FloatToVector,
>    FloatToInteger, IntegerToFloat) are one 17-slot family of *operator nodes*: a 0x0c-byte base,
>    2-3 accessor member objects, and a back-pointer from the last member to its owner
>    (WORLD-024/025/046/047/050). Streaming one node reads one 12-byte member record per member
>    (WORLD-049). The maths is not here.
>
> 3. **World containers.** `WorldDataLayerManager` (0x14-stride layer array, WORLD-014/045),
>    `WorldEntityGroup` (18-dword block + 16-byte vector, WORLD-036), `WorldTagRules` (two rule
>    tables + four typed handles, WORLD-038), `WorldPortalManager` (nearest-portal query only,
>    WORLD-035) and `WorldAreaParticleData` (bind/unbind of an area effect, WORLD-015..017).
>
> 4. **Upgrades.** Seven `WorldUpgrade*` classes are pure reflection data objects: no world pointer,
>    no back-pointer, only scalars, refcounted handles, u16-count element vectors and one embedded
>    `WorldUpgradeRuleTree` (WORLD-051..057, WORLD-059). They are registered together in one type
>    table (WORLD-058) and built by the reflection factory (WORLD-048), so "how an upgrade attaches
>    to an entity/area" is answered only on the class side: it must be by reference from an owning
>    serialized object, and the owner is still open.
>
> Cross-cutting engine facts measured here: vtable slot [05] is a 7-byte stub returning the class
> descriptor, and descriptor `+0x14` = class id, `+0x18` = instance size, `+0x30` = constructor
> (WORLD-048) -- a third, independently checked data point for the ENGINE-FACTS E1 open question.

## Scope
Role per `bf-coop/CODE-MAP.md`: WorldAmbiance/Fog/Portal/DataLayer/Upgrade

### Seed questions
1. How does WorldAmbiance/Fog stack and apply (event seeds, modifiers)?
   **Partly answered (data side only).** `WorldAmbiance` embeds `WorldFog` (WORLD-029), so fog
   parameters are per-ambiance-entry; the fog block itself is a flat parameter set with two float4s,
   two handle arrays and four flag bytes (WORLD-026/027/028). The two "event" classes are 20-byte
   refcounted carriers, not modifiers of a stack: `WorldAmbianceFogModifierEvent` carries
   (5.0f, 1.0f, u8) at +0x08/+0x0c/+0x10 (WORLD-007) and its copy-construct always retypes to that
   class (WORLD-008). No list of modifiers and no blend/apply order was found in the bucket -- the
   consumer is outside it. Open question 1 keeps the concrete next probes.
2. What are data layers, world portals and their streaming contract?
   **Partly answered.** Data layers are one array of 0x14-byte layers at `+0x08` with a u16 count at
   `+0x0e`, each owning one refcounted pointer, plus two intrusive list headers and a 4-byte-element
   array at `+0x1c` (WORLD-014/045); the layer manager is created by `FUN_00607D10` (WORLD-045).
   Portals: the only readable behaviour is a nearest-portal query over a weak-handle array filtered
   by three bytes at `this+0x04/+0x08/+0x09` (WORLD-035); the load/unload side is not in the corpus
   (slots [07] 0x00408BA0 = `jmp rel32` thunk, [14] 0x004965C0 = `mov [0x02AC0A28],ecx` setter, both
   listed in `vt_gap_functions.tsv` as real code; [23] 0x0049A1C0 and [44] 0x0049A360 are not function
   starts and are not in the gap table - see open questions).
3. How do WorldUpgrade* rules attach to an entity or area?
   **Answered on the class side, open on the owner side.** All seven classes are pure reflection
   data objects with no world/entity pointer and no back-pointer; they are registered together in one
   type table (WORLD-058) and instantiated only by the reflection factory from descriptor `+0x30`
   (WORLD-048). Their interface is uniform: [00] dtor, [01] managed-object attach, [02]
   read-from-stream, [03] clone, [05] descriptor stub, [07] clear/reset (WORLD-059). A rule tree is
   *embedded by value* inside ValueSettings/InventorySettings/TypeLevelSettings (WORLD-051/052/053),
   and a rule is an owned child object in RuleSettings `+0x0c` (WORLD-054). What is missing is the
   owner: which serialized component holds a WorldUpgrade* and hands it to an entity. Next probe in
   open question 4.

## Class inventory (26 classes)
Full list: `../data/world.classes.txt` | Vtables: `../data/world.vtables.tsv`

| class | vtable | class id | slots dumped | slots read | status |
|---|---|---|--:|--:|---|
| `WorldAmbiance` | `0x025940D4` | 21C2D472 | 54 | 13 | read (wave 1+3) |
| `WorldAmbianceEventSeed` | `0x01E40FDC` | F190D936 | 36 (3 adjacent) | 3 | read (wave 1) |
| `WorldAmbianceFogModifierEvent` | `0x01E41010` | 1F7648A6 | 23 (3 adjacent) | 3 | read (wave 1) |
| `WorldAmbianceManager` | `0x01E41F10` | 4C9AF0FE | 54 (3 adjacent) | 6 | read (wave 1) |
| `WorldAreaParticleData` | `0x02593F20` | 4346995A | **25** (86 was an over-read) | 7 | read (wave 1, boundary corrected) |
| `WorldDataLayerManager` | `0x01E57918` | ECEF6DDB | 14 | 5 | read (wave 1+3) |
| `WorldEntityGroup` | `0x01E64680` | 2F4222CA | 48 | 4 | read (wave 3) |
| `WorldFog` | `0x01E770D8` | ACF73D89 | 24 | 4 | read (wave 3) |
| `WorldGateMapMarkerComponent` | `0x02690658` | EAA5AC14 | 45 | 4 | read (wave 3) |
| `WorldLightMapDynamicSettings` | `0x025921E8` | 2EDA22FD | 38 | 3 | read (wave 3) |
| `WorldLightMapSettings` | `0x025932B8` | BE2FFEC8 | 16 | 2 | read (wave 3) |
| `WorldParticleSettings` | `0x02589FF0` | A9FB5674 | 14 | 2 | read (wave 3) |
| `WorldParticleSystem` | `0x02596180` | 2270DE6A | 14 | 2 | read (wave 3) |
| `WorldPortalManager` | `0x01E465F0` | 03091E55 | 49 | 4 | read (wave 3) |
| `WorldTagRules` | `0x01E58AF8` | 2A749F1C | 39 | 6 | read (wave 3) |
| `WorldToLocalTransform` | `0x025985A0` | 6DCE95DA | 17 | 4 | read (wave 3) |
| `WorldToParentPosition` | `0x01E4DBB0` | 9C83EAB4 | 17 | 3 | read (wave 3) |
| `WorldToParentRotation` | `0x01E4DBF8` | F3D396B0 | 17 | 3 | read (wave 3) |
| `WorldToScreen` | `0x01E4D970` | 88E15F23 | 17 (proven, WORLD-046) | 8 | read (wave 4) |
| `WorldUpgradeInventorySettings` | `0x02706B00` | 5B4AB9DB | 19 (zero at slot 19) | 5 | read (wave 4) |
| `WorldUpgradeMapMarker` | `0x026A65F8` | 3B5DC38A | 27 (string `Observer` after) | 5 | read (wave 4) |
| `WorldUpgradeRuleSettings` | `0x026FF628` | 6E8679CC | 19 (next head 0x026FF674) | 6 | read (wave 4) |
| `WorldUpgradeRuleTree` | `0x026DEA2C` | D6502A16 | 8 (UTF-16 string after) | 7 | read (wave 4) |
| `WorldUpgradeSettingsEffectiveCondition` | `0x026CBA34` | 44347941 | 10 (zero at slot 10) | 5 | read (wave 4) |
| `WorldUpgradeTypeLevelSettings` | `0x0270B658` | D580A961 | 19 (next head 0x0270B6A4) | 5 | read (wave 4) |
| `WorldUpgradeValueSettings` | `0x026AF238` | 9A43099C | 19 (next head 0x026AF284) | 6 | read (wave 4) |

## Findings -- claim table
Every row needs an anchor. Grades: `VERIFIED-DECOMP` / `VERIFIED-PROBE` / `UNVERIFIED`.

| id | claim | evidence | grade |
|----|-------|----------|-------|
| WORLD-024 | The three `WorldTo*` operator classes each have a 17-slot vtable terminated by a non-code dword at slot 17, and each implements the same shape: slot 00 = scalar-deleting destructor that re-stores its own vtable, slot 02 = member initialiser (calls base FUN_01426140 then placement-constructs its members), slot 03 = clone that allocates via FUN_00a38120 and copies every member; WorldToLocalTransform has 2 members at +0x0c/+0x14, WorldToParentPosition and WorldToParentRotation have 3 at +0x0c/+0x14/+0x1c | `VT dump`: 0x025985A0/0x01E4DBB0/0x01E4DBF8 all stop at slot 17; FUN_0096C050 stores &PTR_FUN_025985a0, FUN_00530250 stores &PTR_FUN_01e4dbb0, FUN_00530300 stores &PTR_FUN_01e4dbf8; initialisers FUN_0096A9B0 (2x FUN_009fba00 on +0xc/+0x14), FUN_0052D4D0 and FUN_0052D530 (3x on +0xc/+0x14/+0x1c); clones FUN_0096C090, FUN_005302A0, FUN_00530350 | VERIFIED-DECOMP |
| WORLD-025 | The `WorldTo*` constructors (not the slot-02 initialisers) are FUN_0096CAF0, FUN_00532F20 and FUN_00532F60; each calls base ctor FUN_0061F760, stores its vtable constant, then writes a self back-pointer into the last member's tail (WorldToLocalTransform +0x18, WorldToParentPosition +0x20); all three have 0 direct callers in the corpus (inlined into their owners) | `who.py` 0x025985A0 -> FUN_0096caf0 (part_00058.c:17497); 0x01E4DBB0 -> FUN_00532f20 (part_00014.c:4449); 0x01E4DBF8 -> FUN_00532f60 (part_00014.c:4464); FUN_0096CAF0 body `param_1[6]=param_1`, FUN_00532F20 body `param_1[8]=param_1`; `gamedb.py callers 0096caf0` and `callers 00532f20` both 0 | VERIFIED-DECOMP |
| WORLD-026 | WorldFog's constructor FUN_00832B00 stores &PTR_FUN_01E770D8 and seeds the whole object with float defaults (offsets recomputed from `in_ECX[n]` = 4-byte indexing): +0x2c/+0x30/+0x40/+0x60/+0x6c/+0x88 = 1.0f, +0x5c = 10000.0f, +0x64 = 40.0f, +0x68 = 20.0f, +0x74 = 0.02f, +0x78 = 0.2f, +0x80 = 45.0f, +0x90 = 600.0f, +0xa4 = 100.0f, +0xa8 = 350.0f, +0xdc = 1000.0f, +0xe0 = 0.5f, +0xe4 = 50.0f, +0xe8 = 10.0f, with empty-handle sentinels at +0x50/+0x54/+0xd8 and two 16-byte blocks built by FUN_008ec810 at +0xac and +0xbc | FUN_00832B00 (part_00048.c:19277-19354) | VERIFIED-DECOMP |
| WORLD-027 | WorldFog's stream deserialiser FUN_0082E820 reads, in order: byte +0xcc; construction of handles +0x50 (class 0x0984415e) and +0x54 (class 0x1fe50be1); dwords +0x58/+0x5c/+0x60/+0x64/+0x68; placement-construction of members at +0xac and +0xbc (FUN_008ec1f0 + FUN_009fbbe0); dwords +0x6c/+0x70/+0x74/+0x78/+0x7c/+0x80/+0x8c/+0x90; byte +0xcd; array +0x94 with u16 count +0x9a; byte +0xce; array +0x9c with u16 count +0xa2; byte +0xcf; two 16-byte blocks into +0x30 and +0x40 (two float4s); dwords +0xa4 and +0xa8 - total 0x3a bytes of scalars plus the two vectors | FUN_0082E820 (part_00048.c:16485-16598) | VERIFIED-DECOMP |
| WORLD-028 | WorldFog's destructor FUN_00831A90 re-stores &PTR_FUN_01E770D8, releases the refcounted handle at +0xd8 (refcount at handle+4), frees the element arrays at +0x94 (count u16 +0x9a) and +0x9c (count u16 +0xa2) gated on bit 14 and bit 15 of the block words at +0xa0/+0x98, releases the two handles at +0x50 and +0x54, then calls FUN_00926d60 | FUN_00831A90 (part_00048.c:18714-18769) | VERIFIED-DECOMP |
| WORLD-029 | WorldAmbiance owns a WorldFog sub-object and a WorldLightMapDynamicSettings sub-object: the WorldAmbiance constructor FUN_0090F1F0 calls FUN_00832B00 (WorldFog ctor), FUN_008F9020 and FUN_008F8D10 (WorldLightMapDynamicSettings ctors), and the WorldAmbiance destructor body FUN_0090E900 calls FUN_00831A90 (WorldFog dtor); the exact member offsets are NOT visible because these functions are unprototyped `void f(void)` in the corpus and the decompiler does not show the ECX adjustment | FUN_0090F1F0 (part_00055.c:7845-7882) calls; FUN_0090E900 (part_00055.c:7361-7413) calls; who.py 0x01E770D8 -> FUN_00832B00; who.py 0x025921E8 -> FUN_008F8D10 + FUN_008F9020 | VERIFIED-DECOMP |
| WORLD-030 | WorldLightMapDynamicSettings has 38 slots (terminated by 0x00004249 at slot 38); its slot-02 initialiser FUN_008F9BB0 reads 0xc bytes into +0x04/+0x08/+0x0c and then placement-constructs a member at +0x10 (FUN_008ec1f0 + FUN_009fbbe0, class PTR_PTR_027e0744); its slot-03 clone FUN_008F9C20 copies +0x04/+0x08/+0x0c and deep-copies the +0x10 member via FUN_00a275a0 | FUN_008F9BB0 (part_00054.c:18615-18637); FUN_008F9C20 (part_00054.c:18652-18668); dword walk of 0x025921E8 | VERIFIED-DECOMP |
| WORLD-031 | WorldLightMapSettings has 16 slots (the dword after slot 15 is not code, 0x42C00000 at 0x025932F8); slot 02 = FUN_008FB990 runs a reflection visitor pass FUN_009ee1d0(this,FUN_0054deb0,...) then the stream base FUN_01243a70, resizes the array at +0x08 (stride 4, u16 count at +0x0e) through FUN_0040e330 and default-constructs every element with FUN_009fdb00, then reads 0x18 bytes into +0x10/+0x14/+0x18/+0x1c/+0x20/+0x24 | FUN_008FB990 (part_00054.c:20366-20416) | VERIFIED-DECOMP |
| WORLD-032 | WorldParticleSettings has 14 slots (terminated by the ASCII bytes 0x65746157 at slot 14); slot 02 = FUN_008EF700 reads handle +0x08 (class 0x0984415e), byte +0x44, dword +0x0c, three arrays at +0x10 (u16 count +0x16), +0x18 (count +0x1e) and +0x20 (count +0x26, elements read straight from the stream), dwords +0x28/+0x2c/+0x30, five single bits packed into the low five bits of byte +0x45, a 12-byte block into +0x34/+0x38/+0x3c and a dword +0x40 | FUN_008EF700 (part_00054.c:13259-13341) | VERIFIED-DECOMP |
| WORLD-033 | WorldParticleSystem has 14 slots (terminated by ASCII 0x74786554 at slot 14); slot 02 = FUN_009430B0 constructs handle +0x08 (class 0xfbb63e47), array +0x0c (u16 count +0x12, elements class 0x5730d30e), handle +0x14 (class 0x0984415e), then packs two stream bytes into the u16 at +0x30 (bit 0 and bit 1) and reads dwords +0x28 and +0x2c | FUN_009430B0 (part_00057.c:9071-9116) | VERIFIED-DECOMP |
| WORLD-034 | WorldPortalManager has 49 slots (terminated by 0 at slot 49); its constructor FUN_0049A0D0 is only `FUN_006383F0(); *this = &PTR_FUN_01e465f0;` so all state lives in the base and in the derived parts; slot 02 (FUN_0130E160) just tail-calls FUN_01a75160 | FUN_0049A0D0 (part_00007.c:3962-3968); FUN_0130E160 (part_00149.c:1608-1613); dword walk of 0x01E465F0 | VERIFIED-DECOMP |
| WORLD-035 | WorldPortalManager slot 40 (FUN_004A8910) is a nearest-portal query: it reads the filter dword at this+0x04, filter-enable byte at this+0x08 and sub-filter byte at this+0x09, walks the weak-handle array at param_2+0x14 (u16 count at param_2+0x1a) behind a refcounted owner at param_2+0x10, computes squared distance from the camera position at +0x30/+0x34/+0x38 (obtained from FUN_0070e810) and returns the closest handle through the out-parameter | FUN_004A8910 (part_00008.c:4338-4482) | VERIFIED-DECOMP |
| WORLD-036 | WorldEntityGroup has 48 slots (terminated by 0x399D4952 at slot 48); its stream deserialiser FUN_006DF180 (slot 36) reads 0x49 bytes = 18 dwords into +0x08/+0x0c/+0x10/+0x14/+0x18/+0x1c/+0x20/+0x2c/+0x30/+0x34/+0x38/+0x3c/+0x40/+0x44/+0x48/+0x4c/+0x50/+0x54 (note +0x24 and +0x28 are skipped) plus byte +0x6c, then a 4-iteration loop filling +0x58/+0x5c/+0x60/+0x64 (one 16-byte vector), then byte +0x6d and dword +0x68 | FUN_006DF180 (part_00033.c:13833-13902) | VERIFIED-DECOMP |
| WORLD-037 | WorldGateMapMarkerComponent has 45 slots (terminated by 0 at slot 45); its constructor FUN_01053C60 calls base FUN_0124E810, stores &PTR_FUN_02690658, zeroes +0x18 and +0x1c and writes 0x1a into +0x0c; slot 02 FUN_01053C20 reads exactly 8 stream bytes into +0x18/+0x1c and slot 03 FUN_01053CC0 clones exactly those two dwords | FUN_01053C60 (part_00120.c:6732-6741); FUN_01053C20 (part_00120.c:6712-6727); FUN_01053CC0 (part_00120.c:6762-6773) | VERIFIED-DECOMP |
| WORLD-038 | WorldTagRules has 39 slots (terminated by 0 at slot 39) built from two sub-tables; sub-table A slot 02 FUN_0060ECE0 initialises the array at +0x10 (u16 count +0x16, elements 4 bytes built by FUN_009fc0b0(DAT_02071bc3,...)) and slot 03 FUN_00619600 clones it; sub-table B slot 27 FUN_0060F030 is the stream deserialiser and reads array +0x08 (u16 count +0x0e), dword +0x10, placement-constructs members at +0x24 (FUN_0054d250) and +0x34 (FUN_00678470) and four typed handles at +0x14/+0x18/+0x1c/+0x20 (all class hash 0x824a23ba); slot 28 FUN_00619D80 clones all of it | FUN_0060ECE0 (part_00023.c:16365-16381); FUN_00619600 (part_00024.c:7736-7748); FUN_0060F030 (part_00023.c:16525-16561); FUN_00619D80 (part_00024.c:7885-7907) | VERIFIED-DECOMP |
| WORLD-039 | WorldTagRules' constructor is FUN_0061B5E0 (`FUN_005d3840(); *this = &PTR_FUN_01e58af8;` plus one member construction); it is one of only two functions that reference the vtable constant | who.py 0x01E58AF8 -> FUN_00619660 (part_00024.c:7760), FUN_0061B5E0 (part_00024.c:9180) | VERIFIED-DECOMP |
| WORLD-040 | WorldEntityGroup's vtable is installed by FUN_006DEFA0; the other referencing function FUN_006DEFC0 is the scalar-deleting destructor (it re-stores the same constant) | who.py 0x01E64680 -> FUN_006DEFA0 (part_00033.c:13714), FUN_006DEFC0 (part_00033.c:13726) | VERIFIED-DECOMP |
| WORLD-041 | The owner of WorldAmbiance is FUN_006ECEE0, whose constructor stores &PTR_FUN_01E64CE0 and then calls the WorldAmbiance constructor FUN_0090F1F0, continuing to write fields from +0xbe0 upward; FUN_006ECEE0 is itself called from FUN_006F0BA0 and FUN_007338D0, and the plain forwarder FUN_00910170 also calls FUN_0090F1F0 | `who.py` 0x025940D4 -> FUN_0090F1F0 (part_00055.c:7851); FUN_0090F1F0 (part_00055.c:7845-7882); FUN_006ECEE0 (part_00034.c:9294-9372); `gamedb.py callers 006ecee0` -> FUN_006F0BA0, FUN_007338D0; FUN_00910170 (part_00055.c:8603-8608) | VERIFIED-DECOMP |
| WORLD-042 | The WorldAmbiance constructor FUN_0090F1F0 seeds fields that the wave-1 deserialiser also writes, fixing their widths and defaults (offsets recomputed from the `in_ECX[n]` = 4-byte indexing): +0x04 = 0, +0x08/+0x0c = empty sentinel, +0x7d0 = 0, +0x8d0/+0x8d4/+0x8d8 = 0, +0x9e0 = 0x40a00000 (5.0f), +0x9e4 = 0x40800000 (4.0f), +0x9e8 = 0x42200000 (40.0f), +0x9ec/+0x9f0 = empty sentinel, +0xb00 = 0x3c23d70a (0.01f), +0xb04 = 0x3f800000 (1.0f), +0xb08 u8 = 0x44, +0xb09 u16 = 0x494c, +0xb0b u8 = 0xff, +0xb0c u8 = 0, +0xb10 dword = 0, +0xb14 u8 = 1, +0xb15 u16 = 0x0101 | FUN_0090F1F0 (part_00055.c:7845-7882); cross-checked against FUN_0090E540 (part_00055.c:7263-7320) which reads the same +0x8d0/+0x9e0/+0x9ec/+0xb10 group | VERIFIED-DECOMP |
| WORLD-043 | The WorldAmbiance destructor body FUN_0090E900 releases the refcounted handles at +0x9ec and +0x9f0 (refcount at handle+8) and at +0x08 and +0x0c, mirroring exactly the four handles written by the deserialiser, then calls FUN_009ee2a0 | FUN_0090E900 (part_00055.c:7361-7413); wave-1 FUN_0090E540 (part_00055.c:7263-7320) | VERIFIED-DECOMP |
| WORLD-044 | WorldAreaParticleData's constructor is FUN_0090ECD0: `param_1[1]=0; *param_1=&PTR_FUN_02593f20;` i.e. the object is (vptr, +0x04 = 0) at construction; it has 0 callers in the corpus because it is inlined into the owners | `who.py` 0x02593F20 -> FUN_0090DFF0 (part_00055.c:6966 destructor), FUN_0090ECD0 (part_00055.c:7582); FUN_0090ECD0 (part_00055.c:7578-7584); `gamedb.py callers 0090ecd0` = 0 | VERIFIED-DECOMP |
| WORLD-045 | WorldDataLayerManager's constructor is FUN_00607B30: it stores &PTR_FUN_01E57918, and alongside the 0x14-stride array of WORLD-014 it initialises two intrusive list headers whose own vptrs are 0x01E4F5EC (at +0x34) and 0x01E52FC0 (at +0x48), a 4-byte-element array at +0x1c (u16 count at +0x22, capacity 0x21, first element set to this+0x08), byte +0x18, and the u16 0xffff sentinel at +0x32; it is called only by FUN_00607D10 | FUN_00607B30 (part_00023.c:9409-9465); `gamedb.py callers 00607b30` -> FUN_00607D10 | VERIFIED-DECOMP |
| WORLD-018 | FUN_0090EF50 is the slot-0 destructor of the vtable at 0x02593FB0 (registry name VisualTargetingComponent, id 5153C455): it re-stores &PTR_FUN_02593fb0, releases the shared ptr at +0x98, then calls FUN_00876870 and frees only when bit 0 of the argument is set; it is NOT part of WorldAreaParticleData's own table (see WORLD-020) | FUN_0090EF50 (part_00055.c:7706-7729); `who.py 0x02593FB0` -> FUN_0090EF50 (part_00055.c:7715) | VERIFIED-DECOMP |
| WORLD-017 | WorldAreaParticleData FUN_00910620 unbinds: releases the shared ptr +0x98, then if (*(this+0x08)+0x5c) has a non-null +0x934 it calls FUN_01432710 on that object's +0x14, and finally re-resolves +0x94 from +0x98 (0 when the shared ptr is empty) | FUN_00910620 (part_00055.c:8870-8905) | VERIFIED-DECOMP |
| WORLD-016 | WorldAreaParticleData FUN_00910590 gates on a non-null +0x08, lazily resolves and caches a handle in +0x94 from the shared ptr at +0x98, and only when the values at +0x68 and +0x6c are both 0.0 and byte +0x89 is 0 does it write 0 to +0x74; otherwise it calls FUN_0090F750 | FUN_00910590 (part_00055.c:8832-8865) | VERIFIED-DECOMP |
| WORLD-015 | WorldAreaParticleData FUN_0090EE30 reads 0x3a bytes into +0x50/+0x54/+0x58, +0x5c/+0x60/+0x64, +0x68, +0x6c, bytes +0x88/+0x89, +0x70, +0x78, +0x7c, bytes +0x8a/+0x8b/+0x8c/+0x8d, +0x80, +0x84 after chaining FUN_0087bc30 | FUN_0090EE30 (part_00055.c:7657-7701) | VERIFIED-DECOMP |
| WORLD-014 | WorldDataLayerManager stores its layer list as one array at +0x08 with element stride 0x14 and u16 count at +0x0e; each element is in-place constructed by FUN_009fbbe0(PTR_PTR_027789e0) and owns a refcounted pointer at element+0x08 which the teardown releases before freeing the array | FUN_005F8410 (part_00022.c:13446-13465) write side; FUN_005F8470 (part_00022.c:13470-13496) release/free side | VERIFIED-DECOMP |
| WORLD-013 | WorldAmbianceManager FUN_0043BDD0 and FUN_0043BEB0 iterate a component list and dispatch spatially: they compare the u16 grid coordinates at component+0x2c and +0x2e against the caller's and call manager virtual slot +0x48 when the direction test passes, FUN_014435b0 otherwise; FUN_0043BDD0 additionally requires bits 0x10 and 8 of the u16 at +0x1c | FUN_0043BDD0 (part_00003.c:7799-7833); FUN_0043BEB0 (part_00003.c:7838-7869) | VERIFIED-DECOMP |
| WORLD-012 | WorldAmbianceManager clone FUN_0044AC20 copies +0x10, +0x2c, array +0x30/+0x36, array +0x38/+0x3e, array +0x40/+0x46, dwords +0x48/+0x4c/+0x50/+0x54, +0x58, +0x5c, bytes +0xb0 and +0xb3, and deep-copies the +0x60 sub-object through FUN_00735130 - this is the definitive field list of the class | FUN_0044AC20 (part_00003.c:17840-17881) | VERIFIED-DECOMP |
| WORLD-011 | WorldAmbianceManager deserializer FUN_004341D0 writes byte +0xb0, dword +0x10, dword +0x2c, builds array +0x38 (element stride 4, u16 count +0x3e) and array +0x40 (element stride 8, u16 count +0x46), and default-constructs the sub-object at +0x60 via FUN_00735130+FUN_009fbbe0 | FUN_004341D0 (part_00003.c:901-938) | VERIFIED-DECOMP |
| WORLD-010 | The slot[03] clone of the event classes is reflection-based, not field-wise: FUN_00a38120(classtable, src) followed by a single copy call FUN_00743070 | FUN_00426F90 (part_00002.c:3659-3667); same pair in FUN_00427080 (part_00002.c:3723-3735) and FUN_00427120 (part_00002.c:3767-3775) | VERIFIED-DECOMP |
| WORLD-009 | WorldAmbianceEventSeed/WorldAmbianceFogModifierEvent slot[02] deserializer FUN_00426FC0 chains base FUN_0064d790 then reads exactly 9 bytes: +0x08 dword, +0x0c dword, +0x10 byte | FUN_00426FC0 (part_00002.c:3672-3688) | VERIFIED-DECOMP |
| WORLD-008 | FUN_0043B6A0 is the copy-construct slot shared by WorldAmbianceEventSeed slot[21] and WorldAmbianceFogModifierEvent slot[08]; it unconditionally writes vtable 0x01E41010, i.e. it always produces a WorldAmbianceFogModifierEvent, and copies +0x04/+0x08/+0x0c/+0x10 from the source | FUN_0043B6A0 (part_00003.c:7389-7432); vt.py vtable 0x01E40FDC slot 21 and vtable 0x01E41010 slot 08 both resolve to 0x0043B6A0 | VERIFIED-DECOMP |
| WORLD-007 | WorldAmbianceFogModifierEvent instances are 0x14 bytes: +0x00 vptr=0x01E41010, +0x04 refcounted owner pointer (the constructor LOCK-increments owner+4 and LOCK-decrements the previous one), +0x08 dword default 0x40a00000, +0x0c dword default 0x3f800000, +0x10 u8 default 0 | FUN_0043B6A0 (part_00003.c:7389-7432) | VERIFIED-DECOMP |
| WORLD-006 | WorldAmbiance FUN_009110B0 walks the cached table[+0x20] rows (u16 count +0x26) with per-row u16 counts at rowtable[+0x28]+6 and clears/repopulates the 0x400-byte buffers pointed from +0x30 (u16 count +0x36, element stride 0xc), gated on bit 2 of byte +0x60 | FUN_009110B0 (part_00055.c:9315-9427) | VERIFIED-DECOMP |
| WORLD-005 | WorldAmbiance FUN_00911CE0 resolves a 4xu16 key against table[+0x20] (u16 count +0x26, cap +0x24 & 0x3fff) and inserts the key when absent, growing by +4 or 1.25x; the per-key output list is table[+0x28] element i, whose u16 length lives at element+6 and whose pairs live at element+0 | FUN_00911CE0 (part_00055.c:9918-10130) | VERIFIED-DECOMP |
| WORLD-004 | WorldAmbiance FUN_00911940 interns a u32 key: linear scan of keys[+0x48] with u16 count +0x4e and cap (+0x4c & 0x3fff), grows by +4 or 1.25x, then appends a 0x10-byte record at +0x50 (u16 count +0x56, cap +0x54) and returns the record pointer, so the value indexes a parallel 16-byte record array | FUN_00911940 (part_00055.c:9703-9765) | VERIFIED-DECOMP |
| WORLD-003 | WorldAmbiance vtable slot [07] = FUN_00910180 is the destructor: it releases the refcounted handles at this+0x08, +0x0c, +0x9ec, +0x9f0 and invokes the release vtable slot +0x1c of +0x10, +0x7e0, +0x8e0, +0x9f4, resetting each pointer to the empty sentinel DAT_04dd5f8c, then calls FUN_009f2eb0 | FUN_00910180 (part_00055.c:8613-8684) | VERIFIED-DECOMP |
| WORLD-002 | WorldAmbiance vtable slot [02] = FUN_0090E540 is the stream deserializer: it chains FUN_01243a70 then reads a bounded stream whose cursor is at param+0x14 and whose end is at param+0x18, consuming 0x24 bytes into the object | FUN_0090E540 (part_00055.c:7263-7320) | VERIFIED-DECOMP |
| WORLD-001 | CORRECTED (wave 3). `vt.py`'s slot count is the length of the contiguous run of dwords that land in `.text`; it stops at the first non-code dword and knows nothing about class boundaries, so a count is only trustworthy when the run is terminated by data. Proven for both cases: WorldAmbiance 0x025940D4 runs 54 code dwords and is terminated at 0x025941AC by the ASCII string `GlitchDefinition`, so 54 IS its true length and the triple at [32]/[34]/[35] is a secondary sub-table inside the same array; WorldAreaParticleData 0x02593F20 runs 86 code dwords to 0x02594074 (terminated at 0x02594078 by `GlowTexture`) but that run contains two more vtable heads, so only [0..24] are its own | raw dword dump of 0x025940D4-8 .. 0x025941BC (`py -c` over vt.PE): slot 53 = 0x0090EFB0 at 0x025941A8, 0x025941AC = 0x74696C47 `Glit`; dump of 0x02593F18..0x02594084: slot 85 = 0x006C7780, 0x02594078 = 0x776F6C47 `Glow` | VERIFIED-DECOMP |
| WORLD-019 | Rule for splitting a vt.py run: split at any address A inside the run for which (a) `vt_class_map.txt` lists A with a non-zero class id AND (b) some function stores `&PTR_FUN_<A>` as `*this` (that store is what `who.py` finds). Registry entries with id=00000000 and no store site are not vtable heads: 0x02594064 and 0x025941A0 both have id 0 and 0 references, while 0x02593F84 is stored by FUN_0090E230 and 0x02593FB0 by FUN_0090EF50 | `vt_class_map.txt` lines for 0x02593F84 (BE81DF9F SelfOverlaySettings), 0x02593FB0 (5153C455 VisualTargetingComponent), 0x02594064 and 0x025941A0 (id 00000000, name=?); FUN_0090E230 (part_00055.c:7102-7113) `*in_ECX = &PTR_FUN_02593f84`; `who.py 0x025941A0`/`0x02594064` -> 0 references | VERIFIED-DECOMP |
| WORLD-020 | Therefore WorldAreaParticleData's own vtable is 25 slots [0..24] (0x02593F20..0x02593F80); slots 25+ belong to the tables at 0x02593F84 (SelfOverlaySettings) and 0x02593FB0 (VisualTargetingComponent). CORRECTION to WORLD-015/016/017: the functions there are dispatched through the 0x02593FB0 table, so their field offsets are correct but the class attribution is not WorldAreaParticleData's own table | dword dump of 0x02593F20: slot 24 = 0x0090CBB0 at 0x02593F80, slot 25 = 0x0090E230 (SelfOverlaySettings dtor) at 0x02593F84; WORLD-019 | VERIFIED-DECOMP |
| WORLD-046 | WorldToScreen has **17** slots, proven by the next-head rule: the head 0x01E4D9B8 (FloatToInteger) is referenced as `PTR_FUN_01e4d9b8` and both its slot-0 dtor `FUN_0052D250` and its ctor `FUN_00532DB0` store it; the dword at slot 17 of WorldToScreen (0x01E4D9B4) is zero, so the table is 17 slots plus 4 bytes of padding before that head | `vt.py --class WorldToScreen` slots=17; `who.py 0x01E4D9B8` -> FUN_0052D250 (part_00013.c:17484), FUN_00532DB0 (part_00014.c:4355); dword dump of 0x01E4D970..0x01E4D9C0 | VERIFIED-DECOMP |
| WORLD-047 | WorldToScreen's layout is +0x00 vptr 0x01E4D970, +0x04 a 0x0c-byte base constructed by FUN_0061F760 (which installs vtable 0x01E59220 and clears +0x04/+0x08), +0x0c member A (8 bytes, ctor FUN_00777650, vtable 0x01E6C60C), +0x14 member B (12 bytes, ctor FUN_00777590, vtable 0x01E6C570) whose own +4 (outer +0x18) is overwritten with the owner pointer; total 0x20 bytes, which equals the class record's instance size | disasm of FUN_00532D50 (0x00532d50-0x00532d79: call 0x61f760, lea ecx,[esi+0xc]/call 0x777650, lea ecx,[esi+0x14]/call 0x777590, mov [esi+0x18],esi); FUN_0061F760; FUN_00777650 (part_00040.c:14688-14697); FUN_00777590 (part_00040.c:14632-14642); record 0x02765B78 +0x18 = 0x20 | VERIFIED-DECOMP |
| WORLD-048 | Vtable slot [05] of every class in this family is a 7-byte stub `mov eax,[global] ; ret` that returns the class descriptor record, and the record layout is: +0x14 = 32-bit class id (identical to the registry id), +0x18 = instance size, +0x30 = constructor pointer. Independently confirmed by the factory FUN_00a38120, which reads +0x18 as the allocation size and calls [record+0x30] with the new object | stubs at 0x0052D1A0 (->0x02763950), 0x012B4160 (->0x02916214), 0x014AA990 (->0x02981200), 0x0162B4F0 (->0x029BA780), 0x018A5E50 (->0x02A1FF48), 0x0191D690 (->0x02A36680), 0x0197BA20 (->0x02A47428), 0x0123A9E0 (->0x028FCCC8), 0x0096A9F0 (->0x027EEF8C); record 0x02765B78 = {+0x14 0x88E15F23, +0x18 0x20, +0x30 0x00532D50}; FUN_00a38120 (part_00067.c:14768-14781) | VERIFIED-DECOMP |
| WORLD-049 | WorldToScreen slot [02] `FUN_0052D160` is its stream reader and consumes one record per member at +0x0c and +0x14 through FUN_009fba00, keyed by the member descriptors 0x02763948 and 0x0276394c; FUN_009fba00 itself needs 8 stream bytes, takes two u32s from the cursor, advances the cursor by 12 bytes, resolves the pair with FUN_004069d0 and then dispatches slot [02] of the resolved object; so the serialized form of a WorldToScreen is two 12-byte member records | disasm 0x0052d160-0x0052d181 (`lea ecx,[esi+0xc]; mov ecx,edi; call 0x9fba00`); FUN_009fba00 (part_00065.c:7528-7562: `+8U` guard, `[ecx+0x14] += 12`, `(**(code**)(*param_1+8))()`) | VERIFIED-DECOMP |
| WORLD-050 | The eight World value/space operator classes share one 0x60-byte descriptor block starting at 0x02765AB8 (WorldToLocalTransform's record sits at 0x027EF978 instead) with +0x10 = 0x2ED0C5D7, +0x2C = 0x7FFF7FFF, +0x4C = 0x014E52F0, +0x50 = 0x00A27040, +0x58 = 4, and their instance sizes are VectorToFloat 0x44, FloatToVector 0x38, WorldToScreen 0x20, IntegerToFloat 0x20, FloatToInteger 0x20, WorldToParentPosition 0x28, WorldToParentRotation 0x28, WorldToLocalTransform 0x20 - in every case the size equals the end offset of the last member object the ctor constructs (e.g. WorldToScreen: member B at +0x14 is 12 bytes, so 0x20; WorldUpgradeValueSettings: RuleTree at +0x18 is 0x1c bytes, so 0x34) | record dump of 0x02765AB8/0x02765B18/0x02765B78/0x02765BD8/0x02765C38/0x02765E78/0x02765ED8/0x027EF978 via slot [05] of each vtable; ctors 0x00532CB0, 0x00532D00, 0x00532D50, 0x00532D80, 0x00532DB0, 0x00532F20, 0x00532F60, 0x0096CAF0 | VERIFIED-DECOMP |
| WORLD-051 | WorldUpgradeValueSettings has 19 slots at 0x026AF238 (not the 32 that vt.py walks: slots 19..26 are the table at 0x026AF284 and slots 27..31 are the UTF-16 string `SelectAmmo`); its ctor FUN_012FACC0 gives size 0x34 with +0x04 base 0x01A66D00, +0x08/+0x0c refcounted handles defaulted to the empty sentinel DAT_04dd5f8c, +0x10 a u16-count vector of 4-byte elements (count +0x16) and +0x18 an embedded WorldUpgradeRuleTree; the stream reader FUN_012D7070 needs 0x12 bytes, reads +0x08 and +0x0c with FUN_009f55c0 (9 bytes each) and refills the vector element by element | disasm FUN_012FACC0 (0x012facc0-0x012facee); FUN_012D7070 (part_00147.c:7865-7903); FUN_012E9760 (part_00148.c:1656-1682) clone copies +0x18 with FUN_00a27530; record 0x0291A4C0 +0x18 = 0x34; head 0x026AF284 referenced by FUN_012E9950/FUN_012F3CA0/FUN_012FAD00 | VERIFIED-DECOMP |
| WORLD-052 | WorldUpgradeTypeLevelSettings has 19 slots at 0x0270B658 (next head 0x0270B6A4, whose slot 0 is 0x0199AC60) and size 0x3c: +0x04 base 0x01A66D00, +0x08/+0x0c empty-handle sentinels, two u16-count vectors at +0x10 (count +0x16) and +0x14 (count +0x1e), and an embedded RuleTree at +0x20; slot [02] FUN_0198F590 reads the same two attribute hashes 0xfbb63e47 and 0x3306cd8e as ValueSettings and then both vectors | disasm FUN_0199BDA0; FUN_0198F590 (part_00222.c:3485-3535); head 0x0270B6A4 referenced by FUN_01996ED0/FUN_0199AC30/FUN_0199BDE0; record 0x02A4A308 +0x18 = 0x3c | VERIFIED-DECOMP |
| WORLD-053 | WorldUpgradeInventorySettings has 19 slots at 0x02706B00, terminated by a zero dword at slot 19 (0x02706B4C), and size 0x2c: +0x04 base 0x01A66D00, +0x08 a u16-count vector of 4-byte elements (flags +0x0c, count +0x0e) and +0x10 an embedded RuleTree constructed by the RuleTree variant ctor FUN_0165EA20; its stream reader FUN_019328F0 only refills the +0x08 vector | disasm FUN_01941340 (0x01941340-0x01941363, `lea ecx,[esi+0x10]; jmp 0x165ea20`); FUN_019328F0 (part_00218.c:6994-7027); dword walk of 0x02706B00 (slot 19 = 0); record 0x02A3B028 +0x18 = 0x2c | VERIFIED-DECOMP |
| WORLD-054 | WorldUpgradeRuleSettings has 19 slots at 0x026FF628 (next head 0x026FF674, slot 0 = 0x018AEF20) and size 0x10: +0x04 base 0x01A66D00, +0x08 a plain dword, +0x0c an owned object pointer; the dtor 0x018BCC90 releases only +0x0c (calls its slot 0, then FUN_0080ac30), and the stream reader FUN_018AEE40 reads exactly one dword into +0x08 and one attribute handle into +0x0c, which fixes the two field kinds | disasm FUN_018AEED0; FUN_018BCC90 (part_00213.c:7503-7523); FUN_018AEE40 (part_00212.c:6085-6108); head 0x026FF674 referenced by FUN_018AEEF0/FUN_018AEF20/FUN_018AF020/FUN_018BCE20; record 0x02A23520 +0x18 = 0x10 | VERIFIED-DECOMP |
| WORLD-055 | WorldUpgradeRuleTree has 8 slots at 0x026DEA2C, terminated by the UTF-16 literal `PRESET_RESTORE_CONTROLS` at 0x026DEA4C, and size 0x1c: +0x04 dword 0, +0x08 a shared 4-byte-element array (ptr, u16 flags +0x0c, u16 count +0x0e), +0x10 dword 1, +0x14 an inline vector of **0x10-byte** elements (ptr, u16 flags +0x18, u16 count +0x1a); it has two constructors, FUN_0165ECD0 (the class ctor named by the record) and FUN_0165EA20 (used when the tree is an embedded member) | disasm FUN_0165ECD0 (0x0165ecd0-0x0165ed01) and FUN_0165EA20; FUN_0165D010 dtor body (`count(+0x1a)*0x10` free at +0x14 via FUN_0108d7c0, refcounted release of +0x08); FUN_01648AD0 clone; bytes at 0x026DEA4C = `P.R.E.S.E.T._.R.E.S.T.O.R.E._.C.O.N.T.R.O.L.S.`; record 0x029BD010 +0x18 = 0x1c | VERIFIED-DECOMP |
| WORLD-056 | WorldUpgradeSettingsEffectiveCondition has 10 slots at 0x026CBA34, terminated by a zero dword at slot 10 (0x026CBA5C) with the next registry vtable 4 bytes later at 0x026CBA60, and size 0x0c: +0x04 a u16-count vector {ptr +0x04, u16 flags +0x08, u16 count +0x0a} of 4-byte elements, so the whole class is one condition list; its stream reader FUN_014C04B0 resizes that vector with FUN_0105ddb0 and reads each element with FUN_009f54f0 under attribute hash 0x1ebe2539 | dword walk of 0x026CBA34 (slot 10 = 0); disasm FUN_014D6610 (`lea ecx,[esi+4]; call 0xa062a0`); FUN_014C04B0 (part_00170.c:5094-5110); record 0x02986580 +0x18 = 0x0c | VERIFIED-DECOMP |
| WORLD-057 | WorldUpgradeMapMarker has 27 slots at 0x026A65F8, terminated by the UTF-16 literal `Observer` at 0x026A6664 (next registry vtable FOVCondition at 0x026A6670), and size 0x7c: a 0x74-byte base built by FUN_0116EDA0 plus one u16-count vector at +0x74 (flags +0x78, count +0x7a) whose elements are read by FUN_01256B50 with FUN_009f54f0 under attribute hash 0x0984415e after chaining the base reader FUN_01158B20 | dword walk of 0x026A65F8 (slot 26 = 0x00422EB0, then `O.b.s.e.r.v.e.r`); disasm FUN_01265EE0 (`lea ecx,[esi+0x74]; call 0xa062a0`); FUN_01256B50 (part_00141.c:10849-10865); record 0x02900918 +0x18 = 0x7c | VERIFIED-DECOMP |
| WORLD-058 | The seven WorldUpgrade* class descriptors are all registered from ONE stack table built by FUN_01a66ea0 (part_00232.c:4183-13888): it holds descriptor pointers including 0x02A36680 (InventorySettings, index 0x1033), 0x028FCCC8 (MapMarker, 0x1035), 0x02A1FF48 (RuleSettings, 0x1036), 0x029BA780 (RuleTree, 0x1039), 0x02981200 (SettingsEffectiveCondition, 0x103c), 0x02A47428 (TypeLevelSettings, 0x1041) and 0x02916214 (ValueSettings, 0x1044), and the function registers 4172 of them with FUN_00a3f4c0 plus 510 pointer-to-pointer entries with FUN_00a3f420; the WorldToScreen-family record 0x02763950 is instead an entry of the DIFFERENT registration array built by FUN_0058aac0 (part_00017.c:23706) | function scan for every `PTR_PTR_<descriptor>` symbol in the corpus; FUN_01a66ea0 (part_00232.c:13340-13357 and tail 13876-13887); FUN_00a3f4c0 (part_00068.c:2942-3104), FUN_00a3f420 (part_00068.c:2895-2927) | VERIFIED-DECOMP |
| WORLD-059 | Answer to seed question 3 for the class side: none of the seven WorldUpgrade* classes stores an entity, area or world pointer - their whole field set is scalars, refcounted handles, u16-count element vectors and one embedded RuleTree, they hold no back-pointer, and they are instantiated only through the reflection factory (each has exactly two corpus references: its ctor and its dtor body, so 0 static ctor callers). Attachment is therefore by *reference from an owning serialized object*, not by the upgrade object pointing at an entity; which owner holds them is still unproven | ctor/dtor disassembly for all seven (WORLD-051..057); `who.py --class` for each of the seven returns exactly 2 references (ctor + dtor body), e.g. `vt.py --class WorldUpgradeRuleSettings` and `vt.py --class WorldUpgradeValueSettings`; FIELD survey: no field is used as `[[this+n]+0x??]` chain into a world object except the deliberate slot-dispatch in the reset methods | VERIFIED-DECOMP (attachment direction: UNVERIFIED) |
| WORLD-060 | Slots [16], [17] and [18] of WorldUpgradeValueSettings, WorldUpgradeInventorySettings and WorldUpgradeTypeLevelSettings are 6-10 byte this-adjusting forwarders `add ecx,<off> ; jmp <target>` into the embedded WorldUpgradeRuleTree, and the `<off>` used equals the RuleTree offset proven by each ctor: +0x18 for ValueSettings, +0x10 for InventorySettings, +0x20 for TypeLevelSettings. The three shared targets are 0x0162B500, 0x0165F6F0 and 0x0165A070, so these outer classes delegate three tree operations instead of reimplementing them | disasm 0x012B4170 (`add ecx,0x18; jmp 0x0162b500`), 0x012B4180 (`add ecx,0x18; jmp 0x0165f6f0`), 0x012B4190 (`add ecx,0x18; jmp 0x0165a070`), 0x0191D6A0/6B0/6C0 (add ecx,0x10), 0x0197BA30 (add ecx,0x20); cross-checked against the ctors in WORLD-051/052/053 | VERIFIED-DECOMP |
| WORLD-061 | A WorldUpgradeRuleTree 0x10-byte element carries a kind tag at +0x08 (values 1 and 2 are the only ones handled) and an argument at +0x0c; the tree's clear operation FUN_0165A070 walks `count(+0x1a)` elements at +0x14 and, per element, calls FUN_0163AEE0 for kind 1 and FUN_0163AF70 for kind 2, then - only when its argument is 0 - frees the element block (if bit 14 of +0x18 is clear) and writes 0 to the count at +0x1a. That clear operation is the function exposed at outer slot [18] (WORLD-060) | FUN_0165A070 (part_00187.c:3138-3163), reached from 0x012B4190 / 0x0191D6C0 / 0x0197BA40; FUN_0165D010 for the bit-14 ownership flag | VERIFIED-DECOMP |
| WORLD-062 | WorldUpgradeRuleSettings slot [16] `FUN_012B3700` is not a member offset thunk but a child forwarder: if `[this+0x0c]` is non-null it takes that child's vptr and tail-jumps to its vtable slot 10 (`jmp [eax+0x28]`); this independently confirms that +0x0c is a polymorphic owned child object (WORLD-054) | disasm 0x012B3700 (`cmp dword [ecx+0xc],0; je; mov ecx,[ecx+0xc]; mov eax,[ecx]; mov edx,[eax+0x28]; jmp edx`); FUN_018BCC90 release of the same field | VERIFIED-DECOMP |
| | | | |

## Data layouts (evidence only)
| type | offset | field | size | write site | read site | grade |
|---|---|--:|---|---|---|---|
| `WorldAmbianceFogModifierEvent` | +0x00 | vptr = 0x01E41010 | 4 | `FUN_0043B6A0` | (virtual dispatch) | VERIFIED-DECOMP |
| `WorldAmbianceFogModifierEvent` | +0x04 | refcounted owner ptr (refcount at owner+4) | 4 | `FUN_0043B6A0` | `FUN_0043B6A0` | VERIFIED-DECOMP |
| `WorldAmbianceFogModifierEvent` | +0x08 | dword, ctor default 0x40a00000 (5.0f) | 4 | `FUN_0043B6A0`, `FUN_00426FC0` | `FUN_0043B6A0` | VERIFIED-DECOMP |
| `WorldAmbianceFogModifierEvent` | +0x0c | dword, ctor default 0x3f800000 (1.0f) | 4 | `FUN_0043B6A0`, `FUN_00426FC0` | `FUN_0043B6A0` | VERIFIED-DECOMP |
| `WorldAmbianceFogModifierEvent` | +0x10 | u8, ctor default 0 | 1 | `FUN_0043B6A0`, `FUN_00426FC0` | `FUN_0043B6A0` | VERIFIED-DECOMP |
| `WorldAmbiance` | +0x08 | refcounted handle (class 0xa0660520) | 4 | `FUN_0090E540` | `FUN_00910180` | VERIFIED-DECOMP |
| `WorldAmbiance` | +0x0c | refcounted handle (class 0x24d32cf8) | 4 | `FUN_0090E540` | `FUN_00910180` | VERIFIED-DECOMP |
| `WorldAmbiance` | +0x20 | key table, 8-byte entries of 4xu16 | ptr | `FUN_00911CE0` | `FUN_00911CE0`, `FUN_009110B0` | VERIFIED-DECOMP |
| `WorldAmbiance` | +0x24 | key-table capacity, `& 0x3fff` | 4 | (grow path) | `FUN_00911CE0` | VERIFIED-DECOMP |
| `WorldAmbiance` | +0x26 | u16 key-table count | 2 | `FUN_00911CE0` | `FUN_00911CE0`, `FUN_009110B0` | VERIFIED-DECOMP |
| `WorldAmbiance` | +0x28 | per-key output table, 8-byte header {ptr, u16 n, u16 pad} | ptr | `FUN_00911CE0` | `FUN_009110B0` | VERIFIED-DECOMP |
| `WorldAmbiance` | +0x30 | 0x400-byte buffers, stride 0xc | ptr | `FUN_009110B0` (clear) | `FUN_009110B0` | VERIFIED-DECOMP |
| `WorldAmbiance` | +0x36 | u16 count of +0x30 buffers | 2 | `FUN_009110B0` | `FUN_009110B0`, `FUN_0044AC20` (manager clone of same layout) | VERIFIED-DECOMP |
| `WorldAmbiance` | +0x48 | u32 interned-key array | ptr | `FUN_00911940` | `FUN_00911940` | VERIFIED-DECOMP |
| `WorldAmbiance` | +0x4c | capacity (`& 0x3fff`) | 4 | `FUN_00911940` | `FUN_00911940` | VERIFIED-DECOMP |
| `WorldAmbiance` | +0x4e | u16 count | 2 | `FUN_00911940` | `FUN_00911940` | VERIFIED-DECOMP |
| `WorldAmbiance` | +0x50 | 0x10-byte record array | ptr | `FUN_00911940` | `FUN_00911940` | VERIFIED-DECOMP |
| `WorldAmbiance` | +0x54/+0x56 | cap / u16 count of the +0x50 array | 4/2 | `FUN_00911940` | `FUN_00911940` | VERIFIED-DECOMP |
| `WorldAmbiance` | +0x60 | flags byte; bit 1 (value 2) = "tables valid" | 1 | `FUN_009110B0`, `FUN_00911CE0` | `FUN_009110B0`, `FUN_00911CE0` | VERIFIED-DECOMP |
| `WorldAmbiance` | +0xb10..+0xb16 | 7 single bytes from the stream (only +0xb10..+0xb16 seen) | 1 each | `FUN_0090E540` | not yet located | VERIFIED-DECOMP (write only) |
| `WorldAmbiance` | +0x8d0/+0x8d4/+0x8d8 | three consecutive dwords | 12 | `FUN_0090E540` | not yet located | VERIFIED-DECOMP (write only) |
| `WorldAmbiance` | +0x9e0, +0x9e4, +0x9e8 | dwords | 4 each | `FUN_0090E540` | not yet located | VERIFIED-DECOMP (write only) |
| `WorldAmbianceManager` | +0x10 | dword | 4 | `FUN_004341D0` | `FUN_0044AC20` | VERIFIED-DECOMP |
| `WorldAmbianceManager` | +0x1c | u16 flag word (bits 0x10, 8, 4, 0x40, 0x80, 0x100, 0x200, 0x800) | 2 | `FUN_0042D410` | `FUN_0042D410`, `FUN_0043BDD0` | VERIFIED-DECOMP |
| `WorldAmbianceManager` | +0x2c | dword | 4 | `FUN_004341D0` | `FUN_0044AC20` | VERIFIED-DECOMP |
| `WorldAmbianceManager` | +0x30/+0x36 | array stride 4 / u16 count | ptr/2 | `FUN_0044AC20`, `FUN_0043B7A0` | `FUN_0043B7A0` | VERIFIED-DECOMP |
| `WorldAmbianceManager` | +0x38/+0x3e | array stride 4 / u16 count | ptr/2 | `FUN_004341D0` | `FUN_0044AC20` | VERIFIED-DECOMP |
| `WorldAmbianceManager` | +0x40/+0x46 | array stride 8 / u16 count | ptr/2 | `FUN_004341D0` | `FUN_0044AC20` | VERIFIED-DECOMP |
| `WorldAmbianceManager` | +0x48..+0x5c | 6 dwords (copied verbatim) | 4 each | `FUN_0044AC20` | `FUN_0044AC20` | VERIFIED-DECOMP |
| `WorldAmbianceManager` | +0xb0 / +0xb3 | u8 flags | 1 | `FUN_004341D0`, `FUN_0044AC20` | `FUN_0044AC20` | VERIFIED-DECOMP |
| `WorldAmbianceManager` | +0xdc, +0xe8 | two objects destroyed by FUN_0078c570 | ? | `FUN_0043B7A0` | `FUN_0043B7A0` | VERIFIED-DECOMP |
| `WorldDataLayerManager` | +0x08 | array of 0x14-byte elements | ptr | `FUN_005F8410` | `FUN_005F8470` | VERIFIED-DECOMP |
| `WorldDataLayerManager` | +0x0e | u16 element count | 2 | `FUN_005F8410` | `FUN_005F8470` | VERIFIED-DECOMP |
| `WorldDataLayerManager` element | +0x08 | refcounted ptr (released on teardown) | 4 | `FUN_005F8410` (in-place ctor) | `FUN_005F8470` | VERIFIED-DECOMP |
| `WorldAreaParticleData` | +0x08 | dword; non-null gates `FUN_00910590`; `+0x5c` deref'd then `+0x934` | 4 | `FUN_0090ECF0` | `FUN_00910590`, `FUN_00910620` | VERIFIED-DECOMP |
| `WorldAreaParticleData` | +0x50..+0x8d | particle parameter block (see WORLD-015) | 0x3e | `FUN_0090EE30` | `FUN_0090F5F0` (clone) | VERIFIED-DECOMP |
| `WorldAreaParticleData` | +0x94 | cached handle (re-resolved from +0x98) | 4 | `FUN_00910590`, `FUN_00910620` | `FUN_00910590` | VERIFIED-DECOMP |
| `WorldAreaParticleData` | +0x98 | shared ptr to the effect resource | 4 | `FUN_00910620` (release) | `FUN_00910590`, `FUN_00910620` | VERIFIED-DECOMP (via 0x02593FB0 table, see WORLD-020) |
| `WorldAmbiance` | +0x8d0/+0x8d4/+0x8d8 | three dwords, ctor default 0 | 12 | `FUN_0090F1F0` (ctor), `FUN_0090E540` | not yet located | VERIFIED-DECOMP |
| `WorldAmbiance` | +0x9e0 | dword 0x40a00000 (5.0f in the ctor) | 4 | `FUN_0090F1F0`, `FUN_0090E540` | not yet located | VERIFIED-DECOMP |
| `WorldAmbiance` | +0x9e4 / +0x9e8 | dwords 0x40800000 (4.0f) / 0x42200000 (40.0f) | 8 | `FUN_0090F1F0` | not yet located | VERIFIED-DECOMP |
| `WorldAmbiance` | +0xb00 / +0xb04 | dwords 0x3c23d70a (0.01f) / 0x3f800000 (1.0f) | 8 | `FUN_0090F1F0` | not yet located | VERIFIED-DECOMP |
| `WorldAmbiance` | +0xb08 | u8 0x44 | 1 | `FUN_0090F1F0` | not yet located | VERIFIED-DECOMP |
| `WorldAmbiance` | +0xb09 | u16 0x494c (bytes 4c 49) | 2 | `FUN_0090F1F0` | not yet located | VERIFIED-DECOMP |
| `WorldAmbiance` | +0xb0b / +0xb0c | u8 0xff / u8 0 | 2 | `FUN_0090F1F0` | not yet located | VERIFIED-DECOMP |
| `WorldAmbiance` | +0xb10 | dword 0 | 4 | `FUN_0090F1F0`, `FUN_0090E540` (byte-granular) | not yet located | VERIFIED-DECOMP |
| `WorldAmbiance` | +0xb14..+0xb16 | u8 1, then u16 0x0101 (three 1-bytes) | 3 | `FUN_0090F1F0`, `FUN_0090E540` (bytes) | not yet located | VERIFIED-DECOMP |
| `WorldAmbiance` | +0x7d0 | dword 0 | 4 | `FUN_0090F1F0` | not yet located | VERIFIED-DECOMP |
| `WorldFog` | +0x30..+0x3c | float4, read as one 16-byte block | 16 | `FUN_0082E820` | not yet located | VERIFIED-DECOMP |
| `WorldFog` | +0x40..+0x4c | float4, read as one 16-byte block | 16 | `FUN_0082E820` | not yet located | VERIFIED-DECOMP |
| `WorldFog` | +0x50 | refcounted handle, class 0x0984415e, empty sentinel | 4 | `FUN_00832B00`, `FUN_0082E820` | `FUN_00831A90` (release) | VERIFIED-DECOMP |
| `WorldFog` | +0x54 | refcounted handle, class 0x1fe50be1, empty sentinel | 4 | `FUN_00832B00`, `FUN_0082E820` | `FUN_00831A90` (release) | VERIFIED-DECOMP |
| `WorldFog` | +0x58/+0x5c/+0x60/+0x64/+0x68 | five dwords | 20 | `FUN_0082E820` | not yet located | VERIFIED-DECOMP |
| `WorldFog` | +0x6c/+0x70/+0x74/+0x78/+0x7c/+0x80 | six dwords | 24 | `FUN_0082E820`, `FUN_00832B00` (floats) | not yet located | VERIFIED-DECOMP |
| `WorldFog` | +0x8c / +0x90 | two dwords (ctor: 600.0f at +0x90) | 8 | `FUN_0082E820`, `FUN_00832B00` | not yet located | VERIFIED-DECOMP |
| `WorldFog` | +0x94 (+0x9a count) | array of 4-byte handles, class 0x1fe50be1 | ptr/2 | `FUN_0082E820` | `FUN_00831A90` (free) | VERIFIED-DECOMP |
| `WorldFog` | +0x9c (+0xa2 count) | array of 4-byte handles | ptr/2 | `FUN_0082E820` | `FUN_00831A90` (free) | VERIFIED-DECOMP |
| `WorldFog` | +0xa4 / +0xa8 | two dwords (ctor: 100.0f, 350.0f) | 8 | `FUN_00832B00`, `FUN_0082E820` | not yet located | VERIFIED-DECOMP |
| `WorldFog` | +0xac / +0xbc | two member objects (FUN_008ec1f0 + FUN_009fbbe0) | ? | `FUN_0082E820` | `FUN_00831A90` | VERIFIED-DECOMP |
| `WorldFog` | +0xcc/+0xcd/+0xce/+0xcf | four u8 flags | 4 | `FUN_0082E820` | not yet located | VERIFIED-DECOMP |
| `WorldFog` | +0xd8 | refcounted handle (released by dtor, refcount at handle+4) | 4 | `FUN_00832B00` | `FUN_00831A90` | VERIFIED-DECOMP |
| `WorldFog` | +0xdc..+0xe8 | four floats: 1000.0f, 0.5f, 50.0f, 10.0f | 16 | `FUN_00832B00` | not yet located | VERIFIED-DECOMP |
| `WorldLightMapDynamicSettings` | +0x04/+0x08/+0x0c | three dwords from the stream | 12 | `FUN_008F9BB0` | `FUN_008F9C20` | VERIFIED-DECOMP |
| `WorldLightMapDynamicSettings` | +0x10 | member object (FUN_008ec1f0 + FUN_009fbbe0) | ? | `FUN_008F9BB0` | `FUN_008F9C20` | VERIFIED-DECOMP |
| `WorldLightMapSettings` | +0x08 (+0x0e count) | array, stride 4 | ptr/2 | `FUN_008FB990` | not yet located | VERIFIED-DECOMP |
| `WorldLightMapSettings` | +0x10..+0x24 | six dwords from the stream | 24 | `FUN_008FB990` | not yet located | VERIFIED-DECOMP |
| `WorldParticleSettings` | +0x08 | refcounted handle class 0x0984415e | 4 | `FUN_008EF700` | not yet located | VERIFIED-DECOMP |
| `WorldParticleSettings` | +0x0c | dword | 4 | `FUN_008EF700` | not yet located | VERIFIED-DECOMP |
| `WorldParticleSettings` | +0x10 (+0x16) / +0x18 (+0x1e) / +0x20 (+0x26) | three 4-byte-element arrays | ptr/2 | `FUN_008EF700` | not yet located | VERIFIED-DECOMP |
| `WorldParticleSettings` | +0x28/+0x2c/+0x30 | three dwords | 12 | `FUN_008EF700` | not yet located | VERIFIED-DECOMP |
| `WorldParticleSettings` | +0x34..+0x3c | 12-byte block (three dwords, third read at +8 of the stream cursor) | 12 | `FUN_008EF700` | not yet located | VERIFIED-DECOMP |
| `WorldParticleSettings` | +0x40 | dword | 4 | `FUN_008EF700` | not yet located | VERIFIED-DECOMP |
| `WorldParticleSettings` | +0x44 / +0x45 | two u8 flag bytes (low five bits of +0x45 set individually) | 2 | `FUN_008EF700` | not yet located | VERIFIED-DECOMP |
| `WorldParticleSystem` | +0x08 | handle class 0xfbb63e47 | 4 | `FUN_009430B0` | not yet located | VERIFIED-DECOMP |
| `WorldParticleSystem` | +0x0c (+0x12 count) | array of 4-byte elements class 0x5730d30e | ptr/2 | `FUN_009430B0` | not yet located | VERIFIED-DECOMP |
| `WorldParticleSystem` | +0x14 | refcounted handle class 0x0984415e | 4 | `FUN_009430B0` | not yet located | VERIFIED-DECOMP |
| `WorldParticleSystem` | +0x28 / +0x2c | two dwords | 8 | `FUN_009430B0` | not yet located | VERIFIED-DECOMP |
| `WorldParticleSystem` | +0x30 | u16 bitfield: bit0 and bit1 come from two stream bytes | 2 | `FUN_009430B0` | not yet located | VERIFIED-DECOMP |
| `WorldPortalManager` | +0x04 | filter dword compared against entry+0xc | 4 | not yet located | `FUN_004A8910` | VERIFIED-DECOMP (read only) |
| `WorldPortalManager` | +0x08 | u8 filter enable: 0 = accept every entry | 1 | not yet located | `FUN_004A8910` | VERIFIED-DECOMP (read only) |
| `WorldPortalManager` | +0x09 | u8 sub-filter compared against entry+0x10 | 1 | not yet located | `FUN_004A8910` | VERIFIED-DECOMP (read only) |
| `WorldEntityGroup` | +0x08..+0x54 | 18 dwords from the stream, +0x24 and +0x28 skipped | 72 | `FUN_006DF180` | not yet located | VERIFIED-DECOMP |
| `WorldEntityGroup` | +0x58..+0x64 | 16-byte block read in a 4-iteration loop | 16 | `FUN_006DF180` | not yet located | VERIFIED-DECOMP |
| `WorldEntityGroup` | +0x68 | dword | 4 | `FUN_006DF180` | not yet located | VERIFIED-DECOMP |
| `WorldEntityGroup` | +0x6c / +0x6d | two u8 | 2 | `FUN_006DF180` | not yet located | VERIFIED-DECOMP |
| `WorldGateMapMarkerComponent` | +0x0c | dword, ctor default 0x1a | 4 | `FUN_01053C60` | not yet located | VERIFIED-DECOMP |
| `WorldGateMapMarkerComponent` | +0x18 / +0x1c | two dwords, ctor 0, read as one 8-byte block | 8 | `FUN_01053C60`, `FUN_01053C20` | `FUN_01053CC0` | VERIFIED-DECOMP |
| `WorldTagRules` | +0x08 (+0x0e count) | array, stride 4, elements built by FUN_009f54f0(0x41813744,...) | ptr/2 | `FUN_0060F030` | `FUN_00619D80` | VERIFIED-DECOMP |
| `WorldTagRules` | +0x10 | dword | 4 | `FUN_0060F030` | `FUN_00619D80` | VERIFIED-DECOMP |
| `WorldTagRules` | +0x14/+0x18/+0x1c/+0x20 | four typed handles, class hash 0x824a23ba | 16 | `FUN_0060F030` | `FUN_00619D80` | VERIFIED-DECOMP |
| `WorldTagRules` | +0x10 (+0x16 count) | second array initialised by sub-table A | ptr/2 | `FUN_0060ECE0` | `FUN_00619600` | VERIFIED-DECOMP |
| `WorldTagRules` | +0x24 / +0x34 | two member objects (FUN_0054d250 / FUN_00678470) | ? | `FUN_0060F030` | `FUN_00619D80` | VERIFIED-DECOMP |
| `WorldToLocalTransform` | +0x0c / +0x14 | two member objects (FUN_009fba00, PTR_PTR_027eefd0/d4) | ? | `FUN_0096A9B0` | `FUN_0096C090` | VERIFIED-DECOMP |
| `WorldToLocalTransform` | +0x18 | self back-pointer | 4 | `FUN_0096CAF0` | not yet located | VERIFIED-DECOMP |
| `WorldToParentPosition` | +0x0c / +0x14 / +0x1c | three member objects (FUN_009fba00, PTR_PTR_02763c64/68/6c) | ? | `FUN_0052D4D0` | `FUN_005302A0` | VERIFIED-DECOMP |
| `WorldToParentPosition` | +0x20 | self back-pointer | 4 | `FUN_00532F20` | not yet located | VERIFIED-DECOMP |
| `WorldToParentRotation` | +0x0c / +0x14 / +0x1c | three member objects (FUN_009fba00, PTR_PTR_02763cd4/d8/dc) | ? | `FUN_0052D530` | `FUN_00530350` | VERIFIED-DECOMP |
| `WorldDataLayerManager` | +0x1c (+0x22 count, cap 0x21) | array of 4-byte entries, first element = this+0x08 | ptr/2 | `FUN_00607B30` | `FUN_00607B30` | VERIFIED-DECOMP |
| `WorldDataLayerManager` | +0x32 | u16 sentinel 0xffff | 2 | `FUN_00607B30` | `FUN_00607B30` | VERIFIED-DECOMP |
| `WorldDataLayerManager` | +0x34 / +0x48 | two intrusive list headers with own vptrs 0x01E4F5EC / 0x01E52FC0 | ? | `FUN_00607B30` | `FUN_00607B30` | VERIFIED-DECOMP |
| `WorldToScreen` | +0x04 | base object (vtable 0x01E59220 set then overwritten), +0x04/+0x08 cleared | 0x0c | `FUN_0061F760` | (virtual) | VERIFIED-DECOMP |
| `WorldToScreen` | +0x0c | member A, own vptr 0x01E6C60C, 8 bytes | 8 | `FUN_00777650` | `FUN_0052D160`, `FUN_007CD700` | VERIFIED-DECOMP |
| `WorldToScreen` | +0x14 | member B, own vptr 0x01E6C570, 12 bytes | 12 | `FUN_00777590` | `FUN_0052D160`, `FUN_007CD700` | VERIFIED-DECOMP |
| `WorldToScreen` | +0x18 | member B's +4 = owner back-pointer | 4 | `FUN_00532D50` | not yet located | VERIFIED-DECOMP |
| `WorldUpgradeValueSettings` | +0x08 / +0x0c | two refcounted handles, ctor default = empty sentinel DAT_04dd5f8c | 4 each | `FUN_012FACC0` | `FUN_012E9830` | VERIFIED-DECOMP |
| `WorldUpgradeValueSettings` | +0x10 (+0x14 flags, +0x16 count) | vector of 4-byte element handles | ptr/2/2 | `FUN_012D7070` | `FUN_012C3040`, `FUN_012E9760` | VERIFIED-DECOMP |
| `WorldUpgradeValueSettings` | +0x18 | embedded WorldUpgradeRuleTree (0x1c bytes) | 0x1c | `FUN_012FACC0` (via FUN_0165EA20) | `FUN_012E9760`, `FUN_012C3040` | VERIFIED-DECOMP |
| `WorldUpgradeTypeLevelSettings` | +0x08 / +0x0c | two handles (hashes 0xfbb63e47 / 0x3306cd8e) | 4 each | `FUN_0199BDA0` | `FUN_0198F590` | VERIFIED-DECOMP |
| `WorldUpgradeTypeLevelSettings` | +0x10 (+0x16) / +0x14 (+0x1e) | two 4-byte-element vectors | ptr/2 | `FUN_0199BDA0` | `FUN_0198F590` | VERIFIED-DECOMP |
| `WorldUpgradeTypeLevelSettings` | +0x20 | embedded WorldUpgradeRuleTree | 0x1c | `FUN_0199BDA0` | not yet located | VERIFIED-DECOMP |
| `WorldUpgradeInventorySettings` | +0x08 (+0x0c flags, +0x0e count) | vector of 4-byte element handles | ptr/2/2 | `FUN_01941340` | `FUN_019328F0`, `FUN_0193DEE0` | VERIFIED-DECOMP |
| `WorldUpgradeInventorySettings` | +0x10 | embedded WorldUpgradeRuleTree | 0x1c | `FUN_01941340` (jmp FUN_0165EA20) | `FUN_0193DEE0` | VERIFIED-DECOMP |
| `WorldUpgradeRuleSettings` | +0x08 | plain dword, read straight from the stream | 4 | `FUN_018AEED0`, `FUN_018AEE40` | not yet located | VERIFIED-DECOMP |
| `WorldUpgradeRuleSettings` | +0x0c | owned object pointer (deleting-dtor release) | 4 | `FUN_018AEED0`, `FUN_018AEE40` | `FUN_018BCC90`, `FUN_006F58F0` | VERIFIED-DECOMP |
| `WorldUpgradeRuleTree` | +0x04 | dword, 0 | 4 | `FUN_0165ECD0`, `FUN_01648AD0` | not yet located | VERIFIED-DECOMP |
| `WorldUpgradeRuleTree` | +0x08 (+0x0c flags, +0x0e count) | shared 4-byte-element array | ptr/2/2 | `FUN_0165ECD0` | `FUN_0165D010`, `FUN_01648AD0` | VERIFIED-DECOMP |
| `WorldUpgradeRuleTree` | +0x10 | dword, ctor value 1 | 4 | `FUN_0165ECD0` | not yet located | VERIFIED-DECOMP |
| `WorldUpgradeRuleTree` | +0x14 (+0x18 flags, +0x1a count) | inline vector of 0x10-byte elements | ptr/2/2 | `FUN_0165ECD0` | `FUN_0165D010` (frees count*0x10) | VERIFIED-DECOMP |
| `WorldUpgradeSettingsEffectiveCondition` | +0x04 (+0x08 flags, +0x0a count) | one vector of 4-byte elements (hash 0x1ebe2539) | ptr/2/2 | `FUN_014D6610`, `FUN_014C04B0` | `FUN_014C04B0` | VERIFIED-DECOMP |
| `WorldUpgradeMapMarker` | +0x04..+0x73 | base object built by FUN_0116EDA0 | 0x70 | `FUN_01265EE0` | `FUN_01256B50` | VERIFIED-DECOMP |
| `WorldUpgradeMapMarker` | +0x74 (+0x78 flags, +0x7a count) | vector of 4-byte elements (hash 0x0984415e) | ptr/2/2 | `FUN_01265EE0`, `FUN_01256B50` | `FUN_01256B50` | VERIFIED-DECOMP |
| `*` (World value/converter family) | record +0x14 | 32-bit class id = registry id | 4 | (static data) | `FUN_00a38120` via slot [05] | VERIFIED-DECOMP |
| `*` (World value/converter family) | record +0x18 | instance size, used as the allocation size | 4 | (static data) | `FUN_00a38120` | VERIFIED-DECOMP |
| `*` (World value/converter family) | record +0x30 | constructor function pointer | 4 | (static data) | `FUN_00a38120` | VERIFIED-DECOMP |

## Function naming map
| address | old name | new name | evidence |
|---|---|---|---|
| 0x0090E540 | FUN_0090e540 | `World_WorldAmbiance_Deserialize` | WORLD-002 |
| 0x00910180 | FUN_00910180 | `World_WorldAmbiance_Destroy` | WORLD-003 |
| 0x00911940 | FUN_00911940 | `World_WorldAmbiance_InternKeyAndRecord` | WORLD-004 |
| 0x00911A50 | FUN_00911a50 | `World_WorldAmbiance_InternKeyAndRecordB` (twin of 0x00911940, same argument shape) | vt.py slot [35] |
| 0x00911CE0 | FUN_00911ce0 | `World_WorldAmbiance_ResolveOrInsertCell` | WORLD-005 |
| 0x009110B0 | FUN_009110b0 | `World_WorldAmbiance_RebuildCellBuffers` | WORLD-006 |
| 0x0090EFB0 | FUN_0090efb0 | `World_WorldAmbiance_ResetCounts` (calls vtable[1] with count(+0x12)+count(+10) of two members) | read body |
| 0x009102B0 | FUN_009102b0 | `World_WorldAmbiance_InitTables` | read body |
| 0x00910EA0 | FUN_00910ea0 | `World_WorldAmbiance_CopyArraysToNew` | read body |
| 0x0043B6A0 | FUN_0043b6a0 | `World_WorldAmbianceFogModifierEvent_CopyConstruct` | WORLD-007/008 |
| 0x00426FC0 | FUN_00426fc0 | `World_WorldAmbianceEvent_Deserialize` | WORLD-009 |
| 0x00426F90 | FUN_00426f90 | `World_WorldAmbianceEvent_Clone` | WORLD-010 |
| 0x00426F60 | FUN_00426f60 | `World_WorldAmbianceEvent_Dtor` (12-line, tail-calls base) | vt.py slot [00] |
| 0x00427050 | FUN_00427050 | `World_WorldAmbianceFogModifierEvent_Dtor` | vt.py slot [00] |
| 0x004341D0 | FUN_004341d0 | `World_WorldAmbianceManager_Deserialize` | WORLD-011 |
| 0x0044AC20 | FUN_0044ac20 | `World_WorldAmbianceManager_Clone` | WORLD-012 |
| 0x0043B7A0 | FUN_0043b7a0 | `World_WorldAmbianceManager_Teardown` | read body |
| 0x0042D410 | FUN_0042d410 | `World_WorldAmbianceManager_UpdateFlags` | read body |
| 0x0043BDD0 | FUN_0043bdd0 | `World_WorldAmbianceManager_DispatchToNeighbours` | WORLD-013 |
| 0x0043BEB0 | FUN_0043beb0 | `World_WorldAmbianceManager_DispatchToComponentList` | WORLD-013 |
| 0x005F8410 | FUN_005f8410 | `World_WorldDataLayerManager_Deserialize` | WORLD-014 |
| 0x005F8470 | FUN_005f8470 | `World_WorldDataLayerManager_ReleaseLayers` | WORLD-014 |
| 0x005F1970 | FUN_005f1970 | `World_WorldDataLayerManager_Clone` | read body |
| 0x00607C70 | FUN_00607c70 | `World_WorldDataLayerManager_Dtor` | read body |
| 0x0090ECF0 | FUN_0090ecf0 | `World_WorldAreaParticleData_DeserializeBlockA` | read body |
| 0x0090EE30 | FUN_0090ee30 | `World_WorldAreaParticleData_DeserializeBlockB` | WORLD-015 |
| 0x0090F5F0 | FUN_0090f5f0 | `World_WorldAreaParticleData_CloneBlockB` | read body |
| 0x0090EF50 | FUN_0090ef50 | `World_WorldAreaParticleData_DtorBlockB` | WORLD-018 |
| 0x00910590 | FUN_00910590 | `World_WorldAreaParticleData_Bind` | WORLD-016 |
| 0x00910620 | FUN_00910620 | `World_WorldAreaParticleData_Unbind` | WORLD-017 (dispatched through the 0x02593FB0 table, WORLD-020) |
| 0x0090F1F0 | FUN_0090f1f0 | `World_WorldAmbiance_Construct` (stores 0x025940D4; the real constructor) | WORLD-041/042 |
| 0x0090E900 | FUN_0090e900 | `World_WorldAmbiance_DestroyBody` (calls the embedded WorldFog dtor) | WORLD-043 |
| 0x00910170 | FUN_00910170 | `World_WorldAmbiance_ConstructForwarder` (bare jmp to FUN_0090F1F0) | WORLD-041 |
| 0x006ECEE0 | FUN_006ecee0 | `World_AmbianceOwner_Construct` (owner of WorldAmbiance, vtable 0x01E64CE0) | WORLD-041 |
| 0x0090ECD0 | FUN_0090ecd0 | `World_WorldAreaParticleData_Construct` (vptr + +0x04=0) | WORLD-044 |
| 0x00607B30 | FUN_00607b30 | `World_WorldDataLayerManager_Construct` | WORLD-045 |
| 0x00607D10 | FUN_00607d10 | `World_WorldDataLayerManager_CreateOrInit` (only caller of the ctor) | WORLD-045 |
| 0x00532D50 | FUN_00532d50 | `World_WorldToScreen_Construct` | WORLD-047 |
| 0x0052D160 | FUN_0052d160 | `World_WorldToScreen_Deserialize` | WORLD-049 |
| 0x0052FD60 | FUN_0052fd60 | `World_WorldToScreen_Clone` | WORLD-047 |
| 0x007CD700 | FUN_007cd700 | `World_WorldToScreen_ResetMembers` | WORLD-047 |
| 0x0052D1A0 | FUN_0052d1a0 | `World_WorldToScreen_GetClassRecord` (7-byte stub, slot 05) | WORLD-048 |
| 0x009FBA00 | FUN_009fba00 | `World_ReadObjectHandleAndDeserialize` (shared: 8 bytes + skip 4, resolve, dispatch member slot 02) | WORLD-049 |
| 0x009F55C0 | FUN_009f55c0 | `World_ReadSharedHandleAttribute` (9 bytes: 1 flag + 8-byte handle via FUN_00a0bde0) | WORLD-051 |
| 0x00A38120 | FUN_00a38120 | `Reflection_AllocateAndConstruct` (size = record+0x18, ctor = record+0x30) | WORLD-048 |
| 0x01A66EA0 | FUN_01a66ea0 | `Reflection_RegisterTypeTableB` (4172 records + 510 pointer entries) | WORLD-058 |
| 0x00A3F4C0 | FUN_00a3f4c0 | `Reflection_RegisterTypeWithAttributes` | WORLD-058 |
| 0x00A3F420 | FUN_00a3f420 | `Reflection_RegisterTypeByHash` (hash = record+0x04) | WORLD-058 |
| 0x012FACC0 | FUN_012facc0 | `World_WorldUpgradeValueSettings_Construct` | WORLD-051 |
| 0x012D7070 | FUN_012d7070 | `World_WorldUpgradeValueSettings_Deserialize` | WORLD-051 |
| 0x012E9760 | FUN_012e9760 | `World_WorldUpgradeValueSettings_Clone` | WORLD-051 |
| 0x012C3040 | FUN_012c3040 | `World_WorldUpgradeValueSettings_ResetChildren` | WORLD-051 |
| 0x0199BDA0 | FUN_0199bda0 | `World_WorldUpgradeTypeLevelSettings_Construct` | WORLD-052 |
| 0x0198F590 | FUN_0198f590 | `World_WorldUpgradeTypeLevelSettings_Deserialize` | WORLD-052 |
| 0x01941340 | FUN_01941340 | `World_WorldUpgradeInventorySettings_Construct` | WORLD-053 |
| 0x019328F0 | FUN_019328f0 | `World_WorldUpgradeInventorySettings_Deserialize` | WORLD-053 |
| 0x018AEED0 | FUN_018aeed0 | `World_WorldUpgradeRuleSettings_Construct` | WORLD-054 |
| 0x018AEE40 | FUN_018aee40 | `World_WorldUpgradeRuleSettings_Deserialize` | WORLD-054 |
| 0x018BCC90 | FUN_018bcc90 | `World_WorldUpgradeRuleSettings_Delete` | WORLD-054 |
| 0x0165ECD0 | FUN_0165ecd0 | `World_WorldUpgradeRuleTree_Construct` | WORLD-055 |
| 0x0165EA20 | FUN_0165ea20 | `World_WorldUpgradeRuleTree_ConstructInline` (used for embedded members) | WORLD-055 |
| 0x0165D010 | FUN_0165d010 | `World_WorldUpgradeRuleTree_DestroyBody` | WORLD-055 |
| 0x01648AD0 | FUN_01648ad0 | `World_WorldUpgradeRuleTree_Clone` | WORLD-055 |
| 0x014D6610 | FUN_014d6610 | `World_WorldUpgradeSettingsEffectiveCondition_Construct` | WORLD-056 |
| 0x014C04B0 | FUN_014c04b0 | `World_WorldUpgradeSettingsEffectiveCondition_Deserialize` | WORLD-056 |
| 0x01265EE0 | FUN_01265ee0 | `World_WorldUpgradeMapMarker_Construct` | WORLD-057 |
| 0x01256B50 | FUN_01256b50 | `World_WorldUpgradeMapMarker_Deserialize` | WORLD-057 |
| 0x0125F650 | FUN_0125f650 | `World_WorldUpgradeMapMarker_DestroyBody` | WORLD-057 |
| 0x00832B00 | FUN_00832b00 | `World_WorldFog_Construct` | WORLD-026 |
| 0x00831A90 | FUN_00831a90 | `World_WorldFog_Destroy` | WORLD-028 |
| 0x0082E820 | FUN_0082e820 | `World_WorldFog_Deserialize` | WORLD-027 |
| 0x008FCB20 | FUN_008fcb20 | `World_WorldLightMapSettings_Destroy` (slot 00, stores 0x025932B8) | vt slot 00 |
| 0x008FB990 | FUN_008fb990 | `World_WorldLightMapSettings_Deserialize` | WORLD-031 |
| 0x008F9BB0 | FUN_008f9bb0 | `World_WorldLightMapDynamicSettings_InitFields` | WORLD-030 |
| 0x008F9C20 | FUN_008f9c20 | `World_WorldLightMapDynamicSettings_Clone` | WORLD-030 |
| 0x008EF700 | FUN_008ef700 | `World_WorldParticleSettings_Deserialize` | WORLD-032 |
| 0x009430B0 | FUN_009430b0 | `World_WorldParticleSystem_Deserialize` | WORLD-033 |
| 0x0049A0D0 | FUN_0049a0d0 | `World_WorldPortalManager_Construct` | WORLD-034 |
| 0x004A8910 | FUN_004a8910 | `World_WorldPortalManager_FindNearestPortal` | WORLD-035 |
| 0x006DF180 | FUN_006df180 | `World_WorldEntityGroup_Deserialize` | WORLD-036 |
| 0x006DEFA0 | FUN_006defa0 | `World_WorldEntityGroup_Construct` | WORLD-040 |
| 0x01053C60 | FUN_01053c60 | `World_WorldGateMapMarkerComponent_Construct` | WORLD-037 |
| 0x01053C20 | FUN_01053c20 | `World_WorldGateMapMarkerComponent_Deserialize` | WORLD-037 |
| 0x01053CC0 | FUN_01053cc0 | `World_WorldGateMapMarkerComponent_Clone` | WORLD-037 |
| 0x0061B5E0 | FUN_0061b5e0 | `World_WorldTagRules_Construct` | WORLD-039 |
| 0x0060ECE0 | FUN_0060ece0 | `World_WorldTagRules_InitTableA` | WORLD-038 |
| 0x00619600 | FUN_00619600 | `World_WorldTagRules_CloneTableA` | WORLD-038 |
| 0x0060F030 | FUN_0060f030 | `World_WorldTagRules_Deserialize` | WORLD-038 |
| 0x00619D80 | FUN_00619d80 | `World_WorldTagRules_Clone` | WORLD-038 |
| 0x0096CAF0 | FUN_0096caf0 | `World_WorldToLocalTransform_Construct` | WORLD-025 |
| 0x0096A9B0 | FUN_0096a9b0 | `World_WorldToLocalTransform_InitMembers` | WORLD-024 |
| 0x0096C090 | FUN_0096c090 | `World_WorldToLocalTransform_Clone` | WORLD-024 |
| 0x00532F20 | FUN_00532f20 | `World_WorldToParentPosition_Construct` | WORLD-025 |
| 0x0052D4D0 | FUN_0052d4d0 | `World_WorldToParentPosition_InitMembers` | WORLD-024 |
| 0x005302A0 | FUN_005302a0 | `World_WorldToParentPosition_Clone` | WORLD-024 |
| 0x00532F60 | FUN_00532f60 | `World_WorldToParentRotation_Construct` | WORLD-025 |
| 0x0052D530 | FUN_0052d530 | `World_WorldToParentRotation_InitMembers` | WORLD-024 |
| 0x00530350 | FUN_00530350 | `World_WorldToParentRotation_Clone` | WORLD-024 |
| 0x0082FC40 | FUN_0082fc40 | `World_WorldFog_CheckSlot7` (slot 07, unread) | vt slot 07 |

## Class notes
> One `### Class <Name>` block per class, added as you finish it.

### Class WorldAmbiance
**Length corrected in wave 3: 54 slots (0-53), one array (WORLD-001/019).** The dword after slot 53 (0x025941AC) is the ASCII string `GlitchDefinition`, so the walk terminated naturally; slots 32-53 are a secondary sub-table embedded in the same array (=[32] dtor-like 0x009117B0, [34] 0x009118D0, [35] clone 0x00911A50, [36] 0x00911940) and are NOT a separate class. The registry entry at 0x025941A0 that looked like a boundary has id 00000000 and 0 references, so it is not a vtable head (WORLD-019). Slot map: [00] 0x0090F320 dtor-like void(byte); [02] 0x0090E540 deserialize (stream cursor at param+0x14, end at param+0x18, reads 0x24 bytes); [03] 0x0090E760 clone (FUN_00423AB0-style); [07] 0x00910180 destructor (releases 6 refcounted handles to DAT_04dd5f8c then FUN_009f2eb0); [14] 0x00910560; [16] 0x009102B0 ctor-body (FUN_0040e330 arrays stride 0xc x4). Fields seen in 0x0090E540: +0x08/+0x0c (refcounted ptrs, FUN_009fc0b0), +0x10 (FUN_009fbad0), +0xb10 u8, +0x7e0 (FUN_009fbad0), +0x8d0/+0x8d4/+0x8d8 3xdword, +0xb11 u8, +0x8e0 (FUN_009fbad0), +0x9e0 dword, +0xa20 (FUN_009fbbe0), +0xb00 (FUN_009fbbe0), +0xb13/+0xb14/+0xb15 u8, +0x9e4/+0x9e8 dword, +0x9ec/+0x9f0 refcounted (FUN_009fc0b0 both with class 0x1fe50be1), +0xb16 u8, +0x9f4 (FUN_009fba00). Second sub-table slots: [32] 0x009117B0, [34] 0x009118D0, [35] 0x00911A50 and [36] 0x00911940, [39]/[47] 0x00911CE0, [40]/[48] 0x009110B0, [49] 0x009103E0, [53] 0x0090EFB0.
**Owner (wave 3):** ctor FUN_0090F1F0; instantiated by FUN_006ECEE0 (which first stores vtable 0x01E64CE0) and by the forwarder FUN_00910170; FUN_006ECEE0's callers are FUN_006F0BA0 and FUN_007338D0 (WORLD-041). Ctor also calls FUN_00832B00 (WorldFog ctor) and FUN_008F9020/FUN_008F8D10 (WorldLightMapDynamicSettings ctors), and the dtor body calls FUN_00831A90 (WorldFog dtor) -> the class embeds both (WORLD-029). Slot map: [00] 0x0090F320 dtor-like void(byte); [02] 0x0090E540 deserialize (stream cursor at param+0x14, end at param+0x18, reads 0x24 bytes); [03] 0x0090E760 clone (FUN_00423AB0-style); [07] 0x00910180 destructor (releases 6 refcounted handles to DAT_04dd5f8c then FUN_009f2eb0); [14] 0x00910560; [16] 0x009102B0 ctor-body (FUN_0040e330 arrays stride 0xc x4). Fields seen in 0x0090E540: +0x08/+0x0c (refcounted ptrs, FUN_009fc0b0), +0x10 (FUN_009fbad0), +0xb10 u8, +0x7e0 (FUN_009fbad0), +0x8d0/+0x8d4/+0x8d8 3xdword, +0xb11 u8, +0x8e0 (FUN_009fbad0), +0x9e0 dword, +0xa20 (FUN_009fbbe0), +0xb00 (FUN_009fbbe0), +0xb13/+0xb14/+0xb15 u8, +0x9e4/+0x9e8 dword, +0x9ec/+0x9f0 refcounted (FUN_009fc0b0 both with class 0x1fe50be1), +0xb16 u8, +0x9f4 (FUN_009fba00). Second vtable slots: [32] 0x009117B0, [34] 0x009118D0, [35] 0x00911A50 and [36] 0x00911940, [39]/[47] 0x00911CE0, [40]/[48] 0x009110B0, [49] 0x009103E0, [53] 0x0090EFB0.

### Class WorldAmbianceEventSeed
36 slots at 0x01E40FDC, but the triple repeats at [10]/[12]/[13] and [28]/[30]/[31], so this is 3 adjacent vtables (0-9, 10-19, 20-35 in part). No own class in the corpus for slots [5],[7],[9],[11],[12],[18],[20],[28],[30],[32],[34],[35] (not in corpus). Slot map: [00] 0x00426F60 dtor-like void(byte); [02] 0x00426FC0 deserialize; [03] 0x00426F90 clone = FUN_00a38120(PTR_DAT_02747e80,src)+FUN_00743070; [08] 0x00423AB0; [13] 0x00427050 dtor-like; [15] 0x00426FC0-family; [16] 0x00427080 clone; [21] 0x0043B6A0 clone that hardcodes vtable 0x01E41010 (i.e. builds a WorldAmbianceFogModifierEvent) - observed, see WORLD claims.

### Class WorldAmbianceFogModifierEvent
23 slots at 0x01E41010 (primary 0-9, then 10-19, then 20-22). Object size 0x14 = 20 bytes proven by FUN_0043B6A0 which allocates 0x14 and writes: +0x00 vptr, +0x04 refcounted owner (LOCK inc/dec on owner+4), +0x08 float default 0x40a00000 (5.0f), +0x0c float default 0x3f800000 (1.0f), +0x10 u8 default 0. Deserialize FUN_00426FC0 reads exactly +0x08 dword, +0x0c dword, +0x10 byte (9 bytes) from the stream; buffers +0x08/+0x0c are stored as raw undefined4, so the float interpretation is UNVERIFIED. Slot map: [00] 0x00427050 dtor-like, [02] 0x00426FC0 deserialize, [03] 0x00427080 clone, [08] 0x0043B6A0 clone/allocate, [10] 0x004270F0 dtor-like, [13] 0x00427120 clone, [18] 0x00423AB0; rest not in corpus.

### Class WorldAmbianceManager
54 slots at 0x01E41F10 (primary 0-19, second 20-31 where [27..31]=0x00F17A13 same target, third 32-53 with its own dtor/deser/clone triple at [32]/[34]/[35]). Slot map: [00] 0x0044E680 dtor-like; [02] 0x004341D0 deserialize (writes +0xb0 u8, +0x10 dword, +0x2c dword, builds array +0x38 with count u16 +0x3e stride 4, array +0x40 stride 8 count u16 +0x46, and sub-object at +0x60 via FUN_00735130/FUN_009fbbe0); [03] 0x0044AC20 clone (copies +0x10,+0x2c,+0x48..+0x5c,+0xb0,+0xb3 and arrays +0x30/+0x36, +0x38/+0x3e, +0x40/+0x46); [07] 0x0043B7A0 teardown (releases +0x18, +0x28, destroys +0xdc/+0xe8, frees array +0x30 counting u16 +0x36, clears flag bits at +0x34 bit14); [17] 0x0043B870, [18] 0x0043B8D0, [19] 0x0043BA20, [25] 0x0043B830; [34] 0x0043BD40, [35] 0x0044ED20 clone, [46] 0x0042D410 flag state machine (u16 +0x1c, bits 0x40/0x80/0x100/0x200/0x800/0x10); [47] 0x00427730, [48] 0x0042D530, [49] 0x0043BDD0 range-dispatch, [50] 0x0043BEB0 range-dispatch.

### Class WorldAreaParticleData
**Length corrected in wave 3: 25 slots [0..24] (WORLD-020).** The 86-slot dump is an over-read: the run is continuous code from 0x02593F20 to 0x02594074 (terminated at 0x02594078 by the ASCII string `GlowTexture`) but it contains two further vtable heads -- 0x02593F84 (SelfOverlaySettings, stored by FUN_0090E230) and 0x02593FB0 (VisualTargetingComponent, stored by FUN_0090EF50). Slots 25-85 therefore belong to those two tables; the [25]/[27]/[28] and [36]/[38]/[39] "triples" are those other classes, exactly as the repeats suggested. Own triple: [00] 0x0090DFF0 dtor-like, [02] 0x01426140 (base), [03] 0x0090E020 clone via FUN_00a38120(PTR_DAT_027e33a0)+FUN_009f0b10. Embedded sub-table at [14] with 0x0090ECF0 deserialize: reads 0x2c bytes into +0x08 dword, +0x30 u8, +0x0c/+0x10/+0x14/+0x18/+0x1c/+0x20/+0x24/+0x28/+0x2c dwords, +0x31/+0x32/+0x33 u8. Ctor FUN_0090ECD0 (WORLD-044: vptr plus +0x04 = 0).
Belonging to the 0x02593FB0 table (NOT this class): 0x0090EE30 deserialize (0x3a bytes into +0x50..+0x58, +0x5c..+0x64, +0x68, +0x6c, +0x88 u8, +0x89 u8, +0x70, +0x78, +0x7c, +0x8a..+0x8d u8, +0x80, +0x84), [36] 0x0090EF50 destructor (WORLD-018), [39] 0x0090F5F0 clone, [68] 0x00910590 bind (caches +0x94, reads +0x98), [74] 0x00910620 unbind. Those three functions' field offsets (WORLD-015/016/017) are still accurate as offsets; only the class attribution is wrong.

### Class WorldDataLayerManager
14 slots at 0x01E57918 (smallest class in bucket; primary 0-19 pattern not present, so all 14 are one vtable). Slot map: [00] 0x00607C70 dtor (FUN_00607750 + conditional FUN_00f177aa free); [02] 0x005F8410 deserialize (base FUN_01243a70 first, then in-place construction of an array at +0x08 with stride 0x14 and count u16 at +0x0e, each element built by FUN_009fbbe0(PTR_PTR_027789e0,...)); [03] 0x005F1970 clone via FUN_00a38120(PTR_PTR_02778970)+FUN_009f0b10; [07] 0x005F8470 element destructor (for each of count at +0x0e, release the refcounted ptr at element+0x08, then FUN_009f2eb0 on the array). No update/tick slot, no strings.
**Wave 3:** ctor FUN_00607B30 (WORLD-045) called only by FUN_00607D10; it adds a 4-byte-element array at +0x1c (count u16 +0x22, cap 0x21), two intrusive list headers with their own vptrs 0x01E4F5EC (+0x34) and 0x01E52FC0 (+0x48), byte +0x18 and the u16 0xffff at +0x32. The 0x14-stride array at +0x08 from WORLD-014 is not touched by the ctor.

### Class WorldEntityGroup
48 slots at 0x01E64680, terminated by 0x399D4952 at slot 48 (next registry entry, TriggerEnterEvent, is at +204 = slot 51). Slot map: [00] 0x006DEFC0 destructor, [02] 0x006DEF40 (FUN_009f2e80 + FUN_009ee1d0 visitor pass with callback FUN_006DD8D0, then FUN_00505770), [03] 0x006DEFF0 clone (FUN_00a38120 + FUN_00a2dae0 with the same callback, then FUN_00503600), [05] 0x006DD8C0 / [06] 0x00522400 / [07] 0x006DD8E0 not in corpus, [08] 0x0050EE30, [09] 0x0050EE80, [14] 0x00528200, [15] 0x00637B70, [16] 0x004EE370 not in corpus, [17]-[19],[21]-[33] a spread of small 0x0050xxxx/0x004F8xxx functions, [34] 0x006DF2F0 (second dtor), [36] 0x006DF180 deserialize (WORLD-036), [37] 0x006DF320 clone. Ctor FUN_006DEFA0 (WORLD-040). The second sub-table is [34]-[47], so the object has the usual two-base layout.

### Class WorldFog
24 slots at 0x01E770D8; the dword after slot 23 is 0x44160000 (600.0f) so the array ends at 0x01E77138 and the next registry entry (SplashTrackingSystem, 0x01E77140) is beyond it -- 24 is a measured length, not a guess. Slot map: [00] 0x00832DC0 dtor-like; [02] 0x0082E820 deserialize (WORLD-027); [03] 0x00831880 not in corpus (thunk); [05] 0x0082A680 not in corpus; [07] 0x0082FC40; [14] 0x008C5870 not in corpus; [15] 0x00903370; [18] 0x00928BA0 (generic "reset a refcounted handle and call its vtable[5]" helper, shared with other classes); [20]/[21]/[22] 0x01426100/0x006C7780/0x01243A70 stubs; [23] 0x0169EB60. Constructor FUN_00832B00 (WORLD-026) and destructor FUN_00831A90 (WORLD-028). This is the fog *parameter block*, not the blender; WorldAmbiance embeds one (WORLD-029).

### Class WorldGateMapMarkerComponent
45 slots at 0x02690658, terminated by 0 at slot 45. Slot map: [00] 0x01053C90 dtor-like; [02] 0x01053C20 deserialize (8 bytes -> +0x18/+0x1c); [03] 0x01053CC0 clone (copies +0x18/+0x1c); [05] 0x01046D40 and [07] 0x01046D50 not in corpus; [17] 0x00AEC440 is the constant function `return 0xffffffff`; [21] 0x0123A970, [23] 0x0123A9B0, [36] 0x00717DF0, [44] 0x01046D60 not in corpus; the rest are the usual 0x01426100/0x01243A70/0x0169EB60/0x006C7780 stubs. Constructor FUN_01053C60 (WORLD-037) writes 0x1a into +0x0c, which looks like a marker-kind enum but the read site is unread -- do not assume.

### Class WorldLightMapDynamicSettings
38 slots at 0x025921E8, terminated by 0x00004249 at slot 38. Two ctors reference the vtable constant: FUN_008F8D10 and FUN_008F9020 (both called by the WorldAmbiance ctor, WORLD-029); FUN_008F90B0 is the slot-00 destructor. Slot 02 = FUN_008F9BB0 (WORLD-030) is the field initialiser, slot 03 = FUN_008F9C20 the clone. Note the sub-table pattern again at [08]/[10]/[11], [18]/[20]/[21], [25]/[28]/[31] -- four embedded sub-tables, which is why the class is 38 slots.

### Class WorldLightMapSettings
16 slots at 0x025932B8; the next dword (0x025932F8) is 0x42C00000, not code, so 16 is measured. Slot map: [00] 0x008FCC20 dtor-like (stores the constant); [02] 0x008FB990 deserialize (WORLD-031); [03] 0x008FC770 clone; [05] 0x008F8CD0 not in corpus; [07] 0x011AA6A0; [14] 0x008C5870 not in corpus; [15] 0x00903370. Constructor not yet located (who.py lists only FUN_008FCBA0 and FUN_008FCC20).

### Class WorldParticleSettings
14 slots at 0x02589FF0, terminated by the ASCII dword 0x65746157 at slot 14. Slot 02 = FUN_008EF700 deserialize (WORLD-032); slot 00 = 0x008F89B0; [05] 0x008EC2A0 not in corpus; [07] 0x01B31450. Constructor candidates from who.py: FUN_008EFDC0 and FUN_008F8890 (neither read).

### Class WorldParticleSystem
14 slots at 0x02596180, terminated by ASCII 0x74786554 at slot 14. Slot 02 = FUN_009430B0 deserialize (WORLD-033); slot 00 = 0x00943280; [05] 0x00935DA0 not in corpus; [07] 0x0093E6A0. Ctor candidates: FUN_00942480 and FUN_00943200 (not read). The class is a *data* description (handle + element array + two packed bits), not the emitter -- `ParticleSystem` (0x02594BF0) is the separate engine class.

### Class WorldPortalManager
49 slots at 0x01E465F0, terminated by 0 at slot 49. Constructor FUN_0049A0D0 is a two-line base ctor (WORLD-034); slot 02 FUN_0130E160 tail-calls FUN_01a75160; slot 40 FUN_004A8910 is the nearest-portal query (WORLD-035). Many slots are not in the corpus: [05] 0x004965A0, [07] 0x00408BA0, [14] 0x004965C0, [20] 0x004965D0, [28] 0x00496600, [37] 0x00496610, [46] 0x00496740 -- these are the streaming half and are the next target. Sub-tables are visible at [00]/[02]/[03], [23]/[26]/[28]? (0x0049A1C0 is a dtor-like that stores 0x01E4664C, a *different* vtable, so [23] starts another class's table inside this run: 0x01E4664C is not in the registry).

### Class WorldTagRules
39 slots at 0x01E58AF8, terminated by 0 at slot 39 (next registry entry 0x01E58B98 = slot 40). Two sub-tables: A = [00]-[24] with [02] FUN_0060ECE0 / [03] FUN_00619600, B = [25]-[38] with [25] dtor 0x0061C3F0, [27] FUN_0060F030 deserialize, [28] FUN_00619D80 clone. Constructor FUN_0061B5E0 (WORLD-039). Content: a rule list at +0x08 plus a second list at +0x10 built by sub-table A plus four typed 0x824a23ba handles at +0x14..+0x20 -- this is the "world tag rules" data a spawn/streaming rule set would evaluate.

### Class WorldToLocalTransform
17 slots at 0x025985A0; slot 17 is not code and the next registry vtable (LightShaftFade) sits at +0x48, so 17 is measured. [00] FUN_0096C050 dtor, [02] FUN_0096A9B0 member initialiser, [03] FUN_0096C090 clone, ctor FUN_0096CAF0 (WORLD-024/025). Two member objects at +0x0c/+0x14 and a self back-pointer at +0x18. [05] 0x0096A9F0, [14] 0x008C5870, [15] 0x00903370 and [16] 0x01243A70 complete the table; the transform maths itself is inside FUN_01426140 / the member classes, not in this class.

### Class WorldToParentPosition
17 slots at 0x01E4DBB0 (same interface as WorldToLocalTransform: identical slots [01],[04],[06],[10],[13],[14],[15],[16]). [00] FUN_00530250 dtor, [02] FUN_0052D4D0 member initialiser (three members at +0x0c/+0x14/+0x1c), [03] FUN_005302A0 clone, ctor FUN_00532F20 with self back-pointer at +0x20 (WORLD-024/025).

### Class WorldToParentRotation
17 slots at 0x01E4DBF8, same interface. [00] FUN_00530300 dtor, [02] FUN_0052D530 member initialiser (three members at +0x0c/+0x14/+0x1c), [03] FUN_00530350 clone, ctor FUN_00532F60 (WORLD-024/025). Note that [05] 0x0052D520 and [14] 0x008C5870 are not function starts in the index (thunks), so they are recorded as not-in-corpus rather than guessed.

### Class WorldToScreen
17 slots at 0x01E4D970, length **proven** (not just the vt.py upper bound): the next table head is
0x01E4D9B8 (FloatToInteger) and its slot-0 `FUN_0052D250` and its ctor `FUN_00532DB0` both store
`&PTR_FUN_01e4d9b8`; slot 17 of WorldToScreen at 0x01E4D9B4 is a zero dword, i.e. 17 slots of table then
4 bytes of padding (WORLD-046). Slot map: [00] 0x0052FD20 deleting dtor (re-stores the vtable, calls the
two member dtors 0x007776B0 / 0x00777670 then the base dtor 0x00622890), [01] 0x009F0AB0 managed-object
attach (sets manager+0x30 = this, registers through FUN_00a51360 with the literal "ManagedObject" and type
id 0xbb96607d), [02] 0x0052D160 read-from-stream, [03] 0x0052FD60 clone, [04]/[08]/[09]/[11]/[16]
0x01243A70 empty, [05] 0x0052D1A0 **descriptor stub** (`mov eax,[0x02763950]; ret` - 7 bytes, which is why
the index does not hold it as a function), [06]/[12] 0x006C7780 return 0, [07] 0x007CD700 reset (calls
vtable slot +0x1c of both members then thunk_FUN_009f2eb0), [10] 0x0169EB60 return 0, [13] 0x017591A0
return 1, [14] 0x008C5870 (not in the index), [15] 0x00903370.
Ctor `FUN_00532D50` (WORLD-047), size 0x20 = the record's instance size:
+0x00 vptr 0x01E4D970 | +0x04 base (FUN_0061F760 installs vtable 0x01E59220 and zeroes +0x04/+0x08, so the
base is 0x0c bytes) | +0x0c member A (FUN_00777650, vtable 0x01E6C60C, 8 bytes) | +0x14 member B
(FUN_00777590, vtable 0x01E6C570, 12 bytes) whose +4 (= outer +0x18) is overwritten with the owner
`this`.
Owner: `who.py --class WorldToScreen` gives only the deleting dtor 0x0052FD20 and the ctor 0x00532D50 -
both are reflection-only entry points; the ctor itself is named by descriptor+0x30 (WORLD-048), so the
instantiator is `FUN_00a38120` (the generic factory) on the descriptor 0x02763950. There is no static
caller, as expected for the reflected families (ENGINE-FACTS E1).

### Class WorldUpgradeValueSettings
19 slots at 0x026AF238 (WORLD-051). vt.py reports 32 because slots 19..26 belong to the *next* table at
0x026AF284 (referenced as `PTR_FUN_026af284` by FUN_012E9950 / FUN_012F3CA0 / FUN_012FAD00, and its slot 0
is the deleting dtor 0x012F3D00); slots 27..31 are the UTF-16 string `SelectAmmo` at 0x026AF2A4. Slot map:
[00] 0x012F3C70 deleting dtor (body FUN_012E9830), [01] 0x009F0AB0 managed-object attach, [02] 0x012D7070
read-from-stream, [03] 0x012E9760 clone, [05] 0x012B4160 descriptor stub -> record 0x0291A4C0, [07]
0x012C3040 reset (walks the +0x10 vector and calls slot +0x1c of every element, then slot +0x1c of the
embedded RuleTree), [14] 0x012CC210, [15] 0x012CC270, [16] 0x012B4170, [17] 0x012B4180, [18] 0x012B4190 -
the last three are `add ecx,0x18 ; jmp` forwarders into the embedded RuleTree (WORLD-060).
Ctor `FUN_012FACC0`, size **0x34**: +0x00 vptr, +0x04 base FUN_01A66D00 (that base installs vtable
0x027194F8 and clears +0x04, i.e. 8 bytes), +0x08/+0x0c two refcounted handles both defaulted to the empty
sentinel `DAT_04dd5f8c`, +0x10 vector {ptr +0x10, u16 flags +0x14, u16 count +0x16, 4-byte elements},
+0x18 embedded WorldUpgradeRuleTree (0x1c bytes -> ends at +0x33).
Stream (WORLD-051): needs 0x12 bytes, reads +0x08 and +0x0c through FUN_009f55c0 (9 bytes each: 1 flag byte
+ an 8-byte (u32,u32) handle resolved by FUN_00a0bde0), then resizes/re-reads the +0x10 vector element by
element, and copies the RuleTree through FUN_00a27530.

### Class WorldUpgradeTypeLevelSettings
19 slots at 0x0270B658 (next head 0x0270B6A4 = slot 19, table 0x0270B6A4 is referenced by FUN_01996ED0 /
FUN_0199AC30 / FUN_0199BDE0 and its slot 0 is 0x0199AC60) (WORLD-052). Ctor `FUN_0199BDA0`, size **0x3c**:
+0x00 vptr, +0x04 base 0x01A66D00, +0x08/+0x0c empty-handle sentinels, +0x10 vector (count +0x16), +0x14
vector (count +0x1e), +0x20 embedded RuleTree (0x20..0x3b). Slot map: [00] 0x0199AC00, [01] 0x009F0AB0,
[02] 0x0198F590 stream (same two attribute handles 0xfbb63e47 / 0x3306cd8e as ValueSettings, then both
vectors), [03] 0x01996CE0 clone, [05] 0x0197BA20 stub -> record 0x02A4A308, [07] 0x01982AB0,
[14] 0x019893F0, [15] 0x01989450, [16] 0x0197BA30, [17] 0x0197BA40, [18] 0x0197BA50 - the last three
are `add ecx,0x20 ; jmp` forwarders into the embedded RuleTree at +0x20 (WORLD-060).

### Class WorldUpgradeInventorySettings
19 slots at 0x02706B00, terminated by a zero dword at slot 19 (0x02706B4C) (WORLD-053). Ctor
`FUN_01941340`, size **0x2c**: +0x00 vptr, +0x04 base 0x01A66D00, +0x08 vector {ptr, u16 flags +0x0c, u16
count +0x0e, 4-byte elements}, +0x10 embedded RuleTree built by the RuleTree variant ctor FUN_0165EA20
(0x10..0x2b). Slot map: [00] 0x0193DEE0, [01] 0x009F0AB0, [02] 0x019328F0 stream (only the +0x08 vector,
resized by FUN_0040e330), [03] 0x01938B10 clone, [05] 0x0191D690 stub -> record 0x02A3B028, [07] 0x01925050,
[14] 0x0192AF30, [15] 0x0192AF90, [16] 0x0191D6A0, [17] 0x0191D6B0, [18] 0x0191D6C0 - the last three
are `add ecx,0x10 ; jmp` forwarders into the embedded RuleTree at +0x10 (WORLD-060).

### Class WorldUpgradeRuleSettings
19 slots at 0x026FF628 (next head 0x026FF674 is referenced by FUN_018AEEF0 / FUN_018AEF20 / FUN_018AF020 /
FUN_018BCE20 and its slot 0 is 0x018AEF20) (WORLD-054). Ctor `FUN_018AEED0`, size **0x10**: +0x00 vptr,
+0x04 base 0x01A66D00, +0x08 dword = 0, +0x0c owned object pointer = 0. The dtor 0x018BCC90 only releases
+0x0c (calls its slot 0 with 0 then releases it through FUN_0080ac30), which fixes +0x08 as a *value* and
+0x0c as an *owned object*. Stream [02] 0x018AEE40 reads exactly one dword straight into +0x08 (cursor
+4) and then one attribute handle into +0x0c through FUN_009fdb00. [07] 0x006F58F0 resets the +0x0c
object (its slot +0x1c). [05] 0x018A5E50 stub -> record 0x02A23520; [14] 0x018A5E60, [15] 0x018A5E80,
[16] 0x012B3700 (child forwarder to the +0x0c object's slot 10 - WORLD-062),
[17] 0x018A5EA0, [18] 0x018A5EC0.

### Class WorldUpgradeRuleTree
8 slots at 0x026DEA2C, terminated by the UTF-16 string `PRESET_RESTORE_CONTROLS` at 0x026DEA4C
(WORLD-055). Two constructors, both storing the vtable: `FUN_0165ECD0` (the class ctor, the record's
+0x30) and `FUN_0165EA20` (the variant used when the tree is an embedded member of ValueSettings /
InventorySettings / TypeLevelSettings); dtor body `FUN_0165D010`, deleting dtor slot [00] 0x0165EA50.
Size **0x1c**: +0x00 vptr, +0x04 dword 0, +0x08 shared 4-byte-element array {ptr, u16 flags +0x0c, u16
count +0x0e}, +0x10 dword 1, +0x14 inline vector {ptr, u16 flags +0x18, u16 count +0x1a, **0x10-byte
elements**}. Evidence: ctor writes +0x04/+0x08..+0x0f/+0x10/+0x14..+0x1b; dtor reads +0x08/+0x0c
(refcounted release via FUN_0080ac30) and frees (count(+0x1a) * 0x10) bytes at +0x14 through FUN_0108d7c0;
clone slot [03] 0x01648AD0 copies +0x04 and the +0x08 array with the u16 at +0x0e. Slots [01]/[02]/[04]
empty, [05] 0x0162B4F0 stub -> record 0x029BD010, [06] return 0, [07] 0x01426100 empty.

### Class WorldUpgradeSettingsEffectiveCondition
10 slots at 0x026CBA34, terminated by a zero dword at slot 10 (0x026CBA5C); the next registry vtable
0x026CBA60 starts 4 bytes later (WORLD-056). Ctor `FUN_014D6610`, size **0x0c**: +0x00 vptr, +0x04 u32 0,
+0x08 u16-count vector {ptr +0x04, u16 flags +0x08, u16 count +0x0a} - the class is literally one condition
list. Stream [02] `FUN_014C04B0` resizes that vector (FUN_0105ddb0) and reads every element with
FUN_009f54f0 under attribute hash 0x1ebe2539. [05] 0x014AA990 stub -> record 0x02986580 (size 0x0c);
[07] 0x006DDA60, [08] 0x014C0510 (not a function start in the index - see the gap list), [09] 0x014C0560.

### Class WorldUpgradeMapMarker
27 slots at 0x026A65F8, terminated by the UTF-16 string `Observer` at 0x026A6664; the next registry vtable
(FOVCondition) is at 0x026A6670 (WORLD-057). Ctor `FUN_01265EE0`, size **0x7c**: a 0x74-byte base built by
FUN_0116EDA0 plus one u16-count vector at +0x74 {ptr, flags +0x78, count +0x7a}; stream [02]
`FUN_01256B50` chains the base deserialiser FUN_01158B20, resizes +0x74 (FUN_0105ddb0) and reads each
element with FUN_009f54f0 under hash 0x0984415e. [05] 0x0123A9E0 stub -> record 0x02900918 (size 0x7c);
dtor body FUN_0125F650. 27 slots is the widest upgrade table in the bucket; slots [07]..[26] are still
unread (open questions) so nothing is claimed about them.

## Open questions / next probes
- [ ] **Who owns a `WorldUpgrade*` object?** WORLD-059 proves the classes are inert data; the owner is
  unknown. Next probe: for each descriptor pointer (0x02A36680, 0x028FCCC8, 0x02A1FF48, 0x029BA780,
  0x02981200, 0x02A47428, 0x02916214) search the corpus for `FUN_009fdb00`/`FUN_009f55c0` call sites
  whose argument *descriptor* is that address - a class that reads a WorldUpgrade by attribute name is
  the holder. Also `fn 0x01941370` (the function immediately after the InventorySettings ctor, which
  calls FUN_01426100 / FUN_0193DFA0 and dereferences `[esi+8]`) - candidate consumer.
- [ ] **`WorldUpgradeValueSettings` and `WorldUpgradeTypeLevelSettings` share the two attribute hashes
  0xfbb63e47 and 0x3306cd8e** (WORLD-051/052) but with different per-class descriptors. Are these the
  same logical fields, or two independent fields that happen to hash the same? Next probe: resolve the
  two attribute names in the descriptor lists at 0x02916204/0x02916208 vs 0x02A47414/0x02A47418.
- [ ] **Descriptor `+0x0C` (the per-class pointer in the World value family) is unread.** Every record
  in 0x02765xxx holds a distinct pointer into the 0x01E4D0xx vtable block (e.g. WorldToScreen
  0x02765B78 +0x0C = 0x01E4D1A0, WorldToParentRotation +0x0C = 0x01E4D0E4), spaced 0x10-0x18 apart.
  Those tables are not in `vt_class_map.txt`, so their class is unknown. Next probe: `vt.py 0x01E4D1A0`
  and check whether it is a 4-slot value-accessor interface.
- [ ] **`WorldUpgradeMapMarker` slots [07]..[26] are unread** (27 slots, only 5 read). It has the
  widest table in the bucket because it inherits the whole map-marker/UI interface. Next probe:
  `fn 0x01265F40` (slot 15), `fn 0x01265FA0` (slot 24), `fn 0x00422EB0` (slot 26), `fn 0x0114CAC0`
  (slot 16).
- [x] **CLOSED (wave 4) - `0x014C0510` / `0x014C0560`.** `vt_gap_functions.tsv` lists both as
  `unknown-bytes` with one byte only, but their raw bytes are normal function bodies with a real
  prologue: 0x014C0510 = `0f b7 41 0a 53 56 ...` (`movzx eax,word [ecx+0x0a]` - it reads the
  SettingsEffectiveCondition vector count at +0x0a), 0x014C0560 = `8b 51 04 0f b7 49 0a ...`
  (`mov edx,[ecx+4]; movzx ecx,word [ecx+0x0a]` - it reads the vector pointer +0x04 and the count
  +0x0a). So slots [08]/[09] are the class's own vector accessors, not thunks; the index simply
  lacks them. Same test settles the descriptor stubs: 0x0052D1A0 = `a1 50 39 76 02 c3` =
  `mov eax,[0x02763950]; ret` (WORLD-048).
- [ ] **`WorldUpgradeRuleTree`'s 0x10-byte elements are only half interpreted.** WORLD-061 gives the
  kind tag at element+0x08 (1 or 2) and the argument at element+0x0c; the first eight bytes of an
  element are still unread. Next probe: `fn 0x0163AEE0` and `fn 0x0163AF70` (the two per-kind
  handlers) - they take (element, element+0x0c, param) and will name the element header.
- [ ] **`WorldUpgradeSettingsEffectiveCondition` slots [07] 0x006DDA60 and [09] 0x014C0560 are unread**
  (only [02],[05],[08] read). Next probe: `fn 0x006DDA60`.
- [ ] **`0x014C0510`/`0x014C0560` aside, are the 19-slot upgrade vtables the same interface?**
  Prefix [04],[06],[08]..[13] is byte-identical across ValueSettings, RuleSettings, InventorySettings
  and TypeLevelSettings (0x01243A70, 0x006C7780, 0x01243A70 x2, 0x0169EB60, 0x01243A70, 0x006C7780,
  0x017591A0). Only [00],[02],[03],[05],[07],[14]..[18] differ. Next probe: compare against a
  non-World class with the same prefix to name the interface.
- [ ] **CORRECTION WANTED for ENGINE-FACTS E1** (not edited - out of this agent's write scope): a third
  measured data point exists for the class-record shape. Records reached through vtable slot [05] have
  id at +0x14, instance size at +0x18, ctor at +0x30, attribute-array pointer at +0x04 and u8
  attribute count at +0x56, and `FUN_00a38120` provably allocates [record+0x18] and calls
  [record+0x30]; `FUN_01a66ea0` registers 4172 such records through `FUN_00a3f4c0`. That matches the
  net-mp variant, not the forge variant (WORLD-048/058).
- [x] **CLOSED (wave 3) -- Owner of WorldAmbiance.** `who.py --class WorldAmbiance` returns FUN_0090E900 and FUN_0090F1F0; FUN_00910170 is a bare forwarder to FUN_0090F1F0, and FUN_006ECEE0 installs vtable 0x01E64CE0 then calls it. See WORLD-041.
- [x] **CLOSED (wave 3) -- vt.py over-read.** WORLD-001 is now VERIFIED-DECOMP: WorldAmbiance really is 54 slots (terminated by the string `GlitchDefinition` at 0x025941AC) while WorldAreaParticleData's 86-slot dump is an over-read (its own table is 25 slots, ending where 0x02593F84 begins). See WORLD-001/019/020.
- [ ] **Readers of the WorldAmbiance serialized block are still missing.** `FUN_0090E540` writes +0xb10..+0xb16, +0x8d0/+0x8d4/+0x8d8, +0x9e0/+0x9e4/+0x9e8, +0x9ec/+0x9f0, +0xa20, +0xb00, +0x7e0 and the ctor FUN_0090F1F0 seeds +0xb00..+0xb16, +0x9e0..+0x9e8 and +0x7d0, but no read site was located. Next probe: `fn 0x00911860`, `fn 0x009118D0`, `fn 0x00911A50` and grep `part_00055.c` for `0xb10` / `0xa4c`.
- [ ] **WorldAreaParticleData's own 25 slots are only partly read** (boundary now known, WORLD-020). Unread: [01] 0x009F0AB0, [04]-[13], [15]-[24]. Next probe: `fn 0x0090CB00`, `fn 0x0090CB10`, `fn 0x0090CBB0`, `fn 0x0090E130`, `fn 0x0090E160`.
- [ ] **Fog stack/apply order still not established.** New evidence only narrows it: WorldFog is a parameter block embedded in WorldAmbiance (WORLD-029) and the modifier event carries (5.0f, 1.0f, flag) (WORLD-007). Still unread: which list holds the modifiers and the blend order. Next probe: `fn 0x0082FC40` (WorldFog slot 07) and the consumers of WorldFog +0x30/+0x40/+0x58..+0x68; also `callers 00831a90` and `callers 00832b00` to see which objects own WorldFog.
- [ ] **Portal streaming contract only half-answered.** WORLD-035 gives the nearest-portal query and its filter fields, but the load/unload side is unread: slots [07] 0x00408BA0, [14] 0x004965C0, [23] 0x0049A1C0, [44] 0x0049A360 are not in the corpus. Next probe: `fn 0x004967A0` (slot 48), `fn 0x0049A320` (slot 41), `fn 0x0049A150` (slot 34), `fn 0x0049A1F0` (slot 35).
- [ ] **`vt.py` was broken mid-wave by a concurrent edit** (`NameError: name 're' is not defined` in `refs()`, walk() now takes a `vt_set`). I did not touch it (out of my write scope) and used an inline `py -c` dword walker instead. Whoever owns the tool should add `import re`.
- [ ] **Wave 1 vs wave 3 contradiction to re-check:** WORLD-045 shows WorldDataLayerManager also has a 4-byte-element array at +0x1c (count +0x22) while WORLD-014 documents a 0x14-stride array at +0x08 (count +0x0e). Both are in the same class; the +0x08 array is never initialised by the ctor FUN_00607B30, so it is probably created only on the deserialize path. Next probe: `fn 0x005F8410` again and check whether +0x08 is written before the array is built.


## Verification log
| when | what was checked | tool | result |
|---|---|---|---|
| 2026-10-27 | vtables + 33 function bodies for the 6 wave-1 classes | `vt.py --class ...`, `re_subsystem.py fn 0x...` | 18 claims (17 VERIFIED-DECOMP, 1 UNVERIFIED) |
| 2026-10-27 | owner lookup for WorldAmbiance tick/apply entry points | `gamedb.py callers 009110b0 / 00911ce0 / 00910590` | **0 callers each** -- vtable-only dispatch, owner not yet found (open question 1) |
| 2026-10-27 | scope/queue | `re_subsystem.py info world`, `queue world 6` | 0/26 -> 6/26 |
| 2026-10-27 | wave 3: raw dword walk of 0x025940D4-8..0x025941BC and 0x02593F18..0x02594084 to settle the vt.py over-read question | `py -c` over `vt.PE` (dword + is_code) | WorldAmbiance = 54 slots, terminated by `GlitchDefinition`; WorldAreaParticleData run = 86 dwords but contains 2 further vtable heads -> own table 25 slots (WORLD-001/019/020) |
| 2026-10-27 | wave 3: owner lookup for the 6 wave-1 classes | `who.py --class WorldAmbiance / WorldAreaParticleData / WorldDataLayerManager` | ctor sites found: FUN_0090F1F0, FUN_0090ECD0, FUN_00607B30 (WORLD-041/044/045); open question 1 closed |
| 2026-10-27 | wave 3: 12 new classes, ~30 function bodies | inline `py -c` vtable walk + `re_subsystem.py fn 0x...` + `who.py 0x...` | 6/26 -> 18/26, claims WORLD-024..WORLD-045 (all VERIFIED-DECOMP) |
| 2026-10-27 | wave 3: `vt.py --class WorldTagRules` failed | `vt.py` | `NameError: name 're' is not defined` in `refs()` -- tool edited concurrently by another agent; used an inline walker instead, did not touch the file |
| 2026-10-27 | wave 4: `vt.py --class ...` on all 8 remaining classes | `vt.py --class WorldToScreen / WorldUpgrade*` | upper bounds 17, 32, 10, 19, 19, 19, 27, 19; the 32 was over-read (WORLD-051) |
| 2026-10-27 | wave 4: length proof. Built a `PTR_FUN_<addr>` -> enclosing-function index over all 271 corpus files with an inline `py -c` pass, then walked each vtable dword by dword and flagged slots whose ADDRESS is referenced as a table head | inline `py -c` (`re` on part_*.c + `vt.PE.dword`) | heads found at 0x026AF284, 0x026FF674, 0x0270B6A4, 0x01E4D9B8; zero terminators at 0x02706B4C and 0x026CBA5C; UTF-16 literals `SelectAmmo` (0x026AF2A4), `PRESET_RESTORE_CONTROLS` (0x026DEA4C) and `Observer` (0x026A6664) terminate the rest (WORLD-046/051..057) |
| 2026-10-27 | wave 4: ctor/record extraction. For every class, disassembled vtable slot [05] with capstone | inline `py -c` + capstone over `vt.PE` | every one is `mov eax,[global]; ret`; following the global gives the record with id at +0x14 matching the registry, size at +0x18 and the ctor at +0x30 (WORLD-048/050) |
| 2026-10-27 | wave 4: disassembly of the 8 ctors and 8 dtors instead of trusting the unprototyped decompiles (`in_ECX` hides which member the call targets) | inline `py -c` + capstone | exact field offsets for all layouts (WORLD-047/051..057), and the `add ecx,<off>; jmp` forwarders (WORLD-060/062) |
| 2026-10-27 | wave 4: `who.py --class` for the 7 WorldUpgrade classes | `who.py` | exactly 2 references each = ctor + dtor body; no other instantiator (WORLD-059) |
| 2026-10-27 | wave 4: `vt_gap_functions.tsv` cross-check for 0x014C0510, 0x014C0560, 0x0052D1A0, 0x012B4170/80/4270, 0x00408BA0, 0x004965C0 | inline `py -c` read of the TSV | all listed as `unknown-bytes` (1 byte) but the raw bytes are real bodies/stubs: `movzx eax,word [ecx+0xa]`, `mov eax,[0x02763950];ret`, `add ecx,0x18;jmp` -- the TSV's 1-byte verdict is not evidence of a thunk |
