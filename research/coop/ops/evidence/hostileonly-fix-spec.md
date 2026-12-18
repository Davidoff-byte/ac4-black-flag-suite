# `HostileOnly` (A28) — implementation-ready patch spec

**Target:** `ref/AC4Coop/src/phase1.cpp` (code HEAD `5f4b1a5`).
**Defect:** A28 — `HostileOnly` "never marks an enemy": shipped off, invisible in the log, and wired
to a predicate that asks the wrong question. Three independent root causes, all quoted from source +
binary bytes below.
**This document authorises no code change by itself.** It is the plan; the build and the probe are
separate steps, and every unverified point is listed in §9.

Sources, all read for this spec (nothing else): `hostileonly-defect.md`,
`faction-and-roles.md`, `scope-line-semantics.md`, `log-provenance.md`, and — for the 160/256
question — `selection-policy-spec.md` / `perf-budget.md` / `selection-budget.md`.
Citations use **symbol names**, not line numbers; where a line number is retained it is quoted from
the source document that proved it.

---

## 0. One-paragraph restatement of the defect

`HostileOnly()` reads `[Coop] HostileOnly` with default **0**, and its only call site is a
short-circuit `HostileOnly() && !IsEnemyOfOwner(e)`; with the key absent the predicate is therefore
**never executed**, and the key is absent from the `[Sync] scope` format string, so no capture on
disk can testify about it. Even if the gate were on, `0x1719FF0(entity)` answers *"is the entity's
**owner** an enemy of the entity's own faction"* (`faction(entity)+0x14` container, `faction(owner)`
handle — proven from bytes at `0x171A019`/`0x171A01D`), which is **false for an ordinary NPC**, so
the gate would reject essentially everyone. And the `enemies=` counter is `weapon || guardIcon`, keyed
on two component vtable ids (`0x027106A8`, `0x0269E9D0`) that the same file's history block declares
never attached to a live body — a dead counter that reads 0 on any population, gate on or off.
The correct question is *"is this body hostile to the **local player**"*, which is
`0x17114C0(player, e)` — `__cdecl`, two stack args, `BOOL` out.

Non-goal, stated because it is a hard rule: **this is a selection filter only.** It must not write
health, must not clear `es.dead`, must not revive or kill anything, and must not change
`EmitGuardEntity`'s packing or the death lane. §5 and §7 enforce that.

---

## 1. The replacement predicate

### 1.1 The two engine signatures, quoted

Both are proven in `faction-and-roles.md` §0/§1/§5 from bytes (capstone from VA, pinned hash
`bc11ad79…ab5150`, PE32/x86):

| VA | role | args read from | epilogue | convention | returns |
|---|---|---|---|---|---|
| `0x133A4C0` | entity → faction pointer | `[ebp+8]` (stack) | bare `ret` | **`__cdecl`, 1 arg** | `int`, `0` = NULL/unresolved |
| `0x17114C0` | **B is an enemy of A** | `[ebp+8]`, `[ebp+0xC]` (stack) | bare `ret` | **`__cdecl`, 2 args** | `BOOL` in EAX, exactly 0/1 |

Evidence for those two rows, verbatim from the binary read:

- `0x133A4C0`: `0x133A4C5 mov esi,[ebp+8]` (arg from the stack), `0x133A4C8 test esi,esi` /
  `0x133A4CC xor eax,eax` (NULL in → 0 out), `0x133A4EE mov eax,[edi+0xA4]` (faction pointer is
  **entity `+0xA4`**), epilogue `mov esp,ebp / pop ebp / ret` — **bare `ret`, no operand** ⇒ caller
  cleans ⇒ `__cdecl`. No incoming ECX read ⇒ not thiscall.
- `0x17114C0`: `0x17114C3 mov eax,[ebp+8]` then `0x17114CD mov ecx,[ebp+0xC]` — both args from the
  **stack** (the `mov ecx,…` is a *load into* ECX, not an incoming-ECX read); `add esp,8` after the
  inner calls; both exits `pop ebp / ret` with **no operand** ⇒ `__cdecl`. Only **two** args are
  read; there is no third.

**The casts to write:**

```c
typedef int  (__cdecl *fn_resolve_faction_t)(void *entity);   /* 0x133A4C0 */
typedef BOOL (__cdecl *fn_is_enemy_t)(void *a, void *b);      /* 0x17114C0  "b is an enemy of a" */
```

(`BOOL` is the Win32 `int`; the functions return exactly `0`/`1` in EAX. 32-bit build only — on x64
`__cdecl` degrades to the x64 ABI and these calls read garbage, `faction-and-roles.md` §8.)

### 1.2 Direction — proven, and it is the whole point

`0x17114C0`'s body, from `faction-and-roles.md` §1:

```
0x17114C8  call 0x133A4C0        ; esi = faction(A)                      [A = ARG0 = [ebp+8]]
0x17114D3  call 0x133A4C0        ; eax = faction(B)                      [B = ARG1 = [ebp+0xC]]
0x17114E3  lea  edx,[esi + 0x14] ; Faction+0x14 == ENEMIES array **of A**
0x17114E6  push edx              ;  -> arg1 of sub_19017C0 (container)
0x17114E7  push eax              ;  -> arg0 of sub_19017C0 (handle = faction(B))
```

`0x19017C0` searches the container (arg1) for the handle (arg0). The container is
`enemies(faction(A))`, the handle searched is `faction(B)`. Therefore:

> **`0x17114C0(A, B)` answers "faction(B) ∈ enemies(faction(A))" = "B is an enemy of A".**
> `A` is the **subject**, `B` is the **candidate**. (`faction-and-roles.md` §1 and §8 state this
> independently: `fn_is_enemy(A,B)` = *"B in enemies(faction(A))"*.)

**Consequence:** the local player must be the **first** argument, the candidate body the **second**:
`0x17114C0(player, e)`. Never `(e, player)` — that asks "is the player an enemy of this body", which
is a different question and, per §9.2 of the same doc, is **not proven** to be the same answer.

The predicate is **not proven symmetric** (`faction-and-roles.md` §9.2). We do **not** OR the two
directions in the shipped fix; §8's `[Host]` probe measures `pv` vs `vp` first, and OR-ing is only
adopted if that measurement demands it (§8, contingency C1).

### 1.3 The function

```cpp
// 0x17114C0(A,B) == "B is an enemy of A"  -- __cdecl, TWO stack args, bare `ret`.
// Direction is deliberate and must not be swapped: subject = the LOCAL PLAYER.
// 0x133A4C0 returns 0 for "no faction", which 0x17114C0 folds into FALSE (its `v2 && v3 && …`
// short-circuit) -- i.e. an unresolvable body is bit-identical to a true ally.  We classify that
// as UNKNOWN and count it, instead of letting it become a silent "not hostile" routing decision.
enum Hostility {
    HOST_UNKNOWN = 0,   // zero-initialised storage must mean UNKNOWN, never NO  (fail-safe)
    HOST_NO      = 1,
    HOST_YES     = 2
};

static Hostility HostilityToPlayer(const void* player, const void* e) {
    if (!player || !e) return HOST_UNKNOWN;

    // Fast path.  0x17114C0 cannot return 1 unless it resolved BOTH factions itself
    // (0x17114DB test esi,esi / 0x17114DF test eax,eax -> both must be non-NULL), so a 1 here
    // is YES with no extra engine calls and no extra interpretation.
    if (((BOOL(__cdecl*)(void*, void*))0x017114C0)((void*)player, (void*)e)) return HOST_YES;

    // Slow path: the answer is 0, which is ambiguous between "not enemy" and "could not resolve".
    // Resolve explicitly to separate them.  This is the ONLY reason these two calls exist --
    // 0x17114C0 resolves both factions internally regardless.
    if (!((int(__cdecl*)(void*))0x0133A4C0)((void*)player)) return HOST_UNKNOWN;
    if (!((int(__cdecl*)(void*))0x0133A4C0)((void*)e))      return HOST_UNKNOWN;
    return HOST_NO;
}
```

This is **exactly equivalent** to the longer form in `hostileonly-defect.md` §6(a) (resolve both
first, then call), and it costs **one** engine call in the hostile case instead of three. The proof
of equivalence is the two NULL guards at `0x17114DB`/`0x17114DF`: `0x17114C0` returns 1 only when
both factions resolved, so short-circuiting on a `1` cannot miss an UNKNOWN.

**What is deleted:** `IsEnemyOfOwner` (`((bool(__cdecl*)(void*))0x01719FF0)`) — one call site,
removed in the same edit that repoints it (§5, S2). `0x1719FF0` is *not* reused anywhere: it answers
the owner question, and `faction-and-roles.md` §8 says to use it only once the owner relation is
known.

### 1.4 Fallback if a cast's arity is wrong

Arity is decided by two mechanical facts, both re-checkable from bytes without IDA's opinion:

1. **argument count** = number of distinct `[ebp+8]`, `[ebp+0xC]`, `[ebp+0x10]` reads before the
   first clobbering call (`0x133A4C0` at `0x17114C0` clobbers EAX/ECX/EDX, so an arg read after it
   would have been spilled — none is);
2. **epilogue form** = bare `ret` (caller cleans ⇒ **cdecl**) vs `ret N` (callee cleans ⇒
   **stdcall**/**thiscall**). `0x17114C0` has bare `ret` at both exits; `0x133A4C0` has bare `ret`.

**If the re-read disagrees**, the fallback is *not* a different cast guessed on the spot. It is:

- a `ret 8` at `0x17114C0` ⇒ the cast becomes `BOOL(__stdcall*)(void*,void*)` and the *call site* must
  **not** `add esp,8` (the callee pops) — a mismatched cast here corrupts ESP and takes the process
  down on the first candidate;
- an incoming-ECX read ⇒ `__thiscall`, and the "B" argument moves off the stack into ECX, changing
  the C shape to a member function;
- **arity that cannot be established at all** ⇒ **do not call it.** `HostilityToPlayer` returns
  `HOST_UNKNOWN` unconditionally (no engine call), the counters still print
  (`unknown == candidates`, `hostile == 0`), and the build stays green. With `HostileOnly=0` the
  pipeline is untouched and the defect is merely *diagnosed* rather than *patched*. This is the
  fail-safe: a wrong arity is a crash, a missing predicate is a log line.

Additional hard constraint inherited from `faction-and-roles.md` §9.5: **do not pass cached pointers
across frames.** `0x19017C0` re-resolves arg0 through the map at `0x4DD5FA0` and does
`lock xadd [esi+4]`; if a stale handle no longer resolves, `esi` is 0 and the decrement faults.
`player` is a fresh in-scope pointer per capture and `e` comes from the current entity-list walk, so
both are frame-local — keep it that way; do not lift them into statics.

---

## 2. The gating change

### 2.1 Shape

Evaluate **once** per candidate, **before** the gate; count `hostile` → `unknown` → `candidate` in
that order; then gate. The counter and the filter share one call and one source of truth:

```cpp
    const int hostile = HostilityToPlayer(player, e);      /* ONE classification per candidate */
    if (hostile == HOST_YES)     ++s_scopeHostile;
    if (hostile == HOST_UNKNOWN) ++s_scopeUnknown;
    ++s_scopeCand;                                         /* pre-gate: the population */
    if (HostileOnly() && hostile != HOST_YES) {            /* drop NO and UNKNOWN alike */
        KrRejectAdd(kr);
        continue;
    }
    const bool isEnemy = weapon || guardIcon;              /* legacy dead counter, kept as-is */
    if (isEnemy) ++s_scopeEnemies;
```

Placement: **after** the existing `SyncEnemiesOnly() && !IsFighterBody(kr)` gate (so that gate's
meaning and its `KrRejectAdd` are unchanged) and **before** the radius/relevance gates. `player`,
`e` and `kr` are all in scope at this point in `CaptureGuards`.

### 2.2 Why `++s_scopeCand` moves above the gate

Today `++s_scopeCand` sits after both `continue`s, so `candidates` is the **survivor** count. With
the gate working, `candidates` would silently collapse to the survivor count and `sent == candidates`
would stay true — the filter would be unobservable, which is the same disease being cured. Moving
the counter above the gate keeps `candidates` = the pre-hostility population, `hostile` its hostile
subset, and the survivors show up in `inRadius`. That is what makes §7 decidable.

**Deliberate comparability break, to be stated in the commit message:** `candidates` is no longer
the same quantity as in captures before this patch, and must not be compared across it. The
invariant that survives is `sent ≤ inRadius ≤ candidates` (per 5 s window) — survivors are a subset
of the counted population whether the gate is on or off. `enemies` keeps its (dead) meaning so that
old and new lines are comparable on that one field.

### 2.3 Behaviour when `HostileOnly() == 0` — preserved

With the key absent or 0, `HostileOnly() && …` short-circuits: **no body is rejected** by this gate,
identical to today. The classification call *does* run — that is the point, it is what produces
`hostile`/`unknown` — and it is a read-only query (no health, no death, no component write; the only
side effect anywhere in the chain is the refcount traffic inside `0x19017C0`, see §1.4). So a
default-off build changes the log and adds measurement, and changes **nothing** that reaches the
wire.

### 2.4 Cost

Per candidate per capture: 1 `0x17114C0` call, plus 0–2 `0x133A4C0` calls (0 in the hostile case,
1 if the player's faction fails, 2 for the ordinary "not hostile" case). At `[Net] SnapshotHz=20`
and the observed per-capture candidate counts (a 5 s window totals ~11–1300 candidates across ~100
captures, i.e. tens per capture), this is tens of calls per snapshot — O(1) each, no allocation, no
lock beyond the refcount pair already inside the existing predicates. Perf is **not measured**; see
§9.

---

## 3. The log changes

### 3.1 Exact format string and argument order

Replace the `[Sync] scope` print (the `L(...)` call in the 5 s stats block) with:

```c
            L("[Sync] scope candidates=%u inRadius=%u enemies=%u hostile=%u unknown=%u sent=%u captures=%u sentPerCap=%.2f (SyncEnemiesOnly=%d, SyncRadiusM=%d, SyncMaxEntities=%d, HostileOnly=%d)\n",
              s_scopeCand, s_scopeInRadius, s_scopeEnemies, s_scopeHostile, s_scopeUnknown, s_scopeSent,
              s_scopeCaps,
              s_scopeCaps ? (double)s_scopeSent / (double)s_scopeCaps : 0.0,
              SyncEnemiesOnly(), SyncRadiusM(), SyncMaxEntities(), HostileOnly());
```

Argument order, enumerated left to right from the conversions (the table form used by
`scope-line-semantics.md` §1, extended):

| # | conversion | argument | meaning |
|---|---|---|---|
| 1 | `candidates=%u` | `s_scopeCand` | population before the hostility gate (after the `SyncEnemiesOnly` soldier filter) |
| 2 | `inRadius=%u` | `s_scopeInRadius` | survivors inside `SyncRadiusM` |
| 3 | `enemies=%u` | `s_scopeEnemies` | legacy dead `weapon \|\| guardIcon` counter, unchanged |
| 4 | **`hostile=%u`** | **`s_scopeHostile`** | `HostilityToPlayer == HOST_YES` |
| 5 | **`unknown=%u`** | **`s_scopeUnknown`** | `== HOST_UNKNOWN` (unresolvable faction / null entity) |
| 6 | `sent=%u` | `s_scopeSent` | **window sum** of packed character records |
| 7 | **`captures=%u`** | **`s_scopeCaps`** | number of `CaptureGuards` calls in this window |
| 8 | **`sentPerCap=%.2f`** | `s_scopeCaps ? (double)s_scopeSent/(double)s_scopeCaps : 0.0` | emitted characters **per snapshot** — the only figure comparable to `SyncMaxEntities` |
| 9 | `SyncEnemiesOnly=%d` | `SyncEnemiesOnly()` | ini |
| 10 | `SyncRadiusM=%d` | `SyncRadiusM()` | ini (default 60) |
| 11 | `SyncMaxEntities=%d` | `SyncMaxEntities()` | ini (default 32) |
| 12 | **`HostileOnly=%d`** | **`HostileOnly()`** | ini — the key was previously printed nowhere |

`captures=`/`sentPerCap=` are exactly the change `scope-line-semantics.md` §5 prescribes ("One-line
change that makes the line unambiguous"), and they are what stops `sent` from being compared to
`SyncMaxEntities` again: `sent` is a **sum over the window**, `sentPerCap` is the per-snapshot figure,
and only the latter is bounded by the cap.

`HostileOnly=%d` is the single highest-value field here: it makes every future capture
self-describing, and it cannot be mistaken for a behaviour change.

Note on `%.2f`: the argument must be a `double` in varargs (a `float` promotes, but the conditional
expression must have one consistent type — hence the explicit `(double)` casts, and `0.0` not `0`).
Locale: MSVC's CRT prints `,` instead of `.` only if `setlocale` was called; no such call is known in
this tree (§9). If a parser ever sees `sentPerCap=11,11`, that is locale, not logic.

### 3.2 Buffer size — which applies

The dispatch's warning is real but **both numbers belong to other code**, and neither is the
`[Sync] scope` line:

| number | what it actually is | where |
|---|---|---|
| **160** | `char m[160]` — the string buffer in `SendEntities`' print block | `net.cpp` (`selection-policy-spec.md` S8/R10 quote it) |
| **256** | `SCOPE_SEL_CAP = 256` — the **`sel[]` scratch array**, not a string buffer | `phase1.cpp`, cited in `scope-line-semantics.md` §2.2 and `selection-budget.md` |
| **256** | `char m[256]` — the *proposed* widening of the `net.cpp` 160-byte buffer | `selection-policy-spec.md` S8 |
| **256** | `char hb[256]` — the `[Health]` line's buffer | `perf-budget.md` |

So: **the 160-byte buffer is `net.cpp`'s `SendEntities` line and does not apply to the `[Sync] scope`
line at all; `SCOPE_SEL_CAP=256` is an array size and is irrelevant to formatting.** The `[Sync]
scope` line goes through `L(...)` in `phase1.cpp`, whose internal buffer was **not read** (§9),
so no size may be asserted for it.

What *can* be asserted is the length of the new line, and it is the reason this matters:

- fixed literal text (all conversions stripped) = **155 characters** — counted, not estimated;
- realistic argument widths on the observed data (`candidates=1128`, `inRadius=1111`, `enemies=0`,
  `hostile=173`, `unknown=12`, `sent=1111`, `captures=100`, `sentPerCap=11.11`, `SyncEnemiesOnly=1`,
  `SyncRadiusM=60`, `SyncMaxEntities=32`, `HostileOnly=1`) = **31 characters**;
- **⇒ 186 visible characters + `\n` = 187, + NUL = 188.** That already exceeds 160 and would silently
  truncate `, HostileOnly=1)` — the one field this patch exists to expose.
- pathological worst case (every `%u` = `4294967295`, every `%d` = `-2147483648`,
  `sentPerCap=4294967295.00`) = **282 characters** — i.e. even a 256-byte buffer can truncate on
  absurd values. Those values are not reachable for `hostile`/`unknown`/`captures`/`sentPerCap` in
  practice, so **≥ 256 is sufficient and 160 is not**, but the tail check (O8) stays mandatory: it is
  the only thing that distinguishes a truncated line from a reverted patch.

**Rule:** the extended line must be emitted through a buffer of **≥ 256 bytes**, and the tail
`, HostileOnly=<d>)` + `\n` must appear in the captured file. Verification is a hard oracle item
(§7, O8), because a truncated line looks exactly like the old defect.

**Mitigation if `L()` turns out to have a fixed < 256-byte internal buffer** (unknown, §9): split into
two calls — keep `[Sync] scope candidates=… inRadius=… enemies=… hostile=… unknown=… sent=…` (the
counter block, **86** chars with the realistic values above) and add a second short line
`[Sync] scope2 captures=%u sentPerCap=%.2f (SyncEnemiesOnly=%d, SyncRadiusM=%d, SyncMaxEntities=%d, HostileOnly=%d)\n`
(**115** chars, same values, counted). The field names and their argument order stay identical, so the
oracle in §7 reads the same values from the same names. Prefer the single line; fall back only on
evidence of truncation.

### 3.3 Declarations and reset

Beside the existing scope counters:

```c
static unsigned s_scopeHostile = 0;   // of candidates, HostilityToPlayer == HOST_YES
static unsigned s_scopeUnknown = 0;   // of candidates, faction unresolvable (NOT "friendly")
static unsigned s_scopeCaps    = 0;   // CaptureGuards calls in this 5 s window
```

and add `s_scopeHostile = 0; s_scopeUnknown = 0; s_scopeCaps = 0;` **exactly where** `s_scopeCand`,
`s_scopeEnemies`, `s_scopeInRadius`, `s_scopeSent` are already cleared — the reset inside the
`stNow - s_statsLast >= 5000` block that also prints the line. All six counters must share one window
boundary, or none of the §7 relations hold. `++s_scopeCaps` goes at the end of `CaptureGuards`, after
the emit loop and before the next statement in that function (`SyncSlotSweep(nowMs)` per
`scope-line-semantics.md` §5) — i.e. **unconditionally per capture**, not inside the emit loop, so
the denominator is the number of captures and not the number of emissions.

---

## 4. `[Host]` per-body diagnostic (direction settled by measurement)

The one genuinely open question is *what* `0x17114C0` / `0x1719FF0` return **on real candidate
bodies** — `faction-and-roles.md` §9.7: "No live probe. … No breakpoint was hit and no predicate was
called at runtime". Settle it with a per-body row, gated so it cannot flood:

```c
// First 32 candidates of each window only:  if (g_hostDiag < 32) { ++g_hostDiag; L(...); }
L("[Host] ent=%08X objId=%llu fp=%08X fe=%08X of=%d pv=%d vp=%d\n",
  (unsigned)(uintptr_t)e, objId, (unsigned)(uintptr_t)fp, (unsigned)(uintptr_t)fe,
  of, pv, vp);
```

where

| field | call | question |
|---|---|---|
| `fp` | `0x133A4C0(player)` | player's faction pointer (`0` ⇒ unresolvable) |
| `fe` | `0x133A4C0(e)` | candidate's faction pointer (`0` ⇒ this row must count as `unknown`) |
| `of` | `0x1719FF0(e)` | **what the shipped gate calls** — "owner an enemy of the entity's faction" |
| `pv` | `0x17114C0(player, e)` | the direction this fix uses: "e is an enemy of player" |
| `vp` | `0x17114C0(e, player)` | reverse: "player is an enemy of e" |

No new engine calls beyond the two predicates and the two resolves already under test; `g_hostDiag`
is reset with the other counters. `objId` uses whatever id the capture path already has for the body
(`scope-line-semantics.md` and `puppet-validity-and-keys.md` show `objId` is the stable key; do not
invent a new one — if the id is not already in scope at this point, drop the column rather than add
a call).

This row is the measurement that replaces argument. Expected relations are in §7.

---

## 5. Per-symbol change list, in an order that keeps the build green

Each step compiles on its own; only **S2 must be one atomic edit** (deleting a function that still
has a caller is a compile error).

| # | symbol | change | why this order |
|---|---|---|---|
| **S1** | `s_scopeHostile`, `s_scopeUnknown`, `s_scopeCaps` | add three file-scope statics beside `s_scopeCand`/`s_scopeEnemies`/`s_scopeInRadius`/`s_scopeSent` | declarations first; nothing references them yet, so nothing else can be half-changed. If warnings-as-errors is on for file-scope statics, land S1 together with S6 (see §9). |
| **S2** | `IsEnemyOfOwner` → **deleted**; `HostilityToPlayer` + `enum Hostility` → **added**; the one call site in `CaptureGuards` → repointed | one atomic edit: remove the old predicate, add the new one, change its only caller | the old symbol has exactly one caller, so removal and repointing must be simultaneous or the build breaks |
| **S3** | `CaptureGuards` | hoist `++s_scopeCand` above the gate; add `++s_scopeHostile` / `++s_scopeUnknown` **before** it (hostile → unknown → candidate); replace the gate body with `if (HostileOnly() && hostile != HOST_YES) { KrRejectAdd(kr); continue; }`; leave `isEnemy`/`++s_scopeEnemies` untouched | depends on S1 (the counters) and S2 (the function) |
| **S4** | `CaptureGuards` | `++s_scopeCaps;` once per call, after the emit loop | depends on S1 only; independent of S3 |
| **S5** | the `L(...)` call in the 5 s stats block | new format string + 12 arguments (§3.1) | depends on S1 (new counters) and on `HostileOnly()` already existing |
| **S6** | the counter reset inside the 5 s window block | add the three new counters to the existing reset | must share the boundary with the print; land with or immediately after S5 |
| **S7** | `[Host]` diagnostic + `g_hostDiag` | optional, guarded, first 32 candidates per window | last; removable in one edit without touching anything above |

Symbols touched in total: **14** — `HostileOnly` (unchanged, newly printed), `IsEnemyOfOwner`
(deleted), `HostilityToPlayer` (new), `HostileOnly`'s call site, `CaptureGuards`, `s_scopeCand`
(moved), `s_scopeEnemies` (unchanged), `s_scopeInRadius` (unchanged), `s_scopeSent` (unchanged),
`s_scopeHostile`/`s_scopeUnknown`/`s_scopeCaps` (new), the `L(...)` print, the counter reset, and the
optional `[Host]` line. **No** change to `EmitGuardEntity`, `KrRejectAdd`, `SyncEnemiesOnly`,
`IsFighterBody`, `SyncRadiusM`, `SyncMaxEntities`, `SCOPE_SEL_CAP`, `sel[]`, or anything on the wire.

### 5.1 ini default decision — `HostileOnly` stays **0**

Four reasons, in order of weight:

1. **The predicate has never been executed against a live body.** `faction-and-roles.md` §9.7: no
   live probe, no breakpoint hit, no runtime call. Shipping it on by default would make an unverified
   static claim the default routing rule for every body in the world.
2. **The failure mode of UNKNOWN→reject is an empty world.** `unknown` is unresolvable faction; the
   gate drops it (correctly — it cannot be proven hostile). Any faction-resolution bug, any stale
   handle, any entity class whose `+0xA4` is not a faction, therefore silently empties the sync set.
   With `HostileOnly=0` that same bug is *visible in the log and harmless*. The default-off position
   is what makes the defect diagnosable instead of fatal.
3. **The measurement does not need the gate on.** `hostile`/`unknown` are counted unconditionally,
   before the gate. All of §7's PASS conditions except the drop itself are readable at
   `HostileOnly=0` on a stock install — including the `[Host]` probe. Requiring a default change to
   gather evidence would be circular.
4. **It is the only state in which existing captures are comparable.** Every captured line shows
   `candidates > 0`, which is only consistent with the gate being off; flipping the default changes
   the meaning of the one field the whole corpus is built on.

Also: `HostileOnly()` caches into a function-local `static int s` on first call, so an ini flip
requires a **restart**. Keep that behaviour (it is the same pattern as `SyncEnemiesOnly()`); do not
"fix" it in this patch — it is not a defect, and a live-reloadable gate would confound the §7
A/B comparison mid-window.

---

## 6. What this patch deliberately does *not* do

- **No health writes, no death, no revival.** `es.dead`, the corpse latch, `EmitGuardEntity`'s
  packing and the death lane are not touched. The only new engine traffic is two *queries*
  (`0x133A4C0`, `0x17114C0`) whose sole write, deep inside `0x19017C0`, is the refcount pair the
  game itself performs on every such query (`faction-and-roles.md` §6, §9.5).
- **No change to `enemies=`.** It stays as the documented dead counter, kept only so old and new
  lines share a column. It must **not** be repurposed to mean "hostile"; that is what `hostile=` is.
- **No OR of the two directions.** `pv || vp` is a contingency (§7 C1), adopted only if the `[Host]`
  measurement shows `pv` uniformly 0 while `vp` is not.
- **No change to `SyncEnemiesOnly`, the radius gate, the emit cap, or `SCOPE_SEL_CAP`.** Isolate the
  gate: run the oracle with `SyncEnemiesOnly=0` first.
- **No reuse of `0x1719FF0` / `0x171A040`.** They answer owner-relative questions; using them would
  reintroduce root cause B.

---

## 7. Oracle — exact expected relations

All counters are **window sums over one 5 s stats block**, so every relation below is stated per
printed line. Assume the line is not truncated (O8).

**Preconditions (or the run is void):**

- **P1** the first log line is the current stamp form `[AC4Coop] build commit=<sha> tree=<clean>`
  (`dllmain.cpp:307`), and `<sha>` contains this patch;
- **P2** the `[Sync] scope` line contains `HostileOnly=` (proves S5 ran);
- **P3** only **CURRENT-BUILD** captures are used, in the `log-provenance.md` §5 sense — i.e.
  `sent ≤ inRadius ≤ candidates` on every line. The three UNKNOWN captures (`1656`, `17924`,
  `24472`) are excluded: their stamp is refuted by their own contents.
- **P4** same scene, same `SyncRadiusM=60`, `SyncMaxEntities=32`, `[Net] SnapshotHz=20`;
  `SyncEnemiesOnly=0` for the isolation runs.

### 7.1 Baseline, `HostileOnly=0`, crowded street (fort / pirate street)

| # | relation | PASS | FAIL means |
|---|---|---|---|
| **O1** | `hostile > 0` | at least one `HOST_YES` exists on the street | `hostile == 0` with `unknown < candidates` ⇒ predicate/direction wrong (root cause B not fixed) |
| **O2** | `unknown < candidates` | party resolves; UNKNOWN is a minority | `unknown == candidates` ⇒ faction resolution broken for this population (`faction-and-roles.md` §8's "bad handle becomes a wrong routing decision") |
| **O3** | `hostile + unknown ≤ candidates` | always (they are disjoint subsets of the counted population) | `>` ⇒ bookkeeping bug (double count / wrong counter) |
| **O4** | `sent ≤ inRadius ≤ candidates` | always, both gate states | `sent > inRadius` ⇒ unpatched or mis-stamped binary, discard the run |
| **O5** | `sentPerCap ≤ SyncMaxEntities` | always — `sentPerCap = sent/captures` and each capture is capped at `SyncMaxEntities` | `>` ⇒ either the cap is not in this binary or `s_scopeCaps` is undercounted |

`O1` is the direct refutation of the shipped gate: `0x1719FF0` would make `hostile` 0 on a normal
population because the owner *is* the body's own faction. `hostile > 0` on a street where the
shipped predicate gives 0 is the proof that the question changed, not just the plumbing.

### 7.2 Gate on, `HostileOnly=1`, same scene

| # | relation | PASS | FAIL means |
|---|---|---|---|
| **O6** | `inRadius ≤ hostile` | **always** with the gate on: only `HOST_YES` bodies survive the gate, and `inRadius` counts a subset of survivors | `inRadius > hostile` ⇒ the gate is not executing on every candidate (short-circuit, early `continue`, or a second path into `sel[]`) |
| **O7** | `sentPerCap(on) < sentPerCap(off)`, same scene and same `captures` | strictly less, i.e. the emitted-per-snapshot figure drops | equal ⇒ gate inert. **This is the headline PASS**: it is the only field bounded by the cap, so it cannot be an artefact of the window sum |
| **O8** | the line's tail is exactly `, HostileOnly=1)` followed by newline | present | line ends earlier ⇒ **log truncation** (§3.2); fix the buffer before reading any other number |
| **O9** | `hostile(on) == hostile(off)` **within one run** is not testable across runs; instead require `hostile(on) / candidates(on)` within **±0.10** of `hostile(off) / candidates(off)` | the counter is unconditional and pre-gate, so the hostile *share* of the population must be stable between two runs of the same street | a large shift ⇒ the gate is influencing the classification, i.e. the count is post-gate |

Note on `candidates`: with `++s_scopeCand` hoisted, `candidates` is the **same** quantity in both
runs (pre-hostility population), so `candidates(on)` and `candidates(off)` should be close; a large
drop in `candidates(on)` would mean the counter is still below the gate.

Absolute anchor: on the observed data a capture has ~11 candidates on a busy street
(`candidates=1128` over ~100 captures), so a window is expected to show `captures` ≈ 95–100 at
20 Hz. If `captures` is far from that, the capture cadence differs and `sentPerCap` denominators
must be read, not assumed (§9).

### 7.3 `[Host]` per-body rows — the measurements that settle direction

Read the first window's ≤ 32 rows and compute exact counts:

| # | relation | PASS | interpretation |
|---|---|---|---|
| **H1** | `fp != 0` for **every** row | the in-scope `player` really is a faction-bearing entity | any `fp == 0` ⇒ the pointer is not a body the faction system accepts ⇒ wrong entity (root cause of a silent all-UNKNOWN) |
| **H2** | `fe != 0` for every row with `pv == 1` | faction resolves for hostile bodies | — |
| **H3** | `pv == 1` on at least one row, and `Σpv ≥ 1` | the correct direction returns non-zero on real bodies — the static claim in §1.2 is now measured | `Σpv == 0` **and** `Σvp > 0` ⇒ **contingency C1**: the relation is stored only in the other direction; adopt `HOST_YES if pv || vp` (call the predicate twice) and re-run. `Σpv == Σvp == 0` ⇒ the bodies are genuinely not at war (wrong scene), not a code bug |
| **H4** | `of == 0` on the ordinary rows; `of == 1` only where `fe == fp` is false *and* the owner differs | reproduces `hostileonly-defect.md` §3's prediction that the shipped predicate is ~always 0 | `of == 1` on ordinary street guards ⇒ §3's prediction is wrong and the old predicate was merely *off*, not *useless*; the fix still stands |
| **H5** | `unknown == #{rows : fe == 0}` scaled to the window | the UNKNOWN bucket is exactly the unresolvable set | mismatch ⇒ the classifier is folding NO into UNKNOWN or vice versa |
| **H6** | `pv` and `vp` values agree on rows where both are 1 | symmetry holds where it holds | `pv == 1 && vp == 0` on any row **proves the relation is one-directional**; that row is the counterexample that makes §1.2's "never swap the arguments" binding, and it is why C1 exists |

`H6` is the one that converts `faction-and-roles.md` §9.2 ("symmetric-hostility … unproven") into a
measured fact. It costs one extra predicate call per row on ≤ 32 rows per window.

### 7.4 What is *not* an oracle

- `enemies=` — dead discriminator (`0x027106A8` / `0x0269E9D0` are never attached). It stays 0 with a
  perfect fix and must not be read as evidence about hostility.
- `sent` alone — a window sum; `sent > SyncMaxEntities` is **normal**
  (`scope-line-semantics.md` §2.3). Only `sentPerCap` and `sent ≤ inRadius` are usable.
- `sent == candidates` — a scope fact, not a filter fact (`scope-line-semantics.md` §4.2).

---

## 8. Contingencies

- **C1 — direction.** Triggered by `H6`/`H3` (`Σpv == 0`, `Σvp > 0`). Change `HostilityToPlayer` to
  `HOST_YES if (0x17114C0(player,e) || 0x17114C0(e,player))`, i.e. OR both directions. Cost doubles.
  This is the fallback `faction-and-roles.md` §8 already recommends *because* symmetry is unproven;
  it is not adopted up front because an OR can only add bodies, and the failure mode of adding is
  "an ally gets synced" (harmless) while the failure mode of *missing* is "an enemy does not"
  (the defect). Measure first.
- **C2 — all-UNKNOWN.** `unknown == candidates` with `fe == 0` on every `[Host]` row ⇒ the candidates
  are not entities `0x133A4C0` accepts (wrong pointer class, or a handle that needs the `0x4DD5FA0`
  map resolution first). Stop and re-verify the entity pointer source; do **not** fall back to
  treating UNKNOWN as NO — that is the exact silent-wrong-routing bug `faction-and-roles.md` §8
  warns about.
- **C3 — truncation.** `O8` fails ⇒ apply the two-line split in §3.2.
- **C4 — arity.** A re-read of the bytes disagrees with §1.1 ⇒ §1.4's no-call fallback; ship the
  counters only, leave the gate off, and re-open the ABI question.

---

## 9. UNPROVEN — not verified for this spec

1. **No build, no run, no live probe.** Nothing here is a measured behaviour. The predicate's return
   value on any real body is unknown until §7.3 runs.
2. **`L()`'s internal buffer size was not read.** Both numbers in the dispatch's warning resolve to
   *other* code (§3.2): 160 = `net.cpp`'s `char m[160]` in `SendEntities`; 256 = `SCOPE_SEL_CAP`
   (an array, not a buffer) and the *proposed* `char m[256]`. The `[Sync] scope` line's own buffer is
   therefore of unknown size; §3.2's ≥ 256 requirement is derived from the string's measured length
   (`sentPerCap` worst case 282 chars), not from a read of the emitter.
3. **Hostility symmetry.** `0x17114C0` is proven one-directional as *code*; whether the game's
   faction data stores enemies in both directions is unproven (`faction-and-roles.md` §9.2). C1/H6.
4. **`0x133A4C0` on the in-scope `player` pointer.** The pointer is the radius reference point; that
   it is an entity whose `+0xA4` is the local player's faction is inferred, not proven. H1 is the
   test.
5. **`0x6F6010` (owner getter) is still inferred**, so the `[Host] of=` column and any conclusion
   drawn from it inherit that weakness (`faction-and-roles.md` §9.1). `of` is diagnostic only; no
   decision in this spec depends on it.
6. **Performance not measured.** Cost is 1–3 `__cdecl` calls per candidate per capture, with the
   refcount `lock xadd` pair inside `0x19017C0`. Plausibly negligible; unmeasured.
7. **Warning configuration unknown.** Whether `S1` alone (file-scope statics not yet referenced)
   warns under this project's `/W` level, and whether `/WX` is in force, was not checked. If it is,
   land S1+S5 together.
8. **Whether `objId` is in scope at the `[Host]` print point** was not verified (`[Host]` is
   optional; drop the column rather than add a call).
9. **Locale for `%.2f`.** Whether anything in this tree calls `setlocale` was not checked; a comma
   decimal separator would be a parsing nuisance, not a logic fault.
10. **`SyncEnemiesOnly` interaction not exercised.** The oracle runs with it at 0 by design; what
    `IsFighterBody` + the hostility gate do to the same body (both can reject) is untested
    combinatorially.
11. **`captures` cadence.** `[Net] SnapshotHz` is a throttle, not a guarantee; the real number of
    `CaptureGuards` calls per window may be below 20 Hz, so `sentPerCap` is real but its denominator
    is read, not assumed (`scope-line-semantics.md` §5).
12. **The captured corpus cannot validate this patch.** No capture on disk has `HostileOnly=` in it,
    and three of the eight live captures are UNKNOWN-build. The oracle must be run on a fresh build
    with the stamp from P1.
