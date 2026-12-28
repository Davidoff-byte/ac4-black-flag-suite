import sys,struct,pickle
sys.path.insert(0,r"D:/Default Project/projects/assassins-creed/ac4blunderbuss/cpmod")
import forgelib as F
G=struct.pack('<I',0xfde32981)
def groups(b):
    i=b.find(G); out=[]
    while i>=0:
        cnt=struct.unpack_from('<I',b,i+4)[0]; p=i+8; items=[]
        for _ in range(cnt):
            assert b[p+10:p+14]==struct.pack('<I',0xe0e2e1d1),(hex(p),b[p:p+14].hex())
            price=struct.unpack_from("<f",b,p+14)[0]; it=struct.unpack_from("<Q",b,p+19)[0]; ui=struct.unpack_from("<Q",b,p+28)[0]
            items.append((p,it,ui,price)); p+=36
        page=struct.unpack_from('<Q',b,p+1)[0]
        out.append((i,cnt,items,p,page)); i=b.find(G,i+1)
    return out
if __name__=='__main__':
    d=F.Datafile(F.find_entry(sys.argv[1],int(sys.argv[2],16)).read())
    for r in d.records:
        for i,cnt,items,end,page in groups(r.body):
            print(hex(r.id),r.name,'group@%x'%i,'page %x'%page,cnt)
            for p,it,ui,pr in items: print('   @%x item %x ui %x price %.2f'%(p,it,ui,pr), r.body[p:p+36].hex())
