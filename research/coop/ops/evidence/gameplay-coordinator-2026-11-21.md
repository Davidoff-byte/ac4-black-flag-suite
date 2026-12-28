# GameplayCoordinator — how `+0x64 GameplayLogic` is bound, how the component is created, when a `GcLNavalFort` exists (2026-11-21)

**Binary:** `ref/ida/AC4BFSP.exe.i64`, imagebase `0x400000`, pin `cddbc41`.
**IDA session:** `e03ce505` (`idb_open` -> static only; `define_func` at `0x7A1560`; `idb_close`).
**Static only.** No build, no game run, nothing under `ref/AC4Coop*` touched.

**Question answered here:** the live census reported `GameplayCoordinatorComponent n=94, GcLNavalFort n=0`
and `[Fort] examined=3996 forts=0`. This file explains the binding, the creation path, the trigger, and
what a mod must do instead.

---

## 0. Verdict

**`(A)` — the binding is a CLONE-PROTOTYPE, not a runtime assignment.**

`Coordinator+0x64` is **never "bound" at runtime**. It is written in exactly one place:
`AbstractGameplayCoordinator`'s **clone function, vtable slot 3 = `sub_59B8C0`**, which sets
`new->+0x64 = Clone(template->+0x64)` through the ObjectPtr-assign helper `sub_411870`. The same
helper clones `+0x68 Settings` and the nine output slots from the *template coordinator*.

A `GcLNavalFort` therefore exists at runtime **only because a template coordinator carried one in its
`+0x64` when the entity was instantiated from its archetype/coordinator-spawner record**, and
`0x18A2030` (the fort's clone ctor) runs inside `Clone(template->+0x64)`.

Consequence for the census: no code creates a fort *on demand*. If the entity the mod walked was not
instantiated from a fort-bearing archetype, its coordinator has no fort — and the census cannot find one
by walking that manager, no matter how many entities it reads.

Which of the 94 coordinators those were, and whether the fort coordinator lives on an entity of
`m_EntityManager` at all, is **not settled by this pass** — see §5 for the ranked answer and the one
live read that decides it.

---

## 1. `Coordinator+0x64` — the writer, quoted

### 1.1 The ctor only *clears* it

`AbstractGameplayCoordinator` ctor = `sub_5A3620` (vtable ref `0x5A3649`). It writes the vtables,
initialises every output slot, then:

```c
// 0x5A3620
*(this + 24) = 0;   /*0x5A37F5*/   // this is _DWORD*, so +0x60 RuntimeLogic = 0
*(this + 25) = 0;   /*0x5A37F8*/   // +0x64 GameplayLogic = 0
*(this + 99) = 0;   /*0x5A37FB*/
*(this + 122) = 0;  /*0x5A3801*/
```

`sub_13DC600` (`GameplayCoordinator`, the concrete class) is `sub_5A3620(this); *this = &off_26BDEE0; …`
— it does **not** touch `+0x64` either. The `GameplayCoordinator` *factory* `sub_12CB150`
(allocates `0x220`, `sub_4061F0`, `sub_13DC600`, `v4[122]=a2+4`, `sub_734580(v4)`) also never writes
`+0x64`.

**So construction leaves `+0x64` null. Nothing assigns it later. It is only ever *copied*.**

### 1.2 The one writer: the clone function (vtable slot 3)

`off_1E53228` (`AbstractGameplayCoordinator` vtable), dwords read with `get_bytes 0x1E53228`:

| slot | addr |
|---|---|
| 0 | `0x5A3850` |
| 1 | `0x9F0AB0` |
| 2 | `0x591530` |
| **3** | **`0x59B8C0`** |
| 4 | `0x1243A70` (`nullsub_25` — empty Start hook) |
| 5 | `0x58A670` (descriptor getter family) |
| 6 | `0x6C7780` |
| 7 | `0x591640` |

`sub_59B8C0` (`this` = the template, `a2` = the new object, `a3` = context):

```c
int __thiscall sub_59B8C0(int *this, int a2, int a3)
{
  sub_9F0B10(this, a2, a3);                              /*0x59B8D0  ManagedObject base copy */
  sub_411870((_DWORD *)(a2 + 100), *(this + 25), a3);    /*0x59B8DE  new+0x64  <- Clone(template+0x64) */
  sub_A27530(a2 + 104, this + 26, a3);                   /*0x59B8EC  new+0x68  <- template+0x68 (Settings) */
  sub_A27530(a2 + 208, this + 52, a3);                   /*0x59B900  new+0xD0  <- template+0xD0  (output 0) */
  sub_A27530(a2 + 220, this + 55, a3);                   /*0x59B914  new+0xDC */
  … one call per output slot, +0xE8, +0xF4, +0x100, +0x10C, +0x118, +0x124, +0x130, +0x13C …
  sub_A27530(a2 + 328, this + 82, a3);                   /*0x59B9CE  new+0x148 (UnicastListener) */
  sub_A27530(a2 + 344, this + 86, a3);                   /*0x59B9E2  new+0x158 (BroadcastListener) */
  return a2;
}
```

The field arithmetic checks out: `this` is `int*`, so `*(this + 25)` is byte `+0x64` and `*(this + 26)` is
`+0x68`; `a2 + 100` = `+0x64`, `a2 + 104` = `+0x68`.

### 1.3 What `sub_411870` actually does — it **clones**, via slot 3

```c
void __cdecl sub_411870(_DWORD *dst, int src, int a3)
{
  if (*dst) (*(void (__thiscall **)(_DWORD))(*(_DWORD *)*dst + 28))(*dst);   // 0x411882  release hook
  v3 = *dst;
  if (*dst) { v4 = sub_80AC30(v3); (**v3)(v3, 0); (*(…dword_2AC40F0… +20))(...); }  // free old
  if (src) *dst = (*(int (__thiscall **)(int, _DWORD, int))(*(_DWORD *)src + 12))(src, 0, a3); // 0x4118CA
  else     *dst = 0;                                                          /*0x4118CF*/
}
```

`(*(_DWORD *)src + 12)` = **vtable slot 3** of the source object. Slot 3 is the class `Clone` slot
(proven for the fort: `xrefs_to 0x18A2030` -> exactly one hit, data, `0x026FD40C` = `GcLNavalFort`
vtable slot 3 — prior pass, re-read here). So `sub_411870(dst, prototype, ctx)` means
*dst = a fresh clone of prototype*, not a pointer copy.

**Therefore the chain that produces a fort at runtime is:**

```
archetype/component instantiation
  -> GameplayCoordinatorComponent::Clone            (0x7A35D0, vtable slot 3)     [§2]
     -> sub_411870(comp+0x60, templateCoord, ctx)
        -> AbstractGameplayCoordinator::Clone       (0x59B8C0, vtable slot 3)
           -> sub_411870(coord+0x64, templateGcL, ctx)
              -> GcLNavalFort::Clone                 (0x18A2030, vtable slot 3)   <-- fort born here
```

This is why `0x18A2030` has no code xref: it is reached only through `call dword [edx+0Ch]` inside
`sub_411870`, and `sub_411870` is the *only* ObjectPtr assign in this family.

---

## 2. How a `GameplayCoordinatorComponent` is created, and on what entity

**Class-info record layout (measured, `get_bytes 0x027AFEF0`)**

| off | value | meaning |
|---|---|---|
| `+0x00` | `0x027AFEB0` | name/section pointer |
| `+0x0C` | `0x01E6D180` | ctor/dtor vtable pair table |
| `+0x10` | `0xCB0F23F4` | base class hash (`Component`) |
| `+0x14` | `0x1D566A63` | own name crc32 |
| `+0x18` | `0x00000080` | instance size |
| `+0x2C/+0x2E` | `0x7FFF/0x7FFF` | unbounded range sentinel (see fort-enumeration-2 §1.3) |
| **`+0x30`** | **`0x007A1560`** | **factory: `void factory(void* buf)`** |

`sub_A38120(ci, 0)` is exactly that convention:

```c
v3 = *(_DWORD *)(a1 + 24);          // size
v4 = sub_A085B0(v3, *(_BYTE *)(a1 + 88) & 0x7F, dword_4DD5EE0);
v5 = sub_4061F0(v3, 1, v4);         // allocate
(*(void (__cdecl **)(int))(a1 + 48))(v5);   // 0xA38156  call ci->factory(buf)
return v5;
```

So the dispatch's `sub_A38120(0x027AFEF0, 0)` does create a component: it allocates `0x80` bytes and
calls `0x7A1560`.

**`0x7A1560` is the plain ctor** (`0x7A1579` writes `off_1E6D9B0`):

```asm
7A1560  push ebp / mov ebp,esp / push esi / mov esi,[ebp+8] / push edi
7A1568  mov ecx,esi
7A156A  call sub_718CD0                     ; Component base ctor
7A156F  lea ecx,[esi+0Ch]
7A1572  call sub_6F50C0                     ; +0xC interface subobject
7A1577  xor eax,eax
7A1579  mov dword ptr [esi], off_1E6D9B0    ; vtable
7A157F  mov dword ptr [esi+0Ch], off_1E6D978; secondary vtable
7A1586  mov [esi+74h], eax
7A1589  mov dword ptr [esi+70h], off_1E53030
```

It writes **no** `+0x60` and **no** `+0x64`. Note `xrefs_to 0x7A1560` = **0** — the ctor is reached only
through the class-info record at `0x027AFF20`, which is a *data* reference the xref engine does not
attribute to the function body. Per rule 10, the byte read is the authority, not the empty xref.

**Who puts the coordinator on the component: `sub_7A35D0`, which is `GameplayCoordinatorComponent`
vtable slot 3 (`off_1E6D9B0` dwords, slot 3 = `0x7A35D0`).**

```c
int __thiscall sub_7A35D0(_DWORD *this, int a2, int a3)      // this = TEMPLATE component
{
  v4 = sub_A38120((int)off_27AF364, a2);        /*0x7A35EE  new component, key = 0x027AFEF0 global */
  sub_717D40(this, v4, a3);                     /*0x7A35F4  Component base copy/init */
  sub_411870(v4 + 96, *(this + 24), a3);        /*0x7A3602  new+0x60 <- Clone(template+0x60)  */
  *(_DWORD *)(v4 + 100) = *(this + 25);         /*0x7A360D  new+0x64 <- template+0x64 (PersistenceMode) */
  *(_DWORD *)(v4 + 16) = *(this + 4);           /*0x7A3614  new+0x10 <- template+4 */
  return v4;
}
```

`v4 + 96` = `+0x60` (Coordinator, `ObjectPtr`), `v4 + 100` = `+0x64` (PersistenceMode, plain enum). The
source is `*(this + 0x60)` — the **template's** coordinator. The component therefore never *looks up* a
coordinator; it **receives a clone of one**.

`xrefs_to 0x7A35D0` -> 1, data, `0x1E6D9BC` = the vtable slot itself. Nothing calls it directly: it is
invoked as `componentVtable[3](template, out, ctx)` by the archetype/entity instantiation code
(generic, one call site per class, not per entity type).

**Answer to (2):** the `GameplayCoordinatorComponent` is attached to whatever entity the archetype that
owns the template component is instantiated on. It is created by *cloning a template component*, and the
component's coordinator is created by *cloning the template's coordinator*. Neither step is fort-aware
and neither step is entity-type-aware — the fort-ness is entirely in the template data.

---

## 3. When is a `GcLNavalFort` instantiated?

Proven parts:

1. `GcLNavalFort` class-info `0x02A18520`, vtable `0x026FD400`, clone ctor `0x18A2030` = vtable slot 3
   (`0x026FD40C`). `xrefs_to 0x18A2030` = 1, data (the slot). No code calls it. (Re-read this pass:
   unchanged from `fort-enumeration-2-2026-11-20.md` §2.)
2. The only mechanism in the image that dispatches a vtable slot 3 on an arbitrary object and stores the
   result in a field is `sub_411870` (above). It is called from the coordinator clone at `0x59B8DE`.
3. Therefore the fort is instantiated **inside the coordinator clone**, at
   `sub_411870(coord+0x64, templateCoordinator+0x64, ctx)`.

The *origin of the prototype* (the template coordinator that already holds a `GcLNavalFort` in `+0x64`)
is **`[UNPROVEN]` in code**. What the binary's own type information says about it:

```
logs/dwarf/stream_save_types.txt:582
class CoordinatorSpawnerEntry  size=12
  +0x0    m_Container
  +0x4    m_Spawner
  +0x8    m_ContextOperationCount
class ICoordinatorSpawner { }
… SmallArray/BigArray<GameplayCoordinatorManager::CoordinatorSpawnerEntry>
… GameplayCoordinatorSettings::…(SpawningActionPack*)
```

So the engine models coordinators as **spawner-driven entries in a container** (`m_Container`,
`m_Spawner`, an operation count), owned by `GameplayCoordinatorManager` /
`DefaultGameplayCoordinatorManager` (vtable `0x026D3E88`, size `0xCC`; methods `sub_452B30`,
`sub_452CA0`), with `GameplayCoordinatorSelector` (`0x01E438B0`) choosing which entry applies. The
coordinator-spawner record is where the per-coordinator prototype (settings + logic prototype) is held,
i.e. it is **data**, not code: the fort's prototype is authored with the fort's spawn record.

**Trigger, stated at the strength the evidence supports:** a `GcLNavalFort` comes into existence when the
coordinator spawner for a fort-bearing record runs and that record's coordinator is instantiated/cloned —
i.e. *when the world/region data that owns the fort coordinator is instantiated (streamed in / spawned)*,
not when the player looks at a fort, docks, or takes a mission. The precise function that walks
`CoordinatorSpawnerEntry::m_Container` and calls `ICoordinatorSpawner` was **not** decompiled this pass —
`[UNPROVEN]` (see §6 for the check that closes it).

---

## 4. The registry path: `sub_11D9380` is a non-null test, not a fort test

Kept here because it changes how the census result must be read (correction to the earlier file, which
noted it in §1.3 but the mod still uses the function as a filter).

`sub_11C15B0(candidate)` compares the `+0x2C/+0x2E` **range pair**, which is `(0x7FFF,0x7FFF)` — the
unbounded sentinel — for every one of the 6,342 class-infos in the shipped image. In the static image the
comparison is therefore true for any non-null candidate object.

So:

```c
fort = ((void* (__cdecl*)(void*, char))0x11D9380)(entity, 0);
```

returns the entity's `coordinator->+0x64` whenever that field is non-null, **whatever class it is**. A
`forts=0` result from it means "+0x64 was null on every examined entity"; a `n=0` result from comparing
the returned object's vtable to `0x026FD400` means "+0x64 was non-null but never a fort". Those are two
different findings and the census must report which one it measured.

---

## 5. Why 94 coordinators contain no fort — ranked, with the check that decides it

Given §1–§3 (binding is a clone of a template; nothing creates a fort on demand):

**H1 (most likely). The 94 are coordinators of entities that were instantiated from archetypes whose
coordinator template carries a different `GcL*` (or none).** Most ships/NPCs carry two
`GameplayCoordinatorComponent`s (`ops/evidence/ship-components-live.md`); their templates are AI /
collectable / chase coordinators, so their `+0x64` clones to `GcLAI*`, `GcLChase`, … and never to
`0x026FD400`. A fort entity is a *different archetype*, and if no fort archetype was instantiated on the
machine at census time, `n=0` is the correct answer — nothing was wrong with the walk.

**H2 (must be excluded, and is cheap to exclude). The fort coordinator is not on an entity of
`World::m_EntityManager.m_Entities` at all.** The class map contains
`AbstractGameplayCoordinatorWorldComponent` (`0x01E5DB20`) and `GameplayCoordinatorWorldComponent`
(`0x01E68AB8`) — coordinator hosts attached to the **World**, plus
`GameplayCoordinatorUniverseComponent` (`0x01E532A8`). A fort is a persistent map structure; a
world-scoped coordinator is a natural home for it, and such an object is invisible to any entity walk.

**H3 (least likely). `+0x64` was null on all 94** — meaning the templates were base
`AbstractGameplayCoordinator` prototypes with no logic. This would show up as 94 nulls and would mean the
mod's census could never have found a fort on *any* entity.

**The exact check (one live read, no build), in this order:**

1. For each of the 94 components, take `coord = ((void*(__thiscall*)(void*))(*(void**)(comp+0xC))[3])(comp+0xC)`
   (the interface at `comp+0xC` has its own vtable, written at `0x7A157F` as `off_1E6D978`), then read
   `*(uint32_t*)(coord+0x64)`.
   * All zero  -> **H3**.
   * Non-zero, vtable != `0x026FD400` -> resolve `*(uint32_t*)(coord+0x64)` in
     `ops/evidence/class-info-map.tsv`. The name tells you whether **H1** holds (they are AI/chase/etc.)
     and, if one of them is a world/region actor class, points at **H2**.
2. Separately, enumerate the World's component list and look for a `GameplayCoordinatorWorldComponent`
   (vtable `0x01E68AB8`) / `AbstractGameplayCoordinatorWorldComponent` (`0x01E5DB20`), and read
   `+0x60 Coordinator -> +0x64` on each. A fort there settles **H2** positively.

Note that step 1 also yields the answer to "what are those 94", which no note in the project records.

---

## 6. Does `GcLShip` use the same binding?

Evidence, and its limits:

* Ships **do** carry `GameplayCoordinatorComponent` — live census, `ship-components-live.md`: class id
  `492202595` "appears twice on most ships". So ships are coordinators in exactly the same sense.
* `GcLShip` is a `GcL*` class (id `1961215795`, size `0xB70`, base `GcLShipAbstract`), i.e. the same
  `GcLAbstract -> Statechart` family as `GcLNavalFort`. Nothing about the clone design distinguishes
  them: any `GcL*` object can sit in `Coordinator+0x64` and will be cloned by `sub_59B8C0`.
* **Not proven:** that the value in a ship's `coordinator+0x64` is actually the `GcLShip` object. The mod
  currently reaches the ship's GcL through `ShipGcLObj` (`S+0xD8`, per
  `ship-type-entity-field.md` / `12FD2E0.c:72-77`) — a *component/entity field*, not the coordinator
  path. Whether those two pointers are equal is a one-read check (compare `*(S+0xD8)` with
  `coord+0x64`) and was **not** done here.

If they are equal, the generic enumeration below covers ships, forts and every other coordinated object
with one loop, and `ShipGcLObj` is a shortcut to the same object. If they are not, ships have two
gameplay objects and the ship one is not a coordinator logic — a material fact for the ghost-ship work.

---

## 7. Enumeration recipe for a mod

**Preferred (generic, covers every coordinated object):**

```c
// per entity (World::m_EntityManager.m_Entities, and every other entity list you can reach)
uint32_t key = **(uint32_t**)0x27AF364;            // 0x027AFEF0, GameplayCoordinatorComponent class-info
void* comp = Entity_GetComponent(entity, key);     // engine: sub_525590(entity, key, &outArray); take first
if (!comp) continue;

// the coordinator: interface subobject at comp+0xC, vtable slot 3
void* (__thiscall* getCoord)(void*) = (void*)(*(void***)((char*)comp + 0xC))[3];
void* coord = getCoord((char*)comp + 0xC);

void* logic = coord ? *(void**)((char*)coord + 0x64) : 0;   // GameplayLogic
if (!logic) continue;

// classify by the object's own vtable, never by the descriptor's +0x2C/+0x2E pair
uint32_t vt = *(uint32_t*)logic;
if (vt == 0x026FD400) { /* GcLNavalFort   */ }
if (vt == 0x028F0C38) { /* GcLShip        */ }
```

**Rules that this pass makes non-negotiable:**

1. **Never** use `sub_11D9380(entity, 0)` as a fort filter — it degenerates to a non-null test (§4).
   Use it only to *obtain* `coord+0x64`, then compare `*(uint32_t*)logic` to `0x026FD400`.
2. **Never** test the descriptor `+0x2C/+0x2E` pair (all `0x7FFF/0x7FFF`).
3. **Never** expect a writer of `coord+0x64` after construction — there is none (§1). If your walk finds
   a null `+0x64`, the object's **template had none**; you cannot "activate" it into a fort.
4. If no entity yields a fort, the fort coordinator is world-scoped (H2) — enumerate
   `GameplayCoordinatorWorldComponent` (`0x01E68AB8`) before concluding forts cannot be reached.

---

## 8. Negative / limits (rule 6)

```
CLAIM:   `AbstractGameplayCoordinator+0x64` has exactly one writer — the clone at 0x59B8DE —
         and no runtime binder; the ctor (0x5A3620) only clears it.
METHOD:  decompile 0x5A3620, 0x13DC600, 0x12CB150, 0x59B8C0, 0x411870, 0x7A35D0, 0x7A1560,
         0x734580, 0x5A94E0, 0x7A35D0's table; get_bytes 0x1E53228, 0x1E6D9B0, 0x027AFEF0,
         0x0276FE08, 0x0295E978, 0x7A1560; xrefs_to 0x1E53228, 0x1E6D9B0, 0x026BDEE0, 0x5A3620,
         0xA38120, 0x12CB150, 0x13DC600, 0x7A1560, 0x7A35D0, 0x27AF364, 0x027AFEF0;
         search_text "64h]" over 0x590000-0x5B0000 (60 hits, cursor at 0x5AB15D).
COVERED: whole image by xref for every named address above; the ObjectPtr-assign family
         (all stores go through sub_411870 — it is the only helper of that shape referenced from this
         class family). `mov [reg+64h]` family covered only inside 0x590000-0x5B0000; the
         `lea reg,[reg+64h]` family covered in that band only; `add/sub/xchg [reg+64h]` NOT covered
         image-wide.
NAMES:   n/a — byte/field work; `*Fort*` named functions = 0 (rule 5).
VERDICT: NEGATIVE for a runtime binder inside the coordinator class band; UNPROVEN image-wide for the
         add/sub/xchg encoding families outside 0x590000-0x5B0000. SP binary only (rule 4: AC4BFMP.exe
         not opened).
```

```
CLAIM:   the fort instantiation trigger (which walker of CoordinatorSpawnerEntry::m_Container calls
         ICoordinatorSpawner and instantiates the fort-bearing prototype) is not identified.
METHOD:  not attempted in code this pass.
VERDICT: UNPROVEN. `DefaultGameplayCoordinatorManager` (0x026D3E88) methods sub_452B30 / sub_452CA0
         were not decompiled.
```

---

## 9. New structural facts recorded for reuse

* **Class-info record:** `+0x10` base hash, `+0x14` own crc32, `+0x18` instance size, `+0x2C/+0x2E`
  range pair (always `0x7FFF/0x7FFF`), **`+0x30` = `void factory(void* buf)`**.
* **`sub_A38120(ci, 0)`** = "allocate `ci->+0x18` bytes and call `ci->+0x30` on them" — i.e. *the*
  generic object factory. `sub_A38120(x, nonzero)` returns the argument unchanged.
* **`sub_411870(dst, src, ctx)`** = `*dst = src->vtbl[3](src, 0, ctx)` after releasing `*dst` — clone
  assignment. This is the seam that reaches every `GcL*` clone ctor, including `0x18A2030`.
* `AbstractGameplayCoordinator` class-info `0x0276FE08` has `+0x30 = 0` (abstract, no factory);
  `GameplayCoordinator` class-info `0x0295E978` has `+0x30 = 0x013E35D0`; `GameplayCoordinatorComponent`
  `0x027AFEF0` has `+0x30 = 0x007A1560`; `GcLNavalFort` `0x02A18520` `+0x30` = **`0x0189FD00`**
  (in-place ctor thunk, `mov ecx,[ebp+8]; jmp sub_189CAC0`, **0 xrefs**) — bytes read 2026-11-21 in the
  follow-up pass, see `classes-vs-instances-2026-11-21.md` §1.1/§2. A fort *prototype* therefore **can** be
  built from class-info (`sub_A38120(0x02A18520,0)` allocates `0x3D8` and calls that thunk), so a fort does
  not strictly require an authored template. The narrow remaining `[UNPROVEN]` is which code supplies the
  class-info pointer: the descriptor has **0 code xrefs** and exactly one pointer in the image
  (`0x02A12C4C`, the registration record), so the lookup must be by class id `0xDFC871B8`.
  Related fact: a second, redundant allocate-and-construct thunk at `0x0189FC90` (`push 3D8h; call
  sub_A085B0; call sub_4061F0; jmp sub_189CAC0`) also has **0 xrefs** — both construction entry points of
  the fort are unreferenced, the byte-level form of "registered but never instantiated".
* `AbstractGameplayCoordinator` vtable slot 4 (`0x1243A70`) is `nullsub_25` — an empty virtual hook that
  mission/action code calls immediately after creating a coordinator (`*(coord+4)->vtbl[9]`). It is
  **not** where anything is bound.
