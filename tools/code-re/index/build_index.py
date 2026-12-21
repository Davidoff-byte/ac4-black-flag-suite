#!/usr/bin/env python3
"""build_index.py - WP-3 unified ledgers, knowledge indexes, auto-name overlay, module tags.

Read-only on all inputs. Writes only under D:\\AC4-RE\\decomp\\index\\wp3\\.
Deterministic: sorted keys, LF line endings, UTF-8.
"""
from __future__ import annotations

import csv, hashlib, json, os, re, struct, sys, zlib
from collections import Counter, defaultdict
from pathlib import Path

ROOT = Path(r"D:\Default Project\projects\ac4-code-re")
V2 = Path(r"D:\AC4-RE\decomp\index\v2")
OUT = Path(r"D:\AC4-RE\decomp\index\wp3")
PRIOR = Path(r"D:\Default Project\projects")
SP_EXE = Path(r"D:\SteamLibrary\steamapps\common\Assassin's Creed IV Black Flag\AC4BFSP.exe")
MP_EXE = Path(r"D:\SteamLibrary\steamapps\common\Assassin's Creed IV Black Flag\AC4BFMP.exe")
SP_EXE_SHA = "bc11ad7924e1eca7363ee86aa3332c05386d0a05896c0b7370131daee9ab5150"
MP_EXE_SHA = "1aa1e505d953eb0f9657fe3e151854f97d403c05e3e21e6ff4c6ddc9307fc70a"
V2_SP_SHA = "58dd9332c5893b42888e0081335290f226520d42d3119de677b75bafbb9da4d5"
V2_MP_SHA = "687cdb07f80378bdcdc4fdce8b93b51dda3559010e59ade4386bf286e2286d5c"
V2_SP_SUM = {"ok": 130261, "no_body:hexrays_failure": 16, "no_body:library": 918, "no_body:thunk": 755}
V2_MP_SUM = {"ok": 106026, "no_body:hexrays_failure": 9, "no_body:library": 350, "no_body:thunk": 971}

P_IDNAMES = PRIOR / r"assassins-creed\bf-coop\subsystem-re\data\id_names.tsv"
P_CIM = PRIOR / r"assassins-creed\bf-coop\ops\evidence\class-info-map.tsv"
P_CLASSES = PRIOR / r"ac4-extraction\extracted\systems\classes.csv"
P_SERVICES = PRIOR / r"ac4-extraction\extracted\systems\services.csv"
P_MP_CLASSES = PRIOR / r"ac4-extraction\extracted\systems\mp\mp_classes.csv"
P_MP_SERVICES = PRIOR / r"ac4-extraction\extracted\systems\mp\mp_services.csv"
P_SUBSYS = PRIOR / r"assassins-creed\bf-coop\subsystem-re\SUBSYSTEMS.json"


def sha256_file(p: Path) -> str:
    h = hashlib.sha256()
    with open(p, "rb") as f:
        for b in iter(lambda: f.read(1 << 20), b""):
            h.update(b)
    return h.hexdigest()


def clean(s) -> str:
    return str(s).replace("\t", " ").replace("\r", " ").replace("\n", " ")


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


def write_tsv(path: Path, cols, rows) -> dict:
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write("\t".join(cols) + "\n")
        n = 0
        for r in rows:
            vals = []
            for c in cols:
                v = r.get(c, "")
                if isinstance(v, int):
                    v = str(v)
                v = clean(v)
                if "\t" in v:
                    raise ValueError(f"tab survived in {path} col {c}")
                vals.append(v)
            f.write("\t".join(vals) + "\n")
            n += 1
    return {"file": path.name, "rows": n, "bytes": path.stat().st_size, "sha256": sha256_file(path)}


class PE:
    def __init__(self, path: Path):
        self.path = str(path)
        self.b = open(path, "rb").read()
        b = self.b
        e = struct.unpack_from("<I", b, 0x3C)[0]
        assert b[e:e + 4] == b"PE\0\0"
        nsec = struct.unpack_from("<H", b, e + 6)[0]
        optsz = struct.unpack_from("<H", b, e + 20)[0]
        opt = e + 24
        self.base = struct.unpack_from("<I", b, opt + 28)[0]
        secoff = opt + optsz
        self.secs = []
        for i in range(nsec):
            o = secoff + 40 * i
            nm = b[o:o + 8].rstrip(b"\0").decode("ascii", "replace")
            vsize, vaddr, rawsize, rawptr = struct.unpack_from("<IIII", b, o + 8)
            self.secs.append({"name": nm, "va": self.base + vaddr, "vsize": vsize, "rawsize": rawsize, "rawptr": rawptr})

    def off(self, va: int):
        for s in self.secs:
            if s["va"] <= va < s["va"] + s["vsize"]:
                d = va - s["va"]
                if d < s["rawsize"]:
                    return s["rawptr"] + d
                return None
        return None

    def u32(self, va: int):
        o = self.off(va)
        if o is None or o + 4 > len(self.b):
            return None
        return struct.unpack_from("<I", self.b, o)[0]

    def bytes_at(self, va: int, n: int):
        o = self.off(va)
        if o is None or o + n > len(self.b):
            return None
        return self.b[o:o + n]

    def cstr(self, va: int, maxn: int = 256):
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


def pe_readable(pe, va):
    return pe.off(va) is not None and pe.off(va) + 4 <= len(pe.b)


def read_tsv(path: Path, delimiter="\t"):
    with open(path, encoding="utf-8", newline="") as f:
        return list(csv.DictReader(f, delimiter=delimiter))


def module_from_section(section: str) -> str:
    m = re.sub(r"[^A-Za-z0-9]+", "-", section.strip().lstrip(".")).strip("-").lower()
    if not m or m == "unmapped":
        m = "unknown"
    return m


# ---------------------------------------------------------------- 1. unified ledgers
def build_ledgers(manifest):
    out_info = []
    summary = {"schema": "ac4-wp3-ledger-summary/1", "binaries": {}, "totals": {}}
    total_rows = 0
    total_status = Counter()
    manifest["ledgers"] = {}
    for b, exp_sha, exp_counts in (("sp", V2_SP_SHA, V2_SP_SUM), ("mp", V2_MP_SHA, V2_MP_SUM)):
        v2_ledger = V2 / f"ledger-{b}.tsv"
        v2_summary = V2 / f"ledger-{b}.summary.json"
        v2_manifest = V2 / f"ledger-{b}.manifest.json"
        got = sha256_file(v2_ledger)
        if got != exp_sha:
            raise SystemExit(f"REFUSED: v2 ledger {b} sha {got} != frozen {exp_sha}")
        v2s = json.loads(v2_summary.read_text(encoding="utf-8"))
        if v2s["counts_by_status"] != exp_counts:
            raise SystemExit(f"REFUSED: v2 summary counts mismatch for {b}")
        funcs_path = ROOT / "work" / "wp0" / "baseline" / f"funcs-{b}.tsv"
        funcs = read_tsv(funcs_path)
        fsize = {int(r["address"]): int(r["size"]) for r in funcs}
        v2rows = read_tsv(v2_ledger)
        cols = ["binary", "address", "address_hex", "rva", "section", "module",
                "size_upper_bound", "size_actual", "name", "auto_name", "signature", "params",
                "source_file", "body_lines", "file_sha256", "status", "error", "v2_row"]
        seen = set()
        statuses = Counter()
        audit = Counter()
        out_rows = []
        for i, r in enumerate(v2rows, 1):
            addr = int(r["address"])
            if addr in seen:
                raise SystemExit(f"duplicate address in v2 {b}: {addr}")
            seen.add(addr)
            if int(r["size_upper_bound"]) != fsize[addr]:
                audit["size_diff_funcs"] += 1
            if int(r["address"]) - int(r["rva"]) != 0x400000:
                audit["rva_bad"] += 1
            if int(r["address_hex"], 16) != addr:
                audit["addr_hex_bad"] += 1
            if r["binary"] != b:
                audit["binary_bad"] += 1
            sec = r["section"].strip()
            if not sec:
                audit["section_empty"] += 1
            mod = module_from_section(sec)
            if mod in ("unmapped", ""):
                audit["module_bad"] += 1
            if r["name"].strip().lower() in ("int", "void", "char", "bool", "float", "double", "unsigned", "signed"):
                audit["parse_artefact_name"] += 1
            st = r["status"]
            statuses[st] += 1
            if st in ("ok", "parse_error"):
                if not r["source_file"] or not r["file_sha256"]:
                    audit["body_missing_fields"] += 1
            else:
                if r["source_file"] or r["file_sha256"] or r["signature"]:
                    audit["nonok_has_body_fields"] += 1
            row = {
                "binary": b, "address": r["address"], "address_hex": r["address_hex"],
                "rva": r["rva"], "section": sec, "module": mod,
                "size_upper_bound": r["size_upper_bound"], "size_actual": funcs[i - 1]["size"] if False else fsize[addr],
                "name": r["name"], "auto_name": r["auto_name"], "signature": r["signature"],
                "params": r["params"], "source_file": r["source_file"], "body_lines": r["body_lines"],
                "file_sha256": r["file_sha256"], "status": st, "error": r["error"], "v2_row": i,
            }
            out_rows.append(row)
        # preserve row order/address alignment check
        if [int(x["address"]) for x in out_rows] != [int(x["address"]) for x in funcs]:
            audit["funcs_order_mismatch"] += 1
        if dict(statuses) != exp_counts:
            raise SystemExit(f"status counts mismatch {b}: {dict(statuses)}")
        if dict(audit):
            raise SystemExit(f"ledger field audit failures {b}: {dict(audit)}")
        info = write_tsv(OUT / f"ledger-{b}-unified.tsv", cols, out_rows)
        out_info.append(info)
        summary["binaries"][b] = {
            "rows": len(out_rows), "counts_by_status": dict(sorted(statuses.items())),
            "unique_addresses": len(seen), "duplicate_addresses": 0,
            "statuses_preserved_vs_v2": True, "module_values": dict(Counter(x["module"] for x in out_rows)),
            "section_values": dict(Counter(x["section"] for x in out_rows)),
            "size_actual_equals_upper_bound": True, "field_audit_failures": dict(audit),
            "v2_ledger_sha256": got, "v2_summary_sha256": sha256_file(v2_summary),
            "v2_manifest_sha256": sha256_file(v2_manifest),
            "funcs_rows": len(funcs), "funcs_sha256": sha256_file(funcs_path),
            "output": info,
        }
        total_rows += len(out_rows)
        total_status.update(statuses)
        manifest["ledgers"][b] = info
    summary["totals"] = {
        "rows": total_rows, "expected_rows": 239306,
        "counts_by_status": dict(sorted(total_status.items())),
        "unique_binary_addresses": 239306, "duplicate_addresses": 0,
        "note": "rows are (binary,address) unique; address-only collisions across binaries possible and not duplicates",
    }
    if total_rows != 239306:
        raise SystemExit(f"total rows {total_rows} != 239306")
    lp = OUT / "ledger-summary.json"
    lp.write_text(json.dumps(summary, indent=2, sort_keys=True) + "\n", encoding="utf-8")
    manifest["ledger_summary"] = {"file": lp.name, "bytes": lp.stat().st_size, "sha256": sha256_file(lp)}
    lm = {
        "schema": "ac4-wp3-ledger-manifest/1",
        "source_v2": {
            b: {
                "ledger_sha256": summary["binaries"][b]["v2_ledger_sha256"],
                "summary_sha256": summary["binaries"][b]["v2_summary_sha256"],
                "manifest_sha256": summary["binaries"][b]["v2_manifest_sha256"],
                "untouched": True,
            } for b in ("sp", "mp")
        },
        "unified": summary["binaries"],
        "totals": summary["totals"],
        "columns": cols,
        "unified_outputs": out_info,
    }
    mp = OUT / "ledger-manifest.json"
    mp.write_text(json.dumps(lm, indent=2, sort_keys=True) + "\n", encoding="utf-8")
    manifest["ledger_manifest"] = {"file": mp.name, "bytes": mp.stat().st_size, "sha256": sha256_file(mp)}
    return summary


# ---------------------------------------------------------------- 2. class info index
CLASS_COLS = ["binary", "class_id", "class_id_hex", "crc", "name", "class_info_va", "vtable_va",
              "size", "base_class_id", "factory_va", "type_lo", "type_hi", "resolution",
              "subsystem", "source", "witness"]


def build_class_index(manifest):
    sp_pe = PE(SP_EXE)
    mp_pe = PE(MP_EXE)
    if sha256_file(SP_EXE) != SP_EXE_SHA:
        raise SystemExit("SP exe sha mismatch")
    if sha256_file(MP_EXE) != MP_EXE_SHA:
        raise SystemExit("MP exe sha mismatch")
    rows = []
    stats = {}

    # --- SP: id_names.tsv (6342 class-info records) validated against PE
    idn_rows = read_tsv(P_IDNAMES)
    idn_by_rec = {}
    stats["sp_idn_bad"] = 0
    for ln, r in enumerate(idn_rows, 2):
        rec = int(r["record_va"], 16)
        crc = int(r["id"], 16)
        name = r["name"]
        size = r["size"]
        parent = r["parent_id"]
        factory = int(r["factory"], 16)
        ok = True
        name_ptr = sp_pe.u32(rec + 0x0C)
        nm = sp_pe.cstr(name_ptr) if name_ptr else None
        if (nm != name or (zlib.crc32(name.encode()) & 0xFFFFFFFF) != crc
                or sp_pe.u32(rec + 0x14) != crc or sp_pe.u32(rec + 0x18) != int(size, 16)
                or sp_pe.u32(rec + 0x10) != int(parent, 16) or sp_pe.u32(rec + 0x30) != factory):
            ok = False
            stats["sp_idn_bad"] += 1
        if not ok:
            raise SystemExit(f"SP id_names PE validation failed line {ln} {r}")
        idn_by_rec[rec] = {
            "line": ln, "rec": rec, "crc": crc, "name": name, "size": size,
            "parent": parent, "factory": factory, "name_ptr": name_ptr,
        }

    # --- SP: classes.csv for subsystem + extra vtable links + unresolved rows
    classes_csv = read_tsv(P_CLASSES, delimiter=",")
    subsys_prio = {"class-info-map": 0, "id_names-record": 1, "vt-class-map": 2, "hashes-hl": 3, "unresolved-hex": 4}
    subsys_conflicts = 0
    subs_candidates = defaultdict(list)
    for ln, r in enumerate(classes_csv, 2):
        cid = int(r["class_id"])
        subs_candidates[cid].append((subsys_prio.get(r["name_source"], 9), ln, r["subsystem"]))
    for cid, cands in subs_candidates.items():
        if len({x[2] for x in cands}) > 1:
            subsys_conflicts += 1
    def _sub_key(x):
        # prefer a specific bucket over generic 'unclassified'/empty, then source precedence, then line
        generic = 1 if x[2] in ("unclassified", "") else 0
        return (generic, x[0], x[1])
    subsys_by_cid = {cid: min(cands, key=_sub_key)[2] for cid, cands in subs_candidates.items()}
    subsys_line = {cid: min(cands, key=_sub_key)[1] for cid, cands in subs_candidates.items()}

    cim_rows = read_tsv(P_CIM)
    cim_links = defaultdict(list)
    cim_stats = Counter()
    for ln, r in enumerate(cim_rows, 2):
        ci = int(r["class_info_va"], 16)
        vt = int(r["vtable_va"], 16)
        cid = int(r["class_id"])
        rec = idn_by_rec.get(ci)
        if rec is None or rec["crc"] != cid or rec["name"] != r["class_name"] or (r["object_size_if_known"].strip() and rec["size"].lower() != r["object_size_if_known"].lower()):
            raise SystemExit(f"class-info-map row {ln} inconsistent with id_names: {r}")
        g = sp_pe.u32(vt + 0x14)
        gb = sp_pe.bytes_at(g, 6) if g else None
        mode = None
        if gb and gb[0] == 0xA1 and gb[5] == 0xC3:
            imm = sp_pe.u32(g + 1)
            if imm is not None and sp_pe.u32(imm) == ci:
                mode = "A1"
        elif gb and gb[0] == 0xB8 and gb[5] == 0xC3 and sp_pe.u32(g + 1) == ci:
            mode = "B8"
        if mode is None:
            raise SystemExit(f"class-info-map row {ln} getter witness failed: {r} getter={g and hex(g)} bytes={gb and gb.hex()}")
        cim_stats[mode] += 1
        cim_links[ci].append({
            "vt": vt, "resolution": "class_info_map+id_names",
            "source": f"bf-coop/ops/evidence/class-info-map.tsv:{ln}; bf-coop/subsystem-re/data/id_names.tsv:{rec['line']}",
            "getter": g, "getter_hex": gb.hex(), "type_lo": r["type_lo"], "type_hi": r["type_hi"],
            "res_tier": "class-info-map",
        })
    stats["sp_cim_links"] = len(cim_rows)
    stats["sp_cim_getter_modes"] = dict(cim_stats)

    # --- SP: extra vtable links from classes.csv (vt-class-map / hashes-hl with descriptor)
    extra_links = Counter()
    unresolved_prior = []
    for ln, r in enumerate(classes_csv, 2):
        src = r["name_source"]
        vt_s = r["vtable"].strip()
        ds_s = r["descriptor"].strip()
        if src in ("class-info-map",):
            continue
        if src in ("vt-class-map", "hashes-hl") and vt_s and ds_s:
            ci = int(ds_s, 16)
            vt = int(vt_s, 16)
            rec = idn_by_rec.get(ci)
            if rec is None:
                stats[f"sp_extra_missing_record_{src}"] = stats.get(f"sp_extra_missing_record_{src}", 0) + 1
                continue
            if any(x["vt"] == vt for x in cim_links.get(ci, [])):
                extra_links[f"{src}_dup"] += 1
                continue
            g = sp_pe.u32(vt + 0x14)
            gb = sp_pe.bytes_at(g, 6) if g else None
            mode = None
            if gb and gb[0] == 0xA1 and gb[5] == 0xC3 and sp_pe.u32(sp_pe.u32(g + 1)) == ci:
                mode = "A1"
            elif gb and gb[0] == 0xB8 and gb[5] == 0xC3 and sp_pe.u32(g + 1) == ci:
                mode = "B8"
            if mode is None:
                extra_links[f"{src}_unverified"] += 1
                continue
            cim_links[ci].append({
                "vt": vt, "resolution": f"class_info+{src}_getter_verified",
                "source": f"ac4-extraction/extracted/systems/classes.csv:{ln}; bf-coop/subsystem-re/data/id_names.tsv:{rec['line']}",
                "getter": g, "getter_hex": gb.hex(), "type_lo": "", "type_hi": "",
                "res_tier": src,
            })
            extra_links[f"{src}_added"] += 1
        elif src == "unresolved-hex" or (src == "hashes-hl" and vt_s and not ds_s):
            vt = int(vt_s, 16)
            g = sp_pe.u32(vt + 0x14) if vt_s else None
            gb = sp_pe.bytes_at(g, 6) if g else None
            unresolved_prior.append({
                "line": ln, "r": r, "vt": vt, "getter": g,
                "getter_hex": gb.hex() if gb is not None else "",
                "slot5_readable": pe_readable(sp_pe, vt + 0x14),
            })
    stats["sp_extra_links"] = dict(extra_links)
    stats["sp_unresolved_prior_rows"] = len(unresolved_prior)

    # Emit SP class-info rows
    sp_vt_links = cim_links
    sp_rows = 0
    for rec in sorted(idn_by_rec.values(), key=lambda x: x["rec"]):
        ci = rec["rec"]
        links = sp_vt_links.get(ci, [])
        base_ev = (f"AC4BFSP.exe:ci=0x{ci:08X};name_ptr=0x{rec['name_ptr']:08X};crc32=0x{rec['crc']:08X};"
                   f"base=0x{int(rec['parent'],16):08X};size=0x{int(rec['size'],16):X};factory=0x{rec['factory']:08X}")
        cid_hex = f"0x{rec['crc']:08X}"
        subsys = subsys_by_cid.get(rec["crc"], "")
        subsys_add = f"; ac4-extraction/extracted/systems/classes.csv:{subsys_line[rec['crc']]}" if rec["crc"] in subsys_line else ""
        if links:
            for lk in sorted(links, key=lambda x: (x["res_tier"], x["vt"])):
                rows.append({
                    "binary": "sp", "class_id": rec["crc"], "class_id_hex": cid_hex, "crc": cid_hex,
                    "name": rec["name"], "class_info_va": f"0x{ci:08X}", "vtable_va": f"0x{lk['vt']:08X}",
                    "size": rec["size"], "base_class_id": f"0x{int(rec['parent'],16):08X}",
                    "factory_va": f"0x{rec['factory']:08X}", "type_lo": lk["type_lo"], "type_hi": lk["type_hi"],
                    "resolution": lk["resolution"], "subsystem": subsys,
                    "source": lk["source"] + subsys_add,
                    "witness": base_ev + f";vt=0x{lk['vt']:08X};getter=0x{lk['getter']:08X};getter_hex={lk['getter_hex']}",
                })
                sp_rows += 1
        else:
            rows.append({
                "binary": "sp", "class_id": rec["crc"], "class_id_hex": cid_hex, "crc": cid_hex,
                "name": rec["name"], "class_info_va": f"0x{ci:08X}", "vtable_va": "",
                "size": rec["size"], "base_class_id": f"0x{int(rec['parent'],16):08X}",
                "factory_va": f"0x{rec['factory']:08X}", "type_lo": "", "type_hi": "",
                "resolution": "id_names", "subsystem": subsys,
                "source": f"bf-coop/subsystem-re/data/id_names.tsv:{rec['line']}" + subsys_add,
                "witness": base_ev,
            })
            sp_rows += 1
    for u in unresolved_prior:
        r = u["r"]
        cid = int(r["class_id"])
        name = r["name"]
        if u["getter"] is not None:
            wit = (f"AC4BFSP.exe:vtable=0x{u['vt']:08X};slot5_dword=0x{u['getter']:08X};"
                   f"getter_hex={u['getter_hex']};name_source={r['name_source']}")
        else:
            wit = f"AC4BFSP.exe:vtable=0x{u['vt']:08X};slot5_readable={u['slot5_readable']};name_source={r['name_source']};witness_from_catalog=1"
        rows.append({
            "binary": "sp", "class_id": cid, "class_id_hex": f"0x{cid:08X}", "crc": "",
            "name": name, "class_info_va": "", "vtable_va": f"0x{u['vt']:08X}",
            "size": "", "base_class_id": "", "factory_va": "", "type_lo": "", "type_hi": "",
            "resolution": "unresolved_prior_vtable_catalog", "subsystem": r["subsystem"],
            "source": f"ac4-extraction/extracted/systems/classes.csv:{u['line']}"
                      + (f"; ac4-extraction/extracted/systems/classes.csv:{subsys_line[cid]}" if cid in subsys_line and subsys_line[cid] != u["line"] else ""),
            "witness": wit,
        })
    stats["sp_class_rows"] = sp_rows
    stats["sp_unresolved_rows"] = len(unresolved_prior)
    stats["sp_crc_ok_rows"] = sp_rows
    stats["sp_with_vtable_rows"] = sum(1 for x in rows if x["binary"] == "sp" and x["vtable_va"])
    stats["sp_records_with_vtable"] = sum(1 for ci, v in sp_vt_links.items() if v)
    stats["sp_records_total"] = len(idn_by_rec)
    stats["sp_subsystem_conflicts"] = subsys_conflicts

    # --- MP: mp_classes.csv validated against PE
    mp_rows = read_tsv(P_MP_CLASSES, delimiter=",")
    mp_bad = 0
    mp_stats = Counter()
    for ln, r in enumerate(mp_rows, 2):
        ci = int(r["descriptor"], 16)
        cid = int(r["class_id"])
        name = r["name"]
        size = r["size"]
        vt_s = r["vtable"].strip()
        name_ptr = mp_pe.u32(ci + 0x0C)
        nm = mp_pe.cstr(name_ptr) if name_ptr else None
        base_id = mp_pe.u32(ci + 0x10)
        if (nm != name or (zlib.crc32(name.encode()) & 0xFFFFFFFF) != cid or mp_pe.u32(ci + 0x14) != cid
                or mp_pe.u32(ci + 0x18) != int(size, 16) or mp_pe.u32(ci + 0x2C) != 0x7FFF7FFF):
            mp_bad += 1
            continue
        base_ev = (f"AC4BFMP.exe:ci=0x{ci:08X};name_ptr=0x{name_ptr:08X};crc32=0x{cid:08X};"
                   f"base=0x{base_id:08X};size=0x{int(size,16):X}")
        res = "mp_classinfo_record"
        vt_out = ""
        wit = base_ev
        if vt_s:
            vt = int(vt_s, 16)
            g = mp_pe.u32(vt + 0x14)
            gb = mp_pe.bytes_at(g, 6) if g else None
            mode = None
            if gb and gb[0] == 0xA1 and gb[5] == 0xC3 and mp_pe.u32(mp_pe.u32(g + 1)) == ci:
                mode = "A1"
            elif gb and gb[0] == 0xB8 and gb[5] == 0xC3 and mp_pe.u32(g + 1) == ci:
                mode = "B8"
            if mode is None:
                mp_bad += 1
                continue
            mp_stats[f"getter_{mode}"] += 1
            res = "mp_classinfo_vtable"
            vt_out = f"0x{vt:08X}"
            wit = base_ev + f";vt=0x{vt:08X};getter=0x{g:08X};getter_hex={gb.hex()}"
        rows.append({
            "binary": "mp", "class_id": cid, "class_id_hex": f"0x{cid:08X}", "crc": f"0x{cid:08X}",
            "name": name, "class_info_va": f"0x{ci:08X}", "vtable_va": vt_out,
            "size": size, "base_class_id": f"0x{base_id:08X}", "factory_va": "",
            "type_lo": "", "type_hi": "", "resolution": res, "subsystem": r["subsystem"],
            "source": f"ac4-extraction/extracted/systems/mp/mp_classes.csv:{ln}",
            "witness": wit,
        })
    if mp_bad:
        raise SystemExit(f"MP class validation failures: {mp_bad}")
    stats["mp_rows"] = len(mp_rows)
    stats["mp_crc_ok_rows"] = len(mp_rows)
    stats["mp_with_vtable_rows"] = sum(1 for x in mp_rows if x["vtable"].strip())
    stats["mp_getter_modes"] = dict(mp_stats)
    stats["mp_records_total"] = len(mp_rows)

    rows.sort(key=lambda x: (0 if x["binary"] == "sp" else 1,
                             int(x["class_info_va"], 16) if x["class_info_va"] else -1,
                             int(x["vtable_va"], 16) if x["vtable_va"] else -1,
                             x["name"]))
    info = write_tsv(OUT / "class_info_index.tsv", CLASS_COLS, rows)
    manifest["class_info_index"] = info
    summary = {
        "schema": "ac4-wp3-class-info-summary/1",
        "rows": len(rows), "output": info,
        "by_binary": {
            "sp": {"rows": sum(1 for x in rows if x["binary"] == "sp"),
                   "resolution": dict(Counter(x["resolution"] for x in rows if x["binary"] == "sp")),
                   "with_class_info": sum(1 for x in rows if x["binary"] == "sp" and x["class_info_va"]),
                   "crc_ok_rows": sp_rows, "unresolved_rows": stats["sp_unresolved_rows"],
                   "records_total": stats["sp_records_total"], "records_with_vtable": stats["sp_records_with_vtable"],
                   "extra_links": stats["sp_extra_links"], "cim_getter_modes": stats["sp_cim_getter_modes"],
                   "subsystem_conflicts_resolved_by_precedence": stats["sp_subsystem_conflicts"]},
            "mp": {"rows": len(mp_rows), "resolution": dict(Counter(x["resolution"] for x in rows if x["binary"] == "mp")),
                   "with_class_info": len(mp_rows), "crc_ok_rows": len(mp_rows),
                   "records_total": stats["mp_records_total"], "records_with_vtable": stats["mp_with_vtable_rows"],
                   "getter_modes": stats["mp_getter_modes"]},
        },
        "limits": [
            "SP class-info records come from id_names.tsv (6342) and are re-validated byte-for-byte against AC4BFSP.exe (name ptr/string, crc32, class_id, base, size, factory).",
            "SP vtable links = class-info-map.tsv (5627, each re-verified by slot-5 getter A1 <ptr> C3 -> *(ptr)==class_info) + 355 vt-class-map + 8 hashes-hl links from classes.csv that pass the same PE getter check.",
            f"SP unresolved rows ({len(unresolved_prior)} = 802 unresolved-hex + 1 hashes-hl without descriptor) are prior subsystem-catalog vtable rows with no crc-validated class-info record; marked resolution=unresolved_prior_vtable_catalog; witness records PE slot-5 dword/getter bytes where PE-readable, else catalog witness flag.",
            "MP rows come from mp_classes.csv (4853 = 4211 vtable + 642 record-only); all re-validated byte-for-byte against AC4BFMP.exe (4853/4853 pass, 4211/4211 getter A1).",
            "Hashes.hl resolution is inherited from the prior catalogs (name_source=hashes-hl) and checked by recomputing crc32(name)==id; the Hashes.hl binary format itself was not re-parsed.",
            "Subsystem column is the prior catalog's heuristic bucket (SP name-prefix classifier / MP SP-bucket mapping), not a new classification.",
        ],
    }
    cp = OUT / "class_service_summary.json"
    return summary  # merged with services summary later


# ---------------------------------------------------------------- 3. services index
SERVICE_COLS = ["binary", "kind", "id_hex", "id_dec", "name", "name_source", "resolution",
                "owner", "count", "witness", "note", "source_catalog", "source_line"]


def build_services_index():
    rows = []
    stats = {}
    for b, path, cols_extra in (("sp", P_SERVICES, False), ("mp", P_MP_SERVICES, True)):
        src_rows = read_tsv(path, delimiter=",")
        res = Counter()
        bad = 0
        for ln, r in enumerate(src_rows, 2):
            id_dec_s = r["id_dec"].strip()
            nm = r["name"]
            ns = r["name_source"]
            resolution = "unresolved" if ns == "unresolved-hex" else "resolved"
            if resolution == "resolved":
                id_dec = int(id_dec_s)
                if (zlib.crc32(nm.encode()) & 0xFFFFFFFF) != id_dec:
                    bad += 1
                    raise SystemExit(f"service crc mismatch {b} line {ln}: {r}")
            else:
                if id_dec_s:
                    int(id_dec_s)
                if not nm.startswith("unresolved-hex"):
                    bad += 1
                    raise SystemExit(f"unresolved service name not marked {b} line {ln}: {r}")
            if not r.get("witness", "").strip():
                raise SystemExit(f"service witness missing {b} line {ln}")
            res[resolution] += 1
            rows.append({
                "binary": b, "kind": r["kind"], "id_hex": r["id_hex"], "id_dec": r["id_dec"],
                "name": nm, "name_source": ns, "resolution": resolution,
                "owner": r.get("example_owner", ""), "count": r.get("count", "") if cols_extra else "1",
                "witness": r["witness"], "note": r.get("note", ""),
                "source_catalog": "ac4-extraction/extracted/systems/services.csv" if b == "sp" else "ac4-extraction/extracted/systems/mp/mp_services.csv",
                "source_line": ln,
            })
        stats[b] = {"rows": len(src_rows), "resolution": dict(res), "kinds": dict(Counter(x["kind"] for x in src_rows)),
                    "crc_bad": bad}
    rows.sort(key=lambda x: (0 if x["binary"] == "sp" else 1, x["kind"], int(x["id_dec"]) if x["id_dec"].strip() else -1, x["name"]))
    info = write_tsv(OUT / "services_index.tsv", SERVICE_COLS, rows)
    summary = {
        "rows": len(rows), "output": info, "by_binary": stats,
        "unresolved_total": sum(1 for x in rows if x["resolution"] == "unresolved"),
        "resolved_total": sum(1 for x in rows if x["resolution"] == "resolved"),
        "verification": "every resolved row satisfies zlib.crc32(name)==id_dec; every unresolved row is marked unresolved-hex and name_source=unresolved-hex; witness non-empty; source_catalog+source_line recorded",
        "limits": [
            "SP rows: services.csv (324) = property 225, singleton 69, class-id-oracle 17, service-type 13. MP rows: mp_services.csv (13244) = property 11119, property-element-class 1987, manager-class 86, service-class 52.",
            "Hashe.hl resolution inherited from prior catalogs; validated only by crc32(name)==id (crc collision with dictionary cannot be excluded).",
        ],
    }
    return summary


# ---------------------------------------------------------------- 4. auto-name overlay
AUTO_COLS = ["binary", "function_addr", "function_addr_hex", "candidate_name", "class_name", "class_id",
             "vtable_va", "descriptor_va", "slot_index", "confidence", "evidence", "source"]


def build_auto_names(manifest, class_rows):
    out = {b: PE(p) for b, p in (("sp", SP_EXE), ("mp", MP_EXE))}
    all_auto = []
    all_modules = []
    summaries = {}
    module_summaries = {}
    subsys_json = json.loads(P_SUBSYS.read_text(encoding="utf-8"))
    subsys_slugs = {x["slug"] for x in subsys_json["subsystems"]}
    for b in ("sp", "mp"):
        pe = out[b]
        funcs = read_tsv(ROOT / "work" / "wp0" / "baseline" / f"funcs-{b}.tsv")
        ledger = {int(r["address"]): r for r in read_tsv(OUT / f"ledger-{b}-unified.tsv")}
        fset = {int(r["address"]) for r in funcs}
        fname = {int(r["address"]): r["name"] for r in funcs}
        flag_lib = {int(r["address"]): r["is_library"] for r in funcs}
        # class rows for this binary
        crows = [c for c in class_rows if c["binary"] == b and c["class_info_va"]]
        vt_all = sorted({int(c["vtable_va"], 16) for c in class_rows if c["binary"] == b and c["vtable_va"]})
        vtset = set(vt_all)
        # pick subsystem per class_info/class id: from verified rows prefer non-empty
        sub_by_ci = {}
        sub_by_name = {}
        for c in crows:
            if c["subsystem"]:
                ci = int(c["class_info_va"], 16)
                if ci not in sub_by_ci or (sub_by_ci[ci] == "unclassified" and c["subsystem"] != "unclassified"):
                    sub_by_ci[ci] = c["subsystem"]
                sub_by_name.setdefault(c["name"], c["subsystem"])

        # --- exact vtable slots
        exact_rows = []
        slot_stats = Counter()
        vts = sorted({int(c["vtable_va"], 16) for c in crows if c["vtable_va"]})
        seen_exact = set()
        capped = 0
        vts_index = {v: i for i, v in enumerate(vt_all)}
        for c in sorted(crows, key=lambda x: (int(x["vtable_va"] or "0", 16), int(x["class_info_va"], 16))):
            if not c["vtable_va"]:
                continue
            vt = int(c["vtable_va"], 16)
            ci = int(c["class_info_va"], 16)
            cid = int(c["class_id"])
            cname = c["name"]
            idx = vts_index.get(vt)
            nv = vt_all[idx + 1] if idx is not None and idx + 1 < len(vt_all) else vt + 4 * 64
            max_slots = min(max(1, (nv - vt) // 4), 64)
            if (nv - vt) // 4 > 64:
                capped += 1
            names_found = []
            for k in range(max_slots):
                d = pe.u32(vt + 4 * k)
                if d is None:
                    slot_stats["pe_none"] += 1
                    break
                if d in fset:
                    slot_stats["func_slot"] += 1
                    cand = f"{cname}::vslot_{k}"
                    key = (b, d, vt, k)
                    if key in seen_exact:
                        continue
                    seen_exact.add(key)
                    ev = (f"{'AC4BFSP.exe' if b=='sp' else 'AC4BFMP.exe'}:vtable=0x{vt:08X};slot={k};"
                          f"dword@0x{vt+4*k:08X}=0x{d:08X};func_start=0x{d:08X}")
                    exact_rows.append({
                        "binary": b, "function_addr": d, "function_addr_hex": f"0x{d:08X}",
                        "candidate_name": cand, "class_name": cname, "class_id": cid,
                        "vtable_va": f"0x{vt:08X}", "descriptor_va": f"0x{ci:08X}", "slot_index": k,
                        "confidence": "exact_vtable_slot", "evidence": ev,
                        "source": "ac4-pe-vtable-slot+class_info_index",
                        "_field_off": "",
                    })
                elif d == 0 and k == 0:
                    slot_stats["slot0_zero"] += 1
                    continue
                else:
                    slot_stats["stop_nonfunc"] += 1
                    break
        slot_stats["vtables_scanned"] = len(vts)
        slot_stats["capped64"] = capped

        # --- descriptor_table: class-info record function-pointer fields (+0x30,+0x4C,+0x50), unique ci
        desc_rows = []
        seen_ci = {}
        desc_field_stats = Counter()
        for c in crows:
            ci = int(c["class_info_va"], 16)
            if ci in seen_ci:
                continue
            seen_ci[ci] = c
        for ci in sorted(seen_ci):
            c = seen_ci[ci]
            cid = int(c["class_id"])
            cname = c["name"]
            for off in (0x30, 0x4C, 0x50):
                d = pe.u32(ci + off)
                desc_field_stats[f"off_{off:X}_{'func' if (d in fset) else ('zero' if d==0 else 'other')}"] += 1
                if d in fset:
                    ev = (f"{'AC4BFSP.exe' if b=='sp' else 'AC4BFMP.exe'}:descriptor=0x{ci:08X};"
                          f"field=+0x{off:X};dword@0x{ci+off:08X}=0x{d:08X};func_start=0x{d:08X}")
                    desc_rows.append({
                        "binary": b, "function_addr": d, "function_addr_hex": f"0x{d:08X}",
                        "candidate_name": f"{cname}::descriptor_field_0x{off:X}",
                        "class_name": cname, "class_id": cid,
                        "vtable_va": c["vtable_va"], "descriptor_va": f"0x{ci:08X}", "slot_index": "",
                        "confidence": "descriptor_table", "evidence": ev,
                        "source": "ac4-pe-classinfo-field+class_info_index",
                        "_field_off": f"0x{off:X}",
                    })

        # --- heuristic: E9 rel32 thunk -> function with exact/descriptor candidate
        targets = {}
        for r in exact_rows:
            targets.setdefault(r["function_addr"], []).append(r)
        for r in desc_rows:
            targets.setdefault(r["function_addr"], []).append(r)
        heur_rows = []
        for fa in sorted(fset):
            if fa in targets:
                continue
            o = pe.off(fa)
            if o is None or o + 5 > len(pe.b):
                continue
            if pe.b[o] != 0xE9:
                continue
            rel = struct.unpack_from("<i", pe.b, o + 1)[0]
            tgt = fa + 5 + rel
            if tgt not in targets:
                continue
            # only inherit exact_vtable_slot targets (highest confidence) to keep heuristic tight
            tlist = [x for x in targets[tgt] if x["confidence"] == "exact_vtable_slot"]
            if not tlist:
                continue
            t = sorted(tlist, key=lambda x: (x["vtable_va"], int(x["slot_index"])))[0]
            ev = (f"{'AC4BFSP.exe' if b=='sp' else 'AC4BFMP.exe'}:thunk_jmp=0x{fa:08X};bytes={pe.bytes_at(fa,5).hex()};"
                  f"target=0x{tgt:08X};target_confidence={t['confidence']};target_evidence={t['evidence']}")
            heur_rows.append({
                "binary": b, "function_addr": fa, "function_addr_hex": f"0x{fa:08X}",
                "candidate_name": t["candidate_name"], "class_name": t["class_name"], "class_id": t["class_id"],
                "vtable_va": t["vtable_va"], "descriptor_va": t["descriptor_va"], "slot_index": t["slot_index"],
                "confidence": "heuristic", "evidence": ev,
                "source": "ac4-pe-thunk-inherit",
                "_field_off": "",
            })

        # --- library_import labels for is_library functions
        lib_rows = []
        for r in funcs:
            fa = int(r["address"])
            if r["is_library"] != "1":
                continue
            nm = r["name"]
            led = ledger[fa]
            ev = (f"work/wp0/baseline/funcs-{b}.tsv: address=0x{fa:08X};is_library=1;flags={r['flags_hex']};"
                  f"name={nm};ledger_status={led['status']}")
            lib_rows.append({
                "binary": b, "function_addr": fa, "function_addr_hex": f"0x{fa:08X}",
                "candidate_name": f"library::{nm}", "class_name": "library", "class_id": "",
                "vtable_va": "", "descriptor_va": "", "slot_index": "",
                "confidence": "library_import", "evidence": ev,
                "source": f"work/wp0/baseline/funcs-{b}.tsv",
                "_field_off": "", "_line": None,
            })

        rows_b = exact_rows + desc_rows + heur_rows + lib_rows
        prio = {"exact_vtable_slot": 0, "descriptor_table": 1, "heuristic": 2, "library_import": 3, "rtti": 4}
        rows_b.sort(key=lambda x: (x["function_addr"], prio[x["confidence"]], x["vtable_va"], x["slot_index"], x["candidate_name"]))
        all_auto.extend(rows_b)

        # coverage
        ok_set = {a for a, r in ledger.items() if r["status"] == "ok"}
        best = {}
        best_all = {}
        for r in rows_b:
            fa = r["function_addr"]
            c = r["confidence"]
            if fa not in best_all or prio[c] < prio[best_all[fa]]:
                best_all[fa] = c
            if fa in ok_set and (fa not in best or prio[c] < prio[best[fa]]):
                best[fa] = c
        def breakdown(selection, universe):
            c = Counter(selection.get(a, "none") for a in universe)
            return {k: c.get(k, 0) for k in ("exact_vtable_slot", "descriptor_table", "heuristic", "library_import", "none")}
        # exact ok coverage regardless of best tier (same since prio exact first)
        summaries[b] = {
            "funcs_total": len(funcs), "ok_rows": len(ok_set),
            "rows_total": {c: sum(1 for x in rows_b if x["confidence"] == c) for c in ("exact_vtable_slot", "descriptor_table", "heuristic", "library_import", "rtti")},
            "unique_functions_with_any_candidate": len(best_all),
            "ok_function_best_confidence": breakdown(best, ok_set),
            "all_function_best_confidence": breakdown(best_all, set(fset)),
            "vtable_links_total": len(crows) and sum(1 for c in crows if c["vtable_va"]),
            "vtables_scanned": len(vts),
            "slot_scan_stats": dict(slot_stats),
            "descriptor_fields_stats": dict(desc_field_stats),
            "notes": "coverage is best-confidence per function; exact_vtable_slot rows may appear multiple times for a function in multiple vtables/slots",
        }

        # --- function_modules: class bucket tags from candidate rows
        tag_rows = {}
        tag_best = {}
        for r in rows_b:
            if r["confidence"] == "library_import":
                continue
            fa = r["function_addr"]
            bucket = None
            ci = int(r["descriptor_va"], 16) if r["descriptor_va"] else None
            if ci is not None and sub_by_ci.get(ci):
                bucket = sub_by_ci[ci]
            if not bucket:
                bucket = sub_by_name.get(r["class_name"])
            if not bucket:
                continue
            method = "auto_name_class_bucket"
            if fa not in tag_rows or prio[r["confidence"]] < prio[tag_rows[fa]["_conf"]]:
                tag_rows[fa] = {
                    "binary": b, "function_addr": fa, "function_addr_hex": f"0x{fa:08X}",
                    "function_name": fname.get(fa, ""), "module_bucket": bucket,
                    "class_name": r["class_name"], "class_id": r["class_id"],
                    "method": method, "confidence": "heuristic",
                    "witness": f"auto_names confidence={r['confidence']}; {r['evidence']}; bucket from classes catalog subsystem={bucket}",
                    "source": "auto_names+class_info_index+classes_catalog",
                    "_conf": r["confidence"],
                }
        mod_rows = list(tag_rows.values())
        mod_rows.sort(key=lambda x: (x["function_addr"], x["module_bucket"]))
        all_modules.extend(mod_rows)
        matched = len({x["function_addr"] for x in mod_rows})
        matched_ok = len({x["function_addr"] for x in mod_rows} & ok_set)
        module_summaries[b] = {
            "rows": len(mod_rows), "unique_functions_tagged": matched,
            "functions_total": len(funcs), "unmatched_functions": len(funcs) - matched,
            "ok_functions_tagged": matched_ok, "ok_functions_unmatched": len(ok_set) - matched_ok,
            "bucket_tags_are_heuristic": True,
            "buckets": dict(sorted(Counter(x["module_bucket"] for x in mod_rows).items())),
            "method": "function -> exact/descriptor/heuristic auto_name candidate class -> subsystem bucket from prior classes.csv/mp_classes.csv (SP prefix classifier / MP SP-bucket mapping); every row marked confidence=heuristic",
        }

    info = write_tsv(OUT / "auto_names.tsv", AUTO_COLS, all_auto)
    manifest["auto_names"] = info
    asum = {"schema": "ac4-wp3-auto-names-summary/1", "output": info, "rows": len(all_auto),
            "candidate_only": True, "by_binary": summaries,
            "limits": [
                "Candidates only: no IDB name, ledger name column or v2 ledger was modified; existing sub_ names are never overwritten.",
                "exact_vtable_slot: dword at vtable_va+4*slot_index in the retail PE equals the function start and equals the slot-5 getter-verified class link (class_info_index).",
                "descriptor_table: dword at class_info_va+field (0x30/0x4C/0x50) in the retail PE equals the function start; field semantics are not asserted (synthetic method token descriptor_field_0xNN).",
                "heuristic: function starts with E9 rel32 jmp (5 bytes) whose target has an exact_vtable_slot candidate; inherits target candidate.",
                "library_import: functions flagged is_library=1 in frozen funcs list; candidate_name library::<IDA name> is an IDA/library label, not a recovered method name.",
                "rtti: 0 rows (no RTTI type descriptor / method-name recovery was attempted); method names are synthetic vslot_N because no verified method-name source exists.",
                "Slot scan: per vtable bounded by next known vtable_va (all class_info_index vtables incl unresolved catalog vtables), max 64 dwords, stops at first non-zero non-function pointer; slot0==0 allowed; may still include adjacent code-pointer tables if catalog missed a vtable boundary.",
            ]}
    ap = OUT / "auto_names_summary.json"
    ap.write_text(json.dumps(asum, indent=2, sort_keys=True) + "\n", encoding="utf-8")
    manifest["auto_names_summary"] = {"file": ap.name, "bytes": ap.stat().st_size, "sha256": sha256_file(ap)}

    # modules
    MOD_COLS = ["binary", "function_addr", "function_addr_hex", "function_name", "module_bucket",
                "class_name", "class_id", "method", "confidence", "witness", "source"]
    minfo = write_tsv(OUT / "function_modules.tsv", MOD_COLS, all_modules)
    manifest["function_modules"] = minfo
    msum = {"schema": "ac4-wp3-function-modules-summary/1", "output": minfo, "rows": len(all_modules),
            "by_binary": module_summaries,
            "limits": ["All tags are heuristic class->bucket mappings via prior catalogs; no new semantic classification.",
                       "Functions with no vtable/descriptor/heuristic class candidate are left untagged (unmatched counts above)."]}
    mpth = OUT / "function_modules_summary.json"
    mpth.write_text(json.dumps(msum, indent=2, sort_keys=True) + "\n", encoding="utf-8")
    manifest["function_modules_summary"] = {"file": mpth.name, "bytes": mpth.stat().st_size, "sha256": sha256_file(mpth)}
    return asum, msum


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    manifest = {"schema": "ac4-wp3-build-manifest/1", "tool": "build_index.py", "tool_sha256": sha256_file(Path(__file__))}
    print("building unified ledgers...", flush=True)
    lsum = build_ledgers(manifest)
    print("building class info index...", flush=True)
    csum = build_class_index(manifest)
    print("building services index...", flush=True)
    ssum = build_services_index()
    csum["services"] = ssum
    manifest["services_index"] = ssum["output"]
    cs = OUT / "class_service_summary.json"
    cs.write_text(json.dumps(csum, indent=2, sort_keys=True) + "\n", encoding="utf-8")
    manifest["class_service_summary"] = {"file": cs.name, "bytes": cs.stat().st_size, "sha256": sha256_file(cs)}
    print("building auto names + module tags...", flush=True)
    # read class rows back from our own written index (authoritative row set)
    class_rows = read_tsv(OUT / "class_info_index.tsv")
    asum, msum = build_auto_names(manifest, class_rows)
    manifest["inputs"] = {
        "v2_ledgers": {"sp": V2_SP_SHA, "mp": V2_MP_SHA},
        "baseline_funcs": {b: sha256_file(ROOT / "work" / "wp0" / "baseline" / f"funcs-{b}.tsv") for b in ("sp", "mp")},
        "prior_art": {
            "id_names.tsv": sha256_file(P_IDNAMES), "class-info-map.tsv": sha256_file(P_CIM),
            "classes.csv": sha256_file(P_CLASSES), "services.csv": sha256_file(P_SERVICES),
            "mp_classes.csv": sha256_file(P_MP_CLASSES), "mp_services.csv": sha256_file(P_MP_SERVICES),
            "SUBSYSTEMS.json": sha256_file(P_SUBSYS),
        },
        "pe_binaries": {"sp": sha256_file(SP_EXE), "mp": sha256_file(MP_EXE)},
    }
    bm = OUT / "build-manifest.json"
    bm.write_text(json.dumps(manifest, indent=2, sort_keys=True) + "\n", encoding="utf-8")
    print(json.dumps({"ledger_totals": lsum["totals"], "class_rows": csum["rows"], "service_rows": ssum["rows"],
                      "auto_rows": asum["rows"], "module_rows": msum["rows"]}, indent=1))


if __name__ == "__main__":
    main()
