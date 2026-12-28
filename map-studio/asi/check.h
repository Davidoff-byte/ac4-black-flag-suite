#pragma once
// The map check: what a player would trip over, told before a save. Pure rules, no game and no Windows (asi/test/check_test.cpp).
// What needs the game (the ground under a piece, walking ground) is asked for by check_game.inl and handed in.
#include <math.h>
#include <stdint.h>
#include <string>
#include <utility>
#include <vector>
#include "snap.h"

struct CheckPiece { std::string name; uint64_t id; float p[3], rows[9]; SnapBox box; bool shaped, hangs, person, guard, ship, quest, leftOut, sock; int index; };
struct CheckNote { std::string what; float at[3]; bool place; };   // place: there is somewhere to fly to

struct WorldBox { float lo[3], hi[3]; };
inline WorldBox BoxInWorld(const SnapBox& b, const float rows[9], const float p[3]) {   // round the piece's box, along the world's axes
    WorldBox w; for (int k = 0; k < 3; ++k) { w.lo[k] = w.hi[k] = p[k]; for (int a = 0; a < 3; ++a) { const float x = b.lo[a] * rows[a * 3 + k], y = b.hi[a] * rows[a * 3 + k]; w.lo[k] += x < y ? x : y; w.hi[k] += x > y ? x : y; } }
    return w;
}
inline bool Touch(const WorldBox& a, const WorldBox& b, float slack) { for (int k = 0; k < 3; ++k) if (a.lo[k] > b.hi[k] + slack || b.lo[k] > a.hi[k] + slack) return false; return true; }
inline bool InsidePlan(const std::vector<std::pair<float, float>>& e, float x, float y) {   // even-odd rule
    bool in = false; for (size_t i = 0, j = e.size() - 1; i < e.size(); j = i++) if ((e[i].second > y) != (e[j].second > y) && x < (e[j].first - e[i].first) * (y - e[i].second) / (e[j].second - e[i].second) + e[i].first) in = !in;
    return in;
}
// Where to look down from, under a piece: its middle and four points towards its corners.
inline void UnderPoints(const WorldBox& b, float out[5][3]) {
    const float cx = (b.lo[0] + b.hi[0]) / 2, cy = (b.lo[1] + b.hi[1]) / 2, dx = (b.hi[0] - b.lo[0]) * 0.35f, dy = (b.hi[1] - b.lo[1]) * 0.35f;
    static const float s[5][2] = { { 0, 0 }, { -1, -1 }, { 1, -1 }, { -1, 1 }, { 1, 1 } };
    for (int i = 0; i < 5; ++i) { out[i][0] = cx + s[i][0] * dx; out[i][1] = cy + s[i][1] * dy; out[i][2] = b.lo[2] - 0.02f; }
}
// How far a piece hangs over what is under it, 0: it stands. gap: from each of the five points down to the first solid thing, < 0: none met
// (its foot is in the ground, or nothing is loaded there: no word about it). The sea counts as something to float on.
inline float Hover(const float gap[5], float foot) {
    int met = 0; float least = 1e9f;
    for (int i = 0; i < 5; ++i) if (gap[i] >= 0) { ++met; const float g = foot >= 0 && foot < gap[i] ? foot : gap[i]; if (g < least) least = g; }
    return met >= 3 && least > 0.6f ? least : 0;
}
// Pieces that lean on nothing but each other hold each other up when any of them stands: groups by touch.
struct Groups { std::vector<int> up; int of(int i) { while (up[i] != i) i = up[i] = up[up[i]]; return i; } explicit Groups(size_t n) : up(n) { for (size_t i = 0; i < n; ++i) up[i] = (int)i; } void join(int a, int b) { up[of(a)] = of(b); } };

struct CheckMap { bool own = false, startSet = false, edgeClosed = false; float start[3] = {}; std::vector<std::pair<float, float>> edge; struct Step { int kind; float p[3]; }; std::vector<Step> steps; int max = 4096; };
// hover[i]: Hover of piece i; offNav[i], noWater[i]: people off the walking ground, ships in shallow water.
inline std::vector<CheckNote> CheckRules(const std::vector<CheckPiece>& v, const CheckMap& m, const std::vector<float>& hover, const std::vector<char>& offNav, const std::vector<char>& noWater) {
    std::vector<CheckNote> out; auto at = [&](const CheckPiece& c, const std::string& t) { out.push_back({ t, { c.p[0], c.p[1], c.p[2] }, true }); }; auto say = [&](const std::string& t) { out.push_back({ t, {}, false }); };
    const size_t n = v.size(); int people = 0, guards = 0, items = 0; std::vector<WorldBox> box(n);
    for (size_t i = 0; i < n; ++i) { box[i] = BoxInWorld(v[i].box, v[i].rows, v[i].p); guards += v[i].guard; items += v[i].quest; }
    // the way in and round
    if (m.edge.size() && !m.edgeClosed) say("The play area is not closed yet");
    if (m.edgeClosed && m.edge.size() >= 3) {
        if (m.own && m.startSet && !InsidePlan(m.edge, m.start[0], m.start[1])) out.push_back({ "Edward arrives outside the play area", { m.start[0], m.start[1], m.start[2] }, true });
        for (size_t k = 0; k < m.steps.size(); ++k) if (m.steps[k].kind == 1 && !InsidePlan(m.edge, m.steps[k].p[0], m.steps[k].p[1])) out.push_back({ "Quest step " + std::to_string(k + 1) + " is outside the play area", { m.steps[k].p[0], m.steps[k].p[1], m.steps[k].p[2] }, true });
        for (auto& c : v) if (c.quest && !InsidePlan(m.edge, c.p[0], c.p[1])) at(c, "A quest item is outside the play area");
    }
    for (size_t k = 0; k < m.steps.size(); ++k) {
        if (m.steps[k].kind == 2 && !items) say("Quest step " + std::to_string(k + 1) + ": there are no quest items to find");
        if (m.steps[k].kind == 3 && !guards) say("Quest step " + std::to_string(k + 1) + ": there are no soldiers to defeat");
    }
    // what never comes
    for (size_t i = 0; i < n; ++i) {
        const CheckPiece& c = v[i];
        if (c.leftOut) at(c, c.name + ": the game can't load it, so it is left out");
        else if (c.person && c.p[2] < -0.5f) at(c, c.name + ": stands in the water");
        else if (c.person && offNav[i]) at(c, c.name + ": nobody can walk here, so he will not come");
        else if (c.ship && noWater[i]) at(c, c.name + ": too close to land, ships need deep water");
    }
    // twice in the same place: once for each spot
    for (size_t i = 0; i < n; ++i) for (size_t j = i + 1; j < n; ++j) {
        if (v[i].id != v[j].id || !v[i].id) continue; float d = 0; for (int k = 0; k < 3; ++k) d += fabsf(v[i].p[k] - v[j].p[k]); for (int k = 0; k < 9; ++k) d += fabsf(v[i].rows[k] - v[j].rows[k]);
        if (d < 0.05f) { at(v[j], v[j].name + ": two of them in the same place"); break; }
    }
    // in the air: only when nothing it touches stands either
    Groups g(n); auto solid = [&](size_t i) { return v[i].shaped && !v[i].person && !v[i].ship && !v[i].quest; };
    for (size_t i = 0; i < n; ++i) if (solid(i)) for (size_t j = i + 1; j < n; ++j) if (solid(j) && Touch(box[i], box[j], 0.15f)) g.join((int)i, (int)j);
    std::vector<char> stands(n, 0), told(n, 0); for (size_t i = 0; i < n; ++i) if (solid(i) && (hover[i] <= 0 || v[i].hangs || v[i].sock)) stands[g.of((int)i)] = 1;
    for (size_t i = 0; i < n; ++i) { if (!solid(i)) continue; const int r = g.of((int)i); if (stands[r] || told[r]) continue; told[r] = 1; int k = 0; for (size_t j = i; j < n; ++j) k += solid(j) && g.of((int)j) == r;
        char t[48]; snprintf(t, sizeof t, ": %.1f m in the air", hover[i]); at(v[i], v[i].name + (k > 1 ? " and " + std::to_string(k - 1) + " more" : "") + t); }
    // too much
    for (size_t i = 0; i < n; ++i) { if (!v[i].person || v[i].guard) continue; int k = 0; for (size_t j = 0; j < n; ++j) k += v[j].person && !v[j].guard && hypotf(v[i].p[0] - v[j].p[0], v[i].p[1] - v[j].p[1]) < 30; if (k > people) people = k; if (k >= 8) { at(v[i], std::to_string(k) + " groups of people close together: some will stand stiff"); break; } }
    if ((int)n >= m.max * 9 / 10) say(std::to_string(n) + " of " + std::to_string(m.max) + " pieces used");
    return out;
}
