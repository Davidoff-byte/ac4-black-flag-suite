import pefile, struct, sys, capstone, re
EXE=r"D:\SteamLibrary\steamapps\common\Assassin's Creed IV Black Flag\AC4BFSP.exe"
pe=pefile.PE(EXE, fast_load=True); img=pe.get_memory_mapped_image(); B=0x400000
md=capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32); md.detail=True
text=[s for s in pe.sections if s.Name.startswith(b'.text')][0]
lo=text.VirtualAddress; hi=lo+text.Misc_VirtualSize; data=img[lo:hi]
G=struct.pack('<I',0x4DE6D48)
for d in [int(x,16) for x in sys.argv[1:]]:
    pat=re.escape(struct.pack('<I',d)); hits=[]
    for m in re.finditer(pat,data):
        p=B+lo+m.start()
        for back in range(2,5):
            st=p-back
            try: k=next(md.disasm(img[st-B:st-B+15],st))
            except StopIteration: continue
            if k.size==back+4 or k.size>=back+4:
                if any(o.type==capstone.x86.X86_OP_MEM and o.mem.disp==d for o in k.operands):
                    # nearby global ref within 0x200 bytes before
                    near = G in img[st-B-0x300:st-B]
                    hits.append(f"{k.address:#x}:{k.mnemonic}{'*' if near else ''}"); break
    print(hex(d), len(hits), ' '.join(h for h in hits if '*' in h)[:900])
