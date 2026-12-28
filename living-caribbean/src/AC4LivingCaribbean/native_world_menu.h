// AC4LivingCaribbean N30 - opens the game's pause menu at an object and our page in it; see world_menu.h for the rules and native_world_menu.cpp for the calls.
#pragma once
#include <stddef.h>
void WMenu_Enable(bool on);
bool WMenu_Ready();                                      // the game's code is the known one, and fewer than two failures
bool WMenu_Busy();                                       // asked, open or closing
bool WMenu_Ask(int spot, int tab, int row);              // worker: false = use the small choice window
void WMenu_Free(bool calm);                              // worker, every loop: nothing of the game's own is going on
int  WMenu_Worker(bool fight);                           // worker, every loop: the spot whose choice window has to open now, -1 none
bool WMenu_Want();                                       // game tick: something to send
void WMenu_GameTick();
bool WMenu_Page(const wchar_t* name, wchar_t* out, size_t cap);   // menu thread: ALC_DIRECT, ALC_FROM; false = not ours
#ifdef ALC_TESTBUILD
bool WMenu_Test(const char* t);                          // "wmenu fail 1": the next answer is no, "wmenu again": the failures are forgotten
#endif
