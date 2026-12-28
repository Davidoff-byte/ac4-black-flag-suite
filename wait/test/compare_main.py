import os, hashlib
A, B = 'D:/AC4-MAIN/game', 'D:/AC4-WAIT/game'
def walk(r): return {os.path.relpath(os.path.join(a, f), r): os.path.join(a, f) for a, _, fs in os.walk(r) for f in fs if not f.endswith('.log')}
a, b = walk(A), walk(B); h = lambda p: hashlib.sha256(open(p, 'rb').read()).hexdigest(); n = same = 0
print('only in the test copy:', sorted(set(b) - set(a))); print('only in MAIN:', [k for k in sorted(set(a) - set(b)) if not k.startswith('Screenshots')][:12], len(set(a) - set(b)))
for k in sorted(set(a) & set(b)):
    x, y = os.stat(a[k]), os.stat(b[k])
    if x.st_ino == y.st_ino: n += 1; continue
    if x.st_size != y.st_size or (x.st_size < 3e8 and h(a[k]) != h(b[k])): print('differs', k)
    else: same += 1
    if x.st_size >= 3e8: print('big, size only', k)
print('shared', n, 'equal copies', same)
import time; print('files in MAIN changed since midnight 04:00:', [k for k, p in a.items() if os.stat(p).st_mtime > time.mktime((2026, 12, 28, 3, 30, 0, 0, 0, -1))])
