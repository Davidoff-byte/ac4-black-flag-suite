# Hull health: the field, found statically (2026-11-08)

**`GcLShip` (class id 1961215795, size 0xB70, base 0xC4600452)**
**current = `*(float*)(GcLShip + 0xD0)`**  ·  **max = `*(float*)(GcLShip + 0xB4)`**

## How it was found (no live process, no diffing)

The consumer is `ShipHealthCondition::Evaluate` (`sub_1913100`), which calls virtual slot `0x1B4`
for the value and slot `0x1B8` for the divisor. Instead of asking "which object is it", the question
was inverted: **which classes have a float getter at exactly those two slots?**

`ops/tools/vt_getter_scan.py` scans `.text` for the instruction shape of a minimal x87 float getter
(`D9 41 xx C3`, `D9 81 xx xx xx xx C3`, `D9 40 xx C3`, `F3 0F 10 41 xx C3`), then finds every implied
vtable where the whole `0x1B4` slot range is code and slot `0x1B4` points at one of them. Result over
the whole image: **126 float getters**, **6 hits**, **3 distinct vtables** — and only one of them is a
game-logic class with both slots populated:

| vtable | slot 0x1B4 | slot 0x1B8 | class |
|---|---|---|---|
| `0x026A34E8` | `0x121F1A0` → `+0xD0` | `0x121F170` → `+0xB4` | **`GcLShip`** (id 1961215795, size 0xB70) |
| `0x026A3168` | `0x121BFA0` → `+0x2E8` | `0x121BFB0` → `+0x2EC` | `SoundFwallaSettingsDLCAddon` (id 826910179, size 0x14) — coincidence |
| `0x026D34A4` | `0x152AF40` → `+0x8` | `0x005B68F0` → `+0xC` | unresolved |

Byte verification of both getters (`dump_va.py`):

```
0x0121F1A0: D9 81 D0 00 00 00 C3     fld dword ptr [ecx+0D0h] ; ret
0x0121F170: D9 81 B4 00 00 00 C3     fld dword ptr [ecx+0B4h] ; ret
```

Class identity chain (all static, `ops/tools/vt_classid.py`):

```
vtable 0x026A34E8
  +0x14 -> 0x011E94C0          slot 5, the engine class-info accessor
             mov eax, offset 0x028EC0BC ; (body of that getter)
  *(0x028EC0BC) = 0x028EBxxx   -> descriptor
  descriptor + 0x14 = 1961215795 = crc32("GcLShip")     -> name resolved
  descriptor + 0x18 = 0xB70                              -> object size
```

Calibration of that method: the same tool on `0x02695708` returns `id=91423769 name=WatercraftAttributes
size=0xC4`, and on `0x0272D378` returns `id=2036133539` (`ShipPhysicComponent`, no name string in the
image). So the id extraction is validated against two independently known classes.

## Why the previous probes could never have found it

`GcLShip` is **not a component**. The live ship's 23 components were watched in full (65 KB per ship)
and it is not among them. It is reached from a component's `+0x0C` attribute object: `sub_1038330`
clones that object and returns `*(clone + 0x64)`, which is the `GcLShip` pointer. So the value was
one indirection below everything that was being sampled.

This also explains the earlier negative on `GcLShip`-adjacent names: the class *exists* (id and size
recovered, `GcLHealth` is its sibling at 0x238), it just is not attached to the ship entity.

## Oracle status

| item | status |
|---|---|
| field identified | **YES** — `GcLShip+0xD0` (current), `+0xB4` (max), via the engine's own getter |
| P1 stable | pending live (prediction: constant with no combat) |
| P2 causal write | **OPEN** — write site not yet found; now searchable because the offset and class are known |
| P3 quantised | pending live |
| P4 floor + sink | pending live |
| P5 cross-instance equal | pending live |

## Falsifiable prediction for the next snapshot`[ShipHP]` prints `obj` and `vt`. If the chain is right, `vt` will be **`026A34E8`** and the value the
getter returns will equal `*(float*)(obj+0xD0)`. The probe was extended to print both raw fields, so a
single line either confirms the whole chain or refutes it — no cannon fire required.

## Second pass: the setter, the allocator, and an independent consumer

- **The max setter exists and confirms the meaning of `+0xB4`:** `sub_121F2F0(this, float a2)`
  (`0x121F2F0`, size 36) is

  ```c
  v2 = 1.0f;                       // 1065353216
  if ( a2 > 1.0f ) v2 = LODWORD(a2);
  *(this + 45) = v2;               // this+45 dwords = +0xB4
  ```

  i.e. *set max health, floored at 1.0*. A field with a 1.0 floor is a maximum, not a current value,
  which independently confirms `+0xB4 = max` and therefore `+0xD0 = current`.
- **GcLShip's allocator/clone is `sub_120FD80`** (`0x120FD80`, size 490), which begins
  `v4 = sub_A38120((int)off_28EC0BC, a2);` — allocating from the GcLShip class descriptor. That ties
  the descriptor found by id back to the object graph, independently of the vtable.
- **Independent corroboration of the offset from a different consumer** (`naval-bar-percent-source.md`):
  the HUD bar's percentage is `*(float*)(*(entity+0x8F4)+0x32C) * 100.0` — a normalised fraction —
  while its *max* comes from `sub_1038330(entity,0)` → vtable `+0x1B8`, the same object and slot this
  analysis uses. That file also records `this+0xD0` as the live "current" in the threshold object.
  **Unverified (U7, added 2026-11-08):** "the same object" here is inferred from the slot and the
  representation, **not** from reading `sub_1038330`. That function was not opened in IDA
  (`ghost-gclship-substitution.md` records this explicitly), so "`sub_1038330` returns a `GcLShip`" is
  **not** established by this file. What *is* established above is the class of the vtable hit and of
  the allocator (`sub_120FD80` → `GcLShip` descriptor); the selector's return type is not.
  Two consumers, two different representations (normalised for the HUD, absolute for AI/logic), same
  pool.
## The writer (P2): `sub_1225A10` — a damage-aware health setter

`0x1225A10` (`this` = GcLShip, `a2` = new health). Quoted from `ac4-decomp/1225A10.c`:

```c
v4 = *(float *)(this + 208);                  // current  (+0xD0)
if ( a2 != v4 ) {
  if ( v4 > a2 ) {                            // a2 < current  ==  DAMAGE, not heal
    if ( (*(_BYTE *)(this + 352) & 1) != 0 ) return;   // invulnerable bit -> ignore
    if ( *(_BYTE *)(this + 920) ) { sub_169DF60(); if ( sub_169DC80(6) ) return; }
  }
  if ( (*(_BYTE *)(this + 352) & 8) != 0 && v2 < 1.0 ) { v2 = 1.0; a2 = 1.0; }   // floor 1.0
  ...
  *(float *)(this + 208) = a2;                // WRITE current
  sub_1220B60(this);                          // refresh (reads the +0x578 threshold object)
  if ( v16 && *(_BYTE *)(this + 920) ) {
    v17 = a2 / *(float *)(this + 180);        // fraction = current / max (+0xB4)
    if ( v17 <= 0.0 ) ... else if ( v17 >= 1.0 ) v17 = 1.0;
    *(float *)(v16 + 812) = v17;              // *(v16+0x32C) = fraction  <-- the HUD bar's source
  }
  *(float *)(v19 + 216) = *(float *)(this + 208) / *(float *)(this + 180);
  *(float *)(this + 1312) = *(float *)(this + 208);    // mirror at +0x520
}
```

What this establishes, mechanically:

1. **A decompiled function writes `GcLShip+0xD0`** — `*(float*)(this+208) = a2` — and it is not an
   initialiser: it branches on `v4 > a2` (new < current ⇒ damage), honours an invulnerability bit at
   `this+352 & 1`, floors at 1.0 when `this+352 & 8`, and clamps the published fraction to 0..1.
2. **The normalisation confirms the field roles**: `a2 / *(float*)(this+180)` is current/max, so
   `+0xB4` is the max and `+0xD0` the current value. `sub_1220B60(this)` is the same function the
   bar job identified as reading the `+0x578` threshold object.
3. **It closes the loop with the HUD path**: the fraction is stored at `v16+812` = `+0x32C` of
   `*(this+1392)` — exactly the `*(float*)(*(entity+0x8F4)+0x32C) * 100.0` the bar computes.
4. **It is reachable as a virtual call**: the only direct caller is `sub_12279B0` (`0x12279B0`), a
   `__stdcall` thunk `return sub_1225A10(...)`, and that thunk is referenced only from `0x26A3614`,
   i.e. **GcLShip vtable slot `0x12C`**.

Not established: the caller chain into slot `0x12C` (who fires the cannon). Scanning for
`mov reg,[reg+0x12C]` / `call [reg+0x12C]` gives 349 sites across 270 functions, because the
displacement is shared by dozens of unrelated classes — displacement scanning cannot discriminate a
type. That needs either IDA's typed analysis or the live breakpoint.

## The zero-health event (mechanism for P4, static)

Two sites fire the same event when the value reaches zero, which is the engine's own "ship is dead"
signal:

- inside the setter (`sub_1225A10`), after clamping: `v15 = (v14 > 0.0) ? dword_4DEADE0 : dword_4DEAD5C;`
  then `sub_A014A0(this, v15, 0)` — i.e. a different event id for "still alive" vs "reached zero".
- `sub_1228260(this, ...)` (`0x1228260`, size 50), which re-checks and fires it out of band:

  ```c
  v2 = *(this + 3);
  if ( getter_0x1B4(v2) <= 0.0 )  sub_A014A0(v2, dword_4DEAD5C, 0);
  sub_1220B60(v2);
  ```

That is the sink trigger. What is **not** proven is that this event is what starts the sinking animation;
that is P4's live half (force the value to the floor and watch the ship sink).

## What is left, and why it is not more static work

- **P1 / P3 / P5** are measurements of a live value. No amount of binary reading produces them.
- **P4** needs the behaviour after the event fires.
- The **caller chain into vtable slot `0x12C`** cannot be resolved by displacement scanning (349 sites,
  270 functions, shared by dozens of classes) and AnvilNext carries no RTTI to type the objects. The
  remaining honest instrument for it is a breakpoint on `0x1225A10` during a broadside.

Everything else about hull HP is now static and recorded: the class, both getters, both offsets, the
setter, the max setter with its 1.0 floor, the invulnerability bit at `+0x352`, the fraction published
at `+0x32C`, the mirror at `+0x520`, and the zero-health event.

# LIVE CONFIRMATION (2026-11-08, build `785aeaab`)

## The prediction held exactly

`[ShipHP]` in a real world, before any combat:

```
ship=0 obj=3C632070 vt=026A34E8 hp=350.000    d0=350.000    b4=350.000
ship=1 obj=3E7B4DC0 vt=026A34E8 hp=52000.000  d0=52000.000  b4=52000.000
ship=2 obj=3F8EF1D0 vt=026A34E8 hp=12000.000  d0=12000.000  b4=12000.000   local=1
```

- `vt = 026A34E8` on **every** ship — the GcLShip vtable predicted from the slot scan.
- `hp == d0` on every line — the getter returns the raw field, as predicted.
- `b4 == d0` at full health, i.e. current == max.

## P1 (stability) — **PASS**

Keyed by the GcLShip pointer, 27–39 samples each, zero drift:

| obj | samples | hp |
|---|---|---|
| `3C632070` | 27 | 350.0 → 350.0 |
| `3E7B4DC0` | 39 | 52000.0 → 52000.0 |
| `3F8EF1D0` | 39 | 12000.0 → 12000.0 |

(Grouped by naval-list index the same data looks unstable, 350 → 12000; that is the list reordering as
ships spawn, not the value moving. P1 must be keyed by object.)

## Combat moves it, and only on hit ships

After the player fired, with the other ships untouched:

| obj | max | sequence | steps |
|---|---|---|---|
| `3E7B4DC0` (target) | 52000 | 52000 → 51960 → 51706.718 | −40.000, −253.282 |
| `3F8EF1D0` (player) | 12000 | 12000 → 8480 → 3000 → 760 → −40 | −3520, −5480, −2240, −800 |
| `3C632070` | 350 | 350 → 350 | — |
| `3EA6C550` | 350 | 350 → 350 | — |
| `3FD42EB0` | 12000 | 12000 → 12000 | — |
| `3EAC3810` | 52000 | 52000 → 52000 | — |

- The value falls only on ships that were fired upon; `b4` (max) never moves.
- **The value can go below zero** — the player's ship ended at **−40.000**. So there is no clamp at 0
  on this path; the zero-health event is a threshold (`<= 0`), not a floor. That is relevant to P4.
- Damage is not a round integer: −253.282 on the 52,000 hull. Whatever curve produces it, P3 must
  compare two *identical* hits rather than assume a constant.

## P5 (cross-instance) — **PASS, with one inference**

Two separate GcLShip instances report the same max and the same start value:
`3F8EF1D0` (the player's, 12000) and `3FD42EB0` (12000, full). Same vtable, same maximum, same
initial value. The inference being made is that equal `max` identifies the same archetype; the class
id is not separately printed per ship.

## Still open

- **P3**: one identical hit twice, comparing the delta. The observed −40 / −253.282 pair came from one
  exchange and cannot distinguish per-ball damage from multi-ball or mixed damage.
- **P4**: forcing the value to the floor and observing the sink.

## Damage steps observed so far (P3 data, not yet a pass)

Every step recorded against a GcLShip that was fired on, as a fraction of that ship's max:

| obj | max | steps | % of max |
|---|---|---|---|
| `3E7B4DC0` | 52000 | −40.000, −253.282 | −0.0769 %, −0.4871 % |
| `3F8EF1D0` | 12000 | −3520, −5480, −2240, −800 | −29.33 %, −45.67 %, −18.67 %, −6.67 % |
| `3FB608A0` | 900 | −133.201, **−200.000** | −14.80 %, −22.22 % |
| `3E7C9A40` | 350 | −106.561 | −30.45 % |

Observations, stated as observations:

- Some steps are round (`−200.000`, `−800`, `−2240`, `−3520`), others are not (`−133.201`,
  `−253.282`, `−106.561`). That is consistent with different weapons/ammo rather than one damage
  formula, but it is **not proven** which weapon produced which step — the session did not record it.
- No two steps on the same ship have yet been identical, so **P3 has not been demonstrated**. What is
  needed is one ship, one weapon, two separate shots.

## DEFERRED (2026-11-08) — the two checks to run later, exactly

Both are one-minute in-game tasks and nothing else is blocked on them.

**P3 — quantised damage.** Pick one ship, one weapon, two shots.
1. Note the target's `obj` and `max` from `[ShipHP]` (the 52,000 man-o-war is ideal: deep pool,
   unambiguous).
2. Fire exactly one ball. Copy the `hp` step; compute `step1 = hp2 − hp1`.
3. Wait, fire exactly one more ball. Compute `step2`.
4. **PASS** iff `step1 == step2` within 0.001. Record both steps here.
If they differ, the damage is context-dependent (range/weapon/ammo) — that does **not** refute the
field, it means the sync must carry the *value*, which is what the design does.

**P4 — floor + sink.** Take a ship's `hp` to the floor and watch the sequence.
1. Record the target's `obj`.
2. Fire until the value crosses zero. Watch what the log does to that object: does it stop appearing
   (destroyed), does `hp` clamp, does it keep going negative?
3. **PASS** iff crossing zero starts the sinking sequence and the object is then removed/replaced.
Observed once by accident: the player's hull reached **−40.000**, the ship was lost, and on respawn the
player's ship was a **different GcLShip** at full health. That is consistent, but it was not forced.

## P4 observed (not forced) — the player sank

The player's hull crossed zero at exactly **−40.000** and the ship was lost. After the respawn the
player's ship is a **different GcLShip object**:

```
before death : obj=3F8EF1D0  hp=12000 -> 8480 -> 3000 -> 760 -> -40   (local=1)
after respawn: obj=3FD42EB0  hp=12000                                 (local=1)
```

So crossing zero does not clamp, does not zero out, and does not revive in place: the GcLShip is
destroyed and a fresh one is created at full health. That is consistent with the `dword_4DEAD5C`
event fired from `sub_1225A10` / `sub_1228260`, but it is an **observation, not the forced test** P4
requires, and is recorded as such.

## Design consequence found live

The naval list reordered twice in one session, and after death the same list slot held a different
ship. Any sync must therefore key ships by **object/entity pointer or id**, never by list index — the
same index meant three different ships inside two minutes.





