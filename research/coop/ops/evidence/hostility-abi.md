# Hostility / ally predicate ABI — exact calling conventions

Target: `AC4BFSP.exe`, sha256 `bc11ad7924e1eca7363ee86aa3332c05386d0a05896c0b7370131daee9ab5150`,
image base `0x400000`, no ASLR, **PE32 / x86 32-bit** (COFF `OptionalHeader` size 224, `ImageBase`
0x400000, `.text` sva 0x1000 / vs 0x1A389F2 / raw 0x400 / rs 0x1A38A00).

Method (static, offline): raw bytes were read from the exe at `file = .text.ra + (VA - base - .text.sva)`
and disassembled with capstone (`CS_ARCH_X86, CS_MODE_32`) from the VA; the run was refused unless the
sha256 equalled the pinned hash. Function sizes were taken from the first line of each
`C:\Users\Administrator\ac4-decomp\<VA>.c` and independently confirmed by the fact that the last `ret`
byte lands exactly at `VA + size - 1` in every case.

---

## 1. `sub_17114C0` — "B ∈ enemies(A)"

- **VA** 0x17114C0 · **size 64** (`// 0x17114C0 sub_17114C0 size=64`) · section `.text`
- Decomp: `BOOL __cdecl sub_17114C0(int a1, int a2)`

Raw bytes:

```
55 8b ec 8b 45 08 56 50 e8 f3 8f c2 ff 8b 4d 0c 51 8b f0 e8 e8 8f c2 ff 83 c4 08
85 f6 74 1c 85 c0 74 18 8d 56 14 52 50 8b ce e8 d1 02 1f 00 84 c0 74 08 b8 01 00
00 00 5e 5d c3 33 c0 5e 5d c3
```

Argument loads (stack only, no ECX read at entry):

```
0x17114C0  push ebp
0x17114C1  mov  ebp, esp
0x17114C3  mov  eax, dword ptr [ebp + 8]     ; arg0  -> stack
0x17114C6  push esi
0x17114C7  push eax
0x17114C8  call 0x133A4C0                     ; resolve(arg0)
0x17114CD  mov  ecx, dword ptr [ebp + 0xc]    ; arg1  -> stack (ECX WRITTEN here, not read)
0x17114D0  push ecx
0x17114D1  mov  esi, eax
0x17114D3  call 0x133A4C0                     ; resolve(arg1)
0x17114D8  add  esp, 8                        ; callee-of-callee is cdecl here (caller cleans)
```

Epilogue (both exits are bare `ret`, no immediate, no `ret N`):

```
0x17114F8  pop esi
0x17114F9  pop ebp
0x17114FA  ret
...
0x17114FD  pop esi
0x17114FE  pop ebp
0x17114FF  ret
```

Real call site — `sub_10320C0` @ `0x1032130` (decomp `10320C0.c:18`:
`result = sub_17114C0(*(this + 30), v4);`):

```
0x1032130  mov edx, dword ptr [edi + 0x78]
0x1032133  push esi                 ; arg1
0x1032134  push edx                 ; arg0
0x1032135  call 0x17114C0
0x103213A  add esp, 8               ; CALLER cleans 8 bytes
```

- **ECX at entry: not read.** The only `mov ecx, ...` is an internal scratch write (0x17114CD) and the
  `mov ecx, esi` at 0x17114E8 which sets up the *inner* `sub_19017C0` call. Nothing consumes an
  incoming ECX (no `mov x,[ebp-..]`/`push ecx` before it is written) ⇒ **not thiscall**.
- **Convention: `__cdecl`, 2 stack arguments, caller-cleans (`add esp, 8`), returns 0/1 in EAX.**

**Exact C type:**

```c
typedef BOOL (__cdecl *fn_is_enemy_t)(void *a, void *b);   // 32-bit build only
// arg0 -> [esp+4] on entry ([ebp+8] after prologue)
// arg1 -> [esp+8] on entry ([ebp+0xC])
// return -> EAX, exactly 0 or 1 (`xor eax,eax` / `mov eax,1`); callers test AL
```

---

## 2. `sub_1711500` — same faction ∨ ally

- **VA** 0x1711500 · **size 68** (`size=68`) · section `.text`
- Decomp: `BOOL __cdecl sub_1711500(int a1, int a2)`

Raw bytes:

```
55 8b ec 8b 45 08 56 50 e8 b3 8f c2 ff 8b 4d 0c 51 8b f0 e8 a8 8f c2 ff 83 c4 08
85 f6 74 20 85 c0 74 1c 3b c6 74 10 8d 56 0c 52 50 8b ce e8 8d 02 1f 00 84 c0 74
08 b8 01 00 00 00 5e 5d c3 33 c0 5e 5d c3
```

Argument loads:

```
0x1711500  push ebp
0x1711501  mov  ebp, esp
0x1711503  mov  eax, dword ptr [ebp + 8]      ; arg0 (stack)
0x1711506  push esi
0x1711507  push eax
0x1711508  call 0x133A4C0
0x171150D  mov  ecx, dword ptr [ebp + 0xc]     ; arg1 (stack; ECX written, not read)
0x1711510  push ecx
0x1711511  mov  esi, eax
0x1711513  call 0x133A4C0
0x1711518  add  esp, 8
...
0x1711523  cmp  eax, esi                       ; identity fast-path
```

Epilogue (bare `ret` on both paths):

```
0x171153C  pop esi
0x171153D  pop ebp
0x171153E  ret
...
0x1711541  pop esi
0x1711542  pop ebp
0x1711543  ret
```

Real call site — `sub_1055AF0` @ `0x1055B14` (decomp `1055AF0.c:11`:
`...(unsigned __int8)sub_1711500(*(this + 10), v3)`):

```
0x1055B0F  mov  eax, dword ptr [ebx + 0x28]
0x1055B12  push esi                  ; arg1
0x1055B13  push eax                  ; arg0
0x1055B14  call 0x1711500
0x1055B19  add  esp, 8               ; caller cleans 8
```

- **ECX at entry: not read** (only the internal `mov ecx, esi` @ 0x171152C before `sub_19017C0`).
- **Convention: `__cdecl`, 2 stack args, caller-cleans, returns 0/1 in EAX.**

**Exact C type:**

```c
typedef BOOL (__cdecl *fn_same_faction_or_ally_t)(void *a, void *b);  // 32-bit build only
// arg0 -> [esp+4] / [ebp+8]   arg1 -> [esp+8] / [ebp+0xC]   ret -> EAX (0|1)
```

---

## 3. `sub_1719FF0` — entity is enemy of owner

- **VA** 0x1719FF0 · **size 72** (`size=72`) · section `.text`
- Decomp: `BOOL __cdecl sub_1719FF0(int a1)`

Raw bytes:

```
55 8b ec 56 8b 75 08 57 56 e8 12 c0 fd fe 56 8b f8 e8 ba 04 c2 ff 57 8b f0 e8 b2
04 c2 ff 83 c4 0c 85 f6 74 1d 85 c0 74 19 8d 4e 14 51 50 8b ce e8 9b 77 1e 00 84
c0 74 09 5f b8 01 00 00 00 5e 5d c3 5f 33 c0 5e 5d c3
```

Argument loads (single argument):

```
0x1719FF0  push ebp
0x1719FF1  mov  ebp, esp
0x1719FF3  push esi
0x1719FF4  mov  esi, dword ptr [ebp + 8]      ; the ONLY incoming argument (stack)
0x1719FF7  push edi
0x1719FF8  push esi
0x1719FF9  call 0x6F6010                      ; owner = get_owner(arg0)
0x1719FFE  push esi
0x1719FFF  mov  edi, eax
0x171A001  call 0x133A4C0                     ; resolve(arg0)
0x171A006  push edi
0x171A007  mov  esi, eax
0x171A009  call 0x133A4C0                     ; resolve(owner)
0x171A00E  add  esp, 0xc                      ; 3 pushed dwords
```

Epilogue (bare `ret`, note `edi` restored before `eax` is set):

```
0x171A029  pop edi
0x171A02A  mov  eax, 1
0x171A02F  pop esi
0x171A030  pop ebp
0x171A031  ret
...
0x171A032  pop edi
0x171A033  xor  eax, eax
0x171A035  pop esi
0x171A036  pop ebp
0x171A037  ret
```

Real call sites (`10964F0.c:40`, `102C920.c:25`):

```
0x1096546  push esi
0x1096547  call 0x1719FF0
0x109654C  add  esp, 4               ; caller cleans 4
...
0x102C98D  push esi
0x102C98E  call 0x1719FF0
0x102C993  add  esp, 0x10            ; this one cleans 4 for our call + 12 from an earlier push trio
```

- **ECX at entry: not read** (ECX first touched at 0x171A01E `mov ecx, esi`, purely to set up
  `sub_19017C0`).
- **Convention: `__cdecl`, 1 stack argument, caller-cleans, returns 0/1 in EAX.**

**Exact C type:**

```c
typedef BOOL (__cdecl *fn_is_enemy_of_owner_t)(void *entity);   // 32-bit build only
// arg0 -> [esp+4] / [ebp+8]   ret -> EAX (0|1)
```

---

## 4. `sub_171A040` — entity is ally of owner

- **VA** 0x171A040 · **size 76** (`size=76`) · section `.text`
- Decomp: `BOOL __cdecl sub_171A040(int a1)`

Raw bytes:

```
55 8b ec 56 8b 75 08 57 56 e8 c2 bf fd fe 56 8b f8 e8 6a 04 c2 ff 57 8b f0 e8 62
04 c2 ff 83 c4 0c 85 f6 74 21 85 c0 74 1d 3b c6 74 10 8d 4e 0c 51 50 8b ce e8 47
77 1e 00 84 c0 74 09 5f b8 01 00 00 00 5e 5d c3 5f 33 c0 5e 5d c3
```

Argument loads (single argument):

```
0x171A040  push ebp
0x171A041  mov  ebp, esp
0x171A043  push esi
0x171A044  mov  esi, dword ptr [ebp + 8]      ; the ONLY incoming argument (stack)
0x171A047  push edi
0x171A048  push esi
0x171A049  call 0x6F6010                      ; owner = get_owner(arg0)
0x171A04E  push esi
0x171A04F  mov  edi, eax
0x171A051  call 0x133A4C0
0x171A056  push edi
0x171A057  mov  esi, eax
0x171A059  call 0x133A4C0
0x171A05E  add  esp, 0xc
0x171A069  cmp  eax, esi                       ; identity fast-path (same object = ally)
```

Epilogue (bare `ret`):

```
0x171A07D  pop edi
0x171A07E  mov  eax, 1
0x171A083  pop esi
0x171A084  pop ebp
0x171A085  ret
...
0x171A086  pop edi
0x171A087  xor  eax, eax
0x171A089  pop esi
0x171A08A  pop ebp
0x171A08B  ret
```

Real call site — `sub_13DC2E0` @ `0x13DC30C` (decomp `13DC2E0.c:7`):

```
0x13DC30B  push esi
0x13DC30C  call 0x171A040
0x13DC311  add  esp, 4               ; caller cleans 4
```

Second call site `13DC2E0` variant in `133F630.c:54` / `12F0210.c:257` use the same one-push shape.

- **ECX at entry: not read** (first ECX write is 0x171A072 `mov ecx, esi`, again only for
  `sub_19017C0`).
- **Convention: `__cdecl`, 1 stack argument, caller-cleans, returns 0/1 in EAX.**

**Exact C type:**

```c
typedef BOOL (__cdecl *fn_is_ally_of_owner_t)(void *entity);   // 32-bit build only
// arg0 -> [esp+4] / [ebp+8]   ret -> EAX (0|1)
```

---

## Summary table

| VA | name | args | cleanup | convention | C type |
|---|---|---|---|---|---|
| 0x17114C0 | sub_17114C0 | 2 (`a` [esp+4], `b` [esp+8]) | caller `add esp,8` | `__cdecl`, ret | `BOOL(__cdecl*)(void*,void*)` |
| 0x1711500 | sub_1711500 | 2 (`a` [esp+4], `b` [esp+8]) | caller `add esp,8` | `__cdecl`, ret | `BOOL(__cdecl*)(void*,void*)` |
| 0x1719FF0 | sub_1719FF0 | 1 (`entity` [esp+4]) | caller `add esp,4` | `__cdecl`, ret | `BOOL(__cdecl*)(void*)` |
| 0x171A040 | sub_171A040 | 1 (`entity` [esp+4]) | caller `add esp,4` | `__cdecl`, ret | `BOOL(__cdecl*)(void*)` |

No `ret N`, so **no stdcall**. No incoming ECX, so **no thiscall**. All four are plain cdecl
stack-arg functions returning 0/1 in EAX (callers consistently test AL: `test al,al` / `(unsigned __int8)`).

### Crash-safety notes for the C++ side

- The game is **32-bit**. The host module (or injected stub) must be built **x86**; on x64
  `__cdecl` is ignored and args would go in `RCX`/`RDX`, which will not match this code.
- `void*` is a safe cast: the code never dereferences the argument directly — it passes it to
  `sub_133A4C0` (a resolver) and `sub_6F6010` (owner) and only touches `+0x14` / `+0xC` on the
  *resolved* pointers. So any pointer value the game itself would accept is fine.
- `BOOL` (int) return, but only AL is meaningful; declaring `bool` also works because EAX is exactly
  0 or 1. Declaring `char` is safe too (AL is 0/1).

---

## UNPROVEN

1. **Semantic labels per argument** — "A ∈ enemies(B)" / which side is the *subject* is taken from the
   existing decomp + project notes. The register/stack *positions* are proven; the English meaning of
   arg0 vs arg1 is not independently proven here (no live probe, no caller-context trace beyond one site).
2. **NULL behaviour** — the decomp is `v2 && v3 && ...`, implying a NULL argument yields false, but
   `sub_133A4C0` itself was **not** disassembled in this pass. Treat "NULL is safe" as unverified.
3. **`sub_133A4C0` / `sub_6F6010` / `sub_19017C0` conventions** — only inferred from the local call
   shapes (`push` args / `mov ecx, <not-arg>` before `sub_19017C0`). Not verified by their own prologues.
4. **Object types** — `void*` here means "whatever `sub_133A4C0` accepts"; the concrete class / vtable
   layout at `+0x14` and `+0xC` (the containers handed to `sub_19017C0`) was not mapped.
5. **No runtime confirmation.** Everything above is static (bytes + capstone). No breakpoint or live call
   was performed, so a hook that calls these is still unproven until a probe shows a sane 0/1 return.
