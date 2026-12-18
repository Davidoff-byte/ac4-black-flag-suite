# Guard fight decision tree: why circling guards never strike the puppet (F7, 2026-11-15)

Binary: AC4BFSP.exe md5 2058342866688f780c8b34526a65bc35, image base 0x400000. IDA 9.3 headless, db copy `D:\ac4ida\a3`
(jobs k01-k08, read-only DBFL_KILL). Enum names come from the PS3 gold debug ELF
(`D:\Games\acbf_ps3_gold\scimitar_final.elf`, DWARF, read with pyelftools). **A PS3 enum name attached to a PC value is a
lead, not a fact**: it is labelled "semantic match" where every PC use of the value agrees with the name, never VERIFIED.

## 1. The attack-token byte REC+0x370 is not strike permission (re-reading of fightmanager.md line 108)

`sub_161ED30` grants +0x370 only while the TARGET's C17 vt+1200 value is in one of two sets. With the PS3 enum
`FightStage` (cu 276, DIE 0x4875E54, 91 values) the sets are exactly:

| PC helper | values | FightStage names (PS3) |
|---|---|---|
| `sub_13DB790` | 5,6,7,8,24,36,42-47,54,82,83 | AttackStart, MobileAttackStart, NormalAttack, AttackComboKill, Deflected, LongSweepAttack, ComboKillStep/Position/Start/Finish/FailStart/FailFinish, SpecialAttackNewExecute, SpecialMeleeAttackHeavySlam, SpecialMeleeAttackPassOver |
| `sub_13E2230` | 9,10,11,33,69,70,72,74 | CounterKill, ContextualCounterKill, DoubleCounterKill, CounterDisarm, CounterActionStart, CounterHurt, CounterThrow, CounterTool |

So +0x370 = "up to 2 fighters may react while the target is **attacking or countering**" (semantic match). Its only
reader `sub_15D0510` is called only from `sub_11DA9F0` (symbolizer label `CustomActionReactionEvent::vfunc_58`, label
unreliable). +0x370 = 0 while the puppet idles is therefore expected and is **not** the reason guards do not strike.
No player-fight control of +0x370 was ever measured (fightmanager.md "player fight should show 1-2 holders" was a guess).

## 2. The decision tree (who decides to attack)

PS3 names: `DecisionTreeManager`, `DecisionTree{Default,Agile,Paranoid,Brute,Swissguard,Leader,Militian,AC3Militia,
AC3RedCoat,Haytham,ElTiburon}::BuildTree`, enum `DecisionTree_Sig` (same 11 kinds), `DecisionTree_Action` (32 actions).

PC tree builders (each is slot 16 of a small vtable; only xref is that data slot):

| builder | vtable slot | tree name string |
|---|---|---|
| `sub_12E01C0` | 0x026AEC78 | "Decision Tree Active Fighter" |
| `sub_144FF00` | 0x026C42E8 | "DT AC3 Red Coat" |
| `sub_17B06C0` | 0x026D1780 | (SKR patterns) |
| `sub_150D3B0` | 0x026CFD40 | "DT El Tiburon" / "DT Agile" region |

Node classes (VERIFIED, dec k02/k03):
- `sub_16E1420(req0, req1, name)` → condition node vtable 0x01E65E28 (ctor `sub_6F9920`), masks at +16/+20.
  `sub_16E1480` = the OR variant (`sub_6F98A0`).
- evaluate = vt+56 = `sub_6F9950`: `if ((node+16 & ctx[0]) == node+16 && (node+20 & ctx[1]) == node+20)` → child +24, else +28.
  vt+64 / vt+72 set the two children; vt+76 / vt+80 read them.
- Sequences: ctor `sub_6F95B0` (vtable 0x01E65D30); "Do nothing" leaf `sub_6F9AA0` (0x01E65E80); action leaf `sub_5470D0(id)`.

Names: `sub_407A00(name)` is called right after the node it names is created (proved by `sub_16E1480`, which registers
its `Source` after setting the masks). With that rule the "Active Fighter" tree reads (k01):

```
CanTakeAction (w0 0x1)  --false--> Do Nothing
  --true--> IsEnemyAttackIncoming (w0 0x2000) / IsEnemyFocusedOnMe (w0 0x200) / IsEnemyOutOfRange (w0 0x100) ...
  TakeAction: "IsTargetBusy OR IsTargetOnGround" (OR, w0 0x10 | 0x40000000)  --true--> Do Nothing
  ... IsTooFarFromDesiredPos ... DoesPacingAllowNPCActions (w0 0x10000000 per the naming rule, UNVERIFIED) --> TakeNewAction --> NPC Attack
  EnemyAttack: IsEnemyOpenDefenseAttacking (w1 0x10); IsArmed (w0 0x80); IsEnemyArmed (w0 0x8000); IsTargetSleeping (w1 0x20)
```

## 3. The decision context: FightTask+128 (w0) / +132 (w1), built by `sub_14BCB10`

`sub_14BCB10` (only caller `sub_14C3FC0` = FightTask slot 25, FightTask vtable 0x026CB008) recomputes the context every tick
(dec k07). FightTask fields used: +12 own entity, +16 own AI obj (own C17 via vt+72(17)), +608 own FightStage of the last
tick, +632 fighter data, +664 target handle, +676 target's AI obj (target C17 via vt+72(17)), +684, +723.
Writes that read the **target** (all VERIFIED as code; puppet values UNVERIFIED):

| bit | set when |
|---|---|
| w0 0x2000 | target C17 vt+1216 or vt+1220 or vt+1208 (and w0 0x400 if target stage == 7) |
| w0 0x200 | target C17 vt+1196 and target's target == me |
| w0 0x8 | target C17 vt+1196 |
| w0 0x800 | target stage 17/18 |
| w0 0x100 | distance² > range² (`sub_14A9780`) |
| w0 0x10 (IsTargetBusy) | `sub_1608960(fm, me, fd)` true, with v157/v160/fd+870 false |
| w0 0x40000000 (IsTargetOnGround) | `sub_15DB5B0(me, fd)` |
| w1 0x8000 | `sub_1608550(task+96, *(task+8), dist, target)` (line of action toward the target) or fm+0x3CD |
| w0 0x10000000 | w1 0x40000, ..., and (v160 or fd+870 or `sub_15DAE00(fm, me, fd, ...)`) |

CanTakeAction (w0 0x1) depends on the guard's OWN FightStage (2,3,17,18 = Idle/Strafe/DefenseIdle/DefenseStrafe), cleared
for own stage 24 / `sub_13DB950` / own C17 vt+644 and in several later branches.

## 4. Lead: the target's "IsTargetBusy" test reads the puppet's Human ground stage

`sub_1608960(fm, me, fd)` (dec k08), target record = fd+64, target entity from its +20 handle, target C17 = AIobj vt+72(17):
- returns 1 (busy) for target FightStage 9/33/74 (unless a tuning byte), 10,77,11,38,13,12,25, 52 (if vt+1152 == 7), 67;
- then reads **C17 vt+2756**: returns 1 unless the value is in {1,4,5,10,12,13,14,15,18} (19: vt+176 decides);
- no C17 at all: busy if `sub_52C2E0(obj,1) == 16`;
- also busy if fm+952 and fm+956 names a different entity, or a nav-world test at the target position (`sub_176D4F0` /
  `sub_1770A40`) hits.

vt+2756 matches the PS3 enum `HumanGroundStage` (cu 276, DIE 0x487B170): the "not busy" set is
{1 Navigation, 4 Fight, 5 PinDown, 10 BlockActor, 12 RangeCombat, 13 GetUp, 14 PreGrabbed, 15 Grabbed, 18 CarryObject},
19 = GetTackled. `sub_14BCB10` uses the same getter on the guard itself with values 14/15/21 (PreGrabbed, Grabbed,
GrabbedFromBehind) and 16/3/13 (GrabbedBreak, Unbalance, GetUp): every use agrees (semantic match, not VERIFIED).

**Hypothesis (UNVERIFIED):** the puppet's Human runs no behaviour (DisablePuppetAI / HybridLoco off-ground), so its ground
track never enters Navigation/Fight; its ground stage is 0 (Invalid) or another "busy" value, every circling guard gets
IsTargetBusy and the tree returns "Do nothing" each tick.

## 5. Cheapest live confirmation (read-only)

Tool: `py -3.14 ops/tools/ftask.py <pid> auto auto 30 <phase1_log>` (scans for FightTask objects whose +12 is a
fight-group member, prints w0/w1 decoded on change). Expected if §4 holds: circling guards show `CanTakeAction TgtBusy`
and never `PacingAllows?`. The puppet's C17 vt+1200 / vt+2756 can only be read in-process (build d734225 logs vt+1200;
vt+2756 needs one more log field).

Live run attempted 2026-11-15 00:26 (pid 28508, build d734225, AutoContinue=1): the game stopped at the main-menu
single-player tile (AutoContinue covers press-start and the save slot only); sending Enter was refused by the session's
permission policy, so no in-world data was taken.

## 6. Live result (run 22156, build 351378b, 2026-11-15): lead refuted, strikes observed
`ops/tools/ftask.py` on 4 guards fighting the held puppet (PuppetNavService=1): `TgtBusy` set in 0 of 115 samples;
w0 0x10000000 (`PacingAllows?`) appeared right before each NormalAttack (FightStage 7) of the attacking guard - consistent
with the naming-rule reading of that bit. 6-7 attack starts per 20 s on the puppet vs 5 per 20 s on the player (positive
control, same session). The puppet's C17 FightStage stays 39 (NotInFightStance). Section 4's hypothesis is therefore
NEGATIVE for this setup (METHOD: live context-word sampling; COVERED: 4 guards, 3 x 20 s; NAMES: the w0/w1 bits listed).
Receipt: ref/AC4Coop-lobby/docs/evidence/f7-strikes-2026-11-15.md.
