# `HostileOnly` never marks an enemy — defect report

Target of the review: `ref/AC4Coop/src/phase1.cpp` as it stands in this tree.
Evidence read for this report: `ops/evidence/faction-and-roles.md` (proven predicate ABIs),
`ops/evidence/verdicts-from-logs.md` (the captured `[Sync] scope` lines), `phase1.cpp` lines
3200–3999 and the counter list. Nothing was built, run, or decompiled again for this pass; every
claim below is a quote from one of those files.

---

## 0. Verdict in one paragraph

`enemies=0` has **nothing to do with `HostileOnly`**. In this source the `enemies=` counter is
`weapon || guardIcon` — two component vtable ids that the same file declares dead — so it is 0 on
every population regardless of any hostility setting. Separately, `HostileOnly` **defaults to 0 and
is not printed in the `[Sync] scope` line at all**, and no captured line can therefore show whether
it was ever on; the non-zero `candidates=` in every capture proves the gate did not reject anything,
i.e. it was off. And a third, independent defect makes switching it on useless: the predicate it
calls, `0x1719FF0(entity)`, asks **"is the entity's OWNER an enemy of the entity's faction"**, not
"is this body hostile to the player" — the opposite direction from what the filter needs, and one
that returns 0 (→ "not hostile") for essentially every ordinary NPC. Result: the filter ships off,
reports nothing when on, and is counted by a different, dead predicate.

There is **no argument-order bug and no calling-convention bug** at this call site (§3). The
`sent == candidates` shape is **not** a post-filter bypass either (§5).

---

## 1. The filter code, as shipped — verbatim

Definition (`phase1.cpp:3226-3233`):

```cpp
static int HostileOnly() {
    static int s = -1;
    if (s < 0) s = GetPrivateProfileIntA("Coop", "HostileOnly", 0, Paths::Ini());
    return s;
}
static inline bool IsEnemyOfOwner(const void* e) {
    return ((bool(__cdecl*)(void*))0x01719FF0)((void*)e);
}
```

The only use of either, in the capture loop (`phase1.cpp:3876-3888`):

```cpp
            if (SyncEnemiesOnly() && !IsFighterBody(kr)) { KrRejectAdd(kr); continue; }
            // T26: keep only bodies the engine itself calls enemies of the owner. Costs one call into
            // 0x1719FF0 per candidate, so it is a separate, default-off gate rather than the default.
            if (HostileOnly() && !IsEnemyOfOwner(e)) { KrRejectAdd(kr); continue; }
            // ---- scope counters ----
            // ...
            const bool isEnemy = weapon || guardIcon;
            ++s_scopeCand;
            if (isEnemy) ++s_scopeEnemies;
```

`IsEnemyOfOwner` is called at exactly one site (`3879`); `HostileOnly()` at exactly one site plus
its definition. There is no second, earlier, or cached copy of either on the send path.

---

## 2. Root cause A — the gate is off by default, and invisible in the log

Three independent confirmations that the gate is *skipped*, not merely failing:

1. **Default is 0.** `GetPrivateProfileIntA("Coop", "HostileOnly", 0, Paths::Ini())` — a missing key
   yields `0`, and the code's own comment says it "is a separate, default-off gate rather than the
   default". A `0` makes `HostileOnly() && ...` short-circuit: `IsEnemyOfOwner` is **never called**,
   so the predicate cannot be "never matching" — it never runs.
2. **The counters that matter are downstream of the gate.** `++s_scopeCand` is at `3887`, after both
   `continue`s. Every capture shows `candidates=173 / 131 / 452 / 498`, i.e. bodies *survived the
   gate*. With `HostileOnly=1` and the predicate this call site uses, the expected survivor count is
   **0**, not 173 (§3). Therefore `HostileOnly()` was 0 in every captured run.
3. **The key is not in the log line.** `phase1.cpp:8541-8542`:

   ```cpp
   L("[Sync] scope candidates=%u inRadius=%u enemies=%u sent=%u (SyncEnemiesOnly=%d, SyncRadiusM=%d, SyncMaxEntities=%d)\n",
      s_scopeCand, s_scopeInRadius, s_scopeEnemies, s_scopeSent,
      SyncEnemiesOnly(), SyncRadiusM(), SyncMaxEntities());
   ```

   `HostileOnly()` is absent from the format string and the argument list — matching every captured
   line (`...(SyncEnemiesOnly=1, SyncRadiusM=60, SyncMaxEntities=32)`). **No log on disk can testify
   about this key.** Any claim that it was enabled during a capture is unevidenced.

Note also: `HostileOnly()` caches into a function-local `static int s` on first call (same pattern as
`SyncEnemiesOnly()`, `3253/3507`). Flipping the ini while the process runs changes nothing until
restart — a tester who edits the key mid-session and sees no change has learned nothing.

---

## 3. Root cause B — the predicate answers the wrong question (and would reject everyone)

The ABI suspicion is **not** the defect. The cast is

```cpp
((bool(__cdecl*)(void*))0x01719FF0)
```

and `faction-and-roles.md` §0/§3 proves `0x1719FF0` is exactly that: `__cdecl`, **1** stack argument
read at `mov esi,[ebp+8]`, bare `ret`, `BOOL` in EAX. Correct convention, correct arity. A one-argument
call also has no argument order to invert. **Suspects 1 (argument order) and 2 (wrong calling
convention) are both ruled out at this site.**

The defect is semantic. `faction-and-roles.md:244-248` states the direction explicitly:

```
0x1719FF0  ...  lea ecx,[esi + 0x14]   ; faction(entity)+0x14 == enemies of the ENTITY's faction
0x171A01C  push ecx                    ;  -> arg1 (container)
0x171A01D  push eax                    ;  -> arg0 (handle = faction(owner))
```

> Read the container carefully: the array pushed is `faction(entity) + 0x14` and the handle pushed is
> `faction(owner)`. So the question is **"is the OWNER an enemy of the ENTITY's faction"** … It is
> **not** "is this entity hostile to the player". Do not wire it as a HostileOnly test without
> checking who the owner is — for a player-owned body the owner is the player and this reduces to
> "the faction is at war with the player's faction".

Consequences for a typical street guard:

- owner of an ordinary NPC body resolves to itself / its own faction → `faction(owner) == faction(entity)`
  → not in the entity's own enemies array → **false** → `continue` → the body is dropped;
- whenever either `sub_133A4C0` returns 0, the function short-circuits to `false` (`faction-and-roles.md`
  §0, §8: "a failed resolution … return[s] 0, which is bit-identical to *true ally*") → also dropped.

So `HostileOnly=1` as wired keeps **only bodies whose owner is at war with their own faction** — a
near-empty set, and certainly not "the enemies". The mod's own comment at `3219` even states the
relation correctly (`faction(entity) is in faction(ownerOf(entity))+0x14`) while the comment at
`3877` labels it "bodies the engine itself calls enemies of the owner" — the doc and the code agree
with each other and both disagree with the intent.

This is also why D-016-style "the filter must not mark anyone" reports look so clean: the filter
would not mark enemies, it would reject nearly everything, and nobody has ever run it (§2.3).

---

## 4. Root cause C — `enemies=` is a different, self-declared-dead predicate

`phase1.cpp:3886`:

```cpp
const bool isEnemy = weapon || guardIcon;
```

where `weapon`/`guardIcon` come from the component walk at `3784-3785`:

```cpp
if (vt == 0x027106A8) weapon = true;      // WeaponComponent        -> soldier
if (vt == 0x0269E9D0) guardIcon = true;   // MapIconBehaviorGuard   -> soldier
```

and the same file's own history block (`3237-3240`) says these ids never occur:

> The first attempt to narrow it was `[Coop] SyncEnemiesOnly`, which keyed on two component vtable ids.
> That approach is **DEAD**: every human NPC in this build shares ONE AI vtable … and neither
> `0x027106A8` (WeaponComponent) nor `0x0269E9D0` (MapIconBehaviorGuard) is ever attached to a live
> body, so `enemies` stays 0 over any population.

So `enemies=0` in every captured line is the **expected** output of a dead discriminator. It is not a
measurement of `HostileOnly`, it would stay 0 with the hostility filter perfectly working, and it must
not be used as the oracle for it. The seven captured lines in `verdicts-from-logs.md:132-138` are
therefore consistent with "`HostileOnly` off, dead component counter" and carry **no** information
about hostility.

---

## 5. Why `sent == candidates` — not a post-filter bypass

The dispatch hypothesis (filter applied after the candidate list, send uses the unfiltered list) does
**not** hold for `HostileOnly` in this source:

- the gate `continue`s at `3879`, **before** the entity can enter `sel[]` (`3925-3930`);
- `sel[]` is the only input to the emit loop (`3942-3965`), and the emit loop re-resolves the body by
  index but does not re-run any *filter* — it re-runs only the skeleton/Bhv existence check
  (`3956-3963`), exactly as documented at `3943-3944`;
- `++s_scopeSent` exists at one place only, inside `EmitGuardEntity` (`3734`), i.e. after emission.

So a filtered body cannot reach `sent`. `sent == candidates` needs no bypass to explain: with the
filter off, candidate == emitted for every body inside the radius that survives `maxEmit`.

> **Correction — `sent > SyncMaxEntities` is normal, and these captures are consistent with this
> source.** Authority: **`ops/evidence/scope-line-semantics.md`** (settled from HEAD `5f4b1a5`).
> The claim that stood here is struck; the only part of it that was right is the source quote below.
> What it said in full:
>
> > **However — and this matters for the oracle — the captured lines cannot have come from this
> > source.** `sent` is bounded by `maxEmit`:
>
> The bound it cites is genuine and is kept below as the source quote it always was.

```cpp
const int maxEmit = SyncMaxEntities();                                   // 3941
for (int s = 0; s < selN && s < maxEmit && count < (uint32_t)MAX_SYNC_ENTITIES; ++s) {   // 3942
```

> … and that bound is **per capture**, not per printed line. The rest of the struck claim, verbatim:
>
> > so in this tree `sent <= SyncMaxEntities`. Every captured line prints `sent=173` (and 131, 452,
> > 498) **together with** `SyncMaxEntities=32` in the same string, while `inRadius` equals
> > `candidates` in the same line. Those numbers are internally inconsistent with `3941-3942`. Either
> > the logs are from a revision before the bound existed, or `s_scopeSent` was incremented on a path
> > that is no longer in this file. Either way: **the 2026-10-2x captures are not an oracle for the
> > current source tree** and must be pinned to a commit before being used as one.
>
> **Both branches of that conclusion are struck** — there is no "older/unpatched binary" to find and
> no "vanished increment path". `++s_scopeSent` occurs at exactly one site (`3734`, inside
> `EmitGuardEntity`, immediately after `++count`), and HEAD contains no other write to it: a whole-file
> search returns four hits only — the declaration `3257`, the increment `3734`, the print `8542` and the
> reset `8630`. The bound at `3942` (`s < maxEmit`) limits a **single capture**. `s_scopeSent` is
> cleared only once per 5 s `[Net]` stats window (`8630`, inside the `stNow - s_statsLast >= 5000` block
> opened at `8515`, `s_statsLast = stNow` at `8654`), while `CaptureGuards` runs once per snapshot
> (`5119`/`5141`; `[Net] SnapshotHz` default 20, `g_snapHz = 20` at `148`). The printed `sent` is
> therefore a **~5 s cumulative**, ceiling ≈ `5 × 20 × 32 = 3200`: `sent=173` is ~3 packed characters
> per snapshot and `sent=452` is ~22. **`sent` must never be compared to `SyncMaxEntities`**;
> exceeding it is expected and is *not* evidence of a stale binary or of a missing increment.
>
> What those captures (`verdicts-from-logs.md:132-138`) actually show, with `sent` set aside:
> **`inRadius == candidates`** (173/173, 131/131) — the radius gate and the per-capture `maxEmit` never
> truncated anything in those windows — and **`enemies=0`** against a non-zero `candidates`, i.e. the
> dead `weapon || guardIcon` counter of §4. Neither is a filter signal and neither is a bypass signal.
> The three root causes in §2–§4 do not depend on `sent` and stand unchanged.
>
> Per-window invariant, quoted from `scope-line-semantics.md` §4.1:
>
> > Invariant per window: `sent ≤ inRadius ≤ candidates`. There is no upper bound of 32 on any of the
> > three; 32 bounds one capture only.

---

## 6. Minimal fix

Three edits in `phase1.cpp`, all local to the capture path. Nothing else in the pipeline changes.

**(a) Add the engine's actual player-relative predicate** (next to `IsEnemyOfOwner`, which should then
be deleted — it has no other caller):

```cpp
// 0x17114C0(A,B) == "B is an enemy of A" — __cdecl, TWO stack args, bare `ret`
// (faction-and-roles.md §0/§1: ARG0 at [ebp+8] = subject A, ARG1 at [ebp+0xC] = candidate B;
//  it resolves each entity to faction(entity+0xA4) itself, so pass ENTITIES, not factions).
// Direction is deliberate and must not be swapped: subject = the LOCAL PLAYER.
enum { HOST_NO = 0, HOST_YES = 1, HOST_UNKNOWN = 2 };
static int HostilityToPlayer(const void* player, const void* e) {
    // 0 from 0x133A4C0 means "no faction", which is bit-identical to "ally" in the predicate's
    // return. Classify it as UNKNOWN and count it separately instead of silently keeping the body.
    if (!player || !e) return HOST_UNKNOWN;
    if (!((int(__cdecl*)(void*))0x0133A4C0)((void*)player)) return HOST_UNKNOWN;
    if (!((int(__cdecl*)(void*))0x0133A4C0)((void*)e))      return HOST_UNKNOWN;
    return ((BOOL(__cdecl*)(void*, void*))0x017114C0)((void*)player, (void*)e) ? HOST_YES : HOST_NO;
}
```

**(b) Evaluate once, count before the gate, then gate** — replace `3876-3888`'s tail so the counter
and the filter share one call and one source of truth:

```cpp
    const int hostile = HostilityToPlayer(player, e);   // player is in scope (3743); ONE engine call
    ++s_scopeCand;                                      // moved above the gate, see below
    if (hostile == HOST_YES)     ++s_scopeHostile;
    if (hostile == HOST_UNKNOWN) ++s_scopeUnknown;
    if (HostileOnly() && hostile != HOST_YES) { KrRejectAdd(kr); continue; }
    const bool isEnemy = weapon || guardIcon;           // legacy dead counter, kept for comparability
    if (isEnemy) ++s_scopeEnemies;
```

with `static unsigned s_scopeHostile = 0; static unsigned s_scopeUnknown = 0;` beside `3254-3257`
(reset with them at `8630`).

**(c) Make the state visible** — extend `8541-8543`:

```
[Sync] scope candidates=%u inRadius=%u enemies=%u hostile=%u unknown=%u sent=%u
       (SyncEnemiesOnly=%d, SyncRadiusM=%d, SyncMaxEntities=%d, HostileOnly=%d)
```

Adding `HostileOnly=%d` is the single most valuable line here: it makes every future capture
self-describing, and cannot be mistaken for a behaviour change.

Why `++s_scopeCand` moves above the gate: it is currently post-filter, so `candidates` silently
collapses to the survivor count and `sent == candidates` stays true even when the filter works. The
fix keeps the pre-filter population in `candidates`/`hostile` and the survivors in `inRadius` — which
is what makes §7 decidable.

---

## 7. Oracle

**The dispatch's proposed oracle — "`sent` must drop below `candidates`" — cannot work in this code
layout.** `candidates` is counted after every filter, and `sent` is bounded by `candidates` through
`sel[]`; only radius and `maxEmit` can make `sent < candidates`. Use the counter pair instead:

| signal | PASS | FAIL |
|---|---|---|
| `hostile` in a pirate-populated scene, `HostileOnly=1` | `> 0` | `0` |
| `hostile` vs the pre-filter population, `HostileOnly=1` | `hostile < krN` (mixed scene; some bodies are friendly/civilian) | `hostile == krN` |
| `hostile` with `HostileOnly=0` vs `1` on the same scene | same number (the counter is unconditional), `candidates` differs | `candidates` identical → gate still not running |
| `unknown` | reported, non-crashing; `unknown == candidates` means faction resolution is broken, not that everyone is friendly | silently 0 with `candidates > 0` and unreachable bodies |
| `sent` | window sum, `sent <= inRadius <= candidates`; **unbounded by `SyncMaxEntities`** (ceiling ≈ `SyncMaxEntities × captures_in_window`); `== inRadius` only when nothing was dropped between the radius gate and emission anywhere in that window | `sent > inRadius`, or `sent > 0` with `inRadius = 0` — the anomalies. (`sent > SyncMaxEntities` is **not** an anomaly.) |

> Superseded oracle row for `sent`, kept verbatim as the correction it now is: `| sent | <= min(inRadius, SyncMaxEntities), and == inRadius when inRadius <= SyncMaxEntities | sent > SyncMaxEntities (means an unpatched/older binary — see §5) |`. Strike reason: the bound is per capture, the counter is per 5 s window. Authority: `ops/evidence/scope-line-semantics.md`.

Boot checklist before believing any of it:

1. Pin the build: `[Build] … commit=… tree=…` must be a commit that contains this patch, and the
   `[Sync] scope` line must contain `HostileOnly=1`.
2. Park in a scene with known-hostile guards (a fort/pirate street), `HostileOnly=1`,
   `SyncEnemiesOnly=0` first (isolate the two gates), `SyncRadiusM=60`, `SyncMaxEntities=32`.
3. Expect `hostile` between 1 and `krN`, `candidates == hostile` (gate on, counted pre-gate → after
   the gate `candidates` counts survivors... see note), and `sent == inRadius`.
4. Flip `HostileOnly=0`, restart, same scene: `hostile` must be the **same**, `candidates` must be
   **larger**. Equal `candidates` ⇒ the gate still is not executing.

Note: with `++s_scopeCand` above the gate, `candidates` becomes the pre-filter population and
`hostile` its hostile subset, so step 3 reads `hostile <= candidates`, `inRadius <= candidates`.

---

## 8. If you want the ambiguity settled by measurement rather than by argument

The one genuinely open question is *what* `0x1719FF0` / `0x17114C0` return for real candidate bodies
(static analysis only; `faction-and-roles.md` §9.7: "No live probe. … No breakpoint was hit and no
predicate was called at runtime"). Discriminate with a `KrLog`-style per-body row on the first 32
candidates of one window, no new engine calls beyond the two predicates already under test:

```
[Host] ent=%08X objId=%llu fp=%08X fe=%08X of=%d pv=%d vp=%d owner_pred=%d
        fp = sub_133A4C0(player)   fe = sub_133A4C0(e)
        pv = sub_17114C0(player, e)     (correct direction: "e is an enemy of player")
        vp = sub_17114C0(e, player)     (reverse: "player is an enemy of e")
        of = sub_1719FF0(e)             (what the shipped gate calls)
        owner_pred = is the owner's faction == the entity's faction
```

This settles, in one run and without opinion: (i) whether the relations are symmetric in the data
(`pv` vs `vp` — currently **unproven**, `faction-and-roles.md` §9.2), (ii) whether `of` is essentially
always 0 as §3 predicts, and (iii) that `pv` is non-zero and a proper subset — which is the pass
condition for `HostileOnly`. If `pv` is 0 for all bodies while `vp` is not, the subject/candidate order
in §6(a) is the thing to revisit, and that row says so directly.

---

## 9. UNPROVEN / not verified in this pass

1. **No build, no run, no live probe.** Everything above is read-only source + two evidence docs.
   No claim here is a measured behaviour of the binary.
2. **`ops/STATUS-TRUTH.md` §"False claims" was not re-read** in this pass (read budget exhausted on
   the two evidence files and the source). Nothing in this report depends on quoting it; if it asserts
   `HostileOnly` was ever enabled in a capture, that assertion is unsupported by §2.3 here.
3. **The value of `HostileOnly` in any captured run is unknown and unknowable from the logs** — the
   key is not printed anywhere (§2.3). §2's conclusion rests on `candidates > 0` plus the default of
   `0`, not on a direct reading.
4. **The ini files actually used by the captures were not inspected** (`test-ini/*.ini` in this repo
   were not read). If one of them contains `HostileOnly=1`, then §3 (not §2) is the operative cause and
   the predicate would have rejected *all* bodies — but that contradicts `candidates=173`, so the
   prediction is: it contains no such key. Unverified.
5. ~~**Which revision produced the 2026-10-2x logs is unresolved** (§5: `sent=173` with
   `SyncMaxEntities=32` is impossible under `3941-3942`).~~ **STRUCK** — see the correction in §5: the
   bound is per capture and the counter is per 5 s window, so `sent=173` is consistent with HEAD
   `5f4b1a5` and no revision mismatch is required (authority:
   `ops/evidence/scope-line-semantics.md`). Any claim of the form "the logs show X about the current
   build" is still unsafe, but for the ordinary reason that the commit was never pinned.
6. **`0x6F6010` (owner getter) is still only inferred** — `faction-and-roles.md:596-598` says its own
   prologue/`ret` were never quoted. The direction argument in §3 uses the *array/handle* push pair at
   `0x171A019-0x171A01D`, which is quoted from bytes, not this getter.
7. **`s_scopeSent` being incremented anywhere else** was checked by a whole-file grep for the
   identifier (one hit outside its definition, `3734`). A second capture path that increments a
   *different* variable feeding the same `%u` was not searched for.
