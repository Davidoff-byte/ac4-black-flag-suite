# Ship hull health: `GcLNavalHealth` vs `CSDamage` — where does it live, what writes it?

Date: 2026-11-08. Binary: `D:\SteamLibrary\steamapps\common\Assassin's Creed IV Black Flag\AC4BFSP.exe`
(sha256 `bc11ad79…ab5150`, base `0x400000`). Sources used, in this order:

1. decompiled tree `C:\Users\Administrator\ac4-decomp\` (128,340 `.c`);
2. IDA Pro 9.3 via the `ida` MCP server, `AC4BFSP.exe.i64` (session `206fca5f`) for the functions the
   tree does **not** contain;
3. `.data` reads through `ops/tools/find_ptr.py` + `ops/tools/dump_va.py` (pinned image).

Every code block below is verbatim decompiler/disassembly output, tagged with the VA it came from.
Anything not shown by such a block is either labelled *inference* or listed in §6 UNPROVEN.

---

## 0. Verdict (short)

**NOT-FOUND for the write site. Neither class holds a hull pool.**

| question | answer |
|---|---|
| Does hull health live in `GcLNavalHealth`? | **No.** It is a *serialized GcL data object* (own serializer, own copy ctor, created only through the class-descriptor factory). Its constructor installs **no current/max health pair** — the only floats are two constants `30.0f` / `40.0f`. |
| Does it live in a `CSDamage`-style component? | **No.** `CSDamage` (0x98) is a damage-*event* sink: base ctor + vtable + one delegate sub-object at `+0x5C`. Its constructor initialises **no float at all**, so it cannot hold a pool. |
| Is there a function that applies damage and writes the value? | **Not in this binary's decompiled set / not reached from these two classes.** What *is* proven is the **read** chain: `ShipHealthCondition::Evaluate` fetches **current** and **max** through *virtual getters* `vtbl+0x1B4` / `vtbl+0x1B8` returning `double`, not through a plain component field. That is the seam the write site hides behind (§4). |
| Why did watching the ship's 23 components show no damage step? | Consistent with the above: the live ship's component ids contain **neither** `1658752733` (`GcLNavalHealth`) **nor** `2007701940` (`CSDamage`) — see `ops/evidence/ship-components-live.md`. Whatever is decremented is not one of these two classes on the ship. |

---

## 1. `GcLNavalHealth` (id 1658752733, size 0x1B0)

### 1.1 Descriptor (`.data`), verified by dump

`find_ptr.py 1658752733` → 3 raw hits; the descriptor is the `.data` hit `0x28907EC`
(the other two, `0x288C624` / `0x288C730`, are reflection hash-table buckets).

```
0x28907E4: 0268136C -> "GcLNavalHealth"     <- +0x00 name ptr
0x28907E8: 7FE3107E                          <- +0x04 base class id
0x28907EC: 62DE8EDD                          <- +0x08 this class id  (= crc32("GcLNavalHealth"))
0x28907F0: 000001B0                          <- +0x0C object size
0x2890804: 7FFF7FFF                          <- +0x20 flags word (present in every descriptor seen)
0x2890808: 00FAE5D0                          <- +0x24 class create/ctor pointer
```

Base id `0x7FE3107E` = `2145681534`. `zlib.crc32("GcLHealth") = 4185998771`, **not** 2145681534 — so the
base id recorded in the descriptor is **not** `GcLHealth` even though the name hierarchy in the PS3
DWARF lists `GcLHealth` as a related class (see `ops/evidence/ps3_structs/index_funcs.tsv`).
`2145681534` resolves to no name in the string table that was checked. *Unresolved (see §6).*

### 1.2 Constructor — two thunks down

The descriptor's `+0x24` pointer is not a function in the IDB; it is a 12-byte forwarder. Defining it
(`define_func 0xFAE5D0`) and decompiling gives:

```c
/* 0xFAE5D0 — descriptor +0x24 forwarder */
void sub_FAE5D0()
{
  JUMPOUT(0xFA8F20);
}
```

so the real constructor is **`0xFA8F20`**. Verbatim (Hex-Rays, `include_addresses=true`):

```c
/* 0xFA8F20 — GcLNavalHealth constructor (size 0xE8, 0xFA8F20..0xFA9008) */
_DWORD *__thiscall sub_FA8F20(_DWORD *this)
{
  sub_648E20();                       /* 0xfa8f24  base ctor */
  *this = &off_26842E8;               /* 0xfa8f2f  vtable */
  *(this + 24) = 0;                   /* 0xfa8f35  +0x60 = 0 */
  sub_A062A0(this + 25);              /* 0xfa8f38  +0x64  container */
  *(this + 28) = 1;                   /* 0xfa8f42  +0x70 = 1 */
  *(this + 29) = 0;                   /* 0xfa8f49  +0x74 = 0 */
  *(this + 30) = &dword_4DD5F8C;      /* 0xfa8f4c  +0x78 = empty-string sentinel */
  *(this + 31) = &dword_4DD5F8C;      /* 0xfa8f55  +0x7C = same */
  sub_1132E40(this + 34);             /* 0xfa8f58  +0x88  sub-object */
  sub_A062A0(this + 94);              /* 0xfa8f64  +0x178 container */
  sub_A062A0(this + 96);              /* 0xfa8f70  +0x180 container */
  sub_A062A0(this + 98);              /* 0xfa8f7c  +0x188 container */
  sub_6C7EE0(this + 100);             /* 0xfa8f87  +0x190 sub-object */
  sub_6C7EE0(this + 102);             /* 0xfa8f92  +0x198 sub-object */
  sub_6C7EE0(this + 104);             /* 0xfa8f9d  +0x1A0 sub-object */
  *((_WORD *)this + 212) = 1;         /* 0xfa8fa4  +0x1A8 = 1 (u16) */
  *(this + 27) = 0;                   /* 0xfa8fad  +0x6C = 0 */
  *(this + 32) = 0;                   /* 0xfa8fb0  +0x80 = 0 */
  *(this + 33) = 0;                   /* 0xfa8fb6  +0x84 = 0 */
  sub_F9C7E0(this);                   /* 0xfa8fbc  (not decompilable; not defined as a fn) */
  *(this + 58) = 1106247680;          /* 0xfa8fc9  +0xE8 = 0x41F00000 = 30.0f */
  *((_WORD *)this + 152) = 0;         /* 0xfa8fd9  +0x130 = 0 (u16) */
  *((_BYTE *)this + 306) = 0;         /* 0xfa8fe0  +0x132 = 0 (u8) */
  *(this + 59) = 1109393408;          /* 0xfa8fe6  +0xEC = 0x42200000 = 40.0f */
  *(this + 57) = 1;                   /* 0xfa8fee  +0xE4 = 1 */
  *(this + 72) = 341573;              /* 0xfa8ff8  +0x120 = 341573 = 0x53645 */
  return this;
}
```

Base constructor (`0xFA8F20`'s first call):

```c
/* 0x648E20 — base ctor of GcLNavalHealth */
_DWORD *__thiscall sub_648E20(_DWORD *this)
{
  sub_9FDDB0();
  *this = &off_1E5BAC0;               /* base vtable */
  *(this + 23) = 0;                   /* +0x5C = 0 */
  return this;
}
```

**Answer to "does any member look like current/max health?" — no.**

* Floats present: **`+0xE8 = 30.0f`**, **`+0xEC = 40.0f`**. Two *constants*, initialised from immediates,
  never read from a stream (§1.3). No third float, no pair with a differing "max", nothing in the
  `1 … 1000` range one would expect for a hull pool, and no `v[0xE8] = v[0xEC]`-style init that a
  current/max pair needs.
* `+0xE4 = 1`, `+0x120 = 341573 (0x53645)`, `+0x1A8 = 1 (u16)`, `+0x130 = 0 (u16)`, `+0x132 = 0 (u8)` —
  none is a health scalar; `0x53645` is not representable as a plausible float (it would be `4.79e-41`).
* Everything else is containers (`+0x64/0x178/0x180/0x188`), sub-objects (`+0x88/0x190/0x198/0x1A0`),
  or string sentinels (`+0x78/0x7C`).

### 1.3 Proof that this is a *data* object, not live state: it has its own stream serializer

```c
/* 0xF8EB00 — reads the object out of a stream; vtable slot in off_26842E8 */
int __thiscall sub_F8EB00(int this, int a2)
{
  sub_1426140(a2);
  ...
  *(_DWORD *)(this + 96)  = **(_DWORD **)(a2 + 20);   /* +0x60 */
  *(_DWORD *)(a2 + 20) += 4;
  v4 = (_DWORD *)(this + 100);                        /* +0x64 array */
  v11 = *(unsigned __int16 *)(this + 106);            /* u16 count at +0x6A */
  v5 = sub_40E330(a2, this + 100, off_288C79C[0], 4, 4, *(_DWORD *)dword_4DD5EE0);
  if ( v11 < v5 ) memset(*v4 + 4 * v11, 0, 4 * (v5 - v11));
  for ( i = 0; i < *(unsigned __int16 *)(this + 106); sub_9FDBB0(a2, *v4 + 4 * i++, off_288C79C[0]) );
  sub_9FDBB0(a2, this + 108, off_288C7A0[0]);         /* +0x6C */
  ...
  *(_DWORD *)(this + 112) = **(_DWORD **)(a2 + 20);   /* +0x70 */
  *(_DWORD *)(this + 116) = **(_DWORD **)(a2 + 20);   /* +0x74 */
  ...
  sub_9FBBE0(a2, sub_6C7ED0(this + 400, off_288C7AC[0]));  /* +0x190 */
  sub_9FBBE0(a2, sub_6C7ED0(this + 408, off_288C7B0[0]));  /* +0x198 */
  sub_9FBBE0(a2, sub_6C7ED0(this + 416, off_288C7B4[0]));  /* +0x1A0 */
  ...
  sub_9F55C0(a2, -373518308, this + 120, off_288C7B8[0]);  /* +0x78, typed by class id -373518308 */
  sub_9F55C0(a2, -373518308, this + 124, off_288C7BC[0]);  /* +0x7C, same class id */
  *(_BYTE *)(this + 424) = *(_BYTE *)(*(_DWORD *)(a2 + 20))++;   /* +0x1A8 (byte) */
  sub_9FDBB0(a2, this + 128, off_288C7C4[0]);         /* +0x80 */
  sub_9FDBB0(a2, this + 132, off_288C7C8[0]);         /* +0x84 */
  ...
  *(_BYTE *)(this + 425) = *(_BYTE *)(*(_DWORD *)(a2 + 20))++;   /* +0x1A9 (byte) */
  sub_9FBA00(a2, this + 136, off_288C7D0);            /* +0x88 */
  v10[0] = 0; v10[1] = a2;
  return sub_F85E30(this, v10);                       /* base serializer */
}
```

Copy ctor, same family (`0xF9C8A0`, allocates a clone with `sub_A38120(off_288C7E0, …)` and copies
`+96…+136` field by field) and the destructor `0xF7DF50` (walks `+100`/`+108`/`+128`/`+132`, calls
`vtbl+28` on each). Vtable `off_26842E8` = `{0xFA9010 (deleting dtor), 0xF8EB00 (serialize),
0xF9C8A0 (copy), 0xF72800, 0x6C7780, 0xF7DF50 (dtor), 0x1426100, …, 0xF85DF0, 0xF85E10,
0x669BB0, 0x6537B0, 0x64AAC0, 0x64AAE0}` (read via `get_bytes 0x26842E8`, len 0x60; `0x1243A70`
appearing every 8 bytes is the RTTI pointer, not a slot).

**Consequence:** the fields that the stream hydrates (`+0x60 … +0x88`, `+0x178…+0x1A0`, `+0x1A8`) are
*configuration*; the fields it does **not** hydrate — `+0xE4`, `+0xE8`, `+0xEC`, `+0x120`, `+0x130`,
`+0x132` — are the runtime-computed ones, and none of them is a health pool.

---

## 2. Owner of a `GcLNavalHealth` instance

**Answer: the class-descriptor factory, i.e. the GcL data/script object system — not the ship entity and
not a component slot.**

Evidence, in order of strength:

1. **The only code pointers at the class are the descriptor's create thunks.** `xrefs_to 0xFA8F20`
   returns exactly two sites — `0xFAE598` (inside the neighbouring forwarder `sub_FAE490/0xFAE5C0`
   cluster) and `0xFAE5D7` (the `sub_FAE5D0` forwarder quoted in §1.2). `xrefs_to 0xFAE5D0` returns
   **zero** code xrefs: nothing calls it directly — it is reached *only* by taking the pointer
   `descriptor+0x24` out of `.data` (`0x2890808: 00FAE5D0`).
2. **The object hydrates itself from a byte stream** (§1.3). That is the signature of an object built
   from a `.forge`/settings blob by the reflection loader, i.e. `GcL…` data, not per-frame ship state.
3. **No component lookup for this id exists.** A full-tree search of the decompiled corpus for
   `1658752733` and `62DE8EDD` returns **zero** hits, so no decompiled function compares a component's
   CRC against this class (contrast `CSDamage`, which *is* compared: see §3.3).
4. **A live ship does not carry it.** `ops/evidence/ship-components-live.md` enumerates all 23 component
   class ids of 8 live ships (`[ShipDump]`, 105,208 lines); neither `1658752733` nor `2007701940` is
   among them.

*Inference (labelled):* `GcLNavalHealth` is the naval variant of the `GcLHealth` "health tracking"
object family — the PS3 DWARF shows `GcLHealth` carrying `TargetMode`/`TrackingMode`/`CountMode`/
`LifeCompareMode`/`ShowProgressMode` enums and the handlers
`Started_HealthTrackingHandler_BeatUpModeHandler_WeaponMonitor_*`, and `GcLNavalHealth` carrying
`MissionType` (see `ops/evidence/ps3_structs/index_funcs.tsv`, CU 321). That is mission/condition
tracking config, which is exactly what the serializer above describes.

---

## 3. `CSDamage` (id 2007701940, size 0x98)

### 3.1 Descriptor

`find_ptr.py 2007701940` → 6 hits; the descriptor is `0x28C985C` (name at `0x28C9854`):

```
0x28C9854: 026960A4 -> "CSDamage"        <- +0x00 name
0x28C9858: 34B94BF8                       <- +0x04 base id
0x28C985C: 77AB19B4                       <- +0x08 class id (= crc32("CSDamage"))
0x28C9860: 00000098                       <- +0x0C size 0x98
0x28C9874: 7FFF7FFF                       <- +0x20 flags
0x28C9878: 01137370                       <- +0x24 ctor pointer
```

### 3.2 Constructor chain

```c
/* 0x1137370 — descriptor +0x24 (defined with define_func; absent from the .c tree) */
void __cdecl sub_1137370(_DWORD *a1)
{
  sub_608D60(a1);            /* base ctor */
  *a1 = &off_26979F0;        /* CSDamage vtable */
  sub_1725460(a1 + 23);      /* +0x5C  sub-object */
  JUMPOUT(0x1132290);        /* tail; 0x1132290 is not a defined function in the IDB */
}

/* 0x608D60 — base ctor */
_DWORD *__thiscall sub_608D60(_DWORD *this)
{
  sub_4D0440();
  *this = &off_1E57F28;
  return this;
}

/* 0x1725460 — the sub-object placed at CSDamage+0x5C */
_DWORD *__thiscall sub_1725460(_DWORD *this)
{
  *this = &off_26EE204;          /* its own vtable */
  *(this + 3) = 0;
  *(this + 2) = off_26EE150;
  *(this + 4) = 0;
  sub_1B70940(this + 5);
  *(this + 1) = 0;
  *(this + 3) = this;            /* self pointer */
  *(this + 4) = sub_1712270;     /* callback */
  return this;
}
```

**In-class floats/ints:** none. The constructor initialises **no float constant at all**; the only
in-class data it writes are the vtable (`+0x00`), zeroed delegate fields and the self/callback pair at
`+0x5C+0x0C` / `+0x5C+0x10`. A `double`-returning current/max pair cannot live here.

**What it is:** a *damage event sink*. The PS3 DWARF names `ICSDamage` and
`MethodICSDamageGetLastDamageInfo` and a `scimitar::CSDamage::Active` state
(`ops/evidence/ps3_structs/index_funcs.tsv`, CUs 308/309/311) — i.e. `CSDamage` records/announces the
last damage an entity took (for AI reactions, HUD hits, mission conditions). Recording an event is not
the same thing as owning the pool, and §3.3 shows it has no scalar to own it with.

### 3.3 It *is* reachable from entities (unlike `GcLNavalHealth`)

`ops/evidence/ship-runtime-hp.md` §"hits" records the component-gather path comparing this exact id:

```c
if ( sub_A1D0D0(*v8) == 2007701940 ) break;          /* CSDamage — in 155FA00 / 164C130 / 1933300 */
```

So `CSDamage` is a normal component resolved by CRC. It is simply **not on a live ship**
(§2, item 4) and holds no pool (§3.2).

---

## 4. Where the hull value actually *is* read — the real seam

This is the one positive result of the session, and it explains the failed live watches. From
`ops/evidence/ship-health-condition.md` (same binary, `ShipHealthCondition::Evaluate` at `0x1913100`,
vtable index 14), *case 4*:

```c
/* 0x1913100 — ShipHealthCondition::Evaluate, case 4 (verbatim, from ship-health-condition.md) */
case 4:
  v9  = (*(int (__thiscall **)(int *, _DWORD))(*a1 + 92))(a1, 0);   /* GetTarget() */
  result = sub_1038330(v9);                                          /* resolve target object */
  v10 = result;
  if ( result )
  {
    v11 = ((double (__thiscall *)(int, int))*(_DWORD *)(*(_DWORD *)result + 440))(result, a2);  /* +0x1B8 */
    if ( v11 <= 0.0 ) { v12 = 0; }
    else {
      v15 = v11;
      v16 = ((double (__thiscall *)(int))*(_DWORD *)(*(_DWORD *)v10 + 436))(v10) / v15 * 100.0; /* +0x1B4 / +0x1B8 */
      v12 = v16;
    }
    result = (*(int (__thiscall **)(int *, float))(*a1 + 104))(a1, COERCE_FLOAT(LODWORD(v12)));  /* compare */
    *((_BYTE *)a1 + 16) = result;
  }
  break;
```

Reproduce with the IDB: `decompile 0x1913100`.

**What this proves:**

* the ship's hull value is fetched through **virtual getters `vtbl+0x1B4` (current) and `vtbl+0x1B8`
  (max)**, both returning **`double`**, on the object returned by `sub_1038330(GetTarget())`;
* the percentage is computed as `current / max * 100.0`, i.e. a *float/double pool with a separate max* —
  which no field of `GcLNavalHealth` and no field of `CSDamage` can supply;
* therefore the value is behind an **interface**, which is precisely why an A/B memory watch over the
  ship's component arrays saw no step: the watched memory was not the storage.

**Negative result that saves the next agent a wrong turn (new, this session):** the object is *not*
reached through the vtable previously recorded as the ship vtable fingerprint `0x1E4A128`. Reading that
vtable (`get_bytes 0x1E4A128`, len 0x1C0) gives

```
+0x1B0 = 0x9F0AB0   +0x1B4 = 0x4F7E30   +0x1B8 = 0x502CF0   +0x1BC = 0x1243A70 (RTTI)
```

and `0x4F7E30` / `0x502CF0` are **stream serializers**, not getters:

```c
/* 0x4F7E30 — vtable 0x1E4A128 +0x1B4: reads a stream into this+8 (array, count at this+14) */
unsigned int __thiscall sub_4F7E30(int this, int a2)
{
  nullsub_25(a2);
  result = sub_623190(a2, this + 8, off_275AD30);
  v4 = 0;
  if ( *(_WORD *)(this + 14) ) { do { sub_9FC0B0(a2, &unk_2071BC3, *(_DWORD *)(this + 8) + 4 * v4, off_275AD30);
      result = *(unsigned __int16 *)(this + 14); ++v4; } while ( v4 < result ); }
  return result;
}

/* 0x502CF0 — vtable 0x1E4A128 +0x1B8: duplicate of the same array */
int __thiscall sub_502CF0(int this, int a2, int a3)
{
  v4 = sub_A38120(off_275AD34, a2);
  sub_9F0B10(v4, a3);
  sub_616640(v4 + 8, *(unsigned __int16 *)(this + 14), *(_DWORD *)dword_4DD5EE0);
  sub_A2D9B0(*(_DWORD *)(v4 + 8), *(_DWORD *)(this + 8), *(unsigned __int16 *)(this + 14), 0);
  return v4;
}
```

So `0x1E4A128` is a *data/settings* vtable (it even serialises an array at `+8`), and its `+0x1B4/+0x1B8`
slots must not be confused with the getters used at `0x1913100`. The class that owns the getters is still
to be identified — that is the remaining step, not something this report may assert.

---

## 5. Damage-application search: what was scanned, what it returned

| probe | result |
|---|---|
| `xrefs_to` the `GcLNavalHealth` ctor `0xFA8F20` / forwarder `0xFAE5D0` | 2 sites, both factory thunks; forwarder has **0** xrefs |
| `xrefs_to` the `CSDamage` ctor `0x1137370` | **0** xrefs (reached via `descriptor+0x24` = `0x1137370` in `.data` only) |
| `xrefs_to` the `CSDamage` vtable `0x26979F0` | 3 sites: `0x1127D40` (descriptor/registration helper), `0x1137353` (data), `0x1137381` (ctor) |
| full-tree search for the two class ids | `1658752733`, `62DE8EDD`, `2007701940`, `77AB19B4` → **0 hits each** |
| view of every `GcLNavalHealth` vtable slot (`off_26842E8`) | dtor / serialize / copy / dtor / three shared stubs + `0xF85DF0`, `0xF85E10`, `0x669BB0`, `0x6537B0`, `0x64AAC0`, `0x64AAE0` — **no `(this, float)` damage entry point** |
| `CSDamage` ctor body | no float store at all ⇒ no pool field |

No function in either family subtracts a damage amount from a member, compares to zero and triggers
sink/despawn. **P2 ("a decompiled function that applies damage writes the value") stays OPEN**, but its
search space is now narrowed: the value is virtual-getter-backed (§4), and two of the three remaining
classes on a ship that can carry attributes are named in `ship-components-live.md`
(`WatercraftAttributes` id `91423769`, `ShipPhysicComponent` id `2036133539`).

### Candidate classes found by name sweep (for the next session, descriptors dumped, all unopened)

Descriptor layout verified here on five classes, so these rows are trustworthy:

| class | id | descriptor | base id | size | ctor (+0x24) |
|---|---|---|---|---|---|
| `VolleyDamage` | 1550714605 | `0x2A1760C` | `0x00000002` | `0x28` | `0x187A9D0` |
| `PlayerVolleyDamage` | 128116150 | `0x2A1766C` | `0x5C6E06ED` (= `VolleyDamage`) | `0x28` | `0x187AAA0` |
| `NPCVolleyDamage` | 4037842581 | (adjacent, same block) | — | `0x28` | — |
| `NavalDamageZone` | 3447275149 | `0x2A8025C` | `0x00000002` | `0x100` | `0x1B0A6C0` → `0x1B05040` |
| `HealthExtraUpgradeComponent` | 2157123782 | `0x2A3AEB4` | `0xCD2F9A00` | `0x40` | `0x1941330` → `0x193DDD0` |
| `ActionShipDamage` | 752690366 | `0x2A01AB4` | `0xA02405B7` | `0x34` | `0x17D12A0` |
| `ShipDamageCondition` | 650716853 | `0x294C36C` | `0xC7C045E7` (= `DamageCondition`) | `0x44` | `0x1395560` |

Constructor bodies obtained, quoted for the two most relevant:

```c
/* 0x187A9D0 — VolleyDamage ctor (size 0x28): volley parameters, integer-only */
int __cdecl sub_187A9D0(int a1)
{
  *(_DWORD *)a1 = &off_26FB82C;
  *(_BYTE *)(a1 + 32) = 0;
  *(_DWORD *)(a1 + 4) = 5;      *(_DWORD *)(a1 + 8) = 25;
  *(_DWORD *)(a1 + 12) = 100;   *(_DWORD *)(a1 + 16) = 0;
  *(_DWORD *)(a1 + 20) = 300;   *(_DWORD *)(a1 + 24) = 0;
  *(_DWORD *)(a1 + 28) = 0;     *(_DWORD *)(a1 + 36) = 0;
  return a1;
}

/* 0x1B05040 — NavalDamageZone ctor (size 0x100): three 16-byte blocks from xmmword_271B140,
   string/vector at +0x4C, zeros elsewhere, +0xE4=12, +0xE8=7. No single float HP pair. */
_OWORD *__thiscall sub_1B05040(_OWORD *this)
{
  *(_DWORD *)this = &off_271C650;
  ... *(this + 1) = xmmword_2ABE570; *(this + 2) = xmmword_2ABE570; *(this + 3) = xmmword_2ABE570;
  *((_DWORD *)this + 16) = 0;  *((_DWORD *)this + 18) = &dword_4DD5F8C;
  sub_128D7D0((char *)this + 76);
  ...
  *((_DWORD *)this + 58) = 12;  *((_DWORD *)this + 59) = 7;
  return this;
}
```

None of these three is a hull pool either; they are volley parameters, a zone definition and an
upgrade-delegate holder. Recorded so the next session does not re-dump them.

---

## 6. UNPROVEN (explicit)

1. **The write site itself.** Not found in this session; §4 gives the read seam, not the writer.
2. **The class behind `vtbl+0x1B4` / `vtbl+0x1B8`.** Known only as "the object `sub_1038330(GetTarget())`
   returns". `0x1E4A128` is proven *not* to be it (§4). The class is unidentified.
3. **Base id `0x7FE3107E` of `GcLNavalHealth`.** No name in the string table hashes to
   `2145681534`; the DWARF hierarchy suggests `GcLHealth` but the descriptor field disagrees with
   `crc32("GcLHealth") = 4185998771`. Do not assume `GcLHealth`.
4. **The typed class id `-373518308`** used twice in `GcLNavalHealth` serialization (`+0x78`, `+0x7C`).
   Unresolved name; it is the type of those two fields.
5. **Whether `GcLNavalHealth`'s `30.0f`/`40.0f` mean anything gameplay-visible** (range, interval,
   threshold). Nothing in the binary says; both are immediates in the ctor and both are excluded from
   serialization.
6. **`CSDamage`'s actual damage semantics.** Only its ctor, vtable and the PS3 DWARF *names*
   (`ICSDamage`, `MethodICSDamageGetLastDamageInfo`, state `Active`) were inspected; no method body of
   `CSDamage` was decompiled in this session (its vtable slots `0x11A21C0`, `0x11153B0`, `0x138E100`,
   `0x15A7EC0`, `0x120A90`, `0x120AA0`, `0x1127D00`, `0x1127F30`, `0x1642164` were **not** opened).
7. **No live probe was run** (offline job). Everything above is static.

### One live check that would settle §4 point 2

Breakpoint/log at `0x1913100` case 4 (or read the two `double` returns) while firing a broadside at a
tagged ship, and record the `ecx`/`this` of the object whose `vtbl+0x1B4` is called; then walk that
object's class descriptor. That gives the exact class and its field layout in one shot — and the field
it returns is the one the damage function subtracts from.

### Tooling notes (re-usable)

* Descriptor `+0x24` pointers are frequently **not** defined functions in the IDB. `decompile` fails
  with `Decompilation failed at 0x…` and `xrefs_to` says "No cross-references". Call
  `define_func({items:[{addr:"0x…"}]})` first, then `decompile` — the body is usually a 12-byte
  forwarder to the real constructor (`JUMPOUT(0x…)`).
* The PS3 gold ELF at `D:\Games\acbf_ps3_gold\scimitar_final.elf` carries **declarations-only** DWARF:
  class names and enum names are present (`index_funcs.tsv`), but structure members and subprogram
  `low_pc` are **absent** — `ps3_structs.py GcLNavalHealth` writes 0 structs. Do not budget on it for
  layout or addresses.
* Full-tree greps must use decimal **and** hex forms; the decompiler prints ids as signed decimals
  (`-373518308`) as often as unsigned.
