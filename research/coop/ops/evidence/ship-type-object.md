# shipType (0x3C8): which object carries it, and can the mod reach it?

Static job. Sources: decomp tree `C:\Users\Administrator\ac4-decomp\<VA>.c` (Ghidra/IDA C) plus
IDA Pro 9.3 via idalib (`AC4BFSP.exe.i64`, session used for xref/byte reads; no live process).

Golden thread: `0x12D16F0` → `sub_107EC20` (the raiser). This document answers **who `v4` is**.

---

## 1. The read site — `0x12D16F0`

```c
// 0x12D16F0  sub_12D16F0  (a1@<ecx>, a2@<ebp>, a3 = char**)
  v4 = *(_DWORD *)(a1 + 12);                                    // 0x12D16F0+?  <- THE receiver
  v5 = *(_DWORD **)(v4 + 212);
  result = (int)v5[2] >> 31;
  if ( (result & *v5) != 0 && *(_DWORD *)(v4 + 220) )
  {
      ...
      v13 = sub_121F3E0(*(_DWORD **)(v4 + 220));
      return (int)sub_107EC20((char *)v17, *(_DWORD *)(v4 + 968), v13, v15 == 2, ...);
  }                                                                     // (12D16F0.c:37,55,56)
```

So the `+0x3C8` read is exactly `*(_DWORD *)(*(a1+0x0C) + 0x3C8)`, guarded by
"`(*(S+0xD4))[2] >> 31 & (*(S+0xD4))[0]` non-zero" **and** "`S+0xDC != 0`".
`v4` is a member of `a1` at **+0x0C**.

## 2. What `a1` is at both call sites — one and the same class, call it **E**

**Caller A — `0x12FEB00`** (`this` = E, size 939):

```c
  v1 = (int)this;
  v2 = *(this + 3);                                  // 0x12FEB00+?  <=> *(E+0x0C) == S
  ...
  v29 = *(const char **)(v1 + 16);                   // E+0x10 : state / event name
  if ( !strcmp(*(const char **)(v1 + 16), "Free") )  { sub_12F6820((_DWORD *)v1); goto LABEL_55; }
  if ( !strcmp(v29, "Seize") )                       { sub_12FEA00((_DWORD *)v1); goto LABEL_55; }
  if ( sub_56A210((const char **)(v1 + 16), "Sink") ) sub_12F66E0((_DWORD *)v1);
LABEL_55:
  sub_12D16F0(v1, (int)&savedregs, (char **)(v1 + 16));   // (12FEB00.c:54,157,159,163,167,170)
```

It also writes through S: `*(_BYTE *)(v2 + 952) = 1;` (:151) and reads `*(_WORD *)(v2 + 386)` (:117).

**Caller B — `0x1302B30`** (size 100, a virtual method — see §5):

```c
  result = *(_DWORD *)(a1 + 12);                 // S of the outer object
  v4 = *(_DWORD *)(*(_DWORD *)(*(_DWORD *)(a1 + 8) + 8) + 8);
  v5 = *(_DWORD *)(v4 + 8);                      // v5 = the inner state object (same class as E)
  ...
      v7 = *(_DWORD *)(v5 + 12);                 // inner S
      sub_12EE300(v6, 1);
      *(_BYTE *)(v7 + 952) = 1;                  // same S+952 flag as 12FEB00
      sub_12D16F0(v5, a2, (char **)(v5 + 16));   // v5 as a1, (v5+0x10) as a3
      ... else return sub_12FEB00(v6);           // (1302B30.c:13,15,22,23,24)
```

Both callers hand `0x12D16F0`/`0x12FEB00` an object with **+0x0C = receiver** and **+0x10 = a
`const char*` name**, and both set `*(receiver+952) = 1` before the call. That is one class, **E**.

**E is not the ship.** It is a per-ship *state object* (state name `"Free"` / `"Seize"` / `"Sink"`),
and it is polymorphic: IDA shows a **data xref to `0x1302B30` at `0x26ABEAC`**, i.e. `0x1302B30` is a
vtable slot of E's class (that vtable block is not in `RE-AC4/symbols/classes.jsonl`, so E's class
name is not available from the current symbol dump).

`S = *(E+0x0C)` — a separate, non-state object that owns the ship's runtime gameplay state.

## 3. What S is — its field map, from the one function that *fills* it (`0x12FD2E0`)

`0x12FD2E0` is a method of the same E family (`v2 = *(this + 3)` → `*(E+0x0C)`), and it initialises S:

```c
  v2 = *(this + 3);                          // S
  *(_BYTE *)(v2 + 997) = 0;
  v4 = _InterlockedExchange((volatile __int32 *)(v2 + 208), *(a2 + 8));   // S+0xD0  <- entity ref #1
  v6 = _InterlockedExchange((volatile __int32 *)(v2 + 212), *(a2 + 12));  // S+0xD4  <- entity ref #2
  ...
  *(_DWORD *)(v2 + 216) = sub_FB3220(v26, 0);   // S+0xD8
  *(_DWORD *)(v2 + 220) = sub_FB3220(v27, 0);   // S+0xDC   (the pointer 12D16F0 calls sub_121F3E0 on)
  *(_DWORD *)(v2 + 232) = sub_11D94E0(v26, 0);
  *(_DWORD *)(v2 + 236) = sub_11D94E0(v27, 0);
  ...
  v17 = sub_11AA850((*(int *)(*(_DWORD *)(v2 + 212) + 8) >> 31) & **(_DWORD **)(v2 + 212));
  *(_DWORD *)(v2 + 968) = v17;                  // <<<<<< S+0x3C8 = class of entity #2
  v20 = sub_12CACB0((int)&savedregs, (*(v19+2)>>31)&*v19, (*(v18+2)>>31)&*v18);
  *(_DWORD *)(v2 + 224) = v20;                  // S+0xE0
  v23 = sub_12CACB0((int)&savedregs, (*(v22+2)>>31)&*v22, (*(v21+2)>>31)&*v21);
  *(_DWORD *)(v2 + 228) = v23;                  // S+0xE4
                                                                        // (12FD2E0.c:55,57,63,74-88)
```

S's proven fields: `+0xD0`, `+0xD4` intrusive pointers to two scene entities; `+0xD8`, `+0xDC`
objects derived from each; `+0xE0`, `+0xE4` pair ids; `+0xE8`, `+0xEC`; `+0x14C`, `+0x154` (crew
arrays, see §4); `+0x182`, `+0x27B`, `+0x3B8`, `+0x3C5`, `+0x3E5`.
**`S+0x3C8` is not a stored ship property: it is cached there once, computed from entity #2.**

### 3.1 The actual encoder of the class value — `0x11AA850`

```c
int __cdecl sub_11AA850(int a1)
{
  if ( a1 ) {
    if ( (*(_BYTE *)(a1 + 156) & 7) == 3 && (*(_DWORD *)(a1 + 156) & 0x1F8) == 0xE8 ) {
      v1 = (*(_DWORD *)(a1 + 156) >> 9) & 0x3F;    // <<< the class index
      return v1;
    }
  }
  return 0;                                        // (11AA850.c)
}
```

`entity+0x9C` is a **packed field**: bits 0-2 = object tag (`3` = ship-ish), bits 3-8 = subtype
(`0xE8`), **bits 9-14 = ship class index**, 6 bits.

Consequence: the value read at `S+0x3C8` by `0x12D16F0` is byte-identical to
`(*(u32*)(entity2 + 0x9C) >> 9) & 0x3F`.

## 4. Cross-check 1 — `0x1307F00` uses the same S

```c
  v4  = *(_DWORD **)(dword_4DE6D48 + 2116);
  v73 = v4[301];
  switch ( *(_DWORD *)(a1 + 968) ) {        // (1307F00.c:7,12)
    case 2: v6 = v4[302]; goto LABEL_6;
    case 3: v73 = v4[303]; break;
    case 4: v73 = v4[304]; break;
    case 6: v6 = v4[305];
  }
  sub_12DF110((int)a3, 1, *(_DWORD *)(a1 + 224), (int **)(a1 + 332), 1);
  sub_12DF110(a4, 1, *(_DWORD *)(a1 + 228), (int **)(a1 + 340), 0);
  v86 = *(_DWORD *)(a1 + 224) == *(_DWORD *)(a1 + 228);      // (1307F00.c:27-35)
```

`a1` here carries `+0x3C8` **and** `+0xD0/+0xD4` (used as transforms), `+0xE0/+0xE4` (compared),
`+0x14C/+0x154` (crew arrays) — i.e. exactly the field set `0x12FD2E0` writes. The two sites agree:
**the `+0x3C8` carrier is the same class as S in `0x12D16F0`.** (Pointer identity of the two
runtimes is not proven, only the field-set/semantics agreement — see UNPROVEN.)

## 5. Cross-check 2 — an independent site switching on the same value: `0x1A57340`

```c
  switch ( sub_11AA850(v12) ) {                                  // (1A57340.c:39)
    case 2: v4 = v21[41].m128_i32[1]; goto LABEL_8;
    case 3: v22 = v21[41].m128_u32[2]; break;
    case 4: v22 = v21[41].m128_u32[3]; break;
    case 6: v4 = v21[42].m128_i32[0];
  }
```
`v21 = *(dword_4DE6D48 + 2116)` — the same naval settings object as `0x1307F00`, and the **same case
set `{2,3,4,6}`**. So `0x1307F00`'s switch and the encoder agree on what the value means, at a third
independent site.

## 6. Value domain

* Range is **0..63** (`>> 9) & 0x3F`), with **0 = "not a ship / no class"** (`0x11AA850` returns 0
  when the tag check fails).
* Values actually branched on: **2, 3, 4, 6** (`0x1307F00`, `0x1A57340`), **7** (`0x1067B90:15`,
  `0x196F7A0:34`), and **2** as the "no actor" fallback (`0x171F130`: `else return 2;`).
* The switch's case set does **not** match `1..16`; the 6-bit mask and the `7` uses rule that out.
  Only classes 2/3/4/6 get their own settings bucket at `0x1307F00`; everything else (incl. 7 and 0)
  falls to `default:` and keeps `v4[301]`.

## 7. `+0x3C8` is not a class signature — concrete counter-examples

Same offset, different meaning, in the ship module (this is why a "scan for 0x3C8" hook is unsafe):

```c
// 0x1229B30 / 0x11F54C0 / 0x1234CE0:  obj = *(this+12);  +0x3C8 is HALF OF A FLOAT PAIR
  v3 = *(int **)(v2 + 988);
  *(_DWORD *)(v2 + 960) = *v3;
  *(_DWORD *)(v2 + 964) = v3[1];
  *(_DWORD *)(v2 + 968) = *v3;          // 11F54C0.c:16 / 1229B30.c:46
  *(_DWORD *)(v2 + 972) = v3[1];
```
`0x1234CE0` does the same copy 8 times over (`+0x3C0/0x3C8/0x3E4/0x3E8/0x638/0x636C/...` all receive
dwords from `*(obj+0x3DC)`), and `0x13065D0` stores a vtable there (`*(this + 968) = &off_26ACAF4`,
`13065D0.c:174`). Note also that `0x121F3E0` (a real `GcLShip` vtable slot, §8) returns `*(this+0x9C)`
**raw**, while `0x11AA850` decodes `+0x9C` as the packed tag/class word — two different `+0x9C`
encodings on two different classes.

## 8. Why `S+0xDC` is *not* proof that S is a GcLShip

`0x12D16F0` calls `sub_121F3E0(*(S+0xDC))`, and `0x12FEB00` dispatches virtually on the same pointer:

```c
  if ( (*(int (__thiscall **)(_DWORD))(**(_DWORD **)(v2 + 220) + 172))(*(_DWORD *)(v2 + 220)) == 11
       && v10[1] == 67 )                                             // (12FEB00.c:78)
```

`0x121F3E0` **is** `GcLShip` vtable slot 43 (`vt=0x26a34e8 slot=43`, verified against
`RE-AC4/symbols/classes.jsonl`, read back through IDA), and it reads `this+0xA0` / `this+0x9C`:

```c
int __thiscall sub_121F3E0(_DWORD *this) {
  v2 = (*(int *)(*(this + 40) + 8) >> 31) & *(_DWORD *)*(this + 40);
  if ( v2 ) return (*(int (__thiscall **)(int))(*(_DWORD *)v2 + 56))(v2);
  else      return *(this + 39);
}
```
So `S+0xDC` is a **GcLShip-like object** (its slot-43 behaviour matches GcLShip), and the value
`0x12D16F0` passes as `aiType` is *that object's* class — while `S+0x3C8` is entity #2's class from
`0x11AA850`. They are two different reads of two different objects, and `0x12FEB00` compares the
former against `11`. Nothing here says S is a `GcLShip`; S merely *points at* one.

---

## 9. Answer

**No — the mod cannot read `shipType` from a live ship today, by any proven chain.**

The only proven chains are:

```
E (ship state object, vtable block containing 0x26ABEAC -> 0x1302B30)
  └─ +0x0C ─────────────► S  (ship runtime state object)
                            ├─ +0x0D0  intrusive ptr -> entity #1 (scene entity: +0x08 transform node)
                            ├─ +0x0D4  intrusive ptr -> entity #2  ──► (u32@0x09C >> 9) & 0x3F = class
                            ├─ +0x0DC  GcLShip-like object (slot 43 == 0x121F3E0)
                            └─ +0x3C8  cached ship class  ◄── the value 0x12D16F0 feeds the raiser
```

* There is **no proven edge** ship-entity → S, `GcLShip` → S, or naval-list → S.
* `E` is a statechart state object reached only through the state chart (`E+0x08` chain in
  `0x1302B30`), not through any global or ship pointer we have established.
* The mod's tree contains no reference to `shipType`, `+0x3C8` or `GcLShip` outside
  `RE-AC4/symbols/classes.jsonl` — so today it holds neither S nor a proven ship-entity pointer.

### The one read path that *would* work, if a ship entity is in hand

```c
u32 f = *(u32*)(entity + 0x9C);
if ((f & 7) == 3 && (f & 0x1F8) == 0xE8)  shipType = (f >> 9) & 0x3F;   // else not a ship
```
This reproduces byte-for-byte what is stored into `S+0x3C8` at `0x12FD2E0` (`sub_11AA850`).
**Which class owns that packed `+0x9C` field is UNPROVEN** — it is *not* `GcLShip`'s encoding (see
§7/§8), so this is not yet a chain from any pointer the mod has.

---

## UNPROVEN

1. **S's class name.** Its methods (`0x12D16F0`, `0x12FD2E0`, `0x12FEB00`, `0x1307F00`) are not in
   `classes.jsonl`; E's vtable block (`~0x26ABE80-0x26ABEAC`) is unnamed in the dump.
2. **Pointer identity** of "S" across `0x12FD2E0` / `0x12D16F0` / `0x1307F00`. Proven: identical
   `*(x+0x0C)` derivation, identical field set, identical semantics. Not proven: it is literally the
   same allocation in one frame.
3. **The class of the entity at `S+0xD0`/`S+0xD4`.** Field evidence: `+0x08` = transform node
   (`sub_6BC3A0`), `+0x10` = inline transform fallback, `+0x9C` = packed tag/subtype/class. No vtable
   identity was established.
4. **Whether `S+0xDC`'s vtable is exactly `0x26A34E8`.** Proven: its slot 43 is `0x121F3E0` (virtual
   dispatch at `12FEB00.c:78`, and `0x121F3E0` is `GcLShip` slot 43). Not proven: the vtable *base*.
5. **Whether `GcLShip+0x9C` holds the raw class or the packed word.** `0x121F3E0` returns it raw;
   `0x11AA850` masks it. Assumed different because they disagree, but not resolved.
6. **The `0x26ABEAC` vtable's owning class name** (no RTTI found from IDA for that block).
7. **Semantic label of S** (e.g. "capture/boarding state"). The `"Free"`/`"Seize"`/`"Sink"` strings
   and the crew arrays at `+0x14C`/`+0x154` point that way; that is an inference, not a proven name.
8. **Any live read.** Nothing here was validated against a running process.

## Proven, quotable facts (for reuse)

| fact | quote / VA |
|---|---|
| read site | `*(_DWORD *)(v4 + 968)` with `v4 = *(_DWORD *)(a1 + 12)` — `0x12D16F0` |
| `a1` has `+0x0C` = S, `+0x10` = name | `0x12FEB00` (`*(this+3)`, `strcmp(*(v1+16),"Free")`), `0x1302B30` (`*(v5+12)`, `(v5+16)`) |
| `S+0x3C8` is written once, from entity #2 | `*(_DWORD *)(v2 + 968) = sub_11AA850(entity2)` — `0x12FD2E0:86` |
| class = `(u32@0x9C >> 9) & 0x3F`, tag `3`, subtype `0xE8` | `0x11AA850` |
| second user of same offset, same field set | `switch (*(_DWORD *)(a1 + 968))`, cases 2/3/4/6 — `0x1307F00:12` |
| third site, same case set on the encoder | `switch (sub_11AA850(v12))`, cases 2/3/4/6 — `0x1A57340:39` |
| `0x1302B30` is a vtable slot | IDA data xref `0x26ABEAC` |
| `0x121F3E0` = `GcLShip` slot 43 | `classes.jsonl`: `vt=0x26a34e8 slot=43 class=GcLShip` |
| `+0x3C8` is also a float pair elsewhere | `0x11F54C0`, `0x1229B30`, `0x1234CE0` (`*(v2+968) = *(*(v2+988))`) |
| `+0x3C8` also holds a vtable | `0x13065D0:174` `*(this + 968) = &off_26ACAF4` |
