# Stale artifacts - `dist/` kits and `*.patch` (I-912 / I-913), 2026-11-27

Inventory only. **Nothing was deleted, moved or edited.** "Refs" = files under `bf-coop/` (excluding `.git`,
`.claude`, `dist/`, `ref/`) of type md/txt/ps1/py/cmake that contain the directory name as a literal
(PowerShell `Select-String -SimpleMatch`). Generic names (`stage`, `builds`, `archive`, `2pc`) over-match, so
their counts are not evidence of use. "Superseded" means a newer kit of the same kind exists in `dist/`; it does
not mean the build was proven worse.

Correction to I-912: the backlog says `dist/2pc-kit-2026-11-08` "is not there". On 2026-11-27 it **is** there
(AC4Coop.asi 307,712 B, 11-08 18:26; GUEST/HOST.ini; SHA256SUMS.txt).

## dist/ kits

| dir | what (from contents) | refs | superseded by | rec |
|---|---|---|---|---|
| archive/ | v0.1-v0.9 PatchFix zips/asis, pre-* asi snapshots (10-06..10-17) | (generic) | everything | keep (already the archive) |
| AC4Coop-kamzik | asi+ini+dinput8, 10-12 | 5 | later testers | archive |
| AC4Coop-scene-lifecycle, AC4Coop-shippassenger | single asi + README, 10-12/10-13 | 1 each (STATUS.md) | later kits | archive |
| spawnbody-v1 | PatchFix spawnbody asi + EVIDENCE-two-edwards.png, 10-11 | 8 (evidence docs) | - | **keep** (cited evidence image) |
| tester-package | asi+ini+dinput8, 10-16 | 1 | later | archive |
| coop-combat-2026-10-17, coop-v2-objId-2026-10-17 | HOST/GUEST ini + asi + tester readme | 2 / 3 | 10-18 kits | archive |
| AC4Coop-diag/-repl/-smooth-2026-10-18, stage/ | 10-18 tester kits | 5/4/4/(generic) | 2pc kits | archive |
| solo-kit-2026-10-27 | solo asi + PROBES.md + SHA256SUMS | 4 | - | archive |
| 2pc-kit-2026-10-27 | **no asi**: ini, readme, sums only | 3 | 10-28 | archive |
| 2pc-kit-2026-10-28, 2pc-kit-2026-10-31 | 2-PC kits | 7 / 5 | 11-08 | archive |
| 2pc-kit-2026-11-08 | 2-PC kit, newest of its kind | 8 (incl. BACKLOG, guard policy) | - | **keep** |
| builds/ | ~70 EXP-/PIN-/ORCH-/CAND- asis (11-08..11-15) + 3 ini backups + builds/archive (3 asis) | dist/builds 17+6 | - | **keep** (PIN/EXP hashes are cited by evidence; hash-named) |
| collab-B-2026-11-11, collab-lobby-2026-11-12, collab-lobby-e9e251b, collab-panel-1585139 | collaborator kits (asi, ini, netcheck/relay exe) | 0 each | launcher kits | archive |
| launcher-f1af8d5, AC4Coop-Launcher-1f94c29 / -ce8ee1b / -8afd481 | launcher + relay exe, 11-12 | 1 / 0 / 0 / 1 (FABLE-PROMPT.md) | 11-15 launchers | archive |
| AC4Coop-Launcher-0188bad / -12d5abc / -610cfe7 / -9ead987 / -a9f7a2d | launcher kits, 11-15; all five AC4CoopLauncher.exe are 1,600,000 B with the same mtime 11-15 17:32 (identical binary *unverified* - not hashed) | 0 each | cf93d15 | archive |
| AC4Coop-Launcher-cf93d15-test-2026-11-25 | newest launcher + GUIDE.md | 1 (JOURNAL-2026-11-25) | - | **keep** |

## `*.patch` (outside .git)

| file | what | refs | status (checked against plugin `src/` @ 415c762) | rec |
|---|---|---|---|---|
| ops/patches/next-build-hardening-2026-11-10.patch | net.cpp `_beginthreadex` + `<process.h>`, `blendCount > BLEND_MAX` clamp; phase1.cpp blend clamp + `[Sync] krreject` | 3 (BACKLOG, OPEN, REVIEW-2026-11-10) | **applied**: OPEN.md O3 = DONE, committed `cddbc41`; `src/net.cpp:9` has the `<process.h>` line, `blendCount > BLEND_MAX` present 1x in net.cpp, `krreject total=` present 1x in phase1.cpp | archive, or add an `APPLIED cddbc41` header line in place |
| ops/patches/stage2a-observe.patch.md | 50 KB proposal (10-29): new `combat_observe.*` TU, "observation-only, adds no byte patch" | (in ref copies) | **superseded**: `src/combat_observe.cpp` exists but its line 1 says "installed as a byte-patch hook" - landed in a different form than the proposal | archive (mark OBSOLETE) |
| archive/hijack-ghost-v1/src/cmake/patches/safetyhook-nt-protect.patch | dependency patch for the archived hijack-ghost-v1 build | 1 (its own safetyhook.cmake) | part of an archived tree | keep (inside archive) |
| .claude/worktrees/*/.../*.patch (12 files) | copies of the two patches above inside agent worktrees | - | copies | ignore (agent worktree scratch) |

Copies of stage2a-observe.patch.md also sit under `ref/AC4Coop/docs/ops/patches/`, `ref/AC4Coop-lobby/docs/archive/...`
and `ref/AC4Coop-sail/docs/archive/...` (51,088 B each vs 50,078 B in ops).
