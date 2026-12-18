# The shared brain: one decider for every guard, played on a shared clock (2026-11-22)

Owner's goal: "Every guard, their current place in their routine, their exact placements need to be fully synced. Having
the mod be an external source for all of it that is shared between players."

This file combines five static tracks (same day, AC4BFSP.exe md5 `2058342866688f780c8b34526a65bc35`) and records what
the parent session re-checked in IDA (jobs `D:\ac4ida\cc\jobs\q1`-`q5`) and against the journals and the master ledger.
Nothing here was run live. AC4BFMP.exe was not opened: every negative covers the SP exe only.

| track | file | IDA db |
|---|---|---|
| routine and patrol | `brain-routine.md` | a1, jobs `br\b01-b31` |
| decision sources | `brain-decision-sources.md` | a2, `b01-b08` |
| command surface | `brain-command-surface.md` | a3, `bcs1-bcs8` |
| identity, spawn, RNG | `brain-identity-spawn-rng.md` | a4, `p1-p15` |
| netcode (web, sourced) | `brain-netcode-research.md` | - |

---

## 1. Re-verification (parent session)

| claim | how checked | verdict |
|---|---|---|
| One global LCG `s = s*1664525 + 1013904223`, state at `*(0x4DD992C)+4` | q1: decompile `sub_14BE080`, `sub_154D8C0`, `sub_6F99C0` all inline it | VERIFIED |
| Seeded once from QueryPerformanceCounter | q1/q2: `sub_A36900` stores `sub_826630()` (QPC), fallback `sub_8266C0` (QPC ms) | VERIFIED (two tracks found it independently) |
| `0x4DD992C` has 718 xrefs | q1 xrefs, unpaged | VERIFIED |
| Combo length random in [2..5], sent to IHumanGround slot 160 | q1: `sub_14BE080` → `a2->vt[640](target, n, 1, 0)`; 640/4 = 160 | VERIFIED |
| Attacker chosen at random by the FightManager | q1: `sub_154D8C0` picks `arr[(s>>8) % n]` into `+0x48` | VERIFIED |
| Slot 160 (PerformCombo) only fills a request record | q3/q4: vt `0x026E7DC0`+0x280 = `0x1D505E0` → `sub_1861540`: `+0xB64`=1, `+0xB7C`=34, `+0xB70`=n (capped), `+0xB74`=end, `+0xB30`=target handle, timer | VERIFIED |
| `sub_1D505E0` lazily allocates the 0xA80 helper (`sub_1D22EC0`) | q3 | VERIFIED; this is the helper whose `+0xE0` vector blocked DoEnterFight |
| Patrol index at `machine+0x60`, advanced by `sub_1C6F350` | q5: `+96 = +96 + 1`; loop via `sub_5DD9E0`; end writes progress via `sub_5E9000`; random speed via `sub_79F550` | VERIFIED |
| Next goal sent through navigation slot 51 | q5: `sub_1C6F580` calls `(*(*(m+360)))+204` with `m+0x70` | VERIFIED (204/4 = 51) |
| NavigatePatrolLogic vtable `0x0272BE9C` | q5 bytes: slot 0 = `0x01C62730` | read; class name from the track's reflection read |

### Against the journals and the ledger

| ledger / journal entry | track result | agreement |
|---|---|---|
| M3.a: guard ids are minted on the host, spawner back-link absent (`cae66f8`) | ids minted at runtime in spawn order; `GetObjectID` of a guard reads 0; spawner → guard forward link `S+0xCC` (UNPROVEN as a key) | agrees; the forward link does not contradict "no back-link" |
| 10-30 journal: no archetype spawn factory, creation via RowSelector `0x5FAC00 → 0x5FD520 → 0x79BC50` | appearance stream reseeded inside that path at `0x5FD5B7` | agrees |
| Ledger 11-15: NPC locomotion = `NavigateToPosition` slot 49 `0x01793650`, not IHumanGround 0/1 | nav slots 16/17/49/50/54 listed as needing the behaviour layer; patrol goals use slot 51 | agrees |
| Ledger 11-15: strikes from "Decision Tree Active Fighter" `sub_12E01C0`, FightTask context by `sub_14BCB10` | chain FightTask update `sub_14C3FC0` (vt `0x026CB008` slot 25) → `sub_14BCB10` → `sub_14B71A0` → executor `sub_14BE2A0` | agrees, and extends it |
| Ledger 11-16 correction C1: the busy gate reads HumanGroundStage (vt+2756), not behaviour orders | decision track uses vt+2756 as stage, nav order separately | agrees |
| Puppet runs slots 75/76, 160, 112/113 live | command track relies on it | agrees |

### A correction lead for `ops/evidence/ai-off-seam-2026-11-21.md`
The decision track reads `*(e+0xE8)+0x24` (`sub_6F5FF0`) as the actor whose track-1 context is the Ground statechart
(execution), and CharacterAI at `+0x1C` as the decision layer. If the seam document's "CharacterBehavior +0x24" is the
same object, disabling it switches **execution** off, the opposite of its intent. UNVERIFIED that the two are the same
object. The design below does not use that toggle.

---

## 2. What the engine gives us (the facts the design stands on)

1. **Guards execute through one request record per body.** IHumanGround slots 106, 141, 142/144, 152-157, 159, 160 and
   546 only write the record at `*(*(combat+0xC)+0x78)`; the Ground statechart reads it on its own tick (state 168 fight
   idle → 173 attack / 209 fight move). The animation and hit timing come from game data. (command track; slot 160
   path re-verified.)
2. **The native AI already speaks that interface.** The FightTask executor `sub_14BE2A0` maps each decision-tree action
   id to a slot call: AttackNormal → 155 `(target, 0, 34)`, AttackCombos → 160 `(target, n, 1, 0)`, ThrowKnife → 546
   `(target, 7)`. A brain that emits the same calls produces native moves.
3. **Decisions have narrow choke points** (every caller listed in the decision track): tree evaluation `sub_14B71A0`
   (1 caller), combo length `sub_14BE080` (1), reaction choice `sub_15AE100` (3) / creation `sub_1587230` (1), detection
   escalation `sub_133CBA0` (6), fight start `sub_1625330` (16) / join `sub_1620140` (9), FightManager target choice
   `sub_156CB00` (23, one bypass `sub_15DABC0`), attack tokens `sub_161ED30`, attacker pick `sub_154D8C0`, pacing
   `sub_15DAE00`, nav order install `sub_6242F0` (3), nav goal `sub_1785ED0` (4).
4. **Routines are event-driven and deterministic in order.** NavigatePatrolLogic advances the index only when the
   navigation reports arrival and the wait ends; the point order has no randomness. The randomness is in per-point
   speeds (`sub_79F550`, `sub_15E3780`), the nearest-start choice (`sub_5D8D00`) and trap delays (`sub_F8DA90`).
   Guards of one `GcLMTPatrol` trap share one progress entry (`PatrolPath+0x78`).
5. **A shared seed cannot keep two games in step.** The global LCG is drawn at about 700 sites, mostly inlined, and the
   number of draws depends on each frame. The brain must supply the outcomes instead (combo n, attacker, speeds,
   delays), at the hooks above.
6. **Engine ids cannot be shared.** They are minted per process and are map keys. The brain keeps its own NetID map;
   the host decides spawns (`SpawningRequest::Spawn` 0x79B8D0 can be suppressed on the guest); appearance can be pinned
   by the builder seed `selector+4` (UNVERIFIED live).

---

## 3. Architecture

```
            host process                                       guest process
  ┌───────────────────────────────┐                  ┌──────────────────────────────┐
  │ native AI (decision layer)    │                  │ native AI: decision hooks    │
  │   │ hooks H1..H11 capture     │                  │   return "no decision"       │
  │   ▼                           │                  │                              │
  │ BRAIN (mod module)            │  cmd stream      │                              │
  │   policy A: mirror native     │ ───────────────► │ command player               │
  │   policy B: mod's own logic   │ {netId,cmd,args, │   at execTick: slot calls on │
  │   NetID map, RNG outcomes     │  execTick}       │   the local guard copy       │
  │   │                           │                  │                              │
  │   ▼ command player (same code)│ ◄─────────────── │ defender results (counters,  │
  │   at execTick: slot calls     │  outcomes        │   blocks) + player state     │
  └───────────────────────────────┘                  └──────────────────────────────┘
        Ground statechart plays the move on both: same clip, same hit frame, same moment
```

- **One decider.** The brain runs in the host's process. Policy A captures what the native AI decided (engine-accurate
  behaviour from day one). Policy B replaces it with the mod's own logic (coordinated guards, fairness to both players,
  tuned difficulty): this is the owner's "external source". Both emit the same command stream, so B can be phased in
  per decision type.
- **Commands, not animations.** `{netId, cmd, args, execTick}`. Commands: `PatrolAdvance(index, speed)`,
  `NavGoal(pos, reach, orient)`, `Wait(ms)`, `Alert(stage)`, `FightEnter(target)`, `Attack(slot 155 args | slot 160 n)`,
  `Throw(546)`, `Defend(190/192)`, `FightExit`, `Spawn(archetype, selector seed, pos, yaw)`, `Despawn`, `Kill`.
- **Same moment on both machines.** Every command carries a future tick (playout delay). The host delays its own
  execution by the same amount, so neither game is ahead. Research: a steady 100-200 ms delay on NPC actions is not
  noticed because no player is waiting on it (AoE "1500 archers"; Gaffer playout buffers: `brain-netcode-research.md`
  §1).
- **The defender decides its own counter.** The guest's game resolves counter, block and dodge against the windup
  playing on its own screen and reports the result; the host checks only that the attack existed inside a time cap.
  For Honor never delays parries (research §2). This removes the round trip that made counters untimeable.
- **Never start an attack mid-windup on the late machine.** If a command arrives late, shift its start so the full
  windup plays.
- **Low-rate correction.** Guard snapshots at a low rate; blend small errors; snap only above a threshold and never
  mid-attack. The threshold must be measured on AC4 (no published melee figure).
- **Where the authority runs is a deployment choice.** The brain is a module; it can later run in a hidden third copy
  (not stripped of rendering: the world-update walk reads render instances, see `ref/AC4Coop-sail/docs/evidence/
  walk-guard-ext-2026-11-22.md`) for symmetric clients, with no protocol change. A third binary does not remove the
  counter round trip; only the defender rule does.

### Prior art (web, 2026-11-22)
No mod found that syncs enemy AI with tight melee in an engine without native netcode. Skyrim Together Reborn (party
leader hosts the world, NPC ownership transfer; quests stick, followers wander), FiveM OneSync (ownership migration on
top of GTA's own clone system; migration desyncs and lost tasks), Seamless Co-op / Sekiro Online (extend the games'
native multiplayer; Sekiro Online adds client prediction for enemies), Kenshi-Online (server owns NPCs, 100 ms
Hermite buffer; unfinished), JC2-MP (no NPCs at all). Lesson: avoid migrating a running NPC's whole simulation; keep one
decider. Sources in the parent session transcript and `brain-netcode-research.md`.

---

## 4. The one runtime fact the design needs

**R1: does the Ground statechart tick on the guest's guard copies?** The request record is consumed only by that tick
(state 168). It ticks on the puppet (slots 75/76/160/112/113 work live). On guard copies it is untested; the runbook's
AiOff step did not run (no guard at sea).

- If **yes**: keep today's copies, add the command player. Commands go straight to the copy's slots.
- If **no**: stop disabling the guest's guards; let them be full native guards and apply the same decision hooks on the
  guest (return "no decision"), so only brain commands drive them. The hook set is identical; only the copy setup
  changes.

Either outcome has a path; R1 picks which.

**Result 2026-11-22 (tick criterion PASS, n = 1):** `[Coop] GroundTickProbe` (`feat/integration-1121` `87e6cb9`, asi
`8433cf79…`) counted calls to the Ground update slot per context. At sea, 23-30 of 32 guest copies (behaviour disabled,
drive off) ticked at the native rate (~111-118 calls / 2 s; host natives 14-16 of 32 at ~120). Ship-crew bodies, same
bind path as street guards. Not run: slot 160 on a copy → state 173. The Havana half was void (teleport from sea did not
stream the population). So the first branch applies: keep today's copies and add the command player. Receipt:
`ref/AC4Coop-sail/docs/evidence/ground-tick-r1-2026-11-22.md`.

**Part 2 (same day): FAIL, not attributable.** DoEnterFight then PerformCombo on 5 copies at sea: no enter, no state 173.
An AI-on native control refused identically with the same empty node list (`fsm+0xE0`), so the refusal is the setup
(friendly crew vs own captain), not the copy. Lead (UNVERIFIED): slots 76/160 are known to work only on the puppet, which
runs with its behaviour **enabled** in Ground. Open: the producer of node 107 (static), then a hostile-target run (Havana
start or boarding). Pre-registered check (write before running):
- Rig at a land spot with guards (Havana (47, -73) per the handover), both copies, `AiOffProbe` / `[AiOff]` on.
- **PASS (ticks):** on the guest copy of a guard, the Ground active-state count `u16 *(*(ctx+0xA0)+0x11E)` and the
  current state change over 30 s while the host guard walks; a slot-160 call on the copy is followed by state 173.
- **FAIL (does not tick):** both values constant for 30 s while the host guard demonstrably changes state.
- **Control:** the same reads on the puppet (known to tick).

---

## 5. Stages, each with its oracle (PASS/FAIL without opinion)

| stage | builds | oracle |
|---|---|---|
| S0 | peer clock (NTP-style 4-timestamp pings, min-delay of last 8, slew never backwards) + tick-stamped command lane | offset estimate vs the shared QPC on one PC: p95 error < 5 ms |
| S1 | R1 probe (above) | PASS/FAIL as written |
| S2 | attacks: policy A captures `sub_14B71A0`/`sub_14BE080`, both games run slot 155/160 at execTick | both logs `attack_start` for the same NetID within 1 frame (33 ms) for ≥ 99 % of attacks, clock-corrected |
| S3 | defender-resolved counters | guest counter success rate on LAN within 10 points of the host's against the same guards; owner confirms timing |
| S4 | patrol: brain owns arrival → `PatrolAdvance(index, speed)`; random speed supplied | per guard, `machine+0x60` equal on both for 10 min; position error p95 < 0.5 m |
| S5 | spawn and identity: host decides, guest spawn suppressed, NetID map, appearance seed | every guard within 60 m of either player has a NetID on both; zero unmatched for 10 min |
| S6 | alert and perception through `sub_133CBA0` / `sub_15AE100` | stage equal on both for every NetID ≥ 99 % of samples |
| S7 | policy B (mod's own decisions) per decision type | same oracles as S2-S6 with B on |

Order: S0 and S1 first (S1 is the only live unknown), then S2+S3 (the owner's top complaint), then S4-S6.

---

## 6. Open (each UNVERIFIED until checked)
- R1 (section 4).
- The pointer path from a guard entity to its NavigatePatrolLogic machine (routine track proposes a vtable scan for
  `0x0272BE9C` with `+0x164` == entity).
- How a counter outcome surfaces on the defender's side and how the host applies it (slot 353 `sub_1D0DB00` builds a
  FightDamageEvent; the counter path itself is not traced).
- Whether the Ground layer makes its own block/parry roll when hit.
- Guard posts and custom idle actions (`GcLMTGuardPost`, `CLGuardPost`): not traced.
- Streaming: keeping guards alive near the player who is not the engine's local player (`sub_5A8AC0`, removal queue
  `mgr+0x48`); the crowd update calls `GetPlayer` directly.
- Mission and script decision sources.
- AC4BFMP.exe prior art: how its co-op modes keep NPCs in step (rule 4).
