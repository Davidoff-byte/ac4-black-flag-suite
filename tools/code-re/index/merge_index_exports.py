#!/usr/bin/env python3
"""merge_index_exports.py - concatenate per-binary IDB export TSVs into combined TSVs.

Combined files are byte-exact: header of sp file + sp data lines + mp data lines (header skipped)
with LF line endings. Source per-binary files are left untouched.
"""
from __future__ import annotations
import hashlib, json, sys
from pathlib import Path

OUT = Path(r"D:\AC4-RE\decomp\index\wp3")
FILES = ["strings", "function_xrefs", "function_strings", "function_data_refs"]


def sha256_file(p: Path) -> str:
    h = hashlib.sha256()
    with open(p, "rb") as f:
        for b in iter(lambda: f.read(1 << 20), b""):
            h.update(b)
    return h.hexdigest()


def main():
    info = {"schema": "ac4-wp3-merged-exports/1", "files": {}}
    for name in FILES:
        sp = OUT / f"{name}-sp.tsv"
        mp = OUT / f"{name}-mp.tsv"
        bsp = sp.read_bytes().replace(b"\r\n", b"\n")
        bmp = mp.read_bytes().replace(b"\r\n", b"\n")
        assert bsp.endswith(b"\n") and bmp.endswith(b"\n")
        sp_lines = bsp.split(b"\n")[:-1]
        mp_lines = bmp.split(b"\n")[:-1]
        assert sp_lines[0] == mp_lines[0], f"header mismatch {name}"
        combined = b"\n".join(sp_lines + mp_lines[1:]) + b"\n"
        cp = OUT / f"{name}.tsv"
        cp.write_bytes(combined)
        info["files"][name] = {
            "combined": {"file": cp.name, "bytes": len(combined), "sha256": sha256_file(cp),
                         "rows": len(sp_lines) + len(mp_lines) - 2},
            "sp": {"file": sp.name, "rows": len(sp_lines) - 1, "sha256": sha256_file(sp)},
            "mp": {"file": mp.name, "rows": len(mp_lines) - 1, "sha256": sha256_file(mp)},
        }
    p = OUT / "merge-manifest.json"
    p.write_text(json.dumps(info, indent=2, sort_keys=True) + "\n", encoding="utf-8")
    print(json.dumps({k: v["combined"] for k, v in info["files"].items()}, indent=1))


if __name__ == "__main__":
    main()
