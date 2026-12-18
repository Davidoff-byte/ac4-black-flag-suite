# AC4 Black Flag co-op mod (AC4COOP) — Claude Code continuation

You are continuing the AC4 BF co-op reverse-engineering/modding project. Read the rules before doing anything.

## Read first (in order)

1. `ops/RULES-RE.md` — the 10 hard RE rules (method, coverage, binary choice, etc.).
2. `AGENTS.md` at `C:\Users\Administrator\Documents\Default Project\` — universal modder rules + correctness/oracle rules.
3. `ops/LINE-OF-WORK-2026-11-26.md` — current plan (Phase 0a -> 0 gate -> 1 crash/CR-5 -> 2 presence -> 3 enemy/funnel -> 4 ships -> 5 polish).
4. `ops/START-HERE.md` and `ops/HANDOFF-*.md` for the latest handoff.

## Key paths

- Project root: `C:\Users\Administrator\Documents\Default Project\projects\assassins-creed\bf-coop`
- IDB (IDA Pro 9.3, SP): `D:\AC4-RE\ida\AC4BFSP.exe.i64` (imagebase 0x400000, 43 MB exe)
- IDB (MP): `D:\AC4-RE\ida\AC4BFMP.exe.i64` (28.9 MB exe) — always check this too
- Rules: `ops/RULES-RE.md`
- Evidence index: `ops/EVIDENCE-INDEX.md`
- Class map (5,627 rows): query with `py -3.14 ops/tools/known.py <term>`
- Hash/CRC resolver: `D:\AC4-RE\ac4tweaker\` (820k dictionary) — bundle not committed; say so if gone
- Gamedb index: `ops/.gamedb/index.sqlite` (functions.file_id and edges.* are NULL — do not trust graph queries)

## IDA MCP

Server `ida` is configured globally in `~/.claude/settings.json`. To work on AC4:

```
idb_open(input_path="D:\\AC4-RE\\ida\\AC4BFSP.exe.i64")  -> session id
# then every call: database=<session_id>
```

Open the MP binary too when a claim is about "the engine" (rule 4).

## Skills available (in ~/.claude/skills/)

Core for this work: `reverse-engineering`, `mod-any-game`, `game-recon`, `gamedb-cli`, `coop-reverse-engineer`, `coop-build-from-zero`, `coop-networking`, `coop-qa`, `coop-sync-testing`. Invoke by name.

## Hard rules (do not skip)

1. IDA is the oracle; indexes are hints.
2. "Not a function" != "no function" — scan for prologue, define_func, retry.
3. Enumerate encoding families for any "exactly one writer" claim.
4. Always check AC4BFMP.exe too.
5. Name filters are not evidence.
6. Every negative carries METHOD / COVERED / NAMES, else UNPROVEN.
7. Query `known.py` before concluding "not found".
8. Re-test a negative before building on it (differential preferred).
9. Static first; live run is last resort.
10. Resolve every hash/CRC with the AC4Tweaker dictionary first.

## Correctness

"It works" is not correctness. Define the oracle (PASS/FAIL signal) before building anything behaviour-identical. Never weaken a checker to pass.

## Style

Short replies, more numbers. No "should work / likely / probably" — verify or label unverified.

## Current state (2026-11-26)

## Current state (2026-12-10) — supersedes the 2026-11-26 block below

- **Active code: `ref/AC4Coop-sail`, branch `rewrite/v2`** (remote `fork` = github Davidoff-byte/AC4Coop). The v1
  pin/START-HERE/OPEN.md material above is historical. v2 truth: `ref/AC4Coop-sail/docs/v2/STATUS.md`,
  design `docs/v2/design/` (EOS core: `eos-core.md`), evidence `docs/v2/evidence/`.
- Day log + numbered lessons (up to 142): `ops/JOURNAL-2026-12-06.md` (covers 12-06 .. 12-09).
- Build: `MSBuild v2/AC4Coop2.vcxproj -p:Configuration=Release -p:Platform=Win32 -p:PlatformToolset=v143`
  -> `bin/v2/Release/AC4Coop.asi`; tests `v2/tests/AC4Coop2Tests.vcxproj` -> `bin/v2/tests/AC4Coop2Tests.exe`
  (2026-12-10: build OK, 122 tests / 0 failed at 40ec46f).
- Game: `D:\SteamLibrary\steamapps\common\Assassin's Creed IV Black Flag` (exe md5 2058342866688f78 = 1.08);
  deployed ASI sha 4a1f1425. One-PC rig: `tools/scenarios/S-*.ps1` + `tools/*_judge.py`.
- Current kit: `dist/AC4Coop-22e4751-e4.zip`. E4 run 2 (two machines, CoordGate=1, SpawnGapMs=200) not run.
- 2026-12-10: bridge timer throttle fixed (`EosTimerOptOut` default 1, S-timer PASS, 71de976); gear unaligned-read crash
  fixed (79a6fd0). Game folder bridge 62a28f77.
- 2026-12-12 (PAUSED by krys): release candidate 2 = 7c5287b (`dist/AC4Coop-7c5287b-release.zip`); R4 PASS, R5 PASS;
  R6 not judged (attempt 1 INVALID: Release ASI has no pilot; attempt 2 stopped by the pause). Resume: R6 on DevTools
  ASI 4d2d1830 + packaged ini. Journal: ops/JOURNAL-2026-12-06.md last block (lesson 146).
- Open, in order: (1) S-join arm 1 for `OwnJoinResync`; (2) S-wave reruns; (3) new E4 kit + E4 run 2 (two machines);
  (4) v2 cut-over to main.

## State 2026-11-26 (historical)

- Go budget exhausted (5h window + monthly). Free models only until reset (monthly resets 2026-12-26).
- Two-machine gate (O6/O7) still fronts all co-op-visible features.
- AC4COOP session spent $5.66; was pinned to explabs/deepseek-v4.1-flash.
- Free model pick for RE reasoning: `seaglass-alpha-free#max` (unverified — see probe results in conversation).
- Claude MAX available via `claude` CLI (Opus 33.59% SRE) — use for heavy reasoning turns.
