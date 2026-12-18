p='ac4healing.cpp'; s=open(p,encoding='utf-8').read()
def rep(a,b):
    global s
    assert a in s, a[:70]; s=s.replace(a,b,1)
rep('}  // namespace scene\n', r'''static uint32_t Kit() {
    __try {
        const uint32_t comp = ((uint32_t(__fastcall*)(uint32_t, void*, uint32_t))0x005200C0)(g_player, nullptr, *(uint32_t*)0x0278480C);
        if (!comp) return 0; uint32_t kit = *(uint32_t*)(comp + 92); return kit ? kit : bottle::HcObj(*(uint32_t*)(comp + 12));
    } __except (1) { return 0; }
}
// 0x489970 ActionKit::FindAction thiscall(kit, alias) -> Action*
static uint32_t Find(uint32_t alias) { const uint32_t k = Kit(); if (!k) return 0; __try { return ((uint32_t(__thiscall*)(uint32_t, uint32_t))0x00489970)(k, alias); } __except (1) { return 0; } }
static void Dump(uint32_t alias) {
    const uint32_t a = Find(alias);
    char line[600]; int n = sprintf_s(line, "actdump %08X action %08X:", alias, a);
    for (int i = 0; a && i < 0x40; i += 4) n += sprintf_s(line + n, sizeof line - n, " %08X", RdOr<uint32_t>(a + i, 0));
    Log("%s", line);
}
}  // namespace scene
''')
rep('    { static DWORD lastS = 0; if (now - lastS > 1000) { lastS = now; scene::Push(); } }', r'''    { static DWORD lastS = 0; if (now - lastS > 1000) { lastS = now; scene::Push();
        char f[MAX_PATH]; strcpy_s(f, g_ini); if (char* e = strrchr(f, '\\')) strcpy_s(e + 1, MAX_PATH - (e + 1 - f), "AC4Healing.actdump");
        FILE* af = nullptr; if (fopen_s(&af, f, "rb") == 0 && af) { char b[400] = {}; fread(b, 1, sizeof b - 1, af); fclose(af); DeleteFileA(f);
            for (char* t = strtok(b, " \r\n,"); t; t = strtok(nullptr, " \r\n,")) scene::Dump(strtoul(t, nullptr, 16)); } } }''')
open(p,'w',encoding='utf-8').write(s)
