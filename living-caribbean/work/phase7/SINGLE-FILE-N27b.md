# N27b: one code file, no ZZ_AC4Mods.dll

Separate build, not in krys's start file, not started in the game.
Copy into the game folder next to Community Patches: `CommunityPatches\modules\ZZ_LivingCaribbean.dll` and `LivingCaribbean\` (settings, page.dat, chart-land.bin).

How the released Community Patches loads it:
- `dinput8.dll` starts `CommunityPatches.dll` before the game's own start code; that takes every `.dll` in `CommunityPatches\modules`, in alphabetical order.
- A module needs two exports: `CP_GetModuleInfo` and `CP_ModuleLoad`. Read in the source (Core\Modules.cpp); the released file (4866f5a6) holds both names, the API check and the "is not a Community Patches module" text.
- `ZZ_` keeps the mod last, the place it has today, so the order of hooks is the same. The mod starts in DllMain in both cases.
- `[Modules] ZZ_LivingCaribbean=0` in `CommunityPatches.ini` turns it off.

The same file still works as `AC4LivingCaribbean.asi` with its settings next to it. If both are installed, the module stays idle and writes a warning in CommunityPatches.log.
ZZ_AC4Mods.dll is still needed by a player's OTHER .asi mods; it is only this mod that does not need it.

Tested without the game (module_test.cpp): 6 of 6 checks alone, 8 of 8 next to the .asi.
Not proven: a start in the real game. PASS = CommunityPatches.log has "Loaded LivingCaribbean 0.27" and the page is in the pause menu.
