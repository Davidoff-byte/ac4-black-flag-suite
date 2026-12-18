# Is `GcLShip+0xB4` (max hull) a class constant, or per-instance?

Static RE, 2026-11-08. Binary `AC4BFSP.exe` (imagebase `0x400000`), IDB
`D:\SteamLibrary\steamapps\common\Assassin's Creed IV Black Flag\AC4BFSP.exe.i64`, session `ff4307ea`,
tools: `ida` MCP (`find_bytes`, `get_bytes`, `get_global_value`, `decompile`, `entity_query`,
`search_text`) + decomp tree `C:\Users\Administrator\ac4-decomp\`.

**Verdict in one line:** `+0xB4` is **per-instance, not a class constant** — proven (ctor writes a
global default, the live Jackdaw holds a different value). Whether a *player upgrade* can drive it is
**NOT PROVEN** — no upgrade→`+0xB4` path was found, and no caller of the vtable setter was identified.

---

## 1. Confirmed groundwork (re-verified in this session, not taken on trust)

### 1.1 The setter is vtable slot `0x130` — verified byte-for-byte

`GcLShip` vtable `0x026A34E8` (confirmed independently: the GcLShip destructor `sub_121E8E0` stores it
at object+0, see §1.4). Reading 16 bytes at `0x26A3610`:

```
0x26A3610 : 0x0121F190
0x26A3614 : 0x012279B0
0x26A3618 : 0x0121F2F0      <-- slot 0x130 == sub_121F2F0  (the max setter)
0x26A361C : 0x0054DEB0
```

So `0x26A34E8 + 0x130 = 0x26A3618` and that slot really does hold `sub_121F2F0`. The dispatch's
claim is correct.

### 1.2 `sub_121F2F0` is a *float* store at `+0xB4` with a floor of 1.0

Decompiled live (`decompile 0x121F2F0`, addresses shown by IDA):

```c
void __thiscall sub_121F2F0(_DWORD *this, float a2)
{
  int v2; // xmm0_4
  v2 = 1065353216;                 /*0x121f2f3*/   // == 0x3F800000 == 1.0f
  if ( a2 > 1.0 )                  /*0x121f303*/
    v2 = LODWORD(a2);              /*0x121f305*/
  *(this + 45) = v2;               /*0x121f308*/   // (_DWORD*)this + 45  == +0xB4
}
```

Instruction-level confirmation from a byte scan — the store is `movss`, i.e. the field is a **float**:

```
F3 0F 11 81 B4 00 00 00   @ 0x121F308    movss dword ptr [rcx+0B4h], xmm0
```

So `+0xB4` is a float, clamped to a minimum of `1.0f`. (A "max HP" setter that refuses values below 1
is ordinary; the same code shape would be a ratio setter, but the live values in §1.3 are absolute HP,
so absolute HP it is.)

### 1.3 The constructor's class default is `1000.0f` — not 12000

`dword_1E3F1C0` (the global the ctor copies from, per the dispatch) reads:

```
get_global_value 0x1E3F1C0  ->  0x447a0000   == 1000.0f
```

and the constructor-side store is

```
F3 0F 11 86 B4 00 00 00   @ 0x1224370    movss dword ptr [rsi+0B4h], xmm0
```

`0x1224370` is `0x1224300 + 0x70`, i.e. inside the ctor given as `0x1224300` in the dispatch. **Caveat:**
`0x1224300` is not present in the decomp tree and I did not decompile it (it was not needed once the
store was located by bytes); the attribution "this store is the ctor's" is the dispatch's, not
independently re-derived here. It is recorded in the UNPROVEN list.

### 1.4 GcLShip identity check — the destructor

`121E8E0.c` (tree, `size=1890`), first lines:

```c
int __thiscall sub_121E8E0(int this)
{
  ...
  v2 = *(_WORD *)(this + 10) == 0;
  *(_DWORD *)this = &off_26A34E8;          // GcLShip vtable written at +0
  if ( !v2 ) sub_9FDE20((unsigned int *)this);
  ...
```

This is the only tree file that mentions `26A34E8`; it is a teardown routine (releases ~40 refcounted
members at +160 … +2464). It confirms the vtable/class identity and nothing about `+0xB4`.

### 1.5 What the live probes already showed (from `ops/evidence/ship-ghost-hp.md`)

| object | `+0xB4` (max) | `+0xD0` (current) |
|---|---|---|
| real Jackdaw (ship #1) | **12000** | — |
| AI ship | 12000 | — |
| **duplicated** GcLShip (ghost of the local ship) | **1000** | 50 |

The duplicate carries `1000` — exactly `dword_1E3F1C0` — while the same class's real instance carries
`12000`. **That is the whole answer to the title question**: the value cannot be a class constant,
because one instance of the class holds the ctor default and another holds 12000.

---

## 2. Caller hunt for vtable slot `0x130` — attempted, **not closed**

### 2.1 What was searched

| search | result |
|---|---|
| `find_bytes "FF 9? 30 01 00 00"` (call `[reg+130h]`) | **0** |
| `find_bytes "8B 9? 30 01 00 00"` (the dispatch's `mov` pattern) | **0** |
| `find_bytes "FF 90 30 01 00 00"` (call `[rax+130h]`) | **0** |
| `search_text "call.*\+130h\]"` (regex, disasm) | **0** |
| `find_bytes` full `8B /r` sweep, disp32 `0x13000` — all 64 ModRM values `0x80..0xBF` | **444 sites** |
| `search_text "130h]"` (literal, disasm) | 10 hits, 6 non-stack, all other classes' fields |

**Tooling caveat, important for anyone repeating this:** `find_bytes` silently fails on the `?`
nibble wildcard in this MCP build. `"8B 9? 30 01 00 00"` returns 0, and so does a control pattern
`"48 8B 05"` (which certainly exists). Substituting explicit bytes (`"8B 98 30 01 00 00"`) returns
hits immediately. **A zero from a wildcard pattern here means nothing.** The 444-site number above
comes from the explicit-byte sweep, which is trustworthy.

### 2.2 Why the 444 sites did not resolve to a caller

`+0x130` is an extremely common displacement; the great majority are fields of unrelated classes.
Filtering requires knowing which site's base register holds a `GcLShip`. The intended filter —
`lookup_funcs` on each site to find the enclosing function, then decompile only functions that also
touch a GcLShip — failed operationally: most sites return `"Not a function"`, e.g.

```json
{"query":"0x4d7b94","fn":null,"error":"Not a function"}
{"query":"0x68e10e","fn":null,"error":"Not a function"}
{"query":"0x1232e0c","fn":null,"error":"Not a function"}
```

i.e. large parts of `.text` are not defined as functions in this IDB (the decomp tree is likewise
partial — 128,340 files, and the ctor `0x1224300` is missing from it).

**No call site of slot `0x130` is quoted in this report.** That is a gap, and it is the reason the
upgrade question stays open rather than answered negatively.

What *can* be said from the 444-site sweep: no site sits in the immediate neighbourhood of the
GcLShip code (`0x121E000`–`0x1225000`) other than the two known writers, `0x121F308` (setter) and
`0x1224370` (ctor). That is suggestive of "spawn-time only", but it is **not** proof, because a caller
can live anywhere and because the 444-site list includes functions I could not resolve.

---

## 3. `HealthExtraUpgradeComponent` — the class exists; its apply path is **not** found

### 3.1 The RTTI/string names are real

`entity_query names` + `get_string` resolved these literals in the IDB:

```
ExtraUpgradeAmountData
ExtraUpgradeAmountComponent
ExtraUpgradeAmountResultContainer
ExtraUpgradeComponent
ExtraUpgradeData
ExtraUpgradeResultContainer
ExtraUpgradeEvent
ShipUpgradeSettings
ShipUpgradeSettingsCategory
ShipUpgradeManagerDLCAddon
UIShipUpgradeStats
GcLShip
```

So there is a coherent "extra upgrade" family: a *Data*, a *Component*, and a *ResultContainer*, plus a
ship-upgrade settings/manager pair. That is a real, structured upgrade system — not a stray symbol.

### 3.2 The names are not referenced by code

`xrefs_to aExtraupgradeam_0 / aExtraupgradeam / aExtraupgradeco / aExtraupgradeda` →
`xref_count: 0` for all four. `search_text` over the listing for `ExtraUpgradeAmountComponent`,
`HealthExtraUpgradeComponent` and `ExtraUpgradeAmountData` → 0 hits.

Consequence: the classes are instantiated through the generic component registry (class-id / CRC
lookup, as documented for `CSrvNPCHealth`), not by name. **The name cannot be turned into a vtable by
xref walking in this IDB.**

### 3.3 The class id given in the dispatch is absent

`2157123782 == 0x809318C6 == -2137843514`. Searched the entire decomp tree as unsigned, as signed, and
as hex — **no file contains it**, and no `sub_A1D0D0(...) == <that id>` getter exists in the tree. So
the id could not be tied to a component instance or to a field.

### 3.4 What this does *not* mean

Absence of the id in the tree is weak evidence — the tree is partial (the GcLShip ctor itself is
missing from it). The honest statement is: **the component's ctor, its amount field, and the code that
applies that amount were not located, and therefore "does it reach `+0xB4`" is unknown.**

---

## 4. Answer, split by what is proven and what is not

**Can a player's ship max hull differ from the class default?**
**Yes — proven.** The ctor writes `1000.0f` from `dword_1E3F1C0`; the live Jackdaw holds `12000.0f`;
the duplicated ship holds `1000.0f`. Three different values on the same class ⇒ the field is instance
state written after construction.

**By how much, and through what call?** Unknown above the ctor default: 1000 → 12000 is a 12× spread
already observed, and the observed tiers on live ships are 350 / 900 / 12000 / 52000. The mechanism
that moves an instance from 1000 to its real value is **not identified**. Candidates, none proven:
(a) the spawn/archetype path calling `slot 0x130` with the class's tuned value; (b) a direct store
from a class descriptor; (c) an upgrade component.

**Is there an upgrade path?** **NOT FOUND** — and, deliberately, not claimed negative. The upgrade
*classes* exist, but no code path from an upgrade amount to `+0xB4` was demonstrated.

---

## 5. Consequence for the ghost-proxy fingerprint

The proxy picks a local AI ship whose `+0xB4` equals the peer's `PlayerState::shipMaxHP`. Given the
above, that is **unsafe as an equality test**, for three independent reasons:

1. `+0xB4` is instance state, not class identity. Two ships of the *same* class can hold different
   values (1000 vs 12000 is already observed within one class).
2. It is a **float**. Exact equality across a network round trip, after any float formatting /
   truncation, is fragile — the peer sends a number, the local match compares bits.
3. The value is a *tier* (350 / 900 / 12000 / 52000), so it also carries no ship-class information
   beyond "roughly how big".

If the peer's hull is upgraded, its `shipMaxHP` moves off any local AI ship's value and the match
fails — the ghost then wears the nearest arbitrary class or none. This does not break the wire, it
breaks the *appearance*, which is exactly what the proxy exists to get right.

### 5.1 Proposed fix (ranked)

1. **Send an explicit class hint, not just HP.** The sub-entity count on the GcLShip is already used
   elsewhere in this project as a cheap structural fingerprint; send `(shipMaxHP, subEntityCount,
   vtableId)` and match on the structural pair first, using HP only as a tie-breaker. Class identity
   should never be inferred from a gameplay-tunable float.
2. **Match on ratio/nearest tier, never equality.** If only HP is available: pick the local AI ship
   minimising `|log(local/peer)|`, and record the chosen class in the log line. Accept "nearest" as
   the contract, and say so in the UI/log so a mismatch is visible rather than silent.
3. **Do not use the duplicate's own `+0xB4` as a proxy for the peer.** §1.5 shows a duplicated ship
   carries `1000` — the ctor default — regardless of what the original carries. Reading the ghost's
   `+0xB4` tells you nothing about the peer's ship.

### 5.2 Cheapest next probe (settles the open question)

Write `+0xB4` on the *local* Jackdaw to a distinctive value (e.g. `33333.0f`) at runtime, then check
whether it survives one frame / one damage tick, and whether the hull bar scales:

- survives + bar scales ⇒ the field is authoritative and freely writable ⇒ upgrading a peer's ship is
  a data write, and the proxy must tolerate arbitrary values (fix #1 mandatory);
- reverted within a frame ⇒ a system owns the field and rewrites it from a table each tick ⇒ the
  upgrade route is that table, and the proxy should match the table, not the field.

That probe is one memory write and one readback, and it decides more than any further static search.

---

## 6. UNPROVEN (explicit)

1. **No caller of vtable slot `0x130` is identified.** The dispatch's central request is unanswered;
   the 444-site sweep is a lead, not a result.
2. **`0x1224300` is the GcLShip ctor** — taken from the dispatch; the function is absent from the
   decomp tree and was not decompiled here. Only its `+0x70` store to `+0xB4` was located by bytes.
3. **`0x1224370`'s store uses `dword_1E3F1C0`** — the store was located by bytes; the operand linkage
   to `0x1E3F1C0` is the dispatch's claim. `0x1E3F1C0 == 1000.0f` *was* verified.
4. **`HealthExtraUpgradeComponent`'s ctor, amount field, and apply site** — not located. Class id
   `2157123782` does not appear anywhere in the decomp tree.
5. **Where 12000 comes from at spawn** — no code identified. Whether it is `slot 0x130`, a direct
   store, or a table copy is unknown.
6. **Whether upgrades can change `+0xB4` after spawn** — unknown, in both directions.
7. **The decomp tree is partial** (128,340 of an unknown total; the GcLShip ctor is among the missing),
   so every "no matches in the tree" statement above is bounded by that.

## 7. Reproducible commands

```
idb_open("D:\\SteamLibrary\\steamapps\\common\\Assassin's Creed IV Black Flag\\AC4BFSP.exe.i64")
get_bytes  regions=[{addr:"0x26A3610", size:16}]           -> slot 0x130 == 0x121F2F0
get_global_value queries=["0x1E3F1C0"]                     -> 0x447a0000 (1000.0f)
decompile 0x121F2F0                                        -> max(1.0f, a2) store at +0xB4
find_bytes ["F3 0F 11 81 B4 00 00 00"]                     -> 0x121F308 = the setter's movss
find_bytes ["F3 0F 11 86 B4 00 00 00"]                     -> 0x1224370 = the ctor's movss
find_bytes 64x "8B {80..BF} 30 01 00 00"                   -> 444 sites (all classes)
entity_query names "*Extraupgrade*" / "*Gclship*"          -> class-family strings
xrefs_to ["aExtraupgradeam_0", ...]                        -> 0 xrefs
```
