"""Pure-Python LZO1X decompressor (lzo1x_decompress_safe semantics).

Assassin's Creed IV Black Flag (PC) compresses every datafile chunk with the
plain LZO1X bitstream (AnvilToolkit maps BlackFlag -> lzo1x_decompress for any
algorithm byte; retail containers carry algorithm byte 0). This is a direct
transcription of the public lzo1x_d.ch state machine.
"""


class LzoError(Exception):
    pass


def decompress(src: bytes, out_len: int | None = None) -> bytes:
    out = bytearray()
    ip = 0
    n = len(src)

    def copy_match(dist_back: int, length: int) -> None:
        start = len(out) - dist_back
        if start < 0:
            raise LzoError("lookbehind overrun")
        if dist_back >= length:
            out.extend(out[start:start + length])
        else:
            for k in range(length):
                out.append(out[start + k])

    state = "start"
    t = 0
    if n == 0:
        raise LzoError("empty input")
    if src[0] > 17:
        t = src[0] - 17
        ip = 1
        if t < 4:
            state = "match_next"
        else:
            out.extend(src[ip:ip + t])
            ip += t
            state = "first_literal_run"
    else:
        state = "loop"

    while True:
        if state == "loop":
            t = src[ip]
            ip += 1
            if t >= 16:
                state = "match"
                continue
            if t == 0:
                while src[ip] == 0:
                    t += 255
                    ip += 1
                t += 15 + src[ip]
                ip += 1
            t += 3
            out.extend(src[ip:ip + t])
            ip += t
            state = "first_literal_run"
            continue

        if state == "first_literal_run":
            t = src[ip]
            ip += 1
            if t >= 16:
                state = "match"
                continue
            dist = 1 + 0x0800 + (t >> 2) + (src[ip] << 2)
            ip += 1
            copy_match(dist, 3)
            state = "match_done"
            continue

        if state == "match":
            if t >= 64:
                dist = 1 + ((t >> 2) & 7) + (src[ip] << 3)
                ip += 1
                copy_match(dist, (t >> 5) - 1 + 2)
            elif t >= 32:
                t &= 31
                if t == 0:
                    while src[ip] == 0:
                        t += 255
                        ip += 1
                    t += 31 + src[ip]
                    ip += 1
                dist = 1 + ((src[ip] | (src[ip + 1] << 8)) >> 2)
                ip += 2
                copy_match(dist, t + 2)
            elif t >= 16:
                dist = (t & 8) << 11
                t &= 7
                if t == 0:
                    while src[ip] == 0:
                        t += 255
                        ip += 1
                    t += 7 + src[ip]
                    ip += 1
                dist += (src[ip] | (src[ip + 1] << 8)) >> 2
                ip += 2
                if dist == 0:
                    break  # end-of-stream marker
                dist += 0x4000
                copy_match(dist, t + 2)
            else:
                dist = 1 + (t >> 2) + (src[ip] << 2)
                ip += 1
                copy_match(dist, 2)
            state = "match_done"
            continue

        if state == "match_done":
            t = src[ip - 2] & 3
            if t == 0:
                state = "loop"
                continue
            state = "match_next"
            continue

        if state == "match_next":
            out.extend(src[ip:ip + t])
            ip += t
            t = src[ip]
            ip += 1
            state = "match"
            continue

    if out_len is not None and len(out) != out_len:
        raise LzoError(f"size mismatch: got {len(out)}, expected {out_len}")
    return bytes(out)
