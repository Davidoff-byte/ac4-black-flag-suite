# Ship despawn / tombstone path + `ShipDamageEvent` (plan N5, N7)

Date: 2026-11-08. Binary: `AC4BFSP.exe` (imagebase 0x400000), decompiled tree
`C:\Users\Administrator\ac4-decomp`, IDA Pro 9.3 via MCP for gaps.

Status: **N5 = FOUND (removal path identified and quoted). N7 = PARTIAL** — the type, its
descriptor, its real constructor and the queue-append factory are proved; *who delivers the
events and what each field means* is **not** proved (see §7, §8).

Every code block below is a verbatim excerpt of the decompiled tree at the VA in its header.
No body has been paraphrased into pseudo-C.

---

## 1. The naval list container — layout re-confirmed

`sub_1096740` (0x1096740) is the "nuke naval ships near point" helper and is the cleanest
statement of the container layout in the tree:

```c
// 0x1096740
  if ( *(_WORD *)(a1 + 1006) )                       // count  = manager + 0x3EE, u16
  {
    v17 = 0;
    do
    {
      v7 = (*(int *)(*(_DWORD *)(v17 + *(_DWORD *)(a1 + 1000)) + 8) >> 31) & **(_DWORD **)(v17 + *(_DWORD *)(a1 + 1000));
      ...
      v17 += 208;                                    // stride 0xD0
      result = v16 + 1;
      v16 = result;
    }
    while ( result < *(unsigned __int16 *)(a1 + 1006) );
  }
```

* `a1 + 0x3E8` (`+1000`) = data pointer, `a1 + 0x3EE` (`+1006`) = `u16` count, `0xD0` stride.
* Entity unwrap expression, used identically everywhere:
  `(*(int *)(*(_DWORD *)entry + 8) >> 31) & **(_DWORD **)entry`
  — i.e. `entry+0` is a handle-control-block pointer `h`; the entity is `*h` masked by the
  sign bit of `*(int*)(h+8)`. (`h+4` is the strong count, `h+8 & 0xFFFFFF` the weak count —
  see the release idiom in §3.) The exact meaning of the `>> 31` bit is *unproven* (§8).

Entry layout as written by the insert path (§2): `+0x00` handle ref, `+0x04` handle ref,
`+0x08` dword (id-ish, copied from the temp at +0x08), `+0x10..+0xBF` transform/state
(0xC0 bytes, built by `sub_1045840`/`sub_105ECA0`), `+0xC0`, `+0xC1` two bytes.
Wait — see §2 for the exact stores; the two trailing bytes are at `+192`/`+193` = `+0xC0`/`+0xC1`.

## 2. Insert — `sub_109B500` (0x109B500)

De-duplicates first (scan for the same entity, return if present), then grows the array and
appends one 0xD0 entry:

```c
// 0x109B500
    v9 = v25;
    v10 = *(_DWORD *)(v25 + 1004) & 0x3FFF;          // capacity = mgr+0x3EC & 0x3FFF
    if ( (unsigned int)*(unsigned __int16 *)(v25 + 1006) + 1 > v10 )
    {
      if ( v10 >= 0x18 )
        v11 = (*(_DWORD *)(v25 + 1004) & 0x3FFFu) / 3 + (*(_DWORD *)(v25 + 1004) & 0x3FFF);
      else
        v11 = v10 + 4;
      sub_106A020(v25 + 1000, v11, dword_4DD5EE0);   // grow: (ptrField, newCap, allocator)
    }
    v12 = *(_DWORD *)(v9 + 1000);
    v13 = *(unsigned __int16 *)(v9 + 1006) + 1;
    *(_WORD *)(v9 + 1006) = v13;
    v13 *= 208;
    v14 = v13 + v12 - 208;                           // &data[count]
    if ( v13 + v12 != 208 )
    {
      *(_DWORD *)v14 = v21;                          // handle ref 1
      _InterlockedExchangeAdd((volatile signed __int32 *)(v21 + 4), 1u);
      *(_DWORD *)(v14 + 4) = v22;                    // handle ref 2
      _InterlockedExchangeAdd((volatile signed __int32 *)(v22 + 4), 1u);
      *(_DWORD *)(v14 + 8) = v23;                    // dword copied from temp
      sub_1045840((_OWORD *)(v14 + 16), (int)v24);   // 0xC0-byte block at +0x10
      *(_BYTE *)(v14 + 192) = v24[176];
      *(_BYTE *)(v14 + 193) = v24[177];
    }
```

So capacity lives at `mgr+0x3EC` (low 14 bits), pointer at `+0x3E8`, count at `+0x3EE` —
the same three-word container used elsewhere in the tree (compare `sub_1347390`'s
`+0x3E8`-family at `+1000/+1004/+1006`).

## 3. Removal — `sub_107D1D0` (0x107D1D0)  ← **the despawn path**

```c
// 0x107D1D0
unsigned int __thiscall sub_107D1D0(int this, int a2)   // a2 = entity pointer
{
  if ( a2 )
    v3 = *(int **)(a2 + 200);
  else
    v3 = &dword_4DD5F8C;
  v11 = v3;
  _InterlockedExchangeAdd(v3 + 1, 1u);
  sub_18E1D70(&v11);
  v4 = (int)v11;
  if ( !_InterlockedDecrement(v11 + 1) && (*(_DWORD *)(v4 + 8) & 0xFFFFFF) == 0 )
    sub_A094D0(byte_4DD5FA0, v4);

  result = *(unsigned __int16 *)(this + 1006);
  v6 = 0;
  if ( *(_WORD *)(this + 1006) )
  {
    for ( i = *(_DWORD *)(this + 1000); ; i += 208 )
    {
      v8 = (*(int *)(*(_DWORD *)i + 8) >> 31) & **(_DWORD **)i;
      if ( v8 == a2 )
        break;                                        // found index v6
      result = *(unsigned __int16 *)(this + 1006);
      if ( ++v6 >= result )
        return result;                                // not in list: no-op
    }
    v9 = *(unsigned __int16 *)(this + 1006);
    if ( v6 + 1 != v9 )
      sub_1066950(*(_DWORD *)(this + 1000) + 208 * v6, 208 * v9 + *(_DWORD *)(this + 1000) - 208);
    sub_1285DF0(208 * v9 + *(_DWORD *)(this + 1000) - 208);   // destroy last slot
    --*(_WORD *)(this + 1006);                                // count--

    v10 = *(_DWORD **)(this + 5748);                          // player-ship handle at +0x1674
    result = (int)v10[2] >> 31;
    if ( (result & *v10) == v8 )
    {
      sub_10688C0(result, this);
      result = *(_DWORD *)(this + 5748);
      if ( !_InterlockedDecrement((volatile signed __int32 *)(result + 4)) && (*(_DWORD *)(result + 8) & 0xFFFFFF) == 0 )
        result = sub_A094D0(byte_4DD5FA0, result);
      *(_DWORD *)(this + 5748) = &dword_4DD5F8C;              // clear player-ship slot
    }
  }
  return result;
}
```

And the copy it uses, `sub_1066950` (0x1066950) — a **refcounted entry assignment** `src → dst`,
0xD0 bytes, releasing whatever the destination held before:

```c
// 0x1066950
int __thiscall sub_1066950(int this, int a2)          // this = dst entry, a2 = src entry
{
  v2 = *(_DWORD *)a2;
  _InterlockedExchangeAdd((volatile signed __int32 *)(*(_DWORD *)a2 + 4), 1u);
  v4 = _InterlockedExchange((volatile __int32 *)this, v2);
  if ( !_InterlockedDecrement((volatile signed __int32 *)(v4 + 4)) && (*(_DWORD *)(v4 + 8) & 0xFFFFFF) == 0 )
    sub_A094D0(byte_4DD5FA0, v4);
  v5 = *(_DWORD *)(a2 + 4);
  _InterlockedExchangeAdd((volatile signed __int32 *)(v5 + 4), 1u);
  v6 = _InterlockedExchange((volatile __int32 *)(this + 4), v5);
  if ( !_InterlockedDecrement((volatile signed __int32 *)(v6 + 4)) && (*(_DWORD *)(v6 + 8) & 0xFFFFFF) == 0 )
    sub_A094D0(byte_4DD5FA0, v6);
  *(_DWORD *)(this + 8) = *(_DWORD *)(a2 + 8);
  sub_105ECA0((void *)(this + 16), a2 + 16);
  *(_BYTE *)(this + 192) = *(_BYTE *)(a2 + 192);
  *(_BYTE *)(this + 193) = *(_BYTE *)(a2 + 193);
  return this;
}
```

**So the removal is swap-and-pop, not shift-down**: the *last* entry is copied into the hole
and the (now duplicate) last slot is destroyed. Consequences, all direct from the code above:

* **Order is scrambled on every removal** — this is the mechanism behind the "naval list
  reordered" observations in `hull-hp-found.md` §193/§285. Any index-keyed bookkeeping is invalid.
* Two entry-lifetime objects are released (`sub_1285DF0` on the last slot, plus the swap
  decrements the overwritten refs). `sub_1285DF0`'s body was **not** read; by call sites
  (`sub_107D1D0`, `sub_1070770`, `sub_109B500` pass the address of a temp whose `+0/+4`
  refs were just incremented) it is the entry destructor. Body = UNPROVEN (§8).
* If the removed entity is the **player's own ship** (`*(this+0x1674)`, 5748), the slot is
  additionally cleared to the null-handle sentinel `&dword_4DD5F8C` via `sub_10688C0`.

### What a holder of a raw entity pointer sees afterwards

| Question | Answer | Basis |
|---|---|---|
| Lingering dead entry in the naval list? | **No.** The entry is overwritten and the last slot destroyed; count decremented. There is no tombstone slot. | `sub_107D1D0` body above |
| Is the entry's handle container freed? | Yes — last-slot destructor `sub_1285DF0`, and the strong count on both `+0/+4` controls is decremented. Control block destruction at zero is `sub_A094D0`. | `sub_107D1D0`, `sub_1066950` |
| Is the **`GcLShip` entity memory** freed by this path? | **Not by this function.** It never frees the entity; it only touches handle control blocks. Whether the entity dies later (its own refcount hitting zero in the entity manager) is **UNPROVEN**. | absence of any entity-free call in the body |
| Is the raw entity pointer safe to deref later? | **Assume not.** Treat as dangling from the frame the list entry disappears. | consequence of the above |

### The caller: `sub_12353B0` (0x12353B0) — the ship teardown entry point

```c
// 0x12353B0
int __thiscall sub_12353B0(int *this)
{
  v2 = *(this + 3);                                  // this + 0x0C  -> ship object
  sub_107D1D0(*(_DWORD *)(v2 + 1392), *(_DWORD *)(v2 + 164));   // mgr = *(v2+0x570), entity = *(v2+0xA4)
  v3 = *(unsigned __int16 **)(*(this + 3) + 32);
  v25 = v3;
  if ( sub_6F5F70(*(_DWORD *)(v2 + 164)) )
  {
    v10 = dword_4E04A20;
    v4 = sub_6F5F70(*(_DWORD *)(v2 + 164));
    sub_506F30(v3, v2, v4, v10);                     // score / kill credit
  }
  ...  /* five sub_52BEE0(v5, this, id, ctx) "report to system if registered" blocks */
  if ( *(_BYTE *)(v2 + 920) || *(_BYTE *)(v2 + 921) )
  {
    ... /* two more sub_52BEE0 reports */
    v6 = *(_DWORD *)(*(_DWORD *)(*(_DWORD *)(v2 + 164) + 92) + 96);
    v7 = *(_DWORD *)(v2 + 1896);
    _InterlockedExchangeAdd((volatile signed __int32 *)(v7 + 4), 1u);
    sub_691690(v6, v7, (_DWORD *)1, 0);
    v8 = *(_DWORD *)(v2 + 1900);
    _InterlockedExchangeAdd((volatile signed __int32 *)(v8 + 4), 1u);
    sub_691690(v6, v8, (_DWORD *)1, 0);
    *(_BYTE *)(*(_DWORD *)(v2 + 1392) + 1044) = 0;   // mgr+0x414 flag cleared
  }
  return sub_A014A0((void *)v2, dword_2ABE910, 0);
}
```

Reading, in order: `this` is a small command/observer record whose `this+0x0C` is the ship
object `v2`; the ship's naval-manager pointer is `v2+0x570` and its entity is `v2+0xA4`.
Removal from the naval list is **step one** of teardown. Everything after it is
notification/scorebook, and the tail call `sub_A014A0(v2, dword_2ABE910, 0)` is the final
object teardown in the same call — the trailing call's semantics are **UNPROVEN** (not read
beyond its argument shape).

**Did I prove `v2+0x570` is the naval manager?** Indirectly but strongly: `sub_107D1D0`
requires exactly the object whose `+0x3E8/+0x3EC/+0x3EE` is the naval array, and the only
caller passes `*(v2+1392)`. No second call site exists in the tree
(`grep sub_107D1D0` → 1 caller). Whether `v2+0x570` can be resolved from a *remote/local ship
entity* without going through this teardown record is **UNPROVEN** — see §8.

### What the mod must do to detect a sunk ship safely

1. Keep only the **32-bit entity id** in mod state, never a raw `GcLShip*` across frames.
2. Each frame (or on demand), scan `mgr+0x3E8` for `count = *(u16*)(mgr+0x3EE)` entries,
   unwrap each with `(*(int*)(*(DWORD*)e + 8) >> 31) & *(DWORD*)*(DWORD*)e`, and compare ids.
3. **Present** ⇒ alive. **Absent** ⇒ despawned/sunk ⇒ emit the mod's tombstone exactly once
   (absence is idempotent, so a "seen set" keyed by id is required so you do not re-fire).
4. Never trust an index: swap-and-pop (§3) scrambles order at every removal.
5. The player's own ship is `mgr+0x1674`; when it is cleared, `sub_10688C0` has already run
   for it — do not send it a normal tombstone.

This is strictly stronger than watching hull HP cross zero, because it also covers
despawns that never reach zero (script removal, streaming out).

---

## 4. `ShipDamageEvent` — descriptor (N7)

Bytes at `0x28F1980` (IDA `get_bytes`, 0x28F1960..0x28F19BF):

```
0x28F1980: 00 00 00 00                    00 00 00 00 (zero)
0x28F1984: 40 03 6A 02                    -> 0x026A0340   name pointer
0x28F1988: a3 25 6f fa                    (0xFA6F25A3, opaque; likely a name CRC - unproven)
0x28F198C: 38 b0 23 99                    -> 0x9923B038 = 2569252920  (class id, matches)
0x28F1990: 60 01 00 00                    -> 0x160        (size, matches)
0x28F1994: 08 00 00 00                    -> 8            (alignment/flags - unproven)
0x28F1998: 00 00 00 00  00 00 00 00        (zero)
0x28F19A0: ff 7f ff 7f                    (sentinel pattern)
0x28F19A4: 90 3a 21 01                    -> 0x01213A90   constructor entry
```

`get_string(0x026A0340)` → **`"ShipDamageEvent"`** (verified in IDA). So the descriptor is
confirmed, and the ctor pointer is at `0x28F19A4` (= descriptor `0x28F198C` + 0x18,
= name-slot `0x28F1984` + 0x20).

`xrefs_to 0x28F198C` → **0 references**: the descriptor is reached only from a registration
table, never by an immediate id. That is why a `find_bytes` on a class id finds nothing.

## 5. The constructor

`0x1213A90` is **not a function** in the IDB — it is a thunk:

```
1213a90  push ebp
1213a91  mov ebp, esp
1213a93  mov ecx, [ebp+8]        ; this = arg0
1213a96  pop ebp
1213a97  jmp sub_120ADE0
```

So the registered "ctor" is *place-construct into caller-supplied memory*, and the real body
is `sub_120ADE0` (also not a function in the IDB — no boundary; read by disassembly).
`xrefs_to 0x1213A90` → 0; `xrefs_to 0x120ADE0` → 4 code refs:
`0x11D0E26` (factory, §6), `0x19EA8AA` (embedded sub-object, §6), `0x120E8EC` (inside
`sub_120E8C0`, a 0x4F-byte thunk — likely the "destroy/placement-delete" twin), `0x1213A97`
(the thunk above).

### `sub_120ADE0` — what it initialises (verbatim, trimmed to the stores)

```asm
120adfb  mov esi, ecx
120adfd  call sub_650DF0                              ; base-class ctor (event base)
120ae02  mov dword ptr [esi], offset off_26A21DC       ; vtable
120ae08  xorps xmm0, xmm0
120ae0b  movaps xmmword ptr [esi+10h], xmm0
120ae0f  movaps xmmword ptr [esi+20h], xmm0
120ae13  movaps xmmword ptr [esi+30h], xmm0
120ae19  mov [esi+50h], eax                            ; eax = 0
120ae1c  mov [esi+58h], eax
120ae1f  mov [esi+5Ch], eax
120ae22  mov eax, offset dword_4DD5F8C                 ; null-handle sentinel
120ae2e  movss dword ptr [esi+40h], xmm0
120ae33  movss dword ptr [esi+44h], xmm0
120ae38  movss dword ptr [esi+48h], xmm0
120ae3d  mov dword ptr [esi+4Ch], 7                    ; enum default = 7
120ae44  movss dword ptr [esi+54h], xmm0
120ae49  mov [esi+60h], eax                            ; \ three handle fields
120ae4f  mov [esi+64h], eax                            ;  | set to the null sentinel
120ae54  mov [esi+68h], eax                            ; /
120ae57  call sub_14B5F30                              ; construct member at esi+6Ch
120ae5f  call sub_1297A40                              ; construct member at esi+70h
120ae6a  mov [esi+154h], ecx                           ; ecx = 0
120ae7e  movaps xmmword ptr [esi+20h], xmm0            ; xmm0 = xmmword_26A0800
120ae82  movaps xmmword ptr [esi+30h], xmm0
120ae8e  movss dword ptr [esi+54h], xmm0               ; xmm0 = dword_1E3D7B4
120ae93  mov dword ptr [esi+58h], 0FFFFFFFFh           ; -1
120aedd  mov [esi+5Ch], ecx                            ; 0
120aed7  mov [esi+155h], cl
120aee0  mov [esi+157h], cl
```

**The ctor takes no event data.** The thunk passes only `[ebp+8]` into `ecx`; nothing else is
read from the stack. Therefore amount / target / shooter / hit-zone are **not** set here —
they must be written by whoever fills the object after `new`. See §7 for how far that got.

### Field table (initial values only — semantics NOT established)

| Offset | Size | Init | Note |
|---|---|---|---|
| `+0x00` | 4 | `off_26A21DC` | vtable (2 data xrefs: `0x120AE02`, `0x11EA7CA` — a second ctor exists at ~`0x11EA7xx`, not read) |
| `+0x04` | 0x0C | — | untouched by ctor (base-class state from `sub_650DF0`) |
| `+0x10` | 0x10 | zero, then `xmmword_26A0800` | vec4 |
| `+0x20` | 0x10 | zero, then `xmmword_26A0800` | vec4 |
| `+0x30` | 0x10 | zero, then `xmmword_26A0800` | vec4 |
| `+0x40` | 4 | `0.0f` | float, candidate "amount" — unproven |
| `+0x44` | 4 | `0.0f` | float |
| `+0x48` | 4 | `0.0f` | float |
| `+0x4C` | 4 | `7` | int enum default (candidate "hit zone" default — unproven) |
| `+0x50` | 4 | `0` | int |
| `+0x54` | 4 | `dword_1E3D7B4` (float const) | float |
| `+0x58` | 4 | `0` then `-1` | int; `-1` = "no id" is a very common sentinel here (unproven) |
| `+0x5C` | 4 | `0` | int; second id half |
| `+0x60` | 4 | `&dword_4DD5F8C` | handle ref (null sentinel) |
| `+0x64` | 4 | `&dword_4DD5F8C` | handle ref (null sentinel) |
| `+0x68` | 4 | `&dword_4DD5F8C` | handle ref (null sentinel) |
| `+0x6C` | ? | `sub_14B5F30(this)` | member, extent unknown |
| `+0x70` | ? | `sub_1297A40(this)` | member, extent unknown |
| `+0x154` | 4 | `0` | |
| `+0x155` | 1 | `0` | byte flag |
| `+0x157` | 1 | `0` | byte flag (note: `+0x156` is never written — padding or written elsewhere) |

The three null handles at `+0x60/+0x64/+0x68` are the best structural hint that the event
carries up to three entity references (plausibly attacker / victim / instigator) — **unproven**.

## 6. Who constructs it — the queue-append factory `sub_11D0E00` (0x11D0E00)

```asm
11d0e02  mov ecx, offset unk_2AC1FCC
11d0e07  call sub_D587F0                ; lock/access the global event array
11d0e0c  mov ecx, dword_2AC1F68         ; allocator/heap object
11d0e12  push 10h                       ; alignment 0x10
11d0e14  push 160h                      ; size 0x160
11d0e19  call sub_418A80                ; allocate one element
11d0e1e  mov edi, eax
11d0e20  test edi, edi
11d0e22  jz short loc_11D0E2B
11d0e24  mov ecx, edi
11d0e26  call sub_120ADE0               ; <-- the ShipDamageEvent ctor
11d0e2b  movzx eax, word_2AC1FC2        ; count (u16)
11d0e32  mov esi, dword ptr unk_2AC1FC0
11d0e38  and esi, 3FFFh                 ; capacity (low 14 bits)
11d0e3e  inc eax
11d0e3f  cmp eax, esi
11d0e41  jbe short loc_11D0E74         ; fits -> append
...                                     ; else grow: cap+4, or cap/3+cap (same policy as §2)
```

Conclusion: **there is no per-event factory function with parameters.** `ShipDamageEvent` is
constructed by `sub_11D0E00`, which only (a) allocates 0x160 bytes, (b) runs the ctor, and
(c) appends the object to a **global deferred-event array**: capacity word at
`0x2AC1FC0 & 0x3FFF`, count `u16` at `0x2AC1FC2`, stride `0x160` (pointer word therefore at
`0x2AC1FBC`). The caller of `sub_11D0E00` fills the fields between "allocated" and "count++"
— that filling code is **inside `sub_11D0E00`'s continuation and was not read** (§8); the
arguments it receives are not visible in the excerpt above.

A second construction site exists: `0x19EA8AA` calls `sub_120ADE0` with `this = esi+0x60`,
i.e. a `ShipDamageEvent` **embedded as a sub-object at +0x60 of a larger object** (the
surrounding object writes `+0x24=0x2D, +0x28=0x5A, +0x2C=0x87` and constructs members at
`+0x14`, `+0x1C0`; total size ≥ 0x1F8). Whether that path is "reuse a scratch event instance"
or an unrelated owner is **UNPROVEN**.

## 7. Viability as a sync primitive — verdict

**Proven:**
* A real, registered class `ShipDamageEvent`, id `0x9923B038` / 2569252920, size `0x160`.
* Constructed through a **global queue** (`0x2AC1FBC/FC0/FC2`, stride 0x160), not through a
  direct listener callback. A queue is the right shape for state sync: one drain per frame.
* The object has three handle fields (`+0x60/+0x64/+0x68`) large enough to identify two
  entities plus a context, and two int fields (`+0x58/+0x5C`) that default to `-1`/`0`
  — an id pair shape.

**Not proven (blocking):**
* Who **drains** the global array. No consumer of `0x2AC1FC2` was located in this pass.
* Which field is amount/target/shooter/zone. The ctor writes no payload; the filler body was
  not read.
* That it is raised for **both player and NPC** damage — no call site of `sub_11D0E00` was
  identified at all in this pass.

**Verdict: not yet a usable sync primitive — "promising, unproven".** Per the project rule
(*no shipping on unverified assumptions*), the mod must keep using the proven path
(hull HP `+0xD0`/`+0xB4` write at `0x1220C30` + naval-list presence from §3) until the
following are settled. Do **not** wire `ShipDamageEvent` into the netcode on the strength of
this document.

## 8. UNPROVEN — exactly what is missing and what would settle it

| # | Open question | How to settle it |
|---|---|---|
| 1 | Body of `sub_1285DF0` (entry destructor) and `sub_106A020`/`sub_418A80` (grow/alloc). | Decompile at 0x1066950's siblings; already-fixed VAs, one IDA session. |
| 2 | Does the `GcLShip` **entity** get freed after `sub_12353B0`'s tail call `sub_A014A0(v2, dword_2ABE910, 0)`? | Breakpoint on `sub_A014A0` and on the entity destructor; run a live broadside kill; watch whether the entity VA is later reused/zeroed. Nothing in the decompile answers this. |
| 3 | Is `v2+0x570` (`*(ship+0x570)`) *always* the naval manager, or only on this teardown record's path? | Cross-check `sub_1096740`'s `a1` provenance at its own call sites (`sub_13C1040` naval branch → `sub_1096740`). That gives the canonical way to obtain the manager from a ship. |
| 4 | Meaning of the `(*(h+8) >> 31)` liveness mask on handle control blocks. | Read a live `h` (both alive and dead) from the mod's own probe and compare. |
| 5 | Who fills `ShipDamageEvent` fields, and their meaning. | Live breakpoint after `call sub_418A80` inside `0x11D0E00` (e.g. at `0x11D0E74`), fire one broadside, dump 0x160 bytes; correlate with the known damage value (`0x1220C30` writes `+0xD0`). |
| 6 | Who drains the queue (`0x2AC1FBC`..`0x2AC1FC2`). | `find_bytes` for the absolute operand `C2 1F C1 2A` / `C0 1F C1 2A` and inspect readers; or breakpoint on the count word. |
| 7 | Is `ShipDamageEvent` raised for NPC-on-NPC and player-on-NPC, or only player-involved? | Once (6) is known, log every element for one AI-vs-AI fight in the sandbox. |
| 8 | The second vtable writer `0x11EA7CA` (a second ctor for the same type?). | Disassemble 0x11EA700..0x11EA800. |
| 9 | Field `+0x156` is never initialised by the ctor. | Read the write sites (search for `+156h` in the type's other methods). |

Note on my own process: I read `+0x3E8`-family writers by grepping the decompiled tree for
`+ 1000` / `+ 1006` (IDA prints these decimal), not hex — a grep for `0x3E8` in the tree
returns nothing. That is a trap worth recording.
