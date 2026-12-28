# Ship tuning — the per-ship field surface, static answers

Date: 2026-11-21. Static IDA only. No build, no game run, no source edited.

```
BINARY : AC4BFSP.exe.i64 (imagebase 0x400000), session 20c26d0f, opened read-only from
         ref/ida/AC4BFSP.exe.i64 (report path D:\AC4-RE\ida\AC4BFSP.exe.i64).
METHOD : decompile of sub_163FD20, 0x1225A10, 0x1220B60, sub_10A9E80, sub_5200C0, sub_193D8F0,
         sub_408D70, sub_12080A0, sub_12122D0; descriptor-table byte dumps at 0x028BD6F0 (WatercraftAttributes),
         0x0298B750 (ShipAIDetectionSettings), 0x0298B5A8 (ShipAIDetection); class-info reads at
         0x028C14F8, 0x02990A78, 0x02990A18; xrefs_to on all three class-infos; find_bytes pattern sweeps (§[NOT FOUND]).
COVERED : AC4BFSP.exe only. AC4BFMP.exe NOT opened — every absence claim below is a claim about the SP binary.
NAMES   : class and property names resolved by `ops/tools/known.py` against the AC4Tweaker 820k dictionary
         (crc32 -> name). The 13 ShipAIDetection property names and both ShipAIDetectionSettings names are
         dictionary hits, not interpretations. The one name used before this note (`WatercraftAttributes`)
         is a class-info name pointer.
DEFINED : no define_func, rename or patch was issued this session. Nothing was created, so nothing needed deleting.
```

---

## Q1 — the three values: 120°, 350 m, 30 s

They are **three float fields of one plain-data class, `ShipAIDetection`**, which is embedded **twice**
inside `ShipAIDetectionSettings` (a `Day` block and a `HighSecurityZone` block). They are *not* on
`GcLShip` and not on an AI/perception component; `GcLShip` holds a pointer to the settings object.

### 1a. The container, proved from the class-info and its descriptor table

`py -3.14 ops/tools/cidump.py ShipAIDetectionSettings --scan`:

```
== ShipAIDetectionSettings  classinfo 0x02990A78  size 0x78  ndesc 2  base ManagedObject  marker OK
```

Descriptor table (`classinfo+0x00` = `0x0298B750`) read with `get_bytes`, 2 × 0x20 bytes:

```
0298B750: 01000002 706FEDDD 7FC03B41 00130000 00200000 00000000 00000000 00000000
0298B770: 01000002 4E354F67 7FC03B41 00130000 01000000 00000000 00000000 00000000
```

Decoded with the layout already used in `battle-objective-state-2026-11-21.md` §1 (`off = dword@+0x10 >> 18`):

| name crc | name (dictionary) | type crc | type (dictionary) | offset |
|---|---|---|---|---|
| `0xDDED6F70` | **`Day`** | `0x413BC07F` | **`ShipAIDetection`** | **+0x8** |
| `0x674F354E` | **`HighSecurityZone`** | `0x413BC07F` | **`ShipAIDetection`** | **+0x40** |

`0x40 + 0x38 = 0x78` = the class size, so the object is exactly two 0x38-byte `ShipAIDetection` blocks:
**Day = settings+0x8, HighSecurityZone = settings+0x40**.

### 1b. `ShipAIDetection` — all 13 fields, names from the dictionary

`cidump.py ShipAIDetection --scan` → `classinfo 0x02990A18  size 0x38  ndesc 13  base 0x2` (no base).
Descriptor table `0x0298B5A8`, 13 × 0x20 bytes dumped and decoded; every name crc resolved by
`py -3.14 ops/tools/known.py` (13/13 dictionary hits):

| off | property | type | Day abs (`+0x8+off`) | HSZ abs (`+0x40+off`) |
|---|---|---|---|---|
| `+0x4` | **`DetectionConeAngle`** | float (`0x0A0000`, no class id) | **`+0xC`** | `+0x44` |
| `+0x8` | **`DetectionConeRange`** | float | **`+0x10`** | `+0x48` |
| `+0xC` | `DetectionConeCloseProximityRange` | float | `+0x14` | `+0x4C` |
| `+0x10` | **`DetectionMaxTime`** | float | **`+0x18`** | `+0x50` |
| `+0x14` | `HostileEventDetectionRange` | float | `+0x1C` | `+0x54` |
| `+0x18` | `DetectionRangeInCombat` | float | `+0x20` | `+0x58` |
| `+0x1C` | `BrokenLOSTolerancyTime` | float | `+0x24` | `+0x5C` |
| `+0x20` | `DetectionRangeInAlerted` | float | `+0x28` | `+0x60` |
| `+0x24` | `TimeToForgetTarget` | float | `+0x2C` | `+0x64` |
| `+0x28` | `NPCvsNPCDetectionRange` | float | `+0x30` | `+0x68` |
| `+0x2C` | **`AggroTime`** | float | **`+0x34`** | `+0x6C` |
| `+0x30` | `AIvsAIMaxDistanceToPlayer` | float | `+0x38` | `+0x70` |
| `+0x34` | `OverrideAIvsAIMaxDistanceToPlayer` | type code `0x0` (not `0x0A0000`) → **`[UNPROVEN]`**, probably int/bool | `+0x3C` | `+0x74` |

The 12 leading fields all carry the same type code `0x0A0000` and no class id; the values read live are
floats (below), so `0x0A0000` = float. The 13th differs and is not claimed.

### 1c. The values, and what proves each one

| # | value | field | address form | proof |
|---|---|---|---|---|
| 1 | **120.0** | `ShipAIDetection::DetectionConeAngle` | `*(float*)(settings + 0x8 + 4)` = `*(float*)(settings+0xC)` | live, `ship-fields-live-2026-11-16.md:15` `[ShpF] ... cone=120.0 range=350.0 maxTime=30.0 aggro=30.0` read through this exact chain (`phase1.cpp:3902`: `ShipAIDetection: +0x4 DetectionConeAngle, +0x8 DetectionConeRange, +0x10 DetectionMaxTime, +0x2C AggroTime`) |
| 2 | **350.0** | `DetectionConeRange` | `*(float*)(settings+0x10)` | same line |
| 3 | **30.0** | `DetectionMaxTime` **and** `AggroTime` (both 30.0) | `*(float*)(settings+0x18)` and `*(float*)(settings+0x34)` | same line (`maxTime=30.0 aggro=30.0`) |

The value 120.0 in a field named `DetectionConeAngle` is consistent, but **units are `[UNPROVEN]`**: no
reader of block `+0x4` was located (§1d), so whether the field is degrees or radians, and whether the
test converts it to a cosine, is not established. Do not assume degrees in code.

**A second, unrelated 30 s exists and must not be conflated with #3.** The boarding-crippled arm timer
in the hull setter has a hard 30 000 ms base, quoted from `sub_408D70` (`0x00408D70`):

```
408dbc  v3 = *this;                                  // base = current world clock (2 dwords)
408dc2  result = __PAIR64__(*(this+1), v3) + (unsigned __int64)(((double)30000LL - (double)0LL) * a2);
```

with `a2 = *(float*)(params + 92)` (`params+0x5C`) at `0x1225C1C`. So the arm delay = 30 000 ms ×
`WatercraftAttributes+0x5C`. That is a *code constant*; the detection 30.0 is *data*. Both are real.

### 1d. What reads it — quoted

**The block selector, `sub_12080A0` (`0x012080A0`) — the getter that turns "settings" into "Day block or
HSZ block":**

```c
v1 = *(_DWORD **)(this + 332);            /* 0x12080a0  = GcLShip+0x14C OverriddenShipAIDectionSettings */
v2 = (int)v1[2] >> 31;                    /* the engine's weak-owner "is non-null" test */
if ( *(_BYTE *)(this + 943) )             /* 0x12080ac  = GcLShip+0x3AF IsUsingHighSecurityDetection */
{
  v3 = v2 & *v1;
  if ( v3 ) return v3 + 64;               /* 0x12080bd  override object + 0x40 = HighSecurityZone */
  else      return *(_DWORD *)(this + 328) + 64;   /* 0x12080c7  cached(+0x148) + 0x40 */
}
else
{
  v5 = *v1 & v2;
  if ( !v5 ) v5 = *(_DWORD *)(this + 328); /* 0x12080cf */
  return v5 + 8;                          /* 0x12080d5  + 0x8 = Day */
}
```

This one function proves three things at once: `+0x148` = cached settings pointer, `+0x14C` = override
pointer (resolved through the weak-owner test), `+0x3AF` = the HSZ switch, and that the block offsets are
`+0x8` (Day) / `+0x40` (HSZ) — i.e. the same numbers the descriptor table gives.

**A real consumer of the block, `sub_12122D0` (`0x012122D0`)** — same selection, then a *radius* compare:

```c
if ( !*(_BYTE *)(a1 + 920) )                              /* 0x12122ec  +0x398 IsPlayerShip */
{
  ... v8 = <Day block, or HSZ block exactly as sub_12080A0> ...
  v10 = *(float *)(v8 + 20);                              /* 0x121232d  block+0x14 = HostileEventDetectionRange */
  ...
  v15 = (dist vector)^2 ; v15.f32[0] = x*x + y*y + z*z;   /* 0x1212376..0x1212380 */
  if ( (float)(v10 * v10) > v15.f32[0]                    /* 0x12123aa  radius^2 > distance^2 */
       && (a3 == sub_105B470(*(int ***)(a1 + 1392)) || !a3) )
  { ... sub_A014A0((void *)a1, dword_4DEADD4, 0); }       /* 0x1212406  post the hostile event */
}
```

So the engine's own idiom is `field² > dist²` on this block, with the field read at a **fixed block
offset** — the shape a `DetectionConeRange` reader would have. The reader that compares **block `+0x8`**
(`DetectionConeRange`) and the one that consumes **block `+0x4`** (`DetectionConeAngle`) were not located:
`[UNPROVEN]`, closing check in §[NOT FOUND] (the value is *data*, not an immediate — see the sweeps).

---

## Q2 — the tuning surface for one ship

`WCA` = `WatercraftAttributes` (per-ship component, reached from `GcLShip+0x444`, §Q4).
`SADS` = `ShipAIDetectionSettings` (reached from `GcLShip+0x148` / `+0x14C`).
`SAID` = one `ShipAIDetection` block inside SADS (Day at `+0x8`, HSZ at `+0x40`).

| field | object + offset | type | current / initial | who writes it |
|---|---|---|---|---|
| `DetectionConeAngle` | `SAID+0x4` → `SADS+0xC` (Day) / `+0x44` (HSZ) | float | **120.0** (Day, live 2026-11-16) | **data load**, writer site `[UNPROVEN]` (`ActionSetShipDetection` 0x0270F918 / `ActionModifyShipDetection` 0x026A2AC0 are the named candidates, not opened) |
| `DetectionConeRange` | `SAID+0x8` → `SADS+0x10` / `+0x48` | float | **350.0** | same |
| `DetectionMaxTime` | `SAID+0x10` → `SADS+0x18` / `+0x50` | float | **30.0** | same |
| `AggroTime` | `SAID+0x2C` → `SADS+0x34` / `+0x6C` | float | **30.0** | same |
| `DetectionRangeInCombat` | `SAID+0x18` → `SADS+0x20` / `+0x58` | float | `[UNPROVEN]` value | same |
| `DetectionRangeInAlerted` | `SAID+0x20` → `SADS+0x28` / `+0x60` | float | `[UNPROVEN]` | same |
| `TimeToForgetTarget` / `BrokenLOSTolerancyTime` | `SAID+0x24` / `+0x1C` | float | `[UNPROVEN]` | same (the "flee/de-aggro" scalars on this struct) |
| `MaxHullHealth` | `GcLShip+0xB4` | float | 900.0 (boarding run, `900/900`) | data/ctor `[UNPROVEN]`; **read** by vtable slot `+440` = `0x0121F170` (`*(float*)(this+0xB4)`) |
| `HullHealth` | `GcLShip+0xD0` | float | 900.0 → 45 in the 5 % test | `sub_1225A10` (`0x1225c38 *(float*)(this+208) = a2`), plus the regen path (§Q3) |
| hull mirror | `GcLShip+0x520` (1312) | float | follows hull | **only** `sub_1225A10`: `0x1225d24 *(float*)(this+1312) = *(float*)(this+208)` |
| `HealthRegenerationStateThreshold` | `GcLShip+0xD4` | float | *derived* | recomputed by `sub_1220B60` on every hull write (§Q3) |
| `HealthState` (tier) | `GcLShip+0xD8` | enum | *derived* | `sub_1220B60`: `*(this+216) = tier` |
| `SailState` | `GcLShip+0xCC` | enum `SailState` | `0 (Up)` live | per-command; writer `[UNPROVEN]` |
| `CanFight` / `IsHunter` | `GcLShip+0x3B3` / `+0x3A1` | Bool | `[UNPROVEN]` | `[UNPROVEN]` — the only "will it engage" booleans on the reflected set |
| `FireCannonsRequestState` | `GcLShip+0xA8` | enum `NavalRequestState` | `[UNPROVEN]` | request/consume; not a tuning value |
| `TargetingLineSpreadRatio` | `GcLShip+0xC4` | float | `[UNPROVEN]` | `[UNPROVEN]` — the only aim-spread scalar on the reflected set |
| **cannon reload / fire interval** | — | — | — | **`[UNPROVEN]`** — not on `GcLShip`'s resolved descriptor set and not on `ShipAIDetection`; it is in a cannon/weapon component. Closing check: the `WatercraftCannonsAndSwivelsData` class (`SAID`-unrelated; `SADS`'s `CannonSwivelData` is at `WCA+0x84`, cls `WatercraftCannonsAndSwivelsData`, crc `0x557C9F64`) |
| **crew count** | — | — | — | **`[UNPROVEN]`** — not on the reflected `GcLShip` set; crew lives on the crew/boarding component (`GcLBoardingBattle` per `battle-objective-state-2026-11-21.md`) |

Type-code note for `WatercraftAttributes`: `cidump` resolved only 2 of its 17 descriptors
(`CannonSwivelData +0x84`, `SpawnerEntity +0x24`), so the remaining 15 names are unresolved. The two floats
this project actually uses are known by *reader*, not by name:

```
1225b88  v23 = *(float *)(v9 + 88);        ; WCA+0x58  -> boarding hull threshold fraction
1225c1c  sub_408D70(*(float *)(v9 + 92));  ; WCA+0x5C  -> arm-delay multiplier on 30 000 ms
```

`WCA+0x58` / `+0x5C` names are `[UNPROVEN]`; `+0x58` is proven to be the threshold *ratio* by
`01225B92 v23 = v11(this) * v23` (maxHull × ratio) in `boarding-threshold-2026-11-20.md` §2.

---

## Q3 — persistence per field: `stores` / `reverted by <fn>` / `[UNPROVEN]`

**Evidence that the detection block is read-only in the paths found.** Both functions found touching it
are pure getters: `sub_12080A0` returns `settings+8` or `settings+0x40`; `sub_12122D0` only *reads*
`block+0x14` and compares. No per-tick re-initialiser was found. But the sweep was **not** exhaustive
(see the families skipped, §[NOT FOUND]), so the verdict is scoped:

| field | verdict | reason |
|---|---|---|
| `SAID` float block (angle, range, maxTime, aggro, …) | **`stores`** — with a caveat | no writer found in the reader path; the object is plain data (`base ManagedObject`, 13 floats, no per-tick recompute). The caveat is the *unswept* writer families and the fact the live `ShipTuningWrite=1` writeback was never read back (`ship-fields-live-2026-11-16.md:80`: "Write paths untested") → **that specific writeback is `[UNPROVEN]`** |
| `GcLShip+0xB4` MaxHullHealth | **`[UNPROVEN]`** | writer not located; only the reader (slot `+440` = `0x0121F170`) is proven |
| `GcLShip+0xD0` HullHealth | **`reverted by`** the regen path `sub_1211EE0`; **and incomplete** | the engine's own writer is `sub_1225A10`, which *also* mirrors `+0x520` (`0x1225d24`) and calls `sub_1220B60` (`0x1225c47`). A raw `+0xD0` write leaves `+0x520` stale and the damage tier stale. Use `call 0x01225A10`. The regen function `sub_1211EE0` is a **carried project anchor, not re-verified in this session** — treat as `[UNPROVEN]` in *this* note |
| `GcLShip+0xD4` / `+0xD8` | **`reverted by sub_1220B60`** | quoted below: both are recomputed from `params`, not stored by the caller |
| `GcLShip+0xCC` SailState | **`[UNPROVEN]`** | writer not located; the field is a command/state enum, plausibly rewritten by the sail controller |
| `GcLShip+0x3B3 CanFight` / `+0x3A1 IsHunter` | **`[UNPROVEN]`** | no writer found |
| `WCA+0x58` / `+0x5C` | **`[UNPROVEN]`** | no writer swept; per-ship component, so raw writes *should* be per-ship (Q4) |

`sub_1220B60` (`0x01220B60`), the tier recompute, quoted (offsets from the boarding note, re-read here —
`this+212` = `+0xD4`, `this+216` = `+0xD8`):

```c
v3 = *(float *)(this + 180);                      /* maxHull  (+0xB4) */
v4 = *(float *)(this + 208);                      /* hull     (+0xD0) */
v6 = *(float *)(*(this + 1400) + 1376) * v3;      /* note: double indirection through +0x578 */
if (v6 < v4) { v6 = *(float *)(*(this + 1400) + 1372) * v3; tier = (v6 < v4) ? 0 : 1; } else tier = 2;
*(float *)(this + 212) = v6;  *(float *)(this + 216) = tier;
```

→ `+0xD4` and `+0xD8` are **outputs of the hull write**, never inputs: writing them raw is overwritten by
the next `sub_1225A10` call.

---

## Q4 — per-instance or per-archetype? **Both paths exist; the blocker is the fallback**

### 4a. `+0x444` (`WatercraftAttributes`) — per-entity component, with a **global default** fallback

`sub_1225A10` caches it at `01225b45..01225b63`:

```c
if ( !*(_DWORD *)(this + 1092) )                                   /* 0x1225b45  +0x444 == 0 */
{
  v8 = (*(int (__thiscall **)(int))(*(_DWORD *)this + 144))(this);  /* 0x1225b58  slot +0x90 -> entity */
  *(_DWORD *)(this + 1092) = sub_163FD20(v8);                      /* 0x1225b63  cache the result */
}
```

`sub_163FD20` (`0x0163FD20`) is the decisive quote:

```c
v1 = sub_10A9E80();                    /* returns off_28BD6EC = 0x028C14F8 = the WatercraftAttributes
                                          class-info (proved: cidump 0x028C14F8 -> WatercraftAttributes) */
v2 = sub_5200C0(a1, v1);               /* component lookup in the ENTITY's component list */
if ( !v2 || !((*(_DWORD *)(v2 + 120) + 8) >> 31 & **(v2 + 120)) )   /* no component / null slot */
    return sub_193D8F0(*(_DWORD *)(a1 + 92)) + 1692;                /* >>> SHARED DEFAULT <<< */
return result;                                                      /* the entity's own component */
```

and `sub_193D8F0` ends in `return sub_193D890();` when the entity-side holder is null — i.e. a
**process-wide singleton**, `+0x69C`.

```
VERDICT (a): GcLShip+0x444 is a POINTER to the entity's own WatercraftAttributes component (per instance).
             If that component is absent, every such ship resolves to ONE global struct
             (sub_193D890()+0x69C). Writing that fallback changes every ship that lacks the component.
             Reading/writing through a ship's OWN +0x444 is per-ship. There is no copy: the pointer is
             stored and used directly (no memcpy anywhere in sub_163FD20).
```

### 4b. `+0x148` (`ShipAIDetectionSettings`) — per-ship pointer, but the override is a **static image object**

`sub_12080A0` (quoted in §1d) reads `*(GcLShip+0x148)` and `*(GcLShip+0x14C)` and returns
`ptr+8` / `ptr+0x40` — a **dereference, not a copy**. Live (2026-11-16, one ship):

```
CachedShipAIDectionSettings      +0x148 = 0x2C71AB88   (heap)
OverriddenShipAIDectionSettings  +0x14C = 0x04DD5F8C   (inside the exe image: RVA 0xDD5F8C)
```

`0x04DD5F8C` is an image address, so the override object is **shared data in the binary's image**, not a
per-ship allocation: every ship whose `+0x14C` resolves there reads the same 0x78 bytes. Because
`sub_12080A0` **prefers the override when it is non-null**, a ship with an override ignores its own cached
block — a write to `+0x148` on such a ship would have no effect.

```
VERDICT (b): +0x148 = per-ship POINTER to a 0x78-byte settings object; the block read path is a
             dereference (stores, no copy). The override (+0x14C) can resolve to a SHARED image object,
             and it WINS when non-null.
             [UNPROVEN]: whether two ships of the same archetype share ONE cached settings object
             (i.e. whether +0x148 points at an archetype-owned instance). The live sample is a single ship.
             CLOSING CHECK (cheap, live): read +0x148 on two same-archetype AI ships; distinct pointers =
             per-instance, identical pointer = per-archetype (then edit = all ships). Static alternative:
             the writer of +0x148 (store family `89 ?? 48 01 00 00`, filtered to 0x1200000-0x1500000 —
             the 80-hit page 1 did not reach the band; continue the cursor, then decompile the store).
```

**Practical rule for the `ShipTuning` lane:** resolve the block *through the engine's own selector*
(`sub_12080A0(gcl)`), never by hard-coding `gcl+0x148+0xC`. If the returned pointer equals the image
object `0x04DD5F8C`+block, the write is shared — refuse it, or write the per-ship cached object instead.

---

## Q5 — proposed `kSchemas` field list for the `ShipTuning` lane

Write mechanism: `raw` = direct float store at the resolved address; `call 0x…` = engine path.
`block(gcl)` = `sub_12080A0(gcl)` (0x012080A0) — resolves Day vs HSZ and override vs cached for you.

| id | name | offset (relative to) | type | write | persistence |
|---|---|---|---|---|---|
| `ship.det.cone_angle` | `DetectionConeAngle` | `+0x4` of `block(gcl)` | float | `raw` | `stores` (caveat §Q3) |
| `ship.det.cone_range` | `DetectionConeRange` | `+0x8` of `block(gcl)` | float | `raw` | `stores` |
| `ship.det.cone_close_range` | `DetectionConeCloseProximityRange` | `+0xC` of `block(gcl)` | float | `raw` | `stores` |
| `ship.det.max_time` | `DetectionMaxTime` | `+0x10` of `block(gcl)` | float | `raw` | `stores` |
| `ship.det.hostile_event_range` | `HostileEventDetectionRange` | `+0x14` of `block(gcl)` | float | `raw` | `stores`; **this one is read by `sub_12122D0`** |
| `ship.det.combat_range` | `DetectionRangeInCombat` | `+0x18` of `block(gcl)` | float | `raw` | `stores` |
| `ship.det.alerted_range` | `DetectionRangeInAlerted` | `+0x20` of `block(gcl)` | float | `raw` | `stores` |
| `ship.det.forget_time` | `TimeToForgetTarget` | `+0x24` of `block(gcl)` | float | `raw` | `stores` |
| `ship.det.aggro_time` | `AggroTime` | `+0x2C` of `block(gcl)` | float | `raw` | `stores` |
| `ship.det.npc_range` | `NPCvsNPCDetectionRange` | `+0x28` of `block(gcl)` | float | `raw` | `stores` |
| `ship.det.ignore_los_time` | `BrokenLOSTolerancyTime` | `+0x1C` of `block(gcl)` | float | `raw` | `stores` |
| `ship.hull.max` | `MaxHullHealth` | `GcLShip+0xB4` | float | `raw` | `[UNPROVEN]` (writer unknown; read by slot +440) |
| `ship.hull.current` | `HullHealth` | `GcLShip+0xD0` | float | **`call 0x01225A10`** (`__thiscall(GcLShip*, float)`) | `reverted by` regen (`sub_1211EE0`, carried anchor) — raw write also skips the `+0x520` mirror |
| `ship.hull.mirror` | hull copy | `GcLShip+0x520` | float | *derived* — do not write | `reverted by sub_1225A10` (`0x1225d24`) |
| `ship.hull.tier` | `HealthState` | `GcLShip+0xD8` | enum | *derived* — do not write | `reverted by sub_1220B60` |
| `ship.hull.regen_threshold` | `HealthRegenerationStateThreshold` | `GcLShip+0xD4` | float | *derived* — do not write | `reverted by sub_1220B60` |
| `ship.sail.state` | `SailState` | `GcLShip+0xCC` | enum `SailState` | `raw` | `[UNPROVEN]` |
| `ship.combat.can_fight` | `CanFight` | `GcLShip+0x3B3` | bool(byte) | `raw` | `[UNPROVEN]` |
| `ship.combat.is_hunter` | `IsHunter` | `GcLShip+0x3A1` | bool(byte) | `raw` | `[UNPROVEN]` |
| `ship.aim.spread` | `TargetingLineSpreadRatio` | `GcLShip+0xC4` | float | `raw` | `[UNPROVEN]` |
| `ship.cannon.reload` | — | — | — | — | **`[UNPROVEN]`** — field not located (check: `WatercraftCannonsAndSwivelsData`, crc `0x557C9F64`) |
| `ship.crew.count` | — | — | — | — | **`[UNPROVEN]`** — not on `GcLShip`; crew is on the boarding/crew component |

Per-instance guard for every `ship.det.*` row: `block(gcl) == 0x04DD5F8C + 0x8` (or `+0x40`) means the
ship is on the **shared image override** — writing it changes all such ships. Skip, or target the cached
object. That check is the one thing this lane must implement before any write.

---

## [NOT FOUND] — patterns run and what they mean

| pattern / call | result |
|---|---|
| `get_bytes 0x028BD6F0` (WatercraftAttributes descriptors) | 2 of 17 names resolve (`CannonSwivelData +0x84`, `SpawnerEntity +0x24`); other 15 unresolved by `cidump`, so `+0x58/+0x5C` names are `[UNPROVEN]` |
| `xrefs_to 0x028C14F8` (WatercraftAttributes class-info) | **1 data ref** `0x28BD6EC` (the `off_28BD6EC` that `sub_10A9E80` returns). No code ref |
| `xrefs_to 0x02990A78` (ShipAIDetectionSettings class-info) | **1 data ref** `0x298B74C`. No code ref → created by reflection/data, no class-specific allocator found |
| `xrefs_to 0x0298B750` (its descriptor table) | 2 data refs: `0x298B790` (the neighbouring class-info) and `0x2990A78` |
| `find_bytes "8B 8? 48 01 00 00"` | **0 hits** — single `?` is not a wildcard in this tool. Recorded so nobody reads the zero as an absence |
| `find_bytes "8B ?? 48 01 00 00"` | 80 hits (page 1: 0x409c5a…0x7055e4) — `[x+0x148]` reads across all classes; band 0x1200000-0x1500000 hits: `0x1212324 0x122133b 0x1229bab 0x1233bca` (esi), `0x1210290 0x121029f 0x1212315 0x122132c 0x1229b99 0x1229c86 0x1229c95 0x122f9b5 0x122f9d3 0x1233bbb 0x1234012 0x12340bc` (ecx) — two decompiled, both are the block selector (§1d) |
| `find_bytes "89 ?? 48 01 00 00"` | 80 hits page 1, **none in 0x1200000-0x1500000** (sorted page ends at 0xd4ba58) — the **writer of `+0x148` was not reached**. Next: continue the cursor, or `insn_query` scoped to the band |
| `find_bytes "00 00 AF 43"` (float 350.0) | **6 hits, none in 0x1200000-0x1500000** (0x1e7713c, 0x26df2c0…, 0x2abc480) → 350 m is **data**, not a code immediate |
| `find_bytes "00 00 F0 42"` (float 120.0) | 23 hits, **none in the band** → 120° is **data** |
| `find_bytes "24 0C 06 40"` (2.0944 rad) | **0 hits** → the angle is not stored as radians anywhere in the image |
| `find_bytes "00 00 87 43"` (float 270.0) | 3 hits, none in the band |
| `cidump ShipAIDetectionSettings` | printed `[0 shown of 2]`; decoded by hand from `0x0298B750` (§1a) — the tool's name filter is not the whole table |
| `cidump GcLShip` | 82 descriptors, **62 shown** — so "crew count / cannon reload are not on GcLShip" is `[UNPROVEN]` for the 20 unresolved rows, not a NEGATIVE |
| `cidump GcLShipAbstract` | `size 0x64 ndesc 0` → wrong class-info (`class-info-map.tsv` row is not a usable class-info); the inherited fields were **not** recovered |
| `define_func` | **not called.** Nothing was created; the bogus 4-byte function at `0x12ECE10` mentioned in the dispatch is from a different session and was not touched or re-checked |

### Open items, with the exact closing check

1. `ShipAIDetection` **units** (deg vs rad) and the model: decompile the function that reads `block+0x4`
   — the sweep that failed here is the *displacement* sweep; a cheaper route is `xrefs_to` the
   `ShipAIDetection` class-info's neighbours in the naval AI band, then grep the decompiled bodies for
   `+ 4)` on a block selected by `sub_12080A0`.
2. **Shared vs per-ship cached settings** — the Q4 live check (two ships, read `+0x148`).
3. `WatercraftAttributes+0x58/+0x5C` property names — decode all 17 descriptors with a `known.py` loop
   (the table is at `0x028BD6F0`, stride 0x20, offset at `+0x10 >> 18`).
4. Cannon reload and crew count — find the component class, do not guess an offset.
