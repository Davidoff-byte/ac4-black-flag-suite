import refl,struct
img=refl.img; base=refl.base
# reverse index: pointer value -> locations (only for ci values)
civals=set(refl.CI.values())
loc={}
for o in range(0,len(img)-4,4):
    v=struct.unpack_from("<I",img,o)[0]
    if v in civals: loc.setdefault(v,[]).append(base+o)
def order(c):
    ci=refl.CI[c]; t=refl.u32(ci); n=refl.u16(ci+0x54) if t else 0
    if n==0: return []
    for L in loc.get(ci,[]):
        got=[]; a=L-4; miss=0
        while len(got)<n and miss<64:
            v=refl.u32(a)
            if t<=v<t+n*0x20 and (v-t)%0x20==0: got.append((v-t)//0x20); miss=0
            else: miss+=1
            a-=4
        if len(got)==n and len(set(got))==n: return got[::-1]
    return None
if __name__=="__main__":
    import sys
    for a in sys.argv[1:]:
        c=int(a,16); o=order(c); d=refl.desc(c) if refl.CI.get(c) else []
        print(refl.nm(c), o, [d[i]['name'] for i in o] if o else '')
