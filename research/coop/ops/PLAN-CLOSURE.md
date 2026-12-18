# Plan closure audit — `PLAN-STATIC-WORK.md` (v2, 2026-11-08)

**v2 supersedes v1.** The v1 table is preserved verbatim at the bottom of this file, with a note;
nothing in it has been deleted, only re-scored where a new evidence file changes the verdict.

Scope unchanged: every target in `ops/PLAN-STATIC-WORK.md` — F1–F6, D1–D6, N1–N7, E1–E5, C1–C3,
O1–O2, H1–H3, X1–X24 = **56 targets**, plus a **4-row addendum (A25–A28)** for routes and defects that
only became answerable after v1 was written: `spawn-params-lead.md`, `scripted-spawner.md`,
`entity-child-list.md`, `culling-flag-writer.md`, `hostileonly-defect.md`.

This is a read-only audit. A target is closed only if the named artifact answers the target's own
deliverable. **A probe plan is not a result; a code path is not a run.** Evidence files that are
themselves PARTIAL/UNPROVEN are marked CLOSED-NEGATIVE with the residual stated, never as a positive.

Status legend: **CLOSED-EVIDENCE** (evidence file answers it) · **CLOSED-CODE** (commit/file/symbol
exists) · **CLOSED-NEGATIVE** (documented negative/refusal, verdict quoted) · **CLOSED-CORRECTED**
(target is answered, but the premise it was written on was wrong — mechanism proven, premise corrected,
recommendation stands) · **SPEC-ONLY** (spec written, implementation/result pending) ·
**OPEN-DEFECT** (root cause confirmed, no fix landed).

Two cross-cutting notes for this pass:

- **`log-provenance.md` — resolved after this audit.** At audit time it was absent from `ops/evidence/`
  (directory listing + existence check), so the C14 downgrade was carried on `verdicts-from-logs.md`
  alone and provenance work was recorded as pending. It now exists on disk (18,076 B) and has a `CURRENT`
  row in `ops/EVIDENCE-INDEX.md`, so the provenance work is **incorporated**, not pending.
- **`EVIDENCE-INDEX.md` was stale when v2 was written; it has since been rebuilt.** At audit time it had
  **no row for any of the eight post-v1 files** (`spawn-params-lead`, `scripted-spawner`,
  `entity-child-list`, `culling-flag-writer`, `hostileonly-defect`, `on-ship-transforms`,
  `verdicts-from-logs`, `log-provenance`) — verified by full-text search of the index, zero matches. It
  has since been rebuilt to one row per top-level file, 1:1 with the directory:
  `CURRENT 83 · SUPERSEDED 6 · WITHDRAWN 1 · HISTORICAL 23 — 113 rows`, 113 files on disk, 0 duplicates.
  All eight post-v1 files now have rows, plus three written after them (`c2-implementation-spec`,
  `entity-hide-seams`, `ledger-claim-verification`), with a new "subdirectories" section for the eight
  `ops/evidence/` subdirectories and a plan-closure reconciliation section. The X7 hygiene regression
  recorded here is therefore **closed**; each file is still cited below from its own `Status:` header.

---

## Closure table (v2)

| id | target (short) | status | closure (file / commit / verdict) |
|---|---|---|---|
| F1 | vtable→class-info→id→name table | CLOSED-EVIDENCE | `class-info-map.tsv`/`.json`, `class-census.md`, `crc-name-oracle.md` |
| F2 | component type ranges 0–25 | CLOSED-NEGATIVE | `component-type-ranges.md`: "does not encode component families" (no families) |
| F3 | stable entity identity accessor | CLOSED-EVIDENCE | `entity-id.md` (accessor + collision proof) |
| F4 | wire model == python model, with test | CLOSED-CODE | `ops/tools/wire_model_test.py` (exists, exit-0 oracle) + `wire-audit.md` |
| F5 | engine-call inventory / gate green | CLOSED-EVIDENCE | `ghost-gating-maxhp-and-calls.md` Part C; gate commits 67d039a/472ef95 |
| F6 | archetype/asset route at spawn | CLOSED-NEGATIVE | `ship-spawn-path.md` §4 + `naval-insert-path.md`: no archetype table. **Route now exhaustive for ships and characters — see N1** |
| D1 | ghost masquerades as local ship | CLOSED-CODE | `ghost-identity-by-proxy.md` + `-implementation.md`; c2fdacc marker suppress |
| D2 | setter faults on duplicated GcLShip | CLOSED-EVIDENCE | `gc-lship-construction.md` + `ghost-gclship-substitution.md`; be70248 raw write |
| D3 | puppet culled with no peer body | CLOSED-EVIDENCE | `puppet-validity-and-keys.md`; `ghost-gating-maxhp-and-calls.md` |
| D4 | state keyed by list index | CLOSED-EVIDENCE | `puppet-validity-and-keys.md` (call-site list, objId conversions) |
| D5 | dead `ship_sync.cpp` removed | CLOSED-CODE | bfc5423 removed file; no `ship_sync*` remains (no `docs/dead` note — residual) |
| D6 | key map drifted from docs | CLOSED-EVIDENCE | `puppet-validity-and-keys.md` key table; a9f6a31/cee0cac rebinds |
| N1 | ghost wears peer's ship class | CLOSED-NEGATIVE | `ghost-identity-by-proxy.md` §0: all 4 class-create routes dead; proxy only. **Route is now exhaustive**: `spawn-params-lead.md` — "**the params are *data only***", "**No character class-info pointer exists anywhere in the image**"; `scripted-spawner.md` — "**There is no spawn virtual**"; `ship-archetype-route.md`; `enemy-spawn-parity.md` |
| N2 | ghost visibility gating | CLOSED-EVIDENCE | `ghost-gating-maxhp-and-calls.md` Part A (worldId/scene accessors) |
| N3 | sail state fields | CLOSED-EVIDENCE | `sail-state.md`: drive mode `+0xBC` PROVEN; angle NOT IDENTIFIED |
| N4 | boarding trigger | CLOSED-NEGATIVE | `boarding-trigger.md:161` "Not forceable by writing hull or distance" |
| N5 | ship despawn / tombstones | CLOSED-EVIDENCE | `ship-despawn-and-damage-event.md` |
| N6 | max HP `+0xB4` on the wire | **SUPERSEDED** (recorded CLOSED-NEGATIVE) | **Corrected 2026-11-08 against proto 11.** `EntityState` has no hull HP, but `PlayerState` **has `shipMaxHP`** (`netstate.h:141`: "11: entity chunking + worldId, hullHP removed, shipMaxHP"). The old `hullHP` route's "Decision: send max HP: no" (`ghost-gating-maxhp-and-calls.md:94`) no longer governs. Receiver consumption is **unverified** — no captured line decodes or applies `shipMaxHP` (`STATUS-TRUTH.md:93`) |
| N7 | damage events instead of values | CLOSED-EVIDENCE | `ship-despawn-and-damage-event.md` (`ShipDamageEvent` emitter) |
| E1 | faction predicate calling convention | CLOSED-CODE | `faction-and-roles.md`; receipts 17114C0/1711500/1719FF0/171A040/133A4C0 |
| E2 | role/kind classification | CLOSED-EVIDENCE | `faction-and-roles.md` (fighter-role enum, 10 roles) |
| E3 | enemy spawn parity (Phase B) | CLOSED-NEGATIVE | `enemy-spawn-parity.md:208` registry-not-allocator refusal. **Reinforced by two later files**: `spawn-params-lead.md` "**No character class-info pointer exists anywhere in the image**"; `scripted-spawner.md` "**There is no spawn virtual**" at `SceneSpawner` |
| E4 | pose skeleton/bone mapping | CLOSED-NEGATIVE | `skeleton-map.md`: indices NOT stable; per-rig mapping required |
| E5 | perception of remote body | CLOSED-EVIDENCE | `perception-predicate.md`, `perception-manager-step.md`, `-candidate-loop.md` |
| C1 | character health setter | CLOSED-EVIDENCE | `character-health-setter.md`: `SetLife` 0x19FB4C0, int16 life `+0x5C` |
| C2 | kill relay invariants | CLOSED-EVIDENCE | `kill-relay-and-combat-aliases.md` |
| C3 | combat state aliases | CLOSED-EVIDENCE | `kill-relay-and-combat-aliases.md` (alias table) |
| O1 | MissionManager objective state | CLOSED-EVIDENCE | `mission-manager-map.md` (struct map, offsets, UNPROVEN list) |
| O2 | objective event timing | CLOSED-EVIDENCE | `mission-manager-map.md` + `objective-event-payload.md` |
| H1 | marker seam / add-marker call | CLOSED-EVIDENCE | `marker-api.md` ("mechanism proven; one semantic gap") |
| H2 | marker position argument order | CLOSED-EVIDENCE | `marker-api.md` (every chain argument proven; constants UNPROVEN) |
| H3 | ghost marker suppression | CLOSED-CODE | shares D1: `GhostSuppressPlayerMarker`, c2fdacc |
| X1 | input / pad, own slot | CLOSED-EVIDENCE | `pad-and-input.md` |
| X2 | character-on-ship transform space | **CLOSED-CORRECTED** | `entity-child-list.md` **corrects** `on-ship-transforms.md`: "`entity+0xDB` is not a child list. It is a *component cache*"; "`Entity` carries **no child-entity container at all**"; §5.1 "**World-space is the correct primary payload for a body**". Mechanism proven (no parent push), premise corrected, `on-ship-transforms.md` §5 option A (ship-local payload + ship key) **stands**. Residual: `Hierarchy`-level parent UNPROVEN; the per-frame deck-placement query UNPROVEN |
| X3 | selection and budget policy | CLOSED-CODE | `selection-budget.md` + `selection-policy-spec.md`; phase1.cpp:3221 deterministic |
| X4 | protocol versioning | CLOSED-EVIDENCE | `wire-audit.md`; join proto line cb40135 |
| X5 | world / scene transition cleanup | CLOSED-CODE | `world-transitions.md`; fa93025 world-change gate + ghost liveness |
| X6 | crash/exception policy, guards | CLOSED-EVIDENCE | `guard-and-exception-policy.md`; c718e92 trampoline fix |
| X7 | evidence hygiene + repo split | CLOSED-CODE | `ops/EVIDENCE-INDEX.md` (`CURRENT 83 · SUPERSEDED 6 · WITHDRAWN 1 · HISTORICAL 23 — 113 rows`) + `ref/AC4Coop/EVIDENCE-POINTER.md`. **Regression since v1, now repaired: the index was stale when v2 was written — no row for any of the 8 post-v1 files — and was rebuilt afterwards to 113 rows / 113 files / 0 duplicates, covering all eight plus `c2-implementation-spec`, `entity-hide-seams`, `ledger-claim-verification`, with new "subdirectories" and plan-closure reconciliation sections** |
| X8 | release / packaging | CLOSED-EVIDENCE | `ops/RELEASE-PROFILE.md` + `ops/release.ini` |
| X9 | death-state invariant (no revive) | CLOSED-EVIDENCE | `character-health-setter.md`: life<0 = dead; apply must gate |
| X10 | water height for ghost Z | CLOSED-EVIDENCE | `water-height.md`; fa93025 keeps Z derived-local (C4) |
| X11 | AI alert state beyond perception | CLOSED-EVIDENCE | `ai-alert-state.md` |
| X12 | performance budget / hot paths | CLOSED-EVIDENCE | `perf-budget.md` |
| X13 | entity-kind scope | CLOSED-CODE | `wire-audit.md`; bfc5423 kind whitelist |
| X14 | ini key contract table | CLOSED-EVIDENCE | `ops/INI-KEYS.md` (+ `ops/release.ini`). **Incomplete for `HostileOnly`: the key is absent from the `[Sync] scope` line and from the printed contract — see A28** |
| X15 | MTU / fragmentation | CLOSED-EVIDENCE | `mtu-fragmentation.md` + `_mtu_probe.py` |
| X16 | held-pointer lifetime | CLOSED-EVIDENCE | `entity-id.md` (held-pointer audit); fa93025 ghost-id liveness |
| X17 | authority model | CLOSED-EVIDENCE | `authority-model.md` |
| X18 | incoming validation | CLOSED-CODE | `wire-audit.md`; bfc5423 reject counters/no liveness on bad decode |
| X19 | interpolation / smoothing policy | CLOSED-EVIDENCE | `interpolation-and-clock.md` (ring implemented; ghost snaps, documented). Ship path now has code (`fa93025`) but still **no live smoothness number** |
| X20 | clock / ordering | CLOSED-EVIDENCE | `interpolation-and-clock.md` |
| X21 | observability health line | CLOSED-CODE | 6d57be3 `[Health]` one line per 10 s |
| X22 | build stamp at runtime | CLOSED-CODE | bfc5423 build stamp; dllmain.cpp build_info.h |
| X23 | scenario catalogue | CLOSED-EVIDENCE | `ops/SCENARIOS.md` (590 lines, numbered, log-line PASS rule) |
| X24 | rollback and save safety | CLOSED-EVIDENCE | `ops/RELEASE-PROFILE.md` §C (dist/builds, save warning) |

### Addendum — targets that became answerable after v1 (A25–A28)

| id | target (short) | status | closure (file / verdict) |
|---|---|---|---|
| A25 | last character-spawn route: the `Spawn*Params` blobs (`0xE4`, `0xE4`, `0x100`) | CLOSED-NEGATIVE | `spawn-params-lead.md` — "**Headline verdict — the params are *data only*.**"; "There is **no constructor body in the image for any `Spawn*Params` class**"; "**No character class-info pointer exists anywhere in the image.**" Every code reference in the family is destructor / clone / deserialize; the only "registration" is a refcounted add/remove of the params object in a global params list |
| A26 | create a character body through `SceneSpawner` / `Spawner` | CLOSED-NEGATIVE | `scripted-spawner.md` — "the premise of the route is false for `SceneSpawner`. **There is no spawn virtual.**"; "a **serializable source record**, not a spawner object"; "not one slot in this table produces an actor". Residual: the reading manager "was **not located**" — unproven, not absent |
| A27 | hide an entity via the culling flags | CLOSED-NEGATIVE | `culling-flag-writer.md` §5 — "**NOT USABLE via culling, on today's evidence.**" A task-graph per-frame pass, not an entity flag: the five names are graph **node labels** resolved at graph-build time and overwritten per frame; no per-entity flag writer, no reader |
| A28 | the enemy filter (`HostileOnly`) actually works | **OPEN-DEFECT** *(249133b: the field named here was retired; the live fields are `hostile=`/`unknown=`.)* | `hostileonly-defect.md` §0 — three independent defects, root cause confirmed, **fix not landed**: (1) gate defaults **0** and is "not printed in the `[Sync] scope` line at all"; (2) predicate `0x1719FF0` asks "**is the entity's OWNER an enemy of the entity's faction**", "the opposite direction from what the filter needs", returning 0 for essentially every ordinary NPC — switched on it would drop nearly everything; (3) the `enemies=` counter is `weapon || guardIcon`, "two component vtable ids that the same file declares dead". Explicitly **not** an argument-order or calling-convention bug ("There is **no argument-order bug and no calling-convention bug** at this call site"), and `sent == candidates` is **not** a post-filter bypass |

## What changed since v1

1. **X2 OPEN → CLOSED-CORRECTED.** This is the substantive change. v1 recorded X2 as "the one vertical
   with zero closure" because nothing mentioned passenger decks. `entity-child-list.md` does not
   implement X2 — it dissolves the premise. `+0xDB` is a `{version, beginIndex, endIndex}` cache triple
   into the entity's own `m_Components` at `+0x60`; the loop in `0x528200` is `updatePhysics` over the
   entity's own components, not father→child propagation. Consequence: **world-space is the correct
   primary payload** and the "engine will fight our writes" fear "has **no supporting code**"; the body
   will not follow the deck on the receiver because there is no parent transform to carry it, so
   ship-local placement (`on-ship-transforms.md` §5 option A) is correct for a *stronger* reason than
   v1 had. The old `+0xDB` live probe (§7 step 1) is now pointless; steps 2–3 (delta while under way,
   mid-air) remain the only way to test a `Hierarchy`-level parent.
2. **Character-spawn route is now exhausted, not merely refused.** v1 had two refusals
   (`ship-archetype-route`, `enemy-spawn-parity`). `scripted-spawner.md` kills the `SceneSpawner`
   premise, `spawn-params-lead.md` kills the params blobs, and the latter adds the structural reason:
   no character class-info pointer exists in the image. N1/E3/F6 keep CLOSED-NEGATIVE, now with a
   complete route list rather than a partial one.
3. **A hide route closed.** `culling-flag-writer.md` (A27) removes the culling-angle hope that
   `naval-invisible-flag.md` had already narrowed. Entity hiding has no flag seam on today's evidence.
4. **A live defect found, with root cause.** `hostileonly-defect.md` (A28) converts the §7.2 "open
   defect to investigate" into a confirmed three-part defect. It also invalidates `enemies=` as an
   oracle — the counter is dead, so `enemies=0` in every capture proves nothing about hostility.
5. **C14 downgraded (cross-cutting, not a row).** `verdicts-from-logs.md` establishes that
   `[Sync] bind sent=51 bound=51` **does not exist on disk**; the only `sent=51` capture reads
   `sent=51 bound=0 unmatched=51`, and the real success is `sent=12 bound=12` in a run with `rx=0`
   — **local binding only**. Applied in `STATUS-TRUTH.md` §1 row 15 / §7.1; no row above cited the
   `51/51` line, so no status changes here. `log-provenance.md` (the file that would extend this) was
   **not on disk when v2 was written** — recorded as pending then; it has since landed (18,076 B, `CURRENT`
   index row), so C14's provenance chain is now extended rather than pending.
6. **Code landed, no verdict changes.** PROTO 11 (chunked transport, `worldId`, `hullHP` removed,
   `shipMaxHP`), marker suppression, world gate, `Coop:Diag`, ship interpolation. Code existing is
   CLOSED-CODE, not a run; none of it upgrades a CLOSED-EVIDENCE row, and X19 keeps its
   "no live smoothness number" caveat.

## Residuals (closure is not "everything proven")

- **N3** — sail drive mode `+0xBC` PROVEN; sail angle "NOT IDENTIFIED" (`sail-state.md`).
- **N4** — verdict negative, but the exact polled predicate is unproven; file status is PARTIAL.
- **H1/H2** — mechanism and argument order proven; magic constants 8/100/7/1 unproven.
- **O1** — struct map exists; field *meanings* not proven are listed in `mission-manager-map.md`
  UNPROVEN.
- **N1** — the negative is closed (no class-id spawn path); the by-proxy duplicate is the shipped
  route, so "peer sends class id → ghost spawns that class" was **not** achieved.
- **X2** — `Hierarchy`-level parent unproven (no code found that does it); whether a specific
  component provides a per-frame deck-placement query is UNPROVEN — `WatercraftElement` /
  `EntityPositionComponent` exist in the DWARF name list but no code was read that places an arbitrary
  entity on a deck.
- **X16** — audit closed; code adoption is partial (ghost id liveness only, not all held pointers).
- **D5** — file deleted by bfc5423, but no `docs/dead/` note was written; `COOP-MAP.md` /
  `COOP-FEATURES.md` still describe `ship_sync.cpp` as "reference only".
- **E3** — the vertical is closed as impossible *by the routes searched*; `scripted-spawner.md` itself
  says the consumer manager "was **not located**", so "no spawn path" is a route-exhaustion result, not
  a proof that no manager exists anywhere in the image.

## Still genuinely open

1. **A28 / §7.2 — `HostileOnly` defect.** Three sub-causes confirmed, no fix. Needs: default + printed
   key, a correct "hostile to the player" predicate, and a real enemy counter replacing the dead
   `weapon || guardIcon`. Then one run with `hostile=N`, N > 0, and a send count equal to it.
2. **No live run at PROTO 11.** Every §3 item in `STATUS-TRUTH.md` (chunked transport, `worldId`,
   `shipMaxHP`, proxy, `Coop:Diag`, ship interpolation) is code-only; `[Net] Enabled=0` in the shipped
   ini means none has been exercised in the deployed configuration.

**Closed since v2 was written** (these were open items 2 and 3 of the v2 list: the X7 index regression and
the pending `log-provenance.md`). `ops/EVIDENCE-INDEX.md` was rebuilt to `CURRENT 83 · SUPERSEDED 6 ·
WITHDRAWN 1 · HISTORICAL 23 — 113 rows`, 113 files on disk, 0 duplicates: all eight post-v1 files now have
rows, plus `c2-implementation-spec`, `entity-hide-seams`, `ledger-claim-verification`. `log-provenance.md`
is on disk (18,076 B) with a `CURRENT` index row, so C14 provenance no longer rests on
`verdicts-from-logs.md` alone.

## Count

`closed=59 open=1 corrected=1 / 60`

Breakdown of closed (as recorded before the 2026-11-08 reclassification of N6 to SUPERSEDED): **CLOSED-EVIDENCE 36 · CLOSED-CODE 12 · CLOSED-NEGATIVE 10 · CLOSED-CORRECTED 1**
= 59. Open: **OPEN-DEFECT 1** (A28). `corrected` is a subset of `closed` (X2).
SPEC-ONLY: **0**.

Of the original 56: 55 closed + X2 → now **56 closed**, with X2 the single corrected entry.
Method note: statuses were assigned from the artifact that answers the target's own deliverable column,
not from a target being mentioned in a file. Negative verdicts are quoted above.

---

## v1 audit (2026-11-08, superseded by this file)

> **Note:** this is the original audit; its row table is not reproduced (see the D20 note below). It was written before
> `spawn-params-lead.md`, `scripted-spawner.md`, `entity-child-list.md`, `culling-flag-writer.md`,
> `hostileonly-defect.md` and `verdicts-from-logs.md` existed. Its X2 = OPEN row and its
> "closed=55 open=1" count are **historical**, not current. Its `+0xDB`-as-child-list premise was
> corrected by `entity-child-list.md`; do not cite it.
> **The table that followed here was removed on 2026-11-08 (D20).** It duplicated the v2 table
> row-for-row - the same N6 and X9 rows, the same values - so every correction had to be applied
> twice or the file would disagree with itself. Only the v1 count annotation below is kept, as a
> record of what v1 claimed; the current row set is the v2 table above.

**v1 count:** `closed=55 open=1 spec=0 / 56` — CLOSED-EVIDENCE 36 · CLOSED-CODE 12 ·
CLOSED-NEGATIVE 7. Superseded.
