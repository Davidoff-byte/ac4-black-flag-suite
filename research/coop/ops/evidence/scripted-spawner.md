# The scripted spawner — can a mod create a character body through it?

**Status:** static RE, one live IDB session (`AC4BFSP.exe.i64`, opened + closed 2026-11-08, imagebase
`0x400000`, PE32/x86). Everything below is quoted from `ida.decompile` / `ida.get_bytes` /
`ida.find_bytes` / `ida.xrefs_to` output captured this pass, or from the cached tree
`C:\Users\Administrator\ac4-decomp\<VA>.c`. Nothing was executed in the game.

**Question it answers:** `ops/evidence/stealth-feasibility.md` §5 ranks its row 2 — *"drive the scripted
spawner … read the virtual spawn method of `SceneSpawner` / `SpawnerComponent` / `SceneActorSource`"* — as
the medium/high route and the highest-value remaining RE target for co-op stealth and enemy sync. This note
tests that route at the class that was named.

**Headline:** the premise of the route is false for `SceneSpawner`. **There is no spawn virtual.** The
class carries 15 vtable slots and the only allocator call anywhere in that table re-allocates *itself*
(`vtable[3]` = clone). Its methods are destructor / deserialize / clone / type-predicates: it is a
**serializable source record**, not a spawner object. Actor creation therefore happens in a manager that
reads these records, and that manager was not located.

---

## 1. Class ids, vtables, class-info (from `ops/evidence/class-info-map.tsv`)

| class | class\_id | vtable | class\_info | TSV size field |
|---|---|---|---|---|
| `SceneSpawner` | 1829754012 | `0x026DADE8` | `0x029B4F38` | `0x108` |
| `Spawner` | 838962837 | `0x01E609E8` | `0x0278DE00` | — |
| `SpawnerComponent` | 3799588479 | `0x01E6D288` | `0x027B0410` | — |
| `SceneActorSource` | 158496669 | `0x01E615D0` | `0x02790FD8` | — |
| `AbstractSceneSpawner` | 1258855140 | `0x01E555D0` | `0x027774F0` | — |
| `CharacterActor` | 34170278 | `0x01E47070` | `0x027544F8` | `0xA8` |

---

## 2. Dump of the `SceneSpawner` vtable (`get_bytes 0x026DADE8`, 224 bytes)

15 slots, then the literal `"SceneSpawnerID_0x%llX_InEntityID_0x%08llX"` at `0x026DAE24`:

| slot | VA | what it is (evidence) |
|---|---|---|
| 0 | `0x0160CAD0` | not read |
| 1 | `0x009F0AB0` | shared base slot (also slot 1 of the next class's table) |
| 2 | `0x015D3D50` | **deserialize** — reads from a stream, see §3 |
| 3 | `0x015F4EA0` | **clone** — `sub_A38120(off_29AF68C, a2)`, see §3 |
| 4 | `0x01243A70` | generic stub (appears in 4 slots) |
| 5 | `0x015C9AB0` | not read |
| 6 | `0x006C7780` | appears in 2 slots |
| 7 | `0x015C9AC0` | not read |
| 8 | `0x01243A70` | generic stub |
| 9 | `0x01243A70` | generic stub |
| 10 | `0x0169EB60` | `char sub_169EB60() { return 0; }` |
| 11 | `0x01243A70` | generic stub |
| 12 | `0x006C7780` | |
| 13 | `0x017591A0` | `char sub_17591A0() { return 1; }` |
| 14 | `0x015C9C00` | not read |

`ida.xrefs_to(0x26DADE8 / 0x26DAD88 / 0x26DAD64)` (the three vtables installed for the class, one per
base sub-object) returns exactly **two** data xrefs each: `0x160007e` and `0x160ca3c`. So the whole class
has exactly two vtable-install sites in the image — one is the destructor (§4), the other is the
constructor (body not read, UNPROVEN 3).

**Reading:** not one slot in this table produces an actor. The only call to the construction primitive in
the entire table is inside slot 3, and its class argument is `SceneSpawner`'s own class-info (§3).

---

## 3. The two substantive methods, quoted

### 3.1 `vtable[2]` = `0x015D3D50` — deserialize (a source record is *read*, not spawned)

```c
// 0x15D3D50   size≈0x56
int __thiscall sub_15D3D50(_BYTE *this, int a2)
{
  sub_1426140(a2);                                        /*0x15d3d5b*/
  sub_9FBAD0(a2, this + 104, off_29AF670[0]);              /*0x15d3d6c*/
  if ( (unsigned int)(*(_DWORD *)(a2 + 20) + 1) > *(_DWORD *)(a2 + 24) )   /*0x15d3d78*/
    sub_9F0990(a2);                                        /*0x15d3d7c*/
  *(this + 220) = *(_BYTE *)(*(_DWORD *)(a2 + 20))++;      /*0x15d3d86*/
  return sub_9FDB00(a2, this + 200, off_29AF678);          /*0x15d3da4*/
}
```

`0x9FBAD0` / `0x9FDB00` take a stream and a type descriptor (`off_29AF670`, `off_29AF678`) and fill a
member — this is the field-read half of the engine's RTTI-driven serialization, the mirror of the
`serialize` slot. What it proves: a `SceneSpawner` instance is a **record populated from scene data**, with
its payload at `+104` (a typed sub-object) and `+200` (a second typed sub-object), plus a byte at `+220`.

### 3.2 `vtable[3]` = `0x015F4EA0` — clone (allocates another **SceneSpawner**)

```c
// 0x15F4EA0
int __thiscall sub_15F4EA0(int this, int a2, int a3)
{
  int v4;
  v4 = sub_A38120(off_29AF68C, a2);                        /*0x15f4ebe*/   // descriptor = SceneSpawner class-info
  sub_14E6C60(v4, a3);                                     /*0x15f4ec4*/   // clear/base-init the copy
  sub_A27530(v4 + 104, this + 104, a3);                    /*0x15f4ed2*/   // copy the +104 sub-object
  *(_BYTE *)(v4 + 220) = *(_BYTE *)(this + 220);           /*0x15f4edd*/   // copy the byte
  sub_411870(v4 + 200, *(_DWORD *)(this + 200), a3);       /*0x15f4ef2*/   // copy the +200 sub-object
  return v4;
}
```

This is the same `Clone` shape already proven for ships (`0x1714180 ShipArchetypeBase::Clone`) and for
`EntityGroup::Duplicate` (`0x503600`): allocate the **same** class, then copy fields. It takes
`(this, reuse, context)` — **no class id, no transform, no faction, no world, no source record**. There is
nothing here to point at a different class.

### 3.3 A correction to `enemy-spawn-parity.md` §2.2 — the descriptor *is* code-reachable, for this class

`off_29AF68C` is a data pointer, and I read its value:

```
get_bytes 0x29AF660 (0x60 bytes):
  0x29AF668 -> 0x029B4E18     (a sibling class-info; cloned by 0x160C900 via off_29AF668)
  0x29AF68C -> 0x029B4F38     (== SceneSpawner class-info)
```

and the pointer is *unique in the image*:

```
find_bytes "38 4F 9B 02"  ->  matches: ["0x29af68c"]   n=1
find_bytes "18 4E 9B 02"  ->  matches: ["0x29af668"]   n=1
```

So for `SceneSpawner`, the allocator descriptor handed to `0xA38120` is a plain global a mod could read at
runtime — `*(void**)0x29AF68C`. That is *not* the situation for a character body: the same search for a
stored pointer to `CharacterActor`'s class-info `0x027544F8` finds **nothing**:

```
find_bytes "F8 44 75 00"  ->  matches: []   n=0        (no stored VA)
find_bytes "F8 44 35 02"  ->  matches: []   n=0        (no stored RVA either)
```

The consequence is narrow and important: the *refutation* in `enemy-spawn-parity.md` §2.2 stands for
character classes (no code-reachable descriptor), but the claim "descriptors only ever appear in the
registration table" is too broad — spawner records carry their class-info in a code-visible data slot.
Having that pointer buys a mod a `SceneSpawner`, i.e. another record, not a body.

---

## 4. The "constructors" in the tree are destructors

All four vtable-install sites available in the cached tree are teardown:

```c
// 0x6B22D0   base "Spawner"                                size=141
int __thiscall sub_6B22D0(void *this)
{
  v2 = *((... )this + 55);
  *(_DWORD *)this = &off_1E609E8;          /*0x6b22xx*/   // Spawner vtable
  *((_DWORD *)this + 4) = &off_1E60988;                   // 2nd base sub-object
  *((_DWORD *)this + 14) = &off_1E60968;                  // 3rd base sub-object
  if ( v2 ) { v4 = sub_80AC30(v2); (**v2)(v2, 0); (*(...(dword_2AC40F0) + 20))(...); }  // release a refcounted member
  *((_DWORD *)this + 55) = 0; *((_DWORD *)this + 58) = &off_1E5EEC8;
  sub_501DF0((_DWORD *)this + 30);  sub_6B1080((char *)this + 56);  sub_491770((_DWORD *)this + 4);
  return sub_799530(this);                                // base-class destructor
}
```

```c
// 0x1600070   SceneSpawner                                 size=271
  *(_DWORD *)this = &off_26DADE8;  *(_DWORD *)(this + 8) = &off_26DAD88;  *(_DWORD *)(this + 48) = &off_26DAD64;
  ... releases +200 and +208 via dword_2AC40F0's vtable[5] (deallocator) ...
  *(_DWORD *)(this + 200) = 0;  *(_DWORD *)(this + 248) = &off_26D989C;
  sub_799530(...)-> sub_501DF0((_DWORD *)(this + 104));
  return sub_5D12B0((_DWORD *)this);                       // base destructor
```

```c
// 0x6BD5D0   SceneActorSource  (size=77)  and  0x6BFDE0  (size=101, `if ( a2 & 1 ) operator delete(this)`)
  *this = &off_1E615D0;  ... release *(this+5) ...  return sub_9EE2A0(this);   // base destructor
```

The discriminator is structural, not stylistic: each ends by calling a base destructor
(`sub_799530`, `sub_5D12B0`, `sub_9EE2A0`) and the ones taking a flag end with
`if ( a2 & 1 ) operator delete(this)`. The same test disqualifies the function that
`enemy-spawn-parity.md` §2.2 quoted as "`SpawnerComponent` ctor":

```c
// 0x79C520 (quoted from enemy-spawn-parity.md §2.2) — ends with:
  if ( (a2 & 1) != 0 )
    operator delete(this);           /*0x79c552*/
```

**So none of the four "ctor" bodies in the tree is a constructor.** What a *constructor* would initialise
— the real question of DO item 1 — is still unread for all four classes (UNPROVEN 3). The only thing the
destructors prove is what the objects **own**: refcounted members at `SceneSpawner+200/+204/+208`,
`SceneSpawner+104` (a property/sub-object bag), `Spawner+55` (a refcounted object destroyed through
`dword_2AC40F0`'s vtable[5]), `Spawner+30/+56/+4`. Every one of those is a property/refcount holder —
**no population list, no streaming cell, no handle map, no AI manager**.

---

## 5. Does anything register an entity? — no, and there is nowhere for it to happen

Every member released by the spawner destructors is a property bag or a refcounted object. The
registration the earlier spawn attempts lacked would have to be a *call* from some method into a world /
population / streaming container. In the `SceneSpawner` table, the only calls are:

* `sub_9FBAD0` / `sub_9FDB00` (stream field reads, slot 2),
* `sub_A38120` + `sub_14E6C60` / `sub_A27530` / `sub_411870` (own-class clone, slot 3),
* refcount decrement + `dword_2AC40F0` deallocator (destructor),
* `return 0` / `return 1` (slots 10, 13).

No handle creation, no broad-phase insert, no population append, no `AIComponent` attach. **Nothing in the
class registers anything**, because nothing in the class creates anything except another copy of itself.

---

## 6. What this means for driving it from a mod

| DO item | answer |
|---|---|
| What does the spawn method take? | There is no spawn method. The two mutating virtuals take `(stream, type-descriptor)` (deserialize) and `(this, reuse, context)` (clone). |
| Is it a singleton? world component? | Neither is *needed*: `SceneSpawner` instances are scene records, and one can be produced with `sub_A38120(*(void**)0x29AF68C, 0)`. But a record with no reader is inert. |
| Does it register the actor into population / streaming / handle map? | Not this class. The consumer (the scene streamer / population manager that reads the record) was **not located**, so registration is unproven, not merely absent (§7 UNPROVEN 1). |
| Guards | None *inside the class* — because there is no action. The guards would be in the unlocated consumer. |

---

## 7. Verdict — **NOT VIABLE as stated ("drive the spawner's virtual spawn method")**

Not "spawner only for scripted sources", and not "viable". The mechanism the route assumed does not exist:

1. **`SceneSpawner` has no actor-spawning virtual.** Its 15 slots are dtor / deserialize / clone / stubs /
   two constant predicates. The single call to the construction primitive in the whole table is the clone,
   and it passes `SceneSpawner`'s own class-info (`off_29AF68C → 0x029B4F38`), producing another
   `SceneSpawner`. A mod driving this class can only make **records**.
2. **It takes no class, transform, owner, faction or source selection** — `(this, reuse, context)` for
   clone; the deserializer is fed by a stream, i.e. by scene data that the mod does not have and cannot
   synthesise into a live actor.
3. **It performs no registration** (§5). The four "constructor" bodies the project was relying on are
   destructors (§4), so even the object's initial fields are unread; and every member they release is a
   property/refcount holder, not a world container.

**Consequence for the two features.** `stealth-feasibility.md` §5 row 2 asked for exactly this
decompilation and promised that the spawner "is the only route that naturally supplies all three missing
pieces (construction, AI attach, population/streaming)". At `SceneSpawner` it supplies **none** of them —
it supplies a serialized record. Enemy sync (a guard body appearing on the guest) and co-op stealth (host
AI perceiving a guest body) therefore **stay closed on this route**. The remaining candidates are
unchanged: the duplicate experiment (`0x503600` on a found human, unproven to render) and a handle-map
insert (§5 rows 1 and 3 of `stealth-feasibility.md`), both still low.

**What would reopen it:** locating the *consumer* of `SceneActorSource` / `SceneSpawner` records — the
streaming/population manager — and showing a call there that takes a source record and returns a
registered entity. That would be a new route, not a continuation of this one, and it is not in evidence.

---

## 8. UNPROVEN — do not build on these

1. **The consumer of the spawner records.** Nothing in `SceneSpawner` / `Spawner` / `SpawnerComponent` /
   `SceneActorSource` was found acting on a record. Where scene sources are converted into live actors was
   **not located**; the entire population/streaming/registration side is still unread. This is the only
   remaining way this family could produce a body, and no call chain to it exists in any note.
2. **The real constructors of `SceneSpawner` (install site `0x160CA3C`), `Spawner` (`0x6B22D0`'s
   counterpart), `SpawnerComponent`, `SceneActorSource`.** Located by vtable-install xref but the bodies
   were not read (the two install sites per class are one dtor + one ctor; the tree only holds the dtor).
   `ida.search_text "proc near"` over `0x160C960–0x160CA3C` returns nothing, so the function containing
   `0x160CA3C` starts earlier and was not resolved in this pass. Cheap follow-up: `decompile` the function
   that contains `0x160CA3C`.
3. **Whether a spawned `SceneSpawner` record must be registered with the streamer before it is acted on.**
   Unread; no registration function appears in any method read.
4. **Slots 0, 1, 5, 7, 14** of the `SceneSpawner` vtable (`0x0160CAD0`, `0x009F0AB0`, `0x015C9AB0`,
   `0x015C9AC0`, `0x015C9C00`) and the shared stub `0x01243A70` were not decompiled. The claim "no slot
   produces an actor" rests on: the only `sub_A38120` reference in the table being the clone's, and on
   §3–§4. It is not a body-by-body proof of the five unread slots.
5. **`CharacterActor`'s constructor** (`vtable 0x01E47070` install sites `0x4bb04b`, `0x4bee8d`; the
   latter sits in `sub_4BECB0`). Not read; `lookup_funcs` reports "Not a function" for both mid-function
   addresses. This is the other half of "who creates a body" and is now the cheapest character-side lead.
6. **`SpawnNPCParams` (`0x02A19260`, `0xE4`), `SpawnCharacterParams` (`0x02A191A0`, `0xE4`),
   `SpawnPlayerParams` (`0x02A19200`, `0x100`), `ActorSpawnData` (`0x028E03B8`, `0x10`)** exist in the class
   map and are param blobs for *some* spawn API. They were **not** followed. Their existence is the best
   remaining hint that a character-spawn API exists outside the spawner classes — treat it as a lead, not
   as evidence of a working call.
7. No live probe was made; nothing here was executed in the game.

---

## 9. Reproduction

```
idb_open("D:\\SteamLibrary\\steamapps\\common\\Assassin's Creed IV Black Flag\\AC4BFSP.exe.i64")
get_bytes   0x26DADE8 224            # SceneSpawner vtable: 15 slots, then "SceneSpawnerID_0x%llX_..."
xrefs_to    0x26DADE8 0x26DAD88 0x26DAD64   # 2 data xrefs each: 0x160007e (dtor), 0x160ca3c (ctor)
decompile   0x15F4EA0                # vtable[3] clone: sub_A38120(off_29AF68C, reuse) + field copies
decompile   0x15D3D50                # vtable[2] deserialize: sub_9FBAD0 / sub_9FDB00 stream reads
decompile   0x169EB60  0x17591A0     # slots 10/13: "return 0" / "return 1"
decompile   0x1600070                # "SceneSpawner ctor" == destructor (base dtor sub_5D12B0)
get_bytes   0x29AF660 0x60           # off_29AF668 -> 0x029B4E18 ; off_29AF68C -> 0x029B4F38
find_bytes  "38 4F 9B 02"            # n=1 @0x29af68c  (unique pointer to SceneSpawner class-info)
find_bytes  "F8 44 75 00"            # n=0  (no stored pointer to CharacterActor class-info)
idb_close
```
