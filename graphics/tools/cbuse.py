# Which float4 rows of a named cbuffer are actually read, across every shader that declares it.
# usage: cbuse.py <cbuffer name> [max shaders]
import sys,json,re,os,collections
sys.path.insert(0,os.path.dirname(__file__))
from dxbc_dis import dis
name=sys.argv[1]; lim=int(sys.argv[2]) if len(sys.argv)>2 else 9999
d=json.load(open(os.path.join(os.path.dirname(__file__),'..','data','shaders.json')))
rows=collections.Counter(); n=0; ex={}
for s in d:
    if name not in s['cbs']: continue
    t=dis(int(s['va'],16)); m=re.search(r'// %s\s+cbuffer\s+NA\s+NA\s+cb(\d+)'%re.escape(name),t)
    if not m: continue
    n+=1; k=m.group(1)
    for r,c in set(re.findall(r'cb%s\[(\d+)\]\.(\w+)'%k,t)):
        rows[(int(r),''.join(sorted(set(c))))]+=1; ex.setdefault(int(r),s['va'])
    if n>=lim: break
print(name,'shaders',n)
for (r,c),v in sorted(rows.items()): print(' row %3d (+%4d) %-5s in %3d shaders  e.g. %s'%(r,r*16,c,v,ex[r]))
