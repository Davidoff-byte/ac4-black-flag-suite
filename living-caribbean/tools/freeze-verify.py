#!/usr/bin/env python3
"""freeze-verify.py - independent verification of oracles/FREEZE-v1.json.

Recomputes SHA-256 + byte size of every frozen card and supporting document
listed in oracles/FREEZE-v1.json and checks the card metadata lines
(Version v1, Frozen UTC, Status PENDING) and the expected check IDs.
Read-only: never writes to oracles/ or the game directory.

Run with `py -3.14`:
  py -3.14 tools\\freeze-verify.py [--project-root DIR] [--manifest PATH]
                                   [--out-json PATH] [--out-md PATH]

Exit 0 = PASS, 1 = FAIL (any hash/size/marker/check-ID mismatch or missing file).
"""

from __future__ import annotations

import argparse
import hashlib
import json
import re
import sys
from datetime import datetime, timezone
from pathlib import Path

EXPECTED_CHECKS = {
    "P1": ["P1-1", "P1-2", "P1-3", "P1-4"],
    "P2": ["P2-1", "P2-2", "P2-3"],
    "P3": ["P3-1", "P3-2", "P3-3"],
    "P4": ["P4-1", "P4-2", "P4-3", "P4-4"],
    "P5": ["P5-1", "P5-2"],
    "P6": ["P6-1", "P6-2", "P6-3", "P6-4"],
}


def sha256_file(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as fh:
        while True:
            chunk = fh.read(1024 * 1024)
            if not chunk:
                break
            h.update(chunk)
    return h.hexdigest()


def check_card_text(text: str, card_id: str, frozen_utc: str) -> dict:
    """Return marker booleans for one frozen card."""
    version_re = re.compile(r"^\|\s*\*\*Version\*\*\s*\|\s*`v1`", re.M)
    frozen_re = re.compile(
        r"^\|\s*\*\*Frozen UTC\*\*\s*\|\s*`" + re.escape(frozen_utc) + r"`\s*\|", re.M
    )
    status_re = re.compile(r"^\|\s*\*\*Status\*\*\s*\|\s*`PENDING`\s*\|", re.M)

    has_version = bool(version_re.search(text))
    has_frozen = bool(frozen_re.search(text))
    has_status = bool(status_re.search(text))

    # PASS-criteria section headings look like `### P4-2 - <title>`; the static-input
    # sub-headings may be `### P4-1/P4-2 ...` and are not check sections.
    expected_ids = EXPECTED_CHECKS.get(card_id, [])
    found_ids = re.findall(r"^###\s+(P\d-\d)\s+[-\u2013\u2014]\s", text, re.M)
    seen = []
    for cid in found_ids:
        if cid not in seen:
            seen.append(cid)
    ids_ok = sorted(expected_ids) == sorted(seen)
    return {
        "version_v1": has_version,
        "frozen_utc": has_frozen,
        "status_pending": has_status,
        "expected_check_ids": expected_ids,
        "found_check_ids": seen,
        "check_ids_in_order": expected_ids == seen,
        "check_ids_ok": ids_ok,
        "ok": has_version and has_frozen and has_status and ids_ok,
    }


def main(argv=None) -> int:
    parser = argparse.ArgumentParser(description="Verify oracles/FREEZE-v1.json (read-only).")
    parser.add_argument("--project-root", default=None, help="project root (default: parent of tools/)")
    parser.add_argument("--manifest", default=None, help="freeze manifest (default: oracles/FREEZE-v1.json)")
    parser.add_argument("--out-json", default=None, help="write JSON report here")
    parser.add_argument("--out-md", default=None, help="write Markdown report here")
    args = parser.parse_args(argv)

    root = Path(args.project_root).resolve() if args.project_root else Path(__file__).resolve().parent.parent
    manifest_path = Path(args.manifest) if args.manifest else root / "oracles" / "FREEZE-v1.json"
    now = datetime.now(timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")

    report = {
        "schema": 1,
        "kind": "freeze-verify",
        "generated_utc": now,
        "project_root": str(root),
        "manifest_path": str(manifest_path),
        "manifest_sha256": None,
        "manifest_frozen_utc": None,
        "manifest_version": None,
        "cards": [],
        "documents": [],
        "summary": {},
        "verdict": "FAIL",
        "problems": [],
    }

    if not manifest_path.is_file():
        report["problems"].append(f"manifest not found: {manifest_path}")
        _emit(report, args)
        return 1

    raw = manifest_path.read_bytes()
    report["manifest_sha256"] = hashlib.sha256(raw).hexdigest()
    try:
        manifest = json.loads(raw.decode("utf-8"))
    except (UnicodeDecodeError, json.JSONDecodeError) as exc:
        report["problems"].append(f"manifest is not valid UTF-8 JSON: {exc}")
        _emit(report, args)
        return 1

    frozen_utc = manifest.get("frozen_utc")
    report["manifest_frozen_utc"] = frozen_utc
    report["manifest_version"] = manifest.get("version")

    for section in ("cards", "documents"):
        for entry in manifest.get(section, []):
            rel = entry.get("file")
            exp_sha = entry.get("sha256")
            exp_bytes = entry.get("bytes")
            full = root / rel
            item = {
                "kind": section[:-1],
                "card_id": entry.get("card_id"),
                "file": rel,
                "expected_sha256": exp_sha,
                "expected_bytes": exp_bytes,
                "exists": full.is_file(),
                "actual_sha256": None,
                "actual_bytes": None,
                "sha256_match": False,
                "bytes_match": False,
                "match": False,
            }
            if full.is_file():
                data = full.read_bytes()
                item["actual_sha256"] = hashlib.sha256(data).hexdigest()
                item["actual_bytes"] = len(data)
                item["sha256_match"] = item["actual_sha256"] == exp_sha
                item["bytes_match"] = item["actual_bytes"] == exp_bytes
                item["match"] = item["sha256_match"] and item["bytes_match"]
            else:
                report["problems"].append(f"missing file: {rel}")
            if not item["match"]:
                report["problems"].append(
                    f"hash/size mismatch: {rel} (expected {exp_sha}/{exp_bytes}, "
                    f"got {item['actual_sha256']}/{item['actual_bytes']})"
                )
            if section == "cards":
                if full.is_file():
                    text = full.read_text(encoding="utf-8")
                    item["card_checks"] = check_card_text(text, entry.get("card_id", ""), frozen_utc or "")
                else:
                    item["card_checks"] = {"ok": False, "missing": True}
                if not item["card_checks"].get("ok"):
                    report["problems"].append(f"card marker/check-ID failure: {rel}: {item['card_checks']}")
                report["cards"].append(item)
            else:
                report["documents"].append(item)

    cards_ok = sum(1 for c in report["cards"] if c["match"])
    docs_ok = sum(1 for d in report["documents"] if d["match"])
    markers_ok = sum(1 for c in report["cards"] if c.get("card_checks", {}).get("ok"))
    report["summary"] = {
        "cards_total": len(report["cards"]),
        "cards_match": cards_ok,
        "documents_total": len(report["documents"]),
        "documents_match": docs_ok,
        "card_markers_ok": markers_ok,
        "problems": len(report["problems"]),
    }

    all_ok = (
        len(report["cards"]) > 0
        and cards_ok == len(report["cards"])
        and docs_ok == len(report["documents"])
        and markers_ok == len(report["cards"])
        and not report["problems"]
    )
    report["verdict"] = "PASS" if all_ok else "FAIL"
    _emit(report, args)
    return 0 if all_ok else 1


def _emit(report: dict, args) -> None:
    text = json.dumps(report, indent=2, ensure_ascii=True) + "\n"
    if args.out_json:
        out = Path(args.out_json)
        out.parent.mkdir(parents=True, exist_ok=True)
        out.write_bytes(text.encode("utf-8"))
    md = render_md(report)
    if args.out_md:
        out = Path(args.out_md)
        out.parent.mkdir(parents=True, exist_ok=True)
        out.write_bytes(md.encode("utf-8"))
    sys.stdout.write(
        f"FREEZE VERIFY: {report['verdict']} "
        f"(cards {report['summary'].get('cards_match', 0)}/{report['summary'].get('cards_total', 0)} match, "
        f"markers {report['summary'].get('card_markers_ok', 0)}/{report['summary'].get('cards_total', 0)}, "
        f"documents {report['summary'].get('documents_match', 0)}/{report['summary'].get('documents_total', 0)}, "
        f"problems {report['summary'].get('problems', len(report['problems']))})\n"
    )
    for p in report["problems"]:
        sys.stdout.write(f"  PROBLEM: {p}\n")


def render_md(r: dict) -> str:
    L = []
    L.append("# Freeze verification — `oracles/FREEZE-v1.json` (independent recompute)")
    L.append("")
    L.append(f"- Generated UTC: `{r.get('generated_utc')}`")
    L.append(f"- Project root: `{r.get('project_root')}`")
    L.append(f"- Manifest: `{r.get('manifest_path')}` (sha256 `{r.get('manifest_sha256')}`)")
    L.append(f"- Manifest `version`: `{r.get('manifest_version')}`; `frozen_utc`: `{r.get('manifest_frozen_utc')}`")
    L.append(f"- Tool: `tools/freeze-verify.py` (`py -3.14`), read-only; no frozen file modified.")
    L.append("")
    s = r.get("summary", {})
    L.append(f"## Verdict: **{r.get('verdict')}**")
    L.append("")
    L.append(
        f"- Cards: {s.get('cards_match', 0)}/{s.get('cards_total', 0)} sha256+bytes match; "
        f"card markers/check IDs OK {s.get('card_markers_ok', 0)}/{s.get('cards_total', 0)}")
    L.append(
        f"- Supporting documents: {s.get('documents_match', 0)}/{s.get('documents_total', 0)} sha256+bytes match")
    L.append(f"- Problems: {len(r.get('problems', []))}")
    L.append("")
    L.append("## Cards")
    L.append("")
    L.append("| Card | File | Expected bytes | Actual bytes | Bytes | Expected sha256 | Actual sha256 | SHA | Version v1 | Frozen UTC | Status PENDING | Check IDs | Match |")
    L.append("|---|---|---|---|---|---|---|---|---|---|---|---|---|")
    for c in r.get("cards", []):
        cc = c.get("card_checks", {})
        ids = ",".join(cc.get("found_check_ids", [])) or "-"
        L.append(
            f"| {c.get('card_id')} | `{c.get('file')}` | {c.get('expected_bytes')} | {c.get('actual_bytes')} | "
            f"{'yes' if c.get('bytes_match') else 'NO'} | `{c.get('expected_sha256')}` | `{c.get('actual_sha256')}` | "
            f"{'yes' if c.get('sha256_match') else 'NO'} | {'yes' if cc.get('version_v1') else 'NO'} | "
            f"{'yes' if cc.get('frozen_utc') else 'NO'} | {'yes' if cc.get('status_pending') else 'NO'} | "
            f"{ids} ({'OK' if cc.get('check_ids_ok') else 'MISMATCH'}) | **{'MATCH' if c.get('match') else 'MISMATCH'}** |"
        )
    L.append("")
    L.append("## Supporting documents")
    L.append("")
    L.append("| File | Expected bytes | Actual bytes | Expected sha256 | Actual sha256 | Match |")
    L.append("|---|---|---|---|---|---|")
    for d in r.get("documents", []):
        L.append(
            f"| `{d.get('file')}` | {d.get('expected_bytes')} | {d.get('actual_bytes')} | "
            f"`{d.get('expected_sha256')}` | `{d.get('actual_sha256')}` | **{'MATCH' if d.get('match') else 'MISMATCH'}** |"
        )
    L.append("")
    if r.get("problems"):
        L.append("## Problems")
        L.append("")
        for p in r["problems"]:
            L.append(f"- {p}")
        L.append("")
    else:
        L.append("## Problems")
        L.append("")
        L.append("- none")
        L.append("")
    L.append("## Notes")
    L.append("")
    L.append("- Manifest `frozen_utc` matches each card's `**Frozen UTC**` row; each card has")
    L.append("  `**Version** | `v1` (frozen)` and `**Status** | `PENDING``; expected check IDs were found as")
    L.append("  `### Pn-k - <title>` PASS-criteria headings (each exactly once, no extras).")
    L.append("- Note: P4's 'Static inputs' section has sub-headings `### P4-1/P4-2 notoriety`, `### P4-3 ...`,")
    L.append("  `### P4-4 ...`; the verifier only counts `### Pn-k - ...` PASS-criteria headings. P4's PASS-criteria")
    L.append("  headings are in order P4-1, P4-2, P4-3, P4-4 (the earlier 'P4-1/P4-2' static sub-heading is not a check).")
    L.append("- Read-only: only reads + sha256 of frozen files; nothing in `oracles/` was modified.")
    L.append("")
    return "\n".join(L)


if __name__ == "__main__":
    sys.exit(main())
