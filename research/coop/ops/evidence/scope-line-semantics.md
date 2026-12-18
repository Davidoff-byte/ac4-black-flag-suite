# `[Sync] scope ... sent=` — what the field actually prints

**Status:** SETTLED from source. **Our reading of `sent=` was wrong.**

- Source of truth: `ref/AC4Coop` **git HEAD**, commit `5f4b1a5`
  (`PROTO 11: add PlayerState.shipMaxHP ...`), file `src/phase1.cpp` (9457 lines).
  Read via `git show HEAD:src/phase1.cpp`; the working tree was **not** used.
- Files touched by this note: this one only. No code change was made.
- Everything below is quoted from that HEAD. Anything I did not verify is marked
  **UNVERIFIED** and is listed again in §7.

---

## 1. The format string and the exact argument order

`src/phase1.cpp:8541-8543`:

```c
            L("[Sync] scope candidates=%u inRadius=%u enemies=%u sent=%u (SyncEnemiesOnly=%d, SyncRadiusM=%d, SyncMaxEntities=%d)\n",
              s_scopeCand, s_scopeInRadius, s_scopeEnemies, s_scopeSent,
              SyncEnemiesOnly(), SyncRadiusM(), SyncMaxEntities());
```

Enumerated in order (no guessing — the conversions are read left to right):

| # | conversion | source expression | meaning |
|---|-----------|-------------------|---------|
| 1 | `candidates=%u` | `s_scopeCand` | characters that survived **all** gates incl. the T13/T21 soldier filter |
| 2 | `inRadius=%u` | `s_scopeInRadius` | of those, inside `SyncRadiusM` of the reference point |
| 3 | `enemies=%u` | `s_scopeEnemies` | of candidates, the ones flagged enemy |
| 4 | **`sent=%u`** | **`s_scopeSent`** | **characters packed into a snapshot record** |
| 5 | `SyncEnemiesOnly=%d` | `SyncEnemiesOnly()` | ini, `[Coop] SyncEnemiesOnly` |
| 6 | `SyncRadiusM=%d` | `SyncRadiusM()` | ini, `[Coop] SyncRadiusM` (default 60) |
| 7 | `SyncMaxEntities=%d` | `SyncMaxEntities()` | ini, `[Coop] SyncMaxEntities` (default 32) |

**`sent=` is `s_scopeSent`.** It is not the radius count, not the candidate count,
not the emit loop index, and not `selN`.

Declarations, `src/phase1.cpp:3254-3257`:

```c
static unsigned s_scopeCand     = 0;  // characters that passed skeleton+bhv+health (+ T13 soldier filter)
static unsigned s_scopeEnemies  = 0;  // of those, the ones carrying the (dead) weapon/icon ids
static unsigned s_scopeInRadius = 0;  // of those, the ones inside SyncRadiusM of the peer
static unsigned s_scopeSent     = 0;  // character states actually packed into a snapshot
```

A whole-file grep for `s_scopeSent` returns exactly four occurrences: the
declaration (3257), one increment (3734), the print (8542), and one reset (8630).
There is **no** second increment path.

---

## 2. Where `s_scopeSent` is incremented, relative to every gate

### 2.1 The only increment — end of the packer

`src/phase1.cpp:3723-3736` (tail of `EmitGuardEntity`, which starts at 3599):

```c
    if (es.dead) {
        ...
    }
    ++count;
    ++s_scopeSent;
    if (deathId) PushHostDeath(deathId, (unsigned int)e, deathPos);
}
```

`++s_scopeSent` is the **penultimate statement of `EmitGuardEntity`**, immediately
after `++count` (3733) and after `pkt.ents[count]` was filled at 3602
(`EntityState& es = pkt.ents[count];`). It is therefore a genuine **post-pack**
count: only a record that was actually written reaches it.

`EmitGuardEntity` has exactly one call site, `src/phase1.cpp:3964`, inside the
emit loop. There is no other caller in HEAD.

### 2.2 Position of that call relative to the gates, the `sel[]` fill and the loop

Order inside `CaptureGuards` (3738-3969):

| line | code | stage |
|------|------|-------|
| 3876 | `if (SyncEnemiesOnly() && !IsFighterBody(kr)) { KrRejectAdd(kr); continue; }` | **T13/T21 soldier filter** (before candidates) |
| 3887-3888 | `++s_scopeCand; if (isEnemy) ++s_scopeEnemies;` | candidate counters |
| 3913-3915 | `nearHost` / `IsRelevantToPeer(...)` gate, `continue` | relevance gate |
| 3923 | `if (scopeR2 > 0.0f && sd2 > scopeR2) continue;` | **radius gate** |
| 3924 | `++s_scopeInRadius;` | radius counter |
| 3925-3930 | `if (selN < SCOPE_SEL_CAP) { ScopeSel& c = sel[selN++]; ... }` | **`sel[]` fill** (`SCOPE_SEL_CAP` = 256, line 3371) |
| 3935-3940 | insertion sort of `sel[0..selN)` | deterministic nearest-first order |
| 3941 | `const int maxEmit = SyncMaxEntities();` | **cap computed here, after the whole walk** |
| 3942 | `for (int s = 0; s < selN && s < maxEmit && count < (uint32_t)MAX_SYNC_ENTITIES; ++s)` | **emit loop** |
| 3943-3963 | re-resolve `sel[s].idx`, re-check `readable`, skeleton + `BhvGenericNPC` | per-candidate re-validation, `continue` on any failure |
| 3964 | `EmitGuardEntity(pkt, count, i, e, bhvC, hc, px, py, pz, nowMs);` | pack |

So per capture: `sent ⊆ { sel[0..min(selN,maxEmit)) } ⊆ { in-radius set }`, hence
**`sent_capture ≤ min(selN, maxEmit) ≤ inRadius_capture`**. The increment is
*after* the gates, *after* the `sel[]` fill, and *inside* the capped loop — exactly
as the earlier audit said.

### 2.3 So how can the printed value exceed 32?

Because **the printed value is not a single capture's count.** It is the sum over
every capture in the 5-second stats window.

`src/phase1.cpp:8515` opens the window, the print is at 8541, and the counters are
cleared afterwards in the same window block:

```c
8515:        if (Net::Enabled() && stNow - s_statsLast >= 5000) {
...
8541:            L("[Sync] scope candidates=%u inRadius=%u enemies=%u sent=%u (...)\n", ...);
...
8630:            s_scopeCand = 0; s_scopeEnemies = 0; s_scopeInRadius = 0; s_scopeSent = 0;
...
8654:        s_statsLast = stNow;
```

`CaptureGuards` is called once per snapshot, `src/phase1.cpp:5119` and `5141`
(`CaptureShips(pkt); CaptureGuards(pkt);`). The snapshot cadence is
`[Net] SnapshotHz`, default 20 (`src/phase1.cpp:148` `int g_snapHz = 20;`, read at
9360 from `[Net] SnapshotHz`).

Therefore, over one 5 s window:

```
sent_window  = Σ over captures of (characters packed in that capture)
             ≤  (#captures in window) × SyncMaxEntities
             ≈ 5 s × 20 Hz × 32 = 3200          (ceiling, before ships eat packet slots)
inRadius_window = Σ over captures of (in-radius candidates in that capture)
candidates_window = Σ over captures of (candidates in that capture)
```

`maxEmit` is computed **inside each capture** (3941) and the print is **outside and
after every capture** (8541). Nothing about the line says "this snapshot".

**Arithmetic check against the observed line** (`17924:479`: candidates=1128,
inRadius=1111, sent=1111): 1111 ≪ 3200, i.e. a perfectly ordinary window sum of
~11 emitted characters per snapshot at 20 Hz. Under the per-snapshot reading it was
impossible; under the window reading it is unremarkable. The same holds for the
other quoted values (173, 131, 452, 498, 51, 30, 22, 3).

**`sent == inRadius` exactly (1111 = 1111)** is also explained, and is a *positive*
signal, not a defect: both sides are sums over the same list of captures, and per
capture `sent ≤ inRadius`. Equality means that in **every** capture of that window
nothing was dropped between the radius gate and emission — the in-radius population
never exceeded `maxEmit` (so the cap never truncated) and no body failed the
mid-capture re-validation. It says nothing at all about `SyncEnemiesOnly`: both
counters are downstream of that filter.

Per capture this equality can only happen when `inRadius ≤ maxEmit`; per window it
is simply the sum of many small captures.

---

## 3. Verdict

**`sent=` is a post-emit count, but a post-emit count *accumulated over a 5-second
window* — not a per-snapshot count, and it is not a pre-cap selection count.**

- Post-emit: yes (`++s_scopeSent` after `++count`, only path).
- Per-capture: **no.** The counters are zeroed once per `[Net]` stats window
  (8630), not per `CaptureGuards` call.
- Bounded by `SyncMaxEntities`: **only per capture.** The window total is bounded by
  `SyncMaxEntities × captures_in_window`.

The code that settles it is the pair of line numbers, both quoted above:
`8630` (`s_scopeSent = 0;` — the only reset, inside the 5 s window block) and
`3734` (`++s_scopeSent;` — the only increment, inside the per-snapshot packer).

**Why our reading was wrong:** §4 of `verdicts-from-logs.md` and §5 of
`hostileonly-defect.md` both compare `sent` directly to `SyncMaxEntities` and to
`candidates` as if the line described one snapshot. It does not. Two consequences
follow, and §5 of `hostileonly-defect.md` reached the wrong conclusion from exactly
this premise — it inferred "older / unpatched binary, or an increment path that is
no longer in the tree" (hostileonly-defect.md:193, table row 267). No binary
mismatch is needed: `sent=173` with `SyncMaxEntities=32` is ~3 emitted characters per
snapshot across a 100-snapshot window.

---

## 4. Consequence for the two documents

### 4.1 `ops/evidence/verdicts-from-logs.md` §4 ("Enemy targeting / filtering — NOT TRACEABLE", line 120)

That section is built on the sample lines at 132-138 and reads `sent=173 / 131 / 452 /
498` as emission counts comparable to `SyncMaxEntities=32`. The verdict "NOT
TRACEABLE" is still correct — but not for the reason implied by those numbers: the
line never showed a per-snapshot emission at all, so it never could have demonstrated
per-snapshot capping.

**Drop-in replacement paragraph for §4 (insert before the sample block):**

> Every value on this line is a **sum over all captures in the 5 s stats window**
> (`s_scopeSent = 0;` at `phase1.cpp:8630`, inside the `stNow - s_statsLast >= 5000`
> block at 8515; the increment is `++s_scopeSent` at 3734, inside the per-snapshot
> packer). At `[Net] SnapshotHz=20` that is up to ~100 captures per line, so
> `sent=173` means ~3 characters emitted per snapshot, and `sent` can legitimately
> reach ~`SyncMaxEntities × 100`. **`sent` must not be compared to
> `SyncMaxEntities`**, and `sent == inRadius` means only that no in-radius candidate
> was dropped between the radius gate and emission anywhere in the window. Filtering
> is decided by `candidates` vs the pre-filter population in the `[Sync] kindrole`
> line, not by `sent`.

**And the one-line rule to append where the numbers are tabulated:**

> Invariant per window: `sent ≤ inRadius ≤ candidates`. There is no upper bound of
> 32 on any of the three; 32 bounds one capture only.

### 4.2 `ops/evidence/hostileonly-defect.md`

Two spots are wrong and one sentence must be struck.

- §5 (line 168-183 region) concludes `sent` is bounded by `maxEmit`, "so in this
  tree `sent <= SyncMaxEntities`", and explains the observed 173/452/498 as an older
  or unpatched binary.
- The table row at 267: `| sent | <= min(inRadius, SyncMaxEntities), and == inRadius when inRadius <= SyncMaxEntities | sent > SyncMaxEntities (means an unpatched/older binary — see §5) |`

**Corrected §5 heading argument (replace the bounding argument):**

> `++s_scopeSent` exists at one place only, inside `EmitGuardEntity`
> (`phase1.cpp:3734`), after `++count` — so a filtered body cannot reach `sent`, and
> `sent == candidates` was never a bypass (§5 stands on that point).
> **But `sent` is not bounded by `maxEmit` at line level.** The loop at 3942 caps a
> *single* capture (`s < maxEmit`); `s_scopeSent` is cleared only once per 5 s stats
> window (`phase1.cpp:8630`), while `CaptureGuards` runs once per snapshot
> (`[Net] SnapshotHz`, default 20; call sites 5119/5141). The printed `sent` is the
> window sum, so `sent > SyncMaxEntities` is **expected and normal** and is *not*
> evidence of a stale binary or of a vanished increment path. Per-window invariants:
> `sent ≤ inRadius ≤ candidates`.

**Corrected table row:**

| counter | invariant (per 5 s window) | abnormal |
|---|---|---|
| `sent` | `sent <= inRadius <= candidates`; unbounded by `SyncMaxEntities` (ceiling ≈ `SyncMaxEntities × captures_in_window`) | `sent > inRadius`, or `sent > 0` with `inRadius = 0` (would mean an unpatched/older binary) |

**And `sent == candidates`:** keep the existing conclusion ("not a post-filter
bypass") but state the reason correctly — it implies `inRadius == candidates`, i.e.
every candidate was inside `SyncRadiusM` (or the radius cutoff was off, `scopeR2 == 0`
when `SyncRadiusM=0`, line 3923), which is a *scope* fact, not a filter fact.

**One sentence to strike / not reuse** (hostileonly-defect.md:193 and table row 267
as written):

> "revision before the bound existed, or `s_scopeSent` was incremented on a path that
> is no longer in tree"

— no such revision is required; the bound is per capture, the counter is per window.

---

## 5. Is anything still unsettled from HEAD?

The **semantics** are settled: `sent` = `s_scopeSent` = per-window cumulative count of
character records packed into snapshots. That follows from the single increment site
(3734), the single reset site (8630) and the window gate (8515); no other read or
write of `s_scopeSent` exists in HEAD.

Not settled from HEAD alone, and *only* fixable with a live print:

- **how many `CaptureGuards` calls fall in a given window at runtime** — the snapshot
  cadence is throttled and can fall below `SnapshotHz`, so a window total cannot be
  divided back into a per-snapshot figure from the log.
- **whether both call sites (5119 and 5141) fire in the same tick** on the running
  build — that changes the number of captures per window by 2x, not the semantics.

### One-line change that makes the line unambiguous

Add the capture count so `sent` is self-describing, and keep the sum:

```c
// src/phase1.cpp, in CaptureGuards, after the emit loop (after line 3965) and
// before `SyncSlotSweep(nowMs);`:
    ++s_scopeCaps;                                   // new: unsigned s_scopeCaps = 0;
// and in the print (8541-8543) append:  captures=%u sentPerCap=%.2f
//   s_scopeCaps, s_scopeCaps ? (double)s_scopeSent / (double)s_scopeCaps : 0.0
// and add s_scopeCaps = 0; to the reset at 8630.
```

Minimum viable version if only the print may change: print the *last capture's*
count instead of the window sum (compute `const unsigned capSent = s_scopeSent -
sentAtEntry;` in `CaptureGuards` and print that) — but then the window totals for
`candidates`/`inRadius` no longer line up with it, so the `captures=` form above is
preferred.

---

## 6. What was verified, and how

| claim | evidence |
|---|---|
| format string + arg order | `git show HEAD:src/phase1.cpp` 8541-8543, quoted verbatim |
| only one `s_scopeSent` increment | whole-file grep, 4 hits: 3257, 3734, 8542, 8630 |
| increment is post-pack | 3602 (`pkt.ents[count]`), 3733 (`++count`), 3734 (`++s_scopeSent`), function ends 3736 |
| emit loop is capped per capture | 3941 (`maxEmit = SyncMaxEntities()`), 3942 loop condition |
| counters are window accumulators | reset at 8630 inside the `>= 5000` ms block opened at 8515; `s_statsLast = stNow` at 8654 |
| cadence is one capture per snapshot | call sites 5119 / 5141; `g_snapHz = 20` (148), ini read (9360) |
| format/args never changed | `git log -S "inRadius=%u"` and `-S "maxEmit"` → both introduced in `7614bb7`; `-S "s_scopeSent"` → `a7bdcd5`; no later commit altered the arg list |

**Not verified (stated plainly):**

- The raw log lines quoted in the dispatch (`17924:479 candidates=1128 inRadius=1111
  sent=1111`) were **not** opened: a recursive search of this tree for `*.txt`/`*.log`
  containing `[Sync] scope` returned **zero files** — the run logs are not committed
  here. Those numbers are taken from the dispatch and from
  `verdicts-from-logs.md:132-138`; the arithmetic in §2.3 is checked against them but
  their provenance is not re-established by me.
- The full prose of `verdicts-from-logs.md` §4 was **not** read end to end (located by
  grep: heading at 120, sample lines 132-138, next heading at 149). The replacement
  text in §4.1 is therefore written as a drop-in paragraph keyed to those lines, not
  as an edit of a sentence I quoted.
- Brace nesting of the 8515 block was not printed; the "same block" claim rests on the
  ordering 8515 gate → 8541 print → 8630 reset → 8654 `s_statsLast = stNow`.
