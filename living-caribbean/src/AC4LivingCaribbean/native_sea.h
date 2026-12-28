// AC4LivingCaribbean N20 - ships shown at sea: watch list, hull readings, name tags, the hunted captain's marker.
#pragma once
#include <stdint.h>

struct SeaWatch { uint32_t ent; int cls; int lead; unsigned color; char title[64]; char sub[48]; };
const int kSeaWatchMax = 18;

int  Sea_Install(bool overlayOk, int tags, char* how, size_t cap);   // 1 = own detour, 2 = chained, 0 = tags off, <0 refused
void Sea_SetWatches(const SeaWatch* w, int n);                       // worker: who is tagged now (fleet ships and navy captains)
bool Sea_Hull(uint32_t ent, float* hull, float* mx);                 // last reading for a watched ship; false = none yet
void Sea_SetMarker(bool on, float x, float y, const char* title, const char* sub);
void Sea_NoteTick();                                                 // game tick, every player update
bool Sea_Want();                                                     // game tick: hull readings due (every 150 ms)
void Sea_GameTick();
bool Sea_Playing();                                                  // the player update ran within the last 400 ms (not paused, not loading)
void Sea_LoadMask();                                                 // LivingCaribbean\state\..\chart-land.bin, optional
bool Sea_Land(float x, float y);                                      // by the chart's land mask; false = sea, or no mask
LONG Sea_CamFrames();
LONG Sea_TagFrames();
