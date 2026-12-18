# Sail angle & billow — SailManager (N3)

Status: **angle = y** (found, but as a *computed, unstored* quantity — two different normalisations)
**billow/furl = partial y** (a 0..1 "sail effectiveness" factor exists, but it is ephemeral; the
persisted scalars that scale it are `+0xC4` and `+0x124`; no single "billow `0..1`" field is proven).

Evidence base: static IDA 9.3 decompilation of `AC4BFSP.exe.i64`
(`D:\SteamLibrary\steamapps\common\Assassin's Creed IV Black Flag\AC4BFSP.exe.i64`), decompiled tree
`C:\Users\Administrator\ac4-decomp\<VA>.c`. Everything below is quoted from those; interpretations are
marked `[interpretation]`. No live probe was run in this session.

Class anchors (verified this session):
- destructor `sub_FED8F0` (0xFED8F0): `*this = (unsigned int)&off_268A098;` → vtable `0x0268A098`.
- ctor at `0xFF2180` (xref to the vtable at `0xFF21A1`); IDA has no function object at `0xFF2180`
  ("Not a function"), but code and disassembly are present.

---

## 1. `sub_FE2CC0` — sail-force integrator (vtable slot `0x268A15C`, index 49)

Full body (0xFE2CC0, 441 bytes) is in `C:\Users\Administrator\ac4-decomp\FE2CC0.c`.
Signature: `sub_FE2CC0(this@ecx, a3 = dt, a4 = rigid-body accumulator, a5 = wind dir vec3)`.

### The angle is computed here, in **degrees**, and used only as a falloff

```c
  v14 = _mm_mul_ps(
          _mm_mul_ps(
            _mm_mul_ps(
              _mm_mul_ps(
                _mm_sub_ps((__m128)xmmword_2687020, _mm_mul_ps(_mm_mul_ps(v13, v12), v13)),
                _mm_mul_ps((__m128)xmmword_2687030, v13)),
              v8),
            (__m128)xmmword_26870C0),
          *a5);
  ...
  v17 = COERCE_FLOAT(__libm_sse2_acosf((__m128i)v26.m128_u32[0], (__m128i)v15));   // acos
  v18 = *(float *)(v16 + 76);
  v19 = v17 * 57.29578;                    // radians -> DEGREES
  v20 = v18 <= (float)(v17 * 57.29578);
```

`v8 = a1[1]` (this+0x10, the ship direction vector); `*a5` is the wind vector; the SSE block is the
standard dot-of-two-normalised-vectors. `v16 = sub_1733D20(a1)` is the owning ship; `*(float*)(v16+76)`
is a **cutoff angle in degrees**.

```c
    if ( !v20 )
    {
      v22 = _mm_mul_ps(a1[9], v9);
      ...
      v21 = _mm_and_ps((__m128)v25.m128_u32[0], (__m128)xmmword_1E4F110);   // fabs(dot)
      v21.m128_f32[0] = (float)(v21.m128_f32[0] * (float)(1.0 - (float)(v19 / v18))) * *(float *)(v16 + 72);
    }
    v24 = _mm_mul_ps(_mm_shuffle_ps(v21, v21, 0), v9);
    if ( a1[11].m128_i32[3] == 3 )
      v24 = _mm_mul_ps(_mm_shuffle_ps((__m128)*(unsigned int *)(v16 + 32), (__m128)*(unsigned int *)(v16 + 32), 0), v9);
    a4[79] = _mm_add_ps(_mm_mul_ps(_mm_shuffle_ps((__m128)a3, (__m128)a3, 0), v24), a4[79]);
    a1[7] = v24;
```

So the sail force is `fabs(dot(sailVec, wind)) * (1 - angleDeg / cutoffDeg) * ship[+0x48]` along the wind,
integrated into `a4+0x4F0`, and cached at `this+0x70`. **Units: degrees** (`57.29578` = 180/π).
Range: `0 .. *(float*)(ship+76)` degrees contributes; beyond that the force is 0.
`a1[11].m128_i32[3]` = `this+0xBC` = `sailMode` (same field as everywhere else in this class) →
mode 3 replaces the falloff term with `ship[+0x20]`, i.e. **mode 3 ignores the wind angle**
`[interpretation: 3 = a forced/full-sail mode]`.

### Read/write table — `sub_FE2CC0`

| offset | access | width / type | quoted use |
|---|---|---|---|
| `this+0x10` (`a1[1]`) | R | vec4 (xyz used) | `v10 = _mm_mul_ps(v8, v8)` / `*a5` dot — ship direction |
| `this+0x70` (`a1[7]`) | **W** | vec4 | `a1[7] = v24;` — last sail-force vector |
| `this+0x80` (`a1[8]`) | **W** | f32 | `a1[8] = *result;` with `result = sub_5BB7A0((int)&a4[10], (int)v27, &v25);` — meaning UNPROVEN |
| `this+0x90` (`a1[9]`) | R | vec4 | `v22 = _mm_mul_ps(a1[9], v9);` + `fabs(...)` — sail area/scale vector |
| `this+0xBC` (`a1[11].m128_i32[3]`) | R | u32 | `if ( a1[11].m128_i32[3] == 3 )` — sailMode |
| `a4+0x4F0` (`a4[79]`) | **W** (accumulate) | vec4 | `a4[79] = _mm_add_ps(... v24), a4[79]);` |
| `ship+0x20` | R | f32 | `*(unsigned int *)(v16 + 32)` (mode-3 thrust scalar) |
| `ship+0x48` | R | f32 | `*(float *)(v16 + 72)` (force gain) |
| `ship+0x4C` | R | f32 | `*(float *)(v16 + 76)` (falloff cutoff, **degrees**) |
| `a3` (arg) | R | f32 | `_mm_shuffle_ps((__m128)a3, ...)` — dt |

No angle and no billow is **stored** on the SailManager by this function.

---

## 2. `sub_FE7870` — thrust/speed integrator

Full body in `FE7870.c`. Signature `sub_FE7870(this@ecx, a5 = owner ship, a6 = float)`; it is called from
`sub_FEDC50` (`SUB_FEDC50.c`: `sub_FE7870(this, (int)&savedregs, a3, this, (float *)a3, a2);`).

Key arithmetic (quoted):

```c
  v7 = *(float *)(a1 + 228);
  if ( v7 <= 0.0 )
    v7 = *(float *)(LODWORD(v27) + 156);
  v9 = *(_DWORD *)(a1 + 188);
  if ( v9 == 3 )
  {
    v10 = v25;
    *(float *)(a1 + 208) = *(float *)(LODWORD(v27) + 152);
    if ( v10 > (float)(result[9].m128_f32[1] * 0.27777779) )
      v24 = result[10].m128_f32[0];
  }
  else
  {
    if ( !v9 )
    {
      *(_DWORD *)(a1 + 200) = 0;
      return result;
    }
    *(float *)(a1 + 208) = *(float *)(LODWORD(v27) + 148);
  }
  v11 = *(float *)(a1 + 216);
  if ( fabs(v11) <= 0.00050000002 )
    v11 = *(float *)(a1 + 208) * 0.27777779;
  v12 = *(float *)(a1 + 224) * v11;
  ...
  *(float *)(a1 + 212) = v12;
  v13 = sub_FE7640(a1, SLODWORD(v26));
  v14 = *(float *)(a1 + 220);
  v27 = v13 * v27;
  if ( v14 > 0.0 && v14 < v27 )
    v27 = v14;
  ...
  *(float *)(a1 + 200) = sub_1C51E40(a5) * ((v27 * v17 - v25) / v24 + (v17 * v25 - v25) / a6);
  ...
  *(float *)(a1 + 200) = *(float *)(a1 + 200) - (float)(_mm_shuffle_ps(v20, v20, 17).m128_f32[0] + v20.m128_f32[0]);
```

`0.27777779` = 1/3.6 → km/h ↔ m/s. `v27` before the division is `sub_FE7640(...) * (*(this+224) * speed)`
— i.e. **the sail-effectiveness factor is multiplied into the target speed**.

### Read/write table — `sub_FE7870`

| offset | access | width | quoted use |
|---|---|---|---|
| `this+0xBC` | R | u32 | `v9 = *(_DWORD *)(a1 + 188);` — sailMode (3 / 0 / other) |
| `this+0xC8` | **W** | f32 | `*(float *)(a1 + 200) = ...` (acceleration, m/s²); zeroed for mode 0 |
| `this+0xD0` | R/**W** | f32 | `*(float *)(a1 + 208) = *(float *)(LODWORD(v27) + 152);` (mode 3) / `+ 148` (other) — target speed, copied **from the owner**, same role as the proven `targetSpeedKmh +0xD0` |
| `this+0xD4` | **W** | f32 | `*(float *)(a1 + 212) = v12;` where `v12 = *(float *)(a1 + 224) * v11;` |
| `this+0xD8` | R | f32 | `v11 = *(float *)(a1 + 216);` — if `|v11| <= 0.0005` fall back to `+0xD0 * 0.27777779` (km/h→m/s) → this is `currentSpeedMs` |
| `this+0xDC` | R | f32 | `v14 = *(float *)(a1 + 220);` `if ( v14 > 0.0 && v14 < v27 ) v27 = v14;` — clamp |
| `this+0xE0` | R | f32 | `v12 = *(float *)(a1 + 224) * v11;` — multiplier |
| `this+0xE4` | R | f32 | `v7 = *(float *)(a1 + 228);` fallback `owner+0x9C` |
| `a5+0x124` | R | f32 | `v16 = 1.0 - a5[292];` (owner, not SailManager) |

**No angle and no billow stored here either.**

---

## 3. `sub_FE7280` — the 0..1 "sail effectiveness" function (the real billow/furl quantity)

`FE7280.c` (0xFE7280, 952 bytes). Called from `sub_FE7640`, `sub_FE7730`.

```c
  if ( *(_DWORD *)(a1 + 188) == 3 )
    return 1.0;
  ...
  sub_4F4B20(v6, (int)v43, &v41, (int)&v37, 1);        // wind vector
  ...                                                    // normalise -> v21
  if ( _mm_movemask_ps(_mm_cmple_ps(_mm_max_ps(v22[1], _mm_sub_ps(v11, v22[1])), (__m128)xmmword_2687060)) == 15 )
  {
    v36 = 0;
  }
  else
  {
    ...                                                  // ship dir -> v25[1]
    if ( v40.m128_f32[0] < 1.0 )
    {
      if ( v40.m128_f32[0] > -1.0 )
        v36 = COERCE_FLOAT(__libm_sse2_acosf((__m128i)v40.m128_u32[0], (__m128i)v35)) * 0.31830987;
      else
        v36 = 3.1415927 * 0.31830987;
    }
    else
    {
      v36 = 0.0 * 0.31830987;
    }
  }
  return sub_1710B70(LODWORD(v36));
```

`0.31830987` = 1/π. So `v36 = acos(dot(shipDir, windDir)) / π` ∈ **0 .. 1 for 0°..180°**
(1.0 when the ship points dead into the wind). `sub_1710B70` shapes this value before returning it
(body not analysed — UNPROVEN whether it is identity, a curve, or a clamp).

### Consumers of that 0..1 value

`sub_FE7640` (0xFE7640):

```c
  switch ( *(_DWORD *)(this + 188) )
  {
    case 1:
      v6 = 0.5;
      break;
    case 2:
    case 3:
      v6 = 1.0;
      break;
    default:
      break;
  }
  v11 = v6;
  if ( v5 && sub_105B470(v5) == *(_DWORD *)(this + 8) && *(_BYTE *)(v3 + 164) )
    v11 = sub_FE7280(this, (int)&savedregs) * v6;
  v12 = *(float *)(this + 196) * v11;
```

→ **`0.5` (mode 1) / `1.0` (modes 2,3) / `0.0` (mode 0)** × the 0..1 angle factor × `this+0xC4`.
This is the closest thing in the binary to a "furl fraction × sail scale", and it is **returned, never stored**.

`sub_FE7730` (0xFE7730):

```c
  v27 = sub_FE7280(a1, (int)v29);
  v28 = *(unsigned int *)(a1 + 292);          // this+0x124 read as float below
  ...
  v27 = v8 * (*(float *)&v28 * v27);
  ...
  a5[80] = _mm_add_ps(
             _mm_mul_ps(_mm_mul_ps(_mm_shuffle_ps(v21, v21, 0), v25), _mm_shuffle_ps((__m128)a7, (__m128)a7, 0)),
             a5[80]);
```

→ `this+0x124` is a **f32 sail-force scale** multiplied by the same 0..1 factor and integrated into
`a5+0x500`.

---

## 4. The `+0x100..+0x143` per-tick region

### What the ctor actually does there (disassembly, 0xFF2180..0xFF2340, `movss` scan)

```
0xff220c  movss xmm1, ds:dword_1E3D7B4
0xff2214  movss dword ptr [esi+0C4h], xmm1
0xff221c  movss dword ptr [esi+0D4h], xmm1
0xff2224  movss dword ptr [esi+0E0h], xmm1
0xff2230  movss dword ptr [esi+0C0h], xmm0
0xff2238  movss dword ptr [esi+0C8h], xmm0
0xff2240  movss dword ptr [esi+0CCh], xmm0
0xff2248  movss dword ptr [esi+0D0h], xmm0
0xff2250  movss dword ptr [esi+0D8h], xmm0
0xff2258  movss dword ptr [esi+0DCh], xmm0
0xff2260  movss dword ptr [esi+0E4h], xmm0
0xff228e  movss dword ptr [esi+120h], xmm0
0xff2296  movss dword ptr [esi+124h], xmm0
0xff229e  movss dword ptr [esi+128h], xmm0
0xff22a6  movss dword ptr [esi+12Ch], xmm0
0xff22ae  movss dword ptr [esi+130h], xmm0
0xff22b6  movss dword ptr [esi+134h], xmm0
0xff22be  movss dword ptr [esi+138h], xmm0
0xff22c6  movss dword ptr [esi+13Ch], xmm0
0xff22ce  movss dword ptr [esi+140h], xmm0
0xff22f7  movss dword ptr [esi+274h], xmm0
```

(`xmm0` is the zero constant here; `xmm1` = `dword_1E3D7B4`, the value `+0xC4` starts at.)

Region map (only what the above proves):

| offset | proven fact |
|---|---|
| `+0xC4` | f32 initialised from `dword_1E3D7B4`; re-written every update by `sub_FEDC50` (`*(float *)(this + 196) = *(float *)(a3 + 800);` = ship `+0x320`) — a **sail scale**, not an angle |
| `+0xC8` | acceleration output of `sub_FE7870` |
| `+0xD0` | target speed (km/h), copied from owner `+0x94`/`+0x98` |
| `+0xD4` | `= (+0xE0) * speed` inside `sub_FE7870` |
| `+0xD8` | current speed (m/s); `0.0005` epsilon fallback |
| `+0xDC` | target-speed clamp |
| `+0xE0` | speed multiplier |
| `+0xE4` | f32, fallback to owner `+0x9C` |
| `+0x100..+0x11C` (8 dwords) | **not touched by any `movss` store in the ctor range**; no writer found — UNPROVEN |
| `+0x120..+0x140` (9 floats) | zeroed by the ctor (quotes above) |
| `+0x124` | f32 sail-force scale, **read** by `sub_FE7730` (`*(unsigned int *)(a1 + 292)` used as `*(float *)&v28`); ctor leaves it **0**, so a per-tick writer must exist |
| `+0x144` | first field after the region; `0xF9C249` writes `+0x140` and `+0x144` but on an **unverified** object |

Method and negative results, stated plainly:
- Decompiled-tree greps over `FE*.c`/`FF*.c` and individually over `FEDD60, FEE070, FEE3D0, FEEC50,
  FEF810, FEDAD0, FEA*, FEB*, FEC*` for stores at offsets 256..323 returned **no SailManager writer**
  (only `FE0C80: *(_BYTE *)(v1 + 312) = ...` and `FE0E10: *(_BYTE *)(v1 + 256) = 0;`, both on a class with a
  pointer at `this+0x130`, not SailManager).
- Whole-image `movss [r+100h] / [r+120h] / [r+140h]` byte-pattern scan (60 hits) found the ctor sites above
  plus `0x112E8D8`, `0x11D2484`, `0x11D26A9`, `0x1138E5F`, `0xF9C249` writing `[reg+140h]`; the base object
  of those was **not** verified to be a SailManager, so they are **not** evidence.
- `sub_FE2CC0`, `sub_FE7870`, `sub_FEDC50`, `sub_FE7640`, `sub_FE7730` touch **none** of `0x100..0x143`.

**Conclusion for item 2: the per-tick writer of `0x100..0x143` was not identified. Its existence is proven
by `+0x124` (zeroed by the ctor, multiplied into sail force by `sub_FE7730`), but no function writing it was
found in the dumped tree or in the `movss` scan.**

---

## 5. Identified fields / answer

| question | answer | confidence |
|---|---|---|
| angle to wind | **computed twice, never stored**: `sub_FE2CC0` → `acos(dot) * 57.29578` (**degrees**, compared to `ship+0x4C`); `sub_FE7280` → `acos(dot) * 0.31830987` (**fraction of 180°**, 0..1) | high — both arithmetic chains quoted |
| billow / furl | **no stored billow**; the 0..1 sail-effectiveness factor is `sub_FE7280`'s return, scaled by mode (`0 / 0.5 / 1.0`, `FE7640:36-45`) and by `this+0xC4` (`v12 = *(float *)(this + 196) * v11;`) and by `this+0x124` (`FE7730`), then consumed as a speed/force multiplier | partial |
| unit of "angle" | radians inside `acos`; **degrees** at `0xFE2CC0` (`v19 = v17 * 57.29578`); **0..1 = angle/π** at `0xFE7280` (`* 0.31830987`) | high |
| where per-tick sail geometry lives | `+0x100..+0x143` is the only uncopied region (`0xFE6E40` clone) and the ctor only zeroes `+0x120..+0x140`; **writer UNKNOWN** | low |

`+0x70` / `+0x80` / `+0x90` on the SailManager (written/read only by `sub_FE2CC0`) are vectors, not angles:
`a1[7] = v24` is the force vector, `a1[9]` is the sail-scale vector, `a1[8] = *sub_5BB7A0(...)` is a scalar of
unproven meaning.

---

## 6. Smallest live probe (for the unproven parts)

1. Breakpoint at `0xFEDC50` entry (`sub_FEDC50`, the per-update writer). **`ECX` is the SailManager `this`**
   — its first statement is `sub_FE7870(this, ...)`, and it then writes `+0xBC`/`+0xC4` (quoted above).
2. Dump `[ecx+0x100 .. ecx+0x143]` as **float** in Cheat Engine / x64dbg and log each frame (the log in
   `ops/evidence/solo-comps.log` already shows this workflow is available).
3. Turn the ship through the wind (heading 0° → 180° relative to wind) at constant speed. Expected signal:
   one of `+0x100..+0x143` moves monotonically `0 → π` (radians) or `0 → 180` (degrees) or `0 → 1`
   (π-normalised). That field is the sail angle.
4. Switch sail modes 0 → 3 (furled → full). Expected signal: one field moves `0 → 1` while the angle field
   stays fixed. That field is the billow/furl fraction.
5. Cross-check `+0xC4` against `ship+0x320` and `+0x124` (should equal whatever `sub_FE7730` multiplies by).

If neither step 3 nor step 4 produces such a field, the region is not sail state and the fields must be
looked for in the object returned by `sub_1733D20(this)` (the owning ship) instead.

---

## 7. UNPROVEN

- Writer, per-slot meaning, and units of `SailManager+0x100..+0x143` (only `+0x124` is proven *read*).
- Meaning of `SailManager+0x80` (`a1[8] = *sub_5BB7A0((int)&a4[10], (int)v27, &v25);`).
- Meaning of the constants `xmmword_2687020`, `xmmword_2687030`, `xmmword_26870C0`, `xmmword_1E4F110`,
  `xmmword_2686FD0`, `xmmword_2687060` (used as masks/normalisation; not decoded).
- Whether `sub_1710B70` (called at the end of `sub_FE7280`) is identity, a clamp, or a curve.
- Whether `a1` in `sub_FE2CC0` is the SailManager: supported by `a1[11].m128_i32[3]` == `this+0xBC` matching
  the mode test in `sub_FE7640`/`sub_FE7730`/`sub_FE7280`, but not confirmed by a vtable/ctor trace.
- Mapping of `ship+0x48` / `ship+0x4C` / `ship+0x20` (`sub_1733D20(this)` result) back to the ship class.
- No live probe was executed; all values above are static.
