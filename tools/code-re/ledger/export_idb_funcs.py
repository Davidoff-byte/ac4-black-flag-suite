#!/usr/bin/env python3
"""export_idb_funcs.py - read-only export of the canonical function list from an IDA .i64.

Run with the idalib interpreter:
    C:\\Users\\Administrator\\.ida-mcp\\venv\\Scripts\\python.exe export_idb_funcs.py \
        --idb <WORK-COPY.i64> --binary sp --out-tsv funcs.tsv --meta-json funcs.meta.json \
        [--expected-idb-sha256 HEX] [--canonical-idb PATH]

Safety:
  * only opens a *work copy* (never the canonical IDB); caller passes --canonical-idb so the
    meta records the canonical hash before/after and proves it unchanged;
  * idapro.open_database(path, False): run_auto_analysis=False (no re-analysis, no surprise writes);
  * closes with idapro.close_database(False) (save=False);
  * hashes the work copy before and after and lists sidecar files (.id0/.id1/.id2/.nam/.til)
    before/after so any IDB mutation by the session is observable.

Output TSV columns (sorted by address ascending, LF, UTF-8, no BOM):
  address  address_hex  rva  rva_hex  size  end_hex  name  name_auto  flags_hex
  is_library  is_thunk  is_import  segment  seg_start_hex  seg_end_hex
  name_auto = name looks IDA-generated (sub_/nullsub_/j_/loc_/... regex).
  is_import = name starts with __imp_ (IDA import marker).
  segment   = IDA segment name, or seg_<i>_<class> if unnamed.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import os
import re
import sys
import time
from pathlib import Path

TOOL_VERSION = "1.0.0"
TSV_COLUMNS = [
    "address", "address_hex", "rva", "rva_hex", "size", "end_hex", "name", "name_auto",
    "flags_hex", "is_library", "is_thunk", "is_import", "segment", "seg_start_hex", "seg_end_hex",
]
AUTO_NAME_RE = re.compile(
    r"^(?:sub|nullsub|j_sub|j_nullsub|def|loc|byte|word|dword|qword|off|unk|flt|dbl|stru|asc"
    r"|stru_|off_|unk_|byte_|word_|dword_|qword_|loc_|flt_|dbl_|asc_|nullsub_|def_|j_sub_|j_nullsub_)"
    r"[0-9A-Fa-f_]*$"
)
SIDECAR_SUFFIXES = (".id0", ".id1", ".id2", ".nam", ".til", ".til.bak", ".i64.lock")


def sha256_file(path: Path, chunk: int = 1 << 20) -> str:
    h = hashlib.sha256()
    with open(path, "rb") as f:
        while True:
            b = f.read(chunk)
            if not b:
                break
            h.update(b)
    return h.hexdigest()


def file_state(path: Path) -> dict:
    if not path.exists():
        return {"exists": False}
    st = path.stat()
    return {"exists": True, "bytes": st.st_size, "mtime_ns": st.st_mtime_ns}


def sidecars(idb: Path) -> list:
    out = []
    parent = idb.parent
    if not parent.is_dir():
        return out
    stem = idb.name
    for p in sorted(parent.iterdir()):
        if p.name == idb.name:
            continue
        for suf in SIDECAR_SUFFIXES:
            if p.name == stem + suf:
                out.append({"name": p.name, "bytes": p.stat().st_size, "mtime_ns": p.stat().st_mtime_ns})
                break
    return out


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description="Export canonical function list from a work-copy IDB (read-only).")
    ap.add_argument("--idb", required=True, help="work-copy .i64 (never the canonical IDB)")
    ap.add_argument("--binary", required=True, choices=["sp", "mp"])
    ap.add_argument("--out-tsv", required=True)
    ap.add_argument("--meta-json", required=True)
    ap.add_argument("--expected-idb-sha256", default=None)
    ap.add_argument("--canonical-idb", default=None)
    a = ap.parse_args(argv)

    idb = Path(a.idb).resolve()
    canonical = Path(a.canonical_idb).resolve() if a.canonical_idb else None
    if canonical is not None and canonical == idb:
        sys.exit("REFUSED: --idb resolves to the canonical IDB path; use a work copy")
    if not idb.is_file():
        sys.exit(f"REFUSED: no such IDB: {idb}")
    if canonical is not None and not canonical.is_file():
        sys.exit(f"REFUSED: canonical IDB not found: {canonical}")

    t0 = time.time()
    idb_before = {"sha256": sha256_file(idb), "bytes": idb.stat().st_size, "mtime_ns": idb.stat().st_mtime_ns}
    if a.expected_idb_sha256 and idb_before["sha256"] != a.expected_idb_sha256.lower():
        sys.exit(f"REFUSED: work-copy IDB sha256 {idb_before['sha256']} != expected {a.expected_idb_sha256}")
    canonical_before = sha256_file(canonical) if canonical else None
    sidecars_before = sidecars(idb)

    import idapro
    rc = idapro.open_database(str(idb), False)
    if rc != 0:
        sys.exit(f"FAILED: idapro.open_database returned {rc} for {idb}")

    try:
        import idautils, ida_funcs, ida_nalt, ida_ida, ida_segment, ida_hexrays, idaapi

        base = int(ida_nalt.get_imagebase())
        segs = []
        for i in range(ida_segment.get_segm_qty()):
            s = ida_segment.getnseg(i)
            nm = ida_segment.get_segm_name(s) or ""
            cls = ida_segment.get_segm_class(s) or ""
            eff = nm or f"seg_{i}_{cls}" if cls else (nm or f"seg_{i}")
            segs.append({
                "index": i, "name": nm, "effective_name": eff, "class": cls,
                "start": int(s.start_ea), "end": int(s.end_ea),
                "start_hex": f"0x{int(s.start_ea):08X}", "end_hex": f"0x{int(s.end_ea):08X}",
                "perm": int(s.perm), "type": int(s.type),
            })
        seg_by_index = {s["index"]: s for s in segs}
        seg_by_start = {s["start"]: s for s in segs}

        def seg_of(ea: int):
            try:
                s = ida_segment.getseg(ea)
            except Exception:
                s = None
            if s is not None:
                hit = seg_by_start.get(int(s.start_ea))
                if hit is not None:
                    return hit
            return {"index": -1, "effective_name": "seg_none", "start": 0, "end": 0}

        def hx(try_fn):
            try:
                v = try_fn()
            except Exception:
                return None
            if isinstance(v, (bytes, bytearray)):
                return v.hex()
            if isinstance(v, int):
                return f"{v:x}"
            return None

        input_sha256 = hx(getattr(ida_nalt, "retrieve_input_file_sha256", lambda: None))
        input_md5 = hx(getattr(ida_nalt, "retrieve_input_file_md5", lambda: None))
        input_crc32 = hx(getattr(ida_nalt, "retrieve_input_file_crc32", lambda: None))
        try:
            input_path = idaapi.get_input_file_path()
        except Exception:
            input_path = None

        try:
            ida_ida.inf_get_version()
            ida_version = str(ida_ida.inf_get_version())
        except Exception:
            ida_version = None
        try:
            idaapi.init_hexrays_plugin()
            import ida_hexrays as _hx
            hexrays_version = str(_hx.get_hexrays_version())
        except Exception:
            hexrays_version = None

        rows = []
        seen = set()
        dup_addrs = []
        c = {"total": 0, "named": 0, "library": 0, "unnamed": 0, "lib_sub": 0, "lib_nonsub": 0,
             "nonlib_sub": 0, "nonlib_nonsub": 0, "is_thunk": 0, "is_import": 0, "nullsub_named": 0}
        for ea in idautils.Functions():
            ea = int(ea)
            if ea in seen:
                dup_addrs.append(ea)
                continue
            seen.add(ea)
            f = ida_funcs.get_func(ea)
            if f is None:
                continue
            start = int(f.start_ea)
            end = int(f.end_ea)
            nm = ida_funcs.get_func_name(ea) or ""
            flags = int(f.flags)
            is_lib = bool(flags & ida_funcs.FUNC_LIB)
            is_thunk = bool(flags & ida_funcs.FUNC_THUNK)
            is_import = nm.startswith("__imp_")
            is_sub = nm.startswith("sub_")
            name_auto = bool(AUTO_NAME_RE.match(nm) or nm.startswith(("sub_", "nullsub_", "j_", "def_", "loc_")))
            seg = seg_of(ea)
            c["total"] += 1
            c["library"] += int(is_lib)
            c["unnamed"] += int(is_sub)
            if is_lib and is_sub: c["lib_sub"] += 1
            elif is_lib: c["lib_nonsub"] += 1
            elif is_sub: c["nonlib_sub"] += 1
            else: c["nonlib_nonsub"] += 1
            c["is_thunk"] += int(is_thunk)
            c["is_import"] += int(is_import)
            c["nullsub_named"] += int(nm.startswith("nullsub_"))
            rva = ea - base
            rows.append((
                ea, f"0x{ea:08X}", rva, f"0x{rva:X}", max(0, end - start), f"0x{end:08X}",
                nm, int(name_auto), f"0x{flags:X}", int(is_lib), int(is_thunk), int(is_import),
                seg["effective_name"], f"0x{seg['start']:08X}", f"0x{seg['end']:08X}",
            ))
        rows.sort(key=lambda r: r[0])
        c["named"] = c["nonlib_nonsub"]
        c["unnamed_sub_total"] = c["unnamed"]

        # strings
        strings = {"idautils_Strings": None, "strlist_qty": None}
        try:
            strings["idautils_Strings"] = len(list(idautils.Strings()))
        except Exception:
            pass
        try:
            import ida_strlist
            strings["strlist_qty"] = int(ida_strlist.get_strlist_qty())
        except Exception:
            pass

        out_tsv = Path(a.out_tsv)
        out_tsv.parent.mkdir(parents=True, exist_ok=True)
        with open(out_tsv, "w", encoding="utf-8", newline="\n") as fh:
            fh.write("\t".join(TSV_COLUMNS) + "\n")
            for r in rows:
                vals = []
                for v in r:
                    s = str(v).replace("\t", " ").replace("\r", " ").replace("\n", " ")
                    vals.append(s)
                fh.write("\t".join(vals) + "\n")
        tsv_sha = sha256_file(out_tsv)
        tsv_bytes = out_tsv.stat().st_size
    finally:
        try:
            idapro.close_database(False)
        except Exception:
            pass

    idb_after = {"sha256": sha256_file(idb), "bytes": idb.stat().st_size, "mtime_ns": idb.stat().st_mtime_ns}
    canonical_after = sha256_file(canonical) if canonical else None
    meta = {
        "tool": "export_idb_funcs.py",
        "tool_version": TOOL_VERSION,
        "tool_sha256": sha256_file(Path(__file__)),
        "binary": a.binary,
        "idb_path": str(idb),
        "idb_before": idb_before,
        "idb_after": idb_after,
        "idb_unchanged": idb_before["sha256"] == idb_after["sha256"] and idb_before["bytes"] == idb_after["bytes"],
        "idb_mtime_changed": idb_before["mtime_ns"] != idb_after["mtime_ns"],
        "sidecars_before": sidecars_before,
        "sidecars_after": sidecars(idb),
        "canonical_idb_path": str(canonical) if canonical else None,
        "canonical_idb_sha256_before": canonical_before,
        "canonical_idb_sha256_after": canonical_after,
        "canonical_idb_unchanged": (canonical_before == canonical_after) if canonical else None,
        "ida_version": ida_version,
        "hexrays_version": hexrays_version,
        "image_base": base,
        "image_base_hex": f"0x{base:08X}",
        "input_file_path": input_path,
        "input_file_sha256": input_sha256,
        "input_file_md5": input_md5,
        "input_file_crc32": input_crc32,
        "segments": segs,
        "counts": c,
        "strings": strings,
        "function_tsv": {"path": str(out_tsv), "sha256": tsv_sha, "bytes": tsv_bytes, "rows": len(rows),
                         "columns": TSV_COLUMNS},
        "duplicate_addresses_in_iteration": [f"0x{x:08X}" for x in dup_addrs],
        "elapsed_sec": round(time.time() - t0, 3),
    }
    mp = Path(a.meta_json)
    mp.parent.mkdir(parents=True, exist_ok=True)
    mp.write_text(json.dumps(meta, indent=2, sort_keys=True) + "\n", encoding="utf-8")
    print(json.dumps({"binary": a.binary, "rows": len(rows), "tsv_sha256": tsv_sha,
                      "counts": c, "strings": strings,
                      "input_file_sha256": input_sha256,
                      "idb_unchanged": meta["idb_unchanged"],
                      "canonical_idb_unchanged": meta["canonical_idb_unchanged"],
                      "hexrays_version": hexrays_version, "elapsed_sec": meta["elapsed_sec"]}))
    return 0


if __name__ == "__main__":
    sys.exit(main())
