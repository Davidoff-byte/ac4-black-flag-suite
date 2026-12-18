# Decisions

`D-0NN` decision records. An `ACCEPTED` decision is binding until superseded by a later record.
A `PROPOSED` decision is not binding and needs the owner's confirmation.

Superseding a decision means adding a new record that names the one it replaces — records are
never edited or deleted.

---

## D-001 — A separate project, not a module of AC4Coop

**Status:** `ACCEPTED` (2026-12-04)
**Context:** The map editor needs much of the co-op project's knowledge (IDBs, decomp spine,
PS3 symbol maps, the AC4Tweaker document set) but shares none of its runtime shape. AC4Coop is an
injected native ASI with a per-frame tick, a network stack and a two-machine test rig; a map editor
is an offline file tool with a GUI and no network. Their risk profiles are opposite: AC4Coop's
worst failure is a crash inside a live game, the editor's worst failure is writing a corrupt forge.
**Decision:** AC4MAP is its own project, its own repository, its own claims ledger and decision
log, rooted at `projects\assassins-creed\ac4map\`. It depends on AC4Coop **only as readable prior
art**: its evidence documents, its IDBs, and the shared assets under `D:\AC4-RE\`.
**Consequences:** No shared build, no shared release, no shared code path. Knowledge duplication is
accepted in exchange for independence. The co-op project is unaffected by anything done here, and
vice versa. Prior-art claims are cited by path rather than imported.

## D-002 — External desktop GUI, authored offline

**Status:** `ACCEPTED` (owner ratified 2026-12-04) — **its technology choice (Python + PySide6) is
superseded by D-013; the delivery decision below — an external desktop GUI working offline — stands
unchanged.**
**Context:** The deliverable must let a person author a map: view a world, place and move objects,
edit terrain, add spawns, then build a loadable level. Two shapes were possible — an injected
in-game overlay (immediate visual feedback, but inside the game's crash domain and hostile to
authoring at scale) and an offline editor (the game is only needed to verify).
**Decision:** An **external desktop GUI** that reads and writes game files offline. The game is a
verification target, never a dependency of the editing session.
**Technology:** **Python 3.14 with a Qt (PySide6) front end.** Reasons: the existing AC forge
tooling is Python (`ACExplorer`, the co-op project's ~100 `tools/*.py`), so learned structure
transfers; the reverse-engineering, batch and byte-comparison work is far cheaper there than in
C++; and the geometry/viewport stack is adequate without a C++ build. The 3D viewport is the one
component expected to strain, so it is confined to `viewport/` and can be replaced behind the same
document model without touching the format layer.
**Consequences:** The format layer must be a **plain library with no Qt dependency**, so it can be
driven headlessly by tests and CLI tools. Any coupling of format code to the GUI is a defect.

## D-003 — Read-only first: no writer until the read model round-trips

**Status:** `ACCEPTED` (2026-12-04)
**Context:** The forge **write** path is entirely undocumented (`CLAIMS.md` C18) and is the largest
piece of engineering here. Building it before the read model is trustworthy would mean debugging
two unknowns at once, with no way to tell a bad checksum from a bad layout.
**Decision:** Phase 0 and 1 are strictly **read-only**. No code in this project may write to a
forge, a game directory, or a game file until the read model satisfies its oracles
(`FORMATS.md` §7): exact container end-offsets, Adler-32 over every block, 32 KiB padding, and
name resolution. Writes go to a **copy** in a scratch tree, never to the install.
**Consequences:** Early progress produces an inspector and an extractor, not an editor. This is
intended. It also means every write test has a read-only reference to compare against — which is
what makes a no-change repack byte-comparable (`CLAIMS.md` C17).

## D-004 — Never port an offset from the PS3 build

**Status:** `ACCEPTED` (inherited from the co-op project)
**Context:** The PS3 DWARF build is a rich source of class and member **names**, but the two
layouts provably differ — the PS3 Entity reads its component count at `+0x64`, the PC build at
`+0x66` (`CLAIMS.md` C16). The co-op project's own guide is explicit that any PS3 offset is a
hypothesis until re-confirmed on PC.
**Decision:** PS3 material gives us **names to search for** and **enum values and member order**.
It never gives us an offset, a size or an address. Every offset used in this project is confirmed
against `AC4BFSP.exe` or its forges.
**Consequences:** Each PS3-suggested class (`TerrainChunkMesh`, `FloorHeightDataChunk`,
`TerrainLargeMeshChunkComponent`, …) needs its own PC-side confirmation before use. Slower, and
correct.

## D-005 — No game files, decompiled code or extracted assets in the repository

**Status:** `ACCEPTED`
**Context:** A map editor touches game data constantly, and it is easy to end up committing
extracted meshes, textures or forge dumps.
**Decision:** Nothing committed may be a game asset, a forge extract, a decompiled listing, or a
vendored hash dictionary. `Hashes.hl` is read in place from `D:\AC4-RE\`; test fixtures are either
synthetic or **derived** (hashes, offsets, counts) rather than raw. `ref/` is gitignored.
**Consequences:** Reproducing a bug may require a local extract that cannot be shared; the
repository records the **recipe** (`tools/…`, `docs/`) instead of the data.

## D-006 — Use `anvil-formats` as knowledge, not as code

**Status:** `ACCEPTED`
**Context:** `anvil-formats` is the closest thing to a reference implementation of Anvil world
data — `tnl`, `tnl_code`, `floor`, `grid`, `entity`, `lod`, `mesh_shape` and more. It is also
**GPL-3.0-or-later** and, critically, **read-only** and validated only against Riders Republic and
Shaun White Skateboarding (`CLAIMS.md` C21) — not AC4, and not the AC4 forge generation
(LZO1X v27 instead of zstd v27 / LZO2A v26).
**Decision:** Read its documentation and source to understand the **shape** of the data, cite it,
and reimplement against AC4 bytes. Do not copy its code, and do not add it as a dependency, unless
the owner deliberately accepts GPL-3.0 for this project — which would require a new decision record.
**Consequences:** We write our own readers, tested against AC4 data. GPL contamination is avoided.
The `HYPOTHESIS` markers in `FORMATS.md` §4 are a direct consequence: nothing there is trusted
until an AC4 file confirms it.

## D-007 — Inherit the co-op project's evidentiary conventions

**Status:** `ACCEPTED`
**Context:** The co-op project has a working discipline for keeping reverse-engineering honest:
claim ids with status, `METHOD`/`COVERED`/`NAMES` on every negative, decision records, independent
checking of an implementer's claims, and no `UNVERIFIED` claim used as a premise.
**Decision:** This project adopts those conventions (`docs/CLAIMS.md`, `docs/DECISIONS.md`,
`docs/evidence/<topic>-YYYY-MM-DD.md`, and `METHOD`/`COVERED`/`NAMES` on negatives). Evidence for
format work additionally cites a **byte offset, a VA, or a `file:line`**.
**Consequences:** Slightly more writing per finding, in exchange for never re-litigating a settled
question and never building on a disproven one.

## D-008 — `tools/paths.py` is the single source of every filesystem path

**Status:** `ACCEPTED`
**Context:** Paths like the install directory, the IDBs and the hash dictionary will appear in
dozens of scripts. Hardcoding them anywhere else guarantees drift and makes the project
non-portable.
**Decision:** All paths resolve through `tools/paths.py`, configured by environment variables with
documented defaults. No other file contains an absolute path.
**Consequences:** Moving the game, the IDBs or the reference assets is a one-file change.

## D-009 — Singleplayer only, for now

**Status:** `ACCEPTED`
**Context:** AC4 ships two executables with separate IDBs (`AC4BFSP.exe`, `AC4BFMP.exe`). The
multiplayer world is smaller and lacks the naval layer, so its data model may differ.
**Decision:** Target **`AC4BFSP.exe` (singleplayer)** only. The MP binary is out of scope until the
SP format work is done and the owner asks for MP.
**Consequences:** One format target to validate. If MP support is later required, the format layer
must be checked for assumptions that are SP-specific rather than AC4-general.

## D-010 — Match AnvilToolkit's repack fidelity as the write-path baseline

**Status:** `ACCEPTED`
**Context:** AnvilToolkit demonstrably repacks forges that the game loads, and the format record
names the two deltas a repack must introduce (`MetaData.EndMagic`) and the two things it must
preserve (5000-slot reserved tables, 32 KiB forge padding) — `CLAIMS.md` C17.
**Decision:** The write path's first milestone is a **no-change repack that byte-matches the
original except for documented deltas**. Until that passes, no semantic edit is attempted, and no
claim of "we can write forges" is recorded.
**Consequences:** The first write deliverable looks trivial and is not — it is the gate that makes
every later edit trustworthy.

## D-011 — Reverse-engineer with IDA as the oracle; indexes are hints

**Status:** `ACCEPTED` (inherited)
**Context:** The co-op project's indexes and generated trees are known to be incomplete — the
`.gamedb` index does not even exist on this machine (`CLAIMS.md` C24), and the standing note about
`ops/tools/known.py` refers to a tool that is absent.
**Decision:** Every structural claim is confirmed against `AC4BFSP.exe.i64` or against retail forge
bytes. Any generated index or decompiled tree is a lead, never a source of truth.
**Consequences:** Slower, and the only way the later phases avoid rebuilding on sand.

## D-012 — Prefer the native forge-layering route over a full forge writer

**Status:** `PROPOSED` — needs one investigation before it can be accepted or rejected
**Context:** The override investigation returned positive, which changes the plan. Four findings
combine:

- Forges are discovered by a **directory scan** of `*.forge` at runtime, with the results handed to a
  registration-style call (C25).
- The retail **2013** install ships **`DataPC_patch.forge`**, `DataPC_extra.forge`, and
  underscore-prefixed versioned variants (`_DataPC_Havana_preP9.forge`, `_DataPC_Havana_prev.forge`)
  — a layering system exists in the original game, not only in the remaster (C34).
- Data sources are ordered by `HDDFileManager::VersionSorter` / `BranchVersion` with lead-SKU and
  cache-path layering, alongside `DataAccess::ReopenCachedForgeFiles` and
  `SetSavingInAlternateForge` (C33).
- DLC content is likewise layered per directory (`dlc_1`…`dlc_10`, `DataPC_*_<N>_dlc.forge`) (C35).

Meanwhile the write path — a full forge serializer — is the largest single piece of engineering in
the project and is entirely undocumented (C18).
**Decision (proposed):** before building the full writer, investigate whether world content can be
delivered through the engine's own layering. Order of preference, most to least attractive:

1. **An add-only mod forge picked up by the directory scan.** No override is needed at all if the
   content *adds* resources rather than shadowing retail ones. Cheapest possible outcome.
2. **A native patch forge** following the shipped `DataPC_patch.forge` convention.
3. **A full forge writer** (the current plan, D-010).
4. **API interception** of forge I/O — proven feasible on 2013 AC4 (C36) but it runs code inside the
   game and departs from the offline-first principle (D-002), so it would need its own decision.

**Consequences if accepted:** phase 3 (no-change repack) may be deferred or reduced in scope. The
writer does **not** become unnecessary — modifying or removing a retail resource still requires
writing a forge — but it stops being the only route to a playable custom map, and it leaves the
critical path. **Until this is resolved, do not start the writer.**
**The investigation is one of:** read `sub_459CF0` (the sole caller of the `*.forge` scan) and follow
`dword_2AC40F0` to learn whether the scan feeds the playable world's forge set; read
`HDDFileManager::VersionSorter` for the ordering rule; or empirically drop a renamed copy of a retail
forge into the game directory and observe whether it registers.

### Evidence added 2026-12-04 (second round) — this strengthens the proposal

- **The override key is the `file_id`, and we can already read it** (C41). The prior art states the
  patch forge "override[s] the same `file_id`s at load time" and that a lookup should go "patch forge
  first". Since `file_id` is a documented, already-parsed field (`FORMATS.md` §1.4), **the editor would
  not have to invent an override mechanism — only reuse one.**
- **Real precedent on disk**: `DataPC_patch.forge` (17.2 MB) ships in this install (C34).
- **A natural experiment may already exist** (C44): a non-retail repacked Havana forge
  (`_DataPC_Havana_prev.forge`, C39) sits in the game directory next to retail Havana.
- **`bf_assets` already has a mod overlay** (`mods.rs`, `BF_MODS`) — a non-native read-only patch
  overlay, i.e. someone has already approached this problem (C46).

### The caution that keeps this `PROPOSED`

**Every resource the patch forge has ever overridden is a texture or a UI object** — `TextureMap`,
`TextureMapSpec`, `FX` (C41). Overriding `Entity`, `GridCellDataBlock` or `TerrainChunkMesh` through
the patch layer has **never been demonstrated**. Do not let the existence of `DataPC_patch.forge` be
read as proof that world content can be overridden — it is a lead.

### Evidence added 2026-12-04 (third round) — the premise is now demonstrated, the precedence is not

A read-only run of `ac4map overlap` over the whole retail install
(`docs/evidence/cross-forge-fileid-overlap-2026-12-04.md`) changed the shape of this decision:

- **`file_id` collision between forges is pervasive and shipped**, not an exotic condition the
  engine merely tolerates: up to **1,019** shared ids between two retail forges, and in every single
  collision across every pair the **class and the name match** (C60). `file_id` is a stable global
  resource identity.
- **`DataPC_patch.forge` is a targeted overlay of exactly one forge** — 46 of its 56 ids duplicate
  `DataPC_extra.forge`, and zero duplicate anything else — with contents confined to UI and audio
  (C61). That is the mechanism in its natural habitat, on real data.
- **The engine already resolves the same `file_id` from two forges carrying different bytes**: 182
  of the 903 CaribbeanSea↔Havana collisions differ in stored size, some by only 4 bytes (C62).

So the override premise no longer rests on an assumption. It rests on the observation that the
condition an override needs is present in the shipping game thousands of times, and the engine has a
working rule for it. What is still missing is **which copy that rule picks** (C64) — a far narrower
question.

**The remaining caution is unchanged and still matters:** the only observed patch targets
`DataPC_extra.forge`, which holds UI. **No retail forge has ever been patched with world content**,
so patching `DataPC_CaribbeanSea` — if a third-party forge is honoured at all — is untested.

**Next test (read-only, cheap):** determine whether the duplicated copies are *equivalent in effect*
or genuinely different. If Havana's copies of the 903 shared global assets are the same content as
CaribbeanSea's, the resolution rule is a performance detail and either copy will do — which would
make a mod forge safe regardless of order. If they differ meaningfully, order is everything.

### Answer to that test, and it makes precedence matter (R2.3, C65–C67)

Run, and the answer is **they are not reliably equivalent**: 24% of the sampled shared ids differ
(`CLAIMS.md` C65), sometimes in content and sometimes in the dependency bundle — one case is
**1 resource in one forge against 11 in the other**. So order is not a performance detail.

But the same run produced the strongest evidence yet *that the patch wins*: **`DataPC_patch.forge`
changes exactly 14 of the 46 ids it shares with `DataPC_extra.forge`**, and all 14 differences are the
same shape — an **89-byte `TextureMapSpec` differing at offset 47** (C66). A `TextureMapSpec` is a
texture *reference*. So the patch does not restate menus; it **repoints which texture 14 UI elements
use**. **A patch that changes content while losing the precedence contest would be inert** — so the
patch winning is a strong inference.

**Still an inference, and the remaining caution got sharper, not weaker.** Every override retail has
ever shipped is **small** — an 89-byte spec, or a menu document. **Nothing retail overrides an
`Entity`, a `GridCellDataBlock` or a terrain chunk** (C67). The mechanism's *scale* is untested in
exactly the way our use case would test it.

**So the next question is now:** does a *new* forge participate in resolution at all, and is the
payload size irrelevant? The cheapest tests are (a) read `HDDFileManager::VersionSorter` in the IDB
for the actual ordering rule, and (b) observe whether the `*.forge` scan feeds the playable set —
see the note above about `sub_459CF0`.

## D-013 — Build on BF-RW's `bf_assets` rather than a parallel Python reader

**Status:** `ACCEPTED` (owner decision, 2026-12-04) — **supersedes the technology choice in D-002**.
The delivery decision in D-002 — external desktop GUI, working offline — stands unchanged. The target
is likewise unchanged: the editor reads and writes the **retail 2013 install**.
**Context:** D-002 chose Python 3.14 + PySide6 because "the existing AC forge tooling is Python", "RE
and batch work is cheaper in Python", and "no C++ build is needed". That reasoning was sound *when we
believed no AC4 forge reader existed*. It no longer holds:

- **`bf_assets` (Rust) already implements the forge v27 reader**, container decode, LZO1X decode,
  install/entry lookup, the full BuildTable/entity composition walk, **cell → placed entities with
  collision triangles** (`scene.rs`), meshes and LOD, the `World` resource, and a mod overlay (C46).
- **`bf_game` (Bevy 0.20.1) already renders a Havana cell with a walkable Edward** — the viewport
  problem is largely solved already.

Re-building that in Python would duplicate a large body of verified work, and duplicate it as the
worse implementation: the Rust one has been validated by *rendering the world*, which no test we write
in Python can match on day one.
**Decision:** build AC4MAP **in Rust, on top of BF-RW** — its own project and repository, with
`bf_assets` consumed as a **path dependency** (not forked, not vendored), so BF-RW's own work
continues independently:

1. **Reuse `bf_assets` for all reading.** Do not write a second forge reader.
2. **Add an editing document model** (`bf_map`): edits, undo/redo, validity checks, the
   authored-vs-generated distinction (invariant 4 of `ARCHITECTURE.md`).
3. **Add the write path** — an **LZO1X compressor** plus a container/forge serializer. This is the
   only genuinely new format work, and it is now precisely scoped (C47).
4. **Reuse `bf_game`'s rendering** for the viewport, adding gizmos, selection and picking.

**Consequences:** D-002's *delivery* decision stands; its technology choice does not. The
architectural rule "the format layer must have no GUI dependency" becomes "the reading and editing
core must be drivable **headlessly**", which `bf_assets` already satisfies. Python keeps a role:
`forge_probe.py` and `lzo1x.py` remain reference implementations to validate the Rust compressor
against. The `tools/paths.py` discipline continues to apply to Python tooling, and is mirrored by a
`paths` module on the Rust side.
**Risks:** coupling to BF-RW's pace and direction. Mitigation: consume `bf_assets` as a dependency
rather than forking it, and keep the editor in its own crate so BF-RW's game work proceeds
independently.
**Alternative retained:** keep Python and use `bf_assets` as an **oracle** (validate our Python reader
against its output). That honours D-002 as ratified, at the cost of reimplementing the reader and
carrying two implementations of the same format.
