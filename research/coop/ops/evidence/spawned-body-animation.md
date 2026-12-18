# Spawned-body animation — does the `EntityBuilder` body have a skeleton, and what writes its pose?

Date: 2026-11-10. Binary under test: **`AC4BFSP.exe.i64`** (single-player), idb
`D:\AC4-RE\ida\AC4BFSP.exe.i64`, IDA session `6eff8ed1`, imagebase `0x400000`, `hexrays_ready`.
**`AC4BFMP.exe` was NOT opened for this item** — every claim below is SP-only (rule 4). The sha256 of
the image was **not re-measured this session**; the pin in `RULES-RE.md` §4 (`bc11ad79…ab5150`) is the
only digest on record.

Question: *does the `BuildEntityWithSelector` body have a skeleton/animation component at all, and what
normally writes its pose each frame?* Answer below is **(A)-shaped, with a mechanical correction to what
"absent" means**, and the pose driver is named and located.

---

## 0. Method, and the limits of every query (rule 10)

| query | limit | result | complete? |
|---|---|---|---|
| `find_bytes "20 94 74 02"` (descriptor `0x02749420`) | **1000** | n=**1** @ `0x274787C` | `cursor.done = true` |
| `xrefs_to 0x5FAC00` | **300** | 1 (data, `0x1E577D4`) | `more=false` |
| `xrefs_to 0x441FE0` | **300** | 1 (data, `0x1E41E64`) | `more=false` |
| `xrefs_to 0x453740` | **300** | 1 (data, `0x1E41F08`) | `more=false` |
| `xrefs_to 0x507020` | **300** | **214** (all code) | `more=false` — matches the 214-callers anchor |
| `xrefs_to 0x506570` | **300** | 2 (both inside `sub_507020`) | `more=false` |
| `xrefs_to 0x2747860` (descriptor-array base) | **300** | 0 | `more=false` |
| `xrefs_to 0x274787C` | **300** | 3 | `more=false` |

No result came near its limit, so none of the counts above is a page.

---

## 1. Rule 11 — what was already on disk before any binary search

`py -3.14 ops/tools/known.py <term>` for all six terms. **Terms that returned nothing** (recorded so the
search space is real, rule 6):

* `anatomy` — **0 classes, 0 index rows, 0 units.json hits**; only 2 prose mentions (`entity-id.md`,
  `objectid-anatomy.md`) about object-id anatomy, unrelated.
* `rig` — **0 exact class matches**; the 19 class hits are substring matches (`RigidBody`,
  `Trigger*`, `ActionTrigger*`). `units.json`: 0.
* `pose` — 2 classes, neither relevant (`ActivityWaitInAcrobaticPose`,
  `GenericAIExposedValues`); 1 index row, unrelated (`entity-child-list.md`).
* `skeleton` → **`0x01E41E58 desc 0x02749420 id 1912448839 SkeletonComponent`** (1 class);
  `animation` → 19 classes (incl. `BulkSkeletalAnimation 0x01E80158`, `TransitionAnimationComponent`);
  `bone` → 9 classes (incl. `Bone 0x01E59890 id 2507411529`, `BoneModifier 0x01E5A800`).

**The prior art that mattered** (and would have been missed by starting at the binary):

* `ops/evidence/DOC-2026-10-29/STATUS.pre-regeneration.md` — *"Why #1 glides (the decisive detail): the
  spawned body has **no walk-child skeleton**"*.
* `MODLOG.md:2169-2174` — *"the spawned body has **no walk-child** … never fires →
  `[PoseMirror] mirrored=0 rwrites=0` → the body **glides** (position only, no anim)"*.
* `ANIM-PIPELINE.md` §0/§1 — the c14 object (`vt 0x01E41E58`), `+0x134` LOCAL pose, `+0x138` ACTIVE
  WORLD, `+0x13C/+0x140/+0x144` pool, init `FUN_0044FEB0`, compose `FUN_00769420`.
* `ref/AC4Coop/src/phase1.cpp` — the **proven-positive** "is a character" predicate is a walk of the
  entity's **component array** testing `vt == 0x01E41E58` (`:4480`, `:4667`, `:5251`, …). So in this
  engine `SkeletonComponent` is an **entity component**, not a child entity.

`grep PoseMirror` in `ref/AC4Coop/src/phase1.cpp` returned **0** — that log line lives in another
translation unit (not chased; irrelevant to the verdict).

---

## 2. The builder path, quoted

### 2.1 `BuildEntityWithSelector` = VA `0x5FAC00` = builder vtable **slot 17**

`xrefs_to 0x5FAC00` = **1 data reference**, `0x1E577D4` = `0x1E57790 + 0x44`. It is **never called
directly**; there is no code xref at all. `sub_5FAC00` is 14 lines and contains no component work:

```c
int __thiscall sub_5FAC00(void *this, _DWORD *a2, int a3)
{                                   // a2 = out entity**, a3 = the duplicated RowSelector
  sub_7A22F0(a3);  sub_79DD50(a3);  sub_A2D5A0(0, 1);
  *a2 = (*(int (__thiscall **)(void *, int))(*(_DWORD *)this + 76))(this, a3);   // slot 19
  (*(void (__thiscall **)(void *, _DWORD *, int))(*(_DWORD *)this + 64))(this, a2, a3); // slot 16
  sub_A2F320();
  v4 = sub_162BEE0(a3);  sub_8B2B10(v4);                                          // queue flush
  return sub_7A2380(a3);
}
```

Vtable `0x1E57790` (read with `get_bytes`, stride 4): slot 19 (`+0x4C`) = **`0x5FD520`**,
slot 16 (`+0x40`) = **`0x79BC50`**, slot 17 (`+0x44`) = `0x5FAC00` ✓.

`sub_8B2B10` is a deferred-list flush (`sub_42EAB0` on a list at `[this]`, flag bits `0x4000/0x8000`),
**not** an attach.

### 2.2 Slot 19 = `0x5FD520` — "make the entity" = **clone a template through its own vtable slot 3**

```c
int sub_5FD520(int this)
{
  v2 = sub_5FAC60(this);                                        // template/row array
  v3 = **(_DWORD **)v2 & (*(int *)(*(_DWORD *)v2 + 8) >> 31);   // pointer + "loaded" sign bit
  if ( v3 ) {
    v1 = (*(int (__thiscall **)(int, _DWORD, _DWORD))(*(_DWORD *)v3 + 12))(v3, 0, 0);  // slot 3 = CLONE
    sub_526590(v1);                                             // activate flags/spatial
    sub_A2E820();                                               // job flush
  }
  return v1;
}
```

`sub_5FAC60` returns either `this+128` (no rows) or an entry of an 8-byte array at `this+148`
(count u16 at `this+154`) for which `sub_656110(entry+4, 0)` is true.

### 2.3 Slot 16 = `0x79BC50` — the build is a **4-phase state machine**, phases 0/2/4/5

```c
int __thiscall sub_79BC50(void *this, _DWORD *a2, int a3)
{
  if ( *a2 || (result = (*(…)(*(_DWORD *)this + 56))(this, a2, a3, 0), *a2) ) {   // slot 14, phase 0
    (*(…)(*(_DWORD *)this + 56))(this, a2, a3, 2);  sub_A2D660();                  // phase 2
    (*(…)(*(_DWORD *)this + 56))(this, a2, a3, 4);                                // phase 4
    return (*(…)(*(_DWORD *)this + 56))(this, a2, a3, 5);                         // phase 5
  }
  return result;
}
```

Slot 14 (`+0x38`) = **`0x5FD560`** = the recursive phase walker:

```c
  if ( …this test… )  dword_2AC3798 = sub_79BC20(*a2);        // per-phase pointer staging
  if ( … && *(_DWORD *)(a3 + 4) )  dword_27AFCCC = *(_DWORD *)(a3 + 4);
  if ( a4 <= 1 && !*a2 ) { … *a2 = slot19(this,a3) … }        // entity created in phase 0 only
  sub_7A8860(a2, a3, a4);                                     // <-- ROW SELECTION (below)
  (*(void (…))(*(_DWORD *)this + 72))(this, a2, a3, a4);      // slot 18, per phase
  …
  while ( v8 < *(unsigned __int16 *)(a3 + 26) ) {             // recurse into every builder element
    v9 = *(_DWORD **)(*(_DWORD *)(a3 + 20) + 4 * v8);
    if ( v9[3] != 97799 || v9[4] != 1 || a4 >= 2 )
      if (v10) (*(…)(*(_DWORD *)v10 + 56))(v10, a2, a3, a4);  // element slot 14, same phase
  }
```

### 2.4 `sub_7A8860` — **components are attached by row objects, phase-masked**

```c
  if ( a4 < 2 || (dword_27AF7EC[a4] & *((_DWORD *)this + 30)) != 0 ) {   // row's phase mask
    … for each 64-byte row record at *((_DWORD *)this + 5), count u16 at this+0x1A:
        if ( a4 < 2 || *(_DWORD *)v21 == a4 || *(_DWORD *)v21 == 6 ) {
          … *(_BYTE *)(v21 + 28) = 1;
          (*(…)(*(_DWORD *)this + 60))(this, v25, v20, a2, a3, a4);      // slot 15 = row install
```

So the answer to *"does the built entity come with a skeleton/animation component attached"* is:

> **`BuildEntityWithSelector` attaches nothing itself.** The entity is a **clone of a template**
> (slot 3, §2.2) and every additional object comes from **per-row `slot 15` installers** selected by a
> 48/64-byte row table and a per-phase mask. There is **no unconditional skeleton step** anywhere in
> `0x5FAC00` / `0x5FD520` / `0x79BC50` / `0x5FD560` / `0x7A8860`.

---

## 3. `SkeletonComponent` is cloneable, and its pose driver is a virtual on the component

The descriptor occurs **once in the whole image** (`find_bytes "20 94 74 02"`, limit 1000, n=1) at
`0x274787C`, a cell of a descriptor-pointer array starting `0x2747860`
(`0x027477A0, 0x027477C0, 0x027477E0, 0x02747800, 0x02747820, 0x02747840, 0x02749000, 0x02749420, …`).
`xrefs_to 0x2747860` = 0 → the array is indexed from a base computed in code, not taken by address.

`xrefs_to 0x441FE0` = **1 data xref, `0x1E41E64`** = `0x1E41E58 + 0xC` = **SkeletonComponent vtable
slot 3 = CLONE**. `sub_441FE0` is the copy constructor and confirms the anchor:

```c
int __thiscall sub_441FE0(int this, int a2, int a3)
{
  v4 = sub_A38120((int)off_274787C[0], a2);        // generic construct, descriptor 0x02749420
  sub_717D40(v4, a3);
  sub_A2D870(v4 + 32, this + 32, 0);               // +0x20
  sub_A2D9B0(*(_DWORD *)(v4 + 36), *(_DWORD *)(this + 36), *(_WORD *)(this + 42), 0);
  sub_A2D870(v4 + 44, this + 44, 0);               // +0x2C
  *(_DWORD *)(v4 + 48)  = *(_DWORD *)(this + 48);
  *(float *)(v4 + 52)   = *(float *)(this + 52);
  sub_A2D870(v4 + 64, this + 64, 0);               // +0x40
  v5 = sub_64A310();
  sub_A275A0(v5, v4 + 120, this + 120, a3);        // +0x78 handle copy (through DuplicationManager)
  …  *(_WORD *)(v4 + 136) = … bit 0x1000 …        // +0x88 flag
  sub_A2B760(v4 + 84, this + 84, 0);  *(_BYTE *)(v4 + 138) = *(_BYTE *)(this + 138);
  return v4;
}
```

`xrefs_to 0x453740` = **1 data xref, `0x1E41F08`** = `0x1E41E58 + 0xB0` = **SkeletonComponent vtable
slot 44 = per-frame update**. That is the driver, and it is a self-contained virtual:

```c
void __thiscall sub_453740(int this, int a2)
{
  if ( *(_DWORD *)(this + 308) ) {                    // +0x134 LOCAL pose must exist
    sub_D587F0((LPCRITICAL_SECTION *)(this + 260));   // +0x104 lock
    sub_431E90(0);
    sub_453330(this);                                 // <-- the pose work
    sub_425E00(this);
    sub_AC6580((LPCRITICAL_SECTION *)(this + 260));
  }
}
```

`sub_453330` (= `FUN_00453330` in `ANIM-PIPELINE.md`, now confirmed with offsets):

```c
  if ( *(_DWORD *)(this + 308) ) { sub_75A260(this + 208); sub_75A260(this + 208); }  // +0x134, +0xD0 root push
  v3 = (*(unsigned __int16 *)(this + 136) >> 3) & 7;      // +0x88 = compose level 0..7
  if ( v3 ) {
    if ( *(_DWORD *)(this + 508) ) sub_6934B0(v2);         // +0x1FC  anim-graph tick A
    if ( *(_DWORD *)(this + 584) ) sub_5757C0(v8);         // +0x248  anim-graph tick B
    if ( (*(_BYTE *)(this + 823) & 0xF) < *(_WORD *)(this + 102) )
       sub_583730(*(_DWORD *)(this + 308), *(_BYTE *)(this + 823) & 0xF, *(_DWORD *)(this + 300));
  }
  if ( v3 >= 3 ) sub_42B0E0(this);
  if ( v3 > 0 && *(u16 *)(*(_DWORD *)(this + 308) + 140) ) sub_44FB70(this);
  if ( *(_DWORD *)(this + 508) ) sub_67E9A0(v11);          // anim-graph tick C
  if ( *(_BYTE *)(this + 200) ) sub_42B130(this);           // +0xC8
  sub_431620(this);
  return sub_769150(*(_DWORD *)(this + 312), (*(u16 *)(this + 136) >> 6) & 7);   // +0x138, level
```

and the compose itself:

```c
int __thiscall sub_769150(_DWORD *this, _DWORD *a2, int a3)
{
  result = *(unsigned __int16 *)(*(this + 40) + 62);        // +0xA0 = node desc, +0x3E = u16 BONE COUNT
  v4 = a2 ? a2 : this;                                     // dst = +0x138 ACTIVE WORLD
  if ( *(_WORD *)(*(this + 40) + 62) )
  {
    result = sub_7609D0(0, result, v4, this, a3);          // (startBone, boneCount, dst, src, level)
    v4[35] &= 0xE7FFFFFF;
  }
  return result;
}

// sub_7609D0: mode dispatch on rig +0x90  —  1 => sub_759A80 (PACKED, 0x10 stride);
// otherwise the FLOAT path, which indexes the 7-byte per-bone entry array:
//   v7 = (unsigned __int8 *)(*(_DWORD *)(a4[40] + 72) + 7 * a2);   // desc+0x48, 7 bytes/bone
```

**Pose-write chain (all VAs):**

```
SkeletonComponent vtable 0x1E41E58, slot 44 (+0xB0 = 0x1E41F08)
  → sub_453740                  lock; needs +0x134
    → sub_453330                root push (sub_75A260 on +0xD0); anim ticks on +0x1FC/+0x248;
      │                         compose level +0x88
      └→ sub_769150(+0x138, level)
         → sub_7609D0(0, u16[desc+0x3E], dst, src, level)
            ├ mode==1 → sub_759A80   packed i16, stride 0x10
            └ mode!=1 → float path   7-byte node entries at desc+0x48, stride 0x20 {T@0, Q@0x10}
```

This is the write of `+0x138` (ACTIVE WORLD) from `+0x134` (LOCAL) each frame. `+0x134` itself is written
by the anim-graph ticks (`sub_6934B0`, `sub_5757C0`, `sub_67E9A0`) inside the same call.

**Honest gap:** I quoted the compose *entry*, the bone count source (`desc+0x3E`) and the mode dispatch,
but **did not** dump the inner per-bone store instruction of `sub_7609D0` (319 lines; only its first 120
were read). The store address to read next is inside `sub_7609D0`'s float branch around `0x760Dxx` /
the packed branch `sub_759A80`. Everything above the store is verified.

---

## 4. Does the built body get a skeleton? — **(A), with the mechanism named**

Two independent static facts decide the shape of the answer:

1. `BuildEntityWithSelector` has **no component code of its own** (§2). The only objects it creates are
   (a) a **virtual clone of a template** (slot 3) and (b) whatever **row installers** (slot 15) add,
   filtered by `dword_27AF7EC[phase] & row->[0x78]` and the row's own `[row]==phase || 6` test.
2. `SkeletonComponent` is created by `sub_A38120(desc 0x02749420, …)` and initialised by the ctor
   `FUN_0044FEB0` (`ANIM-PIPELINE.md` §1, HIGH: `+0x134 = FUN_0076DF20(hier,…)`,
   `+0x138`, `+0x140` pool, `+0x128` hierarchy RESOURCE, then `FUN_00769420(+0x138,+0x134,5)`).
   **`sub_441FE0` alone does not build the rig** — it copies `+0x20…+0x120` from an existing one.

Therefore: an entity produced by the builder has a skeleton **iff** the template clone or a row installer
produced one, and a component constructed from scratch needs `FUN_0044FEB0(hierarchy_resource)` before it
has `+0x134`/`+0x138` at all — `sub_453740` bails immediately on `*(this+0x134) == 0`.

The historical live record (`dist/spawnbody-v1/NOTE.txt`, `MODLOG.md:2169-2174`,
`STATUS.pre-regeneration.md`) says the spawned body had **no walk-child skeleton** and
`[PoseMirror] mirrored=0 rwrites=0`. Because the component walk used to say that
(`vt == 0x01E41E58` over the component array) is the *same* predicate that works on live NPCs
(`phase1.cpp:4480`), that observation is (A): **component absent on the spawned body**.

**Where the attach goes, if the fix is (A):**

```
sub_A38120(0x02749420 /* SkeletonComponent desc */, 0)     // 1. allocate  (generic construct)
FUN_0044FEB0(newSkel, hierarchyResource, …)                // 2. ctor: builds +0x134/+0x138 pool
                                                           //    (+0x128 = hierarchy resource from the model)
sub_507020(entity, newSkel, …)                             // 3. attach to the entity's component list
                                                           //    (214 callers; sub_506570 is its inner add)
```
and, once attached, **nothing else has to be registered** to advance the pose: the per-frame entry is
vtable **slot 44** `sub_453740(component)` — `__thiscall`, one pointer, no manager argument
(it takes `this+0x104` as its own lock). The alternative is a **deep clone** of a live character's
skeleton: `(*(*(skel)+12))(skel, 0, 0)` under an active `DuplicationManager` scope, i.e. exactly
`RowSelector::Duplicate`'s discipline — `sub_441FE0` copies `+0x78` through `sub_A275A0(…, a3)`, so the
clone is only valid inside that scope.

**Open point that would move the answer to (B):** I did **not** establish who calls slot 44 in the
normal per-frame pass. If the entity update walks the component array and calls slot 44 on every
component, then an attached component is driven automatically; if only registered "animatables" are
ticked, a mod must call `sub_453740` per frame. Either way the driver is callable with an entity's
component pointer, which is what matters for the fix.

---

## 5. Verdict

**(A) — the `EntityBuilder` route does not itself produce a skeleton/animation component.** It clones a
template (slot 3) and lets **row objects (slot 15)** install components under a per-phase mask
(`dword_27AF7EC[phase] & row->[0x78]`); `BuildEntityWithSelector` (`0x5FAC00`) contains no attach step.
Consistent with the 2026-10-11 run: no `vt 0x01E41E58` component on the spawned body → glide.

**Pose writer: `sub_453740` (SkeletonComponent vtable slot 44, `0x1E41F08`) → `sub_453330` →
`sub_769150` → `sub_7609D0`.** The write of the world pose happens in `sub_7609D0`; `+0x138` is the
destination, `+0x134` the source, bone count from `desc+0x3E`, stride 0x20 float / 0x10 packed by
`rig+0x90`.

**Builder attaches skeleton: no.** It is a separate step — `sub_A38120` + `FUN_0044FEB0` + `sub_507020`
(or a `DuplicationManager`-scoped clone via `sub_441FE0`) — and after that the pose advances through a
virtual on the component itself, which a mod may call directly.

---

## 6. Numbered live probe (settles A vs B in one run)

Use the mod's **existing** component walk — do not invent offsets; `phase1.cpp:4480` is the proven
positive control.

1. Spawn the body with `BuildEntityWithSelector` as today; log the entity pointer `E`.
2. Run the `:4480` loop over `E`'s component array and log every `vt`. **Expected if (A): no
   `0x01E41E58`.** If `0x01E41E58` *is* present, the 2026-10-11 "no walk-child" report was a wrong
   query and the answer is (B) — skip to step 5.
3. If (A): record the count of components on a live NPC beside `E`'s — the delta names what else the
   row installers skipped (anim component / behaviour / `BhvGenericNPC 0x026E34D8`).
4. If (A): `sub_A38120(0x02749420,0)` → `FUN_0044FEB0` with the model's hierarchy resource →
   `sub_507020(E, skel)`; then log `*(skel+0x134)` and `*(skel+0x138)` — **both non-null is the gate**
   for anything to compose.
5. With a skeleton present, snapshot the pose buffer twice, ~1 s apart, while the body is walking:
   `desc = *(rig+0xA0)`; `count = *(u16*)(desc+0x3E)`; `base = *(rig+0xA4)`; for each bone,
   `entry = *(u32*)(desc+0x04) + 12*idx` then offset `*(u16*)(entry+0x04)` (float mode);
   hash `base+offset .. +0x20` for all bones.
   * **identical hash + body translates ⇒ (B) confirmed, un-driven.** Then call
     `((void (__thiscall*)(void*))sub_453740)(skel)` once per frame and re-snapshot — a changing hash
     means the driver is sufficient and no manager registration is needed.
   * **changing hash + body still glides ⇒ the problem is not the pose**; it is the renderer reading a
     different buffer (the `+0x138` triple-buffer publish `sub_42B970`, or the skinning extract
     `sub_75D700`).
6. Record both snapshots (address + hash + 8 sample pairs) next to the entity pointer, so the result is
   a differential and not an eyeball (rule 8).

---

## 7. Rule 6 blocks

```
CLAIM: BuildEntityWithSelector (0x5FAC00) contains no SkeletonComponent attach step.
METHOD: xrefs_to 0x5FAC00 (limit 300, =1 data xref 0x1E577D4); decompile 0x5FAC00, 0x5FD520, 0x79BC50,
        0x5FD560, 0x7A8860, 0x8B2B10, 0x5FAC60 (all full bodies, truncated=false); vtable 0x1E57790 read
        with get_bytes and resolved slot-by-slot.
COVERED: the entire call tree of 0x5FAC00 to depth 3 on AC4BFSP.exe only. MP not opened (rule 4).
         Encoding families: direct code xref (IDA xrefs_to), vtable-slot data xref, immediate/const
         descriptor dword (find_bytes whole image, limit 1000, n=1, done=true). NOT covered:
         runtime-computed row tables, and slot 15 row installers (0x7A5DC0 is dispatched per row and
         was not enumerated — a row COULD install a skeleton; the claim is only that 0x5FAC00 does not).
NAMES: 0 named functions in the chain (all sub_*); no conclusion rests on a name.
VERDICT: NEGATIVE for "the builder attaches it itself" — the entity is a template clone (slot 3) plus
         row installers (slot 15). The positive part (row installer enumeration) is UNPROVEN.
```

```
CLAIM: the per-frame pose write is reachable only through SkeletonComponent vtable slot 44.
METHOD: xrefs_to 0x453740 (limit 300) = 1 data xref 0x1E41F08 (= 0x1E41E58+0xB0); decompile chain
        0x453740 → 0x453330 → 0x769150 → 0x7609D0.
COVERED: static xref of the vtable cell and the direct call chain. NOT covered: who *calls* slot 44
         per frame (virtual dispatch leaves no data xref) — i.e. whether an entity update pass ticks it
         generically. Also not covered: the inner per-bone store inside 0x7609D0 (only 120 of 319
         decompiled lines were read).
NAMES: n/a (all sub_*, no names used).
VERDICT: the CHAIN is a positive result; "only through slot 44" is UNPROVEN.
```

---

## 8. What was deliberately not done

* `AC4BFMP.exe` never opened — every claim is `AC4BFSP.exe` (rule 4).
* No live process was touched; no probe was run. §6 is for an operator.
* The `slot 15` row installers (`0x7A5DC0`) were not enumerated row-by-row. That is the next static step
  if the live probe finds the component present but silent: it names exactly which rows the duplicated
  selector activated and whether a skeleton row existed.
* The 23 KB `sub_58AAC0` (which also references `0x2747878`/`0x274787C`) was not decompiled; it is the
  likely serializer/registrar for that descriptor array and is a lead, not a result.
