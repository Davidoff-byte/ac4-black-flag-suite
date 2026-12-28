// Menu > Check the map: check.h's rules with what only the game knows. (Included after editor_game.inl.)
// The menu takes a copy of the pieces (the pad's thread), the camera's thread asks the game about 24 of them a frame, the menu shows the list.
#include "check.h"
struct CheckJob { std::vector<CheckPiece> v; CheckMap m; std::vector<float> hover; std::vector<char> nav, water; size_t at = 0; int far_ = 0; std::vector<GLine> ground; bool own = false; };
static CheckJob g_ck; static std::vector<CheckNote> g_ckOut; static volatile LONG g_ckState; static int g_ckFar; static SRWLOCK g_ckL = SRWLOCK_INIT;   // g_ckState: 0 never, 1 at work, 2 done
static bool g_ckTell; static LONG g_ckGen = -1; static unsigned g_ckSession;   // g_ckTell: asked for by a save, so said in a toast
static void CheckStart(bool tell) {
    AcquireSRWLockExclusive(&g_ckL); CheckJob j; j.own = g_app == 1;
    std::unordered_map<uint64_t, const LibItem*> kinds; for (auto& tab : g_ed.lib) for (auto& l : tab) if (l.id && !l.kind.empty()) kinds.emplace(l.id, &l);
    for (int i = 0; i < g_ed.nPlaced; ++i) {
        const PlacedRec& r = g_ed.placed[i]; CheckPiece c{}; c.name = FriendlyName(r.label); c.id = r.id; c.index = i; memcpy(c.p, r.p, 12); PieceRows(r, c.rows);
        const uint64_t s = PieceShape(r.id); const std::vector<float>* t = s ? Silhouette(s) : nullptr; c.shaped = t && BoxOf(*t, c.box); c.hangs = HangsOnWall(r.label); c.sock = r.sock != 0; c.leftOut = NoShape(r.id);
        auto k = kinds.find(r.id); const std::string kd = k != kinds.end() ? k->second->kind : "";
        c.guard = kd == "guard"; c.person = c.guard || kd == "people"; c.ship = kd == "ship"; c.quest = kd == "quest"; if (kd == "animal") c.shaped = false;
        j.v.push_back(std::move(c));
    }
    j.m.own = g_app == 1; j.m.startSet = g_startOk; memcpy(j.m.start, g_start, 12); j.m.edgeClosed = g_edgeClosed; for (auto& e : g_edge) j.m.edge.push_back({ e[0], e[1] });
    for (auto& q : g_qsteps) j.m.steps.push_back({ q.kind, { q.p[0], q.p[1], q.p[2] } });
    j.hover.resize(j.v.size()); j.nav.resize(j.v.size()); j.water.resize(j.v.size()); for (size_t i = g_baked; i < g_ground.size(); ++i) if (!g_ground[i].paint) j.ground.push_back(g_ground[i]);
    for (size_t i = 0; i < j.v.size(); ++i) if (j.v[i].ship && j.own) j.water[i] = !ShipWater(j.v[i].p);
    g_ck = std::move(j); g_ckTell = tell; g_ckGen = g_editGen; g_ckSession = g_session; InterlockedExchange(&g_ckState, 1); ReleaseSRWLockExclusive(&g_ckL);
}
static void CheckTick() {   // the camera's thread, where rays are cast
    if (g_ckState != 1 || !TryAcquireSRWLockExclusive(&g_ckL)) return;
    CheckJob& j = g_ck; if (g_ckSession != g_session) { g_ck = {}; g_ckOut.clear(); g_ckState = 0; ReleaseSRWLockExclusive(&g_ckL); return; }
    for (int n = 0; n < 24 && j.at < j.v.size(); ++n, ++j.at) {
        const CheckPiece& c = j.v[j.at];
        if (hypotf(c.p[0] - g_cam.pos[0], c.p[1] - g_cam.pos[1]) > 400) { ++j.far_; continue; }   // the game may have nothing loaded there
        bool dug = false; for (auto& k : j.ground) if (hypotf(k.x - c.p[0], k.y - c.p[1]) < k.r * 1.2f + 3) dug = true;   // ground changed since the last save: the game still has the old one
        if (c.person) { if (!dug) j.nav[j.at] = !OnNav(c.p); continue; }
        if (!c.shaped || c.hangs || c.ship || c.quest || dug) continue;
        const WorldBox b = BoxInWorld(c.box, c.rows, c.p); float at[5][3], gap[5]; UnderPoints(b, at);
        for (int i = 0; i < 5; ++i) { const float to[3] = { at[i][0], at[i][1], at[i][2] - 400 }; Cursor h{}; gap[i] = CastRay(at[i], to, h) ? at[i][2] - h.p[2] : -1; }
        j.hover[j.at] = Hover(gap, b.lo[2]);
    }
    if (j.at >= j.v.size()) {
        g_ckOut = CheckRules(j.v, j.m, j.hover, j.nav, j.water); g_ckFar = j.far_; Log("check: %u pieces, %u notes, %d too far away", (unsigned)j.v.size(), (unsigned)g_ckOut.size(), j.far_); for (auto& c : g_ckOut) Log("check: %s at %.1f %.1f %.1f", c.what.c_str(), c.at[0], c.at[1], c.at[2]);
        if (g_ckTell && !g_ckOut.empty()) Toast(true, "Saving. %u thing%s to look at: Menu, Check the map", (unsigned)g_ckOut.size(), g_ckOut.size() == 1 ? "" : "s");
        g_ck = {}; InterlockedExchange(&g_ckState, 2);
    }
    ReleaseSRWLockExclusive(&g_ckL);
}
static void CheckRows() {   // the page
    if (g_ckState != 1 && (g_ckState == 0 || g_ckGen != g_editGen || g_ckSession != g_session)) CheckStart(false);
    strcpy_s(g_title2, "Check the map"); if (g_ckState != 2) { AddRow(rNone, "Looking at every piece").v.off = true; return; }
    AcquireSRWLockShared(&g_ckL);
    for (size_t i = 0; i < g_ckOut.size() && g_rows.size() < kRows; ++i) { Row& r = AddRow(rCheckAt, g_ckOut[i].what.c_str(), "", (int)i); r.v.more = g_ckOut[i].place; }
    const int at = g_rowAt[mCheck]; char far_[64] = ""; if (g_ckFar) sprintf_s(far_, " %d pieces are too far away to look at from here.", g_ckFar);
    if (g_ckOut.empty()) { AddRow(rNone, "Nothing wrong found").v.off = true; sprintf_s(g_note, "Every piece stands on something and nobody is out of place.%s", far_); }
    else sprintf_s(g_note, "%.90s. Press A to go there.%s", at >= 0 && at < (int)g_ckOut.size() ? g_ckOut[at].what.c_str() : "", far_);
    ReleaseSRWLockShared(&g_ckL);
}
static void CheckGo(int n) {   // the camera in front of what row n is about
    AcquireSRWLockShared(&g_ckL); CheckNote c{}; if (n >= 0 && n < (int)g_ckOut.size()) c = g_ckOut[n]; ReleaseSRWLockShared(&g_ckL); if (!c.place) return;
    const float* f = g_camFwd; const float l = hypotf(f[0], f[1]), x = l > 0.01f ? f[0] / l : 1, y = l > 0.01f ? f[1] / l : 0;
    g_cam.pos[0] = c.at[0] - x * 9; g_cam.pos[1] = c.at[1] - y * 9; g_cam.pos[2] = (std::max)(c.at[2] + 5, 1.5f); g_cam.pitch = -0.45f; g_flow.go(fBuild); Toast(false, "%s", c.what.c_str());
}
