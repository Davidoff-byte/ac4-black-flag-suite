# Plan closure audit v3 — `PLAN-STATIC-WORK.md`

**v3 supersedes v2 (`ops/PLAN-CLOSURE.md`).** v2 is **not** deleted; it stays as the record of the
state before the post-v2 evidence landed. Nothing is re-scored upward without a verdict line.

**v3.1 (2026-11-08, later the same day): the table is reconciled against the `ref/AC4Coop` commit log.**
One row changes — A28, from OPEN/spec-only to CLOSED-CODE — because the commit that implements it
(`590f68f`) post-dates the evidence set v3 read. See "Audit reconciliation v3.1" below and the corrected
count at the end. No row moved to CLOSED-EVIDENCE: **a commit is the authority for code existing, never
for behaviour being observed.**

Scope unchanged: F1–F6, D1–D6, N1–N7, E1–E5, C1–C3, O1–O2, H1–H3, X1–X24 = **56 targets** plus
**A25–A28** = **60 targets**.

Read for this pass: `PLAN-CLOSURE.md` (v2), `STATUS-TRUTH.md`, `EVIDENCE-INDEX.md`,
`PROTOCOL-LEDGER.md`, `GATES.md`, and the post-v2 evidence set named per row
(`ghost-liveness-r4`, `resolver-shortcircuit`, `id-width-audit`, `ship-class-index`,
`ship-type-raiser`, `ship-type-object`, `ship-max-upgrades`, `class-hint`, `sail-sync-spec`,
`sail-angle-billow`, `deck-placement`, `scope-line-semantics`, `log-provenance`,
`proxy-source-fix-spec`, `proxy-review-f5ec107`, `session-diff-review`, `chunk-reassembly-m1`,
`hostileonly-fix-spec`, `units-integrity`, `verify-00C4F2A0`, `double-base-add`,
`naval-invisible-flag`, `culling-flag-writer`, `entity-hide-seams`, `spawn-params-lead`,
`scripted-spawner`, `entity-child-list`, `on-ship-transforms`, `enemy-spawn-parity`,
`perception-*`, `objective-identity`).

Rules applied (unchanged from v2): a target is closed only if an artifact answers **that target's own
deliverable**; a probe plan is not a result; **a code path is not a run**; **a spec is not a result**;
negative verdicts are quoted; an evidence file that is itself PARTIAL/UNPROVEN is CLOSED-NEGATIVE at
best, never a positive.

---

## Closure table (v3.1)

| id | status | closure (file / commit / quoted verdict) |
|---|---|---|
| F1 | CLOSED-EVIDENCE | `class-info-map.tsv/.json`, `class-census.md`, `crc-name-oracle.md`. Hide follow-up negative: `entity-hide-seams.md` — "**no usable hide seam was found. F1 stands as mitigation-only.**" |
| F2 | CLOSED-NEGATIVE | `component-type-ranges.md` — "does not encode component families" |
| F3 | CLOSED-EVIDENCE | `entity-id.md` (accessor + collision proof). Widths audited: `id-width-audit.md` — "**SAFE = 25, RISK = 6, BROKEN = 0**" |
| F4 | CLOSED-CODE | `ops/tools/wire_model_test.py`; `session-diff-review.md` — oracle "was **executed** and **PASSES**" (49 fields, 576 B, `shipMaxHP` @556) |
| F5 | CLOSED-EVIDENCE | `ghost-gating-maxhp-and-calls.md` Part C; 67d039a/472ef95 |
| F6 | CLOSED-NEGATIVE | `ship-spawn-path.md` §4 + `naval-insert-path.md` (no archetype table). Route exhaustive — see N1 |
| D1 | CLOSED-CODE | `ghost-identity-by-proxy.md` + `-implementation.md`; c2fdacc. Implementation `f5ec107` reviewed: "**BLOCKER=0, MAJOR=4, MINOR=6, NIT=5**" — the four MAJORs' **code** landed at `cb78403` (v3 said "no fix landed"; superseded — see the reconciliation section). Residual: MAJOR M4's F-E survival gate is a probe, not a patch |
| D2 | CLOSED-EVIDENCE | `gc-lship-construction.md` + `ghost-gclship-substitution.md`; be70248 raw write |
| D3 | CLOSED-EVIDENCE | `puppet-validity-and-keys.md`; `ghost-gating-maxhp-and-calls.md` |
| D4 | CLOSED-EVIDENCE | `puppet-validity-and-keys.md` (call-site list, objId conversions) |
| D5 | CLOSED-CODE | bfc5423 removed file; no `ship_sync*` remains (residual: no `docs/dead` note) |
| D6 | CLOSED-EVIDENCE | `puppet-validity-and-keys.md` key table; a9f6a31/cee0cac rebinds |
| N1 | CLOSED-NEGATIVE | `ghost-identity-by-proxy.md` §0 (4 class-create routes dead) + `spawn-params-lead.md` ("**No character class-info pointer exists anywhere in the image**") + `scripted-spawner.md` ("**There is no spawn virtual**"). **Reinforced in v3** by `ship-class-index.md` (index UNPROVEN), `ship-type-raiser.md`, `ship-type-object.md` — "**No - the mod cannot read `shipType` from a live ship today, by any proven chain.**", `class-hint.md` (child count "**not usable as a class hint today**") |
| N2 | CLOSED-EVIDENCE | `ghost-gating-maxhp-and-calls.md` Part A |
| N3 | **CLOSED-CORRECTED** | v2 had mode `+0xBC` PROVEN, "angle NOT IDENTIFIED". `sail-angle-billow.md` — "Status: **angle = y** (found, but as a *computed, unstored* quantity — two different normalisations)"; persisted scalars are `+0xC4` and `+0x124`. Premise ("there is a sail-angle field to transmit") is wrong; the syncable state is mode + effectiveness scale (`sail-sync-spec.md`) |
| N4 | CLOSED-NEGATIVE | `boarding-trigger.md:161` "Not forceable by writing hull or distance" (PARTIAL; predicate unproven) |
| N5 | CLOSED-EVIDENCE | `ship-despawn-and-damage-event.md` (removal path; entity not freed) |
| N6 | CLOSED-NEGATIVE | `ghost-gating-maxhp-and-calls.md:94` "Decision: send max HP: no" |
| N7 | CLOSED-EVIDENCE | `ship-despawn-and-damage-event.md` (`ShipDamageEvent`; PARTIAL as a sync primitive) |
| E1 | CLOSED-CODE | `faction-and-roles.md`; receipts 17114C0/1711500/1719FF0/171A040/133A4C0 |
| E2 | CLOSED-EVIDENCE | `faction-and-roles.md` (fighter-role enum, 10 roles) |
| E3 | CLOSED-NEGATIVE | `enemy-spawn-parity.md:208` registry-not-allocator; reinforced by `spawn-params-lead.md` / `scripted-spawner.md`. v3 correction carried: `units-integrity.md` corrects the `00527BA0` description that `enemy-spawn-parity.md` relied on — the negative is unaffected (it never rested on that name alone) |
| E4 | CLOSED-NEGATIVE | `skeleton-map.md` — "index → bone is per-archetype, not global" |
| E5 | CLOSED-EVIDENCE | `perception-predicate.md`, `perception-manager-step.md`, `-candidate-loop.md` |
| C1 | CLOSED-EVIDENCE | `character-health-setter.md`: `SetLife` 0x19FB4C0, int16 life `+0x5C` |
| C2 | CLOSED-EVIDENCE | `kill-relay-and-combat-aliases.md`. **Implementation is SPEC-ONLY** (`c2-implementation-spec.md` — "design only. No code changed"), proto **12** (`PROTOCOL-LEDGER.md`) |
| C3 | CLOSED-EVIDENCE | `kill-relay-and-combat-aliases.md` (alias table) |
| O1 | CLOSED-EVIDENCE | `mission-manager-map.md` (struct map + UNPROVEN list) |
| O2 | CLOSED-EVIDENCE | `mission-manager-map.md` + `objective-event-payload.md` (PARTIAL: envelope decoded, payload partial) |
| H1 | CLOSED-EVIDENCE | `marker-api.md` — "mechanism proven; one semantic gap" |
| H2 | CLOSED-EVIDENCE | `marker-api.md` (argument order proven; constants UNPROVEN) |
| H3 | CLOSED-CODE | shares D1: `GhostSuppressPlayerMarker`, c2fdacc |
| X1 | CLOSED-EVIDENCE | `pad-and-input.md` |
| X2 | **CLOSED-CORRECTED** | `entity-child-list.md` dissolves the premise (`+0xDB` is a component cache, not a child list) — world-space is the correct payload. **v3: the last residual is now closed negative** — `deck-placement.md`: "**No function that composes one of these into world space was located.**" No deck index / deck name / ship handle in the base class; `world = shipM * local` is a data-layout match, UNPROVEN. Per-frame mod-side ship-local placement stands as the design |
| X3 | CLOSED-CODE | `selection-budget.md` + `selection-policy-spec.md`; phase1.cpp:3221 deterministic |
| X4 | CLOSED-EVIDENCE | `wire-audit.md`; join proto line cb40135 |
| X5 | CLOSED-CODE | `world-transitions.md`; fa93025. v3.1: the gate gained a second condition at `9f73ac5` — "live iff last ship-state apply < 2s AND world matches; clear to 0 otherwise"; still unrun |
| X6 | CLOSED-EVIDENCE | `guard-and-exception-policy.md`; c718e92 |
| X7 | CLOSED-CODE | `EVIDENCE-INDEX.md` rebuilt: "CURRENT 83 · SUPERSEDED 6 · WITHDRAWN 1 · HISTORICAL 23 — 113 rows, 113 files on disk, 0 duplicates". The v2 index regression is verifiably closed. Residual: index rows lag the newest post-v3 files |
| X8 | CLOSED-EVIDENCE | `RELEASE-PROFILE.md` + `release.ini` |
| X9 | CLOSED-EVIDENCE | `character-health-setter.md`: life<0 = dead |
| X10 | CLOSED-EVIDENCE | `water-height.md`; fa93025 (engine query NOT FOUND — a negative, not a positive) |
| X11 | CLOSED-EVIDENCE | `ai-alert-state.md` — "state field found: n (one candidate, unproven)" |
| X12 | CLOSED-EVIDENCE | `perf-budget.md` |
| X13 | CLOSED-CODE | `wire-audit.md`; bfc5423 kind whitelist |
| X14 | CLOSED-EVIDENCE | `INI-KEYS.md` + `release.ini`. v3.1: the `HostileOnly` gap is **closed in code** at `590f68f` — the key is now printed in the `[Sync] scope` line (with `hostile/unknown/captures/sentPerCap`), so a capture can testify to it. No capture since, so it is testifiable, not testified to |
| X15 | CLOSED-EVIDENCE | `mtu-fragmentation.md` + `_mtu_probe.py` |
| X16 | CLOSED-EVIDENCE | `entity-id.md`; fa93025. v3: `ghost-liveness-r4.md` refutes R4 — minted ids **do** resolve, so the liveness gate is sound by construction |
| X17 | CLOSED-EVIDENCE | `authority-model.md` |
| X18 | CLOSED-CODE | `wire-audit.md`; bfc5423. v3: `ledger-claim-verification.md` — "an unknown kind is rejected LOUDLY", but a proto mismatch on the **player** lane is length-rejected, not named (see §7.3) |
| X19 | CLOSED-EVIDENCE | `interpolation-and-clock.md`; ship lerp landed (fa93025) but **still no live smoothness number** |
| X20 | CLOSED-EVIDENCE | `interpolation-and-clock.md` |
| X21 | CLOSED-CODE | `6d57be3` `[Health]` |
| X22 | CLOSED-CODE | bfc5423 build stamp; build_info.h |
| X23 | CLOSED-EVIDENCE | `SCENARIOS.md` (590 lines, log-line PASS rule) |
| X24 | CLOSED-EVIDENCE | `RELEASE-PROFILE.md` §C |
| A25 | CLOSED-NEGATIVE | `spawn-params-lead.md` — "the params are *data only*"; no ctor body; no character class-info pointer |
| A26 | CLOSED-NEGATIVE | `scripted-spawner.md` — "There is no spawn virtual"; reading manager "was **not located**" (route-exhaustion, not proof of absence) |
| A27 | CLOSED-NEGATIVE | `culling-flag-writer.md` §5 — "**NOT USABLE via culling, on today's evidence.**"; `naval-invisible-flag.md` — "**It has no consumer.**"; `entity-hide-seams.md` — "no usable hide seam was found" |
| A28 | **CLOSED-CODE — pending live confirmation** (v3 had "OPEN — spec only") | `hostileonly-defect.md` (three confirmed defects) is answered **in code** by `590f68f`: "A28 fix: HostilityToPlayer (0x17114C0 subject-first, UNKNOWN=0), counters before the gate, scope line gains hostile/unknown/captures/sentPerCap/HostileOnly" — default+print, predicate direction and the dead `enemies=` counter all three addressed. *(249133b: the field named here was retired; the live fields are `hostile=`/`unknown=`.)* `hostileonly-fix-spec.md` remains the design record. **Behaviour not observed:** the live oracle is a `[Sync] scope` line with `hostile=N`, N>0, and a send count equal to it; no capture on disk has one, and because `UNKNOWN=0`, a zero `hostile` has two possible causes |

---

## What changed since v2

1. **N3 CLOSED-EVIDENCE → CLOSED-CORRECTED.** `sail-angle-billow.md` finds the angle as `y`, but as a
   *computed, unstored* quantity; the persisted scalars are `+0xC4`/`+0x124`. The original deliverable
   ("a sail-angle field to put on the wire") was written on a false premise. `sail-sync-spec.md`
   therefore transmits **mode + effectiveness scale**, not angle. Recommendation stands; the target is
   answered, not abandoned.
2. **X2's last residual closed negative.** v2 left "a per-frame deck-placement query" UNPROVEN.
   `deck-placement.md` answers it: the `*GameplayPosition` classes are data records (identity
   `Transform` at `+0x10`, a `Transform*` at `+0x50` pointing at a **global** identity transform), their
   vtables are reflection/serialization, and **no world-composition function exists**. So the engine
   offers nothing to reuse — which is the *strongest* possible support for the standing recommendation
   (place the body from a ship-local coordinate each frame, mod-side).
3. **N1's negative got a third, stronger leg.** `ship-type-object.md` — "**No - the mod cannot read
   `shipType` from a live ship today, by any proven chain.**" The field lives on `S = *(E+0x0C)`, a
   per-ship *state object* reached only through the statechart, not on the entity. `class-hint.md`
   kills the child-count fallback (`+0x146` is the generic EntityGroup child-array count and is
   decremented at runtime). `ship-class-index.md` is explicitly **partial**. No status change — the
   negative is now over-determined rather than merely repeated.
4. **X16/D1 gained a refutation in the safe direction.** `ghost-liveness-r4.md`: "**Verdict: R4 is not
   real.**" A minted id (`hi == 0`) *is* registered in the id→object map, so ghost liveness via the id
   map is sound. `resolver-shortcircuit.md` bounds the remaining hazard: "**STRUCTURALLY REAL, NOT
   NORMALLY TRIGGERED**" — the per-entry scan does short-circuit, but only on an array entry with a
   null `+8`, which only the null-object path of `sub_A20230` can produce. A latent hazard, not a
   live defect.
5. **Two defect analyses became specifications, and both stay open.** `proxy-source-fix-spec.md`
   ("**spec for a later code job.** No code was changed") answers the four MAJORs of
   `proxy-review-f5ec107.md`; `hostileonly-fix-spec.md` answers A28. `chunk-reassembly-m1.md` is a
   different case — "Verdict: **M1 CONFIRMED**" is a *confirmed code defect with no fix*, not a spec.
   **v3.1 note:** both of those "no code" statements are now historical — `cb78403` and `590f68f`
   landed the code; only the observations are missing.
6. **Two log-level corrections landed after v2.** `scope-line-semantics.md` — "SETTLED from source.
   **Our reading of `sent=` was wrong.**"; `log-provenance.md` — the `sent` cap has been in force since
   `7614bb7`, yet four of eight captures print `sent` above it, so "the stamp is refuted by the same
   file it heads, so no build can be assigned to them". Both are carried into `STATUS-TRUTH.md` §7.3.
7. **No target was upgraded by a spec, and none by code.** GhostProxy (`f5ec107`), the proto-11 batch,
   `c3ca579` size-mismatch naming and `apply` fixes are code; they change §3 of STATUS-TRUTH, not the
   closure table.
8. **v3.1: one target was upgraded by code — A28 → CLOSED-CODE (`590f68f`).** Everything else in the
   commit log changes `STATUS-TRUTH.md` §3/§4, not a closure status. Full mapping in
   "Audit reconciliation v3.1" below.

---

## Residuals (closure is not "everything proven")

- **N3** — angle is unstored; a peer must transmit mode + scale, and the ghost's visual sail angle is
  then engine-derived. Live visual parity unmeasured.
- **N4** — negative, but the polled predicate is unproven (file status PARTIAL).
- **H1/H2** — mechanism and argument order proven; constants 8/100/7/1 unproven.
- **O1/O2** — struct map exists; `objective-event-payload.md` is PARTIAL (envelope only).
- **N1** — no class-id spawn path; by-proxy duplication is the shipped route.
- **X2** — no engine parent, no composition function; `Hierarchy`-level parenting remains unproven (and
  is now unmotivated — nothing would use it).
- **X16** — audit closed; code adoption partial (ghost id liveness only).
- **D5** — file deleted, no `docs/dead/` note; `COOP-MAP.md`/`COOP-FEATURES.md` still call
  `ship_sync.cpp` "reference only".
- **E3** — route exhaustion, not a proof that no consumer manager exists (`scripted-spawner.md`: the
  manager "was **not located**").
- **X7** — index is 1:1 at 113 files but does not yet carry rows for the v3-era files.
- **A28 (v3.1)** — code landed, no observation: the `hostile=N`, N>0 line has never been captured, and
  `UNKNOWN=0` means a zero `hostile` cannot distinguish "no hostiles" from "all unknown".

---

## Still genuinely open (v3.1 — corrected against the commit log)

1. **A28 `HostileOnly` — CLOSED-CODE at `590f68f`, pending live confirmation.** The three defects in
   `hostileonly-defect.md` are answered in code: "A28 fix: HostilityToPlayer (0x17114C0 subject-first,
   UNKNOWN=0), counters before the gate, scope line gains hostile/unknown/captures/sentPerCap/HostileOnly"
   — default+print, predicate direction and the dead `enemies=` counter. What is still missing is the
   **observation**: a `[Sync] scope` line with `hostile=N`, N>0, and a send count equal to it. Because
   `UNKNOWN=0`, a zero `hostile` has two possible causes.
2. **No live run at PROTO 11 — unchanged, and now the only gate that matters.** The proto-11 surface is
   code-only: `172a078` "PROTO 11: chunked entity transport (<=1400B, per-seq reassembly), worldId on the
   entity lane, hullHP+EF_HULLHP removed (EntityState 52B, EntityPacket 6672)" and `5f4b1a5` "PROTO 11:
   add PlayerState.shipMaxHP (GcLShip+0xB4) for proxy ship selection; sizeof 560->576". `[Net] Enabled=0`
   in the shipped ini. Gate **D-01/G3** is still `FAIL` — `JOURNAL-2026-11-08.md`:
   "| D-01 two-machine | FAIL | FAIL (needs a second machine) |".
3. **GhostProxy — CLOSED-CODE at `cb78403`.** v3 wrote "4 MAJOR open, fix spec written, nothing
   landed"; the commit lands MAJOR M1–M3 and the code half of M4 (id-based source ring, consume only
   after a successful duplicate, ghost exclusion, dead filter, checked max write + read-back,
   time-based backoff). **Still open:** the F-E survival gate, which the review records as "neither run
   nor mitigated" — a probe, not a patch.
4. **Session diff review — CLOSED-CODE.** `f0128e8` "M1 fix: wraparound-safe SeqDiff, DEC_STALE
   dropped before reset, DEC_MASK clears the set, ENTITY_CHUNK_MAX_TOTAL 16->12 with static_asserts
   (receiver-only)" closes **MAJOR M1 and MINOR m5**; `b120cfc` "review minors: ghost HP reset on
   exception paths, Coop:Probe split from Coop:Diag, marker fallback logs+clears kind, worldId==0
   becomes DEC_WORLD after first verified match" closes **m1–m4**. No capture shows the new paths; the
   `DEC_STALE` branch has never been seen live.
5. **M1 chunk reassembler — CLOSED-CODE at `f0128e8`**, `net.cpp` only (+34/−4). Unexercised.
6. **Sail sync** — spec only; forces proto **14** (`sail-sync-spec.md` §7 order: prove locally first,
   then bind with the write disabled). Cannot be verified before (2).

---

## Audit reconciliation v3.1 — the commit log against this table (2026-11-08)

v3 was produced by reading **documents**. The rule used below is stated once and applied everywhere:
**the commit log is the authority for "code exists"; an evidence file is the authority for "behaviour
observed"** — no row moves to CLOSED-EVIDENCE on the strength of a commit.

| commit | quoted subject | document item it closes | what a commit cannot supply |
|---|---|---|---|
| `f0128e8` | "M1 fix: wraparound-safe SeqDiff, DEC_STALE dropped before reset, DEC_MASK clears the set, ENTITY_CHUNK_MAX_TOTAL 16->12 with static_asserts (receiver-only)" | `session-diff-review.md` **MAJOR M1** (a chunk set resets on an older seq) + **MINOR m5** (the 16-chunk silent bound) | no run at >1400 B with induced loss; the **`DEC_STALE` branch has never been seen live** |
| `590f68f` | "A28 fix: HostilityToPlayer (0x17114C0 subject-first, UNKNOWN=0), counters before the gate, scope line gains hostile/unknown/captures/sentPerCap/HostileOnly" | **A28** — all three defects: default-not-printed, wrong predicate direction, `enemies=` dead counter | the **live oracle**: `hostile=N`, N>0, send count equal to it |
| `cb78403` | "GhostProxy fixes: id-based source ring (no pointer ABA), consume only after successful duplicate, 250ms-2s backoff, ghost exclusion, dead filter, checked max write + read-back, log-nearest-tier matching" | `proxy-review-f5ec107.md` **MAJOR M1, M2, M3** + **M4's code half**; also m1 and m5 | **M4's other half**: the F-E survival gate is "neither run nor mitigated" |
| `b120cfc` | "review minors: ghost HP reset on exception paths, Coop:Probe split from Coop:Diag, marker fallback logs+clears kind, worldId==0 becomes DEC_WORLD after first verified match" | `session-diff-review.md` **MINOR m1–m4** | no capture shows `Coop:Probe` invoked or a `DEC_WORLD` decision |
| `c3ca579` | "net: name the player size-mismatch path (one-shot log + sizeMismatch stat on [Net] and [Health]); fix stale 560 comment" | the **anonymous-reject finding** — `STATUS-TRUTH.md` §7.3 and `PROTOCOL-LEDGER.md` §4.4 | no capture on disk contains `SIZE MISMATCH` or a non-zero `sizeMismatch` |
| `9f73ac5` | "ghost sync latch: live iff last ship-state apply < 2s AND world matches; clear to 0 otherwise (rendered, not driven); one-shot reason log" | `ghost-vanish-diagnosis.md` finding (a) — the latch whose last value "**freezes at 1**" — and the X5 gate | no run separates a stuck latch from a despawn; the one-shot reason line has never been captured |
| `172a078` | "PROTO 11: chunked entity transport (<=1400B, per-seq reassembly), worldId on the entity lane, hullHP+EF_HULLHP removed (EntityState 52B, EntityPacket 6672)" | the proto-11 **code** half of `STATUS-TRUTH.md` §3 | `[Net] Enabled=0` in the shipped ini; no v11 link |
| `5f4b1a5` | "PROTO 11: add PlayerState.shipMaxHP (GcLShip+0xB4) for proxy ship selection; sizeof 560->576 (16-byte alignment, verified with class layout)" | F4's oracle field (`shipMaxHP` @556, 576 B) and the proxy selector's input | `shipMaxHP` decode/apply in co-op is unmeasured |

---

## Count (corrected, v3.1)

`closed=60 corrected=2 spec=0 open=0 / 60` — **0 targets unanswered by an artifact; 8 batches code-only.**

Breakdown recomputed from the 60 rows. (The v3 line's components summed to 57, not 59 — a transcription
error in the breakdown, not in the total; F4 and D1 are code rows, H3 shares D1's commit but is its own
target row, and N3/X2 are evidence-derived corrections, not a fourth class.)

- **CLOSED-CODE 13** — F4, D1, D5, E1, H3, X3, X5, X7, X13, X18, X21, X22, **A28** (new).
- **CLOSED-EVIDENCE 35.**
- **CLOSED-NEGATIVE 10** — F2, F6, N1, N4, N6, E3, E4, A25, A26, A27.
- **CLOSED-CORRECTED 2** — N3, X2, counted *inside* the evidence rows (a subset, not an extra class).
- 35 + 2 + 13 + 10 = **60**.

Deltas: vs v3 (`closed=59 open=1 spec=1`) — A28 moved OPEN/spec → CLOSED-CODE; nothing else changed.
vs v2 (`closed=59 open=1 corrected=1 spec=0`) — N3 EVIDENCE → CORRECTED (v3); A28 spec → code (v3.1).

**"Closed" still does not mean "works in co-op."** 13 rows are code, and 8 of those batches have never
been exercised. The only observations in the project are the 26 rows of `STATUS-TRUTH.md` §1, and none of
them is a v11 two-machine PASS. A spec is not a result; **a commit is not a run.**
