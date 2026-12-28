# Phase 0 — container oracles, first independent run

**Date:** 2026-12-04
**Target:** the retail 2013 install, `D:\SteamLibrary\steamapps\common\Assassin's Creed IV Black Flag`
**Executable:** `AC4BFSP.exe`, 45,056,040 bytes (sha256 `bc11ad79…ab5150`, per the co-op project's `AGENTS.md`)
**Tool:** `ac4map verify`, built from this repository at commit `451b186` + the work below
**Mode:** read-only. No game file was opened for writing; there is no write API in the crate.

## What was run

```powershell
cargo run --release -p ac4map-cli -- verify --markdown
```

`verify` walks every `*.forge` in the install, parses the forge header and `FileSet` chain
**independently of `bf_assets`** (`docs/ARCHITECTURE.md`; the reason is `CLAIMS.md` C52 — the reader
skips Adler-32 entirely), and applies the five phase-0 oracles from `docs/ROADMAP.md`.

## Result — 26 of 27 forges pass every oracle

75,093 datafiles walked · **723,947 blocks checksummed · 0 mismatches**

| forge | P0.1 | datafiles exact | blocks | mismatches | P0.3 pad | P0.4 count |
|---|---|---|---|---|---|---|
| `DataPC.forge` | PASS | 264/264 | 8,475 | 0 | PASS | PASS |
| `DataPC_Abstergo.forge` | PASS | 1884/1884 | 15,438 | 0 | PASS | PASS |
| `DataPC_CaribbeanSea.forge` | PASS | 12267/12267 | 97,251 | 0 | PASS | PASS |
| `DataPC_Charleston.forge` | PASS | 1916/1916 | 15,070 | 0 | PASS | PASS |
| `DataPC_Cozumel.forge` | PASS | 1728/1728 | 22,491 | 0 | PASS | PASS |
| `DataPC_Delirium.forge` | PASS | 346/346 | 14,731 | 0 | PASS | PASS |
| `DataPC_Havana.forge` | PASS | 4483/4483 | 42,507 | 0 | PASS | PASS |
| `DataPC_Hideout.forge` | PASS | 3344/3344 | 34,480 | 0 | PASS | PASS |
| `DataPC_Intro.forge` | PASS | 5633/5633 | 33,785 | 0 | PASS | PASS |
| `DataPC_Kingston.forge` | PASS | 4303/4303 | 58,914 | 0 | PASS | PASS |
| `DataPC_MayanTemple.forge` | PASS | 802/802 | 12,158 | 0 | PASS | PASS |
| `DataPC_Nassau.forge` | PASS | 3805/3805 | 36,944 | 0 | PASS | PASS |
| `DataPC_NorthCarolina.forge` | PASS | 689/689 | 12,368 | 0 | PASS | PASS |
| `DataPC_Observatory.forge` | PASS | 2419/2419 | 23,323 | 0 | PASS | PASS |
| `DataPC_Principe.forge` | PASS | 5575/5575 | 30,345 | 0 | PASS | PASS |
| `DataPC_ProvidenciaIsland.forge` | PASS | 2246/2246 | 21,767 | 0 | PASS | PASS |
| `DataPC_TitleScreen.forge` | PASS | 1/1 | 35 | 0 | PASS | PASS |
| `DataPC_ULC_Black.forge` | PASS | 1048/1048 | 15,330 | 0 | PASS | PASS |
| `DataPC_ULC_Mystery.forge` | PASS | 964/964 | 15,299 | 0 | PASS | PASS |
| `DataPC_ULC_Sacrifice.forge` | PASS | 1093/1093 | 16,178 | 0 | PASS | PASS |
| `DataPC_WhiteRoom.forge` | PASS | 196/196 | 3,012 | 0 | PASS | PASS |
| `DataPC_dlc_cn_patch.forge` | PASS | 5/5 | 103 | 0 | PASS | PASS |
| `DataPC_extra.forge` | PASS | 7207/7207 | 37,857 | 0 | PASS | PASS |
| `DataPC_extra_chr.forge` | PASS | 3854/3854 | 69,838 | 0 | PASS | PASS |
| `DataPC_patch.forge` | PASS | 55/55 | 1,234 | 0 | PASS | PASS |
| `_DataPC_Havana_preP9.forge` | PASS | 4483/4483 | 42,507 | 0 | PASS | PASS |
| **`_DataPC_Havana_prev.forge`** | PASS | 4483/4483 | 42,507 | 0 | **FAIL** | PASS |

Every forge also passed **P0.5**: every distinct `type_hash` resolved to a name through the
dictionary (9/9, 11/11, 17/17, … per forge), after excluding type hash 0.

## Findings

### F1. The container model is correct, independently confirmed

P0.1 passes on **75,093 of 75,093** datafiles across 26 forges — every one ends **exactly** at
`offset + size_on_disk`, with no trailing bytes and no overruns. P0.2 passes on **723,947 of 723,947
blocks** with **zero** Adler-32 mismatches.

This is the check `bf_assets` cannot make: `decode_container` skips the 4-byte checksum without
reading it (C52). So the checksum model is now verified by an implementation that did not write the
reader it is checking.

**The Adler-32 variant matters and was nearly got wrong.** AC4 uses `lzo_adler32(0, …)` — Adler-32
with **a = 0, b = 0** initial state, not the zlib default `a = 1`. Reference values from
`zlib.adler32(data, 0)`: `b"hello"` → `0x06270214`, whereas the default init gives `0x062C0215`. Had
the init been wrong, *every* block would mismatch — 723,947 failures that would have read as "the
container model is wrong" rather than "the checksum init is wrong". The distinction is locked in by
tests in `crates/ac4map/src/adler.rs`.

### F2. Four documented entry counts reproduce **exactly**

Our per-forge datafile counts, plus the one exempt `GlobalMetaFile` per forge, equal the counts
`AC4-FORGE.md` published independently:

| forge | our datafiles + 1 exempt | `AC4-FORGE.md` |
|---|---|---|
| `DataPC` | 264 + 1 = **265** | 265 |
| `DataPC_CaribbeanSea` | 12267 + 1 = **12268** | 12268 |
| `DataPC_extra` | 7207 + 1 = **7208** | 7208 |
| `DataPC_extra_chr` | 3854 + 1 = **3855** | 3855 |

The prior art also reports its own container-end check as "verified on all 264 DataPC datafiles".
**We independently get 264.** A four-way match on counts we derived from an independent parser is
much stronger evidence than re-running the prior art's own tool.

### F3. The reserved-table layout is confirmed by a fixed offset

The first data blob sits at **`0x1D9E97` = 1,941,143** in *every* forge, regardless of entry count
(the smallest forge has 2 entries, the largest 12,268). That is exactly the documented DataPC value,
and it follows from the tables reserving 5000 slots per set: index table `5000 × 20` = 100,000 bytes
plus info table `5000 × 192` = 960,000 bytes ahead of the data. A layout that reserved only the
populated slots would put the first blob at a different offset in every file.

### F4. The GlobalMetaFile exemption is explicit, not silent

Slot 0 is special by spec (`file_id` 16 / `GlobalMetaFile`, 280 bytes, type hash 0, and **not** a
prefetch+containers datafile). Confirmed on retail bytes four ways: `name == "GlobalMetaFile"`,
`file_id == 16`, `size_on_disk == 280`, `type_hash == 0`.

The verifier **counts it as exempt and prints it**, rather than skipping it quietly. That matters:
a silent skip would hide a real regression behind a special case. The first run before this
exemption reported the entry as a P0.1 failure and `type_hash 0` as a P0.5 failure — which is the
correct behaviour for an unhandled case, and is why the exemption is now reported as
`264/264 …, 0 failed, 1 exempt` instead of being folded into the pass count.

### F5. The single failure is the stray repack artifact — and it is otherwise **valid**

`_DataPC_Havana_prev.forge` fails **only P0.3** (`size 770,228,384 mod 32768 = 16544`). It **passes**
P0.1 (4483/4483 datafiles end exactly), P0.2 (42,507 blocks, 0 mismatches), P0.4 and P0.5.

So the verifier **rediscovered from first principles** the file we had earlier identified by padding
arithmetic (`CLAIMS.md` C39), and it establishes something new and important: **this is a
structurally valid forge.** Its header, `FileSet` chain, index/info tables and block checksums are
all sound. The only thing wrong with it is that it is not padded to a 32 KiB multiple like every
retail forge.

That is exactly the signature of a non-retail repack — and it narrows what a writer must get right:

- producing a *parseable* forge is evidently achievable;
- the **padding** (and, per `AC4-FORGE.md`, the `MetaData.EndMagic` block that retail lacks) is the
  part that a repack gets visibly different.

**What this does NOT show.** It is still **not** evidence that a repack *loads*. The file's presence
in the game directory is untested; the live `DataPC_Havana.forge` is byte-identical to retail
(C51). `_DataPC_Havana_prev.forge` is a valid-looking artifact of unknown provenance.

### F6. `_DataPC_Havana_preP9.forge` behaves identically to retail Havana

Both report 4483/4483 datafiles and 42,507 blocks, with identical oracle outcomes — consistent with
them being byte-identical (C51: same SHA256).

## Evidence block

```
METHOD:    `ac4map verify`, a read-only walker in this repository. Forge header and FileSet chain
           parsed by crates/ac4map/src/layout.rs (independent of bf_assets, which skips Adler-32).
           Adler-32 recomputed over the stored bytes with the LZO init (a=0,b=0), validated against
           zlib.adler32(data, 0) reference vectors in Python 3.14. Names resolved by parsing
           D:\AC4-RE\ac4tweaker\hashes\Hashes.hl as the uncompressed record list (820,037 records).
COVERED:   all 27 *.forge files in the retail install, including the two underscore-prefixed stray
           files. `DataPC_Havana.forge.pristine` is excluded by the *.forge extension filter.
           75,093 datafiles walked; 723,947 blocks checksummed; 27,159 distinct type hashes resolved.
NAMES:     DataPC, DataPC_Abstergo, DataPC_CaribbeanSea, DataPC_Charleston, DataPC_Cozumel,
           DataPC_Delirium, DataPC_Havana, DataPC_Hideout, DataPC_Intro, DataPC_Kingston,
           DataPC_MayanTemple, DataPC_Nassau, DataPC_NorthCarolina, DataPC_Observatory,
           DataPC_Principe, DataPC_ProvidenciaIsland, DataPC_TitleScreen, DataPC_ULC_Black,
           DataPC_ULC_Mystery, DataPC_ULC_Sacrifice, DataPC_WhiteRoom, DataPC_dlc_cn_patch,
           DataPC_extra, DataPC_extra_chr, DataPC_patch, _DataPC_Havana_preP9, _DataPC_Havana_prev,
           GlobalMetaFile, MetaData.EndMagic.
VERDICT:   Phase 0's container oracles PASS on 26 of 27 files, with zero checksum mismatches across
           723,947 blocks. The single failure is the padding invariant on one stray, non-retail file
           — which is a finding about that file, not about the model. The phase-0 exit gate in
           docs/ROADMAP.md is met.
```

## Reproducing

```powershell
cargo test -p ac4map                        # unit tests, incl. the Adler reference vectors
cargo run --release -p ac4map-cli -- verify --markdown
cargo run --release -p ac4map-cli -- verify --limit 50   # fast smoke test
```

`cargo test -p ac4map -- --ignored` runs the end-to-end container check against
`DataPC_CaribbeanSea.forge` as a single test.
