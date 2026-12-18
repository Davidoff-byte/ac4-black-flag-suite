# A3 — resolving the "dynamic entity/AI driver" (frame task #8)

**Scope**: task #8 `Engine::UniverseComponentStep`, thunk `0x0045BF40`
(`mov ecx,[0x2AC1F70]; jmp 0x00651040`), body `0x00651040`.

---

## VERDICT (read this first)

`0x00651040` is **not** an entity/AI driver. It is a per-frame pump over a
vector of **16-byte dispatch records** (`{fn, 0, tagged_owner, trampoline}`)
that live *inside long-lived manager/singleton objects*. Every record is
appended by the owner's own constructor, and the owner is always the object
that owns the record.

**A runtime-spawned entity can NOT be ticked through this path as shipped.**
No writer ever pushes an entity pointer, and nothing in the spawn path calls
the Add routine. There is no `Task`/`Actor`/`Entity` pointer anywhere in the
vector — the vector holds *callbacks*, whose `this` is the manager that
registered them.

The container *is* a mutable dynamic vector (heap growth, dedupe, erase), and
dispatch is a raw function pointer, so a mod **can** append its own record and
have a spawned object ticked (see §6). That is a capability of the mechanism,
not behaviour that exists in the binary.

---

## 1. The object holding the dispatch state

| item | value |
|---|---|
| holding global | `0x02AC1F70` (only write: `0x0066E677` in `FUN_0066E660`) |
| creation | `FUN_005F1700(0x83B, 0, 0x98435A63)` — class id `0x83B`, name hash `0x98435A63` |
| class | **Universe** (`id_names.tsv`: `98435A63 Universe 0x02789388 0x20 BB96607D 006689A0`) |
| record / size | `0x02789388` / **`0x20` bytes** |
| parent | `ManagedObject` (`BB96607D`) |
| ctor / vtable | `0x006689A0` / `0x01E5C6E8` |

Layout, proven by the ctor `0x006689A0` (three `lea ecx,[esi+N]; push 0; call
0x00A062A0` triples) and by the vector ops:

| off | type | meaning |
|---|---|---|
| `+0x00` | dword | vtable `0x01E5C6E8` |
| `+0x04` | dword | ManagedObject state |
| `+0x08` | vec | **C1** `{data@+8, cap@+0xC(u16), size@+0xE(u16)}` — UniverseComponent list |
| `+0x10` | vec | **C2** `{data@+0x10, cap@+0x14(u16), size@+0x16(u16)}` — step-record list (task #8) |
| `+0x18` | vec | **C3** `{data@+0x18, cap@+0x1C(u16), size@+0x1E(u16)}` — registered-component set |

`FUN_00A062A0(ecx, cap)` is the vector init: `[ecx]=0; [ecx+4]=0` (cap+size
packed) — 8-byte vector header, confirmed at `0x00A062A0`.

### CORRECTION to the working hypothesis
`comp+0xC` is **not** an inline function pointer. At `+0xC` sits the u16
*capacity* of C1 (the packed dword at `+0xC` is `cap@+0xC | size@+0xE`).
The dispatch function pointer is **`element+0xC`**, i.e. it belongs to the
record, not to Universe. Universe is only `0x20` bytes and contains no code
pointer.

C1 is pumped by the sibling methods `0x657BE0 / 0x657C10 / 0x657C40 / 0x657C70
/ 0x657CA0`, each iterating `[ecx+8..[ecx+0xE]*4]` and calling component vtable
slots `0x3C / 0x40 / 0x44 / 0x48 / 0x4C`. Those are the *component* phases.
C2 is pumped only by `0x651040`.

---

## 2. The tick body (0x00651040)

```
00651040  movzx eax, word ptr [ecx+0x16]   ; size  (u16)
00651045  mov   esi, dword ptr [ecx+0x10]  ; data
00651049  lea   edi, [esi+eax*4]           ; end = data + size*4
00651050  mov   eax, dword ptr [esi]       ; element = *slot
00651052  test  eax, eax / je              ; null slots skipped
00651056  mov   edx, dword ptr [eax+8]
00651059  and   edx, 0xfffffffc            ; owner = record[+8] & ~3
0065105C  push  edx
0065105D  push  eax
0065105E  mov   eax, dword ptr [eax+0xC]   ; fn = record[+0xC]
00651061  call  eax                        ; fn(record, owner)
00651066  add   esi, 4                     ; <<< stride
00651069  cmp   esi, edi / jne
```

### Stride proof (pointer arithmetic, not assumption)
`lea edi,[esi+eax*4]` computes the end pointer as `data + size*4`, and the loop
advances `add esi,4` and compares against that same end. Element = **4-byte
pointer**, stride **4**, capacity/size are **u16** (so max 65535 entries; the
`& 0x3fff` in the grow path caps capacity at 16383).

### Element record (16 bytes, proven)
- `+0x00` : target function (e.g. `0x01712240`, `0x0061A3A0`, `0x006E3BA0`,
  `0x014E56F0`, `0x0151F2C0`, `0x007701A0`)
- `+0x04` : 0
- `+0x08` : owner pointer with 2 tag bits (`this | (flags & 3)`), stripped by
  the loop's `and edx,0xfffffffc`
- `+0x0C` : **trampoline `0x011A3180`**, shared by every record:
  ```
  011A3180  mov eax,[ebp+8]   ; record
  011A3186  mov ecx,[ebp+0xc] ; owner
  011A3189  mov edx,[eax]     ; record->fn
  011A318C  jmp edx           ; fn(this=owner)
  ```

`0x01712240` is itself a thunk (`mov eax,[ecx]; jmp [eax+0x5C]`), i.e. some
records dispatch a *vtable slot 0x5C* on the owner, others call a concrete
method. Net effect: **each frame, every registered owner gets one method
call**, chosen by the record.

---

## 3. Writer table (full machine-readable copy: `data/a3_vector_writers.tsv`)

All access to C2 must form the address `Universe+0x10`. In the whole `.text`
this is done by exactly four routines: the tick `0x651040`, Add `0x65C570`,
Remove `0x660A50`, destructor `0x6607B0`.

| # | writer | VA | encoding | sites | effect |
|---|---|---|---|---|---|
| 1 | `FUN_0066E660` | `0x0066E677` | `mov [0x2AC1F70],eax` | 1 | publishes the singleton (field untouched) |
| 2 | `FUN_006689A0` (ctor) | `0x006689C0` | `lea ecx,[esi+0x10]; push 0; call 0x00A062A0` | 1 | data=0, cap=0, size=0 |
| 3 | `FUN_0065C570` (**Add**) | 21 call sites (13 direct, 8 indirect) | `lea esi,[ecx+0x10]`; dedupe `0x15DFE50`; grow `0x00A09AB0`; `word [esi+6]++` | 21 | size+=1, writes data/cap on realloc |
| 4 | `FUN_00660A50` (**Remove**) | 2 direct + 19 other-container sites | `add ecx,0x10; call 0x00436AD0` | 2 (Universe) | size-=1 |
| 5 | `FUN_00436AD0` (erase-value) | `0x00436AD0` | scan stride 4, then `push 4; push idx; call 0x00A04C80` | shared helper | — |
| 6 | `FUN_00A04C80` (erase-at) | `0x00A04CB4` | `dec edi; mov word [esi+6],di` | shared helper | size-=1 |
| 7 | `FUN_006607B0` (dtor) | `0x0066080A` | frees `[edi+0x10]` | 1 | frees array, no count write |
| 8 | `FUN_00A09AB0` (grow) | `0x0065C5C2` | writes new data ptr + cap | shared helper | data/cap |

Add call sites passing `ecx=[0x2AC1F70]` (**13, proven**):
`0x0061C7DC, 0x006E74D9, 0x0100EA09, 0x01034B1F, 0x010C3E9C, 0x012B452E,
0x0134D221, 0x014F77CE, 0x0152645B, 0x017C481B, 0x017CC87A, 0x01802050,
0x01A5B0C1` — in `FUN_0061C740, FUN_006E7480, FUN_0100E9B0, FUN_01034AC0,
FUN_010C3E40, FUN_012B4520, FUN_0134D1F0, FUN_014F7770, FUN_01526400,
FUN_017C47C0, FUN_017CC7F0, FUN_01802040, FUN_01A5B0B0`.

Add call sites that take the container in arg1 (**8, UNVERIFIED container**):
`0x007715A9, 0x01026E1B, 0x01238E80, 0x01344CA5, 0x0134CE0E, 0x01486F98,
0x0169D49D, 0x016F9AC5`. Each has **0 direct callers** (virtual/indirect
entry, container supplied by the caller). They are the same shape and are
included in the 21/21 reconciliation; they cannot change the answer because
they, too, append the caller's own embedded record.

Remove call sites with Universe: `0x006DDD14` in `FUN_006DDC30`,
`0x00752C17` in `FUN_00752C00` (both immediately followed by clearing their
own singleton global — manager teardown / re-init).

**Count reconciliation:** `+0x16` is written by exactly 3 functions
(`FUN_006689A0` init, `FUN_0065C570` +1, `FUN_00A04C80` −1);
`+0x10/+0x14` by exactly 3 (`FUN_006689A0` init, `FUN_00A09AB0` grow,
`FUN_006607B0` free). 21/21 Add calls and 2/2 Universe Remove calls are
accounted for; **0 writers remain unexplained**.

**Reader reconciliation:** scanning all **245** functions that reference
`0x02AC1F70` for any access to `[reg+0x16]` yields **0 hits** — those functions
call Universe *methods* with `this=Universe` and never touch C2 directly. The
only reader of C2's size is the tick `0x651040` (plus the erase helper, reached
only through Remove). So nothing else consumes this list.

---

## 4. Where the records come from (all 21 Add sites)

Every site is a constructor/initialiser that first writes a 16-byte record into
its own object and then registers the address of that record:

```
0061C7AA  mov  edx, 0x0061A3A0        ; fn
0061C7AF  lea  eax, [esi+0x124]       ; record address *inside this*
0061C7BD  movq [eax], xmm0            ; +0x00 = fn
0061C7C1  mov  [ebp-8], ecx           ; owner|tags
0061C7C4  mov  [ebp-4], 0x011A3180    ; trampoline
0061C7D0  movq [eax+8], xmm0          ; +0x08 owner, +0x0C trampoline
0061C7D5  mov  ecx, [0x2AC1F70]
0061C7DB  push eax
0061C7DC  call 0x0065C570
```

Observed record offsets inside their owners: `+0x14, +0x18, +0x3C, +0x60,
+0x70, +0x90, +0x124, +0x17C, +0x22C, +0x2E4, +0x58C, +0x980, +0xBA8, +0xD80`.
Owners are singletons/managers (each site also stores `this` into a global:
`0x2AC2680`, `0x4DE4110`, `0x4DE4D34`, `0x4DE6AC8`, `0x4E04430`, …), which is
why the vector contents are stable for the lifetime of the level/session.

---

## 5. Can a runtime-spawned entity be a member?

**No — not natively.** Membership is *static in effect* although the container
is *dynamic in type*:

- dynamic container: heap-grown (cap `& 0x3fff`), deduped (`0x15DFE50`),
  erasable (`0x660A50`), non-owning (dtor only frees the array);
- but every one of the 21 Add sites runs in an object constructor and pushes
  `lea reg,[this+off]` — a record **embedded in the registering object**;
- 0 of 21 sites pushes a heap allocation (falsifier below);
- no site references an entity, actor, spawn or NPC constructor;
- the owner stamped into the record is the registering object itself, never
  an entity handle.

So the entity/AI world is reached only *through* manager objects: a manager's
step callback may touch entities, but the entity is not the member and is not
dispatched individually.

The closest thing to a hook for spawned content is the **component list C1**
(`+0x08`), which *is* appended at runtime by `Universe::AddComponent`
(`0x6608A0`, inserts into C3 at `+0x18` and notifies C1) — but that path is
driven by `UniverseComponent` subclasses (managers), not by entities, and it is
pumped by the C1 phase methods, not by task #8.

### Falsifier (state it, then run it)
> "A runtime-spawned entity is ticked through `0x651040` iff some Add site
> pushes a pointer obtained from a heap allocator or from an entity/actor
> creation call, or some other code writes `[Universe+0x16]`."

Ran `py bf-coop/subsystem-re/runtime/a3_verify.py` — output:

```
F1 calls to Add 0x65C570 : 21   direct(this=[0x2AC1F70])=13  via-arg=8
F2 of the 21 Add sites: pushed-record via `lea reg,[owner+off]`=19 ; heap-allocator in window=0
F3 calls to Remove 0x660A50: 21 ; calls to raw erase 0x436AD0: 468
F4 task-8 loop 0x651040:
   00651040  movzx   eax, word ptr [ecx + 0x16]
   00651045  mov     esi, dword ptr [ecx + 0x10]
   00651049  lea     edi, [esi + eax*4]
   00651050  mov     eax, dword ptr [esi]
   00651056  mov     edx, dword ptr [eax + 8]
   00651059  and     edx, 0xfffffffc
   0065105E  mov     eax, dword ptr [eax + 0xc]
   00651061  call    eax
   00651066  add     esi, 4
ALLOC-BACKED ADDS (must be 0): 0
VERDICT: static membership (no runtime/entity registration site)
```

and `a3_readers.py`:

```
functions referencing 0x2AC1F70: 245
+0x16 accesses inside them: 0
```

`lea`-detected 19/21 = the other 2 (`0x012B452E`, `0x0134D221`) reach the record
with `lea eax,[esi+0x14]` / `add esi,0xc; push esi`, i.e. also `this`-relative,
not heap. **0 of 21 allocator-backed** ⇒ falsifier did not fire.

---

## 6. Consequence for a puppet mod (actionable)

Because C2 is a plain 4-byte-pointer vector with a public Add
(`0x0065C570`, `this` = `[0x2AC1F70]`) and a universal trampoline, you do not
need to patch `0x651040`. You can register your own record:

```
struct StepRec { void (*fn)(void*); uint32_t pad; void* owner; void* tramp; }
// tramp = 0x011A3180
// record.fn is called as __thiscall fn(owner)
```
then `mov ecx,[0x2AC1F70]; push &rec; call 0x0065C570` → your `fn(owner)` runs
once per frame in task #8, in registration order, for as long as the record
stays alive (use `0x00660A50` to unregister before freeing).

Caveats, stated as UNVERIFIED where they are:
- records are **non-owning**: the dtor never calls into them; a record freed
  while still registered is a dangling call next frame (Remove first).
- ordering is append-order, and C2 is pumped *after* the C1 component phases
  within the same frame task (task #8 follows the engine/component tasks in the
  frame table); exact intra-frame ordering relative to action/physics tasks is
  set by `data/frame_tasks.tsv`, not re-derived here.
- the two tag bits in `record+8` are stripped before the call, so they cannot
  be used to pass flags to `fn` (they are metadata for the owner pointer).

---

## 7. One-line answer

`0x02AC1F70` → **Universe** (`0x02789388`, 0x20 bytes) → C2 at `+0x10/+0x14/
+0x16`, stride 4, elements are 16-byte `{fn,0,owner,trampoline}` records
embedded in manager singletons; membership is **registered at construction**
(13 proven direct writers + 8 indirect wrappers, 2 erase sites, 0 unexplained),
so a runtime-spawned entity is **not** ticked through this path — though a mod
can append a record for one because the container and dispatch are dynamic.
