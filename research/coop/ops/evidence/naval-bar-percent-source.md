# Naval health bar — where the percentage comes from (independent route)

Session: IDA MCP `idb_open` on `D:\SteamLibrary\steamapps\common\Assassin's Creed IV Black Flag\AC4BFSP.exe.i64`
(session `d7b9887c`, closed at end). Decompiled-tree fallback: `C:\Users\Administrator\ac4-decomp\<VA>.c`.
All quotes below are verbatim from Hex-Rays / the decompiled tree, tagged with the function VA.

Purpose: reach the ship hull-health VALUE via the health-bar fill path, as an independent cross-check on
`ShipHealthCondition::Evaluate` (`0x1913100`) → `sub_1038330(target,0)` → vtable `+0x1B4` / `+0x1B8`.

---

## 0. Xrefs to the band mapper `0x11A23A0` (the function the bar's setCurrent goes through)

`xrefs_to 0x11A23A0` → 4 code refs:

| ref | containing function (decomp file) |
|---|---|
| `0x12F67CB` | `sub_12F66E0` @ `0x12F66E0` ("Sink" path) |
| `0x13015A6` | `sub_1301580` @ `0x1301580` |
| `0x1304C48` | `sub_1304BD0` @ `0x1304BD0` |
| `0x1588974` | `sub_15888E0` @ `0x15888E0` |

---

## 1. `sub_11A23A0` @ `0x11A23A0` — it CONSUMES a percentage, it does not compute one

```c
// 0x11A23A0  sub_11A23A0  size=230
char __cdecl sub_11A23A0(int a1, unsigned int a2, _DWORD *a3, unsigned int *a4)
{
  int v4; // eax
  ...
  v4 = sub_193D8F0(a1);
  if ( v4 )
  {
    v5 = (__int64)(*(float *)(v4 + 1376) * 100.0);
    v6 = (__int64)(100.0 * *(float *)(v4 + 1372));
  }
  else
  {
    v5 = 33;
    v6 = 66;
  }
  v7 = a2;
  if ( a2 >= 0x64 )
    v7 = 100;
  if ( v7 > v5 )
  {
    if ( v7 > v6 )
    {
      *a3 = 2;
      v9 = 100 * (v7 - v6) / (100 - v6);
    }
    else
    {
      *a3 = 1;
      v9 = 100 * (v7 - v5) / (v6 - v5);
    }
    *a4 = v9;
    return 1;
  }
  else
  {
    *a3 = 0;
    *a4 = 100 * v7 / v5;
    return 1;
  }
}
```

Reading:
* `a1` = an object **id**, resolved by `sub_193D8F0(id)` to the settings/threshold object `T`
  (`T+0x560` = 1376 → low threshold, `T+0x55C` = 1372 → high threshold; 33/66 fallback).
  These are the same two floats `sub_12B4720` copies into `dword_2916CBC` / `dword_2916CC0`.
* `a2` is **the percentage (0..100) supplied by the caller**. `a3` ← band `0|1|2`,
  `a4` ← percentage **within** that band (0..100).
* Nothing in this function touches the ship. It is a pure 3-segment mapper: it tells the UI which of
  three bar segments to fill and how full. This confirms the earlier note that the 33/66 pair is
  band thresholds, not health.

---

## 2. Caller #1 — `sub_13079E0` @ `0x13079E0` (the live driver) and `sub_1301580` @ `0x1301580`

```c
// 0x13079E0  sub_13079E0  size=137
void __thiscall sub_13079E0(int *this, int a2)
{
  ...
  v3 = *(this + 2);
  if ( v3 == 2 || v3 == 3 )
  {
    v4 = a2 ? *(_DWORD *)(a2 + 2292) : 0;
    if ( v4 && sub_13114E0(dword_4DE3788) != 10 )
    {
      v5 = (__int64)(*(float *)(v4 + 812) * 100.0);
      if ( *(this + 30) != v5 )
      {
        *(this + 30) = v5;
        sub_1301580((int)this);
      }
      sub_1304C70(this, 0);
    }
  }
}
```

```c
// 0x1301580  sub_1301580  size=0x4b
int __thiscall sub_1301580(_DWORD *this)
{
  ...
  v2 = (_DWORD *)*(this + 10);
  if ( v2 )
    v3 = sub_7EFA90(v2);
  else
    v3 = 0;
  result = sub_11A23A0(v3, *(this + 30), &v5, &v6);
  if ( (_BYTE)result )
    return sub_11DA8F0(this, L"setCurrent", v5, v6);
  return result;
}
```

**The percentage argument is `*(float *)(v4 + 812) * 100.0`**, where `v4 = *(a2 + 2292)` and `a2` is the
entity passed into the refresh. `812` = `0x32C`. It is a **float fraction in [0,1]** (multiplied by 100
to become the 0..100 argument), cached on the widget at `this+30` (`0x78`) and only recomputed when it
changes. `sub_1301580` then forwards it verbatim to `sub_11A23A0` and pushes the result to the UI as
`setCurrent(band, subPercent)`.

---

## 3. Caller #2 — `sub_15888E0` @ `0x15888E0` (second, independent producer)

```c
// 0x15888E0  sub_15888E0  size=165
char __thiscall sub_15888E0(_DWORD *this, int *a2)
{
  ...
  v3 = (_DWORD *)*(this + 10);
  if ( v3 && (v4 = sub_7EFA90(v3)) != 0 )
  {
    v5 = *(_DWORD *)(v4 + 2292);
    if ( v5 )
    {
      v6 = sub_105B470(*(int ***)(v4 + 2292));
      goto LABEL_7;
    }
  }
  ...
LABEL_7:
  *a2 = sub_11E0C20(v6);
  if ( v5 )
    v7 = *(float *)(v5 + 812);
  else
    v7 = 0;
  ...
  return sub_11A23A0(v9, (__int64)(v7 * 100.0), a2 + 1, (unsigned int *)a2 + 2);
}
```

Same field, reached without the widget cache: entity (`this+10` → `sub_7EFA90`) → `+0x8F4` (2292) →
**float at `+0x32C` (812)** → ×100 → `sub_11A23A0`. This is an independent read of the same value,
not a copy of the widget's cached int.

---

## 4. Caller #3 — `sub_12F66E0` @ `0x12F66E0` (the "Sink" death UI)

```c
// 0x12F66E0  sub_12F66E0  (excerpt)
      v11 = *(_DWORD *)(*(_DWORD *)(*(_DWORD *)(v10 + 32) + 112) + 488);
      v12 = (*(int (__thiscall **)(int))(*(_DWORD *)v11 + 4))(v11);   // vtable slot +4
      v13 = v12;
      v8 = v12 ? *(_DWORD *)(v12 + 2292) : 0;
      if ( v8 )
      {
        sub_11A23A0(v13, (__int64)(*(float *)(v8 + 812) * 100.0), &v18, &v17);
```

Third route to the same `+0x32C` fraction: object obtained via **vtable slot `+4`** (`*(vtable+4)`,
the second virtual entry — an accessor, not the `+0x1B4` health getter), then `+0x8F4` → `+0x32C` → ×100.
Note this caller passes `v13` (the object id, not an entity) as the threshold key.

---

## 5. Caller #4 — `sub_1304BD0` @ `0x1304BD0` (integer pair variant, same UI)

```c
// 0x1304BD0  sub_1304BD0  size=157
void __thiscall sub_1304BD0(int this)
{
  unsigned int v2; // eax
  double v3; // st6
  ...
  v2 = *(_DWORD *)(this + 132);
  v3 = (double)*(unsigned int *)(this + 136);
  v4 = *(_DWORD **)(this + 40);
  v6 = (__int64)((double)v2 / v3 * 100.0);
  *(_DWORD *)(this + 120) = v6;
  if ( v4 )
    v5 = sub_7EFA90(v4);
  else
    v5 = 0;
  if ( sub_11A23A0(v5, *(_DWORD *)(this + 120), &v7, (unsigned int *)&v6 + 1) )
    sub_11DA8F0((const WCHAR **)this, (int)L"setCurrent", v7, SHIDWORD(v6));
}
```

A **current/max × 100 on two integer fields of the widget itself** (`this+0x84` / `this+0x88`).
The writer of the numerator and the writer of the denominator were resolved:

```c
// 0x1307A70  sub_1307A70  size=69   -- writes the numerator, then re-derives percent
void __thiscall sub_1307A70(_DWORD *this, int a2, char a3)
{
  if ( sub_13114E0(dword_4DE3788) == 10 )
  {
    if ( a2 == *(this + 33) )      // *(this+33) == byte offset 132 == 0x84
    {
      if ( a3 )
        sub_1304BD0((int)this);
    }
    else
    {
      *(this + 33) = a2;
      sub_1304BD0((int)this);
    }
  }
}
```

Its only xref is `0xF7410C` inside:

```c
// 0xF740F0  sub_F740F0  size=35
int __cdecl sub_F740F0(int a1)
{
  result = sub_1311470(15);
  if ( result )
    return sub_1307A70(a1, 0);
  return result;
}
```

i.e. the integer path is only ever driven with **0** (a reset/kill path) — it is not the normal
per-frame health feed. The live feed is §2/§3/§4.

Denominator (max) for that integer path:

```c
// 0x13097D0  sub_13097D0  (excerpt)
      v4 = (__int64)*(float *)(v3 + 136);          // v3 from *(dword_4DE6D48+2068)
      if ( sub_13114E0(dword_4DE3788) == 10 )
      {
        if ( v4 != *(_DWORD *)(this + 136) )
          *(_DWORD *)(this + 136) = v4;            // *(this+136) == 0x88 == max
        sub_1304BD0(this);
      }
```

```c
// 0x1304C70  sub_1304C70  (excerpt)  -- the max, and it uses THE SAME +0x1B8 accessor
      v7 = sub_1038330(v6, 0);
      if ( v7 )
      {
        v8 = (__int64)((double (__thiscall *)(int))*(_DWORD *)(*(_DWORD *)v7 + 440))(v7);  // vtable+0x1B8
        ...
        sub_1302310(this, (int)L"setMax", 50, *(this + 31), v15, v11);
```

with `v6 = sub_105B470(*(int ***)(sub_7EFA90(*(this+10)) + 2292))`, and
`v11 = (__int64)((double)*(this+31) * *(float *)(v13 + 1360))` (a scale factor on the threshold object).

**This is the hard cross-check:** the bar's *max* comes from `sub_1038330(entity,0)` → vtable
**`+0x1B8` (440)** — the exact same object and slot `ShipHealthCondition::Evaluate` (`0x1913100`, case 4)
uses for its `max`, and the object is reached from the **same** `entity+0x8F4` component
(`+2292` → `sub_105B470`):

```c
// 0x1913100  sub_1913100  (case 4, verbatim)
      v9 = (*(int (__thiscall **)(int *))(*a1 + 92))(a1);
      v3 = sub_1038330(v9, 0);
      v10 = v3;
      if ( v3 )
      {
        v11 = ((double (__thiscall *)(int, int))*(_DWORD *)(*(_DWORD *)v3 + 440))(v3, a2);   // +0x1B8 = max
        ...
          v17 = ((double (__thiscall *)(int))*(_DWORD *)(*(_DWORD *)v10 + 436))(v10) / v16 * 100.0; // +0x1B4 = current
```

---

## 6. What is at `this+0x578` (`sub_11E9ED0`, `sub_1220B60`) — thresholds only

```c
// 0x11E9ED0  sub_11E9ED0  (excerpt);  *((_DWORD*)this + 350) == this+1400 == 0x578
  if ( !a2 )
  {
    v4 = *(float *)(*((_DWORD *)this + 350) + 1376);   // 0.66 / 0.33 table
    goto LABEL_7;
  }
  if ( a2 == 1 )
  {
    result = *((_DWORD *)this + 350);
    v4 = *(float *)(result + 1372);
LABEL_7:
    v3 = v4 * *((float *)this + 45);                    // threshold * this+0xB4 (a maximum)
```

```c
// 0x1220B60  sub_1220B60  (excerpt)
    v2 = *(_DWORD *)(this + 1400);                      // 0x578
    v3 = *(float *)(this + 180);
    v4 = *(float *)(this + 208);                        // current
    v6 = *(float *)(v2 + 1376) * v3;
    if ( v6 < v4 )
    {
      v6 = *(float *)(v2 + 1372) * v3;
      ...
      *(float *)(this + 212) = v6;                      // band value
```

Both read **only `+1372` / `+1376`** off the `+0x578` object and multiply them by a per-instance
scalar (`this+0xB4`, `this+0x2D*4`). The object at `+0x578` is the *threshold table* (the same
`sub_193D8F0(id)` object — `+0x55C` = 0.33, `+0x560` = 0.66, plus `+0x550` (1360) scale). It holds
**no live health value**; the live "current" in `0x1220B60` is on `this+0xD0` (208), not on `+0x578`.

---

## 7. The chain, stated plainly

Live (non-"10th-Generation" platform branch) path:

```
entity                                   (arg / sub_7EFA90(*(widget+0x28)))
  └─ +0x8F4 (2292)  →  ship status component X
        └─ +0x32C (812)  : FLOAT fraction in [0,1]   <-- the health value the bar reads
              │
              ├─ pct = (int)(*(float*)(X+0x32C) * 100.0)          [sub_13079E0 / sub_15888E0 / sub_12F66E0]
              │     → widget+0x78 cache → sub_1301580 → sub_11A23A0(id, pct, &band, &subPct)
              │     → sub_11DA8F0(this, L"setCurrent", band, subPct)
              │
              └─ max = sub_1038330(sub_105B470(X), 0) → vtable+0x1B8 (440)   [sub_1304C70]
                    (same object + slot ShipHealthCondition uses as its max)
```

`sub_11A23A0` then splits that percentage at the 33/66 thresholds into band (0/1/2) + fill-within-band,
which is what the on-screen naval health bar consumes.

## 8. Verdict

**Yes** — the bar's percentage is `current / max * 100` for a health object, and the two halves are
obtained by *two different* code paths that provably meet on the same object:

* the **percentage** is read as an already-normalised float fraction `+0x32C` on the component at
  `entity+0x8F4` and multiplied by `100.0` (three independent call sites: `0x13079E0`, `0x15888E0`,
  `0x12F66E0`), i.e. it is `current/max` maintained by the game, not the raw current;
* the **max** is fetched via `sub_1038330(entity,0)` + virtual slot `+0x1B8` — the identical object and
  slot as `ShipHealthCondition::Evaluate`'s max, and its current is slot `+0x1B4`.

Termination check against the `+0x1B4` getter: the bar's *percentage* terminates on the **component**
object `X` at `entity+0x8F4` (`+0x32C`), while the `+0x1B4`/`+0x1B8` getters are called on
`H = sub_1038330(sub_105B470(X), 0)`. `X` and `H` are **not proven to be the same object** — `X` is
passed through `sub_105B470` before `sub_1038330`, which looks like a component → owner/entity hop.
What *is* proven is that `H`'s `+0x1B8` (max) is the denominator used to label the bar, and that the
normalised `+0x32C` fraction lives on the component owned by the same entity.

Class name of `X` / `H`: **not resolved this session** (no `class_census.py` run, no vtable dump of
`sub_1038330`'s return value). Do not treat any class label as established.

## 9. UNPROVEN / open

1. **`X` vs `H` identity.** Whether `sub_105B470(X)` is a component→owner hop (making `X != H`) or an
   identity/wrapper call (`X == H`) was not decompiled here. If they are the same object, `+0x32C` and
   `+0x1B4` are two views of one struct.
2. **Implementation of `H`'s vtable `+0x1B4` (436) and `+0x1B8` (440).** Not decompiled in this
   session. The natural test is whether slot `+0x1B4` returns `*(float*)(this+0x32C)`; if it does,
   the cross-check becomes an exact identity rather than a behavioural match.
3. **Class of `X` and of `H`.** Requires resolving the vtable reached via `sub_1038330` (and a
   `class_census.py` id lookup for the object id passed to `sub_11A23A0`). Not done.
4. **`+0x32C` write site.** Who maintains the fraction (clamp to [0,1], update cadence) was not
   traced. Only its three read sites are proven.
5. **`sub_13114E0(dword_4DE3788) != 10`** gates the float-fraction path; the `== 10` branch
   (`0x1304BD0` / `0x13097D0` integer pair, max defaulting to `6000 * n`) is a parallel
   implementation whose health source (`v3 = *(dword_4DE6D48+2068)` → `float +0x88`) was read but
   not tied to a named class.
6. `sub_1304BD0`'s two `fn: null` xrefs at `0x1307A99` / `0x1307AAB` (inside `sub_1307A70`,
   `0x1307A70`) were resolved only at source level, not re-verified instruction-by-instruction in IDA
   (IDA does not carry function bounds for that region).
