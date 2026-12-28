# ORACLE: poll the world's rope list at ~10 Hz for 3 s after each input. A throw = Edward's rope (the listed rope with
# the lowest top, within 15 m of him and not one of the world's own ropes seen at boot) is gone for at least one poll or
# comes back under another comp/entity. PASS = every L2+R2 throws, every R2 alone does not.
import sys,time,subprocess,re; sys.path.insert(0,'D:/AC4-SDK/tools'); import pilot
P=int(sys.argv[1]); p=pilot.Pilot(P)
def lst():
    o=subprocess.run(['py','-3.14','D:/AC4-ROPE/tools/live/ropecheck.py',str(P)],capture_output=True,text=True).stdout
    return {(c,e) for c,e in re.findall(r'comp ([0-9a-f]+) ent ([0-9a-f]+)',o)}
world=lst(); print('world ropes at start', len(world))
def watch(sec, base):
    seen=False; t=time.time()
    while time.time()-t<sec:
        cur=lst()-world
        if cur!=base: seen=True
        time.sleep(0.05)
    return seen, lst()-world
mine=set(); res=[]
for name,lt in [('R2',0),('L2+R2',1),('L2+R2',1),('R2',0),('L2+R2',1),('L2+R2',1),('L2+R2',1),('R2',0),('L2+R2',1),('L2+R2',1)]:
    base=lst()-world
    if lt: p.set_pad(lt=255); time.sleep(0.6)
    p.set_pad(lt=255 if lt else 0, rt=255); time.sleep(0.25)
    p.set_pad(lt=255 if lt else 0, rt=0); time.sleep(0.4); p.neutral()
    ch, after = watch(3.0, base); ok = ch if lt else not ch; res.append(ok)
    print('%-6s changed=%s ours=%s %s' % (name, ch, sorted(after), 'ok' if ok else 'WRONG'))
print('PASS' if all(res) else 'FAIL', sum(res), '/', len(res))
