# NAVAL-FLEET-CLOSURE — follow-up static closure of the naval fleet/captain growth seam (NATIVE-P2C-NAVAL-CLOSURE)

Task: NATIVE-P2C-NAVAL-CLOSURE (worker, 2026-12-21), follow-up to `NAVAL-FLEET-SEAM.md` §9. STATIC ONLY: no game launch, no screen input, no source/build/frozen-doc edits, no IDB save/mutation, no `define_func`. Read-only tool calls only: `idb_open`, `idb_list`, `xrefs_to`, `get_bytes`, `get_int`, `get_string`, `disasm`, `decompile`, `lookup_funcs`, `find_bytes`, `entity_query`.

Sessions: SP IDB `D:\AC4-RE\ida\AC4BFSP.exe.i64` = **`navalfleet2`** (reused from prior run); MP IDB `D:\AC4-RE\ida\AC4BFMP.exe.i64` = **`navalfleet_mp`** (still open). Every `ida.*` call passed `database=<session>`. All calls returned non-empty data unless a 0-hit is stated.

---

## 0. Bottom line

- **TWO CORRECTIONS to `NAVAL-FLEET-SEAM.md` (important — the earlier "`ctx[242]` is the fleet pointer" reading was wrong; Hex-Rays had hidden the `__thiscall` `this`):**
  1. At `0x12FEA92` the Seize path sets **`ecx = sub_66B7C0(sub_1A1D040()) + 8`** (the fleet component object `R+8`), and pushes 3 stack args: `a2 = [ctx+0x3C8]` (the ship-type int, called `ctx[242]` in the old note), `a3 = *(component+0x10)` (float), `a4 = *(object+0x164)`. Inside `sub_10A9420` (`0x10A94FE`): `mov ecx,[esi+0x374]; add ecx,0x3F0; call sub_1801550` and `cmp byte[esi+0x60],0`. So the FleetSaveGameData object is **`[R+8+0x374] + 0x3F0`**, not `ctx[242]`. The `byte[+96]` gate is **`byte[wrapper+0x60]`** (wrapper = `R+8`), not `FleetSaveGameData+96`.
  2. **`ctx+0x3C8` writer located:** `sub_12FD2E0` at **`0x12FD4E9`: `*(ctx+0x3C8) = sub_11AA850(ship entity)`** (size `0x4F`; extracts a 6-bit type code `(*(dword*)(ent+156)>>9)&0x3F` when `(*(byte*)(ent+156)&7)==3 && (*(dword*)(ent+156)&0x1F8)==0xE8`, else 0). That value is the `a2` ship-type switch input of `sub_10A9420`.
- **Seize → persisted fleet-roster append is now CONFIRMED end-to-end (static) with these corrected links:**
  `sub_12FEB00` (token `"Seize"`) → `sub_12FEA00` → `sub_66B7C0(sub_1A1D040())` → `this = R+8`; `sub_10A9420(R+8, ctx+0x3C8 [ship type], *(component+0x10), *(object+0x164))` → class 1..4 (switch on ship type) / tier 0..2 (float thresholds 8/11, 20/25, 29/39, 48/60) → `sub_1801550([R+8+0x374]+0x3F0, class, tier, a4)` writes one `{class, tier, arg}` 12-byte entry into the 25-slot ring (`+404` count cap 25, `+408` idx `%25`, `+412+12*idx`).
  `sub_1801370` / `sub_180F0A0` / `sub_180F190` = **read / write / clone-serialize trio** for save class `"FleetSaveGameData"` (`0x026F7F08`, id 1590454877, table slots `0x26F94FC/500/504`), all three covering 100 dwords `+4`, count `+404`, index `+408`, 25×12 records at `+412`.
- **Second confirmed writer path (same store):** function at `0x14A1E00` (lookup "Not a function": caller of `sub_10A93C0` at `0x14A1EEF`) decodes a persistent code at `[obj+0xB0]`: sentinels `-1`/`-2`, else **`class = code/3`, `tier = code%3`** (magic `0x55555556` division), calls `sub_1A1D0E0(obj, class, tier)` and if non-zero `sub_10A93C0(obj+0xB8, class, tier, -1)` → `[obj+0xB8+0x374]+0x3F0` ring append. This proves the boat-record encoding family `code = class*3 + tier` (sentinels `-1`, `-2`), alongside `sub_10A9420`'s per-type switch and the online `(class<<4)|tier` packing in `sub_1050F20`.
- **Still UNPROVEN / BLOCKED:** (a) equality `[R+8+0x374] == R` (the online path `sub_1050F20` calls `sub_1801550(R+0x3F0, ...)` directly; `sub_10A9420`/`sub_10A93C0` go through `[wrapper+0x374]+0x3F0`). Very likely the same object but not proven; (b) writer of decision token `ctx+16` (menu-selection handler) still not located; (c) captain identity/persistence key and "captain returns with bigger fleet/skills/weapons" state — no captain object/key, no skill/weapon fields exist in the located fleet save record (only `{class 1..4, tier 0..2, arg}`); (d) `FleetManager`/`GcLFleetManager` roster consumers / upgrade API / boat→encounter spawn mapping unexamined beyond ctors/vtable dumps.
- **Verdict for native naval Nemesis:** **fleet-roster growth seam CONFIRMED static** (Seize outcome appends a persisted class/tier boat record to a 25-slot ring in `FleetSaveGameData`, serialized to save). **Per-captain Nemesis ("captain returns with bigger fleet / better skills / bigger ships") remains UNPROVEN/BLOCKED**: there is no stored captain identity or skill/weapon schema, and only class (1..4) + tier (0..2) + one extra dword are recorded per boat. Native feature can at best build on "captured ship → fleet boat record (class/tier)" and would need its own captain/encounter identity layer (or a separate proof that such a layer exists in the unexamined `FleetManager`/`GcLFleetManager`/`sub_1A57A60` code).

---

## 1. Target 1 — `ctx[242]` (`ctx+0x3C8`) write site + fleet-store identity

### 1.1 Verified disassembly of the Seize call (`sub_12FEA00`, `0x12FEA00..0x12FEA95`)
`get_bytes(0x12FEA84,0x18)` = `8B 96 64 01 00 00 52 51 F3 0F 11 04 24 51 8D 48 08 E8 86 A9 DA FF`:
- `0x12FEA00..0x12FEA32`: `this` (ecx, saved to esi) → `edi = [esi+0Ch]` = ctx; entity handle at `[ctx+0xD4]`; `v4 = ((ent+8)>>31)&*ent`.
- `0x12FEA3D`: `v6 = sub_5200C0(v4, off_28BD6EC)` (`ebx`); `0x12FEA47`: `v8 = sub_FB3220(v4, 0)` (`esi`).
- `0x12FEA61..0x12FEA6F`: `eax = sub_66B7C0([ebp+var_4], sub_1A1D040())`; if zero → skip (jump to event emit).
- `0x12FEA73..0x12FEA95`:
  - `ecx = [edi+0x3C8]` (= ctx+0x3C8, i.e. dword index 242);
  - `xmm0 = dword [ebx+0x10]` (component+0x10 float);
  - `[edi+0x3B4] = ecx` (ctx[237] = ship type, for the later event/telemetry);
  - `edx = [esi+0x164]` (object+0x164);
  - pushes: `edx` (→ arg_8/a4), `ecx` then overwritten at `[esp]` with `xmm0` (→ arg_4/a3 float), then `ecx` again (→ arg_0/a2 = ship type);
  - **`lea ecx,[eax+8]`** (this = `R+8`, R = fleet object from `sub_66B7C0`) → `call sub_10A9420`.
- `sub_10A9420` (`0x10A9420..0x10A9543`, `retn 0Ch`): `mov esi,ecx`; switch on `[ebp+arg_0]` (a2 = ship type); threshold compares on `[ebp+arg_4]` (a3 float); at `0x10A94F8`: `edx=[ebp+arg_8]` (a4), `push edx; push eax(tier); push ecx(class); mov ecx,[esi+0x374]; add ecx,0x3F0; call sub_1801550`; then `cmp byte ptr [esi+60h],0` → if non-zero `sub_447E70(dword_2ABEAE4,1,2,1)` + `sub_A014A0(esi, dword_4DE6B20, 0)` else `sub_447E70(dword_2ABEAE4,2,2,1)`.
- Mirror `sub_10A93C0` (`0x10A93C0..0x10A9419`): `mov esi,ecx`; `[ebp+arg_0]=a2`, `[ebp+arg_4]=a3`, `[ebp+arg_8]=a4`; `mov ecx,[esi+374h]; add ecx,3F0h; call sub_1801550(a2,a3,a4)`; then same `cmp byte[esi+60h],0` branch (`sub_A014A0(esi, dword_4DE6B20, 0)` when non-zero).
- `sub_1801550` (`0x1801550..0x18015BB`): `mov eax,[ecx+0x198]` (write index, +408), writes `[ecx+12*idx+412..420] = {a2,a3,a4}`, count `[ecx+0x194]`(+404) increment capped 25, index `[ecx+0x198] = (idx+1) % 25`.

### 1.2 Writer of ctx+0x3C8 — `sub_12FD2E0` (CONFIRMED static)
`sub_12FD2E0` (`0x12FD2E0..0x12FD5D4`, size `0x2F5`; prologue bytes `55 8B EC 83 EC 0C 53 56 8B 71 0C 57`):
- `v2 = *(this+3)` = ctx; sets `byte[ctx+997]=0`; stores two ref-counted handles from `a2+8`/`a2+12` into `ctx+208`/`ctx+212`; resolves `ctx+216 = sub_FB3220(ent1,0)`, `ctx+220 = sub_FB3220(ent2,0)`, `ctx+232 = sub_11D94E0(ent1,0)`, `ctx+236 = sub_11D94E0(ent2,0)`; requires `(*(vtbl+368))(ctx+220 obj)`; loops 6× `sub_12E3CD0(i)` copying `+96/+100`; **`0x12FD4E9: *(ctx+0x3C8) = sub_11AA850(ent2)`**; `ctx+224 = sub_12CACB0(ent1,ent2)`, `ctx+228 = sub_12CACB0(ent2,ent1)`; if `sub_1201540(obj2) && sub_1201570(obj2)` → `byte[ctx+997]=1`; fires `sub_A014A0(ctx, dword_4DEE1F0, 0)`.
- `sub_11AA850` (`0x11AA850..0x11AA89E`, size `0x4F`): `if ((*(byte*)(a1+156)&7)==3 && (*(dword*)(a1+156)&0x1F8)==0xE8) return (*(dword*)(a1+156)>>9)&0x3F; else 0`. → **6-bit ship-type/archetype enum (0..63)** stored in the ship handle's flags word at entity+156, not a pointer.
- Other readers of `ctx+0x3C8`: `sub_1302BB0` compares against 0 / 2 (`0x1302BCA/0x1302C0E/...`); `sub_12F5210` at `0x12F54E9` compares `ctx+0x3C8` with `*(obj+0xE8)+0x134`; `sub_130D580` at `0x130D632/0x130D66C` uses `ctx+0x3C8` as key into `sub_138F020(*(dword_4DE6D48+0x844), shiptype)` and reads result `+0x18`/`+0x10` arrays indexed by `[ctx+0x37C]` into `ctx+0x380/0x384`.
- **Encoding families enumerated for `ctx+0x3C8`:**
  1. direct 4-byte store in `sub_12FD2E0` at `0x12FD4E9` (`89 ?? C8 03 00 00` pattern search: only this match in the boarding module band `0x12E0000–0x1315000`; other band matches belong to different owners: `0x13069FC` = `C7 ... [obj+3C8]=off_...` in `sub_13065D0` dtor of another class; `0x1308CE0` = ctor `sub_13089C0` writing vtable `off_26AD07C` at `obj+0x3C8` for a different 0x9xx-byte object; `0x1330CCA` outside band; `0x11F54E2/0x1224517/0x1229B51/0x1234E3C` in other non-naval modules);
  2. copy into `ctx+0x3B4` (`ctx[237]`) at `0x12FEA7E` from `ctx+0x3C8` (same value used for the event/telemetry record);
  3. streamed/deserialized write: no evidence in the touched boarding functions (ctx ctor not located);
  4. script/action/other-thread writes: **NOT SEARCHED**.
  Single-writer claim is **CONFIRMED only within the located boarding module code** (one writer `0x12FD4E9`); exhaustive global single-writer remains unproven.

### 1.3 Fleet object `R` and wrapper `R+8` (partial)
- `sub_1A1D040` (`0x1A1D040`, `6` bytes) returns token `off_2A6E94C` (`xrefs_to(0x2A6E94C)` = 3 data: `sub_1A1D040`, `sub_1A57A60@0x1A57A6C`, class registration `sub_1A66EA0@0x1A6BB8F`).
- `sub_66B7C0(this,key)` (`0x66B7C0..0x66B828`): binary/linear `sub_666700` lookup in `this+8` array of `(key,ref)` entries; returns `(ref[2]>>31)&*ref` (0 if absent). Callers use `ecx = dword_2AC1F70` (`sub_1050F20` at `0x1050F44`, `sub_12FEA00` via `[ebp+var_4]`); `0x14A1F00` (function after `0x14A1EFA`) also starts `mov esi, dword_2AC1F70 … call sub_1A1D040` → likely the fleet-object lookup helper.
- `sub_1050F20` writes `sub_1801550(R + 0x3F0, class=packed>>4, tier=packed&0xF, a4=*(this+0x1C))`; `sub_10A9420`/`sub_10A93C0` write `sub_1801550([wrapper+0x374] + 0x3F0, ...)` where wrapper = `R+8` (Seize) or `obj+0xB8` (14A1E00 caller). **`[R+8+0x374] == R` is UNPROVEN** (no write to `+0x374` found in the fleet band; a pattern scan of reads `8B ?? 74 03 00 00` was truncated at limit 400 before reaching 0x1A5xxxx, so "not found" is not an absence claim).
- **Lead:** `sub_1A57A60` (`0x1A57A60`, size `0x99A`) is the only non-registration code referencing token `0x2A6E94C` (`0x1A57A6C`); likely the FleetManager method that constructs/registers the fleet object `R` and could prove `+0x374` back-pointer. Not decompiled in this pass (next action §7.1).

---

## 2. Target 2 — decision-token `ctx+16` writer / option-record producer

**Status: BLOCKED (not located).** Nothing new closed this pass; what was checked:
- `sub_12FEB00` reads token from `*(this+16)` (`0x12FEDF1`); no writer of `[ctx+16]` found in `sub_12FD2E0`, `sub_12FEA00`, `sub_12EE6C0`, `sub_12F5120`, `sub_1302B30`, `sub_130CA30`, `sub_130CF80`, `sub_13065D0`, `sub_13089C0`.
- Raw-pointer table scan for `sub_12F5120` / `sub_12F5110`: `find_bytes("20 51 2F 01")` → **1 match at `0x290FD2C`**; `find_bytes("10 51 2F 01")` → **1 match at `0x290FC50`**. Both sit in large pointer tables around `0x290FB00–0x290FE00` (16-byte-strided `{fnptr, 0,0,0}` entries listing dozens of `0x12Bxxxx–0x12Fxxxx` callbacks; e.g. neighbours `0x12BE240, 0x12BE2C0, 0x12DB240, 0x12F5110, 0x12C9170, …, 0x12F5120, 0x11F11D0, 0x12C94B0`). `xrefs_to` on candidate table addresses returned 0 (table base/registration code not identified; these tables are referenced by base pointer, not rel32 to interior entries). Table base and its consumer (likely a menu/callback registry) remain unlocated.
- Option list origin unchanged: 72-byte records from `sub_FB21B0(v21, dword_4DD5EE0)` after `sub_154F8B0`, names at `+12`, count `+30`; gated by bitmask `*(ctx[55]+316)` and bytes `ctx+641/642/643`, `*(dword_4DE6D48+2116)+928`, `sub_5D0A50(1)`. `sub_12EE6C0` (called only from wrapper `sub_12F5120`, which has no rel32 xrefs) rewrites a record's text for token `"Sink"` via `sub_12E4060(v4)`; it does not write `[ctx+16]`.
- Encoding families for the token remain as listed in `NAVAL-FLEET-SEAM.md` §3.1 (6 families; script/action/other-thread not searched). **No single-writer claim.**

---

## 3. Target 3 — `FleetManager` / `GcLFleetManager` / captain identity

- **`FleetManager`** desc `0x02A714C0` (name `0x027145C8`, base `0xEED18A51`, id `0x5F90876E`, size `0xD90`, factory `0x01A549B0` → `jmp loc_1A510A0`; `lookup_funcs(0x1A510A0)` = NOT_FN, bytes `55 8B EC 83 EC 14 53 56 57 8B F1 E8 10 45 BE FE …` = valid ctor): calls `sub_6355C0`, writes vtable **`off_2717300`** at `[esi]`, calls `sub_10FF3D0(esi+8)`, zero-inits fields `+0x3A8/+0x3AC`, constructs sub-objects at `+0x3B0/+0x3B8/+0x3C0/+0x3C8/+0x3D0` via `sub_A062A0(...,0)`. Rest of ctor/vtable **not decompiled**.
- **`GcLFleetManager`** desc `0x029077B0` (name `0x026A7804`, base `0x7FE3107E`, id `0x75E7B423`, size `0x60`, factory `0x012A4F50` → ctor: `sub_648E20`, writes vtable **`0x26A8B38`**, `jmp sub_129ECB0` init arrays 9×8 @+24, 4×1 @+64): vtable `0x26A8B38` (32 slots) = `0:0x128BEC0, 1:0x1243A70, 2:0x1A75160, 3:0x1284760, 4:0x1243A70, 5:0x127F460, 6:0x6C7780, 7:0x1876710, 8:0x1426100, 9:0x1426100, 10:0x1243A70, 11:0x1243A70, 12:0x6C7780, 13:0x169EB60, 14:0x6C7780, 15:0x1243A70, 16:0x1426100, 17:0x1243A70, 18:0x1426100, 19:0x1243A70, 20:0x669BB0, 21:0x6537B0, 22:0x64AAC0, 23:0x64AAE0, 24:0x1243A70, 25:0x648E50, 26:0x422EB0, 27:0x6C7780, 28:0x17591A0, 29:0x128C280, 30:0x1243A70, 31:0x1284AA0`. Methods **not decompiled**; no proven roster consumer/upgrade API/boat→encounter spawn mapping.
- **Fleet-related code found in `0x1Axxxxx`:** `sub_1A57A60` (uses token `0x2A6E94C`), `sub_1A1D0E0` (called from the fleet boat-append path at `0x14A1EDF` with class/tier; returns bool to gate `sub_10A93C0`), function region `0x14A1E00` (see §4.2). `sub_10A9420`'s class switch inputs: ship type int `ctx+0x3C8` and float `*(component+0x10)`; a4 = `*(object+0x164)`. Semantics of the float and object field are unproven (likely ship value/size category, not skill/weapon).
- **Captain identity / persistence key / skills / weapons:** **UNLOCATED / UNPROVEN.** `FleetSaveGameData` layout contains only 100 dwords (unknown semantics), count, index, and 25 × `{class 1..4, tier 0..2, arg}`. No captain id/name field, no skill/weapon field, no growth-attached state seen. String-cache search `regex="Nemesis|Escalat|Revenge|Fleet.*Upgrade|Upgrade.*Boat|Upgrade.*Ship|Captain"` (SP IDB, `entity_query` strings) returned 7 hits: `0x268FD00 "The Revenge"`, `0x26C1620 "FullyUpgradedPlayerShipDurangoEvent"`, `0x26C546C/0x26C548C/0x26C54AC "SuperShipFour/Two/OneEscalationSettings"`, `0x26C54CC "EscalationSettings"`, `0x26C54E0 "SuperShipEscalation"` — i.e. **SuperShip escalation settings (fort/super-ship difficulty)**, no Nemesis/captain-return concept string. (METHOD: IDA strings cache regex; COVERED: SP IDB strings only; NAMES: the 7 regex alternatives; this is a name-level search only, not an absence proof in data/scripts.)

---

## 4. Target 4 — serializer twins + `byte[+96]` gate

### 4.1 Save trio at `0x26F94FC/0x26F9500/0x26F9504` (CONFIRMED static)
- `sub_1801370` (slot `0x26F94FC`, size `0xF4`): reader (already in prior report): registers chunk `"FleetSaveGameData"` (`sub_A51370("FleetSaveGameData", 0, 1590454877, this)` at `0x1801396`), reads 100 dwords into `this+4` via `sub_A51380(v5, off_2A0A430[0])`, reads `this+404`/`this+408` via `sub_A51380(..., off_2A0A434[0]/off_2A0A438[0])`, reads 25×12 bytes into `this+412` via `sub_A53840(off_2A0A3A8[0], v6, off_2A0A43C)`.
- **`sub_180F0A0`** (slot `0x26F9500`, size `0xA2`): **writer (serialize to archive stream `a2`)**: loops 100 dwords from `this+4` into `*(a2+20)` buffer (grow `sub_9F0990`), then writes `this+101` (=+404) and `this+102` (=+408), then loops 25 `sub_9FBBE0(a2, off_2A0A3A8[0], v5, off_2A0A43C)` with `v5` advancing 12 bytes from `this+103` (=+412).
- **`sub_180F190`** (slot `0x26F9504`, size `0x93`): **clone/serialize helper**: `v4 = sub_A38120(off_2A0A3AC, a2)`; `sub_A2B630(this, v4)`; copies dwords `[v4+4..v4+404)` from `this`; `*(v4+404)=*(this+101)`; `*(v4+408)=*(this+102)`; `sub_A275C0(off_2A0A3A8[0], v4+412, this+103, a3, 12, 25)`.
- → **25×12 boat ring round-trip (read/write/clone) CONFIRMED static**; record descriptor global `off_2A0A3A8[0] = 0x02A0C838` (get_int), per-record size 12, count 25.
- `byte[+96]` correction: in `sub_10A9420` and `sub_10A93C0` the flag is **`byte[wrapper+0x60]`** (`cmp byte ptr [esi+60h],0`), not `FleetSaveGameData+96`. When non-zero: `sub_447E70(dword_2ABEAE4, 1, 2, 1)` + `sub_A014A0(wrapper, dword_4DE6B20, 0)`; when zero: `sub_447E70(dword_2ABEAE4, 2, 2, 1)` only. It gates a UI-message fire / telemetry variant, **not** the save write (the `sub_1801550` call is unconditional in both helpers).

### 4.2 Second writer path at `0x14A1E00` region (CONFIRMED static code; caller head not IDA-named)
Disasm `0x14A1E81..0x14A1EFA` (function ending at `0x14A1EFA`; `lookup_funcs(0x14A1E00)` = NOT_FN, valid code with frame at `0x14A1E41..` using `[ebp-4]`, epilogue `mov esp,ebp; pop ebp; retn`):
- `edi = sub_A0EB80(*(dword_4DD5EDC+4))`; `sub_A38E50(edi,0,0,0)` / `sub_A38E50(edi,3,0,0)` gate; reads `code = [obj+0xB0]` (obj = esi; `ebx = esi+0xB0`);
- `code == -2` → skip; `code == -1` → fires `sub_A014A0(esi, dword_4DF92D0, 0)`; else:
  - `esi_q = code / 3` (`imul 0x55555556` magic), `edi_r = code % 3`;
  - `if (sub_1A1D0E0(ebx, esi_q, edi_r))` → `sub_10A93C0(ebx+8, esi_q, edi_r, -1)`.
- → **records are also generated from a stored `code = class*3 + tier` (sentinels `-1`, `-2`)**, and `sub_10A93C0`'s wrapper object is `ebx+8` (so its `[+0x374]` points to the fleet-data base). This is a **second writer to the same fleet ring** (encoding family 2; family 3 = `sub_10A9420` class/tier; family 4 = online `(class<<4)|tier` in `sub_1050F20`).
- New function starts at `0x14A1F00`: bytes `55 8B EC 51 56 8B 35 70 1F AC 02 57 8B F9 E8 2D …` (`push ebp; mov ebp,esp; push ecx; push esi; mov esi,dword_2AC1F70; push edi; mov edi,ecx; call sub_1A1D040…`) — another method of the same fleet component class (fleet object lookup); not decompiled.

---

## 5. Target 5 — remaining `BoardingConditionEvent` consumers / growth concept

- `sub_1CB0030` (`0x1CB0030..0x1CB0235`, size `0x205`; only caller of `sub_1C86560` at `0x1CB0131`): `v9 = *(entObj+0x8C8)` (`*(v7[5]...)`); requires `*(v9+2292)` NavalManager; loops entities in array `*(v9+1000)` count `word[v9+1006]` stride `208`; filters each candidate `v11`: `!byte[a6+120] || v23 != v11` (exclude self), `!byte[a6+121] || sub_1C6BE00(v11,&pos)`, `!byte[a6+123] || sub_1C86560(v11, v19)` (condition-id waiter), `!byte[a6+122] || sub_1CA9B70(v11)`, `!byte[a6+124] || ((o=sub_FB3220(v11,0)) && byte[o+929])`; on match takes ref at `v11[12].m128_i32[2]` and calls `sub_4364F0(&ref,0)`. Returns result struct. **No fleet/captain write.**
- `sub_1479B70` / `sub_1481670` / `sub_1468760` unchanged from prior report: only compares `*(event+8) == *(owner+44)` and sets `byte[owner+16]=1`.
- **Native "captain returns" / growth concept:** no class descriptor or string named Nemesis/Captain-return in SP string cache (7 hits for the regex = `"The Revenge"`, `"FullyUpgradedPlayerShipDurangoEvent"`, `SuperShip{One,Two,Four}EscalationSettings`, `"EscalationSettings"`, `"SuperShipEscalation"` — super-ship escalation settings, not captain persistence). No property/key found. **Concept UNPROVEN/absent in located code + string cache only.**
- **SP-only scope (MP):** MP session `navalfleet_mp` still open. `entity_query(kind="strings", regex="FleetSaveGameData|FleetOnlineCreateBoat|BoardingConditionEvent|Seize|Nemesis|Captain", count=20)` → `data: []`, `total: 0`, `error: null` (MP string cache). Prior run (same day) additionally did raw-byte `find_bytes` on MP for `FleetSaveGameData`, `FleetOnlineCreateBoat`, `BoardingConditionEvent`, `Seize`, `FleetProtocol` = 0/5 matches (cited from `NAVAL-FLEET-SEAM.md` §5; not re-run this pass). METHOD: IDA MP string cache query (+ prior raw bytes); COVERED: MP IDB strings, not MP `.forge`; NAMES: the 6 regex alternatives; SP-only conclusion stands for covered scope.

---

## 6. Target 6 — undefined-band / "Not a function" notes

- `0x12F5120` (`NOT_FN`, bytes `55 8B EC 8B 45 0C 8B 08 51 8B 4D 08 E8 8F 95 FF FF 5D C3`; wrapper calling `sub_12EE6C0`) and `0x12F5110` (`NOT_FN`, thunk `jmp loc_12EE580`) — valid code; also appear as pointer-table entries `0x290FD2C` / `0x290FC50`.
- `0x14A1E00` region (`NOT_FN`): valid function body ending `0x14A1EFA` (`… mov esp,ebp; pop ebp; retn`), tail-call site `0x14A1EEF` to `sub_10A93C0`; head before `0x14A1E41` not resolved (next action).
- `0x14A1F00` bytes `55 8B EC 51 56 8B 35 70 1F AC 02 …` valid prologue.
- `0x1A510A0` (`NOT_FN`): `55 8B EC 83 EC 14 53 56 57 8B F1 …` valid `FleetManager` ctor.
- `0x1A23420` (`NOT_FN` at `0x1A23434`): `55 8B EC 8B 45 08 8B 48 0C 80 B9 F8 03 00 00 00 74 3F …` valid code (field `+0x3F8` flag check, unrelated class).
- `0x1A5C2F0` region (`NOT_FN`): valid ctor body zeroing many fields at `+3B4..+41C` of some 0x4xx-byte object (not the fleet ring; `+3F0` here is just a zeroed field).
- `sub_1302B30` / `sub_13065D0` / `sub_130CF80` / `sub_1050F20` have no `55 8B EC` prologue; prologue validation must use `get_bytes`+`disasm`+xref/IDA-context, never `lookup_funcs` alone.

---

## 7. Proven chain (closure)

```
[CONFIRMED static]
sub_12FEB00  token "Seize" (context object; token writer still BLOCKED)
  └─ sub_12FEA00:
       v6 = sub_5200C0(entityId, off_28BD6EC)        ; ship component
       v8 = sub_FB3220(entityId, 0)                  ; ship object
       R  = sub_66B7C0(dword_2AC1F70, off_2A6E94C)   ; fleet object (key via sub_1A1D040)
       gate: v6 && v8 && R != 0
       └─ sub_10A9420(R+8, a2=[ctx+0x3C8], a3=*(v6+0x10) float, a4=*(v8+0x164)):
            a2 = ship type (6-bit) written at 0x12FD4E9 by sub_12FD2E0 = sub_11AA850(ent2)
            class = {2,13}->1, {3,14,16}->2, {4,12}->3, {6,8,9,10,11,15}->4, else 0
            tier  = thresholds on a3: 8/11 -> 0/1/2 ; 20/25 ; 29/39 ; 48/60
            └─ ecx=[R+8+0x374]+0x3F0 (= FleetSaveGameData object, equality to R+0x3F0 UNPROVEN)
                 sub_1801550(class, tier, a4):
                   [ecx+412+12*idx] = {class, tier, a4}; [ecx+404]++ (cap 25);
                   [ecx+408] = (idx+1) % 25
            ├─ sub_447E70(dword_2ABEAE4, byte[R+8+0x60]?1:2, 2, 1)
            └─ if byte[R+8+0x60]: sub_A014A0(R+8, dword_4DE6B20, 0)   ; UI message
       └─ event = sub_12EBA50(): +8=19, +12=ref(ctx+0xD4); sub_649FE0(event, sub_128C890())
            -> BoardingConditionEvent -> condition-waiter listener (byte[waiter+16]=1 only)

FleetSaveGameData save trio (table 0x26F94FC/500/504):
  sub_1801370 reader: registers "FleetSaveGameData" (0x26F7F08, id 1590454877);
     100 dwords +4, +404, +408, 25x12 @+412
  sub_180F0A0 writer: 100 dwords -> stream, +404, +408, 25 x sub_9FBBE0(off_2A0A3A8[0], ..., 12)
  sub_180F190 clone:  v4=sub_A38120(off_2A0A3AC); copy 100 dwords/+404/+408;
                     25 x sub_A275C0(off_2A0A3A8[0], v4+412, this+412, a3, 12, 25)
  record descriptor off_2A0A3A8[0] = 0x02A0C838; stride 12; count 25

Second writer family (fleet op/load, function around 0x14A1E00; 0x14A1EEF):
  code=[obj+0xB0]; -2 skip; -1 -> sub_A014A0(obj, dword_4DF92D0,0);
  else class=code/3, tier=code%3 (magic 0x55555556); if sub_1A1D0E0(obj+0xB0, class, tier):
       sub_10A93C0(obj+0xB8, class, tier, -1) -> sub_1801550([obj+0xB8+0x374]+0x3F0, ...)
Third writer family: sub_1050F20 (online "FleetOnlineCreateBoatOperation::OnFailure"):
       sub_1801550(R+0x3F0, packed>>4, packed&0xF, *(this+0x1C))
```

**Is there a proven "captain identity" or "bigger fleet/skills/weapons" state?** No. Proven: per-Seize append of a boat record `{class 1..4, tier 0..2, arg}` to a persisted 25-slot fleet roster (cap 25, ring overwrite when index wraps) and two other writers to the same roster. Not proven: captain entity/key, per-captain growth, skill/weapon fields, encounter/spawn consumption of roster records, ship removal ordering around the append (no remove call in `sub_12FEA00`; removal not located anywhere in this path).

---

## 8. Ranked risks / BLOCKED links (exact missing proofs)

1. **Fleet base-equality gap (`[R+8+0x374] == R` or `!=`):** `sub_1050F20` calls `sub_1801550(R+0x3F0, ...)`; `sub_10A9420`/`sub_10A93C0` call `sub_1801550([wrapper+0x374]+0x3F0, ...)`. If they differ, the Seize path writes a different object than the fleet-save instance. **Missing proof:** decompile `sub_1A57A60` (only non-registration user of token `0x2A6E94C`, at `0x1A57A6C`) and/or `sub_1A1D0E0`; find write to `[R+8+0x374]` (use uncapped pattern scan/pointer tracking; do not rely on truncated find_bytes).
2. **`ctx+16` token writer BLOCKED:** means “who chose Seize” and whether a mod can inject/force a decision is unproven. Raw-pointer table `0x290FC50`/`0x290FD2C` containing `sub_12F5110`/`sub_12F5120` has no explicit xref; base/consumer not found. `ctx+635` skip-decision path and `sub_12EE6C0` "Sink" text rewrite add writer families.
3. **No captain identity/growth schema:** no captain object/key/skill/weapon fields; only `{class, tier, arg}` records and a 100-dword unknown block in `FleetSaveGameData`. A "Nemesis" feature must either define its own identity layer (not native) or first find a captain/encounter schema in unexamined `FleetManager`/`GcLFleetManager`/`sub_1A57A60` code.
4. **Roster consumers / spawn mapping unproven:** `FleetManager` vtable `off_2717300`, `GcLFleetManager` vtable `0x26A8B38` slots and `sub_1A57A60`/`sub_1A1D0E0` not decompiled; whether offline SP UI/metagame reads the 25-slot roster (or requires online services) is unknown.
5. **Mutation safety / HostAnchorProof not met:** calling `sub_10A9420`/`sub_10A93C0`/`sub_1801550` requires valid `R`, wrapper `R+8`, `[+0x374]`, owning thread, and possibly live entity handles (`ctx+0xD4` etc.); direct calls from a mod thread without these = arbitrary write (`+404/+408/+412`). No oracle card until (1)+(2) and roster consumer proof; read-only save observations only.
6. **Absence/name-search limits:** concept string search covered only SP IDB strings cache; no `.forge`/localization or script/data-table scan for "captain/nemesis"; MP absence covered string cache (+ prior raw bytes) only.
7. **Undefined-band false negatives:** `0x14A1E00` head, `0x1A510A0`, `0x12F5120`/`0x12F5110`, `0x1A23420`, `0x1A5C2F0` are valid code not named by IDA; prologue `55 8B EC` is not universal (`sub_1302B30`, `sub_13065D0`, `sub_130CF80`, `sub_1050F20` lack it).

---

## 9. Minimal frozen-oracle-card shape (only after BLOCKED items 1+2 close)

Do **not** freeze yet; when the `+0x374` equality and `ctx+16` writer are proven, a minimal `N-NAV-1` shape derived from this seam:
- **Preconditions (freeze before run):** controlled SP sea save hash, `.ini` hash, card ID; known captured-ship archetype (`sub_11AA850` type value) and known `*(component+0x10)` float bucket; fleet roster snapshot read via save-file diff (count `+404`, index `+408`, records `+412`); flag-OFF vanilla control.
- **Signals (external, game-visible + save-file):** after boarding and choosing the `"Seize"` option: fleet save count `+404` increments by exactly 1; appended 12-byte record equals expected `{class, tier, arg}` for that archetype/float bucket; `index +408` advances mod 25; `Free`/`Sink` runs leave count/records unchanged; save → quit → reload → records identical (round-trip via `sub_180F0A0`/`sub_1801370`); no ship-removal-before-record ordering violation; at 25 boats behaviour matches ring overwrite (count stays 25, index wraps) — do not call it "bigger fleet" beyond 25.
- **PASS:** persistent roster append with expected class/tier on Seize, unchanged on other options, clean save/load, no duplicates per encounter, externally confirmed, no crash.
- **FAIL:** record not persisted / wrong class-tier / count or index corruption / append on non-Seize / wrong object written (+0x374≠R) / crash / dual authority (sidecar + engine writes to same roster).
- **Explicitly out of scope until separately proven:** captain identity, skills/weapons, bigger-ship growth, encounter/spawn mapping from roster, Nemesis "captain returns".

---

## 10. Next static actions (minimal, ordered)

1. Decompile `sub_1A57A60` (`0x1A57A60`, 0x99A; refs `off_2A6E94C` at `0x1A57A6C`, calls `sub_66B7C0`?) and `sub_1A1D0E0`; find the write to `[wrapper+0x374]` (pattern `89 ?? 74 03 00 00` full list; or xref field via pointer arithmetic) → prove `[R+8+0x374]==R`.
2. Locate `ctx+16` token writer: find writer of `[ctx+0x10]` / producer of the 72-byte option record; find references to pointer-table base(s) around `0x290FB80–0x290FE00` (containing `sub_12F5110`/`sub_12F5120`) via raw pointer/LEA scans; identify caller of the `sub_12F5120` wrapper.
3. Decompile `0x14A1E00`-ending function (head before `0x14A1E41`; caller `0x14A1F00` is the fleet lookup method) and `sub_1A1D0E0`; identify what sets `[obj+0xB0]` (`code=class*3+tier`) and whether that is the fleet UI/save-load reconstruction of boat records (encoding family 2 ↔ family 1 mapping).
4. Decompile `FleetManager` (`loc_1A510A0`, vtable `off_2717300`) and `GcLFleetManager` (vtable `0x26A8B38` slots, esp. `0x128BEC0`, `0x1A75160`, `0x1284760`, `0x127F460`, `0x669BB0`, `0x6537B0`, `0x648E50`, `0x422EB0`, `0x128C280`, `0x1284AA0`): find roster read/save binding, any upgrade/spawn API, and whether any class references `FleetSaveGameData` (`0x26F7F08`) or the `+0x3F0` object besides the save trio.
5. Optional: decompile `sub_1A1D0E0` callers / `sub_136...` config table `sub_138F020(*(dword_4DE6D48+0x844), shiptype)` to confirm ship-type enum semantics (class 1..4) and threshold field `*(component+0x10)`; verify `sub_1050F20` `+0x3F0` vs wrapper `[+0x374]+0x3F0` on the same object.
6. Keep any live/hook work blocked; no writes to `+404/+408/+412` without HostAnchorProof and read-only observation card first.
