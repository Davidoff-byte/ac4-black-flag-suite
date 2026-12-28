# AC4Healing: RE notes and live test plan (AC4BFSP.exe 1.08)

2026-12-13. Static work on my own IDB copy `D:\AC4-RE\ida-heal\AC4BFSP.exe.i64` plus forge scans of the SP install
(`out\sp_resources.tsv`, 969k resource rows from 16 SP forges; `out\drink_refs.tsv`). Tags: **[V]** verified here
(IDA bytes/disasm or a forge scan), **[V live elsewhere]** proven in another thread's live run, **[U]** unverified.
AC4BFMP.exe was not checked; no absence claim is made about it.

## How healing was turned off (combat mod)
- `AC4Combat` (inside `AC4Main.asi`) swaps CSrvPlayerHealth vtable slot `0x269BC38` (SetLife `0x115ACC0`) and drops
  every partial increase (`nl > old && nl < max`) while `[Lethal] NoPlayerRegen=1`. [V source]
- `0x115ACC0` thiscall(health, int newLife) `retn 4`: clamps to max (+0x5E), writes +0x5C, sets the threshold flags,
  posts the life-change events and calls `0x1150FE0`. Flag `+0xD4 & 8` forces max. [V decompile] Prologue
  `55 8B EC 56 8B F1` checked at load.
- AC4Healing calls `0x115ACC0` directly, so its heals go past the combat hook while the game's own regen stays blocked.

## Player health object
- Player entity `0x70E810`(World `0x54D4D0()`); AI = `0x6F5F70` cdecl(entity); health = the AI service array
  (+0x70 ptr, +0x76 u16 count) entry with vtable `0x0269BBF8` (CSrvPlayerHealth). Life s16 +0x5C, max s16 +0x5E.
  [V live elsewhere: co-op ledger, FindHealthInAI fixed for the player]

## 1. Tavern drink (ActionPlayerDrink)
- Class `ActionPlayerDrink` (class info `0x29B1D78`, id `0x9B966862`, base `AIAction` 0xA02405B7, size 0x24),
  vtable `0x26D87A0`. [V]
- Slot 22 (`0x26D87F8`) = `0x15C5170` thiscall(action) `retn`: player from the world handle *(this+0xC), AI via
  `0x6F5F70`; byte +0x20 == 0 -> `0x1952F00(&ai)` (statechart event `0x4E24A04`), else `0x1952F80(&ai)` (event
  `0x4E24A08`). `0x1952F80` is also sent by the mission reset `0x199B490` (flag byte +49), so A08 = back to sober. [V]
- Event ids are runtime-allocated (`0x1948CF0`, `sub_9F17B0`); the drunk statechart is built in `0x1530D30`. [V]
- Where it is used: the class id appears in **`Economy_Tavern_GameplayInteract_Domino`** in 11 tavern cells
  (Nassau, Kingston, Hideout, Havana, CaribbeanSea x7), once each. METHOD: u32 scan of every resource body;
  COVERED: DataPC, CaribbeanSea, Havana, Kingston, Nassau, Hideout, Principe, Cozumel, ProvidenciaIsland,
  NorthCarolina, Charleston, MayanTemple, Intro, extra, patch; NOT covered: ULC_*, WhiteRoom, Observatory, Delirium,
  TitleScreen, Abstergo, extra_chr, dlc. So: no ActionPlayerDrink on the Jackdaw in the covered data. [V scan]
- Hook: slot swap, heal on flag 0 (queued, applied on the game thread). Which flag the tavern sends: [U] (log line
  `tavern drink action ... flag N`).

## 2. Campfire / 3a. rum barrels (props)
- World entities: World +0x7C EntityManager, entity array (HandleContainer*, +0 object) at World +0x80, size +0x84;
  entity position +0x40 (m_GlobalMatrix M41..43), components +0x60 / u16 +0x66. [offsets from the co-op scimitar
  headers, compiled `tools\offs`; used live by co-op v2]
- Visual component vtable `0x01E7F568`, mesh handle +0xC, id = container +0xC/+0x10. [V live elsewhere: AC4Weapons
  visual swap logs]. In that log the id was a Mesh (LOD0); world props may hold a LODSelector, so both are listed.
- `src\AC4Healing_props.txt`: 21 campfire Mesh/LODSelector ids (GEN_CampFire_01A, CHA/CAR_C/HID campfires,
  NOR_BonFire, GEN_SmallCampFire_01B_WithFire, flame meshes) and 13 rum barrel/crate/bottle ids
  (CAR_C_RumBarrels_01A, CAR_C_RumBarrelGroup_01A/01B, CAR_C_RumCrate_01A, NOR_E3_RumBottle). [V names from the
  forges]; [U] that placed campfires use these meshes in their Visual (test step 3 answers it).
- The H key logs every prop with a mesh within 4 m, so a barrel on the Jackdaw that is not listed can be added.

## 3b. Rum as an inventory item (cargo rum)
- Rum already is an item: `ACGA_Resource_Rum` (0x46013AA5C, InventoryItemSettings) Categorization {44, 0}; Sugar 45,
  Cloth 43, Metal 42, Wood 41, rope darts 32. [V forge body]
- Count: `0x19DB9B0` thiscall(&ai, category, int* out) `retn 8`. The game's own telemetry `0x105B5D0` reads
  CARGORUM exactly so: `GetEntityAI(player)`, then `19DB9B0(&ai, 0x2C, &out)`. [V disasm]
- Remove: `0x19DB5C0` thiscall(&ai, count, category, 0, 0, 1) `retn 14h`, 0 = removed. Same arg order in the tool
  consume `0x13FAB80` (count, cat, 0, 0, 1) and `0x1045A90` (count, cat, 0, 0, 1). [V disasm]
- Add (for later): `0x17F11E0` cdecl(item slot, owner cell, n, 1, 0, 1) [V live elsewhere: hotswap outfit add].

### A brand-new item type (not built)
Items are data, not code: an `InventoryItemSettings` resource (class 0xC69075AB, 0x40 bytes: name/desc UIString ids,
price, Categorization {Category, SubCategory}, Locked) listed in `EconomicSystemSettings` 0x6E1A3E32
(`InventoryItemSettingsRepository` +0x3C). The inventory itself is counted by **category number** (the code above), and
the UI/shop logic switches on category (`0x15D6340`). A new kind of item therefore needs (a) a new InventoryItemSettings
resource with an unused category, injected into the Game Bootstrap Settings datafile (AnvilToolkit repack or a runtime
copy of an existing record), (b) its UIString name, (c) a hook wherever the game should treat that category specially
(use, HUD). Reusing the existing cargo rum (category 44) gives the same play result with no data injection, so that is
what this build does.

## Pump (game thread)
- `0x016FAACD` (Human update, `8B 8E 08 01 00 00`) is patched by AC4Weapons and chained by AC4Hotswap. AC4Healing
  loads first (name order), waits until the site jumps into the last of them that is loaded (max 20 s), then chains in
  front. With neither loaded, it patches the game's bytes after 3 s. Log: `pump chained ... (AC4Hotswap.asi)`.

## Live test (krys) - `D:\AC4-HEAL\Launch AC4 Healing Test.bat`, log `game\plugins\AC4Healing.log`
0. **Load**: log has `bytes ok` x4, `slot ok ActionPlayerDrink`, `pump chained ... AC4Hotswap.asi`, `props: 34 rows`;
   after the save loads, `player ... health ... life X/Y rum N`. F9, F10, F11, L and P still work. FAIL = any `FAIL`,
   no `pump` line, or a broken panel/key.
1. **Control**: take a hit, wait 20 s away from fires: health stays down (combat mod still blocks regen).
2. **Rum flasks** (krys: cargo rum is too plentiful, so it is no longer the source): start = 3 flasks. Take damage,
   press **H**: health jumps about half, log `heal rum flask (2 left)`. Four presses -> `no flask left` + low beep.
   Refill: H next to rum barrels (`flasks refilled (rum barrel)`, high beep) or a tavern drink.
3. **Campfire**: walk up to a campfire (jungle camps, smugglers' dens, Great Inagua) while hurt. PASS = log
   `campfire near`, health climbs ~4 %/s, stops 6 s after a hit. If no `campfire near`: press H next to the fire and
   send the `probe` lines (they show the fire's mesh id).
4. **Tavern**: drink in a tavern. PASS = log `tavern drink action ... flag 0 -> heal queued` and `heal tavern drink`.
   If the flag shows 1 only, report it (the heal is on the other flag).
5. **Ship's wheel**: drink a flask or two, then take the Jackdaw's wheel. PASS = log `hook ok HelmSet` at load, then
   `helm taken: ship ..., player aboard, refill ready` and `flasks refilled (ship's wheel)` (high beep). Leaving and
   retaking the wheel within 5 min: `on cooldown`. Hook: 0x11FE840 take/leave helm (writes GcLShip+0x39A) [V IDA].
6. **Rum barrels** (krys: none in the world; left in for completeness): on the Jackdaw / in a warehouse, stand by rum barrels and press H: PASS = `flasks refilled (rum barrel)`.
   If it drinks a flask instead, send the probe lines (the barrel's mesh id is in them).

## Flask HUD (src\hud.cpp)
- Bottle icons (full = amber, empty = outline) at [Hud] X/Y (fractions of the screen), drawn with ImGui 1.91.5 (AC4Main's copy)
  in its own context. No dummy device or window (the cause of the old F9/F10 clash): it waits until the swap chain vtable
  slot 8 in dxgi.dll points into AC4Hotswap.asi (else AC4Main.asi), then chains in front of it. Shown only while the
  player's Human updates (in world). [U] live: the slot scan, the position under the health bar, pause-menu hiding.
- Test 7: log `hud: Present chained at dxgi slot ...` and `hud: ready on swap chain ...`; bottles visible top-left, one
  empties per H, all refill at a tavern / the wheel. F9 / F10 / F11 panels still open and draw on top.
