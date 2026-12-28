# AC4 bow / tomahawk / machete survey (static only)

2026-12-13. AC4BFSP.exe Steam 1.08. Tags: **[V]** verified here (IDA on my own IDB copy `D:\AC4-WEAPONS\ida\`, or a full
forge scan / body decode), **[U]** unverified. Install read only. Tools and outputs: `D:\AC4-WEAPONS\tools\`
(`wscan` = Rust forge lister/dumper/ref-scanner on BF-RW `bf_assets`; `cidump.py`/`findci.py` reflection; `strx.py`
string→pointer; `wc.py` WeaponComponent decoder), `D:\AC4-WEAPONS\out\` (`dlc_resources.tsv` 360k rows,
`res_hits.tsv`, `dlc_hits.tsv`, `inventory_items.tsv`, `refs1.tsv`, `refs2.tsv`, `dump\`).
**The game was not launched**: two `AC4BFSP.exe` were running (co-op integrator) at every check.

## 0. Short answer
| weapon | anims | world model | weapon template (WeaponComponent) | inventory item | moveset wiring | HUD | verdict |
|---|---|---|---|---|---|---|---|
| **Machete** | 930 clips (Aveline) + FC set | yes (3 models) | **yes, base game, type 9** | **yes, `SW_Machete`** | **yes, already linked to every Edward outfit** | icons [U], name id only | **closest to working; test first** |
| **Tomahawk** | 27 assassination clips, no fight set | yes (AC3 mesh, menu prop) | a menu prop has one (type 2) | no | no | yes (icons + UI models) | reskin of the machete |
| **Bow** | ~470 clips (quick-shot, focus-beam, full set) in Edward's kit | **no in-hand mesh** (UI model only) | arrow yes (type 17), bow no | no | partial AC3 code (type 15/17 checks) | yes (icons + UI models) | biggest job: a blowpipe re-skin |

"Fully usable" is realistic for the machete (data is all shipped and wired), plausible for the tomahawk (as a re-skinned
machete plus remapped kills), and for the bow only as a blowpipe-engine weapon wearing bow visuals/animations.

## 1. WeaponType enum (code) [V]
`sub_1310D00` (WeaponType → string, AC4BFSP.exe):
0 Unarmed, 1 Medium, **2 "Machete(DLC)"**, 3 Heavy, 4 Long, 5 Musket, 6 Blunt, 7/8 Dual Wield, **9 Machete**, 11 (Double)
Hidden Blade, 12 Medium Blunt, **13 Crossbow**, 14 RightHolsterPistol, **15 Bow**, 16 Throwing dagger, **17 Arrow**,
18 Blowpipe, 19-21 Blowpipe Normal/Sleep/Berserk dart, 22 Rock, 23 Gun, 24 AppleOfEden, 25 RopeDart, 26 LeftHolsterPistol,
27 Explosive, 28 LeftHandKnife, 29 SnitchDrum, 30/31 Left/RightUpHolsterPistol, 33 ShotGun, 34 MaxType.
- **No Tomahawk / Axe / Hatchet value.** Axes are Heavy (3).
- MP binary: the same strings are absent from AC4BFMP.exe. METHOD: exact C-string search over the whole PE image
  (`strx.py`) for "Machete(DLC)", "Unarmed", "Medium"; COVERED: AC4BFMP.exe image; NAMES: none found. This only proves
  the debug ToString is not compiled in MP, not that the enum is missing.

## 2. Data found
### WeaponComponent layout [V reflection 0x2A5E178 + body decode]
Serialized after hash `0x1C1EEAC3`: `01 00 00 00 00`, **u32 WeaponType**, u32 WeaponDesc, WeaponStats `{Speed, Damage,
MaxCombo, EnableParry, MoraleHit}` (u8 ×5, after hash 0xF5205F9D), **ItemSettings handle (u64)**, SoundSet / Secondary / NPC
SoundSet refs, …, RangedWeaponProperties (0x91EE44AE) when ranged.
InventoryItemSettings (0x2A5CDD8) body: 4 bools, ULCMode, DefaultPrice, ResourcePrice, ItemName UIString id,
ItemDescription UIString id, **Categorization {2 = weapon, sub = WeaponType}**, Rank.

### Machete
| object | forge / entry | facts |
|---|---|---|
| `ACGA_W_P_AvelineMachete` Entity 0x76816FFB8 | **sp/DataPC** entry 147 (own datafile) | [V] **WeaponType 9**, Stats 3/2/3/parry/0, ItemSettings = `SW_Machete`, SoundSet `WeaponSoundSet_Small_Tomahawk`; mesh `CHR_W_P_AvelineMachete` (LOD0 + LODSelector + BoxShape + 3 textures) |
| `SW_Machete` InventoryItemSettings 0x76816FFF9 | sp/DataPC, Game Bootstrap Settings | [V] price 2475, name id 0x59156, desc id 0x59157, Categorization {2, 9}, Locked = 0 |
| `EconomicSystemSettings` 0x6E1A3E32 | Game Bootstrap Settings | [V] holds `InventoryItemSettingsEntity {SW_Machete → ACGA_W_P_AvelineMachete}`, the same record type as every cutlass/sword (91 records); SW_Machete also in its item list @0x37ED |
| `PlayerProgressionManager_ACGA` 0x869CDD37 | Game Bootstrap Settings | [V] an Aveline progression character whose LogicalInventory holds Pistol, **SW_Machete**, Pistol, `ACGA_DW_Blowpipe_Avelines`, `ACGA_HiddenBlade_Aveline` |
| `CHR_P_Aveline_Machete_DynActionblocks` DynamicActionBlockWrapper 0x839B57F1F | Game Bootstrap Settings (copy in dlc_1) | [V] holds `Fight_Aveline_Small_{Basic 123, Combo 270, Counter 151, Stunkill 15}_Machete` aliases + `Fight_Aveline_Hurt_Machete`; aliases unique to these blocks (no overlap with any other block) |
| `CHR_Weapon_AddOn` BuildTable 0x1AEE0D81 | Game Bootstrap Settings | [V] a BuildRow adds the machete dyn blocks next to Edward's sword/smallweapon/quadpistol/blowpipe add-on skeletons; **referenced by all 33 `CHR_P_EdwardKenway_*` outfit entities** and `CHR_P_Aveline_Default` (refs2.tsv). Row-selecting BuildTag value = u64 0x862725262 / RowSelector 0x137670CE4: [U] unresolved |
| Freedom Cry machetes | dlc_10 `DataPC_10_dlc.forge` | [V] 4 entities `DLC_CN_CHR_W_P_Machete_{Basic,CarefulItsSharp,Epic,RunAway}` (Basic: **WeaponType 2**, Stats 2/2/5/parry/0, item `DLC_CN_ACGA_MW_Machete_01`); 4 items `DLC_CN_ACGA_MW_Machete_01..04` (Categorization {2, 2}); own blocks `DLC_CN_Machete_{Basic,Combo,Counter,Stunkill}`, `DLC_CN_Fight_WeaponManip`; sound `DLC_CN_WeaponSoundSet_Medium_Machete`; wired through `*DLCAddon` objects (Economic, PPM, Cheat, UIInventoryItem) that exist only in dlc_10 |
| props | CaribbeanSea/Havana/Hideout/Kingston/Nassau, dlc_10 | `CHR_CWL_Machete_01A` (civilian prop), MP `ACGAMP_CWL_Machete` |
- Anim counts [V names]: 855 SP clips with "machete" in the name, 1,470 in the DLC forges.
- Code [V]: `sub_15D6340` (shop notification) shows Categorization {2,2} as "MACHETE" only if `sub_56B270(dword_2ABE4D4, 10)`
  (a DLC-10 check) is true. FightSettings has `ComboLengthMachete` / `NPCComboLengthMachete`.
- Direct `cmp [reg+30h], 9` sweep found 1 hit (0x1B831B4, not a WeaponComponent). Machete logic goes through getters
  and alias tables. METHOD: `83 7x 30 09` for eax/ecx/edx/ebx/ebp/esi/edi; SKIPPED: getter calls, `mov reg,[x+30h]; cmp reg`,
  switch tables. This is not a "no code" claim.

### Tomahawk
- Model [V]: `AC3_CHR_W_Tomahawk` LOD0 35.5 KB + LOD1, skeleton `AC3_Weapon_R_Tomahawk` + BallJoint, in
  `DataPC_WhiteRoom/DataBlock_WhiteRoom_MenuStart_3D` and `DataPC_extra/FX_Whiteroom_Menu_Shop_FakeWeapon`.
- Template [V]: `WhiteRoom_MenuStart_3D_Prop_Tomahawk` (0x42598E634) has a WeaponComponent: **WeaponType 2**
  (AC4 calls 2 "Machete(DLC)", so FC's machete reuses the AC3 tomahawk slot), Stats 3/3/3, SoundSet `WeaponSoundSet_Small_Tomahawk`,
  ItemSettings handle 0x100014590 (not a resource in any scanned forge).
- Sounds [V]: `WeaponSoundSet_Small_Tomahawk(_NPC)` (the Aveline machete uses them too), `WeaponSoundSet_Small_Stone_Tomahawk`.
- Anims [V]: 27 clips, all assassinations: `xx_h_assassina_tomahawk_{air,fall,jump_air,run_front,run_back}_*` and
  `ACGA_h_assassina_run_tomahawk_*`, in `HumanGround_Assassination2` (Edward's Human_ActionKit). **No tomahawk combat set.**
- HUD [V]: `HUD_ICON_Tomahawk_Large/Small` textures; UI models `UI-HudObject_{Player,Iron,Stone}_Tomahawk`, plus axes and
  war clubs (AC3 inventory leftovers, DataPC_extra).
- No InventoryItemSettings has "tomahawk" in its name (1,333 SP items + DLC items listed).
- Axe (related): `TPL_W_Axe` / `CHR_W_Axe` = WeaponType 3 Heavy (brute axe, already in game).

### Bow
- Model: **no in-hand bow mesh** in any SP, DLC or MP name. METHOD: regex `bow` tokens over 1.27 M SP+MP and 360 k DLC
  resource names, minus bowsprit/shipwreck/violin/bowl; COVERED: all 25 SP forges, dlc_1, dlc_2, dlc_10 (3 forges), MP entry
  names; NAMES: only **`UI-HudObject_Rambow_01`** (UI model, LOD0 17.7 KB, DataPC_extra). MP datafile bodies are not parsed (v26).
  Crossbow: only the skeleton `Addon_Human_Weapon_Crossbow` in the ACB-era `TPL_CrossBowMan` (no mesh).
- Arrow [V]: `TPL_WP_Arrow` entity (WeaponComponent **type 17 Arrow**, mesh `TPL_WP_Arrow_LOD0` + BoxShape), referenced
  by `GameSetting "Game Settings"` @0x65; `TPL_WP_Small_Arrow`; `ProjectileSoundSet_Arrow`; `FX_CrossBow_ArrowTrail`.
- Anims [V names, refs]: `ACGA_QuickShot_Bow` (35 clips `xx_range_weapon_bow_reflex_*`, `…focus_unsheathed_waitturn_*`),
  `HumanGround_RangedWeapons_Bow_beam` (73: aim up/mid/down, shoot, cancel, sheath), `HumanGround_RangedWeapons_Bow`
  (360 aliases per anim survey; the action parser fails on it), all **inside Edward's `Human_ActionKit`** (Game Fix @0x40F/@0x577)
  and Adewale's FC kit. Same layout as the blowpipe blocks (`ACGA_HumanGround_RangedWeapons_Blowpipe_{QuickShot,FocusAim,FocusBeam}`).
  Plus `…Bow_Horse` 189 (AC3).
- Code [V]: `sub_1CE2010` returns 2 when the slot-9/2 weapon is **type 15 Bow** and the slot-1 item is missing or **type 17 Arrow**.
  `sub_1D45A80` / `sub_1D88940` (player state handlers; the latter plays alias 0xC42E9E4E via `0x6625D0`) branch on slot-1
  type 15. `FightSettings`: OneOnOneBowDamage, OneOnOneCrossbowDamage, CrossbowCounterKillsConsumeAmmo.
  The AC3 bow/arrow state code is still in the PC binary; whether AC4's aim/fire states complete it: [U].
- HUD [V]: `Bow_Map` icon, `AC3_EconoObject_Arrows/Quiver1/Quiver2` icons, UI models `UI_WP_Arrow`, `UI_WP_Arrrow_Quiver`,
  `UI-HudObject_SmallQuiver_1/2`, `UI-Reachargeable_Arrows`.
- No bow or arrow InventoryItemSettings. Rechargeables present: bullets, smoke, berserk/sleep/rope darts.

### Localization
`LocalizationPackage_English` (DataPC, 760 KB) is Huffman-coded (tree of u16 pairs + bitstream); I did not decode it.
Name ids to look up once decoded: SW_Machete 0x59156/0x59157. FC machete items carry inline debug names ("machete 01").
Exe strings: "MACHETE" (shop), "Machete", "Bow", "Arrow", "Crossbow" (enum ToString only). **Text: [U].**

### Freedom Cry / Aveline
- **Freedom Cry is installed inside this AC4 install as `dlc_10`** [V files]: `DataPC_10_dlc.forge` 707 MB,
  `DataPC_DLC_CN_CaribbeanSea_10_dlc.forge` 1.26 GB, `DataPC_DLC_CN_PortAuPrince_10_dlc.forge` 1.10 GB, 9 voice/sfx `.pck`.
  AC4BFSP.exe has a DLC-10 check in the shop code [V]. FC runs on this exe: [U] (not launched).
- **Aveline mission = `dlc_1/DataPC_Aveline_1_dlc.forge`** 673 MB [V]. Its copy of the machete dyn blocks and BuildTable equals
  the base-game ids (0x839B57F1F, 0x1AEE0D81).
- Could FC machete data load in the main game? Its items, economy and progression entries sit in `*DLCAddon` objects in dlc_10.
  Loading them during Edward's campaign is [U]. The Aveline machete needs none of that: it is already in base DataPC.
- MP: per-persona weapon add-ons `ACGAMP_ID100..120_WeaponAddon{Basic,Silent}`, `*_weapons_MapDesc`, `Small_axe(_Gold)`
  icons. Contents not parsed (v26), [U].

## 3. Restore routes
| # | route | what it uses | effort | risks |
|---|---|---|---|---|
| **M1** | **Machete (Aveline)**: ASI adds `SW_Machete` to Edward's inventory and equips it in the melee slot. Optional: shop entry (data exists in EconomicSystemSettings) | base DataPC only; moveset row already in Edward's `CHR_Weapon_AddOn` | ASI 1 day + 1 live run | [U]: the equip call (add = `sub_17F11E0`, equip setter not found yet); [U]: which BuildTag turns the machete row on; hand attach (sword vs smallweapon add-on); name text |
| M2 | Machete (FC, 4 variants, type 2) | dlc_10 entities/items | 3–5 days | dlc_10 addon objects not loaded in the main campaign; DLC-10 gates (`sub_56B270(...,10)`); type 2 is AC3's tomahawk slot |
| **T1** | **Tomahawk = re-skinned machete**: point `ACGA_W_P_AvelineMachete`'s visual at `AC3_CHR_W_Tomahawk` (copy mesh + skeleton into the DataPC entry, AnvilToolkit repack) or swap the mesh at runtime; it uses the machete moveset and the tomahawk sound set (already shared) | WhiteRoom/extra AC3 mesh, HUD_ICON_Tomahawk | 2–4 days after M1 | data repack; tomahawk kills need the assassination selector to pick the 27 tomahawk aliases ([U] how it chooses; fallback: CharacterActionSet alias pairs swapping normal kill aliases for tomahawk clips) |
| **B1** | **Bow on the blowpipe engine**: keep type 18 (aim camera, target tracker, RangedWeaponProperties, ammo); swap the visual to `UI-HudObject_Rambow_01`, remap blowpipe QuickShot/FocusBeam aliases to the bow clips (CharacterActionSet pairs / AnimSet), use the `TPL_WP_Arrow` mesh as the projectile and `ProjectileSoundSet_Arrow` | blowpipe templates, bow clips in Edward's kit, arrow template | 1–2 weeks | UI mesh may lack weapon bones/LODs or a usable pivot; no string animation; quiver/holster; darts' status effects to replace with damage |
| B2 | Real type-15 bow (AC3 state code) | `sub_1CE2010`, `sub_1D45A80`, `sub_1D88940` + bow blocks | weeks, open-ended | AC3 states half-removed; no bow WeaponComponent/RangedWeaponProperties to copy; [U] whether the aim/fire path still exists |

## 4. Recommended next step
1. **M1 static**: find the equip setter (the slot-getter vfunc `+368` on entity+268/+0x10C is used by `sub_1CE2010`; look for
   its sibling setter and the Aveline-swap code that loads `PlayerProgressionCharacterData` inventories), and resolve the
   machete BuildRow tag (u64 0x862725262).
2. **M1 build**: `D:\AC4-WEAPONS\game` hard-linked copy + `AC4Weapons.asi`, hotkey: add `SW_Machete`, equip it.
   **PASS**: Edward's equipped melee WeaponComponent +0x30 == 9 **and** an alias log (detour `0x65DCB0`) shows
   `Fight_Aveline_Small_*_Machete` aliases on attack/counter/stun-kill. **FAIL**: either missing, or a crash.
   Control: the same log with the default sword. Live run only when no AC4BFSP/AC4BFMP process is running.
3. Then T1 (tomahawk re-skin), then B1. Decode `LocalizationPackage` in parallel for names.

Not built: no PoC. Both game copies were in use at every check, so nothing could be tested, and the equip call is not verified yet.
