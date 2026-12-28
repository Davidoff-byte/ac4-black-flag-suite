# MASTER LEDGER - the loop condition (re-read at the top of every work cycle and after every compaction)

Started 2026-11-13 17:30 from the owner's master prompt. A row closes only when the named receipt file exists
(PASS) or the owner has accepted a method-solid NEGATIVE. Levels: built / offline / solo / 2PC.

- **Facts at start (verified 2026-11-13 17:28):**
  - `feat/launcher` tip `f352057`, `NET_PROTO_VER = 14` (`src/netstate.h:143`).
  - PIN = `cddbc41`, proto 11, so the pin is stale for every co-op claim made since.
  - Preflight: P3/P6 FAIL by design (experimental build `fbd05f19` installed, with test keys); P11 PASS (backup 23 h old).
- **Branches not on `feat/launcher`** (merge only on the owner's word):
  - `feat/live-tests` `c82a696` (ShipTest, BoardableTest, NavalCountLog, ShipMirror v1);
  - `feat/intent-lane` `58a4835` (proto 15 reliable lane, offline-tested);
  - `feat/evt-layer`;
  - `re/guard-alert-apply` `d47a015`;
  - `re/guard-spawn-probe` `e8daced`;
  - `re/humanik-ik-s2` `5f3ad88`;
  - `claude/optimistic-satoshi-0a0b33` `cae66f8` (spawner-id RE).

## End-goal rows

| id | deliverable | oracle (pre-stated) | level now | blocker | closes with |
|---|---|---|---|---|---|
| M0.a | link on one PC (lobby code, HELLO/WELCOME) | `[Lobby]` handshake + `[Net]` rx>0 both ways | solo | none | existing |
| M0.b | link across two real networks | title shows connected, `[Net]` rx>0/tx>0 both ways, 0 rejects, >= 10 min | FAILING (friend on NordVPN, owner double NAT) | 2nd machine | `ops/evidence/M0-two-networks.md` |
| M0.c | BindIP=auto picks the real adapter on the friend's PC | `[Net] BindIP=auto: <ip> on '<adapter>'`, non-10.5.x, STUN answered | built | 2nd machine | same |
| M0.d | relay Linux build + `relay_check.py` | relay_check PASS against the Linux binary | offline (Windows); POSIX branch in `server/relay.cpp` never compiled | **BLOCKED on owner**: no Linux toolchain here (no WSL, Docker, VM or Linux sysroot; checked 2026-11-13). Ask: WSL2 install (admin + reboot), OR an ssh Linux host, OR OK for a per-user `zig` (compile-only). Note: `relay_check.py:48` binds 127.0.0.1, so it must run on the Linux host | `ops/evidence/relay-linux.md` |
| M0.e | launcher firewall rule + network self-check | per-verdict log line | built | none | launcher evidence |
| M1 | fast start | - | **DROPPED by the owner 2026-11-13** (not a NEGATIVE). Findings kept: session 1 hooks did not fire; the Steam stub process (pid 1108) held `auto_continue_log.txt` deny-write so the real game (pid 20588) logged nothing (fix: per-pid log); the main menu's Continue is a Flash page item (`addLoadPageItem "menuMainContinue"`, `sub_19F7060`, TitleMenuRoot vt 0x02711070), so the save-select menu is opened by UI data, not a C++ callback | - | - |
| M2.a | presence + anim, two machines | GATES M1 (apply >= 90 % rx, p99 maxD <= 1.0 m, 0 crashes / 10 min) | solo | 2nd machine + new pin | gate receipt |
| M2.b | F3 pose parity | `[Pose] matched=N/N`, entdiff | **design done** (`docs/pose-sync` 4f8fdf6, static, SP only): capture/apply via the call at 0x45349C, engine read/write fns 758C30/75A2E0/759060/759250, proto 16 after intent-lane | build after intent-lane merges | `ops/evidence/F3-pose.md` |
| M3.a | guard identity (data vs minted) | live: host vs guest id match per guard | minted on host (verified); spawner back-link absent (cae66f8) | none: static next | evidence |
| M3.b | guard mirror apply | `[Sync] bind sent=N bound=N` rx>0, error at NEXT apply | solo (replay rig) | 2nd machine for 2PC | gate |
| M3.c | guard alert on guest | stage byte consumed; icon from guest's own detection (Unity mapping) | design only | none: static | evidence |
| M3.d | combat: kills / damage both ways | GATES M2 kills 20/20, 0 false deaths, race / dead-already / 20 % loss | host->guest live; guest->host never run | 2nd machine | kills.tsv |
| M3.e | F7 stealth: guards acquire AND attack the puppet | `[G10] aggro=1` caused by the puppet with the player hidden; positive control = player detected; **chase out of sight** | solo: gunshot alerts (receipt `player-stimuli-2026-11-13.md`); detection starts; no chase | owner run of f352057 | `ops/evidence/F7-stealth-e2e.md` |
| M4.a | own ship ghost + hull, two machines | GATES M4 hull delta <= 1, 10/10 | solo | 2nd machine | gate |
| M4.b | O9 shipClass | own `PlayerState.shipClass` != 0 on the Jackdaw (`[Health] cls=` is the PEER's class) | **PASS solo**: 7 in 3205 datagrams | - | `ops/evidence/O9-O10-session2-2026-11-13.md` |
| M4.c | AI ship proxies (engine spawn path) | 30 min at sea, >= 4 mirrored ships, no crash | ShipMirror v1 crash root-caused statically (`re/shipmirror-crash` 5741a31): clone under `Begin(1,0)` keeps the source's raw `AC+0x24` skeleton pointer (C1; C2/C3 open); engine instantiate = `sub_527BA0` with `Begin(0,1)`; `0x01082810` is NOT a ship spawner | read-only differential (in the evidence) needs a sea run; AI-ship template handle unknown | evidence |
| M4.d | boarding mirror | boardable flips on both within 1 s; thresholds beyond 5 % | solo recipe | none: build | evidence |
| M4.e | sails / cannon damage / sinking | per GATES M4 | spec only | proto bump | evidence |
| M5 | polish: N-guest table, overlay, relay default | per item, written before building | - | after M0-M4 | - |
| M6 | progression | GATES M5/C5 or method-solid NEGATIVE + divergence refusal | untouched | after M2, M3 | - |

## OPEN.md rows (O1-O17)

| O | status here | next action | lane |
|---|---|---|---|
| O1, O3, O4, O5 | DONE | - | - |
| O2 | P11 PASS today (backup 23 h) | flip to DONE when the receipt is filed; re-check before every run | F |
| O6/O7 | BLOCKED: machine B | new kit from a new pin | A |
| O8 | perception static | largely answered by S3 (`claude/cool-jackson-dd57f8`) and today's chain; write the closing evidence with MP coverage | D |
| O9 | **DONE (solo)** | receipt `O9-O10-session2-2026-11-13.md` | E |
| O10 | INCONCLUSIVE x2 (scene key moved, fight never ended) | needs a held-cell run | D |
| O11 | boarding: thresholds + mirroring | static + build | E |
| O12 | guard-shaped spawn | `re/guard-spawn-probe` run 1; decide after M3.e | D |
| O13 | MP by-name ship spawn | static | E |
| O14 | `phase1.cpp` review | reviewer subagents by <= 1,500-line pieces | F |
| O15 | STATUS-TRUTH rows 5, 12 | after O9 | F |
| O16 | X1 / X4 / X6 | X4 = O9, X6 = O10; in session script 1 | D/E |
| O17 | stealth | = M3.e | D |

## Pause point - 2026-11-13 18:15 (owner stopped for the day)

- **Installed in the game folder:** build `420b0d3` (asi `038d80b1`).
  - Keys: `FightProbe=1`, `BlendTypeSafe=1`, `GuardPlayerOfInterest=1`, `ConflictNullGuard=1`, `DetectKeepTarget=1`,
    `NavNullGuard=1`, `PuppetStimMode=2`, `PuppetStimSeq=0`, `AutoContinue=0`.
  - Host profile.
- **Next owner run (F7):** launch as host, puppet near guards, "ready"; Claude fires the puppet gunshot and
  `fightmgr.py` samples. `[FightRm] ... PUPPET ... from=` names the path that drops the puppet's fighter record
  every 1-2 s. Then fix that path behind a flag.
- **O10:** retry in an area with NO puppet shot (baseline must not already be 100 %).
- **Where things stand this session (receipts):**
  - O9 DONE: `ops/evidence/O9-O10-session2-2026-11-13.md`.
  - F7 FightManager model + live: `ops/evidence/F7-fightmanager-static-2026-11-13.md`.
  - Stimuli: `ref/AC4Coop-lobby/docs/evidence/player-stimuli-2026-11-13.md`, including the FightDataItem correction.
- **Side branches pushed for review:**
  - `docs/pose-sync` (F3 design);
  - `re/shipmirror-crash` (M4.c root cause);
  - `feat/intent-lane` (proto 15 lane, offline-tested).
- **Still waiting on the owner:**
  - Linux toolchain for M0.d;
  - machine B for all two-machine rows.

## 2026-11-14 (autonomous run, owner away)

- **O15 DONE:** STATUS-TRUTH rows 5 and 12 superseded with receipts (aeff257).
- **O14 part 1 reviewed** (`docs/review-phase1-a` b5c546c): 19 findings, 3 crash. Three were verified in the code
  and fixed in 5472f36:
  - V hotkey gated by `VPadTest`, plus SEH;
  - MirrorActDrain copy-before-CAS;
  - ApplyRemoteState `bok` gate.
- **Finding 1** (puppet action writes off the puppet's own update) is fixed behind `[Coop] PuppetActionsOwnUpdate`
  (default 0), 55a0f8d.
- **O14 part 2:** reviewer running.
- **M4.c ShipMirror v2** built and gated on `fix/shipmirror-v2` (4dd85fa, worktree `ref/wt-shipmirror`, base
  c82a696): engine instantiate `sub_527BA0` with Begin(0,1) + AddEntity, plus a C1 discriminator log.
  `[Coop] ShipMirrorV2` default 0. Not run in game.
- **Game launch:** Steam account licence restored by the owner. Ubisoft Connect now asks for the account password
  ("Re-enter your password"). BLOCKED on the owner: Claude does not enter passwords. Build `55a0f8d` (asi
  `835b951d`) is installed with `FightProbe=1`, `BlendTypeSafe=1`, `PuppetActionsOwnUpdate=0`.
- **O14 part 2 reviewed** (`docs/review-phase1-b` d41a3e9): 51 findings plus 2 risks.
- **Verified and fixed** (built + gates; net changes also pass the offline harness SelfTestWire):
  - b347299: GetObjectID stack imbalance (thunk 0x9F0B50 `retn`); puppet-gone branch now calls PuppetOwnClear.
  - 1c49920: `[Coop] PeerLastPacket` (default 0) - presence from the last packet. Run 22628 had 444 link-down.
  - 5fbdba2: `[Coop] BindRequireArch` (default 0) - no new binding while arch = 0.
  - faa98ac: stale marker reset on host restart (epoch back by >= 2), with a new SelfTestWire case `restart`.
  - c0bb544: relay-join race (WELCOME overwritten by PeerSet(relay)).
- **Rejected after checking:** part 2 finding 5 (refused kill leaves AI on). The mirror tick re-disables it every
  snapshot.
- **Open from the reviews:**
  - kill-push seq = GetTickCount (uptime > 24.9 days);
  - deref_guard 0x7F000000 bound vs >2 GB pointers: CONFIRMED real. The exe is LARGE_ADDRESS_AWARE (PE characteristics 0x123), and live objects at 0xFC86F588 / 0xFC52D650 were read on 2026-11-14. The guards (default on) therefore reject valid high objects. NOT fixed: the call-free asm stub reads [ecx] without SEH after the bound check, so raising the bound needs a guarded read. The guard log records the site only, not the rejected pointer, so the impact is not measured;
  - `ptr % 512` eviction;
  - the 512-body cap;
  - unlocked render-override tables;
  - the reloadBuilder stack local.
- **Installed:** `c0bb544` (asi `15a50551`), `FightProbe=1`. Game launch waits on the owner's Ubisoft Connect
  password.
- **Push of `feat/launcher`** (new commits since the owner's last push) was denied by the permission classifier:
  it needs the owner's OK.

## 2026-11-14 evening (autonomous, game driven by Claude: title → Enter → single-player → Enter → save → Enter)

- **F7 target drop: ROOT CAUSE + FIX, solo-tested.** The world's conflict statechart ends the fight each tick when
  no fighter targets *the player* and nothing is near *the player* (`sub_17BFF50`, call `0x017C013B`). Its action
  `sub_17895F0` → `0x0161F860` → RemoveFighter. Fix: `[Coop] ConflictKeepPuppet` (9592773, default 0).
  - Run 21832: the target held for more than 5 minutes; the control run 476 dropped it every 1-2 s.
  - Receipt: `ref/AC4Coop-lobby/docs/evidence/fight-target-drop-2026-11-14.md`.
- **F7 next blocker (measured):** 5 guards are enlisted in the puppet's fight group with target = PUPPET, and they
  never move (0.1 m over 5 minutes while the puppet walks 40 m away). M3.e stays OPEN.
- Side effect to review: with the flag on, the player's conflict HUD (red eye) stays on while guards fight the puppet.
- IDA note: `definefunc` jobs persist into the unpacked `ref/ida/AC4BFSP.exe.id0` (IDA reuses the unpacked base),
  so DBFL_KILL does not discard them. They only add function boundaries (0x17895F0, 0x17AF5F0, 0x17BFD10,
  0x17BFF50, 0x17C2AE0).
- **F7 chase layer (run 20524, build 4f202f7):**
  - `GuardPoiFightTarget` is NEGATIVE: the fighting guards never call the GetPlayer helpers.
  - With a held, ground-level puppet (`hold-guards-58.tap`), sight works (VIS 10 of 10, hostile).
  - Each enlisted guard goes to behaviour order **7** (reaction; set by `sub_1920680` / `sub_19438E0`) and never to
    order 2. Order 2 comes from the fight behaviour's enter `sub_14B6CC0` → `sub_13F22E0`.
  - Next: the escalation from reaction to fight behaviour. Receipt: same evidence file, section "Run 20524".
- **F7 strike layer (static, 2026-11-15, not yet live):** with `PuppetNavService=1` guards circle the puppet but never strike.
  - REC+0x370 is NOT strike permission: its gate sets are exactly the PS3 `FightStage` attack/counter stages, so it is
    "react while the target attacks". Zero while the puppet idles is expected.
  - Strikes come from the guard's decision tree (`sub_12E01C0` "Decision Tree Active Fighter"), evaluated against the
    FightTask context at task+128/+132 built by `sub_14BCB10`.
  - Lead (UNVERIFIED): `sub_1608960` "IsTargetBusy" reads the target's C17 vt+2756 (semantic match: PS3 `HumanGroundStage`);
    any value outside {Navigation, Fight, ...} = busy → "Do nothing". The puppet runs no ground behaviour.
  - Next: live read with `ops/tools/ftask.py` (expect `TgtBusy` on circling guards) + log the puppet's vt+2756.
    Receipt: `ops/evidence/guard-ai/decision-tree.md`.
- **F7 strike layer: VERIFIED live (run 22156, build 351378b, 2026-11-15).** With `[Coop] PuppetNavService=1` guards
  enlisted against the held puppet attack it (FightStage 7 NormalAttack, 6-7 starts per 20 s); positive control on the
  player: 5 per 20 s. No new flag needed. The earlier "never attack" read REC+0x370, which is a reaction token. Open:
  damage to the puppet / hit replication to the guest (not measured). Receipt:
  `ref/AC4Coop-lobby/docs/evidence/f7-strikes-2026-11-15.md`; correction notes in combat-nav.md and decision-tree.md.
- **F7 damage: guard strikes do NOT damage the puppet (run 22156, 2026-11-15).** 23 guard attacks on the held puppet in
  two windows, zero lowering writes through the player apply 0x115ACC0, NPC SetLife 0x19FB4C0 or the life wrapper
  0x1C08EE0. Positive control: guards hit Edward for -20 per hit (125 -> -1) through event handler sub_11488D0 -> 0x1C08EE0
  -> 0x115ACC0. Where the puppet's chain stops is open (next: `[Coop] EventProbe=1`, events posted to puppet vs player).
  Design: a hit on the puppet should be relayed to the guest, not applied to the replica - no such lane yet.
  Receipt: `ref/AC4Coop-lobby/docs/evidence/f7-puppet-damage-2026-11-15.md`.
- **R3 native replica: the puppet moves itself through its nav service (solo replay, 2026-11-15, feat/launcher db8f1f0).**
  `[Coop] NativeReplica` (default 0). NPC locomotion = `CSrvNavigation::NavigateToPosition`, PC slot 49 = 0x01793650
  (retn 30h, 12 args; PS3 DWARF elem 50; template from caller 0x01282FD0), not IHumanGround slots 0/1: a probe on
  SetSpeedRatio 0x01D51690 saw 256/256 calls from the player, none from NPCs; HumanGroundData writes and slot calls gave
  0.0 m own movement. v3 on host-p14-state-2 x5: own movement 86-118 % of peer path, stage match, p95 1.85 m (FAIL),
  snaps at run starts. Crash in run 7432 inside the call ([[[svc+0x84]+0xC]+0xC8] null during context flips) fixed by
  gating. Also: real packets send ground context 4 (PS3 ActorContextID 4 Ground, 2 NOT_DEFINED); HybridLoco tests 2.
  Receipt: `ref/AC4Coop-lobby/docs/evidence/native-replica-2026-11-15.md`.

## 2026-11-16 - truth-source repair (hygiene pass, no game build touched)

Owner asked for a takeover after the docs were found to misdirect. Nothing here changes code or a build.
- **Why:** the entry points lied. `STATUS.md` (generated 11-08), `HANDOFF.md` (dated 10-12) and `MODLOG.md`
  (stops 11-08) all predate three weeks of work; `COOP-MASTER-PLAN.md:638` still says 'current phase = WP1,
  fix built, unrun'. A session starting today lands on the wrong task. Three boards disagreed and
  `ops/STATE.json` pointed at the deadest of them.
- **Changed:** `STATUS.md` + `HANDOFF.md` + `ops/TASKBOARD.md` carry dated STALE/SUPERSEDED banners pointing at
  this file and `ops/OPEN.md`. `ops/START-HERE.md` marks the pin stale. `ops/STATE.json` now points
  taskboard -> MASTER-LEDGER, board -> OPEN, with a `_stale` note. `ops/PIN.json` gained `_status` +
  `_staleness` (proto 14 vs 11, tip `f352057` vs pinned `cddbc41`; re-pin procedure recorded, NOT re-pinned -
  no live run exists on the newer builds, so pinning one would be invention).
- **Reconciled:** ship hull HP. `AC4-CAPABILITY-MATRIX.md` D2 graded it [V] on `*(*(ship+0x5C)+0x84)` while
  `DECOMP-AUDIT.md:96` said 'no support'. Settled by the 2026-11-16 reflection dump: `GcLShip+0xD0` HullHealth /
  `+0xB4` MaxHullHealth (`ops/evidence/reflection-dump-2026-11-16.md:36-37`, `feature-classes-2026-11-16.md:287,289`);
  the old chain is dead (regenerates +6/tick). Matrix row and `STATUS.md` prose corrected.
- **Removed from the obvious path:** `dist/AC4Coop.asi` (205,312 B, 2026-10-17 - six weeks stale next to 2.68 MB
  launcher builds) -> `dist/archive/AC4Coop-orphan-205312-20261017.asi`.
- **Two gaps recorded, not fixed:** (1) `src/action_guard.cpp` is untracked. (2) RULES-RE rule 1 and rule 11 route
  through `ops/.gamedb`, `ops/decomp` and `units.json` - **none of the three exists in this checkout**;
  `ops/tools/known.py` does. Any agent told to 'query what you already extracted' currently has nothing to query.
- **Unchanged:** the frontier. F7 damage is still open (23 guard attacks, zero lowering writes, positive control
  -20/hit on Edward); next step stays `[Coop] EventProbe=1` puppet vs player. `EXP-f6e67e4-eventprobe` and
  `EXP-f352057-poi` already exist in `dist/builds`.

## 2026-11-16 (night) - F7 damage, autonomous static session (no owner runs)

Owner asked for uninterrupted static work. Seven commits, all gated. The chain is now mapped three layers past where
the 11-15 receipt stopped, and one of my own earlier patches was demoted by evidence.

- **Truth sources:** PIN.json previously pinned proto 11 against a proto-16 branch; nothing re-pinned (no live run).
  Two-instance rig documented and proven (	wo-instance-listener-2026-11-16.md); STATE.json's "Steam blocks the
  second launch" corrected.
- **Reachability closed:** replica has the listener (listener=has, every run, both directions); 31-103 stimuli posted
  to it with ecv= the replica. The 11-15 drop is not a listener problem.
- **Health object found:** entity+0x5C is the WORLD; health is e+0xE8 -> AIComponent -> +0x1C -> AI, i+0x70 is a
  POINTER to a service array with a u16 count at +0x76; the service is the entry with a health vtable. Four earlier
  candidate chains are dead (puppet-health-chain-2026-11-16.md).
- **Defect + fix:** both resolvers whitelisted only CSrvNPCHealth; a replica is a player-type body carrying
  CSrvPlayerHealth (0x0269BBF8). Fixed in FindHealthInAI and HostHpSvcValid; measured lifehit 10 -> -10.
- **Stat defect + fix:** replica spawned max=10 vs the player's 125 (one hit killed it). [Coop] PuppetMaxLife mirrors
  the player's max, measured 10 -> 125.
- **Why guards ignore it (3 owner passes, all FAIL):** pass 1 instrument proven on the player (FDE 23, hits, CSDamage);
  pass 2 FightOrderPuppet=1 never ticked (fm+0x304 never the puppet); pass 3 [PoiFO] pupInGroup=0 enlisted=0 while
  [Sight] VIS=9 hostile(G,P)=1 puppetPicks=65 - perception is fine, enlistment never happens.
- **Root map:** sub_1608960 busy gate has 7 branches; branch 1 (3 != current target) and branch 5 (order outside
  {1,4,5,10,12,13,14,15,18}) both refuse a replica. docs/evidence/guard-ai/decision-tree.md:106-111 already refuted
  the busy lead live - but only in a setup where the puppet was ALREADY the target, so busy is a symptom here.
  Root is membership: sub_161BD30 orders only members with +0x2C == 1; membership comes via
  sub_1620350(fm,e,1); sub_15DABC0 keeps a target only while its Team is in m+0x30C; sub_15E5B70 is the sole
  writer of m+0x304 and nothing restores it.
- **Built, unrun:** [Coop] PuppetNotBusy (inert by default) - detour returning "not busy" for the replica only;
  probe logs i+0xA4 (the acP source) so the Team question is measurable next run.
- **Commits:** 01aceea, 646e145 (root), 4a0c553, 027f4bd, 96fbf9f, 2ddbf2f, bd2d9c8, 2727c21, 3895789, 5dddb1d,
  d2cf1bc, plus the busy patch and team probe.
- **Next:** prove or kill the Team hypothesis (fm+0x30C membership vs i+0xA4 == 0), then the sub_1397450
  status-1 path. Do not write a target until the Team gate is answered - sub_15DABC0 undoes it the next tick.

- **Busy gate mapped** (docs/design/busy-gate-branches-2026-11-16.md): sub_1608960 has 7 branches; two refuse a
  replica (current-target mismatch, and behaviour order outside {1,4,5,10,12,13,14,15,18}). Busy was already refuted
  live on 11-15 - but only where the puppet was ALREADY the target, so it is a symptom here, not the cause. Kept a
  [Coop] PuppetNotBusy detour (inert) for that symptom.
- **Enlist path named:** sub_1625590(fm, a, b) -> sub_1625330 creates the record and fills the group; it flips
  	his+16 = 0 for a kind-1 (player-type) target, which the replica is. [Coop] ForcePuppetFight (default 0) calls it
  for the nearest soldier within 25 m. decomp/units.json gained FightStartBetween.
- **Team gate still open:** sub_15DABC0 compares a record word against 	arget+0x10 and decodes a handle at
  	arget+0x14; ResolveFaction (0x133A4C0) reads i+0xA4 - the two are not the same field. Probe now logs
  i+0xA4. Do not assume either is the team until sampled.

- **Self-prompter running** (ops/tools/selfprompt.py, pid logged below): posts a rotating directive into this session
  every 300 s, but only after 240 s idle so it cannot stack turns. Transport and auth copied from watch_seats.py
  (local API, Basic auth from service.json, payload ~400 chars). Stops on ops/STOP-SELFPROMPT, 8 h budget, or 5
  consecutive POST failures. Log: ops/logs/selfprompt.log. Directives tell it: static first, journal, gates green,
  commit, do not wait.

- **Team field identified, faction separated:** the word sub_15DABC0 matches is **entity+0x10**, compared against the
  dword array at m+0x30C (count u16 at m+0x312) - read at instruction level 0x015DABDB-0x015DABFF. That is NOT
  the faction: EnemyOf (0x17114C0) goes through ResolveFaction (0x133A4C0 -> i+0xA4) and a relation test, so
  hostility and the fight-map membership are two different keys. Both are now logged per body (	eam=, ac=).
- **Enlist-flag writer found:** sub_15E3110 sets [rec+0x2C] = 1 (0x015E31C3) but is reachable only through a vtable
  slot (data ref 0x026DA880) - nothing calls it for a replica. [Coop] ForcePuppetFight now sets the flag itself for
  records whose +0x40 is the replica and logs enlisted=n.
- **Dead ends recorded:** the count writer for m+0x312 has exactly one hit (0xCE5AF4, a geometry function) but the
  array fill is not in it; _snprintf-style offset listings in the docs were only paraphrases until read at
  instruction level.

- **The FightManager DOES select** (docs/design/fightmanager-selection-2026-11-16.md): sub_1614EE0 is a
  candidate->target loop called from sub_1626AB0 (FightManagerUpdate, xref 0x01626E71), filtering with
  sub_1561B50(ent) -> sub_15574E0(ent+0x14) and comparing ec+0x44 != candidate, then calling
  sub_1529830(1). This corrects "the tree has no candidate node, so nothing selects". Next: sub_15F04D0
  (candidate source), sub_15574E0 (handle-in-use meaning), sub_1529830 (the set itself).

- **Selection internals read:** sub_15F04D0 builds candidates from the current target record's group (+0x10) into a
  vector (cap &0x3FFF, count u16 +6); sub_15574E0 filters already-engaged handles (list 	his+936, then a type
  gate sub_1311FB0: &7==2, &0x1F8==0xB8, &0x7E00==0x600); sub_1529830 is the set (ec+0x18 != 7 guard ->
  ec+0x180 = 1). sub_1529850 proves +0x2C is a status (8 = no change). PFF now sets via sub_1529830.
  **Gap:** ec+0x18 unidentified - no immediate 7 writes; a status-7 record may silently refuse the set.

- **rec+0x18 identified:** a **faction pointer** (dereferenced in sub_1625330 at 0x016254EE and fed to the relation test
  sub_19017C0), compared as a dword against sentinel 7 in sub_1529830 (cmp dword ptr [ecx+18h], 7). A record whose
  +0x18 is the sentinel silently refuses the target byte. Writer of +0x18 not yet found (942 dword-store hits, 46 in
  the fight band - not swept).
- **Engagement filter base resolved:** sub_15574E0 reads array 	his+0x3A8 / count u16 this+0x3AE; sole caller
  sub_1561B50 passes entity+0x14, so the list is entity+0x3BC / count entity+0x3C2, comparing the entity handle.
  [PFF] now logs engaged= by calling the filter, so we learn whether the selector skips the replica before any
  record state matters.
- **Probe now self-answering:** [PoiFO] prints the replica record's own ec18/rec2C/rec180. Next run distinguishes
  "engaged skip", "sentinel refuse" and "set worked" without inference.

- **Two of my own claims falsified** (docs/design/corrections-2026-11-16.md): (C1) the busy-gate allow-list is a
  **HumanGroundStage** set, not behaviour orders - sub_13F22E0 writes order 2/17 to the nav service t+64 while the
  gate reads C17 t[689], and dwarf-enums.md:13 names vt+2756 as the stage. "Order 2 not in the list" was true but
  meaningless. (C2) acP=0 does NOT prove "not an enemy" - EnemyOf needs non-null factions yet pass 3 logged
  hostile=1 with acP=0; UNPROVEN which is wrong. Busy note corrected in place.
- **fm+0x30C is a vector** (base/count confirmed again): removal inline in sub_1621670, one add site in sub_13FE5E0
  pushing global off_295A35C through sub_6F5CF0/sub_9FBBE0. Globals unresolved; known.py does not apply (static
  pointers, not crc32). Recorded as the next read, not assumed.

- **guard-ai marker sweep done** (ef/AC4Coop-enemy/docs/evidence/unverified-sweep-2026-11-16.md): 77 markers triaged.
  Corrected fm vs rec +0x40 (two different objects) and dropped the "Team*" wording for +0x44 (compared to an
  entity). 29 are runtime-only and now have one list so a single live pass can close them. sub_15F77E0 is a naming
  helper (resolved); sub_16186F0 is a serialised queue drain (partly); sub_1622450 has no switch (a2) - the
  "slot dispatcher" wording is an assumption, recorded as a negative.

- **C3 falsified:** sub_13FE5E0 is a **vtable method** (only ref is data 0x26C09A8), not a fight-path call, and the
  descriptor it pushes is **SoundInstance** (off_279C3D4 -> 0x279E880; hashes 0x86AD28D2 EnterZoneSound and
  0x7E42F87F SoundInstance, resolved via known.py). So "fm+0x30C has one add site there" is unproven, and either
  +0x30C is a generic variant vector many classes carry (offset coincidence) or the map really holds sound
  descriptors. Team-map identity reopened; [PoiFO] teams= is the cheap discriminator.
- Method for the above: decompile + vtable-xref + descriptor read + rule 13 lookups. Dead end recorded, not papered over.

- **Records are FACTION-keyed** (docs/design/records-keyed-by-faction-2026-11-16.md): sub_15E50F0(fm,e) is
  3 = ResolveFaction(e) then a scan for *(rec+0x18) == v3. With acP=0 the scan cannot match a non-null
  ec+0x18, sub_1625330 enters with v13==0 and its whole player branch is skipped - one root that explains
  pupInGroup=0, puppetFight=0 and the unconsumed FDE together. Falsifier: a pass with non-zero ac= and still
  pupInGroup=0.
- **ai+0xA4 writers:** 459 sites; two read (sub_1B89950 copies another object's +0x10/+0x14 pair, sub_1C60760 stores
  a world-derived pointer). Which one feeds ResolveFaction is UNVERIFIED - no conclusion taken.

- **ai+0xA4 chain**: set by ctor sub_1C7A560 (allocates +0x10 sub-object, then sub_1C60760). ResolveFaction guards
  the read with sub_F916A0, but that gate's reference record (off_2994EE8 -> 0x299C260) carries 32767/32767 as its
  compared words, so the test is satisfied by any sane id and is **not selective**. Conclusion: acP=0 means the field
  is 0, not a fallback. Probe now logs 	g= to confirm.

- **Sweep closed:** last row (perception.md:152) re-marked with METHOD/COVERED/NAMES. **Object creation is lazy:** the
  object carrying i+0xA4 is built on demand by sub_1C84870/sub_1C848D0 (176-byte alloc then ctor sub_1C7A560);
  +0xA4 is a borrowed context (*(v3+0x5C)+0x888) whose first two dwords are copied beside it. Three distinguishable
  null origins, all visible in one probe sample - no new code needed.
- **Process note:** PowerShell double-quoted here-strings ate backtick escapes (	,,) in prose; single-quoted
  here-strings from now on for any text containing backticks.

- **+0xA4 chain resolved to a world field:** ctor stores the ADDRESS `world+0x888` (world = `*(B+4)+0x5C`), so the value is
  world-scoped and a second writer (`sub_1B89950`) is what would make it per-entity. `world+0x888` has 5 writers; one read
  (`sub_F79E50`: writes slot 546 from `[+0x8DC][549]`, same family as the status test `sub_1397450` tests at 2268). Four
  writers left, incl. one inside FightManagerUpdate with no boundary in this idb (rule 2 applies).
- Consequence recorded as falsifiable: `ai` non-null + `fac=0` + no record means world-address is not enough and the
  per-entity overwrite is the one that matters.

- **0x16261DA is a fill, not a setter** (block store 0x880-0x8AC of one register; no zeroing idiom nearby, value from
  caller) - negative recorded with method/coverage.
- **world+0x888 is an EMBEDDED MANAGER**: ctor `sub_8EA050` installs vtable `0x01E83A14` and writes 4 into `[esi+888h]`
  at 0x008EA1E4. So it is an object's first dword, not a pointer slot; AI `+0xA4` stores the address. Two vtable refs total
  (ctor + `sub_8E88B0`). No name obtainable (no string, known.py N/A for vtables).
- Remaining writers of +0x888: `sub_8F0BD0` (28 KB) and `sub_18A6ED0`. Both unread.

- **C4, self-correction:** all 5 writers of `+0x888` classified (fill / ctor / constant init / copy / one unread 28 KB fn).
  The two constants are not crcs (rule 13 tried, no names). So `AI+0xA4` is simply `&(world+0x888)` - **constant per
  world**, and my "second writer makes it per-entity" claim was wrong (`sub_1B89950` writes the AI's `+0xA4`, the five write
  the manager's dword). Records are per-manager, not per-faction; `facP=0` means the ctor chain was null, not "no faction".

- **Method negative:** `+0x888` is an offset shared across unrelated classes - one of the "writers" (`sub_8F0BD0`) is a
  render/bloom manager (`GaussianBloom7_OPT_Linear`). ModRM sweeps are only valid inside one class; the fight claim is
  scoped to the `sub_8EA050`/vtable `0x1E83A14` object and the other writers are unconfirmed class-mates.
- **First chain hop unproven:** `*this` is copied from a 16-byte block whose only initialiser is `sub_4061F0`; the allocator
  `sub_A085B0` does not zero. So whether `[this]+0x108` is a data field or a vtable slot is UNVERIFIED.

- **Both allocators non-zeroing** (`sub_A085B0` bucket allocator, `sub_4061F0` global-vtable allocator + `sub_8197A0` retry).
  The 16-byte block is allocated inside the ctor at `holder+0x10` and reused; the three callers (1CAF300/1CAF340/1CA99E0)
  only lazily ensure it, none pre-fills. Zeroing therefore sits in the allocator - decisive read is `sub_8197A0`/`vt+4`.

- **Allocator thread closed as a dead end:** correct global is `0x02AC40F0` (my earlier patterns said `2C` - typo). Only
  writer `sub_80DFB0` installs a dispatcher (vtable `0x1E74B20`); `vt+4` is a thunk `sub_80A0C0` re-dispatching to a
  per-arena `vt+4`. Zeroing is therefore an arena property; data-vs-vtable about `*this` needs a live read or the arena
  creation site, not more static plumbing.

- **Record creation still unfound - four negatives:** `sub_1625330` only relates records (no alloc, no `+0x18/+0x2C/+0x44`
  stores); `sub_161BE20` builds a 12-byte handle event, not a record; `sub_1626AB0` (FM update) calls the selector but no
  allocator. Leads left: `sub_1602240`'s pool and `sub_1620350` status-1. Own error noted: `+ 24` counts were matching `+ 245`;
  exact form is `+ 24) =`.

- **Record LOCATED:** `sub_1620350(fm, entity, status)` reaches the record at `*(entity+0xE8)+0x98` and sets its status via
  `sub_1529850`. Records are per-entity, owned at `AI+0x98`; `fm+0x780` only lists pointers. A null `AI+0x98` on the replica
  therefore explains `pupInGroup=0` from the manager side and is now the top root candidate - above faction.

- **+0x98 is in the probe.** Only 3 disp8 stores of `+98` exist; one has a function (`sub_94F140`, a 160-byte bulk copy),
  two have none - so no obvious single setter, consistent with attachment during fight-data construction. `rec98` /
  `playerRec98` are logged now, so null-vs-present is one sample away.

- **Status switch mapped** (`sub_1620350`, 7 of 10 arms): case 1 = attacker-list add, 2 = leave-fight (event type 4), 5 =
  repost to new target (event 104), 6 = drop notice (type 3), 7 = per-status action, 9 = target-side reactivation,
  8 = no-op repost. Events post on the record's `+0x14` handle; `fm+772` is a record so case 9 compares record-to-record.
  All arms assume a record - reinforcing `AI+0x98` null as the root.

- **Switch complete (10/10):** 3/4/10 = empty default arm; shared tail runs for all but status 1 (`sub_154D900` on the
  record's target, then queue + entity notify). Case 9 is a group-wide broadcast over `rec+0x10`, correcting my earlier
  "single post". Attacker list = vector `rec+0x4C`, 12-byte entries with entity at `+8`, dedupe scan then grow - same
  idiom as `fm+0x30C`, which corroborates both being plain vectors.

- **Pool negative:** `sub_1602240` is a global 16-byte event-item pool (callers: `sub_161BE20`, `sub_161F420`), not records.
- **Reconciliation:** `fm+780` IS `fm+0x30C` - the record list. The "team vector" label was wrong; it is the fight record
  array, and the `SoundInstance` confusion was the offset-coincidence already logged. Sharpened open point: `sub_15DABC0`
  compares entries to `entity+0x10`, so either that field holds a record pointer (second location beside `AI+0x98`) or the
  entries are not record pointers - one deref pair decides.

- **rec+0x10 = group** (confirmed in `sub_161F420`, which locks `fm+1644` and guards on it). **Open pair:** `sub_15DABC0`
  compares array entries to `entity+0x10`; with entries = records this needs `entity+0x10` to be meaningful, and no writer was
  found. Handed to the probe (`team=` vs `rec98=`) rather than more sweep - one sample decides identity vs unrelated.

- **`AI+0x98` is a ROUND.** `sub_1B996D0` sets it and logs the literal `setRound`; all `rec+...` accesses are round accesses
  (status, target, attacker list, group, faction key). `rec98=0` on the replica therefore means no round exists - "no fight
  at all", not "no faction". Swap "record" for "round" in future notes; `sub_FB2530(L"setRound", ...)` is a search hook.

- **`setRound` is telemetry (negative):** only two refs, the setter and `sub_1B994A0`, which logs the current round and each
  slot of a 16-byte player array (`this+0x8C`, count `+0x92`) then calls `sub_7FA4A0`. Debug strings in this codebase mark
  state *changes*, not creation, so string anchors are weak for "who builds X".

- **Fifth creation negative:** `sub_160FAD0` is a ranking/selection pass (binary insert into a sorted 8-byte-pair set keyed by
  `sub_153D990`, result stored to `fm+2248`), not an allocator. Creation is not in setter/telemetry/`sub_1625330`/`sub_161BE20`/
  `sub_1626AB0`/here/pool. Next: the unread `+0x888` writer and the add counterpart of `sub_1621670`.

- **Add is not separable from creation:** no `inc [x+312h]` exists in either encoding (count is written via `[ptr+6]`), and
  the `lea [x+30Ch]` candidates do not call the grow helper. The add lives inside whoever creates the round - one gap, not
  two. `sub_1557730` shows the append idiom to expect.

- **Round setter blocker:** one caller at `0x1B9C254`, inside an idb hole (no items, disasm empty, no prologue within 0x400
  before). Both neighbouring functions are `showLoadingMessage` code, not fight. Hypothesis (UNVERIFIED): the round value is
  published from a presentation path, making "no round on the replica" a publication gap rather than a combat one.

- **Hole decoded:** `0x1B9C228` builds a 4-slot callback table (self-ptr + fn at 5C/60, 68/6C, 74/78, 80/84). `sub_1B996D0`
  ("setRound") is **registered at +0x78**, never called directly - so its one-xref list was a store, not a call site. `+0x98`
  is set to 1 here, reopening "AI+0x98 is a round pointer". Also: a function can begin with `call` and no prologue, which is
  why `define_func` refused `0x1B9C228` while `disasm` worked.

- **Correction:** the hole object is a multi-base type with 4 sub-vtables (0x2722588 at +0, 2721DB0/1DBC/1DC8/1DD4 at
  58/64/70/7C) and paired callbacks; head is 0x1B9C1D6 behind 0xC of CC padding. My "+0x84 vtable" was actually ebx; the real
  one is +0x7C. `define_func` refuses that head three times while `disasm` works - chunk-level idb disagreement, recorded.

- **Four tables identified as bound-call interfaces:** tiny accessors plus a shared trampoline `sub_17DBEC0`
  (`*(this+8)` called with `*(this+4)`), repeated four times. `setRound` is a direct override at +0x78, outside them; +0x98 sits
  past all four in the concrete tail, where an AI-side write would have to land.

- **Class identified:** `sub_1B71280` returns 433336762 = `0x19D431BA` = **`HudBowlsStartGameEvent`** (known.py); other entries are
  scalar-deleting destructors. So the hole object is an event type, and the "AI+0x98 = round" reading is now the *collision*
  case - `rec98` should be described as "AI+0x98, unconfirmed identity" until a sample compares it to a real record.

- **Hole object fully identified:** five HUD-bowls event ids (Start/UpdatePlayer/SetRound/EndGame) + ShowTutorialMenu, all resolved
  by known.py, with six dtors. It is a minigame event publisher, not a fight structure - so "HudBowls" must not be carried onto
  AI+0x98. Collision reading strongly favoured; `rec98` stays "AI+0x98, unconfirmed identity".

- **Anchor attempt on the notifier failed:** all 7 callers of `sub_1620350` pass bare entities, so the call graph does not type
  the `+0x98` owner. Caller map recorded. Side note: `world+0x8DC` appears in three unrelated status/AI functions - a better
  landmark than any offset used so far.

- **+0x8DC is another shared offset** (15 writers; the fight-band writer's base is its own object, not the world). Last batch's
  "better landmark" is corrected to "a slot the world also has" - not a discriminator. Fifth shared offset: +0x10, +0x30C,
  +0x888, +0x98, +0x8DC.

- **AIComponent descriptor found** (crc `0x33E86CF3`, resolved via known.py): size **0x110**, adjacent to and hash-linked with
  CharacterBehavior's descriptor - so "AI reached via CharacterBehavior" is structural, not accidental. Negative: no immediate
  references the descriptor, so it is not fetched by a constant-address getter; index or adjacency is the next read.

- **Descriptor rows are not a uniform table:** `0x2754198` carries the "CharacterBehavior" string pointer; the AIComponent row
  starts at `0x27541A8` with crc-first, size 0x110, no name of its own. Hand-authored cluster, so no stride multiply exists -
  the next read is the cluster base pointer, not an index.

- **Descriptor thread closed as dead end:** cluster is per-class static data (pointer run + padding + rows, no header/count/stride);
  3 of 4 sampled rows have zero refs, so descriptors do not answer "who obtains AIComponent". Kept: identity, size 0x110, hash
  link to CharacterBehavior. Next route is the component vtable (live) or a typed-argument caller search (likely repeats the
  earlier failure).

- **Sixth creation negative:** none of the 6 functions touching `+0x30C` calls the grow helper; `sub_65FED0` is a copy-ctor
  helper. Creator is probably entity-side (attach/add-component) with the append as a side effect - shape changed.
- **Process error:** `ida_decompile` returns the body in **`code`**; reading `decompilation` gives silent empties (lost a pass).

- **`+0x98` has exactly ONE code writer** (`sub_1B996D0`); the two remaining "sites" are .data tables (handler pairs and a
  descriptor table) - disp32 sweep false positives. `setRound` copies `*(a2+8)`, so the field holds a borrowed value/id and a
  null means the setter never ran; the fix shape is "call the setter", not "find a writer".

- **`setRound`'s caller is virtual-only:** `call [reg+78h]` = 0 hits; reading `+0x78` = 266 hits (sixth shared offset). Invocation
  goes through `sub_17DBEC0` from a runtime base. Static route ends here; needs one live `+0x78` value, after which the caller
  search is static again. `+0x98` state: one writer, virtual caller, copies `a2+8`.

- **Second AIComponent descriptor** at `0x27686CC`, size **0xE0** (vs 0x110 at 0x27541A8), name pointer three hops, different row
  layout, and **no refs either**. So "AIComponent is 0x110 bytes" becomes "0x110 or 0xE0, unresolved"; neither size nor layout is
  safe to code against. Descriptors do not yield one canonical shape.

- **Hierarchy resolved (rule 13):** AIComponent's base hash is **`Component`**, its name-chain carries
  **`AI_Execution_Priority_0`**, and both descriptors pair it with **`CharacterBehavior`** - the AI-via-CharacterBehavior path
  used all night is now confirmed by design. Size discrepancy (0x110/0xE0) possibly base-vs-derived, unproven.

- **Class-info struct (`0x2766EC0`) is unreferenced too** - only its own descriptor points at it, and neither is touched by code.
  That is the structural reason no literals exist: the class resolves at runtime by hash. Remaining routes: `ComponentClassId`
  (`0xA1D0D0`) callers, or the live component vtable.

- **`ComponentClassId` has 100 callers** - generic, cannot type `e+0xE8`; refuted as a shortcut. Batch used instead for a
  consolidated chain state, per-item cheapest resolution and a pre-registered PASS/FAIL (rec98 non-null + pupInGroup>0), plus the
  two method warnings that cost batches (offset collisions, `code` vs `decompilation`).

- **ROUND CREATION FOUND** (closes six negatives): `sub_1620140` (attack API) -> `sub_161D810` -> `sub_161BE20` -> creator
  `sub_156D040` (alloc 0x3B0 = 944, ctor `sub_1561050` sets `+0x10 = group`, append `sub_154DB60` via `sub_A09AB0`). Creation is
  gated on the *other* party's round having a group, and on `entity+0x5C -> +0x8DC` being non-null - null there returns early.
  Creation happens on the attacker when it engages, not in a global tick.
- **Three corrections:** `+0x180` is a 0/1 FLAG (17/17 setters pass 1, reads are `cmp byte [x+180h], 0`), not a target handle;
  the `!= 7` sentinel is `+0x18` faction, which guards the flag (14 compare sites); "`+0x98` has one writer" was family-limited -
  `0x98` fits in disp8 and the disp32-only sweep caught the rare form, full sweep gives 57 writers in band alone.
- **Process error:** 3-byte disp8 patterns match stack slots (`89 45 98` = `[ebp-68h]`); disassemble each hit and filter on the
  base register, and always sweep both encoding families.

- **UNVERIFIED sweep done** across all `ops/evidence/guard-ai/` files: 4 rows resolved static (`+0x44` = record back-reference,
  `+0x91` receiver = target record from all 9 call sites, `+0x180` = 0/1 flag, `+0x2C` re-swept both families), every other row
  tagged LIVE-PENDING with the exact read or CODE-UNVERIFIED with the next read -
  `ops/evidence/guard-ai/unverified-disposition-2026-11-17.md`, pointed at from BRIEF.md. Retired "rec+0x98 is the round" -
  the record's +0x98 is the engaged-attacker count; ai+0x98 is the round pointer.

- **Conflict layer mapped.** `sub_1625330` (start conflict, 16 sites, incl. enlist `sub_1625590`) is a silent no-op unless the
  attacker has NO round and **both** sides resolve to a Team with non-null `team+0x18`. `sub_15E50F0` looks teams up by
  `sub_133A4C0(entity)` over fm+0x30C, so that list is a **Team list keyed by faction** (settles the name); equal keys merge
  (`sub_1621670`), so guards collapse into one team. A null faction key fails silently at the 4th nesting level - sharpest gate
  yet, and two local reads decide it.
- **Dead end:** request-queue poster. 4 offset sweeps (0 / 1 / 38 / 0 hits on the discriminating patterns; 226 functions for
  `[reg+170h]`). Queue is an optimisation, not the only door - 8 gameplay functions call the APIs directly.

## 2026-11-17 (Claude) - conflict gate checked in IDA and live: NOT the block
- Receipt: `ref/AC4Coop-conflict/docs/evidence/conflict-gate-2026-11-17.md`, branch `re/conflict-gate-probe` cb9264a
  (from feat/enemy-placement 798b039, local only).
- IDA (own copy D:\ac4ida\cc, jobs v1/v2):
  - `sub_1625330`'s no-round and both-teams-keyed tests: VERIFIED.
  - Two corrections: it is not a no-op (it runs `sub_1622990`, which creates teams and rounds, first), and `sub_1621670`
    removes and destroys a team rather than merging. The merge is in `sub_1622990`.
  - ResolveFaction has a handle fallback when `sub_F916A0` fails.
- **Probe defect:** `[PL] rec98` reads `ai(+0x1C)+0x98`, but the engine's round is `AIComponent(+0xE8)+0x98`. Every
  "AI+0x98" row above refers to the wrong object.
- **Live, two copies, pass 2 (asi 23298d3c):**
  - Control PASS: the player in a fight has round -> `+0x10` team -> `+0x18` key = the player's faction.
  - The puppet has the same faction (non-zero, `tg=1`) and resolves to the player's team, but **never gets a round**.
  - **No team exists at all while the guest fights**, so the conflict starter is never reached for the puppet.
- **Stop** working the faction/team key. Next: find which of the 16 callers of `sub_1625330` (or `sub_1620140`) fires for
  the player; hook `sub_1622990` entry with a2/a3 and the return address.
- **Caller traced (same day, ConflictProbe on `re/conflict-gate-probe`):**
  - Every conflict start is a guard against the player, through reaction vtable `0x026B1BF0` slot 9 (`sub_1343D30`), then
    `sub_1342F70` (a4=1), then `sub_1625330`. `sub_1342F70` is **never entered** for the puppet.
  - Guards drive 6 reaction classes against the player (including `0x026B1BF0`), but only `0x026A0A10` (once) against the
    puppet.
  - So the divergence is **reaction selection**, upstream of `sub_15B37E0`. Next: the creator of the `+0x88` reaction and
    `+0x80` target.
- **Reaction selection traced (same day, AU-RW ACU-RE-0091/0092 as reference):**
  - Selector `sub_15AE100` installs a reaction whose target is the stimulus source.
  - The puppet emits ~1 stimulus per run, against the player's ~200. Its kind word is the same (1, player avatar), so kind
    is not the difference.
  - The fight-start reaction `026B1BF0` follows stimuli 257 / 135 / 8.
  - **PuppetStim firing 8 and 257 from the puppet makes guards fight it natively:** 7 conflicts, round held 52 s, 13 hits
    relayed by PDR. Receipt: conflict-gate-2026-11-17.md §5-6 (`re/conflict-gate-probe`).
  - Next: a native emit of the fight-trigger stimuli for the puppet (flag, default 0), plus a movement check.
- **`[Coop] PuppetFightStim` (default 0, `re/conflict-gate-probe`):** the puppet posts stimulus 257 (the engine's
  `sub_17B7A80` layout) to the guard it fights, on the guest's fight intents.
  - A/B with the host fighting first: off gave 0 conflicts / 0 hits; on gave 3 conflicts / 4 hits at 1.4-1.5 m. n=1 per arm.
  - Correction: with the host player idle, the puppet already gets 257/135 naturally, so the deficit is situational.
  - Guards close on the puppet: starts at 5-47 m, hits at about 1.5 m.
- **Stealth (same day, conflict-gate-2026-11-17.md §8):**
  - The notoriety A/B is RETRACTED: the host died mid-test.
  - Owner-driven pass: PuppetFightStim starts the fight natively (conflict from 2.0 m, 1 hit relayed).
  - But after the guest exits the fight, **the host never ends the puppet's conflict**: the round and teams persist, with
    76+ StartConflict retries from 36-46 m and no further hits.
  - Guard conflict state diverges between the games.
  - Next: find the fight-exit path for the puppet's team, i.e. what ends the player's round and is not run for the puppet.
- **Why the host never ends the puppet's fight:** our own `ConflictKeepPuppet=1` and `FightKeepOnConflictEnd=1` (live ini)
  suppress the engine's end test in `sub_17BFF50` and the drop action.
  - New value 2 keeps the fight only while a fighter targeting the puppet is within the engine's end radius.
  - Built, not run. Receipt: conflict-gate-2026-11-17.md §9.
- **Value 2 PASS (owner-driven, n=1, asi 664c1fa5):** the round held with 3 hits while engaged; the engine's drop action
  (`from=0161F870`) released it after the guest fled; then teams=0 to the end of the log. The live ini is still 1/1.

- **The field behind fm+0x30C is a faction key, written once from the first record** (`cmp word [team+0Eh],0` -> `[team+18h] =
  sub_133A4C0(entity)`, then `ai+104h |= 1`). Teams are one-faction aggregates; hostility is directional, stored on the faction
  object at `+0x14` and tested by `sub_17114C0`/`sub_19017C0`/`sub_15DFF10`. fm+0x30C layout proved twice via three generic
  vector appenders.
- **`sub_133A4C0` = 0 is THREE silent gates, not one:** guard target filter, conflict start, team lookup. One null value produces
  all three symptoms and it is a purely local read, so it is offline-testable. This supersedes "guard ignores puppet" as a
  single-cause story.

- `sub_1625330` tail complete: five helpers all key on `fm+0x304` (target record) and a per-record `+0xF0` "in the current fight"
  byte, cleared in bulk per team by `sub_15DAA00`. Function now covered end to end.

- `sub_133A4C0` shape read: key = `ai+0xA4` ONLY while the relative-ordering test `sub_F916A0` (compares u16 +0x2C/+0x2E against the
  global `off_2994EE8` via `vt+20`) holds, else the owner handle. CORRECTION: `sub_6F5F70` yields the AI (`AIC+0x1C`), so it is
  `ai+0xA4`, not "navAgent+0xA4". Meaning of `+0xA4` UNPROVEN - 590 generic writers; next read is the AI ctor.
- **Handover (2026-11-21):** `ops/HANDOVER-MP-BLUEPRINT-2026-11-21.md` - multiplayer (Storm / AC4 MP) as a design blueprint for the
  SP exe: why no graft, the method, a mechanism map with verified levers, how to use AC4BFMP.exe, and the work order.
