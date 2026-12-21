"""AC4 Domino logic artifact library (D4).

Static reflection over the AC4BFSP.exe class-info tables + lossless Domino object
codec.  Derived from the prior-art work in D:\\AC4-DOMINO\\tools\\dom (refl.py,
order.py, ll.py) with two changes: everything is self-contained (no pickles, no
imports from the prior-art tree) and class-info discovery uses numpy when it is
available (pure-Python fallback otherwise).

Public API
----------
refl = DominoReflection(exe_path, hashes_path)
refl.CI            dict crc -> class_info_va
refl.nm(crc)       crc -> name (Hashes.hl, plus names recovered from class-infos)
refl.desc(crc)     list of field dicts for one class (own fields only)
refl.chain(crc)    base..class crc list
refl.fields(crc)   serialized fields in stream order (own + inherited)
refl.order(crc)    descriptor order used by the stream, or None
decode_record(refl, body)  -> (tree, remaining)
encode_record(refl, tree)  -> bytes  (lossless: encode(decode(x)) == x)
walk(tree, fn)             visit every object dict
to_json(tree) / from_json(obj)   lossless JSON-safe conversion (tuples/bytes tagged)
"""
import struct
import zlib

try:
    import numpy as _np
except Exception:  # pragma: no cover
    _np = None

FMT = {0: '<B', 1: '<b', 2: '<b', 3: '<B', 4: '<h', 5: '<H', 6: '<i', 7: '<I', 8: '<q', 9: '<Q', 0x19: '<I'}
SIZES = {0: 1, 1: 1, 2: 1, 3: 1, 4: 2, 5: 2, 6: 4, 7: 4, 8: 8, 9: 8, 0x19: 4}
NF = {0xB: 2, 0xC: 3, 0xD: 4, 0xE: 4, 0xF: 9, 0x10: 16}
DYN = (0x1a24be34, 0x86b95965)
# T-018: class with a class-specific custom stream (no reflection descriptors; see reports/T-018.md):
# AnimTrackLinearFloat.  In-memory layout / sampler verified live in IDA (sub_6D3480: u16 frames at 1/120 s,
# key count at object+8; sub_6D1C40/sub_6D1CE0: frames <-> float seconds x120).
ANIM_TRACK_LINEAR_FLOAT = 0xcfd66aad
TYPES = ("Bool Char S8 U8 S16 U16 S32 U32 S64 U64 Float Vec2 Vec3 Vec4 Quat Mat33 Mat44 "
         "ObjectID Handle Object ObjectPtr BaseObjectPtr BaseObject StaticArray BigArray Enum "
         "String LString Reference SmallArray SloppyHandle").split()


class ReflectionError(Exception):
    pass


def parse_pe_image(exe_path):
    """Return (img, base, sections) where sections = [(va, vsize, raw_off, raw_size)]."""
    d = open(exe_path, 'rb').read()
    if d[:2] != b'MZ':
        raise ReflectionError('not a PE: %s' % exe_path)
    pe = struct.unpack_from('<I', d, 0x3c)[0]
    nsec = struct.unpack_from('<H', d, pe + 6)[0]
    opt = struct.unpack_from('<H', d, pe + 20)[0]
    base = struct.unpack_from('<I', d, pe + 24 + 28)[0]
    secs = []
    for i in range(nsec):
        o = pe + 24 + opt + i * 40
        vs, va, rs, ro = struct.unpack_from('<IIII', d, o + 8)
        secs.append((base + va, vs, ro, rs))
    img = bytearray(max(va + vs for va, vs, _, _ in secs) - base)
    for va, vs, ro, rs in secs:
        img[va - base:va - base + min(vs, rs)] = d[ro:ro + min(vs, rs)]
    return img, base, secs


def load_hashes(hl_path):
    """Hashes.hl: u32 count, then (u32 crc32, u16 len, latin-1 name) records."""
    b = open(hl_path, 'rb').read()
    n = struct.unpack_from('<I', b, 0)[0]
    out = {}
    offs = {}
    p = 4
    for _ in range(n):
        h, l = struct.unpack_from('<IH', b, p)
        if h not in out:
            out[h] = b[p + 6:p + 6 + l].decode('latin1')
            offs[h] = p
        p += 6 + l
    return out, offs, p


class DominoReflection:
    def __init__(self, exe_path, hashes_path):
        self.exe_path = exe_path
        self.hashes_path = hashes_path
        self.img, self.base, self.sections = parse_pe_image(exe_path)
        self.NM, self.hash_offsets, self.hashes_end = load_hashes(hashes_path)
        self.hash_count = len(self.NM)
        self._find_class_infos()
        self.ci_crc32 = len(self.CI)
        self.extra_ci = []
        self._find_extra_class_infos()
        self._build_reverse_index()
        self._fields_cache = {}

    # ---- address helpers -------------------------------------------------
    def va_to_file_offset(self, va):
        for b, vs, ro, rs in self.sections:
            if b <= va < b + vs:
                return ro + (va - b)
        return None

    def u32(self, va):
        return struct.unpack_from('<I', self.img, va - self.base)[0]

    def u16(self, va):
        return struct.unpack_from('<H', self.img, va - self.base)[0]

    def cstr_at(self, va):
        o = va - self.base
        if o < 0 or o >= len(self.img):
            return None
        e = self.img.find(b'\0', o, o + 256)
        if e <= o:
            return None
        return bytes(self.img[o:e])

    def nm(self, crc):
        return self.NM.get(crc, '%08x' % crc)

    # ---- class-info scan (same rule as prior-art refl.py) ---------------
    def _find_class_infos(self):
        img, base = self.img, self.base
        L = len(img)
        CI = {}
        cand = []
        if _np is not None:
            arr = _np.frombuffer(img, dtype='<u4')
            j = _np.arange(0, len(arr) - 0x60 // 4 - 6)
            c = arr[j + 5]        # +0x14 : crc
            p = arr[j + 3]        # +0x0C : name ptr
            mask = (c != 0) & (p >= base) & (p < base + L)
            cand = zip(j[mask].tolist(), c[mask].tolist(), p[mask].tolist())
        else:
            for o in range(0, L - 0x60, 4):
                cv = struct.unpack_from('<I', img, o + 0x14)[0]
                if cv == 0:
                    continue
                pv = struct.unpack_from('<I', img, o + 0x0C)[0]
                if base <= pv < base + L:
                    cand.append((o // 4, cv, pv))
        for jv, cv, pv in cand:
            s = self.cstr_at(pv)
            if s and (zlib.crc32(s) & 0xffffffff) == cv:
                CI.setdefault(cv, base + jv * 4)
                if cv not in self.NM:
                    self.NM[cv] = s.decode('latin1')
        self.CI = CI

    def _find_extra_class_infos(self):
        """T-018: class-info structs whose +0x14 class id is NOT crc32(name).

        The original scan (and prior-art refl.py) accepts only crc32(name)==crc.  Some real
        classes (all the Event classes used by SendEventAction, e.g. WitnessEvent 0x40e3eabd,
        FightDamageEvent 0x13f3be59) carry a distinct class id while the rest of the struct is a
        normal class-info.  Accept a struct only when the full structural signature matches:
        sentinels u32(+0x2c)==0x7fff7fff and u32(+0x4c)==0x014e52f0; printable C name at +0x0c
        with crc32(name)!=crc; sane size (+0x18) and ndesc (+0x54); a valid descriptor table
        (+0x00, ndesc x 0x20: type<31, name crc in dictionary, offset < size); and a parent chain
        that resolves through known class-infos (or ends at sentinel 0/1/2).  Verified live in
        IDA for the 6 event classes (see extracted/logic/ida_evidence/T-018_ida_quotes.md).
        """
        img, base = self.img, self.base
        L = len(img)
        cands = []
        if _np is not None:
            arr = _np.frombuffer(img, dtype='<u4')
            k = _np.arange(0, len(arr) - 0x60 // 4)
            mask = (arr[k + 0x2c // 4] == 0x7FFF7FFF) & (arr[k + 0x4c // 4] == 0x014E52F0)
            cands = [(int(i) * 4, int(arr[i + 0x14 // 4])) for i in k[mask].tolist()]
        else:
            for o in range(0, L - 0x60, 4):
                if (struct.unpack_from('<I', img, o + 0x2c)[0] == 0x7FFF7FFF
                        and struct.unpack_from('<I', img, o + 0x4c)[0] == 0x014E52F0):
                    cands.append((o, struct.unpack_from('<I', img, o + 0x14)[0]))
        found = []
        seen = set()
        for o, crc in cands:
            if crc == 0 or crc < 0x10000 or crc in self.CI or crc in seen:
                continue
            va = base + o
            nptr = struct.unpack_from('<I', img, o + 0x0c)[0]
            s = self.cstr_at(nptr)
            if not s or not (2 <= len(s) <= 80) or not all(0x20 <= ch < 0x7f for ch in s):
                continue
            if not (chr(s[0]).isalpha() or s[0] in b'_?'):
                continue
            if (zlib.crc32(s) & 0xffffffff) == crc:
                continue
            nd = struct.unpack_from('<H', img, o + 0x54)[0]
            size = struct.unpack_from('<I', img, o + 0x18)[0]
            dp = struct.unpack_from('<I', img, o)[0]
            if nd > 1024 or size == 0 or size > 0x400000:
                continue
            ok = True
            if nd:
                if not (base <= dp < base + L - nd * 0x20):
                    ok = False
                else:
                    for i in range(nd):
                        fl, nc, cl, ty, of = struct.unpack_from('<IIIII', img, dp + i * 0x20 - base)
                        if ((ty >> 16) & 0x3f) > 30 or nc == 0 or nc not in self.NM:
                            ok = False
                            break
                        if (ty >> 23) & 0x3f > 30:
                            ok = False
                            break
                        if (of >> 18) >= max(size, 0x1000):
                            ok = False
                            break
            elif dp != 0:
                ok = False
            if not ok:
                continue
            seen.add(crc)
            found.append((crc, va, s.decode('latin1')))
        # accept only classes whose parent chain resolves through CI + accepted extras (or 0/1/2 sentinel)
        known = set(self.CI) | {c for c, _, _ in found}
        parent = {c: self.u32(va + 0x10) for c, va, _ in found}
        for crc, va, name in found:
            p = parent[crc]
            steps = 0
            good = True
            while p not in (0, 1, 2):
                if p not in known or steps > 64:
                    good = False
                    break
                if p == crc:
                    break
                p = self.u32(self.CI[p] + 0x10) if p in self.CI else parent.get(p, 0)
                steps += 1
            if not good:
                continue
            self.CI[crc] = va
            if crc not in self.NM:
                self.NM[crc] = name
            self.extra_ci.append(dict(crc=crc, va=va, name=name))

    def _build_reverse_index(self):
        img, base = self.img, self.base
        civals = sorted(set(self.CI.values()))
        loc = {}
        if _np is not None:
            arr = _np.frombuffer(img, dtype='<u4')
            cv = _np.array(civals, dtype='<u4')
            idx = _np.nonzero(_np.isin(arr, cv))[0]
            for iv in idx.tolist():
                va = base + iv * 4
                loc.setdefault(int(arr[iv]), []).append(va)
        else:
            civset = set(civals)
            for o in range(0, len(img) - 4, 4):
                v = struct.unpack_from('<I', img, o)[0]
                if v in civset:
                    loc.setdefault(v, []).append(base + o)
        self.loc = loc

    # ---- descriptors -----------------------------------------------------
    def desc(self, c):
        ci = self.CI[c]
        t = self.u32(ci)
        n = self.u16(ci + 0x54) if t else 0
        out = []
        for i in range(n):
            a = t + i * 0x20
            fl, nc, cl, ty, of = struct.unpack_from('<IIIII', self.img, a - self.base)
            out.append(dict(flags=fl, name=self.nm(nc), crc=nc, cls=cl, raw=ty,
                            type=(ty >> 16) & 0x3f, elem=(ty >> 23) & 0x3f,
                            cnt=ty & 0xffff, off=of >> 18, ser=bool(fl & 0x02000000),
                            desc_va=a))
        return out

    def parent(self, c):
        return self.u32(self.CI[c] + 0x10)

    def chain(self, c):
        r = []
        seen = 0
        while c in self.CI and seen < 64:
            r.append(c)
            p = self.parent(c)
            if p == c or p == 0:
                break
            c = p
            seen += 1
        return r[::-1]

    def order(self, c):
        ci = self.CI[c]
        t = self.u32(ci)
        n = self.u16(ci + 0x54) if t else 0
        if n == 0:
            return []
        for L in self.loc.get(ci, []):
            got = []
            a = L - 4
            miss = 0
            while len(got) < n and miss < 64:
                if a - self.base < 0:
                    break
                v = self.u32(a)
                if t <= v < t + n * 0x20 and (v - t) % 0x20 == 0:
                    got.append((v - t) // 0x20)
                    miss = 0
                else:
                    miss += 1
                a -= 4
            if len(got) == n and len(set(got)) == n:
                return got[::-1]
        # T-012: order list can also start right after the class-info pointer, with zero gaps
        # (e.g. NavalBoardingParams: 61 ptrs, 3 zero words, 2 ptrs).  IDA: class-info layout
        # verified via sub_4DF780 / sub_52CC10; see reports/T-012.md.
        for L in self.loc.get(ci, []):
            got = []
            p = L + 4
            steps = 0
            while len(got) < n and steps < 4 * n + 64:
                v = self.u32(p)
                if v == 0:
                    pass
                elif t <= v < t + n * 0x20 and (v - t) % 0x20 == 0:
                    got.append((v - t) // 0x20)
                else:
                    break
                p += 4
                steps += 1
            if len(got) == n and len(set(got)) == n:
                return got
        return None

    def fields(self, c):
        if c in self._fields_cache:
            return self._fields_cache[c]
        out = []
        for k in self.chain(c):
            d = self.desc(k)
            o = self.order(k)
            if o is None:
                o = list(range(len(d)))
            out += [d[i] for i in o if d[i]['ser']]
        self._fields_cache[c] = out
        return out


# ---------------------------------------------------------------------------
# lossless codec (grammar identical to D:\AC4-DOMINO\tools\dom\ll.py)
# ---------------------------------------------------------------------------
class Reader:
    __slots__ = ('b', 'p')

    def __init__(self, b, p=0):
        self.b = b
        self.p = p

    def take(self, n):
        if self.p + n > len(self.b):
            raise ValueError('truncated at %x' % self.p)
        v = self.b[self.p:self.p + n]
        self.p += n
        return v

    def u(self, f):
        return struct.unpack(f, self.take(struct.calcsize(f)))[0]

    def peek(self, o, f='<I'):
        if self.p + o + struct.calcsize(f) > len(self.b):
            return None
        return struct.unpack_from(f, self.b, self.p + o)[0]


def _emb(r, refl, depth):
    c1 = r.peek(9)
    c0 = r.peek(8)
    pre = None
    if c1 in refl.CI and c0 not in refl.CI:
        pre = r.u('<B')
    i = r.u('<Q')
    c = r.u('<I')
    o = _obj(r, refl, c, i, depth + 1)
    o['_pre'] = pre
    return o


def _val(r, refl, ty, elem=None, cnt=0, depth=0):
    if ty in FMT:
        return r.u(FMT[ty])
    if ty == 0xA:
        return r.u('<f')
    if ty in NF:
        return struct.unpack('<%df' % NF[ty], r.take(4 * NF[ty]))
    if ty == 0x11:
        return ('id', r.u('<Q'))
    if ty == 0x12:
        t = r.u('<B')
        return ('handle', t, r.u('<Q'))
    if ty in (0x13, 0x16):
        return _emb(r, refl, depth)
    if ty in (0x14, 0x15):
        t = r.u('<B')
        if t == 3:
            return None
        if t in (0, 4):
            o = _emb(r, refl, depth)
            o['_tag'] = t
            return o
        if t in (1, 2, 5):
            return ('ptr', t, r.u('<Q'))
        raise ValueError('ptr tag %d at %x' % (t, r.p - 1))
    if ty == 0x1C:
        t = r.u('<B')
        if t == 0:
            c1 = r.peek(9)
            c0 = r.peek(8)
            if c0 in refl.CI:
                i = r.u('<Q')
                c = r.u('<I')
                o = _obj(r, refl, c, i, depth + 1)
                o['_pre'] = None
                o['_tag'] = 0
                return o
            if c1 in refl.CI and r.b[r.p] == 0:
                o = _emb(r, refl, depth)
                o['_tag'] = 0
                return o
            return ('ref0', r.u('<Q'))
        f = r.u('<B')
        return ('ref', t, f, r.u('<Q'))
    if ty == 0x1A:
        n = r.u('<I')
        v = r.take(n).decode('latin1')
        nul = False
        if n and r.p < len(r.b) and r.b[r.p] == 0:
            r.p += 1
            nul = True
        return v if (nul or not n) else ('nonul', v)
    if ty == 0x1B:
        n = r.u('<I')
        if n == 0:
            return ('w', '')
        s = r.take(2 * n).decode('utf-16le')
        r.take(2)
        return ('w', s)
    if ty in (0x17, 0x18, 0x1D):
        fixed = ty == 0x17 and cnt
        n = cnt if fixed else r.u('<I')
        if n > 100000:
            raise ValueError('count %d at %x' % (n, r.p))
        return [_val(r, refl, elem, 'inarray', 0, depth) for _ in range(n)]
    raise ValueError('type %x unsupported at %x' % (ty, r.p))


TRACE_HOOK = None  # optional fn(class_crc, field_name, start, end, value) for debugging


def _obj(r, refl, c, i=None, depth=0):
    if c not in refl.CI:
        raise ValueError('unknown class %08x at %x' % (c, r.p))
    out = {'_class': c, '_id': i}
    if c == ANIM_TRACK_LINEAR_FLOAT:
        # T-018 custom stream: u32 num_keys, (num_keys-1) u16 frames (1/120 s; key 0 is implicit at
        # frame 0), num_keys f32 values.  IDA: sub_6D3480 (sampler, u16 frames x 1/120 s),
        # sub_6D1C40/sub_6D1CE0 (setter/getter, x120); byte oracle: unique valid length in the
        # 2 corpus records; see reports/T-018.md §2.
        st = r.p
        n = r.u('<I')
        if n < 1 or n > 100000:
            raise ValueError('AnimTrackLinearFloat count %d at %x' % (n, st))
        try:
            frames = [r.u('<H') for _ in range(n - 1)]
            vals = list(struct.unpack('<%df' % n, r.take(4 * n)))
        except ValueError as e:
            raise ValueError('AnimTrackLinearFloat @%x: %s' % (st, e))
        out['_curve'] = {'num_keys': n, 'frames': frames, 'values': vals}
        if TRACE_HOOK is not None:
            TRACE_HOOK(c, '_curve', st, r.p, out['_curve'])
        return out
    for f in refl.fields(c):
        st = r.p
        try:
            out[f['name']] = _val(r, refl, f['type'], f['elem'], f['cnt'], depth)
        except ValueError as e:
            raise ValueError('%s.%s @%x: %s' % (refl.nm(c), f['name'], st, e))
        if TRACE_HOOK is not None:
            TRACE_HOOK(c, f['name'], st, r.p, out[f['name']])
    if c in DYN:
        n = r.u('<I')
        props = []
        for _ in range(n):
            # T-012 (IDA sub_52CC10 / sub_4DF780 + 0x27f2818 type-name table): the dynamic-property
            # header ends with a u16 type word (type = tw & 0x3F, element type = (tw >> 7) & 0x3F)
            # followed by a u32 (0 in all observed records).  The old code read a u8 type + 5 bytes
            # "pre"; 0x9d is really SmallArray (0x1d) with element bit 7 set (e.g. Enum=25).
            pn = r.u('<I')
            pc = r.u('<I')
            pf = r.u('<H')
            tw = r.u('<H')
            extra = r.u('<I')
            ty = tw & 0x3F
            el = (tw >> 7) & 0x3F
            v = _val(r, refl, ty, el, 0, depth)
            props.append([pn, pc, pf, tw, extra, v])
        out['_dyn'] = props
        if c == 0x86b95965:
            m = r.u('<I')
            if m:
                raise ValueError('dyn object list %d' % m)
    return out


def decode_record(refl, body):
    """body = u8 lead + u64 id + u32 class + fields. Returns (tree, bytes_remaining)."""
    if len(body) < 13:
        raise ValueError('record too short')
    r = Reader(body, 13)
    o = _obj(r, refl, struct.unpack_from('<I', body, 9)[0], struct.unpack_from('<Q', body, 1)[0])
    o['_lead'] = body[0]
    return o, len(body) - r.p


def _eval(w, refl, ty, v, elem=None, cnt=0):
    if ty in FMT:
        w += struct.pack(FMT[ty], v)
        return
    if ty == 0xA:
        w += struct.pack('<f', v)
        return
    if ty in NF:
        w += struct.pack('<%df' % NF[ty], *v)
        return
    if ty == 0x11:
        w += struct.pack('<Q', v[1])
        return
    if ty == 0x12:
        w += struct.pack('<BQ', v[1], v[2])
        return
    if ty in (0x13, 0x16):
        _eemb(w, refl, v)
        return
    if ty in (0x14, 0x15):
        if v is None:
            w += b'\x03'
            return
        if isinstance(v, tuple):
            w += struct.pack('<BQ', v[1], v[2])
            return
        w += bytes([v.get('_tag', 4)])
        _eemb(w, refl, v)
        return
    if ty == 0x1C:
        if isinstance(v, tuple):
            if v[0] == 'ref0':
                w += b'\x00' + struct.pack('<Q', v[1])
                return
            w += struct.pack('<BBQ', v[1], v[2], v[3])
            return
        w += b'\x00'
        _eemb(w, refl, v)
        return
    if ty == 0x1A:
        if isinstance(v, tuple):
            b = v[1].encode('latin1')
            w += struct.pack('<I', len(b)) + b
            return
        b = v.encode('latin1')
        w += struct.pack('<I', len(b)) + b + (b'\x00' if b else b'')
        return
    if ty == 0x1B:
        s = v[1]
        w += struct.pack('<I', len(s))
        if s:
            w += s.encode('utf-16le') + b'\x00\x00'
        return
    if ty in (0x17, 0x18, 0x1D):
        if not (ty == 0x17 and cnt):
            w += struct.pack('<I', len(v))
        for e in v:
            _eval(w, refl, elem, e)
        return
    raise ValueError('type %x unsupported' % ty)


def _eemb(w, refl, o):
    if o.get('_pre') is not None:
        w += bytes([o['_pre']])
    w += struct.pack('<QI', o['_id'], o['_class'])
    _eobj(w, refl, o)


def _eobj(w, refl, o):
    c = o['_class']
    if c == ANIM_TRACK_LINEAR_FLOAT:
        cur = o['_curve']
        n = cur['num_keys']
        frames = cur['frames']
        vals = cur['values']
        if len(frames) != n - 1 or len(vals) != n:
            raise ValueError('AnimTrackLinearFloat shape mismatch')
        w += struct.pack('<I', n)
        for fr in frames:
            w += struct.pack('<H', fr)
        w += struct.pack('<%df' % n, *vals)
        return
    for f in refl.fields(c):
        _eval(w, refl, f['type'], o[f['name']], f['elem'], f['cnt'])
    if c in DYN:
        w += struct.pack('<I', len(o['_dyn']))
        for pn, pc, pf, tw, extra, v in o['_dyn']:
            w += struct.pack('<IIHHI', pn, pc, pf, tw, extra)
            _eval(w, refl, tw & 0x3F, v, (tw >> 7) & 0x3F, 0)
        if c == 0x86b95965:
            w += struct.pack('<I', 0)


def encode_record(refl, o):
    w = bytearray([o.get('_lead', 1)]) + struct.pack('<QI', o['_id'], o['_class'])
    _eobj(w, refl, o)
    return bytes(w)


def walk(o, fn):
    """Call fn on every embedded object dict in the tree."""
    if isinstance(o, dict):
        fn(o)
        for k, v in o.items():
            if not k.startswith('_') or k == '_dyn':
                walk(v, fn)
    elif isinstance(o, (list, tuple)):
        for e in o:
            walk(e, fn)


# ---------------------------------------------------------------------------
# lossless JSON conversion: tuples -> {"$t":[...]}, bytes -> {"$b":"hex"}
# ---------------------------------------------------------------------------
def to_json(o):
    if isinstance(o, dict):
        return {k: to_json(v) for k, v in o.items()}
    if isinstance(o, list):
        return [to_json(v) for v in o]
    if isinstance(o, tuple):
        return {'$t': [to_json(v) for v in o]}
    if isinstance(o, (bytes, bytearray)):
        return {'$b': bytes(o).hex()}
    return o


def from_json(o):
    if isinstance(o, dict):
        if list(o.keys()) == ['$t']:
            return tuple(from_json(v) for v in o['$t'])
        if list(o.keys()) == ['$b']:
            return bytes.fromhex(o['$b'])
        return {k: from_json(v) for k, v in o.items()}
    if isinstance(o, list):
        return [from_json(v) for v in o]
    return o
