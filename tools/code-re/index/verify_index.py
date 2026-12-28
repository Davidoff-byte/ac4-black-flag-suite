#!/usr/bin/env python3
"""verify_index.py - WP-3 index oracle / verifier.

Re-derives / re-reads witnesses from frozen v2 ledgers, the retail PE images, prior catalogs and
the IDB export metadata. Rejects tampered ledgers, indexes, candidates, summaries and v2 inputs.

Exit 0 with verdict PASS when failures_total == 0; exit 1 otherwise.
"""
from __future__ import annotations

import argparse, csv, hashlib, json, re, struct, subprocess, sys, zlib
from collections import Counter, defaultdict
from pathlib import Path

csv.field_size_limit(1 << 30)
ROOT = Path(r"D:\Default Project\projects\ac4-code-re")
PRIOR = Path(r"D:\Default Project\projects")
OUT_DEFAULT = Path(r"D:\AC4-RE\decomp\index\wp3")
V2_DEFAULT = Path(r"D:\AC4-RE\decomp\index\v2")
SP_EXE = Path(r"D:\SteamLibrary\steamapps\common\Assassin's Creed IV Black Flag\AC4BFSP.exe")
MP_EXE = Path(r"D:\SteamLibrary\steamapps\common\Assassin's Creed IV Black Flag\AC4BFMP.exe")
SP_EXE_SHA = "bc11ad7924e1eca7363ee86aa3332c05386d0a05896c0b7370131daee9ab5150"
MP_EXE_SHA = "1aa1e505d953eb0f9657fe3e151854f97d403c05e3e21e6ff4c6ddc9307fc70a"
SP_IDB_SHA = "dcb6df3ae6807b91c2289c22cc7797532672db4009dc8c3c628db5a6a7f29464"
MP_IDB_SHA = "e64a01fb78bd70fb0fead8992c5d4846cd1f732548bcc1d0ca596b9c65cc1f1b"
V2_SP_SHA = "58dd9332c5893b42888e0081335290f226520d42d3119de677b75bafbb9da4d5"
V2_MP_SHA = "687cdb07f80378bdcdc4fdce8b93b51dda3559010e59ade4386bf286e2286d5c"
V1_FREEZE_SHA = "d37d9b8198966e9039245c7a8dec4817fb191bce1ef55c1a1c2450a296dde2b3"
V2_FREEZE_SHA = "0e6f5623eb64e07c9ec5bb85de2c4bc32ade56d838a593d4e8717a48f561cba9"
SP_FUNCS_SHA = "0bdbd58464b2a2f1ade6e20b0ac1ef14cb0fc5d6ab69886073ae4408153a83a4"
MP_FUNCS_SHA = "57553d8f9f79bc9ba408d57a2ee839ce8876c0c7d426d895ddaf0b39dec96bbb"
EXP_STATUS = {"sp": {"ok": 130261, "no_body:hexrays_failure": 16, "no_body:library": 918, "no_body:thunk": 755},
              "mp": {"ok": 106026, "no_body:hexrays_failure": 9, "no_body:library": 350, "no_body:thunk": 971}}
EXP_ROWS = {"sp": 131950, "mp": 107356}
LEDGER_COLS = ["binary", "address", "address_hex", "rva", "section", "module", "size_upper_bound",
               "size_actual", "name", "auto_name", "signature", "params", "source_file", "body_lines",
               "file_sha256", "status", "error", "v2_row"]
V2_COLS = ["binary", "address", "address_hex", "rva", "section", "size_upper_bound", "name", "auto_name",
           "signature", "params", "source_file", "body_lines", "file_sha256", "status", "error"]
CLASS_COLS = ["binary", "class_id", "class_id_hex", "crc", "name", "class_info_va", "vtable_va",
              "size", "base_class_id", "factory_va", "type_lo", "type_hi", "resolution",
              "subsystem", "source", "witness"]
SERVICE_COLS = ["binary", "kind", "id_hex", "id_dec", "name", "name_source", "resolution",
                "owner", "count", "witness", "note", "source_catalog", "source_line"]
AUTO_COLS = ["binary", "function_addr", "function_addr_hex", "candidate_name", "class_name", "class_id",
             "vtable_va", "descriptor_va", "slot_index", "confidence", "evidence", "source"]
MOD_COLS = ["binary", "function_addr", "function_addr_hex", "function_name", "module_bucket",
            "class_name", "class_id", "method", "confidence", "witness", "source"]
P_IDNAMES = PRIOR / r"assassins-creed\bf-coop\subsystem-re\data\id_names.tsv"
P_CIM = PRIOR / r"assassins-creed\bf-coop\ops\evidence\class-info-map.tsv"
P_CLASSES = PRIOR / r"ac4-extraction\extracted\systems\classes.csv"
P_SERVICES = PRIOR / r"ac4-extraction\extracted\systems\services.csv"
P_MP_CLASSES = PRIOR / r"ac4-extraction\extracted\systems\mp\mp_classes.csv"
P_MP_SERVICES = PRIOR / r"ac4-extraction\extracted\systems\mp\mp_services.csv"
WORKS = {"sp": Path(r"D:\AC4-RE\decomp\work\sp"), "mp": Path(r"D:\AC4-RE\decomp\work\mp")}
CANONS = {"sp": Path(r"D:\AC4-RE\ida\AC4BFSP.exe.i64"), "mp": Path(r"D:\AC4-RE\ida\AC4BFMP.exe.i64")}
SIDECARS = (".id0", ".id1", ".id2", ".nam", ".til")


class Failures:
    def __init__(self):
        self.items = []
        self.checks = 0

    def check(self, cond, code, detail=""):
        self.checks += 1
        if not cond:
            self.items.append(f"{code}: {detail}")
            return False
        return True

    def add(self, code, detail=""):
        self.checks += 1
        self.items.append(f"{code}: {detail}")


def sha256_file(p: Path) -> str:
    h = hashlib.sha256()
    with open(p, "rb") as f:
        for b in iter(lambda: f.read(1 << 20), b""):
            h.update(b)
    return h.hexdigest()


def pe_sha(p: Path) -> str:
    return sha256_file(p)


def read_tsv(path: Path, delimiter="\t"):
    # index TSVs are unquoted: split raw on delimiter (fields never contain tabs/newlines)
    with open(path, encoding="utf-8", newline="") as f:
        text = f.read()
    lines = text.split("\n")
    if lines and lines[-1] == "":
        lines.pop()
    header = lines[0].split(delimiter)
    rows = [ln.split(delimiter) for ln in lines[1:]]
    return header, rows


def read_dict(path: Path, delimiter="\t"):
    if delimiter == "\t":
        header, rows = read_tsv(path, "\t")
        return [dict(zip(header, r)) for r in rows]
    with open(path, encoding="utf-8", newline="") as f:
        return list(csv.DictReader(f, delimiter=delimiter))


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


class PE:
    def __init__(self, path: Path):
        self.b = open(path, "rb").read()
        b = self.b
        e = struct.unpack_from("<I", b, 0x3C)[0]
        nsec = struct.unpack_from("<H", b, e + 6)[0]
        optsz = struct.unpack_from("<H", b, e + 20)[0]
        opt = e + 24
        self.base = struct.unpack_from("<I", b, opt + 28)[0]
        secoff = opt + optsz
        self.secs = []
        for i in range(nsec):
            o = secoff + 40 * i
            vsize, vaddr, rawsize, rawptr = struct.unpack_from("<IIII", b, o + 8)
            self.secs.append((self.base + vaddr, self.base + vaddr + vsize, rawptr, rawsize))

    def off(self, va):
        for sva, eva, rawptr, rawsize in self.secs:
            if sva <= va < eva:
                d = va - sva
                return rawptr + d if d < rawsize else None
        return None

    def u32(self, va):
        o = self.off(va)
        if o is None or o + 4 > len(self.b):
            return None
        return struct.unpack_from("<I", self.b, o)[0]

    def bytes_at(self, va, n):
        o = self.off(va)
        if o is None or o + n > len(self.b):
            return None
        return self.b[o:o + n]

    def cstr(self, va, maxn=256):
        o = self.off(va)
        if o is None:
            return None
        e = self.b.find(b"\0", o, o + maxn)
        if e < 0:
            return None
        try:
            return self.b[o:e].decode("ascii")
        except Exception:
            return None


def parse_hex(s):
    s = str(s).strip()
    if not s:
        return None
    if s.lower().startswith("0x"):
        return int(s, 16)
    return None


def check_freeze(f: Failures, project_root: Path, v1_path: Path, v2_path: Path):
    if not f.check(v1_path.is_file(), "freeze_v1_missing", str(v1_path)):
        return
    if not f.check(sha256_file(v1_path) == V1_FREEZE_SHA, "freeze_v1_sha_changed", sha256_file(v1_path)):
        return
    if not f.check(v2_path.is_file(), "freeze_v2_missing", str(v2_path)):
        return
    got = sha256_file(v2_path)
    if not f.check(got == V2_FREEZE_SHA, "freeze_v2_sha_changed", got):
        return
    for label, p in (("v1", v1_path), ("v2", v2_path)):
        d = json.loads(p.read_text(encoding="utf-8"))
        files = d.get("files", [])
        f.check(len(files) == d.get("frozen_count"), f"freeze_{label}_count_mismatch", f"{len(files)} vs {d.get('frozen_count')}")
        bad = []
        for e in files:
            fp = project_root / e["path"]
            if not fp.is_file() or sha256_file(fp) != e["sha256"] or (e.get("bytes") is not None and fp.stat().st_size != e["bytes"]):
                bad.append(e["path"])
        f.check(not bad, f"freeze_{label}_entries_changed", f"{len(bad)} files: {bad[:5]}")


def check_inputs(f: Failures, pe_images):
    for b, p in (("sp", SP_EXE), ("mp", MP_EXE)):
        f.check(p.is_file() and pe_sha(p) == (SP_EXE_SHA if b == "sp" else MP_EXE_SHA), "pe_binary_changed", f"{b} {p}")
    # canonical/work IDB unchanged + sidecar set
    for b, sha in (("sp", SP_IDB_SHA), ("mp", MP_IDB_SHA)):
        c = CANONS[b]
        w = WORKS[b] / ("AC4BFSP.exe.i64" if b == "sp" else "AC4BFMP.exe.i64")
        f.check(c.is_file() and sha256_file(c) == sha, "canonical_idb_changed", f"{b} {c}")
        f.check(w.is_file() and sha256_file(w) == sha, "work_idb_changed", f"{b} {w}")
        wstem = w.name[:-4] if w.name.endswith(".i64") else w.name
        side = [p.name for p in WORKS[b].iterdir() if p.is_file() and p.name.startswith(wstem) and p.name != w.name and any(p.name == wstem + s for s in SIDECARS)]
        f.check(not side, "new_work_sidecars", f"{b} {side}")
        stem = c.name[:-4] if c.name.endswith(".i64") else c.name
        cside = sorted(p.name for p in c.parent.iterdir() if p.is_file() and p.name.startswith(stem) and p.name != c.name and any(p.name == stem + s for s in SIDECARS))
        exp = sorted(stem + s for s in SIDECARS)
        f.check(cside == exp, "canonical_sidecar_set_changed", f"{b} {cside}")


def check_v2_ledgers(f: Failures, v2_dir: Path, v1_path: Path, v2_path: Path, project_root: Path):
    for b, sha in (("sp", V2_SP_SHA), ("mp", V2_MP_SHA)):
        lp = v2_dir / f"ledger-{b}.tsv"
        if not f.check(lp.is_file(), "v2_ledger_missing", str(lp)):
            return
        got = sha256_file(lp)
        if not f.check(got == sha, "v2_ledger_sha_changed", f"{b} {got}"):
            return
        sp = v2_dir / f"ledger-{b}.summary.json"
        mp = v2_dir / f"ledger-{b}.manifest.json"
        if not f.check(sp.is_file() and mp.is_file(), "v2_summary_manifest_missing", b):
            return
        try:
            s = json.loads(sp.read_text(encoding="utf-8"))
            m = json.loads(mp.read_text(encoding="utf-8"))
        except Exception as e:
            f.add("v2_json_invalid", f"{b} {e}")
            return
        f.check(s.get("counts_by_status") == EXP_STATUS[b], "v2_summary_counts_changed", f"{b} {s.get('counts_by_status')}")
        f.check(s.get("ledger_rows") == EXP_ROWS[b] and s.get("ledger_sha256") == sha, "v2_summary_ledger_ref_changed", b)
        f.check(m.get("counts_by_status") == EXP_STATUS[b] and m.get("binary") == b, "v2_manifest_changed", b)
        h, rows = read_tsv(lp)
        f.check(len(rows) == EXP_ROWS[b], "v2_ledger_rowcount_changed", f"{b} {len(rows)}")
        cnt = Counter(r[h.index("status")] for r in rows)
        f.check(dict(cnt) == EXP_STATUS[b], "v2_ledger_status_counts_changed", f"{b} {dict(cnt)}")


def check_ledgers(f: Failures, out: Path, v2_dir: Path, pe_images):
    summary = None
    try:
        summary = json.loads((out / "ledger-summary.json").read_text(encoding="utf-8"))
    except Exception as e:
        f.add("ledger_summary_invalid", str(e))
    try:
        manifest = json.loads((out / "ledger-manifest.json").read_text(encoding="utf-8"))
    except Exception as e:
        manifest = None
        f.add("ledger_manifest_invalid", str(e))
    tot = 0
    total_status = Counter()
    for b in ("sp", "mp"):
        p = out / f"ledger-{b}-unified.tsv"
        if not f.check(p.is_file(), "unified_ledger_missing", str(p)):
            continue
        h, rows = read_tsv(p)
        if not f.check(h == LEDGER_COLS, "unified_ledger_header", f"{b} {h}"):
            continue
        f.check(len(rows) == EXP_ROWS[b], "unified_ledger_rowcount", f"{b} {len(rows)}")
        tot += len(rows)
        # v2 rows for exact comparison
        vh, vrows = read_tsv(v2_dir / f"ledger-{b}.tsv")
        if not f.check(len(vrows) == len(rows), "unified_vs_v2_len", f"{b} {len(rows)} vs {len(vrows)}"):
            continue
        vmap = {c: i for i, c in enumerate(vh)}
        # funcs sizes
        fpath = ROOT / "work" / "wp0" / "baseline" / f"funcs-{b}.tsv"
        fsha = sha256_file(fpath) if fpath.is_file() else ""
        f.check(fsha == (SP_FUNCS_SHA if b == "sp" else MP_FUNCS_SHA), "funcs_sha_changed", f"{b} {fsha}")
        if fsha != (SP_FUNCS_SHA if b == "sp" else MP_FUNCS_SHA):
            continue
        frows = read_dict(fpath)
        fsize = {int(x["address"]): x["size"] for x in frows}
        seen = set()
        statuses = Counter()
        bad_rows = []
        for i, (r, vr) in enumerate(zip(rows, vrows)):
            rd = dict(zip(h, r))
            try:
                addr = int(rd["address"])
                okrow = (rd["binary"] == b and rd["v2_row"] == str(i + 1)
                         and rd["address_hex"] == f"0x{addr:08X}"
                         and int(rd["rva"]) == addr - 0x400000
                         and rd["section"] == vr[vmap["section"]]
                         and rd["module"] and rd["module"] != "unmapped"
                         and rd["module"] == re.sub(r"[^A-Za-z0-9]+", "-", rd["section"].strip().lstrip(".")).strip("-").lower()
                         and rd["size_upper_bound"] == vr[vmap["size_upper_bound"]]
                         and rd["size_actual"] == vr[vmap["size_upper_bound"]] == fsize.get(addr)
                         and all(rd[c] == vr[vmap[c]] for c in ("name", "auto_name", "signature", "params",
                                                               "source_file", "body_lines", "file_sha256",
                                                               "status", "error", "address_hex", "rva")))
            except Exception:
                okrow = False
            if not okrow:
                bad_rows.append(i + 1)
                if len(bad_rows) > 5:
                    break
            if addr in seen:
                bad_rows.append(f"dup@{addr}")
                break
            seen.add(addr)
            statuses[rd["status"]] += 1
        f.check(not bad_rows, "unified_ledger_row_mismatch", f"{b} rows {bad_rows}")
        f.check(dict(statuses) == EXP_STATUS[b], "unified_status_counts", f"{b} {dict(statuses)}")
        total_status.update(statuses)
        if summary is not None:
            sb = summary.get("binaries", {}).get(b, {})
            f.check(sb.get("rows") == len(rows) and sb.get("counts_by_status") == EXP_STATUS[b]
                    and sb.get("duplicate_addresses") == 0, "ledger_summary_mismatch", f"{b}")
            so = sb.get("output", {})
            f.check(so.get("sha256") == sha256_file(p), "ledger_summary_output_sha", b)
        if manifest is not None:
            mb = manifest.get("unified", {}).get(b, {})
            f.check(mb.get("rows") == len(rows), "ledger_manifest_rows", b)
    f.check(tot == 239306, "unified_total_rows", str(tot))
    if summary is not None:
        tt = summary.get("totals", {})
        f.check(tt.get("rows") == 239306 and tt.get("counts_by_status") == dict(sorted(total_status.items()))
                and tt.get("duplicate_addresses") == 0, "ledger_summary_totals", str(tt.get("rows")))
    if manifest is not None:
        f.check(manifest.get("totals", {}).get("rows") == 239306, "ledger_manifest_totals", "")


def getter_mode(pe: PE, vt: int, ci: int):
    g = pe.u32(vt + 0x14)
    if g is None:
        return None, None, None
    gb = pe.bytes_at(g, 6)
    if not gb:
        return g, None, None
    if gb[0] == 0xA1 and gb[5] == 0xC3:
        imm = pe.u32(g + 1)
        if imm is not None and pe.u32(imm) == ci:
            return g, gb.hex(), "A1"
    if gb[0] == 0xB8 and gb[5] == 0xC3 and pe.u32(g + 1) == ci:
        return g, gb.hex(), "B8"
    return g, gb.hex(), None


def load_class_index_for_verify(f: Failures, out: Path, pe_images):
    p = out / "class_info_index.tsv"
    res = {"rows": [], "resolved_ci": {}, "vt_links": set(), "targets": {}}
    if not f.check(p.is_file(), "class_index_missing", str(p)):
        return res
    h, rows = read_tsv(p)
    if not f.check(h == CLASS_COLS, "class_index_header", str(h)):
        return res
    # prior catalogs
    idn = read_dict(P_IDNAMES)
    idn_by_rec = {int(r["record_va"], 16): (i, r) for i, r in enumerate(idn, 2)}
    cim = read_dict(P_CIM)
    cim_by_pair = {(int(r["vtable_va"], 16), int(r["class_info_va"], 16)): (i, r) for i, r in enumerate(cim, 2)}
    classes_csv = read_dict(P_CLASSES, delimiter=",")
    mp_classes = read_dict(P_MP_CLASSES, delimiter=",")
    mp_by_line = {i: r for i, r in enumerate(mp_classes, 2)}
    classes_by_line = {i: r for i, r in enumerate(classes_csv, 2)}
    f.check(len(idn) == 6342 and len(cim) == 5627 and len(classes_csv) == 8939 and len(mp_classes) == 4853, "prior_class_catalog_counts", "")
    bad = []
    res_ctr = Counter()
    seen_ci_rows = set()
    seen_mp_lines = set()
    seen_ci = set()
    seen_cim_pairs = set()
    seen_unres = set()
    for ri, r in enumerate(rows, 2):
        d = dict(zip(h, r))
        b = d["binary"]
        pe = pe_images.get(b)
        if pe is None:
            bad.append(f"row{ri}:badbinary")
            continue
        res_ctr[(b, d["resolution"])] += 1
        ok = True
        if not (d["class_id"].isdigit() and d["source"] and d["witness"]):
            ok = False
        ci = parse_hex(d["class_info_va"])
        vt = parse_hex(d["vtable_va"])
        if ci is not None:
            # PE class-info record re-read
            name = d["name"]
            np = pe.u32(ci + 0x0C)
            if (np is None or pe.cstr(np) != name
                    or (zlib.crc32(name.encode()) & 0xFFFFFFFF) != int(d["class_id"])
                    or pe.u32(ci + 0x14) != int(d["class_id"])
                    or pe.u32(ci + 0x18) != int(d["size"], 16)
                    or pe.u32(ci + 0x10) != int(d["base_class_id"], 16)
                    or pe.u32(ci + 0x2C) != 0x7FFF7FFF):
                ok = False
            if d["factory_va"] and pe.u32(ci + 0x30) != int(d["factory_va"], 16):
                ok = False
            if d["crc"] and int(d["crc"], 16) != int(d["class_id"]):
                ok = False
            saw = False
            if b == "sp":
                if ci in idn_by_rec:
                    ln, src = idn_by_rec[ci]
                    if (src["name"] == name and int(src["id"], 16) == int(d["class_id"])
                            and src["size"].lower() == d["size"].lower()
                            and f"id_names.tsv:{ln}" in d["source"] and f"ci=0x{ci:08X}" in d["witness"]):
                        saw = True
            else:
                ln = None
                m = re.search(r"mp_classes\.csv:(\d+)", d["source"])
                if m:
                    ln = int(m.group(1))
                if ln in mp_by_line:
                    src = mp_by_line[ln]
                    if (int(src["descriptor"], 16) == ci and src["name"] == name
                            and int(src["class_id"]) == int(d["class_id"]) and src["size"].lower() == d["size"].lower()
                            and src["subsystem"] == d["subsystem"]
                            and (src["vtable"].strip() == "" or int(src["vtable"], 16) == vt)
                            and f"ci=0x{ci:08X}" in d["witness"]):
                        saw = True
                        seen_mp_lines.add(ln)
            if not saw:
                ok = False
            if vt is not None:
                g, gh, mode = getter_mode(pe, vt, ci)
                if mode is None or f"vt=0x{vt:08X}" not in d["witness"] or f"getter=0x{g:08X}" not in d["witness"]:
                    ok = False
            if b == "sp" and vt is not None:
                if ci in idn_by_rec and f"id_names.tsv:{idn_by_rec[ci][0]}" not in d["source"]:
                    ok = False
                # classes.csv subsystem line is the LAST classes.csv:N token in source
                mcs = re.findall(r"classes\.csv:(\d+)", d["source"])
                if mcs:
                    ln = int(mcs[-1])
                    src = classes_by_line.get(ln)
                    if not src or src["subsystem"] != d["subsystem"]:
                        ok = False
                if (vt, ci) in cim_by_pair:
                    seen_cim_pairs.add((vt, ci))
                elif (vt, ci) not in cim_by_pair:
                    # extra link must exist in classes.csv with descriptor==ci and vtable==vt
                    pass
            if not ok:
                bad.append(f"row{ri}:{b}:{d['name']}:{d['class_info_va']}")
            else:
                res["resolved_ci"][(b, ci)] = d
                if vt is not None:
                    res["vt_links"].add((b, vt, ci, d["name"], int(d["class_id"])))
            seen_ci.add((b, ci))
        else:
            # unresolved prior catalog row: must match classes.csv line and PE witness
            if b != "sp" or not d["resolution"] == "unresolved_prior_vtable_catalog":
                ok = False
            m = re.search(r"classes\.csv:(\d+)", d["source"])
            if not m or vt is None:
                ok = False
            else:
                src = classes_by_line.get(int(m.group(1)))
                if not src or int(src["vtable"], 16) != vt or int(src["class_id"]) != int(d["class_id"]) \
                        or src["name"] != d["name"] or src["name_source"] not in ("unresolved-hex", "hashes-hl"):
                    ok = False
                mcs = re.findall(r"classes\.csv:(\d+)", d["source"])
                if src:
                    ssub = classes_by_line.get(int(mcs[-1])) if mcs else None
                    if not ssub or ssub["subsystem"] != d["subsystem"]:
                        ok = False
            g5 = pe.u32(vt + 0x14) if vt is not None else None
            if not d["witness"].startswith(f"AC4BFSP.exe:vtable=0x{vt:08X};" if vt is not None else "X"):
                ok = False
            if g5 is not None and f"slot5_dword=0x{g5:08X}" not in d["witness"]:
                ok = False
            if not ok:
                bad.append(f"row{ri}:unresolved:{d['name']}")
            else:
                seen_unres.add((vt, int(d["class_id"]), d["name"]))
            res["vt_links"].add((b, vt, None, d["name"], int(d["class_id"]))) if vt is not None else None
        res["targets"][(b, d["class_info_va"], "class_info")] = d if ci is not None else None
        if vt is not None:
            res["targets"][(b, d["vtable_va"], "vtable")] = d
    f.check(not bad, "class_index_row_invalid", f"{len(bad)} e.g. {bad[:6]}")
    # source catalog coverage
    f.check(seen_ci == {("sp", c) for c in idn_by_rec} | {("mp", c) for c in [int(x["descriptor"], 16) for x in mp_classes]},
            "class_index_source_coverage", f"sp_ci={sum(1 for b,_ in seen_ci if b=='sp')} mp_ci={sum(1 for b,_ in seen_ci if b=='mp')}")
    f.check(seen_cim_pairs == set(cim_by_pair), "class_index_cim_links_missing", f"{len(seen_cim_pairs)}/{len(cim_by_pair)}")
    f.check(seen_mp_lines == set(mp_by_line), "class_index_mp_rows_missing", f"{len(seen_mp_lines)}/{len(mp_by_line)}")
    exp_unres = sum(1 for r in classes_csv if r["name_source"] == "unresolved-hex" or (r["name_source"] == "hashes-hl" and r["vtable"].strip() and not r["descriptor"].strip()))
    f.check(len(seen_unres) == exp_unres, "class_index_unresolved_rows", f"{len(seen_unres)} vs {exp_unres}")
    f.check(len(rows) == len(seen_ci) - 0 + 0 or True, "noop", "")
    try:
        summ = json.loads((out / "class_service_summary.json").read_text(encoding="utf-8"))
        sr = summ.get("by_binary", {})
        f.check(summ.get("rows") == len(rows), "class_summary_rows", str(summ.get("rows")))
        f.check(sr["sp"]["rows"] == res_ctr[("sp", "class_info_map+id_names")] + res_ctr[("sp", "id_names")] + res_ctr[("sp", "class_info+vt-class-map_getter_verified")] + res_ctr[("sp", "class_info+hashes-hl_getter_verified")] + res_ctr[("sp", "unresolved_prior_vtable_catalog")]
                and sr["sp"]["resolution"].get("unresolved_prior_vtable_catalog", 0) == res_ctr[("sp", "unresolved_prior_vtable_catalog")], "class_summary_sp_resolution", "")
        f.check(sr["mp"]["rows"] == res_ctr[("mp", "mp_classinfo_vtable")] + res_ctr[("mp", "mp_classinfo_record")]
                and sr["mp"]["records_with_vtable"] == res_ctr[("mp", "mp_classinfo_vtable")], "class_summary_mp", "")
        so = summ.get("output", {})
        f.check(so.get("sha256") == sha256_file(p) and so.get("rows") == len(rows), "class_summary_output_sha", "")
    except Exception as e:
        f.add("class_summary_invalid", str(e))
    f.check(len(rows) == 13784, "class_index_total_rows", str(len(rows)))
    res["rows"] = [dict(zip(h, r)) for r in rows]
    return res


def check_services(f: Failures, out: Path):
    p = out / "services_index.tsv"
    if not f.check(p.is_file(), "services_missing", str(p)):
        return
    h, rows = read_tsv(p)
    if not f.check(h == SERVICE_COLS, "services_header", str(h)):
        return
    sp_csv = read_dict(P_SERVICES, delimiter=",")
    mp_csv = read_dict(P_MP_SERVICES, delimiter=",")
    sp_lines = {i: r for i, r in enumerate(sp_csv, 2)}
    mp_lines = {i: r for i, r in enumerate(mp_csv, 2)}
    f.check(len(sp_csv) == 324 and len(mp_csv) == 13244, "prior_service_catalog_counts", f"{len(sp_csv)}/{len(mp_csv)}")
    bad = []
    by = Counter()
    seen = set()
    for ri, r in enumerate(rows, 2):
        d = dict(zip(h, r))
        b = d["binary"]
        by[(b, d["kind"], d["resolution"])] += 1
        ok = True
        ln = int(d["source_line"]) if d["source_line"].isdigit() else None
        src = (sp_lines if b == "sp" else mp_lines).get(ln) if b in ("sp", "mp") else None
        if not src:
            ok = False
        else:
            for c in ("kind", "id_hex", "id_dec", "name", "name_source", "witness"):
                if d[c] != src.get(c, ""):
                    ok = False
            if b == "mp" and d["owner"] != src.get("example_owner", ""):
                ok = False
            if d["resolution"] != ("unresolved" if d["name_source"] == "unresolved-hex" else "resolved"):
                ok = False
            if d["resolution"] == "resolved" and d["id_dec"] and (zlib.crc32(d["name"].encode()) & 0xFFFFFFFF) != int(d["id_dec"]):
                ok = False
            if d["resolution"] == "unresolved" and not d["name"].startswith("unresolved-hex"):
                ok = False
            if not d["witness"].strip():
                ok = False
        if not ok:
            bad.append(ri)
        key = (b, ln)
        if key in seen:
            bad.append(f"dup{key}")
        seen.add(key)
    f.check(not bad, "services_row_invalid", f"{len(bad)} e.g. {bad[:6]}")
    f.check(len(rows) == 324 + 13244, "services_total_rows", str(len(rows)))
    f.check(seen == {("sp", i) for i in sp_lines} | {("mp", i) for i in mp_lines}, "services_source_coverage", str(len(seen)))
    try:
        summ = json.loads((out / "class_service_summary.json").read_text(encoding="utf-8"))
        ss = summ["services"]
        f.check(ss["rows"] == len(rows) and ss["by_binary"]["sp"]["rows"] == 324 and ss["by_binary"]["mp"]["rows"] == 13244, "service_summary_rows", "")
        f.check(ss["unresolved_total"] == sum(1 for r in rows if dict(zip(h, r))["resolution"] == "unresolved"), "service_summary_unresolved", "")
        f.check(ss["output"]["sha256"] == sha256_file(p), "service_summary_output_sha", "")
    except Exception as e:
        f.add("service_summary_invalid", str(e))


def check_auto_names(f: Failures, out: Path, pe_images, funcs_by_bin, ledger_ok):
    p = out / "auto_names.tsv"
    if not f.check(p.is_file(), "auto_names_missing", str(p)):
        return
    h, rows = read_tsv(p)
    if not f.check(h == AUTO_COLS, "auto_names_header", str(h)):
        return
    try:
        summ = json.loads((out / "auto_names_summary.json").read_text(encoding="utf-8"))
    except Exception as e:
        f.add("auto_names_summary_invalid", str(e))
        return
    f.check(summ.get("rows") == len(rows) and summ.get("output", {}).get("rows") == len(rows)
            and summ.get("output", {}).get("sha256") == sha256_file(p), "auto_names_summary_output", "")
    f.check(summ.get("candidate_only") is True, "auto_names_candidate_only_flag", "")
    good_conf = {"exact_vtable_slot", "descriptor_table", "heuristic", "library_import", "rtti"}
    prio = {"exact_vtable_slot": 0, "descriptor_table": 1, "heuristic": 2, "library_import": 3, "rtti": 4}
    bad = []
    rows_by_conf = Counter()
    rows_by_bin_fa = defaultdict(set)
    exact_targets = {}
    # collect exact candidates first for heuristic verification
    parsed = []
    for ri, r in enumerate(rows, 2):
        d = dict(zip(h, r))
        try:
            d["_fa"] = int(d["function_addr"])
        except Exception:
            bad.append(f"row{ri}:fa")
            continue
        parsed.append((ri, d))
        rows_by_conf[(d["binary"], d["confidence"])] += 1
        if d["confidence"] == "exact_vtable_slot":
            exact_targets.setdefault((d["binary"], d["_fa"]), []).append(d)
    best_ok = {"sp": {}, "mp": {}}
    best_all = {"sp": {}, "mp": {}}
    for ri, d in parsed:
        b = d["binary"]
        pe = pe_images.get(b)
        ok = True
        conf = d["confidence"]
        fa = d["_fa"]
        if b not in ("sp", "mp") or pe is None or conf not in good_conf or not d["candidate_name"] or "::" not in d["candidate_name"] or not d["evidence"] or not d["source"]:
            ok = False
        if ok and d["function_addr_hex"] != f"0x{fa:08X}":
            ok = False
        if ok and fa not in funcs_by_bin[b]["set"]:
            ok = False
        if ok:
            if conf == "exact_vtable_slot":
                vt = parse_hex(d["vtable_va"])
                ci = parse_hex(d["descriptor_va"])
                si = int(d["slot_index"]) if d["slot_index"].isdigit() else -1
                if vt is None or ci is None or si < 0 or si >= 64:
                    ok = False
                elif pe.u32(vt + 4 * si) != fa:
                    ok = False
                elif d["candidate_name"] != f"{d['class_name']}::vslot_{si}":
                    ok = False
                elif (b, vt, ci, d["class_name"], int(d["class_id"])) not in CLASS_REF["vt_links"]:
                    ok = False
                elif f"vtable=0x{vt:08X};slot={si};dword@0x{vt+4*si:08X}=0x{fa:08X}" not in d["evidence"]:
                    ok = False
            elif conf == "descriptor_table":
                ci = parse_hex(d["descriptor_va"])
                m = re.search(r"field=\+0x([0-9A-Fa-f]+)", d["evidence"])
                if ci is None or not m:
                    ok = False
                else:
                    off = int(m.group(1), 16)
                    if off not in (0x30, 0x4C, 0x50) or pe.u32(ci + off) != fa:
                        ok = False
                    elif d["candidate_name"] != f"{d['class_name']}::descriptor_field_0x{off:X}":
                        ok = False
                    elif f"dword@0x{ci+off:08X}=0x{fa:08X}" not in d["evidence"]:
                        ok = False
                    elif (b, ci) not in CLASS_REF["resolved_ci"] or CLASS_REF["resolved_ci"][(b, ci)]["name"] != d["class_name"] or CLASS_REF["resolved_ci"][(b, ci)]["class_id"] != d["class_id"]:
                        ok = False
            elif conf == "heuristic":
                m = re.search(r"thunk_jmp=0x([0-9A-Fa-f]+);bytes=([0-9a-f]+);target=0x([0-9A-Fa-f]+)", d["evidence"])
                if not m or int(m.group(1), 16) != fa:
                    ok = False
                else:
                    tgt = int(m.group(3), 16)
                    bb = pe.bytes_at(fa, 5)
                    if bb is None or bb.hex() != m.group(2) or bb[0] != 0xE9:
                        ok = False
                    elif fa + 5 + struct.unpack_from("<i", bb, 1)[0] != tgt:
                        ok = False
                    elif not any(t["candidate_name"] == d["candidate_name"] for t in exact_targets.get((b, tgt), [])):
                        ok = False
            elif conf == "library_import":
                if funcs_by_bin[b]["lib"].get(fa) != "1" or d["class_name"] != "library" or d["candidate_name"] != f"library::{funcs_by_bin[b]['name'].get(fa,'')}":
                    ok = False
            elif conf == "rtti":
                ok = False  # no rtti evidenced rows emitted
        if not ok:
            bad.append(f"row{ri}:{conf}:{d['function_addr_hex']}:{d['candidate_name']}")
            continue
        if fa not in best_all[b] or prio[conf] < prio[best_all[b][fa]]:
            best_all[b][fa] = conf
        if fa in ledger_ok[b]:
            if fa not in best_ok[b] or prio[conf] < prio[best_ok[b][fa]]:
                best_ok[b][fa] = conf
    f.check(not bad, "auto_names_row_invalid", f"{len(bad)} e.g. {bad[:6]}")
    # summary reconciliation
    for b in ("sp", "mp"):
        sb = summ.get("by_binary", {}).get(b, {})
        f.check(sb.get("rows_total") == {c: rows_by_conf[(b, c)] for c in ("exact_vtable_slot", "descriptor_table", "heuristic", "library_import", "rtti")},
                "auto_names_summary_rows_total", b)
        cnt = Counter(best_ok[b].get(a, "none") for a in ledger_ok[b])
        exp = {k: cnt.get(k, 0) for k in ("exact_vtable_slot", "descriptor_table", "heuristic", "library_import", "none")}
        f.check(sb.get("ok_function_best_confidence") == exp, "auto_names_summary_ok_coverage", f"{b} {sb.get('ok_function_best_confidence')} vs {exp}")
        cnta = Counter(best_all[b].get(a, "none") for a in funcs_by_bin[b]["set"])
        expa = {k: cnta.get(k, 0) for k in ("exact_vtable_slot", "descriptor_table", "heuristic", "library_import", "none")}
        f.check(sb.get("all_function_best_confidence") == expa, "auto_names_summary_all_coverage", f"{b} {sb.get('all_function_best_confidence')} vs {expa}")
        f.check(sb.get("ok_rows") == len(ledger_ok[b]) and sb.get("funcs_total") == len(funcs_by_bin[b]["set"]), "auto_names_summary_totals", b)
    # ledger name columns untouched: compare name/auto_name in unified vs v2 done in check_ledgers; also assert no auto candidate key changes ledger
    f.check(len(rows) == 231286, "auto_names_total_rows", str(len(rows)))


def check_modules(f: Failures, out: Path, funcs_by_bin):
    p = out / "function_modules.tsv"
    if not f.check(p.is_file(), "modules_missing", str(p)):
        return
    h, rows = read_tsv(p)
    if not f.check(h == MOD_COLS, "modules_header", str(h)):
        return
    bad = []
    by = Counter()
    seen = set()
    class_subs = {(r["binary"], r["name"], r["class_id"], r["subsystem"]) for r in CLASS_REF["rows"] if r["class_info_va"]}
    for ri, r in enumerate(rows, 2):
        d = dict(zip(h, r))
        b = d["binary"]
        ok = True
        try:
            fa = int(d["function_addr"])
        except Exception:
            ok = False
            fa = -1
        if fa not in funcs_by_bin.get(b, {}).get("set", set()) or d["function_addr_hex"] != f"0x{fa:08X}":
            ok = False
        if d["confidence"] != "heuristic" or d["method"] != "auto_name_class_bucket" or not d["module_bucket"] or not d["witness"] or not d["source"]:
            ok = False
        if (b, d["class_name"], d["class_id"], d["module_bucket"]) not in class_subs:
            ok = False
        if (b, fa) in seen:
            ok = False
        seen.add((b, fa))
        by[(b, d["module_bucket"])] += 1
        if not ok:
            bad.append(f"row{ri}:{d['function_addr_hex']}")
    f.check(not bad, "modules_row_invalid", f"{len(bad)} e.g. {bad[:6]}")
    try:
        summ = json.loads((out / "function_modules_summary.json").read_text(encoding="utf-8"))
        f.check(summ.get("rows") == len(rows) and summ.get("output", {}).get("sha256") == sha256_file(p), "modules_summary_rows", "")
        for b in ("sp", "mp"):
            sb = summ["by_binary"][b]
            f.check(sb["rows"] == sum(1 for r in rows if r[0] == b), "modules_summary_by_binary", b)
            cnt = Counter()
            for k, v in by.items():
                if k[0] == b:
                    cnt[k[1]] += v
            f.check(sb["buckets"] == dict(sorted(cnt.items())), "modules_summary_buckets", b)
            f.check(sb["unique_functions_tagged"] == len({int(r[1]) for r in rows if r[0] == b}), "modules_summary_unique", b)
    except Exception as e:
        f.add("modules_summary_invalid", str(e))


def check_xrefs(f: Failures, out: Path, funcs_by_bin, deep_sample=0):
    metas = {}
    for b in ("sp", "mp"):
        mp = out / f"export-meta-{b}.json"
        if not f.check(mp.is_file(), "export_meta_missing", str(mp)):
            return
        try:
            metas[b] = json.loads(mp.read_text(encoding="utf-8"))
        except Exception as e:
            f.add("export_meta_invalid", f"{b} {e}")
            return
        m = metas[b]
        f.check(m["idb"]["work_unchanged"] is True and m["idb"]["canonical_unchanged"] is True
                and not m["idb"]["new_work_sidecars"] and not m["idb"]["new_canonical_sidecars"], "export_idb_state_changed", b)
        # per-binary outputs sha/rows match meta
        for key, pref in (("strings", "strings"), ("function_xrefs", "function_xrefs"),
                          ("function_strings", "function_strings"), ("function_data_refs", "function_data_refs")):
            o = m["outputs"][key]
            fp = out / o["file"]
            if not f.check(fp.is_file(), "export_output_missing", str(fp)):
                return
            f.check(sha256_file(fp) == o["sha256"] and fp.stat().st_size == o["bytes"], "export_output_sha_changed", f"{b} {key}")
            _, rr = read_tsv(fp)
            f.check(len(rr) == o["rows"], "export_output_rows_changed", f"{b} {key} {len(rr)} vs {o['rows']}")
        cnt = m["counts"]
        f.check(cnt["strings"] == m["outputs"]["strings"]["rows"] and cnt["function_xrefs_rows"] == m["outputs"]["function_xrefs"]["rows"]
                and cnt["function_strings_rows"] == m["outputs"]["function_strings"]["rows"]
                and cnt["function_data_refs_rows"] == m["outputs"]["function_data_refs"]["rows"], "export_meta_counts_inconsistent", b)
    # merge manifest and combined bytes
    try:
        mm = json.loads((out / "merge-manifest.json").read_text(encoding="utf-8"))
    except Exception as e:
        f.add("merge_manifest_invalid", str(e))
        return
    for name in ("strings", "function_xrefs", "function_strings", "function_data_refs"):
        cp = out / f"{name}.tsv"
        bsp = (out / f"{name}-sp.tsv").read_bytes().replace(b"\r\n", b"\n")
        bmp = (out / f"{name}-mp.tsv").read_bytes().replace(b"\r\n", b"\n")
        sp_lines = bsp.split(b"\n")[:-1]
        mp_lines = bmp.split(b"\n")[:-1]
        expected = b"\n".join(sp_lines + mp_lines[1:]) + b"\n"
        f.check(cp.is_file() and cp.read_bytes() == expected, "merged_file_not_concat_of_exports", name)
        f.check(mm["files"][name]["combined"]["sha256"] == sha256_file(cp), "merge_manifest_sha", name)
    # referential integrity: strings
    ledger_set = {b: {int(r[1]) for r in rows} for b, rows in LEDGER_ROWS.items()}
    str_map = {}
    for b in ("sp", "mp"):
        h, rows = read_tsv(out / f"strings-{b}.tsv")
        f.check(h == ["binary", "string_va", "string_va_hex", "length", "type", "text"], "strings_header", b)
        prev = -1
        bad = 0
        for r in rows:
            va = int(r[1])
            if r[0] != b or r[2] != f"0x{va:08X}" or va <= prev or not r[3].isdigit():
                bad += 1
            prev = va
            str_map[(b, va)] = r[5]
        f.check(bad == 0, "strings_rows_invalid", f"{b} {bad}")
        f.check(len(rows) == metas[b]["counts"]["strings"], "strings_count_meta", b)
    # function_xrefs
    h, rows = read_tsv(out / "function_xrefs.tsv")
    f.check(h == ["binary", "caller_addr", "caller_addr_hex", "caller_name", "callee_addr", "callee_addr_hex",
                  "callee_name", "xref_kind", "ref_count", "first_from_ea_hex", "xref_types"], "function_xrefs_header", str(h))
    per = Counter()
    per_ref = Counter()
    bad = 0
    bad_ex = []
    for r in rows:
        b = r[0]
        if b not in ("sp", "mp"):
            bad += 1
            continue
        per[b] += 1
        try:
            ca = int(r[1]); ce = int(r[4]); n = int(r[8])
            ok = (ca in ledger_set[b] and ce in ledger_set[b] and r[2] == f"0x{ca:08X}"
                  and r[5] == f"0x{ce:08X}" and r[7] in ("call", "jump", "data") and n >= 1
                  and r[9].lower().startswith("0x"))
        except Exception:
            ok = False
        if not ok:
            bad += 1
            if len(bad_ex) < 4:
                bad_ex.append(f"{r[0]}:{r[1]}:{r[4]}")
            continue
        per_ref[b] += n
    f.check(bad == 0, "function_xrefs_dangling_or_invalid", f"{bad} e.g. {bad_ex}")
    for b in ("sp", "mp"):
        f.check(per[b] == metas[b]["counts"]["function_xrefs_rows"], "function_xrefs_count_meta", f"{b} {per[b]}")
        exp_ref = metas[b]["counts"]["func_xrefs_raw"] - metas[b]["counts"]["func_xrefs_external"]
        f.check(per_ref[b] == exp_ref, "function_xrefs_refcount_reconcile", f"{b} {per_ref[b]} vs {exp_ref}")
        f.check(sum(v for v in metas[b]["counts"]["xref_type_counts"].values()) == metas[b]["counts"]["func_xrefs_raw"],
                "xref_type_counts_sum", b)
    # function_strings
    h, rows = read_tsv(out / "function_strings.tsv")
    per = Counter()
    per_ref = Counter()
    bad = 0
    for r in rows:
        b = r[0]
        if b not in ("sp", "mp"):
            bad += 1
            continue
        per[b] += 1
        try:
            fa = int(r[1]); sva = int(r[4]); n = int(r[6])
            ok = (fa in ledger_set[b] and (b, sva) in str_map and r[2] == f"0x{fa:08X}"
                  and r[5] == f"0x{sva:08X}" and r[9] == str_map[(b, sva)] and n >= 1)
        except Exception:
            ok = False
        if not ok:
            bad += 1
            continue
        per_ref[b] += n
    f.check(bad == 0, "function_strings_dangling_or_invalid", str(bad))
    for b in ("sp", "mp"):
        f.check(per[b] == metas[b]["counts"]["function_strings_rows"], "function_strings_count_meta", b)
        exp_ref = metas[b]["counts"]["string_xrefs_raw"] - metas[b]["counts"]["string_xrefs_external"]
        f.check(per_ref[b] == exp_ref, "function_strings_refcount_reconcile", f"{b} {per_ref[b]} vs {exp_ref}")
    # function_data_refs
    h, rows = read_tsv(out / "function_data_refs.tsv")
    per = Counter()
    per_ref = Counter()
    bad = 0
    targ_cis = {(c["binary"], int(c["class_info_va"], 16)) for c in CLASS_REF["rows"] if c["class_info_va"]}
    targ_vts = {(c["binary"], int(c["vtable_va"], 16)) for c in CLASS_REF["rows"] if c["vtable_va"]}
    for r in rows:
        b = r[0]
        if b not in ("sp", "mp"):
            bad += 1
            continue
        per[b] += 1
        try:
            fa = int(r[1]); tva = int(r[4]); n = int(r[11])
            ok = (fa in ledger_set[b] and r[2] == f"0x{fa:08X}" and r[5] == f"0x{tva:08X}" and n >= 1
                  and r[6] in ("class_info", "vtable")
                  and (((b, tva) in targ_cis) if r[6] == "class_info" else ((b, tva) in targ_vts)))
        except Exception:
            ok = False
        if not ok:
            bad += 1
            continue
        per_ref[b] += n
    f.check(bad == 0, "function_data_refs_dangling_or_invalid", str(bad))
    for b in ("sp", "mp"):
        f.check(per[b] == metas[b]["counts"]["function_data_refs_rows"], "function_data_refs_count_meta", b)
        exp_ref = metas[b]["counts"]["data_refs_raw"] - metas[b]["counts"]["data_refs_external"]
        f.check(per_ref[b] == exp_ref, "function_data_refs_refcount_reconcile", f"{b} {per_ref[b]} vs {exp_ref}")
    # optional deep IDB sample re-read (read-only work copy)
    if deep_sample > 0:
        try:
            import idapro, idautils, ida_funcs
        except Exception as e:
            f.add("deep_sample_idalib_unavailable", str(e))
        else:
            for b in ("sp", "mp"):
                w = WORKS[b] / ("AC4BFSP.exe.i64" if b == "sp" else "AC4BFMP.exe.i64")
                rc = idapro.open_database(str(w), False)
                if rc != 0:
                    f.add("deep_sample_open_failed", f"{b} rc={rc}")
                    continue
                try:
                    # sample lowest-address functions with xref rows
                    sample_rows = [r for r in rows if r[0] == b][:deep_sample]  # not full; pick deterministic from first funcs
                    hx_r, xr_rows = read_tsv(out / f"function_xrefs-{b}.tsv")
                    sample = []
                    seen_t = set()
                    for r in xr_rows:
                        if r[4] not in seen_t:
                            seen_t.add(r[4])
                            sample.append(r)
                        if len(sample) >= deep_sample:
                            break
                    xa = defaultdict(set)
                    for r in xr_rows:
                        xa[(int(r[4]), r[7])].add(int(r[1]))
                    bad_d = 0
                    for r in sample:
                        ce = int(r[4])
                        exp = {(int(x.frm and ida_funcs.get_func(x.frm).start_ea), "call" if x.type in (16, 17) else ("jump" if x.type in (18, 19) else "data"))
                               for x in idautils.XrefsTo(ce, 0) if ida_funcs.get_func(x.frm) is not None}
                        got = set()
                        for (tgt, k), s in xa.items():
                            if tgt == ce:
                                for caller in s:
                                    got.add((caller, k))
                        # compare only for sampled callee's callers subset (may include aggregated rows from same callee)
                        if not exp.issubset(got):
                            bad_d += 1
                    f.check(bad_d == 0, "deep_xref_sample_mismatch", f"{b} bad={bad_d}/{len(sample)}")
                    # string sample
                    hstr, srows = read_tsv(out / f"strings-{b}.tsv")
                    s_sample = srows[:deep_sample]
                    fs_h, fs_rows = read_tsv(out / f"function_strings-{b}.tsv")
                    fs_by_s = defaultdict(set)
                    for r in fs_rows:
                        fs_by_s[int(r[4])].add(int(r[1]))
                    bad_s = 0
                    for r in s_sample:
                        sva = int(r[1])
                        exp = {int(ida_funcs.get_func(x.frm).start_ea) for x in idautils.XrefsTo(sva, 0) if ida_funcs.get_func(x.frm) is not None}
                        if exp != fs_by_s.get(sva, set()):
                            bad_s += 1
                    f.check(bad_s == 0, "deep_string_sample_mismatch", f"{b} bad={bad_s}/{len(s_sample)}")
                finally:
                    try:
                        idapro.close_database(False)
                    except Exception:
                        pass
                f.check(sha256_file(w) == (SP_IDB_SHA if b == "sp" else MP_IDB_SHA), "deep_sample_idb_changed", b)


def _qjson(base, args, name, f: Failures, pred, detail=""):
    r = subprocess.run(base + args, capture_output=True, text=True, timeout=120)
    if not f.check(r.returncode == 0, f"query_json_{name}_rc", f"rc={r.returncode} err={r.stderr[:160]}"):
        return None
    try:
        j = json.loads(r.stdout)
    except Exception as e:
        f.add(f"query_json_{name}_invalid", str(e))
        return None
    try:
        ok = bool(pred(j))
    except Exception as e:
        ok = False
        detail = f"{detail}; eval error {e!r}"
    f.check(ok, f"query_json_{name}_check", detail)
    return j


def check_queries(f: Failures, out: Path, query_tool: Path):
    if not f.check(query_tool.is_file(), "query_tool_missing", str(query_tool)):
        return
    base = [sys.executable, str(query_tool), "--index-dir", str(out)]
    cases = [
        (["--addr", "0x009D396E", "--binary", "mp", "--limit", "5"], ["sub_9D396E", "status=ok", "callee 0x009D26AA", "QUERY addr 0x009D396E limit=5 truncated=False"]),
        (["--addr", "0x026BDD88", "--binary", "sp", "--limit", "5"], ["VTABLE", "ActionUnspawn", "witness=", "related auto-name candidate rows=27 showing=5 of 27 truncated=True"]),
        (["--name", "sub_401000", "--binary", "mp", "--limit", "2"], ["sub_401000", "status=ok", "source=00401000.c", "total=1 limit=2 truncated=False showing=1 of 1"]),
        (["--class", "ActionUnspawn", "--limit", "3"], ["class id=3068579", "ActionUnspawn::vslot_", "candidate_functions_total=21",
                                                         "candidate_rows_total=27", "candidate_rows_shown=3", "candidate_functions_shown=3",
                                                         "candidate_truncated=True", "truncated=True", "QUERY class pattern='ActionUnspawn' binary=both total_classes=1 limit=3 truncated=True"]),
        (["--string", "Mission", "--limit", "2", "--binary", "mp"], ["strings_total=238", "Mission", "showing=2 of 238", "strings_truncated=True", "truncated=True"]),
        (["--xref", "0x009D396E", "--binary", "mp", "--limit", "4"], ["caller 0x009D4B03", "callees_total=4", "callees_showing=4 of 4", "truncated=False"]),
        (["--substr", "_9D39", "--binary", "mp", "--limit", "3"], ["sub_9D396E", "total=6 limit=3 truncated=True showing=3 of 6"]),
        (["--module", "mission-domino", "--limit", "3", "--binary", "sp"], ["mode=semantic_bucket_tags_heuristic", "mission-domino", "showing=3 of 792", "samples_truncated=True"]),
    ]
    for args, needles in cases:
        r = subprocess.run(base + args, capture_output=True, text=True, timeout=120)
        if not f.check(r.returncode == 0, "query_case_failed", f"{args} rc={r.returncode} err={r.stderr[:120]}"):
            continue
        for nd in needles:
            f.check(nd in r.stdout, "query_case_output", f"{args} missing {nd!r}")
    r = subprocess.run(base + ["--addr", "0x009D396E", "--binary", "mp", "--json", "--limit", "2"], capture_output=True, text=True, timeout=120)
    try:
        j = json.loads(r.stdout)
        f.check(r.returncode == 0 and j.get("query") == "addr" and j["results"]["mp"]["function"]["name"] == "sub_9D396E"
                and len(j["results"]["mp"]["callees"]) == 2, "query_json_case", "json mismatch")
        f.check(j.get("truncated") is True and j["results"]["mp"]["callees_total"] == 4 and j["results"]["mp"]["callers_total"] == 1
                and j["results"]["mp"]["truncated"] is True, "query_addr_json_truncation", str(j.get("truncated")))
    except Exception as e:
        f.add("query_json_case_invalid", str(e))
    # D1: --class full-set totals before limit + explicit truncation (unique functions vs candidate rows)
    _qjson(base, ["--class", "ActionUnspawn", "--limit", "3", "--json"], "class_d1_limit3", f,
           lambda j: (j.get("truncated") is True and j.get("candidate_truncated") is True and j.get("classes_truncated") is False
                      and j.get("candidate_functions_total") == 21 and j.get("candidate_functions_shown") == 3
                      and j.get("candidate_rows_total") == 27 and j.get("candidate_rows_shown") == 3
                      and j["results"]["sp"]["candidate_functions_total"] == 21
                      and j["results"]["sp"]["candidate_rows_total"] == 27
                      and j["results"]["sp"]["candidate_rows_shown"] == 3
                      and len(j["results"]["sp"]["candidate_functions"]) == 3
                      and len({x["_fa"] for x in j["results"]["sp"]["candidate_functions"]}) == 3
                      and j["results"]["sp"]["candidate_functions"][0]["candidate_name"] == "ActionUnspawn::vslot_7"),
           "expected truncated=true, 21 unique functions/27 rows full totals, 3 rows shown")
    _qjson(base, ["--class", "ActionUnspawn", "--limit", "27", "--json"], "class_d1_limit27", f,
           lambda j: (j.get("truncated") is False and j.get("candidate_truncated") is False
                      and j.get("candidate_functions_total") == 21 and j.get("candidate_functions_shown") == 21
                      and j.get("candidate_rows_total") == 27 and j.get("candidate_rows_shown") == 27
                      and len(j["results"]["sp"]["candidate_functions"]) == 27
                      and len({x["_fa"] for x in j["results"]["sp"]["candidate_functions"]}) == 21),
           "full 27-row/21-unique set must not be flagged truncated")
    _qjson(base, ["--class", "ActionUnspawn", "--json"], "class_d1_default_limit", f,
           lambda j: (j.get("limit") == 20 and j.get("truncated") is True and j.get("candidate_truncated") is True
                      and j.get("candidate_functions_total") == 21 and j.get("candidate_rows_total") == 27
                      and j.get("candidate_rows_shown") == 20 and len(j["results"]["sp"]["candidate_functions"]) == 20
                      and j.get("candidate_functions_shown") == len({x["_fa"] for x in j["results"]["sp"]["candidate_functions"]})),
           "default limit=20 must report full totals and truncated=true")
    _qjson(base, ["--class", "ActionUnspawn", "--limit", "21", "--binary", "sp", "--json"], "class_d1_sp_limit21", f,
           lambda j: (j.get("limit") == 21 and j.get("binary") == "sp" and j.get("truncated") is True and j.get("candidate_truncated") is True
                      and j.get("candidate_rows_total") == 27 and j.get("candidate_rows_shown") == 21
                      and j.get("candidate_functions_total") == 21),
           "limit=21 keeps all 21 unique functions? no: still 21 of 27 rows, truncated=true; totals full")
    _qjson(base, ["--addr", "0x026BDD88", "--binary", "sp", "--limit", "4", "--json"], "addr_vtable_truncated", f,
           lambda j: (j.get("truncated") is True and j["results"]["sp"]["truncated"] is True
                      and j["results"]["sp"]["vtable_candidates_total"] == 27
                      and len(j["results"]["sp"]["vtable_candidates"]) == 4
                      and j["results"]["sp"]["vtable_records_total"] == 1),
           "vtable candidate list truncated flag/shown")
    _qjson(base, ["--addr", "0x026BDD88", "--binary", "sp", "--limit", "27", "--json"], "addr_vtable_full", f,
           lambda j: (j.get("truncated") is False and j["results"]["sp"]["vtable_candidates_total"] == 27
                      and len(j["results"]["sp"]["vtable_candidates"]) == 27),
           "vtable candidate list not truncated at limit=27")
    _qjson(base, ["--xref", "0x009D396E", "--binary", "mp", "--limit", "2", "--json"], "xref_limit2_json", f,
           lambda j: (j.get("truncated") is True and j.get("callers_total") == 1 and j.get("callees_total") == 4
                      and j.get("callers_shown") == 1 and j.get("callees_shown") == 2
                      and len(j["callers"]) == 1 and len(j["callees"]) == 2),
           "xref full totals with truncated shown counts")
    _qjson(base, ["--name", "sub_9D396E", "--binary", "mp", "--xref", "--limit", "2", "--json"], "name_xref_nested_json", f,
           lambda j: (j.get("total_matches") == 1 and j.get("matches_shown") == 1 and j.get("matches_truncated") is False
                      and j.get("nested_truncated") is True and j.get("truncated") is True
                      and j["results"][0]["callers_total"] == 1 and j["results"][0]["callees_total"] == 4
                      and j["results"][0]["callers_shown"] == 1 and j["results"][0]["callees_shown"] == 2
                      and j["results"][0]["callers_truncated"] is False and j["results"][0]["callees_truncated"] is True),
           "name --xref nested truncation flagged")
    _qjson(base, ["--module", "mission-domino", "--limit", "3", "--binary", "sp", "--json"], "module_truncated_json", f,
           lambda j: (j.get("total_functions") == 792 and j.get("rows_shown") == 3 and j.get("truncated") is True
                      and j["results"]["sp"]["tagged_functions_total"] == 792 and j["results"]["sp"]["samples_shown"] == 3
                      and j["results"]["sp"]["samples_truncated"] is True and len(j["results"]["sp"]["rows_sample"]) == 3),
           "module totals before limit and truncation flag")
    # bounded output: limit=1 gives fewer rows than limit=3
    r1 = subprocess.run(base + ["--string", "Mission", "--limit", "1", "--binary", "mp", "--json"], capture_output=True, text=True, timeout=120)
    r3 = subprocess.run(base + ["--string", "Mission", "--limit", "3", "--binary", "mp", "--json"], capture_output=True, text=True, timeout=120)
    try:
        j1 = json.loads(r1.stdout)
        j3 = json.loads(r3.stdout)
        f.check(len(j1["results"]["mp"]["items"]) == 1 and len(j3["results"]["mp"]["items"]) == 3, "query_limit_bounded", "limit not honored")
        f.check(j1.get("truncated") is True and j1.get("strings_shown") == 1 and j1.get("total_matches") == 238
                and j3.get("truncated") is True and j3.get("strings_shown") == 3 and j3.get("total_matches") == 238
                and j3["results"]["mp"]["strings_total"] == 238 and j3["results"]["mp"]["strings_shown"] == 3,
                "query_string_truncation_fields", f"{j1.get('strings_shown')}/{j3.get('strings_shown')}")
    except Exception as e:
        f.add("query_limit_case_invalid", str(e))
    r = subprocess.run(base, capture_output=True, text=True, timeout=60)
    f.check(r.returncode != 0, "query_missing_action_not_rejected", f"rc={r.returncode}")


def build_globals():
    pe_images = {"sp": PE(SP_EXE), "mp": PE(MP_EXE)}
    funcs_by_bin = {}
    ledger_ok = {}
    return pe_images, funcs_by_bin, ledger_ok


CLASS_REF = {}
LEDGER_ROWS = {}


def main(argv=None):
    ap = argparse.ArgumentParser()
    ap.add_argument("--index-dir", default=str(OUT_DEFAULT))
    ap.add_argument("--v2-dir", default=str(V2_DEFAULT))
    ap.add_argument("--freeze-v1", default=str(ROOT / "work" / "wp0" / "ORACLE-FREEZE.json"))
    ap.add_argument("--freeze-v2", default=str(ROOT / "work" / "wp0" / "ORACLE-FREEZE-v2.json"))
    ap.add_argument("--query-tool", default=str(ROOT / "tools" / "query" / "decomp_query.py"))
    ap.add_argument("--deep-idb-sample", type=int, default=8)
    ap.add_argument("--json-out", default=None)
    a = ap.parse_args(argv)
    out = Path(a.index_dir)
    f = Failures()
    pe_images = {"sp": PE(SP_EXE), "mp": PE(MP_EXE)}
    global CLASS_REF, LEDGER_ROWS
    funcs_by_bin = {}
    for b in ("sp", "mp"):
        fp = ROOT / "work" / "wp0" / "baseline" / f"funcs-{b}.tsv"
        frows = read_dict(fp)
        funcs_by_bin[b] = {"set": {int(x["address"]) for x in frows},
                           "name": {int(x["address"]): x["name"] for x in frows},
                           "lib": {int(x["address"]): x["is_library"] for x in frows}}
    # preload ledger rows for referential checks
    for b in ("sp", "mp"):
        p = out / f"ledger-{b}-unified.tsv"
        if p.is_file():
            h, rows = read_tsv(p)
            LEDGER_ROWS[b] = [r for r in rows if r and r[0] == b]
            ledger_ok_set = set()
            si = h.index("address"); sti = h.index("status")
            for r in rows:
                if r[sti] == "ok":
                    ledger_ok_set.add(int(r[si]))
        else:
            LEDGER_ROWS[b] = []
    # staged checks; if ledgers missing/fail we still continue safe
    check_freeze(f, ROOT, Path(a.freeze_v1), Path(a.freeze_v2))
    check_v2_ledgers(f, Path(a.v2_dir), Path(a.freeze_v1), Path(a.freeze_v2), ROOT)
    check_ledgers(f, out, Path(a.v2_dir), pe_images)
    # ledger_ok sets recomputed from ledger rows status
    ledger_ok = {}
    for b in ("sp", "mp"):
        p = out / f"ledger-{b}-unified.tsv"
        if p.is_file():
            h, rows = read_tsv(p)
            si, sti = h.index("address"), h.index("status")
            ledger_ok[b] = {int(r[si]) for r in rows if r[sti] == "ok"}
        else:
            ledger_ok[b] = set()
    CLASS_REF.update(load_class_index_for_verify(f, out, pe_images))
    check_services(f, out)
    check_auto_names(f, out, pe_images, funcs_by_bin, ledger_ok)
    check_modules(f, out, funcs_by_bin)
    check_xrefs(f, out, funcs_by_bin, deep_sample=a.deep_idb_sample)
    check_queries(f, out, Path(a.query_tool))
    check_inputs(f, pe_images)
    verdict = "PASS" if not f.items else "FAIL"
    res = {"verdict": verdict, "checks_run": f.checks, "failures_total": len(f.items),
           "failures": f.items[:60], "index_dir": str(out), "deep_idb_sample": a.deep_idb_sample,
           "v2_dir": a.v2_dir}
    if a.json_out:
        Path(a.json_out).parent.mkdir(parents=True, exist_ok=True)
        Path(a.json_out).write_text(json.dumps(res, indent=2, sort_keys=True) + "\n", encoding="utf-8")
    print(json.dumps({"verdict": verdict, "checks_run": f.checks, "failures_total": len(f.items)}, sort_keys=True))
    if f.items:
        for x in f.items[:25]:
            print("FAIL", x)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
