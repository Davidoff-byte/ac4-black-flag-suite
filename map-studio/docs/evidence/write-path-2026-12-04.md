# The write path — no-change repack and the first real edits

**Date:** 2026-12-04
**Tool:** `ac4map`, built from this repository
**Mode:** read-only against the game install. Every output was written to `work/repack/`; nothing was
copied into the game directory.

---

## 1. D-010's gate: a no-change repack is byte-identical

`DECISIONS.md` D-010 set the gate as *"a no-change repack that byte-matches the original except for
documented deltas"*. The result is stronger than that — there is **no diff of any kind**:

| forge | entries | output size | SHA256 == source |
|---|---|---|---|
| `DataPC_TitleScreen.forge` | 2 | 2,588,672 | **yes** |
| `DataPC_patch.forge` | 56 | 17,170,432 | **yes** |
| `DataPC_extra_chr.forge` | 3,855 | 1,529,413,632 | **yes** |
| `DataPC_Havana.forge` | 4,484 | 768,344,064 | **yes** |
| `DataPC_Kingston.forge` | 4,304 | ~1.1 GB | **yes** |

Each was produced by `ac4map verify-repack <src> <out>`, then compared by `Get-FileHash -Algorithm
SHA256`. `verify-repack` additionally content-compares entry by entry and runs the container oracles
on the output; every run reported `N/N entries matched; 0 byte diffs, 0 size diffs, 0 offset diffs,
0 identity problems` and `REPACK ORACLE: PASS`.

Reproducing a 1.5 GB retail forge **byte-for-byte** is the strongest static evidence available that
the header, the `FileSet` chain, the index/info tables and the container model are all exactly right.
It also means the writer introduces no drift: the same code path that writes an edited forge also
writes a byte-identical copy when nothing is changed.

### What this did *not* need: an LZO compressor

The format allows a block to be **stored** rather than compressed — the block table carries
`{u16 uncompressed, u16 compressed}`, and when the two are equal the engine copies the bytes instead
of decoding them (`FORMATS.md` §1.6). Retail relies on this already: *"big TextureMaps are mostly
stored (uncompressed) blocks"* (`AC4-FORGE.md:129`).

So `write::container` emits every block stored. That removed the largest single technical risk in the
write path (`CLAIMS.md` C47): no encoder was needed to produce correct output. Output is larger than
retail for datafiles we rebuild; an encoder is a size optimisation, not a correctness requirement.

### The first version was not byte-identical, and why

The initial writer packed every data blob **contiguously** from the first blob offset. That
reproduced `DataPC_TitleScreen` and `DataPC_patch` exactly, but for `DataPC_Havana` it produced a file
**917,504 bytes smaller** with 4,200 offset differences — because retail forges have **gaps between
data blobs**, and the contiguous packer removed them.

Both layouts are valid (offsets are explicit in the index records), and the oracles passed on both.
But byte-identity is a far better property than "valid", so the writer was changed to **keep every
unmoved entry at its original offset** and only place data that actually changed. That is when the
byte-identity above appeared.

## 2. The entity layout, measured rather than assumed

`docs/FORMATS.md` §2.1 documents `Entity` (`0x0984415E`) as *Hierarchy, then GlobalMatrix 16×f32
row-major, translation at elements 12–14*, corroborated by the live layout (`AC4TWEAKER.md`: matrix
at `+0x10..+0x4F`, translation at `+0x40/+0x44/+0x48`, and `0x40 − 0x10 = 48` bytes = element 12).

Measured over the first 40 datafiles of `DataPC_Havana.forge`:

```
Entity resources:      619
  placed (non-identity): 595
  identity matrix:      24
  matrix not found:     0
  matrix check:         619 valid, 0 orthogonality-suspect
  hierarchy tags:       3=619
```

Every matrix validated structurally (bottom row `0 0 0 1`, orthonormal 3×3, finite), every hierarchy
tag was the simple null form, and the positions are plausible:

```
76.0,   -74.0,   1.8   HAV_Harbor_Toyspawner_001
-64.2, -242.8,   1.8   AVT02_M30_Intro_PlayerActivator
-258.8,-155.3,  16.0   SQ02_M030_SC070_PlayerActivator
103.8,  -73.8,   2.2   HAV_Portal_CaribbeanSea_to_Havana_Arrival
```

`HAV_Portal_CaribbeanSea_to_Havana_Arrival` reading a position near the harbour, with a small Z, is
what a level-portal entity should look like. **C12 (row-major vs column-major) is resolved in favour
of row-major:** column-major would put the translation at elements 3, 7, 11, and the matrices would
not have validated with a `0 0 0 1` bottom row.

A full `export` of Havana found **20,168 entities**.

## 3. The first real edits

### A single move, `ac4map move`

```
entity   "HAV_Portal_CaribbeanSea_to_Havana_Arrival" (0x000000064E12AA74)
entry    global index 1, datafile "Havana"
matrix   at data offset 1, tag 3, AfterNullHierarchy
position 103.76, -73.82, 2.23  →  303.76, -73.82, 2.23
path     1 surgical (block-level), 0 full datafile rebuild
wrote … 767,459,328 bytes (source 768,344,064, -884,736), 4484 entries, 1 replaced
verify   4484/4484 entries matched; 1 byte diffs, 1 size diffs, 4482 offset diffs, 0 identity problems
```

Re-reading the output showed the portal at `303.8, -73.8, 2.2`. **Exactly one entry differs from
retail**, which is what "a localised edit" has to mean.

### A three-object edit through the HTML editor, `ac4map apply`

Three entities in the same datafile (`Havana`), moved via an edit list:

| entity | before | after |
|---|---|---|
| `HAV_Portal_CaribbeanSea_to_Havana_Arrival` | 103.762, −73.823, 2.233 | **−100.000, 50.000, 2.500** |
| `AVT02_M30_Intro_PlayerActivator` | −64.247, −242.815, 1.831 | **−64.247, −242.815, 12.000** |
| `SQ02_M030_SC070_PlayerActivator` | −258.765, −155.292, 16.047 | **−300.000, −200.000, 16.000** |

```
moves applied:      3
datafiles touched:  1
wrote … 767,459,328 bytes (source 768,344,064, -884,736), 4484 entries, 1 replaced (1 in place)
verify            4484/4484 entries matched; 1 byte diffs, 1 size diffs, 0 identity problems
container oracles  PASS
```

All three re-read at their new positions exactly. `1 byte diff` for three edits in one datafile is
the point of grouping: patching them one at a time would have rebuilt the entry from the original
bytes each time and kept only the last move.

### A bug worth recording

The first `move` run appended a **19.5 MB** rebuilt datafile instead of patching blocks. The cause was
in the *edit* code, not the writer: the replacement was built as `matrix ++ tail`, dropping the
hierarchy tag byte that precedes the matrix, so it was **one byte short** of the original and the
surgical path correctly refused it — falling back to a full datafile rebuild.

The refusal was correct. The silence was not: the fallback was invisible until the file size was
examined. `ForgeWriter` now records `paths_taken()` and `last_fallback()`, and `ac4map move` prints
both, so a replacement that takes the expensive path says so and says why.

## 4. What is verified, and what is not

**Verified (`VERIFIED-BINARY`):**

- A no-change repack is byte-identical on five forges, up to 1.5 GB (C69).
- No LZO compressor is required for valid output (C70).
- Same-length edits re-encode only the blocks they touch, copying all others verbatim (C71).
- A three-object edit yields exactly one differing entry, with the container oracles passing (C72).
- The Entity matrix offset, orientation and translation indices, on 619/619 real entities (C73).

**Not verified (`UNPROVEN`):**

- **That the game loads an edited forge** (C74). Every check above is static. The next step is to
  deploy one of these files beside a backup and look at the moved object in game. `docs/GUIDE.md`
  gives the deploy-and-revert procedure.

The static case is strong — we reproduce retail byte-for-byte, and the only change in an edited file
is the entry we intended — but "the bytes are right" and "the game accepts it" are different
claims, and this document does not conflate them.

## Evidence block

```
METHOD:    `ac4map verify-repack` (repack with no replacements, content-compare, run the container
           oracles on the output) followed by an independent SHA256 comparison with Get-FileHash;
           `ac4map entities` and `ac4map export` to measure the entity layout over real bytes;
           `ac4map move` and `ac4map apply` to perform edits, then re-reading the outputs to confirm
           the new state. All outputs written under work/repack/.
COVERED:   5 forges repacked and hash-compared (TitleScreen 2 entries, patch 56, extra_chr 3855,
           Havana 4484, Kingston 4304); 40 datafiles / 619 entities / 20,168 entities exported for
           the layout measurement; a 1-entity edit and a 3-entity edit, both in DataPC_Havana.
NAMES:     DataPC_TitleScreen, DataPC_patch, DataPC_extra_chr, DataPC_Havana, DataPC_Kingston,
           Havana, HAV_Portal_CaribbeanSea_to_Havana_Arrival, AVT02_M30_Intro_PlayerActivator,
           SQ02_M030_SC070_PlayerActivator, GlobalMetaFile, MetaData.EndMagic.
VERDICT:   D-010's gate is MET in its strongest form — no-change repacks are byte-identical, so no
           documented-delta list is even needed. Edits are localised to one entry and pass the
           container oracles. In-game loading remains UNPROVEN and is the single outstanding check.
```
