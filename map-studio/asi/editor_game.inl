// The editor between the pad (editor_flow.h) and the tools (ac4mapcreator.cpp): what is in hand, the Library's shelves,
// carrying a piece, the Adjust and Menu lists. Included right before EditorFrame, which runs it once a frame.
// The tools take their orders as `down` (this frame) and `b` (modifiers) bits, from when every tool had its own pad chord;
// here those bits are only codes, e.g. EditSel(0x0200, 0x2000) is "delete". No chord is left on the pad itself.
static Flow g_flow;
static int g_tab = kTabObjects, g_item; static bool g_hand;   // the library item in hand, if g_hand
static bool g_walk;                                          // a soldier's walk is being laid (he is g_sel)
static int g_fireTab = -1, g_fireItem;                       // a menu row that is a library item: used once, on this frame
static bool g_nameEnd; static uint64_t g_lookFailed;   // g_lookFailed: the piece whose own look could not be loaded here
static int g_groundDo, g_groundAlt;   // what A does with a ground material (kGroundDo); which button is held: 0 A, 1 X dig, 2 Y smooth
static const struct { const char* name; const char* hint; int kind, op; } kGroundDo[] = {   // kind, op: GroundTick's
    { "Adds ground", "Hold to add ground", 3, 0 }, { "Only paints", "Hold to paint", 2, 0 }, { "Flattens", "Hold to flatten", 1, 3 }, { "Rolling hills", "Hold for hills", 1, 6 }, { "Rocky crags", "Hold for crags", 1, 7 }, { "Roughens", "Hold to roughen", 1, 5 }, { "Wears down", "Hold to wear down", 1, 8 } };
enum { kGroundDoN = sizeof kGroundDo / sizeof *kGroundDo };
static const int kSnaps[] = { 0, 1, 2, 5 }; static int g_snapAt;

static const LibItem* InHand() { return g_hand && g_item >= 0 && g_item < (int)g_ed.lib[g_tab].size() ? &g_ed.lib[g_tab][g_item] : nullptr; }
static bool IsBrush(const LibItem& l) { return l.kind == "brush" || l.kind == "ground" || l.kind == "surface"; }
static bool IsPath(const LibItem& l) { return l.kind == "road" || l.kind == "edge" || l.kind == "start" || l.kind == "goal"; }
static bool IsLife(const LibItem& l) { return l.kind == "guard" || l.kind == "people" || l.kind == "animal" || l.kind == "ship" || l.kind == "quest"; }

// ---- the Library's shelves
struct Tile { std::string name; std::vector<std::pair<int, int>> of; };   // of: its looks (tab, item)
static std::vector<Tile> g_shelf[cCats], g_looks, g_found; static size_t g_shelfSig = 0; static bool g_shelfDirty = true;
static int g_catAt = cBuildings, g_tileAt, g_tileBack; static std::string g_crumb;
static std::vector<std::string> g_recent;   // names, the newest first

static std::string Capital(std::string s) { if (!s.empty()) s[0] = (char)toupper((unsigned char)s[0]); return s; }
static std::string NoSource(const std::string& n) { const size_t p = n.rfind(" ("); return p != std::string::npos && p && n.back() == ')' ? n.substr(0, p) : n; }
static int ShelfOf(const LibItem& l, int tab, std::string& name) {   // its kind, -1: not in the Library (menu entries, makers' markers)
    if (g_app == 0 && (l.kind == "surface" || l.kind == "road")) return -1;   // the Caribbean's own ground cannot be changed: ground is for own maps
    if (l.kind == "set" && l.src[1] > 0 && l.src[0] < g_sets.size()) { name = g_sets[(size_t)l.src[0]].shelf; return cBuildings; }
    if (l.kind == "set") { name = l.name.compare(0, 5, "Set: ") ? l.name : l.name.substr(5); return cSets; }
    if (l.kind == "surface") { if (!(l.src[1] > 0)) return -1; name = Capital(strchr(kSurfaces[(int)l.src[0]].name, ' ') + 1); return cGround; }
    if (l.kind == "ground") return -1;   // the shaping is on the ground brush itself (kGroundDo)
    if (l.kind == "road") { name = l.src[0] == 1 ? "Dirt road" : l.src[0] == 2 ? "Stone road" : "Sand road"; return cGround; }
    if (l.kind == "brush") { name = Capital(l.name.substr(l.name.find(": ") + 2)) + " brush"; return cNature; }
    if (l.kind == "quest") { name = l.name.compare(0, 13, "Quest item - ") ? l.name : Capital(l.name.substr(13)); return cQuest; }
    if (tab == kTabWeather || tab == kTabQuests || l.kind == "erase" || l.kind == "edge") return -1;
    if (tab == kTabShips) { name = l.name; return cShips; }
    if (tab == kTabPeople) { name = NoSource(l.name); if (!name.compare(0, 11, "Wildlife - ")) name = Capital(name.substr(11)); return cPeople; }
    if (HiddenPiece(l.name)) return -1;
    if (!l.name.compare(0, 8, "Sound - ")) { name = "Sound: " + NoSource(l.name).substr(8); return cProps; }
    name = FriendlyName(l.name);
    return tab == kTabPlants ? cNature : tab == kTabObjects ? PieceKind(l.name) : cNature;
}
static void FillRecent() {
    g_shelf[cRecent].clear();
    for (auto& r : g_recent) { bool got = false; for (int t = 0; t < kTabs && !got; ++t) for (int i = 0; i < (int)g_ed.lib[t].size() && !got; ++i) if (g_ed.lib[t][i].name == r) { std::string n; if (ShelfOf(g_ed.lib[t][i], t, n) >= 0) { g_shelf[cRecent].push_back({ n, { { t, i } } }); got = true; } } }
}
static void BuildShelves() {
    size_t sig = g_session * 131 + (size_t)(g_app + 1); for (auto& v : g_ed.lib) sig = sig * 1000003 + v.size();
    if (!g_shelfDirty && sig == g_shelfSig) return;
    g_shelfSig = sig; g_shelfDirty = false; g_found.clear(); g_looks.clear(); g_crumb.clear(); g_tileAt = 0; for (auto& c : g_shelf) c.clear();
    std::unordered_map<std::string, size_t> at[cCats];
    for (int t = 0; t < kTabs; ++t) for (int i = 0; i < (int)g_ed.lib[t].size(); ++i) {
        std::string n; const int c = ShelfOf(g_ed.lib[t][i], t, n); if (c < 0) continue;
        auto in = at[c].emplace(n, g_shelf[c].size()); if (in.second) g_shelf[c].push_back({ n, {} });
        g_shelf[c][in.first->second].of.push_back({ t, i });
    }
    for (int c = 0; c < cCats; ++c) if (c != cGround && c != cSets) std::stable_sort(g_shelf[c].begin(), g_shelf[c].end(), [](const Tile& a, const Tile& b) {
        auto whole = [](const Tile& t) { return g_ed.lib[t.of[0].first][t.of[0].second].kind == "set"; }; const bool x = whole(a), y = whole(b);   // whole houses before loose walls and roofs
        return x != y ? x : _stricmp(a.name.c_str(), b.name.c_str()) < 0; });
    static int app = -1; if (app != g_app) { app = g_app; g_catAt = app == 1 ? cGround : cBuildings; }   // an own map starts with its ground
    unsigned n = 0; for (auto& c : g_shelf) n += (unsigned)c.size(); Log("library: %u tiles on the shelves", n); FillRecent();
}
static std::string LookName(const Tile& t, size_t k) {   // one look of a tile: its material, or a number
    const LibItem& l = g_ed.lib[t.of[k].first][t.of[k].second];
    if (l.kind == "surface") return Capital(strchr(kSurfaces[(int)l.src[0]].name, ' ') + 1);
    return t.name + " " + std::to_string(k + 1);
}
static void OpenLooks(const Tile& t) {
    const Tile from = t; g_looks.clear(); for (size_t k = 0; k < from.of.size(); ++k) g_looks.push_back({ LookName(from, k), { from.of[k] } });
    g_crumb = from.name; g_tileBack = g_tileAt; g_tileAt = 0;
}
static void Used(const LibItem& l) { auto it = std::find(g_recent.begin(), g_recent.end(), l.name); if (it != g_recent.end()) g_recent.erase(it); g_recent.insert(g_recent.begin(), l.name); if (g_recent.size() > 24) g_recent.resize(24); }
static bool Finding() { return g_searching || !g_query.empty(); }
static std::vector<Tile>& Tiles() { return Finding() ? g_found : !g_crumb.empty() ? g_looks : g_shelf[g_catAt]; }
static void Find() {
    g_found.clear(); g_tileAt = 0; const std::string q = LowerWord(g_query); if (q.empty()) return;
    for (int c = cGround; c < cCats; ++c) for (auto& t : g_shelf[c]) if (LowerWord(t.name).find(q) != std::string::npos) g_found.push_back(t);
    Log("search: '%s' %u found", g_query.c_str(), (unsigned)g_found.size());
}
static std::vector<int> ShownCats() {
    std::vector<int> v; for (int c = 0; c < cCats; ++c) if (c == g_catAt || (!g_shelf[c].empty() && c != cQuest)) v.push_back(c);   // quest items: from the menu's quest page
    return v;
}
static void TakeInHand(int tab, int item) { g_tab = tab; g_item = item; g_hand = true; g_ed.lift = 0; g_tiltP = g_tiltR = 0; g_roadOk = false; }

// ---- what the view points at
static bool InWorld(void* w, void* e) {
    const uint32_t arr = Rd<uint32_t>((uintptr_t)w + 0x80), cnt = Rd<uint32_t>((uintptr_t)w + 0x84);
    for (uint32_t i = 0; arr && i < cnt && i < 200000; ++i) { const uint32_t rec = Rd<uint32_t>(arr + 4 * i); if (rec && Rd<int32_t>(rec + 8) < 0 && Rd<uint32_t>(rec) == (uint32_t)(uintptr_t)e) return true; }
    return false;
}
static uint64_t ShapeOf(const std::string& raw) {   // the catalog piece a map object is a copy of (its size and shape), 0: not known
    static std::unordered_map<std::string, uint64_t> byName, seen; if (byName.empty()) for (auto& kv : g_catById) byName.emplace(kv.second.name, kv.first);
    auto it = seen.find(raw); if (it != seen.end()) return it->second;
    auto k = byName.find(raw); const size_t u = raw.find_last_of('_');
    if (k == byName.end() && u != std::string::npos && u + 1 < raw.size() && raw.find_first_not_of("0123456789", u + 1) == std::string::npos) k = byName.find(raw.substr(0, u));
    return seen[raw] = k != byName.end() ? k->second : 0;
}
// How far along the view a piece is, or -1: not pointed at. By its shape where that is known, so a house is taken by its walls
// and not by the yard round it; small things by a ball round them, a little larger the farther away they are.
static float AimAt(uint64_t shape, uint64_t id, const float p[3], const float rows[9], float reach) {
    auto z = g_sizes.find(shape); if (z == g_sizes.end()) z = g_sizes.find(id);
    const bool known = z != g_sizes.end(); const float r = known ? (std::max)(z->second.r, 0.3f) : 1.0f, mid = known ? (z->second.zmin + z->second.zmax) * 0.5f : 0.8f;
    const float d[3] = { p[0] - g_cam.pos[0], p[1] - g_cam.pos[1], p[2] + mid - g_cam.pos[2] }, *f = g_camFwd;
    const float t = d[0] * f[0] + d[1] * f[1] + d[2] * f[2]; if (t < -r || t - r > reach) return -1;
    const float off2 = d[0] * d[0] + d[1] * d[1] + d[2] * d[2] - t * t, big = r + 0.02f * (std::max)(t, 0.0f); if (off2 > big * big) return -1;
    if (known && r > 1.5f) {
        const std::vector<float>* sh = Silhouette(z->first);
        if (sh && !sh->empty()) {   // the view ray in the piece's own frame, against its triangles
            float at, n[3]; return RayShape(g_cam.pos, f, rows, p, *sh, at, n) && at <= reach ? at : -1;
        }
        if (r > 8 || off2 > r * r * 0.25f) return -1;   // no shape to test: only its middle
    }
    return (std::max)(0.1f, t - r);
}
// The catalog shape of a piece: its own, or that of the map object it is a copy of. 0: not known.
static uint64_t PieceShape(uint64_t id) { if (!id || Silhouette(id)) return id; auto nm = g_names.find(id); const uint64_t s = nm != g_names.end() ? ShapeOf(nm->second.name) : 0; return s && Silhouette(s) ? s : 0; }
static void PieceRows(const PlacedRec& r, float rows[9]) {   // its axes: from the live copy if there is one
    if (r.ent) { for (int a = 0; a < 3; ++a) for (int k = 0; k < 3; ++k) rows[a * 3 + k] = Rd<float>((uintptr_t)r.ent + 0x10 + 16 * a + 4 * k); return; }
    if (r.tilted) { memcpy(rows, r.rot, 36); return; }
    const float c = cosf(r.yaw), s = sinf(r.yaw), q[9] = { c, s, 0, -s, c, 0, 0, 0, 1 }; memcpy(rows, q, 36);
}
// Pieces put down since the last save may be shapes on the screen only (their island's block is still loading, or has none): the
// game's ray goes through those. This one stops at their shapes,
// so the next piece can stand on them or hang from them. Called by the camera with the game's hit in c; nearer pieces win.
static bool CarryingPiece(int i);
static void CastPieces(const float a[3], const float b[3], Cursor& c, bool& hit) {
    c.piece = 0; if (!g_ed.libBuilt || (g_flow.mode != fBuild && g_flow.mode != fAdjust)) return;
    const float d[3] = { b[0] - a[0], b[1] - a[1], b[2] - a[2] }, len = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]); if (len < 0.01f) return;
    const float u[3] = { d[0] / len, d[1] / len, d[2] / len }; float best = hit ? sqrtf((c.p[0] - a[0]) * (c.p[0] - a[0]) + (c.p[1] - a[1]) * (c.p[1] - a[1]) + (c.p[2] - a[2]) * (c.p[2] - a[2])) : g_wet ? c.dist : (std::min)(len, 250.0f);
    for (int i = 0; i < g_ed.nPlaced; ++i) {
        const PlacedRec& r = g_ed.placed[i]; if (r.baked || !r.id || CarryingPiece(i)) continue;
        const float v[3] = { r.p[0] - a[0], r.p[1] - a[1], r.p[2] - a[2] }, dist = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]); if (dist > best + 80) continue;
        const uint64_t s = PieceShape(r.id); auto z = g_sizes.find(s); if (!s || z == g_sizes.end()) continue;
        const float mid = (z->second.zmin + z->second.zmax) * 0.5f, t = v[0] * u[0] + v[1] * u[1] + (v[2] + mid) * u[2], off2 = v[0] * v[0] + v[1] * v[1] + (v[2] + mid) * (v[2] + mid) - t * t, R = z->second.r * 1.5f + 1;   // origins that are far off the middle: the ball is drawn generously
        if (t < -R || t - R > best || off2 > R * R) continue;
        float rows[9], at, n[3]; PieceRows(r, rows); if (!RayShape(a, u, rows, r.p, *Silhouette(s), at, n) || at >= best - 0.01f) continue;
        best = at; hit = true; g_wet = false; c.dist = at; c.piece = i + 1; memcpy(c.n, n, 12); for (int k = 0; k < 3; ++k) c.p[k] = a[k] + u[k] * at;
    }
}
static Sel Aim(void* w) {
    Sel out{}; float best = 1e9f; const float reach = g_cursor.ok ? (std::min)(90.0f, hypotf(hypotf(g_cursor.p[0] - g_cam.pos[0], g_cursor.p[1] - g_cam.pos[1]), g_cursor.p[2] - g_cam.pos[2]) + 0.75f) : 90.0f;
    const uint32_t arr = Rd<uint32_t>((uintptr_t)w + 0x80), cnt = Rd<uint32_t>((uintptr_t)w + 0x84);
    for (int i = 0; i < g_ed.nPlaced; ++i) {
        const PlacedRec& r = g_ed.placed[i]; if (fabsf(r.p[0] - g_cam.pos[0]) > 150 || fabsf(r.p[1] - g_cam.pos[1]) > 150) continue;
        float rows[9]; PieceRows(r, rows); const uint64_t shape = PieceShape(r.id);
        const float t = AimAt(shape ? shape : r.id, r.id, r.p, rows, reach); if (t >= 0 && t < best) { best = t; out = { r.ent, 0, i }; }
    }
    for (uint32_t i = 0; arr && i < cnt && i < 200000; ++i) {
        const uint32_t rec = Rd<uint32_t>(arr + 4 * i); if (!rec || Rd<int32_t>(rec + 8) >= 0) continue;
        const uint32_t e = Rd<uint32_t>(rec); if (!e || (void*)(uintptr_t)e == g_ed.ghost) continue;
        const float p[3] = { Rd<float>(e + 0x40), Rd<float>(e + 0x44), Rd<float>(e + 0x48) }; if (fabsf(p[0] - g_cam.pos[0]) > 150 || fabsf(p[1] - g_cam.pos[1]) > 150) continue;
        const uint64_t id = Rd<uint64_t>(rec + 0xC); auto nm = g_names.find(id); if (nm == g_names.end()) continue;
        if (nm->second.datafile.compare(0, 4, "Cell")) continue;   // mission layers stay as the story has them
        float rows[9]; for (int a = 0; a < 3; ++a) for (int k = 0; k < 3; ++k) rows[a * 3 + k] = Rd<float>(e + 0x10 + 16 * a + 4 * k);
        const float t = AimAt(ShapeOf(nm->second.name), id, p, rows, reach); if (t < 0 || t >= best - (out.pi >= 0 ? 0.3f : 0.0f)) continue;   // yours wins a near tie
        if (!IsScenery(e)) continue; auto ch = g_changes.find(id); if (ch != g_changes.end() && ch->second.hidden) continue;
        best = t; out = { (void*)(uintptr_t)e, id };
    }
    if (out.pi >= 0 && !out.ent) {   // a saved piece is in the world with no name of ours: the entity standing exactly where the piece went
        const float* p = g_ed.placed[out.pi].p;
        for (uint32_t i = 0; !out.ent && arr && i < cnt && i < 200000; ++i) {
            const uint32_t rec = Rd<uint32_t>(arr + 4 * i); if (!rec || Rd<int32_t>(rec + 8) >= 0) continue;
            const uint32_t e = Rd<uint32_t>(rec); if (!e || (void*)(uintptr_t)e == g_ed.ghost) continue;
            if (fabsf(Rd<float>(e + 0x40) - p[0]) < 0.05f && fabsf(Rd<float>(e + 0x44) - p[1]) < 0.05f && fabsf(Rd<float>(e + 0x48) - p[2]) < 0.05f) out.ent = (void*)(uintptr_t)e;
        }
    }
    return out;
}

// ---- undo helpers
static void UndoWorldEdit(void* w) {   // the newest change to one of the map's own objects
    CUndo u = g_cundo.back(); g_cundo.pop_back(); void* e = EntOf(w, u.id); const std::string nm = Pretty(g_names[u.id].name);
    if (u.had) g_changes[u.id] = u.prev; else g_changes.erase(u.id);
    if (e) { memcpy((void*)((uintptr_t)e + 0x10), u.prev.m, 48); const float at[3] = { u.prev.m[12], u.prev.m[13], u.prev.m[14] }; SetPos(e, at); }
    if (g_sel.id == u.id && !e) g_sel = {};
    SaveChanges(); Toast(false, e ? "Undone: change to %s" : "Undone: change to %s (shows when its area loads)", nm.c_str());
}
static int NewestStroke() {   // of everything but the weather
    int s = g_ground.empty() ? -1 : g_ground.back().stroke; auto up = [&](int k) { if (k > s) s = k; };
    if (g_ed.nPlaced) up(g_ed.placed[g_ed.nPlaced - 1].stroke); if (!g_cundo.empty()) up(g_cundo.back().stroke); if (!g_pundo.empty()) up(g_pundo.back().stroke); if (!g_sundo.empty()) up(g_sundo.back().stroke); if (!g_qundo.empty()) up(g_qundo.back().stroke);
    return s;
}
static size_t g_undoPu, g_undoCu;   // where the undo lists were when a run of edits to one piece began
static void UndoMark() {
    if (g_pundo.size() > 300) g_pundo.erase(g_pundo.begin(), g_pundo.begin() + 100); if (g_cundo.size() > 300) g_cundo.erase(g_cundo.begin(), g_cundo.begin() + 100);   // they stop at 400 by dropping the oldest, which would move the marks
    g_undoPu = g_pundo.size(); g_undoCu = g_cundo.size();
}
static void UndoMerge() {   // the run is one undo: its first record has the piece as it was
    if (g_pundo.size() > g_undoPu) { g_pundo.erase(g_pundo.begin() + g_undoPu + 1, g_pundo.end()); g_pundo.back().stroke = ++g_stroke; }
    if (g_cundo.size() > g_undoCu) { g_cundo.erase(g_cundo.begin() + g_undoCu + 1, g_cundo.end()); g_cundo.back().stroke = ++g_stroke; }
}

// ---- carrying a piece: it follows the cursor, and its record changes only when it is put down (or turned on the way)
// ---- where a piece goes for the point the view is on (snap.h): on a wall, under a roof, on the ground, or joined to its neighbour
enum { sFree, sWall, sRoof, sJoined };
static int g_settled; static bool g_joinOn = true, g_slopeOn; static const int kTurns[] = { 15, 45, 90, 5 }; static int g_turnAt;   // settings, on Adjust
struct HandYaw { float keep = 0; bool on = false; void set(float y) { keep = g_ed.yaw; on = true; g_ed.yaw = y; } ~HandYaw() { if (on) g_ed.yaw = keep; } };
static const SnapBox* ShapeBox(uint64_t shape) {
    static std::unordered_map<uint64_t, SnapBox> got; auto it = got.find(shape); if (it != got.end()) return &it->second;
    const std::vector<float>* s = shape ? Silhouette(shape) : nullptr; SnapBox b; if (!s || !BoxOf(*s, b)) return nullptr; return &(got[shape] = b);
}
static bool Joins(const std::string& n) { const LibCat k = PieceKind(n); return k == cBuildings || k == cHarbour; }
static const std::vector<SnapPiece>& Neighbours(void* w, const float at[3], int skip, void* skipEnt) {   // building parts round a point, looked up again four times a second
    static std::vector<SnapPiece> v; static DWORD t; static int n, sk; static float was[3];
    if (GetTickCount() - t < 250 && n == g_ed.nPlaced && sk == skip && hypotf(at[0] - was[0], at[1] - was[1]) < 3) return v;
    t = GetTickCount(); n = g_ed.nPlaced; sk = skip; memcpy(was, at, 12); v.clear();
    auto add = [&](uint64_t shape, const float p[3], const float rows[9]) {
        if (fabsf(p[0] - at[0]) > 40 || fabsf(p[1] - at[1]) > 40 || fabsf(p[2] - at[2]) > 8 || v.size() >= 256) return;
        if (fabsf(rows[2]) > 0.03f || fabsf(rows[5]) > 0.03f || rows[8] < 0.97f || rows[8] > 1.03f || rows[0] * rows[4] - rows[1] * rows[3] < 0) return;   // leaning, resized or mirrored: not to be joined
        const SnapBox* b = ShapeBox(shape); if (b && SnapSized(*b)) v.push_back({ *b, { p[0], p[1], p[2] }, atan2f(rows[1], rows[0]) });
    };
    for (int i = 0; i < g_ed.nPlaced; ++i) { const PlacedRec& r = g_ed.placed[i]; if (i == skip || !r.id || !Joins(r.label)) continue; float rows[9]; PieceRows(r, rows); add(PieceShape(r.id), r.p, rows); }
    const uint32_t arr = Rd<uint32_t>((uintptr_t)w + 0x80), cnt = Rd<uint32_t>((uintptr_t)w + 0x84);
    for (uint32_t i = 0; arr && i < cnt && i < 200000; ++i) {
        const uint32_t rec = Rd<uint32_t>(arr + 4 * i); if (!rec || Rd<int32_t>(rec + 8) >= 0) continue;
        const uint32_t e = Rd<uint32_t>(rec); if (!e || (void*)(uintptr_t)e == g_ed.ghost || (void*)(uintptr_t)e == skipEnt) continue;
        const float p[3] = { Rd<float>(e + 0x40), Rd<float>(e + 0x44), Rd<float>(e + 0x48) }; if (fabsf(p[0] - at[0]) > 40 || fabsf(p[1] - at[1]) > 40 || fabsf(p[2] - at[2]) > 8) continue;
        auto nm = g_names.find(Rd<uint64_t>(rec + 0xC)); if (nm == g_names.end() || !Joins(nm->second.name)) continue;
        float rows[9]; for (int a = 0; a < 3; ++a) for (int k = 0; k < 3; ++k) rows[a * 3 + k] = Rd<float>(e + 0x10 + 16 * a + 4 * k);
        add(ShapeOf(nm->second.name), p, rows);
    }
    return v;
}
// at: in, the point it is held at (grid and lift in it); out, where its origin goes. yaw: its heading, in and out. turned: how far
// the player has turned it since it met the wall. centre: its middle goes on the point (a carried piece keeps the way it is held).
static int Settle(void* w, uint64_t shape, const std::string& name, float at[3], float& yaw, float lift, float turned, bool centre, int skip, void* skipEnt) {
    const SnapBox* b = ShapeBox(shape); const float* n = g_cursor.n; int how = sFree; if (!b) return how;
    const float level = hypotf(n[0], n[1]);
    if (!g_wet && fabsf(n[2]) < 0.5f && level > 0.1f && HangsOnWall(name)) {
        const float o[3] = { n[0] / level, n[1] / level, 0 }; const WallSide ws = WallSideOf(*b); yaw = atan2f(o[1], o[0]) - ws.yaw + turned; memcpy(at, g_cursor.p, 12); at[2] += lift;
        if (!ws.origin) { const float r = Reach(*b, yaw, o); at[0] += o[0] * r; at[1] += o[1] * r; }
        const float mx = (b->lo[0] + b->hi[0]) / 2, my = (b->lo[1] + b->hi[1]) / 2, c = cosf(yaw), s = sinf(yaw), along = -(mx * c - my * s) * o[1] + (mx * s + my * c) * o[0];   // its middle on the point, along the wall
        at[0] += o[1] * along; at[1] -= o[0] * along; return sWall;
    }
    if (centre) { const auto md = Middle(shape); const float c = cosf(yaw), s = sinf(yaw); at[0] -= md.first * c - md.second * s; at[1] -= md.first * s + md.second * c; }
    if (!g_wet && n[2] < -0.5f) { at[2] = g_cursor.p[2] - HangDrop(*b) + lift; return sRoof; }
    if (centre && !g_wet && n[2] > 0.7f) at[2] += StandUp(shape);   // on ground or a floor; not on a wall or in the water
    if (centre && !g_wet && level > 0.85f && PieceKind(name) == cProps && b->hi[0] - b->lo[0] < 4 && b->hi[1] - b->lo[1] < 4) {   // things stand against a wall, not halfway in it
        const float o[3] = { n[0] / level, n[1] / level, 0 }, in = Reach(*b, yaw, o) - ((at[0] - g_cursor.p[0]) * o[0] + (at[1] - g_cursor.p[1]) * o[1]); if (in > 0) { at[0] += o[0] * in; at[1] += o[1] * in; }
    }
    if (g_joinOn && Joins(name) && SnapSized(*b)) { float q[3] = { at[0], at[1], at[2] - lift }; if (SnapTo(*b, Neighbours(w, at, skip, skipEnt), q, yaw)) { at[0] = q[0]; at[1] = q[1]; at[2] = q[2] + lift; how = sJoined; } }
    return how;
}
static float g_wallFrom; static bool g_onWall;   // the turn in hand when the piece met the wall
static float SettleHand(void* w, const LibItem& li, float at[3]) {   // returns the turn it gets for this frame
    const bool prop = li.kind == "prop" || li.kind == "thing" || li.kind.empty(); const uint64_t shape = prop ? PieceShape(li.id) : 0; g_settled = sFree;
    auto lean = [&](float y) { if (prop && g_slopeOn) { g_tiltP = g_tiltR = 0; if (g_cursor.ok && !g_wet && g_cursor.n[2] > 0.35f) SlopeLean(g_cursor.n, y, g_tiltP, g_tiltR); } };
    if (!g_cursor.ok || !shape) {
        const auto md = Middle(li.id); const float c = cosf(g_ed.yaw), s = sinf(g_ed.yaw); at[0] -= md.first * c - md.second * s; at[1] -= md.first * s + md.second * c;
        if (!g_wet && g_cursor.n[2] > 0.7f && li.kind != "set") at[2] += StandUp(li.id);   // a house keeps its footings in the ground g_onWall = false; lean(g_ed.yaw); return g_ed.yaw;
    }
    const float base = li.templ ? atan2f(li.rows[1], li.rows[0]) : 0;   // a copy of an object near by starts with that one's heading
    float yaw = g_ed.yaw + base; g_settled = Settle(w, shape, li.templ ? g_names[li.id].name : li.name, at, yaw, g_ed.lift, g_onWall ? g_ed.yaw - g_wallFrom : 0, true, -1, nullptr);
    if (g_settled == sWall && !g_onWall) g_wallFrom = g_ed.yaw; g_onWall = g_settled == sWall; lean(yaw - base); return yaw - base;
}

struct Carry { bool on = false, moved = false; float off[2] = {}, lift = 0, at[3] = {}, m[16] = {}, p0[3] = {}, yaw = 0, wallFrom = 0; bool onWall = false; };   // yaw: the heading the player gave it
static Carry g_carry; static bool CarryingPiece(int i) { return g_carry.on && i == g_sel.pi; }
static void CarryKeep() { if (g_sel.ent) memcpy(g_carry.m, (void*)((uintptr_t)g_sel.ent + 0x10), 64); if (g_sel.pi >= 0) memcpy(g_carry.p0, g_ed.placed[g_sel.pi].p, 12); }
static void CarryRest() {   // back where its record has it
    if (g_sel.ent) SetPos(g_sel.ent, &g_carry.m[12]);
    if (g_sel.pi >= 0 && g_sel.pi < g_ed.nPlaced) memcpy(g_ed.placed[g_sel.pi].p, g_carry.p0, 12);
}
static void EditSel(uint16_t b, uint16_t down, const Pad* p = nullptr) { static const Pad none{}; if (g_sel.pi >= 0) EditPlaced(p ? p : &none, b, down); else if (g_sel.ent) EditSelected(p ? p : &none, b, down); }
static void CarryEdit(uint16_t b, uint16_t down) { CarryRest(); EditSel(b, down); if (Selected()) CarryKeep(); else g_carry.on = false; }
static std::string SelName() { return FriendlyName(g_sel.pi >= 0 && g_sel.pi < g_ed.nPlaced ? g_ed.placed[g_sel.pi].label : g_sel.ent ? Pretty(g_names[g_sel.id].name) : std::string()); }
static float CarryHeading() { const float* m = g_sel.ent ? (const float*)((uintptr_t)g_sel.ent + 0x10) : nullptr; return m ? atan2f(m[1], m[0]) : g_sel.pi >= 0 ? g_ed.placed[g_sel.pi].yaw : 0; }
static std::string CarryName() { return g_sel.pi >= 0 ? g_ed.placed[g_sel.pi].label : g_names[g_sel.id].name; }
static uint64_t CarryShape() { return g_sel.pi >= 0 ? PieceShape(g_ed.placed[g_sel.pi].id) : PieceShape(g_sel.id); }
static bool CarryUpright() { if (g_sel.pi >= 0) return !g_ed.placed[g_sel.pi].tilted && !Walker(g_ed.placed[g_sel.pi]); const float* m = (const float*)((uintptr_t)g_sel.ent + 0x10); return fabsf(m[2]) < 0.03f && fabsf(m[6]) < 0.03f; }
static void PickUp() {
    g_sel = g_hover; g_hover = {}; g_carry = {}; g_carry.on = true; UndoMark(); CarryKeep();
    const float* o = g_sel.ent ? &g_carry.m[12] : g_carry.p0; memcpy(g_carry.at, o, 12);
    // where the view meets the height the piece stands at: it is held there, so it does not jump
    const float t = fabsf(g_camFwd[2]) > 0.05f ? (o[2] - g_cam.pos[2]) / g_camFwd[2] : -1;
    if (t > 0 && t < 200) for (int k = 0; k < 2; ++k) { const float d = o[k] - (g_cam.pos[k] + g_camFwd[k] * t); g_carry.off[k] = d > 15 ? 15 : d < -15 ? -15 : d; }
    // how high it stands over the ground under it
    if (g_sel.ent) SetPos(g_sel.ent, std::array<float, 3>{ o[0], o[1], o[2] - 500 }.data());
    Cursor c{}; const float a[3] = { o[0], o[1], o[2] + 1.0f }, b[3] = { o[0], o[1], o[2] - 6.0f }; if (CastRay(a, b, c)) g_carry.lift = o[2] - c.p[2];
    g_carry.yaw = CarryHeading(); { const std::string nm = CarryName(); if (HangsOnWall(nm) && g_carry.lift > 0.3f) g_carry.lift = StandUp(CarryShape()); }   // off a wall: on the ground it stands
    CarryRest(); Log("carry: %s, %.2f m over the ground", SelName().c_str(), g_carry.lift);
}
static void CarryFrame(void* w) {
    if (!g_carry.on) return;
    if (g_cursor.ok) {
        float at[3] = { g_cursor.p[0] + g_carry.off[0], g_cursor.p[1] + g_carry.off[1], g_cursor.p[2] + g_carry.lift };
        if (const int g = kSnaps[g_snapAt]) for (int k = 0; k < 2; ++k) at[k] = floorf(at[k] / g + 0.5f) * g;
        g_settled = sFree;
        if (const uint64_t shape = CarryUpright() ? CarryShape() : 0) {
            float yaw = g_carry.yaw; g_settled = Settle(w, shape, CarryName(), at, yaw, g_carry.lift, g_carry.onWall ? g_carry.yaw - g_carry.wallFrom : 0, false, g_sel.pi, g_sel.ent);
            if (g_settled == sWall) { if (!g_carry.onWall) g_carry.wallFrom = g_carry.yaw; }
            if (g_settled == sWall || g_settled == sRoof) at[2] -= StandUp(shape);   // the lift it has on the ground is no height on a wall
            g_carry.onWall = g_settled == sWall;
            float d = yaw - CarryHeading(); d -= floorf(d / 6.2831853f + 0.5f) * 6.2831853f;
            if (fabsf(d) > 0.004f) { g_turnOnce = d; CarryEdit(0, 0x8000); g_turnOnce = 0; UndoMerge(); if (!g_carry.on) return; }
        }
        memcpy(g_carry.at, at, 12); g_carry.moved = true;
    }
    if (g_sel.ent) SetPos(g_sel.ent, g_carry.at); if (g_sel.pi >= 0) memcpy(g_ed.placed[g_sel.pi].p, g_carry.at, 12);
}
static void CarryDrop() {
    if (!g_carry.on) return;
    const std::string nm = SelName(); CarryRest();
    if (g_carry.moved) { Cursor keep = g_cursor; memcpy(g_cursor.p, g_carry.at, 12); g_cursor.ok = 1; EditSel(0, 0x1000); g_cursor = keep; }
    UndoMerge();   // one undo takes the whole move back
    g_carry.on = false; g_sel = {}; Toast(false, "Put down: %s", nm.c_str());
}
static void CarryBack(void* w) {
    if (!g_carry.on) return;
    const std::string nm = SelName(); CarryRest(); g_carry.on = false;
    UndoMerge(); if (g_pundo.size() > g_undoPu) UndoPlacedEdit(w); if (g_cundo.size() > g_undoCu) UndoWorldEdit(w);   // turned on the way: that goes back too
    g_sel = {}; Toast(false, "Back in its place: %s", nm.c_str());
}
static void LetGo(void* w) { if (g_carry.on) { if (g_carry.moved) CarryDrop(); else CarryBack(w); } g_walk = false; g_sel = {}; }   // before a menu, play or leaving
// The ray for the cursor must not stop at the carried piece itself, or it would climb towards the camera.
static void CarryAside(bool aside) { if (g_carry.on && g_sel.ent) __try { float p[3]; memcpy(p, g_carry.at, 12); if (aside) p[2] -= 500; SetPos(g_sel.ent, p); } __except (1) { g_carry.on = false; g_sel = {}; } }

static void CarryLost() {   // the editor closes with a piece on the way: back in its place, if its world is still there
    void* w = ((void*(__cdecl*)())0x54D4D0)(); if (g_carry.on && w && w == g_sessW) __try { CarryRest(); } __except (1) {}
    g_carry.on = false; g_sel = {}; g_hover = {};
}

static FlowHand HandNow() {
    if (g_carry.on) return hCarry; if (g_walk) return hPath;
    const LibItem* l = InHand(); return !l ? hEmpty : IsBrush(*l) ? hBrush : IsPath(*l) ? hPath : hPiece;
}
static void OpenMaps(bool over);   // maps_game.inl
static bool GroundHere();   // ground that is shown live lies under the cursor

// ---- Adjust and Menu: lists of rows
enum RowId { rNone, rTurn, rTurnStep, rJoin, rSlope, rHeight, rLeanF, rLeanS, rGrid, rDetail, rStraight, rChain, rSize, rMaterial, rGroundDo, rThrowSet, rEdgeClear, rWalk, rOwnWalk, rGather, rMakeSet,
    rSave, rSaveReload, rPlay, rPage, rExit, rHome, rMaps, rTime, rClock, rWeather, rFog, rAir, rName, rStart, rEdge, rGoal, rReward, rQuestItem, rFire, rCheckAt, rRoadLevel };
struct Row { RowView v{}; int id = rNone, n = 0; };
enum MenuPage { mRoot, mWeather, mSetup, mQuest, mVersions, mCheck, mPages };
static std::vector<Row> g_rows; static int g_page, g_rowAt[mPages], g_adjAt; static bool g_adjSel;   // g_adjSel: Adjust is on a piece under the cursor, not in hand
static char g_title2[48], g_note[200];
static Row& AddRow(int id, const char* label, const char* value = "", int n = 0) { Row r; r.id = id; r.n = n; strncpy_s(r.v.label, label, _TRUNCATE); strncpy_s(r.v.value, value, _TRUNCATE); g_rows.push_back(r); return g_rows.back(); }
static void SetRow(int id, const char* label, const char* fmt, ...) { char t[48]; va_list a; va_start(a, fmt); _vsnprintf_s(t, _TRUNCATE, fmt, a); va_end(a); AddRow(id, label, t).v.set = true; }
static bool SwapCan();   // swap_game.inl
static float Deg(float r) { float d = fmodf(r * 57.2958f, 360.0f); if (d < -0.5f) d += 360; return d; }
static int KindAt(const char* kind, int k) { for (int i = 0; i < (int)g_ed.lib[kTabWeather].size(); ++i) if (g_ed.lib[kTabWeather][i].kind == kind && k-- == 0) return i; return -1; }   // the k-th item of a kind
static int KindIs(const char* kind) {   // which of them is set now, -1: none
    for (int k = 0, i; (i = KindAt(kind, k)) >= 0; ++k) { const LibItem& l = g_ed.lib[kTabWeather][i];
        if (!strcmp(kind, "weather") ? (LONG)l.src[0] == g_set.weather : !strcmp(kind, "fog") ? (l.src[0] < 0 ? g_set.fog < 0 : (LONG)(l.src[0] * 1000) == g_set.fog) : (LONG)l.src[0] == g_air) return k; }
    return -1;
}
static std::string KindValue(const char* kind) { const int k = KindIs(kind); if (k < 0) return "The game's own"; const std::string& n = g_ed.lib[kTabWeather][KindAt(kind, k)].name; return Capital(n.substr(n.find(": ") + 2)); }

static const std::string& li_name(const LibItem& l) { return l.templ ? g_names[l.id].name : l.name; }
static void AdjustRows() {
    g_rows.clear(); strcpy_s(g_title2, "Adjust"); g_note[0] = 0; char t[48];
    if (Selected()) {
        strncpy_s(g_title2, SelName().c_str(), _TRUNCATE);
        const bool mine = g_sel.pi >= 0 && g_sel.pi < g_ed.nPlaced; const float* m = g_sel.ent ? (const float*)((uintptr_t)g_sel.ent + 0x10) : nullptr;
        const bool walker = mine && Walker(g_ed.placed[g_sel.pi]);
        if (walker) { AddRow(rWalk, "Give this soldier a walk"); if (!g_ed.placed[g_sel.pi].route.empty()) AddRow(rOwnWalk, "Let him walk his own way"); }
        SetRow(rTurn, "Fine turn", "%.0f\xC2\xB0", Deg(mine ? g_ed.placed[g_sel.pi].yaw : m ? atan2f(m[1], m[0]) : 0));
        if (g_carry.on) SetRow(rHeight, "Height", "%.2f m", g_carry.lift); else SetRow(rHeight, "Height", "5 cm");
        if (!walker) { SetRow(rLeanF, "Lean forward", "5\xC2\xB0"); SetRow(rLeanS, "Lean sideways", "5\xC2\xB0"); }
        int d = -1; if (mine) { const auto& v = PlacedLines(); const int li = PipeLine(v, g_sel.pi); const size_t q = li >= 0 ? v[li].find("|l:") : std::string::npos; if (q != std::string::npos) d = atoi(v[li].c_str() + q + 3) % kDetails; }
        else { auto it = g_changes.find(g_sel.id); d = it != g_changes.end() ? it->second.detail : 0; }
        if (d >= 0) SetRow(rDetail, "Seen from far", "%s", kDetailNames[d]);
        if (!g_carry.on && !walker) {
            const unsigned k = (unsigned)(g_gather.size() + g_gatherObj.size()); AddRow(rGather, mine && Gathered(g_ed.placed[g_sel.pi]) ? "Take out of the new set" : "Add to a new set");
            if (k) { sprintf_s(t, "%u and this one", k); AddRow(rMakeSet, "Make the set", t); }
        }
        return;
    }
    const LibItem* l = InHand(); if (!l) return;
    if (l->kind == "edge") { if (!g_edge.empty()) AddRow(rEdgeClear, "Remove the play area"); return; }
    if (l->kind == "road") { SetRow(rRoadLevel, "Level the ground", "%s", g_roadLevel ? "Yes" : "No"); return; }
    if (l->kind == "goal") return;
    if (IsBrush(*l)) {
        SetRow(rSize, "Size", "%.0f m", g_brushR * 2);
        if (l->kind == "surface") SetRow(rGroundDo, "A button", "%s", kGroundDo[g_groundDo].name);
        if (l->kind == "surface") SetRow(rMaterial, "Material", "%s", Capital(strchr(kSurfaces[(int)l->src[0]].name, ' ') + 1).c_str());
        return;
    }
    SetRow(rTurn, "Fine turn", "%.0f\xC2\xB0", Deg(g_ed.yaw)); if (l->kind == "start") return;
    SetRow(rHeight, "Height", "%.2f m", g_ed.lift);
    if (l->kind == "prop" || l->kind == "thing" || l->kind.empty()) { SetRow(rLeanF, "Lean forward", "%.0f\xC2\xB0", g_tiltP * 57.2958f); SetRow(rLeanS, "Lean sideways", "%.0f\xC2\xB0", g_tiltR * 57.2958f); }
    SetRow(rTurnStep, "X and Y turn it by", "%d\xC2\xB0", kTurns[g_turnAt]);
    if (Joins(li_name(*l))) SetRow(rJoin, "Join to its neighbour", "%s", g_joinOn ? "Yes" : "No");
    if (l->kind == "prop" || l->kind == "thing" || l->kind.empty()) SetRow(rSlope, "Lean with the slope", "%s", g_slopeOn ? "Yes" : "No");
    if (kSnaps[g_snapAt]) SetRow(rGrid, "Grid", "%d m", kSnaps[g_snapAt]); else SetRow(rGrid, "Grid", "Off");
    if (!IsLife(*l) && l->kind != "set") SetRow(rDetail, "Seen from far", "%s", kDetailNames[g_ed.detail]);
    if (g_tab == kTabCaves) SetRow(rChain, "Cave pieces", g_chainOn ? "Join end to end" : "Go anywhere");
    if (l->kind == "set" && l->src[1] > 0) {} else if (l->kind == "set") AddRow(rThrowSet, "Throw this set away"); else AddRow(rStraight, "Stand straight again");
}
static void CheckRows(); static void CheckGo(int n); static void CheckStart(bool tell);   // check_game.inl
static void MenuRows() {
    g_rows.clear(); g_note[0] = 0; char t[64];
    auto page = [&](const char* label, int p, const char* value = "") { AddRow(rPage, label, value, p).v.more = true; };
    switch (g_page) {
    case mRoot: {
        strncpy_s(g_title2, g_title.empty() ? (g_app == 1 ? "Your map" : "Caribbean Sea") : g_title.c_str(), _TRUNCATE);
        AddRow(rPlay, "Try it here"); AddRow(rSaveReload, g_app == 1 && SwapCan() ? "Save and see it" : "Save and restart the game").v.off = g_saveState == 1; AddRow(rSave, "Save and go on building").v.off = g_saveState == 1;
        page("Time and weather", mWeather); page("Map setup", mSetup);
        if (g_qsteps.empty()) t[0] = 0; else sprintf_s(t, "%u step%s", (unsigned)g_qsteps.size(), g_qsteps.size() == 1 ? "" : "s"); page("Quest", mQuest, t);
        if (g_ed.nPlaced) page("Check the map", mCheck);
        AddRow(rMaps, "My maps").v.more = true; if (OwnMap()) AddRow(rHome, "Go back to the Caribbean"); AddRow(rExit, "Leave the editor");
        strcpy_s(g_note, g_saveState == 1 ? "Saving now. You can close this and go on building." : g_editGen != g_savedGen ? "Everything you do is kept by itself. A save builds it into the game (two to three minutes, and you can go on): people, animals and ships come to life after it." : "Everything is saved."); break; }
    case mWeather: {
        strcpy_s(g_title2, "Time and weather"); const int mins = (int)(*kGameHour * 60 + 0.5f);
        SetRow(rTime, "Time", "%02d:%02d", mins / 60 % 24, mins % 60); SetRow(rClock, "Clock", g_holdHour >= 0 ? "Stands still" : "Runs");
        SetRow(rWeather, "Weather", "%s", KindValue("weather").c_str()); SetRow(rFog, "Fog", "%s", KindValue("fog").c_str()); SetRow(rAir, "Colour of the haze", "%s", KindValue("air").c_str());
        strcpy_s(g_note, "You see it at once. It stays with the map when you save."); break; }
    case mSetup:
        strcpy_s(g_title2, "Map setup"); AddRow(rName, "Name", g_naming ? (g_title + "_").c_str() : g_title.empty() ? "Not set" : g_title.c_str());
        if (OwnMap()) AddRow(rStart, "Where Edward arrives", g_startOk ? "Set" : "The game's choice");
        AddRow(rEdge, "Draw the play area", g_edgeClosed ? "Set" : g_edge.empty() ? "" : "Not closed yet"); if (!g_edge.empty()) AddRow(rEdgeClear, "Remove the play area");
        page("Older versions and sharing", mVersions); strcpy_s(g_note, g_naming ? "Type the name on the keyboard, then press A." : "Edward gets ten seconds to turn back when he leaves the play area."); break;
    case mQuest: {
        strcpy_s(g_title2, "Quest"); int n = 0;
        for (auto& q : g_qsteps) { sprintf_s(t, "%d.  %s", ++n, kQText[q.kind]); AddRow(rNone, t).v.off = true; }
        for (int i = 0; i < (int)g_ed.lib[kTabQuests].size(); ++i) { const LibItem& l = g_ed.lib[kTabQuests][i]; if (l.kind != "goal") continue; const int k = (int)l.src[0];
            if (k == 5) { sprintf_s(t, "%d reales", g_qReward); AddRow(rReward, "Reward", t, i).v.set = true; continue; }
            if (k == 6) { if (!g_qsteps.empty()) AddRow(rGoal, "Clear the quest", "", i); continue; }
            static const char* const nm[] = { "", "Add: go to a place", "Add: find the quest items", "Add: defeat the soldiers", "Add: wait 30 seconds" }; AddRow(rGoal, nm[k], "", i); }
        if (!g_shelf[cQuest].empty()) AddRow(rQuestItem, "Put down a quest item"); strcpy_s(g_note, "The steps are done in order, after a save and a restart."); break; }
    case mCheck: CheckRows(); break;
    case mVersions:
        strcpy_s(g_title2, "Older versions");
        for (int i = 0; i < (int)g_ed.lib[kTabWeather].size(); ++i) if (g_ed.lib[kTabWeather][i].kind == "share") AddRow(rFire, "Make a copy to send to a friend", "", i);
        for (int i = 0; i < (int)g_ed.lib[kTabWeather].size() && g_rows.size() < kRows; ++i) { const LibItem& l = g_ed.lib[kTabWeather][i]; if (l.kind == "load") AddRow(rFire, l.name.c_str(), "", i); }
        strcpy_s(g_note, "Every save keeps the version before it. Opening one backs up this map first, builds it and restarts the game."); break;
    }
}
static int& RowAt() { return g_flow.mode == fMenu ? g_rowAt[g_page] : g_adjAt; }
static void NextRow(int from, int d) { int& at = RowAt(); const int n = (int)g_rows.size(); at = from; for (int k = 0; k < n && at >= 0 && at < n && g_rows[at].id == rNone; ++k) at = (at + d + n) % n; }   // lines to read only are stepped over
static void FireKind(const char* kind, int d) {   // the next / last one of a kind takes effect
    int n = 0; while (KindAt(kind, n) >= 0) ++n; if (!n) return;
    const int k = KindIs(kind); g_fireTab = kTabWeather; g_fireItem = KindAt(kind, k < 0 ? (d > 0 ? 0 : n - 1) : (k + d + n) % n);
}
static bool Sure(int id) {   // A twice within 4 s for what throws work away
    static int last; static DWORD at; if (last == id && GetTickCount() - at < 4000) { last = 0; return true; }
    last = id; at = GetTickCount(); Toast(true, "Press A again to do it"); return false;
}
static void OpenLibrary(int cat) { if (cat >= 0) g_catAt = cat; g_query.clear(); g_searching = false; if (cat >= 0) { g_crumb.clear(); g_tileAt = 0; } BuildShelves(); FillRecent(); if (g_shelf[g_catAt].empty()) { g_catAt = cBuildings; g_crumb.clear(); g_tileAt = 0; } g_flow.go(fLibrary); }

static void AdjustDone() { if (g_adjSel) { UndoMerge(); g_sel = {}; } g_adjSel = false; }
// One row used: d = -1 / +1 its value, 0 = A. Returns the old buttons the tools act on.
static uint16_t UseRow(const Row& r, int d) {
    const int s = d ? d : 1; const bool sel = Selected();
    auto edit = [&](uint16_t eb, uint16_t ed) { if (g_carry.on) CarryEdit(eb, ed); else EditSel(eb, ed); };
    switch (r.id) {
    case rTurnStep: g_turnAt = (g_turnAt + s + 4) % 4; g_turnStep = kTurns[g_turnAt] * 0.0174533f; break;
    case rJoin: g_joinOn = !g_joinOn; break;
    case rRoadLevel: g_roadLevel = !g_roadLevel; break;
    case rSlope: g_slopeOn = !g_slopeOn; if (!g_slopeOn) g_tiltP = g_tiltR = 0; break;
    case rTurn: if (g_carry.on) g_carry.yaw += s * 0.0174533f; if (sel) edit(0x0100, s < 0 ? 0x4000 : 0x8000); else g_ed.yaw += s * 0.0174533f; break;
    case rHeight:
        if (g_carry.on) g_carry.lift += s * 0.05f; else if (!sel) g_ed.lift += s * 0.05f;
        else { Pad q{}; (s > 0 ? q.rt : q.lt) = 255; const float keep = g_dt; g_dt = 0.05f / 3; EditSel(0x0200, 0, &q); EditSel(0, 0); g_dt = keep; } break;   // RB + trigger for 5 cm, then let go
    case rLeanF: if (sel) edit(0x0100, s < 0 ? 0x0001 : 0x0002); else g_tiltP += s * 0.0872665f; break;
    case rLeanS: if (sel) edit(0x0100, s < 0 ? 0x0004 : 0x0008); else g_tiltR += s * 0.0872665f; break;
    case rGrid: g_snapAt = (g_snapAt + s + 4) % 4; break;
    case rDetail: if (sel) edit(0, 0x0080); else g_ed.detail = (g_ed.detail + s + kDetails) % kDetails; break;
    case rStraight: g_tiltP = g_tiltR = 0; g_ed.yaw = 0; g_ed.lift = 0; break;
    case rChain: g_chainOn = !g_chainOn; if (!g_chainOn) g_chain.ok = false; break;
    case rSize: g_brushR = (std::max)(1.0f, (std::min)(60.0f, g_brushR + s * 0.5f)); break;
    case rMaterial: { const float mk = g_ed.lib[g_tab][g_item].src[1]; const int n = (int)(sizeof kSurfaces / sizeof *kSurfaces), k = ((int)g_ed.lib[g_tab][g_item].src[0] + s + n) % n;
        for (int i = 0; i < (int)g_ed.lib[g_tab].size(); ++i) { const LibItem& l = g_ed.lib[g_tab][i]; if (l.kind == "surface" && (int)l.src[0] == k && l.src[1] == mk) { g_item = i; break; } } break; }
    case rThrowSet: if (!d && Sure(r.id)) { const int si = (int)g_ed.lib[g_tab][g_item].src[0]; if (si >= 0 && si < (int)g_sets.size()) { const std::string nm = g_sets[si].name; g_sets.erase(g_sets.begin() + si); KeepSets(); SetItems(); g_hand = false; g_flow.go(fBuild); Toast(false, "Set %s thrown away (what it put down stays)", nm.c_str()); } } break;
    case rEdgeClear: if (!d && Sure(r.id)) { g_edge.clear(); g_edgeClosed = false; KeepEdge(); Toast(false, "Play area removed"); } break;
    case rWalk: if (!d) { const Sel who = g_sel; if (g_carry.on) CarryDrop(); else AdjustDone(); g_sel = who; g_walk = true; g_flow.go(fBuild); } break;
    case rOwnWalk: if (!d) edit(0x0200, 0x0080); break;
    case rGather: if (!d) { edit(0x0200, 0x4000); AdjustDone(); g_flow.go(fBuild); } break;
    case rMakeSet: if (!d) { edit(0x0200, 0x8000); AdjustDone(); g_flow.go(fBuild); } break;
    case rCheckAt: if (!d) CheckGo(r.n); break;
    case rSave: case rSaveReload: if (!d) { if (g_saveState == 1) Toast(true, "Still saving the last time"); else { CheckStart(true); g_wantSave = r.id == rSave ? 1 : 2; g_flow.go(fBuild); Toast(false, r.id == rSave ? "Saving. You can go on building" : g_app == 1 && SwapCan() ? "Saving. You go to the new version when it is done" : "Saving. The game restarts when it is done"); } } break;
    case rPlay: if (!d) { g_flow.go(fBuild); return 0x0020; } break;
    case rMaps: if (!d) OpenMaps(true); break;
    case rGroundDo: g_groundDo = (g_groundDo + s + kGroundDoN) % kGroundDoN; break;
    case rHome: if (!d) { if (g_saveState == 1) { Toast(true, "Still saving. Go back when it is done"); break; } g_flow.go(fBuild); g_wantAt = GetTickCount(); InterlockedExchange(&g_wantApp, 2); return 0x0010; } break;
    case rExit: if (!d) { g_flow.go(fBuild); return 0x0010; } break;
    case rPage: if (d >= 0) { g_page = r.n; MenuRows(); NextRow(g_rowAt[g_page] < (int)g_rows.size() ? g_rowAt[g_page] : 0, 1); } break;
    case rTime: { int best = -1; float bd = 1e9f; for (int k = 0, i; (i = KindAt("time", k)) >= 0; ++k) { const float h = g_ed.lib[kTabWeather][i].src[0]; if (h < 0) continue; float q = fmodf((h - *kGameHour) * s + 48, 24.0f); if (q < 0.02f || q > 23.98f) q = 24; if (q < bd) { bd = q; best = i; } } if (best >= 0) { g_fireTab = kTabWeather; g_fireItem = best; } break; }
    case rClock: for (int k = 0, i; (i = KindAt("time", k)) >= 0; ++k) if (g_ed.lib[kTabWeather][i].src[0] == (g_holdHour >= 0 ? -1.0f : -2.0f)) { g_fireTab = kTabWeather; g_fireItem = i; } break;
    case rWeather: FireKind("weather", s); break; case rFog: FireKind("fog", s); break; case rAir: FireKind("air", s); break;
    case rName: if (!d) { g_fireTab = kTabWeather; g_fireItem = KindAt("name", 0); } break;
    case rStart: case rEdge: if (!d) { for (int T : { kTabWeather, kTabTerrain }) for (int i = 0; i < (int)g_ed.lib[T].size(); ++i) if (g_ed.lib[T][i].kind == (r.id == rStart ? "start" : "edge")) { TakeInHand(T, i); g_flow.go(fBuild); return 0; } } break;
    case rGoal: if (!d) { if ((int)g_ed.lib[kTabQuests][r.n].src[0] == 1) { TakeInHand(kTabQuests, r.n); g_flow.go(fBuild); } else if ((int)g_ed.lib[kTabQuests][r.n].src[0] != 6 || Sure(r.id)) { g_fireTab = kTabQuests; g_fireItem = r.n; } } break;
    case rReward: g_fireTab = kTabQuests; g_fireItem = r.n; break;
    case rQuestItem: if (!d) OpenLibrary(cQuest); break;
    case rFire: if (!d) { g_fireTab = kTabWeather; g_fireItem = r.n; } break;
    }
    return 0;
}

// The pad's frame. Returns the buttons the tools below act on (0x1000 use, 0x2000 undo, with 0x0200 in `b` redo, 0x0020 play, 0x0010 leave).
static uint16_t PadFrame(void* w, const Pad* p, uint16_t held, uint16_t& b) {
    b = 0; uint16_t down = 0; g_fireTab = -1; g_nameEnd = false;
    if (g_jumpTab >= 0) { TakeInHand(g_jumpTab, g_jumpItem); g_jumpTab = -1; }   // a copy, or a new set
    if (g_carry.on && !Selected()) g_carry.on = false;                         // its area unloaded
    if (g_walk && g_sel.pi < 0) g_walk = false;
    BuildShelves();
    // an empty hand lights up what it is on
    if (g_flow.mode == fBuild && HandNow() == hEmpty) {
        static DWORD at; if (GetTickCount() - at > 120) { at = GetTickCount(); g_hover = Aim(w); }
        g_hoverName.clear(); if (g_hover.pi >= g_ed.nPlaced) g_hover = {};
        if (g_hover.pi >= 0) g_hoverName = FriendlyName(g_ed.placed[g_hover.pi].label); else if (g_hover.ent) { auto nm = g_names.find(g_hover.id); if (nm != g_names.end()) g_hoverName = FriendlyName(Pretty(nm->second.name)); }
    } else { g_hover = {}; g_hoverName.clear(); }
    if (g_flow.mode == fMenu) MenuRows(); else if (g_flow.mode == fAdjust) AdjustRows(); else g_rows.clear();
    if (RowAt() >= (int)g_rows.size()) RowAt() = g_rows.empty() ? 0 : (int)g_rows.size() - 1;
    if (g_searching) {
        PollKeys(); char t[64] = ""; if (g_typeCsOk) { EnterCriticalSection(&g_typeCs); strcpy_s(t, g_typed); g_typed[0] = 0; LeaveCriticalSection(&g_typeCs); }
        bool ch = false; for (char* c = t; *c; ++c) { if (*c == '\n') { g_searching = false; break; } if (*c == '\b') { if (!g_query.empty()) { g_query.pop_back(); ch = true; } } else if (g_query.size() < 40) { g_query += *c; ch = true; } }
        if (ch) Find();
    }
    FlowIn in; in.held = held; in.sx = p ? Axis(p->lx) : 0; in.sy = p ? Axis(p->ly) : 0; in.dt = g_dt; in.hand = HandNow(); in.hover = g_hover.ent || g_hover.pi >= 0; { const LibItem* l = InHand(); in.ground = l && l->kind == "surface" && !Selected(); } in.typing = g_naming || g_searching;
    if (g_flow.mode == fLibrary) { in.tiles = (int)Tiles().size(); if (g_tileAt >= in.tiles) g_tileAt = 0; in.tile = g_tileAt; in.cols = kLibCols; }
    in.rows = (int)g_rows.size(); in.row = RowAt();
    const FlowOut o = g_flow.step(in); const LibItem* li = InHand();
    if (o.lift != 0) { float& l = g_carry.on ? g_carry.lift : g_ed.lift; l += o.lift * 1.5f * g_dt; }
    if (o.size != 0) g_brushR = (std::max)(1.0f, (std::min)(60.0f, g_brushR + o.size * 9.0f * g_dt));
    if (o.useHeld) b |= 0x1000;
    switch (o.act) {
    case aPick: PickUp(); break;
    case aDelete: g_sel = g_hover; g_hover = {}; EditSel(0x0200, 0x2000); g_sel = {}; break;
    case aCopy: if (g_hover.pi >= 0) { const PlacedRec& r = g_ed.placed[g_hover.pi]; CopyToHand(r.label, r.id, r.yaw); } else { const float* m = (const float*)((uintptr_t)g_hover.ent + 0x10); std::string lb; const std::string& raw = g_names[g_hover.id].name; const uint64_t id = CatalogIdFor(raw, lb); CopyToHand(id ? lb : Pretty(raw), id ? id : g_hover.id, atan2f(m[1], m[0])); } break;
    case aUse: if (g_carry.on) CarryDrop(); else if (g_walk) EditSel(0x0200, 0x4000); else { down |= 0x1000; g_groundAlt = o.n; if (li) Used(*li); } break;
    case aPutAway: if (g_carry.on) CarryBack(w); else if (g_walk) { g_walk = false; g_sel = {}; Toast(false, "The walk is set"); } else if (g_roadOk) { g_roadOk = false; Toast(false, "Road ended"); } else g_hand = false; break;
    case aTurnLeft: case aTurnRight: { const bool l = o.act == aTurnLeft; if (g_carry.on) { g_carry.yaw += l ? -g_turnStep : g_turnStep; if (!CarryUpright() || !CarryShape()) CarryEdit(0, l ? 0x4000 : 0x8000); } else g_ed.yaw += l ? -g_turnStep : g_turnStep; break; }
    case aUndo: if (g_carry.on) CarryBack(w); else down |= 0x2000; break;
    case aRedo: if (!g_carry.on) { down |= 0x2000; b |= 0x0200; } break;
    case aPlay: LetGo(w); down |= 0x0020; break;
    case aLibOpen: LetGo(w); OpenLibrary(-1); break;
    case aLibClose: g_searching = false; g_query.clear(); g_flow.go(fBuild); break;
    case aLibBack: if (Finding()) { g_query.clear(); g_tileAt = 0; } else if (!g_crumb.empty()) { g_crumb.clear(); g_tileAt = g_tileBack; } else g_flow.go(fBuild); break;
    case aLibCat: { const auto v = ShownCats(); int k = 0; while (k < (int)v.size() && v[k] != g_catAt) ++k; g_catAt = v[(k + o.n + v.size()) % v.size()]; g_query.clear(); g_crumb.clear(); g_tileAt = 0; break; }
    case aLibMove: g_tileAt = o.n; break;
    case aLibSearch: g_searching = true; g_query.clear(); g_found.clear(); g_crumb.clear(); g_tileAt = 0; if (g_typeCsOk) { EnterCriticalSection(&g_typeCs); g_typed[0] = 0; LeaveCriticalSection(&g_typeCs); } break;
    case aLibTake: { const Tile t = Tiles()[g_tileAt]; if (t.of.size() > 1) { const bool f = Finding(); OpenLooks(t); if (f) { g_query.clear(); g_tileBack = 0; } } else { TakeInHand(t.of[0].first, t.of[0].second); g_query.clear(); g_flow.go(fBuild); } break; }
    case aAdjOpen: g_adjSel = !g_carry.on && !g_walk && in.hand == hEmpty; if (g_adjSel) { g_sel = g_hover; g_hover = {}; UndoMark(); } AdjustRows(); g_adjAt = 0;
        if (g_rows.empty()) { Toast(false, "Nothing to adjust here"); if (g_adjSel) g_sel = {}; } else g_flow.go(fAdjust); break;
    case aAdjClose: AdjustDone(); g_flow.go(fBuild); break;
    case aMenuOpen: LetGo(w); g_page = mRoot; g_rowAt[mRoot] = 0; MenuRows(); g_flow.go(fMenu); break;
    case aMenuBack: if (g_page != mRoot) { g_page = g_page == mVersions ? mSetup : mRoot; MenuRows(); } else g_flow.go(fBuild); break;
    case aMenuClose: g_flow.go(fBuild); break;
    case aRow: { const int n = (int)g_rows.size(); NextRow(o.n, o.n == (RowAt() + n - 1) % n ? -1 : 1); break; }
    case aRowSet: case aRowUse: { const Row r = g_rows[RowAt()]; if (o.act == aRowSet && !r.v.set) break; down |= UseRow(r, o.act == aRowSet ? o.n : 0); break; }
    case aTypeEnd: if (g_naming) g_nameEnd = true; else { g_searching = false; if (g_query.empty()) g_tileAt = 0; } break;
    case aNothing: Toast(false, "Aim at something, or press RB for the Library"); break;
    case aNone: break;
    }
    if (g_flow.mode == fMenu) MenuRows(); else if (g_flow.mode == fAdjust) AdjustRows();
    if (g_fireTab >= 0) down |= 0x1000;
    return down;
}

static const char* const kSettled[] = { "", "On the wall, facing out", "Hanging under it", "Joined to the piece beside it" };
// What the panel shows. Called with g_viewCs held.
static void FillPanel(const LibItem* li, bool shown) {
    EditorView& v = g_view; v.open = true; v.app = g_app == 1; v.mode = g_flow.mode; v.hand = HandNow();
    strncpy_s(v.mapName, g_title.c_str(), _TRUNCATE); v.placed = g_ed.nPlaced; v.saveState = g_saveState; v.unsaved = g_editGen != g_savedGen; strcpy_s(v.saveWhy, g_saveWhy);
    v.toastAge = g_toastAt ? (int)(GetTickCount() - g_toastAt) : 1 << 30; v.toastBad = g_toastBad; strcpy_s(v.toast, g_toast);
    v.searching = g_searching; strncpy_s(v.query, g_query.c_str(), _TRUNCATE); strncpy_s(v.hoverName, g_hoverName.c_str(), _TRUNCATE); v.hoverOk = !g_hoverName.empty();
    v.cursorOk = g_cursor.ok; memcpy(v.cam, g_cam.pos, 12);
    auto id = [](const LibItem& l) { return l.kind == "quest" && !l.look.empty() ? _strtoui64(l.look.c_str(), nullptr, 16) : l.id; };
    auto mat = [](const LibItem& l) { return l.kind == "surface" ? (int)l.src[0] + 1 : l.kind == "road" ? (int)l.src[0] + 1 : 0; };
    auto colour = [](const LibItem& l) { return l.kind == "surface" ? kSurfaces[(int)l.src[0]].rgb | 0xFF000000u : 0u; };
    auto iconTab = [](const LibItem& l, int tab) { return l.kind == "ground" || l.kind == "road" ? (int)kTabTerrain : tab; };
    // the Library
    v.nItems = 0;
    if (v.mode == fLibrary) {
        const auto cats = ShownCats(); v.nCats = 0; v.cat = 0; for (int c : cats) if (v.nCats < kViewCats) { if (c == g_catAt) v.cat = v.nCats; v.cats[v.nCats] = c; v.catCount[v.nCats++] = (int)g_shelf[c].size(); }
        strncpy_s(v.crumb, Finding() ? "" : g_crumb.c_str(), _TRUNCATE);
        const auto& T = Tiles(); v.nItems = (int)T.size(); v.item = g_tileAt < v.nItems ? g_tileAt : 0; v.winFirst = (std::max)(0, (v.item / kLibCols - 7) * kLibCols);
        for (int i = v.winFirst; i < v.nItems && i < v.winFirst + kWin; ++i) { const int j = i - v.winFirst; const LibItem& l = g_ed.lib[T[i].of[0].first][T[i].of[0].second];
            strncpy_s(v.items[j], T[i].name.c_str(), _TRUNCATE); v.looks[j] = (int)T[i].of.size(); v.keys[j] = PicKey(l); v.ids[j] = id(l); v.tabs[j] = iconTab(l, T[i].of[0].first); v.tileCol[j] = colour(l); v.tileMat[j] = mat(l); }
    }
    // in hand
    char t[96] = ""; const FlowHand h = (FlowHand)v.hand;
    v.handName[0] = 0; v.handKey = -1; v.handId = 0; v.handCol = 0; v.handMat = 0; v.handTab = kTabObjects;
    const LibItem* l = InHand();
    if (g_carry.on || g_walk) {
        strncpy_s(v.handName, SelName().c_str(), _TRUNCATE); if (g_sel.pi >= 0) { v.handId = g_ed.placed[g_sel.pi].id; if (!g_ed.placed[g_sel.pi].id) v.handId = 0; } else { std::string lb; v.handId = CatalogIdFor(g_names[g_sel.id].name, lb); }
        strcpy_s(t, g_walk ? "Aim where he walks next" : g_settled ? kSettled[g_settled] : g_carry.lift > 0.05f || g_carry.lift < -0.05f ? "" : "On the ground"); if (!t[0]) sprintf_s(t, "%.1f m %s the ground", fabsf(g_carry.lift), g_carry.lift > 0 ? "over" : "under");
    } else if (l) {
        std::string n; if (ShelfOf(*l, g_tab, n) < 0) n = l->kind == "edge" ? "Play area" : l->kind == "start" ? "Edward's arrival" : l->kind == "goal" ? "Quest place" : FriendlyName(l->name);
        strncpy_s(v.handName, n.c_str(), _TRUNCATE); v.handKey = PicKey(*l); v.handId = id(*l); v.handTab = iconTab(*l, g_tab); v.handCol = colour(*l); v.handMat = mat(*l);
        if (IsBrush(*l)) {
            if (l->kind != "brush" && g_app == 1 && g_cursor.ok && !GroundHere()) strcpy_s(t, "Shows after a save here");
            else if (l->kind == "surface" && g_groundDo) sprintf_s(t, "%s, %.0f m wide", kGroundDo[g_groundDo].name, g_brushR * 2); else sprintf_s(t, "%.0f m wide", g_brushR * 2);
        }
        else if (l->kind == "edge") sprintf_s(t, g_edgeClosed ? "Closed, %u corners" : "%u corners so far", (unsigned)g_edge.size());
        else if (l->kind == "road") strcpy_s(t, g_roadOk ? "Aim where it goes next" : "Aim where it starts");
        else if (l->kind == "goal") strcpy_s(t, "Aim where Edward has to go");
        else if (IsLife(*l)) strcpy_s(t, g_lifeOn && LivingKind(l->id) ? "Comes to life once you leave him be" : "Comes to life after a save");
        else if (l->kind != "set" && l->kind != "start" && g_cursor.ok && !shown) strcpy_s(t, g_lookFailed == l->id ? "Shown as a grey shape until you save and restart" : "Loading its real look");
        else if (g_settled && l->kind != "set" && l->kind != "start") strcpy_s(t, kSettled[g_settled]);
        else if (fabsf(g_ed.lift) > 0.05f) sprintf_s(t, "Turned %.0f\xC2\xB0, %.1f m %s", Deg(g_ed.yaw), fabsf(g_ed.lift), g_ed.lift > 0 ? "up" : "down"); else sprintf_s(t, "Turned %.0f\xC2\xB0", Deg(g_ed.yaw));
    }
    strncpy_s(v.handSub, t, _TRUNCATE);
    // the lists
    strcpy_s(v.title, g_title2); strcpy_s(v.note, g_note); v.nRows = 0; for (auto& r : g_rows) if (v.nRows < kRows) v.rows[v.nRows++] = r.v; v.rowAt = v.nRows ? (std::min)(RowAt(), v.nRows - 1) : 0;
    // the buttons that do something now
    v.nHints = 0; auto H = [&](const char* g, const char* what) { if (v.nHints < kHints) { strcpy_s(v.hints[v.nHints].g, g); strcpy_s(v.hints[v.nHints].t, what); ++v.nHints; } };
    if (g_naming || g_searching) H("A", "Done");
    else if (v.mode == fLibrary) { H("A", v.nItems && Tiles()[v.item].of.size() > 1 ? "Open" : "Take"); H("LB RB", "Kind"); H("Y", "Search"); H("B", Finding() || !g_crumb.empty() ? "Back" : "Close"); }
    else if (v.mode == fMenu || v.mode == fAdjust) { const bool set = v.nRows && v.rows[v.rowAt].set; if (set) H("LEFT RIGHT", "Change"); else H("A", "Choose"); H("UP DOWN", "Move"); H("B", v.mode == fMenu && g_page != mRoot ? "Back" : "Close"); }
    else switch (h) {
        case hEmpty: if (v.hoverOk) { H("A", "Pick up"); H("X", "Delete"); H("Y", "Copy"); H("RS", "Adjust"); } H("LEFT", "Undo"); H("RIGHT", "Redo"); break;
        case hPiece: H("A", "Put down"); H("X Y", "Turn"); H("UP DOWN", "Height"); H("RS", "Adjust"); H("LEFT", "Undo"); H("B", "Put away"); break;
        case hCarry: H("A", "Put down"); H("X Y", "Turn"); H("UP DOWN", "Height"); H("RS", "Adjust"); H("B", "Put back"); break;
        case hBrush: if (l && l->kind == "surface") { H("A", kGroundDo[g_groundDo].hint); H("X", "Dig"); H("Y", "Smooth"); } else H("A", "Hold to paint"); H("UP DOWN", "Size"); H("RS", "More"); H("B", "Put away"); break;
        case hPath: H("A", g_walk ? "Walk to here" : l && l->kind == "road" ? (g_roadOk ? "Road to here" : "Start here") : l && l->kind == "edge" ? (g_edge.size() >= 3 ? "Corner, or first one to close" : "Corner here") : "Here");
            if (l && l->kind == "start") H("X Y", "Turn"); H("LEFT", "Undo"); H("B", g_walk ? "Done" : g_roadOk ? "End the road" : "Put away"); break;
    }
}
static void EditorReset() {   // another world: nothing of the old one is touched, only forgotten
    g_flow.reset(); g_hand = g_walk = g_adjSel = false; g_carry = {}; g_fireTab = -1; g_page = mRoot; g_rows.clear(); g_shelfDirty = true; g_chainOn = true; g_undoPu = g_undoCu = 0;
    for (auto& c : g_shelf) c.clear(); g_looks.clear(); g_found.clear(); g_crumb.clear(); g_tileAt = g_tileBack = 0;
}
