import pefile, struct, sys, capstone, collections, re
EXE=r"D:\SteamLibrary\steamapps\common\Assassin's Creed IV Black Flag\AC4BFSP.exe"
pe=pefile.PE(EXE, fast_load=True); img=pe.get_memory_mapped_image(); B=0x400000
md=capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32); md.detail=True
text=[s for s in pe.sections if s.Name.startswith(b'.text')][0]
lo=text.VirtualAddress; hi=lo+text.Misc_VirtualSize
want=set(int(x,16) for x in sys.argv[1:])
data=img[lo:hi]; res=collections.defaultdict(set)
# find "8B xx 34 08 00 00" (mov r32,[r32+0x834]) with modrm mod=10
for m in re.finditer(rb'\x8B[\x80-\xBF]\x34\x08\x00\x00',data):
    st=B+lo+m.start()
    ins=list(md.disasm(img[st-B:st-B+200],st))
    if not ins or ins[0].address!=st: continue
    dst=ins[0].operands[0].reg; regs={dst}
    for k in ins[1:40]:
        for op in k.operands:
            if op.type==capstone.x86.X86_OP_MEM and op.mem.base in regs and op.mem.disp in want:
                res[op.mem.disp].add(k.address)
        if k.mnemonic in('ret','jmp'): break
for d in sorted(want): print(hex(d), ' '.join(hex(a) for a in sorted(res[d])[:20]))
