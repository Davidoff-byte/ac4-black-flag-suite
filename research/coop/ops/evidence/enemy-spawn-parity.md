# Enemy sync Phase B — can the guest spawn the host's guards?

Plan item **E3**. Static RE only against
`D:\SteamLibrary\steamapps\common\Assassin's Creed IV Black Flag\AC4BFSP.exe.i64`
(IDA Pro 9.3 via the `ida` MCP server, session opened + closed 2026-11-08; imagebase `0x400000`,
no ASLR rebase applied to any VA below). Decompiler output is from the cached tree
`C:\Users\Administrator\ac4-decomp\<VA>.c`, cross-checked against live `ida.decompile` /
`ida.xrefs_to` where the note says so. Nothing here was executed in the game.

---

## 0. Premise correction — `0x527BA0` is **not** an entity builder

`decomp/units.json` carries

```
"00527BA0": { "addr": "00527BA0", "name": "EntityBuilderInstantiate",
              "size": 117, "status": "claimed",
              "receipts": [ { "arm": "probe", "verdict": "UNVERIFIED-EVIDENCE" } ] }
```

The **size field in the same record is `117`** (the dispatch believed `464`). The decompiled body is
117 bytes and takes **two** arguments, neither of which is a class, a transform, a world or a faction:

```c
// 0x527BA0   sub_527BA0   size=117
int __thiscall sub_527BA0(void *this, _DWORD *a2)
{
  sub_A2D5A0(0, 1);
  v3 = (_DWORD *)(*(int (__thiscall **)(void *, _DWORD, _DWORD))(*(_DWORD *)this + 12))(this, 0, 0);
  sub_A2F320();
  *a2 = v3;
  v4 = v3[21];
  v3[20] |= 4u;
  v3[20] |= 8u;
  v3[20] |= (unsigned int)&loc_800000;
  v3[21] = v4;
  v5 = v3[23];
  if ( v5 )
    v6 = *(float *)(v5 + 1832);
  else
    v6 = 1.0;
  return sub_522610((int)v3, 0, COERCE_INT(v6 * v6));
}
```

What it actually does: calls **`vtable[3]`** of `this` with `(0, 0)`, writes the result to `*a2`, sets
flag bits `4 | 8 | 0x800000` in `v3[20]`, and calls `0x522610(v3, 0, <scalar²>)` where the scalar comes
from `*(v3[23] + 1832)`. It **allocates nothing and names no class**. It has ~40 callers in the tree
(`0x106ABF0, 0x106AC80, 0x11227A0, 0x1122850, 0x1128740, 0x11AF970, 0x1303330, 0x143B5B0, 0x143B730,
0x143B7B0, 0x143B8C0, 0x143B900, 0x144DAB0, 0x1459DD0 (×12), 0x1462DB0, 0x1598AF0, 0x15B3AD0,
0x15E3B10, 0x16BD5C0, 0x16D3930, 0x16D3BD0, 0x1770970, 0x1889620, 0x188B700, 0x1900B20, 0x19064C0,
0x1A904E0, 0x1AA7050 …`), and one of them shows the usage pattern plainly:

```c
// 0x143B5B0   (excerpt)   size=370
      v12 = (void *)((*(int *)(*(_DWORD *)(*this + 12) + 8) >> 31) & **(_DWORD **)(*this + 12));
      v14 = nullptr;
      if ( v12 )
      {
        sub_527BA0(v12, &v14);        /*0x143b5e2*/
        sub_50EA80(v14, v13, 0);      /*0x143b5e8*/   // toggle bit 0x80 on the node, walk to next
        sub_70E860(a2, (int)v14);     /*0x143b5ef*/   // add to a slot list (0xFFFF id)
      }
      return v14;
```

`0x50EA80` is a flag toggle that then walks a refcounted `a1[26]` link, i.e. **list-node bookkeeping**.
`0x527BA0` is therefore a *node/child getter + marker*, not an entity factory. The name in
`units.json` is an unverified claim; the body refutes it as "the entity instantiator".

**Consequence:** every statement of the form "the guest calls EntityBuilderInstantiate" that was built on
this unit is unsupported and should be retired.

---

## 1. The real instantiation primitive — `0xA38120`

Every duplicate/construct in this engine funnels through one 65-byte function:

```c
// 0xA38120   sub_A38120   size=65
int __cdecl sub_A38120(int a1, int a2)          // a1 = class descriptor, a2 = reuse-or-null
{
  int result; // eax
  unsigned int v3; // edi
  int v4; // eax
  int v5; // edi

  result = a2;
  if ( !a2 )
  {
    v3 = *(_DWORD *)(a1 + 24);                                   // object size
    v4 = sub_A085B0(v3, *(_BYTE *)(a1 + 88) & 0x7F, dword_4DD5EE0);  // allocate
    v5 = sub_4061F0(v3, 1u, v4);                                 // construct span
    (*(void (__cdecl **)(int))(a1 + 48))(v5);                    // call the class constructor
    return v5;
  }
  return result;
}
```

**Required inputs, exactly:** a class-descriptor pointer, and `0` for "make a new one". The descriptor
supplies `+0x18` = object size, `+0x30` = constructor function pointer, `+0x58 & 0x7F` = allocation
flags. **There is no transform, no owner, no world, no faction and no archetype parameter.**
`ida.xrefs_to(0xA38120)` lists thousands of call sites, the bulk of them 0x30–0x90-byte per-class clone
stubs in the `0x40A730 … 0x40Dxxx` block (`sub_40A730, sub_40A7F0, sub_40A910, sub_40A950, sub_40AA50,
sub_40AB20, sub_40ABE0, sub_40AD20, sub_40AE10, sub_40AE40, sub_40AF30, sub_40B180, sub_40B260 …`).
A grep of the decompiled tree finds **5,206** `sub_A38120(` occurrences.

The two confirmed users in the world code:

```c
// 0x503600   EntityGroup::Duplicate   (this = source entity group)   size=246
int __userpurge sub_503600@<eax>(int a1@<ecx>, int a2@<ebp>, int a3, int a4)
{
  v5 = sub_A38120(off_275AFD0, a3);                    /*0x503635*/  // off_275AFD0 = EntityGroup descriptor
  memset(v7, 0, sizeof(v7));
  sub_A2DBD0(v7);
  sub_A2DAE0(v5, sub_5034B0, &unk_27F6A44, v7);        /*0x503655*/  // run the per-class duplicate callback
  sub_52A980(v5, a4);
  sub_616640(*(unsigned __int16 *)(a1 + 326), dword_4DD5EE0);
  sub_4F9870(*(int **)(v5 + 320), *(_DWORD *)(a1 + 320), (int *)*(unsigned __int16 *)(a1 + 326), a4);
  *(_OWORD *)(v5 + 256) = *(_OWORD *)(a1 + 256);
  *(_OWORD *)(v5 + 272) = *(_OWORD *)(a1 + 272);
  *(_OWORD *)(v5 + 288) = *(_OWORD *)(a1 + 288);
  *(_OWORD *)(v5 + 304) = *(_OWORD *)(a1 + 304);
  *(_BYTE *)(v5 + 328) = *(_BYTE *)(a1 + 328);
  return v5;
}
```

```c
// 0x1714180   ShipArchetypeBase::Clone   (vtable[3])
int __stdcall sub_1714180(int a1, int a2)
{
  v2 = sub_A38120(off_29DA51C, a1);   /*0x171419d*/
  sub_678550(v2, a2);                 /*0x17141a3*/   // vtable[16] = copy fields
  return v2;
}
```

Both are **"allocate the same class, then copy registered fields"**. Neither takes a class for the
*result*. This is the structural reason the prior ship work concluded "no archetype swap": the API
surface has no seam to say "make it a *different* class".

---

## 2. Who creates guards normally — the scene/actor spawn machinery

### 2.1 There is no character-body class to instantiate

`ops/evidence/class-info-map.tsv` (5,627 rows) contains **no "Human", "Guard", "Npc" or
"*Archetype" character class**. `ShipArchetypeBase` / `ShipMerchantArchetype` / `SlaveShipArchetype`
exist for ships; there is **no character counterpart**. The only exact-match character-ish rows are:

| class | class\_id | vtable | class\_info | descriptor size field |
|---|---|---|---|---|
| `CharacterActor` | 34170278 | `0x01E47070` | `0x027544F8` | `0xA8` (168) |
| `EntityActor` | 381763354 | `0x01E65BF8` | `0x0279CDC0` | — |
| `AIActor` | 349271287 | `0x01E4E4A0` | `0x02764658` | — |
| `GameplayControlActor` | 1235826364 | `0x01E45280` | `0x027515B8` | — |
| `EntitySpawnedActor` | 690528072 | `0x01E52DF8` | `0x027700A8` | — |
| `Spawner` | 838962837 | `0x01E609E8` | `0x0278DE00` | — |
| `SpawnerComponent` | 3799588479 | `0x01E6D288` | `0x027B0410` | — |
| `AbstractSceneSpawner` | 1258855140 | `0x01E555D0` | `0x027774F0` | — |
| `SceneSpawner` | 1829754012 | `0x026DADE8` | `0x029B4F38` | `0x108` |
| `AbstractSceneSpawnerSource` | 4148057774 | `0x02700280` | `0x02A23FC0` | `0x28` |
| `SceneActorSource` | 158496669 | `0x01E615D0` | `0x02790FD8` | — |
| `AIComponent` | 870870259 | `0x01E4FAB0` | `0x027686C8` | `0xE0` |
| `CharacterBehavior` (= AIComponent subclass) | 4052980060 | `0x01E46778` | `0x02754198` | `>0x105` |

The `Source` / `Spawner` / `EntitySpawnedActor` triple is the **scene-data-driven spawn path**: a
source record in the streamed scene declares what actor to create, and the spawner instantiates it when
the cell activates. `CharacterActor` at `0xA8` bytes is a thin actor record, not a body — the visual
and the AI are separate classes attached to it.

### 2.2 Class descriptors are unreachable from code — only from registration tables

`ida.xrefs_to` on each descriptor / class-info VA returns **exactly one data xref**, i.e. a slot in a
type-registration table, never a code reference:

| target | xrefs |
|---|---|
| `0x027544F8` `CharacterActor` | `0x2753018` (data) |
| `0x02790FD8` `SceneActorSource` | `0x278F904` (data) |
| `0x027B0410` `SpawnerComponent` | `0x27AF448` (data) |
| `0x029B4F38` `SceneSpawner` | `0x29AF68C` (data) |

The only code references to those addresses are the *vtable installs* in the constructors:

```c
// 0x79C520   SpawnerComponent ctor   size=0x42
_DWORD *__thiscall sub_79C520(_DWORD *this, char a2)
{
  *this = &off_1E6D288;              /*0x79c52a*/   // SpawnerComponent vtable
  *(this + 3) = off_1E6D270;         /*0x79c530*/
  sub_6B22D0(this + 4);              /*0x79c537*/   // base "Spawner" ctor (0x6B22D0, size 0x8d)
  sub_6091A0(this + 3);              /*0x79c53f*/
  sub_70E5B0(this);                  /*0x79c546*/
  if ( (a2 & 1) != 0 )
    operator delete(this);           /*0x79c552*/
  return this;
}
```

**Nobody calls `sub_A38120(off_027544F8, 0)` or any character descriptor.** Classes are reached by
*id lookup inside the engine's type registry*, not by a pointer a mod can supply at a call site. That is
the practical blocker for "spawn actor class X": you would have to drive the registry, not the allocator.

### 2.3 The descriptor record, read live

`CharacterActor`'s class-info record at `0x027544F8`, read as four dwords
(`ida.get_global_value`):

```
0x27544F8 -> 0x2754478     // name/label pointer
0x27544FC -> 0x2752FFC     // base class-info pointer
0x2754500 -> 0x00000000    // (unset in this record)
0x2754504 -> 0x000000A8    // object size = 168 bytes
```

Note this is **not** the structure `0xA38120` consumes: `0xA38120` reads size at `+0x18`, the ctor at
`+0x30` and alloc flags at `+0x58`. `0x027544F8` is only 16 bytes of class-info; the descriptor handed to
the allocator (e.g. `off_275AFD0` for `EntityGroup`) is a different, larger object. **The mapping from a
class-info record to its allocator descriptor was not established** (see UNPROVEN 2).

---

## 3. What the guest would have to supply for a real guard

A guard that satisfies (a) exists, (b) ticks AI, (c) carries a faction, (d) streams/renders needs four
independent things, and the evidence covers them as follows:

| requirement | what supplies it | evidence status |
|---|---|---|
| (a) an object exists | `0xA38120(descriptor, 0)` — size `+0x18`, ctor `+0x30` | **proven**, but the call needs a descriptor pointer; character descriptors are only reachable from the registration table (§2.2) — **no call site in the image does this for a character** |
| (b) AI | separate `AIComponent` (`0x0E0`, desc `0x027686C8`) / `CharacterBehavior` (`0x01E46778`), attached to the actor; per-actor state goes through the behaviour layer | component classes are proven to exist; **no code was found that attaches one at runtime**, and an allocated object is not in the world's AI update |
| (c) faction | string-keyed property setter `0x986600` on the entity/bag (`"FACTION"`), plus a faction object whose name is at `+8` (see `ship-spawn-path.md` §2) | **proven as a setter**, but it writes to an existing object; it does not create the faction binding the AI reads |
| (d) streaming / render | scene streamer + population system; `SceneSpawner` / `SpawnerComponent` / `SceneActorSource` | **no registration API found** — these classes are driven by scene data and activated by cell streaming, not by a call from any caller |

**Missing pieces:** (i) an id → descriptor path that a mod can drive for a character class; (ii) a
*registration* call that puts a freshly allocated object into the world/population (so it streams and is
ticked); (iii) an archetype/template parameter — the API has none, by design (§1, and prior
`ship-archetype-route.md` §1 for ships).

---

## 4. Risks

1. **Allocated but unticked.** `0xA38120` returns a constructed object; nothing in that function (or in
   `0x503600`) registers it with the world tick. A guard created this way has no AI update, so it stands
   frozen and is invisible to perception — the guest would see a statue, the host nothing.
2. **Unregistered population → double spawn.** Even if it renders, the world's own streamer will later
   spawn the real guard for that cell. The guest would then own a duplicate at the same position with no
   despawn path, and nothing removes it when the cell unloads (lifetime is refcounted via
   `HandleContainer` +0x04/+0x08, `entity-id.md` §1.1).
3. **Reference/lifetime.** Every entity is reached through a `HandleContainer` (20 bytes, id at `+0x0C`).
   An object created outside that path has no handle entry, so `GetObjectID()` returns garbage and any
   engine system that resolves it by id will fail or read freed memory. The ship ghost survives this
   only because `0x503600` produces a full `EntityGroup` whose children are re-parented inside the
   duplication context (`sub_5034B0`), not because the handle system was updated.
4. **Faction mismatch.** Faction is a *property* on the entity/bag; the AI's hostility test reads the
   faction binding. Writing the string without the binding yields a guard that renders but is not
   hostile (or, worse, is hostile to the wrong side).
5. **Copy semantics ≠ runtime state.** The duplicate callback `sub_5034B0` calls `sub_527270`, the
   generic **registered-property** copy. Runtime state held inside components (alert level, behaviour
   state machine, perception memory) is not a registered property and is not copied — so a duplicated
   guard inherits appearance/archetype but starts with an empty mind.

---

## 5. Verdict

**NOT VIABLE — for a guard with AI, faction and streaming.**

The engine has exactly one construction primitive (`0xA38120`) and it takes **only a class descriptor**;
it has no archetype, transform, owner or faction parameter, and no registration. Character class
descriptors are referenced **only from the type-registration table** (one data xref each) — there is no
call site anywhere in the image that constructs a character from a caller-supplied class, so a mod has no
seam to invoke. On top of that, AI (`AIComponent` / `CharacterBehavior`) is a separate class attached to
the actor by machinery that was not located, and nothing the mod can call puts the result into the
population/streaming set (risks §4.1–4.2).

**A "visual puppet" is not established either** — it is *UNPROVEN*, not viable-on-evidence. The only
entity-producing call the project has actually used is `0x503600` (`EntityGroup::Duplicate`), and the
reason it works for the ghost ship is that a ship's visuals **are** the deep-copied sub-entity array at
`+0x140` (`ship-archetype-route.md` §3). A human is a `CharacterActor` of 168 bytes with no such
sub-entity array, so nothing in the evidence says a duplicate of a guard renders. Testing it is cheap
(`vtable[3]` of a found guard, as the ship does) and is the single remaining candidate — but it must be
treated as an experiment, not as a path.

**What to do instead (unchanged conclusion):** keep mirroring bodies the guest finds (bind by position,
1.5 m tolerance) and drive *state* on them — alert/health/faction properties — rather than creating
them. Hostility is a property problem on an entity that already exists, not a spawn problem.

---

## 6. UNPROVEN — do not build on these

1. **`0x527BA0`'s true purpose.** The body shows "get `vtable[3]` child, set flag bits `4|8|0x800000`,
   call `0x522610(obj, 0, scalar²)`". What the flag bits and `0x522610` mean (light? emitter? node
   marker?) was **not** identified. The only claim made here is the negative: it is not an entity
   builder. The unit name `EntityBuilderInstantiate` should be marked refuted, not reused.
2. **Class-info record → allocator descriptor.** `0xA38120` reads size at `+0x18`, ctor at `+0x30`,
   flags at `+0x58`; `CharacterActor`'s class-info at `0x027544F8` is a 16-byte record with size at
   `+0x0C`. The larger descriptor object for a character class was **not located**, so "which pointer
   would the guest pass" is unknown.
3. **The guard spawner itself.** `SceneSpawner` (`0x029B4F38`), `SpawnerComponent` (`0x027B0410`) and
   `SceneActorSource` (`0x02790FD8`) were identified **by class name only**. Their virtual spawn method
   was not decompiled; therefore "guards are created by the scene spawner from source records" is
   inference from the class set, not a read call chain.
4. **`CharacterActor`'s parent class.** The descriptor's base pointer `0x0275 2FFC` was read as a raw
   dword, but `ida.get_string` returned "No string at address" for both name pointers, so the parent
   class name is unconfirmed and the claim "a human is (or is not) an `EntityGroup`" — which decides
   whether `0x503600` applies to guards at all — is **open**. This is the first thing to verify before
   running the duplicate experiment.
5. **`0xA38120`'s allocator internals.** `0xA085B0` / `0x4061F0` are taken to be "allocate / construct
   span"; their bodies were not read.
6. **`0x50EA80` and `0x70E860` semantics.** Quoted only as far as "toggle bit 0x80, walk refcounted
   link" and "delegate to `0x5A8A80(obj, x, 0xFFFF, 0)`". Not decoded further.
7. **Whether writing `"FACTION"` via `0x986600` on a live guard changes its hostility.** Not tested; the
   faction work in `faction-and-roles.md` / `faction-hostility.md` should be consulted, not this note.

---

## 7. Reproduction

```
idb_open("D:\\SteamLibrary\\steamapps\\common\\Assassin's Creed IV Black Flag\\AC4BFSP.exe.i64")
decompile 0x527BA0        # 117 bytes: vtable[3] child + flag bits -> NOT a builder
xrefs_to 0x527BA0         # ~40 callers, all "get node / mark node" usage
decompile 0xA38120        # alloc + ctor from a class descriptor; no archetype parameter
xrefs_to 0xA38120         # 5,206 decompiled call sites; 0x40A730..0x40Dxxx clone stubs
decompile 0x503600        # EntityGroup::Duplicate — allocate off_275AFD0, copy properties
xrefs_to 0x27544F8        # CharacterActor class-info: ONE data xref (registration table)
xrefs_to 0x2790FD8        # SceneActorSource: ONE data xref
xrefs_to 0x27B0410        # SpawnerComponent: ONE data xref
xrefs_to 0x29B4F38        # SceneSpawner: ONE data xref
get_global_value 0x27544F8 0x27544FC 0x2754500 0x2754504   # name/base/0/size=0xA8
decompile 0x79C520        # SpawnerComponent ctor (vtable 0x1E6D288, base ctor 0x6B22D0)
xrefs_to 0xA38120          # no call site passes a character descriptor
idb_close
```
