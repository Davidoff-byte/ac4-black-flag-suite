# BATCH-CONFIG-v2 — frozen v2 decompile toolchain (CD-005 + CD-006 repair; MP + SP)

NEW v2 configuration/toolchain created under PM decisions **CD-005** and **CD-006**
(2026-12-20); frozen ONCE in `work/wp0/ORACLE-FREEZE-v2.json` after both MP and SP
allowlists/evidence/parser/tests were final. The 25 v1 frozen files in
`work/wp0/ORACLE-FREEZE.json` remain byte-identical and are never edited; v1 stays as
reference. v2 is generic for both binaries (`--binary sp|mp`). WP-2R touched only MP
outputs (adds 65 newly resolved `.c` files); SP tree `D:\AC4-RE\decomp\sp\` and
`D:\AC4-RE\decomp\work\sp\` are kept read-only by WP-2R (parser reads only, no writes/deletes).

## Interpreter / engine

- Python: `C:\Users\Administrator\.ida-mcp\venv\Scripts\python.exe` (Python 3.14.6,
  `idapro`/idalib, IDA 9.2.0, Hex-Rays 9.3.0.260213).
- Decompiler API: `idapro.open_database(work_copy, False)` (no auto analysis),
  `ida_hexrays.decompile(ea)`, `idapro.close_database(False)` (save=False). One idalib
  session per chunk (one chunk process per supervisor subprocess).

## New v2 files (all hash-frozen in `work/wp0/ORACLE-FREEZE-v2.json`)

| File | Role |
|---|---|
| `tools\ledger\v2\ledger_common_v2.py` | parser v2 (function-pointer/array-pointer declarators, `_Name@N`, MSVC C++ mangled qualified names, auto-`sub_<ADDR>` for non-auto named rows) + schema + strict hexrays-allowlist parser (imported by builder/verifier/batch v2) |
| `tools\ledger\v2\build_ledger_v2.py` | deterministic ledger builder v2 (parser v2 + optional `--hexrays-failure-allowlist`) |
| `tools\ledger\v2\verify_decomp_completeness_v2.py` | completeness verifier v2 (same A–G rules as v1 + CD-005/CD-006 allowlist/freeze rules H) |
| `tools\ledger\v2\negative_tests_v2.py` | tamper/negative/parser tests v2 (55 cases) |
| `tools\decompile\decompile_batch_v2.py` | resumable chunked Hex-Rays batch decompiler v2 with callee/thunk/library pre-warm |
| `tools\decompile\run_chunks_v2.py` | supervisor v2 (same timeout/retry/bisect policy as v1; passes pre-warm options) |
| `tools\decompile\BATCH-CONFIG-v2.md` | this file |
| `work\wp2r\hexrays_failure_allowlist.tsv` | PM-approved (CD-005) MP Hex-Rays failure allowlist (9 addresses, reason `hexrays_call_analysis_failed_valid_boundary`, columns `binary,address_hex,reason,witness_sha256`) |
| `work\wp2r\hexrays_failure_evidence\<address_hex>.md` | MP per-address failure evidence (9 files); `witness_sha256` = sha256 of file bytes |
| `work\wp1r\hexrays_failure_allowlist.tsv` | PM-approved (CD-006) SP Hex-Rays failure allowlist (16 remaining genuine failures after v2 pre-warm, reason `hexrays_decompile_returned_none_valid_boundary`) |
| `work\wp1r\hexrays_failure_evidence\<address_hex>.md` | SP per-address failure evidence (16 files); `witness_sha256` = sha256 of file bytes |

Also listed in the v2 freeze manifest as pre-existing frozen baseline references (already in
ORACLE-FREEZE.json): `work/wp0/baseline/funcs-{sp,mp}.tsv` and `funcs-{sp,mp}.meta.json`.

## Parser v2 (in `ledger_common_v2.py`)

Same source-file rules as v1 (UTF-8, non-empty, no NUL, leading `//`/`#` header lines
ignored, length-preserving comment/string blanking, header before first `{` at depth 0,
balanced braces, last non-empty line ends with `}`, semicolon rejected, header parens
required, non-empty signature, body_lines, sha256, no fake type-keyword names) with two
substantive fixes approved by CD-005:

1. **C function-pointer-return and array-pointer-return declarators.** v1 took the first
   balanced paren group as the parameter list and rejected trailing return-pointer `(...)`
   groups / array dimensions as `trailing_tokens_after_params` (103 MP function-pointer +
   100 SP function-pointer + 1 SP array-pointer headers). v2 keeps the v1 path for ordinary
   headers; only when tokens remain after the first balanced paren group does it parse the
   full C declarator:
   - all parentheses must balance; after the final `)` only optional C array dimension
     groups matching `^(?:\[[0-9A-Za-z_ ]+\])+$` may follow (e.g. `...[6]` or `...[6][2]`);
     any other trailing token fails;
   - the declared function name token is located in the header: boundary-checked exact match
     of the frozen name (or `j_`-stripped name, decorated base, demangled C++ qualified
     name, or allowed auto-sub name), followed by an optional Hex-Rays usercall marker
     `@<reg>` and `(`; if no boundary match, a unique substring occurrence followed by
     optional `@<reg>(` is accepted (mirrors v1's `name in header` tolerance for odd
     demangled C++ names). 0 or >1 candidates fail;
   - `params` = interior of the balanced paren group immediately after the function name;
     `signature` = complete whitespace-collapsed declarator header (non-empty; re-parses to
     itself);
   - malformed declarators (unbalanced parens, junk/malformed brackets after final `)`,
     missing or wrong name, fake type keyword) still fail.
   Examples accepted: `int (__thiscall ***__thiscall sub_C52258(char *this, _DWORD *a2, int a3))(_DWORD)`,
   `int (__stdcall *(__thiscall *__stdcall sub_1246C70(int a1))(int this, int a2))(int)`,
   `int (*sub_E94762())(void)`, `char (**__cdecl sub_7EFE30(unsigned int a1))[6]`.
2. **Decorated symbol names (exact normalization rules).**
   (a) *MSVC stdcall-style `_Name@<digits>`*: if frozen name matches
       `^_([A-Za-z_?$][A-Za-z0-9_?$@.]*)@([0-9]+)$`, the declared C name is accepted when
       it equals group(1): strip ONE leading `_` and the trailing `@<digits>` (stack byte
       count), preserving all other characters. Example: frozen `_WinMain@16` <-> declared
       `WinMain`. `__CxxThrowException@8` -> declared base `_CxxThrowException`. `j_` prefix
       stripping from v1 is unchanged.
   (b) *MSVC C++ mangled qualified names (CD-006)*: if frozen name matches
       `^\?([^@?]+(?:@[^@?]+)*)@@` and every `@`-separated component before `@@` is a simple
       identifier `^[A-Za-z_][A-Za-z0-9_]*$`, the demangled qualified name is the reversed
       component list joined by `::` (e.g. `?DestroyEngine@iZHybridReverbEngine@iZReverb@@...`
       -> `iZReverb::iZHybridReverbEngine::DestroyEngine`). The declaration is accepted only
       when the last declared token equals the first mangled component (the method name)
       AND the header prefix before the parameter list ends with the exact demangled
       qualified name at a token boundary. A bare method name or wrong scope fails.
   (c) *Named function printed by Hex-Rays as auto `sub_<ADDR>` (CD-006)*: accepted ONLY
       when the frozen funcs-list row has `name_auto == "0"` (non-auto name) AND the
       declared name token equals exactly `f"sub_{addr:X}"` for the funcs-list address
       (uppercase hex, no leading zeros). Requires `address` + `name_auto` arguments passed
       by builder/verifier/batch from the frozen funcs row; with missing/auto metadata the
       rule never applies. A bogus `sub_` name, auto-named row, or mismatched address fails.
   Ordinary headers keep exact v1 signature/params semantics. Parser v2 verified on all MP
   tree files (106,026/106,026 ok) and all SP tree files (130,241/130,241 ok), with 0
   signature/params changes on previously-valid files.

## Batch v2 pre-warm (`decompile_batch_v2.py`)

- Before decompiling each target function in the same IDA session, scan its instructions for
  direct `call` targets (`o_near` operand resolving to an IDA function start). This includes
  universe callees, `FUNC_THUNK` thunks skipped by `--skip-thunk` (e.g. `__libm_sse2_*`), and
  `FUNC_LIB`/skipped library functions. Callee list is sorted by address and capped at
  `--prewarm-max-callees` (default 64).
- Each callee not yet warmed OK in the session is decompiled first (`ida_hexrays.decompile`
  with `hexrays_failure_t`) purely to warm Hex-Rays' per-session call-analysis cache; output
  is discarded (never written for skipped/non-target functions). Failures are recorded and
  ignored; the target is still attempted. `--prewarm-depth N` (default 1) recursively warms
  callees of callees first (cycle-safe). `--prewarm none` disables pre-warm.
- Session-level `warmed_ok` avoids repeat work; per-row `prewarm` column records
  `addr:ok|cached|fail:<desc>` entries and `prewarm_ms` records pre-warm wall time (target
  `elapsed_ms` excludes it). Chunk manifests record `prewarm_mode`, `prewarm_depth`,
  `prewarm_max_callees`, `prewarm_stats`.
- Otherwise identical to v1: chunk size 500, output `<ADDR:08X>.c` (UTF-8, LF), rows
  `chunk_<k:05d>.tsv` written incrementally, complete-manifest resume, in-process retries 1
  (2 attempts), work-copy IDB hash before/after, canonical IDB hash before/after,
  refuses `--idb == --canonical-idb`, closes with save=False, sidecars reported.
- Existing destination `.c` files are NOT overwritten by default: a row for an address whose
  `<out-tree>/<ADDR:08X>.c` already exists is recorded `error` / `dest_exists_refused`
  (pass `--allow-overwrite-existing` only if explicitly intended). This guarantees v1 tree
  files stay intact.
- v2 row columns (TSV): `chunk,address,address_hex,rva,section,size,name,status,error,file,
  file_sha256,bytes,lines,signature,params,elapsed_ms,attempts,prewarm,prewarm_ms`.
- `run_chunks_v2.py` is the supervisor v2 with the same frozen policy (chunk 500, max_attempts
  3, chunk timeout 1800 s, bisect depth 4, one IDA session per chunk) and passes through
  `--prewarm/--prewarm-depth/--prewarm-max-callees/--allow-overwrite-existing`. Rows files are
  written incrementally and flushed per function; manifests include hashes + prewarm stats.

## Hex-Rays failure allowlist (CD-005 / CD-006; verifier v2 rule H)

- TSV paths: MP `work\wp2r\hexrays_failure_allowlist.tsv` (9 rows, reason
  `hexrays_call_analysis_failed_valid_boundary`); SP `work\wp1r\hexrays_failure_allowlist.tsv`
  (16 rows, reason `hexrays_decompile_returned_none_valid_boundary`). Header exactly
  `binary	address_hex	reason	witness_sha256` (tabs); rows sorted by address; no duplicate
  `(binary,address_hex)` rows; `binary` in `{sp,mp}`; `address_hex` = `0x`+8 uppercase hex;
  `reason` non-empty; `witness_sha256` = lowercase sha256 of the evidence markdown bytes.
- Evidence convention: `<allowlist dir>\hexrays_failure_evidence\<address_hex>.md` (sibling
  directory of the allowlist TSV: `work\wp2r\...` for MP, `work\wp1r\...` for SP). Every
  allowlist row's evidence file must exist, be non-empty UTF-8, mention its `address_hex`,
  sha256 == `witness_sha256`, and itself have a frozen entry in the v2 freeze manifest with
  that hash.
- Ledger row `no_body:hexrays_failure` is accepted ONLY if: address is in the frozen funcs
  list; no `<ADDR:08X>.c` source file exists in the tree; an allowlist row matching
  `(binary, address_hex)` exists; ledger `error` == `hexrays_failure_evidence:<reason>`
  exactly; the allowlist TSV itself is hash-frozen in `ORACLE-FREEZE-v2.json` (`frozen: true`,
  matching sha256); the evidence file matches `witness_sha256` and is also frozen.
- Verifier rejects: unlisted `no_body:hexrays_failure`; reason mismatch; an existing source
  file for a `no_body:hexrays_failure` row; missing/empty/not-UTF-8/address-mismatched/
  sha-mismatched/unfrozen evidence; duplicate allowlist rows; allowlist header/row format
  errors; allowlist entries for rows whose status is not `no_body:hexrays_failure`
  (ok/other/missing) or unknown addresses; allowlist or evidence not frozen in the freeze
  manifest; freeze missing/schema mismatch. `no_body:invalid_boundary` is NOT used for valid
  boundaries; all 9 MP and 16 SP allowlisted functions have valid boundaries (evidence
  documents predecessor/successor gaps + bytes + disasm/disassembly).
- MP: 9 addresses are genuine `call analysis failed` indirect-call failures in `FUNC_FUZZY_SP`
  functions (fail in plain fresh session, idat, flag-clear, v2 prewarm depth 1/2, and the
  74-address v2 batch). The other 65 of the 74 WP-2 error rows became `ok` under v2
  batch pre-warm.
- SP (CD-006): the 36 deterministic WP-1 `None` rows were probed with v2 pre-warm/options.
  The v2 36-address batch (`--prewarm direct --prewarm-depth 1`, private hash-verified SP
  IDB copy, same command re-run twice byte-identical 20/20) recovered **20** rows as genuine
  `ok` outputs (staged under `work\wp1r\sp_v2_recovered_probe\tree`, recorded in
  `work\wp1r\sp-recovered-provenance.json`); only the **16** that still failed in every
  probe mode and in the v2 batch are allowlisted. The 20 staged `.c` files are new files for
  addresses that have no file in the SP tree; adding them to `D:\AC4-RE\decomp\sp\` is
  new-file-only (no overwrite/delete of any existing SP tree file).
- Build_ledger_v2 precedence for a row with no source file: `is_import` -> `no_body:import`;
  `is_thunk` -> `no_body:thunk`; `is_library` -> `no_body:library`; allowlist row ->
  `no_body:hexrays_failure` (`error=hexrays_failure_evidence:<reason>`); boundary allowlist ->
  `no_body:invalid_boundary`; else `missing`.

## Frozen parameters (v2, same policy as v1)

| Parameter | Frozen value |
|---|---|
| chunk size | 500 functions |
| supervisor max_attempts | 3 |
| chunk timeout | 1800 s |
| bisect depth | 4 |
| in-process retries | 1 (2 attempts total) |
| skip flags (full batch) | `--skip-library --skip-thunk --skip-import` |
| output filename | `<ADDR:08X>.c` (8 uppercase hex digits), UTF-8, LF, single trailing NL |
| prewarm | default `direct`, depth 1, max-callees 64 (callee/thunk/library warm in same IDA session) |
| boundary allowlist | empty unless evidence provided |
| hexrays failure allowlist | only CD-005 PM-approved/frozen TSV + frozen evidence; MP has 9 rows; SP none yet |
| verifier sample | `--sample 200` (deterministic hash-ranked re-parse/re-hash audit; default seed `wp0-g1-g2`) |

## Commands

Use `$py = "C:\Users\Administrator\.ida-mcp\venv\Scripts\python.exe"`; run from project root
`D:\Default Project\projects\ac4-code-re`.

### MP — targeted v2 re-decompile (WP-2R executed; 74 error rows -> 65 ok + 9 unresolved)

```powershell
# lists derived from work/wp2/non_ok_triage.json (read-only): work/wp2r/lists/errors74.txt
& $py tools\decompile\decompile_batch_v2.py `
  --idb D:\AC4-RE\decomp\work\mp\AC4BFMP.exe.i64 --binary mp `
  --funcs work\wp0\baseline\funcs-mp.tsv --out-tree D:\AC4-RE\decomp\mp `
  --rows-dir D:\AC4-RE\decomp\work\mp\v2\rows --chunk-size 500 `
  --addresses-file work\wp2r\lists\errors74.txt `
  --expected-idb-sha256 e64a01fb78bd70fb0fead8992c5d4846cd1f732548bcc1d0ca596b9c65cc1f1b `
  --canonical-idb D:\AC4-RE\ida\AC4BFMP.exe.i64 `
  --prewarm direct --prewarm-depth 1 --inproc-retries 1
```

(`work\mp\AC4BFMP.exe.i64` is opened read-only, closed save=False, and re-hashed before/after;
no sidecars. The 104 parse_error `.c` files already in `D:\AC4-RE\decomp\mp\` are untouched
and parsed as `ok` by parser v2; only the 65 newly resolved `.c` files are added.)

### MP — ledger v2 + verifier v2 (expected counts: total 107,356; ok 106,026; no_body:thunk 971; no_body:library 350; no_body:hexrays_failure 9; parse_error 0; missing 0; orphan 0; PASS exit 0)

MP allowlist path is `work\wp2r\hexrays_failure_allowlist.tsv` (9 rows). The 65 newly resolved
files were added to `D:\AC4-RE\decomp\mp\` by v2 batch pre-warm; the 104 pre-existing
parse_error files were left untouched and are parsed `ok` by parser v2.

```powershell
& $py tools\ledger\v2\build_ledger_v2.py --binary mp --tree D:\AC4-RE\decomp\mp `
  --funcs work\wp0\baseline\funcs-mp.tsv --meta work\wp0\baseline\funcs-mp.meta.json `
  --hexrays-failure-allowlist work\wp2r\hexrays_failure_allowlist.tsv `
  --ledger-out D:\AC4-RE\decomp\index\v2\ledger-mp.tsv `
  --summary-json D:\AC4-RE\decomp\index\v2\ledger-mp.summary.json `
  --manifest-json D:\AC4-RE\decomp\index\v2\ledger-mp.manifest.json

& $py tools\ledger\v2\verify_decomp_completeness_v2.py --binary mp `
  --tree D:\AC4-RE\decomp\mp --ledger D:\AC4-RE\decomp\index\v2\ledger-mp.tsv `
  --funcs work\wp0\baseline\funcs-mp.tsv --meta work\wp0\baseline\funcs-mp.meta.json `
  --summary D:\AC4-RE\decomp\index\v2\ledger-mp.summary.json `
  --manifest D:\AC4-RE\decomp\index\v2\ledger-mp.manifest.json `
  --hexrays-failure-allowlist work\wp2r\hexrays_failure_allowlist.tsv `
  --sample 200 --json-out work\wp2r\verify-mp-v2.json
```

(`--freeze` defaults to `<project>\work\wp0\ORACLE-FREEZE-v2.json`; supply `--freeze PATH` only
for isolated fixtures/negative tests.)

### SP — v2 recovery/allowlist/ledger/verify commands (WP-1 SP batch already completed; v2 does not re-decompile existing SP files)

Canonical SP IDB `D:\AC4-RE\ida\AC4BFSP.exe.i64` sha256
`dcb6df3ae6807b91c2289c22cc7797532672db4009dc8c3c628db5a6a7f29464`; work copy
`D:\AC4-RE\decomp\work\sp\AC4BFSP.exe.i64` (same sha; kept read-only by WP-2R).
SP tree `D:\AC4-RE\decomp\sp` (WP-1: 130,241 `.c` files; 141 parse_error `.c` files are
parsed `ok` by parser v2; existing files untouched). v2 index dir
`D:\AC4-RE\decomp\index\v2` (`ledger-sp.*`, never overwrite MP files). All v2 scripts take
`--binary sp`; parser/pre-warm/verifier are binary-generic. SP has 131,950 functions;
universe 130,277 after skips (918 library + 755 thunk flagged, 0 import).

SP 36 deterministic `None` rows were probed with v2 pre-warm using a private hash-verified
copy of the SP IDB (`work\wp1r\probe_copy\AC4BFSP.exe.i64`, sha `dcb6df3a...9464`, opened
read-only, closed with save=False; work copy + canonical hashes unchanged, no sidecars):

```powershell
# targeted v2 batch on the 36 None rows (WP-1R ran this into the staged work tree twice,
# same command: 20 ok / 16 error, 20/20 recovered .c byte-identical, rows identical)
& $py tools\decompile\decompile_batch_v2.py `
  --idb work\wp1r\probe_copy\AC4BFSP.exe.i64 --binary sp `
  --funcs work\wp0\baseline\funcs-sp.tsv `
  --out-tree work\wp1r\sp_v2_recovered_probe\tree `
  --rows-dir work\wp1r\sp_v2_recovered_probe\rows --chunk-size 500 `
  --addresses-file work\wp1r\lists\sp_none36.txt `
  --expected-idb-sha256 dcb6df3ae6807b91c2289c22cc7797532672db4009dc8c3c628db5a6a7f29464 `
  --canonical-idb D:\AC4-RE\ida\AC4BFSP.exe.i64 `
  --prewarm direct --prewarm-depth 1 --inproc-retries 1
```

The 20 recovered `.c` files (addresses/list/hashes in `work\wp1r\sp-recovered-provenance.json`)
are new files only: copy them into `D:\AC4-RE\decomp\sp\` without overwriting or deleting any
existing SP tree file (the v2 driver itself refuses to overwrite existing `.c`; an explicit
new-file-only copy is required, e.g. copy each staged file only if destination does not
exist and fail otherwise). The 16 addresses that still fail in every probe mode and the v2
batch are documented in `work\wp1r\hexrays_failure_evidence\` and allowlisted in
`work\wp1r\hexrays_failure_allowlist.tsv`.

SP ledger v2 + verifier v2 (expected counts with 141 parse->ok, 20 recovered files added,
16 allowlisted: total 131,950 = ok 130,261 + no_body:hexrays_failure 16 + no_body:library 918
+ no_body:thunk 755; parse_error 0, missing 0, orphan 0; PASS exit 0):

```powershell
& $py tools\ledger\v2\build_ledger_v2.py --binary sp --tree D:\AC4-RE\decomp\sp `
  --funcs work\wp0\baseline\funcs-sp.tsv --meta work\wp0\baseline\funcs-sp.meta.json `
  --hexrays-failure-allowlist work\wp1r\hexrays_failure_allowlist.tsv `
  --ledger-out D:\AC4-RE\decomp\index\v2\ledger-sp.tsv `
  --summary-json D:\AC4-RE\decomp\index\v2\ledger-sp.summary.json `
  --manifest-json D:\AC4-RE\decomp\index\v2\ledger-sp.manifest.json

& $py tools\ledger\v2\verify_decomp_completeness_v2.py --binary sp `
  --tree D:\AC4-RE\decomp\sp --ledger D:\AC4-RE\decomp\index\v2\ledger-sp.tsv `
  --funcs work\wp0\baseline\funcs-sp.tsv --meta work\wp0\baseline\funcs-sp.meta.json `
  --summary D:\AC4-RE\decomp\index\v2\ledger-sp.summary.json `
  --manifest D:\AC4-RE\decomp\index\v2\ledger-sp.manifest.json `
  --hexrays-failure-allowlist work\wp1r\hexrays_failure_allowlist.tsv `
  --sample 200 --json-out work\wp1r\verify-sp-v2.json
```

If a future SP batch rebuild is ever needed, `run_chunks_v2.py` accepts the full generic
flags (`--binary sp --funcs funcs-sp.tsv --out-tree ... --rows-dir ... --skip-library
--skip-thunk --skip-import --prewarm direct --prewarm-depth 1 --prewarm-max-callees 64`);
the v2 driver refuses to overwrite existing `.c` files by default.

## v2 error taxonomy

| Status / error | Meaning | Allowed at G1/G2 v2? |
|---|---|---|
| `ok` | parseable body file under parser v2 (signature + braces + name + sha256) | yes |
| `no_body:import` | no file; frozen list `is_import=1` | yes |
| `no_body:thunk` | no file; frozen list `is_thunk=1` (`FUNC_THUNK`) | yes |
| `no_body:library` | no file; frozen list `is_library=1` (`FUNC_LIB`) | yes |
| `no_body:invalid_boundary` | no file; address in `--boundary-allowlist` with non-empty evidence | yes (evidence required; not used for valid boundaries) |
| `no_body:hexrays_failure` | no file; address in frozen funcs list + frozen PM-approved allowlist row (`binary,address_hex,reason,witness_sha256`) + matching frozen evidence file + ledger error `hexrays_failure_evidence:<reason>`; no source file | yes ONLY via CD-005 allowlist + frozen evidence (MP: 9 addresses) |
| `parse_error` | file exists but parser v2 rejected it | **no — must be 0** |
| `missing` | no file and no justification | **no — must be 0** |
| `duplicate_source_files:<n>` | >1 tree file maps to one address | **no** |
| row `error` `decompile_returned_None` / `<ExceptionType>: <msg>` | Hex-Rays returned None/threw; no file | must be resolved or covered by evidence+allowlist before gate |
| supervisor crash/timeout | retried up to 3, bisected; exhausted -> `chunk_failures.json` | must be resolved before gate |

## Work-copy / canonical IDB strategy

Canonical IDBs `D:\AC4-RE\ida\AC4BF{SP,MP}.exe.i64` are read-only oracles; tools refuse to
open a path equal to `--canonical-idb`; only hash-verified work copies are opened, with
`open_database(..., False)` / `close_database(False)`. Work copy + canonical sha256 are
recorded before/after and no `.id0/.id1/.id2/.nam/.til` sidecars may be created. Any in-memory
IDB flag mutation (probe only, e.g. FUNC_FUZZY_SP clear) is never saved.
