# Guard AI: statechart and decision layer (static, 2026-11-14)

Binary: `AC4BFSP.exe`, md5 2058342866688f780c8b34526a65bc35, image base 0x400000. IDA 9.3 headless on
`D:\ac4ida\a4\AC4BFSP.exe.i64` (opened with DBFL_KILL, so nothing was saved). Jobs and outputs are in `D:\ac4ida\a4\w\j1..j50`.
Parsers: `D:\ac4ida\a4\tree.py` (statechart builder decompile + static `.data` → state tree) and `pe.py` / `dwscan.py`
(raw dword scans of the exe). Everything here is **static**. Nothing was probed live.
"VERIFIED" means read in a decompile, disasm or raw bytes at the cited VA. "UNVERIFIED" means an interpretation that is
not proven.

## 0. Summary

- **There are two statechart systems, and they must not be mixed up.**
  - **(1) The Human *Ground* context.** A generated, table-driven chart with 644 states. It is ActorContextID 4 on AIActor track 1 and executes moves.
  - **(2) The runtime-built "StatechartState" HFSM.** Every AI behaviour (`CL*`) is one machine of this kind, and so are the
    AI-logic chart of `CharacterAI`, `ReactionHandler`, `CLConflict`, the conflict-rule charts and `CLInterceptEntity`.
  - The behaviour orders (2 = fight, 7) and the fighter status (1/2) are decided in system (2). There is
    **no "fight" ActorContextID** (PS3 enum `ActorContextID`, `ops/evidence/ps3_enums_focus.txt`), so combat never switches the Human context.
- **The brief's offsets for the Ground chart need a correction.** The stack is not on the context. It is on a helper:
  `helper = *(ctx+0xA0)`, `stack = *(u16**)(helper+0x118)`, `count = *(u16*)(helper+0x11E)` (`sub_1D80950` passes
  `*(this+0xA0)` to `sub_1D65BB0`). `ctx+0x118` is the wrong address.
- **Centre (coordinator lead 1).** Fighter status 1 and status 2 are two sibling states of the **CLConflict** chart (builder
  `sub_1396440`): state 8 (enter `sub_1397450` → status 1) and state 7 (enter `sub_1396F60` → status 2). The events into
  them, `dword_4DECF64` (→ 8) and `dword_4DECF68` (→ 7), are posted every update by the **enemy conflict-rule chart**
  (builder `sub_17146D0`, class vtable 0x026EDB4C, size 0x110). Its deciding predicate is
  **`sub_129B510`**, which **reads the target** (path reachability to the target's nav location, the target's +0xC8 object, the
  target's Human context). The bundle builder `sub_13B8010` binds **CLFight to state 8** and **CLInterceptEntityDefault to
  state 7**, and CLInterceptEntity's init `sub_1939470` issues **order 7**. So status 2 and order 7 are the same branch.
- **Coordinator lead 2.** `CharacterAI` is itself a statechart machine (AI-logic chart, builder `sub_7D4300`). The "bit 4 of
  `[[ai+0x40]]`" is its **active-state bitset, state 4** (0x027B5860). The CL held in `[[ai+0x30]+0x10]` is the behaviour bound
  to that state (slot 4). CLReaction's own chart contains **no escalation** to CLConflict. A CLConflict is created only by
  conflict starters such as `FightParams` slot 9 `sub_1343D30` → `sub_1342F70`.

## 1. Function table

| VA | Role | In → out | How verified |
|---|---|---|---|
| `sub_1D80950` | Ground ctx vt slot 15 (+0x3C) update: lazily creates the 0xA80 helper at ctx+0xA0, then `sub_1D65BB0(helper, ev)` | ctx → helper | decompile j11 |
| `sub_1D65BB0` | Ground dispatch: walks stack `*(helper+0x118)` from root; result code = target (bits 0-9), LCA (10-19), keep (30). Target ≥ 0x284 → `sub_52DFF0(Human, target-644)` = switch ActorContextID | helper | decompile j1 |
| `sub_1D634D0` / `sub_1D5E6E0` | Per-state reaction / entry switch (644 cases) | state id | decompile j1/j13; table in `statechart-ground-states.tsv` |
| `sub_1D63440` | Enter state: push, entry action, descend through the default child (entry writes it to helper+4) while the leaf bit `byte_2ABC488` is 0 | | decompile j1 |
| `sub_52C220` / `sub_52DFF0` / `sub_52DF90` / `sub_52C2E0` | AIActor: update 5 tracks / enter on main track `*(u8*)(Human+0x100)` / transit / GetCurrentContextID(track) = `*(ctx->vt[9]()+4)`, default 2 | | decompile j13 |
| `sub_16F1A40` | Human registers contexts: Ground (class 0x026E8AE8, Human+0x720) and Human+0x760 on track 1; others on tracks 2/3/4 | | decompile j12 |
| `sub_16E9E40` | Checks `sub_52C2E0(track 1) == 4` before using Human+0x720 → the 0x026E8AE8 context is **Ground (id 4)** | | decompile j12 |
| `sub_9FDF50` / `sub_9F1610` / `sub_9F1540` / `sub_9F17B0` | HFSM builder: state(def, parent) / transition(obj, from, evLo, evHi, to) / internal reaction(obj, state, ev) / new event id | | decompile j1/j3/j6 |
| `sub_A014A0` → `sub_A00FD0` → `sub_A00470` | Post an event. Reactions come from the table at `*(*(machine+0x20)+0x4C)`, which is shared by all machines with the same owner (`machine+0x20`) | | decompile j2/j4/j7 |
| `sub_1396440` | **CLConflict chart builder** (def `dword_4DF2558`, 32 states). Machine ctor `sub_13B7250`; CLConflict vt 0x026BA440 slots 13/14 = `sub_1397430`/`sub_1397440` post the root activate/deactivate (`dword_4DF9224`/`dword_4DF9228`) | | decompile j26/j27 |
| `sub_1397450` (via thunk `sub_13A1430`, slot 8 of state vt 0x026B8E6C) | CLConflict state 8 enter: `SetFighterStatus(e,1)` (`sub_1620350`), posts `dword_4DECFE4`, `sub_154D4C0(1)`; deactivates if there is no FM | e = `clc+0x64` | decompile j27 |
| `sub_1396F60` (slot 8 of state vt 0x026B8EC4) | CLConflict state 7 enter: `SetFighterStatus(e,2)`, posts `dword_4E3CE84` | | decompile j27 |
| `sub_138E000` (via thunk `sub_1396EE0`, state 10) | `sub_15C6300(e,1)`, posts E221D0/E221D8 | | decompile j28 |
| `sub_17146D0` | **Enemy conflict-rule chart builder** (def `dword_4E1757C`, 13 states). Machine = vt 0x026EDB4C (ctor `sub_1732AA0`), +0x60 = conflict-info struct (`sub_127E4B0`) | | decompile j28, disasm j34 |
| `sub_17150B0` / `sub_17150C0` / `sub_1715050` / `sub_1714FD0` / `sub_1715130` | Rule chart per-update actions: post E64 (status 1), E68 (status 2) or E6C | info = machine+0x60 | definefunc j29 |
| **`sub_129B510`** | **Status-1 predicate.** Reads the target | info | decompile j30 |
| `sub_12932E0` / `sub_1293230` | Target reachability (path end ≤ 1.2 m from target, z in [-1, 1.5]) | info, target | decompile j5/j31, disasm j35 |
| `sub_129B940` | Refreshes info each update: `info+4 = sub_15F0260(e)`, path query `sub_47EA80` from guard to the target's nav location; result goes to info+0x70 | | decompile j30 |
| `sub_127E630` / `sub_127E710` | Fallback when unreachable: the target's Human (`sub_7026E0`) vt+0x48(13) is non-null, and the target's track-1 context id is in {3,4,6,8,13} | | decompile j31 |
| `sub_15E5020(fm,e)` → `sub_15DABC0` | Guard's fight **target entity** (fd = `*(*(e+0xE8)+0x98)`, rec = fd+0x40, which must be in fm+0x30C list) | | decompile j30/j36 |
| `sub_13B8010` | Builds the conflict bundle per member: CLConflict(0x84) + CLFight(0x188, `sub_176FE10`) + FightTask(0x2F0, `sub_14AF480`) + rule(0x110) + CLInterceptEntityDefault(0x88, `sub_1BD67A0`); `sub_A02340` binds them to CLConflict states; `sub_73C380` installs | | decompile j48 |
| `sub_1342F70` | Single conflict start (FightParams path). Gates: `sub_133FAA0(target)`, faction `sub_1711500` | | decompile j40/j49 |
| `sub_1343D30` | `FightParams` (vt 0x026B1BF0) slot 9: conflict from stimulus (+8 handle) → `sub_1342F70(...,a4=1)` → `sub_197D230(guard, clc, stim)` | | decompile j49 |
| `sub_191E460` | CLInterceptEntity chart builder (def `dword_4E23840`, 91 states). Machine = CLInterceptEntity (vt 0x02706450, 0x2A0) | | decompile j2 |
| `sub_1939470` | CLInterceptEntity vt slot 8 (init): `machine+0x5C = AIC+0x94` (nav), **order 7**, nav ctx+0x58 = &machine+0x264 (100.0f) | | decompile j10 |
| `sub_1920680` | CLInterceptEntity state 27 (hash 6362B6DD) reaction on `dword_4DED978`: **order 7** + post `dword_4E23154` | | decompile j1, tree |
| `sub_1946A80` / `sub_19438E0` | CLCustomNavigation chart (def `dword_4E24998`, 29 states). State 27 instance slot 8 = `sub_19438E0`: order 7 (or 0 when `machine+0x102`) | | decompile j20/j21 |
| `sub_11EE640` | CLReaction chart builder (def `dword_4DEA590`, 15 states) | | decompile j41 |
| `sub_158BE10` | ReactionHandler chart builder; state 3 handles `dword_4E061AC` with `sub_15B6A80` | | decompile j41/j44 |
| `sub_15B6CD0` (thunk `sub_15BD680`, state-instance vt slot 8 at 0x026D5248) | ReactionHandler: if AI-logic state 4 is active, defer the new reaction (+0xB4/+0xB8) and post E061AC; else `sub_15B37E0` starts it | | decompile j40 |
| `sub_7D4300` | **CharacterAI AI-logic chart builder** (def `dword_27B60D0`, 27 states) | | decompile j46 |

## 2. Data structures

**HFSM machine (every CL behaviour, CharacterAI, ReactionHandler).** The `CL*` object *is* the machine:

| Offset | Meaning | How verified |
|---|---|---|
| +0x0C | definition | ctors `sub_13B7250`, `sub_1935DB0`, `sub_1218ED0`, `sub_1732A10` |
| +0x18 | (ptr, cnt) slots | same ctors |
| +0x20 | owner. `sub_702660(owner)` = `*(*(owner+0x20)+0x88)` = entity; `*(*(owner+0x20)+0x84)` = AIComponent (its +0x94 = nav, its +0x24 = Human) | decompile j36 |
| +0x30 | **per-state bound-object array**, index = `stateDef+0x3E` | |
| +0x40 | **active-state bitset**, bit = `stateDef+0x42` (state index) | readers `sub_1202EA0`, `sub_192DD70`, `sub_128E170`, `sub_15B6CD0` |

- **State def** (static `.data`, 0x58 bytes):
  - +0x04/+0x0C/+0x14/+0x1C: (ptr, cap|flags u16, cnt u16) arrays of children / transitions / internal reactions (0x14-byte objects: +8 guard fn, +0xC action fn, +0x10 event) / handlers (8-byte {fn, &event}).
  - +0x24 parent (set at runtime), +0x28 initial child, +0x2C name hash, +0x3E bound-object slot, +0x42 state index, +0x4C instance factory.
  - The factory installs the state-instance vtable. Slot 8 and slot 9 hold the overridden actions (paired `++`/`--` in `sub_1927930`/`sub_1927970` → enter/exit, **UNVERIFIED**: the framework call site was not found).
- **Transition object** (0x18): +4 from, +0x10/+0x12 event range, +0x14 target, +8/+0xC guard/action (only for `.data` objects).
- **Ground context.** ctx (0xA4, vt 0x026E8AE8); ctx+4 = Human; ctx+0xA0 = helper (0xA80); `helper[0]` = ctx.
  - Stack: `*(u16**)(helper+0x118)`, count `u16 helper+0x11E` (root first, deepest last).
  - Pending transition action at helper+8; data object at helper+0xC.
  - Double-buffered request records at helper+0x130 / helper+0x5D0, selected by `*(helper+0xA70)`.
- **Human / AIActor.** Tracks at +8 (stride 0x30, +0x14 current ctx, +0x28 factory, +0x2C track id). +0x100 main track (u8). +0x108 AIActorData.
- **Conflict-info** (rule machine +0x60, ctor `sub_127E4B0`):

| Offset | Meaning |
|---|---|
| +0x00 | guard entity |
| +0x04 | float from `sub_15F0260` |
| +0x08 | byte "no path" (set to 1, cleared when the query is issued) |
| +0x70 | path-query state; **2 = success** (`cmp [esi+70h],2` @0x12933AA) |
| +0x74 | byte (0xFF = none) |
| +0x7C | path handle (`sub_4690B0`) |
| +0xA9 | byte |
| +0xAC | machine that receives E64/E68 |

## 3. CLConflict chart (`sub_1396440`): where status 1 and status 2 live

```
[31] root 7F8F0456 ─ [0] idle --E4DF9224(activate, sub_1397430)--> [30] active --E4DF9228--> [0]
 [30] ─ [18] 35839BA1 (init [16]) : [16] --E4DF21CC--> [17] --E4DF21C4--> [15]
         [15] 030034F4 (children 13,12,4,5,14; init=0 → parallel regions, UNVERIFIED)
           [12] AB0CBE72 ─ [11] CF1C9854 (init [9]) --E4DECF70--> [6] 7C7409FB --E4DECF74--> [11]
               [9] 77322CCD "undecided" : E64→[8]  E68→[7]  E6C→[10]
               [8] 5C7846C0 STATUS 1 (enter sub_1397450; bound object slot 1 = CLFight)  : E68→[7]  E6C→[10]
               [7] 09691559 STATUS 2 (enter sub_1396F60; bound slot 3 = CLInterceptEntityDefault) : E64→[8]  E6C→[10]
               [10] ADE13FD4 (enter sub_138E000)                                      : E68→[7]
           [4] 4BA54369 : [3]/[1]/[2] on E221D8/DC/E0 ; [5],[14] reactions only
         [13] AC5DB39A : bound slot 0 = enemy rule machine (sub_1732AA0)
 [30] ─ [29] F5090DD7 ([26]/[28]/[27]), [22] 7CED335C ([20]/[19]/[21]), [25] E47BE4F7 ([24]/[23])
```

E64/E68/E6C/E70/E74 = `dword_4DECF64..74`, registered by `sub_1283080` (a shared event group). Bindings are VERIFIED from
`sub_13B8010` (`sub_A02340(off_29408A0, CLFight)`, `(off_2940964, CLInterceptEntityDefault)`, `(off_29407F4, rule)`), with
`*off_29408A0 = 0x2940850` (state 8, slot 1), `*off_2940964 = 0x2940968` (state 7, slot 3), `*off_29407F4 = 0x29407F8`
(state 13, slot 0), read from raw bytes. Whether entering state 7/8 auto-activates the bound object is **UNVERIFIED**. State 6's
update `sub_13C6E20` activates its own bound object explicitly through vt+0x34.

**Enemy rule chart (`sub_17146D0`).** The decider, run every update (event `dword_2AC26E8`, written by `sub_6F8380`, 1388 refs):

```
[6] CE5B092B (init [4])
  [4] 64C0C11D undecided  upd sub_17150B0 : needs FM && target=sub_15E5020(fm,e)
        1. sub_128B9A0 (guard in fight: sub_15C65A0(e) && e+0x9C kind 2 && sub-kind 1/13 && sub_1409960) -> E68 (status 2)
        2. sub_127EA20 (fd+0x360!=2, target == sub_15DA790(fm) [fm+0x304 record], sub_1013C00(world+0x8E0)) -> E6C
        3. sub_129B510 -> E64 (status 1)
        4. sub_127E950 (guard in fight) -> E68 (status 2)
  [2] 4D12F89F (=status 1)  upd sub_17150C0 : sub_127E980 -> E6C ; elif !sub_129B510 && in-fight -> E68
  [5] A0657A68 (=status 2)  upd sub_1715050 : sub_127E980 -> E6C ; elif sub_129B760 -> E64
  [3] 5624190F (=E6C)       upd sub_1714FD0 : !sub_127E980 && in-fight -> E68
  [0]/[1] via E4DE8350/54 ; [1] upd sub_1715130
  on E74 the states re-post their own event (sub_1715030/1715090/1715110)
```

**`sub_129B510` returns 1 (status 1) unless:**
- (a) there is no target (`sub_15E5020`==0) and fm+0x3CD is 0 and (info+0xA9 or !fd+0x180); or
- the guard has no reserved position (`sub_15C59B0(e,1)` == 0-vector or `sub_15C5AC0`==FLT_MAX), it is not one of
  {fd+0x364, fm+0x9B8==e, fd+0x360==2, `sub_15C5510`, `sub_15C6AE0`}, and while in fight:
  - `sub_127E5A0` is set (info+4 > `sub_13DBB50(e)`), or
  - `sub_13FB1D0(e, target, 9.0)` is true (target moving away: velocity at `sub_528290(target)`+0x90, |v|² ≥ 11), or
  - the target is **unreachable** (`sub_12932E0`, or `sub_1293230` when info+8) **and** not (`sub_127E630` && !`sub_127E710`).

A guard that has a fight slot position skips all of this and returns 1. When not in fight, only a distance test applies.

## 4. Escalation reaction → conflict (coordinator lead 2)

- **CharacterAI is a machine** (chart `sub_7D4300`). The CL behaviours are bound to its states (slot = `stateDef+0x3E`):
  - [6] 3BABC247 → slot 0, [8] EC2111A2 → 1, [7] C4748331 → 2, [10] 902B7065 → 3 (siblings under [9]/[11]).
  - **[4] D7B45D84 → slot 4** (under [5] 0940952F).
  - [14] → 5, [2] → 6, [24] → 7, [23] → 39, [20] → 51, [22] → 52.
  - "Bit 4 of `[[ai+0x40]]`" = state [4] active. `[[ai+0x30]+0x10]` = its bound behaviour. VERIFIED from bytes: 0x027B5860 has +0x42 = 4 and +0x3E = 4.
- **Transitions** around [4]:
  - [11] --E2AC0C1C--> [5] (init [4]).
  - [4] --E2AC0C28--> [3].
  - [3] --E2AC0C1C--> [4].
  - [5] --E2AC0C20/E2AC0C18--> [11].
  - E0C1C has 85 references (broad).
- **ReactionHandler deferral.**
  - Its state 7 enter `sub_15B6CD0` tests that bit.
  - If the bit is set: store the candidate (+0xB4/+0xB8), post E061AC → state 3 `sub_15B6A80` → `sub_15AE8C0` + post E0C28. This moves the AI chart [4]→[3] and so requeues the slot-4 behaviour.
  - If the bit is clear: `sub_15B37E0` starts the candidate (candidate(+0x88)->vt+0x20 check, `sub_1587230`, then ->vt+0x28) and posts E061A0.
- **CLReaction chart** (`sub_11EE640`):
  - [0] --E4E17598--> [13] (init [7]).
  - [7] (upd `sub_1202F30`, after the delay at +0x68..+0x7C): goes to [12] if slot-0 object exists, else to [6].
  - [12] runs the slot-0 object (`sub_121E090`/`sub_121E0E0`) then E4B4→[6].
  - [6] starts the slot-1 object (`sub_121E130`), then E4CC→[5].
  - **No transition or action posts CLConflict events or calls `sub_1342F70`/`sub_1343D30`/`sub_1625330`/`sub_197D230`**. METHOD: full tree of the chart + decompile of every action. COVERED: the CLReaction chart only. NAMES: its 3 bound objects were not opened. Verdict: UNPROVEN for the bound objects.
- **CLConflict creators:**
  - `sub_1343D30` (`FightParams` slot 9: target = stimulus+8 handle) → `sub_1342F70`.
  - Group builder `sub_13B8010` (called from `sub_13C8C90`).
  - Other `sub_1342F70` callers: `sub_135F770`, `sub_136DB10`, `sub_1469880`, `sub_1981480`, `sub_19C01D0`, `sub_1B7E400`, `sub_1C2E050`, `sub_1C50970` (not read).
- **Target gates in `sub_1342F70`:**
  - `sub_133FAA0(target)`: fails if the target's AI object (`*(*(t+0xE8)+0x1C)`) vt+0x34 is true. For vt 0x026D3CD8 that is `sub_753330` = `*(ai+0x98) && **(ai+0x98)` || `*(u8*)(ai+0x8C)`.
  - `a4 && sub_1711500(e,t)` (same or allied faction). `sub_13B8010` uses `sub_17114C0` (hostile).

## 5. Ground chart (state ids for the probe logs)

- Reading recipe:
  - `Human = *(*(e+0xE8)+0x24)`.
  - `ctx = *(Human + 8 + 0x30*track + 0x14)`; the Ground ctx has vptr 0x026E8AE8 on track 1.
  - `helper = *(ctx+0xA0)`; ids = `((u16*)*(helper+0x118))[0..*(u16*)(helper+0x11E)-1]`, root first.
- Full table (643 rows, 477 leaves): `statechart-ground-states.tsv`. It gives per state the entry fn, the reaction fn and the
  constant transitions (target(lca) or ctx:N), plus incoming edges. Guard column = heuristic (predicate on the line before
  the return).
- Context switches out of Ground: 650 → 6 InAir, 654 → 10 Swim, 664 → 20 HayStack, 665 → 21 HidingDoor (`sub_1D49FD0`,
  `sub_1D0ED50`).
- External queries of single Ground states (each `sub_1CD7xxx` = "is state N on the stack"):
  - 109 by 8 callers, including FM-area `sub_15CB420`, `sub_17FDBD0`, `sub_1806940`, `sub_1815C90`.
  - 280-300 by `sub_1815850`.
  - 168-231 by `sub_1813C60`..`sub_1814A70`/`sub_18212F0`.
  - 488-546 by perception `sub_1041B50`/`sub_1074410`/`sub_1074A40`/`sub_1075B20`.
- Semantic names for states are **not available** (no name strings; UNVERIFIED for any label). Fight is not a separate context.

## Where a puppet target can differ from the player target

| # | Code point | Condition read | Tag |
|---|---|---|---|
| 1 | `sub_12932E0` @0x12933AA | `info+0x70 == 2` (path query to target succeeded) | VERIFIED read; puppet value UNVERIFIED |
| 2 | `sub_129B940` (path dest) | target's nav service `*(*(t+0xE8)+0x94)` vt+0x64 = `sub_1793480` (cached poly +0x104 when stamp +0x100 is current, else from +0x88/+0xF0/+0xF4, else position +0x10C..0x114); or `sub_5220D0(t)+0xE0` when non-zero | VERIFIED read |
| 3 | `sub_12932E0` @0x1293330 | target `+0xC8` object → `sub_159C200` out-byte must be set | VERIFIED read, meaning UNVERIFIED |
| 4 | `sub_12932E0` / `sub_1293230` | target position (`sub_413460`) vs path end ≤ 1.2 m; z diff in [-1, 1.5] | VERIFIED |
| 5 | `sub_127E710` | target Human (`sub_7026E0`) track-1 context id must be 3/4/6/8/13 | VERIFIED |
| 6 | `sub_127E630` | target Human vt+0x48(13) non-null | VERIFIED read, meaning UNVERIFIED |
| 7 | `sub_13FB1D0(e,t,9.0)` | target velocity `sub_528290(t)+0x90` moving away | VERIFIED |
| 8 | `sub_15E5020` / `sub_15DABC0` | target record must be in fm list (fm+0x30C) | VERIFIED |
| 9 | `sub_127EA20` / `sub_127E980` | `target == sub_15DA790(fm)` (record fm+0x304 = the player record, set only for role 7 per BRIEF) **→ the puppet can never satisfy this** | VERIFIED read |
| 10 | `sub_12932E0` @0x1293355 | CLInterceptEntity bound on the conflict owner && its state bit (`sub_128E170`) → unreachable | VERIFIED |
| 11 | `sub_133FAA0` (conflict start) | target AI `+0x8C` / `*(+0x98)` byte | VERIFIED |
| 12 | `sub_1920680` / `sub_1939470` | order 7 when the CLInterceptEntity runs (bound to status-2 state 7) | VERIFIED |

## Top 3 candidates and the cheapest live check

1. **Unreachable target in the rule predicate (`sub_129B510` → `sub_12932E0`) keeps the guard in status 2.**
   - Mechanism: `sub_129B940` paths to the puppet's nav location. The puppet's own nav service is idle, so its poly/position is stale.
   - Compare puppet vs player:
     - `rule = *(*(clc+0x30)+0)`, where `clc` = the CLConflict machine (vptr 0x026BA440, `clc+0x64` == guard).
     - Read `*(u32*)(rule+0x60+0x70)` (expect 2 for the player) and `*(u8*)(rule+0x68)`.
     - Read the target nav fields `nav=*(*(t+0xE8)+0x94)`: +0x88, +0x100, +0x104, +0x10C..+0x114 vs the real entity position.
2. **The CLConflict sits in state 7 (status 2), so the bound CLInterceptEntityDefault → CLInterceptEntity issues order 7 (`sub_1939470`).**
   - Read `*(u32*)*(clc+0x40)`: bit 7 vs bit 8. Also read `*(*(clc+0x30)+0xC)` (slot 3) and look for a CLInterceptEntity (vptr 0x02706450) whose bitset `*(m+0x40)` has bit 27 (state 6362B6DD).
3. **Fallback gate `sub_127E710`/`sub_127E630` on the puppet's Human.**
   - Read `*(*(Human_p + 0x38 + 0x14) + 0xC) + 4` (track-1 context data id). The 0x026E8AE8 vptr at `Human_p+0x4C` means Ground (4).
   - Also read the Ground stack of the puppet. A non-allowed context id makes `sub_129B510` return 0.

The address chain from a guard to `clc` is not fully mapped. `sub_73C380` installs the CLConflict into the AI and the slot is
UNVERIFIED. A read-only heap scan for vptr 0x026BA440 with `+0x64 == guard` works without it. For the reaction case:
`ai = *(*(e+0xE8)+0x1C)`, bound behaviour = `*(*(ai+0x30)+0x10)`, state-4 flag = `*(u32*)*(ai+0x40) & 0x10`.

## Live confirmation (run 26404): the puppet's CSrvNavigation is uninitialised
+0x88 = 0, +0x100 = -1, +0x10C = (0, 49.07, 0), +0xA = 0, against the player's valid values. See the combat-nav.md
"ROOT CAUSE" section. This matches candidate 1 (puppet unreachable in the rule check, so status 2).
