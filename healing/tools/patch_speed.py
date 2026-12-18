p='ac4healing.cpp'; s=open(p,encoding='utf-8').read()
def rep(a,b):
    global s
    assert a in s, a[:70]; s=s.replace(a,b,1)
rep('}  // namespace scene\n', r'''// Upper layer slots (verified 2026-12-14, IDA + live): ActionComponent+76 = layer table, 8 bytes per layer
// {slots*, ?, u16 count at +6}; layer 1 = upper. Slot = 124 bytes, slot+40 = anim node (736 bytes, 0x4BAD00),
// node+680 = playing Action*, node+0x250/+0x254 = clip time (s, live: rises 1.0/s, clamps at clip length node+0x234 and
// HOLDS - the drink never ends by itself). 0x4C7700 thiscall(slot, char, int) retn 8 = the game's slot stop (blends the
// slot back to the layer below; called by 0x651FE0 with (0,0)).
static uint32_t Comp() { return ((uint32_t(__fastcall*)(uint32_t, void*, uint32_t))0x005200C0)(g_player, nullptr, *(uint32_t*)0x0278480C); }
template <class F> static int ForDrinkSlots(F f) {
    int n = 0; const uint32_t act = Find(g_cfg.SceneAlias); if (!act) return 0;
    __try {
        const uint32_t comp = Comp(); if (!comp) return 0;
        const uint32_t lay = *(uint32_t*)(comp + 76); if (!lay) return 0;
        const uint32_t sl = *(uint32_t*)(lay + 8); const uint16_t cnt = *(uint16_t*)(lay + 14);
        for (uint16_t i = 0; sl && i < cnt && i < 16; ++i) {
            const uint32_t slot = sl + 124 * i, node = *(uint32_t*)(slot + 40);
            if (node && *(uint32_t*)(node + 680) == act) { f(slot, node); ++n; }
        }
    } __except (1) { return -1; }
    return n;
}
static int Advance(float extra) { return ForDrinkSlots([&](uint32_t, uint32_t node) {
    const float len = *(float*)(node + 0x234); float t = *(float*)(node + 0x250) + extra; if (t > len) t = len;
    *(float*)(node + 0x250) = t; *(float*)(node + 0x254) = t; }); }
static float Time() { float t = -1; ForDrinkSlots([&](uint32_t, uint32_t node) { if (t < 0) t = *(float*)(node + 0x250) / (*(float*)(node + 0x234) > 0 ? *(float*)(node + 0x234) : 1); }); return t; }
static int StopSlots() { return ForDrinkSlots([](uint32_t slot, uint32_t) { ((void(__thiscall*)(uint32_t, char, int))0x004C7700)(slot, 0, 0); }); }
}  // namespace scene
''')
rep('if (g_animUpper) path = "upper: no stop";','if (g_animUpper) { const int n = scene::StopSlots(); static char b[48]; sprintf_s(b, "upper: %d slot(s) stopped", n); path = b; }')
# speed: every tick while upper drink plays
rep('    if (g_animEnt && (LONG)(now - g_animStopAt) >= 0) {','''    if (g_animEnt && g_animUpper) {
        static DWORD lastT = 0; const DWORD dt = lastT ? now - lastT : 0; lastT = now;
        if (g_cfg.SceneSpeed > 1.0f && dt && dt < 200) scene::Advance(dt / 1000.0f * (g_cfg.SceneSpeed - 1.0f));
        if (scene::Time() >= 0.999f) g_animStopAt = now;   // clip reached its end: stop now
    }
    if (g_animEnt && (LONG)(now - g_animStopAt) >= 0) {''')
rep('int SceneMoves = 1, SceneUpper = 1;','float SceneSpeed = 2.1f; int SceneMoves = 1, SceneUpper = 1;')
rep('    c.SceneUpper = IniI("Rum", "SceneUpper", 1);','    c.SceneUpper = IniI("Rum", "SceneUpper", 1);\n    c.SceneSpeed = IniF("Rum", "SceneSpeed", 2.1f);')
open(p,'w',encoding='utf-8').write(s)
