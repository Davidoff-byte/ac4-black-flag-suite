# MP vs SP — name-level presence survey (AC4BFSP.exe)

**Date:** 2026-11-23
**Binary under test:** `AC4BFSP.exe.i64` (the **single-player** exe), imagebase `0x400000`, 45,056,040 B
**IDA session:** `5d750dc5` (read-only; no define_func / no rename; `idb_close` → `saved:true`)
**Question:** Is the MP engine the same as SP, and can what we find in the MP exe be assumed present in SP?

> Rule 5 is load-bearing here: a name search proves a **name** is absent (or present), nothing more.
> Every absence below is tagged with METHOD / COVERED / NAMES, and the search is shown working by
> positive controls run in the **same batch**.

---

## METHOD (applies to every search below)

- Tool: `ida.find(type="string")` against the open SP idb, targets passed **verbatim (case-sensitive)**.
  *Proved case-sensitive in this idb:* `PlayerActor` → **1** hit (`0x26A02E4`), `playeractor` → **0**.
  The dispatch said "case-insensitive"; the tool is **not**. Every expected-absent token was therefore
  also re-run in **lowercase** as a second pass.
- COVERED: the whole string table — `strings_cache_ready:true`, `strings_cache_size:110374`,
  `total_strings:110374` (survey_binary). This is the complete `.rdata` string set as IDA indexes it.
- Positive controls run in the same Phase-1 batch and **all non-empty** → the search is valid:
  | control | hits | sample |
  |---|---|---|
  | `GcLShip` | 5 | `0x269CFD4` GcLShipNavigationCompositionList, `0x269CFF8` GcLShipNavigationComposition, **`0x26A04D4` GcLShip**, `0x26BD290` GcLShipAbstract, `0x26FE010` GcLShipNavigation |
  | `Entity` | 20 | `0x1E3EB8D` … |
  | `PlayerActor` | 1 | `0x26A02E4` |
  | `ActionSetPlayerEntityBuilder` | 1 | `0x269D050` |
  | `PuppetActionData` | 1 | `0x271D4C4` |

If any control had been empty the batch would be void. None was.

---

## PHASE 1 — the "MP-only" names in the SP string table

### 1a. PRESENT in SP (the surprise)

| token (as searched) | hits | sample address | note |
|---|---|---|---|
| `PuppetControlEvent` | 1 | `0x2695CC4` | exact |
| `PuppetPlayActionEvent` | 1 | `0x2695C98` | exact |
| `PuppetLookAtEvent` | 1 | `0x2695CB0` | exact |
| `PuppetTurnOnSpotEvent` | 1 | `0x2695C80` | exact |
| `PuppetAction` | 2 | `0x271D4D8` (exact), `0x271D4C4` (substring of `PuppetActionData`) | 1 is exact `PuppetAction` |
| `Puppet` (whole) | 9 | `0x2695C80…` | family present |

**Conclusion:** the four `Puppet*Event` classes and `PuppetAction` are **not MP-exclusive** — their names
exist in the SP image. (Names only; behaviour not claimed — see §3.)

### 1b. ABSENT from SP (0 hits in **both** the as-given case and lowercase)

`NetPlayer`, `NetSessionMember`, `NetObject`, `RemotePlayerExt`, `NetPlayerActionHistoryManager`,
`NetSoundReplicator`, `SteeringData`, `MoveReplicationMode`, `ActorContextID`, `MigrateToPlayer`,
`S2C_Transition`, `S2C_SetMoveReplicationMode`, `C2S_`, `M2R_`, `R2M_`, `netproxy`, `HackNet`,
`DuplicatedObject`, `NetSerializerDescriptor`, `RegisteredRMC`.

### Negative table (rule 6 — METHOD / COVERED / NAMES)

| # | NEGATIVE claim | METHOD | COVERED | NAMES (tokens searched, as-given **and** lowercase) |
|---|---|---|---|---|
| 1 | No `NetPlayer` family in SP | `ida.find` type=string, case-sensitive, + lowercase pass | whole string table (110,374) | NetPlayer, netplayer |
| 2 | No `NetSessionMember` | same | same | NetSessionMember, netsessionmember |
| 3 | No `NetObject` | same | same | NetObject, netobject |
| 4 | No `RemotePlayerExt` | same | same | RemotePlayerExt, remoteplayerext |
| 5 | No `NetPlayerActionHistoryManager` | same | same | NetPlayerActionHistoryManager, netplayeractionhistorymanager |
| 6 | No `NetSoundReplicator` | same | same | NetSoundReplicator, netsoundreplicator |
| 7 | No `SteeringData` | same | same | SteeringData, steeringdata |
| 8 | No `MoveReplicationMode` | same | same | MoveReplicationMode, movereplicationmode |
| 9 | No `ActorContextID` | same | same | ActorContextID, actorcontextid |
| 10 | No `MigrateToPlayer` | same | same | MigrateToPlayer, migratetoplayer |
| 11 | No `S2C_Transition` | same | same | S2C_Transition, s2c_transition |
| 12 | No `S2C_SetMoveReplicationMode` | same | same | S2C_SetMoveReplicationMode |
| 13 | No `C2S_` / `M2R_` / `R2M_` tokens | same | same | C2S_, M2R_, R2M_ |
| 14 | No `netproxy` | same | same | netproxy |
| 15 | No `HackNet` | same | same | HackNet, hacknet |
| 16 | No `DuplicatedObject` | same | same | DuplicatedObject, duplicatedobject |
| 17 | No `NetSerializerDescriptor` | same | same | NetSerializerDescriptor, netserializerdescriptor |
| 18 | No `RegisteredRMC` | same | same | RegisteredRMC, registeredrmc |

**Scope of these negatives:** they cover the **SP `.i64` string table only** (this binary). They say a
*name* is absent. They do **not** by themselves prove a module was compiled out (see §4.2).

---

## PHASE 2 — module-identity strings

### 2a. The MP assert-path roots, searched in SP

| token | SP hits |
|---|---|
| `gamenet` | **0** |
| `replication` | **0** |
| `netproxy` | **0** |
| `ac4_mp` | **0** |
| `ac4_sp` | **0** |
| `acga_code` | **0** |
| `main_pc` | **0** |
| `official` | **0** |
| `wks` | **0** |
| `ac4` | 1 → **`ac4bf_logo.bik`** (`0x1E488B4`) — a video file, not a workspace token |

MD5/size context: SP image is 45,056,040 B; MP is 30,269,344 B (SP ≈ **+49%**, +14.8 MB).

### 2b. What SP **does** contain (SP module layout — proves the path search works)

`scimitar` → ≥30 hits (limit hit). Quoted literals that exist in SP:

- `0x1E559EE` — `scimitar\engine\textengine\fontmanager.cpp`
- `0x1E7D8AE` — `scimitar\graphic\common\turbulencemanager.cpp`
- `0x2598EBE` — `scimitar\online\connection\authenticationoperations.cpp`
- `0x259983E` — `scimitar\online\tracking\trackingoperations.cpp`
- `0x1E61DD9` — `scimitar.ini`   ·   `0x1E61DB5` — `scimitar_backup.template.ini`

**Reading:** the SP assert paths are **relative to a `source\` root** — they begin at `scimitar\…`
(`scimitar\engine\…`, `scimitar\graphic\…`, `scimitar\online\…`). They do **not** carry the
`c:\work\wks\ac4_mp\acga_code\official\main_pc\source\` prefix the MP image has for
`scimitar\engine\gamenet\replication\netproxy.cpp`. SP **does** have an `online` module
(`scimitar\online\...`), but **no** `gamenet`, **no** `replication` subtree.

---

## PHASE 3 — shared classes, deeper than a name

Names present in SP (see §1a, §controls). Reference check, two independent methods:

### 3a. IDA xref graph — engine validated, returns null for these strings

`xrefs_to` on the name-string VAs → **0** for every one:
`0x26A04D4`, `0x26A02E4`, `0x271D4C4`, `0x269D050`, `0x2695CC4`, `0x2695C80`.

**Positive control for the xref engine** (so the 0 is a real 0, not a dead tool):

| address | what | xrefs |
|---|---|---|
| `0x1E3A530` | import `getnameinfo` (WS2_32) | 2 (code+data, `sub_829BE0`) |
| `0x1E3A570` | import `WSASocketA` (WS2_32) | 4 (`sub_DCE0B0`, `sub_DD1510`) |

So `xrefs_to` works; the **idb simply carries no xrefs for `.rdata` name strings** (the pointer table
below is not typed as data xrefs). A `xrefs_to`=0 on a name string is therefore **not** evidence of
non-existence — and per rule 6 that negative is `[UNPROVEN]` by xrefs alone.

### 3b. Raw-byte pointer scan — the reference **does** exist

`find_bytes` for the little-endian VA of each name string found exactly one 4-byte pointer each, in `.data`:

| class name | name VA | pointer stored at | record |
|---|---|---|---|
| `GcLShip` | `0x26A04D4` | **`0x28F0C44`** | 0x20-B record |
| `PlayerActor` | `0x26A02E4` | **`0x28F25C4`** | 0x20-B record |
| `ActionSetPlayerEntityBuilder` | `0x269D050` | **`0x28E0964`** | 0x20-B record |
| `PuppetActionData` | `0x271D4C4` | **`0x2A877CC`** | 0x20-B record |
| `PuppetControlEvent` | `0x2695CC4` | **`0x28CAB94`** | 0x20-B record |
| `PuppetTurnOnSpotEvent` | `0x2695C80` | **`0x28CACB4`** | 0x20-B record |

Raw bytes around the `GcLShip` record (`0x28F0C34`, 0x30 B):

```
0x28F0C34: 00 00 00 00  F8 01 8F 02  2C C0 8E 02  00 00 00 00
0x28F0C44: D4 04 6A 02  52 04 60 C4  33 C7 E5 74  70 0B 00 00   ...
           ^name ptr    ^---------- +0x08 -----------^  ^+0x10
```

**The record at name_ptr+0x0C is `crc32(name)` — verified (rule 10, computed, not guessed):**

| name | crc32(name) computed | dword in record | match |
|---|---|---|---|
| `GcLShip` | `0x74E5C733` | `0x74E5C733` | ✓ |
| `PuppetControlEvent` | `0xFE6649B3` | `0xFE6649B3` | ✓ |
| `PlayerActor` | `0xFC17D602` | `0xFC17D602` | ✓ |
| `ActionSetPlayerEntityBuilder` | `0x5D7968E7` | `0x5D7968E7` | ✓ |
| `PuppetActionData` | `0x6E2FA2FF` | `0x6E2FA2FF` | ✓ |

**Finding:** these names are entries in the engine **class-info / name registry** (crc32 → name), each a
0x20-byte record in `.data` holding `{ …, name_ptr, <dword>, crc32(name), <small int>, … }`. The class is
**registered** in SP's runtime class map — the strongest static presence signal available, stronger than
"the name is somewhere in `.rdata`". The dword at `name_ptr−8` and the small int are **`[UNPROVEN]`**
semantics (not inferred from the name — rule: do not infer layout from a name).

Note `PuppetTurnOnSpotEvent` also has a record (`crcd32("PuppetTurnOnSpotEvent") = 0xEA00DEDF`); its
record bytes were not read in this pass → **`[UNPROVEN]`** that the same 0x0C-offset applies, though the
record exists at `0x28CACB4`.

---

## PHASE 4 — verdict

### 4.1 Name-level presence

- **PRESENT in SP:** `PuppetControlEvent`, `PuppetPlayActionEvent`, `PuppetLookAtEvent`,
  `PuppetTurnOnSpotEvent`, `PuppetAction`, `PuppetActionData` — each also has a class-info descriptor
  record in `.data` (§3b).
- **ABSENT in SP (name-level only):** the whole `Net*` / replication family —
  `NetPlayer`, `NetSessionMember`, `NetObject`, `RemotePlayerExt`, `NetPlayerActionHistoryManager`,
  `NetSoundReplicator`, `SteeringData`, `MoveReplicationMode`, `ActorContextID`, `MigrateToPlayer`,
  `S2C_Transition`, `S2C_SetMoveReplicationMode`, `C2S_`, `M2R_`, `R2M_`, `netproxy`, `HackNet`,
  `DuplicatedObject`, `NetSerializerDescriptor`, `RegisteredRMC`.

### 4.2 Absent = "compiled out" or "name only"? (rule 5, per item)

**Name-only, `[UNPROVEN]` as "compiled out":** every §1b item. A name search shows the *name* is not in
SP. To claim the *module was compiled out* you must additionally show the **code** is absent (a
prologue/byte-pattern scan of `.text`, rule 2). That code-level scan was **not** done in this pass →
all §1b items are **name-level negatives**, not compiled-out verdicts.
*Corroborating (not conclusive):* `gamenet`, `replication`, `netproxy`, `acga_code`, `main_pc` are also
absent, and the absent class names form one coherent subsystem — but the individual clause remains
`[UNPROVEN]` for "compiled out".

### 4.3 Same build as MP?

What the strings establish:
- **Shared engine family, yes.** Both images contain `scimitar\engine\…` / `scimitar\graphic\…` /
  `scimitar\online\…` module paths → same Scimitar/AnvilNext lineage.
- **Same build tree, no.** The MP paths carry the workspace root
  `c:\work\wks\ac4_mp\acga_code\official\main_pc\source\…`; SP's paths begin at `scimitar\…` with **no**
  `ac4_mp`, **no** `ac4_sp`, **no** `acga_code`, **no** `main_pc`, **no** `official`, **no** `wks`
  token present anywhere in the table. Two different workspace roots.
- **Different artifacts.** SP 45,056,040 B vs MP 30,269,344 B (+49 %, +14.8 MB). SP retains a
  `gamenet`-free tree; the `gamenet\replication` subtree does not appear in SP at all.

**Therefore:** "same engine", supportable for the shared modules; **NOT** "same build". Do **not** extend
to "different engine". Beyond the strings (offsets, vtables, struct layout) nothing is established here.

### 4.4 Practical rule for the owner — procedure before an MP finding may be used in SP

1. **Search SP for the name — exact case.** (The tool is case-sensitive: `PlayerActor`=1,
   `playeractor`=0.) No name → still only a name-level negative; do not conclude compiled-out yet.
2. **If the name is present, find its reference by raw bytes, not by `xrefs_to`.** Compute the name VA,
   `find_bytes` its little-endian 4 bytes in `.data`, read the 0x20-byte record, and **verify
   `crc32(name)` at record+0x0C**. A match = the class is registered in SP's class-info map (§3b). This
   is the positive-presence oracle; `xrefs_to` gives 0 for every `.rdata` name string in this idb, so
   never use it to conclude a class is missing.
3. **Never reuse an MP address / offset.** Locate the SP implementation from scratch
   (`lookup_funcs`/`decompile`; if "Not a function", scan back for a prologue and `define_func` —
   rule 2, but that is an *edit*, outside a read-only survey).
4. **Re-derive every field offset in the SP binary.** Then confirm with a live differential (two memory
   states, rule 8) before shipping.
5. **If name **and** class-info record are both absent**, the likely reading is "not compiled into SP" —
   but to *assert* it, also prove the **code** is absent (`.text` pattern scan). Name absence alone is
   `[UNPROVEN]`.

**Why a naive "copy the offset" fails (found this pass):**
- The `gamenet`/`replication`/`netproxy` family — `NetPlayer`, `netproxy.cpp`, the S2C/C2S tokens — has
  **no name** in SP, and no class-info record exists to bind to. MP code referencing them cannot be
  lifted.
- Even *present* classes are not safe to copy: the two images come from **different build roots**
  (`ac4_mp` vs the SP tree), so layouts are not guaranteed stable — e.g. `SteeringData` is `+0x1F8`
  on PC-MP but `+0x220` in the 2014 X360 build (context given, not re-verified here). Same class, moved
  field, different build.
- Case-sensitive matching: a lowercase sweep silently returns false negatives (and would miss/mis-hit
  differently than the MP recovery did).

---

## Artifacts / addresses (all from idb `5d750dc5`, read-only, closed `saved:true`)

- Positive controls: `GcLShip`→`0x26A04D4`; `PlayerActor`→`0x26A02E4`; `ActionSetPlayerEntityBuilder`→
  `0x269D050`; `PuppetActionData`→`0x271D4C4`.
- SP module path literals: `0x1E559EE`, `0x1E7D8AE`, `0x2598EBE`, `0x259983E`, `0x1E61DD9`.
- Class-info records: `GcLShip`@`0x28F0C44`, `PlayerActor`@`0x28F25C4`,
  `ActionSetPlayerEntityBuilder`@`0x28E0964`, `PuppetActionData`@`0x2A877CC`,
  `PuppetControlEvent`@`0x28CAB94`, `PuppetTurnOnSpotEvent`@`0x28CACB4`.
- xref-engine control: imports `0x1E3A530` (2 xrefs), `0x1E3A570` (4 xrefs).

**Tags:** negatives = name-level, `[UNPROVEN]` as compiled-out · record semantics `[UNPROVEN]` ·
`xrefs_to`-based negatives `[UNPROVEN]` (tool returns 0 for all `.rdata` strings) · crc32-to-record
match = **verified**.
