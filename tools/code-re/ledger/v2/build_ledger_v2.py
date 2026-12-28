#!/usr/bin/env python3
"""build_ledger_v2.py - deterministic ledger builder v2 (CD-005; NEW file, v1 untouched).

    python build_ledger_v2.py --binary sp|mp --tree <dir> --funcs funcs-<b>.tsv \
        --meta funcs-<b>.meta.json --ledger-out ledger-<b>.tsv \
        --summary-json ledger-<b>.summary.json --manifest-json ledger-<b>.manifest.json \
        [--boundary-allowlist boundary.tsv] [--hexrays-failure-allowlist allowlist.tsv]

Differences vs frozen build_ledger.py (v1):
  * uses parser v2 (tools/ledger/v2/ledger_common_v2.py) for source files, so valid
    C function-pointer-return declarators and MSVC decorated `_Name@N` <-> `Name` headers
    are parsed as `ok`;
  * optional --hexrays-failure-allowlist TSV (columns binary,address_hex,reason,witness_sha256)
    classifies a no-file, non-import/thunk/library row as `no_body:hexrays_failure` with
    error `hexrays_failure_evidence:<reason>` (CD-005). The verifier v2 separately requires
    the allowlist + evidence to be frozen in ORACLE-FREEZE-v2.json and the evidence sha256
    to match witness_sha256; this builder only maps the reason into the ledger row.
  * everything else (schema, deterministic ordering, orphan accounting, summary/manifest)
    is identical to v1; see verify_decomp_completeness_v2.py for the completeness rules.
"""
from __future__ import annotations

import argparse
import json
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import ledger_common_v2 as LC  # noqa: E402

TOOL_VERSION = "2.0.0"


def load_allowlist(path):
    out = {}
    if not path:
        return out
    p = Path(path)
    with open(p, "r", encoding="utf-8", newline="") as fh:
        header = fh.readline().rstrip("\r\n").split("\t")
        if header[:3] != ["binary", "address_hex", "reason"]:
            raise SystemExit(f"boundary allowlist header must be binary,address_hex,reason; got {header}")
        for ln, line in enumerate(fh, start=2):
            line = line.rstrip("\r\n")
            if not line:
                continue
            parts = line.split("\t")
            if len(parts) < 3 or not parts[2].strip():
                raise SystemExit(f"boundary allowlist line {ln}: needs binary, address_hex, non-empty reason")
            out[(parts[0].strip().lower(), parts[1].strip().upper().replace("0X", "0x"))] = parts[2].strip()
    return out


def load_hexrays_allowlist(path):
    out = {}
    if not path:
        return out
    p = Path(path)
    if not p.is_file():
        raise SystemExit(f"FAILED: hexrays failure allowlist not found: {p}")
    parsed = LC.parse_hexrays_allowlist(p)
    if parsed["errors"]:
        raise SystemExit(f"FAILED: hexrays failure allowlist errors: {parsed['errors'][:10]}")
    if parsed["duplicates"]:
        raise SystemExit(f"FAILED: hexrays failure allowlist duplicate rows: {parsed['duplicates'][:10]}")
    for key, ent in parsed["entries"].items():
        out[key] = ent["reason"]
    return out


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description="Build deterministic decompilation ledger (v2).")
    ap.add_argument("--binary", required=True, choices=["sp", "mp"])
    ap.add_argument("--tree", required=True)
    ap.add_argument("--funcs", required=True)
    ap.add_argument("--meta", required=True)
    ap.add_argument("--ledger-out", required=True)
    ap.add_argument("--summary-json", required=True)
    ap.add_argument("--manifest-json", required=True)
    ap.add_argument("--boundary-allowlist", default=None)
    ap.add_argument("--hexrays-failure-allowlist", default=None)
    ap.add_argument("--source-ext", default=".c")
    a = ap.parse_args(argv)

    tree = Path(a.tree)
    if not tree.is_dir():
        sys.exit(f"FAILED: tree not found: {tree}")
    funcs_path = Path(a.funcs)
    meta_path = Path(a.meta)
    funcs_rows, order, _hdr, ferrs = LC.parse_funcs_tsv(funcs_path)
    if ferrs:
        sys.exit(f"FAILED: frozen function list errors: {ferrs[:10]}")
    meta = json.loads(meta_path.read_text(encoding="utf-8"))
    if meta.get("binary") and meta.get("binary") != a.binary:
        sys.exit(f"FAILED: meta binary {meta.get('binary')} != {a.binary}")
    allow = load_allowlist(a.boundary_allowlist)
    hex_allow = load_hexrays_allowlist(a.hexrays_failure_allowlist)

    # ---- scan tree -----------------------------------------------------------
    files_by_addr = {}
    orphans = []          # relative names of .c files not matchable to a unique frozen function
    non_hex_stems = []
    ext = a.source_ext
    for p in sorted(tree.iterdir(), key=lambda q: q.name):
        if not p.is_file() or p.suffix.lower() != ext.lower():
            continue
        stem = p.stem
        try:
            addr = int(stem, 16)
        except ValueError:
            non_hex_stems.append(p.name)
            continue
        files_by_addr.setdefault(addr, []).append(p.name)

    rows = []
    dup_addresses = []
    missing_list = []
    hexrays_failure_list = []
    counts = {}
    orphan_list = []

    for addr in order:
        fr = funcs_rows[addr]
        name = fr["name"]
        name_auto = fr["name_auto"]
        is_lib = fr["is_library"] == "1"
        is_thunk = fr["is_thunk"] == "1"
        is_import = fr["is_import"] == "1"
        cands = files_by_addr.get(addr, [])
        source_file = ""
        signature = ""
        params = ""
        body_lines = 0
        file_sha = ""
        status = ""
        error = ""
        if len(cands) > 1:
            status = f"duplicate_source_files:{len(cands)}"
            error = "files=" + ",".join(cands)
            dup_addresses.append(f"0x{addr:08X}")
        elif len(cands) == 1:
            source_file = cands[0]
            fp = tree / source_file
            raw = fp.read_bytes()
            file_sha = LC.sha256_bytes(raw)
            body_lines = len(raw.decode("utf-8", errors="replace").splitlines())
            try:
                text = raw.decode("utf-8")
            except UnicodeDecodeError:
                text = None
            ok, info, perr = LC.parse_function_source(text, name, address=addr, name_auto=name_auto)
            if ok:
                status = "ok"
                signature = info["signature"]
                params = info["params"]
            else:
                status = "parse_error"
                error = perr
                body_lines = len(text.splitlines()) if text is not None else 0
        else:
            # no file: classify no_body, else missing
            if is_import:
                status = "no_body:import"
                error = "func_flag:is_import(name=__imp_)"
            elif is_thunk:
                status = "no_body:thunk"
                error = "func_flag:FUNC_THUNK"
            elif is_lib:
                status = "no_body:library"
                error = "func_flag:FUNC_LIB"
            else:
                hkey = (a.binary, f"0x{addr:08X}")
                bkey = (a.binary, f"0x{addr:08X}")
                if hkey in hex_allow:
                    status = "no_body:hexrays_failure"
                    error = LC.HEXRAYS_ERROR_PREFIX + hex_allow[hkey]
                    hexrays_failure_list.append(f"0x{addr:08X}")
                elif bkey in allow:
                    status = "no_body:invalid_boundary"
                    error = "boundary_evidence:" + allow[bkey]
                else:
                    status = "missing"
                    error = "no_source_file"
                    missing_list.append(f"0x{addr:08X}")
        counts[status] = counts.get(status, 0) + 1
        rows.append((
            a.binary, addr, f"0x{addr:08X}", fr["rva"], fr["segment"], fr["size"], name, name_auto,
            signature, params, source_file, body_lines, file_sha, status, error,
        ))

    # orphans: tree files not consumed as an ok source file and not part of a dup set
    func_addrs = set(order)
    consumed = {r[10] for r in rows if r[13] == "ok"}
    dup_files = set()
    for addr in func_addrs:
        cands = files_by_addr.get(addr, [])
        if len(cands) > 1:
            dup_files.update(cands)
    for addr, names in files_by_addr.items():
        if addr not in func_addrs:
            orphan_list.extend(names)
    orphan_list.extend(non_hex_stems)
    for r in rows:
        if r[10] and r[13] != "ok":
            orphan_list.append(r[10])
    orphan_list = sorted(set(orphan_list))

    # ---- write ledger --------------------------------------------------------
    out = Path(a.ledger_out)
    out.parent.mkdir(parents=True, exist_ok=True)
    with open(out, "w", encoding="utf-8", newline="\n") as fh:
        fh.write("\t".join(LC.LEDGER_COLUMNS) + "\n")
        for r in rows:
            vals = []
            for v in r:
                s = str(v).replace("\t", " ").replace("\r", " ").replace("\n", " ")
                vals.append(s)
            fh.write("\t".join(vals) + "\n")
    ledger_sha = LC.sha256_file(out)
    counts_sorted = {k: counts[k] for k in sorted(counts)}
    hex_allow_sha = LC.sha256_file(Path(a.hexrays_failure_allowlist)) if a.hexrays_failure_allowlist else None
    summary = {
        "binary": a.binary,
        "tool": "build_ledger_v2.py",
        "tool_version": TOOL_VERSION,
        "ledger_sha256": ledger_sha,
        "funcs_sha256": LC.sha256_file(funcs_path),
        "funcs_rows": len(order),
        "ledger_rows": len(rows),
        "counts_by_status": counts_sorted,
        "parse_error": counts.get("parse_error", 0),
        "missing": counts.get("missing", 0),
        "no_body_hexrays_failure": counts.get("no_body:hexrays_failure", 0),
        "duplicate_addresses": len(dup_addresses),
        "duplicate_source_files": sum(1 for r in rows if r[13].startswith("duplicate_source_files")),
        "orphan_files": len(orphan_list),
        "missing_list": sorted(missing_list),
        "hexrays_failure_list": sorted(hexrays_failure_list),
        "hexrays_failure_allowlist_sha256": hex_allow_sha,
    }
    sjson = json.dumps(summary, indent=2, sort_keys=True) + "\n"
    Path(a.summary_json).parent.mkdir(parents=True, exist_ok=True)
    Path(a.summary_json).write_text(sjson, encoding="utf-8", newline="\n")
    manifest = {
        "schema": "ac4-ledger-manifest/2",
        "binary": a.binary,
        "tool": "build_ledger_v2.py",
        "tool_version": TOOL_VERSION,
        "tools": {
            "build_ledger_v2.py": LC.sha256_file(Path(__file__)),
            "ledger_common_v2.py": LC.sha256_file(HERE / "ledger_common_v2.py"),
        },
        "inputs": {
            "tree": str(tree),
            "tree_files_consumed": len(consumed),
            "funcs": str(funcs_path),
            "funcs_sha256": summary["funcs_sha256"],
            "funcs_rows": len(order),
            "meta": str(meta_path),
            "meta_sha256": LC.sha256_file(meta_path),
            "boundary_allowlist": str(a.boundary_allowlist) if a.boundary_allowlist else None,
            "boundary_allowlist_sha256": LC.sha256_file(Path(a.boundary_allowlist)) if a.boundary_allowlist else None,
            "hexrays_failure_allowlist": str(a.hexrays_failure_allowlist) if a.hexrays_failure_allowlist else None,
            "hexrays_failure_allowlist_sha256": hex_allow_sha,
            "ledger_out": str(out),
            "ledger_sha256": ledger_sha,
        },
        "summary": dict(summary, missing_list=None),
        "counts_by_status": counts_sorted,
        "missing_list": sorted(missing_list),
        "hexrays_failure_list": sorted(hexrays_failure_list),
        "duplicate_addresses": sorted(dup_addresses),
        "duplicate_source_files": sorted(dup_files),
        "orphan_files": orphan_list,
    }
    Path(a.manifest_json).parent.mkdir(parents=True, exist_ok=True)
    Path(a.manifest_json).write_text(json.dumps(manifest, indent=2, sort_keys=True) + "\n",
                                     encoding="utf-8", newline="\n")
    print(json.dumps({"binary": a.binary, "ledger_rows": len(rows), "funcs_rows": len(order),
                      "counts_by_status": counts_sorted, "ledger_sha256": ledger_sha,
                      "orphan_files": len(orphan_list), "missing": len(missing_list),
                      "no_body_hexrays_failure": counts.get("no_body:hexrays_failure", 0)}))
    return 0


if __name__ == "__main__":
    sys.exit(main())
