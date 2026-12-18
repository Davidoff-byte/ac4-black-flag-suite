# verify-00C4F2A0 — is `0x00C4F2A0` a real function entry?

Status: RESOLVED. Verdict **(a) real function entry, unit valid, call site fine**.
Binary: `D:\SteamLibrary\steamapps\common\Assassin's Creed IV Black Flag\AC4BFSP.exe`
(IDB `AC4BFSP.exe.i64`, imagebase `0x400000`, IDA Pro 9.3 via idalib MCP).
All byte reads below are literal `get_bytes` output from that IDB; no values were inferred.

---

## 1. Raw bytes — what is before and at `0x00C4F2A0`

Dump 1 (`get_bytes(0x00C4F230, 0x80)`), region of interest `0x00C4F270`–`0x00C4F29F`:

```
0x00C4F270: 8B 45 08 8A 4D FF 5B 5F 88 08 5E 8B E5 5D C2 04
0x00C4F280: 00 8D 49 00 0A F2 C4 00 25 F2 C4 00 00 01 00 01
0x00C4F290: 01 01 01 01 00 00 01 01 01 01 00 CC CC CC CC
0x00C4F2A0: 53 8B DC 83 EC 08 83 E4 F0 83 C4 04 55 8B 6B 04
0x00C4F2B0: 89 6C 24 04 8B EC 83 EC 28 56 57 8B 7B 08 8B 47
0x00C4F2C0: 04 50 8B F1 E8 A7 2E FF FF C7 06 A4 BD 5D 02 8A
0x00C4F2D0: 8F C4 00 00 00 88 8E 88 00 00 00 66 8B 97 C6 00
```

Decoded (instruction boundaries confirmed by IDA, see §2):

```
0x00C4F270  8B 45 08        mov  eax, [ebp+8]
0x00C4F273  8A 4D FF        mov  cl, [ebp-1]
0x00C4F276  5B              pop  ebx
0x00C4F277  5F              pop  edi
0x00C4F278  88 08           mov  [eax], cl
0x00C4F27A  5E              pop  esi
0x00C4F27B  8B E5           mov  esp, ebp
0x00C4F27D  5D              pop  ebp
0x00C4F27E  C2 04 00        ret  4          <-- previous function ends here
0x00C4F281  8D 49 00        lea  ecx, [ecx+0]   (3-byte alignment NOP)
0x00C4F284  0A F2 C4 00     dd 0x00C4F20A      <-- jump-table entries (data)
0x00C4F288  25 F2 C4 00     dd 0x00C4F225
0x00C4F28C  00 01 00 01 01 01 01 01 01 00 00 01 01 01 01 00   <-- 16-byte byte table (data)
0x00C4F29C  CC CC CC CC     int3 padding (4 bytes)
0x00C4F2A0  53              push ebx                  <-- ENTRY
```

So the 16 bytes immediately before the address are `... 0xC2 0x04 0x00` + `0x8D 0x49 0x00` +
2 dwords + a 16-byte table + `CC CC CC CC`. The **immediately preceding 4 bytes are `CC CC CC CC`**,
and the last *code* before that is `ret 4` at `0x00C4F27E`. That is textbook end-of-function
padding to a 16-byte boundary.

Prologue at `0x00C4F2A0` (canonical MSVC aligned-frame prologue, not `55 8B EC`):

```
0x00C4F2A0  53              push ebx
0x00C4F2A1  8B DC           mov  ebx, esp
0x00C4F2A3  83 EC 08        sub  esp, 8
0x00C4F2A6  83 E4 F0        and  esp, 0FFFFFFF0h
0x00C4F2A9  83 C4 04        add  esp, 4
0x00C4F2AC  55              push ebp
0x00C4F2AD  8B 6B 04        mov  ebp, [ebx+4]        ; [ebx+4] = return address
0x00C4F2B0  89 6C 24 04     mov  [esp+4], ebp        ; rebuild {dummy ebp, retaddr, arg1}
0x00C4F2B4  8B EC           mov  ebp, esp
0x00C4F2B6  83 EC 28        sub  esp, 28h
0x00C4F2B9  56              push esi
0x00C4F2BA  57              push edi
0x00C4F2BB  8B 7B 08        mov  edi, [ebx+8]        ; [ebx+8] = arg1 (after retaddr at [ebx+4])
0x00C4F2BE  8B 47 04        mov  eax, [edi+4]
0x00C4F2C1  50              push eax
0x00C4F2C2  8B F1           mov  esi, ecx            ; ecx = this
0x00C4F2C4  E8 A7 2E FF FF  call sub_C42170
0x00C4F2C9  C7 06 A4 BD 5D 02  mov dword ptr [esi], offset off_25DBDA4   ; vtable store
0x00C4F2CF  8A 8F C4 00 00 00  mov cl, [edi+0C4h]
0x00C4F2D5  88 8E 88 00 00 00  mov [esi+88h], cl
0x00C4F2DB  66 8B 97 C6 00 00 00 mov dx, [edi+0C6h]
0x00C4F2E2  66 89 96 A6 00 00 00 mov [esi+0A6h], dx
...
0x00C4F2E9  8B 07           mov  eax, [edi]
0x00C4F2EB  89 46 2C        mov  [esi+2Ch], eax
```

A vtable store at `[this+0]` plus field copies out of `[edi]` is a **constructor body**, and `ecx`
is `this`. `0x00C4F2A0` therefore starts a real function, and the function *takes one stack
argument* which it treats as a `cinfo`-shaped struct (`[edi+0]`, `[edi+4]`, `[edi+0xC4]`, `[edi+0xC6]`).

## 2. Function end / size

Dump 2 (`get_bytes(0x00C4F570, 0x40)`):

```
0x00C4F570: E8 FB B2 1D 01 83 C4 04 88 86 CD 00 00 00 8A 8F
0x00C4F580: CA 00 00 00 5F 88 8E CE 00 00 00 8B C6 5E 8B
0x00C4F590: 5D 8B E3 5B C2 04 00 CC CC CC CC CC CC CC CC CC
0x00C4F5A0: 53 8B DC 83 EC 08 83 E4 F0 83 C4 04 55 8B 6B 04   (next function)
```

```
0x00C4F58B  8B C6           mov  eax, esi
0x00C4F58D  5E              pop  esi
0x00C4F58E  8B E5           mov  esp, ebp
0x00C4F590  5D              pop  ebp
0x00C4F591  8B E3           mov  esp, ebx        ; undo aligned frame
0x00C4F593  5B              pop  ebx
0x00C4F594  C2 04 00        ret  4
0x00C4F597  CC * 9          int3 padding
0x00C4F5A0  53 ...          next aligned-frame function
```

`0xC4F594 - 0xC4F2A0 = 0x2F4`, plus the 3-byte `ret 4` → end `0xC4F597`,
**size = 0xC4F597 - 0xC4F2A0 = 0x2F7 = 759 bytes**, exactly Job A's unit. The epilogue
(`mov esp, ebp; pop ebp; mov esp, ebx; pop ebx; ret 4`) is the exact inverse of the aligned-frame
prologue and confirms both the one-argument (`ret 4`) and `__thiscall` shape.

## 3. IDA's view

- `lookup_funcs("0x00C4F2A0")` → `{addr: 0xc4de20, name: sub_C4DE20, size: 0x628b}`.
  `sub_C4DE20` spans `0xC4DE20`..`0xC540AB`, so `0xC4F2A0` is **inside** it — Job B is right at the
  function-*ownership* level.
- `lookup_funcs("0x00C4F594")` → also `sub_C4DE20` (same merged function).
- `disasm("0x00C4F2A0")` → `asm.start_ea = 0xc4f2a0`, `asm.name = sub_C4DE20`, and the listing carries
  a **distinct label `sub_C4F2A0` at `0xc4f2a0`**. IDA decodes a fresh prologue there — it is a
  function *chunk/tail* of the merged `sub_C4DE20`, named `sub_C4F2A0`, not the middle of a
  straight-line body.
- `xrefs_to("0x00C4F2A0")` → **8 code xrefs**: `0x4BE12F`, `0x50CC70`, `0x5195B2`, `0x5B720E`,
  `0x79E308`, `0x7B40F0`, `0xC40875` (all outside `sub_C4DE20`), plus `0xC4F607` inside it.

**Reading of the contradiction:** Job A read the bytes (correct); Job B enumerated IDA `func_t`
objects (correct, but a chunk has no `func_t` of its own). The two jobs measured different things.
IDA merged a real entry into a larger function — say that explicitly: `0x00C4F2A0` *is* a real entry
that IDA folded into `sub_C4DE20` as tail chunk `sub_C4F2A0`. Job B's "no function starting there"
is an artifact of that merge, not evidence of a mid-function jump.

## 4. Call site

`ref/AC4Coop/src/phase1.cpp:1811`, inside `ConstructGhostBody` (starts line 1776):

```cpp
1777:  __declspec(align(16)) unsigned char cinfo[0xD0];   // hkpRigidBodyCinfo read via aligned SSE
1778:  memset(cinfo, 0, sizeof(cinfo));
1783:  *(void**)(cinfo + 0x04) = shape;   // shape (shared, refcounted by base ctor)
1795:  *(float*)(cinfo + 0x10) = tm.M41;
...
1803:  *(unsigned char*)(cinfo + 0xB4) = 5;          // motionType = keyframed
1804:  *(float*)(cinfo + 0xB8) = 1200000.0f;          // mass
1805:  void* body = HavokAlloc(0x220);
1809:  *(unsigned short*)((char*)body + 0x04) = 0x220;  // memSizeAndFlags
1811:  Hook::CallClassMethod<void, void*, void*>(0x00C4F2A0, body, cinfo);
```

`Hook.h:22-26`:

```cpp
template <typename Ret, typename C, typename... Args>
Ret CallClassMethod(unsigned long address, C self, Args... args)
{
    return (reinterpret_cast<Ret(__thiscall*)(C, Args...)>(address))(self, args...);
}
```

Matching:
- `__thiscall` → `ecx = body`. Callee does `mov esi, ecx` then `mov [esi], off_25DBDA4` — `ecx` is
  `this`. ✔
- One stack argument `= cinfo`; callee loads it via `mov edi, [ebx+8]` (= arg1) and reads
  `[edi+4]` (the shape written at `cinfo+0x04` on line 1783). ✔
- Callee is `ret 4` — callee-clean, exactly one stack dword. ✔ `__thiscall` with one arg emits
  `ret 4`. Arity and convention agree.
- `body` is a 0x220-byte buffer, zeroed, with `memSizeAndFlags = 0x220` at `+4`; the ctor stores a
  vtable at `+0` and writes `+0x2C`, `+0x88`, `+0xA6`. All inside 0x220. ✔
- `cinfo` is 0xD0 bytes, 16-aligned; the callee reads `0x00..0xC7`, inside the buffer. ✔

The call is legitimate: right address, right convention, right arity, right buffer shapes.

## 5. Verdict

**(a) Real function entry; the unit `00C4F2A0` (size 759) is valid; the call site at
`phase1.cpp:1811` is correct and is NOT a `0x00FB3220`-class mid-function jump.**

- Job A's byte report is confirmed to the byte, including `ret 4` and end `0xC4F597` (= +0x2F7 = 759).
- Job B's "resolves inside `sub_C4DE20`" is also true, but that is IDA function-merge metadata, not
  code layout. The bytes show `ret 4` + jump table + `CC CC CC CC` before the address and a full
  aligned-frame prologue at it.
- The `0x00FB3220` bug at `phase1.cpp:7833` is unrelated to this call and must not be "fixed" by
  analogy here.

## UNPROVEN

- The full 759-byte body was **not** disassembled instruction-by-instruction. Verified: the prologue
  (22 instructions), the epilogue, both boundary byte runs, and 8 call xrefs. Whether the body
  contains an early internal `ret`/overlapping data jump is unverified.
- The name `HavokBodyCtorFromCinfo` is a semantic label, not a symbol. Proven only: it stores
  `off_25DBDA4` at `[this+0]` and copies `[arg+0]`, `[arg+4]`, `[arg+0xC4]`, `[arg+0xC6]` — a
  constructor-like body taking a `cinfo`. The exact Havok class is not proven.
- The mapping of `cinfo` offsets `0xC0/0xC4/0xC6` to real `hkpRigidBodyCinfo` fields is not checked
  against Havok headers. The caller zero-fills all 0xD0 bytes and sets `+0x04`, `+0xB4`, `+0xB8`, so
  the extra reads are in-bounds (no crash), but their semantic correctness is unverified.
- `call sub_C42170` (`0xC42170`) returns "Not a function" from `lookup_funcs` — the same
  chunk/merge quirk class. It is an *original binary* call, not injected code, and was not
  investigated; if a later job reports it as a mid-function target, that is the identical metadata
  artifact, not necessarily a bug.
- Whether the caller's `__thiscall` cast matches MSVC's exact arg-home layout for this aligned-frame
  prologue is verified only by arity (`ret 4`) and by `ecx`/arg1 use — not by an executed probe.
