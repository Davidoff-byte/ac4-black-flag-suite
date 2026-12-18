> **STATUS: SUPERSEDED (2026-11-08)** — see `ship-spawn-path.md` §4 + `naval-insert-path.md`. Its §3 “metadata array at 0x1045D00, 9-byte stride” is a switch jump table, not a descriptor table; the duplicate-call facts (`0x503600` takes no class argument) still stand.

# Ship archetype / model binding — how a ghost could wear the peer's hull

Plan items **F6 + N1**. Static RE only, against
`D:\SteamLibrary\steamapps\common\Assassin's Creed IV Black Flag\AC4BFSP.exe.i64`
(IDA Pro 9.3, session opened 2026-11-08). Nothing below is executed; every body quoted here is a
decompiler transcription of the pinned image. Anything not quoted is listed under **UNPROVEN**.

---

## 0. Question

`SpawnGhostShip` (`ref/AC4Coop/src/phase1.cpp:1894`) resolves the local player's ship handle and calls
`DuplicateShip(shipEnt)` (`:1816`). The ghost therefore *is* a copy of the local Jackdaw — both players
see a second Jackdaw, and the minimap treats it as one (live observation: "the Jackdaw icon on the minimap
is freaking out"). The question is whether a duplicate can be re-skinned to the peer's class, or whether a
ship of that class must be produced by the world's own spawn path.

---

## 1. The call the mod actually makes — `0x00503600` (EntityGroup `vtable[3]`)

`DuplicateShip` calls `(*(EGroupDupFn*)(*(uintptr_t*)shipEnt + 0x0C))(shipEnt, nullptr, (void*)1)`, i.e.
**vtable slot 3** of the ship entity. That slot resolves to `0x00503600`:

```c
// 0x503600   EntityGroup::Duplicate   (this = source entity group)
int __userpurge sub_503600@<eax>(int a1@<ecx>, int a2@<ebp>, int a3, int a4)
{
  v5 = sub_A38120(off_275AFD0, a3);                        /*0x503635*/  // allocate a NEW EntityGroup
  memset(v7, 0, sizeof(v7));                               /*0x503637*/
  sub_A2DBD0(v7);                                          /*0x503641*/
  sub_A2DAE0(v5, sub_5034B0, &unk_27F6A44, v7);            /*0x503655*/  // duplication context -> callback
  sub_52A980(v5, a4);                                      /*0x503664*/
  sub_616640(v5 + 320, *(unsigned __int16 *)(a1 + 326), *(_DWORD *)dword_4DD5EE0); /*0x50367e*/
  sub_4F9870(*(_DWORD *)(v5 + 320), *(_DWORD *)(a1 + 320), *(unsigned __int16 *)(a1 + 326), a4); /*0x50369d*/
  *(_OWORD *)(v5 + 256) = *(_OWORD *)(a1 + 256);           /*0x5036a9*/
  *(_OWORD *)(v5 + 272) = *(_OWORD *)(a1 + 272);           /*0x5036b7*/
  *(_OWORD *)(v5 + 288) = *(_OWORD *)(a1 + 288);           /*0x5036c5*/
  *(_OWORD *)(v5 + 304) = *(_OWORD *)(a1 + 304);           /*0x5036d3*/
  *(_BYTE *)(v5 + 328) = *(_BYTE *)(a1 + 328);             /*0x5036e3*/
  return v5;                                               /*0x5036f0*/
}
```

**The signature has no archetype / template / prefab parameter.** Three arguments: the source (`ecx`), `a3`
(0 from the mod), `a4` (1 from the mod — the "duplicate" flag, later consumed by `sub_52A980` and the
sub-entity copy `sub_4F9870`). The only class identity passed in is `off_275AFD0`, which is the
**EntityGroup** class descriptor — i.e. "make another EntityGroup", nothing about which ship it is.

What it copies explicitly:

| offset | contents (as used by the copy) |
|---|---|
| `+0x140` / count `+0x146` | the **sub-entity array** (hull / masts / sails), deep-copied by `sub_4F9870` |
| `+0x100 … +0x130` | four OWORDs (matrix-sized block) copied verbatim |
| `+0x148` | one byte, copied verbatim |

## 2. The copy is *reflection/property* driven — `0x005034B0`

`0x503600` hands `sub_5034B0` to `sub_A2DAE0`, which runs it inside the per-thread duplication context
(`252`-byte scope records, `sub_A39360`). `sub_5034B0` is the per-class duplicate callback:

```c
// 0x5034B0   EntityGroup duplicate callback
int __thiscall sub_5034B0(int this, int a2, int a3)
{
  if ( (!a2 || a2 == 2) && sub_639E00() )                  /*0x5034c6*/
    sub_4FBAE0(this, 1);                                    /*0x5034d3*/
  result = sub_527270(this, a2, a3);                        /*0x5034df*/  // <-- the real property copy
  if ( !a2 || a2 == 2 )
  {
    *(_OWORD *)(this + 256) = *(_OWORD *)(this + 16);       /*0x5034f5*/
    *(_OWORD *)(this + 272) = *(_OWORD *)(this + 32);       /*0x503500*/
    *(_OWORD *)(this + 288) = *(_OWORD *)(this + 48);       /*0x50350b*/
    *(_OWORD *)(this + 304) = *(_OWORD *)(this + 64);       /*0x50351a*/
    ...                                                     // re-parent / drop sub-entities in +320 array
    return sub_4FBAE0(this, 1);                              /*0x5035e4*/
  }
  return result;
}
```

`sub_527270(this, a2, a3)` is the generic registered-property copy; the surrounding code then fixes up the
sub-entity array at `+0x140` (repairing each child's back-pointer at `+0x58`).

Also read, for the same machinery on a small class (`ShipArchetypeBase`, vtable `0x026CB3F8`, size `0x68`):

```c
// 0x1714180   ShipArchetypeBase::Clone  (vtable[3])
int __stdcall sub_1714180(int a1, int a2)
{
  v2 = sub_A38120(off_29DA51C, a1);   /*0x171419d*/   // allocate from that class's descriptor
  sub_678550(v2, a2);                 /*0x17141a3*/   // vtable[16] = copy fields
  return v2;                          /*0x17141a8*/
}
// 0x678550  ->  sub_A2B630(this, a2)  /*0x67855c*/   // same generic field-copy helper
```

So **every** duplicate in this engine is "allocate from a class descriptor + copy the registered
fields". There is no API anywhere in this path that takes a *different* class/template for the result.

## 3. What actually identifies a ship — string-keyed properties, not a component

A live ship's 23 components (`ops/evidence/ship-components-live.md`) contain **no mesh/model component**.
The hull, masts and sails are the **sub-entities** in the `+0x140` array — which is exactly the array
`0x503600` deep-copies. That is the mechanical reason the ghost looks like the source ship: it literally
owns copied copies of the source's hull/mast/sail sub-entities.

Ship identity above that level is carried as **string-keyed properties**. The setter is `0x986600`
(already identified in `ops/evidence/faction-accessor.md` as taking `"NAME"`, `"FACTION"`, `"ARCHETYPE"`,
`"SHIPTYPE"`, `"SHIPAITYPE"`); its decompiled body (`ac4-decomp/986600.c`) shows a `{char* key, char*
value}` array:

```c
// 0x986600  sub_986600(this, char* key /*Source*/, char* value /*a3*/)
void __thiscall sub_986600(int this, char *Source, char *a3)
{
  if ( !a3 ) a3 = "NULL";
  v3 = this + 4;                                        // array of 8-byte {key, value}
  v4 = *(_DWORD *)(this + 4);
  v5 = v4 + 8 * *(unsigned __int16 *)(this + 10);       // count @ this+0x0A
  if ( v4 == v5 ) { /* append: grow via sub_983530, intern strings via sub_407A00 */ }
  else { for (;;) { v6 = *(const char **)v4; if ( !strcmp(v6, Source) ) break; v4 += 8; ... } }
}
```

That is the seam where "which ship am I" is stored — as the strings under `"ARCHETYPE"` / `"SHIPTYPE"`.

Corroborating static data: the image contains the ship-class **display-name table**:

```
0x0268FD10  "Jackdaw"    0x0268FD18  "Brig"        0x0268FD1C  "Schooner"
0x0268FD2C  "Super Ship" 0x0268FD38  "Man Of War"  0x0268FD44  "Gun Boat"
0x0268FD50  "Frigate"    0x0268FD58  "Ally Ship"
```

(raw bytes read at `0x0268FD10`, length `0x120`). Those eight pointers are referenced from a metadata
array at `0x1045D00`; every entry's leading 5 bytes are the constant `5D C2 08 00 B8` followed by the
4-byte name pointer, e.g. `… 5D C2 08 00 B8 | 38 FD 68 02 …` (= `0x0268FD38`, "Man Of War"). IDA reports
the "Jackdaw" pointer stored at `0x1045D28`. The `0x0008C25D` prefix is *constant across entries*, so it
is a type/enum id, not a per-value id; the record stride (9 bytes) and the meaning of the `0xB8` byte are
**not decoded** (see UNPROVEN 2).

The string `"SHIPTYPE"` itself lives at `0x0269113C` and is referenced from `0x1051F3F` and `0x1070D03`,
i.e. from the same static metadata blob region — consistent with a reflection/script property descriptor.

So a canonical ship class exists as an 8-value name table (`Jackdaw, Brig, Schooner, Super Ship, Man Of
War, Gun Boat, Frigate, Ally Ship`), and it is exposed to scripts/reflection as `"SHIPTYPE"`.

Related class families found in the same image (from `class-info-map.tsv`, all `type_lo/hi = 32767`,
i.e. plain classes):

- `ShipArchetypeBase` (class id `3142841231`, `0x68`), vtables `0x026CB3F8` / `0x026ECC40`
- `ShipArchetypeSettingsBase`, `ShipArchetypeConflictParams`
- `ShipMerchantArchetype`, `ShipChaserArchetype`, `ShipLightArchetype`, `ShipCloseRangeArchetype`,
  `ShipTankArchetype`, `ShipSuperOne/Two/Three/FourArchetype`, `SlaveShipArchetype`
- `NavalArchetypeDataPack`, `FleetArchetypeDefinition`, `TemplateBinderComponent`, `TemplateEntity`

These are **gameplay/AI archetypes** (merchant, chaser, tank, super-one…), not visual templates; no code
in the image constructs them directly — only `0x1714180` (clone) and `0x14BBF50` (destructor) touch the
`ShipArchetypeBase` vtable, so they are instantiated by the reflection/class-registry path, not by a
hand-written ctor we can read.

## 4. Feasibility verdict

**NEEDS SPAWN PATH** (or, cheaper, a property-swap experiment that is not yet justified by evidence).

Reasons, each tied to a quoted body:

1. **`0x503600` has no archetype argument.** Three args: source, `a3`, `a4`. The only class descriptor it
   uses is `off_275AFD0` = EntityGroup. There is nothing to "pass in" a peer's class.
2. **The result's identity is a copy of the source's.** `sub_5034B0` → `sub_527270` copies registered
   properties, and `+0x140`/`+0x146` copies the sub-entity array (hull/masts/sails). Both players see the
   Jackdaw because the ghost *is* a Jackdaw, down to the sub-entity objects.
3. **Swapping a property after the duplicate is not proven to re-stream anything.** The consumers of
   `"ARCHETYPE"` / `"SHIPTYPE"` were not located; nothing in the image was found that reads them and
   reloads meshes. Until that consumer is read, "set ARCHETYPE on the clone and the hull changes" is a
   hypothesis, not a plan.
4. **No world spawn path for a ship by class was identified.** No function was found that takes a
   ship-class/archetype and produces an entity via `World::AddEntity`; `World::AddEntity` itself is the
   mod's own step and takes an already-built entity.

### Minimal transmission needed (when the seam is found)

Not a class id, not a `.forge` hash, not a prefab name string: the evidence points at the **`SHIPTYPE`
property value** (an enum drawn from the 8-entry table above) plus the related `"ARCHETYPE"` /
`"SHIPAITYPE"` values. The cheapest correct wire format is therefore a small enum:

```
struct ShipClass { uint8 shipType; uint8 shipAiType; /* string keys are fixed, values are small ints */ }
```

Read from a live ship by resolving its property bag (array at `bag+4`, count at `bag+0x0A`, 8-byte
`{char* key, char* value}` entries — exactly what `0x986600` walks) and `strcmp`-ing for `"SHIPTYPE"` /
`"ARCHETYPE"`. **Which object on the ship owns that bag is not established** (UNPROVEN 4), so the live
read is not yet implementable.

## 5. What would change the verdict

- Reading the consumer of `"ARCHETYPE"`/`"SHIPTYPE"` (a getter sibling of `0x986600`, or the function
  that resolves an entity from world data). If it re-streams the model on set, the verdict flips to
  **archetype swap possible** and the work becomes: duplicate → set the peer's `SHIPTYPE`/`ARCHETYPE` →
  force re-stream.
- Finding a `World`/`EntityManager` function that builds a ship from a ship-class/archetype value. That
  would flip the verdict to **spawn path**, and give the exact function to call instead of duplicating.
- A live probe that writes the peer's `SHIPTYPE` value into the ghost's property bag and observes whether
  the hull changes. This is the single cheapest falsifier and does not require any new RE.

## 6. UNPROVEN (do not build on these)

1. **The object that owns a ship's property bag.** `0x986600` takes `this` whose `+4` is the
   `{key,value}` array; that `this` was not traced back to a ship entity, a component, or a world record.
2. **The `0x1045D00` metadata record layout.** The dump gives a 9-byte stride with a constant 5-byte
   prefix `5D C2 08 00 B8` before a 4-byte name pointer, and IDA reports the "Jackdaw" pointer at
   `0x1045D28`. The stride, the `0xB8` byte and the `0x0008C25D` prefix are unexplained. I did **not**
   compute a CRC of `"SHIPTYPE"` to test whether the prefix is its hash (the quick CRC script I ran was
   numerically broken and its output is discarded — treat any hash claim as absent).
3. **That `"SHIPTYPE"` names the enum in the name table.** The two facts (property key exists; 8 ship
   names exist as a table) are verified separately; joining them is an inference from naming, not a read
   of the table's type descriptor.
4. **Which field of `WatercraftAttributes` (size `0xC4`) holds the ship type.** Its class descriptor at
   `0x028C1504` was read (`[name=0x02692CC4 "WatercraftAttributes"][base id 0xCB0F23F4][class id
   0x05730419][size 0xC4]`) but its property list was not decoded.
5. **Whether `ShipMerchantArchetype`/`ShipChaserArchetype`/… have any effect on the mesh.** They are
   named "archetype" and are gameplay-flavoured (merchant / chaser / tank / super-one…), but no consumer
   was read.
6. **That `sub_527270` copies *all* fields.** Only the call is quoted; the property enumeration inside
   `sub_527270` was not read.
7. **That `+0x140` really is the hull/mast/sail sub-entity array.** Inferred from `0x5034B0`'s
   re-parenting loop writing each child's `+0x58` and the fact that a live ship has no mesh component.
   The sub-entity classes were not dumped.

## 7. Reproduction

```
idb_open("D:\\SteamLibrary\\steamapps\\common\\Assassin's Creed IV Black Flag\\AC4BFSP.exe.i64")
decompile 0x00503600              # EntityGroup::Duplicate — the call the mod makes
decompile 0x005034B0              # duplicate callback -> sub_527270 property copy
decompile 0x00A2DAE0             # duplication-context runner (252-byte scopes)
decompile 0x001714180            # ShipArchetypeBase::Clone (allocate + field copy, no template arg)
decompile 0x00678550             # its field-copy helper -> sub_A2B630
get_bytes 0x0268FD10 0x120       # "Jackdaw"/"Brig"/... name table
get_bytes 0x01045D00 0xC0        # metadata array referencing those names
get_bytes 0x028C14F8 0x80        # WatercraftAttributes class-info/descriptor
C:\Users\Administrator\ac4-decomp\986600.c   # string-keyed property setter
```
