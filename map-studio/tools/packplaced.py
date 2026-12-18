"""Packs what was placed in the in-game map creator into a data-only map mod.
placed.txt lines (written by AC4MapCreator.asi): name|source id hex|x y z yaw|16 floats (row vectors, translation last).
Each becomes a build-mod "add": a copy of the source object, in the source's own cell, with that matrix.
usage: py -3.14 tools/packplaced.py PLACED.txt CATALOG.csv EDITS.json"""
import csv, json, sys
placed, cat, out = sys.argv[1:4]
want = {}
rows = []
for ln in open(placed, encoding='utf-8'):
    parts = ln.rstrip('\n').split('|')
    if len(parts) < 4: continue
    name, sid, _, mat = parts[:4]
    m = [float(v) for v in mat.split()]
    if len(m) != 16: continue
    m[3] = m[7] = m[11] = 0.0; m[15] = 1.0
    rows.append((name, int(sid, 16), m)); want[int(sid, 16)] = None
with open(cat, newline='', encoding='utf-8', errors='replace') as f:
    for r in csv.DictReader(f):
        try: i = int(r['resource_id'], 16)
        except ValueError: continue
        if i in want and want[i] is None: want[i] = r['datafile']
adds, missing = [], []
for name, sid, m in rows:
    df = want[sid]
    if not df: missing.append(name); continue
    adds.append({'datafile': df, 'source_id': '%X' % sid, 'x': m[12], 'y': m[13], 'z': m[14], 'matrix': m})
json.dump({'adds': adds}, open(out, 'w'), indent=1)
print(len(adds), 'adds ->', out, ('; not in the catalog: ' + ', '.join(missing)) if missing else '')
