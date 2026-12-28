// N29i - Great Inagua: prompts at the four spots, and things that appear once a dock work is paid. Part of native_fx.cpp, game tick. Seen in game N29-HP1.
// Copies of the hideout's own objects, made again each time the island is loaded: nothing is written to the save, and without the mod they are not there.
const uint64_t kHideoutWorld = 0x6B39FBC72ull;
struct SpotAt { uint64_t obj; float x, y; const wchar_t *far_, *near_; };   // the object that carries the prompt
const SpotAt kSpotAt[4] = {
    { 0x96BDEE9FBull, 74.6f, 50.2f, L"contract board", L"contract board (hold)" }, { 0x828F876C5ull, 72.7f, 86.4f, L"sea chart", L"sea chart (hold)" },
    { 0x820E91D84ull, 74.3f, 70.6f, L"your captains", L"your captains (hold)" }, { 0x86CFB5D24ull, 80.7f, 74.0f, L"dock works", L"dock works (hold)" } };
struct PropAt { int bit; uint64_t obj; float x, y, z; };   // bit = work * 2 + level - 1; works: 0 captains' hall, 1 lookout, 2 dock
const PropAt kPropAt[] = {
    { 0, 0x820E91D84ull, 72.4f, 78.6f, 3.12f }, { 1, 0x8207A4A2Cull, 69.8f, 79.6f, 3.15f }, { 2, 0x8C77322DCull, 86.0f, 56.0f, 3.1f }, { 3, 0x96BDEE9FBull, 77.2f, 52.5f, 3.4f },
    { 4, 0x8145A8E71ull, 84.0f, 78.4f, 2.35f }, { 4, 0x86CFB5D24ull, 84.9f, 88.2f, 2.35f }, { 5, 0x8B1DE9557ull, 82.8f, 91.8f, 2.37f } };
const int kPropN = (int)(sizeof(kPropAt) / sizeof(kPropAt[0]));
volatile LONG g_hideOn = 0, g_hideProps = 0, g_hideLit = -1;   // set by the worker
uint32_t g_hWorld = 0, g_spotEnt[4] = {}; int g_spotIs[4] = {}; bool g_propIs[8] = {}; DWORD g_hideAt = 0;

uint32_t FindObj(uint32_t world, uint64_t want) { const uint32_t arr = Rd32(world + 0x80), cnt = Rd32(world + 0x84); for (uint32_t i = 0; arr && i < cnt && i < 200000; ++i) { const uint32_t rec = Rd32(arr + 4 * i); uint32_t id[2]; const uint32_t e = Obj(rec); if (e && Rd(rec + 0xC, id, 8) && (((uint64_t)id[1] << 32) | id[0]) == want) return e; } return 0; }
void Unprompt(uint32_t ent) { ((void(__cdecl*)(uint32_t))0x00FA4E00u)(ent + 0xC8); }
void HideoutTick(uint32_t world, const float p[3])
{
    if (world != g_hWorld) { g_hWorld = world; for (int i = 0; i < 4; ++i) { g_spotEnt[i] = 0; g_spotIs[i] = 0; } for (bool& b : g_propIs) b = false; }   // all of it went with its world
    const DWORD now = GetTickCount(); if ((int)(now - g_hideAt) < 250) return; g_hideAt = now; static DWORD look = 0; bool mayLook = (int)(now - look) > 1500; const bool on = g_hideOn != 0; const LONG lit = g_hideLit, props = g_hideProps;
    for (int i = 0; i < 4; ++i) {
        const float d = hypotf(p[0] - kSpotAt[i].x, p[1] - kSpotAt[i].y); const int want = !on || d > 30 ? 0 : lit == i ? 2 : 1;   // gone well before the object itself is unloaded
        if (g_spotEnt[i] && (Obj(Rd32(g_spotEnt[i] + 0xC8)) != g_spotEnt[i])) { g_spotEnt[i] = 0; g_spotIs[i] = 0; }
        if (want == g_spotIs[i]) continue; if (want && !g_spotEnt[i]) { if (!mayLook) continue; mayLook = false; look = now; g_spotEnt[i] = FindObj(world, kSpotAt[i].obj); if (!g_spotEnt[i]) continue; }
        if (want) Prompt(g_spotEnt[i], want == 2 ? kSpotAt[i].near_ : kSpotAt[i].far_, want == 2 ? 4 : 8, want == 2 ? 8.0f : 14.0f); else Unprompt(g_spotEnt[i]);   // 4 = the LB button, 8 = words alone; the last number is how far it can be seen, in metres
        g_spotIs[i] = want; char f[90]; _snprintf_s(f, sizeof(f), _TRUNCATE, "\"spot\":%d,\"is\":%d", i, want); Native_Emit("spot_prompt", "info", f);
    }
    static int from = 0; for (int q = 0; q < kPropN && mayLook; ++q) { const int i = (from + q) % kPropN; if (g_propIs[i] || !(props >> kPropAt[i].bit & 1)) continue;   // one try per look, in turns
        from = (i + 1) % kPropN;
        mayLook = false; look = now; const uint32_t src = FindObj(world, kPropAt[i].obj); const float at[3] = { kPropAt[i].x, kPropAt[i].y, kPropAt[i].z }; const uint32_t e = src ? CopyObject(world, src, at, 0) : 0; if (!e) continue;
        g_propIs[i] = true; char f[90]; _snprintf_s(f, sizeof(f), _TRUNCATE, "\"prop\":%d,\"work\":%d,\"level\":%d", i, kPropAt[i].bit / 2, kPropAt[i].bit % 2 + 1); Native_Emit("hideout_prop", "pass", f);
    }
}
