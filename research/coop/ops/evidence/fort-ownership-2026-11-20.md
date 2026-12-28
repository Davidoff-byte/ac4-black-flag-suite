# Fort ownership — who constructs a `GcLNavalFort`, and what holds it (2026-11-20)

> **Superseded in part (2026-11-20, later pass):** the verdict in §3/§6 (*enumerate a fort through its
> entity's component array*) is wrong — see `fort-enumeration-2-2026-11-20.md` §0/§1: the engine's only
> fort resolution is `sub_11D9380(entity,0)` -> the entity's `GameplayCoordinatorComponent` ->
> `(comp+0xC)->vtbl[3]()->+0x64`. The §5 advice to compare the `+0x2C/+0x2E` descriptor pair is unsafe
> (that pair is an unbounded containment range in the shipped image). §1/§2 facts stand.

**Binary:** `ref/ida/AC4BFSP.exe.i64`, imagebase `0x400000`, pin `cddbc41`.
**IDA session this pass:** `76c16012` (`idb_open` → `idb_close(save=true)`).
**Static only.** No build, no game run, nothing in `ref/AC4Coop*` touched.

**Verdict first:** **(A) a fort is an entity-attached object; enumerate it through the entity's
component array, comparing each component's class descriptor to `0x02A18520`.** It is *not* created
by any bespoke spawner (there is none), and the class's own `GetClassDescriptor` slot proves it
participates in the entity component protocol. The live probe's zero hits for **both**
`GcLNavalFort` *and* `FortTowerManager` is therefore a property of the probe's key, not evidence
that forts live outside the entity manager — `FortTowerManager` is a `Component` and cannot have
another home. Details and the exact call are in §6.

---

## 1. The class descriptor — byte-verified

`0x02A18520` (read directly):

| off | value | meaning |
|---|---|---|
| `+0x00` | `0x02A17D60` | reflected-field table pointer (its `+0x04` is `0xDB79965D` = crc `"Self"`) |
| `+0x0C` | `0x026FAF88` | name string → `"GcLNavalFort"` (0 xrefs; the registry is hash-keyed) |
| `+0x10` | `0x7FE3107E` | base hash → dictionary: **`GcLAbstract`** |
| `+0x14` | `0xDFC871B8` | class hash → dictionary: **`GcLNavalFort`** |
| `+0x18` | `0x000003D8` | instance size |
| `+0x2C` / `+0x2E` | `0x7FFF` / `0x7FFF` | component-lookup key pair — **unset sentinel** (see §5) |
| `+0x30` | `0x0189FD00` | constructor thunk (used by the generic factory, §2) |
| `+0x44` | `0x014E52F0` | second function slot |
| `+0x48` | `0x00A27040` | third function slot |
| `+0x4C` | `0x3E` (62) | reflected property count (matches `cidump`: `ndesc 62`) |
| `+0x50` | `8` | alignment/stride marker |

Raw: `60 7d a1 02 00 00 00 00 00 00 00 00 88 af 6f 02 7e 10 e3 7f b8 71 c8 df d8 03 00 00 …`

**Structural fact that decides §3:** `GcLNavalFort`'s base hash is `GcLAbstract` (`0x7FE3107E`) —
the *same* base as `GcLNavalTowerACGA`. It is **not** `Component` (`0xCB0F23F4`), which is
`FortTowerManager`'s base. So "is it a Component" is the wrong test; the right test is whether it
implements the component protocol (§4).

`py -3.14 ops/tools/known.py` resolved: `0x7FE3107E`→`GcLAbstract`, `0xDFC871B8`→`GcLNavalFort`,
`0xCB0F23F4`→`Component`, `0x6628AE0E`→`MapIcon`.

## 2. Q1 — who constructs a `GcLNavalFort`

The generic constructor is real and now fully decoded:

```c
// 0x00A38120  int sub_A38120(int classInfo, int existing) {
//   if (existing) return existing;
//   v3 = *(classInfo + 0x18);                      // 0x3D8 for the fort
//   v4 = sub_A085B0(v3, *(BYTE*)(classInfo+0x58) & 0x7F, dword_4DD5EE0);  // allocator
//   v5 = sub_4061F0(v3, 1, v4);                    // construct block
//   (*(void (**)(int))(classInfo + 0x30))(v5);     // <-- per-class ctor, descriptor+0x30
//   return v5; }
```

`*(0x02A18520 + 0x30)` = `0x0189FD00`, which is a thunk
(`55 8B EC 8B 4D 08 5D E9 B4 CD FF FF`, i.e. `mov ecx,[ebp+8]; pop ebp; jmp` +rel32) →
**`0x189CAC0` = `GcLNavalFort::ctor`** (`define_func` → `0x189cac0..0x189cfa8`, 211 instructions;
`decompile` still fails at `0x189cad5` = frame mismatch, so it was read with `disasm` per rule 2).

First instructions of the ctor, quoting the instruction not the annotation:

```
189cac4  call sub_648E20                        ; base ctor (GcLAbstract)
189cacc  lea  ecx, [esi+64h]
189cacf  mov  dword ptr [esi], offset off_26FD400   ; <-- GcLNavalFort vtable
189cada  xorps xmm0, xmm0
189cadd  mov  dword ptr [esi+6Ch], offset dword_4DD5F8C
189ce10  mov  [esi+60h], ebx                    ; ebx=0 -> Self zeroed in the ctor
```

Base ctor `sub_648E20`: `call sub_9FDDB0; mov dword ptr [esi], off_1E5BAC0; mov [esi+5Ch], 0`.

**Every reference to the descriptor in the whole image** (`find_bytes "20 85 A1 02"` → exactly
**1** hit, `0x2A12C4C`; that slot is what `sub_18A2030` passes to the factory):

| site | what it does |
|---|---|
| `0x18770C0` (6 B) | `return off_2A12C4C;` — the class's **descriptor getter**; the same function is **vtable slot 5** of the fort (`0x026FD414` = `0x18770C0`, verified with `get_int u32le`) |
| `0x18A2030` (`0x579`) | the **copy/clone ctor**: `v5 = sub_A38120((int)off_2A12C4C, a2)` at `0x18A204F`, then copies ~all 62 fields from `this` to `v5` and returns it. Its **only** xref is a data ref at `0x026FD40C` — **vtable slot 3** (`Clone`) |
| `0x1A6C345` (in `sub_1A66EA0`, `0xD210`) | `mov ecx, off_2A12C4C` in a run of descriptor loads (`off_2A15F5C`, `off_2A6DC6C`, `off_2A12C4C`, `off_288C7E0`, `off_29A23C4`, …) — a **class registration / descriptor table init**, not an instance spawn |

`find_bytes "b8 71 c8 df"` (the class hash) → 3 hits only: `0x2A12C24` and `0x2A12D18` (records
in the hash→class registry around `0x2A12C00`), and `0x2A18534` (the descriptor's own `+0x14`).

**Conclusion for Q1:** there is **no bespoke "spawn a fort" function in `AC4BFSP.exe`.** A fort
instance is produced either by (a) the virtual `Clone` (`sub_18A2030` → factory → ctor) or (b) the
reflection/archetype deserialiser resolving the class **hash `0xDFC871B8`** through the registry
record at `0x2A12C24` and then calling `sub_A38120(descriptor,0)`/`sub_A385C0` generically. That is
why a "who passes this class-info" search yields three sites and none of them is a world spawner.

```
CLAIM:   no bespoke GcLNavalFort spawner exists in SP code.
METHOD:  find_bytes(imm32 "20 85 A1 02") whole image -> 1 hit (0x2A12C4C);
         xrefs_to 0x2A12C4C -> 3; xrefs_to 0x18A2030 -> 1 (vtable slot 3);
         find_bytes(class hash "b8 71 c8 df") -> 3 (2 registry records + descriptor).
COVERED: whole image, immediate-push/mov encoding of the descriptor AND of the class hash.
         NOT covered: a descriptor obtained by hash at runtime from the registry table
         (that is exactly the path a data-driven spawn takes, and it leaves no literal).
NAMES:   n/a (byte sweep). `*Fort*` named functions = 0 (rule 5: proves a name is absent only).
VERDICT: NEGATIVE for a literal-referencing spawner; the descriptor-constant path is closed.
```

## 3. Q3 — is a fort an entity at all?

Three independent facts, all byte-verified:

1. **`GcLNavalFort+0x60` = `ObjectPtr Self`, reflected type `cls=Entity`** (`cidump`:
   `0 - +0x60 ObjectPtr Self [DB79965D] cls=Entity`). The object holds a pointer to its owning
   entity, and the ctor zeroes it (`0x189CE10 mov [esi+60h], ebx`) — i.e. it is filled in later by
   whatever attaches the object (the standard owner-pointer pattern for an attached component).
2. **It implements the component protocol.** Vtable `0x026FD400`, slot 5 at `0x026FD414` =
   `0x18770C0` = `return off_2A12C4C` = returns `0x02A18520`. `Entity::GetComponent` identifies
   components *solely* through that slot (it never inspects the vtable pointer or the class hash).
3. **It has no other owner field and no manager array was found.** `FortTowerManager` (base
   `Component`, `0xF0`) holds the *towers* (`+0x2C SmallArray<ObjectPtr> RuntimeTowers
   cls=GcLNavalTowerACGA`), plus `FortIsDestroyed +0x83`, `NumPlayerCannonballsHitFort +0x3C` — it
   is the fort entity's tower brain, not a container of forts. `MapIconFort` (`0x60`, base
   `MapIcon 0x6628AE0E`) has **1 descriptor, 0 reflected properties** — it cannot hold a fort
   reference.

So a fort is **not** a standalone world object like a tower (towers *are* manager-held:
`FortTowerManager+0x2C`), and it is **not** a `Component`-subclass either. It is a `GcL*` object
attached to an entity, reachable through that entity's component array.

## 4. Q2/Q5 — how the game finds a component (and why the probe saw zero)

```
Entity::GetComponent(entity*, key*)           0x005200C0  (200+ callers; xref_count capped at
                                                           limit=200 — rule 10)
  └─ sub_520020(entity, key, &out)            0x00520020
       ├─ sub_519E40(begin, end, &out, key, 0) 0x00519E40  binary search over
       │                                                   [entity+0x60, entity+0x60+4*(u16)entity[0x66])
       │     └─ element->vtable[5]()  -> class descriptor
       │        sub_512390(desc, key)          0x00512390  comparator
       └─ validates key/desc id pair, returns *found  (0 = not found sentinel)
```

Instruction quotes:

```
5200d0  call sub_520020
5200e5  cmp  [esp+..], [this+60h] + 4*(u16)[this+66h] ; end-of-array sentinel
5200e7  mov  eax, [found]                              ; the component pointer
519e6c  call dword ptr [ [elem] + 14h ]                ; slot 5 -> GetClassDescriptor
```

**The key is a class descriptor pointer, never a vtable and never a class hash** — every small
wrapper passes a getter result:

```
sub_481F30:  v2 = sub_7357E0();  return sub_5200C0(this, v2);   // sub_7357E0 = return off_27A43F0
sub_4975B0:  v2 = sub_648BA0();  return sub_5200C0(this, v2);   // sub_648BA0 = return off_278480C[0]
```

The fort's own equivalent of those getters is **`0x18770C0`**.

**Why the probe's zero is not evidence.** The comparator (`0x00512390`) orders/filters on the u16
pair at **`+0x2C/+0x2E` of the structure reached through the descriptor**, and that pair is
`0x7FFF/0x7FFF` in the static image for **all five** descriptors checked — `GcLNavalFort`
(`0x2A1854C`), `FortTowerManager` (`0x2A911EC`), `GcLNavalTowerACGA` (`0x2A020F4`),
`GcLNavalTower` (`0x29A7C2C`), `MapIconFort` (`0x296EEB4`); `ops/evidence/class-info-map.tsv`
records the same `32767 32767` for every `GcLAbstract` row. `0x7FFF` is an **unset sentinel**
stamped at class registration — so any caller that passes the wrong pointer flavour (vtable
`0x026FD400`, class hash `0xDFC871B8`, or a descriptor whose slot has not been stamped) gets the
not-found sentinel for **every** entity. That single defect explains the probe finding zero
`GcLNavalFort` **and** zero `FortTowerManager` at the same time — and `FortTowerManager` is a
`Component`, which has no home other than an entity's component array.

```
CLAIM:   GetComponentByType is keyed on the class descriptor (never vtable / class hash), and
         its internal id pair is an unset sentinel in static data.
METHOD:  decompile 0x5200C0, 0x520020, 0x519E40, 0x512390; decompile the two 18-byte wrappers
         0x481F30 / 0x4975B0 and the getters they call; get_bytes at +0x2C of 5 descriptors.
COVERED: the four functions in the chain, both comparator levels, 5/5 descriptors read.
NOT covered: the stamping site that assigns the runtime id pair (not searched; it is where the
         runtime value comes from). Therefore the runtime key value itself is UNPROVEN.
NAMES:   n/a (no name filter used).
VERDICT: the key convention is PROVEN; the runtime id value is [UNPROVEN].
```

## 5. Q4/Q6 — the call a mod would make

**Primary (matches the game's own call sites):**

```c
// 1) the descriptor, via the class's own getter (same pattern as sub_481F30 / sub_4975B0)
uint32_t* fortDesc = ((uint32_t* (*)())0x18770C0)();      // returns 0x02A18520
// 2) per entity, from World::m_EntityManager.m_Entities
GcLNavalFort* fort = (GcLNavalFort*)((void* (*)(void*, uint32_t*))0x5200C0)(entity, fortDesc);
```

**Fallback (robust, key-independent — recommended for a first live run):** walk
`[entity+0x60 … entity+0x60 + 4*(u16)entity[0x66])`, and for each component call
`slot5 = *(void**)(*(uint32_t*)comp + 0x14)` then compare its return value to `0x02A18520`. This
compares *exactly* the quantity the engine compares and cannot be defeated by the sentinel.

Whichever is used, do not conclude absence from the first pass: the fort entity may be streamed
(late) and the runtime id pair may not be stamped for `GcLNavalFort` at the moment of the query.

Fields available once reached (`cidump`, absolute offsets): `+0x60 Self(Entity)`, `+0x74
FortPhaseCounter`, `+0x118 TowersAlive (SmallArray<Handle>)`, `+0xC0 DestroyedFortEntities`,
`+0x120 CurrentFortPhase`, `+0x1DC FortPhases` (62 reflected properties in total).

## 6. Verdict

**`(A)` — forts are entity-attached objects; enumerate through the entity's component array.**

```
METHOD:  descriptor bytes at 0x02A18520; factory 0x00A38120 decoded; ctor 0x189CAC0 read with
         disasm after define_func (decompile fails at 0x189CAD5: frame mismatch, rule 2);
         find_bytes "20 85 A1 02" -> 1; find_bytes "b8 71 c8 df" -> 3; xrefs_to on 0x2A12C4C
         (3), 0x18A2030 (1), 0x5200C0 (>=200, capped); decompile 0x5200C0 / 0x520020 / 0x519E40 /
         0x512390 / 0x481F30 / 0x4975B0 / 0x7357E0 / 0x648BA0; get_int at 0x026FD414;
         get_bytes at +0x2C of 5 descriptors; cidump GcLNavalFort / FortTowerManager / MapIconFort.
COVERED: whole-image byte sweeps for the descriptor immediate and the class hash; the full
         GetComponent call chain; 5 class descriptors; the Fort-named subset of the 5,627-row map.
         NOT covered: the runtime id stamping site; all 5,627 classes' field types (so
         "no class anywhere holds a SmallArray<GcLNavalFort>" is UNPROVEN, not NEGATIVE — none of
         the 12 Fort-named classes does).
NAMES:   `*Fort*` named functions = 0; name string 0x026FAF88 has 0 xrefs (registry is hash-keyed,
         so this proves nothing about behaviour — rule 5).
```

**Open, and the only thing that would overturn (A):** a live pass that walks every entity and
compares each component's slot-5 descriptor (the fallback above), rather than calling
`0x5200C0` with a guessed key. If that pass also returns zero `FortTowerManager`, then the fort
entity is not in `m_Entities` and the question moves to where fort entities are streamed from —
which would be **(C)**, not the current answer.
