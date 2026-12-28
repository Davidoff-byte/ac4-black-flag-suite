"""Builds Mods\\EditorMenuUI (the merged pause menu) with a "wait" entry and its page. Reads D:\\AC4-MAIN only; writes D:\\AC4-WAIT\\ui\\out.
Data only: three records - menuPausePastRoot (from EditorMenuUI + one item), menuMaster (from LivingCaribbeanUI + one row), menuAnimusWait (new, from menuPausePastOptions)."""
import os, sys, glob, struct, zlib, types, shutil
H = os.path.dirname(os.path.abspath(__file__)); G = 'D:/AC4-MAIN/game'
P = 'D:/Default Project/projects/ac4-living-caribbean/work/phase7/n30-world/ui/build_ui11.py'
B = types.ModuleType('b11'); B.__file__ = P; s = open(P, encoding='utf-8').read(); exec(s[:s.rindex('main()')], B.__dict__); F = B.F
PAGE = 'menuAnimusWait'; PAGE_ID, ROW_ID = 0x3EA0C1D001, 0x3EA0C1D002
out = os.path.join(H, 'out'); work = os.path.join(out, 'work'); os.makedirs(work, exist_ok=True)
ed = [e for e in F.forge_entries(G + '/Mods/EditorMenuUI/DataPC_EditorMenuUI.forge') if e.name != 'GlobalMetaFile']; lc = F.forge_entries(G + '/Mods/LivingCaribbeanUI/DataPC_LivingCaribbeanUI.forge'); mc = F.forge_entries(G + '/Mods/MapCreatorUI/DataPC_MapCreatorUI.forge')
patch = F.forge_entries(G + '/DataPC_patch.forge')
assert [e.name for e in ed] == ['menuPausePastRoot'], [e.name for e in ed]
n = 0
for f in glob.glob(G + '/*.forge') + glob.glob(G + '/Mods/*/*.forge') + glob.glob(G + '/DLC*/*.forge'):
    ids = {e.id for e in F.forge_entries(f)}; n += len(ids); assert not ids & {PAGE_ID, ROW_ID}, f
print('ids free among', n, 'entries')
ITEM = '''
      var _waitItem = this._builder.createLoadPageItem("wait","menuAnimusWait",9);
      _waitItem.data.add(DATA_PANEL,this._panelStoryRecap);
      _waitItem.data.add("colorFocus",this._colorWhite);
      _waitItem.data.add("colorUnfocus",this._colorWhiteUnfocus);'''
def keep(scripts, ps):
    for q, _, fs in os.walk(scripts):
        for f in fs:
            if os.path.join(q, f) not in ps: os.remove(os.path.join(q, f))
def edit_root(sc):
    p = os.path.join(sc, '__Packages', 'ac3', 'src', 'menu', 'pause', 'past', 'root', 'MenuPausePastRoot.as'); t = open(p, encoding='utf-8', newline='').read()
    nl = '\r\n' if '\r\n' in t else '\n'; t = t.replace('\r\n', '\n'); a = '_homeItem.data.add("colorUnfocus",this._colorWhiteUnfocus);'
    assert t.count(a) == 1 and PAGE not in t; t = t.replace(a, a + ITEM); open(p, 'w', encoding='utf-8', newline='').write(t.replace('\n', nl)); keep(sc, [p])
def edit_page(sc):
    p = os.path.join(sc, '__Packages', 'ac3', 'src', 'menu', 'pause', 'past', 'options', 'MenuPausePastOptions.as'); f1 = os.path.join(sc, 'frame_1', 'DoAction.as')
    assert open(f1).read().strip() == 'new ac3.src.menu.pause.past.options.MenuPausePastOptions(this);'
    shutil.copyfile(os.path.join(H, 'MenuAnimusWait.as'), p); open(f1, 'w').write('new ac3.src.menu.wait.MenuAnimusWait(this);\n'); keep(sc, [p, f1])
new = []
def add(e, d, body, eid=None, name=None):
    r = d.records[0]
    if eid: struct.pack_into('<Q', body, 1, eid); r.id = eid; r.name = name
    r.body = bytes(body); st = d.serialize(); assert F.Datafile(st).records[0].body == r.body; new.append((eid or e.id, e.cls, name or e.name, st)); print(name or e.name, hex(eid or e.id), len(body))
e, d = B.one(ed, 'menuPausePastRoot'); add(e, d, B.with_swf(d.records[0].body, B.rescript(B.swf_of(d.records[0].body), work, 'root', edit_root)))
e, d = B.one(patch, 'menuPausePastOptions'); add(e, d, B.with_swf(d.records[0].body, B.rescript(B.swf_of(d.records[0].body), work, 'page', edit_page)), PAGE_ID, PAGE)
def rows(b):
    t = 17 + struct.unpack_from('<I', b, 13)[0] + 24; c = struct.unpack_from('<I', b, t)[0]; assert len(b) == t + 4 + 25 * c; return t, c, [struct.unpack_from('<QIBQI', b, t + 4 + 25 * i) for i in range(c)]
e, d = B.one(lc, 'menuMaster'); b = bytearray(d.records[0].body); t, c, R = rows(b)
_, dm = B.one(mc, 'menuMaster'); Rm = rows(dm.records[0].body)[2]; print('map creator rows missing from the merged table:', [r for r in Rm if r not in R])   # as in MAIN: Living Caribbean's table wins there today and never had the map creator's own page (its menu row sends a command instead)
b[t:t + 4] = struct.pack('<I', c + 1); b += struct.pack('<QIBQI', ROW_ID, B.PAGE_ROW_CLASS, 0, PAGE_ID, zlib.crc32(PAGE.upper().encode())); print('page rows', c, '->', c + 1); rows(b); add(e, d, b)
o = os.path.join(out, 'DataPC_EditorMenuUI.forge'); F.write_forge(o, G, new); print('wrote', o, os.path.getsize(o))
