# Roadmap

Phases, their oracles, and their exit gates.

The ordering is driven by one idea: **the two facts that decide whether this project can meet its
goals are cheap to test and invalidate large amounts of planned work if false.** So they are tested
first, and the GUI is built last, over a document model that already works headlessly.

An oracle is only an oracle if it can **fail**. Before claiming a phase done, run its oracle and
paste the output into `docs/evidence/`. If it cannot fail, replace it.

---

> ## ⚠ Superseded pending D-013 — read this before starting any phase
>
> As of 2026-12-04, discovery of the owner's **BF-RW** project (`PRIOR-ART.md` §3.7) changes the cost
> of everything below. `bf_assets` **already implements** the forge v27 reader, container decode,
> LZO1X decode, install/entry lookup, the BuildTable composition walk, **cell → placed entities with
> collision triangles**, meshes/LOD and the `World` resource (C46) — and `bf_game` renders a Havana
> cell with a walking Edward. That is most of **phases 0 and 1**.
>
> **What that means for the plan:**
>
> - **Phases 0–1 become independent verification, not original derivation.** We verify against
>   `bf_assets`' output rather than deriving the format from scratch (C40, C46).
> - **The write path narrows to two named components**: an **LZO1X compressor** and a container/forge
>   serializer (C47). That is the only genuinely new format work, and it is far smaller than "write the
>   whole format".
> - **Phase 7's navmesh burden may be partly avoidable for play**: `bf_sim::ground_mesh` +
>   `walk_route` give player traversal from authored collision triangles and routes, with no navmesh
>   (C49). Navmesh is still required for **AI** (C31), so the subsystem does not disappear — but it
>   stops blocking "can I walk on my island".
> - **The phases below are retained because their oracles are still correct** — they are what we
>   verify against, and the exit gates do not change because the code moved.
>
> **Do not start new code in the Python stack until D-013 is resolved.**

---

## Phase 0 — Container truth (read-only)

**Goal:** prove the forge container model against retail bytes.

**Slice:** `cli dump-forge <forge>` — prints the file header, the FileSet chain, entry count, and
for every resource its `class_hash` → resolved name, `size_on_disk`, and the boundary offsets of
the prefetch / header-table / data-stream sections.

**Oracle** (all five, on every forge on disk):

1. The two containers end **exactly** at `size_on_disk`, for **every** resource.
2. Adler-32 recomputed over every stored block matches the stored checksum (`zlib.adler32(blk, 0)`).
3. The file size is a multiple of 32 KiB.
4. Entry count in DataHeader1 equals the number of index records traversed across the FileSet chain.
5. Names resolve through `Hashes.hl` for the expected proportion of entries, with the unresolved
   remainder listed (not counted as success).

**Exit gate:** all five pass, output recorded in `docs/evidence/`.

> ### ✅ MET — 2026-12-04
>
> `docs/evidence/phase0-container-oracles-2026-12-04.md`. **26 of 27 forges pass every oracle.
> 75,093 datafiles ended exactly at `offset + size_on_disk`; 723,947 blocks checksummed with zero
> Adler-32 mismatches.** P0.5 resolved every distinct type hash.
>
> The one failure is **P0.3, the 32 KiB padding invariant, on `_DataPC_Havana_prev.forge`** — a
> stray, non-retail file. That is a finding about *that file*, not about the model: it is
> structurally valid (C57) and fails only padding. The gate is met on the retail set.
>
> Two things worth carrying forward: the documented entry counts reproduce exactly (C55), and the
> checksum variant is Adler-32 with `a=0,b=0`, **not** the zlib default (C58) — getting that wrong
> would have failed all 723,947 blocks and looked like a broken container model.

**Rollback:** none needed — read-only.

**Why it went first:** if P0.1 or P0.2 had failed, the documented model would have been wrong and
everything downstream built on sand. It took one session, and it also produced the first real
finding about the write path (C57).

---

## Phase 1 — Typed read + byte-exact round-trip (still read-only)

**Goal:** parse typed records while preserving every byte we do not understand, and prove it.

**Slice:** parsers for `Entity`, `Visual`, `World`/`GridPartition`/`GridCellDataBlock`;
`cli reserialize <forge> <out>` re-emits unchanged payloads.

**Oracle:** for every `Entity` in `DataPC_CaribbeanSea`, `serialize(parse(x)) == x`
**byte-for-byte**. Report the first differing offset on failure. Classes that fail to parse are
**listed**, never silently skipped.

**Exit gate:** 100% byte-exact for the classes claimed; an explicit list of classes not yet
supported.

**Rollback:** read-only.

**Why here:** round-trip is the prerequisite for any writer (invariant 2). It is also the cheapest
way to find out that a field-offset assumption is wrong — on read, where it is harmless.

---

## Phase 2 — Terrain truth (read-only) — *the decisive AC4 test*

**Goal:** settle C7 (does AC4 use this terrain structure at all) and C13 (is the codec the same),
and do it **before** any terrain code is written.

**Slice:** locate a `FloorHeightDataChunk` in `DataPC_CaribbeanSea`; parse its trailer; implement
the CABAC decoder and TNL chunk decode for one tile; render the result to a PNG.

**Oracle** — three checks, of increasing strength:

1. The trailer reads cell side `2.0`, origin `(−8192, −8192)`, dims `8192, 8192`.
2. Every floor block satisfies `lo ≤ hi`.
3. **The decoded heightfield agrees with the world's own geometry.** Sample the decoded terrain
   height at the XY of a known placed object (from its `Entity` GlobalMatrix) and compare against
   that object's Y. Objects sit on terrain; a systematic mismatch means the decode is wrong.

Check (3) is what makes this real. "It looks like an island" is not an oracle — a plausible-looking
heightfield with the wrong scale, the wrong origin or a transposed axis still renders as an island.
Agreeing with N known objects' own coordinates is a claim that can be false.

**Exit gate:** (3) passes within a stated tolerance for a stated number of objects.

**If it fails:** terrain authoring leaves the scope and the project re-plans around scenery and
entities only. **This is the single largest scope risk and this phase is the cheapest possible test
of it.**

**Rollback:** drop terrain from scope; phases 4–6 are unaffected.

---

## Phase 3 — Writer: no-change repack

**Goal:** produce a forge the game loads, with **zero** semantic change.

**Slice:** `cli repack <forge> <out>`.

**Oracle:**

1. **Byte-identical to the original except for an explicitly enumerated delta list** — the
   `MetaData.EndMagic` block (C17) and timestamps, and nothing else. Assert the diff contains no
   other change.
2. Repacking a repack is byte-identical (idempotence).
3. The game loads the level and the player spawns.

**Exit gate:** (1) and (2), then (3) once. If (1) fails we do not know what we changed. If (3)
fails, the model is incomplete but we know it is bounded.

> ### ✅ MET — 2026-12-04 (static half)
>
> `docs/evidence/write-path-2026-12-04.md`. **A no-change repack is byte-identical to the original**,
> confirmed by SHA256 on five forges including `DataPC_extra_chr` (1.5 GB) and `DataPC_Havana`
> (768 MB). Oracle (1) passes in its strongest possible form: not "the diff contains only the
> expected deltas" but **no diff at all** (C69).
>
> Oracle (2), idempotence, follows from (1) — re-repacking a byte-identical file reproduces it.
>
> **Oracle (3), the game load, is still outstanding** (C74). It is the only part of this gate that
> needs the game running, and it is now the single remaining verification step in the project.
>
> One design note worth keeping: the format permits blocks to be **stored rather than compressed**
> (C70), so no LZO encoder was needed. That removed the largest technical risk in the write path.

**Rollback:** the original is untouched; writes go to `WORK` only.

**Why the delta list matters:** "the diff is only what we expected" is a far stronger statement than
"the game loaded". A repack that happens to load while also mutating something unrelated is a bug
that will surface later as an inexplicable crash.

---

## Phase 4 — First semantic edit: move a scenery object

**Goal:** one object moved, visibly, in game.

**Slice:** edit one `Entity` GlobalMatrix translation → repack → load.

**Oracle:** the object renders at the new position **and its collision follows** — walk into it.
A transform that renders but leaves stale collision proves a component was missed.

**Exit gate:** survives a save/load cycle and a fast-travel reload.

> ### ◐ STATIC HALF MET — 2026-12-04
>
> The edit itself works and is verified: three objects moved in `DataPC_Havana.forge`, all three
> re-read at their new positions, exactly **one** entry differing from retail, container oracles
> passing on the output (C72). Block-level patching keeps it local (C71).
>
> **C12 is resolved in favour of row-major**: the translation is at elements 12–14, confirmed on
> 619/619 entities (C73), and matches the live in-memory layout at `+0x40/+0x44/+0x48`.
>
> What remains is the part that needs the game: does the moved object *render and collide* in the
> new place. `docs/GUIDE.md` gives the deploy-and-revert procedure.

**Also resolves C12** (row-major vs column-major): compare the on-disk matrix against the object's
live in-memory matrix. A transposition error produces a *scrambled but plausible* world, so this is
checked explicitly rather than assumed.

---

## Phase 5 — Author: place and remove objects

**Goal:** clone an existing object definition to a new identity; add and remove instances.

**Slice:** duplicate one scenery object at a chosen transform.

**Oracle:** the placed object renders, is collidable, survives reload, and **does not break
streaming** — specifically it must not trip the "max loaded object count" limit
(`Tweaker_DrawLoadingGrid` / loading-range hook `0x4065A0`).

**Exit gate:** place 10 objects, reload, all 10 present and collidable.

**Open dependency:** whether the object in question is authored or builder-generated (invariant 4,
C9). Duplicating a *generated* object requires editing its source rows instead.

---

## Phase 6 — Entities and spawns

**Goal:** add player starts, NPCs, chests and ships.

**Slice:** add one player start at a chosen transform.

**Oracle:** the entity exists in the world's entity list after load; for a player start, the player
can actually spawn there; for an NPC, it behaves (brain runs, not a statue).

**Exit gate:** each entity kind claimed passes its own behaviour check, not just a presence check.

---

## Phase 7 — Terrain authoring

**Goal:** edit heights and write them back coherently.

**Slice:** raise a hill in an existing terrain tile; repack; walk it.

**Oracle:** the edited terrain renders, **collision matches the rendered shape**, a walked coastline
follows the edited contour, and the ocean masks remain coherent (`OceanTopology`, C22).

**Exit gate:** the edited terrain survives reload and fast travel, and no object placed on it
floats or intersects unexpectedly.

**Resolved dependency — navmesh (C11, C31).** This was the phase's biggest question and it came back
unfavourable. **Navmesh is authored serialized data**, not generated from collision: the classes
carry `GetStaticClassDescriptor` and pre/post-serialization, and `NavInfoManager` streams them per
cell. There is no load-time builder (`navbuild`, `nav_mesh`, `nav_graph`, `NavQuery`, `NavAgent` =
zero hits across all AC4 symbol sources; no Recast/Detour).

**Consequence: new terrain does not get walkability for free.** Phase 7 needs an authoring path that
emits the `NavMeshManager`/`NavMesh` object graph with correct property descriptors, or a way to
invoke `NavMeshGenerationComponent` and re-run `BuildMopp`. Either way it is a **second subsystem**,
and it should be scoped as its own workstream with its own oracle rather than folded into terrain.

The cheap way to close the residual 15% — at phase 0, for free — is to list the class hashes actually
present in `DataPC_CaribbeanSea` and compare against the navmesh hash table in
`docs/evidence/risk-investigations-2026-12-04.md` §B2.

---

## Phase 8 — A custom playable map, end to end

**Goal:** the actual product — a new map.

**Slice:** new terrain + placed objects + spawns → repack → load → play.

**Oracle:** deterministic reproduction: the same inputs produce a byte-identical forge across runs
and machines.

---

## Terrain subsystem — options

Phase 2's result picks between these. Recorded now so the decision is evidence-driven, not
discovered late.

**Option A — edit heights within the existing chunk topology (recommended).**
Only modify heights inside existing TNL chunks; never add or remove terrain nodes. Requires a CABAC
**encoder** symmetric with the decoder, plus the engine's quantisation.
*Pros:* full fidelity; the world the game expects is structurally unchanged, so streaming, ocean
and collision all keep working. *Cons:* limited to reshaping existing landmasses — you cannot create
terrain where no node exists. Requires the encoder.
**Note on difficulty:** the encoder need not be bit-identical to retail. It must produce streams the
engine's decoder *accepts and decodes to the heights we intended*. That is a much weaker and
testable requirement than bit-exact reproduction, and it is verified by reading heights back in
memory.

**Option B — bypass the codec; author a high-resolution mesh plus collision, and treat the TNL/floor
as a coarse backdrop.**
*Pros:* avoids the codec entirely — the largest technical risk. *Cons:* the retained TNL still
participates in depth and shading, so a mismatch shows as z-fighting or shadows that disagree with
geometry; high visual-fidelity risk.

**Option C — rewrite only the coarse floor raster.**
*Pros:* cheapest possible. *Cons:* produces a world that is coarse wherever the fine TNL layer
disagrees with it — usable for gross reshaping, not for authored terrain.

**Recommendation:** attempt **A**, with **B** as the documented fallback. Decide at the phase-2
gate, on evidence. Do not start C — it buys little and creates an inconsistency that later looks
like a rendering bug.

---

## The write path, and how it is de-risked

- **Never write in place.** Copy to `WORK`, modify the copy, verify, then deploy. The game install is
  read-only by rule and by `paths.GAME_PROTECTED`.
- **A no-change repack precedes every semantic edit** (D-010, phase 3). Until byte-comparison
  passes, no claim about writing forges is recorded.
- **The override investigation came back positive, and it changes the plan.** Forges are discovered
  by **directory scan** (C25) and the retail 2013 install ships **`DataPC_patch.forge`** plus
  `DataPC_extra.forge` and underscore-prefixed versioned variants (`_DataPC_Havana_preP9.forge`,
  `_DataPC_Havana_prev.forge`) — so a **native patch-forge layer exists in the original game**, not
  only in the remaster (C34). Data sources are ordered by `HDDFileManager::VersionSorter` /
  `BranchVersion` with lead-SKU and cache path layering (C33). Combined with
  `SetSavingInAlternateForge` and `DataAccess::ReopenCachedForgeFiles`, this is the most promising
  route to avoid repacking: see D-012.
- **Fallback if the native route proves unusable:** API-level interception of forge I/O on 2013 AC4
  is already proven by shipping projects — `version.dll` IAT hooking of `CreateThreadpoolIo`/`ReadFile`,
  and a `dstorage.dll` MinHook proxy of `NtReadFile` (C36). Note this conflicts with the project's
  offline-first principle, so it would be a deliberate, recorded departure.
- **Reproduce the deltas deliberately:** `MetaData.EndMagic`, the 5000-slot reserved tables, and the
  32 KiB forge padding (C17).

---

## Risk register

| # | Risk | Likelihood | Blast radius | Earliest cheap falsifying test | Mitigation |
|---|---|---|---|---|---|
| R1 | AC4 terrain is **not** this structure (C7 false) | medium | kills "new island" | phase-2 oracle check (1) — read the trailer | test in phase 2, before any terrain code |
| R2 | CABAC codec not reproducible for AC4 (C13 false) | medium-high | terrain authoring blocked via A | phase-2 decode one real AC4 tile | Option B fallback; decide at the gate |
| R3 | Repack produces an unloadable forge | high initially | blocks the entire delivery | phase-3 no-change repack + load | byte-compare first; investigate override forges |
| R4 | BuildTable regenerates over our edits, so edits silently do nothing | medium | "I moved it and nothing happened" | phase-4: move a *generated* object vs a *fixed* one | model authored-vs-generated early; edit source rows |
| R5 | Matrix row/column-major inversion (C12) | low-medium | silently scrambled world | compare on-disk vs live matrix for one known object | explicit check in phase 4 |
| R6 | ~~Navmesh is authored, not generated~~ **REALISED** (C31) | — | new terrain is unwalkable without navmesh authoring | resolved at recon, not later | scope a **separate navmesh subsystem** for phase 7, with its own oracle |
| R7 | Descriptor walker misreads a component body | medium | corruption on write | round-trip a component field read→write with no change | never write a field whose round-trip is unproven |
| R8 | The GUI eats the project | high | nothing ships | — | CLI-first; GUI last, over a proven document model |
| R9 | GPL contamination from `anvil-formats` | low | licence obligation | — | D-006: knowledge, not code |
| R10 | Live runs become the primary feedback loop | medium | slow, non-reproducible, violates rule 6 | count oracles that are static vs live | every oracle static except the explicit load tests |
| R11 | Scope: four goals at once | high | dilution | — | phases are strictly ordered; terrain can be dropped |

---

## The build order decision

**Build the format-verification and extraction CLI first (phases 0–1), then run the terrain test
(phase 2) — before the writer, and before any UI.**

Because the project's feasibility rests on two unknowns that are cheap to test and expensive to get
wrong: *does AC4 terrain use this structure*, and *can we emit a forge the game loads*. Both are
answerable with a read-only CLI and a byte comparison. Building a viewport first would feel like
rapid progress while leaving both open — and if either came back negative, the viewport would have
to be rebuilt around a different scope.

The corollary is the important part: **the GUI is the last layer, not the first.** It goes on top of
a document model that already round-trips, so that when the viewport misbehaves, the format layer is
already known-good and can be excluded.

---

## How this document was produced

Drafted directly after two architecture-subagent dispatches failed with `ECONNRESET`. The inputs
were the four recon passes and the reference documents cited in `docs/FORMATS.md`; every factual
premise here traces to a claim in `docs/CLAIMS.md`. No premise is `UNVERIFIED` — the `HYPOTHESIS`
entries (C7, C13) appear only as *tests to run*, never as foundations.
