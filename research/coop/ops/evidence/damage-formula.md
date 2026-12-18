# Hull damage formula + sink sequence — static RE (P3 / P4 reclassified as STATIC targets)

Date: 2026-11-08
Binary: `AC4BFSP.exe` (i64 opened via IDA MCP, session `c0db2252`)
Decompile source used: **`C:\Users\Administrator\ac4-decomp\<VA>.c`** (see *Method* — the live IDA
session had no function definitions for the 0x12xxxxx range, so `decompile`/`lookup_funcs` returned
`Not a function` for every VA of interest; the 128 341-file decomp tree was used instead, cross-checked
against raw bytes read with `get_bytes`).

Tagging: every quoted body is tagged with its VA. Anything not backed by a quoted body or a byte read is
listed in **UNPROVEN**.

---

## Method / limitation (read this before trusting anything below)

* `find_bytes "8B ?? 2C 01 00 00"` (load of `[reg+0x12C]`, the setter slot) returns **349** hits in the
  image. Mapping those hits to their owning functions was **impossible in this session**: `idb_open`
  produced a database in which `lookup_funcs("0x1225A10")`, `decompile("0x1225A10")` and
  `decompile("sub_1220B60")` all fail with `Not a function` / `Decompilation failed`, while
  `get_bytes("0x1225A10")` returns a valid prologue
  (`55 8B EC F3 0F 10 45 08 83 EC 08 56 8B F1 F3 0F 10 8E D0 00 00 00 ...`).
  So the byte search cannot be resolved to call sites from inside this session.
* The workaround that *did* work: IDA renders an indirect vtable call at `+0x12C` as
  `(*(...))(x, ...)` with the literal `+ 300` in the decompiled C. Grepping the decomp tree for
  `+ 300))(reg` yields **27 candidate functions**; intersecting with files that also use slot `0x1B4`
  (the HP getter, rendered `+ 436`) leaves exactly **two** damage writers, both quoted below.
* Nothing here was verified against a running game. The observed live deltas are used **only** as a
  cross-check, per the dispatch.

---

## 1. The setter chain (proven)

`GcLShip` vtable slot `0x12C` → `sub_12279B0` → `sub_1225A10`. `0x1225A10` is 802 bytes.

```c
// 0x12279B0  size=23
void __thiscall sub_12279B0(void *this, float a2) { sub_1225A10((int)this, a2); }
```

`xrefs_to 0x1225A10` returns **exactly one** code xref: `0x12279be`, inside `sub_12279B0`. There is no
direct caller anywhere in the image — every hull write goes through the vtable. That is why the
"damage writer" had to be found by the slot-grep above and not by xrefs.

Body (abridged to the load-bearing lines; `this` is the ship, `a2` the requested new HP):

```c
// 0x1225A10  size=802   (offsets: +0xD0=208 HP, +0xB4=180 maxHP, +0x160=352 flags, +0x578=1400 cfg)
v4 = *(float *)(this + 208);                       // current HP
if ( a2 != v4 ) {
  if ( v4 > a2 ) {                                  // ---- only on a DECREASE (damage)
    if ( (*(_BYTE *)(this + 352) & 1) != 0 ) return;         // invuln bit0 -> reject
    if ( *(_BYTE *)(this + 920) ) { sub_169DF60(); if (sub_169DC80(6)) return; }
  }
  if ( (*(_BYTE *)(this + 352) & 8) != 0 && v2 < 1.0 ) { v2 = 1.0; a2 = 1.0; }  // floor at 1.0
  if ( *(float *)(this + 208) > 0.0 || v2 >= 0.0 ) {
    v24 = 0.0;
    if ( sub_11F7070((float *)this, &v24) && a2 < v24 ) a2 = v24;   // ---- data-driven FLOOR
    ...
    v10   = *(_DWORD *)(this + 1092);                 // per-owner data block
    v12   = *(slot + 440);                            // GetMaxHP
    v11   = v12(this) * *(float *)(v10 + 88);         // threshold = maxHP * lowHealthFrac
    ...
    if ( v14 > v11 ) goto LABEL_45;                   // HP still above threshold -> no event
    if ( v14 > 0.0 ) { ... *(this + 1984) = 1; v15 = dword_4DEAD5C; }
    else             { v15 = dword_4DEADE0; }
    sub_A014A0((void *)this, v15, 0);                 // fire event
LABEL_45:
    *(float *)(this + 208) = a2;                      // write +0xD0
    sub_1220B60(this);                                // band / threshold update
    v16 = *(_DWORD *)(this + 1392);
    if ( v16 && *(_BYTE *)(this + 920) ) {
      v17 = a2 / *(float *)(this + 180);              // RATIO = hp/max
      if ( v17 <= 0.0 || v17 >= 1.0 ) v17 = clamp;    // 0 or 1
      *(float *)(v16 + 812) = v17;                    // publish ratio to *(this+1392)+0x32C
    }
    ... event type 6 ... *(v19 + 216) = *(this + 208) / *(this + 180);
    *(float *)(this + 1312) = *(float *)(this + 208); // mirror to +0x520
  }
}
```

**Correction to the previously recorded fact:** `*(this+1392)+0x32C` receives **hp/max (a 0..1 ratio)**,
not "new/max" as a pair — the code writes a single float `v17`. And it is only written when
`*(this+1392) != 0 && *(this+920) != 0`.

### 1a. The HP floor — `sub_11F7070` (proven) — why hulls never reach 0

```c
// 0x11F7070  size=228    (this is float*; +45 dwords = +0xB4 = maxHP)
v3 = *((_DWORD *)this + 87);          // +0x15C : floor-mode enum
if (v3) {
  if (v3 - 1) {
    if (v3 - 1 == 1) {
      if (*((_BYTE *)this + 920)) { *a2 = 1.0; return 1; }
      *a2 = *(float *)(*((_DWORD *)this + 273) + 88) * *(this + 45) + 1.0;   // frac*maxHP + 1.0
      return 1;
    }
    return 0;                          // mode >= 3 -> NO floor
  }
  *a2 = *(float *)(*((_DWORD *)this + 350) + 1376) * *(this + 45) + 1.0;     // cfg+0x560 * maxHP + 1
  return 1;
}
*a2 = *(float *)(*((_DWORD *)this + 350) + 1372) * *(this + 45) + 1.0;       // cfg+0x55C * maxHP + 1
return 1;
```

So the minimum settable hull value is `floorFrac * maxHP + 1.0`, where `floorFrac` is read from the
ship's config object `*(this+1400)` at `+0x55C` or `+0x560`, selected by the mode byte at `+0x15C`.
For a 900-hull ship with a 0.22 fraction that is ~199 — and a −200 delta from ~399 would land exactly
on the floor. This is the single most likely explanation for the clean `−200.000` observation, but the
actual `floorFrac` values were **not** read (UNPROVEN).

### 1b. Band update — `sub_1220B60` (proven)

```c
// 0x1220B60  size=207
if ( *(_BYTE *)(this + 920) ) {                       // only for proxy/remote-replicated ships
  v2 = *(_DWORD *)(this + 1400);  v3 = *(float *)(this + 180);   // cfg, maxHP
  v4 = *(float *)(this + 208);    v5 = *(_DWORD *)(this + 216);
  v6 = *(float *)(v2 + 1376) * v3;                    // band 0 threshold = cfg+0x560 * maxHP
  if (v6 < v4) { v6 = *(float *)(v2 + 1372) * v3;     // band 1 threshold = cfg+0x55C * maxHP
     if (v6 < v4) { v6 = -1.0; *(this+216) = 0; } else { *(this+216) = 1; } }
  else *(this + 216) = 2;
  *(float *)(this + 212) = v6;
  if ( v5 != 3 && *(_DWORD *)(this + 216) > v5 ) {     // band increased
    sub_1135B40(756, 0);                              // sound/id 756
    v7 = sub_1082810(); v7[3] = 46;                   // event type 46
    sub_1A88BA0(*(_DWORD *)(this + 164) + 200);
    sub_64A020(v7, *(_DWORD *)(this + 164));
  }
}
```

`+0xD8` (216) = band index 0/1/2, `+0xD4` (212) = the threshold float, monotonic (only fires on
increase, latched to 3). Band 0 = intact, 1 = damaged, 2 = critical, by name-of-position only —
the semantic labels are inference.

---

## 2. The damage writer — `sub_1220C30` (proven)

27 functions call vtable slot `0x12C`; only **two** also use the HP getter `0x1B4`.

```c
// 0x1220C30  size=1692 — GcLShip damage application
// (this: ship, a2: damage (float bits in the low dword of the __int64), a3: instigator, a5: flags ptr, a6: flags ptr)
if ( !*(_BYTE *)LODWORD(a5) ) {
  if ( (*(_BYTE *)(this + 88) & 1) != 0 ) v9 = 0; else v9 = 1.0;   // +0x58 flags; &1 => INVULN
  *(float *)&a2 = v9 * *(float *)&a2;                              // damage *= 0 or 1
}
...
if ( *v18 ) {                                    // per-hit "apply weapon multiplier" flag
  v19 = (_DWORD *)*(this + 24);                  // +0x60 : weapon/ammo object
  if ( v19 ) { v20 = sub_10D79F0(v19); if (v20) *(float *)&a2 = *(float *)(v20 + 12) * *(float *)&a2; }
}
if ( ((1 << (HIWORD((*off_28EA5CC)[16]) & 0x1F)) & *(_DWORD *)(*(this + 16) + 4 * (HIWORD((*off_28EA5CC)[16]) >> 5))) != 0
     || *((_BYTE *)this + 926) )
  LODWORD(a2) = 0;                               // global bitmask/flag suppresses damage entirely
if ( !*((_BYTE *)this + 922) ) { if (!*((_BYTE *)this + 920)) goto LABEL_33; LODWORD(a2) = 0; }
...
LABEL_40:
  if ( *(float *)&a2 > 0.0 ) {
    v32 = *this;
    v50 = ((double (__thiscall *)(int *))*(_DWORD *)(*this + 436))(this) - *(float *)&a2;   // HP - dmg
    (*(void (__thiscall **)(int *, _DWORD))(v32 + 300))(this, LODWORD(v50));                // SetHP
    ...
  }
  if ( *((_BYTE *)this + 920) ) {
    a5 = getHP(this); v37 = getMaxHP(this);                       // slots 0x1B4 / 0x1B8
    if ( *(float *)(*(this + 350) + 1360) > a5 / v37 ) {           // cfg+0x550 > hp/max
      v38 = sub_1082810(); *(_DWORD *)(v38 + 12) = 44;             // event type 44
      sub_64A020((void *)v38, *(this + 41));
      sub_1135B40(774, 0);
      sub_12086D0((int)this, 1);                                   // <-- low-health action
    }
    if ( *(_BYTE *)(*(this + 348) + 1061) )
      *((float *)this + 516) = *(float *)&a2 + *((float *)this + 516);   // +0x810 damage accumulator
    ...
  }
  ...
  if ( sub_56B270((_DWORD *)dword_2ABE4D4, 10) ) { ... hull-ratio bar sync ... }
```

### 2b. The second writer — `sub_18DF190` (proven) — percentage transfer, not raw damage

```c
// 0x18DF190  size=507
*(float *)&v22 = getHP(v13) / getMaxHP(v14_same) * 100.0;      // target HP as percent
v15 = *(float *)&v22 - a1[14].m128_f32[0];                     // a1[14].f32[0] = this+0xE0
if (v15 > 0.0) { if (v15 >= 100.0) v15 = 100.0; } else v15 = 0.0;
v18 = GetMaxHP(v14) * (v15 * 0.0099999998);                    // = maxHP * pct/100
(*(void (__thiscall **)(int, _DWORD))(v20 + 300))(v14, v18);   // SetHP(target, value)
sub_1201110((int)&a1[60], (int)v21);
a1[66] = _mm_sub_ps(v21[1], *sub_413460(...));
sub_18C4350((int)a1, (int)v23);
++a1[13].m128_i32[3];
return sub_A014A0(a1, dword_4E200C8, 0);
```

This sets a hull to `maxHP × pct/100` from another hull's percentage. It is a *copy/transfer*, not a
volley. It does not use `+0xD0` directly and does not fire the ship damage events (`4DEAD5C` / `4DEADE0`)
— it fires `dword_4E200C8` on its own object.

### 2c. Damage-source classes — what was actually checked

* `ShipDamageEvent` ctor `0x1213A90` and ctor-region file `12139A0.c` were opened: `0x12139A0` is a
  **destructor** (`off_26A2EF8` vtable install, `sub_64D820` tail), not a ctor with damage fields. No
  file exists at `1213A90.c`.
* `0x187A940` (in the `VolleyDamage` ctor neighbourhood) is a **deserialiser**: it reads five dwords from
  a stream into `this+4..+20` and two 1-bit flags into `this+32`. So `VolleyDamage` is a 0x28-byte
  *message* whose payload is 5 ints + 2 bits — consistent with the earlier "integer-only" finding. It
  carries no float damage value, so **volley damage amounts are not carried on the wire as raw floats**;
  they must be recomputed or indexed on the receiving side.
* `NPCVolleyDamage` (id 4037842581, 0x174) and `ActionShipDamage` (id 752690366, 0x34) were **not**
  opened — no VA was resolved for them in this session (see UNPROVEN).

---

## 3. The formula, as far as the code proves it

Let `HP` = `[ship+0xD0]`, `HPmax` = `[ship+0xB4]`.

**Apply-damage path (`GcLShip`, 0x1220C30):**

```
dmg = incoming_damage
if (ship[0x58] & 1)                 dmg *= 0            // invulnerable
dmg *= weaponMultiplier(ship[0x60] -> sub_10D79F0(...) + 0xC)   // only if caller set the flag byte
if (global bitmask hit || ship[0x926]) dmg = 0
if (ship[0x922] == 0 && ship[0x920] == 1) dmg = 0      // proxy suppression
if (dmg > 0)
    SetHP(HP - dmg)                                    // 0x1B4 getter, 0x12C setter
```

**Setter path (0x1225A10):**

```
requested = HP - dmg
if (HP > requested) {                       // decrease only
    if (ship[0x160] & 1)  return            // invuln reject
}
if (ship[0x160] & 8 && requested < 1.0) requested = 1.0
floor = 11F7070(ship)                       // floorFrac * HPmax + 1.0   (or 1.0, or none)
if (floor valid && requested < floor) requested = floor
HP = requested
if (requested <= HPmax * lowHealthFrac) fire(event = 4DEAD5C if requested > 0 else 4DEADE0)
band  = (HP > cfg[0x560]*HPmax) ? 2 : (HP > cfg[0x55C]*HPmax) ? 1 : 0
if (band increased) fire(event type 46, sound 756)
if (ship[1392] && ship[0x920]) ship[1392]+0x32C = clamp01(HP / HPmax)
```

So the **net hull delta equals `incoming_damage × (0|1) × weaponMultiplier`, clamped by the floor.**
There is **no** distance falloff, no hit-zone scaling, no ammo factor and no randomisation anywhere in
`GcLShip`. If those exist they live in the caller that supplies `incoming_damage`.

### 3a. Cross-check against the observed deltas

| hull  | observed Δ    | reproduced? |
|-------|---------------|-------------|
| 52000 | −40           | plausible: `40 × 1.0` (integer base, unity multiplier) |
| 52000 | −253.282      | **not reproducible** without the caller's `incoming_damage` |
| 900   | −133.201      | **not reproducible** |
| 900   | −200.000      | **not reproducible from GcLShip alone**; the clean value is consistent with either (a) `incoming = 200.0, m = 1.0`, or (b) a clamp landing on `floorFrac × 900 + 1`. Neither is proven |
| 350   | −106.561      | **not reproducible** |

**Honest result: the deltas cannot be produced by the code found.** `GcLShip` only *clamps and applies*
a damage number it is handed; the number itself is computed elsewhere. The missing link is precisely:
**who calls `sub_1220C30` / vtable slot `0x12C` with the base damage argument**, i.e. the volley →
`NPCVolleyDamage` → `ActionShipDamage` → `GcLShip` dispatch. It was not located (the 349 vtable-load
sites could not be resolved to functions in this IDA session).

Note also that `−133.201`, `−106.561` and `−253.282` are all non-round, which rules out an integer-only
volley payload (consistent with 2c: the wire message carries ints, the floats are reconstructed).

---

## 4. Sink sequence (P4) — what the code shows

### 4.1 Who *fires* the two ship events

`xrefs_to 0x4DEAD5C` → 6 data refs, all accounted for:

| site | role |
|---|---|
| `0x11F2181` (in `sub_11F20D0`) | `dword_4DEAD5C = sub_9F17B0();` — **initialisation** (slot allocator, .bss at rest = 0) |
| `0x11F370B`, `0x11F432F` (in `sub_11F20D0`) | `sub_9F1610(node, 0, v131, dword_4DEAD5C, dword_4DEAD5C, v105)` — **state-machine edge registration** (see 4.3) |
| `0x120487B` (in `sub_12046C0`) | `if (a5[2] == 2) return sub_A014A0(v20->m128_i32[3], dword_4DEAD5C, 0);` |
| `0x1225C28` (in `sub_1225A10`) | fires when `newHP <= maxHP*lowFrac` **and** `newHP > 0` |
| `0x1228278` (in `sub_1228260`) | fires when `getter() <= 0.0` |

`xrefs_to 0x4DEADE0` → 7 refs, same shape: init at `0x11F2376`, edges at `0x11F3750/0x11F37B6`, and
fires at `0x120536E`, `0x12251E5`, `0x1225BEA` (the `newHP <= 0` branch of the setter) and `0x122E1CF`.

```c
// 0x1228260  size=50
void __thiscall sub_1228260(_DWORD *this, int a2) {
  void *v2 = (void *)*(this + 3);
  if ( ((double (__thiscall *)(void *))*(_DWORD *)(*(_DWORD *)v2 + 436))(v2) <= 0.0 )   // slot 0x1B4
    sub_A014A0(v2, dword_4DEAD5C, 0);
  sub_1220B60((int)v2);
}
```

```c
// 0x12046C0  size=474  (abridged; "bad sp" warning present, treat with caution)
...
if ( *(_DWORD *)(result + 8) == 2 )
  return sub_A014A0((void *)v20->m128_i32[3], dword_4DEAD5C, 0);
```

**Contradiction, stated plainly:** the setter fires `4DEAD5C` only for `HP > 0` (critical-but-alive) and
`4DEADE0` for `HP <= 0` (destroyed), while `sub_1228260` fires `4DEAD5C` for `HP <= 0`. Either
`sub_1228260`'s `*(this+3)` object is not a `GcLShip` (so slot 0x1B4 is a different getter there), or one
of the two sites is dead code. **Not resolved.**

### 4.2 The two thresholds are the sink preconditions

* `lowHealthFrac` ← `*(sub_163FD20(owner) + 88)`  (per-owner data block, `this+1092`)
* band thresholds ← `ship[1400]+0x560` and `ship[1400]+0x55C`
* low-health action ← `ship[1400]+0x550`

When `hp/max < ship[1400]+0x550` **and** `ship[0x920]` is set, `sub_1220C30` posts event **type 44** and
calls `sub_12086D0(this, 1)` — the only "onset of a non-terminal state" call on the damage path.

### 4.3 The events are state-machine edges, not direct callbacks

`0x11F20D0` (11 227 bytes) is the registration/initialisation pass. It builds a table of nodes with
`sub_9FDF50(meshFactory, 0, parent)` and then wires every event with

```c
// 0x11F20D0, representative lines
dword_4DEAD5C = sub_9F17B0();
sub_9F1610(dword_4DEB268, 0, (int)v131, dword_4DEAD5C, dword_4DEAD5C, (int)v105);   // 5-arg edge
sub_9F1610(dword_4DEB298, 0, (int)v131, dword_4DEADE0, dword_4DEADE0, (int)v111);   // 5-arg edge
sub_9F1540(off_28E8424, 0, (int)v47,  dword_4DEAD5C, dword_4DEAD5C);                // 4-arg edge
```

i.e. `(fromNode, 0, eventId, eventId, toNode)` / `(desc, 0, fromNode, eventId, eventId)`. There is **no**
function-pointer receiver for `4DEAD5C` in the image — the "receiver" is the **state-machine target
node** `v105` (for `4DEAD5C`) / `v111` (for `4DEADE0`). So the sink *sequence* is a state transition, not
a handler function.

**What is proven:** the events are edges in a node graph; `sub_A014A0(obj, eventId, 0)` dispatches them.
**What is not proven:** which node `v105` is, what that node's state does (animation, timer, despawn), and
therefore the actual sink ordering. No animation names, state names or despawn timers were resolved.

---

## 5. Explicit UNPROVEN list

1. **The caller of `sub_1220C30` / any `[reg+0x12C]` call site.** The 349 `mov reg,[reg+12Ch]` hits could
   not be mapped to functions (no function defs in this IDA session). This is the single missing link for
   the whole exercise.
2. **Base damage values.** `40 / 200 / 253.282 / 133.201 / 106.561` cannot be derived from `GcLShip`.
   `GcLShip` is a pure apply/clamp. Distance falloff, hit zone and ammo — if they exist — are upstream.
3. **Numeric `floorFrac` values** at `ship[1400]+0x55C` / `+0x560` / `+0x550`, and `owner+88`. Not read
   (they are runtime data, not code).
4. **Semantics of the `+0x58 & 1` invuln bit vs `+0x160 & 1`** — the setter also honours `+0x352 & 8`
   (floor-at-1.0) and `+0x352 & 1` (reject). Which of `+0x58` / `+0x160` is the "god mode" vs the
   "network ghost" flag is not established.
5. **`NPCVolleyDamage` (id 4037842581, 0x174) and `ActionShipDamage` (id 752690366, 0x34)** were not
   opened — no VA resolved for either in this session. `ShipDamageEvent` ctor `0x1213A90` has no file in
   the tree and `0x12139A0` turned out to be a destructor, so the ctor's field layout remains unknown.
6. **The `4DEAD5C` vs `4DEADE0` contradiction** between `sub_1225A10` and `sub_1228260` (§4.1).
7. **Identity of state nodes `v105` and `v111`**, and hence the actual sink animation / despawn timer.
8. **Whether `sub_18DF190` ever targets a player ship** — it reads `a1[14].m128_f32[0]` (`this+0xE0`) as a
   percentage baseline and rewrites a *different* hull to that percentage. Its purpose is unverified; it
   is documented here only because it is the second (and only other) writer through slot `0x12C` that
   also uses slot `0x1B4`.
9. `sub_12086D0(this, 1)`, `sub_1135B40(774,0)`, `sub_1135B40(756,0)`, `sub_1A88BA0` are named only by
   VA; their behaviour was not decompiled.

---

## 6. Suggested next static steps (cheap, high yield)

1. Re-open the IDB with full auto-analysis (the current session's missing function table is the blocker),
   then re-run the `+300))(` slot-grep **inside IDA** and xref `sub_1220C30` upward. That gives the
   volley → hull path in one hop.
2. Resolve `NPCVolleyDamage` / `ActionShipDamage` ctor VAs from `ops/evidence/class-info-map.tsv` and
   decompile them; the volley payload is 5 ints + 2 bits, so the base damage is almost certainly an
   index/ID looked up in a table — find that table.
3. Read `ship[1400]` + `0x550/0x55C/0x560` at runtime for a known hull to close UNPROVEN #3 and re-test
   the `−200.000` hypothesis numerically.
