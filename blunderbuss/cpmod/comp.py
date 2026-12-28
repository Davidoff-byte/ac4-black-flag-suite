import sys,struct
sys.path.insert(0,r"D:/Default Project/projects/assassins-creed/ac4blunderbuss/cpmod")
import forgelib as F
def companions(pf):
    p=0; nf=struct.unpack_from('<H',pf,p)[0]; p+=2
    for _ in range(nf):
        k=struct.unpack_from('<H',pf,p)[0]; p+=2+9*k
    n=struct.unpack_from('<H',pf,p)[0]; p+=2; out=[]
    for _ in range(n):
        i,fl,k=struct.unpack_from('<QBH',pf,p); p+=11+2*k; out.append((i,fl))
    assert p==len(pf),(p,len(pf)); return out
if __name__=='__main__':
    G=r"D:/AC4-MAIN/game"
    for forge,ids in ((G+"/DataPC_Havana.forge",[0x29816cce9,0x29816f540]),(G+"/DataPC_CaribbeanSea.forge",[0x6a8ed16d4])):
        es={e.id:e for e in F.forge_entries(forge)}
        for i in ids:
            d=F.Datafile(es[i].read()); c=companions(d.prefetch)
            tot=sum(es[x].size for x,_ in c if x in es); miss=[hex(x) for x,_ in c if x not in es]
            print(es[i].name,len(d.prefetch),'companions',len(c),'bytes',tot,'missing',miss[:5],len(miss))
