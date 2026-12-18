p='ac4healing.cpp'; s=open(p,encoding='utf-8').read()
def rep(a,b):
    global s
    assert a in s, a[:70]; s=s.replace(a,b,1)
rep('}  // namespace scene\n', r'''// Upper body only (krys: legs free). Live dump 2026-12-14 of Edward's kit actions: the upper-body ones (smoke bomb
// 0x875FB862, poison walk 0x2991CF2F, smoke-bomb beam 0xA6D8D1D2) have Action+0x0C = layer entry FE972E8C and +0x10 = 1;
// full-body ones (DrinkBRK, guard scold) have FE972E80 and 0. +0x2C flag byte: 0x4A on the two that play while walking.
// So the drink action gets the smoke bomb's +0x0C/+0x10 (copied at runtime, not hard-coded) and +0x2C |= 0x40.
static bool g_upper = false;
static void MakeUpper() {
    if (g_upper || !g_cfg.SceneUpper) return;
    const uint32_t a = Find(g_cfg.SceneAlias), ref = Find(g_cfg.UpperRef);
    if (!a || !ref) return;
    __try {
        const uint32_t lay = *(uint32_t*)(ref + 0x0C), w = *(uint32_t*)(ref + 0x10);
        const uint8_t was = *(uint8_t*)(a + 0x2C);
        Log("scene: upper body: drink action %08X layer %08X->%08X, +10 %u->%u, flags %02X->%02X (from %08X)", a,
            *(uint32_t*)(a + 0x0C), lay, *(uint32_t*)(a + 0x10), w, was, was | 0x40, g_cfg.UpperRef);
        *(uint32_t*)(a + 0x0C) = lay; *(uint32_t*)(a + 0x10) = w; *(uint8_t*)(a + 0x2C) = was | 0x40;
        g_upper = true;
    } __except (1) { Log("scene: upper body patch EXCEPTION"); g_upper = true; }
}
}  // namespace scene
''')
rep('scene::Push();\n', 'scene::Push(); if (scene::Ready()) scene::MakeUpper();\n')
# play: upper -> plain PlayAlias, no activity / stop
rep('        __try { r = anim::Start(g_player, al, &path); } __except (1) { r = -1; }',
    '''        if (sc && scene::g_upper) {
            path = "upper";
            __try { const uint32_t comp = ((uint32_t(__fastcall*)(uint32_t, void*, uint32_t))0x005200C0)(g_player, nullptr, *(uint32_t*)0x0278480C);
                r = comp ? ((int(__fastcall*)(void*, void*, uint32_t, int, int, int, int))0x006625D0)((void*)comp, 0, al, 0x0B, 0, 0xFFFF, 3) : 0; } __except (1) { r = -1; }
        } else __try { r = anim::Start(g_player, al, &path); } __except (1) { r = -1; }''')
open(p,'w',encoding='utf-8').write(s)
