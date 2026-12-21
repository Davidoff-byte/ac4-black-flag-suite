"""build_ui2.py = build_ui.py (frozen in FREEZE-v11) plus --page <file in this folder> (default the v1 page).
Build the Living Caribbean pause-menu mod forge (Community Patches ModPackages folder Mods\\LivingCaribbeanUI).

Route proven by the Map Creator (projects\\assassins-creed\\ac4map, D:\\AC4-MAP\\ui\\tools\\packui3.py, live 2026-12-17/18):
  - menuPausePastRoot (DataPC_patch.forge) gets one more item: createLoadPageItem("living caribbean", "menuLivingCaribbean")
  - a new page menuLivingCaribbean = a copy of menuPausePastOptions under a new file id, with our page script
  - menuMaster gets one more page-table row {row id, 0x7722E363, 0, page id, crc32(upper(page name))}

Living with the Map Creator: ModPackages picks, for one file id, the first mod forge of the best rank; plain forges
(no package record) all have rank 0 and FindFirstFile walks Mods\\ in name order, so Mods\\LivingCaribbeanUI is read
before Mods\\MapCreatorUI (CP source ModPackages.cpp GetFolderRank / CreateReadRequest, read 2026-12-21; UNVERIFIED live).
So with --with-mapcreator our root and menuMaster are built from the Map Creator's copies and keep their entries.

Read-only on the game: retail forges are only read. Output goes under --out.
usage: build_ui.py --game <install> --out <dir> [--with-mapcreator <DataPC_MapCreatorUI.forge>]
"""
import argparse, hashlib, os, re, shutil, struct, subprocess, sys, zlib
sys.path.insert(0, 'D:/Default Project/projects/assassins-creed/ac4blunderbuss/cpmod')
import forgelib as F

FFDEC = r'D:\Work\tools\ffdec\ffdec-cli.exe'
HERE = os.path.dirname(os.path.abspath(__file__))
MOD = 'LivingCaribbeanUI'
PAGE = 'menuLivingCaribbean'
PAGE_ID, ROW_ID = 0x3EA0C1C001, 0x3EA0C1C002     # new ids; checked below against every id we can see
PAGE_ROW_CLASS = 0x7722E363
ROOT_ANCHOR = 'createLoadPageItem(ac3.data.Text.OPTIONS,"menuPausePastOptions",8);'
ROOT_ITEM = '''
      var _alcItem = this._builder.createLoadPageItem("living caribbean","menuLivingCaribbean",9);
      _alcItem.data.add(DATA_PANEL,this._panelStoryRecap);
      _alcItem.data.add("colorFocus",this._colorWhite);
      _alcItem.data.add("colorUnfocus",this._colorWhiteUnfocus);'''


def one(entries, name):
    hits = [e for e in entries if e.name == name]
    assert len(hits) == 1, (name, len(hits))
    d = F.Datafile(hits[0].read()); assert len(d.records) == 1
    return hits[0], d


def swf_of(body):
    n = struct.unpack_from('<I', body, 13)[0]; assert body[17:20] == b'UEF'
    swf = b'FWS' + body[20:17 + n]; assert struct.unpack_from('<I', swf, 4)[0] == len(swf)
    return swf


def with_swf(body, swf):
    old = struct.unpack_from('<I', body, 13)[0]; assert swf[:3] == b'FWS'
    n = struct.unpack_from('<I', swf, 4)[0]; assert n == len(swf)
    return bytearray(body[:13] + struct.pack('<I', n) + b'UEF' + swf[3:] + body[17 + old:])


def ffdec(*args):
    r = subprocess.run([FFDEC, *args], capture_output=True, text=True)
    if r.returncode != 0:
        raise SystemExit('ffdec failed %s\n%s\n%s' % (args, r.stdout[-2000:], r.stderr[-2000:]))


def rescript(swf, work, tag, edit):
    """export the SWF's AS2 scripts, let edit() change them, import them back. Returns the new SWF bytes."""
    d = os.path.join(work, tag); shutil.rmtree(d, ignore_errors=True); os.makedirs(d)
    src = os.path.join(d, 'in.swf'); open(src, 'wb').write(swf)
    ffdec('-export', 'script', os.path.join(d, 'x'), src)
    edit(os.path.join(d, 'x', 'scripts'))
    out = os.path.join(d, 'out.swf'); ffdec('-importScript', src, out, os.path.join(d, 'x', 'scripts'))
    return open(out, 'rb').read()


def main():
    ap = argparse.ArgumentParser(); ap.add_argument('--game', required=True); ap.add_argument('--out', required=True)
    ap.add_argument('--with-mapcreator'); ap.add_argument('--page', default='MenuPausePastOptions.as'); a = ap.parse_args()
    patch = F.forge_entries(os.path.join(a.game, 'DataPC_patch.forge'))
    seen = set(e.id for e in patch) | set(e.id for e in F.forge_entries(os.path.join(a.game, 'DataPC.forge')))
    mc = F.forge_entries(a.with_mapcreator) if a.with_mapcreator else []
    seen |= set(e.id for e in mc)
    assert PAGE_ID not in seen and ROW_ID not in seen, 'id clash'
    work = os.path.join(a.out, 'work'); os.makedirs(work, exist_ok=True)
    report = []

    def src(name):   # the Map Creator's copy when it has one (it wins the file id otherwise ours would hide it)
        if any(e.name == name for e in mc): report.append('%s from MapCreatorUI' % name); return one(mc, name)
        report.append('%s from retail DataPC_patch' % name); return one(patch, name)

    out = []
    def add(e, d, body, eid=None, name=None):
        r = d.records[0]
        if eid: struct.pack_into('<Q', body, 1, eid); r.id = eid; r.name = name
        r.body = bytes(body); st = d.serialize(); assert F.Datafile(st).records[0].body == r.body
        out.append((eid or e.id, e.cls, name or e.name, st)); report.append('entry %s %X body %d' % (name or e.name, eid or e.id, len(body)))

    # 1. pause root + our item
    e, d = src('menuPausePastRoot')
    def edit_root(scripts):
        p = os.path.join(scripts, '__Packages', 'ac3', 'src', 'menu', 'pause', 'past', 'root', 'MenuPausePastRoot.as')
        t = open(p, encoding='utf-8').read(); assert t.count(ROOT_ANCHOR) == 1, 'root anchor'
        i = t.index(ROOT_ANCHOR); j = t.index('_loc2_.data.add("colorUnfocus",this._colorWhiteUnfocus);', i)
        j = t.index('\n', j); assert 'menuLivingCaribbean' not in t
        open(p, 'w', encoding='utf-8', newline='').write(t[:j] + ROOT_ITEM.replace('\n', '\r\n' if '\r\n' in t else '\n') + t[j:])
        for p2, dirs, files in os.walk(scripts):   # import only what changed
            for f in files:
                if os.path.join(p2, f) != p: os.remove(os.path.join(p2, f))
    add(e, d, with_swf(d.records[0].body, rescript(swf_of(d.records[0].body), work, 'root', edit_root)))

    # 2. our page: copy of menuPausePastOptions (always the retail one) with our script, new id and name
    e, d = one(patch, 'menuPausePastOptions'); report.append('menuPausePastOptions from retail DataPC_patch')
    def edit_page(scripts):
        p = os.path.join(scripts, '__Packages', 'ac3', 'src', 'menu', 'pause', 'past', 'options', 'MenuPausePastOptions.as')
        assert os.path.exists(p), 'options script'
        for p2, dirs, files in os.walk(scripts):
            for f in files: os.remove(os.path.join(p2, f))
        shutil.copyfile(os.path.join(HERE, a.page), p)
    add(e, d, with_swf(d.records[0].body, rescript(swf_of(d.records[0].body), work, 'page', edit_page)), PAGE_ID, PAGE)

    # 3. menuMaster + one page-table row
    e, d = src('menuMaster'); b = bytearray(d.records[0].body); n = struct.unpack_from('<I', b, 13)[0]; t = 17 + n
    cnt = struct.unpack_from('<I', b, t + 24)[0]; assert len(b) == t + 28 + 25 * cnt, 'page table layout'
    rows = [struct.unpack_from('<QIBQI', b, t + 28 + 25 * i) for i in range(cnt)]
    assert not any(r[3] == PAGE_ID for r in rows)
    b[t + 24:t + 28] = struct.pack('<I', cnt + 1); b += struct.pack('<QIBQI', ROW_ID, PAGE_ROW_CLASS, 0, PAGE_ID, zlib.crc32(PAGE.upper().encode()))
    report.append('menuMaster page rows %d -> %d' % (cnt, cnt + 1)); add(e, d, b)

    p = os.path.join(a.out, 'Mods', MOD, 'DataPC_%s.forge' % MOD); os.makedirs(os.path.dirname(p), exist_ok=True)
    F.write_forge(p, a.game, out)
    h = hashlib.sha256(open(p, 'rb').read()).hexdigest()
    report.append('wrote %s %d B sha256 %s' % (p, os.path.getsize(p), h))
    open(os.path.join(a.out, 'build_ui.txt'), 'w').write('\n'.join(report) + '\n'); print('\n'.join(report))


main()
