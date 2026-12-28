// AC4LivingCaribbean N29i - things that can be seen in the world: objects, fire, markers, prompts, weather, time, a ship's side.
// Everything here runs on the game tick (Fx_GameTick). No hook of its own; nothing is written to the save.
#pragma once
#include <stdint.h>
enum { SKY_NIGHT = 1, SKY_STORM = 2 };
const uint64_t kSideSpain = 0x67D803722ull, kSideBritain = 0x13F4FA94Bull, kSidePlayer = 0x1E09FCEEBull;   // the game's own faction objects, read in game (N29-PR1)
#ifdef ALC_HOST_TEST
inline bool Fx_SetSide(uint32_t, uint32_t) { return false; }
inline void Fx_Sky(int) {}
inline void Fx_Hideout(bool, int, int) {}
inline void Fx_Friend(int, uint32_t) {}
inline bool Fx_Attack(uint32_t, uint32_t) { return true; }
inline void Fx_OwnForts(uint32_t) {}
inline void Fx_World(uint32_t, int, bool) {}
inline uint32_t Fx_TargetOf(uint32_t) { return 0; }
bool Fx_Here(uint64_t* world, float* pos);   // the simulator says where
uint64_t Fx_SideId(uint32_t ship);           // the simulator says which side
#else
uint64_t Fx_SideId(uint32_t ship);                 // any thread, reads only; 0 = not readable (yet)
bool Fx_SetSide(uint32_t ship, uint32_t like);     // game tick: this ship takes the side of the other one
bool Fx_Here(uint64_t* world, float* pos);         // any thread: which world, and where the player stands; false = nothing read in the last second
bool Fx_Attack(uint32_t ship, uint32_t target);    // game tick: the ship sails to the target and fights it
uint32_t Fx_TargetOf(uint32_t ship);               // game tick: the ship it has chosen, 0 = none
void Fx_Friend(int slot, uint32_t ent);            // game tick: the game's own blue marker on this ship (slot 0..3), 0 = off; seen in game N29-PR1
void Fx_Hideout(bool on, int lit, int props);   // any thread. Great Inagua: prompts at the four spots (lit = the one within reach, -1 none), props = paid works, bit work * 2 + level - 1
void Fx_World(uint32_t mask, int lit, bool things);   // N30, any thread: prompts on the objects of world_spots.h (bit i), lit = the one within reach, things = the tables of Great Inagua are laid
void Fx_OwnForts(uint32_t mask); // any thread, once a second: bit i = kPlace[i] is a fort the war gives to the player and the game still holds against them; its towers rest
void Fx_Sky(int sky);        // any thread. A fight at night or in a storm; 0 = as it was before. Time and weather go back when it is over
#endif
void Fx_Enable(bool on);
bool Fx_Want();
void Fx_GameTick(uint32_t player);
#ifdef ALC_TESTBUILD
bool Fx_Test(const char* t);
#endif
