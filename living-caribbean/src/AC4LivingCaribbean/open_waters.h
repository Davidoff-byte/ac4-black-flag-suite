// AC4LivingCaribbean - which waters has the game opened to this player? (N28t). The game closes parts of the sea until its story opens them, and desynchronizes
// whoever sails in. How far depends on the save, so the game's own countdown decides: a square of the sea becomes OPEN after ten quiet seconds at sea in it and
// SHUT when the countdown runs there; a quiet visit opens it again. What nobody has sailed yet counts as open north of the two walls of the sea world
// (CAR_OOB_WorldProgression_001_East and _West, joined through Cuba and Hispaniola; line made and checked by work/phase7/n28/mkline.py), and south of them
// only close to a square that is open. Pure code: no game, no files (tests: work/phase7/n28/open_test.cpp).
#pragma once
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
namespace waters {
const float kX0 = -9216.0f, kCell = 1024.0f; const int kN = 18, kQuiet = 10; const float kNear = 2600.0f, kKeep = 1000.0f;
enum : uint8_t { UNKNOWN = 0, OPEN = 1, SHUT = 2 };
inline bool North(float x, float y)
{
    static const short line[64] = { 1824, 1632, 1440, 1312, 1184, 1152, 1152, 1152, 1216, 1120, 1216, 1248, 1280, 1568, 1472, 1376, 1184, 1728, 1888, 1856, 1856, 1856, 1888, 1664, 1632, 1504,
        1504, 1216, 1088, 1024, 832, 352, 64, 0, -96, -256, -320, -768, -768, -704, -768, -800, -768, -832, -1120, -1216, -1280, -1376, -1440, -1152, -1216, -1280, -1376, -1440, -1472, -1408,
        -1408, -1312, -1056, -832, -544, -192, 96, 320 };
    int i = (int)floorf((x + 8192.0f) / 256.0f); i = i < 0 ? 0 : i > 63 ? 63 : i; return y > (float)line[i];
}
struct Map {   // a square that the walls cut in two has a state for each side: [0] south, [1] north
    uint8_t c[2][kN][kN] = {}, q[2][kN][kN] = {}; unsigned version = 1; bool south = false;   // south: a square south of the walls is open
    static int Ix(float v) { const int i = (int)floorf((v - kX0) / kCell); return i < 0 ? 0 : i >= kN ? kN - 1 : i; }
    static float Mid(int i) { return kX0 + (i + 0.5f) * kCell; }
    bool Put(int side, int r, int k, uint8_t v)
    {
        q[side][r][k] = 0; if (c[side][r][k] == v) return false; c[side][r][k] = v; ++version;
        south = false; for (int i = 0; i < kN * kN; ++i) if (c[0][i / kN][i % kN] == OPEN) south = true; return true;
    }
    bool Set(float x, float y, uint8_t v) { return Put(North(x, y), Ix(y), Ix(x), v); }
    // one second at sea; counting: the game's countdown runs. true = the map changed
    bool Second(float x, float y, bool counting)
    {
        const int n = North(x, y), r = Ix(y), k = Ix(x); if (counting) return Put(n, r, k, SHUT);
        if (c[n][r][k] == OPEN || ++q[n][r][k] < kQuiet) return false; return Put(n, r, k, OPEN);
    }
    bool Reach(float x, float y) const
    {
        const bool n = North(x, y); const uint8_t own = c[n][Ix(y)][Ix(x)]; if (own != UNKNOWN) return own == OPEN; if (n) return true; bool near_ = false;
        for (int r = 0; r < kN; ++r) for (int k = 0; k < kN; ++k) {
            if (c[0][r][k] == UNKNOWN) continue; const float dx = Mid(k) - x, dy = Mid(r) - y, d = dx * dx + dy * dy;
            if (c[0][r][k] == SHUT && d < kKeep * kKeep) return false; if (c[0][r][k] == OPEN && d < kNear * kNear) near_ = true;
        }
        return near_;
    }
    // text: one line per known square, "<x> <y> north|south open|shut" (its middle), so that a person can read and mend it
    void Line(const char* l)
    {
        float x, y; if (sscanf_s(l, "%f %f", &x, &y) != 2 || !(x > kX0 && x < -kX0 && y > kX0 && y < -kX0)) return;
        const int n = strstr(l, " north ") ? 1 : strstr(l, " south ") ? 0 : -1, v = strstr(l, " open") ? OPEN : strstr(l, " shut") ? SHUT : UNKNOWN; if (n >= 0 && v) Put(n, Ix(y), Ix(x), (uint8_t)v);
    }
};
}  // namespace waters
