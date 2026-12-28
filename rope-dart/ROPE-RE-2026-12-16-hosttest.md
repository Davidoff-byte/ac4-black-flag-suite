# Host test 2026-12-16 (data only, no hooks)

Pack: tools D:\AC4-ROPE\data\host_probe.py -> Mods/RopeHostTest/DataPC_RopeHostTest.forge (override of
CHR_P_EdwardKenway_Default 0x2c0a3fce0 in DataPC_extra_chr.forge). CHR_P_BaseEntity_Male 0x1917a360 Components
14 -> 15 (new DominoComponent first, AIScriptInstance 0x3FAC4D0003, AlwaysUpdate=1 Enabled=1), plus an appended
DominoScriptDefinition 0x3FAC4D0001 (ports In/Out, nothing else). Both decode back with dec.py, REMAINING 0.

Test copy D:\AC4-ROPE\game: CP copied from AC4-MAIN (ZZ_AC4Mods off), AC4Coop.asi from AC4-MAP only as boot harness.
Oracle (written before the run): tools/live/hostcheck.py (read-only RPM). Player = World(0x2AC1630+80) ->
[+510*4]+4 table [*(0x4DD5EDC+4)] (decompiled 0x54D4D0/0x70E810/0x736540). Components SmallArray +0x60.

RUN pid 8000, pack in: CP log "Opened 1 mod forges". Player component #1 vt 0x01E66A40 = DominoComponent (class map
row, known.py). Its instance's ScriptDefinition ptr -> object with id 0x3FAC4D0001 at +0x0C = OUR script.
c+0x48 = 01 01 (AlwaysUpdate, Enabled). c+0x18 (instance State) 0, c+0x120 (component State) 0. PASS (host).
CONTROL pid 21720, pack moved out: "Opened 0 mod forges", 34 components, no vt 0x01E66A40. (Boot press failed
in the control so the game state may differ; the absent vtable is what matters.)

Verdict: an outfit datafile override CAN give Edward a Domino script, no code. NOT yet shown: that the script
EXECUTES (empty script has no effect). Next oracle: script with an observable effect (move the player).

# Execution test 2026-12-16 (data only) - PASS

Pack: D:\AC4-ROPE\data\move_probe.py -> Mods/RopeMoveProbe. Script 0x3FAC4D0101: In anchor -> SetEntityPositionOperator
(template SHP_SHR_Elevator_Group 0x7c9277370 @0x4538; PositionOperation 2, OrientationOperation 5, TargetPosition
DominoDynamic Vec4 (0,0.02,0,0)), its Out re-triggers its own In. Entity pin <- script argument <- component parameter
Generator=1 (Stele template). Encoded with tools/dom/ll.py (lossless codec; enc(dec(x))==x on the Stele script).

Two build bugs found on the way (both crashed in LoadingThread at 0x7841EC, string alloc in DominoScriptObject.Text reader
0x499520): (1) an embedded holder element needs the u8 flag before its id (0x9FBDA0: 1 global, 0 local) - whether a
property carries it depends on the property (ConstantData 0x2000281 has none), so templates' bytes decide;
(2) duplicate object id (port id == script id). Fixed both.

CP modules for the run: ModPackages, WindowMode, CrashHandler, DebugTools, OfflineSaveFix, ZZ_AC4Mods (ASI loader for the
AC4Coop boot helper only). CP's Domino module OFF.
Oracle (tools/live/drift.py, read-only): player GlobalMatrix translation (+0x40) sampled 1/s for 10 s, no input.
 PACK  pid 10636 in world (58 chars, pos -4011.56 4085.93): moved 13.15 m in 10 s  -> PASS
 CTRL  pid 25924 in world, pack removed ("Opened 0 mod forges"):       moved  0.00 m in 10 s
 (also at the title screen with CP Domino on and off: 28.59 m and 11.96 m vs 0.00 m control)
Rate ~1.2 m/s = 0.02 m x 60 fps: the self-loop runs once per frame, no same-frame runaway.

VERDICT: a Domino script shipped only as data (outfit datafile override) RUNS on Edward with no hooks. Generator=1
does feed the owner entity (the move needs the Entity pin; it moved the player).

## Test 3 (2026-12-16 evening): a swing rope spawned by data alone, and Edward swings on it - PASS

Build: `data/spawn_probe.py` -> Mods/RopeSpawnProbe (Edward datafile override, no code). Script 0x3FAC4D0201:
In anchor -> SpawnOperator (Flag_Destroy template, Mode 0, alias selector fed by a script argument filled by the
component parameter DominoEntityAliasSelector{EntityAlias 1}) -> Out -> SetEntityPosition marker loop on Edward.
The component carries a DominoSpawningSpecification (SHP_FRG_COM_Flag template): BindToAlias 1, PositionType 1,
LocalSpawnPosition (0,1,0), LocalSpawnOrientation (0,1,0,0), EntityPack = our ObjectPack record 0x3FAC4D02F0
{Objects: [our rope]}, TemplateEntity = our copy of Jackdaw rope 01 (6 records copied from SHP_BRG_Jackdaw, 174 object
ids renumbered to 0x3FAC4D1000+).

Bugs on the way (each one run):
1. ObjectPack pointing at the retail rope 0x8329d7bbb: crash 0x7D6BF3 (writes obj+0x58 of a null object: the Jackdaw
   datafile is not loaded with Edward). Fix: ship the rope inside the pack.
2. Copy crashed at 0x7841EC (string length garbage, sub_52F800 -> sub_9F88A0): the id renumber matched non-id byte
   pairs `9ade9f65 01000000` and `00000000 06000000`. Fix: id = u64 0x6..0xF_xxxxxxxx with low 20 bits non-zero,
   followed by a reflected class hash.
3. Rope spawned (9th entry in the world's swing rope list, 1.00 m in front of Edward) but no grab: matrix rows NaN.
   LocalSpawnOrientation is a direction, not a quaternion: (0,0,0,1) -> NaN. Fix: retail (0,1,0,0).
4. First spawn try listed no rope; adding the component parameter Generator=1 (owner) made it spawn. Which of the two
   changes did it is not isolated [U].

Oracle: tools/live/ropecheck.py (rope listed within 5 m of Edward) + tools/live/grabwatch.py (comp+0xB8 non-zero).
- [L] pid 26172: rope comp 2fc79a50 at (102.76,-73.82,2.21), rows = Edward's (row1 (-1,0,0)), start (0,-0.39,7.09).
- [L] Walking into it at speed 0.5: no grab (twice). Running (stick forward + RT) into it: in-use 0 -> 1 -> 3, Edward
  lifted to z 4.56 and swung from x 103.4 to 98.7, released, landed at 92.4. PASS.
- Control: runs without the pack list 8 ropes (the Jackdaw's), none near Edward.
Verdict: spawning a grabbable swing rope needs no hooks.

## Aimed rope, data only (2026-12-16 evening) — data/rope_aim.py, Mods/RopeAim

- Pad::PadButton by live probe (PadInputOperator mode 0, LocalOffset ladder): Y 2, d-pad down 4, left 5, right 7, LT 10, LB 11, RT 12, LS 14. LT/RT: one press = one step (2.75 m = i 10, 3.25 m = i 12). [V live pid 6972]
- Gate: PadInputOperator ButtonInputMode 1 (template TST_FPP_SGY_Docking): Out = 'Started Holding', Else = 'Stopped Holding'. LT hold Out -> RT pad In; LT Else -> RT pad StopWait + LT In. Live pid 26040: RT alone 0 ropes, LT alone 0, LT+RT 1. PASS
- RaycastOperator execute: vtable 0x26A0C10 slot -> sub_1218B40 (ports by state +372: 3 Hit, 4 NoHit, 1 Denied); cast in sub_1201900: sub_6308F0(world, start +192, dir +208, len +176 (default 10.0), allHits=1, anyFacing=0) -> sub_630600; hit = cast true and hit count > 0. Ray object +224 built by sub_633540 (default layer 0, default world filter, same as pilot's ray). Only difference to pilot's ray: allHits=1.
- Live: ray honours length (down 1 m miss, 2 m hit at ~1.5 m) and measures distance right ((0,1,0) wall 5.88 m picked the 6 m template). But it misses walls pilot's ray hits (315 deg 6.02 m, 45 deg 6.4/14.2 m, 35 deg-up 13.3 m) with the same start. Cause [UNPROVEN]: allHits collector path (sub_48E0C0 not read to the end). Fallback: no hit at any angle -> 12 m rope at 50 deg.
- SpawnOperator: an alias that is still out does not spawn again (live: 2nd/3rd press nothing). Mode 1 with an unbound alias constant or empty Entity never fires Out (flow stalls; live pid 1880). Fix: float FIRED var (Add_Float 1+0 after each spawn), Compare FIRED > 0.5 -> mode-1 remove LAST (Entity pin) -> aim; else straight to aim. Live pid 15584: presses 2 and 3 each replace the rope (entity 381e0ef0 -> 381d01b0), 1 rope at a time; grab of the replaced rope PASS (inuse bits set, Edward swung 103.0 -> 98.45).
- LT in this save shows no zoom (no tool equipped/unlocked); Y opens the treasure-map prompt here. The zoom is the game's own tool aim, so it appears only with a tool equipped [U].
- INVISIBLE EDWARD (fixed): any override of CHR_P_EdwardKenway_Default from Mods (even an unchanged raw copy, pid 11228) leaves Edward without a body (weapons still drawn): the engine looks for the datafile's prefetch companions (71 files, 22 MB, all in DataPC_extra_chr.forge) only in the forge the datafile came from (same as ac4map 2026-12-15). rope_aim.py now carries them raw; pid 3780: Edward visible, L2+R2 rope still spawns. Index name hash (+4 of the info slot) ruled out (pid 14412). Pack holds Ubisoft files: personal use, do not share.
- First L2+R2 press after boot spawns nothing (seen in 3 runs); later presses work. Not investigated.
- PAUSED 2026-12-16 21:18 (krys: pause all work). State: L2 gate broken. Build v-flowgate (hold Out -> R2 pad, Else -> StopWait) fired on R2 alone after any earlier L2 (= Shift on M&K fires). v-flag (AIM float set by looping hold op) and v-check (R2 -> hold op on L2 -> Out fire / Else re-arm) both fire nothing (pids 23184, 21480). Edward visible with companions (pid 3780). Next: find how the hold op behaves (wait-for-start vs condition) from its code or a probe; option: drop the L2 gate. Nothing installed in AC4-MAIN. Test copy holds the v-check pack.
- krys 18:17Z: with the companions pack Edward is a GREY model and smoke particles look very bad. Lead (coordinator): ac4map fixed grey island objects from Mods packs on 2026-12-15 (materials/texture refs not resolved in the pack) - read its packing code first. Not investigated (paused).

## 2026-12-26 grey Edward + smoke FIXED, L2+R2 gate FIXED (data only)
- Test copy rebuilt (the Dec 19 cleanup had removed it): data/tmp/mkcopy.sh, forges hardlinked from AC4-MOVESDK\game, own files from AC4-RE\retired-copies\ROPE-game-own-files.zip.
- Grey Edward / bad smoke: cause = the 71 prefetch companions carried under retail ids (a Mods forge file replaces that id for everything, ac4map evidence). Fix = data/carry.py (port of ac4map modmap.rs carry()): the full companion closure (136 files, all in DataPC_extra_chr.forge; 71 direct + 65 nested) gets new ids from 0x3FAD000000, records inside multi-record files too (371 ids), prefetch lists rebuilt (ascending), every u64 mention replaced; TextureMap: own id at body+1 only. Forge 72 MB.
  Live pid 14860 vs control 12516 (no mod), same spot: Edward textured in both; smoke grenade cloud the same brown dust in both (smoke-with-mod.png / smoke-without-mod.png). Oracle strength: "looked at it" with a control.
- Gate: ConditionOperator run = sub_74CDE0 (PadInputOperator vt 0x1E658C0, ctor 0x6F6EC0, size 0x98). +0x30 ConditionMode, +0x34 ElseMode, conditions +0x8C/+0x92, a4+96 first-frame flag (never fires on the first frame), a4+88 per-condition previous state. ConditionMode 2 = fires only on a false->true change seen after the run starts; 1 = fires while true. Fires one port then ends (status 0) -> needs re-arming. DominoPadInputCondition (ctor 0x56B600, +0x10 Button, +0x14 flag) functions: 0x936AD430 -> sub_56B690 -> sub_A38DF0 = button down (level); 0xAD5A3A6D -> sub_56B700 -> sub_A37B40 = down for >= t s (level).
  So the v-check (R2 pressed -> L2 check) never fired: L2 was already down when the check started (mode 2). PLUS a builder bug: with the gate on, had->uns/gepo links were on the else line (no path to the spawn). Fix: L2 check ConditionMode=1, links always.
- Live pid 35424 gate_test6 (Edward re-placed with a new heading before each input so a real throw lands at a new spot): 12/12 PASS (R2 alone 3x no rope, L2+R2 9x new rope). Earlier "drops" (gate_test3-5) were the oracle: remove+respawn reused comp/entity addresses at the same spot.
- Not checked: which M&K key is pad button 10 (L2). Shift = 12 alone no longer fires.

## PAUSED 2026-12-26 (krys: "stop the data work for now")
- Done: grey Edward/smoke fix (carry.py), L2+R2 gate 12/12 on D:\AC4-ROPE\game. Nothing installed into D:\AC4-MAIN.
- In progress: D:\AC4-ROPE\mainmirror = copy of AC4-MAIN\game (forges/big files hardlinked) with AC4Rope + AC4Hotswap moved to mainmirror\removed and Mods\RopeAim added. One boot (pid 17040): alive at 40 s, 20 mod forges opened, but the process was GONE when I went to close it (crash or exit, cause not read); pilot boot did not attach (pilot section not opened, AC4Coop.asi probably not loaded beside AC4Main), so "reaches the world" is NOT verified. Next: boot it by hand or fix pilot attach, then install (backup first).
- Healing (krys: in-game feature on the game's own HUD; drop hot-swap): no Domino operator/function found that changes health (operators searched by name in SP exe: only Get*Inventory, LifeCondition/HealthCondition reads). Not started beyond that.

## 2026-12-27 krys test in MAIN: FAIL
- Edward (in a custom outfit) had no head (only eyes/teeth) and flat hood fabric. Cause [U, consistent]: the outfit builders name Edward's head/hood/hair files by retail id; my Edward override now prefetches re-id'd copies, so the retail files are never loaded. Carrying them under retail ids = grey Edward (12-16). => overriding Edward's datafile is a dead end for packs that coexist with outfits. Next: host the rope script on another always-loaded datafile (no Edward override).
- L2 + R2 do nothing while the rope dart tool is equipped (the game's tool aim/throw owns those buttons then?) [U].
- Reverted: AC4Rope.asi/.ini copied back into MAIN plugins; Mods\RopeAim still there (locked while krys's game ran) -> must be moved out after the game closes.
- krys: only the custom Dark Templar outfit breaks. Checked (dtcheck.py): its builder CHR_P_EdwardKenway_TemplarArmor_DarkTemplarSlot (Mods\DarkTemplarSlot) prefetches 55 files by retail id, 48 of them are files my rope pack renames (eyes, hair, Edward fabric/leather maps, FX pack...). It carries none of them itself: it works in retail only because Edward's own datafile already loaded them. With the rope pack only the renamed copies are loaded -> missing head, wrong hood material. Fixes: host the rope off Edward (best), or have Outfit Studio carry its own companions under own ids.
- 2026-12-27 krys closed main: MAIN reverted (AC4Rope back, RopeAim in backup\20261227-roperdata-removed). krys said "do both" and tests by hand: "Launch Rope + Outfit Test.bat" -> mainmirror = current MAIN + main's saves + Hotswap, minus AC4Rope and the pilot, plus RopeAim NOPREFETCH (data/out_nopf; prefetch companion list empty, nothing carried) and DarkTemplarSlot rebuilt by data/outfit_carry.py (110 files, own ids 0x3FAE...). NEITHER pack has run in game yet. Oracle: Edward visible + textured in a retail outfit AND in Dark Templar; L2+R2 throws.
- The 12-26 mirror's saves were rewritten 16:09, ~7 min after its 16:02 boot, so it probably got in game without Hotswap and was closed, not crashed [U].

## 2026-12-27/28 krys hand test of mainmirror (no-prefetch rope + self-contained outfit)
- PASS: Dark Templar normal (outfit_carry.py works). PASS: L2+R2 throws, rope dart equipped or not. FAIL: Edward in the game's own outfit invisible except equipment, eyes, teeth -> an EMPTY companion list is not an option; back to carry.py (re-id), which is safe now that the outfit carries its own files. Combination not run yet.
- FAIL (krys): no pistol-style aim; the rope hangs where Edward faces, attached to nothing.
- Hanging rope = my 12 m fallback (breaks krys's 12-13 rule "the top must attach to something"). Removed: no hit -> FIRED=0, re-arm, no rope (FALLBACK=1 restores). Build data/out_nofb (re-id + no fallback). NOT run.
- CORRECTION to the RaycastOperator lines above: the filter is NOT default/0. Start sub_1201700 calls sub_620E40(1, 0) = layer 1, hard-coded [V]. pilot.py and the code rope use 11 (static world). Probable cause of the missed walls [U: not A/B tested]; no data field sets it (RaycastOperatorData: Start, Direction, RayLength, HitEntity, HitPosition).
- RaycastStart/Direction also accept an Entity handle (class 0x0984415E; start = sub_413460, direction = sub_425B70) [V].
- CameraOperator: Mode, TargetTrackerEntity, CameraHolder, ports Start/Stop/Completed/Reverted -> can set a camera (a zoom while L2 is held may be possible [U]), outputs nothing.
- Camera direction into a script: none found. METHOD: *Operator names in the exe strings + reflected fields of the camera/position operators. COVERED: SP exe, 147 operators by name. NOT covered: MP exe, condition classes, variables fed by components, whether an entity follows the camera. = UNPROVEN, not impossible.
- Next when krys closes the copy: put out_nofb into mainmirror\Mods\RopeAim.
- 2026-12-28 krys: keep the code rope. Data-only rope stopped here; out_nofb never run.
