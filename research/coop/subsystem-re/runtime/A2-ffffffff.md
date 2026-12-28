# A2 — who writes `0xFFFFFFFF` into an object's first dword

Question settled: **the `mov dword ptr [obj], -1` family is an engine sentinel, not destruction.**
No engine destruction path in this binary writes `-1` into `[obj+0]`; destruction writes a class
vtable (a real pointer) and then calls `operator delete` `0xF177AA`.

Reproduce: `py bf-coop/subsystem-re/runtime/scan_a1a2.py` (writes `bf-coop/subsystem-re/data/a2_ffffffff.tsv`),
reconcile with `py .../runtime/_reconcile.py`, classify with `py .../runtime/_a2.py`.

---

## 1. Enumeration

Instruction form: `C7 /0 id` with `imm32 == 0xFFFFFFFF` (`mov dword ptr [reg(+disp)], -1`).
Entry taken only when the whole instruction is proven decodable; disps are signed.

| probe | count |
|---|---|
| `C7 /0 FFFFFFFF` stores, any disp | **2,456** |
| of those, `disp == 0` (first dword of an object) | **358** |
| …`disp == 0` and no scaled index (plain object first dword) | **309** |
| …`disp == 0` and `[reg+reg*4]` (array element) | **49** |
| distinct disp values | 251 |
| distinct functions in the `disp==0` set | 303 |

Top disps (count): `-4` 363, **`0` 358**, `+0xC` 96, `+4` 92, `-0xC` 91, `+8` 88, `-8` 59, `+0x10` 53,
`+0x20` 48, `+0x14` 43, `+0x28` 39, `-0x14` 38.

### Oracle: two decoders, exact agreement

```
A2: sweep=2456 sweep-in-function=2456 sweep-outside=0 ; tsv=2456 ; extra(inside fn)=0 ; tsv-missing-from-sweep=0
```

**2,456 of 2,456 accounted for** (blind resync sweep of all `.text` vs the per-function scan driven by
133,789 corpus function headers; 100.0 % of `.text` bytes decoded, `0x1A389F2` bytes).

### Classification by target offset

| disp bucket | count | what it can be |
|---|---|---|
| `0` | 358 | **first dword of an object** — the only bucket that can overwrite a vptr / pointer field |
| `-4 … -0x100` | 903 | field before the pointer (`this` pointing inside an object) or stack local reached via `esp` |
| `+4 … +0x100` | 922 | early members (ids, flags, counts) |
| `+0x104 … +0x1000` | 162 | middle members |
| `> 0x1000` / other | 34 | late members / large structs |
| **total** | **2,456** | |

Of the 358 `disp==0` stores, **309 are plain `[reg], -1`** — these are the only candidates for
"landed in a vtable slot / pointer field". 49 are array fills (`[reg+reg*4]`), which cannot be a
vptr. `disp != 0` can never be a vtable slot (the vptr is at +0 by definition), so the whole
"vtable-slot" question reduces to those 309.

---

## 2. Are any of those 309 inside a destruction path?

### Baseline: what destruction actually looks like

Base deleting dtor `0x4CA970` (vtable `0x1E47678` slot 4):

```
  004CA970  push     ebp
  004CA971  mov      ebp, esp
  004CA973  push     esi
  004CA974  mov      esi, ecx
  004CA976  call     0x734080          ; dtor: *this = 0x1E47678; destroy node at +0xE0
  004CA97B  test     byte ptr [ebp + 8], 1
  004CA97F  je       0x4ca98a
  004CA981  push     esi
  004CA982  call     0xf177aa          ; operator delete
  004CA987  add      esp, 4
  004CA98A  mov      eax, esi
```

`0x734080` writes the class vtable, never `-1`:

```
  00734080  mov      dword ptr [ecx], 0x1e47678
  00734086  add      ecx, 0xe0
  0073408C  jmp      0x678220
```

### Test applied to all 303 functions holding a `disp==0` store

* functions that also call `operator delete 0xF177AA` anywhere: **2 of 303**.
* Both were inspected:

| function | its `disp==0` store | what it actually is |
|---|---|---|
| `0x7260F0` | `0x726BC0  mov dword ptr [eax], 0xffffffff` | array fill: `lea esi,[ecx+esi*4]` … loop writing every `int` element to `-1`. Not an object header. |
| `0x1470D80` | `0x1470DC8  mov dword ptr [esi], 0xffffffff` | **function-boundary artifact.** `0x1470D80` is a deleting dtor that ends at `0x1470DA4 ret` + `int3` padding `0x1470DA7..0x1470DAF`; `0x1470DB0` starts a *different* function whose body has **no corpus header** (`grep '==== FUN_01470db0'` → no match), so its body falls inside `0x1470D80`'s range in the corpus-derived map. The store is in `0x1470DB0`, not in the dtor. |

So: **0 of 309** plain object-slot `-1` stores lie inside a deleting destructor.

```
  01470D80  push     ebp
  01470D86  mov      dword ptr [esi], 0x26c67c4      ; <- vtable, the destructive write
  01470D8C  call     0x9ee680
  01470D91  test     byte ptr [ebp + 8], 1
  01470D98  call     0xf177aa
  01470DA4  ret      4
  01470DA7  int3
  01470DB0  push     esi                              ; <- next function (missing corpus body)
```

Contrast: destruction writes a **vtable constant** (`0x26C67C4`, `0x1E47678`, …) into `[obj]`;
the `-1` family writes `-1`. Those are mutually exclusive idioms.

### What the `-1` family is instead

`sentinel / invalidate`. The minimal case is a two-instruction function:

```
  00409690  mov      eax, ecx
  00409692  mov      dword ptr [eax], 0xffffffff
  00409698  ret
```

i.e. an "unbind/mark invalid" setter on the object's first field. The same idiom occurs inside the
A1 family: the derived ctor `0x4BAD00` writes `-1` into `+0x240`, not `+0`:

```
  004BAD44  mov      dword ptr [esi + 0x240], 0xffffffff
```

(1 occurrence of `disp 0x240` in the whole table — no collision with any vptr write.)

---

## 3. Verdict and falsifier

**Verdict: sentinel, not destruction.** A UAF whose object's first dword reads `0xFFFFFFFF` was
*marked invalid* by an engine setter (or by a copy of such a value), not zeroed/overwritten by an
engine destructor. Destruction in this binary (a) writes the class vtable at `+0` and (b) frees with
`0xF177AA` — it never writes `-1` to `[obj+0]`, and it never nulls the anim node's slots either
(see A1 §3).

**Falsifier (run, failed to falsify):** count `disp==0` `-1` stores whose instruction lies between a
deleting dtor's first instruction and its `ret`. Result **0 of 309**; the only function in the set
that both frees and stores `-1` stores it *after* its `ret`, in the next (corpus-missing) body.

**Caveat, stated as such:** this is a *static* census of `.text`. A `-1` reaching an object's first
dword can also come from a `memcpy`/struct assignment of a sentinel value, which is not a `C7 /0`
store and therefore not in these 2,456 rows. That path is **UNVERIFIED**; it does not change the
verdict, because it would still be a data copy of a sentinel, not a destructive engine write.
