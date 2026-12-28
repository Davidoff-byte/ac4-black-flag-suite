// N30 - the objects of world_spots.h, and the pages of the pause menu for the older spots of Great Inagua. Part of native_war.cpp, worker thread. Same rules as native_points.inl.
int g_wp = -1; bool g_worldMenus = false;
const struct { int tab; } kPointPage[PT_COUNT] = { { PAGE_CONTRACTS }, { PAGE_SEA }, { PAGE_CAPTAINS }, { -1 } };   // the dock keeps its small window
bool PointPage(int k) { return g_worldMenus && kPointPage[k].tab >= 0 && WMenu_Ready() && WMenu_Ask(k, kPointPage[k].tab, -1); }   // false = the small window
bool FortOpen(const WorldSpot& s) { return s.place < 0 || (s.place < kPlaces && g_war.holds[s.place].owner == war::PLAYER); }
void WorldPointsTick(bool lb)
{
    GameNow g; const bool have = Game_Now(&g), calm = have && g.busy == 0 && !g_busyTest && !Fleet_Active() && !Pages_IsOpen() && !Ask_Busy(); WMenu_Free(calm);
    const bool fight = have && (g.boarding || Fleet_Active() || !strcmp(Game_BusyText(g.busy), "fight") || !strcmp(Game_BusyText(g.busy), "guards alerted") || !strcmp(Game_BusyText(g.busy), "mission"));
    if (!lb) { const int s = WMenu_Worker(fight); if (s >= 0) { const int k = s < PT_COUNT ? s : kWorldSpot[s - PT_COUNT].ask; g_ptCap = -1; const bool ok = calm && !Ask_Busy() && PointAsk(k); Emit("menu_instead", ok ? "pass" : "info", "\"spot\":" + N(s) + ",\"window\":" + N(ok)); } }
    uint64_t w = 0; float p[3] = {}; if (!g_worldMenus || !g_lbOn || !Fx_Here(&w, p)) return;
    int at = -1; float d = 1e9f; uint32_t mask = 0;
    for (int i = 0; i < kWorldSpots; ++i) {
        const WorldSpot& s = kWorldSpot[i]; if (!s.on || s.world != w || !FortOpen(s)) continue; const float q = hypotf(p[0] - s.x, p[1] - s.y); if (q < 40.0f) mask |= 1u << i;
        if (fabsf(p[2] - s.z) < 2.5f && q < (i == g_wp ? 5.2f : 4.0f) && q < d) { d = q; at = i; }
    }
    if (at != g_wp) { g_wp = at; if (at >= 0) Emit("world_point_at", "info", "\"point\":" + Q(kWorldSpot[at].name)); }
    static DWORD calmAt = 0; if (calm) calmAt = GetTickCount() | 1; const bool show = calmAt && (int)(GetTickCount() - calmAt) < 1000;   // no prompt during the game's own missions, scenes and fights
    Fx_World(show ? mask : 0, calm && !WMenu_Busy() ? g_wp : -1, kLayThings && w == kHideout);
    if (!lb || g_wp < 0 || !calm || WMenu_Busy()) return;
    const WorldSpot& s = kWorldSpot[g_wp]; g_ptCap = -1; if (!WMenu_Ready() || !WMenu_Ask(PT_COUNT + g_wp, s.tab, s.place)) PointAsk(s.ask);
}
