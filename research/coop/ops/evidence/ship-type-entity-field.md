# shipType from the ship entity: `(u32 @ entity+0x9C >> 9) & 0x3F` — owned by the entity, or by a component?

Answers Q1–Q7 of the "last chance for a readable ship class" dispatch. Everything below is quoted from the
decomp tree `C:\Users\Administrator\ac4-decomp\<VA>.c` (Ghidra-style C). No live process was touched; the
one live step is specified in §7.

Read-only budget for this dispatch: 5 reads (evidence note + `11AA850.c` + `12FD2E0.c` + `FB3220.c` + the
`ops/evidence` directory). Two `Get-Content`/`Get-ChildItem` shell calls were also used (no game files read).
IDA was **not** needed: the tree settled every question below.

---

## 1. `sub_11AA850` — full body (verbatim)

`C:\Users\Administrator\ac4-decomp\11AA850.c` (all 17 lines):

```c
// 0x11AA850  sub_11AA850  size=79
int __cdecl sub_11AA850(int a1)
{
  int v1; // esi

  if ( a1 )
  {
    if ( (*(_BYTE *)(a1 + 156) & 7) == 3 && (*(_DWORD *)(a1 + 156) & 0x1F8) == 0xE8 )
    {
      v1 = (*(_DWORD *)(a1 + 156) >> 9) & 0x3F;
      nullsub_26();
      return v1;
    }
    nullsub_26();
  }
  return 0;
}
```

* Offset read: **`+0x9C` only** (`156 == 0x9C`), read twice as byte (`&7`), dword (`&0x1F8`, `>>9 &0x3F`).
* It is `__cdecl`, takes a **raw pointer**, and does **no** indirection through `a1` — so `a1` is the object
  that literally carries the packed dword. It is not a handle, not a smart pointer, not a component id.
* `nullsub_26()` takes no arguments and cannot change the returned value.
* Gate: bits 0-2 must equal **3**; bits 3-8 (`0x1F8`) must equal **0xE8** (as an unshifted masked value;
  the 6-bit field value there is `0xE8 >> 3 == 0x1D == 29`). Only then is bits 9-14 returned.

## 2. The argument at the call site — it is the entity, exactly

`C:\Users\Administrator\ac4-decomp\12FD2E0.c`, lines 83-86 (verbatim):

```c
  v17 = sub_11AA850((*(int *)(*(_DWORD *)(v2 + 212) + 8) >> 31) & **(_DWORD **)(v2 + 212));
  v18 = *(_DWORD **)(v2 + 212);
  v19 = *(_DWORD **)(v2 + 208);
  *(_DWORD *)(v2 + 968) = v17;
```

Note on the citation: `:86` is the **store** into `S+0x3C8`; the **call** is `:83`. (`v2` = `S`,
`v2 = *(this + 3);` at `:32`; `+212 == 0xD4`.)

Decoding the argument — it is a **plain intrusive-pointer dereference**, nothing else:

* `*(_DWORD *)(v2 + 212)` is the smart/intrusive pointer object at `S+0xD4`.
* `**(_DWORD **)(v2 + 212)` is word 0 of that control block = **the pointee object pointer**.
* `(*(int *)(SP + 8) >> 31)` is the validity mask (bit31 of `SP+8` → `-1`/`0`). Same idiom everywhere in
  this function, e.g. `:50-51`:
  ```c
  v26 = ((int)v7[2] >> 31) & *v7;
  v27 = ((int)v8[2] >> 31) & *v8;
  ```
  where `v7 = *(_DWORD **)(v2 + 208)` (=`S+0xD0`) and `v8 = *(_DWORD **)(v2 + 212)` (=`S+0xD4`).
* Control-block layout proven by `:34-43`: `+0` = object pointer, `+4` = refcount
  (`_InterlockedExchangeAdd(... + 4, 1u)`), `+8` = flags/ownership word (`*(_DWORD *)(v4 + 8) & 0xFFFFFF`).

So the argument is `entity2` — the object referenced by the `S+0xD4` intrusive pointer — or `0` when the
pointer is not in the "valid" state (and `sub_11AA850(0)` returns 0). **No cast, no component lookup, no
virtual call stands between `S+0xD4`'s pointee and `a1`.** The ship subsystem therefore reads the class tag
**off the object it holds as the ship**, at that object's `+0x9C`.

### 2.1 Is that object an *entity*, or a component? — `sub_FB3220` answers it

The same two pointers are immediately fed to `sub_FB3220`, and the results are stored as the
`GcLShip`-like objects at `S+0xD8`/`S+0xDC` (`12FD2E0.c:72-77`):

```c
  *(_DWORD *)(v2 + 216) = sub_FB3220(v26, 0);   // S+0xD8  <- from entity #1
  *(_DWORD *)(v2 + 220) = sub_FB3220(v27, 0);   // S+0xDC  <- from entity #2  (same ptr sub_11AA850 got)
```

`sub_FB3220` (`FB3220.c`) walks **a's own component list** and returns a *different* object:

```c
// FB3220.c:28-29 (a2 == 0 path: enumerate components of a1)
    v3 = sub_79B5E0();
    sub_525590(a1, (int)v3, (int *)&v14);
...
// FB3220.c:32-33   bounds of the component array
  v16 = v14 + 4 * HIWORD(v15);
  if ( v14 == v16 ) ...
...
// FB3220.c:54-69   per-component type test, then a derived object
      v5 = *(_DWORD *)v4,                       // component
      v7 = (*(int (__thiscall **)(int))(*(_DWORD *)v5 + 20))(v5),
      ...
        v9 = (*(int (__thiscall **)(int))(*(_DWORD *)(*(_DWORD *)v4 + 12) + 12))(*(_DWORD *)v4 + 12);
        v10 = *(_DWORD *)(v9 + 100);
        if ( v10 ) { if ( sub_F92210(*(void **)(v9 + 100)) ) break; }
...
  return v10;                                    // FB3220.c:88
```

The returned value is `*(v9 + 100)` where `v9` is obtained from a component's `+0x0C` field — `a1` never
appears in the return expression. **Two consequences, both load-bearing:**

1. `a1` is a **composite that owns a component array** — i.e. the scene entity — because `sub_FB3220`
   enumerates *its* components. A component does not enumerate itself.
2. `S+0xDC` (the object `0x12D16F0` calls `sub_121F3E0` on) is **not** the entity. It is an object derived
   from one of the entity's components. That object is a *different allocation* from the one read by
   `sub_11AA850`.

## 3. The "contradiction" — resolved: different objects, and `+0x9C` is not even the primary read

`sub_121F3E0` (quoted in `ship-type-object.md` §8, from `121F3E0.c`):

```c
int __thiscall sub_121F3E0(_DWORD *this) {
  v2 = (*(int *)(*(this + 40) + 8) >> 31) & *(_DWORD *)*(this + 40);
  if ( v2 ) return (*(int (__thiscall **)(int))(*(_DWORD *)v2 + 56))(v2);
  else      return *(this + 39);
}
```

`this + 40` = **`+0xA0`** (an intrusive pointer), `this + 39` = **`+0x9C`**.

* **Primary path:** read the intrusive pointer at `this+0xA0`; if valid, return the pointee's **vtable
  slot 56**. `+0x9C` is read **only when `this+0xA0` is null** — it is a *cached fallback*, not a live
  property.
* **`this` is not the entity.** It is the `sub_FB3220(entity, 0)` result stored at `S+0xDC` (§2.1).

Therefore:

| | `sub_11AA850` (@ `0x12FD2E0:83`) | `sub_121F3E0` (@ `0x12D16F0`) |
|---|---|---|
| object | entity (pointee of `S+0xD4`) | component-derived object at `S+0xDC` |
| offset | `+0x9C`, always | `+0x9C` **only as fallback**; primary `+0xA0` → vtbl +56 |
| meaning | packed `{tag:3, subtype:0xE8, class:6bit}` | cached aiType (an `int`, compared `== 11` at `12FEB00.c:78`) |

**Verdict on Q3:** they read **different objects**. There is no single `+0x9C` whose two interpretations
must be reconciled. `GcLShip+0x9C` (fallback cache, an enum-like int) and entity `+0x9C` (packed
tag/subtype/class word) are two fields at the same offset **in two different classes** — consistent with
`ship-type-object.md` §7's counter-examples (`+0x3C8` is a float pair in `0x11F54C0`, a vtable in
`0x13065D0`; offset collisions across classes in this binary are routine).

Corollary worth keeping: `0x12D16F0`'s `aiType` argument is **not** a ship class. It comes from a component
object's `+0xA0` chain and is only compared against `11` (`12FEB00.c:78`). Do not use it as shipType.

## 4. The expression the mod would use (from a ship entity pointer)

```c
/* byte-for-byte equivalent to 0x11AA850; entity == the object the ship subsystem holds at S+0xD4 */
static inline uint32_t ship_class_from_entity(const void* entity)
{
    if (!entity) return 0;
    uint32_t f = *(const uint32_t*)((const uint8_t*)entity + 0x9C);
    if ((f & 7u) == 3u && (f & 0x1F8u) == 0xE8u)
        return (f >> 9) & 0x3Fu;
    return 0;                                  /* not a ship entity (or subtype != 0xE8) */
}
```

* **Domain:** `0..63`. `0` means "the gate failed" — `0x11AA850` returns 0 both for a null pointer and for
  any object failing tag/subtype.
* **Gate dependence is mandatory, not optional.** Bits 9-14 are only a class index *for an object whose
  bits 0-2 == 3 and bits 3-8 == 0xE8*. Without the gate, `+0x9C` on an arbitrary class is arbitrary data
  (cf. `ship-type-object.md` §7). Never read `(f>>9)&0x3F` unguarded.
* **Mapping** — `sub_1045CD0` (`1045CD0.c`, verbatim cases, `a2 != 0` returns `"Ally Ship"`):

  | value | name | | value | name |
  |---|---|---|---|---|
  | 1 | Gun Boat | | 10, 11 | Super Ship |
  | 2 | Schooner | | 12 | Qar |
  | 3 | Brig | | 13 | The Revenge |
  | 4 | Frigate | | 14 | Begin |
  | 6 | Man Of War | | 15 | Nosso Senhor da Compreensao |
  | 7 | Jackdaw | | 16 | The Eldorado |
  | 8, 9 | Super Ship | | default | None |

  Only `{2,3,4,6}` get their own settings bucket at `0x1307F00:12` / `0x1A57340:39` (`ship-type-object.md`
  §5-§6); every other class falls to `default:` there. The **mapper is wider than the settings switch** —
  so a value outside `{2,3,4,6}` is a real class (e.g. 7 = Jackdaw, 12 = Qar), not corruption, as long as
  the gate passed.

## 5. Verdict — is the class readable straight off the ship entity?

**Yes — the field belongs to the entity, and it is read there with no chain through `S`, `E` or
`GcLShip`.** `sub_11AA850` is called at `0x12FD2E0:83` with exactly `*[S+0xD4]` (the entity pointer, §2),
and the result is cached at `S+0x3C8` only afterwards (`:86`). Given the entity pointer, the mod needs
`entity+0x9C` and nothing else.

What this **does not** prove (and must not be sold as proven):

* That the mod's current ship handle *is* that entity. The mod's ship proxy is documented as `GcLShip`-based
  (see `gc-lship-construction.md`, `ghost-identity-by-proxy.md`), and `GcLShip` is demonstrably **not** this
  object (§2.1: `S+0xDC` is derived from a component of the entity). **No `GcLShip → entity` edge is proven
  in this document**, and `ship-type-object.md` records none either.
* That the entity class itself is named/identified (`ship-type-object.md` UNPROVEN #3: `+0x08` transform
  node, `+0x10` inline transform, `+0x9C` packed word; no vtable identity).

So the honest status is: **the read is proven at the field level and self-validating at runtime; the missing
piece is obtaining the entity pointer, not decoding it.** Because the gate rejects non-ships, a probe that
feeds a candidate pointer either returns a plausible class or `0` — it cannot silently return a wrong class
(unless a non-ship object coincidentally carries tag 3 / subtype 0xE8, which no evidence suggests).

**The proxy therefore does not have to stay on nearest-tier** — but it may only leave nearest-tier for
call sites that already hold the entity. Sites holding only `GcLShip` stay on nearest-tier until a
`GcLShip → entity` edge is proven. Candidate docs to check for exactly that edge (found in `ops/evidence`,
**not yet read**): `entity-child-list.md`, `entity-id.md`, `ship-components-live.md`,
`component-type-ranges.md`, `ship-archetype-route.md`, `ship-class-index.md`.

## 6. Which of the two entities is the ship?

Only `S+0xD4` (entity #2) is decoded by `sub_11AA850`; `S+0xD0` (entity #1) goes only to `sub_FB3220` and
to the pair-id helper `sub_12CACB0` (`:87`, `:91`). Both must be non-null or the function bails (`:45-49`).
So the **class value describes entity #2**. Whether #1/#2 are "the ship and its target" or "hull and
attacker" is **UNPROVEN** — see `ship-type-object.md` UNPROVEN #3/#7.

## 7. The one live probe

Hook `sub_11AA850` at entry (ship-init time, once per spawn), log one line, and cross-check against the
already-trusted cache:

```
[shipcls] ent=%p f=%08X tag=%u sub=%03X cls=%u   ← at 0x11AA850 entry: a1, *(u32*)(a1+0x9C),
                                                    f&7, f&0x1F8, (f>>9)&0x3F
```

then, at `0x12D16F0` entry for the **same ship** (same frame / same `S`), log `*(u32*)(S+0x3C8)`.

* **Ship to test:** one that the mod already health-logs — the naval HP oracle prints hull HP, so use the
  ~350-hull boat and the ~52 000-hull ship the existing harness spawns (`ship-test-harness.md`).
* **PASS condition (mechanical, no opinion):** for each ship, `tag == 3`, `sub == 0x0E8`, `cls != 0`, and
  `cls` at the `0x11AA850` hook **equals** `*(u32*)(S+0x3C8)` logged at `0x12D16F0` for the same `S`.
  Equality with the value the game itself trusts is the oracle; nothing else needs judging.
* **Expected values, stated honestly:** the doc set does not contain a hull-HP → class table, so the
  *numbers* for 350 vs 52 000 hulls are **UNVERIFIED**. The testable prediction is only: the two ships
  produce **two different, stable** `cls` values, both inside the mapper's named range (1..16), and the
  52 000-hull ship must **not** decode as 2/3/4 (Schooner/Brig/Frigate) if it is a capital ship. Confirm
  the actual hull→class pair from the first run and record it here; do not pre-fill the table.
* If `tag != 3` or `sub != 0xE8` ever prints for a real ship, the gate is narrower than all ships and the
  expression must not be shipped as-is — that is the one negative that would end the question.

---

## UNPROVEN

1. **Entity class name / vtable** for the object at `S+0xD0`/`S+0xD4` (carries `+0x08` transform,
   `+0x9C` packed word). No vtable identity in any doc read.
2. **Whether the mod's ship handle is that entity.** Proven absent: no `GcLShip → entity` edge in
   `ship-type-object.md`; `GcLShip` here is a component-derived object (§2.1). Docs that may contain the
   edge are listed in §5 and were **not** read (budget).
3. **Which of `S+0xD0` / `S+0xD4` is "the ship"** vs. the counterparty. Only `+0xD4` is decoded.
4. **Whether every ship entity carries subtype `0xE8`.** The only gate observed is this one. If some hulls
   carry a different subtype, `sub_11AA850` returns 0 for them and so would the mod expression.
5. **Hull-HP → class mapping** (350 vs 52 000). Not in evidence; the probe in §7 is the way to obtain it.
6. **`nullsub_26()`'s role.** Takes no args, cannot affect the return value; semantic purpose unknown.
7. **Live validation of anything in this document.** None performed.
8. **Whether `sub_FB3220`'s `v9`/`*(v9+100)` can ever alias `a1`.** The return expression never uses `a1`,
   so aliasing is implausible but not disproven by a runtime check.

## Proven, quotable facts

| fact | quote / VA |
|---|---|
| encoder reads only `+0x9C`, gate tag 3 / `0x1F8==0xE8`, class = `>>9 &0x3F` | `sub_11AA850` full body, `11AA850.c:2-17` |
| call argument is the raw entity pointer from `S+0xD4` | `v17 = sub_11AA850((*(int *)(*(_DWORD *)(v2 + 212) + 8) >> 31) & **(_DWORD **)(v2 + 212));` — `12FD2E0.c:83` |
| result cached at `S+0x3C8` | `*(_DWORD *)(v2 + 968) = v17;` — `12FD2E0.c:86` |
| `S+0xD4` ← `*(a2+12)`, `S+0xD0` ← `*(a2+8)` (intrusive ptrs) | `_InterlockedExchange((volatile __int32 *)(v2 + 212), v5)` / `... (v2 + 208), v3` — `12FD2E0.c:36,41` |
| intrusive-ptr layout `+0=ptr, +4=refcount, +8=flags`; valid check `(int)[+8]>>31 & [0]` | `12FD2E0.c:34-43, 45-51` |
| `S+0xDC` = `sub_FB3220(entity2,0)`; same fn enumerates `entity`'s component array | `12FD2E0.c:73`, `FB3220.c:28-33, 54-88` |
| `sub_FB3220` returns `*(v9+100)`, never `a1` | `FB3220.c:88` |
| `sub_121F3E0` primary path is `this+0xA0` → vtbl slot 56; `this+0x9C` is the null fallback | `121F3E0.c` (`this+40`, `this+39`) |
| ship-class name mapper (1 Gun Boat … 16 The Eldorado, default None, `a2` → Ally Ship) | `1045CD0.c` verbatim |
| only `{2,3,4,6}` get per-class settings buckets | `0x1307F00:12`, `0x1A57340:39` (via `ship-type-object.md` §5-§6) |
