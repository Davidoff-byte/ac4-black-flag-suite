"""Data-only EXECUTION test: Edward's base entity gets a DominoComponent running script 0x3FAC4D0101:
Start(In anchor) -> SetEntityPositionOperator(LocalOffset (0,0.02,0), orientation kept) whose Out re-triggers its own In.
The operator's Entity pin is fed by script argument 'Entity' that the component parameter fills with Generator=1
(retail Stele pattern, meaning UNVERIFIED). Templates: SetEntityPositionOperator from SHP_SHR_Elevator_Group
0x7c9277370 @0x4538, DominoComponent + parameter from MYS_Cozumel_Stele_01 @0x56f, script argument from
Domino_Stele_AccomplishmentProximity. All bytes via ll.enc (round-trip verified codec).
Usage: py move_probe.py <game dir> <out root> [step_m]"""
import os, struct, sys, copy, glob
sys.path.insert(0, r"D:/Default Project/projects/assassins-creed/ac4blunderbuss/cpmod"); sys.path.insert(0, r"D:/AC4-ROPE/tools/dom")
import forgelib as F, ll
game, outroot = sys.argv[1], sys.argv[2]; step = float(sys.argv[3]) if len(sys.argv) > 3 else 0.02
DOM = r"D:/AC4-ROPE/out/dom/"
rb = lambda pat: open(glob.glob(DOM + pat)[0], 'rb').read()
BASE = 0x1917a360; S = 0x3FAC4D0100
ids = iter(range(S + 2, S + 0x100)); nid = lambda: next(ids)   # S+1 is the script itself
SCRIPT = S + 1
def remap(o):
    def f(x):
        if x.get('_id'): x['_id'] = nid()
    ll.walk(o, f); return o
# --- templates
stele_def, rem = ll.dec_record(rb('0xacecc3736_*.bin')); assert rem == 0
elev = rb('0x7c9277370_*.bin'); op = ll.obj(ll.D(elev, 0x4538), struct.unpack_from('<I', elev, 0x4534)[0], struct.unpack_from('<Q', elev, 0x452c)[0])
op['_pre'] = 0; op['_tag'] = 4   # template byte at 0x452b: tag 04 flag 00
assert ll.enc_record(dict(op, _lead=0))[13:] == elev[0x4538:0x47f8], 'operator round trip'
stele = rb('0x85045fcf4_*.bin'); r = ll.D(stele, 0x56f); comp = ll.val(r, 0x14); assert r.p == 0x612, hex(r.p)
w = bytearray(); ll.eval_(w, 0x14, comp); assert bytes(w) == stele[0x56f:0x612], 'component round trip'
# --- script definition
d = copy.deepcopy(stele_def); d['_id'] = SCRIPT
pin, pout = d['Ports']; arg = d['Arguments'][0]
for x in (pin, pout, arg): x['_id'] = nid(); x['ScriptObjectParent'] = ('ptr', 1, SCRIPT)
arg['InternalDataType']['_id'] = nid()
op = remap(op); OP = op['_id']; op['Text'] = 'AC4Rope move probe'; op['ScriptObjectParent'] = ('ptr', 1, SCRIPT)
opin, opout = op['In'], op['Out']
op['Ports'] = [('ptr', 2, opin['_id']), ('ptr', 2, opout['_id'])]
for p in (opin, opout): p['ScriptObjectParent'] = ('ptr', 5, OP)
pin['Connections'] = [('ptr', 2, opin['_id'])]; pout['Connections'] = []
opin['Connections'] = []; opout['Connections'] = [('ptr', 2, opin['_id'])]          # self loop: Out re-triggers In
for a in op['Arguments']: a['ScriptObjectParent'] = ('ptr', 5, OP); a['Connections'] = []
ent_arg = op['Arguments'][0]; assert ent_arg['PropertyID'] == 0x0984415e
ent_arg['Connections'] = [('ptr', 2, arg['_id'])]; arg['Connections'] = [('ptr', 2, ent_arg['_id'])]
cd = op['ConstantData']; tp = cd['TargetPosition']
tp['Access'] = 3; tp['TypeData'].update(BaseType=0x0D, SecondType=63, AssociatedClass=0)
tp['_dyn'] = [[0xdcb67730, 0, 0, 0x0D, bytes(5), (0.0, step, 0.0, 0.0)]]
op['PositionOperation'] = 2; op['OrientationOperation'] = 5                          # CP Domino: 2 LocalOffset, 5 None
d['Operators'] = [('ptr', 5, OP)]; d['Variables'] = []; d['VariableDefinitions'] = []; d['EngineScriptObjectHolder'] = [op]
script = ll.enc_record(d); back, rem = ll.dec_record(script); assert rem == 0 and ll.enc_record(back) == script
# --- component (Stele template)
comp = copy.deepcopy(comp); comp['_id'] = nid(); inst = comp['ScriptInstance']; inst['_id'] = nid()
inst['ScriptDefinition'] = ('ref', 1, inst['ScriptDefinition'][2], SCRIPT); inst['AlwaysUpdate'] = 1; inst['Enabled'] = 1
par = inst['ScriptParameters'][0]; remap(par); par['AssociatedArgument'] = ('handle', 0, arg['_id']); print('Generator', par['Generator'])
w = bytearray(); ll.eval_(w, 0x14, comp); cb = bytes(w)
# --- datafile
xc = F.forge_entries(os.path.join(game, 'DataPC_extra_chr.forge')); e = next(x for x in xc if x.name == 'CHR_P_EdwardKenway_Default')
df = F.Datafile(e.read()); rec = df.find(BASE); b = bytearray(rec.body); CNT = 0xb3
n = struct.unpack_from('<I', b, CNT)[0]; struct.pack_into('<I', b, CNT, n + 1); b[CNT + 4:CNT + 4] = cb; rec.body = bytes(b)
tpl = df.records[-1]
df.records.append(F.Record(SCRIPT, 0xe802b9da, 'AC4Rope_MoveProbe', (tpl.name_len_raw & 0xFF000000) | 17, b'\x00', script, []))
stored = df.serialize(); assert [x.body for x in F.Datafile(stored).records] == [x.body for x in df.records]
out = os.path.join(outroot, 'Mods', 'RopeMoveProbe', 'DataPC_RopeMoveProbe.forge')
print(out, F.write_forge(out, game, [(e.id, e.cls, e.name, stored)]), 'script', len(script), 'comp', len(cb), 'ids up to', hex(nid()))
