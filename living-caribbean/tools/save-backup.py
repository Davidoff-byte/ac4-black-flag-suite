#!/usr/bin/env python3
"""save-backup.py - deterministic SHA-256 manifest, backup, verify and restore.

Phase 0 lab tool for AC4 Living Caribbean. Intended for AC4 save folders and
synthetic dry-run trees; it never touches the game install unless pointed at it.

Run with `py -3.14` (do not rely on bare `python`, which is a WindowsApps shim):

  py -3.14 tools\\save-backup.py manifest <dir> [--out manifest.json]
  py -3.14 tools\\save-backup.py backup   <src> <dest> [-Force | --force]
  py -3.14 tools\\save-backup.py verify   <dir> <manifest>
  py -3.14 tools\\save-backup.py restore  <backupdir> <dest> [-Force | --force] [--manifest PATH]

Exit codes: 0 = success / PASS; 1 = mismatch, corrupt/missing manifest, refusal
or I/O error; 2 = command-line usage error.

Manifest rules:
  * Every regular file under <dir> is recorded (nothing excluded by default):
    relative path with '/', size in bytes, lowercase SHA-256 hex.
  * Files are sorted by relative path; JSON is UTF-8, ASCII-escaped, LF,
    2-space indented with a fixed key order, so the bytes are deterministic
    apart from generated_utc.
  * Fields: schema=1, algorithm="sha256", generated_utc, file_count,
    total_bytes, files[{path,size,sha256}]. Empty directories are not recorded.
  * verify/restore treat the manifest file itself as metadata, not payload, when
    it lives inside the directory being checked (e.g. <backup>/manifest.json).
    A manifest stored elsewhere (--out / --manifest outside <dir>) excludes
    nothing.

Safety rules:
  * backup refuses a non-empty <dest> unless -Force/--force; -Force replaces
    <dest> with an exact copy of <src> plus manifest.json.
  * restore first verifies <backupdir> against its manifest; it refuses a
    non-empty <dest> unless -Force/--force; -Force replaces <dest> (it does not
    merge). Restored files are verified against the manifest afterwards.
  * Source/destination trees may not overlap (equal, or one inside the other),
    so -Force can never delete the source or the backup.
  * backup refuses a source that has a root-level file named manifest.json
    because the backup manifest would overwrite it.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import os
import shutil
import stat
import sys
from datetime import datetime, timezone
from pathlib import Path

SCHEMA = 1
HEX_DIGITS = set("0123456789abcdef")


class ToolError(Exception):
    """Operational error (missing directory, bad path, I/O failure)."""


class ManifestInvalid(Exception):
    """Manifest is missing, unreadable or corrupt."""


def sha256_file(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as fh:
        while True:
            chunk = fh.read(1024 * 1024)
            if not chunk:
                break
            h.update(chunk)
    return h.hexdigest()


def _resolved_relative(root: Path, candidate: Path):
    """Return candidate relative to root as a POSIX string, or None if outside."""
    try:
        return candidate.resolve().relative_to(root.resolve()).as_posix()
    except (ValueError, OSError):
        return None


def scan_tree(root: Path, exclude=()) -> list[dict]:
    """Hash every regular file under root, sorted by POSIX relative path."""
    root = Path(root)
    if not root.is_dir():
        raise ToolError(f"directory not found: {root}")
    excluded = set()
    for cand in exclude:
        if cand is None:
            continue
        rel = _resolved_relative(root, Path(cand))
        if rel is not None:
            excluded.add(rel)

    entries: list[dict] = []
    for dirpath, dirnames, filenames in os.walk(root, followlinks=False):
        dirnames.sort()
        base = Path(dirpath)
        for name in sorted(filenames):
            full = base / name
            rel = full.relative_to(root).as_posix()
            if rel in excluded:
                continue
            try:
                st = full.stat()
            except OSError as exc:
                raise ToolError(f"cannot stat {full}: {exc}") from exc
            if not stat.S_ISREG(st.st_mode):
                continue
            try:
                digest = sha256_file(full)
            except OSError as exc:
                raise ToolError(f"cannot read {full}: {exc}") from exc
            entries.append({"path": rel, "size": st.st_size, "sha256": digest})
    entries.sort(key=lambda e: e["path"])
    return entries


def build_manifest_dict(entries: list[dict]) -> dict:
    now = datetime.now(timezone.utc).replace(microsecond=0)
    return {
        "schema": SCHEMA,
        "algorithm": "sha256",
        "generated_utc": now.strftime("%Y-%m-%dT%H:%M:%SZ"),
        "file_count": len(entries),
        "total_bytes": sum(e["size"] for e in entries),
        "files": entries,
    }


def manifest_text(data: dict) -> str:
    return json.dumps(data, indent=2, ensure_ascii=True) + "\n"


def _valid_rel_path(rel) -> bool:
    if not isinstance(rel, str) or not rel:
        return False
    if rel.startswith("/") or "\\" in rel or ":" in rel:
        return False
    parts = rel.split("/")
    if any(p in ("", ".", "..") for p in parts):
        return False
    return True


def load_manifest(path: Path):
    """Parse and validate a manifest; return (entries_by_path, raw_dict)."""
    path = Path(path)
    if not path.is_file():
        raise ManifestInvalid(f"manifest not found: {path}")
    try:
        raw = path.read_bytes()
    except OSError as exc:
        raise ManifestInvalid(f"cannot read manifest {path}: {exc}") from exc
    try:
        data = json.loads(raw.decode("utf-8"))
    except (UnicodeDecodeError, json.JSONDecodeError) as exc:
        raise ManifestInvalid(f"corrupt manifest (not valid UTF-8 JSON): {exc}") from exc
    if not isinstance(data, dict):
        raise ManifestInvalid("corrupt manifest (top level is not an object)")
    if data.get("schema") != SCHEMA:
        raise ManifestInvalid(f"corrupt/unsupported manifest schema: {data.get('schema')!r}")
    if data.get("algorithm") != "sha256":
        raise ManifestInvalid(f"corrupt/unsupported manifest algorithm: {data.get('algorithm')!r}")
    if not isinstance(data.get("generated_utc"), str):
        raise ManifestInvalid("corrupt manifest (generated_utc missing or not a string)")
    files = data.get("files")
    if not isinstance(files, list):
        raise ManifestInvalid("corrupt manifest (files is not a list)")

    entries: dict[str, dict] = {}
    total = 0
    for idx, item in enumerate(files):
        if not isinstance(item, dict):
            raise ManifestInvalid(f"corrupt manifest (files[{idx}] is not an object)")
        rel = item.get("path")
        size = item.get("size")
        digest = item.get("sha256")
        if not _valid_rel_path(rel):
            raise ManifestInvalid(f"corrupt manifest (files[{idx}].path invalid: {rel!r})")
        if not isinstance(size, int) or isinstance(size, bool) or size < 0:
            raise ManifestInvalid(f"corrupt manifest (files[{idx}].size invalid: {size!r})")
        if (
            not isinstance(digest, str)
            or len(digest) != 64
            or any(ch not in HEX_DIGITS for ch in digest)
        ):
            raise ManifestInvalid(f"corrupt manifest (files[{idx}].sha256 invalid)")
        if rel in entries:
            raise ManifestInvalid(f"corrupt manifest (duplicate path: {rel})")
        entries[rel] = {"path": rel, "size": size, "sha256": digest}
        total += size

    if data.get("file_count") != len(entries):
        raise ManifestInvalid(
            f"corrupt manifest (file_count {data.get('file_count')!r} != {len(entries)} entries)"
        )
    if data.get("total_bytes") != total:
        raise ManifestInvalid(
            f"corrupt manifest (total_bytes {data.get('total_bytes')!r} != {total})"
        )
    return entries, data


def perform_verify(root: Path, manifest_path: Path) -> int:
    """Recompute root and compare with manifest. Print PASS/FAIL; return 0/1."""
    root = Path(root)
    manifest_path = Path(manifest_path)
    if not root.is_dir():
        print(f"FAIL: directory not found: {root}")
        return 1
    try:
        expected, _meta = load_manifest(manifest_path)
    except ManifestInvalid as exc:
        print(f"FAIL: {exc}")
        return 1

    # The manifest file itself is metadata, not payload, when it sits inside root.
    exclude = []
    if _resolved_relative(root, manifest_path) is not None:
        exclude.append(manifest_path)
    try:
        current_entries = scan_tree(root, exclude=exclude)
    except ToolError as exc:
        print(f"FAIL: {exc}")
        return 1

    current = {e["path"]: e for e in current_entries}
    missing = sorted(set(expected) - set(current))
    extra = sorted(set(current) - set(expected))
    changed = sorted(
        p
        for p in set(expected) & set(current)
        if expected[p]["size"] != current[p]["size"]
        or expected[p]["sha256"] != current[p]["sha256"]
    )
    expected_bytes = sum(e["size"] for e in expected.values())

    if not missing and not extra and not changed:
        print(
            f"PASS: {len(expected)} files, {expected_bytes} bytes match manifest "
            f"({manifest_path})"
        )
        print(f"  dir: {root}")
        return 0

    print(
        f"FAIL: {len(changed)} changed, {len(missing)} missing, {len(extra)} extra "
        f"(manifest: {len(expected)} files / {expected_bytes} bytes; dir: {len(current)} files)"
    )
    print(f"  dir: {root}")
    print(f"  manifest: {manifest_path}")
    for p in missing:
        print(f"  missing: {p}")
    for p in extra:
        print(f"  extra: {p}")
    for p in changed:
        e = expected[p]
        c = current[p]
        print(
            f"  changed: {p} (size {e['size']} -> {c['size']}, "
            f"sha256 {e['sha256'][:12]}... -> {c['sha256'][:12]}...)"
        )
    return 1


def _paths_overlap(a: Path, b: Path) -> bool:
    ar, br = a.resolve(), b.resolve()
    return ar == br or ar.is_relative_to(br) or br.is_relative_to(ar)


def _refuse_filesystem_root(p: Path) -> None:
    r = p.resolve()
    if r.parent == r:
        raise ToolError(f"refusing filesystem root as destination: {p}")


def _is_nonempty_dir(p: Path) -> bool:
    try:
        with os.scandir(p) as it:
            return next(it, None) is not None
    except OSError as exc:
        raise ToolError(f"cannot list directory {p}: {exc}") from exc


def cmd_manifest(args) -> int:
    root = Path(args.dir)
    if not root.is_dir():
        print(f"ERROR: directory not found: {root}", file=sys.stderr)
        return 1
    out = Path(args.out) if args.out else None
    exclude = [out] if out is not None else []
    try:
        entries = scan_tree(root, exclude=exclude)
    except ToolError as exc:
        print(f"ERROR: {exc}", file=sys.stderr)
        return 1
    data = build_manifest_dict(entries)
    text = manifest_text(data)
    if out is None:
        sys.stdout.write(text)
        return 0
    try:
        out.parent.mkdir(parents=True, exist_ok=True)
        tmp = out.with_name(out.name + ".tmp")
        tmp.write_bytes(text.encode("utf-8"))
        os.replace(tmp, out)
    except OSError as exc:
        print(f"ERROR: cannot write manifest {out}: {exc}", file=sys.stderr)
        return 1
    digest = hashlib.sha256(text.encode("utf-8")).hexdigest()
    print(
        f"manifest: wrote {out} ({data['file_count']} files, {data['total_bytes']} bytes, "
        f"manifest sha256 {digest[:16]}...)"
    )
    return 0


def cmd_backup(args) -> int:
    src = Path(args.src)
    dest = Path(args.dest)
    if not src.is_dir():
        print(f"ERROR: source directory not found: {src}", file=sys.stderr)
        return 1
    if dest.exists() and not dest.is_dir():
        print(f"ERROR: destination exists and is not a directory: {dest}", file=sys.stderr)
        return 1
    try:
        _refuse_filesystem_root(dest)
        if _paths_overlap(src, dest):
            print(
                f"ERROR: source and destination overlap: src={src.resolve()} "
                f"dest={dest.resolve()}",
                file=sys.stderr,
            )
            return 1
        if dest.is_dir() and _is_nonempty_dir(dest) and not args.force:
            print(
                f"ERROR: destination is not empty: {dest} "
                f"(use -Force/--force to replace it)",
                file=sys.stderr,
            )
            return 1
        entries = scan_tree(src)
    except ToolError as exc:
        print(f"ERROR: {exc}", file=sys.stderr)
        return 1
    if any(e["path"] == "manifest.json" for e in entries):
        print(
            "ERROR: source has a root-level manifest.json; refusing to overwrite it "
            "with the backup manifest",
            file=sys.stderr,
        )
        return 1
    try:
        if dest.exists():
            if args.force:
                shutil.rmtree(dest)
            # otherwise dest is an existing empty directory: reuse it
        shutil.copytree(src, dest, dirs_exist_ok=True, copy_function=shutil.copy2)
        data = build_manifest_dict(entries)
        manifest_path = dest / "manifest.json"
        manifest_path.write_bytes(manifest_text(data).encode("utf-8"))
    except OSError as exc:
        print(f"ERROR: backup failed: {exc}", file=sys.stderr)
        return 1
    print(
        f"backup: copied {len(entries)} files ({data['total_bytes']} bytes) "
        f"from {src} to {dest}"
    )
    print(f"backup: wrote {manifest_path}")
    if perform_verify(dest, manifest_path) != 0:
        print("ERROR: backup verification failed", file=sys.stderr)
        return 1
    return 0


def cmd_verify(args) -> int:
    return perform_verify(Path(args.dir), Path(args.manifest))


def cmd_restore(args) -> int:
    backupdir = Path(args.backupdir)
    dest = Path(args.dest)
    manifest_path = Path(args.manifest) if args.manifest else backupdir / "manifest.json"
    if not backupdir.is_dir():
        print(f"ERROR: backup directory not found: {backupdir}", file=sys.stderr)
        return 1
    if dest.exists() and not dest.is_dir():
        print(f"ERROR: destination exists and is not a directory: {dest}", file=sys.stderr)
        return 1
    try:
        expected, _meta = load_manifest(manifest_path)
    except ManifestInvalid as exc:
        print(f"ERROR: backup manifest unusable: {exc}", file=sys.stderr)
        return 1

    print("restore: verifying backup before restore ...")
    if perform_verify(backupdir, manifest_path) != 0:
        print("ERROR: backup failed verification; refusing to restore", file=sys.stderr)
        return 1

    try:
        _refuse_filesystem_root(dest)
        if _paths_overlap(backupdir, dest):
            print(
                f"ERROR: backup and destination overlap: backup={backupdir.resolve()} "
                f"dest={dest.resolve()}",
                file=sys.stderr,
            )
            return 1
        if _resolved_relative(dest, manifest_path) is not None:
            print(
                "ERROR: manifest path is inside the destination; refusing "
                "(restore would overwrite the manifest)",
                file=sys.stderr,
            )
            return 1
        if dest.is_dir() and _is_nonempty_dir(dest) and not args.force:
            print(
                f"ERROR: destination is not empty: {dest} "
                f"(use -Force/--force to replace it)",
                file=sys.stderr,
            )
            return 1
    except ToolError as exc:
        print(f"ERROR: {exc}", file=sys.stderr)
        return 1

    try:
        if dest.exists() and args.force:
            shutil.rmtree(dest)
        dest.mkdir(parents=True, exist_ok=True)
        # Recreate directory structure (including empty dirs) from the backup tree.
        for dirpath, _dirnames, _filenames in os.walk(backupdir, followlinks=False):
            rel = Path(dirpath).relative_to(backupdir)
            (dest / rel).mkdir(parents=True, exist_ok=True)
        for rel in sorted(expected):
            src_file = backupdir / rel
            dst_file = dest / rel
            dst_file.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(src_file, dst_file)
    except OSError as exc:
        print(f"ERROR: restore failed: {exc}", file=sys.stderr)
        return 1

    print(f"restore: copied {len(expected)} files to {dest}")
    if perform_verify(dest, manifest_path) != 0:
        print("ERROR: restored directory failed verification", file=sys.stderr)
        return 1
    return 0


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(
        prog="save-backup.py",
        description="SHA-256 manifest, backup, verify and restore for save folders (AC4 Living Caribbean lab tool).",
    )
    sub = parser.add_subparsers(dest="command", required=True)

    p_manifest = sub.add_parser(
        "manifest", help="write a deterministic SHA-256 manifest for a directory"
    )
    p_manifest.add_argument("dir", help="directory to scan")
    p_manifest.add_argument(
        "--out", default=None, help="output manifest path (default: print JSON to stdout)"
    )
    p_manifest.set_defaults(func=cmd_manifest)

    p_backup = sub.add_parser(
        "backup", help="copy a tree to dest and write manifest.json into dest"
    )
    p_backup.add_argument("src", help="source directory")
    p_backup.add_argument("dest", help="backup destination directory")
    p_backup.add_argument(
        "-Force",
        "--force",
        action="store_true",
        dest="force",
        help="replace a non-empty destination",
    )
    p_backup.set_defaults(func=cmd_backup)

    p_verify = sub.add_parser(
        "verify", help="verify a directory against a manifest (exit 0 pass / 1 mismatch)"
    )
    p_verify.add_argument("dir", help="directory to check")
    p_verify.add_argument("manifest", help="manifest JSON to check against")
    p_verify.set_defaults(func=cmd_verify)

    p_restore = sub.add_parser(
        "restore", help="verify a backup, restore it to dest, then verify dest"
    )
    p_restore.add_argument("backupdir", help="backup directory containing manifest.json")
    p_restore.add_argument("dest", help="restore destination directory")
    p_restore.add_argument(
        "-Force",
        "--force",
        action="store_true",
        dest="force",
        help="replace a non-empty destination",
    )
    p_restore.add_argument(
        "--manifest",
        default=None,
        help="manifest path (default: <backupdir>/manifest.json)",
    )
    p_restore.set_defaults(func=cmd_restore)
    return parser


def main(argv=None) -> int:
    for stream in (sys.stdout, sys.stderr):
        try:
            stream.reconfigure(errors="backslashreplace", line_buffering=True)
        except (AttributeError, ValueError):
            pass
    args = build_parser().parse_args(argv)
    try:
        return args.func(args)
    except KeyboardInterrupt:
        print("ERROR: interrupted", file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
