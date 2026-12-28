import sys,collections; sys.path.insert(0, r"D:/Default Project/projects/assassins-creed/ac4blunderbuss/cpmod"); import forgelib as F
sys.path.insert(0, r"D:/AC4-ROPE/tools/dom"); import refl
o=F.forge_entries('D:/AC4-ROPE/data/out/Mods/DarkTemplarSlot/DataPC_DarkTemplarSlot.forge')
s=F.forge_entries('D:/AC4-MAIN/game/Mods/DarkTemplarSlot/DataPC_DarkTemplarSlot.forge')
print('GMF same:', o[0].read()==s[0].read())
print(collections.Counter(refl.nm(x.cls) for x in o[5:]))
print([x.name for x in o[5:] if 'kel' in refl.nm(x.cls).lower()])
