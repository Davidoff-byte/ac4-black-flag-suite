# HASH-LOCALIZATION-RESOLUTION — resolving P0 positive hits against AC4 SP/MP (NATIVE-P0B, 2026-12-21)

STATIC ONLY. No game launch, no screen input, no source/build/frozen-doc edits, no IDB mutation/save
(`define_func`/`define_code`/`patch`/`idb_save` not used). Allowed write: this file.
IDA sessions: SP `c92a776e` (reopened headless after the prior SP worker TTL-expired; read-only queries),
MP `6c8c9431` (read-only). Every hash below was resolved through `Hashes.hl` before being judged; a name is a
lead, not behaviour.

## 0. Bottom line

1. **No localization id from the P0 positive set is code-referenced as a 32-bit immediate in AC4BFSP or AC4BFMP.**
   Every raw byte match was inspected and is a coincidental sub-pattern of a struct offset or call displacement
   (details §1). The positive text strings are **localization-data-only** in SP; the SP code reaches them only
   through data/UI tables not located here.
2. **The hash dictionary splits cleanly into (a) ids/names confirmed in SP binary data/code** — `AssassinContract*`,
   `BoardingDecisionMenuOperator*`, `NavalContract*`, `HudMessageEvent`, `PadButtonReader`, `NotorietyWantedHunter*`,
   `ModifyNotorietyWantedHunterSpawningRateAction`, and the `FollowerGroup` property row — and **(b) pure
   dictionary-only names whose crc32 occurs 0 times anywhere in SP or MP** — `BountyHunter*`,
   `MetaBountyHunterSpawner`, `ActionWantedSpawnHunters`, `Follower`(class), `DismissFedayeenEscortEvent`,
   `BrotherhoodPage`, etc. (§2).
3. **`Board Add To Fleet` remains the strongest new SP fact**: an uncompressed SP binary string `0x02691930`
   referenced by code (`sub_1070CA0` @ `0x1070EAB`), logging the boarding-decision options
   `Sink Fight` / `Board Reset Wanted Level` / `Board Add To Fleet` / `Board Repair` / `Board Other`.
4. **DLC English decoded** (`dlc_10\DataPC_10_dlc.forge`, sha256 `b7d09e9f…71bfbd`): 16,174 entries; same ids for
   shared text; adds no AC4-code-use proof, and **omits** the AC3-specific `!*CALL ASSASSINS` / `PRESS [LB] to SIGNAL
   the Assassin Recruits` strings while keeping `call assassins` and other AC3-era `[LB]` strings (§3).
5. **Per-spec updates** (§4): Naval add-to-fleet and Pigeon contracts gain confirmed SP class/descriptor + menu
   evidence (still LEAD ONLY for executable flows); Manhunt gains AC4 naval wanted/hunter localization + 2 real SP
   classes (land hunter dispatch still UNPROVEN); HUD class identity confirmed but delivery blocker unchanged;
   LB recruits remain **UNPROVEN** as an AC4 SP feature (AC3-legacy text, no AC4 class ids; `PadButtonReader` is a
   real SP input-reader class but no LB index / hold / group logic).

## 1. Localization id usage (32-bit LE id search in both binaries)

METHOD: for each id `v`, `find_bytes` on pattern `LE32(v)` in SP (`c92a776e`) and MP (`6c8c9431`), limit 30 (10 MP);
every hit inspected with `get_bytes` ±8–24 B and classified; `xrefs_to` on hit addresses; containing function via
`lookup_funcs`. COVERED: full image of AC4BFSP.exe and AC4BFMP.exe (IDA virtual image, not disk). NAMES: exact ids
below. No 8-byte LE or ASCII-decimal form was searched (gap §5).

| Loc id | String | SP raw hits (LE32) | SP code-ref? | MP raw hits | MP code-ref? | Verdict |
|---|---|---|---|---|---|---|
| `0x0006398E` | `call assassins` | 1 @ `0x89A403` | **No** — bytes `39 06 00 00` are disp32 `+639h` inside `sub_899CF0` (`movzx ecx,[edi+639h]` / `mov [esi+639h],cl`); no xref to the address | 0 | No | **SP localization-only; AC4 code use UNPROVEN**; AC3-legacy (Animus dev console neighbours `nvidia 3d vision`, `[X]Exit Animus`) |
| `0x0007E05B` | `!*CALL ASSASSINS` | 0 | No | 0 | No | **SP localization-only**; not in DLC English; no SP id reference |
| `0x00058000` | `!*PRESS [LB] to SIGNAL the Assassin Recruits.` | 30 (e.g. `0x1E7896B`, `0x237A45B`, `0x273F8DA`, `0xC1EF68`) | **No** — inspected `0x1E7896B` (`00 80 05 00 00 40 00…` = 0x54000/0x5A000/0x58000 scalar data table, not code), `0x237A45B`, `0x273F8DA` (data scalars 0x58000/0x70000), `0xC1EF68` (bytes inside prologue `55 8b ec 8b 45 08`-style code; `8b 8d f0 fd ff ff` = `lea ecx,[ebp-210h]`, not an id); these are offset/scale constants | 10 (e.g. `0x100FDE8` `…00 80 05 00 00 00 80…` scalar data; `0x4C205C` inside `mov [esi+801h]`) | No (offset/scalar coincidences) | **SP localization-only**; **not in DLC English**; AC3-legacy (neighbours: Hickey/Washington/Clipper AC3 missions) |
| `0x0004120B` | `dismiss` | 0 | No | 0 | No | **SP localization-only** (action-label list & AC3 `eagle vision / dismiss`) |
| `0x00080186` | `add to my fleet` | 1 @ `0x86499F` | **No** — bytes `86 01 08 00` are inside `c6 86 01 08 00 00 01` = `mov byte ptr [esi+801h],1` in `sub_8647C0`; disp32 `+801h`, not an id | 3 (`0x4C205C` inside `mov [esi+801h]`, others offsets) | No | **SP localization-only**; the executable boarding option is the binary string `Board Add To Fleet` (`0x02691930`, xref `sub_1070CA0`@`0x1070EAB`) |
| `0x0006FCB5` | `send to Kenway's fleet` | 0 | No | 1 @ `0x6347BE` | **No** — inside `e8 b5 fc 06 00` = `call rel32` operand in MP | **SP localization-only** |
| `0x00086124` | `BRIBE a local officer to reset your WANTED level and stop HUNTERS from coming after you.` | 0 | No | 0 | No | **SP localization-only** |
| `0x0008612C` | `INTERACT with a pigeon coop to access Assassin contracts.` | 0 | No | 0 | No | **SP localization-only** |
| `0x0007D951` | `new contracts available in pigeon coops` | 0 | No | 0 | No | **SP localization-only** |
| `0x00080724` | `You may return to this pigeon coop later to accept this contract.` | 0 | No | 0 | No | **SP localization-only** |
| `0x00080722` | `assassin contract` | 0 | No | 0 | No | **SP localization-only** |
| `0x00086AAA` | `Bounty` (ship name in name list) | 0 | No | 0 | No | **SP localization-only** |
| `0x00085FE2` | `boarding decision` | 0 | No | 0 | No | **SP localization-only** |
| `0x0007000B` | `plunder a hunter ship` | 0 | No | 0 | No | **SP localization-only** |

Notes:
- `0x0006398E` and `0x00080186` are the only ids with a raw SP match, and both matches are 4-byte windows inside
  longer instructions addressing struct offsets `+0x639` and `+0x801`; `xrefs_to` on both addresses = 0.
- No focus was found on a "loc id → string" lookup table in this pass; SP code likely resolves text from UI data
  (FireData) or via localization manager APIs, so absence of code immediates does **not** imply the text is unused
  — it means **no code-level use could be proven from the id**.
- Related SP binary string `Board Add To Fleet` (`0x02691930`, 20 chars, 1 data xref from `sub_1070CA0` @
  `0x1070EAB`) was re-confirmed; decompile shows `sub_407A00("Board Add To Fleet")` selected by
  `sub_12B3380()` → `sub_56A210()` among `Sink Fight` / `Board Reset Wanted Level` / `Board Repair` / `Board Other`.

## 2. Hash/CRC name resolution (`crc32(name)` = class id / property id space)

METHOD: `py -3.14` + `zlib.crc32` for each name; compared against `class-info-map.tsv` (5,628 rows; verified
2000/2000 sampled rows satisfy `class_id == crc32(class_name)`), `strings.tsv` (sp/mp), `find_regex` strings in
both IDBs, and `find_bytes` LE32(crc) in SP and MP (limit 20; limit 10 for a few). Every hit inspected with
`get_bytes` and resolved against `Hashes.hl` where a neighbouring hash appeared. Rule applied: all hashes resolved
through the AC4Tweaker dictionary first.

### 2.1 CONFIRMED static — crc32 matches real SP class map / class-info / data / code

| Name | crc32 | SP class-map row | SP data / code hit | MP | Verdict |
|---|---|---|---|---|---|
| `AssassinContractManager` | `0x7BED5700` | id 2079151872, ci `0x02A874A0` | crc at `0x2A874B4` inside its class-info (name ptr `0x0271D500`) | 0 | **CONFIRMED static SP class** |
| `AssassinContractMenuOperator` | `0xB2443FA3` | id 2990817187, ci `0x029B12D8` | class map | 0 | CONFIRMED static SP class |
| `AssassinContractMenuOperatorData` | `0xCC5210BA` | not in map | 1 @ `0x29B136C`: type/property metadata row `{01 00 00 02, 0x0EC6C309, crc, 0x58}` (pattern matches `PadAxisReader`-style row) | 0 | CONFIRMED static hash occurrence (SP type metadata) |
| `AssassinContractData` | `0xEFDD2B7E` | not in map | 2 @ `0x2A857A0`, `0x2A87714`: metadata rows `{01 02 00 02, 0xF0660E8D, crc, 0x40}` and `{ptr 0x0271D4E8, 2, crc, 0xC4}` | 0 | CONFIRMED static hash occurrence (SP metadata) |
| `ActionAssassinContractFail` | `0x0536E003` | id 87482371, ci `0x029D4F70` | class map | 0 | CONFIRMED static SP class |
| `NavalContractManager` | `0x9D73A3C5` | id 2641601477, ci `0x02A7A078` | crc at `0x2A7A08C` in class-info (name ptr `0x02717E80`) | 0 | CONFIRMED static SP class |
| `NavalContractMenuOperator` | `0x651C1868` | id 1696340072, ci `0x02A403D8` | class map | 0 | CONFIRMED static SP class |
| `NavalContractMenuOperatorData` | `0x3AC9B9F3` | not in map | 1 @ `0x2A4046C`: metadata row `{01 02 00 02, 0xF0660E8D, crc, 0x58}` | 0 | CONFIRMED static hash occurrence |
| `BoardingDecisionMenuOperator` | `0x4D4901F1` | id 1296630257, ci `0x02A903A0` | crc at `0x2A903B4` in class-info (name ptr `0x0271FFC4`) | 0 | **CONFIRMED static SP class** |
| `BoardingDecisionMenuOperatorData` | `0x1B0F8EC9` | id 454004425, ci `0x02A90400` | class map | 0 | CONFIRMED static SP class |
| `ShowPigeonCoopMenuEvent` | `0x9ED1F5B0` | not in map | 1 @ `0x289C63C`: event-descriptor row `{name ptr 0x026867A4, hash 0xF89B9074, crc, size 8}` | 0 | **CONFIRMED static SP event descriptor** |
| `ShowPigeonCoopMenuEventSeed` | `0xC55CF984` | not in map | 1 @ `0x289C69C`: row `{name ptr 0x02686788, hash 0x3AE012B2 ("EventSeed"), crc, size 0x14}` | 0 | **CONFIRMED static SP event descriptor** |
| `HudMessageEvent` | `0x1F1C0A0B` | not in map | 2: data `0x289DD7C` row `{ptr 0x02897EC0, name ptr 0x02686138, 0xF89B9074, crc, size 0x1C}`; **code** `sub_1280D90`: `mov eax, 1F1C0A0Bh; retn`, referenced from data `0x026A899C` and `0x026A9108` (HudMessageComponent listener vtable) | 0 | **CONFIRMED static SP class id + accessor** |
| `HudMessageEventSeed` | `0x555C1E47` | id 1432100423, ci `0x0289DDC8` | class map | 0 | CONFIRMED static SP class |
| `PadButtonReader` | `0x2F01F1A1` | id 788656545, ci `0x02787908` | class-info/descriptor at `0x02787908`: `{vtable 0x02785828, 0x027858D8, name ptr 0x01E5B4B4, base hash 0x1ACF70EF (PadInputReader), crc, size 0x24}`, vtable `0x01E5C4F8` (map); dtor `sub_65E790` sets vtable `off_1E5C4F8`→`off_1E5BDC8` (InputReader2), uses input globals `dword_2AC40F0/F4` via `sub_80AC30`; code ref `0x27858F8`→ci; additional metadata rows at `0x28BE0A8`, `0x28BE4A8` | 1 @ `0x18DA5E4` (MP class/type table; 0 xrefs) | **CONFIRMED static SP input-reader class**; LB mapping still UNPROVEN |
| `PadAxisReader` | `0x0772E5F2` | id 124970482, ci `0x02787968` | class map | — | CONFIRMED static SP class |
| `NotorietyWantedHunterSpawnedEvent` | `0x6C5A2E83` | id 1817849475, ci `0x02A199A0` | class map + strings.tsv | 0 | **CONFIRMED static SP class** |
| `ModifyNotorietyWantedHunterSpawningRateAction` | `0x95E61BE7` | id 2514885607, ci `0x028D5D20` | class map + strings.tsv | 0 | **CONFIRMED static SP class** |
| `FollowerGroup` | `0x09C79E24` | not in map | 1 @ `0x2A49D2C`: reflection/property row `{crc, 0xC8AEE147 (AbstractAIEntityGroup), 00 00 14 00 00 00 60 04 …}` in the table that also holds `0x824A23BA`=FX and `0x0984415E`=Entity | 0 | **CONFIRMED static SP metadata occurrence**: property-id of `AbstractAIEntityGroup` (string `0x01E667C0` in SP + `0x0141FC6C` in MP; hash appears 10+/limit in both). Class role = LEAD ONLY |
| `AbstractAIEntityGroup` | `0xC8AEE147` | not in map | 10+ hits SP (`0x67B87E`, `0xFD1FDE`, `0x13EC470`, `0x178F614`, `0x2743C78`, `0x2789B58`, `0x2789B98`, `0x27A08A4`, `0x2894650`, …) + string `0x01E667C0` | 10+ hits, string `0x0141FC6C` | CONFIRMED static SP/MP hash + string (class role LEAD ONLY) |

### 2.2 Dictionary-only (LEAD ONLY) — crc32 occurs 0 times in SP data/code, not in SP class map, not in SP/MP strings

| Name | crc32 | SP `find_bytes` hits | MP | Verdict |
|---|---|---:|---|---|
| `BountyHunter` | `0x4D33BB76` | 0 | 0 | **DICT-ONLY** (no AC4 SP class/info/id; likely another title or unused hash) |
| `BountyHunters` | `0xA22528B9` | 0 | — | DICT-ONLY |
| `BountyHunterProcessor` | `0x89591220` | 0 | — | DICT-ONLY |
| `BountyHunterSaveData` | `0x59A6930B` | 0 | — | DICT-ONLY |
| `BountyHuntersPersistent` | `0xC2295132` | 0 | — | DICT-ONLY |
| `MetaBountyHunterSpawner` | `0x0DB0C51F` | 0 | 0 | DICT-ONLY |
| `MetaBountyHunterSpawnerData` | `0x08AB9D3A` | 0 | — | DICT-ONLY |
| `ActionWantedSpawnHunters` | `0xCB86126D` | 0 | 0 | DICT-ONLY |
| `ActionWantedHunterSettings` | `0xEED7FDC0` | 0 | — | DICT-ONLY |
| `Follower` | `0x40A06B10` | 0 | — | DICT-ONLY (no follower/recruit class in SP class map) |
| `FollowerSpawningSpecifications` | `0x31CD08BC` | 0 | — | DICT-ONLY |
| `DismissFedayeenEscortEvent` | `0x90664BFC` | 0 | 0 | DICT-ONLY |
| `DismissFedayeenEscortEventSeed` | `0x9762D863` | 0 | — | DICT-ONLY |
| `BrotherhoodPage` | `0xCD70751B` | 0 | 0 | DICT-ONLY |
| `MetaAIVirtualObjectiveBountyHunterSpawner` | `0x0C9349A6` | (not separately searched; in dictionary) | — | DICT-ONLY by class-map/strings absence (LEAD ONLY) |

Other prefix-family names checked in dictionary and not in class map / not in strings: 17 `BountyHunter*`, 2
`MetaBountyHunter*`, 1 `ActionWantedSpawnHunters*`, 52 `Follower*` (only `FollowerGroup` has a SP data hit), 2
`DismissFedayeen*`, 2 `BrotherhoodPage*`, 5 `AssassinContract*` (3 confirmed above; `AssassinContractData` and
`AssassinContractMenuOperatorData` confirmed data; `AssassinContracts` dictionary-only), 3 `BoardingDecision*`
(2 class-info + `BoardingDecisionMenuMask` dictionary-only), 6 `NavalContract*` (3 confirmed; `NavalContractData`
/`NavalContractDifficulty`/`NavalContracts` dictionary-only), 2 `HudMessageEvent*` (both confirmed), 2
`PadButtonReader*` (class confirmed; `PadButtonReader::PadButtonComboConditions` dictionary-only).

## 3. DLC localization coverage (`dlc_10\DataPC_10_dlc.forge`)

- File: `D:\SteamLibrary\steamapps\common\Assassin's Creed IV Black Flag\dlc_10\DataPC_10_dlc.forge`,
  706,674,688 B, sha256 `b7d09e9f74c94452c45e12ac6bcb64d5d0c6728c96650f8a1151cd847271bfbd` (hash computed read-only).
  Forge v27, 7,669 entries. Decoded in memory only with `ac4-extraction\tools\forge_probe.py` +
  `tools\assets\loc_package.py`.
- `LocalizationPackage_English` idx 7570 (id `0x1035A468A4`, 368,266 B) → **9,468 non-empty entries**;
  `LocalizationPackage_English_Subtitles` idx 7562 (id `0x1035A468B9`, 264,346 B) → **6,706 entries**;
  total **16,174 English DLC entries** searched for all terms and ids.
- Same ids as main package for shared text: `0x0006398E` `call assassins` FOUND; `0x0004120B` `dismiss` FOUND;
  `0x00080186` `add to my fleet` FOUND; `0x0006FCB5` `send to Kenway's fleet` FOUND; `0x00086124` WANTED/HUNTERS
  FOUND; `0x0008612C` pigeon coop FOUND; `0x0007D951` FOUND; `0x00080724` FOUND; `0x00086AAA` `Bounty` FOUND.
  **Absent in DLC English: `0x0007E05B` (`!*CALL ASSASSINS`) and `0x00058000` (`!*PRESS [LB] to SIGNAL the
  Assassin Recruits.`)** — supports AC3-legacy attribution for those two.
- Additional DLC hits (also present in main English where checked):
  - `[LB]`: 21 distinct rows incl. `0x0005E695` `PRESS [LB] to ACTIVATE the tactical camera.`,
    `0x0006346C` `[LB]`, `0x00063ACB` `Use [LB] to Signal your Assassins.`, `0x0006BF1D` `PRESS [LB] to RELOAD.`,
    `0x0006DC5F` `Hold [LB] to open the Assassin Wheel. On the Wii U GamePad…`, `0x00083FA4` reload manual.
    (Main English has 30 `[LB]` rows incl. `0x0006D16D` `!*You unlocked the Assassin Wheel.`, `0x0006D62C`
    `!*Hold [LB] to open the Assassin Wheel…`, `0x0005A40C`/`0x0005A40E` Dobby AC3 lines, `0x0006DC5E` manual
    section `7.2.2 Assassin Wheel`.) → AC3/Revelations-era content, not AC4 group evidence.
  - Hunters/wanted: `0x0006FCB7` `you are now WANTED - HUNTERS are looking for you`;
    `0x0007ADC7` `attract a hunter ship`; `0x0007E4AA` `Destroying ships RAISES your wanted level, which attracts
    HUNTER ships to take you down.`; `0x0007E8EF` `… Local officers can help you get rid of HUNTER ships.`;
    `0x00086147` `Each time your wanted level increases, hunter ships come after you.`; `0x0006FCB3` `reset wanted
    level`. (Main English also contains these; `[LB]` count 30, `hunter ship` 11, `bribe` 15.)
  - Contracts: `0x00086C5B` `In every VILLAGE, CAMP, and CITY, you can accept ASSASSIN CONTRACTS…`;
    `0x0007D982` `Assassin contracts`; `0x0007D950`/`0x0007D960` 15/30 and 30/30 contract unlock notices.
  - DLC-only distribution note: `bounty` 3, `informer` 0, `pidgeon` 0, `co-op` 0, `leftbumper` 0.
- Interpretation: DLC_10 English is a trimmed copy of the same id space (9,468 vs 14,962 main), not independent
  evidence of code usage. It adds no AC4-specific LB-recruit text and drops the two most AC3-specific `!*CALL
  ASSASSINS` / `[LB] SIGNAL the Assassin Recruits` strings.

### 3.1 Still uncovered

- 22 `multi\*.forge` (MP, forge v26): not parsed; MP localization text not searched (MP IDB strings + id/crc
  byte searches were done).
- Other 39 v27 forges have 0 `LocalizationPackage` roots (confirmed by index scan); their non-localization
  resources were not raw-scanned in this pass.
- The 63 `LocalizationPackage` roots in `dlc_10` other than the two English ones (other languages) not decoded.

## 4. Verdict updates per spec item

| Spec item | Before (P0) | New evidence | Updated verdict | What still blocks delivery |
|---|---|---|---|---|
| **Manhunt hunters** | LEAD ONLY; hunter dispatch unproven; dict names only | Real SP classes `NotorietyWantedHunterSpawnedEvent` (ci `0x02A199A0`, id `0x6C5A2E83`) and `ModifyNotorietyWantedHunterSpawningRateAction` (ci `0x028D5D20`, id `0x95E61BE7`); AC4 naval wanted/hunter tutorial strings (`0x00086124`, `0x0006FCB7`, `0x00086147`, `0x0007E4AA`, `0x0007ADC7`) are AC4-system text (Kenway's-fleet/wanted context), unlike AC3 legacy block; `BountyHunter*`/`MetaBountyHunterSpawner`/`ActionWantedSpawnHunters` are **not** SP ids (crc absent) → do not use those names | **SP wanted/hunter-ship system + notoriety-hunter event/action classes = CONFIRMED static at name/id level; hunter spawn call graph = LEAD ONLY; land bounty-hunter archetype / silent special NPC = UNPROVEN** | Spawn call path, land hunter archetype/entity, silent-kill predicate, single-writer heat authority. Strings are localization-only (no code id refs) |
| **Naval Nemesis / add-to-fleet** | LEAD ONLY; "Add to Navy" 0-hit terminology gap | SP binary string **`Board Add To Fleet`** (`0x02691930`) code-referenced from `sub_1070CA0` (`0x1070EAB`) with boarding options `Sink Fight` / `Board Reset Wanted Level` / `Board Add To Fleet` / `Board Repair` / `Board Other` and enable predicates `sub_12B3370/80/90/3A0`; SP classes `BoardingDecisionMenuOperator` (ci `0x02A903A0`, id `0x4D4901F1`), `BoardingDecisionMenuOperatorData` (ci `0x02A90400`, id `0x1B0F8EC9`), `NavalContractManager`/`MenuOperator`; loc `add to my fleet` `0x00080186`, `send to Kenway's fleet` `0x0006FCB5` (localization-only, id not code-referenced) | **Boarding option + its label path and menu-operator class = CONFIRMED static SP; add-to-fleet outcome callback / fleet mutation / captain growth = LEAD ONLY / UNPROVEN** | Outcome callback from `BoardingDecisionMenuOperator` option to fleet add, `FleetManager` mutation API, persistence, captain identity/growth; loc ids have no code refs so UI flow binding still to prove |
| **Pigeon contracts** | LEAD ONLY (name/string anchors) | Event descriptors `ShowPigeonCoopMenuEvent` (id `0x9ED1F5B0`, name ptr `0x026867A4`) and `ShowPigeonCoopMenuEventSeed` (id `0xC55CF984`, ptr `0x02686788`) in SP data; classes `AssassinContractManager` (ci `0x02A874A0`, id `0x7BED5700`), `AssassinContractMenuOperator` (ci `0x029B12D8`, id `0xB2443FA3`), `ActionAssassinContractFail` (ci `0x029D4F70`), metadata `AssassinContractData` (`0xEFDD2B7E` at `0x2A857A0`/`0x2A87714`), `AssassinContractMenuOperatorData` (`0xCC5210BA` at `0x29B136C`); explicit AC4 tutorial text `INTERACT with a pigeon coop to access Assassin contracts.` (`0x0008612C`), `new contracts available in pigeon coops` (`0x0007D951`), accept-later notice (`0x00080724`), 15/30 & 30/30 outfit unlocks (`0x0007D950`/`0x0007D960`) | **Pigeon-coop contract UI entry points + manager/operator classes = CONFIRMED static; interact→cutscene→dynamic offer→accept/reject callbacks = LEAD ONLY / UNPROVEN** | Accept/reject callbacks, dynamic offer injection, cutscene trigger binding; loc ids not code-referenced |
| **LB recruits** | UNPROVEN; only AC3-legacy text + glyph | `call assassins` strings remain AC3-legacy (Animus dev console; `!*CALL ASSASSINS` 0x0007E05B & `[LB] SIGNAL Recruits` 0x00058000 absent from DLC English; main `[LB]` block is Assassin Wheel/tactical camera/Wii U = AC3-era). `Follower`, `BrotherhoodPage`, `DismissFedayeenEscortEvent` are not SP ids (crc 0 hits). `PadButtonReader` is a **real SP class** (ci `0x02787908`, id `0x2F01F1A1`, base `PadInputReader` `0x1ACF70EF`, vtable `0x01E5C4F8`, dtor `sub_65E790`); `FollowerGroup` is a property-id of `AbstractAIEntityGroup` in SP metadata (LEAD) | **LB recruit/call-assassin group in AC4 SP = UNPROVEN (negative strengthened: no AC4 class ids for Follower/recruit group); PadButtonReader input-reader class = CONFIRMED static; FollowerGroup/AbstractAIEntityGroup = LEAD ONLY** | No AC4 group/recruit AI/class; LB button index, global pad-state pointer, hold-vs-tap, vanilla LB conflicts all UNPROVEN; `PadButtonReader` behaviour/usage not traced to player input |
| **Native HUD** | Static components CONFIRMED; delivery UNPROVEN/BLOCKED | `HudMessageEvent` is a real SP class descriptor (data `0x289DD7C`, name ptr `0x02686138`, id `0x1F1C0A0B`, size `0x1C`) with an SP class-id getter `sub_1280D90` (`mov eax, 1F1C0A0Bh; retn`) referenced by data `0x026A899C` and `0x026A9108` (HudMessageComponent listener vtable); `HudMessageEventSeed` ci `0x0289DDC8` id `0x555C1E47` | **Class identity/event id = CONFIRMED static (upgraded detail); delivery/emitter/UI-thread anchor = UNPROVEN/BLOCKED (unchanged)** | No show/emitter caller, no safe UI/Flash-thread anchor, P5c-v1 FAIL readiness (state 6 hidden) unchanged |

## 5. Coverage gaps / next static actions

Coverage gaps now:
1. MP localization text not decoded (`multi\*.forge` v26); MP IDB byte/string searches done only.
2. Non-localization resources in all forges (24.4 GB) not raw-scanned; FireData/UIKit/SWF payloads may carry the loc
   ids and UI bindings (e.g., the mapping from `Board Add To Fleet` / `0x00080186` to the boarding menu item).
3. Other-language DLC packages not decoded (only two English DLC packages).
4. Localization id searches used 4-byte LE only; 8-byte/CRC-lookup forms not scanned. No "loc-id → string" resolver
   in SP code was located; the path from UI data to localized text is unproven.
5. `PadButtonReader` behaviour: dtor/vtable confirmed only; its methods and consumers were not traced to player
   input or LB.
6. `FollowerGroup` metadata row layout not fully decoded; `AbstractAIEntityGroup` class-info/factory not located.

Next static actions (priority):
1. **Boarding outcome callback (P2)**: from `sub_1070CA0` / its caller `sub_10A20E0` and the four enable helpers
   `sub_12B3370/80/90/3A0` + `sub_56A210`, decompile to the menu option → selected-option handler → fleet-add call;
   resolve `FleetManager` (class map desc `0x02A714C0`, id 1603307374) mutation methods; check `GcLFleetManager`
   `0x029077B0`; exclude online `FleetProtocol`/`sub_9D9DF0`.
2. **Contract UI seam (P1)**: decompile `ShowPigeonCoopMenuEvent(Seed)` producers/consumers via the event descriptor
   rows at `0x289C63C`/`0x289C69C` and `AssassinContractMenuOperator` (`0x029B12D8`) / `AssassinContractManager`
   (`0x02A874A0`) vtables; find accept/reject callbacks and dynamic offer data (`AssassinContractData` metadata rows
   `0x2A857A0`/`0x2A87714`).
3. **Hunter spawn (P3)**: xref/decompile `NotorietyWantedHunterSpawnedEvent` (ci `0x02A199A0`) listeners and
   `ModifyNotorietyWantedHunterSpawningRateAction` (`0x028D5D20`) caller; search for land hunter archetype via
   AC4 classes (not the dictionary-only `BountyHunter` names); confirm whether "HUNTERS" strings are naval-only.
4. **PadButtonReader / LB**: decompile `PadButtonReader` vtable methods at `0x01E5C4F8`; trace who constructs it and
   whether it reads the player pad state; keep global pad-state pointer / LB index / hold timer as UNPROVEN until found.
5. **UI data path for loc ids**: parse the FireData/UIKit resources that reference `0x00080186` / `0x0006398E` to
   decide empirically which strings are live UI prompts vs inert AC3 leftovers.
