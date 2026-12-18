# A3b — the dynamic entity/AI driver behind frame task #8

**Status:** RESOLVED (static, disassembly-backed). Every row below is a disassembly-derived
fact, not an inference, unless marked UNVERIFIED.

**Chain:** `data/frame_tasks.tsv` task #8 `Engine::UniverseComponentStep` @ `0x0045BF40`
= `mov ecx,[0x2AC1F70]; jmp 0x00651040`. `0x00651040` is the real body (17 instructions,
`part_00027.c:5858-5876`, `FUN_00651040`). No separate top-level AI/entity task exists (G3).

---

## 1. Object / global and layout

`[0x02AC1F70]` is a **BSS pointer** (above the `.data` raw-backed end `0x02ABDA00`, so it reads
0 on disk) to a heap `Universe` instance:

| item | value | proof |
|---|---|---|
| singleton slot | `0x02AC1F70` | `mov ecx, dword ptr [0x2ac1f70]` @ `0045BF40` |
| pointee class | **Universe** | vtable `0x01E5C6E8`; `data/other.vtables.tsv:360`, `data/vt_slots.tsv:485` |
| allocated by | `FUN_005F1700(0x83b, 0, 0x98435A63)` | `0066E672 call 0x5f1700`; `0066E677 mov [0x2ac1f70], eax`; class id `0x98435A63` |
| ctor | `0x6689A0` (`Universe::Universe`) | `006689B3 mov [esi], 0x1E5C6E8`; `mov [esi+4],0` |
| object size | `0x20` | ctor zeroes `+0`, `+4`, `+8`, `+0x10`, `+0x18` only |

**Universe layout** — three 8-byte array headers (each `{ptr dword @+0, cap u16 @+4, count u16 @+6}`):

```
Universe+0x00  vptr (0x01E5C6E8)
Universe+0x04  flags / refcount (dword, set 0 by ctor)
Universe+0x08  array #1: base +0x08, cap +0x0C, count +0x0E
Universe+0x10  array #2: base +0x10, cap +0x14, count +0x16   <-- frame task #8
Universe+0x18  array #3: base +0x18, cap +0x1C, count +0x1E
```

Proof of the header shape: `FUN_00A062A0` (array-init) does
`mov dword ptr [eax], 0` + `mov dword ptr [eax + 4], 0`, i.e. one dword of base and one dword
holding `cap|count` (`00A062A2`, `00A062A8`); `FUN_00407C20` / `FUN_0065C570` treat any such
header as `movzx [h+6]` = size, `[h+4] & 0x3fff` = capacity.

### Field widths (proved, not assumed)

| field | abs offset | width | proof instruction |
|---|---|---|---|
| base | `+0x10` | **u32** | `00651045 mov esi, dword ptr [ecx + 0x10]` |
| cap | `+0x14` | **u16 in low 14 bits of dword** | `0065C58B mov edi,[esi+4]; 0065C58E and edi,0x3fff` |
| count | `+0x16` | **u16** | `00651040 movzx eax, word ptr [ecx + 0x16]`; store `0065C5D1 mov word ptr [esi+6], ax` |

### The `+0x16` pointer-scaling trap (CORRECTIONS C-006)

The decompiled body (`part_00027.c:5865-5868`) is:

```c
piVar3 = *(int **)(in_ECX + 0x10);          /* in_ECX is `int`, not `int*` */
piVar1 = piVar3 + *(ushort *)(in_ECX + 0x16);
for (; piVar3 != piVar1; piVar3 = piVar3 + 1) { ... }
```

* `in_ECX` is declared **`int`** (scalar), so `in_ECX + 0x10` is a **byte** offset — corroborated
  exactly by `mov esi, dword ptr [ecx + 0x10]`. C-006's error was that `in_ECX` was `int*`, so
  `in_ECX[0x168]` meant byte `+0x5A0`. Had `in_ECX` been `int*` here, `+0x10` would be `+0x40`.
* `piVar3` is **`int *`**, so `piVar3 + count` is *count elements*, proving the u16 is an **element
  count**, not a byte offset. A byte-offset reading would make the end `base + 0x16` in bytes.
* Cap is 14 bits (`&0x3fff`), so max 16383 elements; count is a separate u16 (max 65535).

**`comp+0xC`:** there is **no** function pointer at `Universe+0xC` — `+0xC` is array #1's capability
field. The inline function pointer the dispatcher uses is at **element+0xC** (see §3).

---

## 2. Every writer of the base (`+0x10`) and the count (`+0x16`)

`data/a3b_writers.tsv` holds all rows. Census method: the header is reachable only from the
singleton root, so every writer is either (a) the array-init called with `&Universe+0x10` from the
ctor, or (b) inside `FUN_0065C570` (the append, `lea esi,[ecx+0x10]`), or (c) inside the realloc it
calls. The 44 exact `mov ecx,[0x2AC1F70]`→call sites were each inspected; only `FUN_0065C570`
writes the header (the others are 19 `Find` calls and 5 vector-#1 iterators).

| # | field | writer VA | function | kind | instruction |
|---|---|---|---|---|---|
| 1 | base `+0x10` | `0x00A062A2` | `FUN_00A062A0` | zero-init, via ctor `0x6689A0` @ `0x6689C0` `lea ecx,[esi+0x10]` | `mov dword ptr [eax], 0` |
| 2 | base `+0x10` | `0x00A09B39` | `FUN_00A09AB0` | realloc/grow, via `0x65C5C2` | `mov dword ptr [esi], edi` |
| 3 | count `+0x16` | `0x00A062A8` | `FUN_00A062A0` | zero-init (dword covers cap+count) | `mov dword ptr [eax + 4], 0` |
| 4 | count `+0x16` | `0x0065C5D1` | `FUN_0065C570` | append (`AddUnique`) | `mov word ptr [esi + 6], ax` |
| 5 | count `+0x16` | `0x00A09B43` | `FUN_00A09AB0` | realloc (restore old count) | `mov word ptr [esi + 6], bx` |
| 6 | cap `+0x14` | `0x00A09B40` | `FUN_00A09AB0` | realloc | `xor dword ptr [esi + 4], eax` |

**Oracle:** `5 of 5 writers of +0x10/+0x16 accounted for` (2 base, 3 count), 3 functions
(`FUN_00A062A0`, `FUN_0065C570`, `FUN_00A09AB0`), **0 unexplained**.

Not writers: the destructor `0x6661F0` → `FUN_006607B0` frees the buffers
(`0066080A..00660839`) but stores neither base nor count; `FUN_00660A50`
(`add ecx,0x10; call 0x436AD0`) is a read-only `Find` (`0x436AD0` only compares `[eax]` to the key).

### Append routine `FUN_0065C570` (0x65C570)

```
0065C574  lea  esi, [ecx + 0x10]        ; header = this+0x10
0065C57D  call 0x15DFE50                ; AddUnique dedup: linear scan of [h]..[h]+count*4
0065C5C2  call 0xA09AB0                 ; grow: elem size pushed as 4
0065C5D1  mov  word ptr [esi + 6], ax   ; count++  (byte Universe+0x16)
0065C5D5  mov  dword ptr [ecx + eax*4 - 4], edx   ; store pointer at base[count-1]
```

`ecx` = the object that owns the array; when `ecx = [0x2AC1F70]` the append lands in Universe #2.

---

## 3. Element stride (proved from the loop)

```
00651049  lea edi, [esi + eax*4]   ; end = base + count*4
00651066  add esi, 4               ; <- the increment
00651069  cmp esi, edi
0065106B  jne 0x651050
```

**Stride = 4 bytes; element = one 32-bit pointer** (index-scaled by 4 from the u16 count).
Each element points at a **16-byte callback record** (`data/a3b_elements.tsv`):

```
+0x00  handler function pointer        (called through the thunk)
+0x04  0
+0x08  flags dword                     (dispatcher passes [e+8] & 0xFFFFFFFC)
+0x0C  thunk 0x011A3180                (the "inline function pointer" the dispatcher calls)
```

The dispatcher's call is `call [e+0xC]` @ `00651061`, after `push [e+8]&~3` and `push e`.
`0x011A3180` is `mov eax,[ebp+8]; mov ecx,[ebp+0xC]; mov edx,[eax]; jmp edx` — i.e. it forwards
`(record, flags)` to `*(void**)record`. Corpus corroboration (`FUN_0061C740`):

```c
*(undefined8 *)(in_ECX + 0x124) = 0x61a3a0;                       /* record+0 handler */
*(ulonglong *)(in_ECX + 0x12C)  = CONCAT44(FUN_011a3180, flags);  /* +8 flags, +0xC thunk */
FUN_0065c570(in_ECX + 0x124);                                     /* register &this->record */
```

---

## 4. Verdict — can a runtime-spawned entity be a member?

**The vector is a runtime-appendable dynamic array, but it is not an entity list and no entity-spawn
path appends to it. Membership is component-granular and constructor-time.**

*Membership is appendable* — the container is not fixed: `FUN_0065C570` grows it
(`FUN_00A09AB0` realloc, elem size 4), the cap field is live (`&0x3fff`), and the count is mutable.
Nothing confines it to a compile-time table.

*But the members are self-registering components, not entities* — the single strongest evidence is
that all **13** Universe append sites are construction prologues with the identical shape:

```c
*(u64*)(this + OFF)     = handler;                     /* record+0x0 */
*(u64*)(this + OFF + 8) = {flags, 0x011A3180};         /* record+0x8 / +0xC */
FUN_0065C570(this + OFF);                              /* append &this->OFF */
```

The appended pointer is `&this->OFF` — a 16-byte record **embedded inside a long-lived subsystem
object** (offsets `0x0C, 0x10, 0x14, 0x18, 0x3C, 0x70, 0x90, 0x124, 0x22C, 0x58C, 0x980, 0xBA8, 0xD80`).
A spawned NPC/entity owns no such record and nothing on a spawn path calls `FUN_0065C570`, so a
runtime-spawned entity cannot become a member by spawning. Membership changes only when one of these
subsystem objects is constructed (or a mod constructs an equivalent record and appends it).

**Falsifiers (run either):**

* *Runtime membership possible* — a breakpoint on `0x65C570` with `ecx == [0x2AC1F70]` that fires
  from a function on the NPC/entity spawn path, **or** a watch on `[0x2AC1F70]+0x16` showing the
  count rising during gameplay after all subsystem constructors have run.
* *Runtime membership disallowed* — the count at `Universe+0x16` is constant after world load and
  equal to the number of subsystem constructors that ran, and no spawn-path function appears among
  the 13 callers (the static result above).

---

## 5. Add-one recipe (if a mod needs it)

```asm
mov  ecx, dword ptr [0x02AC1F70]   ; Universe*
push <record_ptr>                  ; &{handler, 0, flags, 0x011A3180}
call 0x0065C570                    ; TArray<T*>::AddUnique(this+0x10, elem)
```

The call **exists in `.text`** at `0x0065C570` (not virtual, not stripped): 21 call sites total,
**13** of them with `ecx = [0x2AC1F70]`. It dedups on the record pointer, grows as needed, and bumps
the u16 at `Universe+0x16`.

---

## Method / oracle

```
py bf-coop\subsystem-re\runtime\a3b_verify.py
```

The verifier re-disassembles every cited address and recomputes the 44-site partition; it exits 0
only if all checks match. Reconciliation of `mov ecx,[0x2AC1F70]` → call (44 total):

| destination | count | meaning |
|---|---|---|
| `0x0065C570` | **13** | append to Universe vector #2 |
| `0x00660A50` → `0x436AD0` | **19** | `Find` in vector #2 (read-only) |
| `0x657C70/CA0/BE0/C10/C40` | **5** | iterate vector #1 (`+8`/`+0xE`) |
| no direct call | **3** | `0x45BF40` (the task-#8 thunk itself), `0x6E6B40`, `0x16C7140` |
| other | **4** | `0x66F730`, `0x66F630`, `0x6609A0`, `0x6608A0` |
| **total** | **44** | `44 = 13+19+5+3+4` |

Scripts (all new, nothing overwritten): `a3b_probe.py`, `a3b_append.py`, `a3b_writers.py`,
`a3b_corpus.py`, `a3b_methods.py`, `a3b_ecx.py`, `a3b_ecx2.py`, `a3b_reg.py`, `a3b_census.py`,
`a3b_verify.py`. Data: `data/a3b_writers.tsv`, `data/a3b_elements.tsv`.

**Caveats:** 6 of the 13 `a3b_elements.tsv` rows have `UNVERIFIED` handler values because the corpus
body was truncated; their embed offset and call site are verified. Linear disassembly of `.text`
desyncs (209k insns for a 27 MB section) — all scans here are function-aligned from the gamedb index.
