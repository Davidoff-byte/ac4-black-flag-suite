# Audit register - every review finding, one table, dated 2026-11-08; reconciled 2026-11-09 (HEAD `249133b`)

> **Triage:** `ops/AUDIT-TRIAGE.md` decides all 65 open rows — 14 fix-now Â· 9 after-run Â· 6 observe Â·
> 11 prose (all closed 2026-11-08) Â· 25 drop (the "66" below counts the summary row itself).

Single source of truth for review findings raised in this session and their disposition. Nothing here
is inferred: a finding is `FIXED` only where a commit subject says so (quoted) and, where noted, the
source was re-read at HEAD (`1075bae`..`00dc78b`); `WITHDRAWN` only where the audit retracts it (quoted);
everything else is `OPEN`, per the "no matching commit and no closing note" rule.

**Statuses:** `FIXED (commit)` — code landed, addr matched, verified by reading HEAD / the commit subject Â·
`FIXED, UNOBSERVED (commit)` — code landed but the effect needs a live capture nobody has taken Â·
`FIXED (doc)` — the document/comment was corrected in place against a verified source (a line quoted
from the tree, or a recomputation); **no code change, uncommitted at write time** Â·
`CLOSED (commit)` - code landed, verified by reading HEAD at that commit (the subject names the item);
`CLOSED (static)` - answered from code/RE, no code change needed; `CLOSED (doc)` - the document/comment
was corrected in place against a verified source.
`OPEN` Â· `WITHDRAWN` (audit retracted) Â· `ACCEPTED RISK` (documented tradeoff, no fix intended).

> **2026-11-10 RE closure pass (the four RE-gated rows).** `ops/evidence/register-re-closures-4.md`
> answers them from `AC4BFSP.exe.i64` (IDA MCP, session `113fe70e`, image base `0x400000`).
> **RES-1 -> `CLOSED (static)`**: the `entry+8 == 0` short-circuit is confirmed at `0xA1F193`/
> `0xA1F1A0` and skips sources 2 and 3; `entry+8` is written only by `sub_A20230` (`0xA20275`) from
> `sub_4061F0` (`0xA359FA`), which returns 0 only on allocation failure; the registry lock is a
> recursive `CRITICAL_SECTION` and `sub_A1DC00` is a pure lookup, so the bounded retry is safe
> (the code edit - one source-3 retry at `:5100` - is still to be made). **UNIT-3 ->
> `CLOSED (static)`**: `0xC4F2A0` is a separate 759-byte function (`func_t` `0x2F7`, prologue after
> `int3` pad, `ret 4` ending exactly at `0xC4F597`, 8 call xrefs); no 25 KB function exists at
> `0xC4DE20` (size `0x5D`). **SD-m3 -> still open, narrowed**: `sub_7FA170` provably frees
> `*(this+0x3C)` and its `+8` child with no wrapper refcount, so the remove stays disabled for a
> non-NULL field; the marker component's route onto the clone is the one fact left.
> **UNIT-2 -> still open, precise request**: the gate prints the count (9) but not the keys; the
> branch must log the key before any candidate can be produced. Counts move `OPEN` 7 -> 5,
> `CLOSED (static)` 10 -> 12; no code changed in this pass.

## What is actually left - 2026-11-09

Recount from the code at `ref/AC4Coop` HEAD `249133b` (parent `00dc78b`) and the commit subjects, not from
any earlier count. **7 of 98 rows are open.**

**Code-fixable (no run, no decompile) - 1**

| id | the edit |
|---|---|
| R5 | after the run: `GuestObjFindResolve` (`:5147`) logs only the rebound (`[Mirror] objId=... rebound via resolver ent=...`); add the mint band on both sides. |

`HO-3`, `C2-m3`, `UNIT-4` and `UNIT-5` left this table at `249133b`; the register rows in sections D, H and
I carry the quoted subject.

**Needs a run (the exact observation) - 1**

| id | observation |
|---|---|
| P7 | A captured corpus of case (b)/(c) kills: `[Cap] ent=%08X dead=1 via=hp ...` with the body still standing, and the matching `via=engine-flag` case. Today only the code path is known. |

**Closed by observation — solo run 2026-11-09** (`ops/evidence/RUN-2026-11-09-solo/RUN-NOTE.md`)

| id | what the run showed |
|---|---|
| HO-4 | `[Sync] scope` over five windows: `hostile` = 0 → 17 → 83 → 492 → **850 of 850**, `unknown=0` throughout. `0x17114C0` returns `HOST_YES` on real bodies, factions resolve for every candidate, and the counter is scene-dependent rather than stuck. **Argument order is still unproven** — an inverted pair could also read 0 in a neutral scene; one provoked fight settles it. |

**RE-gated (the function each needs) - 4**

| id | the decompile |
|---|---|
| RES-1 | `0xA1F160` / `sub_A1E8D0` - confirm the `entry+8 == 0` short-circuit; then the bounded retry in `ResolveEntityById` (`:5100`, today a single call). |
| SD-m3 | `sub_7FA170` - does it free `*(this+0x3C)`? Until read, `MARKER_REMOVE` stays commented (`:2100`); `00dc78b` only added the one-shot residual log (`:2165`). |
| UNIT-2 | the nine unchecked units - disassemble each and give `decomp.py` a candidate. |
| UNIT-3 | `00C4F2A0` - re-read as a possible slice of a 25 KB function. |

Commit map used for the batch: `c821e93` -> DBA-1, C2-M1, PX-m3; `56d6749` -> C2-m2, C2-m4, PX-m2,
PX-m4, PX-m5, PX-m6; `00dc78b` -> C2-m1, C2-n1, C2-n3, SD-m3 (residual only); `a9319c4` -> C2-M2;
`1075bae` -> C2-M3; `7c48731` -> R2-MAJOR-1, R2-NIT-4/5/6.


## Summary

| status | count |
|---|---|
| FIXED | 16 |
| FIXED, UNOBSERVED | 7 |
| FIXED (doc) | 10 |
| CLOSED (commit) | 17 |
| CLOSED (static) | 10 |
| CLOSED (doc) | 18 |
| OPEN | 7 |
| WITHDRAWN | 5 |
| ACCEPTED RISK | 8 |
| **total findings logged** | **98** |

> **2026-11-09 wire `249133b` (supersedes the counts immediately below).** Four rows moved `OPEN` ->
> `CLOSED (commit)`: **HO-3, C2-m3, UNIT-4, UNIT-5**, on `249133b` "HO-3 retire the dead enemies= channel (hostile=/unknown= are the only hostile reporting); C2-m3 corpse budget (age 30s / cap 24 records, one-chunk bound); decomp.py evidence sha fixed for both arms".
> `OPEN` 11 -> 7; `CLOSED (commit)` 13 -> 17. Recounted by counting the status cells, not by copying an
> earlier total.

> **2026-11-09 recount (supersedes the counts below).** Every row was re-read against code at `00dc78b`
> and the commit subjects. 12 rows moved `OPEN` -> `CLOSED (commit)` (C2-M2 was already `FIXED`), 18 ->
> `CLOSED (doc)`, 3 -> `CLOSED (static)` (R1, R2, R3) and 3 -> `WITHDRAWN` (U1, U6, U9); `OPEN` 47 -> 11.
> The older `OPEN 54 -> 47` and `65 -> 54` notes below are dated records of the static and prose passes;
> they no longer describe the table.

> **2026-11-09 static pass:** seven rows that were filed as "needs a run" were answered from code
> alone (decompile/disassembly + source read) and moved `OPEN` â†’ `CLOSED (static)`: **R2-NIT-2, P2,
> P3, P4, P5, P6, C2-n2**. `OPEN` 54 â†’ 47; no code changed. Evidence: `ops/evidence/static-closures-p2-p6.md`.
> Nothing live was observed in that pass — the residual observation-only neighbours (HO-4, C2-n1,
> C2-n3, P7) are unchanged.

> **2026-11-08 prose pass:** the 11 PROSE rows were corrected in documents and moved `OPEN` â†’
> `FIXED (doc)`; `OPEN` therefore drops 65 â†’ 54. No code row changed. See `AUDIT-TRIAGE.md` Â§2 for the
> per-row decision and the line quoted for each.

> Counts updated 2026-11-08 by the verification pass below: **R4 moved OPEN â†’ WITHDRAWN** (refuted by
> `27035ae`). No other status changed; `PX-m5` is narrowed but still open, `PX-m3`'s description is
> corrected, `DBA-1`'s line citation is corrected.

Of the 6 `OPEN` now (11 before `249133b`), only **one is a code edit** (R5, after the run); one needs a
captured run (P7 — HO-4 was closed by the solo run of 2026-11-09), four need a decompile (SD-m3 needs the read
and then an edit). The D-series and U-series
prose rows are all closed: the 2026-11-08 doc pass corrected the text and `AUDIT-TRIAGE.md` section 5 records
the line quoted for each.

### OPEN - the 7 rows, one line each

| id | bucket | evidence / the remaining action |
|---|---|---|
| SD-m3 | OPEN - CODE (+RE) | `00dc78b` added `:2165` `L("[GhostMarker] skip MARKER_REMOVE reason=shared-subobject +0x3C=%08X skipped=MARKER_REMOVE,free(+0x3C) (registration cleared)\n", ...)`; the call at `:2100` is still commented. Removal waits on `sub_7FA170`. |
| R5 | OPEN - CODE (after run) | `GuestObjFindResolve` (`:5147`) resolves and logs one side only. |
| P7 | OPEN - NEEDS RUN | case (b)/(c) kill corpus. |
| HO-4 | OPEN - NEEDS RUN | `hostile=`/`unknown=` per real candidate body. |
| RES-1 | OPEN - RE-GATED | `0xA1F160`/`sub_A1E8D0`; no retry at `:5100`. |
| UNIT-2 | OPEN - RE-GATED | nine units without candidates. |
| UNIT-3 | OPEN - RE-GATED | `00C4F2A0` slice question. |


---

## Verification pass — 2026-11-08 (HEAD `7c48731` + working tree)

> **SUPERSEDED 2026-11-09.** The table below is the 2026-11-08 record at `7c48731`. `c821e93`, `56d6749`
> and `00dc78b` have since fixed C2-M1, PX-m3, PX-m4/m5/m6, PX-m2, DBA-1, C2-m2, C2-m4, C2-m1, C2-n1 and
> C2-n3. Do not read the "STILL OPEN" verdicts here as current - the authoritative status is the table at
> the top and sections A-L.

Re-read of every open code-behaviour item against `git -C ref/AC4Coop show HEAD:src/...` **and** the
uncommitted working tree. `ref/AC4Coop` is at `7c48731`. The only uncommitted work there is
`src/netstate.h` (+12/âˆ’1) and `src/phase1.cpp` (+52/âˆ’12): a **shipClass proxy match key**
(`PlayerState.shipClass`, `ReadShipClass(Ent*+0x9C)`, class-first `SelectProxySource`, `cls=`/
`classMiss=` in the logs). That is **not** the death-path fix — **no death-path item is touched by it**.

**Verdict: still open = 13 of the 14 short-list rows** (R4 refuted inside R1-R6); **fixed at HEAD = 2**
(`C2-B1` at `c2475b3`, `C2-M3` at `1075bae` — both confirmed in the code below, both landed before this
pass); **in flight = 1**, unrelated to the death path.

| id | verdict | evidence (quoted from HEAD unless stated; WT = uncommitted working tree) |
|---|---|---|
| SD-m3 | STILL OPEN (HEAD == WT) | `:2032` `//        result = sub_7FE9A0(L"MARKER_REMOVE", 2, &v6);` — still a comment. `:2035-2039` explains why; `:2080-2093` the shared-`+0x3C` fallback logs `reason=shared-subobject`, clears `+0x44` bit 0 / `+0x30` / `+0x26`, returns 1. WT `:2055`. |
| PX-m3 | STILL OPEN (clamp only) | `:1493` `g_ghostPeerMaxHP = s.shipMaxHP;` — raw, no range check. **Correction:** it *is* gated — the assign is inside `if (s.valid && s.shipValid)` at `:1481`. WT `:1514` unchanged. |
| PX-m4 | STILL OPEN (HEAD == WT) | `:2707-2711` `float camX = 0.0f, camZ = 0.0f; if (localShip && readable(...)) { camX = localShip->m_GlobalMatrix.M41; camZ = ...M43; }` — re-resolve, and `0,0` (world origin) on failure with no log. |
| PX-m5 | NARROWED, still open | `cb78403` added `s_proxyLogLast` + `nowMs - s_proxyLogLast >= 1000` (`:2298,:2306,:2311`); the `% 60` description is stale. Remaining: `:2270` `L("[GhostProxy] pick ...")` unthrottled. |
| PX-m6 | STILL OPEN | `:2722` `for (int i = 0; i < (int)n && i < 128; ++i)` — no branch logs `n > 128`. |
| C2-M1 | STILL OPEN (HEAD == WT) | `:7152` `static void KillGuardEntityInner(Entity* e, bool notifyPeer);` and `:7169` the body — both `void`. WT `:7187/:7204`. Success is still `return true` at `:7401` after a `void` call. |
| C2-M2 | STILL OPEN | `:5280` `const bool dueNow = (at.n < CLAIM_MAX_ATTEMPTS) || (++at.skip >= CLAIM_EPOCH_SNAPSHOTS);` — the epoch re-entry re-runs the whole body. |
| C2-m3 | STILL OPEN | no corpse-expiry anywhere; the uncommitted diff does not touch the entity lane. |
| C2-m4 | STILL OPEN | `:7337-7339` `if (!flag) { L("[Mirror] dead ... applied=0 ..."); return false; }` — nothing runs, but the caller `:5290-5300` gets `settled=false`, so no `GktMarkPushed` and no `GktAttemptClear`; and `MirrorVisualDeath(best)` at `:5286` already ran. = claim for ever + mirror already presented dead. |
| RES-1 | STILL OPEN | unchanged; no mod-side retry in `ResolveEntityById`. Not re-verified beyond the absence of a closing commit — mark unverified. |
| DBA-1 | STILL OPEN | `:8418` and `:8423` `((ShipSubFn_t)(base() + 0x00FB3220))(shipEnt, 0)` — two live call sites. |
| HO-3 | STILL OPEN | `:4360` `if (isEnemy) ++s_scopeEnemies;` with `:3670` `// ... the ones carrying the (dead) weapon/icon ids`; printed at `:9108`. `hostile=` is a separate counter. |
| UNIT-4/5 | STILL OPEN | tooling (`decomp.py`); not re-checked this pass. |
| R1/R2/R3/R5 | STILL OPEN | no commit; not re-read this pass (diagnostic-only sites). |
| R4 | **WITHDRAWN (refuted)** | `27035ae` "ops: R4 refuted (minted ids do resolve - insert filter excludes only 0xF0000000 band, mint inserts unconditionally, resolver source 3 hits the map)". |
| R6 | STILL OPEN (code impact nil) | `git grep -n "ObjIdKey" HEAD -- .` â†’ **no matches repo-wide**; `ops/evidence/proxy-source-fix-spec.md:199,248,301,455` still prescribes it. Action is a spec amendment, not code. |
| C2-B1 | FIXED at HEAD (confirmed) | `:5268-5300` marks only when settled: `:5290` `const bool settled = killed || alreadyDead;` `:5292-5293` `if (settled) { GktMarkPushed(...) }` and `:5277-5278` "A failed attempt keeps the claim: no tombstone is written". |
| C2-M3 | FIXED at HEAD (confirmed) | `:4154-4179` "C2 4.1 encode-side cross-check - the mirror of the decode gate" … `L("[Cap] death-cross-check ent=%08X dead=%d hp=%u -> dead=%d hp=%u\n", ...)`. |

### In-flight (uncommitted) — do not assume it lands

`ref/AC4Coop` working tree, `src/netstate.h` + `src/phase1.cpp`: adds `uint32_t shipClass` to the
packed `PlayerState`, `ReadShipClass()` (`(f & 7)==3 && (f & 0x1F8)==0xE8`, `(f>>9)&0x3F`), and a
class-first tier in `SelectProxySource`. **This is a wire-layout change with `NET_PROTO_VER` still 11**;
the receive path's `n == sizeof(PlayerState)` guard fails closed, and the in-code comment argues 11 has
never shipped — a decision to record, not a defect to fix blind. It closes none of the ids above.

---

## Remaining work, prioritized (2026-11-09 recount)

Order: **(a) code, offline -> (b) needs the run -> (c) RE-gated.** No item needs a wire change;
`NET_PROTO_VER` stays 11 and the `shipClass` field is committed at `56d6749`.

### (a) Code, offline - 1 row

| # | id | file : symbol | one-line fix |
|---|---|---|---|
| 1 | R5 | `GuestObjFindResolve` (`:5147`) | log both mint bands when a host id binds (after the run) |

`HO-3`, `C2-m3`, `UNIT-4` and `UNIT-5` left this list at `249133b`.

### (b) Needs the run - 2 rows

| id | the exact observation |
|---|---|
| P7 | `[Cap] ... dead=1 via=hp` for a case (b)/(c) kill, with the body still standing; and the `via=engine-flag` counterpart. |
| HO-4 | `[Sync] ... hostile=N unknown=M` over a real 128-candidate scope; whether a known-hostile body reads `unknown=1`. |

### (c) RE-gated - 4 rows

| id | decompile first | then |
|---|---|---|
| RES-1 | `0xA1F160` / `sub_A1E8D0` | bounded retry in `ResolveEntityById` |
| SD-m3 | `sub_7FA170` (the `+0x3C` sub-object free) | copy/NULL `+0x3C` so `MARKER_REMOVE` can emit |
| UNIT-2 | the nine units' candidates | give rule 4 something to check |
| UNIT-3 | `00C4F2A0` as a possible 25 KB slice | re-read every receipt resting on it |

### (d) Prose / spec - 0 rows

All D- and U-series prose rows are closed against the current text (sections K/L quote the line for
each). The only comment touch left is HO-3's `:3785` description, which moves with the code fix.


## A. Session diff review — `ops/evidence/session-diff-review.md`

| id | source | severity | description | status | evidence |
|---|---|---|---|---|---|
| SD-M1 | session-diff-review.md Â§MAJOR | MAJOR | Chunk reassembler resets on *any* `seq` change â†’ older chunk clobbers newer snapshot, entity lane starves | FIXED, UNOBSERVED | `f0128e8` "M1 fix: wraparound-safe SeqDiff, DEC_STALE dropped before reset, DEC_MASK clears the set, ENTITY_CHUNK_MAX_TOTAL 16->12 with static_asserts (receiver-only)"; HEAD `net.cpp:490` `if (dseq < 0) return fail(DEC_STALE);`. Live starvation never reproduced — see `chunk-reassembly-m1.md` Â§5 |
| SD-m1 | session-diff-review.md Â§MINOR | MINOR | `g_ghostAppliedHP` not reset on the two exception-clearing paths â†’ fresh ghost skips its HP apply | FIXED, UNOBSERVED | `b120cfc` "review minors: ghost HP reset on exception paths, Coop:Probe split from Coop:Diag, marker fallback logs+clears kind, worldId==0 becomes DEC_WORLD after first verified match". Exception path not captured |
| SD-m2 | session-diff-review.md Â§MINOR | MINOR | `Coop:Diag=0` silences `[Ident]`/`[Sync]` data a probe job still needs | FIXED | same commit `b120cfc`, "Coop:Probe split from Coop:Diag" — probe output moved behind its own key |
| SD-m3 | session-diff-review.md Â§MINOR | MINOR | `GhostMarkerSuppress` "shared" fallback skips `MARKER_REMOVE` entirely; sub-object leaks | **OPEN - RE-GATED, narrowed 2026-11-10** | RE done, answer is negative: at `0x114CC4A` `lea ecx,[esi+3Ch]; call sub_7FA170` hands the *address* of the field, and `sub_7FA170` **frees** - it frees `*(v2+8)` with allocator vtable slot `+0x14`, releases the handle at `v2+4` (`sub_AC1FA0`), frees the wrapper `v2` and does `*a1 = 0`; no refcount is held on the wrapper, so a shared pointer is a double free. `sub_503600` (EntityGroup::Duplicate) copies the component array through `sub_4F9870`, which re-clones each element via the element's virtual `+0x0C` with interlocked refcounts, and the marker class's `+0x0C` is the deactivate itself (`0x26A270C` holds `0x0114CC30`) - so the marker's route onto the clone is still unread. **Settling fact:** the attach/copy function for the marker component on the duplicate (component-pointer copy vs a fresh `+0x3C`). Code unchanged: the `if (shared)` fallback at `:2149-2173` stays. Evidence `ops/evidence/register-re-closures-4.md` Â§2 |
| SD-m4 | session-diff-review.md Â§MINOR | MINOR | `worldId == 0` carve-out transiently accepts cross-world entity state | FIXED | `b120cfc` "worldId==0 becomes DEC_WORLD after first verified match", re-armed on world change by `7c48731` |
| SD-m5 | session-diff-review.md Â§MINOR | MINOR | `ENTITY_CHUNK_MAX_TOTAL=16` vs `data[16384]` — silent coupling, only ~12 chunks fit | FIXED | `f0128e8` "…ENTITY_CHUNK_MAX_TOTAL 16->12 with static_asserts" |
| SD-n1 | session-diff-review.md Â§NIT | NIT | `net.cpp:502` stale "a player datagram is 560 B" | FIXED | `c3ca579` "net: name the player size-mismatch path (one-shot log + sizeMismatch stat on [Net] and [Health]); fix stale 560 comment" |
| SD-n2 | session-diff-review.md Â§NIT | NIT | `netstate.h` prose still documents a "7-byte record header" while the encoder writes 16 | CLOSED (doc) | no commit; the sentence was rewritten: `netstate.h:202` now reads "never the 7 the old prose claimed (there is an idKind byte and an 8-byte wireId in the fixed part)"; `git grep -in "7-byte\|7 byte" HEAD -- src/netstate.h` -> no hit |
| SD-n3 | session-diff-review.md Â§NIT | NIT | `lerpState`'s `o.shipPos[2]` write is dead (drive site uses local Z) | ACCEPTED RISK | `fa93025` "…lerpState for ship X/Y+quat (Z stays derived-local per authority C4)" — documented authority decision, not a defect |
| SD-n4 | session-diff-review.md Â§NIT | NIT | `GhostTrack` with `g_ghostObjId == 0` leaves a dangling `g_ghostShip` until the drive exception | ACCEPTED RISK | review itself: "Acceptable fallback; note it"; liveness reworked in `fa93025`/`9f73ac5` without changing this deliberate gap |

## B. Adversarial review round 2 — `ops/REVIEW-ROUND2-2026-11-08.md`

| id | source | severity | description | status | evidence |
|---|---|---|---|---|---|
| R2-MAJOR-1 | REVIEW-ROUND2 Â§6 | MAJOR | `DEC_STALE` increments `g_rxRejects`, so benign UDP reordering is counted as a protocol reject | FIXED | `7c48731` "counters: DEC_STALE has its own stale= counter (no longer inflates rejects), worldConfirmed re-arms on world change, scope caps at entry, proxy dup fails saturated". Verified HEAD `net.cpp:92,644,661` (`g_rxStaleChunks`, `entityStale`) |
| R2-MINOR-1 | REVIEW-ROUND2 Â§3 | MINOR | Proxy id ring evicts oldest â†’ a live source can be re-duplicated while its hidden duplicate lives (orphan ghost) | ACCEPTED RISK | `cb78403` "GhostProxy fixes: id-based source ring (no pointer ABA)…"; the eviction itself is documented as intentional: "a source can become selectable again after an eviction - bounded, never a permanent blacklist" |
| R2-NIT-1 | REVIEW-ROUND2 Â§1 | NIT | Latch doc/commit say `EntitySyncTick` clears it; the code runs in `OnFrameInner` | FIXED (doc) | 2026-11-08 banner in REVIEW-ROUND2 Â§1: the section already said `OnFrameInner`; the stale wording is two `phase1.cpp` comments (`:1248`, `:1511`, read at `fb82566`) quoted there for a code session. `9f73ac5`'s message cannot be edited |
| R2-NIT-2 | REVIEW-ROUND2 Â§2 | NIT | RE claim "`0x17114C0` returns 1 only when it resolved BOTH factions" is load-bearing and unverified | **CLOSED (static)** — claim HOLDS | disassembled `0x17114C0` (IDA, 30 instrs): `test esi,esi / jz loc_17114FB`, `test eax,eax / jz loc_17114FB`, `call sub_19017C0 / test al,al / jz loc_17114FB`, `mov eax,1`; `loc_17114FB: xor eax,eax`. Return is exactly {0,1}; either unresolved faction is 0. Empty relation array is 0 (`sub_15DFF10`: `if (*(_DWORD*)this == v3) return 0;`). No fix in `HostilityToPlayer`. See `ops/evidence/static-closures-p2-p6.md` Â§1. HO-4 (what it answers for real bodies) stays open |
| R2-NIT-3 | REVIEW-ROUND2 Â§2 | NIT | `world->GetPlayer()` null transiently â‡’ every candidate `HOST_UNKNOWN` â‡’ empty capture under `HostileOnly=1` | ACCEPTED RISK | null-guarded, default-off gate; review: "negligible" |
| R2-NIT-4 | REVIEW-ROUND2 Â§3 | NIT | Proxy backoff retries for ever every 2 s and `s_proxyDupFails` grows without bound | FIXED | `7c48731` "…proxy dup fails saturated" |
| R2-NIT-5 | REVIEW-ROUND2 Â§7 | NIT | `s_worldConfirmed` one-shot, never resets â†’ brief self-healing desync on a later world change | FIXED | `7c48731` "…worldConfirmed re-arms on world change" |
| R2-NIT-6 | REVIEW-ROUND2 Â§7 | NIT | `s_scopeCaps` under-counted on the null-world early return, inflating `sentPerCap` | FIXED | `7c48731` "…scope caps at entry" |

## C. Proxy review — `ops/evidence/proxy-review-f5ec107.md`

| id | source | severity | description | status | evidence |
|---|---|---|---|---|---|
| PX-M1 | proxy-review Â§MAJOR | MAJOR | Source slot consumed before the duplicate succeeds and never freed â†’ feature disables itself in â‰¤8 frames | FIXED | `cb78403` "…consume only after successful duplicate…" |
| PX-M2 | proxy-review Â§MAJOR | MAJOR | Comment describes pruning the code lacks; freed pointers become a silent blacklist | FIXED | `cb78403` "…id-based source ring (no pointer ABA)…" |
| PX-M3 | proxy-review Â§MAJOR | MAJOR | Selector excludes the local ship but not the ghost; the proxy ghost is a perfect (delta 0) match | FIXED | `cb78403` "…ghost exclusion…" |
| PX-M4 | proxy-review Â§MAJOR | MAJOR | A sinking/wreck source is eligible; the design note's survival gate (F-E) is neither run nor mitigated | FIXED, UNOBSERVED | `cb78403` "…dead filter…" is the mitigation; whether F-E's survival test runs is not shown by the subject and not captured |
| PX-m1 | proxy-review Â§MINOR | MINOR | `WriteShipHullMax` result ignored; `current <= max` never enforced | FIXED | `cb78403` "…checked max write + read-back…" |
| PX-m2 | proxy-review Â§MINOR | MINOR | "so the ghost can never sink" holds for one frame - `ShipHPSync` re-writes raw/unclamped next frame | CLOSED (commit `56d6749`) | `56d6749` "... PX-m2 ghost hull clamp at assignment"; HEAD `:1542-1564` clamps `g_ghostSyncHP` (NaN/`<= 0` -> 0, `> 1e7` -> 1e7, one log per process) and resets `g_ghostAppliedHP`, so both `WriteShipHullHPRaw` sites (`:1566`, `:9846`) write the clamp |
| PX-m3 | proxy-review Â§MINOR | MINOR | `s.shipMaxHP` accepted with no range validation | CLOSED (commit `c821e93`) | `c821e93` "top-3 fixes: ... fail-closed shipMaxHP clamp"; HEAD `:1528` `else if (!(raw <= 52000.0f)) { clean = 0.0f; why = "above-band"; }` inside the gated `s.valid && s.shipValid` branch |
| PX-m4 | proxy-review Â§MINOR | MINOR | Camera proxy silently becomes "distance from world origin" when the re-resolve fails, with no log | CLOSED (commit `56d6749`) | `56d6749` "... PX-m4 camSrc log"; the log-only fix the triage decided. The `s_camWorld/s_camPlayer/s_camShip` cache was deliberately NOT built (medium-low risk) |
| PX-m5 | proxy-review Â§MINOR | MINOR | Fallback logging is attempt-based (`% 60`), success log unthrottled | CLOSED (commit `56d6749`) | `56d6749` "... PX-m5 pick-log throttle"; the pick line shares `s_proxyLogLast`'s 1 s throttle and always logs on first spawn / source change |
| PX-m6 | proxy-review Â§MINOR | MINOR | The 128-ship selection window is silent when clamped | CLOSED (commit `56d6749`) | `56d6749` "... PX-m6 clamp log"; one-shot `clamped=128 of n=%u` per distinct n |
| PX-n1 | proxy-review Â§NIT | NIT | "byte-identical to the pre-proxy path" is false (two extra stores run with `GhostProxy=0`) | FIXED (doc) | verified 2026-11-08 at `fb82566`: no "byte-identical" string survives in the proxy path (the only hit is `:4037`, the unrelated StageLog line); the prologue `:2288-2289` scopes the claim to "this block" |
| PX-n2 | proxy-review Â§NIT | NIT | `outIdx`/`outMax` exist only to feed one log line | ACCEPTED RISK | review: "Fine; do not let them accrete into a selection signal" |
| PX-n3 | proxy-review Â§NIT | NIT | float `==` in the tie-break | ACCEPTED RISK | review: "intentional and documented… Noted only so it is not fixed later" |
| PX-n4 | proxy-review Â§NIT | NIT | `GetShipEntity` skips the handle sign-mask the design note documents | ACCEPTED RISK | pre-existing, shared with the NPC lane; review: "unverified; do not fix without a live read" |
| PX-n5 | proxy-review Â§NIT | NIT | First frame shows the ghost at the source, not the peer | ACCEPTED RISK | review: "no fix worth taking" |

## D. C2 death-path review — `audit/REVIEW-C2-death-path-2026-11-08.md`

| id | source | severity | description | status | evidence |
|---|---|---|---|---|---|
| C2-B1 | REVIEW-C2 Â§BLOCKER | BLOCKER | Identity-less mirror (`objId == 0`) can never settle and is marked locally dead while alive, for ever | FIXED, UNOBSERVED | `c2475b3` "C2 wire-compatible half: latch fixed (mark only when settled, out-param distinguishes already-dead), repeat EF_DEAD while dead, decode cross-check". No live capture of an `objId=0` corpse |
| C2-M1 | REVIEW-C2 Â§MAJOR-1 | MAJOR | `killed == true` asserted by control flow, not the engine | CLOSED (commit `c821e93`) | `c821e93` "... KillGuardEntity returns the engine verdict (Life==0xFFFF) instead of control flow"; HEAD `:7330` `static bool KillGuardEntityInner(Entity* e, bool notifyPeer, KillRefusal* why);` and `:7331` `static bool KillGuardEntity(Entity* e)`. Previously `void` at `:7152` (`7c48731`) |
| C2-M2 | REVIEW-C2 Â§MAJOR-2 | MAJOR | "bounded, never abandoned" is unbounded | CLOSED (commit `a9319c4`) | `a9319c4` "... terminal state after CLAIM_MAX_ATTEMPTS stops touching the body"; HEAD `const bool terminal = (at.n >= CLAIM_MAX_ATTEMPTS);` + `reason=terminal-drop`; that branch does no `MarkMirrorKilledLocally`/`SetEnabled`/`SetLife`/`CorpseLatchArm` |
| C2-M3 | REVIEW-C2 Â§MAJOR-3 | MAJOR | Encode-side `hp == 0xFFFF â‡’ dead = 1` kills bodies the sender calls alive (recycled service at first sight) | FIXED, UNOBSERVED | `1075bae` "C2 4.1: encode-side cross-check in EmitGuardEntity (dead=>sentinel, sentinel=>dead) after the life-watch block, deduped log, no wire change" — placed after the life-watch, per the fix. Trigger `Life==0xFFFF` with dead flag clear still not captured |
| C2-m1 | REVIEW-C2 Â§MINOR-1 | MINOR | Log-volume regression: 20 lines per unsettled body, no global cap; escalation line withholds the refusal reason | CLOSED (commit `00dc78b`) | `00dc78b` "C2-m1 kill-refusal reason + log cap"; HEAD `:4791` `static inline bool ClaimLogAllowed() { return s_claimLogs < CLAIM_LOG_MAX ? (++s_claimLogs, true) : false; }` and `:5485` `... lastRefusal=%s`, `KillRefusalName(why)` (`enum KillRefusal` at `:4762`) |
| C2-m2 | REVIEW-C2 Â§MINOR-2 | MINOR | The packet death path asserted success blindly | CLOSED (commit `56d6749`) | `56d6749` "... C2-m2 real kill verdict on the packet path"; HEAD `const bool killed = GuestKillMirrorEntity(es.objId, dent, true, &alreadyDead, &why);` - the blind `applied = true` is gone. The stale "move GktMarkPushed" half was struck earlier (the branch is the packet path) |
| C2-m3 | REVIEW-C2 Â§MINOR-3 | MINOR | Every corpse is a permanent chunk resident -> 4 chunks at 128 corpses (26 records/chunk = 1368 B / 52 B); all-or-nothing reassembly means losing any one chunk loses the whole snapshot | CLOSED (commit `249133b`) | `249133b` "HO-3 retire the dead enemies= channel (hostile=/unknown= are the only hostile reporting); C2-m3 corpse budget (age 30s / cap 24 records, one-chunk bound); decomp.py evidence sha fixed for both arms" - `CorpseKeepSec()` (`phase1.cpp:4170-4176`) reads `[Coop] CorpseKeepSec` (default 30, floor 0 = never age) and the encoder caps corpse records at 24 (< the 26-record chunk), oldest-first, whichever binds first. Packet-only: the entity, `es.dead` and the death lanes are untouched. `fe1b178`'s 4-chunk arithmetic stays as the pre-fix record |
| C2-m4 | REVIEW-C2 Â§MINOR-4 | MINOR | `GuestKillMirror=0` now means "claim for ever + freeze the mirror", not "do nothing" | CLOSED (commit `56d6749`) | `56d6749` "... C2-m4 GuestKillMirror=0 retires the claim" - `GktAttemptClear` + the bounded `killDisabled=1` counter |
| C2-n1 | REVIEW-C2 Â§NIT-1 | NIT | Selftest "deaddelta" is satisfied through the cross-check, not the dead bit; needs a `dead=1, hp=50` pass | CLOSED (commit `00dc78b`) | `00dc78b` "C2-n1 half-dead selftest pass"; HEAD `net.cpp` builds `half.ents[0].dead = 1; half.ents[0].hp = 50;` and asserts `halfOut.ents[0].hp == 0xFFFFu`; the selftest line now ends `halfdead=%s` |
| C2-n2 | REVIEW-C2 Â§NIT-2 | NIT | `GktAttemptSlot` evicts round-robin at 256 and keys `objId==0` on `(0, ent)`, so `attempts=` is not monotonic | **CLOSED (static)** | confirmed at `phase1.cpp:4740-4770`: `for (…) if (objId) {…objId==…} else {…objId==0 && ent==…}`; `slot = s_gktAttemptNext % 256; ++s_gktAttemptNext;`; `GktAttemptClear` resets in place and frees no key (`:4762-4771`, comment `:4759-4761`). Misbehaves at the **257th distinct claim** (below that the table only appends). The `(0, ent)` branch is **unreachable today** — the only call site is gated `es.dead && es.objId` (`:5379`, `:5389`). Reachability: â‰¤32 claims per snapshot (`SyncMaxEntities` default 32), so ~8 captures' worth â†’ not a per-fight bug, a session-length one (257 distinct dead objIds ever). C2-M2's `terminal` state can then never be reached for an evicted body |
| C2-n3 | REVIEW-C2 Â§NIT-3 | NIT | `[Cap] ... dead=1` fires for both predicates; the live-report oracle cannot tell which won | CLOSED (commit `00dc78b`) | `00dc78b` "C2-n3 capture line names the deciding predicate"; HEAD `:4323` `L("[Cap] ent=%08X dead=1 via=%s ai=%08X (captured into the snapshot)\n", e, via, ai)` with `via` = `engine-flag`/`engine-alive`/`no-health-service`/`none` (`:4319-4322`) |

## E. C2 implementation spec open items — `ops/evidence/c2-implementation-spec.md`

| id | source | severity | description | status | evidence |
|---|---|---|---|---|---|
| P1 | c2-implementation-spec Â§P1 | MAJOR | Return contract of `GuestKillMirrorEntity` must separate "refused" from "settled/already dead" or S4 is unsafe | FIXED, UNOBSERVED | `c2475b3` "…out-param distinguishes already-dead…" is the contract change P1 demanded; no capture |
| P2 | c2-implementation-spec Â§P2 | MINOR | Whether a corpse is packed on every capture pass (`[Cap]` is deduped per pointer) | **CLOSED (static)** — yes, by design | the `[Cap]` dedupe is log-only (`s_capDead[64]`, `phase1.cpp:4299-4306`); the encoder forces a record for any dead body: `if (e.dead != sh->st.dead \|\| e.dead != 0u) mask |= EF_DEAD;` (`net.cpp:242`) so `if (mask == 0) continue;` can never skip a corpse. 17 B/pass steady state (16 fixed + `EF_DEAD`), 45 B while falling. No capture-side `dead` filter between the gate and `EmitGuardEntity` (`:4541-4544`). Residency is caused by `net.cpp:242`, so age-out must be in the encoder/selection. Also: the register's "2 datagrams at >80 corpses" is arithmetic-wrong (1368 B/chunk Ã· 52 B = 26 records â†’ 80 corpses = 4 chunks); direction unchanged. Residual live unknown = ragdoll *duration* only |
| P3 | c2-implementation-spec Â§P3 | MINOR | The actual snapshot rate (20 Hz vs `EntitySyncTick` ~10 Hz) is unmeasured, so the byte cost is unbounded | **CLOSED (static)** | two gates in series: `if (++tick < 6) return;` (`phase1.cpp:5739`) then `snapInterval = g_snapHz > 0 ? 1000u/g_snapHz : 0u` with `s_lastSnapMs` (`:5814-5817`), both enclosing `CaptureGuards` + `Net::SendEntities`. Effective = `min(fps/6, SnapshotHz)` â†’ **10 Hz @60 fps, 5 Hz @30 fps**; the 20 Hz key only binds above ~120 fps. Byte cost @52 B Ã— 128 = 6,656 B â†’ 5 chunks â†’ 6,816 B/snapshot = **68,160 B/s @10 Hz / 34,080 B/s @5 Hz**; default `SyncMaxEntities=32` â†’ 17,280 B/s |
| P4 | c2-implementation-spec Â§P4 | MAJOR | `ApplyGuards`'s Life min-clamp behaviour on a `0xFFFF` sentinel was not re-read | **CLOSED (static)** — safe; the premise is wrong | `ApplyGuards` writes no Life at all (`Select-String "Life"` over `:5181-5530` â†’ two comments). The clamp is a **max** clamp in `ApplyRelayedHealth` (`:5137-5174`, called from `:5365`): `const int relayed = (int)(int16_t)es.hp; // 0xFFFF -> -1` â†’ `if (relayed < 0) { death lane }`; then `const int cur = (int)*(int16_t*)(svc+0x5C); if (cur < 0) return;` and `if (want > maxLife) want = maxLife; if (want <= 0 \|\| want == cur) return;`. All comparisons signed `int`; `0xFFFF` never reaches the clamp. Amend `c2-implementation-spec.md:438-439` and Â§7-P4 |
| P5 | c2-implementation-spec Â§P5 | MINOR | Whether a kill datagram advances `g_txSinceReset` (S10's epoch assumption) | **CLOSED (static)** — yes, it does | `if (++g_txSinceReset > EPOCH_PACKETS) { memset(g_txShadow...); g_txSinceReset = 0; ++g_txEpoch; }` sits at the top of `EncodeEntityPacket` (`net.cpp:200`), the only encoder on the entity lane (`SendEntities`, `net.cpp:829`). `GuestPushDeath` builds `out.ents[0].kind = KIND_KILL; out.ents[0].hp = 0xFFFF;` and calls `Net::SendEntities(out)` (`phase1.cpp:4782-4808`); the host lane `SendHealthEvent` builds the same packet. **S10's assumption is false as written**: the boundary is every 65 datagrams of *any* kind, so a kill burst advances it early and forces a full-record snapshot (shadow memset). `CLAIM_EPOCH_SNAPSHOTS=64` (`:4733`) is a local apply-pass counter, not the wire epoch |
| P6 | c2-implementation-spec Â§P6 | MINOR | Capture-gate cost of the promotion scan at 256 claims vs `perf-budget.md` | **CLOSED (static)** — negligible, conditional on shape | the scan does not exist yet (no `s_gktAttempt` walk in `CaptureGuards`; only `:4741`/`:4763`/`:5389`). 256 Ã— (1 compare + 1 flag) â‰ˆ 10Â³ scalar ops, 4 KiB table â†’ **< 1 Âµs**, exactly at `perf-budget.md` Â§A.4 rule 5's ceiling ("no linear table scan on a per-tick path above 256 entries"). Re-running the capture gate per claim would be 256 Ã— â‰¤96 â‰ˆ 24.6 k derefs â‰ˆ the whole entity walk at N=250 — **spec must forbid that**: membership test against `sel[]`/`usedEnt[]` only |
| P7 | c2-implementation-spec Â§P7 | MINOR | No captured corpus of case (b)/(c) kills | OPEN - NEEDS RUN | no capture; the run must record `[Cap] ent=%08X dead=1 via=hp` with the body still standing, plus its `via=engine-flag` counterpart |

## F. Resolver short-circuit — `ops/evidence/resolver-shortcircuit.md`

| id | source | severity | description | status | evidence |
|---|---|---|---|---|---|
| RES-1 | resolver-shortcircuit Â§4 | MAJOR (latent) | `0xA1F160` calls `sub_A1E8D0` with owner 0, so one `entry+8 == 0` slot resolves every non-matching id to 0 -> `ResolveEntityById` null -> ghost drop/respawn loop | **CLOSED (static)** - short-circuit confirmed; retry safe | `0xA1F193` `push 0` is the owner argument, `0xA1F1A0` `mov esi,[eax+8]` is the load that returns the null object, and `0xA1F19E` `jz` / `0xA1F1B5` `retn 8` skip `sub_A076F0` (source 2, `0xA1F1BF`) and `sub_A1DC00` (source 3, `0xA1F1E4`). The compare is `while ( v8[2] != a2 && (*v8 != a3 || v8[1] != a4) )` with a 16-byte stride. The **only** writer of `entry+8` is `sub_A20230` (`v3[2] = a1;` at `0xA20275`, no null filter), called at `0xA35A10` with `sub_4061F0`'s result (`0xA359FA`), which returns 0 only on a failed allocation (`if (!a1) return 0;` `0x4061F9`; double-failure loop `0x406254`). Lock `0x4DD601C` is a `CRITICAL_SECTION` (`sub_D587F0` = `EnterCriticalSection`, `sub_AC6580` = `LeaveCriticalSection`) -> recursive; `sub_A1DC00` is two `sub_A5B4F0` radix-tree lookups with the error out-param 0 -> idempotent. **Action:** one bounded source-3 retry in `ResolveEntityById` (`:5100`), never a re-call of `0xA1F160` (that re-hits the poisoned slot). Evidence `ops/evidence/register-re-closures-4.md` Â§1 |

## G. Double base-add — `ops/evidence/double-base-add.md`

| id | source | severity | description | status | evidence |
|---|---|---|---|---|---|
| DBA-1 | double-base-add Â§7 | MAJOR | `base() + 0x00FB3220` jumps mid-function; correct call is `base() + 0x00BB3220` with `__cdecl` and 2 args; comment at `7826-7827` also stale | CLOSED (commit `c821e93`) | `c821e93` "top-3 fixes: delete the double-base-add probe block (unreachable)"; `git grep "0x00FB3220" HEAD -- src/` -> only the explanatory comment at `:8641`, no live call site |

## H. HostileOnly defect — `ops/evidence/hostileonly-defect.md`

| id | source | severity | description | status | evidence |
|---|---|---|---|---|---|
| HO-1 | hostileonly-defect Â§3 | MAJOR | `HostileOnly` never marks an enemy: the predicate answered the wrong question and would reject everyone | FIXED | `590f68f` "A28 fix: HostilityToPlayer (0x17114C0 subject-first, UNKNOWN=0), counters before the gate, scope line gains hostile/unknown/captures/sentPerCap/HostileOnly" |
| HO-2 | hostileonly-defect Â§2 | MINOR | Gate off by default and invisible in the log | FIXED | `590f68f` scope line now carries `HostileOnly` + `hostile/unknown`; the default itself is left at 0 by design |
| HO-3 | hostileonly-defect Â§4 | MINOR | `enemies=` is a different, self-declared-dead predicate (`weapon \|\| guardIcon`) | CLOSED (commit `249133b`) | `249133b` "HO-3 retire the dead enemies= channel (hostile=/unknown= are the only hostile reporting)" - the scope line at `:9422` prints `candidates= inRadius= hostile= unknown= sent= captures= sentPerCap=` and no `enemies=`. Pre-fix record: `590f68f` re-based the gate only; the dead predicate was `weapon || guardIcon` (`:3785`), printed at `:9314` |
| HO-4 | hostileonly-defect Â§8 | NIT | What `0x1719FF0` / `0x17114C0` return for real candidate bodies is unsettled | OPEN - NEEDS RUN | needs the measurement run; `[Sync] ... hostile=`/`unknown=` over real bodies. R2-NIT-2 settled the return contract statically {0,1}; what a body answers is still unmeasured |

## I. Units integrity — `ops/evidence/units-integrity.md`

| id | source | severity | description | status | evidence |
|---|---|---|---|---|---|
| UNIT-1 | units-integrity Â§1 | MINOR | `00527BA0` was named for something it is not; size 117 was correct | FIXED | `3d8be76` "units: rename 00527BA0 -> ListNodeAcquireAndTag (size 117 was correct); gate size rule (38 checked, 0 mismatched)" |
| UNIT-2 | units-integrity Â§2 | MINOR | Nine units have no candidate to check, so rule 4 counts but does not check them | **OPEN - RE-GATED, precise request 2026-11-10** | Not settled. The gate prints only the tally: `recorded sizes checked against the extraction header: 38   mismatched: 0   no candidate to check: 9` (`py tools/spine_gate.py`, VERDICT: OK). The `no candidate` branch in `tools/spine_gate.py` does not print the unit key, so the nine are **not** enumerated here and no candidate was produced - naming nine keys from an unrun diff would be a guess. **Request:** (1) log the unit key in that branch and re-run to capture the nine; (2) `lookup_funcs` each VA in `AC4BFSP.exe.i64` - a real `fn` with a sane size means a candidate can be produced (`tools/decomp.py add <va>` -> claim -> `submit --evidence`); a `null`/"Not a function" answer is the recorded reason for permanently-uncandidateable. Evidence `ops/evidence/register-re-closures-4.md` Â§3 |
| UNIT-3 | units-integrity Â§2 | MAJOR | `00C4F2A0` may be a slice of a 25 KB function -> its receipt is over a slice, and every claim resting on it needs re-reading | **CLOSED (static)** - separate function, unit valid | `lookup_funcs`: `0xC4DE20` = `sub_C4DE20` size `0x5D`, `0xC4F2A0` = `sub_C4F2A0` size `0x2F7` (=759), `0xC4F597`/`0xC4F598` = "Not a function". `sub_C4DE20`'s whole body is 23 instructions ending `jmp sub_C54010` (tail call, `0x9B`) - **no 25 KB function exists at that address in this idb**. Bytes: `0xC4F290` `... 00 CC CC CC CC | 53 8B DC 83 EC 08 83 E4 F0 83 C4 04 55 8B 6B 04` (int3 pad + aligned-frame prologue) and `0xC4F590` `5D 8B E3 5B C2 04 00 | CC x10 | 53 ...` (`pop ebp; mov esp,ebx; pop ebx; ret 4` ending exactly at `0xC4F2A0+0x2F7 = 0xC4F597`, then pad then `sub_C4F5A0`). Eight code xrefs to the entry (`sub_4BDF10`, `sub_50CBF0`, `sub_519290`, `sub_5B7140`, `sub_79E250`, `sub_7B4010`, `sub_C3F950`, `sub_C4F5A0` at `0xC4F607`). No receipt resting on `00C4F2A0` needs re-reading. Evidence `ops/evidence/register-re-closures-4.md` Â§4 |
| UNIT-4 | units-integrity Â§4 | MINOR | `decomp.py` evidence-path split (submit vs check) | CLOSED (commit `249133b`) | `249133b` "... decomp.py evidence sha fixed for both arms" - submit and check now share one evidence path (pre-fix citation: `:234` submit, `:284` check) |
| UNIT-5 | units-integrity Â§4 | MINOR | A zero-byte evidence file can still be hashed into a receipt - silent loss | CLOSED (commit `249133b`) | `249133b` "... decomp.py evidence sha fixed for both arms" - a zero-byte evidence file is rejected before `receipt["evidence_sha"] = sha(b)` (pre-fix site: `:234`) |

## J. Object-id width audit — `ops/evidence/id-width-audit.md` (R1-R6)

| id | source | severity | description | status | evidence |
|---|---|---|---|---|---|
| R1 | id-width-audit Â§6 | NIT | `phase1.cpp:8379` compares a 32-bit `0xFFFFFFFF` null sentinel in 64-bit space; a minted id of exactly that value prints as `null` | CLOSED (static) | HEAD `:8968` `if (id != 0 && id != 0xFFFFFFFFull)`, `:8969` `band = (id >= 0xF0000000ull) ? "minted" : "portable";`, `:8973` prints both halves (`id >> 32`, `id & 0xFFFFFFFFu`). The mint band is `[0xF0000000, 0xF8000000)` (`:8880-8881`), so a minted id cannot equal `0xFFFFFFFF`; that value is the engine's null sentinel, which is what the check is for |
| R2 | id-width-audit Â§6 | NIT | `:8380` band label is high-half-blind: any id with `HIDWORD != 0` is labelled `portable` | CLOSED (static) | HEAD `:8969` compares the full 64-bit value and prints both halves at `:8973`; `git blame` -> `e812018` (2026-10-28), before the audit. An id with `HIDWORD != 0` is `>= 0xF0000000` and labels `minted`. The `:8380` citation was pre-rewrite |
| R3 | id-width-audit Â§6 | NIT | Same high-half-blind band test in the `[KH]` diagnostic at `:7050` | CLOSED (static) | HEAD `:7660` `const unsigned int band = (objId >= 0xF0000000ull && objId < 0xF8000000ull) ? 1u : 0u;` and `:7662` prints `minted`/`authored`; blame `38ea502` (2026-10-29). Not high-half-blind |
| R4 | id-width-audit Â§6 | MINOR | Ghost liveness depends on registry *coverage*: a locally minted id may never resolve, so the ghost is dropped every frame | **WITHDRAWN (refuted)** | `27035ae` "ops: R4 refuted (minted ids do resolve - insert filter excludes only 0xF0000000 band, mint inserts unconditionally, resolver source 3 hits the map); new short-circuit hazard flagged". Refuted at commit level, not by the audit doc itself |
| R5 | id-width-audit Â§6 | MINOR | `GuestObjFindResolve` lets the guest resolve a host id; per-process mint means it can match the wrong body | OPEN - CODE (after run) | `GuestObjFindResolve` (`:5147`) binds and logs `[Mirror] objId=%llu rebound via resolver ent=%08X` - one side only, no mint-band check on the resolved id. Audit: "an aliasing hazard, not a width hazard" |
| R6 | id-width-audit Â§6 | MINOR | `proxy-source-fix-spec.md` prescribes `ObjIdKey()` as a truncation helper — do not implement as specified | FIXED (doc) | spec amended 2026-11-08: Â§3.1 carries an amendment banner that keeps the original sentence as the record, and all four sites (`:199`, `:248`, `:301`, `:455`) drop `ObjIdKey`; `git grep -n "ObjIdKey" HEAD -- .` â†’ **no matches**, no helper added |

## K. Consistency audit — `ops/evidence/consistency-audit.md` (D1-D20)

All corrections are "text to apply, not applied" (audit's own words). Severity mapped HIGHâ†’MAJOR, MEDIUMâ†’MINOR, LOWâ†’NIT.

| id | source | severity | description | status | evidence |
|---|---|---|---|---|---|
| D1 | consistency-audit Â§2 | MAJOR | `SCENARIOS.md:48` says proto 10 | CLOSED (doc) | `SCENARIOS.md:6` "Re-validated 2026-11-08 against proto 11. The proto/size/log-literal lines below were corrected"; `:48` no longer says proto 10 and `:161` says "proto 11 adds" |
| D2 | consistency-audit Â§2 | MAJOR | `SCENARIOS.md:158` says proto 9 | CLOSED (doc) | `SCENARIOS.md:158`: "Banner (2026-11-08 sweep): the proto-10 record below is kept as history -- the current header is" |
| D3 | consistency-audit Â§2 | MAJOR | `SCENARIOS.md:169,176` give 9->10 sample log lines | CLOSED (doc) | same banner at `:158` marks the block historical; `:6` says the proto/size/log-literal lines were corrected |
| D4 | consistency-audit Â§2 | MAJOR | `SCENARIOS.md:437` denies `worldId` exists | CLOSED (doc) | `SCENARIOS.md:454-457`: "EntityWireHeader is ... + **worldId (u64, at +20)** ... The earlier text on this page ("there is no `worldId`") was the pre-11 definition and is wrong for this build." |
| D5 | consistency-audit Â§2 | MINOR | `SHIFTS.md:88,106` still proto 9 / 560; file not in `EVIDENCE-INDEX.md` | FIXED (doc) | 2026-11-08: the text is retained as history and corrects itself at `:107-113` ("Historical (proto 9/10 measurement) … The 560 above is not the current size"); the missing index row was **added** to `EVIDENCE-INDEX.md` (ops table 10 â†’ 11 rows) |
| D6 | consistency-audit Â§2 | MINOR | `PLAN-STATIC-WORK.md:235` contradicts `:197` in the same file | CLOSED (doc) | both now agree: `:197` "sizeof(EntityPacket) = 6672 bytes (7184 was the proto <=10 struct)" and `:235` "EntityPacket at 6,672 bytes (7,184 was the proto <=10 struct)" |
| D7 | consistency-audit Â§2 | MAJOR | `PLAN-CLOSURE.md:61,:221` record N6 as CLOSED-NEGATIVE although max HP is on the wire | CLOSED (doc) | `PLAN-CLOSURE.md:61` now "**SUPERSEDED** ... **Corrected 2026-11-08 against proto 11.** ... `PlayerState` **has `shipMaxHP`**" |
| D8 | consistency-audit Â§2 | MINOR | `PLAN-STATIC-WORK.md:53` plans a thing that already shipped | CLOSED (doc) | `:53`: "**max HP (`+0xB4`) is already on the wire** as `shipMaxHP` in proto 11"; the remaining work is consumption |
| D9 | consistency-audit Â§2 | MINOR | `PROTOCOL-LEDGER.md:46` truncates the changelog it quotes | FIXED (doc) | 2026-11-08: quote restored to the full `netstate.h:141-142` line, including `(GcLShip+0xB4) + shipClass (entity+0x9C) added;`; the dropped clause is named in a banner under the code block |
| D10 | consistency-audit Â§2 | MAJOR | `PROTOCOL-LEDGER.md:166,:389,:407` carry an unresolved 6704 | CLOSED (doc) | `PROTOCOL-LEDGER.md` Â§9.2 settles it: `:172` "6672 by arithmetic (16 + 128x52, settled 2026-11-08)"; `:397` "6704 double-counts it"; `:418` "6704 = 6672 + 32 is one EntityWireHeader counted twice" |
| D11 | consistency-audit Â§2 | MAJOR | `PROTOCOL-LEDGER.md:436-437` (U10) rests on a comment that no longer exists | FIXED (doc) | 2026-11-08: U10 row rewritten against code — `sizeof(PlayerState) = 576 B` is at `net.cpp:629` (was cited `:576`), the X4b size-mismatch comment at `:547-562` / `:595-601` (was `:540-541`), the changelog at `netstate.h:141` |
| D12 | consistency-audit Â§2 | MAJOR | `authority-model.md` says `EntityState` is 56 B in three places, 52 in a fourth | CLOSED (doc) | `authority-model.md:129` "`EntityState` is **52 B at proto 11** (56 B pre-11, `hullHP` removed)"; `:281` "52 B (proto 11; 56 B pre-11)" - consistent |
| D13 | consistency-audit Â§2 | MEDIUM | `authority-model.md:284` certifies 6704 | CLOSED (doc) | `authority-model.md:131` keeps 6704 as history and self-corrects: "(As landed at proto 11 the size is 6672, not 6704 -- 16 + 128x52 ...)" |
| D14 | consistency-audit Â§2 | MEDIUM | `c2-implementation-spec.md:519` asserts the pre-batch layout "stands" | CLOSED (doc) | target sentence gone: `c2-implementation-spec.md:519` is empty and the file contains no `pre-batch` and no `U10` |
| D15 | consistency-audit Â§2 | — | `PROTOCOL-LEDGER.md:156-157` header 20 B | WITHDRAWN | Audit: "One further item (D15) was **raised and withdrawn after re-checking**, and is kept so it is not re-raised." |
| D16 | consistency-audit Â§2 | MEDIUM | `interpolation-and-clock.md:433` computes from a 560 base | CLOSED (doc) | `:433`: "The old 560 base is the proto <=10 layout (`wire-audit.md:70-72` is that measurement), not the current one." |
| D17 | consistency-audit Â§2 | LOW/MEDIUM | `selection-budget.md` labels 7184 as the current struct | CLOSED (doc) | `selection-budget.md:8,:199`: "the **pre-proto-11** `EntityPacket`; **6,672 B** since proto 11" / "7184 was only `sizeof(EntityPacket)` **before proto 11**" |
| D18 | consistency-audit Â§2 | MEDIUM | `ledger-claim-verification.md:381` says the oracle still speaks proto 9 | CLOSED (doc) | `:381-382`: "(Correction: this bullet originally said `tools/peer9.py` still spoke proto 9 ...) `tools/peer9.py` speaks `NET_PROTO_VER = 11`" |
| D19 | consistency-audit Â§2 | LOW | `netstate.h:119` is cited for `NET_PROTO_VER`, which is at `:126` | FIXED (doc) | 2026-11-08: the constant is at `netstate.h:141` (read at `fb82566` — the `shipClass` comment block moved it again, from `:126`). 13 live citations re-pointed to `:141` across `SCENARIOS.md`, `RELEASE-PROFILE.md`, `INI-KEYS.md`, `TWO-MACHINE-RUNBOOK.md`, `PLAN-CLOSURE.md`, `PLAN-STATIC-WORK.md`, `PROTOCOL-LEDGER.md`, `ledger-claim-verification.md`, `mtu-fragmentation.md`. `consistency-audit.md` Â§D19 keeps `:119`/`:126` as the audit trail |
| D20 | consistency-audit Â§2 | LOW | `PLAN-CLOSURE.md` contains the same table twice | CLOSED (doc) | only one `\| N6 \|` row remains in `PLAN-CLOSURE.md` (count = 1); the duplicated table is gone |

## L. Consistency audit unproven claims — `ops/evidence/consistency-audit.md` Â§4 (U1-U10)

Included because each implies work (a probe, a decompile, or a citation fix) before it may be cited as fact.

| id | source | severity | description | status | evidence |
|---|---|---|---|---|---|
| U1 | consistency-audit Â§4 | NIT | Max-setter vtable slot `0x130` is not recorded in any current document; not decompiled | WITHDRAWN (not a defect) | `AUDIT-TRIAGE.md` Â§5: "`0x130` is recorded in no document and bound by no code path; adding it is optional documentation, not a defect" |
| U2 | consistency-audit Â§4 | MINOR | `shipMaxHP` offset `+556` was unchecked against `netstate.h`'s field order | FIXED | `5f4b1a5` "PROTO 11: add PlayerState.shipMaxHP (GcLShip+0xB4) for proxy ship selection; sizeof 560->576 (16-byte alignment, verified with class layout)"; `wire_model_test.py` passes with `shipMaxHP @556` (session-diff-review Â§Oracle) |
| U3 | consistency-audit Â§4 | MINOR | No captured line decodes/applies `shipMaxHP` on the receiver | FIXED, UNOBSERVED | `f5ec107` "GhostProxy (default 0): duplicate a local ship matching the peer's max hull…"; consumer exists (`phase1.cpp:1493`) but still no capture |
| U4 | consistency-audit Â§4 | NIT | 6704's provenance is inference from arithmetic, not the batch's own derivation | CLOSED (doc) | duplicate of D10, which `PROTOCOL-LEDGER.md` Â§9.2 resolves (`:172`, `:397`, `:418` above) |
| U5 | consistency-audit Â§4 | NIT | `netstate.h:110`/`:182` `EF_HULLHP` citations are plausibly stale — the flag no longer exists | FIXED (doc) | 2026-11-08: the only `EF_HULLHP` token left is `netstate.h:210` ("bit 3 retired: `EF_HULLHP` …"), which is the correct retirement note; `:110` is the hullHP-removal note and `:182` is `EntityPacket`. The stale citation was in `STATUS-TRUTH.md:119` and is corrected to `:210` |
| U6 | consistency-audit Â§4 | NIT | `0x107D1D0` as "swap-and-pop" is the dispatch's anchor, not a documented claim | WITHDRAWN (not a defect) | `AUDIT-TRIAGE.md` Â§5: "`0x107D1D0` \"swap-and-pop\" is the dispatch's own anchor, not a claim in any document - nothing to correct" |
| U7 | consistency-audit Â§4 | NIT | `sub_1038330` resolving specifically to class `GcLShip` (1961215795) was not verified | FIXED (doc, labelled unverified) | 2026-11-08: no live `STATUS-TRUTH.md:71` claim survives the rewrite; the residual claim is `hull-hp-found.md:89` (+ `ship-test-harness.md:19`). `hull-hp-found.md:89` and `STATUS-TRUTH.md` row 1 now state that the *class* rests on the vtable-slot + `sub_120FD80` allocator trail, **not** on decompiling `sub_1038330` (never opened in IDA) |
| U8 | consistency-audit Â§4 | NIT | `1961215795 == crc32("GcLShip")` asserted, not recomputed | FIXED (doc) | 2026-11-08: recomputed `zlib.crc32(b"GcLShip") == 0x74E5C733 == 1961215795` — the asserted number is **correct**. Row added to `crc-name-oracle.md`; `STATUS-TRUTH.md` row 1 now cites the recomputation |
| U9 | consistency-audit Â§4 | NIT | Whether `LESSONS.md`'s "the game sends 560" was ever a live measurement | WITHDRAWN (no action) | `AUDIT-TRIAGE.md` Â§5: "whether `LESSONS.md`'s \"the game sends 560\" was ever a live measurement is archaeology: 576 is current at proto 11 and no decision rests on the answer" |
| U10 | consistency-audit Â§4 | NIT | Severity of D14 depends on whether `c2-implementation-spec.md:519` describes the tree or a counterfactual | CLOSED (doc) | moot: it blocked D14, and D14's target sentence no longer exists (`c2-implementation-spec.md` has no `pre-batch`/`U10`) |

---

## Method notes / limits

- Commit log read at `ref/AC4Coop`, `git log --oneline -40` (HEAD `7c48731`). All `FIXED` rows quote the
  subject verbatim; nothing is marked fixed on the strength of a comment or a plan.
- Direct source checks performed this session, used to *refuse* fixes that the commit log does not support:
  `net.cpp:92,490,644,661` (`g_rxStaleChunks`, `DEC_STALE`) Â· `phase1.cpp:1493` (unclamped `shipMaxHP`) Â·
  `phase1.cpp:2707-2709` (camera re-resolve) Â· `phase1.cpp:7152` (`KillGuardEntityInner` still `void`) Â·
  `phase1.cpp:2032,2039` (`MARKER_REMOVE` still commented out) Â· no `ObjIdKey` in `src/` Â·
  no literal "7-byte" in `netstate.h`.
- **Re-check 2026-11-08** (this register's second pass). `ref/AC4Coop` HEAD is `7c48731`; `git status`
  there shows only `M src/netstate.h`, `M src/phase1.cpp`, `?? EVIDENCE-POINTER.md`. Evidence re-read
  from `git show HEAD:src/phase1.cpp` at `:1481,1493,2032,2080-2093,2265-2311,2703-2722,4154-4179,
  4360,4624-4625,5268-5300,7152,7169-7246,7331-7340,8418,8423,9108`, plus WT `:976,1514,2055,7187,
  7204` and `git grep` for `ObjIdKey` over all of `HEAD` (no matches). Claims that did **not** survive:
  PX-m3 "not gated on `s.valid`" (it is — `:1481`); PX-m5 "attempt-based `% 60`" (`cb78403` made it a
  1 s wall-clock throttle); DBA-1 `:7833` (now `:8418`/`:8423`); R4 (refuted by `27035ae`).
- The uncommitted `shipClass` work is **not** the death-path fix and closes none of these ids. Nothing in
  this pass was verified live; every claim above is a source read at HEAD or in the working tree.
- `ops/audit/` does not exist; `REVIEW-C2-death-path-2026-11-08.md` is at `audit/` (repo root).
- **Reconciled 2026-11-09** against `ref/AC4Coop` HEAD `00dc78b` and parent `fe1b178`: every `OPEN` row
  was re-read (code quotes above); `CLOSED (commit)` rows quote the subject that names the item. The
  count was recomputed by bucket, not carried forward. Still not verified: anything live, and the two
  runs P7/HO-4 require.
- Not reviewed and therefore not registered: uncommitted work, `472ef95`/`67d039a`/`3d8be76`'s checker
  internals beyond the finding they produced, and anything requiring IDA or a live two-machine run.


---

## 2026-11-09 build and the commits that followed - reconciled

That batch closed **seven** rows, not six (C2-M2, C2-m2, C2-m4, PX-m4, PX-m5, PX-m6, PX-m2). Two commits
then made the labels stale: `56d6749` landed C2-m2, C2-m4, PX-m2, PX-m4, PX-m5, PX-m6 on the record, and
`00dc78b` closed C2-m1, C2-n1, C2-n3 (SD-m3 only partially: residual logged, removal still skipped). The
commit subjects are the authority; the rows above now say `CLOSED (commit ...)`.

Applied and built (MSBuild Release/x86 clean; spine_gate `receipts: OK` + `without a unit: 0`,
`wire_model_test.py` PASS, `peer9.py --selftest` 576 / 52 / 6672). `NET_PROTO_VER` 11, no wire change.

| id | disposition |
|---|---|
| C2-M2 | **FIXED (commit `a9319c4`)** - the simpler terminal-claim design landed while the dispatch was in flight (`const bool terminal = at.n >= CLAIM_MAX_ATTEMPTS`, `reason=terminal-drop`, body untouched). The competing `ClaimObservedSig`/`sig`/`terminal` variant was NOT applied (skipped, redundant). |
| C2-m2 | **FIXED-IN-THIS-BUILD (unobserved)** - `ApplyPeerHealth` death branch: `applied = KillGuardEntity(...)` and `applied = GuestKillMirrorEntity(...)` instead of blind `applied = true`. The stale "move GktMarkPushed before kill" half of the register row was struck (the branch is the packet death path, not `ApplyRelayedHealth`). |
| C2-m4 | **FIXED-IN-THIS-BUILD (unobserved)** - `GuestKillMirror=0` retires the claim: `GktAttemptClear(objId, ent)` + a bounded `s_gktKillDisabled` counter + `killDisabled=1` on the log line. (`GktAttemptClear` is already defined before `GuestKillMirrorEntity`, so no extra forward decl was needed.) |
| PX-m4 | **FIXED-IN-THIS-BUILD (unobserved, log-only)** - `camSrc` added to `ProxyPick`, reset, set from `camFromShip` (`"ship"`/`"origin"`), printed as `camSrc=%s`. The `s_camWorld/s_camPlayer/s_camShip` cache was deliberately NOT built (medium-low risk; the triage's decided fix is the log). |
| PX-m5 | **FIXED-IN-THIS-BUILD (unobserved)** - the `[GhostProxy] pick` line shares `s_proxyLogLast`'s 1 s throttle, and a first spawn (`++s_pickSpawn`) or source change (`s_pickLastSrcId`) always logs. |
| PX-m6 | **FIXED-IN-THIS-BUILD (unobserved)** - one-shot `clamped=128 of n=%u` log per distinct `n` when the 128-ship window is clamped. |
| PX-m2 | **FIXED-IN-THIS-BUILD (unobserved)** - (new) `g_ghostSyncHP` is clamped at the assignment (next to the `shipMaxHP` clamp): NaN bit-test + `<= 0` -> 0, `> 1e7` -> 1e7, one log per process, and `g_ghostAppliedHP` reset to -1 when cleaned to 0 so the next valid hull re-applies. Both `WriteShipHullHPRaw` sites inherit it. |











