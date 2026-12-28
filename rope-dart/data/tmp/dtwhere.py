import sys,glob,os; sys.path.insert(0, r"D:/Default Project/projects/assassins-creed/ac4blunderbuss/cpmod"); import forgelib as F
sys.path.insert(0,'D:/AC4-ROPE/data'); import carry as C
dt=F.forge_entries('D:/AC4-MAIN/game/Mods/DarkTemplarSlot/DataPC_DarkTemplarSlot.forge')
b=next(e for e in dt if e.name.startswith('CHR_P_EdwardKenway_TemplarArmor'))
d=F.Datafile(b.read()); comps=[i for i,_ in C.companions(d.prefetch)[0]]
where={}
for f in glob.glob('D:/AC4-ROPE/game/*.forge'):
    ids={x.id for x in F.forge_entries(f)}
    for i in comps:
        if i in ids and i not in where: where[i]=os.path.basename(f)
import collections; print(collections.Counter(where.values()), 'missing', len([i for i in comps if i not in where]))
print('records', len(d.records), 'first id', hex(d.records[0].id), 'entry id', hex(b.id))
