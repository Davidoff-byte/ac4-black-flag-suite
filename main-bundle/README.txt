AC4-MAIN - Black Flag with the graphics mod + combat mod (one plugin, AC4Main.asi), plus the hot-swap, rope dart and
weapons plugins, running beside Kamzik123's Community Patches.            (README updated 2026-12-14)

START
  Launch AC4 Main.bat   (starts game\AC4BFSP.exe directly, not through Steam)
  Saves: game\save3dmgames (this copy only; seeded from the AC4-GFX copy on 2026-12-13).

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
