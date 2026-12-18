p='ac4healing.cpp'; s=open(p,encoding='utf-8').read()
def rep(a,b):
    global s
    assert a in s, a[:70]; s=s.replace(a,b,1)
ns = r'''// ---------------------------------------------------------------- white-room scene moves
// ActionBlock SQ11_M20_SC005 0x8C7F3D31A (in the SceneLoad data block) holds 3 actions [animscan actions.tsv]:
// 0x5265A0E2 Trip, 0x5265A0E3 IdleDrunk, 0x5265A179 DrinkBRK. Pushed into Edward's ActionKit the way the game's
// DynamicActionBlockLoaderOperator does it [V decompile]: 0x148B630 -> 0x194FEE0 -> 0x4914D0 thiscall(kit, &blockHandle)
// (locks kit+72, adds a dynamic block; FindAction 0x489970 walks dynamic blocks first). Kit = ActionComponent+92, else
// HcObj(ActionComponent+12) (as 0x65DCB0 does).
namespace scene {
static uint32_t g_hc = 0, g_kitDone = 0;
static bool Ready() { return g_kitDone && g_kitDone == g_player; }
static void Push() {
    if (!g_cfg.SceneMoves || !g_player || g_kitDone == g_player) return;
    if (!g_hc) g_hc = bottle::CreateRef(g_cfg.SceneBlock);
    const uint32_t blk = bottle::HcObj(g_hc);
    if (!blk) return;
    uint32_t comp = 0, kit = 0; int r = 0;
    __try {
        comp = ((uint32_t(__fastcall*)(uint32_t, void*, uint32_t))0x005200C0)(g_player, nullptr, *(uint32_t*)0x0278480C);
        if (comp) { kit = *(uint32_t*)(comp + 92); if (!kit) kit = bottle::HcObj(*(uint32_t*)(comp + 12)); }
        if (kit) { ((void(__thiscall*)(uint32_t, uint32_t*))0x004914D0)(kit, &g_hc); r = 1; }
    } __except (1) { r = -1; }
    g_kitDone = g_player;
    Log("scene: block %08X pushed into kit %08X (component %08X) -> %d", blk, kit, comp, r);
}
}  // namespace scene

'''
rep('static void DrinkRum() {', ns + 'static void DrinkRum() {')
rep('        __try { r = anim::Start(g_player, g_cfg.DrinkAlias, &path); } __except (1) { r = -1; }\n        if (r != -1) { g_animEnt = g_player; g_animStopAt = now + (DWORD)(g_cfg.AnimSeconds * 1000); }\n        Log("drink anim %08X -> %d (path %s), stop in %.1f s", g_cfg.DrinkAlias, r, path, g_cfg.AnimSeconds);',
    '        const bool sc = scene::Ready(); const uint32_t al = sc ? g_cfg.SceneAlias : g_cfg.DrinkAlias; const float secs = sc ? g_cfg.SceneSeconds : g_cfg.AnimSeconds;\n        __try { r = anim::Start(g_player, al, &path); } __except (1) { r = -1; }\n        if (r != -1) { g_animEnt = g_player; g_animStopAt = now + (DWORD)(secs * 1000); g_animSecs = secs; }\n        Log("drink anim %08X%s -> %d (path %s), stop in %.1f s", al, sc ? " (scene)" : "", r, path, secs);')
rep('(LONG)(now - (g_animStopAt - (DWORD)(g_cfg.AnimSeconds * 1000))) > 150)', '(LONG)(now - (g_animStopAt - (DWORD)(g_animSecs * 1000))) > 150)')
rep('    if (loadtest::g_obj) {', '    { static DWORD lastS = 0; if (now - lastS > 1000) { lastS = now; scene::Push(); } }\n    if (loadtest::g_obj) {')
rep('uint64_t BottleEntity = 0x1000E7431ull,', 'int SceneMoves = 1; uint32_t SceneAlias = 0x5265A179; float SceneSeconds = 3.1f; uint64_t SceneBlock = 0x8C7F3D31Aull;\n    uint64_t BottleEntity = 0x1000E7431ull,')
rep('    c.Bottle = IniI("Rum", "Bottle", 1);', '''    c.Bottle = IniI("Rum", "Bottle", 1);
    c.SceneMoves = IniI("Rum", "SceneMoves", 1);
    c.SceneSeconds = IniF("Rum", "SceneSeconds", 3.1f);
    { char b[40]; GetPrivateProfileStringA("Rum", "SceneAlias", "0x5265A179", b, sizeof b, g_ini); c.SceneAlias = strtoul(b, nullptr, 0);
      GetPrivateProfileStringA("Rum", "SceneBlock", "0x8C7F3D31A", b, sizeof b, g_ini); c.SceneBlock = _strtoui64(b, nullptr, 0); }''')
open(p,'w',encoding='utf-8').write(s)
add = "SceneLoad=0x32E21F7F\n; Edward's own white-room moves: DrinkBRK 0x5265A179, IdleDrunk 0x5265A0E3, Trip 0x5265A0E2 (block SceneBlock)\nSceneMoves=1\nSceneAlias=0x5265A179\nSceneSeconds=3.1\nSceneBlock=0x8C7F3D31A\n"
for f in ['AC4Healing.ini','../game/plugins/AC4Healing.ini']:
    t=open(f).read()
    if 'SceneMoves' not in t: t=t.replace('SceneLoad=0x32E21F7F\n', add, 1)
    open(f,'w').write(t)
