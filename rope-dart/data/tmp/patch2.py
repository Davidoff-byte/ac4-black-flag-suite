s=open('rope_aim.py').read()
a="""if AIMBTN >= 0: link(port(pad, 'Out'), port(aimed, 'In')); link(PADOUT, port(had, 'In'))
else: link(port(pad, 'Out'), port(had, 'In')); link(port(had, 'Out'), port(uns, 'In')); link(port(uns, 'Out'), port(gepo, 'In')); link(port(had, 'Else'), port(gepo, 'In'))"""
b="""if AIMBTN >= 0: link(port(pad, 'Out'), port(aimed, 'In')); link(PADOUT, port(had, 'In'))
else: link(port(pad, 'Out'), port(had, 'In'))
link(port(had, 'Out'), port(uns, 'In')); link(port(uns, 'Out'), port(gepo, 'In')); link(port(had, 'Else'), port(gepo, 'In'))"""
assert s.count(a)==1; s=s.replace(a,b)
a2="aimed = op(T_HOLD, 'rope: aiming'); aimed['Conditions'][0]['Button'] = AIMBTN\n"
b2=a2+"""    # ConditionOperator run (sub_74CDE0, IDA 2026-12-26): +0x30 ConditionMode 2 = fire only on a change seen after the start,
    # and the first frame never fires; L2 already down when R2 starts this check = never. Mode 1 = fire while held.
    aimed['ConditionMode'] = 1
"""
assert s.count(a2)==1; s=s.replace(a2,b2); open('rope_aim.py','w').write(s)
