AC4-MAIN - Black Flag with the graphics mod + combat mod (one plugin, AC4Main.asi), plus the hot-swap, rope dart and
weapons plugins, running beside Kamzik123's Community Patches.            (README updated 2026-12-14)

START
  Launch AC4 Main.bat   (starts game\AC4BFSP.exe directly, not through Steam)
  Saves: game\saves (this copy only; seeded from the AC4-GFX copy on 2026-12-13).

MENU (since 2026-12-14 17:05): everything is in the Community Patches window - press Insert.
  Sidebar group "AC4 Mods":
    Graphics   the graphics panel (tonemap, lighting, world, switches, presets; Save/Revert/Undo in its top bar)
    Combat     the combat panel (presets incl. "Claude - Krys Current"; changes apply live, Save -> AC4Combat.ini)
    Weapons    AC4Weapons.ini, key by key (applies at the next start)
    Rope       AC4Rope.ini, key by key (applies at the next start)
    Hot-swap   the hot-swap panel (outfits / weapons / tools / ship parts / characters)
    Healing    AC4Healing.ini, key by key (applies within a second)
  Our own panel keys (F8, F3, F1) and Ctrl+F/T/L graphics keys are off while Community Patches is loaded.
  The game gets no input while the Insert window is open. Community Patches' own keys: F2, F4-F7, F9-F12, H, C.
GAMEPLAY KEYS (game window focused)
  G / LB+RB     rope dart selected: hold to aim, release to fire a swing rope (AC4Rope)
  L / P   weapons actions (AC4Weapons)
  O       drink a rum flask, I = test hurt (AC4Healing)
  Community Patches' Graphics module rewrites most renderer switch bytes every frame: those switches show greyed
  in the Graphics page with its label; set them in its own Graphics page.

SETTINGS AND PRESETS (all under game\plugins\)
  AC4Gfx.ini, AC4Combat.ini, AC4Main.ini     your settings (Sync never overwrites them)
  presets\*.ini              graphics presets: yours (Clean ACES, Game original, Golden hour, Krys, Moody)
                             + 8 "Claude - *" presets
  presets\combat\*.ini       6 "Claude - *" combat presets (Insert > AC4 Mods > Combat -> Presets: Load / Overwrite / Save as)
  AC4Combat.learned.ini      the counter-break animation the combat mod learned (UseCounterAnim)
  D:\AC4-MAIN\custom-presets\{gfx,combat}   master copies of the Claude presets; Sync puts back any that are
                             missing, and never overwrites, renames or deletes a preset.

SYNC MODS (Sync Mods.bat)
  Copies the latest graphics + combat sources (D:\Default Project\projects\assassins-creed\bf-gfx and bf-combat,
  only read), applies the AC4Main edits to the graphics overlay, rebuilds game\plugins\AC4Main.asi and deploys it.
  - Refuses to run while this copy's game is running (other copies, e.g. AC4-SPAWN, do not block it).
  - The old plugin is kept as AC4Main.asi.prev. A failed build or a changed patch anchor leaves the deployed plugin,
    shaders and src untouched (exit 3 = anchor, 4 = build).
  - Your inis and presets are kept. "Sync Mods.bat -RefreshIni" takes AC4Gfx.ini / AC4Combat.ini from the
    AC4-GFX / AC4-COMBAT copies (old ones saved as *.bak-<time>) and keeps your graphics panel key (F8).
  - The F8 / F3 keys survive a sync: they live in your inis, and the built-in defaults are F8 / F3 too.
  - Other switches: -BuildOnly (build only, allowed while the game runs), -NoFetch (rebuild src\ as it is),
    -ProjRoot <dir> (take the sources from another checkout).
  - build-info.txt shows the last build and which source commits it used.
  - Does not touch AC4Hotswap / AC4Rope / AC4Weapons or Community Patches.

TESTS
  tools\test\run_tests.cmd   headless check of the combat panel (save/load round trip, comments kept) and of all
                             14 Claude presets (every key present, ranges, "Krys Current" == your AC4Combat.ini).
                             PASS = exit 0.

LAYOUT
  game\                hard-linked game copy (forges/exes/dlls), real copies of small files
  src\gfx, src\combat, src\third_party   copies of the mod sources (overwritten by Sync)
  src\main\            AC4Main glue (DllMain + combat panel) - owned here, never overwritten by Sync
  tools\sync.ps1       build/deploy, incl. the anchored overlay.cpp edits
  tools\merge_ini_keys.py   adds new keys to an ini without changing existing lines
  tools\make_main_install.ps1   recreates game\ from D:\AC4-GFX\game

OTHER PLUGINS (not touched by Sync Mods)
  AC4Hotswap.asi + .ini (log AC4Hotswap.log), from feature/coop-hotswap hotswap\ (standalone, no co-op).
  AC4Rope.asi + .ini (log AC4Rope.log), from D:\AC4-ROPE. Beam is off ([Beam] Enabled=0).
  AC4Weapons.asi + .ini (log AC4Weapons.log).
  AC4Healing.asi + .ini + _props.txt (log AC4Healing.log), from D:\AC4-HEAL branch compat/kamzik-2026-12-14
  (installed 2026-12-14). O drinks a rum flask, I = test hurt, campfires / taverns heal, tavern + ship's wheel refill;
  flask bottles under the health bar. Backup before it: backup\20261214-170240-pre-healing.
  All of them share the game-thread hook 0x016FAACD by chaining (their logs say "pump chained").
  Undo one: delete its .asi and .ini.

COMMUNITY PATCHES (Kamzik123, added 2026-12-14)
  game\dinput8.dll is Community Patches' proxy; it loads CommunityPatches\modules\*.dll, and the last one,
  ZZ_AC4Mods.dll (ours), loads plugins\*.asi after them. The Ultimate ASI Loader that was dinput8.dll is in
  backup-pre-kamzik-20261214-012147\removed-from-game.
  Full write-up and roll back: D:\Default Project\KAMZIK-COMPAT-2026-12-13.md

BACKUPS (D:\AC4-MAIN)
  backup\presets-20261213-054900          your original presets before Claude presets were added (+ MANIFEST.sha1)
  backup\claude-gfx-v1                    the first, stronger Claude graphics presets
  backup\combat-keys-20261213-061621, combat-keys-20261213-062616, speed115-20261213-063055,
  backup\counteranim-20261213-063900, ranged-extra-20261214-131830
                                          AC4Combat.ini / presets before each combat key change
  backup\20261213-210110-pre-hotswap      plugins + saves before the hot-swap plugin
  backup\20261214-000227-pre-rope         plugins + saves before the rope dart plugin
  backup\wrapup-20261214                  all plugin inis, presets, master presets, sync.ps1, combat_unit.cpp and
                                          README before the 2026-12-14 wrap-up sync
  backup-pre-kamzik-20261214-012147       state before Community Patches (dinput8.dll, version.dll, plugins, sync.ps1)
  backup-cp-v143-20261214-124543          the Community Patches build before it was rebuilt with v145
  game\plugins\AC4Main.asi.prev           the previous combined plugin

ADDED 2026-12-14/15 (inventory checked 2026-12-15 23:15)
  AC4Outfits.asi (log AC4Outfits.log) + Mods\DarkTemplarSlot: new outfit slot "Dark Templar Armor" from AC4 Outfit Studio
    (projects\assassins-creed\ac4outfit). Undo: delete the Mods folder; the plugin does nothing without AC4Outfit.txt files.
  Freedom Cry blunderbuss, DATA ONLY (no plugin): Mods\FcBlunderbuss, FcWheel, FcIcon, FcKit, FcSound, loaded by
    Community Patches' ModPackages. Built by projects\assassins-creed\ac4blunderbuss\cpmod\make_mods.py.
    Saves made before 2026-12-15 need the one-time pouch migration (done for the main save). Backup before it:
    backup\20261215-blunderbuss-pre-pouch.
  Map Studio maps are NOT installed here: the studio installs into the D:\AC4-MAP test copy only.

ADDED 2026-12-19: MAP EDITOR / MAP CREATOR (in the game itself)
  - game\AC4MapCreator.asi (the editor/creator; loaded like the other plugins), game\MapCreator\ (its tools, library and your
    maps, copied from D:\AC4-MAP with the maps as they were on 2026-12-19), game\Mods\MapCreatorMap, MapCreatorUI,
    MapQuestApp, MapBoatTest (the own map and its packs).
  - Open it from the pause menu (Map Editor / Map Creator). Live ground paint, footsteps and "Make ground: <material>" work
    without a save; Save + reload (RB + hold LS) restarts the game to install the map.
  - Checked 2026-12-19 in a test copy running beside this game's plugins (graphics, combat, weapons, healing, rope,
    outfits, hot-swap): the creator loaded and painted. Not launched in this folder itself.
  - Maps made here and in D:\AC4-MAP are separate copies from now on.
  - To remove: delete the files above. Nothing in this folder was overwritten.

ADDED 2026-12-22/23 (data only, no code)
- Mods\FcWheel (rebuilt): throwing knife item (the game pointed at one that did not exist), Edward's knife pouch 10,
  knives + blunderbuss shells on the Rechargeables inventory page; also carries the map editor's 3 bootstrap records.
- Mods\FcLoot: body loot drops pistol bullets again (Freedom Cry's list had replaced Black Flag's) plus 1-3 knives.
- Mods\FcStoresHavana / Kingston / Nassau / Sea / Inagua: blunderbuss shells and throwing knives in all 28 stores' ammo tab.
- plugins\AC4Weapons.ini [Tools]: infinite knives / rope darts off.
- Knives at 0 cannot be selected: that rule is in the game's code (knife only).
- Backups: backup\20261222-230618-pre-knives-loot, backup\20261223-005801-pre-stores. Remove a Mods folder to undo it.

ADDED 2026-12-23 ("compile ALL the mods in main")
- Mods\CombatPreset: combat preset "Author's Pick" (data). Its 3 startup-file records are also carried in FcWheel
  (both replace Game Bootstrap Settings). To change preset: put another preset's Mods\CombatPreset in, then rebuild
  FcWheel (FCBB_PRESET / make_mods.py), or the 3 records stay Author's Pick.
- Living Caribbean release-N26b (code): AC4LivingCaribbean.asi + .ini, LivingCaribbean\ (page.dat, chart-land.bin).
  Remove those three to take it out. Progress/logs in %LOCALAPPDATA%\LivingCaribbean.
- Left out: Combat Presets add-on (code; AC4Main.asi already has the combat code mod, both change counters/blocking),
  Living Caribbean N27a (never started), co-op (needs its own two-copy setup).
- Backup: backup\20261223-020943-pre-all

CHANGED 2026-12-23 ("remove the older mods like the older combat and bring in the new stuff")
- Old combat mod OFF: plugins\AC4Main.ini [Combat] Load=0 (new AC4Main.asi built from src\main with that switch; graphics
  unchanged; Combat page gone from Insert > AC4 Mods). Load=1 brings it back. AC4Combat.ini and presets kept.
- Combat Presets add-on in: CommunityPatches\modules\CombatAddon.dll + data\CombatAddon\Presets. Insert > Combat Presets
  add-on > pick a preset > "Use this preset". Pairs with Mods\CombatPreset (Author's Pick, data).
- Living Caribbean N27a (asi only differs from N26b; never started before). N26b asi kept in the backup.
- Backup: backup\20261223-022552-pre-new-combat (README inside says how to restore).


CHANGED 2026-12-26 ("merge it into main"): Living Caribbean N27a -> N29r (not tested in the game yet)
- Now CommunityPatches\modules\ZZ_LivingCaribbean.dll + LivingCaribbean\ (ini, chart-land.bin, page.dat) + Mods\LivingCaribbeanUI. No AC4LivingCaribbean.asi any more: with it there the module stays off.
- Backup and how to go back: backup\20261226-043447-pre-LC-N29r\GO-BACK.txt


CHANGED 2026-12-26 (20 captains, up to 15 ships, captured ships sail along): Living Caribbean N29r -> N29s
- Two files: CommunityPatches\modules\ZZ_LivingCaribbean.dll and LivingCaribbean\AC4LivingCaribbean.ini. The first start makes 20 of the 30 captains; the 30 stay in the progress folder as fleets-30.txt.
- Backup and how to go back: backup\20261226-100112-pre-LC-N29s\GO-BACK.txt

Startup intros (2026-12-28): the warning, NVIDIA, Abstergo and AC4 logo videos are moved out of game\videos to backup\20261228-pre-nointro. Copy its videos folder back into game to restore them.

ADDED 2026-12-28: wait in the pause menu (not tried in game yet). Mods\EditorMenuUI rebuilt with a "wait" entry (data), CommunityPatches\modules\ZZ_Wait.dll moves the clock (code). Rebuild with D:\AC4-WAIT\ui\build_wait_ui.py if the merged pause menu changes. Backup and how to undo: backup\20261228-050238-pre-wait
