// AC4LivingCaribbean CORE-V5 N19 - roaming pirate captains with their own fleets ([Native] Fleets=1, default 0; needs
// GameTick, HuntTelemetry, NavalOutcome, NavalCensus). Route and static reads: work/phase6/roaming-fleets-route.md.
//
// - Roster: 6 captains in our own simulation (fleets.txt beside captains.txt). Each sails a route of 4 real sea spots (the
//   retail ship placements, Map Studio near.exe) at 4 m/s of play time.
// - Ships: the game's own hunter waves. Each element of a wave gets one of our one-tag arrays instead of its own (detour on
//   sub_12FBD20 in native_return.cpp, caller 0x013CE410 only): {data -> [GroupTag* of a warship model], u16 count 1 at +6}.
//   sub_A09B60 copies it into the params' own storage (reads [src] and u16 [src+6] only). Nothing of the game is written.
// - Gate (game tick, before any swap): the registry [0x02AC2704] map is built ([reg+0x18] != 0); each model key resolves
//   through sub_717C30 to an entry whose u32 at +0 is that key; and a natural hunter element's first tag is a pointer that the
//   registry maps back from its own key (the array format, sub_65BB20). Any miss refuses the feature (fleet_gate fail).
// - Wanted: no wave below level 1 (0x013CE28B..0x013CE298). An encounter raises it by one (IncreaseWantedLevel 0x01398990,
//   cdecl(1, player), N10) and lowers it by one at the end (DecreaseWantedLevel 0x013989B0), only while not wanted before.
// - Rules: fleet_rules.h (unit test work/phase6/tools/fleet_rules_test.cpp).
#include "common.h"
#ifndef ALC_HOST_TEST
#include "crash.h"
#endif
#include "../overlay/overlay_api.h"
#include "features.h"
#include "fleet_rules.h"
#include "places.h"
#include "open_waters.h"
#include "native_sea.h"
#include "native_pages.h"
#include "native_ask.h"
#include "native_war.h"
#include "native_fx.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

static void Emit(const char* event, const char* outcome, const char* fields) { Journal_EmitCard("N19", "fleet", event, outcome, fields, nullptr); }
uint32_t Hunt_FreshM();          // native_hunt.cpp: the spawner's M if its this-pointer is fresh, else 0
void Hunt_SetFleetRate(int sec); // 0 = back to the normal rate logic
void Hunt_NoteTickRate(int sec); // native_hunt.cpp: this override value is the fleet's own write
bool Hunt_MissionOwnsWaves();     // native_hunt.cpp: a mission has set the hunter waves itself
int Hunt_ShipsOut();              // native_hunt.cpp: hunter ships of the game out now (it never has more than 4), 0 = not wanted
LONG Contracts_SoldiersDown();    // feature_contracts.cpp: -1 = no contract on land
LONG Tick_PlayerTicks();
bool Game_Look(uint32_t* world, uint32_t* player, uint32_t* ships);   // native_tick.cpp
bool Ship_Busy(uint32_t gcl);
bool Ship_OnDeck(uint32_t gcl);
bool Board_On();   // native_tick.cpp
volatile LONG g_killChosen = 0;   // the page: "Kill Captain" was the last choice
uint32_t Ship_Gcl(uint32_t ent, bool listed);   // native_tick.cpp, game tick: 0 = no ship any more
void Tick_RequestMoney(int amount);
bool Native_RealesOn();
bool Tick_RequestCharge(int amount);
int Tick_ChargeResult();

bool Forts_Captured(uint32_t* mask);   // native_forts.cpp
namespace {

bool Rd(uintptr_t a, void* o, size_t n) { __try { memcpy(o, (const void*)a, n); return true; } __except (EXCEPTION_EXECUTE_HANDLER) { return false; } }
uint32_t Rd32(uintptr_t a) { uint32_t v = 0; Rd(a, &v, 4); return v; }
uint32_t Mix(uint32_t a) { a ^= a >> 16; a *= 0x7FEB352Du; a ^= a >> 15; a *= 0x846CA68Bu; a ^= a >> 16; return a; }

const uint32_t kShipVt = 0x01E4A128u;
uint32_t EntityOfHc(uint32_t hc)
{
    if (!hc || hc == 0x04DD5F8Cu) return 0;
    int32_t valid = 0;
    if (!Rd(hc + 8, &valid, 4) || valid >= 0) return 0;
    return Rd32(hc);
}
int ClassOf(uint32_t ent)
{
    if (!ent || Rd32(ent) != kShipVt) return -1;
    const uint32_t f = Rd32(ent + 0x9C);
    return ((f & 7u) == 3u && (f & 0x1F8u) == 0xE8u) ? (int)((f >> 9) & 0x3Fu) : 0;
}
const char* ClassName(int c)
{
    switch (c) { case 1: return "gunboat"; case 2: return "schooner"; case 3: return "brig"; case 4: return "frigate"; case 6: return "man o' war"; case 7: return "jackdaw"; default: return "ship"; }
}

// ---- warship models resident at sea (Map Studio SHIP_MODELS, world record CaribbeanSea) ----------------------------
const char* kSide[2] = { "British", "Spanish" };
const uint32_t kKey[2][7] = {
    { 0, 0xDC76279Eu, 0xB25B2DEEu, 0x27A5D3B8u, 0xCFEA2658u, 0, 0xBA664064u },   // BFleet Rank01: -, GUN, SCH, BRG, FRG, -, MOW
    { 0, 0x5FC3EDD5u, 0x31EEE7A5u, 0xA41019F3u, 0x4C5FEC13u, 0, 0x39D38A2Fu },   // SFleet Rank01
};
// the game's own Privateer spawn rule (DataPC 0x800 'Retagger-SpawnRules-Ships-Privateer_All') outputs C7117853, 08FB8696, BE1F36A1;
// BE1F36A1 sits on the pirate-fleet brig placements (CAR_NVC_10_BRG_PFleet_Rank01_*), so it is used for brigs only
const uint32_t kPirBrig = 0xBE1F36A1u;
int g_pirate = 0; int g_pirOn = 0;
const int kPirSlot = 5;   // no hull class 5: the slot of the pirate brig
bool g_sfOn = false;   // the fight the war asked for is on
#pragma pack(push, 1)
struct TagArr { uint32_t data; uint16_t cap; uint16_t count; };   // engine Array: data +0, u16 +4, u16 count +6
#pragma pack(pop)
uint32_t g_entry[2][7] = {};
uint32_t g_arrData[2][7] = {};
TagArr g_arr[2][7] = {};
volatile LONG g_gate = 0;        // 0 not yet (in this fight), 1 pass, -1 refused
bool g_gatePassed = false;       // once in this session


// ---- the swap queue (worker fills, spawner job thread takes) --------------------------------------------------------
volatile LONG g_qN = 0, g_qTaken = 0, g_lastRateSet = 0;
const int kFoes = 10, kFriends = 4, kQueue = kFoes + kFriends;   // N29s: up to 14 of our ships, and the Jackdaw
uint32_t g_qArr[kQueue] = {}; int g_qCls[kQueue] = {};
#include "native_limit.inl"
volatile LONG g_swaps = 0;

// ---- sea spots: the 62 distinct retail ship placements (x, y) ---------------------------------------------------------
const float kSpot[][2] = {
    {-1363,4281},{-1407,5362},{-1561,5159},{-1750,-5693},{-1991,3018},{-238,2336},{-2759,2472},{-2766,-1581},{-2902,5942},{-2917,-2413},
    {-3139,457},{-337,-6815},{-3536,-6673},{-3542,-2223},{-3914,5692},{-4310,-6193},{-4439,-3248},{-46,2381},{-4541,2762},{-484,1997},
    {-5072,-1696},{-5823,3647},{-5970,-3253},{-6047,-7062},{-6470,2883},{-6476,-4012},{-728,3914},{-974,2368},{0,5750},{1071,-7084},
    {172,-5163},{1809,5282},{1831,-7083},{1843,5282},{2013,7122},{29,2280},{2992,7375},{3247,-7343},{39,2214},{4128,-7335},
    {4212,2023},{4392,4548},{4518,-3386},{4525,1110},{49,6482},{5419,3146},{555,1363},{5936,-6817},{6019,1898},{6042,2212},
    {6278,-1456},{6283,-2122},{6327,-1410},{6334,-1480},{6473,-3888},{684,2502},{689,6862},{6960,-1441},{7217,-6832},{7338,-7603},
    {7466,-164},{7719,590} };
const int kSpots = (int)(sizeof(kSpot) / sizeof(kSpot[0]));
// N28k: the places the game closes in open conflict: the box around each CAR_OOB_InConflict_* / OpenConflict_* outline of the sea world, with its city gate
// (GEN_CityGate_FromCarSea_*) and fast travel point (STATIC, work/phase7/n28/boxes.py)
const float kClosed[][4] = {   // x0, y0, x1, y1
    {-4609,1611,-3863,2447}, {1919,-5944,2312,-5749}, {1730,4206,2494,5077}, {5400,-1100,5899,-104},      // Havana, Kingston, Nassau, Great Inagua
    {7639,-2500,7914,-130}, {-7124,-1728,-6769,-1347}, {146,-4202,777,-3802}, {226,-7805,493,-7247},      // Principe, Tulum, the Observatory, Providencia
    {-5500,1370,-5406,1720}, {7667,1736,8130,2317}, {7448,-7068,7870,-6460}, {-7586,547,-7415,788} };     // Cape Bonavista, Black Island, Mysteriosa, Sacrifice
const float kShutM = 800.0f;
bool InClosed(float x, float y, float m)
{
    for (const auto& b : kClosed) { const float dx = x < b[0] ? b[0] - x : x > b[2] ? x - b[2] : 0, dy = y < b[1] ? b[1] - y : y > b[3] ? y - b[3] : 0; if (dx * dx + dy * dy < m * m) return true; }
    return false;
}
const float* SpotAt(int i)   // the spot itself, or for one in closed waters the nearest open one (the numbers stay, saves hold them)
{
    static int8_t to[kSpots]; static bool done = false;
    if (!done) {
        for (int a = 0; a < kSpots; ++a) {
            to[a] = (int8_t)a; if (!InClosed(kSpot[a][0], kSpot[a][1], kShutM + 100)) continue;
            float best = 1e12f;
            for (int b = 0; b < kSpots; ++b) { const float dx = kSpot[a][0] - kSpot[b][0], dy = kSpot[a][1] - kSpot[b][1], d = dx * dx + dy * dy; if (d < best && !InClosed(kSpot[b][0], kSpot[b][1], kShutM + 100)) { best = d; to[a] = (int8_t)b; } }
        }
        done = true;
    }
    return kSpot[to[i]];
}

// ---- N28t: the waters the game has opened to this player (open_waters.h) ------------------------------------------------
waters::Map g_open; bool g_openRead = false, g_openDirty = false, g_turnedBack = false;
const char* const kNotOpen = "Those waters are not open to you yet.";
bool Reach(float x, float y) { return g_open.Reach(x, y); }
const float* RouteSpot(int i)   // where a captain sails: while nothing of the south is open they keep to the north, so that a new player can meet them
{
    static int8_t north[kSpots]; static int n = -1; if (n < 0) { n = 0; for (int k = 0; k < kSpots; ++k) if (waters::North(SpotAt(k)[0], SpotAt(k)[1])) north[n++] = (int8_t)k; }
    const float* s = SpotAt(i); return g_open.south || !n || waters::North(s[0], s[1]) ? s : SpotAt(north[(unsigned)i * 7u % (unsigned)n]);
}

// ---- roster ------------------------------------------------------------------------------------------------------------
// Pools sized for 40 captains with no repeats among the living: 24 x 24 names, 48 titles, 44 traits (NewCaptain draws an
// unused one; a retired captain's name/title/trait is free again only after it is replaced).
const char* kFirst[] = { "Black Tom", "Ned", "Calico Will", "Anne", "Mad Jack", "Sam", "Red Mary", "Jonah", "Long Ben", "Kit", "Bartholomew", "Grace",
    "Hob", "Silas", "Molly", "Ezra", "Peg", "Abel", "Tobias", "Nell", "Gideon", "Bess", "Rufus", "Jory" };
const char* kLast[] = { "Ashby", "Thorne", "Vane", "Morrow", "Pike", "Hollis", "Crane", "Rook", "Harrow", "Flint", "Gage", "Bellamy",
    "Slade", "Quill", "Hawkes", "Mercer", "Teague", "Blight", "Cutter", "Dunmore", "Fenwick", "Garrow", "Kell", "Lusk" };
const char* kTrait[] = { "heavy broadsides", "fast in a chase", "boards early", "mortar barrages", "rams", "fights to the last",
    "fire barrels", "chain shot first", "hides in fog", "night raids", "swivel guns", "harpooners", "long-range chasers", "feigns flight",
    "boards in squalls", "shallow-water tricks", "grapeshot volleys", "rakes the stern", "crowded decks", "drunk crew, brave crew",
    "keeps escorts close", "splits the fleet", "baits with a prize", "flies false colours", "burns what it can't take", "fast reloads",
    "steady gunners", "sharpshooters aloft", "boarding axes", "smoke and noise", "hugs the coast", "sails into storms", "ransoms captives",
    "patient stalker", "loud and reckless", "cold and careful", "rams with the flagship", "shoots the rigging", "favours the wind",
    "never strikes colours", "trades shots at range", "close and bloody", "kills the helmsman", "chases to the death" };
// what each trait does, in the order of kTrait (fleet_rules.h Knack: 1 tougher hull, 2 one more escort, 3 hard to finish,
// 4 comes looking for krys, 5 double bounty)
const uint8_t kKnack[] = { 1, 4, 2, 1, 1, 1, 3, 3, 3, 4, 1, 5, 4, 3, 2, 3, 1, 1, 2, 5, 2, 2, 5, 3, 4, 1, 1, 4, 2, 3, 3, 4, 5, 4, 5, 5, 1, 3, 3, 1, 5, 1, 4, 4 };
static_assert(sizeof(kKnack) == sizeof(kTrait) / sizeof(kTrait[0]), "one knack per trait");
const int kNF = (int)(sizeof(kFirst) / sizeof(kFirst[0])), kNL = (int)(sizeof(kLast) / sizeof(kLast[0]));
const int kNR = (int)(sizeof(kTrait) / sizeof(kTrait[0]));
enum { ROAMING = 0, HUNTING = 1, RETIRED = 2 };
enum { LOOK_BRITISH = 0, LOOK_SPANISH = 1, LOOK_PIRATE = 2 };   // whose ship she is; the pirates have a brig of their own only
#ifndef ALC_HOST_TEST
bool g_testMix = false;   // "mix 1": the second ship comes from the other navy
#endif
volatile LONG g_testWhere = 0; float g_whereX = 0, g_whereY = 0;   // TestCommands "where"
struct Cap {
    bool used; char name[40]; char title[24]; char trait[28]; int side; int strength; int route[4]; int leg; float x, y;
    int state; int fights; int lastDelta; char note[48]; uint32_t cooldownUntil;   // retired: replacement time
    int grudge;       // sworn revenge: sails for krys once rested
    int lastShips;    // ships in the fleet krys met last, 0 = never met
    int lastOutcome;  // fleet::Outcome of that meeting
    int spared;       // times boarded and spared
    int born;         // which captain of this slot (war.h Cap::born)
    int shipCls, shipLook, shipLevel; float shipMx;   // N29s: the ship this captain was taken in with Add to Fleet: class (0 = none), look (LOOK_*), their level then, her full hull
    int power, post; bool hurt;   // the war's, not saved here: side, place guarded or -1, out of action for a while
};
const int kCapMax = 40;
int kCaps = 20;                  // [Native] FleetCaptains (6..40, default 20 since N29s)
int g_loaded = 0;                // captains the file had: more than kCaps until the war has said which of them stay (Fleet_Thin)
Cap g_cap[kCapMax + 1];           // the last slot is the stand-in commander of native_waters.inl, never "used"
uint32_t g_seed = 7331, g_seq = 0;
uint32_t g_playS = 0;            // play seconds (worker, while the game tick is alive)
uint32_t g_lastEncounterEnd = 0;
uint32_t g_retiredAt = 0;        // kept in the file for v1 compatibility; replacement uses each captain's own time
wchar_t g_path[MAX_PATH * 2] = {};
bool g_dirty = false;
bool g_ovl = false;
int g_test = 0;
int g_track = -1;                // the captain krys hunts (index), -1 none
int g_beaten = 0, g_earned = 0;  // captains finished or sunk, reales paid by bounties
const int kNewsMax = 14;
char g_news[kNewsMax][120] = {}; int g_newsN = 0;   // newest first
float g_seaX = 0, g_seaY = 0, g_seaDX = 0, g_seaDY = 0; bool g_haveSea = false, g_atSea = false;   // krys's last place at sea
int g_gapS = 480;                // seconds of play between ambushes ([Native] FleetGapS)
int g_stalker = -1;              // the one captain sailing for krys now

bool Sworn(const Cap& c) { return c.used && c.state == RETIRED && !strcmp(c.note, "sworn to you"); }
int SwornCount() { int n = 0; for (int i = 0; i < kCaps; ++i) n += Sworn(g_cap[i]) ? 1 : 0; return n; }
FightLook LookOf(const Cap& c) { FightLook k; const int i = (int)(&c - g_cap); War_Look(i >= 0 && i < kCaps ? i : -1, false, &k); return k; }   // N29i: the war's traits and weaknesses
int KnackOf(const Cap& c) { FightLook w; if (War_Look(-1, false, &w)) return LookOf(c).rich ? fleet::RICH : fleet::PLAIN; for (int i = 0; i < (int)(sizeof(kTrait) / sizeof(kTrait[0])); ++i) if (!strcmp(c.trait, kTrait[i])) return kKnack[i]; return fleet::PLAIN; }
int Compose(int strength, const FightLook& k, int knack, int out[4])   // the ships of a fight, flagship first
{
    int n = fleet::CompositionK(strength, knack, out); if (k.heavy) out[0] = fleet::ClassAbove(out[0]); if (k.escorts > 0 && n < 4) { out[n] = n > 1 ? out[1] : fleet::ClassBelow(out[0]); ++n; } if (k.escorts < 0 && n > 1) --n; return n;
}
int KingIndex()   // the strongest sailing captain, from strength 8 up; the first of equals
{
    int k = -1; for (int i = 0; i < kCaps; ++i) if (g_cap[i].used && g_cap[i].state != RETIRED && g_cap[i].strength >= 8 && (k < 0 || g_cap[i].strength > g_cap[k].strength)) k = i;
    return k;
}
int BountyOf(int i) { return fleet::Bounty(g_cap[i].strength, KnackOf(g_cap[i]), i == KingIndex()); }
const char* Surname(const Cap& c) { const char* s = strrchr(c.name, ' '); return s ? s + 1 : c.name; }
void FleetText(const Cap& c, char* out, size_t cap)
{
    int comp[4]; const int k = Compose(c.strength, LookOf(c), KnackOf(c), comp);
    if (k > 1) _snprintf_s(out, cap, _TRUNCATE, "%s + %d %s%s", ClassName(comp[0]), k - 1, ClassName(comp[1]), k > 2 ? "s" : "");
    else strcpy_s(out, cap, ClassName(comp[0]));
}

// what the flagship is. A crown's captain sails the crown's own ships; a pirate a pirate brig, or a captured ship (only the brig has a pirate paint at sea)
void HullText(const Cap& c, int cls, char* out, size_t cap)
{
    if (c.power == WP_PIRATES && cls == 3) strcpy_s(out, cap, "pirate brig"); else _snprintf_s(out, cap, _TRUNCATE, c.power == WP_PIRATES ? "captured %s %s" : "%s %s", kSide[c.side], ClassName(cls));
}

int LookNow(const Cap& c, int cls) { return c.power == WP_PIRATES && cls == 3 ? LOOK_PIRATE : c.side ? LOOK_SPANISH : LOOK_BRITISH; }
int OwnClass(const Cap& c) { return c.shipCls ? c.shipCls : fleet::FlagshipClass(c.strength); }   // the ship a captain of the player sails: the one they were taken in, else by level as before
void OwnShipText(const Cap& c, char* out, size_t cap) { if (!c.shipCls) strcpy_s(out, cap, ClassName(OwnClass(c))); else _snprintf_s(out, cap, _TRUNCATE, "%s %s", c.shipLook == LOOK_PIRATE ? "pirate" : kSide[c.shipLook & 1], ClassName(c.shipCls)); }

// nine sea regions, a 3 x 3 grid over the spots' extent (x -6500..7800 east, y -7700..7400 north)
int SectorOf(float x, float y) { const int c = x < -2000.0f ? 0 : (x < 2700.0f ? 1 : 2); const int r = y < -2500.0f ? 0 : (y < 2500.0f ? 1 : 2); return r * 3 + c; }
const char* kSector[9] = { "south-west waters", "southern waters", "south-east waters", "western waters", "central waters", "eastern waters",
    "north-west waters", "northern waters", "north-east waters" };

bool NameUsed(const char* n, const Cap* self) { for (int i = 0; i < kCaps; ++i) if (&g_cap[i] != self && g_cap[i].used && !strcmp(g_cap[i].name, n)) return true; return false; }
bool TraitUsed(const char* t, const Cap* self) { for (int i = 0; i < kCaps; ++i) if (&g_cap[i] != self && g_cap[i].used && !strcmp(g_cap[i].trait, t)) return true; return false; }

void NewCaptain(Cap& c, int strength)
{
    const uint32_t h = Mix(g_seed ^ (++g_seq * 2654435761u));
    c = Cap{};
    c.used = true;
    for (int t = 0; t < kNF * kNL; ++t) {   // first unused name from a seeded start
        const uint32_t k = (h + (uint32_t)t * 7u) % (uint32_t)(kNF * kNL);
        _snprintf_s(c.name, sizeof(c.name), _TRUNCATE, "%s %s", kFirst[k % kNF], kLast[(k / kNF + (h >> 8)) % kNL]);
        if (!NameUsed(c.name, &c)) break;
    }
    for (int t = 0; t < kNR; ++t) { strcpy_s(c.trait, kTrait[((h >> 18) + t) % kNR]); if (!TraitUsed(c.trait, &c)) break; }
    c.side = (h >> 28) & 1;
    c.strength = strength;
    // home: a spot in the region with the fewest living captains (ties by the seed)
    int per[9] = {}; bool has[9] = {};
    for (int i = 0; i < kSpots; ++i) has[SectorOf(SpotAt(i)[0], SpotAt(i)[1])] = true;
    for (int i = 0; i < kCaps; ++i) if (&g_cap[i] != &c && g_cap[i].used && g_cap[i].state != RETIRED) per[SectorOf(g_cap[i].x, g_cap[i].y)]++;
    int sec = -1;
    for (int t = 0; t < 9; ++t) { const int k = (int)((Mix(h) + t) % 9); if (has[k] && (sec < 0 || per[k] < per[sec])) sec = k; }
    int home = 0, seen = 0;
    for (int i = 0; i < kSpots; ++i) if (SectorOf(SpotAt(i)[0], SpotAt(i)[1]) == sec) { if (Mix(h ^ (uint32_t)i) % (uint32_t)(++seen) == 0) home = i; }
    c.route[0] = home;
    for (int i = 1; i < 4; ++i) {   // the nearest unused spots within 3.5 km of home, else any
        const uint32_t r = Mix(h + i * 977u);
        int pick = (int)(r % (uint32_t)kSpots);
        for (int t = 0; t < 40; ++t) {
            const int k = (int)(Mix(r + t) % (uint32_t)kSpots);
            const float dx = SpotAt(k)[0] - SpotAt(home)[0], dy = SpotAt(k)[1] - SpotAt(home)[1];
            if (k != home && dx * dx + dy * dy < 3500.0f * 3500.0f) { pick = k; break; }
        }
        c.route[i] = pick;
    }
    c.leg = 1; c.x = SpotAt(home)[0]; c.y = SpotAt(home)[1];
    strcpy_s(c.note, "new captain"); c.post = -1; c.power = WP_PIRATES;
}

void News(const char* t)
{
    for (int i = kNewsMax - 1; i > 0; --i) memcpy(g_news[i], g_news[i - 1], sizeof(g_news[0]));
    strncpy_s(g_news[0], t, _TRUNCATE);
    if (g_newsN < kNewsMax) ++g_newsN;
    g_dirty = true;
    char f[180]; _snprintf_s(f, sizeof(f), _TRUNCATE, "\"text\":\"%s\"", t); Emit("fleet_news", "info", f);
}

// v2 adds grudge, last_ships, last_outcome after the cooldown, a "+" line (track beaten earned) and "N|" news lines. v1 files load.
// Written to a side file first, then swapped in, so a crash while saving never leaves half a file.
void Save()
{
    if (!g_path[0]) return;
    wchar_t tmp[MAX_PATH * 2 + 4]; wcscpy_s(tmp, g_path); wcscat_s(tmp, L".tmp");
    FILE* f = nullptr;
    if (_wfopen_s(&f, tmp, L"w") || !f) return;
    fprintf(f, "# AC4LivingCaribbean fleets v2: seq play_s side strength state fights last_delta r0 r1 r2 r3 leg x y cooldown grudge last_ships last_outcome spared born|name|title|trait|note\n");
    fprintf(f, "@ %u %u %u\n+ %d %d %d\n", g_seq, g_playS, g_retiredAt, g_track, g_beaten, g_earned);
    for (const Cap& c : g_cap) if (c.used)
        fprintf(f, "%d %d %d %d %d %d %d %d %d %d %.1f %.1f %u %d %d %d %d %d|%s|%s|%s|%s\n", c.side, c.strength, c.state, c.fights, c.lastDelta,
                c.route[0], c.route[1], c.route[2], c.route[3], c.leg, c.x, c.y, c.cooldownUntil, c.grudge, c.lastShips, c.lastOutcome, c.spared, c.born, c.name, c.title, c.trait, c.note), c.shipCls ? (void)fprintf(f, "S|%d %d %d %.1f\n", c.shipCls, c.shipLook, c.shipLevel, c.shipMx) : (void)0;   // an older build skips the S line
    for (int i = g_newsN - 1; i >= 0; --i) fprintf(f, "N|%s\n", g_news[i]);
    const bool ok = !ferror(f);
    if (fclose(f) == 0 && ok && MoveFileExW(tmp, g_path, MOVEFILE_REPLACE_EXISTING)) g_dirty = false;   // N29q: else it is tried again
}

int Load()
{
    if (!g_path[0]) return 0;
    FILE* f = nullptr;
    if (_wfopen_s(&f, g_path, L"r") || !f) return 0;
    char line[320]; int n = 0; bool last = false;   // last: the captain before this line was good
    while (fgets(line, sizeof(line), f)) {
        if (!strchr(line, '\n') && !feof(f)) { int ch; while ((ch = fgetc(f)) != EOF && ch != '\n') {} continue; }   // N29q: longer than any line of ours: damaged
        if (line[0] == '#') continue;
        if (line[0] == '@') { sscanf_s(line + 1, "%u %u %u", &g_seq, &g_playS, &g_retiredAt); continue; }
        if (line[0] == '+') { sscanf_s(line + 1, "%d %d %d", &g_track, &g_beaten, &g_earned); continue; }
        if (line[0] == 'N' && line[1] == '|') {
            if (char* nl = strchr(line, '\n')) *nl = 0;
            for (int i = kNewsMax - 1; i > 0; --i) memcpy(g_news[i], g_news[i - 1], sizeof(g_news[0]));
            strncpy_s(g_news[0], line + 2, _TRUNCATE); if (g_newsN < kNewsMax) ++g_newsN;
            continue;
        }
        if (line[0] == 'S' && line[1] == '|') {
            int k = 0, look = 0, lv = 0; float mx = 0; if (last && sscanf_s(line + 2, "%d %d %d %f", &k, &look, &lv, &mx) == 4 && (k == 2 || k == 3 || k == 4 || k == 6) && look >= 0 && look <= 2 && (look != LOOK_PIRATE || k == 3) && lv >= 1 && lv <= fleet::kMaxStrength && mx >= 0 && mx < 1e7f) { Cap& q = g_cap[n - 1]; q.shipCls = k; q.shipLook = look; q.shipLevel = lv; q.shipMx = mx; }
            continue;
        }
        last = false; if (n >= kCapMax) continue;
        Cap c = {}; char rest[240] = {};
        char* bar = strchr(line, '|'); if (!bar) continue;
        *bar = 0; strncpy_s(rest, bar + 1, _TRUNCATE); if (char* nl = strchr(rest, '\n')) *nl = 0;
        if (sscanf_s(line, "%d %d %d %d %d %d %d %d %d %d %f %f %u %d %d %d %d %d", &c.side, &c.strength, &c.state, &c.fights, &c.lastDelta,
                     &c.route[0], &c.route[1], &c.route[2], &c.route[3], &c.leg, &c.x, &c.y, &c.cooldownUntil, &c.grudge, &c.lastShips, &c.lastOutcome, &c.spared, &c.born) < 13) continue;
        if (c.strength < 0 || c.strength > fleet::kMaxStrength) continue;
        char* p[4] = { rest, nullptr, nullptr, nullptr };
        for (int i = 1; i < 4; ++i) { p[i] = strchr(p[i - 1], '|'); if (!p[i]) break; *p[i]++ = 0; }
        if (!p[3]) continue;
        bool ok = c.side >= 0 && c.side <= 1 && c.leg >= 0 && c.leg < 4 && c.state >= ROAMING && c.state <= RETIRED && p[0][0];
        if (c.fights < 0) c.fights = 0; if (c.spared < 0) c.spared = 0; if (c.lastShips < 0 || c.lastShips > kFoes) c.lastShips = 0; if (c.lastOutcome < 0 || c.lastOutcome > 32) c.lastOutcome = 0; if (c.cooldownUntil > g_playS + 3600) c.cooldownUntil = g_playS + 3600;
        for (int i = 0; i < 4; ++i) ok = ok && c.route[i] >= 0 && c.route[i] < kSpots;
        if (!ok) continue;
        if (!(c.x > -20000.0f && c.x < 20000.0f && c.y > -20000.0f && c.y < 20000.0f)) { c.x = kSpot[c.route[c.leg]][0]; c.y = kSpot[c.route[c.leg]][1]; }   // N29s: off the map or no number: back on the route. Leaving the captain out lost their ship and moved everyone behind them up a place
        strncpy_s(c.name, p[0], _TRUNCATE); strncpy_s(c.title, p[1], _TRUNCATE); strncpy_s(c.trait, p[2], _TRUNCATE); strncpy_s(c.note, p[3], _TRUNCATE);
        if (c.state == HUNTING) c.state = ROAMING;   // an encounter does not survive a restart
        c.used = true; c.post = -1;
        g_cap[n++] = c; last = true;
    }
    fclose(f); if (g_track < 0) g_track = -1; if (g_beaten < 0) g_beaten = 0;
    return n;
}

void EmitCap(const char* event, const Cap& c, const char* extra)
{
    int comp[4]; const int n = Compose(c.strength, LookOf(c), KnackOf(c), comp);
    char f[1024];   // N20: 512 cut the longest fleet_resolved lines (captain fields ~250 + result ~290)
    _snprintf_s(f, sizeof(f), _TRUNCATE, "\"captain\":\"%s %s\",\"side\":\"%s\",\"strength\":%d,\"flagship\":\"%s\",\"escorts\":%d,\"escort_class\":\"%s\",\"state\":%d,\"fights\":%d,\"knack\":%d,\"grudge\":%d,\"pos\":[%.0f,%.0f]%s%s",
                c.name, c.title, kSide[c.side], c.strength, ClassName(comp[0]), n - 1, n > 1 ? ClassName(comp[1]) : "", c.state, c.fights, KnackOf(c), c.grudge, c.x, c.y, extra && extra[0] ? "," : "", extra ? extra : "");
    Emit(event, "info", f);
}

// ---- the encounter ----------------------------------------------------------------------------------------------------
enum { E_IDLE = 0, E_CALL = 1, E_ACTIVE = 2, E_END = 3 };
uint64_t ObjId(uint32_t ent) { const uint32_t c = ent ? Rd32(ent + 0xC8) : 0; uint64_t id = 0; return c && Rd(c + 0xC, &id, 8) ? id : 0; }   // the ship's own id: an address goes to another ship when this one is gone
struct Ship { uint64_t obj; uint32_t ent; int cls; bool bound; bool gone; bool sunk; bool lost; bool sent; int boarded; uint32_t goneMs; float x, y; float hull, mx; };   // boarded: 1 lower wanted, 2 sent to fleet, 3 repaired, 4 captain killed
struct Friend { int cap, cls, level, look; float full; bool guard, bound, gone, sunk, sided; uint32_t ent, askedAt; float x, y, hull, mx; };   // N29i: the player's captain (cap) or the supply ship (guard) in this fight
struct Turn { bool fr; int i, cls, look; bool late; uint32_t at; };   // N29s: one ship of the queue: fr = the player's, i = its place in fr[] or ship[]; late: she did not come in time; at: when the spawner took her, on the clock comeMs
struct Enc {
    Friend fr[kFriends]; int fn; Turn q[kQueue]; int qn; bool big, noShow; uint32_t comeMs, quietAt; int settled;   // big: more than four ships may come; comeMs: time played in which ships could come
    int state; int cap; int n; int cls[kFoes]; Ship ship[kFoes]; uint32_t startS; uint32_t ms;   // ms: time played since it began (stops in pause and while loading)
    uint32_t known[256]; int knownC[256], knownOut[256]; float knownX[256], knownY[256]; int knownN; uint32_t farMs, shutMs; uint32_t world; bool test; uint32_t deckMs, deckFrom; float sx, sy, px[20], py[20]; int pn; int strength; FightLook look;   // sx, sy: where krys was when it began; px, py: their last 20 places, one a second. strength: of this fight, a place's fleet can be stronger than its captain
};
Enc g_enc = {};
volatile LONG g_reqUp = 0, g_reqDown = 0;     // game tick: wanted +1 / -1
volatile LONG g_upDone = 0;                    // 1 raised, -1 refused
volatile LONG g_gapNow = 15;                   // seconds between our waves in this fight
volatile LONG g_waveSoon = 0;                  // N28e: the running wait for the next wave still has to be cut to our own gap
volatile LONG g_unmark = 0;                    // game tick: the markers of a fight that is over
volatile LONG g_hullReq = 0;                   // game tick: refresh hulls of the fleet ships
volatile LONG g_toughReq = 0;                  // game tick: toughen bound ships not yet toughened (bit per slot)
LONG g_toughDone = 0;
volatile LONG g_deckSeen = 0;                  // N29q, game tick: the flagship is being boarded (bit 49)
// N29q: what a finished fight still owes the game: the wanted level, the ally's marker, the weather. It waits until the game's own boarding scene is over.
bool g_tail = false; DWORD g_tailAt = 0;
void Tail(bool first)
{
    if (!g_tail) return; GameNow g; const bool gn = Game_Now(&g), scene = gn ? g.boarding : !first;
    if (scene && GetTickCount() - g_tailAt < 20000) return;
    g_tail = false; if (g_upDone == 1) InterlockedExchange(&g_reqDown, 1); InterlockedExchange(&g_unmark, 1); Fx_Sky(0);
    if (GetTickCount() != g_tailAt) { char f[48]; _snprintf_s(f, sizeof(f), _TRUNCATE, "\"held_ms\":%lu", (unsigned long)(GetTickCount() - g_tailAt)); Emit("fleet_scene_over", "info", f); }
}

int Level()
{
    const uint32_t M = Hunt_FreshM();
    return M ? (int)Rd32(M + 0xBC) : -1;
}

#ifdef ALC_HOST_TEST   // work/phase7/tools/sea_sim_test.cpp drives this file without a game
struct Scan { uint32_t ent[256]; int cls[256]; float x[256], y[256]; int n; uint32_t world, pl; };
bool ScanNaval(Scan& s, float* px, float* py, float* jx, float* jy, bool* haveJ);
#else
struct Scan { uint32_t ent[256]; int cls[256]; float x[256], y[256]; int n; uint32_t world, pl; };
bool ScanNaval(Scan& s, float* px, float* py, float* jx, float* jy, bool* haveJ)
{
    s.n = 0; s.world = 0; s.pl = 0; *haveJ = false; bool hp = false;
    __try {
        uint32_t w = 0, pl = 0, mgr = 0; Game_Look(&w, &pl, &mgr);
        s.world = w;
        { float p[3]; if (pl && Rd(pl + 0x40, p, 12)) { *px = p[0]; *py = p[1]; hp = true; s.pl = pl; } }
        const uint32_t list = mgr ? Rd32(mgr + 0x3E8) : 0;
        uint16_t cnt = 0; if (mgr) Rd((uintptr_t)mgr + 0x3EE, &cnt, 2);
        for (int i = 0; i < cnt && i < 256 && list; ++i) {
            const uint32_t ent = EntityOfHc(Rd32(list + (uint32_t)i * 0xD0u));
            const int cls = ClassOf(ent);
            if (cls < 0) continue;
            float p[3]; if (!Rd(ent + 0x40, p, 12)) continue;
            s.ent[s.n] = ent; s.cls[s.n] = cls; s.x[s.n] = p[0]; s.y[s.n] = p[1]; ++s.n;
            if (cls == 7 && !*haveJ) { *jx = p[0]; *jy = p[1]; *haveJ = true; }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) { s.n = 0; return false; }
    return hp;
}
#endif

const char* Bearing(float dx, float dy)
{
    // +y north, +x east (the map's axes as the ship placements and the player use them; direction words UNVERIFIED on screen)
    static const char* k[8] = { "east", "north-east", "north", "north-west", "west", "south-west", "south", "south-east" };
    float a = atan2f(dy, dx) * 57.29578f; if (a < 0) a += 360.0f;
    return k[(int)((a + 22.5f) / 45.0f) % 8];
}

void Notice(const char* t, uint32_t color) { Ui_Notice(t, 6.0f, color); }
const char* const kGold = "#E8C878"; const char* const kRed = "#FF7A55";
void CloseEncounter();
float g_jackHull = -1;            // the Jackdaw's hull a second ago, 0..1, < 0 not read
FleetNow g_nowF = {};
#ifndef ALC_HOST_TEST
int HunterShip(uint32_t ent)      // is this ship in the game's list of hunters (S1-ships-by-role.md 1.2)? 1 yes, 0 no, -1 list not readable
{
    const uint32_t M = Hunt_FreshM(), arr = M ? Rd32(M + 0x100) : 0; uint16_t n = 0; if (!M || !Rd(M + 0x106, &n, 2) || n > 32) return -1;
    for (int i = 0; i < n && arr; ++i) { const uint32_t r = Rd32(arr + 4 * i); if (r && Rd32(r + 4) == ent) return 1; }
    return 0;
}
#else
int HunterShip(uint32_t ent) { return g_hostHunter ? g_hostHunter(ent) : -1; }
#endif
// N29n: a ship the game has unloaded leaves its address to the next one (N29-DP1: the captain's brig came where a schooner had been and was
// taken for that schooner, so nobody claimed her). A remembered ship is dropped once her class changes, she is 300 m away from one look to
// the next, or she is missing for three looks.
void Remember(Enc& e, uint32_t ent, int cls, float x, float y) { if (e.knownN >= 256) return; e.known[e.knownN] = ent; e.knownX[e.knownN] = x; e.knownY[e.knownN] = y; e.knownC[e.knownN] = cls; e.knownOut[e.knownN++] = 0; }
void ForgetGone(Enc& e, const Scan& s)
{
    if (s.n <= 0) return; int n = 0;
    for (int i = 0; i < e.knownN; ++i) {
        int k = -1; for (int j = 0; j < s.n && k < 0; ++j) if (s.ent[j] == e.known[i]) k = j;
        const int out = k < 0 ? e.knownOut[i] + 1 : 0; const float jump = k >= 0 ? hypotf(s.x[k] - e.knownX[i], s.y[k] - e.knownY[i]) : 0; const bool other = k >= 0 && (s.cls[k] != e.knownC[i] || jump > 300.0f);
        if (other) { char x[120]; _snprintf_s(x, sizeof(x), _TRUNCATE, "\"ent\":\"%08X\",\"was\":%d,\"now\":%d,\"jump_m\":%.0f", e.known[i], e.knownC[i], s.cls[k], jump); Emit("fleet_address_reused", "info", x); }
        if (other || out >= 3) continue;
        e.known[n] = e.known[i]; e.knownC[n] = e.knownC[i]; e.knownX[n] = k >= 0 ? s.x[k] : e.knownX[i]; e.knownY[n] = k >= 0 ? s.y[k] : e.knownY[i]; e.knownOut[n++] = out;
    }
    e.knownN = n;
}
uint32_t& WaitOf(uint32_t ent) { static uint32_t e[64], t[64]; static uint32_t start = 0; static int at = 0; if (start != g_enc.startS) { start = g_enc.startS; memset(e, 0, sizeof(e)); }
    for (int i = 0; i < 64; ++i) if (e[i] == ent) return t[i]; at = (at + 1) % 64; e[at] = ent; t[at] = 0; return t[at]; }
struct WarFight { bool want, hunt, spot; int strength, power, cap; float x, y; char where[40]; bool told, toldW, squad; } g_wf = {};   // the fight the war asked for, until its ships are called
int Tracked() { return g_track >= 0 ? g_track : g_wf.want && g_wf.hunt ? g_wf.cap : -1; }   // the captain krys sails to: their own choice first, else the contract's
#include "native_waters.inl"

// N28j: waters the game closes in open conflict (krys's coordinator, 2026-12-23: "area not available in open conflict - desynchronization imminent!" in a story
// fight off Havana). The game counts down in the player's CSrvDesynchronization (vt 0x02711720, in the AI's service list like the health service): list +0xB0,
// count u16 +0xB6, 56 bytes each, +0x18 = 1 while it counts (static: 0x019F8EE0, 0x019F9BF0). It says nothing before a fight, so the places are learned when it
// counts, kept in harbours.txt, and the harbour the Jackdaw was boarded in is kept clear of too.
const int kShutMax = 40;
float g_shut[kShutMax][2] = {}, g_portX = 0, g_portY = 0; int g_shutN = -1; bool g_shutNow = false, g_havePort = false;
bool DesyncCounting(uint32_t pl)
{
    uint32_t h = 0, ai = 0, arr = 0, sv = 0, vt = 0, list = 0; uint16_t n = 0, m = 0; uint8_t on = 0;
    if (!pl || !Rd(pl + 0xE8, &h, 4) || !h || !Rd(h + 0x1C, &ai, 4) || !ai || !Rd(ai + 0x70, &arr, 4) || !arr || !Rd(ai + 0x76, &n, 2) || n > 64) return false;
    for (int i = 0; i < n; ++i) if (Rd(arr + 4 * i, &sv, 4) && sv && Rd(sv, &vt, 4) && vt == 0x02711720u) {
        if (!Rd(sv + 0xB0, &list, 4) || !Rd(sv + 0xB6, &m, 2) || !list || m > 32) return false;
        for (int k = 0; k < m; ++k) if (Rd(list + 56 * k + 0x18, &on, 1) && on == 1) return true;
        return false;
    }
    return false;
}
void ShutLoad()
{
    g_shutN = 0;
    if (!g_path[0]) return;
    wchar_t p[MAX_PATH * 2 + 16]; WatersPath(p, _countof(p), L"harbours.txt"); FILE* f = nullptr; if (_wfopen_s(&f, p, L"r") || !f) return;
    char l[120]; float x, y; while (g_shutN < kShutMax && fgets(l, sizeof(l), f)) if (sscanf_s(l, "%f %f", &x, &y) == 2 && x > -9000 && x < 9000 && y > -9000 && y < 9000) { g_shut[g_shutN][0] = x; g_shut[g_shutN++][1] = y; }
    fclose(f);
}
void ShutSave()
{
    if (!g_path[0]) return;
    wchar_t p[MAX_PATH * 2 + 16], t[MAX_PATH * 2 + 16]; WatersPath(p, _countof(p), L"harbours.txt"); WatersPath(t, _countof(t), L"harbours.txt.tmp"); FILE* f = nullptr; if (_wfopen_s(&f, t, L"w") || !f) return;
    fprintf(f, "# AC4LivingCaribbean: places where the game warned of desynchronization in open conflict; no fight of the mod starts near them\n");
    for (int i = 0; i < g_shutN; ++i) fprintf(f, "%.0f %.0f\n", g_shut[i][0], g_shut[i][1]);
    const bool ok = !ferror(f); if (fclose(f) == 0 && ok) MoveFileExW(t, p, MOVEFILE_REPLACE_EXISTING);
}
void OpenLoad()
{
    g_openRead = true; int rows = 0, mine = 0; wchar_t p[MAX_PATH * 2 + 16]; WatersPath(p, _countof(p), L"open_waters.txt"); FILE* f = nullptr;
    if (g_path[0] && !_wfopen_s(&f, p, L"r") && f) { char l[80]; while (fgets(l, sizeof(l), f)) if (l[0] != '#') { g_open.Line(l); ++rows; } fclose(f); }
    else for (int i = 0; i < kPlaces; ++i) if (War_Owner(i) == WP_PLAYER) { g_open.Set((float)kPlace[i].xy[0], (float)kPlace[i].xy[1], waters::OPEN); ++mine; }   // an older career: who holds a place has sailed there
    g_openDirty = mine > 0; char x[80]; _snprintf_s(x, sizeof(x), _TRUNCATE, "\"rows\":%d,\"from_places\":%d,\"south\":%d", rows, mine, g_open.south ? 1 : 0); Emit("open_waters", "info", x);
}
void OpenSave()
{
    g_openDirty = false; if (!g_path[0]) return;
    wchar_t p[MAX_PATH * 2 + 16], t[MAX_PATH * 2 + 16]; WatersPath(p, _countof(p), L"open_waters.txt"); WatersPath(t, _countof(t), L"open_waters.txt.tmp"); FILE* f = nullptr; if (_wfopen_s(&f, t, L"w") || !f) return;
    fprintf(f, "# AC4LivingCaribbean: squares of the sea (1 km) that the game has opened to you, or keeps closed; learned while you sail\n");
    for (int n = 0; n < 2; ++n) for (int r = 0; r < waters::kN; ++r) for (int k = 0; k < waters::kN; ++k) if (g_open.c[n][r][k]) fprintf(f, "%.0f %.0f %s %s\n", waters::Map::Mid(k), waters::Map::Mid(r), n ? "north" : "south", g_open.c[n][r][k] == waters::OPEN ? "open" : "shut");
    const bool ok = !ferror(f); if (fclose(f) == 0 && ok) MoveFileExW(t, p, MOVEFILE_REPLACE_EXISTING);
}
// once a second of play. In a fight or while wanted the game also closes its harbours; that says nothing about the waters, so a countdown near a harbour does
// not count within a minute of a fight. Without one it does (N28t, run N28-O1: the closed south begins 650 m from the harbour of Great Inagua). A mission has
// bounds of its own: nothing is learned from them.
void OpenTick(float px, float py, bool counting)
{
    if (!g_openRead) OpenLoad();
    static uint32_t fightAt = 0; GameNow g; const int busy = Game_Now(&g) ? g.busy : 0; if ((busy >= 8 && busy <= 13) || g_enc.state != E_IDLE || Level() > 0) fightAt = g_playS + 1;   // Game_BusyText: 8 fight .. 13 our fleet fight
    const bool harbour = counting && InClosed(px, py, kShutM) && fightAt && g_playS + 1 - fightAt < 60, mission = busy == 5 || busy == 7;
    if (g_atSea && g_enc.state == E_IDLE && Level() <= 0 && !harbour && !mission) {
        const int was = g_open.Reach(px, py) ? 1 : 0; const bool south = g_open.south; const unsigned v0 = g_open.version;
        if (g_open.Second(px, py, counting)) { g_openDirty = true; Feature_MarkPanelDirty(); char x[110]; _snprintf_s(x, sizeof(x), _TRUNCATE, "\"shut\":%d,\"pos\":[%.0f,%.0f],\"reach_was\":%d,\"south\":%d,\"south_was\":%d", counting ? 1 : 0, px, py, was, g_open.south ? 1 : 0, south ? 1 : 0); Emit("open_waters", "info", x); }
        static bool was_ = false; const bool onset = counting && !was_; was_ = counting;
        if (counting) {   // the course that led here is called off, without a loss. What it led to lies behind the same line: it counts as closed too, also when an
            // older game had been there; a quiet visit opens it again
            auto behind = [&](float x, float y) { if (!waters::North(x, y) && (x - px) * (x - px) + (y - py) * (y - py) < 4000.0f * 4000.0f && g_open.Set(x, y, waters::SHUT)) g_openDirty = true; };
            const int T = Tracked(); float mx, my; char mt[64]; if (War_Mark(&mx, &my, mt, sizeof(mt))) behind(mx, my);
            if (T >= 0 && g_cap[T].state == ROAMING) behind(g_cap[T].x, g_cap[T].y);
            if (onset || g_open.version != v0) g_turnedBack = true;
            if (g_track >= 0 && g_cap[g_track].state == ROAMING && !Reach(g_cap[g_track].x, g_cap[g_track].y)) { char x[64]; _snprintf_s(x, sizeof(x), _TRUNCATE, "\"hunt\":%d", g_track); Emit("course_called_off", "info", x); g_track = -1; g_dirty = true; Feature_MarkPanelDirty(); Notice("Hunt ended: those waters are not open to you yet", 0x9FD0D8); }
        }
    }
    static uint32_t saved = 0; if (g_openDirty && g_playS - saved >= 10) { saved = g_playS; OpenSave(); }
}
bool NearShut(float px, float py)
{
    auto d2 = [&](float x, float y) { return (x - px) * (x - px) + (y - py) * (y - py); };
    if (g_shutNow || InClosed(px, py, kShutM) || (g_havePort && d2(g_portX, g_portY) < kShutM * kShutM)) return true;
    for (int i = 0; i < g_shutN; ++i) if (d2(g_shut[i][0], g_shut[i][1]) < kShutM * kShutM) return true;
    return false;
}
void ShutTick(uint32_t pl, float px, float py)   // once a second of play
{
    if (g_shutN < 0) ShutLoad();
    const bool now = DesyncCounting(pl); if (now != g_shutNow) { g_shutNow = now; char f[120]; _snprintf_s(f, sizeof(f), _TRUNCATE, "\"on\":%d,\"at_sea\":%d,\"pos\":[%.0f,%.0f]", now ? 1 : 0, g_atSea ? 1 : 0, px, py); Emit("closed_waters", "info", f); }
    OpenTick(px, py, now);
    if (!now || !g_atSea || g_shutN >= kShutMax || InClosed(px, py, kShutM)) return;
    for (int i = 0; i < g_shutN; ++i) if ((g_shut[i][0] - px) * (g_shut[i][0] - px) + (g_shut[i][1] - py) * (g_shut[i][1] - py) < 300.0f * 300.0f) return;
    g_shut[g_shutN][0] = px; g_shut[g_shutN++][1] = py; ShutSave();
}

// N29s: how many ships come. usual: what this captain always has (1 to 4, hunters 3). Without allies nothing changes. One more for each ally, and in the attack on a place or
// its relief, with two allies or more, one more from strength 7 and two from 10. Most are a class below the flagship, never more than two men o' war. Then the room there is.
int FoesFor(int usual, int allies, bool siege, int strength) { int n = usual + allies; if (allies >= 2 && siege) n += strength >= 10 ? 2 : strength >= 7 ? 1 : 0; return n > kFoes ? kFoes : n; }
void AddFoes(Enc& e, int want)
{
    int mow = 0; for (int i = 0; i < e.n; ++i) mow += e.cls[i] == fleet::MANOWAR; for (int i = 0; i < e.fn; ++i) mow += e.fr[i].cls == fleet::MANOWAR;
    for (int k = 1; e.n < want && e.n < kFoes; ++k) { int c = k % 3 == 0 ? e.cls[0] : fleet::ClassBelow(e.cls[0]); if (c == fleet::MANOWAR && ++mow > 2) c = fleet::FRIGATE; e.cls[e.n++] = c; }
}
void FitRoom(Enc& e, int usual, int room)   // the added escorts go first, then the longer side gives way; the flagship and the supply ship stay
{
    while (e.n + e.fn > room) { const int g = e.fn && e.fr[0].guard ? 1 : 0; if (e.n > usual) --e.n; else if (e.n > 1 && (e.n - 1 >= e.fn - g || e.fn == g)) --e.n; else if (e.fn > g) --e.fn; else break; }
}
void MakeQueue(Enc& e, const Cap& c)   // flagship, ally, escort, ally, escort ..: both sides grow together
{
    e.qn = 0; auto foe = [&](int i) { e.q[e.qn++] = Turn{ false, i, e.cls[i], LookNow(c, e.cls[i]) }; }; auto own = [&](int i) { e.q[e.qn++] = Turn{ true, i, e.fr[i].cls, e.fr[i].look }; };
    foe(0); for (int k = 0; k < kFoes; ++k) { if (k < e.fn) own(k); if (k + 1 < e.n) foe(k + 1); }
}
static_assert(kQueue <= 14 && kFoes + kFriends <= kQueue && kFoes <= 31, "the queue holds both sides, a LONG a bit for each");
void StartEncounter(int ci, const Scan& s, bool test)
{
    Cap& c = g_cap[ci];
    Enc& e = g_enc;
    e = Enc{}; g_deckSeen = 0; g_killChosen = 0; if (g_tail) { g_tailAt = GetTickCount() - 20000; Tail(false); }
    InterlockedCompareExchange(&g_gate, 0, 1);   // N29q: the models are looked up anew for every fight: the game may have moved them since
    e.cap = ci; e.test = test; e.world = s.world;
    g_toughDone = 0; InterlockedExchange(&g_toughReq, 0);
    if (g_wf.want && g_wf.cap == ci && ci != kStand) { g_wf.want = false; g_sfOn = true; }   // the captain of the contract came by themself: it is that fight
    e.strength = g_sfOn && g_wf.strength > c.strength ? g_wf.strength : c.strength;
    if (!g_sfOn) e.look = LookOf(c); else War_Look(ci, true, &e.look);
    e.n = Compose(e.strength, e.look, KnackOf(c), e.cls); if (g_sfOn && g_wf.squad && e.n > 3) e.n = 3; const bool pir = c.power == WP_PIRATES; const int usual = e.n; int others = 0, asked = 0; for (int i = 0; i < s.n; ++i) others += s.cls[i] != 7;
    if (pir && ci == kStand && e.cls[0] == 2) e.cls[0] = 3;   // the pirates' own ship is a brig
    if (War_On() && !test) {   // N29i: ships on the player's side
        if (e.look.guard) { Friend& q = e.fr[e.fn++]; q = Friend{}; q.guard = true; q.cap = -1; q.cls = 2; q.level = 1; q.look = c.side ^ 1; }
        for (int k = 0; k < e.look.allies && e.fn < kFriends; ++k) { const int a = e.look.ally[k]; if (a < 0 || a >= kCaps || a == ci || !g_cap[a].used) continue; Friend& q = e.fr[e.fn++]; q = Friend{}; const Cap& o = g_cap[a]; q.cap = a; q.level = o.strength; q.cls = OwnClass(o); q.look = o.shipCls ? o.shipLook : c.side ^ 1;   // their own ship; without one the other navy's, as before
            if (o.shipCls && o.shipMx > 0) q.full = o.shipMx * (float)fleet::HullPct(o.strength, true) / (float)fleet::HullPct(o.shipLevel, true); }   // a level more is a stronger hull, not another ship
        asked = e.fn; e.big = e.fn > 0 && Lim_Can();
        // of the passing ships two at most stay in such a fight: Blob_Tick asks for two more than ours, and the game sends the others away within ten seconds (run N29s-B1: 8 of them, then 1). Counting them all left 6 places of 14
        if (e.big) { AddFoes(e, FoesFor(usual, e.fn - (e.fr[0].guard ? 1 : 0), g_sfOn && e.look.siege, e.strength)); const int stay = others < 2 ? others : 2, room = g_most - 1 - stay; FitRoom(e, usual, room > 4 ? room : 4); }
        else { if (e.fn > 3) e.fn = 3; if (e.n > 4 - e.fn) e.n = 4 - e.fn; }   // the game keeps at most four of these ships at sea: the player's take the place of escorts
    }
    for (int i = 0; i < e.n; ++i) e.ship[i].cls = e.cls[i];
    for (int i = 0; i < s.n && i < 256; ++i) Remember(e, s.ent[i], s.cls[i], s.x[i], s.y[i]);
    e.startS = g_playS;
    c.state = HUNTING; g_dirty = true;
    // the queue for the spawner (job thread): flagship first
    MakeQueue(e, c);
#ifndef ALC_HOST_TEST
    if (g_testMix && e.n > 1 && !e.fn) e.q[1].look = c.side ^ 1;
#endif
    for (int i = 0; i < e.qn; ++i) { const Turn& t = e.q[i]; g_qArr[i] = (uint32_t)(uintptr_t)&g_arr[t.look == LOOK_PIRATE ? c.side : t.look][t.look == LOOK_PIRATE ? kPirSlot : t.cls]; g_qCls[i] = t.cls; }
    g_seaAll = g_seaPass = -1; g_seaPeak = 0; InterlockedExchange(&g_limOn, e.big ? 1 : 0);
    InterlockedExchange(&g_qTaken, 0); InterlockedExchange(&g_lastRateSet, 0);
    InterlockedExchange(&g_qN, e.qn);
    Hunt_SetFleetRate(g_gapNow = e.big ? 7 : 15);   // N29s: the game itself builds the ships of one wave in the same moment, so 7 s between waves are enough
    InterlockedExchange(&g_upDone, 0);
    InterlockedExchange(&g_reqUp, 1);
    e.state = E_CALL; Fx_Sky((e.look.night ? SKY_NIGHT : 0) | (e.look.storm ? SKY_STORM : 0));
    char x[320]; _snprintf_s(x, sizeof(x), _TRUNCATE, "\"ships\":%d,\"test\":%d,\"hunted\":%d,\"last_ships\":%d,\"last_outcome\":%d,\"usual\":%d,\"friends\":%d,\"friends_asked\":%d,\"others\":%d,\"most\":%d,\"big\":%d,\"siege\":%d", e.n, test ? 1 : 0, ci == g_track ? 1 : 0, c.lastShips, c.lastOutcome, usual, e.fn, asked, others, g_most, e.big ? 1 : 0, e.look.siege ? 1 : 0);
    EmitCap("fleet_encounter", c, x);
    { char q[400]; size_t p = 0; q[0] = 0; for (int i = 0; i < e.qn; ++i) p += _snprintf_s(q + p, sizeof(q) - p, _TRUNCATE, "%s[%d,%d,%d,%d]", i ? "," : "", e.q[i].fr ? 1 : 0, e.q[i].i, e.q[i].cls, e.q[i].look); char o[440]; _snprintf_s(o, sizeof(o), _TRUNCATE, "\"friend_i_class_look\":[%s]", q); Emit("fleet_queue", "info", o); }
    char t[190];
    if (ci == kStand || g_sfOn) _snprintf_s(t, sizeof(t), _TRUNCATE, "%s: %s, %d ship%s", g_sfOn && g_wf.squad ? "Hunters" : g_sfOn ? "Contract fight" : "Patrol", c.name, e.n, e.n > 1 ? "s" : "");
    else if (ci == g_track) _snprintf_s(t, sizeof(t), _TRUNCATE, "Target found: %s, %d ship%s", c.name, e.n, e.n > 1 ? "s" : "");
    else if (c.lastShips == 0) _snprintf_s(t, sizeof(t), _TRUNCATE, "Attack: %s, %d ship%s", c.name, e.n, e.n > 1 ? "s" : "");
    else {   // they have met before: say what changed
        if (e.n > c.lastShips) _snprintf_s(t, sizeof(t), _TRUNCATE, "%s returns: %d ships, last time %d", c.name, e.n, c.lastShips);
        else if (e.n < c.lastShips) _snprintf_s(t, sizeof(t), _TRUNCATE, "%s returns: %d ship%s", c.name, e.n, e.n > 1 ? "s" : "");
        else _snprintf_s(t, sizeof(t), _TRUNCATE, "%s returns: %d ship%s", c.name, e.n, e.n > 1 ? "s" : "");
    }
    Notice(t, 0xFF7050);
    c.lastShips = e.n;
}

// N20h: ships of a fight that is over and still afloat (a spared flagship, escorts that got away). They stay the fleet's own until they leave
// the game's list, else the navy census gives them a second captain (krys, 2026-12-22: Lusk's frigate became "Diego Thorne" a second later).
const int kPast = 32; uint32_t g_past[kPast] = {}; int g_pastAt = 0;
void PrunePast(const Scan& s) { for (uint32_t& p : g_past) { bool there = false; for (int i = 0; p && i < s.n && !there; ++i) there = s.ent[i] == p; if (!there) p = 0; } }

void CloseEncounter()   // the game side: our queue, the wave gap and the wanted level go back
{
    InterlockedExchange(&g_qN, 0); InterlockedExchange(&g_limOn, 0); Lim_Down();
    InterlockedExchange(&g_reqUp, 0);
    Hunt_SetFleetRate(0);
    if (g_enc.big) { char f[120]; _snprintf_s(f, sizeof(f), _TRUNCATE, "\"most_at_sea\":%d,\"last_all\":%d,\"last_passing\":%d,\"hunters_byte\":%d", g_seaPeak, g_seaAll, g_seaPass, g_limNow); Emit("fleet_limit_back", g_limNow == 4 ? "pass" : "fail", f); }
    for (int i = 0; i < g_enc.fn; ++i) { const Friend& q = g_enc.fr[i]; if (q.bound && !q.gone) g_past[g_pastAt++ % kPast] = q.ent; if (q.cap >= 0 && q.bound && q.sunk) War_AllyLost(q.cap); }
    for (int i = 0; i < g_enc.n; ++i) { const Ship& sh = g_enc.ship[i]; if (sh.bound && !sh.gone && sh.ent) g_past[g_pastAt++ % kPast] = sh.ent; }
    g_enc.state = E_END; g_tail = true; g_tailAt = GetTickCount(); Tail(true);
    g_stalker = -1;
    g_lastEncounterEnd = g_playS;
    g_dirty = true;
    Feature_MarkPanelDirty();
}

bool JackDown() { return g_jackHull >= 0 && g_jackHull <= 0.001f; }   // the Jackdaw has just been sunk; the world is loaded anew some seconds later
// Death, reload, fast travel or a changed world: the ships are gone without a result. Nobody wins, nobody loses.
void InterruptEncounter(const char* why)
{
    const bool asked = g_sfOn, anew = strstr(why, "world") != nullptr;   // a world loaded anew: the fight is offered again. Sailing off by fast travel is an escape
    const int how = g_jackHull >= 0 && g_jackHull <= 0.05f ? FE_LOST : anew ? FE_NOT_FOUGHT : FE_ESCAPED, who = g_enc.cap == kStand ? -1 : g_enc.cap; g_wFight = W_NONE;
    Enc& e = g_enc; Cap& c = g_cap[e.cap];
    c.state = ROAMING; c.cooldownUntil = g_playS + 300;
    strcpy_s(c.note, "fight broken off");
    char x[128]; _snprintf_s(x, sizeof(x), _TRUNCATE, "\"why\":\"%s\",\"secs\":%u", why, e.ms / 1000);
    EmitCap("fleet_interrupted", c, x);
    CloseEncounter();
    Save(); g_sfOn = false; War_OnFight(how, asked, who);
}

int g_takenAway = 0;   // the last fight: 0 = ended as it should, else the game took the flagship away: 1 + the ships krys had sunk
int EndOf(int o) { return o == fleet::EXECUTED ? FE_KILLED : o == fleet::SEIZED ? FE_JOINED : fleet::Boarded(o) ? FE_SPARED : o == fleet::FLAGSHIP_SUNK ? FE_SUNK : FE_ESCAPED; }
// N28i: what is still true after a won fight, read before the fight is closed: ships of it still afloat, and hunters (our own +1 wanted does not count)
void Aftermath(char* o, size_t cap)
{
    int up = 0; for (int i = 1; i < g_enc.n; ++i) { const Ship& h = g_enc.ship[i]; up += h.bound && !h.gone && !h.sunk && !h.boarded ? 1 : 0; }
    const int lv = Level() - (g_upDone == 1 ? 1 : 0);
    _snprintf_s(o, cap, _TRUNCATE, "%s%s", up == 0 ? "" : up == 1 ? ". Escorts left: 1" : ". Escorts left: 2 or more", lv > 0 ? ". You are still wanted" : "");
    char f[64]; _snprintf_s(f, sizeof(f), _TRUNCATE, "\"escorts_up\":%d,\"level_left\":%d", up, lv); Emit("fleet_aftermath", "info", f);
}

// The ships are gone, taken or lost. What it means for the captain is the war's decision (war.h Beat); here the money, the message and the game's side.
void EndEncounter(int outcome, const char* why)
{
    if (JackDown() && !fleet::Boarded(outcome) && outcome != fleet::FLAGSHIP_SUNK && outcome != fleet::EXECUTED) { InterruptEncounter("the Jackdaw was sunk"); return; }   // N29-AL4: the ships can be seen gone a moment before the new world is
    Enc& e = g_enc; Cap& c = g_cap[e.cap]; const bool stand = e.cap == kStand, asked = g_sfOn, patrol = g_wFight == W_PATROL;
    int lost = 0, bound = 0; for (int i = 0; i < e.n; ++i) { bound += e.ship[i].bound ? 1 : 0; if (i && (e.ship[i].sunk || e.ship[i].boarded)) ++lost; }
    const bool beaten = fleet::Boarded(outcome) || outcome == fleet::FLAGSHIP_SUNK || outcome == fleet::EXECUTED, dead = outcome == fleet::FLAGSHIP_SUNK || outcome == fleet::EXECUTED;
    const bool none = !bound || (e.noShow && !beaten) || e.ship[0].bound && e.ship[0].gone && e.ship[0].lost && !beaten;   // there was no fight to win or lose
    const int end = none ? FE_NOT_FOUGHT : EndOf(outcome), bounty = stand ? fleet::Bounty(e.strength, fleet::PLAIN, false) / 2 : BountyOf(e.cap);
    const int pay = asked || !Native_RealesOn() ? 0 : stand ? (beaten ? bounty : 100 * lost) : fleet::Payout(bounty, outcome, dead ? fleet::LOST : fleet::RETURNS, lost);   // a contract pays its own price
    if (pay > 0) { Tick_RequestMoney(pay); g_earned += pay; }
    if (beaten && !stand) ++g_beaten;
    if (!stand) { if (!none) c.fights++; c.lastOutcome = outcome; c.cooldownUntil = g_playS + (beaten ? 900 : 600); if (fleet::Boarded(outcome)) ++c.spared; }
    for (int i = 0; i < e.n; ++i) if (e.ship[i].bound && !e.ship[i].gone) { c.x = e.ship[i].x; c.y = e.ship[i].y; break; }
    char x[320]; _snprintf_s(x, sizeof(x), _TRUNCATE, "\"why\":\"%s\",\"outcome\":%d,\"end\":%d,\"asked\":%d,\"stand_in\":%d,\"escorts_sunk\":%d,\"bound\":%d,\"of\":%d,\"fight_strength\":%d,\"bounty\":%d,\"paid\":%d,\"beaten_total\":%d,\"secs\":%u,\"test\":%d",
                why, outcome, end, asked ? 1 : 0, stand ? 1 : 0, lost, bound, e.n, e.strength, bounty, pay, g_beaten, e.ms / 1000, e.test ? 1 : 0);
    EmitCap("fleet_resolved", c, x); g_takenAway = bound && none ? 1 + lost : 0;
    char t[280] = {}, n[120] = {}; bool guardLost = false; for (int i = 0; i < e.fn; ++i) guardLost |= e.fr[i].guard && e.fr[i].sunk;
    if (guardLost && !beaten) strcpy_s(t, "The supply ship was sunk");
    else if (stand) { if (beaten) _snprintf_s(t, sizeof(t), _TRUNCATE, "%s defeated: flagship %s", c.name, outcome == fleet::FLAGSHIP_SUNK ? "sunk" : "taken"); else _snprintf_s(t, sizeof(t), _TRUNCATE, bound ? "Fight broken off" : "No enemy ships came"); }
    else {
        _snprintf_s(t, sizeof(t), _TRUNCATE, outcome == fleet::EXECUTED ? "%s killed" : outcome == fleet::SEIZED ? "%s beaten: ship added to your fleet" : outcome == fleet::FLAGSHIP_SUNK ? "%s killed: flagship sunk" : fleet::Boarded(outcome) ? "%s spared" : outcome == fleet::FLED ? "You escaped from %s" : "%s has withdrawn", c.name);
        if (beaten) _snprintf_s(n, sizeof(n), _TRUNCATE, dead ? "You killed %s" : outcome == fleet::SEIZED ? "You took the ship of %s" : "You spared %s", c.name); else if (outcome == fleet::FLED) _snprintf_s(n, sizeof(n), _TRUNCATE, "You fled from %s", c.name);
    }
    if (beaten) { char m[90]; Aftermath(m, sizeof(m)); strncat_s(t, m, _TRUNCATE); }
    Notice(t, 0xFFB060);
    if (pay > 0) { _snprintf_s(t, sizeof(t), _TRUNCATE, "%s: %d R", beaten ? "Bounty" : "Escorts sunk", pay); Notice(t, 0xE8C878); }
    if (n[0]) News(n);
    if (beaten && g_track == e.cap) g_track = -1;   // the hunt is over, also when the captain is spared
    const int who = stand ? -1 : e.cap, pw = c.power, rank = e.strength / 2; CloseEncounter(); c.state = ROAMING; g_wFight = W_NONE; g_sfOn = false; Save();
    if (patrol && beaten) War_ShipTaken(pw, rank);
    War_OnFight(end, asked, who);
}

void Refuse(const char* why, uint32_t restS)   // nothing happened in the game: no change to the captain
{
    Enc& e = g_enc; Cap& c = g_cap[e.cap];
    char x[96]; _snprintf_s(x, sizeof(x), _TRUNCATE, "\"why\":\"%s\"", why); EmitCap("fleet_refused", c, x);
    InterlockedExchange(&g_qN, 0); InterlockedExchange(&g_limOn, 0); Lim_Down(); InterlockedExchange(&g_reqUp, 0); Hunt_SetFleetRate(0);
    c.state = ROAMING; c.cooldownUntil = g_playS + restS; g_wFight = W_NONE; e.state = E_IDLE; g_stalker = -1; g_dirty = true;
    const bool asked = g_sfOn; g_sfOn = false; War_OnFight(FE_NOT_FOUGHT, asked, e.cap == kStand ? -1 : e.cap);
}

// about once a second, only while the game is really running; dt = time played since the last call
void TickEncounter(const Scan& s, float px, float py, uint32_t dt)
{
    Enc& e = g_enc;
    Cap& c = g_cap[e.cap];
    char x[1700];
    e.ms += dt;
    if (e.state == E_CALL) {
        if (g_upDone == -1) { Refuse("wanted level not raised", 120); return; }
        if (g_upDone == 1) { e.state = E_ACTIVE; e.ms = 0; e.sx = px; e.sy = py; EmitCap("fleet_called", c, "\"wanted\":\"+1\""); }
        else if (e.ms > 20000) Refuse("no game tick in 20 s", 120);
        return;
    }
    if (e.state != E_ACTIVE) return;
    if (g_gate == -1) { EndEncounter(fleet::DISENGAGED, "gate refused"); return; }
    if (g_gate == 0 && e.ms > 30000) { EndEncounter(fleet::DISENGAGED, "gate not reached in 30 s"); return; }
    // stop natural hunters once our queue is spent: the longest gap (the cap of 4 holds the rest)
    if (g_qTaken >= g_qN && g_qN > 0) { Hunt_SetFleetRate(600); Lim_Down(); }
    if (g_gate == 1 && !Board_On() && !g_shutNow) e.comeMs += dt;   // while Edward is on a deck no wave comes (HoldWaves)
    // bind: a ship not seen before, of a class we asked for and not yet bound, within 2.5 km
    if (g_testWhere == 1) for (int k = 0; k < s.n; ++k) if (e.ship[0].bound && s.ent[k] == e.ship[0].ent) {   // TestCommands=1
        g_whereX = s.x[k]; g_whereY = s.y[k]; InterlockedExchange(&g_testWhere, 2);
    }
    int popped = (int)g_qTaken; if (popped > e.qn) popped = e.qn; ForgetGone(e, s);
    for (int k = 0; k < popped; ++k) if (!e.q[k].at) e.q[k].at = e.comeMs | 1;
    for (int k = 0; k < s.n; ++k) {
        const uint32_t ent = s.ent[k];
        bool seen = false;
        for (int i = 0; i < e.knownN && !seen; ++i) seen = e.known[i] == ent;
        for (int i = 0; i < e.n && !seen; ++i) seen = e.ship[i].ent == ent && !e.ship[i].gone;
        for (int i = 0; i < e.fn && !seen; ++i) seen = e.fr[i].ent == ent && !e.fr[i].gone;
        if (seen || s.cls[k] == 7) continue;
        const float d = sqrtf((s.x[k] - px) * (s.x[k] - px) + (s.y[k] - py) * (s.y[k] - py));
        int slot = -1;
        int mine = -1; const uint64_t sd = e.fn ? Fx_SideId(ent) : 0; if (e.fn && !sd && popped > 1) { uint32_t& t0 = WaitOf(ent); if (!t0) t0 = e.ms | 1; if ((int)(e.ms - t0) < 6000) continue; }   // her side can be read a moment later
        // N29s: the first ship of the queue that is still awaited, of her class and look, friend or enemy; a look that fits nobody counts only for a ship the game lists as built for us
        const int look = sd == kSideBritain ? LOOK_BRITISH : sd == kSideSpain ? LOOK_SPANISH : sd ? LOOK_PIRATE : -1; int at = -1;
        for (int pass = look < 0 ? 1 : 0; pass < 2 && at < 0; ++pass) { if (pass && look >= 0 && HunterShip(ent) != 1) break; for (int i = 0; i < popped && at < 0; ++i) { const Turn& t = e.q[i]; if (t.cls == s.cls[k] && !(t.fr ? e.fr[t.i].bound : e.ship[t.i].bound) && (pass || t.look == look)) at = i; } }
        if (at >= 0) (e.q[at].fr ? mine : slot) = e.q[at].i;
        if (mine >= 0 && d <= 2500.0f && HunterShip(ent) != 0) {
            Friend& q = e.fr[mine]; q.ent = ent; q.bound = true; q.x = s.x[k]; q.y = s.y[k]; q.hull = q.mx = -1; InterlockedExchange(&g_hullReq, 1);
            _snprintf_s(x, sizeof(x), _TRUNCATE, "\"guard\":%d,\"captain_i\":%d,\"ent\":\"%08X\",\"class\":%d,\"level\":%d,\"dist_m\":%.0f", q.guard ? 1 : 0, q.cap, ent, q.cls, q.level, d); Emit("fleet_friend_bound", "pass", x);
            char t[120]; if (q.guard) strcpy_s(t, "Protect the supply ship"); else _snprintf_s(t, sizeof(t), _TRUNCATE, "%s joins the fight: %s", g_cap[q.cap].name, ClassName(q.cls)); Notice(t, 0x8FD98F); continue;
        }
        if (mine >= 0 && d <= 2500.0f && HunterShip(ent) == 0) { uint32_t& t0 = WaitOf(ent); if (!t0) t0 = e.ms | 1; if ((int)(e.ms - t0) < 20000) continue; }   // not on the list (yet)
        if (slot >= 0 && d <= 2500.0f) {   // N28: the game's own list of hunters says which ship was built for us, so a passing ship of the same class is left alone
            const int h = HunterShip(ent); static bool worked = false; if (h == 1) worked = true;
            if (h == 0) { uint32_t& t0 = WaitOf(ent); if (!t0) t0 = e.ms | 1; if ((int)(e.ms - t0) < (worked ? 20000 : 6000)) continue; if (worked) slot = -1; }
        }
        if (slot < 0 || d > 2500.0f) {
            Remember(e, ent, s.cls[k], s.x[k], s.y[k]);   // someone else's ship: remember, never bind later
            _snprintf_s(x, sizeof(x), _TRUNCATE, "\"ent\":\"%08X\",\"class\":%d,\"dist_m\":%.0f,\"popped\":%d", ent, s.cls[k], d, popped);
            Emit("fleet_other_ship", "info", x);
            continue;
        }
        Ship& sh = e.ship[slot];
        sh.x = s.x[k]; sh.y = s.y[k]; sh.hull = -1; sh.mx = -1; sh.ent = ent; sh.obj = ObjId(ent); sh.bound = true;
        _snprintf_s(x, sizeof(x), _TRUNCATE, "\"slot\":%d,\"role\":\"%s\",\"ent\":\"%08X\",\"class\":%d,\"ship\":\"%s\",\"dist_m\":%.0f,\"bind_s\":%.1f", slot, slot ? "escort" : "flagship",
                    ent, s.cls[k], ClassName(s.cls[k]), d, e.ms / 1000.0);
        EmitCap("fleet_ship_bound", c, x);
        InterlockedOr(&g_toughReq, 1 << slot);
        if (slot == 0 && !g_sfOn) { char t[190], hull[64]; if (e.cap == kStand) _snprintf_s(hull, sizeof(hull), _TRUNCATE, "the %s", ClassName(s.cls[k])); else HullText(c, s.cls[k], hull, sizeof(hull)); _snprintf_s(t, sizeof(t), _TRUNCATE, "%s commands %s. Bounty: %d R", c.name, hull, BountyOf(e.cap)); if (!Native_RealesOn()) if (char* p = strstr(t, ". Bounty")) *p = 0; Notice(t, 0xFFE080); }
        Feature_MarkPanelDirty();
    }
    {   // N29s: nobody waits for ever for a ship the game does not build. 60 s without a new one = the rest of the queue is dropped; taken by the spawner and not seen for 45 s (the flagship 90) = she is not coming
        int have = popped; for (int k = 0; k < popped; ++k) have += (e.q[k].fr ? e.fr[e.q[k].i].bound : e.ship[e.q[k].i].bound) ? 1 : 0; if (have != e.settled) { e.settled = have; e.quietAt = e.comeMs; }
        if (popped > 0 && popped < e.qn && g_qN > popped && e.comeMs - e.quietAt > 60000) {
            InterlockedExchange(&g_qN, popped); for (LONG t; (t = g_qTaken) > g_qN;) InterlockedExchange(&g_qN, t); popped = (int)g_qTaken; for (int k = popped; k < e.qn; ++k) e.q[k].late = true; Lim_Down(); Hunt_SetFleetRate(600);
            _snprintf_s(x, sizeof(x), _TRUNCATE, "\"came\":%d,\"of\":%d,\"hunters_out\":%d,\"at_sea\":%d,\"passing\":%d", popped, e.qn, Hunt_ShipsOut(), g_seaAll, g_seaPass); Emit("fleet_queue_cut", "warn", x);
        }
        for (int k = 0; k < popped; ++k) { Turn& t = e.q[k]; if (t.late || (t.fr ? e.fr[t.i].bound : e.ship[t.i].bound) || (int)(e.comeMs - t.at) < (k ? 45000 : 90000)) continue; t.late = true; _snprintf_s(x, sizeof(x), _TRUNCATE, "\"at\":%d,\"friend\":%d,\"i\":%d,\"class\":%d,\"look\":%d", k, t.fr ? 1 : 0, t.i, t.cls, t.look); Emit("fleet_ship_late", "warn", x); }
        for (int k = 0; k < e.qn; ++k) { const Turn& t = e.q[k]; if (!t.late || (t.fr ? e.fr[t.i].bound || !e.fr[t.i].guard : e.ship[t.i].bound || t.i)) continue; e.noShow = true; EndEncounter(fleet::DISENGAGED, t.fr ? "the supply ship did not come" : "the flagship did not come"); return; }   // no fight without her: it is offered again
    }
    const int po = e.pn >= 20 ? e.pn % 20 : 0; const float ox = e.pn ? e.px[po] : px, oy = e.pn ? e.py[po] : py; e.px[e.pn % 20] = px; e.py[e.pn % 20] = py; ++e.pn;   // ox, oy: about 20 s ago
    for (int i = 0; i < e.fn; ++i) {   // the player's ships
        Friend& q = e.fr[i]; if (!q.bound || q.gone) continue; int k = -1; for (int j = 0; j < s.n; ++j) if (s.ent[j] == q.ent) { k = j; break; }
        if (k >= 0 && s.cls[k] == q.cls) { q.x = s.x[k]; q.y = s.y[k]; continue; }
        if (JackDown()) { InterruptEncounter("the Jackdaw was sunk"); return; }
        q.gone = true; if (k < 0) Remember(e, q.ent, q.cls, q.x, q.y); const float d = sqrtf((q.x - px) * (q.x - px) + (q.y - py) * (q.y - py)); q.sunk = fleet::WasSunk(q.hull, q.mx, d < 1500.0f, false);
        _snprintf_s(x, sizeof(x), _TRUNCATE, "\"guard\":%d,\"captain_i\":%d,\"last_hull\":%.0f,\"max\":%.0f,\"dist_m\":%.0f,\"sunk\":%d", q.guard ? 1 : 0, q.cap, q.hull, q.mx, d, q.sunk ? 1 : 0); Emit("fleet_friend_gone", "info", x);
        if (q.sunk && !q.guard) { char t[120]; _snprintf_s(t, sizeof(t), _TRUNCATE, "%s's ship was sunk: out of action for 30 min", g_cap[q.cap].name); Notice(t, 0xFF7A55); }
        if (q.sunk && q.guard) { EndEncounter(fleet::FLED, "supply ship sunk"); return; }
        if (!q.sunk) { char t[120]; _snprintf_s(t, sizeof(t), _TRUNCATE, "%s left the fight", q.guard ? "The supply ship" : g_cap[q.cap].name); Notice(t, 0xFFE080); }   // N29-AL3: the game can take a ship away; it does not count as sunk
    }
    // track
    int alive = 0, bound = 0; bool allFar = true;
    for (int i = 0; i < e.n; ++i) {
        Ship& sh = e.ship[i];
        if (!sh.bound) continue;
        ++bound;
        if (sh.gone) continue;
        int k = -1; for (int j = 0; j < s.n; ++j) if (s.ent[j] == sh.ent) { k = j; break; }
        const uint64_t id = k >= 0 ? ObjId(sh.ent) : 0;
        if (k < 0 || s.cls[k] != sh.cls || (id && sh.obj && id != sh.obj)) {
            sh.gone = true; sh.goneMs = e.ms; if (k < 0) Remember(e, sh.ent, sh.cls, sh.x, sh.y);
            const float d = sqrtf((sh.x - px) * (sh.x - px) + (sh.y - py) * (sh.y - py));
            sh.sunk = !sh.boarded && fleet::WasSunk(sh.hull, sh.mx, d < 1500.0f, false); 
            const float away = d > 1 ? ((px - ox) * (px - sh.x) + (py - oy) * (py - sh.y)) / d : 0, from = sqrtf((px - e.sx) * (px - e.sx) + (py - e.sy) * (py - e.sy));
            sh.lost = !sh.sunk && !sh.boarded && !(from > 1500.0f || (away > 60.0f && d > 600.0f));   // krys did not leave: the game took her away
            _snprintf_s(x, sizeof(x), _TRUNCATE, "\"slot\":%d,\"ent\":\"%08X\",\"last_hull\":%.1f,\"max\":%.1f,\"dist_m\":%.0f,\"sunk\":%d,\"boarded\":%d,\"lost\":%d,\"away\":%.0f,\"from_start\":%.0f", i, sh.ent, sh.hull, sh.mx, d, sh.sunk ? 1 : 0, sh.boarded, sh.lost ? 1 : 0, away, from);
            Emit("fleet_ship_gone", "info", x);
            continue;
        }
        sh.x = s.x[k]; sh.y = s.y[k];
        ++alive;
        const float d = sqrtf((sh.x - px) * (sh.x - px) + (sh.y - py) * (sh.y - py));
        if (d < 2500.0f) allFar = false;
    }
    static DWORD lastState = 0;
    if (GetTickCount() - lastState >= 5000) {
        lastState = GetTickCount();
        char sl[1300] = ""; size_t p = 0;
        for (int i = 0; i < e.n; ++i) p += _snprintf_s(sl + p, sizeof(sl) - p, _TRUNCATE, "%s{\"c\":%d,\"b\":%d,\"g\":%d,\"h\":%.0f,\"m\":%.0f,\"x\":%.0f,\"y\":%.0f}", i ? "," : "", e.ship[i].cls, e.ship[i].bound, e.ship[i].gone, e.ship[i].hull, e.ship[i].mx, e.ship[i].x, e.ship[i].y);
        for (int i = 0; i < e.fn; ++i) { char q[200]; _snprintf_s(q, sizeof(q), _TRUNCATE, "\"guard\":%d,\"captain_i\":%d,\"bound\":%d,\"gone\":%d,\"hull\":%.0f,\"max\":%.0f,\"x\":%.0f,\"y\":%.0f", e.fr[i].guard ? 1 : 0, e.fr[i].cap, e.fr[i].bound, e.fr[i].gone, e.fr[i].hull, e.fr[i].mx, e.fr[i].x, e.fr[i].y); Emit("fleet_friend_state", "info", q); }
        _snprintf_s(x, sizeof(x), _TRUNCATE, "\"swapped\":%ld,\"queued\":%ld,\"last_rate_set\":%ld,\"alive\":%d,\"level\":%d,\"ms\":%u,\"ships\":[%s]", g_qTaken, g_qN, g_lastRateSet, alive, Level(), e.ms, sl);
        Emit("fleet_state", "info", x);
    }
    // end conditions
    const Ship& f = e.ship[0];
    if (f.bound && f.boarded) { EndEncounter(f.boarded == 4 ? fleet::EXECUTED : (f.boarded == 2 ? fleet::SEIZED : fleet::SPARED), f.boarded == 4 ? "boarded: captain killed" : (f.boarded == 2 ? "boarded: sent to the fleet" : "boarded: spared")); return; }
    // N29q: while she is being boarded, and 10 s after (time played), nothing else ends the fight: the result is on its way, and "Kill Captain" needs the fight. 10 minutes at most.
    if (InterlockedExchange(&g_deckSeen, 0)) { if (!e.deckMs || e.ms - e.deckMs > 15000) e.deckFrom = e.ms; e.deckMs = e.ms | 1; }
    if (e.deckMs && (int)(e.ms - e.deckMs) < 10000 && e.ms - e.deckFrom < 600000) return;
    if (f.bound && f.gone && f.sunk) {   // 8 s for a boarding result that is still on its way
        if (e.ms - f.goneMs >= 8000) EndEncounter(fleet::FLAGSHIP_SUNK, "flagship sunk");
        return;
    }
    // N29-W5: the game took a sound flagship away 632 m from krys, 8 s after she came. Without her the fight can't be won and would count as krys's flight: it was no fight.
    // Only when krys really left (1500 m from the start of the fight, or sailing away from her) it is their flight.
    if (f.bound && f.gone && e.ms - f.goneMs >= 8000) { EndEncounter(f.lost ? fleet::DISENGAGED : fleet::FLED, f.lost ? "flagship taken away by the game" : "flagship out of reach"); return; }
    bool due = g_qTaken < g_qN; for (int k = 0; k < popped; ++k) due |= !e.q[k].fr && !e.q[k].late && !e.ship[e.q[k].i].bound;
    if (bound > 0 && alive == 0 && !due) { EndEncounter(fleet::DISENGAGED, "fleet gone"); return; }
    if (g_shutNow) e.shutMs += dt;   // N28j: time in closed waters does not count against the player
    if (alive > 0 && allFar && g_shutNow) {}
    else if (alive > 0 && allFar) { e.farMs += dt; if (e.farMs > 45000) { EndEncounter(fleet::FLED, "fled"); return; } }
    else e.farMs = 0;
    if (bound == 0 && e.ms > 150000 + e.shutMs) { EndEncounter(fleet::DISENGAGED, "no fleet ship bound in 150 s"); return; }
    if (e.test && e.ms > 180000) { EndEncounter(fleet::DISENGAGED, "test time limit"); return; }   // FleetTest=1 only
    if (e.ms > 900000 + e.shutMs) { EndEncounter(fleet::DISENGAGED, "15 min"); return; }
}

// a fight would start here if the harbour did not hold it back: the war's own, or the hunted captain within reach
bool TrackNear(float px, float py) { const int T = Tracked(); return T >= 0 && g_cap[T].used && g_cap[T].state == ROAMING && (g_cap[T].x - px) * (g_cap[T].x - px) + (g_cap[T].y - py) * (g_cap[T].y - py) < 1500.0f * 1500.0f; }
bool WarFar(float px, float py) { return g_wf.want && g_wf.spot && (g_wf.x - px) * (g_wf.x - px) + (g_wf.y - py) * (g_wf.y - py) > 2500.0f * 2500.0f; }   // krys has left the place the fight is for
// the nearest open water in which the fight may start: no harbour within 800 m, no land, open to krys, and still near the fight's spot
bool OpenSpot(float px, float py, float* ox, float* oy)
{
    static float kx = 0, ky = 0; static uint32_t at = 0; if (at && g_playS - at < 20 && !NearShut(kx, ky) && !WarFar(kx, ky) && (kx - px) * (kx - px) + (ky - py) * (ky - py) > 150.0f * 150.0f) { *ox = kx; *oy = ky; return true; }   // stays put for a while
    for (float d = 300; d <= 3300; d += 150) for (int k = 0; k < 24; ++k) {
        const float a = k * 0.2618f, dx = cosf(a), dy = sinf(a), x = px + d * dx, y = py + d * dy; if (NearShut(x, y) || WarFar(x, y) || !Reach(x, y) || Sea_Land(x, y)) continue;
        bool dry = false; for (float q = 100; q < d && !dry; q += 100) dry = Sea_Land(px + q * dx, py + q * dy); if (dry) continue;
        kx = x; ky = y; at = g_playS; *ox = x; *oy = y; return true;
    }
    return false;
}
bool FightDue(float px, float py) { return (g_wf.want && !g_wf.hunt && !WarFar(px, py)) || TrackNear(px, py); }
// The fight waits for a free sea: no harbour, no mission, below wanted level 4, near its place or its captain. True = it began.
bool WarFightTick(const Scan& s, float px, float py, int lv, bool busy)
{
    if (!g_wf.want || g_gate == -1 || g_enc.state != E_IDLE || !g_atSea || (g_wf.hunt ? !TrackNear(px, py) || Tracked() != g_wf.cap : WarFar(px, py))) return false;
    if (busy) { if (!g_wf.told && NearShut(px, py)) { g_wf.told = true; Emit("war_fight_waits", "info", "\"why\":\"near a harbour\""); Notice("The fight starts in open water, clear of the harbour", 0xE8C878); } return false; }
    if (g_wf.squad && (Hunt_ShipsOut() >= 4 || War_NearGuns(px, py))) return false;   // hunters wait until krys is clear of a hostile fort
    if (lv > 3) { if (!g_wf.toldW) { g_wf.toldW = true; Emit("war_fight_waits", "info", "\"why\":\"wanted\""); Notice("The fight starts when your wanted level is below 4", 0xFFE080); } return false; }
    const int ci = g_wf.cap; const bool cap = ci >= 0 && g_cap[ci].used && g_cap[ci].state == ROAMING; g_wf.want = false; g_sfOn = true; g_wFight = W_JOB;
    if (cap) { g_cap[ci].x = px; g_cap[ci].y = py; g_cap[ci].cooldownUntil = 0; } else StandIn(g_wf.power, g_wf.strength, g_wf.squad ? (g_wf.power == WP_SPAIN ? "Spanish hunters" : g_wf.power == WP_BRITAIN ? "British hunters" : "Pirate hunters") : g_wf.power == WP_SPAIN ? "Spanish warships" : g_wf.power == WP_BRITAIN ? "British warships" : "Pirate ships");
    StartEncounter(cap ? ci : kStand, s, false); return true;
}

bool OnGuard(const Cap& c) { if (c.post < 0) return false; const float x = c.x - (float)kPlace[c.post].xy[0], y = c.y - (float)kPlace[c.post].xy[1]; return x * x + y * y <= 1500.0f * 1500.0f; }
void AdvanceSim(uint32_t dtMs)
{
    for (int i = 0; i < kCaps; ++i) {
        Cap& c = g_cap[i];
        if (!c.used || c.state != ROAMING) continue;
        float step = (i == Tracked() ? 2.0f : 4.0f) * (float)dtMs / 1000.0f;   // a hunted captain dawdles, so the Jackdaw can catch up
        // N29-W4: a hunted captain got a post at the other end of the map in the middle of the hunt and was there at once (3.5 km became 15 km). They take it up after the hunt
        if (c.post >= 0 && (i != Tracked() || OnGuard(c))) {   // on guard: sails to and fro within 700 m of the place
            const float cx = (float)kPlace[c.post].xy[0], cy = (float)kPlace[c.post].xy[1], a = (float)((g_playS / 60 + i * 7) % 12) * 0.5236f, tx = cx + 700.0f * cosf(a), ty = cy + 700.0f * sinf(a), dx = tx - c.x, dy = ty - c.y, d = sqrtf(dx * dx + dy * dy);
            if ((c.x - cx) * (c.x - cx) + (c.y - cy) * (c.y - cy) > 1500.0f * 1500.0f || d <= step) { c.x = tx; c.y = ty; } else { c.x += dx / d * step; c.y += dy / d * step; }
            continue;
        }
        if (i == Tracked()) { const float* to = RouteSpot(c.route[c.leg]); const float dx = to[0] - c.x, dy = to[1] - c.y, d = sqrtf(dx * dx + dy * dy); if (d > step && !Reach(c.x + dx / d * 400.0f, c.y + dy / d * 400.0f)) { c.leg = (c.leg + 1) % 4; continue; } }   // not out of the waters open to krys
        if (i == g_stalker && g_haveSea) {   // sails for krys, faster than the rest
            const float dx = g_seaX - c.x, dy = g_seaY - c.y, d = sqrtf(dx * dx + dy * dy); step *= 2.25f;
            if (d > 800.0f) { c.x += dx / d * step; c.y += dy / d * step; }
            continue;
        }
        for (int guard = 0; guard < 4 && step > 0; ++guard) {
            const float* to = RouteSpot(c.route[c.leg]);
            const float dx = to[0] - c.x, dy = to[1] - c.y, d = sqrtf(dx * dx + dy * dy);
            if (d <= step) { c.x = to[0]; c.y = to[1]; step -= d; c.leg = (c.leg + 1) % 4; }
            else { c.x += dx / d * step; c.y += dy / d * step; step = 0; }
        }
    }
}

// One captain at a time comes looking for krys: sworn revenge first, then the ones who do it by nature.
void PickStalker()
{
    if (g_stalker >= 0 && (!g_cap[g_stalker].used || g_cap[g_stalker].state != ROAMING)) g_stalker = -1;
    if (g_stalker >= 0 || !g_atSea || g_playS - g_lastEncounterEnd < 600) return;
    int best = -1; float bk = 1e9f;
    for (int i = 0; i < kCaps; ++i) {
        const Cap& c = g_cap[i];
        if (!c.used || c.state != ROAMING || War_Truce(c.power) || g_playS < c.cooldownUntil || i == Tracked() || c.post >= 0 || War_Target(i)) continue;
        if (!c.grudge && !(KnackOf(c) == fleet::HUNTER && c.strength <= fleet::AmbushCap(g_beaten))) continue;
        const float dx = c.x - g_seaX, dy = c.y - g_seaY, k = sqrtf(dx * dx + dy * dy) + (c.grudge ? 0.0f : 6000.0f);
        if (k < bk && k < 12000.0f) { bk = k; best = i; }
    }
    if (best < 0) return;
    g_stalker = best;
    EmitCap("fleet_stalker", g_cap[best], nullptr);
    char n[120]; _snprintf_s(n, sizeof(n), _TRUNCATE, "%s is hunting you", g_cap[best].name); News(n);
    char t[150]; _snprintf_s(t, sizeof(t), _TRUNCATE, "News: %s", n); Notice(t, 0xFF9A70);
}

} // namespace

// ---- exports ----------------------------------------------------------------------------------------------------------
bool g_fleetsOn = false;
int Fleet_Install(int seed, int test, bool overlayOk, int captains, int pirate, int gapS)
{
    g_gapS = gapS;
    g_pirate = pirate;
    g_seed = (uint32_t)seed ^ 0xF1EE7u; g_test = test; g_ovl = overlayOk;
    kCaps = captains < 6 ? 6 : (captains > kCapMax ? kCapMax : captains);
    if (g_cfg.statePathW[0]) {
        wcscpy_s(g_path, g_cfg.statePathW);
        if (wchar_t* s = wcsrchr(g_path, L'\\')) wcscpy_s(s + 1, MAX_PATH * 2 - (s + 1 - g_path), L"fleets.txt");
        else g_path[0] = 0;
    }
    const int n = Load();
    int made = 0;
    for (int i = 0; i < kCaps; ++i) if (!g_cap[i].used) { NewCaptain(g_cap[i], 1 + (int)(Mix(g_seed + i * 31u) % 9)); ++made; }   // 1..9: a lone schooner to frigates with escorts
    if (test) { g_cap[0].strength = 7; g_cap[0].state = ROAMING; g_cap[0].cooldownUntil = 0; g_track = -1; }
    if (g_track >= (n > kCaps ? n : kCaps) || (g_track >= 0 && g_cap[g_track].state == RETIRED)) g_track = -1;
    g_loaded = n;
    if (n > kCaps && g_path[0]) {   // N29s: a save with more captains: both files are kept as they were before anything is written (Fleet_Thin does the rest)
        const wchar_t* two[2][2] = { { L"war.txt", L"war-30.txt" }, { L"fleets.txt", L"fleets-30.txt" } }; int ok = 0;
        for (auto& w : two) { wchar_t a[MAX_PATH * 2 + 16], b[MAX_PATH * 2 + 16]; WatersPath(a, _countof(a), w[0]); WatersPath(b, _countof(b), w[1]); ok = ok * 2 + (CopyFileW(a, b, 1) ? 1 : 0); }
        char x[80]; _snprintf_s(x, sizeof(x), _TRUNCATE, "\"captains\":%d,\"now\":%d,\"copies\":%d", n, kCaps, ok); Emit("fleets_thin_backup", "info", x);
    }
    Save();
    char f[96]; _snprintf_s(f, sizeof(f), _TRUNCATE, "\"loaded\":%d,\"made\":%d,\"test\":%d,\"play_s\":%u", n, made, test, g_playS);
    Emit("fleets_loaded", "info", f);
    for (const Cap& c : g_cap) if (c.used) EmitCap("fleet_captain", c, nullptr);
    return 1;
}

// spawner job thread (native_return.cpp OnSel, caller 0x013CE410 only): our next tag array, or 0
uint32_t Fleet_TakeSwap(int* cls)
{
    if (g_gate != 1) return 0;
    for (;;) {
        const LONG t = g_qTaken;
        if (t >= g_qN) { if (g_limNow != 4) Lim_Down(); return 0; }
#ifndef ALC_HOST_TEST
        const uint32_t arr = g_qArr[t], data = arr ? Rd32(arr) : 0, entry = data ? Rd32(data) : 0, key = entry ? Rd32(entry) : 0; bool known = key == kPirBrig;   // N29q: still one of our models?
        for (int sd = 0; sd < 2; ++sd) for (int c = 1; c < 7; ++c) known |= key && kKey[sd][c] == key;
        if (!known) { InterlockedCompareExchange(&g_gate, 0, 1); return 0; }   // the game tick looks them up again
#endif
        if (InterlockedCompareExchange(&g_qTaken, t + 1, t) == t) {
            InterlockedIncrement(&g_swaps); *cls = g_qCls[t];
            if (t + 1 >= g_qN) {   // last one: the re-arm right after this loop (0x013CE47F..496) reads the gap from S=[M+0x10C] via 0x01238FF0,
                                   // so set it there now (setter 0x01238FB0: byte +0x178 = 1, float +0x9C) - no stray natural wave 15 s later (N19-F4)
                Lim_Down();   // N29s: and the game's own four hunters, before the loop looks at the number again
                const uint32_t M = Hunt_FreshM(), S = M ? Rd32(M + 0x10C) : 0;
                if (S) { Hunt_NoteTickRate(600); __try { ((void(__thiscall*)(uint32_t, float))0x01238FB0u)(S, 600.0f); InterlockedExchange(&g_lastRateSet, 1); } __except (Own_Fault(GetExceptionInformation(), "wave gap")) { InterlockedExchange(&g_lastRateSet, -1); } }
            }
            else if (g_limOn) Lim_Up();
            return g_qArr[t];
        }
    }
}
void Fleet_SetMost(int n) { g_most = n < 4 ? 4 : n > 15 ? 15 : n; }
void Fleet_Stop() { InterlockedExchange(&g_limOn, 0); Lim_Down(); }   // the module goes: the game's own number back
// N29s: the war has thinned a save with more captains: old[new slot] = the slot in fleets.txt. True = the list has kCaps captains now and is on the disk (or was already)
bool Fleet_Thin(const int* old, int n)
{
    if (g_loaded <= kCaps) return true;
    static Cap t[kCapMax]; int track = -1; for (int i = 0; i < kCapMax; ++i) t[i] = Cap{};
    for (int i = 0; i < kCaps && i < n; ++i) if (old[i] >= 0 && old[i] < g_loaded) { t[i] = g_cap[old[i]]; if (old[i] == g_track) track = i; }
    for (int i = 0; i < kCapMax; ++i) g_cap[i] = t[i]; for (int i = 0; i < kCaps; ++i) if (!g_cap[i].used) NewCaptain(g_cap[i], 1 + (int)(Mix(g_seed + i * 31u) % 9));
    char x[96]; _snprintf_s(x, sizeof(x), _TRUNCATE, "\"from\":%d,\"to\":%d,\"hunt_was\":%d,\"hunt\":%d", g_loaded, kCaps, g_track, track); g_track = track; g_stalker = -1; g_dirty = true; Save();
    if (g_dirty && g_path[0]) { Emit("fleets_thinned", "fail", x); return false; } g_loaded = kCaps; Emit("fleets_thinned", "pass", x); return true;
}
void Fleet_ShipOf(int i, char* out, size_t n) { out[0] = 0; if (i >= 0 && i < kCaps && g_cap[i].used) OwnShipText(g_cap[i], out, n); }
bool Fleet_ThinOwn()   // no war.txt to say who stays: the player's own first, then the rivals, then the strongest
{
    if (g_loaded <= kCaps) return true; bool in[kCapMax] = {}; auto rank = [](const Cap& c) { return (Sworn(c) ? 100000 : 0) + (c.grudge ? 10000 : 0) + (c.state == RETIRED && !Sworn(c) ? 0 : 1000) + c.strength; };
    for (int k = 0; k < kCaps; ++k) { int b = -1; for (int i = 0; i < g_loaded; ++i) if (!in[i] && (b < 0 || rank(g_cap[i]) > rank(g_cap[b]))) b = i; in[b] = true; }
    int old[kCapMax], n = 0; for (int i = 0; i < g_loaded; ++i) if (in[i]) old[n++] = i; return Fleet_Thin(old, n);
}
bool Fleet_Active() { return g_enc.state == E_CALL || g_enc.state == E_ACTIVE; }
bool Fleet_Owns(uint32_t ent)
{
    if (!ent) return false;
    for (const uint32_t p : g_past) if (p == ent) return true;
    if (!Fleet_Active()) return false;
    for (int i = 0; i < g_enc.n; ++i) if (g_enc.ship[i].ent == ent) return true;
    for (int i = 0; i < g_enc.fn; ++i) if (g_enc.fr[i].ent == ent) return true;
    return false;
}
// The boarding choice. The game's choice page (menuDecisionPopup, our copy) asks ALC_BOARD when it opens. The answer is empty unless the ship being
// boarded is the flagship of the captain krys fights: then the menu stays the game's own. Lines: "<K|1|2|3>~<text>": K our new option, 1 fleet,
// 2 wanted, 3 repair (the page's own description types). "alc_kill_1" / "alc_kill_0" comes just before the game's own selectChoice.
void Fleet_KillChosen(bool on) { InterlockedExchange(&g_killChosen, on ? 1 : 0); }
uint32_t Naval_BoardedShip();   // the other ship of the boarding whose choices the game built last, 0 = none in the last 2 minutes
bool Fleet_BoardText(char* out, size_t cap)
{
    out[0] = 0;
    const Enc& e = g_enc; const uint32_t ent = Naval_BoardedShip();
    if (e.cap == kStand || e.state != E_ACTIVE || !ent || !e.ship[0].bound || e.ship[0].boarded || e.ship[0].ent != ent) return false;
    const Cap& c = g_cap[e.cap]; const int b = BountyOf(e.cap), q = fleet::Payout(b, fleet::SPARED, fleet::RETURNS, 0); const bool pay = Native_RealesOn() && !g_sfOn;
    char full[24] = "", part[24] = ""; if (pay) { _snprintf_s(full, sizeof(full), _TRUNCATE, "%d R. ", b); _snprintf_s(part, sizeof(part), _TRUNCATE, "%d R. ", q); }
    char add[120]; const int room = War_Room();   // -1: no war, 0: every place for a captain is taken
    _snprintf_s(add, sizeof(add), _TRUNCATE, room > 0 ? "%s joins you with this ship." : room == 0 ? "No room for another captain: %s goes free." : "%s is spared: returns later or joins you.", c.name);
    _snprintf_s(out, cap, _TRUNCATE,
        "K~%s%s is killed. A new captain follows later.\n1~%sYou keep the ship. %s\n2~%sYour wanted level drops. %s is spared: returns later or joins you.\n3~%sThe Jackdaw is repaired. %s is spared: returns later or joins you.",
        full, c.name, part, add, part, c.name, part, c.name);
    return true;
}

// worker (Naval_Drain, every loop): a boarding outcome on one of the fleet's ships
void Fleet_OnBoarding(uint32_t other, uint32_t own, const char* token, uint64_t obj = 0)
{
    if (!Fleet_Active()) return;
    const uint32_t ent = Fleet_Owns(other) ? other : (Fleet_Owns(own) ? own : 0);
    for (int i = 0; ent && i < g_enc.n; ++i) if (g_enc.ship[i].ent == ent && !g_enc.ship[i].boarded && (ent != other || !obj || !g_enc.ship[i].obj || g_enc.ship[i].obj == obj)) {
        const bool kill = i == 0 && InterlockedExchange(&g_killChosen, 0) != 0;
        g_enc.ship[i].boarded = kill ? 4 : (!strcmp(token, "Seize") ? 2 : (!strcmp(token, "Sink") ? 3 : 1));
        char f[260]; Cap& c = g_cap[g_enc.cap]; const Ship& sh = g_enc.ship[i]; const bool add = sh.boarded == 2 && i == 0 && g_enc.cap != kStand;
        if (add && (sh.cls == 2 || sh.cls == 3 || sh.cls == 4 || sh.cls == 6)) { c.shipCls = sh.cls; c.shipLook = LookNow(c, sh.cls); c.shipLevel = g_enc.strength < 1 ? 1 : g_enc.strength; c.shipMx = sh.mx > 0 ? sh.mx : 0; g_dirty = true; }   // N29s: before the game takes her away. Kept while this captain is the player's (Fleet_Set)
        _snprintf_s(f, sizeof(f), _TRUNCATE, "\"slot\":%d,\"token\":\"%s\",\"kill\":%d,\"row\":\"%s\",\"captain_i\":%d,\"class\":%d,\"look\":%d,\"full_hull\":%.0f,\"ship_kept\":%d", i, token, kill ? 1 : 0, kill ? "Kill Captain" : sh.boarded == 2 ? "Add to Fleet" : sh.boarded == 3 ? "Repair the Jackdaw" : "Lower wanted level", g_enc.cap == kStand ? -1 : g_enc.cap, sh.cls, LookNow(c, sh.cls), sh.mx, add && c.shipCls ? 1 : 0); Emit("fleet_boarded", "info", f);
    }
}

// game tick: wanted up/down, the gate, hulls, toughening
extern volatile LONG g_testHull;
bool Fleet_Active();
extern volatile LONG g_jobWanted;
bool Fleet_Want() { return Blob_Want() || g_unmark || g_jobWanted || g_testHull || g_testWhere == 2 || (g_gate == 0 && Fleet_Active() && g_upDone == 1) || g_reqUp || g_reqDown || g_waveSoon || g_hullReq || g_toughReq; }
static uint32_t Model(uint32_t reg, uint32_t key)   // the game's registry; it answers from a table it has already built (reg+0x18 is checked first)
{
    __try { return ((uint32_t(__thiscall*)(uint32_t, uint32_t))0x00717C30)(reg, key); } __except (Own_Fault(GetExceptionInformation(), "ship model")) { return 0; }
}
void Fleet_GameTick(uint32_t player)
{
    char f[512]; if (Blob_Want()) Blob_Tick(g_limOn || Fleet_Active() || g_tail);
    if (g_gate == 0 && g_upDone == 1 && Fleet_Active() && !g_reqDown) {   // the spawner runs only while wanted: after our +1 (N19-F1)
        static DWORD last = 0;
        if (GetTickCount() - last < 2000) return;
        last = GetTickCount();
        const uint32_t reg = Rd32(0x02AC2704u);
        const uint32_t M = Hunt_FreshM();
        if (!reg || !Rd32(reg + 0x18) || !M || Level() < 1) return;   // the spawner runs only while wanted: tried after our wanted +1
        // the models
        int found = 0; char miss[160] = ""; size_t mp = 0;
        for (int sd = 0; sd < 2; ++sd) for (int c = 1; c < 7; ++c) {
            if (!kKey[sd][c]) continue;
            uint32_t ent = 0;
            ent = Model(reg, kKey[sd][c]);
            if (ent && Rd32(ent) == kKey[sd][c]) {
                g_entry[sd][c] = ent; g_arrData[sd][c] = ent;
                g_arr[sd][c].data = (uint32_t)(uintptr_t)&g_arrData[sd][c]; g_arr[sd][c].cap = 1; g_arr[sd][c].count = 1; ++found;
            } else mp += _snprintf_s(miss + mp, sizeof(miss) - mp, _TRUNCATE, "%s%08X", mp ? "," : "", kKey[sd][c]);
        }
        // the format, from the game's own lists: every element of every level, first tag pointer -> key -> registry
        const uint32_t S = Rd32(M + 0x10C), arr = S ? Rd32(S + 0xA0) : 0;
        uint16_t levels = 0; if (S) Rd(S + 0xA6, &levels, 2);
        int els = 0, fmtOk = 0; char keys[300] = ""; size_t kp = 0;
        for (int L = 0; L < levels && L < 8 && arr; ++L) {
            const uint32_t entry = Rd32(arr + L * 4);
            uint16_t n = 0; const uint32_t ea = entry ? Rd32(entry + 8) : 0; if (entry) Rd(entry + 0x0E, &n, 2);
            for (int i = 0; i < n && i < 8 && ea; ++i) {
                const uint32_t el = Rd32(ea + i * 4), src = el ? el + 4 : 0, data = src ? Rd32(src) : 0;
                uint16_t cnt = 0; if (src) Rd(src + 6, &cnt, 2);
                ++els;
                for (int t = 0; t < cnt && t < 4 && data; ++t) {
                    const uint32_t tp = Rd32(data + t * 4), key = tp ? Rd32(tp) : 0;
                    uint32_t back = 0;
                    if (key) { back = Model(reg, key); }
                    if (t == 0 && back && back == tp) ++fmtOk;
                    kp += _snprintf_s(keys + kp, sizeof(keys) - kp, _TRUNCATE, "%sL%d.%d.%d:%08X%s", kp ? "," : "", L + 1, i, t, key, back == tp && back ? "" : "!");
                }
            }
        }
        uint32_t pir = 0;
        pir = Model(reg, kPirBrig);
        for (int sd = 0; sd < 2; ++sd) {   // N28: the pirates' brig in its own slot; the crown's own brig when the game does not know it here
            g_arrData[sd][kPirSlot] = pir && Rd32(pir) == kPirBrig ? pir : g_arrData[sd][3];
            g_arr[sd][kPirSlot].data = (uint32_t)(uintptr_t)&g_arrData[sd][kPirSlot]; g_arr[sd][kPirSlot].cap = 1; g_arr[sd][kPirSlot].count = 1;
        }
        const bool pass = found == 10 && els > 0 && fmtOk == els;
        g_pirOn = (pir && Rd32(pir) == kPirBrig) ? 1 : 0;
        g_gate = pass ? 1 : g_gatePassed ? 0 : -1; if (pass) g_gatePassed = true;   // N29q: worked before and not now: tried again, this fight ends after 30 s
        _snprintf_s(f, sizeof(f), _TRUNCATE, "\"models\":%d,\"missing\":\"%s\",\"elements\":%d,\"format_ok\":%d,\"keys\":\"%s\",\"registry\":\"%08X\",\"pirate\":%d,\"pirate_brig\":%d", found, miss, els, fmtOk, keys, reg, g_pirate, g_pirOn);
        Emit("fleet_gate", pass ? "pass" : "fail", f);
        // read-only: is the pirate-fleet tag of the mission placement known to the registry here? (livery question)
        const uint32_t pk[3] = { 0xBE1F36A1u, 0x94BE67FEu, 0x43C72EF9u };
        char pf[96] = ""; size_t pp = 0;
        for (uint32_t k : pk) { uint32_t en = 0; en = Model(reg, k);
            pp += _snprintf_s(pf + pp, sizeof(pf) - pp, _TRUNCATE, "%s\"%08X\":%d", pp ? "," : "", k, en ? 1 : 0); }
        _snprintf_s(f, sizeof(f), _TRUNCATE, "\"pfleet_tags_in_registry\":{%s}", pf);
        Emit("fleet_pirate_tags", "info", f);
        return;
    }
    if (InterlockedExchange(&g_reqUp, 0)) {
        int r = 0; bool ok = true;
        __try { r = ((int(__cdecl*)(int, int))0x01398990u)(1, (int)player); } __except (Own_Fault(GetExceptionInformation(), "wanted up")) { ok = false; }
        InterlockedExchange(&g_upDone, ok ? 1 : -1); if (ok) InterlockedExchange(&g_waveSoon, 1);
        _snprintf_s(f, sizeof(f), _TRUNCATE, "\"dir\":\"up\",\"ret\":%d,\"ok\":%d", r, ok ? 1 : 0);
        Emit("fleet_wanted", ok ? "pass" : "fail", f);
    }
    if (g_waveSoon) {   // N28e: the game takes a new gap only when a wave sails. Wanted before the fight = its old wait (up to 500 s) runs on and our ships
        // never come (N28-S1). So cut the wait to our 15 s with the game's own setter 0x00408D70(timer N+0x260, seconds), as it does at 0x013CE496.
        const uint32_t M = Hunt_FreshM(), N = M ? Rd32(M + 0x10C) : 0, T = N ? N + 0x260 : 0, clk = T ? Rd32(T + 0x1C) : 0; uint8_t on = 0; uint64_t due = 0, held = 0, now = 0;
        if (!Fleet_Active() || g_qTaken > 0) InterlockedExchange(&g_waveSoon, 0);
        else if (clk && Level() >= 1 && Rd(T + 0x18, &on, 1) && on && Rd(T + 8, &due, 8) && Rd(T + 0x10, &held, 8) && held == 0 && Rd(clk, &now, 8)) {
            const double left = due > now ? (double)(due - now) / 30000.0 : 0; bool ok = true;
            const double gap = (double)g_gapNow; if (left > gap) { __try { ((void(__thiscall*)(uint32_t, float))0x00408D70u)(T, (float)gap); } __except (Own_Fault(GetExceptionInformation(), "wave wait")) { ok = false; } }
            InterlockedExchange(&g_waveSoon, 0);
            _snprintf_s(f, sizeof(f), _TRUNCATE, "\"left_s\":%.1f,\"cut\":%d", left, left > gap ? 1 : 0); Emit("fleet_wave_wait", ok ? "pass" : "fail", f);
        }
    }
    if (LONG sw = g_jobWanted > 0 && g_atSea && NearShut(g_seaX, g_seaY) ? 0 : g_jobWanted) {   // N28: one step a tick, up to level 4, down to 0
        const int up = sw > 0 ? 1 : -1, lv = Level(); int r = 0; bool ok = true;
        if (up > 0 ? lv < 4 : lv >= 1) { __try { r = ((int(__cdecl*)(int, int))(up > 0 ? 0x01398990u : 0x013989B0u))(1, (int)player); } __except (Own_Fault(GetExceptionInformation(), "wanted level")) { ok = false; } InterlockedExchangeAdd(&g_jobWanted, -up); }
        else InterlockedExchangeAdd(&g_jobWanted, -sw);
        _snprintf_s(f, sizeof(f), _TRUNCATE, "\"dir\":\"%s\",\"level_before\":%d,\"ret\":%d,\"ok\":%d,\"by\":\"test\"", up > 0 ? "up" : "down", lv, r, ok ? 1 : 0); Emit("fleet_wanted", ok ? "pass" : "fail", f);
    }
    if (InterlockedExchange(&g_reqDown, 0)) {
        const int lv = Level();
        int r = 0; bool ok = true;
        if (lv >= 1) { __try { r = ((int(__cdecl*)(int, int))0x013989B0u)(1, (int)player); } __except (Own_Fault(GetExceptionInformation(), "wanted level")) { ok = false; } }
        _snprintf_s(f, sizeof(f), _TRUNCATE, "\"dir\":\"down\",\"level_before\":%d,\"ret\":%d,\"ok\":%d,\"called\":%d", lv, r, ok ? 1 : 0, lv >= 1 ? 1 : 0);
        Emit("fleet_wanted", ok ? "pass" : "fail", f);
        InterlockedExchange(&g_upDone, 0);
    }
    if (const LONG th = InterlockedExchange(&g_testHull, 0)) {   // TestCommands=1: a real sinking through the engine's own hull setter
        const Ship& sh = g_enc.ship[((th >> 16) - 1) % kFoes]; const int pm = (int)(th & 0xFFFF);
        uint32_t gcl = 0;
        if (sh.bound && !sh.gone && ClassOf(sh.ent) == sh.cls) gcl = Ship_Gcl(sh.ent, true);
        float mx = -1, h0 = -1, h1 = -1;
        if (gcl && Rd32(gcl) == 0x026A34E8u && Rd(gcl + 0xB4, &mx, 4) && Rd(gcl + 0xD0, &h0, 4)) { ((void(__thiscall*)(void*, float))0x01225A10)((void*)(uintptr_t)gcl, mx * (float)pm / 1000.0f); Rd(gcl + 0xD0, &h1, 4); }
        _snprintf_s(f, sizeof(f), _TRUNCATE, "\"slot\":%ld,\"pm\":%d,\"max\":%.1f,\"hull_before\":%.1f,\"hull_after\":%.1f", (th >> 16) - 1, pm, mx, h0, h1); Emit("fleet_test_hull", "info", f);
    }
    if (g_testWhere == 2) {   // TestCommands=1: the flagship's place, hull and state bits (GcLShip+0x40: 95 crippled, 94 sinking, 93 sunk, 49 boarded; co-op project, live)
        const Ship& sh = g_enc.ship[0]; uint32_t gcl = 0, bm = 0, w[4] = {}; float mx = -1, h = -1;
        if (sh.bound && !sh.gone && ClassOf(sh.ent) == sh.cls) gcl = Ship_Gcl(sh.ent, true);
        if (gcl && Rd32(gcl) == 0x026A34E8u) { Rd(gcl + 0xB4, &mx, 4); Rd(gcl + 0xD0, &h, 4); bm = Rd32(gcl + 0x40); if (bm) Rd(bm, w, 16); }
        auto bit = [&](int b) { return (int)((w[b >> 5] >> (b & 31)) & 1); };
        _snprintf_s(f, sizeof(f), _TRUNCATE, "\"x\":%.1f,\"y\":%.1f,\"hull\":%.1f,\"max\":%.1f,\"crippled\":%d,\"sinking\":%d,\"boarded\":%d", g_whereX, g_whereY, h, mx, bit(95), bit(94) | bit(93), bit(49)); Emit("fleet_where", "info", f);
        InterlockedExchange(&g_testWhere, 0);
    }
    if (InterlockedExchange(&g_unmark, 0)) for (int i = 0; i < kFriends; ++i) Fx_Friend(i, 0);
    const LONG tr = InterlockedExchange(&g_toughReq, 0);
    const bool hulls = InterlockedExchange(&g_hullReq, 0) != 0;
    if (!tr && !hulls) return;
    Enc& e = g_enc;
    if (e.state != E_ACTIVE) return;
    if (hulls) for (int i = 0; i < kFriends; ++i) if (i >= e.fn || !e.fr[i].bound || e.fr[i].gone) Fx_Friend(i, 0);
    if (hulls && e.fn) for (int i = 0; i < e.fn; ++i) {   // N29i: the player's ships: their side, a hull that fits their level
        Friend& q = e.fr[i]; if (!q.bound || q.gone || ClassOf(q.ent) != q.cls) continue; float jp[3], d0 = 1e9f; uint32_t jack = 0; uint32_t w = 0, pl = 0, mgr = 0; Game_Look(&w, &pl, &mgr); const uint32_t list = mgr ? Rd32(mgr + 0x3E8) : 0; uint16_t cnt = 0; if (mgr) Rd((uintptr_t)mgr + 0x3EE, &cnt, 2); float pp[3] = {}; if (pl) Rd(pl + 0x40, pp, 12);
        for (int j = 0; j < cnt && j < 256 && list; ++j) { const uint32_t ent = EntityOfHc(Rd32(list + (uint32_t)j * 0xD0u)); if (ClassOf(ent) != 7 || !Rd(ent + 0x40, jp, 12)) continue; const float d = hypotf(jp[0] - pp[0], jp[1] - pp[1]); if (d < d0) { d0 = d; jack = ent; } }
        const uint32_t gcl = Ship_Gcl(q.ent, true); const bool sound = gcl && !Ship_Busy(gcl), ok = sound && jack && Fx_SetSide(q.ent, jack);
        if (ok) Fx_Friend(i, q.ent);
        if (!gcl) continue; float hull = -1, mx = -1; Rd(gcl + 0xD0, &hull, 4); Rd(gcl + 0xB4, &mx, 4);
        if (ok && !q.sided && mx > 0) { q.sided = true; const float nm = q.guard ? mx * 3.0f : q.full > 0 ? q.full : mx * (float)fleet::HullPct(q.level, true) / 100.0f; ((void(__thiscall*)(void*, float))0x0121F2F0)((void*)(uintptr_t)gcl, nm); ((void(__thiscall*)(void*, float))0x01225A10)((void*)(uintptr_t)gcl, nm); Rd(gcl + 0xD0, &hull, 4); Rd(gcl + 0xB4, &mx, 4);
            _snprintf_s(f, sizeof(f), _TRUNCATE, "\"guard\":%d,\"ent\":\"%08X\",\"hull\":%.0f,\"max\":%.0f", q.guard ? 1 : 0, q.ent, hull, mx); Emit("fleet_friend_sided", "pass", f); }
        q.hull = hull; q.mx = mx;
        if (sound && q.sided && !q.guard && hull > 1.0f && e.ms - q.askedAt >= (Board_On() ? 2000u : 10000u)) {   // a captain comes to this fight and stays in it: the flagship first, then the others. N29s: two allies and more each take an escort of their own first, the flagship last: she is the player's to board
            int caps = 0, nth = 0; for (int k = 0; k < e.fn; ++k) if (!e.fr[k].guard) { if (k < i) ++nth; ++caps; }
            const uint32_t now = Fx_TargetOf(q.ent); int t = -1; bool ours = false; const int first = caps > 1 ? 1 + nth : 0; for (int kk = 0; kk < e.n; ++kk) { const int k = caps > 1 && e.n > 1 ? kk == e.n - 1 ? 0 : 1 + (first - 1 + kk) % (e.n - 1) : kk; const Ship& sh = e.ship[k]; if (!sh.bound || sh.gone || ClassOf(sh.ent) != sh.cls) continue; const uint32_t sg = Ship_Gcl(sh.ent, true); if (!sg || Ship_Busy(sg)) continue; ours |= sh.ent == now; if (t < 0 && !(sh.mx > 0 && sh.hull <= sh.mx * 0.05f)) t = k; }   // N29r2: one that is boarded now is no target any more, an ally turns to the next   // N29q: no order against a ship that can be boarded, is boarded or sinks
            if (caps > 1 && t > 0 && now == e.ship[0].ent) ours = false;   // an escort has come: she is this ally's, not the flagship
            if (t >= 0 && !ours) { q.askedAt = e.ms; const bool did = Fx_Attack(q.ent, e.ship[t].ent); _snprintf_s(f, sizeof(f), _TRUNCATE, "\"captain_i\":%d,\"slot\":%d,\"had\":\"%08X\"", q.cap, t, now); Emit("fleet_friend_attack", did ? "pass" : "fail", f); }
        }
        if (sound && q.sided && q.guard) for (int k = 1; k < e.n; ++k) { Ship& sh = e.ship[k]; if (sh.bound && !sh.gone && !sh.sent && ClassOf(sh.ent) == sh.cls) { const uint32_t sg = Ship_Gcl(sh.ent, true); if (!sg || Ship_Busy(sg)) continue; sh.sent = true; const bool did = Fx_Attack(sh.ent, q.ent); _snprintf_s(f, sizeof(f), _TRUNCATE, "\"slot\":%d,\"at\":\"supply ship\"", k); Emit("fleet_friend_attack", did ? "pass" : "fail", f); break; } }   // one escort goes for the supply ship
    }
    const int s = e.strength, knack = KnackOf(g_cap[e.cap]);
    for (int i = 0; i < e.n; ++i) {
        Ship& sh = e.ship[i];
        if (!sh.bound || sh.gone || ClassOf(sh.ent) != sh.cls) continue;
        const uint32_t gcl = Ship_Gcl(sh.ent, true); if (!gcl) continue;
        if (i == 0 && Ship_OnDeck(gcl)) InterlockedExchange(&g_deckSeen, 1);
        float hull = -1, mx = -1; Rd(gcl + 0xD0, &hull, 4); Rd(gcl + 0xB4, &mx, 4);
        if ((tr & (1 << i)) && Ship_Busy(gcl)) g_toughDone |= 1 << i;   // N26: too late to change a ship that can be boarded or is sinking
        if ((tr & (1 << i)) && !(g_toughDone & (1 << i)) && mx > 0) {
            const int pct = i == 0 ? fleet::HullPctK(s, true, knack) * e.look.hull / 100 : fleet::HullPctK(s, false, knack);
            const float nm = mx * (float)pct / 100.0f;
            ((void(__thiscall*)(void*, float))0x0121F2F0)((void*)(uintptr_t)gcl, nm);
            ((void(__thiscall*)(void*, float))0x01225A10)((void*)(uintptr_t)gcl, nm);
            float h2 = -1, m2 = -1; Rd(gcl + 0xD0, &h2, 4); Rd(gcl + 0xB4, &m2, 4);
            g_toughDone |= 1 << i;
            _snprintf_s(f, sizeof(f), _TRUNCATE, "\"slot\":%d,\"ent\":\"%08X\",\"pct\":%d,\"max_before\":%.1f,\"max_after\":%.1f,\"hull_before\":%.1f,\"hull_after\":%.1f", i, sh.ent, pct, mx, m2, hull, h2);
            Emit("fleet_toughened", "info", f);
            hull = h2; mx = m2;
        }
        sh.hull = hull; sh.mx = mx;
    }
    // a bound ship whose GcLShip was not ready yet keeps its toughening request
    LONG left = 0; for (int i = 0; i < e.n; ++i) if ((tr & (1 << i)) && !(g_toughDone & (1 << i)) && e.ship[i].bound && !e.ship[i].gone) left |= 1 << i;
    if (left) InterlockedOr(&g_toughReq, left);
}

// worker, every loop (50 ms); the work runs about once a second of real play
void Fleet_BuildPages();
void Fleet_Tick()
{
    static DWORD last = 0, lastHull = 0; static LONG lastTicks = -1;
    const DWORD now = GetTickCount();
    Enc& e = g_enc; Tail(false);
    const bool inEnc = e.state == E_CALL || e.state == E_ACTIVE;
    static bool lost = false; static uint32_t lpl = 0;   // the player was gone for a look or more; the player entity of the last look
    if (inEnc && now - lastHull >= 200) { lastHull = now; InterlockedExchange(&g_hullReq, 1); }   // a sinking ship leaves the list fast
    if (now - last < 1000) return;
    const uint32_t dt = last ? (now - last > 2000 ? 2000u : (uint32_t)(now - last)) : 0;
    last = now;
    Fleet_BuildPages();
    // playing = the player update ran since the last look; paused and loading time counts for nothing
    const LONG ticks = Tick_PlayerTicks();
    const bool live = lastTicks >= 0 && ticks != lastTicks;
    lastTicks = ticks;
    Scan s; float px = 0, py = 0, jx = 0, jy = 0; bool haveJ = false;
    const bool hp = ScanNaval(s, &px, &py, &jx, &jy, &haveJ);
    if (!hp || !live) {
        g_nowF.live = false;
        // N20e: the pause menu has no player either (N20-S2: every pause over 4 s called the fight off). Decide when play goes on.
        if (inEnc && !hp) lost = true;
        return;
    }
    PrunePast(s);
    static uint32_t playMs = 0; playMs += dt; g_playS += playMs / 1000; playMs %= 1000;
    static float lpx = 0, lpy = 0; static uint32_t lw = 0; static uint32_t noJ = 0;
    const float moved = sqrtf((px - lpx) * (px - lpx) + (py - lpy) * (py - lpy));
    const bool jumped = lw && (s.world != lw || moved > 400.0f);
    const bool samePl = lpl && s.pl == lpl;
    lpx = px; lpy = py; lw = s.world; lpl = s.pl;
    if (lost) {   // back: a pause leaves the world, the player and every ship where they were (S2: same pointers); a reload does not
        lost = false;
        bool same = s.world == e.world && samePl && moved < 60.0f;
        for (int i = 0; i < e.n && same; ++i) {
            const Ship& sh = e.ship[i]; if (!sh.bound || sh.gone || (sh.mx > 0 && sh.hull <= 1.0f)) continue;   // a dying ship may leave at any moment
            bool there = false; for (int k = 0; k < s.n && !there; ++k) there = s.ent[k] == sh.ent && s.cls[k] == sh.cls;
            same = there;
        }
        if (inEnc) { char f[96]; _snprintf_s(f, sizeof(f), _TRUNCATE, "\"same\":%d,\"moved_m\":%.1f,\"ms\":%u", same ? 1 : 0, moved, e.ms); Emit("fleet_resumed", "info", f); }
        if (inEnc && !same) { InterruptEncounter("the world was reloaded"); return; }
    }
    {   // the hunt, or the fight, as the game's own objective line
        char o[120] = "";
        if (inEnc) { _snprintf_s(o, sizeof(o), _TRUNCATE, "Defeat %s", g_cap[e.cap].name); if (e.cap == kStand && (o[7] == 'P' || o[7] == 'T')) o[7] += 32; for (int i = 0; i < e.fn; ++i) if (e.fr[i].guard && !e.fr[i].gone) strcpy_s(o, "Protect the supply ship"); }   // "pirate ships", "the Spanish patrol"
        else if (g_atSea && NearShut(px, py) && FightDue(px, py)) strcpy_s(o, "Sail out to open water");
        else if (g_track >= 0 && g_atSea && g_cap[g_track].used && g_cap[g_track].state == ROAMING) _snprintf_s(o, sizeof(o), _TRUNCATE, OnGuard(g_cap[g_track]) ? "Hunt %s at %s" : "Hunt %s", g_cap[g_track].name, OnGuard(g_cap[g_track]) ? kPlace[g_cap[g_track].post].name : "");
        else if (WarFar(px, py)) _snprintf_s(o, sizeof(o), _TRUNCATE, "Return to %s", g_wf.where);
        else if (g_wf.want && g_wf.hunt) _snprintf_s(o, sizeof(o), _TRUNCATE, "Sail to %s", g_cap[g_wf.cap].name);
        else strncpy_s(o, War_Objective(), _TRUNCATE);
        const LONG down = Contracts_SoldiersDown(); if (down >= 0 && !inEnc && (!g_atSea || !o[0])) _snprintf_s(o, sizeof(o), _TRUNCATE, "Defeat 5 soldiers: %ld of 5", down);   // on land the contract on land
        Ui_Objective(o);
    }
    noJ = haveJ ? 0 : noJ + dt;
    if (inEnc && (s.world != e.world || jumped || noJ > 6000)) { InterruptEncounter(s.world != e.world ? "world changed" : (jumped ? "player jumped" : "the Jackdaw is gone")); return; }
    // at sea = on the Jackdaw (within 25 m) while she is sailing (moved > 1.5 m/s within the last 60 s): a moored Jackdaw does not count
    static float ljx = 0, ljy = 0; static bool lj = false; static uint32_t sailUntil = 0; static float jmps = 0, jm = -1;
    if (haveJ) {
        jm = sqrtf((jx - px) * (jx - px) + (jy - py) * (jy - py));
        if (lj && dt > 0) {
            const float vx = jx - ljx, vy = jy - ljy; jmps = sqrtf(vx * vx + vy * vy) * 1000.0f / (float)dt;
            if (jmps > 1.5f && jmps < 60.0f) { sailUntil = g_playS + 60; g_seaDX = vx; g_seaDY = vy; }
        }
        ljx = jx; ljy = jy; lj = true;
    } else { lj = false; jm = -1; jmps = 0; }
    // N29f: or while krys holds her wheel, also when she lies still (N29-W5: hove to for a minute, a hunt had no marker and no fight, a blockade's clock would have stopped)
    GameNow gw; const bool wheel = Game_Now(&gw) && gw.helm && gw.where != 2;
    g_atSea = (haveJ && jm >= 0 && jm < 25.0f && (g_playS < sailUntil || wheel)) || g_test == 2;
    ShutTick(s.pl, px, py);
    if (g_atSea) { g_seaX = px; g_seaY = py; g_haveSea = true; }
    // N20h: before the first sail of a session the moored Jackdaw is the place to measure from (krys got the strongest captain as "next", not the
    // nearest). Not near the origin: no ship place lies within 1.3 km of it, and towns with a world of their own count from 0 (not verified).
    else if (!g_haveSea && haveJ && jx * jx + jy * jy > 1300.0f * 1300.0f) { g_seaX = jx; g_seaY = jy; g_haveSea = true; Feature_MarkPanelDirty(); }
    {   // N28: what the story may know, once a second of play
        GameNow g; const bool gn = Game_Now(&g); if (gn && g.hull >= 0) g_jackHull = g.hull;
        g_nowF.live = true; g_nowF.sea = g_atSea; g_nowF.onDeck = haveJ && jm < 40.0f && (!gn || g.where == 0); g_nowF.foot = !g_nowF.onDeck && !g_atSea && !(gn && (g.where == 0 || g.where == 1 || g.where == 4));
        // N28j: she lies in a harbour while krys is ashore. N29: only after 15 calm seconds. On the deck of a boarded ship, or in the water beside it, krys is 25 m away from her too:
        // N29-B1 took a boarding place for a harbour, and no fight could start within 800 m of it ("Sail out to open water")
        static uint32_t ashore = 0; const bool calm = gn && !(g.busy >= 8 && g.busy <= 13) && g_enc.state == E_IDLE && jmps < 2.0f;
        ashore = g_nowF.foot && calm && haveJ && jm >= 25.0f && jx * jx + jy * jy > 1300.0f * 1300.0f ? ashore + dt : 0;
        if (ashore >= 15000) { if (!g_havePort || (g_portX - jx) * (g_portX - jx) + (g_portY - jy) * (g_portY - jy) > 50.0f * 50.0f) { char f[96]; _snprintf_s(f, sizeof(f), _TRUNCATE, "\"pos\":[%.0f,%.0f]", jx, jy); Emit("harbour_seen", "info", f); } g_portX = jx; g_portY = jy; g_havePort = true; }
        g_nowF.x = px; g_nowF.y = py; g_nowF.speed = haveJ ? jmps : 0; g_nowF.wanted = Level() < 0 ? 0 : Level(); g_nowF.playS = g_playS;
        g_nowF.place = NearPlace(px, py, 1500.0f);
    }
    // the marker of the hunted captain, until the fleet itself is there
    {
        char sub[48] = "";
        const int T = Tracked(); const bool show = T >= 0 && g_atSea && !inEnc && g_cap[T].state == ROAMING;
        if (show) FleetText(g_cap[T], sub, sizeof(sub));
        float mx = 0, my = 0; char mt[64] = "";
        if (show && !(NearShut(px, py) && FightDue(px, py))) Sea_SetMarker(true, g_cap[T].x, g_cap[T].y, g_cap[T].name, sub);
        else if (g_atSea && !inEnc && WarFar(px, py)) Sea_SetMarker(true, g_wf.x, g_wf.y, g_wf.where, "contract");
        else if (g_atSea && !inEnc && NearShut(px, py) && FightDue(px, py) && OpenSpot(px, py, &mx, &my)) Sea_SetMarker(true, mx, my, "Open water", "the fight starts here");
        else if (g_atSea && !inEnc && War_Mark(&mx, &my, mt, sizeof(mt))) Sea_SetMarker(true, mx, my, mt, "contract");
        else Sea_SetMarker(false, 0, 0, "", "");
    }
    if (inEnc) { TickEncounter(s, px, py, dt); if (g_dirty) Save(); return; }
    if (e.state == E_END) { if (g_upDone == 0 && !g_reqDown && !g_tail) e.state = E_IDLE; }
    AdvanceSim(dt);
    PickStalker();
    // trigger
    if (g_gate != -1 && e.state == E_IDLE) {
        // no fresh spawner = not wanted (the hunter job runs only while wanted: N12-R2 and N19-F1 spawner_calls 0 at level 0)
        int lv = Level(); if (lv < 0) lv = 0;
        bool busy = Hunt_MissionOwnsWaves() || NearShut(px, py) || Board_On();   // N29r2: Edward is on a deck; a mission runs its own hunters, or a legendary ship is near: stay out of it
        for (int i = 0; i < s.n && !busy; ++i) busy = s.cls[i] >= 8 && (s.x[i] - px) * (s.x[i] - px) + (s.y[i] - py) * (s.y[i] - py) < 2500.0f * 2500.0f;
        const bool own = WarFightTick(s, px, py, lv, busy), due = g_wf.want && !g_wf.hunt;
        const int wf = own ? -1 : WatersTick(px, py, g_test != 1 && !busy && !War_Objective()[0] && !War_NearGuns(px, py), lv);
        if (own) {} else
        if (g_test == 1 && g_playS >= 20 && lv == 0) {
            static bool once = false;
            if (!once) { once = true; StartEncounter(0, s, true); }
        } else if (wf >= 0) StartEncounter(wf, s, false);
        else if (g_test != 1 && g_atSea && !busy && !due) {
            const uint32_t since = g_playS - g_lastEncounterEnd;
            int best = -1; float bd = 1e9f;
            for (int i = 0; i < kCaps; ++i) {
                const Cap& c = g_cap[i];
                if (!c.used || c.state != ROAMING || (g_playS < c.cooldownUntil && (i != g_track || since < 60))) continue;   // N29g: a hunted captain who got away fights again after a minute, not after ten
                const float d = sqrtf((c.x - px) * (c.x - px) + (c.y - py) * (c.y - py));
                const bool hunted = i == g_track; if (!hunted && (War_Target(i) || War_Truce(c.power) || War_NearGuns(px, py))) continue;   // they are met in the contract's own fight
                if (hunted ? (d > 1500.0f || since < 10) : (d > 1200.0f || since < (uint32_t)g_gapS * (OwnWaters(px, py) ? 2u : 1u) || (c.strength > fleet::AmbushCap(g_beaten) && !c.grudge))) continue;
                const float k = hunted ? -1.0f : (i == g_stalker ? 0.0f : d);
                if (k < bd) { bd = k; best = i; }
            }
            const bool go = best >= 0 && (lv == 0 || (best == g_track && lv < 4)), full = go && lv > 0 && Hunt_ShipsOut() >= 4;   // N29g: a hunted captain fights at wanted level 1 to 3 too, as in a contract. Our ships come
            if (go && !full) StartEncounter(best, s, false);                                        // through the game's own waves and share its limit of 4: with 4 hunters out the flagship could not come
            else if (best >= 0 && best == g_track) {
                static uint32_t told = 0;
                if (!told || g_playS - told > 120) { told = g_playS; char t[170]; _snprintf_s(t, sizeof(t), _TRUNCATE, full ? "%s is near. Sink a hunter ship first" : "%s is near. The fight starts when your wanted level is below 4", g_cap[best].name); Notice(t, 0xFFE080); }
            }
        }
    }
    static DWORD lastSave = 0;
    if (g_dirty || now - lastSave >= 30000) { lastSave = now; Save(); }
    static DWORD lastSim = 0;
    if (now - lastSim >= 30000) {
        lastSim = now;
        int sailing = 0, retired = 0, nearI = -1; float nd = 1e9f; int bySec[9] = {};
        for (int i = 0; i < kCaps; ++i) { const Cap& c = g_cap[i]; if (!c.used) continue; if (c.state == RETIRED) { ++retired; continue; } ++sailing; bySec[SectorOf(c.x, c.y)]++;
            const float d = sqrtf((c.x - px) * (c.x - px) + (c.y - py) * (c.y - py)); if (d < nd) { nd = d; nearI = i; } }
        char g[700]; _snprintf_s(g, sizeof(g), _TRUNCATE, "\"play_s\":%u,\"at_sea\":%d,\"jackdaw_m\":%.0f,\"jackdaw_mps\":%.1f,\"level\":%d,\"player\":[%.0f,%.0f],\"captains\":%d,\"sailing\":%d,\"retired\":%d,\"by_region\":[%d,%d,%d,%d,%d,%d,%d,%d,%d],\"nearest\":%d,\"nearest_m\":%.0f,\"nearest_strength\":%d,\"track\":%d,\"stalker\":%d,\"king\":%d,\"beaten\":%d,\"earned\":%d,\"cam_frames\":%ld,\"tag_frames\":%ld",
                                g_playS, g_atSea ? 1 : 0, jm, jmps, Level(), px, py, kCaps, sailing, retired, bySec[0], bySec[1], bySec[2], bySec[3], bySec[4], bySec[5], bySec[6], bySec[7], bySec[8], nearI, nd, nearI >= 0 ? g_cap[nearI].strength : -1,
                                g_track, g_stalker, KingIndex(), g_beaten, g_earned, Sea_CamFrames(), Sea_TagFrames());
        Emit("fleet_sim", "info", g);
    }
}

// ---- N29: what the war asks and is told (native_war.cpp, the same thread) --------------------------------------------
bool Fleet_Now(FleetNow* o) { *o = g_nowF; return g_fleetsOn; }
int Fleet_Captains() { return kCaps; }
bool Fleet_Old(int i, FleetOld* o) { if (i < 0 || i >= kCaps || !g_cap[i].used) return false; const Cap& c = g_cap[i]; o->side = c.side; o->strength = c.strength; o->grudge = c.grudge; o->born = c.born; o->sworn = Sworn(c); o->gone = c.state == RETIRED && !o->sworn; return true; }
bool Fleet_Set(int i, const FleetCap& k, char* name, size_t cap)
{
    if (i < 0 || i >= kCaps) return false; Cap& c = g_cap[i]; bool made = false;
    if (c.state != HUNTING) {   // in a fight: the war's view of it is taken over when the fight ends (War_OnFight)
        if (!c.used || k.born != c.born) { NewCaptain(c, k.level); c.born = k.born; made = true; EmitCap("fleet_captain_new", c, nullptr); }
        if (k.power != WP_PLAYER && c.shipCls) { c.shipCls = 0; c.shipMx = 0; }   // not (or no more) the player's: their next ship is another one
        const bool mine = k.power == WP_PLAYER, sail = k.ready && !mine; c.power = k.power; c.strength = k.level; c.grudge = k.grudge; c.hurt = k.hurt; if (k.power == WP_SPAIN) c.side = 1; else if (k.power == WP_BRITAIN) c.side = 0;
        if (mine) strcpy_s(c.note, "sworn to you"); else if (!strcmp(c.note, "sworn to you")) c.note[0] = 0;   // this note is how the file tells a sworn captain
        if (sail && c.state == RETIRED) c.cooldownUntil = g_playS + 300; c.state = sail ? ROAMING : RETIRED; c.post = k.post;
        if (c.post >= 0 && mine) { c.x = (float)kPlace[c.post].xy[0]; c.y = (float)kPlace[c.post].xy[1]; }
        if (!sail && g_track == i) { g_track = -1; if (g_atSea) { char t[120]; _snprintf_s(t, sizeof(t), _TRUNCATE, mine ? "Hunt ended: %s fights for you" : "Hunt ended: %s is out of action", c.name); Notice(t, 0x9FD0D8); } }
        if (!sail && g_stalker == i) g_stalker = -1;
        g_dirty = true; Feature_MarkPanelDirty();
    }
    strcpy_s(name, cap, c.name); return made;
}
int Fleet_Spots(float (*o)[2], int cap) { int n = 0; for (int i = 0; i < kSpots && n < cap; ++i, ++n) { o[n][0] = SpotAt(i)[0]; o[n][1] = SpotAt(i)[1]; } return n; }
bool Fleet_Reach(float x, float y) { if (!g_openRead) OpenLoad(); return Reach(x, y); }
bool Fleet_CapReach(int i) { return i >= 0 && i < kCaps && Fleet_Reach(g_cap[i].x, g_cap[i].y); }
bool Fleet_TakeTurnedBack() { const bool b = g_turnedBack; g_turnedBack = false; return b; }
bool Fleet_CanFight() { return g_fleetsOn && g_gate != -1; }
bool Fleet_WarOn() { return g_sfOn && Fleet_Active(); }
void Fleet_WarCancel() { g_wf.want = false; }
void Fleet_ClearHunt() { if (g_track >= 0) { g_track = -1; g_dirty = true; Feature_MarkPanelDirty(); } }
int Fleet_TakenAway() { return g_takenAway; }
bool Fleet_WarFight(int strength, int power, int cap, bool hunt, const float* at, const char* where)
{
    if (!Fleet_CanFight() || g_wf.want || Fleet_Active()) return false;
    if (cap >= kCaps || (cap >= 0 && (!g_cap[cap].used || g_cap[cap].state != ROAMING))) cap = -1;
    g_wf = WarFight{}; g_wf.want = true; g_wf.strength = strength; g_wf.power = power; g_wf.cap = cap; if (at) { g_wf.spot = true; g_wf.x = at[0]; g_wf.y = at[1]; strncpy_s(g_wf.where, where, _TRUNCATE); } g_wf.hunt = hunt && cap >= 0;
    if (g_wf.hunt) {   // a captain in waters closed to krys, or right beside them, is met at the nearest open spot at least 1.5 km off
        Cap& c = g_cap[cap]; const float dx = c.x - g_seaX, dy = c.y - g_seaY; const bool shut = !Fleet_Reach(c.x, c.y);
        if (shut || dx * dx + dy * dy < 1200.0f * 1200.0f) { float bd = 1e18f; int b = -1; for (int i = 0; i < kSpots; ++i) { const float* q = SpotAt(i); const float ex = q[0] - g_seaX, ey = q[1] - g_seaY, d = ex * ex + ey * ey; if (d > 1500.0f * 1500.0f && d < bd && Reach(q[0], q[1])) { bd = d; b = i; } } if (b >= 0) { c.x = SpotAt(b)[0]; c.y = SpotAt(b)[1]; } }
        if (g_stalker == cap) g_stalker = -1;
    }
    char f[140]; _snprintf_s(f, sizeof(f), _TRUNCATE, "\"strength\":%d,\"power\":%d,\"captain\":%d,\"spot\":\"%s\",\"hunt\":%d", strength, power, cap, g_wf.where, g_wf.hunt ? 1 : 0); Emit("war_fight_wanted", "info", f); return true;
}
bool Fleet_WarSquad(int strength, int power, int cap) { if (Hunt_ShipsOut() >= 4 || !Fleet_WarFight(strength, power, cap, false, nullptr, "")) return false; g_wf.squad = true; return true; }
void Fleet_News(const char* t) { News(t); }
void Fleet_NewsClear() { g_newsN = 0; g_dirty = true; }
int Fleet_NewsAt(int i, const char** t) { if (i >= 0 && i < g_newsN) *t = g_news[i]; return g_newsN; }
void Fleet_Totals(int* beaten, int* earned) { *beaten = g_beaten; *earned = g_earned; }
volatile LONG g_jobWanted = 0;
void Fleet_JobWanted(int steps) { InterlockedExchangeAdd(&g_jobWanted, steps); }

// who carries a name tag now: the fleet that hunts krys
int Fleet_Watches(SeaWatch* w, int cap)
{
    const Enc& e = g_enc; if (e.state != E_ACTIVE) return 0;
    const Cap& c = g_cap[e.cap]; int n = 0;
    for (int i = 0; i < e.n && n < cap; ++i) {
        const Ship& sh = e.ship[i]; if (!sh.bound || sh.gone) continue;
        SeaWatch& o = w[n++]; o = SeaWatch{}; o.ent = sh.ent; o.cls = sh.cls;
        if (i == 0) { o.lead = 1; o.color = e.cap == KingIndex() ? 0xE8C878 : 0xFF8A62; _snprintf_s(o.title, sizeof(o.title), _TRUNCATE, "%s", c.name); _snprintf_s(o.sub, sizeof(o.sub), _TRUNCATE, "%s%s", e.cap == KingIndex() ? "strongest, " : "", ClassName(sh.cls)); }
        else { o.color = 0xF2EFE4; if (e.cap != kStand) _snprintf_s(o.title, sizeof(o.title), _TRUNCATE, "%s's escort", Surname(c)); else _snprintf_s(o.title, sizeof(o.title), _TRUNCATE, "%s escort", c.power == WP_SPAIN ? "Spanish" : c.power == WP_BRITAIN ? "British" : "Pirate"); strcpy_s(o.sub, ClassName(sh.cls)); }
    }
    for (int i = 0; i < e.fn && n < cap; ++i) {
        const Friend& q = e.fr[i]; if (!q.bound || q.gone) continue; SeaWatch& o = w[n++]; o = SeaWatch{}; o.ent = q.ent; o.cls = q.cls; o.color = 0x8FD98F;
        if (q.guard) { strcpy_s(o.title, "Supply ship"); strcpy_s(o.sub, "protect"); } else { _snprintf_s(o.title, sizeof(o.title), _TRUNCATE, "%s", g_cap[q.cap].name); _snprintf_s(o.sub, sizeof(o.sub), _TRUNCATE, "yours, %s", ClassName(q.cls)); }
    }
    return n;
}

// ---- the pause page ---------------------------------------------------------------------------------------------------
namespace {
// the captains in the order that matters: fighting or hunted, krys's own, revenge, then the nearest; those out of action last. sail: only the ones at sea
int Order(int idx[kCapMax], bool sail = true)
{
    float key[kCapMax]; int m = 0;
    for (int i = 0; i < kCaps; ++i) {
        const Cap& c = g_cap[i]; if (!c.used || (c.state == RETIRED && (sail || (!c.hurt && c.power != WP_PLAYER)))) continue;
        const float dx = c.x - g_seaX, dy = c.y - g_seaY;
        key[m] = c.state == HUNTING ? -1.0f : (g_haveSea ? sqrtf(dx * dx + dy * dy) : (float)(100 - c.strength));
        if (!sail) key[m] += c.state == HUNTING || i == Tracked() ? 0 : c.power == WP_PLAYER ? 1e5f : c.hurt ? 4e5f : c.grudge ? 2e5f : 3e5f;
        idx[m++] = i;
    }
    for (int i = 1; i < m; ++i) for (int j = i; j > 0 && key[j] < key[j - 1]; --j) { const float t = key[j]; key[j] = key[j - 1]; key[j - 1] = t; const int u = idx[j]; idx[j] = idx[j - 1]; idx[j - 1] = u; }
    return m;
}
void Where(const Cap& c, char* out, size_t cap)
{
    const float dx = c.x - g_seaX, dy = c.y - g_seaY;
    if (g_haveSea && dx * dx + dy * dy < 100.0f * 100.0f) strcpy_s(out, cap, "close by");
    else if (g_haveSea) _snprintf_s(out, cap, _TRUNCATE, "%.1f km %s", sqrtf(dx * dx + dy * dy) / 1000.0f, Bearing(dx, dy));
    else strcpy_s(out, cap, kSector[SectorOf(c.x, c.y)]);
}
void Tell(int i, const char* verb) { char t[190], w[64]; Where(g_cap[i], w, sizeof(w)); _snprintf_s(t, sizeof(t), _TRUNCATE, "%s %s: %s, bounty %d R", verb, g_cap[i].name, w, BountyOf(i)); Notice(t, 0xE8C878); }
}  // namespace

// how: 0 stop, 1 the next captain (nearest first, each press one further), 2 the pirate king
void Fleet_Hunt(int how)
{
    if (!g_cap[0].used) return;
    const int was = g_track;
    if (how == 0) g_track = -1;
    else if (how == 2) { const int k = KingIndex(); if (k >= 0 && !Reach(g_cap[k].x, g_cap[k].y)) { Emit("hunt_not_open", "info", nullptr); Notice(kNotOpen, 0x9FD0D8); return; } g_track = k; }
    else {
        int idx[kCapMax]; int m = Order(idx), at = -1, j = 0; for (int i = 0; i < m; ++i) if (Reach(g_cap[idx[i]].x, g_cap[idx[i]].y)) idx[j++] = idx[i]; m = j;   // only those in open waters
        for (int i = 0; i < m; ++i) if (idx[i] == g_track) at = i;
        g_track = m ? idx[(at + 1) % m] : -1;
    }
    if (g_track == g_stalker) g_stalker = -1;
    char x[64]; _snprintf_s(x, sizeof(x), _TRUNCATE, "\"how\":%d,\"was\":%d,\"now\":%d", how, was, g_track);
    if (g_track >= 0) { EmitCap("fleet_hunt", g_cap[g_track], x); Tell(g_track, "Hunting"); } else { Emit("fleet_hunt", "info", x); if (was >= 0) Notice("Hunt ended", 0x9FD0D8); }
    g_dirty = true; Feature_MarkPanelDirty(); Save();
}

// view 0 the chart's lines, 1 the captains, 4 tidings. Line marks: overlay_sea.h DrawPage.
int Fleet_PanelView(int view, char lines[][160], int maxLines)
{
    if (!g_cap[0].used || maxLines < 2) return 0;
    int n = 0; auto add = [&](const char* fmt, auto... a) { if (n < maxLines) _snprintf_s(lines[n++], 160, _TRUNCATE, fmt, a...); };
    int idx[kCapMax]; const int m = Order(idx), king = KingIndex();
    char fl[64], w[64];
    if (view == 4) {
        if (!g_newsN) add("~ %s", "No news yet");
        for (int i = 0; i < g_newsN; ++i) add("%s%s", i ? "" : "* ", g_news[i]);
        return n;
    }
    if (view == 0) {
        if (g_enc.state == E_ACTIVE || g_enc.state == E_CALL) { const Cap& c = g_cap[g_enc.cap]; FleetText(c, fl, sizeof(fl)); add("! %s: fight on\t%d R", c.name, BountyOf(g_enc.cap)); add("%s", fl); }
        else if (g_track >= 0) { const Cap& c = g_cap[g_track]; FleetText(c, fl, sizeof(fl)); Where(c, w, sizeof(w)); add("# Hunting %s\t%d R", c.name, BountyOf(g_track)); add("%s\t%s", fl, w); }
        else add("%s", "No captain hunted");
        if (king >= 0) { Where(g_cap[king], w, sizeof(w)); add("* Strongest: %s\t%s", g_cap[king].name, w); }
        for (int i = 0; i < m && n < maxLines - 2; ++i) if (g_cap[idx[i]].grudge) { Where(g_cap[idx[i]], w, sizeof(w)); add("! Wants revenge: %s\t%s", g_cap[idx[i]].name, w); }
        if (g_newsN && n < maxLines - 1) add("~ %s", g_news[0]);
        add("%d captains at sea, %d beaten\t%d R earned", m, g_beaten, g_earned);
        return n;
    }
    add("%d captains at sea, %d beaten\t%d R earned", m, g_beaten, g_earned);
    for (int r = 0; r < m && n + 2 <= maxLines; ++r) {
        const Cap& c = g_cap[idx[r]]; const int k = KnackOf(c);
        FleetText(c, fl, sizeof(fl)); Where(c, w, sizeof(w));
        const char* mark = c.state == HUNTING || c.grudge ? "! " : (idx[r] == king || idx[r] == g_track ? "* " : "");
        add("%s%s%s\t%s", mark, c.name, c.state == HUNTING ? ", fight on" : (idx[r] == g_track ? ", hunted" : (idx[r] == king ? ", strongest" : (c.grudge ? ", wants revenge" : ""))), c.state == HUNTING ? "here" : w);
        add("~ %s%s%s\t%d R", fl, k && k != fleet::SLIPPERY ? ", " : "", k == fleet::SLIPPERY ? "" : fleet::KnackText(k), BountyOf(idx[r]));
    }
    return n;
}

bool Fleet_Chart(OverlayChart* o)
{
    if (!g_cap[0].used) return false;
    *o = OverlayChart{};
    o->on = 1; o->minx = -7600; o->maxx = 8800; o->miny = -8700; o->maxy = 8400;
    o->havePlayer = g_haveSea ? 1 : 0; o->px = g_seaX; o->py = g_seaY; o->pdx = g_seaDX; o->pdy = g_seaDY;
    int idx[kCapMax]; const int m = Order(idx), king = KingIndex();
    for (int r = 0; r < m && o->n < OVERLAY_MARKS_MAX; ++r) {
        const Cap& c = g_cap[idx[r]]; OverlayMark& k = o->m[o->n++];
        k.x = c.x; k.y = c.y; k.size = (float)c.strength; const float* to = RouteSpot(c.route[c.leg]);
        k.hx = idx[r] == g_stalker ? g_seaX - c.x : to[0] - c.x; k.hy = idx[r] == g_stalker ? g_seaY - c.y : to[1] - c.y;
        k.kind = c.state == HUNTING ? OVM_HUNTING : (idx[r] == g_track ? OVM_HUNTED : (idx[r] == king ? OVM_KING : (c.grudge ? OVM_GRUDGE : OVM_CAPTAIN)));
        k.color = k.kind == OVM_HUNTING || k.kind == OVM_GRUDGE ? 0xFF7A55 : (k.kind == OVM_CAPTAIN ? 0xC9D6D2 : 0xE8C878);
        if (k.kind != OVM_CAPTAIN || r < 10) strcpy_s(k.label, Surname(c));
    }
    for (int i = 0; i < kSpots && i < OVERLAY_PLACES_MAX; ++i) { o->place[i].x = SpotAt(i)[0]; o->place[i].y = SpotAt(i)[1]; o->places = i + 1; }
    return true;
}

// [Native] TestCommands=1 only (hidden test runs): "hull <slot> <permille>" sets a fleet ship's hull through the engine's own setter,
// "come <index> <strength>" puts that captain 900 m from krys with that strength, "hunt <how>".
volatile LONG g_testHull = 0;   // slot + 1 in the high word, permille in the low word
void Fleet_PageAct(int row, char button);
void Fleet_TestCommand(const char* t)
{
    int a = 0, b = 0;
    if (sscanf_s(t, "hull %d %d", &a, &b) == 2 && a >= 0 && a < kFoes && b >= 0 && b <= 1000) InterlockedExchange(&g_testHull, ((a + 1) << 16) | b);
    else if (sscanf_s(t, "come %d %d", &a, &b) == 2 && a >= 0 && a < kCaps && b >= 1 && b <= fleet::kMaxStrength && g_enc.state == E_IDLE) { Cap& c = g_cap[a]; c.state = ROAMING; c.strength = b; c.cooldownUntil = 0; c.x = g_seaX + 900; c.y = g_seaY; g_lastEncounterEnd = 0; g_track = a; }
    else if (sscanf_s(t, "hunt %d", &a) == 1) Fleet_Hunt(a);
    else if (sscanf_s(t, "fpage %d", &a) == 1) Fleet_PageAct(a, 'a');   // the A of the sea chart, for a row that is far down the list
#ifndef ALC_HOST_TEST
    else if (sscanf_s(t, "mix %d", &a) == 1) g_testMix = a != 0;
#endif
    else if (!strcmp(t, "where")) InterlockedExchange(&g_testWhere, 1);
    else return;
    char f[96]; _snprintf_s(f, sizeof(f), _TRUNCATE, "\"cmd\":\"%.60s\"", t); Emit("test_command", "info", f);
}

// ---- the pages of the pause menu (native_pages.h) ----------------------------------------------------------------------
namespace {
const char* Joined(const Cap& c, char* out, size_t cap) { strcpy_s(out, cap, c.name); return out; }
const char* Capital(const char* s, char* out, size_t cap) { strncpy_s(out, cap, s, _TRUNCATE); if (out[0] >= 'a' && out[0] <= 'z') out[0] -= 32; return out; }
const char* KnackLine(int k)
{
    switch (k) {
    case fleet::TOUGH: return "Reinforced hull"; case fleet::ESCORTED: return "One more escort";
    case fleet::HUNTER: return "Hunts you";
    case fleet::RICH: return "Double bounty"; default: return "";
    }
}
void CaptainRow(int i, int king, bool chart, PageRow& r)
{
    const Cap& c = g_cap[i]; char fl[64], w[64];
    r = PageRow{}; r.id = chart ? i : War_CapRowId(i); strcpy_s(r.name, c.name); r.wx = c.x; r.wy = c.y;
    const bool upon = c.state == HUNTING, hunted = i == g_track;
    const bool mine = c.power == WP_PLAYER, hurt = c.hurt, job = War_Target(i) && !mine;
    r.mark = upon ? PM_UPON : (hunted || job ? PM_HUNTED : (c.grudge ? PM_GRUDGE : (i == king ? PM_KING : PM_CAPTAIN)));
    r.color = r.mark == PM_UPON || r.mark == PM_GRUDGE ? 0xFF7A55 : mine ? 0x8FD98F : (r.mark == PM_CAPTAIN ? 0xE1EAEF : 0xE8C878);
    FleetText(c, fl, sizeof(fl)); Where(c, w, sizeof(w));
    if (!chart && (mine || hurt || c.grudge)) _snprintf_s(r.name, sizeof(r.name), _TRUNCATE, "%s%s", c.name, mine ? War_With(i) ? " (sails with you)" : " (yours)" : hurt ? " (out of action)" : " (rival)");
    const char* st = upon ? "Fight on" : hunted ? "Hunted by you" : job ? "Target of your contract" : mine ? "" : hurt ? "" : c.grudge ? "Rival" : i == king ? "Strongest captain" : "";
    Html(r.info, sizeof(r.info), "<font size='28' color='%s'>%s</font><br>", kGold, c.name);
    if (!chart) War_CapSaid(i, r.info, sizeof(r.info));
    char sg[96]; if (chart && OnGuard(c) && !hurt) { _snprintf_s(sg, sizeof(sg), _TRUNCATE, st[0] ? "%s, guards %s" : "%sGuards %s", st, kPlace[c.post].name); st = sg; }   // one line: there is room for four under the chart
    if (st[0]) Html(r.info, sizeof(r.info), "<font color='%s'>%s</font><br>", r.color == 0xFF7A55 ? kRed : kGold, st);
    const bool open = Fleet_Reach(c.x, c.y); if (!mine && !hurt && !upon && !hunted && !job && !open) Html(r.info, sizeof(r.info), "<font color='%s'>%s</font><br>", kRed, kNotOpen);
    if (chart) Html(r.info, sizeof(r.info), "%s, level %d: %s<br>%s. Bounty: %d R", c.power == WP_SPAIN ? "Spain" : c.power == WP_BRITAIN ? "Britain" : "Pirates", c.strength, fl, w, BountyOf(i));
    else {
        War_CapInfo(i, r.info, sizeof(r.info)); if (mine) { char own[48]; OwnShipText(c, own, sizeof(own)); Html(r.info, sizeof(r.info), "Ship: <font color='%s'>%s</font><br>", kGold, own); } else if (hurt) Html(r.info, sizeof(r.info), "Fleet: <font color='%s'>%s</font><br>", kGold, fl);
        if (!mine && !hurt) {
            int comp[4]; const int cn = Compose(c.strength, LookOf(c), KnackOf(c), comp); char hull[64]; HullText(c, comp[0], hull, sizeof(hull)); if (cn > 1) { const size_t l = strlen(hull); _snprintf_s(hull + l, sizeof(hull) - l, _TRUNCATE, " + %d %s%s", cn - 1, ClassName(comp[1]), cn > 2 ? "s" : ""); } Html(r.info, sizeof(r.info), "Fleet: <font color='%s'>%s</font><br>Bounty: <font color='%s'>%d R</font><br>Position: <font color='%s'>%s%s</font><br>", kGold, hull, kGold, BountyOf(i), kGold, w, g_haveSea && w[0] >= '0' && w[0] <= '9' ? " of you" : "");
            const char* k = War_On() ? "" : KnackLine(KnackOf(c)); if (k[0]) Html(r.info, sizeof(r.info), "Special: <font color='%s'>%s</font><br>", kGold, k);
        }
        if (mine && !hurt) strcpy_s(r.a, War_PostsOpen(i) ? "close the list" : "orders"); else if (const int rc = War_RansomCost(i)) _snprintf_s(r.a, sizeof(r.a), _TRUNCATE, "pay the ransom, %d R", rc);
    }
    if (mine || hurt || job) return;
    if (upon) return;
    if (hunted) strcpy_s(r.x, "end the hunt"); else { if (open) strcpy_s(r.a, "hunt this captain"); const int sc = chart ? 0 : War_SpyCost(i); if (sc) _snprintf_s(r.x, sizeof(r.x), _TRUNCATE, "learn the weakness, %d R", sc); }
}
}  // namespace

// worker, about once a second and after every choice: the sea chart, the captains, word at sea
void Fleet_BuildPages()
{
    static PageRow r[PAGE_ROWS_MAX]; int idx[kCapMax];
    if (!g_cap[0].used) return;
#ifdef ALC_HOST_TEST
    if (g_hostNoPages) return;   // the 20 hour voyage of the host test only
#endif
    const int king = KingIndex(); int m = Order(idx, false); if (m > PAGE_ROWS_MAX) m = PAGE_ROWS_MAX;
    int rows = 0; for (int k = 0; k < m && rows < PAGE_ROWS_MAX; ++k) { CaptainRow(idx[k], king, false, r[rows]); ++rows; rows = War_PostRows(r, rows, PAGE_ROWS_MAX, idx[k]); }
    Pages_Set(PAGE_CAPTAINS, r, rows);
    m = Order(idx); if (m > PAGE_ROWS_MAX - kPlaces) m = PAGE_ROWS_MAX - kPlaces;
    int sea = War_PlaceRows(r, kPlaces, true); for (int k = 0; k < sea; ++k) r[k].id += 100;   // the sea chart: the places, then the captains, nearest first
    for (int k = 0; k < m; ++k) CaptainRow(idx[k], king, true, r[sea++]);
#ifndef ALC_HOST_TEST
    if (Layer_Missing()) for (int k = 0; k < sea; ++k) Html(r[k].info, sizeof(r[k].info), "%sRestart the game to see markers at sea", r[k].info[0] ? "<br>" : "");   // N29o
#endif
    Pages_Set(PAGE_SEA, r, sea);
    Pages_SetPlayer(g_haveSea, g_seaX, g_seaY, g_seaDX, g_seaDY);
}

// A = hunt this captain, X = call off the hunt (sea chart and captains)
void Fleet_PageAct(int row, char button)
{
    if (War_PostAct(row)) { Fleet_BuildPages(); return; }
    row = War_CapOfRow(row);
    if (row >= 100 && row < 100 + kPlaces) { War_PlaceAct(row - 100, button); return; }
    if (row >= 0 && row < kCaps && g_cap[row].used && g_cap[row].power == WP_PLAYER) { if (War_RansomCost(row)) { if (button == 'a') War_Ransom(row); } else War_Order(row, button == 'a'); Fleet_BuildPages(); return; }
    if (row < 0 || row >= kCaps || !g_cap[row].used || g_cap[row].state == RETIRED) return;
    if (button == 'x' && g_track != row && War_SpyCost(row)) { War_Spy(row); Fleet_BuildPages(); return; }
    const int was = g_track;
    if (button == 'a' && was != row && !Reach(g_cap[row].x, g_cap[row].y)) { EmitCap("hunt_not_open", g_cap[row], nullptr); Notice(kNotOpen, 0x9FD0D8); return; }
    if (button == 'a') g_track = row; else if (g_track == row) g_track = -1;   // 'e': X on the sea chart, which only ends a hunt
    if (g_track == was) return;
    if (g_track == g_stalker) g_stalker = -1;
    char x[64]; _snprintf_s(x, sizeof(x), _TRUNCATE, "\"how\":9,\"was\":%d,\"now\":%d", was, g_track);
    EmitCap("fleet_hunt", g_cap[row], x);
    g_dirty = true; Feature_MarkPanelDirty(); Save(); Fleet_BuildPages();
}
