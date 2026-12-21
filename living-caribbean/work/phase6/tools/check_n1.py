"""check_n1.py - external checker for card N1-v1 (native pause page + LB read). Read-only.

Reads only files the plugin does not own the meaning of: the plugin journal lines (as data), the Community Patches log,
the Map Creator log, the pilot action log written by the run script, and the screenshot files. Exit 0 = every
criterion of the requested part PASS, 1 = any FAIL.

usage: check_n1.py <run dir> <part: control|menu|lb|combo>
  <run dir>/oracle-journal.jsonl   plugin journal (LogDir)
  <run dir>/cp.log                 copy of CommunityPatches\\CommunityPatches.log after the run
  <run dir>/mapcreator.log         copy of plugins\\AC4MapCreator.log (combo only)
  <run dir>/actions.txt            one line per pilot action: "<utc iso> <action>" (run script)
  <run dir>/screens/*.png          pilot frames (names fixed by the run script)
"""
import json, os, sys

ROOT_FILE_ID = 0x142652938   # menuPausePastRoot
MASTER_FILE_ID = 0x1024A8DCA  # menuMaster
PAGE_FILE_ID = 0x3EA0C1C001   # menuLivingCaribbean


def journal(d):
    p = os.path.join(d, 'oracle-journal.jsonl'); out = []
    if os.path.exists(p):
        for line in open(p, encoding='utf-8', errors='replace'):
            try: out.append(json.loads(line))
            except ValueError: pass
    return [e for e in out if e.get('card') == 'N1']


def text(d, name):
    p = os.path.join(d, name)
    return open(p, encoding='utf-8', errors='replace').read() if os.path.exists(p) else ''


def actions(d):
    return [l.split(' ', 1)[1].strip() for l in text(d, 'actions.txt').splitlines() if ' ' in l]


def screen(d, name):
    p = os.path.join(d, 'screens', name)
    return os.path.exists(p) and os.path.getsize(p) > 10000


res = []
def check(cid, ok, what):
    res.append((cid, bool(ok), what)); print('%s %s  %s' % ('PASS' if ok else 'FAIL', cid, what))


def main():
    d, part = sys.argv[1], sys.argv[2]
    j = journal(d); ev = lambda name: [e for e in j if e.get('event') == name]
    cfg = ev('native_config'); cp = text(d, 'cp.log'); acts = actions(d)
    if part == 'control':
        check('C1', len(cfg) == 1 and '"enable":0' in json.dumps(cfg[0]) if cfg else False, 'native_config present once with enable 0')
        check('C2', not ev('menu_hook') and not ev('pad_hook'), 'no menu_hook / pad_hook event (nothing installed)')
        check('C3', not ev('menu_cmd') and not ev('lb_down'), 'no menu_cmd / lb_down event')
        check('C4', 'LivingCaribbeanUI' not in cp, 'Community Patches log never names Mods\\LivingCaribbeanUI')
        check('C5', screen(d, 'control_pause.png'), 'pause-menu frame captured (control_pause.png)')
    elif part == 'menu':
        mh = ev('menu_hook'); cmds = [e.get('id') for e in ev('menu_cmd')]
        check('M1', len(mh) == 1 and mh[0].get('outcome') == 'pass' and mh[0].get('mode') == 1, 'menu_hook pass, mode 1 (fresh detour)')
        check('M2', ('overrides file %d' % ROOT_FILE_ID) in cp and ('overrides file %d' % MASTER_FILE_ID) in cp,
              'CP log: LivingCaribbeanUI overrides menuPausePastRoot and menuMaster')
        check('M3', screen(d, 'pause_root.png') and screen(d, 'page_open.png') and screen(d, 'page_closed.png'),
              'frames pause_root / page_open / page_closed captured')
        opens = [e for e in ev('menu_cmd') if e.get('id') == 'alc_page_open']
        check('M4', len(opens) >= 1 and opens[0].get('panel_visible') == 1, 'alc_page_open received, panel visible after it')
        check('M5', 'alc_status' in cmds, 'the page item "status" reached the plugin (alc_status)')
        closes = [e for e in ev('menu_cmd') if e.get('id') == 'alc_page_close']
        check('M6', len(closes) >= 1 and closes[-1].get('panel_visible') == 0, 'alc_page_close received, panel hidden after it')
        check('M7', 'exit' in ' '.join(acts) and 'crash' not in ' '.join(acts), 'run script recorded a normal exit, no crash')
    elif part == 'lb':
        ph = ev('pad_hook'); rel = ev('lb_release'); holds = ev('lb_hold')
        taps = [e for e in rel if e.get('kind') == 'tap']; hrel = [e for e in rel if e.get('kind') == 'hold']
        n_tap = sum(1 for a in acts if a.startswith('lb tap')); n_hold = sum(1 for a in acts if a.startswith('lb hold'))
        check('L1', len(ph) == 1 and ph[0].get('outcome') == 'pass', 'pad_hook pass (slot held 0x00A28A50)')
        check('L2', n_tap == 3 and len(taps) == 3, 'three pilot taps -> exactly 3 lb_release kind=tap (got %d)' % len(taps))
        check('L3', n_hold == 2 and len(holds) == 2 and len(hrel) == 2 and all(e.get('held_ms', 0) >= 500 for e in hrel),
              'two pilot holds -> 2 lb_hold and 2 lb_release kind=hold, held_ms >= 500 (got %d/%d)' % (len(holds), len(hrel)))
        idle = [a for a in acts if a.startswith('idle')]
        check('L4', len(idle) == 1 and len(ev('lb_down')) == 5, 'exactly 5 lb_down in the run (3 taps + 2 holds; the 20 s idle adds none)')
        check('L5', screen(d, 'lb_on_a.png') and screen(d, 'lb_on_b.png'), 'frames before/after the LB hold captured (vanilla LB comparison, human-judged)')
    elif part == 'combo':
        mh = ev('menu_hook'); mc = text(d, 'mapcreator.log')
        check('X1', len(mh) == 1 and mh[0].get('outcome') == 'pass' and mh[0].get('mode') == 2, 'menu_hook pass, mode 2 (chained onto the Map Creator)')
        check('X2', 'menu commands hooked' in mc, 'Map Creator installed its own menu hook')
        check('X3', screen(d, 'combo_root.png'), 'pause root frame with both apps captured (human-judged: map editor, map creator, living caribbean)')
        check('X4', any(e.get('id') == 'alc_page_open' for e in ev('menu_cmd')), 'living caribbean page opened through the chain')
        check('X5', 'menu: Map Editor chosen' in mc, 'Map Creator still receives its own command (map editor chosen)')
    else:
        raise SystemExit('unknown part')
    sys.exit(0 if all(ok for _, ok, _ in res) else 1)


main()
