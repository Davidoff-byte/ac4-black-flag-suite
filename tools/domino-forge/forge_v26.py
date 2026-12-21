#!/usr/bin/env python3
"""AC4 multiplayer .forge reader for forge version 26 (index-only).

BF-RW `forge_probe.py` (`Forge.open`, copied unmodified in this folder) accepts
forge version 27 only; the 22 archives under `multi/` of the target Steam
install are version 26 and raise `ValueError: forge version 26, expected 27`.
This module is a small compatibility reader that returns the SAME
`forge_probe.Forge` / `forge_probe.ForgeEntry` objects for a version-26 index,
so the catalog builder can treat all 62 archives uniformly. It does NOT touch
datafile payloads (the catalog is index-level only).

Version 26 vs 27 layout, as observed on the target install and matched against
`bf-coop/tools/ac4_forge.py` (its v25/26 branch):

  field                         v26                     v27 (forge_probe.py)
  ---------------------------   ---------------------   -------------------------
  header_offset (fdh)           u64 @ 9                 u64 @ 9
  max_entries / filesets /      u32 @ 24, u32 @ 28,     (from "<iiIIq" @ 20)
  fileset-chain offset          i64 @ 32                i64 @ 36 (0x24)
  fileset header (48 bytes)     same `<IIqqiiqq`        same
  index record (offset,id,size) 16 bytes `<QII`         20 bytes `<qQI` (id u64)
  info/name record              0xBC bytes              0xC0 bytes
  info fields >= +16            same offsets as v27     `_len,umac,_ev,ext,...`
  name string                   rec[0x2C:0xAC]          rec[0x2C:0xAC]

`forge_probe.py` and `lzo1x.py` stay byte-identical to the BF-RW originals
(sha256 recorded in reports/T-003.md).
"""
from __future__ import annotations

import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import forge_probe as fp  # noqa: E402

FORGE_VERSION_V26 = 26


def open_v26(path: str) -> fp.Forge:
    """Open a forge version 26 and return a forge_probe.Forge with .entries."""
    fg = fp.Forge(path)
    with open(path, "rb") as f:
        head = f.read(0x41A)
        if head[:9] != fp.FORGE_MAGIC:
            raise ValueError("not a scimitar forge")
        version, header_offset = struct.unpack_from("<IQ", head, 9)
        if version != FORGE_VERSION_V26:
            raise ValueError(f"forge version {version}, expected 26")
        fg.version = version
        fg.header_offset = header_offset
        f.seek(header_offset)
        dh = f.read(44)
        (fg.entry_count, _u2) = struct.unpack_from("<II", dh, 0)
        (fg.max_entries_per_set, fg.fileset_count,
         set_off) = struct.unpack_from("<IIq", dh, 24)
        seen = set()
        while set_off not in (-1, 0) and set_off not in seen:
            seen.add(set_off)
            f.seek(set_off)
            sh = f.read(48)
            (n, _u, idx_off, next_set, first_i, _last_i, info_off,
             _info_end) = struct.unpack_from("<IIqqiiqq", sh)
            f.seek(idx_off)
            idx = f.read(16 * n)
            f.seek(info_off)
            info = f.read(0xBC * n)
            for i in range(n):
                off, fid, size = struct.unpack_from("<QII", idx, 16 * i)
                rec = info[0xBC * i:0xBC * (i + 1)]
                (_len, umac, _ev, ext, _r1, _r2, nxt, prv, _par,
                 ts) = struct.unpack_from("<iQiIiiiiiI", rec)
                name = rec[44:172].split(b"\0", 1)[0].decode("utf-8", "replace")
                fg.entries.append(fp.ForgeEntry(first_i + i, off, fid, size, name,
                                                ext, umac, ts, nxt, prv, rec))
            set_off = next_set
    return fg


def open_any(path: str) -> fp.Forge:
    """Version dispatcher: 27 -> forge_probe.Forge.open, 26 -> open_v26."""
    with open(path, "rb") as f:
        head = f.read(0x41A)
    if head[:9] != fp.FORGE_MAGIC:
        raise ValueError("not a scimitar forge")
    version, = struct.unpack_from("<I", head, 9)
    if version == fp.FORGE_VERSION_AC4:
        return fp.Forge.open(path)
    if version == FORGE_VERSION_V26:
        return open_v26(path)
    raise ValueError(f"forge version {version}, expected 27 or 26")


if __name__ == "__main__":
    for p in sys.argv[1:]:
        fg = open_any(p)
        print(f"{p}\n  version {fg.version} header@{fg.header_offset} "
              f"entries {fg.entry_count} per-set {fg.max_entries_per_set} "
              f"filesets {fg.fileset_count} parsed {len(fg.entries)}")
        for e in fg.entries:
            print(f"{e.index:6d} id=0x{e.file_id:016X} off={e.offset:11d} "
                  f"size={e.size:10d} 0x{e.type_hash:08X} {e.name}")
