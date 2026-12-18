# swf.py: list tags of the GFX movie inside a FireData record (bbdump text). Read-only.
import sys,struct; sys.path.insert(0,'../tools'); import gbs
NAMES={0:'End',1:'ShowFrame',2:'DefineShape',9:'SetBg',22:'DefineShape2',26:'PlaceObject2',28:'RemoveObject2',32:'DefineShape3',39:'DefineSprite',43:'FrameLabel',56:'ExportAssets',57:'ImportAssets',69:'FileAttributes',71:'ImportAssets2',83:'DefineShape4',1000:'GFX_ExporterInfo',1001:'GFX_FontTextureInfo',1002:'GFX_DefineExternalGradient',1003:'GFX_DefineGradientMap',1004:'GFX_DefineCompactedFont',1005:'GFX_DefineExternalSound',1006:'GFX_DefineExternalStreamSound',1007:'GFX_DefineSubImage',1008:'GFX_DefineExternalImage2',1009:'GFX_DefineExternalImage'}
def tags(b,p,end,ind=0,out=None):
    while p<end:
        h=struct.unpack_from('<H',b,p)[0]; code=h>>6; ln=h&63; p+=2
        if ln==63: ln=struct.unpack_from('<I',b,p)[0]; p+=4
        d=b[p:p+ln]; nm=NAMES.get(code,str(code))
        info=''
        if code in (2,22,32,83,39,1008,1009,1007): info='id %d'%struct.unpack_from('<H',d,0)[0]
        if code==56:
            n=struct.unpack_from('<H',d,0)[0]; q=2; ex=[]
            for _ in range(n):
                cid=struct.unpack_from('<H',d,q)[0]; e=d.index(b'\0',q+2); ex.append((cid,d[q+2:e].decode())); q=e+1
            info=str(ex)
        if code==43: info=d.split(b'\0')[0].decode()
        if code==26:
            fl=d[0]; dep=struct.unpack_from('<H',d,1)[0]; info='flags %02x depth %d'%(fl,dep)+(' char %d'%struct.unpack_from('<H',d,3)[0] if fl&2 else '')
        if code in (1008,1009): info+=' '+d.hex()
        print('  '*ind+'%06x %s len %d %s'%(p,nm,ln,info))
        if code==39: tags(b,p+4,p+ln,ind+1)
        p+=ln
        if code==0 and ind: break
o=[x for x in gbs.load(sys.argv[1]) if x['cls']==0xaf43ca83][0]
b=o['body']; i=b.find(b'UEF'); print('gfx at',i,'ver',b[i+3],'len',struct.unpack_from('<I',b,i+4)[0])
g=b[i:]; nb=g[8]>>3; rb=(5+4*nb+7)//8; p=8+rb+4
tags(g,p,struct.unpack_from('<I',b,i+4)[0])
