# RE BACKLOG — 2026-11-23

**What this is.** Every piece of reverse engineering this project still owes, harvested from the documents and from
the 2026-11-23 audit, with `path:line` sources. It extends `ops/OPEN.md` (which is dated 2026-11-20 and predates the
11-21…23 work); where a row here contradicts an OPEN row, the row here is newer.

**How to read.** Every item carries:
- **cost**: `static` = decompile/read only, no game needed · `run` = needs a session · `both`
- **status**: `UNPROVEN` (nobody looked) · `LEAD` (found elsewhere, not verified here) · `PARTIAL` (some evidence) ·
  `NEGATIVE-insufficient` (a negative lacking a positive control — treat as unknown, not as absent) · `BLOCKED` (needs
  something that does not exist yet).

**Rule for every negative in this file:** a name search proves a *name* is absent. To claim code is absent you must
also scan `.text`. `xrefs_to` returns 0 even for names that exist in this idb, and `find_bytes` with wildcards and
`find(type:"code_ref")` return 0 silently — always run a positive control.

---

## 1. Guard AI, fights and decisions — the brain track

This is the largest block. Sources: `ops/evidence/guard-ai/brain-design-2026-11-22.md`,
`brain-decision-sources.md`, `brain-command-surface.md`, `brain-routine.md`, `brain-identity-spawn-rng.md`,
`ops/ROADMAP-ENGINE-AND-BRAIN-2026-11-22.md`.

| id | what is unknown | source | closes with | cost |
|---|---|---|---|---|
| R-101 | Writer of the world alert state `*(world+0x8E0)` (Unaware…InConflict); 3 readers known, **writer not located** | brain-decision-sources.md:109,113 | decompile the 3 readers then sweep writes to `+0x8E0` | static |
| R-102 | Writer of `CharacterAI+0xA0` (0 calm / 14 fight+search live) — no writer sweep has been done | brain-decision-sources.md:113 | write sweep in the AI band, not a name search | static |
| R-103 | Layout of the node vector at `helper+0xE0` / data pointer `+0x100` — after `CanEnterFight` the reader sees 1 entry but `n107=0` | ground-tick-r1 §3 | read `sub_59C660` (the push) and the reader together | static |
| R-104 | The counter/parry path on the **defender** side: how an outcome surfaces, and how the host would apply it (S3 blocker) | brain-design:187 | trace `DoAttackHit/Block/Parry` — never read | static |
| R-105 | Whether the Ground layer rolls its own block/parry when hit | brain-design:189; brain-decision-sources.md:301-302 | same as R-104 | static |
| R-106 | The pointer path **guard entity → its `NavigatePatrolLogic` machine** (S4 blocker) | brain-design:185; brain-routine.md:205 | proposed: heap scan for dword0==`0x0272BE9C` && `+0x164`==entity | static |
| R-107 | Guard posts / custom idle actions runtime logic (`GcLMTGuardPost` `0x026D6D98`, `CLGuardPost` vt `0x027281A8`) | brain-design:190; brain-routine.md:147-149 | trace the runtime path | static |
| R-108 | Mission/script decision sources — operators **not enumerated** (`RandomGeneratorOperator` `0x027120B8`, `RandomFlowOutputOperator`, `SetEntityOnPatrolPathOperator`) | brain-decision-sources.md:221,306 | enumerate mission operator classes | static |
| R-109 | Whether any listener other than `FightTask+0x18` receives action objects (`sub_150A630`/`sub_150BDE0`, `sub_16B2410`) | brain-decision-sources.md:299-300 | read their vtables' receivers | static |
| R-110 | Identity of C17 with the IHumanGround interface (`vt+72(17)` body) | brain-decision-sources.md:303 | read the implementation | static |
| R-111 | Attribution of callers sitting in **undefined code**: `sub_129B510` (5), `sub_1934260`, `sub_15B6AD0`, `sub_15B37E0` jmp, `sub_15B38A0` jmp | brain-decision-sources.md:304-305 | rule-2 backward prologue scan, then `define_func` | static |
| R-112 | `CharacterAI` per-frame tick entry (only needed if a layer is paused rather than hooked); lead = HFSM update event `dword_2AC26E8` (1388 refs/274 funcs) | brain-decision-sources.md:62,294 | find the dispatcher for that event | static |
| R-113 | H1 leaf body never read; the `action->vt[9]` → `sub_14BE2A0` link rests only on the `0x026CAFFC` data xref | brain-decision-sources.md:188,272 | decompile the leaf | static |
| R-114 | H2 combo-range source: `FightTask+0x2A0` / archetype flag `0x40000` only partly decoded | brain-decision-sources.md:194 | read the range expression | static |
| R-115 | H3: effect of **not** restoring the LCG around `sub_14BE2A0`'s 2 draws (they only feed a wait time) | brain-decision-sources.md:193 | one differential run | both |
| R-116 | H4: the reaction-pack data that selects params by id — which stimulus ids select which params | brain-decision-sources.md:92,96 | dump the reaction-pack tables | static |
| R-117 | H7: whether **more than one** bypass of `sub_156CB00` exists (the `sub_15DABC0` clear is one) | brain-decision-sources.md:141 | enumerate writers of `rec+0x40=0` | static |
| R-118 | H9: `sub_6220E0` "only writer of `+0x20`" claim — needs a write sweep (rule 3) | brain-decision-sources.md:168 | displacement-free + `lea` families included | static |
| R-119 | H11: "who may attack when" without replacing the slot builder (`sub_161ED30` / `sub_154D8C0` / `sub_15DAE00`) | brain-decision-sources.md:143-145 | read the permission predicate | static |
| R-120 | IHG slots **404–414 / 681–684** (turn-on-spot / set-orientation) — from the MP-PDB lead, **not searched on PC** | brain-command-surface.md:121 | map MP name → PC by behaviour | static |
| R-121 | MP slots **0/1/40** → SP candidates (SetDirection / SetSpeedRatio / NavigateToPosition) — not mapped | brain-command-surface.md:113,121; HANDOVER §3.4 | behaviour match, e.g. `PC slot 16 = sub_1780610` precedent | static |
| R-122 | **No command takes an animation id or a start time** — so identical hit timing on two copies is unproven by construction | brain-command-surface.md:229-232 | find or rule out a lower queue (METHOD already attempted, 506 hits) | static |
| R-123 | Reaction-layer commands on behaviour-disabled copies are *expected* to fail — unverified | brain-command-surface.md:234,201 | the `AiOffProbe` verdict + a copy run | run |
| R-124 | 17 unresolved event-name crc ids (`0x26B3D0D8` … `0x8082A7F3`) | brain-routine.md:299-303 | another dictionary pass / DWARF brute force | static |
| R-125 | Who posts `NavigationUpdateEvent` status 2 ("reached") | brain-routine.md:185-186 | trace the poster (pool-alloc `sub_6612F0`) | static |
| R-126 | The hop `CLNavigate` → creation of the `NavigatePatrolLogic` machine and setting `+0x5C` (factory ptr only in `.data 0x2AB0544`) | brain-routine.md:191-193 | trace the class-registry instantiation | static |
| R-127 | `sub_1C87C20` (another patrol-point chooser, modes 1/2/3) — belongs to an unidentified class in the band | brain-routine.md:312-313 | resolve its vtable/class-info | static |
| R-128 | `SpawningManager` client methods `vt[+0x6C/+0x70/+0x74/+0x78]` — where a distance/visibility trigger would be | brain-identity-spawn-rng.md:243 | read the four bodies | static |
| R-129 | What **enqueues** an entity into the removal queue `mgr+0x48`, with what countdown; no keep-alive lever proven | brain-identity-spawn-rng.md:245,191-195 | find the enqueue site | static |
| R-130 | Writers of `RowSelector+4` in normal play; whether guard selectors carry a non-zero seed | brain-identity-spawn-rng.md:171-176,246 | write sweep + live read of two selectors | both |
| R-131 | Which threads run the global-RNG draws (job-graph workers vs main) | brain-identity-spawn-rng.md:247 | thread-id logging around a draw | run |
| R-132 | `world+0x924`: settings object or the manager (conflicts with `spawner-classes.md` item 1) | brain-identity-spawn-rng.md:73-76,248 | read the accessor chain | static |
| R-133 | Ship-crew and reinforcement spawn triggers | brain-identity-spawn-rng.md:249 | find the spawn callers | static |
| R-134 | Identity of the `ai-off-seam` object: is `*(e+0xE8)+0x24` the same as the doc's "CharacterBehavior+0x24"? If so, our own `AiOffProbe` disables **execution**, the opposite of intent | brain-design:46-50; brain-decision-sources.md:64-66 | the probe's own `[AiOff] verdict` line | run |
| R-135 | 63 non-attributed `0x19660D` RNG sites; bands `0xF00000-0x1E00000` (95 sites outside) and undefined bands `0x105xxxx-0x134xxxx` | brain-decision-sources.md:252,259 | extend the sweep bands + define functions | static |
| R-136 | Perception detail not harvested: sight/hearing stimulus ids (8/95/118/119), functor cadence | `guard-ai/perception.md` (25 KB, **not read** this pass) | read it — it is the S1/S6 reference | static |
| R-137 | Unverified-disposition register for guard-AI (`guard-ai/unverified-disposition-2026-11-17.md`, 5.7 KB) | not read this pass | read it and fold its rows in here | static |

## 2. Movement, traversal, animation, replica

| id | what is unknown | source | closes with | cost |
|---|---|---|---|---|
| R-201 | The replica does **not shimmy along a wall** (2.26 m error; no climb condition fires); leads `0x01B65599`, `0x01B61B4D`, `0x01B5DDBA` | HANDOVER §3.4 | read the three move builders | static |
| R-202 | First spawn faults inside `BuildEntityWithSelector` in **4 of 7** solo runs (2 crashes at `0x004D98F9`); fault inside `sub_5FAC00` leaks one frame of the per-thread duplication stack | HANDOVER §3.4; `puppet-spawn-fault-2026-11-22.md` | 0 faults in 6 builds with diagnostics on → needs a run that reproduces it | run |
| R-203 | **Ground's 644-state chart** not decoded | HANDOVER §3.4 | state dump + transitions | static |
| R-204 | **Ledge / NarrowObject / Hanging / Swim** state tables not decoded | HANDOVER §3.4 | same | static |
| R-205 | `SteeringData` equivalent in SP (PC MP has get/set at vt[19]/[20], dataset `+0x1F8`) — SP function unknown | `s1-mp-transition-replication:§5` | behaviour match on SP | static |
| R-206 | NAV slot 54 (`sub_179E260` steer) **as a whole** unverified; it calls IHG 630/638/24/0; IHG 0/1 via slot 54 unverified; meaning of IHG 630 | brain-command-surface.md:116-118 | decompile slot 54 end to end | static |
| R-207 | The `+0x963` "parked foreign helm sender" byte — what consumes it | helm-state-2026-11-21.md §4 | find the reader | static |
| R-208 | Entity-lane cadence (every 6th frame) vs intention lane (every frame) — the two-timeline cause of fight lag; adaptive interpolation is the source-supported fix | combat-timing §96-99; ST #921 | design + measure frame time | both |
| R-209 | `PuppetPhysics=1` collision-layer hypothesis for stealth was dropped as superseded, but the puppet's collision layer was never re-read | OPEN.md O17 | read the layer live | run |

## 3. Combat, damage, health

| id | what is unknown | source | closes with | cost |
|---|---|---|---|---|
| R-301 | `DoAttackHit` / `DoBlock` / `DoParry` never read | brain-design:189 | decompile them | static |
| R-302 | Counter surface: slot 353 `sub_1D0DB00` builds the FightDamageEvent (`+0x54`, `+0x158=1`); the counter path itself untraced | brain-command-surface.md:177 | trace backwards from slot 353 | static |
| R-303 | Guard **as victim** never verified (only the player has been) | brain-command-surface.md:176 | one provoked run | run |
| R-304 | Why a guest that presses nothing took ~**a quarter** of the expected hits under `AttackForward` | HANDOVER §8 | after the alignment fix is run, re-measure | run |
| R-305 | Why enlisted guards **stop attacking** once the fight trigger stops being reposted | HANDOVER §8 | trace the fight lifetime on the guest | static |
| R-306 | Class name of reaction vtable `0x026A0A10`; the stimulus-id → reaction mapping is data-driven (unknown) | HANDOVER §8 | class registry lookup + data dump | static |
| R-307 | `HealthExtraUpgradeComponent` **apply path not found**; max-hull setter is slot `0x130` = `sub_121F2F0` | `ship-max-upgrades.md:§3` | find the apply path | static |
| R-308 | Hull probing deferred: P3 (two identical shots) and P4 (forced floor) unrun | `FEATURE-QUEUE.md:4` | two scripted shots | run |
| R-309 | `0x7FE3107E` descriptor base id is **not** `crc32("GcLHealth")` — the anomaly was noted but not resolved | `ship-health-write-site.md:45-47,424-425` | identify what that id is | static |

## 4. Player, spawn, identity, streaming, interest management

| id | What is unknown | source | closes with | cost |
|---|---|---|---|---|
| R-401 | Cross-process id equality argued from compile-time constants (`0x62AF40`) but **never probed on two processes** | objective-identity.md:435-437 | one two-machine run | run |
| R-402 | Spawn suppression coverage: scene spawners and mission `AddEntity` callers may **bypass** `0x79B8D0` | brain-identity-spawn-rng.md:64,203 | enumerate callers of the spawn primitives | static |
| R-403 | Appearance pinning (`sel+4` before `0x5FAC00`) is unproven **live**; the probe was not run | brain-identity-spawn-rng.md:168-176 | 20 builds with a fixed seed | run |
| R-404 | Pre-`AddEntity` matrix write **failed to hold** (14/20, up to 50 m off); post-add placement test not run | brain-identity-spawn-rng.md:106,206 | post-add placement probe | run |
| R-405 | Spawner cross-machine key `(InEntityID, SceneSpawnerID)` via `S+0xCC`: `SceneSpawningComponent` count = **0** in `m_Entities` — enumeration source open | brain-identity-spawn-rng.md:42,236 | find the real enumerator | static |
| R-406 | **Culling seam: not found.** "no per-entity cull flag, no writer and no reader were found"; 15 `cull` strings are task-graph labels; verdict "NOT USABLE via culling, on today's evidence" | `culling-flag-writer.md:§168-170`; `entity-hide-seams.md:§1-2` | the `UpdateEntitiesCullingFlags` family needs one more pass | static |
| R-407 | `CrowdHerder` update (`sub_19792A0`) calls `World::GetPlayer` **directly**; the distance/visibility trigger is unlocated | brain-design:191; brain-identity-spawn-rng.md:83 | find the trigger | static |
| R-408 | Streaming: keeping guards alive near the **non-engine-local** player (`sub_5A8AC0`, removal queue `mgr+0x48`) | brain-design:191 | R-129 + a run | both |
| R-409 | NPC kinds unconfirmed: **soldiers specifically** (only a generic NPC was built prior), ship crews, boarding, hunters/reinforcements (`ModifyNotorietyWantedHunterSpawningRateAction` consumer unlocated), CrowdLife patrols | brain-identity-spawn-rng.md:48-54,141 | capture one soldier and diff | run |
| R-410 | `SkelAttach` "already has a built, live SkeletonComponent" was closed on the current path, but the code stays unmerged on `feat/skel-attach` (1eb652d) | OPEN.md O5 | decide to merge or delete | static |

## 5. Ships, naval, boarding, forts, world objects

| id | what is unknown | source | closes with | cost |
|---|---|---|---|---|
| R-501 | State shape of the **other 10 live** `GcL*` classes: `GcLShipNavigation`(35), `GcLDockingLocation`(8), `GcLCollectable`(8), `GcLHarpooning`(7), `GcLInteract`(6), `GcLMiniFight`(3), `GcLEntice`(2), `GcLHealth`(2), `GcLMCPlayerGoto`(1), `GcLMilitaryTrap`(1) | classes-vs-instances §7; JOURNAL §8-5 | dump each class-info, find its live field | static |
| R-502 | The other **116 of 118** registered classes — never dumped | coordinator-structure:4 | on demand only | static |
| R-503 | **Forts**: no `GcLNavalFort` instance ever found (79–83 coordinators scanned, 12 classes); which walker instantiates the fort coordinator unknown; whether it is world-scoped (`GameplayCoordinatorWorldComponent 0x01E68AB8`) unproven | coordinator-structure §4; gameplay-coordinator §5,§8 | the ordered list in `fort-enumeration-2:§6` + read `coord+0x64` on all 94 components | run |
| R-504 | Sail: mapping `+0xCC → WatercraftSail` **NOT FOUND**; the `a3+788` mirror problem | sail-sync-static:§3 | `sail-sync-static:§6` "the one runtime test" | run |
| R-505 | Boarding: the **exact polled predicate** that decides "show board prompt" is not proven (offer path is) | boarding-trigger.md:3 | read the polling site | static |
| R-506 | Boarding: numeric value of `params+0x58`, and **the instruction that writes bit 95** | boarding-threshold §1,§5 | write sweep on the mask + params read | static |
| R-507 | Boarding objectives: the `BattleObjective` **allocation site** unproven (generic reflection deserializer) | battle-objective-state §5 | find the deserializer entry | static |
| R-508 | Boarding objectives: whether the raw `+0x04` write is later **overwritten by the monitors** (persistence) | coord_sync.cpp; boarding-objectives-lane §3 | the `after2s` probe | run |
| R-509 | Helm: second-player helm **camera/input** — nothing in `sub_11FE840` reaches a camera or controller | OPEN.md O19; helm-state §2 | find the camera/control handover | static |
| R-510 | Helm: rudder/throttle — 16-byte block at `ship+0x500` is **not** them (`+0x504` is a length; 11 of 16 bytes have no reader; producer not found) | helm-control-block §Q3,Q4 | reopen only if a new lead appears | static |
| R-511 | Tuning: per-instance vs per-archetype — `+0x444` has a **global default** fallback, `+0x148` override is a **static image object** (`0x04DD5F8C`) | ship-tuning §Q4 | the probe (shared or not) | run |
| R-512 | Tuning: **cannon reload** and **crew count** are `[UNPROVEN]` (not on the resolved descriptor set) | ship-tuning §Q2 | extend the descriptor dump | static |
| R-513 | **Enemy ship decisions: nothing at all.** No evidence file exists for replicating ship AI; only event payloads `NAVAL_SINK`/`NAVAL_SHOOT` and an AI command string | ship-type-raiser; faction-hostility:294 | decide scope: ship AI may be out of scope | static |
| R-514 | Fort sync: which walker instantiates the fort coordinator (same as R-503) | gameplay-coordinator §5 | as R-503 | run |

## 6. World systems nobody has touched

| id | system | state | source |
|---|---|---|---|
| R-601 | Time of day | not started; only the **MP** message `S2C_NotifySetTimeOfDay` exists | mp-binary-first-pass:144 |
| R-602 | Weather | **no hits** for `weather` in any co-op file | grep |
| R-603 | Notoriety / wanted | measurement only, and the A/B is **retracted** (host died); AC4 has no on-foot notoriety; a `WANTED_METER` HUD element exists | AUDIT:42; MASTER-LEDGER:547; FABLE-PROMPT:203 |
| R-604 | Missions / quests | design + RE only, no code; holder = `MissionManager` singleton `dword_2AC1E8C`, accessor `0x61EDC0`; `OBJECTIVE_START/STOP` carry **no ids** so the `(missionId,objectiveId)` union must be read from manager state | FEATURE-QUEUE:11; mission-manager-map |
| R-605 | Collectables / chests | `GcLCollectable` n=8, no state shape; **no hits** for `chest`/`treasure` | classes-vs-instances:7 |
| R-606 | Shop / economy | **no hits** in any co-op file | grep |
| R-607 | Fast travel | driven unattended (worked); traced classes listed; **the confirm did not pass through any traced slot** and "capturing the fast-travel call" is not done | fast-travel-and-havana-2026-11-22 |
| R-608 | Crew roster / boarding crew | only as a boarding objective counter (`CF_OBJ_CREW`) | coord_sync.cpp |
| R-609 | Ship upgrades | `HealthExtraUpgradeComponent` apply path not found (= R-307) | ship-max-upgrades §3 |

## 7. Engine internals

| id | what is unknown | source | closes with | cost |
|---|---|---|---|---|
| R-701 | Global LCG is verified; **63 sites unattributed**, 95 RNG sites in bands outside the sweep | brain-decision-sources.md:252 | band extension | static |
| R-702 | Per-object LCGs (`sub_1C154D0`, `sub_BBB460`, `sub_1E089F0`, `sub_BB1A60`) — purpose of each `[UNVERIFIED]` | brain-identity-spawn-rng.md:119 | read each caller | static |
| R-703 | Other generators: MSVC `_rand`, glibc LCGs, MT-style — seeders/purposes mostly unverified | brain-identity-spawn-rng.md:120-124 | as needed | static |
| R-704 | Runtime **reflection bridge**: port `cidump.py` to C++ — "viable, low risk", table layout decoded and validated offline; **not started** | ROADMAP phase 1; reflection-dump-2026-11-16 | implement + verify 20/20 hand-known offsets | static |
| R-705 | The wild-execution crash frame `0x0076e113` (dump `31660`, 11-22 23:56) — which code path calls it | AUDIT §3.6 | match the dump to a live log; read the frame | both |
| R-706 | IDA housekeeping: a bogus 4-byte function at `0x12ECE10` was created while probing and should be deleted | battle-objective-state (housekeeping note) | delete on next open | static |

## 8. MP exe / cross-binary

| id | what is unknown | source | closes with | cost |
|---|---|---|---|---|
| R-801 | Whether the **RMC name strings survive** in the PC MP exe as a recoverable named-message→VA table (the dispatch table is at `0x17E5390`, dispatch `sub_4BF90E`) | mp-binary-first-pass §5-6; HANDOVER §4 step 3 | build the table from the existing idb | static |
| R-802 | The **concrete wire layout per actor** — explicitly not recovered | mp-binary-first-pass §5 | deeper MP pass | static |
| R-803 | `GetExtrapolated` **not located on PC** — so MP's extrapolation model is a name only | s1-mp-transition-replication §5 | find it by behaviour | static |
| R-804 | MP **class descriptor table / numeric class ids** never extracted (names resolve by string at runtime, `sub_B3B57B`); the SP class ids are **not** valid in MP | mp-binary-first-pass §6 | different method needed | static |
| R-805 | Whether MP has the same decision choke points | brain-decision-sources.md:307 | compare the 11 sites in the MP idb | static |
| R-806 | **NEW, highest value:** SP keeps the puppet vocabulary (`PuppetControlEvent`, `PuppetPlayActionEvent`, `PuppetLookAtEvent`, `PuppetTurnOnSpotEvent`, `PuppetAction` at `0x2695C80…0x2695CC4`, `0x271D4D8`) — but whether anything **constructs or consumes** them in SP is unknown (name-level only) | mp-vs-sp-names §1a,§3b | find instantiation/consumers in SP `.text`; this may replace hand-rolled slot replay | static |
| R-807 | The appender to `manager+0x74/0x7C` (H1 vs H2) unfound in MP | mp-spawn-internals §2,§7 | read the two callers | static |
| R-808 | MP by-name spawn (`sub_B3B57B`) applied to a **ship** as the SP analogue (OPEN row O13) | mp-spawn-internals §7 | static first, then a run | both |
| R-809 | `S2C_Transition` ledge/climb wire `0x148 B → runtime 0x1A0 B`; `RMCHumanLedgeOrClimbAddData` limb `+32` handle crossing is unverified; kinds 4/5 `fn` field meaning | s1-mp-transition-replication §3-4,§6 | read the unmarshal | static |

## 9. Tooling and method — gaps that produce wrong answers

| id | gap | evidence | why it matters |
|---|---|---|---|
| R-901 | No **code-absence** procedure: every "compiled out" claim is name-level | mp-vs-sp-names §4.2 | needed before asserting a subsystem is gone |
| R-902 | `find_bytes` with wildcards returns 0 silently; `find(type:"code_ref")` returns 0 for every target **including controls** | rule 10a/10b | both failed this project before |
| R-903 | `xrefs_to` returns 0 for `.rdata` name strings that **do** exist | mp-vs-sp-names §3a | "0 xrefs" is not evidence about a name |
| R-904 | String search is **case-sensitive** (`PlayerActor`=1, `playeractor`=0) | mp-vs-sp-names controls | false negatives |
| R-905 | Undefined code bands never defined: `0x105xxxx–0x134xxxx` (naval) and `0x12xxxxx` | RULES-RE rule 2 | callers there are unattributable |
| R-906 | `.gamedb` index has `functions.file_id` and `edges.*` **all NULL** — every graph query silently returns empty | RULES-RE rule 1 | an empty result has been read as "no caller" |
| R-907 | **Corrected 11-23: the review exists but is unmerged.** `docs/review-phase1-a` covers `phase1.cpp` lines 1-6000; `docs/review-phase1-b` covers 6001-12113 plus `net.cpp` and `deref_guard` (**51 findings + 2 risks**). Neither is on `feat/integration-1121`. The "96 % unread" in OPEN row O14 is stale — the real item is triage | `git branch --no-merged`; `ops/OPEN.md` O14 | merge both review docs and triage every finding into this file (I-901) | static |
| R-908 | Two copies of the same tools exist (`ref/AC4Coop-sail/tools` and `ops/tools`) | implementation harvest §3 | which is authoritative is unstated |
| R-909 | `class-info-map.tsv` is a **type registry, not an instance census**, and is treated as a hint only | rule 1 | it already produced one wrong "MP-only" verdict |

## 10. Cost summary

| cost | count | note |
|---|---|---|
| **static only** (decompile/read; no game) | ~78 | this is the cheapest work available and it is the majority |
| **needs a run** | ~22 | each costs the owner; batch them |
| **both** | ~5 | a static answer then a live confirmation |
| **blocked on something that does not exist** | 4 | forts (no instance), culling (no seam), two-machine (no second PC), MP wire layouts (no method yet) |

**Highest-value static items, in order:** R-806 (SP puppet classes usable?), R-104/R-105 (counter path — the owner's
top complaint), R-106 (patrol machine pointer), R-101/R-102 (alert writers), R-134 (does our own probe disable the
wrong layer), R-801 (MP named-message table), R-704 (reflection bridge).

## 11. Breadth sweep — what it changed

A sweep of every `[UNPROVEN]`/`Open`/`not run` marker in `ops/` and `ref/*/docs/` returned **190 items**. Most are
either (a) already covered above, (b) from documents superseded by the 11-20…23 work, or (c) non-load-bearing notes
about old branches. The items that are **still live and material** are R-1001…R-1048 below.

**Superseded false-negatives — do NOT re-open these.** Older evidence says the hull setter, the sail setter, the
boarding predicate and the helm lever were "not found". All four were proven on 2026-11-20/21
(`hull 0x1225A10`, `sail 0x1220960`, bit 95 + `+0x540`, `sub_11FE840`). Any doc still listing them as unknown is stale;
the proof is in `ops/evidence/` dated 11-20 or later. The same applies to "ship hull-health executor not located"
(`ship-health-condition.md`, `ship-health-object.md`).

**Not read this pass and will add rows when read:** `guard-ai/perception.md` (25 KB),
`guard-ai/unverified-disposition-2026-11-17.md` (5.7 KB), and `guard-ai/{fightmanager,statechart,decision-tree,
combat-nav,dwarf-enums}.md` + `statechart-ground-states.tsv`.

## 12. Breadth-sweep additions (R-1001+)

### 12.1 Spawn and character construction — the oldest unsolved seam

| id | what is unknown | source | why it matters | cost |
|---|---|---|---|---|
| R-1001 | The **four spawner classes' spawn method has never been read** — called the "highest-value next RE target" because it is the only route that supplies construction + AI + streaming together | `scripted-spawner.md:187`; `stealth-feasibility.md:202` | would replace hand-building bodies; also the answer to "how does the game make a guard" | static |
| R-1002 | `CharacterActor` constructor still unlocated; the spawn-params blob "carries one named property" is not established | `spawn-params-lead.md:438,477` | character build path | static |
| R-1003 | Class-id → descriptor resolver unproven; character-side manager insert unproven; the manager that reads spawn records unlocated | `registration-driver.md:27`; `streaming-spawn-path.md:180,233`; `scripted-spawner.md:17` | population membership | static |
| R-1004 | The **ship entity factory is NOT LOCATED**; the ship spawn path is therefore not callable | `naval-insert-path.md:220`; `ship-spawn-path.md:215` | spawning a ship at all; blocks forts and mirror alternatives | static |
| R-1005 | Ship-class index unproven; whether `shipType` derives from hull/archetype data at event-raise is not established | `ship-class-index.md:4,193` | shipClass identity | static |
| R-1006 | Archetype swap: which object owns the property bag, and whether re-streaming happens after a swap | `ship-archetype-route.md:177,197` | hull→class mapping | static |

### 12.2 Identity and id width — directly affects our keying

| id | what is unknown | source | why it matters | cost |
|---|---|---|---|---|
| R-1011 | **Authored (pre-assigned) ids' upper half is not proven zero**; `HIDWORD(id)` for real ships is not established (locally minted ids have hi==0) | `id-width-audit.md:171`; `proxy-source-fix-spec.md:540` | our `hostId` keys carry 64 bits; a truncation would silently collide | static |
| R-1012 | `g_holdShipRB` is dead code today and a guaranteed use-after-free if wired up | `entity-id.md:246` | trap for the next person who needs a ship handle | static |
| R-1013 | Whether a `DuplicateShip` clone's `+0x3C` marker sub-object is deep-copied; if it is, marker suppression is a no-op | `session-diff-review.md:75` | ghost markers | static |
| R-1014 | Ghost identity: **HIDING IS UNPROVEN** — no mechanism may be called a hide; `+0x140` sub-entity count unproven as a class hint | `ghost-identity-implementation.md:164,206` | any hide feature | static |
| R-1015 | Which registry index defines liveness for a ghost | `ghost-liveness-r4.md:324` | ghost liveness | static |

### 12.3 Perception and AI (complements §1)

| id | what is unknown | source | why it matters | cost |
|---|---|---|---|---|
| R-1021 | The perception **candidate loop**: manager registration/update body unlocated; who calls the perception factory unresolved | `perception-candidate-loop.md:284`; `perception-manager-step.md:210` | how a body becomes a candidate at all | static |
| R-1022 | `sub_171A040` as the neutral/friendly predicate unproven; whether a cone is applied at all unproven | `perception-predicate.md:293,213` | the hostility decision | static |
| R-1023 | `sub_103D5A0`'s map as the pair-producing caller never read | `perception-predicate.md:374` | decides the guest's visibility | static |
| R-1024 | The **AI scheduler gate on the enabled bit** is unproven — where the scheduler reads it | `s2-sp-intent-seams.md:122,230` | whether disabling behaviour actually stops AI | static |
| R-1025 | Nav service: concrete state vtables never enumerated; the puppet's parent (`svc+0x28`) unverified; whether ordinary patrol soldiers get a nav-service instance unverified | `combat-nav.md:244,263,151` | patrol + nav commands on guards | static |
| R-1026 | `sub_1D503A0` (attack along direction) has **no native caller found** — a rule-6 negative | `brain-command-surface.md:158` | whether that command is reachable at all | static |
| R-1027 | IHG 160 faults when `[scope+0xC]` is null — known on guest copies; whether the same is true on host copies is unverified | `brain-command-surface.md:198` | the `[FI] EXCEPTION` in slot 160 | static |

### 12.4 Traversal, animation, deck and ship-as-parent

| id | what is unknown | source | why it matters | cost |
|---|---|---|---|---|
| R-1031 | Climb: whether action `115` is the NPC's wall-test-failed action; what `+0x424`/`+0x42C` select; the remaining climb candidates; whether a cross-thread chart change caused the crash at `0x0059AB4F` | `climb-moves.md:167,147,247`; `climb-decision-leads.md:199` | climbing replication | static |
| R-1032 | The final-approach climb experiment is **built but never ran** (asi `cf23de28…`) | `climb-moves.md:170` | one run closes it | run |
| R-1033 | Guidance-vertex role of the `[Human+0x570]` list; packed element id meaning; whether the climb definition table is identical in both games | `climb-decision-leads.md:48,108,229` | R4.3 payload assumption | static |
| R-1034 | How the four limb handles cross the wire (or are re-queried); serializers `sub_4FED9B`/`sub_4FED78` not decoded | `s1-mp-transition-replication.md:128` | object-reference replication | static |
| R-1035 | Humanik: what kind 1 is; writers of `+0xF0` unswept; whether the skeleton job graph runs on a copy; which of 34 live `FightParams` a guard uses | `humanik-ik.md:154,67,297`; `perception.md:275` | animation correctness on copies | static |
| R-1036 | On-ship: whether a walking human is registered as a child of the ship; what slot 47 does with the child matrix; whether anything multiplies `position+0x10` by the ship matrix; whether the deck basis stays orthonormal when sinking/beached | `on-ship-transforms.md:7,83`; `deck-placement.md:337,359` | the player on a moving deck | static |
| R-1037 | `AddComponent`/`RemoveComponent` body unlocated; the `Hierarchy`/`GetFatherEntity` route unproven | `entity-child-list.md:296,336` | parenting | static |
| R-1038 | Pilot/world: the navmesh "vertical range" is a **misnomer** (every caller passes 1.75); **no synchronous path-query (A\*) API** identified; the player's own climb-target score not located | `world-queries.md:143,182,258` | navigation for the brain/pilot | static |
| R-1039 | Intention lane: `PreUpdate` vs handler order within a frame; whether `HumanGround+0xC == *(Human+0x160)+0x10` (a PS3 DWARF mapping carried over) | `intention-seam.md:155,83` | the one-frame latency assumption | static |

### 12.5 Combat, health, damage complements

| id | what is unknown | source | why it matters | cost |
|---|---|---|---|---|
| R-1041 | Damage formula: actual `floorFrac` values; the `NPCVolleyDamage → ActionShipDamage → GcLShip` dispatch not located (349 candidate vtable loads) | `damage-formula.md:113,271` | correct ship damage | static |
| R-1042 | The **puppet's own health object** not located; its AI handle `*([this+4]+0x1C)` is null or unbound | `f7-puppet-damage.md:32`; `player-damage-path.md:64` | damage relay to the puppet | static |
| R-1043 | `FDE+0x54` meaning (0 → `sub_185DA80`, 1 → hit) not established — i.e. warning-vs-hit phase | `player-damage-path.md:158` | the phase distinction the counter work needs | static |
| R-1044 | Why the combat owner was null or garbage; why only 11 of 44 hits built damage with no input | `combat-breadth.md:49`; `attack-forward.md:56` | the AttackForward hit loss | static |
| R-1045 | `pv` vs `vp` argument order unproven; **H6 symmetric hostility must be resolved** before implementing the consequence | `hostileonly-defect.md:336`; `kill-relay-and-combat-aliases.md:447` | hostility symmetry | static |

### 12.6 Naval display, world, and old ledger residue

| id | what is unknown | source | why it matters | cost |
|---|---|---|---|---|
| R-1051 | Sail: **angle-to-wind NOT IDENTIFIED**, **billow/furl NOT IDENTIFIED**; `+0x100..+0x11C` has no writer found | `sail-state.md:13-14`; `sail-angle-billow.md:276` | sail visuals beyond state | static |
| R-1052 | Naval healthbar: tag semantics (max value/width/segment count); whether either float is hull HP; whether `X` and `H` are the same object | `naval-healthbar.md:208,383`; `naval-bar-percent-source.md:364` | HUD parity | static |
| R-1053 | Water height: wave **amplitude** is not measured ("amplitude rather than distance" unverified) | `water-height.md:220` | any water-referenced placement | static |
| R-1054 | Fort: **"tower disabled → phase advance → victory" is UNPROVEN and is the first thing to test**; the mission-side victory consumer is unproven | `fort-sync.md:5,69` | the fort capture chain | run |
| R-1055 | MissionManager field meanings unproven; the second list `+0x108` (owner of its entries) unproven; the first assignment writing the asset id not located; the objective u64 key format unproven | `mission-manager-map.md:230,233`; `objective-identity.md:430,371` | missions/objectives | static |
| R-1056 | Marker API: constants `8,100,7,1` unproven; `removeIcon` unproven; whether `addIcon` replaces an existing same-named icon; how the marker's position reaches Flash | `marker-api.md:7,367,550`; `hud-marker-seam.md:13` | ghost markers / HUD | static |

### 12.7 Method and ledger residue that is still live

| id | what is unknown | source | why it matters | cost |
|---|---|---|---|---|
| R-1061 | **RES-1 still open**: there is no mod-side retry in `ResolveEntityById`, and the decision was never re-verified | `AUDIT-REGISTER.md:165` | entity resolution failures | static |
| R-1062 | **HO-4 argument order still unproven** — an inverted pair would also read 0 | `AUDIT-REGISTER.md:60` | the same item as OPEN row O10 | run |
| R-1063 | Wire audit: whether the apply path **bounds `key`**, and whether gating really lives in `phase1.cpp` | `wire-audit.md:211` | a malformed message could index out of range | static |
| R-1064 | `NET_ENTITIES_TTL_MS = 3000` residuals unproven to matter | `QA-T4-verification.md:52` | entity expiry | static |
| R-1065 | `ProbeIdentityOnce`'s internal guard was not read and its cost N was not measured; `rickenfield` is dead (captured, never applied) | `perf-budget.md:91,269` | silent cost and dead code | static |
| R-1066 | `ShipSync`/`ShipGhost`/`ShipHPSync` **readers not located**; the run-5/gate mechanism is unproven | `release-ini-two-machine.md:290`; `TWO-MACHINE-RUNBOOK.md:378` | two-machine verdict validity | static |
| R-1067 | The two-copy soak is the top unproven item by the project's own words | `integration-run-2026-11-21.md:36`; `guest-crash-2026-11-21.md:85` | now covered operationally by I-209 | run |

## 13. Unmerged work that may already answer some of the above

**Check these BEFORE deriving anything from scratch.** Thirteen branches are not merged into `feat/integration-1121`,
and several carry evidence that closes items in §1, §4 and §12.

| id | what may already be answered | where | closes |
|---|---|---|---|
| R-1101 | Guard **alert state S4** — "world detection state…" evidence on branch `re/guard-alert-apply` (`ref/AC4Coop-alertapply`, `d47a015`) | harvest that branch's evidence | may answer **R-101 / R-102** |
| R-1102 | Spawner attribution — "record Track A's attribution of the 7792…" on `re/guard-spawn-probe` (`ref/AC4Coop-guardspawn`, `e8daced`) | harvest | may answer **R-1001 / R-1003** |
| R-1103 | Humanik **H1/H2 probe spec** on `re/humanik-ik-s2` (`5f3ad88`) | harvest | may answer **R-1035** |
| R-1104 | Conflict-gate probe findings on `re/conflict-gate-probe` (`b9cd5ab`) | harvest | may answer parts of **R-304 / R-305** |
| R-1105 | Correctness findings in the two review branches (`docs/review-phase1-a`, `-b`, 51 findings) that are themselves unknowns | triage | adds rows here |
| R-1106 | `fix/shipmirror-v2` — a **second** proxy-building route ("ShipMirrorV2 - build proxies through…") whose relationship to `ShipMirrorInstantiate` is undocumented | compare the two | may invalidate **R-1013** assumptions or supersede the current route |

**Rule:** an unmerged branch is not evidence until its claims are quoted from the branch and re-verified against the
binary or a log. It is a lead — the same status as an X360 PDB name.

## 14. Triage outcome, 2026-11-23 — supersedes §13

All 13 branches were inventoried against HEAD (`c2e2167`), and the four evidence branches were read.

### 14.1 Items this closed or narrowed (do not work these as written above)

| id | new status | source |
|---|---|---|
| **R-1001** | **CLOSED (static)** — all four `SpawnEntityParams`-family classes' spawn method read: slot 31 → `sub_46D8E0` → builder `vt[0x44]` = `0x5FAC00` (`BuildEntityWithSelector`). Its live **guard-type** claim still `VERDICT: FAIL` — no soldier was ever spawned (`soldier=0`) | `re/guard-spawn-probe`, `guard-spawn-route-2026-11-12.md:17-19` |
| **R-305** | **ANSWERED (mechanism)** — guards need a fight-trigger stimulus (257/135/8) whose source is the target; the puppet emits ~1 per run against the player's ~200. Reposting `PuppetFightStim` restores fighting; stopping it stops attacks | `re/conflict-gate-probe`, `conflict-gate-2026-11-17.md:191-192`, PASS n=1 |
| **R-101** | **NARROWED, reframed** — the alert state is **per-world, not per-guard**: statechart at `*(world+0x8E0)`, bit array `+0x40`, 121 descriptors init in `sub_1786BE0`; predicates `IsInConflict 0x1013BA0`, `IsInvestigating 0x1013D20`, `IsAlerted 0x1002E20`; pointer-assignment writers `sub_17DA860` / `sub_17D5500` write `owner+0x8E0`. The alert-state *value* writer is still unfound. **Do not write it on the guest** | `re/guard-alert-apply`, `guard-alert-apply-2026-11-13.md:17-22,111-112` |
| **R-102** | **NARROWED** — `CharacterAI+0xA0` is the **reaction-stack top**, push `sub_154D2E0` / pop `sub_154D370`; it reads **14 in both fight and search**, so it is not a fight/search discriminator | same doc `:30-31,234` |
| **R-1003** | **NARROWED** — resolver is `RowSelector` (class-info `0x27B0BD0`, `Duplicate 0x7A3BD0`, builder handle at `sel+0x10`); insert is `World::AddEntity 0x70E860` / `RemoveEntity 0x70E880`. The manager that *reads* spawn records is still unlocated | `re/guard-spawn-probe` |
| **R-1035** | **NARROWED** — the H1/H2 probe spec exists (S1-S9 / A1-A7 / C1-C3 / E1-E2 with chains and a decision rule); kind 1, writers of `+0xF0`, and job-graph-on-a-copy remain UNVERIFIED | `re/humanik-ik-s2`, `humanik-ik-2026-11-13.md` §9 |
| **R-304** | **UNTOUCHED** — no branch analyses `AttackForward` | — |

### 14.2 Branch verdicts

| branch | verdict | evidence |
|---|---|---|
| `docs/pose-sync` | **HARVEST** — new lane: F3/M2.b **pose parity by bone name** (`crc32(HumanIK name)` → `sub_44DB80`), never by bone index. Doc-only, zero conflict, SP-only receipts absent from HEAD | `docs/design/pose-sync.md` |
| `docs/review-phase1-a` / `-b` | **HARVEST + TRIAGE** — `docs/reviews/phase1-review-part1/part2-2026-11-14.md`, absent from HEAD | I-901 |
| `fix/shipmirror-v2` | **DELETE, port one function** — same `0x00527BA0` call HEAD uses (`phase1.cpp:3474`), but **older** (11-12…11-14 vs HEAD 11-21/22), opt-in (`ShipMirrorV2=0`), no evidence file, no `WalkNullGuard`/`+0x159` defence. Unique asset: read-only `ShipV2LogC1` | I-918 |
| `feat/enemy-placement` | **CHERRY-PICK only** — `GuardPlace` already in HEAD (`phase1.cpp:6888`, `b76ae83`); missing `src/puppet_listener.*`, `tools/placement_moves.py`, `corrections-2026-11-16.md`, `unverified-sweep-2026-11-16.md`. Do not merge its 92 commits | inventory |
| `feat/ship-coop` | **MERGE or CHERRY-PICK** — `PlayerFrameFallback` is an absent lane: at the wheel (ctx 25, verified live) the player's `Human` update stops reaching the frame hook, so player work runs from other Humans' updates after 100 ms silence. Built, **not live-verified**. Touches `net.cpp` + `phase1.cpp` → HIGH conflict | inventory |
| `feat/live-tests` | **CHERRY-PICK** — build level `1.05` → **`1.08`** (md5 `2058342866688f780c8b34526a65bc35`). HEAD still says 1.05 *and* warns a 1.08 install is a mismatch, while pinning the 1.08 hash — verified 11-23 | I-919 |
| `feat/ship-fields` | **ARCHIVE** — `HelmBoth` / `BoardingForce` / `[Nav]` absent from HEAD, but HEAD owns the area with `ShipTuning`; do not merge blind | inventory |
| `re/conflict-gate-probe` | **HARVEST DOCS** — 99-commit superset of `enemy-placement`; result and flags already in HEAD (`guard_poi.cpp`); only `src/conflict_probe.*` is unique | inventory |
| `re/guard-alert-apply`, `re/humanik-ik-s2`, `re/shipmirror-crash` | **HARVEST** — doc-only, no conflict files; `re/shipmirror-crash` also repairs a **dangling citation** (HEAD cites `shipmirror-crash-static-2026-11-13.md (5741a31)`, which is not in HEAD) | inventory |

### 14.3 New RE items from the triage

| id | what | source | cost |
|---|---|---|---|
| R-1107 | **Pose parity by bone name** — does `crc32(HumanIK name)` resolve per rig through `sub_44DB80` on both machines, stably across two processes? Design is static SP-only; nothing verified live | `docs/pose-sync` | both |
| R-1108 | Does the engine-instantiate clone **own** a render/level instance (`X+0x134`)? Code admits `[UNVERIFIED]`; the 22-min zero-null-hit soak is indirect. **Deciding experiment:** `ShipMirrorInstantiate=1, WalkNullGuard=0, ProxySkipWalk=0` — survives ⇒ clone owns it and the guards are redundant; faults at `0x75a1f8` ⇒ the guards are carrying the route | `phase1.cpp:3477` | run |
| R-1109 | `ShipV2LogC1`'s two facts: does `ActionComponent+0x24` point at the holder's **own** `SkeletonComponent`, and is the skeleton's rig pointer built? | `fix/shipmirror-v2` | run |
