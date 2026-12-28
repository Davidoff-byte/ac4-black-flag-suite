#!/usr/bin/env python3
"""T-003 — independent consistency check of the forge catalog + summary.

Re-parses `extracted/catalog/forges_summary.tsv` and `forge_entries.tsv`
(plain TSV split on '\\t'; no quoting) and checks:

  1. tool integrity: tools/forge_probe.py + tools/lzo1x.py are the unmodified
     BF-RW copies (sha256 pinned below).
  2. summary: 62 archive rows (top 25, backup 2, subdir 35) + 3 total rows;
     archive set equals the .forge files found (recursively) in the install;
     size_bytes equals the on-disk file size; backup flag == '_' prefix.
  3. catalog: rows grouped by archive, entry_index 0..n-1 contiguous; per
     archive row count == summary entry_count == parsed_entries; entry_bytes
     == sum(size) and == summary entry_bytes; unresolved_type_count /
     distinct_unresolved_types recomputed from rows; entry_id / type_hash
     formats; offset+size <= archive size; flags consistent.
  4. type table consistency: each type_hash maps to at most one type_name;
     type_name empty <=> type_source empty; source in known set.
  5. totals: TOTAL_WITH_BACKUPS / TOTAL_WITHOUT_BACKUPS / TOTAL_BACKUPS_ONLY
     recomputed from archive rows.
  6. oracle: for each archive compare the catalog with the recorded direct
     `tools/forge_probe.py info <forge>` run in work/t003/info/ (exit code,
     `entries` and `parsed` fields). Archives whose forge_probe run exited
     non-zero (the 22 forge-version-26 files under multi/) are EXCLUDED from
     the forge_probe oracle, listed by name with the error text, and their
     summary row must say probe_oracle=excluded_error and carry that error.

Exit code 0 and `RESULT: PASS` only if every non-excluded check passed.

Run:  py -I -B tools/verify_catalog.py
"""
from __future__ import annotations

import argparse
import hashlib
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
PROJECT = os.path.dirname(HERE)

DEFAULT_INSTALL = r"D:\SteamLibrary\steamapps\common\Assassin's Creed IV Black Flag"
PINNED_SHA256 = {
    "forge_probe.py": "3b3ebb37427aa599174bd4d015c8a2d7c2d276c1ff7641367efa184c199e5bb4",
    "lzo1x.py": "06d235d31fb776c5cef3c302e2ac56e09f5a202cedff24068b71ca4d338b1bf0",
}
EXPECTED_ARCHIVES = 62
EXPECTED_KINDS = {"top": 25, "backup": 2, "subdir": 35}
SUMMARY_COLS = ["row_type", "archive", "archive_kind", "size_bytes", "forge_version",
                "entry_count", "parsed_entries", "entry_bytes", "backup",
                "unresolved_type_count", "distinct_types", "distinct_unresolved_types",
                "parser", "probe_info_exit", "probe_info_entries", "probe_info_parsed",
                "probe_oracle", "status", "error"]
CATALOG_COLS = ["archive", "archive_kind", "entry_index", "entry_id", "offset", "size",
                "type_hash", "type_name", "type_source", "entry_name", "timestamp", "flags"]
TYPE_SOURCES = {"builtin", "hashes_hl", "forge_names_corpus", ""}
HEX16 = set("0123456789ABCDEF")
HEX8 = HEX16


class Checker:
    def __init__(self):
        self.fails = []

    def check(self, ok: bool, name: str, detail: str = ""):
        tag = "PASS" if ok else "FAIL"
        print(f"[{tag}] {name}" + (f" :: {detail}" if detail else ""))
        if not ok:
            self.fails.append((name, detail))
        return ok


def read_tsv(path):
    with open(path, "r", encoding="utf-8", newline="") as fh:
        raw = fh.read()
    lines = raw.split("\n")
    if lines and lines[-1] == "":
        lines.pop()
    header = lines[0].split("\t")
    rows = []
    bad = 0
    for i, ln in enumerate(lines[1:], 2):
        parts = ln.split("\t")
        if len(parts) != len(header):
            bad += 1
            continue
        rows.append(dict(zip(header, parts)))
    return header, rows, bad


def parse_int(s):
    try:
        return int(s)
    except (TypeError, ValueError):
        return None


def parse_probe_info(text):
    d = {}
    for line in text.splitlines():
        if "version" in line and "entries" in line and "parsed" in line:
            toks = line.split()
            for i in range(len(toks) - 1):
                if toks[i] in ("version", "entries", "parsed", "filesets"):
                    try:
                        d[toks[i]] = int(toks[i + 1])
                    except ValueError:
                        pass
    return d


def sha256(path):
    h = hashlib.sha256()
    with open(path, "rb") as fh:
        for chunk in iter(lambda: fh.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--catalog", default=os.path.join(PROJECT, "extracted", "catalog", "forge_entries.tsv"))
    ap.add_argument("--summary", default=os.path.join(PROJECT, "extracted", "catalog", "forges_summary.tsv"))
    ap.add_argument("--type-table", default=os.path.join(PROJECT, "extracted", "catalog", "type_hashes.tsv"))
    ap.add_argument("--info-dir", default=os.path.join(PROJECT, "work", "t003", "info"))
    ap.add_argument("--install", default=DEFAULT_INSTALL)
    args = ap.parse_args()
    c = Checker()

    # ---------------------------------------------------------- 1. tool copies
    for fn, want in PINNED_SHA256.items():
        p = os.path.join(HERE, fn)
        got = sha256(p) if os.path.isfile(p) else "(missing)"
        c.check(got == want, f"tool copy {fn} sha256 == BF-RW original", f"{got}")
    for fn in ("forge_v26.py", "build_forge_catalog.py"):
        c.check(os.path.isfile(os.path.join(HERE, fn)), f"tooling present tools/{fn}")

    # ------------------------------------------------------------- 2. summary
    if not (os.path.isfile(args.summary) and os.path.isfile(args.catalog)):
        print("[FAIL] catalog/summary file missing")
        print("RESULT: FAIL")
        return 1
    shead, srows, sbad = read_tsv(args.summary)
    c.check(shead == SUMMARY_COLS, "summary header matches documented schema", f"{len(shead)} cols")
    c.check(sbad == 0, "summary: no malformed rows", f"bad={sbad}")
    arch_rows = [r for r in srows if r["row_type"] == "archive"]
    total_rows = {r["archive"]: r for r in srows if r["row_type"] == "total"}
    c.check(len(arch_rows) == EXPECTED_ARCHIVES, "summary has 62 archive rows",
            f"got {len(arch_rows)}")
    kinds = {k: sum(1 for r in arch_rows if r["archive_kind"] == k) for k in EXPECTED_KINDS}
    c.check(kinds == EXPECTED_KINDS, "summary archive kinds top=25 backup=2 subdir=35", str(kinds))
    names = [r["archive"] for r in arch_rows]
    c.check(len(set(names)) == len(names), "summary archive paths unique")
    bad_backup = [r["archive"] for r in arch_rows
                  if (r["backup"] == "yes") != os.path.basename(r["archive"]).startswith("_")
                  or (r["backup"] == "yes") != (r["archive_kind"] == "backup")]
    c.check(not bad_backup, "backup flag == '_' prefix == kind 'backup'", str(bad_backup[:5]))
    c.check(set(total_rows) == {"TOTAL_WITH_BACKUPS", "TOTAL_WITHOUT_BACKUPS", "TOTAL_BACKUPS_ONLY"},
            "summary has the 3 total rows", str(sorted(total_rows)))
    c.check(all(r["status"] == "ok" for r in arch_rows), "all archive rows status=ok",
            str([(r["archive"], r["status"], r["error"]) for r in arch_rows if r["status"] != "ok"][:5]))

    # every archive present vs install
    if os.path.isdir(args.install):
        found = []
        for dp, dns, fns in os.walk(args.install):
            for fn in fns:
                if fn.lower().endswith(".forge"):
                    found.append(os.path.relpath(os.path.join(dp, fn), args.install).replace("\\", "/"))
        c.check(len(found) == EXPECTED_ARCHIVES, "install holds 62 .forge files", f"got {len(found)}")
        missing = sorted(set(found) - set(names))
        extra = sorted(set(names) - set(found))
        c.check(not missing and not extra, "every install .forge has a summary row (and no extras)",
                f"missing={missing[:5]} extra={extra[:5]}")
        sizediff = []
        for r in arch_rows:
            p = os.path.join(args.install, r["archive"].replace("/", os.sep))
            if os.path.isfile(p) and os.path.getsize(p) != parse_int(r["size_bytes"]):
                sizediff.append(r["archive"])
        c.check(not sizediff, "summary size_bytes == on-disk size for all archives", str(sizediff[:5]))
        size_of = {r["archive"]: parse_int(r["size_bytes"]) for r in arch_rows}
    else:
        c.check(False, "install directory accessible", args.install)
        size_of = {r["archive"]: parse_int(r["size_bytes"]) for r in arch_rows}

    # ------------------------------------------------------------- 3. catalog
    chead, crows, cbad = read_tsv(args.catalog)
    c.check(chead == CATALOG_COLS, "catalog header matches documented schema", f"{len(chead)} cols")
    c.check(cbad == 0, "catalog: no malformed rows (every row has 12 tab-separated fields)",
            f"bad={cbad}")

    sum_entry_count = sum(parse_int(r["entry_count"]) or 0 for r in arch_rows)
    c.check(len(crows) == sum_entry_count, "catalog row count == sum(entry_count)",
            f"rows={len(crows)} sum_entry_count={sum_entry_count}")

    by_arch = {}
    for r in crows:
        by_arch.setdefault(r["archive"], []).append(r)

    errs = []
    type_map = {}
    type_conflict = []
    for r in arch_rows:
        a = r["archive"]
        rows = by_arch.get(a, [])
        ec = parse_int(r["entry_count"])
        pe = parse_int(r["parsed_entries"])
        if ec != len(rows):
            errs.append(f"{a}: catalog rows {len(rows)} != entry_count {ec}")
        if pe != ec:
            errs.append(f"{a}: parsed_entries {pe} != entry_count {ec}")
        idx_ok = all(parse_int(x["entry_index"]) == i for i, x in enumerate(rows))
        if not idx_ok:
            errs.append(f"{a}: entry_index not contiguous 0..n-1")
        tot = 0
        unres = 0
        unres_types = set()
        for x in rows:
            if x["archive_kind"] != r["archive_kind"]:
                errs.append(f"{a}: archive_kind mismatch at index {x['entry_index']}")
                break
            eid = x["entry_id"]
            if len(eid) != 18 or not eid.startswith("0x") or any(ch not in HEX16 for ch in eid[2:]):
                errs.append(f"{a}: bad entry_id {eid!r}")
            th = x["type_hash"]
            if len(th) != 10 or not th.startswith("0x") or any(ch not in HEX8 for ch in th[2:]):
                errs.append(f"{a}: bad type_hash {th!r}")
            off = parse_int(x["offset"])
            sz = parse_int(x["size"])
            if off is None or sz is None or off < 0 or sz < 0:
                errs.append(f"{a}: bad offset/size at index {x['entry_index']}")
                continue
            if off + sz > size_of.get(a, 0):
                errs.append(f"{a}: offset+size > archive size at index {x['entry_index']}")
            tot += sz
            tn = x["type_name"]
            if tn == "":
                unres += 1
                unres_types.add(th)
            if (tn == "") != (x["type_source"] == ""):
                errs.append(f"{a}: type_name/type_source mismatch at index {x['entry_index']}")
            if x["type_source"] not in TYPE_SOURCES:
                errs.append(f"{a}: bad type_source {x['type_source']!r}")
            prev = type_map.get(th)
            if prev is None:
                type_map[th] = tn
            elif prev != tn:
                type_conflict.append((th, prev, tn, a))
            exp_flags = "zero_id_size" if (int(eid, 16) == 0 and sz == 0) else ""
            if x["flags"] != exp_flags:
                errs.append(f"{a}: flags mismatch at index {x['entry_index']}")
        if tot != parse_int(r["entry_bytes"]):
            errs.append(f"{a}: sum(size) {tot} != entry_bytes {r['entry_bytes']}")
        if unres != parse_int(r["unresolved_type_count"]):
            errs.append(f"{a}: recomputed unresolved_type_count {unres} != {r['unresolved_type_count']}")
        if len(unres_types) != parse_int(r["distinct_unresolved_types"]):
            errs.append(f"{a}: recomputed distinct_unresolved_types {len(unres_types)} != {r['distinct_unresolved_types']}")
        dtypes = len({x["type_hash"] for x in rows})
        if dtypes != parse_int(r["distinct_types"]):
            errs.append(f"{a}: recomputed distinct_types {dtypes} != {r['distinct_types']}")
    c.check(not errs, "per-archive catalog rows consistent with summary (counts, indices, bytes, types, offsets, flags)",
            f"{len(errs)} problems: {errs[:6]}")
    extra_arch = sorted(set(by_arch) - {r["archive"] for r in arch_rows})
    c.check(not extra_arch, "catalog contains no archives missing from summary", str(extra_arch[:5]))
    c.check(not type_conflict, "each type_hash maps to a single type_name", str(type_conflict[:5]))

    # ---------------------------------------------------------- 4. type table
    if os.path.isfile(args.type_table):
        thead, trows, tbad = read_tsv(args.type_table)
        c.check(tbad == 0 and thead[:3] == ["type_hash", "type_name", "type_source"],
                "type_hashes.tsv parses", f"rows={len(trows)}")
        tt = {x["type_hash"]: (x["type_name"], x["type_source"]) for x in trows}
        cat_src = {}
        for x in crows:
            cat_src.setdefault(x["type_hash"], x["type_source"])
        src_mism = [(h, s, tt.get(h, ("", ""))[1]) for h, s in cat_src.items() if tt.get(h, ("", ""))[1] != s]
        c.check(not src_mism, "type_hashes.tsv sources match catalog type_source for every hash", str(src_mism[:5]))
        mism = [(h, n, tt.get(h, ("", ""))[0]) for h, n in type_map.items() if tt.get(h, ("", ""))[0] != n]
        c.check(not mism, "type_hashes.tsv names match catalog type names for every hash", str(mism[:5]))
        missing_h = sorted(set(type_map) - set(tt))
        c.check(not missing_h, "type_hashes.tsv covers every catalog type_hash", str(missing_h[:5]))
    else:
        c.check(False, "type_hashes.tsv present", args.type_table)

    # ------------------------------------------------------------- 5. totals
    def sums(rows):
        return {
            "size_bytes": sum(parse_int(r["size_bytes"]) or 0 for r in rows),
            "entry_count": sum(parse_int(r["entry_count"]) or 0 for r in rows),
            "parsed_entries": sum(parse_int(r["parsed_entries"]) or 0 for r in rows),
            "entry_bytes": sum(parse_int(r["entry_bytes"]) or 0 for r in rows),
            "unresolved_type_count": sum(parse_int(r["unresolved_type_count"]) or 0 for r in rows),
        }
    sets = {
        "TOTAL_WITH_BACKUPS": arch_rows,
        "TOTAL_WITHOUT_BACKUPS": [r for r in arch_rows if r["backup"] == "no"],
        "TOTAL_BACKUPS_ONLY": [r for r in arch_rows if r["backup"] == "yes"],
    }
    terr = []
    for label, rows in sets.items():
        tr = total_rows.get(label)
        if tr is None:
            terr.append(f"{label}: missing")
            continue
        want = sums(rows)
        for k, v in want.items():
            if parse_int(tr[k]) != v:
                terr.append(f"{label}.{k}: {tr[k]} != {v}")
        if parse_int(tr["distinct_types"]) != len(type_map):
            terr.append(f"{label}.distinct_types: {tr['distinct_types']} != {len(type_map)}")
        if parse_int(tr["distinct_unresolved_types"]) != len([h for h, n in type_map.items() if n == ""]):
            terr.append(f"{label}.distinct_unresolved_types mismatch")
    c.check(not terr, "total rows (with/without backups) match recomputed sums", str(terr[:6]))
    t = total_rows.get("TOTAL_WITH_BACKUPS", {})
    print("       totals: with_backups archives=%d entries=%s bytes=%s | without_backups entries=%s bytes=%s | backups_only entries=%s bytes=%s" % (
        len(arch_rows), t.get("entry_count"), t.get("entry_bytes"),
        total_rows.get("TOTAL_WITHOUT_BACKUPS", {}).get("entry_count"),
        total_rows.get("TOTAL_WITHOUT_BACKUPS", {}).get("entry_bytes"),
        total_rows.get("TOTAL_BACKUPS_ONLY", {}).get("entry_count"),
        total_rows.get("TOTAL_BACKUPS_ONLY", {}).get("entry_bytes")))

    # ------------------------------------------------------------- 6. oracle
    oracle_err = []
    excluded = []
    matched = 0
    for r in arch_rows:
        a = r["archive"]
        safe = a.replace("/", "__")
        out_p = os.path.join(args.info_dir, safe + ".info.txt")
        err_p = os.path.join(args.info_dir, safe + ".info.err.txt")
        exit_code = parse_int(r["probe_info_exit"])
        if not (os.path.isfile(out_p) and os.path.isfile(err_p)):
            oracle_err.append(f"{a}: recorded forge_probe info output missing")
            continue
        stdout = open(out_p, encoding="utf-8", errors="replace").read()
        stderr = open(err_p, encoding="utf-8", errors="replace").read()
        if exit_code == 0:
            info = parse_probe_info(stdout)
            if info.get("entries") != parse_int(r["entry_count"]) or info.get("parsed") != parse_int(r["parsed_entries"]):
                oracle_err.append(f"{a}: forge_probe info entries={info.get('entries')} parsed={info.get('parsed')} vs catalog {r['entry_count']}/{r['parsed_entries']}")
            elif info.get("entries") != parse_int(r["probe_info_entries"]) or info.get("parsed") != parse_int(r["probe_info_parsed"]):
                oracle_err.append(f"{a}: summary probe_info_entries/parsed disagree with recorded output")
            elif info.get("version") != parse_int(r["forge_version"]):
                oracle_err.append(f"{a}: version {info.get('version')} vs summary {r['forge_version']}")
            elif r["probe_oracle"] != "match":
                oracle_err.append(f"{a}: probe_oracle={r['probe_oracle']} but exit=0 matched")
            else:
                matched += 1
        else:
            lines = [ln.strip() for ln in stderr.splitlines() if ln.strip()]
            last = lines[-1] if lines else ""
            if r["probe_oracle"] != "excluded_error":
                oracle_err.append(f"{a}: exit {exit_code} but probe_oracle={r['probe_oracle']}")
            elif not last or last not in (r["error"] or ""):
                oracle_err.append(f"{a}: error text {r['error']!r} does not carry probe error {last!r}")
            elif parse_int(r["forge_version"]) != 26:
                oracle_err.append(f"{a}: excluded but forge_version={r['forge_version']} (expected 26)")
            else:
                excluded.append((a, exit_code, last))
    c.check(not oracle_err,
            "catalog matches direct forge_probe info for every archive it can read",
            f"verified={matched} excluded={len(excluded)} problems={len(oracle_err)}: {oracle_err[:6]}")
    c.check(matched + len(excluded) == EXPECTED_ARCHIVES,
            "every archive is either verified by forge_probe info or listed as excluded",
            f"verified={matched} excluded={len(excluded)}")
    c.check(matched == 40 and len(excluded) == 22,
            "oracle split: 40 archives verified by forge_probe info, 22 v26 archives excluded with error",
            f"verified={matched} excluded={len(excluded)}")
    for a, code, last in excluded:
        print(f"[EXCLUDED] {a}: forge_probe.py info exit {code}: {last} (catalog rows from forge_v26 compat parser, count checked == summary)")

    # ------------------------------------------------------------- result
    if c.fails:
        print(f"RESULT: FAIL ({len(c.fails)} check(s) failed)")
        for n, d in c.fails:
            print(f"  FAILED: {n} :: {d}")
        return 1
    print("RESULT: PASS")
    return 0


if __name__ == "__main__":
    sys.exit(main())
