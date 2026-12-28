# Formats

The binary formats this project must read, and eventually write. Every constant carries its
source. Where a source conflicts with another, the conflict is recorded rather than resolved
silently.

Sources, abbreviated throughout:

- **[FORGE]** = `D:\AC4-RE\ac4tweaker\related\AC4-FORGE.md` — verified directly against **retail
  AC4 PC bytes**, all 25 forges, 2026-11-16. Highest authority in this document.
- **[TWEAKER]** = `D:\AC4-RE\ac4tweaker\AC4TWEAKER.md` — AC4Tweaker 2.3 against `AC4BFSP.exe`
  1.08, live in-game verification.
- **[MODELS]** = `D:\AC4-RE\ac4tweaker\related\AC4-MODELS.md` — resource bodies, describes
  AnvilToolkit's `ACBlackFlag.schema` as the field-order source.
- **[OCEAN]** = `D:\AC4-RE\ac4tweaker\related\AC4-OCEAN.md`.
- **[ANVIL]** = `anvil-formats` (Rust) + engine-wiki — **Riders Republic / Shaun White only, not
  AC4**. Used only as corroboration and as a shape to test against.
- **[PS3]** = the PS3 DWARF symbol/name lists — **names only, never offsets**.

Anything marked `HYPOTHESIS:` is unproven and names the test that would settle it.

---

## 1. The forge container (AC4, version 27) — [FORGE]

All 25 retail PC forges are **version 27**. 64-bit little-endian throughout.

### 1.1 File header

| Offset | Type | Value | Meaning |
|---|---|---|---|
| `0x0000` | `char[9]` | `"scimitar\0"` | magic |
| `0x0009` | `u32` | `27` | version |
| `0x000D` | `u64` | `1050` (`0x41A`) | data header offset |
| `0x0015` | `u64` | `16` | unknown |
| `0x001D` | `u32` | `1` | unknown |
| `0x0021` | — | zero | padding to `0x41A` |

### 1.2 Data header, at `0x41A`, 44 bytes

| Offset | Type | Meaning |
|---|---|---|
| `+0x00` | `u32` | `entry_count` |
| `+0x04` | `u32` | `2` |
| `+0x08` | `u8[12]` | zero |
| `+0x14` | `i32` | `first_free_index` (−1) |
| `+0x18` | `i32` | −1 |
| `+0x1C` | `u32` | `max_entries_per_set` = **5000** |
| `+0x20` | `u32` | `fileset_count` |
| `+0x24` | `i64` | `first_fileset_offset` = `1094` |

### 1.3 FileSet header, 48 bytes, singly-linked list

| Offset | Type | Meaning |
|---|---|---|
| `+0x00` | `u32` | `n_entries` (≤ 5000) |
| `+0x04` | `u32` | `2` |
| `+0x08` | `i64` | index table offset (= set + 48) |
| `+0x10` | `i64` | next FileSet offset (−1 = end) |
| `+0x18` | `i32` | first index (= set × 5000) |
| `+0x1C` | `i32` | last index |
| `+0x20` | `i64` | info table offset (= index + 5000×20) |
| `+0x28` | `i64` | info table end (= info + 5000×192) |

**The table space is always reserved for 5000 slots.** Trailing zero-filled slots are normal and
must be ignored — and, on write, preserved.

### 1.4 Index record, 20 bytes — and Info record, 192 bytes

Index (`+0x00` `i64` absolute offset, `+0x08` `u64` `file_id`, `+0x10` `i32` `size_on_disk`) and
info records **correspond by position**. The two id fields are not a join key.

Info record fields that matter:

| Offset | Type | Meaning |
|---|---|---|
| `+0x00` | `i32` | `size_on_disk` |
| `+0x04` | `u64` | UMAC hash |
| `+0x0C` | `i32` | engine version (0) |
| `+0x10` | `u32` | `type_hash` — class hash of the root resource |
| `+0x1C` | `i32` | next index |
| `+0x20` | `i32` | prev index |
| `+0x24` | `i32` | parent |
| `+0x28` | `u32` | timestamp |
| **`+0x2C`** | **`char[128]`** | **name**, NUL-terminated |
| `+0xAC` | — | scc status data |
| `+0xB0` | `u64` | meta file key |
| `+0xBC` | `u32` | is_hidden |

Special entry: `file_id` **16** / `GlobalMetaFile`, type 0, is always **entry 0** and is 280 bytes.
Skip it when iterating resources.

Data blobs begin after the info tables (in `DataPC`: offset **1941143**) and are packed
back-to-back — **not aligned, and not in index order**. **Each forge is padded to a 32 KiB
multiple.**

### 1.5 Per-resource payload

A resource's `size_on_disk` covers this whole structure:

| Field | Type | Meaning |
|---|---|---|
| `prefetch_len` | `u32` | length of the prefetch block |
| prefetch | `u8[prefetch_len]` | FilterTable + `u16 count` + PrefetchFileInfo[] (4 bytes each; empty in practice) |
| header table | Container | compressed |
| data stream | Container | compressed |

The two containers end **exactly** at `size_on_disk`. That exactness is a strong assertion to test
against — see the verification plan in §7.

### 1.6 Container = `CompressedFileData`

| Offset | Type | Value | Meaning |
|---|---|---|---|
| `+0x00` | `u64` | `0x1004FA9957FBAA33` | magic (bytes `33 AA FB 57 99 FA 04 10`) |
| `+0x08` | `i16` | `1` | version |
| `+0x0A` | `u8` | `0` | algorithm |
| `+0x0B` | `u16` | `0x8000` | max uncompressed block |
| `+0x0D` | `u16` | `0x8000` | max compressed block |
| `+0x0F` | `u16` | — | `block_count` |
| — | `{u16 uncompressed; u16 compressed}[block_count]` | — | block table |
| — | per block: `u32 checksum`, then `u8[compressed]` | — | data |

- **Checksum** = Adler-32 of the **stored** bytes, initial value **0**
  (`zlib.adler32(block, 0)`; the source calls this `lzo_adler32(0, …)`).
- **Compression:** if `compressed == uncompressed` the block is stored raw; otherwise **LZO1X**
  (plain `lzo1x_decompress`). **AC4 does not use LZO2A** — that was AC2. *(Contrast: [ANVIL] RR
  uses zstd, Shaun White uses LZO2A, which is exactly why [ANVIL] cannot be trusted blindly here.)*
- Blocks are ≤ 32 KiB.

### 1.7 The two decompressed streams

**Header table** (container 1): `u16 count`, then `{u64 file_id; u32 record_size; u16 flags(0)}`
— 14 bytes each. Retail forges have **no trailing LZMA metadata block**; the `MetaData.EndMagic`
block is **added only by AnvilToolkit repacks**. A writer must therefore *add* it, and a reader
must tolerate both.

**Data stream** (container 2): `count` records, each:

| Field | Type | Notes |
|---|---|---|
| `class_hash` | `u32` | `zlib.crc32(class_name)` |
| `body_size` | `i32` | |
| `name_len` | `u32` | encrypted if `(name_len >> 24) != 0` — **never seen in AC4** |
| `name` | `u8[name_len]` | **no NUL** |
| prefix | `u8` | `0x00` common; `0x01 u8[3] u32 N {u64 a; u32 b}[N]` for Animation |
| body | — | `u8 1`, `u64 file_id`, `u32 class_hash`, then the class-specific object |

`record_size = 12 + name_len + len(prefix) + body_size`. **The root resource is the first
record.**

### 1.8 Serialization primitives — [FORGE], [MODELS]

- **`ObjectPtr`**, tag byte 0–4: `0`/`4` present object, `3` null, `2 + u64` back-reference.
- **`Reference`**, **10 bytes**: `+0x00 u8 = 01`, `+0x01 u8 mode (1 observed)`, `+0x02 u64` class
  id. Null is `03` + nine zero bytes.
- **`DynamicProperty`**: `u32 DataType, u32 Type, u32 0, value`.
- **`Object`**: `u64 id` + `u32 class`; some classes add 1–4 extra bytes.
- **`LString`**: `u32 len` + chars.
- **Resource body prologue**: `u8 1`, `u64 file_id`, `u32 class_hash` = **13 bytes**. All field
  offsets in [MODELS] are relative to the start of this prologue.

### 1.9 Name resolution

Class hashes are `zlib.crc32(class_name)` (polynomial `0xEDB88320`, init and final-xor
`0xFFFFFFFF`), matching both AnvilToolkit's `CRC32.cs` and the class-info `+0x14` field in the
executable. Independently corroborated: `zlib.crc32("NavigationManager")` = **`0x09B9C3F3`**, which
is the value `AC4TWEAKER.md` documents separately (C30).

**There are two different name dictionaries, and conflating them is an error this project already
made once (C5). They are not interchangeable.**

**(1) `D:\AC4-RE\ac4tweaker\hashes\Hashes.hl` — 22,947,626 bytes — is *not* compressed.**
It is an **uncompressed record list**:

```
u32 count          (0x000C8345 = 820,037)
repeat count times:
    u32 crc32      the class/name hash, stored inline
    u16 len
    char name[len] (no NUL)
```

Verified: parsing consumes exactly 22,947,626 bytes, equal to the file length. First record
`(206135560, "FB_Brain_M")`, last `(3000560144, "ZSTART")`. Because each record carries its own
`crc32`, lookups are a direct map and nothing needs to be hashed at read time.

The first bytes are `45 83 0C 00` (the count), and the head is plaintext — `0A 00 46 42 5F 42 72 61
69 6E 5F 4D` is `len=10, "FB_Brain_M"`. Any LZMA recipe fails on this file: `FORMAT_RAW` with
`FILTER_LZMA2` at offsets 0/1/2/4/8/16/32, `FORMAT_ALONE`, `FORMAT_XZ`, and a brute-force scan of
every offset in the first 64 KB were all tried and all failed.

**Caveat that matters more than the format: this dictionary is multi-game.** It contains names from
other titles and engines that share the container — `RuneForge`, `IRuneForgeItem`,
`AAE_HephaistosForgeFullyUpgraded`, `AssaultVehicleNavMeshPatching*`, `SpaceWorldMultiForgeData`.
**A hit in `Hashes.hl` is therefore not evidence about AC4.** For AC4 facts use the AC4-specific
sources: `ps3_pubnames.txt` (467,566 demangled AC4 symbols) and `crc_all.txt` (166,368 AC4 CRC
names).

**(2) AnvilToolkit's *embedded* `hashes.hl` is the fast-lzma2 frame.**
*That* is the file the `fast-lzma2` recipe in [FORGE] L175-176 describes: one property byte followed
by a raw LZMA2 stream, decompressing to **276,086 names**, each stored three times in differing
cases.

```python
import lzma  # AnvilToolkit's embedded hashes.hl — NOT D:\AC4-RE\ac4tweaker\hashes\Hashes.hl
names = lzma.LZMADecompressor(
    format=lzma.FORMAT_RAW,
    filters=[{"id": lzma.FILTER_LZMA2, "dict_size": 1 << 28}],
).decompress(open("hashes.hl", "rb").read()[1:]).split(b"\0")
```

---

## 2. Resource bodies: Entity, placement and scene composition

### 2.1 Entity — class `0x0984415E` [MODELS]

Body, after the 13-byte prologue:

1. **Hierarchy** — `ObjectPtr` tag 3 = null, or tag 0 = object + `Mat44` + `HierarchyHandle`.
2. **GlobalMatrix** — **16 × `f32`, row-major** (DirectX convention).
3. component count, then the components.

### 2.2 Visual — class `0xEC658D29` [MODELS]

The component that carries placement detail. Its tail holds `DisplayOrder`, **`MirrorAxis`**
(0 none, 1 X, 2 Y, 3 Z), `f32 FloorOffsetFromPivot`, `f32 FloorOffsetBias`.

Two traps: mirrored parts **reuse** the right-hand meshes via `MirrorAxis` — do **not** also
reverse indices; and `FloorOffset*` is what actually seats an object on the ground, so ignoring it
leaves props floating or buried.

### 2.3 LODSelector — class `0x51DC6B80` [MODELS]

Five LODDescriptors, 35 bytes each; `lod0` is descriptor 0.

### 2.4 Scene composition — the real scenery model [MODELS]

**Scenery is not a flat list of objects.** It is assembled at load time by the
BuildTable / EntityBuilder / EntityGroupBuilder system:

- **`Column`** (`0x36839608`) — a slot with `ColumnID`, a `Pass`/ApplyPass enum, and a
  `TargetProperty` **PropertyPath**.
- **`Row`** (`0x348B28D6`) — per-column data, plus `Weight`, `Tag`/`EngineTagSave`,
  `PossibleTags`.
- **`RowSelector`** — explicit `RowSelection` row picks in other tables, tags, weights.
- **`EntityBuilder`** (`0x971A842E`) — holds a **Template `Entity` reference**, plus
  `TemplateOverrides` and a `Tables[]` of sub-tables.
- **`EntityGroupBuilder`** (`0xAADF2263`), **`EntityGroup`** (`0x3F742D26`),
  **`BuildTable`** (`0x22ECBE63`).

`PropertyPath` navigates deep into components — e.g.
`Entity → Components[class == EntityAI] → Faction`.

**The rules that govern the built result** (these are authoring semantics a map editor must
model, not incidental details):

- The builder spawns its Template **at the builder's current world matrix**; the template's own
  `GlobalMatrix` is **authoring data and is ignored at spawn**.
- Row choice follows a priority order, not a single lookup.
- Visuals named `"Proxy"` are **dropped**.
- Exact duplicates — same mesh, transform and active state — are **dropped**.
- Upgrade tiers are keyed on `Level<N>` / `Lvl<N>` names plus an `UpgradePolicy`.

**Consequence:** the naive model "there is a list of placed props and I edit their transforms" is
wrong for anything generated through BuildTables. A scenery editor must distinguish authored
fixed objects from builder-generated ones, or edits will silently not appear.

### 2.5 Collision is forge data, not Havok [TWEAKER]

`InertComponent 0x0E5A450A`, `RigidBodyComponent 0xC177D702` (Shape at `+0xF0`),
`MeshShape 0xB22B3E61`: `+0x4C/+0x50` Vertices (12 bytes each), `+0x58/+0x5C` triangle indices,
`+0x64/+0x68` index material data, `+0x70/+0x74` triangle materials.

> "There is no need to walk the render mesh or reach Havok." — [TWEAKER]

That is a major simplification: collision geometry is directly readable from the forge body.

---

## 3. Live world and entity model (AC4 PC) — [TWEAKER]

This is the **in-memory** model. It matters because it is the only AC4-specific authority on
entity structure, and because it is the reference for validating anything read off disk.

### 3.1 World and the entity list

```
Tweaker_GetWorld  0x54D4D0  ==  *(0x2AC1630 + 0x50)
World class crc   FBB63E47   (class-info 0x27A2710)
World+0x80        HandleContainer*[]   (entity list)
World+0x84        count
```

**HandleContainer** — `+0x00` obj ptr, `+0x04`/`+0x08` refcounts, `+0x0C` **u64 ObjectID**.
Null handle is `*(void**)0x27F3F90`.

**Entity test:** `*(u32*)obj == 0x1E4CE90` (vtable).

### 3.2 Entity layout

| Offset | Meaning |
|---|---|
| `+0x04` | flags |
| `+0x08` | hierarchy |
| `+0x10 .. +0x4F` | **GlobalMatrix 4×4**, translation at `+0x40`/`+0x44`/`+0x48` |
| `+0x50` | flags: `1` SkipGroupMatrixUpdate, `8` IsVisible, `0x40` IsStatic, bits 20–22 LOD |
| `+0x54` | flags2; **Entity Category = `(+0x54 >> 14) & 0x1F`** |
| `+0x5C` | associated world |
| `+0x60` | **components array** |
| `+0x64` | `u16` capacity (mask `0x3FFF`) |
| **`+0x66`** | **`u16` count** |
| `+0xF1` | IsOccludedInOpaque |

> **Never port PS3 offsets.** The PS3 build reads this component count at `+0x64`; the PC build
> reads `+0x66`. `docs/ops/RE-PS3-MAP.md` is explicit that any PS3 offset is a hypothesis for PC
> until re-confirmed on PC.

### 3.3 Components and the reflection descriptors

```
Tweaker_Entity_GetComponentByClass  0x5200C0(entity, class_info)
```

Binary search over components **sorted by class-id range** (`class_info+0x2C`/`+0x2E`).

Class-info: `+0x0C` name (`char*`), `+0x14` class crc, `+0x18` size, **`+0x54` `u16` descriptor
count**.
Descriptor (0x20 bytes): `+0x04` name crc, **type = `(+0x0C >> 16) & 0x3F`**,
**offset = `+0x10 >> 18`**.

**The descriptors exist but there is no generic getter or setter.** [TWEAKER] states plainly that
its property viewer is *not* a generic reflection walker — it has four hand-written viewers
(`SkeletonComponent`, `LiteRagdollComponent`, `Visual`, material DynamicProperties) and shows only
Enabled/Flags for the rest. **A map editor must build the descriptor walker itself.** This is a
first-class subsystem: it is what turns the descriptor table into typed reads and writes over a
component body.

### 3.4 Runtime write paths (narrow, but real)

| Function | VA | Effect |
|---|---|---|
| `Tweaker_Entity_SetGlobalMatrix` | `0x528200` | sets matrix, `+0x50 \|= 0x20000`, propagates to children |
| `Tweaker_Entity_OnFlagsChanged` | `0x50E8A0` | apply flag edits |
| `Tweaker_Component_SetEnabled` | `0x7130C0` | toggles `comp+4 & 0x4000000` |
| reflection flags | `0x87FFD0` | `*(entity + 0xB0)` |
| `Tweaker_Entity_OnShadowFlagsChanged` | `0x50A6D0` | |
| `Entity::addVisual` | `0x528300` | |
| `EntityBuilder::BuildEntityWithSelector` | `0x5FAC00` | used by AC4Coop to spawn |

### 3.5 Terrain, streaming and navigation anchors [TWEAKER]

| Location | Meaning |
|---|---|
| `World+0x4C` | loading-grid present flag |
| **`World+0x6F4`** | **cell size** — measured in game at **2 m** |
| `World+0x6F8` / `+0x6FC` | grid origin x / y |
| `World+0x700` | z |
| `World+0x704` | cell count |
| `World+0x808` | → loader |
| `World+0xE4` | range |
| `World::m_FloorHeightData.m_CellSize` | heightfield cell size |

Loading-range hook at `0x4065A0`; range multipliers captured at `0x94B98E` and `0x5D5E43`.

**NavMesh is a runtime structure, not a forge resource type seen so far.** `NavigationManager`
class-info `0x275BA28`; `+0x88` navmesh pointer array, `+0x8C` count; each entry `+0x18` is an
array of **0x130-byte cells** with a `u16` count at `+0x1E`.

> **Open question:** if navmesh is runtime-generated from collision, a new island's collision mesh
> may be enough and no navmesh file needs authoring. If it is authored, there is a second
> subsystem. This is unresolved — see `docs/CLAIMS.md` C11.

---

## 4. Terrain — [ANVIL], with an AC4 cross-check

**Status: this entire section is `VERIFIED-SOURCE` against Riders Republic and Shaun White, and
`HYPOTHESIS` for AC4.** The one AC4 datapoint that supports transfer is the 2 m cell size, below.

### 4.1 Three separate representations, one shared world side

The world is **16,384 m on a side**. Three distinct structures describe it, and it is a common
mistake to conflate them:

1. **`FloorHeightData`** — a **whole-world raster**, `8192 × 8192` cells at **2 m/cell**, x and y
   from **−8192 to +8192 m**. This is the coarse height floor.
2. **`TerrainNodeLayer`** — a **nine-level quadtree** addressing `TNLChunk`s. Each leaf (level 8)
   covers **64 m**, so level 8 has `256 × 256` nodes and the side is `256 × 64 = 16,384 m`,
   matching the floor grid.
3. **`World` / `GridPartition` / `GridCellDataBlock`** — a **resource listing** per cell, **not
   height data at all**. A cell does not store its height; the grid only says which resources the
   cell owns.

### 4.2 `FloorHeightData` detail

Body: `01 00 00 00`, then `f32` cell side (**2.0** in the reference world, `0.0` in an empty
world), then `00`; then `(dx/4) × (dy/4)` blocks of **8 bytes**, rows along x: `u16 lo`,
`u16 hi`, `u32` holding **sixteen 2-bit indices**, where cell `(r, c)` uses bits `2*(4r + c)`.

Reconstruction: **`height = lo + (hi − lo) * index / 3`**. Every block satisfies `lo ≤ hi`
(checked across all 4,194,304 blocks).

Then a **51-byte trailer**: `u32 0`; `f32` height scale **`0.0618794`** (bits `0x3D7D7540`, metres
per word step); `f32` `338.86`; `float2` origin `(−8192, −8192)`; `f32` stored Z origin `−3584`;
`u32 0`; `u32[2]` dims `8192, 8192`; then 15 further bytes (`01 01`; `u32 4`; `f32 2`; `01`;
`u32 1`).

Cell placement: `x = origin_x + cell_side × column` (row runs along y).

### 4.3 `TerrainNodeLayer` and `TNLChunk`

`TerrainNodeLayer` body: byte `1`; `u32` count `n`; `n` × **25-byte items**; then the count again
as `u32`. Item layout: `u16` stored word; 10-byte prefix; `u32` **quadtree position** at offset
`0xC`; `u08`; `u64` **TNLChunk ClassID** at offset `0x11`.

Quadtree addressing: level `L` starts at index `(4^L − 1)/3` with a local index row-major over
`2^L` columns; a node covers `1/2^L` of the world's side.

`TNLChunk`: `01`; `u32` (body length − 5); `u16` **`0xFEED`**; `u16` **tag**; then **nine**
length-prefixed blocks (`u32` length + bytes); `f32 a`; `f32 b`; a 32-byte mask. **Leaf** chunks
append a **tenth** block.

Tag decode: version = `tag & 0x3FF` = **`0x14`**; flags = `tag & 0x7C00` = **`0x1C00`**; bit 15
set means a tenth block. So **`0x1C14` = internal** and **`0x9C14` = leaf**.

**Per-block destination:**

| Block | Destination |
|---|---|
| 0 | Height residuals → 132×132 heights |
| 1 | LZ4 planar BC1 → far colour `t17` |
| 2 | Material ID → low byte of `t16` |
| 3 | Region/flags → high byte of `t16` (low nibble is region) |
| 4 | Grass weight — constant **`0x60`** |
| 5 | Grass group override; **`0xFE`** = use the material's group |
| 6 | Constant zero, not copied |
| 7 | Third channel of `t18`; coarse nodes force `0xFF` where block-3 bit **`0x20`** is set |
| 8 | LZ4 planar BC4 → `t19` (occlusion multiplier) |
| 10 (leaf only) | Height-coded physics snow depth, subtracted as `value/255` metres |

### 4.4 The compression — this is the hard part

Blocks 0 and 2–7 begin with a little-endian `u32 N`. **Bytes 4..N (call it `A`) are decoded by an
H.264 CABAC arithmetic decoder**: range **510**, **50 contexts** initialised to state 0 / MPS 0,
using the ITU-T H.264 Tables 9-44 and 9-45. In the executable the runtime tables sit at RVA
**`0x292BDF0`** (`rangeTabLPS`) and **`0x292EF70`** (`transIdxLPS`).

The remainder (`B`) supplies **big-endian raw bits**. For rasters, `B` begins with a `u32` chunk
length, a `u32` palette count and the palette bytes; samples then traverse an **order-8 Hilbert
curve** (first step +x) clipped to 132×132. A context-8 decision marks uniform chunks; ranks are
`2^k + suffix` with a one-based symbol list and the standard move-to-front swap (rank > 1 swaps
with rank/2).

Heights: **17,424 values** (132×132), unary prefix `min(j, 15)`, `v = 2^k − 1 + suffix`, signed as
`(v+1)/2` when odd and `−v/2` when even. **World height = `decoded × 5000 × 2^(8 − L − 20)`.**

Each tile is a **128-sample core plus 4 shared samples = 132×132**, with the physical sample origin
offset by **(2, 2)** inside the tile. BC tiles decompress to **8,712 bytes = 1,089 eight-byte
blocks** (planar, requiring re-interleaving to BC1/BC4).

**Implication for planning:** implementing a CABAC decoder is a well-specified but non-trivial
piece of work — it is a bit-exact port of a published standard's arithmetic coder, which is
*tractable and testable* (round-trip against real tiles) but is on the critical path for the
terrain feature. It is not a place to improvise. See `docs/ROADMAP.md` for how this is sequenced.

### 4.5 The AC4 cross-check

| Quantity | [ANVIL] (Riders Republic) | AC4 (live memory) |
|---|---|---|
| terrain cell size | **2 m** | **2 m** (`World+0x6F4`) |
| world side | 16,384 m | *not yet measured* |

Two independent lineages agreeing on a 2 m cell is the strongest evidence available that AC4's
terrain layer belongs to the same structural family. It is **corroboration, not proof** — the
cheapest falsification is to read a real `FloorHeightDataChunk` body out of
`DataPC_CaribbeanSea` and check the trailer (cell side `2.0`, origin `−8192, −8192`, dims
`8192, 8192`) against AC4 bytes. That test is phase-0 work and should be done before any terrain
code is written. Recorded as `docs/CLAIMS.md` C7.

### 4.6 Ocean coupling — [OCEAN] + [ANVIL]

The ocean is **two looping FFT layers**, not Gerstner waves. Retail Layer 0 has WorldSize/TileSize
**128 / 128 m** and TileResolution **128**.

`OceanTopology` (`0xCC8E6FD5`), `OceanTopologyRegionLayout` (`0x027D5B20`) and
`LocalOceanTopologyInfo` (`0x027D5C40`) hold the **shallow-water and shore masks**. Retail copies
of the ocean entity `GEN_Ocean_001` are at `DataPC_CaribbeanSea Cell21844_DataBlock` (record #6),
`DataPC_Kingston Cell01364_DataBlock` (#689) and `DataPC_Intro INT_CAR_Ocean_001`.

**Constraint:** any terrain edit that moves a coastline must keep the ocean topology masks
consistent with the new terrain, or the shoreline will be visibly wrong. This couples the terrain
subsystem to the ocean subsystem and is a phase-ordering input, not a polish item.

---

## 5. The world container: `DataPC_CaribbeanSea` — [FORGE]

`DataPC_CaribbeanSea` **is** the open world. It contains:

- `GridCellDataBlock` — **6531** instances
- `Mesh`, **`TerrainChunkMesh`**
- `StreamableAnimationDataBlock` (cinematics)
- the **`World`** — 1 instance
- the **ocean**

[ANVIL] corroborates the shape at scale: its reference game has GridCellDataBlock **66,359**,
GridPartition **8**, World **4**, and 1,301,684 stored entries across 905 distinct type ids.

Grid structures, per [ANVIL]:

- **World** body: `01`, `u32` GridDescription count, then per description `u64` id with marker
  **`0xAFE5F9B4`**, then a **GridLayout**: `u64 0`, marker **`0x7DB083ED`**, a run of `u16`
  (5 in base forges, 4 in patches), five `i32`, 3 bytes, then a reference to its GridPartition.
  (The five `i32` names come from AnvilToolkit's AC schemas, i.e. a **tool claim**.)
- **GridPartition**: `01`, `u32` level count, `u32` cell count `c`, then `c` cells of `u64 0`,
  marker **`0x3435AD40`** (GridCell), `00`, `u64` (GridCellDataBlock ClassID or 0), then `u32 0`.
- **GridCellDataBlock**: `01`, `u32` count `n`, `n` references, `u32` (n − GIDynResources),
  `u64` (its cell's number, or a DataLayer ClassID).
- **`Cell`** = level (0 finest) + column + row + its square in the horizontal plane.

### 5.1 Coordinates and conventions — [MODELS]

- **Metres, Z-up, right-handed.** Ships' bows point along **+Y**.
- **UVs must not be V-flipped.**
- `MirrorAxis` on Visual handles mirrored parts — do not also reverse indices.
- Entity `GlobalMatrix` on disk is **row-major**; [ANVIL] reports **column-major** for its engine
  generation. **This is a genuine discrepancy to test**, because transposing it silently produces
  a scrambled but plausible-looking world. Recorded as `docs/CLAIMS.md` C12; the test is a known
  object at a known position.

---

## 6. Class ID table

Verified CRC-32 values. A `—` means the name is confirmed present but the hash was not captured.

| Class | Hash | Class | Hash |
|---|---|---|---|
| `Entity` | `0x0984415E` | `World` | `0xFBB63E47` |
| `EntityBuilder` | `0x971A842E` | `DataLayer` | `0x41813744` |
| `EntityGroupBuilder` | `0xAADF2263` | `GridCellDataBlock` | `0xAC2BBF68` |
| `EntityGroup` | `0x3F742D26` | `DynamicMesh` | `0xF4BBBB9E` |
| `BuildTable` | `0x22ECBE63` | `ClutterMeshData` | `0xEEED0831` |
| `Column` | `0x36839608` | `OceanTopology` | `0xCC8E6FD5` |
| `Row` | `0x348B28D6` | `OceanMesh` | `0xE57B43C5` |
| `LODSelector` | `0x51DC6B80` | `Visual` | `0xEC658D29` |
| `MeshShape` (collision) | `0xB22B3E61` | `InertComponent` | `0x0E5A450A` |
| `Mesh` | `0x415D9568` | `RigidBodyComponent` | `0xC177D702` |
| `Material` | `0x85C817C3` | `VisualOceanComponent` | `0x027EC438` |
| `TextureSet` | `0xD70E6670` | `OceanWorldComponent` | `0x027DEDF8` |
| `Skeleton` | `0x24AECB7C` | `OceanAmbianceSettings` | `0x027E3C60` |
| `TerrainChunkMesh` | — | `TerrainLargeMeshComponent` | — |
| `FloorHeightDataChunk` | — | `TerrainLargeMeshChunkComponent` | — |
| `TerrainPatch` | — | `TerrainChunkMeshInstanceData` | — |
| `DataLayerManager` | — | `GlobalNavigationManager` | `0x09B9C3F3` |
| `GlobalMapMarkerManager` | — | `NavigationManager` (ci `0x275BA28`) | — |

Component class ids are **41-bit** in the newer engine generation [ANVIL] — worth checking before
assuming a 32-bit component id field.

---

## 7. Verification plan for phase 0

Each item is a concrete, falsifiable test. These are the tests that convert the `HYPOTHESIS`
entries above into facts.

1. **Container round-trip.** Walk a forge, decompress every block, and assert the two containers
   end **exactly** at `size_on_disk` for every resource in `DataPC_CaribbeanSea`. Any mismatch
   means the prefetch or block-table model is wrong.
2. **Adler-32.** Recompute `zlib.adler32(block, 0)` over stored bytes and compare to the stored
   checksum for **every** block. A single mismatch falsifies the checksum model.
3. **Forge padding.** Assert each forge's size is a multiple of 32 KiB.
4. **Terrain.** Locate a `FloorHeightDataChunk` in `DataPC_CaribbeanSea`; assert cell side reads
   `2.0`, origin `(−8192, −8192)`, dims `8192, 8192`, and that every block has `lo ≤ hi`. This is
   the decisive AC4-vs-Riders-Republic test (C7).
5. **Matrix order.** Read a known object's `GlobalMatrix` off disk and compare against its live
   value in memory (row-major per [MODELS], column-major per [ANVIL]). Resolves C12.
6. **Name resolution.** Parse `ac4tweaker\hashes\Hashes.hl` as the uncompressed record list (assert
   the count is 820,037 and that the parse ends exactly at the 22,947,626-byte file length), then
   confirm a sample of forge `type_hash` values resolve to real class names — cross-checked against
   `crc_all.txt`, **not** against `Hashes.hl` alone (it is multi-game).
7. **Repack fidelity.** AnvilToolkit-style: repack a forge **with no data changes** and byte-compare
   against the original, except for documented deltas (`MetaData.EndMagic`, timestamps). This is
   the prerequisite for trusting any write.

## 8. Open conflicts and unknowns

| # | Question | Status |
|---|---|---|
| C2 | Broadside's 32-bit AC4 forge layout vs the verified 64-bit v27 layout | unresolved; the 2026 direct verification is authoritative |
| C7 | Does AC4's terrain use the `FloorHeightData` / TNL structure at all? | corroborated by the 2 m cell; **unproven** |
| C11 | Is navmesh authored data or runtime-generated from collision? | unproven; decides whether new terrain needs a navmesh authoring path |
| C12 | Entity `GlobalMatrix` row-major or column-major? | contradictory between [MODELS] and [ANVIL] |
| C13 | Does AC4's TNL chunk compression use the same CABAC scheme? | unproven; RR/SWS only |
| C14 | Which forge holds the terrain for a *specific* playable area? | `DataPC_CaribbeanSea` is the open world; per-island mapping unverified |
