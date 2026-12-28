# Own item, pickup and reward as data only, in game (2026-12-16)

Test copy `D:\AC4-MAP`, sea save, Havana by fast travel, hidden run. Builder `proof/quest/quest.py`, pickup `proof/quest/pick.json`, reader `proof/quest/readitems.py`.

- **Own pack.** A forge whose GlobalMetaFile (entry 16) names a ContentPackage id in key 0x15 (u64 at byte 191 of the DLC files) gets that
  package loaded. New id 0xAC4F10000300, PackageID 4401, InstallMode 0: loaded, both holders active, next to Freedom Cry's id as control.
- **Items.** `InventoryItemSettings` records must hang off an `EconomicSystemSettingsDLCAddon` (u32 n, n x {01 00 u64}). In the rules addon's
  file alone they stay unloaded (handle without object). With the list: object of vt 0x02710484.
- **Rules.** `PlayerProgressionManagerDLCAddon` with only `WorldUpgradeInventorySettings` copies of the retail rule 0 (owns X -> gain n x Y),
  the five other lists empty. Both "owns hidden blade -> gain proof item" rules fired at load (own pack and control).
- **Pickup.** Copy of `GEN_Collectible_AnimusFragment_Land_001_Havana` (Cell00302) into Cell00267 at (-153,-257,4.5), item id swapped in its
  two places. The golden light shows; walking in removes it, the new item joins the inventory lists, and the rule "owns compass -> 500
  Money_Unit (0x60BFE24BC)" fires at once: HUD 6333 R -> 6833 R.
- Not seen or not tested: any on-screen text with the item's name (frames began after the pickup), save and reload, saves without the pack,
  another look than the light, several maps with packs at once, the fragment counter.

## Follow-up runs the same night
- Placement: the retail fragments sit at ground level (0..0.5 m); at +1.2 m and +0.6 m one walks under it, at ground level the walk picks it up.
- Saved by the game right after; reload keeps the item and the pickup stays gone; without the packs the save loads, money kept.
- Fault found: with the bytes of rule 0 (01 00 at +0xDC of the rule) the money was paid AGAIN on load (6833 -> 7333). The retail money rules (138, 139)
  have 00 02 there; with those the reload stays at 6833.
- InventoryCondition after the selector: u32 mode (1 = item list), u32 count, count x (00 id), u32 op, u32 quantity, ... (reader 0x159B2F0: +48 mode,
  +52 list, +60, +64). Writing the count without the list crashes the load; mode 3 never fires with a list. Mode 1 with several items = ALL of them
  (retail: four SuperShipFragments). Ours: three parts -> 900 reales + an item, only after the third (6333 -> 7233), same after reload. (`quest3.py`)
- The HUD line comes from the item's type pair, not its UIString: (9,17) "fragment", (9,26) "warehouse key", (9,20) "letter", (9,0) and (23,0) nothing.
- An own pack runs beside the untouched Freedom Cry pack.
- 32 types in one run (`types.py`): messages treasure map (9,6), fragment (9,17), plan (9,18), manuscript (9,19), letter (9,20), shanty (9,21), mayan stone (9,22),
  piece of art (9,24), warehouse key (9,26), "Templar keys", "citizen mission item acquired" x2 (after (9,26); exact subtypes not separated), "new upgrade
  available" ((6,0) or (58,0)). The other types show nothing. None shows the item's own UIString.

## Objects, delivery spot, editor (same day, later)
- **Another look.** A pickup names the light as file 0x7FC0F130E (twice) and as its entity 0x7E577DE90 (once). With only the file exchanged, every pickup
  turns into the light as soon as one light is loaded; with all three exchanged a light, a skull and a book stood side by side (`quest-objects-2026-12-16.jpg`).
  Objects of one piece only (class 0xF29157B2, count 1). The object sits where the pickup is placed; the light hovers over it.
- **Delivery spot.** Retail wraps the pickup's condition in a group with InverseCondition = 1 ("not (owns item)"), evaluated once. Group reader 0x7603F0: u32 operator,
  u32 count, bool inverse, list. Evaluator 0x7587A0: operator 0 = all. CoordinatorCondition modes, 0x6B4E60: 0 = once, 1 = always, 2 = every delay. A spot uses mode 1,
  inverse 0 and two conditions: owns all the others (compare 0, value 1), owns 0 of itself (byte +6 = 0, operator 0, value 0).
  PASS: first walk over the spot nothing, two items, light there, walk in: "plan x1" and 700 R (6333 -> 7033), gone after it and after a reload
  (`proof/quest/bring.json`, `quest-delivery-2026-12-16.jpg`, `quest-delivery-after-reload-2026-12-16.jpg`).
  Earlier variants failed (light there from the start) because the inverse byte was left at 1.
- **From the editor.** Quest made by clicks in the app (`work/questui.py`; three objects and a spot, 1200 R), saved, opened, installed by its button, played in the
  hidden test copy: spot empty at first, light after the third item, 6333 -> 7533, gone after it and after a reload (`proof/quest/app-quest.json`, `quest-from-editor-2026-12-16.jpg`).

METHOD: decompile in AC4BFSP.exe.i64 (functions above); game runs of the test copy with frames and HUD money as the signal; `examples/pickups.rs` over three forges.
COVERED: Havana in game. Kingston and the Caribbean Sea only offline: 13 and 112 pickups, all accepted by the builder.
NAMES: CoordinatorCondition, CoordinatorConditionGroup, InventoryCondition, InverseCondition.
VERDICT: VERIFIED-LIVE for Havana; UNVERIFIED in game for Kingston and the sea, and for several quest maps at once.
