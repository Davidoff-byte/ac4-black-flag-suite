p='ac4healing.cpp'; s=open(p,encoding='utf-8').read()
def rep(a,b):
    global s
    assert a in s, a[:70]; s=s.replace(a,b,1)
rep('static void Log(const char* fmt, ...) {','void Log(const char* fmt, ...) {')
rep('// ---------------------------------------------------------------- config','''namespace hud { struct State { volatile LONG flasks, maxFlasks; volatile DWORD lastTick, lastChange; }; extern State g;
struct Cfg { int enabled; float x, y, scale, fadeAfter; }; extern Cfg cfg; void Start(); }

// ---------------------------------------------------------------- config''')
rep('    g_cfg = c;','''    g_cfg = c;
    hud::cfg.enabled = IniI("Hud", "Enabled", 1);
    hud::cfg.x = IniF("Hud", "X", 0.035f); hud::cfg.y = IniF("Hud", "Y", 0.12f);
    hud::cfg.scale = IniF("Hud", "Scale", 1.0f); hud::cfg.fadeAfter = IniF("Hud", "FadeAfter", 0.0f);
    hud::g.maxFlasks = c.FlaskMax;''')
rep('static void SaveFlasks() {','static void SaveFlasks() { hud::g.flasks = g_flasks; hud::g.lastChange = GetTickCount();')
rep('if (g_flasks > g_cfg.FlaskMax) g_flasks = g_cfg.FlaskMax;','if (g_flasks > g_cfg.FlaskMax) g_flasks = g_cfg.FlaskMax; hud::g.flasks = g_flasks; hud::g.lastChange = GetTickCount();')
rep('    if (!g_hp) return;\n    const int life = Life(g_hp);','    if (!g_hp) return;\n    if (g_flasks < 0) LoadFlasks();\n    hud::g.lastTick = now;\n    const int life = Life(g_hp);')
rep('    CreateThread(nullptr, 0, InstallThread, nullptr, 0, nullptr);\n    return TRUE;','    CreateThread(nullptr, 0, InstallThread, nullptr, 0, nullptr);\n    hud::Start();\n    return TRUE;')
open(p,'w',encoding='utf-8').write(s)
# struct defaults in hud.cpp must match the declaration (no initializers in a redeclaration): make hud.cpp's the definition
h=open('hud.cpp',encoding='utf-8').read()
h=h.replace('struct State { volatile LONG flasks = -1, maxFlasks = 3; volatile DWORD lastTick = 0, lastChange = 0; };\nState g;','struct State { volatile LONG flasks, maxFlasks; volatile DWORD lastTick, lastChange; };\nState g = {-1, 3, 0, 0};')
h=h.replace('struct Cfg { int enabled = 1; float x = 0.035f, y = 0.12f, scale = 1.0f; float fadeAfter = 0.0f; };\nCfg cfg;','struct Cfg { int enabled; float x, y, scale, fadeAfter; };\nCfg cfg = {1, 0.035f, 0.12f, 1.0f, 0.0f};')
open('hud.cpp','w',encoding='utf-8').write(h)
i=open('AC4Healing.ini').read()
i+='''
[Hud]
; rum flask counter (bottle icons), drawn only while you are in the world. X / Y = top-left corner as a fraction of the
; screen (0.035 / 0.12 = under the health bar), Scale = size, FadeAfter = seconds after a change before it fades (0 = always shown)
Enabled=1
X=0.035
Y=0.12
Scale=1.0
FadeAfter=0
'''
open('AC4Healing.ini','w').write(i)
