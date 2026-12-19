# Make AC4 Scaleform swfs renderable: replace GFx external-image tags (246: id,w,h,"0x<MapDesc id>") with
# DefineBitsLossless2 of the decoded texture. usage: swfrender.py out_dir name1 [name2 ...]
import sys,struct,io,os,zlib; sys.path.insert(0,'D:/Default Project/projects/assassins-creed/ac4blunderbuss/cpmod'); import forgelib as F
from PIL import Image
FORGES=['D:/AC4-MAP/game/DataPC_patch.forge','D:/AC4-MAP/game/DataPC_extra.forge']
out=sys.argv[1]; want=set(sys.argv[2:]); os.makedirs(out,exist_ok=True)
tex={}; descs={}; swfs={}
def dec(b):
    w,h,_,fmt=struct.unpack_from('<IIII',b,13)
    for four,bpp in ((b'DXT5',8),(b'DXT1',4)):
        n=w*h*bpp//8
        if 0<n<=len(b)-0x9E and len(b)-0x9E-n<n:
            dds=b'DDS '+struct.pack('<7I44x8I5I',124,0x1007,h,w,n,0,1,32,4,int.from_bytes(four,'little'),0,0,0,0,0,0x1000,0,0,0,0)
            im=Image.open(io.BytesIO(dds+b[len(b)-n:])); im.load(); return im.convert('RGBA')
    if fmt==0 and len(b)-0x9E>=w*h*4:
        raw=b[len(b)-w*h*4:]; im=Image.frombytes('RGBA',(w,h),raw,'raw','BGRA'); return im
for fg in FORGES:
    for e in F.forge_entries(fg):
        if e.cls!=0xAF43CA83: continue
        try: d=F.Datafile(e.read())
        except Exception: continue
        for r in d.records:
            if r.cls==0xA2B7E917 and r.id not in tex:
                try: tex[r.id]=dec(r.body)
                except Exception: pass
            elif r.cls==0x989DC6B2: descs[r.id]=r.body
        if e.name in want and e.name not in swfs:
            b=d.records[0].body; n=struct.unpack_from('<I',b,13)[0]; swfs[e.name]=b'FWS'+b[20:17+n]
def desc_img(did):
    b=descs.get(did)
    if not b: return None
    for i in range(len(b)-8):
        v=int.from_bytes(b[i:i+8],'little')
        if v in tex: return tex[v]
for name,s in swfs.items():
    dims={}; nb=s[8]>>3; rl=(5+nb*4+7)//8; p=8+rl+4; o=bytearray(s[:p]); miss=0
    while p<len(s):
        h=struct.unpack_from('<H',s,p)[0]; t=h>>6; l=h&63; q=p+2
        if l==63: l=struct.unpack_from('<I',s,q)[0]; q+=4
        body=s[q:q+l]; p=q+l
        if t==246:
            cid=struct.unpack_from('<H',body,0)[0]; nm=body[6:].split(b'\0')[0].decode()
            im=desc_img(int(nm,16))
            if im is None: miss+=1; im=Image.new('RGBA',struct.unpack_from('<HH',body,2),(255,0,255,255))
            dw,dh=struct.unpack_from('<HH',body,2); im=im.transpose(Image.FLIP_TOP_BOTTOM); w,hh=im.size; dims[cid]=(dw,dh,w,hh); px=im.tobytes('raw','RGBA'); a=bytearray()
            for i in range(0,len(px),4):
                r,g,b_,al=px[i:i+4]; a+=bytes((al,r*al//255,g*al//255,b_*al//255))
            nbody=struct.pack('<HBHH',cid,5,w,hh)+zlib.compress(bytes(a),6); t=36; body=nbody; l=len(body)
        o+=struct.pack('<HI',(t<<6)|63,l)+body
    struct.pack_into('<I',o,4,len(o)); open(os.path.join(out,name+'.swf'),'wb').write(bytes(o)); print(name,'missing',miss)
    import json; json.dump(dims,open(os.path.join(out,name+'.dims.json'),'w'))
