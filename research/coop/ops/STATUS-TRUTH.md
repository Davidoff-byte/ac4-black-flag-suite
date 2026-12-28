# STATUS-TRUTH — AC4 Black Flag co-op (2026-11-08, revised after the v3 closure audit)

The single document a new session should trust first. Built from `ops/PLAN-CLOSURE-v3.md` (**v3**;
v2 remains at `ops/PLAN-CLOSURE.md` for comparison), `ops/EVIDENCE-INDEX.md`, `ops/PROTOCOL-LEDGER.md`,
`ops/GATES.md`, the evidence files named per row, `ops/COOP-MAP.md`, `ops/COOP-FEATURES.md`,
`ops/FEATURE-QUEUE.md`, `ops/SCENARIOS.md`, and the `ref/AC4Coop` commit log. This revision folds in
the post-v2 evidence set: `ghost-liveness-r4`, `resolver-shortcircuit`, `id-width-audit`,
`ship-class-index`, `ship-type-raiser`, `ship-type-object`, `ship-max-upgrades`, `class-hint`,
`sail-sync-spec`, `sail-angle-billow`, `deck-placement`, `scope-line-semantics`, `log-provenance`,
`proxy-source-fix-spec`, `proxy-review-f5ec107`, `session-diff-review`, `chunk-reassembly-m1`,
`hostileonly-fix-spec`, `units-integrity`, `verify-00C4F2A0`, `double-base-add`, `entity-hide-seams`.
Every row quotes the evidence file's own verdict line where one exists; a claim that could not be
traced to a verdict line was **demoted, not deleted** (see §6). Nothing here is re-derived and no new
technical claim is made.

Cross-reference rules used:

- `EVIDENCE-INDEX.md` status wins: a **WITHDRAWN** or **SUPERSEDED** file is never cited as current.
- A **corpus negative** ("0 occurrences in the decompiled tree") is a statement about the tree, not an
  existence proof — `EVIDENCE-INDEX.md` §"Two traps".
- Code existing (`CLOSED-CODE`) means the code is there; it does **not** mean it ran in co-op.
- **A spec is not a result.** `proxy-source-fix-spec.md`, `hostileonly-fix-spec.md`,
  `sail-sync-spec.md` and `c2-implementation-spec.md` change what is *ready to build*, never what is
  *known to work*.
- **Index state (was an open hygiene item, now closed).** The v2 audit and the previous revision of
  this file both recorded that `EVIDENCE-INDEX.md` had no row for any post-v1 file. It was rebuilt to
  one row per top-level file: "CURRENT 83 · SUPERSEDED 6 · WITHDRAWN 1 · HISTORICAL 23 — 113 rows,
  113 files on disk, 0 duplicates". That regression is **closed** (`PLAN-CLOSURE-v3.md` X7).
  Residual: the index does not yet carry rows for the newest v3-era files, which are cited below from
  their own `Status:` headers.
- **`log-provenance.md` is on disk** (18,076 B) with a `CURRENT` row, so the `sent=` provenance chain
  no longer rests on `verdicts-from-logs.md` alone. Its finding is in §7.3.

---

## 1. Works (verified)

Traceable to a verdict line or a measured line in the named evidence file.

| # | capability | evidence file | the observation that established it |
|---|---|---|---|
| 1 | Hull HP field location: current = `*(float*)(GcLShip + 0xD0)`, max = `+0xB4` | `evidence/hull-hp-found.md` | Inverted search over vtable slots `0x1B4`/`0x1B8`: "**126 float getters**, **6 hits**, **3 distinct vtables** — and only one of them is a game-logic class with both slots populated: `GcLShip` (id 1961215795 = `crc32("GcLShip")` = `0x74E5C733`, **recomputed 2026-11-08**; size 0xB70)". Byte-verified getters `0x0121F1A0` = `D9 81 D0 00 00 00 C3`, `0x0121F170` = `D9 81 B4 00 00 00 C3`. **Limit (U7):** the object's *class* rests on the vtable-slot + allocator trail (`sub_120FD80` allocates from the `GcLShip` descriptor), **not** on decompiling `sub_1038330`; that function was never opened in IDA (`ghost-gclship-substitution.md`), so "`sub_1038330` returns `GcLShip`" remains **unverified** |
| 2 | Live confirmation of that field on every ship | `ops/FEATURE-QUEUE.md` #4 (records the run; field from `hull-hp-found.md`) | "`hp==d0` on every ship, stable per object (P1 PASS), equal across same-max instances (P5 PASS), drops only on ships fired on". P4 (forced floor) **not** run — only observed: `12000 -> 8480 -> 3000 -> 760 -> -40`, then a **different** GcLShip at 12000 after respawn |
| 3 | Wire → ghost ship object hull pipe | `evidence/ship-ghost-hp.md` | `MATCH: object 0x4381BDA0 field 0x4381BE70 = 7777.0 (vtable 0x26A34E8)` — "End-to-end plumbing therefore works: wire -> `g_ghostSyncHP` -> raw write -> `ghost+GcLShip+0xD0`". Same file's caveat: "**Nothing consumes it.** There is no health bar for a ghost ship" |
| 4 | Ghost ship is actually spawned from a peer packet | `evidence/ship-ghost-hp.md` | "`[ShipSync] auto-spawned ghost ship 336CE370`", with `decode_failures=0`, `max_seq_gap=0` |
| 5 | Faction predicate, relation arrays, entity→faction pointer | `evidence/faction-and-roles.md` | "**Bonus fact proven here:** the fast path of entity->faction is a plain field read at **entity `+0xA4`**"; "Relation-container layout - proven"; `0x133A4C0` entity→faction closed the old UNPROVEN item |
| 6 | Character health field map and `SetLife` | `evidence/character-health-setter.md` | "Field map proven by the ctor + the tiny getters that immediately follow it" (`SetLife` `0x19FB4C0`; `PLAN-CLOSURE.md` C1 records int16 life `+0x5C`) |
| 7 | Hull damage setter chain and the HP floor | `evidence/damage-formula.md` | "## 1. The setter chain (proven)"; "### 1a. The HP floor - `sub_11F7070` (proven) - why hulls never reach 0" |
| 8 | Marker chain mechanism and argument order | `evidence/marker-api.md` | L3: "**mechanism proven; one semantic gap.**"; L245: "**Argument order is proven by this body, not by annotation:**". Constants 8/100/7/1 remain UNPROVEN |
| 9 | Sail drive mode | `evidence/sail-state.md` | `+0xBC` u32, "**PROVEN** - written from the updater object each tick, branched on in three functions". Sail **angle** is `NOT IDENTIFIED` — corrected in §1 row 21 |
| 10 | Ship despawn/tombstone path (handle control blocks) | `evidence/ship-despawn-and-damage-event.md` | "Is the `GcLShip` entity memory freed by this path? **Not by this function.** It never frees the entity; it only touches handle control blocks." Entity lifetime beyond that is UNPROVEN |
| 11 | Interpolation machinery exists in code (32-entry ring, 100 ms delay) | `evidence/interpolation-and-clock.md` | "It **is** implemented — 32-entry ring, QPC timestamps, 100 ms render delay, 100 ms extrapolation cap — and it is **on by default**". Corrected defect: "wired to the player puppet only. The ghost ship drive bypasses it" |
| 12 | Deterministic selection + packet budget, as code | `evidence/selection-budget.md` + `evidence/selection-policy-spec.md` | `PLAN-CLOSURE.md` X3: "`selection-budget.md` + `selection-policy-spec.md`; phase1.cpp:3221 deterministic" (CLOSED-CODE — code, not a live result) |
| 13 | Class name ↔ class id oracle | `evidence/crc-name-oracle.md` | "every class id is `zlib.crc32(class_name)`" — the oracle that made `class-census.md` (and the `class-info-map.tsv` lookup) possible |
| 14 | Entity identity accessor + collision proof | `evidence/entity-id.md` | `PLAN-CLOSURE.md` F3 "CLOSED-EVIDENCE | `entity-id.md` (accessor + collision proof)"; §4.3 "Two bugs in the existing call (both proven, both cheap)" |
| 15 | C14 identity binding resolves every sent record (`bound == sent`) | `evidence/verdicts-from-logs.md` §1 | `[Sync] bind sent=12 bound=12 unmatched=0 meanErr=0.01 maxErr=0.13` (`phase1_log_28764.txt:289`). Narrow: that run had `rx=0`, so it is a **local binding only**, not a peer round-trip. The `sent=51 bound=51` figure in `FEATURE-QUEUE.md` #6 is **not** a success line and is **not on disk** — the only `sent=51` capture reads `sent=51 bound=0 unmatched=51` (`phase1_log_26972.txt:4135`) |
| 16 | UDP peer link carries traffic both ways between two instances | `evidence/verdicts-from-logs.md` §2 | `[Net] stats tx=0 pkt, 0 B, 0 ent  rx=4150 pkt, 1242925 B` then `tx=78 pkt, 43680 B, 0 ent  rx=196 pkt, 58702 B` (`phase1_log_26972.txt:81`, `:287`; cfg `peer=127.0.0.1 local=47801 peerPort=47802` at `:79`). `[Net] up: bound:<>` is absent from disk because it goes to `OutputDebugString` (`:78`) — a logging fact, not a link fact |
| 17 | Puppet spawn from a peer id + position mirror ~6 cm mean | `evidence/verdicts-from-logs.md` §3 | `[Net] peer in world (id=000000029816CCA1) -> spawning puppet (try 1)` / `[Net] spawn succeeded, g_puppet=3F52CD70` (`phase1_log_26972.txt:260`, `:269`); `[Smooth] frames=97 … avgD=0.0617 maxD=0.1191` (`:501`), `avgD=0.0607 maxD=0.0919` (`phase1_log_17924.txt:1254`), both under live traffic |
| 18 | World / scene gate discriminates on the peer's scene key | `evidence/verdicts-from-logs.md` §5 | `[Net] scene change: localKey=001F6C33 peerKey=00000000 -> puppet hidden` then `localKey=001F6C33 peerKey=001F6C33 -> puppet shown` (`phase1_log_26972.txt:156-157`); mismatch: `localKey=001F6C2E peerKey=001F6C2F -> puppet hidden`, `localKey=000F6C2D peerKey=001F6C2D -> puppet hidden` (`phase1_log_17924.txt:402`, `:417`) |
| 19 | **Ghost liveness via the id→object map is sound; minted ids resolve** (R4 refuted) | `evidence/ghost-liveness-r4.md` | "**Verdict: R4 is not real.** … A minted id (`hi == 0`) is registered in the id→object map" — so a ghost's minted id is not a coverage hole, and the liveness check is not chasing a phantom |
| 20 | Resolver structure: per-entry scan with a real, bounded short-circuit | `evidence/resolver-shortcircuit.md` | "**STRUCTURALLY REAL, NOT NORMALLY TRIGGERED**"; the scan is per-entry ("a mismatch advances, it does not abort") and `0xA1F160` passing the owner selector `0` returns the first entry whose `+8 == 0` — only the null-object path of `sub_A20230` can produce one. A **latent hazard**, not a live defect (see §2 note) |
| 21 | Sail angle is `y`, computed and **not stored** | `evidence/sail-angle-billow.md` | "Status: **angle = y** (found, but as a *computed, unstored* quantity — two different normalisations)"; the persisted scalars that scale billow are `+0xC4` and `+0x124` |
| 22 | `[Sync] scope … sent=` semantics | `evidence/scope-line-semantics.md` | "SETTLED from source. **Our reading of `sent=` was wrong.**" — `sent` is bounded by `maxEmit`, which is what makes §7.3's captures self-contradictory |
| 23 | Ship max hull `+0xB4` is **per-instance**, not a class constant | `evidence/ship-max-upgrades.md` | "`+0xB4` is **per-instance, not a class constant** — proven (ctor writes a global default, the live Jackdaw holds a different value)". Whether a player *upgrade* drives it is "**NOT PROVEN**" |
| 24 | Object-id widths audited at HEAD | `evidence/id-width-audit.md` | "**Verdict: SAFE = 25, RISK = 6, BROKEN = 0.**" — no 64→32 truncation bug; six sites carry residual risk |
| 25 | `0x00C4F2A0` is a real function entry (unit/`decomp` integrity) | `evidence/verify-00C4F2A0.md` | "Status: RESOLVED. Verdict **(a) real function entry, unit valid, call site fine**." |
| 26 | Ship hides are not reachable by any flag seam found so far | `evidence/entity-hide-seams.md` | "**Result in one line: no usable hide seam was found. F1 stands as mitigation-only.**" One lead (`Graphic::UpdateEntitiesCullingFlags`) located but not resolved |

Not in this table on purpose: a run log is admitted only where its captured line states the **outcome**
(`bound==sent`, `rx>0`, `applied`, a show/hide decision) — those are rows 15–18, cited through
`evidence/verdicts-from-logs.md`. A log that only shows a code path executed is still a measurement, not
a standing verdict. Synthetic-peer records (`EVIDENCE-INDEX.md` = HISTORICAL) remain out. Rows 19–26 are
*static* verdicts (disassembly, layout, source) and are admitted as such, each with its file named.

---

## 2. Impossible or unsupported (with the reason)

| 15 | **[SUPERSEDED 2026-11-10 by rows 2/10/11 and `SPAWN-RETHINK.md` §15 (spawn verified in game); the descriptor quoted below, `0x275450C`, is the class-id FIELD - the real CharacterActor descriptor is `0x027544F8`] Enemy / guard spawn** - was: CLOSED definitively 2026-11-10 | `ops/evidence/registration-driver.md` | `sub_12350A0` is a **naval-only virtual method** (sole xref is vtable slot `0x26a1610`) that reads the entity from `this[3]`; it never builds one. The generic component-attach layer exists (`sub_507020`/`sub_506570`, 214 callers) but attaches to an *existing* entity and never mints an id or touches a registry. No character-side register-driver shape was found. Construction is available (`CharacterActor` descriptor `0x275450C`) and handle registration is available (`sub_A1EAE0`), but the **entity -> components -> world manager** step exists only for ships. A mod would have to supply its own manager, and the world's AI tick/streaming would still not know the body. |



One line each; each quotes its file. "Impossible" here means **no path was found in the binary**, or a
corpus negative that closes the route — not "untried".

| # | capability | evidence file | verdict line |
|---|---|---|---|
| 1 | **[RE-OPENED 2026-11-10: the premise "the guest has no path to a handle" is void - the puppet is a real built entity added to the world (rows 2/10/11); `perception-candidate-loop/-manager-step/-predicate.md` find no "is player" gate. Open question: does the spatial query enumerate the puppet. See FEATURE-PLAN-2026-11-10 F7 / OPEN O17] Co-op stealth** (host AI perceiving the guest's body → alert outcome) | `evidence/stealth-feasibility.md` | "the decision is **(iii) impossible**"; "the candidate supply is handle-keyed, and the guest has no path to a handle in the host's world" — structural, not tuning |
| 2 | **Spawning guards/enemies** on the guest (Phase B parity) | `evidence/enemy-spawn-parity.md` → **REQUALIFIED 2026-11-10** | **The engine DOES spawn**: the player-cached `EntityBuilder` + `RowSelector::Duplicate(0,0)` + `BuildEntityWithSelector` (RVA 0x1FAC00) + `world->AddEntity`, verified in-game 2026-10-11 (`SPAWN-RETHINK.md` §15; live code `phase1.cpp` `Phase1::TrySpawnPuppet`). The old "NOT VIABLE" verdict was about the *naive routes* (class-descriptor factory `0xA38120`, no caller-supplied class) — still true for those routes, but they are **routes that fail, not proof of absence**. UNPROVEN remains: a *guard-shaped* (non-player) body and full AI/faction/streaming membership (`AMBIENT-NPC-SYNC-PLAN.md` L269). |
| 3 | **Choosing the ghost's ship class by id / archetype** | `evidence/ship-archetype-route.md` (SUPERSEDED for the verdict by `ship-spawn-path.md` §4 + `naval-insert-path.md`) | "**NEEDS SPAWN PATH**"; "`0x503600` has no archetype argument"; "The result's identity is a copy of the source's". No archetype table exists (`0x1045D00` is a switch jump table). **Character-side route now exhaustive too** — see rows 10–11 |
| 4 | **Substituting a ctor-built `GcLShip`** into the ghost | `evidence/ghost-gclship-substitution.md` | "**LINK FOUND — yes. SWAP SAFE — no, not on today's evidence.**" Consumers call `sub_1038330(entity, 0)` fresh; worst case `+0x570` resolves to the *player's* health component. Shipped workaround: raw field write (`be70248`) |
| 5 | **[SUPERSEDED 2026-11-12/13 - boarding IS forceable] Forcing a boarding** | `evidence/boarding-trigger.md` (superseded by `evidence/RUN-2026-11-12-F8-boardable.md` + `evidence/boarding-enable-2026-11-10.md`) | Old verdict "Not forceable by writing hull or distance" is withdrawn: SetBoardable `sub_1207960(sub_FB3220(ship,0),1)` plus hull set to 5 % through the engine setter binds event #95 and the game's own BoardingCondition becomes true (self-running test PASS, user boarded in game, solo). Open: thresholds other than 5 %; co-op mirroring (OPEN O11) |
| 6 | **Skeleton / bone index mapping** (index → bone, globally) | `evidence/skeleton-map.md` → **superseded for the verdict by `evidence/ac4-bone-name-map.md`** | **REQUALIFIED 2026-11-10: the impossibility was the method, not the engine.** The old verdict ("index → bone is per-archetype, not global"; parent links agree 27 % between two human rigs) was measured on the **7-byte per-bone entry array** and a **printable-string sweep** — and a table keyed by a 32-bit hash is invisible to both. AC4 does have a bone **name map**: rig object `+0x128` → descriptor, sorted 8-byte entries `{u32 crc32(HumanIK name), u8 bone index, 3 pad}` at `desc+0x28` with a u16 count at `desc+0x2E` (`0xFF` = absent), resolved by `sub_44DB80` (lower_bound, 54 xrefs). CRC-32 is `zlib.crc32`; probes hit (`Head` 53, `Reference` 40, `LeftHand` 36, `Hips` 23, `RightHand` 23) with `crc32("Bone")` = 2507411529 matching the registered class id (positive control). **Index stability is therefore no longer required** — pair bones by hash per frame, never cache an index. Pose buffer: stride `0x20` float `{float4 T, float4 Q}`, `0x10` packed i16. Remaining UNPROVEN: the `this` of `sub_44DB80` (component vs `[component+0x134]`), and pose records are addressed via a **u16 offset in 12-byte node records** (`desc+0x04`), not `index*0x20` — copy per bone unless contiguity is proven |
| 7 | **Syncing guard AI alert/search state as a field** | `evidence/ai-alert-state.md` | "**Verdict: `state field found: n (one candidate, unproven)` — `syncable: c`.**" State arrives by sub-object delegation (`+0x1C`, `+0x24`) and reflection-bound property objects, not a flat enum |
| 8 | **Hiding an entity via the culling flags** | `evidence/culling-flag-writer.md` | "**NOT USABLE via culling, on today's evidence.**" No mod-addressable field, no writer, no reader; the five names are graph **node labels** resolved at graph-build time and overwritten per frame |
| 9 | **"Naval Invisible" (`obj+0x54C`) as a render hide** | `evidence/naval-invisible-flag.md` | "**It has no consumer.** … **n = 0 readers that act on the value.**"; "**'Dead toggle' is the verdict for the hide question**". The byte is real state, but effect is unobservable from native code |
| 10 | **Spawning a character body from a `Spawn*Params` blob** (`SpawnNPCParams` `0x02A19260`/`0xE4`, `SpawnCharacterParams` `0x02A191A0`/`0xE4`, `SpawnPlayerParams` `0x02A19200`/`0x100`) | `evidence/spawn-params-lead.md` → **REQUALIFIED** | "the params are *data only*" and "no ctor body for any `Spawn*Params` class" — still true. But that is a **route that fails, not proof of absence**: the working spawn is `EntityBuilder` + `RowSelector::Duplicate` + `BuildEntityWithSelector` + `AddEntity` (`SPAWN-RETHINK.md` §15, verified 2026-10-11). The `Spawn*Params` blobs were never the ingestion path. |
| 11 | **Creating a character body through `SceneSpawner` / `Spawner`** | `evidence/scripted-spawner.md` → **REQUALIFIED** | "No spawn virtual" on `SceneSpawner` — still true; `SceneSpawner`/`Spawner`/`SceneSpawningSource`/`SceneActorSource` are **authored source data**, not the ingestion path. Spawn happens elsewhere: `EntityBuilder::BuildEntityWithSelector` (slot 17, RVA 0x1FAC00) driven by a duplicated `RowSelector`. The "manager that was not located" was the player-cached `EntityBuilder` inside a `DuplicationManager` scope. |
| 12 | **[SUPERSEDED 2026-11-13 - the class IS readable] Reading the ship's runtime class** | `evidence/ship-type-object.md` (superseded by `ops/evidence/O9-O10-session2-2026-11-13.md`) | The `shipType` +0x3C8 chain is still not read, but the class index is on the ship ENTITY: `ReadShipClass` = `(*(e+0x9C) >> 9) & 0x3F` when `(f&7)==3 && (f&0x1F8)==0xE8` (`phase1.cpp:1132`). Live, solo: the host's PlayerState carried `shipClass = 7` (Jackdaw) in 3,205 datagrams while the player stood on deck, 0 before (pid 5452, build f352057). Other ships not yet observed |
| 13 | **A deck-composition function to place a body from ship-local coordinates** | `evidence/deck-placement.md` | "**No function that composes one of these into world space was located.**" The `*GameplayPosition` classes are data records: a `Transform` at `+0x10` initialised to identity, a `Transform*` at `+0x50` pointing at a **global identity transform**, and "**there is no deck index, no deck name, and no ship handle inside the base class**". Their vtables are reflection/serialization — "**No `GetWorldPosition`-like virtual was found on any of them.**" `world = shipM * local` is a *data-layout match*, marked UNPROVEN. **Recommendation stands**: place the body each frame from a ship-local coordinate, mod-side |
| 14 | **Using the sub-entity count `+0x146` as a ship class hint** | `evidence/class-hint.md` | "the `u16` at `+0x146` is the **generic EntityGroup child-array count**, not a hull-geometry field. It is copied verbatim by duplication, it is **decremented at runtime** by two proven prune routines, and **no capture has ever recorded its value per ship class** — so it is *not* proven class-deterministic and is **not usable as a class hint today**." Fallback is nearest-tier on `maxHP`, with the failure mode stated in its §5 |

**Latent hazard, bounded — the resolver.** `resolver-shortcircuit.md` records something that is *not* a
live defect and must not be described as one: the `0xA1F160` scan **is** per-entry ("a mismatch
advances, it does not abort"), but because it passes the *owner selector* `0`, the first entry whose
`+8 == 0` is returned as a hit and it "does not fall through to sources 2/3". That is "**STRUCTURALLY
REAL, NOT NORMALLY TRIGGERED**" — it needs an array entry with a null `+8`, and the only writer that
can produce one is the null-object path of `sub_A20230`. Recorded so a future ghost "spawns then
vanishes" report can be told apart from an id-map hole (`ghost-liveness-r4.md` refutes that one) — and
`ghost-vanish-diagnosis.md` is the decision tree for distinguishing them.

---

## 3. Implemented but unverified in co-op

Code exists and is committed; no two-machine run has produced a PASS line. `[Net] Enabled=0` in the live
ini (`COOP-FEATURES.md` headline), so none of these has been exercised in the deployed configuration.

| capability | state | evidence / commit |
|---|---|---|
| Damage relay (guest applies `hp` to a body) | code present, no live PASS | `FEATURE-QUEUE.md` #8: "`hp` is captured (`phase1.cpp:3091`) and transmitted (`EF_HP`), but `ApplyGuards` never writes it"; relay landed behind `DamageRelay` in `bfc5423`. Spec: `evidence/c2-implementation-spec.md` |
| Ghost hull HP (raw write at `GcLShip+0xD0`) | wire→object proven on a synthetic peer, co-op-visible result unproven | `be70248` (raw field, setter faults on a duplicated `GcLShip`); `ship-ghost-hp.md`: "a synthetic peer can prove the *wire* and the *ghost object exists*, but it cannot validate a co-op-visible result" |
| Proto-11 batch (`NET_PROTO_VER = 11`, entity chunking + `worldId`, legacy `hullHP` removed) | landed in source, no live link at v11 | `ref/AC4Coop/src/netstate.h:141`: "`static const uint32_t NET_PROTO_VER = 11; // 11: entity chunking + worldId, hullHP removed, shipMaxHP`"; `netstate.h:210` (the `EF_HULLHP` retirement note — **not** `:110`/`:182`, which the D19/U5 pass corrected; re-read 2026-11-08 at HEAD `fb82566`). Spec: `evidence/authority-model.md` §C3 "remove it, batched with the next proto bump" |
| Chunked entity transport | landed with proto 11, **never exercised** — the "entity chunking" half of the same constant; no captured `[Net]` line at v11 exists on disk | `netstate.h:141` (quoted above). Rationale in `evidence/mtu-fragmentation.md`; no live fragmentation number at v11. **The defect is fixed in code at `f0128e8`** — `chunk-reassembly-m1.md`'s "Verdict: **M1 CONFIRMED**" (the reassembler resets on an OLDER seq) is answered by a wraparound-safe `SeqDiff`, `DEC_STALE` dropped before the reset, `DEC_MASK` clearing the set and `ENTITY_CHUNK_MAX_TOTAL` 16→12 with static_asserts (`net.cpp` only, +34/−4). **Still unexercised: the `DEC_STALE` path has never been observed live, so this is code, not a result** |
| `shipMaxHP` (max-hull field) | field present in the proto-11 batch; **receiver consumption unverified** in co-op | `netstate.h` proto-11 batch (`NET_PROTO_VER = 11`, `hullHP` retired). Note this is a *field*, not a reversal of N6: `evidence/ghost-gating-maxhp-and-calls.md:94` still records "Decision: send max HP: no" for the old `hullHP` route. No captured line shows `shipMaxHP` being decoded or applied |
| Ghost identity by proxy (implementation) | code, no live run; **review fixes landed at `cb78403`** | `evidence/ghost-identity-by-proxy.md` verdict "**VIABLE WITH CAVEATS**" + `evidence/ghost-identity-implementation.md`; marker half is `c2fdacc`. Implementation `f5ec107` reviewed in `proxy-review-f5ec107.md`: "**Counts: BLOCKER=0, MAJOR=4, MINOR=6, NIT=5.**" — **MAJOR M1–M3 and M4's code half landed at `cb78403`** (id-keyed source ring, consume-after-success, ghost exclusion, dead filter, checked max write + read-back, time-based backoff); **M4's F-E survival gate is still a probe, not a patch**. Caveat C1: the source ship is not hidden (F1); C2: max hull `12000` is a bucket, so a `{float maxHP; u8 classHint;}` hint is still required to break ties |
| World / scene gate for the ghost | code + captured gate decisions (the only §3 item with outcome lines — see §1 row 18) | `fa93025` world-change gate; `evidence/verdicts-from-logs.md` §5 quotes the show/hide decisions. The gate's *decisions* are measured; the ghost's on-screen result is not |
| Marker suppression (`GhostMarkerSuppress=1`) | code, no live check | `c2fdacc` "suppress the ghost's cloned player marker via the class's own slot-3 deactivate … guarded against touching the player's marker" |
| Interpolation for ships | code, no live smoothness number | `fa93025` "lerpState for ship X/Y+quat (Z stays derived-local per authority C4)". Puppet path is the only one with any live claim |
| `Coop:Diag` console command | code landed with the batch, **no captured invocation** in `ops/evidence/` | landed-code list for the proto-11 batch; no log on disk shows it being run, so no output has been reviewed |
| Health line (`[Health]`, one line per 10 s) | code, no log on disk yet | `6d57be3` "one [Health] line per 10s (net/peer/proto/bind/ghost hp/dmgRelay/rejects/world+scene)" |
| **Size-mismatch naming** (`Net::Stats::sizeMismatch`, one-shot `SIZE MISMATCH` line, `[Health]` buffer 256→288) | landed at `c3ca579`; **no capture on disk shows the new line or the new field** | `PROTOCOL-LEDGER.md` §4.4 correction note. This is the fix for the silent-drop defect in §7.3 — until a capture exists it is code, not a result |
| **C2 `applied=0` latch / death ownership** | **spec only — no code** | `evidence/c2-implementation-spec.md`: "design only. No code changed." Targets proto **12** (`PROTOCOL-LEDGER.md`: "**12 = C2**, **13 = C2-R4 / N6** (reserved, unbuilt …), and now **14 = sail sync**") |
| **`HostileOnly` (A28) fix** | **code landed at `590f68f`, unexercised** | "A28 fix: HostilityToPlayer (0x17114C0 subject-first, UNKNOWN=0), counters before the gate, scope line gains hostile/unknown/captures/sentPerCap/HostileOnly" — the three defects of `hostileonly-defect.md` are answered in code (default+print, predicate direction, dead `enemies=` counter). `hostileonly-fix-spec.md` remains the design record. **The live oracle has not been met:** no capture shows `hostile=N` with N>0, and `UNKNOWN=0` gives a zero `hostile` two causes — see §7.2 |
| **Sail sync** | **spec only — no code** | `evidence/sail-sync-spec.md`: "**Status: design only. No code changed by this document.**" Forces proto **14**; §7 implementation order ships the tx-only step first, then the binding proof with the write **disabled** |

---

## 4. Pending code queue

| item | spec / evidence file | note |
|---|---|---|
| **Proto-11 live run (the single gate)** | `GATES.md` M1; `ops/TEST-CHECKLIST-2PC.md` | **D-01/G3 — two machines. `JOURNAL-2026-11-08.md`: "| D-01 two-machine | FAIL | FAIL (needs a second machine) |"** Nothing else on this list can be scored until it passes. It is the gate that unblocks proto-11 chunking/`worldId`/`shipMaxHP`, GhostProxy, `Coop:Diag`, ship interpolation and size-mismatch naming |
| **Deck placement (live probe)** | `evidence/deck-placement.md` + `evidence/entity-child-list.md` | Not a spec and not an engine query — there is no engine query (see §2 row 13). The probe is **ours**: does per-frame ship-local placement hold a body on a deck that is moving and rolling? Needs a run, so it also sits behind D-01 |
| **C2 implementation** | `evidence/c2-implementation-spec.md`; `PROTOCOL-LEDGER.md` (proto **12**) | Kill relay is advisory only — "cannot terminate a body" (`authority-model.md` row 16). Also owns the `applied=0` latch and the kind-4 hole decision (`PROTOCOL-LEDGER.md` §9.1) |
| **Sail sync** | `evidence/sail-sync-spec.md`; `evidence/sail-angle-billow.md`; proto **14** | **Stand-down reason:** it appends to `PlayerState`, so it cannot be validated without a live link, and the only lane that can prove it is the one the deployed ini has disabled. Its own §4.3 makes the offset assumption self-checking ("the correct outcome is to **stop**, not to write anyway"), which is why the tx-only step can ship first — but shipping is not verifying. **Gated on the proto-11 run** |
| **Live confirmation of six landed fix batches** (was: four queued jobs) | `evidence/chunk-reassembly-m1.md`, `evidence/proxy-review-f5ec107.md`, `evidence/hostileonly-defect.md`, `evidence/session-diff-review.md`, `PROTOCOL-LEDGER.md` §4.4 | **Not queued work any more — the code is on disk:** `f0128e8` (M1 + `ENTITY_CHUNK_MAX_TOTAL` 16→12), `b120cfc` (session-diff m1–m4), `cb78403` (GhostProxy M1–M3 + M4's dead filter), `590f68f` (A28 defects 1–3), `c3ca579` (size-mismatch naming), `9f73ac5` (ghost sync latch). What remains is **observation**, one captured line each: `DEC_STALE`, `hostile=N` with N>0, `SIZE MISMATCH`, a latch reason line, and the F-E survival probe. All sit behind D-01. The oracle (`wire_model_test.py`) was executed and passes, so the reviews were findings, not oracle failures |
| **Double base-add patch** | `evidence/double-base-add.md` | "**Verdict: safe to apply -- n.**" Address, calling convention **and** argument list are all wrong; the callee's object-type precondition is UNPROVEN. Do not fix one of the three |
| Selection policy with a real budget | `evidence/selection-policy-spec.md` (+ `selection-budget.md`) | spec written; `AGING_TICKS = 20 snapshots`; §11 lists UNPROVEN |
| Retired-probe deletion | no spec file located in the sources read | `cee0cac` retired the one-off probe hotkeys (F1–F10, F12); `PLAN-CLOSURE.md` D5 also records that no `docs/dead/` note was written for the deleted `ship_sync.cpp`. Queue item tracks remaining cleanup only |

Out of scope by decision, not by failure: save/load transfer (`FEATURE-QUEUE.md` #13, D-006).
**Character-on-ship transform space is no longer out of scope and no longer OPEN:** `PLAN-CLOSURE-v3.md`
scores X2 **CLOSED-CORRECTED** — `evidence/entity-child-list.md` proved `entity+0xDB` is a component
cache, not a child list, so the engine applies no parent transform; and `evidence/deck-placement.md`
now closes the last residual negatively ("**No function that composes one of these into world space was
located.**"). A world-space payload with per-frame, mod-side ship-local placement is the correct design,
for two independent reasons. Residual: `Hierarchy`-level parenting is unproven and now unmotivated.

---

## 5. What co-op can be

Two players, each seeing the other's body and ship. The guest's body is a mirrored `CharacterActor` bound
to the host's by position within 1.5 m; the ship is a duplicate of a ship that already exists, carrying
its own hull state (`GcLShip+0xD0` current, `+0xB4` max) written as a raw field and driven by the peer's
numbers. Guards and enemies are **mirrored, never spawned**: the host keeps its AI, the guest applies
state to bodies it already has, and hostility is a property write on an existing entity. There is no
stealth — the host's AI cannot perceive the guest's body, and no amount of tuning changes that while the
candidate supply is handle-keyed. Ship class IS read from the ship entity (`+0x9C`) and transmitted in `PlayerState.shipClass` (+560);
live solo receipt: the Jackdaw reads 7 (§2 row 12, O9). Whether the ghost proxy is chosen by that class
in a two-machine run is not yet measured; `+0x146` stays ruled out as a class hint (§2 row 14).
A body on deck is its **own entity**: `entity-child-list.md` shows the engine applies no parent
transform to carry it, and `deck-placement.md` shows there is no composition function to ask either — so
whoever stands on deck is placed there by us from a ship-local coordinate each frame.
This is the scope the evidence supports: a shared world with two visible actors and shared damage, not a
shared simulation, and not a stealth game.

**One former impossibility has moved (2026-11-10).** §2 row 6 was the basis for writing off **pose/animation
parity**: bones were said to be unmappable between rigs. They are mappable — by `crc32(HumanIK name)` through
`sub_44DB80`, not by index (§2 row 6). That makes a guest body that *moves like the host* a **candidate
feature** rather than an impossibility, with the caveats in `evidence/ac4-bone-name-map.md` §8 (the resolver's
`this`, and per-bone addressing via the u16 offset field). It is **not** implemented, not wired, and carries no
live evidence — it is a route that was wrongly closed, now open.

Tally, counted in one place so it cannot drift: **8 features observed working**, **5 implemented but
unobserved in co-op**, **2 specified and unbuilt** (sail sync, KIND_VANISH), and of the **6** capabilities
recorded here as impossible, **5 still stand** and **1 (pose) has been requalified** — with spawn (§2 rows 2,
10, 11) under active re-test for the same class of method error.

---

## 6. Claims that could not be traced to a verdict line

Demoted from "works" rather than argued. Each is either contradicted elsewhere, or only ever appears as
`CLOSED-CODE` with no verdict sentence in an evidence file.

Four of the original five were restored to §1 (rows 15–18) once their captured run logs were searched and
a line was found that states the outcome rather than the code path — see `evidence/verdicts-from-logs.md`
for the verbatim quotes and their caveats. One remains:

1. **"Enemy targeting / filtering — READY (gated)"** (`COOP-FEATURES.md` L58). The predicate is proven
   (`faction-and-roles.md`), but the filtering feature itself has no verdict line and is gated off.
   Reason it stays here: **no captured line**. All 196 `phase1_log_*.txt` captures from 2026-10-27 onward
   (90.8 MB) plus every file under `ops/evidence/RUN-*/` were searched; `[Sync] scope` never reports
   `enemies=n` with n > 0 — it reports `enemies=0` in all seven non-zero scope lines, and where `sent` is
   non-zero it equals `candidates` (e.g. `candidates=173 inRadius=173 enemies=0 sent=173`,
   `phase1_log_1656.txt:257`), so the enemy predicate restricted nothing. Missing observation: a
   `[Sync] scope` line with `hostile=N`, N > 0, plus a send/mirror count that equals that N. Quotes and
   the full search list: `evidence/verdicts-from-logs.md` §4. **HO-3 (2026-11-09): the `enemies=` field
   was retired from the line** - it was a dead discriminator, so the old reading above is history and
   `hostile=`/`unknown=` are the only hostile counts to check. **The old counter is a dead counter, not
   only an absent observation — §7.2.**

Method note: `EVIDENCE-INDEX.md` marks `ship-ghost-hp.md` HISTORICAL — it is cited in §1 rows 3–4 only
for the measured `MATCH` and the spawn log line, never as a standing verdict about co-op behaviour. The
same rule now governs rows 15–18: the claim is exactly as wide as the quoted line, and each line's caveat
is carried in `verdicts-from-logs.md`.

---

## 7. False claims found and corrected

Kept here so they cannot be re-introduced from an older doc. Each entry states the claim as it was written,
the line on disk that contradicts it (file:line, verbatim), and what the status is now. Full quotes and the
search scope: `evidence/verdicts-from-logs.md`.

### 7.1 C14 identity — `sent=51 bound=51` (documentation error, now corrected)

- **Was claimed:** identity binding `READY — PROVEN LIVE` on
  `[Sync] bind sent=51 bound=51 unmatched=0 meanErr=0.00 maxErr=0.00` (`FEATURE-QUEUE.md` #6;
  also quoted in `COOP-FEATURES.md`'s entity-snapshot-sync and identity rows).
- **On disk:** that string **does not exist**. The only `sent=51` capture is the opposite outcome —
  `phase1_log_26972.txt:4135` reads
  `[Sync] bind sent=51 bound=0 unmatched=51 meanErr=0.00 maxErr=0.00`.
  Three further captures have the same failure shape: `phase1_log_2348.txt:626`
  `sent=30 bound=0 unmatched=30`, `phase1_log_28684.txt:402` `sent=22 bound=0 unmatched=22`,
  `phase1_log_26264.txt:522` `sent=3 bound=0 unmatched=3`.
- **The one success:** `phase1_log_28764.txt:289`
  `[Sync] bind sent=12 bound=12 unmatched=0 meanErr=0.01 maxErr=0.13`, in a run where
  `phase1_log_28764.txt:181` reports `rx=0 pkt` and `:189` warns
  `[Net] WARNING: 10 s of tx with rx=0 - peer not running, wrong PeerIP/port, firewall, or proto mismatch`.
- **Now:** **PARTIAL (local binding proven; peer round-trip unproven)** — §1 row 15. The `51/51` wording was
  a transcription error of a `51/0` failure line, not a measurement.

> **HO-3 banner (2026-11-09).** The `enemies=` field quoted throughout this section **no longer
> exists in the code**. It was `weapon || guardIcon`, a pair of vtable ids the source declares dead,
> so every `enemies=0` below is the expected output of a dead discriminator and proves nothing about
> hostility. The live oracle for this section is now **`hostile=N`** (with `unknown=` for bodies whose
> faction will not resolve) on the `[Sync] scope` line. The quoted captures are kept as history; they
> were real output of the build that produced them.

### 7.2 Enemy targeting / filtering - `HostileOnly` never marks an enemy (LIVE DEFECT, root cause confirmed)

- **Was claimed:** "enemy targeting / filtering — READY (gated)" (`COOP-FEATURES.md` L65), on the strength
  of the faction predicate being proven in the binary.
- **On disk:** no captured run has ever selected an enemy. All seven non-zero `[Sync] scope` lines reported
  `enemies=0` (a dead counter - see HO-3 above; the field is retired and `hostile=` is the count to
  read now), and where `sent` is non-zero it **equals** `candidates`:
  `phase1_log_1656.txt:257`
  `[Sync] scope candidates=173 inRadius=173 enemies=0 sent=173 (SyncEnemiesOnly=1, SyncRadiusM=60, SyncMaxEntities=32)`,
  the same shape at `phase1_log_24472.txt:291` (`candidates=173 … enemies=0 sent=173`) and
  `phase1_log_17924.txt:266` (`candidates=131 inRadius=131 enemies=0 sent=131`). With `SyncEnemiesOnly=1`
  the enemy predicate **restricted nothing** — the send set stayed the full candidate set.
- **Disposition:** this is **not** a documentation problem. The claim stays demoted (§6 item 1) and the gap
  is an **open defect to investigate in code**: either `IsEnemyOfOwner` (`0x1719FF0`) fails at runtime, or
  `SyncEnemiesOnly` is not wired into the send-set construction, or the captured runs never had a body the
  owner is hostile to. Deciding which requires one run with `hostile=N`, N > 0 - until such a line exists,
  enemy filtering must not be described as working.
- **Root cause — confirmed** (`evidence/hostileonly-defect.md`, reviewing `ref/AC4Coop/src/phase1.cpp`
  as it stands; nothing was rebuilt or decompiled again for that pass). **Three independent defects,
  each sufficient on its own:**
  1. **The gate defaults to 0 and is never printed.** "`HostileOnly` **defaults to 0 and is not printed
     in the `[Sync] scope` line at all**"; at `phase1.cpp:8541-8542` — "**The key is not in the log
     line.**" No capture can therefore testify that it was ever on, and the non-zero `candidates=` in
     every capture proves the gate was **skipped, not failing** ("Three independent confirmations that
     the gate is *skipped*, not merely failing"). Editing the key mid-session does nothing, so a tester
     seeing "no change" has learned nothing.
  2. **The predicate is the wrong direction.** `0x1719FF0(entity)` asks "**is the entity's OWNER an
     enemy of the entity's faction**", "**not** 'is this entity hostile to the player'. Do not wire it
     as a `HostileOnly` test without …"; it returns 0 (→ "not hostile") "for essentially every ordinary
     NPC". Switched on it would **reject nearly everything**: "`not in the entity's own enemies array`
     → **false** → `continue` → the body is dropped" — a near-empty set, "and certainly not 'the
     enemies'". The mod's own comment at `3219` says the same.
  3. **`enemies=` was a dead counter (retired 2026-11-09, HO-3).** It was `weapon || guardIcon` - "two
     component vtable ids that the same file declares dead" - so it read 0 on every population
     regardless of any hostility setting. "`enemies=0` in every captured line is the **expected**
     output of a dead discriminator" and must **not** be used as the oracle for the filter. The field
     is now removed from the `[Sync] scope` line; `hostile=`/`unknown=` (A28) are the only hostile
     counts, and they are what a capture must report.
- **Ruled out at the call site:** there is **no** argument-order bug and **no** calling-convention bug
  ("There is **no argument-order bug and no calling-convention bug** at this call site"), and the
  `sent == candidates` shape is **not** a post-filter bypass. The fix is therefore code, not more RE:
  default and print the key, replace the predicate with a player-hostility test, and replace the
  counter. Until then the filter "ships off, reports nothing when on, and is counted by a different,
  dead predicate".
- **State (v3.1, corrected against the commit log):** **CLOSED-CODE — pending live confirmation.**
  `590f68f` lands the fix for all three defects — "HostilityToPlayer (0x17114C0 subject-first,
  UNKNOWN=0), counters before the gate, scope line gains hostile/unknown/captures/sentPerCap/HostileOnly".
  The default-and-print defect is gone (the key is in the line), the predicate is replaced by a
  subject-first player-hostility test, and `hostile=` is a real count taken **before** the gate rather
  than `weapon || guardIcon`. **A commit cannot supply the observation:** no capture on disk shows
  `hostile=N` with N>0, and because `UNKNOWN=0`, a `hostile=0` line now has two explanations (genuinely
  no hostiles, or everything classified as `unknown`). `hostileonly-fix-spec.md` stays as the design
  record; a spec is not a result, and **a commit is not a run**.

### 7.3 Proto mismatch on the player lane — "rejected with a version-named log" (false; drops were invisible)

- **Was claimed** (in `sail-sync-spec.md` §3.3 and implicitly in the v2 reading of the reject path): a
  mismatched proto is "rejected with a version-named log" on both lanes, and — before the correction —
  that a rejected player packet is "only counted in `g_rxRejects` via the generic `LogRejectSummary`
  path (`net.cpp:568-571`)".
- **On disk / in code:** both statements are wrong for the **player** lane. The player lane's gate is a
  **length equality** — `playerPkt = (magic == NET_MAGIC && n == (int)sizeof(PlayerState))`
  (`net.cpp:521`) — evaluated *before* the version gate, so against a build with a different
  `PlayerState` size `playerPkt` is false, `if (playerPkt && !playerOk)` cannot fire, and
  `LogProtoMismatch("player", …)` is never called. `PROTOCOL-LEDGER.md` §4.4 states the correction
  verbatim: **"(FALSE - corrected 2026-11-08 at commit `c3ca579`: the drop happened before the
  `if (playerPkt || entityPkt)` gate and incremented no counter at all …)"**, and again at §6:
  "the drop happened before the gate and incremented nothing; corrected 2026-11-08 at `c3ca579`, which
  adds the one-shot `SIZE MISMATCH` line and `Net::Stats::sizeMismatch`".
- **Why it matters:** the **rejects counter did not rise** for these drops — they were invisible in every
  counter before `c3ca579`. An operator seeing "everything rejected, no proto line" was seeing a
  symptom shape with no number behind it, and any earlier claim that a mismatch "counts in
  `g_rxRejects`" was false. Note also that `sent=` is bounded by `maxEmit`
  (`scope-line-semantics.md`), which is why the §7.4 captures could not have come from the build they
  name.
- **Now:** the drop is still **safe** — no state reaches the apply path and both lanes are dead — but the
  diagnosis is **length-shaped, not version-shaped**, until `c3ca579` lands a named size-mismatch line.
  `c3ca579` is code on disk (§3); **no capture yet shows the new line or field**, so the correction is
  not yet a measurement.

### 7.4 Captures whose build stamp is refuted by their own contents (`sent=` above the cap)

- **Was assumed:** every `phase1_log_*.txt` in the game folder can be attributed to the build stamp on
  its line ≤3, and can therefore be cited against that commit.
- **On disk:** `log-provenance.md` — "the cap has been in force since `7614bb7` (2026-10-30 11:30:43
  +0300) and is unchanged at every commit stamped on these logs and at HEAD — yet four of the eight
  captures print `sent` far above the cap. **Those captures are self-contradictory: the stamp is
  refuted by the same file it heads, so no build can be assigned to them.** Five captures are consistent
  with their stamp."
- **Now:** no claim in §1 rows 15–18 rests on any of the four refuted captures; they were already
  narrowed to specific quoted lines with their caveats. But the retired `enemies=` counter and the
  `sent=` comparisons drawn from
  those files (§7.2's `sent=173` shape) must be read as *shape* evidence — a dead discriminator and an
  unbounded-looking send — not as a measured run of a named build. **Do not attribute a behaviour to a
  build from a refuted capture.**
