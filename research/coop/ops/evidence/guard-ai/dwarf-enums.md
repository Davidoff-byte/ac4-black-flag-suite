# PS3 DWARF enum names for numbers used in the guard-ai evidence (2026-11-15)

Source: `D:\Games\acbf_ps3_gold\scimitar_final.elf` (PS3 gold debug build, DWARF), read with pyelftools by global DIE
offset (index: `ops/evidence/ps3_structs/index.tsv`, rows with tag DW_TAG_enumeration_type). These are **PS3 names**:
a PC value gets a name only as a lead, tagged "consistent" where every PC observation in our evidence agrees with it.
None of this is VERIFIED on the PC binary.

| PC number in our evidence | PS3 enum (cu, DIE) | name | consistency with our PC evidence |
|---|---|---|---|
| fighter status REC+0x2C = 1 / 2 | `FighterStatus` (277, 0x4A7298E) | 1 Active, 2 Chasing (0 Invalid, 3 Blocking, 4 SearchingIntercept, 5 SearchingSearch, 6 SearchOver, 7 LowMoraleFear, 8 Update, 9 OffFight, 10 Incapacitated) | consistent: status 1 = CLFight / fighting, status 2 = CLInterceptEntity (fightmanager.md) |
| behaviour/nav order *(*(svc+0x84)+0x20) = -2 / 0 / 2 / 7 / 17; nav svc vt+92 == 8 | `NavigationContextID` (13, 0x4F2A00) | -2 INITIALIZATION, 0 CtxCasualNav, 2 CtxFightDefaultNav, 7 CtxInterceptNav, 8 CtxFormationNav, 12 CtxFightWithStrategiesNav, 13 CtxFightForArchetypesNav, **17 CtxFightNPCvsNPCNav** | consistent: puppet order -2 "never installed" = INITIALIZATION; player idle 0 = casual; fight 2; status 2 guards in 7 = intercept |
| target C17 vt+1200 (attack-token gate, `sub_14BCB10`) | `FightStage` (276, 0x4875E54) | 91 stages, e.g. 2 Idle, 3 Strafe, 7 NormalAttack, 39 NotInFightStance | consistent: the two gate sets are exactly the attack and counter stages (decision-tree.md §1) |
| target C17 vt+2756 (`sub_1608960`, `sub_14BCB10`) | `HumanGroundStage` (276, 0x487B170) | 1 Navigation, 4 Fight, 12 RangeCombat, 19 GetTackled, ... | consistent in every PC use (decision-tree.md §4) |
| conflict | `ConflictState` (277, 0x4A7A464) | 0 InFight, 1 InChase, 2 InSearch, 3 Death, 4 Unknown | not yet matched to a PC field |
| Human context tracks | `ActorContextID` (277, 0x4A6766B) | 4 Ground, 6 InAir, 15 CustomAction, 17 LookAt, 22 UpperBody, 23 BehaviorTransition ... (48) | **not** consistent with "C17 = combat object" if vt+72(n) indexes this enum: n is UNVERIFIED as an ActorContextID |
| fight decision tree kind | `DecisionTree_Sig` (295, 0x6B592DF) | 0 Default ... 10 ElTiburon | matches the PC tree builders (decision-tree.md §2) |
| decision tree actions | `DecisionTree_Action` (279, 0x4E2173D) | 3 AttackNormal, 14 MobileAttack, 16 Charge, 30 OpenDefenseAttack ... | action leaf ids `sub_5470D0(id)` not yet matched |

Lead for F7 (UNVERIFIED): order 17 = `CtxFightNPCvsNPCNav`. `sub_13F22E0` gives order 17 instead of 2 when fm+0x8C8 and
`sub_1529D00` hold. The engine has a dedicated NPC-versus-NPC fight mode; the puppet is a non-player Human, so this path may
be the engine-native way for guards to fight it.

Not solved by the DWARF: the Human statechart state-name hashes (`0xD7B45D84`, `0xABE24C3A`, perception.md) match no crc32
of DWARF identifiers (perception.md METHOD), and DWARF subprograms carry no usable addresses (SYMBOLIZATION-FEASIBILITY.md).
