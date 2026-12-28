// AC4LivingCaribbean N19 - roaming pirate captains: the pure rules (no game, no Windows), unit-tested by
// work/phase6/tools/fleet_rules_test.cpp. Strength 1..12 decides the fleet; an encounter's outcome decides the return.
#pragma once

namespace fleet {

enum Hull { GUNBOAT = 1, SCHOONER = 2, BRIG = 3, FRIGATE = 4, MANOWAR = 6 };   // naval class ids ((ent+0x9C>>9)&0x3F)
const int kMaxStrength = 12;

inline int FlagshipClass(int s)
{
    if (s <= 4) return SCHOONER;   // N26: never a gunboat, the game does not let you board one (krys, 2026-12-22)
    if (s <= 6) return BRIG;
    if (s <= 9) return FRIGATE;
    return MANOWAR;
}
inline int ClassBelow(int c)
{
    switch (c) { case MANOWAR: return FRIGATE; case FRIGATE: return BRIG; case BRIG: return SCHOONER; default: return GUNBOAT; }
}
inline int ClassAbove(int c) { return c == SCHOONER ? BRIG : c == BRIG ? FRIGATE : c == FRIGATE ? MANOWAR : c; }   // N29i
inline int EscortCount(int s) { const int n = s / 3; return n < 0 ? 0 : (n > 3 ? 3 : n); }
// the fleet in build order: flagship first; returns the count (1..4)
inline int Composition(int s, int out[4])
{
    const int f = FlagshipClass(s), e = ClassBelow(f), n = EscortCount(s);
    out[0] = f;
    for (int i = 0; i < n; ++i) out[1 + i] = e;
    return 1 + n;
}
inline int HullPct(int s, bool flagship) { return flagship ? 100 + 10 * s : 100 + 5 * s; }

// ---- N20: what a captain's trait does ---------------------------------------------------------------------------
enum Knack { PLAIN = 0, TOUGH = 1, ESCORTED = 2, SLIPPERY = 3, HUNTER = 4, RICH = 5 };
inline const char* KnackText(int k)
{
    switch (k) { case TOUGH: return "reinforced hull"; case ESCORTED: return "one more escort"; case SLIPPERY: return "hard to finish off";
    case HUNTER: return "comes looking for you"; case RICH: return "double bounty"; default: return ""; }
}
inline int CompositionK(int s, int knack, int out[4])
{
    int n = Composition(s, out);
    if (knack == ESCORTED && n < 4) out[n++] = ClassBelow(out[0]);
    return n;
}
inline int HullPctK(int s, bool flagship, int knack) { return HullPct(s, flagship) + (knack == TOUGH ? 25 : 0); }

// krys, 2026-12-22: the game's own boarding options all spare the captain (SEIZED = send to fleet, SPARED = the other two); EXECUTED = "Kill Captain".
enum Outcome { SEIZED = 1, SPARED = 2, FLAGSHIP_SUNK = 3, FLED = 4, DISENGAGED = 5, EXECUTED = 6 };
enum Fate { RETIRED_FLEET = 1, LOST = 2, BROKEN = 3, RETURNS = 4, SWORN = 5 };   // RETIRED_FLEET: saves of N20 and older only
struct Result { int fate; int strength; int delta; };

// roll: 0..99 (the main draw); swing: 0..99 (-1 / 0 / +1 in thirds). escortsSunk: escorts of this fleet sunk.
// surviveBelow: the captain survives a sunk flagship when roll is under it (40; SLIPPERY 70).
inline Result Resolve(int s, int outcome, int escortsSunk, int roll, int swing, int surviveBelow = 40)
{
    Result r = { RETURNS, s, 0 };
    if (outcome == EXECUTED) { r.fate = LOST; return r; }
    int d = 0;
    switch (outcome) {
    case SEIZED: d = -2 - escortsSunk; break;   // you keep the ship: always weaker, no swing
    case SPARED: d = roll < 50 ? +2 : -1 - escortsSunk; break;
    case FLAGSHIP_SUNK: if (roll >= surviveBelow) { r.fate = LOST; return r; } d = -2 - escortsSunk; break;
    case FLED: d = +1 - escortsSunk; break;
    default: d = -escortsSunk; break;
    }
    if (outcome != SEIZED) d += swing < 33 ? -1 : (swing < 67 ? 0 : 1);
    int n = s + d;
    if (n > kMaxStrength) n = kMaxStrength;
    r.delta = n - s;
    r.strength = n;
    if (n <= 0) { r.fate = BROKEN; r.strength = 0; }
    return r;
}

// ---- N20: bounty, ambush fairness, rivals ---------------------------------------------------------------------------
// The price on a captain's head, in reales: 400 (one schooner) to 8,400 (a rich pirate king).
inline int Bounty(int s, int knack, bool king)
{
    int c[4]; const int n = CompositionK(s, knack, c);
    return (250 + 150 * s + 100 * (n - 1)) * (knack == RICH ? 2 : 1) * (king ? 2 : 1);
}
inline bool Boarded(int outcome) { return outcome == SEIZED || outcome == SPARED; }
// A captain beaten and spared twice or more swears loyalty 1 time in 3, and stops attacking.
inline bool Swears(int outcome, int fate, int timesSpared, unsigned draw) { return Boarded(outcome) && fate == RETURNS && timesSpared >= 2 && draw % 3u == 0; }
// What an encounter pays: the whole bounty when the captain is finished, half when the flagship sank but the captain got away,
// a quarter when they were boarded and spared; 100 for each escort sunk when the flagship got away.
inline int Payout(int bounty, int outcome, int fate, int escortsSunk)
{
    if (fate == RETIRED_FLEET || fate == LOST || (fate == BROKEN && (Boarded(outcome) || outcome == FLAGSHIP_SUNK))) return bounty;
    if (outcome == FLAGSHIP_SUNK) return bounty / 2;
    if (Boarded(outcome)) return bounty / 4;
    return 100 * escortsSunk;
}
// The strongest captain who attacks unasked: grows with the captains already beaten, so a new game does not meet a man o' war.
// A captain krys hunts, or who has sworn revenge, comes at any strength.
inline int AmbushCap(int beaten) { const int n = 4 + (beaten < 0 ? 0 : beaten); return n > kMaxStrength ? kMaxStrength : n; }
// The strength of a captain who replaces a finished one.
inline int NewStrength(int beaten, unsigned draw) { int b = 2 + (beaten < 0 ? 0 : beaten) / 3; if (b > 6) b = 6; return b + (int)(draw % 4u); }
// Two rivals meet: true when a wins. Loser loses 2, winner gains 1.
inline bool DuelWonByA(int a, int b, unsigned roll100) { return (int)(roll100 % 100u) * (a + b) < 100 * a; }
inline int AfterDuel(int s, bool won) { const int n = won ? s + 1 : s - 2; return n > kMaxStrength ? kMaxStrength : (n < 0 ? 0 : n); }

// ---- N20: did a ship that left the naval list sink? -------------------------------------------------------------------
// hull / mx: the last reading (mx <= 0: never read). nearby: within 1500 m of krys when last seen. interrupted: the world or krys
// jumped (death, reload, fast travel), which empties the list without any ship sinking.
inline bool WasSunk(float hull, float mx, bool nearby, bool interrupted)
{
    if (interrupted || !(mx > 0)) return false;
    return hull <= mx * 0.02f || (nearby && hull <= mx * 0.35f);
}

}  // namespace fleet
