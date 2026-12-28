# Blunderbuss without hooks: assessment (2026-12-15, no rebuild)

Source: release ini + src/bb_fc.cpp, aw_*.cpp; hook list from the release-config log (plugins_mainmirror/AC4Blunderbuss.log).
Status tags: [CODE] read in source; [UNVERIFIED] data route not tried.

## Code patches active in the release build
| # | Patch (address) | What it does now | Needed? | Data route |
|---|---|---|---|---|
| 1 | frame pump 016FAACD | runs the mod every frame | only because of 10-14 below | none (goes away if they do) |
| 2 | slot bones 016A0380 | gives slot 36 a bone on Edward (he lacks FC bone CD3BF5DF) | yes | add a back bone to Edward's skeleton data [UNVERIFIED: AnvilToolkit skeleton edit] |
| 3 | back pose 016E9B14 | offsets the holstered gun onto his back (attach matrix is identity) | yes | same as 2: a bone placed on the back needs no offset |
| 4 | sound set F968F0 | fills FC's empty WeaponSoundSet 0xf90f8a78b with fire/reload events | yes | write the 4 event ids into that data object [UNVERIFIED] |
| 5 | equip 013AB140 | records wheel selection (used for the icon redraw) | only for 12 | none |
| 6 | fire 016DEE60 | log only (FireLog=1; NativeOnly=1 fires natively) | no | drop |
| 7 | DLC check 0056B270 | ModeForce=0: returns the game's own answer | no | drop |
| 8 | PlayByAlias 0065DCB0 | log only (framework) | no | drop |
| 9 | XInput imports | trigger reads, test pad | no (native fire) | drop |

## Runtime changes made through the game's own functions (not patches, still code)
| # | What | Data route |
|---|---|---|
| 10 | activate 8 FC addons at the title + world addon 9e26d863f in world | [UNVERIFIED, biggest unknown] make the content load without the DLC holders |
| 11 | push Adewale's blunderbuss action blocks + shotgun hurt reactions into player ActionKit 0x8099a | add the 5 blocks to that kit in data [UNVERIFIED] |
| 12 | wheel icon for value-20 item | give the item an icon in its UI data [UNVERIFIED] |
| 13 | give gun + shell pouch | starting inventory / store entry [UNVERIFIED] |
| 14 | Wwise layer 01C40F5A volume -6 -> +10 dB (+ planned 100 ms delay -> 0) | edit HIRC in sounds_sfx.pck bank 3F0F875D [UNVERIFIED repack] |

Verdict: 4 of 9 patches carry behaviour (1-4 plus 5 for the icon); 4 are diagnostics and can go today. Moving the rest to
data needs: one skeleton edit (2+3), one sound-set edit (4), one bank edit (14), kit/item/icon edits (11-13), and the open
question 10 (whether FC content can be loaded by data at all). 10 decides whether "no .asi at all" is possible.

## Item 10: can Freedom Cry content be switched on by data? (IDA AC4BFSP.exe 1.08, 2026-12-15 17:30)
Engine package selection, sub_443B00 / sub_4438F0 (thiscall ContentLoadingThread), three branches [V decompile]:
1. byte_2AC07A4 set -> sub_437660: every package's holders. METHOD xrefs_to 0x2AC07A4: 8 refs, all reads, no code
   writer (set through an options table [UNVERIFIED which]); the same flag bumps SaveGameManager+696 (sub_447DB0) and
   blocks sub_17CDFE0. A dev/test mode, not a route for players.
2. thread+382 count != 0 -> sub_437730 per id in thread+376: an explicit package list (filler not traced).
3. else sub_437800: holders of packages whose +0xC == 0 [V]. dlc_10's package has +0xC = 1 (live RPM, earlier).
Name: +0xC is InstallMode (crc 0xF011E78A in the 820k dictionary; enum ContentInstallMode_Automatic / _Manual).
Holder serializer sub_4F07E0 (vtable 0x1E49CE8) reads AddonClassID raw, ContentAddon handle (0x9832F85D), Mode raw,
ContentPackage handle (0x4DB4B1FE): packages are data objects referenced by handle.
METHOD for "InstallMode is in the data": the name is a reflected-type name (dictionary) and packages are handle-loaded
objects; the package serializer itself was NOT found (immediate search for crc InstallMode / PackageID / Addons /
AddonHolders / ContentInstallMode: 0 hits in AC4BFSP.exe; AC4BFMP.exe not checked). => [UNPROVEN] until the package
object is read in its data file.
Routes, in order:
- A: data edit dlc_10 ContentPackage InstallMode 1 -> 0. Engine then activates ALL 48 dlc_10 holders through its own path
  (sub_76E290). The mod activates only 8 + the world addon; what the other 40 do to Edward's campaign is unknown.
- B: new data package with InstallMode 0 holding only the 8 (+1) holders. Needs how packages are registered (thread
  +0x13C list -> obj+56) [not traced].
- Timing risk: the world addon hung the game when activated at the title screen (E36); the engine path may load it
  at another time [UNVERIFIED].
Next step (cheapest decisive): read the dlc_10 ContentPackage object bytes from its forge (AnvilToolkit), confirm an
InstallMode field = 1; then one test run with it set to 0 and the mod's addon activation off.
UPDATE 17:40 - InstallMode IS data [V]: exe reflection (tools/refl.py over AC4BFSP.exe 1.08 class-infos) for
ContentPackage 0x4DB4B1FE: PackageID U32 +8, InstallMode Enum ContentInstallMode +0xC, AddonHolders SmallArray +0x10,
World Handle +0x18, CompleteWorld Bool +0x1C, AffectsSaveGames Bool +0x1D - all with the serialize flag (0x02000000).
ContentAddonHolder: AddonClassID, Addon, Mode (enum ContentAddonMode: Additive / Complete), Package serialized; Active
(+0x18) runtime only. So route A is a one-value data edit (Manual -> Automatic) and route B (own package, Automatic,
only our 8+1 holders) is data too. Still untested in game: what the other 40 holders do (route A), how packages are
registered (route B), AffectsSaveGames on saves, and world-addon timing.

## Item 10 tested in game (18:10-18:20, test copy D:\AC4-BB, release build, BootAddons= WorldAddon=0)
Package: dlc_10/DataPC_10_dlc.forge datafile 0xea8b768f5 (ContentPackage, PackageID 10, InstallMode 1, 48 holders of 40 B,
AffectsSaveGames 0). Override through Community Patches ModPackages (Mods/<name>/DataPC_<name>.forge, ac4outfit patchdf /
setbody verbs, forge writer from Outfit Studio).
- Route A (InstallMode 0, all 48): rpm_cm.py -> pkg 0xea8b768f5 inst 0, 47/48 holders active, engine path only. Those 47
  include MissionRoot, CodeNoirTitleMenu, Credits, StoryRecap, PlayerProgression, FastTravel, MapIcon, Notoriety, CrewManager,
  ShipUpgrade, AnimusDatabase... (names via refl.nm(AddonClassID)): Freedom Cry's game layer. Rejected.
- Route B (InstallMode 0, only the 9: 8 BootAddons + CodeNoirDLCAddon 9e26d863f): rpm_cm.py -> holders 9, active 9, all
  addon objects loaded, no mod activation (log "boot addons: 0", no "world addon" line). No hang (the world addon had hung
  the game when the mod activated it at the title screen, E36). Native fire x2 (FIRE from 013DA166), kit blocks added
  (89 -> 94), wheel icon, fc blast all as before. Save backed up and restored after both runs.
- Not checked: visuals (window capture returns blank/empty since ~12:46), hit reactions on guards, a save/load cycle.
- Builder: hookfree/make_pkg.py. Forge not committed (it carries game data); rebuild from the user's install.
=> Item 10 moves to data: the mod's addon activation (FcPreWorld queue + world addon) can be dropped when the
   FcBlunderbuss mod forge is installed.

## Looks and play with the data-only loading (18:25-18:40, test copy, FcBlunderbuss mod forge, BootAddons= WorldAddon=0)
- Window capture gives no frames (display dark; ddagrab hangs too, keep-awake + mouse nudge did not help). Frames taken
  inside the game instead: [General] FrameGrab=1 + cmd verb `frame <name>` (Present hook, test build only). Long batches
  stall the cmd file: send chunks of ~20 lines.
- Sheet out/hookfree/hookfree_ingame.jpg: holstered on the back from 3 sides, aim, muzzle flash, smoke, reload, holstered
  again after a relaunch. 5 native shots (FIRE from 013DA166), reload anim + "cancel reload" prompt, shells 7 -> 6 -> 7.
- Save/load: the game autosaved during the session (2.save 18:37); relaunch from it: package 9/9 active, gun owned,
  fires. Test save restored from savebackup-180913 afterwards.
- Guards: no guard reacted to gunfire on this dock (frames every 1 s for 10 s after each shot); hit reactions still
  untested (also never tested with the hook build).

## Weapon selector entry, data only (19:00-19:30, test copy)
- Before: the selector's tool rows were [pistol, smoke, rope dart, knife] | [sleep, berserk, treasure map, throw money];
  no blunderbuss (frames t_0-9, 10 LEFT/RIGHT steps). The gun was only ever drawn by the mod.
- Why: the selector layout is data. Getter sub_1BB2490: FC's UIWheelContextDLC (dword_4DF5138+12) only when
  ContentManager+0x224 bit 9 (sub_56B270(cm,10)) is set (live value 0), else Black Flag's UIWheelContext
  (dword_4E3B958). BF's lives in Game Bootstrap Settings 0x800, record UIWheelContext_Container 0x6d3d218bc
  (bbdump grep: hit on item id 0x769adfaec). QuickSelectorSlots[0] (HUD mode 2, left tools) = 4 items, no tool 20.
  BF's tool-20 item 0xa46240a02 exists with no icon/name. FC's layout puts its tool-20 item first in that row.
- Fix: hookfree/make_wheel.py: blunderbuss handle first in QuickSelectorSlots[0], appended to the "Tools" wheel slot,
  FlashIconName IconWeapons_Musket, name Oasis 519629 ("pirate blunderbusses", BF's own line; TempString is not shown,
  FC's 40056300 is not in BF's text: both tested blank). Written with ac4outfit setbody as Mods/FcWheel (75 MB: the
  whole bootstrap datafile, 13,458 records).
- In game: shown first in the left row with icon, name and 7/8 shells; one LEFT press -> EQUIP value 20 from 01ABB3D7
  (the selector path), aim, fire, shells 7 -> 6. Sheet out/hookfree/selector_ingame.jpg.
- Caveat: replacing the bootstrap datafile conflicts with any other mod that replaces it.

## Real name and icon in the selector, data only (19:45-20:15, test copy)
- Name: FC's text lines come with its LocalizationDLCAddon 0x9bd3190ae (Mode 0 Additive). Added as the 10th holder in
  make_pkg.py; the wheel item keeps FC's Oasis line 40056300 -> selector shows "blunderbuss".
- Icon: FC's art is in FireData "bludDLC" 0xae5994801 (dlc_10): image 1 (59x40, texture bludDLC_0_MapDesc
  0xafa430f79), shape 8, sprite 9, export IconWeaponsDLC_Shotgun. Nothing in either game references bludDLC, and the
  BF HUD finds icons by export name in "blud" 0x17da5b25a (DataPC_extra). hookfree/make_blud.py copies image/shape/
  sprite/export into blud's movie (new ids 504-506, before the root's last ShowFrames) and adds the texture ref to
  blud's TextureFiles; ac4outfit `mergerec` (new verb) appends the two texture records to the blud datafile
  -> Mods/FcIcon (1.2 MB). FlashIconName = IconWeaponsDLC_Shotgun.
- In game: selector shows FC's flared-muzzle icon (frames3/i_sel, zoom out/hookfree/selector_real_icon_zoom.jpg),
  name "blunderbuss", 7/8; it stays equipped, aims and fires (FIRE from 013DA166).
- Data packs now: FcBlunderbuss (package, 10 holders), FcWheel (bootstrap layout, 75 MB), FcIcon (blud).

## Shipped (2026-12-15 evening)
- AC4-MAIN: Mods/FcBlunderbuss, FcWheel, FcIcon installed; plugins/AC4Blunderbuss.ini BootAddons= WorldAddon=0 WheelIcon=0
  (backup plugins/backup-bb-20261215-194005-pre-datamods). The .asi still does kit blocks, gun grant, back pose, sound.
- cpmod/: pure-Python builder (forgelib.py + make_mods.py). Output = the Rust-built tested forges byte for byte except
  the info timestamp (entry 1 +0x28). PR https://github.com/Kamzik123/AC4BFCommunityPatches/pull/2 (tools/FcBlunderbuss).
- Data-only run (test copy, asi gameplay off: ShotgunKitData/HurtBlock/SlotBone/BackPose/GiveGun/BBFire/ShotSound 0):
  selector entry, icon and name show; LT/RT: no aim pose, no FIRE line. Frames out/hookfree/frames4-dataonly.

## Hook-free data results (21:00-22:00)
Test copy D:\AC4-BB, asi loaded only as test driver (input, frames, log); every gameplay flag 0 unless stated.
| Piece | Data edit (make_mods.py) | Oracle / result |
|---|---|---|
| give gun | PPM rule copy of rule 0: owns ACGA_HiddenBlade -> ActionQuestItem gain 0x93b4825aa | g5: gun taken (cat 2 items 8->7), trigger gained -> EQUIP + fires. f1 vs f0 (Dec-13 save, never had the gun): with rule cat 2 items 8 + slot 36 used 1, without 7 + slot 36 max 0. Rule fires at load. PASS |
| shells | rule gain DLC_CN_Shotgun_bullet x8 | g7: 7 -> 8 in an existing cat-77 container. PASS when the container exists |
| shell container | rechargeable cat 77 lvl 1 added to Edward's InitialPlayerProgressionCharacterData InventorySpecification (PPM +0x186ed) | f2: Dec-13 save has NO cat 77 container after load -> spec is not merged into existing saves (runtime char data comes from the save: sub_1441650 snapshots inventory, sub_18A0240 merges PPM+0x23C char data). New game: UNVERIFIED |
| back bone | DLC_CN_Addon_CHR_W_Shotgun (+ ball joint data) copied into 0x800; CHR_Weapon_AddOn 0x1aee0d81 gets Skeleton column 0x1f and row 9 entry | h1, SlotBone=0: fcbone CD3BF5DF YES, slot 36 max 1 used 1, gun on back. PASS |
| draw/fire/reload | (FcKit, earlier) | g8/f3 BBFire=0: aims, FIRE from 013DA166, smoke, cat 77 8->7. PASS |
| sound | WeaponSoundSet 0xf90f8a78b SoundFire 0x1cc5=26976680 r50, ReloadA/B/C 0x1d01/0x1d3d/0x1d79 = 42224C/F/E r12 | s1/f3 SndLog: set +C78 = 26976680 at the shot, play handle set. PASS. Blast layer still -6 dB (needs sounds_sfx.pck edit, not done) |
Open: shell container on saves that never had one; blast loudness.

## No-hooks follow-up (22:30)
- f4 (current test save, pouch present): fire event = BF pistol blast E66573C8 (make_mods default; FCBB_FIRE=26976680 for FC's).
  Selector "blunderbuss 8/8", aim, smoke, cat 77 8->7, slot 36 used 1. PASS.
- p1 (Dec-13 save, no pouch) + pouch upgrade rule DLC_CN_Upgrade_ShotgunBullet_Pouch_Basic 0xaae32a46e (FCBB_POUCH=1):
  no cat 77 container after load; selector "pistols 1/10"; RT fired a pistol. Upgrade rules do not create a missing container. FAIL.
- m1 (AC4-MAIN's own save, last written 12-15 00:46, before the asi release): gun given (cat 2 items 8, slot 36 used 1),
  no cat 77 container -> blunderbuss unusable with data only on krys's main save.
- Container creation path: sub_155AB10 (adds missing categories) is reached only via sub_1563D70 <- sub_1425580 (vtable
  0x26C4628 slot 17), sub_1441650 (snapshot), sub_1463F20; ammo category for selector value 20 is hard-coded 77 in
  sub_14AA130 (1->11 pistols ... 20->77, 21->76) - category remap is code, not data.
- 3dm save files are XOR-obfuscated (16-byte repeating pattern visible), content not decoded.

## One-time pouch migration of AC4-MAIN's save (krys chose option 1, 22:30-22:50)
- Save request: sub_447E70 thiscall([0x2ABEAE4], flags, sub, now). 64,15 = options save (1.save only); 2,2 / 1,2 = game save
  (callers sub_5690F0, sub_58A060; ActionSaveGame vt 0x2707B78 slot 22 = sub_1943F60 passes (SaveAction, 2)). Lab verb `savereq`.
- q1: GiveGun path (AddContainer plain, level 0 cap 0) + load autosave -> not persisted. q3: savereq 64 15 -> not persisted.
- q5 on a copy of AC4-MAIN's save: `fccont 77 r` (rechargeable, level 0 cap 5) + fcgive pouch upgrade aae32a46e (-> level 1
  cap 8) + fcgive shells x8 + `savereq 2 2` -> 2.save written. q6/q7 reload with data packs only: cat 77 level 1 8/8,
  selector "blunderbuss 8/8", item 93B4825AA fires (pistol blast E66573C8), 8->7, slot 36 used 1. PASS.
- Installed: AC4-MAIN 2.save (+ saves.ini Save2 line; krys's 1.save options kept), Mods FcBlunderbuss/FcWheel/FcIcon/FcKit/FcSound
  from make_mods.py defaults, AC4Blunderbuss.asi + .ini removed. Backup: D:\AC4-MAIN\backup\20261215-blunderbuss-pre-pouch.
- Limit: every in-game check ran with the asi loaded as test driver (gameplay flags 0); a run with no asi at all has no frames/input.

## 2026-12-22 knives, loot, stores (static; not run in game)
| Fact | Method | Result |
|---|---|---|
| Knife item 0xafd4f6f3 (ESS KnifesObject, removed by sub_13FAB80 tool 7) | entry scan of all MAIN v27 forges + bbdump grep DataPC/patch/extra | referenced only by ESS and TPL_WP_Throwing_Dagger in 0x800; defined nowhere -> added (make_ammo.knives) |
| Tool usable rule | decompile sub_13BBA40 (only caller sub_1478520, vtable 0x26c77bc) | tool 7: count>0 AND max>0; 2/15/16: never; 19: special; others: max>0 (sub_1390720 = sub_19DB9F0 container max) |
| FC loot list merge | decompile sub_141C270 | bool addon+0x54 set -> ESS+208 cleared, addon list copied; unset -> nothing. Serialized bool at body 0x1a66, count 0x1a67, 29-byte entries from 0x1a6b |
| Container max source | PPM InventorySpecification containers hold Category/Level/Count only | max comes from ESS container levels (cat 8 level 0 was 1) |
| Store lists | shopg.py over the page-0x78bae261c grep hits | 28 datafiles (8 interiors, 20 cells) hold the Rechargeables group; interior companions share ids with different bytes across worlds (0x75717e9c7: 180463 Havana, 180656 Nassau/Kingston) -> needs renamed-id carry (ac4map) |
| Decode check | tools/dec.py on built records | knife item, UI item, page (7 refs), ESS cat 8 (max 10), FC addon (7 rewards): REM 0 |
| Base build | FCBB_AMMO=0 vs MAIN Mods datafiles | FcWheel/FcBlunderbuss/FcIcon/FcSound/FcKit byte-identical |
