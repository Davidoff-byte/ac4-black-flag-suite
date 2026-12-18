# Resolver short-circuit — `sub_A1E8D0` / `0x00A1F160`: **STRUCTURALLY REAL, NOT NORMALLY TRIGGERED**

Binary: `D:\SteamLibrary\steamapps\common\Assassin's Creed IV Black Flag\AC4BFSP.exe.i64`,
imagebase `0x400000`. IDA session `957232f8` (idalib).
Every instruction quoted below was read live in this session with `ida.disasm` — **not** decompiled
(`0xA1E8D0`, `0xA1F160`, `0xA1F2F0`, `0xA20230`, `0xA20F40`, `0xA04C80`, `0xA1EB90`, `0xA1EAE0`,
`0xA200D0`, `0xA20FE0` all report `<no function>` in this IDB; raw disassembly was used).
Supersedes the one-paragraph hazard note in `ghost-liveness-r4.md` §6.

**Answer in one line:** the scan is **per-entry** (a mismatch advances, it does not abort), but
`0xA1F160` passes the *owner selector* `0` — so the first entry whose `+8 == 0` is returned as a
**hit**, `0xA1F160` then returns `entry+8` = `0` and **does not fall through to sources 2/3**.
That is a real structural short-circuit. It needs an array entry with a null `+8` to fire, and the
only writer that can produce one is the null-object path of `sub_A20230` (`0xA20230`), reached only
when its sole caller's wrapper allocation returns 0. Normal operation is compact-append /
swap-erase, so no null-`+8` entries exist and the hazard does **not** fire.

---

## 1. `sub_A1E8D0` (0xA1E8D0–0xA1E935) — complete, 30 instructions, `retn 0Ch`

`__thiscall` with **three** stack args (callee pops 12): `this = ECX` (id registry),
`arg1 = [ebp+8]` = owner/object selector, `arg2 = [ebp+0Ch]` = `id_lo`, `arg3 = [ebp+10h]` = `id_hi`.

```
a1e8d0  push ebp
a1e8d1  mov  ebp, esp
a1e8d3  push esi
a1e8d4  mov  esi, ecx              ; this (registry)
a1e8d6  push edi
a1e8d7  mov  ecx, offset unk_4DD601C
a1e8dc  call sub_D587F0            ; EnterCriticalSection
a1e8e1  movzx edx, word ptr [esi+16h]   ; count (u16)
a1e8e5  xor  eax, eax              ; index = 0
a1e8e7  test edx, edx
a1e8e9  jz   short loc_A1E90F      ; count == 0 -> miss
a1e8eb  mov  esi, [esi+10h]        ; entries base
a1e8ee  mov  ecx, esi              ; entry = base
a1e8f0  mov  edi, [ecx+8]          ; entry->owner
a1e8f3  cmp  edi, [ebp+8]          ; owner == arg1 ?
a1e8f6  jz   short loc_A1E921      ; MATCH -> return entry
a1e8f8  mov  edi, [ecx]            ; entry->id_lo
a1e8fa  cmp  edi, [ebp+0Ch]
a1e8fd  jnz  short loc_A1E907
a1e8ff  mov  edi, [ecx+4]          ; entry->id_hi
a1e902  cmp  edi, [ebp+10h]
a1e905  jz   short loc_A1E921      ; MATCH -> return entry
a1e907  inc  eax                   ; ++index
a1e908  add  ecx, 10h              ; next entry (stride 0x10)
a1e90b  cmp  eax, edx
a1e90d  jb   short loc_A1E8F0      ; keep scanning
a1e90f  mov  ecx, offset unk_4DD601C
a1e914  call sub_AC6580            ; LeaveCriticalSection
a1e919  pop  edi
a1e91a  xor  eax, eax              ; miss -> NULL
a1e91c  pop  esi
a1e91d  pop  ebp
a1e91e  retn 0Ch
a1e921  shl  eax, 4                ; hit: index * 0x10
a1e924  mov  ecx, offset unk_4DD601C
a1e929  add  esi, eax              ; &entries[index]
a1e92b  call sub_AC6580
a1e930  pop  edi
a1e931  mov  eax, esi
a1e933  pop  esi
a1e934  pop  ebp
a1e935  retn 0Ch
```

**Control flow: per-entry.** There is no early return inside the loop other than a match
(`a1e8f6`, `a1e905`). A non-matching entry does `inc eax / add ecx,10h / cmp eax,edx / jb`
(`a1e907–a1e90d`) and continues. The only whole-function early exit is `count == 0`
(`a1e8e9 jz loc_A1E90F`), which returns **NULL** — i.e. a miss, not a hit.

**The two match clauses are OR-ed, and the first is the owner clause.** With `arg1 = 0` the test
`entry+8 == arg1` means *“the first entry with a null owner”*. That returns a non-NULL pointer
to an entry whose `+8` is `0`.

Entry layout (from the scan + the writer in §3): `+0 = id_lo (u32)`, `+4 = id_hi (u32)`,
`+8 = object pointer`, `+0xC = not written by the writer` (in the vector header, `+0x10 = base`,
`+0x14 = capacity (low 14 bits)`, `+0x16 = count (u16)` — the entry fields `+0/+4/+6` are the
vector's `[0]/[4]/[6]` relative to `registry+0x10`).

---

## 2. `0x00A1F160` — how sources 1-3 are sequenced (live, this session)

`__thiscall(registry /*ECX*/ , id_lo [ebp+8], id_hi [ebp+0Ch])`, `retn 8`.

```
a1f166  mov  esi, [ebp+8]          ; id_lo
a1f16c  mov  edi, [ebp+0Ch]        ; id_hi
a1f172  test esi, esi
a1f174  jnz  short loc_A1F17E
a1f176  test edi, edi
a1f178  jz   loc_A1F20A            ; (0,0) -> return 0
a1f17e  mov  ecx, offset unk_4DD601C
a1f183  call sub_D587F0            ; EnterCriticalSection
a1f188  cmp  byte_27F4AC6, 0
a1f18f  jz   short loc_A1F200      ; id system disabled -> unlock, return 0

; ---- SOURCE 1 (registry+0x10 array) --------------------------------------
a1f191  push edi                   ; arg3 = id_hi
a1f192  push esi                   ; arg2 = id_lo
a1f193  push 0                     ; arg1 = 0      <-- owner selector = NULL
a1f195  mov  ecx, ebx              ; registry (0x04DD9824)
a1f197  call sub_A1E8D0
a1f19c  test eax, eax
a1f19e  jz   short loc_A1F1B8      ; NULL entry -> fall through to source 2
a1f1a0  mov  esi, [eax+8]          ; owner/object  <-- NO null check on entry+8
a1f1a3  mov  ecx, offset unk_4DD601C
a1f1a8  call sub_AC6580            ; unlock
a1f1ae  mov  eax, esi
a1f1b5  retn 8                     ; return entry+8  (may be 0) -- resolved

; ---- SOURCE 2 (0x04DD5FA0 slot table) ------------------------------------
a1f1b8  push edi
a1f1b9  push esi
a1f1ba  mov  ecx, offset unk_4DD5FA0
a1f1bf  call sub_A076F0
a1f1c4  mov  ebx, eax
a1f1c6  test ebx, ebx
a1f1c8  jz   short loc_A1F1DF      ; miss -> source 3
a1f1ca  ... call sub_AC6580
a1f1d6  mov  eax, ebx
a1f1dc  retn 8

; ---- SOURCE 3 (two-level map *(registry)) --------------------------------
a1f1df  mov  ecx, [ebp-4]          ; registry
a1f1e2  push edi                   ; id_hi
a1f1e3  push esi                   ; id_lo
a1f1e4  call sub_A1DC00            ; map lookup -> object
a1f1e9  ... call sub_AC6580
a1f1f6  mov  eax, esi
a1f1fd  retn 8
```

**Sequencing:** `sub_A1E8D0` is called **once per lookup**, not per source and not per entry.
Fall-through to source 2 happens only on `eax == 0` (`a1f19e jz`). Source 2 → source 3 happens
only on `ebx == 0` (`a1f1c8 jz`). So:

* source 1 **NULL** → 2 → 3 → 0. Correct fall-through chain.
* source 1 **non-NULL with `+8 == 0`** → `a1f1a0` loads 0, unlock, `retn 8` returns 0.
  **Sources 2 and 3 are never reached.** This is the short-circuit.

There is no `test esi,esi` after `a1f1a0`; the value is returned unconditionally.

---

## 3. What writes `entry+8`, and can it be zero?

### 3.1 The vector append primitive — `sub_A1EB90` (0xA1EB90)

Generic `vector<T,16>::append(this=ECX=vector, count=[ebp+8], src=[ebp+0Ch])`; header is
`{ptr at +0, capacity at +4 (14 bits), count at +6}`. Disassembly (excerpt read live):

```
a1eb9a  movzx ebx, word ptr [esi+6]      ; old count
a1eb9e  mov  ecx, [esi+4]
a1eba2  and  ecx, 3FFFh                  ; capacity
a1eba8  lea  edi, [ebx+eax]              ; new count = old + arg1
a1eba9  cmp  edi, ecx
a1ebad  jbe  short loc_A1EBE1            ; grow if needed (sub_A09AB0)
...
a1ebec  call sub_A09AB0                  ; copy the 16-byte record(s) in
a1ebf3  mov  [esi+6], di                 ; commit new count
a1ebf7  shl  eax, 4
a1ebfa  add  eax, [esi]                  ; return &entries[old count]
```

### 3.2 The only writer of `registry+0x10` — `sub_A20230` (0xA20230)

Xrefs to `sub_A1EB90`: `0x6F1F48`, `0x6F1F67`, `0x6F1FE5`, `0x6F2006` (all `lea ecx,[ebp-610h]` —
an unrelated geometry vector) and **`0xA20260`**, the only site with `lea ecx,[edi+10h]`.

```
a20230  push ebp
a20231  mov  ebp, esp
a20233  push esi
a20234  push edi
a20235  mov  edi, ecx              ; registry
a20237  mov  ecx, offset unk_4DD601C
a2023c  call sub_D587F0            ; EnterCriticalSection
a20241  mov  esi, [ebp+8]          ; ARG1 = object pointer
a20244  test esi, esi
a20246  jz   short loc_A20255      ; <-- object == 0 is ACCEPTED, skips the init only
a20248  mov  dword ptr [esi], offset off_1E3F4BC   ; object->vtable
a2024e  mov  dword ptr [esi+4], 0                  ; object->flags
a20255  mov  eax, dword_4DD5EE0
a2025a  push eax
a2025b  push 1
a2025d  lea  ecx, [edi+10h]        ; &registry->vector
a20260  call sub_A1EB90            ; append 1 entry from the template
a20265  mov  ecx, [ebp+0Ch]        ; id_lo
a20268  mov  edx, [ebp+10h]        ; id_hi
a2026b  mov  [eax], ecx            ; entry+0 = id_lo
a2026d  mov  ecx, offset unk_4DD601C
a20272  mov  [eax+4], edx          ; entry+4 = id_hi
a20275  mov  [eax+8], esi          ; entry+8 = OBJECT (may be 0)
a20278  call sub_AC6580
a20280  retn 0Ch
```

**`entry+8` is the object pointer** (the same value `0xA1F160` returns as the resolved object),
not a generation and not a refcount. The writer accepts a null object explicitly: `a20246 jz`
skips the vtable/flags init and then stores `esi == 0` into `entry+8` at `a20275`.

### 3.3 Its only caller — `0xA359xx` (assign-id path), around `0xA359D0`

```
a359d2  test esi, esi
a359d4  setz byte ptr [ebp+13h]    ; remember "caller passed null"
a359dc  test esi, esi
a359de  jnz  short loc_A359FC      ; non-null object -> use it
a359e0  ...  call sub_A085B0       ; allocate a wrapper ...
a359f2  ...  call sub_4061F0       ; ... object
a359f7  add  esp, 18h
a359fa  mov  esi, eax              ; <-- NO null check on the allocation result
loc_A359FC:
a359fc  mov  edi, [ebp+8]          ; id_lo
a359ff  mov  ebx, [ebp+0Ch]        ; id_hi
a35a02  mov  edx, edi
a35a04  or   edx, ebx
a35a06  jz   short loc_A35A15      ; id == 0 -> do not register
a35a08  push ebx                   ; id_hi
a35a09  push edi                   ; id_lo
a35a0a  push esi                   ; object
a35a0b  mov  ecx, offset unk_4DD9824
a35a10  call sub_A20230            ; <- the only caller of the writer
```

So the only way a null `+8` can be written is **`sub_A085B0`/`sub_4061F0` returning 0 at
`0xA359FA`** (allocation failure / degenerate allocator state). No intentional
"ownerless / detached / minted" path writes `entry+8 = 0`: minting (`sub_A200D0` → `sub_A1F2F0`
→ `sub_A1EAE0`) never touches this vector at all — it writes only the maps (`*(registry)` and
`registry+4`).

### 3.4 Removal compacts — `sub_A20F40` → `sub_A04C80`

`sub_A20F40` (unregister, `retn 0Ch`) — sole caller is `0xA35A44` in the same assign path:

```
a20f5b  push ebx                   ; id_hi
a20f5c  push eax                   ; id_lo
a20f5d  push edi                   ; object
a20f5e  mov  ecx, esi              ; registry
a20f60  call sub_A1E8D0            ; locate by OWNER (arg1 = object) or id pair
a20f65  test eax, eax
a20f67  jz   short loc_A20FAD
a20f69  sub  eax, [esi+10h]        ; entry - base
a20f6c  lea  ecx, [esi+10h]        ; &vector
a20f6f  sar  eax, 4                ; index
a20f72  test dword ptr [edi+4], 3FFFFh
a20f79  push 10h
a20f7b  push eax
a20f7c  jnz  short loc_A20FA8
a20f7e  call sub_A04C80            ; erase(index, 16)
```

`sub_A04C80` (0xA04C80) is `vector::erase`:

```
a04c8a  movzx edi, word ptr [esi+6]   ; count
a04c91  cmp  ecx, edi
a04c93  jnb  short loc_A04CB4
a04c9e  lea  ebx, [edi-1]             ; last index
a04ca1  imul ebx, edx                 ; * elemsize
a04ca4  push edx                      ; size
a04ca5  add  ebx, ecx                 ; src = &entries[count-1]
a04ca7  add  eax, ecx                 ; dst = &entries[index]
a04cab  call _memcpy                  ; move LAST over the hole (swap-remove)
a04cb4  dec  edi
a04cb5  mov  [esi+6], di              ; count--
```

It copies the last element into the hole and decrements the count. **The vector is dense**;
there are no free slots inside `[0, count)`, and entries are never zeroed in place.

---

## 4. Verdict

**Is the hazard real?** The *mechanism* is real and unconditional in the code:

1. `0xA1F160` calls `sub_A1E8D0` with `arg1 = 0` (`a1f193 push 0`).
2. `sub_A1E8D0` matches on **owner == arg1** *before* testing the id pair (`a1e8f0–a1e8f6`), so
   with `arg1 = 0` the first entry with `entry+8 == 0` is returned as a **hit**.
3. `0xA1F160` returns `entry+8` = 0 without testing it (`a1f1a0`), so sources 2 and 3 are skipped
   (`a1f1e`/`a1f1c8` never execute).

The *trigger* is a single entry with `entry+8 == 0` anywhere in `[0, count)`. Consequences of one
such entry:

* every id that does **not** match an entry located *before* that slot resolves to `0` —
  including every **minted id**, which is never in this array (mint writes only the maps) and
  therefore *depends* on the source-2/3 fall-through. The mod's `ResolveEntityById` would then
  return `nullptr`, and the ghost-liveness check at `phase1.cpp:9193` would drop `g_ghostShip`
  and respawn in a loop (`"[ShipSync] ghost entity gone"` per frame).

**Is it triggered in normal operation?** No evidence that it is. Every append path that reaches
`sub_A20230` carries an object; the one null-capable path is an unchecked allocation result at
`0xA359FA`. The vector is dense and never contains holes. So this is a **latent,
wide-blast-radius defect that requires an allocator failure to arm**, not a live cause of
resolution loss on its own.

**Minimal mitigation** (either is sufficient; the second is the belt-and-braces one):

* *Mod-side, no patch:* treat a `nullptr` from `0x00A1F160` as "source 1 may have short-circuited"
  and retry **source 3** directly: `sub_A1DC00(registry /*ECX = 0x04DD9824*/, id_lo, id_hi)`
  under CS `0x04DD601C` (enter `0xD587F0`, leave `0xAC6580`) and with `byte_27F4AC6 != 0`.
  This is the same map the mint path writes (`sub_A1EAE0`), so it recovers minted ids. Needs its
  own reentrancy check before shipping (see UNPROVEN 5).
* *Engine-side patch, removes the class of failure:* at `0xA1F1A0` test the loaded owner and fall
  through to `loc_A1F1B8` when it is zero — e.g. `8b 70 08 / 85 f6 / 0f 84 ..` is 9 bytes vs the
  current 6 (`8b 70 08 b9 1c 60 dd 04`), so it needs a code cave / longer jump; **not written or
  tested here**, listed only as the correct shape of the fix.

**What is *not* the problem:** the scan itself never aborts on a non-matching entry, and a genuine
NULL from `sub_A1E8D0` *does* fall through to sources 2 and 3 (`a1f19e jz loc_A1F1B8` →
`a1f1c8 jz loc_A1F1DF`). The bug is the sentinel collision between "owner selector = 0" and
"owner field = 0", not an early loop exit.

---

## 5. UNPROVEN

1. **Allocator nullability.** Whether `sub_A085B0`/`sub_4061F0` (`0xA359E9`/`0xA359F2`) can return
   0 in a live process. The code at `0xA359FA` does not check; no live probe was run. If they can
   never fail, the trigger is unreachable.
2. **Dynamic writers.** Xref analysis shows one append site (`0xA20260`) and one erase site
   (`0xA20F7E`/`0xA20FA8`). An indirect/vtable writer to `registry+0x10` cannot be excluded by
   xrefs alone; the field also has one *data* xref at `0x1E323B2`, not inspected.
3. **`entry+0xC`.** Never written by `sub_A20230`; it is copied from the append template
   `dword_4DD5EE0`, whose runtime value is unknown (reads 0 in the IDB). Its meaning is unknown.
4. **Capacity growth path.** `sub_A1EB90` calls `sub_A09AB0` when growing; whether reallocation can
   leave a stale/zeroed tail visible to `sub_A1E8D0` was not traced.
5. **Reentrancy of the suggested fallback.** `sub_A1DC00` does not take the CS itself (it is called
   from `0xA1F160` under `0x04DD601C`). Whether EnterCriticalSection recursion plus the
   `byte_27F4AC6` gate makes a direct mod-side call safe was not verified in this session.
6. **Live state.** No process was attached; no memory dump was inspected for an actual
   `entry+8 == 0` slot. `ghost-liveness-r4.md` §5's log discriminator
   (`"[ShipSync] ghost entity gone"`) remains the cheap runtime test.

---

## 6. Artifacts / addresses used

| VA | Role | Evidence |
|---|---|---|
| `0x00A1F160` | resolver: source 1 → 2 → 3; returns `entry+8` unchecked | live disasm, §2 |
| `0x00A1E8D0` | linear scan `{id_lo,id_hi,obj,?}` stride 0x10; owner clause first | live disasm, §1 |
| `0x04DD9824` | id registry (`.data`; ECX base, not a pointer) | `lea`/`mov ecx, offset` throughout |
| `0x04DD9834` | registry `+0x10` = vector base; `+0x16` = count | `movzx edx, word ptr [esi+16h]` |
| `0x00A20230` | appends one entry; writes `entry+8 = object` (null allowed) | live disasm, §3.2 |
| `0x00A1EB90` | vector append primitive (16-byte records) | live disasm, §3.1 |
| `0x00A20F40` | unregister: locates entry, then erases | live disasm, §3.4 |
| `0x00A04C80` | `vector::erase` = swap-with-last + `count--` (dense invariant) | live disasm, §3.4 |
| `0x00A359xx` | assign-id path, sole caller of `0xA20230`; alloc without null check | live disasm, §3.3 |
| `0x00A1F2F0` / `0x00A1EAE0` | registration: writes maps only, **not** the `+0x10` vector | live disasm |
| `0x00A200D0` | reverse lookup: `sub_A1E8D0(reg, obj, 0, 0)` → `entry[0..1]` | live disasm |
