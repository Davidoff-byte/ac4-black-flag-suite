#!/usr/bin/env python3
"""decomp_query.py - bounded retrieval CLI over the WP-3 unified ledgers/indexes.

Read-only. Reads TSVs from D:\\AC4-RE\\decomp\\index\\wp3 (override with --index-dir).
Deterministic output (sorted by binary, address). All facts carry provenance columns copied
from the index (status, source_file, v2_row, source/witness, confidence).

Examples:
  python decomp_query.py --addr 0x009D396E --binary mp
  python decomp_query.py --name sub_401000 --binary mp
  python decomp_query.py --class ActionUnspawn --limit 10
  python decomp_query.py --string Mission --limit 10
  python decomp_query.py --xref 0x009D396E --binary mp
  python decomp_query.py --substr Grand --limit 10
  python decomp_query.py --module mission-domino --limit 10
  python decomp_query.py --addr 0x026BDD88 --json --limit 5
"""
from __future__ import annotations

import argparse, csv, json, sys
from collections import Counter, defaultdict
from pathlib import Path

DEFAULT_INDEX = Path(r"D:\AC4-RE\decomp\index\wp3")
csv.field_size_limit(1 << 30)


def intval(s):
    s = str(s).strip()
    if not s:
        return None
    if s.lower().startswith("0x"):
        return int(s, 16)
    return int(s, 10)


class Index:
    def __init__(self, index_dir: Path):
        self.dir = index_dir
        self._cache = {}

    def _path(self, name):
        p = self.dir / name
        if not p.is_file():
            raise SystemExit(f"missing index file: {p}")
        return p

    def tsv(self, name):
        if name in self._cache:
            return self._cache[name]
        p = self._path(name)
        with open(p, encoding="utf-8", newline="") as f:
            r = csv.reader(f, delimiter="\t", quoting=csv.QUOTE_NONE)
            header = next(r)
            rows = list(r)
        self._cache[name] = (header, rows)
        return header, rows

    def ledger(self, binary):
        key = f"ledger-{binary}"
        if key in self._cache:
            return self._cache[key]
        h, rows = self.tsv(f"ledger-{binary}-unified.tsv")
        idx = {c: i for i, c in enumerate(h)}
        want = ["address", "address_hex", "rva", "section", "module", "size_upper_bound", "size_actual",
                "name", "auto_name", "signature", "params", "source_file", "body_lines", "file_sha256",
                "status", "error", "v2_row"]
        w = [idx[c] for c in want]
        out = [tuple(r[i] for i in w) for r in rows]
        self._cache[key] = (want, out)
        return want, out

    def auto_names(self):
        key = "_auto"
        if key in self._cache:
            return self._cache[key]
        h, rows = self.tsv("auto_names.tsv")
        idx = {c: i for i, c in enumerate(h)}
        cols = ["binary", "function_addr", "function_addr_hex", "candidate_name", "class_name", "class_id",
                "vtable_va", "descriptor_va", "slot_index", "confidence", "evidence", "source"]
        w = [idx[c] for c in cols]
        out = []
        for r in rows:
            d = {c: r[i] for c, i in zip(cols, w)}
            d["_fa"] = int(d["function_addr"])
            out.append(d)
        self._cache[key] = out
        return out

    def class_rows(self, binary=None):
        h, rows = self.tsv("class_info_index.tsv")
        idx = {c: i for i, c in enumerate(h)}
        cols = h
        out = []
        for r in rows:
            if binary and r[idx["binary"]] != binary:
                continue
            out.append({c: r[idx[c]] for c in cols})
        return out

    def service_rows(self, binary=None):
        h, rows = self.tsv("services_index.tsv")
        idx = {c: i for i, c in enumerate(h)}
        out = []
        for r in rows:
            if binary and r[idx["binary"]] != binary:
                continue
            out.append({c: r[idx[c]] for c in cols_services})
        return out

    def strings(self, binary):
        key = f"strings-{binary}"
        if key in self._cache:
            return self._cache[key]
        h, rows = self.tsv(f"strings-{binary}.tsv")
        out = []
        for r in rows:
            out.append({"binary": r[0], "string_va": r[1], "string_va_hex": r[2], "length": r[3],
                        "type": r[4], "text": r[5], "_va": int(r[1])})
        self._cache[key] = out
        return out

    def func_strings(self, binary):
        key = f"fstr-{binary}"
        if key in self._cache:
            return self._cache[key]
        h, rows = self.tsv(f"function_strings-{binary}.tsv")
        out = []
        for r in rows:
            out.append({"binary": r[0], "function_addr": r[1], "function_addr_hex": r[2],
                        "function_name": r[3], "string_va": r[4], "string_va_hex": r[5],
                        "ref_count": r[6], "first_from_ea_hex": r[7], "xref_type": r[8],
                        "string_text": r[9], "_fa": int(r[1]), "_sva": int(r[4])})
        self._cache[key] = out
        return out

    def xrefs(self):
        key = "_xrefs"
        if key in self._cache:
            return self._cache[key]
        h, rows = self.tsv("function_xrefs.tsv")
        idx = {c: i for i, c in enumerate(h)}
        cols = ["binary", "caller_addr", "caller_addr_hex", "caller_name", "callee_addr", "callee_addr_hex",
                "callee_name", "xref_kind", "ref_count", "first_from_ea_hex", "xref_types"]
        by_caller = defaultdict(list)
        by_callee = defaultdict(list)
        for r in rows:
            d = {c: r[idx[c]] for c in cols}
            b = d["binary"]
            ca = int(d["caller_addr"])
            ce = int(d["callee_addr"])
            by_caller[(b, ca)].append(d)
            by_callee[(b, ce)].append(d)
        self._cache[key] = (by_caller, by_callee)
        return by_caller, by_callee

    def modules(self):
        key = "_mods"
        if key in self._cache:
            return self._cache[key]
        h, rows = self.tsv("function_modules.tsv")
        idx = {c: i for i, c in enumerate(h)}
        cols = ["binary", "function_addr", "function_addr_hex", "function_name", "module_bucket",
                "class_name", "class_id", "method", "confidence", "witness", "source"]
        out = []
        for r in rows:
            d = {c: r[idx[c]] for c in cols}
            d["_fa"] = int(d["function_addr"])
            out.append(d)
        self._cache[key] = out
        return out


cols_services = ["binary", "kind", "id_hex", "id_dec", "name", "name_source", "resolution",
                 "owner", "count", "witness", "note", "source_catalog", "source_line"]
cols_ledger = ["address", "address_hex", "rva", "section", "module", "size_upper_bound", "size_actual",
               "name", "auto_name", "signature", "params", "source_file", "body_lines", "file_sha256",
               "status", "error", "v2_row"]


def trunc(s, n=180):
    s = str(s)
    return s if len(s) <= n else s[: n - 3] + "..."


def ledger_dict(binary, row):
    d = dict(zip(cols_ledger, row))
    d["binary"] = binary
    d["_addr"] = int(d["address"])
    return d


def find_functions(ix: Index, binary, addr=None, name=None):
    out = []
    bins = [binary] if binary else ["sp", "mp"]
    for b in bins:
        _, rows = ix.ledger(b)
        for r in rows:
            d = ledger_dict(b, r)
            if addr is not None and d["_addr"] == addr:
                return b, d  # exact address per binary
            if name is not None and d["name"].lower() == name.lower():
                out.append((b, d))
    if addr is not None:
        return None, None
    return bins, out


def resolve_target(ix: Index, target, binary):
    addr = None
    name = None
    t = target.strip()
    try:
        addr = intval(t)
    except ValueError:
        name = t
    if addr is not None:
        b, d = find_functions(ix, binary, addr=addr)
        if d:
            return b, d
        # maybe a name? no
        return None, None
    bins = [binary] if binary else ["sp", "mp"]
    for b in bins:
        _, rows = ix.ledger(b)
        for r in rows:
            dd = ledger_dict(b, r)
            if dd["name"].lower() == name.lower():
                return b, dd
    return None, None


def singleton_bins(binary):
    return [binary] if binary else ["sp", "mp"]


def cmd_addr(ix: Index, args):
    addr = intval(args.addr)
    out = {"query": "addr", "addr": f"0x{addr:08X}", "limit": args.limit, "results": {}}
    res = out["results"]
    for b in singleton_bins(args.binary):
        entry = {}
        _, rows = ix.ledger(b)
        fn = None
        for r in rows:
            if int(r[0]) == addr:
                fn = ledger_dict(b, r)
                break
        if fn:
            entry["function"] = fn
            by_caller, by_callee = ix.xrefs()
            callers = sorted(by_callee.get((b, addr), []), key=lambda x: (int(x["caller_addr"]), x["xref_kind"]))
            callees = sorted(by_caller.get((b, addr), []), key=lambda x: (int(x["callee_addr"]), x["xref_kind"]))
            entry["callers_total"] = len(callers)
            entry["callers"] = callers[: args.limit]
            entry["callees_total"] = len(callees)
            entry["callees"] = callees[: args.limit]
            fs = [x for x in ix.func_strings(b) if x["_fa"] == addr]
            fs.sort(key=lambda x: (x["_sva"], x["first_from_ea_hex"]))
            entry["strings_total"] = len(fs)
            entry["strings"] = fs[: args.limit]
            cands = [x for x in ix.auto_names() if x["binary"] == b and x["_fa"] == addr]
            prio = {"exact_vtable_slot": 0, "descriptor_table": 1, "heuristic": 2, "library_import": 3, "rtti": 4}
            cands.sort(key=lambda x: (prio.get(x["confidence"], 9), x["vtable_va"], x["slot_index"], x["candidate_name"]))
            entry["auto_name_candidates_total"] = len(cands)
            entry["auto_name_candidates"] = cands[: args.limit]
            mt_all = [x for x in ix.modules() if x["binary"] == b and x["_fa"] == addr]
            entry["module_tags_total"] = len(mt_all)
            entry["module_tags"] = mt_all[: args.limit]
        # class index matches by class_info_va / vtable_va
        cm = [c for c in ix.class_rows(b) if c["class_info_va"] and int(c["class_info_va"], 16) == addr]
        vm = [c for c in ix.class_rows(b) if c["vtable_va"] and int(c["vtable_va"], 16) == addr]
        sm = [s for s in ix.strings(b) if s["_va"] == addr]
        if cm:
            entry["class_info_records_total"] = len(cm)
            entry["class_info_records"] = cm[: args.limit]
        if vm:
            entry["vtable_records_total"] = len(vm)
            entry["vtable_records"] = vm[: args.limit]
        if cm or vm:
            prio = {"exact_vtable_slot": 0, "descriptor_table": 1, "heuristic": 2, "library_import": 3, "rtti": 4}
            vc = [x for x in ix.auto_names() if x["binary"] == b and
                  ((x["vtable_va"] and int(x["vtable_va"], 16) == addr) or
                   (x["descriptor_va"] and int(x["descriptor_va"], 16) == addr))]
            vc.sort(key=lambda x: (prio.get(x["confidence"], 9), x["_fa"], x["slot_index"], x["candidate_name"]))
            entry["vtable_candidates_total"] = len(vc)
            entry["vtable_candidates"] = vc[: args.limit]
        if sm:
            entry["string_records_total"] = len(sm)
            entry["string_records"] = sm[: args.limit]
        if entry:
            list_pairs = (("callers", "callers_total"), ("callees", "callees_total"), ("strings", "strings_total"),
                          ("auto_name_candidates", "auto_name_candidates_total"), ("module_tags", "module_tags_total"),
                          ("class_info_records", "class_info_records_total"), ("vtable_records", "vtable_records_total"),
                          ("vtable_candidates", "vtable_candidates_total"), ("string_records", "string_records_total"))
            entry["truncated"] = any(k in entry and t in entry and entry[t] > len(entry[k]) for k, t in list_pairs)
            entry["sections_truncated"] = sorted(k for k, t in list_pairs if k in entry and t in entry and entry[t] > len(entry[k]))
            res[b] = entry
    out["truncated"] = any(e.get("truncated") for e in res.values())
    return out


def cmd_name_or_substr(ix: Index, args, substr=False):
    pat = args.substr if substr else args.name
    matches = []
    for b in singleton_bins(args.binary):
        _, rows = ix.ledger(b)
        for r in rows:
            d = ledger_dict(b, r)
            ok = (pat.lower() in d["name"].lower()) if substr else (d["name"].lower() == pat.lower())
            if ok:
                matches.append((b, d))
    matches.sort(key=lambda x: (0 if x[0] == "sp" else 1, x[1]["_addr"]))
    total = len(matches)
    lim = args.limit
    auto = ix.auto_names() if args.xref is not None else None
    out_rows = []
    nested_truncated = False
    for b, d in matches[:lim]:
        item = {"binary": b, "function": d}
        if auto is not None:
            by_caller, by_callee = ix.xrefs()
            cands = [x for x in auto if x["binary"] == b and x["_fa"] == d["_addr"]]
            prio = {"exact_vtable_slot": 0, "descriptor_table": 1, "heuristic": 2, "library_import": 3, "rtti": 4}
            cands.sort(key=lambda x: (prio.get(x["confidence"], 9), x["vtable_va"], x["slot_index"], x["candidate_name"]))
            callers_all = sorted(by_callee.get((b, d["_addr"]), []), key=lambda x: int(x["caller_addr"]))
            callees_all = sorted(by_caller.get((b, d["_addr"]), []), key=lambda x: int(x["callee_addr"]))
            item["auto_name_candidates_total"] = len(cands)
            item["auto_name_candidates_shown"] = len(cands[:lim])
            item["auto_name_candidates"] = cands[:lim]
            item["callers_total"] = len(callers_all)
            item["callers_shown"] = len(callers_all[:lim])
            item["callers"] = callers_all[:lim]
            item["callees_total"] = len(callees_all)
            item["callees_shown"] = len(callees_all[:lim])
            item["callees"] = callees_all[:lim]
            item["auto_name_candidates_truncated"] = len(cands) > lim
            item["callers_truncated"] = len(callers_all) > lim
            item["callees_truncated"] = len(callees_all) > lim
            if len(cands) > lim or len(callers_all) > lim or len(callees_all) > lim:
                nested_truncated = True
        out_rows.append(item)
    return {"query": "substr" if substr else "name", "pattern": pat,
            "binary": args.binary, "limit": lim, "total_matches": total,
            "matches_shown": len(out_rows), "truncated": (total > lim) or nested_truncated,
            "matches_truncated": total > lim, "nested_truncated": nested_truncated,
            "results": out_rows}


def cmd_xref(ix: Index, args, target=None):
    if target is None:
        target = args.xref
    if not target:
        raise SystemExit("--xref requires a target address/name, or combine with --addr/--name")
    b, fn = resolve_target(ix, target, args.binary)
    if not fn:
        return {"query": "xref", "target": target, "resolved": False, "results": {}}

    addr = fn["_addr"]
    by_caller, by_callee = ix.xrefs()
    callers = sorted(by_callee.get((b, addr), []), key=lambda x: (int(x["caller_addr"]), x["xref_kind"]))
    callees = sorted(by_caller.get((b, addr), []), key=lambda x: (int(x["callee_addr"]), x["xref_kind"]))
    lim = args.limit
    callers_s = callers[:lim]
    callees_s = callees[:lim]
    return {"query": "xref", "target": target, "resolved": True, "binary": b, "function": fn,
            "limit": lim, "callers_total": len(callers), "callers_shown": len(callers_s), "callers": callers_s,
            "callees_total": len(callees), "callees_shown": len(callees_s), "callees": callees_s,
            "truncated": len(callers) > lim or len(callees) > lim}


def cmd_class(ix: Index, args):
    pat = args.klass.lower()
    lim = args.limit
    res = {}
    total = 0
    auto = ix.auto_names()
    for b in singleton_bins(args.binary):
        crows = [c for c in ix.class_rows(b) if pat in c["name"].lower() and c["resolution"] != "unresolved_prior_vtable_catalog"]
        crows.sort(key=lambda c: (int(c["class_id"]) if c["class_id"] else -1, c["class_info_va"], c["vtable_va"]))
        total += len(crows)
        if not crows:
            continue
        # candidate functions associated with matching classes: count FULL set before applying --limit
        names = {c["name"] for c in crows}
        cids = {c["class_id"] for c in crows}
        cands_all = [x for x in auto if x["binary"] == b and (x["class_name"] in names or x["class_id"] in cids)
                     and x["confidence"] != "library_import"]
        prio = {"exact_vtable_slot": 0, "descriptor_table": 1, "heuristic": 2, "library_import": 3, "rtti": 4}
        cands_all.sort(key=lambda x: (x["_fa"], prio.get(x["confidence"], 9), x["vtable_va"], x["slot_index"], x["candidate_name"]))
        cands_shown = cands_all[:lim]
        svc_all = [s for s in ix.service_rows(b) if pat in s["name"].lower()]
        svc_all.sort(key=lambda s: (s["kind"], int(s["id_dec"]) if s["id_dec"] else -1, s["name"]))
        svc_shown = svc_all[:lim]
        res[b] = {"classes_total": len(crows), "classes_shown": len(crows[:lim]),
                  "classes": crows[:lim], "classes_truncated": len(crows) > lim,
                  "candidate_functions_total": len({x["_fa"] for x in cands_all}),
                  "candidate_functions_shown": len({x["_fa"] for x in cands_shown}),
                  "candidate_rows_total": len(cands_all),
                  "candidate_rows_shown": len(cands_shown),
                  "candidate_functions": cands_shown,
                  "candidate_truncated": len(cands_all) > lim,
                  "services_matching_total": len(svc_all), "services_shown": len(svc_shown),
                  "services": svc_shown, "services_truncated": len(svc_all) > lim}
    class_truncated = total > lim
    cand_truncated = any(e["candidate_truncated"] for e in res.values())
    svc_truncated = any(e["services_truncated"] for e in res.values())
    return {"query": "class", "pattern": args.klass, "binary": args.binary, "limit": lim,
            "total_classes": total, "classes_shown": sum(e["classes_shown"] for e in res.values()),
            "truncated": class_truncated or cand_truncated or svc_truncated,
            "classes_truncated": class_truncated, "candidate_truncated": cand_truncated,
            "candidate_functions_total": sum(e["candidate_functions_total"] for e in res.values()),
            "candidate_functions_shown": sum(e["candidate_functions_shown"] for e in res.values()),
            "candidate_rows_total": sum(e["candidate_rows_total"] for e in res.values()),
            "candidate_rows_shown": sum(e["candidate_rows_shown"] for e in res.values()),
            "services_truncated": svc_truncated, "results": res}


def cmd_string(ix: Index, args):
    pat = args.string.lower()
    lim = args.limit
    res = {}
    total = 0
    for b in singleton_bins(args.binary):
        strs = [s for s in ix.strings(b) if pat in s["text"].lower()]
        strs.sort(key=lambda s: s["_va"])
        total += len(strs)
        if not strs:
            continue
        fstr = ix.func_strings(b)
        by_sva = defaultdict(list)
        for f in fstr:
            by_sva[f["_sva"]].append(f)
        items = []
        for s in strs[:lim]:
            refs_all = sorted(by_sva.get(s["_va"], []), key=lambda x: x["_fa"])
            refs_shown = refs_all[:lim]
            items.append({"string": {"string_va": s["string_va"], "string_va_hex": s["string_va_hex"],
                                     "length": s["length"], "type": s["type"], "text": s["text"]},
                          "ref_functions_total": len(refs_all), "ref_functions_shown": len(refs_shown),
                          "ref_functions": refs_shown, "refs_truncated": len(refs_all) > lim})
        res[b] = {"strings_total": len(strs), "strings_shown": len(items),
                  "strings_truncated": len(strs) > lim,
                  "refs_truncated": any(it["refs_truncated"] for it in items), "items": items}
    str_truncated = any(e["strings_truncated"] for e in res.values())
    refs_truncated = any(e["refs_truncated"] for e in res.values())
    return {"query": "string", "pattern": args.string, "binary": args.binary, "limit": lim,
            "total_matches": total, "strings_shown": sum(e["strings_shown"] for e in res.values()),
            "truncated": (total > lim) or str_truncated or refs_truncated,
            "strings_truncated": str_truncated, "refs_truncated": refs_truncated, "results": res}


def cmd_module(ix: Index, args):
    pat = args.module.lower()
    lim = args.limit
    mods = ix.modules()
    res = {}
    total = 0
    for b in singleton_bins(args.binary):
        tagged = [m for m in mods if m["binary"] == b and pat in m["module_bucket"].lower()]
        tagged.sort(key=lambda m: (m["_fa"], m["module_bucket"]))
        # section-derived module match (e.g. --module text)
        sec_hits = []
        if any(pat in m.lower() for m in ("text",)):
            _, rows = ix.ledger(b)
            for r in rows:
                if pat in r[4].lower():
                    sec_hits.append(ledger_dict(b, r))
        total_b = len({m["_fa"] for m in tagged}) + (len(sec_hits) if not tagged else 0)
        bucket_counts = dict(sorted(Counter(m["module_bucket"] for m in tagged).items()))
        total += total_b
        sample = tagged[:lim] if tagged else [{"binary": b, "function": h} for h in sec_hits[:lim]]
        res[b] = {"tagged_functions_total": len({m["_fa"] for m in tagged}) if tagged else len(sec_hits),
                  "bucket_counts": bucket_counts if tagged else ({f"section_module:{sec_hits[0]['module']}": len(sec_hits)} if sec_hits else {}),
                  "rows_sample": sample, "samples_shown": len(sample), "samples_truncated": total_b > lim,
                  "mode": "semantic_bucket_tags_heuristic" if tagged else "section_module_exact"}
    return {"query": "module", "pattern": args.module, "binary": args.binary, "limit": lim,
            "total_functions": total, "rows_shown": sum(e["samples_shown"] for e in res.values()),
            "truncated": total > lim, "results": res}


def print_human(obj):
    q = obj.get("query")
    if q == "addr":
        print(f"QUERY addr {obj['addr']} limit={obj['limit']} truncated={obj.get('truncated', False)}")
        if not obj["results"]:
            print("no match in unified ledgers/indexes")
        for b, e in obj["results"].items():
            if "function" in e:
                fn = e["function"]
                print(f"[{b}] FUNCTION {fn['address_hex']} {fn['name']} status={fn['status']} module={fn['module']} "
                      f"size={fn['size_upper_bound']} auto_name={fn['auto_name']} v2_row={fn['v2_row']}")
                print(f"  signature: {trunc(fn['signature'], 200)}")
                print(f"  source: {fn['source_file'] or '-'} lines={fn['body_lines']} sha256={fn['file_sha256'] or '-'}")
                if fn["error"]:
                    print(f"  error: {fn['error']}")
                print(f"  callers={e['callers_total']} callees={e['callees_total']} strings={e['strings_total']} "
                      f"auto_name_candidates={e['auto_name_candidates_total']}")
                for x in e["callers"]:
                    print(f"    caller {x['caller_addr_hex']} {x['caller_name']} kind={x['xref_kind']} n={x['ref_count']} from={x['first_from_ea_hex']}")
                for x in e["callees"]:
                    print(f"    callee {x['callee_addr_hex']} {x['callee_name']} kind={x['xref_kind']} n={x['ref_count']} from={x['first_from_ea_hex']}")
                for x in e["strings"]:
                    print(f"    string {x['string_va_hex']} from={x['first_from_ea_hex']} n={x['ref_count']} text={trunc(x['string_text'], 120)}")
                for x in e["auto_name_candidates"]:
                    print(f"    candidate {x['candidate_name']} confidence={x['confidence']} vtable={x['vtable_va']} "
                          f"descriptor={x['descriptor_va']} slot={x['slot_index']} src={x['source']}")
                for x in e["module_tags"]:
                    print(f"    module_tag {x['module_bucket']} class={x['class_name']} confidence={x['confidence']} src={x['source']}")
            for c in e.get("class_info_records", []):
                print(f"[{b}] CLASS_INFO ci={c['class_info_va']} vt={c['vtable_va'] or '-'} id={c['class_id']} name={c['name']} "
                      f"size={c['size']} resolution={c['resolution']} subsystem={c['subsystem']} witness={trunc(c['witness'], 160)}")
            for c in e.get("vtable_records", []):
                print(f"[{b}] VTABLE vt={c['vtable_va']} ci={c['class_info_va'] or '-'} id={c['class_id']} name={c['name']} "
                      f"resolution={c['resolution']} source={trunc(c['source'], 160)} witness={trunc(c['witness'], 160)}")
            for s in e.get("string_records", []):
                print(f"[{b}] STRING va={s['string_va_hex']} len={s['length']} type={s['type']} text={trunc(s['text'], 160)}")
            if "vtable_candidates_total" in e:
                vtot = e["vtable_candidates_total"]
                vshow = len(e["vtable_candidates"])
                print(f"[{b}] related auto-name candidate rows={vtot} showing={vshow} of {vtot} truncated={vtot > vshow}")
                for x in e["vtable_candidates"]:
                    print(f"    fn {x['function_addr_hex']} candidate={x['candidate_name']} confidence={x['confidence']} "
                          f"vtable={x['vtable_va'] or '-'} descriptor={x['descriptor_va'] or '-'} slot={x['slot_index'] or '-'}")
        return
    if q in ("name", "substr"):
        print(f"QUERY {q} pattern={obj['pattern']!r} binary={obj['binary'] or 'both'} total={obj['total_matches']} limit={obj['limit']} truncated={obj['truncated']} "
              f"showing={obj.get('matches_shown', len(obj['results']))} of {obj['total_matches']} matches_truncated={obj.get('matches_truncated', False)} nested_truncated={obj.get('nested_truncated', False)}")
        for it in obj["results"]:
            fn = it["function"]
            print(f"[{it['binary']}] {fn['address_hex']} {fn['name']} status={fn['status']} module={fn['module']} "
                  f"size={fn['size_upper_bound']} source={fn['source_file'] or '-'} line={fn['v2_row']} sig={trunc(fn['signature'], 120)}")
            for x in it.get("auto_name_candidates", [])[:3]:
                print(f"    candidate {x['candidate_name']} confidence={x['confidence']} src={x['source']}")
            if "callers_total" in it:
                print(f"    xrefs: callers={it['callers_total']} callees={it['callees_total']} callers_shown={len(it['callers'])} callees_shown={len(it['callees'])} "
                      f"auto_name_candidates_total={it.get('auto_name_candidates_total', 0)} auto_name_candidates_shown={len(it.get('auto_name_candidates', []))}")
                for x in it["callers"][:5]:
                    print(f"    caller {x['caller_addr_hex']} {x['caller_name']} kind={x['xref_kind']} n={x['ref_count']}")
                for x in it["callees"][:5]:
                    print(f"    callee {x['callee_addr_hex']} {x['callee_name']} kind={x['xref_kind']} n={x['ref_count']}")
        return
    if q == "xref":
        if not obj["resolved"]:
            print(f"QUERY xref target={obj['target']!r}: not resolved in unified ledger")
            return
        fn = obj["function"]
        print(f"QUERY xref target={obj['target']!r} -> [{obj['binary']}] {fn['address_hex']} {fn['name']} limit={obj['limit']} "
              f"truncated={obj['truncated']} callers_showing={len(obj['callers'])} of {obj['callers_total']} callees_showing={len(obj['callees'])} of {obj['callees_total']}")
        print(f"  callers_total={obj['callers_total']} callees_total={obj['callees_total']}")
        for x in obj["callers"]:
            print(f"  caller {x['caller_addr_hex']} {x['caller_name']} kind={x['xref_kind']} n={x['ref_count']} from={x['first_from_ea_hex']}")
        for x in obj["callees"]:
            print(f"  callee {x['callee_addr_hex']} {x['callee_name']} kind={x['xref_kind']} n={x['ref_count']} from={x['first_from_ea_hex']}")
        return
    if q == "class":
        print(f"QUERY class pattern={obj['pattern']!r} binary={obj['binary'] or 'both'} total_classes={obj['total_classes']} limit={obj['limit']} truncated={obj['truncated']} "
              f"classes_truncated={obj['classes_truncated']} candidate_truncated={obj['candidate_truncated']} classes_shown={obj['classes_shown']} of {obj['total_classes']} "
              f"candidate_functions_total={obj['candidate_functions_total']} candidate_functions_shown={obj['candidate_functions_shown']} candidate_rows_total={obj['candidate_rows_total']} candidate_rows_shown={obj['candidate_rows_shown']} of {obj['candidate_rows_total']}")
        for b, e in obj["results"].items():
            print(f"[{b}] classes_total={e['classes_total']} candidate_functions_total={e['candidate_functions_total']} services_matching_total={e['services_matching_total']} "
                  f"candidate_rows_total={e['candidate_rows_total']} candidate_rows_shown={e['candidate_rows_shown']} candidate_functions_shown={e['candidate_functions_shown']} "
                  f"candidate_truncated={e['candidate_truncated']} classes_shown={e['classes_shown']} services_shown={e['services_shown']} "
                  f"truncated={e['classes_truncated'] or e['candidate_truncated'] or e['services_truncated']}")
            for c in e["classes"]:
                print(f"  class id={c['class_id']} id_hex={c['class_id_hex']} name={c['name']} ci={c['class_info_va'] or '-'} "
                      f"vt={c['vtable_va'] or '-'} size={c['size'] or '-'} res={c['resolution']} subsystem={c['subsystem']}")
                print(f"    source={trunc(c['source'], 180)}")
                print(f"    witness={trunc(c['witness'], 200)}")
            for x in e["candidate_functions"]:
                print(f"  fn {x['function_addr_hex']} candidate={x['candidate_name']} conf={x['confidence']} vt={x['vtable_va'] or '-'} slot={x['slot_index'] or '-'} desc={x['descriptor_va'] or '-'}")
            for s in e["services"]:
                print(f"  service kind={s['kind']} id={s['id_hex'] or '-'} name={s['name']} res={s['resolution']} witness={trunc(s['witness'], 120)}")
        return
    if q == "string":
        print(f"QUERY string pattern={obj['pattern']!r} binary={obj['binary'] or 'both'} total={obj['total_matches']} limit={obj['limit']} truncated={obj['truncated']} "
              f"showing={obj['strings_shown']} of {obj['total_matches']} strings_truncated={obj['strings_truncated']} refs_truncated={obj['refs_truncated']}")
        for b, e in obj["results"].items():
            print(f"[{b}] strings_total={e['strings_total']} showing={e['strings_shown']} of {e['strings_total']} strings_truncated={e['strings_truncated']} refs_truncated={e['refs_truncated']}")
            for it in e["items"]:
                s = it["string"]
                print(f"  string {s['string_va_hex']} len={s['length']} type={s['type']} text={trunc(s['text'], 160)} refs={it['ref_functions_total']}")
                if it.get("refs_truncated"):
                    print(f"    refs_showing={it['ref_functions_shown']} of {it['ref_functions_total']}")
                for f in it["ref_functions"]:
                    print(f"    ref {f['function_addr_hex']} {f['function_name']} from={f['first_from_ea_hex']} n={f['ref_count']}")
        return
    if q == "module":
        print(f"QUERY module pattern={obj['pattern']!r} binary={obj['binary'] or 'both'} total_functions={obj['total_functions']} limit={obj['limit']} truncated={obj['truncated']} "
              f"rows_shown={obj['rows_shown']} of {obj['total_functions']}")
        for b, e in obj["results"].items():
            print(f"[{b}] mode={e['mode']} total={e['tagged_functions_total']} buckets={e['bucket_counts']} showing={e['samples_shown']} of {e['tagged_functions_total']} samples_truncated={e['samples_truncated']}")
            for x in e["rows_sample"]:
                if "function" in x:
                    fn = x["function"]
                    print(f"  {fn['address_hex']} {fn['name']} module={fn['module']} status={fn['status']} source={fn['source_file'] or '-'} v2_row={fn['v2_row']}")
                else:
                    print(f"  {x['function_addr_hex']} {x['function_name']} bucket={x['module_bucket']} conf={x['confidence']} class={x['class_name']} src={x['source']}")
        return
    print(json.dumps(obj, ensure_ascii=False, indent=1))


def main(argv=None):
    ap = argparse.ArgumentParser(description="Bounded query CLI for AC4 WP-3 unified decomp index.")
    ap.add_argument("--addr", help="address (0x... or decimal): function/class_info/vtable/string")
    ap.add_argument("--name", help="exact function name (case-insensitive)")
    ap.add_argument("--substr", help="case-insensitive substring on function names")
    ap.add_argument("--class", dest="klass", help="case-insensitive substring on class names")
    ap.add_argument("--string", help="case-insensitive substring on string texts")
    ap.add_argument("--xref", nargs="?", const="", default=None,
                    help="target address/name to list callers/callees; with --addr/--name augments lookup")
    ap.add_argument("--module", help="subsystem bucket substring (function_modules) or section-derived module label")
    ap.add_argument("--binary", choices=["sp", "mp"], help="restrict to one binary (default both)")
    ap.add_argument("--limit", type=int, default=20, help="max rows per section (default 20, max 500)")
    ap.add_argument("--json", action="store_true", help="JSON output")
    ap.add_argument("--index-dir", default=str(DEFAULT_INDEX), help="index directory override")
    args = ap.parse_args(argv)
    if args.limit < 1:
        ap.error("--limit must be >= 1")
    args.limit = min(args.limit, 500)
    actions = [args.addr is not None, args.name is not None, args.substr is not None,
               args.klass is not None, args.string is not None,
               args.xref not in (None, ""), args.module is not None]
    if sum(bool(x) for x in actions) != 1:
        ap.error("specify exactly one primary query: --addr, --name, --substr, --class, --string, --xref TARGET, or --module")
    ix = Index(Path(args.index_dir))
    if args.addr is not None:
        obj = cmd_addr(ix, args)
    elif args.name is not None:
        obj = cmd_name_or_substr(ix, args, substr=False)
    elif args.substr is not None:
        obj = cmd_name_or_substr(ix, args, substr=True)
    elif args.klass is not None:
        obj = cmd_class(ix, args)
    elif args.string is not None:
        obj = cmd_string(ix, args)
    elif args.xref not in (None, ""):
        obj = cmd_xref(ix, args)
    else:
        obj = cmd_module(ix, args)
    obj["provenance_note"] = "rows copied from D:\\AC4-RE\\decomp\\index\\wp3 indexes (WP-3); auto_names are candidates only"
    if args.json:
        print(json.dumps(obj, ensure_ascii=False, indent=1, sort_keys=True))
    else:
        print_human(obj)
    return 0


if __name__ == "__main__":
    sys.exit(main())
