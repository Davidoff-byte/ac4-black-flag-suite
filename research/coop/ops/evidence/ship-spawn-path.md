# Ship spawn path & owner of the property bag — static RE

Plan item following `ops/evidence/ship-archetype-route.md` (read first; nothing there is re-derived).
Image: `D:\SteamLibrary\steamapps\common\Assassin's Creed IV Black Flag\AC4BFSP.exe.i64`
(IDA Pro 9.3 via `ida` MCP, session opened + closed 2026-11-08). Every body below is a decompiler
transcription of the pinned image, tagged with its VA. Nothing here was executed in the game.

**Headline:** the `"SHIPTYPE"` / `"SHIPAITYPE"` / `"NAME"` / `"FACTION"` bag is **not** the ship's
property bag. It is the **payload bag of a naval event** (`NAVAL_SINK`, `NAVAL_SHOOT`, …), filled by the
event handler at event-dispatch time. The values are produced *from* an engine-side event record by two
`enum -> display string` helpers, and nothing consumes those strings to build or stream a ship. This
invalidates the "live-write SHIPTYPE into the ghost's bag" falsifier that the prior note proposed.

---

## 1. Who owns the bag — the registration

`sub_10A20E0` (size `0x5A6`) is the naval-layer registration function. It registers each naval event's
handler and binds it to a script name:

```c
// 0x10A20E0  naval event registration (excerpt)
v9  = sub_1082700(a1, sub_109B7A0); /*0x10a220b*/
sub_9CBA90("NAVAL_STOP", v9);       /*0x10a221b*/
v10 = sub_106A9C0(a1, sub_1051F00); /*0x10a222c*/
sub_9CBA90("NAVAL_SHOOT", v10);     /*0x10a223c*/
v11 = sub_106AA30(a1, sub_1070CA0); /*0x10a224d*/
sub_9CBA90("NAVAL_SINK", v11);      /*0x10a225d*/
v12 = sub_106AAA0(a1, sub_1097D10); /*0x10a226e*/
sub_9CBA90("NAVAL_CONFLICT", v12);  /*0x10a227e*/
v13 = sub_106AB10(a1, sub_1051D20); /*0x10a228f*/
sub_9CBA90("NAVAL_COLLISION", v13); /*0x10a229f*/
v14 = sub_106AB80(a1, sub_105B5D0); /*0x10a22b0*/
sub_9CBA90("PLAYER_CARGO", v14);    /*0x10a22c0*/
v15 = sub_106AA30(a1, sub_1051DF0); /*0x10a22d1*/
sub_9CBA90("SPYGLASS_USED", v15);   /*0x10a22e1*/
```

So the **only two functions in the image that read `"SHIPTYPE"` are the `NAVAL_SINK` and `NAVAL_SHOOT`
event handlers** (see §2/§4 — they are the sole xrefs to the enum→name helpers as well).

## 2. The bag owner chain (quoted)

`sub_1070CA0` is the `NAVAL_SINK` handler (size `976`). Its third argument, `a3`, is the bag; **every**
`sub_986600` (0x986600, the string-keyed setter from the prior note) call targets `a3`:

```c
// 0x1070CA0   NAVAL_SINK handler   (bag = a3, event record = a4)
char __userpurge sub_1070CA0@<al>(int a1@<ecx>, char *a2@<ebp>, int a3, int a4)
{
  v4 = *(_DWORD *)(a1 + 8);                      /*0x1070cd0*/   // ship / entity handle
  v31 = v4;
  if ( !v4 ) return 0;                           /*0x1070cd4*/
  sub_1416110(a3, v4, dword_4E07F84 + 308);      /*0x1070ce0*/   // bind object+class into the bag
  v6 = (char *)sub_1045CD0(*(_DWORD *)a4, *(_BYTE *)(a4 + 8));   /*0x1070cf6*/
  sub_986600(a3, "SHIPTYPE", v6);                /*0x1070cfd*/
  v7 = (char *)sub_1045BC0(*(_DWORD *)(a4 + 4)); /*0x1070d16*/
  sub_986600(a3, "SHIPAITYPE", v7);              /*0x1070d1e*/
  ...
  sub_986600(a3, "FACTION", v13);                /*0x1070d48*/   // from *(*(a4+36) + 8)
  ...
  sub_986600(a3, "NAME", v20);                   /*0x1070dde*/   // from a4+40/a4+44 boarding state
  sub_986600(a3, "BOARDINGOBJKILLCREW", v23);    /*0x1070e2d*/
  ...
  return 1;
}
```

What `a4` is (read off the same body, all quoted lines): a **plain engine-side event record**

| offset | use in the body |
|---|---|
| `a4 + 0` | `sub_1045CD0(...)` → ship class enum (`int`) |
| `a4 + 4` | `sub_1045BC0(...)` → ship AI type enum (`int`) |
| `a4 + 8` | ally flag (`_BYTE`), passed as `sub_1045CD0`'s 2nd arg |
| `a4 + 16/20/24` | `X`/`Y`/`Z` as `%f` |
| `a4 + 32` | "weak point destroyed" flag |
| `a4 + 36` | faction object, name at `+8` |
| `a4 + 40` | boarding flag; `a4 + 44` boarding kind string |
| `sub_1137A90(v31)` → `v32`, `v32+632` flag bits, `+96`/`+100`/`+104`/`+108`/`+112`/`+116` counters | per-boarding-object kill flags |

The sibling `NAVAL_SHOOT` handler takes the bag in the *other* argument (`a2`) — the wrappers
`sub_106A9C0` / `sub_106AA30` shuffle positions:

```c
// 0x1051F00   NAVAL_SHOOT handler  (bag = a2)
char __thiscall sub_1051F00(_DWORD *this, int a2, int a3, int a4, int a5,
                            int a6, char *a7, char *a8, int a9, char a10, int a11)
{
  v11 = *(this + 2);                              /*0x1051f08*/   // = entity handle
  if ( !v11 ) return 0;                           /*0x1051f0b*/
  sub_1416110(a2, v11, dword_4E07F84 + 308);      /*0x1051f10*/
  v13 = (char *)sub_1045CD0(a3, a10);             /*0x1051f2b*/
  sub_986600(a2, "SHIPTYPE", v13);                /*0x1051f32*/
  sub_986600(a2, "HITTYPE", a7);                  /*0x1051f3a*/
  ...  /* "X","Y","Z","AMMOTYPE","HITRATE", off_26910BC */   /*0x1051f46..0x1051f8a*/
}
```

**Conclusion (owner):** the bag that `0x986600` mutates is **the event-argument bag created by the
event/script dispatch layer**, not a component or a field of the ship entity. `0x986600` is the generic
"set string property" method of that bag: it has **309 code xrefs** across the image
(`0x13DD581…`, `0x15D5D30…`, `0x1613093…` — other event/objective handlers), and only these two of them
are about ships. The ship itself is reached by the handler through `*(a1+8)` / `*(this+2)` and the event
record `a4` — i.e. **from outside** the bag.

Consequence for a live reader: resolving `"SHIPTYPE"` from a live ship entity is **not possible** by
walking `bag+4` / `bag+0x0A`, because the ship does not own such a bag at all.

## 3. Consumers of `"SHIPTYPE"` — `enum -> display string`, nothing else

```c
// 0x1045CD0   ship class enum -> display name   (size 151)
const char *__stdcall sub_1045CD0(int a1, char a2)
{
  if ( a2 ) return "Ally Ship";
  switch ( a1 )
  {
    case 1:  result = "Gun Boat";  break;
    case 2:  result = "Schooner";  break;
    case 3:  result = "Brig";      break;
    case 4:  result = "Frigate";   break;
    case 6:  result = "Man Of War";break;
    case 7:  result = "Jackdaw";   break;
    case 8: case 9: case 10: case 11: result = "Super Ship"; break;
    case 12: result = "Qar";       break;
    case 13: result = "The Revenge"; break;
    case 14: result = "Begin";     break;
    case 15: result = "Nosso Senhor da Compreensao"; break;
    case 16: result = "The Eldorado"; break;
    default: result = "None";      break;
  }
  return result;
}
```

```c
// 0x1045BC0   ship AI-type enum -> display name   (size 127)
switch ( a1 ) { 1 "Close Range"; 2 "Coward"; 3 "Civilian"; 4 "Light"; 5 "Chaser";
                6 "Tank"; 7 "Super One"; 8 "Super Two"; 9 "Super Three";
                10 "Super Four"; 11 "Slave Ship"; default "Unknown"; }
```

Xrefs (`ida_xrefs_to`):

| target | xrefs | meaning |
|---|---|---|
| `0x1045CD0` | `0x1051F39`, `0x1070CFD` | **only** the two naval handlers above |
| `0x1045BC0` | `0x1070D16` | **only** the `NAVAL_SINK` handler |
| `0x986600` | 309 code xrefs | shared generic string-property setter |

So `"SHIPTYPE"` is a **reporting/UI string**, derived from an int at the moment an event fires. No code
path in the image takes a `SHIPTYPE` *string* and spawns, binds or re-streams anything. **Writing a
different `SHIPTYPE` value into such a bag therefore cannot change a hull** — the bag is an output, and
it is discarded with the event. This is the single most useful negative in this note.

## 4. Correction to `ship-archetype-route.md` §3

The `0x1045D00` "metadata array" is not a record table with a 9-byte stride. It is the **switch jump
table of `sub_1045CD0`**: `ida_xrefs_to(0x1045D00)` gives exactly one xref, `0x1045CFB`, which lies
inside `sub_1045CD0` (`0x1045CD0..0x1045D67`), and `0x1045D28` is referenced only from `0x1045D68`
(data) — i.e. table slot → the small `mov eax, offset <name>` block that slot jumps to. The bytes
`5D C2 08 00 B8` seen in the earlier dump are `retn 0xC` of the preceding function followed by
`B8 <imm32>` (`mov eax, imm32`). There is no per-value id, no stride and no `0xB8` field to decode.
The name table at `0x0268FD10` is real; the thing pointing at it is compiler-generated dispatch code.

(Exact slot→case assignment inside the table is **not** asserted — see UNPROVEN 3.)

## 5. World spawn path for an AI ship of a chosen class — **not found**

What was checked, and what it returned:

1. `ida_func_query(filter="*Ship*")` → **0 named functions**. The image has no symbol surfacing a ship
   factory; everything is `sub_XXXX`.
2. The only `enum -> class` mapper, `sub_1045CD0`, is referenced from the two event handlers and from
   nowhere else (§3). So the class enum is never handed to a constructor.
3. `sub_1045D00` is a jump table (§4), so there is no archetype/class descriptor array to index into.
4. The already-proven duplicate path (`0x503600`) remains the only ship-producing call located so far,
   and it takes no class argument (`ship-archetype-route.md` §1).

Closest unread lead, from the same registration function — eight registrations on `a1+4840 … a1+4940`
plus five registry getters:

```c
// 0x10A20E0 (excerpt, same function as §1)
sub_796370(a1 + 4852, a1 + 4868); /*0x10a2127*/
sub_796370(a1 + 4852, a1 + 4940); /*0x10a2139*/
sub_796370(a1 + 4852, a1 + 4892); /*0x10a214b*/
sub_796370(a1 + 4852, a1 + 4904); /*0x10a215d*/
sub_796370(a1 + 4852, a1 + 4880); /*0x10a216f*/
sub_796370(a1 + 4852, a1 + 4916); /*0x10a2181*/
sub_796370(a1 + 4852, a1 + 4840); /*0x10a2193*/
sub_796370(a1 + 4852, a1 + 4928); /*0x10a21a5*/
v4 = sub_128C890(); sub_777350(a1 + 4852, v4); /*0x10a21aa*/
v5 = sub_128C9B0(); sub_777350(a1 + 4852, v5); /*0x10a21bb*/
v6 = sub_128C950(); sub_777350(a1 + 4852, v6); /*0x10a21cc*/
v7 = sub_5D8B20();  sub_777350(a1 + 4852, v7); /*0x10a21dd*/
v8 = sub_17D9E60(); sub_777350(a1 + 4852, v8); /*0x10a21ee*/
```

Eight records at `+4840/+4868/+4880/+4892/+4904/+4916/+4928/+4940` is consistent with **one record per
ship class**, registered into a registry object at `a1+4852`. That is a *candidate* class registry, but
neither its element layout nor any consumer was read — it is a lead, not a finding (UNPROVEN 2).

## 6. Verdict

**NEITHER** — and the falsifier proposed in the prior note is now **excluded by evidence**, not merely
unproven.

- **Archetype swap: impossible via the properties.** `"SHIPTYPE"`/`"SHIPAITYPE"` are *outputs* of
  `enum -> string` helpers (`0x1045CD0`, `0x1045BC0`) written into a transient **event payload bag** by
  two event handlers (`0x1070CA0`, `0x1051F00`). Nothing reads a `SHIPTYPE` string. Setting a different
  value re-streams nothing, because no code path from a string to a mesh exists in this image. Ship body
  identity remains the copied sub-entity array at `+0x140` (prior note §1).
- **Spawn path: not located, therefore not callable.** No named ship factory; the class mapper has only
  the two event xrefs; the "class table" in the prior note is a jump table. The only confirmed
  ship-producing call remains `EntityGroup::Duplicate` (`0x503600`).
- **What to do instead (unchanged conclusion, now better supported):** treat the ghost's *visual*
  difference as a **sub-entity/mesh problem**, not a property problem — i.e. the remaining option is to
  find the code that builds the `+0x140` sub-entity array for a given class, or to read the
  `+4840…+4940` class records (lead §5) for a template the world itself instantiates.

## 7. UNPROVEN (do not build on these)

1. **Which object is `a1` in the handlers and how the bag is allocated.** The registration wrapper
   `sub_106AA30` **failed to decompile** (`Decompilation failed at 0x106aa30 (address: 0x106aa41)`), so
   the call-site argument order that makes `a3` the bag is read from the handler bodies only. The bag's
   class and allocator were not identified; "owned by event dispatch" is inferred from *who writes it*,
   not from a read of the construction site.
2. **The eight `a1+4840…+4940` records.** Element size, type and consumer unread. The "one per ship
   class" reading is inference from the count (8) — not a decoded layout.
3. **The `0x1045D00` jump-table slot→case mapping.** Only the two xrefs quoted in §4 were read; the
   table was not walked slot by slot.
4. **`sub_1416110(bag, entity, dword_4E07F84 + 308)`.** Its meaning ("bind object + class into bag") is a
   guess from the arguments; the body was not read.
5. **`sub_1137A90(v31)`** (returns the object whose `+632` flag bits gate the boarding-object counters)
   was not identified as a component lookup vs. an entity cast.
6. **Whether `NAVAL_SINK`/`NAVAL_SHOOT` are the only places `SHIPTYPE` semantics matter.** Only string
   reads were searched; a numeric ship-type field on an entity that never becomes a string would not
   appear. (`WatercraftAttributes` remains undecoded, prior note UNPROVEN 4.)
7. **`sub_1045CD0`'s `a2` flag** is assumed to be the "ally" byte; it is passed straight from `a4+8`
   (`sub_1045CD0(*(_DWORD *)a4, *(_BYTE *)(a4 + 8))`) and returns `"Ally Ship"` when non-zero.

## 8. Reproduction

```
idb_open("D:\\SteamLibrary\\steamapps\\common\\Assassin's Creed IV Black Flag\\AC4BFSP.exe.i64")
xrefs_to 0x986600            # 309 code xrefs - generic string-property setter of event bags
xrefs_to 0x269113C           # the "SHIPTYPE" literal: data refs at 0x1051F3F, 0x1070D03
decompile 0x10A20E0          # naval event registration: NAVAL_SINK/NAVAL_SHOOT handlers
decompile 0x1070CA0          # NAVAL_SINK handler - fills the bag from event record a4
decompile 0x1051F00          # NAVAL_SHOOT handler - same, bag in a2
decompile 0x1045CD0          # ship class enum -> "Jackdaw"/"Brig"/... (only 2 xrefs, both handlers)
decompile 0x1045BC0          # ship AI type enum -> "Close Range"/... (1 xref)
xrefs_to 0x1045D00 0x1045D28 # jump table of 0x1045CD0, not a metadata array
xrefs_to 0x1070CA0 0x1051F00 # single data xref each: from sub_10A20E0
func_query filter="*Ship*"   # 0 results - no named ship factory
idb_close
```
