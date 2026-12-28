// N26: the pause page's forge is made here, from the player's own game files and <game>\LivingCaribbean\page.dat (page_builder_v2), so a release is only
// files to copy. Writes only Mods\LivingCaribbeanUI\DataPC_LivingCaribbeanUI.forge. No page.dat: nothing is done (an older install brings its own forge).
#include "common.h"
#include "page_builder_v2.h"
#include <string>

static int g_state = -1;   // PageResult, -1 = no page.dat
static std::string g_err; static std::wstring g_forge; static DWORD g_ms = 0;

void PageFile_Ensure()   // on our own thread, right after the game's exe was recognised
{
    std::wstring dir = g_exePathW; dir.resize(dir.find_last_of(L'\\'));
    const std::wstring dat = dir + L"\\LivingCaribbean\\page.dat"; if (GetFileAttributesW(dat.c_str()) == INVALID_FILE_ATTRIBUTES) return;
    const DWORD t0 = GetTickCount();
    CreateDirectoryW((dir + L"\\Mods").c_str(), nullptr); CreateDirectoryW((dir + L"\\Mods\\LivingCaribbeanUI").c_str(), nullptr);
    g_forge = dir + L"\\Mods\\LivingCaribbeanUI\\DataPC_LivingCaribbeanUI.forge";
    g_state = Page_Ensure(dir, dat, g_forge, g_err); g_ms = GetTickCount() - t0;
}
// "" = nothing to tell the player. ask = the game has had time to open its mod files (about a minute).
const char* PageFile_Notice(bool ask)
{
    static char t[320]; static bool told = false; if (told || g_state < 0) return "";
    if (g_state == PAGE_FAILED) { told = true; _snprintf_s(t, sizeof(t), _TRUNCATE, "Living Caribbean has no page in the pause menu: %s", g_err.c_str()); return t; }
    if (g_state != PAGE_BUILT || !ask) return "";
    told = true;   // made on this start: does the game have it open? (sharing refused = yes)
    HANDLE h = CreateFileW(g_forge.c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr); const bool inUse = h == INVALID_HANDLE_VALUE && GetLastError() == ERROR_SHARING_VIOLATION; if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
    Log_Plain("[Page] made on this start, in use by the game: %d", inUse ? 1 : 0);
    return inUse ? "" : "Living Caribbean is set up. Restart the game once to see its page in the pause menu";
}
void PageFile_Log() { Log_Plain("[Page] state=%d (0 ready, 1 made now, 2 failed, -1 no page.dat) ms=%u error=%s", g_state, g_ms, g_err.empty() ? "none" : g_err.c_str()); }
