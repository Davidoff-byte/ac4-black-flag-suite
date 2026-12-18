# RE-AC4 — Scimitar engine reconstruction campaign

**Started:** 2026-10-25 · **Target:** `AC4BFSP.exe` (x86, base `0x400000`, no ASLR) primary; `AC4BFMP.exe` secondary (reference implementation).

## Why this exists

The co-op project had been using roughly **50 functions out of 134,020** (0.04%) — the ones on the puppet/spawn/ship path — while sitting on:

| Asset | Size | What it is |
|---|---|---|
| `C:\Users\Administrator\bf4_re\sp_src\` | 271 `.c`, 140.87 MB, 134,020 fns, 361,841 call edges | full Ghidra decompilation of the SP exe |
| `...\mp_src\` | 214 `.c`, 87.43 MB, 106,269 fns | full decompilation of the MP exe |
| `AC4BFSP.exe.i64` | 450 MB | analysed IDA database |
| `bf-coop\logs\dwarf\*.txt` | ~90 MB | PS3 gold ELF DWARF extracts: **real engine class/struct layouts with byte offsets**, function signatures, enum definitions |
| `bf-coop\logs\ai\vt_class_map.txt` | 208 KB | 3,246 vtables → 2,380 named classes |
| `bf4_re\analysis\*.tsv` | — | feature/caller/property tables for both binaries |

Names are the bottleneck, not analysis. 758 of 134,020 functions (0.57%) have a name. Every co-op question has therefore cost days of manual tracing.

## Campaign objective

Turn those assets into a **persistent, verifiable engine model** that makes every future question cheap:

1. **Symbolization** — attach engine names to x86 addresses wherever it can be *proven*, and never where it cannot.
2. **Type reconstruction** — rebuild C++ class layouts (offsets, sizes, vtables) from the PS3 DWARF data, validated against x86 code.
3. **Subsystem dossiers** — the five subsystems that gate co-op: input/player-control, AI targeting, entity/identity, animation/action, mission/save.
4. **Feasibility verdicts** — M2 (engine-native second player), T3 (guards perceiving the puppet), T4 (mission sync): each answered with evidence, not opinion.

## Rules (the same discipline as the co-op plan, enforced)

- Every claim in `findings.jsonl` carries `method` + `evidence` + `confidence`. **No entry without evidence.**
- `confidence: verified` requires a decompile/disassembly quote with an address, or a live probe.
- `confidence: documented` = from DWARF/notes, not re-checked against x86.
- `confidence: hypothesis` = must name the experiment that would falsify it.
- A wrong entry is **superseded**, never deleted: add a new record with `"supersedes": "<id>"`.
- Names are only applied to the IDB when the evidence is `verified`; speculative names carry a `?` suffix.

## Layout

```
RE-AC4\
  README.md                  this file
  findings.jsonl             the database — one JSON object per line
  CAMPAIGN-LOG.md            what was done, when, with numbers
  00-targets\                candidate function lists per subsystem (cheap, corpus-derived)
  10-core\                   call graph, hot functions, vtable registry, name map
  20-input\                  player control / pad / input merge  (decides M2)
  30-ai\                     AI targeting, perception, threat        (decides T3)
  40-entity\                 identity, spawn, handles, persistence
  50-anim\                   action state machine, evaluators, layers
  60-world\                  mission/Domino state, save, streaming   (decides T4)
  90-mp\                     MP netcode as design oracle
  symbols\                   x86 name maps (jsonl) and reconstructed types (h)
```

## Finding record

```json
{"id":"AC4-F-0001","ts":"2026-10-25T00:00:00Z","subsystem":"input","addr":"0x00A065D0",
 "claim":"XInputGetState call site #1; polled from the per-frame device manager update",
 "evidence":"disasm 0xA065D0: call ds:__imp_XInputGetState; callers ...","method":"ida",
 "confidence":"verified","supersedes":null,"notes":""}
```

## Measurable progress

Reported per wave in `CAMPAIGN-LOG.md`. As of the 2026-10-25 correction the symbolizer figure is **36,232 real function starts = 26.82% of 135,108** (v2, `RE-AC4\symbols\functions_v2.jsonl`); the earlier "33,760 / 25.19%" was 33,760 *entries* of which only 24,128 were real function starts = 17.86%. Also: vtables mapped / 3,246 · top-500-by-call-count functions identified / 500 · subsystems with a dossier / 8.
