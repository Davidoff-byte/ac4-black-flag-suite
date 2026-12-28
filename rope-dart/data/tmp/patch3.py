s=open('rope_aim.py').read()
a="comps, cmap = CARRY.carry(F, xc, df, 0x3FAD000000, 'RopeAim')\n"
b="""if os.environ.get('NOPREFETCH'):   # test 2026-12-27: list no companions at all, carry nothing (retail files by their own ids)
    lst, at = CARRY.companions(df.prefetch); df.prefetch = df.prefetch[:at] + struct.pack('<H', 0); comps, cmap = [], {}
else:
    comps, cmap = CARRY.carry(F, xc, df, 0x3FAD000000, 'RopeAim')
"""
assert s.count(a)==1; open('rope_aim.py','w').write(s.replace(a,b))
