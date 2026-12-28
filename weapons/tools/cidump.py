# cidump.py <classinfo_va>...  reflection descriptors from AC4BFSP.exe (adapted from ac4tweaker/scripts/cidump.py)
import pefile, struct, sys
sys.path.insert(0, r'D:\AC4-WEAPONS\tools'); import hashnames
pe=pefile.PE(r"D:\SteamLibrary\steamapps\common\Assassin's Creed IV Black Flag\AC4BFSP.exe", fast_load=True)
img=pe.get_memory_mapped_image(); B=0x400000; H=hashnames.load()
u32=lambda va: struct.unpack_from('<I',img,va-B)[0]
def cstr(va):
    o=va-B; e=img.index(b'\0',o); return img[o:e].decode('latin1')
T="Bool Char S8 U8 S16 U16 S32 U32 S64 U64 Float Vec2 Vec3 Vec4 Quat Mat33 Mat44 ObjectID Handle Object ObjectPtr BaseObjectPtr BaseObject StaticArray BigArray Enum String LString Reference SmallArray SloppyHandle".split()
tn=lambda c: T[c] if c<len(T) else hex(c)
for a in sys.argv[1:]:
    ci=int(a,16); tab=u32(ci); n=struct.unpack_from('<H',img,ci+0x54-B)[0]
    try: name=cstr(u32(ci+0xC))
    except Exception: name='?'
    print(f"== {name} ci {ci:#x} size {u32(ci+0x18):#x} base {H.get(u32(ci+0x10),hex(u32(ci+0x10)))} n {n}")
    for i in range(n):
        d=tab+0x20*i; fl=u32(d); crc=u32(d+4); cid=u32(d+8); t=u32(d+0xC); off=u32(d+0x10)>>18
        c=(t>>16)&0x3F; e=(t>>23)&0x3F
        print(f"  +{off:#05x} {tn(c)+('<'+tn(e)+'>' if c in (23,24,29) else ''):<20} {H.get(crc,hex(crc))}" + (f"  cls={H.get(cid,hex(cid))}" if cid else ''))
