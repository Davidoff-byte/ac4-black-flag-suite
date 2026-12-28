# `PlayerActor` and the puppet path in `AC4BFSP.exe` — is there a usable second-player body?

Date: 2026-11-10. Analyst: @medium. Read-only static RE against the **SP** idb
(`D:\AC4-RE\ida\AC4BFSP.exe.i64`, session `b2eaa1ee`, image base `0x400000`, opened from
`ref\ida\AC4BFSP.exe.i64`). No game folder touched, no bytes patched.

Read after `ops/RULES-RE.md` and `ops/evidence/mp-binary-first-pass.md`. Every claim below is either a
**quoted byte read / instruction** or explicitly marked *unverified*.

## Headline

| Question | Answer | Basis |
|---|---|---|
| `PlayerActor` a real constructible class? | **Type: yes. Instantiated: no.** Descriptor is well-formed (size `0x74`, live ctor), but **zero call sites** — nothing in SP ever allocates one. | §1, §4 |
| body or controller? | **Controller.** 116 bytes, no transform/mesh/component array inline; it owns an event dispatcher plus two delegate adapters and a ref-slot. | §1 |
| `ActionSetPlayerEntityBuilder` builds an entity? | **No.** It is a live 0x30-byte *component* owned inside a larger object; its work method assigns/refs an existing object into `a2+0xB4`. No allocation of a body, no registry insert. | §2 |
| Puppet events have a live consumer? | **No.** The only producer of `PuppetControlEvent` is a virtual clone slot that nothing calls; `PuppetActionData` has dtor/type-registration refs only. | §3 |
| Usable second-player path in SP? | **NO.** construct-*call site*, drive, register, perceive: all unproven; the types are warehouse. | §5 |

---

## 1. `PlayerActor` — real class, never instantiated

### 1.1 Descriptor bytes (raw, `get_bytes 0x028F25B8`, 0x60)

```
028F25B8  78 e3 8e 02 | 00 00 00 00 | 00 00 00 00 | e4 02 6a 02   ; +00 ptr, +0C 0x026A02E4
028F25C8  a6 65 09 02 | 02 d6 17 fc | 74 00 00 00 | 00 00 00 00   ; +10 base id, +14 own id, +18 size
028F25D8  00 … (16 bytes zero)
028F25F8  ff 7f ff 7f | 90 6e 21 01 | 00 …                        ; +30 ctor 0x01216E90
028F2608  … | f0 52 4e 01 | 40 70 a2 00 | 01 00 00 00 | 04 00 00 00
```

Decoded:

| off | value | meaning |
|---|---|---|
| +00 | `0x028EE378` | class-info record (see §4) |
| +0C | `0x026A02E4` | → the ASCII string **`PlayerActor`** (`find_regex`, §1.4) |
| +10 | `0x020965A6` = **34170278** | **declared base class id** |
| +14 | `0xFC17D602` = **4229420546** | own class id — **matches the dispatch exactly** |
| +18 | `0x74` = **116** | instance size — **matches `class_size.py`** |
| +30 | `0x01216E90` | ctor pointer (the slot `sub_A38120` calls, `BLOCKER-RE-TRIAGE` §1) |

`desc+0x18` = size and `desc+0x30` = a ctor that executes: **both confirmed.**

**Inheritance is confirmed twice, independently.** The base-class id at +10 is `0x020965A6`, which
`BLOCKER-RE-TRIAGE.md` §1 records as `CharacterActor`'s class id (`34170278`). And the base constructor
agrees in code — `sub_4BEE80` is called as `this`'s first action and installs `off_1E47070`, the vtable
`BLOCKER-RE-TRIAGE` §1 records for `CharacterActor`:

```c
_DWORD *__thiscall sub_4BEE80(_DWORD *this)
{
  sub_6F8700();
  *this = &off_1E47070;            /* 0x4bee8d  CharacterActor vtable */
  sub_A062A0(0);
  *(this + 17) = &dword_4DD5F8C;   /* +0x44 */
  *(this + 1) = 152;               /* +0x04 = 0x98  (kind/id) */
  *((_BYTE *)this + 72) = 0;       /* +0x48 */
  *(this + 15) = 0;                /* +0x3C */
  *(this + 16) = 0;                /* +0x40 */
  return this;
}
```

So **`PlayerActor : CharacterActor`**, and the derived ctor adds exactly `0x74 - 0x4C = 0x28` bytes.

### 1.2 The constructor — `0x01216E90` → `0x0120D250`

`0x01216E90` is a 13-byte thunk in the band `RULES-RE.md` §2 warns about (`0x12xxxxx`); `lookup_funcs`
said *"Not a function"*, so it was `define_func`'d. Bytes at `0x01216E90`:

```
55 8B EC 8B 4D 08 5D E9 B4 63 FF FF
push ebp; mov ebp,esp; mov ecx,[ebp+8]; pop ebp; jmp 0x120D250
```

Thunk confirmed: `void __cdecl ctor(void *mem){ real_ctor(mem); }` with `this` in `ecx`. The target was
also undefined; `define_func` gave `0x120D250`–`0x120D2C2` (114 bytes). **Hex-Rays fails at `0x120D292`
(frame mismatch, `RULES-RE.md` §2), so the body is quoted from `disasm`, not the decompiler:**

```
120d250  push ebx / push esi / push edi / mov esi,ecx        ; thiscall, this=esi
120d255  call sub_4BEE80                                     ; base = CharacterActor ctor
120d25a  lea  ecx,[esi+4Ch]                                  ; member at +0x4C
120d25d  mov  dword ptr [esi], offset off_26A2C10            ; PLAYERACTOR VTABLE at +0
120d263  call sub_78C550                                     ; construct dispatcher at +0x4C
120d268  lea  eax,[esi+5Ch]
120d26b  mov  [eax],   offset off_26F7494                    ; delegate #1 {vtable, owner, fn}
120d27a  mov  [eax+4], esi
120d27d  mov  [eax+8], offset sub_11FFFA0
120d271  lea  edi,[esi+68h]
120d274  mov  [edi],   offset off_26A2E70                    ; delegate #2
120d288  mov  [edi+4], esi
120d28b  mov  [edi+8], offset sub_11F8C40
120d284  push eax ; lea ecx,[esi+4Ch] ; call sub_796370      ; subscribe delegate #1
120d297  push edi ; lea ecx,[esi+4Ch] ; call sub_796370      ; subscribe delegate #2
120d2a0  call sub_6CD920 ; push eax ; lea ecx,[esi+4Ch] ; call sub_777350
120d2ae  call sub_429F20 ; push eax ; lea ecx,[esi+4Ch] ; call sub_777350
120d2bc  pop edi / mov eax,esi / pop esi / pop ebx / retn
```

What it initialises, in order: base (`CharacterActor`), own vtable, an **event dispatcher object at
`+0x4C`** (`sub_78C550`), **two delegate adapters** at `+0x5C` and `+0x68` (each `{vtable, owner,
thunk}`), then **four subscriptions** — two onto its own dispatcher (`sub_796370`) and two onto global
singletons returned by `sub_6CD920` and `sub_429F20` (`sub_777350`).

### 1.3 Body or controller?

**Controller.** The whole object is 116 bytes and every non-base field is a hook, not a body:

* no transform / matrix / position, no mesh or render handle, no component array, no faction, no
  animation state — nothing of the shape `CharacterActor` (0x4C) or `GcLCharacter` would carry;
* `+0x0C` is a ref-counted **pointer slot**. Both delegates manipulate it and nothing else:
  `sub_11FFFA0` (delegate #1) takes an incoming ref, `AddRef`s it and
  `_InterlockedExchange(this+12, v2)` — i.e. *assign the thing I am driving*; `sub_11F8C40`
  (delegate #2) releases `this+12` and resets it to `&dword_4DD5F8C` (the null ref) — i.e. *drop it*;
* `+0x4C` is a listener list, `+0x5C` / `+0x68` are `{vtable, owner, fn}` adapters.

A `PlayerActor` therefore **drives something it holds a reference to**; it is not itself a body. Whether
its `CharacterActor` base carries an entity handle was **not** audited here — the base is only 0x4C bytes
and this pass did not enumerate it (*unverified*).

### 1.4 Is it ever created? **No.**

Three independent probes, each able to return non-empty:

| Probe | Result |
|---|---|
| `find_bytes "90 6E 21 01"` (pointer to ctor `0x01216E90`) | **1 match, `0x028F25E8`** — that *is* `desc+0x30`. No other pointer in the image. |
| `find_bytes "B8 25 8F 02"` (pointer to descriptor `0x028F25B8`) | **1 match, `0x028EE398`** — inside the class-info record at `0x028EE378`, i.e. the type-registration blob. **No code and no other data holds the descriptor.** |
| `xrefs_to 0x01216E90` (code refs: direct `call`s) | **0 cross-references** |

Consequence: `sub_A38120(desc, 0)` — the generic "allocate + construct from descriptor" routine — is
**never called with `PlayerActor`'s descriptor**, and no site calls the ctor directly. The class is
*registrable* but never *registered into the world*, and never instantiated. Compare the positive
controls in §2, where the same tools returned 5 code xrefs for a class that *is* used.

---

## 2. `ActionSetPlayerEntityBuilder` — real, **live component**, but not a spawner

Descriptor `0x028E0958` (`get_bytes`, 0x60):

```
028E0958  e0 ab 8d 02 | d4 ab 8d 02 | 00 00 00 00 | 50 d0 69 02   ; +0C = 0x0269D050
028E0968  b7 05 24 a0 | e7 68 79 5d | 30 00 00 00 | 00 …         ; +10, +14 id, +18 size 0x30
028E0998  ff 7f ff 7f | 80 76 1b 01 | …                           ; +30 ctor 0x011B7680
028E09A0  … f0 52 4e 01 | 40 70 a2 00 | 06 00 01 00 | 04 00 00 00
```

* `+0x0C` = `0x0269D050` → ASCII **`ActionSetPlayerEntityBuilder`** (verified by `get_bytes`: the bytes
  there are literally `41 63 74 69 6f 6e 53 65 74 …`). Identity hence confirmed by **name pointer**.
* `+0x18` = **`0x30`** — matches the dispatch and the TSV.
* `+0x30` = `0x011B7680` ctor. **Caveat:** the id at `+0x14` reads `0x5D7968E7` = **1,568,238,823**,
  which does **not** equal the dispatch/TSV value `1568237799` (`0x5D7A6C67`). The class is the right
  one (name string), so the **TSV id for this row is wrong** — another instance of `RULES-RE.md` §1.

### 2.1 Constructor — placement ctor `0x011B7680` (quoted disasm)

```
11b7680  push ebp; mov ebp,esp; push esi
11b7684  mov esi,[ebp+8]                    ; mem
11b7687  mov ecx,esi
11b7689  call sub_6C80D0                    ; base ctor
11b768e  mov eax, offset dword_4DD5F8C
11b7693  mov dword ptr [esi], offset off_269EC50     ; vtable
11b7699  mov [esi+24h], eax   /  11b769c mov [esi+28h], eax   ; two null refs
11b76a1  mov [esi+8], 0        /  11b76ae mov [esi+10h], al = 0
11b76a4  mov [esi+2Dh], ax = 0 /  11b76a8 mov [esi+2Ch], al = 0
11b76b1  pop esi; pop ebp; retn
```

Zero allocation, zero registration. A twin default ctor `sub_11B0750` (0x2F bytes) does the same field
init without the `mem` argument.

### 2.2 Is it live? **Yes — this is the control case for §1.4.**

* `xrefs_to 0x11B0750` → **5 code xrefs** (`0x10F4DEB`, `0x10F4DF3`, `0x1479FF5`, `0x1535D20`,
  `0x1642951`).
* `xrefs_to 0x11A5C60` (its destructor) → **6 code xrefs** (`sub_10EC500`, `sub_11B0780`,
  `sub_146B860`, `sub_1535D30`, `sub_163B790`, …).
* `sub_10EC500` shows the ownership: a larger object (vtable `off_26954C8`) **owns two of these
  components**, destroyed at `this+0x1C` and `this+0x4C`:

```c
*this = (int)&off_26954C8;
sub_A385C0(1);
sub_11A5C60(this + 19);   /* 0x10ec51b  dtor of builder #1  (+0x4C) */
sub_11A5C60(this + 7);    /* 0x10ec523  dtor of builder #2  (+0x1C) */
```

So `ActionSetPlayerEntityBuilder` is a **0x30-byte component embedded (twice) in a live player-side
object** — not dead code.

### 2.3 Does it build and register an entity? **It assigns; it does not spawn.**

Its work method `sub_11B76C0(this, a2, a3, a4)` — 2 code callers (`sub_11C2BE0`, `sub_11C2C50`):

```c
v17 = &dword_4DD5F8C;                                  /* null ref */
if ( *(this + 46) == 0 )                               /* +0x2E flag */
  v8 = sub_A0BDE0(byte_4DD5FA0, 0, a3);                /* resolve/create ref from a3 */
else
  v6 = *(this + 40);                                   /* reuse cached ref at +0x28 */
...
sub_130B400(&v17, a4);                                 /* 0x11b77cb  route through a4 */
...
v11 = _InterlockedExchange((__int32 *)(a2 + 180), v10);/* 0x11b77a6  WRITE INTO a2+0xB4 */
```

Read literally: it takes an **existing** target `a2`, produces/borrows a ref-counted object, and stores
it into **`a2+0xB4`** (or hands it to `sub_130B400`). There is:
* **no** call to `sub_A38120` / any descriptor-keyed constructor,
* **no** `HandleManager` call, no `sub_8FC2B7`-style insert (the registration primitive MP's
  `sub_B3B57B` uses — `mp-binary-first-pass.md` §4),
* **no** allocation larger than a ref-counted helper.

**It is the "attach the player's entity reference" step, not "create a body".** It presupposes the body
already exists — exactly the piece SP lacks.

---

## 3. The puppet path — types present, **no live producer or consumer**

`find_regex "^(…)$"` over the string cache returned all eight names, so the lead is real:

```
0x2695C98 PuppetPlayActionEvent   0x2695CC4 PuppetControlEvent   0x269D050 ActionSetPlayerEntityBuilder
0x26A02E4 PlayerActor             0x26C1B48 CLPuppet            0x26F7DC4 DrcPuppeteer
0x271D4C4 PuppetActionData        0x27229AC PuppeteerComponent
```

### 3.1 `PuppetControlEvent` (vtable `0x02697180`)

The only code that constructs one is `sub_112E5D0` — an allocator+ctor:

```c
v2 = sub_A085B0(0x1Cu, 4, dword_4DD5EE0);     /* alloc 28 bytes */
v3 = sub_4061F0(28, 4u, v2);
sub_650DF0(v3);                                /* base ctor */
*(v4 + 8)     = 0;
*(v4)         = &off_2697180;                  /* 0x112e612  vtable */
*(v4 + 12)    = &dword_4DD5F8C;                /* null ref */
*(v4 + 16)    = &dword_4DD5F8C;                /* null ref */
*(v4 + 24)    = 0;
*(v4 + 20)    = 1092616192;                    /* 0x41200000 = 10.0f */
sub_1129160(this);
```

The vtable is live (2 code refs: this ctor and dtor `sub_1115C80`), so the **class is compiled with a
real ctor and dtor**. But:

> `xrefs_to 0x112E5D0` → **1 xref, type `data`, at `0x026971A0`** — which is `0x02697180 + 0x20`, i.e.
> **`PuppetControlEvent`'s own vtable slot 8** (a virtual clone/factory entry).

No function outside the class calls the ctor. The only way to obtain an instance is to clone one from an
instance — and nothing creates the first instance. **Producer: none.**

### 3.2 `PuppetActionData` (vtable `0x0271E858`)

`xrefs_to 0x0271E858` → 2 data refs: `0x1B2A5BB` (raw, no function — type-registration slot) and
`sub_1B31490`, which is its **destructor** (loops 5 slots, releases each ref, resets to 0, calls
`sub_9EE2A0`). Again: registration + teardown, no live producer.

### 3.3 Receiver side

The only plausible receive hooks found are `PlayerActor`'s two delegate thunks (§1.2), which
assign/drop the ref at `PlayerActor+0x0C` (`sub_11FFFA0` / `sub_11F8C40`). They *can* act as an
event consumer, but **nothing binds them to `PuppetControlEvent`** in this pass, and they require a live
`PlayerActor` — which §1.4 proves does not exist. No `SendEvent`-style dispatch site referencing either
puppet vtable was found.

**Verdict for §3: warehouse.** The types, vtables, ctors and dtors are compiled in (they come in with
`CLPuppet`/`PuppeteerComponent` headers), but there is **no sender and no reachable receiver** in SP.
They are the compatibility residue of the shared engine framework, exactly as `mp-binary-first-pass.md`
§6 predicted for `ActionSetPlayerEntityBuilder` / `PlayerActor` / `PuppetActionData`.

---

## 4. Registration — nothing to register

`PlayerActor`'s class-info record `0x028EE378` (`get_bytes`, 0x60) contains, at +0x20, the **only**
pointer to the descriptor in the whole image:

```
028EE378   00 00 00 00 | 74 56 ea 6c | 53 55 8b 2e | 00 00 13 00
028EE388   00 00 00 00 | 30 01 00 00 | 00 00 00 00 | 00 00 00 00
028EE398   b8 25 8f 02 | a0 e3 8e 02 | 01 00 00 00 | 02 35 d6 db   ; descriptor ptr at +0x20
028EE3A8   23 35 d6 db | 00 00 13 00 | a0 01 00 00 | 00 00 00 00
028EE3B8   18 26 8f 02 | 78 26 8f 02 | 01 00 00 02 | 9e b5 e2 5f
```

That is a **type record** (type id, sizes, sibling pointers) — the thing that makes the class enumerable
from `class-info-map.tsv`. It is *not* a live-instance registry. The two things that would have to exist
for a *body* are absent:

1. an **entity handle** linkage — no `HandleManager` / insert call reaches a `PlayerActor` (nothing
   constructs one, §1.4);
2. insertion into a manager's live list — the SP analogue of MP's `sub_8FC2B7` insert was not found in
   any `PlayerActor` path because there is no path.

The ref slot at `PlayerActor+0x0C` is the closest thing to an entity linkage, and it is filled **from an
event payload** (`sub_11FFFA0`), which is circular: it needs a `PlayerActor` first.

---

## 5. Verdict — blunt

**There is no usable second-player path in `AC4BFSP.exe`. There are type definitions with no live
producer and no call site.**

| stage | proven? | evidence |
|---|---|---|
| **construct** (class is constructible) | **YES, in principle** | descriptor `+18`=0x74, `+30`=ctor `0x01216E90` → `0x120D250`, base ctor installs `off_1E47070`; derived ctor installs `off_26A2C10` at 0x120d25d |
| **construct** (anything actually does it) | **NO — proven absent** | ctor pointer: 1 ref, its own descriptor slot; descriptor pointer: 1 ref, its own type record; `xrefs_to` ctor: 0 code refs |
| **drive** (event path moves it) | **NO** | `PuppetControlEvent`'s ctor has 1 ref, its own vtable slot; no sender; the two delegate hooks that could receive it need a live `PlayerActor` |
| **register** (inserted in a live registry) | **NO** | no manager insert, no handle; only a static type record |
| **perceive** (AI sees it) | **NO** | consequence of the above — nothing to perceive |

**What this changes for the mod.** The `PlayerActor`/puppet avenue is **closed as a mirror and closed as
a body**. It is not "a better mirror" and not "a body the host's AI can perceive": the class is a
controller, weighs 116 bytes, holds a ref to something else, and nothing in SP ever brings one to life.
Effort spent wiring it would be spent re-implementing, from outside, every piece §1.4–§4 shows is missing
(entity, handle, registration) — i.e. exactly the work `BLOCKER-RE-TRIAGE.md` §1 already scopes, with an
extra 116-byte middleman and no engine support.

**The one positive the pass produced is a design hint**: `ActionSetPlayerEntityBuilder` is a *live*
component whose job is "attach this player's entity reference (into `+0xB4` of the player object)". That
naming and shape (an entity-ref slot at a fixed offset on the player object) is the same pattern the
hand-rolled mirror needs — a *slot* on an existing object that holds a ref to the body — not a new
actor class.

### Method / coverage (`RULES-RE.md` §3, §6)

* **Binary:** `AC4BFSP.exe` only (SP). MP was not re-opened; the MP contrasts come from
  `ops/evidence/mp-binary-first-pass.md`. No claim here is about "the engine" — only about the SP build.
* **Address families covered for the absence claims:** absolute 32-bit pointers (`find_bytes`, whole
  image, `limit 12`) and **code call sites** (`xrefs_to`, which resolves direct `call rel32` without an
  absolute pointer). The 24 vtable entries read at `0x026A2C10` contain no `0x01216E90`, so there is no
  vtable-held constructor either.
* **Not covered:** indirect dispatch through a computed index into an un-opened table; a *derived*
  class of `PlayerActor` that nothing declares in the name pool (would still need `off_26A2C10` or the
  ctor, both single-ref); the contents of `CharacterActor` (`0x4C`) — *unverified* whether the base
  holds an entity handle.
* **Positive controls (so "0" means absent, not broken):** `xrefs_to 0x11B0750` → 5 code refs and
  `xrefs_to 0x11A5C60` → 6 code refs in the same session; `find_bytes` returned ≥1 hit for every pattern
  tried, in `.text` (`0x11fff6b`, `0x120d25f`) and `.rdata` (`0x28f25e8`, `0x28ee398`, `0x28dacc8`);
  `find_regex` returned 8/8 names requested.
* **Hex-Rays failures:** `0x01216E90` and `0x0120D250` and `0x011B7680` all failed to decompile
  (`failed at 0x120d292` / `<no function>`). Per `RULES-RE.md` §2 these are **boundary/frame** problems,
  not absence — handled with `define_func` + `disasm` and quoted as instructions above.
* **Indexes not used as evidence:** `class-info-map.tsv` was consulted only to corroborate the base
  class id; the §2 id mismatch (`0x5D7968E7` on-disk vs `1568237799` in the TSV) is another reason not to
  cite it.

### Artifacts

* IDB: `D:\AC4-RE\ida\AC4BFSP.exe.i64`, session `b2eaa1ee` (closed after this pass).
* Key addresses: `PlayerActor` desc `0x028F25B8`, vtable `0x026A2C10`, ctor thunk `0x01216E90`, ctor
  `0x0120D250`, base ctor `0x4BEE80`, delegates `0x11FFFA0` / `0x11F8C40`;
  `ActionSetPlayerEntityBuilder` desc `0x028E0958`, vtable `0x0269EC50`, ctors `0x011B7680` /
  `0x011B0750`, dtor `0x11A5C60`, work method `0x11B76C0`;
  `PuppetControlEvent` vtable `0x02697180`, ctor `0x112E5D0`, dtor `0x1115C80`;
  `PuppetActionData` vtable `0x0271E858`, dtor `0x1B31490`.

## Correction (2026-11-10, orchestrator re-check)

This file reported a discrepancy: *"`ActionSetPlayerEntityBuilder`'s on-disk id at `+0x14` is `0x5D7968E7`
(1,568,238,823), **not** the TSV's 1568237799"*. **That is an arithmetic error in this report, not a data
defect.** `0x5D7968E7` = **1,568,237,799**, and `zlib.crc32(b"ActionSetPlayerEntityBuilder")` = 1,568,237,799
= `0x5D7968E7`. The class map is correct; no id column is in doubt.

Re-verified for the row set that matters here:

```
ActionSetPlayerEntityBuilder  crc32 = 1568237799  0x5D7968E7   TSV: 1568237799
PlayerActor                   crc32 = 4229420546  0xFC17D602   TSV: 4229420546
GcLShip                       crc32 = 1961215795  0x74E5C733   TSV: 1961215795
CharacterActor                crc32 =   34170278  0x020965A6   TSV:   34170278
```

Worth recording because a false "the map is wrong" claim is more damaging than the missing finding it
accompanied: it would have put every conclusion built on `class-info-map.tsv` back into doubt for no reason.
