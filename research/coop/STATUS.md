# AC4 Black Flag co-op — STATUS

> **STALE (checked 2026-11-16).** Generated 2026-11-08 and not regenerated since; it covers no work after that date. Current state lives in `ops/MASTER-LEDGER.md` and `ops/OPEN.md`. The pin it names (`cddbc41`, proto 11) is stale too - see `ops/PIN.json`.

<!-- PROSE:BEGIN — hand-written, max 10 lines; source: ops/status-prose.md -->
2026-10-29: resolved all ten entries in `audit/ledger/contradictions.jsonl` (SHIP-SYNC-HANDOFF, COOP-ROADMAP, COOP-REVIEW, CODE-MAP, REVIEW-PACKET, MODLOG headlines); see `ops/evidence/DOC-2026-10-29/report.md`.
Authority model is per-system, not host-authoritative — `ops/DECISIONS.md` D-002.
The two-machine co-op report belongs to the 2026-10-18 build `64aa4256`; the deployed build `1ac9730a` (`e405494`, clean tree, deployed 2026-11-08 15:20) has no two-machine run (audit claim D-01). The action-lane guard ships **disabled** on purpose: enabling it crashed on 2026-11-08 (D-022), so `D-04` is a known, deliberate failure.
Combat relay: host side proven solo 2026-10-08 (`MODLOG.md:1118`); the two-machine datagram was unproven until G2.
Ship hull HP: settled 2026-11-16 - `GcLShip+0xD0` (HullHealth) / `+0xB4` (MaxHullHealth), CRC-named from the reflection dump and already written by the mod. The old `*(*(ship+0x5C)+0x84)` regenerates +6/tick and is dead.
MODLOG's 2026-10-09 night-#5 animation headline is superseded by the night-#5b correction (`MODLOG.md:2029`).
Transport option in the shipped code is `SO_REUSEADDR` (`ref/AC4Coop/src/net.cpp:333`), not `SO_EXCLUSIVEADDRUSE`.
Newest route is the PS3 debug build (`ops/PLAN-PS3.md`, `ops/RE-PS3-MAP.md`); the 2026-10-29 next-step list below predates it.
The rest of this file is generated; edit this prose in `ops/status-prose.md` and re-run `ops/tools/gen_status.py`.
2026-11-08: `logs.asi_hash_logged` corrected to true (`[Build] asi=5e0f7110...` in `ops/evidence/RUN-2026-10-29-identity/phase1_log_24456.txt:1`); G0 still turns on proving the *deployed* build `f474422f`, so no gate moves. Evidence standard: `DECOMP-GATE.md`.
<!-- PROSE:END -->

> Generated 2026-11-08T18:32:42 from `audit/report/audit.json` and `ops/STATE.json` by `ops/tools/gen_status.py`. Do not edit below the PROSE:END marker.

## Audit gates

| gate | name | question | result | claims | fail | score |
|---|---|---|---|---|---|---|
| G0 | Build provenance | Can you prove which bytes ran? | PASS | 9 | 0 | 100.0 |
| G1 | Binary truth + patch safety | Is every claimed address real, and every patch safe? | PASS | 16 | 0 | 100.0 |
| G2 | Database quality | Is the IDB actually the knowledge base the notes assume? | PASS | 3 | 0 | 100.0 |
| G3 | Runtime evidence | Does a log prove the feature, on the right build, on two machines? | FAIL | 4 | 2 | 50.0 |
| G4 | Document integrity | Do the documents agree with each other and with the binary? | PASS | 3 | 0 | 100.0 |
| G5 | Reproducibility of the checks | Can a newcomer run the oracle at all? | PASS | 2 | 0 | 100.0 |

**Audit line:** `G0=PASS, G1=PASS, G2=PASS, G3=FAIL, G4=PASS, G5=PASS` — claims 35/37 (94.6%), 1 critical / 1 high / 0 medium failures.

## Build in STATE

| key | value |
|---|---|
| asi | `75c9bc2c` |
| exe | `bc11ad7924e1` |
| commit | `8d4d3d0` |
| branch | `fix/live-game-udp-bind` |
| dirty | none |
| note | ORCH 2026-11-08 18:45: deployed 75c9bc2c (8d4d3d0, clean tree, hash verified). Adds T29: [HB] heartbeat every 30 s before the net/world gate (a dead frame hook is now visible). With this build the guest bind was PROVEN live: [Sync] bind sent=51 bound=51 unmatched=0 meanErr=0.00, binding records at the [Ident] positions. Earlier builds in the same session (4462de23 etc.) had a frame hook that silently stopped at 17:30; the heartbeat exists to make that impossible to miss again. |

## Artifact hashes

| artifact | path | size | sha256 (12) | mtime |
|---|---|---|---|---|
| exe | D:\SteamLibrary\steamapps\common\Assassin's Creed IV Black Flag\AC4BFSP.exe | 45056040 | bc11ad7924e1 | 2026-10-04T18:16:18 |
| idb | D:\SteamLibrary\steamapps\common\Assassin's Creed IV Black Flag\AC4BFSP.exe.i64 | 474038490 | 41608a34d9f2 | 2026-10-30T19:42:57 |
| asi (repo) | C:\Users\Administrator\Documents\Default Project\projects\assassins-creed\bf-coop\ref\AC4Coop\bin\AC4Coop.asi | 307712 | a3e84b06b45e | 2026-11-08T18:26:36 |
| asi (deployed) | D:\SteamLibrary\steamapps\common\Assassin's Creed IV Black Flag\AC4Coop.asi | 307712 | a3e84b06b45e | 2026-11-08T18:26:36 |
| kit: 2pc-kit-2026-10-27 | C:\Users\Administrator\Documents\Default Project\projects\assassins-creed\bf-coop\dist\2pc-kit-2026-10-27\AC4Coop.asi | 252928 | 8d3b86f10d09 | 2026-10-27T17:40:06 |
| kit: 2pc-kit-2026-10-28 | C:\Users\Administrator\Documents\Default Project\projects\assassins-creed\bf-coop\dist\2pc-kit-2026-10-28\AC4Coop.asi | 303616 | 522eefd36f1e | 2026-10-30T17:56:52 |
| kit: 2pc-kit-2026-10-31 | C:\Users\Administrator\Documents\Default Project\projects\assassins-creed\bf-coop\dist\2pc-kit-2026-10-31\AC4Coop.asi | 305152 | 712213a02702 | 2026-11-07T17:02:12 |
| kit: 2pc-kit-2026-11-08 | C:\Users\Administrator\Documents\Default Project\projects\assassins-creed\bf-coop\dist\2pc-kit-2026-11-08\AC4Coop.asi | 307712 | a3e84b06b45e | 2026-11-08T18:26:36 |
| kit: AC4Coop-diag-2026-10-18 | C:\Users\Administrator\Documents\Default Project\projects\assassins-creed\bf-coop\dist\AC4Coop-diag-2026-10-18\AC4Coop.asi | 231936 | 85c3f2176b1d | 2026-10-18T17:35:04 |
| kit: AC4Coop-kamzik | C:\Users\Administrator\Documents\Default Project\projects\assassins-creed\bf-coop\dist\AC4Coop-kamzik\AC4Coop.asi | 153600 | 28a26eb3983e | 2026-10-12T20:05:26 |
| kit: AC4Coop-repl-2026-10-18 | C:\Users\Administrator\Documents\Default Project\projects\assassins-creed\bf-coop\dist\AC4Coop-repl-2026-10-18\AC4Coop.asi | 230400 | d74b936f6366 | 2026-10-18T15:09:03 |
| kit: AC4Coop-scene-lifecycle | C:\Users\Administrator\Documents\Default Project\projects\assassins-creed\bf-coop\dist\AC4Coop-scene-lifecycle\AC4Coop.asi | 164352 | a7981357dfd7 | 2026-10-12T22:32:52 |
| kit: AC4Coop-shippassenger | C:\Users\Administrator\Documents\Default Project\projects\assassins-creed\bf-coop\dist\AC4Coop-shippassenger\AC4Coop.asi | 167424 | 736d2eab9ca7 | 2026-10-13T21:09:21 |
| kit: AC4Coop-smooth-2026-10-18 | C:\Users\Administrator\Documents\Default Project\projects\assassins-creed\bf-coop\dist\AC4Coop-smooth-2026-10-18\AC4Coop.asi | 233984 | 64aa4256d392 | 2026-10-18T17:43:11 |
| kit: dist | C:\Users\Administrator\Documents\Default Project\projects\assassins-creed\bf-coop\dist\AC4Coop.asi | 205312 | 7311eafc4430 | 2026-10-17T17:41:40 |
| kit: AC4Coop-kamzik-WORKING-FDF433D3 | C:\Users\Administrator\Documents\Default Project\projects\assassins-creed\bf-coop\dist\archive\AC4Coop-kamzik-WORKING-FDF433D3\AC4Coop.asi | 153600 | fdf433d3ad6d | 2026-10-12T19:24:09 |
| kit: coop-combat-2026-10-17 | C:\Users\Administrator\Documents\Default Project\projects\assassins-creed\bf-coop\dist\coop-combat-2026-10-17\AC4Coop.asi | 205824 | fef5f873d096 | 2026-10-17T17:51:11 |
| kit: coop-v2-objId-2026-10-17 | C:\Users\Administrator\Documents\Default Project\projects\assassins-creed\bf-coop\dist\coop-v2-objId-2026-10-17\AC4Coop.asi | 212992 | c80b4e785ad8 | 2026-10-17T22:25:03 |
| kit: solo-kit-2026-10-27 | C:\Users\Administrator\Documents\Default Project\projects\assassins-creed\bf-coop\dist\solo-kit-2026-10-27\AC4Coop.asi | 252928 | 8d3b86f10d09 | 2026-10-27T17:40:06 |
| kit: stage | C:\Users\Administrator\Documents\Default Project\projects\assassins-creed\bf-coop\dist\stage\AC4Coop.asi | 225280 | d61a84ec5d23 | 2026-10-18T11:33:47 |
| kit: tester-package | C:\Users\Administrator\Documents\Default Project\projects\assassins-creed\bf-coop\dist\tester-package\AC4Coop.asi | 196608 | f1e1861c0140 | 2026-10-16T14:08:56 |

Pinned exe sha256: `bc11ad7924e1eca7363ee86aa3332c05386d0a05896c0b7370131daee9ab5150`.

## Runtime and static facts

| fact | value |
|---|---|
| two-machine logs found | 0 |
| loopback self-talk (rx == tx) | no |
| an ASI hash is logged | yes |
| action guard disabled by config | yes |
| deref guard covers its class | no |
| authority conflict in docs | no |
| live contradictions | 0 |
| hook bytes match | yes |
| hook overlaps | 0 |
| py launcher available | yes |

## Claims that do not pass

| id | severity | status |
|---|---|---|
| D-01 | critical | FAIL |
| D-04 | high | FAIL |

## Contradiction ledger

| id | topic | state | side A | side B |
|---|---|---|---|---|
| X-01 | authority model | resolved | COOP-ROADMAP.md (MISSING) | COOP-MASTER-PLAN.md (present) |
| X-02 | guard matching | resolved | COOP-ROADMAP.md (MISSING) | COOP-MASTER-PLAN.md (present) |
| X-03 | ship hull HP | resolved | SHIP-SYNC-HANDOFF.md (MISSING) | MODLOG.md (present) |
| X-04 | kill recipe | resolved | MODLOG.md (MISSING) | MODLOG.md (present) |
| X-05 | combat relay status | resolved | COOP-REVIEW.md (MISSING) | COOP-PLAN-REVIEW-2026-10-17.md (present) |
| X-06 | socket option | resolved | CODE-REVIEW.md (present) | COOP-REVIEW.md (MISSING) |
| X-07 | deployment state | resolved | ref/AC4Coop/docs/HANDOFF-STATE.md (present) | STATUS.md (MISSING) |
| X-08 | two-machine evidence | resolved | STATUS.md (MISSING) | REVIEW-PACKET.md (MISSING) |
| X-09 | function count | resolved | CODE-MAP.md (MISSING) | CODE-MAP.md (MISSING) |
| X-10 | enemies target the guest | resolved | COOP-ROADMAP.md (MISSING) | COOP-MASTER-PLAN.md (present) |
| X-11 | +0x660 meaning | resolved | COOP-MASTER-PLAN.md (MISSING) | ops/CLAIMS.md (present) |
| X-12 | spawn entry name vs address | resolved | HOOK-TABLE.md (MISSING) | SPAWN-RETHINK.md (present) |
| X-14 | hook table arithmetic | resolved | HOOK-TABLE.md (MISSING) | HOOK-TABLE.md (present) |
| X-13 | 0x27106A8 meaning | resolved | COMBAT-RE.md (present) | ops/CLAIMS.md (MISSING) |

**Live contradictions: 0 / 14.**

## Document integrity (headline scan)

| document | bold claims | tagged | untagged | header date | newest date | stale header |
|---|---|---|---|---|---|---|
| COOP-MASTER-PLAN.md | 52 | 16 | 69.2% | 2026-10-27 | 2026-10-27 | no |
| COOP-ROADMAP.md | 12 | 0 | 100.0% | 2026-10-14 | 2026-10-29 | yes |
| STATUS.md | 0 | 0 | 0.0% | 2026-10-29 | 2026-11-08 | yes |
| REVIEW-PACKET.md | 6 | 0 | 100.0% | 2026-10-28 | 2026-10-28 | no |
| SESSION-2026-10-28.md | 10 | 6 | 40.0% | 2026-10-28 | 2026-10-28 | no |
| HOOK-TABLE.md | 1 | 0 | 100.0% | - | 2026-11-08 | no |
| RE-NOTES.md | 12 | 0 | 100.0% | 2026-10-07 | 2026-10-13 | yes |
| COOP-REVIEW.md | 8 | 0 | 100.0% | 2026-10-16 | 2026-10-25 | yes |
| COOP-PLAN-REVIEW-2026-10-17.md | 1 | 0 | 100.0% | 2026-10-17 | 2026-10-17 | no |
| RE-NETCODE-ORACLE.md | 0 | 0 | 0.0% | - | - | no |

## Gates in STATE

| gate | state |
|---|---|
| M0 | unknown |
| M1 | unknown |
| M2 | unknown |
| M3 | unknown |
| M4 | unknown |
| M5 | unknown |

- M0: build changed
- M1: build changed
- M2: build changed
- M3: C3 read route unverified (world+0x8E0 is the player's slot); needs the per-entity alert object
- M4: build changed
- M5: build changed

## Seats

| seat | state | task | since |
|---|---|---|---|
| ai | pending | - | - |
| bin | running | IDB naming + 6 structs | - |
| combat | done | - | - |
| doc | done | - | - |
| mission | pending | - | - |
| naval | pending | - | - |
| net | active | - | - |
| orch | active | - | - |
| qa | done | - | - |

## Decisions open

- D-004
- D-007
- D-008

## Next

- ORCH: deploy eabcf01c to the Steam folder once AC4BFSP exits (D-020); A-04 stays FAIL until then
- ORCH+IMPL: D-04 - enable the action-lane guard by default, rebuild, one attended run; HOOK-TABLE and action_guard.cpp must agree
- RE: fix ops/tools/ps3_query.py (TypeError: ListContainer), then PS3 P1 names 6-12 with both decompiles cited
- QA: WP6 log analyser - reproduce the 357-pkt loopback run from logs; hash the checker
- human: two-machine run with dist/2pc-kit-2026-11-08 (ASI eabcf01c) - the only route to D-01/G3

---
Inputs: `audit/report/audit.json` (generated 2026-11-08T18:32:42), `ops/STATE.json` (updated 2026-11-08T18:45:00Z).
