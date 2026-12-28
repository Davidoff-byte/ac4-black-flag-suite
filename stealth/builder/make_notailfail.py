"""NoTailFail: tailing and eavesdropping steps no longer fail you for falling behind or losing sight (data only).

py -3.14 make_notailfail.py <retail game dir> <list file> <out Mods dir>      build
list file: lines "forge|entry id|entry name|entry class|record id|record name|record class|..." (tailscan output, kept as steps.txt)

Every step is one object of its own inside a mission's data block. Community Patches' ModPackages takes a file of the same id
from a mod forge in place of the copy inside a block (as Combat Presets does), so only the 51 objects are shipped.
Layouts and the code that reads them: bf-coop/ops/evidence/tailing-crouch-remake-2026-12-28.md"""
import os, struct, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'ac4blunderbuss', 'cpmod'))
import forgelib as F
CLS = 0x0984415E; TAIL = struct.pack('<I', 0xF2E2984A); EAVES = struct.pack('<I', 0xC27852B3)
FAR = 275.0   # metres; the largest failure distance the game ships itself (Charleston)
fl = lambda b, o, n: struct.unpack_from('<%df' % n, b, o)

def tail_at(b):
    s = b.find(TAIL); hits = []
    for o in range(s + 4, len(b) - 40) if s >= 0 else ():
        nav, acr, lost, en = struct.unpack_from('<IBIB', b, o); f = fl(b, o + 10, 5)
        if nav > 20 or acr > 1 or lost > 50 or en > 1 or b[o + 30] > 1 or b[o - 9] not in (0, 2) and b[o - 1] != 3: continue
        if all(0 <= x <= 1000 and (x == 0 or x > .05) for x in f) and f[2] > 1 and 1 < f[3] <= 360 and 1 < f[4] <= 360: hits.append(o)
    return hits

EAV = (10., 0., 5., 65., 75., 2, 30., 60.)   # the same in all 15 retail steps
def eaves_at(b):
    s = b.find(EAVES); pat = struct.pack('<5fI2f', *EAV)
    return [o for o in range(s + 4, len(b) - 32) if b[o:o + 32] == pat] if s >= 0 else []

def edit(b):
    """-> (new body, kind, {offset: size} of the edited fields)"""
    t, e = tail_at(b), eaves_at(b)
    assert len(t) + len(e) == 1, ('expected one step', t, e); b = bytearray(b)
    if t:
        o = t[0]; en, (time, pre, dist) = b[o + 9], fl(b, o + 10, 3)
        assert en in (0, 1) and time in (20., 30.) and pre == 1.5 and dist in (50., 70., 80., 275.), (en, time, pre, dist)
        b[o + 9] = 0; struct.pack_into('<f', b, o + 18, FAR)                       # EnableFOVFailure, FailureDistance
        return bytes(b), 'tail', {o + 9: 1, o + 18: 4}
    o = e[0]
    struct.pack_into('<f', b, o, 100000.)       # TimeOutsideZoneTriggeringDesync (the 5 s warning stays)
    struct.pack_into('<f', b, o + 12, -1.)      # EavesdropSuccessThreshold: fails at missed% >= 100 - this
    struct.pack_into('<I', b, o + 20, 1000000)  # InterruptionsAllowed
    struct.pack_into('<f', b, o + 28, FAR)      # NPCLostDistance
    return bytes(b), 'eavesdrop', {o: 4, o + 12: 4, o + 20: 4, o + 28: 4}

def steps(path):
    out = {}
    for l in open(path):
        p = l.rstrip('\n').split('|')
        if len(p) > 6 and p[6] == '0984415e': out.setdefault((p[0], int(p[1], 16)), []).append((int(p[4], 16), p[5]))
    return out

def retail(game, path):
    """(record id, name, record) of every step, read from the retail forges"""
    forges = {}
    for (forge, entry), recs in sorted(steps(path).items()):
        if forge not in forges: forges[forge] = {e.id: e for e in F.forge_entries(os.path.join(game, forge + '.forge'))}
        d = F.Datafile(forges[forge][entry].read())
        for rid, name in recs:
            r = d.find(rid); assert r.name == name and r.cls == CLS, name
            yield rid, name, r

if __name__ == '__main__':
    game, lst, out = sys.argv[1:4]; entries = []; n = {'tail': 0, 'eavesdrop': 0}
    for rid, name, r in retail(game, lst):
        body, kind, _ = edit(r.body); n[kind] += 1
        d = F.Datafile.__new__(F.Datafile); d.prefetch = bytes(4)
        d.records = [F.Record(rid, CLS, name, r.name_len_raw, r.prefix, body, [])]
        entries.append((rid, CLS, name, d.serialize()))
    assert n == {'tail': 36, 'eavesdrop': 15} and len({e[0] for e in entries}) == 51, n
    p = os.path.join(out, 'NoTailFail', 'DataPC_NoTailFail.forge')
    print(p, F.write_forge(p, game, sorted(entries)), n)
