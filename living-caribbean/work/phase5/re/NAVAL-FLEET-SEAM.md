# NAVAL-FLEET-SEAM — follow-up static proof of the fleet/captain growth link (NATIVE-P2B-NAVAL-FLEET)

Task: NATIVE-P2B-NAVAL-FLEET (worker, 2026-12-21), follow-up to `NAVAL-SEAM.md` §9. STATIC ONLY: no game launch, no screen input, no source/build/frozen-doc edits, no IDB save/mutation, no `define_func`. Tools used read-only: `idb_open`, `idb_list`, `xrefs_to`, `get_bytes`, `get_int`, `get_string`, `disasm`, `decompile`, `lookup_funcs`, `find_bytes`, `entity_query`. All calls returned non-empty data unless a 0-hit is stated as such.

Sessions: SP IDB `D:\AC4-RE\ida\AC4BFSP.exe.i64` session `lbgroup` (first calls; worker was closed by an external event mid-run), then reopened as **`navalfleet2`** (all later SP calls). MP IDB `D:\AC4-RE\ida\AC4BFMP.exe.i64` session **`navalfleet_mp`**. No `idb_save`/`patch`/`define_code`/`undefine`.

---

## 0. Bottom line / verdict

- **CONFIRMED static — the Seize path writes a persisted fleet-boat record.** `sub_12FEB00` (`Seize` branch) → `sub_12FEA00` → when the boarded ship entity resolves (`sub_5200C0(id, off_28BD6EC)` → component, `sub_FB3220(id,0)` → object, and `sub_66B7C0(sub_1A1D040()) != 0`) it takes `v10 = ctx[242]` and calls
  **`sub_10A9420(v10, *(v6+16), *(v8+356))`** (`0x12FEA95`). `sub_10A9420` (`0x010A9420`, only xref `0x12FEA95`) maps `a2` to a **boat class 1..4** (`switch` cases 2/13; 3/14/16; 4/12; 6/8/9/10/11/15), maps float `a3` against thresholds **8/11, 20/25, 29/39, 48/60** to a **tier 0/1/2**, and calls **`sub_1801550(v5, v6, a4)`** (`0x01801550`) writing one 12-byte triple into a **25-slot ring buffer**:
  `*(this + 3*idx + 103) = class`, `*(this + 3*idx + 104) = tier`, `*(this + 3*idx + 105) = arg`; `*(this+101)` = count (capped 25), `*(this+102) = (idx+1) % 25` — i.e. byte offsets **+404 count, +408 write index, +412 + 12*idx entries**.
  Then `sub_10A9420` calls `sub_447E70(dword_2ABEAE4, 1or2, 2, 1)` (engine-wide telemetry helper) and, if `byte[this+96]`, `sub_A014A0(this, dword_4DE6B20, 0)` (generic 16-byte UI/entity message, see §2).
- **CONFIRMED static — the same 25×12 record layout is the save-game class `FleetSaveGameData`.** Save deserializer `sub_1801370` (`0x01801370`, xref slot `0x26F94FC` beside `sub_180F0A0`/`sub_180F190` at `0x26F9500/504`) registers the save chunk by name **`"FleetSaveGameData"`** (`0x026F7F08`, `0x1801396`, class/section id `1590454877`) and reads exactly: 100 dwords at `this+4`, `this+404`, `this+408` (`sub_A51380`), and **25 × 12 bytes at `this+412`** (`sub_A53840(off_2A0A3A8[0], v6, off_2A0A43C)`). This matches `sub_1801550`'s layout field-for-field.
- **CONFIRMED static — online-fleet boat creation uses the exact same writer.** `sub_1050F20` (`0x01050F20`, log string **`"** FleetOnlineCreateBoatOperation::OnFailure: FATAL FAILURE"`** `0x02690D7F` / `"FleetOnlineCreateBoat..."`): `eax = sub_66B7C0(sub_1A1D040())`; `lea ecx,[eax+3F0h]`; packed `*(this+0x20)` → `class = >>4`, `tier = &0xF`; `*(this+0x1C)` → 3rd arg; calls **`sub_1801550`** (`0x1050F6E`). So the fleet boat store is `sub_66B7C0(off_2A6E94C) + 0x3F0` and `sub_1801550` is the common "add/record boat" ring writer for both the boarding `Seize` outcome and the online fleet boat-creation operation. (Whether `ctx[242]` equals that global `+0x3F0` pointer is the remaining one-link gap — see §3.)
- **NOT PROVEN:** captain identity/persistence key; per-boat skill/weapon fields (only class+tier+one dword are recorded); ship entity removal semantics; growth/Nemesis "captain returns with bigger fleet" state; `ctx[242]` assignment site; writer of the decision token `ctx+16`; whether game UI ever displays these fleet entries without the online metagame.
- **Verdict for native naval Nemesis growth:** **PARTIALLY CLOSED.** The `Seize` outcome is now statically tied to a **persisted fleet roster append (class 1..4 / tier 0..2 record in `FleetSaveGameData` 25×12 table)** through `sub_10A9420` → `sub_1801550` → save class `FleetSaveGameData`. "Captain identity + bigger fleet/skills/weapons" as a per-captain growth model remains **UNPROVEN / BLOCKED**; there is no captain object or skill/weapon storage in the located code. `N-NAV-1` still needs: proof that `ctx[242]` is the fleet save object, the `ctx+16` selection writer, and entity-removal/attribution ordering.

---

## 1. Target 1 — Event-19 dispatcher (`sub_128C890` family, `sub_649FE0`/`sub_4545A0`, `sub_796370`/`sub_796470`)

### 1.1 What the events are (CONFIRMED static)
- `sub_128C890` / `sub_128C9B0` / `sub_128C950` are three generic **event target/listener-group objects** (lazy singletons `dword_4DED344` / `dword_4DED350` / `dword_4DED34C`; each allocated as 32-slot pool `sub_A085B0(0x20,4)` + `sub_4061F0(32,4)`, wrapped by `sub_6687F0`). They are **not** event-type-specific.
- Event object created in `sub_12EBA50()` (`0x012EBA50`: 16-byte alloc `sub_418A80(16,4)` → `sub_146B160`): ctor `0x0146B160` = `sub_650DF0(this); *this=&off_26C5A5C; *(this+8)=0; *(this+12)=&dword_4DD5F8C`. `sub_12FEA00` then sets `+8 = 19`, `+12 = ref-counted entity handle` (`ctx[53]`) and calls `sub_649FE0(event, sub_128C890())`.
- Event vtable `0x26C5A5C` (24 slots: `0:0x146B180, 2:0x146B110, 3:0x146B1D0, 5:0x1468770, ...`). Slot 5 `sub_1468770` returns `off_296F8F4` (= descriptor pointer `0x0297A920`). Descriptor `0x0297A920`: name `0x026C5644` = **`"BoardingConditionEvent"`**, base id `0xFA6F25A3`, **class id `0x12BF2CEA`**, size `0x10`, factory `0x01479BC0` (ctor writes vtable `0x26C5A5C`). Slot 2 (`sub_146B110`) deserializes `+8` = condition id, `+12` = serialized ref (id `159662430`).
- Class-id getter `sub_146AC00` (`0x0146AC00`, bytes `B8 EA 2C BF 12 C3` = `mov eax, 12BF2CEAh; retn`); neighbour `sub_146AC10` returns `0x6D16144D`.
- `sub_649FE0` (thunk, `0x649FE0`) does `mov ecx, dword_2ABEAC4` (global pending list) → `sub_4545A0(event, targetListObject)`. `sub_4545A0` (`0x4545A0`): locks critsec `this+8`, pops a 12-byte entry from pool `dword_2ABEAC0` via `sub_4526A0` (`{vtable=&off_1E418D4, +4=event, +8=ref(targetList)}` via `sub_434DF0`), appends it to the pending list, unlocks.
- Drain: `sub_64D890` (`0x64D890`, global lock `dword_2AC1FA0`, callers 20+ including UI/tick functions) → `sub_454640(event, targetListObj)`: iterates `targetList+8` ref array (count `word[targetList+14]`), dereferences each, and calls `sub_796470(listenerMapObj, event, 1)`.
- `sub_796470(listenerMap, event, ...)`: `v4 = *(event vtable+20)` (= `sub_1468770`) → `v5 = descriptor 0x0297A920` → `v6 = v5[5]` = **`0x12BF2CEA`** = event class id; binary-searches the listener map at `this+8` (entries `{key, list}`, chain ends at base id `0xFA6F25A3`), then invokes each listener's `vtable+4(listener, event)`.
- `sub_796370(regStruct)` (`0x796370`): registers a 12-byte listener struct `{vtable, owner, callback}` into the global listener registry (map `unk_2AC36B0`, key obtained via the listener vtable's slot 0, `sub_792BB0` inserts a 24-byte chain node).

### 1.2 Consumers of `BoardingConditionEvent` (CONFIRMED static for located family)
- All references to the event class-id getter `sub_146AC00` (`xrefs_to(0x146AC00)` = 2 data): vtable slots `0x26C77C8` and `0x26C80E4`. References to vtable `0x26C77C8`: `sub_146B0E0` (ctor sets `this+48 = &off_26C77C8`), `sub_1479B30` (dtor), `sub_147FFD0` (dtor). References to `0x26C80E4`: `sub_1481670` (`0x1481688`) and `0x148B54E` (in `sub_148B...` object).
- `sub_1481670(this)` (`0x01481670`, only caller `sub_1C86560`): `sub_5D09E0(this); *this=&off_26C77F0; *(this+44)=21; *(this+48)=&off_26C80E4; *(this+52)=this; *(this+56)=sub_1479B70; sub_796370(this+48);`. This registers a **condition waiter**:
  - callback **`sub_1479B70(owner, event)`** (`0x01479B70`): `result = (*(owner vtable+92))(owner)`; accepts when `result==0` or handle matches; then `if (*(event+8) == *(owner+44)) *(owner+16)=1;`
  - i.e., the listener **only compares the condition id at event+8 and sets a byte flag** at owner+16. **No fleet/captain write.**
- `sub_1468760(this)` = `return *(this+11) != 21` (dword index 11 = byte +44): this is the condition-id predicate helper of the waiter.
- `sub_1C86560(this, a2, a3)` (only caller `sub_1CB0030` @ `0x1CB0131`, size `0x205`): constructs local 60-byte waiter with `sub_1481670`, sets `v8=a3`, `v7[5]=&v8`, `v7[11]=*(this+27)` (overrides the default 21 condition id), calls `sub_1468760(v7)`, then `sub_5D0A50(1)` and tears down with `sub_146B0E0(v7)`. This is a **boarding-condition predicate check** (wait for/fire condition id = `a3` on entity `a2`, return `sub_5D0A50(1)`), not a fleet operation.
- Also note `sub_135F7A`? no: earlier byte-pattern hit for `cmp [reg+8], 19` was `sub_1265F40` (`0x1265F40`, `if (*(v8+8)==19)` where `v8` is a world/entity object via `sub_10DA970`, **not** a `BoardingConditionEvent`).
- **Conclusion (Target 1):** Boarding decision events 17/18/19/20/55 are **`BoardingConditionEvent` notifications consumed by boarding-condition waiters** (like `sub_1C86560` → `sub_1479B70`), whose only observed state effect is `byte[waiter+16]=1`. **No listener found that reaches a fleet/captain structure.** Residual caveat: a listener registered for a base-class/default key or a listener map reached by a different registration wrapper not using `sub_146AC00` was not exhaustively enumerated (next action §8.1).

---

## 2. Target 2 — `sub_A014A0` / `sub_10A9420` role and persistence link

- **`sub_A014A0(this, eventWord, a3)`** (`0x00A014A0`): builds a 16-byte message `{dword0=0, dword1=-1, dword2=-1, word4=a2 (event id), word6 = (flags & 0xFFF8)}` and calls `sub_A00FD0(msg, this, a3)`. It is the engine's generic **UI/entity "fire message by 16-bit event id"** helper (30+ callers across UI/gameplay; `dword_4DE6B20` has 5 xrefs: `sub_10A93C0`, `sub_10A9420`, `sub_10B3850` ×2, `sub_10E11F0`). It does not write persistence.
- **`sub_447E70(dword_2ABEAE4, 1|2, 2, 1)`**: generic telemetry/stat helper (`dword_2ABEAE4` has 25+ xrefs across unrelated systems).
- **`sub_10A9420(this, a2, a3)`** (only xref `0x12FEA95` in `sub_12FEA00`): **not** a mere stat recorder:
  - class mapping from `a2` (`= *(component+16)` of grabbed component `sub_5200C0(id, off_28BD6EC)`):
    - cases `2, 13` → class 1; thresholds `a3 < 8.0 → 0`, `8.0..11.0 → 1`, `≥ 11.0 → 2`
    - cases `3, 14, 16` → class 2; `<20 → 0`, `20..25 → 1`, `≥25 → 2`
    - cases `4, 12` → class 3; `<29 → 0`, `29..39 → 1`, `≥39 → 2`
    - cases `6, 8, 9, 10, 11, 15` → class 4; `<48 → 0`, `48..60 → 1`, `≥60 → 2`
    - default → 0;
    (`a3 = *(object+356)` float from `sub_FB3220(id,0)`)
  - calls `sub_1801550(class, tier, a4)` (`0x01801550`, `__thiscall` on `this`): writes 12-byte triple into **25-slot ring buffer at +412**, count at +404 (capped 25), ring index at +408 (`% 0x19`);
  - `sub_447E70(dword_2ABEAE4, 1/2, 2, 1)`; if `byte[this+96]` → `sub_A014A0(this, dword_4DE6B20, 0)`, else only the telemetry call.
- **Direct twin `sub_10A93C0(this, a2, a3, a4)`** (`0x010A93C0`, only caller `0x14A1EEF` in undefined function): identical body — `sub_1801550(a2,a3,a4)` on `this`, then the same `byte[this+96]` branch and `sub_A014A0(this, dword_4DE6B20, 0)`. This confirms the 3 arguments are (class, tier, flags-dword) and the object is a fleet boat recorder.
- **Persistence proof — `sub_1801370(this, archive)` (`0x01801370`, xref slot `0x26F94FC`):**
  - `*(archive+48)=this`; `if (!byte[*(archive+8)+6]) sub_A51370("FleetSaveGameData", 0, 1590454877, this);` (string at `0x026F7F08`; proven unique in SP image bytes by `find_bytes`).
  - reads 100 dwords into `this+4` via `sub_A51380(v5, off_2A0A430[0])` (`0x2A0A430`);
  - reads `this+404` and `this+408` via `sub_A51380(..., off_2A0A434[0] / off_2A0A438[0])`;
  - loops **25** times reading 12-byte records into `this+412..` via `sub_A53840(off_2A0A3A8[0], v6, off_2A0A43C)`.
  - `sub_180F0A0` / `sub_180F190` (adjacent save slots `0x26F94FC/500/504`) also reference `off_2A0A3A8`, i.e. the same 12-byte fleet-boat record table (serializer side, not decompiled further).
  - **Field layout (CONFIRMED static):** `FleetSaveGameData` (runtime/save object): `+4..+403` 100 dwords serialized; **`+404` boat count (max 25)**; **`+408` ring write index (%25)**; **`+412 + 12*i` for i=0..24**: `{+0 class (1..4; 0 = empty/invalid), +4 tier (0..2), +8 arg}`; `+96` byte flag used by the recorder/UI-message branch.
- **Link to the fleet system (CONFIRMED static):** `sub_1050F20` (`"** FleetOnlineCreateBoatOperation::OnFailure: FATAL FAILURE"`, string `0x02690D7F` unique via `find_bytes`) at `0x1050F57..0x1050F6E`: `eax = sub_66B7C0(sub_1A1D040()); ecx = eax + 0x3F0; class = packed>>4; tier = packed&0xF; push *(this+0x1C); push tier; push class; call sub_1801550`. So **`sub_1801550` operates on the FleetSaveGameData sub-object at `fleetGlobal + 0x3F0`** and is the common boat-append path for both online boat creation and the boarding `Seize` outcome.
- **Remaining gap:** the Seize branch passes `v10 = ctx[242]` (byte +968) as `this` to `sub_10A9420`. The layout match and shared helpers make it very likely `ctx[242] == sub_66B7C0(off_2A6E94C)+0x3F0`, but the assignment `*(ctx+968)` was not located in this pass. **Do not claim identity without that write-site proof** (next action §8.2).

---

## 3. Target 3 — writer of decision token `ctx+16`; option list origin; UI/localization

### 3.1 Writer of `*(this+16)` (decision token) — BLOCKED / not located
- `sub_12FEB00` reads `v29 = *(const char**)(v1+16)` (`0x12FEDF1`) and only compares it to `"Free"` / `"Seize"` and (via `sub_56A210`) `"Sink"`; the writer of `[ctx+16]` is not in the located code (`sub_12FEB00` itself never writes +16).
- `xrefs_to` on the decision literals `0x26AC304`/`0C`/`14` (enumerated in `NAVAL-SEAM.md` §1.3) give only the getter/consumer functions; no writer copies those immediates into a context object. The token must come from a generic option-record pointer copy (see 3.2), which is why no literal xref exposes it.
- **Encoding families to enumerate before any single-writer claim on `ctx+16` (or the token):**
  1. direct 4-byte pointer store from an option record's name (`+12`) into `[ctx+16]` by the still-unlocated menu-selection/confirm handler;
  2. generic option-record string rewrite `sub_12EE6C0(this, optionRecord)` (called by wrapper `sub_12F5120`, §5) which copies `*(record+12)+12` via `sub_407A00` and, if token is `"Sink"`, calls `sub_12E4060(v4)`;
  3. `ctx` object construction/deserialization (fields `ctx[53]/[55]/[208]/[212]/[220]/[237]/[242]`, `+635/+638/+641/+642/+643/+645/+952/+996` observed) — no serialized `ctx+16` read found in the functions touched;
  4. static/streamed option records (72 bytes each from `sub_FB21B0`, name at `+12`, count at `+30`) enumerated by `sub_154F8B0` and filtered by `sub_130CA30`;
  5. bypass path: `sub_1302B30` (byte `[v5+0x15]` && `byte[ctx+635]`) skips `sub_12FEB00` altogether via `sub_12EE300(1)` + `byte[ctx+952]=1` + `sub_12D16F0` + `sub_12F68A0`;
  6. script/console/action or other-thread writers: **NOT SEARCHED** (only `sub_1070CA0` telemetry path was checked; no `Action*`/script binding search was done).
- **Conclusion:** **UNPROVEN/BLOCKED** — `ctx+16` write site and any single-writer claim require the menu-selection handler (next action §8.3).

### 3.2 Option list origin and displayed text
- Option filtering `sub_130CA30` (`0x130CA30`, from `sub_130CF80` `0x130CF80`/thunk `0x130D040`): option records are 72-byte structs from `sub_FB21B0(v21, dword_4DD5EE0)` after entity enumeration `sub_154F8B0(&v43)`; accepted records stored in `ctx[168]` array, count at `*(uint16*)(ctx+338)`. Token checks: `"Free"` (`v51&1`, `!byte[ctx+642]`, notoriety gates via `dword_4DECBE0`/`sub_169DC80(3)`/`sub_1239030/50`), `"Sink"` (`v51&4`, `!byte[ctx+641]`), `"Seize"` (`v51&2`, `!byte[ctx+643]`, `*(dword_4DE6D48+2116)+928 != 0`, `sub_5D0A50(1)==0`); bitmask `v51 = *(ctx[55]+316)`; `sub_12CA530` maps `"Free"→1, "Seize"→2, "Sink"→4, byte[ctx+639]→8, default→9`.
- **UI/localization binding:** the option label strings stored in the 72-byte records are **data-driven** (from `sub_FB21B0`); the localized ids `0x00080186` (`add to my fleet`), `0x0006FCB5` (`send to Kenway's fleet`) have **no code references** (prior `HASH-LOCALIZATION-RESOLUTION.md` §; not re-run here) and no code in the located functions references them. The only mapping of `"Seize"` to a human-readable label found in SP code remains telemetry `sub_1070CA0` → `"Board Add To Fleet"` (`0x02691930`, 1 xref). Therefore the displayed-options ↔ tokens binding is **data-driven / UNPROVEN at the localized-string level**, though the token-level option set is CONFIRMED.

---

## 4. Target 4 — Fleet manager chain, captain identity, roster/tier/skills, save/load

- **Descriptors/factories (CONFIRMED static bytes; from `NAVAL-SEAM.md` §2.4 + re-checked):**
  - `GcLFleetManager` desc `0x029077B0` (id `0x75E7B423`, size `0x60`, factory `0x012A4F50`): factory ctor calls `sub_648E20`, writes vtable **`0x26A8B38`**, then `jmp sub_129ECB0` (init: arrays 9×8 at +24, 4×1 at +64, 0×4 at +16/+48). Vtable xrefs: `sub_128BEC0` (`0x128BECB`), data `0x12A4F3C`, ctor `0x12A4F5E`.
  - `FleetManager` desc `0x02A714C0` (name `0x27145C8`, id `0x5F90876E`, base `0xEED18A51`, size `0xD90`, factory `0x01A549B0` → thunk `jmp loc_1A510A0`; `lookup_funcs(0x1A510A0)` not resolved in this pass).
  - `FleetSaveGameData` string `0x26F7F08` → save deserializer `sub_1801370` (see §2). **Save/load persistence: CONFIRMED static** at the decompiled-deserializer level (section name registration + exact 25×12 layout); the serializer functions `sub_180F0A0`/`sub_180F190` are adjacent save-table entries and reference the same record descriptor `off_2A0A3A8`, not decompiled.
  - `FleetManagerLogic` string `0x2692D38` and log `"** FleetManagerLogic:OnFetchPlayerDone: Social: %d, Slots: %d, ..."` `0x2695A08` = online/social metagame client; excluded with `FleetProtocol::*`,
- **Native add/upgrade/spawn API:** the concrete, proven mutation API for the roster is **`sub_1801550` / `sub_10A93C0` / `sub_10A9420`** writing the 25×12 table (append record; no remove/upgrade function located). `GcLFleetManager`/`FleetManager` methods were not decompiled in this pass — no proven link between their vtables and the `+0x3F0` fleet data object was established.
- **Captain identity / persistence key:** **UNLOCATED / UNPROVEN.** No captain struct, name, id, or per-captain record appears in `FleetSaveGameData` layout (100 dwords + count/index + 25×12 boats). The only inputs to the Seize record are `*(component+16)` (ship type enum used for class switch) and `*(object+356)` (float used for tier thresholds). No skill/weapon fields; no size field beyond the class (1..4) and tier (0..2).
- **"Captain returns with bigger fleet":** **no such native state found.** What exists is a persisted **fleet boat roster**: each `Seize` appends one boat record `{class 1..4, tier 0..2, arg}` to the 25-slot table. There is no stored captain identity to correlate encounters, and no growth/upgrade mutation beyond appending boats (25-slot cap; count saturates at 25 while ring index wraps `% 25` → overwrite behavior at cap is CONFIRMED static from `sub_1801550`).

---

## 5. Target 5 — attribution before ship removal; SP-only scope

- **Attribution ordering (CONFIRMED static):** inside `sub_12FEA00` (Seize handler), the fleet-record call `sub_10A9420(v10, ...)` at `0x12FEA95` executes **before** event 19 is constructed/emitted (`0x12FEAA0..0x12FEAEE`) and there is **no ship-sink/removal call in `sub_12FEA00`** (calls: `sub_1135B40(541,0)`, `sub_5200C0`, `sub_FB3220`, `sub_66B7C0`, `sub_10A9420`, `sub_12EBA50`, `sub_649FE0`). The Sink handler `sub_12F66E0` is a separate branch (event 20, optional event 55) and never calls `sub_10A9420`/`sub_1801550`. `sub_12FEB00` chooses the branch purely on the token string before any event emission. → **Outcome attribution happens before any ship-removal side effect in the located code (CONFIRMED static); actual entity deletion timing remains UNPROVEN** (not found in `sub_12FEB00`/`sub_12FEA00`/`sub_12F66E0`).
- **Precondition gates on Seize:** `ctx[53]` handle non-zero & entity resolves; `sub_66B7C0(sub_1A1D040())` truthy (the same global fleet-object lookup: `off_2A6E94C` → object id/pointer). If any gate fails, **no boat record is appended** but event 19 is still emitted (`0x12FEAA0` is outside the `if`).
- **SP-only scope (MP absence check, CONFIRMED for the checked scope):**
  - METHOD: `entity_query(kind="strings", regex="FleetSave|FleetOnline|BoardingCondition|BoardingDecision|Board Add|Seize|FleetProtocol", count=30)` on MP IDB session `navalfleet_mp`; plus raw byte `find_bytes` for exact ASCII sequences `FleetSaveGameData`, `FleetOnlineCreateBoat`, `BoardingConditionEvent`, `Seize`, `FleetProtocol`.
  - COVERED: `AC4BFMP.exe.i64` IDB string cache + raw image byte scan (via IDA `find_bytes`). Not covered: MP `.forge` localization, MP class-info semantic mapping.
  - NAMES: the 7 regex alternatives / 5 byte patterns above (case-sensitive).
  - RESULT: entity_query `total: 0`, `data: []`; find_bytes **0 matches for all 5 patterns**. (Same SP patterns matched exactly once each in SP: `0x26F7F08`, `0x2690D7F`, `0x26C5644`, `0x2691930`; `"Seize"` `0x26AC30C`.) → fleet-save/boarding-decision/boarding-condition event code is **SP-only** in the covered scope.

---

## 6. Target 6 — undefined band `0x1050000–0x1340000`

`get_bytes` at entry + `lookup_funcs` (`db=navalfleet2`):
| VA | lookup_funcs | bytes at entry | note |
|---|---|---|---|
| `0x12F5120` | **NOT_FN** | `55 8B EC 8B 45 0C 8B 08 51 8B 4D 08 ...` | **valid function** (`push ebp; mov ebp,esp; ... call sub_12EE6C0` at `0x12F512C`); wrapper for option-record text rewrite |
| `0x12F5110` | **NOT_FN** | `55 8B EC 8B 4D 08 5D E9 64 94 FF FF` | **valid thunk** `jmp loc_12EE580` |
| `0x12F5210` | `sub_12F5210` (0x84F) | `53 8B DC 83 EC 08 ...` | valid fn (no frame-pointer prologue; prologue != 55 8B EC!) |
| `0x12EE440` | `sub_12EE440` (0x140) | `55 8B EC 83 EC 0C 53 8B 59 0C ...` | valid |
| `0x12F5A60` | `sub_12F5A60` (0x87) | `55 8B EC 51 56 8B 71 0C ...` | valid |
| `0x12F6A10` | `sub_12F6A10` (0x332) | `55 8B EC 83 EC 18 A1 48 6D DE 04 ...` | valid |
| `0x1302B30` | `sub_1302B30` (0x64) | `8B 41 0C 8B 49 08 8B 51 08 8B 4A 08` | valid fn, **no `55 8B EC`** prologue (fastcall/leaf-style with IDA frame) — prologue check must also accept non-standard entries indicated by IDA/xrefs |
| `0x130CF80` | `sub_130CF80` (0xB9) | `56 57 8B F9 8B 77 0C 6A 3F ...` | valid fn, **no `55 8B EC`** |
| `0x130D040` | `sub_130D040` (0x8) | `E8 3B FF FF FF C2 04 00` | thunk (`call sub_130CF80; retn 4`), **no prologue** |
| `0x10A9420` | `sub_10A9420` (0x126) | `55 8B EC 8B 45 08 83 C0 FE 56 8B F1` | valid (note first `this` is `ecx`, args `a2/a3/a4` on stack) |
| `0x1050F20` | `sub_1050F20` (0x67) | `56 57 8B 3D 70 1F AC 02 8B F1 E8 ...` | valid fn, **no `55 8B EC`** |
| `0x10A93C0` | `sub_10A93C0` (0x5A) | `55 8B EC 8B 45 10 8B 55 08 56 8B F1` | valid |
| `0x1801550` | `sub_1801550` (0x6C) | `55 8B EC 8B 81 98 01 00 00 8B 55 08` | valid (outside band, the `sub_1801370`/`FleetSaveGameData` code is `0x18xxxxx`, not in the undefined navy band) |

- Confirmed `lookup_funcs` false negatives in the band: `0x12F5120`, `0x12F5110` (valid code per bytes/disasm). Also confirmed that "prologue validation" cannot be reduced to `55 8B EC`: several real functions in this band (`0x1302B30`, `0x130CF80`, `0x1050F20`, `0x12F5210`) and thunks (`0x130D040`) lack it; validate via `lookup_funcs` + xref/call context + `disasm` flow.

---

## 7. Proven chain (updated)

```
[CONFIRMED static]
sub_12FEB00 (decision executor; token = *(this+16) = "Seize")
  └─ sub_12FEA00:
       v10 = ctx[242]; ctx[237] = v10                     ; ctx+968 / +948
       v6 = sub_5200C0(entityId, off_28BD6EC)             ; ship component
       v8 = sub_FB3220(entityId, 0)                       ; ship object
       gate: v6 && v8 && sub_66B7C0(off_2A6E94C) != 0
       └─ sub_10A9420(v10, *(v6+16), *(v8+356)):
            class = f(*(v6+16)):  {2,13}->1, {3,14,16}->2, {4,12}->3, {6,8,9,10,11,15}->4
            tier  = g(*(v8+356)): thresholds 8/11, 20/25, 29/39, 48/60 -> 0/1/2
            ├─ sub_1801550(class, tier, a4) on v10:
            │     [v10+412+12*idx] = {class, tier, a4}; count [v10+404]++ (cap 25);
            │     write index [v10+408] = (idx+1) % 25
            ├─ sub_447E70(dword_2ABEAE4, 1or2, 2, 1)      ; generic telemetry
            └─ if byte[v10+96]: sub_A014A0(v10, dword_4DE6B20, 0)   ; generic 16-byte UI message
       └─ event = sub_12EBA50(): +8 = 19, +12 = ref(ctx[53]); sub_649FE0(event, sub_128C890())
              -> sub_4545A0 -> global pending list dword_2ABEAC4 (pool dword_2ABEAC0)
              -> drained by sub_64D890 -> sub_454640 -> sub_796470(listenerMap, event, 1)
              -> BoardingConditionEvent (desc 0x0297A920, class id 0x12BF2CEA)
              -> listeners registered via sub_796370 with vtable key getter sub_146AC00
                 (vtables 0x26C77C8 / 0x26C80E4)
              -> sub_1481670 registers waiter {off_26C80E4, owner, sub_1479B70}
              -> sub_1479B70: if *(event+8)==*(owner+44) then byte[owner+16]=1  (NO fleet write)
              -> waiter used by sub_1C86560 (boarding-condition predicate check)

FleetSaveGameData (save class; string 0x26F7F08, section id 1590454877)
  layout: +4..+403 100 dwords; +404 count; +408 ring idx; +412 25 x {class, tier, arg}
  deserializer sub_1801370 (xref slot 0x26F94FC; siblings sub_180F0A0 / sub_180F190)
  same writer used by online fleet op: sub_1050F20 ("FleetOnlineCreateBoatOperation::OnFailure")
     ecx = sub_66B7C0(sub_1A1D040()) + 0x3F0 ; class = packed>>4 ; tier = packed & 0xF ; call sub_1801550
  direct helper twin: sub_10A93C0 (caller 0x14A1EEF in undefined function)

GcLFleetManager (desc 0x029077B0, vtable 0x26A8B38, factory 0x012A4F50)
FleetManager    (desc 0x02A714C0, factory 0x01A549B0 -> loc_1A510A0)   ; methods unexamined
FleetManagerLogic / FleetProtocol::* (online/companion) — EXCLUDED

Missing link: write site of ctx[242] (= fleet obj +0x3F0?) and writer of ctx+16 token
```

---

## 8. Ranked risks / what remains BLOCKED

1. **`ctx[242]` identity gap (highest for any mutation):** the Seize path writes through `ctx[242]`; layout matches `FleetSaveGameData` and the same helper is called on `sub_66B7C0(off_2A6E94C)+0x3F0` in `sub_1050F20`, but the assignment `ctx[242] = fleet+0x3F0` was not located. Without it, calling `sub_10A9420` on the wrong pointer = arbitrary memory write at +404/+408/+412. Find the write site before any live/hook use.
2. **`ctx+16` token writer & selection handler unlocated:** single-writer claim is unproven (six encoding families in §3.1; script/action/other-thread writers not searched). A mod injecting/replacing the decision must not assume `ctx+16` ownership (also `ctx+635` skip-decision path and `sub_12EE6C0` "Sink" rewrite exist).
3. **Captain identity/growth model absent from located code:** no captain object/key, no skill/weapon/size fields; only 25×12 boat records `{class 1..4, tier 0..2, arg}`. "Captain returns with bigger fleet" requires inventing/identifying a separate captain/encounter state; cannot be claimed native from `FleetSaveGameData` alone. Also at 25 boats the ring index wraps (overwrite) while count stays 25 — "bigger fleet" caps at 25 records.
4. **`GcLFleetManager`/`FleetManager` semantics unexamined:** vtables/factories identified only; whether the game UI/metagame reads this fleet save object (and whether it requires online services/`FleetProtocol`) is unproven. If the fleet screen is online-only, appending records may be invisible/corrupting in offline SP.
5. **Event-19 listener coverage not exhaustive:** one listener family (condition waiter via `sub_1481670`/`sub_1479B70`/`sub_1C86560`) is proven; listeners registered for base-class keys or other registration wrappers were not enumerated; no fleet/captain edge was found in what was examined.
6. **False negatives / band:** `sub_12F5120`/`sub_12F5110` are real code missed by `lookup_funcs`; several valid functions in `0x1050000–0x1340000` lack `55 8B EC`. Any absence claim in the band needs byte/pointer scans, not name lookups. `0x1CB0030` (caller of condition check) and `0x14A1EEF` (caller of `sub_10A93C0`) are unexamined.
7. **Scope:** SP-only verified for fleet-save/boarding-condition/event identifiers in the covered MP scope (string cache + raw bytes, 0/0); MP `.forge` not covered.

---

## 9. Next static actions (minimal, ordered)

1. Find the writer `*(ctx+242) = ...` (byte `+968`): search for `mov [reg+3C8h], reg` / `lea ...[+3F0h]` near boarding context init (`sub_130CF80` caller/OO of context; `sub_1302B30`'s `a1+8` object); verify equality with `sub_66B7C0(off_2A6E94C) + 0x3F0`.
2. Locate `ctx+16` writer: decompile the menu-selection/confirm handler that copies a 72-byte option record's name (`+12`) into `[ctx+16]`; inspect callers of `sub_12F5120` via raw pointer scan (it has 0 rel32 xrefs) and the option-record producer behind `sub_FB21B0`; check script/action bindings for `"Free"/"Seize"/"Sink"` via data-scan (strings in tables, not direct literals).
3. Decompile `FleetManager` (`loc_1A510A0`, vtable) and `GcLFleetManager` (`0x26A8B38` slots) for reads/writes of the `+0x3F0` object / `+404/+408/+412`; verify whether the fleet UI/metagame consumes these records offline and whether an upgrade/remove/spawn API exists.
4. Inspect `sub_180F0A0`/`sub_180F190` (serializer twins) + save-class table `0x26F94FC` to confirm save round-trip of the 25×12 table; identify the 100-dword region semantics (+4..+403) and `byte[+96]` flag.
5. Enumerate remaining `BoardingConditionEvent` listeners: scan for registrations using vtables `0x26C77C8`/`0x26C80E4` and any listener registered for base key `0xFA6F25A3`; decompile `sub_1CB0030` (caller of `sub_1C86560`) and `0x14A1EEF` (caller of `sub_10A93C0`).
6. Resolve `sub_A00FD0` (UI message sink of `dword_4DE6B20`) to see whether fleet UI update is triggered by the record append; and `off_2A6E94C`/`sub_66B7C0` object type (`off_2A6E94C` descriptor name).
7. Keep `N-NAV-1` live work blocked until (1)+(2) are proven; then define a native capability check (read `+404/+412` via engine API only; no direct writes) before any hook/command.

---

## 10. Verified quick table (new VAs/bytes)

| VA / field | what | proof |
|---|---|---|
| `0x128C890` / `0x128C9B0` / `0x128C950` | lazy event target/listener-group singletons (32-slot) | `decompile`; `dword_4DED344/350/34C` |
| `0x146B160` / `0x1479BC0` / `0x26C5A5C` | `BoardingConditionEvent` ctor / factory / vtable | `decompile`/`disasm`; vtable bytes |
| `0x0297A920` | `BoardingConditionEvent` descriptor: name `0x026C5644`, base `0xFA6F25A3`, id `0x12BF2CEA`, size `0x10`, factory `0x01479BC0` | `get_bytes`; `get_string`; xref `0x296F8F4` |
| `+8` / `+12` of event | condition id (18/19/20/55/17/12) / ref-counted entity handle | `sub_146B110` (slot 2), `sub_12FEA00`, `sub_12F6820`, `sub_12F66E0` |
| `0x146AC00` | class-id getter `mov eax, 12BF2CEAh; retn` | `get_bytes`/`disasm`; xrefs vtables `0x26C77C8`, `0x26C80E4` |
| `0x649FE0` → `0x4545A0` → `0x454640` → `0x796470` | queue/entry/dispatch chain; queue global `dword_2ABEAC4`, pool `dword_2ABEAC0` | `disasm`/`decompile` |
| `0x1481670` / `0x1479B70` / `0x1C86560` / `0x1468760` | condition waiter registration / callback (`*(ev+8)==*(owner+44)` → `byte[owner+16]=1`) / predicate check / `*(this+11)!=21` | `decompile`; xrefs |
| `0x10A9420` | Seize → class(1..4)/tier(0..2) → `sub_1801550` + `sub_447E70` + optional `sub_A014A0` | `decompile`; only xref `0x12FEA95` |
| `0x1801550` | fleet boat ring append: `+412+12*idx={a2,a3,a4}`, count `+404` cap 25, idx `+408` mod 25 | `decompile` (bytes `55 8B EC 8B 81 98 01 00 00 ...`); xrefs `0x1050F6E`, `0x10A93DE`, `0x10A950A` |
| `0x10A93C0` | direct twin helper (class,tier,arg) + `sub_A014A0` | `decompile`; xref `0x14A1EEF` |
| `0x1050F20` | `FleetOnlineCreateBoatOperation::OnFailure`; `ecx = sub_66B7C0(sub_1A1D040())+0x3F0`; class `>>4`, tier `&0xF` → `sub_1801550` | `disasm 0x1050F57..0x1050F6E`; string `0x02690D7F` |
| `0x1801370` | `FleetSaveGameData` deserializer: `"FleetSaveGameData"` `0x026F7F08` @ `0x1801396`, id 1590454877; 100 dwords `+4`, `+404`, `+408`, 25×12 @ `+412` | `decompile`; xref slot `0x26F94FC`; `find_bytes` unique |
| `0x180F0A0` / `0x180F190` | save-table siblings referencing `off_2A0A3A8` (12-byte record descriptor `0x2A0C838`) | xrefs `0x26F9500/504`, `0x180F06A/125/20B` |
| `0xA014A0` | generic 16-byte UI/entity message fire `sub_A00FD0({0,-1,-1,wordId,flags&0xFFF8}, this, a3)` | `decompile` |
| `0x26A8B38` / `0x12A4F50` | `GcLFleetManager` vtable / factory (→ `sub_648E20`, `sub_129ECB0`) | `disasm`; xrefs `0x128BECB`, `0x12A4F4C/5E` |
| `0x12F5120` / `0x12F5110` | valid functions missed by `lookup_funcs` in `0x1050000–0x1340000` | `get_bytes`/`disasm` (`55 8B EC ...`), `lookup_funcs` = NOT_FN |
| MP `navalfleet_mp` | 0 hits for 5 ASCII patterns + 7-way regex in MP string cache/raw bytes | `entity_query` total 0; `find_bytes` 0 matches |
