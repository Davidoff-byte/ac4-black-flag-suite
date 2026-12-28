"""Carry a datafile's companion files into a mod forge under ids of their own (no hooks).

Why: the engine looks for the files a datafile prefetches only in the forge the datafile came from, so an override of
Edward's datafile from Mods needs them (live 2026-12-16: none carried = invisible Edward). But a file in a mod forge also
replaces the file of that id for everything else, even with the same bytes (live 2026-12-16: 71 carried under retail ids =
grey Edward, broken smoke; the map editor saw the same, ac4map/src/modmap.rs carry()). So, as ac4map does for a mod cell:
every carried file gets a new id, the records inside its multi-record files get new ids, and every mention in the
override and in the carried files is pointed at the new ids. TextureMap bodies are pixel data: only their own id moves.
"""
import struct
TEXTURE_MAP = 0xA2B7E917  # crc32('TextureMap'), checked below against the retail record

def companions(pf):
    """[(id, entry bytes)] of a prefetch block, plus (head, tail offsets) to rebuild it."""
    if not pf: return [], 0
    w = lambda o: struct.unpack_from('<H', pf, o)[0]; o = 2
    for _ in range(w(0)): o += 2 + w(o) * 9
    at = o; n = w(o); o += 2; out = []
    for _ in range(n):
        ln = 11 + 2 * w(o + 9); out.append((struct.unpack_from('<Q', pf, o)[0], pf[o:o + ln])); o += ln
    assert o == len(pf), 'prefetch parse'
    return out, at

def rebuild_prefetch(pf, m):
    lst, at = companions(pf)
    if not lst: return pf
    ents = sorted(((m.get(i, i), struct.pack('<Q', m.get(i, i)) + b[8:]) for i, b in lst))   # ascending, as retail
    return pf[:at] + struct.pack('<H', len(ents)) + b''.join(b for _, b in ents)

def replace_ids(body, m, keys):
    b = bytearray(body)
    for k in keys:
        ob = struct.pack('<Q', k); i = b.find(ob)
        if i < 0: continue
        nb = struct.pack('<Q', m[k])
        while i >= 0: b[i:i + 8] = nb; i = b.find(ob, i + 8)
    return bytes(b)

def carry(F, forge_entries, override, base, tag):
    """override: Datafile (changed in place). forge_entries: entries of the forge it came from. base: first new id.
    Returns [(new id, class, name, stored bytes)] for write_forge."""
    byid = {x.id: x for x in forge_entries}
    files, todo, parsed = [], [i for i, _ in companions(override.prefetch)[0]], {}
    while todo:
        i = todo.pop()
        if i in parsed: continue
        d = F.Datafile(byid[i].read()); parsed[i] = d; files.append(i)
        todo += [c for c, _ in companions(d.prefetch)[0]]
    nxt = iter(range(base, base + 0x100000)); m = {}
    for i in sorted(files): m[i] = next(nxt)
    for i in sorted(files):
        for r in parsed[i].records[1:]:
            if r.id and r.id not in m: m[r.id] = next(nxt)
    taken = set(byid) | {r.id for r in override.records}
    assert not (set(m.values()) & taken), 'new id collides'
    keys = sorted(m)
    def fix(d):
        d.prefetch = rebuild_prefetch(d.prefetch, m)
        for r in d.records:
            if r.cls == TEXTURE_MAP:
                if r.id in m: r.id = m[r.id]; r.body = r.body[:1] + struct.pack('<Q', r.id) + r.body[9:]
            else:
                r.id = m.get(r.id, r.id); r.body = replace_ids(r.body, m, keys)
    fix(override)
    out = []
    for i in files:
        d = parsed[i]; assert d.records[0].id == i
        if d.records[0].cls == TEXTURE_MAP: assert struct.unpack_from('<Q', d.records[0].body, 1)[0] == i, 'TextureMap id at body+1'
        fix(d); assert d.records[0].id == m[i]
        e = byid[i]; out.append((m[i], e.cls, '%s_%s' % (e.name, tag), d.serialize()))
    return out, m
