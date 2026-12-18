# H1 — does the entity hierarchy gate get the puppet ticked?

**Status: RESOLVED (static; every claim is a disassembly or corpus line).**
Oracle: `py bf-coop\subsystem-re\runtime\h1_verify.py` → exit 0.

```
Q1  shrd-by-0x11 consumers of the +0x50/+0x54 pair: 3
    0051D2FA  eax, ecx, 0x11  (loads 0051D2F4/0051D2F7)  then test al, 1
    0051D36E  ecx, edx, 0x11  (loads 0051D368/0051D36B)  then test cl, 1
    0052ACE0  edx, eax, 0x11  (loads 0052ACDA/0052ACDD)  then bit-copy (shld back)
Q2  functions touching both +0x60 and +0x66: 350
    strict forward iterator loop heads: 167
    backwards-index iterators:            10
    0051D2F0 is vtable slot 0x40 (P2_40): 2 vtables -> 01E4CE90, 01E809A0
    0051D340 is vtable slot 0x44 (P3_44): 2 vtables -> 01E4CE90, 01E809A0
ORACLE Q1: 4 of 4 bit-0x20000 consumers attributed (2 decision, 1 copy, 1 writer)
ORACLE Q2: 177 of 177 child-array loop heads attributed (167 forward + 10 backwards)
ORACLE Q2: 95 of 95 child-array iterator functions attributed
EXIT 0
```

Data: `data/h1_gate.tsv` (site, function, op, bit_or_count, per_frame, effect, evidence),
`data/h1_iters_attr.tsv` (all 85 forward iterator functions + vtable slots + callers),
`data/h1_child_sites.tsv`, `data/h1_x50_readers.tsv`.

---

## 0. Verdict in one paragraph

`Entity+0x50` bit `0x20000` **does not gate the hierarchy walk**. It is a *transform-dirty*
flag: set once when the entity is subscribed (`vtbl+0x38` = `FUN_00528200`), tested by the
two per-frame phase implementations (`vtbl+0x40` = `FUN_0051D2F0`, `vtbl+0x44` =
`FUN_0051D340`), and cleared by the latter. In both slot bodies the `+0x60`/`+0x66` child
loop is **outside** the branch — every child is visited every frame regardless of the bit.
What the bit decides is only whether the render transform node is (re)built from the
entity's `+0x10` 4×4 (`FUN_00512FD0` / `FUN_00637B40`).

The hierarchy *is* a per-frame tick route, but its precondition is membership of the
**parent** in `Universe+0x08` and a non-zero `+0x66` — not the flag bit.

---

## 1. Q1 — every reader of `+0x50` testing bit `0x20000`

### 1.1 Why the obvious scan finds nothing (method note)

`+0x50` and `+0x54` are the low/high halves of one 64-bit bitfield. MSVC tests bit 17 of
the low dword with a **double-precision shift**, not a mask:

```
0051D2F4  mov  eax,dword ptr [edi+0x50]
0051D2F7  mov  ecx,dword ptr [edi+0x54]
0051D2FA  shrd eax,ecx,0x11        ; bit 0 of eax = bit 17 of +0x50
0051D301  test al,1
```

A census of `test/and/cmp/bt` with the literal `0x20000` against `[r+0x50]` returns **0
sites in 26 MB of .text** (and **0 lines in the decompiled corpus**), and
`test dword ptr [r+0x50],0x20000` is likewise **ABSENT FROM CORPUS** — it is not the
compiled form. The corpus does contain the reader, written the way Ghidra renders `shrd`:

```c
part_00013.c:4956  if ((*(uint *)(in_ECX + 0x50) >> 0x11 & 1) != 0) { FUN_00512fd0(); }
part_00013.c:4984  if ((*(uint *)(in_ECX + 0x50) >> 0x11 & 1) != 0) { FUN_00637b40(in_ECX+0x10);
                                                    *(uint*)(in_ECX+0x50) &= 0xfffdffff; }
```

Recovered from the image with the `shrd …,0x11` idiom: **3 consumers, all attributed.**

### 1.2 The census

| site | function (role) | instruction | decision | per-frame? | corpus |
|---|---|---|---|---|---|
| `0x0051D2FA` | `FUN_0051D2F0` — vtable `01E4CE90`**+0x40** = phase **P2_40** | `shrd eax,ecx,0x11` / `0x0051D301 test al,1` / `0x0051D303 je` | if **set** → `call 0x00512FD0(this, this+0x10)` at `0x0051D30A`: builds a render node and copies the 4×4 at `+0x10` into it (`movaps` ×4, `or [esi+0x74],2`). The child walk at `0x0051D312` is **unconditional**. | **YES** — task #2 `Engine::BeginFrame` → `FUN_00467CE0` → `P2_40 0x00657C10` → `mov eax,[edx+0x40]; call eax` (`0x00657C30`) | part_00013.c:4956 |
| `0x0051D36E` | `FUN_0051D340` — vtable **+0x44** = phase **P3_44** | `shrd ecx,edx,0x11` / `0x0051D375 test cl,1` / `0x0051D378 je` | after the child walk: if **set** → `call 0x00637B40(this,this+0x10)` (`0x0051D380`) then **clears** the bit: `and [edi+0x50],0xFFFDFFFF` (`0x0051D388`) | **YES** — task #2 → `P3_44 0x00657C40` → `0x00657C60 call [edx+0x44]` (call site `0x00467F7E`) | part_00013.c:4984 |
| `0x0052ACE0` | `FUN_0052A980` (copy/clone, vtable `+0x0C`) | `shrd edx,eax,0x11` / `and dl,1` / `shld edx,eax,0x11` | **no branch** — copies bit 17 (and bit 16 at `0x0052AD0F` onward) from the source entity's flag qword into the destination's | no (field copy) | — |
| `0x00528217` | `FUN_00528200` — vtable **+0x38** = AddObserver callback | `or dword ptr [esi+0x50],0x20000` | **writer**: sets the dirty bit on subscribe, then fans out to children via `[child->vtbl+0xBC]` | one-time (on `0x0066F630`) | part_00013.c:13227 |

`0x20000` is never tested together with another bit: both decision sites test **bit 17
alone** (`test al,1` / `test cl,1` after the shift). For contrast, the other bits of the
same word are tested separately and dominate the census (bit 0 `& 1` ×161, bit 14/15 via
`shr 0xe/0xf`, bit 1..3 ×4, plus 67 clear-mask writes) — see `data/h1_x50_readers.tsv`
(447 bit-consuming events on a value loaded from `+0x50`, **0** of them mask-tested
`0x20000`, which is why the `shrd` pass was required).

---

## 2. Q2 — every child-array iterator (`[+0x60]` + u16 `[+0x66]`, stride 4)

### 2.1 Census

| measure | count | method |
|---|---|---|
| functions that read both `+0x60` and `+0x66` | **350** | `data/h1_child_sites.tsv` (14 198 sites) grouped by function |
| forward iterators (`base=[x+0x60]`, `count=u16[x+0x66]`, `end=base+count*4`, `add 4`, call inside loop) | **167 loop heads / 85 functions** | `h1_child_iter2.py` |
| backwards-index iterators (`dec idx`, `[base+idx*4]`, same object) | **10 functions** | added in `h1_verify.py` |
| **total attributed** | **177 loop heads / 95 functions** | all rows in `data/h1_gate.tsv` |
| of those, sitting at a **phase slot** `0x3C/0x40/0x44/0x48/0x4C` | **4** (`0x0051D2F0`→0x40, `0x0051D340`→0x44, `0x010161D0`→0x3C, `0x01A7B910`→0x3C) | vtable scan |
| with an **indirect (vtable) call inside the loop** | **43 of 85** forward | `data/h1_iters_attr.tsv` |

The loop shape, with the `+0x66 == 0` case visible:

```
0051D312  movzx eax,word ptr [edi+0x66]     ; count
0051D316  mov   esi,dword ptr [edi+0x60]    ; base
0051D319  lea   edi,[esi+eax*4]             ; end = base + count*4
0051D31C  cmp   esi,edi
0051D31E  je    0x51d330                    ; <-- count==0 -> end==base -> loop skipped
0051D320  mov   ecx,dword ptr [esi]         ; child
0051D322  mov   edx,dword ptr [ecx]         ; child vtable
0051D324  mov   eax,dword ptr [edx+0x58]
0051D327  call  eax
0051D329  add   esi,4
0051D32C  cmp   esi,edi
0051D32E  jne   0x51d320
```

### 2.2 The only iterators on a per-frame path

`0x0051D2F0` and `0x0051D340` are not ordinary methods — they are the **class's
implementations of two of the five phase slots** on vtable `0x01E4CE90` (the same table
that carries `+0x38 = FUN_00528200`, the bit-17 setter). Phase bodies confirmed in A3d /
`a3d_verify.py` and re-checked here:

```
00657C10  mov esi,[ecx+8] ... 00657C30  mov eax,[edx+0x40] / call eax   ; P2_40
00657C40  mov esi,[ecx+8] ... 00657C60  mov eax,[edx+0x44] / call eax   ; P3_44
```

so for any object that is in `Universe+0x08`, **once per frame**:

```
task #2 (0x00470020)
  -> FUN_00467CE0 (0x004700CC)  -> P2_40 0x00657C10 -> obj->vtbl[0x40] = 0x0051D2F0
        -> if (+0x50 & 0x20000) FUN_00512FD0(this, this+0x10)     [transform rebuild]
        -> for each child in [+0x60, +0x66): child->vtbl[0x58]()  [ALWAYS]
  -> FUN_00467CE0 (0x00467F7E)  -> P3_44 0x00657C40 -> obj->vtbl[0x44] = 0x0051D340
        -> for each child in [+0x60, +0x66): child->vtbl[0x5C]()  [ALWAYS]
        -> if (+0x50 & 0x20000) FUN_00637B40(this,this+0x10); clear bit
```

### 2.3 Recursion into children — yes, one more level, through slot 0x58

`FUN_0051D2F0` calls the child's `vtbl+0x58`; on this same class that slot is
`FUN_00513360`, which is itself a child-array iterator:

```
005133AF  movzx edi,word ptr [esi+0x66]
005133B3  dec   edi
005133B4  js    0x5133ca
005133B6  mov   edx,dword ptr [esi+0x60]
005133B9  mov   ecx,dword ptr [edx+edi*4]   ; child
005133BE  mov   edx,dword ptr [eax+0x94]
005133C5  call  edx                          ; child->vtbl[0x94]
005133C7  dec   edi
005133C8  jns   0x5133b6
```

So a frame reaches **grandchildren** as well: P2_40 → child+0x58 → grandchild+0x94. The
walk is not self-recursive; depth comes from each level's own slot body. (`FUN_0050EB80`,
slot 0x5C, is a second walker that calls child `vtbl+0x14`; it is gated on `+0x54`
bit `0x1000000`, not on `0x20000`.)

---

## 3. Answer to the question

| `+0x50` bit 0x20000 | `+0x66` | reached by a per-frame path? |
|---|---|---|
| set | 0 | **No** — `end == base` (`0x0051D31E je`), the loop body never runs |
| clear | 0 | **No** — same |
| set | > 0 | **Yes, every child** — P2_40 and P3_44 both walk unconditionally |
| clear | > 0 | **Yes, every child** — identical walk; the bit only suppresses the `0x512FD0`/`0x637B40` transform rebuild |

**Combination required for the hierarchy to tick a puppet:**
`parent ∈ Universe+0x08` **AND** `parent->+0x66 > 0`. The bit is irrelevant to delivery.
(`+0x66` is a u16, so ">0" is the whole condition; the element is a 4-byte pointer and
each child needs `vtbl+0x58` and `vtbl+0x5C`.)

The bit's actual meaning, from the same sites: **"my transform node must be rebuilt"** —
set on subscribe (`0x00528217`), consumed by P2_40 (`0x00512FD0` copies the `+0x10` 4×4
into a fresh render node), re-consumed and **cleared** by P3_44 (`0x00637B40` +
`and …,0xFFFDFFFF`).

### Falsifier I ran (the check that could have killed this)

1. *"0x20000 gates the walk"* → read the branch: `0x0051D303 je 0x51D312`; the target
   `0x51D312` is the **loop head**, i.e. the `je` skips only the `0x512FD0` call, and the
   walk starts at the same address for both paths. `FUN_0051D340` is even stronger: the
   walk (`0x51D34A`) precedes the test (`0x51D36E`). **Not a gate.**
2. *"There is a per-frame walker somewhere else that is gated by the bit"* → all 177 loop
   heads / 95 functions were attributed; only 4 sit at a phase slot, and the two that read
   bit 17 are the pair above. No other per-frame walker tests the flag.
3. *"The bit is read somewhere the shift scan missed"* → `test/and/bt/cmp` with `0x20000`
   on `[r+0x50]`: **0 sites**; `shrd …,0x11` on the pair: **3 sites**, all attributed;
   byte forms `[r+0x52] & 2`: **0 sites**.

**Residual `UNVERIFIED`:** `Universe+0x08` membership at runtime (A3d's open probe), and
what each child's `vtbl+0x58/0x5C/0x94` does for non-entity child classes. Neither affects
the gate result above, which is decided inside `FUN_0051D2F0`/`FUN_0051D340`.

---

## 4. Files

* `runtime/h1_verify.py` — oracle; re-derives Q1 (shrd census) and Q2 (177 heads / 95
  functions), vtable slots, writes `data/h1_gate.tsv`; exit 0.
* `runtime/h1_scan.py` — one-pass census of `[r+0x50/0x51/0x52]`, `[r+0x60/0x66]`, immediates.
* `runtime/h1_x50_readers.py` — mask-agnostic forward walk from every `+0x50` load (447 events).
* `runtime/h1_shrd.py` — `shrd/shld` recovery pass (found the 3 bit-17 consumers).
* `runtime/h1_child_iter.py` / `h1_child_iter2.py` / `h1_attr.py` — iterator detectors + attribution.
* `runtime/h1_vtslot.py`, `h1_xref.py` — vtable-slot and xref helpers.
* `data/h1_gate.tsv`, `data/h1_iters_attr.tsv`, `data/h1_child_sites.tsv`, `data/h1_x50_readers.tsv`.
