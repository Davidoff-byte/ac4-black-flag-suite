import struct
def tags(p):
    b = open(p, 'rb').read(); nb = b[8] >> 3; i = 8 + (5 + 4 * nb + 7) // 8 + 4; r = []
    while i < len(b):
        h = struct.unpack_from('<H', b, i)[0]; i += 2; n = h & 63
        if n == 63: n = struct.unpack_from('<I', b, i)[0]; i += 4
        r.append((h >> 6, b[i:i + n])); i += n
    return r
for a, b in (('root_old', 'root_new'), ('page_old', 'page_new')):
    x, y = (tags('D:/AC4-WAIT/test/v/%s/m.swf' % k) for k in (a, b))
    print(a, 'tags', len(x), len(y), 'changed:', [(i, p[0], len(p[1]), len(q[1])) for i, (p, q) in enumerate(zip(x, y)) if p != q])
