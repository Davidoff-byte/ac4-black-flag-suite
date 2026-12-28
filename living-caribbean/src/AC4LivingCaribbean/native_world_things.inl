// N30 - prompts on the objects of world_spots.h, and the papers, books and candles on the tables of Great Inagua. Part of native_fx.cpp, game tick.
// Copies are made again each time the island is loaded: nothing is written to the save, and without the mod they are not there.
// Height of a table top: the ray the map editor casts for its cursor (ac4mapcreator.cpp CastRay, proven there on layer 11), straight down on the game thread. No hook.
bool TableTop(float x, float y, float foot, float* top)
{
    static const struct { uint32_t at; uint8_t b[12]; } kRay[] = {
        { 0x0054D4D0u, { 0xA1, 0x30, 0x16, 0xAC, 0x02, 0x85, 0xC0, 0x74, 0x04, 0x8B, 0x40, 0x50 } },
        { 0x004C6380u, { 0x53, 0x56, 0x8B, 0xF1, 0xE8, 0xB7, 0xD1, 0x16, 0x00, 0x8B, 0x46, 0x0C } },
        { 0x00620E40u, { 0x55, 0x8B, 0xEC, 0x8B, 0x45, 0x08, 0x56, 0x8D, 0x71, 0x70, 0x50, 0x8B } },
        { 0x00630600u, { 0x53, 0x8B, 0xDC, 0x83, 0xEC, 0x08, 0x83, 0xE4, 0xF0, 0x83, 0xC4, 0x04 } },
        { 0x004212A0u, { 0x56, 0x8B, 0xF1, 0x8D, 0x4E, 0x70, 0xE8, 0x55, 0x4E, 0x00, 0x01, 0x8B } },
    };
    for (const auto& k : kRay) if (memcmp((const void*)(uintptr_t)k.at, k.b, 12)) return false;
    struct alignas(16) V4 { float x, y, z, w; }; alignas(16) uint8_t ray[0x100] = {}; const V4 a = { x, y, foot + 1.9f, 0 }, b = { x, y, foot - 0.3f, 0 };
    void* w = ((void*(__cdecl*)())0x0054D4D0u)(); if (!w) return false;
    ((void(__thiscall*)(void*))0x004C6380u)(ray); ((int(__thiscall*)(void*, int, int))0x00620E40u)(ray, 11, 0);
    const bool hit = ((bool(__thiscall*)(void*, void*, const V4*, const V4*, bool, bool))0x00630600u)(ray, w, &a, &b, false, false);
    float z = 0; if (hit && *(uint16_t*)(ray + 0x0E)) z = (*(const float* const*)(ray + 8))[2];
    ((void(__thiscall*)(void*))0x004212A0u)(ray); const float h = z - foot; const bool ok = h > 0.6f && h < 1.3f;   // the floor or a beam is no table top
    char f[110]; _snprintf_s(f, sizeof(f), _TRUNCATE, "\"x\":%.2f,\"y\":%.2f,\"hit\":%d,\"above_foot\":%.3f,\"used\":%d", x, y, hit, hit ? h : 0.0f, ok); Native_Emit("world_table_top", ok ? "pass" : "info", f); if (ok) *top = z; return ok;
}
volatile LONG g_wMask = 0, g_wLit = -1, g_wThings = 0;   // set by the worker
void WorldThingsTick(uint32_t world, uint64_t id, const float p[3])
{
    static uint32_t of = 0, ent[kWorldSpots] = {}; static uint8_t is[kWorldSpots] = {}; static int tries[kWorldSpots] = {}, thing[kThings] = {}; static DWORD at = 0, look = 0, wait = 0; const DWORD now = GetTickCount();
    if (world != of) { of = world; memset(ent, 0, sizeof(ent)); memset(is, 0, sizeof(is)); memset(tries, 0, sizeof(tries)); memset(thing, 0, sizeof(thing)); }   // all of it went with its world
    if ((int)(now - at) < 250) return; at = now; bool mayLook = (int)(now - look) > 1500; const LONG mask = g_wMask, lit = g_wLit; char f[110];
    for (int i = 0; i < kWorldSpots; ++i) {
        const WorldSpot& s = kWorldSpot[i]; const int want = s.world != id || !(mask >> i & 1) || hypotf(p[0] - s.x, p[1] - s.y) > 30 ? 0 : lit == i ? 2 : 1;
        if (ent[i] && Obj(Rd32(ent[i] + 0xC8)) != ent[i]) { ent[i] = 0; is[i] = 0; }
        if (want == is[i]) continue;
        if (want && !ent[i]) { const int last = s.obj == kManorObj ? kManorAlts + 1 : 5, k = s.obj == kManorObj ? tries[i] % (kManorAlts + 1) : 0; if (!mayLook || (tries[i] >= last && (int)(now - look) < 10000)) continue; mayLook = false; look = now; const uint64_t used = k ? kManorAlt[k - 1] : s.obj; ent[i] = FindObj(world, used); if (k && ent[i]) { _snprintf_s(f, sizeof(f), _TRUNCATE, "\"spot\":%d,\"stand_in\":\"%llX\"", i, (unsigned long long)used); Native_Emit("world_prompt", "info", f); } if (!ent[i]) { if (++tries[i] == last) { _snprintf_s(f, sizeof(f), _TRUNCATE, "\"spot\":%d,\"found\":0", i); Native_Emit("world_prompt", "fail", f); } continue; } }
        if (want) Prompt(ent[i], want == 2 ? s.near_ : s.far_, want == 2 ? 4 : 8, want == 2 ? 8.0f : 14.0f); else Unprompt(ent[i]);
        is[i] = (uint8_t)want; _snprintf_s(f, sizeof(f), _TRUNCATE, "\"spot\":%d,\"is\":%d", i, want); Native_Emit("world_prompt", "info", f);
    }
    if (!g_wThings || id != kWHide || !mayLook || (int)(now - wait) < 0) return;
    static int from = 0;
    for (int q = 0; q < kThings; ++q) {   // one try per look, in turns; a source that is not loaded is asked for again later
        const int i = (from + q) % kThings; if (thing[i]) continue; const WorldThing& t = kThing[i]; if (hypotf(p[0] - t.at[0][0], p[1] - t.at[0][1]) > 45) continue; from = (i + 1) % kThings; look = now;
        for (int k = 0; k < 2 && !thing[i]; ++k) { const uint32_t src = t.src[k] ? FindObj(world, t.src[k]) : 0; if (!src) continue; float at3[3] = { t.at[k][0], t.at[k][1], t.at[k][2] }; if (t.foot > 0) TableTop(at3[0], at3[1], t.foot, &at3[2]); if (CopyObject(world, src, at3, 0)) thing[i] = k + 1; }
        _snprintf_s(f, sizeof(f), _TRUNCATE, "\"thing\":%d,\"source\":%d", i, thing[i]); Native_Emit("world_thing", thing[i] ? "pass" : "info", f); if (!thing[i]) wait = now + 5000; break;
    }
}
