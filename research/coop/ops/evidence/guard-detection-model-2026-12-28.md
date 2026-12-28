# Guard detection model and shipped tuning (static, 2026-12-28)

Binary AC4BFSP.exe (Steam). Data: DataPC.forge / Game Bootstrap Settings (0x800), records `0x1a00b1562` (PerceptionSettings)
and `0x323a2d04` (GamePlaySettings: DetectionSettings, ConflictSettings). Dump hash-matched to the Steam forge.
AC4-MAIN: FcWheel and MapCreatorMap carry byte-identical copies. Not checked: datafiles that failed to parse, runtime plugins.
Nothing here was observed running. AC4BFMP not checked. DLC forges not checked.

## Sight [V, decompile + reflection]
- Range 0xFFD6C0, FOV 0x188EDE0, evaluation 0x1039070: range, height limit, cone, one eye-to-eye ray.
- Guard option preset `0x19a877d76` (DataAI_DI-DetectionDataItem-Options-Preset): 18 m, 120 deg horizontal, 18 m down,
  6 m up (18 m up in the ConflictCondition item). Preset `0xd74dfe1e8`: 30 m. Which archetype takes which: not resolved.
- Range multipliers (PerceptionSettings tail): stalking zone 0.13, high profile zone modifier 1.0, stealth assassination 0.33,
  blended 0.13; searching a stalking zone adds up to 1.5 m. MaxUpdatePerFrame 20.

## Meter [V, disasm 0x131F54D..0x131F5BC]
meter += dt * rate / (InvestigationTime * custom). InvestigationTime 5 s, cooldown 5 s. rate = 0x1314AE0.
- Distance steps (0x17269A0, step table, not a curve): <3 m 6.0, <6 1.7, <10 1.3, <14 1.0, <18 0.7.
- High profile 3.2: only above 2 m/s; 1 + 2.2*(dot+1)/2 of heading vs direction to guard (0x1325400).
- Weapon drawn, water, narrow object, climbing, rooftop, in conflict, covert: all wired in code, all shipped at 1.0.
- +0x16C (0x13255D0, alert-state value) and +0x17C: values not read.

## Losing guards [V data, names from reflection]
Chase radius 45 m, give up 52 m for 3 s, max unseen 4 s (2 s in stalking zones), vanish search 15 s, search limit 10 s.

## Negative: no light, night, posture or footstep-noise input to the guard meter
METHOD fields of PerceptionValues/DetectionValues/PerceptionSettings + all writers of CRLDetect +0x15C..+0x184 found in the
0x1310000-0x1347000 band. COVERED SP. NAMES Light/Night/Crouch/Noise/Hear over 6,067 classes. SKIPPED reaction kits, sound events,
virtual calls. Hearing exists elsewhere (whistle, FootstepsRangeOnRooftop, HearFriendlyFireRange), values not read.
