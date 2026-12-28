import pefile, struct, sys, capstone, collections
EXE=r"D:\SteamLibrary\steamapps\common\Assassin's Creed IV Black Flag\AC4BFSP.exe"
pe=pefile.PE(EXE, fast_load=True); img=pe.get_memory_mapped_image(); B=0x400000
md=capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32); md.detail=True
text=[s for s in pe.sections if s.Name.startswith(b'.text')][0]
lo=text.VirtualAddress; hi=lo+text.Misc_VirtualSize
G=struct.pack('<I',0x4DE6D48)
# names from property dump
names={}
cur=None
for l in open('dump1.txt'):
    if l.startswith('== '): cur=l.split()[1]; continue
    if cur=='FightSettings':
        p=l.split(); off=int(p[0][1:],16)
        if off: names.setdefault(off,p[-1] if not p[-1].startswith('cls=') else p[-2])
res=collections.defaultdict(list)
data=img[lo:hi]
i=0
while True:
    i=data.find(G,i)
    if i<0: break
    va=B+lo+i; i+=1
    # decode from a few bytes before (instruction containing the global)
    for back in (1,2):
        st=va-back
        ins=list(md.disasm(img[st-B:st-B+80],st))
        if not ins or G not in bytes(ins[0].bytes): continue
        r0=ins[0].operands[0].reg if ins[0].operands and ins[0].operands[0].type==capstone.x86.X86_OP_REG else None
        if r0 is None: break
        fsreg=None
        for k in ins[1:12]:
            for op in k.operands:
                if op.type==capstone.x86.X86_OP_MEM:
                    if op.mem.base==r0 and op.mem.disp==0x834 and k.operands[0].type==capstone.x86.X86_OP_REG:
                        fsreg=k.operands[0].reg; break
                    if fsreg and op.mem.base==fsreg and op.mem.index==0:
                        res[op.mem.disp].append((k.address,k.mnemonic))
            if fsreg and k.operands and k.operands[0].type==capstone.x86.X86_OP_REG and k.operands[0].reg==fsreg and not any(o.type==capstone.x86.X86_OP_MEM and o.mem.disp==0x834 for o in k.operands): fsreg=None
        break
want=[int(x,16) for x in sys.argv[1:]] or sorted(res)
for d in want:
    print(f"+{d:#x} {names.get(d,'?')}: "+' '.join(f"{a:#x}:{m}" for a,m in res.get(d,[])[:14]))
