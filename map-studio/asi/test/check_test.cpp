// g++ -std=c++17 -Wall check_test.cpp -o check_test && ./check_test
#include "../check.h"
#include <stdio.h>
static int fails, checks;
#define CHECK(x) do { ++checks; if (!(x)) { ++fails; printf("line %d: %s\n", __LINE__, #x); } } while (0)
static CheckPiece P(const char* n, uint64_t id, float x, float y, float z) { CheckPiece c{}; c.name = n; c.id = id; c.p[0] = x; c.p[1] = y; c.p[2] = z; c.rows[0] = c.rows[4] = c.rows[8] = 1; c.box = { { -0.5f, -0.5f, 0 }, { 0.5f, 0.5f, 1 } }; c.shaped = true; return c; }
static std::vector<CheckNote> Run(const std::vector<CheckPiece>& v, const CheckMap& m = {}, std::vector<float> h = {}, std::vector<char> nav = {}, std::vector<char> water = {}) { h.resize(v.size()); nav.resize(v.size()); water.resize(v.size()); return CheckRules(v, m, h, nav, water); }
static bool Has(const std::vector<CheckNote>& v, const char* t) { for (auto& c : v) if (c.what.find(t) != std::string::npos) return true; return false; }
int main() {
    { float g[5] = { 2, 2, 2, 2, 2 }; CHECK(Hover(g, 5) == 2); CHECK(Hover(g, 1) == 1); CHECK(Hover(g, 0.3f) == 0); CHECK(Hover(g, -3) == 2); g[1] = 0.1f; CHECK(Hover(g, 5) == 0); }   // one corner on something: it stands
    { float g[5] = { -1, -1, -1, 4, 4 }; CHECK(Hover(g, 9) == 0); g[0] = 4; CHECK(Hover(g, 9) == 4); }   // foot in the ground: no word
    { const float r[9] = { 0, 1, 0, -1, 0, 0, 0, 0, 1 }, p[3] = { 10, 0, 0 }; const WorldBox w = BoxInWorld({ { 0, 0, 0 }, { 4, 1, 2 } }, r, p); CHECK(fabsf(w.lo[0] - 9) < 1e-4f && fabsf(w.hi[1] - 4) < 1e-4f && w.hi[2] == 2);
      float u[5][3]; UnderPoints(w, u); for (auto& q : u) CHECK(q[0] > 9 && q[0] < 10 && q[1] > 0 && q[1] < 4 && q[2] < 0); }
    CHECK(Run({}).empty()); CHECK(Run({ P("Crate", 1, 0, 0, 0), P("Crate", 1, 3, 0, 0) }).empty());
    CHECK(Has(Run({ P("Crate", 1, 0, 0, 3) }, {}, { 3 }), "Crate: 3.0 m in the air"));
    CHECK(Run({ P("Crate", 1, 0, 0, 0), P("Crate", 1, 0, 0, 1) }, {}, { 0, 1 }).empty());   // stacked
    { auto r = Run({ P("Plank", 1, 0, 0, 5), P("Plank", 1, 1, 0, 5), P("Plank", 1, 2, 0, 5) }, {}, { 5, 5, 5 }); CHECK(r.size() == 1 && Has(r, "Plank and 2 more")); }
    { auto a = P("Plank", 1, 0, 0, 5), b = P("Rope", 2, 1, 0, 5); b.hangs = true; CHECK(Run({ a, b }, {}, { 5, 5 }).empty()); }
    { auto a = P("Plank", 1, 0, 0, 5), b = P("Cat", 2, 0, 0, 6); b.person = true; CHECK(Run({ a, b }, {}, { 5, 0 }).size() == 1); }   // a cat holds nothing up
    { auto a = P("Rock", 1, 0, 0, 5); a.shaped = false; CHECK(Run({ a }, {}, { 5 }).empty()); }
    { auto r = Run({ P("Crate", 1, 0, 0, 0), P("Crate", 1, 0, 0, 0) }); CHECK(r.size() == 1 && Has(r, "same place")); auto t = P("Crate", 1, 0, 0, 0); t.rows[0] = t.rows[4] = 0; t.rows[1] = 1; t.rows[3] = -1; CHECK(Run({ P("Crate", 1, 0, 0, 0), t }).empty()); CHECK(Run({ P("Crate", 1, 0, 0, 0), P("Barrel", 2, 0, 0, 0) }).empty()); }
    { auto a = P("Soldier", 1, 0, 0, 0); a.person = a.guard = true; CHECK(Run({ a }).empty()); CHECK(Has(Run({ a }, {}, {}, { 1 }), "nobody can walk")); a.p[2] = -2; CHECK(Has(Run({ a }, {}, {}, { 1 }), "in the water")); }
    { auto a = P("Schooner", 1, 0, 0, 0); a.ship = true; CHECK(Run({ a }, {}, { 9 }).empty()); CHECK(Has(Run({ a }, {}, {}, {}, { 1 }), "deep water")); a.leftOut = true; CHECK(Has(Run({ a }, {}, {}, {}, { 1 }), "left out")); }
    {   CheckMap m; m.own = m.startSet = true; m.edge = { { -10, -10 }, { 10, -10 }, { 10, 10 }, { -10, 10 } }; CHECK(Has(Run({}, m), "not closed")); m.edgeClosed = true; CHECK(Run({}, m).empty());
        m.start[0] = 20; CHECK(Has(Run({}, m), "arrives outside")); m.own = false; CHECK(Run({}, m).empty());
        m.steps = { { 1, { 0, 30, 0 } }, { 2, {} }, { 3, {} } }; auto r = Run({}, m); CHECK(r.size() == 3 && Has(r, "Quest step 1 is outside") && Has(r, "step 2: there are no quest items") && Has(r, "step 3: there are no soldiers"));
        auto q = P("Chest", 1, 0, 0, 0), s = P("Soldier", 2, 3, 0, 0); q.quest = true; s.person = s.guard = true; CHECK(Run({ q, s }, m).size() == 1); q.p[0] = 50; CHECK(Has(Run({ q, s }, m), "quest item is outside")); }
    { std::vector<CheckPiece> v; for (int i = 0; i < 8; ++i) { v.push_back(P("People", 100 + i, i * 2.0f, 0, 0)); v.back().person = true; } CHECK(Run(v).size() == 1 && Has(Run(v), "8 groups")); v.pop_back(); CHECK(Run(v).empty()); }
    { std::vector<CheckPiece> v; for (int i = 0; i < 3700; ++i) v.push_back(P("Crate", 1, (float)(i % 60) * 3, (float)(i / 60) * 3, 0)); CHECK(Has(Run(v), "3700 of 4096")); }
    printf("check: %d checks, %d failed\n", checks, fails); return fails != 0;
}
