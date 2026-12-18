# Audit triage — the 65 open findings, decided (2026-11-08)

Input: `ops/AUDIT-REGISTER.md` (HEAD `ee74c90`, register verified against code HEAD `ref/AC4Coop` `7c48731`
plus the uncommitted `shipClass` working tree). This file does not re-audit: it **decides** every open row
into one bucket so the list can be worked or closed.

**Buckets** (exactly one per finding):

| bucket | meaning |
|---|---|
| **CODE — FIX NOW** | change game/tool code, offline, before the two-machine run |
| **CODE — AFTER RUN** | change code, but the fix's shape (or whether it is needed at all) needs the run or an RE read first |
| **OBSERVE IN RUN** | not a defect; a line or number to record during the run |
| **PROSE** | a doc/comment states something stale or unverified; fix is a sentence |
| **DROP** | superseded, not a real issue, already applied, or duplicate of another row |

## 0. Two corrections to the input

1. **There are 65 open findings, not 66.** `Select-String '^\| [A-Za-z0-9-]+ \|' | ? { $_.Line -match '\| OPEN' }`
   returns 66 lines because it also matches the summary row `| OPEN | 65 |`. The enumerated finding rows are
   **65**; the summary table (65) and the total (16 + 7 + 65 + 2 + 8 = 98) are correct, the prose at
   register line 27 ("Of the 66 `OPEN`") and the dispatch are off by one. No finding is missing.
2. **The D-series is mostly already applied.** 16 of the 19 open `D` rows cite line numbers from a state
   that the 2026-11-08 doc pass (files rewritten 23:30–23:50) already fixed — `SCENARIOS.md:6` says so in
   its own header, `authority-model.md` now states `EntityState` 52 B at proto 11 / 56 B pre-11, and
   `PROTOCOL-LEDGER.md` §9.2 now resolves 6704. Those rows are `DROP`ped below **with the line quoted**;
   they were written against pre-rewrite text. That is the single biggest reduction here (15 of 25 drops).

Counts at decision time: **fixnow=14  afterRun=9  observe=6  prose=11  drop=25** (14+9+6+11+25 = 65).
**Status 2026-11-09 (reconciled against `ref/AC4Coop` `249133b`): fix-now 0 open / 14 closed;**
**after-run 5 open / 4 closed (C2-m1, C2-n2, P4, C2-m3); observe 2 open / 4 closed static (P2, P3, P5, P6);**
**prose 0 open / 11 closed; drop 25.** Total open = 0 + 5 + 2 + 0 = **7**, matching `AUDIT-REGISTER.md`.

The fix-now bucket is empty: `249133b` closed **HO-3, UNIT-4, UNIT-5**, and closed **C2-m3** out of
after-run. The 5 after-run rows still open are **RES-1, SD-m3, UNIT-2, UNIT-3, R5**; the 2 observe rows
are **P7, HO-4**.

**PROSE status 2026-11-08 (afternoon pass): 11 of 11 closed — 0 open, 0 moved to OBSERVE.**
One code-comment residue is recorded under R2-NIT-1; it is a `phase1.cpp` edit, not a prose item.

---

## 1. CODE - FIX NOW (14 at decision; 14 closed, 0 open)

> **2026-11-09:** `249133b` closed the last three fix-now rows - HO-3 (the `enemies=` channel is retired;
> `hostile=`/`unknown=` are the only hostile reporting), UNIT-4 and UNIT-5 (`decomp.py` has one evidence
> path and rejects a zero-byte file). The rows below stay as the decision record.

Nothing here needs a wire change. The only wire-layout change in flight is the uncommitted
`PlayerState.shipClass` field with `NET_PROTO_VER` still 11 — a decision to record, not part of this list.

### 1a. Live state corruption (6) — do first

| # | id | file : symbol | one-line fix | wire? |
|---|---|---|---|---|
| 1 | **DBA-1** | `phase1.cpp:8418,8423` — the two `((ShipSubFn_t)(base() + 0x00FB3220))(shipEnt, 0)` sites (ship-diff / F3) | call `base() + 0x00BB3220`, `__cdecl`, 2 args; fix the provenance comment near the old `:7826` (shifted) | no |
| 2 | **C2-M1** | `phase1.cpp:7152,:7169` — `KillGuardEntityInner` / `KillGuardEntityQuiet` are `void`; `:7401` returns `true` regardless | return `bool` = "engine reports dead after this" (read back `Life == 0xFFFF` **and** the `+0x60` bit) and thread it out instead of asserting success | no |
| 3 | **C2-M2** | `phase1.cpp:5280` (`CLAIM_MAX_ATTEMPTS` / `CLAIM_EPOCH_SNAPSHOTS`, defs `:4624`) | after the attempt cap, re-arm only on an observed state change (Life / `+0x60` / ent), never on a bare epoch tick | no |
| 4 | **C2-m2** | `phase1.cpp` — `ApplyRelayedHealth` death branch | move `GktMarkPushed` after the kill result (it still runs before the kill, the ordering C2-B1 fixed elsewhere); if the branch is genuinely unreachable from a normalised peer, delete it and say so | no |
| 5 | **C2-m4** | `phase1.cpp:7337` + caller `:5290` | `GuestKillMirror=0` must `GktAttemptClear` (and count `disabled=1`), so a claim cannot live for ever while `MirrorVisualDeath` has already shown the corpse | no |
| 6 | **PX-m3** | `phase1.cpp:1493` — `ApplyRemoteState`, `g_ghostPeerMaxHP = s.shipMaxHP;` | clamp to `ReadShipHullMax`'s sane band; `<= 0` / NaN / inf → 0 (unknown). It is already gated on `s.valid && s.shipValid` (`:1481`); only the range check is missing | no |

Why these six: each can leave a body, a claim, or a proxy selection in a state the sender never asserted.
They are all offline and all one-function-scoped.

### 1b. Instrumentation the run cannot be read without (5)

A run cannot answer a question about a code path that does not print, so these must land **before** it.
They are one line each and are not correctness fixes.

| # | id | file : symbol | one-line fix | wire? |
|---|---|---|---|---|
| 7 | **PX-m4** | `phase1.cpp:2707` — `SelectProxySource`, `camX/camZ` | log `camSrc=ship\|origin`; today the `0,0` fallback is indistinguishable from a real ship at the origin | no |
| 8 | **PX-m6** | `phase1.cpp:2722` — the `i < 128` window | one line when `n > 128`: `clamped=%d of n=%u` | no |
| 9 | **PX-m5** | `phase1.cpp:2270` — `L("[GhostProxy] pick ...")` | reuse `s_proxyLogLast`'s 1 s throttle (or log only on source change); the fallback lines are already throttled at `:2298,:2306,:2311` | no |
| 10 | **HO-3** | `phase1.cpp:4360` counter, printed `:9108` | rename `enemies=` → `hasWeaponIcon=` (or re-base on `HostilityToPlayer`); it is `weapon \|\| guardIcon`, which is not a hostility count and sits beside the real `hostile=` | no |
| 11 | **C2-n3** | `[Cap] … dead=1` line | add `pred=bit\|hp`: the cross-check means death now has two causes and the live-report oracle cannot tell which won | no |

### 1c. Oracle guards (3)

| # | id | file : symbol | one-line fix |
|---|---|---|---|
| 12 | **C2-n1** | selftest | add a `dead=1, hp=50` case so "deaddelta" is satisfied by the dead bit, not only through the cross-check |
| 13 | **UNIT-4** | `ops/tools/decomp.py` | one evidence path for submit **and** check (today they can differ) |
| 14 | **UNIT-5** | `ops/tools/decomp.py` | reject a zero-byte evidence file before it is hashed into a receipt |

---

## 2. PROSE (11) — **closed 2026-11-08; 0 open**

One sitting, no code. Every row below was decided against the pin `fb82566` (ASI `9F5D568C…6792E`,
`PlayerState` 576 / `EntityState` 52 / `EntityPacket` 6672, `NET_PROTO_VER = 11`) or a line quoted
from the tree. Where the old text was a quoted record it is struck by a banner, not rewritten.

| id | file | what was wrong | decision (2026-11-08) |
|---|---|---|---|
| R2-NIT-1 | `ops/REVIEW-ROUND2-2026-11-08.md` §1 / `9f73ac5` wording | the latch is cleared in `OnFrameInner`, not `EntitySyncTick` | **CLOSED (doc).** §1 already said `OnFrameInner` (line 15). The stale wording is two **code comments** — `phase1.cpp:1248`, `:1511` — now quoted in a banner under the NIT so a code session fixes them; `9f73ac5`'s message cannot be edited |
| PX-m2 | `phase1.cpp`, near the `ShipHPSync` clamp | "so the ghost can never sink" is false for one frame | **CLOSED (prose) / still CODE.** The overbroad sentence is gone; the current comment (`:1210-1212`) scopes the clamp to *that* write, which is true. The defect survives as code: `:9702` `WriteShipHullHPRaw(g_ghostShip, g_ghostSyncHP)` is unclamped, so it stays a register OPEN row — prose is not the place to fix it |
| PX-n1 | `phase1.cpp`, proxy entry | "byte-identical to the pre-proxy path" is false | **CLOSED (already fixed).** No such string survives in the proxy path (grep at `fb82566`); the only `byte-identical` is `:4037`, the unrelated `StageLog` line. The proxy prologue now scopes itself: `:2288-2289` "With `GhostProxy=0` … nothing in **this block** runs" |
| R6 | `ops/evidence/proxy-source-fix-spec.md:199,248,301,455` | drop `ObjIdKey()` — never implemented; the id ring in `cb78403` does not truncate | **CLOSED (spec amended).** Amendment banner in §3.1 (original sentence kept as the record) + all four sites amended; no helper added. Anchor: `git grep ObjIdKey HEAD` → no matches |
| D5 | `ops/SHIFTS.md` / `EVIDENCE-INDEX.md` | residual: confirm the index row exists | **CLOSED.** The `:107-113` text already self-corrects ("The 560 above is not the current size"). The row was **absent**; added to `EVIDENCE-INDEX.md` (ops table 10 → 11 rows) |
| D9 | `PROTOCOL-LEDGER.md:46` | the changelog quote is truncated | **CLOSED (quote restored).** Full `netstate.h:141-142` line, including `(GcLShip+0xB4) + shipClass (entity+0x9C) added;`; the dropped clause is named in a banner |
| D11 | `PROTOCOL-LEDGER.md:436-437` (U10 row) | rests on comments that no longer exist | **CLOSED (rewritten against code).** `sizeof(PlayerState) = 576 B` is at `net.cpp:629`, not `:576`; the X4b size-mismatch comment is at `:547-562` / `:595-601`, not `:540-541`. Row kept — it is CLOSED and now cites live lines |
| D19 | `ref/AC4Coop/src/netstate.h` (docs citing it) | cite `NET_PROTO_VER` by symbol: at `:141`, docs say `:119`/`:126` | **CLOSED.** `NET_PROTO_VER = 11` read at `netstate.h:141`. 13 live citations re-pointed to `:141` across 9 files; `consistency-audit.md` §D19 keeps `:119`/`:126` as the audit trail |
| U5 | `netstate.h:110,:182` | both comments cite `EF_HULLHP`, removed by `172a078` | **CLOSED (already fixed in source).** The only `EF_HULLHP` token left is `netstate.h:210` ("bit 3 retired: `EF_HULLHP` …"), which is the correct retirement note. The stale citation was in `STATUS-TRUTH.md:119` (`:110`/`:182`) — corrected to `:210` |
| U7 | `STATUS-TRUTH.md:71`, `hull-hp-found.md:89` | mark the `sub_1038330 → GcLShip` claim unverified, or verify it | **CLOSED as LABELLED-UNVERIFIED.** No live `STATUS-TRUTH.md:71` claim survives the rewrite; the residual claim is `hull-hp-found.md:89` and `ship-test-harness.md:19`. `hull-hp-found.md:89` + `STATUS-TRUTH.md` row 1 now say the class is established by the vtable/allocator trail, **not** by decompiling `sub_1038330` (never opened in IDA) |
| U8 | `STATUS-TRUTH.md:35` (+ `crc-name-oracle.md`) | recompute `zlib.crc32(b"GcLShip")` vs `1961215795` | **CLOSED (recomputed).** `zlib.crc32(b"GcLShip") == 0x74E5C733 == 1961215795` — the asserted number is **correct**. Row added to `crc-name-oracle.md`; `STATUS-TRUTH.md` row 1 cites the recomputation |

---

## 3. OBSERVE IN RUN (6 at decision; 4 closed static, 2 open: P7, HO-4)

| id | what to record |
|---|---|
| P2 | corpses packed per `[Cap]` pass — is a ragdoll re-sent every capture pass? (dedupe is per pointer) |
| P3 | actual snapshot rate and bytes/s (20 Hz assumed vs `EntitySyncTick` ~10 Hz) — bounds the byte cost |
| P5 | whether a kill datagram advances `g_txSinceReset` (the S10 epoch assumption) — visible in `[Net]` tx lines |
| P6 | capture-gate cost at 256 claims vs `perf-budget.md` — frame time, not intuition |
| P7 | the case (b)/(c) kill corpus — the run is where it gets captured; without it P4/P5 stay unproven |
| HO-4 | what `0x1719FF0` / `0x17114C0` return per real candidate body (the `hostile=`/`unknown=` counters at 128 candidates) |

`R2-NIT-2` asked the same question as HO-4 and is dropped as its duplicate.

---

## 4. CODE - AFTER RUN (9 at decision; 3 closed, 6 open: RES-1, SD-m3, C2-m3, UNIT-2, UNIT-3, R5)

Ordered by what the run will tell us first.

| id | why it waits | fix sketch |
|---|---|---|
| RES-1 | **RE-gated**, and only armed by an allocator failure at `0xA359FA` (UNPROVEN) | bounded re-resolve/retry in `ResolveEntityById` **after** decompiling `sub_A1E8D0` / `0xA1F160`; never patch the resolver blind |
| SD-m3 | RE-gated (`sub_7FA170`), and the shared-`+0x3C` case wants a live observation | copy `+0x3C` into a private sub-object (or NULL it) around `fn(comp,nullptr,1)` so `MARKER_REMOVE` can actually be emitted instead of relying on cleared header bytes |
| C2-m3 | the trigger (corpse accumulation) and the fix shape (age-out vs separate budget) both need the observed corpse rate | age out corpses after N s, or give them a budget below `ENTITY_CHUNK_MAX_TOTAL=12` |
| C2-m1 | needs observed volume | global cap on per-body log lines; the escalation line must print the refusal reason it currently withholds |
| C2-n2 | only manifests above 256 claims | fix `GktAttemptSlot`'s round-robin eviction / `(0,ent)` keying if the run reaches that count |
| P4 | **RE/code read**, not a run | re-read `ApplyGuards`'s Life min-clamp against a `0xFFFF` sentinel; it decides whether the C2-M3 cross-check can be observed at all |
| UNIT-2 | candidate selection needs disassembly | give the nine unchecked units candidates so rule 4 *checks* instead of counting |
| UNIT-3 | RE read | re-read `00C4F2A0` as a possible slice of a 25 KB function; every receipt resting on it then needs re-reading |
| R5 | aliasing is only observable live | log both sides when a host id resolves to a body the guest minted |

---

## 5. DROP (25)

Each with the reason. Where the reason is "already applied", the current line is quoted — the register row
is stale, not wrong when written.

**Already applied by the 2026-11-08 doc pass (15):**

| id | reason |
|---|---|
| D1, D2, D3 | `SCENARIOS.md:6` — "**Re-validated 2026-11-08 against proto 11.** The proto/size/log-literal lines below were corrected"; `:161` now names proto 11 |
| D4 | `SCENARIOS.md:454-457` — `EntityWireHeader` is now described with "worldId (u64, at +20)" and `:457` says the earlier "there is no `worldId`" **was** the pre-11 definition |
| D6 | `PLAN-STATIC-WORK.md:197` and `:235` now agree: `EntityPacket` 6,672 B since proto 11, 7,184 B pre-11 |
| D7 | `PLAN-CLOSURE.md:61` — N6 is now "**SUPERSEDED** … **Corrected 2026-11-08 against proto 11.**" with `+0xB4` on the wire |
| D8 | `PLAN-STATIC-WORK.md:53` — "**max HP (`+0xB4`) is already on the wire** as `shipMaxHP` in proto 11" |
| D10 | `PROTOCOL-LEDGER.md` §9.2 (`:387-412`) settles it: `:166` "6672 by arithmetic … settled 2026-11-08", `:391` "6704 double-counts it", `:412` "6704 = 6672 + 32 is one `EntityWireHeader` counted twice" |
| D12 | `authority-model.md:129` "`EntityState` is **52 B at proto 11** (56 B pre-11, `hullHP` removed)" and `:281` "52 B (proto 11; 56 B pre-11)" — consistent, no 56-vs-52 contradiction |
| D13 | the only `6704` left in `authority-model.md` is `:131`, which immediately corrects itself: "(As landed at proto 11 the size is 6672, not 6704…)" |
| D14 | its target sentence is gone: `pre-batch` and `U10` **do not occur** in `c2-implementation-spec.md` |
| D16 | `interpolation-and-clock.md:433` — "The old 560 base is the proto ≤10 …" |
| D17 | `selection-budget.md:8,:199` — "the **pre-proto-11** `EntityPacket`; **6,672 B** since proto 11" |
| D18 | `ledger-claim-verification.md:382` — "`tools/peer9.py` speaks `NET_PROTO_VER = 11`" |
| D20 | only **one** `| N6 |` row remains in `PLAN-CLOSURE.md` (count = 1); the duplicated table is gone |

**Not a real issue / unreachable / duplicate (10):**

| id | reason |
|---|---|
| SD-n2 | HEAD `netstate.h` contains **no** "7-byte"/"7 byte" literal (checked); the sentence the row describes no longer exists |
| R2-NIT-2 | duplicate of **HO-4** — the same `0x17114C0` return-value measurement, same run; keep HO-4 (it also covers `0x1719FF0`) |
| R1 | needs a minted id of exactly `0xFFFFFFFF`; the audit's own conclusion is "none can lose an id" — a print-cosmetic with no reachable input |
| R2, R3 | need `HIDWORD != 0` on a 32-bit id; the same audit says ids are 32-bit and none can be lost — the label can never be wrong in practice |
| U1 | `0x130` is recorded in no document and bound by no code path; adding it is optional documentation, not a defect |
| U4 | duplicate of **D10**, which §9.2 resolves |
| U6 | `0x107D1D0` "swap-and-pop" is the dispatch's own anchor, not a claim in any document — nothing to correct |
| U9 | whether `LESSONS.md`'s "the game sends 560" was ever a live measurement is archaeology: 576 is current at proto 11 and no decision rests on the answer |
| U10 | blocks **D14**, and D14's sentence no longer exists — the question is moot |

---

## 6. Ordered work list

**Before the run (offline, ~1 session):**
1. DBA-1 (wrong function address — highest blast radius, two call sites).
2. C2-M1 (success claimed, not read back).
3. C2-M2 (unbounded re-entry).
4. C2-m4 (permanent claim with the mirror off).
5. C2-m2 (ordering in the relayed-death branch).
6. PX-m3 (unclamped peer max HP).
7. C2-n1 (selftest `dead=1, hp=50`) — run the selftest after 1–6.
8. UNIT-4 + UNIT-5 (receipt hygiene) — before any new evidence is submitted.
9. PX-m4, PX-m6, PX-m5, HO-3, C2-n3 (five one-line logs) — last thing before the capture, so every line the
   run reads has a decided meaning.

**~~Then the prose pass (one sitting)~~ — DONE 2026-11-08 (see §2):** R6, D19, U5, U7, U8, PX-m2,
PX-n1, R2-NIT-1, D5, D9, D11 are all closed. Nothing in this bucket remains before the run.

**Then the two-machine run:** record P2, P3, P5, P6, P7, HO-4; watch `[GhostProxy] pick`/`camSrc`, `[Cap]`,
`hostile=`/`unknown=`, `[Net]` tx epoch.

**After the run:** RES-1 and SD-m3 (both RE-gated), P4, UNIT-3, then C2-m3, C2-m1, C2-n2, UNIT-2, R5 in the
order the run's numbers justify.

---

## 7. Method and limits

- **Verified by direct read this session** (so the DROP is evidence, not opinion): the open-row count and id
  list; `SCENARIOS.md:6,:161,:454-457`; `SHIFTS.md:107-113`; `PROTOCOL-LEDGER.md:166,:387-391,:412`;
  `authority-model.md:54,:129,:131,:281`; `interpolation-and-clock.md:433`; `selection-budget.md:8,:199`;
  `ledger-claim-verification.md:382`; `netstate.h:34,:141` and the absence of "7-byte";
  `proxy-source-fix-spec.md:199,248,301,455`; `PLAN-CLOSURE.md:61` and the `| N6 |` row count;
  `PLAN-STATIC-WORK.md:53,:197,:235`; `c2-implementation-spec.md` (absence of `pre-batch`/`U10`);
  `consistency-audit.md:421-423`.
- **Not re-verified:** the C++ lines behind the code buckets — the register's own 2026-11-08 pass re-read them
  at HEAD `7c48731` + working tree and this triage accepts that read rather than repeating it. Also not
  re-read: **D9**, **D11**, **U5**, **U1**, **U6**, **U9**, and `UNIT-2/3`'s tool internals; those are kept as
  PROSE / AFTER RUN **with "not re-read this pass"** rather than dropped, because there is no evidence either
  way.
- **Prose pass 2026-11-08 (second sitting) — re-read at the pin `fb82566`, not by trust:**
  `netstate.h:100-199` (`:110` hullHP-removal note, `:141-142` the constant + changelog, `:202` "never
  the 7 the old prose claimed", `:210` `EF_HULLHP` retirement), `net.cpp:536-545,574-579,629`,
  `phase1.cpp:1205-1235` (`GhostSetHullIdentity` clamp), `:2284-2300` (proxy prologue), `:9655-9703`
  (frame-hook freshness + the unclamped `WriteShipHullHPRaw` at `:9702`), `:1248,:1511` (the two
  `EntitySyncTick` comments), `SHIFTS.md:105-118`, `EVIDENCE-INDEX.md:1-22,245-261`,
  `proxy-source-fix-spec.md:190-214,240-314,446-463`, `REVIEW-ROUND2-2026-11-08.md:1-34`,
  `STATUS-TRUTH.md:25-126`, `hull-hp-found.md:84-92`, `crc-name-oracle.md` (whole file).
  Recomputed `zlib.crc32(b"GcLShip") = 0x74E5C733`. All 11 PROSE rows decided; 0 moved.
- Nothing was verified live; no IDA, no build. That pass changed documents only — no `src/` edit was made,
  so the two `EntitySyncTick` comments and the `:9702` clamp remain exactly as quoted. Nothing in this
  list needs a wire change; the uncommitted `shipClass` field (`NET_PROTO_VER` still 11) is a separate
  decision and closes none of these ids.


---

## 2026-11-09 build (`a9319c4` + uncommitted src/phase1.cpp) — fix-now items landed

C2-M2 (via `a9319c4`), C2-m2, C2-m4, PX-m4 (log-only, cache deliberately not built), PX-m5, PX-m6 all
closed in this build; PX-m2 (unclamped ghost hull write at the `g_ghostSyncHP` assignment) also fixed.
Build clean, spine_gate/wire_model_test/peer9-selftest all pass. Marked FIXED-IN-THIS-BUILD
(unobserved); no live capture has been taken.


### 2026-11-09 recount

`AUDIT-REGISTER.md` was reconciled row-by-row against code at `00dc78b` and the commit subjects: 13 rows
`CLOSED (commit)`, 18 `CLOSED (doc)`, 3 more `CLOSED (static)` (R1/R2/R3 were already fixed in
`e812018`/`38ea502`), leaving 11 open. Bucket counts above are recomputed, not carried forward. The
fix-now table's line numbers and the C2-M1 "read back `Life == 0xFFFF` **and** the `+0x60` bit" wording are
superseded by the landed code: the `+0x60` bit is written by the kill path, so only `Life == 0xFFFF` is the
verdict (`c821e93`).


