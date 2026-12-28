"""Builds the map creator's name list: <game>\\MapCreator\\names.txt, one "hexid<TAB>datafile<TAB>name" line per entity, from catalog CSVs
written by `ac4map export <forge> <csv>` (columns datafile,resource_id,entity_name,...). The in-game library shows these
names for the props it finds loaded near the camera.
usage: py -3.14 tools/mknames.py OUT.txt CSV [CSV ...]"""
import csv, sys
out, srcs = sys.argv[1], sys.argv[2:]
seen = {}
for p in srcs:
    with open(p, newline='', encoding='utf-8', errors='replace') as f:
        for r in csv.DictReader(f):
            try: i = int(r['resource_id'], 16)
            except (KeyError, ValueError): continue
            n = (r.get('entity_name') or '').strip()
            if n and i not in seen: seen[i] = (r.get('datafile') or '', n)
with open(out, 'w', encoding='utf-8') as f:
    for i, (d, n) in seen.items(): f.write('%X\t%s\t%s\n' % (i, d, n))
print(len(seen), 'names ->', out)
