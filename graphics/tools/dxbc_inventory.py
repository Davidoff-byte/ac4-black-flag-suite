import sys,struct,re,json,hashlib,collections
d=open(sys.argv[1],'rb').read()
IB=0x400000
# map file offset->VA via PE sections
pe=struct.unpack_from('<I',d,0x3c)[0]; ns=struct.unpack_from('<H',d,pe+6)[0]; osz=struct.unpack_from('<H',d,pe+20)[0]
secs=[]; so=pe+24+osz
for i in range(ns):
    va,vs,ro,rs=struct.unpack_from('<IIII',d,so+40*i+8)[0:1]+struct.unpack_from('<III',d,so+40*i+12)
    vsz=struct.unpack_from('<I',d,so+40*i+8)[0]; va=struct.unpack_from('<I',d,so+40*i+12)[0]; rs=struct.unpack_from('<I',d,so+40*i+16)[0]; ro=struct.unpack_from('<I',d,so+40*i+20)[0]
    secs.append((ro,rs,va))
def f2va(o):
    for ro,rs,va in secs:
        if ro<=o<ro+rs: return IB+va+o-ro
def cstr(b,o): e=b.index(b'\0',o); return b[o:e].decode('latin1')
out=[]
T={0:'PS',1:'VS',2:'GS',3:'HS',4:'DS',5:'CS'}
for m in re.finditer(rb'DXBC',d):
    o=m.start(); size=struct.unpack_from('<I',d,o+24)[0]; blob=d[o:o+size]
    n=struct.unpack_from('<I',blob,28); n=n[0]
    ent={'va':hex(f2va(o)),'size':size,'md5':hashlib.md5(blob).hexdigest()[:12],'cbs':{},'res':[]}
    for i in range(n):
        co=struct.unpack_from('<I',blob,32+4*i)[0]; tag=blob[co:co+4]; cl=struct.unpack_from('<I',blob,co+4)[0]; c=blob[co+8:co+8+cl]
        if tag in (b'SHDR',b'SHEX'):
            ver=struct.unpack_from('<I',c,0)[0]; ent['type']=T.get(ver>>16,'?')+'_%d_%d'%((ver>>4)&15,ver&15); ent['ninstr_dw']=struct.unpack_from('<I',c,4)[0]
        if tag==b'RDEF':
            ncb,cbo,nrb,rbo=struct.unpack_from('<IIII',c,0)
            for j in range(nrb):
                no,typ,rt,dim,cnt,bp,bc,fl=struct.unpack_from('<8I',c,rbo+32*j)
                ent['res'].append((cstr(c,no),typ,bp))
            for j in range(ncb):
                no,nv,vo,sz,fl,ty=struct.unpack_from('<6I',c,cbo+24*j)
                vs=[]
                for k in range(nv):
                    major=(struct.unpack_from('<I',c,16)[0]>>8)&0xff
                    vno,so_,vsz,vfl,vt,dv=struct.unpack_from('<6I',c,vo+(40 if major>=5 else 24)*k)
                    vs.append((cstr(c,vno),so_,vsz,bool(vfl&2)))
                ent['cbs'][cstr(c,no)]=vs
    out.append(ent)
json.dump(out,open('shaders.json','w'),indent=0)
print(len(out))
