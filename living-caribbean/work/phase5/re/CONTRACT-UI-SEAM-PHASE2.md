# CONTRACT-UI-SEAM-PHASE2 — follow-up static pass on pigeon-coop / assassin-contract UI seam

**STATUS:** DONE (static pass complete; full flow **UNPROVEN/BLOCKED** at explicit edges)
**TASK:** NATIVE-P1B-CONTRACT — follow-up to `work\phase5\re\CONTRACT-UI-SEAM.md`; close or explicitly block the OPEN edges from Phase 1.
**METHOD / SESSION:** IDA MCP `idb_open` on `D:\AC4-RE\ida\AC4BFSP.exe.i64` → sessions `c92a776e` (expired) and **`c89a3cc3`** (`prefer_headless`, `run_auto_analysis=false`, `init_hexrays=true`); all `ida.*` calls passed `database`; closed with `idb_close(save:false)` → `{success:true, saved:null}`. Read-only: no `define_func`, no rename/patch/save, no game launch/install/input, no source/build/frozen-doc edits. Only this file written. MP IDB `AC4BFMP.exe.i64` **NOT OPENED/COVERED**.
**NON-EMPTY TOOL PROOF (session `c89a3cc3`):** `xrefs_to` returned non-zero lists (e.g. `0x02897190`→3, `0x026F9960`→5, `0x00FD2BC0`→1, `0x01B6D840`→1, `0x02ABEAC0`→4); `find` immediate returned matches (`282010`→5, `282011`→5, `519390`→1, `519391`→1, `286062`→4); `find_bytes` returned hits (`B0 F5 D1 9E`→1, `84 F9 5C C5`→1); `decompile` returned code (`sub_1B6D840` 0x18F, `sub_17CA4E0` 222 lines, `sub_1323640` 0x19E, `sub_130D6C0`, `sub_1802800`, `sub_FC4500`, `sub_43E960`, etc.); `disasm` returned instruction lines (`sub_15EEE40` 45 insns, `sub_1311C30/60`).
**NON-EMPTY NEGATIVES:** `find(immediate, 0xB2443FA3)` → 0 in SP IDB; `find(immediate)` on event ids `0x9ED1F5B0`/`0xC55CF984`/`0x3AE012B2`/`0xF89B9074` → 0 each; `xrefs_to` on pigeon ctor entries `0x00FD2B70`/`0x00FD2BF0` → 0 each; `xrefs_to` on `0x026F9470` → 0; `find_bytes("00 28 80 01")` → 0.

---

## BOTTOM LINE (native "infinite contracts" UI)

**Still UNPROVEN / BLOCKED for the full chain interact → cutscene/menu → dynamic offer → accept/reject.**
- **Pigeon event emission edge remains BLOCKED/UNPROVEN** (item 1). No trigger/interaction code, emitter, listener or dispatcher references the pigeon event descriptors/factories/descriptor-list. The pair is statically wired only inside the event descriptor list `off_2897190`, the event vtable `0x02688434`, and class registration `sub_1A66EA0`.
- **New proven static link inside the contract side (item 3/4):** `AssassinContractMenuOperator` vtable slot 15 (`0x015EEE40`) uses the `AssassinContractManager` singleton (`dword_4E38AC4`, set by ctor at `0x01B49761`) and calls `sub_1B6D840` to fill a 76-byte menu payload from contract data, then submits it via `sub_FC4500` as an 88-byte request object (vtable `0x026F9960`) built by `sub_FA2C20`/`sub_1802800`. This is the first proven contract-class → menu-request data path, but **who invokes slot 15 and who consumes/renders the request is still UNPROVEN**, and no accept/reject outcome callback is attached.
- **Generic offer builder `sub_17CA4E0` (item 2):** builds a 76-byte menu payload with hardcoded developer-placeholder UTF-16 strings for cases 1–5; its accept/decline IDs `282010`/`282011` are shared generic 2-button dialog IDs (also used by `sub_1323640` and `sub_188B980` with per-menu callbacks). `sub_17CA4E0` itself does **not** carry or invoke accept/reject outcome callbacks; no contract-specific outcome handler found. Whether case 2 is a real contract-offer path or a dev/test dialog is **UNPROVEN** (placeholder text incl. `"OASIS NOT SET IN CODE"` suggests dev scaffolding, but code is compiled and shipped).
- **Localization (item 5):** `DataPC.forge` entries #53/#61 decode only the outer LZO container; inner payloads are still high-entropy encoded. Standard codecs failed and no project decoder for `LocalizationPackage` exists. No pigeon/coop/contract/accept/decline text recovered from those entries (0 hits).

**Strongest remaining lead:** **`0x015EEE40` (`AssassinContractMenuOperator` vtable slot 15)** → **`0x01B6D840`** (fills 76-byte menu request from contract data via `AssassinContractManager` singleton `dword_4E38AC4`) → `sub_FC4500` → 88-byte request (vtable `0x026F9960`). It is the only statically proven path from a contract class to the menu-request system; next proof is the caller of slot 15 and the consumer/renderer of the 88-byte request (and any accept/reject callback).

---

## 1. Pigeon event emission edge (target 1)

### 1.1 Descriptors/factories/builder (re-verified this session; CONFIRMED static bytes)
- Event row `0x0289C628` (name `+0x0C=0x026867A4` `ShowPigeonCoopMenuEvent`, id `+0x14=0x9ED1F5B0` = CRC32, size `0x08`, base id `0xF89B9074`, factory `0x00FD2B70`); seed row `0x0289C688` (`0x02686788` `ShowPigeonCoopMenuEventSeed`, id `0xC55CF984` = CRC32, size `0x14`, base id `0x3AE012B2`, factory `0x00FD2BF0`) — bytes re-confirmed from Phase 1; `find_bytes("B0 F5 D1 9E")`→`0x0289C63C` and `"84 F9 5C C5"`→`0x0289C69C` (only occurrences = descriptor `+0x14`).
- `xrefs_to`:
  - `0x0289C628` → **1 data** (`0x02897190`); `0x0289C688` → **1 data** (`0x02897194`).
  - `0x02897190` (`off_2897190`, descriptor list) → **3 data refs**: `0x00FC8680` (`sub_FC8680`, size 6, getter returning `off_2897190`), `0x00FD2BCA` (`sub_FD2BC0` builder), `0x01A7139B` (`sub_1A66EA0` class-registration routine). LE pointer scan `"90 71 89 02"` → same three sites (`0x0FC8681`, `0x0FD2BCC`, `0x1A7139D`).
  - `0x00FD2B70` (event ctor) → **0**; `0x00FD2BF0` (seed ctor) → **0**; `0x00FC8680` (descriptor-list getter) → **1 data** only (`0x02688448`, vtable slot).
  - vtable `0x0268845C` (seed) → 2 data (`0xFD2BFE` ctor, `0xFD2C16` dtor `sub_FD2C10`); vtable `0x02688434` (event) → 4 data (`0xFD2B7E` ctor, `0xFD2B96` dtor `sub_FD2B90`, `0xFD9FED` factory `sub_FD9FC0`, `0xFEA401` factory `sub_FEA3D0`).
  - **Builder `sub_FD2BC0` → 1 data ref only** (`0x02688440`, event vtable slot 3). Builder code (decompiled): `v2 = sub_A38120((int)off_2897190, a1); sub_7CC4E0(v2, a2); return v2;` — creates an event object from the descriptor list and applies `a2`; **no code caller**.
- Event creation factories (decompiled this session): `sub_FD9FC0` allocates 8 B (`sub_A085B0(8,4)` + `sub_4061F0`), `sub_5F0190`, sets `*obj = &off_2688434`, stores at `*(this+1)`. `sub_FEA3D0` allocates 8 B, sets `*obj = &off_2688434`, copies ref-counted pointer from `*(this+1)` into `obj+4` (ref-count inc/dec) — **event layout `+0x00` vftable `0x02688434`, `+0x04` shared pointer payload, size 8**.
- Ctor/factory bytes (Phase 1 + re-checkable): event ctor `0x00FD2B70` writes `[esi]=0x02688434`; seed ctor `0x00FD2BF0` writes `[esi]=0x0268845C`; both are `Not a function` per `lookup_funcs` (raw prologue bytes only; no `define_func`).

### 1.2 Emitter/trigger/listener/dispatcher search (NEGATIVE → UNPROVEN/BLOCKED)
- **No code emitter found:** `find(immediate)` on class ids `0x9ED1F5B0`, `0xC55CF984`, `0x3AE012B2`, `0xF89B9074` → **0 matches each**; `xrefs_to` on builder `sub_FD2BC0` → vtable slot only; `xrefs_to` on ctors → 0; `xrefs_to` on descriptor list → getter/builder/registration only.
- **Context helpers (not linked to pigeon):**
  - `sub_796370` (size `0x54`): thread-safe registration of a handler object into global dispatch table `unk_2AC36B0` (`sub_826410/826580/8263C0/826310`, stores `v1` into map/set via `sub_792BB0`). Many callers across engine (first 15 listed); **no pigeon/contract ref**.
  - `sub_796470` (size `0x359`): message/event pump over `unk_2AC36B0`; calls virtual `(*(a2+0)+20)(a2)` → object (v5), reads `v5[5]` and compares to `-93379165`/`2`, copies records; callers include `0x45C130` (`sub_45C130`), `sub_454640`, `sub_454710`, `sub_434E70`, `sub_434EA0`, `sub_423C10`. **Generic engine message pump; no pigeon/contract refs** (0x45C130 only as context, not reused).
  - `sub_649FE0` (size `0x17`) = `return sub_4545A0(this, a2)`; `sub_4545A0` (size `0x96`) locks `this+8`, calls `sub_4526A0(dword_2ABEAC0)` and `sub_434DF0(a2,a3)`, then appends result to array at `this` (`dword_2ABEAC0` init in `sub_44EBD0` as 12-byte sentinel objects; `dword_2ABEAC0` xrefs: `sub_444430`, `sub_44EBD0` ×2, `sub_4545A0` only). `sub_444430`→`sub_43E960` (size `0x54`) walks node ranges and pushes `a2` onto a list. **This is a generic object/queue helper family; its consumer is not a pigeon handler and no link to pigeon descriptors exists.** (LEAD only for how 88-byte menu requests are processed; see §4.)
- **Check "is the event raised by interaction at all?":** no static evidence in SP IDB. The only static wiring of the pair is (a) descriptor list `off_2897190`, (b) event vtable (`builder` getter/builder slots), (c) class registration `sub_1A66EA0` (size `0xD210`, registration routine — not decompiled in full). Emission is either data/hash-driven at runtime or from script/forge data outside these refs; **emission edge UNPROVEN/BLOCKED**.
- **METHOD/COVERED/NAMES:** METHOD = `xrefs_to` + `find(immediate)` + `find_bytes` LE pointers + `decompile` of helpers; COVERED = SP IDB `c89a3cc3` only (MP not covered); NAMES = `ShowPigeonCoopMenuEvent`, `ShowPigeonCoopMenuEventSeed`, `PigeonCoop`, `PigeonApproachEvent`, `GcLPigeon` (the latter dictionary-only from `NEGATIVE-EVIDENCE.md`, absent from IDB string cache; only two pigeon strings in IDB).

---

## 2. Generic offer builder edge (target 2)

### 2.1 `sub_17CA4E0` (decompiled, 222 lines; CONFIRMED static code behavior)
- Signature `void __thiscall sub_17CA4E0(unsigned int *this, unsigned int a2)`. Sets `*this=a2`; switch:
  - case 1: `"accept mission"`, `"Contract description goes here."`, `"decline mission"`, `"You can always come back to accept the mission later."`; title `"Assassination Contract"`; `*(this+8)=519390`, `*(this+3)=3`.
  - case 2: `"accept"` (id `282010` at `0x17CA853`) / `"decline"` (id `282011` at `0x17CA8A8`); `*(this+3)=1`.
  - case 3: `"continue"` (id `286062` at `0x17CA93B`); `*(this+3)=1`.
  - case 4: `"purchase"`, `"Upgrade description goes there."`, `"Decline description goes there."`, `"Do you want to upgrade ?"`; `*(this+3)=1`.
  - case 5: `"accept mission"`, `"Contract description goes here."`, `"decline mission"`, `"You can always come back to accept the mission later."`; title `"OASIS NOT SET IN CODE"`; `*(this+8)=519391`, `*(this+3)=1`.
- Option items are built with local helper structs (`sub_1599620` initialises a menu-item struct: fields 0..10, float 1.0 at +0x1C, -1 at +0x28, three `sub_6C7EE0` sub-objects; `sub_1BE5670` minimal item; `sub_FAAA10`/`sub_FC4160` append entries to vectors). Strings are interned with `sub_406A40` (wide copy) + `sub_80AC30(dword_2AC40F4, str)` then `(*(*dword_2AC40F0)+20)(..., str, id)` — `dword_2AC40F0`/`dword_2AC40F4` are engine-core globals referenced by many string/allocator routines (sub_4061F0, sub_406A40, sub_407A00, `_WinMain` etc.), i.e. a **string/localization interning table, NOT a direct Flash/setText widget**. No call to `setText` `0x0268CB58`, no MenuManager call in `sub_17CA4E0`.
- **Outcome/accept-reject handlers:** `sub_17CA4E0` does **not** invoke any callback/mission API; it only fills the 76-byte struct (option labels + numeric IDs `282010/282011/519390/519391/286062`, state byte `+3`, dword `+8`). **No accept/reject outcome handler is attached here → UNPROVEN.**
- **Shared accept/decline IDs (CONFIRMED static):** `find(immediate)`:
  - `282010` → `0x13236B1` (`sub_1323640`, size `0x19E`), `0x17CA853` (`sub_17CA4E0` case 2), `0x188B9CB` (`sub_188B980`, size `0x125`), `0x1A2C6ED`/`0x1A2C6F4` (undefined-code region).
  - `282011` → matching sites in the same three functions (`0x13236B8`, `0x17CA8A8`, `0x188B9D2`).
  - `519390` → only `0x17CA80B`; `519391` → only `0x17CA699`; `286062` → `0x1018C67` (`sub_1018C40`), `0x14FF521` (`sub_14FF4A0`), `0x14FF5CE` (`sub_14FF580`), `0x17CA93B`.
  - `sub_1323640` and `sub_188B980` build 2-option dialogs via `sub_FF4B80` / `sub_FF2C70` + `sub_FF4BE0` + `sub_FF4C10(itemIndex, callback, ...)` + `sub_FFB5C0(...)`: item 0 ("accept", id 282010) callback `sub_1311C30` / `sub_1885F20`; item 3 ("decline", id 282011) callback `sub_1311C60` / `sub_1885F60`. `sub_1311C30/60` (disasm) set an internal state (`[esi]=9`/`[esi]=3` after `sub_1331000` check and `sub_1343950`), and `sub_1885F20/60` call `sub_A014A0` on UI/game objects. These are **per-dialog generic callbacks**, not contract accept/reject outcomes. `sub_17CA4E0` does not install callbacks of its own → **outcome handler for its items UNPROVEN**.

### 2.2 Callers and display widget
- `xrefs_to(0x017CA4E0)` = 2 (same as Phase 1): `0x0130D6E6` inside `sub_130D6C0` and `0x012B22B4` thunk `0x012B22B0`.
- `sub_130D6C0` (size `0xF6`): builds 76-byte payload (`sub_17BD3F0`), calls `sub_17CA4E0(v5, 2u)`, fills fields from `*(dword_4DE6D48+2116)` (v1[513..520] → struct fields), sets `v5[3]=1`, `v5[4]=1`, `v12=0`, then `sub_FC4500(v5,0)` submits it; wrapper thunk `sub_130DDC0` (pointer at data `0x026ABC44`). **This is a concrete caller of the 88-byte request path (case 2 accept/decline).**
- `sub_12B22B0` thunk (`55 8B EC 5D E9 ..` → jmp `sub_17CA4E0`; pointer at `0x029F9470`): `xrefs_to(0x029F9470)` = 0; no callers resolved (likely vtable/table slot; table row at `0x029F9470` inside 0x60-ish data record, not a standalone vtable).
- **Is case 2 dev/test-only or real contract offer path? UNPROVEN.** Evidence: placeholder developer strings (`"OASIS NOT SET IN CODE"`, `"Decline description goes there."`, `"Contract description goes here."`) and no contract-class link; but `sub_130D6C0` is real code invoked from a thunk stored in a UI table at `0x026ABC44`. Cannot classify as dev-only without tracing `dword_4DE6D48+2116`'s class and the table consumer. **LEAD ONLY.**
- **Which UI class/widget displays it?** Not identified. Path: 76-byte payload → `sub_FC4500` → 88-byte request (vtable `0x026F9960`, ctor `sub_1802800`; see §4) → `sub_649FE0`/`sub_4545A0`. The actual renderer/consumer of the 88-byte request is **UNPROVEN**; no direct Flash/setText/MenuManager link found.

---

## 3. Contract operator/manager chain (target 3)

### 3.1 `AssassinContractManager` descriptor `0x02A874A0` (CONFIRMED static bytes)
- `+0x00=0x02A85758` class-info pointer (`xrefs_to 0x02A85758` = 2 data: `0x02A858D8`, `0x02A874A0`), `+0x0C=0x0271D500` (`AssassinContractManager`), `+0x10=0xC62E24DD` base id (same as `NavalContractManager`), `+0x14=0x7BED5700` = **CRC32("AssassinContractManager")** (computed), `+0x18=0x200` size, `+0x2C=0x7FFF7FFF`, `+0x30=0x01B4F5C0` factory, `+0x4C=0x014E52F0`, `+0x50=0x00A27040`, `+0x54=0x0C`, `+0x58=4`.
- `xrefs_to(0x02A874A0)` = 1 data (`0x02A85754`); factory `0x01B4F5C0` (`xrefs_to`=0) bytes `55 8B EC 8B 4D 08 5D E9 A4 A0 FF FF` = thunk → `0x01B49670`.
- Ctor `0x01B49670` (bytes, `Not a function`): `56 57 8B F1 E8 ... C7 06 18 F4 71 02 ...` writes vtable `0x0271F418` at `0x01B4968C`; at `0x01B49761` `89 35 C4 8A E3 04` stores `this` into **global `dword_4E38AC4`** (manager singleton). `xrefs_to 0x0271F418` = 2 data (`0x1B448BD` in `sub_1B448B0` dtor, `0x1B49688` ctor). `xrefs_to dword_4E38AC4` = 5 data/code (`0xF73043` getter `sub_F73040`, `0x151AA1B`, `0x15EEE5C` operator slot15, `0x169C924`, `0x1B49761` ctor).
- No immediate `0xB2443FA3` in SP IDB (`find(immediate)` → 0); MP IDB not covered.

### 3.2 `AssassinContractMenuOperator` slot 15/16 = contract-data → menu-request chain (CONFIRMED static code; key new finding)
- Descriptor `0x029B12D8` (name `0x026D7D50`, base id `0x3A4FAB15`, id `0xB2443FA3` = CRC32, size `0xBC`, factory `0x015EEE30` → thunk `0x015E1B70` ctor → vtable `0x026D98C8`); Data descriptor `0x029B1358` (name `0x026D7D2C`, id `0xCC5210BA`, factory `0x015E1BD0` → vtable `0x026D9914`) — unchanged from Phase 1.
- **Slot 15 `0x015EEE40` disasm (size `0x73`):**
  ```
  lea ecx,[ebp-4C]; call sub_17BD3F0          ; init 76-byte menu payload
  mov ecx,[ebp+arg_8]; add ecx,0x50
  push &payload; push ecx; mov ecx,dword_4E38AC4; call sub_1B6D840
  push 0; push &payload; call sub_FC4500       ; submit as 88-byte request
  call sub_6E5470; push eax; lea ecx,[esi+0x30]; call sub_777350
  mov [esi+0xB8],0x7FFFFFFF                    ; pending state
  ; fill a2 = {1,0,0,0}; cleanup payload via sub_17B4910; retn 10h
  ```
  `arg_8` is the context/request source; `dword_4E38AC4` is the `AssassinContractManager` singleton. **CONFIRMED static.**
- **`sub_1B6D840` (size `0x18F`, decompiled)** fills the 76-byte payload `a3` from manager `this` + handle `a2`:
  - resolves object `v3` from handle (`**(_DWORD**)a2 & (...>>31)`), searches manager list at `this+16`/count `+22` for matching entry;
  - `sub_FC4400(a3, this+360)` copies manager default menu template into payload;
  - copies `*(v3+120)`/`*(v3+124)` → `a3+40`/`a3+44`; scans list at `v3+68` for item with byte `+117` ≠ 0; if found copies `+96`/`+100` to locals and sets flag;
  - if payload has item array (`*(a3+30)` and item count at `*(a3+24)[3]`): writes item fields `+44/+48` from `v3+128/+132`, float `+20` from `v7[37]`, float `+36` from `v7[38]`, sets item state `+8` to `7` (if found) or `4`, copies `+60/+64` from item `+96/+100`;
  - ref-counted copies `v7[39]` into `a3+8`.
  - **Meaning:** slot 15 builds a menu request from an actual contract object/handle (`v3`/`v7` are untyped in IDB; fields observed above). Runtime role UNPROVEN, but the data flow contract→menu-request is CONFIRMED static.
- **Slot 16 `0x015EEEC0`** (decompiled): polls `*(this+46)` (`this+0xB8`, set to `0x7FFFFFFF` by slot15; `-1`/`0`/other states) and returns 4-dword result `{state, ptr(this+25 or this+34),0,0}` — pending/complete state machine. **No accept/reject outcome call.**
- Other operator slots: slot 2/3 stream read/write (`0x015C47E0`, `0x015CB7F0` using `off_29AA8BC`), slot 5 getter `0x015C4840`, slot 7 `0x01943790`, generic nullsubs/conditions; no mission-accept API found.
- `ActionAssassinContractFail` desc `0x029D4F70` (id `0x0536E003`, size `0x24`, factory `0x016C51A0` → vtable `0x026E5540`): unchanged; `xrefs_to 0x029D4F70` = 1 data (`0x029CB164`) fed by class-registration helpers (`sub_169C910`, `sub_16A4E20/60`, `sub_1A66EA0`); runtime execution UNPROVEN.
- `"Assassin Contract" 0x026C0D84` → xref `sub_140E130` (world-object/category label formatter); `"Homestead" 0x026C06A8` → xref `sub_1406C70` (enum display-name switch, case 21) — unchanged, not contract logic.
- **Manager methods / accept/fail flow:** manager ctor/vtable found (`0x0271F418`, dtor `sub_1B448B0`), but no manager method or operator method invokes a mission-accept/fail transition in the code examined; accept/reject outcome remains **UNPROVEN**.

---

## 4. MenuManager dispatch & menu-request layout (target 4)

### 4.1 MenuManager slots (CONFIRMED static; decompile summary)
- Descriptor `0x028A8048` → factory `0x01040A30` thunk → ctor `0x0103FDA0` writes vtable `0x0268D2E8` at `0x0103FDB2`; `xrefs_to(0x0268D2E8)` = 2 data (`0x0103EF6C`, `0x0103FDB2`). Slots at `0x0268D2F0`→`0x01037810` (slot 2), `0x0268D320`→`0x01034AC0` (slot 14), `0x0268D344`→`0x01030E70` (slot 23).
- All three decompiled (Phase 1 + this pass):
  - `0x01037810` `sub_1037810` (`0x50C`, `__thiscall(this,a2)`): stream deserializer/loader of MenuManager state (calls `sub_1426140`, `sub_9FDBB0/9FDB00/9F88A0/40E330/100F680/9F55C0/9FC0B0/9FBBE0/105DDB0`); not a menu-opener.
  - `0x01034AC0` `sub_1034AC0` (`0x1BB`): initializer; sets `dword_4DE4D34=a1`, wires callback pairs via `sub_7963D0`/`sub_65C570` at `a1+2940..3060` to `sub_1019070`, `sub_FFF690`, `sub_1031320`, `sub_1028260`, `sub_1028170`, `sub_1712240`, `sub_11A3180`; resolves `a1+8/+12/+20` via virtual +120/+32 and `sub_101A310/101A370`; `sub_777350(a1+3012, sub_6E5470())`. No contract/pigeon/offer refs.
  - `0x01030E70` `sub_1030E70` (`0x435`): per-frame update/tick; `sub_609670/60F440` state checks, `sub_1018DB0(this)`, time/state update at `this+3088..3124` (`sub_1030CE0`, `sub_408D70`), then UI/game calls (`sub_13481C0`, `sub_70E970`, `sub_166EEB0`, etc.). No contract/pigeon refs.
- **Menu-slot table/callbacks:** no separate slot→callback table linking these three to contracts was located; the `sub_1019070`/`sub_FFF690`/`sub_1031320`/`sub_1028260`/`sub_1028170` callbacks are MenuManager internals (cross-checked against HUD slot table `dword_4DE3788` from `HUD-DISPATCH-SEAM.md` only as context; `dword_4DE3788` = menu component slot array, not contract menu operator table). **Contract menu/popup registration via MenuManager is UNPROVEN.**

### 4.2 Menu-request object (88 B) vs 0x1C request (28 B) — CONFIRMED static layout
- **88-byte menu request:** `sub_FA2C20` (size `0x98`) allocates **88 bytes (`0x58`)** (`sub_418A80(88,4)`), calls `sub_1802800(v0)` ctor: `sub_5F0190(this); *this=&off_26F9960; sub_17BD3F0(this+8); *(this+84)=0;` (`sub_1802800` size `0x1E`; `xrefs_to 0x026F9960` = 5: ctor `0x180280B`, `0x1810561`, dtor `sub_1810580`, `sub_181AAC0`, `sub_1875EB0`). Appends object to global vector `dword_2AC1FBC` (count `word_2AC1FC2`, lock `unk_2AC1FCC`).
- `sub_FC4500(a1, a2)` (size `0x2D`, bytes `55 8B EC 56 E8 17 E7 FD FF 8B F0 ...`):
  1. `v2 = sub_FA2C20()` (alloc 88 B + ctor);
  2. `sub_FC4400(v2+8, a1)` — copies **76 bytes** (`0x4C`) from caller payload into request `+0x08` (refcount inc for the two shared pointers at payload +4/+8; copies +0..+0x27, vector at +0x18? and +0x38? via `sub_FC42B0`/`sub_FB2250`);
  3. `byte [v2+0x54] = a2` (mode flag); 4. `sub_649FE0(v2, sub_6E5470())`.
- **76-byte payload init `sub_17BD3F0` (CONFIRMED):** zero at +0; shared ptrs `&dword_4DD5F8C` at +0x04/+0x08; zeros +0x0C/+0x10/+0x14; `sub_6C7EE0` inits vectors at +0x20,+0x28,+0x30,+0x40; byte +0x48 = 0.
  - `sub_17CA4E0` writes: byte +0x0C (`this+3` state 1/3), dword +0x20 (`this+8` = 519390/519391), plus option arrays via local item builders.
  - `sub_1B6D840` writes: +0x08 refcounted ptr; +0x28/+0x2C (=40/44) from contract object; item fields (pointer at +0x18, count at +0x1E; item +0x08 state 7/4, +0x14 float, +0x24 float, +0x2C/+0x30, etc.); from manager template at `this+360` via `sub_FC4400`.
- **0x1C request (28 B):** `sub_FA2180` allocates 28 B, calls `sub_FF7100` (`*this=&off_268A294; *(this+2)=-557781975; *(this+3)=-1; *(this+4)=0; sub_A062A0(0)`), appends to **same global vector** `dword_2AC1FBC`. `sub_FA5B40` sets `v0[2]=880220762` (FleetMetagameFireComponent id per `kb-inventory.md`) and calls `sub_649FE0`; `sub_FAC4F0` sets `v0[2]=-466318343`, `v0[3]=2`, `v0[4]=-1035743008`, appends string, `sub_649FE0`. **Different vtable (`off_268A294`) and size; not the menu request. Sharing `dword_2AC1FBC` is an allocation/registry list, not proof of shared dispatch.** Also `sub_649FE0`→`sub_4545A0` is shared; its consumer (`dword_2ABEAC0`/`sub_4526A0`/`sub_434DF0`/`sub_43E960`) was not resolved to a renderer (UNPROVEN).
- **Can a contract menu/popup be raised via a menu request?** **Partially CONFIRMED static data path:** `AssassinContractMenuOperator` slot 15 (`0x015EEE40`) does build and submit an 88-byte menu request from contract data in the manager singleton (`dword_4E38AC4`) — see §3.2. **UNPROVEN:** who invokes slot 15, how the operator instance is registered/triggered, which consumer pops `dword_2ABEAC0`/renders the request (Flash/widget), and accept/reject callback binding. `MenuManager` slot 14/23 decompiles show no direct call to `sub_FC4500` or the contract operators (their callees lists contain none of `0xFC4500`, `0x15EEE40`, `0x1B6D840`), so MenuManager's direct role in raising it is not proven.

---

## 5. Localization decode feasibility (target 5)

**Coverage (bounded, read-only; `ac4_forge.py` via venv Python):**
- `DataPC.forge` (194,641,920 B), entries:
  - #53 `LocalizationPackage_English_Subtitles`, offset `0x6D7BBBD`, stored **283,336 B**, sha256(stored) `eb084a93b0c829079fb042df672ee5501bb42e0d9ea554bf5be9ad1457002473`; decompressed by `ac4_forge.read_file` to **283,198 B**, sha256 `17a283a99a0dad949a637ddb96a1205f48854b4c8a8dc2276e291dc2fb0fdfe8`; resource payload after 50-byte header **283,148 B**.
  - #61 `LocalizationPackage_English`, offset `0x6F4B1C0`, stored **661,526 B**, sha256(stored) `fae469ff4bd0d2628c9b0f618b01b31d16c80ebd182b4e452788f0feb4202eca`; decompressed to **760,165 B**, sha256 `70852236fa2b2d0a0b91f8a7ad9c506fdf7e711f0afd7a3dd6840c685163c081`; payload after 40-byte header **760,125 B**.
- **Total searched payload: 1,043,273 B** (stored 944,862 B). Entries searched: exactly #53 and #61. Other entries of `DataPC.forge`, all other 61 `.forge` files (26.27 GB total), and MP binary/localization **NOT COVERED** for content/text.

**Decode attempts (bounded):**
- `ac4_forge.py` only removes the outer LZO container (`read_file`/`_container`); it has no `LocalizationPackage` payload decoder.
- Inner payloads start with non-text headers: `01 ed e0 6c 17 00 00 00 00 6f 9c 3c 6e ...` (#53) / `01 f5 e0 6c 17 00 00 00 00 6f 9c 3c 6e ...` (#61); class hash `0x6E3C9C6F`; no nested LZO magic `0x1004FA9957FBAA33`.
- Standard codecs tried on offsets 0/4/8/12/16 of payload: `zlib.decompress`, raw deflate (-15), `bz2.decompress`, `lzma.decompress` → all failed apart from a bogus 1-byte LZMA stream on a leading zero byte. No plaintext runs beyond the entry/resource name; raw ASCII/UTF-16 search for `pigeon`, `coop`, `contract`, `accept`, `decline` → **0 hits each** in decompressed entries.
- Project tool scan (`projects\assassins-creed\bf-coop\tools`): no `LocalizationPackage` decoder; `forge_toc.py`/`search_forge_payloads.py`/`content_string_sweep.py`/`forge_payload_scan.log` are outer/index/payload scan helpers; no tool decodes the inner loc encoding. **Localization text recovery is UNPROVEN/DEFERRED; format is not decoded.**

---

## PROVEN / BLOCKED call graph (Phase 2)

```
[BLOCKED/UNPROVEN] pigeon-coop interaction / trigger
      X  no emitter code: 0 immediate refs to 0x9ED1F5B0/0xC55CF984/0x3AE012B2/0xF89B9074;
         builder sub_FD2BC0 referenced only from vtable 0x02688440; descriptor list refs only
         getter sub_FC8680 / builder / registration sub_1A66EA0
ShowPigeonCoopMenuEventSeed desc 0x0289C688 (id 0xC55CF984, size 0x14, factory 0xFD2BF0, vtbl 0x0268845C)
ShowPigeonCoopMenuEvent     desc 0x0289C628 (id 0x9ED1F5B0, size 0x08, factory 0xFD2B70, vtbl 0x02688434)
      X  no listener/dispatcher/handler/cutscene/menu call found
[UNPROVEN] pigeon-coop contract menu / popup

Contract side (new static links, runtime triggers UNPROVEN):
AssassinContractManager desc 0x02A874A0 (name 0x0271D500, id 0x7BED5700, size 0x200)
  -> factory 0x01B4F5C0 (thunk) -> ctor 0x01B49670 -> vtbl 0x0271F418 ; ctor sets dword_4E38AC4 = manager
AssassinContractMenuOperator desc 0x029B12D8 -> factory 0x015EEE30 -> ctor 0x015E1B70 -> vtbl 0x026D98C8
  slot 15 0x015EEE40:
     sub_17BD3F0(76B payload) -> sub_1B6D840(manager=dword_4E38AC4, handle=[arg8+0x50], payload)
       (fills payload from contract object v3/list entry v7: fields +0x78..+0x84, item type 7/4, floats, refcounted ptr)
     -> sub_FC4500(payload, 0) -> sub_FA2C20 alloc 88B -> sub_1802800 ctor vtbl 0x026F9960
        -> sub_FC4400 copies 76B to req+8 -> byte req+0x54=0 -> sub_649FE0 -> sub_4545A0 (queue/registry)
  slot 16 0x015EEEC0: polls state at this+0xB8 (0x7FFFFFFF/-1/0) -> UNPROVEN caller/consumer
      X  who invokes slot 15 (operator instance / request trigger) UNPROVEN
      X  consumer/renderer of 88-byte request (vtbl 0x026F9960) UNPROVEN
      X  accept/reject outcome callback UNPROVEN

Generic offer builder (LEAD ONLY):
sub_17CA4E0 (76B payload; cases 1-5; hardcoded dev strings; IDs 282010/282011/519390/519391/286062)
  <- sub_130D6C0 (case 2; submits via sub_FC4500) / thunk 0x012B22B0 (pointer 0x029F9470)
  X  no contract-class link; no outcome callbacks installed; display widget/consumer UNPROVEN

MenuManager desc 0x028A8048 -> factory 0x01040A30 -> ctor 0x0103FDA0 -> vtbl 0x0268D2E8
  slot 2 0x01037810 deserializer | slot 14 0x01034AC0 initializer | slot 23 0x01030E70 tick
  X  no direct ref to contract operators / sub_FC4500 / pigeon events in these methods
```

## Next static actions (priority order)
1. **Trigger/emitter for pigeon event:** trace callers of `sub_19...`/registration `sub_1A66EA0` around refs to `off_2897190` (`0x1A7139B`) and the descriptor list `off_2897190`; inspect whether `off_2897190` is indexed by an event-name/hash lookup (e.g., `sub_A38120`/`sub_7CC4E0` callers) and find who constructs `ShowPigeonCoopMenuEventSeed`. Search hash dictionary names `PigeonCoop`, `PigeonCoopMenu`, `PigeonCoopMission`, `PigeonApproachEvent`, `GcLPigeon` against SP/MP IDs and `.forge` data for references to descriptor ids `0xC55CF984`/`0x9ED1F5B0`.
2. **Invoker of `AssassinContractMenuOperator` slot 15:** find code that reads/uses operator vtable `0x026D98C8` slot 15 (`0x015EEE40`) or creates operator via descriptor `0x029B12D8`/factory `0x015EEE30` (callers of thunk/ctor or class-registry consumer of `0x029B12D8`); inspect `sub_169C920`/`sub_1B49761` context and `dword_4DE6D48+2116` (case-2 source) and its class descriptor.
3. **Consumer of 88-byte menu request:** resolve `sub_649FE0`→`sub_4545A0`→`sub_4526A0`/`sub_434DF0`/`dword_2ABEAC0` and class dispatch for vtable `0x026F9960` (`sub_1810580`/`sub_181AAC0`/`sub_1875EB0` are related constructors); find the UI/Flash/MenuManager renderer and where accept/decline item callbacks are attached (`sub_FF4B80`/`sub_FF4BE0`/`sub_FF4C10`/`sub_FFB5C0` for `sub_1323640`/`sub_188B980` comparison).
4. **Accept/reject outcome:** locate code consuming item IDs `282010/282011/519390/519391/286062` and where a mission-accept/fail transition is invoked from the menu callback; inspect `sub_1311C30/60`, `sub_1885F20/60`, `sub_1331000`, `sub_1343950` and their callers (`sub_188B980` caller `sub_1897110`).
5. **Localization:** decode `LocalizationPackage` payload format (or reuse existing extracted loc data with hashes); verify pigeon/contract/accept/decline strings and their loc IDs. MP `AC4BFMP.exe.i64` and remaining 61 `.forge` files remain uncovered.
6. **Definitions deferred:** `0x015EEE30`/`0x015E1B70`/`0x015E1BD0`/`0x01040A30`/`0x01B4F5C0`/`0x01B49670`/`0x00FD2B70`/`0x00FD2BF0` are `Not a function` in IDB; if IDB writes become allowed, `define_func` on a writable copy would enable full decompile of those ctor/factory thunks (not done here).
