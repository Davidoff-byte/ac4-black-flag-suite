# PS3 P1 name map — the oracle, defined before the answers

Built 2026-11-08 by ORCH. The point of this file is that a mapping is not a guess with a citation
attached: it is a claim that survived **two independent legs**, and it is reproducible from pinned
artifacts.

## Pinned artifacts

| artifact | size | sha256 |
|---|---|---|
| `D:\Games\acbf_ps3_gold\scimitar_final.elf` | 553,728,696 B | `d13bdbbd2d14f6e86da8da0013d09c05291ea8a3b7a852b88b806e0ad817a2f2` |
| `scimitar_final.map` | 182,165,488 B | `45f65eb9eb12790543c06953a7883b8f2040f0459f167b168463c30672fbcf68` |
| `AC4BFSP.exe` (PC) | 45,056,040 B | `bc11ad7924e1eca7363ee86aa3332c05386d0a05896c0b7370131daee9ab5150` |
| DWARF index (`ops/evidence/ps3_structs/index.tsv`) | — | recorded in its own header/run log |

The ELF is a **symbol oracle**, not a second build of the game: every name it gives still has to be
located in the PC binary. That is the rule the whole map lives or dies by.

## The two legs

**L1 — PS3/ELF leg.** The symbol exists in the debug info with the expected *owner type and layout*:
the DIE offset, its resolved name, its byte size and the member offsets that matter. Evidence form:
`index.tsv` row (cu, die_offset, name) + `ps3_query.py ... --die 0x...`.

**L2 — PC leg.** The counterpart is located in `AC4BFSP.exe` by an **independent** structural signal —
vtable shape, call shape, field offset, string/xref, or the decompiled body — never by name similarity.
Evidence form: `0x` address + `ac4-decomp\<addr>.c` line, or the IDB function.

**A row is a mapping only when L1 and L2 both hold.** One leg alone is labelled:

| label | meaning |
|---|---|
| `[PS3]` | PS3-only; useful, not a mapping |
| `[PC]` | PC-only; useful, not a mapping |
| `[MAP]` | both legs hold, both cited |
| `[CONFLICT]` | the two legs disagree — the row is a bug report, not a fact |

Names are never imported from the PS3 side into PC source without a `[MAP]` row. The PS3 binary is a
different build of a different architecture; a matching name is a hypothesis until L2 lands.

## Reprocedure (deterministic, no whole-file walks)

```
py -3.14 ops/tools/ps3_index.py                    # once; writes index.tsv + prints sha256
Select-String -Path ops/evidence/ps3_structs/index.tsv -Pattern "ComponentList"
py -3.14 ops/tools/ps3_query.py struct <name> --cu <n>   # member offsets for one CU
```

`ps3_query.py` used to raise `TypeError: 'ListContainer'` on DWARF-expression member locations and
printed nothing for definitions (their `DW_AT_name` lives on the declaration they point at). Both are
fixed; `ps3_index.py` exists so a question costs a grep, not a 376-second re-walk.

## What would falsify a row

- The "L2" match exists in a different function than the one the PS3 symbol describes (e.g. a thunk
  that only forwards).
- The field offsets disagree and no version/architecture explanation is recorded.
- The PC match depends on the repacked `D:\Games` exe (`54ca73af…`, D-021) rather than the pinned one.

Any of those demotes the row to `[CONFLICT]` and it must be written up, not quietly dropped.
