# BasicMath function table: names whose crc is in the exe table at 0x2782580
import sys,zlib,re,struct; sys.path.insert(0,'D:/AC4-ROPE/tools/dom'); sys.argv=['x']; import refl
b=open('D:/AC4-ROPE/game/AC4BFSP.exe','rb').read()
off=0x2782580-refl.base; blk=bytes(refl.img[off-0x3000:off+0x6000]); ids={struct.unpack_from('<I',blk,i)[0] for i in range(0,len(blk)-3,4)}
hits=sorted(n if isinstance(n,str) else str(n) for h,n in refl.NM.items() if h in ids and h>65535)
print(len(hits)); print([h for h in hits if re.search('Vec|Quat|Matrix|Float|Rot|Cross|Dot|Cam|Rand|Sin|Cos',h)][:120])
