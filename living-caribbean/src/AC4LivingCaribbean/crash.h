// Crash report, own-fault containment and code patching helpers (N26).
#pragma once
#include <windows.h>
#include <stdint.h>

// Writes <LogDir>\..\crash\crash-<date>-<time>.txt and .dmp when the game dies of an unhandled fault, then hands on to the
// handler that was there before (Community Patches). Nothing is ever sent.
void Crash_Install(HMODULE self);
void Crash_Reassert();                          // again after the game's start, should something have replaced the filter
void Crash_NoteLine(const char* event, const char* text, size_t n);   // the last journal lines, for the report

// __except filter: a fault whose instruction lies in our own module is ours: handled (and counted); anything else goes on.
int Own_Fault(EXCEPTION_POINTERS* ep, const char* where);
LONG Own_FaultCount();
// Freeze watchdog: if frames() stops moving for `ms` while the game is the window in front (or anyWindow), one report freeze-*.txt with every
// thread's place and stack is written, at most three in a session. It only looks: nothing is changed, and the game is not ended.
void Freeze_Watch(LONG (*frames)(), DWORD ms, bool anyWindow);
// N29r: which of our hooks ran last, on which thread; written by the hooks, read by the reports only
enum { HK_TICK = 0, HK_CAMERA, HK_MENU, HK_TEXT, HK_CHOICE, HK_OUTCOME, HK_PAD, HK_N };
struct HookSeen { volatile LONG n; volatile DWORD at, tid; };
extern HookSeen g_hookSeen[HK_N];
inline void Hook_Seen(int k) { g_hookSeen[k].at = GetTickCount(); g_hookSeen[k].tid = GetCurrentThreadId(); InterlockedIncrement(&g_hookSeen[k].n); }
bool Freeze_Next(char* fields, size_t cap);     // worker: one journal line per freeze seen or ended
void Blank_User(char* t, size_t n);             // the Windows user name in a path becomes ***
bool Own_NextFault(char* fields, size_t cap);   // worker: one journal line per contained fault (first of each place)

// Checks the bytes at va, then puts a jump there without a moment in which another thread could run half of it.
// *resume (if wanted) gets a trampoline: the stolen bytes, then a jump back. 1 = done, -1 unreadable, -2 no memory,
// -3 protection, -4 other bytes there (another mod's hook, or another exe): left alone.
bool Patch_Bytes(uintptr_t va, const uint8_t* b, int n, int len);
int Patch_Jump(uintptr_t va, const uint8_t* expect, int len, const void* target, void** resume, char* how, size_t cap);
