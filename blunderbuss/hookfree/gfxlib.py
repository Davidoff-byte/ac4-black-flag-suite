# gfxlib.py: minimal SWF/GFX tag tools for the FireData movies (blud / bludDLC). Pure byte work.
import struct
class Bits:
    def __init__(s,b,p): s.b=b; s.bit=p*8
    def u(s,n):
        v=0
        for _ in range(n): v=(v<<1)|((s.b[s.bit>>3]>>(7-(s.bit&7)))&1); s.bit+=1
        return v
    def align(s): s.bit=(s.bit+7)&~7; return s.bit>>3
def skip_rect(b,p): r=Bits(b,p); n=r.u(5); r.u(4*n); return r.align()
def skip_matrix(b,p):
    r=Bits(b,p)
    if r.u(1): n=r.u(5); r.u(2*n)
    if r.u(1): n=r.u(5); r.u(2*n)
    n=r.u(5); r.u(2*n); return r.align()
def shape_bitmap_offsets(d):
    """DefineShape(1) body: return offsets of bitmap-id u16s in its fill style array."""
    p=skip_rect(d,2); n=d[p]; p+=1
    if n==0xff: n=struct.unpack_from('<H',d,p)[0]; p+=2
    offs=[]
    for _ in range(n):
        t=d[p]; p+=1
        if t==0: p+=3
        elif t in (0x10,0x12,0x13): raise ValueError('gradient fill not handled')
        elif 0x40<=t<=0x43: offs.append(p); p=skip_matrix(d,p+2)
        else: raise ValueError('fill type %x'%t)
    return offs
def parse(g,p,end):
    out=[]
    while p<end:
        h=struct.unpack_from('<H',g,p)[0]; code=h>>6; ln=h&63; q=p+2
        if ln==63: ln=struct.unpack_from('<I',g,q)[0]; q+=4
        out.append((code,g[q:q+ln])); p=q+ln
        if code==0: break
    return out
def tag(code,d):
    if len(d)<63 and code not in (2,): return struct.pack('<H',(code<<6)|len(d))+d
    return struct.pack('<HI',(code<<6)|63,len(d))+d
def movie(body):
    i=body.find(b'UEF'); L=struct.unpack_from('<I',body,i+4)[0]; g=body[i:i+L]
    nb=g[8]>>3; p=8+(5+4*nb+7)//8+4
    return i,L,g,p
