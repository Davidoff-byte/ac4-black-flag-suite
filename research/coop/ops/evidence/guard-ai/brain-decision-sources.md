# Guard "external brain": every engine decision source and its narrowest interception point (2026-11-22)

```
BINARY  : AC4BFSP.exe md5 2058342866688f780c8b34526a65bc35, image base 0x400000, x86. AC4BFMP.exe NOT opened:
          every claim and every negative below covers AC4BFSP only (rule 4).
DB      : D:\ac4ida\a2\AC4BFSP.exe.i64, idat 9.3 headless, DBFL_KILL (nothing saved).
RECEIPTS: D:\ac4ida\a2\jobs\b01..b08.{json,out}, script D:\ac4ida\a2\jobs\brain.py (read-only: callers, vtnames,
          decompile, definefunc, LCG-immediate sweep, dword scan, nearest-vtable owner). Raw-exe constant scan:
          scratchpad rngscan.py (read-only).
STATIC ONLY. No game run. Nothing in the project or the game folder was modified.
```

Tags: **VERIFIED** = read this pass in a decompile/disasm/xref listing at the cited VA (job id given) or in the cited
earlier evidence file. **UNVERIFIED** = interpretation not proven. **UNPROVEN** = a negative or an exhaustiveness claim
whose method does not cover the question (METHOD / COVERED / NAMES given).

"Choke point" here means: one function (or a closed set) that **every** path of that decision goes through, proved
by listing **every** xref. A vtable method with a single data ref is a choke point for calls through that vtable
(the body is the hook); whether other code calls the body directly is answered by its xref list.

---

## 0. Summary (one screen)

1. **The decision layer and the execution layer hang off different AIComponent fields.** `AIC+0x1C` = CharacterAI
   (vt 0x026D3CD8), the AI-logic statechart that owns ReactionHandler, CLConflict, FightTask, CLInterceptEntity.
   `AIC+0x24` = the actor whose track-1 context is the Human **Ground** statechart (execution: moves, fight stages,
   PerformCombo). `ai-off-seam-2026-11-21.md` called `+0x24` the "decision sub-object"; that label does not fit the
   code read here (section 1). Disabling `+0x24` is a candidate for **switching execution off**, the opposite of the goal.
2. **The per-guard fight executor lives inside a decision-layer object.** Every decision-tree action is executed by
   `sub_14BE2A0` = slot 0 of FightTask's secondary vtable 0x026CAFFC (single data ref). FightTask is a CL behaviour
   bound to the CLConflict chart. So "turn the AI off and keep native fight execution" is not available on this path:
   the mod must **leave the decision layer running and substitute its outputs** at the hooks in section 5, or drive
   the Ground layer directly (the FightIntents route).
3. **Ten decision sources, eight with a proven narrow choke point** (section 2): reaction selection `sub_15AE100`
   (3 callers), reaction create `sub_1587230` (1), detection escalation `sub_133CBA0` (6 sites), conflict start/join
   `sub_1625330` (16) + `sub_1620140` (9), fighter status `sub_1620350` (7), nav order install `sub_6242F0` (3) /
   `sub_6220E0` (1), nav goal `sub_1785ED0` (4), fight action `sub_14BE2A0` (1 data ref) with combo length
   `sub_14BE080` (1). FightManager target assignment `sub_156CB00` (23 sites) is a choke point with one known direct
   bypass (`sub_15DABC0` clears `rec+0x40`). The world alert state's writer and mission operators are not located.
4. **RNG: one global engine LCG drives most AI randomness.** `state = state*1664525 + 1013904223`, inlined, state
   dword at `*(u32*)dword_4DD992C + 4`, seeded once from QueryPerformanceCounter in `sub_A36900`. 729 inline sites of
   the multiplier; 666 load the state through `dword_4DD992C` (571 of them in 0xF00000-0x1E00000). Decision-relevant
   consumers include the tree's RandomNode/RandomNodeWithWeights, the action executor, the combo length, the FM's chosen
   attacker and pacing timers, and the **sight update** `sub_103D760`. Because the stream is shared by hundreds of
   per-frame consumers, a shared seed alone cannot keep two games' decisions equal (section 4).

---

## 1. Layering: which object decides, which executes

| fact | receipt | tag |
|---|---|---|
| `sub_6F5F70(e)` = `*(*(e+0xE8)+0x1C)` (AI object; CharacterAI vt 0x026D3CD8 on guards) | b02 decompile; vt from perception.md p34/p35 | VERIFIED |
| `sub_6F5FF0(e)` = `*(*(e+0xE8)+0x24)` | b02 decompile | VERIFIED |
| `sub_52C2E0(obj, track)` = `*(obj + 0x1C + 0x30*track)`->vt+36 → `+4` (current context id of a track, default 2) | b03 decompile | VERIFIED |
| Steering reads `sub_52C2E0(*(AIC(target)+0x24), 1)`; statechart.md: Ground context (vt 0x026E8AE8) is on track 1 of that object; `C17 = (*(AIC+0x24))->vt+72(17)` returns the object whose vt+1200 is FightStage and vt+2756 HumanGroundStage | fightmanager.md §3, statechart.md §1/§5, decision-tree.md §4 | VERIFIED code (earlier passes) |
| FightTask, ReactionHandler, CLConflict, CLInterceptEntity, rule chart are behaviours/charts of the CharacterAI statechart (system 2) | statechart.md §0/§4 | VERIFIED (earlier pass) |
| CharacterAI vt 0x026D3CD8 slot 14 (+0x38) = `nullsub_1` → the state-change forward in `sub_54DFA0` (`+0x1C`->vt+56) does nothing for this class | b02 vtnames | VERIFIED |
| CharacterAI slot 16 `sub_155FA00` (0x789 bytes) = construction of bound sub-objects by class id (`sub_A1D0D0(..) == id` scans, `sub_A02450`), **not** a tick | b03 decompile | VERIFIED |
| What `(*(AIC+0x24))->vt+36(0)` (the toggle in `sub_54DFA0`) stops | not read | UNVERIFIED |
| The CharacterAI per-frame tick entry | not located (HFSM update event `dword_2AC26E8` has 1388 refs in 274 functions, b04) | UNPROVEN |

**Consequence for `ai-off-seam-2026-11-21.md` §5 step 3:** disabling `[bhv+0x24]` targets the object that carries the
Ground (execution) context, not the decision layer. Do not run that recipe as "decisions off" without a probe that
shows the Ground stack still advancing (`helper = *(ctx+0xA0)`, count `u16 helper+0x11E`, statechart.md §5).

---

## 2. Decision sources

Column "per-guard / manager": where the code runs (section 3 has the summary).

### S1. Perception → stimulus (what the guard noticed)

| VA | role | callers / refs | choke? | RNG |
|---|---|---|---|---|
| `sub_103D760` | periodic sight update; target := GetPlayer at 0x0103D7A1 | functor (perception.md p23) | – | **yes**: global LCG at 0x0103D8FE (b01) |
| `sub_1039070` → `sub_10320C0` → `sub_102DD90` | evaluate request → stimulus 8/95/118/119 → post | perception.md | – | not checked |
| `sub_1340E60` | hearing broadcaster (radius per stimulus id) | perception.md | – | not in LCG list |
| `sub_64A020(ev, receiver)` | universal event post | **577 refs / 457 funcs** (b03) | **no** (not narrow) | – |

Choke for "what a guard reacts to": **not at the source**. Use the guard-side intake (S2). Sight runs per guard and has no
fight gate (perception.md §5).

### S2. Stimulus intake and reaction selection (ReactionHandler, per guard)

| VA | role | callers (complete list) | choke? | RNG |
|---|---|---|---|---|
| `sub_15BD610` (defined this pass, 0x15BD610..0x15BD65F, b02 definefunc) | handler: `sub_15B3960` filter → `sub_FE1820` → `sub_15AE4F0` → `sub_15AE100` | handler thunk (data) | – | – |
| `sub_15B6AD0` | intake filter (range/vertical, priority via `sub_15AE4F0`) → `sub_15AE100` | 1: 0x015BD66C (undefined code, rule 2 not applied to that site) | – | – |
| **`sub_15AE100(rh, stim, float)`** | **reaction selector**: data lookup `sub_1A61820(rh[25], rh[26], stim, rh[28], 0)` (reaction pack by stimulus flags), priority `vt+56 >= rh[25]`; installs `+0x80` stim clone, `+0x88` params, posts `dword_4E0619C`; second channel `vt+68` → `+0x94/+0x9C`, posts `dword_4E061A4` | **3**: `sub_15BD610` @0x015BD656, `sub_15B36C0` @0x015B3751 (deferred replay), `sub_15B6AD0` @0x015B6CB1 (b01) | **YES** (3 sites listed) | indirect: `sub_159BA40` / `sub_159BAC0` (both global-LCG users, b01) on the "same reaction again" branch, result into `sub_408D70` |
| `sub_1A61820` | stdcall reaction-pack lookup (flag class 1/2/4/8/16 → `sub_1A61720`) | 4: `sub_13AFD70`, `sub_13AFE30`, `sub_15AE100`, `sub_15AE4F0` (b03) | – | not in LCG list |
| `sub_15B6CD0` | conflict gate (AI chart state 4) → defer or dispatch | thunk `sub_15BD680` (statechart.md) | – | – |
| `sub_15B37E0` | dispatch: CanReact vt[8] && `sub_1587230` | 2: `sub_15B6CD0` @0x015B6D08, jmp @0x015BD69A (undefined thunk) (b01) | yes | – |
| **`sub_1587230`** | **the only CreateReaction call** (`params->vt[9](guard, stim)`) | **1**: `sub_15B37E0` @0x015B381F (b01) | **YES** | – |
| `sub_15B38A0` | second-channel dispatch | 2: `sub_15BD6A0` @0x015BD6E6, jmp @0x015BD6FA (b05) | yes | – |

Hook to substitute the reaction: `sub_15AE100` (choose) or `sub_1587230` (create). The reaction kinds include
CRLDetect (S3) and FightParams (→ S4).

### S3. Alert / detection stage

| VA | role | callers | choke? | RNG |
|---|---|---|---|---|
| `sub_1076110` / `sub_1055CB0` / `sub_131EF30` | CRLDetect CanReact / Create / start (target := GetPlayer at 0x0131EFD5) | perception.md | – | – |
| `sub_1344150`, `sub_1344230`, `sub_1345E70`, `sub_1345ED0`, `sub_1345F00` | CRLDetect states and outcomes 12/13/14/15/17/18 | – | – | not in LCG list |
| **`sub_133CBA0`** | **emits every escalation stimulus** (`+0x10` code, `+8` = CRLDetect+0x74, posted to the guard) | **6 sites / 5 funcs**: 0x013441CF (`sub_1344150`), 0x01340DD7 (chunk of `sub_1344230`), 0x01345E95, 0x01345EE0, 0x01345F29, 0x01345F45 (b02) | **YES** | – |
| world alert state `*(world+0x8E0)` | world-level DETECTION state: bit tests `sub_1013BA0`/`sub_1013C00`/`sub_1013C60`/`sub_1013CF0`/`sub_1013D20` on `*(*(this+0x1C)+0x40)` with descriptors off_29EDE38/off_29EDD74/off_29EDF3C/off_29EFEC4/off_29EEB9C; `sub_1002E20` reads `+0x146` | readers only (b02; names.md) | **writer not located** | – |

Per-guard alert = the CRLDetect reaction (gated by S2) and its outcome stimuli (one emitter, hookable). The
world-level alert machine is a separate manager whose transitions were **not** found (UNPROVEN, section 7).
`CharacterAI+0xA0` (live 0/14/14/0 calm/fight/search/after, guard-state-7C) has no located writer.

### S4. Conflict start (who fights whom)

| VA | role | callers (complete) | choke? | RNG |
|---|---|---|---|---|
| **`sub_1625330(fm, a, b, u8)`** | StartFight | **16 sites / 15 funcs**: 0x015B5324 (`sub_15B50C0`, defined b02), `sub_1032990`, `sub_131FC90`, `sub_1342F70`, `sub_13B8010`, `sub_148D2B0`, `sub_1498980`, `sub_149F5D0`, `sub_14F5050`, `sub_1625590`, `sub_1626AB0` (request queue, 0x01626B93), `sub_176C410`, `sub_183B3B0`, `sub_1AE0830` (×2), `sub_1AE1130` (b01) | **YES** | not in LCG list |
| **`sub_1620140`** | join an existing conflict | **9 sites / 7 funcs**: `sub_FD8670`, `sub_1032990`, `sub_1342F70`, `sub_13B8010` (×2), `sub_149F5D0` (×2), `sub_1626AB0` (0x01626BAB), `sub_1688B50` (b01) | **YES** | – |
| `sub_1342F70` | conflict package (CLConflict+CLFight+rule) | 10: 0x0136DA84 (`sub_136D9F0`, defined b02), `sub_1343D30`, `sub_135F770`, `sub_136DB10`, `sub_1469880`, `sub_1981480`, `sub_19C01D0`, `sub_1B7E400`, `sub_1C2E050`, `sub_1C50970` | – | – |
| `sub_1625590` | restart a fight a↔b (remove, StartFight, status 1, cross SetTarget) | 1: `sub_1625840` | – | – |

### S5. Fighter status (fight vs intercept) – CLConflict chart

| VA | role | callers (complete) | choke? | RNG |
|---|---|---|---|---|
| **`sub_1620350(fm, e, s)`** | SetFighterStatus | **7**: `sub_1396F60` (2), `sub_1397450` (1, via thunk `sub_13A1430`), `sub_1620630` (8), `sub_1625590` (1), `sub_173E190` (9), `sub_18644D0` (9), `sub_1B080A0` (10) (b01) | **YES** (effect) | – |
| `sub_129B510` | status-1 predicate of the enemy rule chart (reachability, target motion) | **5 sites, all in undefined code**: 0x0170FE67, 0x0170FEB1, 0x017150E8, 0x01800266, 0x018002BC (b02) | yes for the predicate | not in LCG list |
| rule chart `sub_17146D0` actions `sub_17150B0`.. | post E64/E68/E6C every update | `sub_17150B0` has 0 xrefs in this idb (undefined; statechart.md defined it in another copy) | – | – |

Decision substitution: hook `sub_129B510` (decision) or `sub_1620350` (effect). Note the event route
(`sub_A014A0`, 6751 refs) is not narrow.

### S6. FightManager decisions (one manager per world)

Update `sub_1626AB0`: only ref = vtable slot 0x026DB734 (b01; dword scan finds that one occurrence).

| decision | VA | callers (complete) | choke? | RNG |
|---|---|---|---|---|
| fighter's target | **`sub_156CB00(rec, tgtRec, flag)`** SetTarget | **23 sites / 14 funcs**: `sub_156CDC0`, `sub_156CE40`, `sub_15731C0`, `sub_15C5760`, `sub_15C5880`, `sub_15C6CF0`, `sub_15DA7B0` (×2), `sub_15DAB20`, `sub_15DABC0`, `sub_16152D0` (×2), `sub_1625590` (×2), `sub_176C410`, `sub_177EF50` (×7), `sub_1BE16C0` (b01) | **YES with one bypass**: `sub_15DABC0` writes `rec+0x40 = 0` itself before calling (fightmanager.md §3) | – |
| target's own target | `sub_15DA7B0` (reads C17(target) vt+428) | FM update | – | – |
| attack tokens (≤2) | `sub_161ED30` | 1: 0x01626CE3 (b01) | YES | – |
| "chosen attacker" rec+0x48 | `sub_154D8C0` = random entry of rec+0x4C list | 3: `sub_15574A0` @0x015574CD, `sub_156CB00` @0x0156CD23, `sub_1775A00` @0x01775A60 | YES | **yes** (decompile b02: `(s>>8) % n`) |
| pacing permission for a member (feeds tree bit w0 0x10000000) | `sub_15DAE00(fm, me, fd, a4)`: fm+0x37C/+0x378 mode, fm+0x3E3..0x3E5 flags, rec+0x91 engaged, `sub_1546540`, `sub_1561B70` | 1: `sub_14BCB10` @0x014BDE7E (b06) | YES | via `sub_1546540` (b07: random 0..0.5 s into `sub_408D70`) |
| pacing mode per fighter | `sub_1620310` (fm+0x378 mode 1..4 → `sub_161F880`/`sub_15E53E0`/`sub_1615820`/`sub_15E5450`) and `sub_15DB3D0` (mode 4 → `sub_1546460`, mode 2 → `sub_15464D0`) | `sub_1546460` 1 caller, `sub_15464D0` 1 caller (both `sub_15DB3D0`) | – | **yes**: 0.8-2.0 s and 0.2-1.0 s timers (b03); `sub_1546600` 1.5-2.5 s (3 callers: `sub_15469D0`, `sub_15DBBD0`, `sub_1620350`) |
| crowd timers | `sub_15E8560` randomises 4 timers once | 1: 0x01626C4D | YES | **yes** |
| "fight T" push | event 165 in `sub_1562AF0` (per team loop in the update) | FM update | – | – |
| engaged limit | `sub_153D710` → `sub_1607C40` | FM update | – | – |
| fight slots around the target | `sub_15E4BD0` | FM update | – | – |

Other FM-band RNG users (b01 LCG list, roles not read): `sub_15451F0`, `sub_15463E0`, `sub_1546960`, `sub_1546F60`,
`sub_15470B0`, `sub_154E070`, `sub_1557990`, `sub_15621D0`, `sub_15628A0`, `sub_156EAE0`, `sub_15E1D50`, `sub_15E2060`,
`sub_15E3780`, `sub_15E4750`, `sub_15E53E0`, `sub_15E5450`, `sub_15E6590`, `sub_15E9760`, `sub_15E97E0`, `sub_15EC6D0`,
`sub_15EC780`, `sub_15EF210`, `sub_15F0EC0`, `sub_15F9320`, `sub_1609C80`, `sub_160C260`, `sub_160EF80`, `sub_160F5F0`,
`sub_1616C20`, `sub_161BE20`, `sub_1622450`, `sub_1624C50`.

Replacing `sub_1626AB0` whole is possible (single vtable ref) but it also builds the fight slots and timers that the
members' steering reads (fightmanager.md §3). Hooking the decision helpers above keeps those.

### S7. Behaviour (navigation) order

| VA | role | callers (complete) | choke? | RNG |
|---|---|---|---|---|
| `sub_1780610` | CSrvNavigation slot 16 SetOrder | 1 data ref 0x026F4BB0; dword scan: only occurrence (b01) | YES for calls through the vtable; virtual callers cannot be enumerated by xrefs | – |
| `sub_624360` | order change on the nav ctx | 1: `sub_1780610` @0x01780671 (b02) | – | – |
| **`sub_6242F0(ctx, order, a3)`** | creates the state for an order (`ctx->vt+32(order)`) and installs it | **3 funcs / 4 sites**: `sub_624360` @0x00624397, @0x006243D7; `sub_624410` @0x0062441C (its only caller is SetGoal `sub_1785ED0`); `sub_628EA0` @0x00628EBD (re-applies the stored order `this+0x20`; refs: vtable 0x01E5971C and `sub_FFCBB0`) (b02/b03) | **YES** | – |
| **`sub_6220E0(ctx, state, a3)`** | installs the state: ctx+0x14 = state, ctx+0x20 = state+0xC (order id), `*(ctx+0xC)+0xC0` = state | **1**: `sub_6242F0` @0x00624352 (b05) | **YES** | – |
| known issuers | `sub_13F22E0` (order 2/17; 6 callers: `sub_FE1950`, `sub_14B6CC0`, `sub_156CB00`, `sub_161BD30`, `sub_1B036B0`, `sub_1BE16C0`); `sub_1920680` (order 7, 0 code refs = data-driven reaction); `sub_19438E0` (via `sub_1947160`); `sub_1939470` (CLInterceptEntity slot 8, data 0x02706470) | b01 | – | – |

### S8. Navigation goals and paths

| VA | role | callers (complete) | choke? | RNG |
|---|---|---|---|---|
| **`sub_1785ED0`** SetGoal(desc, speed, stop, a5, order) | **4**: `sub_1785FF0` (jmp; CSrvNavigation slot 51, data 0x026F4C3C), `sub_17935D0` (slot 48), `sub_1793650` (slot 49), `sub_1793790` (slot 50) (b02, owners b04) | **YES** | – |
| `sub_61F180` | apply a goal descriptor to the current state | 4: `sub_FFD370`, `sub_1254740`, `sub_1785ED0`, `sub_1B73A90` | – | – |
| `sub_1934260` | intercept goal toward the target (order 7) | 1: 0x01942A88 (undefined code) | – | – |
| `sub_129B940` | reachability path query to the target (feeds S5) | – | – | – |
| `sub_15E4BD0` (S6) + steering `sub_1457940` / `sub_1617880` | fight-position slots → member move vector | fightmanager.md | – | – |

### S9. Per-guard fight decision tree (who attacks, attack choice, combo, defence)

Runs in FightTask update `sub_14C3FC0` = FightTask vt 0x026CB008 slot 25 (single data ref 0x026CB06C, b01).

| VA | role | callers (complete) | choke? | RNG |
|---|---|---|---|---|
| `sub_14BCB10` | builds context words task+128/+132 (inputs incl. FM pacing `sub_15DAE00`, `sub_1608960`) | 1: @0x014C416D | YES | – |
| **`sub_14B71A0`** | **tree evaluation**: tree = task+0x2A8 (from `sub_546F90(profile)` in enter `sub_14B6CC0`); `root->vt+56(task+128, entity, 0, &out)` → node; `node->vt+60(task+644, task+612)` → action; re-evaluates ≤4 times while `action->vt+32` (id == 1); output `sub_14A98F0(task, action)` or deferred `sub_14A9AC0` (stores action at `rec+0x344`, executed later in `sub_14C3FC0` via `task+728`) | 1: @0x014C4174 (b03) | **YES** | via RandomNode below |
| `sub_6F99C0` | **RandomNode** (vt 0x01E65F40 slot 17): uniform child pick | data ref 0x01E65F84 only (b06) | – | **yes** |
| `sub_6F9A00` | **RandomNodeWithWeights** (vt 0x01E65F88 slot 17): weighted child pick | data ref 0x01E65FCC only | – | **yes** |
| `sub_1C140C0(id)` | action object (vt 0x027271B4, id at +8); vt[9] `sub_1BFF6A0` = `listener->vt[0](listener, action)`; vt[10] `sub_1BFF6E0` = id ∈ {3,4,5,11,20,21,22,23,26,27,30} | 35 sites / 4 funcs: `sub_14B71A0`, `sub_150A630`, `sub_150BDE0` (pattern builders, e.g. "TIBU_Reactive_Pattern_1"), `sub_16B2410` (b04/b05) | – | – |
| `sub_14A98F0(task, action)` | `action->vt[9](task+0x18)` | 3 sites, all in `sub_14B71A0` | – | – |
| **`sub_14BE2A0`** | **action executor** = slot 0 of FightTask secondary vt 0x026CAFFC (`task+0x18`); switch on action id 2..30 → C17 calls: vt+620 (11), vt+628 (29), vt+632/636 (24), vt+964/968 (19-21), vt+2132/2136 (26), vt+2184 (27), `sub_14B75D0` (8), `sub_14AFAF0` (15), `sub_14B7460` (30), `sub_14BE080` (21/22/23) | data ref 0x026CAFFC only (b04, b06) | **YES** | **yes**: 2 draws on entry, `0.2 + 0.8*u` passed to `sub_408D70` in case 2 (b03) |
| **`sub_14BE080`** | attack: combo length `n` = uniform in `[v12, v11]` (v11 = 4, or 5 when task+672 ∈ {0,2,7,8,9}; v12 = 2, raised up to 5 when `*(task+684)+8` has 0x40000) → `C17->vt+640(target, n, 1, 0)`; NPC-vs-NPC group (fm+0x8C8, `sub_1529D00`) → `sub_14BDFE0` instead | 1: `sub_14BE2A0` @0x014BE436 | **YES** | **yes** |
| `sub_14BECC0`, `sub_14C17D0`, `sub_14C19F0` | FightTask-band timers / random byte in a data range | 1 / 1 / 2 callers (b03) | – | yes |

Tree content read this pass (b05, string pushes in order; the naming rule of decision-tree.md §2): "Decision Tree Active
Fighter" `sub_12E01C0` and "DT Agile" `sub_150D3B0` have leaves `LDR_Defense_Pattern_1/_Unarmed`, `AGI_Defense_Pattern_1`
under `IsEnemyAttackIncoming` / `IsEnemyDodgeAttacking`, `*_Attack_Pattern_*` leaves, and a node named
"AC3AGI : Random PrefMeleeATK". **Block/parry/counter decisions on the guard side are tree actions** delivered through
`sub_14BE2A0`. Whether the Ground layer makes an independent block/parry roll when hit (`DoAttackHit/Block/Parry`,
handover §3.1) was **not read** (UNPROVEN). `vt+640` = slot 160, the slot number of IHumanGround PerformCombo
(do-enter-fight §5); that C17 *is* that interface is UNVERIFIED here (would need the vt+72(17) implementation).

### S10. Mission, script and other-system overrides

Found as callers of the choke points above (owner = nearest class-info vtable to the data ref, **heuristic**, b04):

| VA | what it calls | owner lead |
|---|---|---|
| `sub_1032990` | StartFight + join | ActivityFight vtable +0x60 |
| `sub_183B3B0` | StartFight | reached from `sub_1D65A50` (Ground context dispatch, data 0x026E8B18): **the execution layer can start a fight** |
| `sub_1AE0830` (×2), `sub_1AE1130` | StartFight | unknown (data ref 0x01AF8D91) |
| `sub_131FC90`, `sub_148D2B0`, `sub_14F5050`, `sub_13B8010` | StartFight | statechart state actions |
| `sub_173E190`, `sub_18644D0` | status 9 | AccomplishmentUniqueEventMonitor +0x74 / CSHumanFightInteractions +0x48 |
| `sub_1B080A0` | status 10 | statechart state |
| `sub_FE1950`, `sub_1B036B0` | order 2 | statechart states |
| `sub_1BE16C0` | order 2 + SetTarget | FireLineManager +0x30 |
| `sub_176C410` | StartFight + SetTarget (assist) | reached from the FM update |

Mission "operators" (e.g. classes `RandomGeneratorOperator` 0x027120B8, `RandomFlowOutputOperator`) were **not**
enumerated as decision sources (UNPROVEN). Every one found here enters through a choke point already listed, so the
section-5 hooks also see them.

---

## 3. Per-guard tick vs manager

| layer | runs | entry |
|---|---|---|
| sight / hearing | per guard (component functor) / per emitter | `sub_103D760` / `sub_1340E60` |
| ReactionHandler (S2), CRLDetect (S3) | per guard, event-driven statechart | `sub_15BD610`, `sub_15B6AD0` |
| CLConflict + enemy rule chart (S5) | per conflict member, every HFSM update event | `sub_17146D0` actions |
| FightTask + tree + executor (S9) | per guard, FightTask slot 25 | `sub_14C3FC0` |
| nav order / goal (S7/S8) | per guard service | `sub_1780610`, `sub_1785ED0` |
| **FightManager** (S4 queue, S6) | **one per world** | `sub_1626AB0` (vt slot 0x026DB734) |
| world alert state (S3) | one per world (`world+0x8E0`) | writer not located |

Easiest whole-replacement: the FightManager (one object, one slot). Everything else is per guard and is better hooked at
the choke functions than replaced.

---

## 4. Random numbers

| item | receipt | tag |
|---|---|---|
| Generator: `s = s*1664525 + 1013904223` (imm 0x19660D / 0x3C6EF35F), used as `s>>8` (24 bit) or `(s>>8)*2^-24` | b01 LCG sweep; decompiles of `sub_154D8C0`, `sub_15E8560`, `sub_6F99C0`, `sub_14BE080` | VERIFIED |
| State: dword at `*(u32*)0x04DD992C + 4` (8-byte heap object) | same | VERIFIED |
| Writers of `dword_4DD992C`: 2, both in `sub_A36900` (0x00A36938, 0x00A36940); 718 refs in 489 functions | b02 memrefs | VERIFIED |
| Seed: `sub_A36900` (1 caller: `sub_A0B430` @0x00A0B569) stores `sub_826630()` = QueryPerformanceCounter (low dword); if 0, `sub_8266C0()` = QPC in ms | b03/b04 decompile | VERIFIED |
| Inline sites: 729 instructions with imm 0x19660D; 666 load the state via `dword_4DD992C` within 8 insns (571 in 0xF00000-0x1E00000); 41 base not in window; 22 other bases | b01 + grouping | VERIFIED count; the 63 non-attributed sites are not classified |
| Decision consumers: tree RandomNode/Weighted, executor `sub_14BE2A0`, combo `sub_14BE080`, chosen attacker `sub_154D8C0`, FM pacing timers, reaction re-trigger delays, sight `sub_103D760` | sections 2/S2-S9 | VERIFIED |
| Other generators in the exe: MSVC `_rand` 0x00F20309 (imm 0x343FD, 42 sites in 0xD355C0-0xD45BD0); LCG 0x41C64E6D in `sub_E8E7D0`/`sub_E8E7F0` (state `dword_4DDD778`) and `sub_10A8BC0`/`sub_10A8D60`/`sub_10A8E20`/`sub_10A8EA0` (per-object state `+0x154`; callers include `sub_10C43E0`, `sub_10E10B0`, `sub_10ECF10`, `sub_15379A0`); MT constant 0x9908B0DF at 0x00DCD527; per-object 0x19660D states (e.g. `[ecx+8]/[ecx+0Ch]` in `sub_192C7F0`, `sub_192C910`, `sub_192D2D0`, `sub_143D1C0`, `sub_1767C60`; `[esi+8]/[esi+0Ch]` in `sub_1546F60`, `sub_15470B0`) | b01, rngscan | VERIFIED as code; purpose of each UNVERIFIED |
| `sub_667170` (used as `>= 0.5` in `sub_15DAE00`) is **not** an LCG: `sub_666BB0` → `sub_495800` | b07 | VERIFIED not-LCG; meaning UNVERIFIED |

**Shared seed verdict:** writing the same state into `*(dword_4DD992C)+4` on both games is mechanically possible
(one dword), but the stream is consumed by 666 inline sites, including per-frame perception (`sub_103D760`) and 95
sites outside 0xF00000-0x1E00000 (their systems not identified). Two games stay in step only if every consumer draws the same number of times in the same
order, which a two-player session with different cameras/positions does not give. Not a usable sync mechanism.
The mod should instead **supply the random-dependent outputs itself** at `sub_14B71A0`/`sub_14BE2A0`/`sub_14BE080`/
`sub_154D8C0`, or save/restore the state around those calls if exact native distribution is wanted (UNVERIFIED design).

---

## 5. Minimal hook set: "decisions external, execution native"

Principle: leave CharacterAI, the CL behaviours and the Ground layer running; replace **outputs** at the choke points.

| # | hook | substitute | why this one |
|---|---|---|---|
| H1 | `sub_14B71A0` (1 caller) | skip native evaluation; build `sub_1C140C0(id)` from the mod's decision and call `sub_14A98F0(task, action)` | every fight action (attack/defend/pattern) of a FightTask; RandomNode draws vanish with it |
| H2 | `sub_14BE080` (1 caller) | combo length from the mod | the one RNG-chosen attack parameter in the executor |
| H3 | `sub_14BE2A0` entry RNG | either accept, or save/restore the LCG state around it | the executor itself must stay native; its two draws only feed a wait time |
| H4 | `sub_15AE100` (3 callers) or `sub_1587230` (1) | veto/replace the reaction candidate | what a guard reacts to (incl. detection start) |
| H5 | `sub_133CBA0` (6 sites) | gate/replace the escalation code | per-guard alert stage |
| H6 | `sub_1625330` + `sub_1620140` | allow only mod-issued conflicts | who fights whom |
| H7 | `sub_156CB00` (+ the clear in `sub_15DABC0`) | mod target per fighter | FM target choice |
| H8 | `sub_129B510` (predicate) or `sub_1620350` (effect) | mod status | fight vs intercept |
| H9 | `sub_6242F0` (3 callers) | mod order | behaviour order; nav state machine stays native |
| H10 | `sub_1785ED0` (4 callers) | mod goal | navigation destination |
| H11 | `sub_161ED30`, `sub_154D8C0`, `sub_15DAE00` | mod token holders / chosen attacker / pacing permission | FM "who may attack when" without replacing the slot builder |

Depends on the ai-off-seam unknown: **none of H1-H11** (they substitute outputs while the native layers keep
ticking). What does depend on it: any plan that *disables* a layer on the remote copy instead of hooking it. Section 1
shows that `AIC+0x24` is the execution-side object, and S9 shows the native executor is inside the decision layer, so
"decision layer off" would also remove `sub_14BE2A0`; the only execution path independent of the decision layer is
driving the Ground interface directly (FightIntents route: IHumanGround slots 75/76/112/113/160).

---

## 6. Open questions

1. CharacterAI per-frame tick entry (needed only if a layer is to be paused rather than hooked). Lead: the HFSM update
   event `dword_2AC26E8` (1388 refs / 274 funcs).
2. What `(*(AIC+0x24))->vt+36(0)` stops (one probe: toggle it on a test guard, watch the Ground stack count
   `u16 *(*(ctx+0xA0)+0x11E)` and the nav order `*(*(svc+0x84)+0x20)`). Write PASS/FAIL first: PASS for "+0x24 is
   execution" = Ground stack frozen while CharacterAI bit state `*(u32*)*(ai+0x40)` still changes.
3. Whether any listener other than FightTask+0x18 receives action objects (`sub_150A630`/`sub_150BDE0` patterns,
   `sub_16B2410`).
4. World alert state (`world+0x8E0`) transitions and the writer of `CharacterAI+0xA0`.
5. Ground-side block/parry/counter resolution when the guard is hit: independent roll or not.
6. Identity of C17 with the IHumanGround interface (vt+72(17) body).
7. Callers in undefined code: `sub_129B510` (5 sites), `sub_1934260` (0x01942A88), `sub_15B6AD0` (0x015BD66C),
   `sub_15B37E0` jmp (0x015BD69A), `sub_15B38A0` jmp (0x015BD6FA) - define and attribute (rule 2).
8. Mission operators as decision sources (not enumerated).
9. AC4BFMP.exe: same choke points? (rule 4; not opened.)

## 7. Negatives (METHOD / COVERED / NAMES)

| claim | METHOD | COVERED | NAMES | verdict |
|---|---|---|---|---|
| "only writer of nav ctx+0x20 is `sub_6220E0`" | xrefs of the install chain only | `sub_6242F0`/`sub_6220E0` callers | none | **UNPROVEN** (no +0x20 write sweep) |
| "no other action listener than FightTask+0x18" | xrefs of `sub_1C140C0`, `sub_14A98F0`, slot read of 0x027271B4 | 4 creating funcs, 3 delivery sites | none | **UNPROVEN** |
| "world alert state writer not found" | decompile of 3 readers + names.md | readers only | AIAlertState (names.md) | **UNPROVEN** |
| "all AI randomness uses `dword_4DD992C`" | raw-exe scan for 0x19660D, 0x343FD, 0x41C64E6D, 0x9908B0DF, 0x6C078965, 0x5DEECE66D, 0x2545F491, 0x6C8E9CF5, 0x9E3779B9; IDA immediate sweep for the first three | AC4BFSP .text | RandomNode, RandomNodeWithWeights, RandomGeneratorOperator (class map) | **UNPROVEN**: other families (xorshift, table-based), calls through pointers and the 63 non-attributed 0x19660D sites not classified; several other generators exist (section 4) |
| "no CharacterAI tick found" | vtable dump 0x026D3CD8 (40 slots), decompile slot 16 | slots listed; bodies of slots other than 16 not read | CharacterAI | **UNPROVEN** |
| "mission operators make no other decisions" | not searched | – | – | **UNPROVEN** |
