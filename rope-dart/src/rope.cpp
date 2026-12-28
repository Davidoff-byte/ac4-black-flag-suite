// AC4Rope.asi - rope dart swing / beam, phase 1 test: put a copy of one of the Jackdaw's own swing ropes in front of
// Edward, so the game's own swing (player state 41 "Rope") can be checked on a rope we placed.
// AC4BFSP.exe 1.08 only (imagebase 0x400000). Evidence: D:\AC4-ROPE\ROPE-RE-2026-12-13.md (IDA D:\AC4-ROPE\ida).
//
// Static facts used (IDA, 2026-12-13):
//   0x0054D4D0 cdecl() World*; 0x0070E810 thiscall(World*) player entity; 0x0070E860 AddEntity / 0x0070E880 RemoveEntity
//     thiscall(World*, Entity*) (co-op v2 engine/scimitar/World.cpp, used live by engine/gear.cpp).
//   0x00A0BE50 thiscall(HandleManager 0x04DD5FA0, u64 id, void*) -> handle container (+1 ref); object = [hc] when
//     [hc+8] bit 31 is set (AC4Weapons HcObject).
//   0x00527BA0 thiscall(Entity*, Entity** out): vt[3](0,0) copy + flags 4|8|0x800000 (decompiled). Live on worn weapons
//     in co-op gear.cpp (S-gear PASS 2026-12-06); on a never-in-world template it gives no +8 hierarchy (gear.cpp note).
//   Entity +0x8 Hierarchy (+0x50 father kind), +0x10 global matrix (rows 16 bytes, translation +0x40),
//     +0x60 component array, +0x66 u16 count. 0x00528200 thiscall(Entity*, matrix*, bool physics) SetGlobalMatrixInternal
//     (decompiled: writes this+4 dwords = +0x10).
//   SwingRopeComponent vt 0x0270B3B0, owner entity +8, ReleaseAngle +0x80, RopeLengthFactor +0x84, simulation +0x88
//     (GameplaySwingRopeSimulation, RopeState +0x30 of it), RelativeRopeStartPosition +0xF0, End +0x100, Suspended +0x110.
//   0x01A7D330 cdecl() -> player state (41 Rope, 9 Beaming, 6 InAir, 7 Ledge, 30 Climbing, 31 Hanging).
//   SHP_BRG_Jackdaw_RopeSwingAttached_01..08 object ids (forge scan of DataPC_extra_chr, datafile SHP_BRG_Jackdaw).
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>

static char g_dir[MAX_PATH], g_ini[MAX_PATH], g_log[MAX_PATH];
static CRITICAL_SECTION g_logCs;
static DWORD g_t0;

void Log(const char* fmt, ...) {
    char b[1200];
    DWORD ms = GetTickCount() - g_t0;
    int n = _snprintf_s(b, _TRUNCATE, "%6u.%03u ", ms / 1000, ms % 1000);
    va_list a; va_start(a, fmt); _vsnprintf_s(b + n, sizeof b - n, _TRUNCATE, fmt, a); va_end(a);
    EnterCriticalSection(&g_logCs);
    FILE* f = nullptr;
    if (fopen_s(&f, g_log, "a") == 0 && f) { fputs(b, f); fputc('\n', f); fclose(f); }
    LeaveCriticalSection(&g_logCs);
}
static int IniI(const char* s, const char* k, int d) {
    char b[64], dd[32]; sprintf_s(dd, "%d", d);
    GetPrivateProfileStringA(s, k, dd, b, sizeof b, g_ini);
    return (int)strtol(b, 0, 0);
}
static float IniF(const char* s, const char* k, float d) {
    char b[64], dd[32]; sprintf_s(dd, "%g", d);
    GetPrivateProfileStringA(s, k, dd, b, sizeof b, g_ini);
    return (float)atof(b);
}

// ---------------------------------------------------------------- memory
template <class T> static bool Rd(uintptr_t a, T& out) {
    if (a < 0x10000) return false;
    __try { out = *(const T*)a; return true; } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
static bool RdN(uintptr_t a, void* out, size_t n) {
    if (a < 0x10000) return false;
    __try { memcpy(out, (const void*)a, n); return true; } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
template <class T> static T RdOr(uintptr_t a, T d) { T v; return Rd(a, v) ? v : d; }
static uint32_t HcObject(uint32_t hc) {
    uint32_t o = 0; int32_t f = 0;
    if (!hc || !Rd(hc, o) || !Rd(hc + 8, f)) return 0;
    return o & (uint32_t)(f >> 31);
}

// ---------------------------------------------------------------- engine
constexpr uintptr_t kGetWorld = 0x0054D4D0, kWorldPlayer = 0x0070E810, kAddEntity = 0x0070E860, kRemoveEntity = 0x0070E880;
constexpr uintptr_t kHandleMgr = 0x04DD5FA0, kCreateRef = 0x00A0BE50, kInstantiate = 0x00527BA0, kSetMatrix = 0x00528200;
constexpr uintptr_t kPlayerState = 0x01A7D330;
constexpr uint32_t kSwingRopeVt = 0x0270B3B0;
constexpr uint32_t kHierKind = 0x50;
static const uint64_t kRopeIds[8] = {0x8329D7BBBull, 0x8329D7BB8ull, 0x8329D7BB9ull, 0x8329D7BBAull,
                                     0x8329D7BE3ull, 0x8329D7BE0ull, 0x8329D7BE1ull, 0x8329D7BE2ull};   // _01.._08

// Forge load (AC4Weapons, run live 2026-12-13: bow mesh 0x43D1EA31D loaded this way): 0x00A2A6C0 cdecl(0, stream
// 0xA3FB90(), arg 0xA3FBA0(), u64 DATAFILE id, HC** slot, 0,0,0,0, 0). The rope's datafile: SHP_BRG_Jackdaw 0x3BDBCBAD1
// (DataPC_extra_chr.forge, 1.77 MB, wscan entries) holds RopeSwingAttached_01..08 - the ship itself is not added to the world.
constexpr uintptr_t kLoadTask = 0x00A2A6C0, kFastStream = 0x00A3FB90, kLoadArgC = 0x00A3FBA0;
// Engine calls that may hold a lock: never swallow a fault (run 5 hang) - log and end the process.
static int Fatal(const char* where, EXCEPTION_POINTERS* ep) {
    const EXCEPTION_RECORD* r = ep ? ep->ExceptionRecord : nullptr;
    Log("FATAL: exception 0x%08X at %p (data %p) in %s - closing the game now so it cannot hang the PC", r ? r->ExceptionCode : 0,
        r ? r->ExceptionAddress : nullptr, (r && r->NumberParameters > 1) ? (void*)r->ExceptionInformation[1] : nullptr, where);
    TerminateProcess(GetCurrentProcess(), 0xDEAD);
    return 1;
}
static bool AskLoad(uint64_t id, uint32_t* slot) {
    __try {
        const int stream = ((int(__cdecl*)())kFastStream)();
        const int c = ((int(__cdecl*)())kLoadArgC)();
        ((char(__cdecl*)(int, int, int, uint64_t, int, int, int, int, int, char))kLoadTask)(0, stream, c, id, (int)(uintptr_t)slot, 0, 0, 0, 0, 0);
        return true;
    } __except (Fatal("AskLoad", GetExceptionInformation())) { return false; }
}
static uint32_t World() { __try { return ((uint32_t(__cdecl*)())kGetWorld)(); } __except (1) { return 0; } }
static uint32_t Player() {
    __try { const uint32_t w = World(); return w ? ((uint32_t(__fastcall*)(uint32_t, void*))kWorldPlayer)(w, nullptr) : 0; }
    __except (1) { return 0; }
}
// Selected tool [V decompile 0x169F740, the Human tool interface]: v3 = *(*(human+0x108)+4); if ((v3[+0x9C] & 7) == 1)
// comp = sub_5220D0(v3) (thiscall); handle = comp+0x1C; sub_13AB100(&handle, &eq) (thiscall, retn 4, statechart
// interface slot 3) = AssassinSelectedEquipment; sub_1310970(eq) maps it to WeaponType: 4 -> 25 RopeDart.
static volatile uint32_t g_playerHuman = 0;
static int SelectedEquipment(uint32_t human) {
    if (!human) return -1;
    const uint32_t a = RdOr<uint32_t>(human + 0x108, 0), v3 = a ? RdOr<uint32_t>(a + 4, 0) : 0;
    if (!v3 || (RdOr<uint32_t>(v3 + 0x9C, 0) & 7) != 1) return -1;
    int eq = -1;
    __try {
        const uint32_t comp = ((uint32_t(__fastcall*)(uint32_t, void*))0x005220D0)(v3, nullptr);
        if (!comp) return -1;
        uint32_t handle = *(uint32_t*)(comp + 0x1C); eq = 0;
        ((int(__fastcall*)(uint32_t*, void*, int*))0x013AB100)(&handle, nullptr, &eq);
    } __except (Fatal("selected equipment", GetExceptionInformation())) {}
    return eq;
}
static int PlayerState() { __try { return ((int(__cdecl*)())kPlayerState)(); } __except (1) { return -99; } }
static uint32_t CreateRef(uint64_t id) {
    typedef uint32_t(__thiscall * F)(void*, uint32_t, uint32_t, void*);
    __try { return ((F)kCreateRef)((void*)kHandleMgr, (uint32_t)id, (uint32_t)(id >> 32), nullptr); } __except (1) { return 0; }
}
static uint32_t Instantiate(uint32_t src) {
    uint32_t out = 0;
    __try { ((int(__fastcall*)(uint32_t, void*, uint32_t*))kInstantiate)(src, nullptr, &out); } __except (Fatal("instantiate", GetExceptionInformation())) { return 0; }
    return out;
}
static bool AddEntity(uint32_t ent) {
    __try { const uint32_t w = World(); if (!w) return false; ((void(__fastcall*)(uint32_t, void*, uint32_t))kAddEntity)(w, nullptr, ent); return true; }
    __except (Fatal("AddEntity", GetExceptionInformation())) { return false; }
}
static bool RemoveEntity(uint32_t ent) {
    __try { const uint32_t w = World(); if (!w) return false; ((void(__fastcall*)(uint32_t, void*, uint32_t))kRemoveEntity)(w, nullptr, ent); return true; }
    __except (Fatal("RemoveEntity", GetExceptionInformation())) { return false; }
}
static bool SetMatrix(uint32_t ent, const float m[16]) {
    __declspec(align(16)) float mm[16]; memcpy(mm, m, sizeof mm);
    __try { ((void(__fastcall*)(uint32_t, void*, float*, int))kSetMatrix)(ent, nullptr, mm, 0); return true; }
    __except (1) { Log("SetGlobalMatrixInternal: exception"); return false; }
}
static bool PlaceMatrix(uint32_t ent, const float m[16]) {
    __try {
        memcpy((void*)(ent + 0x10), m, 64);
        ((void(__fastcall*)(uint32_t, void*, uint32_t))0x00637B40)(ent, nullptr, ent + 0x10);
        return true;
    } __except (Fatal("place", GetExceptionInformation())) { return false; }
}
static bool EntMatrix(uint32_t ent, float m[16]) { return ent && RdN(ent + 0x10, m, 64); }
static uint32_t SwingComp(uint32_t ent) {
    uint32_t arr = 0; uint16_t n = 0;
    if (!Rd(ent + 0x60, arr) || !Rd(ent + 0x66, n) || !arr || n > 256) return 0;
    for (uint16_t i = 0; i < n; ++i) {
        const uint32_t c = RdOr<uint32_t>(arr + 4u * i, 0);
        if (c && RdOr<uint32_t>(c, 0) == kSwingRopeVt) return c;
    }
    return 0;
}

// ---------------------------------------------------------------- state (game thread only, inside Pump)
struct Cfg { int keySpawn, keyStatus, keyAim, ropeIndex, lifeSec, loadAsk, layer; uint64_t objId, fileId; float fwd, up, side, aimRange, maxLen, minLen, bottomAhead, dragMin, beamMin, beamMax, beamY0, beamY1, beamZ; uint32_t padAim; int beamLife, stretch, nBeamSrc, beamOn, requireDart, throwDelay, throwFlags, stallMs; float endRatio; uint32_t throwAlias; uint64_t beamObj[4], beamFile[4]; } g_cfg;
static uint32_t g_refs[8];
static uint32_t g_srcRef = 0, g_fileRef = 0;     // our references on the source object and its datafile (kept)
static bool g_loadAsked = false;
static DWORD g_pendingUntil = 0;                 // spawn as soon as the loaded template appears (U pressed while loading)
static uint32_t g_clone = 0, g_cloneSrc = 0, g_clonePlayer = 0, g_cloneWorld = 0;
static DWORD g_cloneAt = 0, g_lastWatch = 0;
static int g_lastState = -1000;
static volatile LONG g_wantSpawn = 0, g_wantStatus = 0, g_wantFire = 0, g_aiming = 0, g_wantAimStart = 0;

static void LogRope(const char* tag, uint32_t ent) {
    float m[16] = {};
    if (!EntMatrix(ent, m)) { Log("%s ent %08X: matrix unreadable", tag, ent); return; }
    const uint32_t c = SwingComp(ent);
    const uint32_t hier = RdOr<uint32_t>(ent + 8, 0);
    Log("%s ent %08X vt %08X pos %.2f %.2f %.2f hier %08X kind %u comp %08X", tag, ent, RdOr<uint32_t>(ent, 0), m[12], m[13], m[14],
        hier, hier ? RdOr<uint32_t>(hier + kHierKind, 0xFFFFFFFF) : 0xFFFFFFFF, c);
    if (!c) return;
    float s[4] = {}, e[4] = {};
    RdN(c + 0xF0, s, 16); RdN(c + 0x100, e, 16);
    Log("%s   swing: owner %08X release %.3f lenFactor %.3f simState %d suspended %u relStart %.2f %.2f %.2f relEnd %.2f %.2f %.2f",
        tag, RdOr<uint32_t>(c + 8, 0), RdOr<float>(c + 0x80, 0), RdOr<float>(c + 0x84, 0), RdOr<int>(c + 0x88 + 0x30, -1),
        RdOr<uint8_t>(c + 0x110, 0xFF), s[0], s[1], s[2], e[0], e[1], e[2]);
}

static void Status() {
    const uint32_t p = Player();
    float pm[16] = {};
    EntMatrix(p, pm);
    Log("status: player %08X pos %.2f %.2f %.2f state %d", p, pm[12], pm[13], pm[14], PlayerState());
    for (int i = 0; i < 8; ++i) {
        if (!g_refs[i]) g_refs[i] = CreateRef(kRopeIds[i]);   // one reference per id, kept for the session
        const uint32_t o = HcObject(g_refs[i]);
        char tag[32]; sprintf_s(tag, "rope_%02d", i + 1);
        if (!o) { Log("%s id %llX: not loaded (container %08X)", tag, (unsigned long long)kRopeIds[i], g_refs[i]); continue; }
        LogRope(tag, o);
    }
    if (g_clone) LogRope("clone", g_clone);
}

static void RemoveClone(const char* why) {
    if (!g_clone) return;
    const bool ok = RemoveEntity(g_clone);
    Log("clone %08X removed (%s): %s", g_clone, why, ok ? "ok" : "failed");
    g_clone = 0; g_cloneSrc = 0; g_clonePlayer = 0;
}

static uint32_t Source() {   // the rope to copy: the configured object (loaded template or live), loading it when needed
    if (!g_srcRef) g_srcRef = CreateRef(g_cfg.objId);
    const uint32_t o = HcObject(g_srcRef);
    if (o || !g_cfg.loadAsk || !g_cfg.fileId) return o;
    if (!g_fileRef) g_fileRef = CreateRef(g_cfg.fileId);
    if (!g_loadAsked && g_fileRef && !HcObject(g_fileRef)) {
        g_loadAsked = true;
        const bool ok = AskLoad(g_cfg.fileId, &g_fileRef);
        Log("source %llX not loaded: load asked for datafile %llX: %s", (unsigned long long)g_cfg.objId, (unsigned long long)g_cfg.fileId, ok ? "queued" : "EXCEPTION");
    }
    return 0;
}

// ---------------------------------------------------------------- beam source (a walkable city rope, GEN/CIT_Rope_9m_01A)
// Forge scan (out\classhits_all.tsv, beamropes.tsv): 203 placed walkable ropes carry a GuidanceSystem (class 0x55AF1C3E);
// every 9 m instance dumped (5, three cities) has the same guidance bounds at body+0x9AC: local x -0.109..0.193,
// y -5.696..4.739, z -0.543..0.038 -> the beam runs along local +Y, ends at z ~0, sags to -0.54 [forge bytes; live U].
// They exist only inside city cell datablocks, so the build loads one cell datafile (as the Jackdaw one for the swing rope)
// and copies the instance; whether a loaded cell adds its own entities to the world: watch the log [U].
// krys (2026-12-13): the beam must be a spawned item, not taken from the city. No always-loaded datafile holds a walkable
// rope (doc 9c), so the mod carries one: the bytes of CIT_Rope_9m_01A_001 (forge), Visual removed (beam_blob.h). They are
// read by the engine's own object reader into a fresh Entity once, and that entity is the template every beam copies.
//   create   sub_A201A0 stdcall(classHash, idLo, idHi, 0): GetObjectByID(id) else factory by class (decompiled)
//   read     sub_9FBAD0 thiscall(stream, obj, desc*): u8 flag, u64 id, u32 class, obj->vt[2](obj, stream); flag 0 ->
//            id into the reader's local map only (sub_9F6B10), no HandleManager registration (decompiled)
//   stream   +4 load context (tag-2 id refs append {slot,id} to ctx+44 via sub_A4B5C0), +8 0 = factory sub_A201A0,
//            +16 buffer, +20 cursor, +24 end, +28 source (only on underflow, sub_9F0990), +48 bytes left,
//            +52 id stack (BaseArray, count u16 at +58) (decompiled 9FBAD0/9FBCB0/9FDB00/9F0990)
// Exceptions here are NOT swallowed into a running game: an engine lock held at the fault would hang the PC (run 5).
// The handler logs and ends the process instead.
#include "beam_blob.h"
static uint32_t g_beamTpl = 0; static bool g_beamTplTried = false;
static uint32_t g_beam = 0, g_beamSrc = 0, g_beamPlayer = 0; static DWORD g_beamAt = 0;
static uint32_t MakeBeamTemplate() {
    static __declspec(align(16)) uint8_t blob[sizeof(kBeamBlob) + 16];
    static __declspec(align(16)) uint8_t stream[0x100], ctx[0x400];
    memcpy(blob, kBeamBlob, sizeof(kBeamBlob));
    memset(stream, 0, sizeof stream); memset(ctx, 0, sizeof ctx);
    // Run 6 crashed with a 0x80-byte context: the reader appends post-load callbacks to 16 lists at ctx+0x70
    // (sub_9EE1D0 -> sub_A39360 -> sub_88DDE0), which ran past it. Layout as the engine's own frame ctor sub_A2D470:
    // arrays {ptr 0, count 0, 0xC0000000} (sub_A062C0) at +0x20 (handle refs, sub_A4B4F0), +0x2C (id refs, sub_A4B5C0)
    // and 16 lists at +0x70; list count at lists+0xC0 = word_4DD9946, allocator at lists+0xC4 = dword_4DD5EE0.
    auto arr = [](uint8_t* a) { ((uint32_t*)a)[0] = 0; ((uint32_t*)a)[1] = 0; ((uint32_t*)a)[2] = 0xC0000000u; };
    arr(ctx + 0x20); arr(ctx + 0x2C);
    for (int i = 0; i < 16; ++i) arr(ctx + 0x70 + 12 * i);
    *(uint32_t*)(ctx + 0x70 + 0xC0) = *(uint16_t*)0x04DD9946;
    *(uint32_t*)(ctx + 0x70 + 0xC4) = *(uint32_t*)0x04DD5EE0;
    *(uint32_t*)(stream + 4) = (uint32_t)(uintptr_t)ctx;
    *(uint32_t*)(stream + 16) = (uint32_t)(uintptr_t)blob;
    *(uint32_t*)(stream + 20) = (uint32_t)(uintptr_t)blob;
    *(uint32_t*)(stream + 24) = (uint32_t)(uintptr_t)(blob + sizeof(kBeamBlob));
    uint32_t desc = 0, ent = 0;
    Log("beam template: post-load phases %u", *(uint32_t*)(ctx + 0x70 + 0xC0));
    Log("beam template: creating an Entity");
    __try { ent = ((uint32_t(__stdcall*)(uint32_t, uint32_t, uint32_t, uint32_t))0x00A201A0)(0x0984415E, 0, 0, 0); }
    __except (Fatal("create entity", GetExceptionInformation())) {}
    if (!ent) { Log("beam template: factory gave nothing"); return 0; }
    Log("beam template: entity %08X (vt %08X), reading %u bytes", ent, RdOr<uint32_t>(ent, 0), (unsigned)sizeof(kBeamBlob));
    __try { ((void(__fastcall*)(void*, void*, uint32_t, uint32_t*))0x009FBAD0)(stream, nullptr, ent, &desc); }
    __except (Fatal("read entity", GetExceptionInformation())) {}
    const uint32_t used = *(uint32_t*)(stream + 20) - (uint32_t)(uintptr_t)blob;
    Log("beam template: read %u of %u bytes, unresolved id refs %u, components %u, hierarchy %08X", used, (unsigned)sizeof(kBeamBlob),
        *(uint32_t*)(ctx + 48), RdOr<uint16_t>(ent + 0x66, 0), RdOr<uint32_t>(ent + 8, 0));
    if (used != sizeof(kBeamBlob)) { Log("beam template: reader stopped early - not used"); return 0; }
    {   // post-load callbacks, as the loader does after a read (sub_A44850: sub_A35CF0(lists, 0, &zero, 0))
        uint32_t n = 0; for (int i = 0; i < 16; ++i) n += *(uint32_t*)(ctx + 0x70 + 12 * i + 4);
        Log("beam template: running %u post-load callbacks", n);
        int zero = 0;
        __try { ((void(__fastcall*)(void*, void*, int, int*, int))0x00A35CF0)(ctx + 0x70, nullptr, 0, &zero, 0); }
        __except (Fatal("post-load", GetExceptionInformation())) {}
        Log("beam template: post-load done, components %u, comp0 vt %08X", RdOr<uint16_t>(ent + 0x66, 0),
            RdOr<uint32_t>(RdOr<uint32_t>(RdOr<uint32_t>(ent + 0x60, 0), 0), 0));
    }
    return ent;
}
static uint32_t BeamSource(bool make) {
    if (!g_beamTpl && make && !g_beamTplTried) { g_beamTplTried = true; g_beamTpl = MakeBeamTemplate(); }
    return g_beamTpl;
}
static uint32_t BeamSrcNow() { return g_beamTpl; }
static void RemoveBeam(const char* why) {
    if (!g_beam) return;
    const bool ok = RemoveEntity(g_beam);
    Log("beam %08X removed (%s): %s", g_beam, why, ok ? "ok" : "failed");
    g_beam = 0; g_beamSrc = 0; g_beamPlayer = 0;
}
static void LogComps(const char* tag, uint32_t e) {
    const uint32_t arr = RdOr<uint32_t>(e + 0x60, 0); const uint16_t n = RdOr<uint16_t>(e + 0x66, 0);
    char b[512]; int k = _snprintf_s(b, sizeof b, _TRUNCATE, "%s %08X: %u components:", tag, e, n);
    for (uint16_t i = 0; i < n && i < 24 && k > 0 && k < 480; ++i) {
        const uint32_t c = RdOr<uint32_t>(arr + i * 4, 0);
        k += _snprintf_s(b + k, sizeof b - k, _TRUNCATE, " %08X", RdOr<uint32_t>(c, 0));
    }
    Log("%s", b);
}
// A beam from a to b: the copy's local +Y runs a->b, scaled (Stretch=1) so local y beamY0..beamY1 lands on a..b.
static bool BuildBeam(const float a[3], const float b[3]) {
    const uint32_t src = BeamSource(true);
    if (!src) { Log("beam: no beam template (see the template lines above) - no beam"); return false; }
    float u[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]};
    const float L = sqrtf(u[0] * u[0] + u[1] * u[1] + u[2] * u[2]);
    u[0] /= L; u[1] /= L; u[2] /= L;
    const float native = g_cfg.beamY1 - g_cfg.beamY0;
    const float sc = g_cfg.stretch ? L / native : 1.0f;
    // Z: world up made perpendicular to u; X = Y x Z (as the swing rope: X = (fy,-fx,0) for Y = (fx,fy,0), Z = up)
    float z[3] = {-u[2] * u[0], -u[2] * u[1], 1 - u[2] * u[2]};
    const float zl = sqrtf(z[0] * z[0] + z[1] * z[1] + z[2] * z[2]);
    if (zl < 1e-3f) { Log("beam: vertical - no beam"); return false; }
    z[0] /= zl; z[1] /= zl; z[2] /= zl;
    const float x[3] = {u[1] * z[2] - u[2] * z[1], u[2] * z[0] - u[0] * z[2], u[0] * z[1] - u[1] * z[0]};
    // origin: a = o + Y*beamY0 (Y = u*sc), lifted so the rope's top (z ~beamZ) is at the anchors
    const float o[3] = {a[0] - u[0] * sc * g_cfg.beamY0 - z[0] * g_cfg.beamZ, a[1] - u[1] * sc * g_cfg.beamY0 - z[1] * g_cfg.beamZ,
                        a[2] - u[2] * sc * g_cfg.beamY0 - z[2] * g_cfg.beamZ};
    float m[16] = {x[0], x[1], x[2], 0, u[0] * sc, u[1] * sc, u[2] * sc, 0, z[0], z[1], z[2], 0, o[0], o[1], o[2], 1};
    LogComps("beam source", src);
    Log("beam: instantiating");
    const uint32_t c = Instantiate(src);
    if (!c) { Log("beam: instantiate gave nothing"); return false; }
    const uint32_t hier = RdOr<uint32_t>(c + 8, 0);
    if (hier) { __try { *(uint32_t*)(hier + kHierKind) = 0; } __except (1) {} }
    Log("beam: copy %08X, placing", c);
    if (!PlaceMatrix(c, m)) return false;
    Log("beam: adding to the world");
    if (!AddEntity(c)) { Log("beam: AddEntity failed"); return false; }
    g_beam = c; g_beamSrc = src; g_beamPlayer = Player(); g_beamAt = GetTickCount();
    Log("beam: %08X from %.2f %.2f %.2f to %.2f %.2f %.2f, %.2f m (native %.2f, scale %.2f), hierarchy %08X", c, a[0], a[1], a[2], b[0], b[1],
        b[2], L, native, sc, hier);
    LogComps("beam", c);
    return true;
}

static void Spawn() {
    if (g_clone) { RemoveClone("key"); g_pendingUntil = 0; return; }
    const uint32_t src = Source();
    if (!src) {
        g_pendingUntil = GetTickCount() + 30000;
        Log("spawn: source %llX not loaded yet (container %08X, datafile container %08X object %08X) - will spawn when it loads (30 s)",
            (unsigned long long)g_cfg.objId, g_srcRef, g_fileRef, HcObject(g_fileRef));
        return;
    }
    g_pendingUntil = 0;
    const int i = 0;
    if (!SwingComp(src)) { Log("spawn: source %08X has no SwingRopeComponent - not cloned", src); return; }
    const uint32_t srcHier = RdOr<uint32_t>(src + 8, 0);
    Log("spawn: source %08X (%s), hierarchy %08X, world +0x5C %08X, flags +0x50 %08X", src, HcObject(g_fileRef) ? "from our datafile load" : "already loaded",
        srcHier, RdOr<uint32_t>(src + 0x5C, 0), RdOr<uint32_t>(src + 0x50, 0));
    const uint32_t p = Player();
    float pm[16] = {};
    if (!EntMatrix(p, pm)) { Log("spawn: no player"); return; }
    LogRope("source", src);
    const uint32_t c = Instantiate(src);
    const uint32_t hier = c ? RdOr<uint32_t>(c + 8, 0) : 0;
    if (!c) { Log("spawn: instantiate gave nothing - stopped"); return; }
    // a template copy has no hierarchy; the engine's own template spawn sub_7B4470 handles that (if +8: sub_6BC3A0)
    if (hier) { __try { *(uint32_t*)(hier + kHierKind) = 0; } __except (1) { Log("spawn: hierarchy write failed"); return; } }
    // Target: the rope's top (its relative start) at fwd m ahead of Edward (his row 1 = forward, unverified axis) and up m up.
    const uint32_t comp = SwingComp(c);
    float rs[4] = {};
    if (comp) RdN(comp + 0xF0, rs, 16);
    float fx = pm[4], fy = pm[5];
    const float fl = sqrtf(fx * fx + fy * fy);
    if (fl > 1e-3f) { fx /= fl; fy /= fl; } else { fx = 0; fy = 1; }
    // Ground grab test sub_198F9C0 (decompiled; the only caller of it walks the world's swing rope list, sub_1C60630):
    // player within 0.6 m of the rope ENTITY origin (= rope bottom, relEnd 0), player row 1 . rope row 1 >= 0.7071,
    // comp+0xB8 == 0, rope length >= 0.05 m. So: rope row 1 = Edward's forward, origin Forward m ahead at his feet.
    const float ox = pm[12] + fx * g_cfg.fwd + fy * g_cfg.side, oy = pm[13] + fy * g_cfg.fwd - fx * g_cfg.side, oz = pm[14] + g_cfg.up;
    const float X[3] = {fy, -fx, 0}, Y[3] = {fx, fy, 0};
    float m[16] = {X[0], X[1], 0, 0, Y[0], Y[1], 0, 0, 0, 0, 1, 0, ox, oy, oz, 1};
    const float tx = ox + rs[0] * X[0] + rs[1] * Y[0], ty = oy + rs[0] * X[1] + rs[1] * Y[1], tz = oz + rs[2];
    // the engine's order (sub_7B4470, decompiled): matrix into entity+0x10, sub_637B40(ent, ent+0x10) (hierarchy-aware
    // global matrix set: hierarchy sub_6BC040, else vt+0x38), then World::AddEntity
    if (!PlaceMatrix(c, m)) return;
    if (!AddEntity(c)) { Log("spawn: AddEntity failed - clone %08X left out of the world", c); return; }
    g_clone = c; g_cloneSrc = src; g_clonePlayer = p; g_cloneAt = GetTickCount();
    Log("spawn: clone %08X of %08X (#%d), top aimed at %.2f %.2f %.2f (player %.2f %.2f %.2f, fwd %.2f %.2f)", c, src, i,
        tx, ty, tz, pm[12], pm[13], pm[14], fx, fy);
    LogRope("clone", c);
}

// ---------------------------------------------------------------- aim (camera ray) and fire
// Camera: sub_417650 (decompiled) publishes the camera object's +0x10 position to 0x2ABE530 and its +0x20 rotation
// quaternion (x,y,z,w, as co-op HookMath reads entity quaternions) to 0x2ABE540, under lock 0x2ABE550. We read the
// two vectors without the lock (a torn read costs one wrong aim, logged). Which camera axis looks forward is not proven:
// the axis (of +-X, +-Y, +-Z of the quaternion's rows) closest to the camera->Edward direction is taken and logged.
// Ray: co-op ops/evidence/pilot/world-queries.md 1d (static, never run before this mod): sub_4C6380 ctor (1 hit, 0xD0),
// sub_620E40(ray, layer, 0) retn 8, sub_630600 CastWorld thiscall(ray, World*, from*, to*, allHits, anyFacing) retn 14h,
// hits at ray+8 (64 B: +0 pos, +0x10 normal, +0x20 distance, +0x28 type 1 ground / 4 wall / 8 ceiling),
// sub_4212A0 dtor (always). Layer 11 = the floor probe's (PS3 enum: OnlyStatic) - static world geometry only.
static bool CameraRay(float from[3], float dir[3], int* axisOut) {
    float cp[4] = {}, q[4] = {};
    if (!RdN(0x02ABE530, cp, 16) || !RdN(0x02ABE540, q, 16)) return false;
    const float n = sqrtf(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3]);
    if (n < 0.5f || n > 1.5f) { Log("aim: camera quaternion %.3f %.3f %.3f %.3f not unit", q[0], q[1], q[2], q[3]); return false; }
    const float x = q[0] / n, y = q[1] / n, z = q[2] / n, w = q[3] / n;
    const float R[3][3] = {{1 - 2 * (y * y + z * z), 2 * (x * y + w * z), 2 * (x * z - w * y)},
                           {2 * (x * y - w * z), 1 - 2 * (x * x + z * z), 2 * (y * z + w * x)},
                           {2 * (x * z + w * y), 2 * (y * z - w * x), 1 - 2 * (x * x + y * y)}};
    float pm[16] = {};
    if (!EntMatrix(Player(), pm)) return false;
    float to[3] = {pm[12] - cp[0], pm[13] - cp[1], pm[14] + 1.2f - cp[2]};
    const float tl = sqrtf(to[0] * to[0] + to[1] * to[1] + to[2] * to[2]);
    if (tl < 1e-3f) return false;
    int best = 0; float bestDot = -2;
    for (int a = 0; a < 6; ++a) {
        const float sg = (a & 1) ? -1.f : 1.f; const float* r = R[a >> 1];
        const float d = sg * (r[0] * to[0] + r[1] * to[1] + r[2] * to[2]) / tl;
        if (d > bestDot) { bestDot = d; best = a; }
    }
    if (g_cfg.layer < 0) {}   // (layer is used by the caller)
    const float sg = (best & 1) ? -1.f : 1.f;
    for (int i = 0; i < 3; ++i) { from[i] = cp[i]; dir[i] = sg * R[best >> 1][i]; }
    if (axisOut) *axisOut = best;
    return true;
}
static bool CastStatic(const float from[3], const float to[3], float hit[3], float nrm[3], float* dist, int* type) {
    __declspec(align(16)) uint8_t ray[0xD0];
    __declspec(align(16)) float f[4] = {from[0], from[1], from[2], 0}, t[4] = {to[0], to[1], to[2], 0};
    const uint32_t world = World();
    if (!world) return false;
    bool ok = false, built = false;
    __try {
        ((void(__fastcall*)(void*, void*))0x004C6380)(ray, nullptr); built = true;
        ((void(__fastcall*)(void*, void*, int, int))0x00620E40)(ray, nullptr, g_cfg.layer, 0);
        const bool h = ((bool(__fastcall*)(void*, void*, uint32_t, float*, float*, int, int))0x00630600)(ray, nullptr, world, f, t, 0, 0);
        const uint32_t hp = *(uint32_t*)(ray + 8);
        if (h && hp && *(uint16_t*)(ray + 0xE)) {
            memcpy(hit, (void*)hp, 12); memcpy(nrm, (void*)(hp + 0x10), 12);
            *dist = *(float*)(hp + 0x20); *type = *(int*)(hp + 0x28); ok = true;
        }
    } __except (1) { Log("aim: raycast exception 0x%08X", GetExceptionCode()); ok = false; }
    if (built) { __try { ((void(__fastcall*)(void*, void*))0x004212A0)(ray, nullptr); } __except (1) { Log("aim: ray dtor exception"); } }
    return ok;
}
static bool AimPoint(float hit[3], float nrm[3], float* dist, int* type, bool log) {
    float from[3], dir[3]; int axis = -1;
    if (!CameraRay(from, dir, &axis)) { if (log) Log("aim: no camera"); return false; }
    const float to[3] = {from[0] + dir[0] * g_cfg.aimRange, from[1] + dir[1] * g_cfg.aimRange, from[2] + dir[2] * g_cfg.aimRange};
    const bool ok = CastStatic(from, to, hit, nrm, dist, type);
    if (log) {
        static const char* kAx[6] = {"+X", "-X", "+Y", "-Y", "+Z", "-Z"};
        if (ok) Log("aim: cam %.2f %.2f %.2f dir %.2f %.2f %.2f (axis %s) -> hit %.2f %.2f %.2f at %.1f m, normal %.2f %.2f %.2f type %d",
                    from[0], from[1], from[2], dir[0], dir[1], dir[2], kAx[axis], hit[0], hit[1], hit[2], *dist, nrm[0], nrm[1], nrm[2], *type);
        else Log("aim: cam %.2f %.2f %.2f dir %.2f %.2f %.2f (axis %s) -> no static geometry within %.0f m", from[0], from[1], from[2],
                 dir[0], dir[1], dir[2], kAx[axis], g_cfg.aimRange);
    }
    return ok;
}

static void RemoveClone(const char* why);
static uint32_t Source();
// Builds a rope copy: bottom (entity origin) at `bot`, rope row 1 along (fx, fy), top (relStart) at `top`.
static bool BuildRope(const float bot[3], float fx, float fy, const float top[3], const char* why) {
    const uint32_t src = Source();
    if (!src || !SwingComp(src)) { Log("%s: rope template not available (source %08X)", why, src); return false; }
    const uint32_t c = Instantiate(src);
    if (!c) { Log("%s: instantiate gave nothing", why); return false; }
    const uint32_t hier = RdOr<uint32_t>(c + 8, 0);
    if (hier) { __try { *(uint32_t*)(hier + kHierKind) = 0; } __except (1) {} }
    const float X[3] = {fy, -fx, 0}, Y[3] = {fx, fy, 0};
    float m[16] = {X[0], X[1], 0, 0, Y[0], Y[1], 0, 0, 0, 0, 1, 0, bot[0], bot[1], bot[2], 1};
    const uint32_t comp = SwingComp(c);
    const float d[3] = {top[0] - bot[0], top[1] - bot[1], top[2] - bot[2]};
    const float rs[4] = {d[0] * X[0] + d[1] * X[1], d[0] * Y[0] + d[1] * Y[1], d[2], 0};   // world -> rope local (rows orthonormal)
    // RelativeRopeStartPosition +0xF0 (local; sub_198F9C0 / sub_1983810 turn it into world with the entity matrix each
    // time, so the rope length is |start - end| live). Written before AddEntity; OnAddToWorld only rewrites +0x100 (end).
    __try { if (comp) memcpy((void*)(comp + 0xF0), rs, 16); } __except (1) { Log("%s: start write failed", why); }
    if (!PlaceMatrix(c, m)) return false;
    if (!AddEntity(c)) { Log("%s: AddEntity failed", why); return false; }
    g_clone = c; g_cloneSrc = src; g_clonePlayer = Player(); g_cloneWorld = World(); g_cloneAt = GetTickCount();
    Log("%s: rope %08X bottom %.2f %.2f %.2f top %.2f %.2f %.2f length %.2f m", why, c, bot[0], bot[1], bot[2], top[0], top[1], top[2],
        sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]));
    LogRope("rope", c);
    return true;
}

// The swing rope a shot at this hit would make (same rules for Fire and the crosshair). false + reason when none.
static bool PlanRope(const float hit[3], const float nrm[3], int type, float bot[3], float* pfx, float* pfy, float top[3], char* why, size_t nw) {
    if (type == 1) { sprintf_s(why, nw, "hit is ground (type 1), nothing to hang from"); return false; }
    float pm[16] = {};
    if (!EntMatrix(Player(), pm)) { sprintf_s(why, nw, "no player"); return false; }
    // top: 5 cm out of the surface; bottom: just ahead of Edward at his feet, facing him toward the anchor
    for (int i = 0; i < 3; ++i) top[i] = hit[i] + nrm[i] * 0.05f;
    float fx = top[0] - pm[12], fy = top[1] - pm[13];
    float fl = sqrtf(fx * fx + fy * fy);
    if (fl < 0.3f) { fx = pm[4]; fy = pm[5]; fl = sqrtf(fx * fx + fy * fy); }
    if (fl < 1e-3f) { sprintf_s(why, nw, "no direction"); return false; }
    fx /= fl; fy /= fl;
    if (top[2] < pm[14] + 1.0f) { sprintf_s(why, nw, "anchor %.2f m above Edward, too low to swing from", top[2] - pm[14]); return false; }
    bot[0] = pm[12] + fx * g_cfg.bottomAhead; bot[1] = pm[13] + fy * g_cfg.bottomAhead; bot[2] = pm[14];
    const float dx = top[0] - bot[0], dy = top[1] - bot[1], dz = top[2] - bot[2], len = sqrtf(dx * dx + dy * dy + dz * dz);
    if (len > g_cfg.maxLen) { sprintf_s(why, nw, "rope would be %.1f m (max %.0f)", len, g_cfg.maxLen); return false; }
    if (len < g_cfg.minLen) { sprintf_s(why, nw, "rope would be %.1f m (min %.1f)", len, g_cfg.minLen); return false; }
    *pfx = fx; *pfy = fy; return true;
}
// Throw animation [V aw_game.cpp CallPlayAlias, live PASS in the weapons build: alias 8176F2F4 played on screen]:
// ActionComponent = 0x5200C0 thiscall(player entity, *(ci*)0x0278480C); 0x6625D0 thiscall(comp, alias, 0x0B, 0, 0xFFFF, 3),
// retn 14h -> play-by-alias 0x65DCB0. Alias names from AC4Weapons_names.tsv: 97FA5D92 = HumanGround_ChainBlade
// xx_chain_throw_front_center_a (the rope dart is the "chain" in this block). Which clip looks right is [U] until seen.
static float g_pendHit[3], g_pendNrm[3]; static int g_pendType = 0; static DWORD g_pendAt = 0; static bool g_pending = false;
static uint32_t g_seqAlias[8]; static int g_seqMs[8], g_seqN = 0;   // [Throw] Sequence: alias@ms, ... (ms from the release)
static int g_seqNext = 99; static DWORD g_seqT0 = 0;   // 99 = idle (run 11: 0 played the throw while the game loaded)
static int PlayAlias(uint32_t alias) {
    const uint32_t p = Player();
    uint32_t comp = 0; int r = -99;
    __try {
        comp = ((uint32_t(__fastcall*)(uint32_t, void*, uint32_t))0x005200C0)(p, nullptr, *(uint32_t*)0x0278480C);
        if (comp) r = ((int(__fastcall*)(uint32_t, void*, uint32_t, int, int, int, int))0x006625D0)(comp, nullptr, alias, g_cfg.throwFlags, 0, *(uint16_t*)0x01E5A380, 3);
    } __except (Fatal("throw animation", GetExceptionInformation())) {}
    Log("throw: alias %08X flags %X on action comp %08X -> %d", alias, g_cfg.throwFlags, comp, r);
    return comp ? 1 : 0;   // the return value is 0 even when the clip plays (run 8: throw seen on screen, result 0)
}
static bool PlayThrow() {
    const int st = PlayerState();
    if (st == 41 || st == 9) { Log("throw: player state %d (rope/beam) - no throw animation", st); return false; }
    if (!g_seqN) return false;
    g_seqT0 = GetTickCount(); g_seqNext = 0;
    Log("throw: sequence of %d from player state %d, rope in %d ms", g_seqN, st, g_cfg.throwDelay);
    return true;
}
// Clip progress [V decompile]: anim = 0x5FC110(*(human+0x108)) (the object 0x1811BE0 plays on); 0x667170 thiscall
// (anim, 0, 0) -> double = layer-0 track ratio (0x1814050 compares it with FightSettings OpenDefenseOpenWindowRatio).
static float ClipProgress() {
    float r = -1;
    __try {
        const uint32_t a = g_playerHuman ? *(uint32_t*)(g_playerHuman + 0x108) : 0;
        const uint32_t anim = a ? ((uint32_t(__fastcall*)(uint32_t, void*))0x005FC110)(a, nullptr) : 0;
        if (anim) r = (float)((double(__fastcall*)(uint32_t, void*, int, int))0x00667170)(anim, nullptr, 0, 0);
    } __except (1) { r = -2; }
    return r;
}
// Steps with a time (alias@ms) start at that time after release. Steps written alias@auto start when the clip before
// has played to [Throw] EndRatio, or has stopped moving for StallMs (the throw clip holds its pose there), or after 3 s.
static float g_lastProg = -1; static DWORD g_stepAt = 0, g_progMoved = 0;
static void ThrowSeq() {   // pump
    if (g_seqNext >= g_seqN || !g_seqT0) return;
    const DWORD now = GetTickCount();
    if (g_seqNext > 0 && g_seqMs[g_seqNext] < 0) {   // auto step: watch the previous clip
        const float pr = ClipProgress();
        if (pr != g_lastProg) { g_progMoved = now; }
        static DWORD s_lastLog = 0;
        if (now - s_lastLog >= 100) { s_lastLog = now; Log("throw: step %d clip progress %.3f (%d ms in)", g_seqNext - 1, pr, (int)(now - g_stepAt)); }
        const bool end = pr >= g_cfg.endRatio, stall = now - g_progMoved >= (DWORD)g_cfg.stallMs && now - g_stepAt >= 150, late = now - g_stepAt >= 3000;
        g_lastProg = pr;
        if (!end && !stall && !late) return;
        Log("throw: step %d ends (%s, progress %.3f)", g_seqNext - 1, end ? "played to the end ratio" : stall ? "stopped moving" : "3 s", pr);
    } else if ((int)(now - (g_seqT0 + (DWORD)(g_seqMs[g_seqNext] < 0 ? 0 : g_seqMs[g_seqNext]))) < 0) return;
    const int st = PlayerState();
    if (g_seqNext > 0 && (st == 41 || st == 9)) { Log("throw: player in state %d - rest of the sequence skipped", st); g_seqNext = g_seqN; return; }
    PlayAlias(g_seqAlias[g_seqNext++]);
    g_stepAt = g_progMoved = now; g_lastProg = -1;
}
static float g_dragA[3] = {}, g_dragAN[3] = {}; static bool g_dragOk = false;
static bool DartReady(const char* what) {
    if (!g_cfg.requireDart) return true;
    const int eq = SelectedEquipment(g_playerHuman);
    if (eq == 4) return true;
    Log("%s: the rope dart is not the selected tool (equipment %d) - nothing", what, eq);
    return false;
}
static void AimStart() {   // the first point of a possible drag: where the aim is when the key goes down
    if (!DartReady("aim")) { g_dragOk = false; return; }
    float d = 0; int t = 0;
    g_dragOk = AimPoint(g_dragA, g_dragAN, &d, &t, true);
    if (g_dragOk) Log("aim: drag start %.2f %.2f %.2f", g_dragA[0], g_dragA[1], g_dragA[2]);
    if (g_cfg.beamOn) BeamSource(true);   // build the beam template on first use
}
static void Fire() {
    if (!DartReady("fire")) return;
    float hit[3], nrm[3], dist = 0; int type = 0;
    if (!AimPoint(hit, nrm, &dist, &type, true)) { Log("fire: nothing to attach to - no rope"); return; }
    if (g_dragOk && g_cfg.beamOn) {
        const float dx = hit[0] - g_dragA[0], dy = hit[1] - g_dragA[1], dz = hit[2] - g_dragA[2], dd = sqrtf(dx * dx + dy * dy + dz * dz);
        if (dd >= g_cfg.dragMin) {   // dragged: a beam from the first point to this one, both 5 cm out of their surfaces
            g_dragOk = false;
            if (dd < g_cfg.beamMin || dd > g_cfg.beamMax) { Log("beam: %.1f m (allowed %.0f..%.0f) - no beam", dd, g_cfg.beamMin, g_cfg.beamMax); return; }
            const float a[3] = {g_dragA[0] + g_dragAN[0] * 0.05f, g_dragA[1] + g_dragAN[1] * 0.05f, g_dragA[2] + g_dragAN[2] * 0.05f};
            const float b[3] = {hit[0] + nrm[0] * 0.05f, hit[1] + nrm[1] * 0.05f, hit[2] + nrm[2] * 0.05f};
            if (g_beam) RemoveBeam("replaced by a new beam");
            BuildBeam(a, b);
            return;
        }
    }
    g_dragOk = false;
    float bot[3], top[3], fx, fy; char why[96];
    if (!PlanRope(hit, nrm, type, bot, &fx, &fy, top, why, sizeof why)) { Log("fire: %s - no rope", why); return; }
    if (g_cfg.throwAlias && PlayThrow()) {   // the rope appears when the dart would land; planned again then (Edward may move)
        memcpy(g_pendHit, hit, 12); memcpy(g_pendNrm, nrm, 12); g_pendType = type; g_pendAt = GetTickCount() + (DWORD)g_cfg.throwDelay;
        g_pending = true;
        return;
    }
    if (g_clone) RemoveClone("replaced by a new shot");
    BuildRope(bot, fx, fy, top, "fire");
}
static void PendingRope() {   // pump: the throw has reached the release point
    if (!g_pending || (int)(GetTickCount() - g_pendAt) < 0) return;
    g_pending = false;
    float bot[3], top[3], fx, fy; char why[96];
    if (!PlanRope(g_pendHit, g_pendNrm, g_pendType, bot, &fx, &fy, top, why, sizeof why)) { Log("throw: %s after the throw - no rope", why); return; }
    if (g_clone) RemoveClone("replaced by a new shot");
    BuildRope(bot, fx, fy, top, "throw");
}

// The terms of the game's ground grab test for our copy (sub_198F9C0) and whether the copy is in the world's swing rope
// list (sub_1B2AEC0(world) cdecl -> manager, list +0x88, u16 count +0x8E; filled by SwingRopeComponent OnAddToWorld
// sub_19897A0 -> sub_1B3EE00). Reads only.
static void GrabCheck() {
    const uint32_t c = SwingComp(g_clone), p = Player();
    float rm[16] = {}, pm[16] = {};
    if (!c || !EntMatrix(g_clone, rm) || !EntMatrix(p, pm)) return;
    const float dx = pm[12] - rm[12], dy = pm[13] - rm[13], dz = pm[14] - rm[14];
    const float dist = sqrtf(dx * dx + dy * dy + dz * dz), dot = pm[4] * rm[4] + pm[5] * rm[5] + pm[6] * rm[6];
    const uint32_t world = RdOr<uint32_t>(g_clone + 0x5C, 0);
    uint32_t mgr = 0; int listed = -1, n = -1;
    __try { mgr = world ? ((uint32_t(__cdecl*)(uint32_t))0x01B2AEC0)(world) : 0; } __except (1) { mgr = 0; }
    if (mgr) {
        const uint32_t arr = RdOr<uint32_t>(mgr + 0x88, 0); n = RdOr<uint16_t>(mgr + 0x8E, 0); listed = 0;
        for (int i = 0; i < n && i < 4096; ++i) if (RdOr<uint32_t>(arr + 4u * i, 0) == c) { listed = 1; break; }
    }
    const uint32_t flags = RdOr<uint32_t>(c + 4, 0), inUse = RdOr<uint32_t>(c + 0xB8, 0xFFFFFFFF);
    Log("grab: dist %.2f (need <= 0.60) facing %.2f (need >= 0.71) inUse %08X (need 0) enabled %d | world %08X list %08X: %s of %d",
        dist, dot, inUse, (flags & 0x4000000) ? 1 : 0, world, mgr, listed == 1 ? "LISTED" : listed == 0 ? "not listed" : "?", n);
}

static void Watch() {
    const DWORD now = GetTickCount();
    if (g_pendingUntil && !g_clone) {
        if ((int)(g_pendingUntil - now) < 0) { g_pendingUntil = 0; Log("spawn: source still not loaded after 30 s - given up"); }
        else if (HcObject(g_srcRef)) { Log("spawn: source loaded - spawning now"); Spawn(); }
    }
    { static int s_eq = -2; const int eq = SelectedEquipment(g_playerHuman); if (eq != s_eq) { Log("selected tool (equipment) %d -> %d%s", s_eq, eq, eq == 4 ? " (rope dart)" : ""); s_eq = eq; } }
    const int st = PlayerState();
    if (st != g_lastState) { Log("player state %d -> %d%s", g_lastState, st, st == 41 ? " (Rope)" : st == 9 ? " (Beaming)" : ""); g_lastState = st; }
    if (g_beam) {
        if (Player() != g_beamPlayer) { Log("beam left to the world (player changed)"); g_beam = 0; }
        else if (BeamSrcNow() != g_beamSrc) RemoveBeam("source rope unloaded");
        else if (g_cfg.beamLife > 0 && now - g_beamAt > (DWORD)g_cfg.beamLife * 1000) RemoveBeam("lifetime");
    }
    if (!g_clone) return;
    // the clone shares sub-objects with its source (co-op fast-travel-crash-2026-11-26): it goes before its source does
    if (Player() != g_clonePlayer) {
        // run 11: leaving a memory (world teardown) + RemoveEntity -> crash (AV at 0xC0). While the world is going away
        // or the player is gone, the world owns the rope's removal: forget it. Same world, new player = remove it.
        // The world pointer may not change on a memory exit, so this is not tested: the rope is always forgotten here
        // (a same-world character swap leaves one rope behind; it is not freed by us).
        Log("clone %08X left to the world (player %08X -> %08X, world %08X -> %08X)", g_clone, g_clonePlayer, Player(), g_cloneWorld, World());
        g_clone = 0; g_cloneSrc = 0; g_clonePlayer = 0; return;
    }
    if (HcObject(g_srcRef) != g_cloneSrc) { RemoveClone("source rope unloaded"); return; }
    if (g_cfg.lifeSec > 0 && now - g_cloneAt > (DWORD)g_cfg.lifeSec * 1000) { RemoveClone("lifetime"); return; }
    if (now - g_lastWatch > 1000) { g_lastWatch = now; LogRope("clone", g_clone); GrabCheck(); }
}

// ---------------------------------------------------------------- game-thread pump (Human update site, as AC4Weapons)
static volatile LONG g_inTick = 0;
namespace rhud { extern volatile LONG g_state; extern volatile DWORD g_tick; struct Cfg { int enabled; float size; }; extern Cfg cfg; void Start(); }

static volatile DWORD g_lastResolve = 0;
constexpr uintptr_t kGetHuman = 0x013905A0;
static uint32_t GetHuman(uint32_t e) { __try { return e ? ((uint32_t(__cdecl*)(uint32_t))kGetHuman)(e) : 0; } __except (1) { return 0; } }

extern "C" void __cdecl Pump(uint32_t human) {
    const DWORD now = GetTickCount();
    if (human != g_playerHuman) {   // only inside the player's own Human update (the site runs on several threads)
        if (now - g_lastResolve < 250) return;
        g_lastResolve = now;
        g_playerHuman = GetHuman(Player());
        if (human != g_playerHuman) return;
    }
    if (InterlockedCompareExchange(&g_inTick, 1, 0) != 0) return;
    __try {
        if (InterlockedExchange(&g_wantStatus, 0)) Status();
        if (InterlockedExchange(&g_wantSpawn, 0)) Spawn();
        if (InterlockedExchange(&g_wantAimStart, 0)) AimStart();
        if (InterlockedExchange(&g_wantFire, 0)) Fire();
        ThrowSeq();
        PendingRope();
        if (g_aiming) {   // while the aim key is held: the aim point, twice a second
            static DWORD s_lastAim = 0;
            if (GetTickCount() - s_lastAim > 500) { s_lastAim = GetTickCount(); float h[3], n[3], d; int t; AimPoint(h, n, &d, &t, true); }
        }
        {   // crosshair: 1 = rope dart selected, no rope here; 2 = a shot now makes a rope (10 checks a second)
            static DWORD s_lastHud = 0;
            if (now - s_lastHud >= 100) {
                s_lastHud = now;
                int st = 0;
                if (!g_cfg.requireDart || SelectedEquipment(g_playerHuman) == 4) {
                    st = 1;
                    float h[3], n[3], d, bot[3], top[3], fx, fy; int t; char why[96];
                    if (AimPoint(h, n, &d, &t, false) && PlanRope(h, n, t, bot, &fx, &fy, top, why, sizeof why)) st = 2;
                }
                rhud::g_state = st;
            }
            rhud::g_tick = now;
        }
        Watch();
    } __except (1) { Log("exception 0x%08X in the pump", GetExceptionCode()); }
    InterlockedExchange(&g_inTick, 0);
}

static uintptr_t g_back = 0;
__declspec(naked) static void PumpDetour() {   // site bytes intact: run the stolen mov ecx,[esi+108h] ourselves
    __asm {
        pushad
        pushfd
        push esi
        call Pump
        add esp, 4
        popfd
        popad
        mov ecx, [esi + 108h]
        jmp dword ptr [g_back]
    }
}
__declspec(naked) static void PumpDetourChain() {   // another mod's jmp is there: it runs the stolen mov
    __asm {
        pushad
        pushfd
        push esi
        call Pump
        add esp, 4
        popfd
        popad
        jmp dword ptr [g_back]
    }
}
static bool InstallPump() {
    constexpr uintptr_t kSite = 0x016FAACD;
    static const uint8_t kExpect[6] = {0x8B, 0x8E, 0x08, 0x01, 0x00, 0x00};
    uint8_t cur[6] = {};
    __try { memcpy(cur, (void*)kSite, 6); } __except (1) { return false; }
    void* detour = nullptr;
    if (!memcmp(cur, kExpect, 6)) { g_back = kSite + 6; detour = (void*)&PumpDetour; }
    else if (cur[0] == 0xE9) { g_back = kSite + 5 + *(int32_t*)(cur + 1); detour = (void*)&PumpDetourChain; Log("pump: chaining onto the jmp already at the site (-> %08X)", (unsigned)g_back); }
    else return false;
    DWORD old;
    VirtualProtect((void*)kSite, 6, PAGE_EXECUTE_READWRITE, &old);
    uint8_t* p = (uint8_t*)kSite;
    *(int32_t*)(p + 1) = (int32_t)((uintptr_t)detour - (kSite + 5)); p[0] = 0xE9;
    if (detour == (void*)&PumpDetour) p[5] = 0x90;
    VirtualProtect((void*)kSite, 6, old, &old);
    FlushInstructionCache(GetCurrentProcess(), (void*)kSite, 6);
    Log("pump installed at 0x016FAACD");
    return true;
}

// ---------------------------------------------------------------- keys
static bool GameFocused() {
    HWND f = GetForegroundWindow(); DWORD pid = 0;
    if (f) GetWindowThreadProcessId(f, &pid);
    return pid == GetCurrentProcessId();
}
static bool Pressed(int vk, bool* was) {
    const bool mod = (GetAsyncKeyState(VK_CONTROL) | GetAsyncKeyState(VK_MENU) | GetAsyncKeyState(VK_SHIFT)) & 0x8000;
    const bool down = vk && !mod && (GetAsyncKeyState(vk) & 0x8000);
    const bool edge = down && !*was; *was = down; return edge;
}
// Controller: XInput (the game's own xinput1_3.dll, loaded dynamically). [Keys] PadAim = XINPUT_GAMEPAD button mask;
// every bit in it must be held (a combo such as LB+DPadUp = 0x0101). Held = aim, released = fire, as G.
// Triggers have no button bit: 0x10000 = LT, 0x20000 = RT (pressed past 30/255). 0 = no controller button.
typedef struct { DWORD pkt; WORD buttons; BYTE lt, rt; SHORT lx, ly, rx, ry; } PadState;
typedef DWORD(WINAPI* XInputGetState_t)(DWORD, PadState*);
static XInputGetState_t g_xget = nullptr;
static bool PadHeld(uint32_t mask) {
    if (!mask) return false;
    if (!g_xget) {
        static DWORD s_try = 0; if (GetTickCount() - s_try < 2000) return false; s_try = GetTickCount();
        const char* dlls[] = {"xinput1_3.dll", "xinput1_4.dll", "xinput9_1_0.dll"};
        for (const char* d : dlls) { HMODULE m = GetModuleHandleA(d); if (!m) m = LoadLibraryA(d); if (m && (g_xget = (XInputGetState_t)GetProcAddress(m, "XInputGetState")) != nullptr) { Log("pad: XInput from %s", d); break; } }
        if (!g_xget) return false;
    }
    for (DWORD i = 0; i < 4; ++i) {
        PadState st{};
        if (g_xget(i, &st) != 0) continue;
        uint32_t held = st.buttons;
        if (st.lt > 30) held |= 0x10000;
        if (st.rt > 30) held |= 0x20000;
        if ((held & mask) == mask) return true;
    }
    return false;
}
static DWORD WINAPI Boot(LPVOID) {
    bool ok = false;
    for (int i = 0; i < 600 && !ok; ++i) { ok = InstallPump(); if (!ok) Sleep(100); }
    if (!ok) { Log("pump: site bytes unknown - mod off"); return 0; }
    rhud::cfg.enabled = IniI("Crosshair", "Enabled", 1); rhud::cfg.size = IniF("Crosshair", "Size", 1.0f);
    if (rhud::cfg.enabled) rhud::Start();
    bool w[2] = {};
    for (;;) {
        Sleep(20);
        if (!GameFocused()) continue;
        if (Pressed(g_cfg.keySpawn, &w[0])) { Log("key: spawn/remove"); InterlockedExchange(&g_wantSpawn, 1); }
        {   // aim key: held = aiming (logged), released = fire
            const bool down = (g_cfg.keyAim && (GetAsyncKeyState(g_cfg.keyAim) & 0x8000)) || PadHeld(g_cfg.padAim);
            static bool was = false;
            if (down && !was) { Log("key: aim"); InterlockedExchange(&g_aiming, 1); InterlockedExchange(&g_wantAimStart, 1); }
            if (!down && was) { Log("key: fire"); InterlockedExchange(&g_aiming, 0); InterlockedExchange(&g_wantFire, 1); }
            was = down;
        }
        if (Pressed(g_cfg.keyStatus, &w[1])) { Log("key: status"); InterlockedExchange(&g_wantStatus, 1); }
    }
}

BOOL APIENTRY DllMain(HMODULE m, DWORD reason, LPVOID) {
    if (reason != DLL_PROCESS_ATTACH) return TRUE;
    DisableThreadLibraryCalls(m);
    g_t0 = GetTickCount();
    GetModuleFileNameA(m, g_dir, MAX_PATH);
    if (char* s = strrchr(g_dir, '\\')) s[1] = 0;
    sprintf_s(g_ini, "%sAC4Rope.ini", g_dir);
    sprintf_s(g_log, "%sAC4Rope.log", g_dir);
    InitializeCriticalSection(&g_logCs);
    { FILE* f = nullptr; if (fopen_s(&f, g_log, "w") == 0 && f) { fputs("AC4Rope loaded\n", f); fclose(f); } }
    char exe[MAX_PATH]; GetModuleFileNameA(nullptr, exe, MAX_PATH);
    const char* base = strrchr(exe, '\\'); base = base ? base + 1 : exe;
    if (_stricmp(base, "AC4BFSP.exe") != 0) { Log("not AC4BFSP.exe - off"); return TRUE; }
    if (!IniI("General", "Enabled", 1)) { Log("disabled in ini"); return TRUE; }
    g_cfg.keySpawn = IniI("Keys", "Spawn", 'U');
    g_cfg.keyStatus = IniI("Keys", "Status", 'Y');
    g_cfg.ropeIndex = IniI("Test", "Rope", 1);
    {   // default: Jackdaw swing rope _01 (object 0x8329D7BBB) from datafile SHP_BRG_Jackdaw 0x3BDBCBAD1
        char b[64];
        GetPrivateProfileStringA("Source", "Object", "0x8329D7BBB", b, sizeof b, g_ini); g_cfg.objId = _strtoui64(b, 0, 0);
        GetPrivateProfileStringA("Source", "Datafile", "0x3BDBCBAD1", b, sizeof b, g_ini); g_cfg.fileId = _strtoui64(b, 0, 0);
        g_cfg.loadAsk = IniI("Source", "LoadAsk", 1);
        Log("ini: source object %llX datafile %llX loadAsk %d", (unsigned long long)g_cfg.objId, (unsigned long long)g_cfg.fileId, g_cfg.loadAsk);
    }
    g_cfg.lifeSec = IniI("Test", "LifeSeconds", 120);
    g_cfg.fwd = IniF("Test", "Forward", 1.5f);
    g_cfg.up = IniF("Test", "Up", 0.0f);
    g_cfg.side = IniF("Test", "Side", 0.0f);
    g_cfg.keyAim = IniI("Keys", "Aim", 'G');
    g_cfg.aimRange = IniF("Aim", "Range", 40.0f);
    g_cfg.maxLen = IniF("Aim", "MaxRopeLength", 25.0f);
    g_cfg.minLen = IniF("Aim", "MinRopeLength", 2.0f);
    g_cfg.bottomAhead = IniF("Aim", "BottomAhead", 0.3f);
    g_cfg.layer = IniI("Aim", "Layer", 11);
    g_cfg.dragMin = IniF("Beam", "DragMin", 3.0f);
    g_cfg.beamMin = IniF("Beam", "MinLength", 3.0f);
    g_cfg.beamMax = IniF("Beam", "MaxLength", 25.0f);
    g_cfg.beamY0 = IniF("Beam", "LocalStartY", -5.696f);
    g_cfg.beamY1 = IniF("Beam", "LocalEndY", 4.739f);
    g_cfg.beamZ = IniF("Beam", "LocalTopZ", 0.0f);
    g_cfg.stretch = IniI("Beam", "Stretch", 1);
    g_cfg.beamOn = IniI("Beam", "Enabled", 0);
    g_cfg.requireDart = IniI("Aim", "RequireRopeDart", 1);
    { char b[32]; GetPrivateProfileStringA("Keys", "PadAim", "0x0300", b, sizeof b, g_ini); g_cfg.padAim = strtoul(b, nullptr, 0); Log("ini: pad aim mask %X", g_cfg.padAim); }
    {   // Sequence = alias@ms,alias@ms,... (old single Alias= still read when there is no Sequence)
        char b[256], key[16]; sprintf_s(key, "Sequence%d", IniI("Throw", "Style", 1));
        GetPrivateProfileStringA("Throw", key, "", b, sizeof b, g_ini);
        if (!b[0]) GetPrivateProfileStringA("Throw", "Sequence", "", b, sizeof b, g_ini);
        if (!b[0]) { char a[32]; GetPrivateProfileStringA("Throw", "Alias", "0x97FA5D92", a, sizeof a, g_ini); sprintf_s(b, "%s@0", a); }
        g_seqN = 0;
        for (char* t = strtok(b, ", "); t && g_seqN < 8; t = strtok(nullptr, ", ")) {
            char* at = strchr(t, '@'); const uint32_t al = strtoul(t, nullptr, 0);
            if (!al) continue;
            g_seqAlias[g_seqN] = al; g_seqMs[g_seqN] = !at ? 0 : _stricmp(at + 1, "auto") == 0 ? -1 : atoi(at + 1); ++g_seqN;
        }
        g_cfg.throwAlias = g_seqN ? g_seqAlias[0] : 0;
        Log("ini: throw sequence %d steps, first %08X", g_seqN, g_cfg.throwAlias);
    }
    g_cfg.throwDelay = IniI("Throw", "RopeDelayMs", 350);
    g_cfg.throwFlags = IniI("Throw", "Flags", 0);
    g_cfg.endRatio = IniF("Throw", "EndRatio", 0.97f); g_cfg.stallMs = IniI("Throw", "StallMs", 120);
    g_cfg.beamLife = IniI("Beam", "LifeSeconds", 600);
    {
        static const char* kDefObj[4] = {"0x6B02500B7", "0x74A7BD88F", "0x756EDECC2", ""};
        static const char* kDefFile[4] = {"0x29816F506", "0x60B30A51F", "0x5F7888DEF", ""};
        g_cfg.nBeamSrc = 0;
        for (int i = 0; i < 4; ++i) {
            char k1[16], k2[16], v1[64], v2[64];
            sprintf_s(k1, "Object%d", i + 1); sprintf_s(k2, "Datafile%d", i + 1);
            GetPrivateProfileStringA("Beam", k1, kDefObj[i], v1, sizeof v1, g_ini);
            GetPrivateProfileStringA("Beam", k2, kDefFile[i], v2, sizeof v2, g_ini);
            const uint64_t o = _strtoui64(v1, nullptr, 0), f = _strtoui64(v2, nullptr, 0);
            if (o && f) { g_cfg.beamObj[g_cfg.nBeamSrc] = o; g_cfg.beamFile[g_cfg.nBeamSrc] = f; ++g_cfg.nBeamSrc; }
        }
    }
    Log("ini: beam drag %.1f m, length %.0f..%.0f m, local y %.3f..%.3f, stretch %d, %d sources", g_cfg.dragMin, g_cfg.beamMin, g_cfg.beamMax,
        g_cfg.beamY0, g_cfg.beamY1, g_cfg.stretch, g_cfg.nBeamSrc);
    Log("ini: aim key %02X range %.0f m rope %.1f..%.0f m bottom %.1f m ahead layer %d", g_cfg.keyAim, g_cfg.aimRange, g_cfg.minLen,
        g_cfg.maxLen, g_cfg.bottomAhead, g_cfg.layer);
    Log("ini: spawn key %02X status key %02X rope %d life %d s, top at fwd %.1f up %.1f side %.1f", g_cfg.keySpawn, g_cfg.keyStatus,
        g_cfg.ropeIndex, g_cfg.lifeSec, g_cfg.fwd, g_cfg.up, g_cfg.side);
    CreateThread(nullptr, 0, Boot, nullptr, 0, nullptr);
    return TRUE;
}
