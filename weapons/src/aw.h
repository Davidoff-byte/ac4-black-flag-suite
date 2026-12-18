#pragma once
#include <stdint.h>

extern char g_dir[], g_ini[], g_log[];
void Log(const char* fmt, ...);
int IniI(const char* s, const char* k, int d);
float IniF(const char* s, const char* k, float d);
uint64_t IniU64(const char* s, const char* k, uint64_t d);

namespace aw {
enum class Op { Status, Machete, Tomahawk, Bow, Sword, Select, Add, Remove, PlayAlias, Equip, Ess, Style, StyleToggle };
void Init();
bool BootInit();
long SinceContinue();
void PadInit();
void FrameCmd(const char* name);
void PadCmd(const char* verb, const char* rest);
bool PlayerSeen();             // set by the game-thread pump once a player entity exists
bool InstallHooks();                 // game-thread pump + alias logger; false while the bytes are not the original ones yet
void Request(Op op, uint64_t arg = 0, int n = 1);
}
