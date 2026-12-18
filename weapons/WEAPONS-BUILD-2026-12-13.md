# AC4 weapons build: machete, tomahawk, bow (2026-12-13)

Tags: **[V]** verified in IDA (AC4BFSP.exe 1.08, my own IDB copy `D:\AC4-WEAPONS\ida`), **[L]** seen live,
**[U]** unverified. AC4BFMP.exe was not opened; no absence claim below covers it.

## What is built

`AC4Weapons.asi` (source `src\`, build `build.cmd`, output `build\AC4Weapons.asi`), installed in the hard-linked
test copy `D:\AC4-WEAPONS\game\plugins` with `AC4Weapons.ini`, `AC4Weapons_remap.txt`, `AC4Weapons_names.tsv`.
Nothing outside `D:\AC4-WEAPONS` was written. The copy keeps its own saves (`game\save3dmgames`, real copies).

| Key | Ini | Does |
|---|---|---|
| F5 | `[Keys] Machete=0x74` | adds SW_Machete (0x76816FFF9) to the inventory if slot 9 has no machete, waits for the slot, selects WeaponType 9 through the game's own select call |
| F6 | `Tomahawk=0x75` | machete as above + tomahawk mode: slot-9 mesh swapped to Connor's tomahawk (AC3_CHR_W_Tomahawk 0x1F4B39952), kill aliases remapped to the tomahawk assassination set |
| F7 | `Bow=0x76` | gives the blowpipe if slot 18 is empty, swaps its mesh to the bow (UI-HudObject_Rambow_01_LOD0 0x43D1EA31D), remaps blowpipe aim/shoot/sheath aliases to the bow ones |
| F8 | `Sword=0x77` | modes off, visuals restored, selects WeaponType 7 (swords) |
| F12 | `Status=0x7B` | logs player, Human, selected weapon and every filled weapon slot |

Keys only act while the game window has focus. Agent bridge (`CmdFile=1`): write one line to
`plugins\AC4Weapons.cmd`: `status | machete | tomahawk | bow | sword | select <type> | add <idhex> [n] | remove <idhex> | alias <hex> | mark <text>`.
Log: `plugins\AC4Weapons.log` (truncated at each start).

Everything is switchable: `[General] Enabled=0` turns the plugin into a no-op; `[Tomahawk] SwapVisual`,
`[Bow] SwapVisual`, `RemapNpcAliases`, `LoadAsk`, `AutoContinue` each default-safe; deleting the .asi removes it.

## Install / run

```powershell
D:\AC4-WEAPONS\build.cmd
```
```powershell
D:\AC4-WEAPONS\launch_weapons.ps1
```
Unattended test (one short window): `tools\run_test.ps1` (batch `tools\batch_all.txt`, results in `out\run-<time>\`:
log + game-only frames). `[Pad] VPad=1` adds a virtual pad 0 through the XInput import table and a focus keeper
(no OS input is sent; port of the co-op pilot), `AutoBoot=1` presses A every 4 s until the player exists.
Extra cmd verbs: `pad <A|B|X|Y|LB|RB|...> [ms]`, `stick x y ms`, `lt ms`, `rt ms`, `equip <n>`, `frame <name>`, `sleep <ms>`.

`launch_weapons.ps1` refuses (exit 2) while any AC4BFSP/AC4BFMP process runs, copies the build + ini + remap into
the copy and starts the exe directly (no Steam). `[General] AutoContinue=1` presses start and continues the save
(port of the co-op AutoContinue, same addresses 0x17B4840 / 0x18E2390 / 0x18DAC60). Unattended test:
`tools\run_test.ps1 -Steps status,machete,"wait 8",status` (closes only the PID it started).

## Static results (how it works)

* Weapon selection [V]: `0x016A1000` thiscall(Human*, WeaponType, bool) maps WeaponType -> AssassinSelectedWeapon
  through `0x01310B30` (9 -> 10 Machete, 7/8 -> 9, 2 -> 4 ...) and runs the statechart SetSelectedWeapon /
  StorePreviousSelectedWeapon methods. Same call the pickup handler and the Human interface use.
* Weapon slots [V]: Human+0x10C interface, vtable getter at +0x170 (`0x0169A430`), slot index = WeaponType; returns the
  weapon entity handle. WeaponComponent (vt 0x027106A8) +0x30 = WeaponType.
* Enums [V on PC for the selected-weapon map; names from PS3 DWARF]: AssassinSelectedWeapon 10 = Machete;
  WeaponType 9 Machete, 15 Bow, 17 Arrow, 18 Blowpipe.
* Inventory [V]: add `0x017F11E0`, remove `0x017F1440`, item repository PlayerProgressionManager+0x214 (copied
  from the hotswap thread's live-tested code).
* Visual swap: Visual component (vt 0x01E7F568) +0xC mesh handle. Assigned by hand with the strong count
  (+8, low 24 bits) [V: same arithmetic as the engine's `sub_A2D870`], without its duplication-scope record
  (`sub_A2AA00`) that faulted in co-op run s18. Target mesh held through our own `CreateReference` (0xA0BE50);
  its forge datafile asked once with the loader call 0xA2A6C0 (datafile ids only).
* Equipment select [V call pattern]: `0x013AB140` thiscall(&statechartHandle, value) retn 4, statechart method
  dword_4DF29B8; `sub_1936BC0` feeds it the field next to the weapon it gives SetSelectedWeapon (`0x13AAE80`), and the
  pickup handler `sub_1D44B40` calls it with 7. Handle found like `sub_16A1000` does (Human+0x108 -> +4 -> `sub_5220D0` -> +0x1C).
  Name "SetSelectedEquipment" [U]. F7 sets `[Bow] Equipment=16` (PS3 enum: blowpipe dart).
* Alias remap: hook on `0x0065DCB0` (play-by-alias). Rows `mode from to` in `AC4Weapons_remap.txt`; a remapped
  alias the character cannot play (returns 0) is replayed as the original, so a wrong row costs nothing.
  Tomahawk: 24 rows (musket 10, unarmed 6, incapacitate 4, sword 4 families -> the tomahawk rows of
  HumanGround_Assassination2). Bow: 32 rows (blowpipe quick-shot/aim/shoot/sheath -> bow).

## Live test results

| Run | Time | Result |
|---|---|---|
| 1 | 07:45, pid 4984, 300 s | [L] plugin loaded, all hooks placed (pump, alias, boot); press-start fired at 26 s; the save was never chosen (no slot-highlight callback: the main-menu tile needs a confirm). No world, no weapon data. Closed by PID. |
| 2 | 08:24, pid 26856, 241 s | [L] virtual pad works (XInput import patched, A taps served); press-start at 17 s; **save continued at 50 s** (slot 0). My in-world gate never fired (cause found in run 3). Closed by PID. |
| 3 | 08:35, pid 3376, 383 s | [L] **the world was up** (frames show Edward in a naval fort). The "player" getter 0x00550D80 returned the World: [V] its first branch returns `[0x2AC1630+0x50]`, the same pointer `World::GetCurrentWorld` 0x0054D4D0 returns, and 0x013905A0 reads entity+0xE8, which a World lacks -> GetHuman 0. Fixed: player = `0x0070E810` thiscall(World) (co-op route). Closed by PID. |
| 4 | 15:36, pid 28004, in world 51 s, batch 44 s | First real data, below. No crash. Closed by PID. Results in `out\run-20261213-153631\` (log + frames). |

Note for the hotswap thread: its `CallGetPlayer` uses 0x00550D80 the same way [V: first branch = World].

### Run 4 per weapon

| Check | Result | Evidence |
|---|---|---|
| Player / Human / selected weapon read | **PASS** [L] | `player 3AEF9BE0 human 3AC520F0 selected 9 DualWield` |
| Weapon slots readable | **PASS** [L], but **slot index != WeaponType** | slot 3 = type 7, 6 = 8, 17 = 26, 18 = 14, 19 = 30 (my code assumed slot = type; fixed after the run, untested) |
| **Machete**: inventory add of SW_Machete 0x76816FFF9 | **FAIL** [L] | `add 76816FFF9: not in the item repository (PlayerProgressionManager +0x214)` - the save has no item record for Aveline's machete, so the inventory route cannot build it. Slot never filled, select not reached. Frames 01/02: Edward still draws his swords. |
| **Tomahawk** | **NOT REACHED** [L] | depends on the machete entity (the tomahawk mesh is put on the machete); `tomahawk swap: slot 9 empty - dropped`. Kill remap not exercised (no enemy in the batch). |
| **Bow** mesh swap | **RAN, wrong target** [L] | bow mesh 0x43D1EA31D loaded (object 39A4C150, Mesh vt 02595BC8, same class as the original), handle swapped by hand, **no crash**, restore ran. But it went onto the type-14 weapon in slot 18 (not the blowpipe, type 18 - the save may not own a blowpipe) and nothing visible changed in frame 05. |
| Equipment select 0x13AB140 | **PARTIAL** [L] | `equip 16` and `equip 3` both return statechart result 0, and the HUD tool icon changed from the dart "1" to an empty slot "0" (frame 05 vs 00): the call changes the selected tool. Which value is which tool is unverified. |
| Bow animation remap | **FAIL** (safe) [L] | blowpipe quick-shot 8176F2F4 -> bow 8176F2E0 `not playable (ret 0): original played`; the fallback played the blowpipe focus-aim-shoot animation (frame 06: Edward aims up, sword in hand). Edward's action set has no bow aliases loaded. |
| Alias play from the plugin | **PASS** [L] | `play alias 8176F2F4 on player comp` -> blowpipe aim-shoot animation on screen (frame 06) |
| Sword (F8 / modes off) | **PASS** [L] | modes off, visuals restored, selected stays 9 (DualWield = his swords) |
| Pump threading | **BUG found** [L] | the Human update site runs on several worker threads at once (about a dozen pumps logged in the same ms, job ticks 90-101 together). Fixed after the run like co-op `core/tick.cpp`: work runs only inside the player's own Human update, one at a time. Untested. |

## Failures / crashes

* No crash in 4 runs. No write outside `D:\AC4-WEAPONS`. Every run closed by its own PID.
* Runs 1-3 produced no weapon data (menu confirm, then a wrong player getter) - both fixed and proven in run 4.
* Machete: dead route (inventory add needs an item record the save does not have).
* Bow: Edward cannot play bow aliases (ret 0) - the bow animations live in an action set his character does not load.

## Run 5 (15:54, pid 25224) - no weapon data

[L] A player Human already updates at the title screen (4 s), so the in-world gate fired there, stopped the A taps, the
save was never continued (no "boot: continue" line) and the batch ran in the menu. Closed by PID. Fixed in the build now
installed (untested): in-world = AutoContinue has continued the save, >= 8 s since, and 300 updates of the same player Human;
before that the pump does no work and requests wait.

## STATUS: PAUSED 2026-12-13 13:05 UTC (owner: focus on co-op)

**Exact next step: run 6** = `D:\AC4-WEAPONS\tools\run_test.ps1 -BootTimeout 380 -BatchTimeout 150` (only when no AC4 runs
and the co-op integrator gives a window). It tests, untested so far: the fixed in-world gate, the pump limited to the player's
own update, weapons found by WeaponType, the machete giver (ESS template -> instantiate -> pick-up `sub_1D44B40`), the
tomahawk swap on that machete, the blowpipe giver/bow swap by type, and the `ess` listing. Read `out\run-<time>\AC4Weapons.log`
for `pump: player in world`, `weapon type 9 in a slot ... PASS`, selected 10, the swap lines, and the frames 01-06.

## Design of the run-5/6 build (built and installed)

* **Machete by entity** (`[Machete] Route=1`, default): EconomicSystemSettings at `[0x04E3C820]` (co-op itemtable route)
  -> the row of SW_Machete -> its loaded template (or load ask of datafile 0x76816FFB8) -> `sub_527BA0` instantiate ->
  `World::AddEntity 0x0070E860` -> 10 frames later the game's weapon pick-up `sub_1D44B40` with a one-word `this` holding
  the Human ([V decompile: the handler only reads `*this`]; Human ctor 0x01701C20 writes vt 0x026EBBB0 at +0 and
  0x026EB840 at +0x10C) -> select type 9. Every step logged; PASS = `weapon type 9 in a slot ... PASS` and selected 10.
  [U] whether the pick-up keeps a weapon the player never owned.
* **Tomahawk**: same giver, then the mesh swap finds the machete by WeaponType 9 (not slot 9).
* **Bow**: the swap finds the blowpipe by WeaponType 18; when the save has no blowpipe record the giver builds it from
  its ESS row (item ACGA_DW_Blowpipe_Edwards 0x6F83746AE), without selecting it.
* `ess` command: lists the ESS player-weapon rows (item id, entity ids, loaded, WeaponType) - finds the real bow / dart ids.
* Pump gated to the player's own Human update (one at a time).

## What is left (effort)

1. **Machete entity without an item record** (main blocker, ~1 session static + 1 run): instantiate the machete weapon
   template (ESS item-to-weapon table + `sub_527BA0`, the co-op relay route in feature/customization-relay 92de014) and
   hand it to Edward through the game's own weapon pickup handler `sub_1D44B40` (it takes a weapon entity and adds it
   to the Human's inventory + selects it [V decompile]). Then F5 = select type 9 -> AssassinSelectedWeapon 10.
2. **Tomahawk** (after 1, ~1 run): the mesh swap code is proven on a live weapon (run 4, no crash); point it at the
   machete entity. Collect Edward's hidden-blade / sword kill aliases in a fight to extend the 24-row remap.
3. **Bow** (larger, 2-3 sessions): the bow animations are not in Edward's action set (ret 0). Needs the CharacterActionSet
   / dynamic action block that holds `ACGA_QuickShot_Bow` added to the player (like the machete's CHR_Weapon_AddOn
   blocks), a blowpipe owned by the save (or given via the pickup route), then the mesh swap on WeaponType 18.
   Arrow projectile, ammo and HUD not started.
4. Re-test the two post-run fixes (pump gate, find-weapon-by-type) - the next window.

## Playthrough additions (2026-12-13, krys: knives + rope darts infinite, one-sword key, machete key)

Static [V] in my IDB copy (AC4BFSP 1.08). AC4BFMP not opened: no claim here covers it.

* **One sword = fight type 1 (Medium).** `0x01310B30` WeaponType->AssassinSelectedWeapon and `0x01310AA0` back are the
  same two tables as AC Rogue's `FUN_1414a6300`/`FUN_1414a6270`; the owner's Rogue one-handed-sword mod (confirmed working)
  remaps 7->1 at Rogue `FUN_141807200` / `FUN_141715160` = AC4 `0x018112D0` / `0x016A1000` (same shape: the first stores the
  type at fight+0x1D8, the second is the select; class getter `0x16A11F0` sits +0x1F0 after it as in Rogue +0x280).
  Fight setup `0x018588C0` (action 38): type = 0x1310AA0(0x16A11F0(Human)), `0x01D44570(fight, type, hand 1)` draws,
  +0x1D8 = type. `0x01D44570`: slot = `0x01801C50(type)` (1/3/6/7 -> 3, 2/8 -> 6, 9 -> 7); **only type 7 also equips slot 6
  in hand 2** (the left sword). So type 1 draws the right sword alone; type 2 draws the left sword alone.
  Hooks (player Human only, style on): 0x016A1000 and 0x018112D0 type 7/8 -> 1|2, 0x01D44570 (esi-argument, naked shim) 7/8 -> 1|2.
  Fight data for type 1/2 in Edward's Human_ActionKit (anim dig): Fight_ACGA_Medium_{Basic,Combo}, Fight_AC3_Medium_{Basic,Combo,
  Counter,Stunkills} (AC3 = Connor/Haytham-era sword set), Fight_AC3_Small_*_StillUsed (AC3 small = tomahawk class). Which
  set the ActionMaps pick for type 1/2 is runtime-only [U] -> alias log.
* **Machete key** = style 2 + Aveline's machete mesh (`CHR_W_P_AvelineMachete_LOD0` 0x76816FFF0, datafile 0x76816FFB8) on
  the left sword via the run-4 visual swap. The real type-9 machete entity (Route=1) stays untested (run 6 never ran).
* **Ammo consume:** Human iface vtable 0x026EB840 +0x20 = `0x0169F7E0` thiscall(iface, inv, WeaponType) -> removes one of
  category `0x014AA260(WeaponType)` (25 RopeDart -> 32, 19-21 -> 34-36, pistols -> 11, 15 Bow -> 31, 33 -> 77) via
  `0x019DB5C0(inv, cat, 1, 0, 1)`. +0x8C = `0x0169F9E0` ammo count. Infinite = slot patched to a filter returning true for
  WeaponType 25 (player only). Fallback TopUp: count re-read every 2 s, added back by item ACGA_Rechargeable_Rope_Darts
  0x329B20B6A. [U] that the throw goes through +0x20 (the log line `tools: consume WeaponType 25 skipped` proves it).
* **Throwing knives: not in AC4.** METHOD: `0x014AA260` (WeaponType -> ammo category) has no case for 16 Throwing dagger;
  inventory_items.tsv (1,333 SP InventoryItemSettings names) has no knife item; tool enum `0x1310BF0` value 7 "Throwing
  Knife" is a debug string. COVERED: AC4BFSP.exe 1.08 + SP DataPC item names. NAMES: knife, dagger. Only AC3 belt-knife
  clips remain (`Fight_Mobile_Attack xx_h_knife_mobile_belt_atk_*`).
* Keys (plain, Ctrl/Alt/Shift held = ignored; AC4-MAIN uses F9, F10, Ctrl+F1..F12, Ctrl+Backspace/T/L; the game's keyboard
  bindings in DefaultBindings.map use no F5-F8/F12): F5 machete style on/off, F6 one sword on/off, F8 dual swords, F12 status.
  Tomahawk/Bow keys 0 (parked).
* Build: `src\aw_style.cpp` (new), test ini `AC4Weapons.ini`, playthrough ini `AC4Weapons.main.ini` (AutoContinue/VPad/CmdFile
  off), batch `tools\batch_style.txt`.

## Correction + draw-now (2026-12-13 evening)
- CORRECTION: "AC4 has no throwing knives" was WRONG (method covered only shop item names + ammo map 0x14AA260). Knives are
  TOOL 7: 0x014AA130 tool 7 -> category 8; consumed by 0x013FAB80 (thiscall(this, tool, deselect, count) retn 0Ch), which
  also removes ESS+0x84. HkToolUse returns 0 for tool 7/4 -> infinite [static V, live U].
- hand-test-2 (out\hand-test-2.log): key toggles only; no fight/draw/tool lines. NOTE: with style 1/2 already selected the
  game's draw passes type 1/2 directly, so the old Remap log stays silent even during a fight -> the log could not tell.
  New build logs every player draw ("draw: player type a -> b, hand h") and every hand change ("hands: right r left l").
- Draw now [static V, live U]: 0x01D54FD0 (24 B) replaced by HkGetX (same logic) to capture the player's weapon context X
  (*X == player Human). Key J/K: sheathe 0x1D447A0(X,0,hand) for occupied hands, SelectType, draw 0x1D44570(X,type,1)
  (thiscall retn 8; self-guards empty hand + filled slot). L: sheathe + select 7 (+ draw 7 if a weapon was out).
  Fallback: if the hand never held a weapon within 1.5 s -> style 0. Ini [OneSword] DrawNow=1.
- Build sha1 503CEBAA88CD2F8593D9E4B68507843FC6C795FD, staged at out\staged-drawnow (game\plugins untouched: owner's game
  pid 2528 running).

## hand-test-4 + v3 (2026-12-13)
- hand-test-4 [L]: draw now works (right 1 left 0); style 1 fight = ACGA_Medium_Basic + AC3_Medium_Combo; style 2 fight =
  AC3_Small Basic/Combo/Stunkill; knife tool 7 consume skipped x8. Owner: one sword "kinda works, rough", machete "doesn't work" (visual U).
- v3 sha1 3F7DAA88...: drop requests queued before the world; keep the style selection when the game re-selects 9 (left hand
  empty only); machete look swapped BEFORE the draw + mesh preloaded at world start; draw log prints right-hand object vs look entity.

## v4 real items (2026-12-13) sha1 cc33a7dc...
- No melee sheathe/unsheathe aliases in Edward's kit (METHOD grep of names.tsv 14,664 named aliases for sheath/unsheath/draw;
  COVERED named aliases only; unnamed '?' exist -> UNPROVEN negative). DrawNow default 0: keys/menu only change the next fight draw.
- Owner cell add GiveByCell: 0x12C20A0(PPM,&cell) + 0x12E7CE0 guard + 0x17F11E0 (hotswap route). Earlier machete FAIL was our own
  PPM+0x214 pre-check, not the game.
- Items once per session: SW_Machete 0x76816FFF9; one-sword pair = ACGA_MW_Officer_Smallswords (0x7815404F7/0x781540F19); equipped
  pair == one-sword primary -> style 1 auto. K uses the real machete (type 9) when an entity of type 9 exists.
- No single-sword item in base data: all 23 sword items are Primary/Secondary pairs (inventory_items.tsv names).
- [U] menu visibility, weapon entity without rebuild, duplicate adds across sessions.
