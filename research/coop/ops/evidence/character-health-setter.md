# Character health setter + death invariant (plan C1 + X9)

Session 2026-11-08, pinned `AC4BFSP.exe.i64` (IDA Pro 9.3, idalib). Everything below is quoted from the
binary or from the `.data` descriptor bytes; nothing is inferred without being marked.

## 0. Short answer

| item | value |
|---|---|
| **setter VA** | `0x19FB4C0` (`sub_19FB4C0`) — `__thiscall`, `this` = `CSrvHealth*` embedded at offset 0 of `CSrvNPCHealth` |
| **signature** | `int __thiscall SetLife(CSrvHealth *this, int value)` — `retn 4`, returns `value` |
| **field** | **int16 life at `+0x5C`** (`mov [esi+5Ch], ax`) — on the CSrv object itself, **not** forwarded to an owner |
| reachable as | vtable slot `+0x40` of `off_2712F60` (`0x2712FA0`), the `CSrvNPCHealth` vtable — the **only** reference to the function in the whole image |
| dead rule | life is **negative** (`< 0`, sign of the int16) = dead. The setter never touches the flag byte at `+0x62`; it *does* allow `negative -> positive`, so the apply path must gate on `GetLife() >= 0` itself |

`CSrvNPCHealth` (class id `1475276487` = `0x57EEEEC7`) descriptor `0x2A636E4`, size `0x74`.
`CSrvHealth` (class id `3298909468` = `0xC4A15D1C`) descriptor `0x2AAB17C`, size `0x64`.
`CSrvPlayerHealth` (id `4196532175`) descriptor `0x28D62F4`, size `0xF8`, base = `CSrvHealth` too
(`0xC4A15D1C`) — i.e. it is a **sibling** of `CSrvNPCHealth`, not a child.

Descriptor bytes (from `dump_va.py 0x2A636E4`):

```
0x2A636E4: 02711E40 -> "CSrvNPCHealth"
0x2A636E8: C4A15D1C        ; base class id = CSrvHealth
0x2A636EC: 57EEEEC7        ; own class id  = 1475276487
0x2A636F0: 00000074        ; object size   = 0x74
0x2A63700: 00000000
0x2A63704: 7FFF7FFF        ; descriptor default pair (0x7FFF,0x7FFF)  - see UNPROVEN
0x2A63708: 01A12610        ; -> ctor
```

## 1. Constructors (quoted)

`0x1A12610` — `CSrvNPCHealth::ctor` (unmarked in the IDB; found at descriptor+0x24). Ends at `0x1A1263D`
with a tail call, so this is the complete body:

```
1a12610  push ebp
1a12611  mov  ebp, esp
1a12613  push esi
1a12614  mov  esi, [ebp+8]            ; this
1a12617  mov  ecx, esi
1a12619  call sub_1BFF4F0             ; CSrvHealth::ctor(this)
1a1261e  mov  dword ptr [esi], offset off_2712F60   ; vtable
1a12624  mov  dword ptr [esi+64h], 0                ; +0x64 = 0
1a1262b  mov  dword ptr [esi+68h], offset dword_4DD5F8C
1a12632  mov  dword ptr [esi+70h], offset off_2712F08  ; embedded interface obj at +0x70
1a12639  mov  ecx, esi
1a1263b  pop  esi
1a1263c  pop  ebp
1a1263d  jmp  sub_1A0E870             ; register with the class system
```

`0x1BFF4F0` — `CSrvHealth::ctor` (quoted in full, `0x1BFF4F0..0x1BFF50F`):

```
1bff4f0  push esi
1bff4f1  mov  esi, ecx
1bff4f3  call sub_5EF750                       ; base (component) ctor
1bff4f8  mov  dword ptr [esi], offset off_2727088
1bff4fe  mov  dword ptr [esi+5Ch], 50005h      ; +0x5C = 5 (life), +0x5E = 5 (max life)
1bff505  mov  dword ptr [esi+60h], 1           ; +0x60 = 1 (int16); byte +0x62 = 0 (flag byte)
1bff50c  mov  eax, esi
1bff50e  pop  esi
1bff50f  retn
```

### Field map proven by the ctor + the tiny getters that immediately follow it

```
0x1BFF520  movsx eax, word ptr [ecx+5Ch] ; retn     -> GetLife()      (signed!)
0x1BFF530  movsx eax, word ptr [ecx+5Eh] ; retn     -> GetMaxLife()
0x1BFF540  movsx eax, word ptr [ecx+60h] ; retn     -> Get (+0x60), semantics UNPROVEN
0x1BFF4F0+ ctor                                      -> [+0x5C]=5, [+0x5E]=5, [+0x60]=1, [+0x62]=0
```

`CSrvHealth` (0x64 bytes) layout so far:

| off | type | value / use |
|---|---|---|
| `+0x00` | ptr | vtable (`off_2727088`; NPC override `off_2712F60`) |
| `+0x5C` | **int16** | **life** — negative = dead |
| `+0x5E` | int16 | max life |
| `+0x60` | int16 (+0x62 byte) | `+0x60` = 1 at ctor; `+0x62` = **flags byte** |
| `+0x62` | byte | bit0 / bit1 / bit2 / bit3 — see §4 |
| `+0x64` (NPC) | int | 0 at ctor |
| `+0x68` (NPC) | ptr | `&dword_4DD5F8C` |
| `+0x6C` (NPC) | float | health-ratio threshold (used by the monitors, §5) |
| `+0x70` (NPC) | ptr | vtable `off_2712F08` of an embedded interface object |

## 2. The setter — `0x19FB4C0` (quoted in full)

```
19fb4c0  push ebp
19fb4c1  mov  ebp, esp
19fb4c3  push esi
19fb4c4  mov  esi, ecx
19fb4c6  call sub_1BFF520            ; GetLife()  -> movsx eax, word[ecx+5Ch]
19fb4cb  test eax, eax
19fb4cd  mov  eax, [ebp+arg_0]       ; value
19fb4d0  jns  short loc_19FB4D6      ; life >= 0  -> store
19fb4d2  test eax, eax
19fb4d4  js   short loc_19FB4ED      ; life < 0 AND value < 0 -> do nothing at all
19fb4d6  mov  [esi+5Ch], ax          ; <<< THE WRITE: int16 at +0x5C
19fb4da  test eax, eax
19fb4dc  jns  short loc_19FB4ED      ; value >= 0 -> plain return
19fb4de  mov  eax, dword_4E1CC40     ; event id
19fb4e3  push 0
19fb4e5  push eax
19fb4e6  mov  ecx, esi
19fb4e8  call sub_A014A0             ; notify listeners: "died" (value < 0)
19fb4ed  pop  esi
19fb4ee  pop  ebp
19fb4ef  retn 4
```

Decompiled form:

```c
int __thiscall sub_19FB4C0(_WORD *this, int value)
{
  bool dead = (sub_1BFF520() < 0);        // GetLife()
  if ( !dead || value >= 0 )
  {
    *(this + 46) = value;                 // _WORD -> +0x5C
    if ( value < 0 )
      return sub_A014A0(this, dword_4E1CC40, 0);
  }
  return value;
}
```

Consequences that matter for the mod:

1. The value lives **on the CSrv object** at `+0x5C`. Nothing is forwarded to an owner; there is no
   owner-side health field to update. `sub_A014A0(this, event, 0)` is only a notification.
2. `xrefs_to(0x19FB4C0)` = **exactly one** reference, a data pointer at `0x2712FA0` = `off_2712F60 + 0x40`.
   So every call site in the game goes through **vtable slot 16** of `CSrvNPCHealth`.
   Calling the VA directly is equivalent; calling `(*(void***)csvr)[16]` is the engine's own route.
3. The base `CSrvHealth` vtable has a *different* function in that slot (`0x011484B0`), so slot 16 is a
   **`CSrvNPCHealth` override** — do not use it on a `CSrvPlayerHealth` object.

## 3. `CSrvNPCHealth` vtable `off_2712F60` (dumped)

```
0x2712F60 +0x00 01A033B0    +0x04 01243A70    +0x08 018003D0    +0x0C 019FE450
0x2712F70 +0x10 01243A70    +0x14 019FB2C0    +0x18 006C7780    +0x1C 014E49A0
0x2712F80 +0x20 01148590    +0x24 011485A0    +0x28 019FB280    +0x2C 019FB2A0
0x2712F90 +0x30 006C7780    +0x34 01426100    +0x38 01426100    +0x3C 017B7DF0
0x2712FA0 +0x40 019FB4C0  <-- SetLife
0x2712FA4 +0x44 011484C0    +0x48 0115ACB0    +0x4C 01C08F10    +0x50 01C13E30
0x2712FB4 +0x54 00000000
```

`0x01243A70` repeats (null-sub / pure-stub), `0x01426100` repeats. `0x011484B0` (base class's `+0x40`)
and `0x011484C0` (this class's `+0x44`) are neighbouring helpers whose exact semantics are **not** proven
here. The NPC-specific vfuncs implemented in the `0x19FB2xx..0x19FB5xx` block are:

```
0x19FB280  sub_9F6210(this+0x70, dword_4E20544, arg, 0x43986147)   ; event dispatch onto +0x70
0x19FB2A0  sub_9F6230(this+0x70, dword_4E20544, arg, 0x43986147)
0x19FB2C0  return off_2A60190                                      ; class-info / RTTI blob
0x19FB360  { *out = GetLife() < GetMaxLife(); return 0; }          ; "is wounded"
0x19FB390  { *out = ([this+62h] >> 3) & 1; return 0; }             ; read flag bit3
0x19FB3B0  { *out = [this+62h] & 1;        return 0; }             ; read flag bit0
0x19FB3D0  { *out = (*(*(this)+0x4C))();   return 0; }             ; virtual query
0x19FB3F0  { al = (arg<<1) ^ [this+62h]; and al,2; xor [this+62h],al; return 0; }   ; toggle bit1
0x19FB410  { al = (arg<<2) ^ [this+62h]; and al,4; xor [this+62h],al; return 0; }   ; toggle bit2
0x19FB4C0  SetLife (above)
0x19FB500  return off_2A602E4
```

## 4. Death invariant

**The liveness test the engine itself uses is the sign of the int16 at `+0x5C`.** The setter's own first
instruction pair is `call GetLife; test eax,eax; jns` — i.e. "already dead" == `word[+0x5C] < 0`.
`GetLife` is `movsx`, so a negative value survives the round trip (it is not clamped to 0 anywhere in this
path). The same idiom is used by the two NPC health monitors at `0x19FE380` / `0x19FE3E0` (they compute
`life/max` and dispatch `dword_4E34E20` / `dword_4E34E1C`), and by `0x115ACC0` (the *player* wrapper), which
additionally keeps its own flag byte:

```
; 0x115ACC0 (player-side apply, quoted) — this+0x5C is the int16 life, byte at this+0xD4 is flags
*((_WORD*)this + 46) = clamped;         // 0x5C
if ( a2 < 0 ) { *(BYTE*)(this+212) = v4 | 1;        // bit0 = dead
                sub_A014A0(this, dword_4DE7E7C, 0); }
```
That `| 1` is the strongest corroboration that **bit0 of a health-service flag byte means dead**.

**The byte flag inside `CSrvHealth` is `+0x62`** (zeroed by the ctor, because `[+0x60]=1` is written as a
dword). Its bits, quoted above: bit0 read by `0x19FB3B0`, bit1 toggled by `0x19FB3F0`, bit2 toggled by
`0x19FB410`, bit3 read by `0x19FB390`.

**Critical:** `0x19FB4C0` writes **only** `[esi+5Ch]` and never reads or writes `+0x62`. So:

* Applying health through `SetLife` can **never clear** the `+0x62` flags — the flag byte is not in its
  write set.
* But the setter **does** accept a negative→positive transition: the guard is `if (GetLife() >= 0 || value >= 0)`,
  so on a corpse (`-1`) a call with `value = 500` stores 500 and returns silently, without any revive event
  and without a corpse check. The engine is protected only because *its* callers never do that.

**Guard the apply path must use** (in this order, all read-only):

```c
CSrvHealth *s = service_from_entity(entity);        // §5
if (!s) return;
int cur = GetLife(s);                                // ((int(__thiscall*)(void*))0x1BFF520)(s)
if (cur < 0) return;                                 // dead / corpse -> drop the write entirely
int max = GetMaxLife(s);                             // 0x1BFF530, int16 at +0x5E
int v = clamp(incoming, 0, max);
SetLife(s, v > 0 ? v : -1);                          // 0 -> negative, so the engine dispatches death once
```

Do **not** use "cell != 0" or "entity pointer non-null" as the liveness test; the only field the health
service itself consults is the sign of `+0x5C`.

## 5. Resolution chain entity -> `CSrvNPCHealth*`

The service getters at `0x1370C90..0x1371280` all share one idiom; `0x1371140` (the `CSrvNPCHealth` one,
class id `0x57EEEEC7`) quoted in full:

```
1371140  push ebx  <sub_1371140>
1371141  mov  ebx, ecx
1371143  cmp  dword ptr [ebx+58h], 0        ; cached?
1371147  jnz  short loc_137118B             ; -> return [ebx+58h]
1371149  mov  eax, [ebx+0Ch]                ; entity = *(handle+0x0C)
137114c  push esi
137114d  mov  esi, [eax+70h]                ; component array base  = *(entity+0x70)
1371150  movzx eax, word ptr [eax+76h]      ; component count (u16) = *(entity+0x76)
1371154  push edi
1371155  lea  edi, [esi+eax*4]              ; end = base + count*4
1371158  cmp  esi, edi
137115a  jz   short loc_1371175
1371160  mov  ecx, [esi]  <loc_1371160>     ; entry = array[i]
1371162  call sub_A1D0D0                    ; entry->class_id()
1371167  cmp  eax, 57EEEEC7h                ; == 1475276487  CSrvNPCHealth
137116c  jz   short loc_1371180             ; found -> cache
137116e  add  esi, 4
1371171  cmp  esi, edi
1371173  jnz  short loc_1371160
1371175  xor  esi, esi  <loc_1371175>       ; not found -> NULL
1371177  pop  edi
1371178  mov  [ebx+58h], esi                ; cache result at handle+0x58
137117b  mov  eax, esi
```

So, with `h` = the handle object the mod already receives from the getter receipt (`0x1371140`):

```
h->[+0x58]                     cached CSrvNPCHealth*   (0 until first call)
entity  = *(void**)(h + 0x0C)
base    = *(void**)(entity + 0x70)          // array of component pointers
count   = *(uint16*)(entity + 0x76)
for (i = 0; i < count; ++i) if (class_id(base[i]) == 0x57EEEEC7) return base[i];
```

`sub_A1D0D0` is the same class-id accessor documented in `health-service-crcs.md`
(`*(DWORD*)((*(vtbl+20))(this) + 20)`); it was not re-verified this session.

**Owner back-pointer from the embedded interface object** (proven by the NPC monitors):

```
0x19FDCA0  int __thiscall(char *this, _DWORD *a2) { *a2 = sub_1BFF520(this - 112); return 0; }
```
`this - 112` = `this - 0x70`, i.e. the interface object lives at `CSrvNPCHealth + 0x70` and the CSrv is
`*(void**)(iface + 0x0C)` in `0x19FE380` (`mov esi, [eax+0Ch]`, where `eax` is the arg passed to the
vfunc). Both routes (`+0x70` sub-object, or the getter) land on the same CSrv.

`0x114F7E0` / `0x114F860` / `0x114F8D0` / `0x114F960` do the same `this - 244` (= `-0xF4`) trick, so they
belong to the **player** health object (`CSrvPlayerHealth`, size 0xF8) — do not mix the two families up.

## 6. What the mod should change

* `EF_HP` for guards: resolve the guard's CSrv with the §5 loop (class id `0x57EEEEC7`), apply the §4
  guard, then `SetLife(csrv, value)` — either `((int(__thiscall*)(void*,int))0x19FB4C0)(csrv, v)` or
  `(*(void***)csrv)[16]`.
* Never write `+0x5C` directly: the setter is what fires the death event (`sub_A014A0(this, dword_4E1CC40, 0)`)
  and the monitors; a raw store would kill silently and leave listeners stale.
* A relayed "kill" must be sent as a **negative** value (`-1`), not `0`; `0` is a legal, still-alive value.

## UNPROVEN / open

1. **Meaning of the `+0x62` bits.** bit0 (read by `0x19FB3B0`) is *probably* "dead" and bit3 (read by
   `0x19FB390`) *probably* "unconscious/ragdoll" — the `| 1` in the player wrapper `0x115ACC0` supports
   bit0 = dead, but no NPC-side writer of bit0 was found. `0x19FB390/0x19FB3B0/0x19FB3F0/0x19FB410` have
   **zero xrefs** in the IDB (dead/stripped or reached by a computed table), so the writer could not be
   traced. Do **not** rely on these bits yet; rely on the sign of `+0x5C`.
2. **Entity-level corpse state is not covered.** The `CSrv` death event (`dword_4E1CC40`) is a notification;
   whatever the ragdoll/corpse component (`Ragdoll/NPCState`, separate class id) does with it is untouched
   here. The §4 guard prevents a *health* revive; it does not prove the corpse animation cannot be resumed.
3. **`+0x60` int16** (`1` at ctor, read by `0x1BFF540`) — semantics unknown (alive-count? reference count?).
4. **Descriptor `+0x20 = 0x7FFF7FFF`** — looks like a default (life, maxlife) pair of 32767, but nothing in
   the ctor uses it; could be the class's declared default for script-created instances.
5. **What the "handle" object at `0x1371140` actually is.** Quoted behaviour only: `+0x0C` = entity,
   `+0x58` = cache. Its owner/size was not established.
6. **`sub_A014A0`** is treated as "dispatch event `(this, event_id, 0)`" from its call shape; its body was
   not decompiled this session.
7. `0x011484B0` (base-class `+0x40` slot) and `0x011484C0` / `0x0115ACB0` (shared `+0x44` / `+0x48`) were
   not decompiled.
