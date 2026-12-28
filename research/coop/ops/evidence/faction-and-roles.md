# Faction predicates: calling conventions, relation-array layout, fighter-role enum

Plan items **E1** (faction predicate ABI) + **E2** (fighter-role enum).

Target: `AC4BFSP.exe`, sha256 `bc11ad7924e1eca7363ee86aa3332c05386d0a05896c0b7370131daee9ab5150`
(hash re-verified this pass before any byte was read), image base `0x400000`, **PE32 / x86 32-bit**.

Method: bytes read from the exe at `file = .text.ra + (VA - base - .text.sva)` and disassembled with
capstone `CS_ARCH_X86 / CS_MODE_32` **from the VA**, so every quoted instruction below is the real
instruction stream, not a Hex-Rays rendering. Function sizes are from the first line of each
`C:\Users\Administrator\ac4-decomp\<VA>.c`; each last `ret` lands exactly on `VA+size-1`.

Convention is decided **only** by (a) where the arguments are read and (b) the `ret` / `ret N` form.
No conclusion below rests on the `__cdecl` / `__stdcall` / `__thiscall` word Hex-Rays printed.

---

## 0. Signature table (all four predicates + the two helpers)

| VA | role | args read from | epilogue | convention | returns |
|---|---|---|---|---|---|
| `0x17114C0` | **B is an enemy of A** | `[ebp+8]`, `[ebp+0xC]` (stack) | bare `ret` | **`__cdecl`, 2 args** | `BOOL` in EAX, exactly 0/1 |
| `0x1711500` | B is same-faction-or-ally of A | `[ebp+8]`, `[ebp+0xC]` (stack) | bare `ret` | **`__cdecl`, 2 args** | `BOOL` in EAX, exactly 0/1 |
| `0x1719FF0` | entity is enemy of its owner | `[ebp+8]` (stack) | bare `ret` | **`__cdecl`, 1 arg** | `BOOL` in EAX, exactly 0/1 |
| `0x171A040` | entity is ally of its owner | `[ebp+8]` (stack) | bare `ret` | **`__cdecl`, 1 arg** | `BOOL` in EAX, exactly 0/1 |
| `0x133A4C0` | entity -> faction pointer | `[ebp+8]` (stack) | bare `ret` | **`__cdecl`, 1 arg** | `int` faction ptr, `0` = NULL/unresolved |
| `0x19017C0` | handle in relation-array? | `[ebp+8]`, `[ebp+0xC]` (stack) | **`ret 8`** | **`__stdcall`, 2 args** | `char`/`BOOL` in AL |
| `0x15DFF10` | relation-array linear search | **ECX** (`this`) + `[ebp+8]` | **`ret 4`** | **`__thiscall`, 1 arg** | `char` in AL |

No `ret N` on any of the four predicates -> **no stdcall**. No incoming ECX read on any of the four
-> **no thiscall**. `0x19017C0` / `0x15DFF10` are the only two in the chain that are not cdecl, and both
prove it with a callee-pop.

**Exact C types for the mod (32-bit build only):**

```c
typedef int  (__cdecl *fn_resolve_faction_t)(void *entity);            // 0x133A4C0
typedef BOOL (__cdecl *fn_is_enemy_t)(void *a, void *b);               // 0x17114C0  "b enemy of a"
typedef BOOL (__cdecl *fn_same_or_ally_t)(void *a, void *b);           // 0x1711500
typedef BOOL (__cdecl *fn_is_enemy_of_owner_t)(void *entity);          // 0x1719FF0
typedef BOOL (__cdecl *fn_is_ally_of_owner_t)(void *entity);           // 0x171A040
```

---

## 1. `0x17114C0` — "B is an enemy of A" (`__cdecl`, 2 args)

Hex-Rays shape (`ac4-decomp\17114C0.c`, annotated `size=64`):

```c
BOOL __cdecl sub_17114C0(int a1, int a2)
{
  v2 = sub_133A4C0(a1);          // faction of A   -> esi
  v3 = sub_133A4C0(a2);          // faction of B   -> eax
  return v2 && v3 && (unsigned __int8)sub_19017C0(v3, v2 + 20);   // +0x14 = enemies
}
```

Raw bytes (`0x17114C0`, 64 B):

```
55 8b ec 8b 45 08 56 50 e8 f3 8f c2 ff 8b 4d 0c 51 8b f0 e8 e8 8f c2 ff 83 c4 08
85 f6 74 1c 85 c0 74 18 8d 56 14 52 50 8b ce e8 d1 02 1f 00 84 c0 74 08 b8 01 00
00 00 5e 5d c3 33 c0 5e 5d c3
```

Disassembly — prologue, argument source, and the relation-array push:

```
0x17114C0  push ebp
0x17114C1  mov  ebp, esp
0x17114C3  mov  eax, dword ptr [ebp + 8]      ; ARG0 read from STACK
0x17114C6  push esi
0x17114C7  push eax
0x17114C8  call 0x133A4C0                      ; esi = faction(A)
0x17114CD  mov  ecx, dword ptr [ebp + 0xC]     ; ARG1 read from STACK (ECX written, never read)
0x17114D0  push ecx
0x17114D1  mov  esi, eax
0x17114D3  call 0x133A4C0                      ; eax = faction(B)
0x17114D8  add  esp, 8                         ; CALLER cleans 8 -> cdecl for the inner calls
0x17114DB  test esi, esi                       ; NULL guard A
0x17114DD  je   0x17114FB
0x17114DF  test eax, eax                       ; NULL guard B
0x17114E1  je   0x17114FB
0x17114E3  lea  edx, [esi + 0x14]              ; Faction + 0x14  == ENEMIES array
0x17114E6  push edx                            ;  -> arg1 of sub_19017C0 (container)
0x17114E7  push eax                            ;  -> arg0 of sub_19017C0 (handle B)
0x17114E8  mov  ecx, esi                       ; dead store: sub_19017C0 never reads ECX
0x17114EA  call 0x19017C0
0x17114EF  test al, al
0x17114F1  je   0x17114FB
0x17114F3  mov  eax, 1                         ; TRUE
```

Epilogue, both exits (**bare `ret`, no immediate**):

```
0x17114F8  pop esi
0x17114F9  pop ebp
0x17114FA  ret
0x17114FD  pop esi
0x17114FE  pop ebp
0x17114FF  ret
```

Proof of convention: first argument is fetched with `mov eax,[ebp+8]`, i.e. **from the stack**, and the
function ends in `ret` with **no operand** -> the caller pops. That is `__cdecl`. The `mov ecx,[ebp+0xC]`
at `0x17114CD` is a *load from the stack into* ECX, not an incoming-ECX read, so it is not thiscall.

Argument order: because `push eax` (faction of the **second** parameter) is pushed last, it becomes
`sub_19017C0`'s arg0. So the predicate answers **"faction(B) ∈ enemies(faction(A))"** = *B is an enemy
of A*. `A` is the subject, `B` is the candidate. This matches the earlier polarity proof via the
`"Nuke Enemies"` debug handler.

---

## 2. `0x1711500` — same faction or ally (`__cdecl`, 2 args)

```c
BOOL __cdecl sub_1711500(int a1, int a2)
{
  v2 = sub_133A4C0(a1);           // esi
  v3 = sub_133A4C0(a2);           // eax
  return v2 && v3 && (v3 == v2 || (unsigned __int8)sub_19017C0(v3, v2 + 12));  // +0x0C = allies
}
```

Raw bytes (68 B):

```
55 8b ec 8b 45 08 56 50 e8 b3 8f c2 ff 8b 4d 0c 51 8b f0 e8 a8 8f c2 ff 83 c4 08
85 f6 74 20 85 c0 74 1c 3b c6 74 10 8d 56 0c 52 50 8b ce e8 8d 02 1f 00 84 c0 74
08 b8 01 00 00 00 5e 5d c3 33 c0 5e 5d c3
```

```
0x1711500  push ebp
0x1711501  mov  ebp, esp
0x1711503  mov  eax, dword ptr [ebp + 8]      ; ARG0 from STACK
0x1711506  push esi
0x1711507  push eax
0x1711508  call 0x133A4C0                      ; esi = faction(A)
0x171150D  mov  ecx, dword ptr [ebp + 0xC]     ; ARG1 from STACK
0x1711510  push ecx
0x1711511  mov  esi, eax
0x1711513  call 0x133A4C0                      ; eax = faction(B)
0x1711518  add  esp, 8
0x171151B  test esi, esi                       ; NULL guard A
0x171151D  je   0x171153F
0x171151F  test eax, eax                       ; NULL guard B
0x1711521  je   0x171153F
0x1711523  cmp  eax, esi                       ; IDENTITY FAST-PATH: faction(B) == faction(A) -> true
0x1711525  je   0x1711537
0x1711527  lea  edx, [esi + 0xC]               ; Faction + 0x0C == ALLIES array
0x171152A  push edx
0x171152B  push eax
0x171152C  mov  ecx, esi                       ; dead store (sub_19017C0 does not read ECX)
0x171152E  call 0x19017C0
0x1711537  mov  eax, 1                         ; TRUE
```

Epilogue (`ret`, no operand, both exits):

```
0x171153C  pop esi
0x171153D  pop ebp
0x171153E  ret
0x1711541  pop esi
0x1711542  pop ebp
0x1711543  ret
```

`__cdecl`, 2 stack args, caller cleans (`add esp,8`), returns 0/1 in EAX. Note the **identity
fast-path**: `0x1711500(a,a)` is `true`. `0x17114C0` has no such fast-path — it only asks the enemies
array, so a faction is never its own enemy (returns false, which is the correct answer).

---

## 3. `0x1719FF0` — entity is enemy of its owner (`__cdecl`, 1 arg)

```c
BOOL __cdecl sub_1719FF0(int a1)
{
  v1 = sub_6F6010(a1);            // owner of the entity     -> edi
  v2 = sub_133A4C0(a1);           // faction(entity)         -> esi
  v3 = sub_133A4C0(v1);           // faction(owner)          -> eax
  return v2 && v3 && (unsigned __int8)sub_19017C0(v3, v2 + 20);   // +0x14 = enemies
}
```

Raw bytes (72 B):

```
55 8b ec 56 8b 75 08 57 56 e8 12 c0 fd fe 56 8b f8 e8 ba 04 c2 ff 57 8b f0 e8 b2
04 c2 ff 83 c4 0c 85 f6 74 1d 85 c0 74 19 8d 4e 14 51 50 8b ce e8 9b 77 1e 00 84
c0 74 09 5f b8 01 00 00 00 5e 5d c3 5f 33 c0 5e 5d c3
```

```
0x1719FF0  push ebp
0x1719FF1  mov  ebp, esp
0x1719FF3  push esi
0x1719FF4  mov  esi, dword ptr [ebp + 8]      ; the ONLY incoming arg, from STACK
0x1719FF7  push edi
0x1719FF8  push esi
0x1719FF9  call 0x6F6010                       ; edi = owner(entity)
0x1719FFE  push esi
0x1719FFF  mov  edi, eax
0x171A001  call 0x133A4C0                      ; esi = faction(entity)
0x171A006  push edi
0x171A007  mov  esi, eax
0x171A009  call 0x133A4C0                      ; eax = faction(owner)
0x171A00E  add  esp, 0xC                       ; 3 pushed dwords, caller cleans
0x171A011  test esi, esi                       ; NULL guard: faction(entity)
0x171A013  je   0x171A032
0x171A015  test eax, eax                       ; NULL guard: faction(owner)
0x171A017  je   0x171A032
0x171A019  lea  ecx, [esi + 0x14]              ; faction(entity)+0x14 == enemies of the ENTITY's faction
0x171A01C  push ecx                            ;  -> arg1 (container)
0x171A01D  push eax                            ;  -> arg0 (handle = faction(owner))
0x171A01E  mov  ecx, esi                       ; dead store
0x171A020  call 0x19017C0
0x171A025  test al, al
0x171A027  je   0x171A032
```

Epilogue:

```
0x171A029  pop edi
0x171A02A  mov  eax, 1
0x171A02F  pop esi
0x171A030  pop ebp
0x171A031  ret
0x171A032  pop edi
0x171A033  xor  eax, eax
0x171A035  pop esi
0x171A036  pop ebp
0x171A037  ret
```

`__cdecl`, **1** stack arg, bare `ret`.

Read the container carefully: the array pushed is `faction(entity) + 0x14` and the handle pushed is
`faction(owner)`. So the question is **"is the OWNER an enemy of the ENTITY's faction"**, i.e. *this
entity considers its owner hostile*. It is **not** "is this entity hostile to the player". Do not wire
it as a HostileOnly test without checking who the owner is — for a player-owned body the owner is the
player and this reduces to "the faction is at war with the player's faction".

---

## 4. `0x171A040` — entity is ally of its owner (`__cdecl`, 1 arg)

```c
BOOL __cdecl sub_171A040(int a1)
{
  v1 = sub_6F6010(a1);            // owner
  v2 = sub_133A4C0(a1);           // faction(entity) -> esi
  v3 = sub_133A4C0(v1);           // faction(owner)  -> eax
  return v2 && v3 && (v3 == v2 || (unsigned __int8)sub_19017C0(v3, v2 + 12));   // +0x0C = allies
}
```

Raw bytes (76 B):

```
55 8b ec 56 8b 75 08 57 56 e8 c2 bf fd fe 56 8b f8 e8 6a 04 c2 ff 57 8b f0 e8 62
04 c2 ff 83 c4 0c 85 f6 74 21 85 c0 74 1d 3b c6 74 10 8d 4e 0c 51 50 8b ce e8 47
77 1e 00 84 c0 74 09 5f b8 01 00 00 00 5e 5d c3 5f 33 c0 5e 5d c3
```

```
0x171A040  push ebp
0x171A041  mov  ebp, esp
0x171A043  push esi
0x171A044  mov  esi, dword ptr [ebp + 8]      ; the ONLY incoming arg, from STACK
0x171A047  push edi
0x171A048  push esi
0x171A049  call 0x6F6010                       ; owner
0x171A04E  push esi
0x171A04F  mov  edi, eax
0x171A051  call 0x133A4C0
0x171A056  push edi
0x171A057  mov  esi, eax
0x171A059  call 0x133A4C0
0x171A05E  add  esp, 0xC
0x171A061  test esi, esi                       ; NULL guard: faction(entity)
0x171A063  je   0x171A086
0x171A065  test eax, eax                       ; NULL guard: faction(owner)
0x171A067  je   0x171A086
0x171A069  cmp  eax, esi                       ; identity fast-path
0x171A06B  je   0x171A07D
0x171A06D  lea  ecx, [esi + 0xC]               ; +0x0C == allies
0x171A070  push ecx
0x171A071  push eax
0x171A072  mov  ecx, esi                       ; dead store
0x171A074  call 0x19017C0
0x171A079  test al, al
0x171A07B  je   0x171A086
0x171A07D  mov  eax, 1                         ; TRUE (identity path and allies path both land here)
```

Epilogue (`ret`, no operand):

```
0x171A07D  pop edi
0x171A07E  mov  eax, 1
0x171A083  pop esi
0x171A084  pop ebp
0x171A085  ret
0x171A086  pop edi
0x171A087  xor  eax, eax
0x171A089  pop esi
0x171A08A  pop ebp
0x171A08B  ret
```

`__cdecl`, 1 stack arg, bare `ret`.

---

## 5. `0x133A4C0` — entity -> faction pointer (`__cdecl`, 1 arg) — closes the old UNPROVEN item

```c
int __cdecl sub_133A4C0(int a1)
{
  if ( !a1 ) return 0;                        // NULL in -> 0 out
  v3 = sub_6F5F70(a1);                        // component/context lookup
  if ( v3 && sub_F916A0(v3) ) return v4[41];  // 41 dwords == +0xA4
  ...                                          // fallback: static map 0x4DD5FA0 via sub_11DDD60
  return v9;
}
```

Raw bytes (140 B, first 125 are the function):

```
55 8b ec 51 56 8b 75 08 85 f6 75 07 33 c0 5e 8b e5 5d c3 57 56 e8 96 ba 3b ff 8b
f8 83 c4 04 85 ff 74 17 8b cf e8 b6 71 c5 ff 84 c0 74 0c 8b 87 a4 00 00 00 5f 5e
8b e5 5d c3 8d 45 08 56 50 e8 5c 38 ea ff 8b 08 8b 71 08 8b 45 08 c1 fe 1f 23 31
83 c4 08 8d 48 04 83 ca ff f0 0f c1 11 4a 75 14 f7 40 08 ff ff ff 00 75 0b 50 b9
a0 5f dd 04 e8 9b ef 6c ff 5f 8b c6 5e 8b e5 5d c3
```

```
0x133A4C0  push ebp
0x133A4C1  mov  ebp, esp
0x133A4C3  push ecx
0x133A4C4  push esi
0x133A4C5  mov  esi, dword ptr [ebp + 8]      ; ARG0 from STACK
0x133A4C8  test esi, esi
0x133A4CA  jne  0x133A4D3
0x133A4CC  xor  eax, eax                       ; NULL -> 0
0x133A4CE  pop  esi
0x133A4CF  mov  esp, ebp
0x133A4D1  pop  ebp
0x133A4D2  ret                                 ; bare ret -> cdecl, caller pops
...
0x133A4E3  mov  ecx, edi
0x133A4E5  call 0xF916A0                       ; ECX written from edi (not an incoming arg)
0x133A4EA  test al, al
0x133A4EC  je   0x133A4FA
0x133A4EE  mov  eax, dword ptr [edi + 0xA4]    ; *** ENTITY + 0xA4 == faction pointer ***
0x133A4F4  pop  edi
0x133A4F5  pop  esi
0x133A4F6  mov  esp, ebp
0x133A4F8  pop  ebp
0x133A4F9  ret
```

`__cdecl`, 1 stack arg, bare `ret`, returns an `int` (a pointer, or `0`). Confirms the earlier
inference in `ops/evidence/hostility-abi.md` §UNPROVEN-3: it is **not** thiscall.

**Bonus fact proven here:** the fast path of entity->faction is a plain field read at **entity `+0xA4`**.
The fallback path goes through the global handle map at `0x4DD5FA0`.

---

## 6. Relation-array layout — `0x19017C0` (`__stdcall`) + `0x15DFF10` (`__thiscall`)

`sub_19017C0` is what the predicates actually call. Raw bytes (110 B, first 93 are the function):

```
55 8b ec 8b 45 08 85 c0 75 06 32 c0 5d c2 08 00 53 56 50 6a 00 6a 00 b9 a0 5f dd
04 e8 ff a5 10 ff 8b 4d 0c 8b f0 8d 45 08 50 89 75 08 e8 1e e7 cd ff 8a d8 8d 4e
04 83 ca ff f0 0f c1 11 4a 75 14 f7 46 08 ff ff ff 00 75 0b 56 b9 a0 5f dd 04 e8
bb 7c 10 ff 5e 8a c3 5b 5d c2 08 00
```

```
0x19017C0  push ebp
0x19017C1  mov  ebp, esp
0x19017C3  mov  eax, dword ptr [ebp + 8]      ; ARG0 (handle) from STACK
0x19017C6  test eax, eax
0x19017C8  jne  0x19017D0
0x19017CA  xor  al, al
0x19017CC  pop  ebp
0x19017CD  ret  8                            ; *** CALLEE pops 8 -> __stdcall, 2 args ***
...
0x19017D7  mov  ecx, 0x4DD5FA0                ; ECX = the global handle map (not an incoming arg)
0x19017DC  call 0xA0BDE0                       ; handle -> object  (in: push 0, push 0, push handle)
0x19017E1  mov  ecx, dword ptr [ebp + 0xC]    ; ARG1 (container) -> becomes sub_15DFF10's `this`
0x19017E4  mov  esi, eax
0x19017E6  lea  eax, [ebp + 8]
0x19017E9  push eax                            ; &(resolved handle), the value to search for
0x19017EA  mov  dword ptr [ebp + 8], esi
0x19017ED  call 0x15DFF10
0x19017F2  mov  bl, al
...
0x190181A  ret  8                             ; both normal exits are `ret 8`
```

`__stdcall`, 2 stack args, callee-cleans 8. Arg0 = a 4-byte handle, arg1 = pointer to the relation
container. It resolves the handle through the static map before comparing, so **the array stores
resolved object pointers, not packed ids**.

Now the actual walk — `0x15DFF10`, which is `sub_15DFF10(container)` as `__thiscall`:

```
0x15DFF10  push ebp
0x15DFF11  mov  ebp, esp
0x15DFF13  push ecx
0x15DFF14  mov  eax, dword ptr [ecx]           ; *** this+0x00 == ENTRY ARRAY POINTER  (reads ECX -> thiscall) ***
0x15DFF16  movzx ecx, word ptr [ecx + 6]       ; *** this+0x06 == u16 COUNT ***
0x15DFF1A  push ebx
0x15DFF1B  lea  ebx, [eax + ecx*4]             ; *** END = array + 4*count  -> ENTRY WIDTH 4 BYTES ***
0x15DFF1E  cmp  eax, ebx
0x15DFF20  jne  0x15DFF2B                       ; empty array -> false
0x15DFF22  xor  al, al
0x15DFF24  pop  ebx
0x15DFF25  mov  esp, ebp
0x15DFF27  pop  ebp
0x15DFF28  ret  4                              ; *** CALLEE pops 4 -> __thiscall (this in ECX + 1 stack arg) ***
...
0x15DFF40  mov  ecx, dword ptr [ebp + 8]       ; the search value (a pointer to the dword)
0x15DFF43  mov  ecx, dword ptr [ecx]           ; ecx = *arg  == the handle/object to find
0x15DFF45  cmp  ecx, dword ptr [eax]           ; *** 4-BYTE DWARF COMPARE (handle width = 4) ***
0x15DFF47  je   0x15DFF86                       ; found -> al = 1
0x15DFF49  add  eax, 0x10                       ; 4x unrolled: +0x10 stride (4 entries * 4 B)
0x15DFF4C  cmp  ecx, dword ptr [edi]
0x15DFF50  add  edi, 0x10
0x15DFF53  cmp  ecx, dword ptr [esi]
0x15DFF57  add  esi, 0x10
0x15DFF5A  cmp  ecx, dword ptr [edx]
0x15DFF5E  add  edx, 0x10
0x15DFF61  cmp  eax, dword ptr [ebp - 4]       ; loop while < end-0x10
0x15DFF64  jb   0x15DFF45
0x15DFF66  cmp  eax, ebx                       ; tail
0x15DFF70  cmp  ecx, dword ptr [eax]
0x15DFF74  add  eax, 4                         ; tail stride 4 B
0x15DFF86  pop  edi
0x15DFF88  mov  al, 1                          ; return TRUE
0x15DFF8E  ret  4
```

### Relation-container layout — proven

```
struct RelationList          // e.g. Faction + 0x0C (allies) and Faction + 0x14 (enemies)
{
  /* +0x00 */ uint32_t *entries;   // lea ebx,[eax + ecx*4]   -> array of dwords
  /* +0x04 */ ...                  // untouched by the search
  /* +0x06 */ uint16_t  count;     // movzx ecx, word [ecx+6] -> u16, NOT u32
  /* +0x08 */ ...                  // untouched
};
// entry width = 4 bytes, value = a resolved object pointer (a "handle"),
// search is a linear scan, compared with a 32-bit `cmp ecx, dword ptr [eax]`.
```

So: **4-byte handles, `u16` count at `+6`, entries at `+0`**; `+0x0'C` / `+0x14` are the *offsets of the
container inside `Faction`*, not inside the container.

Independent caller-side confirmation (excerpted from `ops/evidence/hostility-abi.md`, same pinned hash,
capstone over the same bytes): `0x1032130 mov edx,[edi+0x78]; push esi; push edx; call 0x17114C0;
add esp,8` and `0x1055B0F mov eax,[ebx+0x28]; push esi; push eax; call 0x1711500; add esp,8` — caller
cleans 8 in both, independently confirming `__cdecl`.

---

## 7. `IsFighterRole` — full role enum

"`IsFighterRole`" is **mod-side C++** (`ref/AC4Coop/src/phase1.cpp:3003`), not a game function. The
game data behind it is the field at **entity `+0x9C`**, 3-bit `kind` + 6-bit `role` (bit 3):

```c
kr.raw  = *(const uint32_t*)((const uint8_t*)e + 0x9C);
kr.kind = (int)(kr.raw & 0x7u);
kr.role = (int)((kr.raw >> 3) & 0x3Fu);
```

Mod's set (`phase1.cpp:3020-3025`), 10 values:

```c
switch (role) {
case 1: case 3: case 5: case 6: case 15: case 16: case 17: case 23: case 25: case 28:
    return true;
default:
    return false;
}
```

### The enum the values come from — **full, with names**

`EntityDescriptorNPCSubType`, `DW_TAG_enumeration_type` DIE `0x2BAEC3`, `size=4`, **31 enumerators**,
compilation unit 12 of the PS3 debug ELF (transcribed from `ops/PS3-P1-RESULTS.md`, which records the
DIE; re-quoted here verbatim):

```
 0 All                    1 Templar                2 Peasant
 3 Thief                  4 Courtesan              5 Mercenary
 6 Target                 7 CityEventBourgeois     8 CityEventPickpocketeer
 9 CityEventOfficial     10 Orator                11 Horse
12 Nurse                 13 TemplarAchievement    14 Male_Present_Hardsole
15 Assassin              16 Harasser              17 Pirate
18 Lite                  19 Animal                20 Haytham
21 HomesteadNPC          22 Drunk                 23 NavalNPC
24 CartHorse             25 Criminal              26 Dealer
27 NewspaperBoy          28 Vigilantes            29 VaneMarooned
30 ElTiburon
```

| role | name | in fighter set | why |
|---|---|---|---|
| 1 | Templar | yes | armed soldier class |
| 3 | Thief | yes | fights |
| 5 | Mercenary | yes | fights |
| 6 | Target | yes | mission target — fighter by role, **not a template class** |
| 15 | Assassin | yes | fights |
| 16 | Harasser | yes | fights |
| 17 | Pirate | yes | fights |
| 23 | NavalNPC | yes | naval lane |
| 25 | Criminal | yes | fights |
| 28 | Vigilantes | yes | fights |
| 2 | Peasant | no | civilian |
| 4 | Courtesan | no | civilian |
| 11 / 24 | Horse / CartHorse | no | vehicles |
| 12 | Nurse | no | civilian |
| 19 | Animal | no | non-human |
| 7-10 | CityEvent* / Orator | no | ambient event NPCs |
| 13, 14, 18, 20-22, 26, 27, 29, 30 | achievement / presentation / scripted / ambient | no | not combat classes |

The PC binary confirms the packing model at two independent points (`ops/PS3-P1-RESULTS.md:39`):

- `sub_73B4B0`: `(*this & 7) == 3 && (*(_DWORD*)this & 0x1F8) == 8` -> kind 3, role 1 = **Templar**
- `sub_54EC00`: `(*this & 7) == 2 && (*this & 0x1F8) == 0x10` -> kind 2, role 2 = **Peasant**

`0x1F8 >> 3 = 0x3F` -> the 6-bit role field at bit 3, matching the mod's `(raw>>3)&0x3F`.

**Naming status:** the 31 names are read from the PS3 debug ELF's DWARF, and the PC field's identity as
*that* enum is corroborated at roles 1 and 2 only. Roles 3-30 are named by the ELF but not individually
re-confirmed against a PC site — see UNPROVEN.

---

## 8. The call the mod should make — "is entity B hostile to entity A?"

```c
// 32-bit build. Both arguments are ENTITY handles, not faction pointers.
// 0x17114C0 resolves each entity to its faction internally (entity+0xA4).
static bool IsBHostileToA(void *A, void *B)
{
    if (!A || !B) return false;                 // never call with NULL
    if (!fn_resolve_faction(A) || !fn_resolve_faction(B)) return false;
    return fn_is_enemy(A, B) != 0;              // 0x17114C0(A, B): "B in enemies(faction(A))"
}
```

- **Function:** `0x17114C0`, `__cdecl`, `BOOL(void* A, void* B)`.
- **Pass entities.** `0x17114C0` calls `0x133A4C0` on each argument itself. Passing an already-resolved
  faction pointer makes it resolve *the faction object's* `+0xA4` field, which is not the relation
  semantics you want — pass the handle/body pointer the game itself would pass.
- **Direction matters.** `0x17114C0(A,B)` asks only A's enemies list. The predicate is **not proven
  symmetric**. For "either side considers the other hostile", call it both ways and OR.
- **"Friendly" is what a failed resolution looks like.** `v2 && v3 && ...` short-circuits: NULL entity,
  NULL faction, or a handle the map cannot resolve all return **0**, which is bit-identical to "true
  ally". A `HostileOnly` filter therefore *silently keeps* unresolvable bodies as non-hostile. Treat
  `!resolve(A) || !resolve(B)` as **UNKNOWN**, not as "friendly", and log it separately — otherwise a
  bad handle turns into a wrong routing decision with no trace.
- **Faction, not intent.** This is the faction relation table only. It says nothing about AI alert
  state, scripted neutrality ("calm until provoked"), or per-body overrides. A guard in the player's
  faction who is scripted to attack will read as *not hostile* here.
- **Use `0x1711500` for the complement**, not `!0x1711500`: `0x1711500` has an identity fast-path
  (`cmp eax,esi; je`) that makes `A == B` true. `0x17114C0` has no such path, so
  `IsBHostileToA(x,x) == false` and `!IsBHostileToA(x,x) == true` — the two are not exact negations of
  each other for the same-faction case.
- **Owner-based variants** `0x1719FF0` / `0x171A040` answer "entity vs **its owner**", not "entity vs
  the player". Only use them once the owner relationship is known; `0x1719FF0` is literally
  "is the owner an enemy of the entity's faction".
- x86 only. On an x64 build `__cdecl` degrades to the x64 ABI (args in RCX/RDX) and these calls will
  read garbage.

---

## 9. UNPROVEN

1. **`sub_6F6010` (owner getter) was not disassembled this pass.** Its argument position is visible at
   `0x1719FF9` / `0x171A049` (`push esi`, single arg, and `add esp,0xC` covers three pushes), but its
   own prologue/`ret` were not quoted, so its convention is inferred only.
2. **Symmetric-hostility.** No evidence that the enemies relation is stored in both directions. The
   recommendation is OR-both-directions precisely because this is unproven.
3. **Role names 3-30.** Names come from the PS3 debug ELF DWARF; only roles **1 (Templar)** and
   **2 (Peasant)** are independently confirmed against a PC site (`73B4B0`, `54EC00`). The other 29
   names rest on the ELF + the `(raw>>3)&0x3F` packing agreement.
4. **Whether `+0x9C` role values equal `EntityDescriptorNPCSubType` for every entity class.** Two
   points agree; a third class (e.g. a naval NPC) was not spot-checked.
5. **Stale/freed handles.** `0x19017C0` re-resolves arg0 through the map at `0x4DD5FA0` and
   unconditionally does `lock xadd [esi+4]` on the result. If a caller passes a faction pointer whose
   handle no longer resolves, `esi` would be 0 and the decrement at `0x19017FA` would fault. Not
   exercised — **do not call these with cached pointers across frames without re-validating**.
6. **Entry lifetime/ownership.** The `+0x00` array is read raw; no bounds or magic check exists in
   `0x15DFF10` beyond `count`. A partially written relation array during teardown would be walked
   blindly.
7. **No live probe.** Everything here is static (bytes + capstone). No breakpoint was hit and no
   predicate was called at runtime in this pass.
8. **`+0x04` and `+0x08` of the relation container** are never touched by the search; their meaning
   (capacity / allocator / ref count) is unknown.
