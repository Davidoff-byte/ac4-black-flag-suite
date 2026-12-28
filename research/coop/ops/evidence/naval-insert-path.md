# Naval ship list — INSERTION path (inverse of the known removal)

Status: **LOCATED** (insertion), **NOT LOCATED** (entity factory).
Binary: `AC4BFSP.exe.i64` (module `AC4BFSP.exe`, imagebase `0x400000`, **32-bit x86** — note: `mov eax,[ecx+3EEh]`
encodings below are 32-bit, *not* 64-bit; an earlier note that assumed x64 register forms is wrong).
All bodies below were decoded with `get_bytes` because **IDA has no function definitions in these regions**:
`lookup_funcs` returns `"Not a function"` for `0x109B500`, `0x107D1D0`, `0x12353B0`, `0x1348325`, `0x134508A`,
and `decompile` fails (`"Decompilation failed at 0x12353b0"`). Every mnemonic quoted is my decode of the raw
bytes; call targets were computed from the rel32 and cross-checked against `xrefs_to` where possible.

Container recap (proven, re-verified here): list pointer `mgr+0x3E8`, **count `u16` at `mgr+0x3EE`**,
entry stride **0xD0**, **capacity = `*(u32*)(mgr+0x3EC) & 0x3FFF`**.

---

## 1. Every writer of `mgr+0x3EE` in the image

Search method (exhaustive over the encodings that can touch a disp32 `0x3EE` on a struct base):
`find_bytes` for `66 FF 80..8F`, `66 41 FF ..` (not applicable — 32-bit), SIB forms `66 FF 84 24 / 8C 24`,
`66 83 /0 /5`, `66 81 /0 /5`, `66 01`, `66 29`, `66 89`, `66 C7` — each with **every** ModRM `0x80..0xBF`
(mod=10, disp32). Readers: `0F B7` with every ModRM `0x80..0xBF`.

| VA | bytes | decode | role |
|---|---|---|---|
| **0x109B607** | `40 66 89 87 EE 03 00 00` | `inc eax` ; `mov [edi+3EEh], ax` (eax was `movzx`'d from the same field 9 bytes earlier) | **THE INCREMENT — insertion** |
| 0x107D2C2 | `66 01 8F EE 03 00 00` (preceded by `B9 FF FF 00 00`) | `mov ecx,0FFFFh` ; `add [edi+3EEh], cx` | decrement inside the known remover (`sub_107D1D0`) |
| 0x1348325 | `B8 FF FF 00 00` `66 01 86 EE 03 00 00` | `mov eax,0FFFFh` ; `add [esi+3EEh], ax` | decrement inside a compare-and-swap/compact loop |
| 0x13475FD | `66 89 93 EE 03 00 00` (`33 D2` just before) | `mov [ebx+3EEh], dx`, `edx=0` | clear-list path (loops stride **0x10** → different container class sharing the offsets) |
| 0x134760C | `66 89 83 EE 03 00 00` (`33 C0` just before) | `mov [ebx+3EEh], ax`, `eax=0` | same clear-list function, second exit |
| 0x134508A | `66 89 96 EE 03 00 00` | store `dx` | **not examined** (unrelated-looking list; see UNPROVEN) |
| 0x16B4A01 | `66 C7 80 EE 03 00 00 …` | `mov word ptr [eax+3EEh], imm16` | **not examined** (constant store) |

**Result: exactly ONE increment site exists in the image — `0x109B607`.** No `inc word ptr [r+3EEh]`,
no `add word ptr [r+3EEh], 1` (imm8 or imm16), no `66 01` with a positive count, anywhere. Everything else
either decrements (`…,0FFFFh`) or overwrites with a computed value.

---

## 2. The insertion function: `0x109B500`

Reached from a single code xref: `xrefs_to(0x109B500) → { addr: 0x12350C2, type: code }`.
Not defined in the IDB; start confirmed by the padding boundary
(`0x109B4F0: 8B E5 5D C3` `ret`, then 12 × `CC`, then `53 8B DC` at `0x109B500`).

Signature (as compiled): `__thiscall void Add(void* entity /* [ebp+8] */)` — `ecx` = container,
one stack argument. Nothing else is passed.

Quoted body (0x109B500 → 0x109B6D4), annotations mine:

```
109B500  53                     push  ebx
109B501  8B DC                  mov   ebx, esp
109B503  83 EC 08               sub   esp, 8
109B506  83 E4 F0               and   esp, 0FFFFFFF0h
109B509  83 C4 04               add   esp, 4
109B50C  55                     push  ebp
109B50D  8B 6B 04               mov   ebp, [ebx+4]
109B510  89 6C 24 04            mov   [esp+4], ebp
109B514  8B EC                  mov   ebp, esp
109B516  81 EC E8 00 00 00      sub   esp, 0E8h
109B51C  56 57                  push  esi ; push edi
109B51E  0F B7 B9 EE 03 00 00   movzx edi, word ptr [ecx+3EEh]      ; count
109B525  33 D2                  xor   edx, edx                      ; i = 0
109B527  89 4D F4               mov   [ebp-0Ch], ecx               ; this
109B52A  85 FF                  test  edi, edi
109B52C  74 26                  jz    109B554
109B52E  8B B1 E8 03 00 00      mov   esi, [ecx+3E8h]             ; list
109B534  8B 0E                  mov   ecx, [esi]                  ; entry.hc
109B536  8B 41 08               mov   eax, [ecx+8]
109B539  8B 09                  mov   ecx, [ecx]                  ; entity = *(void**)hc
109B53B  C1 F8 1F               sar   eax, 1Fh
109B53E  23 C8                  and   ecx, eax
109B540  3B 4B 08               cmp   ecx, [ebx+8]                ; == arg ?
109B543  0F 84 3E 02 00 00      jz    109B787                     ; already present -> tail at 0x109B787
109B549  42                     inc   edx
109B54A  81 C6 D0 00 00 00      add   esi, 0D0h
109B550  3B D7                  cmp   edx, edi
109B552  72 E0                  jb    109B52E
109B554  8D 8D 20 FF FF FF      lea   ecx, [ebp-0E0h]             ; temp entry (0xD0 bytes)
109B55A  E8 81 1C 1F 00         call  128D1E0                     ; temp ctor (no args)
109B55F  8B 43 08               mov   eax, [ebx+8]                ; arg: entity
109B562  85 C0                  test  eax, eax
109B564  74 08                  jz    109B56E
109B566  8B 80 C8 00 00 00      mov   eax, [eax+0C8h]             ; entity -> ref object
109B56C  EB 05                  jmp   109B573
109B56E  B8 8C 5F DD 04         mov   eax, 4DD5F8Ch                ; global null-ref
109B573  89 45 FC               mov   [ebp-4], eax
109B576  83 C0 04               add   eax, 4
109B579  BA 01 00 00 00         mov   edx, 1
109B57E  F0 0F C1 10            lock xadd [eax], edx               ; ++refcount
109B582  8D 45 FC               lea   eax, [ebp-4]
109B585  50                     push  eax
109B586  8D 8D 20 FF FF FF      lea   ecx, [ebp-0E0h]
109B58C  E8 7F 1C 1F 00         call  128D210                     ; temp.hc = handle(entity)
109B591  8B 45 FC               mov   eax, [ebp-4]
109B594  8D 48 04               lea   ecx, [eax+4]
109B597  83 CA FF               or    edx, -1
109B59A  F0 0F C1 11            lock xadd [ecx], edx               ; release temp ref
109B59E  4A                     dec   edx
109B59F  75 14                  jnz   109B5B5
109B5A1  F7 40 08 FF FF FF 00   test  dword ptr [eax+8], 0FFFFFFh
109B5A8  75 0B                  jnz   109B5B5
109B5AA  50                     push  eax
109B5AB  B9 A0 5F DD 04         mov   ecx, 4DD5FA0h
109B5B0  E8 1B DF 96 FF         call  A094D0                      ; delete ref object
109B5B5  8B 7D F4               mov   edi, [ebp-0Ch]               ; this
109B5B8  0F B7 8F EE 03 00 00   movzx ecx, word ptr [edi+3EEh]      ; count
109B5BF  8B 87 EC 03 00 00      mov   eax, [edi+3ECh]              ; capacity dword
109B5C5  25 FF 3F 00 00         and   eax, 3FFFh
109B5CA  41                     inc   ecx
109B5CB  3B C8                  cmp   ecx, eax
109B5CD  76 2A                  jbe   109B5F9                     ; fits
109B5CF  8B C8                  mov   ecx, eax
109B5D1  83 F9 18               cmp   ecx, 18h
109B5D4  73 05                  jae   109B5DB
109B5D6  83 C1 04               add   ecx, 4
109B5D9  EB 0B                  jmp   109B5E6
109B5DB  B8 AB AA AA AA         mov   eax, 0AAAAAAABh
109B5E0  F7 E1                  mul   ecx
109B5E2  D1 EA                  shr   edx, 1                          ; cap / 3
109B5E4  03 CA                  add   ecx, edx                      ; newcap = cap + cap/3
109B5E6  8B 15 E0 5E DD 04      mov   edx, ds:4DD5EE0h               ; allocator
109B5EC  52                     push  edx
109B5ED  51                     push  ecx
109B5EE  8D 8F E8 03 00 00      lea   ecx, [edi+3E8h]                ; &list
109B5F4  E8 27 EA FC FF         call  106A020                        ; grow/realloc list
109B5F9  0F B7 87 EE 03 00 00   movzx eax, word ptr [edi+3EEh]      ; count
109B600  8B 8F E8 03 00 00      mov   ecx, [edi+3E8h]                ; list
109B606  40                     inc   eax
109B607  66 89 87 EE 03 00 00   mov   [edi+3EEh], ax                 ; <<< ++count  (ONLY increment)
109B60B  69 C0 D0 00 00 00      imul  eax, eax, 0D0h
109B611  8D B4 08 30 FF FF FF   lea   esi, [eax+ecx-0D0h]           ; slot = &list[count_old]
109B618  85 F6                  test  esi, esi
109B61A  74 5F                  jz    109B67B
109B61C  8B 95 20 FF FF FF      mov   edx, [ebp-0E0h]                ; temp.hc
109B622  89 16                  mov   [esi], edx                     ; slot+0x00 = handle
109B624  8B 85 20 FF FF FF      mov   eax, [ebp-0E0h]
109B62A  83 C0 04               add   eax, 4
109B62D  B9 01 00 00 00         mov   ecx, 1
109B632  F0 0F C1 08            lock xadd [eax], ecx               ; ++refcount (slot owns a ref)
109B636  8B 95 24 FF FF FF      mov   edx, [ebp-0DCh]
109B63C  89 56 04               mov   [esi+4], edx                   ; slot+0x04
109B642  8B 85 24 FF FF FF      mov   eax, [ebp-0DCh]
109B648  83 C0 04               add   eax, 4
109B64B  B9 01 00 00 00         mov   ecx, 1
109B650  F0 0F C1 08            lock xadd [eax], ecx
109B654  8B 95 28 FF FF FF      mov   edx, [ebp-0D8h]
109B65A  8D 85 30 FF FF FF      lea   eax, [ebp-0D0h]                ; temp+0x10
109B660  50                     push  eax
109B661  8D 4E 10               lea   ecx, [esi+10h]
109B664  89 56 08               mov   [esi+8], edx                   ; slot+0x08
109B667  E8 D4 A1 FA FF         call  1045840                        ; copy sub-object (0xB0 bytes) into slot+0x10
109B66C  8A 4D E0               mov   cl, [ebp-20h]                  ; temp+0xC0
109B66F  88 8E C0 00 00 00      mov   [esi+0C0h], cl
109B675  8A 55 E1               mov   dl, [ebp-1Fh]                  ; temp+0xC1
109B678  88 96 C1 00 00 00      mov   [esi+0C1h], dl
109B67E  8B 43 08               mov   eax, [ebx+8]                   ; entity again
   ...      (acquire ref: [eax+0C8h], lock xadd; falls back to 4DD5F8Ch)
109B6A5  8D 8F 40 04 00 00      lea   ecx, [edi+440h]
109B6AB  E8 90 94 84 00         call  18E4B40                        ; observer/event emit on this+0x440
   ...      (release ref)
109B6C6  8B 43 08               mov   eax, [ebx+8]
109B6C9  50                     push  eax
109B6CA  E8 F3 27 14 00         call  11DDEC2                        ; entity-based query/notify -> al
109B6CF  83 C4 04               add   esp, 4
109B6D2  84 C0                  test  al, al
109B6D4  74 6C                  jz    109B742                        ; second emit with push 0
```

### Where does the class / archetype come from?

**Nowhere in this function.** Exhaustively, the only inputs are:

* `[ebp+8]` — an **entity pointer** (used only as `[entity+0xC8]` to reach its ref object, then stored as a
  handle). There is no class id, no `ClassDescriptor*`, no template pointer, no asset path, no `string`
  argument, and no symbol/name lookup between `0x109B500` and the `++count` at `0x109B607`.
* the **default-constructed temp entry** at `[ebp-0E0h]` (`call 0x128D1E0`, no arguments) — this is what
  supplies slot `+0x04`, `+0x08`, the `0x10..0xBF` sub-object and the `+0xC0/+0xC1` bytes. It is a default,
  never a parameter.

Entry layout observed on write: `+0x00` handle (entity), `+0x04` handle, `+0x08` handle, `+0x10..+0xBF`
sub-object copied by `0x1045840`, `+0xC0`/`+0xC1` bytes. Total 0xD0 — matches the known stride.

### Can a mod call it?

Yes, mechanically: `__thiscall` at `0x109B500`, `ecx` = naval manager (`mgr` as already proven), one stack
arg = an **existing** entity pointer. It will `++refcount`, append, emit an observer event on `this+0x440`,
and early-out (jump to `0x109B787`) if the entity is already a member. It does **not** allocate or create
anything; given a null/garbage entity it dereferences `[entity+0xC8]`, so the entity must be a live object.

---

## 3. The caller, and how the entity arrives

Single xref: `0x12350C2` inside a function at **0x12350A0** (also undefined in the IDB). Bytes:

```
12350A0  55                     push  ebp
12350A1  8B EC                  mov   ebp, esp
12350A3  83 EC 14               sub   esp, 14h
12350A6  53 56                  push  ebx ; push esi
12350A8  8B F1                  mov   esi, ecx                  ; this
12350AA  57                     push  edi
12350AB  8B 7E 0C               mov   edi, [esi+0Ch]            ; world(-ish) object
12350AE  C7 46 10 00 00 00 00   mov   dword ptr [esi+10h], 0
12350B5  8B 87 A4 00 00 00      mov   eax, [edi+0A4h]           ; <<< the entity
12350BB  8B 8F 70 05 00 00      mov   ecx, [edi+570h]           ; <<< the naval manager
12350C1  50                     push  eax
12350C2  E8 39 64 E6 FF         call  109B500                   ; mgr->Add(world+0xA4)
```

`0x12350A0` is itself only reached through a `ret 4` thunk at **0x1236130**
(`E8 6B EF FF FF` → `0x12350A0`; `C2 04 00` → `ret 4`), and that thunk is referenced from **data at
0x26A1610** (a function-pointer/vtable slot).

So the whole insertion route is: vtable slot `0x26A1610` → `0x1236130` → `0x12350A0` →
`0x109B500` → `++mgr+0x3EE`. The entity is read out of the world object (`[world+0xA4h]`); it is **not
built here**.

**Entity factory: NOT LOCATED.** I did not find — and did not trace — the call that constructs the ship
entity itself. What the image shows is only that the list consumes an already-existing entity, and that the
one known producer takes it from a world field.

---

## 4. Verdict

**ENTITY MUST COME FROM THE WORLD — class is NOT choosable at the insertion seam.**

* The only insertion path in the image is `0x109B500`, and its only class-bearing input is a pre-existing
  `entity*`. There is no class id / descriptor / template / asset argument anywhere in it (quoted above).
* Consequently, a ghost ship created by this call is necessarily a **reference to an entity that already
  exists** — i.e. a copy/alias of a ship the world already made, not a new ship of a chosen class.
* `ops/evidence/ship-spawn-path.md` said NEITHER (no spawn, no removal route to creation). This confirms why:
  creation is upstream of every naval-list operation. Adding a ship to the naval list cannot set its class.

Not "class choosable", and not "not located" for the *insertion* itself (it is located and quoted); "not
located" applies only to the **entity creation** step.

---

## UNPROVEN

1. **Entity creation / factory** — not found. Not traced: what writes `[world+0xA4h]`, which factory builds a
   ship entity, whether a class/descriptor is an argument there. This is now the *only* remaining route to
   "create a ship of a chosen class" and it needs its own pass.
2. **Tail of `0x109B500` at `0x109B787`** (the "already present" branch) — not decoded.
3. **`0x134508A` (`mov [esi+3EEh], dx`) and `0x16B4A01` (`mov word ptr [eax+3EEh], imm16`)** — writers found
   by the byte sweep but not examined; they may belong to other container instances that share the layout.
4. **Meaning of the entry sub-object `slot+0x10..+0xBF`** — copied from the default ctor; I have not proven
   what fields it holds (transform? ship state?). Only that it is not a class selector.
5. **`0x11DDEC2` / the second emit** — call targets decoded from rel32, but the functions are undefined in the
   IDB, so their semantics are unread.
6. **IDA coverage** — the whole `0x105xxxx`–0x134xxxx` band (naval manager methods, remover, add, callers) has
   **no function definitions**: `decompile` fails, `lookup_funcs` returns "Not a function". All statements
   above rest on raw-byte decoding, not Hex-Rays output. A `define_func` pass over
   `0x109B500, 0x12350A0, 0x1236130, 0x107D1D0, 0x12353B0` would let these bodies be re-verified by decompiler.
