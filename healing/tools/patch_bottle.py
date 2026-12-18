p='ac4healing.cpp'; s=open(p,encoding='utf-8').read()
def rep(a,b):
    global s
    assert a in s, a[:60]; s=s.replace(a,b,1)
rep('static void DrinkRum() {','''// ---------------------------------------------------------------- bottle in hand
// Model: CaribbeanSea forge entry "OnionBottle" (datafile 0x797BCB4C1) holds Entity 0x797BCB4C3 CHR_CWL_OnionBottle_01A,
// the hand-held bottle of the tavern crowd-life drinkers (wscan entries + list). Loaded the AC4Weapons way: our reference
// 0xA0BE50(HandleMgr 0x4DD5FA0, id), the loader's call 0xA2A6C0 for the datafile. Copy: 0x527BA0 (Instantiate), world add
// 0x70E860, removed with 0x70E880 (objsdk, live 8/8). Hand attach = the game's own sequence in sub_19064C0 [V disasm]:
// comp = 0x5220C0(character); 0x4234A0(comp, &bone, hash); valid = 0x49DAD0(&bone); arg = 0x4D4D10(copy of bone ref,
// 16 B on the stack); 0x6352C0(item, arg, &identity, 0, 0, 1) (callee destroys arg); 0x16A8F70(&bone) releases ours.
// Bones: 0xA9611103 LeftHand_Weapon_Ref, 0x3FB256E5 RightHand_Weapon_Ref (crc32, AC4Tweaker dictionary).
namespace bottle {
struct Arg16 { uint32_t d[4]; };
static uint32_t g_ref = 0, g_loadRef = 0, g_ent = 0; static bool g_asked = false;
__declspec(align(16)) static float g_ident[16] = {1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1};
static uint32_t HcObj(uint32_t hc) { if (!hc) return 0; uint32_t o = RdOr<uint32_t>(hc, 0); int32_t f = (int32_t)RdOr<uint32_t>(hc + 8, 0); return o & (uint32_t)(f >> 31); }
static uint32_t CreateRef(uint64_t id) { __try { return ((uint32_t(__thiscall*)(void*, uint32_t, uint32_t, void*))0x00A0BE50)((void*)0x04DD5FA0, (uint32_t)id, (uint32_t)(id >> 32), nullptr); } __except (1) { return 0; } }
static uint32_t Template() {
    if (!g_ref) { g_ref = CreateRef(g_cfg.BottleEntity); if (!g_ref) return 0; }
    if (const uint32_t o = HcObj(g_ref)) return o;
    if (!g_asked) {
        g_asked = true; g_loadRef = CreateRef(g_cfg.BottleLoad);
        bool ok = false;
        __try {
            const int stream = ((int(__cdecl*)())0x00A3FB90)(), c = ((int(__cdecl*)())0x00A3FBA0)();
            ((char(__cdecl*)(int, int, int, uint64_t, int, int, int, int, int, char))0x00A2A6C0)(0, stream, c, g_cfg.BottleLoad, (int)(uintptr_t)&g_loadRef, 0, 0, 0, 0, 0);
            ok = true;
        } __except (1) {}
        Log("bottle: load asked for datafile %llX: %s", (unsigned long long)g_cfg.BottleLoad, ok ? "queued" : "EXCEPTION");
    }
    return 0;
}
static int Attach(uint32_t item, uint32_t ch, uint32_t bone) {
    __try {
        const uint32_t comp = ((uint32_t(__thiscall*)(uint32_t))0x005220C0)(ch);
        if (!comp) return -2;
        uint32_t ref = 0;
        ((void(__thiscall*)(uint32_t, uint32_t*, uint32_t))0x004234A0)(comp, &ref, bone);
        int r = -3;
        if (((char(__thiscall*)(uint32_t*))0x0049DAD0)(&ref)) {
            Arg16 a = {};
            ((void(__thiscall*)(Arg16*, uint32_t*))0x004D4D10)(&a, &ref);
            ((void(__thiscall*)(uint32_t, Arg16, void*, int, int, int))0x006352C0)(item, a, g_ident, 0, 0, 1);
            r = 1;
        }
        ((void(__thiscall*)(uint32_t*))0x016A8F70)(&ref);
        return r;
    } __except (1) { return -1; }
}
static void Show(uint32_t ch) {
    if (g_ent) return;
    const uint32_t tpl = Template();
    if (!tpl) { Log("bottle: model not loaded yet"); return; }
    uint32_t e = 0; int add = 0;
    __try { ((int(__thiscall*)(uint32_t, uint32_t*))0x00527BA0)(tpl, &e); } __except (1) { e = 0; }
    if (!e) { Log("bottle: copy failed"); return; }
    __try { const uint32_t w = ((uint32_t(__cdecl*)())0x0054D4D0)(); if (w) { ((void(__thiscall*)(uint32_t, uint32_t))0x0070E860)(w, e); add = 1; } } __except (1) { add = -1; }
    const int at = Attach(e, ch, g_cfg.BottleBone);
    g_ent = e;
    Log("bottle: copy %08X of %08X, world add %d, attach bone %08X -> %d", e, tpl, add, g_cfg.BottleBone, at);
}
static void Hide() {
    if (!g_ent) return;
    int r = 0;
    __try { const uint32_t w = RdOr<uint32_t>(g_ent + 0x5C, 0); if (w) { ((void(__thiscall*)(uint32_t, uint32_t))0x0070E880)(w, g_ent); r = 1; } } __except (1) { r = -1; }
    Log("bottle: removed %08X (%d)", g_ent, r); g_ent = 0;
}
}  // namespace bottle

static void DrinkRum() {''')
rep('        const char* path = "-"; int r = -2;\n        __try { r = anim::Start(','        const char* path = "-"; int r = -2;\n        if (g_cfg.Bottle) bottle::Show(g_player);\n        __try { r = anim::Start(')
rep('        Log("drink anim stopped (path %s)", path); g_animEnt = 0;','        Log("drink anim stopped (path %s)", path); g_animEnt = 0;\n        bottle::Hide();')
rep('    hud::g.lastTick = now;','    hud::g.lastTick = now;\n    { static DWORD lastPre = 0; if (g_cfg.Bottle && g_cfg.DrinkAnim && now - lastPre > 1000) { lastPre = now; bottle::Template(); } }')
rep('int DrinkAnim = 1, AnimMoveCancel = 1;','int Bottle = 1; uint32_t BottleBone = 0x3FB256E5; uint64_t BottleEntity = 0x797BCB4C3ull, BottleLoad = 0x797BCB4C1ull;\n    int DrinkAnim = 1, AnimMoveCancel = 1;')
rep('    c.AnimMoveCancel = IniI("Rum", "AnimMoveCancel", 1);','''    c.AnimMoveCancel = IniI("Rum", "AnimMoveCancel", 1);
    c.Bottle = IniI("Rum", "Bottle", 1);
    { char b[40]; GetPrivateProfileStringA("Rum", "BottleBone", "0x3FB256E5", b, sizeof b, g_ini); c.BottleBone = strtoul(b, nullptr, 0);
      GetPrivateProfileStringA("Rum", "BottleEntity", "0x797BCB4C3", b, sizeof b, g_ini); c.BottleEntity = _strtoui64(b, nullptr, 0);
      GetPrivateProfileStringA("Rum", "BottleLoad", "0x797BCB4C1", b, sizeof b, g_ini); c.BottleLoad = _strtoui64(b, nullptr, 0); }''')
open(p,'w',encoding='utf-8').write(s)
for f in ['AC4Healing.ini','../game/plugins/AC4Healing.ini']:
    t=open(f).read()
    if 'BottleBone' not in t: t=t.replace('AnimMoveCancel=1\n','AnimMoveCancel=1\n; rum bottle in his hand during the drink. Bone 0x3FB256E5 = right hand, 0xA9611103 = left hand.\nBottle=1\nBottleBone=0x3FB256E5\nBottleEntity=0x797BCB4C3\nBottleLoad=0x797BCB4C1\n',1)
    open(f,'w').write(t)
