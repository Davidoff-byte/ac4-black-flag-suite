# AC4MAP

A map creator/editor for **Assassin's Creed IV Black Flag** (PC, singleplayer, AnvilNext / "Scimitar" engine).

Author and modify AC4 maps: place and move scenery, author new terrain and island shapes, add
entities and spawns, and repack the result into a forge the retail executable will load.

## Status

**Working map editor.** You can open a level, see its placed objects on a map, move them, and write a
new `.forge` that is content-verified and passes every container oracle. See **`docs/GUIDE.md`** for
the workflow.

Proven, not assumed:

- **A no-change repack is byte-identical to the original** — SHA256-equal on five forges, including
  `DataPC_extra_chr.forge` (1.5 GB) and `DataPC_Havana.forge` (768 MB). Reproducing retail
  byte-for-byte is why the container model can be trusted (`CLAIMS.md` C69).
- **An edit changes exactly one entry.** Three objects moved in one session reported `1 byte diff,
  1 size diff` against retail, and all three re-read at their new positions (C72).
- **723,947 container blocks checksum clean; 75,093 datafiles end exactly at their recorded size**
  (C54).
- The **game install is never written to.** The write boundary refuses it in code, with a test.

**One thing is not yet verified: that the game loads an edited forge** (C74). Every check above is
static. Deploy beside a backup and look — `docs/GUIDE.md` has the procedure.

**Stack: Rust**, reusing the BF-RW project's `bf_assets` reader as a path dependency (D-013), plus an
independent byte-level parser of our own (`crates/ac4map/src/layout.rs`) for the checks `bf_assets`
does not perform — it skips Adler-32 entirely (C52), so those oracles are additive rather than a
re-run of the same arithmetic.

The target is the **retail 2013 game** — `AC4BFSP.exe`, 45,056,040 bytes. This is not an editor for
any rewrite.

## The editor

```powershell
cargo build --release

# 1. open a level in a single self-contained HTML page (no server, nothing leaves the machine)
ac4map view "<game>\DataPC_Havana.forge" work\havana-editor.html

# 2. drag objects, then download the edit list

# 3. write the new forge
ac4map apply "<game>\DataPC_Havana.forge" work\edits.json work\havana-edited.forge

# 4. back up, then deploy
```

Full instructions, including the backup and revert procedure, are in **`docs/GUIDE.md`**.

## Commands

```
view <forge> <html>          interactive top-down editor, one self-contained file
apply <forge> <json> <out>   apply an edit list and write a repacked forge
move <src> <out> NAME        move one entity directly (--to X,Y,Z or --delta DX,DY,DZ)
entities <forge>             list entities and positions (--datafile, --grep, --all, --stats)
export <forge> <csv>         dump every entity's name, id and position
verify <path>...             run the container oracles over forges
verify-repack <src> <out>    repack unchanged and prove the result matches
repack <src> <out>           rebuild a forge
entries <forge>              list a forge's datafiles
overlap <a> <b>              which file_ids two forges share
diff <a> <b>                 decode the same file_id twice and compare
paths [--check]              resolved paths
oracles [phase]              the phase gates and their PASS conditions
```

See `docs/ROADMAP.md` for the phase plan and `docs/CLAIMS.md` for what is currently proven.

## Relationship to AC4Coop

This is a **separate project** with its own repository, claims ledger and decisions. It shares:

- the reverse-engineering knowledge base (IDBs, decomp spine, PS3 symbol maps)
- the evidentiary conventions (claims with status, `METHOD`/`COVERED`/`NAMES` on every negative)
- the reference assets on `D:\AC4-RE\`

It deliberately does **not** share code, build output, or runtime behaviour with the co-op mod.
That project is a native injected ASI; this one is an offline file editor. Nothing here runs
inside the game.

## Non-goals

- Co-op, networking, or anything runtime-multiplayer.
- An injected in-game overlay. The deliverable is an **external desktop GUI**; the game is used
  only to verify that a repacked level loads.

## Target

| Item | Value |
|---|---|
| Executable | `AC4BFSP.exe` (singleplayer) |
| Image base | `0x400000`, no ASLR |
| Game install | `D:\SteamLibrary\steamapps\common\Assassin's Creed IV Black Flag` |
| Primary IDB | `D:\AC4-RE\ida\AC4BFSP.exe.i64` (470.3 MB, 2026-12-01) |
| MP IDB (secondary) | `D:\AC4-RE\ida\AC4BFMP.exe.i64` (297.9 MB) |

Class names resolve through a hash dictionary. **Two different dictionaries exist and they are not
interchangeable** — see `docs/FORMATS.md` §1.9:

- `D:\AC4-RE\ac4tweaker\hashes\Hashes.hl` (22,947,626 bytes) is an **uncompressed** record list:
  `u32 count` (820,037) then `{u32 crc32, u16 len, char name[len]}`. It is **multi-game**, so a hit
  in it is not evidence about AC4.
- AnvilToolkit's *embedded* `hashes.hl` is the fast-lzma2 frame with 276,086 names.

Class hashes are `zlib.crc32(class_name)` — corroborated by `crc32("NavigationManager")` =
`0x09B9C3F3`, matching `AC4TWEAKER.md` independently.

## Layout

```
Cargo.toml       workspace; declares the `bf_assets` path dependency (D-013)
crates/
  ac4map/        the library
    adler.rs       Adler-32 in the LZO variant AC4 uses (a=0,b=0, NOT the zlib default)
    layout.rs      independent byte-level forge/container parser, for the checks bf_assets skips
    hash*.rs       the Hashes.hl name dictionary
    entity.rs      locating an entity's authored GlobalMatrix
    edit.rs        the scene, the edit list, and the HTML editor
    query.rs       entry listing, cross-forge file_id overlap, content diff
    verify.rs      the phase-gate oracles
    write.rs       container + forge serialization, block-level patching
    paths.rs       every filesystem path, and the game-install guard
  ac4map-cli/    the `ac4map` binary
docs/          reference and evidence (start here)
  GUIDE.md         how to use the editor, including deploy and revert
  PRIOR-ART.md     what already exists, and what provably does not
  FORMATS.md       forge container, world/scenery/entity and terrain formats
  ARCHITECTURE.md  the layers, what crosses each boundary, the invariants
  CLAIMS.md        claims ledger with status and independent checks
  DECISIONS.md     D-0NN decision records
  ROADMAP.md       phase plan, oracles, terrain options, risk register
  evidence/        dated evidence runs, each with METHOD / COVERED / NAMES
tools/         Python reference tooling; `paths.py` mirrors the Rust `paths` module
work/          gitignored scratch: extracts, repacked forges, editor pages
ref/           gitignored local scratch
```

## Reading order for an agent

1. `docs/PRIOR-ART.md` — what exists, what does not, and where the prior art lives
2. `docs/FORMATS.md` — the binary formats, with citations
3. `docs/CLAIMS.md` — what may be treated as fact, and what may not
4. `docs/ARCHITECTURE.md` — the layers and the invariants they must hold
5. `docs/ROADMAP.md` — the current phase and its exit gate
6. `docs/DECISIONS.md` — decisions already made and why

## Ground rules

These are inherited from the co-op project's `RULES-RE.md` and are binding here.

1. **IDA is the oracle.** Indexes, decompiled trees and wikis are hints. Prove against the binary.
2. **"Not a function" is not "no function."** Scan backwards for a prologue before concluding.
3. **Every negative claim carries `METHOD` / `COVERED` / `NAMES`**, or it is `UNPROVEN`.
4. **Every RE constant needs a VA, an offset, or a `file:line`.** No floating facts.
5. **Never port an offset from the PS3 build.** The two layouts provably differ.
6. **Define the oracle before building.** State the PASS/FAIL signal first; "it works" is not
   correctness, and a checker is never weakened to make something pass.
7. **Static analysis first.** A live game run is the last resort, not the first tool.
8. **An implementer's claim must be independently checked** by a different agent before it is
   treated as fact.

## Forge v26 (`multi/`) read support (2026-12-19)

The reader also handles **forge version 26** archives (`multi/*.forge`, e.g. the five
`DataPC_AC3MP_*` maps), **read-only**:

- `layout.rs`: v26 header fields (`max_entries_per_set` @+0x18, `fileset_count` @+0x1C,
  `first_fileset_offset` @+0x20), 16-byte index records (`u64 offset, u32 file_id, u32 size`),
  0xBC-byte info records, and entry sizes reported as the on-disk span `index size + 0x1B8`.
- `v26.rs`: v26 datafile payload (`FILEDATA` header 0x1BC, two containers, 9-byte body header,
  32-bit ids) normalised to the v27-style `Resource`, so `entities`, `export`, `view`, `entries`,
  `diff`, `overlap` and `verify` work on v26 maps. `entity.rs` reads the v26 direct `GlobalMatrix`
  at object-data offset 0 (no Hierarchy field).
- **Writing v26 is not supported.** `repack`, `verify-repack`, `move`, `apply` and `build-mod`
  refuse a v26 source with `v26 read-only: writing not supported`; `sibling-check` is v27-only.
  v27 behaviour is unchanged.

## Licensing caution

Two reference artifacts carry licence obligations that constrain how we may use them:

- **`anvil-formats`** (Kalmarv) is **GPL-3.0-or-later** and covers **only** Riders Republic
  (forge v27, zstd) and Shaun White Skateboarding (v26, LZO2A). It is **read-only** — no
  serializer. Its *format knowledge* is usable and is cited in `docs/FORMATS.md`; copying its
  **code** into this project would impose GPL-3.0 on the whole project. Do not copy code without
  a deliberate decision recorded in `docs/DECISIONS.md`.
- **AnvilToolkit's** `hashes.hl` is a community redistribution of a 276k-name dictionary and is
  used here as a lookup table, not vendored into the repository.

No game files, decompiled code, or extracted assets are committed. See `docs/DECISIONS.md`
(D-005, D-006).
