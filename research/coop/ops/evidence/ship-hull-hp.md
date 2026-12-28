> **STATUS: SUPERSEDED (2026-11-08)** — see `hull-hp-found.md`. This report stops at CANDIDATES-ONLY with no verified offset; the field is `GcLShip+0xD0` (current) / `+0xB4` (max). Keep it for the service-lookup mechanism and the probe list.

# Ship hull HP — evidence report (AC4BFSP.exe, pinned binary)

**Verdict: CANDIDATES-ONLY.** No symbol, RTTI string, or same-shape setter proves a ship/naval
health service on this binary. The disproved field `*(int*)(*(void**)(ship+0x5C)+0x84)` is **not**
replaced by any verified offset here; what this report delivers is the exact *service-lookup
mechanism* the ship health must live in, the concrete CRC candidate set, and a numbered list of
probes that would settle it.

Binary: `AC4BFSP.exe` sha256 `bc11ad7924e1eca7363ee86aa3332c05386d0a05896c0b7370131daee9ab5150`,
base `0x400000`, no ASLR. Decomp tree: `C:\Users\Administrator\ac4-decomp\` (one `.c` per function,
filename = uppercase hex VA). Tooling: `py -3.14` string scans over the tree (capstone available via
`ops\tools\pe_probe.py`); **no live probe was run in this session** (offline job).

Established facts taken as given, not re-derived: `*(ship+0x5C)+0x84` regenerates at +6/tick and is a
repair/physics value (`ref\AC4Coop\src\netstate.h`: "SOURCE UNRESOLVED"); ship vtable fingerprint
`0x01E4A128`; transform at `+0x10`.

---

## 1. Symbol sweep — naval health names are absent

Counted per pattern over all `*.c` (case-sensitive, simple substring, whole tree):

| pattern | files with a hit |
|---|---|
| `ShipHealth` | **0** |
| `NavalHealth` | **0** |
| `GcLNaval` | **0** |
| `ShipHealthData` | **0** (`ShipHealth` is a substring of it and scored 0) |
| `hull` / `Hull` | 31 files / 47 lines |

So the binary decomp has **no** retained class-name for `ShipHealthData` / `GcLNavalHealth`. Class
identity must be established structurally (CRC), not by name. The 47 `hull` hits are all unrelated:

- `hkgpConvexHull` (Havok geometry) — the bulk: `BBB810.c`, `BBBC00.c`, `BC1230.c`, ... (`"GeometryProcessing\\ConvexHull\\hkgpConvexHull.cpp"`, `hkgpConvexHull::`vftable'`). **Excluded**, physics.
- `8F0BD0.c:1069` `sub_8EF140((int)&unk_2578F00, 716, (int)"ShaderTestNgHull", 0);` — **excluded**, render shader.
- `C105B0.c:39`, `C10780.c:22`, `C10880.c:28` `= "StcheckHull"` — streaming/debug name, not health.
- **`15D6340.c:71`** `sub_986600(a2, "TYPE", "HULL ARMOR");` — the only gameplay-looking hit: a
  `TYPE`/`HULL ARMOR` key-value pair being registered. **Lead only, unverified** — this is plausibly
  ship-upgrade/armor *data* rather than the live hull pool.

No function in the tree builds a class descriptor from the string `"ShipHealth"` (consistent with
row 1: zero occurrences of the string anywhere, including as a literal).

---

## 2. The service pattern — and the CRC candidate set

### 2.1 What the CRC accessor actually is

`A1D0D0.c` (VA `0xA1D0D0`, size 11):

```c
int __thiscall sub_A1D0D0(void *this)
{
  return *(_DWORD *)((*(int (__thiscall **)(void *))(*(_DWORD *)this + 20))(this) + 20);
}
```

i.e. call virtual slot `vtable+0x14`, then read `*(ret + 0x14)`. That is the component's **class CRC**
(per-component type id). Every `GetService<T>` in the binary is `walk component array, compare
sub_A1D0D0(entry)`, so **CRC is the true type identity** — this is the seam to use.

### 2.2 `GetService<CSrvNPCHealth>` at `0x1371140` (quoted, size 80)

```c
void *__thiscall sub_1371140(_DWORD *this)
{
  if ( *(this + 22) )               // cached at 0x58
    return (void *)*(this + 22);
  v2 = *(this + 3);                 // entity/graph ptr at 0x0C
  v3 = *(void ***)(v2 + 112);       // component array at entity+0x70
  v4 = &v3[*(unsigned __int16 *)(v2 + 118)];   // count (u16) at entity+0x76
  if ( v3 == v4 ) { *(this + 22) = 0; return nullptr; }
  while ( sub_A1D0D0(*v3) != 1475276487 ) { if ( ++v3 == v4 ) { *(this + 22) = 0; return nullptr; } }
  v6 = *v3; *(this + 22) = v6; return v6;
}
```

Confirmed shape: cached lookup at `+0x58`, walk `[entity+0x70, entity+0x70 + u16@+0x76)`, compare CRC.

### 2.3 The ship/naval equivalent is one of a contiguous 13-function instantiation block

Scanning every `sub_A1D0D0(...) != <const>` comparison in the tree yields a tight cluster of
identically-shaped cached getters at **`0x1370C90`–`0x1371280`**. Each compares a *different* CRC:

| VA | file:line | CRC compared (unsigned dec) |
|---|---|---|
| `0x1370C90` | `1370C90.c:22` | 2035017382 |
| `0x1370CE0` | `1370CE0.c:22` | 1673440085 |
| `0x1370D80` | `1370D80.c:22` | 862711292 |
| `0x1370E20` | `1370E20.c:22` | 1588608236 |
| `0x1370E70` | `1370E70.c:22` | 1415013698 |
| `0x1370EC0` | `1370EC0.c:22` | 1534791178 |
| `0x1370F60` | `1370F60.c:22` | 1271254080 |
| `0x1371000` | `1371000.c:22` | 772694365 |
| `0x1371050` | `1371050.c:22` | 767172036 |
| **`0x1371140`** | `1371140.c:22` | **1475276487** (CSrvNPCHealth — given) |
| `0x1371190` | `1371190.c:22` | 1663621392 |
| `0x1371230` | `1371230.c:22` | 1799048071 |
| `0x1371280` | `1371280.c:22` | 140689636 |

A second, non-cached instantiation cluster exists at `0x133BC40` / `0x133BC90` / `0x133BD30`
(same CRCs 1415013698 / 2035017382 / 1673440085, `!=` form) — i.e. a plain (uncached) `GetService`
family. `133F0C0.c:17` also carries 1415013698.

**These 12 non-NPC CRCs are the candidate set for the naval/ship health service.** Which one is naval
health is **not determined** — nothing in the tree maps a CRC to a name (no `ShipHealth` string, §1).

### 2.4 Corroboration: the same CRCs appear in the generic entity "gather components" path

`155FA00.c` (`0x155FA00`, size 1929) is a large per-entity resolver that walks the *same* arrays and
breaks on CRC matches — `== 1475276487` at `155FA00.c:321` (NPC health) sits beside 20+ other CRCs in
one straight-line function. Quoted excerpt (`155FA00.c:318-341`):

```c
  v66 = *(void ***)(this + 112);
  for ( i16 = &v66[*(unsigned __int16 *)(this + 118)]; v66 != i16; ++v66 )
    if ( sub_A1D0D0(*v66) == 1475276487 ) break;      // NPC health
  ...
  for ( i17 = &v68[*(unsigned __int16 *)(this + 118)]; v68 != i17; ++v68 )
    if ( sub_A1D0D0(*v68) == -623133907 ) break;      // signed print of another component
  ...
  if ( sub_A1D0D0(*v81) == 786300038 ) break;
  if ( sub_A1D0D0(*v83) == -2024000444 ) break;
```

Two consequences:
1. Component arrays really are at **entity `+0x70` (ptr) / `+0x76` (u16 count)**, plus a second array
   at `+0x68`/`+0x6E` (`this+104`/`this+110`). Same layout as §2.2.
2. This path is **type-generic**, not naval: it proves NPC health is reached by CRC here, and that a
   ship entity carrying a health component would be resolved the *same* way. It does **not** name the
   naval CRC.

⚠ Cross-file CRC comparison needs sign normalisation: `155FA00.c` and `164C130.c` print negatives
(e.g. `-623133907`), while §2.3 prints unsigned. Normalise to 32-bit before matching.

Third file with the same comparison block: `164C130.c` (`0x164C130`, size 703, 148 lines) — includes
`== 1475276487` at line 79.

---

## 3. Setter shape — no sibling of `SetLife` exists on a ship path

`19FB4C0.c` (VA `0x19FB4C0`, size 50) — given as `CSrvNPCHealth::SetLife`, re-quoted verbatim:

```c
int __thiscall sub_19FB4C0(__int16 *this, int a2)
{
  bool v3; // sf
  int result; // eax
  v3 = sub_1BFF520(this) < 0;
  result = a2;
  if ( !v3 || a2 >= 0 )
  {
    *(this + 46) = a2;                 // int16 store at byte +0x5C
    if ( a2 < 0 )
      return sub_A014A0(dword_4E1CC40, 0);
  }
  return result;
}
```

Note `this+46` on an `__int16*` = **byte +0x5C** — the field the project had been reading as a
*pointer* (`*(void**)(ship+0x5C)`) is, on this class, an **int16 health counter**. That alone
explains the disproved read: dereferencing an int16 pair as a pointer yields garbage that happens to
traverse; the +6/tick behaviour lives at the pointed-to place, not here.

Exhaustive setter-shape scan (`int16`/negative branch + `sub_A014A0` death call, bodies < 3000 ch)
returned **exactly four** functions in the entire tree:

- `0x19FB4C0` — the int16 `SetLife` above.
- `0x10A9280` — float countdown at `+0x380`/`+0x380+0x10` (`*(float*)(v1+896) -= *(double*)(v1+824)`), not health.
- `0x1597910` — float at `+0x428` (`- a2`), resets to `1065353216` (1.0f) — a **timer/charge**, not health.
- `0x15EC780` — float at `+0x16C` clamped 0..1 — a **gauge/ratio**, not an int16 pool.

**Result: there is no second int16-store-plus-negative-death setter in the binary.** Therefore the
ship hull is *not* written by an identical sibling setter. Either (a) ships use the *same*
`CSrvNPCHealth`-shaped class/component that `0x19FB4C0` edits (i.e. one health service for both,
reached via a *different* CRC getter — see §2.3), or (b) hull HP is a float gauge in the
`0x15EC780` family, or (c) it is data-driven (`"HULL ARMOR"` at `15D6340.c:71`). (a) is the strongest
lead; (b)/(c) are unproven alternatives.

Filter caveat (disclosed): the scan keyed on the literals `a2 < 0` / `v3 < 0` plus `sub_A014A0`, so a
setter whose decompiler variable names differ *and* which lacks that death call would be missed.

---

## 4. How the ship object reaches the service

- Ship-entity constructor(s) confirmed by vtable store: `off_1E4A128` is written at exactly two sites —
  **`4FFE70.c:9`** and **`503330.c:5`**, both `*(_DWORD *)this = &off_1E4A128;`. These are the only
  two entry points that mint a ship entity, so a live probe of either ctor's `this` is the shortest
  path to the ship component arrays.
- From that `this`: component array `[*(this+0x70), u16@*(this+0x76))`; the health component is
  `sub_A1D0D0(entry) == <naval CRC>`, and the component's int16 pool sits at **`+0x5C`** (per §3).
- The service object itself is what the `0x1370xxx` getters return; the getter cache slot is `+0x58`
  of the *caller's* context object, and the getter needs a context whose `+0x0C` holds the entity.

**Correction to the dispatch's premise (UNPROVEN, but contradicted by usage):** `dword_4E1CC40` is
probably **not** a naval manager. Its 11 references are dominated by call/argument positions:
`114FAB0.c:230` `sub_9F1610(dword_4DE80AC, 0, (int)v43, dword_4E1CC40, dword_4E1CC40, (int)v37);`
and `19CA840.c:105` / `1C08590.c:108` `sub_9F1540(off_2A578B0, 0, (int)v5, dword_4E1CC40, dword_4E1CC40);`
— format-string/argument shape (one value passed twice, sibling `off_` handle first). It is also
*assigned* once, from a getter: `180F330.c:30` `dword_4E1CC40 = sub_9F17B0();`. Treat it as a global
context/string handle until proven otherwise; **do not** build the hull path on it.

---

## Verdict

**CANDIDATES-ONLY.** Proven in this session: the CRC-based service mechanism (§2.1–2.2), the
13-function getter block and its CRCs (§2.3), the component-array layout `+0x70/+0x76` (§2.4), the
int16-at-`+0x5C` shape of `SetLife` (§3), the two ship ctors (§4), and the **absence** of any
name-level naval-health symbol (§1). Not proven: **which** CRC is the ship/naval health service, and
whether ship hull HP is that int16 or a float/data value. Do not write a hull offset into
`ref\AC4Coop\src\netstate.h` on the strength of this document.

## UNPROVEN — what would settle each

1. **Naval health CRC identity.** Probe each of the 12 CRCs from §2.3: on a live ship entity, read the
   component array `[*(ship+0x70) … u16@*(ship+0x76))` and print `sub_A1D0D0`'s result
   (`*(*(vtbl+0x14)(entry) + 0x14)`) for every entry — the CRCs actually present on a ship collapse the
   candidate set. Then fire on a hull and see which component's `+0x5C` drops.
   *Settles it: a ship carrying exactly one of the 12 CRCs, whose `+0x5C` decreases on hull damage.*
2. **Reach the ship object.** Static probe the two ctors `0x4FFE70` and `0x503330`
   (`pe_probe.py 0x4FFE70 200`) to confirm which takes the `+0x10` transform / `m_IsOnShipEntity`
   role, then hook the ctor to capture `this`.
3. **`+0x5C` int16 vs float pool.** On the captured ship health component, watch `+0x5C` for one tick
   with no damage (must be **flat**, unlike the disproved field's +6/tick) and after a broadside
   (must drop, and only drop). *Settles whether §3's field is the real hull pool.*
4. **Death/branch semantics.** `0x19FB4C0` guards on `sub_1BFF520(this) < 0` before storing — decompile
   `0x1BFF520` to learn what gate that is (invulnerable? already-dead?); it decides whether a ship path
   can even reach the store.
5. **`"HULL ARMOR"` lead.** Decompile `0x986600`'s caller path from `15D6340.c:71` — if it registers a
   per-hull-type armor/max-HP table, hull **max** HP is data, and the runtime component only holds
   current HP. Would also explain the absence of a naval setter.
6. **`dword_4E1CC40` role.** Decompile `0x180F330` (init) and `0x9F17B0` (producer) before any code
   treats it as a manager.
