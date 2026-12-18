import pefile, struct, sys
EXE=r"D:\SteamLibrary\steamapps\common\Assassin's Creed IV Black Flag\AC4BFSP.exe"
pe=pefile.PE(EXE, fast_load=True); img=pe.get_memory_mapped_image(); B=0x400000
u32=lambda va: struct.unpack_from('<I',img,va-B)[0]
def cstr(va):
    o=va-B; return img[o:img.index(b'\0',o)].decode('latin1')
H={}
d=open(r'D:\AC4-RE\ac4tweaker\hashes\Hashes.hl','rb').read()
n=struct.unpack_from('<I',d,0)[0]; p=4
while p<len(d):
    c,l=struct.unpack_from('<IH',d,p); p+=6; H.setdefault(c,d[p:p+l].decode('latin1')); p+=l
T="Bool Char S8 U8 S16 U16 S32 U32 S64 U64 Float Vec2 Vec3 Vec4 Quat Mat33 Mat44 ObjectID Handle Object ObjectPtr BaseObjectPtr BaseObject StaticArray BigArray Enum String LString Reference SmallArray SloppyHandle".split()
tn=lambda c: T[c] if c<len(T) else hex(c)
import os,pickle
if os.path.exists('ci.pkl'): cm=pickle.load(open('ci.pkl','rb'))
else:
    cm={}
    lo,hi=0x2600000,0x2C00000
    for va in range(lo,hi,4):
        try:
            if u32(va+0x2C)!=0x7fff7fff: continue
            tab=u32(va); nm=u32(va+0xC)
            if not (0x1E00000<=nm<0x2800000): continue
            s=cstr(nm)
            if s and s.isprintable() and len(s)<90: cm.setdefault(s,va)
        except Exception: pass
    pickle.dump(cm,open('ci.pkl','wb'))
if sys.argv[1]=='-g':
    import re as _r; pat=_r.compile(sys.argv[2],_r.I)
    print(' | '.join(f"{k} {u32(v+0x18):#x}" for k,v in sorted(cm.items()) if pat.search(k))); sys.exit()
for name in sys.argv[1:]:
    ci=cm.get(name)
    if ci is None: print('?? ',name); continue
    tab=u32(ci); k=struct.unpack_from('<H',img,ci+0x54-B)[0]
    base=u32(ci+0x10)
    print(f"== {cstr(u32(ci+0xC))} ci {ci:#x} size {u32(ci+0x18):#x} base {H.get(base,hex(base))} n {k}")
    for i in range(k):
        e=tab+0x20*i; crc=u32(e+4); cid=u32(e+8); t=u32(e+0xC); off=u32(e+0x10)>>18
        c=(t>>16)&0x3F; el=(t>>23)&0x3F
        ty=tn(c)+('<'+tn(el)+'>' if c in (23,24,29) else '')
        print(f"  +{off:#05x} {ty:<16} {H.get(crc,'%08X'%crc)}"+(f" cls={H.get(cid,hex(cid))}" if cid else ''))
