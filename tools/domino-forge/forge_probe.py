#!/usr/bin/env python3
"""Assassin's Creed IV Black Flag (PC) .forge probe.

Format: see docs/research/AC4-FORGE.md. Run with `python -I`.

Commands
  info    <forge>                          header + fileset summary
  list    <forge> [--grep RE]              forge entries (datafiles)
  csv     <forge> [-o out.csv]             dump the forge index to CSV
  df      <forge> <id|name>                list the resources inside one datafile
  extract <forge> <id|name> [-o DIR] [--raw]
                                           write the decompressed resources
                                           (or the raw on-disk datafile with --raw)
  scan    <forge> [-o out.csv] [--limit N] decompress every datafile and dump
                                           every resource (type, id, name, size)
  find    <dir> <regex>                    grep datafile names across all forges

Type hashes are CRC32 (zlib) of the class name; names resolve from
tools/out/class_names.txt (one name per line) when present, else from the
built-in table below.
"""
from __future__ import annotations

import argparse
import csv
import os
import re
import struct
import sys
import zlib
from dataclasses import dataclass, field

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lzo1x  # noqa: E402

FORGE_MAGIC = b"scimitar\x00"
FORGE_VERSION_AC4 = 27
CONTAINER_MAGIC = 0x1004FA9957FBAA33
HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "out")

KNOWN_CLASSES = [
    "TextureMap", "TextureSet", "Material", "MaterialTemplate", "Mesh", "Skeleton",
    "Animation", "BuildTable", "Entity", "EntityGroup", "LODSelector", "Visual",
    "Skin", "World", "DataLayer", "CompiledMesh", "GlobalMetaFile", "MeshShape",
    "FXPack", "Cloth", "ClothSettings", "SoundPack", "Mission", "AnimationList",
    "MetaFile", "GraphicObjectInstanceData", "MipMap",
]


def load_class_names(path: str | None = None) -> dict[int, str]:
    names = {zlib.crc32(n.encode()): n for n in KNOWN_CLASSES}
    path = path or os.path.join(OUT, "class_names.txt")
    if os.path.exists(path):
        with open(path, "r", encoding="utf-8", errors="replace") as fh:
            for line in fh:
                n = line.strip()
                if n:
                    names.setdefault(zlib.crc32(n.encode()), n)
    return names


def type_name(h: int, names: dict[int, str]) -> str:
    return names.get(h, f"0x{h:08X}")


# --------------------------------------------------------------------- forge
@dataclass
class ForgeEntry:
    index: int
    offset: int
    file_id: int
    size: int
    name: str = ""
    type_hash: int = 0          # "Extension": class hash of the datafile's root resource
    umac_hash: int = 0
    timestamp: int = 0
    next_index: int = 0
    prev_index: int = 0
    raw_info: bytes = b""


@dataclass
class Forge:
    path: str
    version: int = 0
    header_offset: int = 0
    entry_count: int = 0
    max_entries_per_set: int = 0
    fileset_count: int = 0
    entries: list[ForgeEntry] = field(default_factory=list)

    @classmethod
    def open(cls, path: str) -> "Forge":
        self = cls(path)
        with open(path, "rb") as f:
            head = f.read(0x41A)
            if head[:9] != FORGE_MAGIC:
                raise ValueError("not a scimitar forge")
            self.version, self.header_offset = struct.unpack_from("<IQ", head, 9)
            if self.version != FORGE_VERSION_AC4:
                raise ValueError(f"forge version {self.version}, expected 27")
            f.seek(self.header_offset)
            dh = f.read(44)
            (self.entry_count, _u2) = struct.unpack_from("<II", dh, 0)
            (_first_free, _x, self.max_entries_per_set, self.fileset_count,
             set_off) = struct.unpack_from("<iiIIq", dh, 20)
            seen = set()
            while set_off not in (-1, 0) and set_off not in seen:
                seen.add(set_off)
                f.seek(set_off)
                sh = f.read(48)
                (n, _u, idx_off, next_set, first_i, _last_i, info_off,
                 _info_end) = struct.unpack_from("<IIqqiiqq", sh)
                f.seek(idx_off)
                idx = f.read(20 * n)
                f.seek(info_off)
                info = f.read(192 * n)
                for i in range(n):
                    off, fid, size = struct.unpack_from("<qQi", idx, 20 * i)
                    rec = info[192 * i:192 * (i + 1)]
                    (_len, umac, _ev, ext, _r1, _r2, nxt, prv, _par,
                     ts) = struct.unpack_from("<iQiIiiiiiI", rec)
                    name = rec[44:172].split(b"\0", 1)[0].decode("utf-8", "replace")
                    self.entries.append(ForgeEntry(first_i + i, off, fid, size, name, ext,
                                                   umac, ts, nxt, prv, rec))
                set_off = next_set
        return self

    def read_raw(self, e: ForgeEntry) -> bytes:
        with open(self.path, "rb") as f:
            f.seek(e.offset)
            return f.read(e.size)

    def find(self, key: str) -> ForgeEntry:
        try:
            k = int(key, 0)
            for e in self.entries:
                if e.file_id == k:
                    return e
        except ValueError:
            pass
        for e in self.entries:
            if e.name == key:
                return e
        lk = key.lower()
        for e in self.entries:
            if lk in e.name.lower():
                return e
        raise KeyError(key)


# ------------------------------------------------------------------ datafile
@dataclass
class Container:
    version: int
    algorithm: int
    max_uncompressed: int
    max_compressed: int
    blocks: list[tuple[int, int, int]]   # (uncompressed, compressed, adler32)
    data: bytes
    end: int


def read_container(buf: bytes, pos: int, decode: bool = True) -> Container:
    magic, = struct.unpack_from("<Q", buf, pos)
    if magic != CONTAINER_MAGIC:
        raise ValueError(f"bad container magic 0x{magic:016X} at {pos}")
    ver, algo, maxu, maxc, nb = struct.unpack_from("<hBHHH", buf, pos + 8)
    pos += 17
    sizes = [struct.unpack_from("<HH", buf, pos + 4 * i) for i in range(nb)]
    pos += 4 * nb
    out = bytearray()
    blocks = []
    for us, cs in sizes:
        # a size of 0 would mean 0x10000; BF uses 32 KiB blocks so never hit.
        chk, = struct.unpack_from("<I", buf, pos)
        pos += 4
        chunk = buf[pos:pos + cs]
        pos += cs
        blocks.append((us, cs, chk))
        if decode:
            out += chunk if us == cs else lzo1x.decompress(chunk, us)
    return Container(ver, algo, maxu, maxc, blocks, bytes(out), pos)


@dataclass
class Resource:
    index: int
    type_hash: int
    name: str
    name_encrypted: bool
    file_id: int
    prefix: bytes        # 1 byte (0x00), or 12*N+8 bytes when prefix[0]==1
    body_offset: int     # offset of the body inside the decompressed data stream
    body_size: int       # size field (body only, prefix excluded)
    table_size: int = 0  # size recorded in the header table (whole record)

    @property
    def body_type(self) -> int:
        return self.type_hash


@dataclass
class DataFile:
    prefetch: bytes
    table: list[tuple[int, int, int]]   # (file_id, record_size, u16 flags)
    resources: list[Resource]
    data: bytes
    header_container: Container
    data_container: Container

    def body(self, r: Resource) -> bytes:
        return self.data[r.body_offset:r.body_offset + r.body_size]

    def full(self, r: Resource) -> bytes:
        """prefix + body, i.e. what AnvilToolkit writes as an extracted file."""
        return r.prefix + self.body(r)


def parse_datafile(raw: bytes) -> DataFile:
    pre_len, = struct.unpack_from("<I", raw, 0)
    if pre_len == 1:
        raise ValueError("GlobalMetaFile, not a datafile")
    prefetch = raw[4:4 + pre_len]
    hc = read_container(raw, 4 + pre_len)
    dc = read_container(raw, hc.end)
    t = hc.data
    count, = struct.unpack_from("<H", t, 0)
    table = [struct.unpack_from("<QIH", t, 2 + 14 * i) for i in range(count)]
    d = dc.data
    res = []
    pos = 0
    for i in range(count):
        th, size, nlen = struct.unpack_from("<IiI", d, pos)
        pos += 12
        enc = (nlen >> 24) != 0
        if enc:
            nl = nlen & 0xFFFFFF
            nl = (nl + 15) & ~15 if nl else 0
            name = ""
            pos += nl
        else:
            name = d[pos:pos + nlen].decode("utf-8", "replace")
            pos += nlen
        p0 = d[pos]
        plen = 1
        if p0 == 1:
            n, = struct.unpack_from("<I", d, pos + 4)
            plen = 12 * n + 8
        prefix = d[pos:pos + plen]
        pos += plen
        fid, = struct.unpack_from("<Q", d, pos + 1)
        r = Resource(i, th, name, enc, fid, prefix, pos, size,
                     table[i][1] if i < len(table) else 0)
        res.append(r)
        pos += size
    return DataFile(prefetch, table, res, d, hc, dc)


# ----------------------------------------------------------------------- cli
def cmd_info(a):
    fg = Forge.open(a.forge)
    print(f"{a.forge}\n  version {fg.version}  header@{fg.header_offset}  entries {fg.entry_count}"
          f"  per-set {fg.max_entries_per_set}  filesets {fg.fileset_count}  parsed {len(fg.entries)}")


def cmd_list(a):
    fg = Forge.open(a.forge)
    names = load_class_names()
    rx = re.compile(a.grep, re.I) if a.grep else None
    for e in fg.entries:
        if rx and not rx.search(e.name):
            continue
        print(f"{e.index:6d} id=0x{e.file_id:016X} off={e.offset:11d} size={e.size:10d} "
              f"{type_name(e.type_hash, names):24s} {e.name}")


def cmd_csv(a):
    fg = Forge.open(a.forge)
    names = load_class_names()
    out = a.o or os.path.join(OUT, os.path.basename(a.forge) + ".index.csv")
    os.makedirs(os.path.dirname(out), exist_ok=True)
    with open(out, "w", newline="", encoding="utf-8") as fh:
        w = csv.writer(fh)
        w.writerow(["index", "file_id", "offset", "size", "type_hash", "type", "name", "timestamp"])
        for e in fg.entries:
            w.writerow([e.index, f"0x{e.file_id:016X}", e.offset, e.size, f"0x{e.type_hash:08X}",
                        type_name(e.type_hash, names), e.name, e.timestamp])
    print(f"wrote {len(fg.entries)} rows -> {out}")


def cmd_df(a):
    fg = Forge.open(a.forge)
    names = load_class_names()
    e = fg.find(a.key)
    df = parse_datafile(fg.read_raw(e))
    print(f"datafile '{e.name}' id=0x{e.file_id:016X} raw={e.size} decompressed={len(df.data)} "
          f"resources={len(df.resources)} prefetch={len(df.prefetch)}")
    for r in df.resources:
        print(f"  {r.index:5d} id=0x{r.file_id:016X} {type_name(r.type_hash, names):28s} "
              f"size={r.body_size:9d} prefix={len(r.prefix):3d} {r.name}")


def cmd_extract(a):
    fg = Forge.open(a.forge)
    names = load_class_names()
    e = fg.find(a.key)
    out = a.o or os.path.join(OUT, "extract", re.sub(r"[^\w.-]+", "_", e.name))
    os.makedirs(out, exist_ok=True)
    raw = fg.read_raw(e)
    if a.raw:
        p = os.path.join(out, f"{e.file_id:016X}.data")
        open(p, "wb").write(raw)
        print(p)
        return
    df = parse_datafile(raw)
    for r in df.resources:
        nm = re.sub(r"[^\w.-]+", "_", r.name or f"{r.file_id:016X}")
        p = os.path.join(out, f"{r.index}_{nm}.{type_name(r.type_hash, names)}")
        open(p, "wb").write(df.full(r))
    print(f"wrote {len(df.resources)} resources -> {out}")


def cmd_scan(a):
    fg = Forge.open(a.forge)
    names = load_class_names()
    out = a.o or os.path.join(OUT, os.path.basename(a.forge) + ".resources.csv")
    os.makedirs(os.path.dirname(out), exist_ok=True)
    counts: dict[int, int] = {}
    bytes_by: dict[int, int] = {}
    nerr = 0
    with open(out, "w", newline="", encoding="utf-8") as fh, open(fg.path, "rb") as f:
        w = csv.writer(fh)
        w.writerow(["forge_index", "datafile_id", "datafile_name", "res_index", "file_id",
                    "type_hash", "type", "body_size", "name"])
        ents = fg.entries[: a.limit] if a.limit else fg.entries
        for k, e in enumerate(ents):
            f.seek(e.offset)
            raw = f.read(e.size)
            try:
                df = parse_datafile(raw)
            except Exception as ex:  # metafile, prefetch infos, ...
                nerr += 1
                w.writerow([e.index, f"0x{e.file_id:016X}", e.name, -1, "", "", f"ERR {ex}", e.size, ""])
                continue
            for r in df.resources:
                counts[r.type_hash] = counts.get(r.type_hash, 0) + 1
                bytes_by[r.type_hash] = bytes_by.get(r.type_hash, 0) + r.body_size
                w.writerow([e.index, f"0x{e.file_id:016X}", e.name, r.index, f"0x{r.file_id:016X}",
                            f"0x{r.type_hash:08X}", type_name(r.type_hash, names), r.body_size, r.name])
            if k % 200 == 0:
                print(f"  {k}/{len(ents)}", file=sys.stderr)
    print(f"wrote {out}; {nerr} non-datafile entries")
    for h, c in sorted(counts.items(), key=lambda kv: -kv[1]):
        print(f"{c:8d} {bytes_by[h]:12d}  0x{h:08X} {type_name(h, names)}")


def cmd_find(a):
    rx = re.compile(a.regex, re.I)
    names = load_class_names()
    for fn in sorted(os.listdir(a.dir)):
        if not fn.lower().endswith(".forge"):
            continue
        fg = Forge.open(os.path.join(a.dir, fn))
        for e in fg.entries:
            if rx.search(e.name):
                print(f"{fn:32s} {e.index:6d} id=0x{e.file_id:016X} off={e.offset:11d} "
                      f"size={e.size:10d} {type_name(e.type_hash, names):20s} {e.name}")


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sp = ap.add_subparsers(dest="cmd", required=True)
    p = sp.add_parser("info"); p.add_argument("forge"); p.set_defaults(fn=cmd_info)
    p = sp.add_parser("list"); p.add_argument("forge"); p.add_argument("--grep"); p.set_defaults(fn=cmd_list)
    p = sp.add_parser("csv"); p.add_argument("forge"); p.add_argument("-o"); p.set_defaults(fn=cmd_csv)
    p = sp.add_parser("df"); p.add_argument("forge"); p.add_argument("key"); p.set_defaults(fn=cmd_df)
    p = sp.add_parser("extract"); p.add_argument("forge"); p.add_argument("key"); p.add_argument("-o")
    p.add_argument("--raw", action="store_true"); p.set_defaults(fn=cmd_extract)
    p = sp.add_parser("scan"); p.add_argument("forge"); p.add_argument("-o"); p.add_argument("--limit", type=int)
    p.set_defaults(fn=cmd_scan)
    p = sp.add_parser("find"); p.add_argument("dir"); p.add_argument("regex"); p.set_defaults(fn=cmd_find)
    a = ap.parse_args(argv)
    a.fn(a)


if __name__ == "__main__":
    main()
