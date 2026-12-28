#!/usr/bin/env python3
"""decompile_batch_v2.py - resumable chunked Hex-Rays batch decompiler v2 (CD-005).

NEW v2 file; the frozen v1 tools/decompile/decompile_batch.py is untouched. v2 adds
callee/thunk/library pre-warm and parser v2:

    C:\\Users\\Administrator\\.ida-mcp\\venv\\Scripts\\python.exe decompile_batch_v2.py \
        --idb D:\\AC4-RE\\decomp\\work\\mp\\AC4BFMP.exe.i64 --binary mp \
        --funcs funcs-mp.tsv --out-tree D:\\AC4-RE\\decomp\\mp \
        --rows-dir D:\\AC4-RE\\decomp\\work\\mp\\v2\\rows \
        --chunk-size 500 --addresses-file addrs.txt --expected-idb-sha256 <sha> \
        [--prewarm direct|none] [--prewarm-depth 1] [--prewarm-max-callees 64] \
        [--skip-library --skip-thunk --skip-import] [--inproc-retries 1] \
        [--canonical-idb PATH] [--allow-overwrite-existing]

Pre-warm design (fixes Hex-Rays lazy callee-analysis failures; WP-2 triage):
  * Before decompiling each target function in the same IDA session, scan the target's
    instructions for direct `call` targets (`o_near` operand) that resolve to the start
    of an IDA function (this includes universe callees, FUNC_THUNK thunks such as
    __libm_sse2_* that the batch skips via --skip-thunk, and FUNC_LIB / skipped library
    functions). Targets are sorted by address and capped at --prewarm-max-callees.
  * Each callee not already warmed OK in this session is decompiled first with
    ida_hexrays.decompile(callee, hf) purely to warm Hex-Rays' per-session call-analysis
    cache; its output is discarded (we never write files for skipped/non-target
    functions). Failures are recorded and ignored; the target is still attempted.
  * --prewarm-depth N (default 1) recursively warms the direct callees of each callee
    first (up to depth N; cycle-safe via visit set).
  * Session warming state is tracked in `warmed_ok` so repeated callees across targets
    are decompiled once per session. Row column `prewarm` records `addr:ok|cached|fail:...`
    outcomes and `prewarm_ms` records pre-warm wall time. Target `elapsed_ms` excludes
    pre-warm.
  * Parser v2 (tools/ledger/v2/ledger_common_v2.py) is used for the row-level parse
    check so valid C function-pointer-return declarators / decorated WinMain headers
    are recorded `ok`.

Safety / resumability / retry design is otherwise identical to v1:
  * Function universe = frozen function list rows, minus skip flags; chunk k =
    universe[k*chunk_size:(k+1)*chunk_size].
  * Output tree: <out-tree>/<ADDR:08X>.c (UTF-8, LF, single trailing NL). By default an
    existing destination file is NOT overwritten (row error `dest_exists_refused`); pass
    --allow-overwrite-existing to permit it.
  * Rows: <rows-dir>/chunk_<k:05d>.tsv written incrementally + flushed per function;
    resume skips addresses already present; complete chunk manifests are skipped unless
    --force / different addresses.
  * IDB safety: opens idapro.open_database(idb, False), hashes work copy + canonical
    IDB before/after, closes save=False; refuses --idb == --canonical-idb.

Row columns (TSV, LF, UTF-8):
  chunk,address,address_hex,rva,section,size,name,status,error,file,file_sha256,bytes,
  lines,signature,params,elapsed_ms,attempts,prewarm,prewarm_ms
"""
from __future__ import annotations

import argparse
import ctypes
import ctypes.wintypes as wt
import hashlib
import json
import sys
import time
from pathlib import Path

HERE = Path(__file__).resolve().parent
PROJECT_ROOT = HERE.parents[1]
sys.path.insert(0, str(PROJECT_ROOT / "tools" / "ledger" / "v2"))
import ledger_common_v2 as LC  # noqa: E402

TOOL_VERSION = "2.0.0"
ROW_COLUMNS = [
    "chunk", "address", "address_hex", "rva", "section", "size", "name", "status", "error",
    "file", "file_sha256", "bytes", "lines", "signature", "params", "elapsed_ms", "attempts",
    "prewarm", "prewarm_ms",
]
SIDECAR_SUFFIXES = (".id0", ".id1", ".id2", ".nam", ".til")


def sha256_file(path: Path, chunk: int = 1 << 20) -> str:
    h = hashlib.sha256()
    with open(path, "rb") as f:
        while True:
            b = f.read(chunk)
            if not b:
                break
            h.update(b)
    return h.hexdigest()


def sidecars(idb: Path):
    out = []
    parent = idb.parent
    if parent.is_dir():
        for suf in SIDECAR_SUFFIXES:
            p = parent / (idb.name + suf)
            if p.exists():
                out.append({"name": p.name, "bytes": p.stat().st_size, "mtime_ns": p.stat().st_mtime_ns})
    return out


class PMC(ctypes.Structure):
    _fields_ = [
        ("cb", wt.DWORD), ("PageFaultCount", wt.DWORD),
        ("PeakWorkingSetSize", ctypes.c_size_t), ("WorkingSetSize", ctypes.c_size_t),
        ("QuotaPeakPagedPoolUsage", ctypes.c_size_t), ("QuotaPagedPoolUsage", ctypes.c_size_t),
        ("QuotaPeakNonPagedPoolUsage", ctypes.c_size_t), ("QuotaNonPagedPoolUsage", ctypes.c_size_t),
        ("PagefileUsage", ctypes.c_size_t), ("PeakPagefileUsage", ctypes.c_size_t),
    ]


def peak_working_set_bytes():
    try:
        cb = ctypes.sizeof(PMC)
        pmc = PMC()
        pmc.cb = cb
        k32 = ctypes.windll.kernel32
        k32.GetCurrentProcess.restype = wt.HANDLE
        h = k32.GetCurrentProcess()
        fn = getattr(k32, "K32GetProcessMemoryInfo", None)
        if fn is None:
            fn = ctypes.windll.psapi.GetProcessMemoryInfo
        fn.argtypes = [wt.HANDLE, ctypes.POINTER(PMC), wt.DWORD]
        fn.restype = wt.BOOL
        if fn(h, ctypes.byref(pmc), cb):
            return int(pmc.PeakWorkingSetSize)
    except Exception:
        pass
    return None


def load_rows(path: Path):
    rows = {}
    if not path.is_file():
        return rows
    with open(path, "r", encoding="utf-8", newline="") as fh:
        hdr = fh.readline().rstrip("\r\n").split("\t")
        if hdr != ROW_COLUMNS:
            return rows
        for line in fh:
            line = line.rstrip("\r\n")
            if not line:
                continue
            parts = line.split("\t")
            if len(parts) != len(ROW_COLUMNS):
                continue
            r = dict(zip(ROW_COLUMNS, parts))
            try:
                rows[int(r["address"])] = r
            except Exception:
                continue
    return rows


def row_to_line(r):
    vals = []
    for c in ROW_COLUMNS:
        s = str(r.get(c, "")).replace("\t", " ").replace("\r", " ").replace("\n", " ")
        vals.append(s)
    return "\t".join(vals)


def select_universe(funcs_path, skip_library, skip_thunk, skip_import, addresses_file):
    funcs_rows, order, _h, errs = LC.parse_funcs_tsv(funcs_path)
    if errs:
        raise SystemExit(f"funcs list errors: {errs[:5]}")
    if addresses_file:
        wanted = []
        for line in Path(addresses_file).read_text(encoding="utf-8").splitlines():
            s = line.strip()
            if not s or s.startswith("#"):
                continue
            wanted.append(int(s, 16) if s.lower().startswith("0x") else int(s))
        sel = []
        for ad in dict.fromkeys(wanted):
            if ad not in funcs_rows:
                raise SystemExit(f"address {ad:#x} not in frozen function list")
            sel.append(ad)
        return sel, funcs_rows
    sel = []
    for ad in order:
        fr = funcs_rows[ad]
        if skip_library and fr["is_library"] == "1":
            continue
        if skip_thunk and fr["is_thunk"] == "1":
            continue
        if skip_import and fr["is_import"] == "1":
            continue
        sel.append(ad)
    return sel, funcs_rows


class Prewarmer:
    """Per-session Hex-Rays call-analysis warmer for direct callees/thunks/library funcs."""

    def __init__(self, depth: int, max_callees: int):
        self.depth = max(1, int(depth))
        self.max_callees = max(1, int(max_callees))
        self.warmed_ok = set()
        self.warmed_fail = {}
        self.stats = {"targets": 0, "callee_attempts_ok": 0, "callee_attempts_fail": 0,
                      "cache_hits": 0, "scan_errors": 0}
        import ida_hexrays, ida_funcs, idautils, ida_ua, ida_lines  # noqa: F401
        self._hr = ida_hexrays
        self._funcs = ida_funcs
        self._items = idautils.FuncItems
        self._ua = ida_ua
        self._lines = ida_lines

    def direct_callees(self, ea: int):
        f = self._funcs.get_func(ea)
        if f is None:
            return []
        targets = []
        seen = set()
        o_near = getattr(self._ua, "o_near", 7)
        try:
            for item in self._items(f.start_ea):
                insn = self._ua.insn_t()
                if not self._ua.decode_insn(insn, item):
                    continue
                mnem = ""
                try:
                    mnem = self._ua.print_insn_mnem(item)
                except Exception:
                    try:
                        t = self._lines.tag_remove(
                            self._lines.generate_disasm_line(item, 0) or "").strip()
                        mnem = t.split()[0] if t else ""
                    except Exception:
                        mnem = ""
                if mnem != "call":
                    continue
                try:
                    op = insn.ops[0]
                except Exception:
                    continue
                if op.type != o_near:
                    continue
                tgt = int(op.addr)
                if tgt == ea or tgt in seen:
                    continue
                cf = self._funcs.get_func(tgt)
                if cf is None or tgt != cf.start_ea:
                    continue
                seen.add(tgt)
                targets.append(tgt)
        except Exception:
            self.stats["scan_errors"] += 1
            return []
        targets.sort()
        return targets[:self.max_callees]

    def _decompile_for_warm(self, ea: int):
        try:
            hf = self._hr.hexrays_failure_t()
            cf = self._hr.decompile(ea, hf)
            if cf is not None:
                return True, ""
            desc = str(hf.desc()).replace(" ", "_").replace(";", ",").replace("\t", " ")[:60]
            return False, desc or "none"
        except Exception as ex:
            msg = f"{type(ex).__name__}:{ex}".replace(" ", "_").replace(";", ",").replace("\t", " ")[:60]
            return False, msg

    def _warm_recursive(self, ea: int, remaining: int, visited: set, log: list):
        if ea in visited:
            return
        visited.add(ea)
        if remaining > 1:
            for c in self.direct_callees(ea):
                self._warm_recursive(c, remaining - 1, visited, log)
        if ea in self.warmed_ok:
            log.append(f"0x{ea:08X}:cached")
            self.stats["cache_hits"] += 1
            return
        if ea in self.warmed_fail:
            log.append(f"0x{ea:08X}:fail:{self.warmed_fail[ea]}")
            return
        ok, err = self._decompile_for_warm(ea)
        if ok:
            self.warmed_ok.add(ea)
            self.stats["callee_attempts_ok"] += 1
            log.append(f"0x{ea:08X}:ok")
        else:
            self.warmed_fail[ea] = err
            self.stats["callee_attempts_fail"] += 1
            log.append(f"0x{ea:08X}:fail:{err}")

    def prewarm_target(self, ea: int):
        t0 = time.time()
        self.stats["targets"] += 1
        log = []
        visited = set()
        for c in self.direct_callees(ea):
            self._warm_recursive(c, self.depth, visited, log)
        s = ";".join(log) if log else "none"
        ms = int(round((time.time() - t0) * 1000))
        return s, ms


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description="Resumable chunked Hex-Rays batch decompiler v2 (work-copy IDB).")
    ap.add_argument("--idb", required=True)
    ap.add_argument("--binary", required=True, choices=["sp", "mp"])
    ap.add_argument("--funcs", required=True)
    ap.add_argument("--out-tree", required=True)
    ap.add_argument("--rows-dir", required=True)
    ap.add_argument("--chunk-size", type=int, default=500)
    ap.add_argument("--chunk", type=int, default=None)
    ap.add_argument("--chunk-label", type=int, default=None)
    ap.add_argument("--chunk-start", type=int, default=None)
    ap.add_argument("--chunk-end", type=int, default=None)
    ap.add_argument("--addresses-file", default=None)
    ap.add_argument("--skip-library", action="store_true")
    ap.add_argument("--skip-thunk", action="store_true")
    ap.add_argument("--skip-import", action="store_true")
    ap.add_argument("--inproc-retries", type=int, default=1)
    ap.add_argument("--prewarm", choices=["direct", "none"], default="direct")
    ap.add_argument("--prewarm-depth", type=int, default=1)
    ap.add_argument("--prewarm-max-callees", type=int, default=64)
    ap.add_argument("--allow-overwrite-existing", action="store_true")
    ap.add_argument("--expected-idb-sha256", default=None)
    ap.add_argument("--canonical-idb", default=None)
    ap.add_argument("--force", action="store_true")
    a = ap.parse_args(argv)

    t_proc0 = time.time()
    idb = Path(a.idb).resolve()
    canonical = Path(a.canonical_idb).resolve() if a.canonical_idb else None
    if canonical is not None and canonical == idb:
        sys.exit("REFUSED: --idb resolves to canonical IDB; use a work copy")
    if not idb.is_file():
        sys.exit(f"REFUSED: no such IDB: {idb}")
    idb_sha_before = sha256_file(idb)
    if a.expected_idb_sha256 and idb_sha_before != a.expected_idb_sha256.lower():
        sys.exit(f"REFUSED: work-copy IDB sha256 {idb_sha_before} != expected {a.expected_idb_sha256}")
    canonical_sha_before = sha256_file(canonical) if canonical and canonical.is_file() else None
    sidecars_before = sidecars(idb)

    out_tree = Path(a.out_tree)
    rows_dir = Path(a.rows_dir)
    chunks_dir = rows_dir / "chunks"
    out_tree.mkdir(parents=True, exist_ok=True)
    rows_dir.mkdir(parents=True, exist_ok=True)
    chunks_dir.mkdir(parents=True, exist_ok=True)

    universe, funcs_rows = select_universe(a.funcs, a.skip_library, a.skip_thunk, a.skip_import, a.addresses_file)
    n_chunks_total = (len(universe) + a.chunk_size - 1) // a.chunk_size
    if a.chunk is not None:
        cstart, cend = a.chunk, a.chunk + 1
    elif a.chunk_start is not None or a.chunk_end is not None:
        cstart = a.chunk_start or 0
        cend = a.chunk_end if a.chunk_end is not None else n_chunks_total
    else:
        cstart, cend = 0, n_chunks_total
    funcs_sha = sha256_file(Path(a.funcs))
    tool_sha = sha256_file(Path(__file__))
    common_sha = sha256_file(PROJECT_ROOT / "tools" / "ledger" / "v2" / "ledger_common_v2.py")

    # which chunks actually need processing?
    chunk_tasks = []
    skipped_chunks = []
    for k in range(cstart, cend):
        addrs = universe[k * a.chunk_size:(k + 1) * a.chunk_size]
        if not addrs:
            continue
        label = a.chunk_label if a.chunk_label is not None else k
        rows_path = rows_dir / f"chunk_{label:05d}.tsv"
        man_path = chunks_dir / f"chunk_{label:05d}.json"
        if not a.force and man_path.is_file():
            try:
                m = json.loads(man_path.read_text(encoding="utf-8"))
                if (m.get("complete") is True and m.get("funcs_sha256") == funcs_sha
                        and m.get("idb_sha256_before") == idb_sha_before
                        and m.get("chunk_addrs_sha256") == hashlib.sha256(",".join(f"{x:X}" for x in addrs).encode()).hexdigest()):
                    skipped_chunks.append(k)
                    continue
            except Exception:
                pass
        chunk_tasks.append((a.chunk_label if a.chunk_label is not None else k, addrs, rows_path, man_path))

    summary = {"binary": a.binary, "chunk_size": a.chunk_size, "universe": len(universe),
               "chunks_total": n_chunks_total, "chunks_requested": [cstart, cend],
               "skipped_chunks": skipped_chunks, "processed_chunks": [],
               "processed_functions": 0, "skipped_existing_rows": 0, "ok": 0, "error": 0,
               "parse_error": 0, "idb_unchanged": None, "canonical_idb_unchanged": None,
               "peak_working_set_bytes": None, "wall_sec": 0.0,
               "prewarm": a.prewarm, "prewarm_depth": a.prewarm_depth,
               "prewarm_max_callees": a.prewarm_max_callees,
               "prewarm_stats": None}

    if not chunk_tasks:
        idb_sha_after = sha256_file(idb)
        summary.update({"idb_unchanged": idb_sha_after == idb_sha_before,
                        "wall_sec": round(time.time() - t_proc0, 3),
                        "canonical_idb_unchanged": (sha256_file(canonical) == canonical_sha_before) if canonical else None})
        print(json.dumps(summary))
        return 0

    t_pre_open = time.time()
    import idapro
    rc = idapro.open_database(str(idb), False)
    if rc != 0:
        sys.exit(f"FAILED: idapro.open_database returned {rc}")
    try:
        import ida_hexrays, idaapi, ida_funcs
        idaapi.init_hexrays_plugin()
        open_sec = round(time.time() - t_pre_open, 3)
        summary["open_sec"] = open_sec
        summary["hexrays_version"] = str(ida_hexrays.get_hexrays_version())
        prewarmer = (Prewarmer(a.prewarm_depth, a.prewarm_max_callees) if a.prewarm == "direct" else None)
        for (k, addrs, rows_path, man_path) in chunk_tasks:
            existing = load_rows(rows_path)
            rows = dict(existing)
            # discard rows for addresses not in this chunk addrs (defensive)
            rows = {ad: r for ad, r in rows.items() if ad in set(addrs)}
            skipped_rows = len(rows)
            c_start_t = time.time()
            todo = [ad for ad in addrs if ad not in rows]
            # incremental append: rewrite existing rows first so file is consistent
            with open(rows_path, "w", encoding="utf-8", newline="\n") as fh:
                fh.write("\t".join(ROW_COLUMNS) + "\n")
                for ad in sorted(rows):
                    fh.write(row_to_line(rows[ad]) + "\n")
            with open(rows_path, "a", encoding="utf-8", newline="\n") as fh:
                for ad in todo:
                    fr = funcs_rows[ad]
                    name = fr["name"]
                    cf = LC.canonical_source_name(ad)
                    dest = out_tree / cf
                    status = "error"
                    error = ""
                    file_sha = ""
                    nbytes = 0
                    lines = 0
                    signature = ""
                    params = ""
                    attempts = 0
                    prewarm_str = "none"
                    prewarm_ms = 0
                    ft0 = time.time()
                    text = None
                    if prewarmer is not None:
                        prewarm_str, prewarm_ms = prewarmer.prewarm_target(ad)
                    if dest.exists() and not a.allow_overwrite_existing:
                        error = "dest_exists_refused"
                        status = "error"
                    else:
                        while attempts < max(1, a.inproc_retries + 1):
                            attempts += 1
                            try:
                                cfunc = ida_hexrays.decompile(ad)
                                if cfunc is None:
                                    error = "decompile_returned_None"
                                    continue
                                raw = str(cfunc)
                                text = raw.replace("\r\n", "\n").replace("\r", "\n")
                                if not text.endswith("\n"):
                                    text += "\n"
                                text = text.rstrip("\n") + "\n"
                                error = ""
                                break
                            except Exception as ex:
                                text = None
                                error = f"{type(ex).__name__}: {ex}"[:300]
                        if text is not None and error == "":
                            data = text.encode("utf-8")
                            dest.write_bytes(data)
                            nbytes = len(data)
                            file_sha = hashlib.sha256(data).hexdigest()
                            lines = len(text.splitlines())
                            ok_parse, info, perr = LC.parse_function_source(text, name, address=ad,
                                                                            name_auto=fr["name_auto"])
                            if ok_parse:
                                status = "ok"
                                signature = info["signature"]
                                params = info["params"]
                            else:
                                status = "parse_error"
                                error = perr
                        else:
                            status = "error"
                    elapsed_ms = int(round((time.time() - ft0) * 1000)) - prewarm_ms
                    if elapsed_ms < 0:
                        elapsed_ms = 0
                    row = {
                        "chunk": k, "address": ad, "address_hex": f"0x{ad:08X}", "rva": fr["rva"],
                        "section": fr["segment"], "size": fr["size"], "name": name, "status": status,
                        "error": error, "file": cf if status in ("ok", "parse_error") else "",
                        "file_sha256": file_sha, "bytes": nbytes, "lines": lines,
                        "signature": signature, "params": params, "elapsed_ms": elapsed_ms,
                        "attempts": attempts, "prewarm": prewarm_str, "prewarm_ms": prewarm_ms,
                    }
                    rows[ad] = row
                    fh.write(row_to_line(row) + "\n")
                    fh.flush()
            # final deterministic rewrite sorted by address
            with open(rows_path, "w", encoding="utf-8", newline="\n") as fh:
                fh.write("\t".join(ROW_COLUMNS) + "\n")
                for ad in sorted(rows):
                    fh.write(row_to_line(rows[ad]) + "\n")
            counts = {"ok": 0, "error": 0, "parse_error": 0}
            for r in rows.values():
                counts[r["status"]] = counts.get(r["status"], 0) + 1
            idb_sha_now = sha256_file(idb)
            chunk_man = {
                "chunk": k, "binary": a.binary, "chunk_size": a.chunk_size,
                "n_addrs": len(addrs), "first_addr": f"0x{addrs[0]:08X}", "last_addr": f"0x{addrs[-1]:08X}",
                "chunk_addrs_sha256": hashlib.sha256(",".join(f"{x:X}" for x in addrs).encode()).hexdigest(),
                "funcs": str(Path(a.funcs).resolve()), "funcs_sha256": funcs_sha,
                "idb": str(idb), "idb_sha256_before": idb_sha_before, "idb_sha256_after_run": idb_sha_now,
                "rows_file": rows_path.name, "rows_sha256": sha256_file(rows_path),
                "skipped_existing_rows": skipped_rows, "processed_rows": len(todo),
                "counts": {kk: counts.get(kk, 0) for kk in sorted(counts)},
                "complete": True, "chunk_wall_sec": round(time.time() - c_start_t, 3),
                "peak_working_set_bytes": peak_working_set_bytes(),
                "tool": "decompile_batch_v2.py", "tool_version": TOOL_VERSION, "tool_sha256": tool_sha,
                "ledger_common_v2_sha256": common_sha, "inproc_retries": a.inproc_retries,
                "prewarm_mode": a.prewarm, "prewarm_depth": a.prewarm_depth,
                "prewarm_max_callees": a.prewarm_max_callees,
                "prewarm_stats": dict(prewarmer.stats) if prewarmer is not None else None,
                "row_columns": ROW_COLUMNS,
                "open_sec": open_sec, "hexrays_version": summary["hexrays_version"],
            }
            man_path.write_text(json.dumps(chunk_man, indent=2, sort_keys=True) + "\n", encoding="utf-8")
            summary["processed_chunks"].append({
                "chunk": k, "n": len(addrs), "ok": counts.get("ok", 0), "error": counts.get("error", 0),
                "parse_error": counts.get("parse_error", 0), "processed": len(todo),
                "skipped_rows": skipped_rows, "wall_sec": chunk_man["chunk_wall_sec"],
                "peak_working_set_bytes": chunk_man["peak_working_set_bytes"],
            })
            summary["processed_functions"] += len(todo)
            summary["skipped_existing_rows"] += skipped_rows
            summary["ok"] += counts.get("ok", 0)
            summary["error"] += counts.get("error", 0)
            summary["parse_error"] += counts.get("parse_error", 0)
            pk = chunk_man["peak_working_set_bytes"]
            if pk is not None:
                summary["peak_working_set_bytes"] = max(summary["peak_working_set_bytes"] or 0, pk)
            if prewarmer is not None:
                summary["prewarm_stats"] = dict(prewarmer.stats)
    finally:
        try:
            idapro.close_database(False)
        except Exception:
            pass

    idb_sha_after = sha256_file(idb)
    canonical_sha_after = sha256_file(canonical) if canonical and canonical.is_file() else None
    summary["idb_unchanged"] = idb_sha_after == idb_sha_before
    summary["canonical_idb_unchanged"] = (canonical_sha_after == canonical_sha_before) if canonical else None
    summary["sidecars_before"] = sidecars_before
    summary["sidecars_after"] = sidecars(idb)
    summary["wall_sec"] = round(time.time() - t_proc0, 3)
    print(json.dumps(summary))
    return 0


if __name__ == "__main__":
    sys.exit(main())
