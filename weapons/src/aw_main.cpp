// AC4Weapons.asi - restore Aveline's machete (and, on top of it, the tomahawk / bow work) for Edward in AC4BFSP.exe 1.08.
// Standalone (no co-op dependency). Ini: plugins\AC4Weapons.ini. Log: plugins\AC4Weapons.log.
// Every address is a VA in AC4BFSP.exe 1.08 (imagebase 0x400000, no ASLR). Evidence: D:\AC4-WEAPONS\WEAPONS-BUILD-2026-12-13.md.
//
// Static facts this file relies on (IDA on D:\AC4-WEAPONS\ida\AC4BFSP.exe.i64, 2026-12-13):
//   0x0070E810 thiscall(World* 0x54D4D0()) local player entity (0x550D80 returns the World in its first branch)
//   0x013905A0 cdecl(Entity*) -> Human*     AIEntityHelper::GetHuman: (sub_7026E0(..)->vt[18](0)) - 0x10C
//   Human+0x10C  interface; vt+0x170 thiscall(iface, int slot) -> HandleContainer** of the weapon entity in that inventory
//                slot (sub_1CE2010 reads slots 9 / 2 / 1 this way; sub_16E9460 reads slot 1 then selects its type).
//   0x016A1000 thiscall(Human*, int WeaponType, bool force), retn 8: maps the type with GetSelectedWeaponFromWeaponType
//                (0x01310B30: 9 Machete -> 10, 7/8 DualWield -> 9, 13 -> 6 ...) and runs the statechart methods
//                SetSelectedWeapon (0x13AAE80), StorePreviousSelectedWeapon (0x13AB260), and 0x13AAAF0. The game's own
//                callers: the weapon pickup (sub_1D44B40 path), sub_16E9460 (slot-1 weapon), player states 0x1D447A0 ...
//   0x016A11F0 thiscall(Human*) -> AssassinSelectedWeapon (0 Unarmed .. 9 DualWield, 10 Machete, 11 SwivelGun; PS3 DWARF
//                enum, PC switch 0x01310B30 agrees).
//   0x017F11E0 cdecl(HC** item, HC** owner, n, 1, 0, 1) inventory add; 0x017F1440 remove (hotswap RE-NOTES).
//   0x0065DCB0 thiscall(ActionComponent*, alias, ...) retn 18h: play-by-alias (AC4Anims) - hooked read-only for the log.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#include "aw.h"

// ---------------------------------------------------------------- paths, log, ini
char g_dir[MAX_PATH], g_ini[MAX_PATH], g_log[MAX_PATH];
static CRITICAL_SECTION g_logCs;
static DWORD g_t0;

void Log(const char* fmt, ...) {
    char b[1200];
    DWORD ms = GetTickCount() - g_t0;
    int n = _snprintf_s(b, _TRUNCATE, "%6u.%03u ", ms / 1000, ms % 1000);
    va_list a; va_start(a, fmt); _vsnprintf_s(b + n, sizeof b - n, _TRUNCATE, fmt, a); va_end(a);
    EnterCriticalSection(&g_logCs);
    FILE* f = nullptr;
    if (fopen_s(&f, g_log, "a") == 0 && f) { fputs(b, f); fputc('\n', f); fclose(f); }
    LeaveCriticalSection(&g_logCs);
}
int IniI(const char* s, const char* k, int d) {
    char b[64], dd[32]; sprintf_s(dd, "%d", d);
    GetPrivateProfileStringA(s, k, dd, b, sizeof b, g_ini);
    return (int)strtol(b, 0, 0);
}
float IniF(const char* s, const char* k, float d) {
    char b[64], dd[32]; sprintf_s(dd, "%g", d);
    GetPrivateProfileStringA(s, k, dd, b, sizeof b, g_ini);
    return (float)atof(b);
}
uint64_t IniU64(const char* s, const char* k, uint64_t d) {
    char b[64], dd[32]; sprintf_s(dd, "0x%llX", (unsigned long long)d);
    GetPrivateProfileStringA(s, k, dd, b, sizeof b, g_ini);
    return _strtoui64(b, 0, 0);
}

// ---------------------------------------------------------------- key + command thread
static bool GameFocused() {
    HWND f = GetForegroundWindow(); DWORD pid = 0;
    if (f) GetWindowThreadProcessId(f, &pid);
    return pid == GetCurrentProcessId();
}
// a plain key only: Ctrl+F1..F12 belong to the graphics mod in the AC4-MAIN copy, so a held Ctrl/Alt/Shift never fires ours
static bool Pressed(int vk, bool* was) {
    const bool mod = (GetAsyncKeyState(VK_CONTROL) | GetAsyncKeyState(VK_MENU) | GetAsyncKeyState(VK_SHIFT)) & 0x8000;
    bool down = vk && !mod && (GetAsyncKeyState(vk) & 0x8000);
    bool edge = down && !*was; *was = down; return edge;
}

// Test bridge: plugins\AC4Weapons.cmd, one command per line, read + deleted every 250 ms (CmdFile=1 in the ini).
//   status | machete | tomahawk | bow | sword | select <WeaponType> | add <objid hex> [n] | remove <objid hex> [n]
//   alias <hex> (play an alias on the player) | mark <text>
static void RunCmd(char* line) {
    line[strcspn(line, "\r\n")] = 0;
    if (!*line) return;
    char verb[32] = {}; sscanf_s(line, "%31s", verb, (unsigned)sizeof verb);
    const char* rest = line + strlen(verb); while (*rest == ' ') ++rest;
    Log("[cmd] %s", line);
    if (!_stricmp(verb, "status")) aw::Request(aw::Op::Status);
    else if (!_stricmp(verb, "machete")) aw::Request(aw::Op::Machete);
    else if (!_stricmp(verb, "tomahawk")) aw::Request(aw::Op::Tomahawk);
    else if (!_stricmp(verb, "bow")) aw::Request(aw::Op::Bow);
    else if (!_stricmp(verb, "sword")) aw::Request(aw::Op::Sword);
    else if (!_stricmp(verb, "ess")) aw::Request(aw::Op::Ess);
    else if (!_stricmp(verb, "style")) aw::Request(aw::Op::Style, strtoull(rest, 0, 0));
    else if (!_stricmp(verb, "onesword")) aw::Request(aw::Op::StyleToggle, 1);
    else if (!_stricmp(verb, "equip")) aw::Request(aw::Op::Equip, strtoull(rest, 0, 0));
    else if (!_stricmp(verb, "select")) aw::Request(aw::Op::Select, strtoull(rest, 0, 0));
    else if (!_stricmp(verb, "add") || !_stricmp(verb, "remove")) {
        char* e = nullptr; uint64_t id = _strtoui64(rest, &e, 16); int n = (e && *e) ? atoi(e) : 1; if (n <= 0) n = 1;
        aw::Request(!_stricmp(verb, "add") ? aw::Op::Add : aw::Op::Remove, id, n);
    } else if (!_stricmp(verb, "alias")) aw::Request(aw::Op::PlayAlias, strtoull(rest, 0, 16));
    else if (!_stricmp(verb, "pad") || !_stricmp(verb, "hold") || !_stricmp(verb, "stick") || !_stricmp(verb, "rt") || !_stricmp(verb, "lt")) aw::PadCmd(verb, rest);
    else if (!_stricmp(verb, "frame")) aw::FrameCmd(rest);
    else if (!_stricmp(verb, "sleep")) Sleep((DWORD)atoi(rest));
    else if (!_stricmp(verb, "mark")) Log("==== MARK %s ====", rest);
    else Log("[cmd] unknown verb '%s'", verb);
}

static DWORD WINAPI KeyThread(LPVOID) {
    const int kMach = IniI("Keys", "Machete", 'K'), kTom = IniI("Keys", "Tomahawk", 0), kBow = IniI("Keys", "Bow", 0);
    const int kSword = IniI("Keys", "Sword", 'L'), kStat = IniI("Keys", "Status", 'P'), kOne = IniI("Keys", "OneSword", 0);
    const bool cmdFile = IniI("General", "CmdFile", 0) != 0;
    char cmdPath[MAX_PATH]; sprintf_s(cmdPath, "%sAC4Weapons.cmd", g_dir);
    Log("keys: machete=%02X onesword=%02X sword=%02X tomahawk=%02X bow=%02X status=%02X cmdfile=%d", kMach, kOne, kSword, kTom, kBow, kStat, cmdFile);
    bool w[8] = {};
    DWORD lastCmd = 0;
    for (;;) {
        Sleep(20);
        if (GameFocused()) {
            if (Pressed(kMach, &w[0])) aw::Request(aw::Op::Machete);
            if (Pressed(kTom, &w[1])) aw::Request(aw::Op::Tomahawk);
            if (Pressed(kBow, &w[2])) aw::Request(aw::Op::Bow);
            if (Pressed(kSword, &w[3])) aw::Request(aw::Op::Sword);
            if (Pressed(kStat, &w[4])) aw::Request(aw::Op::Status);
            if (Pressed(kOne, &w[5])) aw::Request(aw::Op::StyleToggle, 1);
        }
        DWORD now = GetTickCount();
        if (cmdFile && now - lastCmd > 250) {
            lastCmd = now;
            FILE* f = nullptr;
            if (fopen_s(&f, cmdPath, "r") == 0 && f) {
                static char lines[64][256]; int k = 0;
                while (k < 64 && fgets(lines[k], sizeof lines[k], f)) ++k;
                fclose(f);
                DeleteFileA(cmdPath);
                for (int i = 0; i < k; ++i) RunCmd(lines[i]);
            }
        }
    }
}

static DWORD WINAPI Boot(LPVOID) {
    aw::Init();
    aw::PadInit();
    // the pump site, the alias function and the boot hooks are patched only once their bytes are the original ones
    bool hooks = false, boot = false;
    for (int i = 0; i < 600 && !(hooks && boot); ++i) {
        if (!boot) boot = aw::BootInit();
        if (!hooks) hooks = aw::InstallHooks();
        if (!(hooks && boot)) Sleep(100);
    }
    if (!boot) Log("boot: AutoContinue hooks not placed (bytes differ)");
    CreateThread(nullptr, 0, KeyThread, nullptr, 0, nullptr);
    return 0;
}

BOOL APIENTRY DllMain(HMODULE m, DWORD reason, LPVOID) {
    if (reason != DLL_PROCESS_ATTACH) return TRUE;
    DisableThreadLibraryCalls(m);
    g_t0 = GetTickCount();
    GetModuleFileNameA(m, g_dir, MAX_PATH);
    if (char* s = strrchr(g_dir, '\\')) s[1] = 0;
    sprintf_s(g_ini, "%sAC4Weapons.ini", g_dir);
    sprintf_s(g_log, "%sAC4Weapons.log", g_dir);
    InitializeCriticalSection(&g_logCs);
    { FILE* f = nullptr; if (fopen_s(&f, g_log, "w") == 0 && f) { fputs("AC4Weapons loaded\n", f); fclose(f); } }
    char exe[MAX_PATH]; GetModuleFileNameA(nullptr, exe, MAX_PATH);
    const char* base = strrchr(exe, '\\'); base = base ? base + 1 : exe;
    if (_stricmp(base, "AC4BFSP.exe") != 0) { Log("not AC4BFSP.exe - off"); return TRUE; }
    if (!IniI("General", "Enabled", 1)) { Log("disabled in ini"); return TRUE; }
    CreateThread(nullptr, 0, Boot, nullptr, 0, nullptr);
    return TRUE;
}
