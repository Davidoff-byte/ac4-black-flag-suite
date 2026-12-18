# findci.py Name... -> classinfo VAs where [ci+0x14]==crc32(name) and [ci+0xC] -> "Name"
import pefile, struct, sys, zlib
pe=pefile.PE(r"D:\SteamLibrary\steamapps\common\Assassin's Creed IV Black Flag\AC4BFSP.exe", fast_load=True)
img=pe.get_memory_mapped_image(); B=0x400000
for name in sys.argv[1:]:
    crc=struct.pack('<I',zlib.crc32(name.encode())); p=0; hits=[]
    while True:
        p=img.find(crc,p+1)
        if p<0: break
        ci=p-0x14
        try:
            np_=struct.unpack_from('<I',img,ci+0xC)[0]-B
            if 0<np_<len(img) and img[np_:np_+len(name)+1]==name.encode()+b'\0': hits.append(hex(ci+B))
        except Exception: pass
    print(name, hits)
