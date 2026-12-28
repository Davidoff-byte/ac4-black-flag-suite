p='ac4healing.cpp'; s=open(p,encoding='utf-8').read()
def rep(a,b):
    global s
    assert a in s, a[:70]; s=s.replace(a,b,1)
rep('int RumProps = 1; float RumPropRadius = 3.0f;','int RumProps = 1; float RumPropRadius = 3.0f; int WheelRefill = 1; float WheelCooldown = 300.0f, WheelRadius = 25.0f;')
rep('    c.DrunkEffect = IniI("Rum", "DrunkEffect", 0);','''    c.WheelRefill = IniI("Rum", "WheelRefill", 1);
    c.WheelCooldown = IniF("Rum", "WheelCooldown", 300.0f);
    c.WheelRadius = IniF("Rum", "WheelRadius", 25.0f);
    c.DrunkEffect = IniI("Rum", "DrunkEffect", 0);''')
rep('// ---------------------------------------------------------------- game-thread tick','''// ---------------------------------------------------------------- 3c. refill at the Jackdaw's wheel
// 0x11FE840 thiscall(GcLShip, char flag) retn 4 = take (1) / leave (0) the helm: writes GcLShip+0x39A only when it changes
// (co-op evidence helm-state-2026-11-21 + IDA here). GcLShip+0xA4 = the ship entity. Hook: 6-byte inline
// (55 8B EC 8B 45 08, no relative operands) -> trampoline. Only a 0 -> 1 change is queued; the tick checks that the
// player stands within WheelRadius of that ship entity.
constexpr uintptr_t kHelmSet = 0x011FE840;
static const uint8_t kHelmBytes[6] = {0x55, 0x8B, 0xEC, 0x8B, 0x45, 0x08};
typedef int(__fastcall* HelmFn)(uint32_t, void*, int);
static HelmFn oHelmSet = nullptr;
static volatile LONG g_helmShipEnt = 0;
static int __fastcall HkHelmSet(uint32_t gcl, void* edx, int flag) {
    if ((uint8_t)flag == 1 && RdOr<uint8_t>(gcl + 0x39A, 1) == 0) InterlockedExchange(&g_helmShipEnt, (LONG)RdOr<uint32_t>(gcl + 0xA4, 0));
    return oHelmSet(gcl, edx, flag);
}
static bool InstallHelmHook() {
    if (!BytesAre(kHelmSet, kHelmBytes, 6)) { Log("HOOK FAIL HelmSet @%08X (bytes differ)", (unsigned)kHelmSet); return false; }
    uint8_t* tr = (uint8_t*)VirtualAlloc(nullptr, 16, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!tr) return false;
    memcpy(tr, (void*)kHelmSet, 6); tr[6] = 0xE9; *(int32_t*)(tr + 7) = (int32_t)((kHelmSet + 6) - ((uintptr_t)tr + 11));
    oHelmSet = (HelmFn)tr;
    DWORD old; VirtualProtect((void*)kHelmSet, 6, PAGE_EXECUTE_READWRITE, &old);
    uint8_t* p = (uint8_t*)kHelmSet; p[0] = 0xE9; *(int32_t*)(p + 1) = (int32_t)((uintptr_t)&HkHelmSet - (kHelmSet + 5)); p[5] = 0x90;
    VirtualProtect((void*)kHelmSet, 6, old, &old); FlushInstructionCache(GetCurrentProcess(), (void*)kHelmSet, 6);
    Log("hook ok HelmSet @%08X", (unsigned)kHelmSet);
    return true;
}

// ---------------------------------------------------------------- game-thread tick''')
rep('static LONG g_nHeal = 0;','static LONG g_nHeal = 0; static DWORD g_lastWheelRefill = 0;')
rep('RefillFlasks("tavern"); }','''RefillFlasks("tavern"); }
    if (const uint32_t ship = (uint32_t)InterlockedExchange(&g_helmShipEnt, 0)) {
        float sp[3]; const bool near = havePos && EntPos(ship, sp)
            && (sp[0] - pp[0]) * (sp[0] - pp[0]) + (sp[1] - pp[1]) * (sp[1] - pp[1]) + (sp[2] - pp[2]) * (sp[2] - pp[2]) <= g_cfg.WheelRadius * g_cfg.WheelRadius;
        const bool ready = !g_lastWheelRefill || now - g_lastWheelRefill >= (DWORD)(g_cfg.WheelCooldown * 1000);
        Log("helm taken: ship %08X, player %s, refill %s", ship, near ? "aboard" : "not near", !g_cfg.WheelRefill ? "off" : ready ? "ready" : "on cooldown");
        if (g_cfg.WheelRefill && near && ready) { if (g_flasks < 0) LoadFlasks(); if (g_flasks < g_cfg.FlaskMax) { g_lastWheelRefill = now; RefillFlasks("ship's wheel"); } }
    }''')
rep('    for (int i = 0; i < 50 && !InstallDrinkSlot(); ++i) Sleep(100);','    for (int i = 0; i < 50 && !InstallDrinkSlot(); ++i) Sleep(100);\n    InstallHelmHook();')
open(p,'w',encoding='utf-8').write(s)
p='AC4Healing.ini'; s=open(p).read()
s=s.replace('CargoPerFlask=0\n',"CargoPerFlask=0\n; taking the Jackdaw's wheel fills every flask, at most once per WheelCooldown seconds\nWheelRefill=1\nWheelCooldown=300\nWheelRadius=25\n")
open(p,'w').write(s)
