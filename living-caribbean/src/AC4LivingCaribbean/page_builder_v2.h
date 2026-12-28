// Builds Mods\LivingCaribbeanUI\DataPC_LivingCaribbeanUI.forge from the player's own game files, so the release needs no
// installer and ships no game data. C++11, no dependencies. Which
// records are changed, and how, comes from page.dat.
#pragma once
#include <string>

#ifdef _WIN32
typedef std::wstring PagePath;
#else
typedef std::string PagePath;   // host tests
#endif

enum PageResult { PAGE_READY = 0, PAGE_BUILT = 1, PAGE_FAILED = 2 };

// PAGE_READY: outForge is already the right file. PAGE_BUILT: it was written now. PAGE_FAILED: error says why, and an old or
// wrong outForge is deleted, so the game can't load it (it is left alone only if page.dat itself can't be read).
// The folder of outForge must exist. The game's archives are opened for reading only.
// Call it before Community Patches' ModPackages opens the mod forges, and not from DllMain.
PageResult Page_Ensure(const PagePath& gameDir, const PagePath& pageDat, const PagePath& outForge, std::string& error);
