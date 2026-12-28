// AC4LivingCaribbean N29g - which fallen people count for "Defeat 5 soldiers". Pure logic, tested by work/phase7/tools/soldier_count_test.cpp.
#pragma once
#include <stdint.h>
#include <string.h>
struct SoldierCount {
    enum { CAP = 32, GOAL = 5 }; static constexpr float NEAR_M = 40.0f;
    struct Man { uint32_t hp; float dist; };
    Man now[CAP] = {}, was[CAP] = {}; int nNow = 0, nWas = 0;
    // people of kind 2 with one of the fighter roles; seen in the game's own data for every fallen man of KRYS-1 and KRYS-2 (roles 1 and 23)
    static bool Fights(int kind, int role) { if (kind != 2 && kind != 3) return false; switch (role) { case 1: case 3: case 5: case 6: case 15: case 16: case 17: case 23: case 25: case 28: return true; } return false; }
    // the soldiers around the player, once a second. The list before it is kept: a man who fell in between may have left the new one
    void See(const Man* m, int n) { if (n > CAP) n = CAP; if (n == nNow && !memcmp(m, now, sizeof(Man) * n)) return; memcpy(was, now, sizeof(was)); nWas = nNow; memset(now, 0, sizeof(now)); if (n > 0) memcpy(now, m, sizeof(Man) * n); nNow = n; }
    void Forget() { nNow = nWas = 0; memset(now, 0, sizeof(now)); memset(was, 0, sizeof(was)); }
    float Dist(uint32_t hp) const { for (int i = 0; i < nNow; ++i) if (now[i].hp == hp) return now[i].dist; for (int i = 0; i < nWas; ++i) if (was[i].hp == hp) return was[i].dist; return -1; }
    // one health record: a soldier close by whose health went from above zero to zero or below
    bool Fell(uint32_t hp, int before, int after) const { if (!hp || before <= 0 || after > 0) return false; const float d = Dist(hp); return d >= 0 && d <= NEAR_M; }
};
