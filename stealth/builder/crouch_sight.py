"""How far guards see Edward crouching in the open, as data: PerceptionSettings.StalkingZoneHighProfileRangeModifier (retail 1.0).

py -3.14 crouch_sight.py <value 0.1..1> <mod forge with its own Game Bootstrap Settings>...
Code: 0xFFD6C0 multiplies a guard's sight range by it when the target is in a stalking zone but not hidden (state bit 10).
Community Patches' crouch key (C) counts as a stalking zone and never sets that bit. It also covers Edward in a bush while he
is not hidden there. A mod's bootstrap file can't be overridden record by record, so the packs that ship one are changed."""
import os, struct, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'ac4blunderbuss', 'cpmod'))
import forgelib as F
BOOT, REC, CLS = 0x800, 0x1A00B1562, 0x0CF87690
TAIL = (0.13, None, 0.33, 0.13, 1.5)   # the five modifiers that end the record, before MaxUpdatePerFrame (20)

def field(body):
    v = struct.unpack('<5fI', body[-24:])
    assert v[5] == 20 and all(t is None or abs(a - t) < 1e-6 for a, t in zip(v, TAIL)), v
    return len(body) - 20, v[1]

def patch(path, value):
    e = F.find_entry(path, BOOT); old = e.read(); d = F.Datafile(old); r = d.find(REC); assert r.cls == CLS
    at, was = field(r.body); b = bytearray(r.body); struct.pack_into('<f', b, at, value); r.body = bytes(b); new = d.serialize()
    with open(path, 'r+b') as f:
        if len(new) == len(old): f.seek(e.offset); f.write(new); how = 'in place, %d bytes differ' % sum(x != y for x, y in zip(old, new))
        else:   # put it at the end and point the index and info rows there
            h = f.read(0x41A + 44); so = struct.unpack_from('<q', h, 0x41A + 0x24)[0]; f.seek(so); s = f.read(48)
            n, io, nxt, info = struct.unpack_from('<I', s)[0], *(struct.unpack_from('<q', s, x)[0] for x in (8, 16, 32)); assert nxt < 0
            f.seek(io); rows = [struct.unpack_from('<qQi', x) for x in (f.read(20) for _ in range(n))]; i = [x[1] for x in rows].index(BOOT)
            assert rows[i] == (e.offset, BOOT, e.size); f.seek(0, 2); end = f.tell(); assert end % 0x8000 == 0
            f.write(new + bytes(-len(new) % 0x8000)); f.seek(io + 20 * i); f.write(struct.pack('<qQi', end, BOOT, len(new)))
            f.seek(info + 192 * i); assert struct.unpack('<i', f.read(4))[0] == e.size; f.seek(info + 192 * i); f.write(struct.pack('<i', len(new)))
            how = 'moved to the end'
    print(path, was, '->', value, how)

if __name__ == '__main__':
    v = float(sys.argv[1]); assert 0.1 <= v <= 1
    for p in sys.argv[2:]:
        assert os.stat(p).st_nlink == 1 and 'AC4-MAIN' not in p.upper(), 'shared or main file'
        patch(p, v)
