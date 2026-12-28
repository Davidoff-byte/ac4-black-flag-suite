import zlib,itertools
verbs=['Set','Add','Get','Restore','Heal','Modify','Change','Fill','Regen','Remove','Reset','Inc','Increase','Give','Apply','Take','Refill','Max']
nouns=['Health','Life','HealthPoints','LifePoints','HP','CurrentHealth','CurrentLife','HealthRatio','LifeRatio','HealthPercent','Damage','Heal','HealthLevel','LifeValue','Lives','HealthSegments','LifeSegments','Regeneration','HealthRegen']
names=set(['Heal','Kill','FullHeal','HealFull','Revive','Resurrect','Die','Hurt','HealPlayer','HealthFull','SetInvincible','SetImmortal','Damage','InflictDamage','ApplyDamage','TakeDamage','DoDamage'])
for v,n in itertools.product(verbs,nouns): names.add(v+n); names.add(v+'_'+n); names.add(v+'Player'+n)
import struct
pats=[]
for nm in sorted(names):
    c=zlib.crc32(nm.encode()); pats.append((nm,c))
open('D:/AC4-ROPE/data/tmp/crcs.txt','w').write('\n'.join('%s %08x %s'%(n,c,' '.join('%02x'%b for b in struct.pack('<I',c))) for n,c in pats))
print(len(pats))
