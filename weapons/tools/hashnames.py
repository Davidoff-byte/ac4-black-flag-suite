import struct, os
def load(path=r"D:\AC4-RE\ac4tweaker\hashes\Hashes.hl"):
    b=open(path,'rb').read(); n=struct.unpack_from('<I',b)[0]; p=4; d={}
    for _ in range(n):
        h,l=struct.unpack_from('<IH',b,p); d.setdefault(h,b[p+6:p+6+l].decode('latin-1')); p+=6+l
    return d
