# Hull HP — the oracle, defined before the search (2026-11-08)

## Why this file exists

Between 19:20 and 19:45 on 2026-11-08 the hull-HP search ran on memory diffs: watch 65 KB of ship
memory, hit a ship, read the changed dwords. That produced 818 "one-directional movers" and no
verified field. **Discovery by resemblance is not evidence.** It is the same failure mode that
produced the disproved `*(ship+0x5C)+0x84`. Those diffs are **withdrawn as evidence**; they are not
candidates, and no offset from them may enter the mod.

The rule this restores: the binary defines what the field is; the live probe only *confirms or
refutes a prediction*. A probe never gets to nominate a field.

## What "hull HP" must mean, operationally

Let `H(ship)` be a 32-bit location, on data reachable from a ship, that satisfies **all** of:

| # | Property | Test |
|---|---|---|
| P1 | **Stable** | Whatever a ship's value is, it does not drift across 30 s of idle gameplay with no combat. Observing any change with no damage event refutes it. |
| P2 | **Causal write** | The write is reachable from the damage path: a decompiled function that applies cannon/volley damage writes `H`, and the write site is recorded as a spine unit with a receipt. |
| P3 | **Quantised** | Two identical single-cannonball hits on the same ship produce **the same delta**, within one integer unit. A value that moves by varying amounts is not hull HP. |
| P4 | **Floor + sink** | When `H` reaches its floor, the ship enters its sinking sequence; forcing `H` to the floor (write test) starts that sequence. |
| P5 | **Cross-instance equal** | Two freshly spawned ships of the same archetype start at the same `H`. |

**PASS** = P1–P5 all hold for one location, reproduced on two different ships in two separate runs.
**FAIL** = any one of them fails. There is no "probably", no "looks like", no "close enough".

P4 is the strongest available signal and the cheapest to make machine-checkable: a write test that
changes observable game behaviour needs no human judgement about "does this look like health".

## Receipt requirement

`H` may not be used in `phase1.cpp` until:

1. the write site is decompiled and quoted;
2. a `decomp/receipts/<addr>.json` exists and `decomp.py check` re-derives it;
3. a unit for it is present in `decomp/units.json` (the spine gate fails the commit otherwise);
4. the live probe below has recorded PASS for P3 and P4.

## Instrument roles (corrected)

| tool | role | allowed use |
|---|---|---|
| `class_census.py` | **evidence** | id → name → base → size, machine-checked by re-deriving `crc32(name)`. Already a verified artifact (3,542 descriptors). |
| `decompile` / `xrefs_to` | **evidence** | the only source of a candidate field: a quoted write site. |
| `memdiff.py` / `peek.py` | **verification only** | point them at a *predicted* address and record PASS/FAIL for P1–P4. Never read their output to discover a field. |
| `ship_xdiff.py` | **verification only** | confirm P5 on a predicted field. Same restriction. |

## Status

- P1–P5: **not demonstrated for any location.**
- Candidate fields: **none.** The earlier ones are closed: `*(ship+0x5C)+0x84` (regenerates),
  `WatercraftAttributes` (0xC4, fully watched, zero deltas), `ShipPhysicComponent` (0x8C0, fully
  watched, only buoyancy/transform churn), naval health bar path (reads a static band-threshold
  object, 33/66).
- Next: the write site. `ShipHealthCondition` / `ActionShipDamage` / the volley damage application
  are the only places a hull value can be written, and each must be decompiled, not guessed.

## Addendum 2026-11-08 20:0x — what the decompiled `ShipHealthCondition::Evaluate` actually says

`C:\Users\Administrator\ac4-decomp\1913100.c` (full body, `sub_1913100`, size 273) is decisive about
semantics, and it also caught a bug in the probe before it ever ran on a live ship:

```c
case 3:
  v7 = (*(int (__thiscall **)(int *))(*a1 + 92))(a1);        // target
  v3 = sub_1038330(v7, 0);
  if ( v3 ) {
    v14 = ((double (__thiscall *)(int))*(_DWORD *)(*(_DWORD *)v3 + 436))(v3);   // 436 = 0x1B4
    LOBYTE(v3) = (*(int (__thiscall **)(int *, _DWORD))(v8 + 104))(a1, LODWORD(v14));  // 104 = 0x68
  }
case 4:
  v11 = ((double (__thiscall *)(int, int))*(_DWORD *)(*(_DWORD *)v3 + 440))(v3, a2);  // 440 = 0x1B8
  if ( v11 <= 0.0 ) v12 = 0;
  else v12 = ((double (__thiscall *)(int))*(... + 436))(v10) / v16 * 100.0;      // 0x1B4 / 0x1B8 * 100
```

Verified conclusions:

- **slot `0x1B4` = current health**, used raw as the comparison operand (case 3).
- **slot `0x1B8` = maximum health**, used as the denominator to produce a percentage (case 4), and it
  takes an **extra argument** (`a2`, from `edi`).
- `dword_1E42324` in the disassembly is `0x42C80000` = **100.0f**, read from the image at
  `0x1E42324` — so the scale is percent, and health itself is an absolute number, not 0..1.
- **The probe must not call slot `0x1B8`.** 0x1B4 is called as `(__thiscall)(obj)`; 0x1B8 is called
  with a second argument. Without knowing whether it ends in `ret` or `ret 4`, calling it with the
  wrong arity can unbalance the stack. T36 was corrected to call only `0x1B4` before any live run.
- Still UNPROVEN: the class of the object `sub_1038330` returns, and the write site (P2).

## Addendum 2 — the two candidate stores are ruled out (2026-11-08, `ship-health-write-site.md`)

- **`GcLNavalHealth`** (id `62DE8EDD`, size `0x1B0`, ctor `0xFAE5D0`): the only floats anywhere in
  it are `+0xE8 = 30.0f` and `+0xEC = 40.0f`; everything else is containers/sub-objects. Its
  serializer `0xF8EB00` hydrates it from a byte stream with a per-field class-descriptor table —
  i.e. it is **`.forge`/settings data, not a runtime health pool**. `xrefs_to 0xFAE5D0` = 0, its id
  appears in **zero** of the 128,340 decompiled files, and the live ship's 23 components contain
  neither it nor `CSDamage`.
- **`CSDamage`** (id `0x77A2...`, size `0x98`, ctor `0x1137370`): **no float store anywhere in the
  constructor**; it is a damage-event sink.
- **A plausible wrong answer removed:** the ship entity vtable `0x1E4A128`'s `+0x1B4`/`+0x1B8` slots
  are `0x4F7E30` / `0x502CF0`, which are **stream serializers**, not the health getters. So the
  entity vtable is a data-side class and must not be used for the getter.
- P2 (**the write site**) remains **OPEN**. The check that settles it is recorded: break on
  `0x1913100` case 4 during a broadside, take the `ecx` whose `vtbl+0x1B4` is called, and walk that
  class descriptor.

Static work on P2 is now exhausted for the currently named candidates: no further reading can
name the field without either (a) one live `[ShipHP]` snapshot (`obj` + `vt`), or (b) that
breakpoint. Both are verification, and both are allowed by this oracle.
