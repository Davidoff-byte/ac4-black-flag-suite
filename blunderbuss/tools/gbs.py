import re,sys
def load(path):
    objs=[];cur=None;buf=[]
    for line in open(path):
        if line.startswith("== "):
            if cur: cur['body']=bytes.fromhex("".join(buf)); objs.append(cur)
            m=re.match(r"== (.*) id (0x[0-9a-f]+) class (0x[0-9a-f]+) (\d+) bytes",line)
            cur=dict(name=m.group(1),id=int(m.group(2),16),cls=int(m.group(3),16)); buf=[]
        elif line.startswith("  ") and cur is not None:
            buf.append(line.split(":",1)[1].strip())
    if cur: cur['body']=bytes.fromhex("".join(buf)); objs.append(cur)
    return objs
