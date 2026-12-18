# Perception manager step — what drives `0x174AF70`, what `0x17255D0` writes, and who is covered

**Job type:** static RE, read-only except this file. Binary `AC4BFSP.exe`, base `0x400000`, IDB
`D:\SteamLibrary\steamapps\common\Assassin's Creed IV Black Flag\AC4BFSP.exe.i64` (session `6181e49c`,
opened and **closed** during this job — `{"success":true,"saved":true}`).
Sources: IDA MCP (`xrefs_to`, `get_bytes`, `disasm`, `lookup_funcs`, `get_global_value`) and the
pre-decompiled tree `C:\Users\Administrator\ac4-decomp\<VA>.c`. Every code quote is verbatim from the
named file; every byte/pointer below was read from the IDB in this session and is labelled as such.

**Headline (three corrections to the dispatch premise):**

1. `0x174AF70` **is** a virtual step: `0x174DC90` is vtable slot `+0x20` (index 8) of the class built by
   `0x1725530` (vtable `off_26EDBF0`). `0x174DC90` is an 8-byte thunk whose only job is to call
   `0x174AF70`. The step **re-derives the query sphere from the observer's current position every call**
   and **starts an action** — it is a per-call poll, not an event handler and not a timer.
2. `0x17255D0`'s real body **does not contain** the `0x14C3C90` chain, the observer-presence read
   `*(*(A+0x5C)+0x8E0)`, the `0x101CE90` capability test or the `0x171A4C0` class ladder. Its gates are:
   two known-sets, a mode/flag pair, a handle mask, faction (`0x1719FF0`), and **distance only**. On
   success it **dispatches a message** (`sub_A014A0(ctx, dword_4E1785C, 0)`) — it does **not** write the
   known-set and does **not** raise an alert/danger record directly.
3. `0x174AF70` **does not iterate candidate pairs**. It registers the query, then **aborts** if any entry
   of `ctx+0x64` resolves (`sub_133FA50`), and otherwise picks **one** entry at random. The per-pair loop
   is inside the registered spatial query, which calls the predicate back.

---

## 1. The driving call: `vtable[+8] → 0x174DC90 → 0x174AF70`

### 1.1 `0x174DC90` is only ever referenced from data (i.e. it is a vtable slot)

`ida_xrefs_to(0x174DC90)` (this session):

```json
{"addr":"0x174DC90","xrefs":[{"addr":"0x26edc10","type":"data","fn":null}],"xref_count":1}
```

`0x26EDC10` is `0x26EDBF0 + 0x20` — **slot 8**. The table containing it, read with `ida_get_bytes`
(decoded little-endian u32):

```
0x26EDBF0 = 0x171DE50     0x26EDBF4 = 0x1243A70
0x26EDBF8 = 0x1243A70     0x26EDBFC = 0x678550
0x26EDC00 = 0x1243A70     0x26EDC04 = 0x9EE670
0x26EDC08 = 0x6C7780      0x26EDC0C = 0x1426100
0x26EDC10 = 0x174DC90   <-- slot +0x20
```

`ida_xrefs_to(0x26EDBF0)` returns exactly one reference, `0x172553b`, and the instruction there is the
vtable store of the constructor:

```
172553b: mov dword ptr [esi], offset off_26EDBF0
```

so `off_26EDBF0` **is** that class's vtable and slot 8 **is** `0x174DC90`.

### 1.2 `0x174DC90` (tree `174DC90.c`, size 8, attribute `thunk`)

```c
// 0x174DC90  sub_174DC90  size=8
// attributes: thunk
void __thiscall sub_174DC90(void *this, int a2)
{
  sub_174AF70((int)this);
}
```

Only `this` is forwarded; `a2` is dropped. `ida_xrefs_to(0x174AF70)` confirms `0x174dc90` is its **only**
code caller (`{"addr":"0x174dc90","type":"code","fn":{"name":"sub_174DC90","size":"0x8"}}`).

### 1.3 The object being stepped — ctor `0x1725530` (tree `1725530.c`, size 96)

```c
// 0x1725530  sub_1725530  size=96
int __thiscall sub_1725530(int this, int a2, int a3, int a4)
{
  sub_9F1760((_DWORD *)this);
  *(_DWORD *)this = &off_26EDBF0;
  ...                                    // +16..+40 zeroed, byte at +40 = 0
  *(_DWORD *)(this + 48) = off_26CF848;   // callback interface object
  *(_DWORD *)(this + 56) = 0;             // predicate slot, filled by 0x174AF70
  sub_78C550((_DWORD *)(this + 60));      // query / listener object
  *(_DWORD *)(this + 76) = &dword_4DD5F8C;
  *(_DWORD *)(this + 4) = a2;             // owner
  *(_DWORD *)(this + 12) = a3;            // ctx  ("v2 = *(this+12)" in 0x174AF70)
  *(_DWORD *)(this + 8) = a4;
  return this;
}
```

The three fields `0x174AF70`/`0x17255D0` use are all initialised here: `+12` = ctx, `+48` = the callback
interface consumed by `sub_796370`, `+76` = the picked-entry slot, `+60` = the query object.

### 1.4 Allocation site and the object size

The class is instantiated in an **undefined region** (`ida_lookup_funcs` on `0x17255a0` → `"Not a function"`;
IDA has no function boundary between the ctor at `0x1725530` and the predicate at `0x17255D0`). The
allocation and ctor call are visible in the disassembly:

```
17255a0: push 50h ; 'P'          ; 0x50 = 80 bytes — exactly the ctor's field span
17255a2: push eax
17255a3: mov ecx, ebx
17255a5: call sub_9EE650         ; allocator
17255aa: mov esi, eax
17255ac: test esi, esi
17255ae: jz short loc_17255BF
17255b0: mov ecx, [ebp+10h]
17255b3: push ecx
17255b4: push ebx
...
17255b8: (call to sub_1725530 — the data xref to the ctor)
```

`ida_xrefs_to(0x1725530)` = `[{"addr":"0x17255b8","type":"code"}]` — one call site, this factory. Who
calls the factory: **not resolved** (see UNPROVEN 1).

### 1.5 Cadence — what `0x174AF70` does per call (tree `174AF70.c`, size 366)

```c
void __thiscall sub_174AF70(int this)
{
  v2 = *(_DWORD *)(this + 12);                      // ctx
  *(_DWORD *)(this + 52) = this;
  *(_DWORD *)(this + 56) = sub_17255D0;             // per-pair predicate installed
  sub_796370((void *)(this + 60), (int (__thiscall ***)(_DWORD))(this + 48));   // register callbacks
  v3 = sub_7B0BA0();
  sub_777350((void *)(this + 60), v3);              // register query with the global broad-phase
  if ( !*(_DWORD *)(v2 + 120) )                     // ctx+0x78 == 0 -> bail
    goto LABEL_16;
  v4 = *(_DWORD *)(v2 + 100);                                 // ctx+0x64 : handle array
  v10 = v4 + 4 * *(unsigned __int16 *)(v2 + 106);             // ctx+0x6A : u16 count
  if ( v4 != v10 )
  {
    while ( !sub_133FA50(v4) )                                // skip entries that fail the test
    {
      v4 += 4;
      if ( v4 == v10 )
        goto LABEL_5;
    }
    goto LABEL_16;                                            // a "passing" entry -> bail
  }
LABEL_5:
  if ( ((*(int *)(*(_DWORD *)(v2 + 132) + 8) >> 31) & **(_DWORD **)(v2 + 132)) == 0 || *(float *)(v2 + 128) == 0.0 )
  {
LABEL_16:
    sub_A014A0(*(void **)(this + 12), dword_4E1785C, 0);
    return;
  }
  v5 = *(_DWORD *)(v2 + 92);                        // ctx+0x5C = observer entity
  if ( v5 )
    v6 = (int *)(*(_DWORD *)(v5 + 92) + 2184);      // (entity+0x5C)+0x888 = position pair
  else
    v6 = nullptr;
  *(_DWORD *)(this + 44) = v6;
  v7 = *v6;  *(_DWORD *)(this + 16) = *v6;
  v8 = v6[1]; *(_DWORD *)(this + 20) = v8;
  *(_DWORD *)(this + 24) = v7;  *(_DWORD *)(this + 28) = v8;
  sub_408D70((unsigned int *)(this + 16), *(float *)(v2 + 128));   // sphere = observer pos, r = ctx+0x80
  if ( *(_WORD *)(v2 + 106) )
  {
    v9 = sub_412340(0, *(unsigned __int16 *)(v2 + 106));           // rand(0, count)
    sub_1432710((volatile __int32 *)(this + 76), (__int32 *)(*(_DWORD *)(v2 + 100) + 4 * v9));
  }
  sub_1725720(this, (int)&savedregs, 1);            // -> CLCourtesanFlirt
  ...
}
```

What the cadence is, quoted rather than inferred:

* **The sphere is rebuilt from the live observer every call** (`v6` is read from `*(ctx+0x5C)+0x5C+0x888`
  each time, then `sub_408D70(this+16, *(float*)(ctx+0x80))`). Nothing caches a sphere between calls —
  that is the shape of a step that is expected to run repeatedly as the observation changes.
* **The observer's identity is re-tested every call** (`ctx+0x84` handle-mask != 0, radius != 0).
* **The action is started from the step** (`sub_1725720` → tree `1725720.c`, which calls
  `sub_14A08B0(v6, v3[23], "CLCourtesanFlirt", ...)` after `sub_1472D80(v3[23], 1)` reports the entity is
  idle).
* **The abort path is a message dispatch**: `sub_A014A0(ctx, dword_4E1785C, 0)`.

The only *registration* in the body is the listener pair `sub_796370` / `sub_777350`; there is **no timer,
no event subscription and no delimited frame counter** inside `0x174AF70`. Its cadence is therefore
"however often the owner calls vtable slot `+0x20`".

### 1.6 Relation to `sub_1712270` (the `vt[+8]` thunk the previous job followed)

`ida_xrefs_to(0x1712270)` (this session) reports six data references — i.e. six places install the
function pointer as a callback:

```
0x662bb5  (data, in/near sub_6626C0 — the AI ctor's  a1+1456 store)
0x663c51  (data, in sub_663590, size 0xbee)
0x1394fc0 (data, in sub_1394FA0, size 0x30)
0x15e322a (data)
0x1725490 (data, inside sub_1725460 — the ctor quoted in perception-candidate-loop.md §1.2)
0x18f5f12 (data)
```

`0x1712270` itself (tree `1712270.c`):

```c
int __thiscall sub_1712270(void *this)
{
  return (*(int (__thiscall **)(void *))(*(_DWORD *)this + 8))(this);
}
```

so `sub_1712270(x)` = `x->vt[+8](x)`. If the owner passes an instance of the class built at `0x1725530`
as `x`, that resolves to `0x174DC90 → 0x174AF70`. Whether the AI engine passes such an instance as `this`
is the remaining link and is **UNPROVEN** (item 2). What *is* proven is that the step is a virtual slot at
`+0x20` on this class, and that `0x1712270` is a generic "call slot 8 on yourself" thunk installed in at
least six places.

---

## 2. The predicate `sub_17255D0` — full body (tree `17255D0.c`, size 333)

```c
// 0x17255D0  sub_17255D0  size=333
char __userpurge sub_17255D0@<al>(int a1@<ecx>, int a2@<ebp>, int a3)
{
  v3 = *(_DWORD *)(a1 + 12);                       // ctx
  v4 = (int *)(a3 + 12);                           // candidate record -> handle at +0x0C
  if ( sub_15DFF10((unsigned __int16 *)(v3 + 100), (int *)(a3 + 12)) )   // known-set #1
    goto LABEL_10;
  LOBYTE(v5) = sub_15DFF10((unsigned __int16 *)(*(_DWORD *)(v19 + 8) + 48), v4);  // known-set #2
  if ( (_BYTE)v5 )
    goto LABEL_10;
  if ( !*(_DWORD *)(v3 + 116) && *(int **)(v3 + 144) != &dword_4DD5F8C )   // ctx+0x74 == 0, ctx+0x90 != default
  {
    v5 = *(_DWORD *)*v4 & (*(int *)(*v4 + 8) >> 31);          // handle mask (low-bit sign trick)
    v6 = (__int32 *)v5;
    if ( v5 )
    {
      LOBYTE(v5) = sub_1719FF0(v5);                            // faction test
      if ( (_BYTE)v5 )
      {
        sub_413460(v6, &v18);                                  // candidate position
        v7 = *(_DWORD **)(v3 + 92);                            // observer entity
        v20 = (float)(*(float *)(v3 + 112) + 1.0) * (float)(*(float *)(v3 + 112) + 1.0);   // (r+1)^2, r = ctx+0x70
        v8 = sub_413460(v7, &v17);                             // observer position
        ...                                                    // |cand - observer|^2 -> v17.m128_f32[0]
        if ( v20 > v17.m128_f32[0]
          || (v12 = *(_DWORD **)(v3 + 144), v5 = (int)v12[2] >> 31, (v5 & *v12) != 0)
          && ( ... sub_413460((_DWORD *)(v5 & *v12), &v17); ... v20 > v17.m128_f32[0]) )
        {
LABEL_10:
          LOBYTE(v5) = sub_A014A0(*(void **)(v19 + 12), dword_4E1785C, 0);
        }
      }
    }
  }
  return v5;
}
```

### 2.1 Gate order, as written

1. `sub_15DFF10(ctx+0x64, candidate+0x0C)` — **known-set #1** (the array `0x174AF70` scans).
2. `sub_15DFF10(this+8 … +48, candidate+0x0C)` — **known-set #2**, a *different* set on the owner object.
3. `ctx+0x74 == 0` **and** `ctx+0x90 != &dword_4DD5F8C` — mode/flag gate (default-initialised pointer is
   `&dword_4DD5F8C`, per the ctor at §1.3 / `0x1725544`).
4. `v5 = *(_DWORD*)*v4 & (*(int*)(*v4 + 8) >> 31)` — the handle word masked by the 0/-1 sign mask of its
   second dword (the same idiom used at `ctx+0x84` and `ctx+0x90`); zero ⇒ no entity ⇒ nothing happens.
5. `sub_1719FF0(entity)` — **faction test** (tree `1719FF0.c`: `sub_6F6010` / `sub_133A4C0` /
   `sub_19017C0(v3, v2 + 20)`; the shape of the earlier-documented faction gate).
6. `|candidate − observer|² < (ctx+0x70 + 1.0)²` — **distance**, computed in SSE against
   `sub_413460(ctx+0x5C)`, i.e. the observer entity's position.
7. Optional second distance, same radius, against the entity resolved from `ctx+0x90` (only if that handle
   is non-null).

**There is no `0x14C3C90`, no `*(*(A+0x5C)+0x8E0)`, no `0x101CE90`, no `0x171A4C0` in this body.** Those
belong to the other predicate family recorded in `perception-candidate-loop.md`; the dispatch's "filter
chain" does not describe `0x17255D0`.

### 2.2 What success writes

Every successful path (and both early outs in `0x174AF70`) terminate in the same call:

```c
sub_A014A0(*(void **)(v19 + 12), dword_4E1785C, 0);   // 0x17255D0, LABEL_10
sub_A014A0(*(void **)(this + 12), dword_4E1785C, 0);  // 0x174AF70, LABEL_16
```

i.e. **a message/event is posted to the ctx object with the id held in `dword_4E1785C`**. It does **not**
add the candidate to either known-set (the known-sets are only *read*), does not write a danger record, and
does not write any per-pair field. `ida_get_global_value` on `0x4E1785C`, `0x4E17854`, `0x4E17858` returned
`0x0` for all three at rest in the IDB image (import-style slot, resolved at runtime) — so the id's value is
**not** recoverable statically here (UNPROVEN 5).

---

## 3. Iteration coverage

Two distinct loops exist, and neither is "every entity in the world":

**(a) The candidate loop is the registered spatial query.** It is not in `0x174AF70`; that function only
installs the predicate at `this+56`, registers the callback interface `this+48` with `sub_796370`, and
registers the query `this+60` with the global broad-phase via `sub_777350(this+60, sub_7B0BA0())`. The
query yields `a3` records whose handle is at `a3+0x0C`, and the predicate is invoked once per record.

**(b) `0x174AF70`'s own scan of `ctx+0x64` is a bail-out, not a visit.** It walks 4-byte handles for
`ctx+0x6A` entries and calls `sub_133FA50` on each; **if one passes the test it jumps to `LABEL_16` and
returns** (message dispatch). It never pairs entries, never calls the predicate, and never touches a
candidate body. Whatever `sub_133FA50` means, the loop is inverted relative to "iterate and process":
`while ( !sub_133FA50(v4) ) { v4 += 4; ... }` — i.e. it *skips* entries for which `sub_133FA50` is false
and stops at the first one for which it is true.

**(c) The subset the predicate itself admits** (quoted in §2.1): candidates in either known-set are
rejected; `ctx+0x74 != 0` rejects everything; unresolvable handles are rejected; non-faction entities are
rejected by `0x1719FF0`; out-of-radius entities are rejected. So the set the predicate lets through is
**hostile-or-related faction, unknown to both sets, within `r+1` metres of the observer**.

No coverage filter reads a "is player", "is local", "is remote" or "network id" field: the full gate list
is exactly §2.1 items 1–7.

---

## 4. Guest body verdict

**Conditional: yes, if it is a real entity that the registered query returns — and it is rejected by two
specific gates, neither of which is about being a guest.**

For a guest body that is a real entity in the host's world (real handle, valid `+0x5C`, real position pair
at `(entity+0x5C)+0x888`):

* **Yes** it is visited — on exactly the same terms as any host entity — **provided** the query registered
  at `this+60` enumerates it. Coverage is the query's result set (`a3`), not a global walk (§3a).
* It then passes the filter chain in §2.1 **if**:
  * its handle is **not** in `ctx+0x64` (known-set #1) — **rejection gate A**;
  * its handle is **not** in `owner+8`'s set at `+48` (known-set #2) — **rejection gate B**;
  * `ctx+0x74 == 0` (a context-wide mode; if set, *every* candidate is rejected);
  * the handle resolves non-null under the `& (>>31)` mask;
  * `sub_1719FF0(entity)` returns true (faction relation — so a guest on a non-hostile faction is rejected
    here, same as a host NPC would be);
  * it is within `(ctx+0x70 + 1.0)` metres of the observer (`ctx+0x5C`), and — when `ctx+0x90` is set —
    within the same radius of that second entity.
* On success the predicate posts `sub_A014A0(ctx, dword_4E1785C, 0)`; nothing is written back about the
  candidate, so being rejected by gate A/B is a *state* condition, not a per-tick verdict.

**Nothing in the chain requires the body to be a host-owned/player body.** The only ways a real guest
entity is not seen are: (i) the spatial query never enumerates it (registration/insertion into the query's
broad-phase), or (ii) gate A — it is already in `ctx+0x64`. A non-entity mirror/visual puppet is not
covered by this path at all (no handle to be a candidate with).

---

## 5. UNPROVEN

1. **Callers of the factory at `~0x17255A0`** (the `push 50h` / `sub_9EE650` / `call sub_1725530`
   sequence). IDA has no function at `0x17255A0` (`lookup_funcs` → `"Not a function"`), so no xref list was
   available for it. Consequently the *owner* of the step object is not identified — only that it is
   allocated as 0x50 bytes and constructed with `(owner, ctx, a4)`.
2. **Whether `sub_1712270` is invoked with an instance of this class as `this`.** The thunk is a generic
   `vt[+8]` dispatch installed at six sites (listed in §1.6); the class whose slot 8 is the step is the one
   built at `0x1725530`. Joining the two needs either the caller of the factory or a runtime breakpoint.
3. **`sub_133FA50`** — the test applied to each `ctx+0x64` entry. Its polarity is unknown, so the sentence
   "a passing entry aborts the step" is quoted from control flow only, not from the semantics of the test.
4. **`dword_4E1785C`'s id** — read as `0x0` in the IDB image; not resolved to a message/event name.
   `dword_4E17854`/`0x4E17858` (used by `sub_17254F0` on `ctx+0x5C`'s handle-test) likewise.
5. **Class ids / names** for `off_26EDBF0` and `off_26CF848` (the callback interface) — raw addresses only.
   The `CLCourtesanFlirt` string in `sub_1725720` is the only name attached to this path.
6. **`ctx+0x84` and `ctx+0x90`** — both handled as masked handles; `ctx+0x84` is tested for presence in
   `0x174AF70`, `ctx+0x90` supplies an optional second distance reference in `0x17255D0`. Whether either is
   the observer itself or a second (e.g. target) entity was not proven.
7. **How the query at `this+60` enumerates candidates** (`sub_796370`, `sub_777350`, `sub_78C550`,
   `sub_7B0BA0`) — the broad-phase insertion side, i.e. exactly the step that decides whether a newly
   spawned guest entity is ever returned, remains unread.

**Tooling note:** the IDB was opened, queried (all calls above passed `database=6181e49c`), and closed
saved at the end of the job. `decompile` failed at `0x1725530`, `0x1719FF0` and `0x17255D0` (IDA has no
function object at the first two, and the third was answered from the tree), so those quotes come from
`ac4-decomp`; everything about vtables, bytes, xrefs and the factory/allocator comes from the IDB.
