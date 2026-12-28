# X10 — Water height for the ghost's Z

> **SUPERSEDED 2026-11-28.** The engine query exists: `sub_9556B0` (`__thiscall`, ecx = ocean, arg = position, `retn 4`,
> height in st0), reached by the ship buoyancy `sub_1C98EE0` through `sub_1C4FDB0` (ShipPhysicComponent: ocean at
> `+0x360`, floor at `+0x28C`). Validated live against a floating ship (corr ≥ 0.8 and rel sd ≤ 0.5 m in 38/41 windows). See
> `ref/AC4Coop-sail/docs/evidence/ship-local-water-2026-11-28.md`. The "peer's Z" approach below is off by up to ~4 m (p95)
> in a heavy swell because the drawn pose is ShipGhostDelayMs old.

**Status:** engine query **NOT FOUND** in the available material — but the fix does not require one.
The peer's ship Z is **already on the wire and already stored**, and is discarded at the drive site.
**Date:** 2026-11-08.

---

## 1. What the code does today (verified quotes)

`ref/AC4Coop/src/phase1.cpp`:

```cpp
// phase1.cpp:1052
static float   g_localShipZ = 0.0f;          // the LOCAL ship's current Z (water height, bobs with waves)
```

It is fed from the **local** ship's world matrix, in two places.

```cpp
// phase1.cpp:1237  (inside the PlayerState fill for sending)
s.shipPos[0] = sm->M41; s.shipPos[1] = sm->M42; s.shipPos[2] = sm->M43;
g_localShipZ = sm->M43;   // local wave height, for the ghost's Z (bobs with the local waves)
```

```cpp
// phase1.cpp:8202-8209  (per-frame refresh, so the ghost has a live value even with Net off)
// Keep g_localShipZ fresh every frame (not just inside the net capture), so the ghost's render
// override has a live wave height even when Net is off (single-player F12 test). The ghost's
// physics is disabled (m_DriveEntity=false) so nothing else drives its Z -> must feed it here.
{
    void* ship = handleResolve(updatedHuman->m_IsOnShipEntity);
    if (!ship) ship = handleResolve(updatedHuman->m_Data.m_Vehicle);
    if (ship && readable(ship, sizeof(HookMath::Transform)))
        g_localShipZ = ((BaseEntity*)ship)->m_GlobalMatrix.M43;
}
```

And it is applied to the ghost, overriding the Z that came from the network:

```cpp
// phase1.cpp:8747  (direct-drive path)
m.M41 = g_ghostSyncPos[0]; m.M42 = g_ghostSyncPos[1]; m.M43 = g_localShipZ;

// phase1.cpp:8853-8855  (matrix-array path)
m[12] = g_ghostSyncPos[0]; m[13] = g_ghostSyncPos[1]; m[14] = g_localShipZ;
L("[ShipSync] driving ghost to (%.1f, %.1f, %.1f)\n", g_ghostSyncPos[0], g_ghostSyncPos[1], g_localShipZ);
```

So the ghost is placed at **the peer's X/Y and the local ship's Z**. That is a mixed frame: the XZ
belongs to one place on the ocean, the Z to a different place. Each of the two peers has its own
ship sitting on its own wave field, so the ghost rides the wrong wave — and in a different sea (or a
different part of the same map with a different swell) it is simply at the wrong height.

---

## 2. The decisive finding: the correct Z is already there

```cpp
// phase1.cpp:971
static float   g_ghostSyncPos[3] = {0,0,0};  // peer's ship world position (x,y,z)

// phase1.cpp:1286-1288   (receive path, from the peer's PlayerState)
g_ghostSyncPos[0] = s.shipPos[0];
g_ghostSyncPos[1] = s.shipPos[1];
g_ghostSyncPos[2] = s.shipPos[2];
```

`g_ghostSyncPos[2]` **holds the peer's ship Z**, transmitted by the peer from its own ship matrix
(`phase1.cpp:1237`, same expression `sm->M43` that also produces `s.shipPos[2]`). It is received,
stored, and then **never read** — both drive sites substitute `g_localShipZ` for it.

That is the whole defect. Not a missing engine query: a stored value that is thrown away.

### Why the peer's Z is the *correct* value, not an approximation

The ghost exists to render the peer's ship. The peer's ship Z is measured by the peer's own engine,
on the peer's own water, at the peer's own XZ — which is exactly the XZ the ghost is being drawn at.
It is ground truth for that position, by construction. `g_localShipZ` is ground truth for a
*different* position. Between the two, the peer's value is strictly better for every case where the
peer actually has a ship.

### Fix

Two one-line changes, no engine RE required:

```cpp
// phase1.cpp:8747
m.M41 = g_ghostSyncPos[0]; m.M42 = g_ghostSyncPos[1]; m.M43 = g_ghostSyncPos[2];

// phase1.cpp:8853
m[12] = g_ghostSyncPos[0]; m[13] = g_ghostSyncPos[1]; m[14] = g_ghostSyncPos[2];
```

Guard it on the peer actually reporting a ship (`remote.isOnShip` / `s.shipPos` validity), falling
back to `g_localShipZ` when the peer is on foot or the value is stale — that keeps the F12
single-player ghost path (where `g_localShipZ` at `8202` exists precisely for that case) working.

**Caveat to state plainly:** if the peer's ship is *not floating* — beached, sinking, or in a dry
dock — `shipPos[2]` is the hull's Z, not the water surface. For a ghost that is supposed to sit on
water, that case needs the actual query. Same for a ghost at an XZ where no peer ship exists (the
manual F12 ghost with no packet). That is the only residual need for a water-height query.

---

## 3. The engine water-height query: searched, NOT FOUND

### 3.1 What was searched

* `${AC4_DECOMP}` = `C:\Users\Administrator\ac4-decomp` — **128,340** decompiled function files,
  plus a **gamedb** index at `.gamedb/index.sqlite` (116,386 functions, 118,304 symbols,
  12,572 strings, 3,474,056 call edges). This is the authoritative, indexed view; greps alone were
  not relied on.
* String search over all files for `Water|Hydro|Ocean|SeaLevel|waveHeight|WaveHeight` → **114
  matching lines in 14 files** (listed below).
* Symbol/function-name search in the index for `*Ocean*`, `*Water*`, `*Height*`, `*SeaLevel*`,
  `*WaveHeight*` → **0 rows** (see 3.2).
* Targeted symbol search for a callable API: `GetWaterHeight|WaterHeightAt|GetSeaLevel|SeaLevelAt|
  HeightAboveWater|IsUnderwater|IsUnderWater|GetOceanHeight|OceanHeightAt` → **0 hits**.
* Plugin tree searched for any already-known water pointer/offset → only hull/material components
  (`WatercraftAttributes`, `WatercraftElement`, `ShipPhysicComponent`), which are ship data, not
  a water surface query.

### 3.2 Why the name search returns nothing

The `.gamedb` index has **no resolved names**: every one of the 116,386 functions is `sub_XXXXXXX`
(`kind` distribution: `method` 116,386, `field` 1,733, `type` 185). There is no export table, no
PDB, no RTTI names in the dump. **Any conclusion drawn from "the function name doesn't exist" would
be worthless** — it cannot exist, because no function has a name. The search was done for
completeness and is explicitly not the basis of the verdict.

### 3.3 What the 114 water hits actually are (all ruled out)

| file | what it is | verdict |
|---|---|---|
| `13DA780.c` | `return "HACK - Actor Underwater Swim Goto"` — animation/state name | not a query |
| `13ECBD0.c`, `14063B0.c`, `140E130.c`, `1906D60.c` | anim/state string tables ("Swimming Underwater Fast", "Death - Underwater Shark Attack") | not a query |
| `1601180.c`, `1622D70.c` | `"UNDERWATER_INGREDIENT"` spawn/registry key | not a query |
| `14E1B90.c` | `L"HighlightUnderwaterIcons"` HUD option | not a query |
| `17BD490.c` | `"ConstantWaterTileRatio"`, `"ConstantTileWaterOffsetA/B"` — data-driven **map tile** constants | data, not a surface query |
| `8DB030.c` | `"WaterDropletTexture1/2"` — particle textures | not a query |
| `8EC510.c` | `"WaterDistortion"` render pass | not a query |
| `84D7B0.c` | `"Graphic::UpdateGraphicOceanComponents"` — frame instrumentation label | not a query |
| `8F0BD0.c` | ~60 `sub_8EF0A0(...)` shader registrations (`OceanTessellationAlbedo`, `GpuCompositing_Ocean*`, `DeferredUnderwaterLighting*`) | **GPU render passes — CPU-side height is not here** |

The last one is the important negative: the ocean's *appearance* pipeline is heavily present
(tessellation, normals, min/max displacement downsamplers). **Wave displacement is computed on the
GPU**, in shaders, and never read back. There is therefore no CPU-side "sample the wave field at XZ"
routine implied by the render path.

### 3.4 The one real handle: `OceanWorldComponent`

```c
// ac4-decomp/71C3A0.c  (sub_71C3A0) — the only reference in the entire tree
if ( (dword_2AC2984 & 1) == 0 ) {
    dword_2AC2984 |= 1u;
    dword_2AC2980 = sub_A1C970("OceanWorldComponent");
}
v2 = sub_A33F00(dword_2AC2980);
v3 = *(_DWORD **)(this + 40);
v4 = &v3[*(unsigned __int16 *)(this + 46)];
...
    if ( *v3 ) { result = sub_A1F100(v6); if ( (_BYTE)result ) break; }
...
*(_DWORD *)(this + 2356) = *v3;
```

Read precisely: `sub_A1C970("OceanWorldComponent")` resolves the class **by name**, `sub_A33F00`
turns that into a type descriptor, and the loop walks a component list on `this`, testing each with
`sub_A1F100` (a type match). The winning component pointer is cached at `this+2356`.

This proves the engine **has an ocean/world state component** — i.e. sea state is an object, and a
height query plausibly exists as a method on it. It does **not** give us the method.

The project's own component census records this class as **not yet analysed**:

```
journal/27-components-other.md:212
| `OceanWorldComponent` | `0x01E83950` | 6A0DBA4B |  |  | queued |
```

i.e. type descriptor **`0x01E83950`**, type id `0x6A0DBA4B`, and the **vtable and size columns are
empty**, status `queued`. `dword_2AC2980` appears in **exactly one function** in the whole tree —
there is no second xref to follow, and no call site that reads a height out of the component.

### 3.5 Verdict

**No callable water-height query is identified.** What is ruled out:

* ✗ no named/exported water or height API anywhere in 128,340 functions (and names are absent
  wholesale, so this is a weak negative);
* ✗ no CPU-side wave sampling in the ocean render pipeline (wave displacement is GPU-only, no
  readback path found);
* ✗ no second reference to the one `OceanWorldComponent` handle, so no method was ever called on it
  in decompiled code;
* ✓ `OceanWorldComponent` **exists** (type descriptor `0x01E83950`, id `0x6A0DBA4B`) — the surface
  state is a real component, not a bare global.

**To finish this properly** the remaining step is RE, not static search: open `0x01E83950` in IDA,
read the vtable, and look for a slot taking `(x, z)` and returning a float (a `__thiscall` with two
stack floats returning `xmm0`). That is the `queued` entry in `27-components-other.md` — the census
has the address, someone just has to drain it. **Until then, `g_localShipZ` is the only *verified*
source, and the ship's Z is the only verified surface height in this codebase.**

---

## 4. How a ghost should float correctly

In order of preference, all achievable without new RE:

1. **Use the peer's ship Z — `g_ghostSyncPos[2]`.** Already on the wire (`phase1.cpp:1237` →
   `1288`), already correct for the ghost's XZ, one-line change at `8747` and `8853`. This is the
   fix for X10 and needs no engine query at all.
2. **Fall back to `g_localShipZ`** only when the peer reports no ship, or when `shipPos` is stale —
   preserving the F12 single-player single-instance path that `8202` was written for.
3. **Approximate sea level as `z ≈ 0`** for a ghost at an arbitrary XZ with no peer ship. AC4's
   ocean surface is the world's Z=0 plane plus wave displacement; the plugin's own comment
   (`1052`, `1237`) describes the ship Z as "water height, **bobs with waves**", i.e. the mean equals
   the sea plane and the ship Z is that plane plus a small wave offset. This bounds the error by the
   wave amplitude rather than by distance — **but the amplitude is not measured here, so treat this
   as unverified** until someone logs `g_localShipZ` over a minute and takes its range.
4. **Only if 1–3 are insufficient:** drain the `OceanWorldComponent` vtable (`0x01E83950`) and call a
   real height query.

Note that option 1 also makes the ghost's Z correct under the case that actually matters — two peers
in **different** parts of the map — which is precisely the failure `PLAN-STATIC-WORK.md:150` flags
for X10.

---

## 5. Exact facts this document rests on

| claim | source |
|---|---|
| `g_localShipZ` declared as "local ship's current Z" | `phase1.cpp:1052` |
| `g_localShipZ` fed from local ship matrix | `phase1.cpp:1237`, `phase1.cpp:8202–8209` |
| ghost driven to peer X/Y + **local** Z | `phase1.cpp:8747`, `phase1.cpp:8853–8855` |
| peer ship Z is received and stored | `phase1.cpp:971`, `phase1.cpp:1286–1288` |
| `g_ghostSyncPos[2]` is never read | all 7 `g_ghostSyncPos` sites grepped; only `[0]`/`[1]` used at 8747, 8853 |
| `OceanWorldComponent` is a real class | `ac4-decomp/71C3A0.c` (only xref in tree) |
| its descriptor is `0x01E83950` / `0x6A0DBA4B`, **vtable empty, status queued** | `journal/27-components-other.md:212` |
| all function names are `sub_*` (name search uninformative) | `.gamedb/index.sqlite`: 116,386 `method` symbols, zero resolved names |
| ocean wave math is GPU-side | `ac4-decomp/8F0BD0.c` — `OceanTessellation*`, `GpuCompositing_Ocean*` shader registrations only |
