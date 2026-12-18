# AC4Main glue sources (D:\AC4-MAIN\src\main)

`D:\AC4-MAIN` is not a git repo; `tools\sync.ps1` (Sync Mods) builds AC4Main.asi from bf-gfx + bf-combat (this repo)
and these four glue files in `D:\AC4-MAIN\src\main`. This folder keeps the version that goes with the Community
Patches menu (2026-12-14): `main.cpp` exports the Graphics and Combat pages (`AC4Mods_PanelCount/Title/DrawPanel`,
see `../loader/ac4mods_host.h`), `combat_unit.cpp` draws the combat panel as a child in the Community Patches window
when ZZ_AC4Mods.dll is loaded and never opens it with F3 then.

Install: copy these files over `D:\AC4-MAIN\src\main\` (game closed), then run `Sync Mods.bat`.
