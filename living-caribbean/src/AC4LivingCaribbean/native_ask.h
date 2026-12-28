// AC4LivingCaribbean N28 - a question in the game's own choice window: our title, text and 2 to 4 answers. And what the game is doing now.
#pragma once
#include <stddef.h>
#include <stdint.h>

struct AskText { char title[64], text[480]; int n; char name[4][64]; };   // UTF-8, plain (no html)
bool Ask_Post(const AskText& a);            // worker: false = one is waiting already, or the window is not available
int  Ask_Take();                            // worker: -1 nothing yet, 0..3 the answer (once), -2 it could not be shown (once)
bool Ask_Busy();                            // one is waiting or open
bool Ask_Ready();                           // the game's code is the known one and the window never failed
// engine side
bool Ask_Want();
void Ask_GameTick();                        // game tick: opens it when it is safe
bool Ask_Page(wchar_t* out, size_t cap);    // the page asks ALC_ASK when a choice window opens; empty = the window is the game's own
void Ask_Picked(int n);                     // the page's "alc_pick_<n>"
bool Ask_Test(const char* t);               // TestCommands=1: "ask <kind>"

struct GameNow {
    int busy;           // 0 = free play; else why nothing of ours may open (Game_BusyText)
    bool helm; int where;                   // where: 0 boat, 1 water, 2 ground, 4 row boat; -1 not read
    float hour; int weather; bool storm;    // hour < 0 and weather < 0: not read
    float hull;         // the Jackdaw's hull, 0..1; < 0 not read
    bool boarding;      // a boarding is on, whatever busy says (a fight comes first there)
    bool fire;          // busy only because someone fires at the Jackdaw, krys at the helm (a fort, passing ships)
};
void Game_Read(uint32_t world);             // game tick, 4 times a second
bool Game_Now(GameNow* g);                  // any thread: false = nothing read in the last second (paused, loading)
const char* Game_BusyText(int why);
