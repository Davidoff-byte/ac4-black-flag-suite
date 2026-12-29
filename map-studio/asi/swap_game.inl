// Another own map, or this one as just saved, without starting the game again (included by ac4mapcreator.cpp before maps_game.inl).
//
// Every own map is built for the same free world (same world id, same arrival point, same mod name), so to the game two maps are
// the same place with other files. While Edward is anywhere else that world is not in memory, and only its archive is open:
//   the game's list of open archives, *0x04DD9268: entries +0xA0 (u16 count +0xA6); entry +4 number, +8 archive object
//   archive object: +0x30 its table (0: closed), +0x34 file name, +0x2D0 folder
//   sub_A3EF40 thiscall()                    closes the file and drops the table
//   sub_A3F020 thiscall(name, 1, 0, 0)       opens it again in the same object (the loading thread does this after a disc error)
// (IDA, AC4BFSP.exe, 2026-12-28.) Between the two the files change places on disk (maps.h start), as they do at a start of the game.
// The object and its number stay, so everything that points at the archive, Community Patches' list of mods too, stays right.
// Not renewed until the game starts again: the map's name on the game's own map screen (read once, at the start).
static void* ArchiveOf(const char* file) {
    __try {
        const uint32_t m = *(uint32_t*)0x04DD9268; if (!m) return nullptr; const uint32_t a = *(uint32_t*)(m + 0xA0); const int n = *(uint16_t*)(m + 0xA6);
        for (int i = 0; a && i < n; ++i) { const uint32_t e = ((uint32_t*)(uintptr_t)a)[i], b = e ? *(uint32_t*)(e + 8) : 0; if (b && !_stricmp((const char*)(uintptr_t)(b + 0x34), file)) return (void*)(uintptr_t)b; }
    } __except (1) {}
    return nullptr;
}
static bool ArchiveIsOpen(void* b) { __try { return *(uint32_t*)((uintptr_t)b + 0x30) != 0; } __except (1) { return false; } }
static bool ArchiveClose(void* b) { __try { ((int(__thiscall*)(void*))0x00A3EF40)(b); return true; } __except (ExAt(GetExceptionInformation())) { return false; } }
static bool ArchiveOpen(void* b, const char* file) { __try { return ((char(__thiscall*)(void*, const char*, char, int, int))0x00A3F020)(b, file, 1, 0, 0) != 0; } __except (ExAt(GetExceptionInformation())) { return false; } }
static int LoadsWaiting() { __try { const uint32_t t = *(uint32_t*)0x04DD98E0; return t ? *(int*)(t + 432) : 0; } __except (1) { return 1; } }   // the loading thread's open tasks (sub_A26F70)
// The live copies this plug-in kept (KeepAlive): let go once their world is gone, they hold pictures and shapes of the own map.
static void DropKept() {
    int n = 0; for (auto& k : g_kept) { __try { int* hc = k.first; if ((void*)(uintptr_t)hc[0] != k.second) continue; if ((InterlockedDecrement((volatile LONG*)&hc[2]) & 0xFFFFFF) == 0) ((void(__thiscall*)(void*, void*))0x00A0C160)((void*)0x04DD5FA0, hc); ++n; } __except (1) { Log("swap: a kept copy %p could not be let go", k.second); } }
    g_kept.clear(); if (n) Log("swap: %d live copies let go", n);
}
static std::string g_startSig;   // what the game read at its start: StartSig of the map it started with
// Always in memory, whatever the map: what the map's start-up entry brings (measured at the start of the game, before any visit).
static bool AlwaysThere(uint32_t hi, uint32_t lo) { const uint32_t k = lo & 0xFFFF; return hi == 0x2C ? k == 1 || k == 0xE001 || k == 0xE002 || k == 0xE012 || k == 0xE014 : hi == 0x2D && k >= 0xF003 && k <= 0xF005; }
// How many of the own map's objects the game still holds: its object table 0x04DD5FA0 (+0x98 pages of 12 bytes, u16 count +0x9E;
// a page 0x4000 cells of 20 bytes: +0 object, +8 flags (0x4000000 free), +0xC id; IDA sub_A0BBF0, sub_A08810). In game 2026-12-28 the new
// map opened while the old one's were still being thrown away, and the loader got an old one under a new one's id (crash at 0094810A).
static int OldObjects(char* first, size_t cap) {
    int n = 0; if (cap) first[0] = 0; const bool quests = g_startSig != "none";   // those stay as long as the game runs (SwapFits: the next map has the same)
    __try {
        const uintptr_t m = 0x04DD5FA0; const uintptr_t pages = *(uint32_t*)(m + 0x98); const int k = *(uint16_t*)(m + 0x9E);
        for (int p = 0; pages && p < k; ++p) { const uint8_t* c = *(const uint8_t**)(pages + 12 * p); const uint32_t cnt = *(uint32_t*)(pages + 12 * p + 4);
            for (uint32_t i = 0; c && i < cnt; ++i, c += 20) { const uint32_t hi = *(const uint32_t*)(c + 16); const uint32_t lo = *(const uint32_t*)(c + 12); if (hi < 0x2A || hi > 0x2F || lo >> 16 != 0x20B3 || AlwaysThere(hi, lo) || (quests && (hi == 0x2C || hi == 0x2E)) || !*(const uint32_t*)c || (*(const uint32_t*)(c + 8) & 0x4000000)) continue;
                if (n < 6 && cap) { const size_t l = strlen(first); sprintf_s(first + l, cap - l, " %X%08X(%d)", hi, *(const uint32_t*)(c + 12), *(const uint32_t*)(c + 8) & 0xFFFFFF); }
                ++n; } }
    } __except (1) { return -1; }
    return n;
}
// What stays for good: pictures of the own map that the game's own materials use. The builder keeps those materials' ids, so the
// Caribbean asks for the same ones and holds on to them (43 of them in game 2026-12-28, held by materials like 7E0F08C92). They keep
// their object and get another id, so that the next map's files with those ids load as new ones. The id of such an object is in its
// cell (+0xC) and in the table id -> cell at 0x04DD5FA0 +0xA4, under the lock at +0x7C: sub_A1DC40(lo, hi, heap) takes one out,
// sub_A097D0(lo, hi, cell, heap) puts one in, the way sub_A08710 and sub_A0BBF0 do.
static int RetireOld() {
    static uint32_t gen = 0x0100; const uintptr_t m = 0x04DD5FA0; int n = 0; ++gen;   // the middle of the id: a number no mod of the game's list has
    void* const lock = (void*)(m + 0x7C); void* const table = (void*)(m + 0xA4); const uint32_t heap = *(uint32_t*)0x04DD5EF8;
    ((int(__thiscall*)(void*))0x00D587F0)(lock);
    __try {
        const uintptr_t pages = *(uint32_t*)(m + 0x98); const int k = *(uint16_t*)(m + 0x9E);
        for (int p = 0; pages && p < k; ++p) { uint8_t* c = *(uint8_t**)(pages + 12 * p); const uint32_t cnt = *(uint32_t*)(pages + 12 * p + 4);
            for (uint32_t i = 0; c && i < cnt; ++i, c += 20) { const uint32_t lo = *(uint32_t*)(c + 12), hi = *(uint32_t*)(c + 16);
                if (hi != 0x2B || lo >> 16 != 0x20B3 || !*(uint32_t*)c || (*(uint32_t*)(c + 8) & 0x4000000)) continue;
                const uint32_t nw = gen << 16 | (lo & 0xFFFF);
                if (!((char(__thiscall*)(void*, uint32_t, uint32_t, uint32_t))0x00A1DC40)(table, lo, hi, heap)) continue;   // not in the table: leave it
                *(uint32_t*)(c + 12) = nw; ((int(__thiscall*)(void*, uint32_t, uint32_t, void*, uint32_t))0x00A097D0)(table, nw, hi, c, heap); ++n; } }
    } __except (ExAt(GetExceptionInformation())) { n = -1; }
    ((int(__thiscall*)(void*))0x00AC6580)(lock);
    return n;
}
static int g_swap, g_swapLeft; static bool g_swapFreed; static DWORD g_swapLook, g_swapGone, g_swapStill; static std::string g_swapTo; static bool g_swapEdit, g_swapCam; static DWORD g_swapAt, g_swapQuiet;   // g_swap: 0 none, 1 first back to the game's own map, 2 on its way
static bool g_swapOff;   // MapCreator\noswap.txt, or a swap that went wrong: the game restarts to change maps, as before
// Quests, quest items and the time of day (a quest too) sit in files the game reads once, when it starts. Between maps that differ
// there only a restart helps: the old ones would go on and the new ones never come. In game 2026-12-29: Big island with a time of
// day set while the game ran, the five quest objects 2E... stayed, and after 25 s the game restarted. The builder writes a number
// for them into build.log ("at start: <number>" or none); for an older build the edits say whether there are any.
static std::string StartSig(const std::string& id) {
    char f[MAX_PATH]; sprintf_s(f, "%smaps\\%s\\build.log", g_work, id.c_str()); std::string t = ReadAll(f); const size_t a = t.find("at start: ");
    if (a != std::string::npos) { const size_t b = t.find_first_of("\r\n", a); return t.substr(a + 10, b == std::string::npos ? b : b - a - 10); }
    sprintf_s(f, "%smaps\\%s\\edits.json", g_work, id.c_str()); t = ReadAll(f); if (t.empty()) return "unknown " + id;
    for (const char* k : { "\"missions\":[{", "\"sky\":{\"", "\"quest\":{", "\"goals\":[{" }) if (t.find(k) != std::string::npos) return "unknown " + id;
    return "none";
}
static bool SwapCan() { return !g_swapOff && ArchiveOf(MapStore::kForge) != nullptr; }
static void SwapFail(const char* why) { Log("swap: %s - the game restarts instead", why); g_swap = 0; g_swapOff = true; ReloadNow(g_swapEdit ? 4 : 3); }
static bool SwapFits(const std::string& id, bool now = false) {   // My maps asks every frame: a second old is good enough there
    if (!SwapCan()) return false; struct Seen { DWORD at; bool fits; }; static std::unordered_map<std::string, Seen> seen; const DWORD t = GetTickCount();
    auto it = seen.find(id); if (!now && it != seen.end() && t - it->second.at < 1000) return it->second.fits;
    const std::string s = StartSig(id); const bool fits = s == g_startSig && s.compare(0, 7, "unknown"); seen[id] = { t, fits }; return fits; }
static bool SwapFiles() {   // game thread, Edward elsewhere, nothing loading
    void* b = ArchiveOf(MapStore::kForge); if (!b) { SwapFail("the archive is not in the game's list"); return false; }
    LARGE_INTEGER q0, q1, f; QueryPerformanceFrequency(&f); QueryPerformanceCounter(&q0);
    const std::string was = g_loaded;
    if (ArchiveIsOpen(b) && !ArchiveClose(b)) { Log("swap: close fault %08X at %08X", g_exCode, g_exAt); SwapFail("the old map could not be closed"); return false; }
    std::string in; try { in = g_maps.start(); } catch (...) {}
    if (!in.empty()) g_loaded = in;
    if (g_app == 1) UseApp(1);   // the editor was not opened yet, so nothing was reset: its folder is the new map's from here (in game 2026-12-28 it showed the old map's edits on the new one)
    { char c[MAX_PATH]; sprintf_s(c, "%smaps\\%s\\", g_work, g_loaded.c_str()); InstallSavedMap(c, "MapCreatorMap"); }
    const bool open = ArchiveOpen(b, MapStore::kForge) && ArchiveIsOpen(b); QueryPerformanceCounter(&q1);
    Log("swap: %s -> %s, %s, %.0f ms", was.c_str(), g_loaded.c_str(), open ? "open" : "NOT open", (q1.QuadPart - q0.QuadPart) * 1000.0 / f.QuadPart);
    if (!open) { SwapFail("the new map could not be opened"); return false; }
    // everything read from the map's own files at the start
    if (g_liveSolid && PeekObj(g_liveSolid)) Log("swap: the old map's solid ground %llX is STILL in memory", g_liveSolid);
    g_liveRead = false; g_liveSolid = 0; g_liveTall = false; g_liveTiles.clear(); g_lpSx.clear(); g_lpSy.clear(); g_lpKinds.clear(); LiveForget(); g_liveFailed.clear();
    for (auto& i : g_inst) { i.set = MapSettings{}; i.edge.clear(); } { const MapSettings keep = g_set; LoadMapSettings(); g_set = keep; }
    if (g_runPl[1] >= 0) { g_runPl[1] = -1; g_runGr[1] = -1; }   // what the running game's copy of the map holds: known again from its files
    return g_loaded == g_swapTo;
}
static void SwapTick(DWORD now) {
    if (!g_swap) return;
    void* w = ((void*(__cdecl*)())0x54D4D0)(); const bool there = w && WorldId(w) && !OwnWorld(w) && ((void*(__thiscall*)(void*))0x70E810)(w);
    if (now - g_swapAt > 180000) { SwapFail("it took too long"); return; }
    void* e = there ? FindOwnMapEntry() : nullptr; const bool gone = e && !HObj(*(uint32_t*)((uintptr_t)e + 0xC));   // the own world is out of memory
    if (!there || !gone || LoadsWaiting() || !g_dloads.empty() || g_saveState == 1 || g_plSaving >= 0) { g_swapQuiet = 0; return; }
    if (!g_swapFreed) {   // the lists of the map he left go first: the next own world has the same id and may even get the same address (SameSession)
        if (g_app == 1 && (g_booted || g_ed.libBuilt)) { if (!ResetSession()) { SwapFail("a save is still running"); return; } } else FlushFiles(true);
        DropKept(); g_swapFreed = true; g_swapLeft = -2; g_swapGone = now; }
    if (now - g_swapLook < 500) return; g_swapLook = now;
    { char ids[200]; const int n = OldObjects(ids, sizeof ids); if (n != g_swapLeft) { g_swapLeft = n; g_swapStill = now; Log("swap: %d objects of the old map still in memory%s", n, ids); } if (n) { g_swapQuiet = 0;
            if (n > 0 && now - g_swapStill > 4000) { const int r = RetireOld(); Log("swap: %d of them are used by the game's own materials and keep them under another id", r); if (r < 0) { SwapFail("the old map's pictures could not be set aside"); return; } g_swapStill = now; }
            if (now - g_swapGone > 25000) SwapFail("the old map does not leave memory"); return; } }
    if (!g_swapQuiet) { g_swapQuiet = now | 1; return; }
    if (now - g_swapQuiet < (g_swap == 1 ? 6000u : 700u)) return;   // just arrived: the old world's last pieces are still being thrown away
    g_swap = 0; if (!SwapFiles()) { if (!g_swapOff) Notice("THAT MAP COULD NOT BE OPENED. SEE MY MAPS"); return; }
    if (g_swapCam) { g_swapCam = false; g_resumeCamOn = true; }
    g_wantAt = now - 2000; InterlockedExchange(&g_wantApp, g_swapEdit ? 1 : 3);
}
// To another map (or this one with its last save). The editor and My maps are closed by whoever calls.
static bool SwapStart(const std::string& id, bool edit, bool cam) {
    FlushFiles(true); if (!g_maps.want(id)) return false;
    void* w = ((void*(__cdecl*)())0x54D4D0)(); const bool own = w && OwnWorld(w);
    g_swapTo = id; g_swapEdit = edit; g_swapCam = cam; g_swapAt = GetTickCount(); g_swapQuiet = 0; g_swapFreed = false; g_swap = own ? 1 : 2;
    if (cam) { memcpy(g_resumeCam, g_cam.pos, 12); g_resumeCam[3] = g_cam.yaw; g_resumeCam[4] = g_cam.pitch; }
    InterlockedExchange(&g_cam.on, 0); Log("swap: to %s%s", id.c_str(), own ? ", by way of the game's own map" : "");
    Notice(own ? "OPENING YOUR MAP: BY WAY OF THE CARIBBEAN, NO RESTART" : "OPENING YOUR MAP");
    if (own) { g_wantAt = GetTickCount() - 1200; InterlockedExchange(&g_wantApp, 2); }
    return true;
}
