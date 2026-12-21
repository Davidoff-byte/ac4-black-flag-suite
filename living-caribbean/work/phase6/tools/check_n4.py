"""check_n4.py - external checker for card N4-v1 (contracts board on the native pause page). Read-only.

usage: check_n4.py <run dir>
  <run dir>/oracle-journal.jsonl  plugin journal: N1 menu_cmd lines (the native page) and O4 lines (the contract director)
  <run dir>/actions.txt           "<utc iso> <action>"; the pilot logs "menu <id>" for each page item it pressed
Exit 0 PASS, 1 FAIL.
"""
import json, os, sys

def lines(p):
    return open(p, encoding='utf-8', errors='replace').read().splitlines() if os.path.exists(p) else []

def main():
    d = sys.argv[1]; j = []
    for l in lines(os.path.join(d, 'oracle-journal.jsonl')):
        try: j.append(json.loads(l))
        except ValueError: pass
    acts = [l.split(' ', 1)[1].strip() for l in lines(os.path.join(d, 'actions.txt')) if ' ' in l]
    res = []
    def check(cid, ok, what):
        res.append((cid, bool(ok))); print('%s %s  %s' % ('PASS' if ok else 'FAIL', cid, what))
    cfg = [e for e in j if e.get('card') == 'N1' and e.get('event') == 'native_config']
    check('K1', len(cfg) == 1 and cfg[0].get('contracts') == 1 and cfg[0].get('menu') == 1, 'native_config once with menu 1, contracts 1')
    # each pressed item must reach the director: the next O4 line after its menu_cmd is the matching result
    want = {'alc_contract_accept': {'contracts_accept', 'contracts_error'},
            'alc_contract_reject': {'contracts_reject', 'contracts_error'},
            'alc_contract_abandon': {'contracts_fail', 'contracts_error'}}
    pressed = [a.split()[1] for a in acts if a.startswith('menu ') and a.split()[1] in want]
    cmds = [i for i, e in enumerate(j) if e.get('card') == 'N1' and e.get('event') == 'menu_cmd' and e.get('id') in want]
    check('K2', len(pressed) >= 3 and len(cmds) == len(pressed), 'every pressed contract item logged once as menu_cmd (pressed %d, logged %d)' % (len(pressed), len(cmds)))
    ok = True; seen = []
    for i in cmds:
        cid = j[i]['id']; nxt = next((e for e in j[i + 1:] if e.get('card') == 'O4' and e.get('event') in
                                      {'contracts_accept', 'contracts_reject', 'contracts_fail', 'contracts_error'}), None)
        seen.append((cid, nxt.get('event') if nxt else None))
        if not nxt or nxt.get('event') not in want[cid]: ok = False
    check('K3', cmds and ok, 'each item is answered by its own director event next: %s' % seen)
    rej = [e for e in j if e.get('card') == 'O4' and e.get('event') == 'contracts_reject']
    acc = [e for e in j if e.get('card') == 'O4' and e.get('event') == 'contracts_accept']
    check('K4', len(rej) >= 1, 'at least one offer refused (contracts_reject)')
    check('K5', len(acc) >= 1 or any(e.get('event') == 'contracts_error' and 'soldier' in json.dumps(e) for e in j if e.get('card') == 'O4'),
          'an accept took an offer, or was refused for the documented reason (no eligible soldier near)')
    check('K6', 'crash' not in ' '.join(acts) and any(a.startswith('exit') for a in acts), 'run ended by the exit action, no crash')
    fail = [c for c, o in res if not o]
    print('VERDICT', 'FAIL %s' % fail if fail else 'PASS'); return 1 if fail else 0

if __name__ == '__main__':
    sys.exit(main())
