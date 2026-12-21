# CONTRACT-UI-SEAM — AC4 static IDA proof pass for the pigeon-coop / assassin-contract UI seam

**STATUS:** DONE (static proof pass complete; flow **UNPROVEN** at explicit missing edges)
**TASK:** NATIVE-P1-CONTRACT — per `projects\ac4-living-caribbean\work\phase5\re\NATIVE-ARCH-PLAN.md` §2 P1 / §6.2 (the plan file is under `projects\ac4-living-caribbean\...`, not `work\phase5\re\`).
**METHOD / SESSION:** IDA MCP `idb_open` on `D:\AC4-RE\ida\AC4BFSP.exe.i64` → session **`6d0929da`** (`prefer_headless`, `run_auto_analysis=false`, `init_hexrays=true`, TTL 1800); every `ida.*` call passed `database="6d0929da"`. Closed at end with `idb_close(save:false)` → `{success:true, saved:null}`. **No writes, no `define_func`, no rename/patch/save, no game launch/install/screen input, no source/build/frozen-doc edits.** Only this file was written.
**NON-EMPTY TOOL PROOF:** same session returned non-zero results for `xrefs_to` (e.g. `0x026C0D84`→1, `0x026C06A8`→1, `0x029D4F70`→1, `0x029B12D8`→1), `get_bytes`, `get_string`, `find_bytes` (e.g. `88 67 68 02`→1), `find`/immediate, `analyze_function`, `decompile` (e.g. `sub_17CA4E0`, 222 lines), `lookup_funcs`.
**KB CROSS-CHECK:** layout of the 0x60-byte class descriptor used here (name at +0x0C, base id +0x10, id +0x14 = CRC32(name), size +0x18, +0x2C `0x7FFF7FFF`, factory +0x30, +0x4C `0x014E52F0`, +0x50 `0x00A27040`) matches the verified layout in `work\phase5\re\HUD-DISPATCH-SEAM.md` §3.1 (checked against `HudMessageEventSeed` descriptor `0x0289DDC8` in this session, bytes equal).

---

## BOTTOM LINE — native "infinite contracts" UI

**UNPROVEN / LEAD ONLY.** There is a real named pigeon event pair (`ShowPigeonCoopMenuEventSeed` / `ShowPigeonCoopMenuEvent`) with static descriptors, factories, vtables and an event builder, and there are real contract menu-operator classes (`AssassinContractMenuOperator`, `NavalContractMenuOperator`). But the required chain **interact → cutscene/menu → dynamic offer → accept/reject** is **broken at the first call edge**: no code path that emits the pigeon event, no handler/listener, no cutscene/menu call, no binding of the contract menu-operator class to the pigeon event or contract data, and no proven accept/reject outcome callback. A generic offer-dialog builder (`sub_17CA4E0`) with accept/decline placeholder strings exists as an **injectable dynamic-offer lead**, but it is not linked to pigeon/contract data and its accept/decline outcome path is not located. Claiming native infinite contracts needs further static proof (and a new oracle card `N-CON-1` construction); it is not deliverable from this evidence.

---

## 0. Explicit missing call edge (stop point, per step 7)

- `xrefs_to(0x02686788 "ShowPigeonCoopMenuEventSeed")` = **0**; `xrefs_to(0x026867A4 "ShowPigeonCoopMenuEvent")` = **0**.
- The strings are referenced only as raw data pointers inside 0x60-byte event descriptors (`0x0289C634` → `0x026867A4`; `0x0289C694` → `0x02686788`); IDA has not typed these as references (`xrefs_to` on the name strings = 0).
- Event descriptor bases `0x0289C628` / `0x0289C688` have only data refs from the descriptor list `0x02897190` / `0x02897194`. No code xref.
- The only code linked to the pair is the event builder `sub_FD2BC0` (uses `off_2897190` = that descriptor list). Who calls the builder / who creates the seed / who fires the event is **not located**.
- **First missing edge: trigger/interaction → emission of `ShowPigeonCoopMenuEventSeed`/`ShowPigeonCoopMenuEvent`.**
- **Second missing edge: event dispatch → listener/handler → cutscene/menu.**
- **Third missing edge: contract menu operator → offer data → accept/reject outcome (mission accepted / none).**

---

## 1. Pigeon-coop event strings, descriptors, payload, factories (step 1)

### 1.1 Strings and descriptor rows (CONFIRMED static bytes)
| item | VA | value / bytes |
|---|---|---|
| Event name string | `0x02686788` | `get_string` = `ShowPigeonCoopMenuEventSeed` (`.rdata`) |
| Event name string | `0x026867A4` | `get_string` = `ShowPigeonCoopMenuEvent` (`.rdata`) |
| Event descriptor | `0x0289C628` | 0x60-byte record; `+0x0C=0x026867A4`, `+0x10=0xF89B9074` base id, `+0x14=0x9ED1F5B0` id = **CRC32("ShowPigeonCoopMenuEvent")**, `+0x18=0x08` size, `+0x1C=0x08`, `+0x2C=0x7FFF7FFF`, `+0x30=0x00FD2B70` factory, `+0x4C=0x014E52F0`, `+0x50=0x00A27040`, `+0x54=0`, `+0x58=4` |
| Seed descriptor | `0x0289C688` | `+0x0C=0x02686788`, `+0x10=0x3AE012B2` base id, `+0x14=0xC55CF984` id = **CRC32("ShowPigeonCoopMenuEventSeed")**, `+0x18=0x14` size, `+0x1C=0`, `+0x2C=0x7FFF7FFF`, `+0x30=0x00FD2BF0` factory, `+0x4C=0x014E52F0`, `+0x50=0x00A27040`, `+0x54=0`, `+0x58=4` |
| Descriptor list refs | `0x02897190`, `0x02897194` | data pointers to `0x0289C628` and `0x0289C688` |

- CRC32s computed independently in-session: `zlib.crc32`-equivalent in JS → `0x9ED1F5B0`, `0xC55CF984` (match +0x14 exactly).
- `find_bytes(["88 67 68 02","A4 67 68 02"])` → `0x0289C694` and `0x0289C634` (n=1 each). `xrefs_to` on descriptors: `0x0289C628`→1 data (`0x02897190`), `0x0289C688`→1 data (`0x02897194`).

### 1.2 Event payload layout (CONFIRMED static code shape)
- `ShowPigeonCoopMenuEvent` factories `sub_FD9FC0` and `sub_FEA3D0` (xrefs to vtable `off_2688434`; decompiled):
  - `sub_FD9FC0`: allocates 8 bytes (`sub_A085B0(8,4,...)` + `sub_4061F0(8,4,...)`), calls `sub_5F0190`, writes `*obj = &off_2688434` at `0xFD9FED`, stores object at `*(this+1)`.
  - `sub_FEA3D0`: allocates 8 bytes, writes `*obj = &off_2688434`; reads `v5 = *(this+1)` (a ref-counted shared pointer), `InterlockedExchangeAdd(v5+4, 1)`, stores into `obj+4` (`v4+1`), decrements old refcount. **Event layout: `+0x00` vftable `0x02688434`; `+0x04` ref-counted pointer (payload handle) copied from the seed-side object; total size 8.**
  - Event ctor bytes at `0x00FD2B70`: `55 8B EC 56 8B 75 08 8B CE E8 12 D6 61 FF C7 06 34 84 68 02 5E 5D C3` (sets vtable `0x02688434`; local mirror of base call); dtor `sub_FD2B90` (size `0x27`, vtable `0x02688434`, base `sub_5F01B0`, optional delete).
- `ShowPigeonCoopMenuEventSeed` (size implied 0x14, descriptor says 0x14):
  - ctor bytes at `0x00FD2BF0`: `55 8B EC 56 8B 75 08 8B CE E8 02 29 76 FF C7 06 5C 84 68 02 5E 5D C3` (sets vtable `0x0268845C`; calls base `sub_...`; **does not initialise any other field in the bytes shown**). dtor `sub_FD2C10` (size `0x27`, vtable `0x0268845C`, base `sub_73E520`).
  - **Seed fields beyond `+0x00` vftable are UNPROVEN** (not written by the ctor; would need writers/builders to map the remaining `0x10` bytes).
- Event builder `sub_FD2BC0` (decompiled):
  ```
  int __stdcall sub_FD2BC0(int a1, int a2) {
      v2 = sub_A38120((int)off_2897190, a1);
      sub_7CC4E0(v2, a2);
      return v2;
  }
  ```
  `off_2897190` is the descriptor list holding `[0x0289C628, 0x0289C688]`. Bytes at `0x02688440` contain `0x00FD2BC0` (inside the `off_2688434` block; role as virtual event builder is inferred from code shape, callers not traced). **LEAD ONLY** for dispatch.

### 1.3 Trigger / handler / cutscene / menu call
- **UNPROVEN / NOT FOUND.** No interaction trigger, no cutscene call, no menu call, no event listener/dispatcher located (`xrefs_to` name strings = 0; descriptor bases only data-referenced from descriptor list; `sub_FD2BC0` callers not traced).
- **NEGATIVE evidence (METHOD / COVERED / NAMES):**
  - METHOD: `xrefs_to` over whole IDB on `0x02686788`, `0x026867A4`, `0x0289C628`, `0x0289C688`; `find_bytes` over loaded image for LE pointers `88 67 68 02`, `A4 67 68 02`; `entity_query(strings, regex "(?i)pigeon")` → total 2 (the same two strings).
  - COVERED: SP IDB session `6d0929da` only. MP binary (`AC4BFMP.exe.i64`) **NOT COVERED**. `.forge` plaintext localization **NOT RECOVERED** (see §6).
  - NAMES: `ShowPigeonCoopMenuEventSeed`, `ShowPigeonCoopMenuEvent`, `pigeon`, `coop`, `PigeonCoop` (strings cache only has the two event strings; hash-dictionary names in `kb-inventory.md`/`NEGATIVE-EVIDENCE.md` are dictionary-only, not in this IDB string cache).

---

## 2. `AssassinContractMenuOperator` discrepancy resolved (step 2)

All three addresses are **different objects of different kinds**; KB and recon addresses are consistent, not the same VA:

| VA | kind (verified) | bytes / evidence |
|---|---|---|
| `0x026D7D50` | **string** `.rdata` | `get_string` = `AssassinContractMenuOperator`; `lookup_funcs` = `Not a function`; `xrefs_to` = 0; pointer found only at `0x029B12E4` (= descriptor `0x029B12D8` + 0x0C) |
| `0x026D7D2C` | **string** `.rdata` | `get_string` = `AssassinContractMenuOperatorData`; `lookup_funcs` = `Not a function`; `xrefs_to` = 0; pointer found only at `0x029B1364` (= descriptor `0x029B1358` + 0x0C) |
| `0x029B12D8` | **class descriptor base (data, 0x60 bytes)** | `get_string` = `No string at address`; `lookup_funcs` = `Not a function`; `xrefs_to` = 1 data (`0x029AA8BC`); bytes below |

### 2.1 Descriptor `0x029B12D8` (CONFIRMED static bytes)
- `+0x00 = 0x029AA8C0` (class-info/base-descriptor pointer; `xrefs_to 0x029AA8C0` = 2 data: `0x029AA940`, `0x029B12D8`)
- `+0x04 = 0`, `+0x08 = 0`
- `+0x0C = 0x026D7D50` (`AssassinContractMenuOperator`)
- `+0x10 = 0x3A4FAB15` (base id)
- `+0x14 = 0xB2443FA3` = **CRC32("AssassinContractMenuOperator")**
- `+0x18 = 0xBC` (size)
- `+0x2C = 0x7FFF7FFF`
- `+0x30 = 0x015EEE30` factory; `+0x4C = 0x014E52F0`; `+0x50 = 0x00A27040`; `+0x54 = 4`; `+0x58 = 4`
- **KB descriptor `0x029B12D8` is the class descriptor; recon `0x026D7D50` is its class-name string.** Both denote `AssassinContractMenuOperator`.

### 2.2 Data-class descriptor `0x029B1358` (CONFIRMED static bytes)
- `+0x00 = 0x029B1338`, `+0x04 = 0`, `+0x08 = 0`, `+0x0C = 0x026D7D2C` (`AssassinContractMenuOperatorData`), `+0x10 = 0x0EC6C309`, `+0x14 = 0xCC5210BA` = **CRC32("AssassinContractMenuOperatorData")**, `+0x18 = 0x58`, `+0x2C = 0x7FFF7FFF`, `+0x30 = 0x015E1BD0`, `+0x4C = 0x014E52F0`, `+0x50 = 0x00A27040`, `+0x54 = 1`, `+0x58 = 8`.

### 2.3 What code exists for it (CONFIRMED static bytes; runtime role UNPROVEN)
- Factory `0x015EEE30`: bytes `55 8B EC 8B 4D 08 5D E9 34 2D FF FF` = thunk (`mov ecx,[ebp+8]; jmp 0x015E1B70`); `xrefs_to` = 0 (only descriptor pointer). Target `0x015E1B70` is a ctor (bytes `56 57 8B F1 E8 ...`), writes `[esi]=0x026D98C8` at `0x015E1B7C` (`c7 06 c8 98 6d 02`).
- Operator vtable `0x026D98C8` (`xrefs_to` = 2 data: dtor `sub_15D82E0` at `0x015D82EC`, ctor at `0x015E1B7C`); 19 slots (`0x026D98C8..0x026D9910`): `0x015D82E0, 0x009F0AB0, 0x015C47E0, 0x015CB7F0, 0x01243A70, 0x015C4840, 0x006C7780, 0x01943790, 0x01243A70, 0x01243A70, 0x0169EB60, 0x01243A70, 0x006C7780, 0x017591A0, 0x006C7780, 0x015EEE40, 0x015EEEC0, 0x015C4850, 0x00A02B10`. Decompiled shapes: `0x015C47E0`/`0x015CB7F0` = stream read/write (serializer/builder using `off_29AA8BC`), `0x015C4840` = `return off_29AA8BC` getter, `0x015EEE40`/`0x015EEEC0` = condition/fill (sub_1B6D840(a4+80,...), fills 4 dwords), `0x015C4850` = `sub_777360(sub_6E5470())`, `0x00A02B10` = `return 1`, `0x01943790` = calls virtual `+28` on 4 sub-objects then `sub_5955D0`. **No accept/reject/mission outcome call found.**
- Data factory `0x015E1BD0` is a ctor directly (bytes `55 8B EC 56 8B 75 08 8B CE E8 ... C7 06 14 99 6D 02 C7 46 50 8C 5F DD 04 5E 5D C3`) → writes vtable `0x026D9914` at `0x015E1BDE` and `[esi+0x50]=0x04DD5F8C`. Data vtable `0x026D9914` (`xrefs_to` = 2: dtor `0x015D8340` at `0x015D834A`, ctor at `0x015E1BDE`); dtor `0x015D8340` decompiled (releases `*(this+20)`, calls `sub_5A9CB0`).
- **CAVEAT:** factories/ctors are not defined functions in IDB (`lookup_funcs` → `Not a function`); proof above is raw bytes + prologue/size only, exactly as required (no `define_func`). They are real code entries referenced by descriptors; their invocation by the class registry is not traced.

---

## 3. `MenuManager` / `MenuManagerAddon` + slots 2 / 14 / 23 (step 3)

### 3.1 Descriptors (CONFIRMED static bytes)
| class | desc VA | name (+0x0C) | base id (+0x10) | id (+0x14) | size (+0x18) | factory (+0x30) |
|---|---|---|---|---|---|---|
| `MenuManager` | `0x028A8048` | `0x0268A748` | `0xEED18A51` | `0x99712CA9` = CRC32("MenuManager") | `0xC50` | `0x01040A30` |
| `MenuManagerAddon` | `0x02A71D60` | `0x02714488` | `0x9832F85D` | `0x7227602E` = CRC32("MenuManagerAddon") | `0x24` | `0x01A54F90` |

- `xrefs_to(0x0268A748)` = 0; `xrefs_to(0x02714488)` = 0; LE pointer scan found names at `0x028A8054` and `0x02A71D6C` respectively.
- MenuManager `+0x00=0x028A7768`, `+0x04=0x028A44D0` (pointer list), `+0x2C=0x7FFF7FFF`, `+0x4C=0x014E52F0`, `+0x50=0x00A27040`, `+0x54=0x00010047`, `+0x58=8`.
- MenuManagerAddon `+0x00=0x02A6F210`, `+0x2C=0x7FFF7FFF`, `+0x4C=0x014E52F0`, `+0x50=0x00A27040`, `+0x54=3`, `+0x58=4`.
- `kb-inventory.md` M13-001 independently gives MenuManager `ci 0x028A8048, vt 0x0268D2E8, size 0xC50, factory 0x01040A30` — matches.

### 3.2 Vtable and slot registration (CONFIRMED static bytes)
- Factory `0x01040A30` bytes `55 8B EC 8B 4D 08 5D E9 64 F3 FF FF` = thunk → `0x0103FDA0`.
- Ctor `0x0103FDA0` bytes `55 8B EC 83 EC 08 53 56 57 8B F1 E8 10 58 5F FF ... C7 06 E8 D2 68 02 ...` writes `[esi]=0x0268D2E8` at `0x0103FDB2`. `xrefs_to(0x0268D2E8)` = 2 data (`0x0103EF6C` in `sub_103EF60` size 0x719, and `0x0103FDB2`).
- **MenuManager vtable = `0x0268D2E8`; 24 slots (0..23), ending at `0x0268D348` (UTF-16 "Abort Boarding" begins there).** Slots:
  `0:0x01040300, 1:0x009F0AB0, 2:0x01037810, 3:0x01040A40, 4:0x01243A70, 5:0x00FFF5B0, 6:0x006C7780, 7:0x0100ECC0, 8:0x01243A70, 9:0x01243A70, 10:0x0169EB60, 11:0x01243A70, 12:0x006C7780, 13:0x017591A0, 14:0x01034AC0, 15:0x01426100, 16:0x01037E10, 17:0x01426100, 18:0x01426100, 19:0x01426100, 20:0x00FFF5C0, 21:0x01243A70, 22:0x01030CA0, 23:0x01030E70.`
- Slot addresses: slot 2 = `0x0268D2F0`; slot 14 = `0x0268D320`; slot 23 = `0x0268D344` (offsets +0x08/+0x38/+0x5C from vtable start).
- MenuManagerAddon factory `0x01A54F90` ctor bytes `55 8B EC 56 8B 75 08 8B CE E8 ... 6A 00 8D 4E 0C C7 06 C0 73 71 02 E8 ...` writes vtable `0x027173C0` at `0x01A54FA3` and constructs 3 sub-objects at `+0x0C/+0x14/+0x1C`; `xrefs_to(0x027173C0)` = 2 data (`0x01A4AB49`, `0x01A54FA3`). **No link found from MenuManagerAddon to pigeon/contract or to slots 2/14/23.**

### 3.3 Slot inspection (valid prologues; IDA functions; xrefs = vtable only)
| slot | VA / IDA fn | bytes at entry (prologue validation) | decompiled signature | observed behavior | xrefs_to |
|---|---|---|---|---|---|
| 2 | `0x01037810` `sub_1037810` (size `0x50C`) | `55 8B EC 83 EC 08 53 56 8B 75 08 57 56 8B F9 E8 ...` (push ebp; mov ebp,esp; sub esp,8; push ebx/esi; mov esi,[ebp+8]; push edi; push esi; mov edi,ecx; call) | `int __thiscall sub_1037810(int this, int a2)` | stream **deserializer/loader**: `sub_1426140(a2)`, then reads many fields via `sub_9FDBB0/9FDB00/9F88A0/40E330/100F680/9F55C0/9FC0B0/9FBBE0`, loops, `sub_105DDB0`, etc. | 1 data (`0x0268D2F0`) |
| 14 | `0x01034AC0` `sub_1034AC0` (size `0x1BB`) | `55 8B EC 83 EC 10 56 8B F1 8B 4D F8 ...` | `int __fastcall sub_1034AC0(int a1, int a2, int a3)` (this/object in a1=ecx) | **initializer/wiring**: stores `dword_4DE4D34=a1`; registers callbacks at `a1+2984..3060` (`sub_1712240`, `sub_11A3180`, `sub_1019070`, `sub_FFF690`, `sub_1031320`, `sub_1028260`, `sub_1028170` via `sub_7963D0`/`sub_65C570`), resolves `a1+8/+12/+20` via virtual `+120`/`+32`, `sub_101A310/101A370`, `sub_777350(a1+3012,...)`; returns `unknown_libname_6(a1+1056)` | 1 data (`0x0268D320`) |
| 23 | `0x01030E70` `sub_1030E70` (size `0x435`) | `55 8B EC 83 EC 40 53 56 57 8B F1 E8 ...` | `int __thiscall sub_1030E70(int this)` | **per-frame tick/update**: checks `sub_609670()/sub_60F440()`, calls `sub_1018DB0(this)`, updates time/state at `this+3088..3124` (`sub_1030CE0`, `sub_408D70`), then many UI/game calls (`sub_13481C0`, `sub_70E970`, etc.) | 1 data (`0x0268D344`) |

- **Verdict:** slot→MenuManager vtable membership and callback signatures are **CONFIRMED static**; the three functions are deserializer / initializer / update methods, **not** accept/reject or contract-offer callbacks. Their role in the pigeon-contract flow is **UNPROVEN** (no link to pigeon events, contract operators, or offer strings).

---

## 4. `ActionAssassinContractFail`, "Assassin Contract"/"Homestead", naval contracts, hashes (step 4)

### 4.1 `ActionAssassinContractFail` descriptor `0x029D4F70` (CONFIRMED static bytes)
- `+0x00=0x029D4F50` (class-info/base row), `+0x0C=0x026E21CC` (`ActionAssassinContractFail`), `+0x10=0xA02405B7`, `+0x14=0x0536E003` = **CRC32("ActionAssassinContractFail")**, `+0x18=0x24`, `+0x2C=0x7FFF7FFF`, `+0x30=0x016C51A0` factory, `+0x54=1`, `+0x58=4`.
- `xrefs_to(0x029D4F70)` = 1 data (`0x029CB164`); `xrefs_to(0x029D4F50)` = 2 data (`0x029CB160`, `0x029D4F70`). `0x029CB160`/`0x029CB164` are referenced from code by `sub_169C910` (returns `off_29CB164`), `sub_16A4E20` (serializer), `sub_16A4E60` (builder via `sub_A38120(off_29CB164,...)`), `sub_1A66EA0` (large class-registration routine). These are class-registration/stream helpers, not contract gameplay.
- Factory `0x016C51A0` ctor bytes `55 8B EC 56 8B 75 08 8B CE E8 22 2F 00 FF C7 06 40 55 6E 02 C7 46 20 8C 5F DD 04 5E 5D C3` → vtable `0x026E5540` at `0x016C51AE`, `[esi+0x20]=0x04DD5F8C`. `xrefs_to(0x026E5540)` = 2 data (dtor `sub_16B24D0` at `0x016B24DA`, ctor at `0x016C51AE`). Runtime execution of the action is **UNPROVEN**.

### 4.2 "Assassin Contract" `0x026C0D84` and "Homestead" `0x026C06A8`
- `xrefs_to(0x026C0D84)` = **1 data** at `0x0140E192` inside `sub_140E130` (size `0x271`). Decompiled `sub_140E130(void *a1)`: if `a1`, gets ObjectID via `HandleContainer_GetObjectID`, resolves object name (`sub_5F8100`/`sub_5F8320`), else prints `SQXX_OutOfMIssion`; then compares global buffer `byte_1E3E570` prefixes (`off_26BF4BC` 3 bytes, `"NGL_F"`, `"NGL_C"`, `"SS"`, `"TVN"`, `"NGL_U"`, `"MYS_"`, `"WRH_"`, `"RHP_"`, DLC prefixes …) and prints labels `"Assassin Contract"`, `"Naval Fort"`, `"Smugglers cave"`, `"Super Ship"`, `"Tavern"`, `"Underwater Shipwrecks"`, `"Mayan Steles"`, `"Warehouse"`, `"High Point"`, slave-event/plantation/slave-ship labels. **It is a world-object / category display-label formatter, not contract logic or menu.**
- `xrefs_to(0x026C06A8)` = **1 data** at `0x01406DC4` inside `sub_1406C70` (size `0x1C9`). Decompiled: `switch(a1)` enum→display-name; case 21 returns `"Homestead"` (case 0 `"Any"`, … 20 `"Haytham"`, 22 `"Drunk"`, 23 `"Naval"`, … 28 `"Vigilantes"`). **Enum display-name helper; not contract logic.**
- Both CONFIRMED static; neither links to pigeon events or offer UI.

### 4.3 Naval contract classes (descriptors CONFIRMED static; runtime flow UNPROVEN)
`xrefs_to` on all four name strings = 0; LE pointer scans locate them in 0x60-byte descriptors:
| class | desc VA | name VA | base id (+0x10) | id (+0x14) | size | factory (+0x30) |
|---|---|---|---|---|---|---|
| `NavalContractManager` | `0x02A7A078` | `0x02717E80` | `0xC62E24DD` | `0x9D73A3C5` = CRC32 | `0x7C` | `0x01AC5480` |
| `NavalContractData` | `0x02A7A018` | `0x02717E98` | `0x00000002` | `0x682ABB8F` = CRC32 | `0xA4` | `0x01A91FA0` |
| `NavalContractMenuOperator` | `0x02A403D8` | `0x027073B4` | `0x3A4FAB15` | `0x651C1868` = CRC32 | `0xBC` | `0x01956590` |
| `NavalContractMenuOperatorData` | `0x02A40458` | `0x02707394` | `0x0EC6C309` | `0x3AC9B9F3` = CRC32 | `0x58` | `0x019500D0` |
- Factories (bytes only; `lookup_funcs` Not a function): `0x01AC5480` thunk → `0x01ABF190` ctor writes vtable `0x0271A3B0` (also stores itself in global `dword_4E3775C`); `0x01A91FA0` ctor writes vtable `0x02719D74`, `[esi+4]=[esi+8]=0x04DD5F8C`, fields `+0x94=0xC8`, `+0x98=-1`, `+0x9C=0x04DD5F8C`, `+0xA0=0`; `0x01956590` thunk → `0x01950070` ctor writes vtable `0x02708590`; `0x019500D0` ctor writes vtable `0x027085DC` + `[esi+0x50]=0x04DD5F8C`. `NavalContractMenuOperator` vtable `0x02708590` has the same base-method shape as the assassin operator (slots 2/3 stream, slot 5 getter, slots 15/16 condition/fill, slot 17 `0x015C4850`, slot 18 `0x00A02B10`). **No accept/reject/outcome handler found.**

### 4.4 Hashes (CRC32 family confirmed)
- `0x89EC412E` = **CRC32("Pigeon")** (computed). `find_bytes("2E 41 EC 89")` → **1 match at `0x028D5324`**. Context: table of `(u32 id, u32 crc32)` pairs, e.g. `0x37→0xBBAB171F`, `0x38→0xCCAC2789`, … `0x3F→0x89EC412E` (Pigeon), `0x40→0x0FF786B5`, `0x41→0x455BA67E`, … `xrefs_to(0x028D5324)` = 0; `find(immediate, 0x89EC412E)` = 0. Role of this ID→CRC table is **UNPROVEN** (static bytes confirmed; not tied to pigeon coop/contract code).
- `0xD13E82A5` = **CRC32("AAE_InteractWithPigeonCoup")** (computed). `find_bytes("A5 82 3E D1")` → **0 matches**; `find(immediate, 0xD13E82A5)` → 0; literal `"AAE_InteractWithPigeonCoup"` absent from IDB string cache. **LEAD ONLY (hash-dictionary entry only; not found in SP IDB image bytes).**

---

## 5. Accept/reject callbacks, exposition/dialogue source, dynamic offer injection (step 5)

### 5.1 Offer/confirmation UI builder `sub_17CA4E0` (CONFIRMED static decompile; LEAD for injection)
- `sub_17CA4E0(unsigned int *this, unsigned int a2)`, size `0x601`, 222 decompiled lines. `*this = a2`; `switch(a2)`:
  - case 1: options/title use `"accept mission"`, `"Contract description goes here."`, `"decline mission"`, `"You can always come back to accept the mission later."`; title `"Assassination Contract"`; sets `*(this+8)=519390`, `*(this+3)=3`.
  - case 2: `"accept"` (id `282010`) / `"decline"` (id `282011`); sets `*(this+3)=1`.
  - case 3: `"continue"` (id `286062`); `*(this+3)=1`.
  - case 4: `"purchase"`, `"Upgrade description goes there."`, `"Decline description goes there."`, `"Do you want to upgrade ?"`; `*(this+3)=1`.
  - case 5: `"accept mission"`, `"Contract description goes here."`, `"decline mission"`, `"You can always come back to accept the mission later."`; title `"OASIS NOT SET IN CODE"`; `*(this+8)=519391`, `*(this+3)=1`.
- It uses helpers `sub_1BE5670`, `sub_1599620`, `sub_FAAA10`, `sub_FC4160`, `sub_407440`, `sub_80AC30` and `dword_2AC40F0`/`dword_2AC40F4` (UI/Flash string/menu registration).
- Hardcoded UTF-16 strings found at `0x026F5014..0x026F5210` (`get_bytes` decoded): `"Do you want to upgrade ?"`, `"Decline description goes there."`, `"Upgrade description goes there."`, `"purchase"`, `"continue"`, `"decline"`, `"accept"`, `"Assassination Contract"`, `"OASIS NOT SET IN CODE"`, `"You can always come back to accept the mission later."`, `"decline mission"`, `"Contract description goes here."` — **developer placeholders, NOT `.forge` localization**.
- Callers (`xrefs_to(0x017CA4E0)` = 2): (a) `0x0130D6E6` in `sub_130D6C0` (size `0xF6`): builds a 76-byte local struct via `sub_17BD3F0`, calls `sub_17CA4E0(v5, 2u)`, overwrites fields from `*(dword_4DE6D48+2116)`, calls `sub_FC4500(v5,0)`; thunk `sub_130DDC0` at `0x0130DDC0` (pointer in data table at `0x026ABC44`). (b) `0x012B22B4` in a tiny thunk at `0x012B22B0` (`55 8B EC 5D E9 ...` → jmp `sub_17CA4E0`); thunk pointer at `0x029F9470`.
- **No accept/reject outcome callback located:** `sub_17CA4E0` only builds UI state (option strings + numeric IDs); it does not call a contract manager or mission-accept API in its decompilation. Where option IDs `282010/282011/519390/519391` are dispatched is **UNPROVEN / deferred**. The source of the offer's exposition text is a caller-filled struct (`v5` from `sub_17BD3F0`/`sub_130D6C0`), not resolved to contract data (e.g. `AssassinContractData`/`AssassinContractManager` descriptors); **exposition/dialogue source = UNPROVEN**.

### 5.2 `sub_FA5B40` / `sub_FAC4F0` and 0x1C request path — role is generic request, NOT proven popup (CONFIRMED static code; contract role UNPROVEN)
- `sub_FF7100` (size `0x31`): `sub_5F0190(this); *this=&off_268A294; *(this+2)=-557781975; *(this+3)=-1; *(this+4)=0; sub_A062A0(0)`.
- `sub_FA2180` (size `0x98`): allocates **28 bytes (`0x1C`)** via `sub_418A80(28,4)`, calls `sub_FF7100(v0)`, appends `v1` to array `dword_2AC1FBC` (count `word_2AC1FC2`), returns it. So "0x1C" is the 28-byte generic request object size.
- `sub_FA5B40` (size `0x1E`): `v0 = sub_FA2180(); v0[2] = 880220762; ... return sub_649FE0(v0, sub_6E5470())`. (`880220762` = same id as `FleetMetagameFireComponent` in `kb-inventory.md`; `sub_FA5B40` is called from `sub_12B2210`, which also references `"FLEET_START"` and is reached via thunk `sub_12B2290` stored at data `0x026A83E4`.)
- `sub_FAC4F0` (size `0x15F`): creates another 28-byte request via `sub_FA2180`, sets `v0[2]=-466318343`, `v0[3]=2`, `v0[4]=-1035743008`, appends a UTF-16 string to its array, calls `sub_649FE0(...)`; called by `sub_1ABAF10` and `sub_1BB22F0` (×2). **No reference to pigeon/contract strings or descriptors.**
- **Verdict:** this is a generic request/queue system (28-byte objects with vtable `off_268A294`); it is **not** proven to be the pigeon/contract offer popup. Do not infer popup behavior from the prior 0x1C verification.

### 5.3 Injectable non-static/dynamic offer verdict
- **Can a non-static offer be displayed without rewriting static contract data?** **LEAD ONLY / partially proven display, outcome UNPROVEN.** A callable dynamic offer builder exists (`sub_17CA4E0`, invoked by `sub_130D6C0` with type 2); it accepts a caller-built struct and builds accept/decline/mission/purchase options. A mod could in principle call it with a constructed struct, but: (1) full `v5` struct layout/menu-registration semantics are only partly mapped; (2) no proven link from the pigeon-coop event/trigger or from `AssassinContractManager`/`AssassinContractMenuOperator` to this builder; (3) no proven accept/reject outcome dispatch (mission creation / decline) exists in the located code; (4) these strings are dev placeholders, and production localization path is unrecovered. Therefore dynamic offer display is a **lead**, not a proven injectable contract UI; rewriting static contract data is not proven avoidable.
- **Native "infinite contracts" UI verdict: UNPROVEN / LEAD ONLY.**

---

## 6. Bounded `.forge` localization text search (step 6)

**Tooling:** `projects\assassins-creed\bf-coop\tools\ac4_forge.py` (`AC4Forge`, forge v27) run via `C:\Users\Administrator\.ida-mcp\venv\Scripts\python.exe` (read-only).
**Exact coverage (bounded, no 26 GB scan, no hashing):**
- Game dir: `D:\SteamLibrary\steamapps\common\Assassin's Creed IV Black Flag` (62 `.forge` files, 26,267,041,952 bytes total).
- `DataPC.forge` (194,641,920 bytes; 265 index entries): read index; found localization entries #53..#118. Extracted/decompressed **only**:
  - entry #53 `LocalizationPackage_English_Subtitles` at file offset `0x6D7BBBD`, stored 283,336 B → entry payload decompressed **283,198 bytes**.
  - entry #61 `LocalizationPackage_English` at file offset `0x6F4B1C0`, stored 661,526 B → entry payload decompressed **760,165 bytes**.
  - **Total decompressed bytes searched: 1,043,363** (plus index metadata). No stored-payload bytes were hashed.
- Index-only reads (no content text search) of `DataPC_extra.forge` (320,438,272 B; 7,208 entries), `DataPC_patch.forge` (17,170,432 B; 56 entries; only `EnglishCredits` loc-like), `DataPC_TitleScreen.forge` (2,588,672 B; 2 entries). Other 58 forges (including DLC/multi) **NOT COVERED** for loc text.

**METHOD / COVERED / NAMES:**
- METHOD: after `read_file` decompression, raw byte search (ASCII lower + UTF-16LE) on the two entry payloads; also scanned printable ASCII runs and inner LZO magic `0x1004FA9957FBAA33`.
- COVERED: `DataPC.forge` entries #53 and #61 only (1,043,363 decompressed bytes). MP localization **NOT COVERED**.
- NAMES: `pigeon`, `coop`, `contract`, `accept`, `decline`, `reject`, `assassin contract`, `homestead`, `offer`, `mission`.
- **RESULT:** 0 matches for all terms in raw payload (both ASCII and UTF-16LE). Payloads are high-entropy encoded (entropy ~7.19 / 7.23; only header/name runs like `LocalizationPackage_English` are printable; no nested LZO magic found). So plaintext localization text is **not recoverable by raw bounded search**; decode format is **UNPROVEN/deferred**. Do not claim absence in shipped localization from this.
- Prior project evidence (not re-verified here): `projects\ac4-living-caribbean\work\phase5\re\NEGATIVE-EVIDENCE.md` line 62 records LOC-POS strings `"INTERACT with a pigeon coop to access Assassin contracts."` (0x0008612C), `"new contracts available in pigeon coops"` (0x0007D951), `"You may return to this pigeon coop later to accept this contract."` (0x00080724), `"assassin contract"` (0x00080722) from an earlier localization extraction. These support that shipped contract/pigeon text exists, but they are text only, not code/callback proof.

---

## Call graph (as far as proven)

```
[UNPROVEN] pigeon-coop interaction / trigger
      |
      X  MISSING EDGE (no code ref to names/descriptors/factories; no emitter found)
      v
ShowPigeonCoopMenuEventSeed (0x02686788) --descriptor 0x0289C688, id 0xC55CF984, size 0x14, factory 0x00FD2BF0
      |  (vtable 0x0268845C)
      v
ShowPigeonCoopMenuEvent (0x026867A4) --descriptor 0x0289C628, id 0x9ED1F5B0, size 0x08, factory 0x00FD2B70
      |  (vtable 0x02688434; +0x04 ref-counted pointer payload)
      |  event builder sub_FD2BC0 via off_2897190 -> [0x0289C628, 0x0289C688]  (callers UNPROVEN)
      X  MISSING EDGE: listener / dispatcher / handler / cutscene / menu call not found
      v
[UNPROVEN] native pigeon-coop menu or contract offer popup
      |
      X  MISSING EDGE: no link from ShowPigeonCoopMenuEvent to AssassinContractMenuOperator or contract data
      v
AssassinContractMenuOperator desc 0x029B12D8 -> factory 0x015EEE30 (thunk) -> 0x015E1B70 ctor -> vtable 0x026D98C8
AssassinContractMenuOperatorData desc 0x029B1358 -> factory 0x015E1BD0 -> Data vtable 0x026D9914
      X  MISSING EDGE: accept/reject outcome / mission creation not found in located code
      v
[UNPROVEN] mission accepted / no mission

Separate generic offer-dialog builder (LEAD ONLY):
sub_17CA4E0 (hardcoded UTF-16 accept/decline/mission/Assassination Contract strings; cases 1..5)
   <- direct call sub_130D6C0 (case 2, struct built by sub_17BD3F0)
   <- thunk 0x012B22B0 (pointer at 0x029F9470)
   X  no proven link to pigeon/contract descriptors or to accept/reject outcome dispatch

MenuManager desc 0x028A8048 -> factory 0x01040A30 (thunk) -> 0x0103FDA0 ctor -> vtable 0x0268D2E8
   slot 2 0x01037810 (deserializer), slot 14 0x01034AC0 (initializer), slot 23 0x01030E70 (tick)
   X  no proven link to pigeon/contract/offer flow
```

## Verified VAs / bytes quick table
| VA | what | proof |
|---|---|---|
| `0x02686788`, `0x026867A4` | strings `ShowPigeonCoopMenuEventSeed`, `ShowPigeonCoopMenuEvent` | `get_string`; `.rdata`; xrefs_to=0; LE pointer at `0x0289C694`/`0x0289C634` |
| `0x0289C628`, `0x0289C688` | event/seed descriptors | 0x60-byte records; names at +0x0C; CRC32 ids; factories `0xFD2B70`/`0xFD2BF0` |
| `0x00FD2B70`, `0x00FD2BF0` | event/seed ctors | bytes/prologue validated; write vtable `0x02688434`/`0x0268845C` |
| `0x00FD9FC0`, `0x00FEA3D0` | event factories | decompiled; allocate 8 B; set vtable; shared pointer at +4 |
| `0x00FD2B90`, `0x00FD2C10` | event/seed dtors | decompiled; xrefs to vtables |
| `0x00FD2BC0` | event builder using `off_2897190` | decompiled; bytes at `0x02688440` = `0x00FD2BC0` |
| `0x026D7D50`, `0x026D7D2C` | class-name strings | `get_string`; pointers at descriptors +0x0C |
| `0x029B12D8` | `AssassinContractMenuOperator` class descriptor | bytes; name+0x0C; id `0xB2443FA3`; factory `0x015EEE30` |
| `0x029B1358` | `AssassinContractMenuOperatorData` descriptor | id `0xCC5210BA`; factory `0x015E1BD0` |
| `0x015E1B70` / `0x026D98C8` | operator ctor / vtable | bytes `c7 06 c8 98 6d 02` at `0x15E1B7C`; xrefs_to=2 |
| `0x015E1BD0` / `0x026D9914` | Data ctor / vtable | bytes `c7 06 14 99 6d 02` at `0x15E1BDE`; xrefs_to=2 |
| `0x028A8048`, `0x0268D2E8` | MenuManager descriptor / vtable | desc name `0x0268A748`, id `0x99712CA9`, factory `0x01040A30`; ctor writes vtable at `0x103FDB2` |
| `0x01037810`, `0x01034AC0`, `0x01030E70` | MenuManager vtable slots 2/14/23 | pointers at `0x0268D2F0`/`0x0268D320`/`0x0268D344`; prologues + decompiles |
| `0x029D4F70` | `ActionAssassinContractFail` class descriptor | id `0x0536E003`; factory `0x016C51A0`; vtable `0x026E5540` |
| `0x026C0D84`, `0x026C06A8` | `"Assassin Contract"`, `"Homestead"` display labels | xrefs to `sub_140E130` / `sub_1406C70`; label helpers |
| `0x02A7A078`, `0x02A7A018`, `0x02A403D8`, `0x02A40458` | Naval contract descriptors | names/ids/factories as table above |
| `0x028D5324` | `0x89EC412E` CRC32("Pigeon") in ID→CRC table | `find_bytes` 1 hit; xrefs 0 |
| `0x017CA4E0` | generic offer/confirm dialog builder | decompiled 222 lines; callers `sub_130D6C0`, thunk `0x012B22B0` |
| `0x00FF7100`, `0x00FA2180`, `0x00FA5B40`, `0x00FAC4F0` | 28-byte (0x1C) generic request object path | decompiled; no pigeon/contract refs |

## Deferred items (next static pass)
1. **Pigeon event emission/handler:** find callers of `sub_FD2BC0` (event builder) and whatever constructs the seed; identify the listener/dispatcher of `ShowPigeonCoopMenuEvent` (maybe via event queue/manager; class hash `0x9ED1F5B0` / `0xC55CF984`). This is the first blocking edge.
2. **Menu/offer wiring:** map `AssassinContractMenuOperator` (`vtable 0x026D98C8`, fields/slots) and `AssassinContractManager` (`kb-inventory.md`: desc `0x02A874A0`, id 2079151872, size 0x200; factory not yet inspected) to any menu/offer producer. Check `AssassinContractData` (`0x0271D4E8`) descriptor and `sub_15CB7F0` builder callers.
3. **Accept/reject outcome dispatch:** where option IDs `282010`/`282011`/`519390`/`519391` are consumed; whether a mission-accepted API is invoked; map full `sub_17CA4E0` struct (`v5`) and `sub_17BD3F0`/`sub_130D6C0` fields; identify the class whose thunk `0x012B22B0` is a vtable slot (table at `0x029F9470`).
4. **Localization payload decode:** the `.forge` English package is encoded/compressed beyond raw search; decode format or reuse existing extracted loc data (`NEGATIVE-EVIDENCE.md` loc IDs) and verify accept/reject/pigeon contract text.
5. **MP binary + other forges:** `AC4BFMP.exe.i64` and remaining 58 `.forge` files not covered.
6. **`sub_FD2BC0`/factory invocation path:** class-registration routine `sub_1A66EA0` (observed referencing descriptor pointers) not decompiled in full; how class descriptors are instantiated at runtime (descriptor→factory dispatch) is not traced.
