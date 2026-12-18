"""Every object the in-game map creator can offer, from Map Studio's lending list (/api/guests: props, town people,
guards and animals of all six maps that pass the studio's copy checks). Writes MapCreator/catalog.txt:
kind<TAB>from (empty = Caribbean Sea)<TAB>cell<TAB>hex id<TAB>name.  usage: mkcatalog.py guests.json out.txt"""
import json, sys
seen, rows = set(), []
for p in json.load(open(sys.argv[1], encoding='utf-8')):
    if p['kind'] not in ('prop', 'people', 'guard', 'animal'): continue
    if p['from'] == 'CaribbeanSea' and p['kind'] != 'prop': continue   # life.txt has the sea map's own
    if p['name'] in seen: continue
    seen.add(p['name'])
    rows.append((p['kind'], '' if p['from'] == 'CaribbeanSea' else p['from'], p['cell'], p['id'][2:].lstrip('0').upper(), p['name']))
rows.sort(key=lambda r: (r[0] != 'prop', r[4].lower()))
with open(sys.argv[2], 'w', encoding='utf-8', newline='\n') as f:
    for r in rows: f.write('\t'.join(r) + '\n')
    # wildlife flocks and place sounds (GEN_Bulk_Amb_*, SND_AMB/Amb_Pad_*) of all maps that copy alone (examples/ambcheck.rs,
    # 2026-12-18): not in the studio's lending list, kept beside this script
    import os
    amb = os.path.join(os.path.dirname(__file__), 'ambient-catalog.txt')
    if os.path.exists(amb): f.write(open(amb, encoding='utf-8').read())
print(len(rows), 'rows')
