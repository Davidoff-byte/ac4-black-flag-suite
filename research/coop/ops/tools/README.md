# ops/tools — which copy is authoritative

Audited 2026-11-08 (cleanup pass, triggered by review-minors finding stale peer copies).

## Wire model: ONE authority

**`ops/tools/peer9.py` is the only authoritative wire model.** It is proto 11:

| model | value | asserted by |
|---|---|---|
| `SIZEOF_PLAYERSTATE` | **576** | `--selftest` |
| `sizeof(EntityState)` | **52** | `--selftest` |
| `sizeof(EntityPacket)` | **6672** | `--selftest` |
| `NET_PROTO_VER` | **11** | `netstate.h` |

How that was established (not assumed):

- `ops/tools/wire_model_test.py:36` — `PEER9 = ROOT / "ops" / "tools" / "peer9.py"`; the oracle loads
  this path and nothing else.
- `ops/tools/e0b_run.py:33` — `PEER = os.path.join(OPS, "tools", "peer9.py")`.
- `ops/evidence/E0-B/README.md:7` — "Peer script: `bf-coop/ops/tools/peer9.py`".
- `py -3.14 ops/tools/peer9.py --selftest` → `576 / 52 / 6672`;
  `py -3.14 ops/tools/wire_model_test.py` → PASS (exit 0).

## Do NOT cite these — stale proto-9 snapshots (kept on purpose)

| path | `SIZEOF_PLAYERSTATE` | `NET_PROTO_VER` | state |
|---|---|---|---|
| `ref/AC4Coop/tools/peer9.py` | 560 | 9 | **STALE** — tracked file of the `ref/AC4Coop` submodule |
| `ref/AC4Coop/docs/ops/tools/peer9.py` | 560 | 9 | **STALE** — tracked file of the same submodule |

Both also carry the old `sizeof(EntityState)=56`, `sizeof(EntityPacket)=7184`. Any 560/56/7184 figure
comes from one of these and is wrong for the current plugin.

**They were not deleted, deliberately** (rules: never delete what you cannot prove redundant):

1. `ref/AC4Coop` is a **git submodule** (`HEAD b120cfc`), not a directory of this repo. Both files are
   `git ls-files`-tracked there, so deleting them dirty / modifies a vendored upstream checkout.
2. `ref/AC4Coop/tools/peer9.py` is not a pure duplicate: it has `--ent` (non-kill entity record) and a
   class `EntityAssembler` that the authoritative copy does not have, and the tracked
   `ref/AC4Coop/tools/solo_run.py:109` launches it as a sibling. Deleting it would remove the only copy
   of that feature.
   **Superseded 2026-11-08:** `--ent` has been **ported into `ops/tools/peer9.py`** (proto-11 world
   model, `make_bind_record()` → the same chunked `encode_entity_wire()`, 52-byte `EntityState`, no
   `hullHP` / no 56-byte record / no 7184 constant) and `--selftest` now round-trips an `--ent` record.
   The stale copy is no longer the only home of the feature; both `EntityAssembler` and `--ent` now
   exist in the authoritative peer.
3. `ref/AC4Coop/tools/` also holds the **only** copies of `spine_gate.py`, `decomp.py` and `crc_names.py`,
   which the gate and `audit/tools/run_audit.py:202` genuinely load. The directory is load-bearing.

## Known live misreference (reported, not silently "fixed")

**RESOLVED 2026-11-08.** `ops/tools/bind_homing.py:16` used to point `PEER` at
`../../ref/AC4Coop/tools/peer9.py` — the stale proto-9 peer — while passing `--ent`, which existed only
there. `--ent` is now in the authoritative peer, and `bind_homing.py` points `PEER` at its own sibling
`ops/tools/peer9.py`. It also runs `peer9.py --selftest` before homing and refuses to proceed unless the
peer reports `sizeof(PlayerState)=576`, so a future repoint to a stale copy fails loudly instead of
silently timing out against a proto-11 plugin.

## Options the authoritative peer covers

`ops/tools/peer9.py` now implements every feature the stale copy had, so there is no reason to run it:

| option | meaning |
|---|---|
| `--walk`, `--still`, `--pos`, `--echo-pos`, `--world`, `--scene` | player-state lane |
| `--loss`, `--jitter`, `--duration`, `--port`, `--to` | harness |
| `--ship-hp`, `--ship-max` | proto-10/11 ship hull fields |
| `--kill`, `--hp`, `--dead` | `KIND_KILL` entity lane |
| `--ent OBJID` | **non-kill (`KIND_GUARD`) entity lane**, chunked proto-11 encode; this is the lane `bind_homing.py` drives |
| `--selftest` | 576 / 52 / 6672 + player, kill and `--ent` round-trips |


## Single-copy tools (nothing to dedupe)

`wire_model_test.py` → `ops/tools/` only. `spine_gate.py`, `decomp.py`, `crc_names.py` →
`ref/AC4Coop/tools/` only. Do not create a second copy of any of these.

## Two tool trees (I-110, 2026-11-27) - who owns what

Measured 2026-11-27: `ref/AC4Coop-sail/tools/` (plugin checkout @ b04e3a4) = 64 files, `ops/tools/` = 100 files,
27 names in both. Compare is content with CRLF/LF normalised. Nothing was deleted.

- **Plugin tree (`<plugin>/tools/`) owns build, gate and in-game-protocol tools**: they version with `src/` and
  are what the pre-commit hook runs: `spine_gate.py`, `verify_signatures.py`, `decomp.py`, `make_build_info.ps1`,
  `provenance_gate.py` (I-703), `dump_triage.py` (I-705), `ini_keys.py` (I-706), `pilot.py`, `two_copy.ps1`,
  `scorecard.py`, `lobby_*`, `relay_*`, `wire_tap.py`, `known_builds.txt`.
- **`ops/tools/` owns run scoring, evidence and RE-session tools** that never ship with a build: `triage.py`,
  `claim_lint.py` (I-708/I-709), `solo_gate.py`, `handoff.py`, `known.py`, `memdiff*`, `parse_shipdelta*`,
  `vt_*`, `ida_batch.py`, `set_experiment_ini.py`, the `_*.py` one-offs.
- **Wire model**: `ops/tools/peer9.py` stays the single authority (section above). The plugin copy is older.

Duplicates (27). Same content (13): bus.py bus_watch.py dm.py e2_site_patterns.py gate.py gate_parse.py
gen_status.py mkseat.py null_join_scan.py pe.py session_read.py tester_diag.ps1 watch_seats.py.
Different (14), line counts sail/ops:

| file | sail | ops | recommendation |
|---|---|---|---|
| peer9.py | 596 | 766 | keep **ops** (authority, newer model); plugin copy is stale |
| ps3_query.py | 90 | 190 | keep **ops** (larger); diff before touching the plugin copy |
| coop_report.py | 1115 | 1115 | same length, content differs: diff, then keep one in the plugin |
| ad_table, check_idb, e0b_run, fn_match, fuzzy_match, pick_target, ps3_structs, restore_funcs, sig_exact, sig_locate, sig_match | +5..+11 | - | sail copies are longer by a near-constant 5 lines (likely a header/path shim, *unverified* - not diffed line by line); keep the **plugin** copy for sig_*/fn_match (signature tooling), ops for RE helpers |

Recommendation (not applied): for each "same content" file keep the plugin copy and replace the ops copy with a
one-line pointer only after a reader grep proves no ops script imports it by relative path.
