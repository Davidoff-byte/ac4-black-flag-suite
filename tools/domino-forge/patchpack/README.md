# tools/patchpack — reusable AC4 Domino patch-pack builder (T-025)

Static/offline tooling that turns a declarative patch spec for an AC4 Black Flag
`DominoScriptDefinition` record into **baseline + patched v27 `Mods\...\DataPC_<Mod>.forge`
packages** with a self-describing manifest, exact byte diffs and a static verifier.  It never
launches the game and never writes outside its `--out` directory (retail install, prior-art
trees, `tools/logic`, `tools/t019..t024`, `work/t019..t024` are read-only inputs).

Two packaging modes:

| mode | source of the baseline record/datafile | use |
|---|---|---|
| `override` | T-020 inventory (`extracted/logic/inventory/domino_inventory.tsv`) maps a resource id (or a `.bin` source record) to retail archive/entry copies; every selected host-entry datafile is overridden in the Mods forge with the target record body patched | arbitrary script resource override |
| `carrier` | proven T-024 `DomProbe1f` prior-art carrier forge entry (read-only) is the baseline datafile; script `0x3fac4e0501` is patched with the same spec ops and both forges are re-emitted with the pinned T-024 stamp `0x6d6f6d31` | live-test carrier path; reproduces T-024 packages **byte-identically** |

## Files

| file | role |
|---|---|
| `domino_patchpack.py` | library + CLI (`build`, `check`/`verify`, `sandbox`) |
| `verify_patchpack.py` | oracle + negative/tamper self-test (`RESULT: PASS` exit 0) |
| `spec_schema.json` | JSON Schema for `domino-patchpack-spec/1` |
| `README.md` | this document |
| `domino_lib.py`, `forge_lib.py`, `lzo1x.py` | **byte-identical copies** of `tools/logic/domino_lib.py`, `tools/t019/forge_lib.py`, `tools/t019/lzo1x.py` (kept unmodified; `verify_patchpack.py` re-checks sha256 equality) |
| `specs/t024_domprobe1f.json` | carrier reproduction spec for T-024 |
| `specs/demo_stele_proximity_const.json` | demo override spec on another selected script |

Deliverables: demo package `extracted/patchpack/demo/` (baseline/patched forges + manifest +
`spec.json` + `source/` + `sandbox/` plan; ~2.75 MB total); oracle scratch `work/t025/oracle/`;
report `reports/T-025.md`.

## Requirements / read-only inputs

* `py -3.14`, Python stdlib only (numpy optional for reflection speed).
* Retail game dir (read-only): `D:\SteamLibrary\steamapps\common\Assassin's Creed IV Black Flag`
  (`AC4BFSP.exe` reflection + retail v27 archives in override mode).
* `D:\AC4-RE\ac4tweaker\hashes\Hashes.hl` (read-only; class/field names).
* `extracted/logic/inventory/domino_inventory.tsv` (T-020; override mapping).
* Carrier spec only: `D:/AC4-DOMINO/build/Mods/DomProbe1f/DataPC_DomProbe1f.forge` (prior-art,
  read-only).
* Override paths `--game`, `--hashes`, `--inventory` are overridable on the CLI.

## Quick start

```powershell
# carrier reproduction of the T-024 DomProbe1f packages (byte-identical to T-024)
py -3.14 tools\patchpack\domino_patchpack.py build --spec tools\patchpack\specs\t024_domprobe1f.json --out work\t025\repro_t024

# demo override package (Domino_Stele_AccomplishmentProximity constant 30.0 -> 45.0)
py -3.14 tools\patchpack\domino_patchpack.py build --spec tools\patchpack\specs\demo_stele_proximity_const.json --out extracted\patchpack\demo --sandbox

# static check an existing package (manifest integrity + forge parse + shas + round-trip + spec recompute + diff count)
py -3.14 tools\patchpack\domino_patchpack.py check --package extracted\patchpack\demo
py -3.14 tools\patchpack\domino_patchpack.py verify --package extracted\patchpack\demo   # alias

# sandbox plan helper: composes T-024 invocation templates, NEVER launches
py -3.14 tools\patchpack\domino_patchpack.py sandbox --package extracted\patchpack\demo --sandbox-dir D:\AC4DOM5-sandbox

# oracle + tamper test
py -3.14 tools\patchpack\verify_patchpack.py
```

## Patch spec (`domino-patchpack-spec/1`)

JSON object; see `spec_schema.json`. Top-level: `schema`, `name`, `mode` (`override`|`carrier`),
`mod_name`, optional `forge_stamp` (default `0x6d6f6d31`, pinned for deterministic builds),
`target`, `copies` (override), `carrier` (carrier), and non-empty `patches`.

**Values** are JSON literals; a decoded-tree tuple is `{"$t":[...]}` and bytes are
`{"$b":"hex"}` (lossless `domino_lib.from_json` convention; e.g. `("ptr",5,123)` →
`{"$t":["ptr",5,123]}`).  `expect_old` is compared with a type-preserving canonical JSON
compare (so `2` ≠ `2.0`).

**Selectors** (`match`): match decoded objects in deterministic pre-order; must resolve to
exactly one object unless `index` is given.  Keys: `class` (name like
`SetEntityPositionOperator` or crc), `id` (object `_id`, hex/dec), `text` (exact `Text`),
`where` / `where_not` (field → value), `index` (0-based among matches).  Example:
`{"class":"SetEntityPositionOperator","id":"0x3fac4e0514","where":{"PositionOperation":2,"OrientationOperation":5,"Text":"p1f move"}}`.

Supported ops:

1. **`set_field`** — set a direct field literal on the matched object:
   ```json
   {"op":"set_field","match":{"class":"SetEntityPositionOperator","id":"0x3fac4e0514"},
    "field":"PositionOperation","expect_old":2,"value":0}
   ```
2. **`set_port_constant`** — rewrite a constant slot (`_dyn[dyn_index][5]`, optionally with
   `expect_type` = `TypeData.BaseType`):
   * `"via":"constant_data"` (default): inside the matched operator's `ConstantData.Arguments`;
     select the port by `port_index` (the operator exposed argument whose `IndexInOperator`
     equals it and whose handle is referenced by the ConstantData entry's `Arg`), or by
     `arg_id`, or by `constant_index`.  Example — rewrite a SubScript operator input constant:
     ```json
     {"op":"set_port_constant","match":{"class":"DominoSubScriptOperator","id":"0xacecc373f"},
      "via":"constant_data","port_index":1,"dyn_index":0,"expect_type":25,"expect_old":0,"value":1}
     ```
   * `"via":"initial_value"`: on a matched `DominoVariableDefinition`, edits
     `InitialValue.Value._dyn[dyn_index][5]`:
     ```json
     {"op":"set_port_constant","match":{"class":"DominoVariableDefinition","id":"0xacecc3759"},
      "via":"initial_value","dyn_index":0,"expect_type":10,"expect_old":30.0,"value":45.0}
     ```
   * `"via":"dyn"`: edits `matched_object._dyn[dyn_index][5]`.
3. **`set_path`** — absolute tree path to a dict key or list index:
   ```json
   {"op":"set_path","path":"EngineScriptObjectHolder[3].InitialValue.Value._dyn[0][5]",
    "expect_old":30.0,"value":60.0}
   ```
   Paths are `$.Field`, `Field.Sub`, `Field[0].Sub`, `_dyn[0][5]`; strings are double-quoted
   with no spaces.

Every patch must actually change the value (a no-op or mismatching `expect_old` fails).
Decoding and encoding use `domino_lib` losslessly: the builder first proves
`encode(decode(source_body)) == source_body`, applies the patches to a deep copy, re-encodes,
re-decodes, re-encodes again, and records the exact differing byte offsets
`[[offset, before, after], ...]` between baseline and patched record bodies.

### `override` target + copy selection

`target`: `resource_id` (`0x...`) and/or `source_bin` (path to a raw record `.bin`, absolute or
project-relative).  With `source_bin`, the record's root `_id` is checked against
`resource_id`, optional `source_body_sha256` is verified, and the body sha must be among the
selected retail copies (else fail unless `allow_source_body_mismatch`).  The source record is
stored once in the package under `source/`.

`copies`:
* `policy`: `all_non_backup` (default), `all`, `first_non_backup`, `first`, `smallest_entry`.
* `exclude_backup_archives` (default `true`): skips `archive_kind=backup` / `_DataPC_*` backup
  archives (not loaded from retail); they are listed in the manifest with a skip reason.
* `archives` / `entries` allowlists, `exclude_archives`, `max_copies`.

**Inventory mapping**: every `domino_inventory.tsv` row for the resource id is a record
instance (archive, entry_id, entry_name, entry type, record index, body bytes/sha).  Rows are
grouped deterministically by `(archive, entry_id)` into copy groups; selection is applied per
group.  Selected groups are overridden in the forge keyed by retail **entry file_id** (one entry
per file_id; duplicate file_ids with identical bodies are deduplicated with a warning, differing
bodies are an error).  The manifest `mapping.groups` lists every copy group with `selected`,
`reason`, archive kind, entry, instance count, body shas.  Warnings are emitted for skipped
backup copies, non-overridden retail copies (listing them), multiple overridden entries and
multiple distinct bodies.  For each selected entry the builder re-reads the retail archive
(read-only), checks entry name/size and that the target record count/body shas match the
inventory, then replaces the target record body in place.  Baseline = the same retail datafile
re-serialized unmodified (`records_equal_retail=true`, `retail_stored_matches` records whether
the re-serialized bytes happen to equal retail stored bytes); patched = same serializer with
the target body replaced, so baseline/patched differ only in target body bytes + container
checksums.  **Which of several retail copies actually loads in a given save world is not proven
here** (static build only).

### `carrier` config

```json
"carrier": {"source_forge":"D:/AC4-DOMINO/build/Mods/DomProbe1f/DataPC_DomProbe1f.forge",
            "entry_id":"0x2c0a3fce0","entry_name":"CHR_P_EdwardKenway_Default",
            "root_class":"0x971a842e","script_id":"0x3fac4e0501",
            "source_body_sha256":"57712d1c3cf32a0fb2b6af6f9b54bb29624408d4f019940e70b830b5f1f7b37c"}
```
The baseline stored datafile is the carrier entry exactly as stored in the source forge;
patched is the same datafile re-serialized after patching the script record body.  Both are
written through `forge_lib.write_forge` with the pinned stamp and mod name `DomProbe1f`
(`<out>/{baseline,patched}/Mods/DomProbe1f/DataPC_DomProbe1f.forge`).

## Output package layout

```
<out>/spec.json                      exact copy of the input spec
<out>/source/<rid>_<sha16>.bin       stored baseline record source body/bodies
<out>/baseline/Mods/<mod>/DataPC_<mod>.forge
<out>/patched/Mods/<mod>/DataPC_<mod>.forge
<out>/manifest.json                  full manifest (see below)
<out>/sandbox/sandbox_plan.json      only with --sandbox / `sandbox`
<out>/sandbox/sandbox_commands.ps1   only with --sandbox / `sandbox` (commented, NOT executed)
```

Manifests are deterministic and relocation-independent (no per-output-dir absolute paths inside),
so rebuilding the same spec into another directory yields a byte-identical `manifest.json`.

`manifest.json` (`domino-patchpack-manifest/1`) records: generator tool files + sha256 and
upstream copy identity; environment (exe/hashes paths + shas); inputs (spec snapshot sha,
inventory path+sha, carrier source forge, stored source records, source_bin); target; full
copy-group mapping + warnings; per-entry datafile baseline/patched sizes, stored shas,
retail-vs-baseline flags, `baseline_vs_patched_diff`; per target record body sizes/shas,
exact `byte_diffs`, decoded before/after summaries (object counts by class, holders, changed
values with matched class/id/path); outputs (package-relative forge paths, sizes, shas,
parsed forge entries, baseline↔patched forge diff count/offsets/bound); patches; the computed
`checks` list; `static_check`; and `integrity.manifest_canonical_sha256` (sha256 of the
manifest JSON without the `integrity` key, sort_keys compact).

## `check` / `verify`

Recomputes everything from package files and prints `PASS`/`FAIL` per check, then
`CHECK: PASS|FAIL`; exit 0 only on PASS.  Checks:

* manifest readable / schema / `integrity_sha256` / stored check list consistency / `static_check` PASS;
* generator tool files shas match, local `domino_lib/forge_lib/lzo1x` sha256 equal upstream originals;
* environment exe + Hashes.hl shas match recorded;
* `spec.json` sha matches manifest and validates; inventory sha matches (override); stored
  source record files exist with exact bytes+sha; source_bin sha recorded;
* each baseline/patched forge exists, size + sha256 match, parses as v27 via `forge_lib`,
  entry table matches, first entry is `GlobalMetaFile` id 16;
* each override entry's stored datafile sha/bytes match, parses, record count matches, target
  record index/id/class/name and body size/sha match;
* cross-side: record counts equal, metadata equal, **only** target record bodies differ, stored
  datafile diff matches manifest;
* decode lossless round-trip of baseline and patched bodies, baseline body sha is among
  stored source records, `apply(spec.json patches, baseline)` recomputes the patched body
  byte-for-byte, recomputed byte diffs == manifest, recomputed decoded before/after summaries
  and changed values == manifest;
* baseline↔patched forge byte diff count/offsets match manifest and stay within the recorded
  sanity bound (`body_diff_bytes + 4 * affected_32KiB_blocks + 16`);
* decoded top-level summary present.

## Sandbox helper (documented, never launches)

`build ... --sandbox` (or `domino_patchpack.py sandbox --package <pkg>`) reads the T-024
template scripts from `tools/t024/` (`run_t024.ps1`, `make_sandbox.ps1`, `witness.py`,
`prelaunch_state.ps1`, `retail_hashes.ps1`, `evaluate.py`; hashes recorded), and writes
`sandbox/sandbox_plan.json` + `sandbox/sandbox_commands.ps1` containing commented, fully
substituted invocation templates for a fresh sandbox (default `D:\AC4DOM5-sandbox`) with the
package's baseline and patched forges and mod name.  It does **not** execute PowerShell, does
not create a sandbox, does not launch or touch the game; `launched` is always `false`.  A live
run additionally needs explicit approval, a frozen pre-written numbered oracle, fresh sandbox,
restored save between the two runs and retail hash checks (see the T-024 protocol in
`reports/T-024.md`).  Only the `carrier` mode matches the live-proven DomProbe1f mod name /
protocol; override-mode runtime application is unverified.

## Oracle (`verify_patchpack.py`) and negative tests

Run: `py -3.14 tools\patchpack\verify_patchpack.py` (scratch under `work/t025/oracle/`; clears
and rebuilds that directory).  It checks:

1. local library copies byte-identical to upstream originals; required files present.
2. **T-024 reproduction**: builds `specs/t024_domprobe1f.json` and requires baseline/patched
   forges to be **byte-identical** to `work/t024/mods/{baseline,patched}/...` and to the T-024
   manifest shas (`4f2fe207…edad`, `43a839ff…cbe6`), record diff `[[1662,2,0]]`, decoded
   `PositionOperation` 2→0, 4-byte forge diff.
3. **demo package**: `extracted/patchpack/demo` exists, rebuilding the demo spec is
   byte-identical (forges + manifest), 16 copy groups / 1 selected / 1 warning, constant
   30.0→45.0, body diff `[[1096,240,52],[1097,65,66]]`, pack < 10 MB, `check` + `verify` PASS.
4. **spec op / input coverage**: builds an extra `set_port_constant` (`constant_data`,
   `port_index=1`, enum 0→1) package and a `set_path` + `source_bin` package in
   `work/t025/oracle/`; both must PASS `check`.
5. **sandbox helper**: plan exit 0, `launched=false`, 6 T-024 templates hashed, commands
   reference the package forges and baseline/patched `run_t024.ps1`.
6. **tamper tests** (each must make `check` exit non-zero): patched forge byte flip, baseline
   forge byte flip, manifest field tamper (diff_count), `spec.json` value tamper, source record
   tamper, deleted manifest, and a forge flip with manifest sha/size+integrity recomputed
   (caught by stored-datafile/record checks).

## T-024 reproduction result

The carrier build from `specs/t024_domprobe1f.json` reproduces T-024's packages
**byte-identically**: baseline 2,785,280 B sha256
`4f2fe207de2c2fda59e66b3f61c96c617869bfc66e0fcac8c6aa9cde5f33edad`, patched 2,785,280 B sha256
`43a839fffb212b6874536d31146482b9abba9d97a1bf91a17934352e14ffcbe6`; script body 1,910 B diff
exactly `[[1662, 2, 0]]` (`SetEntityPositionOperator` `PositionOperation` 2→0); the forges differ
in 4 bytes (`0x29e08d, 0x29e08f, 0x29e090, 0x2a359d`).

## Demo result

`extracted/patchpack/demo`: `Domino_Stele_AccomplishmentProximity` (rid `0xacecc3736`, record
body 1,213 B sha256 `64ed8768…10e84`), a `DominoVariableDefinition` (`0xacecc3759`)
`InitialValue` Float constant **30.0 → 45.0** (`set_port_constant`/`initial_value`), body bytes
change at offsets 1096 `0xf0→0x34` and 1097 `0x41→0x42` (IEEE-754 float 0x41f00000 →
0x42340000).  The inventory has 16 copy groups; policy `smallest_entry` selects
`DataPC_Intro.forge:DataBlock_MYS_Intro_01_Body` (55,168 B) and the manifest warns that 15
other retail copies are NOT overridden.  Mod name `PatchPackDemo`; baseline/patched forges are
1,376,256 B each.

## Limitations / unverified

* **No live run**: nothing here launches the game.  Runtime effect of the demo patch and of
  arbitrary override-mode patches is unverified; which copy of a multi-copy script actually
  loads in a save world is unknown.  The only live-proven path remains the T-024 carrier.
* Override mode re-serializes the retail datafile with stored (uncompressed) container blocks
  via `forge_lib.Datafile.serialize()`; baseline stored bytes may differ from the retail stored
  bytes (`retail_stored_matches=false`) while all decoded records are identical.  The game's
  acceptance of arbitrary reserialized host datafiles is only inferred from the proven carrier
  / T-019 mod loading, not tested per script here.
* `check` needs read-only access to the retail exe + `Hashes.hl` (reflection/round-trip) and,
  for override packages, the T-020 inventory; it fails clearly if they are missing.
* Inventory is trusted as the copy map (the builder re-reads the selected retail entries and
  verifies entry size, record count and body shas against it).
* Source record files are stored only as baseline evidence; package is not a standalone decoder.
* No publishing/upload, no anti-cheat/DRM interaction, single-player offline only; extracted
  script bodies/forge packages are game-derived data — keep them under `extracted/`/`work/`
  (git-ignored), do not redistribute.
