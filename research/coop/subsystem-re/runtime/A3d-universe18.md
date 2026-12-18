# A3d — `Universe+0x18` element anatomy, and what the five "phases" actually are

**Status:** RESOLVED (static, every claim is disassembly- or corpus-derived).
**Corrects two statements in A3c §5** (see §6): the `+0x18` elements are **strong** handles, not
weak ones, and the five phases are **not a tick of the registered-object list** — they never read
`+0x18` at all.

Oracle (exit 0): `py bf-coop\subsystem-re\runtime\a3d_verify.py`

```
5 of 5 phases attributed to a caller
element size proven by 006609D4 `add ecx, 4`, stride = 4 bytes
0 of 5 phases read +0x18 / +0x1E;  0 of 5 dereference obj+disp
```

Data: `data/a3d_elements.tsv` (element layout), `data/a3d_phases.tsv` (phase table).

> **Not claimed:** which concrete classes are in `Universe+0x08` *in a live session*. The insertion
> path is proven (§4); the runtime membership is left as a 3-minute probe at the end of §4.

---

## 1. `Universe+0x18` element anatomy

### 1.1 The container

Same 8-byte packed header as the other two Universe vectors
(`{ptr dword @+0, u16 cap & 0x3FFF @+4, u16 count @+6}`), instantiated at `Universe+0x18`:

```
006609BB  movzx edx, word ptr [ebx + 0x1e]      ; count  (u16, = Universe+0x1E)
006609BF  mov  ecx, dword ptr [ebx + 0x18]      ; base   (u32)
006609C2  lea  edx, [ecx + edx*4]               ; end = base + count*4   <-- 4 bytes per element
006609D0  cmp  eax, dword ptr [ecx]             ; compare the HANDLE POINTER with the element
006609D4  add  ecx, 4                           ; <-- the loop increment  (stride = 4)
006609D7  cmp  ecx, edx
006609D9  jne  0x6609d0
...
00660A02  sub  edi, dword ptr [ebx + 0x18]      ; index arithmetic also proves it
00660A08  sar  edi, 2                           ;   (byte distance) / 4
```

Cap is read by the shared append (`ecx = Universe+0x18` → `esi = &hdr`):
`01401BB6 movzx eax, word ptr [esi + 6]` / `01401BBB mov edi, dword ptr [esi + 4]` /
`01401BBE and edi, 0x3fff`.

### 1.2 The store (inside the append, called from the registerer)

`FUN_006608A0(obj)` builds the handle, checks the list, then appends:

```
00660913  mov  ebx, dword ptr [ebp + 8]      ; obj
00660916  push ebx / 00660917 push 0 / 00660919 push 0
0066091B  mov  ecx, 0x4dd5fa0                ; handle pool (HandleManager::HandleContainer)
00660920  call 0xa0bde0                      ; -> strong handle for obj
00660925  mov  esi, eax
00660927  push 0                             ; arg2 = 0  (grow hint)
00660929  lea  eax, [ebp + 8]                ; &handle  (the local was overwritten with the handle)
0066092C  push eax                           ; arg1 = &handle
0066092D  lea  ecx, [edi + 0x18]             ; this = &Universe+0x18
00660930  mov  dword ptr [ebp + 8], esi
00660933  call 0x1401bb0                     ; TArray<T*>::Add(header, &handle, 0)
```

and the store itself:

```
01401BB6  movzx eax, word ptr [esi + 6]       ; count
01401BBB  mov  edi, dword ptr [esi + 4]
01401BBE  and  edi, 0x3fff                    ; cap
01401BFF  movzx eax, word ptr [esi + 6]
01401C03  mov  ecx, dword ptr [esi]           ; base
01401C05  inc  eax
01401C06  mov  word ptr [esi + 6], ax         ; count++
01401C0A  lea  eax, [ecx + eax*4 - 4]         ; &base[count-1]
01401C14  mov  edx, dword ptr [ebp + 8]       ; &handle
01401C17  mov  ecx, dword ptr [edx]           ; handle
01401C19  mov  dword ptr [eax], ecx           ; <<== STORE: element = 4-byte handle pointer
01401C1B  add  ecx, 4
01401C23  lock xadd dword ptr [ecx], eax      ; handle->strong_refcount++
```

`FUN_006608A0` calls `0x15DFF10(&handle)` first (`006608E4`); corpus `part_00028.c:3565` shows
`cVar3 = FUN_015dff10(&local_8)` and the add only happens when `cVar3 == 0` — i.e. it is a
**contains** test (compares the raw handle pointer against each element, `part_00182.c:10631-10641`).
So: contains → if absent, make a **second** handle and add it. The first, temporary handle is
released by `006608F4 lock xadd [esi+4], -1` and freed only if strong==0 **and**
`(*(u32*)(esi+8) & 0xFFFFFF) == 0`.

### 1.3 The handle form — a 0x14-byte interned refcounted node (pointer, not an index)

`0x00A0BDE0` = make **strong** handle (`lock xadd [node+4], 1` @ `00A0BE2C`/`00A0BE34`).
`0x00A0BE50` = make **weak** handle (`lock xadd [node+8], 1` @ `00A0BE9C`/`00A0BEA4`).
Both go through `0x00A0BBF0` → `0x00A07560`, a **keyed pool lookup** (pool `0x4DD5FA0`):

```
00A075B7  lea  eax, [eax + eax*4]        ; index * 5
00A075BA  lea  ebx, [ecx + eax*4]        ; node = block + index*0x14   => node size = 0x14
```

and the node is initialised in `0x00A0BBF0` (corpus `part_00065.c:21561-21566`):

```c
21561  piVar2 = (int *)(*piVar3 + piVar3[2] * 0x14);   /* 0x14 stride, again */
21563  *piVar2 = 0;                                    /* +0x00 target object        */
21564  piVar2[1] = 0;                                 /* +0x04 strong refcount      */
21565  piVar2[2] = 0;                                 /* +0x08 weak count / flags   */
21566  *(longlong *)(piVar2 + 3) = lVar4;             /* +0x0C 8-byte pool key {obj,0} */
```

Because the pool is keyed by `{obj, 0}`, **one node exists per object** — the handle is *interned*.
That is why the vector's dedup can be plain pointer equality (`006609D0 cmp eax,[ecx]`), and it is
also why `FUN_006609A0` can find an element by comparing a freshly made handle to the stored ones.

**Answer to #1.** Element = **4-byte pointer**. It points at a **0x14-byte interned control node**:

| node off | field | width | proof |
|---|---|---|---|
| `+0x00` | target object pointer | u32 | corpus 21563 (`*piVar2 = 0`), bound by `FUN_00a0ba60` |
| `+0x04` | **strong** refcount | i32 | `00A0BE2C lea edx,[edi+4]` + `lock xadd [edx],1` |
| `+0x08` | **weak** count in bits 0..23, **dead flag** in bit 31 | u32 | free test `006608FB test dword [esi+8],0xffffff`; liveness `sar eax,0x1f / and obj,eax` |
| `+0x0C` | pool key qword `{object, sub-index}` | u64 | corpus 21566 |
| size | **0x14 (20 B)** | — | `00A075B7/BA`, corpus 21561 |

So it is **refcounted *and* indexed** — but the refcount is on the node (strong `+4` / weak `+8`) and
the index lives in the *pool* (free-list / block index), **not** in the stored value. The value in
`Universe+0x18` is a **plain 32-bit pointer**, never an index+generation pair, and there is **no
owner-pointer field** other than `+0x00`.

`Universe+0x18` holds **strong** handles (store path bumps `+4`); `Universe+0x08` holds **weak**
handles of the same node type (`0066F630` corpus `part_00028.c:15638` `piVar6 = iVar3 + 8`,
`lock xadd +1`). That is the one substantive correction to A3c §5, which called both "weak".

---

## 2. The five phase functions

All five are the same 22-instruction fan-out over **`Universe+0x08`**, structurally identical and
differing only in the observer vtable slot immediate (and the branch displacements):

```
00657BE0  movzx eax, word ptr [ecx + 0xe]     ; count of Universe+0x08
00657BE4  push esi
00657BE5  mov  esi, dword ptr [ecx + 8]       ; base
00657BE8  push edi
00657BE9  lea  edi, [esi + eax*4]             ; end
00657BEC  cmp  esi, edi
00657BEE  je   0x657c0c
00657BF0  mov  ecx, dword ptr [esi]           ; handle = element
00657BF2  mov  eax, dword ptr [ecx + 8]       ; node+8
00657BF5  sar  eax, 0x1f                      ;   dead flag -> 0 / -1
00657BF8  and  eax, dword ptr [ecx]           ; obj = node->obj & mask  (0 if dead)
00657BFA  je   0x657c05                       ;   skip dead/null
00657BFC  mov  edx, dword ptr [eax]           ; obj->vtable
00657BFE  mov  ecx, eax
00657C00  mov  eax, dword ptr [edx + 0x3c]    ; slot 15
00657C03  call eax                            ; NO argument pushed by the phase
00657C05  add  esi, 4
00657C08  cmp  esi, edi
00657C0A  jne  0x657bf0
00657C0C  pop edi / pop esi / ret
```

| phase | VA | one line | broadcasts |
|---|---|---|---|
| `P5_4C` | `0x00657CA0` | for each weak handle in `Universe+0x08`, if the target is alive call its `vtbl[19]` | `+0x4C` (slot 19) |
| `P1_3C` | `0x00657BE0` | same loop, `vtbl[15]` | `+0x3C` (slot 15) |
| `P2_40` | `0x00657C10` | same loop, `vtbl[16]` | `+0x40` (slot 16) |
| `P3_44` | `0x00657C40` | same loop, `vtbl[17]` | `+0x44` (slot 17) |
| `P4_48` | `0x00657C70` | same loop, `vtbl[18]` | `+0x48` (slot 18) |

### Callers — **5 of 5 are frame task #2 `Engine::BeginFrame` (`0x00470020`)**

| phase | call site | instruction | containing fn | path to a frame task |
|---|---|---|---|---|
| `P5_4C` | `0x00467D2D` | `00657CA0 mov ecx,[0x2ac1f70]` @`00467D27`; `call 0x657ca0` | `FUN_00467CE0` | <- `004700CC` in `FUN_00470020` = **task #2** |
| `P1_3C` | `0x00467D38` | `ecx` load @`00467D32`; `call 0x657be0` | `FUN_00467CE0` | <- `004700CC` = **task #2** |
| `P2_40` | `0x00467D87` | `ecx` load @`00467D80`; `call 0x657c10` | `FUN_00467CE0` | <- `004700CC` = **task #2** |
| `P3_44` | `0x00467F7E` | `ecx` load @`00467F78`; `call 0x657c40` | `FUN_00467CE0` | <- `004700CC` = **task #2** |
| `P4_48` | `0x00467CCA` | `ecx` load @`00467CC4`; `call 0x657c70` | `FUN_00467C30` | <- `004700D5` = **task #2**; also `00407AC7` in `FUN_00407A90` |

`FUN_00467CE0` has exactly one direct caller in `.text` (`0x004700CC`) and `FUN_00467C30` two
(`0x004700D5`, `0x00407AC7`); the first of each pair is inside `FUN_00470020`, and the surrounding
code writes the engine latches `[0x2ABEC00+0x30/+0x31]` — the stop/pre-action bytes of
`frame_tasks.tsv` rows 7/10/11.
`FUN_00467C30`'s second caller, `FUN_00407A90`, is not a task: its address is pushed as a
callback fn pointer at `0x00407F5C` into `0x0055C570` (`push 0x407a90`), i.e. a scheduler/deferred
registration. So **P4_48 is the only phase with a second, non-frame-task entry point** (a scheduled
callback), and none of the five is `NOT FRAME-DRIVEN`.

Execution order inside task #2: `P5_4C`, `P1_3C`, `P2_40` (§`467D27..467D87`), then `P3_44`
(`467F78`); `P4_48` is in the *other* BeginFrame body `FUN_00467C30`, which runs after
`FUN_00467CE0` (called at `4700CC`, then `4700CC`'s sibling at `4700D5`). The slot numbers do **not**
run in order — which is a property of the engine's frame staging, not of the loop.

---

## 3. Per phase: does it iterate `Universe+0x18`? Is it the AI/perception update?

| phase | iterates `+0x18`? | loop instruction it *does* run | AI/perception? |
|---|---|---|---|
| `P1_3C` `0x657BE0` | **no** | `00657BE5 mov esi,[ecx+8]` / `00657C05 add esi,4` (list `+0x08`, count `+0x0E`) | **no** |
| `P2_40` `0x657C10` | **no** | `00657C15 mov esi,[ecx+8]` / `00657C35 add esi,4` | **no** |
| `P3_44` `0x657C40` | **no** | `00657C45 mov esi,[ecx+8]` / `00657C65 add esi,4` | **no** |
| `P4_48` `0x657C70` | **no** | `00657C75 mov esi,[ecx+8]` / `00657C95 add esi,4` | **no** |
| `P5_4C` `0x657CA0` | **no** | `00657CA5 mov esi,[ecx+8]` / `00657CC5 add esi,4` | **no** |

**Measured, not assumed:** for each of the five bodies the verifier scans every string operand for
`+0x18]` / `+0x1E]` → **0 occurrences in 5 of 5**, and for any `[eax + disp]` after the object is
materialised in `eax` → **0 occurrences in 5 of 5**. The only object-side access in the whole
broadcast is `mov edx,[eax]` (the vptr).

**Why none of them is the AI/perception update** (three independent facts):

1. The only call in each body is `call eax` through `[obj->vtable + slot]`; there is **no compile-time
   callee at all**, so no AI symbol can be named inside a phase.
2. The phase pushes **nothing** before that call: the observer slot is a nullary `__thiscall`
   (`ecx` = observer, no stack arguments). It receives no `dt`, no object and no frame context.
   Steering/perception updates in this engine take an argument (compare
   `00718690 push esi; call eax` in the per-object stages). A nullary call cannot be the step that
   advances AI with a time delta.
3. The list the phases walk is not the entity registry: it is `Universe+0x08`, whose **only** insertion
   path is `Universe::AddObserver` (`0x66F630`), reached from `0x6DED70`, reached from a single
   **script binding** site (`0x6E6C64`, §4). It is an observer/notification list, not the object list.

So the AI/perception work — if it happens under one of these slots — belongs to the *observer's*
`vtbl[15..19]` implementation, and is per-observer. It is **not** a property of the phase, and no phase
can be labelled "the AI update" from static evidence. `data/a3d_phases.tsv` records `is_ai = no` for
all five on that basis.

Where the engine does walk *objects* per frame is the neighbouring code in the same task-2 body:
`0x00554FA0` / `0x00554FB0` return `[begin,end)` of a global handle array, and the loops at
`00467D56`, `00467EAA`, `00467F2D` call `0x7187E0`, `0x718650`, `0x718780`, `0x7186F0` on each element
(each of those then walks a child list at `this+0x28`, count `+0x2E`, and calls a child `vtbl+0x44/0x50`).
That is the per-object stage machinery — a different chain from the five phases, and it is what an
entity actually rides. (Identity of those four stage functions: `UNVERIFIED`, they are cited here only
as "the loops that do touch objects".)

---

## 4. Eligibility: registration alone does **not** tick; no component is required either

**Result: registration in `Universe+0x18` is a *visibility* operation, not a tick.** The chain:

1. `FUN_006608A0(obj)` — gate, strong handle, `+0x18` append, then **one broadcast**:
   `00660970..00660984` walks `Universe+0x08` and calls each observer's `vtbl+0x54(obj)`
   (`00660983 push ebx; 00660984 call eax`). The new object is never added to `+0x08`.
2. `FUN_006609A0(obj)` — finds the handle in `+0x18` (loop `006609D0..006609D9`), `RemoveAt`
   (`00660A0C call 0x11b44c0`), then the same `+0x08` walk with `vtbl+0x58` (`00660A37 call edx`).
3. The five phases read `+0x08` only (§3). A registered object therefore receives **two**
   notifications (add, remove) and **zero** phase calls.

**Ticked ⇒ you must be in `Universe+0x08`, and no component is dereferenced.** The observer contract,
proven from the four places the engine calls into an observer:

| call | site | what it proves the observer must have |
|---|---|---|
| `vtbl+0x38` on subscribe | `0066F630` corpus `part_00028.c:15619` | a vtable slot 14 — called **unconditionally**, no null check on the observer |
| `vtbl+0x48` right after subscribe | corpus `part_00028.c:15654`, gated by `FUN_0045bed0()` (= `CheckEngineStop`, task #7) | slot 18 |
| `vtbl+0x54(obj)` on every object add | `00660984`; also back-filled for pre-existing objects from the global array `0x554FA0..0x554FB0` (corpus 15650) | slot 21 takes one object argument |
| `vtbl+0x58(obj)` on every object remove | `00660A37` | slot 22 takes one object argument |
| `vtbl+0x3C..0x4C` | the five phases | slots 15..19, nullary |

That is the whole requirement: **an object with a vtable carrying slots 14/15/16/17/18/19/21/22**, put
into `Universe+0x08` by `0x66F630`. Nothing at `obj+OFF` is read by the phases.

**The only field-level precondition anywhere on this path is on the *registration* side:**
`FUN_006608A0` silently returns unless `[obj+0x880] ∈ {0,1}`:

```
006608B4  mov  ecx, dword ptr [eax + 0x880]
006608BA  cmp  ecx, 1
006608BD  je   0x6608c7
006608BF  test ecx, ecx
006608C1  jne  0x66098f          ; anything else -> no handle, no append, no broadcast
```

`+0x880` is used as a small state enum elsewhere in the image (`== 1`, `== 2`, `!= 2`), not as a
component pointer; its exact meaning is `UNVERIFIED` (many classes use offset `0x880`). What *is*
proved is the consequence: an object whose `+0x880` is 2 is never registered and therefore never sees
`vtbl+0x54`, even though it is alive.

### Falsifier I ran for #4 (the check that would have killed the answer)

The alternates were "a phase reads `+0x18`" and "a phase dereferences a component at `obj+OFF`".
Both scans run over the five bodies in `a3d_verify.py` §3, and both return **0**:

```
   P1_3C 00657BE0  refs +0x18/+0x1E=0  obj+disp derefs=0  vtable-load=1  OK
   P2_40 00657C10  refs +0x18/+0x1E=0  obj+disp derefs=0  vtable-load=1  OK
   P3_44 00657C40  refs +0x18/+0x1E=0  obj+disp derefs=0  vtable-load=1  OK
   P4_48 00657C70  refs +0x18/+0x1E=0  obj+disp derefs=0  vtable-load=1  OK
   P5_4C 00657CA0  refs +0x18/+0x1E=0  obj+disp derefs=0  vtable-load=1  OK
```

Second falsifier, for "there is another way into `+0x08`" (which would restore a component-driven
tick): a census of the generic append `0x1401BB0` — **41 call sites**, none with both a
`[0x2ac1f70]` load and a `+8` target; and `Universe::AddObserver` `0x66F630` has **exactly one**
caller (`0x6DED95` in `0x6DED70`), which itself appears as an immediate exactly once in `.text`, at
`0x6E6C64`:

```
006E6C5D  push edx
006E6C5E  mov  dword ptr [ebp - 8], ecx
006E6C61  mov  dword ptr [ebp - 0x10], 0x6ded70     ; fn
006E6C68  mov  dword ptr [ebp - 4], 0x97ce30        ; generic script thunk (mov eax,[ebp+8]; call [eax])
006E6C6F  call 0x5a8a60                             ; register {fn, thunk} binding
```

`0x66F630` does not appear in any `.rdata`/`.data` dword, so it is neither virtual nor a table entry.
**Conclusion:** the five phases tick a script-curated observer list. Registration alone does not tick,
and no "component created by a subsystem ctor" is required *by the tick path* — only a vtable with the
right slots. If you want a puppet in that list, call `0x66F630` (or `0x6DED70`) yourself; if you want
it merely *visible* to observers, `0x006608A0` is the right call.

**Live probe that would overturn the last paragraph** (3 min): breakpoint `0x0066F630`, log
`*(u32*)(*(u32*)param_1)` (the observer) and `[observer]` (its vtable) for each hit. If the hits
include engine managers that were never added from the `0x6DED70` script binding, an additional
insertion path exists that this census missed, and the class list would be readable straight from
those logs.

---

## 5. Files

* `data/a3d_elements.tsv` — every `Universe+0x18` / element / node field with its proof instruction.
* `data/a3d_phases.tsv` — phase, VA, caller (VA + fn), `task_idx`, `iterates_objects`, `is_ai`,
  `broadcast_slot`, loop instructions.
* `runtime/a3d_verify.py` — re-disassembles **every cited VA**, re-derives the caller census, the
  41-site append census and both #4 falsifiers; prints the oracle lines; exit 0.
* Scratch probes (kept, not part of the oracle): `_a3d_scratch.py`, `_a3d_src.py`, `_a3d_refs.py`,
  `_a3d_appenders.py`, `_a3d_obs.py`, `_a3d_plus8.py`.

## 6. Corrections this pass produces for A3c §5

1. **"`+0x18` elements are weak handles" → they are strong handles.** The store path increments the
   refcount at `node+4` (`01401C1B/01401C23`), and the handle is created by `0xA0BDE0` (also `+4`).
   The *weak* handle factory is `0xA0BE50` (`+8`) and it is used for `Universe+0x08`.
2. **"weak handles `{ptr@0, refcount@4, tag@8}`" → 0x14-byte node with two counters and an intern key:**
   `{obj@0, strong@4, weak(24b)+dead bit31 @8, key qword@0xC}`, size `0x14` (`00A075B7/BA`,
   corpus 21561).
3. **"tick = 5 phases over `Universe+0x08`" is right about the list, but `+0x08` is not an entity
   list.** Its only insertion path is the script-exposed `AddObserver`, so the five phases are a
   notification fan-out, not an AI/entity tick. Do not treat "registered in `+0x18`" as "ticked".

## 7. Method / oracle

```
py bf-coop\subsystem-re\runtime\a3d_verify.py      # exit 0
```

| oracle | value |
|---|---|
| phases re-derived from the image | **5 of 5** (22 instructions each, slots `0x3C/40/44/48/4C`) |
| phases attributed to a caller | **5 of 5** — all to frame task #2; `P4_48` also to a scheduled callback |
| `+0x18` element stride | **4 bytes** (`006609D4 add ecx,4`, `006609C2 lea edx,[ecx+edx*4]`) |
| handle node size | **0x14 = 20 bytes** (`00A075B7/BA`, corpus 21561) |
| phases that read `+0x18` | **0 of 5** |
| phases that dereference `obj+disp` | **0 of 5** (only `[obj]` → vptr) |
| `Universe+0x08` insertion paths | **1** (`0x66F630` ← `0x6DED70` ← `0x6E6C64`) |
| generic append sites checked | **41 of 41**, 0 target `&Universe+8` |

**Caveats.** (a) `0x1401BB0`/`0x15DFF10` are generic `TArray<T*>` helpers; every claim above about
`+0x18` is tied to the `lea ecx,[edi+0x18]` at the call site, not to the helper. (b) The two
node-layout stores (`*piVar2 = 0`, the key qword) exist only in decompiled form; the verifier checks
them against the corpus file rather than the image. (c) Runtime observer membership is not claimed —
see the probe in §4.
