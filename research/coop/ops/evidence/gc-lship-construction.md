# GcLShip construction — can a real GcLShip drive the ghost ship's health?

Plan item **D2**. Question: can a proper `GcLShip` be constructed for the ghost ship so the real
health setter `sub_1225A10` works (events, clamp, HUD fraction), instead of `WriteShipHullHPRaw`
(straight store to `+0xD0`)?

Binary: `AC4BFSP.exe.i64` (imagebase 0x400000), IDA Pro 9.3 via ida-pro-mcp.
Provenance of quotes:
* `[live]` = disassembled/decompiled from the current IDB in this session.
* `[tree]` = `C:\Users\Administrator\ac4-decomp\<VA>.c` (prior full IDA dump of the same database;
  not re-disassembled this session — flagged in UNPROVEN).

---

## 0. Verdict (short)

**CONSTRUCTIBLE.** `GcLShip`'s constructor `sub_1224300` takes **no arguments** (plain `__thiscall`,
`ecx = this` only), calls the base constructor, writes the vtable, initialises every sub-object it
owns, and leaves `+0x444`, `+0x570`, `+0x578` explicitly **zero** and `+0x5D0` at the engine's empty
refcount sentinel.

But construction alone is **not sufficient** for the setter: the health path is bound to the
**entity pointer at `+0xA4`**, and to the pointers that a separate *bind* routine
(`sub_1234CE0`) derives from that entity (`+0x570`, `+0x578`, `+0x584`, `+0x580`). A ship with
`+0xA4` still at its ctor placeholder (`{ -1, 0 }`) will fault inside the setter's own lazy-init of
`+0x444`.

So the accurate verdict is: **constructible, and not bound at construction — but the health
behaviour is bound at *bind* time.** The two are separable, which is exactly what the ghost-ship
project needs.

---

## 1. Constructor: `sub_1224300` `[live]`

### 1.1 Identification

Writers of vtable `off_26A34E8` = the only two places the immediate appears:

```
tools.ida.xrefs_to(0x26A34E8) ->
  0x121e8ec  mov dword ptr [esi], offset off_26A34E8   (inside sub_121E8E0, the destructor)
  0x122430d  mov dword ptr [esi], offset off_26A34E8   (inside sub_1224300, the constructor)
```

IDA had **no function defined** covering `0x1224300` in this database (gaps after the
adjustor-thunk cluster `sub_1224270..sub_12242E0`). Raw bytes prove the entry point:

```
0x12242E8: cc cc cc cc cc cc cc cc                          ; padding
0x12242F0: 55 8B EC 8B 4D 08 5D E9 B4 C5 FF FF             ; jmp-thunk -> ~0x121E8B0
0x12242FC: cc cc cc cc
0x1224300: 55 8B EC 51 56 57 8B F1                          ; push ebp; mov ebp,esp; push ecx; push esi; push edi; mov esi,ecx
0x1224308: E8 F3 83 1B 00                                   ; call sub_13DC700   (base ctor)
0x122430D: C7 06 E8 34 6A 02                                ; mov dword ptr [esi], offset off_26A34E8
```

`define_func(0x1224300)` returned `start=0x1224300, end=0x1224C1F` (size **0x91F**).
Hex-Rays refuses this function (`Decompilation failed ... at 0x1224bc3`), so the body below is
disassembly, not pseudocode.

### 1.2 Prologue + first block `[live]`

```
1224300  push ebp
1224301  mov ebp, esp
1224303  push ecx
1224304  push esi
1224305  push edi
1224306  mov esi, ecx
1224308  call sub_13DC700                  ; base ctor (-> off_26BE190)
122430d  mov dword ptr [esi], offset off_26A34E8
1224313  xorps xmm0, xmm0
1224316  lea ecx, [esi+80h]
122431c  movaps xmmword ptr [esi+70h], xmm0
1224320  call sub_422BC0                  ; ctor, +0x80
1224325  lea ecx, [esi+8Ch]
122432b  call sub_422BC0                  ; ctor, +0x8C
1224330  xorps xmm0, xmm0
1224333  xor eax, eax
1224335  movss dword ptr [esi+98h], xmm0
122433d  mov [esi+9Ch], eax
1224343  mov edi, offset dword_4DD5F8C    ; engine empty-refcount sentinel
1224348  mov [esi+0A0h], edi
122434e  push eax
122434f  lea ecx, [esi+0ACh]
1224355  mov [esi+0A8h], eax
122435b  call sub_A062A0                  ; smart-ptr init, +0xAC
1224360  movss xmm0, ds:dword_1E3F1C0     ; DEFAULT MAX HP
1224368  push 0
122436a  lea ecx, [esi+0B8h]
1224370  movss dword ptr [esi+0B4h], xmm0  ; +0xB4 max health = dword_1E3F1C0
1224378  call sub_A062A0
122437d  xorps xmm0, xmm0
1224380  xor eax, eax
1224382  movss dword ptr [esi+0C4h], xmm0
122438a  movss dword ptr [esi+0D0h], xmm0  ; +0xD0 CURRENT HEALTH = 0.0
1224392  movss xmm0, ds:dword_1E3FF78
122439a  lea ecx, [esi+0DCh]
12243a0  mov [esi+0C0h], eax
12243a6  mov [esi+0C8h], eax
12243ac  mov [esi+0CCh], eax
12243b2  movss dword ptr [esi+0D4h], xmm0
12243ba  mov dword ptr [esi+0D8h], 3     ; +0xD8 HUD tier state = 3
12243c4  call sub_12C0B10                 ; ctor, +0xDC
...
1224497  lea ecx, [esi+164h]
122449d  call sub_6C7EE0                  ; +0xA4 = entity handle { -1, 0 }  <-- PLACEHOLDER
12244a2  lea ecx, [esi+170h]
12244a8  call sub_54C2A0                  ; ctor, +0x170
12244ad  lea ecx, [esi+280h]
12244b3  call sub_54C2A0                  ; ctor, +0x280
12244b8  lea ecx, [esi+390h]
12244be  call sub_6C7EE0                  ; +0x390 = handle { -1, 0 }
12244c3  xor eax, eax
12244c5  mov [esi+398h], eax              ; +0x398 = 0   (activation gate, see §3)
12244cb  mov [esi+39Ch], eax
12244d1  mov [esi+3A0h], eax
12244d7  mov dword ptr [esi+3A4h], 1
12244e1  mov dword ptr [esi+3A8h], 101h
12244eb  mov dword ptr [esi+3ACh], 1
12244f5  mov [esi+3B0h], eax
12244fb  mov dword ptr [esi+3B4h], 1
```

### 1.3 The zeroing sweep around `+0x444` `[live]`

```
12245bf  mov [esi+438h], al
12245c5  mov [esi+43Ch], eax
12245cb  mov [esi+468h], eax      <-- +0x440..+0x467 deliberately NOT covered by the sweep
```

The four requested offsets are written explicitly later in the function:

```
12245fb  lea ecx, [esi+4B0h]
1224631  call sub_12855C0          ; embedded sub-object at +0x4B0 (initialises 0x00..0xA8)
1224636  xor eax, eax
1224638  mov [esi+588h], eax
...
1224698  mov [esi+5D0h], edi       ; +0x5D0 = &dword_4DD5F8C  (refcounted handle, SAFE to deref)
...
1224b86  mov [esi+570h], eax       ; +0x570 = 0   (HUD/health component ptr)
1224b8c  mov [esi+574h], eax
1224b92  mov [esi+578h], eax       ; +0x578 = 0   (threshold source ptr)
1224b98  mov [esi+57Ch], eax
1224ba1  mov [esi+444h], eax       ; +0x444 = 0   (lazily-created health-query object)
1224c1e  retn
```

### 1.4 Init table (what the ctor owns)

| Offset | Size | Init | Meaning (evidence) |
|---|---|---|---|
| `+0x70` | 16 | `0` (`movaps`) | 4×float block |
| `+0x80`, `+0x8C` | — | `sub_422BC0` ctor | small embedded objects |
| `+0xA0` | 4 | `&dword_4DD5F8C` | empty refcount sentinel |
| `+0xA4` (`164`) | 8 | `sub_6C7EE0` → `{ -1, 0 }` | **entity handle — placeholder, not bound** |
| `+0xB4` | 4 | `dword_1E3F1C0` (float) | **max health default** |
| `+0xD0` | 4 | `0.0f` | **current health** |
| `+0xD8` | 4 | `3` | HUD tier / state (`sub_1220B60` compares against it) |
| `+0x164`→`+0xA4` heap | — | zero | see above |
| `+0x170`, `+0x280` | — | `sub_54C2A0` | collection objects |
| `+0x390` | 8 | `{ -1, 0 }` | second handle |
| `+0x398` (`920`) | 1 | `0` | **activation/HUD gate read by setter & refresh** |
| `+0x3A8` | 4 | `0x101` | flags |
| `+0x444` (`1092`) | 4 | `0` | **health-query object ptr — zero by design** |
| `+0x4B0` | ~0xD8 | `sub_12855C0` | embedded struct (transform/flags block, inits `0x00..0xA8`) |
| `+0x570` (`1392`) | 4 | `0` | **HUD/health component ptr** |
| `+0x578` (`1400`) | 4 | `0` | **threshold source ptr** |
| `+0x5D0` (`1488`) | 4 | `&dword_4DD5F8C` | refcounted handle used by the setter's `v5` test |

No entity, world, or handle argument reaches the ctor: `stack_frame` contains only
`__saved_registers` / `__return_address`, and the signature is `int __thiscall sub_1224300(int this)`.

---

## 2. Destructor `sub_121E8E0` — mirror of the init list `[tree + live prologue]`

```
121E8E0  v2 = *(_WORD *)(this + 10) == 0;
         *(_DWORD *)this = &off_26A34E8;
         if ( !v2 ) sub_9FDE20(this);
         sub_1217340(this + 2700);        // +0xA8C
         sub_1A1BB60(this + 2480);        // +0x9B0
         ...  refcount releases at +2464, +2276, +2272, +2268, +2264,
              +2084, +2076, +2072, +1916, +1912, +1904, +1900, +1896,
              +1852 .. +1792, +1488, +332, +276, +264, +240, +160
         sub_127FAE0(this + 1200);        // +0x4B0 sub-object
         sub_54B820(this + 640);          // +0x280
         sub_54B820(this + 368);          // +0x170
         sub_12B3510(this + 220);         // +0xDC
         sub_422BE0(this + 140);          // +0x8C
         sub_422BE0(this + 128);          // +0x80
         return sub_13DC740(this);        // base dtor
```

The dtor destroys exactly the sub-objects the ctor built, and **destroying `+0x4B0` covers the
`+0x570/+0x578` block** — i.e. those two fields live inside the `+0x4B0` structure, they are not
independently owned.

---

## 3. What `sub_1220B60` (setter's refresh) actually needs `[tree]`

```
1220B60  void __thiscall sub_1220B60(int this)
         {
           if ( *(_BYTE *)(this + 920) )                       // <-- gate: +0x398
           {
             v2 = *(_DWORD *)(this + 1400);                    // <-- +0x578 threshold source
             v3 = *(float *)(this + 180);                      // +0xB4 max
             v4 = *(float *)(this + 208);                      // +0xD0 current
             v5 = *(_DWORD *)(this + 216);                     // +0xD8 tier
             v6 = *(float *)(v2 + 1376) * v3;                  // threshold A * max
             if ( v6 < v4 ) { v6 = *(float *)(v2 + 1372) * v3; // threshold B * max
                              if ( v6 < v4 ) { v6 = -1.0; *(_DWORD *)(this + 216) = 0; }
                              else *(_DWORD *)(this + 216) = 1; }
             else *(_DWORD *)(this + 216) = 2;
             *(float *)(this + 212) = v6;
             if ( v5 != 3 && *(_DWORD *)(this + 216) > v5 ) { ... damage-tier event ... }
           }
         }
```

Requirements, in order:
1. `+0x398 != 0`, otherwise the body is a no-op — **no deref of `+0x578` happens**, so a ctor-fresh
   ship is safe here.
2. When `+0x398 != 0`, `+0x578` must point at an object with floats at `+0x55C`/`+0x560`
   (`+1372`/`+1376`). The ctor leaves it **NULL** → guaranteed AV.

A ctor-initialised `GcLShip` therefore satisfies `sub_1220B60` **only while `+0x398 == 0`**.

---

## 4. The bind routine `sub_1234CE0` — where the pointers come from `[tree]`

```
1234CE0  v2 = sub_128C9B0();
         ...
         v3 = *(this + 3);                       // this = wrapper; the GcLShip is at wrapper+0xC
         result = *(_DWORD **)(v3 + 164);        // <-- ENTITY at +0xA4
         v5 = result[23];                        // entity+0x5C
         v6 = v5 ? *(_DWORD *)(v5 + 2292) : 0;
         *(_DWORD *)(v3 + 1392) = v6;            // +0x570 = entity->[0x5C]->[0x8F4]  (HUD/health component)
         if ( v6 )
         {
           *(_DWORD *)(v3 + 1396) = sub_12A8BE0(result[23]);
           v7 = sub_193D8F0(*(_DWORD *)(*(_DWORD *)(v3 + 164) + 92));
           *(_DWORD *)(v3 + 1400) = v7;          // +0x578 = sub_193D8F0(entity+0x5C)  (THRESHOLD SOURCE)
           v9 = sub_1B4F950(*(_DWORD *)(v8 + 92));
           *(_DWORD *)(v3 + 1404) = v9;
           *(_DWORD *)(v3 + 1408) = ...;
           ...
           *(_DWORD *)(v3 + 96)  = sub_5200C0(v3 + 164, sub_10A9E80());
           if ( *(_BYTE *)(v3 + 920) || *(_BYTE *)(v3 + 921) )
               sub_1066510(*(_DWORD *)(v3 + 1392), 1);
           ...
           sub_1211760(v3);
         }
```

This is the missing link: **`+0x570`, `+0x578`, `+0x584`, `+0x580` are derived from the entity at
`+0xA4`**, not from the GcLShip itself. `sub_193D8F0(entity+0x5C)` is the same function the setter's
lazy-init falls back to (see §5), which corroborates it as the health/threshold subsystem.

---

## 5. The setter `sub_1225A10` — why the clone faults and what it needs `[tree]`

```
1225A10  void __thiscall sub_1225A10(int this, float a2)
         {
           v4 = *(float *)(this + 208);                       // +0xD0
           if ( a2 == v4 ) return;
           if ( v4 > a2 ) { if ( (*(_BYTE *)(this + 352) & 1) != 0 ) return; ... }
           if ( (*(_BYTE *)(this + 352) & 8) != 0 && v2 < 1.0 ) { v2 = 1.0; a2 = 1.0; }   // clamp
           ...
           v5 = (*(int *)(*(_DWORD *)(this + 1488) + 8) >> 31) & **(_DWORD **)(this + 1488);  // +0x5D0
           ...
           if ( !*(_DWORD *)(this + 1092) )                   // <-- LAZY INIT OF +0x444
           {
             v9 = (*(int (__thiscall **)(int))(*(_DWORD *)this + 144))(this);   // vtable slot 0x90
             *(_DWORD *)(this + 1092) = sub_163FD20(v9);
           }
           v10 = *(_DWORD *)(this + 1092);
           if ( *(_BYTE *)(this + 920) ) v11 = 0;
           else {
             v12 = *(double (__thiscall **)(_DWORD))(*(_DWORD *)this + 440);
             v24 = *(float *)(v10 + 88);                     // <-- +0x58 of the +0x444 object
             v13 = v12(this);
             v24 = v13 * v24;
             v11 = v24;
           }
           ...
           v15 = (v14 > 0.0) ? dword_4DEAD5C : dword_4DEADE0;
           sub_A014A0((void *)this, v15, 0);                 // EVENT
           LABEL_45:
           *(float *)(this + 208) = a2;                       // commit health
           sub_1220B60(this);                                 // refresh (§3)
           v16 = *(_DWORD *)(this + 1392);
           if ( v16 && *(_BYTE *)(this + 920) )               // HUD publish, double-guarded
           {
             v17 = a2 / *(float *)(this + 180);               // / max
             ... clamp to [0,1] ...
             *(float *)(v16 + 812) = v17;                     // +0x32C HUD fraction
           }
           ...
           *(_DWORD *)(v19 + 12) = 6;
           *(float *)(v19 + 216) = *(float *)(this + 208) / *(float *)(this + 180);
           ...
           *(float *)(this + 1312) = *(float *)(this + 208);
         }
```

Two facts that decide the question:

1. **`+0x444` is self-healing when zero.** The setter only dereferences `v10+88` after
   `if (!*(this+1092))` has had the chance to create it. Since the ctor writes `+0x444 = 0`
   (`0x1224BA1`), a freshly constructed GcLShip does **not** fault here. The clone faults because
   its `+0x444` is a copied, stale non-zero pointer — a *deduction* from the quoted guard, not a
   separately proved fact (see UNPROVEN).
2. **`+0x5D0` is safe from the ctor** (`&dword_4DD5F8C` sentinel), so `v5` is computable on every
   ship, constructed or cloned-from-ctor.

Vtable slot `0x90` (the lazy-init source) `[live]`:

```
0x26A34E8 + 0x90 = 0x26A3578 -> 0x00840330
sub_840330:  int __thiscall sub_840330(_DWORD *this) { return *(this + 41); }   // == *(this + 0xA4)
```

So the lazy init is exactly `*(this+1092) = sub_163FD20(*(this+0xA4))` — **the entity pointer**.

`sub_163FD20` `[tree]`:

```
163FD20  int __cdecl sub_163FD20(int a1)
         {
           v1 = sub_10A9E80();
           v2 = sub_5200C0(a1, (int)v1);
           if ( !v2 )
             return sub_193D8F0(*(_DWORD *)(a1 + 92)) + 1692;
           result = (*(int *)(*(_DWORD *)(v2 + 120) + 8) >> 31) & **(_DWORD **)(v2 + 120);
           if ( !result )
             return sub_193D8F0(*(_DWORD *)(a1 + 92)) + 1692;
           return result;
         }
```

It dereferences `a1 + 92`. With `a1 = -1` (the ctor placeholder from `sub_6C7EE0`) this faults.
**Therefore a ctor-only GcLShip must not have `sub_1225A10` called on it until `+0xA4` is bound.**

---

## 6. Viability

| Question | Answer | Evidence |
|---|---|---|
| Is there a real ctor (not the clone)? | Yes — `sub_1224300`, 0x91F bytes | §1, vtable xref + bytes + `define_func` |
| Does it take an entity/owner? | **No.** `__thiscall`, no stack args | §1.2 prologue, stack_frame |
| Does it initialise `+0x444`, `+0x570`, `+0x578`, `+0x5D0`? | `+0x444/+0x570/+0x578 = 0`, `+0x5D0 = &dword_4DD5F8C` | §1.3 |
| Does a ctor-fresh ship satisfy `sub_1220B60`? | Only while `+0x398 == 0` (then it is a no-op). With `+0x398 != 0` it derefs NULL `+0x578` | §3 |
| Does a ctor-fresh ship satisfy the setter? | Until it reaches the lazy `+0x444` init, which needs `+0xA4` to be a real entity | §5, `sub_840330`, `sub_163FD20` |
| Can GcLShip exist independently of a ship entity? | **Yes** — allocate + construct. It just cannot *compute* health until `+0xA4` is bound | §1 vs §4 |
| What binds it? | `sub_1234CE0` (receives a wrapper whose `+0xC` is the GcLShip); fills `+0x570/0x578/0x584/0x580` from entity `+0xA4` | §4 |

### 6.1 Call sequence that produces a *functional* GcLShip

```c
// 1. allocate from the class descriptor (same call the clone uses: sub_120FD80 -> sub_A38120(off_28EC0BC, a2))
desc = sub_11E94C0();                     // returns off_28EC0BC (the GcLShip class descriptor)
ship = sub_A38120(desc, allocator);       // 0xB70-byte block, engine-allocated
// 2. construct in place
sub_1224300(ship);                        // __thiscall, ecx = ship, no args
// 3. bind the owner entity  (REQUIRED before the health setter is safe)
*(void**)(ship + 0xA4) = entity;          // entity must have a valid +92 (sub_163FD20 derefs it)
sub_1234CE0(wrapper);                     // wrapper+0xC == ship; fills +0x570/+0x578/+0x584/+0x580
// 4. size the ship
sub_121F2F0(ship, max_hp);                // slot 0x130 max setter, floors at 1.0
// 5. health is now safe
sub_1225A10(ship, hp);                    // slot 0x12C
```

Fields that must be right for behaviour:

| Field | Must be | Why |
|---|---|---|
| `+0xB4` max | > 0 (setter floors at 1.0) | HUD fraction divisor `a2 / *(this+180)` |
| `+0x398` (`920`) | 1 for HUD publish + threshold tiers; 0 to skip `sub_1220B60` entirely | gate in setter and refresh |
| `+0x570` (`1392`) | HUD/health component (from entity) | `*(v16+812)` = HUD fraction |
| `+0x578` (`1400`) | threshold source object (`sub_193D8F0(entity+92)`) | `+1372`/`+1376` floats read by refresh |
| `+0xA4` (`164`) | valid entity pointer | lazy `+0x444` creation, `sub_163FD20` |
| `+0x444` (`1092`) | 0 on a fresh object → self-heals | stale non-zero is what faults on clones |

### 6.2 Risk: a second GcLShip for the same visual entity

Not proven by a call-site audit here, but directly implied by the quoted bodies, and it is the main
reason to prefer *repair* over *replacement*:

* `sub_1225A10` publishes to a **global** event bus: `sub_1082810()`, `_InterlockedExchange` on a
  shared queue slot, `*(v19+12) = 6`, `sub_1A88BA0(*(this+164)+200)`, `sub_64A020(v7, *(this+164))`.
  Two ships bound to the same entity would enqueue **two damage events per hit**.
* `sub_1225A10` fires `sub_A014A0(this, dword_4DEAD5C / dword_4DEADE0, 0)` — the zero-health and
  damage events — per GcLShip instance. The AI/quest side listens per entity, so a second instance
  produces duplicate listener callbacks.
* The setter also walks `this+292` (`v22 = *(this+292); v23 = &v22[*(this+0x12A)]`) notifying each
  registered listener; those are per-instance registrations.
* The dtor releases about **30** refcounted handles and destroys the `+0x4B0` struct; a second
  object for the same visual entity doubles the lifetime bookkeeping on the entity.

**Recommendation:** construct *one* GcLShip per visual ship and make the ghost use it — do not keep
the entity's own ship and add a second. If the ghost currently exists as a visual-only duplicate,
either (a) attach the real GcLShip's entity binding to the existing one, or (b) construct the
GcLShip and drop the raw `+0xD0` write entirely.

### 6.3 What the raw write costs (if construction is not adopted)

`WriteShipHullHPRaw` = store to `+0xD0` only. It skips, per the quoted setter:
* the `+0x352 & 8` minimum-1.0 clamp and the `+0x352 & 1` "no-heal" early-out;
* the `sub_11F7070` floor (`v24`) absorption;
* the death event `dword_4DEAD5C` and the zero event `dword_4DEADE0` via `sub_A014A0`;
* `sub_1220B60` refresh → `+0xD8` tier and `+0xD4` damage threshold are never updated, so damage
  tiers / hit reactions will not fire for the ghost;
* HUD publish `*(*(this+1392)+0x32C) = hp/max` — the ghost's HUD bar does not move;
* the event-queue publication (`*(v19+12) = 6`, `*(v19+216) = hp/max`) that other systems consume;
* the mirror write `+0x520` (`*(this+1312) = hp`).

---

## 7. UNPROVEN

1. `sub_1225A10`, `sub_1220B60`, `sub_1234CE0`, `sub_163FD20`, `sub_121E8E0`, `sub_12855C0` were quoted
   from the `ac4-decomp` tree dump, not re-decompiled in this session (the live IDB has no function
   defined at several of these addresses, and Hex-Rays fails on `0x1224300`). The dump is from the
   same `.i64`, but it is not a live re-read.
2. That the **clone's** `+0x444` holds a stale non-zero value is a *deduction* from the setter's
   `if (!*(this+1092))` guard plus the reported crash; `sub_120FD80`'s copy list was not enumerated
   this session.
3. The identity of `+0x398` (byte `920`) as an "activation/HUD gate" is inferred from its position
   in both the setter and the refresh; the function that sets it to 1 was not located.
4. The full init list of `sub_12855C0` (`+0x4B0`) is quoted only up to `0xA8`; whether the
   `+0xC0/+0xC8` (`+0x570/+0x578`) region is touched there was not confirmed — the ctor's explicit
   `+0x570/+0x578 = 0` at `0x1224B86..0x1224B92` supersedes it either way.
5. `sub_A38120` zero-filling the allocation is assumed (engine allocate-from-descriptor); the
   partially-skipped `+0x440..+0x467` sweep in the ctor is consistent with it but was not verified.
6. The exact wrapper type passed to `sub_1234CE0` (`this`, with `*(this+3)` = GcLShip) was not
   identified; the call site was not audited.
