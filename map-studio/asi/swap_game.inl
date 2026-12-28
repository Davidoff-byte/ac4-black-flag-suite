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
// What this plug-in holds of the own map's objects (ObjById): let go, or the new map would get the old one's.
static void DropOwnRefs() {
    int n = 0; for (auto it = g_refs.begin(); it != g_refs.end();) {
        const uint32_t space = (uint32_t)(it->first >> 32); if (space < 0x2A || space > 0x2F) { ++it; continue; }   // crates/ac4map ids.rs: what the builder makes
        __try { int* hc = it->second; if ((InterlockedDecrement((volatile LONG*)&hc[2]) & 0xFFFFFF) == 0) ((void(__thiscall*)(void*, void*))0x00A0C160)((void*)0x04DD5FA0, hc); } __except (1) { Log("swap: a reference to %llX could not be dropped", (unsigned long long)it->first); }
        it = g_refs.erase(it); ++n; }
    if (n) Log("swap: %d references to the old map dropped", n);
}
static int g_swap; static std::string g_swapTo; static bool g_swapEdit, g_swapCam; static DWORD g_swapAt, g_swapQuiet;   // g_swap: 0 none, 1 first back to the game's own map, 2 on its way
static bool g_swapOff;   // MapCreator\noswap.txt, or a swap that went wrong: the game restarts to change maps, as before
static bool SwapCan() { return !g_swapOff && ArchiveOf(MapStore::kForge) != nullptr; }
static void SwapFail(const char* why) { Log("swap: %s - the game restarts instead", why); g_swap = 0; g_swapOff = true; ReloadNow(g_swapEdit ? 4 : 3); }
static bool SwapFiles() {   // game thread, Edward elsewhere, nothing loading
    void* b = ArchiveOf(MapStore::kForge); if (!b) { SwapFail("the archive is not in the game's list"); return false; }
    LARGE_INTEGER q0, q1, f; QueryPerformanceFrequency(&f); QueryPerformanceCounter(&q0);
    const std::string was = g_loaded;
    // the lists of the map he left go first: the next own world has the same id and may even get the same address (SameSession)
    if (g_app == 1 && (g_booted || g_ed.libBuilt)) { if (!ResetSession()) { SwapFail("a save is still running"); return false; } } else FlushFiles(true);
    DropOwnRefs();
    if (ArchiveIsOpen(b) && !ArchiveClose(b)) { Log("swap: close fault %08X at %08X", g_exCode, g_exAt); SwapFail("the old map could not be closed"); return false; }
    std::string in; try { in = g_maps.start(); } catch (...) {}
    if (!in.empty()) g_loaded = in;
    { char c[MAX_PATH]; sprintf_s(c, "%smaps\\%s\\", g_work, g_loaded.c_str()); InstallSavedMap(c, "MapCreatorMap"); }
    const bool open = ArchiveOpen(b, MapStore::kForge) && ArchiveIsOpen(b); QueryPerformanceCounter(&q1);
    Log("swap: %s -> %s, %s, %.0f ms", was.c_str(), g_loaded.c_str(), open ? "open" : "NOT open", (q1.QuadPart - q0.QuadPart) * 1000.0 / f.QuadPart);
    if (!open) { SwapFail("the new map could not be opened"); return false; }
    // everything read from the map's own files at the start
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
    g_swapTo = id; g_swapEdit = edit; g_swapCam = cam; g_swapAt = GetTickCount(); g_swapQuiet = 0; g_swap = own ? 1 : 2;
    if (cam) { memcpy(g_resumeCam, g_cam.pos, 12); g_resumeCam[3] = g_cam.yaw; g_resumeCam[4] = g_cam.pitch; }
    InterlockedExchange(&g_cam.on, 0); Log("swap: to %s%s", id.c_str(), own ? ", by way of the game's own map" : "");
    Notice(own ? "OPENING YOUR MAP: BY WAY OF THE CARIBBEAN, NO RESTART" : "OPENING YOUR MAP");
    if (own) { g_wantAt = GetTickCount() - 1200; InterlockedExchange(&g_wantApp, 2); }
    return true;
}
