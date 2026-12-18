"""Data-only SPAWN test: Edward's DominoComponent runs script 0x3FAC4D0201: In anchor -> SpawnOperator (template:
SHP_COM_Flag_Destroy_Script 0xa42bee312 @0x2006, Mode 0) whose EntityAliasSelector pin is fed by a script argument
the component fills with DominoEntityAliasSelector{EntityAlias 1}. The instance's SpawnSpecs[0] (template: SHP_COM_Flag
0x8230358ff DominoComponent) binds alias 1 to TemplateEntity = Jackdaw swing rope 01 0x8329d7bbb through our
ObjectPack record 0x3FAC4D02F0 {Objects: [ext ref 0x8329d7bbb]}. Spawn position: owner-local (0, FWD, 0).
Usage: py spawn_probe.py <game dir> <out root> [fwd_m]"""
import os, struct, sys, copy, glob, zlib
sys.path.insert(0, r"D:/Default Project/projects/assassins-creed/ac4blunderbuss/cpmod"); sys.path.insert(0, r"D:/AC4-ROPE/tools/dom")
import forgelib as F, ll
game, outroot = sys.argv[1], sys.argv[2]; fwd = float(sys.argv[3]) if len(sys.argv) > 3 else 1.0
DOM = r"D:/AC4-ROPE/out/dom/"; rb = lambda pat: open(glob.glob(DOM + pat)[0], 'rb').read()
BASE = 0x1917a360; S = 0x3FAC4D0200; SCRIPT = S + 1; PACK = S + 0xF0; ROPE = 0x8329d7bbb
ids = iter(range(S + 2, S + 0xE0)); nid = lambda: next(ids)
def remap(o):
    def f(x):
        if x.get('_id'): x['_id'] = nid()
    ll.walk(o, f); return o
stele_def, rem = ll.dec_record(rb('0xacecc3736_*.bin')); assert rem == 0
fl = rb('0xa42bee312_*.bin')
op = ll.obj(ll.D(fl, 0x2006), struct.unpack_from('<I', fl, 0x2002)[0], struct.unpack_from('<Q', fl, 0x1ffa)[0]); op['_pre'] = 0; op['_tag'] = 4
w = bytearray(); ll.eval_(w, 0x14, op); assert bytes(w) == fl[0x1ff8:0x2006 + len(w) - 14], 'spawn op round trip'
ent = rb('0x8230358ff_flag_entity.bin'); r = ll.D(ent, 0x52); fcomp = ll.val(r, 0x14)
w = bytearray(); ll.eval_(w, 0x14, fcomp); assert bytes(w) == ent[0x52:r.p], 'flag component round trip'
# script argument (alias selector) from the flag script: Arguments[2]
fdef_args_at = 0x89                                   # DominoScriptDefinition.Arguments in the flag script (trace)
rr = ll.D(fl, fdef_args_at); fargs = ll.val(rr, 0x1d, 0x14); falias = fargs[2]
assert falias['InternalDataType']['BaseType'] == 19
d = copy.deepcopy(stele_def); d['_id'] = SCRIPT
pin, pout = d['Ports']; arg = copy.deepcopy(falias)
for x in (pin, pout, arg): x['_id'] = nid(); x['ScriptObjectParent'] = ('ptr', 1, SCRIPT)
arg['InternalDataType']['_id'] = nid(); arg['IndexInScript'] = 0
op = remap(op); OP = op['_id']; op['Text'] = 'AC4Rope spawn probe'; op['ScriptObjectParent'] = ('ptr', 1, SCRIPT)
op['Ports'] = [('ptr', 2, op['In']['_id']), ('ptr', 2, op['Out']['_id'])]
for p in (op['In'], op['Out']): p['ScriptObjectParent'] = ('ptr', 5, OP); p['Connections'] = []
for a in op['Arguments']: a['ScriptObjectParent'] = ('ptr', 5, OP); a['Connections'] = []
sel = op['Arguments'][0]; assert sel['PropertyID'] == 4158973229
sel['Connections'] = [('ptr', 2, arg['_id'])]; arg['Connections'] = [('ptr', 2, sel['_id'])]
pin['Connections'] = [('ptr', 2, op['In']['_id'])]; pout['Connections'] = []
op['Mode'] = 0
JUMP = 0.02
elev = rb('0x7c9277370_*.bin'); sop = ll.obj(ll.D(elev, 0x4538), struct.unpack_from('<I', elev, 0x4534)[0], struct.unpack_from('<Q', elev, 0x452c)[0])
sop['_pre'] = 0; sop['_tag'] = 4; sop = remap(sop); SOP = sop['_id']; sop['Text'] = 'AC4Rope spawn done marker'; sop['ScriptObjectParent'] = ('ptr', 1, SCRIPT)
sop['Ports'] = [('ptr', 2, sop['In']['_id']), ('ptr', 2, sop['Out']['_id'])]
for p in (sop['In'], sop['Out']): p['ScriptObjectParent'] = ('ptr', 5, SOP); p['Connections'] = []
for a in sop['Arguments']: a['ScriptObjectParent'] = ('ptr', 5, SOP); a['Connections'] = []
earg = copy.deepcopy(stele_def['Arguments'][0]); earg['_id'] = nid(); earg['ScriptObjectParent'] = ('ptr', 1, SCRIPT); earg['InternalDataType']['_id'] = nid(); earg['IndexInScript'] = 1
ea = sop['Arguments'][0]; assert ea['PropertyID'] == 0x0984415e
ea['Connections'] = [('ptr', 2, earg['_id'])]; earg['Connections'] = [('ptr', 2, ea['_id'])]
tp = sop['ConstantData']['TargetPosition']; tp['Access'] = 3; tp['TypeData'].update(BaseType=0x0D, SecondType=63, AssociatedClass=0)
tp['_dyn'] = [[0xdcb67730, 0, 0, 0x0D, bytes(5), (0.0, 0.0, JUMP, 0.0)]]
sop['PositionOperation'] = 2; sop['OrientationOperation'] = 5
op['Out']['Connections'] = [('ptr', 2, sop['In']['_id'])]; sop['Out']['Connections'] = [('ptr', 2, sop['In']['_id'])]   # marker loops: Edward climbs 1.2 m/s once the spawn op is done
d['Arguments'] = [arg, earg]; d['Operators'] = [('ptr', 5, OP), ('ptr', 5, SOP)]; d['Variables'] = []; d['VariableDefinitions'] = []; d['EngineScriptObjectHolder'] = [op, sop]
script = ll.enc_record(d); back, rem = ll.dec_record(script); assert rem == 0 and ll.enc_record(back) == script
# component: flag component shape, our script, alias param only, spawn spec -> rope
comp = remap(copy.deepcopy(fcomp)); comp['Active'] = 1
inst = comp['ScriptInstance']; inst['AlwaysUpdate'] = 1; inst['Enabled'] = 1
inst['ScriptDefinition'] = ('ref', 1, 0, SCRIPT)
par = inst['ScriptParameters'][2]; par['AssociatedArgument'] = ('handle', 0, arg['_id']); par['Generator'] = 0
stele = rb('0x85045fcf4_*.bin'); rr = ll.D(stele, 0x56f); scomp = ll.val(rr, 0x14)
spar = remap(copy.deepcopy(scomp['ScriptInstance']['ScriptParameters'][0])); spar['AssociatedArgument'] = ('handle', 0, earg['_id']); assert spar['Generator'] == 1
inst['ScriptParameters'] = [par, spar]
spec = inst['SpawnSpecs'][0]; ep = spec['EntityParams'][0] if isinstance(spec['EntityParams'], list) else spec['EntityParams']
pp = spec['PositionParams']; pp['LocalSpawnPosition'] = (0.0, fwd, 0.0, 0.0); pp['LocalSpawnOrientation'] = (0.0, 1.0, 0.0, 0.0)   # retail value; (0,0,0,1) gave a NaN matrix (live 2026-12-16)
ep['EntityPack'] = ('ref', 1, 0, PACK); ep['EntityPackHandle'] = ('handle', 0, PACK); ep['TemplateEntity'] = ('handle', 0, ROPE)
w = bytearray(); ll.eval_(w, 0x14, comp); cb = bytes(w)
OPK = zlib.crc32(b'ObjectPack')
# --- copy the Jackdaw rope 01 and every Jackdaw record it reaches, all object ids remapped (no clash with a loaded Jackdaw)
sys.argv = [sys.argv[0]]; import refl
jd = F.Datafile(next(x for x in F.forge_entries(os.path.join(game, 'DataPC_extra_chr.forge')) if x.name == 'SHP_BRG_Jackdaw').read())
jids = {r.id: r for r in jd.records}
def reach(b, me): return {v for v in (struct.unpack_from('<Q', b, i)[0] for i in range(len(b) - 7)) if v in jids and v != me}
todo, keep = [ROPE], []
while todo:
    x = todo.pop()
    if x in keep: continue
    keep.append(x); todo += sorted(reach(jids[x].body, x))
old = set(keep)
for x in keep:                                         # embedded object ids: u64 followed by a reflected class hash
    b = jids[x].body
    for i in range(0, len(b) - 11):
        v = struct.unpack_from('<Q', b, i)[0]; c = struct.unpack_from('<I', b, i + 8)[0]
        if c in refl.CI and 0x600000000 <= v < 0x1000000000 and v & 0xFFFFF: old.add(v)   # ids here are 0x6..0xF_xxxxxxxx; (hash,1) pairs are not
NEWB = 0x3FAC4D1000; idmap = {v: NEWB + k for k, v in enumerate(sorted(old))}
def rebody(b):
    b = bytearray(b)
    for o, n in idmap.items():
        ob, nb = struct.pack('<Q', o), struct.pack('<Q', n); i = b.find(ob)
        while i >= 0: b[i:i + 8] = nb; i = b.find(ob, i + 8)
    return bytes(b)
copies = [F.Record(idmap[x], jids[x].cls, jids[x].name.replace('SHP_BRG_Jackdaw_', 'AC4Rope_'), jids[x].name_len_raw, jids[x].prefix, rebody(jids[x].body), []) for x in keep]
for c in copies: c.name_len_raw = (c.name_len_raw & 0xFF000000) | len(c.name)
NROPE = idmap[ROPE]; ep['TemplateEntity'] = ('handle', 0, NROPE)
w = bytearray(); ll.eval_(w, 0x14, comp); cb = bytes(w)
print('copied', [(hex(c.id), c.name) for c in copies], 'ids remapped', len(idmap))
pack = ll.enc_record({'_class': OPK, '_id': PACK, '_lead': 1, 'Objects': [('ref', 1, 0, NROPE)], 'Dependencies': []})
xc = F.forge_entries(os.path.join(game, 'DataPC_extra_chr.forge')); e = next(x for x in xc if x.name == 'CHR_P_EdwardKenway_Default')
df = F.Datafile(e.read()); rec = df.find(BASE); b = bytearray(rec.body); CNT = 0xb3
n = struct.unpack_from('<I', b, CNT)[0]; struct.pack_into('<I', b, CNT, n + 1); b[CNT + 4:CNT + 4] = cb; rec.body = bytes(b)
tpl = df.records[-1]; hi = tpl.name_len_raw & 0xFF000000
df.records.append(F.Record(SCRIPT, 0xe802b9da, 'AC4Rope_SpawnProbe', hi | 18, b'\x00', script, []))
df.records += copies
df.records.append(F.Record(PACK, OPK, 'AC4Rope_RopePack', hi | 16, b'\x00', pack, []))
stored = df.serialize(); assert [x.body for x in F.Datafile(stored).records] == [x.body for x in df.records]
out = os.path.join(outroot, 'Mods', 'RopeSpawnProbe', 'DataPC_RopeSpawnProbe.forge')
print(out, F.write_forge(out, game, [(e.id, e.cls, e.name, stored)]), 'script', len(script), 'comp', len(cb), 'pack', pack.hex())
