# Start here

**What this is.** A co-op attempt for Assassin's Creed IV single-player (`AC4BFSP.exe`, wire proto 11).
Each machine keeps its own world and the ASI mirrors the other player's body and ship into it.

## What to copy

| copy this | to | as |
|---|---|---|
| `../dist/builds/PIN-cddbc41-63C8AE7C.asi` | next to `AC4BFSP.exe` | `AC4Coop.asi` |
| `deploy/A.ini` (host) or `deploy/B.ini` (guest) | next to `AC4BFSP.exe` | `AC4Coop.ini` |

> **The pin below is STALE (checked 2026-11-16).** It is the last *verified* build, not the current one: `feat/launcher` is at NET_PROTO_VER 14 (tip `f352057`) while this pin is proto 11, and nothing two-machine has been run on the newer builds. Use it as the known-good fallback, not as "current". Details: `ops/PIN.json` `_staleness`. State: `ops/MASTER-LEDGER.md`.

The pin is commit **`cddbc41`**, ASI sha256 **`63C8AE7C…`** (342528 bytes). The machine-readable source of
truth is **`ops/PIN.json`** (2026-11-10: supersedes `297c862`/`F39070B0`, which superseded `249133b5`/`BF64A5CD`).
Check a machine with `py -3.14 ops/tools/solo_gate.py preflight`. Both machines run that **same file**: a
build skew is rejected, not merged.

## What to set

Only two per-machine values. Everything else in the ini is already correct.

| key | host (A) | guest (B) |
|---|---|---|
| `[Net] PeerIP` | the **other** machine's LAN IP | the **other** machine's LAN IP |
| `[Coop] EntityHost` | `1` | `0` |

Ports stay **symmetric**: `LocalPort=47801` and `PeerPort=47801` on **both**. Never split or swap them.
Leaving `PeerIP=127.0.0.1` talks to yourself — and the log now says so: `[AC4Coop] CFG Net.PeerIP=`
dumps the address actually used, and `[E] ev=link-up` / `ev=reject` show whether a real peer arrived.
Read those, do not assume the link works.

## What to run

Host first: launch `AC4BFSP.exe` on A, load into the world, wait for it to settle.
Guest second: launch `AC4BFSP.exe` on B, load into the same kind of world.

## What to look at

```
py ops/tools/triage.py <phase1_log_*.txt> [net_log.txt]
```

**Run this first after every session.** 12 checks as PASS / FAIL / SILENT, each quoting the deciding
line. Exit `0` = no FAIL, `1` = any FAIL, `2` = unparseable file. `--compare A.txt B.txt` diffs two
runs (exit `1` on disagreement); `--selftest` passes 8/8.
**Pass both files when `net_log.txt` exists** — 3 of the 15 `[E]` events (`proto-mismatch`, `size-mismatch`,
`reject`) are recv-thread lines in `net_log.txt`; the other 12 are in `phase1_log_<pid>.txt`.
`py ops/tools/coop_report.py <log>` still works but is the **older, coarser** tool. Tag families: `LOG-GUIDE.md`.

## Where the truth is

- `STATUS-TRUTH.md` — what works, what is impossible, what is unverified.
- `PREFLIGHT-TWO-MACHINE-2026-11-09.md` — the blockers standing between us and a two-machine run.
- `SCENARIOS.md` — the numbered checks, each with its own pass/fail log line.
- Procedure lives in `TWO-MACHINE-RUNBOOK.md` (not repeated here); feature switches: `INI-KEYS.md`.

## The one rule

**A run passes only on its log line — never on "it looked right".** A missing line is a FAIL, not
"maybe".
