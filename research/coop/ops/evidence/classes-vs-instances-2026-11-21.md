# Registration vs. instantiation — why the census sees 12 `GcL*` classes and not 118 (2026-11-21)

STATIC ONLY. Binary: `ref/ida/AC4BFSP.exe.i64` (`AC4BFSP.exe`, imagebase `0x400000`), opened via the
`ida` MCP server (idalib), session `717f3d6b`, closed and saved after the pass. Nothing was built or run.

**Question.** `ops/evidence/class-info-map.tsv` carries ~118 `GcL*` classes; the live census found only 12
instantiated (`GcLShip` 9, `GcLShipNavigation` 35, `GcLDockingLocation` 8, `GcLCollectable` 8,
`GcLHarpooning` 7, `GcLInteract` 6, `GcLMiniFight` 3, `GcLEntice` 2, `GcLHealth` 2, `GcLBoardingBattle` 1,
`GcLMCPlayerGoto` 1, `GcLMilitaryTrap` 1) and `GcLNavalFort` **0**.

**Verdict: "registered type with no instance", not "class absent / different".** `GcLNavalFort` is a fully
formed class — descriptor, vtable, name literal, crc32 class id, size, ctor thunk, dtor, clone slot — and
**not one instruction in `.text` ever constructs it**. The only route to an instance is the polymorphic
clone slot invoked from the coordinator clone (`AbstractGameplayCoordinator` vtable slot 3 = `0x59B8C0`),
whose template must already hold a `GcLNavalFort` in `+0x64`. Forts are therefore *data*, not code: no
fort archetype/coordinator record was instantiated in the sampled world.

---

## 1. Registration — bytes

### 1.1 Class-info descriptor `0x02A18520`

```
02A18520  60 7d a1 02   00 00 00 00   00 00 00 00   88 af 6f 02
02A18530  7e 10 e3 7f   b8 71 c8 df   d8 03 00 00   00 00 00 00
02A18540  00 00 00 00   00 00 00 00   00 00 00 00   00 00 00 00
02A18550  ff 7f ff 7f   00 fd 89 01   00 00 00 00   00 00 00 00
```

| off | dword | meaning | how verified |
|---|---|---|---|
| `+0x00` | `0x02A17D60` | untyped pointer (not a C string — `get_string` → "No string at address") | read bytes |
| `+0x0C` | `0x026FAF88` | **name pointer** → literal `"GcLNavalFort"` | `find(type:string,"GcLNavalFort")` → exactly one hit, `0x026FAF88` |
| `+0x10` | `0x7FE3107E` | base class id = `crc32("GcLAbstract")` | computed crc32, exact match |
| `+0x14` | `0xDFC871B8` | own class id = `crc32("GcLNavalFort")` | computed crc32, exact match (tsv column 3 = 3754455480 = `0xDFC871B8`) |
| `+0x18` | `0x000003D8` | instance size (984 bytes) — matches tsv `0x3D8` | read bytes |
| `+0x2C/+0x2E` | `0x7FFF/0x7FFF` | range pair, as for every class in the map | read bytes |
| `+0x30` | `0x0189FD00` | **factory/ctor thunk** (previously "not read") | read bytes + disasm |

The class-id↔name relationship **holds**: 2/2 crc32 values in this record resolve exactly
(`GcLNavalFort` → `0xDFC871B8`, `GcLAbstract` → `0x7FE3107E`). Rule 10 satisfied for this descriptor.

### 1.2 Vtable `0x026FD400` — in `.rdata`

`disasm 0x026FD400` reports `segment: ".rdata"`. First dwords:

```
026FD400  b0 cf 89 01   70 3a 24 01   20 cb 88 01   30 20 8a 01
026FD410  70 3a 24 01   c0 70 87 01   80 77 6c 00   f0 ea 87 01
```

* slot 0 `+0x00` = `0x0189CFB0` — scalar deleting destructor (`55 8B EC 56 8B F1 E8 …; test byte [ebp+8],1; call operator delete`).
* slot 1 `+0x04`, slot 4 `+0x10`, slot 10/11 `+0x28/0x2C`… = `0x01243A70` = `nullsub_25` (inherited empty hooks).
* slot 2 `+0x08` = `0x0188CB20`.
* **slot 3 `+0x0C` = `0x018A2030` = `Clone`** — the only construction route (§3).

### 1.3 Registration record (single pointer to the descriptor)

`xrefs_to 0x02A18520` → **1 xref, data, `0x02A12C4C`** (no function). Bytes around it:

```
02A12C40  04 00 00 00   50 6c 88 01 | f8 2b a1 02   20 85 a1 02
02A12C50  50 f1 e1 04   54 f1 e1 04   58 f1 e1 04   5c f1 e1 04   … (24 × 0x04E1F15x … 0x04E1F1AC)
02A12CBC  e8 2a a1 02 | a8 24 a1 02 | 28 29 a1 02 | e8 26 a1 02 | …  (a contiguous block of class-info pointers)
```

So the record at `0x02A12C40` is `{ 4, 0x01886C50, 0x02A12BF8, 0x02A18520, 24 × dword_4E1F15x }`, followed
immediately by a contiguous array of class-info pointers — i.e. **static class-registration/reflection
metadata**, not a spawn/layout table. `0x04E1F15x` is BSS-side state of unknown role — `[UNPROVEN]`.
The record itself has 0 xrefs (`xrefs_to 0x02A12C40` → none), so how it is consumed at runtime is
`[UNPROVEN]`; the contiguous class-info array after it is the obvious lookup surface.

---

## 2. Xref table — nothing constructs the fort

| target | what it is | xrefs | detail |
|---|---|---|---|
| `0x026FD400` | vtable | **2, both code** | `0x189CACF` in the ctor `sub_189CAC0` (`*this = &off_26FD400`); `0x1897ECD` in `sub_1897EC0` (re-init/dtor body, same store). Both are the class's **own** functions. |
| `0x02A18520` | class-info | **1, data** | `0x02A12C4C` (registration record, §1.3). **Zero code xrefs** → no instruction in `.text` loads the class-info address. |
| `0x0189CAC0` | real ctor | **2, code** | `0x189FCB8` (in the allocate thunk `0x0189FC90`), `0x189FD07` (in the in-place thunk `0x0189FD00`). Both are the class's own thunks. |
| `0x0189FC90` | **allocate + construct thunk** | **0** | `mov eax,[4DD5EE0]; push 8; push 3D8h; call sub_A085B0; push 0x3D8,8; call sub_4061F0; test eax,eax; mov ecx,eax; jmp sub_189CAC0` — allocates exactly `+0x18 = 0x3D8` bytes and constructs in place. Nothing calls it. |
| `0x0189FD00` | **registered factory thunk** = class-info `+0x30` | **0** | `push ebp; mov ebp,esp; mov ecx,[ebp+8]; pop ebp; jmp sub_189CAC0` — in-place construct on a supplied buffer (the `sub_A38120` path). Nothing calls it either. |
| `0x0189CFB0` | deleting dtor (slot 0) | **1, data** | `0x026FD400` (vtable slot 0) — self-reference only. |
| `0x018A2030` | `Clone` (slot 3) | **1, data** | `0x026FD40C` (vtable slot 3) — self-reference only, i.e. reachable **only** through virtual dispatch. |

**Answer to item 2:** there is **no call site that constructs `GcLNavalFort`** — not by name, not by
class-info address, not by thunk. Construction exists only as (a) the generic factory `sub_A38120(ci,0)`
reached by a class-id lookup (which would then call `+0x30 = 0x0189FD00`), and (b) the clone slot
`0x018A2030` reached through `sub_411870`. Both are *dispatch*, not call sites. For an uninstantiated
class the clone slot is dead because no template object exists to be cloned.

---

## 3. Instantiation is data-driven, not code-driven

Chain (the first four links were established in `gameplay-coordinator-2026-11-21.md`; the fort-side
links are re-verified here):

```
archetype / entity instantiation  (per-entity template data)
  -> GameplayCoordinatorComponent::Clone        (0x7A35D0, vtable slot 3)
     -> sub_411870(comp+0x60, templateCoord, ctx)
        -> AbstractGameplayCoordinator::Clone   (0x59B8C0, vtable slot 3)
           -> sub_411870(coord+0x64, templateCoord+0x64, ctx)      /*0x59B8DE*/
              -> *dst = src->vtbl[3](src, 0, ctx) -> GcLNavalFort::Clone (0x018A2030)
```

* `sub_59B8C0` sets `*(a2+100) = *(*this+25)` through `sub_411870` at `0x59B8DE`; the source is the
  **template coordinator**, not a name/crc lookup. There is no code path that says "spawn a naval fort".
* `GcLNavalFort::Clone` `0x018A2030` has exactly one reference in the whole image: the dword at
  `0x026FD40C` (its own vtable slot 3). Its reachability is conditional on somebody calling
  `sub_411870` for that slot, which requires a live `GcLNavalFort` to clone **from**.
* The only way the *first* fort comes into being is the generic factory `sub_A38120(classInfo, 0)`:
  allocate `classInfo->+0x18` (`0x3D8`) and call `classInfo->+0x30` (`0x0189FD00`). That requires
  holding the class-info pointer `0x02A18520` — whose **code** xref count is 0. The pointer must therefore
  arrive from the registration table by **class id `0xDFC871B8`** (deserialize / class-id resolve).
  Which walker performs that lookup is `[UNPROVEN]` (unchanged from the coordinator pass).

**Data table that names `GcLNavalFort` as a logic class: NOT FOUND.** What exists is (i) the class-info
descriptor + its registration record (§1.1, §1.3), and (ii) the name literal `"GcLNavalFort"` at
`0x026FAF88`, which occurs **exactly once** in the image and whose only pointer is descriptor `+0x0C`.
`[UNPROVEN]`: whether any region/scene/archetype table also points at `0x026FAF88` or at `0x02A18520` —
IDA records no xref to the literal because the descriptor dword is untyped, and no xref at all to the
registration record, so neither a pointer sweep nor a scan call site could be exhibited. Everything the
fort's data side is bound by crc32/class-id, never by name.

---

## 4. Quantification — registration ≠ instantiation, generally

**Method.** From `ops/evidence/class-info-map.tsv`, took every row whose class name starts with `GcL` and
has a declared instance size → **92 distinct concrete `GcL*` vtables** (the tsv has 137 rows containing
`GcL`, the extra rows being `GcLAbstract` base rows and size-less `GcL*Event` request types). For all 92:
`xrefs_to` on the vtable, classifying a ref as code if address `< 0x02000000` (validated: code lives in
`0x0Fxxxxx–0x1Cxxxxx`, `.rdata` starts at `0x026Fxxxx`, `.data` at `0x04Exxxxx`). For each, resolved the
ctor as the function containing the first code ref and took `xrefs_to` on that function (60 resolved).

**Result.**

| metric | value |
|---|---|
| concrete `GcL*` vtables swept | 92 |
| have **≥1** code reference from `.text` (i.e. compiled ctor + dtor exist) | **92 / 92** |
| have **zero** code references | 0 |
| ctors resolved for a caller count | 60 |
| of those, **exactly one** xref — their own factory/in-place thunk or their own vtable dword | **55 / 60** |
| of those, 4–16 xrefs (shared group/abstract helpers, e.g. `0x14699C0` 16, `0x1045430` 13, `0xFC7500` 7, `0x10A86E0` 6, `0x14E4D40` 4) | 5 / 60 |
| `GcLNavalFort` references from *gameplay logic* | **0** |

Reading: **every** `GcL*` class is compiled in — registration is complete for all of them, and none is
"absent". What distinguishes live classes from dead ones is not the presence of code but the presence of a
*template object* in some coordinator/archetype. A `GcL*` ctor's only inbound edge in the common case is
its own registered thunk, and that thunk's inbound edge is nothing at all (the class factory dispatches to
it). This is exactly the shape expected of a type registry: N types registered, M ≪ N ever instantiated,
and the instantiation decision lives in data.

**Positive control for the xref machinery (rule 1):** `xrefs_to 0x026FD400` returns 2 hits, both
matching the disassembly (`mov [reg], offset off_26FD400` at `0x189CACF`, `0x1897ECD`). The sweeps above
therefore *can* return non-empty, and the `find(type:"code_ref")` interface, which returned 0 for all 92
targets including the two above, is the broken instrument — **all numbers above come from `xrefs_to`,
never from `find(code_ref)`.**

**Positive control for "instantiated ⇒ has a ctor":** `GcLShip` (live, n=9) vtable `0x026A34E8` → code
refs at `0x121E8EC` (`sub_121E8E0`, its ctor writing the vptr) and `0x122430D`; its ctor's single caller
`sub_1224C20` (`0x21` bytes: alloc + construct thunk) is itself referenced **only** by a data dword at
`0x026A34E8`. Same shape as the fort — the class is *registered*, and it is live only because entities of
its archetype were spawned.

---

## 5. Plain answer

**Why 12 and not 118.** `GcL*` classes are gameplay-logic objects owned by a
`GameplayCoordinatorComponent`. Nothing in the executable ever says "create a `GcLNavalFort`": the class
is only ever reached by (a) a class-id/class-info lookup through the generic factory `sub_A38120`, or
(b) a **clone of a live template object** held in `coordinator+0x64`. Both inputs are data. The 118
classes are 118 *registered types*; the 12 live ones are the 12 whose templates were present in the
instantiated archetypes/spawner records of whatever region the census ran in. That region contained ships,
navigation, docking locations, collectables, harpooning, interactables, minifights, entice, health,
boarding-battle, player-goto and a military trap — and no fort coordinator. So `GcLNavalFort` is
`registered, ctor compiled, zero call sites, zero instances`, i.e. the class is present and healthy and
simply never asked for.

**What would have to be true for a `GcLNavalFort` instance to exist** (each step named at the strength the
evidence supports):

1. **Region/scene streamed in** that carries fort data — `[UNPROVEN]` which table/scene record keys the
   fort's `CoordinatorSpawnerEntry`; the walker of `CoordinatorSpawnerEntry::m_Container` that calls
   `ICoordinatorSpawner` is still unidentified (unchanged negative from the coordinator pass).
2. **A fort archetype/spawner record actually instantiated**, whose coordinator *template*
   (`GameplayCoordinatorComponent` template) already holds a `GcLNavalFort` in `+0x64` — otherwise
   `sub_59B8C0` clones `null` and the entity has no fort. H1 of the coordinator doc.
3. **The prototype produced once**, via class-info `0x02A18520` + factory `+0x30 = 0x0189FD00`
   (allocate `0x3D8`, construct) — i.e. class-id `0xDFC871B8` resolved through the registration table.
   No `.text` code holds that class-info address, so this can only be a deserialize/lookup path.
4. **Optional:** a mission/action activating it — the fort's own `Statechart` overrides (vtable
   `+0x50 = 0x00669BB0`, `+0x54 = 0x006537B0`, `+0x58/0x5C = 0x0064AAC0/0x0064AAE0`) are only reached once
   the object exists; they do not bring it into being.

Consequence for the port/mod: a fort cannot be "activated" on an entity whose coordinator template has no
fort (matches the coordinator doc, §6). To get one, either an authored fort archetype must be instantiated,
or the template's `+0x64` must be set to a constructed `GcLNavalFort` (class-id `0xDFC871B8`, size `0x3D8`)
before the coordinator is cloned — and that insertion point is still `[UNPROVEN]` code.

---

## 6. Corrections to `gameplay-coordinator-2026-11-21.md`

1. **§9, line 403–405 — resolved.** `GcLNavalFort` class-info `0x02A18520` `+0x30` is **`0x0189FD00`**
   (in-place ctor thunk: `mov ecx,[ebp+8]; jmp sub_189CAC0`), not "not read". A prototype **can** be
   built from class-info: `sub_A38120(0x02A18520, 0)` allocates `0x3D8` and calls that thunk. The
   remaining `[UNPROVEN]` is narrower: which code supplies the class-info pointer to `sub_A38120` (no
   `.text` instruction loads `0x02A18520`; the descriptor's only pointer is the registration record at
   `0x02A12C4C`).
2. **Additional structural fact** (extends §9): the fort also has a *second*, redundant
   allocate-and-construct thunk at `0x0189FC90` that pushes `0x3D8`, calls `sub_A085B0`/`sub_4061F0` and
   jumps to the ctor. It has **0 xrefs**, as does the registered `+0x30` thunk. Both existing construction
   entry points are unreferenced — that is the byte-level form of "registered but never instantiated".
3. **§2/§3 confirmed, no correction needed:** clone slot = vtable `0x026FD40C` = `0x018A2030`, with exactly
   one reference in the image (that same dword). The claim that the fort is born only inside the
   coordinator clone stands.

---

## 7. Negative claims — METHOD / COVERED / NAMES (rule 6)

| claim | method | covered | names |
|---|---|---|---|
| No `.text` call site constructs `GcLNavalFort` | `xrefs_to` on ctor `0x189CAC0`, both thunks, vtable, class-info; positive controls above | whole image (`AC4BFSP.exe`, all `.text` + `.rdata` + `.data`) | IDA named-function coverage is low; code xrefs here do not depend on names, and both positive controls hit their expected addresses |
| No direct ctor call site for 55/60 sampled `GcL*` classes | `xrefs_to` on 92 vtables + 60 ctor entries | 92 concrete `GcL*` classes with declared size (the size-less `GcL*Event`/`GcLAbstract` rows were excluded, not swept) | same |
| No data table names `GcLNavalFort` as a logic class | `find(type:string)` for `GcLNavalFort`/`NavalFort` (1 + 3 hits, all inside the same literal region), `xrefs_to` on class-info and registration record | image-wide string search + all data xrefs of the two candidate structures | 1 literal occurrence (`0x026FAF88`); pointer-only tables would not be found by string search and are `[UNPROVEN]` |
