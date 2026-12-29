#include <array>
// AC4MapCreator.asi - the map creator inside the game.
//
// The pause menu (menuPausePastRoot, patched by tools/packui.py) has a "map creator" entry built with
// MenuBuilder.createSenderItem(name, "ac4map_open"): pressing it runs Scimitar.send -> fscommand2("Send", id).
// The game hands such commands to the menu component's handler; the shared base is sub_803E50 (AC4BFSP.exe 1.08,
// IDA 2026-12-17): thiscall(this, int* out, int, int count (low word), wchar_t** args, int), retn 14h; args[0] is the
// command id, compared with wcscmp ("requestData", "TransitionSupport", "ExecuteMenuCommand" ...).
// This plugin hooks it and takes the ids that start with "ac4map_".
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>
#include <math.h>
#include <string>
#include <vector>
#include <map>
#include <set>
#include <algorithm>
#define IM_COL32_(r, g, b) ((unsigned)(r) | (unsigned)(g) << 8 | (unsigned)(b) << 16)   // rgb, alpha added when drawn
#include <tlhelp32.h>

#include "editor_view.h"
#include "editor_flow.h"
#include "editor_names.h"
#include "maps.h"
#include "snap.h"
EditorView g_view{};
void OverlayStart();
void OverlayLookNames(const char* const* names, int n);   // the materials, by our words for them (overlay.cpp Look)
void OverlayShot(const char* path);
void OverlayCleanShot(const char* path);
static CRITICAL_SECTION g_viewCs;
#include "log.h"
static void Log(const char* fmt, ...) {
    char b[2048]; va_list a; va_start(a, fmt); const int n = _vscprintf(fmt, a); va_end(a);
    va_start(a, fmt);
    if (n < (int)sizeof b) { vsnprintf(b, sizeof b, fmt, a); LogLine(b); } else { std::string t((size_t)n + 1, 0); vsnprintf(&t[0], t.size(), fmt, a); t.resize(n); LogLine(t.c_str()); }
    va_end(a);
}
void OverlayLog(const char* fmt, ...) { char b[512]; va_list ap; va_start(ap, fmt); _vsnprintf_s(b, _TRUNCATE, fmt, ap); va_end(ap); Log("%s", b); }
static bool BytesAre(uintptr_t a, const uint8_t* b, size_t n) { __try { return !memcmp((void*)a, b, n); } __except (1) { return false; } }

constexpr uintptr_t kMenuCmd = 0x803E50;
using MenuCmdFn = int*(__fastcall*)(void* self, void* edx, int* out, int a3, int count, wchar_t** args, int a6);
static MenuCmdFn g_menuCmdOrig;
static volatile LONG g_logAll = 0;
static char g_work[MAX_PATH];
// The two apps (2026-12-18): the Map Creator works on the own map (maps\creator\, mod MapCreatorMap, world = the own map);
// the Map Editor works on the live world Edward is in (maps\editor\CaribbeanSea\, mod MapEditorWorld). Chosen when the
// editor first opens in a session, by the world it opens in.
static char g_proj[MAX_PATH], g_mod[64] = "MapCreatorMap"; static int g_app = -1;   // -1 not chosen, 0 editor, 1 creator
static const uint64_t kOwnWorld = 0x2D20B3F001ull;
static MapStore g_maps; static std::string g_loaded = "creator";   // maps.h; g_loaded: the own map this run of the game has
static DWORD g_startTick = GetTickCount();   // <game>\MapCreator\ : the working files of the map being made

// World::GetCurrentWorld 0x54D4D0 (cdecl, null while loading), World::GetPlayer 0x70E810 (thiscall world);
// entity world matrix at +0x10, translation row at +0x40, forward row at +0x10 (AC4-SDK pilot.cpp / object-spawning.md).
static bool PlayerPos(float p[4]) {
    __try {
        void* w = ((void*(__cdecl*)())0x54D4D0)();
        if (!w) return false;
        uint8_t* e = ((uint8_t*(__thiscall*)(void*))0x70E810)(w);
        if (!e) return false;
        const float* m = (const float*)(e + 0x10);
        p[0] = m[12]; p[1] = m[13]; p[2] = m[14];
        p[3] = atan2f(m[1], m[0]) * 57.29578f;
        return true;
    } __except (1) { return false; }
}

// While the pause menu is up GetPlayer returns null (in game 2026-12-17), so a worker keeps the last position seen.
static float g_last[4]; static volatile LONG g_haveLast = 0;
static DWORD WINAPI Watch(LPVOID) {
    for (;;) { float p[4]; if (PlayerPos(p)) { memcpy(g_last, p, sizeof p); InterlockedExchange(&g_haveLast, 1); } Sleep(200); }
}
static bool LastPos(float p[4]) {
    if (PlayerPos(p)) return true;
    if (!g_haveLast) return false;
    memcpy(p, g_last, sizeof g_last); return true;
}

struct Quat { float x, y, z, w; };
static Quat QMul(const Quat& a, const Quat& b) {
    return { a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y, a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
             a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w, a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z };
}
static void QRot(const Quat& q, const float v[3], float o[3]) {
    const Quat p{ v[0], v[1], v[2], 0 }, c{ -q.x, -q.y, -q.z, q.w }, r = QMul(QMul(q, p), c);
    o[0] = r.x; o[1] = r.y; o[2] = r.z;
}
static Quat QAxis(float ax, float ay, float az, float ang) { const float s = sinf(ang * 0.5f); return { ax * s, ay * s, az * s, cosf(ang * 0.5f) }; }

struct EdCam { volatile LONG on; bool init; float pos[3]; Quat base; float yaw, pitch; int fwdAxis; float fwdSign; LARGE_INTEGER last; };
static EdCam g_cam{};

static void HookPad();
static int g_undoN = 1, g_stroke = 0, g_sessionStroke = 0; static DWORD g_olderAsk;
// Anything that changes the map bumps g_editGen; a save remembers the value it wrote (g_savedGen), so the panel can say
// "unsaved changes". Toasts: one short line on screen for 2.5 s after an action (game thread only).
static volatile LONG g_editGen, g_savedGen, g_saveGen;
static void Edited() { InterlockedIncrement(&g_editGen); }
static char g_toast[sizeof EditorView::toast]; static DWORD g_toastAt; static bool g_toastBad;
static void Toast(bool bad, const char* fmt, ...) { va_list a; va_start(a, fmt); _vsnprintf_s(g_toast, _TRUNCATE, fmt, a); va_end(a);   // cut, not checked: vsprintf_s ends the game on a line that is too long (a map's name, a file's name)
    g_toastAt = GetTickCount(); g_toastBad = bad; Log("toast: %s", g_toast); }
static float g_dt = 1.0f / 60; static volatile bool g_openFresh;   // set when the editor opens: buttons held then count once released   // seconds since the last editor frame (rates below are per second)
static std::string J(const std::string& v) { std::string o; for (char c : v) { if (c == '"' || c == '\\') o += '\\'; if ((unsigned char)c >= 0x20) o += c; } return o; }
// The map's files are written beside themselves ("<file>.new") and take the old one's place when they are whole, so a crash
// or a full disk in the middle of a write leaves the last good one.
static bool g_writeBad;   // a write failed: FlushFiles says so on screen
static FILE* OpenNew(const char* path, const char* mode = "w") {
    char t[MAX_PATH]; sprintf_s(t, "%s.new", path); FILE* o = nullptr;
    if (fopen_s(&o, t, mode) || !o) { Log("write: cannot open %s", t); g_writeBad = true; return nullptr; }
    return o;
}
static bool CloseNew(FILE* o, const char* path) {
    char t[MAX_PATH]; sprintf_s(t, "%s.new", path); bool ok = !ferror(o); if (fclose(o)) ok = false;
    if (ok && MoveFileExA(t, path, MOVEFILE_REPLACE_EXISTING)) return true;
    Log("write: %s failed (%lu)", path, GetLastError()); DeleteFileA(t); g_writeBad = true; return false;
}
// placed.txt as lines, kept in memory; the n-th line in the placement format (3+ '|') belongs to g_ed.placed[n] (LoadPlaced
// reads them so). A new piece is added to the file at once; other changes are written by FlushFiles (raising a piece used to
// write the whole file every frame). Game thread only.
static std::vector<std::string> g_pl; static char g_plOf[MAX_PATH]; static bool g_plDirty, g_grDirty, g_chDirty;
static std::vector<std::string>& PlacedLines() {
    if (strcmp(g_plOf, g_proj)) {
        strcpy_s(g_plOf, g_proj); g_pl.clear(); g_plDirty = false; char list[MAX_PATH]; sprintf_s(list, "%splaced.txt", g_proj); FILE* f = nullptr;
        if (!fopen_s(&f, list, "r") && f) {
            char line[4096]; bool whole = true;
            while (fgets(line, sizeof line, f)) { if (whole) g_pl.push_back(line); else g_pl.back() += line; whole = strchr(line, '\n') != nullptr; }
            fclose(f); if (!whole) { g_pl.back() += '\n'; g_plDirty = true; }   // cut short by a crash: the next piece must not go on the same line
        }
    }
    return g_pl;
}
static void PlacedChanged() { g_plDirty = true; Edited(); }
static void AppendPlaced(const std::string& line) {
    PlacedLines().push_back(line); Edited(); if (g_plDirty) return;   // the whole file is due anyway
    char list[MAX_PATH]; sprintf_s(list, "%splaced.txt", g_proj); FILE* f = nullptr;
    if (fopen_s(&f, list, "a") || !f) { g_plDirty = true; return; }
    const bool bad = fputs(line.c_str(), f) < 0; if (fclose(f) || bad) g_plDirty = true;
}
static bool WritePlaced() {
    if (!g_plDirty) return true;
    char list[MAX_PATH]; sprintf_s(list, "%splaced.txt", g_plOf); FILE* f = OpenNew(list); if (!f) return false;
    for (auto& l : g_pl) fputs(l.c_str(), f);
    if (!CloseNew(f, list)) return false;
    g_plDirty = false; return true;
}
static bool WriteGround(); static bool WriteChanges(); static bool g_imported, g_projGone;   // g_projGone: the loaded map was deleted, nothing of it is written any more. g_imported: another map was opened from a file: this session's map must not write over it (edits, save)
// "changed" in the map's folder: it has edits the built map lacks (the counts below miss a moved piece or another weather).
static void MarkUnsaved() {
    static LONG seen = -1; static char of[MAX_PATH]; if (g_app < 0) return; if (strcmp(of, g_proj)) { strcpy_s(of, g_proj); seen = -1; }
    const LONG un = g_editGen != g_savedGen; if (un == seen) return; seen = un;
    char f[MAX_PATH]; sprintf_s(f, "%schanged", g_proj); if (!un) return;   // taken away by the save itself (SaveDone)
    FILE* o = nullptr; if (!fopen_s(&o, f, "w") && o) fclose(o);
}
// Once a frame: what changed goes to disk, at most every 0.4 s (now: at once, before something reads the files).
static bool FlushFiles(bool now) {
    static DWORD at, wait = 400; bool ok = true;
    if (g_imported || g_projGone) return true;
    MarkUnsaved();
    if ((g_plDirty || g_grDirty || g_chDirty) && (now || GetTickCount() - at >= wait)) {
        at = GetTickCount(); ok = WritePlaced(); ok = WriteGround() && ok; ok = WriteChanges() && ok; wait = ok ? 400 : 5000;
    }
    if (g_writeBad) { g_writeBad = false; Toast(true, "Could not write the map's files - is the disk full? (trying again)"); }
    return ok;
}
// How many pieces and ground touches, from the start of their lists, the saved map holds (placed_saved.txt, ground_saved.txt);
// g_plSaving / g_grSaving: the same for the save that is running (-1: none). Taking away or bringing back one of them counts.
static LONG g_plSaved, g_plSaving = -1, g_grSaved, g_grSaving = -1;
static void KeepCount(const char* name, LONG n) { char f[MAX_PATH]; sprintf_s(f, "%s%s", g_proj, name); if (FILE* o = OpenNew(f)) { fprintf(o, "%ld\n", n); CloseNew(o, f); } }
static LONG ReadCount(const char* name) { char f[MAX_PATH]; sprintf_s(f, "%s%s", g_proj, name); FILE* i = nullptr; long n = -1; if (!fopen_s(&i, f, "r") && i) { if (fscanf_s(i, "%ld", &n) != 1) n = -1; fclose(i); } return n; }
static LONG Less(LONG n, int at, int k) { return n <= at ? n : n - ((std::min)((int)n, at + k) - at); }
// Something the saved map holds was taken away: the counts alone would call the map saved again, while the game still shows it.
// removed.txt stays until a save that began after it is done (SaveDone), so the next session knows too (CheckUnsaved).
static bool g_goneSaving; static int g_saves;   // taken away while a save runs; saves finished this session
static void Gone() { if (g_plSaving >= 0) g_goneSaving = true; KeepCount("removed.txt", 1); }
static void PiecesGone(int at, int k) { const LONG was = g_plSaved, wasS = g_plSaving; g_plSaved = Less(g_plSaved, at, k); g_plSaving = Less(g_plSaving, at, k); if (g_plSaved != was) KeepCount("placed_saved.txt", g_plSaved); if (g_plSaved != was || g_plSaving != wasS) Gone(); }
static void TouchesGone(int left) { const bool gone = g_grSaved > left || g_grSaving > left; g_grSaving = (std::min)(g_grSaving, (LONG)left); if (g_grSaved > left) { g_grSaved = left; KeepCount("ground_saved.txt", left); } if (gone) Gone(); }
// How much of an app's lists the map loaded in this run of the game holds (a save only comes in at the next start): kept when
// the lists are dropped (ResetSession), for when Edward comes back. -1: as the saved counts say.
static LONG g_runPl[2] = { -1, -1 }, g_runGr[2] = { -1, -1 };
// placed.txt loses its last k lines (an undo).
static std::vector<std::string> g_trimmed;   // the lines the last TrimPlaced took off, oldest first (for redo)
static void TrimPlaced(int k) {
    g_trimmed.clear(); auto& v = PlacedLines();
    // only lines in the placement format count (name|id|x y z yaw|...); an old-format line on the way is dropped too
    for (int u = 0; u < (k > 0 ? k : 1) && !v.empty(); v.pop_back()) if (std::count(v.back().begin(), v.back().end(), '|') >= 3) { ++u; g_trimmed.insert(g_trimmed.begin(), v.back()); }
    PlacedChanged();
}
// A line's first four fields: name | source id | x y z turn-degrees | 16 matrix floats (rows, position last), and the '|' after them.
static std::string PlacedText(const std::string& name, uint64_t id, const float p[3], float yaw, const float m[16]) {
    char t[160]; std::string o = name; sprintf_s(t, "|%llX|%.3f %.3f %.3f %.1f|", (unsigned long long)id, p[0], p[1], p[2], yaw * 57.2958f); o += t;
    for (int k = 0; k < 16; ++k) { sprintf_s(t, k ? " %.6g" : "%.6g", m[k]); o += t; }
    return o + "|";
}
static int PipeLine(const std::vector<std::string>& v, int idx) {
    for (int i = 0, n = 0; i < (int)v.size(); ++i) if (std::count(v[i].begin(), v[i].end(), '|') >= 3) { if (n == idx) return i; ++n; }
    return -1;
}
static volatile LONG g_gPressed, g_gReplay; static int g_gKind, g_gIndex; static bool g_gHeld;
static DWORD g_exCode, g_exAt, g_exRead;
static int ExAt(EXCEPTION_POINTERS* e) { g_exCode = e->ExceptionRecord->ExceptionCode; g_exAt = (DWORD)(uintptr_t)e->ExceptionRecord->ExceptionAddress; g_exRead = e->ExceptionRecord->NumberParameters > 1 ? (DWORD)e->ExceptionRecord->ExceptionInformation[1] : 0; return 1; }
static uint64_t WorldId(void* w);
// The two apps from the pause menu (2026-12-18). Map Editor: opens where Edward is. Map Creator: on the own map it opens
// at once; anywhere else Edward fast-travels there first (FastTravelEntry::Travel 0x01A91BC0 on the manager's entry
// whose target world is the own map, as AC4-SDK v2/engine/travel.cpp: manager *0x04E376F4, u16 count +0xE, handles
// at *(+0x8); entry +0x8 name, +0xC target world handle, +0x10 reference handle; a handle's id at +0xC/+0x10), and
// the editor opens once he has stood there for 15 s.
static volatile LONG g_wantSave;   // 1 save, 2 save and restart: from the menu, or watch.txt "save" / "savereload"
static bool g_importLoad;   // a map file was opened: the next editor frame loads it, saves it (the builder makes it from the untouched land) and restarts the game
static bool g_reloadAfter;   // RB + hold LS: reload the game once the save is done
static bool g_mapsOn, g_mapsOver;   // "My maps" is on the screen (maps_game.inl); g_mapsOver: over the editor, which waits under it
// g_wantApp: 0 the editor here, 1 the own map with the editor, 2 the game's own map, 3 the own map to play, 4 the game's own map with the editor, 5 "My maps"
static volatile LONG g_wantApp = -1; static bool g_arriveOwn; static void* g_arriveFrom; static DWORD g_wantAt; static bool g_openOnArrive; static DWORD g_arriveSince;
static uint64_t HandleId(uint32_t h) { if (!h || h == 0x04DD5F8C) return 0; __try { return ((uint64_t)*(uint32_t*)(h + 0x10) << 32) | *(uint32_t*)(h + 0xC); } __except (1) { return 0; } }
static void* HObj(uint32_t h) { if (!h || h == 0x04DD5F8C) return nullptr; __try { const int* hc = (const int*)(uintptr_t)h; return (void*)(uintptr_t)(hc[0] & (hc[2] >> 31)); } __except (1) { return nullptr; } }
static void* FindOwnMapEntry() {
    __try {
        const uint32_t m = *(uint32_t*)0x04E376F4; if (!m) return nullptr;
        const int n = *(uint16_t*)(m + 0xE); const uint32_t arr = *(uint32_t*)(m + 0x8); if (!arr) return nullptr;
        for (int i = 0; i < n; ++i) {
            const uint32_t e = (uint32_t)(uintptr_t)HObj(((uint32_t*)(uintptr_t)arr)[i]); if (!e || !*(uint32_t*)(e + 0x8)) continue;
            if (HandleId(*(uint32_t*)(e + 0xC)) == kOwnWorld || HandleId(*(uint32_t*)(e + 0x10)) == kOwnWorld) return (void*)(uintptr_t)e;
        }
    } __except (1) {}
    return nullptr;
}
// Which world this is. World +0x20 (WorldId) is not it: that is the object Edward arrived at (0xD01347272 is the sea map's
// CAR_Naval_FastTravel_Havanna; found in the forges 2026-12-22), so one map shows several. The fast travel entries name
// their target world by a handle: the one that leads to w has the world's own id (0 when none does).
static const uint64_t kSeaWorld = 0x373CA8CEEull;   // the world of DataPC_CaribbeanSea.forge
static uint64_t RealWorld(void* w) {
    __try {
        const uint32_t m = *(uint32_t*)0x04E376F4; if (!m || !w) return 0;
        const int n = *(uint16_t*)(m + 0xE); const uint32_t arr = *(uint32_t*)(m + 0x8); if (!arr) return 0;
        for (int i = 0; i < n; ++i) {
            const uint32_t e = (uint32_t)(uintptr_t)HObj(((uint32_t*)(uintptr_t)arr)[i]); if (!e) continue;
            const uint32_t t = *(uint32_t*)(e + 0xC); if (HObj(t) == w) return HandleId(t);
        }
    } __except (1) {}
    return 0;
}
static bool OwnWorld(void* w) {   // by its arrival point, or by the world the way to it leads to
    if (!w) return false; if (WorldId(w) == kOwnWorld) return true;
    void* e = FindOwnMapEntry(); return e && HObj(*(uint32_t*)((uintptr_t)e + 0xC)) == w;
}
// The way back from the own map. Where Edward left from is kept in home.txt (his world and the point he arrived at there);
// without it, or if the game has no such way now, the sea off Havana (this arrival was travelled to 2026-12-17), then Havana.
static void* FindEntry(uint64_t world, uint64_t ref) {   // 0 = any
    __try {
        const uint32_t m = *(uint32_t*)0x04E376F4; if (!m) return nullptr;
        const int n = *(uint16_t*)(m + 0xE); const uint32_t arr = *(uint32_t*)(m + 0x8); if (!arr) return nullptr;
        for (int i = 0; i < n; ++i) {
            const uint32_t e = (uint32_t)(uintptr_t)HObj(((uint32_t*)(uintptr_t)arr)[i]); if (!e || !*(uint32_t*)(e + 0x8)) continue;
            if ((!world || HandleId(*(uint32_t*)(e + 0xC)) == world) && (!ref || HandleId(*(uint32_t*)(e + 0x10)) == ref)) return (void*)(uintptr_t)e;
        }
    } __except (1) {}
    return nullptr;
}
static void KeepHome(void* w) {
    const uint64_t world = RealWorld(w), ref = WorldId(w); if (!world || world == kOwnWorld) return;
    char f[MAX_PATH]; sprintf_s(f, "%shome.txt", g_work); FILE* o = nullptr; if (fopen_s(&o, f, "w") || !o) return;
    fprintf(o, "%llX %llX\n", (unsigned long long)world, (unsigned long long)ref); fclose(o); Log("home: left from world %llX, point %llX", world, ref);
}
static void* FindHomeEntry(bool sea = false) {   // sea: only the open sea, where the editor works
    unsigned long long world = 0, ref = 0; char f[MAX_PATH]; sprintf_s(f, "%shome.txt", g_work); FILE* in = nullptr;
    if (!sea && !fopen_s(&in, f, "r") && in) { if (fscanf_s(in, "%llx %llx", &world, &ref) != 2) world = ref = 0; fclose(in); }
    void* e = world && ref ? FindEntry(world, ref) : nullptr;
    if (!e && !sea && world && world != kSeaWorld && world != kOwnWorld) { e = FindEntry(world, 0); if (e) Log("home: the game has no way to point %llX now, another one of the same place taken", ref); }   // Havana stays Havana
    if (!e) e = FindEntry(0, 0xD01347272ull);
    if (!e && sea) return FindEntry(kSeaWorld, 0);
    if (!e) e = FindEntry(0, 0x99D8D83F6ull);   // MainFastTravel_Havana (entry 0xB1FC945E6)
    if (!e) e = FindEntry(kSeaWorld, 0);
    return e;
}
static bool SafeTravel(void* e, void* w) { __try { ((int(__thiscall*)(void*, void*))0x01A91BC0)(e, w); return true; } __except (ExAt(GetExceptionInformation())) { return false; } }
static void OpenEditor() { HookPad(); g_cam.init = false; g_openFresh = true; InterlockedExchange(&g_cam.on, 1); Log("editor camera on"); }
static void Command(const wchar_t* id) {
    char a[128]; WideCharToMultiByte(CP_UTF8, 0, id, -1, a, sizeof a, nullptr, nullptr);
    // One press can arrive several times (menu key repeat, seen in game 2026-12-17): the same command within 400 ms is one.
    static char lastCmd[128]; static DWORD lastAt;
    const DWORD now = GetTickCount();
    if (!strcmp(a, lastCmd) && now - lastAt < 400) { lastAt = now; return; }
    strcpy_s(lastCmd, a); lastAt = now;
    char list[MAX_PATH]; sprintf_s(list, "%splaced.txt", g_proj);
    if (!strncmp(a, "ac4map_place_", 13)) {
        Log("place %s: the old menu placement is not used any more (open the editor instead)", a + 13);
    } else if (!strcmp(a, "ac4map_undo")) {
        TrimPlaced(g_undoN); g_undoN = 1; Log("undo: from the menu");
    } else if (!strcmp(a, "ac4map_editor") || !strcmp(a, "ac4map_creator")) {
        g_wantAt = GetTickCount(); InterlockedExchange(&g_wantApp, a[7] == 'c' ? 1 : 4); Log("menu: %s chosen", a[7] == 'c' ? "Map Creator" : "Map Editor");
    } else if (!strcmp(a, "ac4map_maps")) {
        g_wantAt = GetTickCount(); InterlockedExchange(&g_wantApp, 5); Log("menu: my maps chosen");
    } else if (!strcmp(a, "ac4map_home")) {
        g_wantAt = GetTickCount(); InterlockedExchange(&g_wantApp, 2); Log("menu: back to the game's map chosen");
    } else if (!strcmp(a, "ac4map_freecam") || !strcmp(a, "ac4map_open")) {
        HookPad(); g_cam.init = false; g_openFresh = true; InterlockedExchange(&g_cam.on, g_cam.on ? 0 : 1);
        Log("editor camera %s", g_cam.on ? "on" : "off");
    } else {
        Log("command %s", a);
    }
}

static int* __fastcall MenuCmdHook(void* self, void* edx, int* out, int a3, int count, wchar_t** args, int a6) {
    const wchar_t* id = nullptr;
    __try { if ((uint16_t)count && args) id = args[0]; } __except (1) { id = nullptr; }
    if (id) {
        __try {
            if (g_logAll) Log("menu command %ls (%u args) from %p", id, (unsigned)(uint16_t)count, self);
            if (!wcsncmp(id, L"ac4map_", 7)) {
                Command(id);
                if (out) *out = 0;
                return out;
            }
        } __except (1) {}
    }
    return g_menuCmdOrig(self, edx, out, a3, count, args, a6);
}

static bool Detour(uintptr_t at, const uint8_t* pro, size_t n, void* hook, void** orig) {
    if (!BytesAre(at, pro, n)) return false;
    uint8_t* tr = (uint8_t*)VirtualAlloc(nullptr, 32, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!tr) return false;
    memcpy(tr, pro, n);
    tr[n] = 0xE9; *(int32_t*)(tr + n + 1) = (int32_t)(at + n - ((uintptr_t)tr + n + 5));
    *orig = tr;
    DWORD old;
    if (!VirtualProtect((void*)at, n, PAGE_EXECUTE_READWRITE, &old)) return false;
    uint8_t* p = (uint8_t*)at;
    p[0] = 0xE9; *(int32_t*)(p + 1) = (int32_t)((uintptr_t)hook - (at + 5));
    for (size_t i = 5; i < n; ++i) p[i] = 0x90;
    VirtualProtect((void*)at, n, old, &old);
    FlushInstructionCache(GetCurrentProcess(), (void*)at, n);
    return true;
}

// ---- editor camera ----------------------------------------------------------------------------------------------
// The render camera (AC4BFSP.exe 1.08, IDA 2026-12-17): sub_413C00 (render frame, from sub_4EE150) blends the active
// camera object (handle *(0x2ABE588+0x4C); object +0x10 position, +0x20 rotation quaternion x,y,z,w, +0x34 fov) with the
// previous one (globals 0x2ABE530/0x2ABE540), then calls sub_40C1E0 (stdcall: position*, quaternion*, fov*; adds camera
// shake) and builds the view from those two vectors (sub_5B9DB0). Found by a write watch on the AC2FreeRoamingCamera
// object (writers sub_41A060 / sub_417650). The editor overrides the two vectors after sub_40C1E0, so only the view
// moves; the game's own camera keeps running underneath.

// The game's pad, through the exe's own XInputGetState import (the test pilot serves its virtual pad there).
using XGetFn = DWORD(WINAPI*)(DWORD, void*);
static XGetFn* g_xgetSlot;   // the IAT slot itself, read per call: the test pilot may patch it after we load
static void FindXInput() {
    uint8_t* b = (uint8_t*)GetModuleHandleA(nullptr);
    auto nt = (IMAGE_NT_HEADERS*)(b + ((IMAGE_DOS_HEADER*)b)->e_lfanew);
    auto& dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    for (auto d = (IMAGE_IMPORT_DESCRIPTOR*)(b + dir.VirtualAddress); d->Name; ++d) {
        if (_strnicmp((char*)(b + d->Name), "xinput", 6)) continue;
        auto th = (IMAGE_THUNK_DATA*)(b + d->FirstThunk), on = (IMAGE_THUNK_DATA*)(b + d->OriginalFirstThunk);
        for (; on->u1.AddressOfData; ++on, ++th) {
            if (IMAGE_SNAP_BY_ORDINAL(on->u1.Ordinal)) { if (IMAGE_ORDINAL(on->u1.Ordinal) == 2) g_xgetSlot = (XGetFn*)&th->u1.Function; continue; }
            if (!strcmp((char*)((IMAGE_IMPORT_BY_NAME*)(b + on->u1.AddressOfData))->Name, "XInputGetState")) g_xgetSlot = (XGetFn*)&th->u1.Function;
        }
    }
    Log("pad: XInputGetState %s", g_xgetSlot ? "found" : "not imported");
}
struct Pad { uint16_t buttons; uint8_t lt, rt; int16_t lx, ly, rx, ry; };
// While the editor camera is on, the game sees a neutral pad (Edward and his camera stand still) and the editor reads
// the real one. The wrapper is chained over whatever sits in the IAT slot when the editor first opens (the test pilot
// patches the same slot at its load; chaining keeps it working).
static XGetFn g_realX;
static volatile LONG g_swallow;   // buttons the game must not see until they are released (BACK after play-test)
static DWORD WINAPI EditorXGet(DWORD user, void* state) {
    const DWORD r = g_realX(user, state);
    if (r == 0 && g_cam.on && state) memset((char*)state + 4, 0, sizeof(Pad));
    else if (r == 0 && g_swallow && state) {
        uint16_t& b = *(uint16_t*)((char*)state + 4);
        g_swallow &= b; b &= ~(uint16_t)g_swallow;
    }
    return r;
}
static void HookPad() {
    if (!g_xgetSlot || *g_xgetSlot == EditorXGet) return;
    g_realX = *g_xgetSlot; DWORD old;
    if (VirtualProtect(g_xgetSlot, 4, PAGE_READWRITE, &old)) { *g_xgetSlot = EditorXGet; VirtualProtect(g_xgetSlot, 4, old, &old); Log("pad: game input held while editing"); }
}
// The real pad (krys 2026-12-18): while a button was held, the editor saw a fresh press every ~0.2 s (one stroke,
// placement or undo per 10-12 frames). So a button counts as released only after it has read up for 6 reads in a
// row, and a failed read keeps the last good state for up to 30 reads. Dropouts and failures are counted and logged.
static bool ReadPad(Pad& p) {
    struct { DWORD pkt; Pad g; } st{};
    static Pad last{}; static bool have; static int fails, upRun[16]; static uint16_t stable;
    static unsigned nFail, nDrop; static DWORD logAt;
    XGetFn f = g_realX ? g_realX : (g_xgetSlot ? *g_xgetSlot : nullptr);
    const DWORD r = f ? f(0, &st) : ERROR_DEVICE_NOT_CONNECTED;
    if (r != 0) { ++nFail; if (!have || ++fails > 30) return false; p = last; p.buttons = stable; return true; }
    fails = 0; have = true;
    for (int k = 0; k < 16; ++k) {
        const uint16_t bit = (uint16_t)(1u << k);
        if (st.g.buttons & bit) { if (upRun[k] > 0 && upRun[k] < 6 && (stable & bit)) ++nDrop; upRun[k] = 0; stable |= bit; }
        else if ((stable & bit) && ++upRun[k] >= 6) stable &= ~bit;
    }
    last = st.g; p = st.g; p.buttons = stable;
    if (GetTickCount() - logAt > 10000 && (nFail || nDrop)) { logAt = GetTickCount(); Log("pad: %u failed reads, %u short button drops smoothed", nFail, nDrop); nFail = nDrop = 0; }
    return true;
}
static float Axis(int16_t v) { const float f = v / 32767.0f; return fabsf(f) < 0.2f ? 0.0f : (f - (f > 0 ? 0.2f : -0.2f)) / 0.8f; }

// Ground cursor: the engine ray (AC4-SDK pilot_world.cpp recipe, live PASS 2026-11-15 on layer 11): RayCast ctor
// sub_4C6380, filter sub_620E40(ray, layer, 0), cast sub_630600(ray, World*, from, to, 0, 0), hit array ray+8, count
// ray+0xE, hit +0 position, +0x10 normal, +0x20 distance; dtor sub_4212A0.
struct alignas(16) V4 { float x, y, z, w; };
struct Cursor { volatile LONG ok; float p[3], n[3], dist; DWORD tid; int piece; };   // piece: 1 + the placed piece it is on that the game has no solid shape for yet, 0: none
static Cursor g_cursor{};
static float g_camFwd[3]; static bool g_wet;   // g_wet: the cursor is on the sea's surface, not on anything solid
static bool GroundHit() { return g_cursor.ok && !g_wet; }
static Quat g_camQ{ 0, 0, 0, 1 };
static float g_camFov = 1.0f;
static bool CastRay(const float a[3], const float b[3], Cursor& out) {
    void* w = ((void*(__cdecl*)())0x54D4D0)();
    if (!w) return false;
    alignas(16) unsigned char ray[0xD0];
    alignas(16) V4 from{ a[0], a[1], a[2], 0 }, to{ b[0], b[1], b[2], 0 };
    ((void(__thiscall*)(void*))0x4C6380)(ray);
    ((int(__thiscall*)(void*, int, int))0x620E40)(ray, 11, 0);
    const bool hit = ((bool(__thiscall*)(void*, void*, const V4*, const V4*, bool, bool))0x630600)(ray, w, &from, &to, false, false);
    const unsigned short n = *(unsigned short*)(ray + 0x0E);
    if (hit && n) { const float* h = *(float* const*)(ray + 8); memcpy(out.p, h, 12); memcpy(out.n, h + 4, 12); out.dist = h[8]; }
    ((void(__thiscall*)(void*))0x4212A0)(ray);
    return hit && n;
}

// ---- live preview object (ghost) -------------------------------------------------------------------------------
// Object recipe from the object-spawning track (D:\AC4-SPAWN objsdk.cpp, live 8/8 PASS): Instantiate sub_527BA0
// thiscall(templ, &out), SetPosition sub_431490 thiscall(ent, float[4] aligned, w = ent+0x4C), World::AddEntity sub_70E860
// thiscall(world, ent), RemoveEntity sub_70E880. World entity list: world+0x80 records, count +0x84, record +8 < 0 = valid,
// object at +0. Runs from the render-camera hook, which is called from the frame function sub_46FDF0 after the worlds update.
template <class T> static T Rd(uintptr_t a, T d = T()) { __try { return *(T*)a; } __except (1) { return d; } }
static const char* ClassName(uintptr_t obj) {
    const uint32_t vt = Rd<uint32_t>(obj); if (vt < 0x401000 || vt > 0x4F00000) return nullptr;
    const uint32_t fn = Rd<uint32_t>(vt + 20); if (fn < 0x401000 || Rd<uint8_t>(fn + 5) != 0xC3) return nullptr;
    const uint8_t op = Rd<uint8_t>(fn); const uint32_t imm = Rd<uint32_t>(fn + 1);
    const uint32_t rec = op == 0xA1 ? Rd<uint32_t>(imm) : op == 0xB8 ? imm : 0; if (!rec) return nullptr;
    const uint32_t nm = Rd<uint32_t>(rec + 0xC); return nm >= 0x401000 && Rd<char>(nm) ? (const char*)nm : nullptr;
}
// True when the entity's components are exactly `names` (any order). A loose physics prop at the fort (crate, barrel)
// is {Visual, RigidBodyComponent, GuidanceSystem}: listed live 2026-12-17 (work/cam/ents.py).
static bool HasComp(uintptr_t e, const char* const* names, int nn) {
    const uint32_t arr = Rd<uint32_t>(e + 0x60); const uint16_t cnt = Rd<uint16_t>(e + 0x66);
    if (!arr || cnt != nn) return false;
    for (uint32_t i = 0; i < cnt; ++i) {
        const char* cn = ClassName(Rd<uint32_t>(arr + 4 * i)); bool found = false;
        for (int k = 0; cn && k < nn; ++k) if (!strcmp(cn, names[k])) found = true;
        if (!found) return false;
    }
    return true;
}
static uintptr_t FindTemplate(void* w, const float at[3], const char* const* names, int nn) {
    const uint32_t arr = Rd<uint32_t>((uintptr_t)w + 0x80), cnt = Rd<uint32_t>((uintptr_t)w + 0x84);
    uintptr_t best = 0; float bd = 1e12f;
    for (uint32_t i = 0; arr && i < cnt && i < 200000; ++i) {
        const uint32_t rec = Rd<uint32_t>(arr + 4 * i); if (!rec || Rd<int32_t>(rec + 8) >= 0) continue;
        const uint32_t e = Rd<uint32_t>(rec); if (!e) continue;
        const float x = Rd<float>(e + 0x40) - at[0], y = Rd<float>(e + 0x44) - at[1], z = Rd<float>(e + 0x48) - at[2], d = x * x + y * y + z * z;
        if (d < bd && HasComp(e, names, nn)) { bd = d; best = e; }
    }
    return best;
}
static void* Instantiate(uintptr_t t) { void* out = nullptr; ((int(__thiscall*)(void*, void**))0x527BA0)((void*)t, &out); return out; }
// A copy with a body of its own. City blocks bake the collision of their parts into one shape for the whole block
// (MultiInertComponent); a part in it has bit 2 of InertComponent +0xB5 set (loaded by sub_625C70 from the byte that the builder
// clears, modmap.rs own_collision), and the game then never gives the part a body (sub_6228F0, sub_622960; sub_5C7AA0 even throws an
// existing one away). A clone takes the bit along (sub_621400), so a house put down was a picture without a wall to climb until
// the map was saved and built. The bit is off on the source only while it is copied.
static void* InstantiateSolid(uintptr_t t) {
    uint8_t* had[8]; int n = 0; const uint32_t arr = Rd<uint32_t>(t + 0x60); const uint16_t cnt = Rd<uint16_t>(t + 0x66);
    for (uint32_t i = 0; arr && i < cnt && i < 64 && n < 8; ++i) {
        const uint32_t c = Rd<uint32_t>(arr + 4 * i); const char* cn = c ? ClassName(c) : nullptr; if (!cn || strcmp(cn, "InertComponent")) continue;
        uint8_t* b = (uint8_t*)(uintptr_t)(c + 0xB5); if (*b & 2) { *b &= ~2; had[n++] = b; }
    }
    void* e = nullptr; __try { e = Instantiate(t); } __finally { for (int i = 0; i < n; ++i) *had[i] |= 2; }
    return e;
}
static void SetPos(void* e, const float p[3]) { alignas(16) float v[4] = { p[0], p[1], p[2], Rd<float>((uintptr_t)e + 0x4C, 1.0f) }; ((int(__thiscall*)(void*, float*))0x431490)(e, v); }
static void AddTo(void* w, void* e) { ((void(__thiscall*)(void*, void*))0x70E860)(w, e); }
static void RemoveEnt(void* e) { void* w = (void*)Rd<uint32_t>((uintptr_t)e + 0x5C); if (w) ((void(__thiscall*)(void*, void*))0x70E880)(w, e); }


// Names: MapCreator\names.txt, "hexid name" per line (tools/mknames.py from the world catalog). Entity id = the world
// list record's u64 at +0xC (the record is the handle entry {obj, ?, flags, id}; read live 2026-12-17: record of
// entity 34C860A0 held 0x092072C590 = CAR_F_Debris_SmallBrickPile_01A_009 in the CaribbeanSea catalog).
#include <unordered_map>
#include <unordered_set>
struct NameRec { std::string datafile, name; };
static std::unordered_map<uint64_t, NameRec> g_names;
static std::unordered_set<std::string> g_cells;   // cell datafiles that exist (all that hold a named entity)
struct Change { std::string datafile, name; float m[16]; bool hidden; int detail; };
static std::map<uint64_t, Change> g_changes;
static void LoadNames() {
    char f[MAX_PATH]; sprintf_s(f, "%snames.txt", g_work); FILE* in = nullptr;
    if (fopen_s(&in, f, "r") || !in) { Log("names: %s missing", f); return; }
    char line[512];
    while (fgets(line, sizeof line, in)) {
        char* t1 = strchr(line, '\t'); if (!t1) continue; *t1 = 0;
        char* t2 = strchr(t1 + 1, '\t'); if (!t2) continue; *t2 = 0;
        char* nl = strpbrk(t2 + 1, "\r\n"); if (nl) *nl = 0;
        g_names[_strtoui64(line, nullptr, 16)] = { t1 + 1, t2 + 1 }; g_cells.insert(t1 + 1);
    }
    fclose(in); Log("names: %u loaded", (unsigned)g_names.size());
}
// "CAR_F_Debris_SmallBrickPile_01A_009" -> "Debris SmallBrickPile 01A"
static std::string Pretty(const std::string& n) {
    std::string s = n;
    size_t u = s.rfind('_'); if (u != std::string::npos && u + 1 < s.size() && isdigit((unsigned char)s[u + 1]) && s.size() - u <= 4) s.resize(u);
    for (int k = 0; k < 2; ++k) { size_t q = s.find('_'); if (q != std::string::npos && q <= 3) s = s.substr(q + 1); }
    for (auto& c : s) if (c == '_') c = ' ';
    return s;
}
// Terrain and Paint on the Caribbean Sea: its islands are built from placed land pieces (the fort island: islets, cliffs,
// coast and ground plates around (-4035, 4087), catalog CSV), not a height field; only 16 small islands have chunked ground
// (examples/islandground.rs: 103 chunk shapes). So the Terrain tab offers the land pieces and the Paint tab the ground covers.
static bool Has(const std::string& n, const char* const* k, size_t c) { for (size_t i = 0; i < c; ++i) if (n.find(k[i]) != std::string::npos) return true; return false; }
static bool IsLand(const std::string& n) {
    static const char* const k[] = { "Islet", "islet", "Cliff", "cliff", "Coast", "coast", "Beach", "Sandbank", "Mountain", "Hill", "Boulder", "_Rock_Big", "RockSand", "Rock_Flat", "BigRock", "Rock_Large", "Terrain" };
    return Has(n, k, sizeof k / sizeof *k);
}
static bool IsCover(const std::string& n) {
    static const char* const k[] = { "Ground", "ground", "Floor", "floor", "Sand", "Grass", "grass", "Dirt", "Mud", "Moss", "Gravel", "Pebble", "Seabed", "Floortiles", "Pavement", "Cobble" };
    static const char* const no[] = { "Sack", "Bag", "sack", "GroundCnBall" };
    return Has(n, k, sizeof k / sizeof *k) && !Has(n, no, sizeof no / sizeof *no);
}
static bool IsPlant(const std::string& n);
static bool IsCave(const std::string& n) {
    static const char* const k[] = { "Cave", "cave", "Cenote", "Tunnel", "Stalag", "Grotto" };
    static const char* const no[] = { "Collectible" };
    return Has(n, k, sizeof k / sizeof *k) && !Has(n, no, sizeof no / sizeof *no);
}
static int PropTab(const std::string& n0) {
    std::string n = n0;   // words that only contain a kind's word (Plantation is not a plant, Street not a tree)
    for (const char* w : { "Plantation", "plantation", "Street", "street", "Underground", "underground" }) for (size_t at; (at = n.find(w)) != std::string::npos;) n.erase(at, strlen(w));
    if (n.rfind("Wildlife - ", 0) == 0) return kTabPeople;   // flocks of birds, crabs, fish, rats (tools/ambient-catalog.txt)
    if (n.rfind("Sound - ", 0) == 0) return kTabObjects;     // place sounds: a tavern's noise, a creek, a warehouse
    // Water surfaces (lakes, lagoons, canals, waterfalls) go with the land: a pond is a hollow (Ground: lower) and one of these.
    // They are looks only: checked 2026-12-18, Edward walks under a placed lake's surface, he does not swim (no water volume).
    if ((n.find("Water") != std::string::npos || n.find("Lagoon") != std::string::npos) && n.find("Underwater") == std::string::npos && n.find("Stairs") == std::string::npos) return kTabMisc;
    // Whole natural pieces (coasts, cliffs, rock formations): Misc. The Terrain tab is the ground brushes only.
    return IsCave(n) ? kTabCaves : IsLand(n) ? kTabMisc : IsCover(n) ? kTabPaint : IsPlant(n) ? kTabPlants : kTabObjects;
}
static bool IsPlant(const std::string& n) {
    static const char* const k[] = { "Palm", "palm", "Tree", "tree", "Bush", "bush", "Plant", "plant", "Fern", "Grass", "Flower", "Vine", "Leaf", "Banana", "Coconut", "Mangrove" };
    for (auto w : k) if (n.find(w) != std::string::npos) return true;
    return false;
}

struct LibItem { uintptr_t templ; uint64_t id; float rows[12]; std::string name, datafile, kind, ship, look, from; float src[3]; };   // from: the source's map when not the Caribbean Sea
struct PlacedRec { void* ent; float p[3]; std::string label; uint64_t id = 0; float yaw = 0; int stroke = 0; int sock = 0; bool baked = false; unsigned serial = 0; std::string route; bool tilted = false; float rot[9] = {}; };   // rot: its rows when tilted (a marker's silhouette)   // serial: stable identity for undo (indices shift on delete)   // baked: from an earlier session, already in the saved map
struct Editor { void* ghost; int ghostItem; bool ghostLive; PlacedRec placed[4096]; int nPlaced; int detail; float yaw, lift;
                std::vector<LibItem> lib[kTabs]; bool libBuilt; DWORD lastScan; bool hudHidden; int stable; };
static Editor g_ed{};

// The library: every loaded static prop near the camera, one per distinct name, nearest first. A prop is an entity
// whose components are only Visual / RigidBodyComponent / GuidanceSystem / InertComponent / VisualProxyComponent.
enum { kLocalItems = 48 };   // live copies from around the camera (each gets an in-game picture on the first open)
static void BuildLibrary(void* w) {
    static const char* const ok[] = { "Visual", "RigidBodyComponent", "GuidanceSystem", "InertComponent", "VisualProxyComponent" };
    struct C { float d; uintptr_t e; uint64_t id; std::string n, df; };
    std::vector<C> found;
    const uint32_t arr = Rd<uint32_t>((uintptr_t)w + 0x80), cnt = Rd<uint32_t>((uintptr_t)w + 0x84);
    for (uint32_t i = 0; arr && i < cnt && i < 200000; ++i) {
        const uint32_t rec = Rd<uint32_t>(arr + 4 * i); if (!rec || Rd<int32_t>(rec + 8) >= 0) continue;
        const uint32_t e = Rd<uint32_t>(rec); if (!e) continue;
        const uint64_t id = Rd<uint64_t>(rec + 0xC);
        auto it = g_names.find(id); if (it == g_names.end()) continue;
        const uint32_t ca = Rd<uint32_t>(e + 0x60); const uint16_t cc = Rd<uint16_t>(e + 0x66);
        if (!ca || !cc || cc > 6) continue;
        bool good = true, vis = false;
        for (uint32_t k = 0; k < cc && good; ++k) {
            const char* cn = ClassName(Rd<uint32_t>(ca + 4 * k)); if (!cn) { good = false; break; }
            bool any = false; for (auto o : ok) if (!strcmp(cn, o)) any = true;
            if (!strcmp(cn, "Visual")) vis = true;
            good = any;
        }
        if (!good || !vis) continue;
        const float x = Rd<float>(e + 0x40) - g_cam.pos[0], y = Rd<float>(e + 0x44) - g_cam.pos[1];
        found.push_back({ x * x + y * y, e, id, it->second.name, it->second.datafile });
    }
    std::sort(found.begin(), found.end(), [](const C& a, const C& b) { return a.d < b.d; });
    for (auto& v : g_ed.lib) v.clear();
    std::unordered_map<std::string, int> seen;
    for (auto& c : found) {
        std::string pn = Pretty(c.n); if (pn.empty() || seen.count(pn)) continue; seen[pn] = 1;
        static const char* const skip[] = { "Corpse", "DeadBody", "Body", "Fire", "Flame", "GFX", "Decal", "Blood", "Smoke", "Light", "Sound", "Trigger", "Volume" };
        bool junk = false; for (auto k : skip) if (c.n.find(k) != std::string::npos) junk = true;
        if (junk) continue;
        const int tab = PropTab(c.n);
        if (g_ed.lib[tab].size() >= kLocalItems) continue;
        LibItem li; li.templ = c.e; li.id = c.id; li.name = pn; li.datafile = c.df; for (int r = 0; r < 12; ++r) li.rows[r] = Rd<float>(c.e + 0x10 + 4 * (r / 3 * 4 + r % 3));
        g_ed.lib[tab].push_back(li);
    }
    Log("library: %u candidates, %u objects, %u plants", (unsigned)found.size(), (unsigned)g_ed.lib[kTabObjects].size(), (unsigned)g_ed.lib[kTabPlants].size());
    g_ed.libBuilt = true;
}

// People / Ships / Quests: MapCreator\life.txt (examples/lifelist.rs): "kind\tcell\thexid\tname\tx y z". These are the
// invisible spawner objects the Map Studio copies (guards with their post, townspeople groups, animals, birds, kegs,
// pickups; a ship spawner launched with a chosen model). Nothing is spawned while editing: a placement is a marker on the
// screen and a line in placed.txt; the saved map brings them to life (the build-mod path proven in Map Studio, 2026-12-16).
static std::string ShipLabel(const std::string& m) {   // NAV_<kind>_<B|S>Fleet_Rank01
    const char* k = m.find("_GUN_") != std::string::npos ? "gunboat" : m.find("_SCH_") != std::string::npos ? "schooner" : m.find("_BRG_") != std::string::npos ? "brig"
        : m.find("_FRG_") != std::string::npos ? "frigate" : m.find("_MOW_") != std::string::npos ? "man o' war" : "ship";
    return std::string(m.find("_BFleet") != std::string::npos ? "British " : m.find("_SFleet") != std::string::npos ? "Spanish " : "") + k;
}
// A spawner's name in plain words: "CAR_P_Ingredient-Patrol-British-Spawn_2_Brute_SideBySide" -> "2 brute side by side",
// "CWL_GEN_SOC_ACGA_lean_on_wall_sleep_01" -> "lean on wall sleep", "GEN_Bulk_Amb_Crab_PlayerAware_5x5_24Units" -> "crab player aware 5x5 m 24".
static std::string Humanize(const std::string& n) {
    static const char* const kDrop[] = { "car", "c", "p", "gen", "cwl", "ssc", "soc", "con", "amk", "pyr", "acga", "ac3", "mer", "gcl", "ingredient", "spawn", "spawner",
        "simplespawner", "simple", "bulk", "amb", "nav", "tav", "british", "spanish", "pirate", "patrol", "guardpost", "blockingguard", "me", "ad", "ar", "cn", "co", "fa", "a", "b", "c", "d", "e" };
    std::vector<std::string> tok; std::string cur;
    auto flush = [&]() { if (!cur.empty()) { tok.push_back(cur); cur.clear(); } };
    for (size_t i = 0; i < n.size(); ++i) {
        const char ch = n[i];
        if (ch == '_' || ch == '-' || ch == ' ') { flush(); continue; }
        // CamelCase splits ("SideBySide"), but not "5x5" or "24Units" yet
        if (isupper((unsigned char)ch) && !cur.empty() && islower((unsigned char)cur.back())) flush();
        cur += ch;
    }
    flush();
    std::string out; bool manuscript = false;
    for (auto t : tok) {
        std::string l = t; for (auto& c : l) c = (char)tolower((unsigned char)c);
        if (manuscript) continue;
        if (l == "manuscript") { manuscript = true; continue; }
        bool drop = false; for (auto d : kDrop) if (l == d) drop = true; if (drop) continue;
        if (l.size() > 1 && l[0] == '0' && l.find_first_not_of("0123456789") == std::string::npos) continue;   // 01, 001, 000
        if (l.size() > 5 && l.compare(l.size() - 5, 5, "units") == 0) l = l.substr(0, l.size() - 5);               // 24units -> 24
        else if (l.find('x') != std::string::npos && isdigit((unsigned char)l[0]) && isdigit((unsigned char)l.back())) l += " m";   // 5x5 -> 5x5 m
        else if (l.size() > 3 && l.compare(l.size() - 3, 3, "ppl") == 0) l = l.substr(0, l.size() - 3) + " people";
        if (!out.empty()) out += ' ';
        out += l;
    }
    if (out.size() > 34) { out.resize(34); const size_t sp = out.rfind(' '); if (sp > 20) out.resize(sp); }
    return out;
}
static std::string LifeLabel(const std::string& kind, const std::string& n) {
    auto has = [&](const char* w) { return n.find(w) != std::string::npos; };
    std::string side = has("Spanish") ? "Spanish " : has("British") ? "British " : has("Pirate") ? "Pirate " : "";
    const std::string tail = Humanize(n), sep = tail.empty() ? "" : " \xC2\xB7 ";
    if (kind == "guard") return side + (has("Patrol") ? "patrol" : has("GuardPost") ? "guard post" : "soldiers") + sep + tail;
    if (kind == "people") return "Townsfolk" + sep + tail;
    if (kind == "animal") return "Animal" + sep + tail;
    if (kind == "birds") return "Birds" + sep + tail;
    if (kind == "thing") return "Powder keg";
    if (kind == "pickup") return "Pickup" + sep + tail;
    return kind + sep + tail;
}
// Weather tab: time of day. The game hour is the float at 0x27485B8: TimeOfDayManager (world+0x8F0, live 2026-12-17) copies
// *(mgr+0xB4) = 0x27485B8 into mgr+0x18C every frame (sub_414B30, writer found with the DR watch); writing 22.0 there turned the
// fort to night at once and the clock ran on from it (22.02, 22.04, ...).
static float* const kGameHour = (float*)0x27485B8;
static volatile LONG g_holdHour = -1;   // hour x 100 to keep every frame, or -1 to let the clock run
// Weather presets (RE 2026-12-17): the world's TimeOfDayManager (world+0x91C, as read by sub_6C3370) holds a handle at +0x28 to the
// Season object; Season+0x3C / u16 +0x42 lists its WeatherPreset handles (5 on the Caribbean Sea, live), Season+0x44 the current one.
// Season::SetPreset = sub_6C3370 thiscall(season, preset, float blend); the game itself calls it with 1.0 (sub_6C49E0).
static uintptr_t HandleObj(uintptr_t rec) { return rec && (int)Rd<uint32_t>(rec + 8) < 0 ? Rd<uint32_t>(rec) : 0; }
static uintptr_t SeasonOf(void* w) {
    const uintptr_t tod = Rd<uint32_t>((uintptr_t)w + 0x91C); if (!tod) return 0;
    const uintptr_t s = HandleObj(Rd<uint32_t>(tod + 0x28)); const char* cn = s ? ClassName(s) : nullptr;
    return cn && !strcmp(cn, "Season") ? s : 0;
}
static volatile LONG g_wantPreset = -1;
// Fog (RE 2026-12-18, AC4BFSP sub_914010 -> sub_932B30): the fog the renderer uses each frame is a WorldFog object inside
// *(world+0x5C) at +0x8A0 (sub_914010: v3 = *(*(this+136)+0x5C), WorldFog = v3+192+2016); sub_932B30 reads near +0x58, far +0x5C,
// distance multiplier +0x60, split height +0x64, falloff +0x68, mist +0x70. UNVERIFIED live: that *(this+136) is the World.
static float g_fogMul = 0;   // 0: the game's own
static uintptr_t FogOf(void* w) { __try { const uintptr_t a = Rd<uint32_t>((uintptr_t)w + 0x5C); return a ? a + 0x8A0 : 0; } __except (1) { return 0; } }
static float g_fogPoke[64]; static bool g_fogPokeOn[64];   // test aid: WorldFog floats held each frame ("fogset OFF VAL", OFF hex)
static void FogPokes() { void* wd = ((void*(__cdecl*)())0x54D4D0)(); const uintptr_t fo = wd ? FogOf(wd) : 0; if (!fo) return; __try { for (int i = 0; i < 64; ++i) if (g_fogPokeOn[i]) *(float*)(fo + 4 * i) = g_fogPoke[i]; } __except (1) {} }
static void FogDump() { void* wd = ((void*(__cdecl*)())0x54D4D0)(); const uintptr_t fo = wd ? FogOf(wd) : 0; if (!fo) return; char b[2048]; int n = 0;
    __try { for (int i = 0x10; i < 64; ++i) n += sprintf_s(b + n, sizeof b - n, "%s%02X=%.3g", i % 8 ? " " : "\n  ", 4 * i, *(float*)(fo + 4 * i)); } __except (1) {} Log("fogdump:%s", b); }
// The haze colour: WorldFog +0xAC..+0xB8 and +0xBC..+0xC8 (two rgba colours, sub_932B30 copies them to the frame's fog constants;
// the game's at noon (0.66,0.81,0.92) and (0.75,0.81,0.86)). Live 2026-12-18: writing them turns the haze that colour.
static LONG g_air = -1, g_airWas = -1;
static void AirApply() {
    void* wd = ((void*(__cdecl*)())0x54D4D0)(); const uintptr_t fo = wd ? FogOf(wd) : 0; if (!fo) return;
    static float keep[8]; static bool kept;
    __try {
        if (g_air >= 0) {
            if (!kept) { memcpy(keep, (void*)(fo + 0xAC), sizeof keep); kept = true; }
            const float c[3] = { ((g_air >> 16) & 255) / 255.0f, ((g_air >> 8) & 255) / 255.0f, (g_air & 255) / 255.0f };
            for (int k = 0; k < 3; ++k) { *(float*)(fo + 0xAC + 4 * k) = c[k]; *(float*)(fo + 0xBC + 4 * k) = c[k]; }
        } else if (kept) { memcpy((void*)(fo + 0xAC), keep, sizeof keep); kept = false; }   // back to the game's
    } __except (1) { kept = false; }
}
static void FogApply() { void* wd = ((void*(__cdecl*)())0x54D4D0)(); const uintptr_t fo = wd ? FogOf(wd) : 0; if (fo) __try { *(float*)(fo + 0x60) = g_fogMul; } __except (1) { g_fogMul = 0; } }
static void FogReset() { void* wd = ((void*(__cdecl*)())0x54D4D0)(); const uintptr_t fo = wd ? FogOf(wd) : 0; if (fo) __try { *(float*)(fo + 0x60) = 1.0f; } __except (1) {} }
static void FogLog(void* w) {
    const uintptr_t f = FogOf(w); if (!f) { Log("fog: none"); return; }
    __try { Log("fog: %08X class %s | near %.1f far %.1f mul %.3f split %.1f falloff %.3f sun %.2f mist %.3f dens %.3f scal %.3f", (unsigned)f, ClassName(f) ? ClassName(f) : "?",
        Rd<float>(f + 0x58), Rd<float>(f + 0x5C), Rd<float>(f + 0x60), Rd<float>(f + 0x64), Rd<float>(f + 0x68), Rd<float>(f + 0x6C), Rd<float>(f + 0x70), Rd<float>(f + 0x8C), Rd<float>(f + 0x90)); }
    __except (1) { Log("fog: unreadable at %08X", (unsigned)f); }
}
// The map's own time and weather: chosen on the Weather tab, kept in MapCreator\settings.txt, written beside the saved map as
// Mods\MapCreatorMap\mapsettings.txt ("hour H hold 0|1 weather N", H x100 or -1, N -1 = the game's) and applied by this plug-in
// about 10 s after a world with a player is up. Since 2026-12-22 the own map's are data instead
// (WithSky); that file is for the Map Editor's sea map, which has no missions or season of its own, and for older saves.
struct MapSettings { LONG hour = -1, hold = 0, weather = -1, fog = -1, air = -1; bool any() const { return hour >= 0 || weather >= 0 || fog >= 0 || air >= 0; } };   // air: the haze colour 0xRRGGBB, -1 = the game's   // fog: the fog distance multiplier x1000, -1 = the game's
static MapSettings g_set;
static uint64_t g_setWorld;   // the world whose own time, fog or air is on now (0: none): leaving it gives them back to the game
static uint64_t WorldId(void* w) { __try { return *(uint64_t*)((uintptr_t)w + 0x20); } __except (1) { return 0; } }
static void WriteSettings(const char* path, const MapSettings& m, uint64_t world = 0) { FILE* o = OpenNew(path); if (!o) return; fprintf(o, "hour %ld hold %ld weather %ld fog %ld air %ld\n", m.hour, m.hold, m.weather, m.fog, m.air); if (world) fprintf(o, "world %llX\n", (unsigned long long)world); CloseNew(o, path); }
static bool ReadSettings(const char* path, MapSettings& m, unsigned long long* world = nullptr) {
    FILE* in = nullptr; if (fopen_s(&in, path, "r") || !in) return false;
    const bool ok = fscanf_s(in, "hour %ld hold %ld weather %ld", &m.hour, &m.hold, &m.weather) == 3;
    if (!ok || fscanf_s(in, " fog %ld", &m.fog) != 1) m.fog = -1; if (!ok || fscanf_s(in, " air %ld", &m.air) != 1) m.air = -1;
    if (ok && world && fscanf_s(in, " world %llx", world) != 1) *world = 0;
    fclose(in); return ok;
}
static void KeepSettings() { Edited(); if (void* w = ((void*(__cdecl*)())0x54D4D0)()) g_setWorld = WorldId(w); char f[MAX_PATH]; sprintf_s(f, "%ssettings.txt", g_proj); WriteSettings(f, g_set); }
// The play area's edge (Terrain tab, "Play area edge"): corners laid with A, closed by A at the first corner. Kept in
// MapCreator\edge.txt ("closed 0|1", then "x y" lines); a save writes Mods\MapCreatorMap\edge.txt with the world's id
// (u64 at world+0x20: 0x2D20B3F001 on the own map, read live 2026-12-18) so it only counts in that world. In play, outside
// it a banner counts 10 s down, then Edward goes back to the last place inside.
static std::vector<std::array<float, 3>> g_edge; static bool g_edgeClosed; static volatile bool g_edgeOn;
static std::vector<std::array<float, 2>> g_playEdge; static unsigned long long g_playWorld;
// Where a corner goes: the cursor, or out on the water, which stops no ray, the sea's surface under the middle of the view.
static bool EdgePoint(float p[3]) {
    if (g_cursor.ok) { memcpy(p, g_cursor.p, 12); return true; }
    const float t = g_camFwd[2] < -0.01f ? -g_cam.pos[2] / g_camFwd[2] : -1; if (t <= 0 || t > 1500) return false;
    p[0] = g_cam.pos[0] + g_camFwd[0] * t; p[1] = g_cam.pos[1] + g_camFwd[1] * t; p[2] = 0; return true;
}
static void KeepEdge() {
    char f[MAX_PATH]; sprintf_s(f, "%sedge.txt", g_proj); FILE* o = OpenNew(f); if (!o) return;
    fprintf(o, "closed %d\n", g_edgeClosed ? 1 : 0); for (auto& c : g_edge) fprintf(o, "%.2f %.2f %.2f\n", c[0], c[1], c[2]); CloseNew(o, f); Edited();
}
static void LoadEdge() {
    char f[MAX_PATH]; sprintf_s(f, "%sedge.txt", g_proj); FILE* in = nullptr; if (fopen_s(&in, f, "r") || !in) return;
    int cl = 0; if (fscanf_s(in, "closed %d", &cl) == 1) { g_edgeClosed = cl != 0; std::array<float, 3> c{}; while (fscanf_s(in, "%f %f %f", &c[0], &c[1], &c[2]) == 3) g_edge.push_back(c); }
    fclose(in); Log("edge: %u corners, closed %d", (unsigned)g_edge.size(), g_edgeClosed ? 1 : 0);
}
static bool InsideEdge(float x, float y) {   // even-odd rule
    bool in = false; const size_t n = g_playEdge.size();
    for (size_t i = 0, j = n - 1; i < n; j = i++) {
        const auto& a = g_playEdge[i]; const auto& b = g_playEdge[j];
        if ((a[1] > y) != (b[1] > y) && x < (b[0] - a[0]) * (y - a[1]) / (b[1] - a[1]) + a[0]) in = !in;
    }
    return in;
}
static void ApplyWeather(void* w) {
    const LONG k = InterlockedExchange(&g_wantPreset, -1); if (k < 0) return;
    const uintptr_t s = SeasonOf(w); if (!s) { Log("weather: no Season"); return; }
    const uint16_t n = Rd<uint16_t>(s + 0x42); if (k >= n) { Log("weather: preset %ld of %u", k, n); return; }
    const uintptr_t p = HandleObj(Rd<uint32_t>(Rd<uint32_t>(s + 0x3C) + 4 * k));
    const char* cn = p ? ClassName(p) : nullptr;
    if (!cn || strcmp(cn, "WeatherPreset")) { Log("weather: entry %ld is %s", k, cn ? cn : "null"); return; }
    ((int(__thiscall*)(uintptr_t, uintptr_t, float))0x6C3370)(s, p, 1.0f);
    Log("weather: preset %ld (%08X) set", k, (unsigned)p);
}
// The map's name on the map screen (build-mod own.title): the Weather tab's "Map name" item; A starts typing on the
// keyboard (letters, digits, space, backspace), Enter or A ends it. Kept in MapCreator\title.txt.
static std::string g_title; static bool g_naming; static char g_typed[64]; static CRITICAL_SECTION g_typeCs; static bool g_typeCsOk;
static void TypeIn(const char* t) { if (!g_typeCsOk) return; EnterCriticalSection(&g_typeCs); strncat_s(g_typed, t, _TRUNCATE); LeaveCriticalSection(&g_typeCs); }
static std::string NameLabel() { return "Map name: " + (g_title.empty() ? std::string("(not set)") : g_title) + (g_naming ? "_" : ""); }
static void KeepTitle() { Edited(); char f[MAX_PATH]; sprintf_s(f, "%stitle.txt", g_proj); if (FILE* o = OpenNew(f)) { fputs(g_title.c_str(), o); CloseNew(o, f); } }
static void LoadTitle() { char f[MAX_PATH]; sprintf_s(f, "%stitle.txt", g_proj); FILE* in = nullptr; char t[64] = ""; if (!fopen_s(&in, f, "r") && in) { if (fgets(t, sizeof t, in)) { char* nl = strpbrk(t, "\r\n"); if (nl) *nl = 0; } fclose(in); } g_title = t; }
// Keys pressed since the last frame, as text ('\b' backspace, '\n' enter).
static void PollKeys() {
    static bool was[256]; char t[8] = ""; int n = 0;
    DWORD fgPid = 0; GetWindowThreadProcessId(GetForegroundWindow(), &fgPid); if (fgPid != GetCurrentProcessId()) return;   // another window has the keyboard
    const bool shift = (GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0;
    auto hit = [&](int vk) { const bool d = (GetAsyncKeyState(vk) & 0x8000) != 0; const bool h = d && !was[vk]; was[vk] = d; return h; };
    for (int vk = 'A'; vk <= 'Z' && n < 6; ++vk) if (hit(vk)) t[n++] = (char)(shift ? vk : vk + 32);
    for (int vk = '0'; vk <= '9' && n < 6; ++vk) if (hit(vk)) t[n++] = (char)vk;
    if (hit(VK_SPACE) && n < 6) t[n++] = ' ';
    if (hit(VK_BACK) && n < 6) t[n++] = '\b';
    if ((hit(VK_RETURN) || hit(VK_ESCAPE)) && n < 6) t[n++] = '\n';
    t[n] = 0; if (n) TypeIn(t);
}
// Where Edward arrives on an own map: "start" and "turn" of the own object (own.txt line 3), changed in the editor with the
// "Edward arrives here" item on the Weather tab, kept in MapCreator\start.txt ("x y z turn-degrees") and written into the
// own object on save (newmap.rs moves the map's start point there; the Jackdaw moors at the nearest open water).
static bool g_startOk; static float g_start[3], g_startYaw;
struct SUndo { bool ok; float p[3], yaw; int stroke; };
static std::vector<SUndo> g_sundo;
static bool OwnMap() { char f[MAX_PATH]; sprintf_s(f, "%sown.txt", g_proj); return GetFileAttributesA(f) != INVALID_FILE_ATTRIBUTES; }
static void LoadStart() {
    char f[MAX_PATH]; sprintf_s(f, "%sstart.txt", g_proj); FILE* i = nullptr; float d = 0;
    if (!fopen_s(&i, f, "r") && i) { g_startOk = fscanf_s(i, "%f %f %f %f", &g_start[0], &g_start[1], &g_start[2], &d) == 4; fclose(i); g_startYaw = d * 0.0174533f; if (g_startOk) return; }
    sprintf_s(f, "%sown.txt", g_proj); char t[4096] = ""; if (fopen_s(&i, f, "rb") || !i) return; const size_t n = fread(t, 1, sizeof t - 1, i); t[n] = 0; fclose(i);
    if (const char* q = strstr(t, "\"start\":[")) g_startOk = sscanf_s(q + 9, "%f,%f,%f", &g_start[0], &g_start[1], &g_start[2]) == 3;
    if (const char* q = strstr(t, "\"turn\":")) g_startYaw = (float)atof(q + 7) * 0.0174533f;
}
static void KeepStart() {
    Edited(); char f[MAX_PATH]; sprintf_s(f, "%sstart.txt", g_proj);
    if (FILE* o = OpenNew(f)) { fprintf(o, "%.3f %.3f %.3f %.1f\n", g_start[0], g_start[1], g_start[2], g_startYaw * 57.2958f); CloseNew(o, f); }
}
// own.txt's object with the map's weather, time, fog and haze put in: "sky" (mission.rs Sky). The builder writes them into the
// map's own season (season.rs) and a hidden mission that sets the hour on arrival, so a finished map needs no plug-in for them.
static std::string WithSky(std::string oj, const MapSettings& m) {
    static const char* const kNames[] = { "sunny", "fog", "rain", "storm", "after rain" };   // mission.rs WEATHERS, the season's order
    std::string sky; char t[48]; auto put = [&] { sky += (sky.empty() ? "" : ",") + std::string(t); };
    if (m.weather >= 0 && m.weather < 5) { sprintf_s(t, "\"weather\":\"%s\"", kNames[m.weather]); put(); }
    if (m.hour >= 0) { sprintf_s(t, "\"hour\":%.2f%s", m.hour / 100.0f, m.hold ? ",\"still\":true" : ""); put(); }
    if (m.fog > 0) { sprintf_s(t, "\"fog\":%.3f", m.fog / 1000.0f); put(); }
    if (m.air >= 0) { sprintf_s(t, "\"haze\":%ld", m.air); put(); }
    if (sky.empty() || oj.size() < 2 || oj.back() != '}') return oj;
    size_t a = oj.find("\"sky\":{");
    if (a != std::string::npos) { size_t b = oj.find('}', a); if (b == std::string::npos) return oj; ++b; if (oj[b] == ',') ++b; else if (oj[a - 1] == ',') --a; oj.erase(a, b - a); }
    oj.insert(oj.size() - 1, std::string(oj.size() > 2 ? "," : "") + "\"sky\":{" + sky + "}"); return oj;
}
// own.txt's object with the start and turn put in (save thread; values copied at save time).
static std::string WithStart(std::string oj, bool ok, const float* p, float yawDeg) {
    if (!ok) return oj;
    char t[96]; sprintf_s(t, "\"start\":[%.3f,%.3f,%.3f]", p[0], p[1], p[2]);
    size_t a = oj.find("\"start\":["); if (a != std::string::npos) { const size_t b = oj.find(']', a); if (b != std::string::npos) oj.replace(a, b + 1 - a, t); }
    else if (oj.size() > 1 && oj.back() == '}') oj.insert(oj.size() - 1, std::string(oj.size() > 2 ? "," : "") + t);
    sprintf_s(t, "\"turn\":%.1f", yawDeg);
    a = oj.find("\"turn\":"); if (a != std::string::npos) { size_t b = a + 7; while (b < oj.size() && (isdigit((unsigned char)oj[b]) || oj[b] == '-' || oj[b] == '.' || oj[b] == 'e')) ++b; oj.replace(a, b - a, t); }
    else if (oj.size() > 1 && oj.back() == '}') oj.insert(oj.size() - 1, std::string(",") + t);
    return oj;
}
// The map's quest (mission.rs Mission, uid 0): steps added on the Quests tab, kept in MapCreator\quest.txt
// ("reward N", then "go x y z r" / "collect" / "kill" / "wait s" per step), written as "missions" on save.
// Missions from Map Studio played from start to finish in game (HANDOFF-2026-12-16: go, collect, kill two, wait, +500).
struct QStep { int kind; float p[3], r; };   // kind 1 go (p, r radius), 2 collect every quest item, 3 defeat every placed soldier, 4 wait r seconds
static std::vector<QStep> g_qsteps; static int g_qReward = 500, g_qUid = -1;   // uid: a save remembers a finished quest by it, so a quest started over gets a new one (1..13 here: 0 was used by the first test, mission.rs)
struct QUndo { std::vector<QStep> steps; int reward, stroke, uid; };
static std::vector<QUndo> g_qundo;
static const char* const kQText[5] = { "", "Get to the marked place", "Find everything hidden here", "Defeat the soldiers", "Wait here" };
static void LoadQuest() {
    char f[MAX_PATH]; sprintf_s(f, "%squest.txt", g_proj); FILE* i = nullptr; if (fopen_s(&i, f, "r") || !i) return;
    char w[16]; while (fscanf_s(i, "%15s", w, (unsigned)sizeof w) == 1) {
        QStep q{};
        if (!strcmp(w, "reward")) { if (fscanf_s(i, "%d", &g_qReward) != 1) break; }
        else if (!strcmp(w, "uid")) { if (fscanf_s(i, "%d", &g_qUid) != 1) break; }
        else if (!strcmp(w, "go") && fscanf_s(i, "%f %f %f %f", &q.p[0], &q.p[1], &q.p[2], &q.r) == 4) { q.kind = 1; g_qsteps.push_back(q); }
        else if (!strcmp(w, "collect")) { q.kind = 2; g_qsteps.push_back(q); }
        else if (!strcmp(w, "kill")) { q.kind = 3; g_qsteps.push_back(q); }
        else if (!strcmp(w, "wait") && fscanf_s(i, "%f", &q.r) == 1) { q.kind = 4; g_qsteps.push_back(q); }
    }
    fclose(i); Log("quest: %u steps, reward %d", (unsigned)g_qsteps.size(), g_qReward);
}
static void KeepQuest() {
    Edited(); char f[MAX_PATH]; sprintf_s(f, "%squest.txt", g_proj); FILE* o = OpenNew(f); if (!o) return;
    fprintf(o, "uid %d\nreward %d\n", g_qUid, g_qReward);
    for (auto& q : g_qsteps) { if (q.kind == 1) fprintf(o, "go %.2f %.2f %.2f %.1f\n", q.p[0], q.p[1], q.p[2], q.r); else if (q.kind == 4) fprintf(o, "wait %.0f\n", q.r); else fputs(q.kind == 2 ? "collect\n" : "kill\n", o); }
    CloseNew(o, f);
}
// Sharing (Weather tab): "Share: save a copy" packs the map's own files into MapCreator\shared\<name>.ac4map (one text
// file: "AC4MAP 1", then "@@ <file> <bytes>" and the bytes, per file). Every .ac4map there is offered as "Load: <name>";
// A twice replaces this map with it (the old files go to MapCreator\backup\<time>\ first) and asks for a restart.
static const char* const kShareFiles[] = { "own.txt", "placed.txt", "ground.txt", "settings.txt", "title.txt", "quest.txt", "start.txt", "edge.txt", "changes.txt" };
static std::string ReadAll(const char* f) { std::string r; FILE* in = nullptr; if (fopen_s(&in, f, "rb") || !in) return r; char b[65536]; size_t n; while ((n = fread(b, 1, sizeof b, in)) > 0) r.append(b, n); fclose(in); return r; }
static const char* const kShareMore[] = { "edits.json", "placed_saved.txt", "ground_saved.txt", "removed.txt" };   // with these an own map can be built without the editor (maps.h openShared)
static std::string PackMap(int& n, const char* proj = g_proj, bool whole = false) {
    std::string pack = "AC4MAP 1\n"; n = 0;
    for (auto fn : kShareFiles) { char src[MAX_PATH]; sprintf_s(src, "%s%s", proj, fn); if (GetFileAttributesA(src) == INVALID_FILE_ATTRIBUTES) continue; std::string b = ReadAll(src); char h[96]; sprintf_s(h, "@@ %s %u\n", fn, (unsigned)b.size()); pack += h; pack += b; pack += "\n"; ++n; }
    if (whole) { char own[MAX_PATH]; sprintf_s(own, "%sown.txt", proj); if (GetFileAttributesA(own) != INVALID_FILE_ATTRIBUTES)
        for (auto fn : kShareMore) { char src[MAX_PATH]; sprintf_s(src, "%s%s", proj, fn); if (GetFileAttributesA(src) == INVALID_FILE_ATTRIBUTES) continue; const std::string b = ReadAll(src); char h[96]; sprintf_s(h, "@@ %s %u\n", fn, (unsigned)b.size()); pack += h; pack += b; pack += "\n"; } }
    return pack;
}
static bool WriteAll(const char* f, const std::string& b) { FILE* o = OpenNew(f, "wb"); if (!o) return false; fwrite(b.data(), 1, b.size(), o); return CloseNew(o, f); }
static bool ShareExport(std::string& out, const char* proj = g_proj, const std::string& title = g_title) {
    FlushFiles(true); char d[MAX_PATH]; sprintf_s(d, "%sshared", g_work); CreateDirectoryA(d, nullptr);
    std::string nm = title.empty() ? std::string("My map") : title; for (auto& c : nm) if (strchr("\\/:*?\"<>|", c)) c = '_';
    SYSTEMTIME t; GetLocalTime(&t); char f[MAX_PATH]; sprintf_s(f, "%s\\%s %04d-%02d-%02d %02d%02d.ac4map", d, nm.c_str(), t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute);
    int n; const std::string pack = PackMap(n, proj, true); if (!WriteAll(f, pack)) return false;
    out = f + strlen(g_work); Log("share: wrote %s, %d files, %u bytes", f, n, (unsigned)pack.size()); return true;
}
// Every save keeps a copy of the map as it was then: MapCreator\backup\<the map, or editor>\<date time>.ac4map, the newest 12.
// The Weather tab offers the newest of them as "Go back to: ...", opened the way a shared map is.
enum { kBackups = 12, kBackupsShown = 6 };
static const char* BackupDir() { static char d[64]; if (g_app == 0) return "backup\\editor"; sprintf_s(d, "backup\\%s", g_loaded.c_str()); return d; }
static std::vector<std::string> Backups() {   // newest first
    std::vector<std::string> v; char m[MAX_PATH]; sprintf_s(m, "%s%s\\*.ac4map", g_work, BackupDir()); WIN32_FIND_DATAA fd; HANDLE h = FindFirstFileA(m, &fd);
    if (h != INVALID_HANDLE_VALUE) { do v.push_back(fd.cFileName); while (FindNextFileA(h, &fd)); FindClose(h); }
    std::sort(v.rbegin(), v.rend()); return v;
}
static void KeepBackup() {
    char d[MAX_PATH]; sprintf_s(d, "%sbackup", g_work); CreateDirectoryA(d, nullptr); sprintf_s(d, "%s%s", g_work, BackupDir()); CreateDirectoryA(d, nullptr);
    int n; const std::string pack = PackMap(n); if (!n) return;
    auto old = Backups(); char f[MAX_PATH];
    if (!old.empty()) { sprintf_s(f, "%s\\%s", d, old[0].c_str()); if (ReadAll(f) == pack) return; }   // nothing new since the last one
    SYSTEMTIME t; GetLocalTime(&t); sprintf_s(f, "%s\\%04d-%02d-%02d %02d.%02d.%02d.ac4map", d, t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
    if (!WriteAll(f, pack)) return; Log("backup: %s", f);
    for (size_t i = kBackups - 1; i < old.size(); ++i) { sprintf_s(f, "%s\\%s", d, old[i].c_str()); DeleteFileA(f); strcpy_s(f + strlen(f) - 7, 8, ".json"); DeleteFileA(f); }
}
// The forge and cell names in own.txt go into a command line and a file path, and a map file can come from anyone.
static bool PlainName(const std::string& n, const char* also) { return !n.empty() && n.size() < 100 && std::all_of(n.begin(), n.end(), [&](char c) { return isalnum((unsigned char)c) || strchr(also, c); }) && n.find("..") == std::string::npos; }
static bool OwnFileOk(const std::string& t) {   // lines: forge, its top cell, the "own" object
    std::vector<std::string> l; size_t a = 0; while (l.size() < 3 && a < t.size()) { size_t e = t.find('\n', a); if (e == std::string::npos) e = t.size(); std::string q = t.substr(a, e - a); while (!q.empty() && q.back() == '\r') q.pop_back(); l.push_back(q); a = e + 1; }
    return l.size() == 3 && PlainName(l[0], "_.") && l[0].size() > 6 && !_stricmp(l[0].c_str() + l[0].size() - 6, ".forge") && PlainName(l[1], "_") && l[2][0] == '{';
}
// file: under MapCreator\. False: why says what is wrong, and this map is untouched.
static bool ShareImport(const std::string& file, const char*& why) {
    why = "That map file could not be read";
    char f[MAX_PATH]; sprintf_s(f, "%s%s", g_work, file.c_str()); const std::string p = ReadAll(f);
    if (p.compare(0, 9, "AC4MAP 1\n") != 0) { Log("share: %s is not a map file", f); return false; }
    struct Part { std::string n, b; }; std::vector<Part> parts; size_t at = 9; bool own = false;
    while (at < p.size()) {
        if (p.compare(at, 3, "@@ ") != 0) return false;
        const size_t e = p.find('\n', at); if (e == std::string::npos) return false;
        char fn[64] = {}; unsigned len = 0; if (sscanf_s(p.substr(at, e - at).c_str(), "@@ %63s %u", fn, (unsigned)sizeof fn, &len) != 2 || len > p.size() - e - 1) return false;
        bool ok = false; for (auto k : kShareFiles) if (!strcmp(k, fn)) ok = true; bool more = false; for (auto k : kShareMore) if (!strcmp(k, fn)) more = true; if (!ok && !more) return false;   // only the map's own files, never a path
        for (auto& q : parts) if (q.n == fn) return false;
        at = e + 1 + len + 1; if (more) continue;   // for a map of its own; here the editor writes them itself
        parts.push_back({ fn, p.substr(e + 1, len) });
        if (!strcmp(fn, "own.txt")) { own = true; if (!OwnFileOk(parts.back().b)) { Log("share: %s has a strange own.txt", f); return false; } }
    }
    if (parts.empty()) return false;
    if (own != OwnMap()) { why = own ? "That is a Map Creator map: open it in the Map Creator" : "That was made in the Map Editor: open it there"; return false; }   // without own.txt the own map would be gone
    FlushFiles(true);
    // the old map whole in the backup folder first, then the new files beside the old ones, then the swap
    SYSTEMTIME t; GetLocalTime(&t); char bk[MAX_PATH], src[MAX_PATH], dst[MAX_PATH]; sprintf_s(bk, "%sbackup", g_work); CreateDirectoryA(bk, nullptr);
    sprintf_s(bk, "%sbackup\\%04d-%02d-%02d %02d%02d%02d", g_work, t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond); CreateDirectoryA(bk, nullptr);
    why = "This map could not be backed up, so nothing was opened";
    for (auto fn : kShareFiles) { sprintf_s(src, "%s%s", g_proj, fn); sprintf_s(dst, "%s\\%s", bk, fn); if (GetFileAttributesA(src) != INVALID_FILE_ATTRIBUTES && !CopyFileA(src, dst, FALSE)) { Log("share: backup of %s failed (%lu)", src, GetLastError()); return false; } }
    why = "The map's files could not be written (the old ones are in MapCreator\\backup)";
    for (auto& q : parts) { sprintf_s(dst, "%s%s.in", g_proj, q.n.c_str()); if (!WriteAll(dst, q.b)) return false; }
    if (ReadCount("ground_saved.txt") > 0 || ReadCount("removed.txt") > 0) KeepCount("ground_other.txt", 1);   // the installed land has other touches in it: these must not go on top of them (LoadGround)
    KeepCount("placed_saved.txt", 0); KeepCount("ground_saved.txt", 0);   // none of it is in the installed map yet
    for (auto fn : kShareFiles) {
        bool in = false; for (auto& q : parts) if (q.n == fn) in = true;
        sprintf_s(src, "%s%s.in", g_proj, fn); sprintf_s(dst, "%s%s", g_proj, fn);
        if (in) { if (!MoveFileExA(src, dst, MOVEFILE_REPLACE_EXISTING)) Log("share: %s not replaced (%lu)", dst, GetLastError()); } else DeleteFileA(dst);
    }
    Log("share: loaded %s (%u files), old map kept in %s", f, (unsigned)parts.size(), bk); return true;
}
static void AddShareItems() {   // again after a save: it made a backup
    auto& v = g_ed.lib[kTabWeather]; v.erase(std::remove_if(v.begin(), v.end(), [](const LibItem& l) { return l.kind == "share" || l.kind == "load"; }), v.end());
    { LibItem li{}; li.kind = "share"; li.name = "Share: copy to send"; v.push_back(li); }
    auto offer = [&](const char* dir, const char* what, const std::string& file) { LibItem li{}; li.kind = "load"; li.look = std::string(dir) + "\\" + file; li.name = what + file.substr(0, file.size() - 7); v.push_back(li); };
    auto old = Backups(); for (size_t i = 0; i < old.size() && i < kBackupsShown; ++i) offer(BackupDir(), "Go back to: ", old[i]);
    char m[MAX_PATH]; sprintf_s(m, "%sshared\\*.ac4map", g_work); WIN32_FIND_DATAA fd; HANDLE h = FindFirstFileA(m, &fd); int n = 0;
    if (h != INVALID_HANDLE_VALUE) { do { offer("shared", "Load: ", fd.cFileName); ++n; } while (n < 64 && FindNextFileA(h, &fd)); FindClose(h); }
    Log("share: %d map files and %u backups offered", n, (unsigned)old.size());
}
static void AddQuestItems() {
    LoadQuest();
    static const struct { const char* n; int k; } G[] = { { "Goal: Reach a spot", 1 }, { "Goal: Find items", 2 }, { "Goal: Defeat soldiers", 3 }, { "Goal: Wait 30 s", 4 }, { "Reward: reales", 5 }, { "Goal: Start over", 6 } };
    int at = 0; for (auto& g : G) { LibItem li{}; li.kind = "goal"; li.name = g.n; li.src[0] = (float)g.k; g_ed.lib[kTabQuests].insert(g_ed.lib[kTabQuests].begin() + at++, li); }
}
static void AddTimeItems() {
    // Names from how each preset looked at the fort (wx_p*, wx_q*, wx_s* pictures), not from game data.
    static const char* const WN[5] = { "Sunny", "Fair", "Wet", "Storm", "Rain" };
    for (int k = 0; k < 5; ++k) { LibItem li{}; li.kind = "weather"; li.name = std::string("Weather: ") + WN[k]; li.src[0] = (float)k; g_ed.lib[kTabWeather].push_back(li); }
    static const struct { const char* n; float h; } T[] = { { "Dawn  6:00", 6 }, { "Morning  9:00", 9 }, { "Noon  12:00", 12 }, { "Afternoon  15:30", 15.5f },
        { "Sunset  18:30", 18.5f }, { "Dusk  20:00", 20 }, { "Night  23:00", 23 }, { "Midnight  0:00", 0 }, { "Clock: keep this time", -2 }, { "Clock: let time run", -1 } };
    for (auto& t : T) { LibItem li{}; li.kind = "time"; li.name = t.n; li.src[0] = t.h; g_ed.lib[kTabWeather].push_back(li); }
    // Fog: the distance multiplier of the world's fog (WorldFog +0x60, 1 = the game's); smaller = the fog comes closer.
    static const struct { const char* n; float m; } FG[] = { { "Fog: the game's own", -1 }, { "Fog: clear air", 3.0f }, { "Fog: light haze", 0.6f }, { "Fog: misty", 0.25f }, { "Fog: thick", 0.1f }, { "Fog: pea soup", 0.04f } };
    for (auto& g : FG) { LibItem li{}; li.kind = "fog"; li.name = g.n; li.src[0] = g.m; g_ed.lib[kTabWeather].push_back(li); }
    // The colour of the haze (with the fog above it decides how much of the land it covers).
    static const struct { const char* n; LONG c; } AIR[] = { { "Air: the game's own", -1 }, { "Air: golden dusk", 0xFFC870 }, { "Air: swamp green", 0x7C9A5A },
        { "Air: storm grey", 0x7A8088 }, { "Air: cold blue", 0x6E9EFF }, { "Air: blood red", 0xC8463C }, { "Air: night ink", 0x1E2638 } };
    for (auto& a : AIR) { LibItem li{}; li.kind = "air"; li.name = a.n; li.src[0] = (float)a.c; g_ed.lib[kTabWeather].push_back(li); }
    if (!g_typeCsOk) { InitializeCriticalSection(&g_typeCs); g_typeCsOk = true; }
    LoadTitle(); { LibItem li{}; li.kind = "name"; li.name = NameLabel(); g_ed.lib[kTabWeather].insert(g_ed.lib[kTabWeather].begin(), li); }
    AddQuestItems();
    if (OwnMap()) { LoadStart(); LibItem li{}; li.kind = "start"; li.name = "Edward arrives here"; g_ed.lib[kTabWeather].insert(g_ed.lib[kTabWeather].begin() + 1, li); }
    if (g_app == 0) { LibItem li{}; li.kind = "edge"; li.name = "Play area edge"; g_ed.lib[kTabWeather].push_back(li); }   // the Map Editor has no Terrain tab, where the Map Creator keeps it
    AddShareItems();
}
// Everything else in the game: MapCreator\catalog.txt (tools/mkcatalog.py, from Map Studio's lending list: the props, town people,
// guards and animals of all six maps that pass the studio's copy checks): "kind\tfrom\tcell\thexid\tname". Not loaded here, so
// no live preview: a placement is a marker, and the saved map copies the object from its own map (build-mod "from").
// Pictures: MapCreator\pics\<HEXID>.png (tools/thumbs.js, rendered from the game's meshes and textures).
// Sizes for the picture preview (tools/thumbs.js radii(): "HEXID r zmin zmax", object frame, Z up). The picture was rendered
// with the bounding sphere filling it (fov 30, distance r / sin 15), so on screen it is 2r wide at the sphere's centre.
struct Size3 { float r, zmin, zmax; };
// Pieces whose collision shape is in none of the files that come along with them (crates/ac4map/data/noshape_*.txt, scanned over
// 71,777 bodies 2026-12-28): the game reads the empty reference and its loading thread dies, so a map with one never finishes
// loading. And the cells that hold one: never loaded for a live look (their other pieces are fine in a saved map).
static bool NoShape(uint64_t id) { if (id == 0xC6C712226) return true; if (g_app == 1) for (uint64_t b : { 0x97540D43Cull, 0x98D786C28ull, 0xC7A8B7A86ull }) if (id == b) return true; return false; }
static bool NoShapeCell(uint64_t cell) { if (cell == 0x60B30A480) return true; if (g_app == 1) for (uint64_t b : { 0x373CA8E16ull, 0x373CA9E34ull, 0x6A8ED16DEull, 0x6A8ED2821ull, 0x6A8ED28A1ull }) if (cell == b) return true; return false; }
static std::unordered_map<uint64_t, Size3> g_sizes;
static void LoadSizes() {
    char f[MAX_PATH]; sprintf_s(f, "%sradii.txt", g_work); FILE* in = nullptr;
    if (fopen_s(&in, f, "r") || !in) return;
    char h[24]; Size3 z;
    while (fscanf_s(in, "%23s %f %f %f", h, (unsigned)sizeof h, &z.r, &z.zmin, &z.zmax) == 4) g_sizes[_strtoui64(h, nullptr, 16)] = z;
    fclose(in); Log("sizes: %u", (unsigned)g_sizes.size());
}
// How far a piece is raised so that it stands on the ground: one whose origin is in its middle (more than 40% of its height
// hangs below, 209 of 761: arches, wall parts) would stand half sunk. Less than that, or
// more than 3 m (quay walls), is a foundation and stays in the ground.
static float StandUp(uint64_t id) {
    auto z = g_sizes.find(id); if (z == g_sizes.end()) return 0; const float h = z->second.zmax - z->second.zmin;
    return z->second.zmin < 0 && h > 0.05f && -z->second.zmin > h * 0.4f && z->second.zmin > -3.05f ? -z->second.zmin : 0;
}
// Gray silhouettes (tools/thumbs.js sils(): MapCreator\sil\<HEXID>.bin, u32 n + n triangles of 9 f32, object frame).
static std::unordered_map<uint64_t, std::vector<float>> g_sils;
static const std::vector<float>* Silhouette(uint64_t id) {
    auto it = g_sils.find(id);
    if (it == g_sils.end()) {
        std::vector<float> v; char f[MAX_PATH]; sprintf_s(f, "%ssil\\%llX.bin", g_work, (unsigned long long)id); FILE* in = nullptr;
        if (!fopen_s(&in, f, "rb") && in) { uint32_t n = 0; if (fread(&n, 4, 1, in) == 1 && n <= 4000) { v.resize(n * 9); if (fread(v.data(), 36, n, in) != n) v.clear(); } fclose(in); }
        it = g_sils.emplace(id, std::move(v)).first;
    }
    return it->second.empty() ? nullptr : &it->second;
}
// The middle of an object seen from above (its silhouette's box, object frame): placing puts this on the cursor, not
// the object's own origin (some sit metres off their middle). 0,0 without a silhouette.
static std::unordered_map<uint64_t, std::pair<float, float>> g_mids;
static std::pair<float, float> Middle(uint64_t id) {
    auto it = g_mids.find(id); if (it != g_mids.end()) return it->second;
    std::pair<float, float> m{ 0, 0 };
    if (auto* v = Silhouette(id)) { float lo[2] = { 1e9f, 1e9f }, hi[2] = { -1e9f, -1e9f };
        for (size_t i = 0; i + 2 < v->size(); i += 3) for (int k = 0; k < 2; ++k) { lo[k] = (std::min)(lo[k], (*v)[i + k]); hi[k] = (std::max)(hi[k], (*v)[i + k]); }
        if (lo[0] <= hi[0]) m = { (lo[0] + hi[0]) / 2, (lo[1] + hi[1]) / 2 }; }
    return g_mids[id] = m;
}
// Every catalog row by id (brush pieces are placed from it whatever the library shows), and each object's colour
// (MapCreator\colors.txt, the mean of its picture: tints its silhouette once placed).
struct CatRow { std::string name, cell, from; bool prop = false, life = false; };
static bool LifeKind(const char* k) { return !strcmp(k, "guard") || !strcmp(k, "people") || !strcmp(k, "animal"); }
static std::unordered_map<uint64_t, CatRow> g_catById;
static std::unordered_map<uint64_t, unsigned> g_colors;
// Ground brushes (tools/mkbrushes.py -> MapCreator\brushes.txt "Name|scatter or tile|spacing|hexid,..."): on the Paint
// tab; hold A to paint pieces onto the ground inside the circle, triggers size the circle.
struct Brush { std::string name; bool tile; float spacing; std::vector<uint64_t> ids; };
static std::vector<Brush> g_brushes;
static float g_brushR = 4.0f;
// The cave tool: tunnel pieces with an entry and an exit (measured from each piece's shape, MapCreator\sil, 2026-12-17:
// the tunnel is 6.2 m wide; the 9 m piece runs y 0..9, the turn opens at x -9.1 (y 0) and y 9.05 (x 0), the climb
// rises 9 m over 18 m, the crossing opens 9.5 m out on each side). A piece laid on the Caves tab starts where the
// last one ended (RB + Y: chain on / off), so tunnels join end to end.
struct Socket { const char* label; const char* piece; float in[3], hin, out[3], hout; };   // headings in degrees, 0 = local +y
static const Socket kSockets[] = {
    { "Tunnel: straight 9 m",   "CAR_C_Cave_Tunnel_9m_01A",          { 0, 0, 0 },     0, { 0, 9, 0 },     0 },
    { "Tunnel: turn right",     "CAR_C_Cave_Tunnel_90Turn_01A",      { -9.1f, 0, 0 }, 0, { 0, 9.05f, 0 }, -90 },
    { "Tunnel: turn left",      "CAR_C_Cave_Tunnel_90Turn_01A",      { 0, 9.05f, 0 }, 90, { -9.1f, 0, 0 }, 180 },
    { "Tunnel: climb 9 m",      "CAR_C_Cave_Tunnel_Elevation9m_01",  { 0, 0, 0 },     0, { 0, 18, 9 },    0 },
    { "Tunnel: drop 9 m",       "CAR_C_Cave_Tunnel_Elevation9m_01",  { 0, 18, 9 },  180, { 0, 0, 0 },   180 },
    { "Tunnel: crossing",       "CAR_C_Cave_Tunnel_JunctionX_01A",   { 0, -9.5f, 0 }, 0, { 0, 9.4f, 0 },  0 },
};
struct Chain { bool ok; float p[3], yaw; };   // where the next tunnel piece starts, and its heading (radians)
static Chain g_chain{}; static bool g_chainOn = true;
static void LoadCaveKit(); static void AddGroundItems(); static void LoadGround(); static void ReplayGround(); static void LoadPlaced(); static void CheckUnsaved(); static void LoadSets();
struct Socket; struct Chain; static void SocketPose(const Socket&, const Chain&, float*, float&, Chain&);
static void LoadBrushes() {
    char f[MAX_PATH]; sprintf_s(f, "%scolors.txt", g_work); FILE* in = nullptr;
    if (!fopen_s(&in, f, "r") && in) { char h[24]; int r, g, b; while (fscanf_s(in, "%23s %d %d %d", h, (unsigned)sizeof h, &r, &g, &b) == 4) g_colors[_strtoui64(h, nullptr, 16)] = IM_COL32_(r, g, b); fclose(in); }
    sprintf_s(f, "%scatalog.txt", g_work);
    if (!fopen_s(&in, f, "r") && in) {
        char line[512];
        while (fgets(line, sizeof line, in)) {
            char* c[5] = {}; int k = 0; c[k++] = line;
            for (char* q = line; *q && k < 5; ++q) if (*q == '\t') { *q = 0; c[k++] = q + 1; }
            if (k < 5) continue; char* nl = strpbrk(c[4], "\r\n"); if (nl) *nl = 0;
            g_catById.emplace(_strtoui64(c[3], nullptr, 16), CatRow{ c[4], c[2], c[1], !strcmp(c[0], "prop"), LifeKind(c[0]) });
        }
        fclose(in);
    }
    sprintf_s(f, "%sbrushes.txt", g_work);
    if (fopen_s(&in, f, "r") || !in) { Log("brushes: none"); return; }
    char line[2048]; std::vector<LibItem> items;
    while (fgets(line, sizeof line, in)) {
        char* c[4] = {}; int k = 0; c[k++] = line;
        for (char* q = line; *q && k < 4; ++q) if (*q == '|') { *q = 0; c[k++] = q + 1; }
        if (k < 4) continue;
        Brush b{ c[0], !strcmp(c[1], "tile"), (float)atof(c[2]) };
        for (char* t = strtok(c[3], ",\r\n"); t; t = strtok(nullptr, ",\r\n")) { const uint64_t id = _strtoui64(t, nullptr, 16); if (g_catById.count(id)) b.ids.push_back(id); }
        if (b.ids.empty()) continue;
        LibItem li{}; li.kind = "brush"; li.name = "Brush: " + b.name; li.src[0] = (float)g_brushes.size(); li.id = b.ids[0];   // id: its first piece, for the picture
        static const float I[12] = { 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0 }; memcpy(li.rows, I, sizeof I);
        g_brushes.push_back(b); items.push_back(li);
    }
    fclose(in);
    g_ed.lib[kTabPaint].insert(g_ed.lib[kTabPaint].begin(), items.begin(), items.end());
    Log("brushes: %u, colours %u", (unsigned)g_brushes.size(), (unsigned)g_colors.size());
    for (int T : { kTabObjects, kTabMisc, kTabPlants }) { LibItem li{}; li.kind = "erase"; li.name = "Delete tool"; g_ed.lib[T].insert(g_ed.lib[T].begin(), li); }
    LoadCaveKit(); LoadSets(); AddGroundItems(); LoadGround(); InterlockedExchange(&g_gReplay, 1); LoadPlaced(); CheckUnsaved();
    g_sessionStroke = g_stroke;   // what is older than this came from the saved map: undo stops there
}

// Ground brushes (Terrain tab): shape the map's own ground and choose what it is made of. Saved as build-mod
// "ground": {"sculpt": [...], "paint": [...]} (crates/ac4map ground.rs Stroke, paint.rs Dab) - the game's terrain
// itself is rewritten (heights, collision, walkable ground, surface layers), so it needs an own island map
// (MapCreator\own.txt). Every touch goes to MapCreator\ground.txt. The live view: the new shape as a mesh of lines,
// worked out here the way ground.rs does it, from the ground's height under each 2 m point.
struct GLine { std::string op; float x, y, r, s, level; int stroke; bool paint; };
static std::vector<GLine> g_ground;
static std::map<std::pair<int, int>, float> g_tunnelMouths;
static std::vector<std::pair<float, float>> g_mouthDabs;   // the middle of each tunnel mouth: painted rock   // squares in front of open tunnel ends: floor
static std::map<std::pair<int, int>, std::pair<float, float>> g_tunnelHoles;   // squares under tunnel pieces: floor, roof (worked out when saving)
// Touches already in the installed map (MapCreator\ground_saved.txt, written by a save): the game shows them, so the
// live view draws only the touches after them (it starts from the ground as the game has it).
static size_t g_baked;
static std::map<std::pair<int, int>, float> g_gbase, g_gz;
static std::map<std::pair<int, int>, int> g_gpaint;   // 2 m points a surface brush covered (fully), and which surface
static const char* const kGroundOps[] = { "land", "raise", "lower", "flatten", "smooth", "rough", "hills", "crags", "erode" };
static const char* const kGroundNames[] = { "Ground: create land", "Ground: raise", "Ground: lower", "Ground: flatten", "Ground: smooth", "Ground: rough up",
    "Ground: rolling hills", "Ground: rocky crags", "Ground: weather it (erode)" };
enum { kGroundN = 9 };
struct Surface { const char* name; const char* kind; unsigned rgb; };
static const Surface kSurfaces[] = {
    { "Surface: grass and moss", "moss", IM_COL32_(120, 190, 90) }, { "Surface: dirt path", "dirt", IM_COL32_(190, 150, 100) },
    { "Surface: stone", "rock", IM_COL32_(185, 185, 180) },         { "Surface: sand", "sand", IM_COL32_(235, 215, 160) },
    { "Surface: rough sand", "roughsand", IM_COL32_(210, 190, 140) }, { "Surface: wet sand", "wetsand", IM_COL32_(170, 150, 110) },
    { "Surface: mud", "mud", IM_COL32_(130, 100, 70) },              { "Surface: dead leaves", "leaves", IM_COL32_(170, 120, 60) },
    // other islands' ground (crates/ac4map paint.rs FOREIGN): its textures come along with the map on save
    { "Surface: eroded soil (Principe)", "eroded", IM_COL32_(185, 110, 70) },       { "Surface: forest floor (Principe)", "pleaves", IM_COL32_(200, 140, 70) },
    { "Surface: beach sand (Principe)", "psand", IM_COL32_(225, 200, 150) },        { "Surface: wet beach sand (Principe)", "pwetsand", IM_COL32_(160, 140, 105) },
    { "Surface: swamp moss (Charleston)", "swampmoss", IM_COL32_(95, 120, 60) },    { "Surface: moss (Charleston)", "moss2", IM_COL32_(110, 150, 70) },
    { "Surface: lawn (Charleston)", "lawn", IM_COL32_(100, 170, 70) },              { "Surface: garden gravel (Charleston)", "gravel", IM_COL32_(165, 155, 140) },
    { "Surface: jungle floor (Providencia)", "jungleleaves", IM_COL32_(140, 105, 60) },
    { "Surface: cliff rock (rock formations)", "cliff", IM_COL32_(150, 140, 125) }, { "Surface: dark rough rock (rock formations)", "darkrock", IM_COL32_(90, 85, 80) },
};
static float g_strokeLevel, g_ringC[3]; static bool g_ringOk;
// Rolling noise 0..1, as crates/ac4map ground.rs noise(): hills come out uneven like the island's own.
static float Lattice(int i, int j) { const uint32_t h = ((uint32_t)i * 73856093u ^ (uint32_t)j * 19349663u) * 2654435761u; return (float)(h >> 8) / 16777216.0f; }
static float Value2(float x, float y) {
    const float fx = floorf(x), fy = floorf(y); const int i = (int)fx, j = (int)fy; float u = x - fx, v = y - fy;
    u = u * u * (3 - 2 * u); v = v * v * (3 - 2 * v);
    const float a = Lattice(i, j) + (Lattice(i + 1, j) - Lattice(i, j)) * u, b = Lattice(i, j + 1) + (Lattice(i + 1, j + 1) - Lattice(i, j + 1)) * u;
    return a + (b - a) * v;
}
static float Noise2(float x, float y) { return 0.65f * Value2(x / 24.0f, y / 24.0f) + 0.35f * Value2(x / 9.0f + 17.0f, y / 9.0f - 5.0f); }
static float GroundFalloff(float d, float r) { float t = 1.0f - d / (r > 0.01f ? r : 0.01f); t = t < 0 ? 0 : t > 1 ? 1 : t; return t * t * (3 - 2 * t); }
static float g_flood = NAN;   // the own map's blank sea floor, if it has one
static float BaseZ(int gx, int gy) {
    auto it = g_gbase.find({ gx, gy }); if (it != g_gbase.end()) return it->second;
    const float a[3] = { gx * 2.0f, gy * 2.0f, 400.0f }, b[3] = { gx * 2.0f, gy * 2.0f, -60.0f }; Cursor hit{};
    float z = CastRay(a, b, hit) ? hit.p[2] : NAN;
    if (z != z && g_flood == g_flood) z = g_flood;   // missed: deep floor is not solid
    g_gbase[{ gx, gy }] = z; return z;
}
// Drawing runs on the pad thread: it reads only heights found already (rays are cast on the camera thread).
static float SeenZ(int gx, int gy) { auto it = g_gz.find({ gx, gy }); if (it != g_gz.end()) return it->second; auto jt = g_gbase.find({ gx, gy }); return jt != g_gbase.end() ? jt->second : NAN; }
static float SmoothZ(float x, float y) {   // the height between the 2 m points; next to one that is not known, the nearest one's
    const float fx = floorf(x / 2), fy = floorf(y / 2), u = x / 2 - fx, v = y / 2 - fy; const int i = (int)fx, j = (int)fy;
    const float a = SeenZ(i, j), b = SeenZ(i + 1, j), c = SeenZ(i, j + 1), d = SeenZ(i + 1, j + 1);
    if (isnan(a) || isnan(b) || isnan(c) || isnan(d)) return SeenZ((int)floorf(x / 2 + 0.5f), (int)floorf(y / 2 + 0.5f));
    return (a * (1 - u) + b * u) * (1 - v) + (c * (1 - u) + d * u) * v;
}
static float CurZ(int gx, int gy) { auto it = g_gz.find({ gx, gy }); return it != g_gz.end() ? it->second : BaseZ(gx, gy); }
static bool AtTheWheel(void* pl) {   // the player Human's vehicle or ship wheel handle resolves to an object
    __try {
        void* h = ((void*(__cdecl*)(void*))0x013905A0)(pl); if (!h) return false;   // AIEntityHelper::GetHuman
        for (int off : { 0x1A0, 0x1A4 }) { int* hc = *(int**)((uint8_t*)h + off); if (hc && (hc[0] & (hc[2] >> 31))) return true; }
    } __except (1) {}
    return false;
}
static void LiveDirty(int gx, int gy);
void OverlayPaintDab(int kind, float x, float y, float r, float s); void OverlayPaintReset();
static void StepPaint(int kind, float x, float y, float r); static void StepReset();
static int SurfaceOf(const std::string& kind) { for (int i = 0; i < (int)(sizeof kSurfaces / sizeof *kSurfaces); ++i) if (kind == kSurfaces[i].kind) return i; return 0; }
static void ApplyGround(const GLine& k) {
    if (k.paint) {   // paint.rs: full strength inside half the radius, fading out to the rim
        const int kind = SurfaceOf(k.op);
        const int r = (int)ceilf(k.r / 2), cx = (int)floorf(k.x / 2 + 0.5f), cy = (int)floorf(k.y / 2 + 0.5f);
        for (int x = cx - r; x <= cx + r; ++x) for (int y = cy - r; y <= cy + r; ++y) if (hypotf(x * 2.0f - k.x, y * 2.0f - k.y) < k.r * 0.6f) { g_gpaint[{ x, y }] = kind; BaseZ(x, y); }
        if (g_app == 1) { OverlayPaintDab(kind, k.x, k.y, k.r, k.s); StepPaint(kind, k.x, k.y, k.r); }   // and the ground's own look and sound, live
        return;
    }
    const int r = (int)ceilf(k.r / 2), cx = (int)floorf(k.x / 2 + 0.5f), cy = (int)floorf(k.y / 2 + 0.5f);
    std::vector<std::pair<std::pair<int, int>, float>> nw;
    for (int x = cx - r; x <= cx + r; ++x) for (int y = cy - r; y <= cy + r; ++y) {
        const float rr = k.op == "land" ? k.r * (0.7f + 0.5f * Noise2(x * 2.0f * 1.7f + 31.0f, y * 2.0f * 1.7f - 11.0f)) : k.r;   // ground.rs: a ragged coast
        const float f = GroundFalloff(hypotf(x * 2.0f - k.x, y * 2.0f - k.y), rr); if (f <= 0) continue;
        const float z = CurZ(x, y); float v;
        if (k.op == "land") v = isnan(z) ? k.level - (1 - f) * 4 : (std::max)(z, z + (k.level - z) * f);
        else if (isnan(z)) continue;
        else if (k.op == "raise") v = z + k.s * f * (0.3f + 1.4f * Noise2(x * 2.0f, y * 2.0f));
        else if (k.op == "lower") v = z - k.s * f * (0.3f + 1.4f * Noise2(x * 2.0f, y * 2.0f));
        else if (k.op == "rough") v = z + k.s * f * (Noise2(x * 2.0f, y * 2.0f) - 0.5f) * 2.0f;
        else if (k.op == "flatten") v = z + (k.level - z) * (std::min)(1.0f, f * k.s);
        // ground.rs, the same numbers: hills = broad noise, crags = ridged noise (sharp tops), erode = slopes over 0.8 m a step slide down
        else if (k.op == "hills") v = z + k.s * f * 2.0f * Noise2(x * 2.0f, y * 2.0f);
        else if (k.op == "crags") { const float n = 1.0f - fabsf(2.0f * Noise2(x * 4.0f + 7.0f, y * 4.0f - 3.0f) - 1.0f); v = z + k.s * f * 3.0f * n * n; }
        else if (k.op == "erode") {
            float lo = z; const int d[4][2] = { { -1, 0 }, { 1, 0 }, { 0, -1 }, { 0, 1 } };
            for (auto& q : d) { const float w = CurZ(x + q[0], y + q[1]); if (!isnan(w) && w < lo) lo = w; }
            v = z - (std::max)(0.0f, z - lo - 0.8f) * 0.5f * (std::min)(1.0f, f * k.s * 2.0f);
        }
        else if (k.op == "smooth") {
            float sum = 0; int n = 0; const int d[4][2] = { { -1, 0 }, { 1, 0 }, { 0, -1 }, { 0, 1 } };
            for (auto& q : d) { const float w = CurZ(x + q[0], y + q[1]); if (!isnan(w)) { sum += w; ++n; } }
            if (!n) continue; v = z + (sum / n - z) * (std::min)(1.0f, f * k.s);
        } else continue;
        nw.push_back({ { x, y }, v < -60 ? -60 : v > 160 ? 160 : v });   // ground.rs LIVE_LOW / LIVE_HIGH: live ground stays in its tall tree
    }
    for (auto& p : nw) { g_gz[p.first] = p.second; LiveDirty(p.first.first, p.first.second); }
}
static void SaveGround() { Edited(); g_grDirty = true; }   // FlushFiles writes it
static bool WriteGround() {
    if (!g_grDirty) return true;
    char f[MAX_PATH]; sprintf_s(f, "%sground.txt", g_proj); FILE* o = OpenNew(f); if (!o) return false;
    for (auto& k : g_ground) fprintf(o, "%s %s %.2f %.2f %.2f %.3f %.2f %d\n", k.paint ? "P" : "S", k.op.c_str(), k.x, k.y, k.r, k.s, k.level, k.stroke);
    if (!CloseNew(o, f)) return false;
    g_grDirty = false; return true;
}
static void LoadGround() {
    char f[MAX_PATH]; sprintf_s(f, "%sground.txt", g_proj); FILE* in = nullptr;
    if (fopen_s(&in, f, "r") || !in) return;
    char t[4], op[16]; GLine k{};
    while (fscanf_s(in, "%3s %15s %f %f %f %f %f %d", t, (unsigned)sizeof t, op, (unsigned)sizeof op, &k.x, &k.y, &k.r, &k.s, &k.level, &k.stroke) == 8) {
        k.op = op; k.paint = t[0] == 'P'; g_ground.push_back(k); if (k.stroke > g_stroke) g_stroke = k.stroke;
    }
    fclose(in);
    g_grSaved = (std::min)((std::max)(ReadCount("ground_saved.txt"), 0L), (LONG)g_ground.size()); g_baked = (size_t)g_grSaved;
    if (g_app >= 0 && g_runGr[g_app] >= 0) g_baked = (std::min)(g_baked, (size_t)g_runGr[g_app]);
    if (ReadCount("ground_other.txt") > 0) g_baked = g_ground.size();   // a map file opened over another map: its ground shows once it is saved
    Log("ground: %u touches, %u of them in the installed map", (unsigned)g_ground.size(), (unsigned)g_baked);
}
static void ReplayGround() {
    g_gz.clear(); g_gpaint.clear(); OverlayPaintReset(); StepReset(); if (g_baked > g_ground.size()) g_baked = g_ground.size();
    if (g_app == 1) for (size_t i = 0; i < g_baked; ++i) if (g_ground[i].paint) OverlayPaintDab(SurfaceOf(g_ground[i].op), g_ground[i].x, g_ground[i].y, g_ground[i].r, -1);   // materials painted in the saved map keep their place
    for (size_t i = g_baked; i < g_ground.size(); ++i) ApplyGround(g_ground[i]);
}
// Whether a ship comes to a place on an own map (chart.rs): its 48 m square of the sea and 30 m around it must be deep. Told from the
// land that was made: any touch that raises ground reaching in there makes it shallow.
static bool ShipWater(const float p[3]) {
    const float x0 = floorf(p[0] / 48) * 48 - 30, y0 = floorf(p[1] / 48) * 48 - 30, w = 48 + 60;
    for (auto& k : g_ground) { if (k.paint || k.op == "lower" || k.op == "smooth" || k.op == "erode") continue;
        const float dx = (std::max)(x0, (std::min)(x0 + w, k.x)) - k.x, dy = (std::max)(y0, (std::min)(y0 + w, k.y)) - k.y; if (hypotf(dx, dy) < k.r * 1.1f) return false; }
    return true;
}
// Edward's arrival stands on the ground: raised or dug there since the last save, it goes up or down with it (seen 2026-12-28:
// ground raised at the start put him under the island, swimming). A start on a piece above the ground is left alone.
static void StartOnGround() {
    if (g_app != 1 || !g_startOk) return;
    const int i = (int)floorf(g_start[0] / 2), j = (int)floorf(g_start[1] / 2); bool touched = false; float was = -1e9f, top = -1e9f;
    for (int x = i; x < i + 2; ++x) for (int y = j; y < j + 2; ++y) { touched |= g_gz.count({ x, y }) != 0; const float z = SeenZ(x, y); if (isnan(z)) return; top = (std::max)(top, z); auto b = g_gbase.find({ x, y }); if (b != g_gbase.end() && !isnan(b->second)) was = (std::max)(was, b->second); }
    if (!touched || !(top > g_start[2] - 0.3f || (g_start[2] - was < 1.5f && top < g_start[2] - 1.0f))) return;   // top: the highest corner, so a slope does not catch his feet
    const float z = (std::max)(top, 0.0f) + 0.5f; Log("start: the ground there is now %.2f high, arrival %.2f -> %.2f", top, g_start[2], z); g_start[2] = z; KeepStart();
}
static bool GroundPoint(float p[3]);
// Roads (Far Cry's road tool): A at each point; from the last point to this one the ground is levelled from one point's
// height to the other's and painted, as ground touches every metre (the same "flatten" and paint lines a brush makes,
// so undo, save and the built map take them as they are). Made on the pad thread, applied here on the render thread.
struct RoadLeg { float a[3], b[3]; int surface, stroke; bool level; }; static bool g_roadLevel;
static SRWLOCK g_roadLock = SRWLOCK_INIT; static std::vector<RoadLeg> g_roadQ;
// A leg of road follows the ground: its height every metre is the ground's own (as the brushes have left it), evened
// over 9 m along the road so bumps and dips are smoothed away but hills are kept; then flattened to that and painted.
static void LayRoad(const RoadLeg& g) {
    const float len = hypotf(g.b[0] - g.a[0], g.b[1] - g.a[1]); const int n = (std::max)(1, (int)ceilf(len));
    std::vector<float> zs(n + 1), xs(n + 1), ys(n + 1);
    for (int i = 0; i <= n; ++i) {
        const float f = (float)i / n; xs[i] = g.a[0] + (g.b[0] - g.a[0]) * f; ys[i] = g.a[1] + (g.b[1] - g.a[1]) * f;
        float z = CurZ((int)floorf(xs[i] / 2 + 0.5f), (int)floorf(ys[i] / 2 + 0.5f)); if (z != z) z = g.a[2] + (g.b[2] - g.a[2]) * f; zs[i] = z;
    }
    for (int i = 0; i <= n; ++i) {
        float sum = 0; int c = 0; for (int j = (std::max)(0, i - 4); j <= (std::min)(n, i + 4); ++j) { sum += zs[j]; ++c; }
        const float lv = sum / c;
        // Levelling (Adjust, off at first): soft touches, 8 m and a third of the way each, so the road comes out flat (4 cm left at its
        // rim on a slope of one in five) and the banks beside it stay walkable. Hard ones of 3.5 m drew as a ditch in the built map
        // though the ground underfoot was flat (2026-12-18, never explained; these have not been seen in the game yet).
        if (g.level) { GLine f{ "flatten", xs[i], ys[i], 8.0f, 0.35f, lv, g.stroke, false }; g_ground.push_back(f); ApplyGround(f); }
        GLine q{ kSurfaces[g.surface].kind, xs[i], ys[i], 2.6f, 1.0f, 0.0f, g.stroke, true }; g_ground.push_back(q); ApplyGround(q);
    }
    Log("road: laid %d m, height %.1f to %.1f", n, zs.front(), zs.back());
}
static bool g_roadOk; static float g_roadP[3]; static volatile bool g_roadOn;
static void GroundTick() {
    if (InterlockedExchange(&g_gReplay, 0)) ReplayGround();
    { AcquireSRWLockExclusive(&g_roadLock); if (!g_roadQ.empty()) { for (auto& g : g_roadQ) LayRoad(g); g_roadQ.clear(); SaveGround(); } ReleaseSRWLockExclusive(&g_roadLock); }
    if (!g_cam.on || !g_gKind) { g_ringOk = false; return; }
    float gp[3];
    // Held without moving the view: the brush stays on its spot. (Ground that rises under it meets the view's line nearer and
    // nearer, so a hill crept towards the camera, seen 2026-12-28.)
    static float eye[6], spot[2]; static bool fixed; const float now[6] = { g_cam.pos[0], g_cam.pos[1], g_cam.pos[2], g_camFwd[0], g_camFwd[1], g_camFwd[2] };
    bool still = fixed && g_gHeld; for (int k = 0; k < 6 && still; ++k) still = fabsf(now[k] - eye[k]) < (k < 3 ? 0.03f : 0.0005f);
    if (still) { gp[0] = spot[0]; gp[1] = spot[1]; gp[2] = SmoothZ(gp[0], gp[1]); if (isnan(gp[2]) || gp[2] < 0) gp[2] = 0; g_ringOk = true; }
    else { g_ringOk = GroundPoint(gp); memcpy(eye, now, sizeof eye); spot[0] = gp[0]; spot[1] = gp[1]; fixed = g_ringOk; }
    if (g_ringOk) {   // the ring is drawn from heights found here (rays are cast on this thread only), a few new ones a frame
        memcpy(g_ringC, gp, 12); int left = 48;
        for (int k = 0; k < kRing && left > 0; ++k) { const float a = 6.2832f * k / (kRing - 1); const int x = (int)floorf((gp[0] + g_brushR * cosf(a)) / 2), y = (int)floorf((gp[1] + g_brushR * sinf(a)) / 2);
            for (int c = 0; c < 4 && left > 0; ++c) { const std::pair<int, int> at{ x + (c & 1), y + (c >> 1) }; if (!g_gz.count(at) && !g_gbase.count(at)) { BaseZ(at.first, at.second); --left; } } }
    }
    static float last[2]; static int frames;
    const bool pressed = InterlockedExchange(&g_gPressed, 0) != 0;
    if (!g_ringOk || !(g_gHeld || pressed)) return;
    const bool shape = g_gKind == 1, make = g_gKind == 3; const int i = g_gIndex;
    // "Make ground: <material>" (krys 2026-12-19: pick dirt, press A, ground of it props up): each press raises the ground
    // 1.5 m above where you aim (over water: an island 1.5 m high) and covers it with that material; held, it spreads at
    // that height. The same "land" and paint touches as the separate tools, so save, undo and the built map take them.
    if (pressed) { ++g_stroke; g_strokeLevel = make ? (std::max)(gp[2], 0.0f) + 1.5f + g_ed.lift : shape && i == 0 ? 2.0f + g_ed.lift : gp[2]; frames = 1000; Log("ground: %s stroke %d at %.1f %.1f %.1f level %.2f", shape ? kGroundNames[i] : kSurfaces[i].name, g_stroke, gp[0], gp[1], gp[2], g_strokeLevel); }
    if (++frames >= 8 || hypotf(gp[0] - last[0], gp[1] - last[1]) > g_brushR * 0.3f) {
        // Raise, lower and rough up build at a steady 1.5 m a second of holding (was 0.5 m a touch, so a held stick in
        // one spot grew a needle 8 m tall in 2 s). The amount follows the time since the last touch, capped at 0.5 m.
        static DWORD lastAt; const DWORD nowT = GetTickCount(); float sv = shape ? (i == 0 ? 1.0f : 0.5f) : 1.0f;
        if (shape && (kGroundOps[i] == std::string("raise") || kGroundOps[i] == std::string("lower") || kGroundOps[i] == std::string("rough") || kGroundOps[i] == std::string("hills") || kGroundOps[i] == std::string("crags")))
            sv = pressed ? 0.25f : (std::min)(0.5f, (std::max)(0.03f, (nowT - lastAt) * 0.0015f));
        if (make && !pressed && hypotf(gp[0] - last[0], gp[1] - last[1]) < g_brushR * 0.3f) g_strokeLevel += (std::min)(0.5f, (nowT - lastAt) * 0.0012f);   // held in one place: it goes on rising
        lastAt = nowT;
        if (make) { GLine m{ "land", gp[0], gp[1], g_brushR, 1.0f, g_strokeLevel, g_stroke, false }; g_ground.push_back(m); ApplyGround(m); }
        GLine k{ shape ? kGroundOps[i] : kSurfaces[i].kind, gp[0], gp[1], make ? g_brushR * 0.9f : g_brushR, sv, g_strokeLevel, g_stroke, !shape };
        g_ground.push_back(k); ApplyGround(k); SaveGround(); last[0] = gp[0]; last[1] = gp[1]; frames = 0;
    }
}
static void AddGroundItems() {
    std::vector<LibItem> items;
    for (int i = 0; i < (int)(sizeof kSurfaces / sizeof *kSurfaces); ++i) {   // first: one press makes ground of this material
        LibItem li{}; li.kind = "surface"; li.name = std::string("Make ground: ") + (strchr(kSurfaces[i].name, ' ') + 1); li.src[0] = (float)i; li.src[1] = 1; items.push_back(li); }
    for (int i = 0; i < kGroundN; ++i) { LibItem li{}; li.kind = "ground"; li.name = kGroundNames[i]; li.src[0] = (float)i; items.push_back(li); }
    for (int i = 0; i < (int)(sizeof kSurfaces / sizeof *kSurfaces); ++i) { LibItem li{}; li.kind = "surface"; li.name = kSurfaces[i].name; li.src[0] = (float)i; items.push_back(li); }
    static const struct { const char* n; int s; } RD[] = { { "Road: dirt path", 1 }, { "Road: stone road", 2 }, { "Road: sand track", 3 } };
    for (auto& r : RD) { LibItem li{}; li.kind = "road"; li.name = r.n; li.src[0] = (float)r.s; items.push_back(li); }
    { LibItem li{}; li.kind = "edge"; li.name = "Play area edge"; items.push_back(li); }
    g_ed.lib[kTabTerrain].insert(g_ed.lib[kTabTerrain].begin(), items.begin(), items.end());
}
// Where a ground brush works: the cursor, or out over the sea where the view meets the water.
// The view's line walked 1 m at a time until it reaches the ground as the brushes have left it (or the sea), so a
// brush works on land made a moment ago and out over the water alike.
static bool GroundPoint(float p[3]) {
    float prev = 0;
    for (float t = 1; t < 700; t += 1.0f) {
        const float x = g_cam.pos[0] + g_camFwd[0] * t, y = g_cam.pos[1] + g_camFwd[1] * t, z = g_cam.pos[2] + g_camFwd[2] * t;
        const int gx = (int)floorf(x / 2 + 0.5f), gy = (int)floorf(y / 2 + 0.5f);
        float g = z < 320 ? CurZ(gx, gy) : NAN; if (isnan(g) || g < 0) g = isnan(g) ? 0.0f : g < 0 ? (std::max)(g, 0.0f) : g;
        if (z <= g) {   // between the last step and this one: the crossing
            const float f = prev > 0 ? prev / (prev + (g - z)) : 0.0f;
            p[0] = x - g_camFwd[0] * (1 - f); p[1] = y - g_camFwd[1] * (1 - f); p[2] = g; return true;
        }
        prev = z - g;
    }
    return false;
}
// What earlier sessions placed (placed.txt): known again, so undo, tunnel holes and the chain carry on after a restart.
// They are in the saved map already, so they are not drawn.
static unsigned g_maxQuid;
static bool g_cutOff[2];   // by app (1 the Map Creator): the last run of the game ended in the middle of a save
static void CheckUnsaved() {
    // work from an earlier session that was never saved still counts as unsaved
        const bool gone = ReadCount("removed.txt") > 0; char cf[MAX_PATH]; sprintf_s(cf, "%schanged", g_proj);
        if (gone || GetFileAttributesA(cf) != INVALID_FILE_ATTRIBUTES || g_grSaved < (LONG)g_ground.size() || g_plSaved < g_ed.nPlaced) { Edited(); Log("unsaved: %u ground touches and %d pieces are not in the saved map yet%s", (unsigned)(g_ground.size() - g_grSaved), g_ed.nPlaced - (int)g_plSaved, gone ? ", and it holds some that were taken away" : ""); }
        bool& cut = g_cutOff[g_app == 1];
        if (cut) { cut = false; Edited(); Toast(true, "The last save was cut off, so the map is as it was before it - save again"); }
        else if (ReadCount("ground_other.txt") > 0) Toast(true, "This map's ground shows after a save (Menu: Save and restart the game)");
        else if (gone) Toast(true, "The saved map still shows things you removed - save to take them out");
}
static bool g_booted;   // the Map Editor's live-only pieces were loaded at the start of play (BootLive)
static void LoadPlaced() {
    // pieces already in the world from BootLive: the same lines load again below, and take their objects back
    std::vector<PlacedRec> boot(g_ed.placed, g_ed.placed + g_ed.nPlaced); g_ed.nPlaced = 0;
    char line[4096]; int n = 0; auto& lines = PlacedLines();
    if (g_app == 1) g_maxQuid = (std::max)(g_maxQuid, (unsigned)(MapStore::order(g_loaded) % 30) * 256);   // each map its own numbers: a save remembers a quest item by them
    // placed_saved.txt: how many of them the saved map has. Without it (an older save, or none yet): all when a saved map is installed, else none
    LONG saved = ReadCount("placed_saved.txt");
    if (saved < 0) { char mf[MAX_PATH]; strcpy_s(mf, g_work); mf[strlen(mf) - strlen("MapCreator\\")] = 0; const size_t at = strlen(mf); sprintf_s(mf + at, sizeof mf - at, "Mods\\%s\\DataPC_%s.forge", g_mod, g_mod);
        saved = GetFileAttributesA(mf) != INVALID_FILE_ATTRIBUTES ? 1 << 30 : 0; }
    // a line that has the fields but not the numbers would put every piece after it out of step with its line: it goes
    const size_t had = lines.size();
    lines.erase(std::remove_if(lines.begin(), lines.end(), [](const std::string& l) { if (std::count(l.begin(), l.end(), '|') < 3) return false;
        float q[4]; const size_t at = l.find('|', l.find('|') + 1); return sscanf_s(l.c_str() + at + 1, "%f %f %f %f", &q[0], &q[1], &q[2], &q[3]) != 4; }), lines.end());
    if (lines.size() != had) { g_plDirty = true; Log("placed: %u damaged lines dropped", (unsigned)(had - lines.size())); }
    for (auto& ln : lines) {
        if (g_ed.nPlaced >= 4096) break;
        strncpy_s(line, ln.c_str(), _TRUNCATE);
        if (const char* q = strstr(line, "|q:")) { const unsigned u = (unsigned)atoi(q + 3); if (u > g_maxQuid) g_maxQuid = u; }
        char* c[4] = {}; int k = 0; c[k++] = line;
        for (char* q = line; *q && k < 4; ++q) if (*q == '|') { *q = 0; c[k++] = q + 1; }
        if (k < 4) continue;
        PlacedRec r{}; r.label = c[0]; r.id = _strtoui64(c[1], nullptr, 16); float yawDeg = 0;
        if (sscanf_s(c[2], "%f %f %f %f", &r.p[0], &r.p[1], &r.p[2], &yawDeg) != 4) continue;
        r.yaw = yawDeg / 57.2958f; r.baked = n < saved && (g_app < 0 || g_runPl[g_app] < 0 || n < g_runPl[g_app]); r.stroke = ++g_stroke;
        { float m[12]; if (sscanf_s(c[3], "%f %f %f %f %f %f %f %f %f %f %f %f", &m[0], &m[1], &m[2], &m[3], &m[4], &m[5], &m[6], &m[7], &m[8], &m[9], &m[10], &m[11]) == 12 && (fabsf(m[2]) > 0.01f || fabsf(m[6]) > 0.01f)) {
            r.tilted = true; for (int i = 0; i < 3; ++i) for (int j = 0; j < 3; ++j) r.rot[i * 3 + j] = m[i * 4 + j]; } }
        if (k == 4) { const char* q = strstr(c[3], "|r:"); if (q) { r.route = q + 3; const size_t e = r.route.find_first_of("|\r\n"); if (e != std::string::npos) r.route.resize(e); } }
        for (int s = 0; s < (int)(sizeof kSockets / sizeof *kSockets); ++s) if (r.label == kSockets[s].label) r.sock = s + 1;
        g_ed.placed[g_ed.nPlaced++] = r; ++n;
    }
    g_plSaved = (std::min)(saved, (LONG)n);
    for (auto& b : boot) if (b.ent) for (int i = 0; i < g_ed.nPlaced; ++i) { PlacedRec& r = g_ed.placed[i];
        if (!r.ent && r.id == b.id && fabsf(r.p[0] - b.p[0]) < 0.01f && fabsf(r.p[1] - b.p[1]) < 0.01f && fabsf(r.p[2] - b.p[2]) < 0.01f) { r.ent = b.ent; break; } }
    // the chain goes on from the last tunnel piece
    for (int i = g_ed.nPlaced - 1; i >= 0; --i) if (g_ed.placed[i].sock) {
        const PlacedRec& r = g_ed.placed[i]; const Socket& kk = kSockets[r.sock - 1]; const float cs = cosf(r.yaw), sn = sinf(r.yaw);
        Chain st{ true, { r.p[0] + kk.in[0] * cs - kk.in[1] * sn, r.p[1] + kk.in[0] * sn + kk.in[1] * cs, r.p[2] + kk.in[2] }, r.yaw + kk.hin * 0.0174533f };
        float o[3], y; SocketPose(kk, st, o, y, g_chain); break;
    }
    Log("placed: %d from earlier sessions", n);
}
static void LoadCaveKit() {
    std::vector<LibItem> items;
    for (int s = 0; s < (int)(sizeof kSockets / sizeof *kSockets); ++s) {
        for (auto& kv : g_catById) if (kv.second.name == kSockets[s].piece) {
            LibItem li{}; li.kind = "prop"; li.name = kSockets[s].label; li.id = kv.first; li.datafile = kv.second.cell; li.from = kv.second.from; li.src[1] = (float)(s + 1);
            static const float I[12] = { 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0 }; memcpy(li.rows, I, sizeof I);
            items.push_back(li); break;
        }
    }
    g_ed.lib[kTabCaves].insert(g_ed.lib[kTabCaves].begin(), items.begin(), items.end());
    Log("caves: %u tunnel pieces, %u in the tab", (unsigned)items.size(), (unsigned)g_ed.lib[kTabCaves].size());
}
// Where a socket piece goes so its entry meets the chain end, and where it leaves the chain.
static void SocketPose(const Socket& k, const Chain& c, float origin[3], float& yaw, Chain& next) {
    yaw = c.yaw - k.hin * 0.0174533f;
    const float cs = cosf(yaw), sn = sinf(yaw);
    origin[0] = c.p[0] - (k.in[0] * cs - k.in[1] * sn); origin[1] = c.p[1] - (k.in[0] * sn + k.in[1] * cs); origin[2] = c.p[2] - k.in[2];
    next.ok = true; next.p[0] = origin[0] + k.out[0] * cs - k.out[1] * sn; next.p[1] = origin[1] + k.out[0] * sn + k.out[1] * cs; next.p[2] = origin[2] + k.out[2];
    next.yaw = yaw + k.hout * 0.0174533f;
}
static void PlaceRow(uint64_t id, const float at[3], float yaw, int detail) {
    auto it = g_catById.find(id); if (it == g_catById.end() || g_ed.nPlaced >= 4096) return;
    const float c = cosf(yaw), sn = sinf(yaw);
    const float m[16] = { c, sn, 0, 0, -sn, c, 0, 0, 0, 0, 1, 0, at[0], at[1], at[2], 1 };
    g_ed.placed[g_ed.nPlaced++] = { nullptr, { at[0], at[1], at[2] }, Pretty(it->second.name.c_str()), id, yaw, g_stroke };
    AppendPlaced(PlacedText(Pretty(it->second.name), id, at, yaw, m) + it->second.cell + "||f:" + it->second.from + "|l:" + std::to_string(detail) + "\n");
}
// One frame of painting: a few pieces at free spots inside the circle, each on the ground under it.
static void PaintTick(const Brush& b, float yaw, int detail) {
    for (int tries = 0, made = 0; tries < 12 && made < 2; ++tries) {
        float x, y, pyaw;
        if (b.tile) {   // the grid cell (in the brush's turn) nearest a random spot of the circle
            const float a = (rand() / (float)RAND_MAX) * 6.2832f, d = sqrtf(rand() / (float)RAND_MAX) * g_brushR;
            const float rx = g_cursor.p[0] + d * cosf(a), ry = g_cursor.p[1] + d * sinf(a), c = cosf(yaw), sn = sinf(yaw);
            float u = rx * c + ry * sn, v = -rx * sn + ry * c; u = floorf(u / b.spacing + 0.5f) * b.spacing; v = floorf(v / b.spacing + 0.5f) * b.spacing;
            x = u * c - v * sn; y = u * sn + v * c; pyaw = yaw;
        } else {
            const float a = (rand() / (float)RAND_MAX) * 6.2832f, d = sqrtf(rand() / (float)RAND_MAX) * g_brushR;
            x = g_cursor.p[0] + d * cosf(a); y = g_cursor.p[1] + d * sinf(a); pyaw = (rand() / (float)RAND_MAX) * 6.2832f;
        }
        if (hypotf(x - g_cursor.p[0], y - g_cursor.p[1]) > g_brushR + 0.01f) continue;
        bool crowd = false; const float min = b.tile ? b.spacing * 0.5f : b.spacing;
        for (int i = g_ed.nPlaced - 1; i >= 0 && i >= g_ed.nPlaced - 3000 && !crowd; --i)
            if (fabsf(g_ed.placed[i].p[0] - x) < min && fabsf(g_ed.placed[i].p[1] - y) < min && hypotf(g_ed.placed[i].p[0] - x, g_ed.placed[i].p[1] - y) < min) crowd = true;
        if (crowd) continue;
        const float a3[3] = { x, y, g_cursor.p[2] + 3.0f }, b3[3] = { x, y, g_cursor.p[2] - 25.0f }; Cursor hit{};   // from just above the cursor: crowns and roofs overhead are skipped
        if (!CastRay(a3, b3, hit)) continue;
        const float at[3] = { x, y, hit.p[2] };
        PlaceRow(b.ids[rand() % b.ids.size()], at, pyaw, detail); ++made;
    }
}
// Pieces that a saved sea map cannot hold (seabad.txt: they need files of their own island). In the Map Editor they are
// kept live instead: never written into the saved add-on, loaded from their island each time the editor's world starts
// (LoadTick's live pieces), 2026-12-18.
static std::unordered_set<uint64_t> g_liveOnly;
static void LoadCatalog() {
    char f[MAX_PATH]; sprintf_s(f, "%scatalog.txt", g_work); FILE* in = nullptr;
    if (fopen_s(&in, f, "r") || !in) { Log("catalog: %s missing", f); return; }
    std::unordered_map<std::string, int> have;
    for (int t = 0; t < kTabs; ++t) for (auto& l : g_ed.lib[t]) have[l.name] = 1;
    struct C { int tab; LibItem li; };
    std::vector<C> all; char line[512]; int n = 0;
    // On the sea map some items cannot be saved (D:\AC4-MAP\catcheck, 2026-12-17: 889 of 2006 - people of other maps,
    // and parts that need files of their own map): MapCreator\seabad.txt lists them, and they stay out unless the map
    // is an own map (own.txt), where everything can be copied.
    std::unordered_map<uint64_t, int> bad; char ownf[MAX_PATH]; sprintf_s(ownf, "%sown.txt", g_proj);
    if (GetFileAttributesA(ownf) == INVALID_FILE_ATTRIBUTES) {
        char bf[MAX_PATH]; sprintf_s(bf, "%sseabad.txt", g_work); FILE* b = nullptr;
        if (!fopen_s(&b, bf, "r") && b) { char h[32]; while (fscanf_s(b, "%31s", h, (unsigned)sizeof h) == 1) bad[_strtoui64(h, nullptr, 16)] = 1; fclose(b); }
    } else {   // a blank sea floor ("flood" in own.txt): deep floor is not solid (ground.rs DEEP), so rays miss it there
        FILE* o = nullptr; if (!fopen_s(&o, ownf, "r") && o) { char t[2048]; size_t n = fread(t, 1, sizeof t - 1, o); t[n] = 0; fclose(o); if (const char* f = strstr(t, "\"flood\":")) g_flood = (float)atof(f + 8); }
        Log("own map: sea floor %.1f", g_flood);
    }
    int skipped = 0;
    while (fgets(line, sizeof line, in)) {
        char* c[5] = {}; int k = 0; c[k++] = line;
        for (char* q = line; *q && k < 5; ++q) if (*q == '\t') { *q = 0; c[k++] = q + 1; }
        if (k < 5) continue;
        char* nl = strpbrk(c[4], "\r\n"); if (nl) *nl = 0;
        LibItem li{}; li.kind = c[0]; li.from = c[1]; li.datafile = c[2]; li.id = _strtoui64(c[3], nullptr, 16);
        if (NoShape(li.id)) { ++skipped; continue; }
        if (bad.count(li.id)) { if (g_app == 0 && li.kind == "prop") g_liveOnly.insert(li.id); else { ++skipped; continue; } }
        static const float I[12] = { 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0 }; memcpy(li.rows, I, sizeof I);
        int tab;
        if (li.kind == "prop") { li.name = Pretty(c[4]); tab = PropTab(c[4]); }
        else { li.name = LifeLabel(li.kind, c[4]); tab = kTabPeople; }
        if (!li.from.empty()) li.name += " (" + li.from + ")";
        if (li.name.empty() || have.count(li.name)) continue;
        have[li.name] = 1; all.push_back({ tab, li }); ++n;
    }
    fclose(in);
    std::stable_sort(all.begin(), all.end(), [](const C& a, const C& b) { return _stricmp(a.li.name.c_str(), b.li.name.c_str()) < 0; });
    for (auto& c : all) if (g_ed.lib[c.tab].size() < kMaxItems) g_ed.lib[c.tab].push_back(c.li);
    if (skipped) Log("catalog: %d left out (they cannot be saved on the sea map)", skipped);
    Log("catalog: %d more (objects %u, plants %u, people %u)", n, (unsigned)g_ed.lib[kTabObjects].size(), (unsigned)g_ed.lib[kTabPlants].size(), (unsigned)g_ed.lib[kTabPeople].size());
}
static void LoadLife() {
    AddTimeItems();
    char f[MAX_PATH]; sprintf_s(f, "%slife.txt", g_work); FILE* in = nullptr;
    if (fopen_s(&in, f, "r") || !in) { Log("life: %s missing", f); return; }
    char line[512]; int n = 0;
    struct L { float d; LibItem li; int tab; };
    std::vector<L> all;
    while (fgets(line, sizeof line, in)) {
        char* c[5] = {}; int k = 0; c[k++] = line;
        for (char* q = line; *q && k < 5; ++q) if (*q == '\t') { *q = 0; c[k++] = q + 1; }
        if (k < 5) continue;
        LibItem li{}; li.templ = 0; li.kind = c[0]; li.datafile = c[1]; li.id = _strtoui64(c[2], nullptr, 16);
        sscanf_s(c[4], "%f %f %f", &li.src[0], &li.src[1], &li.src[2]);
        static const float I[12] = { 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0 }; memcpy(li.rows, I, sizeof I);
        int tab = kTabPeople;
        if (li.kind == "pickup") continue;   // plain collectibles: the Quests tab places quest items instead
        if (li.kind == "ship") { tab = kTabShips; li.ship = c[3]; li.name = ShipLabel(c[3]); }
        else if (li.kind == "quest") { tab = kTabQuests; li.look = c[4]; li.name = std::string("Quest item - ") + c[3]; li.src[0] = li.src[1] = li.src[2] = 0; }
        else li.name = LifeLabel(li.kind, c[3]);
        const float dx = li.src[0] - g_cam.pos[0], dy = li.src[1] - g_cam.pos[1];
        all.push_back({ li.kind == "ship" ? 0.0f : dx * dx + dy * dy, li, tab }); ++n;
    }
    fclose(in);
    std::stable_sort(all.begin(), all.end(), [](const L& a, const L& b) { return a.d < b.d; });   // sources nearest the camera first
    for (auto& l : all) if (g_ed.lib[l.tab].size() < kMaxItems) g_ed.lib[l.tab].push_back(l.li);
    Log("life: %d lines, %u people, %u ships, %u pickups", n, (unsigned)g_ed.lib[kTabPeople].size(), (unsigned)g_ed.lib[kTabShips].size(), (unsigned)g_ed.lib[kTabQuests].size());
}

// Rotation: rows +0x10/+0x20/+0x30 of the entity matrix (x, y, z axes), then SetPosition (sub_431490 writes +0x40 and
// calls sub_637B40(this+0x10), the matrix-changed update). UNVERIFIED that physics bodies follow the new rows.
// Free turn and tilt (LB + X / Y: 1 degree; LB + d-pad: tilt 5 degrees): a turn of angle a about the unit axis ax
// (Rodrigues), used on the three rows of an object's matrix (each row is one of its axes in the world).
static void RotAbout(float R[9], const float ax[3], float a) {
    const float c = cosf(a), s = sinf(a), t = 1 - c, x = ax[0], y = ax[1], z = ax[2];
    const float r[9] = { t * x * x + c, t * x * y - s * z, t * x * z + s * y, t * x * y + s * z, t * y * y + c, t * y * z - s * x, t * x * z - s * y, t * y * z + s * x, t * z * z + c };
    memcpy(R, r, sizeof r);
}
static void RotRows(float* m, const float R[9]) {   // m: rows of 4 floats
    for (int k = 0; k < 3; ++k) { float* row = m + 4 * k; const float v[3] = { row[0], row[1], row[2] };
        for (int i = 0; i < 3; ++i) row[i] = R[i * 3] * v[0] + R[i * 3 + 1] * v[1] + R[i * 3 + 2] * v[2]; }
}
static float g_tiltP, g_tiltR;   // the hand's tilt, forward and sideways, in its own turn (radians)
static void Pose(void* e, const LibItem& li, float yaw, const float p[3], bool tilt = true) {
    const float c = cosf(yaw), s = sinf(yaw);
    float* m = (float*)((uintptr_t)e + 0x10);
    for (int r = 0; r < 3; ++r) { float* row = m + 4 * r; row[0] = li.rows[r * 3]; row[1] = li.rows[r * 3 + 1]; row[2] = li.rows[r * 3 + 2]; }
    if (tilt && (g_tiltP != 0 || g_tiltR != 0)) { float R[9]; const float X[3] = { 1, 0, 0 }, Y[3] = { 0, 1, 0 }; RotAbout(R, Y, g_tiltR); RotRows(m, R); RotAbout(R, X, g_tiltP); RotRows(m, R); }
    for (int r = 0; r < 3; ++r) { float* row = m + 4 * r; const float x = row[0], y = row[1]; row[0] = c * x - s * y; row[1] = s * x + c * y; }
    SetPos(e, p);
}
// LB + d-pad on a selected piece or the hand: which tilt (axis 0: forward / back about its right side, 1: sideways), or -1.
static int TiltPress(uint16_t b, uint16_t down, float& a) {
    if (!(b & 0x0100)) return -1;
    if (down & 0x0001) { a = -0.0873f; return 0; } if (down & 0x0002) { a = 0.0873f; return 0; }
    if (down & 0x0004) { a = -0.0873f; return 1; } if (down & 0x0008) { a = 0.0873f; return 1; }
    return -1;
}

// Save map (left stick click): placed.txt -> MapCreator\edits.json (build-mod "adds") -> MapCreator\ac4map.exe build-mod
// in the background into MapCreator\build; the next start moves build\Mods\MapCreatorMap into the game's Mods folder
// (DllMain, before Community Patches' ModPackages opens the mod forges).
// The cell a copy goes into, as Map Studio's cellAt (app.js) for the Caribbean Sea (128 x 128 cells of 128 m; ships:
// 16 x 16 long-range cells of 1024 m). Falls back to the source's cell when that cell has no file.
static std::string CellAt(float x, float y, bool ship, const char* fallback) {
    char n[64];
    // Ships: a copy written into Cell00196_LongRange (the sea area of the fort where the test save starts) kept the game on the
    // loading screen (3 runs); the same ship in Cell00162 or Cell00163 loaded (3 runs, also placed by the fort). Cause not
    // known. Until it is, every ship goes into Cell00163_LongRange (positions are absolute, so it sails where placed).
    if (ship) { (void)x; (void)y; return "Cell00163_LongRange_DataBlock"; }
    else sprintf_s(n, "Cell%05d_DataBlock", ((int)floorf(y / 128) + 64) * 128 + (int)floorf(x / 128) + 64);
    return g_cells.count(n) ? std::string(n) : std::string(fallback);
}
static std::string NearestCell(float x, float y) {
    const int cx = (int)floorf(x / 128) + 64, cy = (int)floorf(y / 128) + 64; std::string best; int bd = INT_MAX;
    for (auto& n : g_cells) {
        int i = -1; if (sscanf_s(n.c_str(), "Cell%d_DataBlock", &i) != 1 || n.find("LongRange") != std::string::npos || i < 0 || i >= 128 * 128) continue;
        const int d = (i % 128 - cx) * (i % 128 - cx) + (i / 128 - cy) * (i / 128 - cy); if (d < bd) { bd = d; best = n; }
    }
    return best;
}
// Search (Y in the Library): type a word on the keyboard, every tile with it in its name is shown.
static bool g_searching; static std::string g_query;
static std::set<uint64_t> g_peopleIds;   // ids of the People tab's townsfolk (for the "too many close together" warning)
static volatile LONG g_fakeDown;   // test aid ("press HEX" in watch.txt): buttons counted as pressed on the next editor frame
static char g_find[64];   // test aid ("find TEXT" in watch.txt): the next frame picks the first item of the tab whose name has TEXT
static volatile LONG g_saveState;   // 0 idle, 1 saving, 2 saved, 3 failed
// What a save writes, copied on the game thread when the save starts (the game thread keeps editing meanwhile).
struct SaveSnap { std::vector<GLine> ground; std::map<uint64_t, Change> changes; std::string title; std::map<std::pair<int, int>, std::pair<float, float>> holes;
                  std::map<std::pair<int, int>, float> mouths; std::vector<std::pair<float, float>> dabs; std::vector<std::string> lines; std::vector<std::array<float, 3>> edge; MapSettings set; uint64_t world; std::set<uint64_t> guards, liveOnly; bool startOk; float start[3], startYaw; std::vector<QStep> quest; int reward, uid; };
static SaveSnap g_snap; static char g_saveWhy[160];
// A save is built in build\new and takes the place of build\Mods\<mod> (what the next start installs) only when it is whole:
// a failed or cut-off save leaves the last good one. build\BUSY is there while it runs; a start that finds it says so.
static void WipeDir(const char* d) {   // a flat folder, its files and itself
    char m[MAX_PATH]; sprintf_s(m, "%s\\*", d); WIN32_FIND_DATAA fd; HANDLE h = FindFirstFileA(m, &fd); if (h == INVALID_HANDLE_VALUE) return;
    do if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) { sprintf_s(m, "%s\\%s", d, fd.cFileName); DeleteFileA(m); } while (FindNextFileA(h, &fd));
    FindClose(h); RemoveDirectoryA(d);
}
static HANDLE BuilderJob() {   // what runs in it ends with the game: a builder left behind would write into the next run's save
    static HANDLE j; if (!j && (j = CreateJobObjectA(nullptr, nullptr)) != nullptr) { JOBOBJECT_EXTENDED_LIMIT_INFORMATION l{}; l.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE; SetInformationJobObject(j, JobObjectExtendedLimitInformation, &l, sizeof l); }
    return j;
}
// Runs the builder to its end (its words go to logf); its exit code, 1 when it did not start.
static DWORD RunBuilder(char* cmd, const char* logf, DWORD ms) {
    SECURITY_ATTRIBUTES sa{ sizeof sa, nullptr, TRUE }; HANDLE lh = logf ? CreateFileA(logf, GENERIC_WRITE, FILE_SHARE_READ, &sa, CREATE_ALWAYS, 0, nullptr) : INVALID_HANDLE_VALUE;
    STARTUPINFOA si{ sizeof si }; si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW; si.wShowWindow = SW_HIDE; if (lh != INVALID_HANDLE_VALUE) si.hStdOutput = si.hStdError = lh;
    PROCESS_INFORMATION pi{}; DWORD code = 1;
    if (!CreateProcessA(nullptr, cmd, nullptr, nullptr, TRUE, CREATE_NO_WINDOW | CREATE_SUSPENDED | BELOW_NORMAL_PRIORITY_CLASS, nullptr, g_work, &si, &pi)) Log("builder: does not start (%lu)", GetLastError());
    else {
        if (!AssignProcessToJobObject(BuilderJob(), pi.hProcess)) Log("builder: not tied to the game (%lu)", GetLastError());
        ResumeThread(pi.hThread); if (WaitForSingleObject(pi.hProcess, ms) == WAIT_TIMEOUT) { TerminateProcess(pi.hProcess, 2); WaitForSingleObject(pi.hProcess, 5000); Log("builder: took too long - stopped"); }
        GetExitCodeProcess(pi.hProcess, &code); CloseHandle(pi.hProcess); CloseHandle(pi.hThread);
    }
    if (lh != INVALID_HANDLE_VALUE) CloseHandle(lh); return code;
}
// The live ground's index of a build (ac4map live-tiles): which objects hold the solid and the tiles.
static void LiveTilesOf(const char* made, const char* mod) {
    char forge[MAX_PATH], cmd[2048]; sprintf_s(forge, "%s\\DataPC_%s.forge", made, mod); if (GetFileAttributesA(forge) == INVALID_FILE_ATTRIBUTES) return;
    sprintf_s(cmd, "\"%sac4map.exe\" live-tiles \"%s\" \"%s\\livetiles.txt\"", g_work, forge, made); Log("live tiles: exit %lu", RunBuilder(cmd, nullptr, 120000));
}
static DWORD WINAPI SaveThread(LPVOID) {
    char js[MAX_PATH]; sprintf_s(js, "%sedits.json", g_proj); FILE* out = nullptr; int n = 0, nq = 0;
    KeepBackup();
    if (fopen_s(&out, js, "w") || !out) { Log("save: cannot write edits.json"); strcpy_s(g_saveWhy, "could not write MapCreator\\edits.json"); g_saveState = 3; return 0; }
    // An own map (MapCreator\own.txt: forge, then its top cell, then the "own" object) takes the ground brushes too.
    char ownf[MAX_PATH]; sprintf_s(ownf, "%sown.txt", g_proj); FILE* ow = nullptr; char forge[128] = "DataPC_CaribbeanSea.forge", root[64] = "", ownj[1024] = "", extra[256] = "";   // extra: more of "ground" (line 4), e.g. "flood":-8
    if (!fopen_s(&ow, ownf, "r") && ow) {
        if (fgets(forge, sizeof forge, ow) && fgets(root, sizeof root, ow) && fgets(ownj, sizeof ownj, ow)) { if (!fgets(extra, sizeof extra, ow)) extra[0] = 0; for (char* s : { forge, root, ownj, extra }) { char* nl = strpbrk(s, "\r\n"); if (nl) *nl = 0; } }
        fclose(ow);
        if (!OwnFileOk(ReadAll(ownf))) { fclose(out); Log("save: own.txt is damaged"); strcpy_s(g_saveWhy, "the map's own.txt is damaged - go back to a backup (Weather tab)"); g_saveState = 3; return 0; }
    }
    fputs("{\"adds\":[\n", out);
    std::vector<int> marks; std::vector<unsigned> uids;
    char line[4096];
    for (auto& ln : g_snap.lines) {
        strncpy_s(line, ln.c_str(), _TRUNCATE);
        char* f[12] = {}; int k = 0; f[k++] = line;
        for (char* q = line; *q && k < 12; ++q) if (*q == '|') { *q = 0; f[k++] = q + 1; }
        if (k < 5) continue;
        for (int j = 4; j < k; ++j) { char* nl = strpbrk(f[j], "\r\n"); if (nl) *nl = 0; }
        if (NoShape(_strtoui64(f[1], nullptr, 16))) { Log("save: %s left out - the game never finishes loading a map with it", f[0]); continue; }
        if (g_snap.liveOnly.count(_strtoui64(f[1], nullptr, 16))) continue;   // kept live, not saved into the add-on
        const char* ship = k > 5 ? f[5] : "";
        unsigned quid = 0; char look[32] = ""; const char* from = ""; int detail = 0; const char* route = "";
        for (int j = 6; j < k; ++j) {
            if (!strncmp(f[j], "r:", 2)) route = f[j] + 2;
            if (!strncmp(f[j], "q:", 2)) sscanf_s(f[j] + 2, "%u:%31s", &quid, look, (unsigned)sizeof look);
            else if (!strncmp(f[j], "f:", 2)) from = f[j] + 2;
            else if (!strncmp(f[j], "l:", 2)) detail = atoi(f[j] + 2);
        }
        float m[16]; int got = 0; char* q = f[3];
        for (; got < 16; ++got) { char* e; m[got] = strtof(q, &e); if (e == q) break; q = e; }
        if (got != 16 || !f[4][0]) continue;
        m[3] = m[7] = m[11] = 0; m[15] = 1;
        // A copy from another map: its own cell name means nothing here, so the nearest sea-map cell with a file takes it.
        // On an own map everything goes into its top cell; a soldier there walks (in game 2026-12-18) when he stands on the
        // map's own ground, and did not come on ground raised in the editor (two runs, also in the grid cell he stood in).
        const std::string into = root[0] && !ship[0] ? std::string(root) : CellAt(m[12], m[13], ship[0] != 0, from[0] ? NearestCell(m[12], m[13]).c_str() : f[4]);   // own map: all into its top cell
        fprintf(out, "%s{\"datafile\":\"%s\",\"into\":\"%s\",\"source_id\":\"%s\",\"x\":%g,\"y\":%g,\"z\":%g,\"matrix\":[", n ? ",\n" : "", J(f[4]).c_str(), J(into).c_str(), J(f[1]).c_str(), m[12], m[13], m[14]);
        for (int j = 0; j < 16; ++j) fprintf(out, j ? ",%g" : "%g", m[j]);
        fputs("]", out);
        if (ship[0]) fprintf(out, ",\"ship\":\"%s\"", J(ship).c_str());
        // On an own map built from another map's forge, a sea-map item comes "from" CaribbeanSea, and one of the base
        // map needs no "from" at all.
        std::string fromS = from;
        if (ownj[0]) { std::string base = forge; if (!base.compare(0, 7, "DataPC_")) base = base.substr(7); base = base.substr(0, base.find('.')); if (fromS.empty()) fromS = "CaribbeanSea"; if (fromS == base) fromS.clear(); }
        if (!fromS.empty()) fprintf(out, ",\"from\":\"%s\"", J(fromS).c_str());
        {   // a soldier a "defeat the soldiers" step can name
            const bool guard = g_snap.guards.count(_strtoui64(f[1], nullptr, 16)) != 0;
            if (guard && !ship[0]) { const int mk = (int)marks.size() + 1; marks.push_back(mk); fprintf(out, ",\"mark\":%d", mk); }
        }
        if (route[0] && strchr(route, ';')) {   // a patrol soldier's own walk: "o|b;x,y,z,s;..." (o: round, b: back the way he came)
            fputs(",\"route\":{\"points\":[", out); int np = 0;
            for (const char* q = strchr(route, ';'); q; q = strchr(q + 1, ';')) { float a[4]; if (sscanf_s(q + 1, "%f,%f,%f,%f", &a[0], &a[1], &a[2], &a[3]) == 4) fprintf(out, "%s[%.3f,%.3f,%.3f,%.1f]", np++ ? "," : "", a[0], a[1], a[2], a[3]); }
            fprintf(out, "],\"round\":%s}", route[0] == 'o' ? "true" : "false");
        }
        static const char* const lod[kDetails] = { "", "full", "low", "far2", "far4" };
        if (detail > 0 && detail < kDetails && !ship[0] && !quid) fprintf(out, ",\"lod\":\"%s\"", lod[detail]);
        // One goal per map for now (id 1, 500 reales when every quest item is owned); the message is "piece of art".
        if (quid) uids.push_back(quid);
        if (quid) { fprintf(out, ",\"quest\":{\"uid\":%u,\"name\":\"%s\",\"word\":\"piece of art\",\"goal\":1,\"look\":\"%s\",\"finish\":false}", quid, J(f[0]).c_str(), J(look).c_str()); ++nq; }
        fputs("}", out); ++n;
    }
    // Changes to the map's own objects.
    static const char* const lodw[kDetails] = { "", "full", "low", "far2", "far4" };
    std::string mv, hd; int nm = 0, nh = 0;
    for (auto& c : g_snap.changes) {
        char id[24]; sprintf_s(id, "%llX", (unsigned long long)c.first);
        if (c.second.datafile.empty()) continue;
        std::string mat; for (int j = 0; j < 16; ++j) { char t[32]; sprintf_s(t, j ? ",%g" : "%g", j == 3 || j == 7 || j == 11 ? 0.0f : j == 15 ? 1.0f : c.second.m[j]); mat += t; }
        if (c.second.hidden || c.second.detail > 0) { hd += std::string(nh++ ? ",\n" : "") + "{\"datafile\":\"" + c.second.datafile + "\",\"resource_id\":\"" + id + "\"}"; }
        if (!c.second.hidden && c.second.detail > 0 && c.second.detail < kDetails) {
            fprintf(out, "%s{\"datafile\":\"%s\",\"into\":\"%s\",\"source_id\":\"%s\",\"x\":%g,\"y\":%g,\"z\":%g,\"matrix\":[%s],\"lod\":\"%s\"}", n ? ",\n" : "",
                c.second.datafile.c_str(), c.second.datafile.c_str(), id, c.second.m[12], c.second.m[13], c.second.m[14], mat.c_str(), lodw[c.second.detail]); ++n;
        } else if (!c.second.hidden) {
            char t[512]; sprintf_s(t, "%s{\"datafile\":\"%s\",\"resource_id\":\"%s\",\"x\":%g,\"y\":%g,\"z\":%g,\"matrix\":[", nm++ ? ",\n" : "", c.second.datafile.c_str(), id, c.second.m[12], c.second.m[13], c.second.m[14]);
            mv += t; mv += mat; mv += "]}";
        }
    }
    fprintf(out, "\n],\"moves\":[%s],\"hides\":[%s]", mv.c_str(), hd.c_str());
    if (ownj[0]) {
        std::string oj = WithStart(ownj, g_snap.startOk, g_snap.start, g_snap.startYaw * 57.2958f);   // the map's name and start go into "own"
        oj = WithSky(oj, g_snap.set);
        if (!g_snap.title.empty() && oj.size() > 1 && oj.back() == '}' && oj.find("\"title\"") == std::string::npos) oj.insert(oj.size() - 1, std::string(oj.size() > 2 ? "," : "") + "\"title\":\"" + J(g_snap.title) + "\"");
        fprintf(out, ",\"own\":%s,\"ground\":{%s%s\"sculpt\":[", oj.c_str(), extra, extra[0] ? "," : ""); int ns = 0, np = 0;
        for (auto& k : g_snap.ground) if (!k.paint) fprintf(out, "%s{\"x\":%.2f,\"y\":%.2f,\"radius\":%.2f,\"strength\":%.3f,\"op\":\"%s\",\"level\":%.2f}", ns++ ? "," : "", k.x, k.y, k.r, k.s, k.op.c_str(), k.level);
        fputs("],\"paint\":[", out);
        for (auto& k : g_snap.ground) if (k.paint) fprintf(out, "%s{\"x\":%.2f,\"y\":%.2f,\"radius\":%.2f,\"strength\":%.3f,\"kind\":\"%s\"}", np++ ? "," : "", k.x, k.y, k.r, k.s, k.op.c_str());
        for (auto& m : g_snap.dabs) for (int k = 0; k < 3; ++k) fprintf(out, "%s{\"x\":%.2f,\"y\":%.2f,\"radius\":9.00,\"strength\":1.000,\"kind\":\"rock\"}", np++ ? "," : "", m.first, m.second);
        fputs("],\"tunnels\":[", out); int nh2 = 0;
        for (auto& h : g_snap.holes) fprintf(out, "%s[%d,%d,%.2f,%.2f]", nh2++ ? "," : "", h.first.first, h.first.second, h.second.first, h.second.second);
        fputs("],\"mouths\":[", out); int nm2 = 0;
        for (auto& h : g_snap.mouths) fprintf(out, "%s[%d,%d,%.2f]", nm2++ ? "," : "", h.first.first, h.first.second, h.second);
        fputs("]}", out); Log("save: own map (%s), ground %d shaping and %d surface touches, %d squares under tunnels, %d at tunnel mouths", forge, ns, np, nh2, nm2);
    } else if (!g_snap.ground.empty()) Log("save: the ground brushes need an own map (MapCreator\\own.txt) - ground left out");
    // The quest: its steps in order; a step with nobody / nothing to name is left out (and said so in the log).
    bool collects = false; std::string ms; int nst = 0;
    for (auto& q : g_snap.quest) {
        char t[256]; std::string st;
        if (q.kind == 1) { sprintf_s(t, "{\"text\":\"%s\",\"do\":\"go\",\"at\":[%.2f,%.2f,%.2f],\"radius\":%.1f}", kQText[1], q.p[0], q.p[1], q.p[2], q.r); st = t; }
        else if (q.kind == 4) { sprintf_s(t, "{\"text\":\"%s\",\"do\":\"wait\",\"seconds\":%.0f}", kQText[4], q.r); st = t; }
        else if (q.kind == 2) {
            if (uids.empty()) { Log("save: quest step \"find\" left out - no quest items on the map"); continue; }
            st = std::string("{\"text\":\"") + kQText[2] + "\",\"do\":\"collect\",\"items\":["; for (size_t i = 0; i < uids.size(); ++i) { sprintf_s(t, i ? ",%u" : "%u", uids[i]); st += t; } st += "]}"; collects = true;
        } else if (q.kind == 3) {
            if (marks.empty()) { Log("save: quest step \"defeat\" left out - no soldiers placed"); continue; }
            st = std::string("{\"text\":\"") + kQText[3] + "\",\"do\":\"kill\",\"marks\":["; for (size_t i = 0; i < marks.size(); ++i) { sprintf_s(t, i ? ",%d" : "%d", marks[i]); st += t; } st += "],\"who\":\"\"}";
        }
        ms += (nst++ ? "," : "") + st;
    }
    if (nst) {
        std::string nm = g_snap.title.empty() ? std::string("The map's quest") : g_snap.title, jn = J(nm);
        fprintf(out, ",\"missions\":[{\"uid\":%d,\"name\":\"%s\",\"about\":\"\",\"reward\":%d,\"steps\":[%s]}]", g_snap.uid, jn.c_str(), g_snap.reward, ms.c_str());
        Log("save: quest with %d steps, reward %d", nst, g_snap.reward);
    }
    // Quest items pay 500 when all are owned, unless the quest asks for them (then the quest pays).
    fprintf(out, nq ? ",\"goals\":[{\"id\":1,\"reward\":%d}]}\n" : "}\n", collects ? 0 : 500);
    { const bool bad = ferror(out) != 0; if (fclose(out) || bad) { Log("save: edits.json was not written whole"); strcpy_s(g_saveWhy, "could not write MapCreator\\edits.json - is the disk full?"); g_saveState = 3; return 0; } }
    Log("save: %d moves, %d hidden", nm, nh);
    if (ownj[0]) { const auto b = Backups(); if (!b.empty()) { char f[MAX_PATH]; sprintf_s(f, "%s%s\\%s", g_work, BackupDir(), b[0].c_str()); strcpy_s(f + strlen(f) - 7, 8, ".json"); CopyFileA(js, f, FALSE); } }   // so My maps can build that version again (maps.h openVersion)
    char game[MAX_PATH]; strcpy_s(game, g_work); game[strlen(game) - strlen("MapCreator\\")] = 0;
    char cmd[2048]; sprintf_s(cmd, "\"%sac4map.exe\" build-mod \"%s%s\" \"%s\" %s \"%sbuild\\new\"", g_work, game, forge, js, g_mod, g_proj);
    char logf[MAX_PATH]; sprintf_s(logf, "%sbuild.log", g_proj);
    SECURITY_ATTRIBUTES sa{ sizeof sa, nullptr, TRUE };
    HANDLE lh = CreateFileA(logf, GENERIC_WRITE, FILE_SHARE_READ, &sa, CREATE_ALWAYS, 0, nullptr);
    STARTUPINFOA si{ sizeof si }; si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW; si.wShowWindow = SW_HIDE; si.hStdOutput = si.hStdError = lh;
    PROCESS_INFORMATION pi{};
    char made[MAX_PATH], ready[MAX_PATH], busy[MAX_PATH]; sprintf_s(busy, "%sbuild", g_proj); CreateDirectoryA(busy, nullptr);
    { char d[MAX_PATH]; sprintf_s(d, "%s\\Mods", busy); CreateDirectoryA(d, nullptr); sprintf_s(ready, "%s\\%s", d, g_mod); sprintf_s(d, "%s\\new", busy); CreateDirectoryA(d, nullptr); strcat_s(d, "\\Mods"); CreateDirectoryA(d, nullptr); sprintf_s(made, "%s\\%s", d, g_mod); }
    WipeDir(made); strcat_s(busy, "\\BUSY"); { FILE* o = nullptr; if (!fopen_s(&o, busy, "w") && o) fclose(o); }
    Log("save: %d placements -> %s", n, cmd);
    bool none = !ownj[0] && !n && !nm && !nh;   // nothing for the builder (it would read the whole sea map to say so: 77 s)
    if (!none && !CreateProcessA(nullptr, cmd, nullptr, nullptr, TRUE, CREATE_NO_WINDOW | CREATE_SUSPENDED | BELOW_NORMAL_PRIORITY_CLASS, nullptr, g_work, &si, &pi)) {
        DeleteFileA(busy);
        Log("save: cannot start ac4map.exe (%lu)", GetLastError()); CloseHandle(lh); strcpy_s(g_saveWhy, "could not start the map builder (MapCreator\\ac4map.exe)"); g_saveState = 3; return 0;
    }
    DWORD code = 1;
    if (none) CloseHandle(lh);
    else {
    if (!AssignProcessToJobObject(BuilderJob(), pi.hProcess)) Log("save: the builder is not tied to the game (%lu)", GetLastError());
    ResumeThread(pi.hThread);
    if (WaitForSingleObject(pi.hProcess, 600000) == WAIT_TIMEOUT) { TerminateProcess(pi.hProcess, 2); WaitForSingleObject(pi.hProcess, 5000); Log("save: build-mod took over 10 minutes - stopped"); }
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hProcess); CloseHandle(pi.hThread); CloseHandle(lh);
    Log("save: build-mod exit %lu (log %s)", code, logf);
    }
    if (code != 0) {   // nothing for the add-on (only live pieces, or everything undone): a good save, and an empty add-on
        FILE* lf = nullptr;
        if (!none && !fopen_s(&lf, logf, "r") && lf) { char ln[512]; while (fgets(ln, sizeof ln, lf)) if (strstr(ln, "nothing changed yet")) none = true; fclose(lf); }
        if (none) { char d[MAX_PATH]; CreateDirectoryA(made, nullptr); sprintf_s(d, "%s\\EMPTY", made);
            FILE* e = nullptr; if (!fopen_s(&e, d, "w") && e) fclose(e); code = 0; Log("save: nothing for the add-on - the pieces kept live are saved"); }
    }
    if (code == 0) LiveTilesOf(made, g_mod);
    if (code == 0 && g_snap.edge.size() >= 3 && g_snap.world) {
        char f[MAX_PATH]; sprintf_s(f, "%s\\edge.txt", made); FILE* o = nullptr;
        if (!fopen_s(&o, f, "w") && o) { fprintf(o, "world %llX\n", (unsigned long long)g_snap.world); for (auto& c : g_snap.edge) fprintf(o, "%.2f %.2f\n", c[0], c[1]); fclose(o); Log("save: play area, %u corners", (unsigned)g_snap.edge.size()); }
    }
    if (ownj[0]) { g_snap.set = MapSettings{}; }   // in the map's own files (WithSky); the plug-in would set them a second time
    if (code == 0 && g_snap.set.any()) { char f[MAX_PATH]; sprintf_s(f, "%s\\mapsettings.txt", made); WriteSettings(f, g_snap.set, g_snap.world); Log("save: time %ld hold %ld weather %ld", g_snap.set.hour, g_snap.set.hold, g_snap.set.weather); }
    if (code == 0) {   // whole: in the place of the one before
        char old[MAX_PATH]; sprintf_s(old, "%sbuild\\old", g_proj); WipeDir(old); MoveFileExA(ready, old, 0);
        if (MoveFileExA(made, ready, 0)) WipeDir(old);
        else { Log("save: %s could not be put in place (%lu)", made, GetLastError()); MoveFileExA(old, ready, 0); DeleteFileA(busy); strcpy_s(g_saveWhy, "the built map could not be put in place - save again"); g_saveState = 3; return 0; }
    }
    DeleteFileA(busy);   // the counts are kept by the game thread (SaveDone)
    if (code != 0) {   // the builder's own words: the last line of its log
        g_saveWhy[0] = 0; FILE* lf = nullptr;
        if (!fopen_s(&lf, logf, "r") && lf) { char ln[512]; while (fgets(ln, sizeof ln, lf)) { char* e = strpbrk(ln, "\r\n"); if (e) *e = 0; if (ln[0]) strncpy_s(g_saveWhy, ln, _TRUNCATE); } fclose(lf); }
        const char* tag = strstr(g_saveWhy, "build-mod: "); if (tag) memmove(g_saveWhy, tag + 11, strlen(tag + 11) + 1);
        if (!g_saveWhy[0]) strcpy_s(g_saveWhy, code == 2 ? "the map builder took too long and was stopped" : "the map builder stopped with an error (MapCreator\\build.log)");
    }
    g_saveState = code == 0 ? 2 : 3;
    return 0;
}
// Game thread, once a frame: a save that has just ended. What it holds counts as saved, less what was undone meanwhile.
static void SaveDone() {
    if (g_plSaving < 0 || g_saveState == 1) return;
    if (g_saveState == 2) { g_plSaved = g_plSaving; KeepCount("placed_saved.txt", g_plSaved); if (g_grSaving >= 0) { g_grSaved = g_grSaving; KeepCount("ground_saved.txt", g_grSaved); } g_savedGen = g_saveGen; ++g_saves; if (g_editGen == g_savedGen) { char f[MAX_PATH]; sprintf_s(f, "%schanged", g_proj); DeleteFileA(f); } if (!g_goneSaving) { char f[MAX_PATH]; sprintf_s(f, "%sremoved.txt", g_proj); DeleteFileA(f); } { char f[MAX_PATH]; sprintf_s(f, "%sground_other.txt", g_proj); DeleteFileA(f); } }
    g_plSaving = g_grSaving = -1; if (g_ed.libBuilt) AddShareItems();
}
// In play: Edward outside the play area of this world -> banner and a 10 s count, then back to where he last was inside.
static void PlayEdgeTick() {
    static DWORD outSince; static float back[16]; static bool haveBack; static DWORD lastCheck; static uint64_t backIn;
    auto banner = [](const char* t) { EnterCriticalSection(&g_viewCs); strcpy_s(g_view.banner, t); LeaveCriticalSection(&g_viewCs); };
    if (g_playEdge.size() < 3 || g_cam.on) { if (outSince) { outSince = 0; banner(""); } return; }
    const DWORD now = GetTickCount(); if (now - lastCheck < 100) return; lastCheck = now;
    void* w = ((void*(__cdecl*)())0x54D4D0)(); if (!w || WorldId(w) != g_playWorld) { if (outSince) { outSince = 0; banner(""); } return; }
    void* pl = ((void*(__thiscall*)(void*))0x70E810)(w); if (!pl) return;
    const float* m = (const float*)((uintptr_t)pl + 0x10);
    if (backIn != g_playWorld) { backIn = g_playWorld; haveBack = false; outSince = 0; banner(""); }   // a place in another world is no way back
    if (InsideEdge(m[12], m[13])) { memcpy(back, m, 64); haveBack = true; if (outSince) { outSince = 0; banner(""); Log("play area: back inside"); } return; }
    if (!haveBack) return;   // he arrived outside: it counts from the first time he is in it
    if (!outSince) { outSince = now ? now : 1; Log("play area: left at %.1f %.1f", m[12], m[13]); }
    const int left = 10 - (int)((now - outSince) / 1000);
    if (left > 0) { char t[96]; sprintf_s(t, "LEAVING THE PLAY AREA  -  TURN BACK  %d", left); banner(t); return; }
    if (haveBack) { alignas(16) float mm[16]; memcpy(mm, back, 64); ((int(__thiscall*)(void*, float*, int))0x528200)(pl, mm, 1); Log("play area: Edward back to %.1f %.1f %.1f", mm[12], mm[13], mm[14]); }
    outSince = 0; banner("");
}
static void InstallSavedMap(const char* proj, const char* mod) {
    char src[MAX_PATH], dst[MAX_PATH], game[MAX_PATH]; strcpy_s(game, g_work); game[strlen(game) - strlen("MapCreator\\")] = 0;
    sprintf_s(src, "%sbuild\\Mods\\%s", proj, mod); sprintf_s(dst, "%sMods\\%s", game, mod);
    { char bz[MAX_PATH]; sprintf_s(bz, "%sbuild\\BUSY", proj); if (GetFileAttributesA(bz) != INVALID_FILE_ATTRIBUTES) { DeleteFileA(bz); g_cutOff[!strcmp(mod, "MapCreatorMap")] = true; Log("saved map: %s - the last save was cut off, the one before it stays", mod); } }
    if (GetFileAttributesA(src) == INVALID_FILE_ATTRIBUTES) return;
    char df[MAX_PATH], sf[MAX_PATH]; sprintf_s(df, "%s\\DataPC_%s.forge", dst, mod); sprintf_s(sf, "%s\\DataPC_%s.forge", src, mod);
    char em[MAX_PATH]; sprintf_s(em, "%s\\EMPTY", src); const bool empty = GetFileAttributesA(em) != INVALID_FILE_ATTRIBUTES;   // no forge: only live pieces, or only time, fog and a play area
    if (!empty && GetFileAttributesA(sf) == INVALID_FILE_ATTRIBUTES) return;
    { char mods[MAX_PATH]; sprintf_s(mods, "%sMods", game); CreateDirectoryA(mods, nullptr); } CreateDirectoryA(dst, nullptr);
    // the map first: when it cannot be replaced, the installed one keeps the files that belong to it
    if (empty) { DeleteFileA(df); Log("saved map: %s has no objects of its own now", mod); }
    else if (!MoveFileExA(sf, df, MOVEFILE_REPLACE_EXISTING)) { Log("saved map not installed (%lu)", GetLastError()); return; }
    for (auto fn : { "edge.txt", "livetiles.txt", "mapsettings.txt" }) {
        char a[MAX_PATH], b[MAX_PATH]; sprintf_s(a, "%s\\%s", src, fn); sprintf_s(b, "%s\\%s", dst, fn);
        if (GetFileAttributesA(a) != INVALID_FILE_ATTRIBUTES) MoveFileExA(a, b, MOVEFILE_REPLACE_EXISTING); else DeleteFileA(b);
    }
    DeleteFileA(em); RemoveDirectoryA(src); if (!empty) Log("saved map installed: %s", df);
}
// First start after the split: the files in MapCreator\ are the own map's (Pirate Cove): moved to maps\creator\.
static void MigrateProjects() {
    char m[MAX_PATH], c[MAX_PATH], e[MAX_PATH]; sprintf_s(m, "%smaps", g_work); sprintf_s(c, "%smaps\\creator\\", g_work); sprintf_s(e, "%smaps\\editor", g_work);
    const bool first = GetFileAttributesA(m) == INVALID_FILE_ATTRIBUTES;
    CreateDirectoryA(m, nullptr); CreateDirectoryA(c, nullptr); CreateDirectoryA(e, nullptr); strcat_s(e, "\\CaribbeanSea"); CreateDirectoryA(e, nullptr);
    if (!first) return;
    static const char* const kMove[] = { "placed.txt", "placed_saved.txt", "own.txt", "title.txt", "start.txt", "settings.txt", "quest.txt", "ground.txt", "ground_saved.txt", "edge.txt", "changes.txt", "edits.json", "build.log", "build" };
    int n = 0; for (auto f : kMove) { char a[MAX_PATH], b[MAX_PATH]; sprintf_s(a, "%s%s", g_work, f); sprintf_s(b, "%s%s", c, f); if (MoveFileExA(a, b, 0)) ++n; }
    Log("projects: moved %d of the own map's files to maps\\creator", n);
}
static void UseApp(int app) {
    if (g_app >= 0) FlushFiles(true);   // still the other one's
    g_app = app;
    if (app == 1) { sprintf_s(g_proj, "%smaps\\%s\\", g_work, g_loaded.c_str()); strcpy_s(g_mod, "MapCreatorMap"); }
    else { sprintf_s(g_proj, "%smaps\\editor\\CaribbeanSea\\", g_work); strcpy_s(g_mod, "MapEditorWorld"); }
    g_projGone = app == 1 && !g_maps.exists(g_loaded) && g_loaded != "creator";
    Log("app: %s (%s)", app == 1 ? "Map Creator" : "Map Editor", g_proj);
}
// The installed maps' own time, weather, fog, air and play area: the Map Creator's for the own map, the Map Editor's for the world
// it was saved in (mapsettings.txt "world", edge.txt "world"). They used to go to whatever world came up first.
struct Installed { uint64_t world; MapSettings set; std::vector<std::array<float, 2>> edge; };
static Installed g_inst[2]; static bool g_instFault;
static void LoadMapSettings() {
    char game[MAX_PATH], f[MAX_PATH]; strcpy_s(game, g_work); game[strlen(game) - strlen("MapCreator\\")] = 0;
    for (int k = 0; k < 2; ++k) {
        Installed& q = g_inst[k]; const char* mod = k ? "MapCreatorMap" : "MapEditorWorld"; unsigned long long w = 0;
        sprintf_s(f, "%sMods\\%s\\mapsettings.txt", game, mod);
        if (ReadSettings(f, q.set, &w)) Log("map settings: %s hour %ld hold %ld weather %ld, world %llX", mod, q.set.hour, q.set.hold, q.set.weather, w);
        q.world = w;
        sprintf_s(f, "%sMods\\%s\\edge.txt", game, mod); FILE* in = nullptr;
        if (!fopen_s(&in, f, "r") && in) {
            if (fscanf_s(in, "world %llx", &w) == 1) { q.world = w; std::array<float, 2> c{}; while (fscanf_s(in, "%f %f", &c[0], &c[1]) == 2) q.edge.push_back(c); }
            fclose(in); if (q.edge.size() < 3) q.edge.clear();
            Log("play area: %s %u corners, world %llX", mod, (unsigned)q.edge.size(), w);
        }
        q.world = k ? kOwnWorld : kSeaWorld;   // the Map Editor makes maps of the sea only (older files name its arrival point)
    }
    sprintf_s(f, "%ssettings.txt", g_proj); ReadSettings(f, g_set);
    LoadEdge();
}
static void PutSettings(void* w, uint64_t id, const MapSettings& m) {
    if (m.hour >= 0) { *kGameHour = m.hour / 100.0f; if (m.hold) g_holdHour = m.hour; }
    if (m.weather >= 0) { g_wantPreset = m.weather; ApplyWeather(w); }
    if (m.fog > 0) g_fogMul = m.fog / 1000.0f;
    if (m.air >= 0) g_air = m.air;
    g_setWorld = id; Log("map settings applied in %llX: hour %.2f hold %ld weather %ld fog %ld", (unsigned long long)id, *kGameHour, g_holdHour, m.weather, m.fog);
}
static void* g_sessW; static uint64_t g_sessId; static unsigned g_session;   // the world the lists (library, pieces, ground) belong to; a number for each time they were loaded
static uint64_t PlaceId(void* w);
static void ApplyMapSettings() {   // render-camera hook, every frame: each time another world has had Edward in it for ~10 s (600 frames)
    static int frames; static void* seen; static uint64_t seenId; static bool done; static float hourWas = -1;
    void* w = ((void*(__cdecl*)())0x54D4D0)(); if (!w) { seen = nullptr; return; }
    const uint64_t id = WorldId(w); if (!id) return;   // a loading world
    if (w != seen || id != seenId) {
        seen = w; seenId = id; frames = 0; done = false; g_playEdge.clear();
        if (g_setWorld && g_setWorld != id) { Log("map settings: left %llX, time and fog are the game's again", (unsigned long long)g_setWorld); g_holdHour = -1; g_fogMul = 0; g_air = -1; g_setWorld = 0; if (hourWas >= 0) *kGameHour = hourWas; }
    }
    if (!g_setWorld) hourWas = *kGameHour;   // the game's own time, before a map or the editor sets one
    if (done || !((void*(__thiscall*)(void*))0x70E810)(w) || ++frames < 600) return;
    done = true; if (!g_inst[0].set.any() && g_inst[0].edge.empty() && !g_inst[1].set.any() && g_inst[1].edge.empty()) return;
    const uint64_t place = PlaceId(w); for (auto& q : g_inst) if (q.world == place) { g_playEdge = q.edge; g_playWorld = id; }
    if (g_ed.libBuilt && g_sessW == w) return;   // the editor is at work here: what was chosen there stands
    for (auto& q : g_inst) if (q.world == place && q.set.any()) PutSettings(w, id, q.set);
}

// Changes to the map's own objects (RE: an entity's matrix is +0x10..+0x4F, rows then position, as placed copies are written;
// world list world+0x80/+0x84, record +0xC = the entity's file id = its id in names.txt). Saved as build-mod moves / hides; a detail
// change is the original hidden plus a copy with its own LOD levels (Add.lod) at the same matrix. MapCreator\changes.txt.
struct Sel { void* ent; uint64_t id; int pi = -1; };
static Sel g_hover; static std::string g_hoverName;   // pi: index of one of your own placed pieces (ent may then be null: not loaded, or not saved yet)
static Sel g_sel{};
static bool Selected() { return g_sel.ent || g_sel.pi >= 0; }
static void SaveChanges() { Edited(); g_chDirty = true; }   // FlushFiles writes them
static bool WriteChanges() {
    if (!g_chDirty) return true;
    char f[MAX_PATH]; sprintf_s(f, "%schanges.txt", g_proj); FILE* o = OpenNew(f); if (!o) return false;
    for (auto& c : g_changes) {
        fprintf(o, "%llX|%s|%s|", (unsigned long long)c.first, c.second.datafile.c_str(), c.second.name.c_str());
        for (int k = 0; k < 16; ++k) fprintf(o, k ? " %.6g" : "%.6g", c.second.m[k]);
        fprintf(o, "|%d|%d\n", c.second.hidden ? 1 : 0, c.second.detail);
    }
    if (!CloseNew(o, f)) return false;
    g_chDirty = false; return true;
}
static void LoadChanges() {
    char f[MAX_PATH]; sprintf_s(f, "%schanges.txt", g_proj); FILE* in = nullptr;
    if (fopen_s(&in, f, "r") || !in) return;
    char line[1024];
    while (fgets(line, sizeof line, in)) {
        char* c[6] = {}; int k = 0; c[k++] = line;
        for (char* q = line; *q && k < 6; ++q) if (*q == '|') { *q = 0; c[k++] = q + 1; }
        if (k < 6) continue;
        Change ch; ch.datafile = c[1]; ch.name = c[2]; char* q = c[3];
        for (int j = 0; j < 16; ++j) { char* e; ch.m[j] = strtof(q, &e); q = e; }
        ch.hidden = atoi(c[4]) != 0; ch.detail = 0; sscanf_s(c[5], "%d", &ch.detail);
        g_changes[_strtoui64(c[0], nullptr, 16)] = ch;
    }
    fclose(in);
}
static Change& ChangeOf(uint64_t id, void* e) {
    auto it = g_changes.find(id);
    if (it == g_changes.end()) {
        Change c{}; auto nm = g_names.find(id); if (nm != g_names.end()) { c.datafile = nm->second.datafile; c.name = nm->second.name; }
        memcpy(c.m, (void*)((uintptr_t)e + 0x10), 64); it = g_changes.emplace(id, c).first;
    }
    return it->second;
}
// Scenery only, as the library takes it (BuildLibrary): a Visual and nothing but scenery components (no AI, triggers, bodies).
static bool IsScenery(uint32_t e) {
    static const char* const ok[] = { "Visual", "RigidBodyComponent", "GuidanceSystem", "InertComponent", "VisualProxyComponent" };
    const uint32_t ca = Rd<uint32_t>(e + 0x60); const uint16_t cc = Rd<uint16_t>(e + 0x66);
    if (!ca || !cc || cc > 6) return false;
    bool vis = false;
    for (uint32_t k = 0; k < cc; ++k) {
        const char* cn = ClassName(Rd<uint32_t>(ca + 4 * k)); if (!cn) return false;
        bool any = false; for (auto o : ok) if (!strcmp(cn, o)) any = true;
        if (!any) return false; if (!strcmp(cn, "Visual")) vis = true;
    }
    return vis;
}
static void LiveForget();   // live ground: what was changed in the world that is gone
static void* EntOf(void* w, uint64_t id) {
    const uint32_t arr = Rd<uint32_t>((uintptr_t)w + 0x80), cnt = Rd<uint32_t>((uintptr_t)w + 0x84);
    for (uint32_t i = 0; arr && i < cnt && i < 200000; ++i) {
        const uint32_t rec = Rd<uint32_t>(arr + 4 * i); if (!rec || Rd<int32_t>(rec + 8) >= 0) continue;
        if (Rd<uint64_t>(rec + 0xC) == id) return (void*)Rd<uint32_t>(rec);
    }
    return nullptr;
}
// Undo for changes to the map's own objects: the state before each move / turn / raise / detail / delete.
struct CUndo { uint64_t id; bool had; Change prev; int stroke; };
static std::vector<CUndo> g_cundo;
static void PushCUndo(uint64_t id, void* e) {
    CUndo u{ id, g_changes.count(id) != 0, {}, ++g_stroke };
    if (u.had) u.prev = g_changes[id]; else memcpy(u.prev.m, (void*)((uintptr_t)e + 0x10), 64);
    g_cundo.push_back(u); if (g_cundo.size() > 400) g_cundo.erase(g_cundo.begin());
}
// Your own placed pieces: edits change the record (what the editor draws), its placed.txt line (what a save builds)
// and, when it is in the world, the entity. Undo keeps the record, the line and the entity's matrix from before.
static unsigned g_serial;
struct PUndo { int idx; PlacedRec rec; std::string line; bool del; void* ent; float m[16]; int stroke; bool saved, saving; int saves; };   // saved, saving: a deleted piece was in the saved map (the one being saved)
static std::vector<PUndo> g_pundo;
static void PushPUndo(int idx, void* e) {
    if (!g_ed.placed[idx].serial) g_ed.placed[idx].serial = ++g_serial;
    auto& v = PlacedLines(); const int li = PipeLine(v, idx);
    PUndo u{ idx, g_ed.placed[idx], li >= 0 ? v[li] : std::string(), false, e, {}, ++g_stroke };
    if (e) memcpy(u.m, (void*)((uintptr_t)e + 0x10), 64);
    g_pundo.push_back(u); if (g_pundo.size() > 400) g_pundo.erase(g_pundo.begin());
}
static std::string PlacedLineWith(const std::string& line, const PlacedRec& r, float dyaw, int detail, const float* R = nullptr) {
    std::vector<std::string> f; size_t a = 0;
    for (size_t b; (b = line.find('|', a)) != std::string::npos; a = b + 1) f.push_back(line.substr(a, b - a));
    std::string tail = line.substr(a); while (!tail.empty() && (tail.back() == '\n' || tail.back() == '\r')) tail.pop_back(); f.push_back(tail);
    if (f.size() < 4) return line;
    char t[512]; sprintf_s(t, "%.3f %.3f %.3f %.1f", r.p[0], r.p[1], r.p[2], r.yaw * 57.2958f); f[2] = t;
    float m[16] = { 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1 };
    if (sscanf_s(f[3].c_str(), "%f %f %f %f %f %f %f %f %f %f %f %f %f %f %f %f", &m[0], &m[1], &m[2], &m[3], &m[4], &m[5], &m[6], &m[7], &m[8], &m[9], &m[10], &m[11], &m[12], &m[13], &m[14], &m[15]) == 16) {
        const float cs = cosf(dyaw), sn = sinf(dyaw);
        for (int k = 0; k < 3; ++k) { float* row = m + 4 * k; const float x = row[0], y = row[1]; row[0] = cs * x - sn * y; row[1] = sn * x + cs * y; }
        if (R) RotRows(m, R);
        m[12] = r.p[0]; m[13] = r.p[1]; m[14] = r.p[2];
        std::string mm; for (int k = 0; k < 16; ++k) { sprintf_s(t, k ? " %.6g" : "%.6g", m[k]); mm += t; } f[3] = mm;
    }
    if (detail >= 0) for (auto& x : f) if (x.compare(0, 2, "l:") == 0) { sprintf_s(t, "l:%d", detail); x = t; }
    std::string out; for (size_t k = 0; k < f.size(); ++k) { if (k) out += '|'; out += f[k]; } return out + "\n";
}
static const LibItem* LibFor(const std::string& label, uint64_t id); static void* SafeSolid(void* t); static bool SafePoseAdd(void* w, void* e, const LibItem& li, float yaw, const float p[3]);
// A piece brought back (redo, or undoing a delete) whose original stands near the camera: a live copy again, posed by its
// line's matrix. Null: it comes back as a marker (a catalog piece then loads from its island, LoadTick).
static void* LiveAgain(void* w, const PlacedRec& r, const std::string& line) {
    const LibItem* l = LibFor(r.label, r.id); if (!l || !l->templ || l->id != r.id) return nullptr;
    size_t a = 0; for (int k = 0; k < 3; ++k) { a = line.find('|', a); if (a == std::string::npos) return nullptr; ++a; }
    LibItem li{}; const char* q = line.c_str() + a; float m[12]; for (float& v : m) { char* e; v = strtof(q, &e); if (e == q) return nullptr; q = e; }
    for (int i = 0; i < 3; ++i) for (int j = 0; j < 3; ++j) li.rows[i * 3 + j] = m[i * 4 + j];
    void* e = SafeSolid((void*)l->templ); return e && SafePoseAdd(w, e, li, 0, r.p) ? e : nullptr;
}
// Copy (RB + Y on a selected piece): the same library item goes into your hand, turned the same way, so the ghost follows
// the cursor and A puts copies down as usual (live where the library item is live). Found by name, else by source id.
static int g_jumpTab = -1, g_jumpItem = 0;
// Sets (Far Cry's "collections"): own pieces gathered with RB + X while selected, turned into one library item with
// RB + Y (first tile of the Objects tab, "Set N"); A puts every piece down at once around the cursor, B undoes them together.
// Kept in MapCreator\sets.txt: "set NAME", then "m label|hexid|dx dy dz dyaw-degrees" (relative to the first piece, in its
// turn), "end".
// MapCreator\buildings.txt (tools/mkbuildings.py) has the game's own whole houses in the same form: "set NAME|SHELF|PICTURE", and nine
// more numbers on a part that leans (its axes). They are on the Library's Buildings shelf and are never written to sets.txt.
struct SetPart { std::string label; uint64_t id; float d[3], dyaw; bool tilted = false; float rot[9] = {}; };
struct PieceSet { std::string name; std::vector<SetPart> parts; std::string shelf; uint64_t pic = 0; };
static std::vector<PieceSet> g_sets; static std::vector<unsigned> g_gather; static volatile int g_setPreview = -1;   // serials of gathered placed pieces
static const LibItem* LibFor(const std::string& label, uint64_t id) {
    for (int pass = 0; pass < 2; ++pass) for (int t = 0; t < kTabs; ++t) for (auto& l : g_ed.lib[t]) {
        if (l.kind == "brush" || l.kind == "ground" || l.kind == "surface" || l.kind == "weather" || l.kind == "time" || l.kind == "name" || l.kind == "start" || l.kind == "goal" || l.kind == "set" || l.kind == "quest" || l.kind == "share" || l.kind == "load" || l.kind == "fog" || l.kind == "air" || l.kind == "edge") continue;
        if (pass == 0 ? l.name == label : (id && l.id == id)) return &l;
    }
    return nullptr;
}
static void KeepSets() {
    char f[MAX_PATH]; sprintf_s(f, "%ssets.txt", g_work); FILE* o = OpenNew(f); if (!o) return;
    for (auto& st : g_sets) { if (!st.shelf.empty()) continue; fprintf(o, "set %s\n", st.name.c_str()); for (auto& m : st.parts) fprintf(o, "m %s|%llX|%.3f %.3f %.3f %.1f\n", m.label.c_str(), (unsigned long long)m.id, m.d[0], m.d[1], m.d[2], m.dyaw * 57.2958f); fputs("end\n", o); }
    CloseNew(o, f);
}
static void SetItems() {   // the sets as the first tiles of the Objects tab
    auto& v = g_ed.lib[kTabObjects]; v.erase(std::remove_if(v.begin(), v.end(), [](const LibItem& l) { return l.kind == "set"; }), v.end());
    for (size_t i = 0; i < g_sets.size(); ++i) { LibItem li{}; li.kind = "set"; char t[96]; _snprintf_s(t, _TRUNCATE, "Set: %s (%u pieces)", g_sets[i].name.c_str(), (unsigned)g_sets[i].parts.size()); li.name = t; li.src[0] = (float)i; if (!g_sets[i].shelf.empty()) { li.name = g_sets[i].name; li.id = g_sets[i].pic; li.src[1] = 1; } v.insert(v.begin() + i, li); }
}
static void ReadSets(const char* file, bool ours) {
    char f[MAX_PATH]; sprintf_s(f, "%s%s", g_work, file); FILE* i = nullptr; if (fopen_s(&i, f, "r") || !i) return;
    char line[512];
    while (fgets(line, sizeof line, i)) {
        char* nl = strpbrk(line, "\r\n"); if (nl) *nl = 0;
        if (!strncmp(line, "set ", 4)) {
            g_sets.push_back({ line + 4, {} }); if (!ours) continue;
            PieceSet& s = g_sets.back(); const size_t p = s.name.find('|'), q = p == std::string::npos ? p : s.name.find('|', p + 1); if (q == std::string::npos) { g_sets.pop_back(); break; }
            s.shelf = s.name.substr(p + 1, q - p - 1); s.pic = _strtoui64(s.name.c_str() + q + 1, nullptr, 16); s.name.resize(p); continue;
        }
        if (strncmp(line, "m ", 2) || g_sets.empty()) continue;
        char* a = strchr(line + 2, '|'); if (!a) continue; *a = 0; char* b = strchr(a + 1, '|'); if (!b) continue; *b = 0;
        SetPart m{ line + 2, _strtoui64(a + 1, nullptr, 16), {}, 0 }; float dy = 0;
        float* const r = m.rot; const int got = sscanf_s(b + 1, "%f %f %f %f %f %f %f %f %f %f %f %f %f", &m.d[0], &m.d[1], &m.d[2], &dy, r, r + 1, r + 2, r + 3, r + 4, r + 5, r + 6, r + 7, r + 8);
        if (got >= 4) { m.dyaw = dy * 0.0174533f; m.tilted = got == 13; g_sets.back().parts.push_back(m); }
    }
    fclose(i);
}
static void LoadSets() {
    ReadSets("sets.txt", false); ReadSets("buildings.txt", true); SetItems(); Log("sets: %u", (unsigned)g_sets.size());
}
// One library item put down (the A press's two ways, without the cave chain and quest items): live where it has a template.
// rot: its axes before the turn, for a part that leans; it then stands as those say whatever way the object near by stands.
static void PlaceLib(void* w, const LibItem& from, const float at[3], float yaw, int stroke, const float* rot = nullptr, bool exact = false) {
    if (g_ed.nPlaced >= 4096) return;
    LibItem li = from; if (exact) { static const float I[9] = { 1, 0, 0, 0, 1, 0, 0, 0, 1 }; memcpy(li.rows, rot ? rot : I, 36); }
    if (li.templ) {
        void* e = InstantiateSolid(li.templ); if (!e) { Log("set: could not copy %s", li.name.c_str()); return; }
        Pose(e, li, yaw, at, false); AddTo(w, e); g_ed.placed[g_ed.nPlaced++] = { e, { at[0], at[1], at[2] }, li.name, li.id, yaw, stroke };
        AppendPlaced(PlacedText(li.name, li.id, at, yaw, (const float*)((uintptr_t)e + 0x10)) + li.datafile + "||l:" + std::to_string(g_ed.detail) + "\n");
    } else {
        const float c = cosf(yaw), sn = sinf(yaw); float m[16] = { c, sn, 0, 0, -sn, c, 0, 0, 0, 0, 1, 0, at[0], at[1], at[2], 1 };
        if (rot) for (int r = 0; r < 3; ++r) { m[4 * r] = c * rot[3 * r] - sn * rot[3 * r + 1]; m[4 * r + 1] = sn * rot[3 * r] + c * rot[3 * r + 1]; m[4 * r + 2] = rot[3 * r + 2]; }
        g_ed.placed[g_ed.nPlaced++] = { nullptr, { at[0], at[1], at[2] }, li.name, li.id, yaw, stroke, (int)li.src[1] };
        if (rot) { PlacedRec& nr = g_ed.placed[g_ed.nPlaced - 1]; nr.tilted = true; for (int i = 0; i < 3; ++i) for (int j = 0; j < 3; ++j) nr.rot[i * 3 + j] = m[i * 4 + j]; }
        AppendPlaced(PlacedText(li.name, li.id, at, yaw, m) + li.datafile + "|" + li.ship + "|f:" + li.from + "|l:" + std::to_string(g_ed.detail) + "\n");
    }
}
static bool Gathered(const PlacedRec& r) { return r.serial && std::find(g_gather.begin(), g_gather.end(), r.serial) != g_gather.end(); }
// The map's own objects can be gathered too (a guard post of Havana, a camp of an island): sets.txt is kept for every map,
// so a set gathered on the sea map can be put down on an own map.
struct GatherObj { uint64_t id; std::string label; float p[3], yaw; };
// A map object by the catalog's piece it is a copy of ("GEN_Barrels_01A_106" -> catalog "GEN_Barrels_01A"), so a set made
// of it can be put down on any map (the live library item of the sea map only exists there).
// A catalog piece that is not a tile of its own (the library keeps one tile per name): a library item made from its row.
static const LibItem* CatItem(uint64_t id) {
    static std::map<uint64_t, LibItem> made; auto m = made.find(id); if (m != made.end()) return &m->second;
    auto it = g_catById.find(id); if (it == g_catById.end()) return nullptr;
    LibItem li{}; li.kind = "prop"; li.id = id; li.datafile = it->second.cell; li.from = it->second.from; li.name = Pretty(it->second.name);
    static const float I[12] = { 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0 }; memcpy(li.rows, I, sizeof I);
    return &made.emplace(id, li).first->second;
}
static uint64_t CatalogIdFor(const std::string& raw, std::string& label) {
    std::string base = raw; const size_t u = base.find_last_of('_');
    if (u != std::string::npos && u + 1 < base.size() && base.find_first_not_of("0123456789", u + 1) == std::string::npos) base.resize(u);
    for (auto& kv : g_catById) if (kv.second.name == base || kv.second.name == raw) {
        label = Pretty(kv.second.name);
        for (int t = 0; t < kTabs; ++t) for (auto& l : g_ed.lib[t]) if (!l.templ && l.id == kv.first) label = l.name;
        return kv.first;
    }
    return 0;
}
static std::vector<GatherObj> g_gatherObj;
static void MakeSetAt(const float o[3], float oyaw) {
    PieceSet st; int top = 0; for (auto& q : g_sets) top = (std::max)(top, atoi(q.name.c_str())); char nm[32]; sprintf_s(nm, "%d", top + 1); st.name = nm;
    const float c = cosf(-oyaw), sn = sinf(-oyaw); int missing = 0;
    auto add = [&](const std::string& label, uint64_t id, const float* p, float yaw) {
        if (!LibFor(label, id) && !g_catById.count(id)) { ++missing; return; }   // a catalog piece is found on whatever map it is put down
        const float dx = p[0] - o[0], dy = p[1] - o[1];
        st.parts.push_back({ label, id, { dx * c - dy * sn, dx * sn + dy * c, p[2] - o[2] }, yaw - oyaw });
    };
    for (int i = 0; i < g_ed.nPlaced; ++i) { const PlacedRec& q = g_ed.placed[i]; if (Gathered(q)) add(q.label, q.id, q.p, q.yaw); }
    for (auto& g : g_gatherObj) add(g.label, g.id, g.p, g.yaw);
    g_gather.clear(); g_gatherObj.clear();
    if (st.parts.empty()) { Toast(true, "None of these pieces can be copied"); return; }
    g_sets.push_back(st); KeepSets(); SetItems();
    g_jumpTab = kTabObjects; g_jumpItem = (int)g_sets.size() - 1; g_ed.yaw = oyaw; g_sel = {};
    Log("set: %s, %u pieces (%d left out)", st.name.c_str(), (unsigned)st.parts.size(), missing);
    Toast(false, missing ? "Set %s: %u pieces (%d can't be copied) - A puts it down" : "Set %s: %u pieces - A puts it down anywhere", st.name.c_str(), (unsigned)st.parts.size(), missing);
}
// A patrol soldier's walk (Map Studio's "route", modmap.rs route_body): 2 to 24 stops, each with a wait in seconds.
// Kept as "r:" in his placed.txt line: o|b (round, or back the way he came), then ";x,y,z,s" per stop.
struct Stop { float p[3], wait; };
static std::vector<Stop> RouteStops(const std::string& r, bool* round = nullptr) {
    std::vector<Stop> v; if (round) *round = !r.empty() && r[0] == 'o';
    for (size_t q = r.find(';'); q != std::string::npos; q = r.find(';', q + 1)) { Stop s{}; if (sscanf_s(r.c_str() + q + 1, "%f,%f,%f,%f", &s.p[0], &s.p[1], &s.p[2], &s.wait) == 4) v.push_back(s); }
    return v;
}
static std::string RouteText(const std::vector<Stop>& v, bool round) {
    if (v.empty()) return ""; std::string o = round ? "o" : "b"; char t[96];
    for (auto& s : v) { sprintf_s(t, ";%.2f,%.2f,%.2f,%.0f", s.p[0], s.p[1], s.p[2], s.wait); o += t; }
    return o;
}
static std::string WithField(const std::string& line, const char* key, const std::string& val) {   // set or drop a "key:" field
    std::string l = line; while (!l.empty() && (l.back() == '\n' || l.back() == '\r')) l.pop_back();
    const std::string k = std::string("|") + key; size_t a = l.find(k);
    if (a != std::string::npos) { size_t b = l.find('|', a + 1); l.erase(a, b == std::string::npos ? std::string::npos : b - a); }
    if (!val.empty()) l += k + val;
    return l + "\n";
}
// The ground people walk on (navmesh), through the calls bf-coop's pilot uses live (AC4-SDK src/pilot_world.cpp, IDA
// 2026-11-15): NavWorld sub_45DD20 cdecl(World*); triangle at a point sub_47A980(nav, vec4*, 0, 0, 0, 1.75f, 0) retn 18h;
// straight-line check sub_47EA80(nav, 0, a, b, 0, 0, err[3], 0, 0.5f, 0, 0) retn 28h, low byte 0 = clear.
// In game 2026-12-18: a soldier placed off it never came, one on it came and walked; a walk drawn across ground
// without it stopped him where it ended (80.1,-10.1). Game thread only (the editor's pad tick).
static bool OnNav(const float p[3]) {
    void* w = ((void*(__cdecl*)())0x54D4D0)(); if (!w) return false;
    void* nav = ((void*(__cdecl*)(void*))0x45DD20)(w); if (!nav) return false;
    alignas(16) float q[4] = { p[0], p[1], p[2] + 0.5f, 0 };
    return ((void*(__thiscall*)(void*, void*, int, void*, void*, float, int))0x47A980)(nav, q, 0, nullptr, nullptr, 1.75f, 0) != nullptr;
}
static std::vector<std::array<float, 3>> g_navQ;   // test aid "navq x y z ...": answered on the main thread
static SRWLOCK g_navQL = SRWLOCK_INIT;
// Load-by-id test (spec-loading.md F1, re-read 2026-12-18): sub_74EEE0(ecx = 12-byte record {busy, cancel, +4 handle,
// +8 count}, SmallArray{+0 u64*, +6 u16 count}*, HandleHolder* 0x027F3F90) issues AddLoadTask per id not yet loaded; the
// engine command queue clears busy. Every *.forge is mounted at boot (sub_4557B0), so a datablock of another map is a
// loadable root. HandleContainer GetObjectByID 0x00A1F160 stdcall(lo, hi). UNVERIFIED live: that is what this tests.
struct LoadJob { uint64_t id; alignas(8) uint8_t rec[12]; uint64_t ids[1]; uint8_t arr[8]; bool fired, warned; DWORD at; };
static std::vector<LoadJob*> g_loads; static SRWLOCK g_loadL = SRWLOCK_INIT;
static std::vector<uint64_t> g_spawnIds;
// Object by id through a hard reference (CreateReference sub_A0BE50 thiscall(0x04DD5FA0, lo, hi, obj 0): the engine's own
// loaders use it; GetObjectByID 0x00A1F160 faulted at 0x00A1DC18 on a just-loaded datablock id (live 2026-12-18) and the
// fault left the handle lock 0x04DD6020 held, which froze the game). The reference is kept for the session (keeps it loaded).
static std::unordered_map<uint64_t, int*> g_refs;
bool OverlayBufferInfo(void* p, unsigned* bytes, unsigned* usage, unsigned* cpu, unsigned* bind);
// An own map's object: only while he is there, and never held. The world holds them; what this plug-in still held when it was torn
// down stayed behind (45 ground textures, in game 2026-12-28) and the next own map, with the same ids, got them. So the count goes
// back to what it was: an object nobody counts (0) stays as it is, a cell made only by this question is given back.
static void* PeekObj(uint64_t id) {
    int* hc = ((int*(__thiscall*)(void*, uint32_t, uint32_t, uint32_t))0x00A0BE50)((void*)0x04DD5FA0, (uint32_t)id, (uint32_t)(id >> 32), 0); if (!hc) return nullptr;
    void* o = (void*)(uintptr_t)(hc[0] & (hc[2] >> 31));
    if ((InterlockedDecrement((volatile LONG*)&hc[2]) & 0xFFFFFF) == 0 && !hc[0]) ((void(__thiscall*)(void*, void*))0x00A0C160)((void*)0x04DD5FA0, hc);
    return o;
}
static void* OwnObj(uint64_t id) { void* w = ((void*(__cdecl*)())0x54D4D0)(); return w && OwnWorld(w) ? PeekObj(id) : nullptr; }
static void* ObjById(uint64_t id) {
    int* hc = nullptr; auto it = g_refs.find(id);
    if ((uint32_t)(id >> 32) >= 0x2A && (uint32_t)(id >> 32) <= 0x2F) return OwnObj(id);
    if (it != g_refs.end()) hc = it->second;
    else { hc = ((int*(__thiscall*)(void*, uint32_t, uint32_t, uint32_t))0x00A0BE50)((void*)0x04DD5FA0, (uint32_t)id, (uint32_t)(id >> 32), 0); if (hc) g_refs[id] = hc; }
    return hc ? (void*)(uintptr_t)(hc[0] & (hc[2] >> 31)) : nullptr;
}
// Forge open + direct AddLoadTask (IDA 2026-12-18): the world loader (sub_563970 case 7) takes the group of a world's
// forge from sub_7188E0 -> sub_A421A0("PC_<World>", 1, 0, 0) (cdecl; -> mgr vt[22] sub_A0AB40 "Data%s.%sforge", ref-counted
// open, returns the group id), then loads by id with that group. The loader routes every read through the group, so an id of
// a forge the current world did not open hangs the loader thread (live 2026-12-18: own map + Havana cell) or faults in
// sub_A062E0 (open world, group not listed). AddLoadTask sub_A2A6C0 cdecl(0, groupA, groupB, lo, hi, HandleHolder*, cb,
// ctx, ref, byte, immediate); cb cdecl(status 1/2/0, ref, task+4, task+8, ctx) on the loader thread.
struct DirectLoad { uint64_t id; int group; uint32_t holder; volatile LONG done, status; bool fired, warned; DWORD at; };
// Live pieces: every placed piece not yet in the world (a marker: not in the saved map) whose catalog row names its cell is
// loaded from its island's forge and copied in where it stands (2026-12-18). MapCreator\cellids.txt "forge\tcell\tfileid"
// (examples/cellids.rs over the six forges the catalog lends from).
static std::unordered_map<std::string, uint64_t> g_cellIds;   // "from|cell" -> datablock file id
static std::unordered_map<std::string, int> g_groups;          // "PC_<forge>" -> loader group
static std::unordered_map<uint64_t, int> g_cellState;          // datablock id -> 1 asked, 2 ready, 3 failed
static std::unordered_set<uint64_t> g_liveFailed;             // entity ids that did not come
static DWORD g_liveLast; static int g_liveMade;
// A copy made from a block we loaded ourselves has no owner: 23 s later the handle collector (sub_A0B150, the handle
// ring at +100 of 0x04DD5FA0: object vt[7], then the delete queue sub_A29D90 on the loader thread) frees it, measured
// 2026-12-18 with a logging vtable (slot 0 from 0x00A29E24). Holding one reference on its own handle cell (entity +0xC8,
// refcount in the low 24 bits of cell[2], as CreateReference 0x00A0BE50 adds) keeps it.
static std::vector<std::pair<int*, void*>> g_kept;   // let go when their world is gone (swap_game.inl)
static bool KeepAlive(void* e) {
    __try { int* hc = *(int**)((uintptr_t)e + 0xC8); if (!hc || (void*)(uintptr_t)hc[0] != e) { Log("keep: %p handle cell %p does not point back (%08X)", e, hc, hc ? hc[0] : 0); return false; }
        InterlockedExchangeAdd((volatile LONG*)&hc[2], 1); g_kept.push_back({ hc, e }); return true; } __except (1) { return false; }
}
static int SafeOpenForge(const char* fn) { __try { return ((int(__cdecl*)(const char*, int, int, int))0x00A421A0)(fn, 1, 0, 0); } __except (ExAt(GetExceptionInformation())) { return -1; } }
static void* SafeInstantiate(void* t) { __try { return Instantiate((uintptr_t)t); } __except (ExAt(GetExceptionInformation())) { return nullptr; } }
static void* SafeSolid(void* t) { __try { return InstantiateSolid((uintptr_t)t); } __except (ExAt(GetExceptionInformation())) { return nullptr; } }
static bool SafePoseAdd(void* w, void* e, const LibItem& li, float yaw, const float p[3]);
static void* g_watchEnt; static DWORD g_watchAt;
// Who destroys a live copy (debug, 2026-12-18): the copy gets its own vtable whose first slots log the caller chain.
static volatile LONG g_vtHit[4]; static DWORD g_vtRet[4][10]; static void* g_vtOrig[4];
#define VT_THUNK(N) static __declspec(naked) void VtThunk##N() { __asm { pushad } __asm { mov eax, [esp + 32] } __asm { mov g_vtRet[N * 40], eax } \
    __asm { mov ebx, ebp } __asm { mov ecx, 0 } \
    __asm { L##N: cmp ecx, 9 } __asm { jge D##N } __asm { cmp ebx, esp } __asm { jb D##N } __asm { mov edx, esp } __asm { add edx, 0x200000 } __asm { cmp ebx, edx } __asm { jae D##N } \
    __asm { mov eax, [ebx + 4] } __asm { mov g_vtRet[N * 40 + 4 + ecx * 4], eax } __asm { mov ebx, [ebx] } __asm { inc ecx } __asm { jmp L##N } \
    __asm { D##N: mov g_vtHit[N * 4], 1 } __asm { popad } __asm { jmp dword ptr [g_vtOrig + N * 4] } }
VT_THUNK(0) VT_THUNK(1) VT_THUNK(2) VT_THUNK(3)
static void WatchVtable(void* e) {
    static void** copy; const uint32_t vt = *(uint32_t*)e; Log("watch: copy %p vtable %08X", e, vt);
    if (!copy) { copy = (void**)VirtualAlloc(nullptr, 4096, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE); }
    memcpy(copy, (void*)(uintptr_t)vt, 4 * 200);
    void* th[4] = { (void*)&VtThunk0, (void*)&VtThunk1, (void*)&VtThunk2, (void*)&VtThunk3 };
    for (int i = 0; i < 4; ++i) { g_vtOrig[i] = copy[i]; copy[i] = th[i]; }
    *(void***)e = copy;
}
static void VtReport() { for (int i = 0; i < 4; ++i) if (InterlockedExchange(&g_vtHit[i], 0)) Log("watch: slot %d called from %08X | %08X %08X %08X %08X %08X %08X %08X %08X %08X", i, g_vtRet[i][0], g_vtRet[i][1], g_vtRet[i][2], g_vtRet[i][3], g_vtRet[i][4], g_vtRet[i][5], g_vtRet[i][6], g_vtRet[i][7], g_vtRet[i][8], g_vtRet[i][9]); }
static volatile LONG g_lifeOn;   // life_game.inl
static void LoadCellIds() {
    char f[MAX_PATH]; sprintf_s(f, "%scellids.txt", g_work); FILE* in = nullptr; if (fopen_s(&in, f, "r") || !in) { Log("live: cellids.txt missing - no live pieces"); return; }
    char a[64], b[96], h[24]; while (fscanf_s(in, "%63s %95s %23s", a, (unsigned)sizeof a, b, (unsigned)sizeof b, h, (unsigned)sizeof h) == 3) g_cellIds[std::string(a) + "|" + b] = _strtoui64(h, nullptr, 16);
    fclose(in); Log("live: %u cells known", (unsigned)g_cellIds.size());
    sprintf_s(f, "%slivelife.txt", g_work); if (GetFileAttributesA(f) != INVALID_FILE_ATTRIBUTES) InterlockedExchange(&g_lifeOn, 1);
}
static std::vector<DirectLoad*> g_dloads; static std::vector<std::string> g_forgeOpen;
static void __cdecl DirectLoadCb(int status, int, int, int, int ctx) { DirectLoad* d = (DirectLoad*)(uintptr_t)ctx; InterlockedExchange(&d->status, status); InterlockedExchange(&d->done, 1); }
// Start loading a block of an island's file (or note that it is there): its state, 1 asked, 2 ready, 3 failed.
static int AskCell(const std::string& forge, uint64_t cell) {
    int& st = g_cellState[cell]; if (st) return st;
    if (ObjById(cell)) return st = 2;
    const std::string fn = "PC_" + forge; auto gi = g_groups.find(fn); int g;
    if (gi != g_groups.end()) g = gi->second; else { g = SafeOpenForge(fn.c_str()); g_groups[fn] = g; Log("live: opened %s, group %d", fn.c_str(), g); }
    if (g < 0) return st = 3;
    DirectLoad* d = new DirectLoad{}; d->id = cell; d->group = g; g_dloads.push_back(d); return st = 1;
}
// An island keeps the walls, roofs and trims that many houses share out of their blocks: in the block of its far-away stand-ins
// (<Map>_Fakes) and in its biggest place, both always loaded there. Without them a house shown before a save has dark and
// plain grey parts (in game 2026-12-29; examples/livelooks.rs: 11,237 names in the stand-ins, 2,141 in the biggest places, over
// the blocks of the catalog). 2: there, or there is nothing to wait for; 1: on the way; 5: not asked yet.
// Loading a block keeps only what something refers to, and what a later block needs of these two files nobody refers to yet:
// a Havana house still had dark trims (in game 2026-12-29). So each look the catalog's blocks name there gets a reference first
// (looks.txt "<map>\t<id>", examples/looks.rs; 224 to 305 per city, 60 to 73 MB with their pictures).
static std::unordered_map<std::string, std::vector<uint64_t>> g_looksOf;
static void HoldLooks(const std::string& forge) {
    static bool read; if (!read) { read = true; char f[MAX_PATH]; sprintf_s(f, "%slooks.txt", g_work); FILE* in = nullptr;
        if (!fopen_s(&in, f, "r") && in) { char a[64], h[24]; while (fscanf_s(in, "%63s %23s", a, (unsigned)sizeof a, h, (unsigned)sizeof h) == 2) g_looksOf[a].push_back(_strtoui64(h, nullptr, 16)); fclose(in); }
        else Log("live: looks.txt missing - just placed houses can have plain parts"); }
    for (uint64_t id : g_looksOf[forge]) ObjById(id);
}
static void SayLooks(const std::string& forge) {
    static std::unordered_set<std::string> said; if (!said.insert(forge).second) return;
    int n = 0; uint64_t miss = 0; for (uint64_t id : g_looksOf[forge]) if (ObjById(id)) ++n; else miss = id;
    Log("live: %d of the %u looks %s's houses share are here (one that is not: %llX)", n, (unsigned)g_looksOf[forge].size(), forge.c_str(), (unsigned long long)miss);
}
static int LiveBase(const std::string& forge, bool ask) {
    static std::unordered_map<std::string, std::vector<uint64_t>> known;
    auto it = known.find(forge);
    if (it == known.end()) {
        std::vector<uint64_t> v; auto f = g_cellIds.find(forge + "|" + forge + "_Fakes");
        if (f != g_cellIds.end()) {
            v.push_back(f->second); const std::string pre = forge + "|Cell"; std::string top;
            for (auto& c : g_cellIds) if (!c.first.compare(0, pre.size(), pre) && c.first > top) top = c.first;
            if (!top.empty()) v.push_back(g_cellIds[top]);
        }
        it = known.emplace(forge, v).first;
    }
    int all = 2;
    for (uint64_t id : it->second) {
        auto s = g_cellState.find(id); int st = s == g_cellState.end() ? 0 : s->second;
        if (!st) { if (!ask) return 5; if (id == it->second[0]) HoldLooks(forge); st = AskCell(forge, id); }
        if (st == 1) all = 1;
    }
    if (all == 2 && !it->second.empty()) SayLooks(forge);
    return all;
}
// A catalog piece from any island: 0 not one (no cell known), 1 its block is loading, 2 ready, 3 it did not load, 5 not asked.
// ask: start loading its block now. Call with g_loadL held (the watch thread queues loads too).
static int LiveCell(uint64_t id, bool ask, bool life = false) {
    auto ct = g_catById.find(id); if (ct == g_catById.end() || !(life ? ct->second.life : ct->second.prop)) return 0;
    const std::string forge = ct->second.from.empty() ? "CaribbeanSea" : ct->second.from;
    auto ci = g_cellIds.find(forge + "|" + ct->second.cell); if (ci == g_cellIds.end()) return 0;
    const uint64_t cell = ci->second; if (NoShapeCell(cell) && !ObjById(cell)) return 3; const int st = g_cellState[cell];
    if (!life) { const int b = LiveBase(forge, ask); if (b != 2) return b; }
    if (st == 0 && ask) return AskCell(forge, cell);
    return st == 0 ? 5 : st;   // 5: known, not asked yet
}
static bool AskLoad(DirectLoad* d) { __try { ((int(__cdecl*)(int, int, int, uint32_t, uint32_t, void*, void*, void*, int, int, int))0x00A2A6C0)(0, d->group, -1, (uint32_t)d->id, (uint32_t)(d->id >> 32), &d->holder, (void*)&DirectLoadCb, d, 0, 0, 0); return true; } __except (ExAt(GetExceptionInformation())) { return false; } }
static bool SafePoseAdd(void* w, void* e, const LibItem& li, float yaw, const float p[3]) { __try { Pose(e, li, yaw, p, false); AddTo(w, e); return true; } __except (ExAt(GetExceptionInformation())) { return false; } }
static bool AskEngineLoad(LoadJob* j) { __try { ((void(__thiscall*)(void*, void*, void*))0x0074EEE0)(j->rec, j->arr, (void*)0x027F3F90); return true; } __except (ExAt(GetExceptionInformation())) { return false; } }
static bool SafeSetAdd(void* w, void* e, const float* p) { __try { SetPos(e, p); AddTo(w, e); return true; } __except (ExAt(GetExceptionInformation())) { return false; } }
#include "life_game.inl"
// Live copies the world no longer holds. When Edward dies the game builds the world again a few seconds after it already
// names the new arrival point (in game 2026-12-29: boot at 58:48, Edward back on his feet between 58:54 and 59:01, the copies
// of 58:48 gone), so copies put in before that are lost. Three looks in a row, a second apart and with Edward there, that do
// not find a copy among the world's objects: it is made again, at most three times.
static void* PlayerOf(void* w);
static std::unordered_map<unsigned, int> g_liveTries;   // by serial
static void LiveLost(void* w) {
    static DWORD last; static int gone; static void* of; static void* seenPl; const DWORD now = GetTickCount(); if (now - last < 1000) return; last = now;
    void* pl = PlayerOf(w); if (pl != seenPl) { Log("live: Edward is %p in world %p (was %p)", pl, w, seenPl); seenPl = pl; gone = 0; }
    if (!pl || w != of) { of = w; gone = 0; return; }
    bool any = false; for (int k = 0; k < g_ed.nPlaced && !any; ++k) any = g_ed.placed[k].ent != nullptr; if (!any) { gone = 0; return; }
    std::unordered_set<uint32_t> in; const uint32_t arr = Rd<uint32_t>((uintptr_t)w + 0x80), cnt = Rd<uint32_t>((uintptr_t)w + 0x84);
    for (uint32_t i = 0; arr && i < cnt && i < 200000; ++i) { const uint32_t rec = Rd<uint32_t>(arr + 4 * i); if (rec && Rd<int32_t>(rec + 8) < 0) in.insert(Rd<uint32_t>(rec)); }
    std::vector<int> lost; for (int k = 0; k < g_ed.nPlaced; ++k) { const PlacedRec& r = g_ed.placed[k]; if (r.ent && !in.count((uint32_t)(uintptr_t)r.ent) && g_liveTries[r.serial] < 3) lost.push_back(k); }
    if (lost.empty()) { gone = 0; return; }
    if (++gone < 3) return; gone = 0;
    for (int k : lost) { PlacedRec& r = g_ed.placed[k]; ++g_liveTries[r.serial]; r.ent = nullptr; }
    Log("live: %u pieces were gone from the world, they come in again", (unsigned)lost.size());
}
static void LoadTick() {
    if (!TryAcquireSRWLockExclusive(&g_loadL)) return;
    for (auto& nm : g_forgeOpen) {
        int g = SafeOpenForge(nm.c_str());
        Log("openforge %s: group %d", nm.c_str(), g);
    }
    g_forgeOpen.clear();
    for (size_t i = 0; i < g_dloads.size();) {
        DirectLoad* d = g_dloads[i];
        if (!d->fired) {
            d->holder = 0x04DD5F8C; d->fired = true; d->at = GetTickCount();
            ObjById(d->id);   // hard reference first: sub_A412C0 ends in sub_A54430, which drops what nothing holds (live: loaded, then gone)
            if (AskLoad(d)) Log("loadin %d %llX: asked (thread %u)", d->group, d->id, GetCurrentThreadId());
            else { Log("loadin %llX: exception %08X at %08X (read %08X)", d->id, g_exCode, g_exAt, g_exRead); if (g_cellState.count(d->id)) g_cellState[d->id] = 3; g_dloads.erase(g_dloads.begin() + i); continue; }
        } else if (d->done) { void* o = ObjById(d->id); Log("loadin %llX: status %d after %u ms, object %p", d->id, d->status, GetTickCount() - d->at, o); if (g_cellState.count(d->id)) g_cellState[d->id] = o ? 2 : 3; g_dloads.erase(g_dloads.begin() + i); continue; }
        else if (!d->warned && GetTickCount() - d->at > 30000) { Log("loadin %llX: no answer after 30 s", d->id); d->warned = true; }
        ++i;
    }
    for (size_t i = 0; i < g_loads.size();) {
        LoadJob* j = g_loads[i];
        if (!j->fired) {
            memset(j->rec, 0, 12); *(uint32_t*)(j->rec + 4) = 0x04DD5F8C; j->ids[0] = j->id;
            *(uint64_t**)j->arr = j->ids; *(uint16_t*)(j->arr + 4) = 1; *(uint16_t*)(j->arr + 6) = 1;
            if (AskEngineLoad(j)) { j->fired = true; j->at = GetTickCount(); Log("loadid %llX: asked, busy %d count %u", j->id, j->rec[0], *(uint32_t*)(j->rec + 8)); }
            else { Log("loadid %llX: exception %08X at %08X (read %08X)", j->id, g_exCode, g_exAt, g_exRead); g_loads.erase(g_loads.begin() + i); continue; }   // leaks j on purpose
        } else if (!j->rec[0]) { Log("loadid %llX: done after %u ms, object %p", j->id, GetTickCount() - j->at, ObjById(j->id)); g_loads.erase(g_loads.begin() + i); continue; }
        else if (!j->warned && GetTickCount() - j->at > 30000) { Log("loadid %llX: still busy after 30 s (kept alive)", j->id); j->warned = true; }
        ++i;
    }
    if ((g_ed.libBuilt || g_booted) && !g_cellIds.empty() && GetTickCount() - g_liveLast > 250) { g_liveLast = GetTickCount();
        void* w = ((void*(__cdecl*)())0x54D4D0)(); int asked = 0; if (w != g_sessW || !w || WorldId(w) != g_sessId) w = nullptr;   // only in the world they belong to
        if (w) LiveLost(w);
        for (int k = 0; k < g_ed.nPlaced && w; ++k) {
            PlacedRec& r = g_ed.placed[k]; if (r.ent || (r.baked && !g_liveOnly.count(r.id)) || !r.id || g_liveFailed.count(r.id)) continue;
            int st = LiveCell(r.id, false); if (st == 0) continue;
            if (st == 5) { if (asked >= 2) continue; ++asked; st = LiveCell(r.id, true); }
            if (st == 3) { g_liveFailed.insert(r.id); Log("live: %s - its block did not load", r.label.c_str()); continue; }
            if (st != 2) continue;
            void* t = ObjById(r.id); if (!t) { g_liveFailed.insert(r.id); Log("live: %s (%llX) not in its block", r.label.c_str(), r.id); continue; }
            void* e = SafeSolid(t);
            if (!e) { g_liveFailed.insert(r.id); Log("live: %s - no copy", r.label.c_str()); continue; }
            LibItem li{}; static const float I[12] = { 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0 }; memcpy(li.rows, I, sizeof I); float yaw = r.yaw;
            if (r.tilted) { memcpy(li.rows, r.rot, sizeof r.rot); yaw = 0; }
            if (SafePoseAdd(w, e, li, yaw, r.p)) { KeepAlive(e); r.ent = e; ++g_liveMade; Log("live: %s in from its island (%d so far)", r.label.c_str(), g_liveMade); } else { Log("live: %s - add failed %08X at %08X", r.label.c_str(), g_exCode, g_exAt); g_liveFailed.insert(r.id); }
        }
    }
    if (g_ed.libBuilt || g_booted) { void* w = ((void*(__cdecl*)())0x54D4D0)(); if (w && w == g_sessW && WorldId(w) == g_sessId) LifeTick(w); }
    for (uint64_t id : g_spawnIds) {
        void* o = ObjById(id);
        Log("spawnid %llX: object %p", id, o);
        if (!o) continue;
        void* w = ((void*(__cdecl*)())0x54D4D0)(); void* e = nullptr;
        e = SafeInstantiate(o);
        if (!e) { Log("spawnid %llX: no copy", id); continue; }
        float at[3] = { g_cursor.p[0], g_cursor.p[1], g_cursor.p[2] };
        { const float* pp = at; LibItem li{}; (void)li; if (SafeSetAdd(w, e, pp)) Log("spawnid %llX: copy %p added at %.1f %.1f %.1f", id, e, at[0], at[1], at[2]); else Log("spawnid: add exception %08X", g_exCode); }
    }
    g_spawnIds.clear();
    ReleaseSRWLockExclusive(&g_loadL);
}
static void NavQTick() { if (!TryAcquireSRWLockExclusive(&g_navQL)) return; for (auto& q : g_navQ) Log("navq %.2f %.2f %.2f -> %s", q[0], q[1], q[2], OnNav(q.data()) ? "walking ground" : "none"); g_navQ.clear(); ReleaseSRWLockExclusive(&g_navQL); }
static bool NavLine(const float a[3], const float b[3]) {
    void* w = ((void*(__cdecl*)())0x54D4D0)(); if (!w) return false;
    void* nav = ((void*(__cdecl*)(void*))0x45DD20)(w); if (!nav) return false;
    alignas(16) float A[4] = { a[0], a[1], a[2], 0 }, B[4] = { b[0], b[1], b[2], 0 }; uint32_t err[3] = {};
    return (unsigned char)((char(__thiscall*)(void*, int, void*, void*, void*, void*, void*, int, float, int, int))0x47EA80)(nav, 0, A, B, nullptr, nullptr, err, 0, 0.5f, 0, 0) == 0;
}
static bool Walker(const PlacedRec& r) {   // a soldier of a patrol: his source walks a route the copy can take over
    for (auto& l : g_ed.lib[kTabPeople]) if (l.id == r.id) return l.kind == "guard" && l.name.find("patrol") != std::string::npos;
    return false;
}
static bool CopyToHand(const std::string& label, uint64_t id, float yaw) {
    for (int pass = 0; pass < 2; ++pass)
        for (int t = 0; t < kTabs; ++t)
            for (size_t i = 0; i < g_ed.lib[t].size(); ++i) {
                const LibItem& l = g_ed.lib[t][i];
                if (l.kind == "brush" || l.kind == "ground" || l.kind == "surface" || l.kind == "weather" || l.kind == "time" || l.kind == "name" || l.kind == "start" || l.kind == "goal" || l.kind == "set" || l.kind == "road" || l.kind == "fog" || l.kind == "air" || l.kind == "edge" || l.kind == "share" || l.kind == "load") continue;
                if (pass == 0 ? l.name == label : (id && l.id == id)) {
                    g_jumpTab = t; g_jumpItem = (int)i; g_ed.yaw = yaw; g_sel = {};
                    Log("copy: %s -> tab %d item %d, turn %.0f", label.c_str(), t, (int)i, yaw * 57.2958f);
                    Toast(false, "A copy of %s is in your hand", l.name.c_str());
                    return true;
                }
            }
    Log("copy: %s (%llX) is not in the library", label.c_str(), (unsigned long long)id);
    Toast(true, "%s can't be copied yet (it is not in the library)", label.c_str());
    return false;
}
static float g_turnStep = 0.2618f, g_turnOnce;   // one press of X / Y, in radians; g_turnOnce: this once by exactly so much (a piece that lines up with a wall)
static void EditPlaced(const Pad* p, uint16_t b, uint16_t down) {
    if (g_sel.pi >= 0 && (down & 0x0080) && !(b & 0x0200)) {   // RS: its detail, if it has one (else nothing changes and there is nothing to undo)
        auto& v = PlacedLines(); const int li = PipeLine(v, g_sel.pi);
        if (li < 0 || v[li].find("|l:") == std::string::npos) { if (g_sel.pi < g_ed.nPlaced) Toast(true, "%s has no detail setting", g_ed.placed[g_sel.pi].label.c_str()); down &= ~0x0080; }
    }
    const int pi = g_sel.pi; if (pi < 0 || pi >= g_ed.nPlaced) { g_sel = {}; return; }
    PlacedRec& r = g_ed.placed[pi]; void* e = g_sel.ent;
    if ((down & 0x8000) && (b & 0x0200) && (!g_gather.empty() || !g_gatherObj.empty())) {   // RB + Y with pieces gathered: they become a set, this piece its middle
        if (!r.serial) r.serial = ++g_serial;
        if (!Gathered(r)) g_gather.push_back(r.serial);
        const float o[3] = { r.p[0], r.p[1], r.p[2] }; MakeSetAt(o, r.yaw); return;
    }
    if ((down & 0x8000) && (b & 0x0200)) { CopyToHand(r.label, r.id, r.yaw); return; }   // RB + Y: copy
    if ((down & 0x4000) && (b & 0x0200) && !Walker(r)) {   // RB + X: gather this piece for a set (again: let it go)
        if (!r.serial) r.serial = ++g_serial;
        auto it = std::find(g_gather.begin(), g_gather.end(), r.serial);
        if (it != g_gather.end()) { g_gather.erase(it); Toast(false, "Let go of %s  (%u gathered)", r.label.c_str(), (unsigned)g_gather.size()); }
        else { g_gather.push_back(r.serial); Toast(false, "Gathered %s  (%u). Aim at the next one, or make the set from Adjust", r.label.c_str(), (unsigned)(g_gather.size() + g_gatherObj.size())); }
        g_sel = {}; return;
    }
    if ((down & (0x4000 | 0x0080)) && (b & 0x0200)) {   // RB + X: a stop of his walk at the cursor; RB + RS: no walk of his own
        if (!Walker(r)) { Toast(true, "Only soldiers of a patrol walk a route (pick one marked patrol)"); return; }
        if ((down & 0x4000) && !g_cursor.ok) { Toast(true, "Aim at the ground to put a stop there"); return; }
        bool round = false; auto v = RouteStops(r.route, &round);
        auto near2 = [&](const float* a, const float* q) { const float dx = a[0] - q[0], dy = a[1] - q[1]; return dx * dx + dy * dy < 4.0f; };
        if (down & 0x0080) { v.clear(); round = false; Toast(false, "%s walks his own way again", r.label.c_str()); }
        else if (!(v.size() >= 3 && near2(v.front().p, g_cursor.p)) && !(!v.empty() && near2(v.back().p, g_cursor.p)) && !OnNav(g_cursor.p)) { Toast(true, "People can't walk there (no walking ground for them) - try nearer the old paths"); Log("route: %.1f %.1f %.1f is off the walking ground", g_cursor.p[0], g_cursor.p[1], g_cursor.p[2]); return; }
        else if (!v.empty() && !near2(v.back().p, g_cursor.p) && !(v.size() >= 3 && near2(v.front().p, g_cursor.p)) && !NavLine(v.back().p, g_cursor.p)) { Toast(true, "He can't walk straight there from the last stop - put a stop in between"); Log("route: no straight walk to %.1f %.1f", g_cursor.p[0], g_cursor.p[1]); return; }
        else if (v.empty()) {
            if (!OnNav(r.p)) { Toast(true, "Move him onto walking ground first: people never come where he stands"); return; }
            if (!NavLine(r.p, g_cursor.p)) { Toast(true, "He can't walk straight there - pick a nearer stop"); return; }
            v.push_back({ { r.p[0], r.p[1], r.p[2] }, 0 }); v.push_back({ { g_cursor.p[0], g_cursor.p[1], g_cursor.p[2] }, 0 }); Toast(false, "Walk: 2 stops. On a stop again: he waits there"); }
        else if (near2(v.back().p, g_cursor.p)) { static const float W[] = { 0, 5, 10, 20 }; int w = 0; while (w < 4 && W[w] != v.back().wait) ++w; v.back().wait = W[(w + 1) % 4]; Toast(false, "He waits %.0f s at this stop", v.back().wait); }
        else if (v.size() >= 3 && near2(v.front().p, g_cursor.p)) { round = !round; Toast(false, round ? "He walks round and round" : "He walks back the way he came"); }
        else if (v.size() >= 24) { Toast(true, "A walk has 24 stops at most"); return; }
        else { v.push_back({ { g_cursor.p[0], g_cursor.p[1], g_cursor.p[2] }, 0 }); Toast(false, "Walk: %u stops", (unsigned)v.size()); }
        PushPUndo(pi, e);   // only now: a stop that was refused leaves nothing to undo
        r.route = RouteText(v, round);
        auto& lines = PlacedLines(); const int li = PipeLine(lines, pi); if (li >= 0) { lines[li] = WithField(lines[li], "r:", r.route); PlacedChanged(); }
        Log("route: piece %d (%s) %u stops, %s", pi, r.label.c_str(), (unsigned)v.size(), round ? "round" : "back");
        return;
    }
    if ((down & 0x2000) && !(b & 0x0200)) { Log("select: done"); Toast(false, "Done with %s", r.label.c_str()); g_sel = {}; return; }   // B: done with it
    static bool raising; const bool rz = p && (b & 0x0200) && (p->rt || p->lt);
    const LibItem* lk = e ? nullptr : LibFor(r.label, r.id);
    float ta = 0; const int tax = (e || (lk && (lk->kind == "prop" || lk->kind == "thing" || lk->kind.empty()))) ? TiltPress(b, down, ta) : -1; float R[9]; bool tilted = false;
    if (((down & (0x1000 | 0x4000 | 0x8000 | 0x0080 | 0x2000)) && !((down & 0x1000) && !g_cursor.ok)) || (rz && !raising) || tax >= 0) PushPUndo(pi, e);
    raising = rz;
    bool changed = false; float dyaw = 0; int detail = -1;
    if (tax >= 0) { const float c = cosf(r.yaw), s = sinf(r.yaw); const float ax[3] = { tax == 0 ? c : -s, tax == 0 ? s : c, 0 }; RotAbout(R, ax, ta); tilted = changed = true; }
    if (down & 0x1000) { if (g_cursor.ok) { memcpy(r.p, g_cursor.p, 12); changed = true; Log("select: placed piece %d moved to %.2f %.2f %.2f", pi, r.p[0], r.p[1], r.p[2]); } else Toast(true, "Aim at the ground to move it there"); }
    if (down & 0xC000) { const float st = g_turnOnce != 0 ? g_turnOnce : (b & 0x0100) ? 0.01745f : g_turnStep; dyaw = (down & 0x4000) ? -st : st; r.yaw += dyaw; changed = true; }
    if (rz) { r.p[2] += ((p->rt - p->lt) / 255.0f) * 3.0f * g_dt; changed = true; }
    if (down & 0x0080) {   // RS: its detail
        auto& v = PlacedLines(); const int li = PipeLine(v, pi); int d = 0; size_t q = li >= 0 ? v[li].find("|l:") : std::string::npos;
        if (q != std::string::npos) { d = (atoi(v[li].c_str() + q + 3) + 1) % kDetails; detail = d; changed = true; Toast(false, "Detail of %s: %s", r.label.c_str(), kDetailNames[d]); }
    }
    if ((down & 0x2000) && (b & 0x0200)) {   // RB + B: delete
        auto& v = PlacedLines(); const int li = PipeLine(v, pi); if (li >= 0) v.erase(v.begin() + li); PlacedChanged();
        if (e) { if (r.ent) RemoveEnt(r.ent); else { const float at[3] = { r.p[0], r.p[1], r.p[2] - 500.0f }; SetPos(e, at); } }
        if (r.ent) g_pundo.back().ent = nullptr;   // a live copy is gone for good: undo brings it back as a marker
        g_pundo.back().del = true; g_pundo.back().saved = pi < g_plSaved; g_pundo.back().saving = pi < g_plSaving; g_pundo.back().saves = g_saves; PiecesGone(pi, 1);
        const std::string nm = r.label;
        for (int i = pi; i + 1 < g_ed.nPlaced; ++i) g_ed.placed[i] = g_ed.placed[i + 1];
        g_ed.placed[--g_ed.nPlaced] = PlacedRec{};
        Log("select: placed piece %d deleted (%d placed)", pi, g_ed.nPlaced); Toast(false, "Deleted %s", nm.c_str()); g_sel = {}; return;
    }
    if (changed) {
        if (e) {
            float* m = (float*)((uintptr_t)e + 0x10); const float cs = cosf(dyaw), sn = sinf(dyaw);
            for (int k = 0; k < 3; ++k) { float* row = m + 4 * k; const float x = row[0], y = row[1]; row[0] = cs * x - sn * y; row[1] = sn * x + cs * y; }
            if (tilted) RotRows(m, R);
            SetPos(e, r.p);
        } else if (tilted || (dyaw != 0 && r.tilted)) {   // a marker: its rows for the silhouette
            if (!r.tilted) { const float c = cosf(r.yaw - dyaw), sn = sinf(r.yaw - dyaw); const float q[9] = { c, sn, 0, -sn, c, 0, 0, 0, 1 }; memcpy(r.rot, q, sizeof q); r.tilted = true; }
            float mm[12] = { r.rot[0], r.rot[1], r.rot[2], 0, r.rot[3], r.rot[4], r.rot[5], 0, r.rot[6], r.rot[7], r.rot[8], 0 };
            if (dyaw != 0) { const float cs = cosf(dyaw), sn = sinf(dyaw); for (int k = 0; k < 3; ++k) { float* row = mm + 4 * k; const float x = row[0], y = row[1]; row[0] = cs * x - sn * y; row[1] = sn * x + cs * y; } }
            if (tilted) RotRows(mm, R);
            for (int i = 0; i < 3; ++i) for (int j = 0; j < 3; ++j) r.rot[i * 3 + j] = mm[i * 4 + j];
        }
        auto& v = PlacedLines(); const int li = PipeLine(v, pi); if (li >= 0) { v[li] = PlacedLineWith(v[li], r, dyaw, detail, tilted ? R : nullptr); PlacedChanged(); }
    }
}
static void UndoPlacedEdit(void* w) {
    if (g_pundo.back().del && g_ed.nPlaced >= 4096) { Toast(true, "A map holds 4096 placed pieces at most"); return; }   // the undo stays for later
    PUndo u = g_pundo.back(); g_pundo.pop_back();
    auto& v = PlacedLines();
    if (u.del) {
        // saves done since the delete: the first of them holds the piece only if it had begun before it, a later one never does
        const bool in = u.saves == g_saves ? u.saved : u.saves == g_saves - 1 && u.saving, inNext = u.saves == g_saves && u.saving && g_plSaving >= 0;
        // the saved map has none of it any more: to the end of the list, behind what it has
        const int at = !in && !inNext && u.idx < (std::max)(g_plSaved, g_plSaving) ? g_ed.nPlaced : u.idx < g_ed.nPlaced ? u.idx : g_ed.nPlaced;
        for (int i = g_ed.nPlaced; i > at; --i) g_ed.placed[i] = g_ed.placed[i - 1];
        g_ed.placed[at] = u.rec; g_ed.placed[at].ent = u.rec.ent && u.ent ? u.rec.ent : nullptr; ++g_ed.nPlaced;
        const int li = PipeLine(v, at); if (li >= 0) v.insert(v.begin() + li, u.line); else v.push_back(u.line);
        if (in) KeepCount("placed_saved.txt", ++g_plSaved); if (inNext) ++g_plSaving; u.idx = at;
        if (!g_ed.placed[at].ent && !u.ent && !u.rec.baked) g_ed.placed[at].ent = LiveAgain(w, g_ed.placed[at], u.line);
    } else {
        int at = -1; for (int i = 0; i < g_ed.nPlaced; ++i) if (g_ed.placed[i].serial == u.rec.serial) { at = i; break; }
        if (at >= 0) { void* keep = g_ed.placed[at].ent; g_ed.placed[at] = u.rec; g_ed.placed[at].ent = keep; const int li = PipeLine(v, at); if (li >= 0) v[li] = u.line; u.idx = at; }
    }
    PlacedChanged();
    if (u.ent) {   // still in the world? (its area can unload)
        const uint32_t arr = Rd<uint32_t>((uintptr_t)w + 0x80), cnt = Rd<uint32_t>((uintptr_t)w + 0x84); bool there = false;
        for (uint32_t i = 0; arr && i < cnt && i < 200000 && !there; ++i) { const uint32_t rec = Rd<uint32_t>(arr + 4 * i); if (rec && Rd<uint32_t>(rec) == (uint32_t)(uintptr_t)u.ent) there = true; }
        if (there) { memcpy((void*)((uintptr_t)u.ent + 0x10), u.m, 48); const float at[3] = { u.m[12], u.m[13], u.m[14] }; SetPos(u.ent, at); }
    }
    g_sel = {};
    Log("undo: placed piece %d %s", u.idx, u.del ? "brought back" : "back where it was"); Toast(false, u.del ? "Undone: deleting %s" : "Undone: change to %s", u.rec.label.c_str());
}
static void EditSelected(const Pad* p, uint16_t b, uint16_t down) {
    void* e = g_sel.ent; float* m = (float*)((uintptr_t)e + 0x10);
    {   // RB + X: gather this object of the map for a set (again: let it go); RB + Y with a gathering: the set, around this one
        std::string catLabel; const uint64_t catId = CatalogIdFor(g_names[g_sel.id].name, catLabel); const bool cat = catId != 0;
        const std::string nmS = cat ? catLabel : Pretty(g_names[g_sel.id].name); const uint64_t idS = cat ? catId : g_sel.id; const float yawS = atan2f(m[1], m[0]);
        auto copyable = [&]() { return cat || LibFor(nmS, idS) != nullptr; };
        auto it = std::find_if(g_gatherObj.begin(), g_gatherObj.end(), [&](const GatherObj& g) { return g.id == idS && fabsf(g.p[0] - m[12]) < 0.05f && fabsf(g.p[1] - m[13]) < 0.05f; });
        if ((down & 0x4000) && (b & 0x0200)) {
            if (it != g_gatherObj.end()) { g_gatherObj.erase(it); Toast(false, "Let go of %s  (%u gathered)", nmS.c_str(), (unsigned)(g_gather.size() + g_gatherObj.size())); }
            else if (!copyable()) Toast(true, "%s can't be copied (not in the library)", nmS.c_str());
            else { g_gatherObj.push_back({ idS, nmS, { m[12], m[13], m[14] }, yawS }); Toast(false, "Gathered %s  (%u). Aim at the next one, or make the set from Adjust", nmS.c_str(), (unsigned)(g_gather.size() + g_gatherObj.size())); }
            Log("gather: map object %llX %s as %llX%s (%u)", (unsigned long long)g_sel.id, nmS.c_str(), (unsigned long long)idS, cat ? " (catalog)" : " (live only)", (unsigned)g_gatherObj.size());
            g_sel = {}; return;
        }
        if ((down & 0x8000) && (b & 0x0200) && (!g_gather.empty() || !g_gatherObj.empty())) {
            if (it == g_gatherObj.end() && copyable()) g_gatherObj.push_back({ idS, nmS, { m[12], m[13], m[14] }, yawS });
            const float o[3] = { m[12], m[13], m[14] }; MakeSetAt(o, yawS); return;
        }
    }
    if ((down & 0x8000) && (b & 0x0200)) { CopyToHand(Pretty(g_names[g_sel.id].name), g_sel.id, atan2f(m[1], m[0])); return; }   // RB + Y: copy
    if ((down & 0x2000) && !(b & 0x0200)) { Log("select: done"); Toast(false, "Done with %s", Pretty(g_names[g_sel.id].name).c_str()); g_sel = {}; return; }   // B: done with it
    static bool raising; const bool rz = p && (b & 0x0200) && (p->rt || p->lt);
    float ta = 0; const int tax = TiltPress(b, down, ta);
    if (((down & (0x1000 | 0x4000 | 0x8000 | 0x0080 | 0x2000)) && !((down & 0x1000) && !g_cursor.ok)) || (rz && !raising) || tax >= 0) PushCUndo(g_sel.id, e);
    raising = rz;
    // Only an edit makes a change of it (selecting alone used to add a no-op "change" every time, which a save wrote as a move).
    if (!((down & (0x1000 | 0xC000 | 0x0080 | 0x2000)) || rz || tax >= 0)) return;
    Change& c = ChangeOf(g_sel.id, e); bool changed = false;
    if (down & 0x1000) { const float at[3] = { g_cursor.p[0], g_cursor.p[1], g_cursor.p[2] }; if (g_cursor.ok) { SetPos(e, at); changed = true; Log("select: moved to %.2f %.2f %.2f", at[0], at[1], at[2]); } else Toast(true, "Aim at the ground to move it there"); }   // A: move here
    if (tax >= 0) {   // LB + d-pad: tilt about its own right side or its forward line (level)
        const float y = atan2f(m[1], m[0]), c = cosf(y), s = sinf(y); const float ax[3] = { tax == 0 ? c : -s, tax == 0 ? s : c, 0 };
        float R[9]; RotAbout(R, ax, ta); RotRows(m, R); const float at[3] = { m[12], m[13], m[14] }; SetPos(e, at); changed = true;
    }
    if (down & 0xC000) {                                                                        // X / Y: turn 15 degrees (LB: 1)
        const float st = g_turnOnce != 0 ? g_turnOnce : (b & 0x0100) ? 0.01745f : g_turnStep, a = (down & 0x4000) ? -st : st, cs = cosf(a), sn = sinf(a);
        for (int r = 0; r < 3; ++r) { float* row = m + 4 * r; const float x = row[0], y = row[1]; row[0] = cs * x - sn * y; row[1] = sn * x + cs * y; }
        const float at[3] = { m[12], m[13], m[14] }; SetPos(e, at); changed = true;
    }
    if (rz) { const float at[3] = { m[12], m[13], m[14] + ((p->rt - p->lt) / 255.0f) * 3.0f * g_dt }; SetPos(e, at); changed = true; }
    if (down & 0x0080) { c.detail = (c.detail + 1) % kDetails; changed = true; Toast(false, "Detail of %s: %s", Pretty(c.name).c_str(), kDetailNames[c.detail]); }   // RS: its detail
    if ((down & 0x2000) && (b & 0x0200)) {                                                      // RB + B: delete (500 m down, as build-mod hides)
        const float at[3] = { m[12], m[13], m[14] - 500.0f }; c.hidden = true; memcpy(c.m, m, 64); SetPos(e, at);
        Toast(false, "Deleted %s", Pretty(c.name).c_str()); g_sel = {}; SaveChanges(); return;
    }
    if (changed) { memcpy(c.m, m, 64); SaveChanges(); }
}
// Another world than the one the lists were loaded in (Edward travelled, or the game built the world again): every pointer in
// them is dead, and the project may be the other app's. All of it is dropped and loads again for the world he is in now.
// False: a save still reads the project - try again next frame.
static void EditorReset();   // editor_game.inl
static bool ResetSession() {
    if (g_saveState == 1 || g_plSaving >= 0) return false;
    FlushFiles(true); ++g_session;
    if (g_app >= 0 && g_ed.libBuilt) { int n = 0; while (n < g_ed.nPlaced && g_ed.placed[n].baked) ++n; g_runPl[g_app] = n; g_runGr[g_app] = (LONG)(std::min)(g_baked, g_ground.size()); }
    Log("session %u: another world (was %llX) - pieces, ground and library load again", g_session, (unsigned long long)g_sessId);
    g_ed.ghost = nullptr; g_ed.ghostLive = false; g_ed.ghostItem = -1; g_ed.stable = 0; g_ed.nPlaced = 0; g_ed.libBuilt = false; g_booted = false;
    for (auto& v : g_ed.lib) v.clear();
    g_sel = {}; g_hover = {}; g_hoverName.clear(); g_changes.clear(); g_sets.clear(); g_gather.clear(); g_gatherObj.clear(); g_setPreview = -1; g_brushes.clear();
    g_cundo.clear(); g_pundo.clear(); g_sundo.clear(); g_qundo.clear(); g_trimmed.clear(); g_undoN = 1; g_stroke = g_sessionStroke = 0; g_olderAsk = 0;
    g_ground.clear(); g_gz.clear(); g_gbase.clear(); g_gpaint.clear(); g_tunnelMouths.clear(); g_mouthDabs.clear(); g_tunnelHoles.clear(); g_baked = 0; g_gHeld = false; g_gKind = 0; g_flood = NAN;
    AcquireSRWLockExclusive(&g_roadLock); g_roadQ.clear(); ReleaseSRWLockExclusive(&g_roadLock); g_roadOk = false; g_chain = {};
    g_qsteps.clear(); g_qReward = 500; g_qUid = -1; g_title.clear(); g_naming = false; g_startOk = false; g_startYaw = 0; g_edge.clear(); g_edgeClosed = false; g_set = MapSettings{};
    g_searching = false; g_query.clear(); g_jumpTab = -1; EditorReset();
    g_liveOnly.clear(); g_liveFailed.clear(); g_peopleIds.clear(); g_maxQuid = 0; LiveForget(); LifeForget();
    g_plOf[0] = 0; g_pl.clear(); g_plDirty = g_grDirty = g_chDirty = false; g_plSaved = g_grSaved = 0; g_saveState = 0; g_saveWhy[0] = 0; InterlockedExchange(&g_savedGen, g_editGen);
    g_sessW = nullptr; g_sessId = 0; g_app = -1; return true;
}
static bool SameSession(void* w) { return (g_booted || g_ed.libBuilt) && w == g_sessW && WorldId(w) == g_sessId; }
// The Map Editor's lists (names, cells, the project) are the open sea map's. Any other world, Havana say, would get pieces
// that belong elsewhere. Its id, or enough of its named objects in the world.
static bool SeaWorld(void* w) {
    static void* seen; static uint64_t seenId; static bool was; if (w == seen && WorldId(w) == seenId) return was;
    seen = w; seenId = WorldId(w); const uint64_t real = RealWorld(w);
    if (real) { Log("world %llX: arrived at %llX", (unsigned long long)real, (unsigned long long)seenId); return was = real == kSeaWorld; }
    if (g_names.empty()) LoadNames(); if (g_names.empty()) return was = true;
    const uint32_t arr = Rd<uint32_t>((uintptr_t)w + 0x80), cnt = Rd<uint32_t>((uintptr_t)w + 0x84); int n = 0;
    for (uint32_t i = 0; arr && i < cnt && i < 200000; ++i) { const uint32_t rec = Rd<uint32_t>(arr + 4 * i); if (rec && Rd<int32_t>(rec + 8) < 0 && g_names.count(Rd<uint64_t>(rec + 0xC))) ++n; }
    Log("world %llX: %d of the sea map's objects seen", (unsigned long long)WorldId(w), n); was = n >= 20; if (!was) seen = nullptr; return was;   // too few: asked again, they may still be loading
}
// A world by one id however Edward came: what saved settings and play areas are kept under.
static uint64_t PlaceId(void* w) { if (OwnWorld(w)) return kOwnWorld; if (const uint64_t r = RealWorld(w)) return r; return SeaWorld(w) ? kSeaWorld : WorldId(w); }
static DWORD g_noticeAt;   // a line over the game with the editor closed; AppTick takes it away
static void Notice(const char* t) { EnterCriticalSection(&g_viewCs); strcpy_s(g_view.banner, t); LeaveCriticalSection(&g_viewCs); g_noticeAt = GetTickCount() | 1; }
static bool g_viewHeld;   // EditorFrame holds g_viewCs: a fault in between must let go of it (CamUpdate), or the picture thread waits for ever
// What a picture taken in the game belongs to: the item itself, not its place in the list (a new set moves the list on).
static int PicKey(const LibItem& l) { uint64_t h = 1469598103934665603ull ^ l.id; for (char c : l.name) h = (h ^ (uint8_t)c) * 1099511628211ull; return (int)((h ^ h >> 32) & 0x7FFFFFFF); }
static bool GroundShows(); static uint8_t* TerrObj(uint64_t id);
#include "editor_game.inl"
#include "check_game.inl"
static void EditorFrame(const Pad* p) {
    void* w = ((void*(__cdecl*)())0x54D4D0)(); if (!w) return;
    const uint64_t wid = WorldId(w); if (!wid) return;   // a loading world
    if (g_importLoad) {
        if (g_ed.ghost) { RemoveEnt(g_ed.ghost); g_ed.ghost = nullptr; }
        const int app = g_app; if (!ResetSession()) return;
        if (app >= 0) { g_runPl[app] = 0; g_runGr[app] = 1 << 30; }   // until the restart the world has none of its pieces, and other ground
        g_importLoad = g_imported = false; g_wantSave = 2; Log("share: the opened map loads, is saved and comes in with a restart");
    }
    if ((g_booted || g_ed.libBuilt) && !SameSession(w) && !ResetSession()) return;
    ApplyWeather(w);
    if (!g_ed.libBuilt) {   // once per session
        const int app = OwnWorld(w) ? 1 : 0;
        if (app == 0 && !SeaWorld(w)) { Notice("THE MAP EDITOR WORKS ON THE OPEN SEA MAP ONLY FOR NOW"); g_swallow = 0x3030; InterlockedExchange(&g_cam.on, 0); Log("editor: world %llX is not the sea map - closed", (unsigned long long)wid); return; }
        if (app == 1 && g_projGone) { Notice("THIS MAP WAS DELETED. PICK ANOTHER IN MY MAPS"); g_swallow = 0x3030; InterlockedExchange(&g_cam.on, 0); return; }
        if (app != g_app) UseApp(app);
        g_sessW = w; g_sessId = wid;
        char f[MAX_PATH]; g_set = MapSettings{}; sprintf_s(f, "%ssettings.txt", g_proj); ReadSettings(f, g_set); g_edge.clear(); g_edgeClosed = false; LoadEdge();
        if (g_set.any()) PutSettings(w, wid, g_set);
        if (g_names.empty()) LoadNames(); BuildLibrary(w); LoadLife(); LoadCatalog(); LoadChanges(); LoadSizes(); LoadBrushes(); if (g_cellIds.empty()) LoadCellIds();
    }
    // The game's HUD off while editing: the debug command "ToggleHud" (registered at 0x13D3C2B, handler sub_13A22A0)
    // pushes HUD mode 14 with sub_133FD70(this = *0x4DE3788, 14) and pops it with sub_1345150(this, 14). UNVERIFIED live.
    if (!g_ed.hudHidden) { void* hm = (void*)Rd<uint32_t>(0x4DE3788); if (hm) { ((void(__thiscall*)(void*, int))0x133FD70)(hm, 14); g_ed.hudHidden = true; Log("hud: hidden"); } }
    if (g_openFresh) { g_openFresh = false; g_flow.reset(); }
    {   // the selected object can go away (its area unloads): checked twice a second
        static int chk; if (g_sel.ent && ++chk >= 30) { chk = 0;
            if (g_sel.pi < 0 ? EntOf(w, g_sel.id) != g_sel.ent : !InWorld(w, g_sel.ent)) { if (g_sel.pi >= 0) g_sel.ent = nullptr; else { g_carry.on = g_adjSel = false; g_sel = {}; if (g_flow.mode == fAdjust) g_flow.go(fBuild); Toast(true, "That piece is out of reach now: it stays where it was"); } } }
    }
    uint16_t held = p ? p->buttons : 0;
    if (const uint16_t f = (uint16_t)InterlockedExchange(&g_fakeDown, 0)) { held |= f; Log("pad: test press %04X", f); }   // "press HEX" in watch.txt
    uint16_t b = 0, down = g_imported ? 0 : PadFrame(w, p, held, b);   // a map is being opened: nothing else until it is in
    CarryFrame(w);
    if (g_find[0]) {
        bool got = false;
        for (int T = 0; T < kTabs && !got; ++T) for (int i = 0; i < (int)g_ed.lib[T].size(); ++i) if (g_ed.lib[T][i].name.find(g_find) != std::string::npos) { TakeInHand(T, i); got = true; Log("find: %s -> tab %d item %d %s", g_find, T, i, g_ed.lib[T][i].name.c_str()); break; }
        g_find[0] = 0;
    }
    // what the tools below work with: a menu row's item for this one frame, or what is in hand
    const int tab = g_fireTab >= 0 ? g_fireTab : g_tab;
    const LibItem* li = g_fireTab >= 0 ? (g_fireItem >= 0 && g_fireItem < (int)g_ed.lib[tab].size() ? &g_ed.lib[tab][g_fireItem] : nullptr) : g_flow.camera() && !Selected() ? InHand() : nullptr;
    g_setPreview = li && li->kind == "set" ? (int)li->src[0] : -1;
    const int want = li ? PicKey(*li) : -1;
    if (g_ed.ghost && g_ed.ghostItem != want) { RemoveEnt(g_ed.ghost); g_ed.ghost = nullptr; g_ed.ghostLive = false; g_ed.stable = 0; }
    if (!g_ed.ghost && li && !li->templ && (li->kind == "prop" || li->kind == "thing") && g_ed.libBuilt) {   // a piece from another island: load its block, then show it in hand
        void* t = nullptr;
        if (li->id != g_lookFailed && TryAcquireSRWLockExclusive(&g_loadL)) {
            const int st = LiveCell(li->id, true); if (st == 2) t = ObjById(li->id); else if (st == 3) g_lookFailed = li->id;
            ReleaseSRWLockExclusive(&g_loadL);
        }
        if (t) { void* e = SafeInstantiate(t); if (e) { LibItem gl = *li; static const float I[12] = { 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0 }; bool zero = true; for (float f : gl.rows) if (f != 0) zero = false; if (zero) memcpy(gl.rows, I, sizeof I);
            if (SafePoseAdd(w, e, gl, g_ed.yaw, g_cursor.p)) { KeepAlive(e); g_ed.ghost = e; g_ed.ghostItem = want; g_ed.ghostLive = true; Log("preview: %s live from its island -> %08X", li->name.c_str(), (unsigned)(uintptr_t)e); } } else g_lookFailed = li->id; }
    }
    if (!g_ed.ghost && li && li->templ) { g_ed.ghost = Instantiate(li->templ); if (g_ed.ghost) { AddTo(w, g_ed.ghost); g_ed.ghostItem = want; } Log("preview: %s -> %08X", li->name.c_str(), (unsigned)(uintptr_t)g_ed.ghost); }
    HandYaw handYaw;   // the piece may line up with what it is put on: only for this frame, the turn in hand stays the player's
    float at[3] = { g_cursor.p[0], g_cursor.p[1], g_cursor.p[2] + g_ed.lift };
    if (kSnaps[g_snapAt]) { const float gs = (float)kSnaps[g_snapAt]; at[0] = floorf(at[0] / gs + 0.5f) * gs; at[1] = floorf(at[1] / gs + 0.5f) * gs; }
    const int sock = li && tab == kTabCaves ? (int)li->src[1] : 0;
    if (li && !sock && li->id && li->kind != "brush" && li->kind != "ground" && li->kind != "surface") {   // its middle on the cursor
        const float y = SettleHand(w, *li, at); if (y != g_ed.yaw) handYaw.set(y);
    }
    if (sock && g_chainOn && g_chain.ok) { float o[3], y; Chain nx; SocketPose(kSockets[sock - 1], g_chain, o, y, nx); memcpy(at, o, 12); g_ed.yaw = y; }
    if (g_ed.ghost && li && g_cursor.ok) {
        if (g_ed.ghostLive) { LibItem gl{}; static const float I[12] = { 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0 }; memcpy(gl.rows, I, sizeof I); Pose(g_ed.ghost, gl, g_ed.yaw, at); }
        else Pose(g_ed.ghost, *li, g_ed.yaw, at);
        ++g_ed.stable;
    } else g_ed.stable = 0;
    if (g_naming) PollKeys();
    {   // typing the map's name
        char t[64] = ""; if (g_typeCsOk) { EnterCriticalSection(&g_typeCs); strcpy_s(t, g_typed); g_typed[0] = 0; LeaveCriticalSection(&g_typeCs); }
        bool end = false;
        if (g_naming) for (char* c = t; *c; ++c) { if (*c == '\n') { end = true; break; } if (*c == '\b') { if (!g_title.empty()) g_title.pop_back(); } else if (g_title.size() < 40) g_title += *c; }
        if (g_nameEnd) end = g_naming;
        else if (!g_naming && (down & 0x1000) && li && li->kind == "name") { g_naming = true; down &= ~0x1000; Log("name: typing"); }
        if (end) { g_naming = false; while (!g_title.empty() && g_title.back() == ' ') g_title.pop_back(); KeepTitle(); Log("name: %s", g_title.c_str()); Toast(false, g_title.empty() ? "The map has no name yet" : "Map name: %s", g_title.c_str()); }
        for (auto& l : g_ed.lib[kTabWeather]) if (l.kind == "name") { const std::string nl = NameLabel(); if (l.name != nl) { EnterCriticalSection(&g_viewCs); l.name = nl; LeaveCriticalSection(&g_viewCs); } }
    }
    // Weather and clock changes are undone in turn with everything else.
    struct WUndo { MapSettings set; float hour; LONG hold; int stroke; };
    static std::vector<WUndo> wundo; static unsigned wundoSess; if (wundoSess != g_session) { wundoSess = g_session; wundo.clear(); }
    if ((down & 0x1000) && li && (li->kind == "weather" || li->kind == "time" || li->kind == "fog" || li->kind == "air")) { wundo.push_back({ g_set, *kGameHour, g_holdHour, ++g_stroke }); if (wundo.size() > 64) wundo.erase(wundo.begin()); }
    if ((down & 0x2000) && !(li && li->kind == "edge") && !(b & 0x0200) && !wundo.empty() && wundo.back().stroke > NewestStroke()) {
        const WUndo u = wundo.back(); wundo.pop_back(); down &= ~0x2000;
        const bool wx = u.set.weather != g_set.weather;
        g_set = u.set; *kGameHour = u.hour; g_holdHour = u.hold;
        g_air = g_set.air;
        if (g_set.fog > 0) g_fogMul = g_set.fog / 1000.0f; else if (g_fogMul > 0) { g_fogMul = 0; FogReset(); }
        if (wx && u.set.weather >= 0) { g_wantPreset = u.set.weather; ApplyWeather(w); }
        KeepSettings(); Log("weather undo: weather %ld hour %.2f hold %ld", g_set.weather, u.hour, u.hold);
        Toast(false, wx ? (u.set.weather >= 0 ? "Undone: weather back" : "Undone: weather back to the game's own (shows after the next load)") : "Undone: clock back");
    }
    g_edgeOn = li && li->kind == "edge";
    if (g_edgeOn) {
        if ((down & 0x2000) && !(b & 0x0200) && !g_edge.empty()) { down &= ~0x2000; if (g_edgeClosed) g_edgeClosed = false; else if (!g_edge.empty()) g_edge.pop_back(); KeepEdge(); Toast(false, g_edge.empty() ? "No play area" : "Corner taken back, %u left", (unsigned)g_edge.size()); }
        if (down & 0x1000) {
            down &= ~0x1000;
            float ep[3]; const bool on = EdgePoint(ep);
            if (!on) Toast(true, "Aim at the ground or the water for the edge");
            else if (g_edgeClosed) Toast(true, "The play area is closed. Undo opens it again, Adjust removes it");
            else if (g_edge.size() >= 3 && hypotf(ep[0] - g_edge[0][0], ep[1] - g_edge[0][1]) < (std::max)(3.0f, 0.03f * hypotf(ep[0] - g_cam.pos[0], ep[1] - g_cam.pos[1]))) { g_edgeClosed = true; KeepEdge(); Toast(false, "Play area closed, %u corners. It counts after a save and a restart", (unsigned)g_edge.size()); Log("edge: closed, %u corners", (unsigned)g_edge.size()); }
            else { if (g_edge.size() >= 64) Toast(true, "A play area has 64 corners at most: the first one again closes it"); else { g_edge.push_back({ ep[0], ep[1], ep[2] }); KeepEdge(); Toast(false, g_edge.size() < 3 ? "Corner %u" : "Corner %u. The first corner again closes the area", (unsigned)g_edge.size()); Log("edge: corner %.1f %.1f", ep[0], ep[1]); } }
        }
    }
    g_roadOn = li && li->kind == "road"; if (!g_roadOn) g_roadOk = false;
    if ((down & 0x1000) && li && li->kind == "road") {   // A: the next point of the road
        if (!GroundHit()) Toast(true, "Aim at the ground for the road");
        else if (!g_roadOk) { memcpy(g_roadP, at, 12); g_roadOk = true; Toast(false, "The road starts here"); }
        else if (hypotf(at[0] - g_roadP[0], at[1] - g_roadP[1]) < 2.0f) { g_roadOk = false; Toast(false, "Road ended"); }
        else {
            const float len = hypotf(at[0] - g_roadP[0], at[1] - g_roadP[1]); const int st = ++g_stroke; const int sf = (int)li->src[0];
            RoadLeg g{ { g_roadP[0], g_roadP[1], g_roadP[2] }, { at[0], at[1], at[2] }, sf, st, g_roadLevel };
            AcquireSRWLockExclusive(&g_roadLock); g_roadQ.push_back(g); ReleaseSRWLockExclusive(&g_roadLock);
            Log("road: %s %.1f m from %.1f %.1f %.1f to %.1f %.1f %.1f, stroke %d", li->name.c_str(), len, g_roadP[0], g_roadP[1], g_roadP[2], at[0], at[1], at[2], st);
            memcpy(g_roadP, at, 12); Edited(); Toast(false, "Road laid, %.0f m", len);
        }
    }
    if ((down & 0x1000) && li && li->kind == "set") {   // A: the whole set around the cursor, one undo step
        const int si = (int)li->src[0];
        if (!g_cursor.ok) Toast(true, "Aim at the ground to place");
        else if (si >= 0 && si < (int)g_sets.size() && g_ed.nPlaced + (int)g_sets[si].parts.size() > 4096) Toast(true, "This needs %d places, and the map has %d of 4096 left", (int)g_sets[si].parts.size(), 4096 - g_ed.nPlaced);
        else if (si >= 0 && si < (int)g_sets.size()) {
            const PieceSet& st = g_sets[si]; const int stroke = ++g_stroke; const float c = cosf(g_ed.yaw), sn = sinf(g_ed.yaw); int n = 0;
            for (auto& m : st.parts) {
                const LibItem* l = LibFor(m.label, m.id); if (!l) l = CatItem(m.id); if (!l) continue;
                const float p[3] = { at[0] + m.d[0] * c - m.d[1] * sn, at[1] + m.d[0] * sn + m.d[1] * c, at[2] + m.d[2] };
                const int before = g_ed.nPlaced; PlaceLib(w, *l, p, g_ed.yaw + m.dyaw, stroke, m.tilted ? m.rot : nullptr, !st.shelf.empty()); n += g_ed.nPlaced - before;
            }
            Log("set: %s put down, %d pieces at %.2f %.2f %.2f (%d placed)", st.name.c_str(), n, at[0], at[1], at[2], g_ed.nPlaced);
            if (st.shelf.empty()) Toast(false, "Set %s: %d pieces put down", st.name.c_str(), n); else if (n == (int)st.parts.size()) Toast(false, "%s put down", st.name.c_str()); else Toast(true, "%s: only %d of %d parts could be put down", st.name.c_str(), n, (int)st.parts.size());
        }
    }
    if ((down & 0x1000) && li && li->kind == "goal") {   // A: a step of the map's quest
        const int k = (int)li->src[0];
        if (k == 1 && !GroundHit()) Toast(true, "Aim at the ground where Edward has to go");
        else if (k <= 4 && g_qsteps.size() >= 12) Toast(true, "A quest has 12 steps at most here");
        else if (k == 6 && g_qsteps.empty()) Toast(true, "The quest has no steps yet");
        else {
            g_qundo.push_back({ g_qsteps, g_qReward, ++g_stroke, g_qUid });
            if ((k <= 4 && g_qsteps.empty()) || g_qUid < 0) { int u; do u = (int)((GetTickCount() * 2654435761u) >> 7) % 13 + 1; while (u == g_qUid); g_qUid = u; }   // a new quest: a new uid
            if (k == 1) { QStep q{ 1, { at[0], at[1], at[2] }, 6 }; g_qsteps.push_back(q); }
            else if (k == 2 || k == 3) { QStep q{ k, {}, 0 }; g_qsteps.push_back(q); }
            else if (k == 4) { QStep q{ 4, {}, 30 }; g_qsteps.push_back(q); }
            else if (k == 5) { static const int R[] = { 0, 250, 500, 1000, 2500, 5000 }; int i = 0; while (i < 6 && R[i] != g_qReward) ++i; g_qReward = R[(i + 1) % 6]; }
            else g_qsteps.clear();
            KeepQuest();
            if (k == 5) Toast(false, "Reward at the end: %d reales", g_qReward);
            else if (k == 6) Toast(false, "Quest cleared");
            else Toast(false, "Step %u: %s", (unsigned)g_qsteps.size(), kQText[k]);
            Log("quest: step kind %d, %u steps, reward %d", k, (unsigned)g_qsteps.size(), g_qReward);
        }
    }
    if ((down & 0x1000) && li && li->kind == "share") {
        std::string out; if (ShareExport(out)) Toast(false, "Saved a copy: MapCreator\\%s - send that file to a friend", out.c_str()); else Toast(true, "Could not write the map file");
    }
    if ((down & 0x1000) && li && li->kind == "load") {   // A twice within 5 s: this map is replaced (and backed up)
        static std::string armed; static DWORD armedAt; const char* why = ""; const std::string nm = li->name.substr(li->name.find(": ") + 2);
        if (g_saveState == 1) Toast(true, "Still saving - wait for it");
        else if (armed != li->look || GetTickCount() - armedAt > 5000) { armed = li->look; armedAt = GetTickCount(); Toast(true, "Press A again to open %s: this map is backed up first", nm.c_str()); }
        else { armed.clear(); if (ShareImport(li->look, why)) { g_imported = true; g_importLoad = true; Toast(false, "Opening %s: it is built first (a few minutes), then the game restarts by itself", nm.c_str()); return; } else Toast(true, "%s", why); }
    }
    if ((down & 0x1000) && li && li->kind == "start") {   // A: Edward arrives here, facing the way the item is turned
        if (!GroundHit()) Toast(true, "Aim at the ground to put Edward's arrival there");
        else {
            g_sundo.push_back({ g_startOk, { g_start[0], g_start[1], g_start[2] }, g_startYaw, ++g_stroke });
            memcpy(g_start, at, 12); g_startYaw = g_ed.yaw; g_startOk = true; KeepStart();
            Log("start: %.2f %.2f %.2f turn %.0f", g_start[0], g_start[1], g_start[2], g_startYaw * 57.2958f);
            Toast(false, "Edward arrives here (after the next save)");
        }
    }
    if ((down & 0x1000) && li && li->kind == "air") {   // A: the haze colour
        g_air = (LONG)li->src[0]; g_set.air = g_air; KeepSettings(); Log("air: %s (%06lX)", li->name.c_str(), g_air); Toast(false, "%s", li->name.c_str());
    }
    if ((down & 0x1000) && li && li->kind == "fog") {   // A: the map's fog
        const float m = li->src[0];
        if (m < 0) { g_fogMul = 0; g_set.fog = -1; FogReset(); }
        else { g_fogMul = m; g_set.fog = (LONG)(m * 1000); }
        KeepSettings(); Log("fog: %s (%.3f)", li->name.c_str(), m); Toast(false, "%s", li->name.c_str());
    }
    if ((down & 0x1000) && li && li->kind == "weather") { g_wantPreset = (LONG)li->src[0]; ApplyWeather(w); g_set.weather = (LONG)li->src[0]; KeepSettings(); Toast(false, "%s", li->name.c_str()); }
    else if ((down & 0x1000) && li && li->kind == "time") {                 // A on the Weather tab: set the clock now
        const float h = li->src[0];
        if (h >= 0) { *kGameHour = h; if (g_holdHour >= 0) g_holdHour = (LONG)(h * 100); }
        else if (h == -2) g_holdHour = (LONG)(*kGameHour * 100);
        else g_holdHour = -1;
        Log("time: %s -> hour %.2f, hold %ld", li->name.c_str(), *kGameHour, g_holdHour);
        Toast(false, h == -2 ? "The clock stays at this time" : h == -1 ? "The clock runs" : g_holdHour >= 0 ? "Time: %s (clock held)" : "Time: %s (clock runs on)", li->name.c_str());
        if (h >= 0) g_set.hour = (LONG)(h * 100); else if (h == -2) { g_set.hold = 1; g_set.hour = g_holdHour; } else g_set.hold = 0;
        KeepSettings();
    }
    const bool placeable = li && li->kind != "brush" && li->kind != "ground" && li->kind != "surface" && li->kind != "weather" && li->kind != "time" && li->kind != "name" && li->kind != "start" && li->kind != "goal" && li->kind != "set" && li->kind != "road" && li->kind != "fog" && li->kind != "air" && li->kind != "edge" && li->kind != "share" && li->kind != "load";
    if ((down & 0x1000) && placeable && !g_cursor.ok) Toast(true, "Aim at the ground to place");
    if ((down & 0x1000) && li && g_ed.nPlaced >= 4096 && (placeable || li->kind == "brush")) Toast(true, "A map holds 4096 placed pieces at most - delete some first");
    if ((down & 0x1000) && li && li->kind != "weather" && li->kind != "time" && li->kind != "name" && li->kind != "start" && li->kind != "goal" && li->kind != "set" && li->kind != "road" && li->kind != "fog" && li->kind != "air" && li->kind != "edge" && li->kind != "share" && li->kind != "load" && !li->templ && g_cursor.ok && g_ed.nPlaced < 4096 && li->kind != "brush" && li->kind != "ground" && li->kind != "surface") {   // A on People / Ships / Quests: a marker
        const float c = cosf(g_ed.yaw), sn = sinf(g_ed.yaw);
        float m[16] = { c, sn, 0, 0, -sn, c, 0, 0, 0, 0, 1, 0, at[0], at[1], at[2], 1 };
        if ((li->kind == "prop" || li->kind == "thing" || li->kind.empty()) && (g_tiltP != 0 || g_tiltR != 0)) {   // objects keep the tilt in hand
            float R[9]; const float X[3] = { 1, 0, 0 }, Y[3] = { 0, 1, 0 }, Z[3] = { 0, 0, 1 };
            m[0] = 1; m[1] = 0; m[4] = 0; m[5] = 1; RotAbout(R, Y, g_tiltR); RotRows(m, R); RotAbout(R, X, g_tiltP); RotRows(m, R); RotAbout(R, Z, g_ed.yaw); RotRows(m, R);
        }
        g_ed.placed[g_ed.nPlaced++] = { nullptr, { at[0], at[1], at[2] }, li->name, li->id, g_ed.yaw, ++g_stroke, sock };
        if (fabsf(m[2]) > 0.01f || fabsf(m[6]) > 0.01f) { PlacedRec& nr = g_ed.placed[g_ed.nPlaced - 1]; nr.tilted = true; for (int i = 0; i < 3; ++i) for (int j = 0; j < 3; ++j) nr.rot[i * 3 + j] = m[i * 4 + j]; }
        if (sock) { Chain start{ true, { 0, 0, 0 }, 0 }; const Socket& k = kSockets[sock - 1];
            // the entry, wherever the piece went: from it, the exit
            const float cs = cosf(g_ed.yaw), sn = sinf(g_ed.yaw);
            start.p[0] = at[0] + k.in[0] * cs - k.in[1] * sn; start.p[1] = at[1] + k.in[0] * sn + k.in[1] * cs; start.p[2] = at[2] + k.in[2]; start.yaw = g_ed.yaw + k.hin * 0.0174533f;
            float o[3], y; SocketPose(k, start, o, y, g_chain); Log("cave: %s, next starts at %.2f %.2f %.2f heading %.0f", li->name.c_str(), g_chain.p[0], g_chain.p[1], g_chain.p[2], g_chain.yaw * 57.2958f); }
        // quest items: |q:<uid>:<look> - the uid stays with the item for good (a save remembers found items by it)
        std::string ln = PlacedText(li->name, li->id, at, g_ed.yaw, m) + li->datafile;
        if (li->kind == "quest") ln += "||q:" + std::to_string(g_maxQuid < 0x1FFF ? ++g_maxQuid : 1 + (unsigned)((GetTickCount() * 2654435761u) ^ (g_ed.nPlaced * 40503u)) % 0x1FFF) + ":" + li->look;
        else ln += "|" + li->ship + "|f:" + li->from + "|l:" + std::to_string(g_ed.detail);
        AppendPlaced(ln + "\n");
        Log("place: %s (marker) at %.2f %.2f %.2f (%d placed)", li->name.c_str(), at[0], at[1], at[2], g_ed.nPlaced);
        if (li->kind == "ship" && g_app == 1 && !ShipWater(at)) { Toast(true, "Too close to land: ships need deep water. Move it further out"); Log("place: no water for a ship there"); }
        if ((li->kind == "guard" || li->kind == "people") && !OnNav(at)) { Toast(true, "Nobody walks here (no walking ground), so he will not come"); Log("place: off the walking ground"); }
        else if (li->kind == "people") {   // the game leaves some standing stiff, arms out, when many groups are close (20 groups: most; 6: 1 of 9 - test copy 2026-12-19)
            int n = 0; for (const LibItem& x : g_ed.lib[kTabPeople]) if (x.kind == "people") g_peopleIds.insert(x.id);   // n counts the one just placed too
            for (int i = 0; i < g_ed.nPlaced; ++i) { const PlacedRec& r = g_ed.placed[i]; const float dx = r.p[0] - at[0], dy = r.p[1] - at[1];
                if (!r.ent && g_peopleIds.count(r.id) && dx * dx + dy * dy < 30.0f * 30.0f) ++n; }
            if (n >= 8) { Toast(true, "%d groups of people within 30 m: with this many, the game leaves some standing stiff", n); Log("place: %d people groups within 30 m", n); }
        }
    }
    if ((down & 0x1000) && li && li->templ && g_cursor.ok && g_ed.nPlaced < 4096) {    // A: place a copy here
        void* e = InstantiateSolid(li->templ);
        if (e) { Pose(e, *li, g_ed.yaw, at); AddTo(w, e); g_ed.placed[g_ed.nPlaced++] = { e, { at[0], at[1], at[2] }, li->name, li->id, g_ed.yaw, ++g_stroke }; }
        else Toast(true, "Could not make a copy of %s", li->name.c_str());
        Log("place: %s %08X at %.2f %.2f %.2f yaw %.0f (%d placed)", li->name.c_str(), (unsigned)(uintptr_t)e, at[0], at[1], at[2], g_ed.yaw * 57.2958f, g_ed.nPlaced);
        // placed.txt: name|source id|x y z yaw|16 matrix floats (row vectors, translation last) - tools/packplaced.py turns
        // these into build-mod "adds" (a copy of the source object with this matrix) for a data-only map mod.
        if (e) AppendPlaced(PlacedText(li->name, li->id, at, g_ed.yaw, (const float*)((uintptr_t)e + 0x10)) + li->datafile + "||l:" + std::to_string(g_ed.detail) + "\n");
    }
    // ground brushes: the work is done on the render-camera thread (GroundTick), where rays are cast
    // A stroke starts on a press of A and lasts while A is held (b keeps A only then).
    const bool freeA = (down & 0x1000) != 0;
    static bool gStroke, pStroke; if (!(b & 0x1000)) gStroke = pStroke = false;
    g_gKind = li && li->kind == "ground" ? 1 : li && li->kind == "surface" ? (li->src[1] > 0 ? 3 : 2) : 0; g_gIndex = li ? (int)li->src[0] : 0;
    if (g_gKind == 3) { if (g_groundAlt) { g_gKind = 1; g_gIndex = g_groundAlt == 1 ? 2 : 4; } else if (kGroundDo[g_groundDo].kind != 3) { g_gKind = kGroundDo[g_groundDo].kind; if (g_gKind == 1) g_gIndex = kGroundDo[g_groundDo].op; } }   // one ground tool: X digs, Y smooths, A does what Adjust says
    if (g_gKind && freeA) { gStroke = true; InterlockedExchange(&g_gPressed, 1); }
    g_gHeld = gStroke && g_gKind;
    if (li && li->kind == "brush" && freeA && g_cursor.ok) { pStroke = true; ++g_stroke; Log("paint: %s stroke %d", li->name.c_str(), g_stroke); }
    if (li && li->kind == "brush" && pStroke && g_cursor.ok) {    // hold A: paint
        const int before = g_ed.nPlaced; PaintTick(g_brushes[(size_t)li->src[0]], g_ed.yaw, g_ed.detail); (void)before;
    }
    // Save, asked for in the menu (or by "save" in watch.txt)
    if (g_wantSave && !g_imported && g_saveState == 1) { g_wantSave = 0; Toast(true, "Still saving the last time"); }
    if (g_wantSave && !g_imported) {
        g_reloadAfter = g_wantSave == 2; g_wantSave = 0; if (g_reloadAfter) Log("reload: after this save");
        // Tunnels carve the ground: every 2 m square under a tunnel piece's shape (its triangles seen from above)
        // becomes a hole, so the ground does not fill the tunnel (a hill raised over it stops at the rock).
        g_tunnelHoles.clear();
        for (int i = 0; i < g_ed.nPlaced; ++i) {
            const PlacedRec& r = g_ed.placed[i]; if (!r.sock) continue;
            const std::vector<float>* sl = Silhouette(r.id); if (!sl) continue;
            const float c = cosf(r.yaw), sn = sinf(r.yaw);
            for (size_t t = 0; t + 9 <= sl->size(); t += 9) {
                float q[3][2]; float zl = 1e9f, zh = -1e9f;
                for (int k = 0; k < 3; ++k) { const float ox = (*sl)[t + k * 3], oy = (*sl)[t + k * 3 + 1], oz = (*sl)[t + k * 3 + 2]; q[k][0] = r.p[0] + ox * c - oy * sn; q[k][1] = r.p[1] + ox * sn + oy * c; zl = (std::min)(zl, r.p[2] + oz); zh = (std::max)(zh, r.p[2] + oz); }
                const float x0 = (std::min)({ q[0][0], q[1][0], q[2][0] }), x1 = (std::max)({ q[0][0], q[1][0], q[2][0] });
                const float y0 = (std::min)({ q[0][1], q[1][1], q[2][1] }), y1 = (std::max)({ q[0][1], q[1][1], q[2][1] });
                for (int gx = (int)floorf(x0 / 2); gx <= (int)floorf(x1 / 2); ++gx) for (int gy = (int)floorf(y0 / 2); gy <= (int)floorf(y1 / 2); ++gy) {
                    const float px = gx * 2.0f + 1, py = gy * 2.0f + 1;   // the square's middle inside the triangle?
                    auto side = [&](int a, int b) { return (q[b][0] - q[a][0]) * (py - q[a][1]) - (q[b][1] - q[a][1]) * (px - q[a][0]); };
                    const float d0 = side(0, 1), d1 = side(1, 2), d2 = side(2, 0);
                    if ((d0 >= 0 && d1 >= 0 && d2 >= 0) || (d0 <= 0 && d1 <= 0 && d2 <= 0)) {
                        auto in = g_tunnelHoles.emplace(std::make_pair(gx, gy), std::make_pair(zl, zh));
                        if (!in.second) { in.first->second.first = (std::min)(in.first->second.first, zl); in.first->second.second = (std::max)(in.first->second.second, zh); }
                    }
                }
            }
        }
        // Open ends: a socket with no other piece's socket within 1.5 m. The ground in front of it (10 m out, 8 m wide)
        // is cut to the tunnel floor, so the way in stays open.
        g_tunnelMouths.clear(); g_mouthDabs.clear();
        struct End { float p[3], dx, dy; }; std::vector<End> ends;
        for (int i = 0; i < g_ed.nPlaced; ++i) {
            const PlacedRec& r = g_ed.placed[i]; if (!r.sock) continue;
            const Socket& kk = kSockets[r.sock - 1]; const float cs = cosf(r.yaw), sn = sinf(r.yaw);
            const float hi = r.yaw + kk.hin * 0.0174533f, ho = r.yaw + kk.hout * 0.0174533f;
            ends.push_back({ { r.p[0] + kk.in[0] * cs - kk.in[1] * sn, r.p[1] + kk.in[0] * sn + kk.in[1] * cs, r.p[2] + kk.in[2] }, sinf(hi), -cosf(hi) });     // out of the piece
            ends.push_back({ { r.p[0] + kk.out[0] * cs - kk.out[1] * sn, r.p[1] + kk.out[0] * sn + kk.out[1] * cs, r.p[2] + kk.out[2] }, -sinf(ho), cosf(ho) });
        }
        for (size_t a = 0; a < ends.size(); ++a) {
            bool joined = false;
            for (size_t b = 0; b < ends.size() && !joined; ++b) if (b != a && (a ^ 1) != b) joined = hypotf(ends[a].p[0] - ends[b].p[0], ends[a].p[1] - ends[b].p[1]) < 1.5f && fabsf(ends[a].p[2] - ends[b].p[2]) < 1.5f;
            if (joined) continue;
            const End& e = ends[a]; g_mouthDabs.push_back({ e.p[0] + e.dx * 3, e.p[1] + e.dy * 3 });
            for (float u = -1; u <= 10; u += 1) for (float v = -4; v <= 4; v += 1) {
                const int gx = (int)floorf((e.p[0] + e.dx * u - e.dy * v) / 2), gy = (int)floorf((e.p[1] + e.dy * u + e.dx * v) / 2);
                if (!g_tunnelHoles.count({ gx, gy })) g_tunnelMouths[{ gx, gy }] = e.p[2];
            }
        }
        StartOnGround();
        g_snap.ground = g_ground; g_snap.changes = g_changes; g_snap.title = g_title; g_snap.startOk = g_startOk; memcpy(g_snap.start, g_start, 12); g_snap.startYaw = g_startYaw; g_snap.quest = g_qsteps; g_snap.reward = g_qReward; g_snap.uid = g_qUid < 0 ? 0 : g_qUid; g_snap.holes = g_tunnelHoles; g_snap.mouths = g_tunnelMouths;
        g_snap.dabs = g_mouthDabs; g_saveGen = g_editGen; g_saveWhy[0] = 0;
        FlushFiles(true); g_snap.lines = PlacedLines(); g_snap.edge.clear(); if (g_edgeClosed) g_snap.edge = g_edge; g_snap.set = g_set; g_snap.world = PlaceId(w);
        g_snap.guards.clear(); for (auto& l : g_ed.lib[kTabPeople]) if (l.kind == "guard") g_snap.guards.insert(l.id); g_snap.liveOnly.clear(); g_snap.liveOnly.insert(g_liveOnly.begin(), g_liveOnly.end());
        g_goneSaving = false; g_plSaving = g_ed.nPlaced; g_grSaving = OwnMap() ? (LONG)g_ground.size() : -1;
        g_saveState = 1; if (HANDLE th = CreateThread(nullptr, 0, SaveThread, nullptr, 0, nullptr)) CloseHandle(th); else { g_saveState = 3; strcpy_s(g_saveWhy, "the game could not start the save"); }
    }
    if (down & 0x0010) {                                                // START: leave the editor where you are
        g_swallow = 0x0010; InterlockedExchange(&g_cam.on, 0); Log("editor: closed (menu)"); return;
    }
    if (down & 0x0020) {                                                // BACK: play-test - Edward goes to the cursor (if it is on the ground), editor off
        // Entity::SetGlobalMatrixInternal sub_528200 thiscall(ent, matrix*, 1), as the AC4-SDK pilot teleport (live PASS
        // 2026-11-15, there on the player frame; here on the frame function's thread - UNVERIFIED until this run).
        void* pl = GroundHit() ? ((void*(__thiscall*)(void*))0x70E810)(w) : nullptr;
        // At the ship's wheel (Human m_Data.m_Vehicle +0x1A0 / m_DrivableShipWheel +0x1A4, AC4-SDK scimitar Human.h offsets
        // measured with offsetof): moving him then leaves the game in ship controls on land (krys 2026-12-18: "B becomes
        // brace"). He stays at the wheel; the editor just closes.
        if (pl && AtTheWheel(pl)) { Toast(true, "Edward is at the ship's wheel - let go of it first, then try the map from the editor"); Log("play-test: at the wheel, not moved"); pl = nullptr; }
        if (pl) {
            alignas(16) float m[16]; memcpy(m, (void*)((uintptr_t)pl + 0x10), 64);
            m[12] = g_cursor.p[0]; m[13] = g_cursor.p[1]; m[14] = g_cursor.p[2] + 0.05f;
            ((int(__thiscall*)(void*, float*, int))0x528200)(pl, m, 1);
            Log("play-test: Edward to %.2f %.2f %.2f", m[12], m[13], m[14]);
        }
        g_swallow = 0x0020; InterlockedExchange(&g_cam.on, 0);
        return;
    }
    // Redo: what the last undos took, newest last. A new placement or stroke clears it.
    struct Redo { std::vector<GLine> ground; std::vector<PlacedRec> recs; std::vector<std::string> lines; };
    static std::vector<Redo> redo; static unsigned redoSess; if (redoSess != g_session) { redoSess = g_session; redo.clear(); }
    if ((down & 0x1000) && li && li->kind != "weather" && li->kind != "time" && li->kind != "name") redo.clear();
    if ((down & 0x2000) && (b & 0x0200)) {                              // redo
        down &= ~0x2000;
        if (redo.empty()) Toast(true, "Nothing to redo");
        else {
            Redo r = redo.back(); redo.pop_back(); const int st = ++g_stroke;
            if (!r.ground.empty()) { for (GLine k : r.ground) { k.stroke = st; g_ground.push_back(k); } SaveGround(); InterlockedExchange(&g_gReplay, 1); Toast(false, "Redone: a ground stroke"); }
            else {
                for (size_t i = 0; i < r.recs.size() && i < r.lines.size() && g_ed.nPlaced < 4096; ++i) {   // one line per piece, in step
                    PlacedRec rec = r.recs[i]; rec.ent = LiveAgain(w, rec, r.lines[i]); rec.baked = false; rec.stroke = st; g_ed.placed[g_ed.nPlaced++] = rec; AppendPlaced(r.lines[i]); }
                Toast(false, "Redone: %s%s", r.recs.empty() ? "" : r.recs[0].label.c_str(), r.recs.size() > 1 ? " and more" : "");
            }
        }
    }
    if (down & 0x2000) { const Sel walkSel = g_sel;                     // undo the newest thing (a ground stroke, a placement or brush stroke, a change)
        const int sg = g_ground.empty() ? -1 : g_ground.back().stroke, sp = g_ed.nPlaced ? g_ed.placed[g_ed.nPlaced - 1].stroke : -1, sc = g_cundo.empty() ? -1 : g_cundo.back().stroke;
        const int sq = g_pundo.empty() ? -1 : g_pundo.back().stroke, ss0 = g_sundo.empty() ? -1 : g_sundo.back().stroke, sk = g_qundo.empty() ? -1 : g_qundo.back().stroke;
        const int ss = ss0 > sk ? ss0 : sk;
        if (sg < 0 && sp < 0 && sc < 0 && sq < 0 && ss < 0) Toast(true, "Nothing to undo");
        else if (sk > sg && sk > sp && sk > sc && sk > sq && sk > ss0) {
            const QUndo u = g_qundo.back(); g_qundo.pop_back(); g_qsteps = u.steps; g_qReward = u.reward; g_qUid = u.uid; KeepQuest();
            Log("undo: quest back to %u steps, reward %d", (unsigned)g_qsteps.size(), g_qReward); Toast(false, "Undone: quest change (%u steps)", (unsigned)g_qsteps.size());
        }
        else if (ss > sg && ss > sp && ss > sc && ss > sq) {
            const SUndo u = g_sundo.back(); g_sundo.pop_back(); g_startOk = u.ok; memcpy(g_start, u.p, 12); g_startYaw = u.yaw; KeepStart();
            Log("undo: start back to %.2f %.2f %.2f", g_start[0], g_start[1], g_start[2]); Toast(false, "Undone: Edward's arrival point moved back");
        }
        else if (sq > sg && sq > sp && sq > sc) UndoPlacedEdit(w);
        else if ((sg > sp ? (sg > sc ? sg : sc) : (sp > sc ? sp : sc)) <= g_sessionStroke) Toast(true, "Nothing more to undo: the rest is from before - aim at a piece and press X to delete it");   // krys 2026-12-22: B pressed on took 130 saved pieces away
        else if (sg >= sp && sg >= sc) {
            const int st = g_ground.back().stroke; Redo r;
            while (!g_ground.empty() && g_ground.back().stroke == st) { r.ground.insert(r.ground.begin(), g_ground.back()); g_ground.pop_back(); }
            redo.push_back(r); TouchesGone((int)g_ground.size());
            SaveGround(); InterlockedExchange(&g_gReplay, 1); Log("undo: ground stroke %d, %u touches left", st, (unsigned)g_ground.size()); Toast(false, "Undone: a ground stroke");
        } else if (sc >= sp) {
            UndoWorldEdit(w);
        } else {
            const int st = g_ed.placed[g_ed.nPlaced - 1].stroke; int k = 0; std::string what = g_ed.placed[g_ed.nPlaced - 1].label;
            Redo rd;
            while (g_ed.nPlaced && g_ed.placed[g_ed.nPlaced - 1].stroke == st) { PlacedRec& r = g_ed.placed[--g_ed.nPlaced]; rd.recs.insert(rd.recs.begin(), r); if (r.ent) RemoveEnt(r.ent); r = PlacedRec{}; ++k; }
            g_chain.ok = false;
            for (int i = g_ed.nPlaced - 1; i >= 0; --i) if (g_ed.placed[i].sock) {   // the chain goes back to the last tunnel piece
                const PlacedRec& r = g_ed.placed[i]; const Socket& kk = kSockets[r.sock - 1]; const float cs = cosf(r.yaw), sn = sinf(r.yaw);
                Chain st{ true, { r.p[0] + kk.in[0] * cs - kk.in[1] * sn, r.p[1] + kk.in[0] * sn + kk.in[1] * cs, r.p[2] + kk.in[2] }, r.yaw + kk.hin * 0.0174533f };
                float o[3], y; SocketPose(kk, st, o, y, g_chain); break;
            }
            TrimPlaced(k); PiecesGone(g_ed.nPlaced, k); rd.lines = g_trimmed; redo.push_back(rd); Log("undo: %d removed, %d placed", k, g_ed.nPlaced);
            if (k > 1) Toast(false, "Undone: %d pieces of %s", k, what.c_str()); else Toast(false, "Undone: %s", what.empty() ? "the last piece" : what.c_str());
        }
        if (g_walk && !Selected() && walkSel.pi < g_ed.nPlaced && Walker(g_ed.placed[walkSel.pi])) g_sel = walkSel;   // his walk goes on
    }
    EnterCriticalSection(&g_viewCs); g_viewHeld = true;
    FillPanel(li, g_ed.ghost != nullptr);
    g_view.previewKey = g_ed.ghost ? want : -1; g_view.stable = g_ed.stable;
    // Markers: every People / Ships / Quests placement projected with the editor camera (fwd = local fwd axis, up = +Z
    // local, vertical field of view from the render camera's fov argument).
    g_view.nMarks = 0;
    {
        float lf[3] = { 0, 0, 0 }, lr[3] = { 0, 0, 0 }, lu[3] = { 0, 0, 1 }, F[3], R[3], U[3];
        lf[g_cam.fwdAxis] = g_cam.fwdSign; lr[g_cam.fwdAxis == 0 ? 1 : 0] = 1;
        QRot(g_camQ, lf, F); QRot(g_camQ, lr, R); QRot(g_camQ, lu, U);
        // the mini map (Map Creator only): land as sand discs, surfaces in their colour, pieces as gold dots
        g_view.nMini = 0; g_view.nEdge = 0;
        if (g_app == 1) {
            auto dot = [&](float x, float y, float r, unsigned c) { if (g_view.nMini < 1024) g_view.mini[g_view.nMini++] = { x, y, r, c }; };
            for (auto& k : g_ground) {
                if (!k.paint) { if (k.op == "land" || k.op == "raise" || k.op == "hills" || k.op == "crags") dot(k.x, k.y, k.r, IM_COL32_(200, 176, 122)); }
                else { unsigned c = IM_COL32_(120, 190, 90); for (auto& sf : kSurfaces) if (k.op == sf.kind) c = sf.rgb; dot(k.x, k.y, k.r * 0.8f, c); }
            }
            for (int i = 0; i < g_ed.nPlaced; ++i) dot(g_ed.placed[i].p[0], g_ed.placed[i].p[1], -1, IM_COL32_(227, 194, 122));
            for (auto& c : g_edge) if (g_view.nEdge < 64) { g_view.edge[g_view.nEdge][0] = c[0]; g_view.edge[g_view.nEdge][1] = c[1]; ++g_view.nEdge; }
            g_view.edgeClosed = g_edgeClosed; g_view.camXY[0] = g_cam.pos[0]; g_view.camXY[1] = g_cam.pos[1];
            const float hl = hypotf(F[0], F[1]); g_view.camDir[0] = hl > 1e-4f ? F[0] / hl : 0; g_view.camDir[1] = hl > 1e-4f ? F[1] / hl : 1;
        }
        const float t = tanf(g_camFov * 0.5f), t_ = t;
        g_view.pv = false;
        auto sz = li && !li->templ && !g_ed.ghostLive ? g_sizes.find(li->id) : g_sizes.end();
        if (sz != g_sizes.end() && g_cursor.ok) {
            const float c[3] = { at[0], at[1], at[2] + (sz->second.zmin + sz->second.zmax) * 0.5f };
            const float d[3] = { c[0] - g_cam.pos[0], c[1] - g_cam.pos[1], c[2] - g_cam.pos[2] };
            const float z = d[0] * F[0] + d[1] * F[1] + d[2] * F[2];
            if (z > 0.5f) {
                g_view.pv = true; g_view.pvId = li->id; g_view.pvSize = 2 * sz->second.r / (z * t);
                g_view.pvX = (d[0] * R[0] + d[1] * R[1] + d[2] * R[2]) / (z * t); g_view.pvY = (d[0] * U[0] + d[1] * U[1] + d[2] * U[2]) / (z * t);
            }
        }
        // Gray silhouette of an item that is not loaded here: its triangles turned and raised like the placement will be,
        // projected, shaded by how they face a light from above, drawn far to near.
        g_view.nSil = 0;
        struct T { float d; float xy[3][2]; unsigned col; };
        static std::vector<T> tris; tris.clear();
        // what is drawn: the preview (gray, see-through) and every placed piece that has no live object (tinted, solid)
        struct Job { const std::vector<float>* sil; float at[3]; float rows[9]; unsigned rgb, alpha; size_t cap; };
        auto yawRows = [](float y, float* o) { const float c = cosf(y), s = sinf(y); const float q[9] = { c, s, 0, -s, c, 0, 0, 0, 1 }; memcpy(o, q, sizeof q); };
        std::vector<Job> jobs;
        g_view.pvSil = false;
        if (li && !li->templ && !g_ed.ghostLive && li->kind != "brush" && g_cursor.ok) if (auto* s0 = Silhouette(li->id)) {
            Job jb{ s0, { at[0], at[1], at[2] }, {}, IM_COL32_(150, 150, 150), 165, 1500 }; yawRows(g_ed.yaw, jb.rows);
            if ((li->kind == "prop" || li->kind == "thing" || li->kind.empty()) && (g_tiltP != 0 || g_tiltR != 0)) {
                float m[12] = { 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0 }, R9[9]; const float X[3] = { 1, 0, 0 }, Y[3] = { 0, 1, 0 }, Z[3] = { 0, 0, 1 };
                RotAbout(R9, Y, g_tiltR); RotRows(m, R9); RotAbout(R9, X, g_tiltP); RotRows(m, R9); RotAbout(R9, Z, g_ed.yaw); RotRows(m, R9);
                for (int i = 0; i < 3; ++i) for (int j = 0; j < 3; ++j) jb.rows[i * 3 + j] = m[i * 4 + j];
            }
            jobs.push_back(jb); g_view.pvSil = true; }
        g_view.hoverOk = false; const Sel lit = g_hover.ent || g_hover.pi >= 0 ? g_hover : g_adjSel ? g_sel : Sel{};
        if (lit.ent || (lit.pi >= 0 && lit.pi < g_ed.nPlaced)) {   // what A, X, Y or RS would act on: its silhouette in gold, where it stands
            uint64_t sid = 0; float rows[9] = { 1, 0, 0, 0, 1, 0, 0, 0, 1 }, pos[3] = {};
            if (lit.pi >= 0) { const PlacedRec& r = g_ed.placed[lit.pi]; sid = r.id; memcpy(pos, r.p, 12); if (r.tilted) memcpy(rows, r.rot, 36); else yawRows(r.yaw, rows); }
            if (lit.ent) { const float* m = (const float*)((uintptr_t)lit.ent + 0x10); for (int i = 0; i < 3; ++i) for (int j = 0; j < 3; ++j) rows[i * 3 + j] = m[i * 4 + j]; memcpy(pos, m + 12, 12);
                if (!sid) { std::string lb; auto nm = g_names.find(lit.id); sid = nm != g_names.end() ? CatalogIdFor(nm->second.name, lb) : 0; if (!sid) sid = lit.id; } }
            auto hr = g_sizes.find(sid); if (auto* sh = sid ? Silhouette(sid) : nullptr) { Job jb{ sh, { pos[0], pos[1], pos[2] }, {}, IM_COL32_(240, 196, 92), hr != g_sizes.end() && hr->second.r > 15 ? 45u : 120u, 3000 }; memcpy(jb.rows, rows, 36); jobs.push_back(jb); }
            const float d[3] = { pos[0] - g_cam.pos[0], pos[1] - g_cam.pos[1], pos[2] - g_cam.pos[2] }, z = d[0] * F[0] + d[1] * F[1] + d[2] * F[2];
            if (z > 0.5f && !g_hoverName.empty()) { g_view.hoverOk = true; g_view.hoverX = (d[0] * R[0] + d[1] * R[1] + d[2] * R[2]) / (z * t); g_view.hoverY = (d[0] * U[0] + d[1] * U[1] + d[2] * U[2]) / (z * t); }
        }
        for (int i = 0; i < g_ed.nPlaced; ++i) {
            const PlacedRec& r = g_ed.placed[i]; if (r.ent || !r.id || r.baked) continue;
            const float dd = hypotf(r.p[0] - g_cam.pos[0], r.p[1] - g_cam.pos[1]); if (dd > 400) continue;
            auto* s1 = Silhouette(r.id); if (!s1) continue;
            auto cit = g_colors.find(r.id);
            // Placed pieces are see-through, so the world under them stays readable, and fainter when ground known
            // to the editor stands between them and the camera (the overlay has no depth: without this a piece
            // behind a hill was drawn over the hill). Very big pieces (sea floor plates, r > 15 m) are fainter still.
            auto szr = g_sizes.find(r.id); const float rad = szr != g_sizes.end() ? szr->second.r : 3.0f;
            const float top[3] = { r.p[0], r.p[1], r.p[2] + (szr != g_sizes.end() ? szr->second.zmax : 1.0f) };
            bool hidden = false;
            for (int q = 1; q < 10 && !hidden; ++q) {
                const float f = q / 10.0f, px = g_cam.pos[0] + (top[0] - g_cam.pos[0]) * f, py = g_cam.pos[1] + (top[1] - g_cam.pos[1]) * f, pz = g_cam.pos[2] + (top[2] - g_cam.pos[2]) * f;
                if (hypotf(px - r.p[0], py - r.p[1]) < rad) break;
                const float gz = SeenZ((int)floorf(px / 2 + 0.5f), (int)floorf(py / 2 + 0.5f)); if (!isnan(gz) && gz > pz + 0.5f) hidden = true;
            }
            const unsigned al = hidden ? 45 : rad > 15 ? 110 : 175;
            Job jb{ s1, { r.p[0], r.p[1], r.p[2] }, {}, cit != g_colors.end() ? cit->second : IM_COL32_(150, 150, 150), al, (size_t)(dd < 30 ? 600 : dd < 80 ? 250 : 80) };
            if (r.tilted) memcpy(jb.rows, r.rot, sizeof jb.rows); else yawRows(r.yaw, jb.rows);
            jobs.push_back(jb);
        }
        for (const Job& jb : jobs) {
            const std::vector<float>* sil = jb.sil; const float* at = jb.at;
            const float* M = jb.rows;
            const size_t n = sil->size() / 9;
            for (size_t i = 0; i < n && i < jb.cap && tris.size() < kSilTris; ++i) {
                const float* v = &(*sil)[i * 9]; T t; float wp[3][3]; bool ok = true; float dsum = 0;
                for (int k = 0; k < 3 && ok; ++k) {
                    const float ox = v[k * 3], oy = v[k * 3 + 1], oz = v[k * 3 + 2];
                    for (int j = 0; j < 3; ++j) wp[k][j] = at[j] + ox * M[j] + oy * M[3 + j] + oz * M[6 + j];
                    const float d[3] = { wp[k][0] - g_cam.pos[0], wp[k][1] - g_cam.pos[1], wp[k][2] - g_cam.pos[2] };
                    const float z = d[0] * F[0] + d[1] * F[1] + d[2] * F[2]; if (z < 0.5f) { ok = false; break; }
                    t.xy[k][0] = (d[0] * R[0] + d[1] * R[1] + d[2] * R[2]) / (z * t_); t.xy[k][1] = (d[0] * U[0] + d[1] * U[1] + d[2] * U[2]) / (z * t_); dsum += z;
                }
                if (!ok) continue;
                const float e1[3] = { wp[1][0] - wp[0][0], wp[1][1] - wp[0][1], wp[1][2] - wp[0][2] }, e2[3] = { wp[2][0] - wp[0][0], wp[2][1] - wp[0][1], wp[2][2] - wp[0][2] };
                float nx = e1[1] * e2[2] - e1[2] * e2[1], ny = e1[2] * e2[0] - e1[0] * e2[2], nz = e1[0] * e2[1] - e1[1] * e2[0];
                const float len = sqrtf(nx * nx + ny * ny + nz * nz); if (len < 1e-6f) continue;
                const float lit = 0.45f + 0.75f * fabsf(nx * -0.35f + ny * 0.45f + nz * 0.82f) / len;
                auto ch = [&](int sh) { const int v = (int)(((jb.rgb >> sh) & 255) * lit); return (unsigned)(v > 255 ? 255 : v); };
                t.col = ch(0) | ch(8) << 8 | ch(16) << 16 | jb.alpha << 24; t.d = dsum; tris.push_back(t);
            }
        }
        std::sort(tris.begin(), tris.end(), [](const T& a, const T& b) { return a.d > b.d; });
        for (const T& t : tris) { memcpy(g_view.silXY[g_view.nSil * 3], t.xy, sizeof t.xy); g_view.silCol[g_view.nSil] = t.col; ++g_view.nSil; }
        // brush circle on the ground round the cursor
        g_view.nRing = 0; g_view.brushR = g_brushR;
        const bool gb = li && (li->kind == "ground" || li->kind == "surface");
        if (li && ((li->kind == "brush" && g_cursor.ok) || (gb && g_ringOk))) {
            const float* rc = gb ? g_ringC : g_cursor.p;
            float hz[kRing]; for (int k = 0; k < kRing; ++k) { const float a = 6.2832f * k / (kRing - 1), h = gb ? SmoothZ(rc[0] + g_brushR * cosf(a), rc[1] + g_brushR * sinf(a)) : rc[2]; hz[k] = isnan(h) ? (k ? hz[k - 1] : rc[2]) : !gb ? h : (std::max)(h, 0.0f); }   // over the sea it lies on the water
            for (int pass = 0; pass < 3 && gb; ++pass) { float o[kRing]; memcpy(o, hz, sizeof o); for (int k = 0; k < kRing - 1; ++k) hz[k] = (o[(k + kRing - 2) % (kRing - 1)] + 2 * o[k] + o[(k + 1) % (kRing - 1)]) / 4; hz[kRing - 1] = hz[0]; }   // no spikes on a steep side
            for (int k = 0; k < kRing; ++k) {
                const float a = 6.2832f * k / (kRing - 1);
                const float wx = rc[0] + g_brushR * cosf(a), wy = rc[1] + g_brushR * sinf(a);
                const float wp[3] = { wx, wy, hz[k] + 0.2f };
                const float d[3] = { wp[0] - g_cam.pos[0], wp[1] - g_cam.pos[1], wp[2] - g_cam.pos[2] };
                const float z = d[0] * F[0] + d[1] * F[1] + d[2] * F[2]; if (z < 0.5f) { g_view.nRing = 0; break; }
                g_view.ring[g_view.nRing][0] = (d[0] * R[0] + d[1] * R[1] + d[2] * R[2]) / (z * t_); g_view.ring[g_view.nRing][1] = (d[0] * U[0] + d[1] * U[1] + d[2] * U[2]) / (z * t_); ++g_view.nRing;
            }
        }
        // the reshaped ground near the camera: a line along each 2 m side between two changed points
        g_view.nLines = 0;
        if ((!g_gz.empty() || !g_gpaint.empty()) && !GroundShows()) {   // only where the ground itself cannot be shown
            auto proj = [&](float x, float y, float zz, float out[2]) {
                const float d[3] = { x - g_cam.pos[0], y - g_cam.pos[1], zz + 0.08f - g_cam.pos[2] };
                const float z = d[0] * F[0] + d[1] * F[1] + d[2] * F[2]; if (z < 0.5f) return false;
                out[0] = (d[0] * R[0] + d[1] * R[1] + d[2] * R[2]) / (z * t_); out[1] = (d[0] * U[0] + d[1] * U[1] + d[2] * U[2]) / (z * t_); return true;
            };
            const int cx = (int)(g_cam.pos[0] / 2), cy = (int)(g_cam.pos[1] / 2), reach = 90;
            for (auto it = g_gz.lower_bound({ cx - reach, INT_MIN }); it != g_gz.end() && it->first.first <= cx + reach && g_view.nLines < kLines - 2; ++it) {
                const int x = it->first.first, y = it->first.second; if (y < cy - reach || y > cy + reach) continue;
                const float z = it->second; auto bt = g_gbase.find({ x, y }); const float lift = bt != g_gbase.end() ? z - bt->second : NAN;
                const unsigned col = isnan(lift) || lift > 0.3f ? (IM_COL32_(255, 232, 170) | 210u << 24) : lift < -0.3f ? (IM_COL32_(150, 200, 255) | 210u << 24) : (IM_COL32_(235, 235, 225) | 150u << 24);
                float a[2]; if (!proj(x * 2.0f, y * 2.0f, z, a)) continue;
                const int nb[2][2] = { { 1, 0 }, { 0, 1 } };
                for (auto& q : nb) {
                    auto jt = g_gz.find({ x + q[0], y + q[1] }); if (jt == g_gz.end()) continue;
                    float c[2]; if (!proj((x + q[0]) * 2.0f, (y + q[1]) * 2.0f, jt->second, c)) continue;
                    auto pt = g_gpaint.find({ x, y });
                    memcpy(g_view.lines[g_view.nLines][0], a, 8); memcpy(g_view.lines[g_view.nLines][1], c, 8); g_view.lineCol[g_view.nLines++] = pt != g_gpaint.end() ? (kSurfaces[pt->second].rgb | 230u << 24) : col;
                }
            }
            // surfaces on ground that keeps its shape: lines in the surface's colour
            for (auto it = g_gpaint.lower_bound({ cx - reach, INT_MIN }); it != g_gpaint.end() && it->first.first <= cx + reach && g_view.nLines < kLines - 2; ++it) {
                const int x = it->first.first, y = it->first.second; if (y < cy - reach || y > cy + reach || g_gz.count({ x, y })) continue;
                const float z = SeenZ(x, y); if (isnan(z)) continue;
                float a[2]; if (!proj(x * 2.0f, y * 2.0f, z, a)) continue;
                const int nb[2][2] = { { 1, 0 }, { 0, 1 } };
                for (auto& q : nb) {
                    if (!g_gpaint.count({ x + q[0], y + q[1] })) continue;
                    const float z2 = SeenZ(x + q[0], y + q[1]); if (isnan(z2)) continue;
                    float c[2]; if (!proj((x + q[0]) * 2.0f, (y + q[1]) * 2.0f, z2, c)) continue;
                    memcpy(g_view.lines[g_view.nLines][0], a, 8); memcpy(g_view.lines[g_view.nLines][1], c, 8); g_view.lineCol[g_view.nLines++] = kSurfaces[it->second].rgb | 200u << 24;
                }
            }
        }
        static std::vector<std::pair<float, int>> nearest; nearest.clear();
        for (int i = 0; i < g_ed.nPlaced; ++i) {
            const PlacedRec& r = g_ed.placed[i]; if (r.ent || r.baked || (r.id && g_sils.count(r.id) && !g_sils[r.id].empty())) continue;   // baked: the installed map shows it
            const float d[3] = { r.p[0] - g_cam.pos[0], r.p[1] - g_cam.pos[1], r.p[2] - g_cam.pos[2] };
            const float z = d[0] * F[0] + d[1] * F[1] + d[2] * F[2]; if (z < 0.5f) continue;
            nearest.push_back({ z, i });
        }
        if (nearest.size() > kMaxMarks - 1) { std::nth_element(nearest.begin(), nearest.begin() + (kMaxMarks - 1), nearest.end()); nearest.resize(kMaxMarks - 1); }
        for (size_t i = 0; i < g_qsteps.size() && ((li && (li->kind == "goal" || li->kind == "quest")) || (g_flow.mode == fMenu && g_page == mQuest)); ++i) if (g_qsteps[i].kind == 1 && g_view.nMarks < kMaxMarks) {   // the quest's places
            const float* qp = g_qsteps[i].p; const float d[3] = { qp[0] - g_cam.pos[0], qp[1] - g_cam.pos[1], qp[2] - g_cam.pos[2] };
            const float z = d[0] * F[0] + d[1] * F[1] + d[2] * F[2];
            if (z > 0.5f) { Mark& mk = g_view.marks[g_view.nMarks++]; mk.nx = (d[0] * R[0] + d[1] * R[1] + d[2] * R[2]) / (z * t); mk.ny = (d[0] * U[0] + d[1] * U[1] + d[2] * U[2]) / (z * t); mk.dist = z; sprintf_s(mk.label, "Quest step %u: get here", (unsigned)i + 1); }
        }
        for (int i = 0; i < g_ed.nPlaced && g_view.nMarks < kMaxMarks; ++i) if (Gathered(g_ed.placed[i])) {   // pieces gathered for a set
            const float* qp = g_ed.placed[i].p; const float d[3] = { qp[0] - g_cam.pos[0], qp[1] - g_cam.pos[1], qp[2] - g_cam.pos[2] };
            const float z = d[0] * F[0] + d[1] * F[1] + d[2] * F[2];
            if (z > 0.5f) { Mark& mk = g_view.marks[g_view.nMarks++]; mk.nx = (d[0] * R[0] + d[1] * R[1] + d[2] * R[2]) / (z * t); mk.ny = (d[0] * U[0] + d[1] * U[1] + d[2] * U[2]) / (z * t); mk.dist = z; sprintf_s(mk.label, "In the set: %.30s", g_ed.placed[i].label.c_str()); }
        }
        for (auto& g : g_gatherObj) { if (g_view.nMarks >= kMaxMarks) break;
            const float d[3] = { g.p[0] - g_cam.pos[0], g.p[1] - g_cam.pos[1], g.p[2] - g_cam.pos[2] }; const float z = d[0] * F[0] + d[1] * F[1] + d[2] * F[2];
            if (z > 0.5f) { Mark& mk = g_view.marks[g_view.nMarks++]; mk.nx = (d[0] * R[0] + d[1] * R[1] + d[2] * R[2]) / (z * t); mk.ny = (d[0] * U[0] + d[1] * U[1] + d[2] * U[2]) / (z * t); mk.dist = z; sprintf_s(mk.label, "In the set: %.30s", g.label.c_str()); }
        }
        if (g_setPreview >= 0 && g_setPreview < (int)g_sets.size() && g_sets[g_setPreview].shelf.empty() && g_cursor.ok) {   // where a set's pieces would go
            const float c = cosf(g_ed.yaw), sn = sinf(g_ed.yaw);
            for (auto& m : g_sets[g_setPreview].parts) { if (g_view.nMarks >= kMaxMarks) break;
                const float qp[3] = { g_cursor.p[0] + m.d[0] * c - m.d[1] * sn, g_cursor.p[1] + m.d[0] * sn + m.d[1] * c, g_cursor.p[2] + m.d[2] };
                const float d[3] = { qp[0] - g_cam.pos[0], qp[1] - g_cam.pos[1], qp[2] - g_cam.pos[2] }; const float z = d[0] * F[0] + d[1] * F[1] + d[2] * F[2];
                if (z > 0.5f) { Mark& mk = g_view.marks[g_view.nMarks++]; mk.nx = (d[0] * R[0] + d[1] * R[1] + d[2] * R[2]) / (z * t); mk.ny = (d[0] * U[0] + d[1] * U[1] + d[2] * U[2]) / (z * t); mk.dist = z; strncpy_s(mk.label, m.label.c_str(), _TRUNCATE); }
            }
        }
        if (!g_edge.empty()) {   // the play area's edge: red-gold lines, and on to the cursor while it is in hand
            auto pj = [&](const float* q, float o[2]) { const float d[3] = { q[0] - g_cam.pos[0], q[1] - g_cam.pos[1], q[2] + 1.0f - g_cam.pos[2] }; const float z = d[0] * F[0] + d[1] * F[1] + d[2] * F[2]; if (z < 0.5f) return false; o[0] = (d[0] * R[0] + d[1] * R[1] + d[2] * R[2]) / (z * t); o[1] = (d[0] * U[0] + d[1] * U[1] + d[2] * U[2]) / (z * t); return true; };
            std::vector<std::array<float, 3>> P(g_edge.begin(), g_edge.end());
            float ep[3]; if (g_edgeClosed) P.push_back(g_edge[0]); else if (g_edgeOn && EdgePoint(ep)) P.push_back({ ep[0], ep[1], ep[2] });
            for (size_t i = 0; i + 1 < P.size(); ++i)
                for (int k = 0; k < 24 && g_view.nLines < kLines - 1; ++k) {
                    float p0[3], p1[3], a[2], c[2];
                    for (int j = 0; j < 3; ++j) { p0[j] = P[i][j] + (P[i + 1][j] - P[i][j]) * k / 24.0f; p1[j] = P[i][j] + (P[i + 1][j] - P[i][j]) * (k + 1) / 24.0f; }
                    if (pj(p0, a) && pj(p1, c)) { memcpy(g_view.lines[g_view.nLines][0], a, 8); memcpy(g_view.lines[g_view.nLines][1], c, 8); g_view.lineCol[g_view.nLines++] = IM_COL32_(235, 110, 60) | 255u << 24; }
                }
            for (size_t i = 0; i < g_edge.size() && g_view.nMarks < kMaxMarks; ++i) {
                const float d[3] = { g_edge[i][0] - g_cam.pos[0], g_edge[i][1] - g_cam.pos[1], g_edge[i][2] + 1.0f - g_cam.pos[2] }; const float z = d[0] * F[0] + d[1] * F[1] + d[2] * F[2];
                if (z > 0.5f) { Mark& mk = g_view.marks[g_view.nMarks++]; mk.nx = (d[0] * R[0] + d[1] * R[1] + d[2] * R[2]) / (z * t); mk.ny = (d[0] * U[0] + d[1] * U[1] + d[2] * U[2]) / (z * t); mk.dist = z; sprintf_s(mk.label, i || g_edgeClosed ? "Corner %u" : "Corner 1 (closes the area)", (unsigned)i + 1); }
            }
        }
        if (g_roadOn && g_roadOk && g_cursor.ok) {   // the road's next stretch, from its last point to the cursor
            auto pj = [&](const float* q, float o[2]) { const float d[3] = { q[0] - g_cam.pos[0], q[1] - g_cam.pos[1], q[2] + 0.3f - g_cam.pos[2] }; const float z = d[0] * F[0] + d[1] * F[1] + d[2] * F[2]; if (z < 0.5f) return false; o[0] = (d[0] * R[0] + d[1] * R[1] + d[2] * R[2]) / (z * t); o[1] = (d[0] * U[0] + d[1] * U[1] + d[2] * U[2]) / (z * t); return true; };
            for (int side = -1; side <= 1; side += 2) {
                const float dx = g_cursor.p[0] - g_roadP[0], dy = g_cursor.p[1] - g_roadP[1], l = hypotf(dx, dy) + 1e-3f, ox = -dy / l * 2.2f * side, oy = dx / l * 2.2f * side;
                for (int k = 0; k < 16 && g_view.nLines < kLines - 1; ++k) {
                    float p0[3], p1[3], a[2], c[2];
                    for (int j = 0; j < 3; ++j) { p0[j] = g_roadP[j] + (g_cursor.p[j] - g_roadP[j]) * k / 16.0f; p1[j] = g_roadP[j] + (g_cursor.p[j] - g_roadP[j]) * (k + 1) / 16.0f; }
                    p0[0] += ox; p0[1] += oy; p1[0] += ox; p1[1] += oy;
                    if (pj(p0, a) && pj(p1, c)) { memcpy(g_view.lines[g_view.nLines][0], a, 8); memcpy(g_view.lines[g_view.nLines][1], c, 8); g_view.lineCol[g_view.nLines++] = IM_COL32_(255, 210, 63) | 255u << 24; }
                }
            }
        }
        if (g_startOk && g_view.nMarks < kMaxMarks) {   // where Edward arrives
            const float d[3] = { g_start[0] - g_cam.pos[0], g_start[1] - g_cam.pos[1], g_start[2] - g_cam.pos[2] };
            const float z = d[0] * F[0] + d[1] * F[1] + d[2] * F[2];
            if (z > 0.5f) { Mark& mk = g_view.marks[g_view.nMarks++]; mk.nx = (d[0] * R[0] + d[1] * R[1] + d[2] * R[2]) / (z * t); mk.ny = (d[0] * U[0] + d[1] * U[1] + d[2] * U[2]) / (z * t); mk.dist = z; strcpy_s(mk.label, "Edward arrives here"); }
        }
        for (auto& nz : nearest) {
            if (g_view.nMarks >= kMaxMarks) break;
            const PlacedRec& r = g_ed.placed[nz.second]; const float z = nz.first;
            const float d[3] = { r.p[0] - g_cam.pos[0], r.p[1] - g_cam.pos[1], r.p[2] - g_cam.pos[2] };
            const float x = d[0] * R[0] + d[1] * R[1] + d[2] * R[2], y = d[0] * U[0] + d[1] * U[1] + d[2] * U[2];
            Mark& mk = g_view.marks[g_view.nMarks++]; mk.nx = x / (z * t); mk.ny = y / (z * t); mk.dist = z;
            strncpy_s(mk.label, r.label.c_str(), _TRUNCATE);
        }
        // the walk of the selected patrol soldier: gold lines stop to stop, a mark per stop with its wait
        if (g_sel.pi >= 0 && g_sel.pi < g_ed.nPlaced && !g_ed.placed[g_sel.pi].route.empty()) {
            bool round = false; const auto v = RouteStops(g_ed.placed[g_sel.pi].route, &round);
            auto pj = [&](const float* q, float o[2], float* dist) {
                const float d[3] = { q[0] - g_cam.pos[0], q[1] - g_cam.pos[1], q[2] + 0.3f - g_cam.pos[2] };
                const float z = d[0] * F[0] + d[1] * F[1] + d[2] * F[2]; if (z < 0.5f) return false;
                o[0] = (d[0] * R[0] + d[1] * R[1] + d[2] * R[2]) / (z * t); o[1] = (d[0] * U[0] + d[1] * U[1] + d[2] * U[2]) / (z * t); if (dist) *dist = z; return true;
            };
            for (size_t i = 0; i < v.size(); ++i) {
                float a[2], c[2], z;
                if (pj(v[i].p, a, &z) && g_view.nMarks < kMaxMarks) { Mark& mk = g_view.marks[g_view.nMarks++]; mk.nx = a[0]; mk.ny = a[1]; mk.dist = z; if (v[i].wait > 0) sprintf_s(mk.label, "Stop %u, waits %.0f s", (unsigned)i + 1, v[i].wait); else sprintf_s(mk.label, "Stop %u", (unsigned)i + 1); }
                const size_t j = i + 1 < v.size() ? i + 1 : (round && v.size() > 2 ? 0 : SIZE_MAX); if (j == SIZE_MAX) continue;
                // a straight line in 12 pieces, each on the way between the two stops
                for (int s = 0; s < 12 && g_view.nLines < kLines - 1; ++s) {
                    float p0[3], p1[3]; for (int k = 0; k < 3; ++k) { p0[k] = v[i].p[k] + (v[j].p[k] - v[i].p[k]) * s / 12.0f; p1[k] = v[i].p[k] + (v[j].p[k] - v[i].p[k]) * (s + 1) / 12.0f; }
                    if (pj(p0, a, nullptr) && pj(p1, c, nullptr)) { memcpy(g_view.lines[g_view.nLines][0], a, 8); memcpy(g_view.lines[g_view.nLines][1], c, 8); g_view.lineCol[g_view.nLines++] = IM_COL32_(255, 210, 63) | 255u << 24; }
                }
            }
        }
    }
    g_viewHeld = false; LeaveCriticalSection(&g_viewCs);
}
static void EditorClose() {
    CarryLost(); g_gHeld = false; g_flow.reset(); g_adjSel = false; g_walk = false; g_searching = false;   // the next open starts clean (buttons held then count only once released); what is in hand stays in hand
    if (g_naming) { g_naming = false; KeepTitle(); }
    if (g_ed.ghost) { __try { RemoveEnt(g_ed.ghost); } __except (1) {} g_ed.ghost = nullptr; g_ed.ghostLive = false; }
    if (g_ed.hudHidden) { __try { void* hm = (void*)Rd<uint32_t>(0x4DE3788); if (hm) ((void(__thiscall*)(void*, int))0x1345150)(hm, 14); } __except (1) {} g_ed.hudHidden = false; Log("hud: shown"); }
    EnterCriticalSection(&g_viewCs); g_view.open = false; LeaveCriticalSection(&g_viewCs);
}
bool EditorViewOpen() { return g_view.open || g_view.banner[0]; }
void EditorViewCopy(EditorView& out) { EnterCriticalSection(&g_viewCs); out = g_view; LeaveCriticalSection(&g_viewCs); }

static void MapsFrame(const Pad* p, float dt);   // maps_game.inl
static void CamUpdate(float* pos, float* quat) {
    LARGE_INTEGER now, fq; QueryPerformanceCounter(&now); QueryPerformanceFrequency(&fq);
    if (g_mapsOn) {   // the view stays where it is: Edward's, or the editor's
        const float dt = (std::min)(0.1f, (float)(now.QuadPart - g_cam.last.QuadPart) / (float)fq.QuadPart); g_cam.last = now;
        if (g_mapsOver && g_cam.init) { memcpy(pos, g_cam.pos, 12); memcpy(quat, &g_camQ, 16); }
        Pad p{}; const bool have = ReadPad(p); MapsFrame(have ? &p : nullptr, dt); return;
    }
    if (!g_cam.init) {
        // The render camera's frame (live 2026-12-17/18): local +Y forward, +Z up, +X right. The editor builds its own
        // turn from yaw (about world Z) and pitch (about local X) only, so the view never rolls. (It used to start from
        // the game camera's turn and guess its forward axis; opened from the pause menu that guess was wrong: krys
        // 2026-12-18, the view tilted and the sticks moved the wrong way.)
        g_cam.base = Quat{ 0, 0, 0, 1 }; g_cam.fwdAxis = 1; g_cam.fwdSign = 1.0f;
        float gf[3]; const float yv[3] = { 0, 1, 0 }; QRot(*(const Quat*)quat, yv, gf);
        float pp[4];
        if (LastPos(pp)) { const float h = hypotf(gf[0], gf[1]) > 0.1f ? hypotf(gf[0], gf[1]) : 1.0f; g_cam.pos[0] = pp[0] - gf[0] / h * 14; g_cam.pos[1] = pp[1] - gf[1] / h * 14; g_cam.pos[2] = pp[2] + 18.0f; }
        else { memcpy(g_cam.pos, pos, 12); g_cam.pos[2] += 18.0f; }
        g_cam.yaw = hypotf(gf[0], gf[1]) > 0.1f ? atan2f(-gf[0], gf[1]) : 0.0f; g_cam.pitch = -0.87f; g_cam.last = now; g_cam.init = true;
        Log("editor camera: start (%.1f %.1f %.1f), forward = %c%c", g_cam.pos[0], g_cam.pos[1], g_cam.pos[2], g_cam.fwdSign > 0 ? '+' : '-', "XYZ"[g_cam.fwdAxis]);
    }
    float dt = (float)(now.QuadPart - g_cam.last.QuadPart) / (float)fq.QuadPart; g_cam.last = now;
    if (dt > 0.1f) dt = 0.1f;
    g_dt = dt;
    Pad p{};
    const bool havePad = ReadPad(p);
    // Pitch turns about the camera's own right axis: the local axis that is neither forward nor up-ish.
    const int rightAx = g_cam.fwdAxis == 0 ? 1 : 0;
    float fwd[3], v[3] = { 0, 0, 0 };
    if (havePad && g_flow.camera() && !g_naming && !g_searching) {   // in the Library and the menu the sticks move through the lists
        const float boost = (p.buttons & 0x0100) ? 4.0f : 1.0f;   // LB = fast
        g_cam.yaw -= Axis(p.rx) * 1.8f * dt;
        g_cam.pitch += Axis(p.ry) * 1.4f * dt;
        if (g_cam.pitch > 1.4f) g_cam.pitch = 1.4f; if (g_cam.pitch < -1.5f) g_cam.pitch = -1.5f;
        const Quat qy = QAxis(0, 0, 1, g_cam.yaw);
        float lf[3] = { 0, 0, 0 }; lf[g_cam.fwdAxis] = g_cam.fwdSign; float f0[3]; QRot(QMul(qy, g_cam.base), lf, f0);
        float h = sqrtf(f0[0] * f0[0] + f0[1] * f0[1]); if (h < 1e-3f) h = 1e-3f;
        const float fx = f0[0] / h, fy = f0[1] / h, speed = 12.0f * boost * dt;
        const float mf = Axis(p.ly), ms = Axis(p.lx);
        g_cam.pos[0] += (fx * mf + fy * ms) * speed; g_cam.pos[1] += (fy * mf - fx * ms) * speed;
        g_cam.pos[2] += ((p.rt - p.lt) / 255.0f) * speed;
    }
    float ra[3] = { 0, 0, 0 }; ra[rightAx] = 1.0f;
    const Quat q = QMul(QMul(QAxis(0, 0, 1, g_cam.yaw), g_cam.base), QAxis(ra[0], ra[1], ra[2], g_cam.pitch * (g_cam.fwdAxis == 1 ? 1.0f : -1.0f)));
    (void)fwd; (void)v;
    memcpy(pos, g_cam.pos, 12); memcpy(quat, &q, 16);
    // Cursor: what the centre of the screen looks at, up to 400 m.
    float lf[3] = { 0, 0, 0 }, f[3]; lf[g_cam.fwdAxis] = g_cam.fwdSign; QRot(q, lf, f);
    const float b[3] = { pos[0] + f[0] * 400, pos[1] + f[1] * 400, pos[2] + f[2] * 400 };
    memcpy(g_camFwd, f, 12); g_camQ = q;
    Cursor c{}; c.tid = GetCurrentThreadId();
    CarryAside(true);
    bool hit = false; __try { hit = CastRay(pos, b, c); } __except (1) { static int once; if (!once++) Log("cursor: ray faulted on thread %u", c.tid); }
    CarryAside(false);
    // nothing there: the sea's surface, so ships and buoys can be put on the water
    g_wet = false; if (!hit && pos[2] > 0 && f[2] < -0.02f && -pos[2] / f[2] <= 400) { const float t = -pos[2] / f[2]; c.p[0] = pos[0] + f[0] * t; c.p[1] = pos[1] + f[1] * t; c.p[2] = 0; c.n[0] = c.n[1] = 0; c.n[2] = 1; c.dist = t; g_wet = true; }
    CastPieces(pos, b, c, hit); c.ok = hit || g_wet; g_cursor = c;
    __try { EditorFrame(havePad ? &p : nullptr); } __except (1) { if (g_viewHeld) { g_viewHeld = false; LeaveCriticalSection(&g_viewCs); } static int once; if (!once++) Log("preview: fault"); }
    static DWORD lastLog; static float lastC[3]; if (GetTickCount() - lastLog > 2000 && fabsf(lastC[0] - pos[0]) + fabsf(lastC[1] - pos[1]) + fabsf(lastC[2] - pos[2]) > 0.5f) { lastLog = GetTickCount(); memcpy(lastC, pos, 12);
        Log("cursor: %s (%.2f %.2f %.2f) n(%.2f %.2f %.2f) %.1f m, thread %u | cam (%.3f %.3f %.3f) fwd (%.3f %.3f %.3f) q (%.4f %.4f %.4f %.4f)", hit ? "hit" : "none", c.p[0], c.p[1], c.p[2], c.n[0], c.n[1], c.n[2], c.dist, c.tid,
            pos[0], pos[1], pos[2], f[0], f[1], f[2], q.x, q.y, q.z, q.w); }
}

constexpr uintptr_t kCamShake = 0x40C1E0;
using CamShakeFn = int(__stdcall*)(float*, float*, float*);
static CamShakeFn g_camShakeOrig;
// Frame timing ("perf N" in watch.txt): the render camera runs once a frame, so the time between its calls is the frame time.
// Logs average fps, the median and the 99th-percentile frame over N seconds. Also logs once how long the first world took to load.
static volatile LONG g_perfSecs = 0;
long long OverlayPresentTicks(); void OverlayGpuStats(bool on); void OverlayUnsync(bool on);
static void PerfTick() {
    static LARGE_INTEGER f, last, start; static std::vector<float> ms, busy; static bool on = false;
    LARGE_INTEGER now; QueryPerformanceCounter(&now); if (!f.QuadPart) QueryPerformanceFrequency(&f);
    static bool loaded = false;
    if (!loaded) { void* w = ((void*(__cdecl*)())0x54D4D0)(); if (w && ((void*(__thiscall*)(void*))0x70E810)(w)) { loaded = true; Log("perf: first world with a player after %.1f s", GetTickCount() / 1000.0 - g_startTick / 1000.0); } }
    // CPU used per frame: this (game) thread, and the whole process (render, loader and job threads too). Both leave out
    // sleeping, so they show the real cost even under the frame cap (the hidden test copy is held at 30 fps).
    static ULONGLONG thr0, proc0; auto cpu = [](HANDLE h, bool thread) { FILETIME c, e, k, u; ULARGE_INTEGER a, b;
        if (!(thread ? GetThreadTimes(h, &c, &e, &k, &u) : GetProcessTimes(h, &c, &e, &k, &u))) return 0ULL;
        a.LowPart = k.dwLowDateTime; a.HighPart = k.dwHighDateTime; b.LowPart = u.dwLowDateTime; b.HighPart = u.dwHighDateTime; return a.QuadPart + b.QuadPart; };
    if (!on && g_perfSecs > 0) { on = true; ms.clear(); busy.clear(); OverlayPresentTicks(); start = now; last = now; thr0 = cpu(GetCurrentThread(), true); proc0 = cpu(GetCurrentProcess(), false); OverlayGpuStats(true); return; }
    if (!on) return;
    ms.push_back((float)((now.QuadPart - last.QuadPart) * 1000.0 / f.QuadPart)); last = now;
    busy.push_back(ms.back() - (float)(OverlayPresentTicks() * 1000.0 / f.QuadPart));
    if ((now.QuadPart - start.QuadPart) / f.QuadPart >= g_perfSecs) {
        std::vector<float> v = ms; std::sort(v.begin(), v.end()); double sum = 0; for (float x : v) sum += x;
        Log("perf: %u frames in %ld s: avg %.1f fps, median %.2f ms, p99 %.2f ms, worst %.2f ms", (unsigned)v.size(), g_perfSecs,
            v.size() * 1000.0 / sum, v[v.size() / 2], v[(size_t)(v.size() * 0.99)], v.back());
        std::vector<float> bz = busy; std::sort(bz.begin(), bz.end()); double bs = 0; for (float x : bz) bs += x;
        Log("perf: work per frame (frame minus waiting in Present): avg %.2f ms, median %.2f ms, p99 %.2f ms", bs / bz.size(), bz[bz.size() / 2], bz[(size_t)(bz.size() * 0.99)]);
        const double thr = (cpu(GetCurrentThread(), true) - thr0) / 10000.0 / v.size(), proc = (cpu(GetCurrentProcess(), false) - proc0) / 10000.0 / v.size();
        Log("perf: cpu per frame: game thread %.2f ms, whole process %.2f ms", thr, proc); OverlayGpuStats(false); OverlayUnsync(false);
        on = false; g_perfSecs = 0;
    }
}
// Ground heights for a map script (watch.txt "probe"): MapCreator\probe_in.txt holds "x y" lines; each is cast straight
// down from 600 m on the game thread with the cursor's ray, and probe_out.txt gets "x y z" or "x y -" (no ground: water).
static std::vector<std::pair<float, float>> g_probe; static size_t g_probeAt; static FILE* g_probeOut; static volatile LONG g_probeWant;
static void ProbeTick() {
    if (InterlockedExchange(&g_probeWant, 0)) {
        char f[MAX_PATH]; sprintf_s(f, "%sprobe_in.txt", g_work); FILE* in = nullptr; g_probe.clear(); g_probeAt = 0;
        if (!fopen_s(&in, f, "r") && in) { float x, y; while (fscanf_s(in, "%f %f", &x, &y) == 2) g_probe.push_back({ x, y }); fclose(in); }
        sprintf_s(f, "%sprobe_out.tmp", g_work); if (g_probeOut) fclose(g_probeOut); if (fopen_s(&g_probeOut, f, "w")) g_probeOut = nullptr;
        Log("probe: %u points", (unsigned)g_probe.size());
    }
    if (!g_probeOut) return;
    for (int k = 0; k < 300 && g_probeAt < g_probe.size(); ++k, ++g_probeAt) {
        const float a[3] = { g_probe[g_probeAt].first, g_probe[g_probeAt].second, 600.0f }, b[3] = { a[0], a[1], -30.0f };
        Cursor c{}; bool hit = false; __try { hit = CastRay(a, b, c); } __except (1) {}
        if (hit) fprintf(g_probeOut, "%.2f %.2f %.2f\n", a[0], a[1], c.p[2]); else fprintf(g_probeOut, "%.2f %.2f -\n", a[0], a[1]);
    }
    if (g_probeAt >= g_probe.size()) {
        fclose(g_probeOut); g_probeOut = nullptr; char t[MAX_PATH], f[MAX_PATH]; sprintf_s(t, "%sprobe_out.tmp", g_work); sprintf_s(f, "%sprobe_out.txt", g_work);
        MoveFileExA(t, f, MOVEFILE_REPLACE_EXISTING); Log("probe: done");
    }
}
static void EntInfo(int i, const char* label, void* e) { __try { const float* m = (const float*)((uintptr_t)e + 0x10); Log("ent %d %s %p world %08X at %.2f %.2f %.2f row0 %.2f %.2f %.2f +8 %08X", i, label, e, *(uint32_t*)((uintptr_t)e + 0x5C), m[12], m[13], m[14], m[0], m[1], m[2], *(uint32_t*)((uintptr_t)e + 0x8)); } __except (1) { Log("ent %d unreadable", i); } }
static void LoadCellIds(); static void LoadPlaced();
// Play in a world the Map Editor changed: its live-only pieces (from other islands) come in without opening the editor.
// On an own map: the pieces that are not saved yet, once the editor was open there. The world loads again when Edward dies, and
// they were gone until the editor was opened (in game 2026-12-29).
static bool OwnUnsaved() { return g_runPl[1] >= 0 || (g_app == 1 && g_ed.libBuilt); }
static void BootLive(void* w) {
    g_booted = true; g_sessW = w; g_sessId = WorldId(w); const bool own = OwnWorld(w); UseApp(own ? 1 : 0);
    char f[MAX_PATH]; sprintf_s(f, "%splaced.txt", g_proj); if (GetFileAttributesA(f) == INVALID_FILE_ATTRIBUTES) { Log("boot: no Map Editor pieces"); return; }
    if (!own && !SeaWorld(w)) { Log("boot: world %llX is not the sea map - its pieces stay out", (unsigned long long)g_sessId); return; }
    std::unordered_set<uint64_t> bad; char bf[MAX_PATH]; sprintf_s(bf, "%sseabad.txt", g_work); FILE* b = nullptr;
    if (!fopen_s(&b, bf, "r") && b) { char h[32]; while (fscanf_s(b, "%31s", h, (unsigned)sizeof h) == 1) bad.insert(_strtoui64(h, nullptr, 16)); fclose(b); }
    sprintf_s(bf, "%scatalog.txt", g_work); FILE* in = nullptr;
    if (!fopen_s(&in, bf, "r") && in) { char line[512];
        while (fgets(line, sizeof line, in)) { char* c[5] = {}; int k = 0; c[k++] = line; for (char* q = line; *q && k < 5; ++q) if (*q == '\t') { *q = 0; c[k++] = q + 1; }
            if (k < 5) continue; char* nl = strpbrk(c[4], "\r\n"); if (nl) *nl = 0; const uint64_t id = _strtoui64(c[3], nullptr, 16);
            g_catById.emplace(id, CatRow{ c[4], c[2], c[1], !strcmp(c[0], "prop"), LifeKind(c[0]) }); if (!own && !strcmp(c[0], "prop") && bad.count(id)) g_liveOnly.insert(id); }
        fclose(in); }
    if (g_cellIds.empty()) LoadCellIds(); LoadPlaced();
    int n = 0; for (int i = 0; i < g_ed.nPlaced; ++i) if (g_liveOnly.count(g_ed.placed[i].id)) ++n;
    Log("boot: world %p id %llX", w, WorldId(w));
    Log("boot: %s, %d placed, %d of them come live from their islands", own ? "own map" : "Map Editor world", g_ed.nPlaced, n);
    (void)w;
}
// ---- Live ground (krys 2026-12-18: "the moment i use the tool, it should generate and appear") ----
// The own map's ground is one solid (MeshShape, Cozumel's "_Terrain_..._LargeMesh_") on a 2 m grid, built by ground.rs with a
// tall tree (mopp::build_tall, LIVE_LOW..LIVE_HIGH) and the sea floor near the land included, so its points can move up and
// down while the game runs. Mods\MapCreatorMap\livetiles.txt (ac4map live-tiles, written at save) names it and the tiles.
// The points array is found in the loaded object by its look (a pointer + count whose points lie on the 2 m grid), logged.
struct LiveTile { uint64_t mesh, ent; float p[3], size; int corners, tris; };
// live paint (overlay.cpp): the 64 m squares of paint and the kinds of their four layers, as livetiles.txt names them
static std::vector<int> g_lpSx, g_lpSy, g_lpKinds;
void OverlayPaintSquares(const int* sx, const int* sy, const int* kinds, int n); void OverlayPaintTiles(void* const* vbs, const int* squares, int n);
void OverlayPaintDab(int kind, float x, float y, float r, float s); void OverlayPaintReset(); unsigned OverlayPaintMissing(); unsigned OverlayPaintGaveWay(); void* OverlayTileVB(void* mesh);
static uint64_t g_liveSolid; static std::vector<LiveTile> g_liveTiles; static bool g_liveRead, g_liveTall;
static std::set<std::pair<int, int>> g_liveDirtyPts; static SRWLOCK g_liveL = SRWLOCK_INIT;
static float* g_livePts; static std::vector<float> g_liveOrigZ; static unsigned g_liveN; static std::unordered_map<uint64_t, unsigned> g_liveIdx; static uint8_t* g_liveObj;
static unsigned g_liveMoved, g_liveMissed;
static uint16_t* g_liveTri; static uint8_t* g_liveMat; static unsigned g_liveT; static int g_stepMats; static int g_stepOf[64];   // live footsteps
static std::unordered_map<uint64_t, std::vector<unsigned>> g_liveSqTri;   // 2 m square -> its triangles
struct StepDab { int kind; float x, y, r; }; static std::vector<StepDab> g_stepQ, g_stepAll; static volatile LONG g_stepReset; static std::vector<uint8_t> g_liveMatOrig; static SRWLOCK g_stepL = SRWLOCK_INIT;
static void LiveDirty(int gx, int gy) { if (g_app != 1) return; AcquireSRWLockExclusive(&g_liveL); g_liveDirtyPts.insert({ gx, gy }); ReleaseSRWLockExclusive(&g_liveL); }
static void LiveRead() {
    g_liveRead = true; char f[MAX_PATH]; strcpy_s(f, g_work); f[strlen(f) - strlen("MapCreator\\")] = 0; strcat_s(f, "Mods\\MapCreatorMap\\livetiles.txt");
    FILE* in = nullptr; if (fopen_s(&in, f, "r") || !in) { Log("live ground: no livetiles.txt (save once with this version)"); return; }
    char ln[512]; while (fgets(ln, sizeof ln, in)) {
        char h1[24], h2[24];
        char tall[16] = "";
        if (!strncmp(ln, "solid ", 6) && sscanf_s(ln + 6, "%23s %15s", h1, (unsigned)sizeof h1, tall, (unsigned)sizeof tall) == 2) {
            g_liveSolid = _strtoui64(h1, nullptr, 16); g_liveTall = !strcmp(tall, "tall");
            if (!g_liveTall) Log("live ground: this map's solid was built before live ground - save once to shape it live"); }
        else if (!strncmp(ln, "solidmats ", 10)) g_stepMats = atoi(ln + 10);
        else if (!strncmp(ln, "stepmat ", 8)) { char kw[16] = ""; int ix = -1; if (sscanf_s(ln + 8, "%15s %d", kw, 16u, &ix) == 2)
            for (int i = 0; i < (int)(sizeof kSurfaces / sizeof *kSurfaces) && i < 64; ++i) if (!strcmp(kw, kSurfaces[i].kind)) g_stepOf[i] = ix + 1; }
        else if (!strncmp(ln, "square ", 7)) { int sx, sy; char w4[4][16] = {}; char mt[24], mk[24];
            if (sscanf_s(ln + 7, "%d %d %23s %23s %15s %15s %15s %15s", &sx, &sy, mt, (unsigned)sizeof mt, mk, (unsigned)sizeof mk, w4[0], 16u, w4[1], 16u, w4[2], 16u, w4[3], 16u) == 8) {
                g_lpSx.push_back(sx); g_lpSy.push_back(sy);
                for (auto& wd : w4) { int k = -1; for (int i = 0; i < (int)(sizeof kSurfaces / sizeof *kSurfaces); ++i) if (!strcmp(wd, kSurfaces[i].kind)) k = i; g_lpKinds.push_back(k); } } }
        else { LiveTile t{}; if (sscanf_s(ln, "tile %23s %23s %f %f %f %f %d %d", h1, (unsigned)sizeof h1, h2, (unsigned)sizeof h2, &t.p[0], &t.p[1], &t.p[2], &t.size, &t.corners, &t.tris) == 8) { t.mesh = _strtoui64(h1, nullptr, 16); t.ent = _strtoui64(h2, nullptr, 16); g_liveTiles.push_back(t); } }
    }
    fclose(in); Log("live ground: solid %llX, %u tiles, %u squares of paint", g_liveSolid, (unsigned)g_liveTiles.size(), (unsigned)g_lpSx.size());
    if (!g_lpSx.empty()) OverlayPaintSquares(g_lpSx.data(), g_lpSy.data(), g_lpKinds.data(), (int)g_lpSx.size());
}
static uint64_t LiveKey(int gx, int gy) { return ((uint64_t)(uint32_t)gx << 32) | (uint32_t)gy; }
static bool LiveFindPoints(uint8_t* o) {   // the solid's points: a pointer + count at some offset, points on the 2 m grid
    for (int k = 0x20; k <= 0x88; k += 4) {
        float* p = nullptr; unsigned n = 0;
        __try { p = *(float**)(o + k); n = *(unsigned*)(o + k + 4) & 0xFFFFFF; } __except (1) { return false; }
        if ((uintptr_t)p < 0x10000 || n < 64 || n > 70000) continue;
        bool ok = true;
        __try { for (unsigned i = 0; i < 32 && ok; ++i) { const float x = p[i * 3], y = p[i * 3 + 1], z = p[i * 3 + 2];
            ok = fabsf(x / 2 - roundf(x / 2)) < 0.001f && fabsf(y / 2 - roundf(y / 2)) < 0.001f && z > -200 && z < 400 && fabsf(x) < 5000 && fabsf(y) < 5000; } } __except (1) { ok = false; }
        if (!ok) continue;
        g_livePts = p; g_liveN = n; Log("live ground: solid %p points at +%X: %u points", o, k, n);
        // live footsteps: the triangles (u16 x 3 each) and their collision material (a byte each) follow as pointer + count,
        // as in the file (ground.rs shape()). Found by their look: indices below the point count, materials below solidmats.
        g_liveTri = nullptr; g_liveMat = nullptr; g_liveT = 0;
        for (int a = k + 8; a <= k + 0x60 && !g_liveMat; a += 4) {
            uint16_t* tp = nullptr; unsigned tn = 0; __try { tp = *(uint16_t**)(o + a); tn = *(unsigned*)(o + a + 4) & 0xFFFFFF; } __except (1) { break; }
            if ((uintptr_t)tp < 0x10000 || tn < 3 || tn > 400000) continue;
            unsigned T = tn % 3 == 0 ? tn / 3 : 0; bool ok = T != 0;
            __try { for (unsigned i = 0; i < 300 && ok; ++i) ok = tp[i] < n; } __except (1) { ok = false; }
            if (!ok) continue;
            for (int b = a + 8; b <= a + 0x30; b += 4) {
                uint8_t* mp = nullptr; unsigned mn = 0; __try { mp = *(uint8_t**)(o + b); mn = *(unsigned*)(o + b + 4) & 0xFFFFFF; } __except (1) { break; }
                if ((uintptr_t)mp < 0x10000 || mn != T) continue;
                bool mo = true; __try { for (unsigned i = 0; i < T && mo; ++i) mo = mp[i] < (unsigned)(std::max)(1, g_stepMats); } __except (1) { mo = false; }
                if (mo) { g_liveTri = tp; g_liveMat = mp; g_liveT = T; Log("live ground: triangles at +%X (%u), their materials at +%X", a, T, b); break; }
            }
        }
        if (!g_liveMat) Log("live ground: triangle materials not found - footsteps change after a save");
        return true;
    }
    return false;
}
static uint8_t* TerrObj(uint64_t id);
// The look: every loaded tile over a moved point gets new corners (overlay.cpp TilesFrame puts them in its vertex buffer).
// A corner is 20 bytes (terrain.rs / ground.rs tile()): i16 x y z = -(world - tile entity) * 256, 2 bytes, normal xyz +
// a byte, tangent xyz + a byte (each 127 + 126 v), then map coordinates. Only z, normal and tangent change.
bool OverlayTileOrig(void* mesh, std::vector<uint8_t>& out); void OverlayTileUpload(void* mesh, std::vector<uint8_t>&& data);
void OverlayTileForget(void* mesh); bool OverlayTileIsMine(void* mesh); void OverlayTileStats(unsigned* swaps, unsigned* updates, unsigned* fails);
static std::set<size_t> g_liveTilePending, g_liveTileEdited; static std::unordered_map<size_t, void*> g_liveTileObj;
// What a shaping stroke changed at a point: its height now less the height first found there. The first height is a ray
// straight down, which can land on a rock or a prop above the ground (seen: 21 to 55 m over sea at -10), so the ground's
// own saved height plus this change is used, never the height itself.
static float LiveDelta(int gx, int gy) { auto it = g_gz.find({ gx, gy }); if (it == g_gz.end()) return 0; const float b = BaseZ(gx, gy); return isnan(b) || isnan(it->second) ? 0 : it->second - b; }
static void LiveTiles(const std::set<std::pair<int, int>>& pts) {
    for (size_t i = 0; i < g_liveTiles.size(); ++i) {
        const LiveTile& t = g_liveTiles[i]; const float h = t.size / 2 + 0.1f;
        for (auto& q : pts) if (fabsf(q.first * 2.0f - t.p[0]) <= h && fabsf(q.second * 2.0f - t.p[1]) <= h) { g_liveTilePending.insert(i); g_liveTileEdited.insert(i); break; }
    }
    {   // a shaped tile the game (re)loaded with its saved shape, or that wasn't drawn yet: shape it again (once a second)
        static DWORD at; if (GetTickCount() - at > 1000) { at = GetTickCount();
            for (size_t i : g_liveTileEdited) if (!g_liveTilePending.count(i)) { uint8_t* m = TerrObj(g_liveTiles[i].mesh); if (m && !OverlayTileIsMine(m)) g_liveTilePending.insert(i); } }
    }
    unsigned done = 0;
    for (auto it = g_liveTilePending.begin(); it != g_liveTilePending.end() && done < 24;) {
        const LiveTile& t = g_liveTiles[*it]; uint8_t* mesh = TerrObj(t.mesh);
        if (!mesh) { it = g_liveTilePending.erase(it); continue; }   // not loaded here: it loads from the file as saved
        auto ob = g_liveTileObj.find(*it); if (ob != g_liveTileObj.end() && ob->second != mesh) OverlayTileForget(ob->second); g_liveTileObj[*it] = mesh;
        std::vector<uint8_t> v; if (!OverlayTileOrig(mesh, v)) {   // asked for: ready a frame later
            static std::unordered_map<size_t, int> tries;
            if (++tries[*it] > 8) { tries.erase(*it); it = g_liveTilePending.erase(it); continue; }   // not drawn now: the once-a-second check brings it back
            ++it; continue; }
        if (v.size() % 20) { it = g_liveTilePending.erase(it); continue; }
        std::unordered_map<uint64_t, float> corner;   // saved heights of this tile's corners by grid point
        for (size_t o = 0; o + 20 <= v.size(); o += 20) { int16_t c[3]; memcpy(c, &v[o], 6);
            corner[LiveKey((int)floorf((t.p[0] - c[0] / 256.0f) / 2 + 0.5f), (int)floorf((t.p[1] - c[1] / 256.0f) / 2 + 0.5f))] = t.p[2] - c[2] / 256.0f; }
        for (size_t o = 0; o + 20 <= v.size(); o += 20) {
            int16_t c[3]; memcpy(c, &v[o], 6);
            const float wx = t.p[0] - c[0] / 256.0f, wy = t.p[1] - c[1] / 256.0f, wz = t.p[2] - c[2] / 256.0f;
            const int gx = (int)floorf(wx / 2 + 0.5f), gy = (int)floorf(wy / 2 + 0.5f);
            const float d = LiveDelta(gx, gy), z = wz + d;
            auto nz = [&](int dx, int dy) {   // a neighbour corner's new height: its saved height (this tile's corners, else this one's) plus its change
                auto k = corner.find(LiveKey(gx + dx, gy + dy)); return (k != corner.end() ? k->second : wz) + LiveDelta(gx + dx, gy + dy); };
            const float zl = nz(-1, 0), zr = nz(1, 0), zd = nz(0, -1), zu = nz(0, 1);
            float n[3] = { (zl - zr) / 4.0f, (zd - zu) / 4.0f, 1.0f }; const float nl = sqrtf(n[0] * n[0] + n[1] * n[1] + 1); for (float& k : n) k /= nl;
            float tg[3] = { n[2], 0, -n[0] }; const float tl = sqrtf(tg[0] * tg[0] + tg[2] * tg[2]); if (tl > 1e-4f) { tg[0] /= tl; tg[2] /= tl; } else { tg[0] = 1; tg[2] = 0; }
            const int16_t iz = (int16_t)(std::max)(-32767.0f, (std::min)(32767.0f, roundf((z - t.p[2]) * -256.0f))); memcpy(&v[o + 4], &iz, 2);
            auto b = [](float k) { return (uint8_t)lroundf(127 + 126 * k); };
            v[o + 8] = b(n[0]); v[o + 9] = b(n[1]); v[o + 10] = b(n[2]); v[o + 12] = b(tg[0]); v[o + 13] = b(tg[1]); v[o + 14] = b(tg[2]);
        }
        { static int n; if (n++ < 12) { int16_t z0, z1; memcpy(&z0, &v[4], 2); memcpy(&z1, &v[v.size() / 2 / 20 * 20 + 4], 2); Log("live ground: tile %llX (%.0f %.0f, %u m) %u corners, mid corner z %.2f", t.mesh, t.p[0], t.p[1], (unsigned)t.size, (unsigned)(v.size() / 20), t.p[2] - z1 / 256.0f); (void)z0; } }
        OverlayTileUpload(mesh, std::move(v)); ++done; it = g_liveTilePending.erase(it);
    }
}
// True while strokes show as real ground. False (then the lines are drawn, and a message says why): no tiles from a save of
// this version yet, or every tile failed.
static bool GroundShows() {
    unsigned sw, up, fl; OverlayTileStats(&sw, &up, &fl);
    const bool ok = !g_liveTiles.empty() && (sw + up > 0 || fl < 8);
    static bool told; if (!ok && !told && (g_gHeld || g_roadOn)) { told = true; Toast(true, g_liveTiles.empty() ? "Ground shows as lines on this map until you save and restart once" : "The ground can't be shown live just now: the lines are its new shape"); }
    return ok;
}
static bool GroundHere() {
    static DWORD at; static bool ok = true; if (GetTickCount() - at < 250) return ok; at = GetTickCount(); ok = false;
    for (auto& t : g_liveTiles) if (fabsf(g_cursor.p[0] - t.p[0]) <= t.size / 2 && fabsf(g_cursor.p[1] - t.p[1]) <= t.size / 2 && TerrObj(t.mesh)) { ok = true; break; }
    return ok;
}
static std::vector<GLine> g_testStrokes; static SRWLOCK g_testL = SRWLOCK_INIT;   // test aid (watch "stroke op x y r s level")
static bool EnsureSolid() {   // the loaded solid of the ground, its points and triangles found
    uint8_t* o = TerrObj(g_liveSolid); if (!o) return false;
    if (o != g_liveObj) { g_liveObj = o; g_livePts = nullptr; g_liveIdx.clear(); g_liveOrigZ.clear(); g_liveMatOrig.clear(); if (!LiveFindPoints(o)) { Log("live ground: solid points not found"); return false; }
        for (unsigned i = 0; i < g_liveN; ++i) g_liveIdx[LiveKey((int)roundf(g_livePts[i * 3] / 2), (int)roundf(g_livePts[i * 3 + 1] / 2))] = i;
        g_liveSqTri.clear(); if (g_liveMat) for (unsigned t = 0; t < g_liveT; ++t) { float cx = 0, cy = 0; for (int c = 0; c < 3; ++c) { const unsigned pi = g_liveTri[t * 3 + c]; cx += g_livePts[pi * 3]; cy += g_livePts[pi * 3 + 1]; }
            g_liveSqTri[LiveKey((int)floorf(cx / 3 / 2), (int)floorf(cy / 3 / 2))].push_back(t); } }
    return g_livePts != nullptr;
}
static void StepPaint(int kind, float x, float y, float r) { AcquireSRWLockExclusive(&g_stepL); g_stepQ.push_back({ kind, x, y, r }); ReleaseSRWLockExclusive(&g_stepL); }
static void StepReset() { AcquireSRWLockExclusive(&g_stepL); g_stepQ.clear(); InterlockedExchange(&g_stepReset, 1); ReleaseSRWLockExclusive(&g_stepL); }
static void LiveForget() {
    AcquireSRWLockExclusive(&g_liveL); g_liveDirtyPts.clear(); ReleaseSRWLockExclusive(&g_liveL);
    for (auto& t : g_liveTileObj) OverlayTileForget(t.second); g_liveTileObj.clear(); g_liveTilePending.clear(); g_liveTileEdited.clear();
    g_liveObj = nullptr; g_livePts = nullptr; OverlayPaintReset(); StepReset();
}
static void LiveTick() {
    if (g_app != 1) return;
    { std::vector<GLine> t; AcquireSRWLockExclusive(&g_testL); t.swap(g_testStrokes); ReleaseSRWLockExclusive(&g_testL);
      for (auto& k : t) { k.stroke = ++g_stroke; g_ground.push_back(k); ApplyGround(k); Log("stroke (watch): %s at %.1f %.1f r %.1f", k.op.c_str(), k.x, k.y, k.r); } if (!t.empty()) SaveGround(); }
    if (!g_liveRead) LiveRead();
    if (g_liveTiles.empty()) return;
    if (!g_lpSx.empty()) { static DWORD at; if (GetTickCount() - at > 1000) { at = GetTickCount();   // live paint: the loaded tiles' vertex buffers, by square
        std::vector<void*> vb; std::vector<int> sq;
        for (auto& t : g_liveTiles) { if (t.size > 64) continue;   // 128 m far pieces: not seen with a square's picture
            uint8_t* m = TerrObj(t.mesh); if (!m) continue; void* b = OverlayTileVB(m); if (!b) continue;
            const int sx = (int)floorf(t.p[0] / 64), sy = (int)floorf(t.p[1] / 64);
            for (size_t i = 0; i < g_lpSx.size(); ++i) if (g_lpSx[i] == sx && g_lpSy[i] == sy) { vb.push_back(b); sq.push_back((int)i); break; } }
        OverlayPaintTiles(vb.data(), sq.data(), (int)vb.size());
        { static unsigned gw; const unsigned g = OverlayPaintGaveWay(); if (g != gw) { const bool more = g > gw; gw = g; if (more && !InterlockedCompareExchange(&g_gReplay, 0, 0)) Toast(true, "Part of this ground already has four materials, the most the game can show there. Use one of those"); } }
        static unsigned miss; const unsigned mm = OverlayPaintMissing(); if (mm != miss) { miss = mm; Log("live paint: %u dabs of a material no ground on screen has shown yet (it shows after a save)", mm); if (mm && !InterlockedCompareExchange(&g_gReplay, 0, 0)) Toast(true, "This material shows after a save: this map has none of it yet"); } } }
    std::set<std::pair<int, int>> pts; AcquireSRWLockExclusive(&g_liveL); pts.swap(g_liveDirtyPts); ReleaseSRWLockExclusive(&g_liveL);
    { static DWORD at; static unsigned last; unsigned sw, up, fl; OverlayTileStats(&sw, &up, &fl);
      if (sw + up + fl + g_liveMoved != last && GetTickCount() - at > 2000) { at = GetTickCount(); last = sw + up + fl + g_liveMoved; Log("live ground: %u points moved, %u not in the solid; tiles: %u new buffers, %u updates, %u failed", g_liveMoved, g_liveMissed, sw, up, fl); } }
    {   // live footsteps: painted 2 m squares take that kind's collision material (ground.rs step_sounds: middle within 0.7 r)
        std::vector<StepDab> q; AcquireSRWLockExclusive(&g_stepL); q.swap(g_stepQ); const bool reset = InterlockedExchange(&g_stepReset, 0) != 0; if (reset) g_stepAll.clear(); g_stepAll.insert(g_stepAll.end(), q.begin(), q.end()); ReleaseSRWLockExclusive(&g_stepL);
        if (g_liveTall && EnsureSolid() && g_liveMat) {
            if (g_liveMatOrig.size() != g_liveT) g_liveMatOrig.assign(g_liveMat, g_liveMat + g_liveT);
            if (reset) { memcpy(g_liveMat, g_liveMatOrig.data(), g_liveT); q = g_stepAll; }
            unsigned n = 0;
            for (auto& d : q) { if (d.kind < 0 || d.kind >= 64 || !g_stepOf[d.kind]) continue; const uint8_t m = (uint8_t)(g_stepOf[d.kind] - 1);
                const int r = (int)ceilf(d.r / 2) + 1, cx = (int)floorf(d.x / 2), cy = (int)floorf(d.y / 2);
                for (int x = cx - r; x <= cx + r; ++x) for (int y = cy - r; y <= cy + r; ++y) {
                    if (hypotf((x + 0.5f) * 2 - d.x, (y + 0.5f) * 2 - d.y) > d.r * 0.7f) continue;
                    auto it = g_liveSqTri.find(LiveKey(x, y)); if (it == g_liveSqTri.end()) continue;
                    for (unsigned t : it->second) if (t < g_liveT && g_liveMat[t] != m) { g_liveMat[t] = m; ++n; } } }
            if (n) { static int k; if (k++ < 20) Log("live ground: %u triangles walk like the new paint", n); }
        }
    }
    if (pts.empty()) { if (!g_liveTileEdited.empty()) LiveTiles(pts); return; }
    LiveTiles(pts);
    if (!g_liveTall) return;   // the walkable part only on a solid built tall (else raised ground would be missed by its tree)
    if (!EnsureSolid()) return; uint8_t* o = g_liveObj; (void)o;
    if (!g_livePts) return;
    for (auto& q : pts) { auto it = g_liveIdx.find(LiveKey(q.first, q.second)); if (it == g_liveIdx.end()) { ++g_liveMissed; continue; }
        if (g_liveOrigZ.size() != g_liveN) { g_liveOrigZ.resize(g_liveN); for (unsigned i = 0; i < g_liveN; ++i) g_liveOrigZ[i] = g_livePts[i * 3 + 2]; }
        g_livePts[it->second * 3 + 2] = g_liveOrigZ[it->second] + LiveDelta(q.first, q.second); ++g_liveMoved; }
}
// Save and reload (RB + hold LS): a saved map is only read when the game starts (its forge is open while it runs). After
// the save the game writes MapCreator\resume.txt (app, editor camera), starts a helper that waits for this process to end and
// starts the game again, and ends. The helper starts it with CreateProcess (UseShellExecute off): through the shell
// (Start-Process) the new game hung at start with 2 threads and no plug-ins loaded (2026-12-18, test copy; cause not found),
// and one start of two ended before any plug-in loaded: it tries up to 4 times, 30 s each. On the next start, once a world has stood 12 s with Edward in it, the editor opens again
// (the Map Creator travels to the own map first) and the camera goes back where it was.
static int g_resumeApp = -1; static float g_resumeCam[5]; static bool g_resumeCamOn; static DWORD g_resumeSince;
static void ReloadNow(int app = -1) {   // app: what the next start does (g_wantApp's numbers); -1: this editor again, the camera where it is
    char f[MAX_PATH]; sprintf_s(f, "%sresume.txt", g_work); FILE* o = nullptr;
    if (!fopen_s(&o, f, "w") && o) { fprintf(o, "%d %.3f %.3f %.3f %.5f %.5f\n", app < 0 ? g_app : app, g_cam.pos[0], g_cam.pos[1], g_cam.pos[2], g_cam.yaw, g_cam.pitch); fclose(o); }
    char exe[MAX_PATH]; GetModuleFileNameA(nullptr, exe, MAX_PATH); char dir[MAX_PATH]; strcpy_s(dir, exe); if (char* sl = strrchr(dir, '\\')) *sl = 0;
    char cmd[2048]; sprintf_s(cmd, "powershell.exe -NoProfile -WindowStyle Hidden -Command \"$l = '%sreload.log'; 'helper up' | Out-File $l; Wait-Process -Id %lu -EA SilentlyContinue; 'game ended' | Out-File $l -Append; Start-Sleep -Seconds 2; "
        "for ($i = 1; $i -le 4; $i++) { try { $s = New-Object Diagnostics.ProcessStartInfo '%s'; $s.WorkingDirectory = '%s'; $s.UseShellExecute = $false; $p = [Diagnostics.Process]::Start($s); ('start ' + $i + ': ' + $p.Id) | Out-File $l -Append; "
        "if ($p.WaitForExit(30000)) { ('  ended at once, code ' + $p.ExitCode) | Out-File $l -Append; Start-Sleep -Seconds 3 } else { 'running' | Out-File $l -Append; break } } catch { ('failed: ' + $_) | Out-File $l -Append; Start-Sleep -Seconds 3 } }\"", g_work, GetCurrentProcessId(), exe, dir);
    STARTUPINFOA si{ sizeof si }; si.dwFlags = STARTF_USESHOWWINDOW; si.wShowWindow = SW_HIDE; PROCESS_INFORMATION pi{};
    char upf[MAX_PATH]; sprintf_s(upf, "%sreload.log", g_work); DeleteFileA(upf);
    // Out of the game's job, if it has one (a job that ends with the game would end the helper too).
    if (!CreateProcessA(nullptr, cmd, nullptr, nullptr, FALSE, CREATE_NO_WINDOW | CREATE_BREAKAWAY_FROM_JOB, nullptr, dir, &si, &pi) &&
        !CreateProcessA(nullptr, cmd, nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, dir, &si, &pi)) { Log("reload: helper did not start (%lu)", GetLastError()); Toast(true, "The game could not restart itself - close it and start it again"); return; }
    // The game ends only when the helper says it is up: once (2026-12-29) it never came up after a game that had ended 0.3 s after starting it.
    bool up = false; for (int i = 0; i < 150 && !up; i++) { up = GetFileAttributesA(upf) != INVALID_FILE_ATTRIBUTES; if (!up && WaitForSingleObject(pi.hProcess, 100) == WAIT_OBJECT_0) break; }
    CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
    if (!up) { Log("reload: helper did not come up"); Toast(true, "The game could not restart itself - close it and start it again"); return; }
    FlushFiles(true); Log("reload: game ends now, helper restarts it"); LogFlush(); Sleep(300);
    TerminateProcess(GetCurrentProcess(), 0);
}
static void LoadResume() {
    char f[MAX_PATH]; sprintf_s(f, "%sresume.txt", g_work); FILE* in = nullptr; if (fopen_s(&in, f, "r") || !in) return;
    int app = -1; float c[5]; if (fscanf_s(in, "%d %f %f %f %f %f", &app, &c[0], &c[1], &c[2], &c[3], &c[4]) == 6 && (app == 0 || app == 1 || app == 3 || app == 4)) { g_resumeApp = app; memcpy(g_resumeCam, c, sizeof c); }
    fclose(in); DeleteFileA(f); Log("reload: resume %d at %.1f %.1f %.1f", g_resumeApp, g_resumeCam[0], g_resumeCam[1], g_resumeCam[2]);
}
static bool g_onTheWay;   // Edward was sent to the own map and has not stood there yet
#include "swap_game.inl"
#include "maps_game.inl"
static void ResumeTick(DWORD now) {
    if (g_reloadAfter && g_saveState == 2 && g_plSaving < 0) { g_reloadAfter = false; void* w = ((void*(__cdecl*)())0x54D4D0)(); if (!(g_app == 1 && w && OwnWorld(w) && SwapFits(g_loaded, true) && SwapStart(g_loaded, true, true))) { if (g_app == 1 && SwapCan()) { Log("swap: %s has other quests or another time of day than the game started with - the game restarts", g_loaded.c_str()); Notice("QUESTS AND TIME OF DAY COME WITH A RESTART: THE GAME RESTARTS NOW"); } ReloadNow(); } return; }
    if (g_reloadAfter && g_saveState == 3) { g_reloadAfter = false; Toast(true, "The save failed, so no reload"); }
    if (g_resumeCamOn && g_cam.on && g_cam.init) { g_resumeCamOn = false; memcpy(g_cam.pos, g_resumeCam, 12); g_cam.yaw = g_resumeCam[3]; g_cam.pitch = g_resumeCam[4]; Log("reload: camera back"); }
    if (g_resumeApp < 0) return;
    void* w = ((void*(__cdecl*)())0x54D4D0)();
    if (!w || WorldId(w) == 0 || !((void*(__thiscall*)(void*))0x70E810)(w)) { g_resumeSince = 0; return; }
    if (!g_resumeSince) { g_resumeSince = now ? now : 1; return; }
    if (now - g_resumeSince < 12000) return;
    const int app = g_resumeApp; g_resumeApp = -1;
    if (app >= 3) {   // another map was chosen in My maps: 3 to play, 4 to build
        if (g_projGone) return; if (!OwnWorld(w)) { g_wantApp = app == 4 ? 1 : 3; g_wantAt = now - 2000; Log("maps: on to %s", g_loaded.c_str()); return; }
        __try { PutAtStart(w); } __except (1) { Log("maps: the start could not be used"); } if (app == 4 && !g_cam.on) OpenEditor(); return;
    }
    if (app == 1 && !OwnWorld(w)) { g_wantApp = 1; g_wantAt = now - 2000; g_resumeCamOn = true; Log("reload: back to the own map"); return; }
    g_resumeCamOn = true; if (!g_cam.on) OpenEditor(); Log("reload: editor open again");
}
// Whether the game ever gets in. On a map that cannot be loaded the loading screen never ends, and with a save game on that map
// neither does the next start. The main menu and that screen look alike (a world without an id, a player), but Continue brings
// another player (logs, 2026-12-28). Not in after 90 s of that: the map is marked, and the next start leaves it out (maps.h start).
// A slow load that does end takes the mark away again.
static void* PlayerOf(void* w) { void* pl = nullptr; __try { if (w) pl = ((void*(__thiscall*)(void*))0x70E810)(w); } __except (1) {} return pl; }
static void StuckTick(DWORD now) {
    static DWORD at, said, since, stood; static void* menuPl; static bool in;
    if ((in && !g_onTheWay) || now - at < 1000) return; at = now;
    void* w = ((void*(__cdecl*)())0x54D4D0)(); void* pl = nullptr; float p[4] = {};
    pl = PlayerOf(w); PlayerPos(p);
    const uint64_t id = w ? WorldId(w) : 0; const bool there = w && id && pl && (p[0] != 0 || p[1] != 0 || p[2] != 0);
    if (now - said > 10000) { said = now; Log("in: world %p id %llX player %p at %.1f %.1f %.1f%s", w, (unsigned long long)id, pl, p[0], p[1], p[2], g_onTheWay ? ", on the way" : ""); }
    if (there && (!g_onTheWay || OwnWorld(w))) {
        since = 0; if (!stood) { stood = now ? now : 1; return; } if (now - stood < 5000) return;
        stood = 0; in = true; g_onTheWay = false; if (OwnWorld(w) || g_maps.isStuck(g_loaded)) g_maps.arrived(g_loaded); Log("in: Edward stands in the world%s", OwnWorld(w) ? " (own map)" : "");
        if (!g_maps.aside.empty()) { Notice("YOUR LAST MAP DID NOT OPEN, SO ANOTHER ONE WAS LOADED. SEE MY MAPS"); }
        return;
    }
    stood = 0; if (!in && pl && !menuPl) menuPl = pl;
    const bool loading = in ? g_onTheWay : pl && pl != menuPl && !id;
    if (!loading) return; if (!since) since = now ? now : 1;   // (a moment without a player on the way does not start the count again)
    if (now - since > (in ? 150000u : 90000u) && !g_maps.loaded().empty() && !g_maps.isStuck(g_loaded)) { g_maps.stuck(g_loaded); Log("in: still loading after %lu s - %s is marked as not opening", (now - since) / 1000, g_loaded.c_str()); }
}
static void AppTick() {
    const DWORD now = GetTickCount();
    VtReport(); ResumeTick(now); StuckTick(now); SwapTick(now);
    if (g_makeState >= 2 && !g_mapsOn && !g_cam.on) { static LONG said; static std::string of; if (said != g_makeState || of != g_makeId) { said = g_makeState; of = g_makeId; Notice(said == 2 ? "YOUR MAP IS READY: OPEN MY MAPS IN THE PAUSE MENU" : "THE MAP COULD NOT BE BUILT: OPEN MY MAPS TO TRY AGAIN"); } }
    if (g_cam.on && !g_mapsOn && !g_openOnArrive) LiveTick();   // only with the editor open in a standing world. (The 0xA064A4 travel crash of 2026-12-18 was blamed on this first; it came from the test copy's co-op Mode=host instead - see docs/HANDOFF notes.)
    if (g_watchEnt) { static DWORD last; const DWORD age = now - g_watchAt; if (age < 60000 && now - last >= 500) { last = now; char t[32]; sprintf_s(t, "+%u ms", age); EntInfo(-1, t, g_watchEnt); for (auto& kv : g_refs) { int* hc = kv.second; __try { Log("   ref %llX hc %p [%08X %08X %08X]", kv.first, hc, hc[0], hc[1], hc[2]); } __except (1) {} } } else if (age >= 60000) g_watchEnt = nullptr; }
    if (g_noticeAt && now - g_noticeAt > 6000) { g_noticeAt = 0; EnterCriticalSection(&g_viewCs); g_view.banner[0] = 0; LeaveCriticalSection(&g_viewCs); }
    {   static DWORD since;
        void* w = !g_cam.on ? ((void*(__cdecl*)())0x54D4D0)() : nullptr;
        static void* sinceW;   // the loading world (id 0) is thrown away ~23 s after play starts: wait for a real one, unchanged
        if (!w || WorldId(w) == 0 || (OwnWorld(w) && !OwnUnsaved()) || SameSession(w) || w != sinceW || !((void*(__thiscall*)(void*))0x70E810)(w)) { since = 0; sinceW = w; }
        else if (!since) since = now ? now : 1;
        else if (now - since > (OwnWorld(w) ? 3000u : 12000u) && ((!g_booted && !g_ed.libBuilt) || ResetSession())) BootLive(w); }
    if (g_wantApp >= 0 && now - g_wantAt > 1500) {   // after the pause menu has closed
        const int app = InterlockedExchange(&g_wantApp, -1);
        void* w = ((void*(__cdecl*)())0x54D4D0)(); if (!w) return;
        const bool own = OwnWorld(w);
        if (app == 5) { if (!g_cam.on) OpenMaps(false); return; }
        if (app == 2 || app == 4) {   // the game's own map; 4: with the editor, which works on the open sea
            if (!own && app == 2) { Notice("You are already on the game's own map"); return; }
            if (!own && SeaWorld(w)) { if (!g_cam.on) OpenEditor(); return; }
            void* e = FindHomeEntry(app == 4); if (!e) { Notice("The game has no way back from here just now"); Log("home: no fast-travel point found"); return; }
            const uint64_t ref = HandleId(*(uint32_t*)((uintptr_t)e + 0x10));
            g_openOnArrive = false; if (g_cam.on) InterlockedExchange(&g_cam.on, 0);
            if (SafeTravel(e, w)) { Log("home: Edward travels to point %llX", ref); g_openOnArrive = app == 4; g_arriveOwn = false; g_arriveSince = 0; g_arriveFrom = w; } else { Notice("The way back did not work"); Log("home: travel exception %08X at %08X", g_exCode, g_exAt); }
            return;
        }
        if (app == 1 && own && g_projGone) { Notice("THIS MAP WAS DELETED. PICK ANOTHER IN MY MAPS"); return; }
        if (app == 0 || (own && app == 1)) { if (!g_cam.on) OpenEditor(); Log("menu: the editor opens here"); return; }
        if (own) return;   // to play, and he is there
        void* e = FindOwnMapEntry();
        if (!e) { Notice("The game has no way to your map: is it installed?"); Log("menu: no fast-travel point to the own map (is MapCreatorMap installed?)"); return; }
        if (g_cam.on) InterlockedExchange(&g_cam.on, 0);
        KeepHome(w); g_maps.leaving(g_loaded); g_onTheWay = true;
        if (SafeTravel(e, w)) { g_openOnArrive = app == 1; g_arriveOwn = true; g_arriveSince = 0; g_arriveFrom = w; Log("menu: Edward travels to %s", g_loaded.c_str()); }
        else { g_maps.arrived(g_loaded); g_onTheWay = false; Notice("The way to your map did not work"); Log("menu: travel exception %08X at %08X", g_exCode, g_exAt); }
    }
    if (g_openOnArrive && now - g_wantAt > 5000) {
        void* w = ((void*(__cdecl*)())0x54D4D0)();
        const bool there = w && WorldId(w) && OwnWorld(w) == g_arriveOwn && (g_arriveOwn || w != g_arriveFrom) && ((void*(__thiscall*)(void*))0x70E810)(w);
        if (!there) { g_arriveSince = 0; return; }
        if (!g_arriveSince) g_arriveSince = now ? now : 1;
        else if (now - g_arriveSince > 15000) { g_openOnArrive = false; OpenEditor(); Log("menu: arrived - the editor opens"); }
    }
}
// debug: who takes a live copy out of the world (sub_5A8AC0 cdecl(world, entity), the only way to sub_5A8080).
typedef int(__cdecl* RemoveFn)(void*, void*); static RemoveFn g_removeOrig;
static void ChainLog(const char* what, void* e, DWORD ret, DWORD ebp0) {
    DWORD r[8] = {}; DWORD bp = ebp0;
    __try { for (int i = 0; i < 8 && bp; ++i) { r[i] = ((DWORD*)bp)[1]; bp = ((DWORD*)bp)[0]; } } __except (1) {}
    Log("%s %p from %08X | %08X %08X %08X %08X %08X %08X %08X %08X (thread %u)", what, e, ret, r[0], r[1], r[2], r[3], r[4], r[5], r[6], r[7], GetCurrentThreadId());
}
static int __cdecl RemoveHook(void* w, void* e) {
    bool ours = false; for (int i = 0; i < g_ed.nPlaced && !ours; ++i) if (g_ed.placed[i].ent == e) ours = true;
    if (ours) { DWORD fb; __asm { mov fb, ebp } Log("remove: from world %p (current %p)", w, ((void*(__cdecl*)())0x54D4D0)()); ChainLog("remove: live copy", e, (DWORD)(uintptr_t)_ReturnAddress(), fb); }
    return g_removeOrig(w, e);
}
static int __stdcall CamShakeHook(float* pos, float* quat, float* fov) {
    const int r = g_camShakeOrig(pos, quat, fov);
    SaveDone(); PerfTick(); ProbeTick(); __try { if (!g_navQ.empty()) NavQTick(); } __except (1) {} LoadTick(); AppTick();
    if (!g_instFault) { __try { ApplyMapSettings(); } __except (1) { g_instFault = true; Log("map settings: fault - off"); } }
    if (g_holdHour >= 0) *kGameHour = g_holdHour / 100.0f;
    __try { PlayEdgeTick(); } __except (1) {}
    FogPokes(); if (g_air >= 0 || g_airWas >= 0) { AirApply(); g_airWas = g_air; }
    if (g_fogMul > 0) FogApply();   // the map's fog, every frame (the game sets the multiplier back otherwise: UNVERIFIED, kept anyway)
    if (fov) g_camFov = *fov;
    if (g_cam.on) { __try { CamUpdate(pos, quat); } __except (1) {} __try { GroundTick(); } __except (1) { static int once; if (!once++) Log("ground: fault"); } __try { CheckTick(); } __except (1) { static int once; if (!once++) Log("check: fault"); } }
    else if (g_ed.ghost || g_ed.hudHidden || g_view.open) EditorClose();
    FlushFiles(false);
    return r;
}

// Research aid: in-process write watch (no debugger; attaching one hangs this game, 2026-12-17). Writing
// "<hex address>" to MapCreator\watch.txt arms DR0 (write, 4 bytes) on every thread for 3 s; a vectored handler logs the
// writing EIP and the first code addresses on the stack.
static volatile LONG g_watchHits = 0;
static LONG CALLBACK WatchVeh(EXCEPTION_POINTERS* x) {
    if (x->ExceptionRecord->ExceptionCode != EXCEPTION_SINGLE_STEP || !(x->ContextRecord->Dr6 & 1)) return EXCEPTION_CONTINUE_SEARCH;
    x->ContextRecord->Dr6 = 0;
    if (InterlockedIncrement(&g_watchHits) <= 40) {
        const uint32_t* sp = (const uint32_t*)x->ContextRecord->Esp; char ra[96] = ""; int n = 0;
        __try { for (int i = 0; i < 24 && n < 4; ++i) if (sp[i] >= 0x401000 && sp[i] < 0x1E00000) { sprintf_s(ra + strlen(ra), sizeof ra - strlen(ra), " %08X", sp[i]); ++n; } } __except (1) {}
        Log("watch: write at %08X (thread %u) ra%s", x->ContextRecord->Eip, GetCurrentThreadId(), ra);
    }
    return EXCEPTION_CONTINUE_EXECUTION;
}
static void ArmAll(uintptr_t addr) {
    HANDLE s = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0); THREADENTRY32 t{ sizeof t };
    const DWORD me = GetCurrentThreadId(), pid = GetCurrentProcessId(); int n = 0;
    if (Thread32First(s, &t)) do {
        if (t.th32OwnerProcessID != pid || t.th32ThreadID == me) continue;
        HANDLE h = OpenThread(THREAD_ALL_ACCESS, FALSE, t.th32ThreadID); if (!h) continue;
        SuspendThread(h); CONTEXT c{}; c.ContextFlags = CONTEXT_DEBUG_REGISTERS;
        if (GetThreadContext(h, &c)) {
            if (addr) { c.Dr0 = addr; c.Dr7 = (c.Dr7 & ~0xF0003u) | 1u | (1u << 16) | (3u << 18); } else { c.Dr0 = 0; c.Dr7 &= ~0xF0003u; }
            if (SetThreadContext(h, &c)) ++n;
        }
        ResumeThread(h); CloseHandle(h);
    } while (Thread32Next(s, &t));
    CloseHandle(s);
    Log("watch: %s %08X on %d threads", addr ? "armed" : "off", (unsigned)addr, n);
}
// The ground's solid and some of its tiles keep the ids of the island every own map is built on (solid 74B8EBBF8), so ObjById held
// them for the session: the next own map got the last one's solid under its own drawn ground (in game 2026-12-29, Edward waist-deep).
static uint8_t* TerrObj(uint64_t id) { AcquireSRWLockExclusive(&g_loadL); uint8_t* o = (uint8_t*)OwnObj(id); ReleaseSRWLockExclusive(&g_loadL); return o; }
int OverlayTexInfo(void* p, unsigned* w, unsigned* h, unsigned* mips, unsigned* fmt, unsigned* usage);
static void ProbeLog(const char* at, void* p) {   // a pointer that is a D3D11 buffer or texture: what it is
    unsigned by, us, cpu, bind, w, h, mp, f;
    if (OverlayBufferInfo(p, &by, &us, &cpu, &bind)) { Log("  buffer at %s: %u bytes usage %u cpu %X bind %X", at, by, us, cpu, bind); return; }
    if (const int k = OverlayTexInfo(p, &w, &h, &mp, &f, &us)) Log("  %s at %s: %p %ux%u mips %u format %u usage %u", k == 1 ? "texture" : "view", at, p, w, h, mp, f, us);
}
void OverlayPaintProbe(void* const* vbs, const int* tiles, int n); void OverlayPaintDump(int sx, int sy, const char* path); void* OverlayTileVB(void* mesh);
static void TerrProbe(uint64_t id) {   // live ground/paint probe: an object's dwords, and D3D11 buffers/textures among its pointers (three levels)
    if (!id) return; uint8_t* o = TerrObj(id); Log("terrprobe %llX -> %p", id, o); if (!o) return;
    __try { for (int k = 0; k < 0x200; k += 16) Log("  +%03X %08X %08X %08X %08X", k, *(uint32_t*)(o + k), *(uint32_t*)(o + k + 4), *(uint32_t*)(o + k + 8), *(uint32_t*)(o + k + 12)); } __except (1) { Log("  (unreadable)"); }
    char at[64];
    for (int k = 0; k < 0x200; k += 4) {
        void* p1 = nullptr; __try { p1 = *(void**)(o + k); } __except (1) { break; }
        sprintf_s(at, "+%03X", k); ProbeLog(at, p1);
        if ((uintptr_t)p1 < 0x10000) continue;
        for (int j = 0; j < 0x100; j += 4) { void* p2 = nullptr; __try { p2 = *(void**)((uint8_t*)p1 + j); } __except (1) { break; }
            sprintf_s(at, "+%03X -> +%02X", k, j); ProbeLog(at, p2);
            if ((uintptr_t)p2 < 0x10000) continue;
            for (int i = 0; i < 0x40; i += 4) { void* p3 = nullptr; __try { p3 = *(void**)((uint8_t*)p2 + i); } __except (1) { break; }
                sprintf_s(at, "+%03X -> +%02X -> +%02X", k, j, i); ProbeLog(at, p3); } }
    }
}
static DWORD WINAPI WatchThread(LPVOID) {
    AddVectoredExceptionHandler(1, WatchVeh);
    char f[MAX_PATH]; sprintf_s(f, "%swatch.txt", g_work);
    for (;;) {
        Sleep(1000);
        FILE* w = nullptr; if (fopen_s(&w, f, "r") || !w) continue;
        char word[32] = ""; fscanf_s(w, "%31s", word, (unsigned)sizeof word);
        float gx = 0, gy = 0, gz = 0; const bool go = !strcmp(word, "goto") && fscanf_s(w, "%f %f %f", &gx, &gy, &gz) == 3;
        int wxn = -1; if (!strcmp(word, "wx")) fscanf_s(w, "%d", &wxn);
        if (!strcmp(word, "stroke")) { char op[24] = ""; GLine k{}; if (fscanf_s(w, "%23s %f %f %f %f %f", op, (unsigned)sizeof op, &k.x, &k.y, &k.r, &k.s, &k.level) == 6) { k.op = op; AcquireSRWLockExclusive(&g_testL); g_testStrokes.push_back(k); ReleaseSRWLockExclusive(&g_testL); } }
        if (!strcmp(word, "save")) g_wantSave = 1;
        if (!strcmp(word, "savereload")) g_wantSave = 2;
        if (!strcmp(word, "creator")) Command(L"ac4map_creator");
        if (!strcmp(word, "maps")) Command(L"ac4map_maps");
        if (!strcmp(word, "editor")) Command(L"ac4map_editor");
        if (!strcmp(word, "lib")) InterlockedExchange(&g_fakeDown, g_flow.mode == fLibrary ? bStart : bRB);
        if (!strcmp(word, "perf")) { int sec = 20; fscanf_s(w, "%d", &sec); char m[16] = ""; fscanf_s(w, "%15s", m, (unsigned)sizeof m);
            OverlayUnsync(!strcmp(m, "free")); g_perfSecs = sec; }
        char fnd[64] = ""; if (!strcmp(word, "find")) fscanf_s(w, " %63[^\r\n]", fnd, (unsigned)sizeof fnd);
        if (!strcmp(word, "type")) { char t[64] = ""; fscanf_s(w, " %63[^\r\n]", t, (unsigned)sizeof t); for (char* c = t; *c; ++c) if (*c == '|') *c = '\n'; TypeIn(t); fclose(w); DeleteFileA(f); continue; }   // test aid: as if typed ('|' = Enter)
        if (!strcmp(word, "navq")) { float q[3] = {}; AcquireSRWLockExclusive(&g_navQL); while (fscanf_s(w, "%f %f %f", &q[0], &q[1], &q[2]) == 3) g_navQ.push_back({ q[0], q[1], q[2] }); ReleaseSRWLockExclusive(&g_navQL); fclose(w); DeleteFileA(f); continue; }   // test aid: walking ground at points (main thread)
        if (!strcmp(word, "loadid")) { char h[32]; while (fscanf_s(w, "%31s", h, (unsigned)sizeof h) == 1) { LoadJob* j = new LoadJob{}; j->id = _strtoui64(h, nullptr, 16); AcquireSRWLockExclusive(&g_loadL); g_loads.push_back(j); ReleaseSRWLockExclusive(&g_loadL); } fclose(w); DeleteFileA(f); continue; }
        if (!strcmp(word, "press")) { char h[16] = {}; if (fscanf_s(w, "%15s", h, (unsigned)sizeof h) == 1) InterlockedExchange(&g_fakeDown, (LONG)strtoul(h, nullptr, 16)); fclose(w); DeleteFileA(f); continue; }
        if (!strcmp(word, "spawnid")) { char h[32]; AcquireSRWLockExclusive(&g_loadL); while (fscanf_s(w, "%31s", h, (unsigned)sizeof h) == 1) g_spawnIds.push_back(_strtoui64(h, nullptr, 16)); ReleaseSRWLockExclusive(&g_loadL); fclose(w); DeleteFileA(f); continue; }
        if (!strcmp(word, "livelife")) { int on = 1; fscanf_s(w, "%d", &on); InterlockedExchange(&g_lifeOn, on); Log("life: %s", on ? "on" : "off"); }
        if (!strcmp(word, "openforge")) { char h[64]; AcquireSRWLockExclusive(&g_loadL); while (fscanf_s(w, "%63s", h, (unsigned)sizeof h) == 1) g_forgeOpen.push_back(h); ReleaseSRWLockExclusive(&g_loadL); fclose(w); DeleteFileA(f); continue; }
        if (!strcmp(word, "loadin")) { int g = 0; char h[32]; if (fscanf_s(w, "%d", &g) == 1) { AcquireSRWLockExclusive(&g_loadL); while (fscanf_s(w, "%31s", h, (unsigned)sizeof h) == 1) { DirectLoad* d = new DirectLoad{}; d->id = _strtoui64(h, nullptr, 16); d->group = g; g_dloads.push_back(d); } ReleaseSRWLockExclusive(&g_loadL); } fclose(w); DeleteFileA(f); continue; }
        if (!strcmp(word, "ents")) { for (int i = 0; i < g_ed.nPlaced; ++i) { const PlacedRec& r = g_ed.placed[i]; if (!r.ent) continue; EntInfo(i, r.label.c_str(), r.ent); } fclose(w); DeleteFileA(f); continue; }
        if (!strcmp(word, "objid")) { char h[32]; while (fscanf_s(w, "%31s", h, (unsigned)sizeof h) == 1) { const uint64_t id = _strtoui64(h, nullptr, 16); AcquireSRWLockExclusive(&g_loadL); void* o = ObjById(id); ReleaseSRWLockExclusive(&g_loadL); Log("objid %llX: %p", id, o); } fclose(w); DeleteFileA(f); continue; }
        if (!strcmp(word, "lppass")) { fclose(w); DeleteFileA(f); extern volatile LONG g_lpPass; InterlockedExchange(&g_lpPass, 1); continue; }
        if (!strcmp(word, "lpdump")) { int sx = 0, sy = 0; fscanf_s(w, "%d %d", &sx, &sy); fclose(w); DeleteFileA(f); char p[MAX_PATH]; sprintf_s(p, "%slpdump.bin", g_work); OverlayPaintDump(sx, sy, p); continue; }
        if (!strcmp(word, "paintprobe")) { fclose(w); DeleteFileA(f);   // the ground tiles loaded now: their vertex buffers, for the draw watch
            std::vector<void*> vb; std::vector<int> ti; for (size_t i = 0; i < g_liveTiles.size(); ++i) { uint8_t* m = TerrObj(g_liveTiles[i].mesh); if (!m) continue; void* b = OverlayTileVB(m); if (b) { vb.push_back(b); ti.push_back((int)i); }
                if (vb.size() <= 400 && b) Log("paintprobe: tile %d (%.0f %.0f, %.0f m) buffer %p", (int)i, g_liveTiles[i].p[0], g_liveTiles[i].p[1], g_liveTiles[i].size, b); }
            OverlayPaintProbe(vb.data(), ti.data(), (int)vb.size()); continue; }
        if (!strcmp(word, "terrprobe")) { char h1[32] = "", h2[32] = ""; fscanf_s(w, "%31s %31s", h1, (unsigned)sizeof h1, h2, (unsigned)sizeof h2); TerrProbe(_strtoui64(h1, nullptr, 16)); TerrProbe(_strtoui64(h2, nullptr, 16)); fclose(w); DeleteFileA(f); continue; }
        if (!strcmp(word, "fogdump")) { FogDump(); fclose(w); DeleteFileA(f); continue; }
        if (!strcmp(word, "fogset")) { unsigned o = 0; float v = 0; if (fscanf_s(w, "%x %f", &o, &v) == 2 && o < 256 && !(o & 3)) { g_fogPoke[o / 4] = v; g_fogPokeOn[o / 4] = true; } else if (o < 256) g_fogPokeOn[o / 4] = false; Log("fogset %X %g", o, v); fclose(w); DeleteFileA(f); continue; }
        if (!strcmp(word, "fogoff")) { memset(g_fogPokeOn, 0, sizeof g_fogPokeOn); fclose(w); DeleteFileA(f); continue; }
        if (!strcmp(word, "fog")) { float m = 0; fscanf_s(w, "%f", &m); g_fogMul = m; void* wd = ((void*(__cdecl*)())0x54D4D0)(); if (wd) FogLog(wd); fclose(w); DeleteFileA(f); continue; }   // test aid: fog distance multiplier
        if (!strcmp(word, "probe")) { g_probeWant = 1; fclose(w); DeleteFileA(f); continue; }
        if (!strcmp(word, "hour")) { float h = -1; fscanf_s(w, "%f", &h); g_holdHour = h < 0 ? -1 : (LONG)(h * 100); fclose(w); DeleteFileA(f); continue; }   // test aid: hold the clock
        float lx = 0, ly = 0, lz = 0; const bool look = !strcmp(word, "lookat") && fscanf_s(w, "%f %f %f", &lx, &ly, &lz) == 3;
        if (look && g_cam.init) {   // test aid: turn the editor camera to face a spot
            float v[3] = { 0, 0, 0 }, f0[3]; v[g_cam.fwdAxis] = g_cam.fwdSign; QRot(g_cam.base, v, f0);
            const float dx = lx - g_cam.pos[0], dy = ly - g_cam.pos[1], dz = lz - g_cam.pos[2];
            g_cam.yaw = atan2f(dy, dx) - atan2f(f0[1], f0[0]); g_cam.pitch = atan2f(dz, sqrtf(dx * dx + dy * dy));
            Log("lookat %.1f %.1f %.1f", lx, ly, lz); fclose(w); DeleteFileA(f); continue;
        }
        fclose(w); DeleteFileA(f);
        if (fnd[0]) { EnterCriticalSection(&g_viewCs); strcpy_s(g_find, fnd); LeaveCriticalSection(&g_viewCs); continue; }   // test aid: pick an item by name
        if (wxn >= 0) { g_wantPreset = wxn; continue; }   // test aid: weather preset N, applied on the next editor frame
        if (go) { g_cam.pos[0] = gx; g_cam.pos[1] = gy; g_cam.pos[2] = gz; Log("goto %.1f %.1f %.1f", gx, gy, gz); continue; }   // test aid: editor camera to a spot
        if (!strcmp(word, "cam")) { Command(L"ac4map_freecam"); continue; }
        if (!strcmp(word, "shot")) { char sp[MAX_PATH]; sprintf_s(sp, "%sshot.bmp", g_work); OverlayShot(sp); continue; }
        if (!strcmp(word, "cleanshot")) { char sp[MAX_PATH]; sprintf_s(sp, "%sshot.bmp", g_work); OverlayCleanShot(sp); continue; }   // test aid: no panel (people pictures)
        char* wend = nullptr; unsigned a = strtoul(word, &wend, 16);
        if (!a || !wend || *wend) continue;   // only a whole hex word arms the watch ("creator" once armed 0xC and crashed)
        g_watchHits = 0; ArmAll(a); for (int i = 0; i < 30; ++i) { Sleep(100); ArmAll(a); } ArmAll(0);
        Log("watch: %ld hits", g_watchHits);
    }
}

BOOL APIENTRY DllMain(HMODULE h, DWORD r, LPVOID) {
    if (r == DLL_PROCESS_DETACH) {   // the other threads are gone by now, perhaps in the middle of a write: only if both locks are free
        if (g_logQ && TryAcquireSRWLockExclusive(&g_logFileL)) { ReleaseSRWLockExclusive(&g_logFileL); if (TryAcquireSRWLockExclusive(&g_logL)) { ReleaseSRWLockExclusive(&g_logL); LogFlush(); } }
        return TRUE;
    }
    if (r != DLL_PROCESS_ATTACH) return TRUE;
    DisableThreadLibraryCalls(h);
    char dir[MAX_PATH]; GetModuleFileNameA(h, dir, MAX_PATH);
    if (char* s = strrchr(dir, '\\')) s[1] = 0;
    sprintf_s(g_log, "%sAC4MapCreator.log", dir);
    { WIN32_FILE_ATTRIBUTE_DATA a{}; if (GetFileAttributesExA(g_log, GetFileExInfoStandard, &a) && a.nFileSizeLow > 4u << 20) { char o[MAX_PATH]; sprintf_s(o, "%s.old", g_log); MoveFileExA(g_log, o, MOVEFILE_REPLACE_EXISTING); } }   // it only ever grew (18 MB in two days)
    LogStart(); Log("---- AC4MapCreator loaded (%s %s)", __DATE__, __TIME__);
    char game[MAX_PATH]; GetModuleFileNameA(nullptr, game, MAX_PATH);
    if (char* s = strrchr(game, '\\')) s[1] = 0;
    sprintf_s(g_work, "%sMapCreator\\", game); CreateDirectoryA(g_work, nullptr);
    static const uint8_t pro[] = {0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x7C};
    if (!Detour(kMenuCmd, pro, sizeof pro, (void*)&MenuCmdHook, (void**)&g_menuCmdOrig)) { Log("menu command handler 0x803E50 differs - off"); return TRUE; }
    Log("menu commands hooked");
    static const uint8_t camPro[] = {0x53, 0x8B, 0xDC, 0x83, 0xEC, 0x08};
    Log("main thread %u", GetCurrentThreadId());
    if (Detour(kCamShake, camPro, sizeof camPro, (void*)&CamShakeHook, (void**)&g_camShakeOrig)) Log("render camera hooked"); else Log("render camera 0x40C1E0 differs - editor camera off");
    (void)&RemoveHook;   // debug only (logs who removes a placed copy): Detour(0x5A8AC0, {55 8B EC 8B 45 0C}, RemoveHook, &g_removeOrig)
    FindXInput();
    InitializeCriticalSection(&g_viewCs);
    MigrateProjects();
    try {   // which own map this run has: the one asked for in My maps takes its place before the game reads the Mods folder
        g_maps.root = std::filesystem::path(g_work).parent_path(); g_maps.mod = std::filesystem::path(game) / "Mods" / "MapCreatorMap"; g_maps.log = [](const std::string& t) { Log("%s", t.c_str()); };
        const std::string in = g_maps.start(); if (!in.empty()) g_loaded = in; Log("maps: %s is in the game", in.empty() ? "none" : in.c_str());
        g_startSig = StartSig(g_loaded);
    } catch (...) { Log("maps: the folder could not be read"); }
    { char c[MAX_PATH], e[MAX_PATH]; sprintf_s(c, "%smaps\\%s\\", g_work, g_loaded.c_str()); sprintf_s(e, "%smaps\\editor\\CaribbeanSea\\", g_work); InstallSavedMap(c, "MapCreatorMap"); InstallSavedMap(e, "MapEditorWorld"); }
    UseApp(1); LoadMapSettings(); LoadResume();
    { char f[MAX_PATH]; sprintf_s(f, "%snoswap.txt", g_work); g_swapOff = GetFileAttributesA(f) != INVALID_FILE_ATTRIBUTES; }
    { char pd[MAX_PATH]; sprintf_s(pd, "%spics\\", g_work); OverlayPicDir(pd); }
    { static const char* n[sizeof kSurfaces / sizeof *kSurfaces]; int k = 0; for (auto& sf : kSurfaces) n[k++] = sf.kind; OverlayLookNames(n, k); }
    OverlayStart();
    CreateThread(nullptr, 0, Watch, nullptr, 0, nullptr);
    CreateThread(nullptr, 0, WatchThread, nullptr, 0, nullptr);
    return TRUE;
}
