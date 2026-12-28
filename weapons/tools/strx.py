# strx.py exe word... : VA of each exact C string and VAs of dwords pointing at it, with 8 dwords around each pointer
import pefile,struct,sys
exe=sys.argv[1]; pe=pefile.PE(exe,fast_load=True); img=pe.get_memory_mapped_image(); B=pe.OPTIONAL_HEADER.ImageBase
def cstr(va):
    o=va-B
    if not(0<=o<len(img)): return None
    e=img.find(b'\0',o,o+80); 
    if e<0: return None
    s=img[o:e]
    return s.decode('latin1') if s and all(32<=c<127 for c in s) else None
for w in sys.argv[2:]:
    p=0
    while True:
        p=img.find(b'\0'+w.encode()+b'\0',p+1)
        if p<0: break
        va=p+1+B; print(f"{w!r} @ {va:#x}")
        q=0; pk=struct.pack('<I',va)
        while True:
            q=img.find(pk,q+1)
            if q<0: break
            print(f"   ptr @ {q+B:#x}:", ' '.join(f"{struct.unpack_from('<I',img,q+4*k)[0]:#x}"+(f'({cstr(struct.unpack_from("<I",img,q+4*k)[0])})' if cstr(struct.unpack_from('<I',img,q+4*k)[0]) else '') for k in range(-4,6)))
