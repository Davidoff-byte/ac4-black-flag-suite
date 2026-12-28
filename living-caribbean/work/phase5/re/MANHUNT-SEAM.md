# MANHUNT-SEAM — static IDA proof pass for notoriety / wanted-hunter / witness / special-NPC seams

Task: NATIVE-P3-MANHUNT (static only; no game launch/install/input; no source/build/frozen-doc edits; no IDB mutation/save — only `get_bytes`/`disasm`/`decompile`/`xrefs_to`/`find_bytes`/`entity_query`).
Date: 2026-12-21. Allowed write: this file only.

## 0. Sessions, tools, non-empty proof

| Item | Value |
|---|---|
| SP IDB | `D:\AC4-RE\ida\AC4BFSP.exe.i64`, IDA session `lbgroup` (opened headless, auto-analysis ready, hexrays ready, imagebase `0x400000`, strings cache 110,332). Earlier session `ac4sp_naval` expired mid-pass; all results below re-run/re-read in `lbgroup`. |
| MP IDB | `D:\AC4-RE\ida\AC4BFMP.exe.i64`, IDA session `0ca9abcf` (opened headless, read-only; strings query only). |
| Non-empty proof | `get_bytes` at `0x02A199A0` / `0x028D5D20` / `0x02698C50` returned 64/64 bytes each (ASCII `"ModifyNotorietyWantedHunterSpawningRateAction"` at `0x02698C50`); `decompile 0x0127F100` returned 27 lines; `decompile 0x01148EE0` returned 26 lines; `xrefs_to 0x4DECBE0` returned 60+ (truncated, `xref_count`>60); `find_bytes "83 2e 5a 6c"` returned 1 match `0x2a199b4`; `entity_query strings` witness/notori/hunter regex returned total 91 (SP) and 48 (MP). |
| No IDB mutation | No `define_func`, `define_code`, `patch`, `rename`, `idb_save` was called. Undefined code was read with `get_bytes`/`disasm` only. |

## 1. Confirmed class-info descriptors (layout + bytes)

Observed descriptor layout (64-byte rows; matches all rows read): `+0x00` dependency/base-info ptr (often 0), `+0x0C` ptr to class-name string, `+0x10` dword type hash, `+0x14` dword class id, `+0x18` dword object size, `+0x2C` `FF 7F FF 7F` sentinel, `+0x30` constructor/factory VA (sets vptr). Descriptor table entry pointer sits next to the row (e.g. `0x02A168C8` holds `0x02A199A0`; `0x028CC4CC` holds `0x028D5D20`).

| Class | ci VA | id / type | size | ctor (`+0x30`) | vtable | Verify |
|---|---|---|---|---|---|---|
| `NotorietyWantedHunterSpawnedEvent` | `0x02A199A0` (name ptr `0x026FAD40`) | `0x6C5A2E83` / `0xFA6F25A3` | `0x08` | `0x01882E80` | `0x026FCA18` (ctor writes it) | bytes 64/64; id byte-pattern `83 2e 5a 6c` unique in SP at `0x02A199B4` |
| `ModifyNotorietyWantedHunterSpawningRateAction` | `0x028D5D20` (name ptr `0x02698C50`) | `0x95E61BE7` / `0xA02405B7` | `0x28` | `0x0114D620` | `0x02699C30` | bytes 64/64; id pattern `e7 1b e6 95` unique in SP at `0x028D5D34` |
| `ActionNotoriety` | `0x02907690` (name ptr `0x026A7830`) | `0x806F4B84` / `0xA02405B7` | `0x40` | `0x01283F60` | `0x026A8280` | bytes 64/64 |
| `NotorietyComponent` | `0x02900418` (name ptr `0x026A3C38`) | `0x370AB4A0` / `0x5028334A` | `0xCC` | `0x0127A440` | (runtime vt `0x026A5F78`, size 0xCC confirmed bytes) | bytes 64/64 |
| `NotorietyLogic` | `0x029502E0` (name ptr `0x026B70AC`) | `0xEB5D07A8` / `0x63CDD027` | `0x160` | `0x013C9FD0` (not IDA function; code) | (runtime vt `0x026BBE68`, size 0x160 confirmed bytes) | bytes 64/64 |
| `CSrvWitnessPropagation` | `0x029243B0` (name ptr `0x026AFC60`) | `0x32191DBC` / `0x4510152E` | `0x5C` | `0x0133CFE0` | `0x026B1E38` | bytes 64/64; name ptr pattern `60 fc 6a 02` unique in SP at `0x29243BC` |
| `WitnessEvent` | `0x029D7790` (name ptr `0x026E1C50`) | `0x40E3EABD` / `0xAB86EE9A` | `0x18` | `0x016B5E00` | `0x026E47C4` (ctor writes it) | bytes 64/64; ptr to ci at `0x029D2198` |
| `WitnessEventSeed` | `0x029D77F0` (name ptr `0x026E1C3C`) | `0xFC27D415` / `0x3AE012B2` | `0x24` | `0x016B5E40` | not read | bytes 64/64; descriptor ptr at `0x029D2298` |
| `WitnessPlayerEventSeed` | `0x029D7850` (name ptr `0x026E1C24`) | `0x86C628CC` / `0x3AE012B2` | `0x24` | `0x016F4280` | `0x026EB370` (ctor writes it) | bytes 64/64; descriptor ptr at `0x029D229C` |
| `ActionDisableWitnessPropagation` | `0x0299C320` (name ptr `0x026D1CA8`) | `0x51AF995E` / `0xA02405B7` | `0x28` | `0x01561020` | `0x026D3D20` (ctor bytes at `0x1561020`) | bytes 64/64; ctor prologue `55 8b ec 56 8b 75 08` |
| `MissionActionDisableWitnessPropagation` | `0x02A383E8` (name ptr `0x02704F6C`) | `0x17C8E1C4` / `0xE9B071F0` | `0x4C` | `0x01924CE0` | not read | bytes 64/64 |

Note: `WitnessEvent` descriptor (`0x029D7790`) IS present in SP binary bytes (prior `kb-inventory` M07-029 negative was a class-info-index lookup miss, not absence).

## 2. Action dispatch mechanism and current-value semantics

**Dispatch:** all four action classes follow the same vtable layout: **execute = slot 22 (vtable offset `+0x58`)**, **undo/restore = slot 23 (`+0x5C`)**. Modify-action extras: copy/clone at `+0x0C` (`0x0114D680`, calls `sub_A38120(off_28CC4CC,...)` and copies float `+32`/byte `+36`), type-descriptor getter at `+0x14` (`0x01147ED0` returns `off_28CC4CC`, the global holding `0x028D5D20`).

| Action | vtable | `+0x58` execute | `+0x5C` undo/restore | evidence |
|---|---|---|---|---|
| `ActionNotoriety` | `0x026A8280` | `0x0127F100` (xref at `0x26A82D8`) | `0x0127F180` | bytes + decompile |
| `ModifyNotorietyWantedHunterSpawningRateAction` | `0x02699C30` | `0x01147EE0` | `0x01147F60` | bytes + decompile; ctor `0x114D620` sets `off_2699C30`, `+32 = 0x43960000 = 300.0f`, `+36 = 1` |
| `ActionEnableNotorietySystem` | `0x0269A2D8` (base inferred; slot `0x269A330` -> `0x01148EE0`, `+0x5C` `0x269A334` -> `0x01148F20`) | `0x01148EE0` | `0x01148F20` (`sub_126F910(manager, *(this+34))`) | xref at `0x269A330`, bytes at `0x269A300..` |
| `ActionDisableWitnessPropagation` | `0x026D3D20` | not decompiled (factory `0x1561020`) | — | bytes only |

**Generic caller of slot `+0x58` NOT located** (LEAD ONLY). Raw byte scans for `call [reg+0x58]` (`FF 50 58`..`FF 57 58`) returned 0; `mov reg,[reg+0x58]` patterns are numerous and not resolved. Mechanism is established by vtable-slot consistency + undo sibling, not by a call-site.

**Current-value (snapshot/restore) semantics:**
- Notoriety singleton pointer = `dword_4DECBE0` (`manager`). Fields evidenced: `+0x0C` ptr (to entity container with ptr `+0x100`, u16 count `+0x106`), `+0x9C` float spawn-rate override, `+0x178` byte (rate override active), `+0x179` byte, `+0x23B` byte, `+0x239` byte (notoriety value), `+0x23C` byte (system enabled), `+0x260..+0x27F` spawn-timer block (see §3).
- `ActionNotoriety::execute` (`0x0127F100`): if `[this+32] != -1`: saves current values into the action: `+48 <- manager[0x239]`, `+47 <- manager[0x179]`, `+52 <- sub_1238F40([this+40])`, `+60 <- manager[0x23C]`, `+56 <- sub_1239030([this+40])`; then `sub_126F910([this+46])`, `sub_126FAC0([this+32], [this+36], [this+44], [this+40], 1, 1)`, then writes `manager[0x239] = [this+45]`. Undo `0x0127F180` calls `sub_126FAC0([this+56], [this+52], [this+47], [this+40], 1, 1)`, restores `manager[0x239] = [this+48]`, `sub_126F910([this+60])`.
- `ActionEnableNotorietySystem::execute` (`0x01148EE0`): saves `manager[0x23C]` into `[this+34]`, calls `sub_126F910([this+32])`; if `[this+33]` and entity array non-empty, iterates entities (`+0x100`/`+0x106`). Undo `0x01148F20` = `sub_126F910(manager, [this+34])`. `sub_126F910`: if `manager[0x23C]` changes it writes the flag; when set to 0 and `manager[0x23B]` was 1 calls `sub_12645A0(0)`, `sub_9FDE20(*(manager+12))`, clears `manager[0x23B]`; if set calls `sub_126B810(manager)`.
- `sub_126FAC0`: if `a4` calls `sub_12645A0(0)`; if `manager[0x179] != a4` writes `manager[0x179]=a4` and (when `manager[0x23C] != 0`) writes a small event/state `+24=a4, +8=1` via `sub_1266870()` then `sub_649FE0(manager+0x1F8)`; then `sub_13CA0D0(...)` if `*(manager+12)`, and `sub_13CEB80(...)`/`sub_138FAA0(...)` depending on `manager[0x23B]`.
- `ModifyNotorietyWantedHunterSpawningRateAction::execute` (`0x01147EE0`): `sub_1238FB0(manager, [this+32])` sets `manager[0x178]=1, manager[0x9C]=[this+32]` (float bits; default `300.0f`); if `[this+36]` and `manager[0x278]` then copies `*(manager[0x27C])` base pair into `manager[0x260]/[0x264]`, clears `manager[0x270]/[0x274]`, `manager[0x278]=0`, mirrors base into `manager[0x268]/[0x26C]`, then `sub_408D70(manager+0x260, sub_1238FF0(manager))`: sets expiry QWORD at `manager+0x268` = base + `30000 * rate` ms, `manager+0x270/0x274 = 0`, `manager[0x278]=1`. Undo `0x01147F60`: `manager[0x178]=0; manager[0x9C]=0`. `sub_1238FF0` returns `manager[0x9C]` if `manager[0x178]` else `manager[0x98]`.

## 3. Consumer of the spawning-rate action -> SP entity-spawn call path

The consumer of `manager[0x178]/[0x9C]` and of the `manager[0x260..0x27C]` timer is **`0x013CE110`** — a large real function (`0x013CE110..~0x013CE963`, prologue `53 8B DC 83 EC 08 83 E4 F0 ...`) that IDA mis-bounds as `sub_13CE100` (8 bytes) + undefined region. (Proved with `get_bytes 0x013CE100` size `0x870` + `disasm 0x13CE110`; no `define_func` used.)

Confirmed static flow inside `0x013CE110` (`edi = this->+0x0C`; `[edi+0x10C]` = notoriety manager — same offsets/accessors as `dword_4DECBE0`):
1. Reads player/world state (`[edi+0x84]`, vtable calls), `sub_11CE080`; early-out if no player/actor (`sub_FB3220`, `sub_F919A0`, vtable `+0x54`).
2. If `edi[0x128] != 0`: checks `sub_FB3220(...)[0x39A] == 0` -> `sub_41C490([edi+0x10C]+0x260)` (timer start), clears `edi[0x128]`.
3. **Timer check:** `eax=[edi+0x10C]`; if `byte [eax+0x278] != 0`: loads `edx=[eax+0x270], ecx=[eax+0x274]` (or if zero, the pair at `[[eax+0x27C]]`), compares against `[eax+0x268]/[eax+0x26C]` deadline; if **current < deadline -> skip spawn** (`0x13CE277`/`0x13CE285`).
4. **Gate:** `word [eax+0xA6] >= [edi+0xBC]`, actor exists and `byte [eax+0x3A8] != 0`; reads manager `[eax+0xA0]` array at index `[edi+0xBC]`, uses `[edi+0xF4]/[0xF8]/[0xFC]` counters, `sub_1944CD0(manager[0x1F4])`.
5. **Creation/spawn:**
   - allocates `0x60`-byte object via `sub_A085B0(0x60,4,...)`/`sub_4061F0`, ctor **`sub_501D70`** (vtable `0x01E4A278`, sub-object vtable `0x01E4F5EC`), `sub_4FED70(obj,1)`, `sub_4FB170(obj,4)`;
   - `sub_E10E50(obj)` -> optional sub-object configured with floats (`sub_19C52F0`/`sub_19C5330` from `dword_25EE3E0`/`flt_26924C4`), `sub_4EFD00(obj)[0x14]=0`;
   - allocates `0x98`-byte object via `sub_197B9A0` (vtable `0x0270A538`), `sub_12FBD20(obj, src+4)` (copy vector), `sub_4FEE80(obj, 5, newobj)`;
   - **`sub_569560(obj, &edi+0x5C, <world/current-pos>)`** -> calls virtual slot **`+0x84` (132)** of global `dword_2AC1E88` object with `(a3, a1)` -> returns created handle, then `sub_79C6C0`, `sub_79B8D0`; then `sub_59A8D0(list, obj, 0)`; loop advances counters (`edi[0xF4]`, `edi[0xFC]`, `[ebp-0Ch]`, `[ebp-4]`, bounded by `< 4`).
6. **Re-arm:** `ecx=[edi+0x10C]; esi=ecx+0x260; call sub_1238FF0` -> `sub_408D70(manager+0x260, rate)` -> next deadline.

Type-helper semantics (`0x1E4A278` class): `sub_4FED70` switches on mode `1..5` and resolves ids via `dword_2AC3748` slot `+4`/`+0` type `1,2,3` (type 3 = id at `obj+36`, type 2 = model/asset?, stores at `+44`/`+50`/`+52`), `sub_4FB170` selects type `1` resource into `obj+40`, `sub_4FB270` type `2` resource. `dword_2AC3748` and `dword_2AC1E88` identities were NOT resolved in this pass.

**Verdict on §3:** CONFIRMED static: the spawning-rate action writes the same manager timer/rate fields that `0x013CE110` reads, and `0x013CE110` reaches an entity creation/spawn call (`sub_569560` -> `dword_2AC1E88` vtable `+0x84`) using a resolved id (`dword_2AC3748` type 3). **UNPROVEN:** whether the spawned entity is a land bounty-hunter NPC, a hunter ship, or another actor; no hunter archetype/classification, guard/civilian/target role, model-streaming call, or spawn-owner identity was proven. Context points to **naval wanted/hunter ships**: SP localization (confirmed static in `NEGATIVE-EVIDENCE.md`) is naval (`hunter ship`, `wanted meter`, `board reset wanted level`), SP binary contains no hunter-archetype strings (only `NotorietyWantedHunterSpawnedEvent`, `ModifyNotorietyWantedHunterSpawningRateAction`, `CraftedHunterOutfitDurangoEvent`), and the tick gates on the sea/wanted state at `[edi+0xBC]` vs manager `[0xA6]` with per-level array `[0xA0]`.

### 3.1 `NotorietyWantedHunterSpawnedEvent` emitters/consumers
- ctor `0x01882E80` (sets vtable `0x026FCA18`); clone/alloc helper `sub_1882ED0` calls `sub_A38120(off_2A168C8, a1)` then `sub_64D7D0`; `sub_1877D80` returns `off_2A168C8` (descriptor getter).
- `off_2A168C8` (global pointer to descriptor `0x02A199A0`) has **only 3 xrefs**: `0x1877D80` (getter), `0x1882ED0` (clone), `0x1A6F5CD` inside giant function `sub_1A66EA0` (size `0xd210`, likely reflection/script export table — not decompiled).
- Event id `0x6C5A2E83` occurs **only** inside the descriptor bytes (find_bytes 1 hit). No code immediate, no listener by id, no direct ctor call (xrefs to `0x1882E80` = 0).
- **Verdict:** emitter/listener code in SP exe NOT located (LEAD ONLY). Consistent with the event being produced/consumed from data/scripts (`.forge` missions or registry id lookup in `sub_1A66EA0`), not statically provable from the exe alone. No UI/event-only claim either way; this event is not on the `0x13CE110` tick path.

## 4. Witness / alert / special-NPC

- `CSrvWitnessPropagation`: factory `0x0133CFE0` calls `sub_5EF750`, sets vtable `0x026B1E38`, `sub_1332BA0`; size `0x5C`. No xrefs to factory (registry-created); class is a service object (vtable has 30+ slots). Only name/layout confirmed; propagation policy methods not individually decompiled (time-box).
- `WitnessEvent`: ctor `0x016B5E00` (bytes `55 8b ec 56 8b 75 08 8b ce e8 ...`, vtable `0x026E47C4`, fields `+8/+0xC = &dword_4DD5F8C`, `+0x10=0`, `+0x14=0xFFFF&0xFC00` style); alloc/clone helpers `0x016B5E80` (same layout, returns new event in `*(this+1)`), `0x016D9710` (same + `sub_16CB200(this)`). No caller xrefs (construct via registry).
- `WitnessEventSeed` (`0x016B5E40`), `WitnessPlayerEventSeed` (`0x016F4280`, ctor sets vtable `0x026EB370`, float const `dword_1E42328`, vector `+0x18`, byte at `+0x20`, ctor size 0x24). No caller xrefs.
- `ActionDisableWitnessPropagation` (`0x0299C320`, size `0x28`, factory `0x01561020` sets vtable `0x026D3D20`, `+8=1`, `+0x10=0`) and `MissionActionDisableWitnessPropagation` (`0x02A383E8`, size `0x4C`) exist as real actions (execute slots not decompiled; LEAD ONLY).
- **Alert predicates:** `AI_AlertState_IsInConflict 0x01013BA0`: reads word `[off_29EDE38+0x42]` as bit index; tests bit in bitset `[[this+0x1C]+0x40]` (world/entity alert bitset). `AI_AlertState_IsAlerted 0x01002E20`, `AI_AlertState_IsInvestigating 0x01013D20` exist and are called from actor/AI code (e.g. `sub_10A7840`, `sub_1247220`, `sub_133ACF0`). `AI_Detection_GetStateName 0x013DD550` returns `DETECTION` state label: `Unaware` / `Investigating` / `Alerted` / `In Conflict` (strings `0x26BF41C`/`0x26BF424`/`0x26BF434`/`0x26BF448`), reads actor/entity `+0x8E0` (2272) alert object, only xref `sub_15DEF90`. These are **generic perception state queries**; no code path joins them to notoriety/heat in this pass.
- **Silent-kill / "nobody alerted" predicate:** NOT FOUND. No function found that combines alert/witness state with a kill/notoriety change. No `Informer`/`Informant` SP class descriptor (0 in class-info; localization EN 0 per `NEGATIVE-EVIDENCE.md`; hash-dict names only). Witness concept exists only as the five witness classes above (event/seed/service/disable actions); no special-target NPC role/classification.
- **Verdict:** witness/alert machinery = LEAD ONLY; silent special-NPC predicate = **UNPROVEN / BLOCKED** (missing: identity of special NPC, kill→witness observation path, witness/alert→notoriety decrease handler).

## 5. Kill attribution and notoriety writer families

- No native event tying NPC death to notoriety/wanted level was located. `ActionNotoriety` is a script/mission action (snapshot/restore of manager fields), `ActionEnableNotorietySystem` toggles the system flag, `ModifyNotorietyWantedHunterSpawningRateAction` sets spawn rate/timer; `NotorietyWantedHunterSpawnedEvent` has no located emitter/consumer. Nothing in the examined cluster (0x1238xxx–0x1239xxx accessors, 0x13C9xxx–0x13CEBxx notoriety/wanted logic, 0x13CE110 tick) reads a kill/death record to change notoriety.
- Observer hooks in our plugin (`health_setter 0x019FB4C0`, `player_health_setter 0x0115ACC0`) are HP-setter observers; no static link from them to kill attribution or notoriety was shown → **UNPROVEN** for kill attribution (task starting fact stands).
- **Writer/encoding families on notoriety state (before any "exactly one writer" claim):**
  1. Action objects with snapshot/restore: `sub_127F100`/`sub_127F180` (direct byte write `manager[0x239]`), `sub_1148EE0`/`sub_1148F20` (via `sub_126F910` flag `manager[0x23C]`), `sub_1147EE0`/`sub_1147F60` (via `sub_1238FB0` byte `0x178` + float `0x9C`; timer fields `0x260..0x27C` via `sub_408D70`).
  2. `sub_126FAC0` writes byte `manager[0x179]` and drives `sub_1266870`/`sub_649FE0` event/state and `sub_13CA0D0`/`sub_13CEB80`/`sub_138FAA0` (entity/player notoriety values; `sub_13CA0D0` writes `this+0xBC`/`+0xD8` slots; `sub_13CEB80` writes `this+0xBC`-group and calls `sub_13CC960`; `sub_13CEB80`/`sub_138FAA0` write entity fields).
  3. Type encodings: byte flags (`0x179`,`0x23B`,`0x23C`,`0x178`), float (`0x9C`, `0x98`), 64-bit time/timer pairs (`0x260..0x27F`), dword/array (`0xA0` array, `0xA6` u16, `0xBC`), pointers (`0x0C` entity container, `0x1F0`, `0x1F4`, `0x27C`, `0x1F8` event target).
  4. Serialization: `sub_1239080` (registers `WorldNotorietyValue` `0x026A3EFC`) and `sub_125D030`/`sub_12516D0` (`WorldNotorietyValues` `0x026A3EE4`) — save/load path can write the whole state.
  5. Mission conditions/actions (`PlayerNotorietyCondition` `0x0268ACF4`, `MissionActionNotoriety` `0x02711C3C`, `MissionActionEnableNotorietySystem`, `MissionPlayerNotorietyCondition`, `Player is wanted on sea/notorious` strings `0x26C9198..0x26C9230`, `NotorietyManagerDLCAddon`) — additional writers via action dispatch.
  6. Other not enumerated (any direct accessor elsewhere; `manager` has 60+ xrefs in `xrefs_to 0x4DECBE0`, truncated; `0x1238xxx–0x123Axxx` has 201 functions). **Writer enumeration is NOT exhaustive → single-writer authority NOT established → no engine notoriety writes recommended.**

## 6. Undefined-code addresses (prologue/bytes validation; no define_func)

| Address | IDA lookup | Bytes/prologue evidence | Real code? |
|---|---|---|---|
| `0x013CE110` | inside `sub_13CE100` (size 8) / undefined | `53 8B DC 83 EC 08 83 E4 F0 83 C4 04 55 8B 6B 04 ...`; disasm 260+ insns; ends `... 5F 5E 8B E5 5D 8B E3 5B C3` near `0x13CE963` | YES — notoriety manager tick/spawner (§3); `sub_1238FF0` call at `0x13CE48B`, `sub_408D70` at `0x13CE496` |
| `0x013CE48B` | "Not a function" (`lookup_funcs`) | inside `0x013CE110` function (`call sub_1238FF0` at `13CE48B`) | YES (mid-function) |
| `0x01882E80` | "Not a function" | `55 8B EC 56 8B 75 08 8B CE E8 ... C7 06 ...` sets vtable `0x026FCA18` | YES — `NotorietyWantedHunterSpawnedEvent` ctor |
| `0x016B5E00` | "Not a function" | `55 8B EC 56 8B 75 08 8B CE E8 ... C7 06 C4 47 6E 02 ...` | YES — `WitnessEvent` ctor (sets vtable `0x026E47C4`) |
| `0x016F4280` | "Not a function" | `55 8B EC 53 56 8B 75 08 8B CE E8 ... C7 06 70 B3 6E 02 ...` | YES — `WitnessPlayerEventSeed` ctor (vtable `0x026EB370`) |
| `0x01561020` | decompile failed; xrefs 0 | `55 8B EC 56 8B 75 08 8B CE E8 ... C7 06 20 3D 6D 02 ...` sets vtable `0x026D3D20` | YES — `ActionDisableWitnessPropagation` ctor |
| `0x016B5E40` | not looked up as func; xrefs to `0x16B5E40` = 0 | factory pointer stored in `WitnessEventSeed` descriptor (`+0x30`); not read bytes | presumed code (factory) — UNVERIFIED prologue |

"Not a function" / lookup miss is treated as IDA metadata gap, not absence.

## 7. MP binary check (`AC4BFMP.exe.i64`, session `0ca9abcf`)

- MP strings (total 48 for regex `notori|witness|hunter|wanted|bounty`): `NotorietyMissionActivationEvent`, `NotorietyEvent`, `WitnessPlayerEventSeed`, `WitnessEventSeed`, `WitnessEvent`, `WorldNotorietyValue`, `ActionNotoriety`, `CSrvWitnessPropagation`, `PlayerNotorietyCondition`, `NotorietyManager`, `NotorietyLogic`, `NotorietyMissionData`, `NotorietyMissionStep*`, `MissionActionNotoriety`, `MissionPlayerNotorietyCondition`, `NotorietyConditionClip`, `NotorietyClip`; plus MP-mode strings `Manhunt_FindAndKill_Hunters`, `Wanted_FindAndKill`, `FK_Manhunt_Hunter_Panel1..3`, `FK_Wanted_Panel1..3`, `TeamVip_Brief_VipHunters`, `HuntersDelayBeforeRespawnAllVIPs`, `AbilityHunter`, `coordinatorTreasureHunterParameters`, `TagTickBountyScore`, `viphunter`, `chesthunter`, `gamemode_wanted_2`.
- MP find_bytes (same session): `83 2e 5a 6c` (id `0x6C5A2E83`), `e7 1b e6 95` (`0x95E61BE7`), `4d 33 bb 76` (`BountyHunter` crc `0x4D33BB76`), `0d b0 c5 0f` (`MetaBountyHunterSpawner` `0x0DB0C51F`) = **0 hits each**. MP string list contains **no** `NotorietyWantedHunterSpawnedEvent`, **no** `ModifyNotorietyWantedHunterSpawningRateAction`, **no** `BountyHunter`/`MetaBountyHunterSpawner`/`ActionWantedSpawnHunters`.
- Conclusion: **"hunters exist only in MP" is NOT supported.** The notoriety hunter-spawn event/action classes are SP-only (present in SP, absent from MP strings/bytes); MP has separate `Manhunt_FindAndKill_Hunters`/VIP-hunter mode strings and the shared notoriety/witness core. `BountyHunter*`/`MetaBountyHunterSpawner`/`ActionWantedSpawnHunters` remain hash-dictionary-only in both binaries (crc byte patterns 0 in SP earlier and MP here).

## 8. Per-spec verdicts (N-MAN-1 prerequisites)

| Spec item | Verdict | What is proven | Missing proof |
|---|---|---|---|
| **Native full-model bounty hunters** | **LEAD ONLY / BLOCKED** | SP has `ModifyNotorietyWantedHunterSpawningRateAction` (ci `0x028D5D20`, execute `0x01147EE0`) writing manager rate `+0x9C`/flag `+0x178` and timer `+0x260..+0x27C`; SP tick `0x013CE110` consumes that timer/rate and calls entity spawn `sub_569560` -> `dword_2AC1E88` vtable `+0x84` using a `0x60`-byte spawn object (`sub_501D70`, vtable `0x1E4A278`) and id resolver `dword_2AC3748` type 3; SP localization is naval wanted/hunter ships | Spawned entity class/archetype (ship vs land NPC), full-model/hunter archetype, guard/civilian/target role, spawn owner identity, model-streaming call; `NotorietyWantedHunterSpawnedEvent` emitter/consumer; land hunter path not shown |
| **Heat decrease via silent special kill** | **BLOCKED / UNPROVEN** | Generic witness propagation service `CSrvWitnessPropagation` (`0x029243B0`), witness events/seeds, disable-witness actions, generic alert predicates (`0x01013BA0`, `0x013DD550`, states Unaware/Investigating/Alerted/In Conflict) | Special NPC/informer role (no SP class/loc EN), kill→witness observation path, "no one alerted" silent-kill predicate, witness/alert→notoriety-decrease handler, kill attribution from observer hooks, single-writer notoriety authority |

Both spec items **fail the static-proof gate** for N-MAN-1; do not implement engine notoriety writes or claim native hunters until the missing edges in §9 are closed.

## 9. Next static actions (ordered)

1. **Identify `dword_2AC1E88` and `dword_2AC3748`**: read global object vtable/class descriptors and xrefs (e.g. `sub_424530`, `sub_463020`, `sub_467B40`, `sub_4BE150`, `sub_44E830`) to name the spawn manager and the type-3 resource resolver; resolve what `sub_501D70` (vtable `0x1E4A278`) represents (ship vs actor spawner) via its descriptor/id.
2. **Name the spawn target**: trace `sub_569560` -> `dword_2AC1E88` vtable `+0x84` callee; inspect `sub_79C6C0`/`sub_79B8D0` and the created entity type; check entity/actor flags `[actor+0x3A8]`, `[actor+0x39A]`, `[edi+0xBC]`/manager `[0xA0]/[0xA6]` to decide land-NPC vs ship; search SP `.forge`/mission scripts for the class id `0x95E61BE7`/`0x6C5A2E83` (and event/action names) to find data-side callers and `NotorietyWantedHunterSpawnedEvent` listeners.
3. **Locate action dispatcher call-site** for vtable slot `+0x58`: decompile the notoriety/mission action runner (xrefs to action base virtuals `0x409?`/`0x411C90`/`0x416A20`, or script action executor) and confirm owning thread; needed before any action invocation.
4. **Witness/silent predicate**: decompile `CSrvWitnessPropagation` methods (vtable `0x026B1E38`: e.g. `0x0132D030`, `0x01316FE0`, `0x0130E6D0`, `0x0133D030`, `0x01316940`) and `ActionDisableWitnessPropagation` execute slot (from vtable `0x026D3D20` `+0x58`) to find what witness flag is toggled; trace `sub_1332BA0` and callers of `sub_13CEB80`/`sub_13CA0D0` for kill/non-kill notoriety changes; search for "special target"/mission-notoriety conditions (`MissionPlayerNotorietyCondition`, `NotorietyMissionStepKill`) and any entity role flags checked before heat decrease; re-check SP localization for special-target/informer wording variants (non-English too).
5. **Writer enumeration**: decompile `sub_1266870`/`sub_649FE0` event target at manager `+0x1F8`, `sub_13CA0D0`/`sub_13CEB80`/`sub_138FAA0`, serializers `sub_1239080`/`sub_125D030`, and mission actions; count all writers of `manager[0x239]`, `[0x179]`, `[0x23C]`, `[0x9C]`, `[0x260..]`; only then decide single-writer authority or keep sidecar read-only.
6. **Kill attribution**: identify the native NPC death/damage event (search strings/descriptors for Death/Damage/Killed events; compare `health_setter 0x019FB4C0` semantics to native damage pipeline) and check whether any death handler writes notoriety; do not assume observer hooks carry attribution.
7. **MP follow-up** (only if needed): MP has shared notoriety/witness core and MP `Manhunt_*_Hunters` UI strings; check MP `.forge` localization/scripts if any MP-only hunter behavior is suspected (not needed for SP spec).
