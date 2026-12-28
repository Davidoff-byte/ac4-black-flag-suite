import sys,glob; sys.path.insert(0,r"D:\Default Project\projects\assassins-creed\ac4blunderbuss\cpmod"); import forgelib as F
ids={e.id for e in F.forge_entries(r"D:\AC4-STEALTH\game\Mods\NoTailFail\DataPC_NoTailFail.forge")}-{16}
fs=glob.glob(r"D:\AC4-MAIN\game\Mods\**\*.forge",recursive=True); print(len(fs),"packs in main,",len(ids),"mission ids")
for f in fs:
    e={x.id for x in F.forge_entries(f)}
    if 0x800 in e: print("bootstrap:",f)
    if e&ids: print("CLASH",f,len(e&ids))
