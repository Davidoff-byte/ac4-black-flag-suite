# Faction property access (index 1 = Allies, 2 = Enemies) — evidence report

Date: 2026-11-08. Offline only: no game launch, no source edits, no binaries touched.

## 0. Ground truth used (not re-derived here)

- Binary: `D:\SteamLibrary\steamapps\common\Assassin's Creed IV Black Flag\AC4BFSP.exe`
  sha256 `bc11ad7924e1eca7363ee86aa3332c05386d0a05896c0b7370131daee9ab5150` (re-verified this session,
  file length 45,056,040 bytes), PE32 x86, image base `0x400000`, sections:
  `.text` va 0x1000 vs 0x1A389F2 / raw 0x400, `.rdata` va 0x1A3A000 vs 0x90874A / raw 0x1A38E00,
  `.data` va 0x2343000 vs 0x26FEFE0 / raw 0x2341600, `.shared` 0x4A42000, `.tls` 0x4A83000, `.rsrc` 0x4A84000.
- PS3 DWARF `Faction_IDEnum` (DIE 0x4871695): `0 PINDX_FactionName, 1 PINDX_Allies, 2 PINDX_Enemies, 3 PCOUNT`;
  property ids `PID_Allies = 3463767382 (0xCE7B0FD6)`, `PID_Enemies = 3082777506 (0xB7C3E7A2)`.
- Decompiled tree `C:\Users\Administrator\ac4-decomp\` (128,340 `.c`, first line `// 0xADDR sub_ADDR size=N`).

## 1. Result up front

**No property-accessor was located, and two independent, exhaustive searches show why: the Faction
property ids and the property names "Allies"/"Enemies" are not present in the pinned executable in any
form that code could compare against.** Everything below that is positive is the *data path* the game
actually uses for a faction, which is a string-keyed property bag, not an index-1/index-2 table.

| Claim | Status |
|---|---|
| `0xCE7B0FD6` / `0xB7C3E7A2` appear as immediates or as data anywhere in the exe | **PROVEN ABSENT** |
| Strings `PINDX_Allies`, `PINDX_Enemies`, `FactionName`, `ALLIES`, `ENEMIES` exist in the exe | **PROVEN ABSENT** |
| A small function doing `cmp idx,3` (PCOUNT) then indexing a table by property id | **NOT FOUND** (4 candidates, all disproved — §4) |
| A Faction object carries its name string at `+8` | **Strongly supported** (§3), still labelled inference |
| Faction data reaches the rest of the engine as `{"FACTION" -> name}` key/value pairs | **PROVEN for 2 call sites** (§3) |
| How property index 1 and 2 are consumed at runtime | **UNPROVEN** |

## 2. Search 1 — the property ids are absent from the binary

Full-file byte scan of the pinned exe for the little-endian ids and their decimal text:

```
PID_Allies  0xCE7B0FD6  pattern d6 0f 7b ce -> 0 hits
PID_Enemies 0xB7C3E7A2  pattern a2 e7 c3 b7 -> 0 hits
```

Full-tree text scan of the decompiled sources for `3463767382|0xCE7B0FD6|3082777506|0xB7C3E7A2`
(case-insensitive, decimal and hex, all 128,340 files):

```
files matched: 0
```

So neither the PC code nor the PC data contains these ids. They are PS3-build constants; on PC the
property identity is **not** carried as an immediate and cannot be found by constant search.

## 3. Search 2 — what a Faction object actually is in the PC binary

### 3.1 `sub_986600` — the property-bag setter (call shape for all "FACTION" writes)

VA `0x986600`, size 365. Verbatim (trimmed, first 40 lines of body):

```c
// 0x986600  sub_986600  size=365
void __thiscall sub_986600(int this, char *Source, char *a3)
{
  int v3; // esi
  int v4; // edi
  int v5; // ebx
  const char *v6; // eax
  unsigned int v7; // eax
  unsigned int v8; // ecx
  int v9; // ecx
  char *v10; // edi
  char *v11; // ebx
  int v12; // eax
  char **v13; // esi
  char *v14; // eax
  char *v15; // eax
  int v16; // eax
  int v17; // eax
  char *v18; // [esp+0h] [ebp-8h] BYREF
  char *v19; // [esp+4h] [ebp-4h] BYREF

  if ( !a3 )
    a3 = "NULL";
  v3 = this + 4;
  v4 = *(_DWORD *)(this + 4);
  v5 = v4 + 8 * *(unsigned __int16 *)(this + 10);
  if ( v4 == v5 )
  {
LABEL_8:
    v18 = nullptr;
    sub_407A00(&v18, Source);
    v19 = nullptr;
    sub_407A00(&v19, a3);
    v7 = *(_DWORD *)(v3 + 4) & 0x3FFF;
    if ( (unsigned int)*(unsigned __int16 *)(v3 + 6) + 1 > v7 )
    {
      if ( v7 >= 0x18 )
        v8 = (*(_DWORD *)(v3 + 4) & 0x3FFFu) / 3 + (*(_DWORD *)(v3 + 4) & 0x3FFF);
      else
        v8 = v7 + 4;
      sub_983530(v3, v8, dword_4DD5EE0);
    }
    v9 = *(_DWORD *)v3;
    v10 = v19;
    v11 = v18;
    v12 = *(unsigned __int16 *)(v3 + 6) + 1;
    *(_WORD *)(v3 + 6) = v12;
    v13 = (char **)(v9 + 8 * v12 - 8);
    if ( v9 + 8 * v12 != 8 )
    {
      *v13 = nullptr;
      v14 = v11;
      if ( !v11 )
        v14 = (char *)byte_1E3E570;
      sub_407A00(v13, v14);
      v13[1] = nullptr;
      v15 = v10;
      if (
```

Facts read off the body (not inference): the container is `this+4`; entry stride is **8 bytes**
(`8 * *(u16*)(this+10)`, `8 * v12 - 8`); each entry holds key at `[0]` and value at `[1]` after
`sub_407A00` string duplication; capacity mask `& 0x3FFF`; growth via `sub_983530`.
⇒ **call shape `setter(bag, key_string, value_string)`**, i.e. a *string-keyed* name/value bag.

### 3.2 Site A — `sub_15DF6E0` (VA `0x15DF6E0`, size 348): faction name pulled out of an object at `+8`

Verbatim, relevant slice (lines 40–52 of the file, verbatim text):

```c
  v13 = sub_133A4C0(a4);
  if ( v13 )
  {
    v14 = *(char **)(v13 + 8);
    if ( !v14 )
      v14 = (char *)byte_1E3E570;
    sub_986600(a2, "FACTION", v14);
  }
  v15 = a3;
  if ( a3 )
  {
    v16 = sub_80AC30(dword_2AC40F4, (unsigned int)a3);
    (*(void (__thiscall **)(_DWORD, char *, int))(**(_DWORD **)dword_2AC40F0 + 20))(*(_DWORD *)dword_2AC40F0, v15, v16);
  }
```

### 3.3 Site B — `sub_1070CA0` (VA `0x1070CA0`, size 976): same shape, with an "INVALID" fallback

Verbatim, lines 55–79:

```c
  v12 = *(_DWORD *)(a4 + 36);
  if ( v12 )
  {
    v13 = *(char **)(v12 + 8);
    if ( !v13 )
      v13 = (char *)byte_1E3E570;
    sub_986600(a3, "FACTION", v13);
  }
  else
  {
    v32 = nullptr;
    sub_407A00(&v32, "INVALID");
    v14 = v32;
    if ( !v32 )
      v14 = (char *)byte_1E3E570;
    sub_986600(a3, "FACTION", v14);
    if ( v32 )
    {
      v15 = sub_80AC30(dword_2AC40F4, (unsigned int)v32);
      (*(void (__thiscall **)(_DWORD, char *, int))(**(_DWORD **)dword_2AC40F0 + 20))(
        *(_DWORD **)dword_2AC40F0,
        v32,
        v15);
    }
  }
```

Reading of both sites: `byte_1E3E570` is used as the empty-string fallback wherever a `char*` may be
NULL (it is reached from two independent functions with the same guard), so a NULL name is reported as
`""`. `sub_133A4C0(a4)` in Site A and `*(_DWORD *)(a4 + 36)` in Site B are two ways the caller obtains
the same kind of pointer, and in both cases `*(char**)(obj + 8)` is what gets published as `"FACTION"`.

**INFERENCE (labelled):** a Faction object's *name* is a `char*` at **offset +8**, i.e. the only member
of the object that both sites touch. This is consistent with `PINDX_FactionName = 0` being the first
property, but note the offset is 8, not 0 — an object header (`vtable`/refcount) precedes it.

### 3.4 `sub_1C6FA90` (VA `0x1C6FA90`, size 39) — "FactionSelector" presence test

Whole function, verbatim:

```c
// 0x1C6FA90  sub_1C6FA90  size=39
char __thiscall sub_1C6FA90(_DWORD *this)
{
  const char *v1; // eax

  if ( ((*(int *)(*(this + 8) + 8) >> 31) & *(_DWORD *)*(this + 8)) != 0 )
    return 1;
  v1 = sub_A03540();
  sub_A2A8D0("%s does not have a FactionSelector set up", v1);
  return 0;
}
```

This is the only place in the tree whose text says a faction selector is missing; it proves the engine
has a per-entity **FactionSelector** object obtained through `*(this + 8)` (offset +32 on a `_DWORD*`
this) and that a null/lazy slot is an error path. It does **not** read Allies/Enemies.

## 4. Search 3 — the "cmp index, PCOUNT=3 → table" accessor: not found

Whole-tree scan over all 128,340 `.c` files for a small function (≤1100 bytes of C) containing a
bounds test against 2/3 (`a2 > 2`, `a2 >= 3`, `(unsigned int)a2 > 2`, …) **and** a data-table access
(`dword_` / `off_`):

```
candidates: 4
```

All four are disproved by reading them:

| File | VA | Size | Why it is not the accessor |
|---|---|---|---|
| `1D51FA0.c` | 0x1D51FA0 | 162 | `if (a2 >= 1.5707964)` — float angle clamp; writes `*(v8+1860)`. Not integer index. |
| `59C090.c` | 0x59C090 | 264 | `if (a2 >= 2) return 0;` — 11-argument placement/AI query with `__m128` params, calls `sub_597BD0`/`sub_594D80`. Not a property read. |
| `59C1A0.c` | 0x59C1A0 | 189 | Same family, `a2 >= 2` early-out, `sub_597BD0`/`sub_58A8A0`. Not a property read. |
| `73A090.c` | 0x73A090 | 150 | `a2 < 2.5 && a2 >= 1.4`, `a2 > 3.3` — distance test on floats. Not an index. |

A wider net (any `cmp ..., 3` in disassembly) was **not** run: without either the property ids or the
property names in the image there is no way to *recognise* the target function among the many
three-way switches in a 27 MB `.text`, and the dispatch forbids stating an identification that is not
proven. Two narrower, cheap checks that *were* run and came back empty are listed in §5.

## 5. Corroborating negative evidence (all exhaustive, not sampled)

| Search | Scope | Result |
|---|---|---|
| `0xCE7B0FD6` / `0xB7C3E7A2` bytes | whole exe | 0 hits |
| same, decimal or hex text | whole decomp tree | 0 files |
| `"PINDX_Allies"`, `"PINDX_Enemies"`, `"FactionName"` | whole exe | 0 hits |
| `"ALLIES"`, `"ENEMIES"` (NUL-delimited property keys, the style `sub_986600` takes: `"NAME"`, `"FACTION"`, `"ARCHETYPE"`, `"SHIPTYPE"`, `"SHIPAITYPE"`) | whole exe | 0 hits (whereas `"FACTION"` → 1 at VA 0x2691974, `"NAME"` → 1 at 0x269190C, `"ARCHETYPE"` → 1 at 0x26DA608) |
| `"Allies"` (case-sensitive) | whole exe | 2 hits, both non-property: `::CHR_Allies` tag at 0x1E8351A, `Nuke Allies` cheat at 0x26BCCE9 |
| `"Enemies"` | whole exe | 3 hits: `::CHR_Enemies` tag 0x1E8350A, `FightManagerEnemiesOverFlowEvent` 0x26B6EBC, `Nuke Enemies` 0x26BCCF5 |
| dword pointer to the bare `"Faction"` string at VA 0x26F636C | whole exe | **0 references** — it lives inside a packed name blob (neighbours `"Fort Tower Manager"`), not a type registry entry that code looks up by name |
| `Faction`-family identifiers in the decomp tree | whole tree | 13 files only, all gameplay tags/cheats: `1070CA0.c`, `13D2CB0.c` (`"Nuke Enemies"`/`"Nuke Allies"` cheat registration), `1622D70.c` (`FACTION_HIRE`), `1223620.c` (`MARKER_FACTION_ADD`), `15DF6E0.c`, `1906A00.c` (`"faction hired"`), `1BA16A0.c`, `1BD94C0.c`, `1BD96E0.c`, `1BD9A30.c`, `1BE2540.c`, `1BE25E0.c` (`FACTION_USE` / `SUB_...`), `1C6FA90.c` |

Note the shape of the negative: the same binary *does* contain the sibling property keys `"NAME"`,
`"FACTION"`, `"ARCHETYPE"`, `"SHIPTYPE"`, so the absence of `"ALLIES"`/`"ENEMIES"` is a real absence of
those keys from this build, not a failed search.

## 6. UNPROVEN (do not build on these)

1. **The address of any property accessor for a Faction object.** None identified; nothing in this
   report is a candidate VA for it.
2. **How index 1 and 2 are consumed.** No evidence found that this binary ever indexes a Faction object
   by integer property index. The `sub_986600` bag is keyed by *string*, and neither `"ALLIES"` nor
   `"ENEMIES"` exists as a key in the image.
3. **Whether the PC build uses `Faction_IDEnum` at all.** The ids `PID_Allies`/`PID_Enemies` are absent
   from the image in every encoding tried, so their presence in the PS3 DWARF is not transferable to
   this binary by value. *Untested hypothesis:* the PC reflection data may be shipped in the `.forge`
   data files instead of the exe (would explain ids and names both being absent); this was not checked.
4. **The identity of the object at Faction `+8`.** "It is the faction name string" is an inference from
   two call sites passing it to `sub_986600(..., "FACTION", ...)`; the field's declared type was not
   recovered from any type info in the PC image.
5. **`sub_133A4C0` semantics.** Only observed as "given `a4`, returns a pointer whose `+8` is passed as
   the faction name"; its id-vs-pointer argument and return type are not proven.
6. **`byte_1E3E570` == empty string `""`.** Inferred from being the NULL-name fallback at every site; the
   byte content at that VA was not read.
7. **Whether `sub_1C6FA90`'s `this+32` FactionSelector is the same object class** as the faction pointer
   in §3.2/§3.3. Not established.

## 7. Reproduction

Not executed this session — the reads above were done with an equivalent Python PE walker. These are
the `pe_probe.py` commands to re-take the same numbers (run from `projects\assassins-creed\bf-coop`):

```
py -3.14 ops\tools\pe_probe.py 0x986600 8 --bytes      # bag setter prologue
py -3.14 ops\tools\pe_probe.py 0x15DF6E0 8 --bytes
py -3.14 ops\tools\pe_probe.py 0x1070CA0 8 --bytes
py -3.14 ops\tools\pe_probe.py 0x1C6FA90 8 --bytes
```

Whole-file scans were done with a Python PE walker (same section table as `pe_probe.py`, sha256 checked
against the pinned hash before reading); the two textual scans over `C:\Users\Administrator\ac4-decomp`
walked all 128,340 `.c` files.
