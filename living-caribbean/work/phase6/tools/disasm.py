"""Read-only linear disassembly of AC4BFSP.exe from a VA (capstone). usage: disasm.py <exe> <va hex> <count> [--until-ret]"""
import sys, pefile, capstone
exe, va, cnt = sys.argv[1], int(sys.argv[2], 16), int(sys.argv[3])
pe = pefile.PE(exe, fast_load=True); base = pe.OPTIONAL_HEADER.ImageBase
data = pe.get_memory_mapped_image()
md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
for i, ins in enumerate(md.disasm(data[va - base: va - base + cnt * 16], va)):
    if i >= cnt: break
    print('%X  %-24s %s %s' % (ins.address, ins.bytes.hex(' '), ins.mnemonic, ins.op_str))
    if '--until-ret' in sys.argv and ins.mnemonic in ('ret', 'retn'): break
