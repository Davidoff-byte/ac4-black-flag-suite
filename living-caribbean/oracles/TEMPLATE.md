# TEMPLATE — Phase 1 frozen probe card

> Copy this file to `oracles\<ID>-<slug>.md`, fill every field, freeze (`FREEZE-vN.json`), and do NOT edit
> PASS/FAIL criteria after any live result. Version new cards instead. Executor must read `oracles\README.md`
> first and needs explicit user OK before installing/launching.

| Field | Value |
|---|---|
| **Card ID** | `Px` (e.g. `P1`) |
| **Title** | short capability name |
| **Phase** | `1` (runtime probe pack) |
| **Version** | `v1` (frozen) |
| **Frozen UTC** | `YYYY-MM-DDTHH:MM:SSZ` |
| **Status** | `PENDING` (authoring state; never claim passed in a card) |
| **Executor** | role / session (filled by executor) |

## Prerequisites (all must be true or card is BLOCKED)
- [ ] **User approval** recorded in `notes.md`: explicit OK to install `AC4LivingCaribbean.asi` + `.ini` (only
      new game-dir files), launch `AC4BFSP.exe` offline SP, and perform the actions in this card.
- [ ] **Backup + hash manifest**: save folder backed up (`AC4Coop_save_backup` pattern / `um backup`); pre-run
      sha256 manifest of save folder and game-dir baseline (`dinput8.dll`, `AC4Coop.*`, `known_builds.txt`,
      `*.forge`, `ZZ_AC4Mods*`) written to `runs\<run-id>\manifest-pre\`.
- [ ] **Exe sha gate**: `AC4BFSP.exe` sha256 = `bc11ad7924e1eca7363ee86aa3332c05386d0a05896c0b7370131daee9ab5150`
      (45,056,040 B); plugin build sha logged; `AC4BFMP.exe` not involved.
- [ ] **Prior-art untouched**: `dinput8.dll`, `AC4Coop.*`, `coop_ui\`, `ZZ_AC4Mods*`, Community Patches not edited.
- [ ] **Config flags** (exact `AC4LivingCaribbean.ini` keys required for this card; one variable at a time):
      ```
      [Core]
      ExpectedExeSha256=bc11ad7924e1eca7363ee86aa3332c05386d0a05896c0b7370131daee9ab5150
      GateTestMismatch=0
      LogDir=D:\Default Project\projects\ac4-living-caribbean\work\phase1\runs\<run-id>
      [Probe]
      Card=Px
      <per-check flags>
      ```
- [ ] **Frozen check**: `sha256` of this card equals `oracles\FREEZE-v1.json` entry; run directory created.

## Static inputs (all addresses STATIC / UNVERIFIED LIVE unless marked prior-art live-proven)
- Addresses / functions: `0x...` `name` — claim IDs (status, kind) — what is known statically.
- Prior-art source/KB: `path:line` citations.
- No live result is assumed.

## Setup steps
1. Verify freeze hashes and manifests; record tool versions, run ID, UTC start, PID after launch.
2. Copy only user-approved files; launch offline SP via the normal launcher/Steam (Ubisoft Connect running).
3. Record PID and wait for first in-world frame (`event=in_world_enter`), then perform the procedure.

## Procedure (numbered; exact config toggles/actions; deterministic trigger)
1. …
2. …

## PASS criteria (numbered binary statements; explicit thresholds/counts)
1. …
2. …

## FAIL / stop criteria & rollback
- Any crash/hang/abnormal exit → stop, capture log, restore saves from backup, write FAIL with reason in
  `oracles\results\<card>.md`; do not retune the card.
- Any PASS criterion not met → record FAIL for that check with measured value; do not relax criteria.
- Address/byte verification mismatch or scan ambiguity → skip that hook/call (fail-safe), record FAIL/BLOCKED
  for the dependent check; never patch another address.
- Rollback: restore saves if changed; remove only our `.asi`/`.ini` if the user asks (record post-run hash
  manifest); prior-art files remain untouched.

## Fallback card if FAIL
- State the separately frozen fallback card (e.g. polling-only `P1b`, scripted-aggro path, adapter B/C) that
  must be frozen before it is run. No fallback result is implied by this card.

## Evidence artifacts (paths + must-contain fields in JSONL)
- `work\phase1\runs\<run-id>\oracle-journal.jsonl`: lines with required base fields plus
  `event=... check=<check> outcome=pass|fail ... <card-specific fields>`.
- `work\phase1\runs\<run-id>\AC4LivingCaribbean_<pid>.log`, `screenshots\<card>-<n>.png`,
  `manifest-pre\`, `manifest-post\`, `notes.md`.
- `oracles\results\<card>.md`: copied result table + verdict + evidence paths + deviations.

## Result table (to be copied to `oracles\results\<card>.md`; do NOT edit here)
| Check | Verdict (PENDING/PASS/FAIL/BLOCKED) | Evidence (journal lines/files/screenshot) | Measured value / reason |
|---|---|---|---|
| Px-1 | PENDING | | |
| Px-2 | PENDING | | |
| Px-3 | PENDING | | |
| Px-4 | PENDING | | |
