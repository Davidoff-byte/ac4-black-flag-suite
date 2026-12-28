#pragma once
// file stem for ini/log/cmd/tsv: AC4BBLab (lab) or AC4Blunderbuss (release build, build_release.cmd)
#ifndef BB_NAME
#define BB_NAME "AC4BBLab"
#endif
#include <stdint.h>

extern char g_dir[], g_ini[], g_log[];
void Log(const char* fmt, ...);
int IniI(const char* s, const char* k, int d);
float IniF(const char* s, const char* k, float d);
uint64_t IniU64(const char* s, const char* k, uint64_t d);

namespace aw {
enum class Op { Status, Machete, Tomahawk, Bow, Sword, Select, Add, Remove, PlayAlias, Equip, Ess, Style, StyleToggle, FcHolders, FcAddon, FcGive, FcStatus, FcInv, FcCont, FcSlot, FcMode, FcDraw, FcVis, FcHide, FcSwap, FcFlag, FcPeek, FcShot, FcAsBB, FcDump, FcBone, FcKit, FcIcon, FcWheel, FcMat };
struct Held { uint64_t id = 0; uint32_t hc = 0; bool asked = false; };
bool OwnsItem(uint64_t id); uint64_t EquippedItemOfType(uint32_t h, int type); uint64_t ItemIdOfEnt(uint32_t e);
uint32_t KitHc(uint64_t id); bool KitLoad(uint64_t id); uint32_t KitObj(uint32_t hc);
void FcRun(int op, uint64_t arg, int n);
void FcTick();
void FcPreWorld();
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
namespace aw { extern uint32_t g_flagAnd, g_flagOr; extern int g_flagOff; }
namespace aw { void ReadTriggers(int& lt, int& rt); }
