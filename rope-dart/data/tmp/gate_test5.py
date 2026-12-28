# Same oracle as gate_test4, L2+R2 only, with a gap argument (seconds between presses), 8 presses.
import sys,time,subprocess,re; sys.path.insert(0,'D:/AC4-SDK/tools'); import pilot
P=int(sys.argv[1]); gap=float(sys.argv[2]); p=pilot.Pilot(P)
def lst():
    o=subprocess.run(['py','-3.14','D:/AC4-ROPE/tools/live/ropecheck.py',str(P)],capture_output=True,text=True).stdout
    return {(c,e,round(float(z),2)) for c,e,z in re.findall(r'comp ([0-9a-f]+) ent ([0-9a-f]+) at [-\d.]+ [-\d.]+ ([-\d.]+)',o)}
world={x[:2] for x in lst()}
def ours(): return {x for x in lst() if x[:2] not in world}
res=[]
for i in range(8):
    base=ours(); t0=time.time()
    p.set_pad(lt=255); time.sleep(0.6); p.set_pad(lt=255, rt=255); time.sleep(0.25); p.set_pad(lt=255, rt=0); time.sleep(0.4); p.neutral()
    ch=False; when=None
    while time.time()-t0<gap:
        if ours()!=base and not ch: ch=True; when=time.time()-t0
        time.sleep(0.03)
    res.append(ch); print('press %d changed=%s at %s s' % (i+1, ch, None if when is None else round(when,2)))
print(sum(res),'/',len(res))
