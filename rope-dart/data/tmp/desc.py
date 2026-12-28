import sys,zlib; sys.path.insert(0,'D:/AC4-ROPE/tools/dom'); _a=sys.argv; sys.argv=['x']; import refl; sys.argv=_a
for n in sys.argv[1:]:
    c=zlib.crc32(n.encode()); print('==',n,'known' if c in refl.CI else 'NO CLASS INFO')
    if c not in refl.CI: continue
    try: print('  chain',[refl.nm(x) if isinstance(x,int) else x for x in refl.chain(c)])
    except Exception as e: print('  chain err',e)
    for cc in refl.chain(c)[:3]:
        for d in refl.desc(cc): print('   ',refl.nm(cc) if isinstance(cc,int) else cc, [refl.nm(v) if isinstance(v,int) and v>65535 else v for v in d])
