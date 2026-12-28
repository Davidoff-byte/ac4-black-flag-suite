# Oracles — how Phase 1 probe cards work

Project: AC4 Living Caribbean (`D:\Default Project\projects\ac4-living-caribbean\`).
Phase 1 card set: **P1–P6**, frozen **v1** on **2026-12-20T13:20:38Z** (see `FREEZE-v1.json`).

## Rules
1. **Frozen before live run.** A card's PASS/FAIL criteria are fixed and hashed (`FREEZE-v1.json`) before any
   game launch, install or probe run. Never edit a frozen card's criteria, thresholds, steps or verdicts after
   seeing results. If a card is wrong or incomplete, copy it to a new version (`v2`, `v3`, …) in a new file
   (or bump `Version`/`Frozen UTC` and re-freeze a new `FREEZE-vN.json`) **before** running that version. Keep
   the old file and its results.
2. **No checker weakening.** PASS only when every numbered PASS criterion is observed as written. A miss,
   crash, unreadable value or skipped sub-check is FAIL (or BLOCKED if a precondition is not met) with the
   reason recorded. Never relax thresholds, drop items, retest until green, or reinterpret evidence.
3. **Status values:** `PENDING` (frozen, not run) / `PASS` / `FAIL` / `BLOCKED` (precondition missing, e.g.
   no user approval or P1-1 not passed). Only the executor's evidence decides; cards are authored `PENDING`
   and claim nothing has passed.
4. **Results live outside the card.** Record results in a separate `oracles\results\<card>.md` file (copy the
   card's result table, add run ID, date/time UTC, executor, verdict per check, evidence paths, deviations).
   Never overwrite the frozen card with results.
5. **Explicit user OK before any live action.** A live executor must obtain explicit user approval before
   installing `AC4LivingCaribbean.asi`/`.ini` into the game dir, launching `AC4BFSP.exe`, writing to the game
   dir or changing saves. Record approval (who/when/scope) in the run notes. Offline single-player only;
   `AC4BFMP.exe` is out of scope; never touch anti-cheat/DRM/ownership/online; never edit exe or prior-art
   files (`dinput8.dll`, `AC4Coop.*`, `coop_ui\`, `ZZ_AC4Mods*`, Community Patches, `*.forge`).
6. **Backup first.** Before each run create/verify a backup of the save folder and a pre-run sha256 manifest
   of saves and game-dir baseline (`dinput8.dll`, `AC4Coop.*`, `ZZ_AC4Mods*`, `*.forge`, `known_builds.txt`,
   `dinput8.dll`, etc.). Use the `AC4Coop_save_backup` pattern / `um backup`. Store manifests under the run
   directory. After a crash or abnormal exit: restore from backup, log FAIL, do not retune.
7. **One variable at a time.** Each run enables one probe check/hook/flag as the card states. Kill the game
   only by the recorded PID (never blanket kill by name). Leave the install equal to the pre-run manifest plus
   only the user-approved additions.
8. **Every address is STATIC (UNVERIFIED LIVE)** unless a card row explicitly cites prior-art live-proven
   behaviour. Code-RE facts are `VERIFIED-BINARY` (static, 0 VERIFIED-LIVE). Byte-verify / pattern-verify a
   VA before hooking or calling it; on mismatch log and skip (fail-safe), never patch a different address.
   Never mix VA and RVA (`base 0x400000`, no ASLR: `VA = RVA + 0x400000`).

## Evidence contract (journal + log + screenshots)
- Run directory (example): `work\phase1\runs\<run-id>\` (configured via `[Core] LogDir=<abs path>` in
  `AC4LivingCaribbean.ini`; never inside the game dir unless the user approves that path).
  - `oracle-journal.jsonl` — append-only JSON Lines, flushed per line. **Required fields on every line:**
    `ts_utc` (ISO-8601 UTC with ms), `pid`, `module` ("AC4LivingCaribbean"), `asi_sha256`, `exe_sha256`,
    `card` ("P1".."P6"), `check` ("P1-1"..), `event`, `outcome` (`info`|`pass`|`fail`|`error`), plus the
    event-specific fields named in each card. `outcome` on evidence lines is what the result table cites;
    screenshots are referenced by path.
  - `AC4LivingCaribbean_<pid>.log` — plain log; first lines `[Build] asi=<sha256> commit=<...> tree=<...>`,
    `[Gate] expected=<sha> actual=<sha> verdict=MATCH|MISMATCH hooks_installed=<0|1>`.
  - `screenshots\` — PNGs named `<card>-<check>-<n>.png` (screen-capture of game window; record filename and
    UTC in journal `screenshot` field). Screenshot criteria must state what is visibly required.
  - `manifest-pre\` / `manifest-post\` — sha256 manifests of save folder and game-dir files (`*.forge`,
    prior-art files), pre/post sidecar copies, config copies, `notes.md` (approval, PID, timeline, actions).
- Journal event lines must be written at the time of the event (not reconstructed after the run). A result
  that cannot point to a journal line/file + screenshot (where required) is not evidence.
- A crash means no clean exit: process died by fault/abnormal termination, a new crash dump appears, or
  Windows reports the game stopped responding ≥30 s. Log `event=crash`/`abnormal_exit` evidence; restore
  from backup; record FAIL for the check being run.

## Freeze manifest
- `oracles\FREEZE-v1.json` lists each frozen card (`file`, `sha256`, `bytes`) and `frozen_utc`. The manifest
  hashes cards, not itself; each card carries its own `Version v1` / `Frozen UTC` line matching the manifest.
- Verify before a live run: sha256 of each card equals `FREEZE-v1.json` (PowerShell `Get-FileHash -Algorithm
  SHA256` or `certutil -hashfile <file> SHA256`). A digest mismatch = card modified after freeze → do not run
  it; restore from git/history or re-freeze v2 with PM approval.

## Planned probe-plugin config keys (contract for cards)
Cards name the exact keys the probe plugin must expose in `AC4LivingCaribbean.ini`. If the implementation
uses different names/behaviour, the PM must freeze an updated card version before the run. Core:
`[Core] ExpectedExeSha256=bc11ad7924e1eca7363ee86aa3332c05386d0a05896c0b7370131daee9ab5150`,
`GateTestMismatch=0|1`, `LogDir=<run dir>`; `[Probe] Card=P1..P6`, per-check enable flags below.
All feature subsystems default off; logger only by default (`PLAN.md:47`). No game-dir writes except the
user-approved `.asi` + `.ini`; sidecar path is outside saves/forges.

## Card index (v1)
| Card | File | Checks | Status |
|---|---|---|---|
| P1 | `oracles/P1-attach-and-events.md` | P1-1..P1-4 | PENDING |
| P2 | `oracles/P2-spawn-elite.md` | P2-1..P2-3 | PENDING |
| P3 | `oracles/P3-ai-perception.md` | P3-1..P3-3 | PENDING |
| P4 | `oracles/P4-world-state.md` | P4-1..P4-4 | PENDING |
| P5 | `oracles/P5-ui-notifications.md` | P5-1..P5-2 | PENDING |
| P6 | `oracles/P6-persistence.md` | P6-1..P6-4 | PENDING |

Supporting Phase 1 reads (not oracle cards): `work\phase1\reads-summary.md`, `work\phase1\probe-targets.md`,
`work\phase1\claims-hits.tsv`.
