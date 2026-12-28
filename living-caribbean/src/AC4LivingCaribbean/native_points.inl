// N29i - Great Inagua: four spots in the player's own hideout. Walk there, hold LB as the prompt says: one short choice in the game's own window. Part of native_war.cpp, worker thread.
// The pause pages stay as the second way to all of it. Nothing here writes to the save beyond money, and money only through the war's own price check.
const uint64_t kHideout = 0x6B39FBC72ull;
enum { PT_BOARD = 0, PT_CHART, PT_TAVERN, PT_DOCK, PT_COUNT };
struct Point { float x, y, z; const char* name; };
const Point kPoint[PT_COUNT] = { { 72.4f, 53.5f, 4.5f, "Contract board" }, { 72.7f, 86.4f, 3.1f, "Sea chart" }, { 74.3f, 71.9f, 3.1f, "Your captains" }, { 81.6f, 73.5f, 2.2f, "Dock" } };
bool g_lbOn = true, g_busyTest = false; int g_pt = -1, g_ptAsk = -1, g_ptCap = -1; bool g_ptDone = false; int g_ptPick[4]; DWORD g_ptStill = 0; float g_ptX = 0, g_ptY = 0; string g_ptLine;

int WeakestOwn() { int b = -1; for (int i = 0; i < kPlaces; ++i) { const war::Hold& h = g_war.holds[i]; if (h.owner != war::PLAYER || (h.post[0] >= 0 && h.post[1] >= 0 && h.post[2] >= 0)) continue; if (b < 0 || h.garrison + 100 * (h.siegeBy < 0) < g_war.holds[b].garrison + 100 * (g_war.holds[b].siegeBy < 0)) b = i; } return b; }   // a besieged one first
void AskAdd(AskText& a, int* pick, int v, const string& t) { if (a.n >= 3) return; pick[a.n] = v; strncpy_s(a.name[a.n++], t.c_str(), _TRUNCATE); }
void PointSay(const string& t) { if (!t.empty()) Ui_Say(kPoint[g_pt >= 0 ? g_pt : 0].name, t.c_str(), 5.0f); }
bool PointAsk(int k)   // false = there is nothing to choose; a short line says why
{
    AskText a = {}; int pick[4] = { -1, -1, -1, -1 }; string t; const int purse = Purse(); strncpy_s(a.title, kPoint[k].name, _TRUNCATE);
    if (k == PT_BOARD) {
        if (g_war.on && !g_squad) { bool any = false; for (size_t i = 0; i < g_war.offers.size(); ++i) if (Urgent(g_war.offers[i])) { AskAdd(a, pick, (int)i, g_war.Title(g_war.offers[i]) + ", " + N(g_war.offers[i].pay) + " R"); any = true; } t = "Now: " + g_war.Title(g_war.active) + "."; if (!any) { PointSay(t); return false; } t += string(" ") + Swap(); }
        else for (int pass = 0; pass < 3; ++pass) for (size_t i = 0; i < g_war.offers.size(); ++i) { const war::Contract& c = g_war.offers[i]; const int rank = c.type == war::RELIEF ? 0 : g_war.target >= 0 && c.place == g_war.target ? 1 : 2; if (rank == pass) AskAdd(a, pick, (int)i, g_war.Title(c) + ", " + N(c.pay) + " R"); }
        if (!a.n) { PointSay("No contracts now."); return false; } if (t.empty()) t = "Choose a contract. The marker shows the way.";
    } else if (k == PT_CHART) {
        vector<std::pair<int, int>> v; for (int i = 0; i < kPlaces; ++i) if (g_war.holds[i].owner != war::PLAYER && i != g_war.target && Fleet_Reach(g_war.places[i].x, g_war.places[i].y)) v.push_back({ g_war.AssaultStrength(i), i });
        std::sort(v.begin(), v.end()); for (size_t i = 0; i < v.size(); ++i) AskAdd(a, pick, v[i].second, string(kPlace[v[i].second].name) + ", " + war::PowerName(g_war.holds[v[i].second].owner) + ", strength " + N(v[i].first));
        if (!a.n) { PointSay("No other place within reach."); return false; } t = g_war.target >= 0 ? string("Your target: ") + kPlace[g_war.target].name + ", strength " + N(g_war.AssaultStrength(g_war.target)) + ". Choose another one?" : string("Choose a target. Contracts at your target weaken it.");
    } else if (k == PT_TAVERN && g_ptCap >= 0) {
        const int c = g_ptCap, w = WeakestOwn(); strncpy_s(a.title, g_war.names[c].c_str(), _TRUNCATE); AskAdd(a, pick, 0, g_war.With(c) ? "No longer sail with me" : "Sail with me"); if (w >= 0 && g_war.caps[c].post != w) AskAdd(a, pick, 1 + w, string("Guard ") + kPlace[w].name); if (g_war.caps[c].post >= 0) t = string("Guards ") + kPlace[g_war.caps[c].post].name + ". "; t += "Level " + N(g_war.caps[c].level) + ". A captain who sails with you fights beside you for double wages.";
    } else if (k == PT_TAVERN) {
        for (int pass = 0; pass < 2; ++pass) for (size_t i = 0; i < g_war.caps.size(); ++i) { const war::Cap& c = g_war.caps[i]; if (c.power == war::PLAYER && c.state == war::READY && (c.post >= 0) == (pass == 1)) AskAdd(a, pick, (int)i, g_war.names[i] + ", level " + N(c.level) + (g_war.With((int)i) ? ", sails with you" : c.post >= 0 ? string(", ") + kPlace[c.post].name : string())); }
        if (!a.n) { PointSay("No captain of yours is free."); return false; } t = "Choose a captain.";
    } else if (k == PT_DOCK) {
        for (int w = 0; w < war::BASEWORKS; ++w) if (const int c = g_war.BaseCost(w)) { string s = kBaseName[w]; s[0] -= 32; AskAdd(a, pick, w, s + ", level " + N(g_war.base[w] + 1) + ": " + N(c) + " R"); t += string(t.empty() ? "" : "\n") + s + ": " + kBaseDoes[w]; }
        if (!a.n) { PointSay("Everything is built."); return false; } if (purse >= 0) t += "\nYou have " + N(purse) + " R.";
    } else return false;
    strncpy_s(a.text, t.c_str(), _TRUNCATE); pick[a.n] = -1; strcpy_s(a.name[a.n++], "Later");
    if (!Ask_Post(a)) return false; memcpy(g_ptPick, pick, sizeof(pick)); g_ptAsk = k; Emit("point_ask", "info", "\"point\":" + Q(kPoint[k].name) + ",\"answers\":" + N(a.n) + ",\"first\":" + Q(a.name[0])); return true;
}
void PointAnswer(int n)   // 0.. the answer, below 0: closed, or it could not be shown
{
    const int k = g_ptAsk, v = n >= 0 && n < 4 ? g_ptPick[n] : -1; g_ptAsk = -1; if (k < 0) return; string s;
    if (v < 0) { g_ptCap = -1; Emit("point_done", n == -2 ? "fail" : "info", "\"point\":" + Q(kPoint[k].name) + ",\"n\":" + N(n)); return; }
    if (k == PT_BOARD) s = v < (int)g_war.offers.size() ? Take(v) : string("This contract is no longer available.");   // the list stands still: the game is paused while the window is open
    else if (k == PT_CHART) s = g_war.Aim(v);
    else if (k == PT_DOCK) s = g_war.BuildBase(v, Purse());
    else if (g_ptCap < 0) { g_ptCap = v; if (!PointAsk(PT_TAVERN)) g_ptCap = -1; return; }
    else { const int c = g_ptCap; g_ptCap = -1; s = v == 0 ? g_war.CallCaptain(c) : g_war.PostCaptain(c, v - 1); }
    Emit("point_done", "pass", "\"point\":" + Q(kPoint[k].name) + ",\"n\":" + N(n) + ",\"said\":" + Q(s)); Ui_Say(kPoint[k].name, s.c_str(), 6.0f); Drain(); SyncAll(); SaveNow(); War_BuildPages(); BuildOffers(); Fleet_BuildPages();
}
bool PointPage(int k);   // native_world_points.inl: a page of the pause menu instead of the small window
void PointsTick(bool lb)   // every worker loop while the world runs
{
    uint64_t w = 0; float p[3] = {}; /* no reading (paused, loading) is not walking away */ if (!Fx_Here(&w, p)) { g_ptStill = 0; return; } const bool here = w == kHideout; GameNow g; const bool calm = here && Game_Now(&g) && g.busy == 0 && !g_busyTest && !Fleet_Active() && !Pages_IsOpen();
    int at = -1; float d = 1e9f; if (here) for (int i = 0; i < PT_COUNT; ++i) { const float q = hypotf(p[0] - kPoint[i].x, p[1] - kPoint[i].y); if (fabsf(p[2] - kPoint[i].z) < 2.0f && q < (i == g_pt ? 5.2f : 4.0f) && q < d) { d = q; at = i; } }
    if (at != g_pt) { g_pt = at; g_ptDone = false; g_ptStill = 0; g_ptLine.clear(); if (at >= 0) Emit("point_at", "info", "\"point\":" + Q(kPoint[at].name)); }
    { int props = 0; for (int w2 = 0; w2 < war::BASEWORKS; ++w2) for (int l = 0; l < g_war.base[w2] && l < 2; ++l) props |= 1 << (w2 * 2 + l); static DWORD calmAt = 0; if (calm) calmAt = GetTickCount() | 1; const bool show = here && g_warOn && g_lbOn && calmAt && (int)(GetTickCount() - calmAt) < 1000;   /* no prompt of ours during the game's own missions, scenes and fights */ Fx_Hideout(show, calm && !Ask_Busy() && !WMenu_Busy() ? g_pt : -1, here && g_warOn ? props : 0); }
    if (g_pt < 0 || !calm || Ask_Busy() || WMenu_Busy()) { g_ptStill = 0; return; }
    const DWORD now = GetTickCount(); if (!g_ptStill || hypotf(p[0] - g_ptX, p[1] - g_ptY) > 0.35f) { g_ptStill = now | 1; g_ptX = p[0]; g_ptY = p[1]; }
    if (lb) {   /* only with the button the prompt shows: nobody runs into a window by accident */ g_ptDone = true; g_ptLine.clear(); g_ptCap = -1; if (!PointPage(g_pt)) PointAsk(g_pt); }
}
