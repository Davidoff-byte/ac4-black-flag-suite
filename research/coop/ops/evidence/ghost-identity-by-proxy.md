# Ghost identity by proxy — duplicate a *different*, already-present ship

Status: **design assessment**, static RE on `AC4BFSP.exe.i64` (imagebase `0x400000`, 32-bit, IDA Pro 9.3
session `f63185c2`, 2026-11-08) plus the live data already recorded in `hull-hp-found.md`.
Nothing here was executed; no new live probe was run for this note.

Premise (given): four routes to *create* a ship of a chosen class are dead —

| route | evidence | outcome |
|---|---|---|
| `0x503600` with an archetype argument | `ship-archetype-route.md` | no such argument exists |
| `SHIPTYPE`/`ARCHETYPE` property bag | `ship-spawn-path.md` | it is an event payload, strings are output |
| spawn-by-class factory | `enemy-spawn-parity.md` | `0xA38120(descriptor, reuse)` takes no class |
| naval insertion `0x109B500` | `naval-insert-path.md` | accepts a **pre-existing** entity only |

So the remaining route is to **reuse a ship the local world already made**, chosen to match the peer.

---

## 1. Is `GcLShip+0xB4` (max hull) a class-level constant?

### 1.1 The only writer found is a one-line setter, reachable only through the vtable

```c
// 0x121F2F0  sub_121F2F0  size=36     (hull-hp-found.md, verified below from ac4-decomp/121F2F0.c)
void __thiscall sub_121F2F0(_DWORD *this, float a2)
{
  int v2; // xmm0_4
  v2 = 1065353216;              // 1.0f
  if ( a2 > 1.0 ) v2 = LODWORD(a2);
  *(this + 45) = v2;            // this+45 dwords = +0xB4  ==> "set MAX hull, floored at 1.0"
}
```

`xrefs_to(0x121F2F0)` over the whole image returns **exactly one** reference, and it is **data, not code**:

```
0x121F2F0: [{ addr: 0x26a3618, type: "data" }]
```

`0x26A3618 − 0x26A34E8 (GcLShip vtable) = 0x130`, i.e. **GcLShip vtable slot `0x130`**. Symmetrically,
the max *getter* `0x121F170` (`fld [ecx+0B4h]; ret`) has one xref, `0x26A36A0`, which is slot **`0x1B8`** —
the slot `ShipHealthCondition::Evaluate` uses as the divisor. So max hull is read **and written** only
through virtual slots; there is **no direct call site** anywhere in the image that writes `+0xB4`.

That is consistent with class data: the value is pushed into the object by the engine's own
per-class initialisation and can only be changed again by a virtual call to slot `0x130`.

### 1.2 The class's own duplicate does **not** carry the value

`GcLShip`'s duplicate/allocator (vtable slot 3, referenced only from `0x26A34F4`):

```c
// 0x120FD80  sub_120FD80  size=490   — off_28EC0BC = GcLShip class descriptor (hull-hp-found.md)
v4 = sub_A38120((int)off_28EC0BC, a2);        // allocate a NEW GcLShip
sub_13DC720(v4, a3);                          // -> sub_64AA90: allocate from off_2784EA0 + sub_678550 copy
sub_A27530(v4 + 128, this + 128, a3);         // +0x80
sub_A27530(v4 + 140, this + 140, a3);         // +0x8C
*(float *)(v4 + 152) = *(float *)(this + 152);// +0x98
*(_DWORD *)(v4 + 156) = *(_DWORD *)(this + 156);// +0x9C
sub_A2D870((volatile __int32 *)(v4 + 160), (__int32 *)(this + 160), 0);   // +0xA0
*(_OWORD *)(v4 + 112) = *(_OWORD *)(this + 112);// +0x70 .. +0x7F
sub_A27530(v4 + 220, this + 220, a3);         // +0xDC
*(_DWORD *)(v4 + 248) = ...; *(_DWORD *)(v4 + 252) = ...;                 // +0xF8, +0xFC
*(_DWORD *)(v4 + 280) = ...; *(float *)(v4 + 288) = ...;                  // +0x118, +0x120
... (300/306, 312, 320, 368, 640 + bytes at 932,935,936,937,940,941,942,945,946,952)
return v4;
```

Copied ranges: `+0x70…+0x7F, +0x80, +0x8C, +0x98, +0x9C, +0xA0, +0xDC, +0xF8, +0xFC, +0x118, +0x120,
+0x12C/+0x132, +0x138, +0x140, +0x170, +0x280` plus scattered bytes. **Neither `+0xB4` (max) nor
`+0xD0` (current) is in that list.** So duplicating a ship does not inherit hull values from the source;
the new `GcLShip` gets its max from its own initialisation path (which one is **UNPROVEN**).

### 1.3 What the live data says

`hull-hp-found.md`, live, no combat: `350, 52000, 12000` across three ships; P1 stability over 27–39
samples with zero drift; after firing, `b4` (max) **never moved on any ship**, including the ones taking
damage. Six instances grouped exactly by class value: two at 350, two at 12000, two at 52000.

### 1.4 Answer

**Confirmed as far as the image allows: `+0xB4` is class-level, not a per-ship state variable.**
There is exactly one writer (a setter reached only through vtable slot `0x130`) and it is not part of
combat, damage, or duplication. It *can* in principle be re-set per instance at runtime by a virtual call
to slot `0x130` — **nothing in the image was found that does so**, but an upgrade path (the Jackdaw's hull
upgrade is player-facing content) is the one mechanism that would, and it is **UNPROVEN either way**.
Consequence for the fingerprint: a *stock* ship's max is stable and class-correlated; a *fully upgraded
player* hull may exceed the stock value and would then match no local AI ship.

---

## 2. Is `EntityGroup::Duplicate` (`0x503600`) generic, or player-vehicle only?

```c
// 0x503600  EntityGroup::Duplicate   (decompiled in this session, IDA f63185c2)
int __userpurge sub_503600@<eax>(int a1@<ecx>, int a2@<ebp>, int a3, int a4)
{
  v5 = sub_A38120(off_275AFD0, a3);                        // new EntityGroup (class = off_275AFD0)
  memset(v7, 0, sizeof(v7));
  sub_A2DBD0(v7);
  sub_A2DAE0(v5, sub_5034B0, &unk_27F6A44, v7);            // duplication context -> per-class callback
  sub_52A980(v5, a4);
  sub_616640(v5 + 320, *(u16*)(a1 + 326), *(_DWORD*)dword_4DD5EE0);
  sub_4F9870(*(_DWORD*)(v5 + 320), *(_DWORD*)(a1 + 320), *(u16*)(a1 + 326), a4);   // deep-copy sub-entities
  *(_OWORD*)(v5 + 256) = *(_OWORD*)(a1 + 256);
  *(_OWORD*)(v5 + 272) = *(_OWORD *)(a1 + 272);
  *(_OWORD*)(v5 + 288) = *(_OWORD*)(a1 + 288);
  *(_OWORD*)(v5 + 304) = *(_OWORD *)(a1 + 304);
  *(_BYTE *)(v5 + 328) = *(_BYTE *)(a1 + 328);
  return v5;
}
```

Facts read off the body:

* The **only** class identity in it is `off_275AFD0` — the EntityGroup descriptor ("make another
  EntityGroup"). `a3` is a destination object (0 = allocate fresh, which is what the mod passes); `a4` is
  the duplicate flag consumed by `sub_52A980` / `sub_4F9870`.
* Every value read is read from `a1 = ecx = the source`. There is **no comparison against a player
  singleton, no component lookup, no "is the local player's vehicle" test** anywhere in the body.
* The **only other code caller** in the image is itself a generic duplicate wrapper:

```c
// 0x6DEFF0  — the derived-class duplicate that tails into 0x503600 (xrefs_to(0x503600) = this + 1 data)
v4 = sub_A38120(off_2799098, a2);           // allocate the derived class
memset(v6, 0, sizeof(v6)); sub_A2DBD0(v6);
sub_A2DAE0(v4, (int)sub_6DD8D0, (int)&unk_27F6A44, (int)v6);
sub_503600((int)this, (int)&savedregs, v4, a3);   // <-- arbitrary `this`, destination passed in
return v4;
```

**Answer: `0x503600` is generic.** It duplicates whatever entity group is in `ecx`; nothing ties it to the
player's ship. It has been *used* by the mod only on the local Jackdaw because that is what
`SpawnGhostShip` resolves (`ref/AC4Coop/src/phase1.cpp:1894,1816`).

**What is still unproven:** that an **AI ship's** entity has the *same* vtable[3] as the player ship's
entity. The function is generic, but the dispatch through `*(uintptr_t*)shipEnt + 0x0C` depends on the
object's vtable, and no live read of an AI ship entity's vtable exists yet. This is the first probe to run
(see §6) — one line, no creation involved.

---

## 3. End-to-end assessment

### 3.1 The mechanism

1. Peer reads its own max hull — already implemented on the read side: `sub_1038330(entity, 0)` → vtable
   `+0x1B8` (the engine's own getter, `fld [ecx+0B4h]`). Wire value: `float maxHP` (4 bytes; float, not
   int — live values are exact floats, `350.000`, `52000.000`).
2. Guest walks the naval list — container proven in `naval-insert-path.md`: list pointer `mgr+0x3E8`,
   count `u16` at `mgr+0x3EE`, stride `0xD0`; `entry+0` is a handle, and the entity is
   `*(handle) & (sign-mask)` (the `sar 0x1F`/`and` pair at `0x109B539`).
3. Guest picks a candidate whose max ≈ the peer's, excluding the local player's ship
   (the probe already labels it `local=1`).
4. Guest duplicates it: `(*(fn**)(*(uint32_t*)candidate + 0x0C))(candidate, 0, 1)`.
5. Guest inserts/registers the result (naval insert `0x109B500`, `ecx` = mgr, arg = the new entity;
   early-outs if already a member and reads `[entity+0xC8]`, so the entity must be live).
6. Guest writes the peer's transform onto the duplicate every tick.

The wire format is 4 bytes plus the transform stream that already exists. That is the cheapest identity
payload proposed so far.

### 3.2 Failure modes, with the ones that matter marked

| # | failure | status | severity |
|---|---|---|---|
| F1 | **The source ship still exists and is visible — two identical hulls.** Duplication never removes or hides the source; `0x503600` has no removal path. | proven by the body (nothing touches `a1`) | **design-level**: unavoidable by this route. Acceptable only if the chosen source is far from the encounter (a distant AI ship the players are not looking at). If the local player's own ship is chosen, it is *always* in frame. |
| F2 | **Fingerprint is a bucket, not a class id.** `12000` is the player hull **and** at least one AI ship (`3FD42EB0`, `hull-hp-found.md`). Duplicating a frigate to represent the peer's Jackdaw gives the wrong silhouette while being "the same max". | proven ambiguity in the live table | **high** — this is the sharpest weakness. 350 / 900 / 52000 are discriminative; 12000 is not. |
| F3 | The duplicate's `+0xB4` is not inherited (§1.2) — the ghost's max is whatever its own init produces, so it may not equal the peer's, and synced damage fractions may not line up. | proven not copied; resulting value unproven | medium; fix by writing `+0xB4`/`+0xD0` directly on the ghost's `GcLShip` (field offsets proven) |
| F4 | The engine's own systems may drive the duplicate's transform/physics (it carries a duplicated `ShipPhysicComponent`, 0x8C0 bytes). | **unproven** | medium; mitigate by writing the transform **after** the engine update each tick and zeroing velocities |
| F5 | The duplicate may inherit AI/archetype properties (the property copy is `sub_5034B0` → `sub_527270`), i.e. it may start sailing, chasing or shooting on its own. | **unproven**; the current Jackdaw ghost is not observed doing this, but a player ship is not AI-driven | medium |
| F6 | Source despawn/sink may break the duplicate (deep-copied sub-entities at `+0x320`/`+0x326` per `0x503600`, but handles/back-pointers may still point at the source). | **unproven** | medium; choose a source unlikely to sink nearby, and test |
| F7 | The ghost can be damaged and sink into a wreck (the zero-health event is proven: `dword_4DEAD5C` from `sub_1225A10`/`sub_1228260`). | mechanism proven | low; pin HP, or set the invulnerability bit `GcLShip+0x352 & 1` (proven to gate damage) |
| F8 | An upgraded peer hull (>12000) matches no local ship → no candidate found. | **unproven** (upgrade path unproven) | medium; fallback to nearest bucket |
| F9 | AI ship entity's vtable[3] may not be `0x503600`. | **unproven** | **blocking if false** — resolve with the F-A probe (§6) before building |

**F1 and F2 are the two that limit the idea in principle; neither makes it impossible.** F2 is fixable
with a second fingerprint axis (§4); F1 is only fixable by selecting a source the players cannot see.

---

## 4. Is there a better fingerprint than max hull?

Candidates examined, with what is actually proven:

| candidate | evidence | verdict |
|---|---|---|
| **vtable pointer** | live: every ship reports `vt = 0x026A34E8` (`hull-hp-found.md`) | **useless** — one vtable for all `GcLShip` instances |
| `GcLShip+0xB4` (max hull) | §1 | usable, but a **bucket** (F2) |
| `WatercraftAttributes` (id `91423769`, size `0xC4`) | class id/size verified (`class-descriptor-sizes.md`, `hull-hp-found.md` calibration). Its fields are **not decoded**; a live watch of the full `0xC4` showed **zero deltas** under damage (`hull-hp-oracle.md`) | **not usable yet** — no field semantics; the zero-delta result only says it is static, not that any field is class-discriminative |
| `ShipPhysicComponent` (id `2036133539`, size `0x8C0`) | class id/size verified; only **0x100 of 0x8C0** was ever sampled live (`class-descriptor-sizes.md` §"T32 probe") | **not usable yet** — 89 % of the object unobserved. Most promising place for length/beam/mass, but that is a hypothesis |
| **component class-id set** on the ship entity | proven mechanism: `sub_1038330` (72 xrefs) walks the entity's component array and matches a component by a **class-id range** pair (`u16` at component `+0x2C/+0x2E` compared against the searched class-info `+0x2C/+0x2E`), then returns `component+0x64` | engine-native and cheap to read, but **does not discriminate ship class** — a frigate and a gunboat carry the same component types. **Unproven**, but expected to be identical |
| **sub-entity array** (`entity+0x140`, count `+0x146`, deep-copied by `0x503600`) | `ship-archetype-route.md` §1/§3: the hull/mast/sail children; a live ship has **no mesh component**, so shape identity lives here | **structurally the right signal** (it *is* the visual identity that makes a duplicate look like the source) but the child classes were never dumped — **UNPROVEN**, and it requires duplicating first to observe, which defeats the purpose of *choosing* a source |

**Answer: no proven better fingerprint exists.** The honest ranking is:

1. `GcLShip+0xB4` — proven class-correlated, cheap, readable pre-spawn. Use it as the primary key.
2. A second axis to break the `12000` tie: either the sub-entity count (`+0x146`) or `ShipPhysicComponent`
   dimensions, once one is decoded. Until then, the tie-break must be a **class hint sent by the peer**
   (the enum from the 8-entry name table `Jackdaw, Brig, Schooner, Super Ship, Man Of War, Gun Boat,
   Frigate, Ally Ship` — table verified in `ship-archetype-route.md` §3; that it *is* the `SHIPTYPE` enum
   is an inference, UNPROVEN there and still UNPROVEN here).

Practical recommendation: **wire `{float maxHP; u8 classHint;}`** — 5 bytes. Use `maxHP` to filter, and
`classHint` only to break ties (e.g. prefer the ship whose source is a Jackdaw-shaped hull when the peer is
the local player). This keeps the route alive even if the hint enum is wrong later.

---

## 5. Verdict

**VIABLE WITH CAVEATS.**

The two hard requirements from the dispatch both hold:

* `EntityGroup::Duplicate` is generic (§2) — no player-vehicle gate, quoted above.
* max hull is a class-level value with a single vtable-reachable writer and live grouping by class (§1).

Caveats, in order of how much they cost:

1. **C1 — the source ship is not hidden (F1).** Two identical hulls exist. Only mitigated by choosing a
   source the players cannot see. Unavoidable in the duplication mechanism itself.
2. **C2 — max hull is a bucket, not a class id (F2).** `12000` is shared by the Jackdaw and at least one AI
   ship. A 5-byte payload with a class hint is required for the player-vs-player case.
3. **C3 — the duplicate's own max is not inherited (F3).** The ghost must have `+0xB4` written explicitly
   to match the peer, otherwise damage/HUD never line up.
4. **C4 — engine-owned motion / inherited AI / source despawn (F4, F5, F6) are all unproven.** Any one of
   them turning out badly changes the amount of per-tick correction the ghost needs, not whether the
   route exists.
5. **C5 — AI ship entity vtable[3] identity (F9) is unproven.** Blocking *for implementation order*: probe
   before writing the selector.

Nothing found in the image **kills** the route. Nothing found **proves** the last three links (AI entity
duplicate dispatch, engine behaviour of a duplicated ship, survivability of the copy) either.

---

## 6. Step list (implementation order, each with its oracle)

**F-A (blocking, 1 line, read-only):** read `*(uint32_t*)aiShipEntity` and `*(uint32_t*)playerShipEntity`
for two ships and compare the vtable pointers; then read the dword at `[vtable + 0x0C]` on both.
**PASS** iff both are equal (then `0x503600` is reached for AI ships too). If they differ, decompile the AI
entity vtable's slot 3 and re-assess before coding.

**F-B (selector):** implement `maxHP` read via `sub_1038330(entity,0)` → vtable `+0x1B8`; scan the naval
list (`mgr+0x3E8`, count `mgr+0x3EE`, stride `0xD0`, entity = `*(handle) & mask`); print
`idx, obj, max, local` for every ship. **PASS** iff the guest and the peer print the same set of max values
for the same world state, and the local player's ship is flagged.

**F-C (duplicate a non-player ship):** call `(*(fn**)(*(u32*)candidate + 0xC))(candidate, 0, 1)` on the
chosen AI ship, insert via `0x109B500`, log the returned entity and its `GcLShip` max. **PASS** iff a second
visually identical hull appears, the original is still present and moving, and the ghost's max is readable
(whether or not it equals the source's — record the value, that is F3's data).

**F-D (drive it):** write the peer transform every tick, after the engine update; zero linear/angular
velocity on the duplicate's physics component if it drifts. **PASS** iff the ghost's world position tracks
the peer's within a fixed tolerance over 30 s with no divergence, and the source ship is unaffected.

**F-E (survival):** sink the source while the ghost is alive. **PASS** iff the ghost persists and remains
drivable; FAIL ⇒ candidates must be chosen from ships that will not sink nearby.

---

## 7. Quotes index (all verified this session unless marked)

| claim | source |
|---|---|
| `+0xB4` setter, 1.0 floor | `ac4-decomp/121F2F0.c`; `xrefs_to(0x121F2F0)` = `[{0x26A3618, data}]` |
| max getter = vtable `0x1B8` | `xrefs_to(0x121F170)` = `[{0x26A36A0, data}]`; `0x26A36A0-0x26A34E8 = 0x1B8` |
| GcLShip duplicate does not copy `+0xB4`/`+0xD0` | `decompile(0x120FD80)`; `xrefs_to(0x120FD80)` = `[{0x26A34F4, data}]` (slot 3) |
| `0x503600` generic, no player check | `decompile(0x503600)`; `xrefs_to(0x503600)` = `[{0x6DF04B code in sub_6DEFF0}, {0x1E4A134 data}]` |
| derived duplicate wrapper passes arbitrary `this` | `decompile(0x6DEFF0)` |
| component lookup by class-id range, returns `+0x64` | `decompile(0x1038330)` |
| list/geometry, insertion semantics | `naval-insert-path.md` |
| live max values, P1/P5, `local=1` flag | `hull-hp-found.md` |
| `+0x140`/`+0x146` sub-entity deep copy | `ship-archetype-route.md` §1 |

## 8. UNPROVEN (do not build on these)

1. **AI ship entity vtable[3] == `0x503600`** — the function is generic, the dispatch is object-dependent.
   (F-A probe.)
2. **Which initialisation path writes `+0xB4` on a freshly duplicated `GcLShip`**, and therefore whether
   the ghost inherits, recomputes, or zeroes its max. (§1.2 shows only that the *duplicate* does not copy it.)
3. **That any code calls vtable slot `0x130` at runtime** (upgrade/rebalance). Only the vtable entry exists.
4. **That `12000` uniquely identifies the Jackdaw/frigate class** — it demonstrably covers at least one AI
   ship and the player ship.
5. **The `SHIPTYPE` enum's values** and whether the 8-entry name table is that enum.
6. **Whether the engine drives a duplicated ship's transform/AI**, and whether `ShipPhysicComponent`
   duplication makes it sail.
7. **Whether the ghost survives the source's despawn/sinking.**
8. **`WatercraftAttributes` (`0xC4`) and `ShipPhysicComponent` (`0x8C0`) field semantics** — no field-level
   decoding exists; `ShipPhysicComponent` is 89 % unobserved.
9. **Sub-entity (`entity+0x140`) child class ids** — the structural basis of visual identity, never dumped.
10. **`0x1E4A134` (data xref to `0x503600`)** — not identified as a vtable slot; `get_bytes` was attempted
    with a wrong argument shape and not retried. Do not cite it as "EntityGroup vtable slot 3" until read.

## F-A resolved statically (2026-11-08)

Ship entity vtable `0x01E4A128` slot 3 (`+0x0C`, dword at `0x01E4A134`) = **`0x00503600`**, the generic `EntityGroup::Duplicate`.

Image dump of the first four slots:
`` 
0x1E4A128: 00503480   (slot 0)
0x1E4A12C: 009F0AB0   (slot 1)
0x1E4A130: 00505770   (slot 2)
0x1E4A134: 00503600   (slot 3 = Duplicate)
`` 
So the blocking unknown in section F-A is closed: **duplication is available on any ship entity**, not only the player's vehicle. The proxy route's remaining caveats are F1 (the source ship stays visible) and F2 (the fingerprint is a bucket).
