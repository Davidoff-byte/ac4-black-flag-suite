import sys,json; sys.argv=['x','D:/AC4-ROPE/game','D:/AC4-ROPE/data/tmp/o']
src=open('rope_aim.py').read(); cut=src.index('# ---------------------------------------------------------------- datafile') if '# ---------------------------------------------------------------- datafile' in src else None
src=src[:src.index("pad = op(T_PAD")]
exec(src)
def show(o,d=0):
    for k,v in o.items():
        if k in ('_children',): continue
        if isinstance(v,dict): print(' '*d+k, nm(v.get('_class',0)) if '_class' in v else ''); show(v,d+2)
        elif isinstance(v,list): print(' '*d+k,'[%d]'%len(v)); [ (print(' '*(d+2)+'-', nm(x.get('_class',0)) if isinstance(x,dict) and '_class' in x else x), show(x,d+4) if isinstance(x,dict) else None) for x in v[:4]]
        else: print(' '*d+k, v if not isinstance(v,bytes) else v[:16].hex())
print('== HOLD'); show(T_HOLD)
print('== PAD'); show(T_PAD)
