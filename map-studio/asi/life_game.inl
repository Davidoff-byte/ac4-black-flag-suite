// People, guards and animals without a save (included by ac4mapcreator.cpp after LoadTick).
//
// What the Library calls a guard, a townsperson or an animal is an invisible spawner object of one of the game's islands.
// A saved map holds a copy of it. Here the copy is made at once, the way the live pieces are: its block is loaded from its
// island, the object is copied, posed and put in the world, and the game's own spawner in it asks for the body.
//
// PlacedRec::ent stays null for them (the marker, the edits and the save work as before). What stands in the world is kept
// in g_life and is brought in line with the list of placed pieces: one that was moved, turned, deleted or undone is taken
// out, and comes again where it is now once it has been left alone for a second.
struct LifeEnt { void* ent; uint64_t id; float p[3], yaw; unsigned serial; };
struct LifeWait { float p[3], yaw; DWORD since; };
static std::vector<LifeEnt> g_life; static std::unordered_map<unsigned, LifeWait> g_lifeWait;
// g_lifeOn: // off until seen in the game: MapCreator\livelife.txt, or the test word "livelife 1"
static bool SafeRemove(void* e) { __try { RemoveEnt(e); return true; } __except (ExAt(GetExceptionInformation())) { return false; } }
static bool SameSpot(const float a[3], float ay, const float b[3], float by) { return fabsf(a[0] - b[0]) < 0.02f && fabsf(a[1] - b[1]) < 0.02f && fabsf(a[2] - b[2]) < 0.02f && fabsf(ay - by) < 0.01f; }
static void LifeForget() { g_life.clear(); g_lifeWait.clear(); }   // the world they stood in is gone
static bool LivingKind(uint64_t id) { auto it = g_catById.find(id); return it != g_catById.end() && it->second.life; }
static void LifeTick(void* w) {   // game thread, with g_loadL held and w the session's world
    static DWORD last; const DWORD now = GetTickCount(); if (now - last < 300) return; last = now;
    for (size_t i = 0; i < g_life.size();) {   // gone from the list, or standing elsewhere now
        LifeEnt& l = g_life[i]; bool keep = false;
        if (g_lifeOn) for (int k = 0; k < g_ed.nPlaced; ++k) { const PlacedRec& r = g_ed.placed[k]; if (r.serial == l.serial) { keep = r.id == l.id && SameSpot(r.p, r.yaw, l.p, l.yaw); break; } }
        if (keep) { ++i; continue; }
        Log("life: %llX taken out%s", (unsigned long long)l.id, SafeRemove(l.ent) ? "" : " - fault"); g_life.erase(g_life.begin() + i);
    }
    if (!g_lifeOn) return;
    int asked = 0;
    for (int k = 0; k < g_ed.nPlaced; ++k) {
        PlacedRec& r = g_ed.placed[k]; if (r.ent || r.baked || !r.id || !LivingKind(r.id) || g_liveFailed.count(r.id)) continue;
        if (!r.serial) r.serial = ++g_serial;
        bool there = false; for (auto& l : g_life) if (l.serial == r.serial) there = true; if (there) continue;
        LifeWait& t = g_lifeWait[r.serial];
        if (!t.since || !SameSpot(t.p, t.yaw, r.p, r.yaw)) { memcpy(t.p, r.p, sizeof t.p); t.yaw = r.yaw; t.since = now | 1; continue; }
        if (now - t.since < 1000) continue;
        int st = LiveCell(r.id, false, true); if (st == 0) continue;
        if (st == 5) { if (asked) continue; ++asked; st = LiveCell(r.id, true, true); }
        if (st == 3) { g_liveFailed.insert(r.id); Log("life: %s - its block did not load", r.label.c_str()); continue; }
        if (st != 2) continue;
        void* src = ObjById(r.id); void* e = src ? SafeInstantiate(src) : nullptr;
        if (!e) { g_liveFailed.insert(r.id); Log("life: %s - no copy (%p)", r.label.c_str(), src); continue; }
        LibItem li{}; static const float I[12] = { 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0 }; memcpy(li.rows, I, sizeof I);
        if (!SafePoseAdd(w, e, li, r.yaw, r.p)) { g_liveFailed.insert(r.id); Log("life: %s - add failed %08X at %08X", r.label.c_str(), g_exCode, g_exAt); continue; }
        KeepAlive(e); LifeEnt l{ e, r.id, { r.p[0], r.p[1], r.p[2] }, r.yaw, r.serial }; g_life.push_back(l); g_lifeWait.erase(r.serial);
        Log("life: %s asked for at %.1f %.1f %.1f (%u standing)", r.label.c_str(), r.p[0], r.p[1], r.p[2], (unsigned)g_life.size());
        return;   // one a turn
    }
}
