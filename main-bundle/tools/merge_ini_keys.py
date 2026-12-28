# Adds keys that exist in the default ini but are missing from a target ini (with the default's line + comment),
# never changing an existing line. Optional overrides set values only for keys this script adds.
import sys, re
def parse(lines):
    out = {}; sec = None
    for i, l in enumerate(lines):
        t = l.strip()
        if t.startswith('['): sec = t[1:t.index(']')].lower(); out.setdefault(sec, {}); continue
        if sec and t and not t.startswith(';') and '=' in t: out[sec][t.split('=')[0].strip().lower()] = i
    return out
def merge(default_path, target_path, overrides=None):
    overrides = overrides or {}
    D = open(default_path, encoding='utf-8').read().splitlines()
    T = open(target_path, encoding='utf-8').read().splitlines()
    dsec = None; added = []
    for l in D:
        t = l.strip()
        if t.startswith('['): dsec = t[1:t.index(']')]; continue
        if not dsec or not t or t.startswith(';') or '=' not in t: continue
        key = t.split('=')[0].strip()
        P = parse(T)
        if key.lower() in P.get(dsec.lower(), {}): continue
        line = l
        ov = overrides.get((dsec.lower(), key.lower()))
        if ov is not None:
            m = re.match(r'^(\s*[^=]+=)([^;]*?)(\s*;.*)?$', l)
            val = m.group(1) + ov
            line = val + ((' ' * max(1, len(m.group(1) + m.group(2)) - len(val) + len(m.group(3)) - len(m.group(3).lstrip()))) + m.group(3).lstrip() if m.group(3) else '')
        if dsec.lower() in P:
            idx = max(P[dsec.lower()].values()) if P[dsec.lower()] else [i for i, x in enumerate(T) if x.strip().lower() == '[' + dsec.lower() + ']'][0]
            T.insert(idx + 1, line)
        else:
            while T and not T[-1].strip(): T.pop()
            T += ['', '[' + dsec + ']', line]
        added.append(f'[{dsec}] {line.strip()}')
    open(target_path, 'w', encoding='utf-8', newline='\r\n').write('\n'.join(T) + '\n')
    return added
if __name__ == '__main__':
    for a in merge(sys.argv[1], sys.argv[2]): print('  +', a)
