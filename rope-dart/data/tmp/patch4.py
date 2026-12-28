p='D:/AC4-ROPE/data/rope_aim.py'; s=open(p).read()
a=s.index("fa = next(a for a, ee, LL in specs"); e=s.index("link(pin(fb, 'SpawnedEntity'), var(LAST)); link(port(fb, 'Out'), port(setf, 'In'))"); e=s.index('\n',e)+1
blk=s[a:e]
new="if os.environ.get('FALLBACK'):\n"+''.join('    '+l+'\n' for l in blk.rstrip('\n').split('\n'))+"""else:   # krys (2026-12-13, again 2026-12-27): the rope top must attach to something. No hit = no rope.
    # The last rope is already removed here, and removing an empty entity stalls the flow, so FIRED goes back to 0.
    miss = bm('Add_Float', [(10, 0.0), (10, 0.0), (10, 0.0)], 'rope: nothing hit')
    for p in srcs: link(p, port(miss, 'In'))
    link(pin(miss, 'ArgumentData', 2), var(FIRED)); link(port(miss, 'Out'), port(pad, 'In'))
"""
open(p,'w').write(s[:a]+new+s[e:])
