import re,sys,collections
d=open(sys.argv[1],'rb').read()
c=collections.Counter(m.group().decode() for m in re.finditer(rb'(?<![\x21-\x7e])g_[A-Za-z0-9_]{2,60}(?=\x00)',d))
for k,v in sorted(c.items()): print(v,k)
