# Feature plan — how each co-op feature gets to "works", 2026-11-10

Built on: `STATUS-TRUTH.md` (as corrected), `REVIEW-2026-11-10-FRESH-EYES.md`, `evidence/skeleton-attach-recipe-2026-11-10.md`,
the perception evidence set, and two live solo runs (current pin `cddbc41`, and the previous pin before it). Every row ends in a **gate** — a log line or a
receipt, never "looks right" (HANDOFF-PROTOCOL §4). `solo` = provable on one machine; `2PC` = needs machine B.

## Status — end of day 2026-11-10 (pin `cddbc41`)

| # | feature | status | evidence | next |
|---|---|---|---|---|
| F1 | shared presence | **works solo** (spawn, mirror, scene gate); 2PC unrun | verdicts-from-logs §3/§5; today's peer9 run | machine B (O6) → M1 |
| F2 | animated puppet | **DONE** - puppet is built with a live skeleton; user saw it walk | `glide-live-2026-11-10.md` | none |
| F3 | pose parity | static prerequisite DONE: `sub_44DB80(SkeletonComponent*, crc32)` (reads comp+0x128) | ac4-bone-name-map §8.1 | design the pose wire block (proto bump) |
| F4 | shared combat | code present, never run in co-op | `bfc5423`, `c2-implementation-spec.md` | solo pre-check (peer9 `--kill`), then M2 (2PC) |
| F5 | enemy/NPC mirror | scope + hostility live; **new: per-guard conflict signal `CharacterAI+0xA0`** (owned, 2 runs, writer = reaction-stack push/pop, found in IDA) | `guard-state-7C-2026-11-10.md` | add the signal to the snapshot; HO-4 same-cell re-test (O10) |
| F6 | ships | ghost + hull proven earlier; `shipClass` never seen live | ship-ghost-hp, hull-hp-found | X4 (one look at `[Health] cls=`) |
| F7 | stealth | X2 rooftop: **guards ignore the puppet** (control positive). Leading cause: mod sets puppet collision layer Disabled (PuppetPhysics=0); perception fed by an event Channel | `RUN-2026-11-10-X2/RESULT-round3.md`, `stealth-puppet-invisible-static-2026-11-10.md` | re-run X2 with `PuppetPhysics=1` (config only) |
| F8 | boarding | **recipe verified by the engine's own condition**: SetBoardable(`sub_1207960`) + hull <= 5 % via slot 0x12C binds event #95 -> BoardingCondition true (self-test PASS 2026-11-12) | `RUN-2026-11-12-F8-boardable.md` | **boarded in game (user)**. Next: co-op - mirror "boardable/crippled" per ship host->guest |
| F9 | guard-shaped spawn | not started; skeleton recipe ready if a body lacks one | `skeleton-attach-recipe-2026-11-10.md` | after F5/F7 |

Experiments: X1 mostly answered (conflict on/off yes, fight-vs-search no); X3 answered (F2 done); X2, X4, X5, X6, X7 not run.
Static queue: §3.4 (tick registration) is moot; §3.1, §3.2, §3.3, §3.5 not started.
Only hard blocker: a second machine (F1 M1, F4 M2, F5 round trip). Everything else above can advance solo.

## 0. Tooling now available (all read-only against the game)

| tool | answers | state |
|---|---|---|
| `ida_batch.py` + `idat.exe` headless | disasm / complete xrefs / bytes / Hex-Rays, DB discarded on exit | **working** (2 batches, ~10 s each) |
| `entdiff.py` | which word of ONE entity + its components changes between labelled states; >2 snaps keep only label-consistent toggles | selftest PASS; needs a live run |
| `memdiff.py` | whole-process snapshot / diff / watch | existing, selftest PASS |
| `solo_gate.py`, `triage.py` | run verdicts | working |
| `known.py` | what we already extracted (run FIRST, RULES-RE 11) | working |

## 1. The features, in build order

| # | feature | where it stands (evidence) | what is missing | RE needed | gate |
|---|---|---|---|---|---|
| F1 | **Shared presence** (see the other player, same world/scene) | puppet spawn + ~6 cm mirror + scene gate measured (`verdicts-from-logs` §3,§5) | a real second machine | none | `GATES.md` M1 (2PC) |
| F2 | **Puppet that animates instead of gliding** | spawn verified; glide explained; **attach recipe now verified in IDA** (M1 `A38120` → M4 `527CC0` usercall → M2 `45ABB0` ⇒ M3 `45A830`) | implementation behind `[Coop] SkelAttach=0/1`; tick unproven | X3 (live) | G-GLIDE-1..4 (solo) |
| F3 | **Pose parity** (puppet moves like the peer) | bone map by `crc32(HumanIK name)`, strides proven twice | wire block for N bones; per-bone copy via the u16 node offset | `this` of `sub_44DB80` (static) | `[Pose] matched=N/N`, entdiff shows pose words tracking (solo with peer9) |
| F4 | **Shared combat** (damage + kills agree) | relay code `bfc5423`, death lane, C2 spec | `DamageRelay` live; C2 latch (proto 12) | none to start; kill "cannot terminate a body" (authority row 16) re-test via X7 | `GATES.md` M2 (2PC); solo pre-check with peer9 `--kill` (`NEXT-RUN.md`) |
| F5 | **Enemy/NPC mirror** (host-authoritative guards on the guest) | scope + hostility predicate discriminate live; bind local-only | peer round-trip; HO-4 direction (O10) | none | `[Sync] bind sent=N bound=N` with rx>0 (2PC); O10 same-cell re-test (solo) |
| F6 | **Ships** (ghost ship, hull, class, sails) | ghost spawn + hull pipe proven; `shipClass` on the wire but never observed live | O9 live; sail sync (proto 14); deck placement probe | none for O9 | `[Health] cls=N`, N≠0 aboard (solo) |
| F7 | **Stealth parity** (host guards perceive the guest) | **re-opened.** Row 1's "no path to a handle" premise is void: the puppet IS a real entity (built + `AddEntity`). Perception docs: a real entity with a handle is a candidate **iff the spatial query enumerates it**; no "is player" gate in any function read | whether the query enumerates the puppet; FOV/LOS unread (`CSLineOfSight` 0x130, `CSFightPerception` 0xA0) | X2 (live), then static on `0x17255D0` callers | `[G10]` row with `aggro=1` caused by the puppet (solo, peer9 + `StageLog=1`) |
| F8 | **Boarding together** | one seam tested (not forceable by state write); the AC4 boarding family never opened (`ActionShipBoardable` 0x24, `BoardingCondition` 0x3C, `ActionSetBoardingParams` 0xDC, `SoloBoardingParams` 0x60, `GcLNPCProcessBoardingAbstract`) | which object holds "boardable" | static: vtables in class map → ctor/slots; live X5 | entdiff toggle on the target ship when the boarding prompt appears |
| F9 | **Guard-shaped spawn on the guest** (only if F5 mirroring is not enough) | player-shaped spawn verified | different RowSelector/template | static: the `RowSelector` source for an NPC (`SceneSpawner` data) | spawned NPC has faction + AI tick (entdiff: AI component words change) |

Not planned (evidence says no, method-solid enough): substituting a ctor-built `GcLShip` (row 4), `+0x146` class hint (row 14).

## 2. Live experiments (memory differentials) — each is one short session at the keyboard

Run with the game in-world; I drive the tools from here while you hold each state ~5 s. Entity pointers come from the
same process's `[Id] ... ent=` lines.

| id | question | states (label sequence) | command shape | success |
|---|---|---|---|---|
| X1 | the per-guard **awareness/alert** field (row 7, FRAGILE) | guard `unaware, aware, unaware, aware` (step into / out of its view) | `entdiff snap --ent <guard> --deep 1 --label ...` ×4 → `entdiff diff s1..s4` | ≥1 label-consistent toggle inside an AI/perception component |
| X2 | does a guard **perceive the puppet** (F7) | peer9 walks the puppet into a guard's view, then out | `StageLog=1`; `[G10]` lines + X1's field on that guard | X1 field toggles with the puppet, player hidden |
| X3 | **glide fix works** (F2) | ghost after attach, two snaps 1 s apart; player skeleton as control | `entdiff snap --ent <ghost>` ×2 | pose words in the ghost's SkeletonComponent change; flag-off control: none |
| X4 | `shipClass` live (O9) | aboard the Jackdaw | none - read `[Health] cls=` | N = 7 (Jackdaw per `ship-class-index.md`) |
| X5 | the **boardable** state (F8) | target ship `not-boardable, boardable, not, boardable` | `entdiff snap --ent <target ship> --deep 1` ×4 | label-consistent toggle; then find its writer statically |
| X6 | HO-4 / hostility (O10) | same cell: `calm, fight, calm-after` | read `[Health]` scene + hostile per capture | hostile rises with the fight and returns, scene key constant |
| X7 | why a kill relay "cannot terminate a body" | target guard `alive, killed-by-relay` vs `alive, killed-by-player` | entdiff on the guard | the field set a real kill writes that the relay does not |

## 3. Static RE queue (headless IDA, each with METHOD/COVERED/NAMES)

1. **Perception candidate source** (F7): callers of `0x17255D0` and the query object at `this+60` in the manager step; which
   spatial structure `world->AddEntity` inserts into (does `0x30E860` insert into the perception grid?).
2. **Boarding family** (F8): vtables of the five classes above → ctor (desc+0x30) → slots that write a ship/entity field.
3. **`sub_44DB80` `this`** (F3): component vs `component+0x134`.
4. **SkeletonComponent tick registration** (F2): what `vtbl[+0x90]` does with the world (does it add to an update list?).
5. **Kill path** (F4): the writer set of a real death vs `SetLife` (feeds X7).
6. Every absence claim also checked in `AC4BFMP.exe` (RULES-RE 4).

## 4. Order of work

1. **Now, solo, no code:** X1 (awareness field), X4 (shipClass), X6 (hostility, same cell). One session, ~15 min.
2. **Code, solo:** F2 behind a flag (recipe §2) → X3. Then F7's X2 with peer9 driving the puppet.
3. **Static in parallel:** queue §3 items 1–2.
4. **2PC:** M1 (F1), then M2 (F4), then F5 round-trip — all gated on machine B (O6).
