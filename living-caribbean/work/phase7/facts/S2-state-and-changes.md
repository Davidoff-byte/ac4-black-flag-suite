# S2 - game state to read, and changes through the game's own functions

Binary: AC4BFSP.exe, base 0x400000. Static read only; nothing here was run by this task.
Tags: **LIVE** = seen working in an earlier run (evidence named). **STATIC** = code read, not run. **UNKNOWN** = not found or not proven.
Handle cell: pointer `c`; object = `(int(c[2])>>31) & c[0]`; the shared empty cell is `0x04DD5F8C`.
All reads and calls: game main thread, on the Human update tick (that tick does not run while paused or loading).

## 0. Objects

| object | how | null when | tag |
|---|---|---|---|
| World W | `0x0054D4D0()` cdecl | loading | LIVE (mod source) |
| player entity | `0x0070E810(W)` thiscall | no player | LIVE (mod source) |
| NavalManager NM | `[W+0x8F4]` | | STATIC (reflected class), offsets below |
| ConflictLoopManager CLM (land) | `[W+0x8E0]` | | STATIC |
| TimeOfDayManager | `[W+0x8F0]`, vtable 0x01E3F878 | | LIVE (co-op WorldTime) |
| WorldAmbianceManager WAM | `[W+0x91C]`, check `[WAM+0xB4]==0x027485B8` | | LIVE (co-op WorldWeather) |
| InteriorManager | `[W+0x900]` | | STATIC |
| MissionManager MM | `[0x02AC1E8C]` | | LIVE for ids (co-op MissionObserve S1/S2) |
| HUD H | `[0x04DE3788]` | | STATIC |
| UI manager U | `[0x04DE4D34]` | | STATIC |
| player ship | handle cell `[NM+0x1674]` | no ship | STATIC |
| GcLShip of a ship entity | `0x01038330(ent,0)` cdecl; check vtable 0x026A34E8 | not a ship | LIVE (mod source) |

## 1. Busy: fight, boarding, mission, cutscene, menu

| state | read | values | tag |
|---|---|---|---|
| fight anywhere | `0x01310590(W)` **cdecl** bool | land in conflict, or NM+0x1CC == 2. Does not include boarding (3) | STATIC (disassembled) |
| land fight | `0x01013BA0(CLM)` thiscall bool | in conflict | STATIC |
| land alerted | `0x01002E20(CLM)` thiscall bool | guards alerted | STATIC |
| land investigating | `0x01013D20(CLM)` thiscall bool | | STATIC |
| sea state | `int [NM+0x1CC]` | -1 unset, 0 none, 1 detected, 2 fight, 3 boarding | STATIC; setter 0x0108AAF0. State 2 = fort in conflict or >= 1 ship in conflict |
| ships fighting the player | `int [NM+0x304]` | count, rebuilt by 0x0109B120 | STATIC |
| fort fighting | `byte [NM+0x404]` | 0/1 | STATIC |
| boarding active | `byte [NM+0x40F]` | setter 0x010689C0 | STATIC |
| boarding (second source) | `[NM+0x1CC] == 3` | set by ship event 6, left on event 9 (0x0109ECB0) | STATIC |
| any exclusive mission | `0x00623C70(MM)` thiscall bool | same call as the game's AnyExclusiveMission condition | STATIC |
| replay mode | `byte [MM+0x2E]` | non-zero = replay | STATIC |
| objectives rebuilding | `byte [MM+0x131] & 2` | skip all mission reads while set | STATIC |
| which mission | object `0x00623C90(MM)` thiscall, id `0x009F0B50(ecx=obj)` | 64-bit id; null = none | id read LIVE (S1/S2) |
| mission kind | enum at 0x029A6450: 1 CaptureFort, 2 Boarding, 4 AssassinContract, 6 Harpooning, 9 NavalContract, 11 Warehouse, 12 Tavern, 13 TreasureIsland, 38 Tutorial | names only; a reader for the ACTIVE kind is **UNKNOWN** | STATIC |
| cutscene / scripted | HUD mode 14 on top or in the stack (section 1a) | the scene start 0x017D5F70 pushes 14 | STATIC. That EVERY cutscene uses it is not proven |
| loading / white room | HUD mode 25, or W null | | STATIC |
| page or menu open | `[U+0xBF8] != 0x04DD5F8C` or `[U+0xBBC] != 0` | | settled by the coordinator |
| game's own "pause menu may open" test | `0x01007EE0()` cdecl char | 0 = not now. Checks page open, state chart, HUD feature 53, U+0xC30/0xC31 | STATIC. Caller 0x01037150 passes ecx; the body does not use it |

A dedicated cutscene test: **UNKNOWN**. CinematicManager (class info 0x027666F8) has +0x8 LoadedScenes, but its instance was not found.
METHOD: class reflection and decompile. COVERED: World component cache +0x8DC..+0x934 of the SP exe. NAMES: Cinematic*, scene start 0x017D5F70.

### 1a. HUD mode, `[H+0x350]`; stack `int[]` at H+0x354, top index `[H+0x3C0]` (-1 = empty)

0 Menu, 1 Custom, **2 Game**, **3 Naval**, 4 EagleVision, 5 Desync, 6 MissionTransition, 7 MissionBriefing, 8 MissionRecap, 9 Bocce,
10 Harpoon, 11 Skinning, **12 Spyglass**, 13 LocationInfo, **14 HudDisabled (scripted)**, 16 to 23 present day, **18 AnimusTravel**,
24 HarpoonHudDisabled, 25 Whiteroom, 28 Invalid. Names unresolved: 15, 19, 20, 26, 27. Enum table 0x029A5A78, STATIC.

- There is **no fight value and no boarding value**: use NM and CLM for those.
- 0, then 14, then 25 force themselves to the top (0x01343690). Test for a mode in the stack: `0x01311540(H, mode)` thiscall bool.

### 1b. Safe to open a popup

STATIC as a whole. Every term comes from the tables above; the combination has not been run.

```cpp
// Rd32 / Rd = the SEH-guarded reads already in native_tick.cpp. Call on the game tick only.
static uint8_t Rd8(uintptr_t a, uint8_t bad) { uint8_t v = bad; return Rd(a, &v, 1) ? v : bad; }

// nullptr = safe; otherwise the first reason (log it)
const char* PopupBlocked(uint32_t W)
{
    const uint32_t H = Rd32(0x04DE3788), U = Rd32(0x04DE4D34), MM = Rd32(0x02AC1E8C);
    if (!W || !H || !U || !MM) return "no world";
    const uint32_t NM = Rd32(W + 0x8F4), CLM = Rd32(W + 0x8E0);
    if (!NM || !CLM) return "no managers";
    if (Rd32(U + 0xBF8) != 0x04DD5F8Cu || Rd32(U + 0xBBC)) return "page open";
    const uint32_t mode = Rd32(H + 0x350);
    if (mode != 2 && mode != 3) return "hud mode";             // scripted, spyglass, travel, loading, minigame...
    for (int m : { 0, 14, 25 })
        if (((bool(__thiscall*)(void*, int))0x01311540)((void*)H, m)) return "hud stack";
    if (Rd8(MM + 0x131, 2) & 2) return "mission rebuild";
    if (Rd8(MM + 0x2E, 1)) return "replay";
    if (((bool(__thiscall*)(void*))0x00623C70)((void*)MM)) return "mission";
    if (((bool(__cdecl*)(uint32_t))0x01310590)(W)) return "fight";
    if (((bool(__thiscall*)(void*))0x01002E20)((void*)CLM)) return "alerted";
    if (((bool(__thiscall*)(void*))0x01013D20)((void*)CLM)) return "investigated";
    const int sea = (int)Rd32(NM + 0x1CC);
    if (sea == 1 || sea == 2 || sea == 3) return "sea state";
    if (Rd32(NM + 0x304) || Rd8(NM + 0x404, 1) || Rd8(NM + 0x40F, 1)) return "sea fight or boarding";
    return nullptr;
}
```
Hold `nullptr` for about 2 s before opening (a design choice, covers gaps between states).
Optional extra term: `((char(__cdecl*)())0x01007EE0)()` must be non-zero.

## 2. Helm, on foot, swimming

| state | read | tag |
|---|---|---|
| **at the helm** | `byte [NM+0x425]` (IsPlayerAtWheel; only setter 0x010974B0) | STATIC |
| helm, second source | `byte [GcLShip+0x39A]` | LIVE (co-op AtHelm, S-regroup-sea) |
| where the player is | `int [NM+0x290]`: 0 on boat, 1 in water, 2 solid ground, 3 other, 4 row boat | STATIC |
| row boat | `byte [NM+0x42A]` | STATIC |
| what the player does | `0x01A7D330()` cdecl, no arguments | STATIC (disassembled); 2 also means "no player" |
| inside an interior | `byte [InteriorManager+0x28]`; underwater interior +0x29 | STATIC |

Context ids of 0x01A7D330: 4/13 ground, 5 ladder, 6 in air, 7 ledge, 10 swimming, 11 boating, 18 kiosk, 19 dead, 20 haystack, 25 ship wheel,
30 climbing, 31 hanging, 33 swivel gun, 35 lockpick, 36 naval rescue, 37 board game, 38 bocce, 41 rope, 42 harpooning.
Ship sails: `int [GcLShip+0xCC]` 0 up, 1 half, 2 full, 3 travel speed. STATIC.
Speed: `float [ShipPhysicComponent+0x320]` is a RATIO (STATIC). An absolute speed field is UNKNOWN; use the change of ship position per second.

## 3. Time, night, weather, storm

| state | read | tag |
|---|---|---|
| hour | `float *[[W+0x8F0]+0xB4]`, 0..24: one pointer deeper than first written (N28-S1 read 0.0 by day; AC4-SDK v2/engine/weather.h:35) | LIVE (co-op WorldTime) |
| night | from the hour; the game's own night limits are UNKNOWN, pick ours (example: >= 20 or < 6) | design choice |
| **weather kind** | preset P = object of cell `[0x02748600]`; `int [P+0x118]`: 0 none, 1 sun, 2 fog, 3 rain, **4 storm**, 5 after rain | STATIC (WeatherCondition 0x01363DA0) |
| rain amount | `0x004344D0(WAM)` thiscall float | STATIC |
| storm events active | `int [NM+0x198]` (counter, 0x01045950) | STATIC |
| player ship in fog | `byte [NM+0x426]` | STATIC |
| rogue wave coming / hit | `byte [NM+0x415]` / `byte [NM+0x414]` | STATIC |
| waterspouts | SmallArray at NM+0x12C, u16 count at NM+0x132 (layout as the engine's other SmallArrays) | STATIC |

Storm test: `usage == 4 || [NM+0x198] > 0`.

Setting them:
- **Time**: `0x0040D0C0(todMgr, float hours)` thiscall, retn 4. LIVE (co-op WorldTime). It moves the clock for the whole game.
- **Weather**: LIVE (co-op WorldWeather; code D:\AC4-SDK\v2\engine\weather.cpp, Request).
  G = 0x027485B8; season = object of cell `[WAM+0x28]`; list `[season+0x3C]`, u16 count +0x42; `byte G+0x3D = 1` (smooth), then
  `0x00434A90(G, &list[i], 1, 0)` thiscall, returns char. Choose `i` by reading `[preset+0x118]` of each entry (that choice is STATIC).
  Argument 3 = 1 turns the game's random weather OFF; afterwards write `byte [WAM+0xB1] = 0` to turn it on again.

## 4. Cargo, crew, ammunition

Cargo and crew are in the **same player inventory as money**. Holder h = `[[player+0xE8]+0x1C]`; pass its address.

| kind | item | kind | item |
|---|---|---|---|
| 1 | money | 44 | **rum** |
| 5 | smoke bombs | 45 | **sugar** |
| 8 | throwing knives | 47 | heavy shot |
| 10 / 11 | gun bullet / musket bullet | 48 | mortar shot |
| 32 | rope darts | 49 | naval mines (fire barrels, by the name only) |
| 35 / 36 | sleep / berserk darts | **56** | **crew** |
| 41 | **wood** | 65 | harpoons |
| 42 / 43 | **metal** / **cloth** | 46 | UNKNOWN (crc A17405F2) |

Kinds are STATIC (enum 0x02A59BB0). The game's own cargo log 0x0105B5D0 reads cloth 43, metal 42, rum 44, sugar 45, wood 41.
Community Patches Cheats AdjustResource uses 1, 5, 8, 11, 32, 35, 36, 41, 42, 43, 65.

| action | function | tag |
|---|---|---|
| count | `0x019DB9B0(&h, kind, int* out)` thiscall, ret 8; returns 0 ok, 3 no inventory | LIVE for 1 and 56 |
| max | `0x019DB9F0(&h, kind, int* out)` same shape | LIVE for 1 and 56 |
| add | `0x019DB360(&h, amount, kind, a5, a6, show)` thiscall, ret 0x14 | LIVE for money with (n,1,1,0,1) |
| remove | `0x019DB5C0(&h, amount, kind, a5, a6, show)` same shape | STATIC |

Behaviour, all STATIC from the handler 0x015B6DF0:
- **Add above the maximum**: only the free room is added; the rest is lost. Crew at 20/20 took 0 (LIVE, S-rewards).
- **Remove more than you have**: refused, nothing changes (0x011A1F60).
- **DANGER: never add a negative amount larger than the count.** The sum is unsigned: it wraps, fails the room test, and the item is filled to its MAXIMUM. Use remove.
- `show` = 1 runs the pickup notice code on an add (0x01B04870). `a5` picks a queued or a direct change event; meaning of `a6` UNKNOWN. Keep 1, 0, 1 as our money call does.
- Maximum = base + upgrades (0x014E4E90), so it is per save: always read it, never hard-code it.

```cpp
int InvGet(uint32_t player, int kind, bool max)          // -1 = no inventory
{
    uint32_t h = MoneyHolder(player); int v = 0;
    if (!h) return -1;
    return ((int(__thiscall*)(uint32_t*, int, int*))(max ? 0x019DB9F0u : 0x019DB9B0u))(&h, kind, &v) == 0 ? v : -1;
}
// returns what really changed; call outside __try, as RunMoney does (it dispatches game events)
int InvChange(uint32_t player, int kind, int delta)
{
    const int have = InvGet(player, kind, false), cap = InvGet(player, kind, true);
    if (have < 0 || cap < 0 || !delta) return 0;
    int n = delta > 0 ? min(delta, max(0, cap - have)) : min(-delta, have);
    if (n <= 0) return 0;
    uint32_t h = MoneyHolder(player);
    ((int(__thiscall*)(uint32_t*, int, int, int, int, int))(delta > 0 ? 0x019DB360u : 0x019DB5C0u))(&h, n, kind, 1, 0, 1);
    return InvGet(player, kind, false) - have;
}
```
Second add route: the loot path `0x017F1310(kind, &cell, count, 0, 0, 1)` cdecl, LIVE for money and crew (5 to 6) in S-rewards run 3; needs a cell from 0x012C20A0. The direct route is simpler.
A specific item by its settings handle: `0x017F11E0(slot, &cell, count, 1, 0, 1)` cdecl, LIVE per the hotswap thread (2026-12-13).

## 5. Hull and wanted level

| what | how | tag |
|---|---|---|
| hull / max / regen cap | `float [GcLShip+0xD0]` / `+0xB4` / `+0xD4` | LIVE (mod source) |
| hull ratio of the player ship | `float [NM+0x32C]` | STATIC |
| set hull | `0x01225A10(gcl, float)` thiscall, then +0xD4 | LIVE for lowering and for the max change; a plain repair of the Jackdaw is not run |
| set max hull | `0x0121F2F0(gcl, float)` thiscall | see mod source (N12) |
| wanted level | N = `[0x04DECBE0]`; `0x01239030(N, 1)` thiscall int; first check `[N+0xC]` is not null | STATIC |
| wanted meter | `0x01238F40(N, 1)` thiscall, ret 4; 0 while byte `[N+0x23C]` is set; return type to check; same null check | STATIC |
| wanted +1 / -1 | `0x01398990(1, player)` / `0x013989B0(1, player)` cdecl | LIVE (wanted_test) |

NotorietyType: 0 LandNotoriety, 1 WantedLevel, 2 NavalHarpoon. So land and naval meters are **separate**; type 1 is what the +1/-1 calls change.

## 6. Not found

- **Name or id of the current port, tavern or region: UNKNOWN.** METHOD: class reflection of the SP exe. COVERED: MapManager, InteriorManager, NavalManager, the 23 classes whose names match. NAMES: LocationInfo, CurrentLocation, Region, Discover, TavernManager, PortZone, DockZone, Settlement. The classes exist (UIDateTimeLocationInfo 0x02A7AA38, DistrictRegionCellData 0x02A02C68) but their fields have no resolved names. Not covered: following the code that fills the location banner. Use distance to our own list of ports, plus NM+0x290 and the interior flag.
- Active mission KIND, dedicated cutscene flag, absolute ship speed: see above.

## 7. Short live test (one run, log only, then a few changes)

Log one line per second and on each change: PopupBlocked reason, HUD mode, NM+0x1CC, +0x290, +0x425, +0x40F, +0x304, context id, hour, weather usage, +0x198, mission bool.

1. Stand in Havana, no guards: reason is null. Open the pause menu: the tick stops or the reason is "page open".
2. Take the helm, leave it, swim: +0x425 is 1 / 0; +0x290 is 0 / 1; context 25 / 10.
3. Use the spyglass: mode 12. Use travel speed: mode 18 or sails 3 (record which).
4. Attack a ship, then board it: +0x1CC goes 0, 2, 3; +0x40F is 1 while boarding; all return to 0.
5. Hit a guard on land: reason "fight", later null.
6. Start a mission with a cutscene: "mission" and mode 14 during the scene. **Main open question.**
7. Request a storm preset: usage 4.
8. Rum: read count and max, add 5, remove 5, ask to remove more than held (must change 0), add above the maximum (must stop at it). Repeat with crew -1 / +1.
9. Set the Jackdaw hull to its maximum: +0xD0 equals +0xB4.
