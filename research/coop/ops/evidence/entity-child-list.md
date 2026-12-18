# Is a human on a ship a CHILD of that ship? (`entity+0xDB`) — plan item **X2**

Question: the previous note (`on-ship-transforms.md` §1.1) read `sub_528200`
(`Entity::SetGlobalMatrixInternal`) as walking "the child list at `this+0xDB`" and pushing the parent's
world matrix into every child. If a walking human were on that list, a passenger's transform would be
ship-relative and the ship's motion would be applied by the engine. **That premise is wrong.**

**Short answer: NO — and the question as posed is malformed.** `entity+0xDB` is not a child list. It is
a *component cache* (a `{version, beginIndex, endIndex}` triple) into the entity's own
`m_Components` array at `entity+0x60`. The loop in `0x528200` iterates **components the entity owns**,
filtered by component class, and hands each the entity's own world matrix. It is an
entity→its-own-components physics update (`updatePhysics`), not father→child entity propagation.

Consequence for X2: the mechanism the earlier note assumed does not exist in that function, `Entity`
carries **no child-entity container at all** (only `Hierarchy* m_Hierarchy` and
`GetHighestParentEntity()`), and no code was found that attaches a human to a ship. A human on deck is a
**separate entity**; syncing its world transform is correct for the body, and it will not follow the deck
on the receiver unless something else drives it — see §5.

Everything below is quoted. Anything not quoted is marked **UNPROVEN**.
Imagebase `0x400000`, pinned PC build, text from `C:\Users\Administrator\ac4-decomp\<VA>.c`.
No IDA session was opened for this note.

---

## 1. What `entity+0xDB` actually is

### 1.1 The accessors read an array at `+0x60` with a 16-bit count at `+0x66`

`sub_5269A0` @ **0x5269A0** (size 183) — what `0x528200` calls as `sub_5269A0(this + 219, this)`
(`219` = `0xDB` because `this` is `char*` there). Verbatim, tail of the function:

```c
  v7 = *(_BYTE *)(v2 + 240);
  if ( v7 != *this )
  {
    *this = v7;
    v8 = sub_735670();
    v9 = *(_DWORD *)(v2 + 96);
    v10 = *(unsigned __int16 *)(v2 + 102);
    a2 = v8;
    sub_521370(&v13, v9, v9 + 4 * v10, &a2, v8);
    v11 = v14;
    *(this + 1) = (v13 - *(_DWORD *)(v2 + 96)) >> 2;
    *(this + 2) = (v11 - *(_DWORD *)(v2 + 96)) >> 2;
  }
  return *(_DWORD *)(v2 + 96) + 4 * (unsigned __int8)*(this + 1);
```

Field map (byte offsets, from the decompile — `v2` is the entity):

| decompile | offset | meaning |
|---|---|---|
| `*(_DWORD *)(v2 + 96)` | `+0x60` | base pointer of a `4`-byte-stride array |
| `*(unsigned __int16 *)(v2 + 102)` | `+0x66` | **16-bit element count** |
| `*(_BYTE *)(v2 + 240)` | `+0xF0` | version byte that invalidates the cache |
| `*(this + 0)` / `+1` / `+2` (at `v2+0xDB`) | `+0xDB..+0xDD` | cached `{version, beginIdx, endIdx}` |

`sub_526A60` @ **0x526A60** (size 183) is byte-for-byte identical except the three indices are swapped
(`this+1` ↔ `this+2` in the `return`), i.e. **begin** and **end** of the same window. The identical
`0xFE` sentinel (`if ( *(this + 1) == 0xFE )`) marks "window never computed".

So `0x528200`'s loop is bounded by "first element of type T" .. "one-past-last element of type T" in
**one array owned by the entity**. `+0xDB` never holds a pointer; it holds three index bytes.

### 1.2 The array is a component array: elements are filtered by **class-info**

`sub_521370` @ **0x521370** (size 199) is the filter both accessors call. Verbatim, core:

```c
  while ( 1 )
  {
    v7 = *(_DWORD *)(v5 + 4 * (v6 / 2));
    v8 = (_DWORD *)(v5 + 4 * (v6 / 2));
    v14 = *a4;
    v9 = (*(int (__thiscall **)(int))(*(_DWORD *)v7 + 20))(v7);
    if ( !sub_512390(&a5, v9, v14) )
      break;
    a2 = (int)(v8 + 1);
    v6 += -1 - v6 / 2;
LABEL_6:
    v5 = a2;
    if ( v6 <= 0 )
      goto LABEL_7;
  }
  ...
  v12 = sub_519E40(a2, (int)v8, a4, a5, 0);
  v13 = sub_51A8A0((int)(v8 + 1), a2 + 4 * v6, a4, a5, 0);
  *a1 = v12;
  a1[1] = v13;
```

Read it against the project's own verified oracle, `ops/evidence/component-type-ranges.md:6-7`:

> `vtable+0x14` (slot 5) is the class-info accessor. For these classes it is a one-instruction stub.

`*(_DWORD *)v7 + 20` is **vtable byte offset 0x14 = slot 5 = the class-info accessor**, and the result is
compared with the queried descriptor through `sub_512390`. The array is therefore **sorted by component
class-info and binary-searched by class** — it is `GetComponentsByType<T>()`. Entities are not grouped
by another entity's component class; components are.

`0x521370` was also seen with `this+0xE1` in the same file, and eight sibling accessors exist that
hardcode a different descriptor each: `sub_520F80` (`sub_423310`), `sub_521010` (`sub_4959E0`),
`sub_5210A0` (`sub_6F5A20`), `sub_521130` (`sub_777BF0`), `sub_526820`/`sub_5268E0` (`sub_871C60`),
`sub_5269A0`/`sub_526A60` (`sub_735670`). **Six-plus type-filtered views of one shared array** — the
signature of a component container, not of a child-entity list.

### 1.3 The refresh function proves there are exactly seven such caches, at `0xD8..0xEF`

`sub_527000` @ **0x527000** (size 528) rebuilds *all* windows in one pass. Verbatim, opening:

```c
  *(_BYTE *)(this + 216) = ++*(_BYTE *)(this + 240);
```

and then, for each of seven descriptors, a begin/end pair plus a version stamp, e.g.:

```c
  *(_BYTE *)(this + 219) = *(_BYTE *)(this + 240);
```

```c
  *(_BYTE *)(this + 225) = *(_BYTE *)(this + 240);
```

`+240` is incremented once and copied to every cache's version byte — the classic
invalidate-all-components-caches. The seven descriptors in call order are `sub_871C60`,
`sub_735670`, `sub_45B9D0`, `sub_423310`, `sub_4959E0`, `sub_6F5A20`, `sub_777BF0`.

**`sub_5269A0`'s slot `0xDB` is the second of those seven**, driven by `sub_735670`.

### 1.4 `sub_735670` is a 6-byte "return the type descriptor" stub

`0x735670`, verbatim and complete:

```c
// 0x735670  sub_735670  size=6
_UNKNOWN ***sub_735670()
{
  return off_27A4300;
}
```

A pure type-descriptor accessor — exactly what `GetComponentByType<T>` compares against. It is not a
container accessor of any kind.

### 1.5 The reconstructed `Entity` layout puts `m_Components` at `+0x60`

`ref/AC4Coop/src/Scimitar/Entity.h`, verbatim (field order after `BaseEntity`):

```cpp
	Entity::Flags m_EntityFlags;
	void* m_DataOwner;
	void* m_AssociatedWorld;
	BaseSmallArray<Component*> m_Components;
```

and, near the end:

```cpp
	ComponentCacheArray m_VisualComponentsCache;
	ComponentCacheArray m_PhysicsComponentsCache;
	ComponentCacheArray m_GuidanceComponentsCache;
	ComponentCache m_SkeletonComponentCache;
	ComponentCache m_BehaviorComponentCache;
	void* m_AIComponent;
	ComponentCache m_EventListenerComponentCache;
	ComponentCache m_SoundComponentCache;
	BYTE m_ComponentsVersion;
```

`BaseEntity` = `Hierarchy* m_Hierarchy` (`+0x00`), `CustomFlags` (`+0x04`), `m_GlobalMatrix` (`+0x10`).
`Entity::Flags` is 8 bytes → `+0x50`, `m_DataOwner` `+0x58`, `m_AssociatedWorld` `+0x5C`,
**`m_Components` `+0x60`** → data `+0x60`, `uint16` size `+0x66`. The cache region lands at `0xD8..0xEF`
and `m_ComponentsVersion` at **`+0xF0` = 240**. Both numbers in §1.1 (`96`, `102`, `240`) fall out
exactly. The header is our reconstruction, but it was not consulted to *derive* the offsets — the
decompile gives them independently and the two agree.

---

## 2. Re-reading `sub_528200` with that knowledge

`0x528200`, the loop (quoted in full in `on-ship-transforms.md` §1.1):

```c
  result = (*(int (__thiscall **)(char *, int))(*(_DWORD *)this + 128))(this, a3);
  if ( (_BYTE)a3 )
  {
    v7 = (_DWORD *)sub_5269A0(this + 219, (int)this);
    result = sub_526A60(this + 219, (int)this);
    v8 = (_DWORD *)result;
    if ( v7 != (_DWORD *)result )
    {
      v9 = this + 16;
      do
      {
        result = (*(int (__thiscall **)(_DWORD, char *))(*(_DWORD *)*v7 + 188))(*v7, v9);
        ++v7;
      }
      while ( v7 != v8 );
    }
  }
```

Now unambiguous:

- `sub_5269A0(this + 219, this)` / `sub_526A60(...)` = begin/end of **this entity's components of type
  `off_27A4300`**.
- `*v7` is each **component** pointer.
- `v9 = this + 16` is `&this->m_GlobalMatrix` — the entity's **own** world matrix.
- vtable slot 47 on each component receives it, inside `if ((_BYTE)a3)` — guarded by the same flag the
  function's second parameter is named after, `updatePhysics`.

**This is: "I moved; push my new world matrix into my physics-type components."** It says nothing about
any other entity. There is no father→child traversal anywhere in `0x528200`.

The two other calls in the prologue read the same way — `sub_520F80(this + 225, this)` is the
`this+0xE1` cache (a fourth component type) and the value is passed to `sub_423470`.

> **Correction required in `on-ship-transforms.md` §1.1 and §3.** The sentences
> "walks the child list at `this+0xDB`" and "every registered child is called with a pointer to the
> parent's `m_GlobalMatrix`" are **wrong**. `this+0xDB` is a component cache, and the callees are the
> entity's own components. The "father→child transform propagation" described there does not exist.
> `on-ship-transforms.md` §1.3/§1.2 (engine has `GetFatherEntity`/`SetLocalMatrix`) still stands.

---

## 3. The add/remove API for that container

The container at `+0x60`/`+0x66` is the entity's component array, so its mutators are **`AddComponent` /
`RemoveComponent`**, not a child-attach call. PS3 DWARF (`ops/evidence/ps3_structs/index_funcs.tsv`)
contains, verbatim:

```
AddComponent
RemoveComponent
AddComponents
RemoveComponents
AddComponentContainer
RemoveComponentContainer
GetComponentList
GetComponentContainer
GetComponentIndex
GetComponentsCount
GetComponents
GetComponentsVersion
GetComponentByType<...>   (many, incl. scimitar::PhysicComponent)
```

`GetComponentsVersion` is the `m_ComponentsVersion` accessor, which pins the container identity.

**Honest gap:** the *body* of `AddComponent` was **not** located in the decompiled tree, so it is not
quoted here. Searches run and their results, so this is not mistaken for "does not exist":

- `*(_BYTE *)(this + 102) = ...` / `*(_WORD *)(... + 102) = ...` across all `*.c` — no element-count
  increment with the expected shape turned up; the count store is presumably split across a temporary
  (`v = count; *(WORD*)(this+102) = v + 1`), which the pattern did not catch.
- all `*.c` files touching `+96`, `+102` **and** `+240` — 40 hits; every one in the `0x52xxxx` cluster
  (`0x520F80`, `0x521010`, `0x5210A0`, `0x521130`, `0x522060`, `0x526820`, `0x5268E0`, `0x5269A0`,
  `0x526A60`, `0x527000`, `0x539F30`) is an accessor, a cache refresh, or an unrelated ctor. The
  append is elsewhere in the image.

This does not weaken the verdict: the verdict is about what `+0xDB` **is**, which is proven from three
independent angles (§1.1 stride/count, §1.2 class-info filter, §1.3 seven caches + §1.5 layout).

## 4. Callers — who attaches entities to entities?

**Not found, and the container search cannot find it, because the premise was wrong.** There is no
"attach entity to entity" call writing `+0xDB`. What exists:

- `0x528200` is called by the engine's transform path with a matrix and `updatePhysics`; it updates the
  entity and its own components.
- `Entity` has **no** child array in its layout (§1.5) — only `Hierarchy* m_Hierarchy` at `+0x00`.
  Entity-to-entity parenting, if used, must live in `Hierarchy` (the physics hierarchy node, matrix at
  `hierarchy+0`) and be reached via `GetFatherEntity` / `GetHighestParentEntity`
  (`Entity.h:28,166`) and the PS3-only names `GetLocalMatrix` / `SetLocalMatrix` /
  `SetLocalMatrixWithComponent` / `GetFatherEntitySpacePosQuatWithComponent` /
  `GetFatherEntityID` — **no PC VAs are known for any of them** (unchanged from `on-ship-transforms.md`
  §1.3).
- The gameplay handles remain what they always were: `Human::m_IsOnShip` / `m_IsOnShipEntity`
  (`Human.h:796-797`) and the vehicle fallback `handleResolve(h->m_Data.m_Vehicle)` (`phase1.cpp:1245`).
  Nothing read here composes a matrix from either.

A mount/vehicle/boarding path that fathers a human to a ship was **not** located. `WatercraftElement`,
`ShipPhysicComponent` etc. are components of the ship entity itself (§1.2 lists them among the live
ship component ids), consistent with "the deck is part of the ship's own components", not with "the
passenger is a child".

---

## 5. Verdict and what it means for sync (X2)

**Is a human standing on a ship a child of that ship?** For the container the earlier note pointed at
(`ship+0xDB`): **no, and impossible** — that offset is a read-only cache triple, and the container it
indexes holds the ship's *components*. For the engine's actual entity hierarchy (`Hierarchy`,
`GetFatherEntity`): **UNPROVEN, and no code was found that does it.**

What this settles:

1. **World-space is the correct primary payload for a body.** A human is its own entity with its own
   `m_GlobalMatrix` at `+0x10`; nothing found rewrites that from another entity's matrix. Nothing in
   `0x528200` propagates between entities, so the earlier fear ("the engine composes the passenger's
   world matrix from the ship's and will fight our writes") has **no supporting code**.
2. **The body will not follow the deck on the receiver by itself.** There is no parent transform to
   carry it, and the remote client's ship is at a different world point
   (`phase1.cpp:8915-8918`). Whoever stands on deck must be *placed* on deck every frame by us, exactly
   as `kShipPassengerDeckOffset` does today — but with a real ship-local coordinate instead of a
   constant.
3. **Therefore `on-ship-transforms.md` §5 option A (ship-local payload + ship key) remains correct**, and
   is now justified for a stronger reason than before: not merely "the ships differ", but "there is no
   engine-side parent to do the conversion for us at all". The world transform stays as the fallback for
   transition frames.
4. **The `+0xDB` live probe in `on-ship-transforms.md` §7 step 1 is now pointless** — it would only ever
   dump the ship's own components (predictably `ShipPhysicComponent`, `WatercraftElement`, `SailManager`,
   … — the ids in `component-type-ranges.md`). Steps 2–3 (player delta vs ship delta while under way,
   and mid-air) are still the only cheap way to detect a `Hierarchy`-level parent, and are worth running
   once, but the plan no longer depends on them.

What moves an unparented body on deck: on each client, the **local player's own** character
controller/physics stands on the ship's collision and the ship's motion is fed through that solve. The
same mechanism cannot act on a remote puppet whose ship copy is elsewhere, which is why placement is
ours. Whether a *specific* component provides a per-frame deck placement query is **UNPROVEN** —
`GetComponentByType<scimitar::WatercraftElement>` and `EntityPositionComponent` exist in the DWARF name
list but no code was read that places an arbitrary entity on a deck.

---

## UNPROVEN

1. The class behind `off_27A4300` (the component type iterated in `0x528200`). The text `0x735670`
   returns it; the name was **not** resolved. A raw-image read of `0x27A4300` through
   `.data` (`va=0x2343000, raw=0x2341600`) returned `0x918304E8`, which is not a plausible pointer, so
   either the symbol is a relocated/secondary indirection or the read missed the intended slot. The
   mapping "second cache ⇒ `m_PhysicsComponentsCache`" is inferred from `sub_527000`'s ordering vs
   `Entity.h`'s field order — **not** proven. It does not affect the verdict.
2. The body of `AddComponent` / `RemoveComponent` — not located, not quoted (§3).
3. Whether any entity is ever fathered to another via `Hierarchy` in this build, and by what call. No PC
   VA for `SetLocalMatrix` / `GetFatherEntity`.
4. Whether a walking human is a `Hierarchy` child of a ship (the residual form of the original
   question). Needs `on-ship-transforms.md` §7 steps 2–3 (delta test), not step 1.
5. Whether `WatercraftElement` / `EntityPositionComponent` provides a deck-placement query usable for a
   remote puppet (§5).
6. Nothing here was verified live. No IDA session, no build, no in-game run — static reading of the
   pre-decompiled tree plus the shipped PE's section table only.
