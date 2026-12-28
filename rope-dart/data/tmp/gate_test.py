import sys,time,subprocess,re; sys.path.insert(0,'D:/AC4-SDK/tools'); import pilot
P=int(sys.argv[1]); p=pilot.Pilot(P)
def ropes():
    o=subprocess.run(['py','-3.14','D:/AC4-ROPE/tools/live/ropecheck.py',str(P)],capture_output=True,text=True).stdout
    return set(re.findall(r'ent ([0-9a-f]+)',o))
def step(name, lt, rt_after=0.25):
    before=ropes()
    if lt: p.set_pad(lt=255); time.sleep(0.6)
    p.set_pad(lt=255 if lt else 0, rt=255); time.sleep(rt_after)
    p.set_pad(lt=255 if lt else 0, rt=0); time.sleep(0.4)
    p.neutral(); time.sleep(2.5)
    new=ropes()-before; print('%-22s new ropes: %d' % (name, len(new))); return len(new)
r=[step('R2 alone #1',0), step('R2 alone #2',0), step('L2+R2 #1',1), step('R2 alone #3',0), step('L2+R2 #2',1), step('L2+R2 #3',1), step('R2 alone #4',0)]
exp=[0,0,1,0,1,1,0]
print('PASS' if r==exp else 'FAIL', r, 'expected', exp)
