# Log provenance — build stamps and the `sent=` defect (2026-11-08)

Scope: eight captures in the live folder
`D:\SteamLibrary\steamapps\common\Assassin's Creed IV Black Flag\` (read-only, nothing in the game
folder was written). Question raised by `hostileonly-defect.md`: some `[Sync] scope` lines print
`sent=173` in the same line as `SyncMaxEntities=32`, which the current tree bounds by `maxEmit`; if
that is impossible under the current code, the captures may be from an older build and conclusions
drawn from them are unsafe.

Answer in one line: **the cap has been in force since `7614bb7` (2026-10-30 11:30:43 +0300) and is
unchanged at every commit stamped on these logs and at HEAD — yet four of the eight captures print
`sent` far above the cap. Those captures are self-contradictory: the stamp is refuted by the same
file it heads, so no build can be assigned to them. Five captures are consistent with their stamp.**

---

## 1. Method and what a verdict means here

- The stamp is the **first line** of every one of the eight files. Its form is
  `[Build] asi=<sha256> commit=<sha> tree=<clean|dirty>`.
- Log lines carry **no timestamp and no pid**: line 1 is `[Build]`, line 2 is `[Paths]`, and the
  third line is already a subsystem line (`[FF] +660 write removed…`). The only time signal is the
  file **mtime**. So "oldest line's timestamp/pid" does not exist in this corpus; mtime is quoted and
  is explicitly *not* used to infer a build (mtime proves only when the file stopped being written;
  a build can be older than the run by any amount).
- `commit=` was resolved in the tree `ref/AC4Coop` (the code half of this project, submodule
  `ref/AC4Coop`, HEAD `5f4b1a5`). All eight stamped commits resolve to real commits there.
- Verdict vocabulary, with the meaning used in this document:
  - **CURRENT-BUILD** — stamp present, `tree=clean`, resolves in git, **and every line in the file is
    consistent with the source at that commit**. Safe to reason from for facts in regions that are
    byte-identical at HEAD. (It does *not* mean "built from HEAD": no capture on disk is.)
  - **OLDER-BUILD** — the file can be shown to come from a build that predates a named change
    (proved by a format element that only exists after that change, or by a cap value that only
    exists before it). Safe only for facts untouched by that change.
  - **UNKNOWN** — no stamp, **or a stamp that the file itself contradicts** (this stronger case
    applies below and is flagged as such).

## 2. Per-capture table

Line numbers are 1-based against the file as it stands on disk. Quotes are verbatim.

| capture | mtime (local) | stamp line (verbatim) | `[Sync] scope` lines | `sent > cap` | max `sent` | verdict |
|---|---|---|---|---|---|---|
| `phase1_log_1656.txt` | 2026-11-07 17:49:35 | `[Build] asi=53f3119c…21a commit=d4b5088 tree=dirty` | 357 | **355** | **1184** | **UNKNOWN** (stamp refuted; also `tree=dirty`) |
| `phase1_log_28764.txt` | 2026-11-08 18:20:22 | `[Build] asi=75c9bc2c…499 commit=8d4d3d0 tree=clean` | 9 | 0 | 0 | **CURRENT-BUILD** |
| `phase1_log_26972.txt` | 2026-11-08 16:47:07 | `[Build] asi=a457a5df…5f5 commit=cb40135 tree=clean` | 115 | 0 | 0 | **CURRENT-BUILD** |
| `phase1_log_17924.txt` | 2026-11-08 16:34:43 | `[Build] asi=a457a5df…5f5 commit=cb40135 tree=clean` | 62 | **60** | **1306** | **UNKNOWN** (stamp refuted) |
| `phase1_log_24472.txt` | 2026-11-07 18:08:10 | `[Build] asi=ec64542e…ab6 commit=54bd431 tree=dirty` | 5 | **3** | **1071** | **UNKNOWN** (stamp refuted; also `tree=dirty`) |
| `phase1_log_2348.txt` | 2026-11-08 16:57:16 | `[Build] asi=a457a5df…5f5 commit=cb40135 tree=clean` | 115 | 0 | 0 | **CURRENT-BUILD** |
| `phase1_log_28684.txt` | 2026-11-08 17:00:15 | `[Build] asi=68c8282a…4b commit=797f4fb tree=clean` | 29 | 0 | 0 | **CURRENT-BUILD** |
| `phase1_log_26264.txt` | 2026-11-08 17:17:56 | `[Build] asi=4462de23…1c commit=cfacf90 tree=clean` | 21 | 0 | 0 | **CURRENT-BUILD** |

Counts: **current = 5, older = 0 (of these eight), unknown = 3.**

Two facts about the stamp format itself:

1. `[Build] asi=…` is **not** the current stamp. At HEAD the first line is
   `[AC4Coop] build commit=%s tree=%s` — `ref/AC4Coop/src/dllmain.cpp:307`:
   `logline("[AC4Coop] build commit=%s tree=%s\n", BUILD_GIT_COMMIT, BUILD_GIT_TREE);`
   A literal `[Build]` does not occur anywhere in the current `ref/AC4Coop` tree. The `[Build]` form
   was introduced by `180459e` (2026-10-29 13:30:15, *feat(log): [Build] asi/commit/tree as the first
   log line (task 0.2)*) and replaced by the `[AC4Coop]` form in `bfc5423` (2026-11-08 22:23:41, *…
   + stats line + build stamp …*). **Independent confirmation that none of the eight is a HEAD
   build:** every one prints the pre-`bfc5423` form, and the newest mtime among them is 18:20 on
   2026-11-08, before that commit.
2. *Unverified:* whether the `[Build]` line is written by the module at init or by the launching
   harness. The string is absent from the current tree, so this could not be settled by reading the
   code; the `asi=` field (a sha256 of the artifact) is the field that would decide it.

## 3. Cap analysis

### 3.1 What the current tree does

`ref/AC4Coop/src/phase1.cpp` at HEAD `5f4b1a5`:

```
3941:        const int maxEmit = SyncMaxEntities();
3942:        for (int s = 0; s < selN && s < maxEmit && count < (uint32_t)MAX_SYNC_ENTITIES; ++s) {
...
3964:            EmitGuardEntity(pkt, count, i, e, bhvC, hc, px, py, pz, nowMs);
```

and the counter that is printed is incremented only inside `EmitGuardEntity`:

```
3734:    ++s_scopeSent;
```

printed by

```
8541:            L("[Sync] scope candidates=%u inRadius=%u enemies=%u sent=%u (SyncEnemiesOnly=%d, SyncRadiusM=%d, SyncMaxEntities=%d)\n",
8542:              s_scopeCand, s_scopeInRadius, s_scopeEnemies, s_scopeSent,
8543:              SyncEnemiesOnly(), SyncRadiusM(), SyncMaxEntities());
```

`SyncMaxEntities()` defaults to 32 (`phase1.cpp:3531-3535`). Therefore `sent <= SyncMaxEntities()`
plus whatever the ship lane adds (ships are packed before the characters — source comment at 8539-8540).

### 3.2 That bound is not new — it holds at every stamped commit

For each stamped commit (and HEAD) I read `<commit>:src/phase1.cpp` and located, per revision, the
`++s_scopeSent` line, the enclosing function, the `EmitGuardEntity(pkt` call site and the
`s < maxEmit` guard:

| commit | date (+0300) | `++s_scopeSent` | enclosing function | `EmitGuardEntity(pkt` call | `s < maxEmit` |
|---|---|---|---|---|---|
| `d4b5088` | 2026-11-07 17:02:12 | 3183 | `EmitGuardEntity` | 3393 | 3371 |
| `8d4d3d0` | 2026-11-08 18:16:39 | 3222 | `EmitGuardEntity` | 3450 | 3428 |
| `cb40135` | 2026-11-08 15:58:55 | 3210 | `EmitGuardEntity` | 3438 | 3416 |
| `54bd431` | 2026-11-07 17:03:48 | 3192 | `EmitGuardEntity` | 3417 | 3395 |
| `797f4fb` | 2026-11-08 16:56:54 | 3221 | `EmitGuardEntity` | 3449 | 3427 |
| `cfacf90` | 2026-11-08 17:00:00 | 3222 | `EmitGuardEntity` | 3450 | 3428 |
| `5f4b1a5` (HEAD) | 2026-11-08 23:05:03 | 3734 | `EmitGuardEntity` | 3964 | 3942 |

The counter has exactly one increment site, it is inside the per-emit function, and the only caller
of that function is the `s < maxEmit` loop. **So `sent > SyncMaxEntities` is impossible under all
eight stamps as written** — not merely at HEAD.

### 3.3 The cap enforcement change and its date

- `a7bdcd5` — 2026-10-29 21:50:48 — *fix(live): enemy-only sync, reliable death lane, ship identity,
  corpse latch* — introduced `s_scopeSent` and the `[Sync] scope` line.
- **`7614bb7` — 2026-10-30 11:30:43 — *IMPL: component count reads at +0x66, +0x660 store guard,
  kill-ring before snapshot lane, [G10] StageLog* — introduced the cap.** Its diff on
  `src/phase1.cpp` adds exactly:

  ```
  +        const int maxEmit = SyncMaxEntities();
  +        for (int s = 0; s < selN && s < maxEmit && count < (uint32_t)MAX_SYNC_ENTITIES; ++s) {
  ```
  and moves the counter into the guarded emit path (`+    ++s_scopeSent;` / `-            ++s_scopeSent;`),
  and widens the line to the current format:
  ```
  -            L("[Sync] scope candidates=%u enemies=%u sent=%u (SyncEnemiesOnly=%d)\n",
  +            L("[Sync] scope candidates=%u inRadius=%u enemies=%u sent=%u (SyncEnemiesOnly=%d, SyncRadiusM=%d, SyncMaxEntities=%d)\n",
  ```

`git log -S'maxEmit'` and `-S'SyncMaxEntities'` on `src/phase1.cpp` both return **only `7614bb7`**:
the bound has never been removed or re-added since.

### 3.4 Consequence — and the one structure worth flagging

Two consequences follow, and they are the substance of this document:

1. Because the `inRadius=` field and the `SyncMaxEntities=` field **only exist from `7614bb7`
   onward**, a line that prints them cannot come from a pre-2026-10-30 binary. The violating lines
   print both. Therefore "these are old builds from before the cap" is **not** a valid explanation —
   the format proves they are at least as new as the cap.
2. In **every violating line examined** (three per file plus the maximum-`sent` line of each), the
   printed `sent` equals the printed `inRadius` **exactly**:

   ```
   phase1_log_1656.txt:257    … candidates=173  inRadius=173  enemies=0 sent=173  …
   phase1_log_1656.txt:589    … candidates=1071 inRadius=1047 enemies=0 sent=1047 …
   phase1_log_1656.txt:2477   … candidates=1197 inRadius=1184 enemies=0 sent=1184 …
   phase1_log_17924.txt:266   … candidates=131  inRadius=131  enemies=0 sent=131  …
   phase1_log_17924.txt:479   … candidates=1128 inRadius=1111 enemies=0 sent=1111 …
   phase1_log_17924.txt:674   … candidates=1326 inRadius=1306 enemies=0 sent=1306 …
   phase1_log_24472.txt:291   … candidates=173  inRadius=173  enemies=0 sent=173  …
   phase1_log_24472.txt:462   … candidates=1071 inRadius=1071 enemies=0 sent=1071 …
   phase1_log_24472.txt:621   … candidates=1050 inRadius=1026 enemies=0 sent=1026 …
   ```

   `sent == inRadius` in every one of them is the signature of a counter incremented once per body
   that passed the **radius** test, not once per body emitted. That is a *reporting* defect, and it
   means the number is not evidence that 1184 entities went on the wire. **Which binary had that
   increment placement is not on disk:** the stamped commits all have it in `EmitGuardEntity`, so the
   running module and the stamped source disagree.

   *Unverified corroboration, do not use as proof:* `phase1_log_17924.txt:478` reads
   `[Net] stats tx=352 pkt, 194138 B, 723 ent  rx=69 pkt, 38640 B  |  37.9 kB/s up, 7.5 kB/s down …`.
   723 entities is above `MAX_SYNC_ENTITIES=128`, so either `txEnts` is a cumulative counter or the
   build really did over-emit. What `st.txEnts` sums at `cb40135` was **not** checked here.

### 3.5 The same-binary control

`26972`, `17924` and `2348` carry **the same** `asi=a457a5df…` and **the same** `commit=cb40135`, yet
`17924` prints `sent=1306` and the other two print `sent=0` in every line. The zero case is explained
by the source itself (`phase1.cpp:8534-8538` at HEAD: "The guest never runs CaptureGuards, so
candidates/enemies/sent stay 0 there by design"), i.e. 26972/2348 are the receiving instance and
17924 the sending one. That control rules out "the two roles ran different binaries" — the
divergence is role, and role does not explain a cap violation. The violation stays with 17924.

## 4. Commit comparison

| item | value |
|---|---|
| code HEAD at time of writing | `5f4b1a5` 2026-11-08 23:05:03 +0300 (worktree dirty: `?? EVIDENCE-POINTER.md`) |
| `[Sync] scope` line introduced | `a7bdcd5` 2026-10-29 21:50:48 |
| `maxEmit` / `SyncMaxEntities` enforcement introduced | **`7614bb7` 2026-10-30 11:30:43** |
| enforcement removed/re-added since | never (`-S maxEmit` → one commit) |
| `[Build] asi=…` stamp introduced | `180459e` 2026-10-29 13:30:15 |
| stamp replaced by `[AC4Coop] build commit=…` | `bfc5423` 2026-11-08 22:23:41 (`dllmain.cpp:307`) |
| newest capture mtime | 2026-11-08 18:20:22 (`28764`) — **before** the stamp change |
| oldest capture mtime | 2026-11-07 17:49:35 (`1656`) |
| commits touching `src/phase1.cpp` between `cb40135` and HEAD | 26 (listed by `git log cb40135..HEAD -- src/phase1.cpp`) |

Reading: the cap is nine days older than the oldest capture. There is no window in which a binary
built from `d4b5088`, `54bd431`, `cb40135`, `797f4fb` or `cfacf90` could print `sent=1306`.
`tree=dirty` on `1656` and `24472` means those stamps name a commit that the built binary **need not
match at all** — a dirty build's code is not in git.

## 5. Verdicts

**CURRENT-BUILD — 5 captures.** `28764` (8d4d3d0), `26972` (cb40135), `2348` (cb40135), `28684`
(797f4fb), `26264` (cfacf90). Each: stamp present, `tree=clean`, commit resolves, and every `[Sync]
scope` line has `sent=0`, which the source predicts for the receiving instance. Nothing in these
files contradicts the code they are stamped with.

**OLDER-BUILD — 0 of these eight.** The label is nonetheless provable for four other files cited in
`verdicts-from-logs.md`, by format alone: `phase1_log_19000.txt:155` and `phase1_log_21312.txt:158`
print `[Sync] scope candidates=452 enemies=0 sent=0 (SyncEnemiesOnly=1)` /
`… candidates=498 enemies=0 sent=0 (SyncEnemiesOnly=1)` — **no `inRadius=`, no `SyncMaxEntities=`**,
a format that `7614bb7` replaced on 2026-10-30. Those two are pre-`7614bb7` builds.
(`19064:16011` and `20736:5092` print `inRadius=0 … SyncMaxEntities=32`, so they are post-`7614bb7`
and cannot be classified as older by this test.)

**UNKNOWN — 3 captures, and in the strong sense.** `1656`, `17924`, `24472`. Each carries a stamp and
each contradicts it on the same page: 355/357, 60/62 and 3/5 `[Sync] scope` lines exceed the cap that
line prints, with maxima 1184, 1306 and 1071 against `SyncMaxEntities=32`. Since the cap is unchanged
at all eight stamped commits *and* at HEAD, the module that wrote these files is not the source named
by the stamp. `1656` and `24472` add `tree=dirty`, which makes their stamps non-binding by
construction. No build can be assigned to these three, so **no fact may be taken from them**; they
must not be cited as "what the current build does".

## 6. Claims in `verdicts-from-logs.md` that must be re-checked

| claim in `verdicts-from-logs.md` | evidence it rests on | status |
|---|---|---|
| **§1 C14 identity binding — TRACEABLE** (`sent=12 bound=12 unmatched=0`) | `28764:289`, stamp `8d4d3d0` clean | **SAFE.** CURRENT-BUILD. The bind lane counts records, not emitted bodies, and the file shows no cap violation. |
| §1 counter-examples (`sent=51 bound=0`, `sent=30`, `sent=22`, `sent=3`) | `26972:4135`, `2348:626`, `28684:402`, `26264:522` | **SAFE.** All four files are CURRENT-BUILD. |
| **§2 UDP peer link — TRACEABLE** (`rx=4150 pkt / 1 242 925 B` with `tx=0`) | `26972:79-81` | **SAFE** on `26972` alone. |
| §2 "same under load" (`tx=352 pkt … 723 ent`) | **`17924:478`** | **AT RISK.** `17924` is UNKNOWN. Re-check on the current build before quoting the 723-entity figure. |
| **§3 Puppet spawn / position mirror — TRACEABLE** (spawn from peer id; `[Smooth] avgD=0.0617`) | `26972:260,269-270,501` | **SAFE.** |
| §3 second mirror sample (`avgD=0.0607 maxD=0.0919`) | **`17924:1254`** | **AT RISK.** UNKNOWN file. `avgD≈0.06` still stands on `26972`; the `maxD` figure does not. |
| **§4 Enemy targeting / filtering — NOT TRACEABLE**, and the sentences "where `sent` is non-zero it equals `candidates`" and "the send set was not restricted by it (173 sent with 0 enemies)" | `1656:257`, `24472:291`, `17924:266` + `19000:155`, `21312:158` | **AT RISK — the core evidence is UNKNOWN or OLDER-BUILD.** All three sent>0 lines are UNKNOWN files; `19000`/`21312` are provably pre-`7614bb7`. Also the quoted relation is wrong even on its own lines: `sent` equals **`inRadius`**, not `candidates` (`17924:479`: candidates=1128, inRadius=1111, sent=1111). The *negative* verdict itself survives — "no line anywhere reads `enemies=n`, n>0" is an absence claim over the corpus — but it must be re-established on CURRENT-BUILD files only, and the "send set was not restricted" inference must be dropped: those numbers are a counter-placement artefact, not an emission count. |
| **§5 World / scene gate — TRACEABLE** (`localKey=001F6C33 … -> hidden/shown`) | `26972:156-157` | **SAFE.** |
| §5 "a genuine mismatch, both directions" and the `000F6C2D` high-byte observation | **`17924:401-403, 417`** | **AT RISK.** The entire both-directions evidence is from the UNKNOWN file. The gate claim is currently supported only by the equal-key transition in `26972`; the mismatch case must be re-captured. |

Also affected outside `verdicts-from-logs.md`: `hostileonly-defect.md` §"Which revision produced the
2026-10-2x logs is unresolved" and its table row `sent > SyncMaxEntities` → "means an
unpatched/older binary". The first is correct to be unresolved and is now stronger: the stamp is
present and refuted, so the revision is not merely unknown, it is **misreported**. The second row
should be corrected to read: *"`sent > SyncMaxEntities` means the module did not come from the tree
its stamp names (proved by §3.2: the bound is unchanged across all stamped commits and HEAD), and the
`sent == inRadius` identity in those lines shows the counter measured the radius set, not the wire."*

## 7. What was not verified (stated plainly)

- Whether the `[Build] asi=…` line is emitted by the module or prepended by the harness — the string
  does not exist in the current tree, and its emitter was replaced in `bfc5423`.
- Why a binary that prints the post-`7614bb7` format can exceed `maxEmit` — no such code exists in
  any commit I read. Candidate explanations (a stale `.asi` in the game folder, a dirty build not in
  git, or a harness that moved a dist artefact without the module it named) are **unverified
  hypotheses**; none is asserted.
- What `st.txEnts` sums at `cb40135`, i.e. whether `[Net] stats … 723 ent` is cumulative. Not read.
- The captures cited from `19000`, `19064`, `20736`, `21312` were classified by their `[Sync] scope`
  format only; their files were not otherwise examined.
