# Brain command surface: what outside code can call to make a guard act (static, 2026-11-22)

AC4BFSP.exe md5 2058342866688f780c8b34526a65bc35, image base 0x400000, x86. Database `D:\ac4ida\a3\AC4BFSP.exe.i64`
(DBFL_KILL, nothing saved). Jobs and raw outputs: `D:\ac4ida\a3\jobs\bcs1..bcs8.*` (`bcsq.py` = generic query script,
`bcs1.py` = full slot dump of IHumanGround and CSrvNavigation with depth-1 decompiles: `bcs1.tsv`, `bcs1.dec.txt`).
**Static only.** No game run, no code changed. "VERIFIED" = read in the idb (decompile / disasm / xrefs / bytes).
"LIVE" = an earlier receipt shows it working in the game (cited). Everything else is labelled UNVERIFIED.

Object chain used below (from `do-enter-fight-2026-11-21.md`, re-read in the slot bodies here):
`hg = *(Human+0x720)` (vtable 0x026E8AE8), `ig = hg+0x10` (IHumanGround, vtable **0x026E7DC0**, 841 slots, end at
0x026E8AE4), `helper = *(ig+0x90)` (0xA80 block, lazy), `scope = *(helper+0xC)` (lazy `sub_1D49ED0`),
`fsm = *(scope+0xC)`, `combat = *(fsm+0x74)` (0xEF0 object, lazy `sub_1D3A630`, ctor `sub_1D326C0`),
**intent block** = `sub_1D42020(combat)` = `*(*(combat+0xC)+0x78)` (0xC60 object, lazy, ctor `sub_1D3FE20`).
Every combat slot below loads `ecx = [fsm+0x74]` before the call (disasm 0x1D5041C, 0x1D5065F; bcs2).

---

## 1. The answer to Q7 first: yes, there is one shared request record, and the native guard AI feeds it

### 1.1 The fight intent block (VERIFIED, bcs2/bcs3)
All IHumanGround fight-action slots write the same record in the 0xC60 object; none plays an animation itself.

| off | meaning (from writers and readers) | writers | readers |
|---|---|---|---|
| +0xB30 | target entity ref (`target+0xC8` handle object, refcounted) | 0x1836BB0, 0x1861540, 0x1811930, 0x18116C0, 0x1811810 | 0x184D8E0, 0x184E090, 0x18506F0, 0x1839F70, 0x1872450 |
| +0xB40 | direction vec4 = `combat+0x1A0` (fight-move direction, set by slot 142) or the slot-154 vec | same | |
| +0xB64 | byte "request pending" | set 1 by 0x1836BB0, 0x1861540, 0x1811930, 0x1811810; `sub_18116C0` (slots 157/159) clears it and sets +0xB65 = 1 instead | `sub_1811AB0` |
| +0xB65..+0xB67, +0xB69..+0xB6B | per-kind flags (slot 157 arg -> +0xB67; slot 159 -> +0xB66; slot 154/155 bool -> +0xB6A) | | 0x1839F70 (+0xB65/+0xB66) |
| +0xB6C | int argument (slot 546 passes it; native passes 7) | 0x1811810 | |
| +0xB70 | **combo count** (slot 160, clamped to `sub_184B2C0(combat+0x1D8)+1`) | 0x1861540; 0x1836BB0 writes 1 | decremented by state-188 entry `sub_1862ED0` and state-178 entry `sub_1868A50` |
| +0xB74 | combo end condition (slot 160 arg 3); 0x1836BB0 writes 2 | | 0x184D8E0 |
| +0xB78 | slot 160 arg 4 | | |
| **+0xB7C** | **request kind; 34 (0x22) = generic / cleared** | 0x1836BB0 writes its last arg; every other writer and every reset writes 34 | `sub_1811AB0`: pending only if kind == 34, or kind == `combat+0x1D8`, or +0xB80 set |
| +0xB80 | mode byte (0 = attack/combo, 1 = fight-movement request from slot 156) | | 0x184E090, 0x184E190, 0x18506F0 |
| +0xB88.. | request timer armed with **0.65 s** (`flt_2A0D434` bytes `66 66 26 3F`) | all writers | tested by `sub_1811AB0`/`sub_1872450` only when `(entity+0x9C & 7) == 1` and byte +0xBA0 set |

Gate inside the writer `sub_1836BB0` (slots 152-155): it returns without writing while `+0xB7C != 34`, i.e. while a
non-generic attack is still pending; and when a request is pending with +0xB80 set (and not expired) it writes only if
`*(entity+0x6E8) == 59` (VERIFIED, decompile bcs2). `sub_1861540` (slot 160) refuses while `+0xB64` is set,
unless +0xB80 is clear or (player category and timer expired) (VERIFIED).

### 1.2 Who consumes it: the Ground chart, on its own tick (VERIFIED, bcs3/bcs8 + `statechart-ground-states.tsv`)
- Ground state **168** (leaf under 163 fight / 166 / 167; entry `sub_18503F0` resets the block) has reaction
  `168 -> 173 (attack) <- sub_1850830`; `sub_1850830` calls the pending predicate **`sub_1811AB0`** (xref 0x0185083C).
  `168 -> 209 <- sub_18506F0` reads +0xB80 and the target (fight-movement request).
- `sub_1811AB0` has **39 callers**, all transition predicates in 0x1813xxx-0x1863xxx plus four FightManager-band readers
  (`sub_15C4110`, `sub_15C4170`, `sub_15D78D0`, `sub_15E1120`).
- Combo steps: entry of state **188** = `sub_1862ED0` (jump-table case 188 of `sub_1D5E6E0`, 0x1D5EF44) and of state
  178 = `sub_1868A50` (case 178, 0x1D5EED2) decrement +0xB70. Exit of state 214 = `sub_1872450` (case 214 of
  `sub_1D5A900`) clears the block when the target ref is empty.
- So the animation and the hit timing come from the Ground chart's attack states (173/188/...), which are data. The
  intent block carries **no animation id and no start time**. What a caller chooses: target, kind, combo count, end
  condition, mode, direction.

### 1.3 The native guard brain uses exactly this surface (VERIFIED, bcs6/bcs7)
`FightTask` (vtable 0x026CB008) has a secondary vtable at +0x18 = **0x026CAFFC**; its slot 0 is **`sub_14BE2A0`**
(only xref: data 0x026CAFFC). The decision-tree action executor `sub_14A98F0(action)` calls
`action->vt[9](FightTask+0x18)` (callers: `sub_14B71A0` x3). `sub_14BE2A0(ecx = FightTask+0x18, action)` switches on
`action+8` and calls the guard's own IHumanGround (`AIobj->vt[72](17)`) slots. Case numbers match the PS3 DWARF enum
`DecisionTree_Action` (cu 279, DIE 0x4E2173D, read 2026-11-22 with `ops/tools/dwarf_enum.py`) case by case
(semantic match, not VERIFIED names):

| action id (PS3 name) | PC call in `sub_14BE2A0` | IHG slot(s), args |
|---|---|---|
| 2 WaitFullTurn | `sub_408D70(random 0.2..1.0 s)` | none (timer) |
| 3 AttackNormal | `sub_14BDFE0` | **155 (target, 0, 34)** |
| 6 GetHit, 7 Deflect | `sub_14A96E0` | 189/190 or 191/192 (Can/Do pairs, no args) |
| 8 DodgeAttack | `sub_14B75D0` | 155 (target, 0, 34) + `sub_15C57E0` |
| 11 InterruptAttack | `sub_14A96E0` then | 155 (target, 0, 34) |
| 15 Block | `sub_14AFAF0` -> `sub_14A96E0` | 189/190 or 191/192 |
| 19 StepOut / 20 StepAttack / 21 StepAttackCombos | | 241 Can, **242 Do (target, 0)**; then 155 / 160 |
| 22 AttackCombos, 23 DisarmAttackArmedOrCombosAttack | `sub_14BE080` | **160 (target, n, 1, 0)**, n = random 2..5 from the LCG at `dword_4DD992C` (range by `FightTask+0x2A0` and archetype flag 0x40000) |
| 24 GrabFromBehind | | 158 Can (target), 159 Do (target) |
| 26 ThrowSmokeBomb | | 533 Can (0), 534 Do (0) |
| 27 ThrowKnife | `sub_14AFAA0` then | **546 (target, 7)** -> `sub_1811810` writes +0xB6C = 7 |
| 28 Assassinate | separate path (vt+72 of the guard's AI object, `sub_1411E80`) | not traced |
| 29 FrontGrab | | 157 (target, 1) when the target's HumanGroundStage != 27 |
| 30 OpenDefenseAttack | `sub_14B7460` | 156 (target, 0) |

Argument counts match each slot's `retn` (155 `retn 0Ch`, 160 `retn 10h`, 156/157/546 `retn 8`, 158/159 `retn 4`), which
confirms `vt[72](17)` returns the 0x026E7DC0 interface on this path. Other native callers (mov+call pattern, bcs6): slot
155 from `sub_15DBF70` (FightManager band), `sub_156C5B0`, `sub_1555370`, `sub_17686D0`; slot 160 from `sub_15DBF70`;
slot 106 SetFightFocusTarget from `sub_14C3FC0` (FightTask update), `sub_156CB00`, `sub_13F2470`; slots 156/157 from
CSrvNavigation `sub_1786060`; 152/153/155/156 from `sub_1AE7C10`/`sub_1AE9050`/`sub_1AE8AA0` (player-side band, owner
UNVERIFIED).

### 1.4 What this means for a brain
- **Lowest practical level with explicit choice = the IHG fight slots with the native arguments** (table above). Call
  them on the guard's own `ig` on both machines with the same values. This is exactly what the native FightTask does.
- **One level up**: `sub_14BE2A0` takes a decision-tree action id (0..30). It needs a live FightTask on that guard
  (built only by the conflict bundle `sub_13B8010`), and it **consumes the shared LCG** (`dword_4DD992C+4`) on every
  call and again for combos (0x14BE2E2..., 0x14BE1D5...). A brain that wants both machines identical must not use it:
  call slot 160 with an explicit combo count instead (determinism hazard VERIFIED in the decompile; effect on other
  systems UNVERIFIED).
- **No lower queue with animation ids + start time was found.** METHOD: every instruction (any mnemonic, read or write)
  with displacement 0xB30/0xB64-0xB67/0xB70/0xB74/0xB7C/0xB80/0xB81, full image (`anydisp`, bcs2: 131,658 functions,
  506 hits), plus xrefs of every writer. COVERED: the request record and all its writers/readers listed above. NOT
  COVERED: base registers pre-offset by `add`/`lea`, memcpy, undefined code bands, the ActionComponent layer
  (`SetTargetAction` 0x6625D0, which plays an alias but is not the fight logic). NAMES: none. Verdict: **UNPROVEN** that
  no such queue exists; proven that this record has no anim-id or time field.

---

## 2. Command table

Convention: all `__thiscall`, `ecx` = the object named; `retn N` read from the body (bcs1.tsv). "Gate" = what the slot
itself tests. "SM dependency" = whether it needs the guard's own state machine to have ticked.

### 2.1 Move (CSrvNavigation, `svc = *(AIComponent+0x94)` = `*(*(entity+0xE8)+0x94)`, vtable 0x026F4B70)
| command | VA (slot) | args | preconditions | SM dependency | verified |
|---|---|---|---|---|---|
| set nav order / context (0 casual, 2 fight, 7 intercept, 17 NPC-vs-NPC) | `sub_1780610` (16), `retn 10h` | order, a3, skipIfSame, out | svc started (ctx at svc+0x84) | creates the order state now; the state's per-tick update needs the svc statechart running | decompile j01 (combat-nav.md); LIVE as the engine's own call |
| **stop / cancel navigation** | `sub_17806D0` (17), `retn 4` | bool | svc started | none beyond the svc | VERIFIED bcs1: `sub_649380(*(ctx+0x14))`, clears svc+0x8C bit 0x20, optional `sub_412FA0(svc+0x160)`. Name = MP slot 17 NavigateCancel (lead) |
| **navigate to position** | `sub_1793650` (49), `retn 30h` | (Vec4* pos, NavigationSpeed 1..8, bool, bool, float, bool, Vec4*, Entity*, float, ctxId, float, float); template from engine caller 0x01282FD0 | svc started (`[Coop] PuppetNavService` = `sub_A011D0(svc)`); `[[svc+0x84]+0xC]+0xC8` non-null (crash 7432) | nav state update (`sub_659C90` via vt+104) must tick | **LIVE** on the puppet with its behaviour enabled (native-replica-2026-11-15.md, runs 25508/28064). Behaviour-disabled guard: UNVERIFIED |
| navigate to entity | `sub_1793790` (50), `retn 1Ch` | (Handle*, ...) returns 5 if handle null | as 49; target nav svc +0xA != 0 (gate C2 `sub_512160` 0x005121B7) | as 49 | decompile j19 (combat-nav.md) |
| timed navigate-to-entity wrapper | `sub_1780950` (53), `retn 18h` | 5 args + out | refuses (out = 6) until timer svc+0x98 elapsed, then calls slot 50 | as 49 | VERIFIED bcs1 |
| navigate with path-state checks | `sub_17AE380` (52), `retn 30h` | 11 args + out | flags svc+0x8C bits 4/8/0x10/0x20 | calls slot 49 | VERIFIED bcs1 (body), name UNVERIFIED |
| **direct steer + face** (no path) | `sub_179E260` (54), `retn 1Ch` | (Vec4* toPoint, Vec4* facing, NavigationSpeed, bool, bool, int, bool useFacing) | svc+0x80 AIActor non-null; calls IHG slot 630 (`sub_1D4E9E0`: `*(*(scope+8)+0x90) == 3`), then IHG 638 (facing, if useFacing), IHG 24 SetMovementSpeed, IHG 0 SetDirection | the Ground chart must consume slots 0/24/638 | VERIFIED bcs1 (body). LIVE negative for slots 0/1 called from outside on the puppet (run 19364: no movement). Slot 54 as a whole: UNVERIFIED |
| gait / speed | `sub_17A7EC0` (56), `sub_1786000` (55), `sub_17B85C0` (60) | | | | VERIFIED bodies bcs1; meanings UNVERIFIED |
| face target in fight | IHG `sub_1D50010` (142) -> `sub_1D3DBB0`, `retn 8` | (Vec4* dir, int) -> combat+0xE80/+0x1A0 = dir, +0x82F = 1, +0x830 = int | combat lazily created | read by the attack writers (+0xB40) and fight-move states | VERIFIED bcs1. Get = 143 `sub_1D50090`; Stop = 144 `sub_1D50140` |
| turn on spot / set orientation (MP 404-414, 681-684) | not located on PC | | | | NOT SEARCHED - UNPROVEN |

### 2.2 Posture, idle, search, investigate (reaction layer, VERIFIED shapes bcs4/bcs5)
There is no IHumanGround "play idle N" slot identified. Behaviours (CLInvestigate 0x220, CLInvestigatePosition,
CLSearch, CLSearchPosition, CLGuardPost, CLPlayCustomAction, ...) are created by **reaction params** objects (100
`*Params` classes in `class-info-map.tsv`, base `ReactionParams` vtable 0x026CB760). Every one read has the same shape:

| command | VA | args | preconditions | SM dependency | verified |
|---|---|---|---|---|---|
| can react | params `vt[8]` (base `sub_14C3C90`: all condition objects at +0x30 pass) | (guard Entity*, stimulus*) | InvestigateParams `sub_1BC17B0`: stim+8 resolves, `sub_17114C0(guard,src)`, world+0x8E0 alert-state exists, `sub_101CE90(guard+0xC8)` | none (pure test) | decompile bcs4 |
| **create reaction** (= start investigate / search / alarm / flee / confront / watch / fight ...) | params `vt[9]`: Investigate `sub_1BC1820`, Fight `sub_1343D30`, Curious `sub_1723FE0`, Alarm `sub_1A8D180`, SearchHideSpot `sub_F887D0`, Watch `sub_1200BE0`, Stop `sub_1673620`, Flee `sub_1A12140`, Surrender `sub_18B23A0`, Dazed `sub_163E5E0`, Confront `sub_124FF80` | (guard, stimulus*); stim +8 source handle, +0xC second handle, +0x10 id | params object comes from the guard's reaction data | builds the CL behaviour, then **`sub_197D230(params, guard, CL, stim, flag)`** pushes it (43 callers = every CreateReaction) | decompile bcs4/bcs5; Investigate: stim id 20/439 -> mode 2 with stim+0xC as point owner, id 15 -> flag +0x6C |
| post a stimulus (engine picks the params from data) | `sub_FA3260()` alloc, +8 source, +0xC receiver, +0x10 id; `sub_64A020(ev, receiver)` | | ReactionHandler not deferring (`sub_15B6CD0`: deferred while CharacterAI state 4 is active) | needs the guard's ReactionHandler / CharacterAI chart | **LIVE** for id 257 (PuppetFightStim, handover 3.1). Other ids: UNVERIFIED which params they select (reaction-pack data) |

Gate shared by all of them: the CL behaviours are HFSM machines on the guard's AI; **a guard whose behaviour component
is disabled is not expected to run them** (UNVERIFIED for this component; `ai-off-seam-2026-11-21.md` §2.1 could not
locate its tick).

### 2.3 Alert (no setter exists; transitions only)
| command | VA | notes | verified |
|---|---|---|---|
| per-guard alert value | none | no per-guard alert field or setter proven (`ai-alert-state.md`, `guard-alert-apply-2026-11-13.md`) | negative carried from those files (METHOD/COVERED there) |
| world detection state (Unaware..InConflict) | `*(holder+0x8E0)` statechart, predicates `0x1013BA0` etc. | per world, not per guard; do not drive | static (guard-alert-apply) |
| enter conflict (fighter status 1/2, orders 2/7) | `sub_1342F70(&G.h, &T.h, params, 1, 0)` -> `sub_1625330(fm, G, T, u8)` (`retn 0Ch`); or FM request list fm+0x170 type 1; or FM event 165 to the member (`sub_1562AF0`) | engine-native "fight T" | decompile (statechart.md, fightmanager.md); LIVE through stimulus 257 |
| HumanGround fight stance (HumanGroundStage 4) | slot 76 DoEnterFight (2.4) | body stance, separate from the AI conflict state | see 2.4 |
| HUD conflict icon per guard | `sub_FABC00` / `sub_FA4820` / `sub_FA4760` / `sub_FA4860` | visual only | static (guard-alert-apply §1) |
| search / investigate stage | reactions in 2.2 (CLSearch*, CLInvestigate*) | | |

### 2.4 Fight (IHumanGround, `ecx = ig`)
"G" = the slot's dispatcher tests the node vector at helper+0xE0 (`sub_15DFE50`); "intent" = writes the record in §1.

| command | VA (slot) | args | gate / preconditions | chooses animation itself? | SM dependency | verified |
|---|---|---|---|---|---|---|
| CanEnterFight | `sub_1D269F0` (75) `retn 4` | Handle<Entity>* | path[3] == 4, \|dz\| < 3 m, global bit | - | reads path | enter-fight-refusal; **LIVE** on the puppet |
| **DoEnterFight** | `sub_1D79A50` (76) `retn 4` | Handle<Entity>* | **G: node 107 in helper+0xE0** (0x1D65D72); callback `sub_1D41080` writes state 352 and calls `sub_18674C0(h,1,0)` (= slot 106) | yes (chart) | **needs the Ground chart to have filled the vector** | do-enter-fight; **LIVE** puppet 3/3; guest copies 0/55 |
| SetFightFocusTarget | `sub_1D4D0F0` (106) -> `sub_18674C0(h, bool, 0)` `retn 0Ch` | Handle*, bool, (ignored, passes 0) | combat+0x1C8 target; skipped when `sub_169F240(owner)` and `sub_1711500(target, self)` are both true; with bool set and a target different from the current one, `sub_18074A0(target)` then `sub_1864100` | no | none at write | VERIFIED bcs1. Get 107 (+0x1C8), Release 108, 109 (+0x1B8) |
| CanExitFight / **DoExitFight** | `sub_1D26B10` (112) / `sub_1D79C30` (113) `retn 4` | ExitFightType | Do: **G: path[4] == 167 and node 450/451/452** (`sub_1D65F30`), else 0 | yes | needs the vector | VERIFIED bcs5; **LIVE** puppet 3/3 |
| cancel pending attack | `sub_1D4FF90` (141) -> `sub_17FCB30` | none | clears the record, kind = 34 | - | none | VERIFIED bcs1 |
| attack along a direction | `sub_1D503A0` (154) -> `sub_1836BB0(0, vec*, bool, kind)` `retn 0Ch` | (Vec4* dir, bool, int kind) | intent; refuses while kind != 34 pending | **yes**; kind is not an anim id | consumed in state 168 | VERIFIED bcs2. No native caller found (METHOD bcs6, UNPROVEN) |
| **attack target** | `sub_1D50310` (155) -> `sub_1836BB0(target, &zero, bool, kind)` `retn 0Ch` | (Entity*, bool, int kind); native: (T, 0, 34) | intent | yes | consumed in 168 | VERIFIED bcs2/bcs7 |
| attack variants (sets +0xB82 / +0xB83) | `sub_1D501F0` (152), `sub_1D50280` (153) `retn 8` | (Entity*, kind) | intent | yes | | VERIFIED bcs1 |
| open-defence attack / fight-move request | `sub_1D50430` (156) -> `sub_1811930(T, b)` `retn 8` | (Entity*, bool) | intent, mode +0xB80 = 1 | yes | consumed via 168 -> 209 | VERIFIED |
| front grab | `sub_1D504C0` (157) -> `sub_18116C0(T, b)` | (Entity*, bool) | intent | yes | | VERIFIED |
| grab from behind | 158 `sub_1CC1860` (Can: target HumanGroundStage != 27, archetype flag) / 159 `sub_1D50550` -> `sub_18117E0` | (Entity*) | intent | yes | | VERIFIED |
| **PerformCombo** | `sub_1D505E0` (160) -> `sub_1861540` `retn 10h` | (Entity*, comboCount, endCondition, b) ; native (T, 2..5, 1, 0) | intent; **null deref** if `[scope+0xC]` is 0 (0x1D5063E) | **yes**; the count is the only choice | consumed in 168/188 | VERIFIED; **LIVE** puppet do=4 (s7 run 6); `[FI] EXCEPTION` on guest copies |
| combo state getters | 161 `sub_1D50670`, 162 `sub_1D506F0` | | read +0xB70 | | | VERIFIED bcs2 |
| step / step-attack | 241 `sub_1D3A270` Can, **242 `sub_1D809B0` Do** `retn 8` | (Entity*, 0) | Do: **G: path[4] == 167, node 469** (`sub_1D67430`), transition 171180 | yes | needs the vector | VERIFIED bcs8 |
| block / deflect / get-hit stance | 189/191 Can (`sub_1D3AA40`), 190/192 Do (`sub_1D630D0`) | none | Do: G | yes | needs the vector | VERIFIED shape (bcs1, bcs8 `sub_14A96E0`); which pair = block vs deflect UNVERIFIED |
| smoke bomb | 533 `sub_1D2B5E0` Can, 534 `sub_1D7C790` Do | (0) | Do: G | yes | needs the vector | VERIFIED shape |
| throw knife | 546 `sub_1D4F450` -> `sub_1811810(T, 7)` `retn 8` | (Entity*, int) | intent (+0xB6C) | yes | consumed by the chart | VERIFIED |
| can attack target (validity) | 177 `sub_1D50770` -> `sub_18390A0` | (Entity*, bool, bool) | returns 0 for: no AIComponent/C17 on the target, `sub_1711500(target, self)`, target FightStage 41/51/63-66/73/75/78 (49/48/50 conditional), target HumanGroundStage 2/3 without both flags, target == the handle at combat+0x780, and (stage 5) an angle test; else 1 | - | none | VERIFIED bcs1 |
| counter / parry (player-side) | not located as a guard command; guards counter through actions 6/7/15 above | | | | | UNPROVEN |

### 2.5 Hit reactions, death, knockdown, disarm
| command | VA | args | preconditions | SM dependency | verified |
|---|---|---|---|---|---|
| **take a hit (native reaction, block/parry resolution)** | FightDamageEvent: `sub_10EFC30()` alloc (0x170), `sub_18BD690(fde, type, subtype, f, &dir, &pos, b, b, attacker)` `retn 20h`, post via `sub_18DA720` -> `sub_64D8C0`; victim side `sub_185DA80` -> victim AI component 78 | warning phase (+0x54 = 0) and hit phase | victim's AI component 78 present | **victim's** fight handler must run | **LIVE** with the player as victim (attack-forward-2026-11-16.md). Guard as victim: UNVERIFIED |
| engine "send hit" helper on IHG | `sub_1D0DB00` (353) `retn 4`: builds an FDE with `sub_10EFC30` + `sub_18BD780`, sets +0x54 and +0x158 = 1, posts `sub_64A020(fde, victim)` | (hit descriptor*) | descriptor +0x2C weapon object, +0x30/+0x34 handle check | | VERIFIED bcs8 (callers 0x85B960, 0x1708740, 0x1AE4350 not read) |
| death / health | `sub_19FB4C0` = CSrvNPCHealth vt slot 16 SetLife (`character-health-setter.md`); DamageEvent with m_DamageLife | | | none for the setter | static + the mod's kill relay (LIVE) |
| knockdown / ragdoll | Ground transitions to ctx 13 RagdollGround exist (`167 -> ctx:13 <- sub_1805F60`); no outside command identified | | | | UNPROVEN (not searched beyond the state table) |
| disarm | action 23 DisarmAttackArmedOrCombosAttack -> slot 160 (combo); counter-disarm is FightStage 33 on the attacker | | | | semantic match only |

---

## 3. Q6: which commands survive a guard whose own state machines do not tick

Two different machines matter, and they are independent:
- **(A) the Human Ground chart** (644 states, update `sub_1D80950` = HumanGround ctx slot 15). It fills the node vector
  at helper+0xE0 and consumes the intent record. LIVE fact: on the **puppet** (a Human whose AI behaviour does not run,
  nav ctx -2) slots 75/76, 160 and 112/113 worked and the path moved 163/166/167/168 (s7 runs 5-6). So (A) does tick on a
  Human with no AI behaviour, at least on the puppet. On the guest's guard copies (SetEnabled(false), m_DriveEntity =
  false) DoEnterFight failed 0/55 at the node-107 gate: whether (A) ticks there is the open `AiOffProbe` question (NOT
  RUN, `VERIFY-SESSION-2026-11-21.md` step 3).
- **(B) the AI behaviour layer** (CharacterAI chart, ReactionHandler, CL behaviours, FightTask, nav service statechart).

| command family | needs (A) | needs (B) | on a behaviour-disabled guard |
|---|---|---|---|
| IHG Can/Do transition slots with G (76, 113, 190/192, 242, 534, ...) | **yes, before the call** (vector must hold the node) | no | fails if (A) is not ticking (observed 0/55 on copies) |
| IHG intent slots (106, 141-144, 152-160, 546) | yes, **after** the call (state 168 must consume) | no | write succeeds; outcome UNVERIFIED; slot 160 can fault (null `[scope+0xC]`) |
| `sub_14BE2A0` action executor | as intent slots | **yes** (needs a FightTask) | not available |
| CSrvNavigation 16/17/49/50/54 | 54 needs (A) to consume IHG 0/24/638 | **yes**: svc statechart started (`sub_A011D0`) and its order state ticking | 49 LIVE only with behaviour enabled; disabled: UNVERIFIED |
| reactions / stimuli (investigate, search, alarm, fight start) | no | **yes** | expected to fail (UNVERIFIED) |
| FightDamageEvent to the guard | its hurt states are in (A) (UNVERIFIED) | component 78 handler (UNVERIFIED) | UNVERIFIED |
| health setter | no | no | works (field setter) |

---

## 4. What a brain can drive today vs what is blocked

**Can drive today (receipts exist):**
1. Movement of a Human with its behaviour enabled: CSrvNavigation slot 49 NavigateToPosition (LIVE on the puppet).
2. Fight enter / combo / exit on a Human whose Ground chart is in the right node: IHG 75/76, 160, 112/113 (LIVE on the
   puppet; same slots and arguments the native FightTask uses, §1.3).
3. Fight start through the engine: stimulus 257 (LIVE), which reaches `FightParams` CreateReaction -> `sub_1625330`.
4. Hit resolution on the victim's machine: FightDamageEvent re-post (LIVE with the player as victim).
5. Health / death: the existing kill relay.

**Statically ready, never run (cheapest next tests):**
- The full intent menu with native arguments: 155 (T,0,34) normal attack, 160 (T,n,1,0) combo with an explicit n,
  156 (T,0), 157 (T,1), 159 (T), 546 (T,7), 106 focus target, 142/144 fight-move direction. Oracle for each: the Ground
  path leaves 168 for 173/188/209 within one tick (`*(u16*)(*(helper+0x118)+4..+0xA)`), and the intent record's +0xB64
  drops to 0 when consumed. Control: same call with no target (record must be cleared by `sub_1872450`, no transition).
- Direct steer (NAV 54) and NavigateToEntity (NAV 50) on a guard.
- Investigate / search through `InvestigateParams`/`SearchHideSpotParams` vt[9] with a built stimulus.

**Blocked:**
- Every G-gated transition (DoEnterFight, DoExitFight, step, block/deflect, smoke) on a copy whose Ground chart has not
  filled helper+0xE0. Fix options already written: let (A) tick (the `AiOffProbe` recipe, `ai-off-seam` §5) or the
  state-push bypass of `do-enter-fight` §6 (UNVERIFIED live).
- Exact animation and hit-frame control: no command takes an animation id or a start time (§1.4). The brain can only
  fix the decision inputs (action/kind, target, combo count, end condition, direction) and must trigger both copies
  from the same chart state on the same frame; the clip and hit timing then follow from the chart data. That the two
  copies then produce identical hit timing is **UNVERIFIED**.
- Anything through `sub_14BE2A0` or the native decision tree: it consumes the shared LCG (`dword_4DD992C`).
- Reaction-layer commands on behaviour-disabled copies.

---

## 5. Still UNVERIFIED (named so they are not built on)
- The names Attack/PerformCombo/SetFightFocusTarget/... are MP-PDB leads matched by behaviour and argument count, not
  PC symbols. The DecisionTree_Action names are PS3 DWARF names (semantic match on all 15 cases).
- That `action->vt[9]` of a decision-tree leaf actually calls `FightTask+0x18 -> vt[0]` (`sub_14BE2A0`): the leaf body
  was not read; the link rests on the 0x026CAFFC data xref and the `FightTask+24` argument in `sub_14A98F0`.
- The meaning of kind values other than 34, of +0xB6C = 7, and of end conditions 1/2.
- Which of the pairs 189/190 and 191/192 is block vs deflect / get-hit.
- Whether the Ground chart ticks on the guest's guard copies (AiOffProbe).
- Whether any IHG intent slot produces the same clip on two machines from the same call.
- Turn-on-spot / orientation, knockdown, and counter commands for guards: not located.
