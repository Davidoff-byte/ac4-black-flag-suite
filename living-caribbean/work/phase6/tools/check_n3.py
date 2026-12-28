"""check_n3.py - external checker for card N3-v1 (manhunt at sea: hunter-wave interval). Read-only.

usage: check_n3.py <run dir> <part: read|write>
  <run dir>/oracle-journal.jsonl   plugin journal (card N3 lines are data)
  <run dir>/actions.txt            "<utc iso> <action>"; krys's reports are logged as "wanted <level>" and "hunters seen <n>"
Exit 0 PASS, 1 FAIL, 2 PARTIAL (no wanted level was reached: level criteria not judged).
"""
import json, os, sys

PRO = '53 8B DC 83 EC 08'


def lines(p):
    return open(p, encoding='utf-8', errors='replace').read().splitlines() if os.path.exists(p) else []


def main():
    d, part = sys.argv[1], sys.argv[2]
    j = []
    for l in lines(os.path.join(d, 'oracle-journal.jsonl')):
        try: e = json.loads(l)
        except ValueError: continue
        if e.get('card') == 'N3': j.append(e)
    acts = [l.split(' ', 1)[1].strip() for l in lines(os.path.join(d, 'actions.txt')) if ' ' in l]
    ev = lambda n: [e for e in j if e.get('event') == n]
    res = []
    def check(cid, ok, what):
        res.append((cid, bool(ok))); print('%s %s  %s' % ('PASS' if ok else 'FAIL', cid, what))
    hk = ev('spawner_hook'); st = ev('hunt_state')
    check('T1', len(hk) == 1 and hk[0].get('mode') == 1 and hk[0].get('bytes') == PRO, 'spawner_hook once, mode 1, bytes %s' % PRO)
    check('T2', len(st) >= 3 and all(e.get('N', '00000000') != '00000000' for e in st), 'hunt_state >= 3 lines, N readable in each (%d)' % len(st))
    called = [e for e in st if e.get('spawner_calls', 0) > 0]
    check('T3', len(called) >= 1 and all(e.get('same') == 1 for e in called), 'once the spawner ran, N == [M+0x10C] in every line (%d lines)' % len(called))
    check('T4', all(e.get('default_s', 0) > 0 for e in st) and all(e.get('levels', 0) >= 1 for e in called),
          'default interval > 0 s and >= 1 wanted level configured')
    wanted = [e for e in st if e.get('level', 0) > 0]
    if part == 'read':
        check('T5', not ev('hunt_rate_set') and not ev('hunt_rate_reset') and all(e.get('ours') == 0 for e in st), 'read part: nothing written')
    else:
        sets = ev('hunt_rate_set')
        if wanted:
            check('T6', len(sets) >= 1 and all(e.get('outcome') == 'pass' for e in sets), 'write part: hunt_rate_set pass while wanted (%d)' % len(sets))
            after = [e for e in st if e.get('ours') == 1]
            check('T7', after and all(e.get('override_on') == 1 and abs(e.get('override_s', 0) - sets[0].get('rate_s', -1)) < 0.01 for e in after) if sets else False,
                  'every state line with ours=1 shows override_on 1 and our interval')
            ended = any(e.get('level') == 0 for e in st[st.index(wanted[0]):])
            check('T8', (not ended) or len(ev('hunt_rate_reset')) + len(ev('hunt_rate_yield')) >= 1, 'when the level fell to 0 our override was reset (or yielded)')
    check('T9', 'crash' not in ' '.join(acts) and any(a.startswith('exit') for a in acts), 'run ended by the exit action, no crash')
    fail = [c for c, ok in res if not ok]
    if fail: print('VERDICT FAIL', fail); return 1
    if not wanted: print('VERDICT PARTIAL (no wanted level reached)'); return 2
    print('VERDICT PASS'); return 0


if __name__ == '__main__':
    sys.exit(main())
