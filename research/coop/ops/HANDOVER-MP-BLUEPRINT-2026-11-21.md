# Handover: multiplayer as a blueprint for the single-player exe (2026-11-21)

For the agent that continues the AC4 Black Flag co-op mod (DeepSeek or anyone else). Written by the Claude session that
did the guard-fight work of 2026-11-16/17. Read `ops/RULES-RE.md` and the root `AGENTS.md` first; every rule there
applies to everything below.

**Tags used here**
- **VERIFIED**: decompiled or disassembled on `AC4BFSP.exe` (md5 `2058342866688f780c8b34526a65bc35`) and, where
  stated, seen live. The receipt file is named.
- **LEAD**: from another binary (X360 MP PDB, PS3 DWARF, ACU) or from a journal I did not re-check. Verify at its own
  PC address before coding against it.
- **UNVERIFIED**: nobody has checked it.

---

## 1. The question and the verdict

**Question (owner):** can Unity's "Storm" multiplayer method, or AC4's own multiplayer code, be applied to the AC4
single-player exe?

**Verdict**
- **As compiled code: no.** Neither can be grafted onto `AC4BFSP.exe`.
- **As a design: yes.** The mod already follows it, and each remaining feature should be built the same way:
  *a small network message + a call to a function the single-player exe already has*.
- **Best blueprint:** AC4's own multiplayer (same engine generation), with Unity's Storm as the second reference.

### Why a graft does not work
1. **Layouts differ between the builds** (LEAD for the MP side, VERIFIED for the SP side where an address is given).
   Receipt: `ops/evidence/x360-mp-2014-pdb.md`.
   - HumanGround: the SP object starts 4 bytes earlier; `IHumanGround` slots are shifted (+18 near GetFightStage,
     +60 near GetHumanGroundStage).
   - FightDamageEvent: 0xE0 bytes in MP, 0x170 in SP (vtable `0x02700720`).
   - FightManager and the health services are laid out differently.
2. **The network hooks are not in SP.** MP code expects `Entity+0x110 INetEntity*`, replicated datasets and
   replica-side executors (HumanGround vtable slots 18-29, `AIComponent::UpdateDuplicatSingleThreaded`). The SP
   HumanGround context vtable `0x026E8AE8` ends after about 18 slots. Strong LEAD from vtable shape, not a full proof.
   A case-sensitive string search of the SP exe finds 0 hits for `NetProtocol`, `NetObject`, `Memento`,
   `HumanReplica` (name search only: rule 5 applies).
3. **The MP netcode sits on Ubisoft's online layer** (HackNet / DuplicatedObject sessions). Out of scope by policy
   (no Ubisoft online services, no DRM), and not useful for a two-player peer link.
4. **No symbols for the PC MP exe.** The names come from a 2014 X360 build (PowerPC). They say what exists, not where
   it is on PC.

The reverse (run SP content inside the MP exe) fails too: the MP exe has no open world, ships or missions.

---

## 2. The method to follow

One pattern, used by everything that already works:

1. **One owner per thing.** The owner simulates it; the other game shows a copy.
2. **Send decisions and results, not simulation.** A message carries an intention ("enter fight with guard X") or a
   state snapshot ("sail = 2", "hull = 8625").
3. **Apply through the engine's own function.** Never write a field the engine derives.
   - Rule from `ops/JOURNAL-2026-11-21.md` §3: enumerate a field's writers; if a per-frame writer exists, call the
     owner; if a writer clamps to another field, set the clamp too.
4. **Damage goes to the victim's owner**, who applies it natively.
5. **Identity is mapped, not shared.** SP object ids cannot be rewritten
   (`ops/evidence/object-id-writability-2026-11-21.md`, verdict B). Use the host-id table for mirrored bodies, `0` for
   the local ship, position for static objects.
6. **Every new behaviour behind an ini flag, default 0, with the PASS/FAIL bar written before the run.**

---

## 3. Mechanism map: multiplayer design → single-player lever → status

### 3.1 Fights (guards vs the second player)
**Design references**
- AC4 MP (LEAD): no attack-token class; `FightManager → Team → TeamMember`; attacks through `IHumanGround`
  `Can/DoEnterFight`, `SetFightFocusTarget`, `Attack`, `PerformCombo`; hits resolved by `DoAttackHit/Block/Parry`.
- ACU (LEAD, `C:\Users\Administrator\AU-RW`, branch `origin/acu-85-coop-re-plan`, `docs/findings/ACU-RE-0102`,
  `-0105`, `-0092`): fights send **inputs only**; each game picks and plays the moves locally; damage is routed to
  the victim's owner.

**What is built and VERIFIED live** (receipts: `ref/AC4Coop-lobby/docs/evidence/conflict-gate-2026-11-17.md`,
`s7-fight-intents-2026-11-15.md`, `player-damage-relay-2026-11-16.md`, `attack-forward-2026-11-16.md`)
- `[Coop] FightIntents=1`: the guest's fight enter / attack / exit are applied to its puppet on the host through
  `IHumanGround` slots **75/76** (Can/DoEnterFight), **160** (PerformCombo), **112/113** (Can/DoExitFight), PC
  numbering. HumanGround = `*(Human+0x720)`, interface at `hg+0x10` (vtables `0x026E8AE8` / `0x026E7DC0`).
- `PuppetFightStim` (default 1): on each applied enter/attack the puppet posts stimulus **257** to that guard, laid
  out as `sub_17B7A80` does it: `sub_FA3260()` allocates; `+0x10` = id, `+0xC` = receiver handle, `+8` = source
  handle; `sub_64A020(ev, receiver)`.
- The native chain that then runs on the host (all decompiled 2026-11-17):
  - selector `sub_15AE100(mgr, stim, float)`, thiscall `retn 8`; installs `mgr+0x80` = stimulus clone (the target is
    the stimulus source) and `mgr+0x88` = reaction; the reacting body is `mgr+0x70`;
  - driver `sub_15B37E0` → `sub_1587230` → reaction `vt[0x24]`;
  - fight-start reaction vtable **`0x026B1BF0`**, slot 9 = `sub_1343D30` → `sub_1342F70` (cdecl, 5 args) →
    `sub_1625330(fm, attacker, target, u8)` thiscall `retn 0Ch`;
  - `sub_1622990` creates teams (0x148 bytes, ctor `sub_1561DC0`); `sub_156D040` creates the round (0x3B0 bytes,
    ctor `sub_1561050`) and sets the team key = faction of its first member.
  - Layout: `world = *(e+0x5C)`; `fm = *(world+0x8DC)`; round = `*(*(e+0xE8)+0x98)` (**AIComponent**+0x98, not the
    AI object at `+0x1C`); team list `fm+0x30C`, count u16 `fm+0x312`; team key `team+0x18`; faction =
    `sub_133A4C0(e)`.
- Fight end: `ConflictKeepPuppet=2` and `FightKeepOnConflictEnd=2` (live ini). They mirror the engine's own test in
  `sub_17BFF50`: keep while a fighter targeting the puppet is within the squared radius
  `*(float*)(dword_4DE6D48 + 0x2AC)`; else the engine's drop action runs (`sub_17895F0` → `0x0161F860` →
  `sub_161F420`). Value 1 keeps the fight for ever; do not use it.
- Hits on the guest: `PlayerDamageRelay` (the host's hit is scored with `sub_199A160` and posted as a DamageEvent on
  the owner) or `AttackForward=1` (warning + hit phases of the FightDamageEvent rebuilt on the guest).

**What is broken (owner's verdict 2026-11-17):** on the guest the fight is "delayed and laggy", counters cannot be
timed, hits do not match the guard animations, with either relay.
- Cause not measured yet. Candidates: animation (entity lane, buffered) and hits (intention lane, immediate) are on
  different timelines; the host copy runs slowly while its window is unfocused; logging; old guard placement.
- A Claude session, "Guest combat sync" (`guest-combat-sync`), was started on 2026-11-17 to measure this on
  `feat/launcher`. **Check `git log` on `ref/AC4Coop-lobby` and `docs/STATUS.md` for what it left before touching
  the same files.**
- Recommended design if the measurements support it (the ACU way): the guest's **own copy** of the guard performs
  the attack from the forwarded decision (drive it through its `IHumanGround` slots as `FightIntentApply` drives the
  puppet), so animation, warning and hit come from one local source. UNVERIFIED that a mirrored guard copy accepts
  those calls.

### 3.2 Guard state on the guest
- Design (LEAD, AC4 MP): AI runs only on the master; copies receive position updates, the running logic, reactions,
  detection info and targets as entity ids.
- Built: host → guest entity lane (`EntityState` in `src/netstate.h`): position, rotation, action alias, blends, hp,
  death.
- **Gap, VERIFIED in code:** the guard alert `stage` is captured (`phase1.cpp`, `m_HumanGroundStage`), sent
  (`net.cpp`, `EF_STAGE`) and decoded, but **nothing on the guest applies it**. Each game runs its own guard
  perception, so guard state diverges (seen live 2026-11-17).
- **Not merged:** the GuardPlace rework is only on `feat/enemy-placement` (`ref/AC4Coop-enemy`). The deployed build
  uses the older placement path.
- Next: merge GuardPlace into `feat/launcher`; then apply `stage` on the guest through the engine's own transition
  (find the HumanGroundStage setter first; do not write the field).

### 3.3 Guards perceiving the second player
- VERIFIED: sight and detection ask `GetPlayer` (`sub_70E810`), so the puppet is never a candidate natively.
  - `[Coop] GuardSeesPuppet=1` (live ini since 11-15) redirects the three call sites that choose the target:
    `0x0103D61D`, `0x0103D7A1`, `0x0131EFD5`.
  - Sight stimulus 8 is posted by `sub_102DD90` (called from `sub_10320C0`); detection starts in `sub_131EF30`
    (`+0x74` = target, `+0x64` = the body it is about).
- Open: whether a guard detects the puppet **before** it attacks. Three stealth tests on 2026-11-17 were invalid or
  inconclusive (host death, weak scripted provoke, the fight never ending under keep = 1). Rerun with keep = 2 and
  the owner driving the guest.
- Known player-relative helpers not patched: `0x6F6010`, `0x65A660`, `0x1B06D30`; the intake filter chain
  `sub_15B6AD0` → `sub_15AE4F0` (drops by reaction priority and faction) was read, not traced live.
- Map of the whole path: `ops/evidence/guard-ai/perception.md`.

### 3.4 Remote player movement and traversal
- Design (LEAD, AC4 MP): ground movement = **steering target + speed, extrapolated on the copy**
  (`NetCharacter` SteeringData, `MoveReplicationMode` FULL_MOVE / STEERING_ALONE / STEERING_BLENDED); in-air position
  and yaw are sent directly; state changes travel as **context transitions** (`S2C_Transition`,
  `NetProcessReceivedTransitions`), keyed by `ActorContextID`.
- Built: the puppet is driven by position/animation writes plus the `NativeReplica*` flags.
- VERIFIED SP levers (receipt `ref/AC4Coop-lobby/docs/evidence/traversal-moves-2026-11-16.md`):
  - context exit `sub_52C330`, enter `sub_52DFF0(Human*, id)` (`retn 4`), transit `sub_52DF90`, current id
    `0x0052C2E0`;
  - ids: 4 Ground, 6 InAir, 7 Ledge, 8 Walling, 9 NarrowObject, 10 Swim, 30 Climbing, 31 Hanging;
  - Climbing decides its exits from a condition table: evaluator `sub_1583780`, dispatcher
    `sub_1581EE0(list, u16 id, arg)` (`retn 8`); `NativeReplicaClimbExitGate` holds condition 17 while the peer
    climbs.
- Open:
  - the replica does not shimmy along a wall (2.26 m error; no climb condition fires for it). Leads: move builders
    `0x01B65599`, `0x01B61B4D`, `0x01B5DDBA`;
  - the puppet's first spawn faults inside `BuildEntityWithSelector` in 4 of 7 solo runs (2 game crashes at
    `0x004D98F9`);
  - Ground's 644-state chart and the Ledge / NarrowObject / Hanging / Swim tables are not decoded.
- Next for smoothness: try the MP way. Drive the puppet's ground movement with a steering target and speed through
  the SP movement interface (LEAD: `IHumanGround` SetDirection / SetSpeedRatio are MP slots 0/1; `CSrvNavigation`
  NavigateToPosition is MP slot 40; PC slot 16 = `sub_1780610` is VERIFIED to match NavigateContextChange). Match by
  behaviour, never by MP slot number.

### 3.5 Damage and health
- Design: the owner applies damage and replicates life (ACU `SendFightDamageEventToMaster`, AC4 MP
  `D2M_SendDamageKillEvent`).
- Built and VERIFIED live: `PlayerDamageRelay`, `OwnerDamage`, `PuppetMaxLife`.
- SP health: reached through `e+0xE8 → +0x1C → AI`, service array at `ai+0x70` (count u16 `ai+0x76`); player
  service vtable `0x0269BBF8`, NPC `0x02712F60`; life int16 `+0x5C`, max `+0x5E`.

### 3.6 Gameplay objects (ships, forts, boarding, collectables)
- Design: Storm mementos = per-class state snapshots.
- Built by DeepSeek, VERIFIED live per its journal (`ops/JOURNAL-2026-11-21.md`, `ops/SESSION-2026-11-20.md`):
  - one container for 118 `GcL*` classes: `entity+0x60 → GameplayCoordinatorComponent → +0x60 coordinator →
    +0x64 GcL* logic` (class = its vtable);
  - `src/coord_enum`, `src/coord_sync` (per-class identity / extract / apply), channel `IC_COORD = 12`;
  - `GcLShip` (`0x026A34E8`): sail `+0xCC` through setter `sub_1220960`; hull `+0xD0` through setter `0x1225A10`,
    then `+0xD4`;
  - helm lever `sub_11FE840(ship, 1|0)`; boarding predicate (bit 95 at `GcLShip+0x40` and byte `+0x540`); fort
    damage `0x17E5DF0`.
- Open: AI ships have no guest-side identity until ShipMirror (`c82a696`, `feat/live-tests`) is ported to
  `feat/launcher`; helm authority; boarding objective state; no fort instance found yet.

### 3.7 Ownership migration
- Design: ACU hands an NPC to the nearest player (claim about 50 m, release 55-89 m); AC4 MP has
  `MigrateToPlayer/Station`.
- **Not built, and not recommended yet.** The host owns every NPC. Build this last, after host-authoritative play
  is smooth: it needs the guest to simulate owned guards and the host to mirror them, which doubles every lane.

---

## 4. How to use `AC4BFMP.exe` as the reference
It ships beside `AC4BFSP.exe` in the install (rule 4: check it; state which binary every claim covers).

1. Copy the exe out of the install before opening it (the install is read-only by policy). Make your own IDA
   database under `D:\ac4ida\<name>\`.
2. Pick **one** mechanism (for example: how a copy is steered on the ground).
3. Find it on PC MP:
   - by its strings, if any survive (UNVERIFIED that RMC names are in the PC MP exe);
   - by matching a neighbour you already know in SP (same compiler, same engine: identical helper functions have
     identical bytes apart from relocations);
   - with the X360 names in `ops/evidence/x360-mp-2014-pdb.md` as a guide to what should exist.
4. Read what it does to the copy and **in what order**.
5. Find the SP function that does each step. If SP lacks one, say so with METHOD / COVERED / NAMES.
6. Rebuild only the thin part in the plugin: receive the message, call the SP functions. Small self-contained
   routines (an extrapolator, a blend) may be rewritten as our own code against SP layouts.
7. Never copy bytes from the MP exe into the plugin or the SP process, and never patch it to run.

---

## 5. Suggested order of work
1. **Guest combat timing** (the owner's top complaint). Measure first; see 3.1.
2. **Merge GuardPlace** from `feat/enemy-placement`, then **apply the guard `stage`** on the guest (3.2).
3. **Puppet ground movement by steering** (3.4), then the puppet spawn fault.
4. **Detection of the puppet before it attacks** (3.3), with the owner driving.
5. **AI-ship identity** (port ShipMirror), then the remaining `GcL` classes (3.6).
6. **Ownership migration**, last (3.7).

---

## 6. State of the code (2026-11-17, check before relying on it)
- `ref/AC4Coop-lobby`, branch **`feat/launcher`**, `b95b7a5`, pushed to remote `fork`. Deployed ASI `62c7e5c7…`.
  Contains: FightIntents, PuppetFightStim, keep = 2, both damage relays, AttackForward, SenseOwnerGuard, the climb
  exit gate.
- `ref/AC4Coop-conflict`, branch `re/conflict-gate-probe` (local only): the probes `ConflictProbe`
  (`src/conflict_probe.cpp`: fight start, build, reaction drive, selector, detect start) and the `[PL] gate` line.
  Port them when you need to see the fight chain.
- `ref/AC4Coop-enemy`, `feat/enemy-placement` (local commits beyond `844586f`): GuardPlace and DeepSeek's docs.
- `ref/AC4Coop-sail` (`feat/sail-memento`), `feat/ship-coop`, `feat/live-tests`: ship work.
- Live ini (`AC4Coop.ini` in the install): `FightIntents=1`, `IntentLane=1`, `GuardSeesPuppet=1`,
  `ConflictKeepPuppet=2`, `FightKeepOnConflictEnd=2`, `AttackForward=1`, `NavNullGuard=1`, `FightSkipPuppet=0`;
  eight probes set to 0 (backup `AC4Coop.ini.pre-probes-off.bak`).

---

## 7. Test rig notes that cost time this week
- **`tools\two_copy.ps1` restores the ini when it returns.** A flag that is read lazily (at the first fight intent,
  or re-read every 2 s) must be written again after it returns, and restored at the end.
- **Check both players' life in every run.** A scripted host fight killed the host in 30 s; the world reload voided
  the test without any error.
- **Scripted fights (`tools\two_copy_fight.py`) are too weak to make guards hostile.** The owner is willing to drive
  the guest; prepare the pair, say exactly what to do, score the logs afterwards.
- **Soldiers near the save spot are not hostile on sight.** A stealth test there needs a real provocation first.
- **Search the ini by exact key name.** A search for `sight` missed `GuardSeesPuppet=1`, which had been on for days.
- **When editing the ini with a regex, match `[^\r\n]*`, not `.*$`,** or the line loses its `\r`.
- **Know which object a pointer is.** Two bugs this week: reading `+0x98` on the AI object instead of the
  AIComponent, and passing the puppet's Human component where its entity was needed.
- **Rig lock:** `D:\AC4-RE\rig.lock` (who, why, when). Check no `AC4BFSP.exe` runs before deploying; restore the ASI
  and release the lock afterwards. Launch from the exe, never through Steam.
- **Two copies share one PC.** The unfocused copy may run slowly (UNVERIFIED); measure frame time before blaming
  the netcode.

---

## 8. Open items, each UNVERIFIED until someone checks it
- Why the guest's fight feels delayed (3.1).
- Whether a mirrored guard copy on the guest accepts fight calls through its own `IHumanGround`.
- Whether `PuppetFightStim`'s direct post equals a native emit in every case (it skips no engine filter that
  `sub_17B7A80` applies, but only stimulus 257 is sent).
- Why a guest that presses nothing took about a quarter of the expected hits under `AttackForward`.
- Why enlisted guards stop attacking once the fight trigger stops being reposted.
- The class name of reaction vtable `0x026A0A10`, and which stimulus ids map to which reaction (data-driven).
- Whether the PC MP exe keeps the RMC name strings.
- Everything in `ops/evidence/guard-ai/unverified-disposition-2026-11-17.md`.

---

## 9. Execution log (Claude session "guest-combat-sync", branch `feat/launcher` in `ref/AC4Coop-lobby`)
One line per step: done / awaiting owner / blocked, with the commit and the evidence file. Newest last.

- 2026-11-21 14:25 **state recovered.** The `AC4BFSP.exe` running at 14:20 (pid 29936, started 13:53, asi `9ff85b93`,
  commit `e6a0a5c`) was DeepSeek's `ref/AC4Coop-sail` build, not a leftover of this session: left alone; it had exited by
  14:35. The rig lock of 2026-11-17 was stale and was released. Nothing of this session was still deployed.
- 2026-11-21 14:35 **step 1, part 1 done** (`baa5a98`, pushed to `fork/feat/launcher`): `[Coop] CombatTimingProbe` and
  `[Coop] GuardActionLane`, both default 0. Measured on an idle pair: a host guard's action reached the guest's copy a
  median 331 ms late (p95 398 ms) and 27 % of switches never played; with the lane 42 ms (p95 60 ms), 89 % played. Frame
  time does not depend on window focus. Evidence: `ref/AC4Coop-lobby/docs/evidence/combat-timing-2026-11-17.md`.
  Hit and warning timing in a fight: not measured yet (next line).
- 2026-11-21 14:36 rig fix `b006387` (EntityHost per copy) cherry-picked to `feat/launcher` as `bc406a8`. On this
  branch the join copy already ran as guest (second-instance rule, `phase1.cpp` `g_entHost = 0`), receipts in the
  evidence file, run 2.
- 2026-11-21 15:20 **step 1, owner fight scored** (`7d65095`): lane off, guard hits landed 251-378 ms before the swing on
  the guest (n = 18); `GuardActionLane=1`, linked copies |skew| p95 45 ms (n = 10); frame time not the cause. Fixed in
  source, NOT run: warning re-post fault (unaligned vectors, `0x018BD72D`), `RespawnHitGraceMs`. **AWAITING OWNER:**
  "can counters be timed" with `GuardActionLane=1` (and the `AttackForward=0` baseline). Evidence
  `ref/AC4Coop-lobby/docs/evidence/combat-timing-2026-11-17.md` run 3.
- 2026-11-21 15:25 **step 2 started:** GuardPlace ported (`b76ae83`, `7f40fdc`); `[Coop] GuardStageApply` built and gated,
  NOT run (latest commit on `feat/launcher`; bar in `docs/evidence/guard-stage-apply-2026-11-21.md`). Next: run its
  scripted A/B (the save starts at sea: teleport both copies to Havana (47, -73) first), then steps 3-6.
  Rig left clean: DeepSeek's asi `9ff85b93`, ini and at-sea save restored, lock released.
- 2026-11-22 08:15 **taken over by the parent Claude session** (owner: "look at the work deepseek has done, then take
  over and continue yourself"). The deployed line is now DeepSeek's integration branch `feat/integration-1121`
  (`feat/launcher` + ShipMirror port + coord sync), pushed to `fork` for the first time at `8ba74a6`.
- 2026-11-22 08:15 **VERIFY-SESSION steps 1/2/2b/5/7 run unattended** on `a8a1165` (`db928886`): provenance and the
  original guard PASS; `GcLBoardingBattle` reachable PASS; 2b and 5 inconclusive at the rig's spot (no `[Tune]` line;
  the player is not sailing, so `SailTestCycle` finds no local ship); 3/4/6 need a person; **step 7 (soak) FAIL**:
  the guest died at minute 4 in an unguarded sibling leaf `0x0075A1D3`.
- 2026-11-22 08:15 **guest crash fixed** (`84cb4fe`, `8ba74a6`, pushed; deployed asi `d2a3b0cd`):
  - `[Coop] ShipMirrorInstantiate` (now **default 1**) builds mirror proxies through the engine's instantiate
    `sub_527BA0` instead of the shallow clone;
  - two 11-minute soaks with it (6 proxies) had no crash and no null render instance; the old route died within
    5 minutes twice;
  - `[Coop] WalkNullGuardExt` (default 0) guards the three remaining leaves as a fallback.
  - Evidence: `ref/AC4Coop-sail/docs/evidence/walk-guard-ext-2026-11-22.md`.
- 2026-11-22 08:15 **step 3 (puppet spawn fault): diagnosed, not fixed.**
  - Stale builder REFUTED from the 11-16 logs (same builder object and selector fault, then succeed 2 s later).
  - A fault inside `sub_5FAC00` leaks one frame of the engine's per-thread duplication stack.
  - Diagnostics (address, stack, depth) and `[Coop] PuppetBuildRecover` (default 0) built; 0 faults in 6 builds today,
    so not yet observed with them.
  - Evidence: `ref/AC4Coop-sail/docs/evidence/puppet-spawn-fault-2026-11-22.md`.
- Still AWAITING OWNER: "can counters be timed" with `GuardActionLane=1` (step 1); runbook steps 3 (walk near a
  guard), 4 (helm) and 6 (boarding).
- 2026-11-22 11:45 **shared-brain research + R1.** Five static tracks and a design:
  `ops/evidence/guard-ai/brain-design-2026-11-22.md` (bf-coop `9667a46`). R1 run with `[Coop] GroundTickProbe`
  (`87e6cb9`, evidence `e0107fc`, pushed): the Ground statechart **ticks** on bound, disabled guest copies (23-30 of 32,
  native rate). Next: slot 160 on a copy → state 173, then stage S0 (clock + tick-stamped command lane).
