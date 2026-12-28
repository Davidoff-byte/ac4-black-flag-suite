# IMPLEMENTATION BACKLOG — 2026-11-23

**What this is.** Everything that needs building or fixing, harvested from the mod source, the evidence, the
2026-11-23 audit, and `ops/OPEN.md`. Pairs with `BACKLOG-RE-2026-11-23.md` — an item here that names an RE id
(`R-###`) is blocked until that item closes.

**Tags.** **cost**: `static` (code only) · `run` (needs a session) · `both`. **severity**: `crashes` ·
`wrong-behaviour` · `silent` · `cosmetic`. Each item carries a flag name and its default, and an **oracle** —
the thing that decides PASS/FAIL without an opinion, written before the work.

**Build of record:** `feat/integration-1121` @ `447adaa`+ (`a8a1165` deployed; HEAD `c2e2167`). Everything below
assumes a **clean rebuild at HEAD** first, because the deployed artifact, the `bin/` artifact and HEAD are three
different states today.

---

## 1. Fix now — defects acknowledged and present in the tree

> **Read §13 first.** A code review of `phase1.cpp`/`net.cpp`/`deref_guard.cpp` (unmerged, 2026-11-14) triaged at
> HEAD found **54 findings still present, 5 of them crash-class** (CR-1…CR-7 in §13.1). Those outrank every row
> below. This section is the short list of *project-level* defects; §13 is the code-level one.

| id | what | flag | severity | oracle | cost |
|---|---|---|---|---|---|
| I-101 | `ShipMirrorInstantiate=1` is justified only by **`tree=dirty` soaks** (`a3a0a12d commit=a8a1165 tree=dirty`), while the deployed artifact is `d2a3b0cd` and has no soak of its own. Either re-soak the committed artifact or set it back to **0**. | `ShipMirrorInstantiate` (1→0 or verified) | wrong-behaviour | one 11-min soak whose in-game `[Build]` line names the deployed hash, 0 dumps, `live>0`, `meanErr<0.5` | run |
| I-102 | The brain carries a sequence and **ignores it** (`guard_brain.cpp:392` `(void)seq;`) — the exact defect Skyrim Together fixed in #887 (ownership fighting → NPC duplication → crash). Add an epoch check per (NetID, command). | `Brain` | crashes | duplicate injected twice in 1 s → executed once; counter `dupDropped>0`, `bad=0` | static |
| I-103 | The brain installs stubs into a **process-global** vtable (`0x026E7DC0`) with RWX memory behind only an `On()` check. Byte-verify each target before install; restore on `On()==0`; never install if a byte mismatches. | `Brain` | crashes | install refused (with the bytes printed) if any slot's prologue differs; `restored=1` on disable | static |
| I-104 | The post-fix **wild-execution** crash is unexplained: dump `31660` (11-22 23:56), `ExceptionAddress fcd882b0` outside the module. Diagnose before adding features (RE R-705). | — | crashes | a fix + a run without that signature, or a named cause with a control | both |
| I-105 | Deployed / built / HEAD are three divergent states; the newest `bin/` came from a dirty tree. Enforce it (tooling I-703/I-704) and rebuild+deploy at HEAD. | — | silent | in-game `[Build] asi=… commit=… tree=clean` matches HEAD, and the deployed file hash equals the built hash | static |
| I-106 | Fresh **save backup** before any run (OPEN row O2: newest is ~756 h old). | — | silent | `solo_gate.py preflight` P11 = PASS | static |
| I-107 | `ProxySkipWalk` is dead-by-comment ("Superseded, not removed"). Remove it, or keep it and state in one place that `WalkNullGuard` supersedes it. | `ProxySkipWalk` (1) | cosmetic | one grep finds a single sail-guard mechanism documented in one file | static |
| I-108 | Dead ini key `NavalCountLog` (only occurrence is the config-dump table). Delete, then add the key-drift check (I-706). | — | silent | every key in the table has a reader; the check fails on any orphan | static |
| I-109 | `SailTestCycle` / `SailApplyRaw` are **harness** flags in the product ini. Move them out of the shipping ini (`ops/release.ini`). | — | cosmetic | the release gate grep returns nothing | static |
| I-110 | Two tool trees (`ref/AC4Coop-sail/tools` and `ops/tools`) contain the same scripts. Pick one as authoritative. | — | silent | one path, stated in `README` | static |

> **Claude, 2026-11-23:** I-102 and I-103 are implemented (unrun) and I-104's dump is traced to a use-after-free in `sub_76E0F0` during a fast-travel world unload; see `AUDIT-CLAUDE-WORK-2026-11-23.md` section 7 for the artifacts and for the corrected I-102 failure case.


## 2. Verify now — built and never run (all of this fits one session)

The whole point of batching: each of these is a built, default-gated artefact waiting on a log line.

| id | feature | flag to set | oracle (PASS) | needs |
|---|---|---|---|---|
| I-201 | `WalkNullGuard` actually installs | `WalkNullGuard=1` | `[WalkGuard] installed 75A1F0=… 75A1B0=…`, no `install FAILED`; a 10-min run without `0x0035a1f8` | R-201 run |
| I-202 | `GcLBoardingBattle` reachable at all | `CoordEnum=1` | `[CoordE] vt=026AEFD8 n>0` | — |
| I-203 | AI-off verdict (and R-134 — does our probe disable the *wrong* layer?) | `AiOffProbe=1` | one `[AiOff] before/after … verdict=A|B|C` pair | — |
| I-204 | Helm presence both ways | `HelmSync=1` | `via=lever` on the peer within ~0.5 s of each change; `stats ok>=2 stale=0 bad=0` | — |
| I-205 | Sail + hull did not regress when the new schema rows landed | `CoordSync=1` | `rx vt=` > 0; hull chain descends, no snap-back | — |
| I-206 | Boarding objective persistence (R-508) | `BoardObjectiveSync=1` | `after2s == applied` for the captain slot; `bad=0`; `revert` recorded if it appears | a boarding |
| I-207 | Detection block per-instance or shared (R-511) | `ShipTuning=1 ShipTuningProbe=1 ShipTuningApply=0` | two same-archetype ships print different `cached`, or `sharedDefault=1` | two ships |
| I-208 | `AttackForward` alignment fix (was 968/1086 posts faulting) | `AttackForward=1` | `[AF] post fault` count **0** in one owner fight | an owner fight |
| I-209 | The 10-minute soak that has never happened | `ShipMirror=1 ShipMirrorInstantiate=1` | both pids alive at 10 min, no dump, `EXCEPTION` 0 | — |
| I-210 | What a fight **looks like** in the active-path reader (decides "173") | `FightIntents=1` + path logging | the puppet's path recorded during a known-good fight → then re-score slot 160 | an owner fight |
| I-211 | Helm lever re-check against the OPEN bar | `HelmSeat=0` / lever harness | `captain=1` for ≥30 s, 3 samples ≥10 s apart, plus a recorded clip | an owner run |
| I-212 | Boarding live test (OPEN O11) | `BoardProbe=0` → call `sub_1207960` on a chosen AI ship | `BoardingCondition` slot 14 returns 1 with hull untouched | an owner run |
| I-213 | Conflict-end fix verification (OPEN O20) | live `ConflictKeepPuppet=2 FightKeepOnConflictEnd=2` (already deployed) | the round is released by the engine's drop action `from=0161F870` | an owner fight |
| I-214 | Guard hostility fall-back (OPEN O10, **confounded by location**) | — | one cell, no travel: hostile rises on fight and **falls** after, with `combatBodies` as the control | an owner fight |
| I-215 | Fort path (OPEN O11-adjacent) | `FortDamageTest=1` | a `GcLNavalFort` instance appears in the census at all | R-503 |

## 3. Feature work, in payoff order

### 3.1 The decisions lane (the largest single item — the owner's "counters can't be timed")

| id | stage | depends on | oracle (as pre-registered in the design) | cost |
|---|---|---|---|---|
| I-301 | **S0** peer clock + tick-stamped command lane — *built, default 0* | — | offset vs shared QPC p95 < 5 ms | run |
| I-302 | **S2** attacks: capture `sub_14B71A0`/`sub_14BE080`, both games run slot 155/160 at `execTick` | I-301 | both logs `attack_start` for the same NetID within 1 frame (33 ms) for ≥99% of attacks | both |
| I-303 | **S3** defender-resolved counters | R-104, R-105 | guest counter success within 10 points of host's, owner confirms timing | both |
| I-304 | **S4** patrol: brain owns arrival, supplies random speed | R-106 | per guard, `machine+0x60` equal on both for 10 min; position error p95 < 0.5 m | both |
| I-305 | **S5** spawn + identity: host decides, guest spawn suppressed, NetID map, appearance seed | R-402, R-403, R-404 | every guard within 60 m of either player has a NetID on both; zero unmatched for 10 min | both |
| I-306 | **S6** alert/perception via `sub_133CBA0`/`sub_15AE100` | R-101, R-102 | stage equal on both for every NetID ≥99% of samples | both |
| I-307 | **S7** policy B — the mod's own decisions per type | I-302…I-306 | same oracles with B on | both |
| I-308 | **Decision suppression at the ~11 choke points** (H1–H11) | I-302 | pass-through count **0** at every hook for 5 min, and commands still execute | both |

### 3.2 Between the coordinators and the world

| id | what | flag (default) | depends on | oracle | cost |
|---|---|---|---|---|---|
| I-321 | Boarding objectives: broaden from the captain slot to all six, then re-check persistence | `BoardObjectiveSync` (0) | I-206 | all six slots `after2s == applied`, `bad=0` | both |
| I-322 | Helm authority generalised: one implementation of "who may act on this object", used by helm, brain commands and guard copies | `HelmSync` (0) | I-102 | the same epoch rule in one place; `stale` explains every ignored message in all three lanes | static |
| I-323 | Ship tuning **apply** with the shared-data refusal already in the code | `ShipTuningApply` (0) | I-207 | written value reads back on exactly one ship; the other stays 120.0; refusal logged for a shared block | run |
| I-324 | `GcLCollectable` (8 live) — classify state shape, add a schema row | new `CollectableSync` (0) | R-501 | two machines agree on collected/uncollected for one chest, `ok>0` | both |
| I-325 | The remaining live classes as sync rows: `GcLShipNavigation`, `GcLDockingLocation`, `GcLHarpooning`, `GcLInteract`, `GcLMiniFight`, `GcLEntice`, `GcLMCPlayerGoto`, `GcLMilitaryTrap` | per-class flag (0) | R-501 | per class, extract/apply round-trips on one instance | both |
| I-326 | **Enemy ship movement parity** — position, rotation, hull and class of each proxy vs the source | `ShipMirror` (0) | I-209 | per proxy, error under a stated bound on all four fields, plus a **visual check** (nobody has looked) | run |
| I-327 | Enemy ship **decisions** — scope decision first: is ship AI in scope at all? (R-513 says nothing exists) | — | R-513 | a written scope decision, then stages as 3.1 | static |

### 3.3 Untouched systems (each is a project, not a task)

| id | system | state today | first step | cost |
|---|---|---|---|---|
| I-341 | Missions / objectives | design + RE, no code; `MissionManager` `dword_2AC1E8C` acc. `0x61EDC0`; events carry no ids → must read manager state | read the `(missionId,objectiveId)` union from the manager | both |
| I-342 | Forts | decode complete, **no live instance ever** | R-503 — find or force an instance | run |
| I-343 | Collectables / chests | count only | I-324 | both |
| I-344 | Time of day | nothing | find the SP setter (MP has `S2C_NotifySetTimeOfDay`) | static |
| I-345 | Weather | **no hits anywhere** | find whether weather is scripted or simulated | static |
| I-346 | Notoriety | retracted A/B; no on-foot notoriety in AC4 | re-scope: is there anything to sync? | static |
| I-347 | Shop / economy | **no hits** | out of scope unless asked | — |
| I-348 | Fast travel | driven unattended; the confirm did not pass through a traced slot | capture the fast-travel call | static |
| I-349 | Crew roster / boarding crew | only as an objective counter | decide whether a roster exists to sync | static |
| I-350 | Ship upgrades | max-hull setter known; `HealthExtraUpgradeComponent` apply path not found | R-307 | static |

## 4. Structural / enabling work

| id | what | why now | flag | cost |
|---|---|---|---|---|
| I-401 | **One epoch/ownership model**, used everywhere (helm, brain commands, guard copies, proxies) | three of our lanes each invented half of it; Skyrim Together's #887 shows the cost | — | static |
| I-402 | **Adaptive interpolation** for the entity lane (replacing the fixed cadence-6 behaviour) | ST #921: a fixed delay "felt laggy"; adaptive was their fix — and it is our reported symptom | `Interp*` exist | both |
| I-403 | **NetID map** (mod-side hostId ↔ local) as a first-class structure | the brain needs it; `ShipMirror` already hand-rolls it | — | static |
| I-404 | **Interest management**: the radii exist (`RelevanceRadiusM=250`, `ShipRelevanceRadiusM=1000`) but the culling seam does not (R-406) | scaling and the "guards near the remote player" case | — | both |
| I-405 | **`core/` extraction** + typed `IHumanGround` calls that make `75 → 76` unrepresentable-if-wrong | the Can→Do rule is currently a comment; a type would enforce it | — | static |
| I-406 | **Reflection bridge** (port `cidump.py` to C++) | unlocks "change the data" for any reflected class without new RE per class | — | static |
| I-407 | **Lua + console over the pilot** | makes the next 50 experiments scriptable instead of code+rebuild | — | static |
| I-408 | **Single source of truth for flags** (generator that emits the ini, the key table and the docs) | 153 live keys, one already dead, drift is guaranteed | — | static |

## 5. Blocked / large — do not start without the unblocker

| id | what | blocked by | note |
|---|---|---|---|
| I-501 | Fort sync end-to-end | R-503 no instance | mechanism is fully decoded; only the world is missing |
| I-502 | Steering sync (rudder/throttle) | R-510 no seam found | **closed as a non-goal** unless a new lead appears — the ship transform replicates, the rudder does not need to |
| I-503 | Streaming / keep-guards-alive near the remote player | R-406, R-408 | JC2-MP solved this by deleting AI; we cannot |
| I-504 | Ownership migration (hand an NPC to the nearest player) | I-501…I-503 | the handover's advice: **build this last**, it doubles every lane |
| I-505 | Deeper MP-exe pass (wire layouts, extrapolator) | R-801/R-802/R-803/R-804 | only if the named-message table proves buildable |
| I-506 | Publishing / release | I-803, I-804 | nothing has been written about publishing |

## 6. Removal and cleanup

| id | remove or resolve | why | cost |
|---|---|---|---|
| I-601 | `ProxySkipWalk` | superseded; `WalkNullGuard` covers the same leaves | static |
| I-602 | `GuardStageApply` + `GuardStageForceEnter` | same IHumanGround slots as the brain; ForceEnter was 55/55 refused and its failure is now explained (no Can-first) | static |
| I-603 | `IC_SHIP` **or** `SailSync` vs the `CF_SAIL` path — pick one sail mechanism | two independent sail write paths exist today and both default off | static |
| I-604 | `WalkNullGuard` vs `WalkNullGuardExt` — keep Ext only if the instantiate route proves insufficient | four mechanisms currently address one crash family | static |
| I-605 | `SkellAttach` branch (`feat/skel-attach`, 1eb652d) | the live run showed no fix was needed | static |
| I-606 | Dead key `NavalCountLog`; harness keys out of the product ini | see I-108, I-109 | static |
| I-607 | Flag sprawl: ~153 live keys, most probes | a generator (I-408) plus a documented product subset | static |
| I-608 | The bogus 4-byte function at `0x12ECE10` in the idb | polluted idb (R-706) | static |

## 7. Tooling to build

| id | tool | gap it closes | oracle | cost |
|---|---|---|---|---|
| I-701 | **Real CI** (only a PR template exists; `.githooks` runs `spine_gate.py` alone) | no automated gate on push | a push that breaks `spine_gate` or `verify_signatures` fails the build | static |
| I-702 | **Byte-constant test for patch tables** | `verify_signatures.py` covers the deref_guard site but **not** `walk_guard.cpp`'s leaf table — the `0x88`/`0x89` bug was caught only in-game | the test rejects a deliberately wrong byte in the leaf table | static |
| I-703 | **Provenance gate**: refuse (or loudly warn) on `tree=dirty`, and assert the in-game `[Build]` line against HEAD | `ShipMirrorInstantiate=1` shipped on dirty-tree evidence | a dirty build cannot produce a soak log that counts | static |
| I-704 | **Deployed-hash check** (built vs deployed vs HEAD) | three divergent states today | the check prints one line and fails on divergence | static |
| I-705 | **Automated dump triage** (`cdb -z … !analyze -v` + signature extraction) | the 11-22 23:56 dump went unanalysed for a day | running it on the 4 known dumps reproduces each signature | static |
| I-706 | **Flag/key generator** (I-408) | dead key + hand-maintained 150-row table | generator output ≡ the table; orphan keys fail | static |
| I-707 | **Rig determinism**: measure and record frame time per copy per run; decide `Pilot.FpsCap` | the unfocused-copy confound sits under every crash and timing number | every run log carries a frame-time line for both pids | both |
| I-708 | **Score PASS/FAIL through `scorecard.py` only** (the 11-23 audit was scored by hand) | hand-scoring is where optimistic readings creep in | every evidence file's verdict is produced by a checked-in bar | static |
| I-709 | **Claim→oracle lint**: refuse to commit an evidence file whose PASS lacks a bar written before the run | the project rule, enforced instead of remembered | a file with a result and no bar fails the lint | static |
| I-710 | **idb housekeeping script** | bogus 4-byte functions accumulate from prologue probing | the script lists/removes non-prologue artifacts | static |

## 8. Two-machine and release

| id | item | state | note |
|---|---|---|---|
| I-801 | `release.ini` per-machine edits (`[Net] PeerIP`, `[Coop] EntityHost`) + 4 silent-break risks | written up, not fixed | "COHERENT-as-a-template but NOT runnable on two machines without two per-machine edits" |
| I-802 | Four verified two-machine blockers: B1 stale ASI (312,320 vs pin 337,408 B), B2 `PeerIP=127.0.0.1` with `NetStrictPeer=1`, B3 asymmetric ports `47801/47802`, B4 `HostileOnly=1` on an unobserved predicate | verified in `PREFLIGHT-TWO-MACHINE-2026-11-09.md` | each is a silent failure |
| I-803 | Machine B setup (OPEN row O6) | **BLOCKED** — needs a second PC; installed `PeerIP=192.168.1.50` is not on A's subnet `192.168.68.x` | the single highest-value unblockable item |
| I-804 | D-01 two-machine run (OPEN row O7) | blocked by I-803 | the only thing that validates everything end-to-end |
| I-805 | Release gate + packaging (`RELEASE-PROFILE.md` §B.2/§C.2) | written, not executed | must-not-ship list + rollback + save-safety |
| I-806 | Publishing | **nothing written** | out of scope until I-804 passes |

## 9. Suggested order

**Phase 0 — clean the deck (static, ~1 day):** I-105 rebuild+deploy at HEAD · I-106 save backup · I-701/I-702/I-703/I-704
(the four gates that would have caught today's three defects) · I-108/I-110/I-607 cleanup · I-104 diagnose the
wild-execution dump.

**Phase 1 — one session, eleven answers (run):** I-201 … I-215. Ordered as in the existing
`ops/VERIFY-SESSION-2026-11-21.md`, which already scripts it. This converts ~10 built features from "implemented"
to proven or refuted, and it is the cheapest large move available.

**Phase 2 — the decisions lane (the long pole):** I-301 → I-302 → I-308 (suppression) → I-303 (counters, needs
R-104/R-105) → I-304 (patrol, needs R-106) → I-305 (spawn/identity) → I-306 (alert) → I-307.

**Phase 3 — structure before breadth:** I-401 (one epoch model) · I-402 (adaptive interpolation) · I-403 (NetID map) ·
I-405 (`core/` + typed calls) · I-406 (reflection bridge) · I-408/I-706 (flags).

**Phase 4 — breadth:** I-321/I-322/I-323 (the three built lanes) · I-324/I-325 (the remaining live classes) ·
I-326 (ship parity + the visual check nobody has done).

**Phase 5 — the world:** I-341 missions, I-342 forts (needs R-503), I-344/I-345 time/weather — each a project.

**Phase 6 — two machines:** I-801, I-802, I-803, I-804, then I-805 packaging.

## 10. What "done" looks like for the stated goal

The goal is *two players, two machines, 30+ minutes stable, with the five requested features plus enemy-ship
mirroring*. Mapping the lists to it:

- **Two machines** — I-803/I-804. Nothing else substitutes. Until that runs, every other PASS is a two-copy PASS.
- **30+ minutes stable** — I-101 (the dirty-build flag), I-209 (10-min soak), I-104 (the unexplained crash), I-402.
- **Five features** — sail/hull (done), boarding (I-321 + I-212), helm (I-204/I-211), stealth/guards (I-306/I-308),
  counters (I-303, the owner's top complaint).
- **Enemy-ship mirroring** — I-326 for movement parity, I-327 for the decisions scope decision.

## 11. Unmerged work and process debt (added 11-23 after the gap was found)

The first version of this list covered only what is on `feat/integration-1121`. **Thirteen branches are not merged**
and a separate repo per line sits under `ref/`. This section closes that gap.

| id | what | why it matters | oracle | cost |
|---|---|---|---|---|
| I-901 | Merge `docs/review-phase1-a` (lines 1-6000) and `docs/review-phase1-b` (6001-12113, `net.cpp`, `deref_guard`; **51 findings + 2 risks**) and triage every finding into these two backlogs | the "phase1.cpp is 96 % unreviewed" row (O14/R-907) is **stale** — the review exists, unmerged | every finding appears as an I- or R- row, or is explicitly dismissed with a reason | static |
| I-902 | Decide the fate of all 13 unmerged branches: merge, cherry-pick, or archive-and-delete | 13 lines of parallel work is where "which binary am I testing" comes from | one line in `ops/DECISIONS.md` per branch, and `git branch --no-merged HEAD` becomes empty or intentional | static |
| I-903 | **`fix/shipmirror-v2`** — "ShipMirrorV2 - build proxies through…" is a **second** proxy route, undocumented relative to `ShipMirrorInstantiate`. Determine which is current; delete the other | two routes for the crash fix is exactly the kind of duplication that produces a false PASS | the surviving route named in one place; the other removed | static |
| I-904 | **`feat/enemy-placement` GuardPlace** — confirmed not merged; the deployed build uses the older placement path | placement parity for guards | merged or explicitly rejected, with the reason | static |
| I-905 | `re/conflict-gate-probe` (ConflictProbe: fight start, build, reaction drive, selector, detect start) | needed the moment the fight chain has to be seen | ported behind a probe flag, default 0 | static |
| I-906 | `re/guard-alert-apply` — harvest its S4 alert-state evidence before re-deriving R-101/R-102 | may already contain the alert writer | rows R-101/R-102 updated or closed from quoted evidence | static |
| I-907 | `re/guard-spawn-probe` — harvest the Track A spawner attribution before re-deriving R-1001 | may already identify the spawner | R-1001/R-1003 updated | static |
| I-908 | `re/humanik-ik-s2` — harvest the H1/H2 probe spec | animation correctness on copies | R-1035 updated | static |
| I-909 | `feat/ship-coop` — `PlayerFrameFallback` (default = ShipCoop) | directly relevant to the two-copy frame confound (I-707) and the unfocused-copy problem | measured: does it make the unfocused copy's frame time match? | both |
| I-910 | `feat/ship-fields` — component logging + player control | a ready-made inspector for the `GcL*` work | used once, result recorded | static |
| I-911 | `docs/pose-sync` — purpose unknown to this list | may be a whole lane | inspected and folded in or deleted | static |
| I-912 | **`dist/` holds stale kits** (2pc kits dated 10-27/10-28/10-31, combat/diag zips from 10-17/10-18); docs reference `dist/2pc-kit-2026-11-08` which is **not there** | packaging cannot be reproduced from what exists | a kit rebuilt from `ops/release.ini` at the current commit, and the old zips archived | static |
| I-913 | `ops/patches/next-build-hardening-2026-11-10.patch` (O3 says applied and committed) and `stage2a-observe.patch.md` | stale patches invite double-application | each marked applied/obsolete in place | static |
| I-914 | `ops/experiments/E0…E5` — E4/E5 are the mission-sync experiments, unrun | they are the scripted half of I-341 | folded into I-341 or closed | static |
| I-915 | Prune the 13 `ref/` clones plus `.claude/worktrees/*` | they pollute every repo-wide grep — a scan of this project returned 145 dirty entries, most of them stale worktree copies, and repeated every evidence hit 8× | one authoritative clone; worktrees only while in use | static |

**Sequencing note:** I-901 and I-902 come **before** Phase 0 in §9, because a review branch can change the priority of
everything else — and because deleting a branch before triaging it loses work.

## 12. Branch triage executed — concrete actions (2026-11-23)

The 13 branches were inventoried against HEAD. This replaces the guesswork in §11.

### 12.1 Harvest now — doc-only, zero conflict (a morning's work)

| id | take | from | why |
|---|---|---|---|
| I-916 | `docs/design/pose-sync.md` | `docs/pose-sync` | a **whole lane** nobody in the current plan knew about: F3/M2.b pose parity **by bone name**, with SP-only receipts absent from HEAD |
| I-917 | `docs/evidence/guard-alert-apply-2026-11-13.md` | `re/guard-alert-apply` | reframes the alert state as **per-world**; narrows R-101/R-102 |
| I-918 | `docs/evidence/guard-spawn-route-2026-11-12.md` | `re/guard-spawn-probe` | **closes R-1001 statically** — spawner method read; also records why its live run failed (no soldier) |
| I-919 | `docs/evidence/humanik-ik-2026-11-13.md` | `re/humanik-ik-s2` | the H1/H2 probe spec for R-1035 |
| I-920 | `docs/evidence/shipmirror-crash-static-2026-11-13.md` | `re/shipmirror-crash` | repairs a **dangling citation**: HEAD and `shipmirror-v2` both cite it and it is not in HEAD |
| I-921 | `docs/reviews/phase1-review-part1/part2-2026-11-14.md` | `docs/review-phase1-a` / `-b` | the 51-finding review, then triage per I-901 |

### 12.2 Cherry-pick — code, small payload

| id | take | from | note |
|---|---|---|---|
| I-922 | `src/puppet_listener.*`, `tools/placement_moves.py`, `docs/design/corrections-2026-11-16.md`, `unverified-sweep-2026-11-16.md` | `feat/enemy-placement` | **not** `GuardPlace` — it is already in HEAD (`b76ae83`); do not merge the 92 commits |
| I-923 | README build level `1.05` → **`1.08`**, and delete the "a 1.08 install is a minor… mismatch" warning | `feat/live-tests` | see I-924 — this is a **defect**, not a cosmetic |
| I-924 | **Fix the README build-level defect.** Verified 11-23: the installed and analysed binary is md5 `2058342866688F780C8B34526A65BC35`, sha256 `BC11AD79…`, 45,056,040 B — and HEAD's README calls it "PC 1.05" while warning that "a 1.08 install is a different binary". Its own pinned hash **is** the 1.08 binary | — | oracle: README states 1.08; the hash it pins equals the installed exe; no text anywhere calls the analysed build a mismatch. **severity: silent, user-facing** |
| I-925 | `ShipV2LogC1` (read-only C1 discriminator: `AC+0x24` vs `SkeletonComponent`, skeleton rig `+0x134`), then **delete `fix/shipmirror-v2`** | `fix/shipmirror-v2` | it calls the same `0x00527BA0`, is older (11-12…11-14 vs 11-21/22), opt-in, has no evidence file and none of the crash defences |
| I-926 | `src/conflict_probe.*` (fight start / build / reaction drive / selector / detect start) | `re/conflict-gate-probe` | only if the fight chain needs instrumentation again; the probe is not in HEAD |

### 12.3 Decide, don't merge

| id | decision | why it cannot be deferred |
|---|---|---|
| I-927 | **`feat/ship-coop` / `PlayerFrameFallback`** — merge, cherry-pick, or reject | an absent lane that addresses our exact frame confound (the player's `Human` update stops at the wheel; work runs from other Humans after 100 ms). Built, never live-verified, touches `net.cpp` + `phase1.cpp` |
| I-928 | **`docs/pose-sync` / F3 pose parity** — in scope or not? | bone-name pose sync is the only proposed route to animation identity; it is also a new lane with no live evidence |
| I-929 | **`feat/ship-fields`** — archive, or take `HelmBoth` / `BoardingForce` first | those two are absent from HEAD and may already be superseded by `HelmSync` / boarding work |
| I-930 | Record the 13 verdicts in `ops/DECISIONS.md`, one line each | otherwise the next agent re-runs this inventory; `git branch --no-merged` is now a routine check |

### 12.4 New verification

| id | what | oracle |
|---|---|---|
| I-931 | **R-1108 deciding soak** — `ShipMirrorInstantiate=1, WalkNullGuard=0, ProxySkipWalk=0`, 10 min with proxies | survives with zero null-L hits ⇒ the instantiate clone owns its render/level instance and the guards are redundant **for this route**; faults at `0x75a1f8` ⇒ the guards are what is actually preventing the crash |

## 13. Code-review findings from the unmerged review branches (triaged at HEAD `c2e2167`)

Source: `docs/review-phase1-a` → `docs/reviews/phase1-review-part1-2026-11-14.md` (19 findings: 3 crash / 8 wrong /
8 minor) and `docs/review-phase1-b` → `phase1-review-part2-2026-11-14.md` (51 findings: 5 crash / 19 wrong / 27 minor,
+ 2 risks). They cover **all** of `phase1.cpp` (1-12,113) plus `net.cpp` and `deref_guard.cpp`; `deref_guard.cpp` is
byte-identical since the review, so its findings hold exactly.

**Triage at HEAD: 7 already fixed (all in response to these reviews), 54 still present, 8 unsure, 1 moot.**
Line numbers are HEAD's; the reviewed file was 12,113 lines and HEAD is 15,607, so they have moved.

### 13.1 Crash-class, still present — these outrank everything in §1

| id | defect | HEAD line | fix |
|---|---|---|---|
| CR-1 | F1 — puppet action writes **race the puppet's own Human update** | 2879-3055 | queue the action tuple and issue from the owning drain (as `MirrorActDrain` does) |
| CR-2 | F13 — `reloadBuilder` passes an **async loader the address of a stack local**, and sleeps on the frame thread | 393-411 | static/heap `HandleContainer` slot; poll across frames |
| CR-3 | C3 — `WbTrap` re-arm races the disarm (watchdog lane) | 12659/12664 | continue when fault page == `g_wbPage`; re-check armed; don't clear TF slots |
| CR-4 | C4 — `SgmDetour` passes per-call state through **globals** | 15911-16005 | pass `this`/matrix/arg as stack args; `__try` the body |
| CR-5 | C5 — other guards mutated from the **player-update thread** | `ApplyGuards` | route writes through the owning-thread drain, or gate on an overlap probe == 0 |
| CR-6 | **R1 (risk)** — `deref_guard` stubs clobber EFLAGS | 41-63, 405-482 | disassemble each continue VA + `0x681B36` |
| CR-7 | **R2 (risk)** — the NULL exit skips the **whole body** of `sub_6817C0` | 756-769, 893-900 | bounded disassembly `0x6817C0-0x6818EC` |

### 13.2 Wrong-behaviour, still present

| id | defect | HEAD line |
|---|---|---|
| WR-1 | F4 — hostility engine calls run with `HostileOnly=0` | 6380 |
| WR-2 | F7 — "ring buffer" eviction is `ptr % 512` | 6857 |
| WR-3 | F8 — `MirrorAliasShouldApply` saturates for the process lifetime | 6977 |
| WR-4 | F9 — vanish lane false death via a recycled health service | ~6510 |
| WR-5 | F11 — proxy structural hint reads `+0x146` on `GcLShip`, not the entity | 4353 |
| WR-6 | F19 — render-override targets rewritten in place while a hook may read them | 4969 |
| WR-7 | W-P1-1 — own-body table never shrinks; a full table freezes new guards | 7921, 8029 |
| WR-8 | W-P1-2 — mirrors stay disabled after the host stops sending | 11101-11107, 11437 |
| WR-9 | W-P1-3 — after a >5 m jump, physics is written at the old position | 10390, 10403 |
| WR-10 | W-P1-4 — `StuckProbe`/O1 probes never count when `OwnUpdateGuards=0` | 10358, 10384 |
| WR-11 | W-P1-5 — interpolation ring keeps the old host's clock after a host change | 7782 |
| WR-12 | W-P1-6 — unchecked host layer/channel reach the engine | 8054-8062 |
| WR-13 | W-P2-1 — a refused guest kill leaves mirror behaviour enabled for good | 13159-13196 |
| WR-14 | W-P2-2 — host death path has no already-dead/duplicate gate | 13282-13283 |
| WR-15 | W-P2-3 — kill-push seq from `GetTickCount` can capture the stale marker | 12835 |
| WR-16 | W-P2-4 — non-atomic read-modify-write of a component flags dword | 12955 |
| WR-17 | W-P3-1 — peer counts as **absent on every frame without a packet** (fix exists but is gated behind `PeerLastPacket=0`) | 15432-15452 |
| WR-18 | W-P3-2 — liveness by vtable alone; a world change can `RemoveEntity` an innocent entity | 15608 |
| WR-19 | W-P3-3 — ghost ship with `g_ghostObjId==0` is never dropped | 15752 |
| WR-20 | W-P3-4 — `GetUnusedPadID` replacement returns pads the engine never offered | 16051-16069 |
| WR-21 | N1 — a lost epoch-start packet rebuilds records from a zeroed shadow | 651-653 |
| WR-22 | N4 — host ignores the same nonce on a second path forever | 1566 |
| WR-23 | D1 — `deref_guard` high bound `0x7F000000` rejects valid LAA objects | 85 |

### 13.3 Minor, still present (batch these)

`F6` 4567 · `F10` 5175 · `F12` 1383 · `F14` 1239 · `F15` 1516 · `F16` 5903 · `F17` 6798 · `F18` 201-216 ·
`M-P1-1` 7790 · `M-P1-2` 11411 · `M-P1-3` 10993 · `M-P1-4` 10677-10839 · `M-P2-1` 12829 · `M-P2-2` 13045 ·
`M-P2-5` 15346 · `M-P2-6` 13018 · `M-P2-7` 12349 · `M-P3-3` 10326 · `M-P3-4` 14945 · `M-P3-5` 14359 ·
`M-P3-6` 11794 · `N5` 1586 · `D2` 445 · `D3` 893-900 · `D4` 996 · `D5` `deref_guard.h:26`.

Two of these are policy, not cosmetics:
- **`M-P2-6`: `GuestKillMirror` defaults to 1** — a default-1 behaviour flag, the same rule breach as `ShipMirrorInstantiate`.
- **`M-P3-4`: `DumpConfigOnce` omits keys** (`AutoContinue`, `SkipIntroVideos`, `RelayForce`, `Upnp`, `Mode`, `JoinCode`, …) — which is why a config dump cannot prove which flags a run used.

### 13.4 Unsure — do not treat as fixed, do not treat as broken

`N3` (relay-join TOCTOU; code restructured), `M-P1-5`, `M-P2-3`, `M-P2-4`, `M-P3-1`, `M-P3-2`, `M-P3-7`, `N7`
(codec reworked). Each needs the specific read named in the review before any verdict.

### 13.5 How to work this section

1. **CR-1…CR-7 first.** Five are crash-class in the shipped binary and the review is 9 days old.
2. Then `WR-17` (a peer counted absent every frame without a packet is exactly the kind of thing that makes a
   two-machine run look broken) and `WR-7`/`WR-8` (tables that freeze), then the rest of `WR`.
3. `13.3` as one cleanup pass with tests, since most are one-liners.
4. Do **not** re-open the 7 already-fixed ones; they cite the review in-code (`526-549`, `7459`, `3032`, `14493`,
   `15622`, `743`).
5. The reviews explicitly did **not** cover style, did not have IDA or the game exe, and did **not** build or run
   anything — so their engine-byte claims are receipt-based, and every fix still needs its own oracle.
