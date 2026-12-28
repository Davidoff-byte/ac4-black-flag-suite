// AC4LivingCaribbean N29 - the waters round the 15 places, included by native_fleet.cpp inside its namespace. Who holds them is the war's business (war.h).
enum { W_NONE = 0, W_PATROL = 1, W_JOB = 2 };
const int kStand = kCapMax;       // g_cap's last slot: the commander of a fleet without a captain of its own; never "used", never saved
int g_wFight = W_NONE; uint32_t g_wPatrolAt = 0;
void WatersPath(wchar_t* p, size_t cap, const wchar_t* tail) { wcscpy_s(p, cap, g_path); if (wchar_t* s = wcsrchr(p, L'\\')) s[1] = 0; wcscat_s(p, cap, tail); }
int NearPlace(float x, float y, float within) { int b = -1; float bd = within; for (int i = 0; i < kPlaces; ++i) { const float dx = kPlace[i].xy[0] - x, dy = kPlace[i].xy[1] - y, d = sqrtf(dx * dx + dy * dy); if (d < bd) { bd = d; b = i; } } return b; }
bool OwnWaters(float px, float py) { const int i = NearPlace(px, py, 2000.0f); return i >= 0 && War_Owner(i) == WP_PLAYER; }   // surprise attacks half as often here
void StandIn(int power, int strength, const char* name)
{
    Cap& c = g_cap[kStand]; c = Cap{}; c.state = ROAMING; c.power = power; c.strength = strength < 1 ? 1 : strength > fleet::kMaxStrength ? fleet::kMaxStrength : strength;
    c.side = power == WP_SPAIN ? 1 : power == WP_BRITAIN ? 0 : (int)(Mix(g_playS) & 1); strcpy_s(c.name, name);
}
// once a second in play, no fight on. Returns the stand-in to meet now, or -1.
int WatersTick(float px, float py, bool canFight, int level)
{
    static uint32_t coolAt = 0; if (!g_atSea) return -1;
    if (level > 0 && OwnWaters(px, py) && !Hunt_MissionOwnsWaves()) {   // own waters: the hunters lose interest
        if (!coolAt) coolAt = g_playS; if (g_playS - coolAt >= 60) { coolAt = 0; InterlockedExchange(&g_reqDown, 1); Emit("waters_cool", "info", nullptr); }
    } else coolAt = 0;
    if (!canFight || level > 0) return -1;
    // a patrol off a place of another side: rare (25 min of play apart, then about 1 in 5 min spent here), never within 10 min of a fight
    const int at = NearPlace(px, py, 1500.0f), pw = at < 0 ? -1 : War_Owner(at); if (pw < 0 || pw == WP_PLAYER || War_Truce(pw)) return -1;
    if (g_playS < 600 || g_playS - g_lastEncounterEnd < 600 || (g_wPatrolAt && g_playS - g_wPatrolAt < 1500) || g_track >= 0 || Mix(g_seed ^ g_playS * 2654435761u) % 300) return -1;
    g_wPatrolAt = g_playS; g_wFight = W_PATROL; StandIn(pw, 2 + (int)(Mix(g_playS + 5) % 4), pw == WP_SPAIN ? "The Spanish patrol" : pw == WP_BRITAIN ? "The British patrol" : "The pirate patrol"); return kStand;
}
