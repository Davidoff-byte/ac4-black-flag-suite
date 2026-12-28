# Evidence index — `ops/evidence/`

Built 2026-11-08; row set rebuilt 2026-11-08 so that it is 1:1 with the directory. One row per
**top-level file** in `ops/evidence/` (133 files: 106 `.md`, 14 `.txt`, 5 `.json`, 3 `.tsv`, 2 `.log`,
2 `.log.err`, 1 `.py`), plus the eight subdirectories listed at the end. The previous version stopped
at 102 rows and had no row for any post-v1 file. Rebuilt a third time the same day, after `PLAN-CLOSURE-v3.md` and the round-2 review — see **Scope of this index** below.

**Read this before citing any file below.** This session produced files that *supersede*,
*contradict* or *withdraw* earlier ones, and a future reader who opens the wrong one gets a
claim the project has already retracted.

Status legend:

| status | meaning | what a reader should do |
|---|---|---|
| **CURRENT** | claim still stands; may still contain internal corrections (stated in notes) | safe to cite, read the notes |
| **SUPERSEDED** | a later file replaced its verdict/route; the old one is kept for facts that are still true | cite the successor, not this |
| **WITHDRAWN** | its central claim was disproved | do not cite the claim; history only |
| **HISTORICAL** | run log, raw dump, scan output, dated test record | usable as data/measurement, not as a verdict |

**Counts:** CURRENT 103 · SUPERSEDED 6 · WITHDRAWN 1 · HISTORICAL 23 — 133 rows, 133 files on disk, 0 duplicates.
**Separate population (not in those counts):** `ops/` top-level documents tabled further down - **11 rows, all CURRENT**, of 51 files in `ops/`; documents, not evidence.

**Two traps this index exists to close**

1. `ship-runtime-hp.md` carries a "useful negative" (no `ActionShipHealth` / `SinkingTemplate` /
   `ShipHealthCondition` / `NavalHealthBarComponent` / `ShipDamageEvent`) that **class-census.md
   withdrew**. The scan search was for class ids as *code immediates*; ids are materialised in
   `.data` class descriptors at load time and referenced through the class registry, so searching
   code for an id can never find a class. Every "zero occurrences" negative of that shape is a
   corpus statement, not an existence statement.
2. Evidence lives in the **parent repo** (`projects/assassins-creed/bf-coop/ops/evidence/`) while
   most of the code lives in `ref/AC4Coop/`. A worker that cds into `ref/AC4Coop` and looks for
   `ops/evidence/hull-hp-found.md` will report "does not exist" — it does, one level up. See
   `ref/AC4Coop/EVIDENCE-POINTER.md`.

---

## Index

| file | topic | status | superseded-by / notes |
|---|---|---|---|
| `_fx.txt` | raw scan dump, 50 KB | HISTORICAL | raw output, no verdict |
| `_fxb4.txt` | raw scan dump, `+0xB4` region | HISTORICAL | backs `hull-hp-found.md` (`max` at `+0xB4`) |
| `_fxd0.txt` | raw scan dump, `+0xD0` region | HISTORICAL | backs `hull-hp-found.md` (`current` at `+0xD0`) |
| `_getter.txt` | `vt_getter_scan.py` output | HISTORICAL | the scan output behind `hull-hp-found.md` |
| `_map.txt` | raw scan dump (map/descriptor) | HISTORICAL | raw output, no verdict |
| `_mdr.txt` | raw dump, 219 KB | HISTORICAL | raw output, no verdict |
| `_mtu_probe.py` | MTU/fragmentation probe script | CURRENT | instrument for `mtu-fragmentation.md` |
| `_rare.txt` | raw scan dump, 445 KB | HISTORICAL | raw output, no verdict |
| `_rare3.txt` | raw scan dump, 477 KB | HISTORICAL | raw output, no verdict |
| `_win.txt` | raw scan dump, 29 KB | HISTORICAL | raw output, no verdict |
| `_win2.txt` | raw scan dump, 14 KB | HISTORICAL | raw output, no verdict |
| `_xdiff.txt` | diff dump, 47 KB | HISTORICAL | raw output, no verdict |
| `ai-alert-state.md` | guard AI alert/search state, syncability | CURRENT | — |
| `authority-model.md` | X17 authority model (decision doc) | CURRENT | — |
| `boarding-trigger.md` | boarding trigger (N4) | CURRENT | — |
| `c2-implementation-spec.md` | C2 death ownership with two classes (+ the `applied=0` latch defect) | CURRENT | **design only, no code changed** - "Status: **design only. No code changed.** Implementation-ready patch plan". Rejects both "`es.dead` is the only authority" and its mirror image: two disjoint death classes, one owner each, shared `ALIVE -> CLAIMED -> DEAD` machine, promote corpse-class death to a terminal datagram when it leaves the capture set |
| `character-health-setter.md` | health setter + death invariant (C1/X9) | CURRENT | — |
| `chunk-reassembly-m1.md` | M1 — entity-chunk reassembler resets on an OLDER seq | CURRENT | in-body "Status: **CURRENT evidence**. Verdict: **M1 CONFIRMED**"; no supersession stated in the file |
| `class-census.md` | class census from engine descriptors; **withdraws a negative** | CURRENT | authoritative for class existence; its §"Correction to the record" is what kills `ship-runtime-hp.md`'s negative |
| `class-descriptor-sizes.md` | class name → id → object size | CURRENT | — |
| `class-hint.md` | is the ship's sub-entity count a usable class hint? (static verdict) | CURRENT | verdict in one line: the `u16` at `+0x146` is the generic `EntityGroup` child-array count, **not** a class hint |
| `class-info-map.json` | class id → name map (data) | CURRENT | data input to `class-census.md`, `naval-invisible-flag.md` |
| `class-info-map.tsv` | class id → name map (TSV) | CURRENT | same data, tabular |
| `component-type-ranges.md` | component type ranges (F2) | CURRENT | **self-corrected**: §8 note fixes the earlier prologue (`A1 <global>; C3`) |
| `consistency-audit.md` | consistency audit — same fact, two documents, two numbers | CURRENT | cross-file audit against `STATUS-TRUTH.md`, `PLAN-CLOSURE.md`, `PROTOCOL-LEDGER.md`, `SCENARIOS.md`; records one claim raised then withdrawn after re-checking, kept so it is not re-raised |
| `crc-name-oracle.md` | every class id is `zlib.crc32(class_name)` | CURRENT | the oracle that made `class-census.md` possible |
| `culling-flag-writer.md` | entity culling-flag path - writer / per-frame status (F1 follow-up) | CURRENT | verdict **NOT USABLE via culling**: no mod-addressable field found, the five names are graph node labels (only `sub_5853B0`/`sub_5863D0` mention them), output is per-frame state; **closes the one open lead** left in `entity-hide-seams.md` (8) |
| `damage-formula.md` | hull damage formula + sink sequence (P3/P4 static) | CURRENT | **self-corrected**: `*(this+1392)+0x32C` receives an hp/max ratio, not an absolute |
| `dead-flag-repetition.md` | is `EF_DEAD` repeated per snapshot? | CURRENT | settles U-new-2 raised in `dead-flag-truth.md` |
| `dead-flag-truth.md` | does dead cross the wire with `dead=1`? | CURRENT | — |
| `deck-placement.md` | deck placement — the `GameplayPosition` family (plan item **X2**, last piece) | CURRENT | no in-body status line in its first 40 lines; carries the same X2 label as `on-ship-transforms.md` and `entity-child-list.md` |
| `double-base-add.md` | double base-add at `phase1.cpp:7833/7838` | CURRENT | **self-corrected**: §0 fixes the dispatch's site (they are in `TryShipProbe`, not `ConstructGhostBody`); verdict "safe to apply — no" stands with address + convention + args all wrong |
| `enemy-spawn-parity.md` | Enemy sync Phase B: can guest spawn host guards? | CURRENT | its `EntityBuilderInstantiate` **unit name** is refuted by `units-integrity.md` §1 (and in-body §0) — the behaviour verdict is unaffected |
| `entity-child-list.md` | is a human on a ship a CHILD of that ship? (`entity+0xDB`) - plan item X2 | CURRENT | **NO, and the question as posed is malformed**: `entity+0xDB` is a read-only cache triple over the ship's *components*, not a child list; the real hierarchy (`Hierarchy`/`GetFatherEntity`) route is **UNPROVEN, no code found** that does it - world-space is therefore the correct primary payload |
| `entity-hide-seams.md` | entity hide seams - can one ship be made to stop drawing? (F1) | CURRENT | "**Result in one line: no usable hide seam was found. F1 stands as mitigation-only.**"; candidate names (`SetEnabled`, scene-node attach/detach, dither) absent, no render component in the live census; the one unexhausted lead (2, culling family) is now run to a verdict in `culling-flag-writer.md` |
| `entity-id.md` | entity identity (F3) + held-pointer audit (X16) | CURRENT | — |
| `faction-accessor.md` | faction property access (index 1/2) | CURRENT | its "NOT FOUND, 4 candidates disproved" is a corpus negative — read with the caveat in the header above |
| `faction-and-roles.md` | faction predicates, relation array, fighter-role enum | CURRENT | — |
| `faction-hostility.md` | `"FACTION"` → is X hostile to Y (PC side) | CURRENT | — |
| `gc-lship-construction.md` | can a real `GcLShip` drive the ghost's health? | CURRENT | — |
| `ghost-gating-maxhp-and-calls.md` | N2+N6+F5: gating, max HP on wire, call inventory | CURRENT | — |
| `ghost-gclship-substitution.md` | give the ghost a constructed + bound `GcLShip`? | CURRENT | — |
| `ghost-identity.md` | what makes an entity "the player's ship" (D1) | SUPERSEDED | **by `ghost-identity-by-proxy.md`** for the fix route: this file's own identity route (rebuild the marker state) was abandoned for "duplicate a different, already-present ship". Still valid for its §0 correction (`sub_7FE9A0` = `SendEvent`, not marker dispatch) and the identity analysis |
| `ghost-identity-by-proxy.md` | duplicate a *different* present ship | CURRENT | the live route; supersedes `ghost-identity.md` for the fix |
| `ghost-identity-implementation.md` | implementation spec for the by-proxy route | CURRENT | implements `ghost-identity-by-proxy.md` |
| `ghost-liveness-r4.md` | ghost liveness **R4** (minted-id registry coverage): **REFUTED** | CURRENT | the file's own verdict stands: R4 is not real, a minted id (`hi == 0`) *is* registered. Its §6 one-paragraph hazard note is **superseded by `resolver-shortcircuit.md`** |
| `ghost-vanish-diagnosis.md` | ghost ship "spawns and then disappears" — mechanism table, log signatures, decision tree | CURRENT | diagnosis/reference doc; the "status vocabulary" table inside it is its own, not this index's legend |
| `guard-and-exception-policy.md` | guard trampoline contract + exception policy (X6) | CURRENT | — |
| `guard-return-analysis.md` | guard return path, `sub_679220` | CURRENT | — |
| `health-service-crcs.md` | 13 health-service getters at `0x1370C90..0x1371280` | CURRENT | **partly corrected** by `ship-health-crc.md` §6 (offset correction) — read both |
| `hostileonly-defect.md` | `HostileOnly` never marks an enemy - defect report (A28) | CURRENT | *(249133b: the field named here was retired; the live fields are `hostile=`/`unknown=`.)* **OPEN-DEFECT, fix not landed**: (1) gate defaults **0** and is not printed in the `[Sync] scope` line; (2) predicate `0x1719FF0` asks "is the entity's OWNER an enemy of the entity's faction" - the inverted question, 0 for ordinary NPCs; (3) `enemies=` is `weapon || guardIcon`, two ids the source declares dead. Explicitly **no argument-order and no calling-convention bug**, and `sent == candidates` is **not** a post-filter bypass |
| `hostileonly-fix-spec.md` | `HostileOnly` (A28) — implementation-ready patch spec | CURRENT | **the plan, not the fix** — "authorises no code change by itself"; implements the defect in `hostileonly-defect.md`. `HostileOnly` stays OPEN-DEFECT until built and probed |
| `hostility-abi.md` | hostility/ally predicate ABI | CURRENT | — |
| `hud-marker-seam.md` | HUD/marker seam for the peer | CURRENT | — |
| `hull-hp-found.md` | **the hull field, found**: `GcLShip+0xD0` current, `+0xB4` max | CURRENT | the answer to the question `ship-hull-hp.md` left at CANDIDATES-ONLY; also supersedes `ship-runtime-hp.md` |
| `hull-hp-oracle.md` | hull-HP oracle, defined before the search | CURRENT | the discipline doc; **explicitly withdraws** the earlier `*(ship+0x5C)+0x84` diffs as evidence |
| `id-width-audit.md` | object-id width audit — every holder, every comparison | CURRENT | in-body "Verdict: SAFE = 25, RISK = 6, BROKEN = 0" |
| `interpolation-and-clock.md` | X19 interpolation + X20 clock | CURRENT | **corrected an earlier assumption**: interpolation *is* implemented (32-entry ring, 100 ms delay) but wired to the puppet only — the ghost ship bypasses it and snaps |
| `kill-relay-and-combat-aliases.md` | kill relay invariants + combat aliases (C2/C3) | CURRENT | — |
| `ledger-claim-verification.md` | proto lane and kind handling - claims A/B and Q4 | CURRENT | **A FALSE** (`protoVer` is checked on both lanes, with its own counter and log line, and it gates the store); **B LOUD, not silent** (decoder `DEC_KIND` reject + named log + counter - the stated mechanism is wrong, the consequence is right); **Q4 NO** - a byte-identical layout cannot distinguish `kind==3` terminal kill from claim. Provenance note: HEAD moved mid-verification, final reads at `172a078` |
| `log-provenance.md` | build stamps and the `sent=` defect | CURRENT | classifies captures into CURRENT-BUILD (5, every `[Sync] scope` shows `sent=0` as the source predicts), pre-`7614bb7` (4, provable by format alone: no `inRadius=`/`SyncMaxEntities=`) and UNKNOWN (3, stamps contradicted by cap violations); (6) re-checks every claim in `verdicts-from-logs.md` - all **SAFE** except the 723-entity figure (2), **AT RISK** because `17924` is UNKNOWN |
| `marker-api.md` | marker API minimal surface (H1/H2) | CURRENT | §0 corrects its own leads |
| `memdiff-25364.txt` | raw memory diff, 11 MB | HISTORICAL | this class of diff produced the disproved `*(ship+0x5C)+0x84`; `hull-hp-oracle.md` withdraws such diffs as evidence |
| `mission-manager-map.md` | MissionManager objective state (O1/O2) | CURRENT | — |
| `mtu-fragmentation.md` | X15 MTU / IP fragmentation risk | CURRENT | — |
| `naval-bar-percent-source.md` | where the naval bar percentage comes from | CURRENT | independent route; consistent with `hull-hp-found.md` |
| `naval-healthbar.md` | `NavalHealthBarComponent` runtime read path | CURRENT | — |
| `naval-invisible-flag.md` | `obj+0x54C` — is it a render-hide seam? | CURRENT | claim is a **negative** ("0 readers in the corpus") → the seam is unusable *as far as this tree shows*; same epistemic shape as the withdrawn negative, treat as corpus-scoped, not existence-scoped |
| `naval-insert-path.md` | naval ship list INSERTION path | CURRENT | the positive counterpart to `ship-archetype-route.md`; supersedes its spawn/insertion verdict |
| `null-join-scan.json` | null-join scan output | HISTORICAL | raw scan |
| `objective-event-payload.md` | OBJECTIVE_START/STOP payload decode | CURRENT | — |
| `objective-identity.md` | objective identity, pointers → comparable id (O3) | CURRENT | — |
| `objectives-source.md` | can objective progress be replicated? | CURRENT | — |
| `on-ship-transforms.md` | character-on-ship transforms - what the engine actually does (plan item X2) | CURRENT | the father->child **transform push exists** (`Entity::SetGlobalMatrixInternal`, `sub_528200` @ `0x528200`, size 139); whether a *walking human* is registered as a child of the ship is **UNPROVEN** - "must not be assumed" - and needs one live probe (7). Passenger path stays ship-relative-by-construction until then |
| `pad-and-input.md` | X1 pad enumeration, driving a second body | CURRENT | — |
| `PARSER-SELFTEST.md` | `gate_parse.py` offline selftest | CURRENT | test record; also records that `[Net] up: bound:<p>` does not exist in any log on disk |
| `perception-candidate-loop.md` | who supplies `B` to the gates (E5 follow-up) | CURRENT | builds on `perception-predicate.md` |
| `perception-manager-step.md` | what drives `0x174AF70`, what `0x17255D0` writes | CURRENT | three corrections to its dispatch premise (in-body §headline) |
| `perception-predicate.md` | what decides "A can perceive B" (E5) | CURRENT | the located predicate chain; supersedes `perception-route.md`'s open question |
| `perception-route.md` | can a mod puppet be registered so guards perceive it? | SUPERSEDED | **by `perception-predicate.md` + `perception-manager-step.md`**: this file's verdict was INCONCLUSIVE with the perception path "not located". Still valid for its refutation of the `Universe` observer route (`0x66F630` = entity tick registry, not perception) and its §1 corrections |
| `perf-budget.md` | performance budget + authority model | CURRENT | — |
| `ps3_class_index.txt` | PS3 class index dump | HISTORICAL | input to `PLAN-PS3.md` |
| `ps3_enums_focus.txt` | PS3 enum dump, 1.6 MB | HISTORICAL | input to `PLAN-PS3.md` |
| `ps3_p1_map.tsv` | PS3 P1 function map | HISTORICAL | input to `PS3-P1-ORACLE.md` |
| `ps3_p1_targets.tsv` | PS3 P1 target list | HISTORICAL | input to `PS3-P1-ORACLE.md` |
| `proxy-review-f5ec107.md` | adversarial review — GhostProxy (commit `f5ec107`) | CURRENT | review only: no build, no live run, no code change; re-uses vtable/hull facts from `hull-hp-found.md` |
| `proxy-source-fix-spec.md` | proxy source set — implementation-ready patch plan (M1–M4, m1) | CURRENT | in-body "spec for a later code job": no code changed, no IDA session opened. Related to `proxy-review-f5ec107.md` by name only in this pass (link not diffed) |
| `puppet-validity-and-keys.md` | puppet validity, index-keyed state, live key map (D3/D4/D6) | CURRENT | — |
| `README.md` | what a gate needs on disk | CURRENT | meta, not evidence |
| `resolver-shortcircuit.md` | resolver short-circuit `sub_A1E8D0` / `0x00A1F160`: **structurally real, not normally triggered** | CURRENT | in-body: it "supersedes the one-paragraph hazard note in `ghost-liveness-r4.md` §6" |
| `sail-angle-billow.md` | sail angle & billow — `SailManager` (N3) | CURRENT | in-body status: angle = y, found as a *computed, unstored* quantity under two different normalisations |
| `sail-state.md` | `SailManager` sail state a ghost needs | CURRENT | — |
| `sail-sync-spec.md` | N3 — sail sync: implementation-ready spec | CURRENT | **design only, no code changed by this document**; the spec sibling of the `SailManager` facts in `sail-state.md` / `sail-angle-billow.md` (link not diffed in this pass) |
| `scope-line-semantics.md` | what `[Sync] scope ... sent=` actually prints | CURRENT | in-body "**SETTLED from source.** **Our reading of `sent=` was wrong**" — it corrects the earlier reading of that field; which earlier file carried it is not named in the opening lines and was not diffed in this pass |
| `scripted-spawner.md` | the scripted spawner - can a mod create a character body through it? | CURRENT | verdict **NOT VIABLE as stated** ("drive the spawner's virtual spawn method"): the "constructors" in the tree are destructors, deserialize only reads a source record, clone allocates another `SceneSpawner`, and nothing registers an entity. (3.3) also **corrects `enemy-spawn-parity.md` (2.2)** - that descriptor *is* code-reachable, for this class |
| `selection-budget.md` | X3 entity selection + packet budget | CURRENT | — |
| `selection-policy-spec.md` | deterministic selection with a real budget (X3 follow-on) | CURRENT | — |
| `session-diff-review.md` | session diff review | CURRENT | topic from its heading only; the body's `## Verdict` content was **not** diffed in this pass |
| `ship-archetype-route.md` | can a ghost wear the peer's hull? (F6/N1) | SUPERSEDED | **by `ship-spawn-path.md` §4 + `naval-insert-path.md`** for the verdict: `0x1045D00` is the switch jump table of `sub_1045CD0`, **not** a 9-byte-stride metadata array, so there is no archetype table to index; "no class argument on `0x503600`" and the SHIPTYPE-is-output facts stand and are still cited |
| `ship-class-index.md` | ship class index — does a runtime-readable class exist? | CURRENT | in-body status **partial**: the class *mapper* is fully identified and quoted, whether the entity reaches it is open. Negative: no `off_268FD10`, no `aJackdaw` pointer, no code indexing that array |
| `ship-components-live.md` | a live ship's 23 components, named | CURRENT | measured replacement for the disproved `*(ship+0x5C)+0x84` |
| `ship-despawn-and-damage-event.md` | ship despawn/tombstone + `ShipDamageEvent` (N5/N7) | CURRENT | — |
| `ship-ghost-hp.md` | what the synthetic-peer test established about ghost hull HP | HISTORICAL | dated test record; the field itself is now known statically (`hull-hp-found.md`) |
| `ship-health-condition.md` | `ShipHealthCondition` read chain to hull health | CURRENT | the consumer that led to `hull-hp-found.md` |
| `ship-health-crc.md` | which health-service CRC is ship hull health? | CURRENT | §6 corrects offsets in `health-service-crcs.md` |
| `ship-health-object.md` | what `sub_1038330(entity,0)` returns | CURRENT | — |
| `ship-health-selector.md` | what class does `sub_1038330(entity,0)` return? | CURRENT | §"UNPROVEN/corrections" fixes the "component array is sorted by crc" assumption |
| `ship-health-write-site.md` | `GcLNavalHealth` vs `CSDamage`: where does hull HP live? | CURRENT | — |
| `ship-hull-hp.md` | ship hull HP report, **CANDIDATES-ONLY** | SUPERSEDED | **by `hull-hp-found.md`**: this report explicitly leaves the field unverified ("not replaced by any verified offset here"); the field is now `GcLShip+0xD0`/`+0xB4`. Still the best write-up of the *service-lookup mechanism* and the probe list |
| `ship-max-upgrades.md` | is `GcLShip+0xB4` (max hull) a class constant or per-instance? | CURRENT | verdict: **per-instance, not a class constant** (the ctor writes it) — consistent with `+0xB4` as the max field in `hull-hp-found.md` |
| `ship-runtime-hp.md` | ship runtime hull HP from the decompiled corpus | WITHDRAWN | **by `class-census.md` + `hull-hp-found.md`**: its "useful negative" (no `ActionShipHealth`/`ActionSink`/`SinkingTemplate`/`ShipDamageEvent`/`ShipHealthCondition`/`NavalHealthBarComponent` as an id *anywhere*) is wrong — those classes exist and have descriptors; the scan only showed their ids never appear as code immediates, which is a property of the engine, not of the classes. Its `+0x68/+0x74` figure and the `CSDamage` registration fact remain readable as history |
| `ship-spawn-path.md` | ship spawn path + owner of the property bag | CURRENT | supersedes `ship-archetype-route.md` §3; SHIPTYPE is an output string |
| `ship-test-harness.md` | ship-test harness (F9/F10) | CURRENT | infra description |
| `ship-type-entity-field.md` | shipType from the entity: `(u32 @ entity+0x9C >> 9) & 0x3F` — owned by the entity or by a component? | CURRENT | no in-body status line in its first 40 lines; topic from the heading |
| `ship-type-object.md` | shipType (`0x3C8`) — which object carries it, and can the mod reach it? | CURRENT | no in-body status line in its first 40 lines; topic from the heading |
| `ship-type-raiser.md` | the naval-event raiser — where `shipType`/`aiType` enter the payload | CURRENT | in-body status: raiser identified and quoted, its caller traced, the `shipType` load located as an int |
| `sig_map.json` | signature map v1 | SUPERSEDED | **by `sig_map_v3.json`** (version series; contents not diffed in this pass) |
| `sig_map_v2.json` | signature map v2 | SUPERSEDED | **by `sig_map_v3.json`** (version series; contents not diffed in this pass) |
| `sig_map_v3.json` | signature map v3 | CURRENT | latest of the series |
| `skeleton-map.md` | skeleton/bone-index stability (E4) | CURRENT | — |
| `solo-comps.log` | live solo run log, 2 MB | HISTORICAL | measurement log |
| `solo-comps.log.err` | empty stderr | HISTORICAL | 0 bytes by design; note `units-integrity.md` §4 warns a 0-byte evidence file hashes into a receipt silently |
| `solo-puppet-position.log` | live puppet-position log, 1.2 MB | HISTORICAL | measurement log |
| `solo-puppet-position.log.err` | empty stderr | HISTORICAL | 0 bytes, same warning |
| `spawn-params-lead.md` | the `Spawn*Params` blobs - is there a character-spawn API behind them? | CURRENT | verdict **params are data only; this route is closed**: all vtable-install sites are destructors sharing one teardown, deserialize reads a source record, clone copies itself, the two NPC-only slots do refcounted list bookkeeping. Follows up the two leads named in `scripted-spawner.md` (8) |
| `stealth-feasibility.md` | what co-op stealth would require | CURRENT | — |
| `T2-net-bounds-2026-10-30.md` | SEAT NET evidence, dated run | HISTORICAL | dated run record |
| `units-integrity.md` | `units.json` integrity audit, sizes vs headers | CURRENT | **the refutation of the `EntityBuilderInstantiate` name** (§1): unit `00527BA0` is 117 bytes, not 464 |
| `verdicts-from-logs.md` | verdicts recovered from captured run logs | CURRENT | recovers verdict sentences for 4 of the 5 claims demoted to `STATUS-TRUTH.md` (6): C14 bind `sent=12 bound=12 unmatched=0` on `8d4d3d0`, UDP `rx=4150 pkt` on `26972`, etc. Carries its own caveats (the bind run had no peer). One figure - 723 entities "same under load" (2) - is **AT RISK** per `log-provenance.md` (6) |
| `verify-00C4F2A0.md` | is `0x00C4F2A0` a real function entry? | CURRENT | — |
| `water-height.md` | X10 water height for the ghost's Z | SUPERSEDED 2026-11-28 (its "NOT FOUND" is wrong: the query is `sub_9556B0`, helper `sub_1C4FDB0`) | `ref/AC4Coop-sail/docs/evidence/ship-local-water-2026-11-28.md`, `ops/JOURNAL-2026-11-28.md` |
| `wire-audit.md` | F4/X18/X4/X13 wire audit | CURRENT | — |
| `world-transitions.md` | X5 world/scene transitions | CURRENT | — |

---


## Subdirectories in `ops/evidence/` (not rows)

The table above is one row per *file*. These eight directories also exist and contain run copies,
PS3 dumps and probe scratch; they are listed here so "every file has a row" cannot be misread as
"every path". Contents enumerated from disk, not from memory.

| directory | files | contents (first entries) |
|---|---|---|
| DOC-2026-10-29/ | 2 | STATUS.pre-regeneration.md, report.md |
| E0-B/ | 6 | README.md, e0b.pid, next-run.err, next-run.log, waiting.err, waiting.log |
| IDB-2026-10-29/ | 1 | names.md |
| RUN-2026-10-29-frozen/ | 1 | phase1_log_27376_head+tail.txt |
| RUN-2026-10-29-identity/ | 3 | AC4Coop_action_guard_24456.log, AC4Coop_deref_guard_24456.log, phase1_log_24456.txt |
| RUN-2026-10-29-killworks/ | 2 | AC4Coop_deref_guard_12372.log, phase1_log_12372.txt |
| RUN-2026-10-29-validate/ | 5 | AC4Coop_action_guard_26160.log, AC4Coop_build_26160.log, AC4Coop_deref_guard_26160.log, RUN.md, phase1_log_26160.txt |
| ps3_structs/ | 3 | Entity.txt, index.tsv, index_funcs.tsv |

## Plan-closure reconciliation (`PLAN-CLOSURE.md` v2: X7, X14)

That file cites this index as the closure evidence for two items, and both citations were failing
when this index was last written. Current state:

- **X7 - "evidence hygiene + repo split", CLOSED-CODE, *recorded as regressed*.** The regression the
  plan describes is this exact file: "It has **no row for any of the eight post-v1 files**"
  (`spawn-params-lead`, `scripted-spawner`, `entity-child-list`, `culling-flag-writer`,
  `hostileonly-defect`, `on-ship-transforms`, `verdicts-from-logs`, `log-provenance`). **Closed by this
  rebuild**: all eight have rows. Three further files the plan does not name - `c2-implementation-spec.md`,
  `entity-hide-seams.md`, `ledger-claim-verification.md` - were also missing and now have rows. The
  index-side closure condition (rows plus recomputed status counts) holds; whether X7 itself reads
  CLOSED is the plan's call, not this file's.
- **X14 - "ini key contract table", CLOSED-EVIDENCE, incomplete for `HostileOnly`.** This index does not
  overstate it, and must not be read as doing so: `ops/INI-KEYS.md` is **not** complete for that key.
  Per `hostileonly-defect.md` (0) and the plan's A28, `HostileOnly` defaults to 0 and is *not printed in
  the `[Sync] scope` line at all*, and it is absent from the printed contract. `HostileOnly` stays
  **OPEN-DEFECT** and may not be cited as a working filter.
- **Known stale prose elsewhere (left untouched: this pass edits the index only).** `PLAN-CLOSURE.md`
  still asserts the X7 regression in prose (the "EVIDENCE-INDEX.md is stale" cross-cutting note, the X7
  closure row, and open item 2 of the v2 table) and still states that `log-provenance.md` is "absent from
  `ops/evidence/`" - the file exists (18 076 B) and has a row above. Read this section, not the plan's
  prose, as the current index state.

## Scope of this index (third pass, 2026-11-08) — what is and is not 1:1

The index table above is **1:1 with the top level of `ops/evidence/` only**: 133 files,
133 rows, 0 duplicates, 0 orphan rows, checked against `Get-ChildItem ops/evidence -File` on
2026-11-08. The neighbouring populations are handled as follows, and three of them are deliberately
**not** row-per-file:

| population | on disk (2026-11-08) | how this index covers it | why |
|---|---|---|---|
| `ops/evidence/*` top level | 133 files | **1:1** — one row each, in the table above | this is the evidence corpus |
| `ops/evidence/<subdir>/` | 8 directories, 23 files | one summary row per directory, under "Subdirectories" below | run copies and PS3 dumps; per-file rows would swamp the table |
| `ops/*` top level | 51 files | **partial** — the closure/review/contract documents are tabled in the next section | most of `ops/` is process prose (journals, taskboard, roster, plans) and is not evidence; a 1:1 table would imply it is |
| `audit/` (repo root — **there is no `ops/audit/`**) | rig documents + build outputs | **partial** — its documents and data are tabled below; `report/_rebuild/`, `tools/` and `__pycache__/` get **no** rows | `_rebuild/` holds `.obj`/`.pdb`/`.asi` build products and `tools/` is code; neither is a document |
| `ops/audit/` | **does not exist** | nothing | the rig was never under `ops/`; see below |

**Correction — the two files this rebuild first reported as absent do exist.** The first attempt
searched recursively on 2026-11-08 and recorded `ops/AUDIT-REGISTER.md` and
`ops/FINAL-VERIFICATION.md` as "do not exist anywhere under `bf-coop/`". That was **timing, not
absence**: both were written *after* that search ran, and both are committed in `7e6fe95`
(`AUDIT-REGISTER.md` 26 815 B / 223 lines, `FINAL-VERIFICATION.md` 9 704 B / 228 lines; both first
headings read `# Audit register …` and `# Final Verification — AC4 Co-op (Black Flag)`). They now have
rows in the `ops/` table immediately below. Register-shaped content also lives in
`audit/ledger/claims.jsonl` and `audit/report/`, but that is no longer the only home for it.

### `ops/` top-level documents carried by the closure trail (11 rows, of 51 files)

Same status legend, but these are documents rather than evidence files, so no row here is HISTORICAL.

| file | topic | status | superseded-by / notes |
|---|---|---|---|
| `AUDIT-REGISTER.md` | every review finding with status (fixed / fixed-unobserved / open / withdrawn / accepted risk) | CURRENT | 98 findings: 16 fixed, 7 fixed-unobserved, 66 open, 1 withdrawn, 8 accepted risks. Committed in `7e6fe95`; 26 815 B / 223 lines. Written after this index's first pass, which is why that pass saw it as absent |
| `FINAL-VERIFICATION.md` | the 7-check build/gate/oracle/config/index table | CURRENT | 5 PASS / 2 FAIL as originally measured (config, index), plus the `1075bae tree=dirty` concurrency finding. Committed in `7e6fe95`; 9 704 B / 228 lines. Written after this index's first pass. Note its §7 index row is **stale FAIL** — the index has since been rebuilt to 133 rows; see that file's §7 for the correction |
| `HANDOFF-2026-11-08.md` | HANDOFF — 2026-11-08 (AC4 Black Flag co-op) | CURRENT | the session handoff; 9 816 B |
| `INI-KEYS.md` | INI key reference (plan item X14) | CURRENT | **not complete for `HostileOnly`** — defaults to 0 and is absent from the printed contract (`hostileonly-defect.md` 0, plan A28). May not be cited as a complete key contract |
| `PLAN-CLOSURE-v3.md` | plan closure audit v3 — `PLAN-STATIC-WORK.md` | CURRENT | the later closure audit. `PLAN-CLOSURE.md` (v2) is still on disk with stale prose — see "Plan-closure reconciliation" above. The v3-vs-v2 row diff was not done in this pass |
| `PROTOCOL-LEDGER.md` | PROTOCOL-LEDGER — bf-coop wire protocol versions | CURRENT | protocol version ledger. Wire-model authority remains `ops/tools/peer9.py` alone (proto 11, 576 / 52 / 6672); this ledger does not override it |
| `RELEASE-PROFILE.md` | release profile, "what ships", rollback and save safety (X8 + X24) | CURRENT | — |
| `REVIEW-ROUND2-2026-11-08.md` | adversarial code review — round 2 (commits `f0128e8`..`9f73ac5`) | CURRENT | — |
| `SCENARIOS.md` | scenario catalogue (plan item X23) | CURRENT | — |
| `SHIFTS.md` | run-shift notes and the three corrections a run forced | CURRENT | **D5 closed 2026-11-08.** The proto-9 / 560 B text at `:107-113` is retained as history and corrects itself in place: "**Historical (proto 9/10 measurement).** `sizeof(PlayerState)` is **560**…" then "(Proto 11 is **576 B / 49 fields** — `shipHP` +552, `shipMaxHP` +556, `valid` +560. The 560 above is not the current size.)" Its "49 fields" count is not re-derived here |
| `TWO-MACHINE-RUNBOOK.md` | two-machine runbook | CURRENT | — |

### The audit rig — `bf-coop/audit/` (documents and data, not build output)

There is **no `ops/audit/`**; the rig is a sibling of `ops/` at the repo root. Its documents and data
are rowed below. Everything else in that tree is excluded by rule, not by oversight:

- `audit/report/_rebuild/` — build products (`AC4Coop.asi`, `.pdb`, `obj/*.obj`, `.tlog`); a build is not a document.
- `audit/tools/` — `run_audit.py`, `run_audit.ps1`, `ac4audit/*.py`, `__pycache__/`; code and its cache.

| file | topic | status | superseded-by / notes |
|---|---|---|---|
| `audit/README.md` | the audit rig | CURRENT | entry point |
| `audit/EVIDENCE-RULES.md` | evidence rules | CURRENT | the rules the rig enforces |
| `audit/PASSES.md` | the twelve passes | CURRENT | pass definitions |
| `audit/AGENT-PROMPTS.md` | adversarial review prompts | CURRENT | prompts, not evidence |
| `audit/VERDICT-2026-10-29.md` | verdict — 2026-10-29 | HISTORICAL | dated verdict; a later `AUDIT-REPORT-2026-11-08.md` exists in the same tree (relationship not diffed in this pass) |
| `audit/REVIEW-C2-death-path-2026-11-08.md` | adversarial review — C2 death path (`c2475b3`, `1075bae`) | CURRENT | review of the C2 death path; the C2 design doc in the evidence corpus is `c2-implementation-spec.md` (link not diffed in this pass) |
| `audit/ida/IDA-PASS.md` | IDA pass | CURRENT | method doc for the IDA pass |
| `audit/ida/ida_findings.json` | IDA findings (machine output) | CURRENT | data |
| `audit/ledger/README.md` | claim ledger schema | CURRENT | — |
| `audit/ledger/claims.jsonl` | claim ledger, one JSON object per line | CURRENT | machine-maintained; regenerate with `audit/tools/run_audit.ps1` |
| `audit/ledger/contradictions.jsonl` | contradiction ledger (machine output) | CURRENT | machine-maintained |
| `audit/config/project.json` | rig project config | CURRENT | config, not evidence |
| `audit/config/hooks.json` | rig hook config | CURRENT | config, not evidence |
| `audit/facts/manual.json` | manually-entered facts | CURRENT | input data; provenance is the file itself, not this index |
| `audit/report/AUDIT-REPORT-2026-10-29.md` | co-op audit report — AC4 Black Flag two-player | HISTORICAL | dated report |
| `audit/report/AUDIT-REPORT-2026-11-08.md` | co-op audit report — AC4 Black Flag two-player | CURRENT | latest report in the rig; the 10-29 one is kept as history |
| `audit/report/audit.json` | audit report data (machine output) | CURRENT | data behind the reports |

## How this list was built

Sizes and first headings from `Get-ChildItem`/`Get-Content -TotalCount` over
`ops/evidence/` (2026-11-08). Supersession/withdrawal flags were taken from text **inside the
files themselves** — `class-census.md` §"Correction to the record", `ship-spawn-path.md` §4,
`hull-hp-oracle.md` §"withdrawn as evidence", `units-integrity.md` §1,
`perception-route.md` verdict — not from memory of the session. Where a status rests on a file
name alone (`sig_map*` version series) that is said in the row.

Second pass (2026-11-08, after `PLAN-CLOSURE.md` v2): the 11 missing rows and the 8 subdirectories were
added, headings and verdict lines were re-read from each file, and the counts block was recomputed by
counting this table, not carried over. Verified 1:1 against `Get-ChildItem ops/evidence` (113 files, 0 duplicates).

Third pass (2026-11-08, after `PLAN-CLOSURE-v3.md`, `REVIEW-ROUND2-2026-11-08.md`,
`HANDOFF-2026-11-08.md`): the 20 `ops/evidence/` files written since the last rebuild were
added as rows, the two sibling populations above were tabled, and the counts block was recomputed
**by counting the table**, not carried over. Row/file equality was re-verified programmatically
(133 rows, 133 files, 0 duplicates, 0 orphan rows).

Nothing in this index changes a technical claim. Bodies were not edited; WITHDRAWN/SUPERSEDED
files carry a banner at the top and nothing else.

- **Wire-model authority (2026-11-08 cleanup pass):** `ops/tools/peer9.py` is the **only** authoritative
  wire model — proto 11, `SIZEOF_PLAYERSTATE` 576, `EntityState` 52, `EntityPacket` 6672. The two proto-9
  copies under the `ref/AC4Coop` submodule (`ref/AC4Coop/tools/peer9.py`,
  `ref/AC4Coop/docs/ops/tools/peer9.py`) are stale reference snapshots (560 / 56 / 7184) and were kept
  deliberately, because they are tracked submodule files and one of them is the only copy of `--ent`.
  Do not cite 560 / 56 / 7184 as current. See `ops/tools/README.md`.
