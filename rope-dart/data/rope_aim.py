"""AIMED ROPE, data only (no hooks). Builds Mods/RopeAim: an override of Edward's outfit datafile that adds one
DominoComponent running script AC4Rope_Aim, plus 3 x 23 swing rope templates and one ObjectPack.

Flow (every block is a retail operator, copied from a decoded retail script and re-encoded by ll.py):
  In anchor -> PadInput (Button BUTTON, 'Pressed')
  Pressed -> Spawn mode 1 (removes the last rope; entity from variable LAST)
          -> GetEntityPositionOrientation(Edward): P, Sight F
          -> S = Add_Vec4(P, (0,0,H))
          -> for elevation e in ELEV (tried in order):
               D = Add_Vec4(Scale_Vec4_Float(F, cos e), (0,0,sin e)); Raycast(S, D, RAYLEN)
               NoHit -> next elevation (last: back to PadInput)
               Hit   -> L = Length_Vec4(Sub_Vec4(Hit, S)); L <= LMIN-0.5 -> next elevation
                        binary Compare tree on L -> Spawn mode 0, alias of template (e, nearest L) -> LAST
                        -> back to PadInput
  Template (e, L): copy of Jackdaw swing rope 01, spawned at Edward-local (0, FWD, 0) facing his forward; its top
  (RelativeRopeStartPosition) = (0, L cos e - FWD, H + L sin e) = the ray hit point (nearest 1 m length).
Templates: PadInput NGL_C_STJ_MasterDomino; GEPO, BasicMath, variables SUB_GetDistance; Raycast DOM_DesynchInQTE;
Compare (A > B float) Underwater_Ingredient_MorayEel; Spawn mode 0 SHP_COM_Flag_Destroy_Script, mode 1 ABE_E_SCL_Melanie;
component SHP_FRG_COM_Flag + Stele parameter (Generator=1 -> Edward).
BasicMath arg layouts [V exe table 0x2782580: Scale_Vec4_Float (Vec4 in, Float in, Vec4 out); Sub/Add_Vec4 (Vec4, Vec4, Vec4 out)];
FunctionID = crc32(name) [V: SUB_GetDistance uses crc32('Sub_Vec4'), crc32('Length_Vec4')].
Usage: py rope_aim.py <game dir> <out root>"""
import os, struct, sys, copy, glob, zlib, math
sys.path.insert(0, r"D:/Default Project/projects/assassins-creed/ac4blunderbuss/cpmod"); sys.path.insert(0, r"D:/AC4-ROPE/tools/dom")
import forgelib as F
_a = sys.argv; sys.argv = [_a[0]]; import ll, refl; sys.argv = _a
game, outroot = sys.argv[1], sys.argv[2]
AIMBTN, BUTTON = int(os.environ.get('AIMBTN', 10)), int(os.environ.get('BUTTON', 12))   # L2 = 10, R2 = 12 (probe 2026-12-16)
# Pad::PadButton probed live 2026-12-16: 7 = d-pad right (5 left, 4 down, 2 Y, 11 LB, 14 LS)
ELEV = [65.0, 50.0, 35.0]
LMIN, LMAX = 3, 25
H, FWD, RAYLEN = 1.5, 1.0, 26.0
DOM = r"D:/AC4-ROPE/out/dom/"; rb = lambda pat: open(glob.glob(DOM + pat)[0], 'rb').read()
dec = lambda pat: ll.dec_record(rb(pat))[0]
nm = refl.nm; PORT = 0x49ba9edd; ENTITY = 0x0984415e
BASE = 0x1917a360; S0 = 0x3FAC4E0000; SCRIPT = S0 + 1; PACK = S0 + 2
_ids = iter(range(S0 + 0x10, S0 + 0xF000)); nid = lambda: next(_ids)
# ---------------------------------------------------------------- templates
stele_def = dec('0xacecc3736_*.bin'); gd = dec('0x8eca72ccb_*.bin'); qte = dec('0xaa79f3454_*.bin')
dock = dec('0x6202b0b3d_*.bin'); eel = dec('0x752f20f3c_*.bin'); mel = dec('0x7f1576b4a_*.bin'); master = dec('0x7653f717d_*.bin')
def find(d, pred): return next(o for o in d['EngineScriptObjectHolder'] if isinstance(o, dict) and pred(o))
T_PAD = find(master, lambda o: nm(o['_class']) == 'PadInputOperator')
T_HOLD = find(dock, lambda o: nm(o['_class']) == 'PadInputOperator' and o['ButtonInputMode'] == 1)
T_GEPO = gd['EngineScriptObjectHolder'][0]; T_BM3 = gd['EngineScriptObjectHolder'][3]; T_BM2 = gd['EngineScriptObjectHolder'][4]
T_VAR = gd['EngineScriptObjectHolder'][5]; T_VDEF = gd['EngineScriptObjectHolder'][9]
T_RAY = find(qte, lambda o: nm(o['_class']) == 'RaycastOperator')
T_CMP = find(eel, lambda o: nm(o['_class']) == 'CompareOperator' and o['Conditions'][0]['SelectedFunctionID'] == 2626617247)
T_UNSPAWN = find(mel, lambda o: nm(o['_class']) == 'SpawnOperator' and o['Mode'] == 1)
T_EDEF = find(mel, lambda o: (o['_id'] & 0xffff) == 0x6b56)
fl = rb('0xa42bee312_*.bin')
T_SPAWN = ll.obj(ll.D(fl, 0x2006), struct.unpack_from('<I', fl, 0x2002)[0], struct.unpack_from('<Q', fl, 0x1ffa)[0]); T_SPAWN['_pre'] = 0; T_SPAWN['_tag'] = 4
assert T_BM3['FunctionID'] == zlib.crc32(b'Sub_Vec4') and T_BM2['FunctionID'] == zlib.crc32(b'Length_Vec4')
# ---------------------------------------------------------------- object helpers
def clone(t, text=''):
    """deep copy, every embedded id renewed, internal ptrs rewritten, all connections cleared"""
    o = copy.deepcopy(t); m = {}
    def f(x):
        if x.get('_id'): n = nid(); m[x['_id']] = n; x['_id'] = n
    ll.walk(o, f)
    def fix(x):
        for k, v in list(x.items()):
            if isinstance(v, tuple) and v and v[0] == 'ptr' and v[2] in m: x[k] = ('ptr', v[1], m[v[2]])
            elif isinstance(v, list): x[k] = [('ptr', e[1], m[e[2]]) if isinstance(e, tuple) and e and e[0] == 'ptr' and e[2] in m else e for e in v]
        if 'Connections' in x: x['Connections'] = []
    ll.walk(o, fix)
    if 'Text' in o: o['Text'] = text
    o['ScriptObjectParent'] = ('ptr', 1, SCRIPT); return o
holder, ops, variables, vdefs = [], [], [], []
def add(o, kind='op'):
    holder.append(o); {'op': ops, 'var': variables, 'def': vdefs}[kind].append(o); return o
def port(o, name):
    v = o[name]
    return v['Container'][0] if 'Container' in v else v
def pin(o, prop, idx=None):
    c = [a for a in o['Arguments'] if nm(a['PropertyID']) == prop and (idx is None or a['ArrayIndexInProperty'] == idx)]
    assert len(c) == 1, (nm(o['_class']), prop, idx, len(c)); return c[0]
TOP = set()   # ids of holder-level objects (referenced with tag 5)
def tag(x): return 5 if x['_id'] in TOP else 2
def link(a, b):
    """flow a (out port) -> b (in port), or data a (out pin / var) -> b (in pin / var)"""
    a['Connections'].append(('ptr', tag(b), b['_id'])); b['Connections'].append(('ptr', tag(a), a['_id']))
def dyn(bt, v, cls=0):
    return [[0xdcb67730, cls, 0, bt, bytes(5), v]]
def setconst(dd, bt, v, cls=0):
    dd['Access'] = 3; dd['TypeData'].update(BaseType=bt, SecondType=63, AssociatedClass=cls); dd['_dyn'] = dyn(bt, v, cls)
def vdef(bt, v, cls=0):
    t = T_EDEF if bt == 18 else T_VDEF
    dd = add(clone(t), 'def'); TOP.add(dd['_id']); dd['OwnerVariables'] = []
    if bt != 18: setconst(dd['InitialValue']['Value'], bt, v, cls)
    return dd
def var(dd):
    v = add(clone(T_VAR), 'var'); TOP.add(v['_id']); v['Definition'] = ('ptr', 5, dd['_id']); dd['OwnerVariables'].append(('ptr', 5, v['_id'])); return v
def wire(out_pin, in_pin, bt, v0, cls=0):
    """retail pattern (SUB_GetDistance): out pin -> variable -> variable -> in pin, one shared definition"""
    dd = vdef(bt, v0, cls); w, r = var(dd), var(dd); link(out_pin, w); link(r, in_pin); return dd
def op(t, text):
    o = add(clone(t, text)); TOP.add(o['_id']); return o
def bm(fn, args, text):
    """BasicMath with FunctionID crc32(fn); args = list of (BaseType, const value); last one is the output"""
    t = T_BM3 if len(args) == 3 else T_BM2
    o = op(t, text); o['FunctionID'] = zlib.crc32(fn.encode())
    for i, (bt, v) in enumerate(args): setconst(o['ConstantData']['ArgumentData'][i], bt, v)
    return o
# ---------------------------------------------------------------- script
d = copy.deepcopy(stele_def); d['_id'] = SCRIPT
s_in, s_out = d['Ports']; ent_arg = d['Arguments'][0]
for x in (s_in, s_out, ent_arg): x['_id'] = nid(); x['ScriptObjectParent'] = ('ptr', 1, SCRIPT); x['Connections'] = []
ent_arg['InternalDataType']['_id'] = nid()
pad = op(T_PAD, 'rope: button'); pad['Conditions'][0]['Button'] = BUTTON; pad['ButtonInputMode'] = 0
if AIMBTN >= 0:   # hold L2: arm R2; release L2: cancel the waiting R2 and wait for the next hold
    # live 2026-12-16: Else -> StopWait did not disarm a waiting R2 (Shift on M&K fired after any L2 hold), and an AIM flag
    # set from a looping hold op never reached 1. Now: R2 pressed -> hold op on L2 -> Out (L2 down) fires, Else -> wait for R2.
    aimed = op(T_HOLD, 'rope: aiming'); aimed['Conditions'][0]['Button'] = AIMBTN
    # ConditionOperator run (sub_74CDE0, IDA 2026-12-26): +0x30 ConditionMode 2 = fire only on a change seen after the start,
    # and the first frame never fires; L2 already down when R2 starts this check = never. Mode 1 = fire while held.
    aimed['ConditionMode'] = 1
    link(s_in, port(pad, 'In')); link(port(aimed, 'Else'), port(pad, 'In'))
    PADOUT = port(aimed, 'Out')
else: link(s_in, port(pad, 'In'))
LAST = vdef(18, ('handle', 0, 0), ENTITY)
# one rope at a time. Live 2026-12-16: a mode-1 spawn with an empty entity (or an unbound alias) never fires Out, and an alias
# that is still out does not spawn again. So: FIRED (float, 0 until the first rope) > 0.5 -> remove LAST, else straight on.
FIRED = vdef(10, 0.0)
gepo = op(T_GEPO, 'rope: Edward')
had = op(T_CMP, 'rope: had a rope'); setconst(had['ConstantData']['ArgumentData'][1], 10, 0.5); link(var(FIRED), pin(had, 'ArgumentData', 0))
uns = op(T_UNSPAWN, 'rope: remove last'); link(var(LAST), pin(uns, 'Entity'))
if AIMBTN >= 0: link(port(pad, 'Out'), port(aimed, 'In')); link(PADOUT, port(had, 'In'))
else: link(port(pad, 'Out'), port(had, 'In'))
link(port(had, 'Out'), port(uns, 'In')); link(port(uns, 'Out'), port(gepo, 'In')); link(port(had, 'Else'), port(gepo, 'In'))
setf = bm('Add_Float', [(10, 1.0), (10, 0.0), (10, 0.0)], 'rope: fired'); link(pin(setf, 'ArgumentData', 2), var(FIRED)); link(port(setf, 'Out'), port(pad, 'In'))
ga = pin(gepo, 'EntityArg'); ga['Connections'] = [('ptr', 2, ent_arg['_id'])]; ent_arg['Connections'] = [('ptr', 2, ga['_id'])]
z4 = (0.0, 0.0, 0.0, 0.0)
sadd = bm('Add_Vec4', [(13, z4), (13, (0.0, 0.0, H, 0.0)), (13, z4)], 'rope: ray start')
link(port(gepo, 'Out'), port(sadd, 'In')); wire(pin(gepo, 'GlobalPosition'), pin(sadd, 'ArgumentData', 0), 13, z4)
SDEF = vdef(13, z4); link(pin(sadd, 'ArgumentData', 2), var(SDEF))          # S, read by every ray and length
FDEF = vdef(13, z4); link(pin(gepo, 'Sight'), var(FDEF))                     # Edward forward
lengths = list(range(LMIN, LMAX + 1)); specs = []
def respawn(src, alias):
    """mode-1 spawn of the same alias first (a bound alias does not spawn again: live 2026-12-16); returns the port to continue from"""
    u = op(T_UNSPAWN, 'rope: clear %d' % alias); u['ConstantData']['EntityAliasSelector']['EntityAlias'] = alias
    if src is not None: link(src, port(u, 'In'))
    return port(u, 'Out') if src is not None else (u, port(u, 'Out'))                            # (alias, e, L)
stage = {}
srcs = [port(sadd, 'Out')]                                                   # ports that start the next angle
for ei, e in enumerate(ELEV):
    ce, se = math.cos(math.radians(e)), math.sin(math.radians(e))
    sc = bm('Scale_Vec4_Float', [(13, z4), (10, ce), (13, z4)], 'rope: dir %d a' % e)
    for p in srcs: link(p, port(sc, 'In'))
    link(var(FDEF), pin(sc, 'ArgumentData', 0))
    da = bm('Add_Vec4', [(13, z4), (13, (0.0, 0.0, se, 0.0)), (13, z4)], 'rope: dir %d' % e)
    link(port(sc, 'Out'), port(da, 'In')); wire(pin(sc, 'ArgumentData', 2), pin(da, 'ArgumentData', 0), 13, z4)
    ray = op(T_RAY, 'rope: ray %d' % e); ray['ConstantData']['RayLength'] = float(os.environ.get('RL%d' % e, RAYLEN))
    link(port(da, 'Out'), port(ray, 'In')); link(var(SDEF), pin(ray, 'RaycastStart'))
    FIXDIR = {65.0: os.environ.get('DIR65'), 50.0: os.environ.get('DIR50')}.get(e)
    if FIXDIR: setconst(ray['ConstantData']['RaycastDirection'], 13, tuple(float(x) for x in FIXDIR.split(',')) + (0.0,)); print('DIAG fixed ray dir', e, FIXDIR)
    else: wire(pin(da, 'ArgumentData', 2), pin(ray, 'RaycastDirection'), 13, z4)
    sub = bm('Sub_Vec4', [(13, z4), (13, z4), (13, z4)], 'rope: hit - start %d' % e)
    link(port(ray, 'RaycastHit'), port(sub, 'In')); wire(pin(ray, 'HitPosition'), pin(sub, 'ArgumentData', 0), 13, z4); link(var(SDEF), pin(sub, 'ArgumentData', 1))
    ln = bm('Length_Vec4', [(13, z4), (10, 0.0)], 'rope: length %d' % e)
    link(port(sub, 'Out'), port(ln, 'In')); wire(pin(sub, 'ArgumentData', 2), pin(ln, 'ArgumentData', 0), 13, z4)
    LDEF = vdef(10, 0.0); link(pin(ln, 'ArgumentData', 1), var(LDEF))
    def cmp(k, text):
        c = op(T_CMP, text); setconst(c['ConstantData']['ArgumentData'][1], 10, float(k)); link(var(LDEF), pin(c, 'ArgumentData', 0)); return c
    gate = cmp(LMIN - 0.5, 'rope: long enough %d' % e); link(port(ln, 'Out'), port(gate, 'In'))
    def tree(lo, hi, src):
        if lo == hi:
            L = lengths[lo]; alias = len(specs) + 1; specs.append((alias, e, L))
            sp = op(T_SPAWN, 'rope: spawn %d deg %d m' % (e, L)); sp['Mode'] = 0
            sp['ConstantData']['EntityAliasSelector']['EntityAlias'] = alias
            link(src, port(sp, 'In')); link(pin(sp, 'SpawnedEntity'), var(LAST)); link(port(sp, 'Out'), port(setf, 'In')); return
        mid = (lo + hi) // 2; k = (lengths[mid] + lengths[mid + 1]) / 2.0
        c = cmp(k, 'rope: %d deg > %.1f' % (e, k)); link(src, port(c, 'In')); tree(mid + 1, hi, port(c, 'Out')); tree(lo, mid, port(c, 'Else'))
    tree(0, len(lengths) - 1, port(gate, 'Out'))
    stage[e] = dict(sc=sc, da=da, ray=ray, sub=sub, ln=ln, gate=gate)
    srcs = [port(ray, 'RaycastNoHit'), port(ray, 'RaycastDenied'), port(gate, 'Else')]
FB = (50.0, 12)   # no hit at any angle (the script ray skips some walls, see ROPE-RE): a 12 m rope along the aim
if os.environ.get('FALLBACK'):
    fa = next(a for a, ee, LL in specs if (ee, LL) == FB)
    fb = op(T_SPAWN, 'rope: fallback'); fb['Mode'] = 0; fb['ConstantData']['EntityAliasSelector']['EntityAlias'] = fa
    for p in srcs: link(p, port(fb, 'In'))
    link(pin(fb, 'SpawnedEntity'), var(LAST)); link(port(fb, 'Out'), port(setf, 'In'))
else:   # krys (2026-12-13, again 2026-12-27): the rope top must attach to something. No hit = no rope.
    # The last rope is already removed here, and removing an empty entity stalls the flow, so FIRED goes back to 0.
    miss = bm('Add_Float', [(10, 0.0), (10, 0.0), (10, 0.0)], 'rope: nothing hit')
    for p in srcs: link(p, port(miss, 'In'))
    link(pin(miss, 'ArgumentData', 2), var(FIRED)); link(port(miss, 'Out'), port(pad, 'In'))
# ---------------------------------------------------------------- diagnostics (DIAG=1): extra spawns of the 35 deg templates
# at checkpoints, so the ropes that appear (told apart by their top vector) show how far the flow got.
if os.environ.get('DIAG'):
    def alias_of(e, L): return next(a for a, ee, LL in specs if ee == e and LL == L)
    def probe(src, L):
        sp = op(T_SPAWN, 'rope diag %d m' % L); sp['Mode'] = 0; sp['ConstantData']['EntityAliasSelector']['EntityAlias'] = alias_of(35.0, L); link(src, port(sp, 'In'))
    probe(s_in, 3); probe(port(pad, 'Out'), 4); probe(port(gepo, 'Out'), 6); probe(port(sadd, 'Out'), 7)
    a, c = stage[65.0], stage[35.0]
    probe(port(a['sc'], 'Out'), 8); probe(port(a['da'], 'Out'), 9); probe(port(a['ray'], 'RaycastNoHit'), 10); probe(port(a['ray'], 'RaycastHit'), 11)
    probe(port(a['ray'], 'RaycastDenied'), 12); probe(port(a['sub'], 'Out'), 13); probe(port(a['ln'], 'Out'), 14); probe(port(stage[50.0]['sc'], 'Out'), 15)
    probe(port(c['ray'], 'RaycastHit'), 16); probe(port(c['ln'], 'Out'), 17); probe(port(c['gate'], 'Out'), 18); probe(port(c['ray'], 'RaycastNoHit'), 19)
    b5 = stage[50.0]; probe(port(b5['ray'], 'RaycastHit'), 20); probe(port(b5['ln'], 'Out'), 21); probe(port(b5['gate'], 'Out'), 22); probe(port(b5['ray'], 'RaycastNoHit'), 23)
    print('DIAG 2: 8 sc65, 9 dir65, 10 nohit65, 11 hit65, 12 denied65, 13 sub65, 14 len65, 15 sc50, 16 hit35, 17 len35, 18 gate35 ok, 19 nohit35')
    print('DIAG: 35 deg templates 3 m anchor, 4 m pad, 5 m unspawn, 6 m Edward position, 7 m ray start')
# ---------------------------------------------------------------- script record
d['Operators'] = [('ptr', 5, o['_id']) for o in ops]; d['Variables'] = [('ptr', 5, o['_id']) for o in variables]
d['VariableDefinitions'] = [('ptr', 5, o['_id']) for o in vdefs]; d['EngineScriptObjectHolder'] = ops + variables + vdefs
for o in d['EngineScriptObjectHolder']: o['_pre'] = 0; o['_tag'] = 4
script = ll.enc_record(d); back, rem = ll.dec_record(script); assert rem == 0 and ll.enc_record(back) == script
# every connection must be two-way and point at an object that exists
allobj = {}
ll.walk(d, lambda x: allobj.__setitem__(x['_id'], x) if x.get('_id') else None)
for x in list(allobj.values()):
    for c in x.get('Connections') or []:
        y = allobj[c[2]]; assert any(cc[2] == x['_id'] for cc in y['Connections']), ('one-way', hex(x['_id']), hex(y['_id']))
# ---------------------------------------------------------------- rope templates (copies of Jackdaw rope 01)
xc = F.forge_entries(os.path.join(game, 'DataPC_extra_chr.forge'))
jd = F.Datafile(next(x for x in xc if x.name == 'SHP_BRG_Jackdaw').read()); jids = {r.id: r for r in jd.records}
ROPE = 0x8329d7bbb
def reach(b, me): return {v for v in (struct.unpack_from('<Q', b, i)[0] for i in range(len(b) - 7)) if v in jids and v != me}
todo, keep = [ROPE], []
while todo:
    x = todo.pop()
    if x not in keep: keep.append(x); todo += sorted(reach(jids[x].body, x))
def embedded(b):
    out = set()
    for i in range(0, len(b) - 11):
        v = struct.unpack_from('<Q', b, i)[0]; c = struct.unpack_from('<I', b, i + 8)[0]
        if c in refl.CI and 0x600000000 <= v < 0x1000000000 and v & 0xFFFFF: out.add(v)   # see spawn_probe.py: bug 2
    return out
def rebody(b, m):
    b = bytearray(b)
    for o, n in m.items():
        ob, nb = struct.pack('<Q', o), struct.pack('<Q', n); i = b.find(ob)
        while i >= 0: b[i:i + 8] = nb; i = b.find(ob, i + 8)
    return bytes(b)
RB = 0x3FAC4F0000; rid = iter(range(RB, RB + 0x10000)); shared = {}
for x in keep:
    for v in embedded(jids[x].body) | {x}:
        if x == ROPE and v != ROPE and v not in jids: continue      # the rope entity's own objects: renewed per template
        shared.setdefault(v, next(rid))
shared_recs = [F.Record(shared[x], jids[x].cls, jids[x].name.replace('SHP_BRG_Jackdaw_', 'AC4Rope_'), 0, jids[x].prefix, rebody(jids[x].body, shared), []) for x in keep if x != ROPE]
rope_body = jids[ROPE].body; own = [v for v in embedded(rope_body) if v not in jids and v != ROPE]
VTX = 0x1c8; assert abs(struct.unpack_from('<f', rope_body, VTX + 8)[0] - 7.0877) < 1e-3
templates = []
for alias, e, L in specs:
    m = dict(shared); m.update({v: next(rid) for v in own}); m[ROPE] = next(rid)
    b = bytearray(rebody(rope_body, m)); ce, se = math.cos(math.radians(e)), math.sin(math.radians(e))
    struct.pack_into('<3f', b, VTX, 0.0, L * ce - FWD, H + L * se)
    templates.append(F.Record(m[ROPE], jids[ROPE].cls, 'AC4Rope_Rope_%d_%d' % (e, L), 0, jids[ROPE].prefix, bytes(b), []))
for r in shared_recs + templates: r.name_len_raw = len(r.name)
OPK = zlib.crc32(b'ObjectPack')
pack = ll.enc_record({'_class': OPK, '_id': PACK, '_lead': 1, 'Objects': [('ref', 1, 0, t.id) for t in templates], 'Dependencies': []})
# ---------------------------------------------------------------- component: flag component shape + Edward parameter + one spawn spec per template
ent = rb('0x8230358ff_flag_entity.bin'); r = ll.D(ent, 0x52); fcomp = ll.val(r, 0x14)
comp = clone(fcomp); comp.pop('ScriptObjectParent', None); comp['Active'] = 1
for k in ('ScriptObjectParent', 'Text'):
    if k in fcomp: comp[k] = fcomp[k]
inst = comp['ScriptInstance']; inst['AlwaysUpdate'] = 1; inst['Enabled'] = 1; inst['ScriptDefinition'] = ('ref', 1, 0, SCRIPT)
stele = rb('0x85045fcf4_*.bin'); rr = ll.D(stele, 0x56f); scomp = ll.val(rr, 0x14)
spar = clone(scomp['ScriptInstance']['ScriptParameters'][0]); spar.pop('ScriptObjectParent', None); spar.pop('Text', None)
spar['AssociatedArgument'] = ('handle', 0, ent_arg['_id']); assert spar['Generator'] == 1
inst['ScriptParameters'] = [spar]
spec0 = inst['SpawnSpecs'][0]; inst['SpawnSpecs'] = []
for (alias, e, L), t in zip(specs, templates):
    sp = clone(spec0); sp.pop('ScriptObjectParent', None); sp.pop('Text', None); sp['BindToAlias'] = alias
    pp = sp['PositionParams']; pp['LocalSpawnPosition'] = (0.0, FWD, 0.0, 0.0); pp['LocalSpawnOrientation'] = (0.0, 1.0, 0.0, 0.0)
    ep = sp['EntityParams'][0]; ep['EntityPack'] = ('ref', 1, 0, PACK); ep['EntityPackHandle'] = ('handle', 0, PACK); ep['TemplateEntity'] = ('handle', 0, t.id)
    inst['SpawnSpecs'].append(sp)
w = bytearray(); ll.eval_(w, 0x14, comp); cb = bytes(w)
# ---------------------------------------------------------------- datafile
e = next(x for x in xc if x.name == 'CHR_P_EdwardKenway_Default')
df = F.Datafile(e.read()); rec = df.find(BASE); b = bytearray(rec.body); CNT = 0xb3
n = struct.unpack_from('<I', b, CNT)[0]; struct.pack_into('<I', b, CNT, n + 1)
b[CNT + 4:CNT + 4] = cb; rec.body = bytes(b)   # first in the list (tested 2026-12-16; invisibility was the missing companions)
import carry as CARRY   # Edward's companion files under ids of their own (grey Edward / bad smoke otherwise): see carry.py
if os.environ.get('NOPREFETCH'):   # test 2026-12-27: list no companions at all, carry nothing (retail files by their own ids)
    lst, at = CARRY.companions(df.prefetch); df.prefetch = df.prefetch[:at] + struct.pack('<H', 0); comps, cmap = [], {}
else:
    comps, cmap = CARRY.carry(F, xc, df, 0x3FAD000000, 'RopeAim')
hi = df.records[-1].name_len_raw & 0xFF000000
for r in shared_recs + templates: r.name_len_raw |= hi
df.records += shared_recs + templates
df.records.append(F.Record(SCRIPT, 0xe802b9da, 'AC4Rope_Aim', hi | 11, b'\x00', script, []))
df.records.append(F.Record(PACK, OPK, 'AC4Rope_RopePack', hi | 16, b'\x00', pack, []))
ids = [r.id for r in df.records]; assert len(ids) == len(set(ids)), 'duplicate record id'
stored = df.serialize(); assert [x.body for x in F.Datafile(stored).records] == [x.body for x in df.records]
out = os.path.join(outroot, 'Mods', 'RopeAim', 'DataPC_RopeAim.forge')
print(out, F.write_forge(out, game, [(e.id, e.cls, e.name, stored)] + comps), 'carried', len(comps), 'files,', len(cmap), 'new ids')
print('script %d bytes, %d ops, %d vars, %d defs; component %d bytes, %d spawn specs; %d rope templates + %d shared; ids to %#x / %#x'
      % (len(script), len(ops), len(variables), len(vdefs), len(cb), len(specs), len(templates), len(shared_recs), nid(), next(rid)))
