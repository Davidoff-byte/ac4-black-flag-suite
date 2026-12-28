// N27b: the mod as a Community Patches module. The same file works two ways:
//   <game>\AC4LivingCaribbean.asi                              loaded by an ASI loader (ZZ_AC4Mods.dll), settings next to it, as before
//   <game>\CommunityPatches\modules\ZZ_LivingCaribbean.dll     loaded by Community Patches itself, settings in <game>\LivingCaribbean
// The core (source\Core\Modules.cpp) takes every .dll in modules in alphabetical order, LoadLibraryExW, then CP_GetModuleInfo + CP_ModuleLoad; ZZ_ keeps
// the place the loader had: last. Work starts in DllMain in both cases, so the timing is the same. Declarations below: API.h version 1, the parts used.
#include "common.h"
#include <initializer_list>
#include <stdio.h>
#include <string.h>

namespace {
struct CpInfo { uint32_t apiVersion; const char *name, *version, *description, *category; };
struct CpApi { uint32_t version, size; void(__cdecl* Log)(void* module, int level, const char* format, ...); };
const CpInfo kInfo = { 1, "LivingCaribbean", "0.29", "Captains with their own fleets, forts and ports to take and hold, contracts", "Other" };
bool IsDll(HMODULE self) { wchar_t p[MAX_PATH * 2]; const DWORD n = GetModuleFileNameW(self, p, _countof(p)); return n > 4 && n < _countof(p) && !_wcsicmp(p + n - 4, L".dll"); }
}

// N29f: two copies must never run together (both would hook the same places). An AC4LivingCaribbean.asi of an older version is loaded by ZZ_AC4Mods.dll before us,
// by another loader perhaps after us. So it is not only the loaded one that counts: while the file is there, this copy does nothing and says which file to delete.
const wchar_t* Module_OldCopy(HMODULE self, const wchar_t* exePath)   // "" = none, else the file's full path
{
    static wchar_t p[MAX_PATH * 2]; p[0] = 0; if (!IsDll(self)) return p;
    if (HMODULE m = GetModuleHandleW(L"AC4LivingCaribbean.asi")) { const DWORD n = GetModuleFileNameW(m, p, _countof(p)); if (!n || n >= _countof(p)) wcscpy_s(p, L"AC4LivingCaribbean.asi"); return p; }
    const wchar_t* s = wcsrchr(exePath, L'\\'); if (!s) return p;
    for (const wchar_t* d : { L"", L"plugins\\", L"scripts\\" }) {
        if (_snwprintf_s(p, _countof(p), _TRUNCATE, L"%.*s\\%sAC4LivingCaribbean.asi", (int)(s - exePath), exePath, d) > 0 && GetFileAttributesW(p) != INVALID_FILE_ATTRIBUTES) return p;
        p[0] = 0;
    }
    return p;
}
HMODULE g_self = nullptr;   // set in DllMain
static bool Old(HMODULE self) { wchar_t e[MAX_PATH * 2]; const DWORD n = GetModuleFileNameW(nullptr, e, _countof(e)); return n && n < _countof(e) && Module_OldCopy(self, e)[0]; }

bool Module_OldNow() { return Old(g_self); }

// where the settings are: next to an .asi, in <game>\LivingCaribbean for the module
bool Module_IniPath(HMODULE self, const wchar_t* exePath, wchar_t* out, size_t cap)
{
    if (!IsDll(self)) return false;
    Ini_ReleaseDefaults(true);
    const wchar_t* s = wcsrchr(exePath, L'\\'); if (!s) return false;
    return _snwprintf_s(out, cap, _TRUNCATE, L"%.*s\\LivingCaribbean\\AC4LivingCaribbean.ini", (int)(s - exePath), exePath) > 0;
}

extern "C" __declspec(dllexport) const void* __cdecl CP_GetModuleInfo() { return &kInfo; }
extern "C" __declspec(dllexport) bool __cdecl CP_ModuleLoad(void* module, const void* api)
{
    const CpApi* a = (const CpApi*)api;
    if (a && a->size >= sizeof(CpApi) && a->Log)
    {
        const bool old = Old((HMODULE)g_self);
        a->Log(module, old ? 1 : 0, old ? "Off: an older version is still installed. Close the game and delete AC4LivingCaribbean.asi from the game folder" : "Started as a Community Patches module");
    }
    return true;   // stays loaded: our threads and hooks live in this file
}
