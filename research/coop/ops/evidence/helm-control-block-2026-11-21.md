# The 16-byte helm/control block (`msg+0xF0` → `ship+0x500`): handler, fields, producer, persistence

date: 2026-11-21 · idb `ref/ida/AC4BFSP.exe.i64` (opened from `D:\AC4-RE\ida\AC4BFSP.exe.i64`), imagebase `0x400000`
session: `c2e10d9a` (closed, `saved:true`)
Closes Q3/§Q5-item-1 of `helm-state-2026-11-21.md`.

Scope tags: **PROVEN** = instruction quoted below, read from the idb this session.
**PARTIAL** = a stated address band only. **UNPROVEN** = searched/read but not established.

Object identity (carried from the previous file, re-used here only via quoted fields): `GcLShip` logic
object = the object that owns `+0x39A` (helm flag), `+0x398/+0x399` (gate bytes), `+0xA4` (controlling
entity handle), `+0x570` (possessor object), `+0x540`, vtable `0x026A34E8`. Every claim about
`ship+0x500..0x50F` below is qualified with which function and which base register it was read from.

---

## Q1 — `sub_1228310`, the ship message handler — **PROVEN**

Signature in the idb: `unsigned int __fastcall sub_1228310(unsigned int a1, int a2, int a3)`.

* `a1` = a callback/holder **wrapper**; `v3 = *(_DWORD **)(a1 + 12)` (first decompiled statement) — so
  **`esi = *(a1+12)` is CONFIRMED** and `esi`/`v3` is the `GcLShip` object. `a1` itself is later passed to
  `sub_A014A0(*(void **)(v23 + 12), dword_4DEAE98, 0)`, i.e. the same ship.
* `a2` is unused in the decompiled body.
* `a3` (= `v5`) is the **message object**: `+0x0C` kind, `+0x10` sender handle, `+0xDC/+0xE0/+0xE4/+0xE8`
  small fields, `+0xF0` the 16-byte block, `+0x100` a byte, `+0x134…` arrays, `+0xDB0…` arrays.
* Call path: `sub_122D6A0` (`0x122D6A0`, 13 bytes) is the registered adapter:
  `return sub_1228310(a2, a1, *a3);` — and the pointer `0x0122D6A0` sits at `0x28E8210`
  (`find_bytes "A0 D6 22 01"` → `0x28e8210`; no code xref to that address — a data table entry).
  `xrefs_to 0x1228310` → 1 xref, from `0x122D6AC` inside that adapter. So the handler is dispatched
  by the engine's message router, not called by ship code.

### Sender guard (re-read this session)

```
122833C mov  ecx, [edi+10h]      ; msg+0x10 : sender handle
122833F mov  eax, [ecx+8]
1228342 mov  ecx, [ecx]
1228344 sar  eax, 1Fh
1228347 and  ecx, eax            ; weak-ref decode -> sender entity
1228349 mov  eax, [esi+0A4h]     ; ship+0xA4 : the entity that controls the ship
122834F mov  [ebp+arg_0], ecx
1228352 cmp  ecx, eax
1228354 jnz  loc_1228570         ; not the owner -> parked path (+0x961/+0x963), never applied
```

### The switch — it is a **byte-indexed** table, not a 54-entry jump table

```
122835A mov   edx, [edi+0Ch]     ; message kind
1228360 cmp   edx, 35h           ; kinds 0..0x35
1228369 movzx edx, ds:byte_12286E8[edx]   ; kind -> case index
1228370 jmp   ds:jpt_1228370[edx*4]
```

Resolved case values (decompiler, all reachable only through the sender guard):

| kind | body | effect |
|---|---|---|
| `2` | `0x122848C` | `sub_6F5F70(ship+0xA4)` → `sub_15441D0(&obj)` — controller interface call, no ship write |
| `4` | `0x122841D` | `vtable+428(ship)` → `vtable+200(ship, 1, al==0)`; `vtable+296(ship, 1)` |
| `8` | `0x1228377` | only if `msg+0xDC == 7`: `sub_5220E0(sender)`, builds a 415-tagged object, `sub_7F3670(msg+0xC8)`, `sub_1541930(msg+0xE0)`, `msg->flags |= 0x80`, `sub_64A020(obj, sender)` |
| `9` | `0x12284A8` | `sub_11FE840(ship, *(uint8*) (msg+0xE8))` — **helm lever** |
| `0xD` | `0x12284BF` | **`*(_OWORD*)(ship+0x500) = *(_OWORD*)(msg+0xF0)`** — the 16-byte block |
| `0xE` | — | `*(uint8*)(ship+0x540) = *(uint8*)(msg+0x100)`; `sub_1200670(ship)`; if true → event `dword_4DEADC0` |
| `0x18` | `0x1228454` | loop 14×: `vtable+308(ship, i, msg+0x134 + i*0xE4)` (14 × 228-byte records) |
| `0x1B`,`0x1E` | — | if `vtable+388(ship)==0 && vtable+392(ship)==0 && *(uint8*)(ship+0x398)`: `ship[0x1E8] = sender_entity` (ship+0x7A0) |
| `0x1F` | `0x12283D9` | if `*(uint8*)(ship+0x398)`: `sub_70E810(entity[23])` → `sub_11DDAB0(res, msg+0xDB0, msg+0xDB8, *(uint8*)(msg+0xDAC))` |
| `0x37` | — | `sub_11E9ED0(*(_DWORD*)(msg+0xDC0))` |
| other | `default` | `return` — nothing |

So **kind `0xD` is the only case that writes the 16-byte control block**, and `0x12284C7` is the only
write of `ship+0x500..0x50F` in a ship-class function found anywhere in the swept bands.
(Case 9 is the helm lever; case `0xE` writes one byte at `ship+0x540` from `msg+0x100` — that is the
field `sub_121F710` treats as a predicate, so `+0x540` is *also* message-fed, same guard.)

---

## Q2 — The 16 bytes at `ship+0x500`, field by field — **PARTIAL (coverage stated)**

Method: `search_text` regex `\+50[0-9A-F]h`, `include:disasm`, `code_only`, case-sensitive, which matches
any operand with a displacement of `+0x500`…`+0x50F` on any base register (so byte, word, dword, xmm and
`lea` forms are all caught). Bands run: **0x1100000–0x1400000 (127 hits), 0x1400000–0x1800000 (115),
0xE00000–0x1100000 (54)**. `0x400000–0xE00000` **timed out** (see [NOT FOUND]).

| off | type | reader (address → function) | what the value does |
|---|---|---|---|
| `+0x500` (4 B) | — | **no reader found** in the swept bands. Only writers: `0x12284C7` (this handler), `0x1216D94`, `0x1234FA9` (below). | unread → **measurement: no consumer** |
| `+0x504` (float) | `float` | `0x1205AB4 sub_1205A70` `movss xmm0,[esi+504h]`; `0x1205DA4 sub_1205D60` same; `0x1208422 sub_1208390` same; `0x121153B`+`0x121166A sub_12114D0`; `0x121F823 sub_121F710` (`comiss`-style compare via `*(float*)(v2+1284)`) | **a scalar distance/scale**, not an angle (see Q3) |
| `+0x505`,`+0x506`,`+0x507` | — | no byte-form access found in the swept bands | unread |
| `+0x508` (4 B) | dword | `0x11F6FA6 sub_11F6FA0`: `return *(this + 322)` — a 7-byte `__thiscall` getter returning `+0x508`; `0x1235C72 sub_1235600`: `mov ecx,[eax+508h]` (integer use) | getter + one integer consumer. **Class identity of both readers UNPROVEN** (neither touches `+0x39A/+0xA4/+0x570`) |
| `+0x509`…`+0x50B` | — | none | unread |
| `+0x50C` (4 B) | — | **none on the ship class**. All `+50Ch` hits in these bands belong to other classes (e.g. `0x12C711A`, `0x13FDE40`, `0x151013C mov dword ptr [esi+50Ch], offset off_26F0898` — a vtable slot, definitively another class) | unread |
| `+0x50D`…`+0x50F` | — | none | unread |

**Intersection test (the negative that matters):** of the 168 hits from `\+(0CCh|0D0h|39Ah)` in
`0x11E0000–0x1250000`, **no function that reads any `+0x50x` field also reads `+0xCC`** (the sail state).
The two reader sets are disjoint. So no reader of this block is in the sail-state path.

Writers of the whole block (all `movaps`, i.e. wholesale copies — nobody writes a single field):

```
12284BF movaps xmm0, xmmword ptr [edi+0F0h]   ; msg+0xF0       (7-byte insn; IDA renders the label line 0x12284BF only)
12284C7 movaps xmmword ptr [esi+500h], xmm0   ; -> ship+0x500  [case 0xD; PROVEN]
1216D94 movaps xmmword ptr [esi+500h], xmm2   ; computed vec   [sub_1216480; ship identity UNPROVEN]
1234FA6 movaps xmm0, xmmword ptr [eax]        ; *returned ptr
1234FA9 movaps xmmword ptr [esi+500h], xmm0   ; -> ship+0x500  [sub_1234CE0; SHIP IDENTITY PROVEN]
```

`sub_1234CE0` is proven to be a ship-class function: in the same basic block it reads
`0x1234F45 cmp byte ptr [esi+399h],0`, `0x1234F4E mov ecx,[esi+570h]`, `0x1234F5B mov edi,[esi+0A4h]`,
`0x1234F74 cmp byte ptr [esi+398h],0`, and writes `[esi+144h]` / `[esi+148h]`. The block's source there is
the controller object: `edi = sub_5200C0(*(ship+0xA4)-derived, sub_146A300())`, then
`eax = [edi]` / `edx = [eax+168h]` / `call edx` / `movaps xmm0,[eax]` — i.e.
**`ship+0x500 = *(the 16 bytes returned by controller->vtable[0x168]())`**.
`xrefs_to 0x1234CE0` → exactly one: `0x1236110` (8-byte thunk), whose only reference is a **data**
reference from `0x26A15B8` — a vtable slot. So this is a virtual method of the ship/controller class,
not a plain helper, and no direct caller exists to date it.

`sub_1216480`'s `esi` is **not proven** to be the ship: a bounded scan of `0x1216480–0x1216F00` for
`+0A4h/+570h/+398h/+399h/+39Ah/+540h` returned exactly one hit, `0x1216E36 movaps [esi+540h], xmm0`, and
`+0x540` alone is not sufficient (it is a message-written byte, but the same offset exists in other
classes). It writes `+0x4E0`, `+0x4F0`, `+0x500`, `+0x528` with interpolated values and does quaternion
math (`rsqrtps`, shuffles). Treat it as **an unclassified 16-byte writer at the same offset**, not as a
ship ticker.

---

## Q3 — Which byte is rudder, which is throttle — **[UNPROVEN], with a strong negative**

No field of `ship+0x500..0x50F` has a reader that feeds steering, sail state, or a heading target.
The requirement in the dispatch ("require a reader that feeds steering or sail behaviour") is **not met
by any byte**, so no field is named.

The strongest evidence available, quoted:

1. **`+0x504` is a length, not an angle.** `sub_12114D0` (`0x12114D0`) is a ship function
   (`a1+164` = `+0xA4`, `a1+1392` = `+0x570`) and does:
   `v8 = _mm_mul_ps( _mm_shuffle_ps(*(float*)(a1+1284), …0), v7[1] );` — `a1+1284` = **`+0x504`** is
   broadcast and multiplied into a transform row to produce a point. It also resolves
   `sub_105B470(*(int***)(a1+1392))` (the entity of the `+0x570` possessor). That is a
   "point at distance `ship[+0x504]` along an axis, relative to the possessor" computation —
   camera/aim/spot geometry, not rudder.
2. **`+0x504` is used as a radius in a distance test.** `sub_121F710` (`0x121F710`, another ship message
   handler: `v2 = *(a1+12)`; reads `v2+0x504`, `v2+0x540`, `v2+0x570`, `v2+0x73C`):
   `if ( v37 > (float)(v36.m128_f32[2] + (float)(*(float *)(v2 + 1284) * 2.0)) )` →
   builds a `12`-tagged object and fires `sub_A014A0(ship, dword_4DEAD7C, 0)`.
   A float compared against a *distance* is a range, not a wheel angle.
3. **No link to `+0xCC`.** As above, the reader sets of `+0x50x` and `+0xCC` are disjoint in the swept
   bands. The sail state remains the discrete dword read as `cmp dword ptr [esi+0CCh], 1/2/3`
   (`0x12209F1`, `0x1220A28`, `0x11F5B51`, `0x12068BD`).
4. No reader anywhere in the swept bands consumes `+0x500` or `+0x50C`, and none consumes
   `+0x505..+0x507` or `+0x509..+0x50B`. A 16-byte block where 11 of 16 bytes have no reader is not
   plausibly "throttle + rudder + heading target".

**Where rudder/throttle actually live is still NOT FOUND** (same conclusion as the previous file, now with
one more negative: not in this block). The one concrete new lead is that the ship fetches the block
**from the controller object's vtable slot `+0x168`** — that returned structure, not `ship+0x500`, is the
more likely home of genuine control state.

---

## Q4 — The local input path that produces the message — **[UNPROVEN] / producer not located**

What is proven:

* The **receiving** end is the guard + switch above: only `sender == *(ship+0xA4)` may apply, so the
  message is by construction "the owning entity tells the ship what to do".
* The **ship-side** fill of the same 16 bytes does **not** come from input sampling: it is a wholesale
  copy out of `controller->vtable[0x168]()` at `0x1234FA6/0x1234FA9` (Q2). No per-field, per-axis write
  to `ship+0x500` exists in any band swept.
* Because the block is transferred as one `_OWORD` and applied unconditionally and idempotently, it is
  **state-shaped, not command-shaped**: re-sending it N times per second gives the same result as once.
  (Contrast case 9, which is a rising-edge command into `sub_11FE840`, which itself early-outs when the
  flag is unchanged at `0x11FE849`.) Whether it *is* re-sent per tick cannot be answered without the
  producer.

Patterns run to find the producer — all empty:

| attempt | result |
|---|---|
| `movaps xmmword ptr [x+0F0h]` (whole ship band `0x1100000–0x1400000`) | 7 hits, all outside the ship class (`0x11A1CAD`, `0x11BAE9A`, `0x11BB5DE`, `0x128920E`, `0x13C8F27`, `0x13D7A12`, `0x13D8A2F`) — none writes a message with kind `0xD` |
| `movss dword ptr [x+0F0h/F4h/F8h/FCh]`, same band | 70 hits, all plain vector setters (`sub_12A7490`, `sub_137D750`, `sub_1336490`, …) |
| `\+0Ch\], 0Dh` (store of the kind) over `0x1000000–0x1400000` | 1 hit: `0x11E60E2 sub_11E5EF0` — a 32-entry 4-dword table initialiser (`v1[3]=32`, stride 8), **not** a message builder |
| `find_bytes "A0 D6 22 01"` / `"10 83 22 01"` (handler pointer in data) | 1 hit (`0x28E8210`, the router table slot) / 0 hits |
| `xrefs_to 0x28E8210` | 0 code xrefs — table is walked generically |

So the identity of the function that packs `msg+0xF0` from local input is **NOT FOUND**. For a co-op lane
this matters: without the producer we cannot say whether the 16 bytes are an axis snapshot, an
already-resolved control vector, or something the engine derives server-side.

---

## Q5 — Persistence: do these fields get re-derived per tick?

Per field (ship class only, i.e. functions proven to touch `+0x39A/+0xA4/+0x570`):

* **`+0x500..+0x50F` is not integrated or recomputed per tick by any code found.** There is no
  `addss [ship+500h], xmm` style ticker anywhere on the ship class in the swept bands (the only `addps`
  accumulators at `+0x500` are `0xFC6A42/0xFC6A49` and `0xFE7848/0xFE784F`, which are other classes'
  vector accumulators, and `0x1129C96/0x1129C9E` `addss` on an unrelated class).
* The only ship-class writer is a **wholesale copy** (`0x1234FA9`, from `controller->vtable[0x168]()`),
  reached through a vtable slot (`0x26A15B8`) whose call frequency is **UNPROVEN** (single caller is an
  8-byte thunk; no direct call sites to date it). If that method is re-invoked each time the controller is
  (re)attached or refreshed, a mod write to `+0x500` is overwritten at that moment; if it runs once at
  attach, the write persists.
* The message path (`0x12284C7`) can also overwrite the block at any time the owner sends kind `0xD`.

This is **not** the hull `+0xD0` situation (where `sub_1211EE0` rewrites the value every regen tick) —
there is no arithmetic ticker here. But it is also **not** the clean `+0x39A` situation, because a
second, non-message writer exists on the ship class.

---

## Q6 — Verdict for a helm-control sync lane

**(C) undetermined** — with these checks done and these outstanding.

Done (all quoted above):

1. handler fully mapped, kind `0xD` confirmed as the sole writer of the block from a message, sender-gated
   by `sender == *(ship+0xA4)`;
2. all 16 bytes enumerated against three contiguous code bands (0xE00000–0x1800000): only `+0x504`
   (float distance) and `+0x508` (dword) have any reader at all, and no reader feeds `+0xCC`, a rudder
   integrator, or a heading target;
3. one ship-class non-message writer found and identified (`0x1234FA9`, from `controller->vtable[0x168]()`);
4. no per-tick arithmetic writer of `+0x500..+0x50F` exists;
5. the block is state-shaped (whole-`_OWORD` copy, idempotent), so re-sending is safe — but that does not
   make it a control channel.

Outstanding:

* the producer of `msg+0xF0` (Q4) — needed before any claim about what a co-op lane would have to synthesise;
* the meaning of `controller->vtable[0x168]()`'s returned struct, and whether that vtable slot is invoked per tick;
* code band `0x400000–0xE00000` (the `sub_5xxxxx`/`sub_6xxxxx`/`sub_9xxxxx` engine helpers, incl.
  `sub_6F5F70`, `sub_105B470`) was **not** swept for `+0x50x` — a reader there is possible and untested.

If someone nevertheless wants to *try* the write (mechanically simple, effect unproven):

```c
// x = GcLShip logic object (owns +0x39A / +0x540 / +0xA4). NOT the entity, NOT the controller.
// Faithful equivalent of the engine's own apply at 0x12284C7:
memcpy((char *)ship + 0x500, payload16, 16);
// i.e. *(__m128 *)((char *)ship + 0x500) = _mm_loadu_ps((const float *)payload16);
```

and the corresponding "it is re-derived" inject point, if that is later proven:

```c
// controller object = the object behind ship+0xA4 ; the engine copies
//   *(__m128*)(ship+0x500) = *(return of controller->vtable[0x168]())
// at 0x1234FA6..0x1234FA9, so the input-side address for a lane would be the writer
// of that returned 16-byte struct (NOT FOUND this session).
```

**Recommendation:** do not build the helm sync lane on this block. Build it on `sub_11FE840`
(`+0x39A`) as the previous file concluded, and only revisit `+0x500` after the controller vtable
slot `+0x168` and the `msg+0xF0` producer are identified.

---

## [NOT FOUND] — every pattern run this session

| # | target | pattern / tool | range | result |
|---|---|---|---|---|
| 1 | readers/writers of `+0x500..+0x50F` | `search_text` regex `\+50[0-9A-F]h`, disasm, code_only | `0x1100000–0x1400000` | 127 hits, all enumerated in Q2 |
| 2 | same | same | `0x1400000–0x1800000` | 115 hits — all other classes (vtable slots at `+0x500/+0x50C`, e.g. `0x151013C`, `0x151ECBC`) |
| 3 | same | same | `0xE00000–0x1100000` | 54 hits — all other classes (`0xEA3CD0`, `0xFC6A30`, `0xFE7730`, …) |
| 4 | same | same | `0x400000–0xE00000` | **TIMED OUT at 60 s — NOT COVERED** |
| 5 | message-block producer | `movaps xmmword ptr [x+0F0h]` | `0x1100000–0x1400000` | 7 hits, none ship-class |
| 6 | message-block producer | `movss dword ptr [x+0F0h/F4h/F8h/FCh]` | `0x1100000–0x1400000` | 70 hits, all vector setters |
| 7 | message-kind producer | `\+0Ch\], 0Dh` | `0x1000000–0x1400000` | 1 hit (`0x11E60E2`), table init, not a message |
| 8 | handler registration | `find_bytes "A0 D6 22 01"` | whole image | 1 (`0x28E8210`); `"10 83 22 01"` → 0 |
| 9 | registration site | `xrefs_to 0x28E8210` | — | 0 code xrefs |
| 10 | ship identity of `sub_1216480` | `search_text` regex `\+(0A4h\|570h\|398h\|399h\|39Ah\|540h)` | `0x1216480–0x1216F00` | 1 hit (`0x1216E36 +540h`) → identity still **UNPROVEN** |
| 11 | `sub_1234CE0` callers | `xrefs_to 0x1234CE0` | — | 1 (`0x1236110` thunk), data-referenced from `0x26A15B8` (vtable slot) |
| 12 | `sub_1228310` callers | `xrefs_to 0x1228310` | — | 1 (`0x122D6A0` adapter thunk) |
| 13 | sail-state intersection | `search_text` regex `\+(0CCh\|0D0h\|39Ah)` | `0x11E0000–0x1250000` | 168 hits; **empty intersection with the `+0x50x` reader set** |

No function boundaries were created or destroyed this session. No hashes were encountered
(`dword_4E04A30/4E04A68/4DEADF8/4DEAEA0` remain zero in the static image per the previous file), so
`known.py` was not needed.
