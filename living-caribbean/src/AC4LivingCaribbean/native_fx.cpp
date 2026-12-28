// AC4LivingCaribbean N29i - native_fx.h. AC4BFSP.exe 1.08, image base 0x400000. Read in IDA 2026-12-24; "live" = seen working in one of our other projects.
//  objects  copy 0x00527BA0 thiscall(src, Entity** out), place 0x00431490 thiscall(ent, float4* aligned), add 0x0070E860 thiscall(world, ent), remove 0x0070E880 (live)
//           a copy needs one reference on its own handle cell (entity +0xC8, low 24 bits of cell[2]) or the collector frees it (map editor, live)
//  effects  0x00692C70 thiscall([world+0x60], cell** out, fx, entity or 0, 0,0,0,0); position 0x0067CE70 thiscall([world+0x60], cell (takes a reference), 0x9EDB8CDD, float4*),
//           as 0x005F7BF0 does for an effect without an entity; stop 0x00691690 thiscall(.., cell (takes a reference), 0, 0); a ship's own effects: pack 0x011BC8B0 cdecl(ship)
//  side     component 0x005200C0(ship, 0x010A9E80()) +0x80 = faction cell; set 0x01B03C50 thiscall(component, cell**); allied 0x011BBFE0, enemy 0x011BBEF0 cdecl(ship, ship)
//  marker   0x018661B0 / 0x018600E0 with settings 0x0181A6A0 (live)      prompt  0x00FA4DC0 cdecl(entity + 0xC8, wchar_t** text, type, seconds, flag), away 0x00FA4E00(entity + 0xC8)
//  weather  0x00434A90, time 0x0040D0C0 (live)                           world   id 0x009F0B50 thiscall(world)
#include "native_fx.h"
#include "places.h"
#include "world_spots.h"
#include "common.h"
#include "crash.h"
#include <windows.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

bool Game_Look(uint32_t* world, uint32_t* player, uint32_t* ships);
void Native_Emit(const char* event, const char* outcome, const char* fields);
#ifdef ALC_TESTBUILD
int Forts_Mission(uint64_t id);   // native_forts.cpp
const uint64_t kNavalM[11] = { 0x80F6A776Cull, 0x81D96F54Dull, 0x81D96F54Aull, 0x81D96F544ull, 0x81D96F54Full, 0x81DF6F816ull, 0, 0x81D96F548ull, 0x81D96F546ull, 0x81D96F551ull, 0x81DF6F818ull };   // facts/C-forts.md
const uint64_t kLandM[11] = { 0x78A271D38ull, 0x7B76D2984ull, 0x7B76D2982ull, 0x7B76D297Full, 0x7B76D2985ull, 0x7B76D2983ull, 0, 0x7B76D2981ull, 0x7B76D2980ull, 0x7B76D2986ull, 0x78A271D39ull };
#endif

#ifdef ALC_TESTBUILD
extern float g_testCam[6];
#endif
namespace {
bool Rd(uintptr_t a, void* o, size_t n) { __try { memcpy(o, (const void*)a, n); return true; } __except (EXCEPTION_EXECUTE_HANDLER) { return false; } }
uint32_t Rd32(uintptr_t a) { uint32_t v = 0; Rd(a, &v, 4); return v; }
const uint32_t kNoCell = 0x04DD5F8Cu;
uint32_t Obj(uint32_t cell) { uint32_t o = 0; int32_t f = 0; return cell && cell != kNoCell && Rd(cell, &o, 4) && Rd(cell + 8, &f, 4) && f < 0 ? o : 0; }
void Ref(uint32_t cell) { InterlockedIncrement((volatile LONG*)(uintptr_t)(cell + 4)); }
void Unref(uint32_t* cell) { if (*cell) ((int(__thiscall*)(uint32_t*))0x016A8F70u)(cell); *cell = 0; }
const char* ClassName(uint32_t obj)
{
    const uint32_t vt = Rd32(obj); if (vt < 0x401000 || vt > 0x4F00000) return ""; const uint32_t fn = Rd32(vt + 20); uint8_t b[6]; if (fn < 0x401000 || fn > 0x4F00000 || !Rd(fn, b, 6) || b[5] != 0xC3) return "";
    uint32_t imm; memcpy(&imm, b + 1, 4); const uint32_t rec = b[0] == 0xA1 ? Rd32(imm) : b[0] == 0xB8 ? imm : 0, nm = rec ? Rd32(rec + 0xC) : 0; char c = 0; return nm >= 0x401000 && nm < 0x5000000 && Rd(nm, &c, 1) && c ? (const char*)(uintptr_t)nm : "";
}
bool PosOf(uint32_t ent, float p[3]) { return Rd(ent + 0x40, p, 12) && isfinite(p[0]) && isfinite(p[1]) && isfinite(p[2]); }

volatile LONG g_ownMask = 0; const int kNotThisFort = 6;   // N29p. Punta Guarico belongs to a story mission: never touched
// ---- objects -----------------------------------------------------------------------------------------------------------------------
uint32_t CopyObject(uint32_t world, uint32_t src, const float p[3], float turn)   // turn in degrees, on top of the source's own
{
    uint32_t e = 0; if (!world || !src) return 0; ((int(__thiscall*)(void*, uint32_t*))0x00527BA0u)((void*)(uintptr_t)src, &e); if (!e) return 0;
    if (turn != 0) { const float a = turn * 0.01745329f, c = cosf(a), s = sinf(a); for (int r = 0; r < 3; ++r) { float* v = (float*)(uintptr_t)(e + 0x10 + 16 * r); const float x = v[0], y = v[1]; v[0] = x * c - y * s; v[1] = x * s + y * c; } }
    alignas(16) float v[4] = { p[0], p[1], p[2], 1.0f }; Rd(e + 0x4C, &v[3], 4); ((int(__thiscall*)(void*, float*))0x00431490u)((void*)(uintptr_t)e, v);
    const uint32_t hc = Rd32(e + 0xC8); if (hc && Rd32(hc) == e) InterlockedIncrement((volatile LONG*)(uintptr_t)(hc + 8));
    ((void(__thiscall*)(void*, void*))0x0070E860u)((void*)(uintptr_t)world, (void*)(uintptr_t)e); return e;
}
void RemoveObject(uint32_t e) { const uint32_t w = Rd32(e + 0x5C); if (w) ((void(__thiscall*)(void*, void*))0x0070E880u)((void*)(uintptr_t)w, (void*)(uintptr_t)e); }

// ---- effects -----------------------------------------------------------------------------------------------------------------------
uint32_t FxOfShip(uint32_t ship, int at) { const uint32_t pack = ((uint32_t(__cdecl*)(uint32_t))0x011BC8B0u)(ship); return pack ? Obj(Rd32(pack + at)) : 0; }
uint32_t PlayFx(uint32_t world, uint32_t fx, uint32_t ent, const float* p)   // the running effect's cell (ours: Unref), 0 = did not start
{
    const uint32_t m = world ? Rd32(world + 0x60) : 0; if (!m || !fx) return 0; uint32_t cell = 0; ((void*(__thiscall*)(void*, uint32_t*, uint32_t, uint32_t, int, int, int, int))0x00692C70u)((void*)(uintptr_t)m, &cell, fx, ent, 0, 0, 0, 0);
    if (!Obj(cell)) { if (cell) Unref(&cell); return 0; }
    if (p) { alignas(16) float v[4] = { p[0], p[1], p[2], 1.0f }; Ref(cell); ((void(__thiscall*)(void*, uint32_t, uint32_t, float*))0x0067CE70u)((void*)(uintptr_t)m, cell, 0x9EDB8CDDu, v); }
    return cell;
}
void StopFx(uint32_t world, uint32_t* cell) { const uint32_t m = world ? Rd32(world + 0x60) : 0; if (m && Obj(*cell)) { Ref(*cell); ((void(__thiscall*)(void*, uint32_t, int, int))0x00691690u)((void*)(uintptr_t)m, *cell, 0, 0); } Unref(cell); }

// ---- a ship's side -----------------------------------------------------------------------------------------------------------------
uint32_t SideComp(uint32_t ship) { return ship ? ((uint32_t(__thiscall*)(void*, void*))0x005200C0u)((void*)(uintptr_t)ship, ((void*(__cdecl*)())0x010A9E80u)()) : 0; }
uint32_t SideCell(uint32_t ship) { const uint32_t c = SideComp(ship); return c ? Rd32(c + 0x80) : 0; }
bool SetSide(uint32_t ship, uint32_t cell) { const uint32_t c = SideComp(ship); if (!c || !Obj(cell)) return false; uint32_t v = cell; ((void(__thiscall*)(void*, uint32_t*))0x01B03C50u)((void*)(uintptr_t)c, &v); return Rd32(c + 0x80) == cell; }

}  // namespace
bool Fx_SetSide(uint32_t ship, uint32_t like) { const uint32_t c = SideCell(like); return Obj(c) && (SideCell(ship) == c || SetSide(ship, c)); }
uint64_t Fx_SideId(uint32_t ship)
{
    const uint32_t a = ship ? Rd32(ship + 0x60) : 0; uint16_t n = 0; if (!a || !Rd(ship + 0x66, &n, 2) || n > 64) return 0;
    for (int i = 0; i < n; ++i) { const uint32_t c = Rd32(a + 4 * i), cell = c ? Rd32(c + 0x80) : 0; uint64_t id = 0; if (cell > 0x10000 && Rd(cell + 0xC, &id, 8) && (id == kSideSpain || id == kSideBritain || id == kSidePlayer) && Obj(cell)) return id; }
    return 0;
}
namespace {
// ---- marker, prompt ---------------------------------------------------------------------------------------------------------------
struct MarkKey { uint32_t cell; uint8_t index, pad[3]; };
bool AddMark(MarkKey* k, uint32_t ent, uint32_t type)
{
    const uint32_t m = Rd32(0x04DFB174u), cell = ent ? Rd32(ent + 0xC8) : 0; uint16_t n = 0; if (!m || !cell || !Rd(m + 0x16, &n, 2) || type >= n) return false; Ref(cell); *k = MarkKey{ cell, 0, { 0, 0, 0 } };
    uint32_t set = 0; ((uint32_t*(__cdecl*)(uint32_t*, uint32_t))0x0181A6A0u)(&set, type); if (!set || set == kNoCell) { Unref(&set); Unref(&k->cell); return false; }
    ((int(__cdecl*)(int, MarkKey*, uint32_t, int, int, int, int))0x018661B0u)(0, k, set, 3, 2, 0, -1); return true;   // takes the settings' reference
}
void RemoveMark(MarkKey* k) { if (!k->cell) return; if (Rd32(0x04DFB174u)) ((int(__cdecl*)(int, MarkKey*))0x018600E0u)(0, k); Unref(&k->cell); }
void Prompt(uint32_t ent, const wchar_t* text, int type, float seconds)
{
    const uint32_t key = ent + 0xC8; ((void(__cdecl*)(uint32_t))0x00FA4E00u)(key); const wchar_t* t = text; ((int(__cdecl*)(uint32_t, const wchar_t**, int, float, int))0x00FA4DC0u)(key, &t, type, seconds, 0);
}

}  // namespace
// The game's own "force a naval fight" step (0x011DBFF0, read 2026-12-24): navigation to the target in mode 5, then the ship's target.
bool Fx_Attack(uint32_t ship, uint32_t target)
{
    __try {
        if (!ship || !target || !Obj(Rd32(ship + 0xC8)) || !Obj(Rd32(target + 0xC8))) return false;
        const uint32_t ai = ((uint32_t(__cdecl*)(uint32_t))0x006F5F70u)(ship), gcl = ((uint32_t(__cdecl*)(uint32_t, int))0x00FB3220u)(ship, 0); if (!ai || !gcl) return false;
        const uint32_t bits = Rd32(ai + 0x40), kb = Rd32(0x027B5B94u), kf = Rd32(0x027B5770u); uint16_t b = 0, f = 0; if (!bits || !kb || !kf || !Rd(kb + 0x42, &b, 2) || !Rd(kf + 0x42, &f, 2)) return false;
        if (!(Rd32(bits + 4u * (b >> 5)) >> (b & 31) & 1)) {
            const uint32_t h = ((uint32_t(__cdecl*)(uint32_t, uint32_t, uint32_t))0x00A085B0u)(0x1D0, 0x10, Rd32(0x04DD5EE0u)), m = ((uint32_t(__cdecl*)(uint32_t, uint32_t, uint32_t))0x004061F0u)(0x1D0, 0x10, h); if (!m) return false;
            const uint32_t nav = ((uint32_t(__thiscall*)(uint32_t))0x01218DA0u)(m); __declspec(align(16)) uint8_t p[0xE0] = {}; ((void(__thiscall*)(void*))0x01A297D0u)(p);
            *(int*)(p + 0x24) = 5; ((void(__thiscall*)(void*, uint32_t))0x012C68C0u)(p, target + 0xC8); ((void(__thiscall*)(uint32_t, void*))0x0120F110u)(nav, p);
            ((void(__cdecl*)(uint32_t, uint32_t, int))0x01237DE0u)(nav, ship, Rd32(bits + 4u * (f >> 5)) >> (f & 31) & 1); ((void(__thiscall*)(uint32_t))(uintptr_t)Rd32(Rd32(nav) + 0x34))(nav); ((void(__thiscall*)(void*))0x01A1BB60u)(p);
        }
        ((int(__thiscall*)(uint32_t, uint32_t, int))0x012212D0u)(gcl, target + 0xC8, 1); return true;
    } __except (Own_Fault(GetExceptionInformation(), "ship attack")) { return false; }
}
uint32_t Fx_TargetOf(uint32_t ship) { uint32_t g = 0; __try { g = ship ? ((uint32_t(__cdecl*)(uint32_t, int))0x00FB3220u)(ship, 0) : 0; } __except (Own_Fault(GetExceptionInformation(), "ship target")) { g = 0; } const uint32_t c = g ? Rd32(g + 0x544) : 0; return c ? Obj(c) : 0; }
void Fx_Friend(int slot, uint32_t ent)
{
    static MarkKey k[4] = {}; static uint32_t on[4] = {}; if (slot < 0 || slot > 3 || (on[slot] == ent && (!ent || k[slot].cell == Rd32(ent + 0xC8)))) return;   // N29q: the same ship, not another one at the same address (a new world, a later fight)
    __try { if (on[slot]) RemoveMark(&k[slot]); on[slot] = 0; if (ent && AddMark(&k[slot], ent, 0x29)) on[slot] = ent; } __except (Own_Fault(GetExceptionInformation(), "ally marker")) { k[slot] = MarkKey{}; on[slot] = 0; }
}
namespace {
// ---- weather, time, place ---------------------------------------------------------------------------------------------------------
uint32_t Ambiance(uint32_t world) { const uint32_t m = world ? Rd32(world + 0x91C) : 0; return m && Rd32(m + 0xB4) == 0x027485B8u ? m : 0; }
uint32_t Season(uint32_t world) { const uint32_t m = Ambiance(world); return m ? Obj(Rd32(m + 0x28)) : 0; }
bool SetWeather(uint32_t world, int i, bool smooth)
{
    const uint32_t s = Season(world); uint16_t n = 0; const uint32_t list = s ? Rd32(s + 0x3C) : 0; if (!list || !Rd(s + 0x42, &n, 2) || i < 0 || i >= n || n >= 64 || !Rd32(list + 4u * i)) return false;
    *(volatile uint8_t*)(uintptr_t)(0x027485B8u + 0x3D) = smooth ? 1 : 0; ((char(__thiscall*)(void*, void*, char, char))0x00434A90u)((void*)(uintptr_t)0x027485B8u, (void*)(uintptr_t)(list + 4u * i), 1, 0); return true;
}
uint32_t Clock(uint32_t world) { const uint32_t m = world ? Rd32(world + 0x8F0) : 0; return m && Rd32(m) == 0x01E3F878u && Rd32(0x01E3F878u + 0x6C) == 0x0040D0C0u ? m : 0; }
float TimeOfDay(uint32_t world) { const uint32_t m = Clock(world), c = m ? Rd32(m + 0xB4) : 0; float h = -1; return c && Rd(c, &h, 4) && h >= 0 && h < 24 ? h : -1.0f; }
bool SetTime(uint32_t world, float h) { const uint32_t m = Clock(world); if (!m || !(h >= 0 && h < 24)) return false; ((int(__thiscall*)(void*, float))0x0040D0C0u)((void*)(uintptr_t)m, h); return true; }
uint64_t WorldId(uint32_t world) { return world ? ((uint64_t(__thiscall*)(void*))0x009F0B50u)((void*)(uintptr_t)world) : 0; }

// ---- a fight at night or in a storm. Seen in game N29-PR1: the open sea has five weathers, 3 is the storm; the clock takes any hour. The hours run quickly, they never jump.
const uint64_t kSeaWorld = 0x373CA8CEEull; const float kNightAt = 22.5f, kHoursPerSec = 0.9f; const int kStorm = 3, kWeathers = 5;
volatile LONG g_sky = 0; bool g_fxOn = true; enum { N_DAY = 0, N_SETS, N_NIGHT, N_RISES, N_OWN }; int g_night = N_DAY; float g_t0 = 0, g_left = 0; bool g_storm = false; int g_w0 = 0; uint8_t g_rand0 = 0; DWORD g_skyAt = 0; uint32_t g_skyWorld = 0;
float Mod24(float h) { h = fmodf(h, 24.0f); return h < 0 ? h + 24.0f : h; }
int WeatherNow(uint32_t world) { const uint32_t s = Season(world); uint16_t n = 0; return s && Rd(s + 0x42, &n, 2) && n == kWeathers ? (int8_t)Rd32(s + 0x50) : -1; }
// Waterspouts: in a storm or rain the game may start one at its fixed places, and one can sink the Jackdaw in seconds (N29-AL4, N29-AL5). The game has its own switch for them,
// NavalManager::[+0x430], set by 0x01067CA0(bool), which also ends the ones under way. Off while OUR storm is on; given back when that storm has gone. The game's own weather is left alone.
uint32_t g_spoutNM = 0; DWORD g_spoutAt = 0;
int WeatherKind() { const uint32_t p = Obj(Rd32(0x02748600u)); return p ? (int)Rd32(p + 0x118) : -1; }
void SpoutsOff(uint32_t nm, bool off) { ((void(__thiscall*)(void*, char))0x01067CA0u)((void*)(uintptr_t)nm, off ? 1 : 0); char f[60]; _snprintf_s(f, sizeof(f), _TRUNCATE, "\"waterspouts\":%d", off ? 0 : 1); Native_Emit("sky", "info", f); }
void SpoutTick(uint32_t world)   // open sea only
{
    const uint32_t nm = Rd32(world + 0x8F4); if (!nm) return; uint8_t off = 0; Rd(nm + 0x430, &off, 1);
    if (g_spoutNM && g_spoutNM != nm) g_spoutNM = 0;   // the world was loaded anew: its own switch counts
    if (g_storm) { if (!off) { SpoutsOff(nm, true); g_spoutNM = nm; } g_spoutAt = GetTickCount(); }
    else if (g_spoutNM) { const int k = WeatherKind(); if ((k != 3 && k != 4) || (int)(GetTickCount() - g_spoutAt) > 90000) { if (off) SpoutsOff(nm, false); g_spoutNM = 0; } }
}
bool SkyMoves() { return g_fxOn && (g_sky != 0 || g_night != N_DAY || g_storm || g_spoutNM); }
void SkyTick(uint32_t world)
{
    const DWORD now = GetTickCount(); float dt = (float)(now - g_skyAt) / 1000.0f; g_skyAt = now; if (dt > 0.2f) dt = 0.2f; const LONG want = g_sky; char f[140];
    if (world != g_skyWorld) { g_skyWorld = world; g_night = N_DAY; g_storm = false; }   // the world was loaded anew: its own time and weather count
    if ((want || g_night || g_storm || g_spoutNM) && WorldId(world) != kSeaWorld) return;
    if (!g_storm && (want & SKY_STORM)) {
        const int w = WeatherNow(world); const uint32_t m = Ambiance(world); if (w >= 0 && w != kStorm && m && SetWeather(world, kStorm, true)) { g_w0 = w; Rd(m + 0xB1, &g_rand0, 1); *(volatile uint8_t*)(uintptr_t)(m + 0xB1) = 1; g_storm = true; _snprintf_s(f, sizeof(f), _TRUNCATE, "\"storm\":1,\"was\":%d", w); Native_Emit("sky", "info", f); }
        else InterlockedAnd(&g_sky, ~(LONG)SKY_STORM);   // a storm already, or not readable: nothing to do
    } else if (g_storm && !(want & SKY_STORM)) {
        const uint32_t m = Ambiance(world); if (m) *(volatile uint8_t*)(uintptr_t)(m + 0xB1) = g_rand0; const int w = WeatherNow(world); if (w == kStorm) SetWeather(world, g_w0, true); g_storm = false; _snprintf_s(f, sizeof(f), _TRUNCATE, "\"storm\":0,\"was\":%d,\"now\":%d", w, g_w0); Native_Emit("sky", "info", f);
    }
    if (g_storm && (want & SKY_STORM)) {   // N29-AL3: a change still under way (the storm of the fight before, being taken off) can win over ours: look every 5 s and call it again
        static DWORD look = 0; if (!look) look = now; if ((int)(now - look) >= 5000) { look = now; if (WeatherNow(world) != kStorm && SetWeather(world, kStorm, true)) { _snprintf_s(f, sizeof(f), _TRUNCATE, "\"storm\":1,\"again\":1"); Native_Emit("sky", "info", f); } }
    }
    SpoutTick(world);
    const float t = TimeOfDay(world); if (t < 0) { g_night = N_DAY; InterlockedAnd(&g_sky, ~(LONG)SKY_NIGHT); return; } const bool dark = (want & SKY_NIGHT) != 0;
    if (g_night == N_DAY && dark) { if (t >= 20.5f || t < 4.5f) g_night = N_OWN; else { g_t0 = t; g_left = Mod24(kNightAt - t); g_night = N_SETS; _snprintf_s(f, sizeof(f), _TRUNCATE, "\"night\":1,\"was\":%.2f", t); Native_Emit("sky", "info", f); } }
    else if (g_night == N_OWN && !dark) g_night = N_DAY;
    else if ((g_night == N_SETS || g_night == N_NIGHT) && !dark) { const float ran = g_night == N_NIGHT ? Mod24(t - kNightAt) : 0.0f, to = Mod24(g_t0 + (ran < 6 ? ran : 0.0f)); g_left = Mod24(to - t); g_night = N_RISES; _snprintf_s(f, sizeof(f), _TRUNCATE, "\"night\":0,\"was\":%.2f,\"to\":%.2f", t, to); Native_Emit("sky", "info", f); }
    if (g_night == N_SETS || g_night == N_RISES) { const float d = kHoursPerSec * dt < g_left ? kHoursPerSec * dt : g_left; SetTime(world, Mod24(t + d)); g_left -= d; if (g_left <= 0.001f) g_night = g_night == N_SETS ? N_NIGHT : N_DAY; }
}
#include "native_hideout.inl"
#include "native_world_things.inl"
#ifdef ALC_TESTBUILD
volatile LONG g_have = 0; char g_cmd[300]; struct Live { uint32_t fx; } g_fx[24]; int g_fxN = 0; uint32_t g_made[40]; int g_madeN = 0; MarkKey g_mark[8]; int g_markN = 0;
DWORD g_watchEnd = 0, g_watchAt = 0; uint32_t g_world = 0; wchar_t g_text[120];
void Out(const char* e, bool ok, const char* f) { Native_Emit(e, ok ? "pass" : "fail", f); }
struct ShipSeen { uint32_t ent, gcl; float p[3]; }; ShipSeen g_ship[64]; int g_ships = 0; uint32_t g_jack = 0;
void Ships()
{
    g_ships = 0; g_jack = 0; uint32_t w = 0, pl = 0, mgr = 0; Game_Look(&w, &pl, &mgr); const uint32_t list = mgr ? Rd32(mgr + 0x3E8) : 0; uint16_t n = 0; if (mgr) Rd(mgr + 0x3EE, &n, 2);
    for (int i = 0; i < n && i < 256 && list && g_ships < 64; ++i) {
        const uint32_t hc = Rd32(list + i * 0xD0u), e = Obj(hc); if (!e) continue; ShipSeen& s = g_ship[g_ships]; if (!PosOf(e, s.p)) continue; s.ent = e; s.gcl = ((uint32_t(__cdecl*)(uint32_t, char))0x01038330u)(e, 0); if (s.gcl && Rd32(s.gcl) != 0x026A34E8u) s.gcl = 0; if (!SideComp(e)) continue; ++g_ships;
    }
    float pp[3]; if (pl && PosOf(pl, pp)) { float bd = 40; for (int i = 0; i < g_ships; ++i) { const float d = hypotf(g_ship[i].p[0] - pp[0], g_ship[i].p[1] - pp[1]); if (d < bd) { bd = d; g_jack = g_ship[i].ent; } } }
}
// test only, reads only: what the sea does to the Jackdaw. Waterspouts [NM+0x2A4] n u16 [NM+0x2AA], switched off [NM+0x430], big wave coming [NM+0x415] / hit [NM+0x414], storm events [NM+0x198], weather kind
void SeaWatch(uint32_t world)
{
    static DWORD at = 0, look = 0; static float h0 = -1; static uint32_t gcl = 0, ent = 0; static uint8_t w0 = 0; const DWORD now = GetTickCount(); if (WorldId(world) != kSeaWorld) { h0 = -1; gcl = 0; return; }
    if ((int)(now - look) >= 1000) { look = now; Ships(); uint32_t g2 = 0, e2 = 0; for (int i = 0; i < g_ships; ++i) if (g_ship[i].ent == g_jack) { g2 = g_ship[i].gcl; e2 = g_jack; } if (g2 && g2 != gcl) { gcl = g2; ent = e2; h0 = -1; } }
    float h = -1; if (gcl && Rd32(gcl) == 0x026A34E8u) Rd(gcl + 0xD0, &h, 4); else gcl = 0;
    const uint32_t nm = Rd32(world + 0x8F4); uint8_t wv[2] = {}; if (nm) Rd(nm + 0x414, wv, 2); const bool hit = h0 > 0 && h >= -100000 && h < h0 - 100, every = (int)(now - at) >= 3000, wave = (wv[0] | wv[1]) && !w0; w0 = wv[0] | wv[1]; const float was = h0; if (gcl) h0 = h;
    if (!nm || (!hit && !every && !wave)) return; if (every) at = now;
    uint16_t n = 0; Rd(nm + 0x2AA, &n, 2); const uint32_t arr = Rd32(nm + 0x2A4); uint8_t sw = 0; Rd(nm + 0x430, &sw, 1); char q[260] = ""; float jp[3] = {}; if (ent) PosOf(ent, jp);
    for (int i = 0; i < n && i < 6 && arr; ++i) { const uint32_t o = Obj(Rd32(arr + 4u * i)), en = o ? Rd32(o + 8) : 0; float p1[3] = { -1, -1, -1 }; if (en) PosOf(en, p1); char z[90]; _snprintf_s(z, sizeof(z), _TRUNCATE, "%s[%.0f,%.0f,%.0f]", i ? "," : "", p1[0], p1[1], hypotf(p1[0] - jp[0], p1[1] - jp[1])); strncat_s(q, z, _TRUNCATE); }
    const uint32_t pr = Obj(Rd32(0x02748600u)); int near200 = 0; float nd = 99999; for (int i = 0; i < g_ships; ++i) if (g_ship[i].ent != g_jack && ent) { const float d = hypotf(g_ship[i].p[0] - jp[0], g_ship[i].p[1] - jp[1]); if (d < nd) nd = d; if (d < 200) ++near200; }
    char f[560]; _snprintf_s(f, sizeof(f), _TRUNCATE, "\"kind\":%d,\"weather\":%d,\"storm_events\":%d,\"spouts\":%u,\"spouts_off\":%u,\"spouts_max\":%u,\"wave_hit\":%u,\"wave_coming\":%u,\"hull\":%.0f,\"was\":%.0f,\"pos\":[%.0f,%.0f,%.1f],\"ship_near_m\":%.0f,\"at\":[%s]", pr ? (int)Rd32(pr + 0x118) : -1, WeatherNow(world), (int)Rd32(nm + 0x198), n, sw, Rd32(nm + 0x2B0), wv[0], wv[1], h, was, jp[0], jp[1], jp[2], nd, q);
    Native_Emit(hit ? "sea_hit" : wave ? "sea_wave" : "sea_now", "info", f);
}
void ShowShips(const char* ev)
{
    Ships(); for (int i = 0; i < g_ships; ++i) {
        const ShipSeen& s = g_ship[i]; float hull = -1, mx = -1; if (s.gcl) { Rd(s.gcl + 0xD0, &hull, 4); Rd(s.gcl + 0xB4, &mx, 4); } const uint32_t side = Obj(SideCell(s.ent)), t = s.gcl ? Rd32(s.gcl + 0x544) : 0; uint32_t to = t; if (t && Rd32(t + 0x60) == 0) to = 0;
        char al[70] = "", en[70] = ""; for (int k = 0; k < g_ships && k < 8; ++k) if (k != i) { char q[12]; _snprintf_s(q, sizeof(q), _TRUNCATE, "%d ", k); if (((int(__cdecl*)(uint32_t, uint32_t))0x011BBFE0u)(s.ent, g_ship[k].ent)) strcat_s(al, q); if (((int(__cdecl*)(uint32_t, uint32_t))0x011BBEF0u)(s.ent, g_ship[k].ent)) strcat_s(en, q); }
        uint32_t id[2] = { 0, 0 }; if (side) { const uint32_t sc = SideCell(s.ent); Rd(sc + 0xC, id, 8); } int tn = -1; for (int k = 0; k < g_ships; ++k) if (g_ship[k].ent == to || g_ship[k].gcl == to || Obj(to) == g_ship[k].ent) if (to) tn = k;
        char f[420]; _snprintf_s(f, sizeof(f), _TRUNCATE, "\"i\":%d,\"ent\":\"%08X\",\"jackdaw\":%d,\"helm\":%u,\"pos\":[%.0f,%.0f,%.1f],\"hull\":%.0f,\"max\":%.0f,\"side\":\"%08X\",\"side_id\":\"%X%08X\",\"allied\":\"%s\",\"enemy\":\"%s\",\"target\":\"%08X\",\"target_i\":%d", i, s.ent, s.ent == g_jack, s.gcl ? Rd32(s.gcl + 0x398) & 0xFF : 9u, s.p[0], s.p[1], s.p[2], hull, mx, side, id[1], id[0], al, en, t, tn); Out(ev, true, f);
    }
}
void ShowEnts(uint32_t world, uint32_t player, float r)   // what stands around the player: address, id, components
{
    float pp[3]; if (!PosOf(player, pp)) return; const uint32_t arr = Rd32(world + 0x80), cnt = Rd32(world + 0x84); int out = 0, all = 0;
    for (uint32_t i = 0; arr && i < cnt && i < 200000 && out < 250; ++i) {
        const uint32_t rec = Rd32(arr + 4 * i), e = Obj(rec); float p[3]; if (!e || !PosOf(e, p)) continue; const float d = sqrtf((p[0] - pp[0]) * (p[0] - pp[0]) + (p[1] - pp[1]) * (p[1] - pp[1]) + (p[2] - pp[2]) * (p[2] - pp[2])); if (d > r) continue; ++all;
        uint32_t id[2] = { 0, 0 }; Rd(rec + 0xC, id, 8); const uint32_t ca = Rd32(e + 0x60); uint16_t cn = 0; Rd(e + 0x66, &cn, 2); char c[260] = ""; for (int k = 0; k < cn && k < 9 && ca; ++k) { const char* n = ClassName(Rd32(ca + 4 * k)); if (strlen(c) + strlen(n) < 240) { if (k) strcat_s(c, ","); strcat_s(c, n); } }
        char f[480]; _snprintf_s(f, sizeof(f), _TRUNCATE, "\"ent\":\"%08X\",\"id\":\"%X%08X\",\"d\":%.1f,\"pos\":[%.2f,%.2f,%.2f],\"comps\":\"%s\"", e, id[1], id[0], d, p[0], p[1], p[2], c); Out("fx_ent", true, f); ++out;
    }
    char f[80]; _snprintf_s(f, sizeof(f), _TRUNCATE, "\"near\":%d,\"listed\":%d,\"all\":%u", all, out, cnt); Out("fx_ents", true, f);
}
uint32_t FindById(uint32_t world, uint64_t want) { const uint32_t arr = Rd32(world + 0x80), cnt = Rd32(world + 0x84); for (uint32_t i = 0; arr && i < cnt && i < 200000; ++i) { const uint32_t rec = Rd32(arr + 4 * i); uint32_t id[2]; const uint32_t e = Obj(rec); if (e && Rd(rec + 0xC, id, 8) && (((uint64_t)id[1] << 32) | id[0]) == want) return e; } return 0; }
void Run(uint32_t world, uint32_t player, const char* t)
{
    int times = 1;
    char f[300]; unsigned a = 0; int k = 0, n = 0; float x = 0, y = 0, z = 0, q = 0; unsigned long long id = 0; char w[120] = ""; float pp[3] = {}; PosOf(player, pp);
    if (!strcmp(t, "fx_ships")) ShowShips("fx_ship");
    else if (sscanf_s(t, "fx_watch %d", &k) == 1) { g_watchEnd = GetTickCount() + k * 1000; g_watchAt = 0; }
    else if (sscanf_s(t, "fx_ents %f", &x) == 1) ShowEnts(world, player, x);
    else if (sscanf_s(t, "fx_ally %d", &k) == 1) { Ships(); const uint32_t c = g_jack ? SideCell(g_jack) : 0; const bool ok = c && k >= 0 && k < g_ships && g_ship[k].ent != g_jack && SetSide(g_ship[k].ent, c); _snprintf_s(f, sizeof(f), _TRUNCATE, "\"i\":%d,\"side\":\"%08X\"", k, Obj(c)); Out("fx_ally", ok, f); ShowShips("fx_ship"); }
    else if (sscanf_s(t, "fx_play %x %d %f %f %f", &a, &k, &x, &y, &z) == 5) { Ships(); if (k < 0) k = 0; const uint32_t src = g_ships ? (k < g_ships ? g_ship[k].ent : g_ship[0].ent) : 0, fx = FxOfShip(src, a); const bool on = x == 0 && y == 0; const float p[3] = { x, y, z }; const uint32_t c = PlayFx(world, fx, on ? src : 0, on ? nullptr : p); if (c && g_fxN < 24) g_fx[g_fxN++].fx = c; _snprintf_s(f, sizeof(f), _TRUNCATE, "\"kind\":\"%X\",\"fx\":\"%08X\",\"class\":\"%s\",\"running\":\"%08X\",\"on_ship\":%d", a, fx, fx ? ClassName(fx) : "", c, on); Out("fx_play", c != 0, f); }
    else if (sscanf_s(t, "fx_sky %d", &k) == 1) { Fx_Sky(k); _snprintf_s(f, sizeof(f), _TRUNCATE, "\"sky\":%d", k); Out("fx_sky", true, f); }
    else if (!strcmp(t, "fx_stop")) { n = g_fxN; for (int i = 0; i < g_fxN; ++i) StopFx(world, &g_fx[i].fx); g_fxN = 0; _snprintf_s(f, sizeof(f), _TRUNCATE, "\"n\":%d", n); Out("fx_stop", true, f); }
    else if (sscanf_s(t, "fx_copy %llx %f %f %f %f", &id, &x, &y, &z, &q) == 5) { const uint32_t src = FindById(world, id); const float p[3] = { x, y, z }; const uint32_t e = CopyObject(world, src, p, q); if (e && g_madeN < 40) g_made[g_madeN++] = e; _snprintf_s(f, sizeof(f), _TRUNCATE, "\"id\":\"%llX\",\"source\":\"%08X\",\"copy\":\"%08X\"", id, src, e); Out("fx_copy", e != 0, f); }
    else if (!strcmp(t, "fx_made")) { for (int i = 0; i < g_madeN; ++i) { float p[3] = {}; PosOf(g_made[i], p); int in = 0; Rd(g_made[i] + 0xD0, &in, 4); _snprintf_s(f, sizeof(f), _TRUNCATE, "\"i\":%d,\"ent\":\"%08X\",\"in_world\":%d,\"pos\":[%.2f,%.2f,%.2f],\"class\":\"%s\"", i, g_made[i], in, p[0], p[1], p[2], ClassName(g_made[i])); Out("fx_made", in > 0, f); } }
    else if (!strcmp(t, "fx_remove")) { n = g_madeN; for (int i = 0; i < g_madeN; ++i) RemoveObject(g_made[i]); g_madeN = 0; _snprintf_s(f, sizeof(f), _TRUNCATE, "\"n\":%d", n); Out("fx_remove", true, f); }
    else if (sscanf_s(t, "fx_mark %llx %x", &id, &a) == 2) { uint32_t e = 0; if (id < 64) { Ships(); if ((int)id < g_ships) e = g_ship[id].ent; } else e = FindById(world, id); const bool ok = e && g_markN < 8 && AddMark(&g_mark[g_markN], e, a); if (ok) ++g_markN; _snprintf_s(f, sizeof(f), _TRUNCATE, "\"ent\":\"%08X\",\"type\":%u", e, a); Out("fx_mark", ok, f); }
    else if (!strcmp(t, "fx_unmark")) { for (int i = 0; i < g_markN; ++i) RemoveMark(&g_mark[i]); g_markN = 0; Out("fx_unmark", true, "\"n\":0"); }
    else if (sscanf_s(t, "fx_prompt %llx %d %119[^\n]", &id, &k, w, (unsigned)sizeof(w)) == 3) { const uint32_t e = FindById(world, id); MultiByteToWideChar(CP_UTF8, 0, w, -1, g_text, 120); if (e) Prompt(e, g_text, k, 8.0f); _snprintf_s(f, sizeof(f), _TRUNCATE, "\"ent\":\"%08X\",\"type\":%d", e, k); Out("fx_prompt", e != 0, f); }
    else if (sscanf_s(t, "fx_time %f", &x) == 1) { const float was = TimeOfDay(world); const bool ok = SetTime(world, x); _snprintf_s(f, sizeof(f), _TRUNCATE, "\"was\":%.2f,\"now\":%.2f", was, TimeOfDay(world)); Out("fx_time", ok, f); }
    else if (sscanf_s(t, "fx_spout %x", &a) == 1) {   // test only: what the game's own ActionWaterSpout does (0x0197F9D0 -> 0x013C9C90(place, 1)): asks this place to start
        const uint32_t nm = Rd32(world + 0x8F4); uint8_t r0 = 9, r1 = 9, sw = 9; const bool ok = nm && Rd32(a) == 0x026BBD38u && Rd(a + 206, &r0, 1); if (ok) ((void(__thiscall*)(void*, char))0x013C9C90u)((void*)(uintptr_t)a, 1); Rd(a + 206, &r1, 1); if (nm) Rd(nm + 0x430, &sw, 1);
        _snprintf_s(f, sizeof(f), _TRUNCATE, "\"place\":\"%08X\",\"kind\":%d,\"spouts_off\":%u,\"was\":%u,\"runs\":%u", a, WeatherKind(), sw, r0, r1); Out("fx_spout", ok, f); }
    else if (sscanf_s(t, "fx_towerhit %d %f %d", &k, &x, &times) >= 2 || sscanf_s(t, "fx_towergo %d", &k) == 1) {   // test only: ship k gives the nearest standing tower a hit through the game's own damage step / sails there and fights it
        Ships(); uint32_t tw = 0, te = 0; if (times < 1 || times > 40) times = 1; float best = 1e9f; const uint32_t arr = Rd32(world + 0x80), cnt = Rd32(world + 0x84); const bool go = t[8] == 'g';
        for (uint32_t j = 0; arr && j < cnt && j < 200000; ++j) { const uint32_t e = Obj(Rd32(arr + 4 * j)); uint16_t nc = 0; const uint32_t ca = e ? Rd32(e + 0x60) : 0; if (!ca || !Rd(e + 0x66, &nc, 2) || nc > 64) continue;
            for (int c = 0; c < nc; ++c) { const uint32_t m = Rd32(ca + 4 * c); if (!m || Rd32(m) != 0x02722048u) continue; uint16_t tn = 0; Rd(m + 0x32, &tn, 2); const uint32_t ta = Rd32(m + 0x2C);
                for (int s = 0; s < tn && s < 40; ++s) { const uint32_t v = Rd32(ta + 4 * s), ve = v ? Rd32(v + 0x174) : 0; float hp = 0, p[3]; if (!ve || !Rd(v + 0x16C, &hp, 4) || !(hp > 0.5f) || !PosOf(ve, p)) continue; const float d = hypotf(p[0] - pp[0], p[1] - pp[1]); if (d < best) { best = d; tw = v; te = ve; } } } }
        bool ok = tw && k >= 0 && k < g_ships && Obj(Rd32(te + 0xC8)) == te; float h0 = 0, h1 = 0; if (tw) Rd(tw + 0x16C, &h0, 4);
        if (ok && go) ok = Fx_Attack(g_ship[k].ent, te);
        else if (ok) { __declspec(align(16)) uint8_t ms[0xC0] = {}; uint32_t self[4] = { 0, 0, 0, tw }; static uint32_t shot = 0x7A000000u; *(uint32_t*)(ms + 0x34) = Rd32(g_ship[k].ent + 0xC8); *(uint32_t*)(ms + 0x38) = Rd32(te + 0xC8); *(uint32_t*)(ms + 0x40) = 3; *(uint32_t*)(ms + 0x44) = ++shot; *(float*)(ms + 0x4C) = x; *(uint32_t*)(ms + 0x54) = 1; void* pm = ms;
            __try { for (int z = 0; z < times; ++z) { *(uint32_t*)(ms + 0x44) = ++shot; ((int(__cdecl*)(void*, void**))0x017FAE60u)(self, &pm); } } __except (EXCEPTION_EXECUTE_HANDLER) { ok = false; } }
        if (tw) Rd(tw + 0x16C, &h1, 4); _snprintf_s(f, sizeof(f), _TRUNCATE, "\"i\":%d,\"jackdaw\":%d,\"tower_m\":%.0f,\"was\":%.0f,\"is\":%.0f", k, ok && g_ship[k].ent == g_jack, best, h0, h1); Out(go ? "fx_towergo" : "fx_towerhit", ok, f);
    }
    else if (!strcmp(t, "fx_forts") || !strcmp(t, "fx_fort_break")) {   // test only: the nearest fort within 1500 m; break = the game's own order to a mission's end, all towers down (0x01B94670)
        for (int i = 0; i < kForts; ++i) { const float d = hypotf(pp[0] - kPlace[i].xy[0], pp[1] - kPlace[i].xy[1]); if (d > 1500) continue; const uint32_t arr = Rd32(world + 0x80), cnt = Rd32(world + 0x84); int n1 = 0;
            for (uint32_t j = 0; arr && j < cnt && j < 200000; ++j) { const uint32_t e = Obj(Rd32(arr + 4 * j)); float q[3]; if (!e || !PosOf(e, q) || fabsf(q[0] - kPlace[i].xy[0]) > 700 || fabsf(q[1] - kPlace[i].xy[1]) > 700) continue; uint16_t nc = 0; const uint32_t ca = Rd32(e + 0x60); if (!Rd(e + 0x66, &nc, 2) || nc > 64) continue;
                for (int c = 0; c < nc; ++c) { const uint32_t m = Rd32(ca + 4 * c); if (!m || Rd32(m) != 0x02722048u) continue; ++n1; if (t[7] == '_') ((int(__thiscall*)(uint32_t))0x01B94670u)(m); uint16_t tn = 0, sn = 0; Rd(m + 0x32, &tn, 2); Rd(m + 0x6A, &sn, 2); float hp = 0, dm = 0; int up = 0, rest = 0; Rd(m + 0x40, &dm, 4); const uint32_t ta = Rd32(m + 0x2C);
                    for (int s = 0; s < tn && s < 40; ++s) { const uint32_t tw = Rd32(ta + 4 * s); float v = 0; if (tw && Rd(tw + 0x16C, &v, 4) && v > 0.5f) { ++up; hp += v; rest += Rd32(tw + 0x3B0) == 1; } }
                    _snprintf_s(f, sizeof(f), _TRUNCATE, "\"mgr\":\"%08X\",\"naval\":%d,\"land\":%d,\"place\":\"%s\",\"dist_m\":%.0f,\"type\":%u,\"sides\":%u,\"spares\":%u,\"towers\":%u,\"up\":%d,\"rest\":%d,\"hull\":%.0f,\"hits\":%u,\"damage\":%.0f", m, Forts_Mission(kNavalM[i]), Forts_Mission(kLandM[i]), kPlace[i].name, d, Rd32(m + 0x60), sn, ((uint8_t(__thiscall*)(uint32_t))0x01B84CC0u)(m), tn, up, rest, hp, Rd32(m + 0x3C), dm); Out("fx_forts", true, f); } }
            if (!n1) { _snprintf_s(f, sizeof(f), _TRUNCATE, "\"naval\":%d,\"land\":%d,\"place\":\"%s\",\"dist_m\":%.0f,\"towers\":0,\"why\":\"not loaded\"", Forts_Mission(kNavalM[i]), Forts_Mission(kLandM[i]), kPlace[i].name, d); Out("fx_forts", true, f); } }
    }
    else if (!strcmp(t, "fx_cam")) { _snprintf_s(f, sizeof(f), _TRUNCATE, "\"cam\":[%.1f,%.1f,%.1f],\"look\":[%.4f,%.4f,%.4f]", g_testCam[0], g_testCam[1], g_testCam[2], g_testCam[3], g_testCam[4], g_testCam[5]); Out("fx_cam", true, f); }   // test only
    else if (sscanf_s(t, "fx_weather %d", &k) == 1) { const bool ok = SetWeather(world, k, true); _snprintf_s(f, sizeof(f), _TRUNCATE, "\"asked\":%d", k); Out("fx_weather", ok, f); }
    else if (sscanf_s(t, "fx_travel %llx %d", &id, &k) == 2) {   // test only: the game's own fast travel (FastTravelEntry::Travel 0x01A91BC0; co-op SDK engine/travel, seen live there). k < 0 lists
        const uint32_t m = Rd32(0x04E376F4u), arr = m ? Rd32(m + 8) : 0; uint16_t c = 0; if (m) Rd(m + 0xE, &c, 2); uint32_t go = 0; int hit = 0;
        for (int i = 0; i < c && i < 200 && arr; ++i) { const uint32_t e = Obj(Rd32(arr + 4u * i)); if (!e || Rd32(e) != 0x02719DA8u) continue; const uint32_t wh = Rd32(e + 0xC), rh = Rd32(e + 0x10), np = Rd32(e + 8), ph = Rd32(e + 0x14); uint64_t wi = 0, ri = 0; if (!np || !wh || wh == kNoCell || !ph || ph == kNoCell) continue; Rd(wh + 0xC, &wi, 8); Rd(rh + 0xC, &ri, 8); uint8_t lk = 0; Rd(e + 0x1C, &lk, 1); char nm[40] = ""; for (int j = 0; j < 39; ++j) { uint16_t q2 = 0; if (!Rd(np + 2u * j, &q2, 2) || !q2) break; nm[j] = q2 < 128 ? (char)q2 : '?'; }
            if (id && wi != id) continue; if (k < 0) { _snprintf_s(f, sizeof(f), _TRUNCATE, "\"i\":%d,\"name\":\"%s\",\"world\":\"%llX\",\"ref\":\"%llX\",\"locked\":%d", i, nm, (unsigned long long)wi, (unsigned long long)ri, lk); Out("fx_travel_at", true, f); } if (hit++ == k && !lk) go = e; }
        if (k >= 0 && go) ((int(__thiscall*)(uint32_t, uint32_t))0x01A91BC0u)(go, 0); _snprintf_s(f, sizeof(f), _TRUNCATE, "\"entries\":%u,\"hit\":%d,\"went\":%d", c, hit, k >= 0 && go ? 1 : 0); Out("fx_travel", true, f);
    }
    else if (sscanf_s(t, "fx_markmade %d %x", &k, &a) == 2) { const bool ok = k >= 0 && k < g_madeN && g_markN < 8 && AddMark(&g_mark[g_markN], g_made[k], a); if (ok) ++g_markN; Out("fx_mark", ok, "\"made\":1"); }
    else if (!strcmp(t, "fx_place")) {
        const uint32_t s = Season(world), m = Ambiance(world); uint16_t np = 0; if (s) Rd(s + 0x42, &np, 2); uint8_t bz = 0, sr = 0; if (m) { Rd(m + 0xFC, &bz, 1); Rd(m + 0xB1, &sr, 1); } char ly[60] = "";
        static const uint64_t kLayer[8] = { 0x84B854375ull, 0x84B854384ull, 0x84B854380ull, 0x84B854383ull, 0x84B85437Aull, 0x84B85437Full, 0x84B854385ull, 0x84B85437Dull }; const uint32_t mg = Rd32(0x02AC1E08u);   // read only
        for (int i = 0; i < 8; ++i) { const uint32_t c = ((uint32_t(__thiscall*)(void*, uint64_t, int))0x00A0BDE0u)((void*)(uintptr_t)0x04DD5FA0u, kLayer[i], 0), o = Obj(c); uint16_t ix = 0; uint8_t v = 9; const uint32_t st = mg ? Rd32(mg + 24) : 0; if (o && st && Rd(o + 0xE, &ix, 2)) Rd(st + ix, &v, 1); char q2[8]; _snprintf_s(q2, sizeof(q2), _TRUNCATE, "%s%d", i ? "," : "", o ? v : -1); strcat_s(ly, q2); }
        _snprintf_s(f, sizeof(f), _TRUNCATE, "\"world\":\"%llX\",\"pos\":[%.1f,%.1f,%.1f],\"time\":%.2f,\"weathers\":%u,\"weather\":%d,\"goal\":%d,\"busy\":%u,\"stop_random\":%u,\"layers\":[%s]", WorldId(world), pp[0], pp[1], pp[2], TimeOfDay(world), np, s ? (int8_t)Rd32(s + 0x4C) : -9, s ? (int8_t)Rd32(s + 0x50) : -9, bz, sr, ly); Out("fx_place", true, f);
    } else { _snprintf_s(f, sizeof(f), _TRUNCATE, "\"why\":\"unknown\""); Out("fx_unknown", false, f); }
}
#endif
}  // namespace

// ---- N29p: a fort the war gives to the player, still hostile in the game, does not fire at them (OwnForts=1) ------------------------------
// facts/F-fort-side.md. The game's own setter for what a fort's towers watch for (0x01B9B3E0; type 0 the player's ship, 1 nobody, 2 the sides in a list) on the
// loaded fort. No hook, nothing in the save; the game's own order comes back by itself when the fort unloads (0x01B9B230 copies +0x48.. to +0x60..), and here
// at once when the place is lost or the Jackdaw hits it. Who hit it is the game's own count: its damage step for a tower (0x017FA3D0) adds to +0x3C (hits) and +0x40
// (damage) only when the attacker is the ship with the byte +0x398 = the player's (0x011DDED0, set in 0x011E98D0). Hits of other ships change nothing. An order that the game itself gives meanwhile is left alone.
void Fx_OwnForts(uint32_t mask) { InterlockedExchange(&g_ownMask, (LONG)mask); }
namespace {
struct OwnFort { int st; uint32_t mgr, ent; int looks, gone, calls; float hull; int towers; uint32_t hits; float dmg; int others; int mine; bool seen; uint8_t in; float hp; uint64_t at[2], due[2]; } g_of[kForts] = {};   // st 0 as the game has it, 1 quiet, 2 left alone until it unloads
const uint32_t kFortMgr = 0x02722048u;
bool FortOrder(uint32_t m, uint32_t type, uint32_t src)   // src = where a list of sides lies ({ pointer, u16 room, u16 count }), 0 = none
{
    __try {
        struct { uint32_t ptr, n; } l = { 0, 0 }; if (src) ((int(__thiscall*)(void*, uint32_t, uint32_t))0x017ED2F0u)(&l, src, Rd32(0x04DD5EE0u));
        ((int(__thiscall*)(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t))0x01B9B3E0u)(m, type, l.ptr, l.n, 1u); return Rd32(m + 0x60) == type;
    } __except (Own_Fault(GetExceptionInformation(), "fort order")) { return false; }
}
bool FortAsMade(uint32_t m)   // the order in use is the fort's own from its data
{
    uint16_t a = 0, b = 0; if (Rd32(m + 0x60) != Rd32(m + 0x48) || !Rd(m + 0x6A, &a, 2) || !Rd(m + 0x52, &b, 2) || a != b || a > 16) return false;
    const uint32_t p = Rd32(m + 0x64), q = Rd32(m + 0x4C); for (int i = 0; i < a; ++i) if (Rd32(p + 4 * i) != Rd32(q + 4 * i)) return false; return true;
}
int FortTowers(uint32_t m, float* hull, int* off)   // standing towers, their hull together, how many of them don't rest
{
    uint16_t n = 0; const uint32_t a = Rd32(m + 0x2C); *hull = 0; *off = 0; int up = 0; if (!a || !Rd(m + 0x32, &n, 2) || n > 40) return 0;
    for (int i = 0; i < n; ++i) { const uint32_t t = Rd32(a + 4 * i); float h = 0; if (!t || !Rd(t + 0x16C, &h, 4) || !(h > 0.5f)) continue; ++up; *hull += h; if (Rd32(t + 0x18C) != 1) ++*off; }
    return up;
}
uint32_t FortNear(uint32_t world, float x, float y, uint32_t* ent)   // the loaded fort at this place
{
    const uint32_t arr = Rd32(world + 0x80), cnt = Rd32(world + 0x84); if (!arr) return 0;
    for (uint32_t i = 0; i < cnt && i < 200000; ++i) {
        const uint32_t e = Obj(Rd32(arr + 4 * i)); float p[3]; if (!e || !PosOf(e, p) || fabsf(p[0] - x) > 700 || fabsf(p[1] - y) > 700) continue;
        uint16_t n = 0; const uint32_t a = Rd32(e + 0x60); if (!Rd(e + 0x66, &n, 2) || n > 64) continue; for (int k = 0; k < n; ++k) { const uint32_t c = Rd32(a + 4 * k); if (c && Rd32(c) == kFortMgr) { *ent = e; return c; } }
    }
    return 0;
}
void FortSay(int i, const char* now, const char* why, uint32_t m, bool ok, int by = 0)
{
    char f[300]; float dmg = 0; Rd(m + 0x40, &dmg, 4); const uint8_t sp = m ? ((uint8_t(__thiscall*)(uint32_t))0x01B84CC0u)(m) : 0;
    _snprintf_s(f, sizeof(f), _TRUNCATE, "\"place\":\"%s\",\"now\":\"%s\",\"why\":\"%s\",\"spares\":%u,\"towers\":%d,\"hull\":%.0f,\"hits\":%u,\"damage\":%.0f,\"by\":%d", kPlace[i].name, now, why, sp, g_of[i].towers, g_of[i].hull, Rd32(m + 0x3C), dmg, by); Native_Emit("own_fort", ok ? "pass" : "fail", f);
}
// Did the Jackdaw hit it since the last look (four a second)? 1 the game's count went up, 2 its damage, 4 one of the two was emptied before its time, which the game does
// when it passes a limit (0x01B84F00 hits, 0x01B84F90 damage; both also when the player comes into the fort's reach, +0x81, so that is left out).
int FortHit(uint32_t m, OwnFort& o)
{
    uint32_t hits = Rd32(m + 0x3C); float dmg = 0, hp = 0; int off = 0; uint8_t in = 0, on[2] = {}; uint64_t at[2] = {}, due[2] = {}; Rd(m + 0x40, &dmg, 4); Rd(m + 0x81, &in, 1); FortTowers(m, &hp, &off);
    for (int k = 0; k < 2; ++k) { Rd(m + 0x90 + 0x20 * k, &at[k], 8); Rd(m + 0x98 + 0x20 * k, &due[k], 8); Rd(m + 0xA8 + 0x20 * k, &on[k], 1); }
    int how = 0; if (o.seen) { if (hits > o.hits) how |= 1; if (dmg > o.dmg + 0.5f) how |= 2; for (int k = 0; k < 2; ++k) if (o.in && in && on[k] && o.due[k] && at[k] != o.at[k] && at[k] < o.due[k] && hp < o.hp - 0.5f) how |= 4; }
    o.seen = true; o.hits = hits; o.dmg = dmg; o.in = in; o.hp = hp; for (int k = 0; k < 2; ++k) { o.at[k] = at[k]; o.due[k] = on[k] ? due[k] : 0; } return how;
}
void OwnFortsTick(uint32_t world, const float p[3])   // game tick, four times a second for the hits, once a second for the rest
{
    static uint32_t w0 = 0; if (world != w0) { w0 = world; memset(g_of, 0, sizeof(g_of)); }
    for (OwnFort& o : g_of) if (o.mgr && Rd32(o.mgr) == kFortMgr && Rd32(o.mgr + 8) == o.ent) o.mine |= FortHit(o.mgr, o);
    static DWORD at = 0; const DWORD now = GetTickCount(); if (now - at < 1000) return; at = now;
    if (WorldId(world) != kSeaWorld) return; const uint32_t mask = (uint32_t)InterlockedCompareExchange(&g_ownMask, 0, 0);
    for (int i = 0; i < kForts; ++i) {
        OwnFort& o = g_of[i]; const bool want = i != kNotThisFort && (mask >> i & 1); if (!want && !o.st) { o.looks = 0; continue; }
        if (hypotf(p[0] - kPlace[i].xy[0], p[1] - kPlace[i].xy[1]) > 3000.0f) { memset(&o, 0, sizeof(o)); continue; }
        // N29q: the fort found before while it is still that fort; the walk over all objects of the world only for a new one
        uint32_t e = o.ent, m = o.mgr; if (!m || !e || Rd32(m) != kFortMgr || Rd32(m + 8) != e || Obj(Rd32(e + 0xC8)) != e) m = FortNear(world, (float)kPlace[i].xy[0], (float)kPlace[i].xy[1], &e);
        if (!m) { if (++o.gone >= 3) memset(&o, 0, sizeof(o)); continue; }
        o.gone = 0; if (m != o.mgr || e != o.ent) { memset(&o, 0, sizeof(o)); o.mgr = m; o.ent = e; }
        float h; int off; const int up = FortTowers(m, &h, &off); if (!o.seen) FortHit(m, o);
        const int mine = o.mine; const bool hurt = up < o.towers || h < o.hull - 0.5f; o.mine = 0;   // mine = the Jackdaw hit it since the last look
        if (!o.st) {   // twice the same towers in a row: they have all come. What the Jackdaw did to it before it was theirs does not count
            const bool same = up > 0 && up == o.towers && fabsf(h - o.hull) < 0.5f; o.towers = up; o.hull = h; o.looks = same ? o.looks + 1 : 0; if (!want || o.looks < 2) continue;
            if (((uint8_t(__thiscall*)(uint32_t))0x01B84CC0u)(m)) continue; if (!FortAsMade(m)) { o.st = 2; FortSay(i, "as the game wants", "an order of the game", m, true); continue; }
            const bool ok = FortOrder(m, 1, 0); o.st = ok ? 1 : 2; o.calls = 1; FortSay(i, ok ? "quiet" : "hostile", "yours", m, ok); continue;
        }
        if (o.st == 2) { if (!want) memset(&o, 0, sizeof(o)); continue; }
        const bool ours = Rd32(m + 0x60) == 1; o.towers = up; o.hull = h;
        if (!ours) {   // not our order any more: the game's own goes first; the same as its data = it has loaded again under the same address
            if (FortAsMade(m) && !mine && want && o.calls < 3) { const int c = o.calls; const bool ok = FortOrder(m, 1, 0); o.calls = c + 1; FortSay(i, "quiet", "again", m, ok); if (!ok) o.st = 2; } else { o.st = 2; FortSay(i, "as the game wants", "an order of the game", m, true); } continue; }
        if (mine || !want) { const bool ok = FortOrder(m, Rd32(m + 0x48), m + 0x4C); o.st = mine ? 2 : 0; o.looks = 0; FortSay(i, "hostile", mine ? "you hit it" : "not yours", m, ok, mine); continue; }
        if (hurt && !o.others++) FortSay(i, "quiet", "another ship hit it", m, true);
        if (off && o.calls < 3) { ++o.calls; const bool ok = FortOrder(m, 1, 0); FortSay(i, "quiet", "a tower came later", m, ok); }
    }
}
}  // namespace

DWORD g_hereAt = 0; uint64_t g_hereW = 0; float g_hereP[3] = {}; SRWLOCK g_hereL = SRWLOCK_INIT;
bool Fx_Here(uint64_t* w, float* p) { AcquireSRWLockShared(&g_hereL); *w = g_hereW; memcpy(p, g_hereP, 12); const DWORD at = g_hereAt; ReleaseSRWLockShared(&g_hereL); return at && (int)(GetTickCount() - at) < 1000; }
static void Look(uint32_t world, uint32_t player) { if (GetTickCount() - g_hereAt < 250) return; float p[3] = {}; PosOf(player, p); const uint64_t w = WorldId(world); AcquireSRWLockExclusive(&g_hereL); g_hereW = w; memcpy(g_hereP, p, 12); g_hereAt = GetTickCount(); ReleaseSRWLockExclusive(&g_hereL); if (w == kHideoutWorld) __try { HideoutTick(world, p); } __except (Own_Fault(GetExceptionInformation(), "hideout")) { g_hideOn = 0; } __try { WorldThingsTick(world, w, p); } __except (Own_Fault(GetExceptionInformation(), "world objects")) { g_wMask = 0; g_wThings = 0; } __try { OwnFortsTick(world, p); } __except (Own_Fault(GetExceptionInformation(), "own forts")) { InterlockedExchange(&g_ownMask, 0); } }
#ifdef ALC_TESTBUILD
bool Fx_Test(const char* t)   // worker: taken over by the next game tick
{
    if (strncmp(t, "fx_", 3)) return false; for (int i = 0; i < 100 && g_have; ++i) Sleep(20); strncpy_s(g_cmd, t, _TRUNCATE); InterlockedExchange(&g_have, 1); return true;
}
bool Fx_Want() { return GetTickCount() - g_hereAt >= 250 || SkyMoves() || g_have != 0 || (g_watchEnd && GetTickCount() < g_watchEnd && GetTickCount() - g_watchAt >= 3000); }
void Fx_GameTick(uint32_t player)
{
    const uint32_t world = Rd32(player + 0x5C); if (!world) return; if (world != g_world) { g_world = world; g_fxN = g_madeN = g_markN = 0; }   // what was made went with its world
    Look(world, player); SeaWatch(world);
    if (SkyMoves()) SkyTick(world);
    if (g_watchEnd && GetTickCount() < g_watchEnd && GetTickCount() - g_watchAt >= 3000) { g_watchAt = GetTickCount(); ShowShips("fx_seen"); }
    if (g_have) { char t[300]; strcpy_s(t, g_cmd); InterlockedExchange(&g_have, 0); Run(world, player, t); }
}
#else
bool Fx_Want() { return GetTickCount() - g_hereAt >= 250 || SkyMoves(); }
void Fx_GameTick(uint32_t player) { const uint32_t world = Rd32(player + 0x5C); if (!world) return; Look(world, player); if (SkyMoves()) SkyTick(world); }
#endif
void Fx_Sky(int sky) { InterlockedExchange(&g_sky, sky); }
void Fx_Enable(bool on) { g_fxOn = on; }
void Fx_World(uint32_t mask, int lit, bool things) { InterlockedExchange(&g_wLit, lit); InterlockedExchange(&g_wThings, things ? 1 : 0); InterlockedExchange(&g_wMask, (LONG)mask); }
void Fx_Hideout(bool on, int lit, int props) { InterlockedExchange(&g_hideLit, lit); InterlockedExchange(&g_hideProps, props); InterlockedExchange(&g_hideOn, on ? 1 : 0); }
