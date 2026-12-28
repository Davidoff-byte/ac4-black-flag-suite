"""LIVE PROBE for Pad::PadButton values (static mapping not found: enum has no name strings).
Script 0x3FAC4D0301 on Edward: In anchor -> PadInputOperator i (Button = i, mode 0 'Pressed', template NGL_C_STJ_MasterDomino)
for i in 0..N-1; pad i Out -> SetEntityPosition(Edward, LocalOffset (STEP*(i+1), 0, 0)) -> back to pad i In.
Pressing a pilot button shifts Edward sideways by STEP*(i+1) -> i. Usage: py pad_probe.py <game> <out root> [N]"""
import os, struct, sys, copy, glob
sys.path.insert(0, r"D:/Default Project/projects/assassins-creed/ac4blunderbuss/cpmod"); sys.path.insert(0, r"D:/AC4-ROPE/tools/dom")
import forgelib as F, ll
game, outroot = sys.argv[1], sys.argv[2]; N = int(sys.argv[3]) if len(sys.argv) > 3 else 24; STEP = 0.25
DOM = r"D:/AC4-ROPE/out/dom/"; rb = lambda pat: open(glob.glob(DOM + pat)[0], 'rb').read()
BASE = 0x1917a360; S = 0x3FAC4D3000; SCRIPT = S + 1
ids = iter(range(S + 2, S + 0xFFF)); nid = lambda: next(ids)
def remap(o):
    def f(x):
        if x.get('_id'): x['_id'] = nid()
    ll.walk(o, f); return o
stele_def, _ = ll.dec_record(rb('0xacecc3736_*.bin'))
master, _ = ll.dec_record(rb('0x7653f717d_*.bin'))
PAD = next(o for o in master['EngineScriptObjectHolder'] if isinstance(o, dict) and o['_class'] == 0x8B0E8F9A or (isinstance(o, dict) and ll.refl.nm(o['_class']) == 'PadInputOperator'))
elev = rb('0x7c9277370_*.bin'); SETP = ll.obj(ll.D(elev, 0x4538), struct.unpack_from('<I', elev, 0x4534)[0], struct.unpack_from('<Q', elev, 0x452c)[0]); SETP['_pre'] = 0; SETP['_tag'] = 4
d = copy.deepcopy(stele_def); d['_id'] = SCRIPT
pin, pout = d['Ports']; arg = d['Arguments'][0]
for x in (pin, pout, arg): x['_id'] = nid(); x['ScriptObjectParent'] = ('ptr', 1, SCRIPT)
arg['InternalDataType']['_id'] = nid(); arg['Connections'] = []; pin['Connections'] = []; pout['Connections'] = []
holder = []; opl = []
def own(op):
    oid = op['_id']; op['ScriptObjectParent'] = ('ptr', 1, SCRIPT)
    def f(x):
        if x is not op and x.get('_class') in (0x49ba9edd,) or (x is not op and 'Direction' in x and 'PropertyID' in x): x['ScriptObjectParent'] = ('ptr', 5, oid); x['Connections'] = []
    ll.walk(op, f)
def ports(op):
    out = []
    def f(x):
        if x.get('_class') == 0x49ba9edd: out.append(x)
    ll.walk(op, f); return out
for i in range(N):
    p = remap(copy.deepcopy(PAD)); own(p); p['Text'] = 'pad probe %d' % i; p['Conditions'][0]['Button'] = i
    p['Ports'] = [('ptr', 2, x['_id']) for x in ports(p)]
    s = remap(copy.deepcopy(SETP)); own(s); s['Text'] = 'pad mark %d' % i; s['Ports'] = [('ptr', 2, s['In']['_id']), ('ptr', 2, s['Out']['_id'])]
    ea = s['Arguments'][0]; assert ea['PropertyID'] == 0x0984415e
    ea['Connections'] = [('ptr', 2, arg['_id'])]; arg['Connections'].append(('ptr', 2, ea['_id']))
    tp = s['ConstantData']['TargetPosition']; tp['Access'] = 3; tp['TypeData'].update(BaseType=0x0D, SecondType=63, AssociatedClass=0)
    tp['_dyn'] = [[0xdcb67730, 0, 0, 0x0D, bytes(5), (STEP * (i + 1), 0.0, 0.0, 0.0)]]
    s['PositionOperation'] = 2; s['OrientationOperation'] = 5
    pin['Connections'].append(('ptr', 2, p['In']['_id'])); p['In']['Connections'] = [('ptr', 2, pin['_id'])]
    po = p['Out']['Container'][0]; po['Connections'] = [('ptr', 2, s['In']['_id'])]; s['In']['Connections'] = [('ptr', 2, po['_id'])]
    s['Out']['Connections'] = []   # fire once (looping fired every frame while held)
    holder += [p, s]
d['Operators'] = [('ptr', 5, o['_id']) for o in holder]; d['Variables'] = []; d['VariableDefinitions'] = []; d['EngineScriptObjectHolder'] = holder
script = ll.enc_record(d); back, rem = ll.dec_record(script); assert rem == 0 and ll.enc_record(back) == script
stele = rb('0x85045fcf4_*.bin'); r = ll.D(stele, 0x56f); comp = ll.val(r, 0x14)
comp = remap(copy.deepcopy(comp)); inst = comp['ScriptInstance']
inst['ScriptDefinition'] = ('ref', 1, inst['ScriptDefinition'][2], SCRIPT); inst['AlwaysUpdate'] = 1; inst['Enabled'] = 1
inst['ScriptParameters'][0]['AssociatedArgument'] = ('handle', 0, arg['_id'])
w = bytearray(); ll.eval_(w, 0x14, comp); cb = bytes(w)
xc = F.forge_entries(os.path.join(game, 'DataPC_extra_chr.forge')); e = next(x for x in xc if x.name == 'CHR_P_EdwardKenway_Default')
df = F.Datafile(e.read()); rec = df.find(BASE); b = bytearray(rec.body); CNT = 0xb3
n = struct.unpack_from('<I', b, CNT)[0]; struct.pack_into('<I', b, CNT, n + 1); b[CNT + 4:CNT + 4] = cb; rec.body = bytes(b)
tpl = df.records[-1]
df.records.append(F.Record(SCRIPT, 0xe802b9da, 'AC4Rope_PadProbe', (tpl.name_len_raw & 0xFF000000) | 16, b'\x00', script, []))
stored = df.serialize(); assert [x.body for x in F.Datafile(stored).records] == [x.body for x in df.records]
out = os.path.join(outroot, 'Mods', 'RopePadProbe', 'DataPC_RopePadProbe.forge')
print(out, F.write_forge(out, game, [(e.id, e.cls, e.name, stored)]), 'script', len(script), 'ids to', hex(nid()))
