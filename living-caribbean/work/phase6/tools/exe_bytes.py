"""Read-only PE reader for AC4BFSP.exe: bytes at a VA, and every place a dword value occurs.
usage: exe_bytes.py <exe> at <va hex> <n>     |   exe_bytes.py <exe> dword <value hex>"""
import struct, sys
exe, cmd = sys.argv[1], sys.argv[2]
b = open(exe, 'rb').read()
pe = struct.unpack_from('<I', b, 0x3C)[0]
nsec = struct.unpack_from('<H', b, pe + 6)[0]; opt = struct.unpack_from('<H', b, pe + 20)[0]
base = struct.unpack_from('<I', b, pe + 24 + 28)[0]
secs = []
for i in range(nsec):
    o = pe + 24 + opt + 40 * i
    name = b[o:o + 8].rstrip(b'\0').decode(); vs, va, rs, ro = struct.unpack_from('<IIII', b, o + 8)
    secs.append((name, base + va, vs, ro, rs))
def off(v):
    for n, va, vs, ro, rs in secs:
        if va <= v < va + min(vs, rs): return ro + v - va
    raise SystemExit('va %X not in file' % v)
def va_of(o):
    for n, va, vs, ro, rs in secs:
        if ro <= o < ro + rs: return va + o - ro, n
    return None, None
if cmd == 'at':
    v, n = int(sys.argv[3], 16), int(sys.argv[4]); o = off(v); print('%X:' % v, b[o:o + n].hex(' '))
elif cmd == 'dword':
    want = struct.pack('<I', int(sys.argv[3], 16)); i = b.find(want)
    while i >= 0:
        v, s = va_of(i)
        if v: print('%X %s' % (v, s))
        i = b.find(want, i + 1)
if cmd == 'calls':   # E8/E9 rel32 sites whose target is the VA (text section only)
    t = int(sys.argv[3], 16)
    for n, va, vs, ro, rs in secs:
        if n != '.text': continue
        seg = b[ro:ro + rs]
        for op in (0xE8, 0xE9):
            i = seg.find(bytes([op]))
            while i >= 0:
                if i + 5 <= len(seg):
                    rel = struct.unpack_from('<i', seg, i + 1)[0]
                    if va + i + 5 + rel == t: print('%X %s' % (va + i, 'call' if op == 0xE8 else 'jmp'))
                i = seg.find(bytes([op]), i + 1)
