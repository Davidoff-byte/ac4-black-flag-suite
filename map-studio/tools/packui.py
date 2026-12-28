# usage: packui.py <entry name in DataPC_patch.forge> <new swf (FWS)> <mod name> <game dir>
import sys,struct,os; sys.path.insert(0,'D:/Default Project/projects/assassins-creed/ac4blunderbuss/cpmod'); import forgelib as F
name,swfp,mod,game=sys.argv[1:5]
e=next(e for e in F.forge_entries(os.path.join(game,'DataPC_patch.forge')) if e.name==name)
d=F.Datafile(e.read()); r=d.records[0]; b=r.body
assert b[17:20]==b'UEF'; old=struct.unpack_from('<I',b,13)[0]; assert struct.unpack_from('<I',b,21)[0]==old
swf=open(swfp,'rb').read(); assert swf[:3]==b'FWS'; n=struct.unpack_from('<I',swf,4)[0]; assert n==len(swf)
r.body=b[:13]+struct.pack('<I',n)+b'UEF'+swf[3:]+b[17+old:]
st=d.serialize(); assert F.Datafile(st).records[0].body==r.body
p=os.path.join(game,'Mods',mod,'DataPC_%s.forge'%mod); F.write_forge(p,game,[(e.id,e.cls,e.name,st)])
print('wrote',p,os.path.getsize(p),'entry %X'%e.id,'swf',old,'->',n)
