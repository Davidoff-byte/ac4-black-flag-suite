import re
b=open('D:/AC4-ROPE/game/AC4BFSP.exe','rb').read()
s={m.group(1).decode() for m in re.finditer(rb'\x00([A-Z][A-Za-z0-9_]{4,70})(?=\x00)',b)}
ops=sorted(x for x in s if x.endswith('Operator'))
print(len(ops),'operators'); 
print('CAM/AIM:', [x for x in ops if re.search('Cam|Aim|View|Look|Target|FOV|Zoom|Focus|Reticle|Cross|Screen',x)])
print('RAY/POS:', [x for x in ops if re.search('Ray|Pos|Orient|Direction|Trace|Collision|Bone|Attach|Transform|Hit|Near|Closest|Sphere',x)])
print('OTHER CAM CLASSES:', sorted(x for x in s if re.search('Camera',x) and re.search('Selector|Provider|Domino|Condition|Component$|Alias|Script',x))[:60])
