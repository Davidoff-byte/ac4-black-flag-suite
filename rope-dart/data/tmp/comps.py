import sys,struct,collections; sys.path.insert(0, r"D:/Default Project/projects/assassins-creed/ac4blunderbuss/cpmod"); import forgelib as F
sys.argv=['x']; sys.path.insert(0, r"D:/AC4-ROPE/tools/dom"); import refl
g='D:/AC4-ROPE/game'; xc=F.forge_entries(g+'/DataPC_extra_chr.forge'); byid={x.id:x for x in xc}
e=byid[next(x.id for x in xc if x.name=='CHR_P_EdwardKenway_Default')]
def comps(pf):
    if not pf: return []
    w=lambda o: struct.unpack_from('<H',pf,o)[0]; o=2
    for _ in range(w(0)): o+=2+w(o)*9
    n=w(o); o+=2; out=[]
    for _ in range(n): out.append(struct.unpack_from('<Q',pf,o)[0]); o+=11+2*w(o+9)
    return out
ed=F.Datafile(e.read()); ids=comps(ed.prefetch)
cnt=collections.Counter()
for i in ids:
    x=byid[i]
    try: d=F.Datafile(x.read()); n=len(d.records); first=d.records[0].id==i; nested=len(comps(d.prefetch)); cls=[refl.nm(r.cls) for r in d.records[:3]]
    except Exception as ex: n=first=nested=cls='?'
    cnt[refl.nm(x.cls)]+=1
    print(hex(i), refl.nm(x.cls), x.name[:40], 'recs',n,'first',first,'nested',nested, cls)
print(cnt)
