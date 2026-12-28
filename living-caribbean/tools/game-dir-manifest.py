#!/usr/bin/env python3
"""game-dir-manifest.py - read-only game-install baseline manifest for Phase 1 runs.

Records the game-dir baseline required by the frozen P1 card
(oracles/P1-attach-and-events.md): prior-art files (dinput8.dll, AC4Coop.asi,
AC4Coop.ini, AC4Coop.armed, known_builds.txt, dinput8.dll.launcher-bak,
coop_ui\\*), AC4BFSP.exe sha256, our two files (AC4LivingCaribbean.asi /
AC4LivingCaribbean.ini) presence+sha, and every *.forge with either
full sha256 ("sha") or name/size/mtime ("meta").

Modes:
  make   (default) write a manifest JSON for <dir> to --out.
  verify --against <manifest.json>   compare the prior-art part of <dir> with a
         saved manifest (our two files are reported but ignored for exit code).
         If the saved manifest has forge sha256 values, current forges are
         re-hashed; if it is meta-only, forge size+mtime are compared.

Read-only: never writes inside the game directory. Run with `py -3.14`:

  py -3.14 tools\\game-dir-manifest.py --dir "<game dir>" --out out.json \
      [--forge-mode sha|meta] [--run-id ID] [--which pre|post]
  py -3.14 tools\\game-dir-manifest.py --mode verify --dir "<game dir>" \
      --against pre-game-dir.json
"""

from __future__ import annotations

import argparse
import hashlib
import json
import os
import sys
import time
from datetime import datetime, timezone
from pathlib import Path

TARGET_EXE_SHA = "bc11ad7924e1eca7363ee86aa3332c05386d0a05896c0b7370131daee9ab5150"
TARGET_EXE_BYTES = 45056040

PRIOR_ART_FILES = [
    "dinput8.dll",
    "AC4Coop.asi",
    "AC4Coop.ini",
    "AC4Coop.armed",
    "known_builds.txt",
    "dinput8.dll.launcher-bak",
]
OPTIONAL_PRIOR_ART_FILES = {"dinput8.dll.launcher-bak"}
COOP_UI_DIR = "coop_ui"
OUR_FILES = ["AC4LivingCaribbean.asi", "AC4LivingCaribbean.ini"]
EXE_NAME = "AC4BFSP.exe"


def utc_iso(ts: float) -> str:
    return datetime.fromtimestamp(ts, timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")


def sha256_file(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as fh:
        while True:
            chunk = fh.read(4 * 1024 * 1024)
            if not chunk:
                break
            h.update(chunk)
    return h.hexdigest()


def file_entry(root: Path, rel: str, with_sha: bool = True) -> dict:
    full = root / rel
    if not full.is_file():
        return {"path": rel, "present": False}
    st = full.stat()
    entry = {
        "path": rel,
        "present": True,
        "size": st.st_size,
        "mtime_utc": utc_iso(st.st_mtime),
    }
    if with_sha:
        entry["sha256"] = sha256_file(full)
    return entry


def list_forges(root: Path) -> list[Path]:
    found = []
    for dirpath, dirnames, filenames in os.walk(root, followlinks=False):
        dirnames.sort()
        for name in sorted(filenames):
            if name.lower().endswith(".forge"):
                found.append(Path(dirpath) / name)
    return found


def parse_coop_launcher(ini_path: Path) -> dict:
    out = {"file": "AC4Coop.ini", "RequireArm": None, "ArmWindowSec": None}
    if not ini_path.is_file():
        return out
    try:
        text = ini_path.read_text(encoding="utf-8-sig", errors="replace")
    except OSError:
        return out
    section = None
    for raw in text.splitlines():
        line = raw.strip()
        if not line or line.startswith(";") or line.startswith("#"):
            continue
        if line.startswith("[") and line.endswith("]"):
            section = line[1:-1].strip()
            continue
        if section == "Launcher" and "=" in line:
            key, _, val = line.partition("=")
            key = key.strip()
            val = val.split(";")[0].strip()
            if key in ("RequireArm", "ArmWindowSec"):
                out[key] = val
    return out


def make_manifest(root: Path, forge_mode: str, run_id, which, include_all_coop_logs: bool = False) -> dict:
    t0 = time.perf_counter()
    prior_art = []
    for rel in PRIOR_ART_FILES:
        e = file_entry(root, rel, with_sha=True)
        if not e.get("present") and rel in OPTIONAL_PRIOR_ART_FILES:
            e["note"] = "optional; absent"
        prior_art.append(e)

    coop_ui = []
    ui_dir = root / COOP_UI_DIR
    if ui_dir.is_dir():
        for dirpath, dirnames, filenames in os.walk(ui_dir, followlinks=False):
            dirnames.sort()
            base = Path(dirpath)
            for name in sorted(filenames):
                full = base / name
                rel = full.relative_to(root).as_posix()
                st = full.stat()
                coop_ui.append(
                    {
                        "path": rel,
                        "present": True,
                        "size": st.st_size,
                        "mtime_utc": utc_iso(st.st_mtime),
                        "sha256": sha256_file(full),
                    }
                )
    coop_ui.sort(key=lambda e: e["path"])

    exe = file_entry(root, EXE_NAME, with_sha=True)
    if exe.get("present"):
        exe["expected_sha256"] = TARGET_EXE_SHA
        exe["expected_bytes"] = TARGET_EXE_BYTES
        exe["matches_target"] = (
            exe.get("sha256") == TARGET_EXE_SHA and exe.get("size") == TARGET_EXE_BYTES
        )

    our_files = [file_entry(root, rel, with_sha=True) for rel in OUR_FILES]

    forge_paths = list_forges(root)
    forges = []
    total_forge_bytes = 0
    forge_t0 = time.perf_counter()
    for full in forge_paths:
        rel = full.relative_to(root).as_posix()
        st = full.stat()
        total_forge_bytes += st.st_size
        item = {"path": rel, "size": st.st_size, "mtime_utc": utc_iso(st.st_mtime)}
        if forge_mode == "sha":
            item["sha256"] = sha256_file(full)
        else:
            item["sha256"] = None
        forges.append(item)
    forges.sort(key=lambda e: e["path"])
    forge_seconds = time.perf_counter() - forge_t0

    return {
        "schema": 1,
        "kind": "game-dir-manifest",
        "generated_utc": datetime.now(timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ"),
        "run_id": run_id,
        "which": which,
        "game_dir": str(root),
        "tool": "tools/game-dir-manifest.py",
        "forge_mode": forge_mode,
        "forges": {
            "count": len(forges),
            "total_bytes": total_forge_bytes,
            "hash_seconds": round(forge_seconds, 2) if forge_mode == "sha" else None,
            "items": forges,
        },
        "exe": exe,
        "prior_art": prior_art,
        "prior_art_coop_ui": coop_ui,
        "coop_ini_launcher": parse_coop_launcher(root / "AC4Coop.ini"),
        "our_files": our_files,
        "other_prior_art_globs": {
            "ZZ_AC4Mods*": sorted(
                p.name for p in root.iterdir() if p.name.startswith("ZZ_AC4Mods")
            )
            if root.is_dir()
            else []
        },
    }


def verify_against(root: Path, manifest_path: Path) -> int:
    """Compare prior-art/exe/coop_ui/forges of root against a saved manifest."""
    if not manifest_path.is_file():
        print(f"ERROR: manifest not found: {manifest_path}")
        return 1
    try:
        saved = json.loads(manifest_path.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError) as exc:
        print(f"ERROR: cannot read manifest {manifest_path}: {exc}")
        return 1
    if saved.get("kind") != "game-dir-manifest":
        print(f"ERROR: not a game-dir-manifest: {manifest_path}")
        return 1

    problems = []
    checked = 0

    # prior-art fixed files
    for exp in saved.get("prior_art", []):
        checked += 1
        rel = exp["path"]
        cur = file_entry(root, rel, with_sha=True)
        if exp.get("present"):
            if not cur.get("present"):
                problems.append(f"missing prior-art file: {rel}")
            else:
                if exp.get("size") != cur.get("size") or exp.get("sha256") != cur.get("sha256"):
                    problems.append(
                        f"changed prior-art file: {rel} (size {exp.get('size')} -> {cur.get('size')}, "
                        f"sha {str(exp.get('sha256'))[:12]}... -> {str(cur.get('sha256'))[:12]}...)"
                    )
        else:
            if cur.get("present"):
                problems.append(f"unexpected new prior-art file: {rel}")

    # coop_ui files
    exp_ui = {e["path"]: e for e in saved.get("prior_art_coop_ui", [])}
    cur_ui = {}
    ui_dir = root / COOP_UI_DIR
    if ui_dir.is_dir():
        for dirpath, dirnames, filenames in os.walk(ui_dir, followlinks=False):
            dirnames.sort()
            base = Path(dirpath)
            for name in sorted(filenames):
                full = base / name
                rel = full.relative_to(root).as_posix()
                st = full.stat()
                cur_ui[rel] = {"size": st.st_size, "sha256": sha256_file(full)}
    for rel, exp in exp_ui.items():
        checked += 1
        cur = cur_ui.get(rel)
        if cur is None:
            problems.append(f"missing prior-art file: {rel}")
        elif cur["size"] != exp["size"] or cur["sha256"] != exp["sha256"]:
            problems.append(f"changed prior-art file: {rel}")
    for rel in sorted(set(cur_ui) - set(exp_ui)):
        problems.append(f"extra file under coop_ui/: {rel}")

    # exe
    exp_exe = saved.get("exe", {})
    if exp_exe.get("present"):
        checked += 1
        cur_exe = file_entry(root, EXE_NAME, with_sha=True)
        if not cur_exe.get("present"):
            problems.append(f"missing {EXE_NAME}")
        elif cur_exe.get("size") != exp_exe.get("size") or cur_exe.get("sha256") != exp_exe.get("sha256"):
            problems.append(f"changed exe: {EXE_NAME}")

    # forges
    exp_forges = {e["path"]: e for e in saved.get("forges", {}).get("items", [])}
    cur_paths = list_forges(root)
    cur_by_rel = {}
    for full in cur_paths:
        rel = full.relative_to(root).as_posix()
        st = full.stat()
        cur_by_rel[rel] = {"full": full, "size": st.st_size, "mtime": st.st_mtime}
    use_sha = bool(exp_forges) and all(e.get("sha256") for e in exp_forges.values())
    for rel, exp in exp_forges.items():
        checked += 1
        cur = cur_by_rel.get(rel)
        if cur is None:
            problems.append(f"missing forge: {rel}")
            continue
        if cur["size"] != exp["size"]:
            problems.append(f"changed forge size: {rel} ({exp['size']} -> {cur['size']})")
            continue
        if use_sha:
            digest = sha256_file(cur["full"])
            if digest != exp["sha256"]:
                problems.append(f"changed forge sha256: {rel}")
        else:
            if utc_iso(cur["mtime"]) != exp.get("mtime_utc"):
                problems.append(
                    f"changed forge mtime: {rel} ({exp.get('mtime_utc')} -> {utc_iso(cur['mtime'])})"
                )
    for rel in sorted(set(cur_by_rel) - set(exp_forges)):
        problems.append(f"extra forge: {rel}")

    our_now = [file_entry(root, rel, with_sha=True) for rel in OUR_FILES]
    print(f"verify against: {manifest_path}")
    print(f"  prior-art entries checked: {checked} (forges compared by {'sha256' if use_sha else 'size+mtime'})")
    for e in our_now:
        if e.get("present"):
            print(f"  our file present: {e['path']} size={e['size']} sha256={e['sha256']}")
        else:
            print(f"  our file absent: {e['path']}")
    if problems:
        print(f"FAIL: {len(problems)} prior-art difference(s):")
        for p in problems:
            print(f"  - {p}")
        return 1
    print("PASS: prior-art baseline unchanged (prior-art/exe/coop_ui/forges identical to manifest)")
    return 0


def main(argv=None) -> int:
    parser = argparse.ArgumentParser(description="Read-only game-dir baseline manifest (AC4 Living Caribbean).")
    parser.add_argument("--dir", required=True, help="game directory to scan (read-only)")
    parser.add_argument("--out", default=None, help="output JSON path (make mode)")
    parser.add_argument("--forge-mode", choices=["sha", "meta"], default="sha",
                        help="forge hashing mode for make (default: sha)")
    parser.add_argument("--run-id", default=None)
    parser.add_argument("--which", default=None)
    parser.add_argument("--mode", choices=["make", "verify"], default="make")
    parser.add_argument("--against", default=None, help="saved game-dir manifest for verify mode")
    args = parser.parse_args(argv)

    root = Path(args.dir)
    if not root.is_dir():
        print(f"ERROR: game directory not found: {root}", file=sys.stderr)
        return 1

    if args.mode == "verify":
        if not args.against:
            print("ERROR: --mode verify requires --against <game-dir.json>", file=sys.stderr)
            return 2
        return verify_against(root, Path(args.against))

    data = make_manifest(root, args.forge_mode, args.run_id, args.which)
    text = json.dumps(data, indent=2, ensure_ascii=True) + "\n"
    if args.out:
        out = Path(args.out)
        out.parent.mkdir(parents=True, exist_ok=True)
        tmp = out.with_name(out.name + ".tmp")
        tmp.write_bytes(text.encode("utf-8"))
        os.replace(tmp, out)
    else:
        sys.stdout.write(text)
    f = data["forges"]
    hs = f["hash_seconds"]
    print(
        f"game-dir manifest: {root} -> {args.out or '(stdout)'} | "
        f"forges={f['count']} bytes={f['total_bytes']} mode={args.forge_mode}"
        + (f" hash_seconds={hs}" if hs is not None else "")
        + f" | prior_art={sum(1 for e in data['prior_art'] if e.get('present'))}/{len(data['prior_art'])} present"
        + f" coop_ui={len(data['prior_art_coop_ui'])}"
        + f" our_files={[e['path'] + ('=present' if e.get('present') else '=absent') for e in data['our_files']]}"
        + f" exe_match={data['exe'].get('matches_target')}"
    )
    return 0


if __name__ == "__main__":
    sys.exit(main())
