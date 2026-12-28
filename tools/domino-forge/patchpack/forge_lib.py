"""AC4 Black Flag v27 `.forge` + datafile reader/writer for the T-019 Domino patch-pack pipeline.

Self-contained (stdlib only) so the pipeline under `tools/t019/` can be reused without ac4map or
prior-art projects. Layout facts match the project's read-only references:
  - ac4map `crates/ac4map/src/layout.rs` / `write.rs` (v27 header + FileSet + index/info records)
  - `D:\\Default Project\\projects\\ac3-map-unlock\\tools\\ownmap\\forge_v27.py` (v27 reader)
  - `D:\\Default Project\\projects\\assassins-creed\\ac4blunderbuss\\cpmod\\forgelib.py` (write_forge)
  - `extracted/logic/README.md` (datafile + container layout, LZO1X via tools/lzo1x.py)

Writing uses stored (uncompressed) container blocks (the engine reads them; proven live by the
prior-art Domino/Rope mod forges built with this same layout) and a small TitleScreen-style forge
(entry 0 = the game's GlobalMetaFile, then the override entries keyed by their retail file_id).
"""
from __future__ import annotations

import hashlib
import os
import struct
import time

import lzo1x

FORGE_MAGIC = b"scimitar\0"
CONTAINER_MAGIC = 0x1004FA9957FBAA33
SLOTS, SET_AT = 5000, 1094


class ForgeError(Exception):
    pass


def sha256_bytes(b: bytes) -> str:
    return hashlib.sha256(b).hexdigest()


def sha256_file(path: str) -> str:
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def adler32_0(b: bytes) -> int:
    a = s = 0
    for i in range(0, len(b), 5552):
        for x in b[i:i + 5552]:
            a += x
            s += a
        a %= 65521
        s %= 65521
    return (s << 16) | a


def decode_container(b: bytes, at: int):
    if struct.unpack_from("<Q", b, at)[0] != CONTAINER_MAGIC:
        raise ForgeError("no container at %#x" % at)
    n = struct.unpack_from("<H", b, at + 15)[0]
    pos = at + 17 + 4 * n
    out = bytearray()
    for i in range(n):
        raw, packed = struct.unpack_from("<HH", b, at + 17 + 4 * i)
        blob = b[pos + 4:pos + 4 + packed]
        pos += 4 + packed
        if len(blob) != packed:
            raise ForgeError("container block truncated at %#x" % at)
        out += blob if packed >= raw else lzo1x.decompress(blob, raw)
    return bytes(out), pos


def container(data: bytes, max_block: int = 0x8000) -> bytes:
    """One container with every block stored raw (engine reads stored blocks)."""
    blocks = [data[i:i + max_block] for i in range(0, len(data), max_block)] or [b""]
    out = bytearray(struct.pack("<QhBHHH", CONTAINER_MAGIC, 1, 0, max_block, max_block, len(blocks)))
    for k in blocks:
        out += struct.pack("<HH", len(k), len(k))
    for k in blocks:
        out += struct.pack("<I", adler32_0(k)) + k
    return bytes(out)


class Record:
    def __init__(s, id, cls, name, name_len_raw, prefix, body, extra):
        s.id, s.cls, s.name, s.name_len_raw, s.prefix, s.body, s.extra = (
            id, cls, name, name_len_raw, prefix, body, extra)


class Datafile:
    def __init__(s, stored: bytes):
        pl = struct.unpack_from("<I", stored)[0]
        s.prefetch = stored[4:4 + pl]
        table, nxt = decode_container(stored, 4 + pl)
        data, end = decode_container(stored, nxt)
        if end != len(stored):
            raise ForgeError("datafile has trailing bytes")
        n = struct.unpack_from("<H", table)[0]
        te = 2
        pos = 0
        s.records = []
        for _ in range(n):
            rid, size, k = struct.unpack_from("<QIH", table, te)
            extra = list(struct.unpack_from("<%dH" % k, table, te + 14))
            te += 14 + 2 * k
            cls, bsize, nl = struct.unpack_from("<IiI", data, pos)
            ln = nl & 0xFFFFFF
            name = data[pos + 12:pos + 12 + ln].decode("latin-1")
            rec_end = pos + size
            body = data[rec_end - bsize:rec_end]
            if len(body) < 13 or struct.unpack_from("<Q", body, 1)[0] != rid:
                raise ForgeError("record %#x body id mismatch" % rid)
            s.records.append(Record(rid, cls, name, nl, data[pos + 12 + ln:rec_end - bsize], body, extra))
            pos = rec_end
        if pos != len(data):
            raise ForgeError("records cover %d of %d bytes" % (pos, len(data)))

    def find(s, rid):
        return next((r for r in s.records if r.id == rid), None)

    def serialize(s) -> bytes:
        table = bytearray(struct.pack("<H", len(s.records)))
        stream = bytearray()
        for r in s.records:
            nb = r.name.encode("latin-1")
            size = 12 + len(nb) + len(r.prefix) + len(r.body)
            table += struct.pack("<QIH", r.id, size, len(r.extra)) + struct.pack("<%dH" % len(r.extra), *r.extra)
            stream += struct.pack("<IiI", r.cls, len(r.body), (r.name_len_raw & 0xFF000000) | len(nb))
            stream += nb + r.prefix + r.body
        return struct.pack("<I", len(s.prefetch)) + s.prefetch + container(bytes(table)) + container(bytes(stream))


class Entry:
    def __init__(s, forge, offset, id, size, cls, name, timestamp=0):
        s.forge, s.offset, s.id, s.size, s.cls, s.name, s.timestamp = forge, offset, id, size, cls, name, timestamp

    def read(s) -> bytes:
        with open(s.forge, "rb") as f:
            f.seek(s.offset)
            return f.read(s.size)


def forge_entries(path: str) -> list[Entry]:
    with open(path, "rb") as f:
        h = f.read(0x41A + 44)
        if len(h) < 0x41A + 44 or h[:9] != FORGE_MAGIC or struct.unpack_from("<I", h, 9)[0] != 27:
            raise ForgeError("%s: not a version 27 forge" % path)
        so = struct.unpack_from("<q", h, 0x41A + 0x24)[0]
        out = []
        while so >= 0:
            f.seek(so)
            sh = f.read(48)
            n = struct.unpack_from("<I", sh)[0]
            io = struct.unpack_from("<q", sh, 8)[0]
            nxt = struct.unpack_from("<q", sh, 0x10)[0]
            info = struct.unpack_from("<q", sh, 0x20)[0]
            f.seek(io)
            idx = f.read(20 * n)
            f.seek(info)
            inf = f.read(192 * n)
            for i in range(n):
                off, rid, size = struct.unpack_from("<qQi", idx, 20 * i)
                m = inf[192 * i:192 * i + 192]
                out.append(Entry(path, off, rid, size, struct.unpack_from("<I", m, 0x10)[0],
                                 m[0x2C:0xAC].split(b"\0")[0].decode("latin-1"),
                                 struct.unpack_from("<I", m, 0x28)[0]))
            so = nxt
    return out


def find_entry(path: str, name: str) -> Entry:
    for e in forge_entries(path):
        if e.name == name:
            return e
    raise ForgeError("%s: no entry named %r" % (path, name))


def find_entry_by_id(path: str, file_id: int) -> Entry:
    for e in forge_entries(path):
        if e.id == file_id:
            return e
    raise ForgeError("%s: no entry id %#x" % (path, file_id))


def fnv64(s: str) -> int:
    h = 0xCBF29CE484222325
    for c in s.encode("latin-1"):
        h = ((h ^ c) * 0x100000001B3) & 0xFFFFFFFFFFFFFFFF
    return h


def write_forge(out_path: str, game_dir: str, entries, stamp=None):
    """Small mod forge like the prior-art Domino probe packs: entry 0 = the game's own
    GlobalMetaFile (id 16) from DataPC_TitleScreen.forge, then `entries` = [(file_id, root_class,
    name, stored_bytes, info_or_None)] keyed by the retail file_id they override. 5000
    index/info slots, data padded to 32 KiB."""
    g = find_entry(os.path.join(game_dir, "DataPC_TitleScreen.forge"), "GlobalMetaFile")
    with open(g.forge, "rb") as f:
        f.seek(g.offset)
        meta = f.read(g.size)
    meta_info = None
    with open(g.forge, "rb") as f:
        h = f.read(0x41A + 44)
        so = struct.unpack_from("<q", h, 0x41A + 0x24)[0]
        f.seek(so)
        sh = f.read(48)
        info0 = struct.unpack_from("<q", sh, 0x20)[0]
        f.seek(info0)
        meta_info = f.read(192)   # slot 0 is the GlobalMetaFile (id 16), same as prior-art write_forge
    if meta_info is None or len(meta_info) != 192:
        raise ForgeError("GlobalMetaFile info record not found in %s" % g.forge)
    n = len(entries) + 1
    index_at = SET_AT + 48
    info_at = index_at + SLOTS * 20
    info_end = info_at + SLOTS * 192
    b = bytearray(info_end)
    b[0:9] = FORGE_MAGIC
    struct.pack_into("<IQQI", b, 9, 27, 0x41A, 16, 1)
    dh = 0x41A
    struct.pack_into("<II", b, dh, n, 2)
    struct.pack_into("<iiIIq", b, dh + 0x14, -1, -1, SLOTS, 1, SET_AT)
    struct.pack_into("<IIqqiiqq", b, SET_AT, n, 2, index_at, -1, 0, SLOTS - 1, info_at, info_end)
    stamp = int(time.time()) & 0xFFFFFFFF if stamp is None else stamp
    data = bytearray()
    rows = [(16, 0, "GlobalMetaFile", meta, meta_info)] + [tuple(e) + (None,) if len(e) == 4 else tuple(e) for e in entries]
    for i, (rid, cls, name, stored, info) in enumerate(rows):
        off = info_end + len(data)
        data += stored
        struct.pack_into("<qQi", b, index_at + 20 * i, off, rid, len(stored))
        m = info_at + 192 * i
        if info is not None:
            b[m:m + 192] = info
        else:
            struct.pack_into("<iQ", b, m, len(stored), fnv64(name))
            struct.pack_into("<I", b, m + 0x10, cls & 0xFFFFFFFF)
            struct.pack_into("<I", b, m + 0x28, stamp)
            nb = name.encode("latin-1")[:127]
            b[m + 0x2C:m + 0x2C + len(nb)] = nb
            struct.pack_into("<I", b, m + 0xAC, 4)
            struct.pack_into("<I", b, m + 0xB8, 4)
        struct.pack_into("<ii", b, m + 0x1C, i + 1 if i + 1 < n else -1, -1 if i == 0 else i - 1)
        struct.pack_into("<i", b, m, len(stored))
    b += data
    if len(b) % 0x8000:
        b += bytes(0x8000 - len(b) % 0x8000)
    os.makedirs(os.path.dirname(os.path.abspath(out_path)), exist_ok=True)
    with open(out_path, "wb") as f:
        f.write(b)
    return len(b)
