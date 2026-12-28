// N26: which of the game's 11 forts has the player taken in the game's own way? Read only, never written.
// Path and offsets: work\phase7\facts\F-fort-captured.md (static, from the game's own test sub_F90C60: the fort's mission is in state 6).
// Anything unexpected on the way = no answer (the last one stays), never "not taken".
#include "common.h"
#include <string.h>

namespace {
// order = the first 11 rows of kPlace (native_waters.inl)
const uint64_t kFort[11] = { 0x78A271D38ull /*Dry Tortuga*/, 0x7B76D2984ull /*Eleuthera*/, 0x7B76D2982ull /*Conttoyor*/, 0x7B76D297Full /*Castillo de Jagua*/, 0x7B76D2985ull /*Gibara*/,
    0x7B76D2983ull /*Cabo de Cruz*/, 0x669E09E42ull /*Punta Guarico*/, 0x7B76D2981ull /*Chinchorro*/, 0x7B76D2980ull /*Charlotte*/, 0x7B76D2986ull /*Navassa*/, 0x78A271D39ull /*Serranilla*/ };

uint32_t Obj(const uint8_t* cell) { uint32_t o; int32_t f; memcpy(&o, cell, 4); memcpy(&f, cell + 8, 4); return o & (uint32_t)(f >> 31); }
bool R32(uint32_t a, uint32_t* v) { return ReadMemGuarded(a, v, 4); }
bool Is(uint32_t o, uint32_t vt) { uint32_t v; return o && R32(o, &v) && v == vt; }
// an array member (pointer at +at, u16 count at +at+6) holds pointers to 20-byte cells (read live, 2026-12-22, run L1-S1)
uint32_t Cells(uint32_t o, uint32_t at, uint32_t* arr) { uint32_t n = 0; return R32(o + at, arr) && ReadMemGuarded(o + at + 6, &n, 2) && *arr ? n : 0; }

bool Cell(uint32_t arr, uint32_t i, uint8_t* cell) { uint32_t c; return R32(arr + 4 * i, &c) && c && ReadMemGuarded(c, cell, 20); }

bool Once(uint32_t* out)
{
    uint8_t load[2]; if (!ReadMemGuarded(0x02AC359Cu, load, 2) || load[0] || load[1]) return false;             // a save is being applied
    uint32_t mm; if (!R32(0x02AC1E8Cu, &mm) || !Is(mm, 0x01E59B68u)) return false;
    uint8_t rdy, m2e, m31; if (!ReadMemGuarded(mm + 0x130, &rdy, 1) || !ReadMemGuarded(mm + 0x2E, &m2e, 1) || !ReadMemGuarded(mm + 0x31, &m31, 1)) return false;
    if (!(rdy & 0x40) || (rdy & 0x20) || m2e || m31) return false;                                               // not complete, a replay, or being set up again
    uint32_t rc; uint8_t cell[20]; uint64_t id; if (!R32(mm + 0xC, &rc) || !ReadMemGuarded(rc, cell, 20)) return false;
    memcpy(&id, cell + 0xC, 8); const uint32_t root = Obj(cell); if (id != 0x669E09D86ull || !Is(root, 0x01E5DCC4u)) return false;
    uint32_t ga; const uint32_t gn = Cells(root, 0x18, &ga); uint32_t found = 0, taken = 0;
    for (uint32_t g = 0; g < gn && g < 200; ++g) {
        if (!Cell(ga, g, cell)) return false;
        const uint32_t grp = Obj(cell); if (!Is(grp, 0x01E54C94u)) continue;
        uint32_t ma; const uint32_t mn = Cells(grp, 0x34, &ma);
        for (uint32_t m = 0; m < mn && m < 400; ++m) {
            if (!Cell(ma, m, cell)) return false;
            memcpy(&id, cell + 0xC, 8);
            for (int k = 0; k < 11; ++k) if (id == kFort[k]) {
                const uint32_t ms = Obj(cell); uint64_t st; if (!Is(ms, 0x01E67C90u) || !ReadMemGuarded(ms + 0x20, &st, 8)) return false;
                found |= 1u << k; if (((st >> 10) & 0xF) == 6) taken |= 1u << k;
            }
        }
    }
    if (found != 0x7FF) return false;
    *out = taken; return true;
}
}  // namespace

#ifdef ALC_TESTBUILD
int Forts_Mission(uint64_t want)   // test only, reads only: state of a mission (3 available, 5 in progress, 6 completed), -1 = not found
{
    uint32_t mm, rc; uint8_t cell[20]; if (!R32(0x02AC1E8Cu, &mm) || !Is(mm, 0x01E59B68u) || !R32(mm + 0xC, &rc) || !ReadMemGuarded(rc, cell, 20)) return -1; const uint32_t root = Obj(cell); if (!Is(root, 0x01E5DCC4u)) return -1; uint32_t ga; const uint32_t gn = Cells(root, 0x18, &ga);
    for (uint32_t g = 0; g < gn && g < 200; ++g) { if (!Cell(ga, g, cell)) return -1; const uint32_t grp = Obj(cell); if (!Is(grp, 0x01E54C94u)) continue; uint32_t ma; const uint32_t mn = Cells(grp, 0x34, &ma);
        for (uint32_t m = 0; m < mn && m < 400; ++m) { uint64_t id, st; if (!Cell(ma, m, cell)) return -1; memcpy(&id, cell + 0xC, 8); const uint32_t ms = Obj(cell); if (id == want && Is(ms, 0x01E67C90u) && ReadMemGuarded(ms + 0x20, &st, 8)) return (int)((st >> 10) & 0xF); } }
    return -1;
}
#endif
// About once a second. True when three reads in a row gave the same answer; bit i = the game's fort i is the player's.
bool Forts_Captured(uint32_t* mask)
{
    static uint32_t last = 0; static int same = 0; uint32_t now = 0;
    if (!Once(&now)) { same = 0; return false; }
    same = same && now == last ? same + 1 : 1; last = now;
    if (same < 3) return false;
    *mask = now; return true;
}
