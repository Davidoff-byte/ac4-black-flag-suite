# Guard return-path analysis — `sub_679220` @ 0x00679220

Date: 2026-11-08 (job date) · Author: @medium
Binary: `AC4BFSP.exe` sha256 `bc11ad7924e1eca7363ee86aa3332c05386d0a05896c0b7370131daee9ab5150`
(base 0x400000, no ASLR). Every byte below was read from that file this session; the sha256 was
re-checked in-process before extraction (`pe_probe.PINNED` match, printed `pinned: True`).
Section: `.text`, VA 0x679220 → RVA 0x279220 → file offset 0x278620.

---

## 1. Ground truth: the 84 bytes, disassembled

Decompiled body (`C:\Users\Administrator\ac4-decomp\679220.c`):

```c
// 0x679220  sub_679220  size=84
bool __thiscall sub_679220(void *this)
{
  float v2;
  if ( (*((_WORD *)this + 126) & 7) == 0 )        // +0xFC, word, &7
    return 1;
  if ( (*((_WORD *)this + 126) & 7) == 5 && (*((_BYTE *)this + 21) & 4) == 0 )
    return 0;
  if ( (*((_BYTE *)this + 21) & 2) != 0 )
    return 1;
  v2 = *((float *)this + 1);
  return *(float *)this > v2 || fabs(*(float *)this - v2) <= 0.00050000002;
}
```

Bytes (84, hex): `66 8b 81 fc 00 00 00 66 83 e0 07 75 03 b0 01 c3 66 83 f8 05 75 09 f6 41 15 04 75 03 32 c0 c3
f6 41 15 02 75 29 f3 0f 10 01 f3 0f 10 49 04 0f 2f c1 77 1b f3 0f 5c c1 0f 54 05 10 f1 e4 01 f3 0f 10 0d 60 f1 e3 01
0f 2f c8 73 03 33 c0 c3 b8 01 00 00 00 c3`
Tail after the function: 12 × `cc`, then the next function (`56 8b f1 8b ...`).

capstone 5.0.7, `CS_MODE_32`, decoded 84/84 bytes, end 0x679274:

```
0x00679220  66 8b 81 fc 00 00 00     mov      ax, word ptr [ecx + 0xfc]
0x00679227  66 83 e0 07              and      ax, 7
0x0067922B  75 03                    jne      0x679230
0x0067922D  b0 01                    mov      al, 1
0x0067922F  c3                       ret
0x00679230  66 83 f8 05              cmp      ax, 5
0x00679234  75 09                    jne      0x67923f
0x00679236  f6 41 15 04              test     byte ptr [ecx + 0x15], 4
0x0067923A  75 03                    jne      0x67923f
0x0067923C  32 c0                    xor      al, al
0x0067923E  c3                       ret
0x0067923F  f6 41 15 02              test     byte ptr [ecx + 0x15], 2
0x00679243  75 29                    jne      0x67926e
0x00679245  f3 0f 10 01              movss    xmm0, dword ptr [ecx]
0x00679249  f3 0f 10 49 04           movss    xmm1, dword ptr [ecx + 4]
0x0067924E  0f 2f c1                 comiss   xmm0, xmm1
0x00679251  77 1b                    ja       0x67926e
0x00679253  f3 0f 5c c1              subss    xmm0, xmm1
0x00679257  0f 54 05 10 f1 e4 01     andps    xmm0, xmmword ptr [0x1e4f110]
0x0067925E  f3 0f 10 0d 60 f1 e3 01  movss    xmm1, dword ptr [0x1e3f160]
0x00679266  0f 2f c8                 comiss   xmm1, xmm0
0x00679269  73 03                    jae      0x67926e
0x0067926B  33 c0                    xor      eax, eax
0x0067926D  c3                       ret
0x0067926E  b8 01 00 00 00           mov      eax, 1
0x00679273  c3                       ret
```

Return semantics, read off the bytes:

| site | instruction | registers written | return convention |
|---|---|---|---|
| 0x67922D | `mov al, 1` | **AL only** (EAX[31:8] preserved) | `ret` (C3) |
| 0x67923C | `xor al, al` | **AL only** (EAX[31:8] preserved) | `ret` (C3) |
| 0x67926B | `xor eax, eax` | full EAX | `ret` (C3) |
| 0x67926E | `mov eax, 1` | full EAX | `ret` (C3) |

* **No `ret n` anywhere** in the function → no callee stack cleanup, no stack arguments.
  `__thiscall`, one argument in ECX, plain `ret`. Hence a `mov eax,1; ret` substitute returns to the
  correct caller frame.
* No path touches ECX, EDX, EBX, ESI, EDI, or the stack. Only EAX, flags, and (on the float path)
  XMM0/XMM1.
* The 7-byte prologue `66 8B 81 FC 00 00 00` is one complete instruction ending exactly at 0x679227 —
  the detour's split point is instruction-aligned.

---

## 2. Callers

Binary side: exactly **15 direct `E8 rel32` call sites** target 0x679220 in `.text` (brute-force scan of
every `E8` in `.text`, each relative target recomputed; script printed `15 direct call sites`).
For all 15 the instruction at `site+5` was disassembled independently (each `call` is a 5-byte
instruction, so `site+5` is a guaranteed instruction boundary).

**Result: 15/15 callers execute `84 c0` = `test al, al` as the first branch condition after the call.**
Not one caller reads EAX[31:8]. (At 0x66E36B the next *opcode* is a scheduled `movss xmm2,[0x1e3d7b4]`,
which does not touch flags; `test al,al` follows at 0x66E378.)

| # | call VA | decomp source | caller's condition | instructions after call |
|---|---|---|---|---|
| 1 | 0x0049775E | `497750.c:7` | `!(u8)sub_679220(v1+224)` | `test al,al` / `jne 0x49777c` |
| 2 | 0x0049778F | `497780.c:7` | `(u8)sub_679220(v1+224)` | `test al,al` / `jne 0x4977bf` |
| 3 | 0x0049C2A8 | `49C250.c:31` | `LOBYTE(v3) = sub_679220(v6+224)` | `test al,al` / `jne 0x49c2d6` |
| 4 | 0x0049C2F8 | `49C2E0.c:9` | `!(u8)sub_679220(v1+224)` | `test al,al` / `jne 0x49c316` |
| 5 | 0x004ADBA3 | `4ADB40.c:26` | `result = sub_679220(v6+224)` | `test al,al` / `jne 0x4add02` |
| 6 | 0x004ADC7C | `4ADB40.c:52` | `result = sub_679220(v5+224)` | `test al,al` / `jne 0x4add02` |
| 7 | 0x0066E36B | `66E2D0.c:51` | `(u8)sub_679220(v10+224)` | `movss xmm2,…` ; `test al,al` / `jne 0x66e46e` |
| 8 | 0x0073426A | `734240.c:7` | `sub_679220(this+112)` | `test al,al` / `jne 0x73428e` |
| 9 | 0x007342DA | `7342B0.c:7` | `sub_679220(this+112)` | `test al,al` / `jne 0x7342f6` |
| 10 | 0x00734437 | `734420.c:4` \| `734460.c:4` \| `7344A0.c:4` | `sub_679220(this+56)` | `test al,al` / `jne 0x73444d` |
| 11 | 0x00734477 | ″ | ″ | `test al,al` / `jne 0x73448d` |
| 12 | 0x007344B7 | ″ | ″ | `test al,al` / `jne 0x7344cd` |
| 13 | 0x007364E0 | `736410.c:41` | `if ( sub_679220(this+224) …` | `test al,al` / `jne 0x73651c` |
| 14 | 0x00739927 | `7398E0.c:39` | `sub_679220(&v4[14])` | `test al,al` / `jne 0x73994b` |
| 15 | 0x00739B88 | `739B30.c:40` | `sub_679220(this+14)` | `test al,al` / `jne 0x739bb1` |

Representative excerpts (binary first, then the decompiled line it corresponds to):

```
00497750  56                 push esi
00497751  8b 71 28           mov  esi, dword ptr [ecx + 0x28]
00497754  85 f6              test esi, esi
00497756  74 24              je   0x49777c
00497758  8d 8e e0 00 00 00  lea  ecx, [esi + 0xe0]      ; this = obj+0xE0  ("+224")
0049775E  e8 bd 1a 1e 00     call 0x679220
00497763  84 c0              test al, al                ; <-- reads AL only
00497765  75 15              jne  0x49777c
00497767  8a 86 dc 00 00 00  mov  al, byte ptr [esi + 0xdc]
...
00497774  8d 86 c8 01 00 00  lea  eax, [esi + 0x1c8]     ; caller's own EAX is reloaded
0049777C  33 c0              xor  eax, eax
```
(`497750.c:7`: `if ( v1 && !(unsigned __int8)sub_679220(v1 + 224) && (*(_BYTE *)(v1 + 220) & 0x10) != 0 )`)

```
00734431  8d 8e e0 00 00 00  lea  ecx, [esi + 0xe0]
00734437  e8 e4 3d f4 ff     call 0x679220
0073443C  84 c0              test al, al                ; <-- reads AL only
0073443E  75 0d              jne  0x73444d
00734440  5f                 pop  edi
00734441  8d 8e e0 00 00 00  lea  ecx, [esi + 0xe0]     ; ECX reloaded, not reused
00734447  5e                 pop  esi
00734448  e9 43 3d f4 ff     jmp  0x678190
0073444D  8b 16              mov  edx, dword ptr [esi]  ; vtable load happens on BOTH paths, after the test
```
(`734420.c:4` / `734460.c:4` / `7344A0.c:4`: `if ( (*(_BYTE *)(this + 55) & 0x10) == 0 || sub_679220(this + 56) )`)

```
00739B82  8d 8e e0 00 00 00  lea  ecx, [esi + 0xe0]
00739B88  e8 93 fd ff ff     call 0x679220
00739B8D  84 c0              test al, al
00739B8F  75 20              jne  0x739bb1
```
(`739B30.c:40`: `if ( sub_679220(this + 14) || (*((_BYTE *)this + 220) & 0x10) == 0 )`)

---

## 3. VERDICT

**SAFE — for the return path.** `mov eax,1; ret` is provably equivalent to the original at the point
the guard fires, *for every caller in the binary*.

Reason, item by item, against the four things the question asked:

1. **Full 32-bit EAX vs AL — no divergence is observable.** The original writes only AL on the two
   early paths (`b0 01` at 0x67922D, `32 c0` at 0x67923C), so EAX[31:8] on those returns is whatever
   the caller left there — i.e. the original gives the caller *no defined* upper bits, and no caller
   may read them. The empirical proof is stronger: all **15/15** call sites branch on `84 c0
   test al,al` immediately after the call. Zero callers read EAX[31:8]; nobody can, because the
   compiler emitted byte tests everywhere. The guard's `mov eax,1` additionally zeroes EAX[31:8],
   which is a subset of "undefined". No caller can distinguish the two.
2. **ECX / EDX side effects — none.** The original's fire path writes neither; the guard does
   `push edx; push ecx` … `pop ecx; pop edx`, so both are restored bit-for-bit. Nothing else in the
   detour writes a general register. At the call sites shown, ECX is re-`lea`-ed from ESI before any
   use (0x4977A5, 0x734441, 0x734481, 0x7344C1) and is volatile in `__thiscall` anyway.
3. **`__thiscall` / callee cleanup — no mismatch.** The original contains only `c3` (`ret`), four
   times, and no `ret n`; the function has no stack arguments, so there is nothing for a callee to
   pop. `mov eax,1; ret` therefore returns to the same return address with the same ESP. The detour's
   own prologue/epilogue is also stack-balanced: `push edx; push ecx; push ecx` = 12 bytes, `call`
   pushes 4 (callee `ret` pops it), `add esp,4` discards the third push, `pop ecx; pop edx` discards
   the first two → ESP identical to entry. (This arithmetic also implies `OnIntercept` is `__cdecl`
   with exactly **one** stack argument — see UNPROVEN.)
4. **For the logged hit specifically, the value is identical even without the argument above.**
   Log shows `fc=0600`; the prologue computes `0x0600 & 7 == 0`, which in the original takes the
   `jne` *not-taken* path at 0x67922B and returns `1` via `mov al,1`. The guard returned `1`. The
   returned value equals what the original would have produced for that object.

Consequence: the 2026-11-08 execute fault is **not** a return-value or stack-return-path divergence.

### Where the fault address actually points

`0x07E08366` is the little-endian dword formed by the four bytes at **0x679227**:

```
0x00679227  66 83 e0 07   and ax, 7        -> LE u32 == 0x07E08366
```

That is an exact match, not an approximation. `0x679227` is precisely the detour's **resume VA** — the
address the trampoline is supposed to *jump to* after replaying the 7 stolen bytes.

Therefore the strongest supported reading of the crash is: control reached the trampoline's final
continuation jump and that jump **dereferenced 0x679227 as a data pointer** instead of branching to
it — i.e. code equivalent to `jmp dword ptr [0x679227]` (encoding `FF 25 27 92 67 00`) where
`E9 <rel32>` was needed. `*(u32*)0x679227 == 0x07E08366` → jump outside every module → execute fault
at exactly the reported address. A correct `jmp 0x679227` would have landed inside `.text` and no such
fault could occur at that address.

Corollary (deduction, not measurement): the crash path did **not** take `mov eax,1; ret`. Once the
fire stub returns, no trampoline code runs, so the fault could not be reached. The logged hit must
therefore have been an *allow* (OnIntercept returned 0 → `jne fired` not taken → `jmp [trampoline]`
→ trampoline → bad continuation jump). That is consistent with the log line's wording ("null target"
describing the object at the site) and with exactly one logged hit followed immediately by the fault.

---

## 4. UNPROVEN (stated as hypotheses, not facts)

1. **The trampoline's continuation-jump encoding.** `0x07E08366 == *(u32*)0x679227` is *verified
   arithmetic*; the claim that the guard emitted `jmp [0x679227]` rather than `jmp 0x679227` is a
   **hypothesis** consistent with the fault address. Settling it requires reading
   `ref\AC4Coop\src\action_guard.cpp`'s trampoline emitter (not read in this job) and dumping the
   trampoline bytes at runtime — a 12-byte buffer would show `E9 …` (correct) or `FF 25 27 92 67 00`
   (this hypothesis). **This is the one check that would close the case, and it was not performed.**
2. **`OnIntercept`'s signature/calling convention.** Inferred from the detour's stack arithmetic
   (one `__cdecl` argument). Its actual declaration, and whether it preserves EBX/ESI/EDI, were not
   read. If it violated the ABI on a callee-saved register, that would be a separate defect — but it
   cannot explain a fault *at 0x07E08366*.
3. **`OnIntercept` returning 0 for that hit.** Deduced from "the trampoline path must have executed",
   not observed. The log line does not record the decision.
4. **The detour's write to 0x679220 and thread safety.** Whether the 7-byte patch was installed while
   another thread was inside the function, and whether the trampoline buffer was committed
   (`VirtualProtect PAGE_EXECUTE_READWRITE` / `FlushInstructionCache`) correctly, were not examined.
   Neither would produce a fault at 0x07E08366 (a wrong *data* dereference), but they can produce
   unrelated crash classes.
5. **Address 0x07E08366 is unmapped.** Taken from the crash report in the dispatch ("outside all
   modules"); I did not verify the module map of the crashed process.
6. **No indirect call sites.** The scan covered `E8 rel32` only; a `call [mem]` through a vtable or
   function-pointer table to 0x679220 would not be found by that scan. The 15 direct sites account
   for all *direct* callers; completeness w.r.t. indirect callers is unproven (the earlier absolute-
   dword scan for 0x00679220 in `.text` printed a count that was truncated from my captured output,
   so I am not asserting it here).
7. **Float-path callers.** Only the early-return paths were analysed. The guard does not intercept the
   tail paths (0x679245–0x679273), so behaviour there is untouched by construction.

---

## 5. Reproduction of the disassembly

```
py -3.14 ops/tools/pe_probe.py 0x679220 84 --bytes
```
prints (verified this session; single line, wrapped here only for the page):
```
exe: D:\SteamLibrary\steamapps\common\Assassin's Creed IV Black Flag\AC4BFSP.exe
sha256: bc11ad7924e1eca7363ee86aa3332c05386d0a05896c0b7370131daee9ab5150
va 0x679220  rva 0x279220  section .text  file 0x278620
66 8b 81 fc 00 00 00 66 83 e0 07 75 03 b0 01 c3 66 83 f8 05 75 09 f6 41 15 04 75 03 32 c0 c3 f6 41 15 02 75 29 f3 0f 10 01 f3 0f 10 49 04 0f 2f c1 77 1b f3 0f 5c c1 0f 54 05 10 f1 e4 01 f3 0f 10 0d 60 f1 e3 01 0f 2f c8 73 03 33 c0 c3 b8 01 00 00 00 c3
```
Caller scan: brute-force every `E8` in `.text`, keep those whose `VA+5+rel32 == 0x679220` → 15 sites;
disassemble from `site+5` (guaranteed boundary) → `84 c0` (`test al,al`) at all 15.
