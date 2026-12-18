# Guard AI alert / search state — can it be synced?

**Job:** plan item **X11**. Static RE only. No source modified, game not launched, IDB **not** opened
(the decompiled tree answered every question asked; nothing here came from a live process).
**Binary:** `D:\SteamLibrary\steamapps\common\Assassin's Creed IV Black Flag\AC4BFSP.exe`, base `0x400000`.
**Decomp tree:** `C:\Users\Administrator\ac4-decomp\` (128,340 `.c` files, one per function VA).
**Method:** class-id → descriptor (`ops/tools/class_size.py`) → class-info/vtable table
(`ops/evidence/class-info-map.tsv`) → vtable literal → ctor/dtor → vtable slots read from the tree.

**Verdict: `state field found: n (one candidate, unproven)` — `syncable: c`.**
There is **no proven single alert dword** on the guard. The component that carries a human's AI is
`AIComponent` / its concrete subclass `CharacterBehavior`; both take their per-actor state through
**sub-object delegation** (fields `+0x1C`, `+0x24`) and **reflection-bound property objects**
(`+0xF0`, `+0xF4`, `+0xF8`), not a flat enum that a peer can poke. The transitions
(idle → suspicious → combat) were **not located** in this job — see §6.

---

## 1. The AI-bearing component on a human NPC — confirmed ids

```
py -3.14 ops/tools/class_size.py 870870259
   870870259   descriptor 0x27686DC  size=0xE0 (224)  base=0xCB0F23F4
```

`0x33E86CF3` = `crc32("AIComponent")` — so the component on a human is literally `AIComponent`
(verified by computing the CRC, not assumed). Raw descriptor bytes (`ops/tools/class_size.py` layout,
base id at −4, own id, size at +4):

```
027686D4  01E4EF84  "AIComponent"     <- name
027686D8  CB0F23F4                    <- base id (unnamed base)
027686DC  33E86CF3                    <- own id  = crc32("AIComponent")
027686E0  000000E0                    <- object size
```

`ops/evidence/class-info-map.tsv` gives the vtable and the class-info record for it:

| class | class id | vtable | class\_info | size |
|---|---|---|---|---|
| `AIComponent` | 870870259 | `0x01E4FAB0` | `0x027686C8` | `0xE0` (from descriptor) |
| **`CharacterBehavior`** | **4052980060** | **`0x01E46778`** | `0x02754198` | > `0x105` (ctor writes `+0x104`,`+0x105`) |
| `LiteCrewNPCAIComponent` | 676411791 | `0x02722860` | `0x02A90220` | `0x80` |
| `AmbientAIComponent` | 1517967238 | `0x026AC3F8` | `0x02918CA0` | `0x10` |
| `CSDanger` | 3497405869 | `0x026DDD28` | `0x029BC110` | `0xE0` |
| `CSFightPerception` | 1310296959 | `0x026F0AB0` | `0x029E98A8` | `0xA0` |

**`CharacterBehavior` is `AIComponent`.** Its ctor is `AIComponent`'s ctor plus a vtable swap:

```c
// 0x49CF90  sub_49CF90  size=84   (ctor of CharacterBehavior)
_OWORD *__thiscall sub_49CF90(_OWORD *this)
{
  sub_55DC60();                              // <-- AIComponent ctor, 0x55DC60
  *(_DWORD *)this = &off_1E46778;            // <-- CharacterBehavior vtable
  *(this + 14) = 0;
  *((_DWORD *)this + 60) = &dword_4DD5F8C;   // +0xF0  property slot
  *((_DWORD *)this + 61) = &dword_4DD5F8C;   // +0xF4  property slot
  *((_DWORD *)this + 62) = &dword_4DD5F8C;   // +0xF8  property slot
  *((_BYTE *)this + 260) = 0;                // +0x104 flag byte
  *((_DWORD *)this + 63) = 0;                // +0xFC
  *(this + 14) = 0;
  *((_DWORD *)this + 64) = 0;                // +0x100
  *((_BYTE *)this + 261) = 0;                // +0x105
  return this;
}
```

This is the class a *guard* carries (the subtype is selected per actor through the template table, not
in this ctor — see §6). `LiteCrewNPCAIComponent` and `AmbientAIComponent` are the cheap variants for
crowd/crew bodies; they are separate classes, not subclasses of `AIComponent` in the id sense
(`AmbientAIComponent` is `0x10` bytes).

---

## 2. The `AIComponent` ctor — every field it initialises (the whole state surface we have)

```c
// 0x55DC60  sub_55DC60  size=312   (AIComponent ctor) — verbatim, whole body
sub_717CD0();
*this = &off_1E4FAB0;                 // +0x00 vtable
sub_6B45F0(this + 3);                 // +0x0C embedded container (ctor)
*(this + 6) = 0;                      // +0x18
*(this + 10) = -16711424;             // +0x28 = 0xFF00FF00 (a mask, not a state)
*((_BYTE *)this + 44) = 0;            // +0x2C
*(this + 26) = &off_1E4FA9C;          // +0x68 embedded interface vtable #1
*(this + 27) = 0;                     // +0x6C
*(this + 28) = 0;                     // +0x70
*(this + 29) = 0;                     // +0x74
sub_A062A0(0);
*(this + 33) = 0;                     // +0x84
*(this + 32) = off_1E4F5F4;           // +0x80 embedded interface vtable #2
*(this + 34) = 0;                     // +0x88
sub_A062A0(0);
*(this + 39) = 0;                     // +0x9C
*(this + 40) = 0;                     // +0xA0
*(this + 41) |= (unsigned int)&loc_FFFFF9 + 6;
*((_WORD *)this + 84) = 0;            // +0xA8
*(this + 45) |= (unsigned int)&loc_FFFFF9 + 6;
*(this + 43) = 0;                     // +0xAC
*(this + 44) = 0;                     // +0xB0
*((_WORD *)this + 92) = 0;            // +0xB8
*(this + 48) = 0;  *(this + 49) = 0;  *(this + 50) = 0;   // +0xC0/+0xC4/+0xC8
*(this + 51) = 0;  *(this + 52) = 0;  *(this + 53) = 0;   // +0xCC/+0xD0/+0xD4
*((_BYTE *)this + 216) = 0;           // +0xD8   (last field inside 0xE0)
*(this + 55) = 0;                     // +0xDC
*(this + 7) = 0;  *(this + 8) = 0;  *(this + 9) = 0;      // +0x1C / +0x20 / +0x24  <- sub-objects
*((_OWORD *)this + 4) = 0;            // +0x40..+0x4C zeroed
v2 = *(_BYTE *)(this + 47) & 0xF8 | 3;
*((_BYTE *)this + 188) = v2;          // +0xBC flags, low 3 bits = 3
*((_BYTE *)this + 100) = 0;           // +0x64
*((_BYTE *)this + 40) = 0;            // +0x28 low byte
*(this + 37) = 0;                     // +0x94
*(this + 24) = 0;                     // +0x60
*(this + 38) = 0;                     // +0x98
*(this + 6) = 3;                      // +0x18 = 3      <-- enum-looking, final value
v3 = dword_2AC2274;
*(this + 12) = 0;                     // +0x30
*(this + 22) = 0;                     // +0x58
*(this + 20) = 0;                     // +0x50
*(this + 23) = 0;                     // +0x5C
*((_WORD *)this + 10) = v3;           // +0x14 = low 16 bits of global dword_2AC2274
*((_BYTE *)this + 188) = v2 | 8;      // +0xBC |= 8
*(this + 21) = 5;                     // +0x54 = 5      <-- enum-looking, final value
```

**Two enum-looking dwords exist and both are initialised to a constant:**

| offset | ctor value | note |
|---|---|---|
| `AIComponent+0x18` | `3` (set to `0` early, `3` last) | plain dword |
| `AIComponent+0x54` | `5` | plain dword; `+0x50`/`+0x58`/`+0x5C` around it are `0`, so `+0x54` sits alone as a small-int field |
| `AIComponent+0xBC` | flags `(=v2|8)`, low 3 bits `3` | packed bitfield byte |
| `AIComponent+0x28` | `0xFF00FF00` | mask, **not** state |
| `AIComponent+0x14` | `dword_2AC2274 & 0xFFFF` | global default (per-run) |

**Neither `+0x18` nor `+0x54` is proven to be the alert level.** They are *candidates*: small,
constant-initialised, isolated by zeroed neighbours. This job did **not** find a reader/writer pair
that names them, and it did not find an "alert" float or timer (there is **no float** among the ctor's
initialisers — no `0.0f` store anywhere in `0x55DC60`).

---

## 3. The state is delegated — proof that `AIComponent` is a shell

The destructor shows exactly which fields are *owned sub-objects* (allocated via the engine allocator
`dword_2AC40F0`+0x14, freed in order):

```c
// 0x55DDA0  sub_55DDA0  size=327  (AIComponent dtor) — first three releases
v2 = *(this + 7);   *this = &off_1E4FAB0;
if ( v2 ) { v3 = sub_80AC30(v2); (**v2)(v2, 0);
            (*(...)(**(_DWORD **)dword_2AC40F0 + 20))(...); }
v4 = *(this + 9);   *(this + 7) = 0;
...                                    // frees +0x24
v6 = *(this + 8);   *(this + 9) = 0;
...                                    // frees +0x20
if ( (*(this + 36) & 0x8000) == 0 ) { v8 = *(this + 35); ... }   // +0x8C weak ptr
*(this + 26) = &off_1E4FA9C;   *(this + 32) = &off_1E6D728;     // embedded ifaces re-vtabled
```

Three separately-allocated, polymorphic sub-objects live at `+0x1C`, `+0x20`, `+0x24`. The base
component forwards its lifecycle to them:

```c
// 0x54DFA0  sub_54DFA0  size=168   (base vtable slot +0x44 = "detach/state change")
sub_7145C0(a2, a3);
sub_507A30((_DWORD *)*(this + 2), (int)this);            // *(this+0x08) = owning entity
result = (*(...)(*(_DWORD *)dword_2AC1E88 + 112))(dword_2AC1E88);
if ( result || (*(_QWORD *)(*(this + 2) + 80) & 0x20LL) == 0 )
  result = (*(...)(*(_DWORD *)result + 12))(result, this);
if ( *(this + 9) )                                        // +0x24 present
{
  v5 = *(this + 2);
  if ( !a2 || a2 == 2 )
    (*(void (__thiscall **)(_DWORD, int))(*(_DWORD *)*(this + 9) + 36))(*(this + 9), 1);   // enable
  else
    (*(void (__thiscall **)(_DWORD, _DWORD))(*(_DWORD *)*(this + 9) + 36))(*(this + 9), 0); // disable
  sub_52C260((_DWORD *)*(this + 9), v5);
  result = (*(int (__thiscall **)(_DWORD))(*(_DWORD *)*(this + 9) + 40))(*(_DWORD *)*(this + 9));
}
if ( *(this + 7) )                                        // +0x1C present
{
  sub_7CEC00(this);
  return (*(...)(*(_DWORD *)*(this + 7) + 56))(*(_DWORD *)*(this + 7), a2, a3);            // forward
}
```

and there is a **state test** on `+0x24` gated by a small int at `+0x34`:

```c
// 0x5500F0  sub_5500F0  size=23   (base vtable slot +0x64)
int __thiscall sub_5500F0(int this)      // note: `int this` -> byte arithmetic
{
  int result;
  if ( *(_DWORD *)(this + 36) )          // +0x24 : the sub-object exists
  {
    if ( *(_DWORD *)(this + 52) == 1 )   // +0x34 : a mode/phase field == 1
      return (*(int (__thiscall **)(_DWORD))(**(_DWORD **)(this + 36) + 68))(*(_DWORD *)(this + 36));
  }
  return result;
}
```

`+0x34` is the closest thing found to a discriminator on the component itself — but it is only *read*
here (compared to `1`), never written in any body this job read, and its value is not initialised by
`0x55DC60` (which leaves `+0x34` untouched → set by a later init). **Unproven as alert state.**

### And `CharacterBehavior` adds property objects, not an enum

Three reflection-bound sub-objects are created in the derived ctor path and re-bound/copied in the
derived serialize/clone slots. The ids passed to the binder are **class ids**, not property names —
`734304356` is `crc32("SoundSet")` (it appears as a class id in `class-info-map.tsv`):

```c
// 0x4959F0  sub_4959F0  size=99    (CharacterBehavior vtable +0x0C; base = 0x54FF40)
sub_54FF40(a2);
sub_9FC0B0(1980293849, this + 240, off_2752DB8[0]);    // +0xF0  <- class id 1980293849
sub_9FC0B0(734304356,  this + 244, off_2752DBC[0]);    // +0xF4  <- class id 734304356 = crc32("SoundSet")
return sub_9FC0B0(-276628252, this + 248, off_2752DC0); // +0xF8 <- class id 4018339044
```

```c
// 0x497A00  sub_497A00  size=171   (CharacterBehavior vtable +0x10; clone/copy)
sub_5560F0(a2, a3);
sub_A2D870(a2 + 240, this + 240, 0);   // copy property object @+0xF0
sub_A2D870(a2 + 244, this + 244, 0);   // copy property object @+0xF4
sub_A2D870(a2 + 248, this + 248, 0);   // copy property object @+0xF8
*(_BYTE *)(a2 + 260) ^= (*(_BYTE *)(this + 260) ^ *(_BYTE *)(a2 + 260)) & 1;
v4 = *(_BYTE *)(a2 + 260) ^ (*(_BYTE *)(a2 + 260) ^ *(_BYTE *)(this + 260)) & 2;
*(_BYTE *)(a2 + 260) = v4;
*(_BYTE *)(a2 + 260) = v4 ^ (v4 ^ *(_BYTE *)(this + 260)) & 4;
*(_DWORD *)(a2 + 252) = *(_DWORD *)(this + 252);      // +0xFC copied as a scalar
return a2;
```

`+0xFC` (`*(_DWORD*)(this+63)`) is copied byte-for-byte by the clone path — it is the only *scalar*
besides the three property handles that `CharacterBehavior` treats as state worth copying. The three
ref-counted property objects are released in the derived dtor (`0x49D020`, `_InterlockedDecrement` on
`[obj+8]`, then reset to the empty sentinel `&dword_4DD5F8C`).

**Reading:** the character's behaviour state lives *inside* those property sub-objects and inside
`+0x1C`/`+0x24`, not in a dword on the component a peer could write.

---

## 4. Detection pipeline (project-established, quoted, NOT re-verified here)

From `ops/evidence/COMBAT-RE.md` §5 (recorded in this repo before this job):

> Detection flow: `CSLineOfSight` (can I see it) → `CSFightPerception` (is it a fight threat) →
> `CSDanger` (danger state) → guards alert + engage. `ActionDangerEvent` is the "commotion" trigger
> (`CLTargetReactToCommotion` @ `0x026DDCE0`, `CLTargetInvestigate` @ `0x02697590`).

Verified in *this* job: those five classes exist with those vtables and ids (§1 table, and
`class-info-map.tsv`); `CSDanger` size `0xE0`, `CSFightPerception` size `0xA0`.

Not verified in this job: **any** function that reads `CSDanger`/`CSFightPerception` and writes an
`AIComponent` field. That link — the actual idle → suspicious → combat transition — is the gap.

---

## 5. Syncability verdict

**`syncable: c` — an object graph with invariants, not a writable enum. "Not syncable" as a plain
field write, on present evidence.**

| shape | does it fit what was read? |
|---|---|
| (a) plain field a peer can write | **No proven instance.** Two candidate dwords (`+0x18`=3, `+0x54`=5) exist, but nothing reads them as alert level and nothing in the tree writes them outside the ctor. Writing them blind is guessing. |
| (b) derived every tick from perception | **Possible but unproven.** The pipeline in §4 says state comes from `CSDanger`/`CSFightPerception`; if the guard recomputes its phase each tick from those, a write is overwritten immediately. Not demonstrated either way. |
| (c) state-machine object with invariants | **Consistent with every body read.** The component is a shell: three separately-allocated sub-objects (`+0x1C`, `+0x20`, `+0x24`) with their own vtables, an `enable/disable` call (`vtbl+36`) plus a follow-up (`vtbl+40`), a forward at `vtbl+56` (`0x54DFA0`), a `+0x34 == 1` phase gate (`0x5500F0`), and three ref-counted property objects with a clone/copy contract (`0x497A00`). Re-pointing or overwriting these without honouring the ref-counts (`_InterlockedDecrement([obj+8])`, sentinel `&dword_4DD5F8C`) and the clone contract is unsafe. |

**Consequence for the co-op design (this is the useful part):** do **not** plan to replicate a guard's
alert level as a field. The only defensible sync shapes are (i) replicate the *input* — the guest's body
as a `CSFightPerception`/`CSDanger` subject (that is the separate perception job), and let each client's
own AI compute state; or (ii) replicate the *decision* as an event (`ActionDangerEvent` /
`CLTargetReactToCommotion` / `CLTargetInvestigate`), which are named, instantiable classes.

## 6. UNPROVEN list

- **The transition writers were not located.** No function reading `CSDanger`/`CSFightPerception` and
  writing an `AIComponent` field was identified. The idle → suspicious → combat code is **not in this
  document**.
- **`AIComponent+0x18` (=3) and `+0x54` (=5) are candidates only.** Their enum meaning is unknown;
  neither has a located reader or writer. Do not treat either as "the alert level".
- **`AIComponent+0x34`** is only seen compared to `1` (`0x5500F0`); it is not initialised by the ctor
  and its semantics are unknown.
- The meaning of `0x5500F0`'s callee (`[+0x24]->vtbl+68`) is unread.
- The three class ids bound at `+0xF0/+0xF4/+0xF8` are `1980293849`, `734304356` (= `crc32("SoundSet")`),
  `4018339044`. Only the second was resolved; the other two were not looked up in the class table.
- Which template/subtype a **guard** uses (i.e. that a guard carries `CharacterBehavior` and not
  `LiteCrewNPCAIComponent`) is **not proven**. `CharacterBehavior` is the rich human behaviour class and
  the one that derives from `AIComponent`; the per-role template binding was not read.
- `CSDanger`'s ctor was not located (`0x1639220` sets `off_26DDD28` but behaves as a destructor — it
  calls `operator delete` on `a2 & 1`); the real ctor is elsewhere.
- No live probe was made. Nothing here was confirmed against a running process, so "the field is `5`
  in a live guard's idle state" is **not** established.
- Whether `AIComponent` is ticked at all: no tick slot on `0x1E4FAB0` was successfully identified
  (slots `0x54E150`/`0x54E170` are enable/disable forwards guarded by `[entity+0x5C]`).

## 7. The next reachable step (one hook, one read)

The cheapest decisive test is not more grepping. Take the object a guard holds (from the existing guard
sync: position/action alias/health already come from it), read `+0x18`, `+0x34`, `+0x54`, `+0xBC`, `+0xFC`
and the three pointers at `+0xF0..+0xF8`, then force a guard to notice the player and re-read the same
six words. Any word that changes is a real state field; any pointer that changes identity is the state
machine. That distinguishes (a)/(b)/(c) with one breakpoint, and it is the only claim this document
leaves open that a later job can close cheaply.
