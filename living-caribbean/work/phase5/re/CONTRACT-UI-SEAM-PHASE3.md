# CONTRACT-UI-SEAM-PHASE3 — slot-15 invoker, 88-byte request consumer/renderer, manager chain, pigeon emission, MP absence check

**STATUS:** DONE (static pass complete; full offer-display/accept-reject/native-generation path **NOT PROVEN**; explicit BLOCKED/UNPROVEN links below)
**TASK:** NATIVE-P1C-CONTRACT — follow-up to `CONTRACT-UI-SEAM-PHASE2.md`.
**METHOD / SESSIONS:** IDA MCP `idb_open`, read-only.
- SP: `D:\AC4-RE\ida\AC4BFSP.exe.i64` → session **`ac4sp_naval`** (`prefer_headless`, `run_auto_analysis=false`, `init_hexrays=true`, strings cache 110,332), closed `idb_close(save:false)` → `{success:true, saved:null}`.
- MP: `D:\AC4-RE\ida\AC4BFMP.exe.i64` → session **`1ee1ad5e`** (strings cache 80,077), closed `idb_close(save:false)` → `{success:true, saved:null}`.
- No `define_func`, no rename/patch/save, no game launch/install/screen input, no source/build/frozen-doc edits. Only this file written (absolute path as instructed).
**NON-EMPTY TOOL PROOF:** SP `xrefs_to` non-zero: `0x02ABEAC4`→19, `0x02ABEAC0`→4, `0x02A85758`→2, `0x01B449D0`→1, `0x01B2A200/240`→1 each, `0x01323640`→1, `0x0188B980`→1; `find_bytes("15 AB 4F 3A")`→30+ (first page), `"E8 D4 71 02"`→`0x2A8770C`, `"DD 24 2E C6"`→30+; `find(immediate, 282010/282011)`→5/5 each; `decompile` returned code for `sub_1B6D840`, `sub_17CA4E0`, `sub_45C130`/`0x455AC0`, `sub_4545A0`, `sub_454710`, `sub_454640`, `sub_43BBE0`, `sub_1B391B0`, manager vtbl methods, etc. MP `find`/`find_bytes`/`entity_query` executed and returned explicit zeroes (below).
**NEGATIVE PROOF (MP session `1ee1ad5e`):** `find(immediate)` for `0xB2443FA3`, `0x9ED1F5B0`, `0xC55CF984` → **0 each**; `find_bytes` for `A3 3F 44 B2`, `B0 F5 D1 9E`, `84 F9 5C C5` → **0 each**; `entity_query(strings, regex "(?i)pigeon|AssassinContract|NavalContract|MenuOperator|ShowPigeonCoop")` → **total 0**.

---

## BOTTOM LINE (native "infinite contracts" UI)

**UNPROVEN / BLOCKED for the full chain (interact → cutscene/menu → dynamic offer → accept/reject → generated mission).** No proven offer-display → accept/reject → new-contract path was found.

What IS now statically stronger (CONFIRMED static code/data shape, runtime trigger still UNPROVEN):
1. **Recommendation #1 — contract→menu-request data path:** `AssassinContractMenuOperator` vtbl slot 15 `0x015EEE40` calls `sub_1B6D840` with the `AssassinContractManager` singleton (`dword_4E38AC4`) to fill a **76-byte menu payload** from contract data (`v3` handle-resolved object + list entry `v7`), then `sub_FC4500` allocates an **88-byte request** (vtbl `0x026F9960`, ctor `sub_1802800`, payload copied to `+8` by `sub_FC4400`, mode byte `+0x54`), and enqueues it through `sub_649FE0` → `sub_4545A0` into the global request/event manager **`dword_2ABEAC4`** (created by `sub_450EA0`). The central pump **`sub_45C130`** (11-byte thunk `mov ecx, dword_2ABEAC4; jmp 0x455AC0`) is called from `sub_470B00` (`0x47173A`) and drains that manager; however the step that turns the 88-byte menu payload into a visible Flash/menu widget and any accept/reject callback is **not located**.
2. **Manager event subscription:** `AssassinContractManager` vtbl slot 14 `0x1B449D0` registers two event-callback objects via `sub_796370`: `this+460` with `sub_1B3E6D0`, and `this+472` with `sub_1B391B0` (a real 472-byte handler that resolves a contract entry via `sub_1B2A0F0(*(Source+8),*(Source+12))` and scans list at entry+68/count+74 for byte +117 and dword +92==2). Event type/semantics and whether these are accept/fail notifications are **UNPROVEN**.
3. **Slot-15 invoker:** no direct caller of `0x015EEE40` / slot-16 `0x015EEEC0` was found; operators are a family sharing base id `0x3A4FAB15` (`DecisionMenuOperator`, `AssassinContractMenuOperator`, `NavalContractMenuOperator`, `BoardingDecisionMenuOperator`); invocation is dynamic (operator vtable/dispatcher or data-driven), **invoker UNPROVEN, SP reachability UNPROVEN**.
4. **Generic 2-button dialog path:** `sub_17CA4E0` case 2 uses shared accept/decline IDs `282010`/`282011`, same IDs used by unrelated generic dialogs `sub_1323640` and `sub_188B980`; `sub_188B980`'s only caller `sub_1897110` is a **GcLBoardgame** flow (`sub_1495090(..., "GcLBoardgame")`), not contracts. No dialog path was found leading to a contract offer or accept/reject. `sub_17CA4E0` case 2 is dev/placeholder-looking (hardcoded UTF-16 strings incl. `"OASIS NOT SET IN CODE"`) and has no contract-class link; **dev-only vs real: UNPROVEN**.
5. **Native "generate new contract" API:** not found in inspected `AssassinContractManager` vtbl methods. Manager list is `*(manager+16)` array with count at `manager+22`; methods are serializers/builders/destructors/list iterators/event registration; no allocate-and-insert-new-contract method located. `AssassinContractData` descriptor found at `0x02A87700` (see §3). **UNPROVEN.**
6. **Pigeon emission edge:** still **BLOCKED** — no code emitter/listener/handler refs for `ShowPigeonCoopMenuEvent`/`Seed` in SP; MP also has 0 string/imm hits. `.forge` `LocalizationPackage` inner decode remains **UNPROVEN** (no project decoder; Phase-2 hashes stand).

**Strongest remaining lead:** **`0x015EEE40` (`AssassinContractMenuOperator` vtbl slot 15, +0x3C in vtable `0x026D98C8`) → `0x01B6D840` (contract→76-byte menu-payload fill using manager `dword_4E38AC4`) → `sub_FC4500` → 88-byte request (vtbl `0x026F9960`) → `dword_2ABEAC4` pump (`sub_45C130`/`0x455AC0`).** It is the only statically proven contract-class → menu-request → global-pump data path; the next proof is the dispatcher/consumer that turns the request payload into the visible menu and attaches accept/reject handlers.

---

## 1. Slot-15 invoker & slot-16 consumers (target 1)

### 1.1 What is known (CONFIRMED static from Phase 2 + re-checked data)
- Operator class descriptor `0x029B12D8` (name `0x026D7D50`, base id `0x3A4FAB15`, id `0xB2443FA3` = CRC32, size `0xBC`, factory `0x015EEE30` → thunk `0x015E1B70` → vtbl `0x026D98C8`; ctor write at `0x015E1B7C`, dtor `sub_15D82E0`; `xrefs_to(0x026D98C8)` = 2 data).
- Slot 15 at `0x026D9904` = `0x015EEE40` (disasm verified in Phase 2): `sub_17BD3F0(&payload76)` → `ecx=dword_4E38AC4; push payload; push [arg8+0x50]; call sub_1B6D840` → `push 0; push payload; call sub_FC4500` → `sub_777350(this+0x30, sub_6E5470())` → `[this+0xB8]=0x7FFFFFFF` → returns `{1,0,0,0}`; `retn 10h`.
- Slot 16 at `0x026D9908` = `0x015EEEC0`: reads `v5 = *(this+46)` (=`this+0xB8`), returns `{1,0,0,0}` if `0x7FFFFFFF`, `{0, this+34,0,0}` if `-1`, else `{0, ptr(this+25 or this+34),0,0}` (pending/complete poll).

### 1.2 Caller/invoker search (UNPROVEN)
- No direct code callers of `0x015EEE40` / `0x015EEEC0` located: operator vtable `0x026D98C8` has only ctor/dtor data xrefs; operator descriptor `0x029B12D8` has only data xref `0x029B12E4`/class-info; factory thunk `0x015EEE30` xref 0; ctor entry `0x015E1B70` xref 0 in xref queries. Slot 15/16 are reached only by **dynamic vtable dispatch** (or data-driven operator instantiation), not direct calls.
- **Operator family (CONFIRMED static):** `entity_query(strings, "MenuOperator")` → 8 strings: `DecisionMenuOperatorData 0x02686E80`, `DecisionMenuOperator 0x02686E9C`, `AssassinContractMenuOperatorData 0x026D7D2C`, `AssassinContractMenuOperator 0x026D7D50`, `NavalContractMenuOperatorData 0x02707394`, `NavalContractMenuOperator 0x027073B4`, `BoardingDecisionMenuOperatorData 0x0271FFA0`, `BoardingDecisionMenuOperator 0x0271FFC4`. `find_bytes("15 AB 4F 3A")` (base id `0x3A4FAB15`) matches 30+ addresses in first page (code immediates e.g. `0x63722C/0x6373BF/0x63760F` and many .data descriptors) — all `*MenuOperator` classes share base id `0x3A4FAB15`; a generic dispatcher/base framework exists but was not located in this pass.
- **Required game state / SP reachability:** UNPROVEN. `sub_15EEE40` calls `sub_777350(this+0x30, sub_6E5470())` (binds wait/handle object to manager `sub_6E5470()`) and `sub_1B6D840` resolves contract handle from `[arg8+0x50]`; no caller/state guard located.
- **Slot-16 polling consumers:** none located (dynamic vtable only). `this+0xB8` state machine exists, but who polls slot 16 is **UNPROVEN**.

---

## 2. 88-byte menu-request consumer / renderer & dialog comparison (target 2)

### 2.1 Request layout & construction (CONFIRMED static)
- **88-byte menu request:** `sub_FA2C20` (size `0x98`) allocates 88 B (`sub_418A80(88,4)`), calls ctor `sub_1802800` (`sub_5F0190(this); *this=&off_26F9960; sub_17BD3F0(this+8); *(this+84)=0`), appends to global vector `dword_2AC1FBC` (count `word_2AC1FC2`, lock `unk_2AC1FCC`). Clone/build factories `sub_181AAC0` and `sub_1875EB0` allocate/copy same 88-byte layout (both write `&off_26F9960`, call `sub_17BD3F0(v4+2)` = payload at `+8`, set `byte +84`).
- `sub_FC4500(a1, a2)` (size `0x2D`, bytes `55 8B EC 56 E8 17 E7 FD FF ...`): `v2 = sub_FA2C20()`; `sub_FC4400(v2+8, a1)` copies **76-byte payload** into `+0x08`; `byte [v2+0x54] = a2`; `sub_649FE0(v2, sub_6E5470())`. `xrefs_to(0x00FC4500)` = 10 code sites (`sub_FE5D60`, `sub_10FA6F0`, `sub_12D6A00`, `sub_130D6C0`, `sub_130D8C0`, `sub_1460B50`, `sub_1FEEE40`=`0x15EEE40`, `0x195A210`, `sub_19A0130`, `sub_1B9AF60`).
- **76-byte payload (at request+8; relative offsets):** `+0x00` u32 0; `+0x04/+0x08` shared ptrs `&dword_4DD5F8C`; `+0x0C..+0x17` zero/state; vectors inited by `sub_6C7EE0` at `+0x20/+0x28/+0x30/+0x40`; `+0x48` byte 0 (`sub_17BD3F0`). `sub_17CA4E0` writes byte `+0x0C` (state 1/3) and dword `+0x20` (519390/519391) + option arrays. `sub_1B6D840` writes `+0x08` refcounted ptr, `+0x28/+0x2C` from contract object, item fields at item pointer `+0x18`/count `+0x1E` (item state `+0x08` 7/4, floats `+0x14/+0x24`, `+0x2C/+0x30`), initialized from manager template `this+360` via `sub_FC4400`.
- `vtable 0x026F9960` (`xrefs_to` = 5): ctor `sub_1802800` (`0x180280B`), `0x1810561`/`sub_1810580` dtor, `sub_181AAC0`, `sub_1875EB0`. Entries include `0x1810580, 0x1243A70, 0x1810500, 0x18105C0, 0x18027F0, 0x1802820, 0x1875EB0, 0x64A080, 0x1810690, 0x1810610, 0x18106D0, 0x1802840, 0x1802850, 0x1874D50, 0x1810790, 0x752930, 0x18107C0, 0x18028D0, 0x1423420, 0xFC8D30, 0x181AAC0,...`; `sub_1810500`/`sub_18105C0` are stream read/write of the payload + byte+84; `sub_1802840` = `return off_2A0AA54` (used by `sub_130D6C0`/`sub_130D8C0` etc.); `sub_1810690`/`sub_1810790` are dtors for other vtables; no `setText` (`0x0268CB58`) or MenuManager call appears in these methods.

### 2.2 Enqueue into global manager `dword_2ABEAC4` (CONFIRMED static; this corrects any assumption that 0x1C/88B objects are merely registry entries)
- `sub_649FE0` disasm (`0x649FE0`): `push [ebp+arg0]; push ecx; mov ecx, dword_2ABEAC4; call sub_4545A0; retn 4` → `this` of `sub_4545A0` is **`dword_2ABEAC4`** (global 72-byte manager created by `sub_450EA0` via `sub_A085B0(0x48,4)`; `sub_450EA0` also calls `sub_44EBD0` creating pools `dword_2ABEAB8/ABC/AC0`); stack args = request object + context (`sub_6E5470()`).
- `sub_4545A0` (`0x96`): locks `dword_2ABEAC4+8`; `entry = sub_4526A0(dword_2ABEAC0)`; `sub_434DF0(entry, request, context)` sets `entry+4=request`, `entry+8=shared_ptr(context)`; appends `entry` to vector at `dword_2ABEAC4+0` (count at `+6`). `sub_4526A0` is a 12-byte pool allocator; allocated node vtable = `off_1E418D4` (xrefs `0x4526D2`, `0x452838`; slots `0x42EE30`, `0x455F30`, `0x444430`), `entry+0` = node vtable.
- `sub_450EA0` (initializer, xref from `sub_47F950`) sets `dword_2ABEAC4 = v1`; `sub_45C130` thunk bytes `8B 0D C4 EA AB 02 E9 85 99 FF FF` = `mov ecx, dword_2ABEAC4; jmp 0x455AC0`; xref to thunk at `0x47173A` inside `sub_470B00` (size `0xF31`, frame/tick caller).
- **Pump `0x455AC0` (decompiled):** locks `dword_2ABEAC4+8`; iterates timed 48-byte entries (`+64` array, count `+70`), firing `sub_454710(topic, subscriber)` or `sub_796470(obj, 0)`; then drains the request vector (`+0`/count `+6`) via **`sub_43BBE0`**: for each entry calls virtual slot 2 (`*(*entry)+8`) = `0x444430` → `sub_43E960` (pool/node release/recycle path). **No direct call to a virtual render method on the 88-byte request or to `setText`/MenuManager was observed in the pump path.**
- **Consumer/renderer verdict:** **UNPROVEN.** The request reaches `dword_2ABEAC4` and the pump runs from `sub_470B00`, but the link from the 76-byte payload to a visible menu/Flash widget and to any accept/reject callback is not located. Subscriber dispatch path `sub_796470` (size 0x359; earlier: virtual `(*a2+20)` → reads `v5[5]`, message/event pump) is the most likely downstream mechanism but not tied to request/contract/pigeon in code examined.

### 2.3 Generic 2-button dialog path / `sub_17CA4E0` case 2 (target 2)
- `sub_17CA4E0` (222 lines, Phase 2 + unchanged): fills 76-byte payload for cases 1..5 with hardcoded UTF-16 dev strings; case 2 sets option IDs `282010` ("accept") and `282011` ("decline"), state byte `+3=1`; no callbacks installed.
- Shared IDs usage: `282010`/`282011` immediates occur in `sub_17CA4E0` (`0x17CA853`/`0x17CA8A8`), `sub_1323640` (`0x13236B1`/`0x13236B8`), `sub_188B980` (`0x188B9CB`/`0x188B9D2`), and undefined region `0x1A2C6ED`/`0x1A2C6F4`.
- `sub_1323640` (size `0x19E`, only xref from `sub_1343950`): builds a 2-option menu with `sub_FF4B80`/`sub_FF4BE0`/`sub_FF4C10`/`sub_FFB5C0`; item 0 id `282010` callback `sub_1311C30`, item 3 id `282011` callback `sub_1311C60`; `sub_1311C30/60` (disasm) set state `[esi]=9`/`[esi]=3` if `sub_1331000` allows, calling `sub_1343950`.
- `sub_188B980` (size `0x125`): only caller `sub_1897110` (size `0x49`), which calls `sub_1495090(v4, v5, "GcLBoardgame")` then `sub_188B980(this)` — **GcLBoardgame dialog, not contracts**; callbacks `sub_1885F20`/`sub_1885F60` call `sub_A014A0` on UI objects (`off_2A0F9D8` etc.).
- **Verdict:** these are generic 2-button dialog helpers; **no dialog path leads to a contract offer, mission accept, or reject outcome** in the code located. `sub_17CA4E0` case 2 callers: `sub_130D6C0` (size `0xF6`, builds payload, fills from `*(dword_4DE6D48+2116)`, submits via `sub_FC4500`) and thunk `0x012B22B0` (pointer at `0x029F9470`, `xrefs_to=0`); case 2 dev-only vs real contract path = **UNPROVEN** (dev placeholder strings + no contract-class link; `sub_130D6C0`'s data owner untyped).

---

## 3. Manager chain & contract data / fail action (target 3)

### 3.1 Address corrections (CONFIRMED static bytes)
- **`0x02A857A0`** is not a descriptor base: it lies inside the 0x20-byte class-info row table starting at `0x02A85758` (`0x2A85740`: `... 08 57 a8 02 28 57 a8 02 40 74 a8 02 a0 74 a8 02`; row at `0x2A85758`: flags `0x02000001`, hashes `0xC6BD5715`/`0xC0576C2D`; rows at `0x2A85778`, `0x2A85798` with `0xEFDD2B7E` at `0x2A857A0`). It is class-info metadata (rows of 0x20 B), not a 0x60-byte class descriptor.
- **`0x02A87714`** is the `+0x14` id field of the real descriptor base **`0x02A87700`** for `AssassinContractData`:
  - `+0x00=0x02A87500` (class-info pointer), `+0x04=0`, `+0x08=0`, `+0x0C=0x0271D4E8` (`AssassinContractData`), `+0x10=0x00000002`, `+0x14=0xEFDD2B7E` = **CRC32("AssassinContractData")**, `+0x18=0xC4` size, `+0x2C=0x7FFF7FFF`, `+0x30=0x01B39400` factory (thunk `55 8B EC 8B 4D 08 5D E9 44 7F FF FF` → target `0x01B31350`), `+0x4C=0x014E52F0`, `+0x50=0x00A27040`, `+0x54=0x10`, `+0x58=4`. `xrefs_to(0x02A87700)` not directly queried; `find_bytes("E8 D4 71 02")` → `0x2A8770C` (descriptor+0x0C). The next record at `0x02A87758` is `PuppetAction` (name `0x0271D4D8`, id `0xBB96607D`, size 0x10, factory 0x01B39A40).
- **`AssassinContractManager` desc `0x02A874A0`** (name `0x0271D500`, base id `0xC62E24DD`, id `0x7BED5700` = CRC32, size `0x200`, factory `0x01B4F5C0` thunk → ctor `0x01B49670`, vtbl `0x0271F418` at `0x1B4968C`, ctor sets `dword_4E38AC4 = this` at `0x1B49761`; `xrefs_to(0x02A874A0)` = 1 data `0x02A85754`; `xrefs_to(dword_4E38AC4)` = 5 incl. `0x15EEE5C` operator slot15).

### 3.2 Manager vtable `0x0271F418` methods inspected (CONFIRMED static code shapes; runtime role UNPROVEN)
- 32+ entries: `0x1B49770` (dtor), `0x1B38F10` (slot2 stream serializer, 425 B; calls `sub_1A75160`, `sub_9F55C0/9FBBE0/9FDB00/40E330/6C7ED0`), `0x1B497A0` (slot3 builder/copy, 315 B; uses `off_2A85754`), `0x1B23940` (slot5 getter `return off_2A85754`), `0x1B2A140` (slot7 reset/dtor-like; iterates list at `this+16`/count `+22`, calls `(*elem vtable)+28`, resets `this+360`, `this+80`, `this+216`, etc.), `0x1B449D0` (slot14, 144 B; binds `this+496` via `sub_777350` to `sub_6E35C0`/`sub_5D8B20`/`sub_6E5470`, then registers two subscribers with `sub_796370`: `this+460` callback `0x1B3E6D0`, `this+472` callback `0x1B391B0`), `0x1B2A200`/`0x1B2A240` (slots 18/19; iterate list at `this+16`/count `+22`, call element sub-object `(*(*(elem+12)+68))` / `+72`), `0x1B49B60` (slot23 dtor), `0x1B39AA0` (slot25 stream serializer for `off_2A85B40`), `0x1B44BF0` (slot26 builder using `off_2A85B68`), `0x1B23A50` (slot28 getter `return off_2A85B68`), `0x1B2A870` (slot29 cleanup loop on sub-list `this+4`/count `+10`, calls vtable `+28`), `0x1B49BB0` (slot31 dtor for `off_271F494` class, frees string via `sub_80AC30`/`dword_2AC40F0`).
- **Event handler `sub_1B391B0`** (size `0x1D8`, registered at `this+472`): takes `Source`; resolves contract via `sub_1B2A0F0(*(Source+8), *(Source+12))`; on hit takes object `v6` and scans list at `v6+68`/count `+74` for entry with byte `+117` ≠0 and checks `*(entry+92)==2`; then calls `sub_162C700`, `sub_14E5470`, `sub_80AC30`, `sub_151A7E0`, `sub_6CB050`, `sub_F98170`, `sub_19DB360`, `sub_6F5F70`, `sub_70E810` etc. **Contract event reaction CONFIRMED static shape; specific event semantics (accept/fail) UNPROVEN.** `sub_1B3E6D0` (size 8) → calls `sub_1B3E5C0`; role UNPROVEN.
- **Native "generate new contract" API:** **NOT FOUND / UNPROVEN.** Manager list pointer at `manager+16`, count at `+22`; inspected vtbl methods only read/iterate/serialize/copy or register subscriptions; no method allocating a new `AssassinContractData` and inserting it into the list was located. `AssassinContractData` factory thunk → `0x01B31350` not decompiled (undefined/mid).

### 3.3 `ActionAssassinContractFail` & display string helpers
- Descriptor `0x029D4F70` (name `0x026E21CC`, base id `0xA02405B7`, id `0x0536E003` = CRC32, size `0x24`, factory `0x016C51A0` → vtbl `0x026E5540`, `[esi+0x20]=0x04DD5F8C`) unchanged. Vtbl `0x026E5540` entries: `0x16B24D0` dtor, `0x16A4E20` stream serializer (`sub_9F55C0(a2, 1608174496, this+8, off_29CB160)`), `0x16A4E60` builder via `sub_A38120(off_29CB164,...)`, `0x169C910` getter `return off_29CB164`, `0x169C920` → `sub_1B39150(this+32)`, plus generic slots (`0x408BA0`, `0x429B10` returns `this+3 && *v1`, `0x17591A0` const true, `0x411C90/0x4169E0/0x411CF0/0x416A20` UI/action slots, `0x1BFF690` is an IDA-named `Concurrency::SchedulerBase::IsUMSScheduler` 10-byte function — likely unresolved/mislabeled region, not contract logic). **No mission-fail API found; runtime execution UNPROVEN.**
- `"Assassin Contract" 0x026C0D84` → xref `sub_140E130` label/category formatter; `"Homestead" 0x026C06A8` → xref `sub_1406C70` enum→display-name switch (case 21). Unchanged; not contract flow.

---

## 4. Pigeon emission edge (target 4) — still BLOCKED

- **Status unchanged from Phase 2 (same SP IDB, no save in between):** `ShowPigeonCoopMenuEventSeed` `0x02686788` / `ShowPigeonCoopMenuEvent` `0x026867A4` have **0 `xrefs_to`**; descriptor bases `0x0289C628`/`0x0289C688` referenced only as data from descriptor list `0x02897190`/`0x02897194`; `off_2897190` referenced only by getter `sub_FC8680`, builder `sub_FD2BC0` (`0xFD2BCA`), and registration `sub_1A66EA0` (`0x1A7139B`); builder `sub_FD2BC0` referenced only from event vtable `0x02688440`; factories/ctors `0xFD2B70`/`0xFD2BF0` have 0 xrefs; event ids `0x9ED1F5B0`/`0xC55CF984`/`0x3AE012B2`/`0xF89B9074` have 0 immediate refs in SP; `find_bytes` for `B0 F5 D1 9E` / `84 F9 5C C5` hits only descriptor `+0x14` (`0x0289C63C`, `0x0289C69C`).
- New context from manager: `sub_796370` is a generic subscriber registration used by many systems and by `AssassinContractManager` slot14 (`sub_1B449D0` → this+460/472) and event handler `sub_1B391B0`; `sub_796470` is the generic subscriber/event dispatch; `sub_45C130`→`0x455AC0` pump runs from `sub_470B00`. **No pigeon descriptor/event id reference exists in any of these paths.**
- **METHOD / COVERED / NAMES:** METHOD = `xrefs_to` + `find(immediate)` + `find_bytes` LE pointer scan + decompile of event/vtable helpers (SP session Phase 2 `c89a3cc3` + current SP IDB; MP session `1ee1ad5e` zero results); COVERED = SP IDB + MP IDB; NAMES = `ShowPigeonCoopMenuEvent`, `ShowPigeonCoopMenuEventSeed`, `pigeon`, `coop`, `AAE_InteractWithPigeonCoup` (MP strings cache regex also 0). **Emission edge: BLOCKED/UNPROVEN** — no interaction emitter, no listener/handler, no cutscene/menu call located; stop per instruction.

---

## 5. MP IDB & localization (target 5)

- **MP IDB `D:\AC4-RE\ida\AC4BFMP.exe.i64` (session `1ee1ad5e`, imagebase `0x400000`, strings cache 80,077):** `find(immediate, 0xB2443FA3)` → 0; `find_bytes("A3 3F 44 B2")` → 0; event ids `0x9ED1F5B0`/`0xC55CF984` immediate/bytes → 0; strings regex `(?i)pigeon|AssassinContract|NavalContract|MenuOperator|ShowPigeonCoop` → total 0. Closed `save:false`. **So `0xB2443FA3` (AssassinContractMenuOperator id) is absent from both SP and MP IDB loaded images/string caches.**
- **Localization:** `.forge` inner `LocalizationPackage` payload decode remains **UNPROVEN**; no project decoder located/used. Phase 2 coverage stands: `DataPC.forge` #53 (`LocalizationPackage_English_Subtitles`, 283,198 B decompressed, sha256_stored `eb084a93…`, sha256_decomp `17a283a9…`) and #61 (`LocalizationPackage_English`, 760,165 B decompressed, sha256_stored `fae469ff…`, sha256_decomp `70852236…`), 1,043,273 payload bytes searched with 0 hits for pigeon/coop/contract/accept/decline; high-entropy inner encoding not decoded. Remaining `.forge` files (61) and MP localization not covered. (A project file `HASH-LOCALIZATION-RESOLUTION.md` exists in the canonical phase5/re directory from another task; its contents were not evaluated here.)

---

## Call graph — proven vs blocked

```
Pigeon side (BLOCKED):
[interaction/trigger] --X no code ref--> ShowPigeonCoopMenuEventSeed/Event descriptors
   (0x0289C688/0x0289C628) -> off_2897190 -> builder sub_FD2BC0 (vtable 0x02688440 only)
   --X no listener/handler/cutscene/menu call--> [UNPROVEN pigeon coop menu]

Contract side (static data path CONFIRMED; trigger & renderer UNPROVEN):
AssassinContractManager desc 0x02A874A0 -> factory 0x01B4F5C0 -> ctor 0x01B49670 -> vtbl 0x0271F418
   sets dword_4E38AC4 = manager; list at manager+16 / count +22
   slot14 0x1B449D0 -> sub_796370(subscriber this+460 cb 1B3E6D0, this+472 cb 1B391B0)
AssassinContractData desc 0x02A87700 (name 0x271D4E8, id 0xEFDD2B7E, size 0xC4, factory 0x01B39400)
AssassinContractMenuOperator desc 0x029B12D8 -> factory 0x015EEE30 -> ctor 0x015E1B70 -> vtbl 0x026D98C8
   slot15 0x015EEE40 -> sub_1B6D840(manager=dword_4E38AC4, handle=[arg8+0x50], 76B payload)
        -> sub_FC4500(payload, 0) -> sub_FA2C20 alloc 88B -> sub_1802800 ctor vtbl 0x026F9960
             -> sub_FC4400 copies 76B to +8; byte +0x54=mode
             -> sub_649FE0(req, sub_6E5470()) -> sub_4545A0(dword_2ABEAC4, req, ctx)
                  -> node (vtbl off_1E418D4) appended to dword_2ABEAC4 vector +0/count+6
   slot16 0x015EEEC0 polls state this+0xB8 (0x7FFFFFFF/-1/0)
        X  who invokes slot15/16 (operator dispatcher/instance creation) UNPROVEN
        X  who renders 76B payload in a widget/Flash/MenuManager and dispatches accept/reject UNPROVEN
        X  no native "generate new contract" API located

Global request/event manager dword_2ABEAC4 (created by sub_450EA0):
   pump sub_45C130 = thunk (mov ecx,dword_2ABEAC4; jmp 0x455AC0), caller sub_470B00 @0x47173A
   +0x455AC0 processes timed 48B queue (+64/+70) via sub_454710 / sub_796470
   drains request vector via sub_43BBE0 (calls node vtable slot2 0x444430 -> sub_43E960)
        X  exact consumer/renderer of 88B request UNPROVEN

Generic dialog path (NOT contract):
sub_17CA4E0 (76B payload, dev placeholders; case2 IDs 282010/282011)
   <- sub_130D6C0 (submits via sub_FC4500) / thunk 0x12B22B0 (ptr 0x029F9470)
sub_1323640 (callbacks 1311C30/60) <- sub_1343950; sub_188B980 (callbacks 1885F20/60)
   <- sub_1897110 -> sub_1495090(..., "GcLBoardgame")   [boardgame dialog, confirmed unrelated]
        X  no dialog path -> contract offer / accept / reject
```

## Next static actions (exact missing proof)
1. **Find slot-15/16 invoker:** locate the generic `*MenuOperator` dispatcher/base class with id `0x3A4FAB15` (all `*MenuOperator` descriptors share this base id) and find code that calls operator vtable offset `+0x3C`/`+0x40` or creates instances from descriptors `0x029B12D8`/`0x029D...`; inspect `sub_1A66EA0` class registration and the generic `MenuOperator` base class factory/vtable. Also trace `sub_169C920`/`sub_1B39150` (contract object getters) and `sub_1B3E5C0`/`sub_1B3E6D0`.
2. **Find 88-byte request renderer/consumer:** trace `dword_2ABEAC4` drained/processed paths (pump `0x455AC0` → `sub_43BBE0` → `0x444430` → `sub_43E960` node lifecycle; `sub_796470` subscriber dispatch; `sub_454710`), and find where `off_26F9960` request payload or `sub_FC4400` copy is consumed by a UI/Flash/MenuManager widget. Check `sub_1802840`→`off_2A0AA54` and `sub_130D6C0`'s data owner `*(dword_4DE6D48+2116)`.
3. **Accept/reject outcome:** identify where the menu item callbacks for `sub_17CA4E0`-built items are attached (via `sub_FAAA10`/`sub_FC4160`/`sub_FF4C10` fields or consumer of 76-byte payload), and whether any path reaches a mission-accept API / `AssassinContractManager` event handler `sub_1B391B0`.
4. **Native generation API:** inspect `AssassinContractData` factory `0x01B31350` and the list ownership at `manager+16`/`+22` (writers); no create/insert API located yet.
5. **Pigeon emission:** still blocked; next action would require hash-dictionary/forge data search for `PigeonCoop*`/`PigeonApproachEvent`/`GcLPigeon` and any script/data-driven event firing of `0xC55CF984`/`0x9ED1F5B0`, or `.forge` contract/pigeon resources (not in IDB).
6. **Localization:** decode `LocalizationPackage` inner format or reuse extracted localization data; MP forge localization not covered.
7. **Scope note:** SP+MP IDB searched; 61 `.forge` files other than `DataPC.forge` entries #53/#61 not searched for text; MP binary absence check is for loaded image/string cache only, not MP `.forge`.
