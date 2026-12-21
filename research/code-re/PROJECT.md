# AC4 Code-RE — complete mechanical decompilation + semantic subsystem/parkour understanding

- Status: ACTIVE (started 2026-12-20)
- PM session: `ses_d7515a3bfffeGpTtkavj4PqZWi`
- Project root: `D:\Default Project\projects\ac4-code-re`
- Plan of record: `D:\Default Project\projects\ac4-extraction\AC4-CODE-RE-PLAN.md` (proposed 2026-12-19; executed here)
- Working tree roots on D:: `D:\AC4-RE\decomp\{sp,mp}` (fresh trees), `D:\AC4-RE\decomp\index\`, `D:\AC4-RE\decomp\work\{sp,mp}\`
- Canonical read-only targets:
  - SP `AC4BFSP.exe` sha256 `bc11ad7924e1eca7363ee86aa3332c05386d0a05896c0b7370131daee9ab5150`; IDB `D:\AC4-RE\ida\AC4BFSP.exe.i64` (file sha256 `dcb6df3a…9464`, 514,812,613 B)
  - MP `AC4BFMP.exe` sha256 `1aa1e505d953eb0f9657fe3e151854f97d403c05e3e21e6ff4c6ddc9307fc70a`; IDB `D:\AC4-RE\ida\AC4BFMP.exe.i64` (file sha256 `e64a01fb…1f1b`, 313,460,408 B)
- Prior-art reference (read-only): `C:\Users\Administrator\ac4-decomp` (128,340 `.c` files) + `D:\Default Project\projects\assassins-creed\bf-coop\data\function-ledger.{csv,summary.md}`; `bf-coop` subsystem/evidence corpus; `AC4-SDK\docs\v2\re`; `ac4-extraction` (Domino/mechanics/systems); `ac3-map-unlock`.

## Goal

1. **Mechanical decompilation complete** for both binaries: fresh SP tree (131,950 IDB functions) and first MP tree (107,356 IDB functions) = 239,306 functions, unified ledger/index/naming overlay, all verified by frozen non-author oracles.
2. **Semantic understanding** of the engine subsystem taxonomy (27 buckets in `bf-coop\subsystem-re\SUBSYSTEMS.json` / 22 short maps) with a dedicated **parkour** deep-dive: frozen question sheets, evidence-backed claims ledgers, independent verification, cross-module synthesis.

## Hard rules

- Canonical IDBs are read-only oracles: batch on hash-verified **copies**, verify canonical hash unchanged; any live IDA call `idb_close(save=false)`; no saves/renames into canonical IDBs.
- All outputs on D:; never write to retail game install; live game probes only with a pre-written numbered oracle + hardlink sandbox + PM/user approval.
- Oracle-first: freeze checkers/question sheets before work; no checker weakened after freeze; tamper/negative tests required; independent non-author verification at every gate; the thing under test never owns the test.
- Workers: fresh `flash-worker` subagents on pinned `opencode-go/deepseek-v4.1-flash` (DeepSeek V4.1 Flash 1214, 1M context, auto-compaction); PM records session IDs in PLAN; workers write only reports/claims/tools/work paths in task cards; state lives in files.
- Retrieval-first semantics: never bulk-load decompiled trees into context; cite addresses + quoted witness lines/bytes for every fact; labels `VERIFIED-BINARY` / `VERIFIED-LIVE` / `UNVERIFIED`; negatives carry METHOD / COVERED / NAMES.
- Public repo (`ac4-black-flag-re`) receives curated knowledge notes/claims only — no game files, no raw decompiled source dumps.
- Do not reuse stale prior-tree claims without checking against the fresh tree/new ledger.

## Gates

G0 baseline+harness+benchmark; G1 SP 131,950/131,950; G2 MP 107,356/107,356; G3 unified ledger/index/query/auto-name overlay; G4a every module question sheet answered with claims ledger + independent verifier PASS; G4b parkour same; G5 synthesis + knowledge package + independent final verify.
