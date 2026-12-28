# swffix.py in.xml dims.json out.xml : bitmap fill matrices from declared size to full-atlas size
import sys,json,re
x=open(sys.argv[1],encoding='utf-8').read(); dims={int(k):v for k,v in json.load(open(sys.argv[2])).items()}
pat=re.compile(r'(bitmapId="(\d+)"[^>]*>\s*)(<bitmapMatrix [^>]*?/>)',re.S)
n=0
def f(m):
    global n
    bid=int(m.group(2))
    if bid not in dims: return m.group(0)
    dw,dh,aw,ah=dims[bid]; sx,sy=dw/aw,dh/ah; t=m.group(3); n+=1
    def g(name,k,dflt=None):
        nonlocal t
        mm=re.search(name+r'="([^"]+)"',t)
        if mm: t=t.replace(mm.group(0),'%s="%r"'%(name,float(mm.group(1))*k))
    if 'scaleX=' not in t: t=t.replace('hasScale="false"','hasScale="true" scaleX="1.0" scaleY="1.0"')
    t=t.replace('hasScale="false"','hasScale="true"')
    g('scaleX',sx); g('rotateSkew0',sx); g('rotateSkew1',sy); g('scaleY',sy)
    return m.group(1)+t
x=pat.sub(f,x); open(sys.argv[3],'w',encoding='utf-8').write(x); print('fixed',n)
