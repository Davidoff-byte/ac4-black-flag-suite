import sys,glob,os; sys.path.insert(0, r"D:/Default Project/projects/assassins-creed/ac4blunderbuss/cpmod"); import forgelib as F
mine_f='D:/AC4-ROPE/game/Mods/RopeAim/DataPC_RopeAim.forge'
mine=F.forge_entries(mine_f); ids={x.id for x in mine}; rec=set()
for x in mine:
    try: rec|={r.id for r in F.Datafile(x.read()).records}
    except Exception: pass
ED=next(x.id for x in mine if x.name=='CHR_P_EdwardKenway_Default'); print('mine', len(ids),'entries', len(rec),'records; Edward', hex(ED))
for f in sorted(glob.glob('D:/AC4-MAIN/game/Mods/*/*.forge')):
    es=F.forge_entries(f); eid={x.id for x in es}; hit=(eid&ids)
    rr=set()
    for x in es:
        try: rr|={r.id for r in F.Datafile(x.read()).records}
        except Exception: pass
    bad=(hit-{ED}) | ((rr&rec)-{ED})
    print('%-40s entries %5d  Edward:%s  id clashes:%d %s' % (os.path.relpath(f,'D:/AC4-MAIN/game/Mods'), len(es), ED in eid, len(bad), [hex(b) for b in sorted(bad)[:5]]))
