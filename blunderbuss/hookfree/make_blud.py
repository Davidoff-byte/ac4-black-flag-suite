# make_blud.py: Black Flag's HUD icon library "blud" (FireData 0x17da5b25a, DataPC_extra) with Freedom Cry's
# IconWeaponsDLC_Shotgun symbol added (image + shape + sprite + export copied from FC's "bludDLC" 0xae5994801),
# and FC's icon texture (bludDLC_0_MapDesc 0xafa430f79) added to blud's TextureFiles.
# Inputs: local/blud.txt, local/bluddlc.txt (bbdump, retail; not committed). Output: out/hookfree/blud_body.bin
# Then: ac4outfit mergerec 17da5b25a blud_body.bin FcIcon <root> ae5994801 afa430f79 afa430f7b (PATCH_FORGE=dlc_10 forge)
import sys,struct; sys.path.insert(0,'tools'); sys.path.insert(0,'hookfree'); import gbs, gfxlib as G
def fire(fn): return [x for x in gbs.load(fn) if x['cls']==0xaf43ca83][0]['body']
B=fire('local/blud.txt'); D=fire('local/bluddlc.txt')
bi,bL,bg,bp=G.movie(B); di,dL,dg,dp=G.movie(D)
BT=G.parse(bg,bp,bL); DT=G.parse(dg,dp,dL)
# highest character id used in blud (definitions carry their id first)
ids=[struct.unpack_from('<H',d)[0] for c,d in BT if c in (2,22,32,83,39,246,1007,1008,1009) and len(d)>=2]
base=max(ids)+1; IMG,SHP,SPR=base,base+1,base+2
img=[d for c,d in DT if c==246 and struct.unpack_from('<H',d)[0]==1][0]          # image 1 = shotgun (shape 8 uses it)
shp=[d for c,d in DT if c==2 and struct.unpack_from('<H',d)[0]==8][0]
spr=[d for c,d in DT if c==39 and struct.unpack_from('<H',d)[0]==9][0]
img=struct.pack('<H',IMG)+img[2:]
shp=bytearray(struct.pack('<H',SHP)+shp[2:])
offs=G.shape_bitmap_offsets(shp); assert [struct.unpack_from('<H',shp,o)[0] for o in offs]==[0xffff,1]
struct.pack_into('<H',shp,offs[1],IMG)
inner=G.parse(spr,4,len(spr)); assert [c for c,_ in inner]==[26,1,0]
po=bytearray(inner[0][1]); assert po[0]==0x06 and struct.unpack_from('<H',po,3)[0]==8; struct.pack_into('<H',po,3,SHP)
spr=struct.pack('<HH',SPR,1)+G.tag(26,bytes(po))+G.tag(1,b'')+G.tag(0,b'')
exp=struct.pack('<HH',1,SPR)+b'IconWeaponsDLC_Shotgun\0'
add=G.tag(246,img)+G.tag(2,bytes(shp))+G.tag(39,spr)+G.tag(56,exp)
# insert before the root's trailing ShowFrame, ShowFrame, End (6 bytes)
assert bg[-6:]==bytes.fromhex('400040000000')
ng=bytearray(bg[:-6]+add+bg[-6:]); struct.pack_into('<I',ng,4,len(ng))
assert struct.unpack_from('<I',B,bi-4)[0]==bL
tail=bytearray(B[bi+bL:])
# tail: NameCRC u32, FontDescriptors n=0, TextureFiles n=1 + ref(01 00 id8), then 4 empty arrays
assert tail[4:8]==b'\0\0\0\0' and struct.unpack_from('<I',tail,8)[0]==1 and tail[12:14]==b'\x01\x00'
tail=tail[:8]+struct.pack('<I',2)+tail[12:22]+b'\x01\x00'+(0xafa430f79).to_bytes(8,'little')+tail[22:]
out=B[:bi-4]+struct.pack('<I',len(ng))+bytes(ng)+bytes(tail)
open('out/hookfree/blud_body.bin','wb').write(out)
print('blud ids up to',base-1,'-> new image',IMG,'shape',SHP,'sprite',SPR,'body',len(B),'->',len(out))
