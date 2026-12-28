"""py -3.14 verify_crouch.py <original forge> <changed forge> <value>: same entries, same bytes, except that one number."""
import struct, sys, zlib
import crouch_sight as C
F = C.F; a, b = ({e.id: e for e in F.forge_entries(p)} for p in sys.argv[1:3]); ok = list(a) == list(b); bad = 0
for i in a:
    if i == C.BOOT: continue
    bad += (a[i].name, a[i].cls, a[i].size) != (b[i].name, b[i].cls, b[i].size) or a[i].read() != b[i].read()
raw = b[C.BOOT].read(); x, y = F.Datafile(a[C.BOOT].read()), F.Datafile(raw)
key = lambda r: (r.id, r.cls, r.name, r.name_len_raw, r.prefix, r.extra)
ok &= bad == 0 and x.prefetch == y.prefetch and [key(r) for r in x.records] == [key(r) for r in y.records]
diff = [(p, q) for p, q in zip(x.records, y.records) if p.body != q.body]
ok &= len(diff) == 1 and diff[0][0].id == C.REC and C.field(diff[0][1].body)[1] == struct.unpack('<f', struct.pack('<f', float(sys.argv[3])))[0]
p, q = diff[0]; ok &= len(p.body) == len(q.body) and p.body[:-20] == q.body[:-20] and p.body[-16:] == q.body[-16:]
print(sys.argv[2], len(a), 'entries,', len(x.records), 'records, changed:', [hex(r.id) for r, _ in diff], 'PASS' if ok else 'FAIL')
