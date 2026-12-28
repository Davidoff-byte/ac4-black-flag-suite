# A map's weather, time, fog and haze as data (2026-12-22)

Before: `mapsettings.txt` beside the map, applied by the plug-in every frame. Now, for a map of its own, all four are in the
map's own forge ("sky" in the `own` object). The Map Editor's sea map still uses the plug-in.

| What | Where | How it was found |
|---|---|---|
| weather | season file 0x3683240DA, chances and first weather; also a mission action on arrival | Map Studio, 2026-12-16 ("rain at dusk on arrival" seen in game) |
| hour, still clock | hidden mission 14, `ActionTimeOfDay` | the same |
| fog distance | season's `WorldAmbiance`, WorldFog + multiplier (class number + 38) | files and code read; NOT SEEN IN GAME |
| haze colour | `FogSunBackTint` 0xF190C29C and `FogSunFrontTint` 0x32756A20 curves of all five weathers | files and code read; NOT SEEN IN GAME |

- sub_6E3160 / sub_831880 copy the season's ambiance into the live one on a season change (+0x60 and both colours). Then the weather's
  curves drive near, far, split, falloff, both colours, +0x6C, mist and +0x8C. None of the five weathers has a curve for the
  multiplier (0x85858574). The live values logged on 12-18 are exactly the sunny weather's 10:00 point.
- A curve: property number, 106 bytes on a u16 count, u16 times (120 an hour, 2880 = 24:00), then the values (rgba floats).
- Changed records, and all that lead to them, get ids of the map's own (season.rs `change`), missions then name the own weathers.
- Not covered: `GEN_ClearSky_Season` 0x8061CAD48 has its own ambiance. When the game picks it is not known.
- The world file holds its own copy of the sunny weather's curves (0x3683240AA). It gets the same new id, so it gets the same haze
  (`change_copy`): which of two copies the game keeps is not known.
- With a haze set, six harpoon sound records in the settings file still name the game's sunny, fog and after-rain weathers. Not tested.
