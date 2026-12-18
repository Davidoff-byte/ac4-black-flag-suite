# Prompt for the next agent — AC4 co-op, unfinished work only (2026-11-27)

Copy everything below the line into the agent.

---

You are continuing a C++ (x86, MSVC v143) mod for Assassin's Creed IV Black Flag that adds two-player co-op. You do **only** the
tasks listed below, **in order**, one at a time. You do not redesign, refactor, rename, reformat, or "improve" anything else.

## 0. Absolute rules — breaking any of these ruins the work
1. **Never guess.** Every engine address, offset, struct field or calling convention you write in code must already appear,
   character for character, in one of: the evidence file named in the task, existing source code, or `decomp\units.json`.
   If you need a fact that is not written there: STOP that task, write `NEED-RE: <exact question>` in your report, go to the next task.
2. **Never call an engine function inside `__try`.** Pattern to use instead: read and validate pointers inside `__try`, close the
   `__try`, then call the engine function outside it. Engine calls that take locks must run from `OnFrame` after the
   `OnFrameInner` `__try`, inside the existing block `if (s_playerWorkTid == (LONG)GetCurrentThreadId()) { ... }` in
   `src\phase1.cpp` (search for `HostilityRefreshDeferred();` — put new deferred calls next to it).
3. **Every new behaviour is behind a `[Coop]` ini flag whose default is 0**, read with
   `GetPrivateProfileIntA("Coop", "<Name>", 0, Paths::Ini())`. Add the flag to (a) the config-dump table in `src\phase1.cpp`
   (search `{ "Coop", "ShipClassBindSteal", 0 }` and add a row next to it) and (b) the template `AC4Coop.ini` **at the root of
   the repo tree you are working in** (same directory as `AC4Coop.sln`) in the `[Coop]` section as `<Name>=0` with a one-line `;`
   comment. With the flag at 0 the old code path must run unchanged. `py tools\ini_keys.py --check` must still print `check: PASS`.
4. **Every new direct call to an engine address needs an entry in `decomp\units.json`.** Copy the shape of an existing entry
   (search the file for `"00569560"`). If `spine_gate.py` says `MISSING UNIT`, you forgot this.
5. **Never edit a checker to make it pass** (`tools\spine_gate.py`, `tools\verify_signatures.py`, `tools\test_patch_bytes.py`,
   `tools\ini_keys.py`). If a check fails, your code is wrong.
6. **Never launch the game, never copy files into `D:\SteamLibrary\...`, never write the real `AC4Coop.ini` there.**
7. **Never use** `git push`, `git reset --hard`, `git clean`, `git stash`, `git rebase`, `git add -A`, `git add .`.
   Add files by exact path. Never commit to `main` or `master`.
8. Do not write "works", "verified", "should work" about runtime behaviour. Nothing here can be run. Write "built + gates pass;
   UNVERIFIED live".
9. If a task's instructions and the code disagree, or a step fails twice: STOP that task, report what you saw (file:line +
   the exact error text), move to the next task. Do not improvise a different design.

## 1. Paths and the gate command
- Plugin repo (main checkout): `C:\Users\Administrator\Documents\Default Project\projects\assassins-creed\bf-coop\ref\AC4Coop-sail`
  — branch `feat/integration-1121`, expected HEAD `23a5627` (check: `git log --oneline -1`). If HEAD differs or
  `git status --porcelain` is not empty: STOP and report.
- Project docs: `C:\Users\Administrator\Documents\Default Project\projects\assassins-creed\bf-coop\ops\`
  (read `ops\HANDOFF-2026-11-27.md` once before starting).
- Feature worktrees: `C:\Users\Administrator\AC4Coop-wt\<name>`.
- **GATE** (run from the repo root you are working in, in PowerShell, after EVERY code change, before EVERY commit):
```
$env:AC4_GAME_DIR = "D:\SteamLibrary\steamapps\common\Assassin's Creed IV Black Flag"
& 'C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\MSBuild\Current\Bin\MSBuild.exe' AC4Coop.sln /nologo /v:m /p:Configuration=Release /p:Platform=x86 /p:PlatformToolset=v143
py tools\spine_gate.py
py tools\verify_signatures.py
py tools\test_patch_bytes.py
py tools\ini_keys.py --check
```
  PASS means ALL of: MSBuild prints no `error`, and the four tools print `VERDICT: OK`, `ORACLE: PASS`,
  `RESULT: PASS`, `check: PASS`. Anything else = FAIL → fix your change (not the tool) or revert it with
  `git checkout -- <file>` and report.
- Commit message format: `<type>(<area>): <what>` then a body with three lines: `what:` / `verified: build + 4 gates` /
  `UNVERIFIED: live`.

### How to start every task that changes code (T2–T6) — do it exactly like this
```
cd "C:\Users\Administrator\Documents\Default Project\projects\assassins-creed\bf-coop\ref\AC4Coop-sail"
git worktree add "C:\Users\Administrator\AC4Coop-wt\<taskname>" -b <branch-name> feat/integration-1121
cd "C:\Users\Administrator\AC4Coop-wt\<taskname>"
```
Then do the work and run the GATE **in that directory** (each worktree has its own `bin\`, `tools\` and `AC4Coop.ini`). Use a
taskname that does not exist yet (e.g. `gclobj`, `ctrgate`, `presfin`, `navalfin`, `collprobe`). Never work in the main checkout
except for T1 and T7. Never remove or reuse an existing directory under `C:\Users\Administrator\AC4Coop-wt\`. If `git worktree add`
fails, STOP and report the exact error.

## 2. Tasks (in order)

### T1 — merge the four finished branches into `feat/integration-1121` (main checkout)
For each branch, in this order: `feat/counter-sync`, `feat/naval-state-sync`, `feat/world-state-sync`, `feat/multi-guest`:
1. `git merge --no-ff <branch> -m "merge: <branch>"`
2. If git reports conflicts, the ONLY allowed resolutions are:
   - config-dump table in `src\phase1.cpp`: keep every row from both sides; delete exact duplicate keys (same section + key).
   - `AC4Coop.ini`: keep every key from both sides; one copy of each key per section.
   - `decomp\units.json`: keep every entry from both sides; then check `py -3.14 -c "import json;json.load(open('decomp/units.json'))"` prints nothing.
   - `tools\verify_signatures.py` site lists: keep every entry from both sides.
   - `NET_PROTO_VER`: keep `18`.
   - Any other conflict: `git merge --abort`, report the file names, continue with the next branch.
3. Run the GATE. If it fails because of the merge: `git merge --abort` is no longer possible after commit, so if it fails,
   run `git revert -m 1 HEAD --no-edit` and report. 
Report per branch: merge hash, conflicts, GATE result.

### T2 — `ShipGcLObj` outside `__try` (lock hazard)
Evidence: `ops\evidence\missions-notoriety-economy-2026-11-27.md` (Q4): `0x1038330` can reach the allocator lock.
1. `git switch -c fix/shipgclobj-try` from `feat/integration-1121`.
2. Find every call: search `src\` for `ShipGcLObj(` and `0x01038330`. List each call site (file:line) and whether it is inside a
   `__try { ... }` block (read upward to the nearest `__try` / `__except`).
3. For each call inside a `__try`: move ONLY the call out, following rule 2. If the enclosing function is itself called from
   inside `OnFrameInner` (most of `phase1.cpp` is), you cannot fix it locally: write it in the report as
   `NEEDS-RESTRUCTURE <file:line> <caller chain>` and do not change it. Fix only sites that are not inside any outer `__try`.
4. If that leaves zero fixable sites, make NO code change, do NOT commit, and report the full NEEDS-RESTRUCTURE list. A measured
   "all sites need restructuring" is a valid result — do not invent a workaround.
5. If you did change code: GATE, commit `fix(lock): ShipGcLObj calls outside __try`.

### T3 — CounterHostApply safety gate
Evidence: `ops\evidence\combat-counter-sync-design-2026-11-27.md`, section "Addendum — S2 crash audit".
1. Branch `fix/counter-apply-gate` from `feat/integration-1121` (after T1 merged counter-sync).
2. In the function that posts the host response (search `CounterHostApplyFire`), BEFORE the engine calls, add:
   - refuse unless the response type is in 16..23 inclusive (log `[CTR] apply refused type=<t>`);
   - read `h = *(uint32_t*)(puppet + 0xC8)` inside `__try`; refuse unless `h != 0`, `h != 0x04DD5F8C`,
     `*(uint32_t*)h == (uint32_t)puppet`, and `(int32_t)*(uint32_t*)(h + 8) < 0` (log `[CTR] apply refused handle`).
   Use the exact variable names already in that function; do not add new engine calls.
3. GATE, commit `fix(counter): host apply posts only types 16..23 with a valid puppet handle`.

### T4 — two small presence fixes
Evidence: `ops\evidence\need-re-closure-presence-2026-11-27.md`.
Branch `fix/presence-re-closure` from `feat/integration-1121`.
- **T4a PuppetChannels stop:** search `PchanApply` in `src\phase1.cpp`, then search that function and the whole `src\` tree for
  `4ADD10` (the address may appear as a typed call, a helper name, or in a comment). If `4ADD10` cannot be found at all: report
  `NEED-RE: PchanApply no longer calls 0x4ADD10` and skip this item. Where it does call `0x4ADD10` (hard reset) to stop a
  controller, add a NEW flag `PchanSoftStop` (default 0). When it is 1, call `0x4C7700` instead as
  `((void(__thiscall*)(void*, int, int))0x4C7700)(ctrl, 0, 0)` — same `ctrl` pointer. Add a `units.json` entry for `004C7700`.
  If the existing call is inside `__try`, follow rule 2 or report NEEDS-RESTRUCTURE.
- **T4b pads:** search `PadIdPreferOffered`. Evidence says the engine only ever offers pad 0, so this flag can never help.
  Do NOT delete code. Add a comment line above its read: `// RE 2026-11-27: engine candidate list is exactly {0} (sub_76BF10 returns 1) - this flag cannot help; see need-re-closure-presence`.
  In `MyGetUnusedPadID`, if the forced scan currently starts at 0, change it to start at 1 and end at 7 ONLY behind a new flag
  `PadScanFrom1` (default 0).
GATE after each, one commit each.

### T5 — naval leftovers
Worktree `C:\Users\Administrator\AC4Coop-wt\naval` was merged in T1; work in a new branch `feat/naval-finish` from `feat/integration-1121`.
- **T5a doc:** write `docs\design\naval-state-sync.md` (≤60 lines) describing the flags that exist (`ShipClassFix`,
  `ShipClassProbe`, `ShipStateSync`, `ShipNoAutoSink`, `BoardStartGuest`), taken ONLY from reading their code and
  `ops\evidence\naval-boarding-noclass-sink-2026-11-27.md`. For each flag: one PASS line and one negative-control line, each
  quoting the exact log prefix the code prints (search the code for `L("[` inside those functions). No invented log lines.
- **T5b BoardObjectiveReplicate:** follow the evidence doc section Q1(d) exactly: guest calls `sub_12DBDB0` for each slot the
  host activated, then writes State=2 for completed slots. Find the existing `BoardObjectiveSync` code in `src\coord_sync.cpp`.
  The `units.json` entry for `012DBDB0` is size 0x8D. The call is an engine call → rule 2 (deferred from OnFrame). If you
  cannot find, in the doc, the calling convention and the argument of `sub_12DBDB0` written explicitly: STOP, `NEED-RE`.
GATE + commit each.

### T6 — collectable probe (read-only)
Evidence: `ops\evidence\world-state-tod-collectables-coord-2026-11-27.md` Q2.
Branch `feat/collectable-probe` from `feat/integration-1121`. Flag `CollectableProbe` (default 0). Once every 5 s, using the
coordinator enumeration that already exists (search `CoordCollect(` in `src\phase1.cpp`), for entries whose logic vtable is
`0x02716B00`: log once per entity `[Collect] id=%016llX item=%08X mission=%08X pos=(%.1f,%.1f,%.1f)` with id from the
existing `GetObjectID` helper, `item=*(uint32_t*)(logic+0x60)`, `mission=*(uint32_t*)(logic+0x6C)`, position from the entity's
`m_GlobalMatrix.M41/M42/M43`. All reads inside `__try`; no engine calls except `GetObjectID` (already used elsewhere — copy how).
Do NOT fire any collect event. GATE + commit.

### T7 — final rebuild and report
On `feat/integration-1121`, merge each finished branch from T2–T6 with `git merge --no-ff` (same conflict rules as T1),
GATE after each. Then rebuild once at the clean HEAD and report `Get-FileHash bin\AC4Coop.asi -Algorithm SHA256`.
Append a section `## Next-agent run <date>` to `ops\HANDOFF-2026-11-27.md` (outer repo
`C:\Users\Administrator\Documents\Default Project`) with a table: task | result (DONE / NEED-RE / NEEDS-RESTRUCTURE / FAILED) |
commit | notes. Commit ONLY that file in the outer repo: `git add -- projects/assassins-creed/bf-coop/ops/HANDOFF-2026-11-27.md`
then `git commit -m "docs(ops): next-agent run results"`.

## 3. Out of scope — do NOT touch
Multi-guest S3–S5, CoordTriggerRelay, CollectableSync modes 1/2, counter S4 AttackReplay, pose apply changes, anything needing
IDA, any live run, any deploy, any file outside the two repos above, any refactor, any comment-only cleanups not listed.

## 4. Report format (at the end)
For each task T1–T7: result word, commit hash(es), GATE result lines, and every `NEED-RE` / `NEEDS-RESTRUCTURE` with file:line.
