"""py -3.14 verify_notailfail.py <retail game dir> <list file> <forge>: compares the pack with retail, byte by byte.
Reads the field offsets on its own (class layout from the end of the id tag is not reused: it diffs and lists every changed run)."""
import collections, os, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import make_notailfail as M
F = M.F; game, lst, forge = sys.argv[1:4]
mod = {e.id: e for e in F.forge_entries(forge)}; mod.pop(16); seen = collections.Counter(); bad = 0
for rid, name, r in M.retail(game, lst):
    d = F.Datafile(mod.pop(rid).read()); m = d.records[0]
    ok = len(d.records) == 1 and (m.id, m.name, m.cls, m.prefix, len(m.body)) == (rid, name, M.CLS, r.prefix, len(r.body)) and d.prefetch == bytes(4) and m.extra == []
    diff = [i for i in range(len(r.body)) if r.body[i] != m.body[i]]
    t, e = M.tail_at(r.body), M.eaves_at(r.body); o = (t or e)[0]
    allowed = {o + 9, *range(o + 18, o + 22)} if t else {*range(o, o + 4), *range(o + 12, o + 16), *range(o + 20, o + 24), *range(o + 28, o + 32)}
    ok &= set(diff) <= allowed
    vals = ('tail', m.body[o + 9], *struct.unpack_from('<3f', m.body, o + 10)) if t else ('eavesdrop', *struct.unpack_from('<5fI2f', m.body, o))
    seen[vals] += 1; bad += not ok
    if not ok: print('BAD', name, diff[:20])
print('left over in the pack:', len(mod)); [print(c, v) for v, c in seen.items()]
print('PASS' if not bad and not mod and sum(seen.values()) == 51 else 'FAIL')
