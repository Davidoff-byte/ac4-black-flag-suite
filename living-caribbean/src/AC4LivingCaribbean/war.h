// war.h - Living Caribbean's war of attrition: places, captains and contracts that wear each other down. No story, no prose.
// Pure C++14: no engine, no clock, no files. The host calls Second() once per PLAYED second and drains Take(). One thread only.
//
// Four sides hold the places: Spain, Britain, the pirates and the player. A side has a war chest; places feed it, and men, supplies,
// sieges and new captains cost it. A place has a garrison and supplies and up to three captains (a commander and two lieutenants).
// The player wears a place down with contracts, then assaults it. The other sides do the same to the player and to each other.
#pragma once
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <string>
#include <vector>

namespace war {
using std::string; using std::vector;

enum Power { SPAIN, BRITAIN, PLAYER, PIRATES, POWERS };
enum CapState { READY, HURT, DEAD };
enum Type { HUNT, PATROL, CONVOY, BLOCKADE, SUPPLY, RELIEF, RAID, SALVAGE, OFFICER, ASSAULT, ESCORT, TYPES };   // ESCORT only when the host can show allied ships
enum Rule { TIMED = 1, UNSEEN = 2, ELITE = 4, NIGHT = 8, STORM = 16 };                    // UNSEEN: the wanted level must stay 0 until the first fight
enum StepKind { GO, HAUL, FIGHT_STEP };                          // every step is sailing, hauling or fighting: no step waits for a clock
enum Result { WON_KILLED, WON_SPARED, WON_JOINED, WON_SUNK, LOST, ESCAPED };   // WON_JOINED: taken with the game's Add to Fleet: the captain comes over for certain while there is room
enum Upgrade { GUNS, BARRACKS, WAREHOUSE, SHIPYARD, UPGRADES };   // a place, 0..3 each
enum BaseWork { HALL, LOOKOUT, DOCK, BASEWORKS };                  // the player's base, 0..2 each; they stay from war to war
enum Trait { NO_TRAIT, ESCORTED, HEAVY, NIGHT_FIGHTER, STORM_SAILOR, RICH, BESIEGER, STUBBORN, TRAITS };
enum Weakness { WEAK_HULL, FEW_ESCORTS, GREEDY, UNPOPULAR, WEAKNESSES };   // only counts once the player knows it
enum Trophy { T_PAY, T_WAGES, T_FLEET, T_HUNTERS, T_SUPPLY, T_MEN, T_LOSS, T_SIEGE, TROPHIES };
enum ReqKind { NOTE, OBJECTIVE, MARK, UNMARK, MONEY, FIGHT, CAPTAIN };
enum { TURN = 600, OFFERS = 5, NEAR_PLACE = 900, NEAR_SIEGE = 2000, NEAR_SPOT = 350, MOST_ALLIES = 4 };

struct PlaceDef { string name; float x, y; bool port; int wealth; };   // wealth 1..5
struct Spot { float x, y; };
// money: the real amount every second, or -1 when it can't be read.
struct World { bool sea = false, busy = true; float x = 0, y = 0; int wanted = 0, money = 0; bool allies = false; /* fixed for a build, never by situation */ bool (*open)(void*, float, float) = nullptr; void* ctx = nullptr; };
// NOTE: n 1 = for the news list only, 0 = also shown on screen. FIGHT: n strength 1..12, power, captain index or -1, place or -1. CAPTAIN: the captain changed (new man, level, side, state): read caps[captain].
// For FIGHT also: escorts +1 or -1 on the usual number, hull of the flagship in percent, heavy flagship (one class up), night, storm, allies = the player's captains who fight along, guard = a supply ship to protect (if it sinks: ESCAPED).
struct Request { ReqKind kind; string title, text; int n = 0, power = -1, captain = -1, place = -1; float x = 0, y = 0; int escorts = 0, hull = 100; vector<int> allies; bool heavy = false, night = false, storm = false, guard = false; };

struct Hold { int owner = SPAIN, garrison = 50, supply = 70, works = 1, post[3] = { -1, -1, -1 }; int siegeBy = -1, siegeCap = -1, siegeStr = 0, siegeLeft = 0, quiet = 0, tribute = 0, starving = 0, up[UPGRADES] = { 0, 0, 0, 0 }; bool met = false; };   // met: the relief of this siege has started by itself once
struct Cap { int power = PIRATES, level = 1, state = READY, back = 0, post = -1, grudge = 0, beatYou = 0, beaten = 0, born = 0, loot = 0, held = -1; bool known = false; };   // known: the player knows the weakness                       // held: the side that caught this sworn captain                                  // loot: money taken from the player, paid back when beaten
struct Step { int kind; float x = 0, y = 0; int place = -1, n = 0, power = -1, captain = -1; };
struct Contract { int type = -1, power = -1, place = -1, captain = -1, strength = 1, rules = 0, minutes = 0, pay = 0; vector<Step> steps; };

inline int Clamp(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }
inline const char* PowerName(int p) { static const char* n[] = { "Spain", "Britain", "You", "Pirates" }; return p >= 0 && p < POWERS ? n[p] : "None"; }
inline const char* PowerAdj(int p) { static const char* n[] = { "Spanish", "British", "your", "pirate" }; return p >= 0 && p < POWERS ? n[p] : ""; }

class War {
public:
    vector<PlaceDef> places; vector<Spot> spots; vector<Hold> holds; vector<Cap> caps;
    vector<string> names;                       // captain names, kept by the host: names[i] belongs to caps[i]
    int chest[POWERS] = { 260, 240, 0, 160 }, level = 1, wars = 0, turns = 0, done = 0, failed = 0;
    vector<Contract> offers; Contract active; bool on = false; int step = 0, used = 0; bool seen = false; int target = -1; int bounty[POWERS] = { 0, 0, 0, 0 }, truce[POWERS] = { 0, 0, 0, 0 }, base[BASEWORKS] = { 0, 0, 0 }, fleetTo = -1, fleetIn = 0, fleetPaid = 0, unpaid = 0; vector<int> allies, moved; unsigned trophies = 0;    // bounty: what a side offers for the player. target: the place the player wants next; most contracts then aim at it. allies: the player's captains who sail with the player. moved: after Restore of a save with more captains, moved[slot] = the slot this captain had in that save; the host sorts its own list the same way, then clears it

    void Start(const vector<PlaceDef>& p, const vector<Spot>& s, int captains, uint32_t seed);
    void Second(const World& w);
    vector<Request> Take() { vector<Request> r; r.swap(out); return r; }
    // reports from the host
    void Fought(Result r);                                       // the FIGHT this class asked for has ended: a contract's, or a hunter squad's
    void Shape(Request& r, int rules = 0) const;                 // fills in how a fight looks; the host calls it for its own fights with a captain too (set captain first)
    void CaptainFought(int cap, Result r);                       // any other fight against a captain (ambush, hunt from the chart)
    void Sank(int power, int strength) { Hurt(power, 3 + strength); Want(power, 20 * strength); }   // any other warship the player beat
    bool Haul();
    void Taken(int place) { Capture(place, PLAYER, -1); }        // the player took the fort the game's own way
    void SetSides(const vector<int>& owner) { for (size_t i = 0; i < owner.size() && i < holds.size(); ++i) if (owner[i] != holds[i].owner) Capture((int)i, owner[i], -1, true); out.clear(); }
    // page actions; each returns a short line
    string Aim(int place); string Accept(int offer); string Drop(); string Assault(int place); string Reinforce(int place, int money); string Resupply(int place, int money); string Fortify(int place, int money); string PostCaptain(int cap, int place); string PayBounty(int power, int money); string Spy(int cap, int money); string CallCaptain(int cap);
    // ways to spend; the cost functions say what a row shows, 0 = not possible now
    string Build(int place, int upgrade, int money); string BuildBase(int work, int money); string Outfit(int cap, int money); string Ransom(int cap, int money); string HireFleet(int place, int money); string Bribe(int place, int money); string Truce(int power, int money);
    int BuildCost(int p, int u) const { static const int c[] = { 1500, 4000, 9000 }; const Hold& h = holds[p]; return h.owner != PLAYER || h.up[u] > 2 ? 0 : c[h.up[u]]; }
    int BaseCost(int w) const { static const int c[BASEWORKS][2] = { { 8000, 20000 }, { 4000, 10000 }, { 6000, 15000 } }; return base[w] > 1 ? 0 : c[w][base[w]]; }
    int OutfitCost(int c) const { return caps[c].power != PLAYER || caps[c].state != READY || caps[c].level >= MostLevel() ? 0 : 500 * caps[c].level; }
    int RansomCost(int c) const { return caps[c].held < 0 || caps[c].state != HURT ? 0 : 300 * caps[c].level; }
    int FleetCost(int p) const { const Hold& h = holds[p]; return fleetTo >= 0 || (h.owner == PLAYER ? h.siegeBy < 0 : truce[h.owner] > 0) ? 0 : (1500 + 250 * (h.owner == PLAYER ? h.siegeStr : AssaultStrength(p))) * (100 - 15 * base[DOCK] - (Has(T_FLEET) ? 20 : 0)) / 100; }
    int BribeCost(int p) const { const Hold& h = holds[p]; return h.owner == PLAYER || h.post[0] < 0 || Taken_(h.post[0]) ? 0 : (Weak(h.post[0], GREEDY) ? 350 : 700) * caps[h.post[0]].level; }
    int TruceCost(int p) const { if (p == PLAYER || truce[p] > 0 || (squad && squadBy == p) || (fleetTo >= 0 && holds[fleetTo].owner == p) || (on && fighting && active.steps[step].power == p)) return 0; for (auto& h : holds) if (h.owner == PLAYER && h.siegeBy == p) return 0; return 3000 + 500 * level + bounty[p]; }
    // trait and weakness follow from the slot and the man in it, so nothing has to be saved
    int Mix(int c, int salt) const { uint32_t v = (uint32_t)(c * 7919 + caps[c].born * 104729 + salt) * 2654435761u; return (int)((v ^ v >> 15) >> 3 & 0xffffff); }
    int TraitOf(int c) const { const int v = Mix(c, 17) % 10; return v < TRAITS ? v : NO_TRAIT; } int WeaknessOf(int c) const { const int w = Mix(c, 91) % WEAKNESSES; return w == FEW_ESCORTS && TraitOf(c) == ESCORTED ? WEAK_HULL : w; }
    bool Weak(int c, int w) const { return c >= 0 && caps[c].known && WeaknessOf(c) == w; } bool Has(int trophy) const { return (trophies >> trophy & 1) != 0; }
    int SpyCost(int c) const { return caps[c].known || caps[c].power == PLAYER || caps[c].state == DEAD ? 0 : 200 * caps[c].level; }
    static const char* TraitName(int t) { static const char* n[] = { "none", "one more escort", "heavier flagship", "fights at night", "fights in storms", "double pay", "strong in sieges", "if spared, joins only after three defeats" }; return n[t]; }
    static const char* WeaknessName(int w) { static const char* n[] = { "weak hull", "one escort less", "takes bribes, half price", "loses twice the garrison" }; return n[w]; }
    static const char* TrophyName(int t) { static const char* n[] = { "contract pay +10 %", "wages -15 %", "hired fleets -20 %", "hunters come less often", "supply runs +10", "garrison limit +5", "half the loss when sunk", "6 more minutes in a siege" }; return n[t]; }
    bool With(int c) const { for (int a : allies) if (a == c) return true; return false; } void Leave(int c) { for (size_t i = 0; i < allies.size();) if (allies[i] == c) allies.erase(allies.begin() + i); else ++i; } int Sworn() const { int n = 0; for (auto& c : caps) n += c.power == PLAYER && c.state != DEAD; return n; }
    int SwornLimit() const { return 8 + 2 * base[HALL]; } int SiegeTime() const { return 18 + 6 * base[LOOKOUT] + (Has(T_SIEGE) ? 6 : 0); }
    int Wages() const { int n = 0; for (auto& h : holds) if (h.owner == PLAYER) n += 8 + h.garrison / 8; for (auto& c : caps) if (c.power == PLAYER && c.state != DEAD && c.held < 0) n += 4 * c.level; for (int a : allies) n += 4 * caps[a].level; return Has(T_WAGES) ? n * 85 / 100 : n; } int Collect(); string NewWar();
    // page texts
    string Title(const Contract& c) const; string Text(const Contract& c) const; string Objective() const;
    vector<string> PlaceLines(int place) const, CaptainLines(int cap) const, WarLines() const;
    // rules other code and tests read
    int Count(int power) const { int n = 0; for (auto& h : holds) n += h.owner == power; return n; }
    int AssaultStrength(int p) const { const Hold& h = holds[p]; const int c = h.post[0]; return Clamp(1 + h.garrison / 11 + h.works / 2 + (c >= 0 ? 1 + caps[c].level / 4 : 0) + Guards(h) - (h.supply < 20 ? 2 : 0), 1, 12); }
    int MostMen(const Hold& h) const { return Clamp(60 + 8 * h.works + 6 * h.up[BARRACKS] + (Has(T_MEN) ? 5 : 0), 0, 100); } int ReinforceBy(const Hold& h) const { return Clamp(MostMen(h) - h.garrison, 0, 10); } static int ResupplyBy(const Hold& h) { return Clamp(100 - h.supply, 0, 25); }
    static int Part(int full, int by, int most) { return by <= 0 ? full : (full * by / most + 9) / 10 * 10; }   // you pay for what fits, rounded up to 10 R
    int ReinforceCost(const Hold& h) const { return Part(200 + 5 * h.garrison, ReinforceBy(h), 10); } int ResupplyCost(const Hold& h) const { return Part(150 + 50 * h.works, ResupplyBy(h), 25); } int FortifyCost(const Hold& h) const { return 1000 * Clamp(h.works, 1, 5); }
    bool Raise(Cap& c) const { if (c.level >= MostLevel()) return false; ++c.level; return true; }   // one level up to the limit; never down
    static int HunterLevel(int b) { return b >= 3000 ? 3 : b >= 1200 ? 2 : b >= 250 ? 1 : 0; }   // 0: no hunters
    int LossIfSunk(int power, int money) const { return money <= 0 ? 0 : Clamp(money / 10 + (power >= 0 && power < POWERS ? bounty[power] : 0), 0, money / 2) / (Has(T_LOSS) ? 2 : 1); }
    bool Won() const { return crowned != 0 || Count(PLAYER) == (int)holds.size(); }   // every place was yours; stays true until you hold fewer than half
    int MostLevel() const { return Clamp(7 + level, 8, 12); }
    void last_(const World& w) { last = w; }   // tests
    string Save() const; bool Restore(const string& s);
    static vector<int> Thin(int nc, vector<Hold>& H, vector<Cap>& C, vector<Contract>& O, Contract* A, vector<int>& al);   // a save with more captains than this build has
private:
    vector<Request> out; World last; uint32_t rng = 1; int now = 0, offerAt = 0, pushTurns = 0, sincePush = 0, losing = 0, crowned = 0, relieve = -1, rest = 0, calm = 0, huntIn = 0, squadBy = -1, squadCap = -1, squadN = 0; bool fighting = false, resume = false, squad = false;
    uint32_t R() { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return rng; } int Rand(int n) { return n > 0 ? (int)(R() % (uint32_t)n) : 0; }
    static int Guards(const Hold& h) { return (h.post[1] >= 0) + (h.post[2] >= 0); }
    bool Taken_(int c) const { if (c < 0) return false; if (on) for (auto& s : active.steps) if (s.captain == c) return true; return (on && active.captain == c) || (squad && squadCap == c) || With(c); }   // in a contract or a hunter squad: nothing else may happen to them
    bool Besieging(int c) const { for (auto& h : holds) if (h.siegeBy >= 0 && h.siegeCap == c) return true; return false; }
    int Sieges(int owner) const { int n = 0; for (auto& h : holds) n += h.siegeBy >= 0 && (owner < 0 || h.owner == owner); return n; }
    bool Open(float x, float y) const { return !last.open || last.open(last.ctx, x, y); }
    string Name(int c) const { return c >= 0 && c < (int)names.size() ? names[c] : "a captain"; }
    void Say(const string& t, const string& x) { Request r; r.kind = NOTE; r.n = t == "War news" ? 1 : 0; r.title = t; r.text = x; out.push_back(r); }
    void Told(int cap) { Request r; r.kind = CAPTAIN; r.captain = cap; out.push_back(r); }
    void Pay(int n) { if (!n) return; Request r; r.kind = MONEY; r.n = n; out.push_back(r); last.money += n; }
    void Hurt(int power, int n) { if (power >= 0 && power < POWERS) chest[power] = Clamp(chest[power] - n, 0, 2000); }
    void Unpost(int c) { const int p = caps[c].post; if (p >= 0) for (int& s : holds[p].post) if (s == c) s = -1; caps[c].post = -1; }
    void Want(int power, int n) { if (power < 0 || power >= POWERS || power == PLAYER) return; if (truce[power] > 0) { truce[power] = 0; Say("Truce broken", string(PowerName(power)) + (power == PIRATES ? " are" : " is") + " your enemy again."); } const int was = HunterLevel(bounty[power]); bounty[power] = Clamp(bounty[power] + n, 0, 6000); if (HunterLevel(bounty[power]) > was) { Say("Bounty", string(PowerName(power)) + (power == PIRATES ? " offer " : " offers ") + std::to_string(bounty[power]) + " R for you. Hunters: level " + std::to_string(HunterLevel(bounty[power])) + "."); if (!was) huntIn = huntIn > 0 && huntIn < 180 ? huntIn : 180; } }
    void Learn(int c) { if (c >= 0 && !caps[c].known && caps[c].power != PLAYER) { caps[c].known = true; Told(c); Say("Weakness found", Name(c) + ": " + WeaknessName(WeaknessOf(c)) + "."); } }
    void Robbed(int power, int cap); void Hunters(); void PayWages(); void FleetArrives(); void Win(const char* why); void AllyAfter(Result q); void News(const string& t, const string& x) { Say(t, x); out.back().n = 1; }
    void Beat(int cap, Result r); void Capture(int place, int power, int cap, bool quietly = false); void EndSiege(Hold& h, int quiet) { h.siegeBy = h.siegeCap = -1; h.siegeStr = h.siegeLeft = 0; h.quiet = quiet; h.met = false; }
    void Turn(); void Settle(int place); bool Besiege(int power); void Fill(); bool Make(int type, Contract& c); bool Spot_(float x, float y, float lo, float hi, float& ox, float& oy);
    void Begin(); void Next(); void End(bool ok); void ClearGoal(); int PayFor(int type, int strength, int rules) const;
    bool Valid(const Contract& c) const;
};

// ---- setting up -------------------------------------------------------------------------------------------------------------
inline void War::Start(const vector<PlaceDef>& p, const vector<Spot>& s, int captains, uint32_t seed)
{
    places = p; spots = s; rng = seed ? seed : 1; holds.assign(p.size(), Hold()); caps.assign(captains, Cap());
    for (size_t i = 0; i < holds.size(); ++i) { Hold& h = holds[i]; h.owner = i % 5 == 4 ? PIRATES : (p[i].y > 0 ? SPAIN : BRITAIN); h.works = Clamp((p[i].wealth + 1) / 2 + Rand(2), 1, 4); h.garrison = 35 + Rand(30); h.supply = 50 + Rand(40); }
    for (int i = 0; i < captains; ++i) { caps[i].power = i % 3 == 0 ? SPAIN : i % 3 == 1 ? BRITAIN : PIRATES; caps[i].level = 1 + Rand(5) + (i % 7 == 0 ? 3 : 0); }
    for (int& b : bounty) b = 0; for (int& t : truce) t = 0; fleetTo = -1; fleetIn = unpaid = 0; allies.clear(); moved.clear(); calm = huntIn = 0; squad = false;
}
inline void War::Capture(int place, int power, int cap, bool quietly)
{
    if (place < 0 || place >= (int)holds.size()) return; Hold& h = holds[place]; const int from = h.owner; if (from == power) { EndSiege(h, 4); return; } if (place == target && power == PLAYER) target = -1;
    for (int s : h.post) if (s >= 0) { const int c = s; Unpost(c); if (from == PLAYER && Rand(100) < 35) { caps[c].state = DEAD; caps[c].back = 40; if (!quietly) Say("Captain lost", Name(c) + " fell with " + places[place].name + "."); } else { caps[c].state = HURT; caps[c].back = 20 + Rand(20); if (from == PLAYER && power != PLAYER) { caps[c].held = power; caps[c].back = 90; if (!quietly) Say("Captain caught", Name(c) + " is held by " + PowerName(power) + ". Ransom: " + std::to_string(RansomCost(c)) + " R, within 90 minutes."); } } if (!quietly) Told(c); }
    h.owner = power; h.garrison = 40; h.supply = power == PLAYER ? 70 : 45; h.tribute = 0; h.starving = 0; if (h.works > 1 && Rand(2)) --h.works; for (int& u : h.up) if (u) --u; EndSiege(h, 3);
    if (cap >= 0 && caps[cap].state == READY && caps[cap].power == power && !(on && Taken_(cap))) { Unpost(cap); caps[cap].post = place; h.post[0] = cap; Raise(caps[cap]); }
    Hurt(from, 25); if (quietly) return; if (power == PLAYER) Want(from, 500);
    if (power == PLAYER) Say("Place taken", places[place].name + " is yours."); else if (from == PLAYER) Say("Place lost", string(PowerName(power)) + " took " + places[place].name + "."); else Say("War news", string(PowerName(power)) + " took " + places[place].name + " from " + PowerName(from) + ".");
    if (power == PLAYER && Count(PLAYER) == (int)holds.size() && !crowned) { crowned = 1; ++wars; Win("War won"); Say("Every place is yours", "Wars won: " + std::to_string(wars) + ". Expect a counter-attack. Start a new war on the war page."); sincePush = 999; }
}
// A captain the player beat. Killed or sunk: gone, a new one follows. Spared: comes back, and may change sides.
inline void War::Beat(int c, Result r)
{
    if (c < 0 || c >= (int)caps.size()) return; Cap& k = caps[c]; const int p = k.post, side = k.power;
    if (r == LOST) { const bool up = Raise(k); ++k.beatYou; k.grudge = Clamp(k.grudge + 1, 0, 5); if (side != PLAYER) chest[side] = Clamp(chest[side] + 10, 0, 2000); Told(c); Say(up ? "Captain promoted" : "Captain beat you", Name(c) + " beat you. Level " + std::to_string(k.level) + "."); return; }
    if (r == ESCAPED || k.state == DEAD) return;
    if (k.loot > 0) { Say("Money recovered", "+" + std::to_string(k.loot) + " R from " + Name(c) + "."); Pay(k.loot); k.loot = 0; }
    const int lvl = k.level; const bool twice = Weak(c, UNPOPULAR); k.known = true; if (side != PLAYER && lvl >= 8 && Rand(100) < 35) Win(Name(c).c_str()); Want(side, (r == WON_SPARED || r == WON_JOINED ? 20 : 60) * k.level); ++k.beaten; Hurt(side, 8 + 2 * k.level); if (p >= 0 && side != PLAYER) { holds[p].garrison = Clamp(holds[p].garrison - (twice ? 24 : 12), 0, 100); if (holds[p].post[0] != c) Learn(holds[p].post[0]); Say("Post empty", Name(c) + " no longer guards " + places[p].name + "."); }
    Unpost(c);
    const bool room = Sworn() < SwornLimit();
    if (r == WON_JOINED && side != PLAYER && room) { k.power = PLAYER; k.grudge = 0; k.state = READY; const bool sail = last.allies && (int)allies.size() < MOST_ALLIES; if (sail) allies.push_back(c); Say("Captain joins you", Name(c) + (sail ? " sails with you now, in this ship." : " now fights for you. Give an order on the captains page.")); }
    else if (r == WON_SPARED || r == WON_JOINED) {
        if (r == WON_JOINED && side != PLAYER) Say("No room", "You have " + std::to_string(Sworn()) + " of " + std::to_string(SwornLimit()) + " captains. " + Name(c) + " was let go.");
        if (r == WON_SPARED && side != PLAYER && room && Rand(100) < (TraitOf(c) == STUBBORN && k.beaten < 3 ? 0 : Clamp(15 + 25 * (k.beaten - 1) - 10 * k.grudge + (WeaknessOf(c) == GREEDY ? 20 : 0), 5, 75))) { k.power = PLAYER; k.grudge = 0; k.state = READY; Say("Captain joins you", Name(c) + " now fights for you. Give an order on the captains page."); }
        else { k.state = HURT; k.back = 25 + Rand(20); k.level = Clamp(k.level - 1, 1, 12); if (side != PLAYER && Rand(100) < 35) k.grudge = Clamp(k.grudge + 1, 0, 5); }
    } else { k.state = DEAD; k.back = caps.size() < 25 ? 15 + Rand(20) : 30 + Rand(30); int heir = -1; if (side != PLAYER && Rand(100) < 40) for (size_t i = 0; i < caps.size(); ++i) if (caps[i].power == side && caps[i].state == READY && !caps[i].grudge && caps[i].post < 0 && (heir < 0 || caps[i].level > caps[heir].level)) heir = (int)i;
        if (heir >= 0) { caps[heir].grudge = 1; Told(heir); Say("New rival", Name(heir) + ", " + PowerName(side) + ", level " + std::to_string(caps[heir].level) + "."); } }   // a comrade takes it up
    Told(c);
}
// Sunk in a fight against a side: a tenth of the money and the bounty, at most half the money. The bounty is settled with it.
inline void War::Robbed(int p, int c)
{
    if (p < 0 || p >= POWERS || p == PLAYER) return; const int n = LossIfSunk(p, last.money); bounty[p] = 0; if (n <= 0) return; if (c >= 0) { caps[c].loot += n; Told(c); } else chest[p] = Clamp(chest[p] + n / 20, 0, 2000);
    Say("You were sunk", (c >= 0 ? Name(c) : string(PowerName(p))) + " took " + std::to_string(n) + " R." + (c >= 0 ? " Beat them to get it back." : "")); Pay(-n);
}
// Hunters: a side with a bounty on the player sends a squad. It costs the side money, and it never comes during a fight or on top of another one.
inline void War::Hunters()
{
    if (squad || fighting || last.busy || !last.sea || last.wanted > 0) return; ++calm; if (huntIn > 0) --huntIn; if (calm < 180 || huntIn > 0) return;
    if (on && ((active.rules & UNSEEN) || active.type == RELIEF || active.type == ASSAULT || active.steps[step].kind == FIGHT_STEP)) return; int p = -1; for (int i = 0; i < POWERS; ++i) if (i != PLAYER && HunterLevel(bounty[i]) && truce[i] <= 0 && chest[i] >= 20 && (p < 0 || bounty[i] > bounty[p])) p = i; if (p < 0) return;
    const int l = HunterLevel(bounty[p]); int c = -1; if (l > 1) for (size_t i = 0; i < caps.size(); ++i) if (caps[i].power == p && caps[i].state == READY && caps[i].post < 0 && !Besieging((int)i) && !Taken_((int)i) && caps[i].grudge && (c < 0 || caps[i].grudge > caps[c].grudge)) c = (int)i;
    squad = true; squadBy = p; squadCap = c; squadN = c >= 0 ? caps[c].level : Clamp(1 + 2 * l + level / 3 + Rand(2), 1, 12); huntIn = (l == 3 ? 480 : l == 2 ? 660 : 900) * (Has(T_HUNTERS) ? 3 : 2) / 2; chest[p] -= 5;
    Say("Hunters", (c >= 0 ? Name(c) + (p == PIRATES ? ", pirates" : string(", ") + PowerName(p)) + ", is coming for you." : string(p == PIRATES ? "Pirate" : PowerAdj(p)) + " ships are coming for you.") + " Strength " + std::to_string(squadN) + " of 12.");
    Request r; r.kind = FIGHT; r.n = squadN; r.power = p; r.captain = c; Shape(r, 0); out.push_back(r); Request o; o.kind = OBJECTIVE; o.text = c >= 0 ? "Defeat " + Name(c) : string("Defeat the ") + PowerAdj(p) + " hunters"; out.push_back(o);
}
inline void War::CaptainFought(int c, Result r) { if (c < 0 || c >= (int)caps.size()) return; const int side = caps[c].power; AllyAfter(r); calm = 0; Beat(c, r); if (r == LOST) Robbed(side, c); if (on && !fighting && (active.type == HUNT || active.type == OFFICER) && active.captain == c && r <= WON_SUNK) End(true); }

// ---- the war's clock: a turn is ten played minutes ------------------------------------------------------------------------------
inline void War::Settle(int i)
{
    Hold& h = holds[i]; const int c = h.siegeCap, by = h.siegeBy; int def = h.garrison / 9 + h.works + (h.owner == PLAYER ? 2 * h.up[GUNS] : 0) + (h.supply < 20 ? -2 : 0); if (h.post[0] >= 0) def += caps[h.post[0]].level / 3; def += Guards(h);
    if (Rand(100) < Clamp(50 + (h.siegeStr - def) * 9, 6, 92)) { Capture(i, by, c); return; }
    h.garrison = Clamp(h.garrison - 3 * h.siegeStr, 0, 100); h.supply = Clamp(h.supply - 15, 0, 100); EndSiege(h, 4);
    if (h.owner == PLAYER) Say("Siege over", places[i].name + " held."); if (c >= 0 && caps[c].state == READY && caps[c].power == by && Rand(100) < 40) { caps[c].state = HURT; caps[c].back = 25; Told(c); }
}
inline bool War::Besiege(int p)
{
    int best = -1, bs = 1 << 30; const int most = Count(PLAYER) >= 8 || (pushTurns > 0 && Count(PLAYER) >= 4) ? 2 : 1;
    for (size_t i = 0; i < holds.size(); ++i) { const Hold& h = holds[i]; if (h.owner == p || h.siegeBy >= 0 || h.quiet > 0 || (on && active.type == ASSAULT && active.place == (int)i)) continue; if (h.owner == PLAYER && (Sieges(PLAYER) >= most || rest > 0 || truce[p] > 0)) continue;
        const int s = h.garrison + h.supply / 3 + 6 * h.works - (h.owner == PLAYER ? 10 + (pushTurns > 0 ? 40 : 0) : 0) + Rand(50); if (s < bs) bs = s, best = (int)i; }
    if (best < 0) return false; int c = -1; for (size_t i = 0; i < caps.size(); ++i) if (caps[i].power == p && caps[i].state == READY && caps[i].post < 0 && !Besieging((int)i) && !Taken_((int)i) && (c < 0 || caps[i].level + 2 * caps[i].grudge > caps[c].level + 2 * caps[c].grudge)) c = (int)i;
    Hold& h = holds[best]; h.siegeBy = p; h.siegeCap = c; h.siegeStr = Clamp(2 + level / 2 + (c >= 0 ? caps[c].level / 4 : 0) + Rand(3) + (h.owner == PLAYER ? 2 + Count(PLAYER)/5 : 0) + (c >= 0 && TraitOf(c) == BESIEGER ? 2 : 0), 2, 12); h.siegeLeft = h.owner == PLAYER ? SiegeTime() : 18; if (h.owner == PLAYER) rest = pushTurns > 0 ? 1 : 2; chest[p] = Clamp(chest[p] - 60, 0, 2000);   // fewer sieges on the player, but heavier
    if (h.owner == PLAYER) { Say("Siege", string(PowerName(p)) + (p == PIRATES ? " attack " : " attacks ") + places[best].name + ". " + std::to_string(h.siegeLeft) + " minutes left."); offerAt = 0; } return true;
}
inline void War::Turn()
{
    ++turns; ++sincePush; if (rest > 0) --rest; const int mine = Count(PLAYER), all = (int)holds.size();
    if (mine * 100 >= all * 55 && sincePush > 30) { sincePush = 0; pushTurns = 8; level = Clamp(level + 1, 1, 10); for (int p = 0; p < POWERS; ++p) if (p != PLAYER) chest[p] = Clamp(chest[p] + 180 + 20 * level, 0, 2000); for (auto& c : caps) if (c.power != PLAYER && c.state == READY && Rand(2)) Raise(c); Say("Counter-attack", "War level " + std::to_string(level) + ". Expect more sieges."); }
    for (int& b : bounty) b = b > 0 ? Clamp(b - 10 - b / 50, 0, 6000) : 0; if (mine * 2 < all) crowned = 0; if (pushTurns > 0) --pushTurns; if (level > 1 && mine * 100 < all * 25) { if (++losing >= 24) { losing = 0; --level; Say("War level", "War level " + std::to_string(level) + ". The enemy fleets withdraw."); } } else losing = 0;
    for (int p = 0; p < POWERS; ++p) if (p != PLAYER) { int in = 8 + level; for (size_t i = 0; i < holds.size(); ++i) if (holds[i].owner == p) in += 2 + places[i].wealth; chest[p] = Clamp(chest[p] + in, 0, 600 + 100 * level); }
    for (size_t i = 0; i < holds.size(); ++i) { Hold& h = holds[i]; if (h.quiet > 0) --h.quiet; const bool sieged = h.siegeBy >= 0;
        if (h.owner == PLAYER) {                                   // the player's places eat their supplies: that is the attrition
            h.supply = Clamp(h.supply - (sieged ? 6 : Rand(4) < h.up[WAREHOUSE] ? 1 : 2), 0, 100); if (h.supply > 40 && !sieged && !unpaid && h.garrison < MostMen(h)) h.garrison = Clamp(h.garrison + 1 + h.up[BARRACKS], 0, MostMen(h)); if (h.supply == 0) { h.garrison = Clamp(h.garrison - 5, 0, 100); ++h.starving; } else h.starving = 0;
            if (h.supply <= 20 && h.supply > 16) Say("Supplies low", places[i].name + " needs supplies."); if (!sieged) { const int per = 3 * ((places[i].port ? 6 : 4) + 2 * places[i].wealth) * (4 + h.up[SHIPYARD]) / 4; h.tribute = Clamp(h.tribute + per, 0, 6 * per); }
            if (h.starving >= 4 && h.post[0] >= 0) { const int c = h.post[0]; Unpost(c); caps[c].power = PIRATES; Told(c); Say("Captain left", Name(c) + " left " + places[i].name + ": no supplies."); }
        } else if (!sieged && chest[h.owner] > 20) { if (h.supply < 90) { h.supply = Clamp(h.supply + ((int)i == target ? 3 : 6), 0, 100); --chest[h.owner]; } if (h.supply > 30 && h.garrison < (caps.size() < 25 ? 48 : 44) + 6 * h.works + 2 * level) { h.garrison += (int)i == target ? 2 : 4; chest[h.owner] -= 2; } if (h.works < 5 && chest[h.owner] > 350 && Rand(100) < 4) { ++h.works; chest[h.owner] -= 60; } }
    }
    PayWages(); int ready[POWERS] = {}, freeCap[POWERS] = {};
    for (size_t i = 0; i < caps.size(); ++i) { Cap& c = caps[i];
        if (c.state == READY) { ++ready[c.power]; freeCap[c.power] += c.post < 0; if (Rand(100) < 4 && c.level < Clamp(2 + level + (int)i % 4, 1, MostLevel())) { ++c.level; Told((int)i); } else if (c.level > 5 + level + (int)i % 3 && c.power != PLAYER && Rand(100) < 3) { --c.level; Told((int)i); } } }
    for (size_t i = 0; i < holds.size(); ++i) { Hold& h = holds[i]; if (h.owner == PLAYER) continue; for (int s = 0; s < 3; ++s) if (h.post[s] < 0 && freeCap[h.owner] > ((int)caps.size() < 25 ? 1 : 2) && Rand(100) < 45) { int b = -1; for (size_t k = 0; k < caps.size(); ++k) if (caps[k].power == h.owner && caps[k].state == READY && caps[k].post < 0 && !Taken_((int)k) && !caps[k].grudge && (b < 0 || (s == 0 ? caps[k].level > caps[b].level : Rand(2)))) b = (int)k; if (b >= 0) { if (Besieging(b)) continue; h.post[s] = b; caps[b].post = (int)i; --freeCap[h.owner]; } } }
    if (Rand(100) < 25) { const int a = Rand((int)caps.size()), b = Rand((int)caps.size()); if (a != b && !Taken_(a) && !Taken_(b) && caps[a].state == READY && caps[b].state == READY && caps[a].power != caps[b].power) { const bool w = Rand(caps[a].level + caps[b].level + 2) <= caps[a].level; const int x = w ? a : b, y = w ? b : a; Raise(caps[x]); Unpost(y); caps[y].state = HURT; caps[y].back = 30; Told(x); Told(y); Say("War news", Name(x) + " beat " + Name(y) + "."); } }
    const int chance = pushTurns > 0 ? 60 : 20; for (int p = 0; p < POWERS; ++p) if (p != PLAYER && chest[p] >= 100 + 5 * level && Sieges(-1) < 3 && Rand(100) < chance) Besiege(p);
}

// ---- contracts ------------------------------------------------------------------------------------------------------------------
inline int War::PayFor(int t, int s, int rules) const
{
    static const int base[TYPES] = { 250, 200, 350, 250, 250, 250, 350, 350, 250, 300, 300 }; int p = base[t] + (t == SALVAGE ? 40 : 110) * s; if (rules & TIMED) p = p * 5 / 4; if (rules & UNSEEN) p = p * 5 / 4; if (rules & ELITE) p = p * 3 / 2; if (rules & (NIGHT | STORM)) p = p * 5 / 4; if (Has(T_PAY)) p = p * 11 / 10; return p * (10 + level) / 200 * 10;
}
inline bool War::Spot_(float x, float y, float lo, float hi, float& ox, float& oy)
{
    vector<int> f; for (size_t i = 0; i < spots.size(); ++i) { const float d = hypotf(spots[i].x - x, spots[i].y - y); if (d >= lo && d <= hi && Open(spots[i].x, spots[i].y)) f.push_back((int)i); }
    if (f.empty()) return false; const Spot& s = spots[f[Rand((int)f.size())]]; ox = s.x; oy = s.y; return true;
}
inline bool War::Valid(const Contract& c) const
{
    if (c.captain >= 0 && (caps[c.captain].state != READY || caps[c.captain].power == PLAYER)) return false;
    if (c.type == OFFICER && caps[c.captain].post != c.place) return false;
    if (c.place >= 0) { const Hold& h = holds[c.place]; if (c.type == RELIEF) return h.owner == PLAYER && h.siegeBy == c.power; if (c.type == SUPPLY || c.type == ESCORT) return h.owner == PLAYER && (c.type == SUPPLY || last.allies); if (h.owner != c.power) return false; } return true;
}
inline bool War::Make(int t, Contract& c)
{
    c = Contract(); c.type = t; vector<int> f; auto pick = [&]() { return f[Rand((int)f.size())]; };
    auto close = [&]() { const int a = pick(), b = pick(); return hypotf(places[a].x - last.x, places[a].y - last.y) <= hypotf(places[b].x - last.x, places[b].y - last.y) ? a : b; };   // the nearer of two: less sailing
    auto place = [&](bool yours) { for (size_t i = 0; i < holds.size(); ++i) if ((holds[i].owner == PLAYER) == yours && Open(places[i].x, places[i].y)) f.push_back((int)i); };
    auto go = [&](float x, float y, int pl) { Step s; s.kind = GO; s.x = x; s.y = y; s.place = pl; c.steps.push_back(s); }; auto fight = [&](int n, int cap) { Step s; s.kind = FIGHT_STEP; s.n = Clamp(n, 1, 12); s.power = c.power; s.captain = cap; s.place = c.place; c.steps.push_back(s); };
    if (t != HUNT && t != OFFICER && t != RELIEF && t != SALVAGE) { if ((t == SUPPLY || t == ESCORT) && Rand(3)) { place(true); if (!f.empty()) { int b = f[0]; for (int i : f) if (holds[i].supply < holds[b].supply) b = i; f = { b }; } } else place(t == SUPPLY || t == ESCORT); if (f.empty()) return false; if (t != SUPPLY && t != ESCORT && target >= 0 && Rand(100) < 75) for (int i : f) if (i == target) { f = { target }; break; } }
    const int around = Clamp(2 + level / 2 + Rand(3), 1, 9); float x = 0, y = 0;
    switch (t) {
    case HUNT: { int b = -1; for (size_t i = 0; i < caps.size(); ++i) if (caps[i].state == READY && caps[i].power != PLAYER && caps[i].post < 0) { f.push_back((int)i); if (caps[i].grudge > 0 && (b < 0 || caps[i].grudge > caps[b].grudge)) b = (int)i; } if (f.empty()) return false; c.captain = b >= 0 && Rand(2) ? b : pick(); c.power = caps[c.captain].power; c.strength = caps[c.captain].level; fight(c.strength, c.captain); break; }
    case OFFICER: { for (size_t i = 0; i < caps.size(); ++i) if (caps[i].state == READY && caps[i].power != PLAYER && caps[i].post >= 0 && Open(places[caps[i].post].x, places[caps[i].post].y)) f.push_back((int)i); if (f.empty()) return false; c.captain = pick(); if (target >= 0) for (int i : f) if (caps[i].post == target && Rand(2)) c.captain = i; c.power = caps[c.captain].power; c.place = caps[c.captain].post; c.strength = Clamp(caps[c.captain].level, 1, 12); go(places[c.place].x, places[c.place].y, c.place); fight(c.strength, c.captain); break; }
    case PATROL: { c.place = close(); c.power = holds[c.place].owner; c.strength = around; go(places[c.place].x, places[c.place].y, c.place); fight(around, -1); fight(around + 1, -1); break; }
    case CONVOY: { c.place = close(); c.power = holds[c.place].owner; c.strength = around + 1; if (!Spot_(places[c.place].x, places[c.place].y, 1200, 4500, x, y)) return false; go(x, y, -1); fight(c.strength, -1); break; }
    case BLOCKADE: { c.place = close(); c.power = holds[c.place].owner; c.strength = around + 1; const PlaceDef& w = places[c.place]; if (!Spot_(w.x, w.y, 1200, 4500, x, y)) return false; float x2 = x, y2 = y; for (int i = 0; i < 12 && hypotf(x2 - x, y2 - y) < 1200; ++i) if (!Spot_(w.x, w.y, 1200, 4500, x2, y2)) return false; if (hypotf(x2 - x, y2 - y) < 1200) return false; go(x, y, -1); fight(around, -1); go(x2, y2, -1); fight(around + 1, -1); break; }   // two fleets on their way in, from two directions
    case SUPPLY: { c.place = close(); c.power = PLAYER; c.strength = around - 1; if (!Spot_(places[c.place].x, places[c.place].y, 1500, 6000, x, y)) return false; Step s; s.kind = HAUL; s.x = x; s.y = y; c.steps.push_back(s); fight(c.strength, -1); c.steps.back().power = Rand(2) ? SPAIN : BRITAIN; go(places[c.place].x, places[c.place].y, c.place); break; }
    case RELIEF: { for (size_t i = 0; i < holds.size(); ++i) if (holds[i].owner == PLAYER && holds[i].siegeBy >= 0 && (relieve < 0 || relieve == (int)i)) f.push_back((int)i); if (f.empty()) return false; c.place = pick(); const Hold& h = holds[c.place]; c.power = h.siegeBy; c.strength = h.siegeStr; go(places[c.place].x, places[c.place].y, c.place); fight(c.strength, h.siegeCap >= 0 && caps[h.siegeCap].state == READY && caps[h.siegeCap].power == h.siegeBy ? h.siegeCap : -1); break; }
    case RAID: { c.place = close(); c.power = holds[c.place].owner; if (holds[c.place].works < 1) return false; c.strength = around + 1; go(places[c.place].x, places[c.place].y, c.place); for (int n = -1; n < 2; ++n) fight(around + n, -1); c.rules |= TIMED; c.minutes = 15; break; }   // three fleets, each stronger than the last
    case SALVAGE: { if (!Spot_(last.x, last.y, 1500, 6000, x, y)) return false; Step s; s.kind = HAUL; s.x = x; s.y = y; c.steps.push_back(s); if (Rand(2)) { c.power = Rand(2) ? SPAIN : BRITAIN; c.strength = around; fight(around, -1); } break; }
    case ESCORT: { if (!last.allies) return false; c.place = close(); c.power = PLAYER; c.strength = around; if (!Spot_(places[c.place].x, places[c.place].y, 1500, 6000, x, y)) return false; const int e = Rand(2) ? SPAIN : BRITAIN; go(x, y, -1); fight(around - 1, -1); c.steps.back().power = e; go(places[c.place].x, places[c.place].y, c.place); fight(around, -1); c.steps.back().power = e; break; }   // your supply ship sails with you
    case ASSAULT: { c.place = pick(); break; }
    }
    if (t == ASSAULT) { const Hold& h = holds[c.place]; c.power = h.owner; c.strength = AssaultStrength(c.place); go(places[c.place].x, places[c.place].y, c.place); if (h.garrison > 45) fight(c.strength - 2, h.post[1]); fight(c.strength, h.post[0]); }
    if (t != RELIEF && t != ASSAULT) { if (t != HUNT && t != RAID && Rand(100) < 25) { c.rules |= TIMED; c.minutes = 12 + 4 * (int)c.steps.size(); } if (t == CONVOY && Rand(100) < 30) c.rules |= UNSEEN;
        if ((t == PATROL || t == CONVOY || t == BLOCKADE) && Rand(100) < 20) { c.rules |= ELITE; c.strength = Clamp(c.strength + 2, 1, 12); for (auto& s : c.steps) if (s.kind == FIGHT_STEP) s.n = Clamp(s.n + 2, 1, 12); } if ((t == PATROL || t == CONVOY || t == BLOCKADE || t == RAID || t == ESCORT) && Rand(100) < 30) c.rules |= Rand(2) ? NIGHT : STORM; }
    c.pay = PayFor(t, c.strength, c.rules); if (t == HUNT || t == OFFICER) { c.pay += 100 * caps[c.captain].grudge; if (TraitOf(c.captain) == RICH) c.pay *= 2; } return true;
}
inline void War::Fill()
{
    for (size_t i = 0; i < offers.size();) if (Valid(offers[i])) ++i; else offers.erase(offers.begin() + i);
    for (size_t p = 0; p < holds.size(); ++p) {                     // every siege on the player can be answered: one relief offer each, first in the list
        if (holds[p].owner != PLAYER || holds[p].siegeBy < 0 || !Open(places[p].x, places[p].y) || (on && active.type == RELIEF && active.place == (int)p)) continue; bool there = false; for (auto& o : offers) there |= o.type == RELIEF && o.place == (int)p; if (there) continue;
        Contract c; relieve = (int)p; if (Make(RELIEF, c)) offers.insert(offers.begin(), c); relieve = -1; }
    if (offers.size() >= OFFERS && now >= offerAt) for (size_t i = 0; i < offers.size(); ++i) if (offers[i].type != RELIEF) { offers.erase(offers.begin() + i); break; }
    for (int tries = 0; tries < 60 && offers.size() < OFFERS; ++tries) {
        static const int weight[TYPES] = { 22, 14, 16, 10, 12, 0, 8, 8, 14, 10, 12 }; int sum = 0; for (int w : weight) sum += w; int r = Rand(sum), t = 0; while (r >= weight[t]) r -= weight[t++];
        Contract c; if (!Make(t, c)) continue; bool twin = on && active.type == t && active.place == c.place && active.captain == c.captain; int same = 0; for (auto& o : offers) { twin |= o.type == t && o.place == c.place && o.captain == c.captain; same += o.type == t; } if (twin || same >= 2) continue; offers.push_back(c);
    }
    offerAt = now + 900;
}
inline void War::ClearGoal() { Request r; r.kind = UNMARK; out.push_back(r); }
inline void War::Begin()
{
    fighting = false; ClearGoal(); if (step >= (int)active.steps.size()) { End(true); return; } const Step& s = active.steps[step];
    if (s.kind == GO || s.kind == HAUL) { Request r; r.kind = MARK; r.x = s.x; r.y = s.y; r.title = Title(active); out.push_back(r); }
    if (squad) return; Request o; o.kind = OBJECTIVE; o.text = Objective(); out.push_back(o);   // the hunters' line stays until they are beaten
}
inline void War::Next() { ++step; Begin(); }
inline string War::Accept(int i)
{
    const bool swap = on && !fighting && i >= 0 && i < (int)offers.size() && offers[i].type == RELIEF;   // a siege can't wait: the current contract goes back on the list
    if (on && !swap) return "Finish or drop your current contract first."; if (i < 0 || i >= (int)offers.size()) return "This contract is no longer available."; if (!Valid(offers[i])) { Fill(); return "This contract is no longer available."; }
    const Contract c = offers[i]; if (c.type == RELIEF) holds[c.place].met = true; offers.erase(offers.begin() + i); if (swap && active.type != ASSAULT) offers.push_back(active); active = c; on = true; step = used = 0; seen = false; Begin(); return "Contract accepted.";
}
inline string War::Aim(int p)
{
    if (p < 0 || p >= (int)holds.size() || p == target) { target = -1; return "Target cleared."; } if (holds[p].owner == PLAYER) return "This place is already yours."; if (!Open(places[p].x, places[p].y)) return "Those waters are not open to you yet.";
    target = p; offers.clear(); Fill(); return "Target set: " + places[p].name + ".";
}
inline string War::Drop() { if (!on) return "You have no contract."; End(false); return "Contract dropped."; }
inline string War::Assault(int p)
{
    if (p < 0 || p >= (int)holds.size() || holds[p].owner == PLAYER) return "This place is already yours."; if (on) return "Finish or drop your current contract first."; if (!Open(places[p].x, places[p].y)) return "Those waters are not open to you yet."; if (holds[p].siegeBy >= 0) return "Another fleet is attacking this place.";
    Contract c; bool ok = false; for (int i = 0; i < 400 && !ok; ++i) ok = Make(ASSAULT, c) && c.place == p; if (!ok) return "Not possible now."; active = c; on = true; step = used = 0; seen = false; Begin(); return "Assault started.";
}
inline void War::End(bool ok)
{
    const Contract c = active; on = false; fighting = false; ClearGoal(); if (!squad) { Request o; o.kind = OBJECTIVE; out.push_back(o); } offerAt = 0;
    if (!ok) { ++failed; Say("Contract failed", Title(c)); if (c.type == ASSAULT && c.place >= 0) holds[c.place].garrison = Clamp(holds[c.place].garrison + 4, 0, 100); return; }
    ++done; string what; char t[96];
    if (c.place >= 0) { Hold& h = holds[c.place]; auto cut = [&](int& v, int n, const char* w) { const int b = v; v = Clamp(v - n, 0, 100); snprintf(t, sizeof t, " %s: %s %d to %d.", places[c.place].name.c_str(), w, b, v); what += t; };
        if (h.owner == c.power || c.type == RELIEF || c.type == SUPPLY || c.type == ESCORT) switch (c.type) { case PATROL: cut(h.garrison, 8 + 2 * c.strength, "garrison"); break; case CONVOY: cut(h.supply, 18 + 2 * c.strength, "supplies"); break; case BLOCKADE: cut(h.supply, 30, "supplies"); cut(h.garrison, 8, "garrison"); break; case SUPPLY: cut(h.supply, Has(T_SUPPLY) ? -50 : -40, "supplies"); break; case ESCORT: cut(h.supply, -35, "supplies"); cut(h.garrison, -10, "garrison"); break; case OFFICER: break;
            case RAID: cut(h.works, 1, "defences"); cut(h.garrison, 6 + c.strength, "garrison"); Learn(h.post[0]); break; case RELIEF: EndSiege(h, 10); cut(h.garrison, -10, "siege broken, garrison"); Hurt(c.power, 30); break; case ASSAULT: Capture(c.place, PLAYER, -1); break; } }
    snprintf(t, sizeof t, "+%d R.", c.pay); Say("Contract done", string(t) + what); Pay(c.pay); Fill();
}
inline void War::Fought(Result r)
{
    if (squad || (on && fighting)) AllyAfter(r); calm = 0; if (squad) {
        squad = false; if (squadCap >= 0) Beat(squadCap, r); if (r <= WON_SUNK) { Hurt(squadBy, squadN); Want(squadBy, 15 * squadN); const int n = 40 * squadN; Say("Hunters beaten", "+" + std::to_string(n) + " R."); Pay(n); } else if (r == LOST) Robbed(squadBy, squadCap);
        if (squadCap >= 0 && r <= WON_SUNK && on && (active.type == HUNT || active.type == OFFICER) && active.captain == squadCap) { End(true); return; } Request o; o.kind = OBJECTIVE; o.text = Objective(); out.push_back(o); return; }
    if (!on || !fighting) return; fighting = false; const Step s = active.steps[step]; if (s.captain >= 0) Beat(s.captain, r); if (r <= WON_SUNK) { Hurt(s.power, 8 + 3 * s.n); Want(s.power, 40 * s.n); } else if (r == LOST) Robbed(s.power, s.captain);
    if (r <= WON_SUNK) Next(); else End(false);
}
inline bool War::Haul() { if (!on || active.steps[step].kind != HAUL || hypotf(active.steps[step].x - last.x, active.steps[step].y - last.y) > 250) return false; Next(); return true; }

inline void War::Second(const World& w)
{
    last = w; ++now;
    if (now % 60 == 0) { for (int& t : truce) if (t > 0 && --t == 0) Say("Truce over", string(PowerName((int)(&t - truce))) + " can attack you again."); if (fleetTo >= 0 && --fleetIn <= 0) FleetArrives();
        for (size_t i = 0; i < holds.size(); ++i) if (holds[i].siegeBy >= 0 && --holds[i].siegeLeft <= 0 && !(on && fighting && active.place == (int)i)) Settle((int)i);
        for (size_t i = 0; i < caps.size(); ++i) { Cap& c = caps[i]; if (c.state != READY && --c.back <= 0) { if (c.held >= 0) { c.held = -1; if (Rand(2)) { c.state = DEAD; c.back = 30; Say("Captain lost", Name((int)i) + " was not ransomed."); Told((int)i); continue; } Say("Captain back", Name((int)i) + " escaped."); } if (c.state == DEAD) { int n[POWERS] = {}; for (auto& k : caps) if (k.state != DEAD) ++n[k.power]; int p = PIRATES; if (n[SPAIN] <= n[BRITAIN] && n[SPAIN] <= n[p]) p = SPAIN; else if (n[BRITAIN] <= n[p]) p = BRITAIN; const int b = c.born + 1; c = Cap(); c.born = b; c.power = p; c.level = Clamp(1 + Rand(3) + level / 2, 1, MostLevel()); Hurt(p, 15); } c.state = READY; c.back = 0; Told((int)i); } } }
    if (now % TURN == 0) Turn();
    if (now >= offerAt || offers.empty()) Fill(); if (squad) return; if (!on && !w.busy && w.sea) for (size_t i = 0; i < offers.size(); ++i) if (offers[i].type == RELIEF && !holds[offers[i].place].met && hypotf(places[offers[i].place].x - w.x, places[offers[i].place].y - w.y) < NEAR_SIEGE) { Accept((int)i); break; }   // near your place under attack, the fight is on without a menu
    Hunters(); if (squad) return;
    if (!on) return; if (resume) { if (w.busy) return; resume = false; Begin(); if (!on) return; }
    if (!fighting) { ++used; if (!Valid(active)) { const Contract c = active; on = false; ClearGoal(); Request o; o.kind = OBJECTIVE; out.push_back(o); Say("Contract cancelled", Title(c)); offerAt = 0; return; } if (active.minutes && used > active.minutes * 60) { End(false); return; } }
    if (w.busy || fighting) return; const Step& s = active.steps[step]; const float d = hypotf(s.x - w.x, s.y - w.y); bool fought = false; for (int i = 0; i < step; ++i) fought |= active.steps[i].kind == FIGHT_STEP;
    if ((active.rules & UNSEEN) && !fought && w.wanted > 0 && !seen) { seen = true; if (step > 0) { End(false); return; } } if (w.wanted == 0) seen = false;
    switch (s.kind) { case GO: if (d < (s.place >= 0 ? NEAR_PLACE : NEAR_SPOT)) Next(); break;
        case FIGHT_STEP: if (w.sea) { Request r; r.kind = FIGHT; r.n = s.n; r.power = s.power; r.captain = s.captain; r.place = s.place; if (r.captain >= 0 && (caps[r.captain].state != READY || caps[r.captain].power != s.power)) r.captain = active.steps[step].captain = -1; Shape(r, active.rules); r.guard = active.type == ESCORT; if (r.guard && r.allies.size() >= MOST_ALLIES) r.allies.pop_back(); fighting = true; out.push_back(r); } break; default: break; }
}
// ---- orders ---------------------------------------------------------------------------------------------------------------------
inline string War::Reinforce(int p, int m) { Hold& h = holds[p]; if (h.owner != PLAYER) return "This place is not yours."; if (h.garrison >= MostMen(h)) return "The garrison is full."; const int c = ReinforceCost(h); if (m < c) return "You need " + std::to_string(c) + " R."; const int was = h.garrison; h.garrison += ReinforceBy(h); last.money = m; Pay(-c); return "Garrison " + std::to_string(was) + " to " + std::to_string(h.garrison) + "."; }
inline string War::Resupply(int p, int m) { Hold& h = holds[p]; if (h.owner != PLAYER) return "This place is not yours."; if (h.siegeBy >= 0) return "Not during a siege."; if (h.supply >= 100) return "Supplies are full."; const int c = ResupplyCost(h); if (m < c) return "You need " + std::to_string(c) + " R."; const int was = h.supply; h.supply += ResupplyBy(h); last.money = m; Pay(-c); return "Supplies " + std::to_string(was) + " to " + std::to_string(h.supply) + "."; }
inline string War::Fortify(int p, int m) { Hold& h = holds[p]; if (h.owner != PLAYER) return "This place is not yours."; if (h.works >= 5) return "Defences are at the highest level."; const int c = FortifyCost(h); if (m < c) return "You need " + std::to_string(c) + " R."; ++h.works; last.money = m; Pay(-c); return "Defences +1."; }
inline string War::PostCaptain(int c, int p) { if (With(c) && (squad || fighting || last.busy)) return "Not possible now."; if (c < 0 || c >= (int)caps.size() || caps[c].power != PLAYER || caps[c].state != READY) return "This captain can't take orders now."; if (p >= 0 && holds[p].owner != PLAYER) return "This place is not yours."; if (p >= 0 && caps[c].post == p) return Name(c) + " already guards " + places[p].name + "."; int s = 0; if (p >= 0) { while (s < 3 && holds[p].post[s] >= 0) ++s; if (s == 3) return "All posts are taken."; } Unpost(c); Leave(c); if (p < 0) return "Post left."; holds[p].post[s] = c; caps[c].post = p; return Name(c) + " guards " + places[p].name + "."; }
inline void War::PayWages()
{
    if (last.money < 0) return;                                  // the host can't read the money now: nothing is due this time
    int due = Wages(); if (due <= 0) { unpaid = 0; return; } const int all = due; for (auto& h : holds) if (h.owner == PLAYER && due > 0) { const int n = Clamp(h.tribute, 0, due); h.tribute -= n; due -= n; }
    if (due <= last.money) { unpaid = 0; if (due > 0) { News("Wages", std::to_string(all) + " R, " + std::to_string(due) + " R of it from your money."); Pay(-due); } return; }
    ++unpaid; Say("Wages not paid", "You need " + std::to_string(due) + " R. Garrisons shrink."); for (auto& h : holds) if (h.owner == PLAYER) h.garrison = Clamp(h.garrison - 3, 0, 100);
    if (unpaid >= 3) { int c = -1; for (size_t i = 0; i < caps.size(); ++i) if (caps[i].power == PLAYER && caps[i].state == READY && (c < 0 || caps[i].level > caps[c].level)) c = (int)i; if (c >= 0) { Unpost(c); Leave(c); caps[c].power = PIRATES; Told(c); Say("Captain left", Name(c) + " left: no wages."); } }
}
inline void War::FleetArrives()
{
    const int p = fleetTo; fleetTo = -1; fleetIn = 0; Hold& h = holds[p]; const string at = places[p].name; if (h.owner == PLAYER && h.siegeBy < 0) { Say("Hired fleet", "Not needed at " + at + ". +" + std::to_string(fleetPaid) + " R back."); Pay(fleetPaid); return; }
    if (h.owner == PLAYER) { for (size_t i = 0; i < offers.size();) if (offers[i].type == RELIEF && offers[i].place == p) offers.erase(offers.begin() + i); else ++i; h.siegeStr -= 4; if (h.siegeStr < 2 && !(on && active.type == RELIEF && active.place == p)) { EndSiege(h, 4); Say("Hired fleet", "The siege of " + at + " is broken."); } else { h.siegeStr = Clamp(h.siegeStr, 1, 12); offerAt = 0; Say("Hired fleet", "The attackers at " + at + " are weaker: strength " + std::to_string(h.siegeStr) + "."); } return; }
    Want(h.owner, 150); if (Rand(100) >= 85 - 3 * AssaultStrength(p)) { Say("Hired fleet", "Beaten at " + at + "."); return; } const int g = h.garrison, s = h.supply; h.garrison = Clamp(g - 20, 0, 100); h.supply = Clamp(s - 15, 0, 100); Say("Hired fleet", at + ": garrison " + std::to_string(g) + " to " + std::to_string(h.garrison) + ", supplies " + std::to_string(s) + " to " + std::to_string(h.supply) + ".");
}
#define WAR_PAY(cost) const int c_ = (cost); if (c_ <= 0) return "Not possible now."; if (m < c_) return "You need " + std::to_string(c_) + " R."; last.money = m; Pay(-c_)
inline string War::Build(int p, int u, int m) { static const char* n[] = { "Guns", "Barracks", "Warehouse", "Shipyard" }; if (p < 0 || p >= (int)holds.size() || u < 0 || u >= UPGRADES) return ""; if (holds[p].owner == PLAYER && holds[p].siegeBy >= 0) return "Not during a siege."; WAR_PAY(BuildCost(p, u)); return string(n[u]) + ": level " + std::to_string(++holds[p].up[u]) + " of 3."; }
inline string War::BuildBase(int w, int m) { static const char* n[] = { "Captains' hall", "Lookout", "Dock" }; if (w < 0 || w >= BASEWORKS) return ""; WAR_PAY(BaseCost(w)); return string(n[w]) + ": level " + std::to_string(++base[w]) + " of 2."; }
inline string War::Outfit(int c, int m) { if (c < 0 || c >= (int)caps.size()) return ""; WAR_PAY(OutfitCost(c)); Raise(caps[c]); Told(c); return Name(c) + ": level " + std::to_string(caps[c].level) + "."; }
inline string War::Ransom(int c, int m) { if (c < 0 || c >= (int)caps.size()) return ""; WAR_PAY(RansomCost(c)); caps[c].held = -1; caps[c].state = READY; caps[c].back = 0; Told(c); return Name(c) + " is free."; }
inline string War::HireFleet(int p, int m) { if (p < 0 || p >= (int)holds.size()) return ""; if (fleetTo >= 0) return "Your hired fleet is already at sea."; WAR_PAY(FleetCost(p)); fleetPaid = c_; fleetTo = p; fleetIn = 5; return "The fleet reaches " + places[p].name + " in 5 minutes."; }
inline string War::Bribe(int p, int m) { if (p < 0 || p >= (int)holds.size()) return ""; const int c = holds[p].post[0]; WAR_PAY(BribeCost(p)); Unpost(c); caps[c].state = HURT; caps[c].back = 30; Told(c); return Name(c) + " left " + places[p].name + "."; }
inline string War::Truce(int p, int m) { if (p < 0 || p >= POWERS) return ""; WAR_PAY(TruceCost(p)); bounty[p] = 0; truce[p] = 60; return "Truce with " + string(PowerName(p)) + " for 60 minutes."; }
inline string War::Spy(int c, int m) { if (c < 0 || c >= (int)caps.size()) return ""; WAR_PAY(SpyCost(c)); caps[c].known = true; Told(c); return Name(c) + ": " + WeaknessName(WeaknessOf(c)) + "."; }
#undef WAR_PAY
inline void War::Win(const char* why) { int n = 0; for (int t = 0; t < TROPHIES; ++t) n += !Has(t); if (!n) return; n = Rand(n); for (int t = 0; t < TROPHIES; ++t) if (!Has(t) && n-- == 0) { trophies |= 1u << t; Say("Trophy", string(why) + ": " + TrophyName(t) + "."); return; } }
// What a fight looks like: the captain's trait, a weakness the player knows, the contract's rules, and the player's captain who comes along.
inline void War::Shape(Request& r, int rules) const
{
    r.night = (rules & NIGHT) != 0; r.storm = (rules & STORM) != 0; const int c = r.captain; if (c >= 0) { const int t = TraitOf(c); r.escorts = (t == ESCORTED) - Weak(c, FEW_ESCORTS); r.heavy = t == HEAVY; r.night |= t == NIGHT_FIGHTER; r.storm |= t == STORM_SAILOR; if (Weak(c, WEAK_HULL)) r.hull = 70; }
    r.allies.clear(); if (last.allies) for (int a : allies) if (caps[a].power == PLAYER && caps[a].state == READY) r.allies.push_back(a);
}
inline void War::AllyAfter(Result q)
{
    if (!last.allies) return; const vector<int> with = allies;
    for (int a : with) { Cap& k = caps[a]; if (k.power != PLAYER || k.state != READY) { Leave(a); continue; }
        if (q == LOST) { k.state = HURT; k.back = 20 + Rand(15); Say("Captain hurt", Name(a) + " is out for " + std::to_string(k.back) + " minutes."); Told(a); Leave(a); } else if (q <= WON_SUNK && Rand(100) < 20 && Raise(k)) { Told(a); Say("Captain promoted", Name(a) + ": level " + std::to_string(k.level) + "."); } }
}
inline string War::CallCaptain(int c)
{
    if (squad || fighting || last.busy) return "Not possible now."; if (With(c)) { Leave(c); return Name(c) + " no longer sails with you."; } if (c < 0 || c >= (int)caps.size() || caps[c].power != PLAYER || caps[c].state != READY || Taken_(c)) return "This captain can't take orders now."; if ((int)allies.size() >= MOST_ALLIES) return "Four captains sail with you already."; Unpost(c); allies.push_back(c); return Name(c) + " sails with you for double wages.";
}
inline string War::PayBounty(int p, int m) { if (p < 0 || p >= POWERS || p == PLAYER || bounty[p] <= 0) return "No bounty to pay."; const int c = bounty[p]; if (m < c) return "You need " + std::to_string(c) + " R."; bounty[p] = 0; last.money = m; Pay(-c); return "Bounty paid."; }
inline int War::Collect() { int n = 0; for (auto& h : holds) if (h.owner == PLAYER && h.siegeBy < 0) { n += h.tribute; h.tribute = 0; } Pay(n); return n; }
inline string War::NewWar()
{
    if (!Won()) return "Take every place first."; if (on) return "Finish or drop your current contract first."; if (fleetTo >= 0) { Pay(fleetPaid); fleetTo = -1; } level = Clamp(level + 1, 1, 10); vector<Cap> keep = caps; const int w = wars, l = level, d = done, f = failed, n = now; Start(places, spots, (int)caps.size(), R()); for (size_t i = 0; i < caps.size(); ++i) if (keep[i].power == PLAYER) { caps[i] = keep[i]; caps[i].post = -1; } else { caps[i].born = keep[i].born; caps[i].loot = keep[i].loot; caps[i].known = keep[i].known; caps[i].level = Clamp(caps[i].level + l / 2, 1, MostLevel()); }
    chest[SPAIN] = 260 + 40 * l; chest[BRITAIN] = 240 + 40 * l; chest[PIRATES] = 160 + 30 * l; wars = w; done = d; failed = f; now = n; offers.clear(); offerAt = 0; pushTurns = 0; sincePush = 0; crowned = 0; rest = 0; target = -1; return "New war. War level " + std::to_string(level) + ".";
}
// ---- texts: labels and numbers only ------------------------------------------------------------------------------------------------
inline string War::Title(const Contract& c) const { static const char* n[TYPES] = { "Hunt", "Patrol", "Convoy", "Blockade", "Supply run", "Relief", "Raid", "Salvage", "Officer", "Assault", "Escort" }; if (c.type < 0) return ""; const string w = c.type == HUNT ? Name(c.captain) : c.place >= 0 ? places[c.place].name : ""; return string(n[c.type]) + (w.empty() ? "" : ": " + w); }
inline string War::Text(const Contract& c) const
{
    const string p = c.place >= 0 ? places[c.place].name : "", a = PowerAdj(c.power); string t;
    switch (c.type) { case HUNT: t = "Defeat " + Name(c.captain) + "."; break; case PATROL: t = "Defeat two " + a + " patrols near " + p + ". Lowers the garrison."; break; case CONVOY: t = "Defeat a " + a + " convoy bound for " + p + ". Lowers supplies."; break; case BLOCKADE: t = "Defeat two " + a + " fleets on their way to " + p + ". Lowers supplies and garrison."; break; case SUPPLY: t = "Haul up supplies, defeat the ships that come for them, and bring them to " + p + ". Supplies +" + (Has(T_SUPPLY) ? "50." : "40."); break; case RELIEF: t = "Defeat the " + a + " fleet attacking " + p + "."; break; case RAID: t = "Defeat three " + a + " fleets near " + p + ", each stronger than the last. Lowers defences and garrison."; break; case SALVAGE: t = c.power >= 0 ? "Haul up a wreck and defeat the " + a + " ships that come for it." : string("Haul up a wreck."); break; case OFFICER: t = "Defeat " + Name(c.captain) + ", who guards " + p + "."; break; case ASSAULT: t = "Defeat the " + a + " defenders and take " + p + "."; break; case ESCORT: t = "Protect your supply ship on its way to " + p + " in two fights. Supplies +35, garrison +10."; break; }
    if (!(c.type == SALVAGE && c.power < 0)) t += " Strength " + std::to_string(c.strength) + " of 12."; if (c.rules & TIMED) t += " Time: " + std::to_string(c.minutes) + " min."; if (c.rules & UNSEEN) t += " Condition: stay unwanted."; if (c.rules & ELITE) t += " Elite ships."; if (c.rules & NIGHT) t += " At night."; if (c.rules & STORM) t += " In a storm."; return t;
}
inline string War::Objective() const
{
    if (!on || step >= (int)active.steps.size()) return ""; const Step& s = active.steps[step]; switch (s.kind) { case GO: return s.place >= 0 ? "Sail to " + places[s.place].name : string("Sail to the marker"); case HAUL: return "Stop at the marker and haul (hold LB)"; default: return s.captain >= 0 ? "Defeat " + Name(s.captain) : "Defeat " + string(PowerAdj(s.power)) + " ships"; }
}
inline vector<string> War::PlaceLines(int p) const
{
    const Hold& h = holds[p]; vector<string> r = { "# " + places[p].name, string("Held by\t") + PowerName(h.owner), "Garrison\t" + std::to_string(h.garrison) + " of " + std::to_string(h.owner == PLAYER ? Clamp(MostMen(h), h.garrison, 100) : 100), "Supplies\t" + std::to_string(h.supply) + " of 100", "Defences\t" + std::to_string(h.works) + " of 5" }; static const char* n[] = { "Commander\t", "Lieutenant\t", "Lieutenant\t" };
    for (int i = 0; i < 3; ++i) r.push_back(n[i] + (h.post[i] >= 0 ? Name(h.post[i]) + ", level " + std::to_string(caps[h.post[i]].level) : string("none"))); if (h.owner == PLAYER) { r.push_back("Built\tguns " + std::to_string(h.up[GUNS]) + ", barracks " + std::to_string(h.up[BARRACKS]) + ", warehouse " + std::to_string(h.up[WAREHOUSE]) + ", shipyard " + std::to_string(h.up[SHIPYARD])); r.push_back("* Tribute\t" + std::to_string(h.tribute) + " R"); } else r.push_back("Assault strength\t" + std::to_string(on && active.type == ASSAULT && active.place == p ? active.strength : AssaultStrength(p)) + " of 12"); if (h.siegeBy >= 0) r.push_back(string("! Attacked by\t") + PowerName(h.siegeBy) + ", " + std::to_string(h.siegeLeft) + " min"); return r;
}
inline vector<string> War::CaptainLines(int i) const
{
    const Cap& c = caps[i]; vector<string> r = { "# " + Name(i), string("Side\t") + PowerName(c.power), "Level\t" + std::to_string(c.level) + " of 12", "Post\t" + (c.post >= 0 ? places[c.post].name : With(i) ? string("sails with you") : string("none")), string("Trait\t") + TraitName(TraitOf(i)), string("Weakness\t") + (c.known ? WeaknessName(WeaknessOf(i)) : "unknown"), "You beat them\t" + std::to_string(c.beaten), "They beat you\t" + std::to_string(c.beatYou) }; if (c.grudge) r.push_back("! Rivalry\tlevel " + std::to_string(c.grudge)); if (c.loot) r.push_back("! Took from you\t" + std::to_string(c.loot) + " R"); if (c.held >= 0) r.push_back(string("! Held by\t") + PowerName(c.held) + ", ransom " + std::to_string(RansomCost(i)) + " R"); if (c.state == HURT) r.push_back("~ Out of action, " + std::to_string(c.back) + " min"); if (c.state == DEAD) r.push_back("~ Dead. A new captain follows."); return r;
}
inline vector<string> War::WarLines() const
{
    vector<string> r = { "# War level " + std::to_string(level) }; for (int p = 0; p < POWERS; ++p) { r.push_back(string(p == PLAYER ? "* " : "") + PowerName(p) + "\t" + std::to_string(Count(p)) + (Count(p) == 1 ? " place" : " places")); if (p != PLAYER) r.push_back(string("~ War chest\t") + (chest[p] > 400 ? "very high" : chest[p] > 200 ? "high" : chest[p] > 80 ? "medium" : "low")); if (p != PLAYER && bounty[p] > 0) r.push_back("! Bounty on you\t" + std::to_string(bounty[p]) + " R" + (HunterLevel(bounty[p]) ? ", hunters level " + std::to_string(HunterLevel(bounty[p])) : "")); if (p != PLAYER && truce[p] > 0) r.push_back("Truce\t" + std::to_string(truce[p]) + " min"); } int s = 0; for (auto& c : caps) s += c.power == PLAYER && c.state != DEAD; r.push_back("Your captains\t" + std::to_string(s) + " of " + std::to_string(SwornLimit())); if (!allies.empty()) r.push_back("Sailing with you\t" + std::to_string(allies.size()) + " of " + std::to_string((int)MOST_ALLIES)); r.push_back("Wages\t" + std::to_string(Wages()) + " R every 10 min"); if (unpaid) r.push_back("! Wages not paid"); { int n = 0; for (int t = 0; t < TROPHIES; ++t) n += Has(t); r.push_back("Trophies\t" + std::to_string(n) + " of " + std::to_string((int)TROPHIES)); } if (fleetTo >= 0) r.push_back("Hired fleet\t" + places[fleetTo].name + ", " + std::to_string(fleetIn) + " min"); r.push_back("Contracts done\t" + std::to_string(done)); r.push_back("Wars won\t" + std::to_string(wars)); return r;
}
// ---- saving -------------------------------------------------------------------------------------------------------------------------
inline string War::Save() const
{
    string s = "war\t1\n"; char t[256]; snprintf(t, sizeof t, "g\t%d\t%u\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\n", now, rng, chest[0], chest[1], chest[3], level, wars, turns, done, failed, pushTurns, sincePush, target, losing, crowned, rest); s += t;
    for (auto& h : holds) { snprintf(t, sizeof t, "h\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\n", h.owner, h.garrison, h.supply, h.works, h.post[0], h.post[1], h.post[2], h.siegeBy, h.siegeCap, h.siegeStr, h.siegeLeft, h.quiet, h.tribute, h.starving, h.met); s += t; } for (auto& c : caps) { snprintf(t, sizeof t, "c\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\n", c.power, c.level, c.state, c.back, c.post, c.grudge, c.beatYou, c.beaten, c.born); s += t; }
    auto put = [&](const Contract& c, const char* k) { snprintf(t, sizeof t, "%s\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\n", k, c.type, c.power, c.place, c.captain, c.strength, c.rules, c.minutes, c.pay, k[0] == 'a' ? step : 0, k[0] == 'a' ? used : 0); s += t; for (auto& q : c.steps) { snprintf(t, sizeof t, "s\t%d\t%d\t%d\t%d\t%d\t%d\t%d\n", q.kind, (int)q.x, (int)q.y, q.place, q.n, q.power, q.captain); s += t; } }; for (auto& c : offers) put(c, "o"); if (on) put(active, "a"); snprintf(t, sizeof t, "b\t%d\t%d\t%d\t%d\t%d\n", bounty[SPAIN], bounty[BRITAIN], bounty[PIRATES], 0, huntIn); s += t; for (size_t i = 0; i < caps.size(); ++i) if (caps[i].loot) { snprintf(t, sizeof t, "l\t%d\t%d\n", (int)i, caps[i].loot); s += t; }
    snprintf(t, sizeof t, "e\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\n", truce[SPAIN], truce[BRITAIN], truce[PIRATES], fleetTo, fleetIn, base[0], base[1], base[2], unpaid, fleetPaid); s += t; for (size_t i = 0; i < holds.size(); ++i) { const int* u = holds[i].up; if (u[0] + u[1] + u[2] + u[3]) { snprintf(t, sizeof t, "u\t%d\t%d\t%d\t%d\t%d\n", (int)i, u[0], u[1], u[2], u[3]); s += t; } } for (size_t i = 0; i < caps.size(); ++i) if (caps[i].held >= 0) { snprintf(t, sizeof t, "x\t%d\t%d\n", (int)i, caps[i].held); s += t; }
    snprintf(t, sizeof t, "y\t%d\t%u\n", allies.empty() ? -1 : allies[0], trophies); s += t; for (size_t i = 1; i < allies.size(); ++i) s += "z\t" + std::to_string(allies[i]) + "\n"; for (size_t i = 0; i < moved.size(); ++i) s += "m\t" + std::to_string(i) + "\t" + std::to_string(moved[i]) + "\n"; for (size_t i = 0; i < caps.size(); ++i) if (caps[i].known) { snprintf(t, sizeof t, "k\t%d\n", (int)i); s += t; }
    return s + "end\t1\n";
}
// Keeps the player's captains, those in the running contract, those who hold the player's money, besiegers and rivals first, then fills up evenly from the sides.
// Every number that points at a captain is changed with it; an offer about one who is gone is marked so that Restore drops it. Returns the old slot of each kept captain.
inline vector<int> War::Thin(int nc, vector<Hold>& H, vector<Cap>& C, vector<Contract>& O, Contract* A, vector<int>& al)
{
    const int n = (int)C.size(); vector<int> score(n), kept; vector<char> in(n, 0); auto add = [&](int c, int v) { if (c >= 0 && c < n) score[c] += v; };
    for (int i = 0; i < n; ++i) { const Cap& c = C[i]; score[i] = c.level * 100 + (c.beaten + c.beatYou) * 500 + (c.known ? 3000 : 0) + Clamp(c.grudge, 0, 5) * 20000 + (c.loot > 0 ? 1000000 : 0) + (c.power == PLAYER && c.state != DEAD ? 8000000 : 0) - (c.state == DEAD ? 50000 : 0); }
    for (int c : al) add(c, 4000000); if (A) { add(A->captain, 2000000); for (auto& s : A->steps) add(s.captain, 2000000); }
    for (auto& h : H) { if (h.siegeBy >= 0) add(h.siegeCap, 200000); add(h.post[0], 30000); add(h.post[1], 5000); add(h.post[2], 5000); }
    for (int k = 0; k < nc; ++k) { int per[POWERS] = {}, b = -1; for (int c : kept) if (C[c].power >= 0 && C[c].power < POWERS) ++per[C[c].power];
        auto better = [&](int x, int y) { const bool px = score[x] >= 200000, py = score[y] >= 200000; if (px != py) return px; if (!px) { const int a = per[Clamp(C[x].power, 0, POWERS - 1)], d = per[Clamp(C[y].power, 0, POWERS - 1)]; if (a != d) return a < d; } return score[x] > score[y]; };
        for (int i = 0; i < n; ++i) if (!in[i] && (b < 0 || better(i, b))) b = i; in[b] = 1; kept.push_back(b); }
    vector<int> to(n, -1); { vector<int> k; for (int i = 0; i < n; ++i) if (in[i]) { to[i] = (int)k.size(); k.push_back(i); } kept = k; }
    auto move = [&](int c, int gone) { return c < 0 ? c : c < n && to[c] >= 0 ? to[c] : gone; };
    vector<Cap> K; for (int c : kept) K.push_back(C[c]); C = K; for (auto& h : H) { for (int& p : h.post) p = move(p, -1); h.siegeCap = move(h.siegeCap, -1); if (h.post[0] < 0) for (int s = 1; s < 3; ++s) if (h.post[s] >= 0) { h.post[0] = h.post[s]; h.post[s] = -1; break; } }
    auto fix = [&](Contract& c) { c.captain = move(c.captain, n); for (auto& s : c.steps) s.captain = move(s.captain, n); }; for (auto& c : O) fix(c); if (A) fix(*A); for (int& c : al) c = move(c, -1); return kept;
}
inline bool War::Restore(const string& s)
{
    if (s.compare(0, 6, "war\t1\n") || s.size() < 14 || s.compare(s.size() - 6, 6, "end\t1\n")) return false; vector<Hold> H; vector<Cap> C; vector<Contract> O; Contract A; bool a = false; vector<int> al, mv; unsigned tr = 0; int g[16] = {}, bb[5] = {}, ee[10] = { 0, 0, 0, -1, 0, 0, 0, 0, 0, 0 }; uint32_t rr = 1; int as = 0, au = 0; Contract* cur = nullptr; bool got = false;
    for (size_t at = 6; at < s.size();) { const size_t nl = s.find('\n', at); const string l = s.substr(at, nl - at); at = nl + 1; int v[16] = {}, n = 0; for (size_t p = l.find('\t'); p != string::npos && n < 16; p = l.find('\t', p + 1)) { v[n] = atoi(l.c_str() + p + 1); if (l[0] == 'g' && n == 1) rr = (uint32_t)strtoul(l.c_str() + p + 1, nullptr, 10); ++n; }
        if (l[0] == 'g' && n == 16) { memcpy(g, v, sizeof g); got = true; } else if (l[0] == 'h' && n == 15) { Hold h; h.owner = v[0]; h.garrison = v[1]; h.supply = v[2]; h.works = v[3]; for (int i = 0; i < 3; ++i) h.post[i] = v[4 + i]; h.siegeBy = v[7]; h.siegeCap = v[8]; h.siegeStr = v[9]; h.siegeLeft = v[10]; h.quiet = v[11]; h.tribute = v[12]; h.starving = v[13]; h.met = v[14] != 0; H.push_back(h); }
        else if (l[0] == 'c' && n == 9) { Cap c; c.power = v[0]; c.level = v[1]; c.state = v[2]; c.back = v[3]; c.post = v[4]; c.grudge = v[5]; c.beatYou = v[6]; c.beaten = v[7]; c.born = v[8]; C.push_back(c); } else if ((l[0] == 'o' || l[0] == 'a') && n == 10) { Contract c; c.type = v[0]; c.power = v[1]; c.place = v[2]; c.captain = v[3]; c.strength = v[4]; c.rules = v[5]; c.minutes = v[6]; c.pay = v[7]; if (l[0] == 'a') { A = c; a = true; as = v[8]; au = v[9]; cur = &A; } else { O.push_back(c); cur = &O.back(); } }
        else if (l[0] == 'b' && n == 5) memcpy(bb, v, sizeof bb); else if (l[0] == 'l' && n == 2 && v[0] >= 0 && v[0] < (int)C.size()) C[v[0]].loot = Clamp(v[1], 0, 1000000);
        else if (l[0] == 'e' && n >= 9 && n <= 10) memcpy(ee, v, sizeof ee); else if (l[0] == 'u' && n == 5 && v[0] >= 0 && v[0] < (int)H.size()) { for (int i = 0; i < 4; ++i) H[v[0]].up[i] = Clamp(v[1 + i], 0, 3); } else if (l[0] == 'x' && n == 2 && v[0] >= 0 && v[0] < (int)C.size() && v[1] >= 0 && v[1] < POWERS) C[v[0]].held = v[1]; else if (l[0] == 'y' && n == 2) { al.insert(al.begin(), v[0]); tr = (unsigned)v[1]; } else if (l[0] == 'z' && n == 1) al.push_back(v[0]); else if (l[0] == 'm' && n == 2 && v[0] == (int)mv.size()) mv.push_back(v[1]); else if (l[0] == 'k' && n == 1 && v[0] >= 0 && v[0] < (int)C.size()) C[v[0]].known = true;   // these lines are missing in older saves
        else if (l[0] == 's' && n == 7 && cur) { Step q; q.kind = v[0]; q.x = (float)v[1]; q.y = (float)v[2]; q.place = v[3]; q.n = v[4]; q.power = v[5]; q.captain = v[6]; cur->steps.push_back(q); } }
    const int np = (int)places.size(), nc = (int)caps.size(); if (got && (int)C.size() > nc) mv = Thin(nc, H, C, O, a ? &A : nullptr, al); else if ((int)mv.size() != nc) mv.clear();
    while (got && !C.empty() && (int)C.size() < nc) { Cap c; const int i = (int)C.size(); c.power = i % 3 == 0 ? SPAIN : i % 3 == 1 ? BRITAIN : PIRATES; c.level = 1 + i % 5; C.push_back(c); mv.clear(); }   // more captains than the save has: new ones fill up
    auto in = [](int v, int lo, int hi) { return v >= lo && v < hi; }; if (!got || (int)H.size() != np || (int)C.size() != nc) return false; for (auto& h : H) { if (!in(h.owner, 0, POWERS) || !in(h.siegeBy, -1, POWERS) || !in(h.siegeCap, -1, nc)) return false; for (int p : h.post) if (!in(p, -1, nc)) return false; } for (auto& c : C) if (!in(c.power, 0, POWERS) || !in(c.post, -1, np) || !in(c.level, 1, 13)) return false;
    auto good = [&](const Contract& c) { if (!in(c.type, 0, TYPES) || !in(c.place, -1, np) || !in(c.captain, -1, nc) || c.steps.empty()) return false; for (auto& q : c.steps) if (!in(q.kind, 0, 3) || !in(q.place, -1, np) || !in(q.captain, -1, nc)) return false; return true; }; for (size_t i = 0; i < O.size();) if (good(O[i])) ++i; else O.erase(O.begin() + i); if (a && (!good(A) || !in(as, 0, (int)A.steps.size()))) { a = false; A = Contract(); as = au = 0; }   // a contract this version doesn't know is dropped, the war stays
    holds = H; caps = C; offers = O; active = A; on = resume = a; step = as; used = au; fighting = squad = false; out.clear(); bounty[SPAIN] = Clamp(bb[0], 0, 6000); bounty[BRITAIN] = Clamp(bb[1], 0, 6000); bounty[PIRATES] = Clamp(bb[2], 0, 6000); bounty[PLAYER] = 0; truce[SPAIN] = Clamp(ee[0], 0, 60); truce[BRITAIN] = Clamp(ee[1], 0, 60); truce[PIRATES] = Clamp(ee[2], 0, 60); truce[PLAYER] = 0; allies.clear(); for (int c : al) if (in(c, 0, nc) && C[c].power == PLAYER && C[c].state == READY && C[c].post < 0 && !With(c) && (int)allies.size() < MOST_ALLIES) allies.push_back(c); moved = mv; trophies = tr & 255u; fleetTo = ee[3] >= 0 && ee[3] < np ? ee[3] : -1; fleetIn = Clamp(ee[4], 0, 5); for (int i = 0; i < BASEWORKS; ++i) base[i] = Clamp(ee[5 + i], 0, 2); unpaid = Clamp(ee[8], 0, 1000); fleetPaid = Clamp(ee[9], 0, 100000); calm = 0; huntIn = Clamp(bb[4], 0, 3600); now = g[0]; rng = rr ? rr : 1; chest[0] = g[2]; chest[1] = g[3]; chest[3] = g[4]; level = g[5]; wars = g[6]; turns = g[7]; done = g[8]; failed = g[9]; pushTurns = g[10]; sincePush = g[11]; losing = g[13]; crowned = g[14] != 0; rest = g[15]; target = g[12] >= 0 && g[12] < np ? g[12] : -1; offerAt = now + 60; return true;
}
}  // namespace war
