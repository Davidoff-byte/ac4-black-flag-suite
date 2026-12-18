# SailManager: the sail state a ghost ship needs (static pass, 2026-11-08)

**`SailManager` class id 1804543191, size 0x2D0, vtable `0x0268A098`, ctor `0xFF2180`, clone virtual `0xFE6E40`.**

Answer up front, with the evidence below:

| field | offset | type | status |
|---|---|---|---|
| **sail drive mode / level** | **`+0xBC`** | **`u32` (init `-1`, values `0`, `3`, and others)** | **PROVEN** — written from the updater object each tick, branched on in three functions |
| target speed | `+0xD0` | `f32` | PROVEN as a speed target (loaded from the updater object), *not* proven to be a sail angle |
| current speed | `+0xD8` | `f32` (m/s, with a km/h fallback) | PROVEN as a speed, same caveat |
| wind speed | `+0xE4` | `f32` | read as a speed, floor from the updater object |
| sail angle to wind | — | — | **NOT IDENTIFIED** (see UNPROVEN) |
| billow / furl | — | — | **NOT IDENTIFIED** (see UNPROVEN) |

The single most important finding for the wire model is negative-shaped: **`SailManager+0xBC` is not the
authority.** It is *overwritten every update* from `*(updater + 0x314)`. Writing the component field on a ghost
will be clobbered on the next tick unless the same value is what the updater would produce.

---

## 1. Class identity and vtable (all from the pinned image)

```
ops/tools/class_size.py 1804543191
  1804543191   descriptor 0x289AB9C  size=0x2D0 (720)  base=0x96CDC05E
```

`0x289AB9C` is the address of the id dword; the engine class-info block starts 0x14 earlier:

```
class_info candidate 0x289AB88
  +00: 0289A7C8
  +04: 00000000
  +08: 00000000
  +0C: 02686D30 -> 'SailManager'
  +10: 96CDC05E            (base class id)
  +14: 6B8F24D7            (crc32("SailManager") = 1804543191)
  +18: 000002D0            (object size)
```

That block is pointed to by exactly one dword in the image:

```
--- dword refs to 0x289AB88
.data 1 ['0x289581c']
```

and `0x289581C` is read by exactly one `mov eax, imm` getter, which sits in slot 5 of a vtable:

```
imm refs in .text: 3 ['0xfc7721', '0xfe6e4c', '0x1a70a45']
bytes @ 0xfc771f: cc a1 1c 58 89 02 c3 cc cc cc cc cc      -> mov eax, ds:0x289581C ; ret
func candidate 0xfc7720
    .rdata entry at 0x268a0ac vtable base 0x268a098
```

`vtable + 0x14 = 0x268A0AC` — slot 5 is the engine's class-info accessor, so **`0x0268A098` is the
SailManager vtable**, and `0xFC7720` is its `GetClassInfo`. (Same method calibrated on `GcLShip`,
`WatercraftAttributes`, `ShipPhysicComponent` in `hull-hp-found.md`.)

## 2. The constructor: `0xFF2180`

Only one code xref (`0xFF4157`), plus the vtable install itself:

```
ff219c: call sub_1759A30
ff21a1: mov dword ptr [esi], offset off_268A098
ff21a7: xorps xmm0, xmm0
ff21aa: movaps xmmword ptr [esi+10h], xmm0        (and +20h,+30h,+40h,+50h,+60h,+70h,+80h,+90h)
ff21d4: push 0
ff21d6: lea ecx, [esi+0A4h]
ff21e0: mov dword ptr [esi+0A0h], offset dword_4DD5F8C
ff21ea: call sub_A062A0                            (container ctor at +0xA4)
ff21f1: lea ecx, [esi+0ACh] ; call sub_A062A0      (container ctor at +0xAC)
ff21fe: lea ecx, [esi+0B4h] ; call sub_A062A0      (container ctor at +0xB4)
ff220c: movss xmm1, ds:dword_1E3D7B4               = 1.0f  (00 00 80 3F)
ff2214: movss dword ptr [esi+0C4h], xmm1
ff221c: movss dword ptr [esi+0D4h], xmm1
ff2224: movss dword ptr [esi+0E0h], xmm1
ff2230: movss dword ptr [esi+0C0h], xmm0   (+0C8h,+0CCh,+0D0h,+0D8h,+0DCh,+0E4h = 0.0)
ff226a: mov [esi+0BCh], eax                        (0)
ff2270: mov dword ptr [esi+0F0h], offset off_2687B6C   (embedded sub-object vtable)
ff227a: movaps xmmword ptr [esi+100h], xmm1        (+110h)   (xmm1 = zeroed xmm0)
ff228e: movss dword ptr [esi+120h], xmm0  .. [esi+140h]    (9 floats: 120,124,128,12C,130,134,138,13C,140)
ff22d6: mov [esi+144h], al                         (byte 0)
ff22dc: call sub_6F79A0                            (via ecx = esi+148h)
ff22e7: call sub_54C2A0                            (via ecx = esi+160h)
ff22f1: mov [esi+270h], eax   ff22f7: movss [esi+274h], xmm0
ff22ff: mov [esi+283h], al    ff2371: mov [esi+0AAh], cx  ff2386: mov [esi+0B2h], dx  ff238d: mov [esi+0BAh], cx
ff2305..ff235f: [esi+288h .. +2C4h] = 0 (dwords/bytes, +0x280 word, +0x282 byte)
ff2367: mov dword ptr [esi+0BCh], 0FFFFFFFFh       <- final value of +0xBC is -1
ff23b3: movss dword ptr [esi+0C0h], xmm1           <- flt_2613564 = 0.5f (00 00 00 3F)
```

Ctor field table (offset, type, initial value):

| offset | type | init | source |
|---|---|---|---|
| `+0x00` | ptr | `&off_268A098` | vtable |
| `+0x10`..`+0x9F` | 9 × 16 bytes | 0 | `movaps xmm0` |
| `+0xA0` | ptr | `&dword_4DD5F8C` | refcount base |
| `+0xA4`, `+0xAC`, `+0xB4` | container | `sub_A062A0(…,0)` | three arrays |
| `+0xAA`, `+0xB2`, `+0xBA` | `u16` | 0 | their element counts |
| `+0xBC` | `u32` | **-1** | set to 0, then `0xFFFFFFFF` |
| `+0xC0` | `f32` | **0.5** | `flt_2613564` |
| `+0xC4` | `f32` | **1.0** | `dword_1E3D7B4` |
| `+0xC8` | `f32` | 0.0 | |
| `+0xCC` | `f32` | 0.0 | |
| `+0xD0` | `f32` | 0.0 | |
| `+0xD4` | `f32` | **1.0** | |
| `+0xD8` | `f32` | 0.0 | |
| `+0xDC` | `f32` | 0.0 | |
| `+0xE0` | `f32` | **1.0** | |
| `+0xE4` | `f32` | 0.0 | |
| `+0xF0` | ptr | `&off_2687B6C` | embedded sub-object |
| `+0x100`..`+0x11F` | 2 × 16 bytes | 0 | |
| `+0x120`..`+0x143` | 9 × `f32` | 0.0 | laid out 3+3+3 (rows of 12 bytes) — *observation* |
| `+0x144` | `u8` | 0 | |
| `+0x148`, `+0x160` | container | `sub_6F79A0` / `sub_54C2A0` | |
| `+0x270`, `+0x274` | `u32`,`f32` | 0 | |
| `+0x280`/`+0x282`/`+0x283` | `u16`/`u8`/`u8` | 0 | |
| `+0x288`..`+0x2C4` | mixed | 0 | |

Constants verified:

```
flt_2613564  0x2613564 00 00 00 3f 0.5
dword_1E3D7B4 0x1e3d7b4 00 00 80 3f 1.0
```

## 3. What the class itself considers "state": the clone virtual

Slot 3 (`vtable+0x0C`) is `sub_FE6E40(this, a2, a3)`, and its first line is the allocator:

```c
v4 = sub_A38120(off_289581C, a2);      // off_289581C = SailManager class_info -> this IS SailManager's clone
sub_5D1660(v4, a3);                    // base copy
sub_A2D870(v4 + 160, this + 160, 0);   // +0xA0 block
... three arrays: count at this+170/178/186 (0xAA/0xB2/0xBA), buffer at +164/172/180 (0xA4/0xAC/0xB4)
*(_DWORD *)(v4 + 188) = *(_DWORD *)(this + 188);        // +0xBC   mode
*(_OWORD *)(v4 + 16)  = *(_OWORD *)(this + 16);         // +0x10 .. (6 OWORDs: 16,32,48,64,80,96)
... 48, 64, 80, 96
*(float *)(v4 + 192) = *(float *)(this + 192);          // +0xC0
*(_OWORD *)(v4 + 112) = *(_OWORD *)(this + 112);        // +0x70
*(_OWORD *)(v4 + 128) = *(_OWORD *)(this + 128);        // +0x80
*(_OWORD *)(v4 + 144) = *(_OWORD *)(this + 144);        // +0x90
*(float *)(v4 + 196) = *(float *)(this + 196);          // +0xC4
*(float *)(v4 + 200) = *(float *)(this + 200);          // +0xC8
*(float *)(v4 + 204) = *(float *)(this + 204);          // +0xCC
*(float *)(v4 + 208) = *(float *)(this + 208);          // +0xD0
*(float *)(v4 + 212) = *(float *)(this + 212);          // +0xD4
*(float *)(v4 + 216) = *(float *)(this + 216);          // +0xD8
*(float *)(v4 + 220) = *(float *)(this + 220);          // +0xDC
*(float *)(v4 + 224) = *(float *)(this + 224);          // +0xE0
*(float *)(v4 + 228) = *(float *)(this + 228);          // +0xE4
sub_A27530(v4 + 240, this + 240, a3);                   // +0xF0 embedded sub-object
*(_BYTE *)(v4 + 640/641/642/643) = *(_BYTE *)(this + ...);   // +0x280..+0x283
```

Two things follow mechanically:

1. **The authoritative per-instance state is** `+0x10..+0x9F`, `+0xA0..+0xBC`, `+0xC0..+0xE4`, the `+0xF0`
   sub-object, and bytes `+0x280..+0x283`.
2. **`+0x100..+0x143` is NOT copied**, and neither are `+0x270`/`+0x274`. Whatever those hold is *derived
   every tick*, not state the engine duplicates. That is why the earlier live diff showed `+0x120`, `+0x130`,
   `+0x134` moving — they are outputs, not inputs.

## 4. What consumes / writes `+0xBC`

### 4a. The writer: vtable slot `+0xB8` = `sub_FEDC50`

```c
void __thiscall sub_FEDC50(int this, float a2, int a3)
{
  sub_FE7870(this, (int)&savedregs, a3, this, (float *)a3, a2);
  v4 = *(_DWORD *)(a3 + 788);                       // updater+0x314
  v5 = *(_DWORD *)(this + 188);                     // SailManager+0xBC
  *(_DWORD *)(this + 188) = v4;                     // <<<< OVERWRITE every call
  *(float *)(this + 196) = *(float *)(a3 + 800);    // +0xC4 := updater+0x320
  if ( v5 <= 0 && v4 > 0 ) { ... transition 0 -> positive: picks up a value via sub_1C51E40 ... }
  if ( *(_DWORD *)(this + 188) == 3 ) {
    if ( !*(_BYTE *)(this + 672) )
      sub_408D70((unsigned int *)(this + 648), *(float *)(sub_1733D20(this) + 144));
  } else {
    ... resets the +0x288 block to the updater's vector ...
  }
}
```

So `SailManager+0xBC` is a **mirror of `*(updater + 0x314)`**, refreshed on every update, and `== 3` selects a
distinct branch. The value a ghost would have to be given lives on the updater object, not on the component.

### 4b. The consumer: `sub_FE7870` (called from 4a)

```c
v27 = COERCE_FLOAT(sub_1733D20(a1));                       // the ship object behind this SailManager
v25 = (*(...)(a5, a3, a4))(a5, a3, a4);                    // measured speed, from a virtual on a5
v7  = *(float *)(a1 + 228);                                // +0xE4
if ( v7 <= 0.0 ) v7 = *(float *)(LODWORD(v27) + 156);       // fallback from ship+0x9C
v9  = *(_DWORD *)(a1 + 188);                               // +0xBC  MODE
if ( v9 == 3 ) {
    v10 = v25;
    *(float *)(a1 + 208) = *(float *)(LODWORD(v27) + 152);  // +0xD0 := ship+0x98
    if ( v10 > (float)(result[9].m128_f32[1] * 0.27777779) )
        v24 = result[10].m128_f32[0];
} else {
    if ( !v9 ) { *(_DWORD *)(a1 + 200) = 0; return result; } // mode 0 -> zero thrust, early out
    *(float *)(a1 + 208) = *(float *)(LODWORD(v27) + 148);   // +0xD0 := ship+0x94
}
v11 = *(float *)(a1 + 216);                                  // +0xD8 current speed
if ( fabs(v11) <= 0.00050000002 )
    v11 = *(float *)(a1 + 208) * 0.27777779;                 // km/h -> m/s from the target
v12 = *(float *)(a1 + 224) * v11;                            // +0xE0 multiplier
*(float *)(a1 + 212) = v12;                                  // +0xD4
v13 = sub_FE7640(a1, SLODWORD(v26));
v14 = *(float *)(a1 + 220);                                  // +0xDC cap
if ( v14 > 0.0 && v14 < v27 ) v27 = v14;
...
*(float *)(a1 + 200) = sub_1C51E40(a5) * ((v27 * v17 - v25) / v24 + (v17 * v25 - v25) / a6);
// then subtracts drag via virtual slot +356 of a5
```

Reading it as a whole: this is the **sailing performance model** — mode selects which ship field becomes the
speed target, `+0xD8` is current speed in m/s (`*0.27777779` is km/h→m/s), `+0xE0` a multiplier, `+0xDC` a cap,
`+0xE4` wind speed, `+0xC8` the resulting acceleration/thrust. `mode == 0` is "no propulsion" and returns with
thrust zeroed.

### 4c. The force integrator: vtable slot `+0xC4` = `sub_FE2CC0`

```c
v18 = *(float *)(v16 + 76);          // v16 = sub_1733D20(a1), i.e. the same ship object
v19 = v17 * 57.29578;                // radians -> degrees
v20 = v18 <= (float)(v17 * 57.29578);
if ( !v20 ) {
    v22 = _mm_mul_ps(*(__m128 *)(a1 + 144), v9);      // +0x90
    ...
    v21 = ... * (float)(1.0 - (float)(v19 / v18)) * *(float *)(v16 + 72);   // falls off with angle / max angle
}
v24 = _mm_mul_ps(_mm_shuffle_ps(v21, v21, 0), v9);
if ( *(_DWORD *)(a1 + 188) == 3 )
    v24 = _mm_mul_ps(..., v9);                        // mode 3 uses a different constant
a4[79] = _mm_add_ps(_mm_mul_ps(..., v24), a4[79]);    // accumulate into a body
*(__m128 *)(a1 + 112) = v24;                          // +0x70
result = (_OWORD *)sub_5BB7A0(&a4[10], &v25);
*(_OWORD *)(a1 + 128) = *result;                      // +0x80
```

This is a **sail force**: a cosine-like falloff from a max angle in degrees, scaled by a coefficient on the
ship, gated again on `mode == 3`, accumulated into a rigid body. It is consistent with `+0x90`/`+0x70`/`+0x80`
being direction vectors and with `+0xBC` being the sail level — but the *angle itself is not a stored field
here*: it is recomputed from the geometry every call.

## 5. Transmission set for a ghost ship — what I can defend

**Minimum, with proof for each item:**

```
sailMode  : u32  @ SailManager + 0xBC   (authoritative source: *(updater + 0x314))
targetSpeedKmh : f32 @ +0xD0            (loaded from ship+0x94 / ship+0x98 by mode)
currentSpeedMs : f32 @ +0xD8            (used as m/s, with a km/h fallback)
```

Why these three and not the whole float block:

- `+0xBC` is the only field with an *enum character* proven by branching (`== 3`, `== 0`, `<= 0`, `> 0`) and it
  is both copied by the clone and overwritten by the update — i.e. the engine treats it as the sail level.
- `+0xD0`/`+0xD8` are the two values the tick reads as "where the speed should be" and "where it is"; a ghost
  whose speeds are wrong will visibly lag its animation and its wake even if the level is right.
- `+0xC8` and `+0xD4` are **outputs** of the tick (`*(a1+200) = …`, `*(a1+212) = …`). Do not transmit them.
- `+0xC0` (0.5), `+0xC4` (1.0), `+0xD4` (1.0), `+0xE0` (1.0) are ctor constants that the tick only overwrites
  from the updater; send them only if a ghost is proven to need them.

**Do not write `SailManager+0xBC` and expect it to stick.** `sub_FEDC50` assigns it from `*(a3+0x314)` on every
call. Either write that updater field, or hook the update, or re-assert the value immediately after the tick.

## 6. UNPROVEN / not identified

1. **Angle to the wind as a stored field — not found.** `sub_FE2CC0` derives an angle each call from vectors and
   a max-angle coefficient (`v16+76`, degrees) and never stores it. The 9 floats at `+0x120..+0x140` are
   *derived* (not copied by the clone), so they are outputs of something, not transmitted state.
2. **Billow / furl — not found.** No field in the copied set has the shape of a per-sail scalar; the only
   per-sail-looking storage is the three containers at `+0xA4`/`+0xAC`/`+0xB4` (element counts at
   `+0xAA`/`+0xB2`/`+0xBA`, 4-byte elements) whose element type is not yet identified.
3. **The `+0x240..+0x2B0` region** that moved in the live diff is inside the `+0xF0` embedded sub-object copied
   by `sub_A27530`, whose length is not established — so I cannot say which of those bytes are sail parameters
   and which are bookkeeping.
4. **`+0xBC`'s value → visual mapping** (`0` = furled, `3` = full? ) is *not* proven. Only `0` = no propulsion
   and `3` = a distinct branch are proven.
5. **Method warning, learned the hard way in this pass:** raw displacement scanning across the whole image is
   not evidence. `disp 0x120` returned 2240 hits; the one that looked like a SailManager write (`0xFEDC32`)
   turned out, on disassembly, to belong to a different class (it writes `[edi+0x11Ch]` and `[edi+0x120h]`
   beside a `+0x140` pointer block the SailManager ctor never touches).

## 7. The live probe that would settle 5.1 and 5.2

Run with the ship at sea, one SailManager instance pinned:

1. **Find the instance.** Entity `+0x60` component array / `+0x66` count (per `ship-components-live.md`);
   pick the entry whose vtable is `0x0268A098`.
2. **Level sweep.** Snapshot `0x2D0` bytes; command sails 0 → 1 → 2 → 3 with the ship stationary and pointing
   into the wind; snapshot after each. PASS if exactly one dword steps monotonically and it is `+0xBC`
   (prediction). Anything else moving monotonically is the real level field.
3. **Angle sweep.** With the level fixed at 3, hold a constant speed and turn the ship through ~180° of
   heading (broad reach → close hauled → into the wind). PASS for "angle to wind" iff a float cluster moves
   monotonically with relative wind angle while `+0xBC` and `+0xD8` are constant. Candidate clusters, in order
   of suspicion: `+0x10..+0x9F` (copied, 6 vectors), `+0x120..+0x143` (9 floats, derived), `+0x70`/`+0x80`
   (written by `sub_FE2CC0`).
4. **Billow/furl.** Lower the sails from full to furled at constant heading and speed; PASS iff some float
   decays smoothly to its ctor value (0.0) over the furl animation.
5. **Causal write (the real oracle).** Once a candidate is chosen: write it on a *second* ship's SailManager,
   let 2 s pass, and check (a) whether the value is still what you wrote — that separates state from derived —
   and (b) whether the sail mesh visibly changes. Field identified = write survives *and* the mesh follows.

## 8. Oracle status for this item

| item | status |
|---|---|
| class, size, vtable, ctor | **PROVEN** (descriptor, class-info getter, disasm of `0xFF2180`) |
| clone = engine's notion of state | **PROVEN** (`sub_FE6E40`, allocator uses `off_289581C`) |
| `+0xBC` sail level/mode | **PROVEN** as a mode mirrored from `updater+0x314`, branched on (0/3) |
| speed chain `+0xD0`/`+0xD8`/`+0xE0`/`+0xDC`/`+0xE4` | **PROVEN as speeds** (arithmetic + km/h→m/s constant) |
| angle / billow fields | **OPEN** — probe in §7 |
| wire set finalised | **OPEN** — needs §7.5 before it is more than 3 fields |
