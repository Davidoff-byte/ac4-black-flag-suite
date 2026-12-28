#!/usr/bin/env python3
"""export_idb_index.py - read-only IDB export of strings, function xrefs, function-string refs,
and class-info/vtable data refs.

Run with the idalib interpreter (venv python) on a WORK COPY (.i64), never the canonical IDB.
Opens with idapro.open_database(path, False) and closes with idapro.close_database(False).
Verifies work-copy + canonical sha256 before/after and no new sidecar files.
"""
from __future__ import annotations

import argparse, csv, hashlib, json, os, sys, time
from collections import Counter, defaultdict
from pathlib import Path

SIDECARS = (".id0", ".id1", ".id2", ".nam", ".til", ".til.bak", ".i64.lock")


def sha256_file(p: Path, chunk: int = 1 << 20) -> str:
    h = hashlib.sha256()
    with open(p, "rb") as f:
        for b in iter(lambda: f.read(chunk), b""):
            h.update(b)
    return h.hexdigest()


def esc_text(s: str) -> str:
    out = []
    for ch in s:
        o = ord(ch)
        if ch == "\\":
            out.append("\\\\")
        elif ch == "\t":
            out.append("\\t")
        elif ch == "\n":
            out.append("\\n")
        elif ch == "\r":
            out.append("\\r")
        elif o < 0x20 or o == 0x7F or o > 0x7E:
            out.append("\\x%02X" % o if o < 0x100 else "\\u%04X" % o)
        else:
            out.append(ch)
    return "".join(out)


def clean(s) -> str:
    return str(s).replace("\t", " ").replace("\r", " ").replace("\n", " ")


def write_tsv(path: Path, cols, rows) -> dict:
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write("\t".join(cols) + "\n")
        n = 0
        for r in rows:
            f.write("\t".join(clean(r.get(c, "")) for c in cols) + "\n")
            n += 1
    return {"file": path.name, "rows": n, "bytes": path.stat().st_size, "sha256": sha256_file(path)}


def sidecar_list(idb: Path):
    out = []
    stem = idb.name[:-4] if idb.name.endswith(".i64") else idb.name
    for p in sorted(idb.parent.iterdir()):
        if p.is_file() and p.name.startswith(stem) and p.name != idb.name and any(p.name == stem + s for s in SIDECARS):
            out.append({"name": p.name, "bytes": p.stat().st_size, "mtime_ns": p.stat().st_mtime_ns})
    return out


def main(argv=None):
    ap = argparse.ArgumentParser()
    ap.add_argument("--binary", required=True, choices=["sp", "mp"])
    ap.add_argument("--idb", required=True)
    ap.add_argument("--funcs", required=True)
    ap.add_argument("--class-index", required=True)
    ap.add_argument("--out-dir", required=True)
    ap.add_argument("--expected-idb-sha256", required=True)
    ap.add_argument("--canonical-idb", required=True)
    a = ap.parse_args(argv)
    t0 = time.time()
    idb = Path(a.idb).resolve()
    canonical = Path(a.canonical_idb).resolve()
    out_dir = Path(a.out_dir).resolve()
    out_dir.mkdir(parents=True, exist_ok=True)
    if idb == canonical:
        sys.exit("REFUSED: --idb is the canonical IDB")
    work_before_sha = sha256_file(idb)
    canon_before_sha = sha256_file(canonical)
    if work_before_sha != a.expected_idb_sha256.lower():
        sys.exit(f"REFUSED: work IDB sha {work_before_sha} != expected")
    work_side_before = sidecar_list(idb)
    canon_side_before = sidecar_list(canonical)

    # frozen funcs list
    with open(a.funcs, encoding="utf-8", newline="") as f:
        frows = list(csv.DictReader(f, delimiter="\t"))
    faddr = [int(r["address"]) for r in frows]
    fset = set(faddr)
    fname = {int(r["address"]): r["name"] for r in frows}
    fsha = sha256_file(Path(a.funcs))

    # class index targets
    with open(a.class_index, encoding="utf-8", newline="") as f:
        crows = [r for r in csv.DictReader(f, delimiter="\t") if r["binary"] == a.binary]
    targets = {}
    for r in crows:
        for col, kind in (("class_info_va", "class_info"), ("vtable_va", "vtable")):
            v = r.get(col, "").strip()
            if not v:
                continue
            va = int(v, 16)
            if va not in targets:
                targets[va] = {"kind": kind, "class_id": r["class_id"], "class_name": r["name"],
                               "class_info_va": r["class_info_va"], "vtable_va": r["vtable_va"]}

    import idapro
    rc = idapro.open_database(str(idb), False)
    if rc != 0:
        sys.exit(f"FAILED: open_database rc={rc}")
    try:
        import idautils, ida_funcs, ida_xref, ida_nalt

        base = int(ida_nalt.get_imagebase())
        ida_funcs_list = [int(x) for x in idautils.Functions()]
        ida_fset = set(ida_funcs_list)
        match = {
            "ida_funcs": len(ida_funcs_list), "frozen_funcs": len(faddr),
            "missing_in_ida": len(fset - ida_fset), "extra_in_ida": len(ida_fset - fset),
        }
        # name sample check (first 500 + all named)
        name_mismatch = 0
        for ea in ida_funcs_list[:2000]:
            if (ida_funcs.get_func_name(ea) or "") != fname.get(ea, ""):
                name_mismatch += 1
        match["name_mismatch_first2000"] = name_mismatch
        if match["missing_in_ida"] or match["extra_in_ida"]:
            sys.exit(f"FAILED: IDA function set mismatch: {match}")

        TYPE_NAMES = {16: "call_far", 17: "call_near", 18: "jump_far", 19: "jump_near"}

        def kind_of(t):
            if t in (16, 17):
                return "call"
            if t in (18, 19):
                return "jump"
            return "data"

        # ---- strings
        t = time.time()
        strs = []
        for s in idautils.Strings():
            try:
                txt = str(s)
            except Exception:
                txt = ""
            strs.append((int(s.ea), int(s.length), int(s.strtype), txt))
        strs.sort(key=lambda x: x[0])
        str_rows = [{"binary": a.binary, "string_va": ea, "string_va_hex": f"0x{ea:08X}",
                     "length": ln, "type": st, "text": esc_text(txt)} for ea, ln, st, txt in strs]
        strings_info = write_tsv(out_dir / f"strings-{a.binary}.tsv", ["binary", "string_va", "string_va_hex", "length", "type", "text"], str_rows)
        strings_time = round(time.time() - t, 2)
        print(f"strings {len(strs)} in {strings_time}s", flush=True)

        # ---- function xrefs (aggregated per caller,callee,kind)
        t = time.time()
        agg = {}
        raw = 0
        external = 0
        xref_type_counts = Counter()
        for tgt in faddr:
            for x in idautils.XrefsTo(tgt, 0):
                raw += 1
                xref_type_counts[int(x.type)] += 1
                f = ida_funcs.get_func(x.frm)
                if f is None:
                    external += 1
                    continue
                caller = int(f.start_ea)
                k = kind_of(int(x.type))
                key = (caller, tgt, k)
                if key in agg:
                    agg[key]["n"] += 1
                    if x.frm < agg[key]["first"]:
                        agg[key]["first"] = int(x.frm)
                    agg[key]["types"].add(int(x.type))
                else:
                    agg[key] = {"n": 1, "first": int(x.frm), "types": {int(x.type)}}
        xr_rows = []
        for (caller, tgt, k), v in sorted(agg.items()):
            xr_rows.append({
                "binary": a.binary, "caller_addr": caller, "caller_addr_hex": f"0x{caller:08X}",
                "caller_name": fname.get(caller, ida_funcs.get_func_name(caller) or ""),
                "callee_addr": tgt, "callee_addr_hex": f"0x{tgt:08X}",
                "callee_name": fname.get(tgt, ida_funcs.get_func_name(tgt) or ""),
                "xref_kind": k, "ref_count": v["n"], "first_from_ea_hex": f"0x{v['first']:08X}",
                "xref_types": ",".join(str(x) for x in sorted(v["types"])),
            })
        xrefs_info = write_tsv(out_dir / f"function_xrefs-{a.binary}.tsv",
                               ["binary", "caller_addr", "caller_addr_hex", "caller_name", "callee_addr",
                                "callee_addr_hex", "callee_name", "xref_kind", "ref_count",
                                "first_from_ea_hex", "xref_types"], xr_rows)
        xrefs_time = round(time.time() - t, 2)
        print(f"xrefs raw={raw} rows={len(xr_rows)} external={external} in {xrefs_time}s", flush=True)

        # ---- function strings
        t = time.time()
        fstr = {}
        raw_fs = 0
        fs_external = 0
        str_text = {ea: txt for ea, ln, st, txt in strs}
        str_va_set = set(str_text)
        for ea, ln, st, txt in strs:
            for x in idautils.XrefsTo(ea, 0):
                raw_fs += 1
                f = ida_funcs.get_func(x.frm)
                if f is None:
                    fs_external += 1
                    continue
                fa = int(f.start_ea)
                key = (fa, ea)
                if key in fstr:
                    fstr[key]["n"] += 1
                    if x.frm < fstr[key]["first"]:
                        fstr[key]["first"] = int(x.frm)
                else:
                    fstr[key] = {"n": 1, "first": int(x.frm), "type": int(x.type)}
        fs_rows = []
        for (fa, ea), v in sorted(fstr.items()):
            fs_rows.append({
                "binary": a.binary, "function_addr": fa, "function_addr_hex": f"0x{fa:08X}",
                "function_name": fname.get(fa, ""), "string_va": ea, "string_va_hex": f"0x{ea:08X}",
                "ref_count": v["n"], "first_from_ea_hex": f"0x{v['first']:08X}",
                "xref_type": v["type"], "string_text": esc_text(str_text[ea]),
            })
        fstr_info = write_tsv(out_dir / f"function_strings-{a.binary}.tsv",
                              ["binary", "function_addr", "function_addr_hex", "function_name",
                               "string_va", "string_va_hex", "ref_count", "first_from_ea_hex",
                               "xref_type", "string_text"], fs_rows)
        fstr_time = round(time.time() - t, 2)
        print(f"fstrings raw={raw_fs} rows={len(fs_rows)} external={fs_external} in {fstr_time}s", flush=True)

        # ---- data refs to class_info / vtable targets
        t = time.time()
        dref = {}
        raw_d = 0
        d_external = 0
        for tgt in sorted(targets):
            meta = targets[tgt]
            for x in idautils.XrefsTo(tgt, 0):
                raw_d += 1
                f = ida_funcs.get_func(x.frm)
                if f is None:
                    d_external += 1
                    continue
                fa = int(f.start_ea)
                key = (fa, tgt)
                if key in dref:
                    dref[key]["n"] += 1
                    if x.frm < dref[key]["first"]:
                        dref[key]["first"] = int(x.frm)
                    dref[key]["types"].add(int(x.type))
                else:
                    dref[key] = {"n": 1, "first": int(x.frm), "types": {int(x.type)}}
        dr_rows = []
        for (fa, tgt), v in sorted(dref.items()):
            m = targets[tgt]
            dr_rows.append({
                "binary": a.binary, "function_addr": fa, "function_addr_hex": f"0x{fa:08X}",
                "function_name": fname.get(fa, ""), "target_va": tgt, "target_va_hex": f"0x{tgt:08X}",
                "target_kind": m["kind"], "class_id": m["class_id"], "class_name": m["class_name"],
                "class_info_va": m["class_info_va"], "vtable_va": m["vtable_va"],
                "ref_count": v["n"], "first_from_ea_hex": f"0x{v['first']:08X}",
                "xref_types": ",".join(str(x) for x in sorted(v["types"])),
            })
        dref_info = write_tsv(out_dir / f"function_data_refs-{a.binary}.tsv",
                              ["binary", "function_addr", "function_addr_hex", "function_name", "target_va",
                               "target_va_hex", "target_kind", "class_id", "class_name", "class_info_va",
                               "vtable_va", "ref_count", "first_from_ea_hex", "xref_types"], dr_rows)
        dref_time = round(time.time() - t, 2)
        print(f"datarefs targets={len(targets)} raw={raw_d} rows={len(dr_rows)} in {dref_time}s", flush=True)

    finally:
        try:
            idapro.close_database(False)
        except Exception as e:
            print("close warning:", e, file=sys.stderr)

    work_after_sha = sha256_file(idb)
    canon_after_sha = sha256_file(canonical)
    work_side_after = sidecar_list(idb)
    canon_side_after = sidecar_list(canonical)
    new_work_side = [x for x in work_side_after if x["name"] not in {y["name"] for y in work_side_before}]
    new_canon_side = [x for x in canon_side_after if x["name"] not in {y["name"] for y in canon_side_before}]
    meta = {
        "schema": "ac4-wp3-idb-export-meta/1",
        "tool": "export_idb_index.py", "tool_sha256": sha256_file(Path(__file__)),
        "binary": a.binary, "timestamp_utc": time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime()),
        "method": "idalib read-only work-copy session: idautils.Functions(), idautils.Strings(), idautils.XrefsTo(ea,0) on function entry EAs / string VAs / class_info+vtable VAs; caller/function resolved via ida_funcs.get_func(frm).start_ea; aggregated per (caller,callee,kind) / (function,string) / (function,target).",
        "idb": {
            "work_path": str(idb), "work_sha256_before": work_before_sha, "work_sha256_after": work_after_sha,
            "work_unchanged": work_before_sha == work_after_sha,
            "canonical_path": str(canonical), "canonical_sha256_before": canon_before_sha,
            "canonical_sha256_after": canon_after_sha, "canonical_unchanged": canon_before_sha == canon_after_sha,
            "work_sidecars_before": work_side_before, "work_sidecars_after": work_side_after,
            "new_work_sidecars": new_work_side, "canonical_sidecars_before": canon_side_before,
            "canonical_sidecars_after": canon_side_after, "new_canonical_sidecars": new_canon_side,
        },
        "image_base": base,
        "funcs": {"path": a.funcs, "sha256": fsha, "match": match},
        "counts": {
            "strings": len(strs),
            "string_xrefs_raw": raw_fs, "string_xrefs_external": fs_external,
            "function_strings_rows": fstr_info["rows"],
            "func_xrefs_raw": raw, "func_xrefs_external": external,
            "function_xrefs_rows": xrefs_info["rows"],
            "xref_type_counts": {str(k): v for k, v in sorted(xref_type_counts.items())},
            "data_targets": len(targets), "data_refs_raw": raw_d, "data_refs_external": d_external,
            "function_data_refs_rows": dref_info["rows"],
        },
        "outputs": {"strings": strings_info, "function_xrefs": xrefs_info,
                    "function_strings": fstr_info, "function_data_refs": dref_info},
        "timings_sec": {"strings": strings_time, "xrefs": xrefs_time, "function_strings": fstr_time,
                        "data_refs": dref_time, "total": round(time.time() - t0, 1)},
    }
    mp = out_dir / f"export-meta-{a.binary}.json"
    mp.write_text(json.dumps(meta, indent=2, sort_keys=True) + "\n", encoding="utf-8")
    print(json.dumps({"binary": a.binary, "counts": meta["counts"], "work_unchanged": meta["idb"]["work_unchanged"],
                      "canonical_unchanged": meta["idb"]["canonical_unchanged"],
                      "new_work_sidecars": new_work_side, "new_canonical_sidecars": new_canon_side,
                      "total_sec": meta["timings_sec"]["total"]}, indent=1))
    if not meta["idb"]["work_unchanged"] or not meta["idb"]["canonical_unchanged"] or new_work_side or new_canon_side:
        sys.exit("FAILED: IDB state changed or new sidecars appeared")
    return 0


if __name__ == "__main__":
    sys.exit(main())

