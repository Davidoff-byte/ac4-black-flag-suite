# rpm_ess.py <pid> : read-only: list ESS InventoryItemList ids, report FC shotgun ids
import ctypes,struct,sys
k=ctypes.windll.kernel32
h=k.OpenProcess(0x10|0x400,False,int(sys.argv[1]))
def rd(a,n):
    b=ctypes.create_string_buffer(n); r=ctypes.c_size_t()
    if not k.ReadProcessMemory(h,ctypes.c_void_p(a),b,n,ctypes.byref(r)): return None
    return b.raw
def u32(a): b=rd(a,4); return struct.unpack('<I',b)[0] if b else 0
def u16(a): b=rd(a,2); return struct.unpack('<H',b)[0] if b else 0
def hcid(hc): return (u32(hc+0x10)<<32)|u32(hc+0xC) if hc else 0
ess=u32(0x4E3C820); print('ESS',hex(ess),'vt',hex(u32(ess)))
want={0x93b4825aa:'Shotgun_01',0x9cd43c149:'Shotgun_02',0x9cd43c141:'Shotgun_03',0x9cd43c145:'Shotgun_04',0xaae329f30:'bullet',0x9cd43c13c:'Machete_01',0x76816FFF9:'SW_Machete'}
for base in range(0x3C,0xC0,4):
    arr=u32(ess+base); n=u16(ess+base+6)
    if not arr or n==0 or n>5000: continue
    ids=[hcid(u32(arr+4*i)) for i in range(n)]
    hits=[want[i] for i in ids if i in want]
    if any(ids): print(hex(base),'n',n,'first',[hex(x) for x in ids[:3]],'hits',hits)
