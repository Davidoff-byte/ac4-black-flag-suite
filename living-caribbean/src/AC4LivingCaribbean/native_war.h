// AC4LivingCaribbean N29 - the war of attrition (war.h) joined to the fleets, the money, the objective line, the marker and the pages.
#pragma once
#include <stddef.h>
#include <stdint.h>
struct PageRow;
enum FightEnd { FE_KILLED = 0, FE_SPARED = 1, FE_JOINED = 2, FE_SUNK = 3, FE_LOST = 4, FE_ESCAPED = 5, FE_NOT_FOUGHT = 6 };   // the order of war::Result; NOT_FOUGHT: it never began, or the world was loaded anew
enum WarPower { WP_SPAIN = 0, WP_BRITAIN = 1, WP_PLAYER = 2, WP_PIRATES = 3 };                               // the order of war::Power
// worker thread
void War_Install(uint32_t seed);
void War_Tick();
void War_HoldLB();
void War_PadLB(bool on);   // PadLB=0: the four spots show no button that would do nothing
void War_OnFight(int end, bool asked, int cap);     // every fleet fight that ends; asked = the one the war asked for; cap = captain index or -1
void War_ShipTaken(int power, int rank);            // a navy captain's ship was beaten
const char* War_Objective();                        // "" = none
bool War_Mark(float* x, float* y, char* title, size_t cap);
bool War_TestCommand(const char* t);
void War_BuildPages();                              // war, places
void War_CapInfo(int cap, char* html, size_t n);    // appends the captain's own lines
int  War_PostRows(PageRow* r, int n, int cap, int captain);            // captains page: the open post list of an own captain, added after its row
bool War_PostsOpen(int captain);
bool War_PostAct(int row);                                          // a row of that list
void War_Order(int cap, bool on);                   // guard the next place, or leave the post
struct FightLook { int escorts, hull, allies, ally[4]; bool heavy, night, storm, guard, rich, siege; };   // how a fight looks: war.h Shape()
bool War_Look(int cap, bool warFight, FightLook* o);   // N29i: a captain's trait and known weakness, or the fight the war asked for; false = the war is off
bool War_On();
bool War_With(int cap);                             // N29s: this captain sails with the player
int  War_Room();                                    // places left for captains of the player, -1 = no war
void War_AllyLost(int cap);                         // the ship of the captain who sails with the player was sunk
int  War_SpyCost(int cap);                          // 0 = nothing to learn
void War_Spy(int cap);
int  War_RansomCost(int cap);                       // N29i: 0 = not held
void War_Ransom(int cap);
bool War_Target(int cap);                           // is this captain the target of the contract in progress
int War_CapRowId(int cap);                                         // the row id of a captain on the captains page, and back
int War_CapOfRow(int row);
void War_CapSaid(int cap, char* html, size_t n);           // the answer to the last order on the captains page
int  War_PlaceRows(PageRow* r, int cap, bool chart);
void War_PlaceAct(int place, char button);          // from the sea chart
int  War_Owner(int place);
void War_WorldMenus(bool on);   // N30 WorldMenus=1: objects in the world open our pages
void War_OwnForts(bool on);   // OwnForts=1
bool War_NearGuns(float x, float y);   // under the guns of a fort still hostile in the game
bool War_Truce(int power);                          // N29i: this side has a truce with the player: no surprise attacks
// any thread
int  War_Rows(PageRow* r, int cap);                 // the contracts at sea, for the contracts page
void War_PageAct(int tab, int row, char button);
bool War_Row(int row);                              // is this one of the rows above
const int kWarRow = 200000;

// native_fleet.cpp, worker thread
struct FleetNow { bool live, sea, foot, onDeck; float x, y, speed; int wanted, place; uint32_t playS; };
struct FleetOld { int side, strength, grudge, born; bool sworn, gone; };   // a captain as fleets.txt had it before the war
struct FleetCap { int power, level, grudge, post, born; bool ready, hurt; };
bool Fleet_Now(FleetNow* o);                                 // false = the sea code is not running
int  Fleet_Captains();
bool Fleet_Old(int i, FleetOld* o);
bool Fleet_Thin(const int* old, int n);                      // N29s: a save with more captains: old[new slot] = the slot in fleets.txt; false = not written, again at the next start
bool Fleet_ThinOwn();                                        // the same without a war.txt that says who stays
void Fleet_ShipOf(int cap, char* out, size_t n);             // the ship an own captain sails
bool Fleet_Set(int i, const FleetCap& c, char* name, size_t cap);   // the war's view of a captain; gives the name back; true = a new captain
int  Fleet_Spots(float (*o)[2], int cap);
bool Fleet_Reach(float x, float y);                          // has the game opened these waters to the player, as far as is known (open_waters.h)
bool Fleet_TakeTurnedBack();                                 // true once after the game's countdown began in waters it keeps closed
int Fleet_TakenAway();   // the fight that just ended: 0, or the game took the flagship away: 1 + the ships krys had sunk
bool Fleet_WarFight(int strength, int power, int cap, bool hunt, const float* at, const char* where);   // false = not possible now; true = War_OnFight(.., true, ..) follows. hunt: sail to the captain first; at: the spot the fight is for (null = anywhere), where: its name
bool Fleet_WarSquad(int strength, int power, int cap);       // N29i: hunters, wherever the player is: at most 3 ships, and not while 4 of the game's own are out
void Fleet_WarCancel();                                      // the fight asked for is not wanted any more (it has not begun)
bool Fleet_WarOn();                                          // that fight is on
void Fleet_JobWanted(int steps);                             // test only
bool Fleet_CanFight();                                       // false = this game refused the fleets
bool Fleet_CapReach(int cap);
void Fleet_ClearHunt();                                      // the player chose a contract: their own hunt ends
void Fleet_NewsClear();
void Fleet_News(const char* t);
int  Fleet_NewsAt(int i, const char** t);                    // returns how many
void Fleet_Totals(int* beaten, int* earned);
void Fleet_BuildPages();
void Html(char* out, size_t cap, const char* fmt, ...);
