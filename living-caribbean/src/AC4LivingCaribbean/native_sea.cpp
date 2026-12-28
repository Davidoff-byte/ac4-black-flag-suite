// AC4LivingCaribbean N20 - what krys sees at sea: name tags with a hull bar over the captains' ships and a marker for the
// hunted captain ([Native] ShipTags=1, default 0).
//
// - Camera: 0x0040C1E0, stdcall int(float* pos, float* quat xyzw, float* fov), called once a frame for the render camera;
//   prologue 53 8B DC 83 EC 08. Live-proven by the Map Creator (ac4map/asi/ac4mapcreator.cpp CamShakeHook, 2026-12-17..19),
//   as are the local axes (+Y forward, +Z up, +X right) and the vertical field of view in radians. We call the original first
//   and only read its three values. Another detour already there (the Map Creator) is kept: we chain in front of it.
// - Ships: position = matrix row ent+0x40, read each frame while the entity still has the ship vtable 0x01E4A128 and the
//   class it was tagged with. Hull / max from GcLShip (0x01038330(ent, 0), +0xD0 / +0xB4), read on the game tick.
// - Nothing of the game is written. Tags go to our own overlay, and only while the player update runs (no pause, no loading).
#include "common.h"
#include "../overlay/overlay_api.h"
#include "crash.h"
#include "native_sea.h"
uint32_t Ship_Gcl(uint32_t ent, bool listed);   // native_tick.cpp
bool Ship_OnDeck(uint32_t gcl);

#include <math.h>
#include <stdio.h>
#include <string.h>

bool Game_Look(uint32_t* world, uint32_t* player, uint32_t* ships);   // native_tick.cpp
namespace {

bool Rd(uintptr_t a, void* o, size_t n) { __try { memcpy(o, (const void*)a, n); return true; } __except (EXCEPTION_EXECUTE_HANDLER) { return false; } }
uint32_t Rd32(uintptr_t a) { uint32_t v = 0; Rd(a, &v, 4); return v; }

const uintptr_t kCam = 0x0040C1E0u;
const uint8_t kCamPro[6] = { 0x53, 0x8B, 0xDC, 0x83, 0xEC, 0x08 };
const uint32_t kShipVt = 0x01E4A128u;
typedef int(__stdcall* CamFn)(float*, float*, float*);
CamFn g_camOrig = nullptr;

SRWLOCK g_lock = SRWLOCK_INIT;                    // guards the watch list and the marker
SeaWatch g_w[kSeaWatchMax]; float g_hull[kSeaWatchMax], g_max[kSeaWatchMax]; int g_n = 0;
bool g_mark = false; float g_mx = 0, g_my = 0; char g_mTitle[64] = {}, g_mSub[48] = {};
bool g_on = false;
volatile LONG g_deckFight = 0;   // N28n: one of the watched ships is being boarded (bit 49): no names across the fight on deck
volatile LONG g_lastPlay = 0, g_lastHull = 0, g_camFrames = 0, g_tagFrames = 0;
float g_fov = 0.9f;

bool SameShip(uint32_t ent, int cls)
{
    if (!ent || Rd32(ent) != kShipVt) return false;
    const uint32_t f = Rd32(ent + 0x9C);
    return (f & 7u) == 3u && (f & 0x1F8u) == 0xE8u && (int)((f >> 9) & 0x3Fu) == cls;
}
float MastTop(int cls) { switch (cls) { case 1: return 14.0f; case 2: return 24.0f; case 3: return 33.0f; case 4: return 42.0f; default: return 50.0f; } }
void Turn(const float* q, float x, float y, float z, float o[3])   // unit quaternion xyzw applied to (x, y, z)
{
    const float tx = 2 * (q[1] * z - q[2] * y), ty = 2 * (q[2] * x - q[0] * z), tz = 2 * (q[0] * y - q[1] * x);
    o[0] = x + q[3] * tx + q[1] * tz - q[2] * ty; o[1] = y + q[3] * ty + q[2] * tx - q[0] * tz; o[2] = z + q[3] * tz + q[0] * ty - q[1] * tx;
}

bool Project(const float* pos, const float F[3], const float R[3], const float U[3], float t, const float p[3], OverlayTag& g)
{
    const float d[3] = { p[0] - pos[0], p[1] - pos[1], p[2] - pos[2] };
    float z = d[0] * F[0] + d[1] * F[1] + d[2] * F[2];
    g.behind = z < 1.0f; if (z < 1.0f) z = z > -1.0f ? 1.0f : -z;
    g.nx = (d[0] * R[0] + d[1] * R[1] + d[2] * R[2]) / (z * t); g.ny = (d[0] * U[0] + d[1] * U[1] + d[2] * U[2]) / (z * t);
    if (g.behind) { g.nx = -g.nx; g.ny = -g.ny; }   // DrawTags turns it back: it points where to look
    g.dist_m = sqrtf(d[0] * d[0] + d[1] * d[1]);
    return g.nx == g.nx && g.ny == g.ny && g.dist_m == g.dist_m;
}

// N29q: only as long as the look that saw it is fresh. When the boarding ended the fight the watch list went empty, nobody looked again and the names stayed off.
bool Sea_DeckFight() { return g_deckFight != 0 && g_n > 0 && GetTickCount() - (DWORD)g_lastHull < 1000; }
void Frame(const float* pos, const float* quat, const float* fov)
{
    static bool s_cleared = true;
    if (fov && *fov > 0.05f && *fov < 3.0f) g_fov = *fov;
    if (!Sea_Playing() || Sea_DeckFight()) { if (!s_cleared) { Overlay_SetTags(nullptr, 0); s_cleared = true; } return; }
    OverlayTag t[OVERLAY_TAGS_MAX]; int n = 0;
    float F[3], R[3], U[3]; Turn(quat, 0, 1, 0, F); Turn(quat, 1, 0, 0, R); Turn(quat, 0, 0, 1, U);
    const float tn = tanf(g_fov * 0.5f);
    // N29q: copied under the lock, worked on outside it: a fault in here must not leave the lock taken (the game tick waits for it)
    if (!TryAcquireSRWLockShared(&g_lock)) return;   // the last set stays up for this frame
    SeaWatch l_w[kSeaWatchMax]; float l_hull[kSeaWatchMax], l_max[kSeaWatchMax]; const int l_n = g_n; const bool l_mark = g_mark; const float l_mx = g_mx, l_my = g_my; char l_mTitle[sizeof(g_mTitle)], l_mSub[sizeof(g_mSub)];
    memcpy(l_w, g_w, sizeof(l_w)); memcpy(l_hull, g_hull, sizeof(l_hull)); memcpy(l_max, g_max, sizeof(l_max)); memcpy(l_mTitle, g_mTitle, sizeof(l_mTitle)); memcpy(l_mSub, g_mSub, sizeof(l_mSub));
    ReleaseSRWLockShared(&g_lock);
    uint32_t w = 0, pl = 0, sh = 0; float me[3];
    if (l_n && Game_Look(&w, &pl, &sh) && pl && Rd(pl + 0x40, me, 12)) {   // N28s: the game's prompt at the wheel hangs about 2.1 m above the helmsman's feet (N28-S10, N28-H8): no ship's name over it
        me[2] += 2.1f; OverlayTag& g = t[n]; g = OverlayTag{}; if (Project(pos, F, R, U, tn, me, g) && !g.behind && g.dist_m < 30.0f) { g.edge = 2; g.hull01 = -1; ++n; }
    }
    const int own = n;
    for (int i = 0; i < l_n && n < OVERLAY_TAGS_MAX - 1; ++i) {
        float p[3];
        if (!SameShip(l_w[i].ent, l_w[i].cls) || !Rd(l_w[i].ent + 0x40, p, 12)) continue;
        p[2] = -2.0f;   // N28l: the name stands at the waterline: the game's own mark hangs anywhere from the mast top to 0.14 of the screen above it (N28-S4, N28-H2)
        OverlayTag& g = t[n]; g = OverlayTag{};
        if (!Project(pos, F, R, U, tn, p, g) || g.behind || g.dist_m > 2500.0f) continue;
        g.hull01 = l_max[i] > 0 ? l_hull[i] / l_max[i] : -1.0f; g.color = l_w[i].color; g.lead = l_w[i].lead;
        strcpy_s(g.title, l_w[i].title); strcpy_s(g.sub, l_w[i].sub);
        ++n;
    }
    if (l_mark) {
        const float p[3] = { l_mx, l_my, 25.0f };
        OverlayTag& g = t[n]; g = OverlayTag{};
        if (Project(pos, F, R, U, tn, p, g)) { g.edge = 1; g.hull01 = -1; g.color = 0xE8C878; strcpy_s(g.title, l_mTitle); strcpy_s(g.sub, l_mSub); ++n; }
    }
    if (n == own) n = 0;   // nothing but the place kept free
    if (n || !s_cleared) { Overlay_SetTags(t, n); s_cleared = n == 0; }
    if (n) InterlockedIncrement(&g_tagFrames);
}

#ifdef ALC_TESTBUILD
}
float g_testCam[6] = {};   // test build: where the camera is, where it looks
namespace {
#endif
int __stdcall CamHook(float* pos, float* quat, float* fov)
{
    Hook_Seen(HK_CAMERA); const int r = g_camOrig(pos, quat, fov);
    InterlockedIncrement(&g_camFrames);
#ifdef ALC_TESTBUILD
    if (pos && quat) { __try { float f[3]; Turn(quat, 0, 1, 0, f); for (int i = 0; i < 3; ++i) { g_testCam[i] = pos[i]; g_testCam[3 + i] = f[i]; } } __except (EXCEPTION_EXECUTE_HANDLER) {} }
#endif
    if (pos && quat) { __try { Frame(pos, quat, fov); } __except (EXCEPTION_EXECUTE_HANDLER) {} }
    return r;
}

}  // namespace

int Sea_Install(bool overlayOk, int tags, char* how, size_t cap)
{
    how[0] = 0;
    if (!tags || !overlayOk) { strcpy_s(how, cap, overlayOk ? "off" : "no overlay"); return 0; }
    uint8_t cur[6];
    if (!Rd(kCam, cur, 6)) { strcpy_s(how, cap, "unreadable"); return -1; }
    _snprintf_s(how, cap, _TRUNCATE, "%02X %02X %02X %02X %02X %02X", cur[0], cur[1], cur[2], cur[3], cur[4], cur[5]);
    DWORD old; int mode;
    if (!memcmp(cur, kCamPro, 6)) {
        uint8_t* tr = (uint8_t*)VirtualAlloc(nullptr, 32, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
        if (!tr) return -2;
        memcpy(tr, kCamPro, 6);
        tr[6] = 0xE9; *(int32_t*)(tr + 7) = (int32_t)(kCam + 6 - ((uintptr_t)tr + 11));
        g_camOrig = (CamFn)(void*)tr; mode = 1;
    } else if (cur[0] == 0xE9) {
        g_camOrig = (CamFn)(uintptr_t)(kCam + 5 + *(int32_t*)(cur + 1)); mode = 2;
    } else return -4;
    if (!VirtualProtect((void*)kCam, 6, PAGE_EXECUTE_READWRITE, &old)) return -3;
    uint8_t patch[6]; memcpy(patch, cur, 6);
    patch[0] = 0xE9; *(int32_t*)(patch + 1) = (int32_t)((uintptr_t)&CamHook - (kCam + 5));
    if (mode == 1) patch[5] = 0x90;
    // eight aligned bytes in one store: the render thread may be entering this function (0x0040C1E0 is 16-byte aligned)
    int64_t was, now; memcpy(&was, (void*)kCam, 8); now = was; memcpy(&now, patch, 6);
    const bool done = InterlockedCompareExchange64((volatile LONG64*)kCam, now, was) == was;
    VirtualProtect((void*)kCam, 6, old, &old);
    FlushInstructionCache(GetCurrentProcess(), (void*)kCam, 6);
    if (!done) { strcat_s(how, cap, " changed while patching"); return -5; }
    g_on = true;
    return mode;
}

void Sea_SetWatches(const SeaWatch* w, int n)
{
    if (n > kSeaWatchMax) n = kSeaWatchMax;
    AcquireSRWLockExclusive(&g_lock);
    float h[kSeaWatchMax], m[kSeaWatchMax];
    for (int i = 0; i < n; ++i) {   // a ship keeps its readings while it stays on the list
        h[i] = m[i] = -1;
        for (int k = 0; k < g_n; ++k) if (g_w[k].ent == w[i].ent && g_w[k].cls == w[i].cls) { h[i] = g_hull[k]; m[i] = g_max[k]; }
    }
    for (int i = 0; i < n; ++i) { g_w[i] = w[i]; g_hull[i] = h[i]; g_max[i] = m[i]; }
    g_n = n; if (n == 0) InterlockedExchange(&g_deckFight, 0);
    ReleaseSRWLockExclusive(&g_lock);
}

bool Sea_Hull(uint32_t ent, float* hull, float* mx)
{
    bool ok = false;
    AcquireSRWLockShared(&g_lock);
    for (int i = 0; i < g_n; ++i) if (g_w[i].ent == ent && g_max[i] > 0) { *hull = g_hull[i]; *mx = g_max[i]; ok = true; }
    ReleaseSRWLockShared(&g_lock);
    return ok;
}

void Sea_SetMarker(bool on, float x, float y, const char* title, const char* sub)
{
    AcquireSRWLockExclusive(&g_lock);
    g_mark = on; g_mx = x; g_my = y;
    strncpy_s(g_mTitle, title ? title : "", _TRUNCATE); strncpy_s(g_mSub, sub ? sub : "", _TRUNCATE);
    ReleaseSRWLockExclusive(&g_lock);
}

void Sea_NoteTick() { InterlockedExchange(&g_lastPlay, (LONG)GetTickCount()); }
bool Sea_Playing() { const LONG t = g_lastPlay; return t != 0 && GetTickCount() - (DWORD)t < 400; }
bool Sea_Want() { return g_n > 0 && GetTickCount() - (DWORD)g_lastHull >= 150; }

void Sea_GameTick()
{
    InterlockedExchange(&g_lastHull, (LONG)GetTickCount());
    uint32_t e[kSeaWatchMax]; int c[kSeaWatchMax]; int n;
    AcquireSRWLockShared(&g_lock);
    n = g_n; for (int i = 0; i < n; ++i) { e[i] = g_w[i].ent; c[i] = g_w[i].cls; }
    ReleaseSRWLockShared(&g_lock);
    LONG deck = 0;
    for (int i = 0; i < n; ++i) {   // the engine call runs without our lock
        if (!SameShip(e[i], c[i])) continue;
        const uint32_t gcl = Ship_Gcl(e[i], true); float h = -1, m = -1;
        if (!gcl || !Rd(gcl + 0xD0, &h, 4) || !Rd(gcl + 0xB4, &m, 4) || !(m > 0)) continue;
        if (Ship_OnDeck(gcl)) deck = 1;
        AcquireSRWLockExclusive(&g_lock);
        for (int k = 0; k < g_n; ++k) if (g_w[k].ent == e[i] && g_w[k].cls == c[i]) { g_hull[k] = h; g_max[k] = m; }
        ReleaseSRWLockExclusive(&g_lock);
    }
    InterlockedExchange(&g_deckFight, deck);
}

// chart-land.bin beside the state file: "ALCL", int32 w, h, float minx, miny, maxx, maxy, then w*h bits (row 0 = south, set =
// land). Made from the game's own sea navigation mesh by work/phase7/tools/make_land.py. Missing: the chart shows open sea.
static OverlayMask g_land; static volatile bool g_haveLand = false;
bool Sea_Land(float x, float y)
{
    const OverlayMask& m = g_land; if (!g_haveLand || x < m.minx || x >= m.maxx || y < m.miny || y >= m.maxy) return false;
    const int c = (int)((x - m.minx) / (m.maxx - m.minx) * (float)m.w), r = (int)((y - m.miny) / (m.maxy - m.miny) * (float)m.h), i = r * m.w + c; return (m.bits[i >> 3] >> (i & 7)) & 1;
}
void Sea_LoadMask()
{
    // N26: <game>\LivingCaribbean first (the release is only files to copy), then beside the state file
    FILE* f = nullptr; wchar_t p[MAX_PATH * 2];
    for (int k = 0; k < 2 && !f; ++k) {
        const wchar_t* from = k ? g_cfg.statePathW : g_exePathW; if (!from[0]) continue;
        wcscpy_s(p, from); wchar_t* s = wcsrchr(p, L'\\'); if (!s) continue;
        wcscpy_s(s + 1, MAX_PATH * 2 - (s + 1 - p), k ? L"chart-land.bin" : L"LivingCaribbean\\chart-land.bin");
        if (_wfopen_s(&f, p, L"rb")) f = nullptr;
    }
    if (!f) return;
    OverlayMask& m = g_land; char tag[4]; int32_t wh[2]; float e[4];
    if (fread(tag, 1, 4, f) == 4 && !memcmp(tag, "ALCL", 4) && fread(wh, 4, 2, f) == 2 && fread(e, 4, 4, f) == 4 && wh[0] > 0 && wh[1] > 0 && wh[0] <= 256 && wh[1] <= 256) {
        const size_t need = ((size_t)wh[0] * wh[1] + 7) / 8;
        if (fread(m.bits, 1, need, f) == need) { m.w = wh[0]; m.h = wh[1]; m.minx = e[0]; m.miny = e[1]; m.maxx = e[2]; m.maxy = e[3]; Overlay_SetLandMask(&m); g_haveLand = true; }
    }
    fclose(f);
}

LONG Sea_CamFrames() { return g_camFrames; }
LONG Sea_TagFrames() { return g_tagFrames; }
