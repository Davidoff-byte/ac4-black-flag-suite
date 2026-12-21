"""check_n2.py - external checker for card N2-v1 (Naval Nemesis v2, read-only slice). Read-only.

Reads the plugin journal lines as data plus the run script's action log. Exit 0 = every criterion PASS, 1 = any FAIL,
2 = PARTIAL (the boarding criteria had no boarding to judge: the run had no 'board' action).

usage: check_n2.py <run dir>
  <run dir>/oracle-journal.jsonl   plugin journal (LogDir)
  <run dir>/actions.txt            "<utc iso> <action>" lines; a boarding the player finished is logged by the run
                                   script as "board <Free|Seize|Sink>" after krys reports it
"""
import json, os, sys

PRO = '55 8B EC 83 EC 08'
TOKENS = {'Free', 'Seize', 'Sink'}


def lines(p):
    if not os.path.exists(p): return []
    return open(p, encoding='utf-8', errors='replace').read().splitlines()


def main():
    d = sys.argv[1]
    j = []
    for l in lines(os.path.join(d, 'oracle-journal.jsonl')):
        try: e = json.loads(l)
        except ValueError: continue
        if e.get('card') == 'N2': j.append(e)
    acts = [l.split(' ', 1)[1].strip() for l in lines(os.path.join(d, 'actions.txt')) if ' ' in l]
    ev = lambda n: [e for e in j if e.get('event') == n]
    res = []
    def check(cid, ok, what):
        res.append((cid, bool(ok))); print('%s %s  %s' % ('PASS' if ok else 'FAIL', cid, what))

    hk = ev('outcome_hook')
    check('H1', len(hk) == 1 and hk[0].get('mode') == 1 and hk[0].get('bytes') == PRO,
          'outcome_hook once, mode 1, prologue bytes %s at 0x012EE300' % PRO)
    cen = ev('naval_census'); bad = [e for e in cen if e.get('outcome') != 'info']
    check('H2', len(cen) >= 3 and not bad and all(isinstance(e.get('ships'), int) and e['ships'] >= 0 for e in cen),
          'naval_census >= 3 lines, none failed (got %d, failed %d)' % (len(cen), len(bad)))
    sea = [e for e in cen if e.get('ships', 0) > 0]
    check('H3', len(sea) >= 1 and all(e.get('bad', 1) == 0 or e['bad'] < e['ships'] for e in sea),
          'at least one census with ships > 0 and fewer bad entries than ships (%d lines with ships)' % len(sea))
    boards = [a.split()[1] for a in acts if a.startswith('board ') and len(a.split()) > 1]
    outs = [e for e in ev('boarding_outcome') if e.get('flag')]
    if boards:
        got = [e.get('token') for e in outs]
        check('H4', len(outs) >= len(boards) and all(t in TOKENS for t in got) and all(b in got for b in boards),
              'every reported boarding has a boarding_outcome with flag 1 and its token (reported %s, journal %s)' % (boards, got))
        check('H5', all(sorted([e.get('own_class', 0), e.get('other_class', 0)])[0] > 0 and 7 in (e.get('own_class'), e.get('other_class')) for e in outs),
              'each outcome names two classed hulls, one of them the Jackdaw (class 7); which slot is ours is measured, not assumed')
    caps = ev('captain_sighted')
    names = {e.get('ent'): e.get('name') for e in caps}
    after = ev('captain_will_return') + ev('captain_lost') + ev('captain_retired')
    outEnts = {e.get('other') for e in outs} | {e.get('own') for e in outs}
    check('H6', all(e.get('ent') in names and e.get('ent') in outEnts for e in after),
          'every captain fate line follows a sighting and a boarding outcome of the same hull (%d fate lines)' % len(after))
    check('H7', all(e.get('class') in (4, 6) or 8 <= e.get('class', 0) <= 16 for e in caps) and
          all(e.get('dist_m', 1e9) <= 3000 for e in caps),
          'captains only on frigates, men o\' war and legendary ships, inside the range (%d sightings)' % len(caps))
    check('H8', 'crash' not in ' '.join(acts) and any(a.startswith('exit') for a in acts), 'run ended by the exit action, no crash')
    fail = [c for c, ok in res if not ok]
    if fail: print('VERDICT FAIL', fail); return 1
    if not boards: print('VERDICT PARTIAL (no boarding reported: H4/H5 not judged)'); return 2
    print('VERDICT PASS'); return 0


if __name__ == '__main__':
    sys.exit(main())
