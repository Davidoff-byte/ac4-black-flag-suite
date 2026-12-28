# MANHUNT-SPAWN-IDENTITY — what the SP notoriety spawner actually creates

Follow-up to `MANHUNT-SEAM.md` §9 (NATIVE-P3B-MANHUNT-SPAWN). STATIC ONLY: no game launch/input, no source/build/frozen-doc edits, no IDB mutation/save, no `define_func` (only `get_bytes`/`disasm`/`decompile`/`find_bytes`/`xrefs_to`/`entity_query`/`get_string`/`lookup_funcs`). Allowed write: this file only.
SP IDB session `navalfleet2` (`D:\AC4-RE\ida\AC4BFSP.exe.i64`, headless, auto-analysis ready, imagebase `0x400000`; prior session `lbgroup` expired, same IDB). MP re-check not needed/not re-run this pass (prior pass MP results in `MANHUNT-SEAM.md` §7 stand).

## 0. Bottom line

**The proven SP spawner (`0x013CE110`) creates a SHIP spawn request, not an NPC.**
The spawn object handed to the engine spawn service (`sub_569560` → `dword_2AC1E88` vtable `+0x84` = `sub_F72ED0`) carries:
- strategy (type-3 domain) `+0x24` = **`BlobStrategyParams`** (ci `0x029A8520`),
- position params (type-1 domain) `+0x28` = **`SpawnPositionBlobParams`** (ci `0x02A5D518`), radius floats set to `650.0` / `750.0`,
- spawn-target list `+0x2C` = **`SpawnShipParams`** (ci `0x02A4A208`, object `sub_197B9A0`, vtable `0x0270A538`).

A **`SpawnNPCParams`** object is created transiently inside `sub_4FED70(obj, 1)` (`sub_4FB270(obj, 2)` → type-2 class-2 = `SpawnNPCParams`), but the tick then unconditionally calls `sub_4FEE80(esi, 5, SpawnShipParamsObj)`, which releases the existing list entry and appends the ship params object in its place (`0x004FEEA5..0x004FEEDC`). In the object passed to `sub_569560`, the spawn target is `SpawnShipParams`, not `SpawnNPCParams`.

Verdicts:
- **Native land bounty hunters with full models: NOT CONFIRMED / UNPROVEN** for this path (the only surviving spawn payload is `SpawnShipParams`; no branch in `0x013CE110` selects `SpawnNPCParams`).
- **Naval wanted/hunter ships: CONFIRMED static at spawn-request/param level** (ship spawn params + notoriety/wanted tick + naval hunter localization). Downstream ship archetype/model streaming inside the spawn service is LEAD ONLY (not traced to an archetype/model id in this pass).
- User's "bounty hunters exist with full models" claim: **UNPROVEN** as land NPCs; the statically proven SP path is a **ship** spawn from the notoriety/wanted manager.

## 1. Tool non-empty proof

`get_bytes` returned full data at every descriptor/string/table address read (e.g. 64/64 at `0x029A8580`, `0x02A19260`, `0x02A5D518`); `decompile` returned bodies for `0x4F32B0`, `0x4F33A0`, `0x4FED70`, `0x4FB170`, `0x4FB270`, `0x4FEE80`, `0xF72ED0`, `0x1442130`, `0x1430A10`, `0x1588200`, etc.; `get_string` returned 12 class names; `find_bytes` returned exact prologue/global-write hits (e.g. `a3 88 1e ac 02` → `0x6094D5`; `c7 05 48 37 ac 02` → `0x79FAD6`). No mutation tool called.

## 2. Corrected call graph (from `0x013CE110` spawn branch)

`0x013CE110` (real function start; IDB mis-bounds `sub_13CE100` = 8-byte thunk `call sub_13CC7A0; retn 4`; `0x013CE110` prologue `53 8B DC 83 EC 08 ...`) branch at `0x013CE32F..0x013CE47F`:

1. `sub_A085B0(0x60,4,...)` / `sub_4061F0(0x60,4,...)` → `sub_501D70(esi)` = 0x60-byte spawn request object (below).
2. `sub_6B0570(ecx=edi+0x84, esi)` — activates/registers spawn request with world: calls spawn obj vtable `+0x38` (`0x6C2150`), `sub_658740(obj)`, registers callback `sub_69D2F0` on `obj+0x4C` (`sub_6AB310`/`sub_10380D0`), then `sub_E10E50(obj)` = `*(obj+0x28)`.
3. `sub_4FED70(esi, 1)` (mode 1):
   - `sub_4EFCB0(obj, 1)` → `slot0(dword_2AC3748, 3, 1)` = `sub_1438E90(1)` = `0x15881D0` → **`BlobStrategyParams`** stored at obj `+0x24`.
   - switch(1): `sub_4FB170(obj, 3)` → `slot0(reg, 1, 3)` = `sub_1438FE0(3)` = `0x19D4980` → **`SpawnPositionBlobParams`** stored at obj `+0x28`.
   - `sub_4FA850(obj)` returns 0 (list empty) → `sub_4FB270(obj, 2)` → `slot0(reg, 2, 2)` = `sub_1439100(2)` = `0x189E010` (vt `0x026FD610`, slot `+0x14` = `0x18779E0` → ci `0x02A19260` **`SpawnNPCParams`**) appended to list `+0x2C`.
4. `sub_4FB170(esi, 4)` → replaces obj `+0x28` with type-1 class-4 = `sub_1438FE0(4)` = `0x19D4980` again (same class, nibble 4) = **`SpawnPositionBlobParams`**.
5. `sub_E10E50(esi)` = `*(obj+0x28)` (SpawnPositionBlobParams); `sub_19C52F0(that, 650.0f)` and `sub_19C5330(that, 750.0f)` set its floats at `+152` and `+156` (decompiled `*(float*)(a1+152)` / `*(float*)(a1+156)`). Constants: `dword_25EE3E0 = 0x44228000 = 650.0f`, `flt_26924C4 = 0x443B8000 = 750.0f`.
6. `sub_4EFD00(esi)` = `*(obj+0x24)` (BlobStrategyParams); writes `[+0x14] = 0`.
7. `sub_A085B0(0x98,4,...)` / `sub_4061F0` → `sub_197B9A0` = **`SpawnShipParams`** (vtable `0x0270A538`, slot `+0x14` = `0x197B990` → ci `0x02A4A208`); `sub_12FBD20(shipParams, *(elem+4))` copies vector from per-level entry `elem = manager[0xA0][edi[0xBC]-1]` into shipParams `+0x30`; `sub_4FEE80(esi, 5, shipParams)`:
   - asm `0x4FEEA5..0x4FEEDC`: list count `[esi+0x32] != 0`; first item `*[esi+0x2C] != shipParams` → releases old (`sub_6B3D10`/`sub_A1E800`), sets count 0, addrefs `shipParams` (`sub_6B3CF0`), calls `sub_59A8D0(ecx=esi+0x2C, shipParams, 0)` → list `+0x2C` = **[`SpawnShipParams`] only** (SpawnNPCParams released/replaced).
8. `sub_569560(esi, &edi+0x5C, world)`:
   - `sub_569560` asm: calls vtable slot `+0x84` of `dword_2AC1E88` with `(dword_2AC1E88, world, esi)`.
   - `dword_2AC1E88` global pointer is written by `sub_6094D0` (called from `sub_467B40`, which logs `"::System::ObjectModel::RegisterClasses"` at `0x1E43D30`): `sub_F86AF0()` allocates a 4-byte singleton with vtable `0x02683928`. Vtable slots: `+0x14` → `0x00F8F630` (system init, creates `dword_2AC3748`), `+0x18` → `0x00F96620` (shutdown), **`+0x84` → `0x00F72ED0`**.
   - **`sub_F72ED0(a1=world, a2=spawnobj)`** (`0x00F72ED0`, `retn 8`): `v3 = sub_4F32B0(world)` (looks up pair `key == world` in global table `dword_2AC1158` / `word_2AC115E`, returns `pair[1]`); `result = sub_4F33A0(spawnobj)` = `slot+4(dword_2AC3748, 3, *(spawnobj+0x24))` → classify strategy (`sub_1425940`) = `1` for `BlobStrategyParams` (getter `0x15881C0` → ci `0x029A8520`); then `(*(vtable+4))(v3, 1)` and `sub_5B06B0(ecx=<that result>, a2=spawnobj)`.
   - `sub_5B06B0` (`0x005B06B0`, `__thiscall`): `v2 = (*(vtable+0x28))(this, spawnobj)`; `*(v2+0x10) = spawnobj`; `sub_4EDF60(v2)`; returns `v2`. Then `sub_569560`: `sub_79C6C0(edi+0x5C, a4, a5)` and `sub_79B8D0(v2)` (activate: sets `+8/+9/+10` state, `sub_48A390`, gets vtable+0x0C object and calls its vtable `+0x88` with `v2`).
   - Downstream entity/ship archetype/model resolution inside `v3` (the object returned by `sub_4F32B0`) and `sub_5B06B0`'s `vtable+0x28` callee was **not traced to a concrete ship archetype/model id** (LEAD ONLY). The class of `v3`/its factory is not yet named; `dword_2AC1158` is runtime-populated (no static writes to the global found by `89 ?? 58 11 ac 02` / `a3 58 11 ac 02` / `c7 05 58 11 ac 02` = 0 hits).
9. After successful spawn in same tick: `sub_1238FF0(manager)` → `sub_408D70(manager+0x260, rate)` re-arms the timer; loop allows up to 4 (`cmp [ebp-4], 4; jnb skip`), checks elapsed (`sub_1944CD0(manager+0x1F4)` vs `[ebp-0Ch]`).

## 3. The two registries (`dword_2AC3748`, `dword_2AC1E88`)

- `dword_2AC3748` is a runtime singleton created in `sub_F8F630` (`0x00F8F630`, called from vtable `+0x14` of the global object): `sub_79BAB0(obj)` stores it; vtable `0x026831C8`: slot 0 = `0x1442130` (**create** by `(domain 1|2|3, class 1..6)`), slot `+4` = `0x1430A10` (**classify** object for domains 2/3). It is a 3×6 parameter/strategy factory, not an entity/archetype table:
  - **Domain 1** (`sub_1438FE0`, "SpawnPosition*" params): class 1 `0x69D130`, class 2 `0x69D160`, class 3/4 `0x19D4980` = `SpawnPositionBlobParams`, class 5 `0x14E1970` = `SpawnPositionNavigationTargetParams`.
  - **Domain 2** (`sub_1439100`, spawn target "Spawn*Params"): 1 `0x189DFA0` = `SpawnPlayerParams`, 2 `0x189E010` = `SpawnNPCParams`, 3 `0x1121420` = `SpawnObjectParams`, 4 `0x1588210` = `SpawnInventoryParams`, 5 `0x197B9A0` = `SpawnShipParams`, 6 `0x11EA2A0` = `SpawnPlayerShipParams`.
  - **Domain 3** (`sub_1438E90`, strategies/acquisition): 1 `0x15881D0` = `BlobStrategyParams`, 2 `0x138FD20` = `SphereStrategyParams`, 3 `0x609240` = `SpawnStrategyParams`, 4 `0x752610` = `SpawnAcquisitionParams`, 5 `0x1782930` = `CrowdAcquisitionParams`, 6 `0x139D170` = `NavigationTargetStrategyParams`.
- `dword_2AC1E88` = 4-byte engine/system singleton (vtable `0x02683928`, created by `sub_F86AF0` from `sub_467B40` "ObjectModel::RegisterClasses"); slot `+0x84` = `sub_F72ED0` = spawn dispatch into the world-mapped spawn service. Slot `+0x04` = `0x00F72C50` (init/dtor-ish).

## 4. 0x60-byte spawn request layout (`sub_501D70`, vtable `0x01E4A278`)

Disasm `0x00501D70..0x00501DF0` (ctor calls `sub_6BBA20`, sets vtable `0x01E4A278`, two `sub_A062A0(0)` inits at `+0x2C` and `+0x40`, sub-object vtable `0x01E4F5EC` at `+0x4C`):
| Offset | Field | Set by / value |
|---|---|---|
| `+0x00` | vptr `0x01E4A278` | ctor |
| `+0x24` | strategy object (domain 3) | `sub_4EFCB0(obj,1)` → `BlobStrategyParams` |
| `+0x28` | position params (domain 1) | `sub_4FB170(obj,3)` then `sub_4FB170(obj,4)` → `SpawnPositionBlobParams`; fields `+152`/`+156` set `650.0f`/`750.0f` by `0x19C52F0`/`0x19C5330` |
| `+0x2C` | array ptr (count `+0x32`, cap `+0x30`) | `sub_4FB270(obj,2)` → `SpawnNPCParams`; then `sub_4FEE80(obj,5,SpawnShipParams)` releases/replaces → `[SpawnShipParams]` |
| `+0x34`,`+0x38`,`+0x3C` | ptrs, ctor zero | clone copies via `sub_4FECD0`; dtor `sub_4F3330` releases |
| `+0x40` | sub-struct (`sub_A062A0`) | wait-list/links |
| `+0x48` | int 0 | ctor |
| `+0x4C..+0x5B` | sub-object vtable `0x01E4F5EC` + list links (`+0x50=+0x4C`) | ctor |

Class names are read directly from class-info descriptors (getters: vtable `+0x14` returns `off_XXXX` → global ptr → ci row at `+0x0C` name string, `+0x10` type hash, `+0x14` id, `+0x18` size, `+0x30` factory):

| Name (binary string) | ci VA | type / id | getter VA | notes |
|---|---|---|---|---|
| `SpawnShipParams` | `0x02A4A208` (name `0x027094B4`) | `0x423C7BFE` / `0x8CB9375D` | `0x197B990` | size `0x98`; ctor `0x197B9A0`, vt `0x270A538`; **final spawn target** |
| `SpawnNPCParams` | `0x02A19260` (name `0x026FAEA0`) | `0xFB7FF6A5` / `0x94D05600` | `0x18779E0` | ctor `0x189E010`, vt `0x26FD610`; **transient, replaced** |
| `SpawnObjectParams` | `0x028CA1A8` (name `0x02695EBC`) | `0x423C7BFE` / `0x6AEB1AE5` | `0x1115700` | ctor `0x1121420`, vt `0x26976F0`; not final |
| `SpawnInventoryParams` | `0x029A8580` (name `0x026D48C8`) | `0x6AEB1AE5` / `0xD920BAC7` | `0x1588200` | ctor `0x1588210`, vt `0x26D5F88` |
| `SpawnPlayerParams` | `0x02A19200` (name `0x026FAEB0`) | `0xFB7FF6A5` / `0x51BA3541` | `0x1877950` | — |
| `SpawnPlayerShipParams` | `0x028F1078` (name `0x026A041C`) | `0x8CB9375D` / `0xB65E7BCD` | `0x11EA290` | — |
| `SpawnPositionBlobParams` | `0x02A5D518` (name `0x0270E4E8`) | `0x05A88480` / `0x0B6FBC0D` | `0x19C5220` | ctor `0x19D4980`, vt `0x270FC58`; `+0x28` position params (650/750) |
| `SpawnPositionNavigationTargetParams` | `0x02986520` (name `0x026C9504`) | `0x05A88480` / `0x2C6F24AF` | `0x14AA970` | ctor `0x14E1970`, vt `0x26CB638` |
| `BlobStrategyParams` | `0x029A8520` (name `0x026D48E0`) | `0x9CC95FE9` / `0x68882CCC` | `0x15881C0` | ctor `0x15881D0`, vt `0x26D5F38`; `+0x24` strategy |
| `SphereStrategyParams` | `0x02950880` (name `0x026B6FA4`) | `0x9CC95FE9` / `0x5806157C` | `0x138FD10` | ctor `0x138FD20`, vt `0x26B9A10` |
| `SpawnStrategyParams` | `0x0277D070` (name `0x01E57B84`) | `0xB8AAA369` / `0x9CC95FE9` | `0x609230` | ctor `0x609240`, vt `0x1E581A8` |
| `SpawnAcquisitionParams` | `0x027A8890` (name `0x01E69920`) | `0xB906E397` / `0x52F96969` | `0x752600` | ctor `0x752610`, vt `0x1E69E88` |
| `CrowdAcquisitionParams` | `0x029F8258` (name `0x026F1B50`) | `0xB906E397` / `0x14B7ACBD` | `0x1782920` | ctor `0x1782930`, vt `0x26F3758` |
| `NavigationTargetStrategyParams` | `0x02950820` (name `0x026B6FBC`) | `0x9CC95FE9` / `0xA0C109E6` | `0x138FD00` | ctor `0x139D170`, vt `0x26B99C0` |

MP check not re-run; prior pass showed MP has no `NotorietyWantedHunterSpawnedEvent`/`ModifyNotorietyWantedHunterSpawningRateAction` and 0 hits for `BountyHunter`/`MetaBountyHunterSpawner` crc patterns. No new "BountyHunter*" id surfaced here — all resolved names are engine spawn-parameter class names, not `BountyHunter*`.

## 5. `0x013CE110` control/data semantics (full pass)

- `edi = [this+0x0C]` (world/notoriety context); `manager = [edi+0x10C]` (same offsets as `dword_4DECBE0`: `+0x9C`/`+0x178`, `+0x260..+0x27C`, `+0xA0`/`+0xA6`).
- Player/actor gate: `[edi+0x84]` world vtable `+8` call → `sub_11CE080`; `sub_6F5FF0`/`sub_F919A0`/vtable `+0x54`; if none or `[edi+0x128]` handling: if `[edi+0x128] != 0` and `eax[0x39A]==0` calls `sub_41C490(manager+0x260)` (start timer), clears `[edi+0x128]`.
- Timer: `byte [manager+0x278]` active; compare current time pair (`[manager+0x270]/[+0x274]` or `[[manager+0x27C]]`) against deadline QWORD at `[manager+0x268]/[+0x26C]`; if current < deadline skip. (From `sub_408D70(manager+0x260, rate)`: base pair copied from `*[manager+0x27C]` to `+0x260/+0x264`, deadline `+0x268/+0x26C = base + 30000*rate`, clears `+0x270/+0x274`, sets `+0x278=1`; `sub_1238FF0` returns `manager[0x9C]` if `manager[0x178]` else `manager[0x98]`.)
- Wanted-level gate: `word [manager+0xA6] >= [edi+0xBC]`; actor exists and `byte [actor+0x3A8] != 0`; `elem = [manager+0xA0][ ([edi+0xBC]-1) * 4 ]`; `sub_1944CD0(manager+0x1F4)` vs elapsed; max 4 spawns per pass; loops.
- **Only spawn payload is `SpawnShipParams`** (step 7 above). There is **no branch selecting `SpawnNPCParams` or land NPC** in this function; `SpawnNPCParams` is created by `sub_4FED70(mode 1)` as the default and is deterministically replaced before `sub_569560`. The notoriety manager's per-level array `[0xA0]` / index `[edi+0xBC]` (wanted level) feeds the ship params vector (`sub_12FBD20`).
- Tail `0x013CE49B..0x013CE95C` is a separate per-actor pass over `[edi+0x100]` (ptr, u16 count `[edi+0x106]`): finds nearest actor to `sub_1A04070(edi+0x390, ...)`, tests actor vtable `+0x19C` / `+0x198`, `[actor+0x5CE]`, `sub_1096350`; creates a 0x1D0-byte object via `sub_1218DA0`, copies `manager+0x134..+0x160`, calls `sub_1237DE0(obj, actor, alertFlag)` then vtable `+0x34`; sets actor bytes `+0x0C`/`+0x0D`, nearest actor gets vtable-created object `sub_13BC270` with word `0x44=0x101`, dword `0x3C=0x86C70`. This pass does **not** create any NPC from `Spawn*Params` (its 0x1D0 object is a per-actor evaluation/notification object; class not named in this pass). `0x86C70` not resolved (below localization/event id range; no id constant match in dictionary check needed for spawn identity).
- Constants: `dword_25EE3E0=650.0f`, `flt_26924C4=750.0f`, `dword_26B87EC=0x7F7FFFFF (FLT_MAX, nearest any distance)`, `dword_1E5BD40=150.0f`, `dword_1E64D70=1200.0f`.

## 6. `NotorietyWantedHunterSpawnedEvent` — 3 xrefs verdict

- `0x1877D80` (`0x01877D80`): returns `off_2A168C8` (descriptor pointer getter).
- `0x1882ED0` (`0x01882ED0`, vtable `+0x0C` of event vt `0x026FCA18`): clone/alloc `sub_A38120(off_2A168C8, a1); sub_64D7D0(v2,a2)`.
- `0x1A6F5CD` inside `sub_1A66EA0` (size `0xd210`): surrounding code (`get_bytes 0x01A6F580`) loads a long sequence of global class-info pointers (`[0x2946804]`, `[0x28FBA80]`, `[0x28FB684]`, `[0x2A6F310]`, `[0x2A168C8]` at `0x1A6F5CD`, `[0x2A55688]`, `[0x29A0CB4]`, `[0x299B2A0]`, `[0x2A066FC]` ...) into a stack array; `sub_1A66EA0` is called from `0xF72C40` (engine vtable slot 0 of `0x02683928`). This is the generic class-info/reflection table builder (or class registration list), not an event emitter/consumer.
- No direct call to ctor `0x1882E80` (xrefs 0); id `0x6C5A2E83`/type `0xFA6F25A3`/name `0x026FAD40` occur only in the descriptor. **Event emitter/consumer in SP exe: not found (LEAD ONLY / possibly script-facing or dead data).**
- Encoding families before any single-writer/exact-emitter claim: (a) generic class-info table (`sub_1A66EA0` + `off_2A168C8`), (b) reflection getter (`0x1877D80`), (c) clone/alloc path (`0x1882ED0`/`sub_A38120`), (d) direct ctor (`0x1882E80`, 0 refs), (e) id/type/name immediates (0 outside descriptor), (f) data/script consumers outside exe (`.forge`) not searched. Four+ distinct access mechanisms exist for the class descriptor alone, so no "only one writer/reader" conclusion may be drawn from exe xrefs.

## 7. What would be needed for a frozen oracle card on native hunter dispatch

1. **Finish downstream spawn identity**: name `v3 = sub_4F32B0(world)` (global pair table `dword_2AC1158`/`word_2AC115E`; static writes 0 hits → populated at runtime) and `sub_5B06B0`'s `vtable+0x28` callee; trace from `SpawnShipParams` (ci `0x02A4A208`, fields/vector from manager `+0xA0` entry) to a concrete ship archetype/model id and model streaming; confirm no land-NPC path exists anywhere (e.g. check whether another caller of `sub_4FED70(...,mode)`/`sub_4FB270(...,2)` or `SpawnNPCParams` ctor `0x189E010` is reachable from notoriety — search callers of `0x189E010`, `0x189DFA0`, `0x4FEE80`).
2. **Resolve wanted-level array semantics**: manager `+0xA0`/`+0xA6`/`[edi+0xBC]`, `sub_1944CD0(manager+0x1F4)`, `sub_12FBD20` vector format (ship list per wanted level).
3. **Event side**: search `.forge` scripts/missions for type/id `0x6C5A2E83`/`0x95E61BE7` and names; if event is only script-facing, document no native consumer.
4. **N-MAN-1 split**: the "silent special NPC heat decrease" half remains **BLOCKED** from `MANHUNT-SEAM.md` §4 (no special NPC/informer class/loc, no silent-kill predicate, no kill→notoriety link). A frozen card for "native hunter dispatch" can only be **naval wanted/hunter ship dispatch** (externally visible spawned ships when wanted level/heat rises), and still requires the downstream archetype/model proof plus single-writer authority decision for notoriety (sidecar read-only until then). "Full-model land bounty hunters" cannot be carded from current static evidence.

## 8. Next static action

Decompile `sub_5B06B0`'s vtable `+0x28` callee and the `v3` object returned by `sub_4F32B0(world)` (find runtime writers of `dword_2AC1158`/`word_2AC115E` via cross-references/search for `dword_2AC1158` addresses in code); dump `SpawnShipParams` (ci `0x02A4A208`) fields and trace its id/vector into ship archetype/model creation; check callers of `SpawnNPCParams` ctor `0x189E010` and `sub_4FB270`/`sub_4FED70` across SP to confirm whether any notoriety/land-NPC path exists.
