import sys,re,collections
sys.path.insert(0,r'D:\AC4-RE\anims\tools'); import hashnames; H=hashnames.load()
pat=re.compile(sys.argv[1],re.I); src=sys.argv[2]; out=open(sys.argv[3],'w',encoding='utf-8')
skipanim = len(sys.argv)>4
cnt=collections.Counter()
for l in open(src,encoding='utf-8',errors='replace'):
    p=l.rstrip('\n').split('\t')
    if len(p)<6: continue
    if not (pat.search(p[5]) or pat.search(p[2])): continue
    c=H.get(int(p[4],16),p[4]) if p[4].startswith('0x') else p[4]
    if skipanim and c in('Animation',): continue
    cnt[c]+=1
    out.write('\t'.join([p[0],p[2],p[3],c,p[5]])+'\n')
for k,v in cnt.most_common(): print(v,k)
