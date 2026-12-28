import struct
exe=open('D:/AC4-ROPE/game/AC4BFSP.exe','rb').read()
for line in open('D:/AC4-ROPE/data/tmp/crcs.txt'):
    n,c,*_=line.split(); b=struct.pack('<I',int(c,16)); i=exe.find(b); hits=[]
    while i>=0 and len(hits)<6: hits.append(i); i=exe.find(b,i+1)
    if hits: print(n,c,[hex(h) for h in hits])
