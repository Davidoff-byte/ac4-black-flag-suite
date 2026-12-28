import os, sys, subprocess, shutil, filecmp, difflib, types, hashlib
from concurrent.futures import ThreadPoolExecutor
P = 'D:/Default Project/projects/ac4-living-caribbean/work/phase7/n30-world/ui/build_ui11.py'
B = types.ModuleType('b'); B.__file__ = P; s = open(P, encoding='utf-8').read(); exec(s[:s.rindex('main()')], B.__dict__); F = B.F
G = 'D:/AC4-MAIN/game'; T = 'D:/AC4-WAIT/game'; W = 'D:/AC4-WAIT/test/v'; shutil.rmtree(W, ignore_errors=True)
def body(f, n): return bytes(B.one(F.forge_entries(f), n)[1].records[0].body)
new = T + '/Mods/EditorMenuUI/DataPC_EditorMenuUI.forge'
print('forge:', [(e.name, hex(e.id)) for e in F.forge_entries(new)])
J = {'root_old': (G + '/Mods/EditorMenuUI/DataPC_EditorMenuUI.forge', 'menuPausePastRoot'), 'root_new': (new, 'menuPausePastRoot'), 'page_old': (G + '/DataPC_patch.forge', 'menuPausePastOptions'), 'page_new': (new, 'menuAnimusWait')}
def x(k):
    d = W + '/' + k; os.makedirs(d); open(d + '/m.swf', 'wb').write(B.swf_of(body(*J[k]))); B.ffdec('-export', 'script', d + '/x', d + '/m.swf')
    r = {}
    for a, _, fs in os.walk(d + '/x'):
        for f in fs: q = os.path.join(a, f); r[os.path.relpath(q, d + '/x')] = open(q, encoding='utf-8').read()
    return r
with ThreadPoolExecutor(4) as p: R = dict(zip(J, p.map(x, J)))
for a, b in (('root_old', 'root_new'), ('page_old', 'page_new')):
    print(a, '->', b, 'same file set:', R[a].keys() == R[b].keys(), 'scripts', len(R[a])); ch = [k for k in R[a] if R[a][k] != R[b].get(k)]; print(' changed:', ch)
    if a == 'root_old': print('\n'.join(l for k in ch for l in difflib.unified_diff(R[a][k].splitlines(), R[b][k].splitlines(), lineterm='', n=0)))
    # the file list behind the movie must be the same
    o, n = body(*J[a]), body(*J[b]); import struct
    print(' tail same:', o[17 + struct.unpack_from('<I', o, 13)[0]:] == n[17 + struct.unpack_from('<I', n, 13)[0]:])
print(next(v for k, v in R['page_new'].items() if k.endswith('MenuPausePastOptions.as')))
print([v for k, v in R['page_new'].items() if 'frame_1' in k])
a, b = body(G + '/Mods/LivingCaribbeanUI/DataPC_LivingCaribbeanUI.forge', 'menuMaster'), body(new, 'menuMaster'); d = [i for i in range(len(a)) if a[i] != b[i]]
print('menuMaster: bytes changed inside', len(d), 'added at the end', len(b) - len(a))
