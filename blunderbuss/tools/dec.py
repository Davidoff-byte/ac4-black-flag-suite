import refl,order,struct,sys
SZ={0:1,1:1,2:1,3:1,4:2,5:2,6:4,7:4,8:8,9:8,0x19:4}
FMT={0:'<B',1:'<b',2:'<b',3:'<B',4:'<h',5:'<H',6:'<i',7:'<I',8:'<q',9:'<Q',0x19:'<I'}
_ord={}
TRACE=False
def fields(c):
    if c not in _ord:
        out=[]
        for k in refl.chain(c):
            d=refl.desc(k); o=order.order(k)
            if o is None: o=list(range(len(d)))
            out+= [d[i] for i in o if d[i]['ser']]
        _ord[c]=out
    return _ord[c]
class R:
    def __init__(s,b,p=0): s.b=b; s.p=p
    def take(s,n):
        if s.p+n>len(s.b): raise ValueError("truncated at %x"%s.p)
        v=s.b[s.p:s.p+n]; s.p+=n; return v
    def u(s,f): return struct.unpack(f,s.take(struct.calcsize(f)))[0]
def val(r,ty,cls,elem=None,cnt=0,depth=0):
    if ty in FMT: return r.u(FMT[ty])
    if ty==0xA: return round(r.u('<f'),5)
    if ty in (0xB,0xC,0xD,0xE): n={0xB:2,0xC:3,0xD:4,0xE:4}[ty]; return tuple(round(x,5) for x in struct.unpack('<%df'%n,r.take(4*n)))
    if ty==0xF: return struct.unpack('<9f',r.take(36))
    if ty==0x10: return tuple(round(x,4) for x in struct.unpack('<16f',r.take(64)))
    if ty==0x11: return ('id',hex(r.u('<Q')))
    if ty==0x12: t=r.u('<B'); return ('handle',t,hex(r.u('<Q')))
    if ty in (0x13,0x16):
        c1=struct.unpack_from('<I',r.b,r.p+9)[0] if r.p+13<=len(r.b) else 0
        c0=struct.unpack_from('<I',r.b,r.p+8)[0] if r.p+12<=len(r.b) else 0
        if c1 in refl.CI and c0 not in refl.CI: r.u('<B')
        i=r.u('<Q'); c=r.u('<I'); return obj(r,c,i,depth+1)
    if ty in (0x14,0x15):
        t=r.u('<B')
        if t==3: return None
        if t in (0,4):
            c1=struct.unpack_from('<I',r.b,r.p+9)[0] if r.p+13<=len(r.b) else 0
            c0=struct.unpack_from('<I',r.b,r.p+8)[0] if r.p+12<=len(r.b) else 0
            if c1 in refl.CI and c0 not in refl.CI: r.u('<B')
            i=r.u('<Q'); c=r.u('<I'); return obj(r,c,i,depth+1)
        if t==1: return ('ext',hex(r.u('<Q')))
        if t==2: return ('ref2',hex(r.u('<Q')))   # 2026-12-15: u64 id only (seen in ActionKit.InitialAction)
        raise ValueError("ptr tag %d at %x"%(t,r.p-1))
    if ty==0x1C:
        t=r.u('<B')
        if t==0:
            c1=struct.unpack_from('<I',r.b,r.p+9)[0] if r.p+13<=len(r.b) else 0
            c0=struct.unpack_from('<I',r.b,r.p+8)[0] if r.p+12<=len(r.b) else 0
            if c1 in refl.CI and c0 not in refl.CI: r.u('<B')
            i=r.u('<Q'); c=r.u('<I'); return obj(r,c,i,depth+1)
        f=r.u('<B'); return ('ref',t,hex(r.u('<Q')))
    if ty==0x1A: n=r.u('<I'); return r.take(n).decode('latin1')
    if ty==0x1B:
        n=r.u('<I')
        if n==0: return ''
        s=r.take(2*n).decode('utf-16le'); r.take(2); return s
    if ty in (0x17,0x18,0x1D):
        n=cnt if (ty==0x17 and cnt) else r.u('<I')
        if n>100000: raise ValueError("count %d at %x"%(n,r.p))
        return [val(r,elem,cls,'inarray',0,depth) for _ in range(n)]
    raise ValueError("type %x unsupported at %x"%(ty,r.p))
def obj(r,c,i=None,depth=0):
    if c not in refl.CI: raise ValueError("unknown class %08x at %x"%(c,r.p))
    out={'_class':refl.nm(c),'_id':hex(i) if i else None}
    if c==0xcfd66aad:  # AnimTrackLinearFloat custom stream (UNVERIFIED shape: u32 n, 8 bytes, 2n+1 floats)
        n=r.u('<I'); hdr=r.take(4).hex(); out['raw']=(n,hdr,[round(x,4) for x in struct.unpack('<%df'%n,r.take(4*n))]); return out
    for f in fields(c):
        start=r.p
        try:
            out[f['name']]=val(r,f['type'],f['cls'],f['elem'],f['cnt'],depth)
            if TRACE: print("  "*depth+"%x-%x %s.%s = %s"%(start,r.p,refl.nm(c),f['name'],str(out[f['name']])[:60]))
        except ValueError as e: raise ValueError("%s.%s @%x: %s"%(refl.nm(c),f['name'],start,e))
    if c==0xae025d1e:  # FXProperty: custom DynamicProperties tail (UNVERIFIED shape: u32 n, n x 20 bytes)
        n=r.u('<I'); out['dyn']=[(refl.nm(struct.unpack_from('<I',e)[0]),e[4:].hex()) for e in [r.take(20) for _ in range(n)]]
    return out
def decode(o):
    r=R(o['body'],13); v=obj(r,o['cls'],o['id'])
    return v, len(o['body'])-r.p
def show(v,ind=0,out=sys.stdout):
    pad="  "*ind
    if isinstance(v,dict):
        print(pad+"<%s %s>"%(v['_class'],v['_id'] or ''),file=out)
        for k,x in v.items():
            if k.startswith('_'): continue
            if isinstance(x,(dict,list)) and x and not (isinstance(x,list) and all(not isinstance(e,(dict,list)) for e in x)):
                print(pad+"  "+k+":",file=out); show(x,ind+2,out)
            else: print(pad+"  %s = %s"%(k,x),file=out)
    elif isinstance(v,list):
        for e in v: show(e,ind,out)
    else: print(pad+str(v),file=out)
if __name__=="__main__":
    import gbs
    objs=gbs.load()
    for o in objs:
        if any(s==o['name'] for s in sys.argv[1:]):
            print("==",o['name'],hex(o['id']),refl.nm(o['cls']),len(o['body']))
            try:
                v,rem=decode(o); show(v); print("REMAINING",rem)
            except ValueError as e: print("ERR",e)
