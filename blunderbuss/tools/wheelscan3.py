# wheelscan.py <pid>: read-only. Find UIWheelItem* objects by vtable, then pointer arrays that hold them.
import ctypes,struct,sys
k=ctypes.windll.kernel32
h=k.OpenProcess(0x10|0x400,False,int(sys.argv[1]))
class MBI(ctypes.Structure):
    _fields_=[('Base',ctypes.c_uint64),('AllocBase',ctypes.c_uint64),('AllocProt',ctypes.c_uint32),('a',ctypes.c_uint32),('Size',ctypes.c_uint64),('State',ctypes.c_uint32),('Protect',ctypes.c_uint32),('Type',ctypes.c_uint32),('b',ctypes.c_uint32)]
def rd(a,n):
    b=ctypes.create_string_buffer(n); r=ctypes.c_size_t()
    if not k.ReadProcessMemory(h,ctypes.c_void_p(a),b,n,ctypes.byref(r)): return None
    return b.raw
regs=[]; a=0x10000; m=MBI()
while a<0xFFFE0000:
    if not k.VirtualQueryEx(h,ctypes.c_void_p(a),ctypes.byref(m),ctypes.sizeof(m)): break
    if m.State==0x1000 and (m.Protect&0x04) and not (m.Protect&0x100): regs.append((m.Base,m.Size))
    a=m.Base+m.Size
VT={0x026C7778:'T',0x026E4BB0:'W',0x026B1B00:'B',0x026A2DA0:'A',0x026C0B58:'C'}
import re
# discover other UIWheelItem vtables: weapon items etc via arg list
for v in sys.argv[2:]: VT[int(v,16)]='vt'+v
items={}
mem={}
for b,s in regs:
    d=rd(b,s)
    if not d: continue
    mem[b]=d
    for vt,nm in VT.items():
        pat=struct.pack('<I',vt)
        for mo in re.finditer(re.escape(pat),d):
            o=mo.start()
            if o%4: continue
            items[b+o]=(nm,struct.unpack_from('<i',d,o+0x48)[0] if o+0x4C<=len(d) else None, struct.unpack_from('<I',d,o+0x10)[0])
print('items',len(items))
# arrays: look for consecutive pointers to items
ptrs={}
for b,d in mem.items():
    for o in range(0,len(d)-4,4):
        v=struct.unpack_from('<I',d,o)[0]
        if v in items: ptrs.setdefault(b+o,v)

refs={}
for a,p in ptrs.items(): refs.setdefault(p,[]).append(a)
for p,(nm,v,ic) in sorted(items.items(), key=lambda x:(x[1][0],x[1][1])):
    if nm in 'TWB': print(nm,v,hex(p),'icon',hex(ic),'refs',[hex(x) for x in refs.get(p,[])])
