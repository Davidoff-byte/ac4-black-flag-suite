#!/usr/bin/env python3
"""T-003 â€” build the AC4 Black Flag forge catalog (all 62 forges, index-level).

Outputs (under the project dir):
  extracted/catalog/forge_entries.tsv   one row per forge index entry
  extracted/catalog/type_hashes.tsv     type-hash -> resolved name table
  extracted/catalog/forges_summary.tsv  one row per archive + total rows
  work/t003/info/<archive>.info.{txt,err.txt}   direct `forge_probe.py info` runs
  work/t003/progress.txt                progress log (appended)

Read-only on the game install. Run:
  py -I -B tools/build_forge_catalog.py
"""
from __future__ import annotations

import argparse
import os
import struct
import subprocess
import sys
import time
import zlib

sys.dont_write_bytecode = True

HERE = os.path.dirname(os.path.abspath(__file__))
PROJECT = os.path.dirname(HERE)
sys.path.insert(0, HERE)
import forge_probe as fp        # noqa: E402  (unmodified BF-RW copy)
import forge_v26                # noqa: E402  (v26 compat reader, this project)

DEFAULT_INSTALL = r"D:\SteamLibrary\steamapps\common\Assassin's Creed IV Black Flag"
DEFAULT_HASHES = r"D:\AC4-RE\ac4tweaker\hashes\Hashes.hl"
DEFAULT_FORGE_NAMES = r"D:\Default Project\projects\assassins-creed\bf-coop\tools\forge_names.txt"


def clean(s: str) -> str:
    return s.replace("\t", " ").replace("\r", " ").replace("\n", " ").strip()


def esc(s: str) -> str:
    """TSV-safe ASCII escape for decoded name strings.

    Printable ASCII (0x20..0x7E) is kept as-is; backslash is doubled; every
    other code point is written as \\xNN (<=0xFF) or \\uNNNN. The target
    install only has non-ASCII/invalid bytes in 9 empty placeholder slots
    (dlc_1..dlc_9 index 2), which decode to U+FFFD + control bytes.
    """
    out = []
    for ch in s:
        o = ord(ch)
        if ch == "\\":
            out.append("\\\\")
        elif 0x20 <= o <= 0x7E:
            out.append(ch)
        elif o <= 0xFF:
            out.append("\\x%02X" % o)
        else:
            out.append("\\u%04X" % o)
    return "".join(out).strip()


def rel_path(abs_path: str, install: str) -> str:
    return os.path.relpath(abs_path, install).replace("\\", "/")


def enumerate_forges(install: str) -> list[dict]:
    out = []
    for dirpath, dirnames, filenames in os.walk(install):
        dirnames.sort()
        for fn in sorted(filenames):
            if not fn.lower().endswith(".forge"):
                continue
            ab = os.path.join(dirpath, fn)
            rel = rel_path(ab, install)
            top = "/" not in rel
            backup = os.path.basename(rel).startswith("_")
            kind = "backup" if backup else ("top" if top else "subdir")
            out.append({"archive": rel, "abs": ab, "archive_kind": kind,
                        "backup": "yes" if backup else "no"})
    out.sort(key=lambda r: r["archive"])
    return out


# ------------------------------------------------------------ type dictionary
class TypeResolver:
    def __init__(self, hashes_hl: str, forge_names: str):
        self.builtin: dict[int, str] = {}
        for n in fp.KNOWN_CLASSES:
            h = zlib.crc32(n.encode("latin-1")) & 0xFFFFFFFF
            self.builtin[h] = n
        self.hl: dict[int, str] = {}
        self.hl_amb: dict[int, set] = {}
        self.hl_count = 0
        self.hl_consumed = 0
        if hashes_hl and os.path.isfile(hashes_hl):
            b = open(hashes_hl, "rb").read()
            n = struct.unpack_from("<I", b, 0)[0]
            pos = 4
            d: dict[int, str] = {}
            amb: dict[int, set] = {}
            for _ in range(n):
                h, l = struct.unpack_from("<IH", b, pos)
                nm = b[pos + 6:pos + 6 + l].decode("latin-1")
                pos += 6 + l
                if h in d:
                    if d[h] != nm:
                        s = amb.setdefault(h, {d[h]})
                        s.add(nm)
                        amb[h] = s
                else:
                    d[h] = nm
            self.hl = d
            self.hl_amb = amb
            self.hl_count = n
            self.hl_consumed = pos
        self.corpus: dict[int, str] = {}
        self.corpus_amb: dict[int, set] = {}
        self.corpus_lines = 0
        self.forge_names_path = forge_names

    def resolve_pre_corpus(self, h: int):
        """builtin / Hashes.hl unique hit. Returns (name, source, note)."""
        note = ""
        if h in self.builtin:
            nm = self.builtin[h]
            if h in self.hl and h not in self.hl_amb and self.hl[h] != nm:
                note = "conflict:builtin=%s,hashes_hl=%s" % (nm, self.hl[h])
            return nm, "builtin", note
        if h in self.hl_amb:
            return "", "", "ambiguous_hashes_hl:" + "|".join(sorted(self.hl_amb[h]))
        if h in self.hl:
            return self.hl[h], "hashes_hl", note
        return "", "", note

    def scan_corpus(self, wanted: set[int]):
        """Unique-hit crc32 lookup over the forge_names.txt string corpus."""
        if not wanted or not (self.forge_names_path and os.path.isfile(self.forge_names_path)):
            return
        hits: dict[int, set] = {}
        with open(self.forge_names_path, "rb") as fh:
            for raw in fh:
                line = raw.rstrip(b"\r\n")
                if not line or len(line) > 120:
                    continue
                self.corpus_lines += 1
                h = zlib.crc32(line) & 0xFFFFFFFF
                if h in wanted:
                    s = hits.setdefault(h, set())
                    if len(s) < 4:
                        s.add(line.decode("latin-1"))
        for h, names in hits.items():
            if len(names) == 1:
                self.corpus[h] = next(iter(names))
            else:
                self.corpus_amb[h] = names

    def resolve(self, h: int):
        nm, src, note = self.resolve_pre_corpus(h)
        if nm or note:
            return nm, src, note
        if h in self.corpus:
            return self.corpus[h], "forge_names_corpus", ""
        if h in self.corpus_amb:
            return "", "", "ambiguous_forge_names:" + "|".join(sorted(self.corpus_amb[h]))
        return "", "", ""


def parse_probe_info(stdout: str):
    """Parse forge_probe.py info output: version N ... entries E ... parsed P."""
    for line in stdout.splitlines():
        if "version" in line and "entries" in line and "parsed" in line:
            toks = line.split()
            d = {}
            for i in range(0, len(toks) - 1):
                if toks[i] in ("version", "entries", "parsed", "filesets"):
                    try:
                        d[toks[i]] = int(toks[i + 1])
                    except ValueError:
                        pass
            return d
    return {}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--install", default=DEFAULT_INSTALL)
    ap.add_argument("--hashes-hl", default=DEFAULT_HASHES)
    ap.add_argument("--forge-names", default=DEFAULT_FORGE_NAMES)
    ap.add_argument("--out-dir", default=os.path.join(PROJECT, "extracted", "catalog"))
    ap.add_argument("--work-dir", default=os.path.join(PROJECT, "work", "t003"))
    args = ap.parse_args()

    install = os.path.abspath(args.install)
    out_dir = os.path.abspath(args.out_dir)
    work_dir = os.path.abspath(args.work_dir)
    info_dir = os.path.join(work_dir, "info")
    os.makedirs(out_dir, exist_ok=True)
    os.makedirs(info_dir, exist_ok=True)
    progress = os.path.join(work_dir, "progress.txt")

    def log(msg: str):
        line = "%s %s" % (time.strftime("%Y-%m-%dT%H:%M:%S"), msg)
        with open(progress, "a", encoding="utf-8") as fh:
            fh.write(line + "\n")
        print(line, flush=True)

    log("build start install=%s" % install)
    forges = enumerate_forges(install)
    log("enumerated %d forges (top=%d backup=%d subdir=%d)" % (
        len(forges),
        sum(1 for f in forges if f["archive_kind"] == "top"),
        sum(1 for f in forges if f["archive_kind"] == "backup"),
        sum(1 for f in forges if f["archive_kind"] == "subdir")))

    tr = TypeResolver(args.hashes_hl, args.forge_names)
    log("dictionary Hashes.hl: count=%d consumed=%d/%d unique=%d ambiguous_hashes=%d" % (
        tr.hl_count, tr.hl_consumed, os.path.getsize(args.hashes_hl) if os.path.isfile(args.hashes_hl) else -1,
        len(tr.hl), len(tr.hl_amb)))

    probe = os.path.join(HERE, "forge_probe.py")
    env = dict(os.environ)
    env["PYTHONDONTWRITEBYTECODE"] = "1"

    summary_rows = []
    per_archive_entries = []          # (archive, list of parsed ForgeEntry)
    errors = []
    t_all = time.time()
    for k, fg_info in enumerate(forges, 1):
        rel = fg_info["archive"]
        ab = fg_info["abs"]
        t0 = time.time()
        size_bytes = os.path.getsize(ab)
        safe = rel.replace("/", "__")
        out_p = os.path.join(info_dir, safe + ".info.txt")
        err_p = os.path.join(info_dir, safe + ".info.err.txt")
        # ---- direct oracle run: unmodified forge_probe.py info, sequential
        r = subprocess.run([sys.executable, "-I", "-B", probe, "info", ab],
                           capture_output=True, text=True, env=env)
        open(out_p, "w", encoding="utf-8", newline="\n").write(r.stdout)
        open(err_p, "w", encoding="utf-8", newline="\n").write(r.stderr)
        info = parse_probe_info(r.stdout) if r.returncode == 0 else {}
        probe_entries = info.get("entries")
        probe_parsed = info.get("parsed")
        probe_err = ""
        if r.returncode != 0:
            lines = [ln.strip() for ln in r.stderr.splitlines() if ln.strip()]
            probe_err = lines[-1] if lines else "exit %d" % r.returncode

        # ---- catalog parse (v27 via forge_probe.Forge.open, v26 via forge_v26)
        row = {
            "archive": rel, "archive_kind": fg_info["archive_kind"], "backup": fg_info["backup"],
            "size_bytes": size_bytes, "forge_version": "", "entry_count": "",
            "parsed_entries": "", "entry_bytes": "", "unresolved_type_count": "",
            "distinct_types": "", "distinct_unresolved_types": "",
            "parser": "", "probe_info_exit": r.returncode, "probe_info_entries": "" if probe_entries is None else probe_entries,
            "probe_info_parsed": "" if probe_parsed is None else probe_parsed,
            "probe_oracle": "", "status": "ok", "error": "",
        }
        try:
            fg = forge_v26.open_any(ab)
        except Exception as ex:  # parse failure -> summary row with error, excluded from PASS
            msg = "%s: %s" % (type(ex).__name__, ex)
            row["status"] = "error"
            row["error"] = clean(msg)
            row["probe_oracle"] = "excluded_error" if r.returncode != 0 else "mismatch"
            if r.returncode != 0:
                row["probe_oracle"] = "excluded_error"
                row["error"] = clean("probe: " + probe_err + "; parser: " + msg)
            errors.append((rel, msg))
            summary_rows.append(row)
            per_archive_entries.append((rel, None))
            log("[%d/%d] ERROR %s :: %s (probe exit %d %s) %.0fms" % (
                k, len(forges), rel, msg, r.returncode, probe_err, (time.time() - t0) * 1000))
            continue

        row["forge_version"] = fg.version
        row["entry_count"] = fg.entry_count
        row["parsed_entries"] = len(fg.entries)
        row["parser"] = "forge_probe_v27" if fg.version == 27 else "forge_v26_compat"
        ent_bytes = sum(e.size for e in fg.entries)
        row["entry_bytes"] = ent_bytes
        per_archive_entries.append((rel, fg.entries))

        if fg.version == 27:
            if r.returncode == 0:
                if probe_entries == fg.entry_count and probe_parsed == len(fg.entries):
                    row["probe_oracle"] = "match"
                else:
                    row["probe_oracle"] = "mismatch"
                    errors.append((rel, "probe info entries=%s parsed=%s vs catalog header=%d parsed=%d" % (
                        probe_entries, probe_parsed, fg.entry_count, len(fg.entries))))
            else:
                row["probe_oracle"] = "excluded_error"
                row["error"] = clean("probe: " + probe_err)
        else:
            # forge_probe.py cannot read v26: excluded from its oracle, listed with error
            if r.returncode != 0:
                row["probe_oracle"] = "excluded_error"
                row["error"] = clean("probe: " + probe_err)
            elif probe_entries == fg.entry_count and probe_parsed == len(fg.entries):
                row["probe_oracle"] = "match"
            else:
                row["probe_oracle"] = "mismatch"
                errors.append((rel, "v26 probe info mismatch"))
        if fg.entry_count != len(fg.entries):
            row["status"] = "mismatch"
            row["error"] = "header entry_count %d != parsed %d" % (fg.entry_count, len(fg.entries))
            errors.append((rel, row["error"]))
        log("[%d/%d] parsed %s v%d entries=%d parsed=%d bytes=%d oracle=%s %.0fms" % (
            k, len(forges), rel, fg.version, fg.entry_count, len(fg.entries), ent_bytes,
            row["probe_oracle"], (time.time() - t0) * 1000))
        summary_rows.append(row)

    # ---------------------------------------------------- type resolution pass 2
    unresolved_hashes = set()
    for rel, ents in per_archive_entries:
        if not ents:
            continue
        for e in ents:
            nm, src, note = tr.resolve_pre_corpus(e.type_hash)
            if not nm and not note:
                unresolved_hashes.add(e.type_hash)
    log("type hashes needing corpus lookup: %d" % len(unresolved_hashes))
    t0 = time.time()
    tr.scan_corpus(unresolved_hashes)
    log("forge_names.txt corpus: lines=%d corpus_unique_hits=%d corpus_ambiguous=%d %.1fs" % (
        tr.corpus_lines, len(tr.corpus), len(tr.corpus_amb), time.time() - t0))

    # ------------------------------------------------------------- write catalog
    cat_path = os.path.join(out_dir, "forge_entries.tsv")
    th_path = os.path.join(out_dir, "type_hashes.tsv")
    sum_path = os.path.join(out_dir, "forges_summary.tsv")

    type_stats: dict[int, dict] = {}
    total_rows = 0
    with open(cat_path, "w", encoding="utf-8", newline="\n") as cf:
        cf.write("archive\tarchive_kind\tentry_index\tentry_id\toffset\tsize\ttype_hash\ttype_name\ttype_source\tentry_name\ttimestamp\tflags\n")
        for (rel, ents), srow in zip(per_archive_entries, summary_rows):
            if ents is None:
                continue
            unresolved = 0
            types = set()
            utypes = set()
            for e in ents:
                nm, src, note = tr.resolve(e.type_hash)
                types.add(e.type_hash)
                if nm:
                    pass
                else:
                    unresolved += 1
                    utypes.add(e.type_hash)
                st = type_stats.setdefault(e.type_hash, {"name": nm, "source": src, "note": note,
                                                         "entries": 0, "archives": set()})
                st["entries"] += 1
                st["archives"].add(rel)
                if note and not st["note"]:
                    st["note"] = note
                flags = "zero_id_size" if (e.file_id == 0 and e.size == 0) else ""
                cf.write("%s\t%s\t%d\t0x%016X\t%d\t%d\t0x%08X\t%s\t%s\t%s\t%d\t%s\n" % (
                    rel, srow["archive_kind"], e.index, e.file_id, e.offset, e.size,
                    e.type_hash, esc(nm), src, esc(e.name), e.timestamp, flags))
                total_rows += 1
            srow["unresolved_type_count"] = unresolved
            srow["distinct_types"] = len(types)
            srow["distinct_unresolved_types"] = len(utypes)
    log("wrote %s rows=%d" % (cat_path, total_rows))

    with open(th_path, "w", encoding="utf-8", newline="\n") as tf:
        tf.write("type_hash\ttype_name\ttype_source\tentry_count\tarchive_count\tnote\n")
        for h in sorted(type_stats, key=lambda x: (-type_stats[x]["entries"], x)):
            st = type_stats[h]
            tf.write("0x%08X\t%s\t%s\t%d\t%d\t%s\n" % (
                h, esc(st["name"]), st["source"], st["entries"], len(st["archives"]), esc(st["note"])))

    # ------------------------------------------------------------- write summary
    cols = ["row_type", "archive", "archive_kind", "size_bytes", "forge_version",
            "entry_count", "parsed_entries", "entry_bytes", "backup",
            "unresolved_type_count", "distinct_types", "distinct_unresolved_types",
            "parser", "probe_info_exit", "probe_info_entries", "probe_info_parsed",
            "probe_oracle", "status", "error"]

    def total_row(label, rows):
        def s_int(key):
            vals = [r[key] for r in rows if isinstance(r[key], int)]
            return sum(vals)
        return {
            "row_type": "total", "archive": label, "archive_kind": "total",
            "size_bytes": s_int("size_bytes"), "forge_version": "",
            "entry_count": s_int("entry_count"), "parsed_entries": s_int("parsed_entries"),
            "entry_bytes": s_int("entry_bytes"), "backup": "",
            "unresolved_type_count": s_int("unresolved_type_count"),
            "distinct_types": len(type_stats),
            "distinct_unresolved_types": len([h for h, st in type_stats.items() if not st["name"]]),
            "parser": "", "probe_info_exit": "", "probe_info_entries": "",
            "probe_info_parsed": "", "probe_oracle": "", "status": "",
            "error": "",
        }

    ok_rows = [r for r in summary_rows if r["status"] == "ok"]
    with_backups = [r for r in summary_rows if r["archive_kind"] in ("top", "subdir", "backup")]
    without_backups = [r for r in summary_rows if r["backup"] == "no"]
    backups_only = [r for r in summary_rows if r["backup"] == "yes"]
    totals = [total_row("TOTAL_WITH_BACKUPS", with_backups),
              total_row("TOTAL_WITHOUT_BACKUPS", without_backups),
              total_row("TOTAL_BACKUPS_ONLY", backups_only)]

    with open(sum_path, "w", encoding="utf-8", newline="\n") as sf:
        sf.write("\t".join(cols) + "\n")
        for r in summary_rows:
            r = dict(r)
            r["row_type"] = "archive"
            sf.write("\t".join(clean(str(r.get(c, ""))) for c in cols) + "\n")
        for r in totals:
            sf.write("\t".join(clean(str(r.get(c, ""))) for c in cols) + "\n")
    log("wrote %s archive_rows=%d total_rows=%d" % (sum_path, len(summary_rows), len(totals)))

    log("BUILD DONE archives=%d entries=%d errors=%d elapsed=%.1fs" % (
        len(summary_rows), total_rows, len(errors), time.time() - t_all))
    if errors:
        with open(os.path.join(work_dir, "build_errors.txt"), "w", encoding="utf-8") as ef:
            for rel, msg in errors:
                ef.write("%s\t%s\n" % (rel, msg))
        log("errors recorded: %d -> work/t003/build_errors.txt" % len(errors))
    else:
        ep = os.path.join(work_dir, "build_errors.txt")
        if os.path.exists(ep):
            os.remove(ep)


if __name__ == "__main__":
    main()
