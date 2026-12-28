// AC4LivingCaribbean N29 - the 15 places of the war: 11 forts, then 4 ports. Positions: the co-op project's live fort icons (work\phase7\facts\C-forts.md)
// and the middle of the game's own port boxes. Names as on the game's sea map (spelling not compared with its text file). The game's forts are never written to.
#pragma once
struct PlaceInfo { const char* name; int xy[2]; int wealth; };
const int kPlaces = 15, kForts = 11;
const PlaceInfo kPlace[kPlaces] = {
    { "Dry Tortuga", { -4031, 4083 }, 2 }, { "Eleuthera", { 3698, 4650 }, 3 }, { "Conttoyor", { -6524, 770 }, 1 }, { "Castillo de Jagua", { -2365, 974 }, 3 },
    { "Gibara", { 2577, 348 }, 2 }, { "Cabo de Cruz", { 1087, -1797 }, 2 }, { "Punta Guarico", { 4516, -1649 }, 4 }, { "Chinchorro", { -6160, -2349 }, 1 },
    { "Charlotte", { -495, -3737 }, 2 }, { "Navassa", { 3729, -4603 }, 2 }, { "Serranilla", { -2501, -5894 }, 1 }, { "Matanzas", { -2688, 2368 }, 5 },
    { "Cat Island", { 3904, 3136 }, 3 }, { "Tortuga", { 6208, -2048 }, 4 }, { "New Bone", { -1024, -6336 }, 4 } };
