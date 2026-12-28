# rpm.py <pid> : read-only peek of AC4 globals with ReadProcessMemory (no injection)
import ctypes,struct,sys
k=ctypes.windll.kernel32
h=k.OpenProcess(0x10|0x400,False,int(sys.argv[1]))
def rd(a,n):
    b=ctypes.create_string_buffer(n); r=ctypes.c_size_t()
    if not k.ReadProcessMemory(h,ctypes.c_void_p(a),b,n,ctypes.byref(r)): return None
    return b.raw
def u32(a): b=rd(a,4); return struct.unpack('<I',b)[0] if b else None
g=u32(0x2ABE4D4); print('cfg',hex(g))
for off in range(0x218,0x240,4): print(hex(off),hex(u32(g+off)))
