// "My maps": the one screen that goes between the game's own map and the maps made here (the store: maps.h). Opened from the
// pause menu in any world, or from the editor's menu. Included after ReloadNow, before AppTick; runs instead of the editor's frame.
//   A on a map: Edward goes there to play. X: the same, with the editor open. Y: rename, copy, share, delete.
// The Caribbean and the loaded own map are a fast travel apart. Another own map needs the game to start again (maps.h).
enum MapsPage { mpList, mpNew, mpMore, mpBin, mpOld, mpFriend, mpPages };
enum MapsRow { mrMain, mrMap, mrNew, mrBin, mrKind, mrPlay, mrEdit, mrRename, mrCopy, mrSend, mrDelete, mrBack, mrOlder, mrVersion, mrFriends, mrShared };
struct MapsRowRec { int what; std::string id; int n; RowView v; };
static Flow g_mapsFlow; static int g_mpPage, g_mpAt[mpPages]; static std::string g_mpId, g_mpText; static bool g_mpTyping;
static std::vector<MapCard> g_mpCards, g_mpGone; static std::vector<MapsRowRec> g_mpRows; static std::vector<MapDot> g_mpDots; static std::string g_mpDotsOf;

// ---- building a map that nobody has open (a new one without a template, or one brought back)
static volatile LONG g_makeState; static std::string g_makeId, g_makeKind;   // 0 none, 1 at work, 2 done, 3 failed; the names stand still while it is 1
static DWORD WINAPI MakeThread(LPVOID) {
    char dir[MAX_PATH], js[MAX_PATH], logf[MAX_PATH], made[MAX_PATH], ready[MAX_PATH], game[MAX_PATH], cmd[2048], forge[128] = "";
    sprintf_s(dir, "%smaps\\%s\\", g_work, g_makeId.c_str()); sprintf_s(js, "%sedits.json", dir); sprintf_s(logf, "%sbuild.log", dir);
    strcpy_s(game, g_work); game[strlen(game) - strlen("MapCreator\\")] = 0;
    char f[MAX_PATH]; sprintf_s(f, "%sown.txt", dir); const std::string own = ReadAll(f); if (!OwnFileOk(own)) { Log("maps: %s has a damaged own.txt", g_makeId.c_str()); g_makeState = 3; return 0; }
    strncpy_s(forge, own.substr(0, own.find_first_of("\r\n")).c_str(), _TRUNCATE);
    for (auto d : { "build", "build\\new", "build\\new\\Mods", "build\\Mods" }) { sprintf_s(f, "%s%s", dir, d); CreateDirectoryA(f, nullptr); }
    sprintf_s(made, "%sbuild\\new\\Mods\\MapCreatorMap", dir); sprintf_s(ready, "%sbuild\\Mods\\MapCreatorMap", dir); WipeDir(made);
    sprintf_s(cmd, "\"%sac4map.exe\" build-mod \"%s%s\" \"%s\" MapCreatorMap \"%sbuild\\new\"", g_work, game, forge, js, dir);
    const DWORD t0 = GetTickCount(); const DWORD code = RunBuilder(cmd, logf, 900000); Log("maps: %s built, exit %lu, %lu s", g_makeId.c_str(), code, (GetTickCount() - t0) / 1000);
    if (code == 0) LiveTilesOf(made, "MapCreatorMap");
    WipeDir(ready);
    if (code != 0 || !MoveFileExA(made, ready, 0)) { if (!code) Log("maps: %s not put in place (%lu)", ready, GetLastError()); g_makeState = 3; return 0; }
    for (auto& k : kMapKinds) if (g_makeKind == k.key) { char td[MAX_PATH]; sprintf_s(td, "%stemplates", g_work); CreateDirectoryA(td, nullptr); g_maps.keepTemplate(k, g_makeId); }
    g_makeState = 2; return 0;
}
static bool MakeMap(const std::string& id, const std::string& kind) {
    if (g_makeState == 1 || g_saveState == 1) { Toast(true, "One map at a time: another one is being built"); return false; }
    g_makeId = id; g_makeKind = kind; g_makeState = 1;
    if (HANDLE th = CreateThread(nullptr, 0, MakeThread, nullptr, 0, nullptr)) { CloseHandle(th); return true; }
    g_makeState = 3; return false;
}

// ---- the lists
static bool HereOwn() { void* w = ((void*(__cdecl*)())0x54D4D0)(); return w && OwnWorld(w); }
static const MapCard* CardOf(const std::string& id) { for (auto& c : g_mpCards) if (c.id == id) return &c; return nullptr; }
static std::string MapState(const MapCard& c) {
    if (g_makeState == 1 && g_makeId == c.id) return "Being built, about a minute. You can play on";
    if (!c.built) return g_makeState == 3 && g_makeId == c.id ? "Could not be built. Press A to try again" : "Not built yet. Press A to build it";
    if (c.stuck && !g_onTheWay && !(c.loaded && HereOwn())) return "Did not open last time. Y: older versions";
    const std::string s = !c.loaded ? (SwapFits(c.id) ? "Ready. Opens without a restart" : "Ready. The game restarts to open it") : HereOwn() ? "You are here" : "Ready. You go straight there";
    return c.pending ? s + (SwapFits(c.id) ? ". Your last save comes in when you go there" : ". Your last save comes in with a restart") : s;
}
static MapsRowRec& MapsAdd(int what, const std::string& id, const std::string& label, const std::string& sub = "", int n = 0) {
    MapsRowRec r{ what, id, n, {} }; strncpy_s(r.v.label, label.c_str(), _TRUNCATE); strncpy_s(r.v.value, sub.c_str(), _TRUNCATE); g_mpRows.push_back(r); return g_mpRows.back();
}
static void MapsRead() { FlushFiles(true); if (HereOwn()) g_maps.arrived(g_loaded); g_mpCards = g_maps.list(); g_mpGone = g_maps.deleted(); g_mpDotsOf = "?"; }
static void MapsRows() {
    g_mpRows.clear(); const bool own = HereOwn();
    switch (g_mpPage) {
    case mpList:
        MapsAdd(mrMain, "", "Caribbean Sea", own ? "The game's own map" : "The game's own map. You are here").v.set = !own;   // set: Edward is there
        for (auto& c : g_mpCards) MapsAdd(mrMap, c.id, g_mpTyping && c.id == g_mpId ? g_mpText + "_" : c.title, MapState(c)).v.set = c.loaded && own;
        MapsAdd(mrNew, "", "New map", "Pick how it starts").v.more = true;
        { const size_t n = g_maps.shared().size(); char t[64]; if (n) sprintf_s(t, "%u in the folder MapCreator\\shared", (unsigned)n); else strcpy_s(t, "Put the file in the folder MapCreator\\shared"); MapsAdd(mrFriends, "", "Maps from friends", t).v.more = true; }
        if (!g_mpGone.empty()) { char t[48]; sprintf_s(t, "%u can be brought back", (unsigned)g_mpGone.size()); MapsAdd(mrBin, "", "Deleted maps", t).v.more = true; } break;
    case mpNew: { int n = 0; for (auto& k : kMapKinds) MapsAdd(mrKind, "", k.name, "", n++); break; }
    case mpMore: { const MapCard* c = CardOf(g_mpId); if (!c) break;
        MapsAdd(mrPlay, c->id, "Play it"); MapsAdd(mrEdit, c->id, "Open it in the editor"); MapsAdd(mrRename, c->id, "Rename", g_mpTyping ? g_mpText + "_" : c->title);
        MapsAdd(mrCopy, c->id, "Make a copy"); MapsAdd(mrSend, c->id, "Make a file to send to a friend"); if (const size_t n = g_maps.versions(c->id).size()) { char t[48]; sprintf_s(t, "%u kept", (unsigned)n); MapsAdd(mrOlder, c->id, "Older versions", t).v.more = true; }
        MapsAdd(mrDelete, c->id, "Delete"); break; }
    case mpOld: for (auto& w : g_maps.versions(g_mpId)) MapsAdd(mrVersion, w, w, "Press A to open it as a map of its own"); break;
    case mpFriend: for (auto& w : g_maps.shared()) MapsAdd(mrShared, w, w, "Press A to open it as a new map"); break;
    case mpBin: for (auto& c : g_mpGone) MapsAdd(mrBack, c.id, c.title, "Press A to bring it back"); break;
    }
    int& at = g_mpAt[g_mpPage]; if (at >= (int)g_mpRows.size()) at = g_mpRows.empty() ? 0 : (int)g_mpRows.size() - 1;
}
static void MapsPage_(int page) { g_mpPage = page; if (page != mpList) g_mpAt[page] = 0; MapsRows(); }
static void MapsSelect(const std::string& id) { g_mpPage = mpList; MapsRows(); for (int i = 0; i < (int)g_mpRows.size(); ++i) if (g_mpRows[i].what == mrMap && g_mpRows[i].id == id) g_mpAt[mpList] = i; }

static void MapsClose(bool leave) {   // leave: Edward is about to go somewhere, or plays on: the editor closes too
    g_mapsOn = false; g_mpTyping = false; g_swallow = 0xFFFF;
    if (leave || !g_mapsOver) InterlockedExchange(&g_cam.on, 0); else g_flow.reset();
    g_mapsOver = false;
}
static void OpenMaps(bool over) {
    HookPad(); g_mapsOver = over; g_mapsOn = true; g_mpPage = mpList; g_mpTyping = false; g_mpDotsOf = "?"; g_toastAt = 0;
    MapsRead(); MapsRows(); g_mapsFlow.reset(); g_mapsFlow.mode = fMaps;
    if (!over) { g_mpAt[mpList] = 0; for (int i = 0; i < (int)g_mpRows.size(); ++i) if (g_mpRows[i].what == mrMap && CardOf(g_mpRows[i].id)->loaded) g_mpAt[mpList] = i; }   // your own map, from the Caribbean and on it (X edits it); the Caribbean is the first row
    InterlockedExchange(&g_cam.on, 1); Log("maps: open, %u maps", (unsigned)g_mpCards.size());
}
static void WantApp(int app) { MapsClose(true); g_wantAt = GetTickCount() - 1200; InterlockedExchange(&g_wantApp, app); }
static bool MapsSure(const char* id, const char* fmt) {   // A twice within 5 s, and the first press says what it does
    static std::string last; static DWORD at; if (last == id && GetTickCount() - at < 5000) { last.clear(); return true; }
    last = id; at = GetTickCount(); Toast(true, fmt); return false;
}
static void GoToMap(const std::string& id, bool edit) {
    const MapCard* c = CardOf(id); if (!c) return;
    if (g_makeState == 1 && g_makeId == id) { Toast(false, "It is still being built"); return; }
    if (!c->built) { char f[MAX_PATH]; sprintf_s(f, "%smaps\\%s\\kind.txt", g_work, id.c_str()); std::string k = ReadAll(f); if (c->pieces || c->changed) k.clear(); if (MakeMap(id, k)) Toast(false, "It is being built now. About a minute, and you can play on"); return; }
    if (g_saveState == 1) { Toast(true, "A save is still running. Wait until it is done"); return; }
    if (c->loaded && !(c->pending && SwapFits(id) && !HereOwn())) { WantApp(edit ? 1 : 3); return; }
    if (g_makeState == 1) { Toast(true, "Another map is still being built. Wait until it is done"); return; }
    if (SwapFits(id, true)) { if (!SwapStart(id, edit, false)) { Toast(true, "This map could not be chosen (is the disk full?)"); return; } MapsClose(true); return; }
    if (!MapsSure((id + (edit ? "e" : "p")).c_str(), "The game restarts to open this map. Press the button again")) return;
    FlushFiles(true); if (!g_maps.want(id)) { Toast(true, "This map could not be chosen (is the disk full?)"); return; }
    ReloadNow(edit ? 4 : 3);
}
static void DeleteMap(const std::string& id) {
    if (g_saveState == 1 || (g_makeState == 1 && g_makeId == id)) { Toast(true, "It is still being built. Delete it when that is done"); return; }
    if (!MapsSure((id + "d").c_str(), "Delete this map? Press A again")) return;
    if (id == g_loaded && g_app == 1 && !ResetSession()) return;   // its files are written and let go of first
    const bool here = id == g_loaded && HereOwn();
    if (!g_maps.remove(id)) { Toast(true, "It could not be deleted"); return; }
    if (id == g_loaded) g_projGone = true;
    Toast(false, "Deleted. You can bring it back from Deleted maps");
    if (here) { Toast(false, "Deleted. Edward goes back to the Caribbean"); WantApp(2); return; }
    g_mpPage = mpList; g_mpAt[mpList] = 0; MapsRead();
}
static void MapsUse(const MapsRowRec& r) {
    switch (r.what) {
    case mrMain: if (HereOwn()) { if (g_saveState == 1) Toast(true, "A save is still running. Wait until it is done"); else WantApp(2); } else MapsClose(true); break;
    case mrMap: case mrPlay: GoToMap(r.id, false); break; case mrEdit: GoToMap(r.id, true); break;
    case mrNew: MapsPage_(mpNew); break; case mrBin: MapsPage_(mpBin); break;
    case mrKind: { const std::string id = g_maps.create(kMapKinds[r.n]); if (id.empty()) { Toast(true, "The new map could not be written (is the disk full?)"); break; }
        MapsRead(); MapsSelect(id); if (g_maps.built(id)) Toast(false, "Your new map is ready. Press X to start building"); else GoToMap(id, true); break; }
    case mrRename: { const MapCard* c = CardOf(r.id); g_mpTyping = true; g_mpId = r.id; g_mpText = c ? c->title : ""; if (g_typeCsOk) { EnterCriticalSection(&g_typeCs); g_typed[0] = 0; LeaveCriticalSection(&g_typeCs); } break; }
    case mrCopy: { FlushFiles(true); const std::string id = g_maps.copy(r.id); if (id.empty()) { Toast(true, "It could not be copied (is the disk full?)"); break; } MapsRead(); MapsSelect(id); Toast(false, "Copied"); break; }
    case mrSend: { const MapCard* c = CardOf(r.id); char d[MAX_PATH]; sprintf_s(d, "%smaps\\%s\\", g_work, r.id.c_str()); std::string out; if (c && ShareExport(out, d, c->title)) Toast(false, "Saved in the game's folder: MapCreator\\%s", out.c_str()); else Toast(true, "The file could not be written"); break; }
    case mrFriends: if (g_maps.shared().empty()) Toast(false, "Put your friend's .ac4map file in MapCreator\\shared, in the game's folder"); else MapsPage_(mpFriend); break;
    case mrShared: { const char* why = ""; const std::string id = g_maps.openShared(r.id, why); if (id.empty()) { Toast(true, "%s", why); break; } MapsRead(); MapsSelect(id); GoToMap(id, true); break; }
    case mrOlder: MapsPage_(mpOld); break;
    case mrVersion: { const std::string id = g_maps.openVersion(g_mpId, r.id); if (id.empty()) { Toast(true, "That version could not be opened"); break; } MapsRead(); MapsSelect(id); GoToMap(id, true); break; }
    case mrDelete: DeleteMap(r.id); break;
    case mrBack: if (g_maps.restore(r.id)) { if (r.id == g_loaded) g_projGone = false; MapsRead(); MapsSelect(r.id); Toast(false, "It is back"); } else Toast(true, "It could not be brought back"); break;
    }
}
static void MapsTypingEnd() {
    g_mpTyping = false; while (!g_mpText.empty() && g_mpText.back() == ' ') g_mpText.pop_back();
    if (!g_mpText.empty() && g_maps.rename(g_mpId, g_mpText)) { char f[MAX_PATH]; sprintf_s(f, "%smaps\\%s\\changed", g_work, g_mpId.c_str()); FILE* o = nullptr; if (!fopen_s(&o, f, "w") && o) fclose(o);   // the game's own map screen shows the name after a save
        if (g_mpId == g_loaded && g_app == 1) { g_title = g_mpText; Edited(); } }
    MapsRead();
}
static void MapsPanel() {
    EnterCriticalSection(&g_viewCs); EditorView& v = g_view; v.open = true; v.mode = fMaps; v.hand = hEmpty; v.app = 1; v.nHints = v.nSil = v.nLines = v.nRing = v.nMarks = v.nMini = v.nEdge = 0; v.hoverOk = v.pv = false; v.saveState = g_saveState; v.unsaved = false; v.previewKey = -1; v.searching = false; v.query[0] = v.crumb[0] = v.saveWhy[0] = 0;
    v.toastAge = g_toastAt ? (int)(GetTickCount() - g_toastAt) : 1 << 30; v.toastBad = g_toastBad; strcpy_s(v.toast, g_toast);
    const int at = g_mpRows.empty() ? 0 : (std::min)(g_mpAt[g_mpPage], (int)g_mpRows.size() - 1), first = (std::max)(0, at - kRows + 1);   // a long list moves along with the marked row
    v.nRows = 0; for (size_t i = first; i < g_mpRows.size() && v.nRows < kRows; i++) v.rows[v.nRows++] = g_mpRows[i].v; v.rowAt = at - first;
    const MapsRowRec* r = v.nRows ? &g_mpRows[at] : nullptr; const MapCard* c = g_mpPage == mpMore ? CardOf(g_mpId) : r && r->what == mrMap ? CardOf(r->id) : nullptr;
    strncpy_s(v.title, g_mpPage == mpNew ? "New map" : g_mpPage == mpBin ? "Deleted maps" : g_mpPage == mpOld ? "Older versions" : g_mpPage == mpFriend ? "Maps from friends" : g_mpPage == mpMore && c ? c->title.c_str() : "My maps", _TRUNCATE);
    // the picture: a map from above, or what a new one looks like
    const std::string want = c ? c->id : r && r->what == mrKind ? std::string("kind ") + kMapKinds[r->n].key : r && r->what == mrMain ? "main" : "";
    if (want != g_mpDotsOf) { g_mpDotsOf = want; g_mpDots = c ? g_maps.dots(c->id, 1000) : r && r->what == mrKind ? MapStore::dotsOf(kMapKinds[r->n].ground) : std::vector<MapDot>(); }
    v.mapsPic = want == "main" ? 2 : want.empty() ? 0 : 1;
    for (auto& d : g_mpDots) if (v.nMini < 1024) { unsigned col = IM_COL32_(200, 176, 122); if (!d.land && d.r > 0) for (auto& sf : kSurfaces) if (d.op == sf.kind) col = sf.rgb; v.mini[v.nMini++] = { d.x, d.y, d.r > 0 && !d.land ? d.r * 0.8f : d.r > 0 ? d.r : -1.0f, col }; }
    v.note[0] = 0;
    if (r && r->what == mrKind) strcpy_s(v.note, kMapKinds[r->n].about); else if (want == "main") strcpy_s(v.note, "The whole game as you know it. Your story, your ship and everything you own stay the same."); else if (c) sprintf_s(v.note, "%d pieces, %d touches of ground%s", c->pieces, c->touches, c->changed ? ". It has changes that are not saved into the map yet: open it in the editor, then Menu, Save" : ""); else if (g_mpPage == mpBin && !v.nRows) strcpy_s(v.note, "Nothing here");
    auto H = [&](const char* g, const char* what) { if (v.nHints < kHints) { strcpy_s(v.hints[v.nHints].g, g); strcpy_s(v.hints[v.nHints].t, what); ++v.nHints; } };
    if (g_mpTyping) { H("A", "Done"); strcpy_s(v.note, "Type the name on the keyboard"); }
    else { const bool m = r && r->what == mrMap, main = r && r->what == mrMain; if (r) H("A", main || (m && c && c->built) ? "Go there" : m ? "Build it" : g_mpPage == mpNew ? "Make it" : g_mpPage == mpFriend ? "Open it" : g_mpPage == mpBin ? "Bring it back" : g_mpPage == mpOld ? "Open it" : "Choose"); if (m || main) H("X", "Go there and edit"); if (m) H("Y", "Rename, copy, delete"); H("B", g_mpPage == mpList ? "Close" : "Back"); }
    LeaveCriticalSection(&g_viewCs);
}
static void MapsFrame(const Pad* p, float dt) {
    if (g_makeState >= 2 && g_mpPage == mpList) { static LONG told; static std::string of; if (told != g_makeState || of != g_makeId) { told = g_makeState; of = g_makeId; MapsRead(); } }
    MapsRows();
    if (g_mpTyping) {
        PollKeys(); char t[64] = ""; if (g_typeCsOk) { EnterCriticalSection(&g_typeCs); strcpy_s(t, g_typed); g_typed[0] = 0; LeaveCriticalSection(&g_typeCs); }
        for (char* c = t; *c; ++c) { if (*c == '\n') { MapsTypingEnd(); break; } if (*c == '\b') { if (!g_mpText.empty()) g_mpText.pop_back(); } else if (g_mpText.size() < 40) g_mpText += *c; }
    }
    FlowIn in; in.held = p ? p->buttons : 0; if (const uint16_t f = (uint16_t)InterlockedExchange(&g_fakeDown, 0)) in.held |= f; in.sx = p ? Axis(p->lx) : 0; in.sy = p ? Axis(p->ly) : 0; in.dt = dt; in.typing = g_mpTyping; in.rows = (int)g_mpRows.size(); in.row = g_mpAt[g_mpPage];
    const FlowOut o = g_mapsFlow.step(in); const MapsRowRec r = g_mpRows.empty() ? MapsRowRec{ -1, "", 0, {} } : g_mpRows[g_mpAt[g_mpPage]];
    switch (o.act) {
    case aRow: g_mpAt[g_mpPage] = o.n; break;
    case aRowUse: MapsUse(r); break;
    case aMapEdit: if (r.what == mrMap) GoToMap(r.id, true); else if (r.what == mrMain) { if (g_saveState == 1) Toast(true, "A save is still running. Wait until it is done"); else WantApp(4); } break;
    case aMapMore: if (r.what == mrMap) { g_mpId = r.id; MapsPage_(mpMore); } break;
    case aMapBack: if (g_mpPage != mpList) { g_mpPage = mpList; } else MapsClose(false); break;
    case aTypeEnd: MapsTypingEnd(); break;
    default: break;
    }
    if (g_mapsOn) { MapsRows(); MapsPanel(); }
}
// Edward to the loaded map's arrival point: his save may stand where another map had land.
static void PutAtStart(void* w) {
    void* pl = ((void*(__thiscall*)(void*))0x70E810)(w); if (!pl || AtTheWheel(pl)) return;
    float s[3], turn; if (!g_maps.start(g_loaded, s, turn)) return;
    alignas(16) float m[16]; memcpy(m, (void*)((uintptr_t)pl + 0x10), 64); m[12] = s[0]; m[13] = s[1]; m[14] = s[2] + 0.3f;
    ((int(__thiscall*)(void*, float*, int))0x528200)(pl, m, 1); Log("maps: Edward to the start %.1f %.1f %.1f", m[12], m[13], m[14]);
}
