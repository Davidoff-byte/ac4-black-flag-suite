#!/usr/bin/env python3
"""run_chunks_v2.py - supervisor v2 for decompile_batch_v2.py (CD-005; NEW v2 file).

Same chunk/one-session/timeout/retry/bisect policy as frozen v1 run_chunks.py, extended to
drive decompile_batch_v2.py and pass through the pre-warm options. v1 remains untouched.

    python run_chunks_v2.py --idb <copy.i64> --binary sp|mp --funcs funcs-<b>.tsv \
        --out-tree DIR --rows-dir DIR --chunk-size 500 --chunk-start 0 --chunk-end N \
        --max-attempts 3 --chunk-timeout-sec 1800 --bisect-depth 4 \
        [--expected-idb-sha256 HEX] [--canonical-idb PATH] \
        [--skip-library --skip-thunk --skip-import] [--addresses-file FILE] \
        [--prewarm direct|none] [--prewarm-depth 1] [--prewarm-max-callees 64] \
        [--allow-overwrite-existing] [--json-out FILE]
"""
from __future__ import annotations

import argparse
import json
import subprocess
import sys
import time
from pathlib import Path

HERE = Path(__file__).resolve().parent
BATCH = HERE / "decompile_batch_v2.py"


def run_chunk(a, addrs_file, chunk_index, log_dir, depth=0, failures=None):
    cmd = [sys.executable, str(BATCH), "--idb", a.idb, "--binary", a.binary, "--funcs", a.funcs,
           "--out-tree", a.out_tree, "--rows-dir", a.rows_dir, "--chunk-size", "1000000",
           "--chunk", "0", "--chunk-label", str(chunk_index), "--addresses-file", str(addrs_file),
           "--prewarm", a.prewarm, "--prewarm-depth", str(a.prewarm_depth),
           "--prewarm-max-callees", str(a.prewarm_max_callees)]
    if a.expected_idb_sha256:
        cmd += ["--expected-idb-sha256", a.expected_idb_sha256]
    if a.canonical_idb:
        cmd += ["--canonical-idb", a.canonical_idb]
    if a.skip_library: cmd.append("--skip-library")
    if a.skip_thunk: cmd.append("--skip-thunk")
    if a.skip_import: cmd.append("--skip-import")
    if a.inproc_retries is not None:
        cmd += ["--inproc-retries", str(a.inproc_retries)]
    if a.allow_overwrite_existing:
        cmd.append("--allow-overwrite-existing")
    if a.force:
        cmd.append("--force")
    last_err = ""
    for attempt in range(1, a.max_attempts + 1):
        t0 = time.time()
        try:
            p = subprocess.run(cmd, capture_output=True, text=True, encoding="utf-8", errors="replace",
                               timeout=a.chunk_timeout_sec)
            elapsed = round(time.time() - t0, 3)
            if p.returncode == 0:
                try:
                    out = json.loads((p.stdout or "").strip().splitlines()[-1])
                except Exception:
                    out = {"raw_stdout": (p.stdout or "")[-2000:]}
                out["supervisor"] = {"attempt": attempt, "depth": depth, "subprocess_wall_sec": elapsed,
                                     "n_addrs": len(addrs_file.read_text(encoding='utf-8').split())}
                return True, out, ""
            last_err = f"exit={p.returncode} stderr={(p.stderr or '')[-500:]}"
        except subprocess.TimeoutExpired:
            elapsed = round(time.time() - t0, 3)
            last_err = f"timeout after {elapsed}s (limit {a.chunk_timeout_sec}s)"
        (log_dir / f"fail_{addrs_file.stem}_try{attempt}.log").write_text(last_err, encoding="utf-8")
    # exhausted attempts
    addresses = [s.strip() for s in addrs_file.read_text(encoding="utf-8").splitlines() if s.strip()]
    if len(addresses) <= 1 or depth >= a.bisect_depth:
        failures.append({"addresses": addresses, "error": last_err, "depth": depth})
        return False, {}, last_err
    mid = len(addresses) // 2
    ok = True
    for part, sub in (("a", addresses[:mid]), ("b", addresses[mid:])):
        f = log_dir / f"bisect_d{depth}_{addrs_file.stem}_{part}.txt"
        f.write_text("\n".join(sub) + "\n", encoding="utf-8")
        good, _o, err = run_chunk(a, f, chunk_index, log_dir, depth + 1, failures)
        ok = ok and good
    return ok, {"bisected": True}, last_err


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description="Supervisor v2 for decompile_batch_v2.py chunks.")
    ap.add_argument("--idb", required=True)
    ap.add_argument("--binary", required=True, choices=["sp", "mp"])
    ap.add_argument("--funcs", required=True)
    ap.add_argument("--out-tree", required=True)
    ap.add_argument("--rows-dir", required=True)
    ap.add_argument("--chunk-size", type=int, default=500)
    ap.add_argument("--chunk-start", type=int, default=0)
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
    ap.add_argument("--max-attempts", type=int, default=3)
    ap.add_argument("--chunk-timeout-sec", type=int, default=1800)
    ap.add_argument("--bisect-depth", type=int, default=4)
    ap.add_argument("--json-out", default=None)
    a = ap.parse_args(argv)

    sys.path.insert(0, str(HERE))
    sys.path.insert(0, str(HERE.parent / "ledger" / "v2"))
    import decompile_batch_v2 as DB
    universe, _fr = DB.select_universe(a.funcs, a.skip_library, a.skip_thunk, a.skip_import, a.addresses_file)
    total_chunks = (len(universe) + a.chunk_size - 1) // a.chunk_size
    cend = min(a.chunk_end, total_chunks) if a.chunk_end is not None else total_chunks
    rows_dir = Path(a.rows_dir)
    log_dir = rows_dir / "logs"
    log_dir.mkdir(parents=True, exist_ok=True)
    (rows_dir / "chunks").mkdir(parents=True, exist_ok=True)

    t0 = time.time()
    failures = []
    chunk_results = []
    for k in range(a.chunk_start, cend):
        addrs = universe[k * a.chunk_size:(k + 1) * a.chunk_size]
        if not addrs:
            continue
        f = log_dir / f"chunk_{k:05d}.addrs.txt"
        f.write_text("\n".join(f"0x{x:X}" for x in addrs) + "\n", encoding="utf-8")
        t_chunk = time.time()
        done, out, err = run_chunk(a, f, k, log_dir, 0, failures)
        chunk_results.append({"chunk": k, "n": len(addrs), "supervisor_ok": done, "error": err,
                              "wall_sec": round(time.time() - t_chunk, 3)})
        print(f"[chunk {k}] n={len(addrs)} ok={done} wall={round(time.time() - t_chunk, 2)}s", flush=True)
    elapsed = round(time.time() - t0, 3)
    summary = {"binary": a.binary, "chunks": chunk_results, "failures": failures,
               "total_chunks_run": len(chunk_results), "wall_sec": elapsed,
               "max_attempts": a.max_attempts, "chunk_timeout_sec": a.chunk_timeout_sec,
               "inproc_retries": a.inproc_retries,
               "prewarm": a.prewarm, "prewarm_depth": a.prewarm_depth,
               "prewarm_max_callees": a.prewarm_max_callees,
               "supervisor": "run_chunks_v2.py"}
    if a.json_out:
        Path(a.json_out).parent.mkdir(parents=True, exist_ok=True)
        Path(a.json_out).write_text(json.dumps(summary, indent=2, sort_keys=True) + "\n", encoding="utf-8")
    if failures:
        fp = rows_dir / "chunk_failures.json"
        old = []
        if fp.is_file():
            try:
                old = json.loads(fp.read_text(encoding="utf-8"))
            except Exception:
                old = []
        fp.write_text(json.dumps(old + failures, indent=2, sort_keys=True) + "\n", encoding="utf-8")
    print(json.dumps({"binary": a.binary, "chunks_run": len(chunk_results), "failures": len(failures),
                      "wall_sec": elapsed}))
    return 0 if not failures else 1


if __name__ == "__main__":
    sys.exit(main())
