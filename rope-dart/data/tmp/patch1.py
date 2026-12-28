s=open('rope_aim.py').read()
a="b[CNT + 4:CNT + 4] = cb; rec.body = bytes(b)   # first in the list (tested 2026-12-16; invisibility was the missing companions)\n"
assert s.count(a)==1
s=s.replace(a, a+"""import carry as CARRY   # Edward's companion files under ids of their own (grey Edward / bad smoke otherwise): see carry.py
comps, cmap = CARRY.carry(F, xc, df, 0x3FAD000000, 'RopeAim')
""")
i=s.index("# companions: the engine looks for"); j=s.index("print(out, F.write_forge(", i); k=s.index("\n", j)
s=s[:i]+"print(out, F.write_forge(out, game, [(e.id, e.cls, e.name, stored)] + comps), 'carried', len(comps), 'files,', len(cmap), 'new ids')"+s[k:]
open('rope_aim.py','w').write(s)
