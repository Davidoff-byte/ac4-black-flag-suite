"""Give a Mods outfit pack its own copies of every file its outfit builder prefetches (no hooks).
Why (2026-12-27, krys's Dark Templar slot + rope pack): the builder names 55 retail files and carries none, so it works
only while Edward's own datafile has loaded them; any pack that changes Edward's files breaks it (no head, wrong hood).
Same method as carry.py (ac4map's carry()): the closure gets new ids, the builder is pointed at them.
usage: outfit_carry.py <in pack forge> <out pack forge> <game dir> <new id base hex>"""
import sys, os, glob
sys.path.insert(0, r"D:/Default Project/projects/assassins-creed/ac4blunderbuss/cpmod"); import forgelib as F
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); import carry as C
src, out, game, base = sys.argv[1], sys.argv[2], sys.argv[3], int(sys.argv[4], 16)
pack = F.forge_entries(src); assert pack[0].id == 16, 'GlobalMetaFile first'
# every retail forge, extra_chr last so its copy wins on a shared id
forges = sorted(glob.glob(os.path.join(game, '*.forge')), key=lambda f: f.endswith('DataPC_extra_chr.forge'))
pool = []
for f in forges: pool += F.forge_entries(f)
outlist = []; carried = []
for e in pack[1:]:
    st = e.read()
    if e.name.startswith('CHR_P_') and C.companions(F.Datafile(st).prefetch)[0]:
        d = F.Datafile(st); tag = os.path.splitext(os.path.basename(src))[0].replace('DataPC_', '')
        files, m = C.carry(F, pool, d, base, tag)
        assert not ({x[0] for x in files} & {x.id for x in pack}), 'new id clashes with the pack'
        st = d.serialize(); carried += files
        print(e.name, 'carried', len(files), 'files,', len(m), 'new ids')
    outlist.append((e.id, e.cls, e.name, st))
g = pack[0]; real = F.find_entry
F.find_entry = lambda p, r: g if r == 16 else real(p, r)     # keep the pack's own GlobalMetaFile (package id) and its info
try: n = F.write_forge(out, game, outlist + carried)
finally: F.find_entry = real
print(out, n)
