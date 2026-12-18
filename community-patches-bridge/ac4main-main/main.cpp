// AC4Main.asi - AC4Gfx + AC4Combat in one plugin, one Present hook, one WndProc subclass, one ImGui context.
// Both mods' sources are compiled unchanged (copied from the bf-gfx / bf-combat workstreams by Sync Mods);
// their DllMain functions are renamed by the wrapper units and called from here, graphics first
// (its IAT hooks must be in place before the game creates its D3D11 device).
#include <windows.h>
#include <string.h>
#include "ac4mods_host.h"
BOOL WINAPI AC4Gfx_DllMain(HINSTANCE, DWORD, LPVOID);
BOOL WINAPI AC4Combat_DllMain(HINSTANCE, DWORD, LPVOID);
BOOL WINAPI DllMain(HINSTANCE h, DWORD r, LPVOID p) {
    if (r == DLL_PROCESS_ATTACH) {
        AC4Gfx_DllMain(h, r, p);
        AC4Combat_DllMain(h, r, p);
    }
    return TRUE;
}

// Community Patches window (Insert > AC4 Mods): ZZ_AC4Mods.dll lists these panels and calls DrawPanel with its ImGui
// context (ac4mods_host.h). Graphics = bf-gfx overlay.cpp Panel(), Combat = combat_unit.cpp MainCombat_Panel().
bool Gfx_HostPanel(const AC4ModsUi* ui);
bool MainCombat_HostPanel(const AC4ModsUi* ui);
extern "C" __declspec(dllexport) int __cdecl AC4Mods_PanelCount(void) { return 2; }
extern "C" __declspec(dllexport) const char* __cdecl AC4Mods_PanelTitle(int i) { return i == 0 ? "Graphics" : i == 1 ? "Combat" : nullptr; }
extern "C" __declspec(dllexport) bool __cdecl AC4Mods_DrawPanel(int i, const AC4ModsUi* ui) {
    return i == 0 ? Gfx_HostPanel(ui) : i == 1 ? MainCombat_HostPanel(ui) : false;
}
