# Streaming spawn path — how the world actually creates characters

**Status:** static RE, SP idb `ref\ida\AC4BFSP.exe.i64` (imagebase `0x400000`). Session `071259a1` opened
this pass; it **self-terminated via idle TTL before `idb_close` could be issued** ("Session not found" on
the last query). Everything below is quoted from `ida.decompile` / `ida.get_bytes` / `ida.find_bytes` /
`ida.xrefs_to` / `ida.xref_query` output captured this pass, or from the two prior notes
`scripted-spawner.md` and `spawn-params-lead.md` (which I re-read this pass). Nothing was executed in-game.

**Question it answers:** given that "no character spawn, zero call sites" was the *method-invalid* verdict
this job corrects — how does the world actually turn a class into a live object, and what can a mod call?

---

## 0.0 Read this first: the spawn question this file was opened for is **already answered elsewhere**

This file was commissioned to find how the world creates characters, on the premise that no spawn path was
known. That premise is false, and the answer was on disk before this file was written:

- `SPAWN-RETHINK.md` §15 (repo root, L474-513): *"**The spawn is possible and now implemented.** … our §12–14
  'cannot spawn' conclusion was wrong (it was the naive routes that fail, not the engine)."*
- The route, verified in game 2026-10-11: cached `RowSelector` at `0x04DEEF90` → `RowSelector::Duplicate`
  (`0x7A3BD0`) → `EntityBuilder::BuildEntityWithSelector` (`0x5FAC00`) → `world->AddEntity` (`0x70E860`).
- Artifact: `dist/spawnbody-v1/EVIDENCE-two-edwards.png` (3,977,707 B, 2026-10-11 19:47).
- Limitation recorded in `dist/spawnbody-v1/NOTE.txt`: *"spawn works, but the body **GLIDES** (no
  animation/locomotion) — not a shippable co-op build."* The animation half is the pose/rig problem now
  reachable through the bone name map (`ac4-bone-name-map.md`).

So this file's standing value is **two things only**: (1) the corrected negative in §0.1–§0.3, and (2) the
generic `sub_A38120` construct path and the 6,064-caller intersection. It is **not** the spawn recommendation,
and nothing here should be cited as "the route a mod should take" — `EntityBuilder` is, because it is proven
in game.

**One more defect, mine, found while reconciling this file.** In the session that commissioned this job I
quoted "`CharacterActor` descriptor `0x0275450C` appears **0 times** as a dword" as evidence that descriptors
must be resolved at runtime. That address is wrong — it is `0x027544F8 + 0x14`, the *class-id field*
(§0.1). Measured directly against `AC4BFSP.exe` (45,056,040 B):

```
0x027544F8  (the class map's CharacterActor descriptor)  -> 1 occurrence as LE dword
0x0275450C  (the value I quoted)                          -> 0 occurrences
0x02744B30  (the factory's descriptor arg, off_27433D0)   -> 1 occurrence
```

The class map had held the correct address all along (`class-info-map.tsv`: `0x01E47070 | 0x027544F8 |
34170278 | CharacterActor`). This is the **fifth recorded instance** of the same failure — a conclusion
reached without querying the artifact that already contained the answer — and the first one committed by the
session that had just written rule 11. The *conclusion* survives, but on this file's evidence (6,064 callers,
0 with an immediate descriptor), not on the "0 occurrences" scan.

---

## 0. The correction — the old negative was wrong on three independent counts

The prior work concluded "no character spawn path" because it searched for the descriptor **address as a
stored dword** and found nothing. That negative is defective on three separate grounds, each alone
sufficient to void it:

### 0.1 The address it searched was the *class-id field*, not the descriptor

The class map (`ops/evidence/class-info-map.tsv`) row 27:

```
vtable_va   class_info_va   class_id    class_name      ... object_size
0x01E47070  0x027544F8      34170278    CharacterActor  ...
```

`class_info_va` = `0x027544F8`. The dispatch under correction quoted **`0x0275450C`** — which is
`0x027544F8 + 0x14`, i.e. the address of the **class-id field**, not the start of the record. Read of the
real record (`get_bytes 0x27544F8, 0x40`):

```
+0x00: 0x2754478    +0x04: 0x2752ffc    +0x08: 0x0
+0x0c: 0x01e45fa8   -> "CharacterActor"   (name ptr; get_string 0x1e45fa8 == "CharacterActor")
+0x10: 0x16c13f1a   (base id — matches the dispatch's "base id 0x16C13F1A")
+0x14: 0x020965a6   (= 34170278 = class id, i.e. crc32("CharacterActor"))
+0x18: 0x4c = 76    (obj size — matches the dispatch's "76 B")
+0x1c: 0x4
```

So the "76 B" and "base id 0x16C13F1A" in the dispatch are correct, but the descriptor is **`0x027544F8`**,
and the earlier pointer search was aimed at `0x0275450C` (the class-id field). No code stores a pointer to
a *field*; hence the trivially-empty result.

### 0.2 The byte patterns searched were *not* the descriptor's address

`scripted-spawner.md` §3.3 recorded the search that "proved" no stored pointer to CharacterActor's
class-info:

```
find_bytes "F8 44 75 00"  ->  []   n=0
find_bytes "F8 44 35 02"  ->  []   n=0
```

Little-endian bytes of `0x027544F8` are `F8 44 75 02`. Neither pattern above matches:
`F8 44 75 00` = `0x007544F8` (high byte dropped), `F8 44 35 02` = `0x023544F8` (byte 2 `35` vs `75`).
The correct pattern `F8 44 75 02` was **never searched**. (This is arithmetic, not a guess: the byte
expansion of the address is unambiguous.)

### 0.3 The conceptual model — descriptors arrive via a pointer slot, never as an immediate

The construction primitive `sub_A38120(desc, 0)` is **always** fed a descriptor that was loaded from a
global pointer slot (`off_XXXXXX`), never a `push <descriptor_addr>` immediate. Searching for the descriptor
address as a dword therefore answers the wrong question — see §2. The only reason the SceneSpawner
descriptor *was* findable as a dword (`scripted-spawner.md` §3.3: `find_bytes "38 4F 9B 02"` → `0x29af68c`)
is that its pointer slot happens to sit in a scanned data segment; a class reached by class-id lookup has no
such slot.

---

## 1. The construction primitive (verbatim)

```
sub_A38120(int a1 /*descriptor*/, int a2):
  result = a2;
  if (!a2) {
    v3 = *(_DWORD *)(a1 + 24);                 // size @ +24
    v4 = sub_A085B0(v3, *(_BYTE *)(a1 + 88) & 0x7F, dword_4DD5EE0);
    v5 = sub_4061F0(v3, 1, v4);
    (*(void (__cdecl **)(int))(a1 + 48))(v5);  // ctor @ +48
    return v5;
  }
  return result;
```

`__cdecl`, two args, no `this`, no manager context. It reads **size @ +24**, **flag @ +88**, and calls the
**ctor @ +48**. It touches no world state beyond the allocator global `dword_4DD5EE0`.

---

## 2. Descriptor layout (verified by byte read, not inferred)

Two records were read this pass, both consistent with `sub_A38120`:

| descriptor VA | size @+24 | ctor @+48 | other |
|---|---|---|---|
| `0x2744b30` (target of `off_27433D0`) | `0xc` (12) | — | +0 = `0x27433b0`, +0x10 = `0x62a02667`, +0x14 = `0xd0982421` |
| `0x2745e30` (target of `off_2744144`) | `0x110` (272) | `0x4141a0` | +0 = `0x2744068` |
| `0x28F25B8` (**PlayerActor** class-info) | — | `0x1216E90` | `find_bytes "90 6E 21 01"` → 1 hit @ `0x28f25e8` = `0x28F25B8 + 0x30` |

The `0x28F25B8` row is decisive: the dispatch's "ctor chain 0x1216E90" is stored at `+0x30` (= +48) of the
PlayerActor class-info, exactly where `sub_A38120` reads its ctor. The class-info record **is** the
descriptor that `sub_A38120` consumes; its identity fields sit at `name@+0xc`, `base_id@+0x10`,
`class_id@+0x14`, `size@+0x18`.

---

## 3. Call-site intersection — every sampled caller loads the descriptor from memory

`xref_query(0xA38120, direction=to, xref_type=code)` → **`total = 6064`** code xrefs, spanning
`0x40A730` → `0x19A9740`. (The dispatch's "~5,200" is the cached-tree estimate; 6064 is the idb count.)

Five call sites decompiled this pass — all five load the descriptor from a global pointer slot, none use an
immediate descriptor address:

```
sub_40A730:  v4 = sub_A38120((int)off_27433D0, a2);            // off_27433D0 = 0x2744b30
sub_40AF30:  v4 = sub_A38120((int)off_27438D0, a2);            // off_27438D0 = 0x2744fd0
sub_40B180:  v4 = sub_A38120((int)off_2743918[0], a2);         // off_2743918 = 0x2745170
sub_40CAA0:  v4 = sub_A38120((int)off_2744144, a2);            // off_2744144 = 0x2745e30
sub_12A7CD0: v4 = sub_A38120((int)off_29049F4, a2);            // then ~50 field copies
```

A sixth, from the prior note, confirms the same shape for a spawner record:

```
sub_15F4EA0 (SceneSpawner clone, scripted-spawner.md §3.2):
  v4 = sub_A38120(off_29AF68C, a2);    // off_29AF68C = 0x029B4F38 = SceneSpawner class-info
```

`get_global_value` on the slots: `off_27433D0 → 0x2744b30`, `off_2743918 → 0x2745170`,
`off_27438D0 → 0x2744fd0`, `off_2744144 → 0x2745e30`. These are one-per-class descriptor pointer slots in
the `0x274xxxx` data region; each per-class factory hardcodes *its* slot.

**Reading:** these are per-class factories — each constructs a *specific, hardcoded* class, then copies
fields (`sub_40A730` copies `this+8`; `sub_12A7CD0` copies ~50 fields via `sub_A2D870`/`sub_A275A0`).
They are not the generic "pick a class from a table" driver.

---

## 4. The descriptor → object resolver — **UNPROVEN**

```
CLAIM:   a function maps class-id (u32 / crc32) -> class-info pointer (descriptor) and is what the
         streaming/population path calls before sub_A38120.
METHOD:  decompiled the three named candidates and the surrounding primitives:
           sub_102DD6F0  -> get_bytes 0x102DD6F0 = all 0x00; disasm "No segment found". Not a function here.
           sub_1038330   -> a component *getter*: walks a 12-byte-element list comparing type ids
                            (*(v+44)/*(v+46)) and returns *(v+100). It does not map id -> class-info.
           sub_44F560    -> __thiscall linear search over a 12-byte-element list: `while (a2 != *v3) v3 += 3;`
                            returns the matching element. Searches a *component* list, not the global table.
         find immediate on class ids (34170278, 4229420546) -> session died before the result returned.
COVERED: the three candidates above; xrefs_to on class-info records (CharacterActor 0x27544F8 -> 1 data
         ref @0x2753018, a linked record); the class-info records' +0/+4 fields point into a crc32-keyed
         structure (0x2754478 holds 0x94, 0xdffb3557, 0xf193915c, ...) that is NOT decoded.
NAMES:   n/a — the claim does not rest on a symbol name.
VERDICT: UNPROVEN
```

The resolver is almost certainly the "consumer of the scene records" that the prior notes could not locate:
`scripted-spawner.md` §7 UNPROVEN 1 ("the scene streamer / population manager … was not located") and
`spawn-params-lead.md` §6 ("where a character body is actually constructed is still unknown"). This pass
**did not** close that gap either; it only closes the *negative* that claimed the construction primitive
was unreachable.

---

## 5. The streaming chain (quoted where verified)

| step | what happens | evidence |
|---|---|---|
| 1. sector/cell load | scene data is **deserialized** into source records (`SceneSpawner`, `SceneActorSource`) | `sub_15D3D50` (`vtable[2]`): `sub_9FBAD0(a2, this+104, off_29AF670[0])` … stream field-reads (`scripted-spawner.md` §3.1) |
| 2. class selection | class-id → class-info pointer | **[UNPROVEN]** — resolver not located (§4) |
| 3. construct | `sub_A38120(class_info, 0)` reads size@+24, allocs, calls ctor@+48 | verbatim §1 |
| 4. attach components | `sub_507020(entity, instance, class_id)` → `sub_506570` appends class-id to the entity's component array (214 callers) | `registration-driver.md` §3 |
| 5. register | `sub_12350A0` (naval virtual, vtable slot `0x26a1610`) inserts the entity into the naval manager (`+0x3EE++`) | `registration-driver.md` §1–2 |
| 6. tick | vtable dispatch on the constructed object | structural (vtable slots called on `v2` in `sub_12350A0`) |

Steps 1, 3, 4, 5 are quote-backed. Step 2 (class-id → descriptor) and the *character-side* analogue of step
5 (the naval `sub_12350A0` is ship-only; a character manager insert was not found — `registration-driver.md`
§4) remain **[UNPROVEN]**.

---

## 6. Callable API verdict — what a mod can actually drive

| operation | callable from an injected DLL? | why |
|---|---|---|
| `sub_A38120(desc, 0)` | **YES** | `__cdecl`, no context; needs only a descriptor pointer + the allocator global |
| read a descriptor pointer from a slot | **YES** | `*(void**)0x29AF68C` = SceneSpawner class-info; the `off_274xxxx` slots are plain globals |
| per-class factories (`sub_40A730`, `sub_12A7CD0`, …) | **YES** (thiscall, need `this`) | each hardcodes its class; produces that specific object |
| `SceneSpawner` clone `sub_15F4EA0` | **YES**, but yields a **record** | `sub_A38120(*(void**)0x29AF68C, 0)` + field copies — "a record with no reader is inert" (`scripted-spawner.md` §6) |
| construct a **character body** (CharacterActor) | **NO** as demonstrated | CharacterActor class-info `0x027544F8` has ctor `NULL` at +48 (abstract base, `0x16C13F1A` shared by 20+ subclasses); a concrete actor class + its slot must be chosen |
| request a cell population / drive the streamer | **NO** | the consumer of scene records (streamer / population manager) was not located in this pass nor in `scripted-spawner.md` |

**Bottom line.** The construction primitive is reachable and plain-cdecl: a DLL can call
`sub_A38120(descriptor, 0)` with a descriptor it read out of a known slot, and can call the per-class
factories. What is still **not** demonstrated is (a) the class-id → descriptor resolver and (b) the manager
that registers a freshly constructed character into the world and ticks it. Those two remain the open seam —
exactly the "consumer of the spawner records" that `scripted-spawner.md` §7 already named — and this pass
does not remove that block; it removes the false claim that the *descriptor* was unreachable.

---

## 7. Reproduction (this pass)

```
idb_open  D:\AC4-RE\ida\AC4BFSP.exe.i64            -> session 071259a1
decompile 0xA38120                                  # ctor primitive: size@24, ctor@48, flag@88
xref_query 0xA38120 to code (offset 0,1000,...,5000)# total 6064, range 0x40A730..0x19A9740
decompile 0x40A730 0x40AF30 0x40B180 0x40CAA0 0x12A7CD0   # all load desc from off_* slot
get_global_value 0x27433D0 0x2743918 0x27438D0 0x2744144  # -> 0x2744b30 / 0x2745170 / 0x2744fd0 / 0x2745e30
get_bytes 0x27544F8 0x40                            # CharacterActor class-info (name @0xc, baseid @0x10, id @0x14)
get_string 0x1e45fa8                                # "CharacterActor"
find_bytes "90 6E 21 01"                            # 1 hit @0x28f25e8 = PlayerActor class-info +0x30 (ctor)
find_bytes "1A 3F C1 16"                            # base id 0x16C13F1A shared by 20 actor-class records
# session 071259a1 self-terminated (idle TTL) before idb_close
```
