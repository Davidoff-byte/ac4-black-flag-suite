#!/usr/bin/env python3
"""negative_tests_index.py - tamper/negative suite for verify_index.py.

Copies the WP-3 index directory using hardlinks (fast, no extra disk), tamper one file per case,
runs verify_index.py on the copy and requires exit != 0 with the expected failure code.
Also runs one untampered hardlink copy and requires PASS.
"""
from __future__ import annotations

import argparse, concurrent.futures, hashlib, json, os, shutil, subprocess, sys, time
from pathlib import Path

ROOT = Path(r"D:\Default Project\projects\ac4-code-re")
IDX = Path(r"D:\AC4-RE\decomp\index\wp3")
V2 = Path(r"D:\AC4-RE\decomp\index\v2")
VERIFIER = ROOT / "tools" / "index" / "verify_index.py"
FREEZE_V2 = ROOT / "work" / "wp0" / "ORACLE-FREEZE-v2.json"
TMP_ROOT = ROOT / "work" / "wp3" / "negative"


def sha256_file(p: Path):
    h = hashlib.sha256()
    with open(p, "rb") as f:
        for b in iter(lambda: f.read(1 << 20), b""):
            h.update(b)
    return h.hexdigest()


def copy_links(src: Path, dst: Path):
    dst.mkdir(parents=True, exist_ok=True)
    for p in src.iterdir():
        if p.is_file():
            q = dst / p.name
            try:
                os.link(p, q)
            except Exception:
                shutil.copy2(p, q)


def replace_text(p: Path, transform):
    # break hardlink then rewrite
    data = p.read_bytes()
    new = transform(data)
    p.unlink()
    p.write_bytes(new)


def tsv_edit(p: Path, fn):
    def tr(data):
        lines = data.decode("utf-8").split("\n")
        if lines and lines[-1] == "":
            lines.pop()
        lines = fn(lines)
        return ("\n".join(lines) + "\n").encode("utf-8")
    replace_text(p, tr)


def tamper_ledger_row(d):
    p = d / "ledger-sp-unified.tsv"
    def f(lines):
        cols = lines[100].split("\t")
        cols[8] = cols[8] + "_TAMPER"
        lines[100] = "\t".join(cols)
        return lines
    tsv_edit(p, f)


def tamper_ledger_removed(d):
    p = d / "ledger-mp-unified.tsv"
    tsv_edit(p, lambda ls: ls[:-1])


def tamper_ledger_duplicate(d):
    p = d / "ledger-sp-unified.tsv"
    tsv_edit(p, lambda ls: ls[:2] + [ls[1]] + ls[2:])


def tamper_ledger_summary(d):
    p = d / "ledger-summary.json"
    j = json.loads(p.read_text(encoding="utf-8"))
    j["binaries"]["sp"]["rows"] += 1
    replace_text(p, lambda _: (json.dumps(j, indent=2, sort_keys=True) + "\n").encode("utf-8"))


def tamper_auto_candidate(d):
    p = d / "auto_names.tsv"
    lines = p.read_text(encoding="utf-8").split("\n")
    for i in range(1, len(lines)):
        c = lines[i].split("\t")
        if len(c) == 12 and c[9] == "exact_vtable_slot":
            c[2] = "0x00401000"
            c[1] = "4198400"
            lines[i] = "\t".join(c)
            break
    replace_text(p, lambda _: ("\n".join(lines)).encode("utf-8"))


def tamper_auto_summary(d):
    p = d / "auto_names_summary.json"
    j = json.loads(p.read_text(encoding="utf-8"))
    j["by_binary"]["sp"]["ok_function_best_confidence"]["exact_vtable_slot"] -= 1
    replace_text(p, lambda _: (json.dumps(j, indent=2, sort_keys=True) + "\n").encode("utf-8"))


def tamper_class_row(d):
    p = d / "class_info_index.tsv"
    def f(lines):
        c = lines[3000].split("\t")
        c[1] = str(int(c[1]) + 1)  # class_id
        lines[3000] = "\t".join(c)
        return lines
    tsv_edit(p, f)


def tamper_service_row(d):
    p = d / "services_index.tsv"
    def f(lines):
        c = lines[50].split("\t")
        c[4] = c[4] + "_TAMPER"
        lines[50] = "\t".join(c)
        return lines
    tsv_edit(p, f)


def tamper_xref_target(d):
    p = d / "function_xrefs.tsv"
    def f(lines):
        for i in range(1, len(lines)):
            c = lines[i].split("\t")
            if len(c) == 11 and c[0] == "sp":
                c[4] = "999999999"
                c[5] = "0x3B9AC9FF"
                lines[i] = "\t".join(c)
                break
        return lines
    tsv_edit(p, f)


def tamper_xref_meta(d):
    p = d / "export-meta-sp.json"
    j = json.loads(p.read_text(encoding="utf-8"))
    j["counts"]["function_xrefs_rows"] += 1
    replace_text(p, lambda _: (json.dumps(j, indent=2, sort_keys=True) + "\n").encode("utf-8"))


def tamper_function_string(d):
    p = d / "function_strings.tsv"
    def f(lines):
        c = lines[5].split("\t")
        c[4] = "999999999"
        c[5] = "0x3B9AC9FF"
        lines[5] = "\t".join(c)
        return lines
    tsv_edit(p, f)


def tamper_module_tag(d):
    p = d / "function_modules.tsv"
    def f(lines):
        c = lines[5].split("\t")
        c[4] = "bogus-bucket-tamper"
        lines[5] = "\t".join(c)
        return lines
    tsv_edit(p, f)


def tamper_merged_strings(d):
    p = d / "strings.tsv"
    def f(lines):
        c = lines[5].split("\t")
        c[5] = c[5] + "_TAMPER"
        lines[5] = "\t".join(c)
        return lines
    tsv_edit(p, f)


def tamper_freeze_v2(d, ctx):
    p = d / "freeze-v2.json"
    j = json.loads(FREEZE_V2.read_text(encoding="utf-8"))
    j["files"][0]["sha256"] = "0" * 64
    p.write_text(json.dumps(j, indent=2, sort_keys=True) + "\n", encoding="utf-8")
    ctx["freeze_v2"] = str(p)


def tamper_v2_ledger(d, ctx):
    v2 = d / "v2"
    copy_links(V2, v2)
    p = v2 / "ledger-sp.tsv"
    def f(lines):
        c = lines[100].split("\t")
        c[8] = c[8] + " "
        lines[100] = "\t".join(c)
        return lines
    tsv_edit(p, f)
    ctx["v2_dir"] = str(v2)


def tamper_v2_summary(d, ctx):
    v2 = d / "v2"
    copy_links(V2, v2)
    p = v2 / "ledger-mp.summary.json"
    j = json.loads(p.read_text(encoding="utf-8"))
    j["counts_by_status"]["ok"] -= 1
    replace_text(p, lambda _: (json.dumps(j, indent=2, sort_keys=True) + "\n").encode("utf-8"))
    ctx["v2_dir"] = str(v2)


BASE_CASES = [
    ("ledger_row_modified", tamper_ledger_row, ["unified_ledger_row_mismatch", "ledger_summary_output_sha"]),
    ("ledger_row_removed", tamper_ledger_removed, ["unified_ledger_rowcount", "unified_vs_v2_len", "ledger_summary"]),
    ("ledger_row_duplicated", tamper_ledger_duplicate, ["unified_ledger_rowcount", "unified_ledger_row_mismatch", "unified_vs_v2_len"]),
    ("ledger_summary_tampered", tamper_ledger_summary, ["ledger_summary_mismatch"]),
    ("fake_auto_name_candidate", tamper_auto_candidate, ["auto_names"]),
    ("auto_name_summary_tampered", tamper_auto_summary, ["auto_names"]),
    ("class_row_tampered", tamper_class_row, ["class_index_row_invalid", "class_index_source_coverage", "class_summary"]),
    ("service_row_tampered", tamper_service_row, ["services_row_invalid", "service_summary"]),
    ("xref_target_dangling", tamper_xref_target, ["function_xrefs_dangling_or_invalid", "function_xrefs_count_meta"]),
    ("xref_export_meta_tampered", tamper_xref_meta, ["export_meta_counts_inconsistent", "function_xrefs_count_meta", "export_output"]),
    ("function_string_dangling", tamper_function_string, ["function_strings_dangling_or_invalid", "function_strings_count_meta"]),
    ("module_tag_tampered", tamper_module_tag, ["modules_row_invalid", "modules_summary_buckets"]),
    ("merged_strings_tampered", tamper_merged_strings, ["merged_file_not_concat_of_exports", "merge_manifest_sha", "function_strings_dangling_or_invalid"]),
]


def run_case(name, tamper, expected, baseline=False, keep=False):
    t0 = time.time()
    d = TMP_ROOT / name
    if d.exists():
        shutil.rmtree(d)
    d.mkdir(parents=True)
    idx = d / "idx"
    copy_links(IDX, idx)
    ctx = {}
    if not baseline:
        if tamper in (tamper_freeze_v2, tamper_v2_ledger, tamper_v2_summary):
            tamper(d, ctx)
        else:
            tamper(idx)
    vout = d / "verify.json"
    cmd = [sys.executable, str(VERIFIER), "--index-dir", str(idx), "--deep-idb-sample", "0", "--json-out", str(vout)]
    if ctx.get("v2_dir"):
        cmd += ["--v2-dir", ctx["v2_dir"]]
    if ctx.get("freeze_v2"):
        cmd += ["--freeze-v2", ctx["freeze_v2"]]
    r = subprocess.run(cmd, capture_output=True, text=True, timeout=300)
    res = {"name": name, "baseline": baseline, "returncode": r.returncode, "expected_codes": expected}
    try:
        vj = json.loads(vout.read_text(encoding="utf-8"))
        res["verdict"] = vj["verdict"]
        res["failures"] = vj["failures"][:12]
        res["failures_total"] = vj["failures_total"]
    except Exception as e:
        res["verify_json_error"] = str(e)
        res["stdout"] = r.stdout[-400:]
        res["stderr"] = r.stderr[-400:]
    if baseline:
        ok = r.returncode == 0 and res.get("verdict") == "PASS" and res.get("failures_total") == 0
    else:
        allf = " | ".join(res.get("failures", []))
        ok = r.returncode != 0 and res.get("verdict") == "FAIL" and any(code in allf for code in expected)
    res["passed"] = ok
    res["seconds"] = round(time.time() - t0, 1)
    if not keep:
        shutil.rmtree(d, ignore_errors=True)
    return res


def main(argv=None):
    global TMP_ROOT
    ap = argparse.ArgumentParser()
    ap.add_argument("--tmp-root", default=str(TMP_ROOT))
    ap.add_argument("--jobs", type=int, default=3)
    ap.add_argument("--result-json", default=str(ROOT / "work" / "wp3" / "negative_tests_index.result.json"))
    ap.add_argument("--only", default=None, help="run a single named case (debug)")
    a = ap.parse_args(argv)
    TMP_ROOT = Path(a.tmp_root)
    TMP_ROOT.mkdir(parents=True, exist_ok=True)
    cases = []
    cases.append(("baseline_untampered_copy", None, [], True))
    for name, fn, exp in BASE_CASES:
        cases.append((name, fn, exp, False))
    cases.append(("v2_ledger_tampered", tamper_v2_ledger, ["v2_ledger_sha_changed", "v2_ledger_rowcount_changed"], False))
    cases.append(("v2_summary_tampered", tamper_v2_summary, ["v2_summary_counts_changed"], False))
    cases.append(("freeze_v2_tampered", tamper_freeze_v2, ["freeze_v2_sha_changed"], False))
    if a.only:
        cases = [c for c in cases if c[0] == a.only]
    t0 = time.time()
    results = []
    # baseline first (sequential) then tampered in parallel
    base_cases = [c for c in cases if c[3]]
    tamper_cases = [c for c in cases if not c[3]]
    for name, fn, exp, isbase in base_cases:
        results.append(run_case(name, fn, exp, baseline=isbase))
    with concurrent.futures.ThreadPoolExecutor(max_workers=max(1, a.jobs)) as ex:
        futs = [ex.submit(run_case, n, fn, exp, False) for n, fn, exp, _ in tamper_cases]
        for fu in futs:
            results.append(fu.result())
    passed = sum(1 for r in results if r["passed"])
    out = {"schema": "ac4-wp3-negative-tests-result/1", "tool": "negative_tests_index.py",
           "tool_sha256": sha256_file(Path(__file__)),
           "verifier_sha256": sha256_file(VERIFIER),
           "tests_total": len(results), "tests_passed": passed, "tests_failed": len(results) - passed,
           "wall_seconds": round(time.time() - t0, 1), "results": results}
    Path(a.result_json).parent.mkdir(parents=True, exist_ok=True)
    Path(a.result_json).write_text(json.dumps(out, indent=2, sort_keys=True) + "\n", encoding="utf-8")
    for r in results:
        print(("PASS " if r["passed"] else "FAIL ") + f"{r['name']} rc={r['returncode']} s={r['seconds']} fails={r.get('failures', [])[:2]}")
    print(json.dumps({"tests_total": len(results), "tests_passed": passed, "tests_failed": len(results) - passed, "wall_seconds": out["wall_seconds"]}))
    return 0 if passed == len(results) else 1


if __name__ == "__main__":
    sys.exit(main())
