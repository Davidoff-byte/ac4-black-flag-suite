# Can the map creator be a real in-game menu option? (2026-12-17)

VERDICT: FEASIBLE-IN-PRINCIPLE (static, AC4BFSP.exe + DataPC_patch.forge). Not yet proven live.

## Facts (each read, not assumed)
1. Menus are Scaleform movies. DataPC_patch.forge holds menuMaster, menuPausePastRoot, menuPausePastOptions,
   menuMainRoot, Animus_V3_UIKit, hudMaster ... (56 entries). Each is one record of class 0xAF43CA83 whose body at
   offset 17 is an uncompressed SWF with the signature "UEF" in place of "FWS" (version 8; then RECT, 24 fps,
   1 frame, FileAttributes tag 69 with flags 0x10 = no AS3 bit, so ActionScript 2). METHOD: forgelib read of
   menuMaster and menuPausePastRoot, header bytes decoded by hand.
2. The game runs Scaleform's AS2 getURL path: sub_AFF2B0 checks "Print:", "PrintAsBitmap:", "FSCommand:" and hands
   FSCommand to sub_AED1C0 (the movie's command handler). So a button added to a menu movie can call
   fscommand("ac4map_...") and native code can catch it by hooking sub_AED1C0. METHOD: IDA decompile, xrefs of the
   "FSCommand:" string (2 users: 0xAFF2B0, 0xB37AE0). Not yet read: sub_AED1C0 and the game's handler it reaches.
3. The game's own UI kit (Animus_V3_UIKit, 490 KB) is a movie too, so new panels can reuse its exact components.
4. Spawning objects live in a running game is proven on the object-spawn track (D:\AC4-SPAWN, 8/8 PASS).
5. We already ship native plug-ins (.asi) that load with the game (outfits, blunderbuss).

## What a real in-game editor needs
- A tool to edit the menu movies: JPEXS FFDec (open source, needs Java; JDK 21 is installed). Not on this PC.
- Pause menu: one new entry "Map creator" (edit menuPausePastRoot), its command caught by an .asi.
- Editor panels drawn with the game's UI kit; a free camera; place/move/delete with live spawning; save through
  the same Rust code the app uses (built as a DLL inside the .asi).

## UNPROVEN, test first (gate)
G1. A renamed FWS movie loads back as UEF unchanged (byte round trip) and the game shows it.
G2. A new pause-menu entry appears and its fscommand reaches our hook.

## Gate results (2026-12-17, test copy D:\AC4-MAP\game, VERIFIED-LIVE)
- Tooling: FFDec 26.6.0 (D:\Work\tools\ffdec). Export: `ffdec-cli -export script out menuPausePastRoot.swf` (137 AS2
  scripts). Edit: `-importScript in.swf out.swf <dir with scripts/__Packages/...>` (`-replace` refused the class name).
- Pause menu code: ac3.src.menu.pause.past.root.MenuPausePastRoot.buildUI builds the list with MenuBuilder
  (createLoadPageItem(name, page, order) / createSenderItem(name, id, order) -> SendCmd -> Scimitar.send ->
  fscommand2("Send", id)). Native -> AS goes through _global.ExtendedEvents.Call listeners (Scimitar.addListener).
- Packing: tools/packui.py swaps FWS->UEF, fixes the u32 length at body+13, keeps the record tail, writes
  Mods/MapCreatorUI/DataPC_MapCreatorUI.forge (entry 0x142652938) for Community Patches ModPackages.
- G1 PASS: the game loads the rebuilt movie (CP log "Loading file: 0x142652938"); the pause menu shows "map creator"
  between options and quit, selectable, same look (evidence D:\AC4-MAP\evidence\ui_pause2.png, ui_pause3.png).
- Native command path: every page command reaches sub_803E50 (hook log: Loaded, IntroComplete,
  REGISTER_3D_MOVIECLIP, ExecuteMenuCommand, ...).
- G2 PASS: pressing the entry logs `menu command ac4map_open` / `map creator: ac4map_open` in
  plugins\AC4MapCreator.log (ac4map/asi/ac4mapcreator.cpp, detour at 0x803E50, prologue 55 8B EC 83 EC 7C).
