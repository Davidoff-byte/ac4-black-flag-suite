# decdump.py <dump.txt> <out.txt> [class,class...]  : decode every record with the exe reflection
import sys,collections
sys.path.insert(0,__import__('os').path.dirname(__file__))
import gbs,refl,dec
objs=gbs.load(sys.argv[1]); want=set(sys.argv[3].split(',')) if len(sys.argv)>3 else None
out=open(sys.argv[2],'w'); st=collections.Counter()
for o in objs:
    k=refl.nm(o['cls'])
    if want and k not in want: continue
    print("==",o['name'],hex(o['id']),k,len(o['body']),file=out)
    try:
        v,rem=dec.decode(o); dec.show(v,0,out); print("REMAINING",rem,file=out); st['ok' if rem==0 else 'rem']+=1
    except Exception as e: print("ERR",e,file=out); st['err']+=1
print(st)
