# verify a stores mod forge against retail: cells differ only by added shop entries + consistent renamed ids;
# carried files under retail ids are byte-identical; renamed files map back consistently.
import sys,struct
sys.path.insert(0,r"D:/Default Project/projects/assassins-creed/ac4blunderbuss/cpmod")
sys.path.insert(0,__import__("os").path.dirname(__file__))
import forgelib as F
from comp import companions
from shopg import groups
mod, retail_forge = sys.argv[1], sys.argv[2]
R={e.id:e for e in F.forge_entries(retail_forge)}
M=F.forge_entries(mod)
own=lambda v: (v>>32)==0x2B
mp={}   # new -> old
def addmap(n,o):
    if mp.setdefault(n,o)!=o: raise SystemExit('inconsistent map %x -> %x / %x'%(n,o,mp[n]))
def cmp_bytes(nb,ob,what):
    if len(nb)!=len(ob): raise SystemExit('%s: length %d vs %d'%(what,len(nb),len(ob)))
    i=0; bad=0
    while i<len(nb):
        if nb[i]!=ob[i]:
            # find a u64 window covering i with own-space id
            hit=False
            for s in range(max(0,i-7),i+1):
                if s+8<=len(nb):
                    v=struct.unpack_from('<Q',nb,s)[0]
                    if own(v):
                        addmap(v,struct.unpack_from('<Q',ob,s)[0]); i=s+8; hit=True; break
            if not hit: raise SystemExit('%s: byte %x differs, no renamed id'%(what,i))
        else: i+=1
cells=0; added=0; same=0; renamed=0
for e in M:
    if e.id==16: continue
    st=e.read()
    if e.id in R:
        o=R[e.id]
        if st==o.read(): same+=1; continue
        nd=F.Datafile(st); od=F.Datafile(o.read()); cells+=1
        ni=[c for c,_ in companions(nd.prefetch)]; oi=[c for c,_ in companions(od.prefetch)]
        assert len(ni)==len(oi), e.name
        assert len(nd.records)==len(od.records), e.name
        for a,b in zip(nd.records,od.records):
            nb=bytearray(a.body)
            for gi,cnt,items,end,page in reversed(groups(bytes(nb))):
                for p,it,ui,pr in reversed(items):
                    i8=struct.unpack_from('<Q',nb,p+2)[0]
                    if 0x30FCBB0000<=i8<0x30FCBC0000:
                        assert (it,ui) in ((0xaae329f30,0x30fcbb0130),(0xafd4f6f3,0x30fcbb0110)) and pr==1.0; del nb[p:p+36]; added+=1
                        struct.pack_into('<I',nb,gi+4,struct.unpack_from('<I',nb,gi+4)[0]-1)
            na=a.id if not own(a.id) else None
            if own(a.id): addmap(a.id,b.id)
            else: assert a.id==b.id,(e.name,hex(a.id),hex(b.id))
            cmp_bytes(bytes(nb),b.body,'%s/%s'%(e.name,a.name))
    else:
        renamed+=1
print('cells',cells,'entries added',added,'carried same id+bytes',same,'carried renamed',renamed,'ids remapped',len(mp))
# every renamed file id maps back to a retail entry
bad=[hex(n) for n,o in mp.items() if any(x.id==n for x in M) and o not in R]
print('renamed files with no retail original:',len(bad))
ok=0; byname=[0]
for e in M:
    if e.id==16 or e.id in R: continue
    if e.id not in mp:
        nm=e.name.rsplit('_',1)[0]; c=[x for x in R.values() if x.name==nm]
        assert len(c)==1,(e.name,len(c)); addmap(e.id,c[0].id); byname[0]+=1
    o=R[mp[e.id]]; nd=F.Datafile(e.read()); od=F.Datafile(o.read())
    assert len(nd.records)==len(od.records), e.name
    assert len(companions(nd.prefetch))==len(companions(od.prefetch)), e.name
    for a,b in zip(nd.records,od.records):
        if own(a.id): addmap(a.id,b.id)
        else: assert a.id==b.id
        cmp_bytes(a.body,b.body,e.name+'/'+a.name)
    ok+=1
print('renamed files checked',ok,'(by name',byname[0],')','ids remapped now',len(mp), 'one-to-one', len(set(mp.values()))==len(mp))
