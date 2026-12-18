# Ship class index — does a runtime-readable class exist?

Status: **partial** — the class *mapper* is fully identified and quoted; whether the entity
carries the index is left **UNPROVEN** with a single named lead (see §6).
Read-only investigation; no live probe was run in this pass.

Tree: `C:\Users\Administrator\ac4-decomp\<VA>.c` (128,340 translation units).

---

## 1. The name table `0x0268FD10` is not referenced by any decompiled code

Searches over the whole tree for `268FD10` (and lowercase) returned **no matches**.
There is no `off_268FD10`, no `aJackdaw` pointer, no code that indexes that array.
Searches for the strings themselves (`Jackdaw|Gun Boat|Ally Ship`) hit **only**
`1045CD0.c` — i.e. the string literals are emitted inline by that one function, not
read from the table.

> Consequence: `0x0268FD10` is a *different*, unreferenced copy of the same names.
> Whatever walks it is not in the decompiled set, or the array is dead localisation
> data. Either way it is **not** a usable runtime seam.

## 2. The real class mapper: `sub_1045CD0` @ `0x1045CD0` (size 151)

`C:\Users\Administrator\ac4-decomp\1045CD0.c`:

```c
// 0x1045CD0  sub_1045CD0  size=151
const char *__stdcall sub_1045CD0(int a1, char a2)
{
  const char *result; // eax

  if ( a2 )
    return "Ally Ship";
  switch ( a1 )
  {
    case 1:  result = "Gun Boat";  break;
    case 2:  result = "Schooner";  break;
    case 3:  result = "Brig";      break;
    case 4:  result = "Frigate";   break;
    case 6:  result = "Man Of War";break;
    case 7:  result = "Jackdaw";   break;
    case 8:
    case 9:
    case 10:
    case 11: result = "Super Ship";break;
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

This is a pure `int -> const char*` mapping. **Signature fact:** the class is an
`int` in the range `0..16` (0 = None, 5 = reserved/skipped, 8..11 collapse to
"Super Ship"), and `a2` is a boolean that *overrides* everything to "Ally Ship".
So the engine's ship-type enum is: `0 None, 1 GunBoat, 2 Schooner, 3 Brig,
4 Frigate, 5 ?, 6 ManOfWar, 7 Jackdaw, 8-11 SuperShip, 12 Qar, 13 Revenge,
14 Begin, 15 Nosso Senhor, 16 Eldorado`.

## 3. A second mapper: `sub_1045BC0` @ `0x1045BC0` (size 127) — the AI type

`C:\Users\Administrator\ac4-decomp\1045BC0.c`:

```c
// 0x1045BC0  sub_1045BC0  size=127
const char *__stdcall sub_1045BC0(int a1)
{
  switch ( a1 )
  {
    case 1:  result = "Close Range"; break;
    case 2:  result = "Coward";      break;
    case 3:  result = "Civilian";    break;
    case 4:  result = "Light";       break;
    case 5:  result = "Chaser";      break;
    case 6:  result = "Tank";        break;
    case 7:  result = "Super One";   break;
    case 8:  result = "Super Two";   break;
    case 9:  result = "Super Three"; break;
    case 10: result = "Super Four";  break;
    case 11: result = "Slave Ship";  break;
    default: result = "Unknown";     break;
  }
  return result;
}
```

`shipType` and `aiType` are **two separate ints** — do not conflate them.

## 4. The only two readers: both build an event property bag

### 4.1 `sub_1051F00` @ `0x1051F00` (size 313)

```c
  v11 = *(this + 2);
  if ( !v11 ) return 0;
  sub_1416110(a2, v11, dword_4E07F84 + 308);
  v13 = (char *)sub_1045CD0(a3, a10);          // a3 = shipType, a10 = isAlly
  sub_986600(a2, "SHIPTYPE", v13);             // wrote string into property bag
  sub_986600(a2, "HITTYPE", a7);
  ... "X"/"Y"/"Z" from floats a4/a5/a6 ...
  sub_986600(a2, "AMMOTYPE", a8);
  ... "HITRATE" ...
  v18 = sub_A2A8D0("%d", a11);
  sub_986600(a2, (char *)off_26910BC, v18);
```

### 4.2 `sub_1070CA0` @ `0x1070CA0` (size 976)

```c
  v4 = *(_DWORD *)(a1 + 8);
  if ( !v4 ) return 0;
  sub_1416110(a3, v4, dword_4E07F84 + 308);
  v6 = (char *)sub_1045CD0(*(_DWORD *)a4, *(_BYTE *)(a4 + 8));   // struct +0 shipType, +8 isAlly
  sub_986600(a3, "SHIPTYPE", v6);
  v7 = (char *)sub_1045BC0(*(_DWORD *)(a4 + 4));                 // struct +4 aiType
  sub_986600(a3, "SHIPAITYPE", v7);
  v8 = sub_A2A8D0("%d", *(_BYTE *)(a4 + 32) != 0);
  sub_986600(a3, "WEAKPOINTD", v8);
  v9  = sub_A2A8D0("%.2f", *(float *)(a4 + 16));  "X"
  v10 = sub_A2A8D0("%.2f", *(float *)(a4 + 20));  "Y"
  v11 = sub_A2A8D0("%.2f", *(float *)(a4 + 24));  "Z"
  v12 = *(_DWORD *)(a4 + 36);      // faction ptr -> *(v12+8) = FACTION name
  ...
  if ( *(_BYTE *)(a4 + 40) )       // boarding event flag
  ...
  sub_986600(a3, "NAME", v20);     // from a4+44 string (board action name)
```

**Payload struct layout recovered from `sub_1070CA0` (the `a4` argument):**

| offset | type | meaning |
|---|---|---|
| +0x00 | int | **shipType** (fed to `sub_1045CD0`) |
| +0x04 | int | aiType (fed to `sub_1045BC0`) |
| +0x08 | char | isAlly (forces "Ally Ship") |
| +0x10,1C.. | float | X, Y, Z |
| +0x20 | char | weakpoint flag |
| +0x24 | ptr | faction object, name at +8 |
| +0x28 | char | boarding flag |
| +0x2C | ptr/char* | board action name ("Sink Fight", "Board Reset Wanted Level", "Board Add To Fleet", "Board Repair", "Board Other") |

Both writers are pure formatting → they only ever *print* the class. Consistent
with the earlier finding that `SHIPTYPE` is event payload only.

## 5. Registration site — `sub_10A20E0` (this is the seeding point)

`C:\Users\Administrator\ac4-decomp\10A20E0.c`, lines 96 and 99:

```c
  v11 = sub_106A9C0(this, sub_1051F00);
  v13 = sub_106AA30(this, sub_1070CA0);
```

So `sub_1051F00` and `sub_1070CA0` are **registered callbacks** (`sub_106A9C0` /
`sub_106AA30` take a function pointer and a `this`) on two event types. They are
not called directly from ship logic; the engine invokes them per event.

`sub_1045CD0` therefore has **exactly two callers in the entire tree**, both event
serialisers. There is no other code path that reads a ship class.

---

## 6. Verdict

**No runtime-readable ship class index was found in the decompiled image behind the
entity/component route; the class exists as an `int` in a per-event payload struct
whose layout is now known.**

Concretely:
* The class **is** a small int (`0..16`) and the mapping is exact (`sub_1045CD0`).
* It reaches code only through an **event payload** (`+0` of the struct used by
  `sub_1070CA0`, and arg `a3` of `sub_1051F00`), i.e. the same event-only route that
  was already proven for `SHIPTYPE`. So it is *observed* per event but not *stored*
  on the entity in any place this sweep could see.
* The image-side table at `0x0268FD10` has **no code readers at all** — it is dead
  data or written by non-decompiled code.

### Single remaining lead (unproven, highest value)
`sub_10A20E0` registers the two serialisers; find the **raiser** of those events —
the function that fills the `a4` struct's `+0` (shipType) and `+4` (aiType) before
the callback fires. That filler necessarily reads or computes the class from live
ship state, so it is the place where an entity-side field (or an archetype pointer)
would be visible. `sub_10A20E0` itself should be read in full first (~lines 60-110)
to name the event objects, then `xrefs_to` its event-dispatch call.

### UNPROVEN list
1. Whether `shipType` is stored on the entity, its archetype, or computed on the fly
   from hull/archetype data at event-raise time. **Not established.**
2. `WatercraftAttributes` (id 91423769, 0xC4) bytes `0x80..0xC4` and the
   destructor-released handles at `0x90..0xCC`: not examined in this pass — no ctor/dtor
   was quoted, so no claim is made about them either way.
3. Archetype/template object reachability from the entity: not examined as code
   (`SailManager`, `ShipPhysicComponent`, `AIComponent` numeric comparisons were not
   enumerated). No candidate is asserted here.
4. `case 5` of `sub_1045CD0` (falls to `default` → "None") — whether ship type 5 is a
   real type or a gap.
5. Whether an `int 0..16` field, if it exists, is *readable by the proxy* from a stable
   entity offset — requires a live probe, not done here.

**Practical answer for the proxy today:** do not look for a class field; the only
verified mapping is `int -> name` in `sub_1045CD0` (`0x1045CD0`), reachable as data
(0..16) if you ever obtain the index. Until lead §6 is closed, the hull-size
heuristic remains the only *proven* discriminator.
