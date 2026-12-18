# Static reflection dumper over AC4BFSP.exe (1.08): class-info by crc -> descriptors.
import struct,zlib,sys,pickle,os
EXE=r"D:/AC4-MAIN/game/AC4BFSP.exe"
HL=r"D:/AC4-RE/ac4tweaker/hashes/Hashes.hl"
d=open(EXE,"rb").read()
pe=struct.unpack_from("<I",d,0x3c)[0]
nsec=struct.unpack_from("<H",d,pe+6)[0]; opt=struct.unpack_from("<H",d,pe+20)[0]
base=struct.unpack_from("<I",d,pe+24+28)[0]
secs=[]
for i in range(nsec):
    o=pe+24+opt+i*40
    vs,va,rs,ro=struct.unpack_from("<IIII",d,o+8)
    secs.append((base+va,vs,ro,rs))
img=bytearray(max(va+vs for va,vs,_,_ in secs)-base)
for va,vs,ro,rs in secs: img[va-base:va-base+min(vs,rs)]=d[ro:ro+min(vs,rs)]
def u32(a): return struct.unpack_from("<I",img,a-base)[0]
def u16(a): return struct.unpack_from("<H",img,a-base)[0]
def cstr(a):
    o=a-base
    if o<0 or o>=len(img): return None
    e=img.find(b"\0",o,o+200)
    return bytes(img[o:e]) if e>0 else None
def names():
    cache=os.path.join(os.path.dirname(os.path.abspath(__file__)),"..","local","hl.pkl")
    if os.path.exists(cache): return pickle.load(open(cache,"rb"))
    b=open(HL,"rb").read(); n=struct.unpack_from("<I",b,0)[0]; p=4; m={}
    for _ in range(n):
        h,l=struct.unpack_from("<IH",b,p); m.setdefault(h,b[p+6:p+6+l].decode("latin1")); p+=6+l
    pickle.dump(m,open(cache,"wb")); return m
NM=names()
def nm(h): return NM.get(h,"%08x"%h)
# index class-infos: name ptr at ci+0x0C, parent crc +0x10, crc +0x14
CI={}
for o in range(0,len(img)-0x60,4):
    c=struct.unpack_from("<I",img,o+0x14)[0]
    if c==0 or c not in NM: continue
    p=struct.unpack_from("<I",img,o+0x0C)[0]
    s=cstr(p) if base<=p<base+len(img) else None
    if s and (zlib.crc32(s)&0xffffffff)==c: CI.setdefault(c,base+o)
TYPES="Bool Char S8 U8 S16 U16 S32 U32 S64 U64 Float Vec2 Vec3 Vec4 Quat Mat33 Mat44 ObjectID Handle Object ObjectPtr BaseObjectPtr BaseObject StaticArray BigArray Enum String LString Reference SmallArray SloppyHandle".split()
def desc(c):
    ci=CI[c]; t=u32(ci); n=u16(ci+0x54) if t else 0; out=[]
    for i in range(n):
        a=t+i*0x20
        fl,nc,cl,ty,of=struct.unpack_from("<IIIII",img,a-base)
        out.append(dict(flags=fl,name=nm(nc),crc=nc,cls=cl,raw=ty,type=(ty>>16)&0x3f,elem=(ty>>23)&0x3f,cnt=ty&0xffff,off=of>>18,ser=bool(fl&0x02000000)))
    return out
def parent(c): return u32(CI[c]+0x10)
def chain(c):
    r=[]
    while c in CI:
        r.append(c); p=parent(c)
        if p==c or p==0: break
        c=p
    return r[::-1]
if __name__=="__main__":
    pickle.dump(CI,open(os.path.join(os.path.dirname(os.path.abspath(__file__)),"..","local","ci.pkl"),"wb"))
    print(len(CI),"class-infos")
    for a in sys.argv[1:]:
        c=int(a,16)
        for k in chain(c):
            print("== %s %08x ci=%x size=%x"%(nm(k),k,CI[k],u32(CI[k]+0x18)))
            for i,x in enumerate(desc(k)):
                tn=TYPES[x['type']] if x['type']<len(TYPES) else x['type']
                en=TYPES[x['elem']] if x['type'] in (23,24,29) else ""
                print("  %2d %s +0x%03x %s%s %s cls=%s cnt=%d raw=%08x"%(i,"S" if x['ser'] else "-",x['off'],tn,("<"+en+">") if en else "",x['name'],nm(x['cls']) if x['cls'] else "",x['cnt'],x['raw']))
