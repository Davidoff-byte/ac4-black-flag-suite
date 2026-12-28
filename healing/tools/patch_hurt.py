p='ac4healing.cpp'; s=open(p,encoding='utf-8').read()
def rep(a,b):
    global s
    assert a in s, a[:60]; s=s.replace(a,b,1)
rep('int WheelRefill = 1;','int HurtKey = 0x4A; float HurtAmount = 0.25f; int WheelRefill = 1;')
rep('    c.WheelRefill = IniI("Rum", "WheelRefill", 1);','    c.HurtKey = IniI("Test", "HurtKey", 0x4A);\n    c.HurtAmount = IniF("Test", "HurtAmount", 0.25f);\n    c.WheelRefill = IniI("Rum", "WheelRefill", 1);')
rep('static float g_fireAcc = 0, g_fireD = -1, g_rumD = -1; static bool g_keyDown = false,','static float g_fireAcc = 0, g_fireD = -1, g_rumD = -1; static bool g_hurtDown = false, g_keyDown = false,')
rep('    g_keyDown = down;\n','''    g_keyDown = down;
    // test key: takes HurtAmount of max health through the same SetLife (never below 1, so it cannot kill)
    const bool hd = g_cfg.HurtKey && GameFocused() && (GetAsyncKeyState(g_cfg.HurtKey) & 0x8000)
        && !(GetAsyncKeyState(VK_CONTROL) & 0x8000) && !(GetAsyncKeyState(VK_MENU) & 0x8000) && !(GetAsyncKeyState(VK_SHIFT) & 0x8000);
    if (hd && !g_hurtDown && life > 1) {
        const int mx = MaxLife(g_hp); int nl = life - (int)ceilf(g_cfg.HurtAmount * mx); if (nl < 1) nl = 1;
        const bool ok = CallSetLife(g_hp, nl);
        Log("test hurt: life %d -> %d (max %d)%s", life, Life(g_hp), mx, ok ? "" : " EXCEPTION");
    }
    g_hurtDown = hd;
''')
open(p,'w',encoding='utf-8').write(s)
for f in ['AC4Healing.ini','../game/plugins/AC4Healing.ini']:
    t=open(f).read()
    if '[Test]' not in t: t+='\n[Test]\n; J (0x4A, unbound in the game) takes HurtAmount of max health, never below 1 health. HurtKey=0 turns it off.\nHurtKey=0x4A\nHurtAmount=0.25\n'
    open(f,'w').write(t)
