p='ac4healing.cpp'; s=open(p,encoding='utf-8').read()
def rep(a,b):
    global s
    assert a in s, a[:70]; s=s.replace(a,b,1)
rep('static uint64_t g_ids[2]; static uint32_t g_refs[2]; static uint64_t g_lastId = 0;','static uint64_t g_ids[3]; static uint32_t g_refs[3]; static uint64_t g_lastId = 0;')
rep('''    g_ids[0] = g_cfg.BottlePrefer; g_ids[1] = g_cfg.BottleEntity;
    for (int i = 0; i < 2; ++i) {''','''    g_ids[0] = g_cfg.BottleScene; g_ids[1] = g_cfg.BottlePrefer; g_ids[2] = g_cfg.BottleEntity;
    for (int i = 0; i < 3; ++i) {''')
rep('uint64_t BottleEntity = 0x1000E7431ull, BottlePrefer = 0x797BCB4C3ull;','uint64_t BottleEntity = 0x1000E7431ull, BottlePrefer = 0x797BCB4C3ull, BottleScene = 0x8E3CEE2F3ull, SceneLoad = 0x32E21F7Full;')
rep('''      GetPrivateProfileStringA("Rum", "BottlePrefer", "0x797BCB4C3", b, sizeof b, g_ini); c.BottlePrefer = _strtoui64(b, nullptr, 0); }''','''      GetPrivateProfileStringA("Rum", "BottlePrefer", "0x797BCB4C3", b, sizeof b, g_ini); c.BottlePrefer = _strtoui64(b, nullptr, 0);
      GetPrivateProfileStringA("Rum", "BottleScene", "0x8E3CEE2F3", b, sizeof b, g_ini); c.BottleScene = _strtoui64(b, nullptr, 0);
      GetPrivateProfileStringA("Rum", "SceneLoad", "0x32E21F7F", b, sizeof b, g_ini); c.SceneLoad = _strtoui64(b, nullptr, 0); }''')
rep('    if (loadtest::g_obj) {','''    // SQ11_M20 white-room data block (DataPC_WhiteRoom entry 135: CIN_Onion_Bottle_01A, IdleDrunk/DrinkBRK clips + packs).
    // Live 2026-12-14: 0xA2A6C0 on 0x32E21F7F from this tick, 2 min after load, returned 1 and every object resolved.
    // Asked once, 15 s after the player is first seen (the hang was a call during world load).
    { static DWORD seen = 0; static bool done = false;
      if (!done && g_cfg.SceneLoad && g_cfg.Bottle && g_player) { if (!seen) seen = now; else if (now - seen > 15000) { done = true; loadtest::Run(g_cfg.SceneLoad, g_cfg.BottleScene); } } }
    if (loadtest::g_obj) {''')
open(p,'w',encoding='utf-8').write(s)
add = "BottlePrefer=0x797BCB4C3\n; bottle from Edward's white-room scene; SceneLoad = its data block, loaded 15 s after the save (0 = off)\nBottleScene=0x8E3CEE2F3\nSceneLoad=0x32E21F7F\n"
for f in ['AC4Healing.ini','../game/plugins/AC4Healing.ini']:
    t=open(f).read()
    if 'BottleScene' not in t: t=t.replace('BottlePrefer=0x797BCB4C3\n', add, 1)
    open(f,'w').write(t)
