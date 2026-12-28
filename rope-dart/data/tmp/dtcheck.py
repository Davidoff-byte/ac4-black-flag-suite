import sys,struct; sys.path.insert(0, r"D:/Default Project/projects/assassins-creed/ac4blunderbuss/cpmod"); import forgelib as F
sys.path.insert(0,'D:/AC4-ROPE/data'); import carry as C
g='D:/AC4-ROPE/game'; xc=F.forge_entries(g+'/DataPC_extra_chr.forge'); byid={x.id:x for x in xc}
ed=next(x for x in xc if x.name=='CHR_P_EdwardKenway_Default')
# rebuild the re-id map exactly as rope_aim did
d=F.Datafile(ed.read()); _,m=C.carry(F,xc,d,0x3FAD000000,'RopeAim')
dt=F.forge_entries('D:/AC4-MAIN/game/Mods/DarkTemplarSlot/DataPC_DarkTemplarSlot.forge')
for e in dt:
    print('DT entry', hex(e.id), e.name)
    try: dd=F.Datafile(e.read())
    except Exception as ex: print('  not a datafile'); continue
    comps=[i for i,_ in C.companions(dd.prefetch)[0]]
    inmap=[i for i in comps if i in m]
    print('  companions', len(comps), 'of them renamed by rope:', len(inmap), [byid[i].name[:40] if i in byid else hex(i) for i in inmap][:20])
    body=b''.join(r.body for r in dd.records); ment=[k for k in m if struct.pack('<Q',k) in body]
    print('  ids mentioned in records that rope renames:', len(ment), [byid[k].name[:40] if k in byid else hex(k) for k in ment][:20])
