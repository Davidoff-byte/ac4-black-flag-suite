# Skeleton attach — what `model` is, and what `Duplicate` actually gives you

**Status:** CURRENT · 2026-11-10 · static RE only, `AC4BFSP.exe` (`D:\AC4-RE\ida\AC4BFSP.exe.i64`,
session `87925d18`, imagebase `0x400000`, `hexrays_ready: true`). **MP never opened (rule 4)** — every
claim below is SP-only. No live process touched.

Continues `player-spawn-diff.md` and `spawned-body-animation.md`. Rule 11 was run first
(`py -3.14 ops/tools/known.py 45ABB0`, `model`, `duplicate`) and the prior artifacts re-read.

> **Correction to the dispatch premise (quoted evidence below).** The dispatch states *"that `+0x8`
> binding is exactly what M2 supplies"*. **It is not.** `0x45ABB0` (M2) writes the model to
> **`component+0x20`**. `+0x8` is a *different* object that M2 never touches. The old note in
> `player-spawn-diff.md` §7.1 ("`+0x8` provenance — the deciding unknown") was therefore aimed at the
> wrong field: `+0x8` is not the model binding. Details in §1.3.

---

## 1. Q1 — what is `model`, and can we get one?

### 1.1 `0x45ABB0` (M2) — full body

```c
_DWORD *__thiscall sub_45ABB0(int this, __int32 *a2)
{
  __int32 v3; // eax
  _DWORD *result; // eax

  if ( (*(_DWORD *)(this + 40) & 0x4000) == 0 )
    sub_42EAB0(*(_DWORD *)(this + 36), *(_DWORD *)(this + 36) + 4 * *(unsigned __int16 *)(this + 42));
  *(_WORD *)(this + 42) = 0;
  v3 = *a2;                                                        // the model object pointer
  _InterlockedExchangeAdd((volatile signed __int32 *)(*a2 + 8), 1u); // refcount++ at model+0x08
  result = (_DWORD *)_InterlockedExchange((volatile __int32 *)(this + 32), v3); // STORE at this+0x20
  if ( (((unsigned int)&loc_FFFFF9 + 6) & _InterlockedDecrement(result + 2)) == 0 )
    result = (_DWORD *)sub_A0C160(byte_4DD5FA0, result);           // release the OLD model
  if ( (*(_BYTE *)(this + 821) & 4) == 0 )
    return sub_45A830(this);                                       // and rebuild the rig itself
  return result;
}
```

**(1) The second argument.** `a2` is a **`__int32*` — a pointer to the caller's model-pointer variable**
(`v3 = *a2`). It is not the model itself; it is `&modelPtr`.

**(2)** The object is **refcounted at `model+0x08`** (`_InterlockedExchangeAdd((*a2 + 8), 1)`; the old
value is released through `sub_A0C160(byte_4DD5FA0, old)` when its count reaches 0, gated by the
`&loc_FFFFF9 + 6 == 6` mask = bit-2-clear test). `byte_4DD5FA0` is the owning **manager**: it appears as
arg 1 in `sub_A0C160`/`sub_A0BE50`/`sub_A0BDE0` throughout, so model objects are **manager-owned
refcounted resources**, not raw allocations.

**(3) Where it is stored: `component + 0x20`** (`_InterlockedExchange((volatile __int32 *)(this + 32), v3)`,
`32 = 0x20`).

**(4)** M2 **finishes the job itself**: if flag bit 4 of `*(BYTE*)(this + 821)` (0x335) is clear it
`return sub_45A830(this)` — i.e. a successful M2 with a valid model runs the whole rig build. Callers do
not need a separate M3 unless the component was already marked built.

### 1.2 `0x45A830` reads the model from `+0x20`, not `+0x8`

```c
  result = *(_DWORD **)(this + 32);                       /*0x45a954*/   // model := component+0x20
  if ( ((*(_DWORD *)(*((_DWORD *)NtCurrentTeb()->ThreadLocalStoragePointer + TlsIndex) + 60)
        | ((int)result[2] >> 31)) & *result) != 0 )        /*0x45a96e*/   // "model valid" test
  {
    v6 = *(_DWORD *)(this + 8);                            /*0x45a974*/   // <-- DIFFERENT object
    *(_BYTE *)(this + 821) &= 0x9Fu;
    *(_DWORD *)(this + 292) = v6;                          /*0x45a97e*/   // +0x124 = v6
    *(float *)(this + 300) = *(float *)(v6 + 112);         /*0x45a989*/   // +0x12C = *(v6+0x70)
    ...
    *(_DWORD *)(this + 296) = sub_457490(this);            /*0x45a9b0*/   // +0x128 hierarchy
    sub_44FEB0(this);                                      /*0x45a9b6*/   // allocates +0x134..+0x144
    ...
    v8 = *(_DWORD *)(v6 + 176);                            /*0x45aa19*/   // v6+0xB0
    if ( v8 )
      *(_DWORD *)(v8 + 228) = *(_DWORD *)(this + 312);     /*0x45aa29*/   // (v6+0xB0)+0xE4 = component+0x138
  }
```

The validity test reads **`*model`** and **`model[2]`** (the refcount dword at `+0x08`) — a
loaded-resource check, exactly the same shape as the one `0x528300` uses before deciding whether to
call M2 at all.

### 1.3 What `+0x8` actually is (UNPROVEN, but not the model)

`v6 = *(this + 0x8)` is cached to `+0x124`, its `+0x70` float is read into `+0x12C`, and
`*(v6 + 0xB0 + 228)` is **written** — i.e. `v6` is dereferenced at **`+0xB0`, the render record** noted
in the dispatch, and the component pushes `+0x138` into `renderRecord + 0xE4`. That is the shape of an
**owner entity/actor**, not a resource.

Rules out as sources of `+0x8` (each decompiled in full this session):

| candidate | verdict | quote |
|---|---|---|
| M2 `0x45ABB0` | **no** — writes `+0x20` only | `_InterlockedExchange((volatile __int32 *)(this + 32), v3)` |
| M3 `0x45AA90` | **no** — never mentions `this+8` | calls `sub_7145C0`, a handle-container resolve, then `sub_45A830(this)` |
| base init `sub_7145C0` | **no** — reads `+0x04` | `(*(int (__stdcall **)(bool))(*this + 168))(((unsigned int)&unk_4000000 & *(this + 1)) == ...)` |
| copy ctor `0x441FE0` | **no** — does not copy `+0x8` | field list in §2.3; the only `+8` write in that chain is `sub_717D40`'s `sub_A2B6C0(v4 + 8, *(this + 2), 0)`, which copies component`+0x8` **into the anim companion**, not the reverse |
| attach `sub_507020` → `sub_506570(component, entity)` | **candidate, not read** | `sub_506570(a3, a1);` — component+0x8 = entity would make §1.3's render-record write coherent |

**So `+0x8` is set somewhere other than M1/M2/M3 — most likely at attach (M4)** — and a rig that is
built *before* the component is attached would deref `+0x8` in `0x45A830` with whatever is there. This
is a **sequencing** hazard, not a missing-asset hazard: it argues for **M4 before M2/M3**, and it is
flagged as `UNPROVEN` rather than asserted.

### 1.4 The only caller of M2 is `Entity::addVisual` — and it *creates* the component

`xrefs_to 0x45ABB0` (limit 300, `xref_count: 2`, `more: false`):

| xref | site |
|---|---|
| `0x5283f8` | code, in `sub_528300` (size `0x4dc`) |
| `0x45ac34` | code, in the undefined band immediately after `0x45ABB0` (rule 2 — no function boundary; not read) |

`sub_528300` is **`Entity::addVisual`**: the dispatch's "RVA `0x128300`" is `0x400000 + 0x128300 =
0x528300` (RVA vs VA — `0x128300` "No segment found" in the idb; `0x528300` resolves).
`xrefs_to 0x528300` (limit 300, `xref_count: 4`, `more: false`) = **four data xrefs only**
(`0x1e4a198`, `0x1e4cf00`, `0x1e646f0`, `0x1e80a10`) → it is a **vtable slot**, so there is no direct
caller to read. The model's provenance is therefore the *incoming argument*, resolved by `addVisual`:

```c
  v3 = (int)a3;                                        // addVisual's 3rd argument = the visual descriptor
  ...
  if ( (unsigned __int8)sub_515D10(v3) )               // class/descriptor predicate
  {
    a3 = (int *)(a1 + 225);                            // 0xE1
    v10 = sub_520F80((unsigned __int8 *)(a1 + 225), a1);   // entity -> SkeletonComponent
    if ( !v10 )
    {
      sub_522060(a1);                                  // CREATE the component if absent
      result = sub_520F80((unsigned __int8 *)a3, a1);
      v10 = result;
      if ( !result ) return result;
    }
    if ( ((*(int *)(*(_DWORD *)(v10 + 32) + 8) >> 31) & **(_DWORD **)(v10 + 32)) != 0 )
    {                                                  // model already valid at v10+0x20
      a3 = sub_A0BE50(byte_4DD5FA0, 0, v3);
      sub_442200(&a3);                                 // "model already bound" path
    }
    else
    {
      a3 = sub_A0BE50(byte_4DD5FA0, 0, v3);            // <-- THE MODEL: global store, keyed by descriptor
      sub_45ABB0(v10, (__int32 *)&a3);                 // M2, with &model
    }
```

**The `model` expression (Q1 answer, verified):**

```
model = sub_A0BE50(byte_4DD5FA0, 0, visualDescriptor)   // refcounted, manager-owned, refcount @ model+0x08
sub_45ABB0(skeletonComponent, &model)                   // stores it at skeletonComponent+0x20
```

`visualDescriptor` is **`addVisual`'s own 3rd parameter** — the same per-class descriptor that selects
the branch (`sub_515D10`, `sub_515DD0`, …) and is also what `sub_A0BE50` is keyed on. This is candidate
**#3 in the dispatch's list (a global model store keyed by the row/template)**, verified. It is *not*
the render record (`+0xB0`), and *not* the class-info of the component.

**And the useful consequence:** `sub_528300` is the engine's own M1–M4 —
`sub_520F80` lookup → `sub_522060` create-if-absent → `sub_A0BE50` model → `sub_45ABB0` (= M2, which
runs `0x45A830` = M3). If a valid `visualDescriptor` for our body can be produced, **one call to
`addVisual` replaces the hand-rolled M1–M4.**

### 1.5 Is there a field on the already-spawned body that is a valid `model`?

**No verified one.** What *is* verified:

* a `SkeletonComponent` holds a usable model at **`component+0x20`** (M2 stores it; `0x45A830` reads
  it; `addVisual` validity-tests `*(component+0x20)` before M2);
* that field is **copied by the copy constructor** (§2.3) — so *any* entity whose skeleton was built
  gives you a valid model at `itsSkeleton+0x20`;
* the spawned body, by premise, has **no skeleton component**, so it has no `+0x20` to read, and the
  render record path was **not read** (see the rule 6 block).

---

## 2. Q2 — does `EntityGroup::Duplicate` (`0x503600`) deep-copy the skeleton?

### 2.1 `0x503600` — group level

```c
  v5 = sub_A38120((int)off_275AFD0, a3);                  // allocate the group (reuse a3)
  memset(v7, 0, sizeof(v7));
  sub_A2DBD0(v7);
  sub_A2DAE0(v5, sub_5034B0, &unk_27F6A44, v7);           // phase-driven duplicate, callback = 0x5034B0
  sub_52A980(v5, a4);                                     // Entity::Duplicate  <-- component copy
  sub_616640(*(unsigned __int16 *)(a1 + 326), dword_4DD5EE0);
  sub_4F9870(*(_DWORD *)(v5 + 320), *(_DWORD *)(a1 + 320), *(unsigned __int16 *)(a1 + 326), a4); // sub-entity array, deep
  *(_OWORD *)(v5 + 256) = *(_OWORD *)(a1 + 256);          // +0x100
  *(_OWORD *)(v5 + 272) = *(_OWORD *)(a1 + 272);          // +0x110
  *(_OWORD *)(v5 + 288) = *(_OWORD *)(a1 + 288);          // +0x120
  *(_OWORD *)(v5 + 304) = *(_OWORD *)(a1 + 304);          // +0x130
  *(_BYTE *)(v5 + 328) = *(_BYTE *)(a1 + 328);            // +0x148
```

`0x503600` itself only copies the **sub-entity array** (`+0x140`/`+0x146`, via `sub_4F9870`) and four
16-byte blocks. The **component** copy happens one level down, in `sub_52A980`. The callback
`sub_5034B0` proves the children are re-parented, not shared:

```c
          *(_DWORD *)((*v6 & (*(_DWORD *)(v15 + 60) | ((int)v6[2] >> 31))) + 0x58) = this;
```

i.e. `childEntity + 0x58 = theDuplicate` — a fresh back-pointer per copied child.

### 2.2 `sub_52A980` (`Entity::Duplicate`) — components are duplicated **per manager**

```c
  v3 = a2; if ( !a2 ) v3 = sub_A380E0(off_275E670);
  sub_5130E0(v3);
  v5 = sub_A38120((int)off_275E670, v3);                   // allocate a NEW entity
  sub_A2DAE0(v5, sub_527270, &unk_27F6A44, v52);          // phase copy, callback = 0x527270
  sub_647120(v5, a3);
  ...
  *(float *)(v5 + 112) = *(float *)(this + 112);          // +0x70
  v48 = sub_5B0B30();  sub_A275A0(v48, v5 + 124, this + 124, a3);   // +0x7C component vector
  v49 = sub_6B3F80();  sub_A275A0(v49, v5 + 156, this + 156, a3);   // +0x9C
  v50 = sub_A26F10();  sub_A275A0(v50, v5 + 160, this + 160, a3);   // +0xA0
  sub_411870(v5 + 120, *(_DWORD *)(this + 120), a3);      // +0x78
```

`sub_A275A0(manager, dstVec, srcVec, ctx)` is the per-manager **duplicate of a component vector**. Each
component is re-created by that manager through the class's copy constructor — a **new object**, not a
pointer/refcount copy of the source's component.

### 2.3 `0x441FE0` — the skeleton copy constructor (descriptor `off_274787C`)

```c
int __thiscall sub_441FE0(int this, int a2, int a3)      // this = SOURCE component, a2 = reuse
{
  v4 = sub_A38120((int)off_274787C[0], a2);              // allocate a NEW component
  sub_717D40(v4, a3);                                    // companion / anim sub-object
  sub_A2D870(v4 + 32, this + 32, 0);                     // +0x20  <-- THE MODEL, copied
  sub_616640(*(unsigned __int16 *)(this + 42), dword_4DD5EE0);
  sub_A2D9B0(*(_DWORD *)(v4 + 36), *(_DWORD *)(this + 36), *(unsigned __int16 *)(this + 42), 0); // +0x24 array
  sub_A2D870(v4 + 44, this + 44, 0);                     // +0x2C
  *(_DWORD *)(v4 + 48) = *(_DWORD *)(this + 48);         // +0x30
  *(float *)(v4 + 52) = *(float *)(this + 52);           // +0x34
  sub_A2D870(v4 + 64, this + 64, 0);                     // +0x40
  v5 = sub_64A310();
  sub_A275A0(v5, v4 + 120, this + 120, a3);              // +0x78 nested component vector
  ...
  sub_A2B760(v4 + 84, this + 84, 0);                     // +0x54
  *(_BYTE *)(v4 + 138) = *(_BYTE *)(this + 138);         // +0x8A
  return v4;
}
```

**Copied:** `+0x20` (model), `+0x24` array / `+0x2A` count, `+0x2C`, `+0x30`, `+0x34`, `+0x40`, `+0x54`,
`+0x78` vector, `+0x8A`.
**Not copied:** `+0x124`, `+0x128`, `+0x12C` (all three written *after* the copy in `0x45A830`), the pose
buffers `+0x134/+0x138/+0x140/+0x144` (allocated only by `sub_44FEB0`, called only from `0x45A830`), and
the flag byte `+0x335` (bit 4). No `+0x8` copy either (see §1.3).

### 2.4 Answer, item by item

* **Deep or shared?** **Deep object copy per component, through the component manager** — a distinct
  object allocated from its own descriptor; child entities are deep-copied *and* re-parented
  (`child+0x58 = duplicate`). Not a pointer/refcount share of the component.
* **The skeleton's `SkeletonComponent` would be:** **(i) a distinct object with its own `+0x20` model
  — but with no rig and no pose buffers** (that is (i) in *identity*, not (i) in *readiness*). It is
  **not (ii)**: because the object is distinct, the ghost would **not** animate identically to the
  player once driven — the pose buffers it would use do not exist yet, and it does not alias the
  player's.
* **Is the animation driver attached?** The *tick* (`0x453740`, slot 44) is generic and dispatched per
  component, so the driver exists — but its precondition `*(component+0x134) != 0` **fails** on a
  duplicate. **M5 alone is therefore not sufficient; M3 is still required** (`0x45AA90`, or M2 with the
  inherited model, since `0x45ABB0` auto-runs `0x45A830` when `+821 & 4` is clear — and the copy ctor
  does not copy `+0x335`, so it *is* clear).

**Net:** duplicating the player's body **does** hand you a valid `model` for free at
`duplicateSkeleton+0x20` — which is exactly the Q1 gap — but it does **not** hand you a live rig. It
converts the sequence from **M1+M2+M3+M4+M5 with an unknown model** into **duplicate + M3 (+M5)**.

---

## 3. Verdict

**(BOTH) — DUPLICATE first, then ATTACH becomes cheap.**

**Why DUPLICATE first:** it removes the only unverified link in the ATTACH route. On the attach route
the model must be produced as `sub_A0BE50(byte_4DD5FA0, 0, visualDescriptor)`, and *no verified field on
the spawned body carries that descriptor*. On the duplicate route the model arrives already bound at
`duplicateSkeleton+0x20`, because the copy constructor copies `+0x20` (`sub_A2D870(v4 + 32, this + 32, 0)`)
and `0x45A830` reads precisely that field. The residual work is one call (M3) plus, if the entity update
does not tick slot 44, M5.

**Sequence for the duplicate route (verified parts only):**

```
D1  dup = EntityGroup::Duplicate(playerEntityGroup)        0x503600   (already used for the ghost)
D2  skel = sub_520F80(dup + 0xE1, dup)                     find the duplicated SkeletonComponent
D3  (*(vt[21]))(skel, 0, 0)                               0x45AA90 phase 0 -> 0x45A830 rebuild
    // or M2 with the inherited model: sub_45ABB0(skel, &(skel+0x20)) -- but D3 is simpler
D4  per-frame: 0x453740(skel)                              slot 44, if not ticked
```

M1/M2/M4 drop out: the component was constructed by the copy ctor, its model is inherited, and it is
already attached to the duplicate.

**Why ATTACH remains viable:** if a *different* body is required, `sub_528300` (`Entity::addVisual`) is
the engine's own M1–M4 and the sole caller of M2 — supplying a valid `visualDescriptor` gives
`create-if-absent` (`sub_522060`) + model resolve (`sub_A0BE50`) + M2 + M3 in a single call.

**Ordering caution:** `0x45A830` derefs `component+0x8` unguarded (`*(float *)(v6 + 112)`) and `+0x8` is
not written by M1/M2/M3. Build the rig **after** the component is attached to its entity, or the
rebuild will deref garbage. `UNPROVEN`, but it is a sequencing constraint on both routes.

---

## 4. Smallest live probe that settles it (`ops/tools/memdiff.py`)

One run, two questions. `snap --heap` is **required**, because `+0x134` is a pointer to a heap buffer;
the changed bytes are not in the module images.

```
# 0. mod logs, in-game:  pid, playerEntity, ghostEntity,
#    playerSkel = sub_520F80(playerEntity+0xE1, playerEntity)
#    ghostSkel  = sub_520F80(ghostEntity+0xE1,  ghostEntity)
#    and these five dwords for each skeleton (log hex):
#      skel+0x20  model      skel+0x08  (owner?)    skel+0x124
#      skel+0x128 hierarchy  skel+0x134 pose buffer
#    plus *(u32*)(entity+0xB0)  (render record) and the first 0x40 bytes at renderRecord+0xE0

# 1. Q1: does the duplicate inherit the model?
#    PASS iff playerSkel+0x20 == ghostSkel+0x20 (both non-zero).
#    (Read them from the mod's log line above; no tool needed beyond the log.)

# 2. Q2: is the duplicate's rig live?  -- the differential (rule 8)
py -3.14 ops/tools/memdiff.py watch --pid <pid> --addr <ghostSkel+0x134> --format u32 --hz 2
#    static non-zero pointer = the rig exists but may still be unposed
#    0                       = confirmed no pose buffer -> D3/M3 is required

py -3.14 ops/tools/memdiff.py snap --pid <pid> --heap --out ops/evidence/snap-a.md
#    wait ~1 s
py -3.14 ops/tools/memdiff.py snap --pid <pid> --heap --out ops/evidence/snap-b.md
py -3.14 ops/tools/memdiff.py diff --a ops/evidence/snap-a.md --b ops/evidence/snap-b.md --out ops/evidence/pose-diff.txt
#    Run it TWICE: once for ghostSkel, once for playerSkel as the positive control.
#    PASS = >=1 changed 4- or 8-byte word inside the buffer that ghostSkel+0x134 points at.
#    FAIL = zero changes there while playerSkel's buffer changes -> the duplicate is rigless.
```

Record both snapshots' address + hash + sample pairs next to the entity pointer, so this stays a
differential rather than an eyeball.

**Second probe, only if D3 is attempted:** read `ghostSkel+0x8` **before** calling `0x45AA90`. If it is
`0` and the model at `+0x20` is valid, `0x45A830` will take the block and deref `v6+0x70` at address
`0x70` — i.e. expect an access violation. In that case attach first (M4) or provision `+0x8` first.

---

## 5. Rule 6 blocks

```
CLAIM: No verified field on the already-spawned (builder) body holds a valid `model` for M2.
METHOD: xrefs_to 0x45ABB0 (limit 300, xref_count 2, more=false); decompile 0x45ABB0 (17 lines,
        truncated=false), 0x45A830 (full), 0x45AA90 (full), 0x7145C0 (full), 0x528300 = Entity::addVisual
        (full, 0x4dc); xrefs_to 0x528300 (limit 300, xref_count 4, more=false, all data = vtable cells);
        decompile 0x128300 attempted -> "No segment found"; 0x128300 is an RVA whose VA is 0x528300.
COVERED: SP idb only (rule 4, MP not opened). Covered: the M2/M3 call trees and the single M2 caller.
        NOT covered: the contents of the render record at entity+0xB0 (the dispatch's candidate #1) —
        the field was never read, so "the render record does not hold a model" is NOT claimed; the
        entity's template/archetype object was not walked; the second M2 xref 0x45AC34 sits in an
        undefined band (rule 2) and was not defined/scanned. All 4 addVisual xrefs are data, so no
        >1-level-up caller exists to read.
NAMES: 0 named functions in this chain; nothing rests on a name except "Entity::addVisual" and
       "Entity::Duplicate", which are labels attached by this document, not idb names.
VERDICT: NEGATIVE for "a verified model field exists on the spawned body". The POSITIVE result is the
         model expression `sub_A0BE50(byte_4DD5FA0, 0, visualDescriptor)` and the field
         `skeletonComponent+0x20`. Candidate #1 (render record +0xB0) is OPEN, not disproved.
```

```
CLAIM: M2 (`0x45ABB0`) does not write `component+0x8`; it writes `component+0x20`.
METHOD: decompile 0x45ABB0 (full, 17 lines, include_addresses=true). The only component store is
        `_InterlockedExchange((volatile __int32 *)(this + 32), v3)` = +0x20. `+0x8` is read, never
        written, in 0x45A830 (`v6 = *(_DWORD *)(this + 8)`).
COVERED: these two functions, full bodies. NOT covered: who *does* write +0x8 (see §1.3 table: M1, M2,
        M3, the base init and the copy ctor are each excluded by a full decompile; `sub_506570` at the
        M4 site is the remaining candidate and was not decompiled).
NAMES: n/a (all sub_*).
VERDICT: NEGATIVE on the dispatch's premise — and it is a *positive* correction: the "one unverified
        link" is not +0x8. +0x8's writer stays UNPROVEN and is a sequencing risk, not a model gap.
```

```
CLAIM: EntityGroup::Duplicate does not deliver a SkeletonComponent with pose buffers.
METHOD: decompile 0x503600 (full), sub_52A980 Entity::Duplicate (full), sub_5034B0 (full),
        sub_441FE0 SkeletonComponent copy ctor (full), sub_717D40 (full), sub_9F0B10 (full).
COVERED: the field set of the skeleton copy ctor is enumerated exhaustively from its body (12 copies).
        Pose buffers +0x134/+0x138/+0x140/+0x144 are allocated by sub_44FEB0, whose only caller in the
        chain is 0x45A830 — and 0x45A830 is not reachable from 0x441FE0 or 0x52A980. NOT covered: the
        three managers sub_5B0B30 / sub_6B3F80 / sub_A26F10 were not opened, so a manager that
        *initialises* a copy after the copy ctor is not excluded; that is what the live probe measures.
NAMES: n/a.
VERDICT: NEGATIVE for "the duplicate arrives rigged"; POSITIVE for "the duplicate arrives with the
        model at +0x20".
```

---

## 6. Artifacts touched

* `AC4BFSP.exe.i64` opened read-only (`87925d18`), closed; no renames, no comments, no `define_func`.
* Rule 10 limits used and stated: `xrefs_to` limit **300** at both M2 and addVisual (2 and 4 results,
  `more: false` each); no `find_bytes` call was made in this session.
* `STATUS-TRUTH.md` not touched.
