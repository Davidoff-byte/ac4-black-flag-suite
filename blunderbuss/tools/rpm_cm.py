# rpm_cm.py <pid>: read-only walk of ContentManager [0x2ABE4D4] package lists / holders
import ctypes,struct,sys
k=ctypes.windll.kernel32
h=k.OpenProcess(0x10|0x400,False,int(sys.argv[1]))
def rd(a,n):
    b=ctypes.create_string_buffer(n); r=ctypes.c_size_t()
    if not k.ReadProcessMemory(h,ctypes.c_void_p(a),b,n,ctypes.byref(r)): return None
    return b.raw
def u32(a): b=rd(a,4); return struct.unpack('<I',b)[0] if b else 0
def u16(a): b=rd(a,2); return struct.unpack('<H',b)[0] if b else 0
def arr(a): return [u32(u32(a)+4*i) for i in range(u16(a+6))]
def obj(hc): return u32(hc) if (u32(hc+8)&0x80000000) else 0
def hid(hc): return u32(hc+0x10)<<32|u32(hc+0xC)
cm=u32(0x2ABE4D4); print('CM',hex(cm),'vt',hex(u32(cm)))
th=cm+0x38
print('active pkg ids (+0x178):',arr(th+0x178), 'allflag',u32(0x2AC07A4)&0xff)
for lo in (0x13C,0x14C):
    L=arr(th+lo); print('list',hex(lo),'n',len(L))
    for c in L:
        pk=arr(c+56)
        for hc in pk:
            p=obj(hc)
            if not p: print('   pkg handle id',hex(hid(hc)),'not loaded'); continue
            hs=arr(p+0x10)
            act=[]
            for hh in hs:
                ho=hh
                if ho:
                    ad=u32(ho+0xC); act.append((hex(hid(ad)),'cls %08x'%u32(ho+8),'mode',u32(ho+0x10),'act',rd(ho+0x18,1)[0],'addonobj',hex(obj(ad))))
            print('   pkg',hex(hid(hc)),'ID',u32(p+8),'inst',u32(p+0xC),'holders',len(hs),'active',sum(a[5] for a in act))
            if u32(p+8)==10:
                for a in act: print('      ',a)
am=th+0x154
print('active holder list n',len(arr(am+8)))
