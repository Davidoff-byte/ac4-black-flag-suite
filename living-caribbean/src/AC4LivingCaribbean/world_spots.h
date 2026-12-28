// AC4LivingCaribbean N30 - objects of the game's world that open a page of ours. Ids and places read from the game's files (work\phase7\n30-world\WORLD-MENUS.md, section 4).
#pragma once
#include <stdint.h>
#include "native_pages.h"

struct WorldSpot { uint64_t world, obj; float x, y, z; int tab, place, ask; const char* name; const wchar_t *far_, *near_; bool on = true; };   // place: index in kPlace, -1 none; ask: the small window that stands in for the page (PT_*)
const uint64_t kWHide = 0x6B39FBC72ull, kWHavana = 0x29816CCA1ull, kWKingston = 0x60B309406ull, kWNassau = 0x5F1963B0Aull, kWSea = 0x373CA8CEEull;
#define W_CON PAGE_CONTRACTS, -1, 0
#define W_SEA PAGE_SEA, -1, 1
#define W_CAP PAGE_CAPTAINS, -1, 2
#define W_FORT(i) PAGE_EMPIRE, i, 1
const WorldSpot kWorldSpot[] = {
    { kWHide, 0xBAEDC67FDull, 203.1f, 66.8f, 26.4f, W_SEA, "Manor sea chart", L"sea chart", L"sea chart (hold)" },
    { kWHavana, 0x785BD1CFFull, -65.6f, -80.6f, 8.4f, W_CON, "Havana contracts", L"contract offers", L"contract offers (hold)" },
    { kWHavana, 0x82B281FBEull, 104.0f, -82.5f, 2.2f, W_SEA, "Havana sea chart", L"sea chart", L"sea chart (hold)" },
    { kWKingston, 0xB685CFD22ull, -125.2f, -333.5f, 4.3f, W_CON, "Kingston contracts", L"contract offers", L"contract offers (hold)" },
    { kWKingston, 0x7024E997Aull, 147.8f, -10.7f, 0.4f, W_SEA, "Kingston sea chart", L"sea chart", L"sea chart (hold)" },
    { kWNassau, 0x98DA7DDE6ull, -122.3f, 35.6f, 15.0f, W_CON, "Nassau contracts", L"contract offers", L"contract offers (hold)" },
    { kWSea, 0x80CE20C7Aull, -40.7f, 2110.9f, 20.9f, W_CAP, "Salt Key Bank captains", L"your captains", L"your captains (hold)" },
    { kWSea, 0x7B05B7035ull, -1727.0f, -2863.5f, 1.2f, W_CON, "Grand Cayman contracts", L"contract offers", L"contract offers (hold)" },
    { kWSea, 0x7B1A3A595ull, -5038.7f, 1066.8f, 4.2f, W_CON, "Arroyos contracts", L"contract offers", L"contract offers (hold)" },
// W_X: switched off, not passed in the game (runs N30-W5 and N30-W6). Conttoyor and Punta Guarico: prompt came, then the game took the player away; Chinchorro, Navassa, Matanzas: never opened in a test
#define W_F(o, x, y, z, i, n) { kWSea, o, x, y, z, W_FORT(i), n, L"your fort", L"your fort (hold)" }
#define W_X(o, x, y, z, i, n) { kWSea, o, x, y, z, W_FORT(i), n, L"your fort", L"your fort (hold)", false }
    W_F(0xB9EC71413ull, -4041.3f, 4081.6f, 1.9f, 0, "Fort Dry Tortuga"), W_F(0xA5CC98AE0ull, 3700.8f, 4651.2f, 1.8f, 1, "Fort Eleuthera"), W_X(0xA7C2EBB8Aull, -6506.6f, 777.3f, 2.7f, 2, "Fort Conttoyor"),
    W_F(0xB321E51C0ull, -2365.9f, 980.5f, 3.6f, 3, "Fort Castillo de Jagua"), W_F(0xB5ADD24B0ull, 2575.5f, 357.0f, 1.7f, 4, "Fort Gibara"), W_F(0xB9EC715ADull, 1099.8f, -1813.7f, 9.4f, 5, "Fort Cabo de Cruz"),
    W_X(0xA8B4E943Eull, 4516.0f, -1648.9f, 1.1f, 6, "Fort Punta Guarico"), W_X(0xB9EC71233ull, -6152.7f, -2365.9f, 2.3f, 7, "Fort Chinchorro"), W_F(0xB7267758Eull, -492.2f, -3729.9f, 1.8f, 8, "Fort Charlotte"),
    W_X(0x8768928E1ull, 3730.6f, -4609.1f, 6.8f, 9, "Fort Navassa"), W_F(0xA7C2EBB70ull, -2500.4f, -5894.9f, 3.5f, 10, "Fort Serranilla"), W_X(0xC1DC834D0ull, -2749.7f, 2437.8f, 1.9f, 11, "Matanzas") };
#undef W_F
#undef W_X
// The manor map was not loaded in runs N30-W1 and W2, nor any of its furniture. B6277C60B, a candle flame of the room 1.1 m away, was (W2), and so was the light 97F2E0510. The first of these that is loaded carries the prompt.
const uint64_t kManorAlt[] = { 0xB6277C60Bull, 0x9384A2AB2ull, 0x97F2E0397ull, 0x97F2E0510ull }; const int kManorAlts = 4; const uint64_t kManorObj = 0xBAEDC67FDull;
const int kWorldSpots = (int)(sizeof(kWorldSpot) / sizeof(kWorldSpot[0]));   // fits a 32 bit mask

// Things laid on the tables of Great Inagua while the player is there: copies of the island's own objects, never in the save. First source that is loaded wins.
// Run N30-W1: papers, books, the shelf bottles and the candle sets were NOT in the loaded world at the tables, so nothing was laid. The second sources were seen loaded there (N29-HP1).
// The captains' table has candles of the game's own. Table tops measured by ray: chart 1.000 m, captains 0.800 m above the foot.
const bool kLayThings = false;   // off since run N30-W2: the bottle group is made of scattered bottles that hang in the air, the candle came to stand on the rail, papers and books are not loaded there. The tables have candles and a bottle of the game's own
struct WorldThing { uint64_t src[2]; float at[2][3]; float foot; };   // foot: height of the table's foot, the top is measured when the thing is laid (TableTop)
const WorldThing kThing[] = {
    { { 0xBA2070465ull, 0x9805F5692ull }, { { 72.45f, 86.30f, 4.126f }, { 72.45f, 86.30f, 4.126f } }, 3.126f },   // chart table: a paper, else a group of bottles
    { { 0xBA207048Bull, 0x95A06C30Bull }, { { 73.00f, 86.60f, 4.126f }, { 73.00f, 86.60f, 4.126f } }, 3.126f },   // a book, else a candle
    { { 0xBA2070475ull, 0x9805F5692ull }, { { 74.10f, 70.35f, 3.919f }, { 74.10f, 70.35f, 3.919f } }, 3.119f },   // captains' table: a paper, else bottles
};
const int kThings = (int)(sizeof(kThing) / sizeof(kThing[0]));
