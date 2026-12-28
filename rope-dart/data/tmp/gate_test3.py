# ORACLE: Edward is moved 1 m along the pier before each press, so a thrown rope lands at a new spot.
# PASS = every L2+R2 adds a rope at a new position near Edward and every R2-alone adds none.
import sys,time,subprocess,re; sys.path.insert(0,'D:/AC4-SDK/tools'); import pilot
P=int(sys.argv[1]); p=pilot.Pilot(P)
def ours():
    o=subprocess.run(['py','-3.14','D:/AC4-ROPE/tools/live/ropecheck.py',str(P)],capture_output=True,text=True).stdout
    return {tuple(round(float(v),1) for v in m) for m in re.findall(r'at ([-\d.]+) ([-\d.]+) ([-\d.]+) dist',o) if float(m[2]) < 4}
def tp(x): subprocess.run(['py','-3.14','D:/AC4-SDK/tools/pilot.py','--pid',str(P),'teleport',str(x),'-73.82','2.21'],capture_output=True)
res=[]; x=103.76
for name,lt in [('R2',0),('L2+R2',1),('L2+R2',1),('R2',0),('L2+R2',1),('L2+R2',1),('L2+R2',1),('R2',0),('L2+R2',1),('L2+R2',1)]:
    x-=1.0; tp(x); time.sleep(1.5); b=ours()
    if lt: p.set_pad(lt=255); time.sleep(0.6)
    p.set_pad(lt=255 if lt else 0, rt=255); time.sleep(0.25)
    p.set_pad(lt=255 if lt else 0, rt=0); time.sleep(0.4); p.neutral(); time.sleep(2.5)
    a=ours(); new=a-b; ok=(len(new)==1) if lt else (len(new)==0); res.append(ok)
    print('%-6s x=%.1f new=%s %s' % (name, x, sorted(new), 'ok' if ok else 'WRONG'))
print('PASS' if all(res) else 'FAIL', sum(res), '/', len(res))
