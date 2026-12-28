# Player-spawn diff — which step in the player's own spawn builds the skeleton that `TrySpawnPuppet` never runs?

Date: 2026-11-10. Direct continuation of `ops/evidence/spawned-body-animation.md` (same binary, same
question one level up). Binary under test: **`AC4BFSP.exe.i64`** (single-player only), idb
`D:\AC4-RE\ida\AC4BFSP.exe.i64`, IDA session `2fbb46cb`, imagebase `0x400000`, `hexrays_ready`,
`strings_cache_ready` (110,374 strings).
**`AC4BFMP.exe` was NOT opened for this item** — every claim below is SP-only (rule 4). The sha256 was **not
re-measured this session**; the only digest on record is the `RULES-RE.md` §4 pin `bc11ad79…ab5150`.

**Answer in one line: (A), conditional.** The rig is built by the component's own `Initialize` virtual
(`0x45AA90` = `::Anim::SkeletonComponentInitialize`, `SkeletonComponent` vtable **slot 21**), which the
`EntityBuilder` route never calls and which `TrySpawnPuppet` also never calls. It needs **no loaded skeleton
asset** — the hierarchy is derived from the component itself — but it does dereference `*(this+0x8)` with no
null guard, so a model binding must already be present. That precondition is the one unverified link.

---

## 0. Method and the limits of every query (rule 10)

| query | limit | result | complete? |
|---|---|---|---|
| `xrefs_to 0x44FEB0` | 300 | **1** code xref (`0x45A9B6` in `sub_45A830`) | `more=false` |
| `xrefs_to 0x45A830` | 300 | **3** (`0x45AB8C` in `0x45AA90`, `0x45AC1C` in `0x45ABB0`, `0x45AC5D` in an undefined band) | `more=false` |
| `xrefs_to 0x45AA90` | 50 | **1** data xref `0x1E41EAC` = vtable-only, i.e. virtual | `more=false` |
| `xrefs_to 0x4DEEF90` | 300 | **4**, all inside `sub_12F9C90` | `more=false` |
| `xrefs_to 0x4DEEF94` | 300 | **4** = 3 in `sub_12F9C90` + 1 in `sub_1E39190` (the atexit) | `more=false` |
| `get_bytes 0x1E41E58` (240 B) | — | 60 dwords of vtable | not truncated |

All `decompile` calls returned `truncated: false` and `cursor.done: true`. No result came near its limit, so
none of the counts above is a page. **`find_bytes` was not used this session** — no absence claim below rests
on a byte-pattern search.

`xrefs_to` limits that matter for the negatives here: a **virtual call leaves no code xref**. So
"`0x45AA90` has 1 data xref" means "it is reached only through vtable slot 21", not "it is called once".

---

## 1. Rule 11 — what was on disk before any binary search

`py -3.14 ops/tools/known.py PlayerProgression`:

```
0x026AF650  desc 0x02919EA0  id 2534646111  PlayerProgressionManager  size 0x5A0
0x0272D1F8  desc 0x02ABA710  id 2672463698  PlayerProgressionManagerDLCAddon  0x54
0x026C46B8  desc 0x0296DF28  id 2726881439  PlayerProgressionCharacterData    0xDC
```
plus `ops/evidence/spawner-classes.md` and `SPAWN-RETHINK.md` naming `*(void**)0x04DEEF90` as the cached
`RowSelector`. `known.py Selectors` → **0 hits** in every section (recorded so the search space is real).

`ref/AC4Coop/src/Scimitar/PlayerProgression.h:7-13` then supplied the exact VA the dispatch asked me to
*locate, not assume*:

> `// Two cache slots the engine fills when the local player spawns. Both are written only by 0x12F9C90`
> `// (PlayerProgressionManager::LoadEntityBuilderAndSelectorsForPlayer); no other function touches them.`

Confirmed against the binary in §0: **the only code that touches `0x04DEEF90`/`0x04DEEF94` is `0x12F9C90`**
(plus the atexit thunk). The prior note's "around `0x12F9xxx`" is exactly `0x12F9C90`.

A second, independent name source: `ops/evidence/ps3_structs/index_funcs.tsv:4184982` carries the DWARF
`DW_TAG_subprogram LoadEntityBuilderAndSelectorsForPlayer` at PS3 VA `0xCF92948` — a name, not a PC address,
so it contributes no offset (rule 5).

---

## 2. The player spawn function, quoted

`char __thiscall sub_12F9C90(volatile signed __int32 *this, int *a2, int *a3, int a4, int a5, int a6)`
— size `0x3E1`, 157 decompiled lines. Ordered act list, verbatim from the body:

| # | call | what it does |
|---|---|---|
| 1 | `v39 = sub_17EB250(a2)` | resolve the progression/actor record |
| 2 | `v7 = sub_12D5A70(v6)`; `v8 = (int**)(v7+12)` else `&off_27F3F90` | pick the data sub-object, default table |
| 3 | `v9 = sub_12E7BC0(v8, a4, &a2)` | **resolve the builder handle** (`a2` receives the `HandleContainer`) |
| 4 | `v10 = sub_609670()`; compare with `sub_12D59D0(&a2)` | is this the local player? |
| 5 | `sub_12DD770(a2[3], a2[4], &a3)` | bind the handle's resource id |
| 6 | `if ((dword_4DEEF98 & 1)==0) { dword_4DEEF94 = &dword_4DD5F8C; atexit(sub_1E39190); }` | seed the **builder-handle cache** (once) |
| 7 | `if (dword_4DEEF90 && a2 == (int*)dword_4DEEF94 && sub_7A44A0(a5) && ((a2[2]>>31)&*a2)!=0) { sub_16A8F70(&a3); return 0; }` | early-out: builder already cached for this player |
| 8 | `v20 = sub_17E6BB0(&a4, this+140, 2)` | resolve/lookup by id |
| 9 | `v24 = sub_A085B0(24,4,…); v19 = sub_4061F0(24,4,v24)`; `*v19 = &off_25A8F38` | allocate a 24-byte **request/functor** object |
| 10 | `v19[4] = sub_12F4B50(a5)` (20-byte alloc) | attach the per-player payload |
| 11 | `v29 = sub_80AC30(dword_4DEEF90); sub_7A3C90(v28); (*(…+20))(…, v28, v29)` | **free the previous selector** |
| 12 | `sub_A2D5A0(1,0); v30 = sub_7A3BD0(0,0); sub_A2F320();` | **create a new `RowSelector`** |
| 13 | `dword_4DEEF90 = v30; dword_4DEEF94 = a2` | **cache selector + builder handle** |
| 14 | `sub_A2A6C0(0, sub_A3FB90(), sub_A3FBA0(), a2[3], a2[4], &off_27F3F90, sub_12CBE70, this, v19, 1, 0)` | **enqueue a deferred command** whose callback is `sub_12CBE70` |

**There is no `BuildEntityWithSelector`, no `sub_507020`/`sub_506570`, no `sub_A38120(0x02749420)`, no
`FUN_0044FEB0`, no `sub_441FE0`, no `world->AddEntity`, and no anim-set/anim-graph bind anywhere in
`0x12F9C90`.** The entity is not built here. This function *loads* the builder + selector, caches them, and
hands a record to a deferred queue.

The deferred callback chain, decompiled:

```c
int __cdecl sub_12CBE70(int a1, int a2, int a3, int a4, int a5)      // 0x12CBE70
{ v8[0] = sub_12B3AC0; v8[1] = 0;
  v5 = sub_16ABF40(v7, a5, v8);            // build a functor {release=sub_12B3AC0}
  return sub_5A8A40(v5, 0); }              // -> 0x5A8A40 -> 0x5A85C0

int __thiscall sub_5A85C0(int this, __int64 *a2, char a3)            // 0x5A85C0
{ … v11[0] = 3; v11[1] = v11[2] = &dword_4DD5F8C; v12 = *a2; v13 = a2[1];
  if (a3 && byte_276DEDA) { lock(this+252); grow if needed; ++*(u16*)(this+286);
      sub_5965E0(v11); … }                 // push a 64-byte record, capacity +284, count +286
  else { lock(this); if (*(this+44) > *(this+32)) { …; sub_5965E0(v11); } … }
  return sub_5957D0(v11); }
```

So the last step is a **ring-buffer push of a 64-byte command record** (`sub_5965E0`), not a spawn. **The
consumer of that queue was not identified** (see §7, UNPROVEN).

---

## 3. What actually builds the rig — the crux

`spawned-body-animation.md` §4 listed `sub_A38120` + `FUN_0044FEB0` + `sub_507020` as "the" attach sequence
and flagged that `FUN_0044FEB0`'s input was unknown. It is now known, and the answer is **not an asset load**.

### 3.1 `FUN_0044FEB0` has exactly one caller: `sub_45A830`

```
xrefs_to 0x44FEB0 -> 1 code xref, 0x45A9B6, inside sub_45A830 (size 0x206)
xrefs_to 0x45A830 -> 3: 0x45AB8C in sub_45AA90 ; 0x45AC1C in sub_45ABB0 ; 0x45AC5D (no function defined there)
```

### 3.2 `sub_45AA90` is `::Anim::SkeletonComponentInitialize` — `SkeletonComponent` vtable slot 21

```c
int __thiscall sub_45AA90(int this, int a2, int a3)          // 0x45AA90, size? (guard string below)
{
  if (dword_27BF080 == 2)
    (*(…+44))(…, "::Anim::SkeletonComponentInitialize");    // string @ 0x1E42470
  v4 = a2;
  result = sub_7145C0(a2, a3);
  if (!byte_27F4AC6) { …handle-resolve + a duplicate-removal loop over this+36/this+42… }
  if (!v4 || v4 == 2)
    result = (int)sub_45A830(this);                          // <-- the rig is built for phase 0 and 2
  if (dword_27BF080 == 2) return (*(…+48))(…);
  return result;
}
```

Its single xref is **`0x1E41EAC` = `0x1E41E58 + 0x54` = slot 21** (measured, not counted by hand:
`0x54/4 = 21`). Confirmed by the vtable bytes at `+0x54` = `90 AA 45 00`. So it is a **virtual** — the
component framework calls it, and `xrefs_to` can therefore never show who does.

### 3.3 `sub_45A830` — the actual rig init, and its input

```c
_DWORD *__thiscall sub_45A830(int this)                       // 0x45A830
{
  *(_BYTE*)(this+821) |= 4u;
  v2 = sub_A0BDE0(byte_4DD5FA0, 0, this);                     // refcounted wrapper -> this+84
  …
  sub_716620(this+576); sub_450330(this); sub_432A00(this); sub_A385C0(1);
  *(_WORD*)(this+422)=0; +446=0; +430=0; +438=0; +454=0; +462=0;
  sub_515840(this+104); sub_515840(this+112); sub_4319F0(this);
  if (*(this+296)) { sub_43AE90(*(this+296)); *(this+296)=0; }   // was a stale +0x128
  sub_436A20(this+96);
  if (*(this+464)) sub_A5FF00(this+464, 0);
  result = *(_DWORD**)(this+32);
  if (((tls|((int)result[2]>>31)) & *result) != 0)            // this+0x20 object must be live
  {
    v6 = *(_DWORD*)(this+8);                                  // ** NO NULL CHECK **
    *(_BYTE*)(this+821) &= 0x9F;
    *(_DWORD*)(this+292) = v6;                                // +0x124 = the model/bind object
    *(float *)(this+300) = *(float*)(v6+112);                 // +0x12C = *(model+0x70)
    sub_43A940(this); sub_458870(this); sub_4535B0(this);
    *(_DWORD*)(this+296) = sub_457490(this);                  // +0x128 = hierarchy descriptor
    sub_44FEB0(this);                                         // +0x130 .. +0x144 poses
    sub_442290(this); sub_459EC0(this); sub_431870(this);
    if (*(_WORD*)(this+102)) { do { sub_575F60(v7 + *(this+96)); … } while (…); }
    sub_431B70(this); sub_72C980(this, 0); sub_4D3380(this+788);
    v8 = *(v6+176); if (v8) *(v8+228) = *(this+312);           // link the anim graph
  }
  return result;
}
```

### 3.4 `sub_44FEB0` — allocates four poses from `+0x128`

```c
int __usercall sub_44FEB0@<eax>(_DWORD *a1@<ecx>, int a2@<ebp>)   // 0x44FEB0
{
  a1[76] = sub_44DBF0(a1);                                   // +0x130
  v3 = *(_BYTE *)(a1[74] + 34) != 0;                          // a1[74] = +0x128 (hierarchy), byte +0x22
  …a1[77] = sub_76DF20(a1[74], 0, v3)                        // +0x134  LOCAL pose
  …a1[78] = sub_76DF20(a1[74], 0, v3)                        // +0x138  ACTIVE WORLD pose
  …a1[80] = sub_76DF20(a1[74], 0, v3)                        // +0x140  pool
  a1[79] = a1[78];
  …sub_769420(a1[78], a1[77], 5);
   sub_76DF80(v10, a1[78], 5, 0xFFFF);
  …a1[81] = sub_76DF20(a1[74], 0, v3)                        // +0x144
   sub_76DF80(a1[81], a1[78], 5, 0xFFFF);
  a1[82] = sub_6A9F20(a1[2], a1[74]);                        // +0x148 = anim graph from (entity, hierarchy)
}
```

So the four pose buffers `+0x134 / +0x138 / +0x140 / +0x144` are **allocated here**, from the single
hierarchy pointer `+0x128`, and `+0x148` (the anim graph) is created from `a1[2]` ( = `this+0x8`) and `+0x128`.

### 3.5 `sub_457490` — the hierarchy is **derived**, not loaded

```c
int __cdecl sub_457490(int a1)                                // 0x457490
{
  sub_D587F0(dword_2ABEAF4);                                  // global lock
  for (entry in dword_2ABEAEC[0 .. word_2ABEAF2])             // global array of 0x78-byte entries
      if (*(a1+56) == *(entry+28)) { ++*(entry+20); unlock; return entry; }   // HIT
  … // MISS: allocate sub_453F50(), sub_4564C0(a1), entry+20 = 1, entry+24 = *(dword_4DD5F70+44),
    //   append, unlock, return entry
}
```

The key is `*(component+0x38)`; the entry is **populated from the component** by `sub_4564C0(a1)` and cached
in a global list. There is **no asset load, no handle resolve, no file read** in this path.

### 3.6 The input answer

> **Rig creation (`0x45A830`) takes only the component pointer** (`__thiscall`, one argument). It does not
> take an asset, a template or a row. Its predecessor `sub_457490` synthesises the hierarchy from the
> component and caches it globally. The **one thing it requires** is that `*(component+0x8)` already points
> at a live model/bind object — `*(float*)(this+0x12C) = *(float*)(v6+112)` is executed with **no null
> check**, and `+0x148 = sub_6A9F20(this+0x8, +0x128)` consumes it again.

So the answer to "does the rig need an external asset we do not have" is **no asset** — but it does need the
`+0x8` binding. Whether a component produced by our route has that binding is the one thing this session did
not settle (§6).

---

## 4. `sub_A38120` — what "construct from a descriptor" actually does

```c
int __cdecl sub_A38120(int a1, int a2)                        // 0xA38120   a1 = descriptor, a2 = existing
{
  if (!a2) { v3 = *(a1+24);                                    // instance size
             v4 = sub_A085B0(v3, *(a1+88) & 0x7F, dword_4DD5EE0);
             v5 = sub_4061F0(v3, 1, v4);                       // allocate
             (*(void (__cdecl **)(int))(a1 + 48))(v5);          // descriptor ctor @ desc+0x30
             return v5; }
  return a2;                                                   // a2 != 0 -> identity, no construction
}
```

Two consequences worth recording: (a) the descriptor's own constructor (`desc+0x30`) is the only thing that
sets default fields, so a fresh `SkeletonComponent` starts from whatever `0x02749420+0x30` writes; (b)
`sub_45ABB0` (`0x45ABB0`) is the "set the model/bind object then (re)initialize" entry —
`*(this+32) = *a2` (interlocked), then `if ((*(this+821) & 4) == 0) return sub_45A830(this);`. That is a
second, narrower way to (re)bind + rebuild.

---

## 5. Attach does **not** initialize

`sub_507020(a1, a2, a3)` (214 callers) resolves to list bookkeeping only:

```c
if (sub_506C60(a2)) {  if (sub_44F560(a3)) { if (sub_15DFE50(&a1)) return 2; else { sub_418D20(v3); return 1; } }
                       else { sub_506570(a3, a1); return 1; } }
else { sub_A062A0(0); v5 = a2; sub_506570(a3, a1); sub_52BE50(&v5, 0); sub_4597C0(&v5); return 1; }
```

`sub_506570(this, a2, a3)` appends `a3` into a **12-byte-stride array** at `this+4` (count `u16` at
`this+10`) and `a2` into a second list; `sub_52BE50` appends `{id, payload}` into a third; `sub_4597C0` calls
`sub_860100(base, base + 12*count)` and releases the list. **No virtual dispatch, no `sub_45AA90`, no
`sub_45A830` anywhere in that tree.** Attaching a component and initialising its rig are two different steps —
which is exactly the gap.

---

## 6. The diff

### `TrySpawnPuppet` (`ref/AC4Coop/src/phase1.cpp:471-561`, quoted)
```
1  RowSelector* selector      = PlayerProgression::GetCachedSelector();      // :483
2  HandleContainer* builderHC = PlayerProgression::GetCachedBuilderHandle(); // :484
3  builder = handleDeref(builderHC)                                          // :485 (+reload by id :500-507)
4  DuplicationManager::Begin(1, 0);  dupSel = selector->Duplicate(0,0);      // :516-521
5  DuplicationManager::End();                                                // :523
6  BuildEntityWithSelector(&newEntity, dupSel);                              // :529
7  world->AddEntity(newEntity);                                              // :559
8  newEntity->SetPosition(player->GetPosition() + g_offset);                 // :565
9  (optional) padManager->RegisterPlayer(newEntity, 1);                      // :572
```

### `LoadEntityBuilderAndSelectorsForPlayer` (`sub_12F9C90`, §2)
```
1  resolve progression record; resolve builder handle (sub_12E7BC0)
2  seed/compare the two caches (0x04DEEF90 / 0x04DEEF94)
3  free the previous selector, create a new one (sub_7A3BD0)
4  cache both
5  enqueue a deferred command (sub_A2A6C0 -> sub_12CBE70 -> sub_5A8A40 -> sub_5A85C0 -> sub_5965E0)
```

The two lists do not overlap in any interesting way — **the player's build is not in this function at all**.

### Numbered missing steps (each with VA, signature, precondition)

| # | step | VA | signature | precondition the callee asserts |
|---|---|---|---|---|
| **M1** | construct a `SkeletonComponent` | `0xA38120(0x02749420, 0)` | `int __cdecl(int desc, int existing)` | `existing == 0` → allocates `*(desc+0x18)` bytes and calls `*(desc+0x30)(obj)` |
| **M2** | bind the model object | `0x45ABB0` (or `0x717D40`'s companion path) | `_DWORD* __thiscall(int this, __int32* a2)` — `a2` = pointer to the refcounted model object | object at `a2` live; `*(this+821) & 4` clear ⇒ it then calls `0x45A830` itself |
| **M3** | **initialise / build the rig** | `0x45AA90` = `::Anim::SkeletonComponentInitialize`, **vtable slot 21** (`0x1E41EAC`) | `int __thiscall(int this, int phase, int a3)`; builds when `phase == 0 || phase == 2` | `*(this+0x20)` live **and** `*(this+0x8)` non-null (deref'd unguarded at `this+0x12C`) |
| **M4** | attach to the entity | `0x507020` | `int __stdcall(int entity, int id, int component)` (IDA's `__stdcall` is a fallback; 3 stack args) | `sub_506C60(entity)` / `sub_44F560(component)` type gates; list capacity (`sub_A09AB0`) |
| **M5** | per-frame pose drive | `0x453740` (slot 44) | `void __thiscall(int component, int)` | `*(this+0x134) != 0` — satisfied by M3 |

`BuildEntityWithSelector` supplies **none** of M1–M4 (prior evidence, re-confirmed: `0x5FAC00` body has no
component work). M5 was already named and is reachable directly.

---

## 7. Where the remaining uncertainty is, stated plainly

1. **`+0x8` provenance — the deciding unknown.** `0x45A830` dereferences `*(this+0x8)` with no guard. I did
   **not** establish which write sets `+0x8` on a `SkeletonComponent` created by our route. `sub_717D40`
   (`0x717D40`, called from the copy ctor `0x441FE0`) allocates a companion of descriptor `off_279F960` and
   copies **the new skeleton's** `+8` *into* that companion (`sub_A2B6C0(v4+8, *(this+2), 0)`) — i.e. the
   copy direction is out of the new object, so the clone does **not** appear to inherit the source's model
   binding. That reading is from one decompile and is `UNPROVEN`; it is the single check that settles A vs B.
2. **The queue consumer of the player's spawn command was not identified.** `sub_5965E0` pushes a 64-byte
   record into a ring buffer (`this+0x118` data, `+0x11C` capacity, `+0x11E` count). Following that consumer
   is the step that would put the player's *actual* `BuildEntityWithSelector` call site (if any) on paper.
   Until then, "the player's body comes from the same builder" remains an **assumption inherited from the
   dispatch**, not something this session verified.
3. **`DuplicationManager` scope width.** Our code does `Begin → Duplicate → End` and *then* builds
   (`phase1.cpp:516-529`); the game issues the build from inside a deferred job with its own scope. Not
   verified which is correct, but a row installer that duplicates an asset at build time would need the scope
   open **during** the build.

---

## 8. Verdict

**(A) — missing steps enumerated and callable — with one precondition to confirm.**

- The rig is created by `0x45AA90` (`::Anim::SkeletonComponentInitialize`, `SkeletonComponent` vtable
  **slot 21**, `0x1E41EAC`), which runs `sub_45A830` for phase 0 or 2. Nothing else in the binary calls
  `sub_45A830` (3 xrefs: `0x45AA90`, `0x45ABB0`, and one undefined band site `0x45AC5D`).
- It takes **the component pointer only**. The hierarchy (`+0x128`) is synthesised by `sub_457490` from
  `*(component+0x38)` and cached in a global list; the four pose buffers are allocated by `sub_44FEB0`.
  **No skeleton asset is loaded, so "we cannot synthesise the resource" does not hold.**
- The precondition is the model/bind object at `+0x8` (`+0x124` caches it; `+0x12C` reads a float from it;
  `+0x148` passes it to the anim graph). If a probe shows `*(skel+0x8) == 0` after M1, then the fallback is
  **(B)**: clone the player's own component under a `DuplicationManager` scope via
  **`sub_441FE0` = `SkeletonComponent` vtable slot 3** (`0x1E41E64`) and then run M3 on the clone — noting
  that the clone copies only `+0x20/+0x2C/+0x40/+0x78/+0x88` and therefore carries **no rig of its own**
  (no `+0x124`, `+0x128`, `+0x130…+0x148`), so cloning without M3 yields the same silent body we have now.

Sequence for the fix, in the order the engine implies:

```
M1  skel = sub_A38120(0x02749420, 0)                0xA38120   __cdecl(desc, 0)
M2  sub_45ABB0(skel, &modelPtr)   // or the entity's model component exposes the same object
M3  (*(vt[21]))(skel, 0, 0)       // 0x45AA90, phase 0  -> builds +0x128, +0x130..+0x148
M4  sub_507020(entity, id, skel)  // 0x507020
M5  per-frame: 0x453740(skel)     // slot 44, if the entity update does not tick it
```

---

## 9. Rule 6 blocks

```
CLAIM: LoadEntityBuilderAndSelectorsForPlayer (0x12F9C90) performs no entity build and no component attach.
METHOD: decompile 0x12F9C90 (157 lines, truncated=false, cursor.done); read every callee named in the
        refs list; xrefs_to 0x4DEEF90 (limit 300, =4, all inside 0x12F9C90); xrefs_to 0x4DEEF94 (limit 300,
        =4: 3 + the atexit thunk 0x1E39194). Absence keywords searched in the body: sub_5FAC00, sub_507020,
        sub_506570, sub_A38120(0x02749420), 0x44FEB0, 0x441FE0, AddEntity (0x70E860).
COVERED: the function body and its first callee level (0x12CBE70, 0x5A8A40, 0x5A85C0). NOT covered: the
        consumer of the ring-buffer record pushed by 0x5965E0 — the build may happen there.
NAMES: 1 DWARF name exists for this function (ps3_structs/index_funcs.tsv, PS3 VA 0xCF92948). No claim rests
        on a name; 0 named functions in the chain.
VERDICT: NEGATIVE for "the build happens in this function". The build site itself is UNPROVEN.
```

```
CLAIM: the rig is built only via SkeletonComponent vtable slot 21 (0x45AA90 -> 0x45A830).
METHOD: xrefs_to 0x44FEB0 (limit 300) = 1 code xref (0x45A9B6); xrefs_to 0x45A830 (limit 300) = 3
        (0x45AB8C, 0x45AC1C, 0x45AC5D=undefined band); xrefs_to 0x45AA90 (limit 50) = 1 data xref
        0x1E41EAC = 0x1E41E58+0x54 = slot 21; get_bytes 0x1E41E58 x240 confirms dword at +0x54 = 0x45AA90.
COVERED: direct code xrefs on AC4BFSP.exe only (MP not opened, rule 4). Encoding families: direct call,
        vtable cell, string ref ("::Anim::SkeletonComponentInitialize" @0x1E42470). NOT covered: virtual
        dispatch to slot 21 (leaves no xref — so "who calls it per frame" is UNPROVEN), and the site
        0x45AC5D which IDA has not defined (rule 2: prologue scan + define_func not performed).
NAMES: 0 named functions; the string is an engine log tag, not a symbol table entry.
VERDICT: NEGATIVE for "another path builds +0x134" — with the 0x45AC5D caveat UNPROVEN.
```

```
CLAIM: rig creation needs no external skeleton asset.
METHOD: decompile 0x44FEB0, 0x45A830, 0x44DBF0-caller chain, 0x457490 (172 lines), 0xA38120.
COVERED: inputs of 0x457490 (global list dword_2ABEAEC, key *(a1+56), entry filled by 0x4564C0(a1)) and of
        0x44FEB0 (a1[74] = +0x128 only).
NOT covered: 0x4564C0's body (does not read a handle/file in the call graph as far as traced, but the body
        was not decompiled this session).
NAMES: n/a.
VERDICT: the "no asset load" part is supported by the call graph; **0x4564C0 must be read** before this is
        called NEGATIVE with confidence — currently UNPROVEN-adjacent.
```

---

## 10. What was deliberately not done

- `AC4BFMP.exe` never opened (rule 4). If MP has a second player-body path it is not covered here.
- The ring-buffer consumer (§7.2) and `sub_4564C0` (§9.3) were not read — both are one call each and are the
  two cheapest follow-ups.
- No live probe was run; `+0x8` on a built component remains the decisive live measurement.
