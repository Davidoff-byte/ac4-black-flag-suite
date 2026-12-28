# PLAN: build the co-op netcode on the GDC 2015 AC Unity talk, 2026-11-13

Status: **plan only.** No `src/` change has been made. File ownership is waiting on the Track A session (question
sent 2026-11-13; see §6). This adds to `ref/AC4Coop-lobby/docs/ops/PLAN-COOP-V2.md` (plan of record); it does not
replace it.

Sources:
- Talk: `C:\Users\Administrator\Videos\GDC2015 - Networking Gameplay and AI in Assassin's Creed Unity - transcript.txt`.
  Speech-to-text with errors; line numbers and the errors table are in
  `ops/evidence/guard-perception-of-puppet-2026-11-13.md` §9. **It is a design source, not evidence about AC4.**
- AC4 facts: `ops/evidence/guard-perception-of-puppet-2026-11-13.md` §1–§8 (AC4BFSP static RE),
  `ref/AC4Coop-alertapply/docs/evidence/guard-alert-apply-2026-11-13.md` (S4), mod code at `ref/AC4Coop-lobby`
  `feat/launcher` `10ab22f`.

## 1. What the talk gives us, and what the mod already has

| talk (transcript lines) | mod today | gap |
|---|---|---|
| Send "final decisions", not inputs or animation (249–265) | PLAN-COOP-V2 §2 "replicate outcomes, not worlds" | none in design |
| One master per object; replicas receive only (55–62) | §3.1 one authority per subsystem | none in design |
| Placed guards: both machines spawn the same NPC, and the key derives from the spawner (168–186) | P4 `id = hash(archetype, spawnCell, spawnIndex)`; under study in `re/guard-spawn-probe` | the build |
| RPC: reliable, ordered or not, **persisted for join-in-progress** (83–114) | kills are one-shot `EK_KILL` plus `RESEND_AFTER_CHANGE=3` (`src/net.cpp:173`); the numbered, acked layer exists only as `tools/event_peer.py` | **N1** |
| Coordinator sensors run **on each machine, against its local player**; the result goes to the master, which merges it (371–400) | nothing; stealth is "P6, measure then decide" | **N3/N4** |
| Net token: arbitration, first asker wins; "wait all" (64–82) | nothing; the host can arbitrate (2 players) | **N5** (low) |
| NPC replica = puppet replaying 4 intention channels (310–353) | PLAN-COOP-V2 "architecture A", rejected | not taken |
| Crowd-life stations, massive crowd, proxy manager (417–518) | civilians are local by decision (P5) | not taken |

## 2. Why "detect locally, report" fits AC4 (the key idea)

Verified (AC4BFSP, evidence doc §1.3, §7.4, §8): a guard's detect reaction `CRLDetect` (vtable `0x26B1D60`)
starts in slot 8 `0x131EF30`. It sets its target from `World::GetPlayer` (`0x70E810`, call `0x131EFD5`), and the
guard handle is at `CRLDetect+0x64`. Detection is wired to the local player.

So on each machine, the guards already detect **that machine's real player** with no patch. The host's
problem (its guards cannot perceive the guest's puppet, §8) is the problem the talk avoids by not using the
remote player's replica for detection (line 384). The plan is: each machine reports "guard *G* detected me";
the host, as authority, applies the outcome.

UNVERIFIED and the main risk: this needs the same guard to exist on both machines and be identified the same way
(N3 depends on P4). It also needs both machines' guards to be close enough that a detection on the guest is
believable on the host. The talk accepts this ("not perfect", 286–293; reaction delay, 414–416).

## 3. Pieces, each with its oracle

### N1: reliable event layer in C++ (PLAN-COOP-V2 P2), with persisted channels

- Port `tools/event_peer.py`: magic `'AC4V'` (free: in use are `AC4C` `0x43344341`, `AC4L`, `AC4E`). Header is
  the Python struct `<4sBBIQIIIH>` (32 B): magic, ver, flags, seq, ev_id, kind, ack, ackbits, payload len.
  Sender retransmits every 50 ms up to 200 times; receiver acks every packet including duplicates and
  dedupes by `ev_id`.
- Add from the talk: **persisted channel**. A kind may be flagged "persisted"; the sender keeps the last event
  per (kind, channel key) and re-sends it to a peer that (re)joins. This is the talk's persisted RPC (97–105),
  and it gives P8 reconnect for free.
- Files: new `src/evt.cpp` / `src/evt.h` (no owner yet). It touches Track A's files in two places:
  (1) dispatch `magic == 'AC4V'` in the receive loop (`src/net.cpp` ~1413–1442);
  (2) an `Evt::Pump()` call per frame.
- **Oracle:**
  (a) C++ selftest at startup, same numbers as P2: 200 events, 30 % loss → 200 delivered exactly once, 0
  duplicates, median latency < 300 ms. It logs `[Evt] selftest pass|fail` with the numbers.
  (b) Wire compatibility: the C++ build talks to `event_peer.py` on loopback, both directions, same counts.
  The checker is the Python file at its current hash; record the hash in the run log.

### N2: kills move onto N1 (PLAN-COOP-V2 P3)

- `death{entityId}` as an N1 event, keeping `EK_KILL` until N2 passes.
- **Oracle:** the P3 oracle unchanged (20 kills, alternating killer: 20/20 on both, 0 duplicates, no revival).
  It also needs P4 identity; until then it uses the existing victim resolution, counted.

### N3: detection sensor (each machine, its own player)

- Hook `CRLDetect` start `0x131EF30` (after it runs, read `+0x64` guard handle, `+0x74` target). Emit
  `detect{guardId, t}` when `+0x74` == the local `GetPlayer()`.
- **RE before code** (rule: no unverified seam): entry bytes and prologue of `0x131EF30` for the hook, which were
  not byte-checked (only the call at `0x131EFD5` was: `e8 36 f8 3e ff`). Also the `CRLDetect` end/exit slot for a
  `lost{guardId}` event, which is not mapped.
- `guardId` = P4 id when available. Until then: archetype plus spawn position, labelled `provisional`.
- **Oracle (solo, one machine, no human):** for every change of the world detection state
  `World+0x8E0` (`AI_AlertState_IsInvestigating`, S4 §1) from Unaware to Investigating, a `[Detect]` start from
  the same frame window must exist. Pass = 100 % of transitions matched over a 10-minute run with at least 10
  transitions, and 0 `[Detect]` lines whose target is not the local player.

### N4: host applies the guest's detection

Three levels; each is a separate gate:
- **N4a report:** host logs `[Detect] peer guard=<id>` and binds it to its own guard (count bound/dropped).
  No engine write. Oracle: ≥ 95 % of guest detects bound to a host guard, every drop with a reason.
- **N4b per-guard icon:** drive the host's ConflictIcon for that guard through the S4 API (`sub_FABC00` mode,
  `sub_FA4820` fill, `sub_FA4860` hide; S4 TL;DR 1). Static only, `[LIVE-TODO]` in S4. Oracle: the icon element's
  mode field read back equals the value written, for each bound detect.
- **N4c host guard engages the puppet:** **blocked on RE.** It needs the reaction-kit dispatcher that calls
  `CRLDetectParams` slots `+0x20`/`+0x24` (evidence §8, R0/C1, UNPROVEN). Do not build until that is found.
- Mission consequences (detection fails a mission) belong to P8 and are not mapped.

### N5: arbitration (talk's net token), low priority

With two players and a host, "ask the host, host grants first come" over N1 replaces the token. Use it only when a
contested action is found (two players on one assassination or loot). Oracle: scripted simultaneous requests,
exactly one grant, both sides agree.

## 4. Build order

N1 → N2 → N3 (after its RE) → N4a → N4b. N4c waits on the dispatcher RE. N5 only on demand.
P0/P1 of PLAN-COOP-V2 still come first if they are not green: none of this is diagnosable without the `[Scene]`
same-world line.

## 5. What this changes about existing work

- `src/guard_sight.cpp` (host sight redirect, `d0e498c`): under this plan the host does not need its guards to
  perceive the puppet. Keep it default-off as an experiment. Its live result (18 guards held the puppet; detect
  never started) stays evidence for §8. Whether to drop it is Track A's decision (question sent).
- PLAN-COOP-V2 P6 gains a fourth option beside (a) proxy body, (b) register the ghost, (c) host simulates
  guards: **(d) detect locally, report**. It is the only option that needs no change to guard perception.

## 6. Open: file ownership

Asked Track A (the parent session that is editing `src/net.cpp`, `src/netstate.h`, `src/phase1.cpp`):
(a) who writes the N1 dispatch and the proto change, and when; (b) is `guard_sight.cpp` staying; (c) which
piece this session should take. Until it answers: no `src/` edits from this session.
