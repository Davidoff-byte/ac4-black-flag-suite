import sys,struct,glob
sys.path.insert(0,r'D:\AC4-WEAPONS\tools'); import hashnames; H=hashnames.load()
pat=struct.pack('<I',0x1c1eeac3)
for f in sys.argv[1:]:
    b=open(f,'rb').read(); i=b.find(pat)
    print('==',f.split('\\')[-1].split('/')[-1],len(b),'WC@',hex(i))
    if i<0: continue
    seg=b[i-12:i+0x90]
    for k in range(0,len(seg),16):
        row=seg[k:k+16]; print(f'  {i-12+k:05x}: '+' '.join(f'{x:02x}' for x in row))
