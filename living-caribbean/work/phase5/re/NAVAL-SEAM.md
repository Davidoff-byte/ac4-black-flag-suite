# NAVAL-SEAM — static IDA proof pass for boarding-decision / fleet / captain seam

Task: NATIVE-P2-NAVAL (worker, 2026-12-21). STATIC ONLY: no game launch, no screen input, no source/build/frozen-doc edits, no IDB save/mutation (`define_func` not used; only `lookup_funcs`, `xrefs_to`, `get_bytes`, `get_string`, `disasm`, `decompile`, `find_bytes`, `entity_query`).

IDB sessions: opened `D:\AC4-RE\ida\AC4BFSP.exe.i64` as session `ac4sp_naval`; it was evicted when another worker opened the same SP IDB, so all SP work after the first calls ran read-only on the shared SP session **`lbgroup`** (same IDB, imagebase `0x400000`). MP checks ran on **`0ca9abcf`** (`D:\AC4-RE\ida\AC4BFMP.exe.i64`). No `idb_save`, `patch`, `define_code`, `undefine`, or `define_func` was issued.

All tool calls below returned non-empty data unless explicitly noted (0-hit `xrefs_to`/`entity_query` and the 1-byte/0-match `find_bytes` are reported as they came back).

---

## 0. Bottom line

- **CONFIRMED static:** the boarding decision tokens are the ASCII strings **`"Free"` (0x026AC304), `"Seize"` (0x026AC30C), `"Sink"` (0x026AC314), `"None"` (0x0268FC84)**, and the decision executor `sub_12FEB00` dispatches on `[this+16]`:
  - `"Free"` → `sub_12F6820` (calls `sub_1276F20(dword_4DECBE0+356)`, emits event type **18**)
  - `"Seize"` → `sub_12FEA00` (calls `sub_10A9420(v2[242], *(v6+16), *(v8+356))`, emits event type **19**)
  - `"Sink"` → `sub_12F66E0` (emits event type **20**; optional NavalManager-derived event **55**)
- **CONFIRMED static (label only):** NAVAL_SINK telemetry `sub_1070CA0` logs `"Seize"` as **`"Board Add To Fleet"`** (`0x02691930`), `"Free"` as `"Board Reset Wanted Level"`, `"Sink"` as **`"Board Repair"`** (literal mapping in code — label permutation noted below), `"None"` as `"Board Other"`, default/disabled as `"Sink Fight"`. This is a **telemetry/log callback** (registered as `NAVAL_SINK` in `sub_10A20E0`), NOT the menu itself.
- **UNPROVEN / BLOCKED edge:** the actual **fleet roster/captain mutation** on `"Seize"` is not in the located code. The `"Seize"` branch resolves the boarded ship entity and calls `sub_10A9420` (a 25-entry ring-buffer stat writer + UI/event fire) and emits **event type 19**; the **listener/dispatcher of event 19 and any fleet-add/roster write is not located**. No call path from the seizure path to `GcLFleetManager`, `FleetManager`, or `FleetSaveGameData` was found. Captain identity, skill/weapon/size storage, growth, and save/load persistence: **UNLOCATED / UNPROVEN**.
- **Verdict for native naval Nemesis growth:** **LEAD ONLY, link BLOCKED at event-19 listener + fleet roster/save layer.** Do not schedule `N-NAV-1` live work until the event-listener edge and fleet mutation API are proven (exact missing proof in §8).

---

## 1. Action 1 — `BoardingDecisionMenuOperator` descriptor/Data/factories/vtables + `sub_1070CA0`

### 1.1 Descriptor `0x02A903A0` and Data `0x02A90400` (CONFIRMED static bytes)
`get_bytes(0x02A903A0, 96)` / `get_bytes(0x02A90400, 128)` (SP `lbgroup`):
- Operator desc `0x02A903A0`: `+0x00=0x02A89180`, `+0x0C=0x0271FFC4` (`get_string` → `"BoardingDecisionMenuOperator"`), `+0x10=0x3A4FAB15` (base id), `+0x14=0x4D4901F1` (id = CRC32("BoardingDecisionMenuOperator")), `+0x18=0xE4` (size), `+0x30=0x01B93B20` (factory), `+0x40=0x014E52F0`, `+0x44=0x00A27040`, `+0x48=5`, `+0x4C=4`.
- Data desc `0x02A90400`: `+0x00=0x02A89228`, `+0x0C=0x0271FFA0` (`get_string` → `"BoardingDecisionMenuOperatorData"`), `+0x10=0x0EC6C309` (base id), `+0x14=0x1B0F8EC9` (id), `+0x18=0x58` (size), `+0x30=0x01B71E50` (factory). (`+0x58` starts the next descriptor `GetInventoryItemOperator`, name `0x0271FF84`, `xrefs_to(0x0271FF84)` not needed).
- `xrefs_to(0x02A903A0)` = 1 data (`0x02A89220`); `xrefs_to(0x02A90400)` = 1 data (`0x02A89248`). These are the class-descriptor pointer slots: `off_2A89220` is returned by operator vtable slot 5 (`sub_1B6F050`), and `off_2A89248` is used by the Data builder `sub_1B71EA0` (`sub_A38120(off_2A89248, ...)`). Both slots also referenced from class registration `sub_1A66EA0` (`0x1A68F09`, `0x1A68F14`).
- Note: `0x02A90400` is referenced **only** as data (`0x2A89248`), never by a direct `call`/`mov` to code.

### 1.2 Factories, ctors, vtables (CONFIRMED static)
- Operator factory `0x01B93B20`: bytes `55 8B EC 8B 4D 08 5D E9 ...` → thunk to `loc_1B8E950` (`lookup_funcs` = "Not a function"; `disasm` shows valid prologue at `0x1B8E950`: `push ebx; push esi; push edi; mov esi,ecx; call sub_5A4610; ...`). Ctor:
  - writes vtable **`off_2721B90`** (`0x1B8E95D`);
  - constructs 4 text/binding objects via `sub_707480` at `+0x30`, `+0x54`, `+0x78`, `+0x9C`;
  - `+0xC0 = &dword_4DD5F8C` (empty string), `+0xC4 = off_2721D74` callback struct, `+0xD0 = sub_78C550`, `+0xD8 = sub_1B89900`;
  - `+0xE0 = sub_407A00(sub_12B3360())` = string `"INVALID"` (`sub_12B3360` returns `0x0269196C` `"INVALID"`).
- Operator vtable `0x2721B90` (36 slots, `get_bytes` dwords): `0:0x1B828A0, 1:0x9F0AB0, 2:0x1B71D30, 3:0x1B71DC0, 4:0x1243A70, 5:0x1B6F050, 6:0x6C7780, 7:0x1B6F060, 8:0x1243A70, 9:0x1243A70, 10:0x169EB60, 11:0x1243A70, 12:0x6C7780, 13:0x17591A0, 14:0x6C7780, 15:0x1B9AF60, 16:0x1B8E9F0, 17:0x1B6F0B0, 18:0x00A02B10, 19:0x1B829E0, 20:0x1243A70, 21:0x1426140, 22:0x1714180, 23:0x1243A70, 24:0x170FD20, 25:0x6C7780, 26:0x6DDA60, 27:0x1426100, 28:0x1426100, 29:0x1243A70, 30:0x1243A70, 31:0x6C7780, 32:0x1B86510, 33:0x1B70370, 34:0x1B86620, 35:0x9F0AB0`.
  - Same shape as the contract menu operators in `CONTRACT-UI-SEAM.md` §4.3 (slot 2/3 stream, slot 5 getter = descriptor `off_2A89220`, slot 15 condition, slot 16 fill, slot 18 `0x00A02B10`).
- Data factory `0x01B71E50`: ctor `sub_5ABE50`, writes vtable **`off_2720348`**, byte `[esi+0x50]=1`; dtor `0x1B71E70`. Data vtable `0x2720348` (36 slots): `0:0x1B71E70, 1:0x1243A70, 2:0x18EB4D0, 3:0x1B71EA0, 5:0x1B6F0D0, 7:0x1876710, 8:0x595660, 10:0x1B71F70, 12:0x1B6F0E0, 13:0x1B71FC0, 15:0x1B6F130, 17:0x1A64690, 25:0x1B8EB50, 26:0x1B93B30, 27:0x1B93C00, 29:0x1B720F0, 31:0x1B72020, 32:0x1B72120, 34:0x1B6F140` (others shared `0x1243A70/0x6C7780/0x9F0AB0` etc.).
  - Data setters (from `disasm 0x1B71E50`): `0x1B71EE0` sets `[ecx+0x50]` (default 1), `0x1B71F00` sets byte `[ecx+0x6C]`, `0x1B71F20` sets byte `[ecx+0x6E]`. Data builder `0x1B71EA0` → `sub_A38120(off_2A89248, ...)`.
- **Slot 16 (fill) `sub_1B8E9F0` (CONFIRMED static decompile):** reads decision string at `this+0xE0`:
  - equals `"INVALID"` (`sub_12B3360`) → returns `{1,0,0,0}`
  - `"Free"` → `{0, this+0x54, 0, 0}`
  - `"Seize"` → `{0, this+0x78, 0, 0}`
  - `"Sink"` → `{0, this+0x9C, 0, 0}`
  - else → type `3` with an empty/fallback string (`sub_6B4180/sub_407A00/sub_41B8D0`).
- **Slot 15 (condition) `sub_1B9AF60`:** only active when `a5 == this+48` (`+0xC0`); compares `sub_12B3360()` etc. and checks `byte[a4+0x50]`, `sub_1B9AE40(a3)`; writes `{1,0,0,0}`; calls `sub_777350(this+208, sub_6E5470())` / `sub_FC4500(v7+648, 1)`. Returns `{0,0,3,0}` otherwise.
- **Data slot 26 `sub_1B93B30`:** uses `[edi+0x50]` (==1 test) and byte `[edi+0x6E]`; **slot 27 `sub_1B93C00`:** checks byte `[a3+0x6E]`, calls `sub_1B8EC20(a3)` / `sub_1B7CD80(1)` and `sub_4AC9A0` when `dword_4DEEDDC`; **slot 25 `sub_1B8EB50`:** resets `this[40..41]` and checks `*(a4+96)` via `sub_5220D0`. These are generic menu-operator condition/execute hooks, not fleet writes.
- **Slot 3 (stream clone) `sub_1B71DC0`:** `sub_A38120(off_2A89220, a2)` then copies 4 text fields at `+48/+84/+120/+156` and the `+192` field; **slot 2 (deser) `sub_1B71D30`:** reads 4 serialized text fields (`this+12/+21/+30/+39` dwords = byte `+0x30/+0x54/+0x78/+0x9C`) and serialized id `159662430` (= `0x0984D2CE`) into `this+48` dwords (`+0xC0`). **Neither reads/writes the `+0xE0` decision string** (ctor sets it to `"INVALID"`; no other writer to `+0xE0` found in this pass — see Risk 5).
- **No localization-id reference found in the operator class:** the four text slots are streamed/configured strings; no direct `0x00080186`/`0x0006FCB5` reference exists (consistent with `HASH-LOCALIZATION-RESOLUTION.md`). Option-ID/selected-option-callback/outcome-event inside this operator itself: **no outcome callback found**; it is a condition/fill operator only.

### 1.3 `sub_1070CA0` — telemetry, NOT the menu (CONFIRMED static)
- `sub_1070CA0` (size `0x3D0`) xrefs: 1 data at `0x10A2247` in **`sub_10A20E0`**. `sub_10A20E0` registers event/log handlers: `"NAVAL_STOP"` (`sub_1082700`+`sub_109B7A0`), `"NAVAL_SHOOT"` (`sub_106A9C0`+`sub_1051F00`), **`"NAVAL_SINK"` (`sub_106AA30`+`sub_1070CA0`, `0x10A223c-0x10A225d`)**, `"NAVAL_CONFLICT"` (`sub_106AAA0`+`sub_1097D10`), `"NAVAL_COLLISION"` (`sub_106AB10`+`sub_1051D20`), `"PLAYER_CARGO"` (`sub_106AB80`+`sub_105B5D0`), `"SPYGLASS_USED"` (`sub_106AA30`+`sub_1051DF0`), via `sub_9CBA90(name, obj)`. **Therefore `sub_1070CA0` = NAVAL_SINK telemetry logger.**
- Record struct read by `sub_1070CA0` (`esi` = `[ebx+0Ch]`):
  - `+0x00` ship type → `sub_1045CD0` → label `SHIPTYPE`;
  - `+0x04` ship AI type → `sub_1045BC0` → `SHIPAITYPE`;
  - `+0x10..0x1C` float x,y,z → `WEAKPOINTD` uses byte `[esi+0x20]`; position printed as `X/Y/Z`;
  - `+0x24` faction ref → `FACTION`;
  - `+0x28` byte: if 0 → decision label default `"Sink Fight"` (`0x02691960`); if non-zero, compares `[esi+0x2C]` (char*) with `sub_12B3370..A0` via `sub_56A210` (which is `strcmp(*this, a2)==0` with null handling — decompiled);
  - `+0x2C` decision string; `+0x08` entity handle id used by `sub_1137A90` to resolve entity; then logs `BOARDINGOBJKILLCREW/CAP/OFF/SCT`, `BOARDINGOBJDESTFLAG/POW` from entity `[eax+0x278]` bit flags and `[eax+0x60/+0x64/+0x68/+0x6C/+0x70/+0x74]` counters.
- String-getter mapping (CONFIRMED via decompile of each 6-byte function and `get_bytes`):
  | getter | returned literal | addr | telemetry label (`0x1070CA0`) | label VA |
  |---|---|---|---|---|
  | `sub_12B3370` | `"Free"` | `0x026AC304` | `"Board Reset Wanted Level"` | `0x02691944` |
  | `sub_12B3380` | `"Seize"` | `0x026AC30C` | **`"Board Add To Fleet"`** | `0x02691930` |
  | `sub_12B3390` | `"Sink"` | `0x026AC314` | **`"Board Repair"`** | `0x02691920` |
  | `sub_12B33A0` | `"None"` | `0x0268FC84` | `"Board Other"` | `0x02691914` |
  | `sub_12B3360` | `"INVALID"` | `0x0269196C` | default `"Sink Fight"` | `0x02691960` |
- **Discrepancy to flag:** in `sub_1070CA0`, the `"Sink"` token is logged as `"Board Repair"`, not as sinking. Either the log labels are permuted/legacy or `"Sink"` is the internal token for the repair-by-salvage option. Recorded literally; do not assume label semantics. `"Seize"` ↔ `"Board Add To Fleet"` is **only** a telemetry label in this pass, not a UI binding.
- **Real consumer of the tokens:** xrefs to literal addresses `0x026AC304/0C/14` (CONFIRMED static):
  - `"Free"`: `sub_12B3370`, `sub_12CA530` (`0x12CA548`), `sub_12FEB00` (`0x12FEDFF`), `sub_130CA30` (`0x130CD12`)
  - `"Seize"`: `sub_12B3380`, `sub_12CA530` (`0x12CA585`), `sub_12FEB00` (`0x12FEE41`), `sub_130CA30` (`0x130CE0D`)
  - `"Sink"`: `sub_12B3390`, `sub_12CA530` (`0x12CA59C`), `sub_12EE6C0` (`0x12EE724`), `sub_12FEB00` (`0x12FEE7D`), `sub_130CA30` (`0x130CDBA`)
  - `"None"` has 8 xrefs (label helpers and `sub_12B33A0`; not boarded).
- There is **no xref to `"Board Add To Fleet"` other than `sub_1070CA0`** (`xrefs_to(0x02691930)` = 1 data at `0x1070EAB`).

---

## 2. Action 2 — decision/outcome code and classes

### 2.1 Option filtering / enabling — `sub_130CA30` (CONFIRMED static decompile)
- Called only from `sub_130CF80` (`0x130CFD4`, size `0xB9`). `sub_130CF80` also calls `sub_1030650(*(this+12)+208, +212, 63)`, `sub_67DE50(+412)`, sets `[ctx+638]`, and returns `sub_A014A0(ctx, dword_4DEE314/0x4DEE284/0x4DEE2EC, 0)` (three UI states). `sub_130CF80` xref: `0x130D040` (tiny thunk, pointer at data `0x26ABDD0`).
- `sub_130CA30(this)`:
  - `v52 = *(this+3)` = boarding decision context; `v51 = *(ctx[55] + 316)` = **option-enable bitmask**;
  - enumerates entities via `sub_154F8B0(&v43)` and reads 72-byte option records via `sub_FB21B0(v21, dword_4DD5EE0)`; each record's **name string is at `+12`**; count at `+30` (`v40`); stores accepted records into `ctx[168]` array (grow policy `ctx[169]&0x3FFF`, max count `uint16` at `ctx+338`/`*((uint16*)v52+339)`).
  - **"Free"** accepted when `(v51 & 1) && !byte[ctx+642]`; if `byte[*(dword_4DECBE0)+572]` then checks `sub_169DF60()`, `sub_169DC80(3)`, `sub_1239030(dword_4DECBE0, 1)`, `sub_1239050(1)` before accepting.
  - **"Sink"** accepted when `(v51 & 4) && !byte[ctx+641]`.
  - **"Seize"** accepted when `(v51 & 2) && !byte[ctx+643]`, and requires `*(dword_4DE6D48+2116)+928 != 0` and `sub_5D0A50(1) == 0`.
  - `sub_12CA530(this, a2)` maps the same tokens to values: `"Free"→1`, `"Seize"→2`, `"Sink"→4`, `byte[ctx+639]→8`, default `9`. Called only from `sub_12EE300` (`0x12EE3EA`).
- `sub_130CF80`/`sub_130CA30` are the **option list builder/filter for the boarding decision UI**; the actual option strings come from streamed/configured 72-byte records (`+12`), not from the four literals directly.

### 2.2 Outcome executor — `sub_12FEB00` (CONFIRMED static decompile)
- Only caller: `sub_1302B30` (`0x1302B8B`, size `0x64`; xref only data `0x26ABEAC` — a vtable/table slot). `sub_1302B30` logic:
  - `ctx = *(a1+12)`; `v5 = *(v4+8)` where `v4 = *(*(a1+8)+8)+8`.
  - if `byte[v5+0x14]` → `sub_12FEF80(v5)` (fires event **17**, clears `[ctx[1072]+0]`, emits `sub_121D180` event when `sub_194E750 < *(*(dword_4DE6D48+2116)+728)`).
  - else if `byte[v5+0x15]`: if `byte[ctx+0x27B (635)]` → skip-decision path (`sub_12EE300(1)`, `byte[ctx+952]=1`, `sub_12D16F0(v5,...)`, `sub_12F68A0(v5)`); else → **`sub_12FEB00(v5)`**.
- `sub_12FEB00(this)` (size `0x3AB`):
  1. `v2 = *(this+3)` = context; looks up `NavalManager` via `*(*(*(v2+32)+112)+488)` vtable `+4` (matches `sub_71BD70` name lookup of `"NavalManager"`, see §2.4).
  2. If `owned-flag` (`(*(v2+212)+8 >>31)&**...`) and `*(v2+220)`:
     - gets `v8 = *(manager+2292)` (the NavalManager pointer) and sets **`*(v8+7072) = 1`** — the only direct NavalManager write found in the decision path;
     - `sub_154F8B0(&v31)` enumerates state; for `v10[1]==67 && state==11` zeroes; for `byte[*(dword_4E1CC54)+392] && v10[1]==56` zeroes; for object type 56 calls `sub_409870`/`sub_1135B40(508, ...)`;
     - `sub_17F50E0(v2+220+228, sub_12C20A0(...), 1)`, `sub_1535830(...)` (UI cleanup).
  3. **Branch on `*(const char**)(this+16)`** (after `sub_12EE300(1)`, `sub_12B33C0(v2)`, `sub_1135B40(714,0)`, `byte[v2+952]=1`; guarded by `sub_56B270(dword_2ABE4D4,10)`/`*(v2+220)` vtable `+172 != 11`):
     - **`"Free"` → `sub_12F6820(this)`** (size `0x70`): `sub_1276F20(dword_4DECBE0+356)` — notoriety/wanted-level write on the global `dword_4DECBE0` (same manager as P3 `ActionNotoriety lead`); then builds object `sub_12EBA50()`, sets `+8=18`, `+12 = ref of *(v2+212)`, emits via `sub_649FE0(obj, sub_128C890())`.
     - **`"Seize"` → `sub_12FEA00(this)`** (size `0xF4`):
       - `sub_1135B40(541, 0)`;
       - `v3 = ctx[53]` (ref-counted handle): if present `v4 = id`, `v6 = sub_5200C0(v4, off_28BD6EC)` (component getter), `v8 = sub_FB3220(v4, 0)`;
       - if `v6 && v8 && sub_66B7C0(off_2A6E94C)` (global table lookup, returns object id for key `a2=0`; probably platform/feature gate — role UNPROVEN): `v10 = ctx[242]; ctx[237] = v10; sub_10A9420(v10, *(v6+16), *(v8+356));` (see below);
       - emits object `sub_12EBA50()` with **`+8 = 19`**, `+12 = ref ctx[53]`, via `sub_649FE0(obj, sub_128C890())`.
       - `sub_10A9420(this, a2, a3)` (only xref `0x12FEA95`, size `0x126`): `switch(a2)`: cases `2,13` → class `v5=1` thresholds `a3<8→tier0; 8..11→tier1; ≥11→tier2`; `3,14,16` → `v5=2`, `<20→0; 20..25→1; ≥25→2`; `4,12` → `v5=3`, `<29→0; 29..39→1; ≥39→2`; `6,8,9,10,11,15` → `v5=4`, `<48→0; 48..60→1; ≥60→2`; default `v5=0`; calls `sub_1801550(v5, tier, a4)` (writes triple into 25-slot ring buffer `this[3*idx+103..105]`, wraps `%25`), `sub_447E70(dword_2ABEAE4, 1|2, 2, 1)`, and if `byte[this+96]` → `sub_A014A0(this, dword_4DE6B20, 0)`. **This is a stat/difficulty-band recorder + event/UI state fire, not a fleet roster write.**
     - **`"Sink"` → `sub_12F66E0(this)`** (size `0x139`): emits event **20** (`+12 = ref ctx[212]`); then if `ctx[208]` handle valid and `sub_11DDED0(entity)`: looks up NavalManager via `*(mgr+2292)`, computes `sub_11A23A0(mgr, *(float*)(mgr+812)*100.0, &v18, &v17)`, clamps `v18 = min(v18+1, 2)`, builds object `sub_1082810()` with `+12=55`, payload `entity+200`, `+3520=v18`, emits via `sub_128C9B0()`.
     - otherwise: `sub_12D16F0(this, ...)` + `sub_12F68A0(this)`.
- **Summary of outcome events:** `Free`→18, `Seize`→19, `Sink`→20 (+55), `sub_12FEF80`→17, `sub_12EE300`→12 (obj+12/+52), all emitted via `sub_649FE0(obj, sub_128C890()/sub_128C9B0()/sub_128C950())` (16-byte event objects from `sub_12EBA50`, global array `dword_2AC1FBC`). **The add-to-fleet mutation must live in the event-19 listener or in `sub_10A9420`→`sub_A014A0`/`sub_447E70`; neither is located as a fleet write in this pass.**

### 2.3 Selector call chain (wrapper found in undefined band)
- `sub_12EE6C0` (only xref `0x12F512C`) is invoked by `sub_12F5120`:
  - `sub_12F5120` bytes at `0x12F5120`: `55 8B EC 8B 45 0C 8B 08 51 8B 4D 08 E8 8F 95 FF FF 5D C3` = `push ebp; mov ebp,esp; mov eax,[ebp+0Ch]; mov ecx,[eax]; push ecx; mov ecx,[ebp+8]; call sub_12EE6C0; pop ebp; retn`. **Valid function** (call-back/trampoline style used by engine callbacks), even though `lookup_funcs(0x12F5120)` and `lookup_funcs(0x12F512C)` return **"Not a function"** and `xrefs_to(0x12F5120)` = 0 (reached by raw pointer in data/callback table, not a rel32 xref — pointer not scanned).
- `sub_12EE6C0(this, Source)`: if `word[Source+18] != 0`, takes string `*(Source+12)+12`, copies with `sub_407A00`, and if `sub_56A210("Sink")` true calls `sub_12E4060(v4)`; so it mutates/normalizes an option record's text, specifically for `"Sink"`.
- `sub_12F5110` (bytes `55 8B EC 8B 4D 08 5D E9 ...` = thunk `jmp loc_12EE580`) is also an undefined function head (`lookup_funcs` null, no xrefs) — another false negative in the band.

### 2.4 `GcLGroupProcessBoarding` / `ActionShipBoardable` / `NavalManager` / `NavalShip` / other classes

VAs given in the task for "classes" are **class-name strings in `.rdata`, not functions** (verified by `get_bytes`: `0x0270BC68` = ASCII `"GcLGroupProcessBoarding\0"`, `0x0268D8A4` = `"GcLGroupProcessBoardingAbstract\0"`, `0x01E673F4` = `"NavalManager\0"`, `0x02681290` = `"NavalShip\0"`, `0x0268FD20` = `"Schooner\0"`, `0x0268FD50` = `"Frigate\0"`, `0x02691930` etc. are strings). Descriptors were located by LE pointer `find_bytes` to the name VA (match = desc+0x0C) and then read with `get_bytes`:

| class | desc VA | name VA | base id (+0x10) | id (+0x14) | size (+0x18) | factory (+0x30) | proof |
|---|---|---|---|---|---|---|---|
| `GcLGroupProcessBoarding` | `0x02A53E08` | `0x0270BC68` | `0x63CDD027` | `0xB48CC863` | `0x68` | `0x019BED50` | bytes; `xrefs_to(desc)=1 data 0x2A51A84` |
| `GcLGroupProcessBoardingAbstract` | `0x028B5288` | `0x0268D8A4` | `0x63CDD027` | `0xA1E03134` | `0x64` | `0` (none) | bytes; `xrefs_to=1 data 0x28B0AA4` |
| `NavalManager` | `0x028B6B48` | `0x01E673F4` | `0xDD4B9F35` | `0xAC23FDEE` | `0x1BE0` | `0x010A50D0` | bytes; `xrefs_to(desc)=1 data 0x28B168C` |
| `NavalShip` | `0x02890CF8` | `0x02681290` | `0xBB96607D` | `0x878C54BA` | `0x18` | `0x00F8F3F0` | bytes; `xrefs_to(desc)=1 data 0x288D2B8` |
| `NavalBoardingSettings` | `0x02945808` | `0x0294FAA0` | `0x02000001`* | `0x7B19F694` | `0x130000`?* | n/a (name-ptr at `0x294FA0A`? see note) | *the match `0x2945814` is not a standard 0x60-byte descriptor layout (looks like a `0x90`-byte settings/structure block containing 3 name ptrs at +0..+8: `0x0294FA40/60/80`, `0x0294FAA0` and numeric defaults); do not use as class descriptor |
| `NavalBoardingParams` | `0x028FB538` | `0x028FECD8` | same non-descriptor layout (`0x028FE458..` list of name ptrs) | — | — | — | same note |
| `NavalConvoyManager` | `0x028A3B4C` | `0x028A6928` | non-descriptor layout (`0x028A68C8..` ptrs, `0x02000001`, `0xADC89935`) | — | — | — | same note |
| `NavalContractManager` | `0x02A7A078` (prior report; `find_bytes("78 A0 A7 02")`→`0x2A76FD4` is a pointer to it) | `0x02717E80` | `0xC62E24DD` | `0x9D73A3C5` | `0x7C` | `0x01AC5480` | matches `CONTRACT-UI-SEAM.md` §4.3 |
| `NavalContractMenuOperator` | `0x02A403D8` | `0x027073B4` | `0x3A4FAB15` | `0x651C1868` | `0xBC` | `0x01956590` | matches prior report |
| `GcLFleetManager` | `0x029077B0` | `0x026A7804` | `0x7FE3107E` | `0x75E7B423` | `0x60` | `0x012A4F50` | bytes; `xrefs_to(name)=0`; pointer `0x29077BC` |
| `FleetManager` | `0x02A714C0` | `0x027145C8` | `0xEED18A51` | `0x5F90876E` | `0xD90` | `0x01A549B0` | bytes; `xrefs_to(name)=0`; pointer `0x2A714CC` |
| `FleetSaveGameData` | not located as class desc in this pass | `0x026F7F08` | — | — | — | — | `xrefs_to(name)=1 data 0x180138F` inside `sub_1801370` (size `0xF4`); pointer also at `0x2A0C8A4` |

`*` Note: the matches for `NavalBoardingSettings`/`NavalBoardingParams`/`NavalConvoyManager` are **not** 0x60-byte class-info descriptors (fields differ). Treat their task "ci" VAs as unverified/possibly a different class-info table variant; do not claim them as class descriptors from this pass.

- **`NavalManager` string uses (CONFIRMED static):** `xrefs_to(0x01E673F4)` = 2 data: `0x71BD8C` in `sub_71BD70` and `0x7C5B48` in `sub_7C5AB0`. Both do `sub_A1C970("NavalManager")` once (guarded by `dword_2AC292C`/`dword_2AC38E8` bit 0) then `sub_A33F00(nameHandle)` and store the resolved pointer:
  - `sub_71BD70` (size `0x88`): iterates `*(this+40)` array to find entry where `sub_A1F100(v6)` returns true, then **`*(this+2292) = *v3`** (NavalManager pointer). That is why boarding code uses `*(...+2292)` to reach NavalManager.
  - `sub_7C5AB0` (size `0x297`): init/attach routine; copies `a4[546..547]` into `this+1232..1244` and `this+1392..1420`; if `sub_718B20(v9)` sets `byte[this+1357]=1`; alloc/resolves `a1+1296 = sub_42E1F0(v12)`; copies 64 bytes to `*(a1+36)`; reads `a4[509]` handle; etc.
- **`GcLGroupProcessBoarding` (CONFIRMED static bytes/ctor; role UNPROVEN):** factory `0x019BED50` (thunk-less, direct ctor): `sub_9FDDB0(esi)`, writes vtable **`off_270D9DC`** at `0x19BED5E`, sets `+0x60 = +0x64 = &dword_4DD5F8C`, then `jmp sub_19BB5A0` which allocates: 93×4-byte array at `+48` (`+54` = count 93), 4×8-byte array at `+24` (`+30`=4), 4×1-byte array at `+64` (`+70`=4), plus `sub_A016C0(this)`.
  - vtable `0x270D9DC` (29 slots before adjacent strings `"Berserker%2d"`/`"ANIMAL_..."`): `0:0x19B59E0, 1:0x1243A70, 2:0x1426140, 3:0x19A8B50, 4:0x1243A70, 5:0x19A12E0, 6:0x6C7780, 7:0x6DDA60, 8:0x1426100, 9:0x1426100, 10:0x1243A70, 11:0x1243A70, 12:0x6C7780, 13:0x19B8D20, 14:0x1243A70, 15:0x1A65030, 16:0x19A4B50, 17:0x1243A70, 18:0x19A09A0, 19:0x6C7780, 20:0x138E100, 21:0x19A0910, 22:0x1426100, 23:0x1243A70, 24:0x1243A70, 25:0x6C7780, 26:0x19B4C50, 27:0x19B4C60, 28:0x19B4C70, 29:0x9ED490`.
  - slot 13 `0x19B8D20` = deleting dtor (`sub_19B4B60`); slots 26/27 `0x19B4C50/60` call `sub_A014A0(this, dword_4DE4234/0x4DE4238, 0)`; slot 28 `0x19B4C70` checks `word[this+10]` and bit 33 of `off_2A4DC88` in a bitset at `[this+64]`.
  - `xrefs_to(0x270D9DC)` = 4: `sub_19B2660` (`0x19B266C`), `sub_19BB660` (`0x19BB66D`), `0x19BED1F`, `0x19BED5E`. **No link found to the boarding-decision family (`sub_12FEB00`, `sub_130CA30`, `sub_12CA530`, `sub_1070CA0`)**; role in naval boarding UNPROVEN.
- **`ActionShipBoardable` `0x014E4A50` / `0x014E4A90` (CONFIRMED static functions):**
  - `sub_14E4A50` (size `0x32`): `result = (*(vtable+76))(this)`; if result: `r = sub_122BA20(result)`; if r: `*(this+33) = *(byte*)(r+937); return sub_1207960(*(this+32));`
  - `sub_14E4A90` (size `0x29`): same lookup; if both: `return sub_1207960(*(this+33));`
  - xrefs = one data each (`0x26CE318` and `0x26CE31C`, consecutive 4-byte vtable slots in a single table). They are paired action callbacks (store flag from entity field `+937`; restore/evaluate stored flag) — **no link found to fleet/add-to-fleet/decision tokens**.
- **Ship archetype/tier/skill/weapon/size storage:** only `sub_1045CD0(type)` (ship-type→string; references `"Schooner"` `0x0268FD20` at `0x1045D17` and `"Frigate"` `0x0268FD50` at `0x1045CF3`; also data ptrs `0x2970F5C`/`0x2970F64`) and `sub_1045BC0(aiType)` (AI type→string, called by logger) were touched. **Tier/skill/weapon/size fields and captain identity/persistence keys were NOT located.**

---

## 3. Action 3 — captain identity, fleet roster, persistence, pre-removal distinguishability

- **Captain identity / persistence key:** **UNLOCATED**. No captain struct/string/field found. The only identity-like values seen are entity handles/object IDs (`v2[53]`/`ctx[212]`/`ctx[208]`, ref-counted with interlocked `+4`; `sub_11A23A0(entity, ...)`, `sub_409870(entity)` = object id) and `sub_10A9420` input `*(v6+16)` (ship component field, likely archetype/type id passed to threshold switch) and `*(v8+356)` (float, likely value/tonnage). Their exact meanings are UNPROVEN.
- **Fleet roster structure / add API / upgrade / spawn:** **UNLOCATED / UNPROVEN**. `GcLFleetManager` (`0x29077B0`, factory `0x12A4F50`), `FleetManager` (`0x2A714C0`, factory `0x1A549B0`), `FleetSaveGameData` (`0x026F7F08`, used in `sub_1801370`) descriptors/strings exist, but no static call edge from `sub_12FEA00` / `sub_10A9420` / event 19 to any of them was found. `FleetManagerLogic` (`0x02692D38`) and log string `"** FleetManagerLogic:OnFetchPlayerDone: Social: %d, Slots: %d, ..."` (`0x2695A08`) look like the online/companion Fleet metagame client and are excluded along with `FleetProtocol::*` (SP strings `0x259BBCC..0x259BF78`, `rdv::FleetProtocolClient`, `FleetAddBoatReturnValue`).
- **Pre-removal distinguishability of outcomes:** **CONFIRMED static at token/decision level**: the decision token string (`"Free"`/`"Seize"`/`"Sink"`/`"None"`) is read by `sub_12FEB00` from `[this+16]` *before* any ship removal/sink action in the located code, and `sub_130CA30` filters option records using the enable bitmask before selection. The `"Sink"` branch (`sub_12F66E0`) emits event 20 and may emit 55; `"Seize"` emits event 19 and does NOT call the sink/event-55 path in the located code. So the branches are distinguishable in the decision executor. Whether ship entity deletion happens inside event listeners (17/18/19/20/55) is **UNPROVEN**.
- **Persistence across encounters / save-load:** **UNPROVEN**. Only static persistence clue: `FleetSaveGameData` name xref in `sub_1801370` (near `sub_1801550`; not decompiled in this pass). No save-field writer/reader for fleet/captain located.

---

## 4. Action 4 — undefined naval band `0x105xxxx–0x134xxxx`

- Sampled call targets from `sub_10A20E0` and decision family, with `get_bytes` prologue validation (all start `55 8B EC ...`):
  - `0x109B7A0` (`sub_109B7A0`, size `0x2A9`) bytes `55 8B EC 51 0F 57 C0 53 56 57 8B F9`; `0x1051F00` (size `0x139`) `55 8B EC 57 8B F9 ...`; `0x1070CA0` (`sub_1070CA0`, size `0x3D0`); `0x1097D10` (size `0x2CC`) `55 8B EC 83 EC 14 ...`; `0x1051D20` (size `0xBA`) `55 8B EC 57 8B 79 08 ...`; `0x105B5D0` (size `0x24F`) `55 8B EC 83 EC 24 ...`; `0x1051DF0` (size `0x107`) `55 8B EC 53 8B 59 08 ...`.
  - Decision family: `sub_12CA530` (size `0xC0`), `sub_12EE6C0` (size `0xA3`), `sub_12FEB00` (size `0x3AB`), `sub_130CA30` (size `0x54C`), `sub_10A9420` (size `0x126`), `sub_1302B30` (size `0x64`), `sub_130CF80` (size `0xB9`), `sub_12F5120` (undefined), `sub_12FEEB0` (size `0xC3`), `sub_12FEF80` (size `0x11B`).
- **Confirmed false negative of `lookup_funcs`:** `0x12F5120` / `0x12F512C` / `0x12F5110` / `0x1B8E950` → `lookup_funcs` says **"Not a function"** for `0x12F5120`/`0x12F512C`/`0x12F5110` while `disasm`/`get_bytes` show a valid `55 8B EC ... C3` function at `0x12F5120` that calls `sub_12EE6C0`. `0x12F5110` is a valid thunk `55 8B EC 8B 4D 08 5D E9 ...` (`jmp loc_12EE580`). `0x1B8E950` is a valid ctor head (reached by `jmp` from factory `0x01B93B20`). **Never conclude "no function" from `lookup_funcs` in this band.**
- Also `0x12F5100` contains tail bytes `4F 35 FF 5E 5D C3` of a preceding function + `CC` padding; disassembling at an arbitrary `0x12F5100` yields misaligned garbage (`call sub_64A020`), so always check prologue bytes (`55 8B EC`) before trusting disasm at an unaligned VA.

---

## 5. Action 5 — encoding families and "exactly one writer" enumeration

Before any "exactly one writer / single authority" claim on fleet/captain/state fields, enumerate all these families observed in this seam:

1. **Decision token strings (ASCII, NUL-terminated, compared by `strcmp`/`sub_56A210`):** `"Free"` `0x026AC304`, `"Seize"` `0x026AC30C`, `"Sink"` `0x026AC314`, `"None"` `0x0268FC84`, `"INVALID"` `0x0269196C`. Writers/consumers: `sub_12B3360..A0` getters, `sub_1070CA0` telemetry comparisons, `sub_1B8E9F0` fill, `sub_1B89900` callback, `sub_12CA530` map, `sub_12EE6C0` text rewrite, `sub_12FEB00` branch, `sub_130CA30` filter. Encoding = 1-byte ASCII (not UTF-16); note the same tokens are also embedded in `sub_1B8E9F0`/`sub_12CA530` as immediate strings (not IDs).
2. **Option-enable bitmask (u32):** `*(ctx[55]+316)` bits `1=Free, 2=Seize, 4=Sink`; helper `sub_12CA530` returns `1/2/4/8/9`; `ctx+639` supplies bit 8. Any "exactly one writer" claim on Seize-enable must account for `*(ctx[55]+316)` and `ctx+643` byte, plus `*(dword_4DE6D48+2116)+928` and `sub_5D0A50(1)` (Seize gate); and `byte[ctx+641/642]` for Sink/Free.
3. **Direct flag bytes on the boarding context:** `+635` (`0x27B` skip-decision), `+638`, `+641`, `+642`, `+643`, `+645`, `+952`, `+996`; fields `ctx[53]`, `ctx[55]`, `ctx[168]`, `ctx[169]`, `ctx[208]`, `ctx[212]`, `ctx[220]`, `ctx[237]`, `ctx[242]`, `ctx[338]` (u16 count).
4. **Ref-counted handles/pointers:** interlocked refcount at `+4`, flags at `+8` (low 24 bits checked), pointer in low 32 bits `(off>>31)&ptr` pattern; entity handles/object IDs at `ctx[53]/ctx[208]/ctx[212]`. Ownership/refcount = writer-sensitive.
5. **Direct field writes on NavalManager:** `+0x7072` byte (`sub_12FEB00`, set to 1 for any decision when `ctx+220` present); `+2292` (set by `sub_71BD70` name lookup); `+812` float read by Sink branch (`*100`); `+0x1BE0` object size. `dword_4DECBE0+356` written by Free branch (`sub_1276F20`); `dword_4DECBE0+572/928` read. `NavalManager` string resolution is memoized via `dword_2AC292C & 1` / `dword_2AC38E8 & 1` (lazy-init flags — another writer).
6. **Event IDs (u32 at event object `+8`):** 12, 17, 18, 19, 20, 55 emitted through `sub_649FE0` with `sub_128C890()/sub_128C9B0()/sub_128C950()`; global dynamic array `dword_2AC1FBC`/`word_2AC1FC2`/`unk_2AC1FCC` (grow policy `>=0x18 ? 1.33x : +4`). Event objects 16 bytes (`sub_418A80(16,4)`), ctor `sub_146B160`.
7. **Item/dictionary/serialized IDs:** serialized option id `159662430` (`0x0984D2CE`) in operator slot-2 deser; class-info CRC32 ids (e.g., `0x4D4901F1`, `0x1B0F8EC9`) in 0x60-byte descriptors; `sub_A38120(descriptor_slot, ...)` factory allocation.
8. **Option-record strings:** 72-byte records from `sub_FB21B0`, name at `+12`, count at `+30`; `sub_154F8B0` enumeration buffer (u32 pointer + count in high word of `v44`/`v32`).
9. **Event/handler registration tables:** `sub_9CBA90("NAVAL_*", handlerObj)` telemetry registration; vtable tables `0x2721B90`, `0x2720348`, `0x270D9DC`; data tables `off_2A89220`/`off_2A89248`, `0x2A8916C..0x2A8917C` stream type ids.

No state field in this seam has a proven single writer yet. Any future claim must cover these nine families, not just one.

### 5.1 MP binary absence check (`AC4BFMP.exe.i64`, session `0ca9abcf`)
- **METHOD:** `ida.entity_query(kind="strings", regex="BoardingDecision|Board Add|NavalManager|Seize|FleetProtocol", count=20)` against MP IDB string cache (prior P0 report: 80,077 strings).
- **COVERED:** MP IDB string cache only (not MP `.forge` localization, not raw MP byte scan, not MP class-info table).
- **NAMES:** `BoardingDecision`, `Board Add`, `NavalManager`, `Seize`, `FleetProtocol` (case-sensitive regex).
- **RESULT:** `data: []`, `total: 0`, `error: null`. **LEAD ONLY** (string-cache absence only). SP-only scope remains: do not claim MP absence for class IDs/gameplay without a class-info/byte scan.

---

## 6. Call graph (as far as proven)

```
telemetry init sub_10A20E0
  └─ registers "NAVAL_SINK" -> sub_1070CA0 (logs decision tokens/labels; NOT the menu)
        tokens "Free"/"Seize"/"Sink"/"None" (0x26AC304/C14/0x268FC84)

boarding decision context (ctx = *(this+3), object whose class ctor NOT located in this pass)
  ├─ option list build/filter: sub_130CF80 -> sub_130CA30 (72-byte option records, names at +12)
  │      bitmask v51 = *(ctx[55]+316): bit1 Free, bit2 Seize (gate *(dword_4DE6D48+2116)+928,
  │      sub_5D0A50(1)), bit4 Sink; flags ctx+641/642/643; calls sub_154F8B0/sub_FB21B0
  ├─ step/next: sub_1302B30 (table entry 0x26ABEAC)
  │      ├─ byte[v5+0x14] -> sub_12FEF80 -> event 17
  │      ├─ byte[v5+0x15] && byte[ctx+635] -> skip-decision path (sub_12EE300(1) event 12, ctx+952=1, ...)
  │      └─ byte[v5+0x15] && !byte[ctx+635] -> sub_12FEB00
  │              (sets NavalManager+0x7072 = 1; reads decision token [this+16])
  │              ├─ "Free"  -> sub_12F6820 -> sub_1276F20(dword_4DECBE0+356), event 18
  │              ├─ "Seize" -> sub_12FEA00 -> sub_5200C0(id, off_28BD6EC), sub_FB3220(id,0),
  │              │             sub_66B7C0(off_2A6E94C), sub_10A9420(ctx[242], *(v6+16), *(v8+356)),
  │              │             event 19 (ref ctx[53])
  │              └─ "Sink"  -> sub_12F66E0 -> event 20 (ref ctx[212]);
  │                            optionally NavalManager[+2292]+812*100 -> sub_11A23A0 -> event 55
  └─ selection-text callback: sub_12F5120 (wrapper, UNPROVEN band) -> sub_12EE6C0 (rewrites "Sink" record)
         X  MISSING EDGE: who writes ctx+16 / *(this+16) decision token before sub_12FEB00 (presumed menu selection)
         X  MISSING EDGE: listener/dispatcher for event 19 -> fleet add
         X  MISSING EDGE: FleetManager / GcLFleetManager / FleetSaveGameData use by event 19 or sub_10A9420

BoardingDecisionMenuOperator (desc 0x2A903A0, vtable 0x2721B90)
  ├─ slot 5  sub_1B6F050 -> descriptor off_2A89220
  ├─ slot 2/3 sub_1B71D30 / sub_1B71DC0 (stream 4 text fields + id; clone via sub_A38120(off_2A89220,...))
  ├─ slot 15 sub_1B9AF60 (condition)  slot 16 sub_1B8E9F0 (fill by +0xE0 decision token:
  │      INVALID->type1, Free->+0x54, Seize->+0x78, Sink->+0x9C, other->type3)
  └─ +0xD8 sub_1B89900 (text callback; returns *(*a2+12)+12 if word[a2+18] else "Sink")
BoardingDecisionMenuOperatorData (desc 0x2A90400, vtable 0x2720348)
  ├─ fields +0x50 (default 1), +0x6C, +0x6E; slots 25/26/27 sub_1B8EB50/sub_1B93B30/sub_1B93C00
  └─ builder sub_1B71EA0 -> sub_A38120(off_2A89248,...)
  X  no proven link from this operator class to option list, menu selection, or fleet write

GcLGroupProcessBoarding (desc 0x2A53E08, vtable 0x270D9DC, size 0x68)
  └─ ctor 0x19BED50 -> sub_19BB5A0 (93/4/4 arrays); slots 26/27/28 callbacks; NO link to decision family found

ActionShipBoardable 0x014E4A50 / 0x014E4A90 (vtable slots 0x26CE318 / 0x26CE31C)
  └─ paired action callbacks reading entity +937 flag; NO link to decision/fleet found

Fleet classes (descriptors only; no link to Seize path):
  GcLFleetManager 0x29077B0 (factory 0x012A4F50)
  FleetManager    0x2A714C0 (factory 0x01A549B0, size 0xD90)
  FleetSaveGameData name 0x026F7F08 -> sub_1801370 (xref); (sub_1801550 ring-buffer writer called from Seize path)
  FleetManagerLogic / FleetProtocol::* / rdv::FleetProtocolClient -> online/companion, EXCLUDED
```

---

## 7. Ranked risks

1. **Seize outcome is not a proven fleet write (highest).** `sub_12FEA00` only resolves the ship, calls `sub_10A9420` (stat ring-buffer + `sub_A014A0` event/UI state) and emits event 19. If event 19 is UI/telemetry only, add-to-fleet is handled in an unlocated listener or in the online/companion fleet metagame; building Nemesis growth on this edge without proof risks wrong option semantics and corrupting fleet/save state.
2. **Fleet roster/captain/persistence layer completely unexamined.** `FleetManager` (0xD90 bytes, factory `0x1A549B0`), `GcLFleetManager` (factory `0x12A4F50`), `FleetSaveGameData` (`sub_1801370`) were only identified. No add/upgrade/spawn API, no captain identity key, no save serialization proof. Any direct field write would be a multi-writer hazard.
3. **Label/token ambiguity.** Telemetry maps `"Sink"` → `"Board Repair"`, not sinking. `"Seize"` ↔ `"Board Add To Fleet"` is a log label only; UI binding to localization ids (`0x00080186` `add to my fleet`, `0x0006FCB5` `send to Kenway's fleet`) has no code reference and remains unproven (consistent with `HASH-LOCALIZATION-RESOLUTION.md`). Do not build UI/feature assumptions on `sub_1070CA0`.
4. **False negatives in the undefined band.** `sub_12F5120`/`sub_12F5110`/`0x1B8E950` are valid code that `lookup_funcs` calls "Not a function" and `xrefs_to` returns 0 (pointer-only callbacks). The event-19 listener or a fleet writer could be in the same band and missed by name/function/xref scans. Any absence claim in `0x1050000–0x1340000` must use prologue+byte scans + pointer scans (METHOD/COVERED/NAMES).
5. **Multiple writers/gates on enable state.** Seize is gated by `*(ctx[55]+316)&2`, `!byte[ctx+643]`, `*(dword_4DE6D48+2116)+928`, `sub_5D0A50(1)==0`; NavalManager `+0x7072` written by every decision; `+2292` lazy-resolved; `dword_4DECBE0+356` written by Free. "Exactly one writer" is unproven for every field in this seam (nine encoding families in §5).
6. **Online/companion Fleet classes adjacent.** `FleetManagerLogic` (`0x2692D38`, social/slots/boats log string), `FleetProtocol::*` strings, `rdv::FleetProtocolClient`, `FleetAddBoatReturnValue` must stay excluded from any mutation; if event 19 routes to the online metagame, offline SP fleet add would be BLOCKED. SP-only scope; MP string-cache check is 0/0 for the five queried names only.
7. **Ship/captain archetype fields unmapped.** Only `sub_1045CD0`/`sub_1045BC0` (type→name) and threshold switch inputs `*(v6+16)` / `*(v8+356)` are seen; ship tier/skill/weapon/size storage is unlocated, so "bigger fleet/skills/weapons" growth cannot be designed or verified statically yet.

---

## 8. Exact missing proofs (to unblock)

1. **Event-19 dispatcher/listener:** identify the event class returned by `sub_128C890()` and the listener registered for event type 19 (and 17/18/20/55). Trace from `sub_649FE0`/`sub_128C890` to dispatch; prove whether the handler writes a fleet roster or only fires UI/telemetry.
2. **`sub_10A9420` / `sub_A014A0` role:** decompile `sub_A014A0` (and `sub_447E70`, `dword_4DE6B20`, `dword_2ABEAE4`, `dword_4DEE314/284/2EC`) and map boarding context fields `ctx[53]/[55]/[208]/[212]/[220]/[237]/[242]` and `(*ctx)[+196]`/`+0x1D0` (`*(v2+242)`) to determine whether `sub_10A9420` is a stat/difficulty recorder or a fleet/crew action.
3. **Selection write of `*(this+16)` token:** locate the menu-selection handler that writes the chosen option's `+12` string into the decision context `+16` before `sub_12FEB00`; confirm `"Seize"` record origin from `sub_154F8B0`/`sub_FB21B0` option list and its UI/localization binding (ids `0x00080186`, `0x0006FCB5`).
4. **Fleet classes:** decompile `GcLFleetManager` factory `0x012A4F50` / `FleetManager` factory `0x01A549B0` ctor+vtable, `sub_1801370` (`FleetSaveGameData`), and locate roster add/remove/upgrade/spawn methods; check for xrefs from event-19 handler and from save/load code. Identify captain identity key and per-ship tier/skill/weapon/size fields.
5. **`GcLGroupProcessBoarding` role:** inspect vtable slots `0x19B59E0`, `0x19A8B50`, `0x19A12E0`, `0x19B4C50/60/70`, `0x19A09A0/0x19A0910` and class registration `off_2A51A0`/`off_2A4DC88` to decide whether this is the boarding group process (unrelated to fleet) or a hidden link.
6. **MP scope (if needed):** repeat absence with LE pointer/class-info scan and raw byte scan in `AC4BFMP.exe` plus MP localization; this pass only checked the MP string cache.
7. **Capstone:** write `HostAnchorProof` only after (1)–(4) establish a callable/fleet-mutation anchor; until then native naval Nemesis growth stays LEAD ONLY and `N-NAV-1` stays unscheduled.

---

## 9. Next static actions (ranked, minimal)

1. Xrefs/decompile event classes: `sub_128C890`, `sub_128C9B0`, `sub_128C950`, `sub_649FE0`, `sub_128C890`; find event type 19 dispatch/listener and inspect its writes.
2. Decompile `sub_A014A0`, `sub_447E70`, `sub_1801370`, `sub_1801550`; map boarding-context fields (`ctx+53/+55/+208/+212/+220/+237/+242`, `+641/642/643/635/638/952`).
3. Decompile `FleetManager` factory `0x01A549B0`, `GcLFleetManager` factory `0x012A4F50`, and search their vtables for add/upgrade/spawn; check `sub_1801370` (FleetSaveGameData) callers.
4. Locate writer of `ctx+16` decision token and the 72-byte option-record producers (callers of `sub_FB21B0`/`sub_154F8B0`); trace `"Seize"` option record to localization id.
5. Resolve `sub_66B7C0`/`off_2A6E94C` and `sub_5D0A50(1)` gate semantics (platform/online vs SP state).
6. Map `GcLGroupProcessBoarding` slots and `ActionShipBoardable` vtable table `0x26CE318` to confirm irrelevant/naval role.
7. If any absence claim is needed in `0x1050000–0x1340000`, use prologue/byte scan + pointer scan (not `lookup_funcs`), per §4/§7.4.

---

## 10. Verified addresses quick table

| VA / range | what | proof |
|---|---|---|
| `0x02A903A0` | `BoardingDecisionMenuOperator` class-info desc | `get_bytes`; name `0x0271FFC4`; id `0x4D4901F1`; size `0xE4`; factory `0x01B93B20` |
| `0x02A90400` | `BoardingDecisionMenuOperatorData` desc | `get_bytes`; name `0x0271FFA0`; id `0x1B0F8EC9`; size `0x58`; factory `0x01B71E50` |
| `0x2721B90` / `0x2720348` | operator / data vtables (36 slots each) | `get_bytes` dwords; ctor writes at `0x1B8E95D` / `0x1B71E5E` |
| `0x1B8E950` | operator ctor (factory target; IDA "Not a function") | `disasm` valid prologue; vtable write; `+0xE0="INVALID"` |
| `0x1B8E9F0` | operator slot 16 fill (token→text slot map) | `decompile`; `xrefs_to` vtable `0x2721B90` slot 16 |
| `0x1B8EB50` / `0x1B93B30` / `0x1B93C00` | Data slots 25/26/27 condition/exec | `decompile`; uses `[a4+0x50]`, `[+0x6E]`, `[+0x6E]`, `dword_4DEEDDC` |
| `0x026AC304/0C/14`, `0x0268FC84`, `0x0269196C` | `"Free"`, `"Seize"`, `"Sink"`, `"None"`, `"INVALID"` | `get_bytes` at getters `0x12B3360..A0`; `xrefs_to` |
| `0x02691930` | `"Board Add To Fleet"` | `get_string`; 1 xref `sub_1070CA0@0x1070EAB` |
| `0x1070CA0` | `NAVAL_SINK` telemetry logger | `xrefs_to` only `sub_10A20E0@0x10A2247`; registration strings `NAVAL_*` |
| `0x12CA530` | token→bitmask (`Free`1/`Seize`2/`Sink`4/flag 8/default 9) | `decompile`; called by `sub_12EE300@0x12EE3EA` |
| `0x130CA30` | option list filter/enabler | `decompile`; called by `sub_130CF80@0x130CFD4` |
| `0x12FEB00` | boarding decision outcome executor | `decompile`; called by `sub_1302B30@0x1302B8B` |
| `0x12F6820` / `0x12FEA00` / `0x12F66E0` | `Free` / `Seize` / `Sink` outcome handlers | `decompile`; token branches at `0x12FEE0A/4A/82` |
| `0x10A9420` | Seize-path tier/stat recorder + `sub_A014A0` fire | `decompile`; only xref `0x12FEA95`; thresholds 8/11,20/25,29/39,48/60; ring 25 triples via `sub_1801550` |
| `0x12F5120` / `0x12F5110` | undefined-band wrapper calling `sub_12EE6C0` / thunk | `get_bytes`/`disasm` valid prologue; `lookup_funcs` "Not a function" |
| `0x12EBA50` | event object allocator (16 bytes, global `dword_2AC1FBC`) | `decompile`; event ids set at `+8` in handlers (17/18/19/20/55) |
| `0x014E4A50` / `0x014E4A90` | `ActionShipBoardable` paired callbacks | `decompile`; data xrefs `0x26CE318` / `0x26CE31C` |
| `0x02A53E08` / `0x270D9DC` | `GcLGroupProcessBoarding` desc/vtable (size `0x68`) | `get_bytes`; factory `0x019BED50`; 29 slots |
| `0x028B6B48` | `NavalManager` desc (size `0x1BE0`, factory `0x010A50D0`) | `get_bytes`; string refs `sub_71BD70`/`sub_7C5AB0` → `sub_A1C970("NavalManager")` → `+2292` |
| `0x02890CF8` | `NavalShip` desc (size `0x18`, factory `0x00F8F3F0`) | `get_bytes` |
| `0x029077B0` / `0x02A714C0` | `GcLFleetManager` / `FleetManager` descs | `get_bytes`; factories `0x012A4F50` / `0x01A549B0` |
| `0x026F7F08` | `FleetSaveGameData` string | `xrefs_to` = 1 data `0x180138F` in `sub_1801370` |
| `0x259BBCC..0x259BF78` | `FleetProtocol::*` strings | `entity_query` strings; excluded (online) |
