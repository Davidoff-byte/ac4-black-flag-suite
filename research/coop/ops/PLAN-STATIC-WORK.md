# Exhaustive static-work plan (2026-11-08)

Scope: **everything that can be established from the binary, the decompiled corpus and the live
process without a second machine**, ordered so that each item has a machine-checkable deliverable.
Live-only gates are listed separately in §8 so nothing here quietly assumes a human in-game.

Rules that apply to every item (from `ops/evidence/hull-hp-oracle.md`):

- A candidate field/offset/calling-convention is **not** usable until a decompiled body or a live
  prediction test backs it. Diff output never nominates anything.
- Every direct engine call gets a `decomp/units.json` entry and a receipt; `tools/spine_gate.py` must
  stay green. The gate is not advisory: it silently ignores 9-digit address literals, so use the
  8-digit form.
- Two structures exist for classes and must not be conflated: the **census descriptor**
  (`[name][base][id][size]` in `.data`) and the **runtime class-info** (`vtbl[5]() -> +0x14 = id`,
  `+0x2C/+0x2E = u16 type range`). Mixing them produced a wrong result once already.

Effort classes: **H** ≤ 1 h · **D** ≤ 1 day · **W** ≤ 1 week.

---

## 1. Foundations — required by almost everything below

| id | question | method | deliverable / oracle | effort |
|---|---|---|---|---|
| F1 | Full **vtable → class-info → id → name** table for the image | extend `ops/tools/vt_classid.py` to enumerate every vtable (runs of code pointers in `.rdata`/`.data`) and resolve each through slot 5 | `ops/evidence/class-info-map.tsv`; oracle: the 3 known classes resolve correctly and the table round-trips (id == crc32(name)) for ≥ 95 % of rows | D |
| F2 | **Component type ranges**: which type-range values (0…25, from `sub_79B5E0()`) correspond to which component families | read `+0x2C/+0x2E` from every runtime class-info found in F1; group by range | `ops/evidence/component-type-ranges.md`; oracle: ship components' ids map to the ranges observed live | H |
| F3 | **Stable entity identity**: the id accessor used by handle containers (`HandleContainer::GetObjectID`) | decompile the accessor used at `phase1.cpp:3200-3217` and the one behind `GetShipHandle` | unit + receipt; proof that two distinct ships never collide across a respawn | H |
| F4 | **Wire model audit**: struct layout == python model | generate the field list from `netstate.h` and diff against `peer9.py`'s `_PLAYER_FIELDS`/`EntityWire` | a test that fails when either side changes; kills the class of bug where PROTO 10 sent an int into a float | H |
| F5 | **Engine-call inventory**: every call the mod makes, with a unit | already enforced; add the three new ship calls to the plan's checklist | gate green after each feature | H |
| F6 | **Archetype/asset route**: how a ship's model+class is chosen at spawn | find where `m_Duplicate` copies the source entity and where the archetype id lives | identifies what N1 must transmit | D |

## 2. Defects found during the hull-HP work

| id | defect | static target | deliverable / oracle | effort |
|---|---|---|---|---|
| D1 | **Ghost masquerades as the local ship** (minimap thrash, second "Jackdaw") | decompile the duplicate path (`m_Duplicate`) and find which fields mark an entity as *the player's vehicle*; find the minimap marker registration (`sub_7FE9A0` family, `0x1223790`) and how a duplicate avoids it | list of the exact fields/markers to clear on a ghost + a receipt each; oracle: a ghost that does not appear as the player's ship | D |
| D2 | **Setter faults on a duplicated GcLShip** (`sub_1225A10` dereferences `this+1092 → +0x58`, re-enters `sub_1220B60`) | decompile the GcLShip **constructor/factory** and the invariants `sub_1225A10` needs; decide between (a) initialise them, (b) raw write (current), (c) create a real GcLShip for the ghost | documented invariant list; if (a) is viable, a ghost that can use the setter (events + HUD fraction work) | D |
| D3 | **Puppet culled when the peer has no body** | read the receive-side validity/staleness rules (`net.cpp`) and state the intended behaviour for a ship-only peer | a written rule + the fields that decide it; fixes "hooded Edward for a split second" | H |
| D4 | **State keyed by list index** (naval list reorders; after death the same index is a different ship) | audit every use of the naval index / guard index in sync and snapshot code | a list of call sites, each either converted to object id or justified | H |
| D5 | **`ship_sync.cpp` is dead and its HP claim is disproved** | delete or move to `docs/dead/` with a note | tree no longer carries a contradicting reference implementation | H |
| D6 | **Key map drifted from the docs** | record the current bindings (F9/F10 harness, F11 ghost) in `ops/` | one table, checked against `dllmain.cpp` | H |

## 3. Naval vertical (the feature the user actually sees)

| id | question | static target | deliverable / oracle | effort |
|---|---|---|---|---|
| N1 | **Ship identity**: make the ghost wear the *peer's* ship, not a copy of the local one | from F6: find how a ship entity's archetype/model is bound; find whether a duplicate can take a different archetype, or which factory creates a ship of a given class | the exact field chain (peer sends class id → ghost spawns that class); oracle: two different ship types visible | W |
| N2 | **Ghost visibility gating** (world id / scene key) | find the accessors compared in the receive path | they are already used; record their VAs + units | H |
| N3 | **Sail state** (sail up/down, angle) | identify `SailManager` fields that matter and their setters | field list with offsets; live check that a sail change is visible | D |
| N4 | **Boarding** | decompile the boarding state machine entry and its trigger predicate | the trigger condition (hull ≤ X, distance ≤ Y, flag) quoted; decides whether boarding is synchronisable at all | W |
| N5 | **Ship destruction / despawn sync** | find the entity destroy path and how handles are invalidated (tombstones) | the tombstone rule; prevents ghosts of sunk ships lingering | D |
| N6 | **Hull HP completeness** | P3/P4 remain live-only (procedures written). **max HP (`+0xB4`) is already on the wire** as `shipMaxHP` in proto 11 (`netstate.h:141`); the remaining work is *consumption* — decoding it and driving the ghost's bar — not adding the field | consumption only: decode `shipMaxHP`, drive the ghost's bar | H |
| N7 | **Damage events instead of values** | `ShipDamageEvent` (id 2569252920, ctor 0x1213A90) is created via the class factory; find the emitter that constructs it | event fields (amount, shooter, target); a better sync primitive than polling HP | D |

## 4. Enemy / guard vertical

| id | question | static target | deliverable / oracle | effort |
|---|---|---|---|---|
| E1 | **Faction predicate calling convention** | decompile `sub_17114C0`, `sub_1711500`, `sub_1719FF0`, `sub_171A040` and the faction lookup `sub_133A4C0` | signatures + units + receipts; `HostileOnly=1` can then be trusted | H |
| E2 | **Role/kind classification** | the 10 fighter roles `1,3,5,6,15,16,17,23,25,28` came from `IsFighterRole`; confirm the enum source | role table with evidence; makes the `kind` byte explainable | D |
| E3 | **Enemy spawn parity (Phase B)** | find the entity factory that instantiates a guard from a class id (the same one the world uses) and what it needs (archetype, faction, transform) | a callable spawn path or a documented refusal; decides whether the guest can spawn host enemies | W |
| E4 | **Pose parity plumbing** | the pose compare tools exist; map the skeleton/bone index space between two bodies | a mapping that survives a different body type | D |
| E5 | **Perception of a remote body** | decompile the perception dispatch at `0x6608A0` (+0x54) and the query that decides "can I see entity X" | the exact predicate; likely the hardest gate (2PC) | W |

## 5. Combat / health of characters

| id | question | static target | deliverable / oracle | effort |
|---|---|---|---|---|
| C1 | **Guest-side damage relay is not applied** (`EF_HP` is sent, `ApplyGuards` never writes it) | find the character health **setter**: the block `0x1370C90…0x1371280` gives getters (`CSrvNPCHealth` at `0x1371140`); the neighbouring setter is unresolved | setter VA + unit + receipt; then `ApplyGuards` can call it | D |
| C2 | **Kill relay invariants** (works today) | document why it works (which function, which flag) so a refactor cannot silently break it | one page in `ops/evidence/` | H |
| C3 | **Combat state** (block/parry/aim) if the sync needs it | capture-side aliases already exist; add a static list of aliases that must be mirrored | alias table | D |

## 6. Objectives vertical

| id | question | static target | deliverable / oracle | effort |
|---|---|---|---|---|
| O1 | **Mission/objective state** (`MissionManager` singleton `dword_2AC1E8C`, accessor `0x61EDC0`) | decompile the manager: locate mission id, objective id, state, and the container they live in | struct map + offsets + receipts; this is the only route, since `OBJECTIVE_START/STOP` carry no ids | W |
| O2 | **Event timing** | map `OBJECTIVE_START/STOP` to the manager's own timestamps | a documented pairing | D |

## 7. HUD / markers

| id | question | static target | deliverable / oracle | effort |
|---|---|---|---|---|
| H1 | **Marker seam** (`MARKER_ADD/REMOVE` via `sub_7FE9A0`; `0x1223790` takes another entity's marker id) | decompile the dispatch and define a minimal "add a marker for entity X at position P" call | signature + unit + receipt | D |
| H2 | **Marker position plumbing** | the template chain `0x14DB680 → 0x14DB5A0 → 0x14D8EA0` is a positioned marker | the argument order proven from the bodies | D |
| H3 | **Ghost marker suppression** | same seam as D1: a ghost must not get a player marker | shares D1's deliverable | — |

## 8. Live-only gates (explicitly NOT static; listed so they are not assumed done)| gate | what it needs | why it cannot be static |
|---|---|---|
| P3 hull quantisation | two identical cannonball hits on one ship | it is a measurement of a live value |
| P4 floor + sink | forcing the hull to the floor | behaviour after an event |
| G6 enemy census | 60 s of live play near soldiers and civilians | counts live entities |
| G7 bind parity | 60 consecutive windows | live counters |
| G8 pose parity | 30 s capture | visual/physical state |
| G9 kill parity | 10/10 on both screens | second process/screen |
| G10 stealth | host guards reacting to the guest body | second machine |
| D-01 two-machine | a second PC | hardware |
| N1/N4 confirmation | seeing two different ships / boarding | visual |

## 9. Dependency order (do not reorder without a reason)

1. **F1, F3, F4, D3, D4, D5, D6** — cheap, unblock audits and remove the two bugs that made the tests
   untrustworthy (index keys, puppet culling).
2. **D1 (+H3)** — a ghost that stops impersonating the local ship. This is the visible defect.
3. **F6 → N1** — ship identity. Without it, a "ghost ship" is always the Jackdaw and naval co-op cannot
   look right, no matter what else is synced.
4. **D2, N3, N5, N6, N7** — hull/sail/death plumbing on top of a correct ghost.
5. **E1, E2, C1, C2, C3** — enemy correctness: faction, roles, damage application.
6. **E3, E4** — spawning and pose parity (both large).
7. **O1, O2, H1, H2** — objectives and markers.
8. **N4, E5** — boarding and stealth: the two that most likely need a second machine to even evaluate.

## 10. Definition of done per vertical

- **Naval**: two peers see each other's ship as the *correct class*, moving, with sails, and a sunk ship
  disappears on both. Hull value on the ghost is plumbing until a bar consumes it.
- **Enemy**: `HostileOnly=1` picks the right set; bind parity holds with `B+S == N`; the guest's guards
  take damage from the host's hits; a killed guard dies once on both sides.
- **Combat**: `EF_HP` applied through the real setter, with the host authoritative.
- **Objectives/HUD**: mission state readable and marker API called with proven arguments.

## 11. Artifacts this plan produces (so the next session does not re-derive)

`class-info-map.tsv` · `component-type-ranges.md` · `wire-model-test` · `ghost-identity.md` ·
`gc-lship-invariants.md` · `puppet-validity-rule.md` · `entity-id.md` · `ship-archetype-route.md` ·
`mission-manager-map.md` · `marker-api.md` · `character-health-setter.md` · the updated class census.

---

# Addendum — what the first pass missed (2026-11-08)

Honest accounting. The first version above covered the hull-HP work, the defects it exposed, and the
feature list in `FEATURE-QUEUE.md`. It **omitted entire verticals** and several process defects that
have already caused wasted work.

## 12. Missing verticals

| id | gap | why it matters | static target | effort |
|---|---|---|---|---|
| **X1** | **Input / pad** — virtual pad, own pad slot, input relay | `LegacyPadIdHook=0` is recorded as partial; without a correct pad slot the guest's puppet cannot be driven by the host's input, and co-op steering is impossible | decompile the pad enumeration + the id hook; prove which slot the puppet may own without touching the local player's | D |
| **X2** | **Character-on-ship transform space** — crew/passenger decks (`kShipPassengerDeckOffset`) | when the guest rides the host's ship, the character's transform is ship-relative; syncing world-space positions will misplace them as the ship moves. This is a whole class of "crew on the wrong deck" bug | find the parent/attach transform and the deck offset semantics; a local→world and world→local conversion | D |
| **X3** | **Selection and budget policy** — which entities are sent | the queue records `enemies=0 of ~5000` historically; a packet is 7,184 bytes, so at scale the mod must *choose*. Nothing in the plan decides that | a deterministic ranking (distance bucket, role, relevance) + a budget, with a written rule and a counter | D |
| **X4** | **Protocol versioning and compatibility** | PROTO just moved 9 → 10. Today a mismatch is a silent-ish reject; two players on different builds have no path | version handshake semantics, field deprecation rule, and what the join flow prints on mismatch | H |
| **X5** | **World / scene transition cleanup** | world travel is an M4 gate: "no crash, ghost tombstoned". Nothing static in the plan defines what happens to ghosts/puppets on a world or scene change | find the world-change/scene-change notification and the teardown obligations | D |
| **X6** | **Crash / exception policy, guard re-audit** | the D-022 crash came from the action guard; the guards are still OFF and probes swallow exceptions (`__except` everywhere), which can hide real faults in production paths | re-derive the guard trampoline contract, decide the shipping configuration, and separate "probe" try/except from "production" try/except | D |
| **X7** | **Evidence hygiene and the repo split** | a background job reported `ops/evidence/hull-hp-found.md` "does not exist" because evidence lives in the parent repo, code in `ref/AC4Coop`. And `ship-runtime-hp.md` still carries a **withdrawn** negative | one index of evidence with status (CURRENT / WITHDRAWN), and a note in `ref/` pointing at the parent `ops/` | H |
| **X8** | **Release / packaging** | the debug harness is live in the build (`ShipTest=1` in the live ini); there is no defined release profile | a release ini (harness OFF, probes OFF), README/install, version stamp, and a "what ships" checklist | D |
| **X9** | **Death-state invariant (no revive)** | G9 says "corpse settles (no revive)"; if the apply path writes health after death, guests resurrect | find the dead bit and prove the apply path refuses to write health for a dead body | H |
| **X10** | **Water height for the ghost's Z** | the ghost is driven to `g_localShipZ` — the *local* ship's water height. Two peers in different seas would float at the wrong height | find the water-height query and drive the ghost from it, or accept the approximation explicitly | H |
| **X11** | **AI behaviour and alert state** (beyond perception) | `E5` only covers "can it see me". Guards also have alert levels, search, combat entry — a host seeing the guest requires the *host's* AI to react | locate the alert-level field and its transitions; decide whether state is synced or emergent | W |
| **X12** | **Performance budget and hot paths** | this session added a 65 KB/tick watcher and a ~1 MB BSS arena; the poll loop was visibly starved at times | measure and document per-frame cost of each lane; a rule for what may run per frame vs per second | D |
| **X13** | **Entity-kind scope** | the wire carries `kind` 1 = ship, 2 = guard. Civilians, animals, corpses, loot are undefined | decide the supported set; make the apply path reject unknown kinds explicitly | H |
| **X14** | **Localisation of the ini contract** | dozens of `Coop:*` keys exist with no single reference; the live ini differs from defaults | one generated key table, checked against the code | H |

## 13. Explicit non-goals (recorded so they stop being re-proposed)

| item | reason |
|---|---|
| save/load transfer | D-006: saves are never transferred; progress syncs as events |
| ambient NPC (crowd) sync | dropped by decision: one AI vtable for every human NPC, vtables never attached |
| second game instance on one PC | retired, D-019 |
| anti-cheat / DRM interaction | out of scope and out of bounds — single-player, offline, owned copies only |
| time of day / weather sync | not required by any feature; would multiply world-state surface for no gameplay gain |
| UI/localisation | no UI is shipped |

## 14. Revised order (inserts the missing verticals)

1. F1, F3, F4, D3, D4, D5, D6, **X7**
2. **D1 (+H3)**
3. F6 → **N1**
4. D2, N3, N5, N6, N7, **X10**
5. **X3**, **X13**, **X4** — before more entities are put on the wire
6. E1, E2, C1, C2, C3, **X9**
7. **X2**, E3, E4
8. O1, O2, H1, H2
9. **X1**, **X5**, **X6**, **X11**, **X12**, **X8**
10. N4, E5 (need a second machine to evaluate)

## 15. What "exhaustive" still cannot cover

Two things are unknowable from here and are not omissions, just boundaries:

- **Whether a design is fun or readable on screen.** No binary answers that.
- **How the engine behaves under two real peers.** Everything above is derived from one static image and
  one live process; D-01 is still the only way to close that class of question.

---

# Addendum 2 — transport, lifetime and the coverage matrix (2026-11-08)

The second pass found things the first two missed because they are *cross-cutting* rather than
feature-shaped. Several are crash- or loss-class problems, not polish.

| id | gap | why it matters | static target | effort |
|---|---|---|---|---|
| **X15** | **MTU / fragmentation** | `sizeof(EntityPacket) = 6672` bytes (7184 was the proto <=10 struct). A standard 1500-byte MTU means **the datagram is IP-fragmented into ~5 fragments**, and losing any one loses the whole packet. Nothing in the code or plan acknowledges this | compute the real path MTU, then either chunk the packet at the application layer or measure loss with `peer9.py --loss` and record the result | D |
| **X16** | **Held-pointer lifetime** | the mod keeps raw pointers across frames (`g_ghostShip`, `g_shipSyncEnt`, `g_ghostShip` cleared only inside an exception handler). The engine can destroy an entity at any time — after a sink, a world change, or a streamed-out cell | adopt handle-based references for anything held across frames (resolve by object id each use), using F3's accessor | D |
| **X17** | **Authority model** | who owns what is implicit: host-authoritative damage, guest-authoritative own transform. Unwritten, it will be violated by the next feature | a written ownership table with the enforcement point for each field | H |
| **X18** | **Incoming validation** | the synthetic peer sent `pos=(0,0,0)` and the mod accepted it; NaN/absurd values are only rejected in the HP writer, not globally | a validation table: per field range, id plausibility, record-count cap, and the reject counters | D |
| **X19** | **Interpolation / smoothing policy** | the ghost is *snapped* to the peer's transform every frame (`SetGlobalMatrixInternal`). At 20 Hz with jitter that is visible stutter | decide snap vs interpolate, with the clock model; parameters in the ini | D |
| **X20** | **Clock / ordering** | sequence numbers exist, but there is no shared clock; two peers cannot reason about "when" | a documented clock (send-tick + local estimate) or an explicit decision that none is needed | H |
| **X21** | **Observability / health line** | diagnosing a broken session currently means reading six probe formats. There is no single line that says what each lane is doing and *why it rejected* | one `[Health]` line per 10 s: peers, bind, lanes, counters, last reject reason | H |
| **X22** | **Build stamp at runtime** | builds are identified by SHA in `dist/`, but a log does not state which build is running | log `build_info.h` at startup (it already exists) | H |
| **X23** | **Scenario catalogue** | verification depends on remembering what to try in-game | a numbered scenario list (sail→broadside→sink→respawn→board) with the log lines each should produce | H |
| **X24** | **Rollback and save safety** | the harness can sink quest ships; the mod can leave a ghost behind | a rollback procedure (previous ASI + ini kept in `dist/builds`) and an explicit "back up the save first" step in the release notes | H |

## 16. Coverage matrix — how to know the plan is not missing a cell

Every subsystem × concern. A blank cell is a known gap; a filled cell names the target that covers it.
This is the self-check: if a new subsystem appears, it gets a row, and every cell must be answered.

| subsystem | identity | authority | transport | lifetime | observability | failure | release |
|---|---|---|---|---|---|---|---|
| local player | F3 | — | — | — | X21 | X6 | X8 |
| peer player / puppet | F3, D3 | X17 | X15, X19 | X16 | X21 | X6 | — |
| ships (own) | N1, F6 | X17 | X15, N3 | X16, N5 | X21 | X6 | — |
| ships (ghost) | N1, D1 | X17 | X15, N6, N7 | X16, N5 | X21 | X10 | X8 |
| guards / enemies | F3, E1, E2 | X17 | X3, X15 | X16, X9 | X21 | X13 | — |
| health (chars) | C1 | X17, C2 | X18 | X16 | X21 | X9 | — |
| health (ships) | N6, D2 | X17 | X15, X18 | X16 | X21 | X10 | — |
| boarding | N4 | X17 | TBD | X16 | X21 | — | — |
| objectives | O1 | X17 | X15 | — | X21 | X6 | — |
| HUD / markers | H1, H2, D1 | — | — | — | X21 | X6 | X8 |
| input / pad | X1 | X17 | — | — | X21 | X6 | — |
| world / scene | X5 | — | — | X5 | X21 | X6 | — |
| protocol itself | X4 | — | X15, X18, X20 | — | X21 | X6 | X8 |
| process / build | X7, X22 | — | — | — | X21 | X6 | X8, X24 |

## 17. What is still genuinely unresolved after three passes

Not omissions — open questions that only evidence can close. Listing them prevents a future session
from mistaking "not in the plan" for "not a problem":

- whether `EntityPacket` at **6,672** bytes (7,184 was the proto ≤10 struct) survives real play (X15) — measurable offline with `--loss`;
- whether a duplicated ship can ever take the health setter (D2), or must stay a raw write;
- whether boarding is synchronisable at all (N4);
- whether a guest body can be perceived by host AI (E5/G10) — almost certainly a 2PC question;
- whether ship identity (N1) can be expressed without a full archetype re-instantiation.

Recorded in `ops/PLAN-STATIC-WORK.md`, commit `a3c5c12` + this addendum.

---

# 18. Correction (2026-11-08, user directive): every item is statically attackable

The hull-HP hunt proved the pattern: the *identification* was entirely static (slot scan → class
resolution → getter disassembly), and the live probe only confirmed what the binary already said. The
§8 list is reclassified. "Blocked on live" was a habit, not a fact.

| former §8 item | static route that closes it | output |
|---|---|---|
| **P3** damage quantisation | find the **callers of the health setter** and the code computing `new = current − dmg`; decompile the damage formula (weapon/ammo/range terms). A derived formula predicts the delta exactly — stronger than measuring two shots | `damage-formula.md` |
| **P4** floor + sink | follow `dword_4DEAD5C`: find the handler/subscribers and the sinking state-machine entry; identify the floor and the transition | `sink-sequence.md` |
| **G6** enemy census | the classifier is code: faction predicate + role set + distance test. Prove which entities satisfy it and emit the exact predicate | `enemy-classifier.md` |
| **G7** bind parity | the bind algorithm is code: prove `bound + spawned + unmatched == sent` from the loop itself | `bind-invariant.md` |
| **G8** pose parity | compare the two skeleton index spaces statically; the mapping is data | `skeleton-map.md` |
| **G9** kill parity | dead bit + kill path + corpse flag | `death-invariant.md` (= X9) |
| **G10** perception | decompile the dispatch at `0x6608A0+0x54` and the predicate; "can AI see entity X" is answered by the predicate | `perception-predicate.md` |
| **N1 / N4** | field identification (archetype binding, boarding trigger) — §3 already treats them as such | `ship-archetype-route.md`, `boarding-trigger.md` |

What genuinely remains environmental: **D-01 (two physical machines)** is not an identification problem —
the protocol is provable statically, and the two-machine run merely *confirms* transport across hosts.
Nothing else depends on hardware. New rule when a question looks live-only: find the code that decides
it, not a human to watch it.



