# BattleObjective / State — static IDA answers

Date: 2026-11-21. Binary: `ref/ida/AC4BFSP.exe.i64` (imagebase 0x400000, `D:\AC4-RE\ida\AC4BFSP.exe.i64`).
No build, no game run. Every claim below is quoted from the idb or from the project's own tools
(`ops/tools/cidump.py`, `ops/tools/known.py`, AC4Tweaker `Hashes.hl`).

Closes §3 items 1–3 of `boarding-objectives-recon-2026-11-21.md`, with two corrections to the
premise (§6).

---

## 1. What is `0x02985DA0`? — a **class-info**, not a vtable

`get_bytes(0x02985DA0, 0x40)`:

```
02985DA0: 90 0d 98 02  84 0d 98 02  00 00 00 00  a0 95 6c 02
02985DB0: 02 00 00 00  0a a7 13 49  14 00 00 00  00 00 00 00
02985DC0: 00 00 00 00  00 00 00 00  00 00 00 00  ff 7f ff 7f
02985DD0: 40 11 4b 01  00 00 00 00  00 00 00 00  00 00 00 00
```

Under the layout documented in `ops/tools/cidump.py:12-22` and cross-checked by that tool:

| off | value | meaning |
|---|---|---|
| +0x00 | `0x02980D90` | descriptor-table pointer (0x02980D90 lands in the 0x2600000..0x2C00000 scan range) |
| +0x04 | `0x02980D84` | pointer to the **enum label meta** of property 0 (see §2) |
| +0x0C | `0x026C95A0` | **name pointer** → `get_bytes` at 0x026C95A0 = `0x42 0x61 0x74 0x74 0x6c 0x65 0x4f 0x62 0x6a 0x65 0x63 0x74 0x69 0x76 0x65 0x0` = **"BattleObjective"** |
| +0x10 | `0x00000002` | base class id (no base) |
| +0x14 | `0x4913A70A` | class id = **crc32("BattleObjective")** (verified: `py -3.14 -c "zlib.crc32(b'BattleObjective')"` → `0x4913a70a`) |
| +0x18 | `0x00000014` | **object size 0x14** |
| +0x2C | `0x7FFF7FFF` | class-info marker |
| +0x54 | `4` | descriptor count (`cidump` prints `ndesc 4`) |

So **the `0x14` in `JOURNAL:79` is the object size, not the size of the thing at `0x02985DA0`** —
`0x02985DA0` is the class-info record; objects of the class are 0x14 bytes and the descriptor count
is 4. `py -3.14 ops/tools/cidump.py BattleObjective --scan` agrees:

```
  [scan] 'BattleObjective' -> class-info 0x02985DA0  (not in class-info-map.tsv)
== BattleObjective  classinfo 0x02985DA0  size 0x14  ndesc 4  base 0x2  marker OK
    0 - +0x4      Enum                   State   [6252FDFF]  cls=BattleObjective::BattleObjectiveState
    1 S +0x8      ObjectPtr              OnInProgressAction   [715F8673]  cls=AIAction
    2 S +0xC      ObjectPtr              OnCompletedAction    [F1AD7A83]  cls=AIAction
    3 S +0x10     ObjectPtr              CompletedCondition   [06395E1A]  cls=AICondition
```

Raw descriptor table `0x02980D90` (0x20-byte entries, from `cidump --raw`):

```
+0x00: 00000080 6252FDFF 4CB3496E 00190000   <- 0: flags 0x80, crc32("State")=0x6252FDFF,
+0x10: 00100000 00000000 00000000 00000000      cid 0x4CB3496E, off (0x00100000>>18)=0x4
+0x20: 02000201 715F8673 A02405B7 00140000   <- 1: OnInProgressAction, cid crc32("AIAction")=0xA02405B7,
+0x30: 00200000 00000000 00000000 00000000      off (0x00200000>>18)=0x8
+0x40: 02000201 F1AD7A83 A02405B7 00140000   <- 2: OnCompletedAction, off 0xC
+0x50: 00300000 ...
```

Because there is a vptr at `+0x00` (State is at `+0x04`, the first field after it), **objects of this
class are polymorphic and do own a vtable — but that vtable is `[UNPROVEN]`** (method in §6).

---

## 2. `BattleObjective::State` at `+0x04` — values and names

Property: **`State`**, type **`Enum`**, offset **`+0x04`**, type class id **`0x4CB3496E`** =
`crc32("BattleObjective::BattleObjectiveState")` — resolved independently by
`py -3.14 ops/tools/known.py 0x4CB3496E`:

```
-- hash dictionary (AC4Tweaker, 820k) ----------------
  0x4CB3496E  BattleObjective::BattleObjectiveState   (hash->name)
```

The enum label table is pointed to from `classinfo+0x04 = 0x02980D84`, which is a 3-dword meta:

```
02980D6C: 00 00 00 00  A2 B0 C7 5E   01 00 00 00  70 42 02 79
02980D7C: 02 00 00 00  90 93 22 E7   6C 0D 98 02  6E 49 B3 4C
02980D8C: 03 00 00 00  ...
```

Read as `{u32 value, u32 label_crc}` pairs starting at **0x02980D6C**, then the meta at 0x02980D84:

| value | label crc | name (from the 820k dictionary) |
|---|---|---|
| `0x0` | `0xA2B0C75E` | `BattleObjectiveState_Invalid` |
| `0x1` | `0x70420279` | `BattleObjectiveState_InProgress` |
| `0x2` | `0x909322E7` | `BattleObjectiveState_Completed` |

Meta at `0x02980D84` = `{ 0x02980D6C (table), 0x4CB3496E (crc of the enum type name), 0x00000003 (count) }`.
`xrefs_to(0x02980D6C)` = **only** `0x02980D84`; `xrefs_to(0x02980D84)` = only the class-info — so the
label table is used by reflection/debug naming only, and **the code compares raw integers 1 and 2**
(the only two constants that appear in the state machine, §4).

The three names come from the project's hash dictionary; they are *not* a guess and *not* invented:
`py -3.14 ops/tools/known.py 0xA2B0C75E` and friends resolve to those strings. The dictionary entries
containing "BattleObjective" are exactly 8, of which 3 are the enumerators above.

---

## 3. Which slot is which objective — answered by `GcLBoardingBattle`'s own class-info

`py -3.14 ops/tools/cidump.py 0x02917FC0` (class-info of `GcLBoardingBattle`; vtable `0x026AEFD8`,
class-info `0x02917FC0`, class id `2971276346`, size `0x3E8` — `class-info-map.tsv:2793`):

```
    0 S +0x60     ObjectPtr   ObjectiveKillEnemyCrew           [78C395E2]  cls=BattleObjective
    1 S +0x64     ObjectPtr   ObjectiveKillCaptain             [26210054]  cls=BattleObjective
    2 S +0x68     ObjectPtr   ObjectiveKillScouts              [4D23EB13]  cls=BattleObjective
    3 S +0x6C     ObjectPtr   ObjectiveKillOfficers            [EDBD8E20]  cls=BattleObjective
    4 S +0x70     ObjectPtr   ObjectiveDestroyFlag             [A9338F10]  cls=BattleObjective
    5 S +0x74     ObjectPtr   ObjectiveDestroyPowderReserve    [1CF27EFA]  cls=BattleObjective
```

Corroborated independently by searching the raw immediate `0a a7 13 49` (crc32 "BattleObjective",
the descriptors' `cid` field at descriptor+0x08) — six descriptors exactly 0x20 apart:

```
0x02917848 ctx: 00000000 02000201 78C395E2 [4913A70A] 00140000 01800000   (off 0x60)
0x02917868 ctx: 00000000 02000201 26210054 [4913A70A] 00140000 01900000   (off 0x64)
0x02917888 ctx: 00000000 02000201 4D23EB13 [4913A70A] 00140000 01A00000   (off 0x68)
0x029178A8 ctx: 00000000 02000201 EDBD8E20 [4913A70A] 00140000 01B00000   (off 0x6C)
0x029178C8 ctx: 00000000 02000201 A9338F10 [4913A70A] 00140000 01C00000   (off 0x70)
0x029178E8 ctx: 00000000 02000201 1CF27EFA [4913A70A] 00140000 01D00000   (off 0x74)
```

**Slot mapping (proved):**

| slot | offset | property |
|---|---|---|
| 0 | `+0x60` | `ObjectiveKillEnemyCrew` |
| 1 | `+0x64` | `ObjectiveKillCaptain` |
| 2 | `+0x68` | `ObjectiveKillScouts` |
| 3 | `+0x6C` | `ObjectiveKillOfficers` |
| 4 | `+0x70` | `ObjectiveDestroyFlag` |
| 5 | `+0x74` | `ObjectiveDestroyPowderReserve` |

**It is six slots, not five.** `+0x60 .. +0x74` at 4-byte stride is 6 pointers; the constructor zeroes
all six (`0x12ed0b7`–`0x12ed0d5`) and the destructor releases all six
(`0x12e23eb`–`0x12e2533`), quoted in §5.

Note the immediately following members corroborate the pairing: `+0x78/0x7C/0x80/0x84` are
`KillCaptain/KillScouts/KillOfficers/DestroyFlagEmbeddedCoordinatorContainer`, `+0x88` is
`DestroyPowderReserveEmbeddedCoordinatorContainers`, and `+0x94..+0xB8` are the six
`Objective…SuccessOutput` objects.

---

## 4. How `+0x04` is written — two raw stores, no value-taking setter

The object's own state machine is two `__thiscall` helpers taking **only `this`**:

### Activate — `sub_14AA010`, `State := 1` at `0x14AA033`

```
int __thiscall sub_14AA010(_DWORD *this)
{
  if ( *(this + 1) != 1 ) {                       // +0x04 != 1
    v2 = *(this + 2);  if ( v2 ) sub_162C700(v2);                 // +0x08 OnInProgressAction
    v4 = *(this + 4);  if ( v4 ) (*(vtbl+68))(v4);                // +0x10 CompletedCondition
    *(this + 1) = 1;                              /*0x14aa033*/   // +0x04 = 1 (InProgress)
  }
}
```

### Complete — `sub_14AA0B0`, `State := 2` at `0x14AA0F6`

```
result = *(this + 1) - 1;  if ( *(this + 1) == 1 ) {             // only from State 1
  if ( *(this + 4) ) {                                            // +0x10 CompletedCondition
    if ( sub_5D0A50(0) ) {                                        // condition test
      if ( *(this + 1) != 2 ) {
        v3 = *(this + 3);  if ( v3 ) sub_162C700(v3);             // +0x0C OnCompletedAction
        v4 = *(this + 2);  if ( v4 ) sub_49AF70(v4);              // +0x08 stop in-progress action
        v5 = *(this + 4);  if ( v5 ) (*(vtbl+72))(v5);            // +0x10
        *(this + 1) = 2;                          /*0x14aa0f6*/   // +0x04 = 2 (Completed)
      } } } }
```

The field usage (`+0x04` state, `+0x08`/`+0x0C` actions, `+0x10` condition) matches the descriptor
table of §1 field-for-field, which is what identifies these as `BattleObjective` methods rather than
some other `[x+4]=1/2` writer.

**No `SetState(int)` exists**: neither function accepts a value argument, so there is nothing that
takes an arbitrary state from outside. Callers: `sub_12DBDB0` → Activate (`0x12dbdce`), and
`0x12e3329` → Complete (undefined-band caller, see §6).

### Encoding families — rule 3

Covered:
- `mov dword ptr [reg+4], imm32` (`C7 /0`), base regs `eax/ecx/edx/ebx/ebp/esi/edi` (modrm 40/41/42/43/45/46/47), values 0/1/2 — 14 patterns, all hits enumerated (`find_bytes`), then filtered to the Gc code region 0x1200000–0x1500000; the only state-writing hits are the two quoted above.
- reads: `cmp dword ptr [reg+4], 2` (`83 /7` , all six base regs) — 37 sites, of which `0x14aa0ca` is inside `sub_14AA0B0` and `0x12e3331` is the boarding monitor.

Skipped (so "no other writer" is **`[UNPROVEN]`** for these, not asserted):
- `89 /r` register-source stores (`mov [reg+4], reg`);
- `lea reg,[reg+4]` + displacement-free `mov [reg], imm` / `inc [reg]` / `or|and [reg]`;
- block copies (`memcpy`) and the **generic reflection/serialization writer**, which would set
  `State` from data through the descriptor table at 0x02980D90 and would not appear in any of the
  immediates above.

---

## 5. One object per slot? — yes, six independent pointers; allocation site `[UNPROVEN]`

`GcLBoardingBattle` constructor `sub_12ECE30` (the only site that stores `off_26AEFD8`), field init:

```
12ed0b7  mov [esi+60h], ebx      ; ebx = 0  (xor ebx,ebx at 0x12ece3a)
12ed0ba  mov [esi+64h], ebx
12ed0bd  mov [esi+68h], ebx
12ed0c0  mov [esi+6Ch], ebx
12ed0c3  mov [esi+70h], ebx
12ed0c6  mov [esi+74h], ebx
12ed0c9  mov [esi+78h], ebx
...
12ece43  mov dword ptr [esi], offset off_26AEFD8
```

Destructor `sub_12E23D0` (reached from vtable[0] = `0x012ED110`, which is `sub_12ED110` →
`call sub_12E23D0`), six **independent** release blocks:

```
12e23eb  v3 = this[24]; if (v3) { v4 = sub_80AC30(v3); (**v3)(v3,0); (...) }
12e241a  v5 = this[25]; this[24]=0; if (v5) { ... }
12e2451  v7 = this[26]; this[25]=0; if (v7) { ... }
12e2488  v9 = this[27]; this[26]=0; if (v9) { ... }
12e24bf  v11= this[28]; this[27]=0; if (v11){ ... }
12e24f6  v13= this[29]; this[28]=0; if (v13){ ... }
12e2533  this[29] = 0;
```

`this[24..29]` = `+0x60..+0x74`. Each slot has its own null test, its own `sub_80AC30` size/allocator
id, and its own virtual delete — a shared or pooled object would be released once. Combined with six
distinct reflected `ObjectPtr` properties of type `BattleObjective` at six distinct offsets, the
answer is **one distinct `BattleObjective` per slot, six per `GcLBoardingBattle`**, with the same
objects additionally referenced by `ActivatedObjectivesList` (`+0x174`) and `CompletedObjectivesList`
(`+0x17C`) (`SmallArray<ObjectPtr>`, cls BattleObjective).

**Allocation site: `[UNPROVEN]`.** The constructor only nulls the six slots; nothing in the ctor
allocates them. No code reference to the class-info `0x02985DA0` exists (`xrefs_to` = one data ref at
`0x02980E24`, inside the reflection registry table at 0x02980E10), no code holds the class id
`0x4913A70A` (10 dword sites, all in .rdata: 0x028FE7E0, 0x02917848…0x029178E8, 0x02917E88,
0x02985DB4), and no code references the name string (`xrefs_to(0x026C95A0)` = 0). That is the
signature of creation by the **generic reflection/deserializer** from data (registry walk by class
id), which allocates `classinfo->size` = 0x14 and assigns each of the six properties — so there is no
class-specific allocator to quote. Not guessed further.

---

## 6. Corrections to the premise, and two open items

1. **`0x26AA294` is not a vtable.** `get_bytes(0x026AA294, 0x20)` =
   `47 63 4c 42 6f 61 72 64 69 6e 67 42 61 74 74 6c 65 00` = **the string "GcLBoardingBattle"**
   (followed by `GcLRowBoat`). `SHIP-RE.md:28` recorded a name-string address where it meant the
   vtable. `0x026AEFD8` is the vtable, and it is corroborated: `u32(0x026AEFD8) = 0x012ED110`, and
   `sub_12ED110` is the only function that reaches `sub_12E23D0`, the function that stores
   `off_26AEFD8` into `[esi]` and releases every member.
2. **`0x02985DA0` is the class-info and the object is 0x14 bytes with 4 descriptors**, not a
   20-byte structure holding a single enum (see §1).
3. **Six slots, not five** (§3).

`[UNPROVEN]` item A — **the object's vtable**. Methods run: class-info map lookup (absent:
`cidump` says "not in class-info-map.tsv"), `known.py 0x02985DA0` (0 class rows), `xrefs_to` the
class-info (1, a registry table), `xrefs_to` the name string (0), `find_bytes` for the class-info
pointer `a0 5d 98 02` (1 site, data) and for the class id `0a a7 13 49` (10 sites, all data),
`search_structs("BattleObjective")` (empty). The class has a vptr (State at +0x04) but the vtable
address is not registered anywhere statically. Would need the live object (read `[obj]`) or the
reflection creator table.
`[UNPROVEN]` item B — **the allocator call site** (§5).

---

## [NOT FOUND]

| pattern / tool | result |
|---|---|
| `ops/tools/known.py 0x02985DA0` | no class row, no dictionary hit, 1 evidence file (the recon note) |
| `ops/tools/known.py 0x026AEFD8` / `0x26AA294` | no class row; `0x26AA294` = string "GcLBoardingBattle" |
| `xrefs_to(0x02985DA0)` | 1 data ref, `0x02980E24` (reflection registry) |
| `xrefs_to(0x026C95A0)` (name string) | 0 |
| `find_bytes "a0 5d 98 02"` | 1 site, `0x02980E24` (data) |
| `find_bytes "0a a7 13 49"` | 10 sites, all .rdata |
| `xrefs_to(0x02980D6C)` (enum label table) | 1 data ref, `0x02980D84` |
| `find_regex`/`find string "BattleObjectiveState"` | 0 string literals — labels exist only as crc32 ids |
| `search_structs "BattleObjective"` | empty (no IDA local types) |
| `find_bytes` vtable-store forms `c7 0{6,7,1,2,3,0} <imm> c7 .. 04 00…` | 300+/52+/214+ generic ctors — not discriminative alone |
| `dec("BattleObjective::BattleObjectiveState")`, `--scan` | not found (enum classes have no name string; confirmed by `cidump.py:165-166`, `:174-176`) |

---

## What a sync entry needs

- **Read the state**: `uint32` at `battleObjective + 0x04`, where the pointer is read from the parent
  `GcLBoardingBattle` at `+0x60 + 4*i`. Values: `0 = Invalid`, `1 = InProgress`, `2 = Completed`
  (names from the label table at `0x02980D6C` / dictionary). *Established.*
- **Write it**: there is **no setter call to make**. The only two writers are the class's own
  transitions, `*(this+1) = 1` at `0x14AA033` (inside `__thiscall sub_14AA010(BattleObjective*)`) and
  `*(this+1) = 2` at `0x14AA0F6` (inside `__thiscall sub_14AA0B0(BattleObjective*)`), each guarded
  (`!= 1`, `!= 2`). A mod must store the `uint32` directly at `objective + 0x04`; calling either
  function is *not* an equivalent "set state" because the value is hard-coded and the guards apply.
  Whether a direct store survives (anything re-reading `+0x04` each tick and re-writing it) is
  **`[UNPROVEN]`** — the only static readers found are `cmp [x+4], 2` at `0x14aa0ca` and
  `0x12e3331`; the generic reflection/serialization writer family was **not** covered (§4).
- **Slot identity rule**: `i = (slot_addr - parent) / 4` for `slot_addr ∈ {+0x60, +0x64, +0x68,
  +0x6C, +0x70, +0x74}` of the `GcLBoardingBattle` instance (`classinfo 0x02917FC0`, vtable
  `0x026AEFD8`, size 0x3E8, 1 live instance), with the **proved** mapping
  `0=Crew, 1=Captain, 2=Scouts, 3=Officers, 4=Flag, 5=PowderReserve`.
- **Not usable as a key**: object ids (see `object-id-writability-2026-11-21.md`), and the object's
  own vtable is `[UNPROVEN]`, so do not key on `[obj]`.
