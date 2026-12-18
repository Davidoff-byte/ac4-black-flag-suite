# Pilot world queries: ray cast, navmesh, climb candidates (static map, 2026-11-15)

AC4BFSP.exe md5 2058342866688f780c8b34526a65bc35, image base 0x400000 (x86, no ASLR relocation).
Database `D:\ac4ida\a2\AC4BFSP.exe.i64`, opened headless with `DBFL_KILL` (nothing saved). Script
`D:\ac4ida\a2\k\q.py`; jobs and raw outputs `D:\ac4ida\a2\k\k01..k29.{json,out}` (cited as "k07" etc.).
Everything here is **static** (decompile / disasm / xrefs / bytes). Nothing was probed live. "VERIFIED" means
"read in the idb at the cited VA", never "confirmed in game". PS3 DWARF names (`scimitar_final.elf`) are
**leads** and are always marked as such.

Purpose: give `[Pilot]` (src/pilot.cpp) engine queries it can call on the game thread to see geometry:
(1) ray / sphere cast, (2) navmesh point + straight-line walkability, (3) the climbable-edge (guidance) scan.

Common context (all VERIFIED unless marked):

| object | how to get it | evidence |
|---|---|---|
| `World*` | `sub_54D4D0()` (cdecl, no args, may return 0 during loading) **or** `*(Entity+0x5C)` | `sub_532690` 0x5326D3 and `sub_1BF1F30` (k21 line 167) pass `sub_54D4D0()` straight to the cast; `sub_15E4950` 0x15E4A8E `mov eax,[ecx+5Ch]`, `sub_1703540` 0x17035DC `mov edx,[ecx+5Ch]`, `sub_10FD100` 0x10FD2B9 `mov esi,[esi+5Ch]` |
| PhysicWorld | `*(World+0x7F4)`; `*(pw+0)` = hkpWorld (its +0x58 broadphase is used), `*(pw+4)` = default collision filter holder, `*(pw+0x120)` = reader/writer lock | `sub_630600` reads `*(a3+2036)`, `**(pw+4)`, `*(*pw+88)`, `sub_826410/sub_826310(*(pw+288))` (k06) |
| NavWorld | `sub_45DD20(World*)` = `World && *(World+0x8EC) ? *(World+0x8EC)+0x74 : 0` (an **address**, not a load); cdecl, 1 arg, caller cleans (`add esp,4` at 0x1A907E4) | decompile k12, call 0x1A907DD |
| NavWorld -> World | `*(NavWorld+0x10)` | `sub_47EF80` passes `this[4]` as the World of `sub_47EC30` (k17) |
| Human of an entity | `AIEntityHelper::GetHuman = sub_13905A0(entity)` (cdecl) | **from mod source** (guard_poi.cpp comment "o105"); not re-read here |
| entity of a Human | `*(*(Human+0x108)+4)` | `sub_1703540` 0x17035C0..0x17035D9 (`mov edx,[edi+108h]` / `mov ecx,[edx+4]`) |

---

## 1. Ray cast and sphere (linear) cast

### 1a. Function table

| VA | role | signature (verified) | how verified |
|---|---|---|---|
| `sub_633540` | RayCast base ctor (0x90 bytes, no hit storage): +0 = 0, +4 = 0, +0x10 collector vtable `off_1E59BE8`, +0x14 = 1.0f, +0x40 word 0x0100, +0x44 = this+8, +0x48 byte 0, +0x70 filter init, +0x80/+0x84/+0x88 = 0, +0x8C byte 0 | `thiscall(ray)` | decompile k08 |
| `sub_4C6380` | RayCast ctor with **1 inline hit**: base + hit array = this+0x90, capacity 1 → object size **0xD0** | `thiscall(ray)` | decompile k08; caller `sub_528980` uses a 0xD0 (`v51[13]`) stack object; `sub_10FD100` uses `[ebp-0D0h]` (k29) |
| `sub_4219A0` | RayCast ctor with **8 inline hits** (capacity 8) → object size **0x290** | `thiscall(ray)` | decompile k08; `sub_47EC30` `lea ecx,[ebp-2E0h]` + `sub esp,2E8h` (k08) |
| `sub_4212A0` | RayCast dtor: destroys the hit range (`sub_4186F0(hits, hits+count*64)` unless flag 0x4000), frees non-inline storage | `thiscall(ray)` | decompile k08; `sub_47EC30` 0x47ED56 |
| `sub_620E40` | set collision filter at ray+0x70: `sub_636480(ray+0x70, layer)` writes bits 0..5, `sub_636810(ray+0x70, g)` writes bits 10..15 | `thiscall(ray, int layer, int g)`, `retn 8` | disasm k08 (0x620E40..0x620E5F); callers push `0` then `0Bh` (0x47EC59) |
| **`sub_630600`** | **RayCast::CastWorld**: cast from `from` to `to`; returns `count != 0` | `thiscall(ray, World* w, vec4* from, vec4* to, bool allHits, bool anyFacing)`, aligned frame (`53 8B DC`), `retn 14h` | decompile k06, disasm tail 0x6308C5..0x6308E0 (k07) |
| `sub_6308F0` | same, origin + direction: `to = from + dir*len` then `sub_630600` | `thiscall(ray, World*, vec4* from, vec4* dir, float len, bool allHits, bool anyFacing)`, `retn 18h` | decompile k07, `retn 18h` at 0x63093E (k29) |
| `sub_48E0C0` | the collector's addRayHit (vtable `off_1E59BE8` slot 0; **no function in the idb**, defined by the job) - builds each hit | `thiscall(collector, cdBody*, output*)`, `retn 8` | definefunc + decompile k10, disasm k11 (0x48E415..0x48E524) |
| `sub_59A0F0` | hit post-process: hit+0x28 = 1 if normal.z > 0.707, 8 if < -0.707, else 4; masks w of +0 / +0x10 | `thiscall(hit)` | decompile k11 |
| `sub_625F00` | closest hit of a 64-byte-stride array (min of +0x20) or 0 | `thiscall(array* = ray+8)` | decompile k04; used on ray+8 in `sub_47E0D0` (k07) |
| `sub_629A80` / `sub_6261C0` | first / next element of the same array | `thiscall` | decompile k04 |
| `sub_590A20` | copy 16 bytes from `this` (hit+0) to out (hit position) | `thiscall(hit, vec4* out)`, `retn 4` | disasm k08 |
| **`sub_47EC30`** | **ground probe**: ray `pos+(0,0,h)` → `pos-(0,0,h)`, layer 11, all hits, any facing; keeps the hit with type 1 (ground) closest in z to `pos.z`; writes z | `cdecl(World* w, vec4* pos, float* outZ, void* workspace_or_0, float h)` → bool; plain `retn` | disasm k08 (args `[ebx+8]..[ebx+18h]`, `retn` 0x47ED6A) |
| `sub_47EF80` | thin wrapper: `sub_47EC30(*(navWorld+0x10), pos, outZ, 0, h)` | `thiscall(navWorld, vec4* pos, float* outZ, float h)`, `retn 0Ch` | decompile + disasm k17 |
| `sub_69B240` | **LinearCast::CastWorld** (shape cast, e.g. sphere): cast the cast object's shape from its +0x30 position to `to`; hits in the collector at cast+0x94 | `thiscall(cast, World* w, vec4* to)`, aligned frame, `retn 8` | decompile k02, `retn 8` at 0x69B494 (k29), call 0x532714..0x53271B |
| `sub_532690` | helper: sphere cast `a→b` with radius, returns hit fraction (1.0 = no hit), `*outHit` = closest hit | `stdcall(vec4* a, vec4* b, float radius, void** outHit, LinearCast* cast)`, `retn 14h` | disasm k04 |
| `sub_499180` | sphere shape ctor on a 0x14+ byte local (vtable `off_1E469A4`, `sub_C1C170(radius)`) | `thiscall(shape, float radius)` | decompile k04, call 0x5326F6 |
| `sub_696EE0` / `sub_620100` | LinearCast set shape (cast+0x40 = shape->vt[0](), cast+0x5C) / set start translation (cast+0x30) | `thiscall(cast, shape*)` / `thiscall(cast, vec4*)` | decompile k04 |

### 1b. Data layout (VERIFIED offsets)

RayCast (aligned 16):
- +0x00 PhysicWorkspace* (0 = whole world; used only if `ws+0x8C == pw`), +0x04 reference object (0 = world space;
  non-zero = from/to are transformed by its world matrix), **+0x08 hit array ptr, +0x0C capacity (low 14 bits) + flags
  0x4000/0x8000, +0x0E u16 hit count**.
- +0x10 hkpRayHitCollector (vtable `off_1E59BE8`): +0x14 early-out fraction (reset to 1.0 by every cast),
  +0x20 from, +0x30 to (written by the cast), **+0x40 byte allHits** (1 = append every hit; 0 = keep only the closest,
  at most one element), **+0x41 byte anyFacing** (1 = accept hits whose normal faces along the ray; 0 = only
  `dot(to-from, n) <= 0`), +0x44 pointer to the hit array header (= ray+8), +0x48 byte (exact-triangle-normal path;
  meaning UNVERIFIED).
- +0x70 collision filter info (bits 0..5 layer, bits 10..15 second field), +0x80..+0x88 custom filter dwords,
  +0x8C byte "use custom filter" (else `**(pw+4)` is the filter).

Hit, 64 bytes (written in `sub_48E0C0` 0x48E463..0x48E517 and `sub_59A0F0`):

| off | content | evidence |
|---|---|---|
| +0x00 | hit position = from + (to-from)*fraction (w = 0) | 0x48E482..0x48E4A7 (`mov ecx,esi; call sub_590A40`) |
| +0x10 | surface normal (world, w = 0) | 0x48E4C7 / 0x48E4D1 |
| +0x20 | **distance** from `from` in metres (= fraction * \|to-from\|), not the fraction | 0x48E4D5..0x48E508 |
| +0x24 | 0 | 0x48E512 |
| +0x28 | contact type: 1 ground (n.z > 0.707), 4 wall, 8 ceiling | `sub_59A0F0`; matches PS3 DWARF `ContactType` {1 Ground, 2 Slope, 4 Wall, 8 Ceiling} (lead) |
| +0x2C | physics object hit (the scimitar object found from the Havok collidable) | `lea ecx,[esi+2Ch]; call sub_436570` 0x48E470..0x48E47D |
| +0x30 | `*(*(obj+8)+0xCC)` | `sub_436570` |
| +0x34 | ref-counted handle record `*(*(obj+8)+0xC8)` (interlocked add) - **released by the RayCast dtor** | `sub_436570` |
| +0x38 | `(v48 << 16) \| shapeKey` (v48 = value from `sub_485030(.., 0x1D1D2B1D, 0)`; meaning UNVERIFIED) | 0x48E463..0x48E473 |
| +0x3C | 0 | 0x48E476 |

`*(hit+0x2C)+8` is read as an object whose +0xC8 is a handle record: consistent with Entity+0xC8 = handle
(guard-ai/combat-nav.md, `sub_516D10(desc, target+200)`), so `*(*(hit+0x2C)+8)` is **probably** the owning entity -
UNVERIFIED (no proof every physics object's +8 is an Entity).

LinearCast (partial): +0x30 start, +0x40 shape (set via shape->vt[0]), +0x5C, +0x90 PhysicWorkspace (same compare
`ws+0x8C == pw`), **+0x94 collector hit array** (64-byte stride, **+0x20 = fraction** - `sub_532690` returns it as
the fraction, 1.0 when no hit), +0xA0 early-out (reset to 0x7F7FFFEE), +0xD0..+0xD8 filter, +0xDC byte custom filter.

### 1c. Example call sites in the game
- `sub_47EC30` (floor probe, 8-hit RayCast, layer 11, allHits=1, anyFacing=1): full disasm k08.
- `sub_528980` 0x528C67 / 0x528D0F: 1-hit RayCast `sub_4C6380`, layer 7 (`sub_620E40(7,0)`), allHits=0, anyFacing=1,
  World = `*(entity+0x5C)`, result read with `sub_629A80(ray+8)` then `sub_590A20`.
- `sub_10FD100` 0x10FD2B1..0x10FD2D5: 1-hit buffer `[ebp-0D0h]`, `sub_6308F0(ray, *(e+0x5C), &from, &dir, len, 0, 0)`.
- `sub_1BF1F30` (k21): `sub_54D4D0()` as World, `sub_4219A0`, `sub_6308F0`, `sub_633E20(ray+8)` (sort - UNVERIFIED), `sub_625DE0(4)`.
- AI line of sight `sub_1039070` uses sync `sub_630600` (guard-ai/perception.md, call 0x010391F0).
- Sphere cast: `sub_532690` (sole caller 0x535463 is in **undefined code**; definefunc found prologue 0x535020 but
  `add_func` failed, k06), `sub_1761390` (GetCurrentWorld + `sub_69B240`, iterates hits).

Layer values seen: 11 (floor probe), 7 (`sub_528980`). PS3 DWARF `Layer` enum (lead, PC equality not proven):
7 = NoCharacterCollision, 11 = OnlyStatic, 48 = Raycast, 50 = RaycastNoCharacters, 56 = OnlyLOS.

### 1d. Minimal call recipe (ray)
```
alignas(16) uint8_t ray[0xD0];            // 1-hit variant; 0x290 for sub_4219A0 (8 hits)
alignas(16) float from[4], to[4];         // w = 0
thiscall sub_4C6380(ray);                 // ctor
thiscall sub_620E40(ray, 11, 0);          // layer (11 = what the floor probe uses)
World* w = cdecl sub_54D4D0();  if (!w) skip;
bool hit = thiscall sub_630600(ray, w, from, to, /*allHits*/0, /*anyFacing*/0);
if (hit) { uint8_t* h = *(uint8_t**)(ray+8);  pos = h+0x00; normal = h+0x10; dist = *(float*)(h+0x20);
           type = *(int*)(h+0x28); }      // 1 ground / 4 wall / 8 ceiling
thiscall sub_4212A0(ray);                 // ALWAYS: releases the handle ref held in hit+0x34
```
Ground height shortcut: `cdecl sub_47EC30(w, &pos, &z, 0, halfLen)` returns bool and z.

### 1e. Thread / risk notes
- The cast takes the PhysicWorld read lock itself (`sub_826410(*(pw+0x120))` ... `sub_826310`): `sub_826410` spins
  while the lock's writer field (+0x20) is negative. Calling it from inside a physics write section on the same
  thread would block forever - UNVERIFIED whether any such section encloses the mod's hook. The safe choice is the
  mod's existing per-frame main-thread hook (Human update, RVA 0x12FAACD - per phase1.cpp), outside any engine
  callback. Not verified live.
- allHits=1 with more hits than inline capacity grows the array through the engine allocator (`sub_A09AB0` /
  `dword_2AC40F0`); use allHits=0 (at most one element, 0x48E43B..0x48E458) to avoid allocation.
- `sub_630600` / `sub_47EC30` / `sub_69B240` use `movaps` on the object: buffers must be 16-byte aligned.
- Skipping the dtor leaks a handle reference per hit.

### 1f. UNVERIFIED / next cheapest check
- Live: cast straight down 3 m from Edward's position with layer 11; PASS = hit type 1 and hit z within 0.2 m of his
  foot z (signal: numbers, no opinion). Then a horizontal cast into a known wall: type 4.
- LinearCast constructor: **UNPROVEN negative**. METHOD: callers of `sub_69B240` (17, k02) read for 4 of them;
  every one receives the object from its caller or embeds it (`sub_10D6D00`: this+0x60). COVERED: `sub_532690`,
  `sub_10D6D00`, `sub_1761390`. NAMES: none found. Next: xrefs to the vtable written at cast+0 inside one of the 17
  owners' constructors.

---

## 2. Navigation mesh queries

### 2a. Function table

| VA | role | signature (verified) | how verified |
|---|---|---|---|
| `sub_45DD20` | NavWorld from World (see common context) | `cdecl(World*)` | decompile k12 |
| **`sub_47A980`** | **triangle at a point**: navmesh triangle under/around `pos` within a vertical range; 0 if none (also 0 if the NavWorld has nothing loaded: `+0x18 == 0 && +0x24 == 0`) | `thiscall(navWorld, vec4* pos, int meshType, uint8_t* outRef6 /*or 0*/, void* cb /*or 0*/, float zRange, int onlyBelow)` → `tri*`, aligned frame, `retn 18h` | disasm k13/k15, call site 0x15E4A05..0x15E4A42 (pushes 0, float 1.75, 0, 0, 0, &pos). meshType = 2nd arg: `sub_47AF60` passes its type there, `sub_47D570` passes 3. The float and the last flag go to `sub_669C50` → `sub_7E3C90(pos, f, flag)`; with flag set only triangles below `pos` (z - triZ > -0.01) are kept. Calling the float a "vertical range" is UNVERIFIED (every read caller passes 1.75) |
| **`sub_47DB70`** | **nearest triangle**: direct lookup, else sphere searches radius 3.0 then 10.0 (`sub_47D780`) | `thiscall(navWorld, vec4* pos, int meshType, tri* hint, a6, a7, int flags8, a9, a10)` → `tri*`, `retn 20h` | decompile k14, `retn 20h` 0x47E093 (k15), call 0x1A907EF..0x1A90803, `sub_16C1690` (k16) |
| `sub_703090` | z of the triangle plane at (x, y) | `thiscall(tri, float x, float y)` → float in st0, `retn 8` | disasm 0x15E4A77..0x15E4A88, `retn 8` 0x703108 |
| `sub_702DA0` | point-inside-triangle test (2D) with vertical tolerance | `thiscall(tri, vec4* p, float tol)` → bool | decompile k17; `sub_16C1690` calls it with 0.5 |
| `sub_6FD880` / `sub_6FD8C0` | triangle vertices (mesh-local) / centroid | `thiscall(tri, v0*, v1*, v2*)` / `thiscall(tri, vec4* out)` | decompile k17 |
| `sub_6F55B0` | mesh transform of a triangle's mesh: `*(*tri+0x30)+0x60`; byte +0x48 of it = moving mesh (vertices must be transformed) | `thiscall(tri)` | decompile k17, use in `sub_16C1690` |
| **`sub_47EA80`** | **navmesh straight-line check** from `from` to `to`; returns **0 = clear**, non-zero = blocked or invalid | `thiscall(navWorld, int meshType, vec4* from, vec4* to, tri* fromTri, tri* toTri, Err* err /*12 bytes or 0*/, int a8, float a9, int a10, int a11)`, callee cleans **0x28** (10 stack dwords) | disasm k13; call 0x15E4AB3..0x15E4AD8 (`mov ecx,[ebp-4]` = navWorld); `sub_15E4950` sets "clear" when it returns 0 (0x15E4ADD..0x15E4AE7) |
| `sub_47AF60` / `sub_66C0F0` | type != 3 path: revalidates `fromTri` (`*(*tri+0x34) == meshType`, else `sub_47A980(.., 1.75)`), then `sub_66A270` (the actual check, body not read) | | decompile k13/k14 |
| `sub_47D570` | type == 3 (underwater) path | | decompile k13 |

Err (12 bytes): +0 code, +4 byte (-1 on early failures), +8 dword. Codes written in the read code: 3 when the start
triangle is missing (`sub_47AF60`, `sub_66C0F0`), 4 when the end triangle is missing (`sub_47D570`). PS3 DWARF
`NavMeshRayCheckErrorCode` (lead): 0 NoError, 1 InvalidZ, 2 RayCollision, 3 InvalidStartLocation,
4 InvalidEndLocation, 5 PureZRayCheck - consistent with the 3/4 seen on PC.

Mesh type: guards pass 0 (`sub_15E4950`, `sub_16C1690`), `sub_1A904E0` passes 1, the underwater path hard-codes 3.
PS3 DWARF `NavMeshType` (lead): 0 HumanGround, 1 Water, 2 AnimalGround, 3 UnderwaterLayer.

### 2b. Recipes
Snap a point to the walkable surface (guard code `sub_15E4950`):
```
void* nav = cdecl sub_45DD20(world);  if (!nav) skip;
alignas(16) float q[4] = {x, y, z + 0.5f, 0};
void* tri = thiscall sub_47A980(nav, q, 0 /*HumanGround*/, 0, 0, 1.75f, 0);
if (tri) walkZ = thiscall sub_703090(tri, x, y);
```
Nearest walkable triangle when off-mesh: `tri = sub_47DB70(nav, &p, 0, 0, 0, 0, 0, 0, 0)` (as `sub_1A904E0`, with type 0
as in `sub_16C1690`, which passes flags8 = 32). To get a point on it when `sub_702DA0(tri,&p,0.5f)` is false,
`sub_16C1690` takes the closest of the three edge projections (`sub_6FD880` + `sub_1BC9E60`) and transforms by
`sub_6F55B0(tri)` when its +0x48 byte is set - copy that logic or just aim for the centroid (`sub_6FD8C0`).

Can I walk straight from A to B (`sub_15E4950` 0x15E4AB3):
```
uint32_t err[3] = {0};
bool blocked = thiscall sub_47EA80(nav, 0, &a, &b, triA_or_0, triB_or_0, err, 0, 0.5f, 0, 0);
```
(argument order as pushed at 0x15E4AB3..0x15E4AD6: last-pushed first; the float 0.5 is the 8th dword.)

### 2c. Path query (A* between two points)
**UNPROVEN negative** - no synchronous path-query API identified. METHOD: strings (`Pathfinding`, `NavigationPathingUpdate`,
k01): only the Havok job-type label `TtPathfinding Jobs` in the job dispatcher `sub_BA1A70` and the profiler labels in
`sub_663590`; the NPC path object (ctx+8, 0xBC0 bytes, `sub_797EB0`, guard-ai/combat-nav.md) was not opened.
COVERED: `sub_47A980`, `sub_47DB70`, `sub_47EA80` and their callers listed in k12/k15. NAMES: PS3 `PathFinding*`
not grepped in this pass. Practical substitute for the pilot: chain straight-line checks (`sub_47EA80`) between
waypoints, or drive Edward's own NPC-style navigation is out of scope here.

### 2d. Risks
- `sub_47A980` and friends call `sub_6166B0(1)` (not read) and walk shared navmesh arrays; no lock was seen in the
  read code. Thread safety is UNVERIFIED: call from the main-thread hook only.
- NavWorld can be empty (+0x18/+0x24 zero, e.g. on a ship or before streaming): every call returns 0/blocked.
- Edward climbs and the navmesh does not cover roofs/ledges everywhere; a 0 triangle on a roof is not "unwalkable".

### 2e. Cheapest live check
At Edward's feet: `sub_47A980(nav, pos+z0.5, 0, 0, 0, 1.75, 0)` non-zero and `|sub_703090(tri,x,y) - footZ| < 0.2`.
Then `sub_47EA80` from his position to a point 5 m behind a wall: expect non-zero.

---

## 3. Climb / ledge candidates (guidance system)

AC4 does not use an ACU-style candidate tracer. Climbable geometry is authored as **guidance objects** (edges) on
entities. The scan queries the physics broadphase for bodies in a box, collects their guidance edges filtered by a
**subtype bitmask**, and fills a **GuidanceReport**; later stages compute clearance/depth and pick a target.

### 3a. Function table

| VA | role | signature (verified) | how verified |
|---|---|---|---|
| `sub_70E440` / `sub_70E470` | query-box ctor / dtor (0x80 bytes; base `sub_60A850` = GuidanceZone vtable `0x01E58230`, derived vtable `0x01E66DA4`, class name of the derived one UNVERIFIED) | `thiscall(zone)` | decompile k27/k28 |
| **`sub_61D270`** | **scan**: guidance edges of bodies overlapping the zone → report | `thiscall(zone, GuidanceReport* out, World* w, PhysicWorkspace* ws_or_0, int a5, uint32 subtypeMask, bool clearFirst)` → bool, `retn 18h` | decompile k25, `retn 18h` 0x61D33A (k26), call 0x17035C9..0x17035EA |
| `sub_61CE30` | zone AABB via `zone->vt[+0x20]` (`sub_713E70`, body not read), broadphase query of `*(*(World+0x7F4))+0x58` under the PhysicWorld read lock, keeps bodies passing the zone's layer (+0x54) filter, collects their guidance systems | | decompile k26 |
| `sub_60C800` | per guidance system: walks its guidance objects; static/dynamic selected by report+8 (bit 1 / bit 2 vs object byte +46); calls `system->vt[+0x28](ctx{report,mask}, obj, a5)` | | decompile k26 |
| `sub_59FAA0` / `sub_59F9D0` | GuidanceReport ctor (zero, filter = 3) / dtor (frees) | `thiscall(report)` | decompile k25 |
| `sub_5A4320` | move items whose `1 << (item[+0x60] & 0x3F)` is in mask into another report (drops zero-length) | `thiscall(src, GuidanceReport* dst, uint32 mask)` | decompile k25 |
| `sub_59C800` | remove items with zero length or \|dir.z\| > 0.6946584 (steep edges) | `thiscall(report)` | decompile k25 |
| `sub_1BEEB30` | further report filter (`sub_1BDB5A0`, `sub_1BCA4A0`; bodies not read) | `(report)` | decompile k25 |
| `sub_1433480` | AABB of all items' +0x10/+0x20 points | `stdcall(report, vec4* min, vec4* max)` | decompile k23 |
| `sub_16F2930` / `sub_16F29F0` | Human methods (`this` = Human; uses `Human+0x520` and `*(*(Human+0x108)+4)+0x5C` = World) - depth/clearance detection over a report (`sub_1461430` → GuidanceWorkspace cast `sub_5AE790`) | `thiscall(Human, ...)` | decompile k22, callers k23 |
| `sub_16EBF20` | combines the report with the detection results into an output report (selection stage) | | decgrep k28 |
| `sub_1703540` | Human method running the full pipeline: zone from (matrix a6, min a7, max a8) → `sub_61D270(.., 0x2430BA, 1)` → `sub_1BEEB30` → ladders moved out (`sub_5A4320(.., 8)`) → `sub_59C800` → `sub_16F2930` → `sub_16EBF20` → capsule/room tests (`sub_1BEA930`, `sub_16CEF50`) → `sub_16FE320` | | decgrep k24/k27; callers `sub_10CFA90`, `sub_1567660` |
| GuidanceWorkspace `sub_725E90` / `sub_726020` / `sub_72D440` | lower-level volume cast (0xC0 bytes; tasks such as GuidanceWorkspaceCastPlanes ctor `sub_727210`, vtables `0x01E538E4` GuidanceTask / `0x01E5397C` CastPlanes / `0x01E67604` Normals) | | decompile k19/k22 |

### 3b. Data layout
- Zone (0x80, aligned 16): +0x10..+0x40 world matrix (4 rows; `sub_1703540` copies `a6[0..3]`), +0x50 dword 0,
  **+0x54 collision layer for the broadphase filter (ctor default 5)**, **+0x60 local box min, +0x70 local box max**
  (ctor defaults (-1,-1,-1,0) / (1,1,1,0): dwords at 0x1E66980, k28; `sub_1703540` computes `(max.z-min.z)*0.5`).
- GuidanceReport (12 bytes): +0 item ptr, +4 capacity|flags (0x8000 = not owned), **+6 u16 count**, **+8 filter**
  (1 dynamic, 2 static, 3 all - PS3 `GuidanceReportFilter` names, values match the ctor's 3 and the bit tests in
  `sub_60C800`).
- Item, **112 bytes** (stride in `sub_5A4320`, `sub_1433480`, `sub_59C800`): **+0x10 edge point A, +0x20 edge point B**
  (vec4), **+0x60 byte: low 6 bits = subtype**. +0x30 / +0x40 are vec4s that `sub_5AE790` reads per item (likely the
  two side normals - UNVERIFIED); +0x5C is read as a pointer per item in `sub_5AF950` (UNVERIFIED meaning).
- Subtype (PS3 DWARF `GuidanceObjectSubType`, lead): 1 LedgeGrab, 2 Beam, 3 Ladder, 4 Pole, 5 Rope, 6 Surface,
  7 Kiosk, 12 HayStack, 13 LedgeGrabHandsOnly, 16 Parallel, 17 HorizontalParallel, 18 LedgeGrabPole, 19 PassOver,
  21 HorizontalRope, 22 LedgeLookDown. Structural support that the mask is `1 << subtype`: `sub_1703540` passes
  0x2430BA = bits {1,3,4,5,7,12,13,18,21} and then moves bit 3 (value 8) out as "ladder"; `sub_1144310` passes
  0x2410B2 = the same set minus 3 and 13. Beams (2) are not in either mask (the Human has a separate beam report,
  `BeamDetector`, not traced).

### 3c. Recipe: climbable edges in a box around Edward
```
alignas(16) uint8_t zone[0x80];   thiscall sub_70E440(zone);
// +0x10..+0x40: rows = Edward's world matrix (or identity rows + position row); +0x60 = (-3,-3,-1,0); +0x70 = (3,3,4,0)
uint8_t rep[12];                  thiscall sub_59FAA0(rep);
World* w = *(World**)(edward + 0x5C);
void*  ws = thiscall sub_5225F0(edward);           // as 0x17035C4; 0 is also accepted (world broadphase)
thiscall sub_61D270(zone, rep, w, ws, 1, 0x2430BA, 1);
for i < *(uint16_t*)(rep+6): item = *(uint8_t**)rep + 112*i;  A = item+0x10; B = item+0x20; sub = item[0x60] & 0x3F;
thiscall sub_59F9D0(rep);         thiscall sub_70E470(zone);
```
The zone's +0x54 layer stays at the ctor's 5 here, exactly as in `sub_1703540` (it never writes +0x54). Whether the
matrix rows are row-major position-last like Entity transforms: `sub_1703540` copies the caller's 4 vec4s
unchanged - UNVERIFIED which caller layout; use Edward's transform node matrix (guard-ai `sub_6BC3A0` convention).

### 3d. What is NOT established (UNPROVEN)
- **The player's own chosen target** (which edge Edward will grab and the score) is not located. METHOD: followed the
  report pipeline into `sub_16F2930` / `sub_16EBF20` only by grep-decompile; the HumanClimbing/HumanLedge contexts,
  `AC2MainBehaviorClimbingTargetTracker` (vtable 0x02697BE8, size 0x170, slots listed in k18) and the
  ClimbingTargetManager were not decompiled. COVERED: the 9 callers of `sub_727210`, the 5 of `sub_72D440`, the 47 of
  `sub_61D270` were **listed** (k19/k22/k25), only `sub_1703540` and `sub_16FDB30` read. NAMES: PS3
  `ClimbingGuidanceData::GetGuidanceReportFromTargetingData`, `GuidanceReport::GetClosestObjectInDirection`,
  `ClimbingTargetManager::DetectHands` not matched on PC.
- Meaning of `sub_61D270` arg a5 (=1 at every read call site) and of the `sub_16F2930` float pair (1.0, -0.1).
- Which of the 47 `sub_61D270` callers run for the **player** each frame (the 0x16Fxxxx Human methods
  `sub_16F4C40`, `sub_16FB6D0`, `sub_16FBB60`, `sub_16FEAE0`, `sub_16FF490` are the first to read).

### 3e. Risks
- `sub_61CE30` takes the PhysicWorld read lock (same rule as the ray cast) and allocates (report growth via
  `sub_A09AB0`, temp arrays freed through `dword_2AC40F0`): main thread only, free with `sub_59F9D0`.
- The report items are copies (`sub_45B230` is a plain 112-byte copy) - no references held, unlike ray hits.

### 3f. Cheapest live check
Box ±3 m around Edward standing under a ledge he can grab: PASS = count > 0 and at least one item with subtype 1
whose A/B z lies 1.5-3 m above his feet. Then a box in open water: count 0.

---

## Summary of confidence
| need | function | static confidence | live |
|---|---|---|---|
| ray A→B | `sub_630600` (+ ctor `sub_4C6380`/`sub_4219A0`, dtor `sub_4212A0`, filter `sub_620E40`) | high: signature, ret size, object and hit layout all read | not run |
| ground height | `sub_47EC30` | high | not run |
| sphere cast | `sub_69B240` / `sub_532690` | medium: cast and helper read, LinearCast ctor missing | not run |
| navmesh point | `sub_47A980` + `sub_703090`; nearest `sub_47DB70` | high for the call shape; mesh type values are a DWARF lead | not run |
| navmesh line | `sub_47EA80` | high for convention and 0 = clear; inner check `sub_66A270` not read | not run |
| path A* | none | UNPROVEN | - |
| climbable edges | `sub_61D270` + report layout | medium-high: signature/ret verified, item layout partly; subtype names are a lead | not run |
| chosen climb target | not found | UNPROVEN | - |
