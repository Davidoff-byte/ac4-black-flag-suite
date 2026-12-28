"""The game's own whole buildings for the in-game Library. Reads what examples/stamps.rs found (<dir>/<Map>.json) and puts each house
together from catalog pieces, so the plug-in can place and save it like any set. Writes into the MapCreator folder: buildings.txt,
sil/<ID>.bin (the grey shape in hand), rows in radii.txt; and buildings.json for the pictures (thumbs.js buildings()).
usage: mkbuildings.py <dir with the json files> <MapCreator folder>"""
import collections, json, math, os, re, struct, sys
src, root = sys.argv[1], sys.argv[2]
MAPS = ['Havana', 'Kingston', 'Nassau', 'Principe', 'Hideout', 'CaribbeanSea']
NOSHAPE = {'C6C712226', '97540D43C', '98D786C28', 'C7A8B7A86'}
SKIP = ('CHR_W_', 'CAR_f_DryTortuga_Treasure', 'CAR_F_Collectables')   # loose muskets, treasure chests
fam = lambda n: re.sub(r'_*\d*$', '', n)
ids, byname = {}, collections.defaultdict(list)
for l in open(os.path.join(root, 'catalog.txt'), encoding='utf-8'):
    f = l.rstrip('\n').split('\t')
    if f[0] == 'prop' and f[3] not in NOSHAPE:
        ids[f[3]] = f
        for n in {f[4], fam(f[4])}: byname[n].append(f)
PLACE = {'Havana': 'Havana', 'Kingston': 'Kingston', 'Nassau': 'Nassau', 'Principe': 'Port-au-Prince', 'Hideout': 'Great Inagua', 'CaribbeanSea': 'Island'}
BIG = {'HAV_CAT': 'Havana cathedral', 'HAV_BAS': 'Havana basilica', 'HAV_CHU': 'Havana church', 'HAV_CAS': 'Havana castle', 'HAV_Mansion': 'Havana mansion', 'HAV_Tavern': 'Havana tavern', 'NAS_GOV': 'Nassau governor\'s house', 'KIN_RAM': 'Kingston rampart'}
def shelf(m, name, w, d):
    for k, v in BIG.items():
        if name.startswith(k): return v
    for k, v in (('Warehouse', 'warehouse'), ('WareHouse', 'warehouse'), ('Church', 'church'), ('Barrack', 'barracks'), ('Shack', 'shack'), ('Shed', 'shed'), ('Hut', 'hut'), ('Bungalow', 'bungalow'), ('Cabin', 'cabin'), ('Windmill', 'windmill'), ('LightHouse', 'lighthouse'), ('Tavern', 'tavern'), ('Mansion', 'mansion'), ('Fort', 'fort'), ('FORT', 'fort')):
        if k in name: return f'{PLACE[m]} {v}'
    if '_whole_' in name: return f'{PLACE[m]} landmark'
    return f'{PLACE[m]} house, ' + ('small' if w * d < 130 else 'medium' if w * d < 260 else 'large')
def sil(i, cache={}):
    if i not in cache:
        p = os.path.join(root, 'sil', i + '.bin'); v = []
        if os.path.exists(p):
            b = open(p, 'rb').read(); n = struct.unpack_from('<I', b)[0]; v = [struct.unpack_from('<9f', b, 4 + 36 * k) for k in range(n)]
        cache[i] = v
    return cache[i]
def place(t, m): return tuple(x for k in range(3) for x in (sum(t[3 * k + a] * m[4 * a + c] for a in range(3)) + m[12 + c] for c in range(3)))
def area(t):
    u = [t[3 + k] - t[k] for k in range(3)]; v = [t[6 + k] - t[k] for k in range(3)]
    return math.sqrt((u[1] * v[2] - u[2] * v[1]) ** 2 + (u[2] * v[0] - u[0] * v[2]) ** 2 + (u[0] * v[1] - u[1] * v[0]) ** 2)
out, pics, rad, count, lost = [], [], [], collections.Counter(), collections.Counter()
todo = []
for m in MAPS:
    for s in json.load(open(os.path.join(src, m + '.json'))):
        parts = []
        for p in s['pieces']:
            if p['name'].startswith(SKIP): continue
            i = p['id'][2:].lstrip('0').upper(); c = ids.get(i)
            if not c:
                l = byname.get(p['name']) or byname.get(fam(p['name'])) or []
                c = next((f for f in l if f[1] == ('' if m == 'CaribbeanSea' else m)), l[0] if l else None)
            if not c: lost[p['name']] += 1; continue
            parts.append((c, p['m']))
        w, d, h = s['size']
        if len(parts) < 2 or h < 2.5: continue   # a wall or a floor on its own is in the Library already
        todo.append((shelf(m, s['name'], w, d), -w * d * h, m, s, parts))
todo.sort(key=lambda x: (x[0], x[1], x[3]['name']))
have = open(os.path.join(root, 'radii.txt')).read().splitlines(); have = [l for l in have if not l.startswith('B1D0')]
for n, (sh, _, m, s, parts) in enumerate(todo):
    pid = 'B1D0%05X' % (n + 1); count[sh] += 1; out.append(f'set {sh} {count[sh]}|{sh}|{pid}'); tris = []
    for c, M in parts:
        lean = M[10] < 0 or max(abs(M[2]), abs(M[6])) > 1e-4
        t = f'm |{c[3]}|{M[12]:.4f} {M[13]:.4f} {M[14]:.4f} ' + ('0' if lean else f'{math.degrees(math.atan2(M[1], M[0])):.3f}')
        if lean: t += ''.join(' %.6g' % M[4 * r + k] for r in range(3) for k in range(3))
        out.append(t); tris += [place(x, M) for x in sil(c[3])]
    out.append('end'); tris.sort(key=area, reverse=True); tris = tris[:3000]
    with open(os.path.join(root, 'sil', pid + '.bin'), 'wb') as f:
        f.write(struct.pack('<I', len(tris))); [f.write(struct.pack('<9f', *t)) for t in tris]
    P = [t[k:k + 3] for t in tris for k in (0, 3, 6)]; lo = [min(p[k] for p in P) for k in range(3)]; hi = [max(p[k] for p in P) for k in range(3)]
    rad.append(f'{pid} {math.dist(lo, hi) / 2:.3f} {lo[2]:.3f} {hi[2]:.3f}')
    pics.append({'id': pid, 'name': f'{sh} {count[sh]}', 'of': m + ' ' + s['name'], 'parts': [{'from': c[1] or 'CaribbeanSea', 'cell': c[2], 'id': c[3], 'm': M} for c, M in parts]})
open(os.path.join(root, 'buildings.txt'), 'w', newline='\n').write('\n'.join(out) + '\n')
open(os.path.join(root, 'radii.txt'), 'w', newline='\n').write('\n'.join(have + rad) + '\n')
json.dump(pics, open(os.path.join(src, 'buildings.json'), 'w'))
print(len(todo), 'buildings,', sum(len(t[4]) for t in todo), 'parts; not in the Library:', dict(lost)); [print(f'{v:4} {k}') for k, v in count.items()]
