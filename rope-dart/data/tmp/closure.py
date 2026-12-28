import sys,struct,glob,os; sys.path.insert(0, r"D:/Default Project/projects/assassins-creed/ac4blunderbuss/cpmod"); import forgelib as F
g='D:/AC4-ROPE/game'; xc=F.forge_entries(g+'/DataPC_extra_chr.forge'); byid={x.id:x for x in xc}
def comps(pf):
    if not pf: return []
    w=lambda o: struct.unpack_from('<H',pf,o)[0]; o=2
    for _ in range(w(0)): o+=2+w(o)*9
    n=w(o); o+=2; out=[]
    for _ in range(n): out.append(struct.unpack_from('<Q',pf,o)[0]); o+=11+2*w(o+9)
    return out
ed=next(x for x in xc if x.name=='CHR_P_EdwardKenway_Default')
top=comps(F.Datafile(ed.read()).prefetch); seen=set(); todo=list(top); missing=set()
while todo:
    i=todo.pop()
    if i in seen: continue
    if i not in byid: missing.add(i); continue
    seen.add(i)
    try: todo+=comps(F.Datafile(byid[i].read()).prefetch)
    except Exception: pass
print('top',len(top),'closure in extra_chr',len(seen),'extra beyond top',len(seen-set(top)),'missing',len(missing))
# where are the missing?
if missing:
    for f in glob.glob(g+'/*.forge'):
        es={x.id:x for x in F.forge_entries(f)}
        hit=[i for i in missing if i in es]
        if hit: print(os.path.basename(f), len(hit))
