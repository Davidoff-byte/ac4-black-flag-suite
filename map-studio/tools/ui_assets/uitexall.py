import sys,struct,io,os; sys.path.insert(0,'D:/Default Project/projects/assassins-creed/ac4blunderbuss/cpmod'); import forgelib as F
from PIL import Image
out='D:/AC4-MAP/uiref/texall'; os.makedirs(out,exist_ok=True); seen=set()
for forge in ['D:/AC4-MAP/game/DataPC_patch.forge','D:/AC4-MAP/game/DataPC_extra.forge']:
  for e in F.forge_entries(forge):
    if e.cls!=0xAF43CA83: continue
    try: d=F.Datafile(e.read())
    except Exception: continue
    for r in d.records:
        if r.cls!=0xA2B7E917 or r.name in seen: continue
        seen.add(r.name); b=r.body; w,h,_,fmt=struct.unpack_from('<IIII',b,13)
        for four,bpp in ((b'DXT5',8),(b'DXT1',4)):
            n=w*h*bpp//8
            if 0<n<=len(b)-0x9E and len(b)-0x9E-n < n:
                dds=b'DDS '+struct.pack('<7I44x8I5I',124,0x1007,h,w,n,0,1,32,4,int.from_bytes(four,'little'),0,0,0,0,0,0x1000,0,0,0,0)
                try: im=Image.open(io.BytesIO(dds+b[len(b)-n:])); im.load(); im.save(os.path.join(out,r.name+'.png')); print(e.name,r.name,w,h,fmt,four.decode()); break
                except Exception as ex: pass
        else: print('?',e.name,r.name,w,h,fmt,len(b))
