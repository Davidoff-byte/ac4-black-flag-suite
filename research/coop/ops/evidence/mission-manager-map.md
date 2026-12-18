# MissionManager objective state — static map (O1 + O2)

Source: decompiled tree `C:\Users\Administrator\ac4-decomp\<VA>.c` (IDA 9.3 / Hex-Rays output,
names stripped to `sub_`). Every quote below is copied verbatim from that tree, tagged with the VA of
the function it came from. Nothing here is inferred: where a field's *meaning* is not proven by a
quoted accessor, it is listed in **UNPROVEN** at the bottom.

Binary: `AC4BFSP.exe.i64`. The IDB was **not** opened for this pass (all evidence came from the
existing decompiled tree), so there is no session to close.

---

## 1. The accessor `0x61EDC0`

`0x61EDC0` (6 bytes) returns the global itself; the global **is** the object pointer.

```c
// 0x61EDC0  sub_61EDC0  size=6
int sub_61EDC0()
{
  return dword_2AC1E8C;
}
```

Set in the initialiser, cleared in the destructor (no double indirection anywhere):

```c
// 0x632BF0  sub_632BF0  size=140   (::Ai::Mission::MissionManager::Init is the debug string it emits)
  dword_2AC1E8C = (int)this;
  sub_1B1D740(dword_2ABEAE4 + 456, this, sub_628470, 0, 0);
  result = sub_1B1D740(dword_2ABEAE4 + 396, this, sub_628480, 0, 0);
```

```c
// 0x628510  sub_628510  size=96   (teardown)
  *(_DWORD *)(this + 12) = &dword_4DD5F8C;
  dword_2AC1E8C = 0;
```

**Read:** `MissionManager* MM = *(u32*)0x2AC1E8C;` — a null global means "no manager" (this is what
the guard `if ( !sub_623C90(v3) && !*(_BYTE *)(sub_61EDC0() + 46) )` in `0xF9F9D0` relies on).
`sub_61EDC0` does **not** re-check for null; callers either test the result or dereference blindly
inside already-guarded paths.

The "smart pointer" idiom used throughout this class is `(block[2] >> 31) & block[0]` — i.e. validity
bit in the high bit of `block+0x08`, object pointer in `block+0x00`. Quoted in `0x623C90` below.

---

## 2. MissionManager object layout (offsets proven by quoted accesses)

| off | size | what the code does with it | proof |
|---|---|---|---|
| `+0x0C` | u32 | smart-pointer **block** to the *mission instance* currently bound. `block[0]` = instance, `block[2]` bit31 = valid, `block[0x0C]` = u64 object UID | `0x623C90`, `0x6288B0`, `0x62ABE0` |
| `+0x10` | u32* | array of registry entry blocks, **stride 4**, looked up by a u32 key held in `entry[2]` (`*(entry+8)`) | `0x623BF0`, `0x62A930`, `0x628480` |
| `+0x16` | u16 | count for the `+0x10` array | `0x623BF0`, `0x62A930`, `0x628480` |
| `+0x28` | u32 | "primary mission instance" pointer (compared against a mission instance) | `0x6288B0` |
| `+0x2E` | u8 | some filter flag read at entry into every objective enumeration | `0x62AF40`, `0x62D050`, `0xF9F9D0` |
| `+0x108` | u32* | array, **stride 4**, destroyed as a range and count zeroed | `0x62A930` |
| `+0x10C` | u32 | flags for the `+0x108` array (`& 0x4000` = "no element destructors") | `0x62A930` |
| `+0x10E` | u16 | count for the `+0x108` array | `0x62A930` |
| `+0x120` | u32 | smart-pointer block (released on deactivate) | `0x623AE0` |
| `+0x124` | u32 | smart-pointer block, written from the mission instance's `+0x50` | `0x6288B0`, `0x62ABE0` |
| `+0x128` | u32 | smart-pointer block, written from the mission instance's `+0x74` | `0x6288B0`, `0x62ABE0` |
| `+0x12C` | u32 | **active mission instance pointer** (the `a2` of `sub_6288B0`) | `0x6288B0`, `0x62ABE0` |
| `+0x130` | u8 | state flags: bit0=`1`, bit2=`4`, bit3=`8`, bit5=`0x20`, bit6=`0x40` | `0x62AF40`, `0x628470`, `0x628510`, `0x62ABE0` |
| `+0x131` | u8 | transient flags: bit0=`1` (set in `0x630310`), bit1=`2` (set/cleared around an objective transition in `0x62A930`) | `0x630310`, `0x62A930` |

### 2.1 The writer that binds a mission — `0x6288B0`

```c
// 0x6288B0  sub_6288B0  size=208
int __thiscall sub_6288B0(int this, int a2, __int32 *a3, __int32 *a4, char a5)
{
  if ( a5
    || (((*(int *)(*(_DWORD *)(this + 12) + 8) >> 31) & **(_DWORD **)(this + 12)) == 0
      ? (result = 0)
      : (result = sub_67E760()),
        a2 == result || a2 == *(_DWORD *)(this + 40)) )
  {
    v7 = *a3;
    _InterlockedExchangeAdd((volatile signed __int32 *)(*a3 + 4), 1u);
    v8 = _InterlockedExchange((volatile __int32 *)(this + 292), v7);
    ...
    v9 = *a4;
    _InterlockedExchangeAdd((volatile signed __int32 *)(*a4 + 4), 1u);
    v10 = _InterlockedExchange((volatile __int32 *)(this + 296), v9);
    ...
    v11 = *(_BYTE *)(this + 304) ^ (8 * a5);
    *(_DWORD *)(this + 300) = a2;
    *(_BYTE *)(this + 304) ^= v11 & 8;
    return a2;
  }
  return result;
}
```

Decoded: `+292`=0x124, `+296`=0x128, `+300`=0x12C, `+304`=0x130, `*a3`=block at `instance+0x50`,
`*a4`=block at `instance+0x74` (see the caller in §2.2). `a5` is "force", and it also toggles
`+0x130` bit3. **This is the only function that writes the manager's current-mission pointer.**

### 2.2 The mission-activation caller — `0x62ABE0`

```c
// 0x62ABE0  sub_62ABE0  size=463
  v14 = *(_QWORD *)(*(_DWORD *)(this + 12) + 12);
  if ( v14 != sub_9F0B50(v6) )
  {
    v7 = sub_9F0B50(v6);
    sub_628570(this, v7, 0, 0);
    return;
  }
  ...
  v11 = sub_623BF0(this, 1);
  sub_780B70(v11);
  ...
  sub_6288B0(this, (int)v3, v3 + 20, v3 + 29, 1);
```

`v3` is the mission instance being activated; `v3 + 20` / `v3 + 29` are `_DWORD*` arithmetic →
`+0x50` / `+0x74`. `sub_623BF0(this, 1)` is "look up registry entry with key 1" (§3.2), and
`v14 = *(u64*)((MM+0x0C block)+0x0C)` is the UID of the object the manager is currently bound to;
it is compared against `sub_9F0B50(v6)` (the UID of `v6 = *(mission_instance+0x1C)`).

---

## 3. The objective containers

There are **two** distinct objective stores reachable from the manager. They are not the same list;
do not conflate them.

### 3.1 The live objective array — mission instance `+0x20` / count `+0x26`

Accessor chain: `0x623C90` → `0x67E760`.

```c
// 0x623C90  sub_623C90  size=23
int __thiscall sub_623C90(_DWORD *this)
{
  if ( ((*(int *)(*(this + 3) + 8) >> 31) & *(_DWORD *)*(this + 3)) != 0 )
    return sub_67E760();
  else
    return 0;
}
```

`this` is `_DWORD*`, so `this + 3` = `MM + 0x0C`. With `block = *(u32*)(MM+0x0C)`:
`block[0]` = mission instance, `block[2]` = flags; the test is the smart-pointer validity idiom, and
the tail call receives **the instance as `this`** (`ecx = block[0]`; the 23-byte body only loads
`ecx` and jumps).

```c
// 0x67E760  sub_67E760  size=47
int __thiscall sub_67E760(int this)
{
  unsigned int v1; // edx
  int v2; // eax
  int v3; // esi
  int i; // ecx

  v1 = *(unsigned __int16 *)(this + 38);
  v2 = 0;
  if ( !*(_WORD *)(this + 38) )
    return 0;
  v3 = *(_DWORD *)(this + 32);
  for ( i = v3; !*(_BYTE *)(*(_DWORD *)i + 24); i += 4 )
  {
    if ( ++v2 >= v1 )
      return 0;
  }
  return *(_DWORD *)(*(_DWORD *)(v3 + 4 * v2) + 20);
}
```

| mission-instance off | type | meaning (structural, proven) |
|---|---|---|
| `+0x20` | u32* | array of **entry pointers**, stride 4 |
| `+0x26` | u16 | entry count |
| entry `+0x18` | u8 | **active** flag; first non-zero entry wins |
| entry `+0x14` | u32 | **objective object pointer** returned to the caller |

So `sub_623C90(MM)` = "pointer to the first active objective of the bound mission, else 0". This is
exactly the value the events pass — see §4. **It is a pointer, not an id.**

Note the array is scanned linearly and only the *first* active entry is returned; the function
therefore exposes the *current* objective, not the whole list.

### 3.2 The keyed registry — `+0x10` array, key at `entry+0x08`

```c
// 0x623BF0  sub_623BF0  size=58
int __thiscall sub_623BF0(int this, int a2)
{
  unsigned int v2; // edx
  int v3; // eax
  int v4; // esi
  int i; // ecx

  v2 = *(unsigned __int16 *)(this + 22);
  v3 = 0;
  if ( !*(_WORD *)(this + 22) )
    return 0;
  v4 = *(_DWORD *)(this + 16);
  for ( i = v4; *(_DWORD *)(*(_DWORD *)i + 8) != a2; i += 4 )
  {
    if ( ++v3 >= v2 )
      return 0;
  }
  return *(_DWORD *)(v4 + 4 * v3);
}
```

| off | type | meaning |
|---|---|---|
| `MM+0x10` | u32* | array of entry pointers, stride 4 |
| `MM+0x16` | u16 | count |
| entry `+0x08` | u32 | **lookup key** (this is the only u32 "id" in the manager) |
| return | u32 | entry pointer (a smart-pointer block) |

`a2` is a u32 key supplied by the caller. Callers pass `1` (`0x62ABE0`) and values taken from an
entity/objective object's `+0x24` (`0x776CB0`, `0x776CD0`, `0x776CF0`):

```c
// 0x776CB0  sub_776CB0  size=24
  v3 = *(_DWORD *)(a1 + 36);
  v1 = sub_61EDC0();
  return sub_623BF0(v1, v3);
```

The **meaning** of the key (mission vs objective vs script-node id) is not proven by any quoted code
site — see UNPROVEN.

### 3.3 The second list — `+0x108` (cleared, purpose unproven)

```c
// 0x62A930  sub_62A930  size=375
    if ( (*(_BYTE *)(this + 304) & 4) != 0 )
      sub_623AE0(this);
    *(_BYTE *)(this + 305) |= 2u;
    if ( a3 )
    {
      sub_606B70((_DWORD *)dword_2AC1E08);
      if ( (*(_DWORD *)(this + 268) & 0x4000) == 0 )
        sub_681570(*(_DWORD *)(this + 264), *(_DWORD *)(this + 264) + 4 * *(unsigned __int16 *)(this + 270));
      *(_WORD *)(this + 270) = 0;
    }
```

`264`=0x108, `268`=0x10C, `270`=0x10E. Range-destroy + count zero: this is a flat u32 array with an
"element has no destructor" flag bit. Nothing in the tree proves what the u32s are (objective ids,
handles, or the same entry blocks as `+0x10`). Marked UNPROVEN.

### 3.4 The 0x2D-flagged objective list seen by `sub_62AF40` (owner UNPROVEN)

`0x62AF40` enumerates two arrays on its own `this` (`+0x2C`/count `+0x32`, `+0x34`/count `+0x3A`) and
tests a per-entry **state byte at `entry+0x1D`**:

```c
// 0x62AF40  sub_62AF40  size=634
  v7 = *(int **)(this + 44);
  v8 = &v7[*(unsigned __int16 *)(this + 50)];
  ...
      if ( !v26 || (*(_BYTE *)(*v7 + 29) & 4) == 0 )
      {
        if ( a4
          ...
          || (LOBYTE(v5) = *(_BYTE *)(*v7 + 29), (v5 & 1) != 0) && !v27
          || (v5 & 2) != 0 && v27 )
```

```c
// 0x62AF40  sub_62AF40  size=634   (case 5)
      v6 = *(_DWORD **)(this + 52);
      ...
          if ( v6 && (*(_BYTE *)(*v19 + 29) & 1) != 0
            || (*(_BYTE *)(*v19 + 29) & 2) != 0
            && (LOBYTE(v5) = (*(int (__thiscall **)(int))(*(_DWORD *)*v19 + 44))(*v19), (_BYTE)v5) )
```

Bits: `0x01` / `0x02` = two mutually exclusive states (a `v27` "mode" selects which one is accepted),
`0x04` = suppressed/hidden, and bit `0x02` requires virtual slot `44` to return true. This is the
closest thing to an objective state enum in the tree — but **`sub_62AF40`'s `this` is not the
manager**; it is `*(caller+0x24)` reached from the mission-state nodes (`0x62D050`, `0x62D430`,
`0x630400`, `0x630310`). The link from those nodes to the manager's `+0x20` array is not quoted
anywhere, so the equality of those entries is UNPROVEN.

---

## 4. O2 — who raises `OBJECTIVE_START` / `OBJECTIVE_STOP`

The dispatcher is `sub_12DECD0(this=eventManager, name, arg1, arg2)`. `dword_4DD2FE0` is the event
manager passed explicitly by most call sites.

```c
// 0x12DECD0  sub_12DECD0  size=109
void __thiscall sub_12DECD0(int this, char *a2, int a3, int a4)
{
  ...
  v6 = sub_9CBB00((_DWORD *)this, a2);
  if ( (*(unsigned __int8 (__thiscall **)(int))(*(_DWORD *)this + 36))(this)
    && v6
    && (*(unsigned __int8 (__cdecl **)(int, unsigned int, int, int, int))(*(_DWORD *)(v6 + 12) + 16))(
         *(_DWORD *)(v6 + 12) + 4,
         *(_DWORD *)(*(_DWORD *)(v6 + 12) + 12) & 0xFFFFFFFC,
         v6, a3, a4) )
    sub_9CD110((const char ***)this, (char **)v6);
```

`a3`/`a4` are forwarded verbatim to the subscriber callback — they are **the entire payload**.

### 4.1 The only sites that pass a non-zero first argument

```c
// 0xF9F930  sub_F9F930  size=155
  v2 = (_DWORD *)sub_61EDC0();
  result = sub_623C90(v2);
  v4 = (_DWORD *)result;
  if ( result )
  {
    sub_12DECD0("OBJECTIVE_STOP", result, 4);
    *(_BYTE *)(dword_4DEEDDC + 932) = 1;
    sub_72A5E0(v4);
```

```c
// 0xF9F9D0  sub_F9F9D0  size=445
  v4 = (_DWORD *)sub_61EDC0();
  v5 = sub_623C90(v4);
  if ( v5 )
    sub_12DECD0("OBJECTIVE_STOP", v5, 30);
```

Both are `__thiscall`-style calls where the event manager arrived in `ecx`; the decompiler prints the
remaining three arguments. So the payload is **(objective pointer, small int)** — no id. `4` and `30`
are call-site codes, not objective identifiers. This confirms the earlier
negative: **the events carry a pointer and a small code; ids are not on the wire.**

### 4.2 The mission-script sites — `0`, and a state field that changes in the same block

```c
// 0x16014F0  sub_16014F0  size=206
      if ( v3 )
      {
        if ( !byte_4E08CE8 )
        {
LABEL_8:
          if ( !*(_BYTE *)(this + 28) )
            sub_FE8B70(dword_4DD2FE0, "OBJECTIVE_START", 0);
          LODWORD(qword_4E08CE0) = v4;
          HIDWORD(qword_4E08CE0) = v6;
          goto LABEL_11;
        }
        if ( __PAIR64__(v6, v4) - qword_4E08CE0 > 0x927C0 )
        {
          sub_12DECD0(dword_4DD2FE0, "OBJECTIVE_STOP", 0, 29);
          goto LABEL_8;
        }
      }
LABEL_11:
      byte_4E08CE8 = v5;
      *(_BYTE *)(this + 28) = 0;
```

```c
// 0x1601260  sub_1601260  size=301
  else
  {
    sub_12DECD0(dword_4DD2FE0, "OBJECTIVE_STOP", 0, *(_DWORD *)(v2 + 32));
    sub_FE8B70(dword_4DD2FE0, "OBJECTIVE_START", 0);
    *(_DWORD *)(v2 + 32) = 6;
  }
```

```c
// 0x164E4A0  sub_164E4A0  size=267
    case 1:
      v6 = 16;
      switch ( *(_DWORD *)(v2 + 1976) )
      {
        case ' ':  v6 = 17; break;
        ...
      }
      sub_12DECD0(dword_4DD2FE0, "OBJECTIVE_STOP", 0, v6);
      sub_FE8B70(dword_4DD2FE0, "OBJECTIVE_START", 0);
```

**What changes at the transition, exactly:**

- `0x1601260` / `0x164E4A0`: the *mission-script node's* state dword at `+0x20` (`this+32`) is set to
  **`6`** immediately after the `STOP … START` pair; `0x164E4A0` does the same to a different object at
  `+0x1BA0` (`*(_DWORD *)(v5 + 7072) = 6;`, case 0). `6` is the "objective cleared/next" state value.
- `0x16014F0`: the node's byte flag at `+0x1C` (`this+28`) is cleared to `0` and the global
  `byte_4E08CE8` / `qword_4E08CE0` timestamp pair is updated in the same block.
- **No MissionManager field is written in any of these functions.** The manager is not read either —
  the script nodes talk to the event manager (`dword_4DD2FE0`) directly.

**Conclusion for O2:** the manager is not the raiser. The events are emitted by mission-script nodes
(`0x16xxxxx`) at the moment their own state dword flips to `6` (or their `+0x1C` flag clears), and the
manager's mission binding (`+0x12C` / `+0x124` / `+0x128`, written only by `0x6288B0`) is driven by a
separate path (`0x62ABE0`). The events are therefore a *timing* signal for "some objective node
changed", and the state behind them has to be read from the manager (or from that node) — matching the
D-003 decision.

### 4.3 The manager-side transition flags worth polling at that moment

```c
// 0x62A930  sub_62A930  size=375
    *(_BYTE *)(this + 305) |= 2u;      // +0x131 bit1 = "transition in progress"
    ...
    *(_BYTE *)(v14 + 305) &= ~2u;      // cleared on exit
```

```c
// 0x630310  sub_630310  size=110
      result = dword_2AC1E8C;
      *(_BYTE *)(dword_2AC1E8C + 305) |= 1u;   // +0x131 bit0
```

`+0x131` bit1 brackets the objective-list rebuild in `0x62A930`; a poller that sees `OBJECTIVE_START`
should read the manager only when this bit has returned to `0`.

---

## 5. Read chain — "mission M, objective N, state S"

All types are the sizes the code actually loads/stores.

```text
MM            : u32  = *(u32*)0x2AC1E8C                    ; 0x61EDC0, null = no manager
bound_block   : u32  = *(u32*)(MM + 0x0C)                   ; smart-ptr block
bound_valid   : bool = (*(i32*)(bound_block+8) >> 31) & *(u32*)bound_block
instance      : u32  = *(u32*)bound_block                   ; mission instance (only if bound_valid)
mission_uid   : u64  = *(u64*)(bound_block + 0x0C)          ; identity of the bound object (see §2.2)
active_mission: u32  = *(u32*)(MM + 0x12C)                  ; written only by 0x6288B0
obj_count     : u16  = *(u16*)(instance + 0x26)
entry[i]      : u32  = *(u32*)(instance + 0x20 + 4*i)       ; i < obj_count
active        : u8   = *(u8*)(entry[i] + 0x18)              ; != 0 -> active
objective     : u32  = *(u32*)(entry[i] + 0x14)             ; objective object pointer
keyed_entry   : u32  = sub_623BF0(MM, key)                  ; entry with *(u32*)(entry+8) == key
state_flags   : u8   = *(u8*)(MM + 0x130)                   ; bit0/2/3/5/6
transition    : u8   = *(u8*)(MM + 0x131)                   ; bit0, bit1
```

Minimal "current objective" expression, all verified pieces:

```c
u32 MM        = *(u32*)0x2AC1E8C;
u32 block     = MM ? *(u32*)(MM + 0x0C) : 0;
u32 inst      = block ? (*(i32*)(block + 8) >> 31) & *(u32*)block : 0;
u32 objective = inst ? sub_623C90((u32*)MM) : 0;   /* first entry with *(u8*)(entry+0x18) != 0 */
```

### Ids — the honest answer (item 5)

- **Mission id: NOT present as a numeric field.** The manager holds a *pointer* (`+0x12C`, and the
  block object at `+0x0C`) plus a **u64 object UID at `bound_block + 0x0C`**. That UID is the only
  stable mission identity the manager exposes, and `0x62ABE0` shows it being compared as such. Whether
  the UID is stable between host and guest is **not** proven.
- **Objective id: NOT present as a numeric field on the live objective.** `sub_623C90` returns the
  objective *pointer* (`entry+0x14`), and that pointer is what the events carry.
- **A u32 key does exist** for the registry at `MM+0x10` (`entry+0x08`, lookup `0x623BF0`), but no
  quoted call site names it as a mission or objective id, so its identity is UNPROVEN.
- **State: present.** `entry+0x18` (u8, active) for the live list, `MM+0x130`/`MM+0x131` for the
  manager, `entry+0x1D` (u8, bits 1/2/4) for the objective objects enumerated by `0x62AF40`.

Follow-on chain needed for numeric ids (not yet mapped): take the objective pointer from §3.1 and
resolve its *definition* object — the same class whose `+0x1D` state byte `0x62AF40` reads — then find
the string/hash field inside that definition. That is the next RE step; do not invent an offset.

---

## 6. UNPROVEN (do not treat as fact)

1. **Meaning of the `+0x10` registry key** (`entry+0x08`). Proven: a u32 key, linear lookup, callers
   pass `1` and `*(entity+0x24)`. Not proven: mission id / objective id / script-node id.
2. **Meaning of the `+0x108` array** (`MM+0x108`, count `+0x10E`). Only proven that it is a strided
   u32 array that is range-destroyed and zeroed. Element type unknown.
3. **Ownership link** between the manager's live objective array (`instance+0x20`) and the
   `entry+0x1D`-flagged objects seen by `0x62AF40`. The two arrays have different owners; no quoted
   instruction connects them.
4. **Semantics of the u64 at `bound_block+0x0C`.** It is compared against `sub_9F0B50(v6)`; UID vs
   name-hash vs "current owner entity" is not decided. Cross-peer stability unknown.
5. **`+0x130` bit meanings.** Bits 0/2/3/5/6 are each observed being tested or written, but no single
   accessor enumerates them; only bit3 (written by `sub_6288B0`'s `a5`) has an identified writer.
6. **The small ints passed to the events** (`4`, `29`, `30`, `5`, `16..21`, `state`). They are opaque
   codes at their call sites; none has been matched to an enum.
7. `sub_623C90` returns only the **first** active entry (`sub_67E760` stops at the first non-zero
   `entry+0x18`). Whether more than one objective can be active at once is unproven.
