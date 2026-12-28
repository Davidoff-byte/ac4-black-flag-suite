# Prior art

Everything that already exists that this project can reuse, and — with equal importance — what
provably does **not** exist, so that no later phase assumes a tool that is not there.

Compiled 2026-12-04 from four independent recon passes (local disk search, web + GitHub search,
and direct reads of the reference documents).

---

## 0. Path corrections (read this first)

Several paths that the standing project notes assert exist **do not exist anywhere on this
machine**. Nothing was named the same under a different directory.

| Asserted path | Status | What actually exists |
|---|---|---|
| `bf-coop\ops\RULES-RE.md` | **MISSING** | rules are effectively reproduced in `AGENTS.md` and `docs/ops/LESSONS.md` inside the clone |
| `bf-coop\ops\tools\known.py` | **MISSING** (no `known.py` anywhere on `C:` or `D:`) | nearest analogue is `tools/crc_names.py` |
| `bf-coop\ops\.gamedb\index.sqlite` | **MISSING** (no `index.sqlite`, no `.gamedb`) | no code index exists; use the IDB |
| `bf-coop\ops\EVIDENCE-INDEX.md` | **MISSING** | evidence is indexed implicitly by `docs/ops/CLAIMS.md` |
| `bf-coop\ops\LINE-OF-WORK-2026-11-26.md` | **MISSING** | current state is `docs/STATUS.md` |
| `bf-coop\AGENTS.md` (project root) | **MISSING** | exists only inside each clone |
| `Default Project\AGENTS.md` | **MISSING** | the root holds only `projects\` |
| `D:\AC4-RE\...` | **present** | see §4 |

`METHOD`: recursive filename search (`known.py`, `RULES-RE.md`, `EVIDENCE-INDEX.md`,
`LINE-OF-WORK*`, `index.sqlite`, `.gamedb`, `AGENTS.md`) across
`C:\Users\Administrator\Documents\Default Project` and `D:\AC4-RE`.
`COVERED`: both directory trees, all depths.
`NAMES`: the seven filenames above.

**Consequence for this project:** do not reference the missing documents. Treat
`docs/CLAIMS.md` here as the authoritative ledger for this project and
`AC4Coop-travel\docs\ops\CLAIMS.md` as prior art.

### Where the co-op project actually lives

`bf-coop\` itself contains **only** `.claude\`. The real source is in two **orphaned git
worktrees**:

```
bf-coop\.claude\worktrees\travel-together-f44d86\projects\assassins-creed\bf-coop\ref\AC4Coop-travel
bf-coop\.claude\worktrees\walk-partner-ship-5e7936\projects\assassins-creed\bf-coop\ref\AC4Coop-walkship
```

Both are orphaned: each `.git` file points at
`bf-coop\ref\AC4Coop\.git\worktrees\<name>`, and that main clone **does not exist**. Every `git`
command in them fails with `fatal: not a git repository`. They are readable checkouts and nothing
more; they cannot be committed to or fetched from. `AC4Coop-travel` is the newer (v2) tree.

---

## 1. Does a map/terrain/world editor already exist? — **No.**

**No world, map, level or terrain editor exists publicly for any AnvilNext title** — AC3, AC4,
Rogue, Unity or Syndicate. Every community tool is asset-centric, and for world data every one of
them is **read-only**.

`METHOD`: web search across many phrasings; GitHub repository and code search; direct inspection
of the AnvilToolkit resources wiki, ACExplorer, ACViewer and ScriptEngine; Nexus Mods listings for
AC4 world-content mods; and a full local-disk search of `D:\AC4-RE`.
`COVERED`: the public AC/AnvilNext modding tool ecosystem and its documentation, and the local RE
asset tree, as of 2026-12-04.
`NAMES`: queried `map editor`, `level editor`, `world editor`, `terrain editor`, `scenery editor`,
`heightmap editor`, `AnvilNext editor`, `AC4 map`, `import terrain`, `export world`, plus the
per-title variants (AC3, AC4, Rogue, Unity, Syndicate).

Positive control: the only *nearby* hits are a **name collision** — "Anvil CSG" is a generic
Unity-Editor terrain brush, unrelated to AnvilNext — and Far Cry 2–5, which have official in-game
map editors but run on **Dunia**, a different engine.

---

## 2. Tools that read or write AC4 `.forge` archives

| Tool | Language | Reads | Writes | World data? |
|---|---|---|---|---|
| **AnvilToolkit** (Kamzik123) | C#/GUI | yes | **yes** (unpack/repack) | displays entity-class records via a schema system; **no documented world/terrain edit** |
| **ACExplorer** (gentlegiantJGC) | Python | yes | no | **exports** "assembled world meshes", meshes, textures, low-LOD meshes; read-only, Unity-first |
| **ACViewer** | — | yes | no | FBX/USD export, all LODs; read-only |
| **ScriptEngine** (LionAG) | native `.scrx` | runtime | runtime | camera, world-clock freeze/slow, time of day, graphics — **not** world layout |
| **AC4Coop** (Kamzik123) | native ASI | runtime | runtime | spawns an entity via `PlayerProgression → EntityBuilder::BuildEntityWithSelector (0x5FAC00) → World::AddEntity` |

Key inherited capabilities and their limits:

- **AnvilToolkit's repack works**, and is the only demonstrated route from modified data back into
  a loadable forge. It is therefore the baseline the write path must at least match. Retail forges
  contain **no trailing LZMA metadata block**; AnvilToolkit repacks **add** `MetaData.EndMagic`.
- **AnvilToolkit's `hashes.hl`** is the name dictionary: 21.9 MB, a fast-lzma2 frame (1 property
  byte + raw LZMA2), decompressing to **276,086 names**, stored three times each in differing
  cases (`FB_Brain_M`, `fb_brain_m`, `FB_BRAIN_M`). Class hash = `zlib.crc32(name)`.
- **AC4Coop proves runtime entity creation is possible.** It does not provide authoring, but it
  does prove the engine will accept a new entity into a live world.

Reference: `D:\AC4-RE\ac4tweaker\related\AC4-FORGE.md` (330 lines, verified against retail PC
2026-11-16).

---

## 3. Format knowledge that can be reused

This is the project's real inheritance. Full detail is in `docs/FORMATS.md`.

### 3.1 AC4 forge container — fully specified, read path only

`D:\AC4-RE\ac4tweaker\related\AC4-FORGE.md` documents the complete container layout, verified
against all 25 retail forges: `scimitar\0` magic, **version 27**, 44-byte data header, 48-byte
FileSet headers in a linked list, 20-byte index records, 192-byte info records with a
`char[128]` name, and `CompressedFileData` blocks (`magic 0x1004FA9957FBAA33`) using **LZO1X**
with **Adler-32** checksums, blocks ≤ 32 KiB.

**The write path is not documented.** The document gives a read-path port checklist only. Repack
is unbuilt work — the single largest piece of engineering in this project.

### 3.2 Anvil world/terrain decomposition — `anvil-formats` (Kalmarv)

A Rust crate, 53 files / ~17,000 lines, that models exactly the resources a map editor needs:
`forge`, `listing`, `grid`, `floor`, `tnl`, `tnl_code`, `terrain_material`, `entity`,
`build_table`, `lod`, `mesh`, `mesh_shape`, `shape`, `material`, `texture`, `water`, `grass`,
`ddecal`, `impostor`, `light`, `sky`, `look`, `skeleton`, `vertex`, `gidyn`, `prefetch`.

**Critical caveats, all confirmed:**

- It supports **Riders Republic only** (forge v27, **zstd**) and **Shaun White Skateboarding**
  (v26, **LZO2A**). It has **no AC4/AC3/Rogue support** and makes no claim to any.
- It is **read-only**. There is no `write`, `serialize`, `encode` or `pack` anywhere in the crate.
- It is **GPL-3.0-or-later**. Use its *knowledge*, not its code, unless a deliberate GPL decision
  is recorded (see `docs/DECISIONS.md` D-006).

Source: `https://github.com/Kalmarv/anvil-formats`; also documented at
`https://kalmarv.github.io/engine-wiki/engines/anvil/`.

### 3.3 The corroboration that matters most

Two independent lineages agree on the terrain grid:

- `anvil-formats` / engine-wiki: world side **16,384 m**, floor raster **8192 × 8192 cells at
  2 m/cell**, origin **(−8192, −8192, −3584)**.
- AC4Coop live memory, PC build: `World+0x6F4` is the **cell size**, measured in game at **2 m**.

Riders Republic and AC4 landing on the same 2 m cell is the strongest available evidence that
AC4's terrain layer is structurally the same family. It is **not** proof — see `docs/CLAIMS.md`
C7 — but it justifies making terrain a first-class target rather than a research gamble.

### 3.4 Broadside wiki — a **conflicting** AC4 forge description

`https://github.com/GenuineAster/broadside/wiki/AnvilNext-.forge-file-format` (last edited
2015-11-13) explicitly targets "Assassin's Creed IV's AnvilNext engine" and describes a forge with
**32-bit pointers**, a `rsc_idx_hdr_ptr` at `0x0D`, a resource-descriptions chunk with
`name char[128]` at `+0x2C`, and a **24-byte** per-resource marker sequence beginning
`04 00 00 00 00 00 00 00 33 AA FB 57 99 FA 04 10 01 00 00 00 80 00 80 01`.

This **conflicts** with the 64-bit-layout v27 spec that was verified against retail PC bytes in
2026. The 2026 spec was verified directly and the wiki was not; the wiki's own dates and its
32-bit-era style suggest it describes an **earlier AC4 build or a different title generation**.
This is an open conflict, recorded as `docs/CLAIMS.md` C2, and it must be resolved against retail
bytes before the writer is built. It also corrects a common error: that marker sequence is
**24 bytes, not 12**.

### 3.5 AC4 live world/entity model

`D:\AC4-RE\ac4tweaker\AC4TWEAKER.md` (576 lines, AC4Tweaker 2.3 against `AC4BFSP.exe` 1.08)
documents the live engine model — world root, entity list, entity layout, component lookup,
descriptor format, transform setters, terrain/streaming anchors, navmesh and collision. Extracted
into `docs/FORMATS.md` §3, with every offset cited.

Its most important self-declared limitation, quoted for emphasis:

> Its "view and edit properties of all entities" is **not a generic reflection walker**.

Only four hand-written component viewers exist. The reflection *descriptors* are present in the
binary, but there is **no generic getter or setter** — **this project must build its own
descriptor walker.** That is a genuine subsystem, not a helper function.

### 3.6 The PS3 evidence — names yes, offsets no

`docs/ops/PS3-SYMBOLS.md`, `docs/ops/RE-PS3-MAP.md` and the PS3 name lists in
`docs/ops/evidence/ps3_p1_map.tsv` provide the **name inventory** that tells us which classes to
hunt for: `scimitar::Terrain`, `TerrainChunkMesh`, `TerrainChunkMeshInstanceData`,
`TerrainLargeMeshComponent`, `TerrainLargeMeshChunkComponent`, `TerrainPatch`,
`FloorHeightDataChunk`, `GridCellDataBlock`, `GraphicWorld::AddComponents`, `DataLayerManager`,
`GlobalNavigationManager`, `GlobalMapMarkerManager`, and the region/zone families.

Two hard warnings carried over verbatim:

- The PS3 addresses in `ps3_pubnames.txt` / `ps3_p1_map.tsv` are **not usable for disassembly** —
  they do not resolve in `scimitar_final.elf`. They are a **name list only**. The real map is
  `D:\Games\acbf_ps3_gold\scimitar_final.map`.
- **Never port an offset from the PS3 build.** They provably differ: the PS3 Entity reads its
  component count at `+0x64`, the PC build at `+0x66`. Every PS3 offset is a hypothesis for the
  PC build until re-confirmed on PC.

`docs\ops\evidence\ps3_structs\Entity.txt` is **mislabeled and must not be used** — it is a 12-byte
string-like type that happens to be named `Entity`, with members `str` / `strLength` / `chr`, not
`scimitar::Entity`. The real struct dump failed due to a bug in `ops/tools/ps3_query.py` (line 74
calls `hex()` on a `ListContainer`).

### 3.7 `BF-RW` — a Rust/Bevy AC4 rewrite that already reads the world (found late)

**The most important prior art in this project.** `C:\Users\Administrator\Documents\BF-RW` — a git
repo, branch `havana-preview`, HEAD `d95dba05` (2026-11-19), **clean**, active. Its own description:

> "A Rust/Bevy rewrite of **Assassin's Creed IV Black Flag** (AnvilNext, 2013, PC). It is a splinter of
> the AC4Coop reverse-engineering effort and a sibling of the For Honor, AU-RW and AC2 rewrites."
> "Assets load **at runtime from your own retail install**. No game data is in this repository."

Not a decompilation — a source-level reimplementation driven by IDA RE against `AC4BFSP.exe` 1.08,
with every address a VA.

**Workspace** (`crates/`): `bf_sim` (engine-free simulation — `ground_mesh`, `human`, `cloth`,
`naval`, `ocean`, `walk_route`), **`bf_assets`** ("AC4 Black Flag install reader: `.forge` archives
and resource decoders"), `bf_game` (Bevy 0.20.1 host, ~60 files incl. `havana.rs`, `camera.rs`,
`ocean.rs`).

#### `bf_assets` already implements most of this project's phases 0–1

| Module | What it already does |
|---|---|
| `forge.rs` | `Forge::open/read_raw/read/find`; `MAGIC = b"scimitar\0"`, `VERSION = 27`; `Entry{index, offset, file_id, size, type_hash, name}` |
| `container.rs` | `decode_container`, `read_datafile(stored) -> Vec<Resource>`, `Resource::data()`, `class_hash(name)` |
| `install.rs` | `game_dir()`, `Install::open/entry_by_name/entry_by_id/read_by_name` |
| `lzo.rs` | LZO1X **decompress only** |
| `mods.rs` | a **non-native mod overlay** (`BF_MODS`) — read-only patch overlay |
| **`scene.rs`** (21 KB) | *"Typed Havana scene load: a `*_DataBlock` cell → placed entities, drawn meshes and native collision"*: `find_cell`, `list_cells`, `load_cell`, `load_cell_with` → `Scene{parts, collision, stats, triangle_count(), camera()}` |
| **`entity.rs`** (56 KB) | the full BuildTable composition walk: `BuildTable`, `Solver`, `PathNode`, `Column`/`Row`/`RowSelector`, `EntityVisual`, `EntityInfo`, `Library`, `Part`, `Model`, `SpawnedEntity`, `compose()`, `entity_placements()`, `find_position()`, `UpgradePolicy`, `CollisionPart::world_triangles()` |
| `collision.rs`, `mesh.rs` (26.6 KB) | collision shapes/materials/filters; meshes, `near_mesh_id`, `LOD_SELECTOR` |
| `render_pass.rs` | reads the **`World`** resource (`0xFBB63E47`) — `world_pass_settings`, `caribbean_pass_settings`, 12 `RenderPassSettings` |
| `bf_sim/ground_mesh.rs` | `MeshGround::build(tris)`, `floor_at(p, z)`, `blocked(...)`, `BODY_RADIUS` |

**A placement semantic a map editor must copy verbatim**, confirmed in working code, not just in the
format docs:

> an entity is placed **iff** its authored `GlobalMatrix` is non-identity **or** a unique inline
> `EntityPosition` supplies it; skips are counted; **"there is no synthetic floor."**

That is the C9 BuildTable rule, verified by an implementation that renders Havana.

#### Still read-only — and now we know exactly what is missing

`forge_probe.py` CLI is `info | list | csv | df | extract | scan | find` — **no pack path**.
`lzo1x.py` is a "pure-Python LZO1X **decompressor**" — **no compressor exists** anywhere in BF-RW.
So the write path is unbuilt even here, and the gap is now precise: **an LZO1X compressor and a forge
serializer.** That is a far narrower unknown than "understand and write the whole format".

#### Walking the world without navmesh

`bf_sim::ground_mesh` + `bf_sim::walk_route` + `bf_game/havana_walk.rs` give Edward walkable ground
built from authored collision triangles plus authored routes — **no navmesh involved**. Relevant to
C31: navmesh is still needed for AI, but *player* traversal has demonstrably been achieved without it.

#### Its own plan

`docs/HAVANA-TO-SEA.md`: H0 identify Havana → H1 one dock block → H2 parkour route ("first
owner-playable Havana cut") → H3 all Havana → H4 dock/sea handoff → S1/S2/S3 Caribbean, combat,
boarding → R breadth/release; with "Immediate work: T-004 inventories source records; T-005 provides a
repeatable reader". `docs/ROADMAP.md` marks **"Forge v27 / LZO1X reader — done"**.

#### Licensing

**No `LICENSE`/`COPYING` file and no `license` field in any `Cargo.toml`**; `publish = false`
throughout. The single credit: the LZO1X decoder is *"adapted from Banned445's AC1-Movement-Rewritten
(MIT), by way of the AC2 rewrite"*. Since BF-RW is the owner's own work, reuse is the owner's decision
rather than a licensing obstacle — but the absence of a licence must be recorded before anything from
it is published.

#### Also present and related

- **`BF-RW-ops`** — a separate, larger AC4Coop ops repo (branch `ops/bf-coop`, HEAD `80eef2a2`,
  2026-11-20, clean): `STATUS.md`, `PLAN.md`, `COOP-MASTER-PLAN.md`, `SHIP-RE.md`, and a **351 KB
  `MODLOG.md`**.
- `BF-RW-scratch-t020` — same tree with **14 dirty entries** (uncommitted Havana work).
- `BF-RW-scratch-t023` — same tree, no `.git`, carries a **built `forge_ls.exe`**.

#### The lesson, recorded as a rule

The first recon pass searched `D:\AC4-RE` and the co-op worktrees but **not the user's own source
trees**, and concluded no forge tooling existed. It does — and it is a whole game rewrite that already
renders Havana. `AGENTS.md` rule 10 now requires stating the searched roots in every `COVERED:` line.

---

## 4. Reference assets on disk

| Path | Size | Contents |
|---|---|---|
| `D:\AC4-RE\ida\AC4BFSP.exe.i64` | 470.3 MB | **primary IDB**, 2026-12-01 |
| `D:\AC4-RE\ida\AC4BFMP.exe.i64` | 297.9 MB | MP IDB |
| `D:\AC4-RE\ida-sp2` … `ida-sp5` | 456.2 MB each | SP variant DBs, 2026-11-27/28 |
| `D:\AC4-RE\ida-travel` | 471.5 MB + 297.9 MB | SP + MP, travel-focused |
| `D:\AC4-RE\ida-combat3e`, `ida-notoriety` | 471 MB each | SP, 2026-12-01 |
| `D:\AC4-RE\ida\repack\AC4BFSP_54ca73af.exe.i64` | 428.7 MB | **repack experiment** DB — directly relevant to the write path |
| `D:\AC4-RE\ac4tweaker\` | 36 MB | `AC4TWEAKER.md`, `related\` (forge/ocean/models/lighting/cloth), `hashes\`, `scripts\`, `ida\AC4Tweaker.asi.i64` (12.3 MB) |
| `D:\AC4-RE\symbols\` | 123 MB | `crc_all.txt` (8.8 MB), `ps3_pubnames.txt` (39 MB), `dwarf\` |
| `D:\AC4-RE\dumps\` | 693 MB | crash/hang minidumps and stacks |
| `D:\AC4-RE\scriptengine\` | 79 MB | LionAG ScriptEngine `.scrx` mods |
| `D:\Games\acbf_ps3_gold\scimitar_final.elf` | 0.52 GB | PS3 DWARF build (enum values and member **names** only) |

All IDBs are `.i64` (IDA 64-bit). No `.idb` or `.i32` exist.

Note: `AC4TWEAKER.md` references `E:\ReverseEngineering\IDA\ac4\AC4BFSP.exe` and
`AC4-FORGE.md` references `G:\Games\Assassins Creed IV Black Flag`. **Neither drive is present on
this machine.** Use the `D:` paths in the table above and the live install at
`D:\SteamLibrary\steamapps\common\Assassin's Creed IV Black Flag`.

---

## 5. Negatives worth stating explicitly

Each carries the method, the coverage, and the terms searched.

**N1 — No documented forge repack/write procedure.**
`METHOD`: read `AC4-FORGE.md` in full (330 lines) and searched the tool ecosystem for a written
repack spec. `COVERED`: the only AC4 forge spec known to exist plus the tool surveys.
`NAMES`: `repack`, `write`, `serialize`, `pack`, `EndMagic`, `checksum`.
*Result:* the read path is fully specified; the write path is **unbuilt work**. AnvilToolkit
repacks in practice but publishes no format description.

**N2 — No forge reader or writer anywhere in the co-op repository.**
`METHOD`: recursive filename and content search of both worktree clones.
`COVERED`: ~100 scripts in `tools/`, both `ops/tools/*.ps1`, `src/`, `v2/`.
`NAMES`: `forge`, `Forge`, `.forge`, `DataPC`. Only hit is `DataPC_extra_chr.forge` as a build
target string in a status note.

**N3 — No scenery, entitylog, MAF, AVA, xbt, xbg or navmesh *file* evidence exists.**
`METHOD`: case-insensitive content search of the co-op repo, its evidence trees and `D:\AC4-RE`.
`COVERED`: all project markdown and source, plus the AC4Tweaker document set.
`NAMES`: `scenery`, `entitylog`, `MAF`, `AVA`, `xbt`, `xbg`, `navmesh`.
*Result:* those terms produced **zero** hits. The real names are `Entity`, `EntityGroup`,
`EntityBuilder`, `BuildTable`, `GridCellDataBlock`, `TerrainChunkMesh`, `FloorHeightDataChunk`.
NavMesh is a **runtime** structure (0x130-byte cells hanging off `NavigationManager`), not a forge
resource type seen so far.

**N4 — No AC4 mod is documented as having changed the world layout.**
`METHOD`: Nexus Mods listings for AC4 world-content mods; searches for new islands, moved
buildings, opened areas. `COVERED`: public AC4 mod listings and modding discussion.
`NAMES`: `new island`, `move building`, `open area`, `locked area`, `map mod`, `island mod`.
*Result:* the nearest hits are troop/flag reskins, ship repopulation and mesh-LOD mods. The only
world-*structure* work found is AC4Coop (runtime entity spawn) and ScriptEngine (world clock) —
**neither is layout authoring.**

**N5 — No `ps3_query.py` struct dumps can be trusted.**
`METHOD`: read `docs/ops/RE-PS3-MAP.md` §5 and the artifact it produced.
`COVERED`: `ps3_query.py`, `ps3_structs.py`, and `docs/evidence/ps3_structs/`.
`NAMES`: `Entity.txt`. The struct dump path is broken (line 74, `hex()` on a `ListContainer`).
