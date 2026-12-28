#!/usr/bin/env python3
"""verify_decomp_completeness_v2.py - FROZEN G1/G2 mechanical-completeness verifier v2 (CD-005).

NEW file (v1 verify_decomp_completeness.py untouched/frozen). Uses parser v2
(tools/ledger/v2/ledger_common_v2.py: C function-pointer-return declarators + MSVC
decorated `_Name@N` <-> `Name`) and adds the optional, tightly-controlled
--hexrays-failure-allowlist TSV (CD-005).

    python verify_decomp_completeness_v2.py --binary sp|mp --tree <dir> --ledger <tsv> \
        --funcs <exported function list tsv> [--meta <funcs.meta.json>] \
        [--summary <ledger.summary.json>] [--manifest <ledger.manifest.json>] \
        [--boundary-allowlist <tsv>] [--hexrays-failure-allowlist <tsv>] \
        [--freeze <ORACLE-FREEZE-v2.json>] [--sample N] [--seed S] [--json-out <path>]

PASS (exit 0) requires ALL of the complete v1 rules A-G (same substantive checks as v1,
using parser v2 for source parsing/re-parsing) PLUS the allowlist rules:

H. --hexrays-failure-allowlist TSV (optional):
   * TSV header exactly: binary, address_hex, reason, witness_sha256; no duplicate
     (binary, address_hex) rows; binary in {sp,mp}; address_hex = 0x+8 uppercase hex;
     reason non-empty; witness_sha256 = 64 lowercase hex.
   * The allowlist file itself MUST be hash-frozen in the freeze manifest
     (--freeze, default <project>/work/wp0/ORACLE-FREEZE-v2.json): its project-relative
     path must have a frozen entry (`frozen: true`) whose sha256 equals the actual sha256
     of the allowlist TSV. Missing/unfrozen/tampered allowlist FAILS.
   * Evidence file convention: <allowlist dir>/hexrays_failure_evidence/<address_hex>.md.
     For every allowlist row the evidence file must exist, be non-empty UTF-8, mention
     the address_hex, have sha256 == witness_sha256, and its own frozen entry in the
     freeze manifest must exist (`frozen: true`) with that same sha256. Missing/tampered/
     unfrozen evidence FAILS.
   * Ledger row `no_body:hexrays_failure` is accepted ONLY when: the row's address is in
     the frozen funcs list (rule A/B), no source file exists for it in the tree
     (<ADDR:08X>.c absent), an allowlist row with matching (binary, address_hex) exists,
     and the ledger error equals `hexrays_failure_evidence:<reason>` exactly. Unlisted
     `no_body:hexrays_failure`, reason mismatch, or an existing source file FAIL.
   * Every allowlist row MUST correspond to a ledger row whose status is exactly
     `no_body:hexrays_failure` (allowlist entries for ok/other/missing rows or unknown
     addresses FAIL). `no_body:hexrays_failure` is never accepted without an allowlist
     row. Boundary / library / thunk / import justification rules are unchanged from v1
     (precedence in build_ledger_v2: import, thunk, library, hexrays_failure,
     invalid_boundary; a row with another status cannot be excused by the allowlist).

Tamper / negative tests: tools/ledger/v2/negative_tests_v2.py. Frozen under CD-005
(work/wp0/ORACLE-FREEZE-v2.json). Do not weaken.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import ledger_common_v2 as LC  # noqa: E402

TOOL_VERSION = "2.0.0"
MAX_REPORT_FAILURES = 60
PROJECT_ROOT = Path(__file__).resolve().parents[3]
DEFAULT_FREEZE_REL = Path("work") / "wp0" / "ORACLE-FREEZE-v2.json"


def _project_rel(path: Path) -> str:
    try:
        return path.resolve().relative_to(PROJECT_ROOT.resolve()).as_posix()
    except Exception:
        return path.resolve().as_posix().replace("\\", "/")


def _load_freeze(freeze_path: Path):
    data = json.loads(freeze_path.read_text(encoding="utf-8"))
    files = {}
    dups = []
    for e in data.get("files", []):
        if not isinstance(e, dict):
            continue
        key = str(e.get("path", "")).replace("\\", "/")
        if key in files:
            dups.append(key)
        files[key] = e
    return data, files, dups


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description="Frozen G1/G2 decompilation completeness verifier v2.")
    ap.add_argument("--binary", required=True, choices=["sp", "mp"])
    ap.add_argument("--tree", required=True)
    ap.add_argument("--ledger", required=True)
    ap.add_argument("--funcs", required=True)
    ap.add_argument("--meta", default=None)
    ap.add_argument("--summary", default=None)
    ap.add_argument("--manifest", default=None)
    ap.add_argument("--boundary-allowlist", default=None)
    ap.add_argument("--hexrays-failure-allowlist", default=None)
    ap.add_argument("--freeze", default=None)
    ap.add_argument("--sample", type=int, default=0)
    ap.add_argument("--seed", default="wp0-g1-g2")
    ap.add_argument("--json-out", default=None)
    a = ap.parse_args(argv)

    fails = []

    def fail(code, detail=""):
        fails.append(f"{code}: {detail}" if detail else code)

    tree = Path(a.tree)
    ledger_path = Path(a.ledger)
    funcs_path = Path(a.funcs)
    report = {"tool": "verify_decomp_completeness_v2.py", "tool_version": TOOL_VERSION,
              "tool_sha256": LC.sha256_file(Path(__file__)),
              "ledger_common_v2_sha256": LC.sha256_file(HERE / "ledger_common_v2.py"),
              "binary": a.binary, "verdict": "FAIL", "failures": [], "failures_total": 0}
    try:
        _run(a, tree, ledger_path, funcs_path, fails, report)
    except Exception as ex:  # never crash without a verdict
        fail("exception", f"{type(ex).__name__}: {ex}")

    ok = len(fails) == 0
    report["verdict"] = "PASS" if ok else "FAIL"
    report["failures"] = fails[:MAX_REPORT_FAILURES]
    report["failures_total"] = len(fails)
    report["exit_code"] = 0 if ok else 1
    if a.json_out:
        p = Path(a.json_out)
        p.parent.mkdir(parents=True, exist_ok=True)
        p.write_text(json.dumps(report, indent=2, sort_keys=True) + "\n", encoding="utf-8")
    print(json.dumps({k: report[k] for k in ("verdict", "binary", "failures_total", "exit_code")}))
    for f in fails[:MAX_REPORT_FAILURES]:
        print("FAIL " + f)
    if a.json_out:
        print("report:", a.json_out)
    return 0 if ok else 1


def _run(a, tree, ledger_path, funcs_path, fails, report):
    def fail(code, detail=""):
        fails.append(f"{code}: {detail}" if detail else code)

    report["inputs"] = {
        "tree": str(tree), "ledger": str(ledger_path), "funcs": str(funcs_path),
        "ledger_sha256": LC.sha256_file(ledger_path) if ledger_path.is_file() else None,
        "funcs_sha256": LC.sha256_file(funcs_path) if funcs_path.is_file() else None,
        "hexrays_allowlist": str(a.hexrays_failure_allowlist) if a.hexrays_failure_allowlist else None,
        "hexrays_allowlist_sha256": None,
        "freeze": None, "freeze_sha256": None,
    }
    if not tree.is_dir():
        return fail("tree_missing", str(tree))
    if not ledger_path.is_file():
        return fail("ledger_missing", str(ledger_path))
    if not funcs_path.is_file():
        return fail("funcs_missing", str(funcs_path))

    # ---- A. frozen function list --------------------------------------------
    funcs_rows, order, fhdr, ferrs = LC.parse_funcs_tsv(funcs_path)
    for e in ferrs[:20]:
        fail("funcs_parse", e)
    report["funcs_rows"] = len(order)

    meta = None
    image_base = 0x400000
    if a.meta:
        mp = Path(a.meta)
        if not mp.is_file():
            fail("meta_missing", str(mp))
        else:
            meta = json.loads(mp.read_text(encoding="utf-8"))
            image_base = int(meta.get("image_base", image_base))
            if meta.get("binary") and meta.get("binary") != a.binary:
                fail("meta_binary_mismatch", f"{meta.get('binary')} != {a.binary}")
            if meta.get("function_tsv", {}).get("sha256") != report["inputs"]["funcs_sha256"]:
                fail("meta_funcs_sha_mismatch", "meta.function_tsv.sha256 != funcs sha256")
            if meta.get("idb_unchanged") is False:
                fail("meta_idb_changed", "work-copy IDB changed during export")
            if meta.get("canonical_idb_unchanged") is False:
                fail("meta_canonical_idb_changed", "canonical IDB changed")

    # ---- allowlist (boundary, v1) --------------------------------------------
    allow = {}
    if a.boundary_allowlist:
        ap = Path(a.boundary_allowlist)
        if not ap.is_file():
            fail("allowlist_missing", str(ap))
        else:
            with open(ap, "r", encoding="utf-8", newline="") as fh:
                h = fh.readline().rstrip("\r\n").split("\t")
            if h[:3] != ["binary", "address_hex", "reason"]:
                fail("allowlist_header", str(h))
            else:
                with open(ap, "r", encoding="utf-8", newline="") as fh:
                    fh.readline()
                    for ln, line in enumerate(fh, start=2):
                        line = line.rstrip("\r\n")
                        if not line:
                            continue
                        parts = line.split("\t")
                        if len(parts) < 3 or not parts[2].strip():
                            fail("allowlist_row", f"line {ln}: missing reason")
                            continue
                        allow[(parts[0].strip().lower(), parts[1].strip().upper().replace("0X", "0x"))] = parts[2].strip()

    # ---- allowlist (hexrays failure, v2 / CD-005) -----------------------------
    hex_entries = {}
    hex_allow_sha = None
    used_hex_keys = set()
    if a.hexrays_failure_allowlist:
        hap = Path(a.hexrays_failure_allowlist)
        if not hap.is_file():
            fail("hexrays_allowlist_missing", str(hap))
        else:
            hex_allow_sha = LC.sha256_file(hap)
            report["inputs"]["hexrays_allowlist_sha256"] = hex_allow_sha
            parsed = LC.parse_hexrays_allowlist(hap)
            if not parsed["header_ok"]:
                fail("hexrays_allowlist_header", str(parsed["header"]))
            for e in parsed["errors"]:
                if not e.startswith("allowlist_header:"):
                    fail("hexrays_allowlist_parse", e)
            for key in parsed["duplicates"]:
                fail("hexrays_allowlist_duplicate_row", f"{key[0]} {key[1]}")
            hex_entries = parsed["entries"]
            # freeze manifest validation: allowlist file must be hash-frozen
            freeze_path = Path(a.freeze) if a.freeze else (PROJECT_ROOT / DEFAULT_FREEZE_REL)
            report["inputs"]["freeze"] = str(freeze_path)
            freeze_files = {}
            if not freeze_path.is_file():
                fail("hexrays_freeze_missing", str(freeze_path))
            else:
                report["inputs"]["freeze_sha256"] = LC.sha256_file(freeze_path)
                try:
                    fdata, freeze_files, fdups = _load_freeze(freeze_path)
                    if fdata.get("schema") != "ac4-oracle-freeze/2":
                        fail("hexrays_freeze_schema", str(fdata.get("schema")))
                    for d in fdups:
                        fail("hexrays_freeze_duplicate_path", d)
                except Exception as ex:
                    fail("hexrays_freeze_unparseable", f"{type(ex).__name__}: {ex}")
                    freeze_files = {}
            if freeze_files:
                rel = _project_rel(hap)
                ent = freeze_files.get(rel)
                if ent is None:
                    fail("hexrays_allowlist_not_frozen", rel)
                else:
                    if ent.get("frozen") is not True:
                        fail("hexrays_allowlist_not_frozen", f"{rel}: frozen!=true")
                    if ent.get("sha256") != hex_allow_sha:
                        fail("hexrays_allowlist_sha_mismatch",
                             f"freeze {ent.get('sha256')} != actual {hex_allow_sha}")
            # per-entry evidence validation (all rows, used or not)
            for key, ent in sorted(hex_entries.items()):
                addr_hex = ent["address_hex"]
                ev_path = hap.parent / LC.HEXRAYS_EVIDENCE_DIR / f"{addr_hex}.md"
                ev_ok = True
                if not ev_path.is_file():
                    fail("hexrays_evidence_missing", f"{addr_hex}: {ev_path.name}")
                    ev_ok = False
                else:
                    raw = ev_path.read_bytes()
                    if len(raw) == 0:
                        fail("hexrays_evidence_empty", addr_hex)
                        ev_ok = False
                    actual = LC.sha256_bytes(raw)
                    if actual != ent["witness_sha256"]:
                        fail("hexrays_evidence_sha_mismatch",
                             f"{addr_hex}: allowlist {ent['witness_sha256'][:16]}.. actual {actual[:16]}..")
                        ev_ok = False
                    try:
                        text = raw.decode("utf-8")
                    except UnicodeDecodeError:
                        fail("hexrays_evidence_not_utf8", addr_hex)
                        text = ""
                        ev_ok = False
                    if addr_hex.upper() not in text.upper():
                        fail("hexrays_evidence_address_mismatch", addr_hex)
                        ev_ok = False
                    if freeze_files:
                        erel = _project_rel(ev_path)
                        fent = freeze_files.get(erel)
                        if fent is None:
                            fail("hexrays_evidence_not_frozen", erel)
                            ev_ok = False
                        else:
                            if fent.get("frozen") is not True:
                                fail("hexrays_evidence_not_frozen", f"{erel}: frozen!=true")
                                ev_ok = False
                            if fent.get("sha256") != ent["witness_sha256"]:
                                fail("hexrays_evidence_freeze_sha_mismatch",
                                     f"{erel}: freeze {fent.get('sha256')} != witness {ent['witness_sha256']}")
                                ev_ok = False
                if ev_ok:
                    report.setdefault("hexrays_evidence_checked", []).append(addr_hex)

    # ---- ledger header + rows ------------------------------------------------
    with open(ledger_path, "r", encoding="utf-8", newline="") as fh:
        lhdr = fh.readline().rstrip("\r\n").split("\t")
        if lhdr != LC.LEDGER_COLUMNS:
            fail("ledger_header_mismatch", str(lhdr))
            report["ledger_rows"] = None
            return
        raw_lines = [ln for ln in fh.read().split("\n") if ln != ""]

    report["ledger_rows"] = len(raw_lines)
    if len(raw_lines) != len(order):
        fail("row_count_mismatch", f"ledger={len(raw_lines)} funcs={len(order)}")

    counts = {}
    seen = {}
    dup_list = []
    unknown_list = []
    missing_list = []
    hexrays_failure_list = []
    ok_addrs = []
    ok_source_files = set()
    parsed_ok = 0
    row_status_by_hex = {}

    for i, line in enumerate(raw_lines):
        ln_no = i + 2
        line = line.rstrip("\r")
        parts = line.split("\t")
        if len(parts) != len(LC.LEDGER_COLUMNS):
            fail("ledger_col_count", f"line {ln_no}: {len(parts)} cols")
            continue
        r = dict(zip(LC.LEDGER_COLUMNS, parts))
        try:
            addr = int(r["address"])
        except Exception:
            fail("ledger_bad_address", f"line {ln_no}: {r['address']!r}")
            continue
        if not (0 <= addr < (1 << 32)):
            fail("ledger_address_range", f"line {ln_no}")
        if addr in seen:
            dup_list.append(f"0x{addr:08X}")
            fail("duplicate_address", f"0x{addr:08X} lines {seen[addr]} and {ln_no}")
            continue
        seen[addr] = ln_no
        status = r["status"]
        counts[status] = counts.get(status, 0) + 1
        row_status_by_hex[r["address_hex"]] = status
        if r["binary"] != a.binary:
            fail("row_binary", f"0x{addr:08X}: {r['binary']!r}")
        if r["address_hex"] != f"0x{addr:08X}":
            fail("row_address_hex", f"0x{addr:08X}: {r['address_hex']!r}")

        fr = funcs_rows.get(addr)
        if fr is None:
            unknown_list.append(f"0x{addr:08X}")
            fail("ledger_address_not_in_funcs", f"0x{addr:08X} line {ln_no}")
            continue
        # ---- B. row vs frozen function list ---------------------------------
        exp_rva = int(fr["rva"])
        if r["rva"] != fr["rva"]:
            fail("row_rva_mismatch", f"0x{addr:08X}: ledger {r['rva']!r} funcs {fr['rva']!r}")
        if exp_rva != addr - image_base:
            fail("funcs_rva_imagebase_mismatch", f"0x{addr:08X}: rva {exp_rva:#x} != addr-{image_base:#x}")
        if r["section"] != fr["segment"]:
            fail("row_section_mismatch", f"0x{addr:08X}: ledger {r['section']!r} funcs {fr['segment']!r}")
        if r["size_upper_bound"] != fr["size"]:
            fail("row_size_mismatch", f"0x{addr:08X}: ledger {r['size_upper_bound']!r} funcs {fr['size']!r}")
        if r["name"] != fr["name"]:
            fail("row_name_mismatch", f"0x{addr:08X}: ledger {r['name']!r} funcs {fr['name']!r}")
        if r["auto_name"] != fr["name_auto"]:
            fail("row_auto_name_mismatch", f"0x{addr:08X}: ledger {r['auto_name']!r} funcs {fr['name_auto']!r}")

        if status == "ok":
            ok_addrs.append(addr)
            expected_src = LC.canonical_source_name(addr)
            if r["source_file"] != expected_src:
                fail("ok_source_file_name", f"0x{addr:08X}: {r['source_file']!r} != {expected_src!r}")
            fp = tree / r["source_file"] if r["source_file"] else None
            if fp is None or not fp.is_file():
                fail("ok_file_missing", f"0x{addr:08X}: {r['source_file']!r}")
                continue
            if r["source_file"] in ok_source_files:
                fail("ok_source_file_reused", r["source_file"])
            ok_source_files.add(r["source_file"])
            raw = fp.read_bytes()
            if len(raw) == 0:
                fail("ok_file_empty", f"0x{addr:08X}")
                continue
            actual_sha = LC.sha256_bytes(raw)
            if actual_sha != r["file_sha256"]:
                fail("ok_file_sha_mismatch", f"0x{addr:08X}: ledger {r['file_sha256'][:16]}.. actual {actual_sha[:16]}..")
            try:
                text = raw.decode("utf-8")
            except UnicodeDecodeError:
                fail("ok_file_not_utf8", f"0x{addr:08X}")
                continue
            actual_lines = len(text.splitlines())
            try:
                body_lines = int(r["body_lines"])
            except Exception:
                fail("ok_body_lines_nonnumeric", f"0x{addr:08X}: {r['body_lines']!r}")
                body_lines = -1
            if body_lines != actual_lines:
                fail("ok_body_lines_mismatch", f"0x{addr:08X}: ledger {body_lines} actual {actual_lines}")
            if not r["signature"]:
                fail("ok_empty_signature", f"0x{addr:08X}")
            ok, info, perr = LC.parse_function_source(text, fr["name"], address=addr, name_auto=fr["name_auto"])
            if not ok:
                fail("ok_reparse_failed", f"0x{addr:08X}: {perr}")
                continue
            if r["signature"] != info["signature"]:
                fail("ok_signature_mismatch", f"0x{addr:08X}")
            if r["params"] != info["params"]:
                fail("ok_params_mismatch", f"0x{addr:08X}")
            if r["error"] != "":
                fail("ok_nonempty_error", f"0x{addr:08X}: {r['error']!r}")
            parsed_ok += 1
        elif status in LC.ALLOWED_NO_BODY:
            if r["source_file"] != "" or r["signature"] != "" or r["file_sha256"] != "" or r["params"] != "":
                fail("no_body_has_body_fields", f"0x{addr:08X} {status}")
            try:
                bl = int(r["body_lines"])
            except Exception:
                bl = -1
            if bl != 0:
                fail("no_body_body_lines_nonzero", f"0x{addr:08X} {status}")
            if not r["error"]:
                fail("no_body_missing_reason", f"0x{addr:08X} {status}")
            if status == "no_body:import" and fr["is_import"] != "1":
                fail("no_body_import_unjustified", f"0x{addr:08X}")
            if status == "no_body:thunk" and fr["is_thunk"] != "1":
                fail("no_body_thunk_unjustified", f"0x{addr:08X}")
            if status == "no_body:library" and fr["is_library"] != "1":
                fail("no_body_library_unjustified", f"0x{addr:08X}")
            if status == "no_body:invalid_boundary":
                key = (a.binary, f"0x{addr:08X}")
                if key not in allow:
                    fail("no_body_invalid_boundary_unjustified", f"0x{addr:08X}")
                else:
                    exp_err = "boundary_evidence:" + allow[key]
                    if r["error"] != exp_err:
                        fail("no_body_invalid_boundary_reason_mismatch", f"0x{addr:08X}")
            if status == "no_body:hexrays_failure":
                key = (a.binary, f"0x{addr:08X}")
                if key not in hex_entries:
                    fail("no_body_hexrays_failure_unjustified", f"0x{addr:08X}")
                else:
                    used_hex_keys.add(key)
                    exp_err = LC.HEXRAYS_ERROR_PREFIX + hex_entries[key]["reason"]
                    if r["error"] != exp_err:
                        fail("no_body_hexrays_failure_reason_mismatch", f"0x{addr:08X}")
                    cand = tree / LC.canonical_source_name(addr)
                    if cand.exists():
                        fail("hexrays_failure_source_file_exists", f"0x{addr:08X}: {cand.name}")
                    hexrays_failure_list.append(f"0x{addr:08X}")
        else:
            if status == "parse_error":
                fail("parse_error_row", f"0x{addr:08X}: {r['error']}")
            elif status == "missing":
                missing_list.append(f"0x{addr:08X}")
                fail("missing_row", f"0x{addr:08X}")
            else:
                fail("disallowed_status", f"0x{addr:08X}: {status}")

    # ---- allowlist entries must all be used by a hexrays_failure row ----------
    funcs_hex = {f"0x{ad:08X}" for ad in order}
    for key in sorted(hex_entries):
        if key in used_hex_keys:
            continue
        b, addr_hex = key
        if addr_hex not in funcs_hex:
            fail("hexrays_allowlist_entry_unknown_address", f"{b} {addr_hex}")
        else:
            actual = row_status_by_hex.get(addr_hex)
            fail("hexrays_allowlist_entry_status_mismatch",
                 f"{b} {addr_hex}: actual_status={actual!r}")

    # ---- missing / dup / unknown from frozen list ----------------------------
    missing_addrs = [f"0x{ad:08X}" for ad in order if ad not in seen]
    if missing_addrs:
        fail("missing_addresses", f"{len(missing_addrs)}: {missing_addrs[:10]}")
    if dup_list:
        report["duplicate_addresses"] = sorted(set(dup_list))
    if unknown_list:
        fail("unknown_addresses_count", str(len(unknown_list)))

    # ---- E. tree orphans + duplicate tree files -------------------------------
    orphan_files = []
    tree_by_addr = {}
    for p in sorted(tree.iterdir(), key=lambda q: q.name):
        if not p.is_file() or p.suffix.lower() != ".c":
            continue
        if p.name not in ok_source_files:
            orphan_files.append(p.name)
        try:
            ad = int(p.stem, 16)
        except ValueError:
            continue
        tree_by_addr.setdefault(ad, []).append(p.name)
    if orphan_files:
        fail("orphan_tree_files", f"{len(orphan_files)}: {orphan_files[:10]}")
    dup_tree = {f"0x{ad:08X}": names for ad, names in tree_by_addr.items() if len(names) > 1}
    if dup_tree:
        fail("duplicate_tree_files", f"{len(dup_tree)} addresses: {list(dup_tree.items())[:5]}")

    # ---- G. deterministic stratified sample re-audit ---------------------------
    sample_info = []
    if a.sample and a.sample > 0 and ok_addrs:
        ranked = sorted(ok_addrs, key=lambda ad: hashlib.sha256(f"{a.seed}:{ad:08X}".encode()).hexdigest())
        picked = sorted(ranked[:min(a.sample, len(ranked))])
        for ad in picked:
            fp = tree / LC.canonical_source_name(ad)
            raw = fp.read_bytes()
            text = raw.decode("utf-8")
            ok, info, perr = LC.parse_function_source(text, funcs_rows[ad]["name"], address=ad,
                                                       name_auto=funcs_rows[ad]["name_auto"])
            if not ok:
                fail("sample_reparse_failed", f"0x{ad:08X}: {perr}")
                continue
            sample_info.append({"address_hex": f"0x{ad:08X}", "file": fp.name,
                                "file_sha256": LC.sha256_bytes(raw),
                                "signature": info["signature"], "body_lines": info["body_lines"]})

    report["summary"] = {
        "funcs_rows": len(order),
        "ledger_rows": len(raw_lines),
        "ok_rows": counts.get("ok", 0),
        "ok_reparsed": parsed_ok,
        "counts_by_status": {k: counts[k] for k in sorted(counts)},
        "parse_error": counts.get("parse_error", 0),
        "missing": len(missing_list),
        "missing_addresses": sorted(missing_list),
        "no_body_hexrays_failure": counts.get("no_body:hexrays_failure", 0),
        "hexrays_failure_addresses": sorted(hexrays_failure_list),
        "duplicate_addresses": sorted(set(dup_list)),
        "unknown_addresses": sorted(unknown_list),
        "orphan_files": orphan_files[:200],
        "orphan_files_count": len(orphan_files),
        "duplicate_tree_files": dup_tree,
    }
    report["hexrays_allowlist"] = {
        "path": str(a.hexrays_failure_allowlist) if a.hexrays_failure_allowlist else None,
        "sha256": hex_allow_sha,
        "entries_total": len(hex_entries),
        "entries_used": len(used_hex_keys),
        "evidence_checked": report.get("hexrays_evidence_checked", []),
    }
    if a.sample and a.sample > 0:
        report["sample"] = {"requested": a.sample, "seed": a.seed, "n": len(sample_info), "items": sample_info}

    # ---- F. optional summary / manifest reconciliation -------------------------
    if a.summary:
        sp = Path(a.summary)
        if not sp.is_file():
            fail("summary_missing", str(sp))
        else:
            try:
                s = json.loads(sp.read_text(encoding="utf-8"))
            except Exception as ex:
                fail("summary_unparseable", str(ex))
                s = None
            if isinstance(s, dict):
                if s.get("binary") != a.binary:
                    fail("summary_binary_mismatch", str(s.get("binary")))
                if s.get("ledger_rows") != len(raw_lines):
                    fail("summary_ledger_rows_mismatch", f"{s.get('ledger_rows')} != {len(raw_lines)}")
                if s.get("funcs_rows") != len(order):
                    fail("summary_funcs_rows_mismatch", f"{s.get('funcs_rows')} != {len(order)}")
                if s.get("ledger_sha256") != report["inputs"]["ledger_sha256"]:
                    fail("summary_ledger_sha_mismatch", "summary ledger_sha256 != actual ledger sha256")
                if s.get("funcs_sha256") != report["inputs"]["funcs_sha256"]:
                    fail("summary_funcs_sha_mismatch", "summary funcs_sha256 != actual funcs sha256")
                if s.get("counts_by_status") != {k: counts[k] for k in sorted(counts)}:
                    fail("summary_counts_by_status_mismatch",
                         f"summary {s.get('counts_by_status')} != actual {counts}")
                if s.get("parse_error") != counts.get("parse_error", 0):
                    fail("summary_parse_error_mismatch", f"{s.get('parse_error')} != {counts.get('parse_error', 0)}")
                if s.get("missing") != counts.get("missing", 0):
                    fail("summary_missing_mismatch", f"{s.get('missing')} != {counts.get('missing', 0)}")
                if "no_body_hexrays_failure" in s and s.get("no_body_hexrays_failure") != counts.get("no_body:hexrays_failure", 0):
                    fail("summary_no_body_hexrays_failure_mismatch",
                         f"{s.get('no_body_hexrays_failure')} != {counts.get('no_body:hexrays_failure', 0)}")
                if s.get("duplicate_addresses") != 0:
                    fail("summary_duplicate_addresses_nonzero", str(s.get("duplicate_addresses")))
                if s.get("orphan_files") != len(orphan_files):
                    fail("summary_orphan_files_mismatch", f"{s.get('orphan_files')} != {len(orphan_files)}")
    if a.manifest:
        mp = Path(a.manifest)
        if not mp.is_file():
            fail("manifest_missing", str(mp))
        else:
            try:
                m = json.loads(mp.read_text(encoding="utf-8"))
            except Exception as ex:
                fail("manifest_unparseable", str(ex))
                m = None
            if isinstance(m, dict):
                inp = m.get("inputs") or {}
                if inp.get("ledger_sha256") != report["inputs"]["ledger_sha256"]:
                    fail("manifest_ledger_sha_mismatch", "manifest ledger sha != actual")
                if inp.get("funcs_sha256") != report["inputs"]["funcs_sha256"]:
                    fail("manifest_funcs_sha_mismatch", "manifest funcs sha != actual")
                if m.get("binary") != a.binary:
                    fail("manifest_binary_mismatch", str(m.get("binary")))
                if inp.get("hexrays_failure_allowlist_sha256") != report["inputs"].get("hexrays_allowlist_sha256"):
                    fail("manifest_hexrays_allowlist_sha_mismatch",
                         f"manifest {inp.get('hexrays_failure_allowlist_sha256')} != verifier {report['inputs'].get('hexrays_allowlist_sha256')}")


if __name__ == "__main__":
    sys.exit(main())
