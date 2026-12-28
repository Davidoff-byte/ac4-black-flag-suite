"""The game's own whole buildings for the in-game Library, each put together from catalog pieces, so the plug-in can place and save
it like any set. A house is a base block with the floors standing on it, the roofs over it and what touches it (balconies, awnings,
beams, chimneys); it is turned to its own front. It is kept only when it is whole: looked at from above and from its four sides, a grid
of rays has to meet it nearly everywhere (whole()). Reads <dir>/p_<Map>.json (examples/parts.rs). Writes into the MapCreator folder:
buildings.txt, sil/<ID>.bin (the grey shape in hand), rows in radii.txt; and <dir>/buildings.json for the pictures (thumbs.js buildings()).
usage: mkbuildings.py <dir with the json files> <MapCreator folder>"""
import collections, json, math, os, re, struct, sys
import numpy as np
src, root = sys.argv[1], sys.argv[2]
MAPS = ['Havana', 'Kingston', 'Nassau', 'Principe', 'Hideout', 'CaribbeanSea']
NOSHAPE = {'C6C712226', '97540D43C', '98D786C28', 'C7A8B7A86'}
HOUSE = ('House', 'HAV_PH', 'Shack', 'Hut_', '_Hut', 'Shed', 'Cabin', 'Church', 'Bungalow', 'Warehouse', 'WareHouse', 'Barrack', 'Tavern_0', 'Windmill', 'LightHouse', 'Building', 'building', 'KIN_Mansion', 'HAV_Tavern')
OPEN = ('HouseCourt', 'HouseExtension')   # stairwells and lean-tos: open by design, not houses
LOOSE = ('CHR_', 'Treasure', 'Collectable', 'StreetDirt', 'BirdShit', 'Backyard', 'WallBrick', 'Fence', 'Docks', 'DockPole', 'Slope', 'Net', 'Rope', 'ClothesLine', 'StreetPole', 'Sign_Street', 'Rowboat', 'Tent', 'Ground', 'Cemetary', 'FishStand', 'Market', 'Cart', 'Wheelbarrow', 'Mission', '_MIS_', 'Banner', 'StreetLamp', 'Garden', 'Sugarcane', 'Hay', 'HideSpot', 'Well')
# things that stand on something: without it (a neighbour's awning, a stack that is not there) they would hang in the air
STANDS = ('Barrel', 'Crate', 'Sack', 'Stack', 'Cargo', 'Cage', 'Carriage', 'Cannon', 'Gun', 'Bottle', 'Items', 'Tools', 'Bench', 'Chair', 'Table', 'Bed', 'Pump', 'Orange_Plants', 'Vase', 'Pot', 'PortProps', 'Braise', 'SugarCane', 'Mannequin', 'ScareCrow', 'FishTrap', 'Cart', 'Carpet', 'Debris', 'Starter', 'Hanging', 'Elevator', 'Lift_', 'Pile')
fam = lambda n: re.sub(r'_*\d*$', '', n)
ids, byname = {}, collections.defaultdict(list)
for l in open(os.path.join(root, 'catalog.txt'), encoding='utf-8'):
    f = l.rstrip('\n').split('\t')
    if f[0] == 'prop' and f[3] not in NOSHAPE:
        ids[f[3]] = f
        for n in {f[4], fam(f[4])}: byname[n].append(f)
PLACE = {'Havana': 'Havana', 'Kingston': 'Kingston', 'Nassau': 'Nassau', 'Principe': 'Haiti', 'Hideout': 'Inagua', 'CaribbeanSea': 'Island'}
def shelf(m, name, w, d, h):
    for k, v in (('Barrack', 'barracks'), ('Shack', 'shack'), ('Shed', 'shed'), ('Church', 'church')):
        if k in name: return f'{PLACE[m]} {v}'
    return f'{PLACE[m]} ' + ('tall' if h >= 11.5 else 'small' if w * d < 35 else 'medium' if w * d < 70 else 'large') + ' house'   # short: a tile shows some 22 letters
# Buildings that stamps.rs finds and that were looked at from both sides (2026-12-29); its other churches, taverns and forts are shells.
# The cathedral is not in it: its two tower bodies are not among the parts of the cell, so its front stays open.
SPECIAL = [('Havana basilica', 'Havana', 'HAV_BAS_whole_1'),
    ('Havana bastion', 'Havana', 'HAV_RAM_whole_2'),
    ('Havana bastion', 'Havana', 'HAV_RAM_whole_3'),
    ('Havana mansion', 'Havana', 'HAV_Mansion_whole_1'),
    ('Havana pavilion', 'Havana', 'HAV_Mansion_whole_4'),
    ('Havana shed', 'Havana', 'CIT_PigShed_01A_1'),
    ('Thatched shelter', 'Havana', 'GEN_WareHouse_01A_3'),
    ('Island barracks', 'CaribbeanSea', 'CAR_F_SF_Barracks_Dmg_01B_1'),
    ('Island shed', 'CaribbeanSea', 'CAR_F_Sf_StorageShed_01A_3'),
    ('Island shed', 'CaribbeanSea', 'CAR_F_Sf_StorageShed_01A_1'),
    ('Thatched shelter', 'CaribbeanSea', 'GEN_WareHouse_01A_2'),
    ('Thatched shelter', 'CaribbeanSea', 'GEN_WareHouse_01A_3'),
    ('Thatched platform', 'CaribbeanSea', 'GEN_WareHouse_66_01A_2'),
    ('Kingston church', 'Kingston', 'KIN_Church_01A_whole_1'),
    ('Kingston chapel', 'Kingston', 'KIN_Church_02A_1'),
    ('Kingston shed', 'Kingston', 'CIT_PigShed_01A_1'),
    ('Thatched shelter', 'Kingston', 'GEN_WareHouse_66_01A_1'),
    ('Kingston shed', 'Kingston', 'KIN_WareHouseExt_634_01A_3'),
    ('Kingston shed', 'Kingston', 'KIN_WareHouseExt_634_01A_1'),
    ('Kingston shed', 'Kingston', 'KIN_WareHouseExt_634_01A_2'),
    ('Haiti barracks', 'Principe', 'PRI_Barracks_994_01A_2'),
    ('Haiti barracks', 'Principe', 'PRI_Barracks_994_01A_3')]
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
def catalog(m, i, name):
    l = byname.get(name) or byname.get(fam(name)) or []
    return ids.get(i) or next((f for f in l if f[1] == ('' if m == 'CaribbeanSea' else m)), l[0] if l else None)
TRI = {}
def tri(i):
    if i not in TRI: TRI[i] = np.array(sil(i), float).reshape(-1, 3, 3)
    return TRI[i]
def cover(T, u, v, w, lo, hi, step, front, depth):
    """How much of the face (axes u, v) is met by a ray along w within depth of front; T: triangles of the building."""
    gu, gv = np.meshgrid(np.arange(lo[0] + step / 2, hi[0], step), np.arange(lo[1] + step / 2, hi[1], step)); P = np.stack([gu.ravel(), gv.ravel()], 1); hit = np.zeros(len(P), bool)
    if not len(P): return 0.0
    A, B, C = T[:, 0], T[:, 1], T[:, 2]; d = (B[:, u] - A[:, u]) * (C[:, v] - A[:, v]) - (C[:, u] - A[:, u]) * (B[:, v] - A[:, v]); ok = abs(d) > 1e-9; A, B, C, d = A[ok], B[ok], C[ok], d[ok]
    for k in range(0, len(P), 256):
        p = P[k:k + 256]; x = p[:, None, 0] - A[None, :, u]; y = p[:, None, 1] - A[None, :, v]
        b = (x * (C[:, v] - A[:, v]) - y * (C[:, u] - A[:, u])) / d; c = (y * (B[:, u] - A[:, u]) - x * (B[:, v] - A[:, v])) / d
        z = A[:, w] + b * (B[:, w] - A[:, w]) + c * (C[:, w] - A[:, w]); hit[k:k + 256] = ((b >= -.01) & (c >= -.01) & (b + c <= 1.01) & (abs(z - front) <= depth)).any(1)
    return float(hit.mean())
def whole(T, F, z0, top):
    x0, x1, y0, y1 = F; e = .4; w, d = x1 - x0, y1 - y0; r = [cover(T, 0, 1, 2, (x0 + e, y0 + e), (x1 - e, y1 - e), .6, top + 3, 6.5)]
    for u, w_, a, b, f, dep in ((0, 1, x0, x1, y0, d), (0, 1, x0, x1, y1, d), (1, 0, y0, y1, x0, w), (1, 0, y0, y1, x1, w)): r.append(cover(T, u, 2, w_, (a + e, z0 + .4), (b - e, top - .4), .6, f, max(dep * .55, 2.5) + 1))
    return r
todo, why = [], collections.Counter()
for m in MAPS:
    Q = []
    for cell, i, name, M, lo, hi in json.load(open(os.path.join(src, f'p_{m}.json'))):
        c = catalog(m, i, name)
        if not c: continue
        t = tri(c[3])
        if not len(t): continue
        v = t.reshape(-1, 3); a, b = v.min(0), v.max(0); R = np.array(M, float).reshape(4, 4)
        Q.append((name, c, R, np.array([[x, y, z, 1] for x in (a[0], b[0]) for y in (a[1], b[1]) for z in (a[2], b[2])]), any(h in name for h in HOUSE) and 'Roof' not in name and 'Door' not in name and not any(h in name for h in OPEN) and b[2] - a[2] > 2.2 and min(b[0] - a[0], b[1] - a[1]) > 3))
    at = np.array([q[2][3, :3] for q in Q]); seen = {}
    for n, q in enumerate(Q):
        if not q[4]: continue
        yaw = math.atan2(q[2][0, 1], q[2][0, 0]); c, s = math.cos(yaw), math.sin(yaw); W = np.eye(4); W[:3, :3] = [[c, -s, 0], [s, c, 0], [0, 0, 1]]; I = np.eye(4); I[3, :3] = -q[2][3, :3]; toA = I @ W   # row vectors: into the base block's own frame
        near = [k for k in np.nonzero(np.abs(at - at[n]).max(1) < 32)[0]]; X = {k: Q[k][2] @ toA for k in near}
        box = {k: ((Q[k][3] @ X[k])[:, :3].min(0), (Q[k][3] @ X[k])[:, :3].max(0)) for k in near}; lo, hi = box[n]; F = [lo[0], hi[0], lo[1], hi[1]]; top = hi[2]; base = lo[2]
        area = lambda b: max(0, b[1] - b[0]) * max(0, b[3] - b[2]); flat = lambda b: [b[0][0], b[1][0], b[0][1], b[1][1]]
        both = lambda p, q_, e=0.: area([max(p[0], q_[0] - e), min(p[1], q_[1] + e), max(p[2], q_[2] - e), min(p[3], q_[3] + e)])
        under = [k for k in near if k != n and Q[k][4] and box[k][0][2] < base - 1.5 and box[k][1][2] > base - 1.5 and both(F, flat(box[k])) > .6 * area(F)]
        if under: why['stands on another'] += 1; continue
        core = [n]; grew = True
        while grew:
            grew = False
            for k in near:
                b = flat(box[k])
                if k in core or not Q[k][4] or box[k][0][2] < base + 1.5 or box[k][0][2] > top + 1.0 or box[k][1][2] < top + .5 or both(b, F) < .7 * min(area(b), area(F)) or area(b) > 1.6 * area(F): continue
                core.append(k); top = max(top, box[k][1][2]); grew = True
        parts = list(core)
        for k in near:
            nm = Q[k][0]
            if k in core or Q[k][4] or any(x in nm for x in LOOSE): continue
            b, (l, h) = flat(box[k]), box[k]; roof = 'Roof' in nm or 'Terrace' in nm or 'Thatch' in nm
            if l[2] < base - 1.5 or l[2] > top + 1.6 or (h[2] > top + 3.5 and 'Chimney' not in nm and not roof): continue   # and no ladder that leads to a neighbour's higher roof
            inside = both(b, F, 1.0) / max(area(b), .01)
            out_ = max(F[0] - l[0], h[0] - F[1], F[2] - l[1], h[1] - F[3]); touch = l[0] < F[1] + .3 and h[0] > F[0] - .3 and l[1] < F[3] + .3 and h[1] > F[2] - .3
            if roof and 'Awning' not in nm:
                if inside > .75 and out_ < 2.5: parts.append(k)
            elif touch and out_ < 3.5 and (inside > .55 or max(h - l) < 7): parts.append(k)
        # nothing hangs in the air: from the base block on, each part meets one that is already in
        held, left = [n], [k for k in parts if k != n]; go = True
        while go:
            go = False
            for k in list(left):
                if any((box[k][0] < box[j][1] + .35).all() and (box[k][1] > box[j][0] - .35).all() for j in held): held.append(k); left.remove(k); go = True
        def rests(k):
            l, h = box[k]; c = (l + h) / 2
            return l[2] < base + 1.2 or any(j != k and box[j][1][2] > l[2] - .35 and box[j][0][2] < l[2] + .05 and (box[j][0][:2] < c[:2]).all() and (box[j][1][:2] > c[:2]).all() for j in held)
        while True:
            air = [k for k in held if k != n and k not in core and any(x in Q[k][0] for x in STANDS) and 'Awning' not in Q[k][0] and 'Balcony' not in Q[k][0] and 'Flower' not in Q[k][0] and not rests(k)]
            if not air: break
            held = [k for k in held if k not in air]; why['props in the air'] += len(air)
        parts = held; T = np.concatenate([(np.c_[tri(Q[k][1][3]).reshape(-1, 3), np.ones(len(tri(Q[k][1][3])) * 3)] @ X[k])[:, :3].reshape(-1, 3, 3) for k in parts]); r = whole(T, F, max(base, 0), top)
        if r[0] < .9: why['open on top'] += 1; continue
        if min(r[1:]) < .8: why['open at a side'] += 1; continue
        if len(parts) < 2: why['one part'] += 1; continue
        key = (fam(q[0]), tuple(sorted(fam(Q[k][0]) for k in parts)))
        if key in seen: why['same again'] += 1; continue
        seen[key] = 1; lo = np.min([box[k][0] for k in parts], 0); hi = np.max([box[k][1] for k in parts], 0); mv = np.eye(4); mv[3, :2] = [-(F[0] + F[1]) / 2, -(F[2] + F[3]) / 2]
        size = [F[1] - F[0], F[3] - F[2], max(box[k][1][2] for k in parts if k in core or 'Roof' in Q[k][0])]; todo.append((shelf(m, q[0], size[0], size[1], size[2]), len(core), -len(parts), m, q[0], size, [(Q[k][1], (X[k] @ mv).ravel().tolist()) for k in parts], [round(x, 2) for x in r]))
    print(m, 'kept so far', len(todo), dict(why), flush=True)
# no more than five of one design: the richest of each height first
by = collections.defaultdict(list); [by[t[3], fam(t[4])].append(t) for t in todo]; todo = []
for l in by.values():
    l.sort(key=lambda t: t[2]); hs = collections.defaultdict(list); [hs[round(t[5][2])].append(t) for t in l]; pick = []
    while len(pick) < 5 and any(hs.values()):
        for h in sorted(hs, reverse=True):
            if hs[h] and len(pick) < 5: pick.append(hs[h].pop(0))
    todo += pick
for name, m, stamp in SPECIAL:   # <dir>/<Map>.json comes from stamps.rs
    s = next(x for x in json.load(open(os.path.join(src, m + '.json'))) if x['name'] == stamp)
    P = [(catalog(m, p['id'][2:].lstrip('0').upper(), p['name']), np.array(p['m']).reshape(4, 4)) for p in s['pieces'] if not p['name'].startswith('CHR_')]; P = [p for p in P if p[0] and len(tri(p[0][3]))]
    bx = []
    for c, M in P: t = tri(c[3]).reshape(-1, 3); v = (np.c_[t, np.ones(len(t))] @ M)[:, :3]; bx.append((v.min(0), v.max(0)))
    big = max(range(len(P)), key=lambda k: np.prod(bx[k][1] - bx[k][0])); held, left, go = [big], [k for k in range(len(P)) if k != big], True
    while go:
        go = False
        for k in list(left):
            if any((bx[k][0] < bx[j][1] + .35).all() and (bx[k][1] > bx[j][0] - .35).all() for j in held): held.append(k); left.remove(k); go = True
    print(name, len(s['pieces']), 'pieces in the stamp,', len(held), 'kept'); todo.append((name, 1, -len(held), m, s['name'], s['size'], [(P[k][0], P[k][1].ravel().tolist()) for k in held], []))
out, pics, rad, count = [], [], [], collections.Counter(); todo.sort(key=lambda t: (t[0], -t[5][2], t[2], t[4]))
have = [l for l in open(os.path.join(root, 'radii.txt')).read().splitlines() if not l.startswith('B1D0')]
for f in os.listdir(os.path.join(root, 'sil')):
    if f.startswith('B1D0'): os.remove(os.path.join(root, 'sil', f))
for n, (sh, _, _, m, sname, size, parts, _) in enumerate(todo):
    pid = 'B1D0%05X' % (n + 1); count[sh] += 1; out.append(f'set {sh} {count[sh]}|{sh}|{pid}'); T = []
    for c, M in parts:
        lean = M[10] < 0 or max(abs(M[2]), abs(M[6])) > 1e-4
        t = f'm |{c[3]}|{M[12]:.4f} {M[13]:.4f} {M[14]:.4f} ' + ('0' if lean else f'{math.degrees(math.atan2(M[1], M[0])):.3f}')
        if lean: t += ''.join(' %.6g' % M[4 * r + k] for r in range(3) for k in range(3))
        out.append(t); q = tri(c[3]).reshape(-1, 3); T.append((np.c_[q, np.ones(len(q))] @ np.array(M).reshape(4, 4))[:, :3].reshape(-1, 9))
    out.append('end'); T = np.concatenate(T); a = np.linalg.norm(np.cross(T[:, 3:6] - T[:, :3], T[:, 6:] - T[:, :3]), axis=1); T = T[np.argsort(-a)[:1500]]
    with open(os.path.join(root, 'sil', pid + '.bin'), 'wb') as f: f.write(struct.pack('<I', len(T))); f.write(T.astype('<f4').tobytes())
    v = T.reshape(-1, 3); lo, hi = v.min(0), v.max(0); rad.append(f'{pid} {np.linalg.norm(hi - lo) / 2:.3f} {lo[2]:.3f} {hi[2]:.3f}')
    pics.append({'id': pid, 'name': f'{sh} {count[sh]}', 'of': m + ' ' + sname, 'parts': [{'from': c[1] or 'CaribbeanSea', 'cell': c[2], 'id': c[3], 'm': list(M)} for c, M in parts]})
open(os.path.join(root, 'buildings.txt'), 'w', newline='\n').write('\n'.join(out) + '\n')
open(os.path.join(root, 'radii.txt'), 'w', newline='\n').write('\n'.join(have + rad) + '\n')
for d in (src, root): json.dump(pics, open(os.path.join(d, 'buildings.json'), 'w'))
print(len(todo), 'buildings,', sum(len(t[6]) for t in todo), 'parts'); [print(f'{v:4} {k}') for k, v in count.items()]
