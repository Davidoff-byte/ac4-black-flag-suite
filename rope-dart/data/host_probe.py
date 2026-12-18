"""Data-only host test: give Edward's base entity (CHR_P_BaseEntity_Male 0x1917a360, in outfit datafile
CHR_P_EdwardKenway_Default) a DominoComponent running a new empty script (ports In/Out only).
Usage: py host_probe.py <game dir> <out root>  -> <out root>/Mods/RopeHostTest/DataPC_RopeHostTest.forge"""
import os, struct, sys
sys.path.insert(0, r"D:/Default Project/projects/assassins-creed/ac4blunderbuss/cpmod")
import forgelib as F
game, outroot = sys.argv[1], sys.argv[2]
BASE = 0x1917a360
SCRIPT = 0x0000003FAC4D0001          # new ids: upper half < 64 (Map Studio rule)
COMP, INST, PIN, POUT = SCRIPT + 1, SCRIPT + 2, SCRIPT + 3, SCRIPT + 4
q = lambda v: struct.pack('<Q', v); u = lambda v: struct.pack('<I', v)
CLS_DEF, CLS_PORT, CLS_DCOMP, CLS_AIS = 0xe802b9da, 0x49ba9edd, 0xbe711f06, 0x5efdb48c
def port(pid, name, direction):
    nb = name.encode() + b'\0'
    return (b'\x00\x01' + q(pid) + u(CLS_PORT) + u(0) + b'\x01' + q(SCRIPT) + b'\x01\x00' + u(direction)
            + u(len(name)) + nb + u(0) + u(0))
script = (b'\x01' + q(SCRIPT) + u(CLS_DEF) + u(0) + b'\x03' + u(2) + port(PIN, 'In', 1) + port(POUT, 'Out', 2)
          + u(0) * 5 + b'\x03')
comp = (b'\x04\x00' + q(COMP) + u(CLS_DCOMP) + b'\x01' + b'\x00' + q(INST) + u(CLS_AIS) + b'\x01\x01'
        + b'\x01\x00' + q(SCRIPT) + u(0) + b'\x00\x00' + u(4) + u(0) + u(0) + b'\x03')
xc = F.forge_entries(os.path.join(game, 'DataPC_extra_chr.forge'))
e = next(x for x in xc if x.name == 'CHR_P_EdwardKenway_Default')
d = F.Datafile(e.read())
r = d.find(BASE); b = bytearray(r.body)
CNT = 0xb3                                           # Entity.Components count (decoded, dec.py trace)
n = struct.unpack_from('<I', b, CNT)[0]; assert b[CNT + 4:CNT + 6] == b'\x04\x00', b[CNT:CNT + 8].hex()
struct.pack_into('<I', b, CNT, n + 1); b[CNT + 4:CNT + 4] = comp; r.body = bytes(b)
tpl = d.records[-1]
print('records', len(d.records), 'last', hex(tpl.id), hex(tpl.cls), tpl.name, 'prefix', tpl.prefix.hex(), 'components', n, '->', n + 1)
print('base prefix', r.prefix[:40].hex(), len(r.prefix))
d.records.append(F.Record(SCRIPT, CLS_DEF, 'AC4Rope_HostTest', (tpl.name_len_raw & 0xFF000000) | 16, b'\x00', script, []))
stored = d.serialize(); back = F.Datafile(stored)
assert [x.body for x in back.records] == [x.body for x in d.records]
out = os.path.join(outroot, 'Mods', 'RopeHostTest', 'DataPC_RopeHostTest.forge')
print(out, F.write_forge(out, game, [(e.id, e.cls, e.name, stored)]), 'entry', hex(e.id))
