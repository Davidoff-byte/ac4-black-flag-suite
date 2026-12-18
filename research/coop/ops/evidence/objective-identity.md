# Objective identity — from pointers to a comparable id (O3)

Follow-on to `mission-manager-map.md` (O1/O2). That file proved the MissionManager layout; this one
follows the two **pointers** it produced (objective object, mission instance) into the object registry
that owns their identity, and answers: *what single value does a peer transmit for "mission M,
objective N"?*

Sources, both quoted verbatim below:
- `C:\Users\Administrator\ac4-decomp\<VA>.c` — IDA 9.3 / Hex-Rays output, names stripped.
- Instruction-level check of `0x9F0B50` done live in IDA (`AC4BFSP.exe.i64`, session `55e781db`,
  **opened and closed for this pass**). Hex-Rays was failing for every address in that session
  (`Decompilation failed at 0x62af40` — including addresses the tree decompiled fine), so the live
  session was used **only for disassembly**, never for decompilation.

Every claim is either a quoted body or a quoted instruction sequence. Anything not proven by a quote is
in **UNPROVEN** (§5) — do not read it as fact.

---

## 0. The one new struct: the object-id registry (`dword_4DD9824`)

`sub_9F0B50` — used by the previous doc as "the UID accessor" — is a 16-byte thunk. Its body, from the
live IDB:

```asm
; 0x9F0B50  sub_9F0B50
9f0b50  push 1
9f0b52  push 0
9f0b54  push ecx                          ; a2 = incoming ecx = the object
9f0b55  mov  ecx, offset unk_4DD9824      ; this = the global registry
9f0b5a  call sub_A200D0
9f0b5f  retn
```

So the real signature is `sub_A200D0(this = registry@unk_4DD9824, a2 = object, a3 = 0, a4 = 1)`.
**`a3` = 0 is the "mint if absent" flag** (see `sub_A200D0` in §2.3), so this accessor is
**lookup-only: it never creates an id.** The tree's `return sub_A200D0(this, 0, 1);` is the same call
with Hex-Rays having mis-assigned `ecx`; the asm above is authoritative.

The registry's entry table is proven by `sub_A1E8D0`:

```c
// 0xA1E8D0  sub_A1E8D0  size=104
_DWORD *__thiscall sub_A1E8D0(int this, int a2, int a3, int a4)
{
  v5 = *(unsigned __int16 *)(this + 22);
  if ( *(_WORD *)(this + 22) )
  {
    v7 = *(_DWORD **)(this + 16);
    v8 = v7;
    while ( v8[2] != a2 && (*v8 != a3 || v8[1] != a4) )
    {
      ++v6;
      v8 += 4;                        // stride 16 bytes = 4 dwords
      if ( v6 >= v5 )
        goto LABEL_7;
    }
    v10 = &v7[4 * v6];
    return v10;
  }
```

| registry entry off | type | meaning (proven by this compare) |
|---|---|---|
| `+0x00` | u32 | **u64 id, low dword** — matched against `a3` |
| `+0x04` | u32 | **u64 id, high dword** — matched against `a4` |
| `+0x08` | u32 | **object pointer** — matched against `a2` |
| stride | 16 | `v8 += 4` on a `_DWORD*` |

Same layout confirmed from the writer, `sub_A1F2F0`:

```c
// 0xA1F2F0  sub_A1F2F0  size=227
int __thiscall sub_A1F2F0(_DWORD *this, int a2, __int64 a3, int a4, char a5)
  ...
    sub_A1EAE0(this, a3, SHIDWORD(a3), a2, dword_4DD5EF8);   // id  -> object
    sub_A1DCF0(this + 1, a2, a3, SHIDWORD(a3));              // object -> id
```

Two maps keyed by the **full 64-bit** value (`SHIDWORD(a3)` is used, i.e. the high half is live data,
not padding). `a4` is a separate namespace/tag argument (callers pass `-1147772803` = `0xBB96607D`
and `-1350487065`).

---

## 1. The objective pointer (`entry+0x14`) — what the object actually holds

`0xF9F930` hands the pointer straight to `sub_72A5E0`, which is the only function that touches it as a
whole object:

```c
// 0x72A5E0  sub_72A5E0  size=62
int __thiscall sub_72A5E0(_DWORD *this)
{
  v2 = *(this + 8);                 // +0x20
  v3 = *(this + 9);                 // +0x24
  *(this + 8) = v2 & 0xFFF9FFFF | 0x20000;
  *(this + 9) = v3;
  v4 = sub_723C10();
  v4[1] = sub_9F0B50(this);         // the object's u64 id goes into the record
  v5 = sub_5D8B20();
  return sub_649FE0(v4, v5);
}
```

And `sub_62ABE0` reads a second field off it:

```c
// 0x62ABE0  sub_62ABE0  size=463
  v10 = sub_623C90((_DWORD *)this);
  if ( v10 && *(_DWORD *)(*(_DWORD *)(v10 + 40) + 36) == 1 )
    sub_72A5B0(v10);
```

### 1.1 Field table for the objective object (the `entry+0x14` target)

| off | type | proven access |
|---|---|---|
| `+0x20` | u32 | flags: `& 0xFFF9FFFF | 0x20000` (clears bits 17/18, sets bit 17) — `0x72A5E0` |
| `+0x24` | u32 | loaded and written straight back unchanged — `0x72A5E0` |
| `+0x28` | u32 | pointer to a descriptor; `*(*(u32*)(obj+0x28) + 0x24)` is compared to `1` — `0x62ABE0` |
| `+0x00` | u32 | **vtable** — `0x62AF40` does `(*(int (__thiscall **)(int))(*(_DWORD *)*v19 + 44))(*v19)` |

### 1.2 The direct answer for item 1: **no name string, no path, no numeric objective id**

Nothing in the quoted bodies reads a `char*`, a length, or a small integer identifier out of this
object. It carries a flag word, a descriptor pointer and a vtable — its identity is obtained **out of
band**, by `sub_9F0B50(obj)` → the registry's u64. That call is the only identity-producing access:

- `0x72A5E0` writes it into a fresh record: `v4[1] = sub_9F0B50(this);`
- `0x725450` (same idiom on a mission instance) writes it into a record at `+8`:
  `*(_QWORD *)(v10 + 8) = sub_9F0B50(this);`

So the answer to "does it hold a name string / path / hash / numeric id / pointer to asset?" is:
**none of those are present in the object; the object *is* registered in a global id table, and its
u64 there is its identity.** The literal name string (if one exists) is not reachable from any of the
quoted objective accessors — see UNPROVEN.

---

## 2. The mission instance and its u64

### 2.1 The u64 at the bound block `+0x0C`

`0x780B70` walks a registry entry and reads the id as **two dwords**:

```c
// 0x780B70  sub_780B70  size=188
  for ( i = result; v1 != i; v1 += 4 )
  {
    v3 = *(_DWORD *)(*(_DWORD *)v1 + 4);
    _InterlockedExchangeAdd((volatile signed __int32 *)(v3 + 4), 1u);
    v4 = *(_DWORD *)(v3 + 12);        // +0x0C  id low
    v5 = *(_DWORD *)(v3 + 16);        // +0x10  id high
    if ( v4 == -1135174182 && v5 == 7
      || v4 == 909628803 && v5 == 7
      || v4 == -1977148111 && v5 == 7
      || v4 == 1386019263 && v5 == 7
      || v4 == -841556674 && v5 == 7 )
    {
      v6 = (*(int *)(*(_DWORD *)(*(_DWORD *)v1 + 4) + 8) >> 31) & **(_DWORD **)(*(_DWORD *)v1 + 4);
      if ( v6 )
        sub_5B7820(v6);
    }
```

**This is the key structural result.** The "u64 UID" is not an opaque 64-bit hash: it is a
**(high dword, low dword) pair**, and here the high dword is the constant `7` for all five ids matched.

`0x62AF40` compares the same value against whole 64-bit literals, and their halves fall into a small
set — `0xA`, `0x9`, `0xB`, `0xC`:

```c
// 0x62AF40  sub_62AF40  size=634    (case 2)
          if ( a4
            && ((v9 = sub_9F0B50(*(_DWORD *)(this + 60)), v9 == 0xA7C6A5840LL)
             || v9 == 0xA079737FDLL
             || v9 == 0x9FD43E3ABLL
             || v9 == 0xA0797380ALL
             || v9 == 0xB46728CE8LL
             || v9 == 0xA079738CCLL
             || v9 == 0xA079738ECLL
             || v9 == 0xC5EE71F0ALL)
```

Decomposed: `0xA_7C6A5840`, `0xA_079737FD`, `0x9_FD43E3AB`, `0xA_0797380A`, `0xB_46728CE8`,
`0xA_079738CC`, `0xA_079738EC`, `0xC_5EE71F0A`.

Fact worth recording: four of the eight share the high dword `0xA`, and their low dwords
(`0x079737FD`, `0x0797380A`, `0x079738CC`, `0x079738EC`) differ by `13`, `194`, `32`. Near-adjacent
values inside one high-dword namespace are consistent with **ids allocated in a table per namespace**,
and are *not* consistent with unrelated 32-bit name hashes (see UNPROVEN 3).

`0x62AF40` is comparing a **runtime value against compile-time constants**. That alone proves mission
ids are not per-process counters: they are fixed by the data and therefore identical on any install
that ships the same asset.

### 2.2 Where the id comes from — `sub_A200D0`

```c
// 0xA200D0  sub_A200D0  size=204     (Hex-Rays output; live decompile failed, see header)
int __thiscall sub_A200D0(int this, int a2, char a3, char a4)
{
  if ( a2 )
  {
    sub_D587F0(&unk_4DD601C);
    if ( byte_27F4AC6 )
    {
      if ( a4 )
      {
        v5 = sub_A1E8D0(this, a2, 0, 0);          // try the registry first, id not yet known
        if ( v5 )
        {
          v6 = *v5;                               // id low dword straight out of the entry
LABEL_6:
          sub_AC6580(&unk_4DD601C);
          return v6;
        }
        v8 = *(_DWORD *)(a2 + 4);
        if ( (v8 & 0x3FFFF) != 0 && (v8 & 0x10000000) != 0 )
        {
          v6 = sub_A076A0(byte_4DD5FA0, a2);      // type-descriptor path
          goto LABEL_6;
        }
      }
      LODWORD(v9) = sub_A1EC40((_DWORD *)(this + 4), a2);
      v6 = v9;
      if ( !v9 )
      {
        if ( a3 )                                  // <-- mint flag
        {
          v6 = _InterlockedIncrement((volatile signed __int32 *)(this + 8));
          sub_A1F2F0((_DWORD *)this, a2, (unsigned int)v6, 0, 0);
        }
      }
```

Three facts fall out, all quoted:

1. **Lookup is by entry**: `v5 = sub_A1E8D0(...); v6 = *v5;` — the returned id is read out of the
   registry entry (`+0x00`), never recomputed.
2. **The only "minted" id is a counter**: `_InterlockedIncrement(registry + 8)`, stored with
   `namespace = 0` and high dword `0` (`(unsigned int)v6` zero-extends). That is a **process-local**
   id — it cannot have high dword `7`/`0xA`, so **missions do not use it**.
3. **The accessor we use never mints**: `sub_9F0B50` passes `a3 = 0` (§0, asm). So every id read
   through the manager is an id that already existed in the registry.

The mint-capable accessor is a different entry point: `9EE920.c` → `return sub_A200D0(a1, a2, 1);`.

### 2.3 The id is persisted and **re-bound to a new address on load**

`sub_A2F500` deserialises a buffer. For records whose type nibble is `0x13` it takes the *offset* of
the object inside the loaded buffer, finds the id recorded for it, **unregisters the old address and
re-registers the new one under the same id**:

```c
// 0xA2F500  sub_A2F500  size=698
          v22 = *(_DWORD *)(v8 + 8);
          if ( (HIWORD(*(_DWORD *)(v21 + v22 + 12)) & 0x3F) == 0x13 )
          {
            v23 = sub_A33F00(*(_DWORD *)(v21 + v22 + 8));
            if ( v23 )
            {
              if ( sub_A1FBA0(v23, -1147772803) )
              {
                v24 = a2[1] + ((*(_DWORD *)(v21 + *(_DWORD *)(v8 + 8) + 16) >> 5) & 0x7FF);
                LODWORD(v25) = sub_A200D0((int)dword_4DD9824, v24, 0, 0);
                v26 = v25;
                if ( v25 )
                {
                  sub_A1C9E0(v25);
                  sub_A201F0(dword_4DD9824, v24);
                  sub_A1F2F0(dword_4DD9824, (int)&v31[v24], v26, -1147772803, 0);
                }
```

Read literally: look up the id for the object at `v24` (**an address**, i.e. its position in the
buffer just read), release it, drop the address-keyed entry, then register `&v31[v24]` (the *new*
address) with `v26` — **the very same u64 that was read back out of the buffer content**.

**This is the direct answer to "stable across save-load":** the pointer changes, the u64 does not; the
engine's own load path re-establishes the mapping. `sub_A201F0(registry, obj)` exists purely to drop
the stale address.

### 2.4 Producer of the mission instance's own record

```c
// 0x725450  sub_725450  size=261     (this = mission instance)
  v3 = *(_DWORD *)(this + 32);
  *(_DWORD *)(this + 36) &= 0xFFFFFFF0;
  ...
  v10 = sub_723AD0();
  *(_QWORD *)(v10 + 8) = sub_9F0B50(this);     // u64 id into the record
  *(_BYTE *)(v10 + 16) = a2;
  v11 = sub_5D8B20();
  sub_649FE0((void *)v10, v11);
  result = this + 116;
  if ( *(int **)(this + 116) != &dword_4DD5F8C )
  {
    v13 = sub_61EDC0();
    result = sub_6288B0(v13, this, (__int32 *)(this + 80), (__int32 *)(this + 116), 1);
  }
```

Two things: the mission instance's own u64 comes from the *same* accessor (`sub_9F0B50(this)`), and
`this + 80` / `this + 116` = `+0x50` / `+0x74` are the two blocks passed to `sub_6288B0` — an
independent confirmation of the activation path in the previous doc.

Note `+0x24` (`this + 36`) is masked `& 0xFFFFFFF0` and later `| 0x20`: **the low nibble of
`instance+0x24` is a small enum** (§3).

---

## 3. Registry key semantics (`entry+0x08`, lookup `0x623BF0`)

Three accessors derive the key, each picking a different descriptor, each gated by a different type
predicate:

```c
// 0x776CB0  sub_776CB0  size=24
  v3 = *(_DWORD *)(a1 + 36);          // descriptor +0x24
// 0x776CD0  sub_776CD0  size=27
  v3 = *(_DWORD *)(*(_DWORD *)(a1 + 40) + 36);              // (obj+0x28) +0x24
// 0x776CF0  sub_776CF0  size=30
  v3 = *(_DWORD *)(*(_DWORD *)(*(_DWORD *)(a1 + 28) + 40) + 36); // ((obj+0x1C)+0x28) +0x24
```

and in `sub_62A930` they are tried in order, each behind a distinct predicate:

```c
// 0x62A930  sub_62A930  size=375
    if ( sub_626AD0(v5) )
    {
      v10 = sub_776CB0(v5);
      ...
    }
    else if ( sub_626B30(v5) )
    {
      v11 = sub_776CD0(v5);
      ...
    }
    else if ( sub_626B90(v5) )
    {
      v12 = sub_776CF0(v5);
```

Meanwhile `sub_62ABE0` tests the **same field** as a kind code and then looks up that literal:

```c
// 0x62ABE0  sub_62ABE0  size=463
  if ( *(_DWORD *)(v3[10] + 36) == 1 )     // v3[10] = instance+0x28 ; +0x24 == 1
  {
    sub_6288B0(this, (int)v3, v3 + 20, v3 + 29, 1);
    ...
  v11 = sub_623BF0(this, 1);
  sub_780B70(v11);
```

**Conclusion (proven):** the key is the dword at **`descriptor+0x24`**, and what it encodes is a
**kind/type discriminator**, not a per-instance identity:
- `0x62ABE0` compares it to the literal `1` and then looks up key `1` — the same value.
- `0x776CB0`/`776CD0`/`776CF0` read it from three different descriptors chosen by three different
  type predicates, so the key selects a *class* of object.
- `instance+0x24` (the other copy) is masked `& 0xFFFFFFF0` and OR'd with `0x20` in `0x725450`,
  i.e. the low nibble is a small enum sharing the dword with flags.

Consequence for the project: **two different objectives of the same kind collide on this key.** It is
not usable as "mission M objective N".

No hashing function is involved anywhere in this path — the key is a stored dword, read directly. The
"is it a hash?" question is therefore answered **no** for the registry key (UNPROVEN only for the u64
low half, §5.3).

---

## 4. Decision — what a peer transmits

> **Transmit two u64 registry ids: `mission_id = sub_9F0B50(instance)` and
> `objective_id = sub_9F0B50(objective)`, each carried as the full 64 bits.
> Read them from the live state (`MM+0x0C` block → `+0x0C` for the mission, `sub_623C90` → the
> objective object), never from a pointer value.**

Rejected alternatives, each with the quote that rejects it:

| candidate | verdict | why (quote) |
|---|---|---|
| objective / instance **pointer** | **rejected** | It is a heap address. `0xA2F500` proves the engine itself treats addresses as unstable: it drops the old one (`sub_A201F0(dword_4DD9824, v24)`) and registers the new one (`sub_A1F2F0(dword_4DD9824, (int)&v31[v24], v26, ...)`) while keeping `v26`. Two peers never share an address space. |
| **registry key** (`entry+0x08`) | **rejected** | It is `descriptor+0x24`, a kind dword: `0x62ABE0` compares it to the literal `1` and looks up `1`; `0x776CB0/776CD0/776CF0` read it from descriptors selected by *type* predicates. Multiple same-kind objectives share it. |
| **asset/definition pointer → name string** | **not available** | No quoted accessor of the objective object reads a `char*`. `0x72A5E0` and `0x62ABE0` touch only `+0x20` flags, `+0x24`, `+0x28` descriptor and the vtable. There is nothing to dereference to a name. |
| **hash of a name** | **not available / not needed** | No hashing function appears in the id path: `sub_A200D0` reads the id out of the registry entry (`v6 = *v5`). The registry key is a stored dword. |
| **u64 registry id** | **chosen** | See below. |

Why the u64 holds up:

1. **It is the engine's own identity for the object**, not something we invent: `0xA1F2F0` keys two
   maps by it (`sub_A1EAE0(this, a3, SHIDWORD(a3), a2, ...)` / `sub_A1DCF0(this + 1, a2, a3, ...)`),
   and the entry layout in `0xA1E8D0` is `{id_lo, id_hi, object}`.
2. **It is content-fixed, not process-local.** `0x62AF40` compares a runtime mission id against eight
   *compile-time* literals (`0xA7C6A5840LL`, …). A per-process counter could never match constants
   shipped in the exe. This is the strongest available evidence that two installs of the same build
   agree on the id.
3. **The mint path is not what produces it.** The only counter in the subsystem is
   `_InterlockedIncrement(registry + 8)` with namespace `0`/high dword `0`; mission ids have non-zero
   high dwords (`7`, `9`, `A`, `B`, `C`). And the accessor we use can't mint at all (`push 0` for
   `a3` at `0x9F0B50`).
4. **It survives save/load by construction**, with the address re-bound around it (`0xA2F500`).

Operational caveats that follow from the code (not style advice):

- **Carry all 64 bits.** Roughly thirty call sites in the tree take only the low half
  (`LODWORD(v1) = sub_A200D0(...)`), and `0xA200D0` itself returns only `*v5` in the decompiled body.
  Because high dwords differ per namespace (`7` vs `A`), a low-dword-only key can collide across
  namespaces. Use `sub_9F0B50` (which returns EDX:EAX — `0xA1F2F0` consumes `SHIDWORD(a3)`) and keep
  the pair.
- **Zero means "unregistered".** `sub_9F0B50` does not mint, so a `0` result must be treated as "no
  id", and the peer should send an explicit "none" rather than 0 if that matters.
- **Order matters, ordinals don't.** `sub_623C90` returns only the first active objective, so the
  pair `(mission_id, objective_id)` is what identifies the state; do not add an array index, which
  the manager never exposes.

---

## 5. UNPROVEN (do not treat as fact)

1. **Meaning of the two halves of the u64.** Proven: two dwords, high half constant per namespace
   (`7` in `0x780B70`, `9/A/B/C` in `0x62AF40`), low half varying. *Not proven:* that the high dword
   is a type/namespace tag rather than, say, a chapter or a pack id. The word "namespace" here is
   shorthand for "the value that is constant across ids in the same table".
2. **Whether the low dword is a hash.** `sub_A200D0` reads the id from the registry entry; no hashing
   call appears in the path. But the *first* assignment (which writes the asset's id) was not located,
   so a name→id hash performed at authoring/load time elsewhere is not excluded.
3. **Where the id is first assigned for a mission.** `sub_A1F2F0` receives the u64 from its caller
   (`0xA20F40`, `0xA508D0`, …) but no site in the quoted set shows the asset/definition supplying it.
   Load-time *re-binding* is proven (`0xA2F500`); load-time *creation* is not.
4. **Host/guest equality.** Argued from `0x62AF40`'s compile-time constants (same exe ⇒ same id for
   the same asset) but **not probed live on two processes**. Needs a two-client probe before it is
   treated as fact.
5. **Ordinal "objective N".** No function in the tree exposes an objective's index. `sub_623C90`
   returns only the first active entry; whether several objectives can be active at once remains
   unproven from the previous pass.
6. **No name string exists.** What is proven is narrower: *no quoted objective accessor reads one*.
   `0x72A5E0` / `0x62ABE0` do not. A name may exist on the descriptor (`objective+0x28`) or on the
   definition reached from `+0x1C`; not followed here.
7. **The descriptor chain.** `instance+0x28 → +0x20 → {+0x14 == instance, +0x18 byte}` (from
   `0x725450`: `v6 = *(_DWORD *)(*(_DWORD *)(this + 40) + 32); if ( *(_BYTE *)(v6 + 24) ) { if
   ( *(_DWORD *)(v6 + 20) == this ) …`). This has the same shape as the entry struct in `sub_67E760`
   (`+0x14` pointer, `+0x18` active byte) but is **not** proven to be the same type, and it is not
   proven to be the ownership link flagged as UNPROVEN #3 in `mission-manager-map.md`. Structural
   resemblance only.
8. **`a4` in `sub_A1F2F0`.** Two constants are seen (`-1147772803` = `0xBB96607D`,
   `-1350487065`) plus `0`, `1`, `2`. That it is a namespace selector is consistent with
   `sub_A1FBA0(v23, -1147772803)` in `0xA2F500` but is not proven by an enumerating accessor.

---

## 6. Read chain (replaces §5 of the previous doc)

```text
registry      : u32  = &unk_4DD9824                      ; the id registry itself
id(obj)       : u64  = sub_9F0B50(obj)                   ; lookup only; 0 = not registered
                       == sub_A200D0(&unk_4DD9824, obj, /*mint*/0, /*deep*/1)
id_entry(obj) : u32* = sub_A1E8D0(reg, obj, 0, 0)        ; {u64 id, obj, ...} stride 16
mission_id    : u64  = sub_9F0B50(instance)              ; == *(u64*)(bound_block + 0x0C) in the bound case
objective_id  : u64  = sub_9F0B50(sub_623C90(MM))        ; first active objective's id
reg_key       : u32  = *(u32*)(descriptor + 0x24)        ; kind/type, NOT an instance id
```

Cross-peer payload for "mission M, objective N":

```text
{ u64 mission_id ; u64 objective_id }        /* both from sub_9F0B50, both full 64 bits */
```
