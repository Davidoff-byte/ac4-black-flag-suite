import ctypes,struct,sys,re
k=ctypes.windll.kernel32
h=k.OpenProcess(0x10|0x400,False,int(sys.argv[1]))
class MBI(ctypes.Structure):
    _fields_=[('Base',ctypes.c_uint64),('AllocBase',ctypes.c_uint64),('AllocProt',ctypes.c_uint32),('a',ctypes.c_uint32),('Size',ctypes.c_uint64),('State',ctypes.c_uint32),('Protect',ctypes.c_uint32),('Type',ctypes.c_uint32),('b',ctypes.c_uint32)]
def rd(a,n):
    b=ctypes.create_string_buffer(n); r=ctypes.c_size_t()
    if not k.ReadProcessMemory(h,ctypes.c_void_p(a),b,n,ctypes.byref(r)): return None
    return b.raw
tg=[int(x,16) for x in sys.argv[2:]]
a=0x10000; m=MBI()
while a<0xFFFE0000:
    if not k.VirtualQueryEx(h,ctypes.c_void_p(a),ctypes.byref(m),ctypes.sizeof(m)): break
    if m.State==0x1000 and (m.Protect&0xEE) and not (m.Protect&0x100):
        d=rd(m.Base,m.Size)
        if d:
            for t in tg:
                for mo in re.finditer(re.escape(struct.pack('<I',t)),d):
                    if mo.start()%4==0: print(hex(t),'at',hex(m.Base+mo.start()))
    a=m.Base+m.Size
