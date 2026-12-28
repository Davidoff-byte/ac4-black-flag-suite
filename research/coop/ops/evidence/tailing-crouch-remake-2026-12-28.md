# Resynced stealth changes in Black Flag: tailing, crouch (2026-12-28, static only, nothing seen in a running game)

Binary: AC4BFSP.exe (base 0x400000). AC4BFMP.exe not checked. Data: every Steam base-folder DataPC*.forge; dlc_10 (Freedom Cry) not covered.

## Tail / eavesdrop steps
51 coordinator records (class 0984415E): 36 GcLTail (F2E2984A) + 15 GcLEavesdrop (C27852B3), in 16 `DataBlock_*_Body` entries.
List: ac4stealth/steps.txt. Two of the tails have "Eavesdrop" in their name.
- GcLTail body at `o`: u32 nav speed, bool acrobatic, u32 LostNPCsAllowed, bool EnableFOVFailure (o+9), f32 FOVFailureTime, PreDelay, FailureDistance (o+18), HFOV, VFOV, bool CheckLOS. Retail distance 50/70/80/275 m, time 20/30 s.
  0x1C26100 fires the fail event [0x4E3C208] past FailureDistance; 0x1C0ADE0 starts the lost-sight failure only with EnableFOVFailure (+0x201).
- GcLEavesdrop at `o`: f32 desync time (10), constraint (0), warning (5), success threshold (65), key info threshold (75), u32 interruptions (2), f32 far warning (30), NPC lost (60).
  0x13FFA90 time outside; 0x13FF8B0 interruptions and missed% >= 100 - threshold; 0x13E9420 needs warning < desync.

## NoTailFail pack (ac4stealth/make_notailfail.py, verify_notailfail.py)
Tail: EnableFOVFailure 0, FailureDistance 275. Eavesdrop: desync 100000 s, threshold -1, interruptions 1000000, NPC lost 275.
Ships the 51 records as single files; ModPackages (stub at 0xA53E1C) swaps them for the copies inside the blocks, as Combat Presets does.
The stub ignores a record's own load condition. Checked 16/16: each step's condition is only the data layer the World record pairs with its block.
That the block loads only with that layer is read from this pairing, not traced in code.
verify: PASS, 51/51, only the named fields differ from retail. In game: UNVERIFIED (behaviour when the target is far away or streamed out too).

## Crouch
- Community Patches' Cheats module has ToggleCrouch (key 67 = C). It raises m_StalkingZoneCount, m_StalkingClipCount and AllowFast (IHuman+811/813/815 dwords), not the "blended" counters (+812/+814).
- IHuman slot +728 IsStalking 0x169AF80, slot +732 IsStalkingBlended 0x169AFB0. sub_1AE4B80 sets hidden bit 10 (sight range x0.13) only when blended. So the C crouch does not lower visibility.
- Data route: ActionStalk (AAA90C63). METHOD record-body search; COVERED DataPC, extra, extra_chr, patch, Havana; NAMES ActionStalk, AssassinAbilitySet: 0 instances. UNPROVEN beyond that; no crouch button in data found.
- Night/light and footstep noise as meter inputs: none found, see guard-detection-model-2026-12-28.md.

## Correction: crouched visibility IS possible as data (supersedes "needs code")
- 0xFFD6C0: at 0xFFD821, a target with state bit 10 off, not blended, not in a stealth assassination, whose IHuman slot +736 (0x169AFE0, m_StalkingZoneCount > 0) is true gets
  PerceptionSettings+0x9C = StalkingZoneHighProfileRangeModifier. Retail 1.0. Slots checked: call [vtbl+0x2E0] at 0xFFD844.
- Community Patches SetIsCrouched sets m_StalkingZoneCount, so C-crouch in the open takes this branch. Also covers Edward inside a bush while not hidden.
- D:\AC4-STEALTH: value 0.5 (18 m guard -> 9 m) in record 0x1a00b1562 of the two packs that ship a bootstrap (FcWheel, MapCreatorMap).
  ac4stealth/crouch_sight.py + verify_crouch.py: both PASS, only that float differs. In game: UNVERIFIED. The 5 s meter's distance steps are unchanged.
- Rebuilding either pack from its own tool puts 1.0 back.

## CrouchPad module: crouch on right stick press (code, krys approved for AC4-MAIN)
- Centre view: PolarControlsModifier (vt 0x1E72268) input update 0x7D5D90 calls ResetReader (+0x40) slot 8 at 0x7D5F6B; non-zero -> 0x5323F0 (reset). ResetReader = PadButtonReader Buttons [15] (StickRight), Action 0 (just pressed, 0xA38E50) in every decoded camera that has one.
- Keyboard: StickRight is bound to DIK 46 = C in DefaultBindings, the same key as Community Patches' crouch. Hence the XInput check, otherwise C would toggle twice.
- Human+0x10C is the IHuman interface part (SDK m_StalkingZoneCount 0xDB8 = IHuman +0xCAC). Counters are changed with the game's own 0x169AE90/AEB0/AEF0/AF20 (clamped at 0).
- Free roaming cameras only (vt 0x2727BC8), minus an id list (swimming, haystack, mines, harpooning...). Fight, lock and helm cameras keep centre view.
- Source D:\AC4-STEALTH\src\source\Modules\CrouchPad, build D:\AC4-STEALTH\build.bat. Checked: original bytes, imports/exports, disassembly of the built function. Not loaded in a running game yet.
