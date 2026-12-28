import sys,glob; sys.path.insert(0, r"D:/Default Project/projects/assassins-creed/ac4blunderbuss/cpmod"); import forgelib as F
new=[e for e in F.forge_entries('D:/AC4-ROPE/data/out/Mods/DarkTemplarSlot/DataPC_DarkTemplarSlot.forge')]
ids={e.id for e in new if e.id>>24==0x3FAE}; print('new files',len(ids)); bad=0
for f in glob.glob('D:/AC4-MAIN/game/*.forge')+glob.glob('D:/AC4-MAIN/game/dlc*/*.forge')+glob.glob('D:/AC4-MAIN/game/Mods/*/*.forge'):
    try: h={e.id for e in F.forge_entries(f)}&ids
    except Exception as x: print('unread',f,x); continue
    if h: bad+=1; print('CLASH',f,len(h))
print('clashing forges',bad)
