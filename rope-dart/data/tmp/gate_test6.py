# ORACLE: before each press Edward is put back at the start spot facing a new heading (yaw steps of 90 deg), so a real
# throw lands at a new spot. PASS = every L2+R2 moves Edward's rope (set of non-world ropes, positions to 0.1 m, changes),
# every R2 alone leaves it as it was.
import sys,time,subprocess,re; sys.path.insert(0,'D:/AC4-SDK/tools'); import pilot
P=int(sys.argv[1]); p=pilot.Pilot(P); X,Y,Z=103.76,-73.82,2.21
def lst():
    o=subprocess.run(['py','-3.14','D:/AC4-ROPE/tools/live/ropecheck.py',str(P)],capture_output=True,text=True).stdout
    return {(c,e,tuple(round(float(v),1) for v in xyz)) for c,e,*xyz in re.findall(r'comp ([0-9a-f]+) ent ([0-9a-f]+) at ([-\d.]+) ([-\d.]+) ([-\d.]+)',o)}
world={x[:2] for x in lst()}
def ours(): return {x[2] for x in lst() if x[:2] not in world}
def tp(yaw): print(subprocess.run(['py','-3.14','D:/AC4-SDK/tools/pilot.py','--pid',str(P),'teleport',str(X),str(Y),str(Z),'--yaw',str(yaw)],capture_output=True,text=True).stdout.strip()[-60:])
seq=[('R2',0),('L2+R2',1),('L2+R2',1),('R2',0),('L2+R2',1),('L2+R2',1),('L2+R2',1),('L2+R2',1),('R2',0),('L2+R2',1),('L2+R2',1),('L2+R2',1)]
res=[]
for k,(name,lt) in enumerate(seq):
    tp((k*90)%360); time.sleep(1.5); b=ours()
    if lt: p.set_pad(lt=255); time.sleep(0.6)
    p.set_pad(lt=255 if lt else 0, rt=255); time.sleep(0.25); p.set_pad(lt=255 if lt else 0, rt=0); time.sleep(0.4); p.neutral(); time.sleep(2.5)
    a=ours(); ch=a!=b; ok=ch if lt else not ch; res.append(ok)
    print('%-6s yaw %3d before=%s after=%s %s' % (name,(k*90)%360,sorted(b),sorted(a),'ok' if ok else 'WRONG'))
print('PASS' if all(res) else 'FAIL', sum(res),'/',len(res))
