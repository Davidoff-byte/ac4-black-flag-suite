# proxy-update-crash-2026-11-21 — the NULL_CLASS_PTR_READ at `+0xA0`, resolved statically

Static job on `ref/ida/AC4BFSP.exe.i64` (imagebase `0x400000`), IDA MCP session **`0787ed82`**.
No build, no game, no live run. Companion to `guest-crash-2026-11-21.md` (dump 30168) and
`guest-crash-dump-2026-11-21.md` (dump 30168, static).

Subject: dump **33104**, `0x0075a1f8  mov ecx,[ecx+0A0h]  ecx = 0`, on the same world-update worker
that died in 30168 at `X+0x104`.

## 0. Method / coverage / limits

* **Tools:** `lookup_funcs`, `decompile`, `disasm`, `xrefs_to`, `get_bytes`, `find_bytes` on the opened
  `.i64`; `py -3.14 ops/tools/known.py`.
* **Coverage:** every frame address of dump 33104 resolved to a containing function with a real boundary
  (`0x75a1f8` → `sub_75A1F0`, `0x4adb0f` → `sub_4AD990`, `0x65de0d` → `sub_65DDC0`, `0x57e0de` →
  `sub_57E070`). The three ConcRT frames (`0xa327a6`, `0xa1db19`, `0x8165ce`) are the ones already
  resolved in `guest-crash-dump-2026-11-21.md` §2 and were not re-derived here.
* **Not covered / `[UNPROVEN]`:** (a) **which function writes `X+0x134`** — not found; a raw byte sweep
  for `mov [reg+134h],reg` (`89 ?? 34 01 00 00`) returns **236** hits image-wide and was not filtered to
  a class; (b) the site that **fills** the update queue with items; (c) whether the `DuplicateShip`
  proxy is registered as a live entity at all (mod-side, not in this binary).
* **Names:** `known.py` on `0x4AD990`, `0x65DDC0`, `0x503600` → **0 class-map hits, 0 dictionary hits**.
  Struct names here are **structural**, recovered from code. The one exception is `EntityGroup` for
  `0x503600`, which comes from the project class map (`IDB-2026-10-29/names.md`: vtable `0x1E4A128`,
  slot 3 = `0x503600`, size `0x149`), not from this session.
* Public PDB symbols are known-bad and unused. Instruction/dword addresses are quoted as IDA renders them.

---

## 1. The faulting instruction — `0x75a1f8`

`0x4adb0f` in the dump is **not** the fault; it is the return address inside `sub_4AD990` immediately
after `call sub_75A1F0` (`0x4adb0a`). The fault line is in `sub_75A1F0` (`0x75a1f0`, 11 instructions,
no IDA function boundary — an unmarked thunk; xrefs: `0x42350a`, `0x4adb0a`, `0x6cdf47`):

```
75a1f0  push ebp
75a1f1  mov  ebp, esp
75a1f3  mov  eax, [ebp+arg_0]      ; a2 = &record[0x20]   (see §2)
75a1f6  push eax
75a1f7  push ecx                   ; a1 = this (the object expected in ecx)
75a1f8  mov  ecx, [ecx+0A0h]       ; <-- FAULT. ecx == 0
75a1fe  mov  ecx, [ecx+4]          ; second hop
75a201  add  ecx, 0Ch              ; -> "slot descriptor"
75a204  call sub_5D55C0
```

`sub_75A1B0` (`0x75a1b0`) is the identical shape (`[ecx+0A0h]` → `[+4]`, no `+0xC`) and calls
`sub_5D2A50`.

### What object is expected in `ecx`, and where it comes from

The caller loads it two instructions earlier (`0x4adb03`):

```
4adafd  test byte ptr [edi+70h], 1  ; record flag bit 0x01 gates the POSITION write
4adb01  jz   short loc_4ADB0F
4adb03  mov  ecx, [edi+4]           ; <-- ecx = *(record + 4)
4adb06  lea  eax, [edi+20h]
4adb09  push eax
4adb0a  call sub_75A1F0
4adb0f  test byte ptr [edi+70h], 2  ; record flag bit 0x02 gates the ROTATION write
```

`edi` is `sub_4AD990`'s third argument (`a3`) — a **128-byte render record**, `edi = [ebx+8]` at
`0x4ad9ba`. So:

> **`ecx = *(record + 4)`. `record + 4` is a world field, not a list element and not a component of the
> item.** It is written once per top-level call in `sub_65DDC0`:

```
65ddd4  mov  ecx, [esi+4Ch]        ; G' (update-node group source)
65ddd7  mov  edx, [esi+24h]        ; X
65ddda  mov  eax, [edx+134h]       ; <-- L = *(X + 0x134)
65dde4  lea  edi, [esi+200h]       ; record = U + 0x200
65ddef  call sub_495EE0            ; reset record
65ddf7  mov  [esi+204h], ecx       ; record+4 = L        <-- the value that is NULL
65de05  mov  [edi], dx             ; record+0 = 1
65de08  call sub_4AD990            ; ecx = [[esi+4Ch]] (root node), a3 = record
```

So the null is **`L = *(X + 0x134)`**, where `X = *(U + 0x24)` and `U` is the item being updated.
`U+0x24` itself was **not** null: had it been, the fault would be at `0x65ddda` (`[edx+134h]` with
`edx=0`), not at `0x75a1f8`. The fault address itself is the proof.

### What `+0xA0` is on that object

Decoded from `sub_5D55C0` (`0x5d55c0`) with `this = [[L+0xA0]+4]+0xC`, `a2 = L`, `a3 = &record[0x20]`:

```c
if ( (*(this + 4) & 0x2000) != 0 && *(_DWORD *)(a2 + 144) == 1 )   /*0x5d55e8*/
{
    result  = (_WORD *)(*(_DWORD *)(a2 + 164) + *(this + 3));       /*0x5d5602*/
    *result = (int)(*a3 * 32767.0);      result[1] = ...;            /* 4 x int16 */
}
else
{
    result = (_WORD *)(*(_DWORD *)(a2 + 164) + *(this + *(_DWORD *)(a2 + 144) + 2));
    *(_OWORD *)result = *(_OWORD *)a3;                              /*0x5d5690*/
}
```

Reading that back as a layout:

| offset | owner | meaning |
|---|---|---|
| `X+0x134` | X | pointer to **L**, the object's render/level instance |
| `L+0x090` | L | **mode / render level (0..N)**, used as a *word-table index* |
| `L+0x0A0` | L | pointer to the **slot table / instance set** (P) |
| `P+0x004` | P | pointer to the slot descriptor block Q |
| `Q+0x00C` | Q | u16 descriptor table **D**: flags word at `D+8` (bit `0x2000` = packed 4×int16), per-mode slot index at `D+4+2*mode` |
| `L+0x0A4` | L | pointer to the **packed matrix buffer** that the slot index addresses |

So `+0xA0` on L is a two-hop handle into L's own matrix-slot bookkeeping, and the write at
`sub_5D55C0` stores the record's position (`&record[0x10]`, via `sub_75A1B0`) and rotation
(`&record[0x20]`, via `sub_75A1F0`) **into the shared matrix buffer of L**, not into the entity.

Note the unvalidated index: `*(this + *(a2+144) + 2)` uses `L+0x90` as a word index with **no bound
check** — the only prior constraint is `sub_425C40`'s level computation (`>>3 & 7` on `X+0x88`, i.e.
0..7 into `sub_5D13B0`). A clone with a defaulted `L+0x90` is an out-of-bounds descriptor read even
when `L` is non-null.

---

## 2. Frames `0x65de0d` and `0x57e0de` — one line each

* **`0x0065de0d`** — return address in `sub_65DDC0` (`0x65ddc0`, 0xb5) after `call sub_4AD990`
  (`0x65de08`); it re-tests the early-out byte `[esi+159h]` (`0x65de0d`) and then runs the post-step
  (render-level float from `[esi+8]`→`+0x5C`→`+0x8A0`, `sub_4260A0(*(esi+24h))`, `sub_658F50(esi+0x170)`).
  **Hands the object down** as: `ecx = [[esi+0x4C]]` (update-node group) and `a3 = esi+0x200`
  (render record), having primed `record+4` from `*(X+0x134)` two instructions earlier — `X` is the
  world object, it never passes `X` itself.
* **`0x0057e0de`** — return address in `sub_57E070` (`0x57e070`, 0x2bd) after `call [esi+0xD4]`
  (`0x57e0dc`) inside the batch drain loop:
  ```
  57e0d0  dec  edi
  57e0d1  js   short loc_57E0E1
  57e0d3  mov  ecx, [ebx+edi*4]      ; item -> ecx
  57e0d6  mov  eax, [esi+0D4h]       ; collection's per-item callback
  57e0dc  call eax
  57e0de  dec  edi
  ```
  **Hands the object down** in `ecx` = item pointer, `[ebx+edi*4]` from the batch array returned by
  `sub_57DCE0(&var_8)` (`0x57e08f`); no other argument. Dump 30168 used the *other* drain path of the
  same function (`0x57e26c  mov eax,[esi+0D4h] / 0x57e272 mov ecx,ebx / 0x57e274 call eax` →
  return `0x57e276`) with the **same** `[esi+0xD4]` callback field — same mechanism, different loop.

---

## 3. The list being walked, and what an entry must have valid

**Name: the world-update task list** — a ConcRT task-collection (`sub_57E070` = its drain/execute:
`+0x0D0` count, `+0xC0`/`+0xC4` item array+atomic count, `+0x90`/`+0x98` linked task state, `+0xD4`
per-item callback, `+0xA0`/`+0xA8` executor, self-destruct at refcount 0). Its **items are the
per-object update-step objects `U`**.

The callback is *not* generic: the two dumps reach **two different registered update steps** of the
same step table in `sub_5863D0` (`0x5863d0`, the function that declares
`UpdateWorldComponentAndWorldIsPausedBranch`, `UpdateCullFlagsWorldIsPausedBranch`,
`UpdatePreAIWorldIsPausedBranch`, …):

| item callback | step function | registered at |
|---|---|---|
| 30168 | `sub_669420` (`0x669420`, 0x7c) | data ref `0x587005` |
| 33104 | `sub_65DDC0` (`0x65ddc0`, 0xb5) | data ref `0x58719a` |

Both steps are `__thiscall(int this /* = U */)` and both immediately test the **same gate field**
`byte [U+0x159]` (`0x669429` / `0x65ddc7`) and both then use **`*(U+0x24) = X`**
(`0x669432` `mov ecx,[edi+24h]` → `sub_425C40`; `0x65ddd7` `mov edx,[esi+24h]`). That is the proof
that `U` is one class and that `X` is one class across the two dumps.

### How entries are added

* Into the collection: `+0xC0` pointer / `+0xC4` atomic count (push at `0x57e105`-`0x57e140` region,
  pop at `0x57e220`-`0x57e246`), and `sub_57DCE0(&var_8)` / `sub_8969B0()` take **batches** of items
  (`0x57e08f`, `0x57e1ca`). The *filler* (who enqueues a given entity's `U`) was **not** traced here —
  `[UNPROVEN]`.
* Into the step table: the (step function, object-offset) pairs are the static data refs above; that
  table is what makes an entity's `U` get a callback at all.

### Fields an entry must have valid for this walk (33104 path)

| # | field | required | what happens if not | address |
|---|---|---|---|---|
| 1 | `U+0x159` | `0` (byte) | step returns immediately | `0x65ddc7` |
| 2 | `U+0x24` | non-null `X` | fault reading `[X+0x134]` | `0x65ddda` |
| 3 | `X+0x134` | non-null `L` | **this crash** | `0x65ddd7`/`0x65ddf7` → `0x75a1f8` |
| 4 | `L+0x0A0` → `P` | non-null | fault | `0x75a1fe` |
| 5 | `P+0x004` → `Q` | non-null | fault | `0x75a201` |
| 6 | `L+0x090` | `0..3` *and* a valid entry of D's word table | out-of-bounds descriptor read | `0x5d5683` |
| 7 | `L+0x0A4` | allocated matrix buffer | write fault | `0x5d5602`/`0x5d5690` |
| 8 | `U+0x4C` → `G'` → `G` | non-null | fault before the above | `0x65ddd4`/`0x65dde1` |
| 9 | `G+0x24` flags, `G+0x08`/`G+0x0C` floats, `G+0x20` dword | valid | bad lerp / skipped flush | `0x4ad9af`…`0x4adaf7` |
| 10 | `G+0x74` array, `G+0x7A` u16 count | valid (recursion) | OOB walk over child nodes, **each of which re-enters the same shared record and the same `record+4`** | `0x4adad4`-`0x4adae5` |

The recursion is worth stating explicitly, because it widens the blast radius without looking like it:

```
4adad4  cmp   dx, [esi+7Ah]          ; child count
4adade  mov   ecx, [esi+74h]
4adae1  mov   ecx, [ecx+eax*4]       ; child node -> ecx
4adae4  push  edi                    ; SAME record
4adae5  call  sub_4AD990
```

`record+4` is written **once**, from the root `U`'s `X`, and is then reused by every child in the
hierarchy. So it is the root item's `X+0x134` that must be live — not each child's.

### The crux — what a `DuplicateShip` clone must be given that a normally-spawned ship has

A clone must be given, in this order:

1. a non-null world object `X` at `U+0x24` (it has this — otherwise the fault would be one frame lower), **and**
2. **its own render/level instance `L` at `X+0x134`** with `L+0x90` = a valid mode, `L+0xA0`/`P`/`Q`
   valid, and `L+0xA4` = an allocated packed-matrix buffer.

Point 2 must be **its own**, not the source's: `sub_5D55C0` writes the entity's position/rotation
**into `L+0xA4` at a slot index taken from L's own table**. Two entities sharing one `L` write the same
slot — the "position is exact" observation is consistent with exactly that (they land on one another's
transform), and it is a silent correctness bug even when it does not crash.

---

## 4. Clone vs normal ship: who initialises it, and what `Duplicate` does

### 4a. `EntityGroup::Duplicate` — `0x503600` (full body, this session)

```c
v5 = sub_A38120((int)off_275AFD0, a3);                                    /*0x503635*/
memset(v7, 0, sizeof(v7));  sub_A2DBD0(v7);                              /*0x503637*/
sub_A2DAE0(v5, sub_5034B0, &unk_27F6A44, v7);                            /*0x503655*/
sub_52A980(v5, a4);                                                      /*0x503664*/
sub_616640(*(unsigned __int16 *)(a1 + 326), dword_4DD5EE0);              /*0x50367e*/
sub_4F9870(*(_DWORD *)(v5 + 320), *(_DWORD *)(a1 + 320),
           *(unsigned __int16 *)(a1 + 326), a4);                          /*0x50369d*/
*(_OWORD *)(v5 + 256) = *(_OWORD *)(a1 + 256);                           /*0x5036a9*/
*(_OWORD *)(v5 + 272) = *(_OWORD *)(a1 + 272);                           /*0x5036b7*/
*(_OWORD *)(v5 + 288) = *(_OWORD *)(a1 + 288);                           /*0x5036c5*/
*(_OWORD *)(v5 + 304) = *(_OWORD *)(a1 + 304);                           /*0x5036d3*/
*(_BYTE  *)(v5 + 328) = *(_BYTE  *)(a1 + 328);                           /*0x5036e3*/
```

and the class initialiser it registers, `sub_5034B0` (`0x5034b0`):

```c
result = sub_527270(this, (int)&savedregs, a2, a3);                      /*0x5034df*/
if ( !a2 || a2 == 2 ) {
  *(_OWORD *)(this + 256) = *(_OWORD *)(this + 16);                      /*0x5034f5*/
  *(_OWORD *)(this + 272) = *(_OWORD *)(this + 32);                      /*0x503500*/
  *(_OWORD *)(this + 288) = *(_OWORD *)(this + 48);                      /*0x50350b*/
  *(_OWORD *)(this + 304) = *(_OWORD *)(this + 64);                      /*0x50351a*/
  ...  /* then walks the +0x140 pointer array (count +0x146) and unregisters entries */
}
```

**This is a group container, not a per-entity update/render object.** Class map:
`IDB-2026-10-29/names.md` — `EntityGroup`, size `0x149`, vtable `0x1E4A128`, slot 3 = `0x503600`,
`+0x100` 4×16-byte block, `field_0x140` array ptr, `field_0x146` u16 count. The body above matches
that row field for field: the "OWORD copies" are `+0x100..+0x13F`, the array is `+0x140`/`+0x146`
(`sub_616640` + `sub_4F9870`), the flag is `+0x148`.

So `EntityGroup::Duplicate`:

* **does** shallow-copy the 64-byte block `+0x100..+0x13F` **verbatim from the source group**
  (`0x5036a9`-`0x5036d3`) — every pointer in that block is therefore **shared with the source**, and a
  stale or zero value in the source is *inherited*;
* **does not** allocate, create, attach or touch any world object `X`, any `U+0x24`, any render
  instance `L`, or any `L+0xA0`/`L+0xA4` bookkeeping. There is no `+0x24` write and no call in the body
  except the allocator, the class binder, `sub_52A980`, `sub_616640`, `sub_4F9870`.

### 4b. Which function initialises the `+0xA0`-owning object (`L`) on the normal path

**Not identified. `[UNPROVEN]`.** What *is* verified, so the next pass starts here:

* `sub_425C40` (`0x425c40`) **reads but tolerates** `X+0x134` — `result = *(this+308)` (`0x425d14`),
  `if (result)` (`0x425d29`), and returns `0` when it is null. It keeps `L+0x90` (`[result+144]`)
  in sync with `sub_5D13B0((X+0x88>>3)&7, X+0x128)` by locking `X+0x104`, calling
  `sub_769200(X+0x128, 0, level)` (`0x425d78`) and `sub_76FCA0(X+0x130, level, 0xFFFF)` (`0x425da2`).
  **So the level-sync step runs happily with `X+0x134 == 0` and does not create it.**
* The **instance-pool/attach machinery** is `sub_69D440` (`0x69d440`, 0x333): it owns a 16-byte-stride
  entry array (`this+0xC`, u16 count at `this+0x12`) keyed by `(slotmask, level, flag)`, and on a miss
  does `sub_A085B0(0xC0,16,…)` → `sub_4061F0(192,0x10,…)` → `sub_769190(v24)` → `sub_769200(v25,…)`
  → `sub_76FCA0(entry+8, …)` (`0x69d688`-`0x69d759`). Its `X` is `v5 = sub_5220C0(*(this+8))`, proven to
  be `X` because it reads `v5+136` (render level), `v5+296` (id) and `v5+304` (ptr) — X's fields.
  **It stores the new instance into its own array entry at `+8`, never into `X+0x134`.**
* `sub_76DF20` (`0x76df20`) is the instance's own ctor (zeroes `+128/+136/+160/+164`, `sub_769200`).

So the *attach* routine that publishes an instance into `X+0x134` is still unnamed
(`mov [reg+134h],reg` = 236 raw hits, filtered: none). Until it is named, no mod can "call the engine
path" for point 2 with confidence.

### 4c. Answer to the question as asked

> which function initialises the object at `+0xA0`, and is that the same step `EntityGroup::Duplicate`
> performs or skips?

**It skips it.** `0x503600` performs: allocate + class-bind + copy the `+0x140` array + copy the
64-byte `+0x100..+0x13F` block + copy byte `+0x148` (§4a, quoted). It performs **no** initialisation of
any per-object update object or of any render/level instance — the string "no such argument exists",
already recorded in `ghost-identity-by-proxy.md` for the archetype question, applies equally here:
there is nothing in this body that can stand in for the attach step.

---

## 5. Is it one root cause with two symptoms? — **No** (same victim, different failures)

The two dumps:

| | 30168 | 33104 |
|---|---|---|
| fault | `ntdll!RtlEnterCriticalSection`, `lock btr [ecx],0`, `ecx = 0x194d2` | `0x75a1f8 mov ecx,[ecx+0A0h]`, `ecx = 0` |
| broken field | `X+0x104` (lock wrapper's `CRITICAL_SECTION*`) | `X+0x134` (`L`, the render/level instance) |
| how reached | `sub_669420` → `sub_425C40(*(U+0x24))` → lock `X+0x104` | `sub_65DDC0` → `[X+0x134]` → `0x75a1f8` |
| object | `X = *(U+0x24)` | `X = *(U+0x24)` |

**Yes on object identity, no on root cause.** Evidence for "same object class": both steps are update
steps of the same table (`0x587005` / `0x58719a`), both gate on `byte [U+0x159]`, both take the world
object from the *same* `+0x24` slot, and `sub_425C40` — called in the 30168 chain — is the *only*
reader of `X+0x88/0x104/0x128/0x130/0x134`, reading the very `+0x130`/`+0x134` pair that the 33104
chain dereferences. One class, one object, two fields.

But the failures are different in kind:

* **33104 is a null (never-set) pointer.** `X+0x134 == 0`, and `L` is *tolerated as 0* by the step that
  owns the field (`0x425d29 if (result)`). A null is the signature of a step that was never run.
* **30168 is corruption of a live object.** Per `guest-crash-dump-2026-11-21.md` §3, `X`'s other fields
  read sane on the same path, and `0x194D2` is neither a truncated pointer nor any value the four known
  mod setters can carry. A 4-byte null cannot produce `0x0001_94D2`, and a 16-bit store over the high
  half of the *null* `+0x134` cannot produce the `+0x104` symptom seen there.

The honest joint statement: **shared exposure, not a proven single writer.** Both update steps, when
driven over a proxy that the spawn path never finished, reach a field of `X` that nothing in the clone's
construction ever wrote — in 33104 it is still zero, and in 30168 something had already written a bad
value into a neighbouring field of the same 64-byte block. The `+0x104`/`+0x134` coincidence of offsets
(`EntityGroup`'s `+0x100..+0x13F` block is *exactly* a 64-byte block spanning both) is a **lead,
`[UNPROVEN]`**: `X` cannot be an `EntityGroup` (that class is `0x149` bytes; `X` is read at `+0x2D0` and
`+0x335`, so ≥ `0x337`), but it plausibly embeds the same 64-byte header type at `+0x100`.

---

## 6. Minimal fix

Ordered by what is provable today.

1. **Do not let a proxy into this walk until it has its own `L` (verdict-shaped (A)), and keep it out
   in the meantime (verdict-shaped (B)).** The engine's own early-out for exactly this situation is
   `byte [U+0x159]` (`0x65ddc7 cmp byte ptr [esi+159h],0 / jnz loc_65DE70`): set it non-zero on the
   proxy's update-step object and `sub_65DDC0` returns before it reads `record+4` at all. Same gate is
   honoured by `sub_669420` (`0x669429`), so it silences **both** observed chains. Then remove the
   proxies from the update list entirely; they only need to exist and hold a transform.
2. **If proxies must be walked, they need their own render/level instance.** That means running
   whatever publishes `X+0x134` — **unnamed** (§4b) — or constructing `L` (with `+0x90` mode, `+0xA0`
   slot set, `+0xA4` matrix buffer) and publishing it. **Copying `X+0x134` from the source is wrong**:
   `sub_5D55C0` writes the entity transform into `L+0xA4` at a slot index from L's own table, so a
   shared `L` means the proxy and its source overwrite each other's matrices — a silent correctness
   bug that outlives the crash.
3. **Pre-flight guard in the mod** before registering/enabling any proxy (cheap, catches both shapes):
   `X = *(U+0x24)`; require `X != 0`, `*(DWORD*)(X+0x134) != 0`, `L+0x90 <= 3`,
   `*(DWORD*)(L+0xA0) != 0`, `*(DWORD*)(*(DWORD*)(L+0xA0)+4) != 0`, `*(DWORD*)(L+0xA4) != 0`.
   On failure, do not enable the proxy — do not "fix it up" by copying pointers from the source.
4. **Keep the existing `X+0x104` write-guard** from `guest-crash-dump-2026-11-21.md` §6.2 (`this`
   vtable check before `SetGlobalMatrixInternal`/hull/sail): it is still the only mechanism by which a
   mod write can reach the `+0x104`/`+0x134` block with a wrong base.

---

## 7. Verdict

**(A) — the clone misses a field/call: it reaches the world-update walk with `X+0x134 == 0`, i.e. with no
render/level instance attached; fix here.**

* What `+0xA0` belongs to: **`L`**, the render/level instance published at `X+0x134`, whose `+0xA0` is the
  matrix-slot set (→ `P+4` → descriptor `Q+0xC`) and whose `+0xA4` is the packed matrix buffer the walk
  writes into (`0x5d5602`/`0x5d5690`).
* Do clones lack it: **yes for this dump** — `[X+0x134] == 0`, proven by the fault address (`0x75a1f8`,
  ecx=0) plus the producer quote (`0x65ddf7 mov [esi+204h],ecx`).
* Do both crashes share one root: **same victim object and same walk, no** — 33104 is a never-set null,
  30168 is a clobbered dword on an otherwise sane object (§5).
* Caveat that keeps this from being a (A)-with-a-named-call: the function that publishes `X+0x134` is
  **`[UNPROVEN]`**, so the actionable fix today is §6.1 (gate `U+0x159` / keep proxies out), with §6.2 as
  the real fix once the attach path is named.

---

## 8. Negative register (METHOD / COVERED / NAMES)

| claim | METHOD | COVERED | NAMES |
|---|---|---|---|
| `0x75a1f0` is the faulting function | `disasm` of the function + `xrefs_to` (3 sites) | the 11 instructions and all callers | idb has **no function boundary** here (thunk); `[UNPROVEN]` name |
| `*(X+0x134)` is the null | `disasm` of `0x65ddc0` (offset read at `0x65ddda`, store at `0x65ddf7`) + `sub_425C40` `*(this+308)` | both code paths that touch `+0x308` | — |
| `EntityGroup::Duplicate` initialises no per-entity object | full `decompile` of `0x503600` + `0x5034b0`, every store read | those two functions | class name from project map, not from `known.py` (0 hits) |
| the writer of `X+0x134` is unnamed | `find_bytes 89 ?? 34 01 00 00` → **236** hits; `C7 ?? 34 01 00 00` → **90**; not filtered by class | whole image, byte-pattern only (Rule 3 family: `mov`, `mov imm` — **`lea`+`inc`-style families not swept**) | ⇒ `[UNPROVEN]`, **not** "no writer" |
| the update-queue filler is unidentified | `disasm`/`decompile` of `0x57e070` only | the drain and the two dispatch sites | `[UNPROVEN]` |
| `off_275AFD0` names the class | `get_bytes` (64 B): `+8 = 0x01C02485`, `+0x18 = 0x6CD37645`; `known.py` → `0x01C02485` no name, `0x6CD37645` = `WorldTransitionPortal::PortalType` | that 64-byte record | neither is `EntityGroup` ⇒ the descriptor's hash field is **not** the class name here (`[UNPROVEN]`), dictionary collision possible |
| `X` is not an `EntityGroup` | size arithmetic from `sub_425C40` offsets (`+0x2D0`, `+0x335`) vs class map size `0x149` | both reads | — |

> **CORRECTION 2026-11-21 (supersedes the ProxySkipWalk premise):** U is NOT an entity component. Live logs show U=00000000 (no ActionComponent on the clone) for every proxy while the crash stayed at 0x0035a1f8. U is a per-view render/scene object, U = *(W+0x814) (sub_729130:0x72938F -> sub_588CA0, which sets *U = W), with sub_65DDC0 installed as the per-frame callback at U+0x129C by sub_5863D0; the faulting value is ONE per-walk L = *(*(U+0x24)+0x134) shared by every node, so 0x75a1f8 fires iff L == 0. See proxy-skipwalk-path-2026-11-21.md; guard sub_75A1F0 / sub_75A1B0 for L == 0.
