# every pack in MAIN that carries one of the menu records we touch
import sys, glob; sys.path.insert(0, 'D:/Default Project/projects/assassins-creed/ac4blunderbuss/cpmod')
import forgelib as F
for f in sorted(glob.glob('D:/AC4-MAIN/game/Mods/*/*.forge')):
    h = [(e.name, hex(e.id)) for e in F.forge_entries(f) if e.id in (0x142652938, 0x1024a8dca, 0x3EA0C1D001, 0x3EA0C1D002)]
    if h: print(f, h)
