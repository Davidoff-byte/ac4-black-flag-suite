// AC4LivingCaribbean Stage 3 - control of the waters around 11 forts and 4 ports: the pure rules (no game, no Windows).
// Tested and tuned by work/phase7/tools/empire_sim.cpp, which runs this same code. Our own save only: the game's forts and missions are never touched.
// Time is played minutes. rnd() gives 0..99 draws; the caller owns the generator.
#pragma once

namespace empire {

const int kPlaces = 15, kFull = 60;             // tribute stops at 60 minutes' worth
enum Holder { SPAIN = -1, BRITAIN = -2, PLAYER = -3, NOBODY = -9 };   // 0 and up: a captain

struct Place { int holder, garrison, wealth; bool port; float x, y; int quietUntil, siegeBy, siegeEnds, siegeS, waiting; };
struct Chief { bool alive; int strength; };     // a captain as the waters see them
struct Event { int kind, place, who, was; };    // what the last minute brought, for messages and the word at sea
enum Kind { SIEGE_BEGINS = 1, SIEGE_HELD = 2, SIEGE_LOST = 3 };

inline int Clamp(int v, int a, int b) { return v < a ? a : (v > b ? b : v); }
inline int Count(const Place* p, int h) { int n = 0; for (int i = 0; i < kPlaces; ++i) n += p[i].holder == h; return n; }
inline int SiegesOn(const Place* p, int h) { int n = 0; for (int i = 0; i < kPlaces; ++i) n += p[i].siegeBy != NOBODY && p[i].holder == h; return n; }

// The strength of the fleet that guards a place: 2 + garrison/10, or the captain's own when stronger.
inline int GuardStrength(const Place& p, const Chief* c) { int s = 2 + p.garrison / 10; if (p.holder >= 0 && c[p.holder].strength > s) s = c[p.holder].strength; return Clamp(s, 1, 12); }
// Chance in % that a place holds a siege nobody breaks.
inline int HoldChance(int garrison, int strength, int base = 30) { return Clamp(base + (garrison - 8 * strength) * 3 / 2, 5, 95); }
inline int TributePerMin(const Place& p) { return (p.port ? 4 : 2) + p.wealth; }
inline int PerHour(const Place& p, bool top) { return 60 * TributePerMin(p) * (top ? 3 : 2) / 2; }   // top: krys holds all 15
inline int MenCost(int garrison, int rank = 0) { const int c = 150 + 5 * garrison; return rank >= 2 ? c * 3 / 4 : c; }   // +10 men
inline int CrownOf(const Place& p) { return p.x < 0 ? SPAIN : BRITAIN; } // the nearer crown: Spain in the west, Britain in the east
inline int Rank(int n) { return n >= kPlaces ? 5 : n * 100 >= 70 * kPlaces ? 4 : n * 100 >= 45 * kPlaces ? 3 : n * 100 >= 25 * kPlaces ? 2 : n > 0 ? 1 : 0; }

inline void EndSiege(Place& p, int quiet) { p.siegeBy = NOBODY; p.quietUntil = quiet; }
inline void Gain(Chief* c, int who, int d) { if (who >= 0 && c[who].alive) c[who].strength = Clamp(c[who].strength + d, 1, 12); }

// A place changes hands. The new holder starts with garrison; captains grow or shrink with it.
inline void Take(Place* p, Chief* c, int i, int who, int garrison, int quiet)
{
    Gain(c, p[i].holder, -1); Gain(c, who, +1);
    p[i].holder = who; p[i].garrison = garrison; p[i].waiting = 0; EndSiege(p[i], quiet);
}
// The player beat the fleet off a place they do not hold.
inline void PlayerTakes(Place* p, Chief* c, int i, int now) { Take(p, c, i, PLAYER, 25, now + 40); }
// The player beat the besieging fleet.
inline void PlayerBreaks(Place* p, Chief* c, int i, int now) { Gain(c, p[i].siegeBy, -1); p[i].garrison = Clamp(p[i].garrison + 10, 0, 100); EndSiege(p[i], now + 40); }
inline void ConvoyTaken(Place& p) { p.garrison = Clamp(p.garrison - 15, 0, 100); }
// A captain is gone (killed, broken, or sworn): their places go to the nearer crown, or to the player when they swore loyalty (one place).
inline void ChiefGone(Place* p, int who, bool sworn, int now)
{
    for (int i = 0; i < kPlaces; ++i) {
        if (p[i].siegeBy == who) EndSiege(p[i], now + 30);
        if (p[i].holder == who) { p[i].holder = sworn ? PLAYER : CrownOf(p[i]); sworn = false; p[i].garrison = 20; p[i].waiting = 0; EndSiege(p[i], now + 30); }
    }
}

struct Tuning { int siegePlayerMille, siegeOtherMille, growEvery, holdBase; };   // chance per minute, in thousandths, for each place that can be attacked
const Tuning kTuning = { 5, 2, 6, 30 };

// One played minute. ev gets up to cap events; the return is how many. Rnd: int rnd(int n) -> 0..n-1.
template <class Rnd> int Minute(Place* p, Chief* c, int chiefs, int now, Rnd& rnd, Event* ev, int cap, const Tuning& t = kTuning)
{
    int n = 0;
    auto tell = [&](int kind, int i, int who, int was) { if (n < cap) { Event e = { kind, i, who, was }; ev[n++] = e; } };
    const bool top = Count(p, PLAYER) == kPlaces;   // rank 5: half as much again
    for (int i = 0; i < kPlaces; ++i) {
        Place& q = p[i];
        if (q.siegeBy == NOBODY) {
            if (q.holder == PLAYER) { const int per = TributePerMin(q) + (top && now % 2 == 0 ? TributePerMin(q) : 0), full = PerHour(q, top); q.waiting = q.waiting + per > full ? full : q.waiting + per; }
            else if (now % t.growEvery == 0 && q.garrison < 60) ++q.garrison;
            continue;
        }
        if (q.siegeBy >= 0 && !c[q.siegeBy].alive) { EndSiege(q, now + 30); continue; }
        if (now < q.siegeEnds) continue;
        const int by = q.siegeBy, was = q.holder;
        if (rnd(100) < HoldChance(q.garrison, q.siegeS, t.holdBase)) { q.garrison = Clamp(q.garrison - 2 * q.siegeS, 0, 100); EndSiege(q, now + 30); tell(SIEGE_HELD, i, by, was); }
        else { const int s = q.siegeS; Take(p, c, i, by, 15 + 4 * s, now + 25); tell(SIEGE_LOST, i, by, was); }
    }
    const int mine = Count(p, PLAYER);
    for (int i = 0; i < kPlaces; ++i) {
        Place& q = p[i];
        if (q.siegeBy != NOBODY || now < q.quietUntil) continue;
        const bool his = q.holder == PLAYER;
        if (his ? SiegesOn(p, PLAYER) >= (mine >= 8 ? 2 : 1) : rnd(3) != 0) continue;
        if (rnd(1000) >= (his ? t.siegePlayerMille : t.siegeOtherMille)) continue;
        // who comes: a captain two times in three, otherwise a crown that does not hold it
        int by = NOBODY;
        if (rnd(3) != 0) for (int k = 0; k < 12 && by == NOBODY; ++k) { const int w = rnd(chiefs); if (c[w].alive && w != q.holder && Count(p, w) < 3) by = w; }
        if (by == NOBODY) { by = CrownOf(q); if (by == q.holder) by = by == SPAIN ? BRITAIN : SPAIN; }
        q.siegeBy = by; q.siegeS = by >= 0 ? c[by].strength : 3 + rnd(4) + (his ? mine / 4 : 0); q.siegeS = Clamp(q.siegeS, 1, 12); q.siegeEnds = now + 20 + rnd(16) + (his && Rank(mine) >= 4 ? 10 : 0);
        tell(SIEGE_BEGINS, i, by, q.holder);
    }
    return n;
}

inline void Start(Place* p, Chief* c, int chiefs, const int (*xy)[2], const int* wealth)   // 11 forts, then 4 ports; three captains hold one each
{
    for (int i = 0; i < kPlaces; ++i) { Place q = { 0, i >= 11 ? 40 : 25, wealth[i], i >= 11, (float)xy[i][0], (float)xy[i][1], 60, NOBODY, 0, 0, 0 }; q.holder = CrownOf(q); p[i] = q; }
    const int own[3] = { 7, 9, 5 };
    for (int k = 0; k < 3 && k < chiefs; ++k) if (c[k].alive) p[own[k]].holder = k;
}

}  // namespace empire
