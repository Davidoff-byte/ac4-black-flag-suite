# The `Spawn*Params` blobs — is there a character-spawn API behind them?

**Status:** static RE, one live IDB session (`AC4BFSP.exe.i64`, opened + closed 2026-11-08, imagebase
`0x400000`, PE32/x86). Every quote below is verbatim `ida.disasm` / `ida.decompile` / `ida.get_bytes` /
`ida.find_bytes` / `ida.xrefs_to` output from this pass. Nothing was executed in the game. Follows
`scripted-spawner.md` §8 UNPROVEN 6 (the last open lead) and `enemy-spawn-parity.md`.

**Question:** `SpawnNPCParams` (`0x02A19260`, `0xE4`), `SpawnCharacterParams` (`0x02A191A0`, `0xE4`) and
`SpawnPlayerParams` (`0x02A19200`, `0x100`) are named in `ops/evidence/class-info-map.tsv` as param blobs
"for *some* spawn API". Is there a consumer that turns one of them into a registered character body?

**Headline verdict — the params are *data only*.** They are the same species of object as `SceneSpawner`:
a serializable record whose every code reference is destructor / clone / deserialize. There is **no
constructor in the image for any of the three** (all vtable-install sites are teardown thunks that `jmp`
into one shared free-the-members body), the only allocator call in the family is a **self-clone**
(`sub_A38120(<own class-info global>, …)` → another params blob), and the only "registration" anywhere in
the family is a refcounted add/remove of the params object itself in a global params list. Nothing
constructs, attaches or registers an actor.

---

## 1. The three classes, as registered

From `ops/evidence/class-info-map.tsv` (columns: vtable, class\_info, class\_id, name, …, size):

| class | class\_id | vtable | class\_info | size |
|---|---|---|---|---|
| `SpawnCharacterParams` | 4219467429 | `0x026FD4F0` | `0x02A191A0` | `0xE4` |
| `SpawnPlayerParams` | 1371157825 | `0x026FD580` | `0x02A19200` | `0x100` |
| `SpawnNPCParams` | 2496681472 | `0x026FD610` | `0x02A19260` | `0xE4` |

Notes that matter:

* The three vtables are **contiguous**, `0x90` bytes each (`0x026FD4F0 / 0x026FD580 / 0x026FD610`), each
  a 35-slot table terminated by a null dword.
* The three class-info records are contiguous too (`0x02A191A0 / 0x02A19200 / 0x02A19260`), each with the
  object size at `+0x18`:

```
get_bytes 0x02A191A0 0x30 ->
  +00 0x02A19120  +0C 0x026FAEC4  +10 0x423C7BFE  +14 0xFB7FF6A5  +18 0x000000E4
get_bytes 0x02A19200 0x20 ->
  +00 0x02A16658  +0C 0x026FAEB0  +10 0xFB7FF6A5  +14 0x51BA3541  +18 0x00000100
get_bytes 0x02A19260 0x40 ->
  +00 0x00000000  +0C 0x026FAEA0  +10 0xFB7FF6A5  +14 0x94D05600  +18 0x000000E4
```

  (`+0x18` matches the TSV size for all three, so `0xE4`/`0x100` are confirmed independently of the TSV.)

* **Raw dword scan — each class-info pointer occurs exactly once in the whole image**, and all three hits
  are slots of one pointer array:

```
find_bytes "A0 91 A1 02" -> n=1 @ 0x2A16650
find_bytes "00 92 A1 02" -> n=1 @ 0x2A16654
find_bytes "60 92 A1 02" -> n=1 @ 0x2A166A0
```

```
get_bytes 0x02A16630 0x90:
  0x2A16638 -> 0x02A16618
  0x2A1663C -> 0x02A190C0
  0x2A16640 -> 0x02A19120
  0x2A16644 -> 0x02A19140
  0x2A16648 -> 0x02A19160
  0x2A1664C -> 0x02A19180
  0x2A16650 -> 0x02A191A0    // SpawnCharacterParams class-info
  0x2A16654 -> 0x02A19200    // SpawnPlayerParams class-info
```

  `0x2A166A0 -> 0x02A19260` (from the `find_bytes` hit) holds `SpawnNPCParams`. So the class-info of each
  params class **is** code-reachable as a plain global — unlike `CharacterActor` (`find_bytes "F8 44 75 00"`
  → `n=0`, still zero in `scripted-spawner.md` §3.3). The clone stubs below are what read them.

---

## 2. The vtable, read out

`get_bytes 0x026FD4F0 0x1B0` — `SpawnCharacterParams`, 36 dwords:

| slot | VA | what it is |
|---|---|---|
| 0 | `0x0189DED0` | **destructor** thunk (§3) |
| 1 | `0x01243A70` | engine stub (same address as `SceneSpawner` slot 4) |
| 2 | `0x0188E8A0` | **deserialize** — reads the blob from a stream (§4) |
| 3 | `0x01898B20` | **clone** — `sub_A38120(off_2A16650, a2)` (§5) |
| 4 | `0x01243A70` | stub |
| 5 | `0x01877940` | not read |
| 6 | `0x006C7780` | same address as `SceneSpawner` slot 6 |
| 7 | `0x01882570` | not read |
| 8 | `0x00422EA0` | not read |
| 9–12 | `0x01426100` ×3, `0x0045B5D0` | not read |
| 13–18 | `0x01243A70` ×6 | stub |
| 19–20 | `0x00422EB0`, `0x0045B5A0` | not read |
| 21–35 | `0x018A18D0, 0x018A19D0, 0x0188E9C0, 0x0047B620, 0x017591A0, 0x0169EB60, 0x0169EB60, 0x0046D6C0, 0x017591A0, 0x00422EB0, 0x01898E20, 0x0189FDE0, 0x00465820, 0x0047E0A0, 0x00000000` | not read |

`SpawnPlayerParams` (`0x026FD580`) is slot-for-slot the same shape with per-class substitutions
(slot 2 = `0x0188EA80`, slot 3 = `0x01898EF0`, …) and also ends in a null dword.
`SpawnNPCParams` (`0x026FD610`) likewise, **except** two slots that are unique to it: `0x018A0460` and
`0x018A03A0` (§6).

**Structural reading.** Slot 1 = `0x01243A70` and slot 6 = `0x006C7780` are literally the same function
addresses that `scripted-spawner.md` §2 lists in `SceneSpawner`'s table, and slot 0/2/3 carry the same
dtor / deserialize / clone roles. These params classes sit in the **same record hierarchy** as the
spawner record, and — like it — the only allocator call in the table is the clone, which allocates
*itself*.

---

## 3. All vtable-install sites are destructors, and they share one teardown body

`xrefs_to` on each vtable returns only install sites in the `0x1898xxx` block:

```
0x026FD610 (SpawnNPCParams)     : 0x1898FC0, 0x189E018, 0x189E036 (in sub_189E030), 0x18A038E
0x026FD4F0 (SpawnCharacterPrms) : 0x1898C31, 0x189DE60
0x026FD580 (SpawnPlayerParams)  : 0x189DFAE, 0x189DFDC (in sub_189DFD0), 0x189FE14
```

The `0x1898C31` and `0x1898FC0` hits disassemble as follows:

```
0x1898FC0:  mov dword ptr [ecx], offset off_26FD610
0x1898FC6:  jmp sub_1898C20
```

```
0x1898C20  push ebp
0x1898C21  mov ebp, esp
0x1898C23  push ecx
0x1898C24  push ebx
0x1898C25  push esi
0x1898C26  push edi
0x1898C27  mov edi, ecx
0x1898C29  push 1
0x1898C2B  lea ecx, [edi+98h]
0x1898C31  mov dword ptr [edi], offset off_26FD4F0      <- the 2nd install, inside the shared body
0x1898C37  call sub_A385C0
0x1898C3C  mov eax, [edi+0E0h]
0x1898C42  shr eax, 0Eh
0x1898C45  not al
0x1898C47  test al, 1
0x1898C49  jz short loc_1898C68
0x1898C4B  movzx ecx, word ptr [edi+0E2h]
0x1898C52  mov eax, [edi+0DCh]
0x1898C58  lea edx, [eax+ecx*4]
0x1898C5B  push edx
0x1898C5C  push eax
0x1898C5D  lea ecx, [edi+0DCh]
0x1898C63  call sub_42EAB0                             <- free array at +0xDC
0x1898C68  mov eax, [edi+0E0h]
0x1898C6E  shr eax, 0Fh
0x1898C71  not al
0x1898C73  test al, 1
0x1898C75  jz short loc_1898C9E
0x1898C77  mov esi, [edi+0DCh]
0x1898C7D  test esi, esi
0x1898C7F  jz short loc_1898C9E
0x1898C81  mov ecx, dword_2AC40F4
0x1898C87  push esi
0x1898C88  call sub_80AC30
0x1898C8D  mov ecx, dword_2AC40F0
0x1898C93  mov ecx, [ecx]
0x1898C95  mov edx, [ecx]
0x1898C97  push eax
0x1898C98  mov eax, [edx+14h]
0x1898C9B  push esi
0x1898C9C  call eax                                   <- dword_2AC40F0->vtable[5] deallocator
```

and the same body repeats for the arrays at `+0xD4` (`mov ecx, [edi+0D8h]` … `sub_42EAB0`,
`dword_2AC40F0` vtable`+0x14`), i.e. it is a member-teardown routine: free the owned 4-byte arrays,
release the refcounted member, using the usual ownership bits (bit 14 / bit 15 of the flag dwords at
`+0xD8` / `+0xE0`).

`xrefs_to 0x1898C20` = exactly four, all `jmp` tails from per-class vtable-install thunks:

```
0x1898FC6  (the SpawnCharacterParams thunk above)
0x189DED6  in sub_189DED0   (size 0x21)
0x189DFE9  in sub_189DFD0   (size 0x34)
0x189E03C  in sub_189E030   (size 0x27)
```

**So the discriminator is the same one `scripted-spawner.md` §4 used:** every install site is a
"set own vtable, then `jmp` to a body that frees members" — a destructor, not a constructor. There is
**no constructor body in the image for any `Spawn*Params` class**: objects of this family are built
in-place as members of a larger object (see next paragraph), never by a call.

**Where the `0xE4` size shows up in a real layout:** the five call sites of the `0x1898FC0` thunk are

```
xrefs_to 0x1898FC0 -> 0x1833E27, 0x184777E, 0x1847890, 0x185F6C0, 0x185F6FF
```

and at one of them the object being destroyed is an inline member:

```
0x185F6BA  lea ecx, [esi+0FCh]
0x185F6C0  call sub_1898FC0
0x185F6C5  mov ecx, [esi+0F8h]
0x185F6CB  shr ecx, 0Fh
...
```

`0xFC + 0xE4 = 0x1E0`, and the two instructions immediately before destroy `[esi+0x1E4]` /
`[esi+0x1E0]` — the member ends exactly where the next one starts. A `SpawnCharacterParams` is a
**0xE4-byte sub-object embedded at `+0xFC`** of a `≥0x1E4`-byte owner. That is the shape of a data
member, not of an API argument object.

---

## 4. What the blob contains — the deserializer, quoted

`vtable[2]` = `0x0188E8A0` (22 lines, complete):

```c
// 0x188E8A0
int __thiscall sub_188E8A0(int this, int a2)
{
  sub_462970(a2);
  v8 = *(unsigned __int16 *)(this + 158);
  v4 = sub_40E330(a2, this + 152, off_2A16640[0], 4, 4, *(_DWORD *)dword_4DD5EE0);
  if ( v8 < v4 )
    memset((void *)(*(_DWORD *)(this + 152) + 4 * v8), 0, 4 * (v4 - v8));
  for ( i = 0; i < *(unsigned __int16 *)(this + 158); sub_9FDB00(a2, *(_DWORD *)(this + 152) + 4 * i++, off_2A16640[0]) )
    ;
  if ( (unsigned int)(*(_DWORD *)(a2 + 20) + 9) > *(_DWORD *)(a2 + 24) )
    sub_9F0990(a2);
  sub_9F55C0(a2, 1080068516, this + 160, off_2A16644[0]);
  sub_40E330(a2, this + 164, off_2A16648[0], 4, 4, *(_DWORD *)dword_4DD5EE0);
  sub_9F09F0(*(_DWORD *)(this + 164), 4, (void *)1, *(unsigned __int16 *)(this + 170), 1);
  v6 = sub_1BA4BA0(this + 172, off_2A1664C);
  return sub_9FBBE0(a2, v6);
}
```

**Field table — `SpawnCharacterParams` (offsets proved by this function + the dtor in §3):**

| offset | width | what reads/writes it | reading |
|---|---|---|---|
| `+0x00` | dword | vtable, written by every install site | record header |
| `+0x98` (152) | ptr | `sub_40E330(stream, this+152, off_2A16640, 4, 4, …)` | array of 4-byte elements |
| `+0x9E` (158) | u16 | `*(u16*)(this+158)` = element count | count for `+0x98` |
| `+0xA0` (160) | sub-object | `sub_9F55C0(a2, 1080068516, this+160, off_2A16644)` | one hashed property/field; literal id `1080068516` (0x4060_89A4) |
| `+0xA4` (164) | ptr | `sub_40E330(stream, this+164, off_2A16648, 4, 4, …)` | second 4-byte array |
| `+0xAA` (170) | u16 | `sub_9F09F0(*(this+164), 4, 1, *(u16*)(this+170), 1)` | count for `+0xA4` |
| `+0xAC` (172) | sub-object | `sub_1BA4BA0(this+172, off_2A1664C)` then `sub_9FBBE0` | typed sub-record; held by refcount (see §6) |
| `+0xD4/+0xD8`, `+0xDC/+0xE0` | ptr+flags | freed by the shared dtor (`sub_42EAB0`, `dword_2AC40F0` vtable`+0x14`) | two further owned 4-byte arrays with `…+0xE2`/`…+0xDA` u16 counts |

What is **not** in the blob: no name/archetype string member, no faction string member, no transform and
no world/owner pointer appear in the deserializer. The four members are: two arrays of 4-byte ids, one
hashed property slot, and one refcounted typed sub-object. Whether any of the 4-byte id arrays denotes an
*archetype* is **UNPROVEN** — the element type descriptors `off_2A16640` / `off_2A16644` / `off_2A16648` /
`off_2A1664C` (values `0x02A19120 / 0x02A19140 / 0x02A19160 / 0x02A19180`) were not resolved to type
names. That is the one gap in this note that would matter if someone wanted to call the "API" anyway
(UNPROVEN 2).

---

## 5. Clone — allocates *itself*, copies *itself*

`vtable[3]` of `SpawnCharacterParams` = `0x01898B20` (26 lines, complete):

```c
// 0x1898B20
int __thiscall sub_1898B20(int this, int a2, int a3)
{
  v4 = sub_A38120(off_2A16650[0], a2);
  sub_45E230(v4, a3);
  sub_A385C0(v4 + 152, 1);
  sub_F9FFB0(v4 + 152, *(unsigned __int16 *)(this + 158));
  sub_A27550(*(_DWORD *)(v4 + 152), *(_DWORD *)(this + 152), a3, *(unsigned __int16 *)(this + 158));
  sub_A2B760(v4 + 160, this + 160, 0);
  v10 = *(unsigned __int16 *)(this + 170);
  sub_A09AB0(v4 + 164, v10, 4, *(_DWORD *)dword_4DD5EE0, 0);
  *(_WORD *)(v4 + 170) = v10;
  v5 = *(_DWORD **)(v4 + 164);
  v6 = *(_DWORD **)(this + 164);
  for ( i = &v5[*(unsigned __int16 *)(this + 170)]; v5 != i; ++v6 )
    *v5++ = *v6;
  v8 = sub_1BA4BA0();
  sub_A275A0(v8, v4 + 172, this + 172, a3);
  return v4;
}
```

`off_2A16650[0]` is the global at `0x2A16650`, whose value is `0x02A191A0` = **`SpawnCharacterParams`'s own
class-info** (§1). So this is `Clone` in the exact shape already proven twice in this project
(`ShipArchetypeBase::Clone`, `SceneSpawner` slot 3): allocate the *same* class, copy the fields. No class
id, no archetype, no transform, no faction, no owner.

`SpawnNPCParams`'s clone (`0x01898F90`, 0x30 bytes, complete) simply does the allocate itself and reuses
the same copy body:

```c
// 0x1898F90   (vtable[3] of SpawnNPCParams)
int __thiscall sub_1898F90(void *this, int a2, int a3)
{
  v4 = sub_A38120(off_2A166A0, a2);        // 0x2A166A0 -> 0x02A19260 (SpawnNPCParams class-info)
  sub_1898B20((int)this, v4, a3);          // copy fields; a2 != 0 so sub_A38120 returns without allocating
  return v4;
}
```

`a2 != 0` makes `sub_A38120` skip its `if ( !a2 )` branch (`enemy-spawn-parity.md` §1), so the shared copy
routine is re-used for a different class. This is the **only** allocator call in the whole family, and its
class argument is the params class itself.

---

## 6. The two NPC-only slots do refcounted list bookkeeping, not spawning

`0x018A0460` (31 lines, complete):

```c
// 0x18A0460
int __thiscall sub_18A0460(_DWORD *this)
{
  (*(void (__thiscall **)(_DWORD *, _DWORD))(*this + 64))(this, 0);
  v2 = *(this + 43);                                          // this + 0xAC  (the typed sub-object)
  _InterlockedExchangeAdd((volatile signed __int32 *)(v2 + 4), 1u);
  v3 = *(_DWORD **)(dword_4DEEDDC + 572);
  v4 = &v3[*(unsigned __int16 *)(dword_4DEEDDC + 578)];
  v5 = v4;
  if ( *(_DWORD *)v2 && v3 != v4 )
  {
    while ( !*v3 || v2 != *(_DWORD *)(*v3 + 64) )
      if ( ++v3 == v4 ) goto LABEL_8;
    v5 = v3;
  }
LABEL_8:
  if ( v5 != v4 && *v5 )
    sub_469D10(this);
  result = v2 + 4;
  if ( !_InterlockedDecrement((volatile signed __int32 *)(v2 + 4)) && (*(_DWORD *)(v2 + 8) & 0xFFFFFF) == 0 )
    return sub_A094D0(&unk_4DD5FA0, v2);
  return result;
}
```

`0x018A03A0` (33 lines, complete) is the mirror image: same refcount pair, same
`dword_4DEEDDC + 0x23C / + 0x242` array walk keyed on `*(_DWORD *)(*v2 + 64)`, then
`(*(…)(*(_DWORD *)*v4 + 76))(*v4)` and `sub_189DF00(this, *(this+5)); sub_46D6F0(this);`.

Reading: the only "registration" that exists in this family is a **refcounted entry in a global list at
`dword_4DEEDDC + 0x23C`** keyed by the params object's sub-object identity. It is params bookkeeping. No
handle, no entity id, no AI component, no faction, no streaming cell.

---

## 7. Where a consumer would have to be, and why it cannot be one

A consumer that turned one of these blobs into a guard would, per `enemy-spawn-parity.md` §3, have to
(i) allocate a character body and (ii) register it. Both fail structurally:

1. **No character class-info pointer exists anywhere in the image.** Re-verified this pass in the same
   session that holds the params globals: `find_bytes "F8 44 75 00"` → `n=0` (no stored VA for
   `CharacterActor`'s class-info `0x027544F8`). `sub_A38120` can only construct from such a pointer. So no
   code path — consumer or otherwise — is able to instantiate a character body from a stored descriptor.
   (The params classes are the exception that proves the rule: they have globals *because* something
   clones them, and cloning only ever produces another params blob.)
2. **The params family itself never calls an allocator except its own clone** (§5), never calls a
   registration/handle/attach function, and its per-class extra behaviour is list bookkeeping (§6).
3. **The blobs are embedded members**, not stack arguments (§3): built in place by their owner's
   initialiser, destroyed in place by their owner's destructor. An "API" whose argument is a member of a
   record is not being called — the record is being streamed.

**Therefore: params are data only. This route is closed**, and it closes it the same way as
`SceneSpawner`: by structural evidence (dtor/clone/deserialize only, self-clone allocation, class-info
reachable only via the clone global), not by "we could not find the function".

---

## 8. The two follow-ups named in `scripted-spawner.md` §8

### 8.1 The function containing ctor-install `0x160CA3C` — `sub_160CA30` (SceneSpawner ctor)

It is a real constructor (the `0x160C9xx` body before it is the destructor, ending `jmp sub_70E5B0`):

```
0x160CA30  push ebx
0x160CA31  push esi
0x160CA32  mov esi, ecx
0x160CA34  call sub_5D1270            <- base ctor
0x160CA39  lea ecx, [esi+68h]
0x160CA3C  mov dword ptr [esi], offset off_26DADE8
0x160CA42  mov dword ptr [esi+8], offset off_26DAD88
0x160CA49  mov dword ptr [esi+30h], offset off_26DAD64
0x160CA50  call sub_501D70
0x160CA55  xor ebx, ebx
0x160CA57  push ebx
0x160CA58  lea ecx, [esi+0D0h]
0x160CA5E  mov dword ptr [esi+0CCh], offset dword_4DD5F8C
0x160CA68  call sub_A062A0
0x160CA6D  lea ecx, [esi+0E8h]
0x160CA73  mov [esi+0D8h], ebx
0x160CA79  mov [esi+0DCh], bl
0x160CA7F  call sub_78C550
0x160CA84  mov [esi+0FCh], ebx
0x160CA8A  mov dword ptr [esi+0F8h], offset off_26DA828
0x160CA94  xor eax, eax
0x160CA96  mov [esi+100h], eax
0x160CA9C  xor ecx, ecx
0x160CA9E  mov [esi+104h], ecx
0x160CAA4  mov [esi+0C8h], ebx
0x160CAAA  mov [esi+0E0h], ebx
0x160CAB0  mov [esi+0E4h], bl
0x160CAB6  mov [esi+0DCh], bl
0x160CABC  mov dword ptr [esi+0D8h], 2
0x160CAC6  mov eax, esi
0x160CAC8  pop esi
0x160CAC9  pop ebx
0x160CACA  retn
```

**Answer: no.** It initialises itself in place: three vtables, a container at `+0xD0`, a member at `+0xE8`,
scalars at `+0xC8…+0xE4`, and a vtable member at `+0xF8`. It takes `this` only (no parameters at all), it
calls **no allocator**, **no** world/population/streaming function and **no** handle API. A `SceneSpawner`
record is news, not a body — exactly as `scripted-spawner.md` §5 predicted.

### 8.2 `CharacterActor` ctor around `0x4BECB0` (install `0x4BEE8D`)

```c
// 0x4BECB0   size=7 lines, complete
void *__thiscall sub_4BECB0(void *this, char a2)
{
  sub_4BAE80();
  if ( (a2 & 1) != 0 )
    operator delete(this);
  return this;
}
```

**Answer: no.** `if (a2 & 1) operator delete(this)` is the deleting-destructor idiom (the same test
`scripted-spawner.md` §4 used to disqualify the four "ctors"). `0x4BEE8D` is therefore a *destructor*
install site, not a constructor: the function frees/tears down and allocates nothing and registers
nothing. The real `CharacterActor` constructor remains unlocated (carried forward as UNPROVEN 3).

---

## 9. Verdict — **params are data only** (this route is closed)

For all three classes:

| DO item | answer |
|---|---|
| Are there constructors to read? | **No.** Every vtable-install site is a "set own vtable, `jmp` to `sub_1898C20`" thunk, and `sub_1898C20` is the shared member-teardown body (§3). No constructor body exists in the image. |
| Field list | Two 4-byte-id arrays (`+0x98`/`+0x9E`, `+0xA4`/`+0xAA`), one hashed property (`+0xA0`), one refcounted typed sub-record (`+0xAC`), two further owned arrays (`+0xD4…+0xE4`), and a vtable (§4). |
| Is the class-info reachable from code? | **Yes** — as clone globals `0x2A16650` / `0x2A16654` / `0x2A166A0` (§1–§2). Reachable, but only the clone reads them. |
| Does anything consume the blob into an entity? | **Nothing found.** The only allocator call in the family is the self-clone (§5); the only registration is a refcounted params-list entry (§6); no field is read outside the deserializer/clone/dtor; and no code anywhere holds a character class-info pointer, so no consumer *could* construct a body (§7). |
| Can a mod call it with a params object? | Yes, a mod can build one (`sub_A38120(*(void**)0x2A16650, 0)`) and fill it — and it would be **inert**: a 0xE4 record with no reader. |

**This is the last lead, and it is a negative.** Enemy sync has no spawn API to call in this image; the
two remaining candidates are unchanged from `enemy-spawn-parity.md` §5 (duplicate experiment on a found
human, and a handle-map insert), both still low.

---

## 10. UNPROVEN — do not build on these

1. **What consumes the `Spawn*Params` blobs.** The owner class that embeds them at `+0xFC` was not
   identified: all five destruction sites (`0x1833E27, 0x184777E, 0x1847890, 0x185F6C0, 0x185F6FF`) lie in
   code that IDA has not delimited into functions (`lookup_funcs` → "Not a function"), so the enclosing
   class's vtable, and hence its name, is unknown. The claim "no consumer" therefore rests on §7's
   structural argument, not on a body-by-body proof of every reader.
2. **The element types of the id arrays.** `off_2A16640 / 44 / 48 / 4C` (`0x02A19120 / 40 / 60 / 80`) were
   not resolved to type names, so "which field would name the archetype/faction" is unresolved. If a
   consumer is ever found, start here.
3. **Slots not read:** `0x01877940` (Char slot 5), `0x01882570`, `0x00422EA0`, `0x01426100`,
   `0x0045B5D0`, `0x00422EB0`, `0x0045B5A0`, `0x018A18D0`, `0x018A19D0`, `0x0188E9C0`, `0x0047B620`,
   `0x017591A0`, `0x0169EB60`, `0x0046D6C0`, `0x01898E20`, `0x0189FDE0`, `0x00465820`, `0x0047E0A0`, and
   the Player/NPC per-class substitutes. The "no spawn" claim rests on §2's structural comparison,
   §3 (no ctor), §5 (only allocator = self-clone) and §7 (no character class-info in the image), not on a
   body-by-body proof of these slots.
4. **`1080068516` (0x406089A4) at `+0xA0`.** Read as a literal; it looks like a property hash but was not
   matched to a name, so "the blob carries one named property" is not established in the positive sense.
5. **`sub_469D10` and `sub_46D6F0`** (called from the NPC-only slots) were not decompiled; "list
   bookkeeping" is inferred from the surrounding refcount/list-walk code, not from their bodies.
6. **The real `CharacterActor` constructor.** `0x4BECB0` is a destructor (§8.2); where a character body
   is actually constructed is still unknown. `scripted-spawner.md` §8 UNPROVEN 5 stays open.
7. **`dword_4DEEDDC`** is a large global (list at `+0x23C`, count at `+0x242`); the owner of that list was
   not identified, so "the params list" is a description of the access pattern, not a named manager.
8. No live probe; nothing here was executed in the game.

---

## 11. Reproduction

```
idb_open("D:\\SteamLibrary\\steamapps\\common\\Assassin's Creed IV Black Flag\\AC4BFSP.exe.i64")
xrefs_to   0x026FD610 0x026FD4F0 0x026FD580   # all install sites in 0x1898xxx..0x18A0xxx
get_bytes  0x026FD4F0 0x1B0                  # three contiguous 0x90-byte vtables
get_bytes  0x02A191A0 0x30 ; 0x02A19200 0x20 ; 0x02A19260 0x40
find_bytes "A0 91 A1 02" "00 92 A1 02" "60 92 A1 02"   # n=1 each @0x2A16650/54/A0
get_bytes  0x02A16630 0x90                   # class-info pointer array
disasm     0x1898FC0                         # "mov [ecx], off_26FD610 ; jmp sub_1898C20"
disasm     0x1898C20 70                      # shared teardown: frees +0xD4/+0xDC arrays, refcount release
xrefs_to   0x1898C20                         # 4 tails: 0x1898FC6, 0x189DED6, 0x189DFE9, 0x189E03C
decompile  0x188E8A0                         # vtable[2] deserialize -> field layout
decompile  0x1898B20                         # vtable[3] clone -> sub_A38120(off_2A16650, a2)
decompile  0x1898F90                         # NPC clone -> sub_A38120(off_2A166A0, a2) + shared copy
decompile  0x18A0460 ; 0x18A03A0             # NPC-only slots: refcount + dword_4DEEDDC+0x23C list walk
xrefs_to   0x1898FC0                         # 5 sites, all in undefined code 0x1833E27..0x185F6FF
disasm     0x185F680 28                      # embedded member: "lea ecx,[esi+0FCh] ; call sub_1898FC0"
disasm     0x160CA30 45                      # SceneSpawner ctor: no alloc, no registration
decompile  0x4BECB0                          # CharacterActor deleting-destructor, not a ctor
idb_close
```
