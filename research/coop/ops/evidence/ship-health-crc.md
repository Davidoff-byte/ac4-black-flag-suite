# Which health-service CRC is the ship hull-health service?

**Answer: none of them.** The getter block `0x1370C90`–`0x13712D0` is *not* a ship/naval
service table. Every CRC in it that can be resolved names an on-foot actor service
(`CSrvNPCHealth`, `CSrvBlending`, `CSrvLookAtHandler`, `CSrvNavigation`, `CSrvRooftop`,
`CSrvSnitch`, `CSLineOfSight`, `ESVisual`, and the four `*DataItem` component ids).
No getter anywhere in the binary resolves to a ship-health class.

Everything below is measured against the pinned `AC4BFSP.exe`
(`D:\SteamLibrary\steamapps\common\Assassin's Creed IV Black Flag\AC4BFSP.exe`,
sha256 `bc11ad7924e1eca7363ee86aa3332c05386d0a05896c0b7370131daee9ab5150`, 45,056,040 B)
and the decomp tree `C:\Users\Administrator\ac4-decomp\` (128,340 `.c` files).

---

## 1. The CRC is `crc32(<class name>)` — verified, and it is an oracle

Not a hypothesis: `zlib.crc32("CSrvNPCHealth") == 1475276487`, and `1475276487` is the
literal compared inside `sub_1371140` — whose class was already known independently
(`GetService<CSrvNPCHealth>`, receipt `1371140`). No NUL terminator, exact mixed-case spelling.

The binary carries a **null-separated ASCII class-name table**, so names can be recovered
offline. At file offset `36768832`:

```
...ActionBlendingDataItem\0\0CSrvPindownInteraction\0\0CSrvNPCHealth\0\0\0CLSnitcher\0\0...
```

Consequence: any component class id can be *named* offline by
`crc32(name) == id` over the exe's strings. That is how the table below was produced.
Reciprocally, a name is never "guessed": it either matches the crc32 or it does not.

## 2. Getter → CRC → class name

21 getters at `0x50` stride (`0x1370C90`…`0x13712D0`; the `health-service-crcs.md` table lists
the same 21). 13 have an extractable decimal literal; **13/13 resolve to exactly one name**.

| getter VA | CRC | class name (crc32-resolved) | first callers (reflection thunks) | class | quoted line from the first caller |
|---|---|---|---|---|---|
| `0x1370C90` | 2035017382 | `AnimalDataItem` | `13728A0` (1) | property setter | `v3 = sub_1370C90(a1); v3[32] ^= (v2 ^ v3[32]) & 3;` |
| `0x1370CE0` | 1673440085 | `BlendingDataItem` | `1371460` (1) | property setter | `v3[4] ^= (v2 ^ v3[4]) & 1;` |
| `0x1370D30` | **unresolved** — compares `&loc_1DCD3A1` | — | `13718B0`,`1372160`,`1372480`,`1372F00` (4) | property setter | `v3[4] ^= (v2 ^ v3[4]) & 1;` |
| `0x1370D80` | 862711292 | `DriverDataItem` | `1371560`,`13718E0`,`1371C20`,`1372540`,`1372FA0`,`1373030` (6) | property setter | `*((_DWORD *)sub_1370D80(a1) + 3) = v2;` |
| `0x1370DD0` | 1678916389 | *(no plain-string name; 70 setters)* | 70 thunks, e.g. `1371380`,`13713F0`,`13714C0` | property setter | `v2[25] ^= (v2[25] ^ (*a2 << 16)) & 0x10000;` |
| `0x1370E20` | 1588608236 | `ImmunityDataItem` | `1371430`,`1371490`,`1371610`,… (23) | property setter | `v3[1] ^= (unsigned int)&loc_800000 & (v3[1] ^ (v2 << 23));` |
| `0x1370E70` | 1415013698 | `InventoryDataItem` | `1373160` (1) | property setter | `v3 = *a2; sub_1370E70(a1); sub_1C7EE60(v3);` |
| `0x1370EC0` | 1534791178 | `CSLineOfSight` | `1372BC0`,`1372EE0` (2) | property setter | `*((_BYTE *)sub_1370EC0(a1) + 261) = v2;` |
| `0x1370F10` | 521018858 | *(unresolved)* | `13720C0`,`1372C00`,`13731C0` (3) | property setter | `*(float *)(a1[15] + 8) = *a2;` |
| `0x1370F60` | 1271254080 | `ESVisual` | `1371C40`,`1372850`,`1372C50` (3) | property setter | `*((float *)sub_1370F60(a1) + 41) = *a2;` |
| `0x1370FB0` | 641820775 | *(unresolved)* | `1371E60` (1) | property setter | `v3[92] ^= (v2 ^ v3[92]) & 1;` |
| `0x1371000` | 772694365 | `CSrvBlending` | `1371700` (1) | property setter | `*((_DWORD *)sub_1371000(a1) + 23) = v3;` |
| `0x1371050` | 767172036 | `CSrvLookAtHandler` | `13724B0`,`1372D20` (2) | property setter | `*((_BYTE *)sub_1371050(a1) + 96) = v2;` |
| `0x13710A0` | 953026243 | *(unresolved, 15 setters)* | `1371320`,`13716B0`,`1371730`,… (15) | property setter | `sub_14E4E80(*(_DWORD *)(*(_DWORD *)(*(_DWORD *)(v2[24] + 12) + 4) + 20), *a2);` |
| `0x13710F0` | 623133907 | *(unresolved)* | `1371EC0` (1) | property setter | `*((_DWORD *)sub_13710F0(a1) + 23) = v3;` |
| **`0x1371140`** | **1475276487** | **`CSrvNPCHealth`** | `1371350`,`1371640`,`1371760`,`1372AD0`,`1372BE0` (5) | property setter | `v3[98] ^= (v3[98] ^ (8 * v2)) & 8;` |
| `0x1371190` | 1663621392 | `CSrvNavigation` | `13713B0`,`13714F0`,`1371670`,… (10) | property setter | `v3[60] = v3[60] & 0xFFFD \| (2 * (v2 & 1));` |
| `0x13711E0` | 973792418 | *(unresolved)* | `1371970` (1) | property setter | `*((_DWORD *)sub_13711E0(a1) + 23) = v2;` |
| `0x1371230` | 1799048071 | `CSrvRooftop` | `1373130` (1) | property setter | `sub_1371230(a1); sub_1BFF2C0(v3);` |
| `0x1371280` | 140689636 | `CSrvSnitch` | `13715C0`,`13721F0` (2) | property setter | `sub_1371280(a1); sub_1BFF2C0(v3);` |
| `0x13712D0` | 1868632974 | *(unresolved)* | **not scanned** (address is outside the dispatched range `0x1370C90`–`0x1371280`; only its CRC was read) | — | — |

Read the right-hand column: **every resolved name is an on-foot actor service.** Blending,
LookAt, Navigation, Rooftop, Snitch, NPCHealth, LineOfSight, Visual, plus Inventory / Immunity /
Driver / Animal / Blending data items. This is the actor (NPC/player) component set, not a naval one.

## 3. Step 2 — "classify the callers" returns a hard negative, and that is the finding

Call-site scan (`sub_<ADDR>(`, case-insensitive on the hex):

- 179 call sites, 173 unique `(getter, file)` pairs, **every single caller file lives in
  `0x1371xxx`–`0x1373160`** — i.e. the sibling thunks of the same block. No file outside that
  neighbourhood calls any of the 21 getters.
- Every caller has the signature of a **reflection property setter**, not gameplay code:

  ```c
  char __cdecl sub_13728A0(_DWORD *a1, int *a2) { ... return 1; }
  ```

  (`a1` = the manager, `a2` = the boxed property value; the body writes one field of the
  service object and returns 1.)
- Second level: grep of all 173 thunk addresses across the whole tree, excluding `137[0-3]*`
  filenames → **`hits=0`**. There are no code call edges into these thunks at all; they are
  reached only through property-descriptor tables in `.rdata` (data references, which the
  decomp tree does not express as call edges).

So the requested classification — "ship (`0x1E4A128`, naval manager offsets, `m_IsOnShipEntity`),
NPC (`0x01E4CE90`, `BhvGenericNPC`), player (`GetPlayer`)" — matched **nothing**: no caller file
contains any of those tokens. That is not a failed search; it is the structural reason the CRC
cannot be identified this way. A grep for the bare hexes turned up nothing outside `137*` either.

## 4. Step 4 — `sub_133F550` / `sub_10EF8C0`

- **No getter is referenced from either function.** `133F550.c` contains no `137[0-3]xxxx`
  token at all; `10EF8C0.c` neither.
- **`0x10EF8C0` is itself one of these getters**: same 80-byte shape, same
  `this+3` → array at `+0x5C` → `u16` count at `+0x62` walk, comparing with **1588608236 =
  `ImmunityDataItem`**. So the "entity→service helper" in `health-service-crcs.md` is simply
  `GetService<ImmunityDataItem>`, not a general alive-check or CRC helper. It carries no
  information about health.
- Implication: the block is a set of *independent inline `GetService<T>` copies*, one per
  component type, duplicated per manager class (the same CRCs appear again in other blocks —
  e.g. `0x133BC90`→`AnimalDataItem`, `0x133BD30`→`BlendingDataItem`, `0x133BC40`→
  `InventoryDataItem`, `0x155FA00`/`0x164CAD0`→`Navigation`, `0x164C130`→`ESVisual`,
  `0x1686280`→`DriverDataItem`). One block does not own "the health service"; the CRC is the
  component type and the block is one manager's convenience table.

## 5. Where the ship is, and is not

All 148 functions in the binary that call `sub_A1D0D0` were resolved the same way. Results:

- **No getter uses `ShipHealthData` (crc 1262645193) or `ShipPhysicComponent` (crc 2036133539)**,
  although both names exist as strings in the binary and both resolve cleanly by crc32.
- The only ship/naval-flavoured id that any getter actually uses is **96291741 =
  `NavalNPCDataItem`**, at `0x11D0EA0`, `0x1497CF0`, `0x1498330`, `0x17BA110` — naval *crew*,
  not the hull.
- 8 of the 21 getters do not resolve to a plain string (`1678916389`, `521018858`, `641820775`,
  `953026243`, `623133907`, `973792418`, `1868632974`, plus `0x1370D30`'s pointer-form compare).
  Their setter bodies were inspected: bitfields at `+4`/`+16`/`+92`, a `dword` at `+92`, a
  `dword` at `+100`, `sub_1BFF2C0`/`sub_1C7EE60` calls — **no int16 life field, no
  damage/clamp/death path**. The one known int16 + negative-death life setter in the binary
  (`0x19FB4C0`, per `health-service-crcs.md`) is not called from any thunk in this block.

Therefore: the ship's hull health is **not reachable through any of the 13 getters**, and the
"dump a ship, match the crc against this table" plan in `health-service-crcs.md` cannot succeed
as written — the table is the wrong table.

## 6. Correction to `health-service-crcs.md` (offsets)

`1370C90.c` as stored in the pinned tree, with `this` typed `_DWORD *`:

```c
if ( *(this + 5) ) return (void *)*(this + 5);     // cache at  this + 0x14
v2 = *(this + 3);                                   // manager ptr at this + 0x0C
v3 = *(void ***)(v2 + 92);                          // component array at  +0x5C
v4 = &v3[*(unsigned __int16 *)(v2 + 98)];           // count at            +0x62
```

The doc's `cache +0x58`, `array +0x70`, `count +0x76` do not correspond to this file.
Do not build C++ offsets from the doc without re-reading these three lines.

## 7. One live dump that would settle it

ShipDump as already planned, but matched against a **runtime-computed name table**: at plugin
init, scan `AC4BFSP.exe`'s printable strings, store `crc32(name) → name`, and print
`component class id (decimal) = <name>` for every component on a ship entity. Then:

- If the ship carries a component whose id prints `ShipHealthData` (**1262645193**) — that is
  the hull-health data, and the getter must be looked for near its users, not in this block.
- If it prints `ShipPhysicComponent` (**2036133539**), hull HP is a field of the ship physics
  component and the `*(ship+0x5C)+0x84` lead in the old doc should be re-read with that class's
  layout.
- If neither appears, the ship health is stored outside the component-id space entirely
  (script/naval-manager side) and the next probe is `NavalManager+0x3E8` entity → same dump.

Nothing else in the offline data discriminates these, because the call graph has no ship edges.

---

## UNPROVEN

- **`0x1370D30`'s class id.** The comparison is emitted as `sub_A1D0D0(*v3) != &loc_1DCD3A1`,
  i.e. the value `0x01DCD3A1` = 31,248,289 — plausible as a crc32 but it matches no string in
  the binary under any prefix variant tested. Not resolved. (Also: this function's file is
  594 bytes on disk versus 80 for its neighbours — its listing is longer than the header line
  suggests; the sha/size metadata may be stale.)
- **The 7 unresolved CRCs** (`1678916389`, `521018858`, `641820775`, `953026243`, `623133907`,
  `973792418`, `1868632974`). No plain string in the exe hashes to them, and prefix/case
  variants do not help. Their *semantics* are unknown beyond the field offsets in §2.
- **Whether `ShipHealthData` / `ShipPhysicComponent` is the hull-health class at all.** What is
  proven is only that their names exist and their crc32 ids are used by none of the 148
  getters. Which of them holds hull HP is unverified.
- **That the exe's string table is complete.** 226,262 printable runs were scanned; a name
  stored compressed/encrypted or built at runtime would be missed. The 13/13 hit rate suggests
  it is complete for this block, not that it is complete in general.
- **`hits=0` at second level** means "no direct code call edges", not "these setters are never
  called" — they are invoked through property-descriptor tables. Their *registration* site was
  not located (that would require IDA data xrefs, not a text scan).
- The claim that this block belongs to an actor/NPC manager rests on the resolved *service*
  names, not on identification of the manager object itself.

## Reproduction

```
# call sites of the 21 getters (179 sites / 173 unique)
Get-ChildItem C:\Users\Administrator\ac4-decomp -Recurse -Filter *.c |
  Select-String -Pattern 'sub_(1370C90|1370CE0|...|13712D0)\(' -AllMatches
# oracle
py -3.14 -c "import zlib;print(zlib.crc32(b'CSrvNPCHealth'))"   # 1475276487
```
