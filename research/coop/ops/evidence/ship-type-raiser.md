# The naval-event raiser — where `shipType`/`aiType` enter the payload

Status: **raiser identified and quoted; its caller traced; the `shipType` load located as an int
field at `+0x3C8` on a live object — but that object's class identity and its reachability from a
ship entity are UNPROVEN.**
Read-only static RE on the pinned tree `C:\Users\Administrator\ac4-decomp\<VA>.c`.
Nothing was executed in the game. Every claim below is a decompiler transcription tagged with its VA.

Reads first (nothing here re-derives them): `ops/evidence/ship-class-index.md`,
`ops/evidence/ship-spawn-path.md`.

---

## 1. `sub_10A20E0` does **not** raise the event

`C:\Users\Administrator\ac4-decomp\10A20E0.c` (271 lines, `// 0x10A20E0  sub_10A20E0  size=1446`)
is pure **registration**, as the prior notes said. The whole event part of the body is:

```c
    v8 = (int *)dword_4DD2FE0;
    v9 = sub_1082700(this, sub_109B7A0);
    sub_9CBA90(v8, "NAVAL_STOP", v9);
    v10 = (int *)dword_4DD2FE0;
    v11 = sub_106A9C0(this, sub_1051F00);
    sub_9CBA90(v10, "NAVAL_SHOOT", v11);
    v12 = (int *)dword_4DD2FE0;
    v13 = sub_106AA30(this, sub_1070CA0);
    sub_9CBA90(v12, "NAVAL_SINK", v13);
    v14 = (int *)dword_4DD2FE0;
    v15 = sub_106AAA0(this, sub_1097D10);
    sub_9CBA90(v14, "NAVAL_CONFLICT", v15);
    v16 = (int *)dword_4DD2FE0;
    v17 = sub_106AB10(this, sub_1051D20);
    sub_9CBA90(v16, "NAVAL_COLLISION", v17);
    v18 = (int *)dword_4DD2FE0;
    v19 = sub_106AB80(this, sub_105B5D0);
    sub_9CBA90(v18, "PLAYER_CARGO", v19);
    v20 = (int *)dword_4DD2FE0;
    v21 = sub_106AA30(this, sub_1051DF0);
    sub_9CBA90(v20, "SPYGLASS_USED", v21);
```

`sub_9CBA90(dword_4DD2FE0, "<NAME>", handler)` = *register* `handler` under the script-visible
name into the global registry `dword_4DD2FE0`. No payload struct exists in this function — it builds
no `+0 shipType` / `+4 aiType` record anywhere. So the raiser is a different function.

## 2. Search for the raise site — whole tree, string `NAVAL_SINK`

```
grep -r NAVAL_SINK  C:\Users\Administrator\ac4-decomp
  107CD10.c:70   sub_9CD090((_DWORD *)dword_4DD2FE0, "NAVAL_SINK");
  107EC20.c:43   sub_FE8B70(dword_4DD2FE0, "NAVAL_SINK", (int)v14);
  10A20E0.c:100  sub_9CBA90(v12, "NAVAL_SINK", v13);
```

Three sites, three different entry points in the same registry:

| VA | call | meaning |
|---|---|---|
| `0x10A20E0` | `sub_9CBA90(reg, "NAVAL_SINK", handler)` | **register** (handler = `sub_1070CA0`) |
| `0x107CD10` | `sub_9CD090(reg, "NAVAL_SINK")` | fire by name with **no payload argument** (different dispatch overload) |
| `0x107EC20` | `sub_FE8B70(reg, "NAVAL_SINK", (int)v14)` | fire by name **with a payload pointer** — `v14` |

`0x107EC20` is therefore the raiser that feeds the struct `sub_1070CA0` reads.

## 3. The raiser: `sub_107EC20` @ `0x107EC20` (size 202)

Full body, `C:\Users\Administrator\ac4-decomp\107EC20.c`:

```c
// 0x107EC20  sub_107EC20  size=202
char *__userpurge sub_107EC20@<eax>(
        char *a1@<ebp>,
        int a2, int a3, char a4, __int64 *a5, char a6, int a7, char a8, int a9, char **a10)
{
  char *v10; // eax
  char *result; // eax
  char *v12; // esi
  int v13; // eax
  _DWORD v14[2];   // [esp-30h] [ebp-3Ch] BYREF
  char v15;        // [esp-28h] [ebp-34h]
  __int64 v16;     // [esp-20h] [ebp-2Ch]
  __int64 v17;     // [esp-18h] [ebp-24h]
  char v18;        // [esp-10h] [ebp-1Ch]
  int v19;         // [esp-Ch] [ebp-18h]
  char v20;        // [esp-8h] [ebp-14h]
  char *v21[4];    // [esp-4h] [ebp-10h] BYREF
  char *retaddr;   // [esp+Ch] [ebp+0h]

  v21[1] = a1;
  v21[2] = retaddr;
  v14[0] = a2;          /*0x107EC2C*/
  v16 = *a5;            /*0x107EC31*/
  v18 = a6;             /*0x107EC35*/
  v19 = a7;             /*0x107EC38*/
  v10 = *a10;           /*0x107EC3B*/
  v15 = a4;             /*0x107EC3E*/
  v14[1] = a3;          /*0x107EC41*/
  v17 = a5[1];          /*0x107EC44*/
  v20 = a8;             /*0x107EC47*/
  v21[0] = nullptr;
  if ( !v10 )
    v10 = (char *)byte_1E3E570;
  sub_407A00(v21, v10);
  sub_FE8B70(dword_4DD2FE0, "NAVAL_SINK", (int)v14);   /*0x107EC5?  the dispatch*/
  if ( *(_BYTE *)(dword_4E07F84 + 36) )
    sub_18EA0B0(a3);
  result = v21[0];
  v12 = v21[0];
  if ( v21[0] )
  {
    v13 = sub_80AC30(dword_2AC40F4, (unsigned int)v21[0]);
    return (char *)(*(int (__thiscall **)(_DWORD, char *, int))(**(_DWORD **)dword_2AC40F0 + 20))(
                     *(_DWORD *)dword_2AC40F0, v12, v13);
  }
  return result;
}
```

### 3.1 The stack frame *is* the payload — offsets proven from the declarations

The `[ebp±x]` comments in the decompiler header give the exact adjacency, so the payload layout
recovered from `sub_1070CA0` can be matched slot by slot. Base `v14` = `ebp-0x3C`:

| payload off | declared object | ebp | evidence | handler reads (proven) |
|---|---|---|---|---|
| `+0x00` | `v14[0]` (`_DWORD`) | -0x3C | `v14[0] = a2` | `*(_DWORD *)a4` → `sub_1045CD0` = shipType |
| `+0x04` | `v14[1]` (`_DWORD`) | -0x38 | `v14[1] = a3` | `*(_DWORD *)(a4+4)` → `sub_1045BC0` = aiType |
| `+0x08` | `v15` (`char`) | -0x34 | `v15 = a4` | `*(_BYTE *)(a4+8)` = isAlly |
| `+0x0C` | *padding* | -0x30 | 8-byte alignment of `__int64` | not read |
| `+0x10` | `v16` lo (`__int64`) | -0x2C | `v16 = *a5` | `*(float *)(a4+16)` = X |
| `+0x14` | `v16` hi | -0x28 | (same 8 bytes) | `*(float *)(a4+20)` = Y |
| `+0x18` | `v17` lo (`__int64`) | -0x24 | `v17 = a5[1]` | `*(float *)(a4+24)` = Z |
| `+0x1C` | `v17` hi | -0x20 | (same 8 bytes) | not read |
| `+0x20` | `v18` (`char`) | -0x1C | `v18 = a6` | `*(_BYTE *)(a4+32)` = weakpoint |
| `+0x24` | `v19` (`int`) | -0x18 | `v19 = a7` | `*(_DWORD *)(a4+36)` = faction ptr |
| `+0x28` | `v20` (`char`) | -0x14 | `v20 = a8` | `*(_BYTE *)(a4+40)` = boarding flag |
| `+0x2C` | `v21` (`char *[4]`) | -0x10 | `sub_407A00(v21, v10)` | `a4+44` = board action name |

Every slot matches the layout already recovered from the handler — including the two unreferenced
holes at `+0x0C` and `+0x1C`. **This is the raiser; the layout claim is now closed from both ends.**

Dispatch call and its argument, quoted:

```c
sub_FE8B70(dword_4DD2FE0, "NAVAL_SINK", (int)v14);   /* 0x107EC20 body */
```

`v14` is the `BYREF` local whose address *is* the payload the registered handler `sub_1070CA0`
receives as `a4`. `sub_FE8B70(registry, name, payload)` is the "fire named event with payload"
counterpart of the registration `sub_9CBA90`.

Parameter `a9` is present in the signature but is **never stored** into the payload — no claim.

## 4. Where `shipType` / `aiType` actually come from

They are **not** read from any ship object inside the raiser. They are **caller-supplied arguments**:

```c
  v14[0] = a2;      // payload +0x00  shipType   <- argument a2
  v14[1] = a3;      // payload +0x04  aiType     <- argument a3
```

`sub_107EC20`'s 10-argument signature (`int a2, int a3, char a4, __int64 *a5, char a6, int a7,
char a8, int a9, char **a10`) is a fat **wrapper / script-style API** ("sink this ship"), not an
event raised from ship logic. Consequences:

* The value domain of `a2`/`a3` is whatever the caller passes; the raiser imposes no constraint.
  It cannot be shown here that `a2 ∈ 1..16`.
* `a5` is a pointer to two `__int64`s read as four floats (XYZ at payload `+0x10..+0x1F`) —
  consistent with a position/vector argument.
* `a7` is the faction pointer (`payload+0x24`, handler dereferences `*(v12+8)` for the name).
* `a8` is the boarding flag, `*a10` the board-action name (fallback `byte_1E3E570` when null).

So the next link is **the caller of `0x107EC20`**. Only there can shipType/aiType be seen being
read off a live ship (or being constants handed down by script/archetype).

## 4.1 The callers of `0x107EC20` — exactly two in the tree

```
grep -r "107EC20" C:\Users\Administrator\ac4-decomp
  107EC20.c:1,2   definition
  1235600.c:159   sub_107EC20((char *)v85, SHIDWORD(v76), v17, v77, (__int64 *)v78, (char)v79,
                               v80, v81, v82, (char **)v83);
  12D16F0.c:55    return (int)sub_107EC20((char *)v17, *(_DWORD *)(v4 + 968), v13, v15 == 2,
                               (__int64 *)&v14, 0, v12, 1, 0, a3);
```

`0x12D16F0` is the pattern-matching ship case: it passes a **loaded field** as `a2` and a
**computed AI type** as `a3`.

## 4.2 `sub_12D16F0` @ `0x12D16F0` (size 313) — the ship-side call site

```c
// 0x12D16F0  sub_12D16F0  size=313   (ABRIDGED: unused local declarations and the '...'
//                                    branches are elided; load/call lines are verbatim)
int __userpurge sub_12D16F0@<eax>(int a1@<ecx>, int a2@<ebp>, char **a3)
{
  int v4; // esi
  __m128 v14; // [esp-20h] [ebp-2Ch] BYREF
  int v15; // [esp-8h] [ebp-14h]
  int v16; // [esp-4h] [ebp-10h]

  v17[0] = a2;
  v17[1] = retaddr;
  v4 = *(_DWORD *)(a1 + 12);                      // <- the object everything hangs off
  v5 = *(_DWORD **)(v4 + 212);                    // 0xD4 : validity-masked handle pair
  result = (int)v5[2] >> 31;
  if ( (result & *v5) != 0 && *(_DWORD *)(v4 + 220) )                // 0xDC must be non-null
  {
    v7 = *(_DWORD *)(*(_DWORD *)(*(_DWORD *)(v4 + 32) + 112) + 488);
    result = (*(int (__thiscall **)(int))(*(_DWORD *)v7 + 4))(v7);   // vtbl+4
    if ( result )
    {
      v8 = *(_DWORD *)(*(_DWORD *)(*(_DWORD *)(*(_DWORD *)(a1 + 12) + 32) + 112) + 488);
      result = (*(int (__thiscall **)(int))(*(_DWORD *)v8 + 4))(v8);
      v16 = *(_DWORD *)(result + 2292);           // 0x8F4
    }
    else { v16 = 0; }
    if ( v16 )
    {
      ...
      v12 = (*(int *)(*(_DWORD *)(result + 128) + 8) >> 31) & **(_DWORD **)(result + 128);
      if ( v12 )
        v15 = sub_1906210(*(_DWORD *)(dword_4DE6D48 + 928));
      else
        v15 = 1;
      sub_413460((_DWORD *)((*(int *)(*(_DWORD *)(v4 + 212) + 8) >> 31) & **(_DWORD **)(v4 + 212)), &v14);
      v13 = sub_121F3E0(*(_DWORD **)(v4 + 220));                  /*0x12D17??*/
      return (int)sub_107EC20((char *)v17, *(_DWORD *)(v4 + 968), v13, v15 == 2,
                              (__int64 *)&v14, 0, v12, 1, 0, a3); /*0x12D1803*/
    }
  }
  return result;
}
```

### Mapping to the raiser's parameters

| raiser param | payload slot | expression at `0x12D16F0` | what it is |
|---|---|---|---|
| `a2` (shipType) | `+0x00` | **`*(_DWORD *)(v4 + 968)`** | **plain int field at `+0x3C8` on `v4`** |
| `a3` (aiType) | `+0x04` | **`v13 = sub_121F3E0(*(_DWORD **)(v4 + 220))`** | **AI component at `+0xDC`, converted by `sub_121F3E0`** |
| `a4` (isAlly) | `+0x08` | `v15 == 2` | faction/team id 2 → ally |
| `a5` (XYZ) | `+0x10..` | `&v14` filled by `sub_413460` | position vector |
| `a6` (weakpoint) | `+0x20` | `0` | never set on this path |
| `a7` (faction) | `+0x24` | `v12` | `(mask & **handle)` out of the `+0xD4` pair |
| `a8` (boarding) | `+0x28` | `1` | boards on sink |
| `a9` | — | `0` | unused by the raiser |
| `a10` (name) | `+0x2C` | `a3` | caller's board-action name |

**This is the load the task asked for.** `shipType` is read directly off a live object:

```c
*(_DWORD *)(v4 + 968)        // 0x3C8  -> payload +0x00 -> sub_1045CD0() -> "Brig"/"Jackdaw"/...
```

and `v4 = *(_DWORD *)(a1 + 12)` — i.e. the class field lives on the object stored at `+0x0C` of the
context the game passes in `ecx`. `aiType` is *not* a stored enum here: it is **derived** from the
object at `v4+0xDC` by `sub_121F3E0`.

Note the guard at `0x12D16F0` entry: `*(_DWORD *)(v4 + 220)` must be non-null (otherwise the event
is not raised), which is consistent with `+0xDC` being a live AI/watercraft component.

### 4.2.1 `sub_121F3E0` @ `0x121F3E0` (size 34) — the `aiType` extractor

```c
// 0x121F3E0  sub_121F3E0  size=34
int __thiscall sub_121F3E0(_DWORD *this)
{
  int v2;
  v2 = (*(int *)(*(this + 40) + 8) >> 31) & *(_DWORD *)*(this + 40);   // same masked-handle idiom
  if ( v2 )
    return (*(int (__thiscall **)(int))(*(_DWORD *)v2 + 56))(v2);      // vtbl+56 (0x38) -> int
  else
    return *(this + 39);                                              // +0x9C fallback int
}
```

So `aiType` for the sink event = **virtual call `vtbl+0x38` on the live object behind the masked
handle at `this+0xA0`**, or the raw int at **`this+0x9C`** when that handle is empty. It is not a
stored enum on the ship wrapper itself — the proxy would have to call the same getter.

### 4.3 Corroboration that `+968` holds the **ship class id**

`C:\Users\Administrator\ac4-decomp\1307F00.c`, same object family (class with the `+0xD4` handle pair
and the `+968` word), line 92-112:

```c
  v4 = *(_DWORD **)(dword_4DE6D48 + 2116);
  v73 = v4[301];
  switch ( *(_DWORD *)(a1 + 968) )
  {
    case 2: v6 = v4[302]; goto LABEL_6;      // Schooner
    case 3: v73 = v4[303]; break;            // Brig
    case 4: v73 = v4[304]; break;            // Frigate
    case 6: v6 = v4[305]; LABEL_6: v73 = v6; break;   // Man Of War
    default: break;
  }
```

The switch keys that select per-class resources are exactly `2, 3, 4, 6` — the ship-type enum values
for Schooner / Brig / Frigate / Man of War from `sub_1045CD0`. This is independent, non-event code
reading the same `+968` word as a small class discriminant, in the same class layout.

`+968` also appears as a class-keyed value all over the ship/AI region (`0x12D…`–`0x130…`):
`12D1D60.c:120` (`== 6`), `1302BB0.c:39,42,65,73,83,89,101` (`== 2` / `!= 2`),
`12EF620.c:13`, `12F8340.c:47`, `1302EA0.c:38`, `1306000.c:34`, `1305DB0.c:106`,
`1307F00.c:94` (switch above), `12EE840.c:125` / `130D580.c:33,39` (fed to `sub_138F020(...)`
as a table index), `12FFA10.c:35,38`.

**Caveat (important, not glossed over):** `+968` is *not* a unique offset across the image —
`13065D0.c:174` stores a **vtable** (`&off_26ACAF4`) there and `128CA10.c:95` walks
`this+968 … this+1024` as an array, i.e. other classes reuse the offset. The "class id" reading only
holds for the ship object family identified above, which is why the owner object matters and the
offset alone must not be used as a signature.

### 4.4 Callers of `sub_12D16F0`

```
grep -r "12D16F0" C:\Users\Administrator\ac4-decomp
  12FEB00.c:181   sub_12D16F0(v1, (int)&savedregs, (char **)(v1 + 16));
  1302B30.c:23    sub_12D16F0(v5, a2, (char **)(v5 + 16));
```

Both pass an object whose `+16` is the board-action name slot, and `sub_12D16F0` then takes
`v4 = *(a1 + 12)` — i.e. the ship handle at `+0x0C` of that context object. The identity of the
`a1`/`v5` object at these two call sites is **not established here**.

## 5. NAVAL_SHOOT side

`sub_1051F00` takes `shipType` in its **argument `a3`** (`sub_1045CD0(a3, a10)`), i.e. the same
shape: a wrapper supplies the int. Its raise site was not traced in this pass (only the
`NAVAL_SINK` string was searched). `0x107CD10` fires `"NAVAL_SINK"` through `sub_9CD090` with **no**
payload pointer — a different dispatch overload whose relationship to `sub_FE8B70` is unread.

## 6. Verdict

**Raiser found: `sub_107EC20` @ `0x107EC20`.** It builds a ~0x30-byte stack payload, stores
`shipType = a2` at `+0` and `aiType = a3` at `+4`, then dispatches
`sub_FE8B70(dword_4DD2FE0, "NAVAL_SINK", (int)v14)`. The stack frame offsets match the layout read
back out of the handler `sub_1070CA0` slot for slot (§3.1), so the payload chain is closed from both
ends.

**Source of `shipType` (the answer the proxy wanted): a plain int field**

```
object v4  (+0x3C8)  ->  raiser a2  ->  payload +0x00  ->  sub_1045CD0  ->  "Brig" / "Jackdaw" / ...
```

loaded at `0x12D16F0`:

```c
return (int)sub_107EC20((char *)v17, *(_DWORD *)(v4 + 968), v13, v15 == 2, ...);
```

with `v4 = *(_DWORD *)(a1 + 12)` (the ship handle at `+0x0C` of the caller's context object).
Independent code in the same class family switches on that same word with the ship-class values
`2/3/4/6` (§4.3), which is what makes it a class id rather than an arbitrary counter.

**Source of `aiType`:** derived, not stored —
`v13 = sub_121F3E0(*(_DWORD **)(v4 + 220))`, i.e. virtual `vtbl+0x38` on the live object behind the
masked handle at `component+0xA0`, falling back to the int at `component+0x9C` (§4.2.1).

**Reachability: partial.**
* The field is read from a **live runtime object** on the sink path, so a runtime class index does
  exist (unlike the dead `0x0268FD10` table). ✔
* But the chain to a specific, stable entity offset for the proxy is **not closed**: the object is
  reached as `*(context + 12)` inside an event-side helper, not as a documented component on the
  ship entity, and the two callers of `0x12D16F0` (`0x12FEB00`, `0x1302B30`) were located but not
  identified as ship/entity objects. `WatercraftAttributes` was **not** proven to hold this field —
  no component descriptor for id 91423769 was read here, so the `+0x3C8` value is *not* attributed
  to it.

## 7. UNPROVEN (do not build on these)

1. **Identity of `v4` / of `a1` in `sub_12D16F0`.** `v4 = *(a1+12)`; `a1` comes from `0x12FEB00`
   and `0x1302B30`, unread. Whether `v4` is the ship entity, a ship wrapper, or a watercraft
   component is **not established**.
2. **Value domain of `+968` at the sink site.** The sibling switch (§4.3) proves it is a small
   class-like enum for values 2/3/4/6, but the sink path was not observed with value 1 or 7..16, and
   `sub_107EC20` does not clamp. So "1..16" is *consistent*, not proven for this site.
3. **Whether `+968` is the same field as `WatercraftAttributes`.** Not proven; no evidence tying the
   `+0x3C8` offset to component id `91423769` was read. Do not assume.
4. **`sub_121F3E0`'s virtual `vtbl+0x38`.** Return value assumed to be the AI-type enum because it
   is fed to `sub_1045BC0`; the callee was not identified, and no case values were read.
5. **`a4 = (v15 == 2)` as the ally flag.** `v15` is `sub_1906210(...)` or the literal `1`; that the
   value `2` means "ally/team 2" is inferred from the handler's "Ally Ship" branch, not proven.
6. **`sub_FE8B70` semantics.** "fire registered handler with payload pointer" is inferred from the
   call sites; body unread.
7. **`sub_9CD090(reg, "NAVAL_SINK")` at `0x107CD10`.** Fires the same event with no payload; its
   relationship to `sub_FE8B70` (early-out? re-fire? different overload?) is unread.
8. **`sub_18EA0B0(a3)`** under the dev flag `*(dword_4E07F84 + 36)` — unread.
9. **`sub_407A00(v21, v10)` / `byte_1E3E570`** — assumed name-object construction and empty-string
   default; unread.
10. **NAVAL_SHOOT raiser** — not located in this pass (only `NAVAL_SINK` was string-searched).
    `sub_1051F00` takes `shipType` as its `a3`, so the same "wrapper supplies the int" shape is
    likely; the call sites are unknown.
11. **`0x1235600:159` (the second `sub_107EC20` caller).** It passes `SHIDWORD(v76)` as `a2` — the
    high dword of a `__int64` local — plus independent coords/faction args. Not read; it does not
    match the "field load" pattern and may be a different sink route (e.g. script-driven).

## 8. Reproduction

```
grep -r "NAVAL_SINK" C:\Users\Administrator\ac4-decomp     # 3 hits (see §2)
read 10A20E0.c        # registration only, no payload built
read 107EC20.c        # the raiser: v14[0]=a2, v14[1]=a3, sub_FE8B70(reg,"NAVAL_SINK",v14)
grep -r "107EC20"     # 2 callers: 1235600.c:159, 12D16F0.c:55
read 12D16F0.c        # (v4+968) -> shipType, sub_121F3E0(v4+220) -> aiType
read 121F3E0.c        # vtbl+0x38 on masked handle at +0xA0, else int at +0x9C
read 1307F00.c 80-124 # switch(*(a1+968)) cases 2/3/4/6 -> per-class table
xrefs_to 0x12D16F0    # NEXT: 12FEB00.c:181, 1302B30.c:23 - identify a1/v4
```


## 8. Reproduction

```
grep -r "NAVAL_SINK" C:\Users\Administrator\ac4-decomp      # 3 hits (see §2)
read 10A20E0.c        # registration only, no payload built
read 107EC20.c        # the raiser: v14[0]=a2, v14[1]=a3, sub_FE8B70(reg,"NAVAL_SINK",v14)
xrefs_to 0x107EC20    # NEXT: callers = the value source
```
