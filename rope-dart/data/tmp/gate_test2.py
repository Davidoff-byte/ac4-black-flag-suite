import sys,time,subprocess,re; sys.path.insert(0,'D:/AC4-SDK/tools'); import pilot
P=int(sys.argv[1]); p=pilot.Pilot(P)
def ropes():
    o=subprocess.run(['py','-3.14','D:/AC4-ROPE/tools/live/ropecheck.py',str(P)],capture_output=True,text=True).stdout
    return sorted(re.findall(r'comp ([0-9a-f]+) ent ([0-9a-f]+) at ([-\d.]+ [-\d.]+ [-\d.]+)',o)), re.search(r'listed ropes (\d+)',o).group(1)
def step(name, lt):
    b,nb=ropes()
    if lt: p.set_pad(lt=255); time.sleep(0.6)
    p.set_pad(lt=255 if lt else 0, rt=255); time.sleep(0.25)
    p.set_pad(lt=255 if lt else 0, rt=0); time.sleep(0.4)
    p.neutral(); time.sleep(2.5)
    a,na=ropes(); print(name, 'listed', nb, '->', na, 'changed:', [x for x in a if x not in b])
for i in range(4): step('L2+R2', 1)
step('R2 alone',0)
