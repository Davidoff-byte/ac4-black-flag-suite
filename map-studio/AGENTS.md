# AGENTS.md — working in AC4MAP

Conventions for any agent working on this project. Read `README.md` first, then this.

## What this project is

An **external desktop GUI** map editor for Assassin's Creed IV Black Flag (PC, singleplayer,
AnvilNext). It reads and writes game files **offline**. Nothing here runs inside the game.

It is **separate from the AC4 co-op mod** (D-001). That project is readable prior art; nothing is
imported from it, and nothing done here may break it.

## Reading order

1. `docs/PRIOR-ART.md` — what exists, what provably does not, and where the prior art lives
2. `docs/FORMATS.md` — the binary formats, every constant cited
3. `docs/CLAIMS.md` — what may be treated as fact, and what may not
4. `docs/ARCHITECTURE.md` — the layers, and the invariants they must hold
5. `docs/ROADMAP.md` — the current phase and its exit gate
6. `docs/DECISIONS.md` — decisions already made; do not silently reverse one

## Hard rules

Inherited from the co-op project, and binding.

1. **IDA is the oracle.** Indexes, decompiled trees and wikis are hints. Confirm against
   `AC4BFSP.exe` or against retail forge bytes.
2. **"Not a function" is not "no function."** Scan backwards for a prologue before concluding.
3. **Every negative carries `METHOD` / `COVERED` / `NAMES`**, or it is `UNPROVEN`. State which
   binary a claim is about — SP or MP.
4. **Every RE constant needs a VA, a byte offset, or a `file:line`.** No floating facts.
5. **Never port an offset from the PS3 build.** PS3 gives names, enum values and member order.
   The layouts provably differ (the component count lives at `+0x66` on PC, `+0x64` on PS3).
6. **Define the oracle before building.** Write down the PASS/FAIL signal first. "It works" is
   not correctness, and a checker is never weakened to make something pass.
7. **Static analysis first.** A live game run is a last resort, not a first tool.
8. **An implementer's claim must be independently checked** by a different agent before it is
   treated as fact.
9. **No `UNVERIFIED` claim enters a plan as a premise.** Label hypotheses `HYPOTHESIS:` inline.
10. **Search scope for prior art is the game asset directory AND the user's own source trees.** A
    negative drawn from `D:\AC4-RE` alone is not a negative — the only known AC4 forge reader lives
    in `C:\Users\Administrator\Documents\BF-RW` and was missed by a search that stopped at `D:\AC4-RE`
    (C42). State the searched roots in every `COVERED:` line.

## Safety

- **The game install is read-only. Always.** `tools/paths.py` exposes `GAME_DIR` and
  `GAME_PROTECTED` for this reason. Every write goes to `WORK` (default `./work`, gitignored).
- Never write to a forge in place. Copy to `WORK`, modify the copy, then compare.
- `ref/` and `work/` are gitignored. Never commit extracted assets, forge dumps, decompiled
  listings, or the hash dictionary (D-005).

## Where things go

| Kind of thing | Location |
|---|---|
| Reviewed evidence | `docs/evidence/<topic>-YYYY-MM-DD.md` |
| Current plan and status | `docs/ROADMAP.md` |
| A new claim, or a status change | `docs/CLAIMS.md` |
| A decision, or reversing one | `docs/DECISIONS.md` (new `D-0NN`; never edit an old one) |
| Reusable tool | `tools/` |
| One-off script | `tools/oneoff/` (record what it produced) |
| Format library | `src/` — **no Qt imports here** |
| GUI | `src/` — consumes the format library, never reaches into bytes itself |
| Scratch, extracts, samples | `work/` |

## Code rules

- **The format layer has no GUI dependency.** It must be drivable headlessly by tests and CLI
  tools (D-002). A Qt import in the format layer is a defect.
- **`tools/paths.py` is the only place an absolute path may appear** (D-008).
- **No writer until the read model round-trips** (D-003). Read-only phases are deliberate.
- Fail loudly and precisely on malformed data: name the field, the offset, and the file. A
  tolerant parser that guesses is worse than one that stops.
- Never discard uninterpreted bytes silently. Preserve them, so a re-serialized record can be
  compared against its source.

## Evidence format

An RE finding ends with explicit lines:

```
METHOD:    how it was established (tool, command, IDB, offsets probed)
COVERED:   what was actually searched or measured
NAMES:     the exact terms, symbols or addresses examined
VERDICT:   VERIFIED-BINARY | VERIFIED-LIVE | VERIFIED-SOURCE | UNVERIFIED | ...
```

## Verification habit

Every phase has an oracle in `docs/ROADMAP.md`. Before claiming a phase is done, run its oracle
and paste the output into the evidence file. If the oracle cannot fail, it is not an oracle —
replace it.

## Commands

```powershell
py -3.14 tools/paths.py             # every resolved path, with missing ones flagged
py -3.14 tools/paths.py --check     # exit 1 if a required path is missing
py -3.14 tools/paths.py --json      # machine-readable
```

## No CI, by choice

Gates run locally and their output is recorded in evidence. See the co-op project's rationale;
this project follows it.
