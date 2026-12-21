// Offline self-test harness for the AC4LivingCaribbean CORE-V2 probe plugin logic.
// Includes the plugin's real log.cpp + hooks.cpp + state.cpp directly (not copies).
// Covers: BCrypt SHA-256, expected-prologue table vs exe file bytes for all 5 hook targets
// (incl. pad hook 0x00744CF0 file 0x337CF0), x86 length decoder, JSON escaping, Gate_Decide,
// Config_Load old + new keys, log open/emit, P6 state round-trip / atomic write / corrupt+truncated+
// schema fallback / quarantine, hook-target safety failures.
// Build: cl /nologo /EHsc /EHa selftest_main.cpp /Fe:selftest.exe bcrypt.lib
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

#include "..\..\..\src\AC4LivingCaribbean\common.h"

// Globals normally defined in probe.cpp / log.cpp.
Config g_cfg;
wchar_t g_asiPathW[MAX_PATH * 2] = { 0 };
wchar_t g_exePathW[MAX_PATH * 2] = { 0 };
wchar_t g_iniPathW[MAX_PATH * 2] = { 0 };
wchar_t g_logDirW[MAX_PATH * 2] = { 0 };
char g_logDirUtf8[MAX_PATH * 4] = { 0 };
char g_asiSha[65] = "test-asi-sha";
char g_exeSha[65] = { 0 };
char g_commit[64] = "selftest";
char g_tree[64] = "selftest";
uintptr_t g_exeBase = ACLC_EXE_STATIC_BASE;
volatile LONG g_stop = 0;
volatile LONG g_gateMatched = 0;
volatile LONG g_cleanExitWritten = 0;
volatile LONG g_playerHp = 0;
volatile LONG g_playerHpValid = 0;
volatile LONG g_padBlock = 0;

// CORE-V4: hooks.cpp references the P5c probe stub/trampoline; legacy selftest links hooks.cpp
// without probe.cpp, so provide inert test definitions (no P5c checks added to legacy 91/0).
extern "C" void* g_p5cPumpTrampoline = nullptr;
extern "C" void __cdecl P5c_EventPumpStub(void) {}

bool Probe_LookupHealthBinding(uint32_t, uint32_t*, int*, int*, int*) { return false; }
// CORE-V3: hooks.cpp forwards feature health records when featureAny=1; the legacy CORE-V2
// selftest does not link features.cpp, so satisfy the symbol with an inert stub.
void Feature_OnHookRecord(int, uint32_t, int, int, bool, int, bool, int, bool, uint32_t, bool) {}

#include "..\..\..\src\AC4LivingCaribbean\log.cpp"
#include "..\..\..\src\AC4LivingCaribbean\hooks.cpp"
#include "..\..\..\src\AC4LivingCaribbean\state.cpp"

static int g_fail = 0;
static int g_pass = 0;
static void Check(bool cond, const char* what)
{
    if (cond) { ++g_pass; printf("PASS %s\n", what); }
    else { ++g_fail; printf("FAIL %s\n", what); }
}

static void WriteIni(const wchar_t* path, const char* body)
{
    FILE* f = nullptr;
    _wfopen_s(&f, path, L"wb");
    if (f) { fwrite(body, 1, strlen(body), f); fclose(f); }
}

static bool ReadAll(const wchar_t* path, char* out, size_t cap)
{
    if (out && cap) out[0] = 0;
    HANDLE h = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                           nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    DWORD got = 0;
    BOOL ok = ReadFile(h, out, (DWORD)(cap - 1), &got, nullptr);
    CloseHandle(h);
    if (!ok) return false;
    out[got] = 0;
    return true;
}

static bool FileContains(const wchar_t* path, const char* needle)
{
    char buf[65536];
    if (!ReadAll(path, buf, sizeof(buf))) {
        printf("     [FileContains] read failed: %ls\n", path);
        return false;
    }
    bool found = strstr(buf, needle) != nullptr;
    if (!found) printf("     [FileContains] needle not found: %s (bytes=%u)\n", needle, (unsigned)strlen(buf));
    return found;
}

static bool WriteBytes(const wchar_t* path, const char* body)
{
    FILE* f = nullptr;
    _wfopen_s(&f, path, L"wb");
    if (!f) return false;
    fwrite(body, 1, strlen(body), f);
    fclose(f);
    return true;
}

static bool DirHasSuffixFile(const wchar_t* dir, const wchar_t* suffix)
{
    wchar_t pat[MAX_PATH * 2];
    swprintf_s(pat, _countof(pat), L"%s\\*%s*", dir, suffix);
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW(pat, &fd);
    if (h == INVALID_HANDLE_VALUE) return false;
    FindClose(h);
    return true;
}

int main(int argc, char** argv)
{
    const wchar_t* exePath = L"D:\\SteamLibrary\\steamapps\\common\\Assassin's Creed IV Black Flag\\AC4BFSP.exe";
    if (argc > 1) {
        static wchar_t wbuf[MAX_PATH * 2];
        MultiByteToWideChar(CP_ACP, 0, argv[1], -1, wbuf, (int)(sizeof(wbuf) / sizeof(wbuf[0])));
        exePath = wbuf;
    }

    // 1. SHA-256 of the installed exe.
    char sha[65] = { 0 };
    bool hashed = Sha256FileW(exePath, sha);
    Check(hashed, "Sha256FileW(exe) returns true");
    Check(strcmp(sha, ACLC_KNOWN_EXE_SHA256) == 0, "exe sha256 == bc11ad79...ab5150");
    printf("     exe sha256 = %s\n", sha);
    char badSha[65] = { 0 };
    Check(!Sha256FileW(L"Z:\\no\\such\\file.exe", badSha), "Sha256FileW(missing) returns false");

    // 2. Expected-prologue table vs exe file bytes for all 5 hook targets (including pad hook).
    FILE* ef = nullptr;
    _wfopen_s(&ef, exePath, L"rb");
    Check(ef != nullptr, "open exe for prologue table check");
    if (ef) {
        for (int c = 1; c <= HT_PAD; ++c) {
            const TargetInfo& ci = kCand[c];
            long off = (long)(ci.vaAbs - ACLC_EXE_STATIC_BASE - 0xC00u);
            uint8_t fileBytes[16] = { 0 };
            fseek(ef, off, SEEK_SET);
            size_t got = fread(fileBytes, 1, 16, ef);
            bool eq = got >= (size_t)ci.stolenLen && memcmp(fileBytes, ci.expected, (size_t)ci.stolenLen) == 0;
            char what[160];
            _snprintf_s(what, sizeof(what), _TRUNCATE, "prologue bytes %s VA 0x%08X file 0x%lX == expected",
                        ci.name, ci.vaAbs, off);
            Check(eq, what);
            const char* reason = nullptr;
            int len = DecodeStolenLen(fileBytes, 16, ci.stolenLen, &reason);
            Check(len == ci.stolenLen, "decoder accepts expected prologue (whole instructions, len 6)");
        }
        fclose(ef);
    }
    Check(kCand[HT_PAD].vaAbs == 0x00744CF0u, "pad hook table VA == 0x00744CF0");
    Check((0x00744CF0u - ACLC_EXE_STATIC_BASE - 0xC00u) == 0x3440F0u, "pad hook file offset == 0x3440F0 (RVA 0x344CF0 - 0xC00)");

    // 3. Decoder negative / extra cases.
    {
        const char* r = nullptr;
        const uint8_t bCall[] = { 0xE8, 0x00, 0x00, 0x00, 0x00, 0x00 };
        const uint8_t bJmp[] = { 0xE9, 0x00, 0x00, 0x00, 0x00, 0x00 };
        const uint8_t bInt3[] = { 0xCC, 0x90, 0x90, 0x90, 0x90, 0x90 };
        const uint8_t bUnknown[] = { 0x0F, 0x0B, 0x90, 0x90, 0x90, 0x90 };
        const uint8_t bRet[] = { 0x55, 0xC3, 0x00, 0x00, 0x00, 0x00 };
        const uint8_t bFastcall[] = { 0x55, 0x8B, 0xEC, 0x56, 0x8B, 0xF1 };
        const uint8_t bPad[] = { 0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x08 };
        const uint8_t bMovDisp[] = { 0x8B, 0x81, 0xF8, 0x07, 0x00, 0x00 };
        Check(DecodeStolenLen(bCall, 6, 6, &r) == 0, "decoder rejects call rel32");
        Check(DecodeStolenLen(bJmp, 6, 6, &r) == 0, "decoder rejects jmp rel32");
        Check(DecodeStolenLen(bInt3, 6, 6, &r) == 0, "decoder rejects int3");
        Check(DecodeStolenLen(bUnknown, 6, 6, &r) == 0, "decoder rejects unknown opcode 0F 0B");
        Check(DecodeStolenLen(bRet, 6, 6, &r) == 0, "decoder rejects ret");
        Check(DecodeStolenLen(bFastcall, 6, 6, &r) == 6, "decoder accepts 55 8B EC 56 8B F1");
        Check(DecodeStolenLen(bPad, 6, 6, &r) == 6, "decoder accepts pad hook 55 8B EC 83 EC 08");
        Check(DecodeStolenLen(bMovDisp, 6, 6, &r) == 6, "decoder accepts 8B 81 disp32 (mov eax,[ecx+0x7F8])");
    }

    // 4. JSON escaping / hex normalisation.
    {
        char esc[128];
        JsonEscape("a\"b\\c\nd\x01", esc, sizeof(esc));
        Check(strcmp(esc, "a\\\"b\\\\c\\nd\\u0001") == 0, "JsonEscape quote/backslash/newline/control");
        char normal[65];
        const char* upper = "BC11AD7924E1ECA7363EE86AA3332C05386D0A05896C0B7370131DAEE9AB5150";
        NormaliseHexLower(upper, normal);
        Check(strcmp(normal, ACLC_KNOWN_EXE_SHA256) == 0, "NormaliseHexLower uppercases -> lowercase");
        NormaliseHexLower("1234", normal);
        Check(normal[0] == 0, "NormaliseHexLower rejects short");
        NormaliseHexLower("zz11ad7924e1eca7363ee86aa3332c05386d0a05896c0b7370131daee9ab5150", normal);
        Check(normal[0] == 0, "NormaliseHexLower rejects non-hex");
    }

    // 5. Gate_Decide branches.
    {
        Config c;
        ZeroMemory(&c, sizeof(c));
        char exp[65];
        const char* src = nullptr;
        strcpy_s(c.expectedExeSha, sizeof(c.expectedExeSha), ACLC_KNOWN_EXE_SHA256);
        Check(Gate_Decide(c, ACLC_KNOWN_EXE_SHA256, exp, &src) && strcmp(src, "ini") == 0,
              "Gate_Decide ini match -> MATCH source ini");
        Check(!Gate_Decide(c, ACLC_ZERO_SHA256, exp, &src), "Gate_Decide wrong actual -> MISMATCH");
        c.gateTestMismatch = true;
        c.expectedExeSha[0] = 0;
        Check(!Gate_Decide(c, ACLC_KNOWN_EXE_SHA256, exp, &src) &&
              strcmp(exp, ACLC_ZERO_SHA256) == 0 && strcmp(src, "mismatch_zero") == 0,
              "Gate_Decide GateTestMismatch -> expected all-zero, MISMATCH");
        strcpy_s(c.overrideSha, sizeof(c.overrideSha), ACLC_KNOWN_EXE_SHA256);
        c.hasOverride = true;
        Check(Gate_Decide(c, ACLC_KNOWN_EXE_SHA256, exp, &src) && strcmp(src, "override") == 0,
              "Gate_Decide mismatch mode + override -> override expected, MATCH");
        c.gateTestMismatch = false;
        strcpy_s(c.overrideSha, sizeof(c.overrideSha), ACLC_ZERO_SHA256);
        Check(!Gate_Decide(c, ACLC_KNOWN_EXE_SHA256, exp, &src) && strcmp(src, "override") == 0,
              "Gate_Decide override=zeros -> MISMATCH source override");
        ZeroMemory(&c, sizeof(c));
        Check(Gate_Decide(c, ACLC_KNOWN_EXE_SHA256, exp, &src) && strcmp(src, "default") == 0 &&
              strcmp(exp, ACLC_KNOWN_EXE_SHA256) == 0,
              "Gate_Decide empty cfg -> default known sha, MATCH");
        Check(!Gate_Decide(c, "(hash-failed)", exp, &src), "Gate_Decide non-hex actual -> MISMATCH");
    }

    // 6. Hook target helpers + fail-safe verify on unmapped VA (no exe mapped at 0x744CF0 here).
    {
        Check(CandidateToTarget(CAND_EVENT_SEND) == HT_EVENT_SEND, "CandidateToTarget event_send");
        Check(CandidateToTarget(CAND_DAMAGE_REACTION) == HT_DAMAGE_REACTION, "CandidateToTarget damage_reaction");
        Check(CandidateToTarget(CAND_HEALTH_SETTER) == HT_NPC_HEALTH, "CandidateToTarget health_setter");
        Check(CandidateToTarget(CAND_PLAYER_HEALTH_SETTER) == HT_PLAYER_HEALTH, "CandidateToTarget player_health_setter");
        Check(strcmp(HookTargetName(HT_PAD), "pad_hook") == 0, "HookTargetName HT_PAD == pad_hook");
        HookVerifyResult bad = Hooks_VerifyAndInstallTarget(HT_NONE);
        Check(!bad.verified && !bad.installed && strcmp(bad.reason, "invalid_target") == 0,
              "Hooks_VerifyAndInstallTarget(invalid) -> not installed, reason invalid_target");
        HookVerifyResult pad = Hooks_VerifyAndInstallTarget(HT_PAD);
        Check(!pad.verified && !pad.installed && pad.vaAbs == 0x00744CF0u,
              "Hooks_VerifyAndInstallTarget(pad) on unmapped VA fails safely (no install)");
        Check(Hooks_InstalledCount() == 0, "Hooks_InstalledCount() == 0 after failed verify");
    }

    // 7. Config_Load branches using temp ini files (old P1 contract + new CORE-V2 keys).
    {
        wchar_t dir[MAX_PATH * 2];
        GetCurrentDirectoryW(_countof(dir), dir);
        wchar_t tmp[MAX_PATH * 2];
        swprintf_s(tmp, _countof(tmp), L"%s\\selftest_tmp", dir);
        CreateDirRecursiveW(tmp);
        swprintf_s(g_asiPathW, _countof(g_asiPathW), L"%s\\fake\\AC4LivingCaribbean.asi", tmp);

        const char* ini1 =
            "[Core]\r\n"
            "ExpectedExeSha256=bc11ad7924e1eca7363ee86aa3332c05386d0a05896c0b7370131daee9ab5150\r\n"
            "GateTestMismatch=0\r\n"
            "LogDir=D:\\Default Project\\projects\\ac4-living-caribbean\\work\\phase1\\plugin\\selftest_tmp\\logs1\r\n"
            "[Probe]\r\n"
            "Card=P1\r\n"
            "P1_1_Enable=1          ; attach-only, no engine hooks\r\n"
            "P1_2_GateMismatch=0\r\n"
            "P1_3_Candidate=none\r\n"
            "P1_4_Enable=0\r\n"
            "AllFeatureSubsystems=0\r\n"
            "ActionKeyVK=120\r\n";
        swprintf_s(g_iniPathW, _countof(g_iniPathW), L"%s\\ini1.ini", tmp);
        WriteIni(g_iniPathW, ini1);
        bool ok = Config_Load();
        Check(ok && g_cfg.p1_1 && !g_cfg.p1_4 && g_cfg.candidate == CAND_NONE && !g_cfg.gateTestMismatch &&
              g_cfg.actionKeyVk == 120 && !g_cfg.hasOverride && strcmp(g_cfg.card, "P1") == 0,
              "Config_Load ini1: old P1 attach-only defaults unchanged");
        Check(!g_cfg.p2Enable && !g_cfg.p2AutoSpawn && g_cfg.p2SpawnKeyVk == 0 && g_cfg.p2DespawnKeyVk == 0 &&
              g_cfg.p2OffsetX == 2.0f && g_cfg.p2OffsetY == 0.0f && g_cfg.p2OffsetZ == 0.0f,
              "Config_Load ini1: P2 keys default off / offset 2,0,0");
        Check(!g_cfg.observeEnable && !g_cfg.observeEventSend && !g_cfg.snapshotEnable &&
              !g_cfg.p4Enable && g_cfg.p4ReadKeyVk == 0 && !g_cfg.p6Enable && !g_cfg.p6AutoSave &&
              g_cfg.p6SaveKeyVk == 0,
              "Config_Load ini1: Observer/P4/P6 keys default off");
        {
            wchar_t expPath[MAX_PATH * 2];
            swprintf_s(expPath, _countof(expPath), L"%s\\fake\\state\\living-caribbean-state.json", tmp);
            Check(wcscmp(g_cfg.statePathW, expPath) == 0,
                  "Config_Load: default StatePath = <asi dir>\\state\\living-caribbean-state.json");
        }

        const char* ini2 =
            "[Core]\r\n"
            "ExpectedExeSha256=bc11ad7924e1eca7363ee86aa3332c05386d0a05896c0b7370131daee9ab5150\r\n"
            "GateTestMismatch=0\r\n"
            "ExpectedExeSha256Override=0000000000000000000000000000000000000000000000000000000000000000\r\n"
            "LogDir=D:\\Default Project\\projects\\ac4-living-caribbean\\work\\phase1\\plugin\\selftest_tmp\\logs2\r\n"
            "[Probe]\r\n"
            "Card=P1\r\n"
            "P1_1_Enable=0\r\n"
            "P1_2_GateMismatch=1\r\n"
            "P1_3_Candidate=event_send   ; candidate\r\n"
            "P1_4_Enable=0\r\n"
            "AllFeatureSubsystems=0\r\n";
        swprintf_s(g_iniPathW, _countof(g_iniPathW), L"%s\\ini2.ini", tmp);
        WriteIni(g_iniPathW, ini2);
        ok = Config_Load();
        Check(ok && g_cfg.gateTestMismatch && g_cfg.hasOverride && strcmp(g_cfg.overrideSha, ACLC_ZERO_SHA256) == 0 &&
              g_cfg.candidate == CAND_EVENT_SEND && g_cfg.actionKeyVk == 0,
              "Config_Load ini2: P1_2_GateMismatch=1 triggers mismatch, override, candidate event_send");

        const char* ini3 =
            "[Probe]\r\nCard=P1\r\nP1_3_Candidate=health_setter\r\nP1_4_Enable=1\r\n";
        swprintf_s(g_iniPathW, _countof(g_iniPathW), L"%s\\ini3.ini", tmp);
        WriteIni(g_iniPathW, ini3);
        ok = Config_Load();
        Check(!ok, "Config_Load ini3 (no LogDir) -> not ok");

        const char* ini4 =
            "[Core]\r\nLogDir=D:\\Default Project\\projects\\ac4-living-caribbean\\work\\phase1\\plugin\\selftest_tmp\\logs4\r\n"
            "[Probe]\r\nP1_3_Candidate=player_health_setter\r\nAllFeatureSubsystems=1\r\n";
        swprintf_s(g_iniPathW, _countof(g_iniPathW), L"%s\\ini4.ini", tmp);
        WriteIni(g_iniPathW, ini4);
        ok = Config_Load();
        Check(ok && g_cfg.candidate == CAND_PLAYER_HEALTH_SETTER && g_cfg.allFeatureSubsystems,
              "Config_Load ini4: player_health_setter + AllFeatureSubsystems=1 parsed");

        const char* ini5 =
            "[Core]\r\nLogDir=D:\\Default Project\\projects\\ac4-living-caribbean\\work\\phase1\\plugin\\selftest_tmp\\logs5\r\n"
            "[Probe]\r\nP1_3_Candidate=damage_reaction\r\n";
        swprintf_s(g_iniPathW, _countof(g_iniPathW), L"%s\\ini5.ini", tmp);
        WriteIni(g_iniPathW, ini5);
        ok = Config_Load();
        Check(ok && g_cfg.candidate == CAND_DAMAGE_REACTION, "Config_Load ini5: damage_reaction parsed");

        const char* ini6 =
            "[Core]\r\nLogDir=D:\\Default Project\\projects\\ac4-living-caribbean\\work\\phase1\\plugin\\selftest_tmp\\logs6\r\n"
            "[Probe]\r\nP1_3_Candidate=bogus\r\n";
        swprintf_s(g_iniPathW, _countof(g_iniPathW), L"%s\\ini6.ini", tmp);
        WriteIni(g_iniPathW, ini6);
        ok = Config_Load();
        Check(ok && g_cfg.candidate == -1, "Config_Load ini6: unknown candidate -> -1");

        // CORE-V2 keys ini
        char ini7[2048];
        _snprintf_s(ini7, sizeof(ini7), _TRUNCATE,
                    "[Core]\r\nLogDir=D:\\Default Project\\projects\\ac4-living-caribbean\\work\\phase2\\core\\selftest_tmp\\logs7\r\n"
                    "StatePath=D:\\Test\\my state\\sidecar.json\r\n"
                    "[Probe]\r\nCard=P2\r\nP1_1_Enable=1\r\nP1_4_Enable=1\r\n"
                    "P2_Enable=1\r\nP2_AutoSpawn=1\r\nP2_SpawnKeyVK=118\r\nP2_DespawnKeyVK=119\r\n"
                    "P2_OffsetX=3.5\r\nP2_OffsetY=-1.25\r\nP2_OffsetZ=0.5\r\n"
                    "Observe_Enable=1\r\nObserve_EventSend=1\r\nSnapshot_Enable=1\r\n"
                    "P4_Enable=1\r\nP4_ReadKeyVK=121\r\n"
                    "P6_Enable=1\r\nP6_AutoSave=1\r\nP6_SaveKeyVK=115\r\nP6_Note=hello note\r\n"
                    "ActionKeyVK=120\r\nAllFeatureSubsystems=0\r\n");
        swprintf_s(g_iniPathW, _countof(g_iniPathW), L"%s\\ini7.ini", tmp);
        WriteIni(g_iniPathW, ini7);
        ok = Config_Load();
        Check(ok && g_cfg.p2Enable && g_cfg.p2AutoSpawn && g_cfg.p2SpawnKeyVk == 118 &&
              g_cfg.p2DespawnKeyVk == 119 && g_cfg.p2OffsetX == 3.5f &&
              g_cfg.p2OffsetY == -1.25f && g_cfg.p2OffsetZ == 0.5f,
              "Config_Load ini7: P2 keys parsed");
        Check(g_cfg.observeEnable && g_cfg.observeEventSend && g_cfg.snapshotEnable, "Config_Load ini7: Observe keys parsed");
        Check(g_cfg.p4Enable && g_cfg.p4ReadKeyVk == 121, "Config_Load ini7: P4 keys parsed");
        Check(g_cfg.p6Enable && g_cfg.p6AutoSave && g_cfg.p6SaveKeyVk == 115 &&
              strcmp(g_cfg.p6Note, "hello note") == 0 && g_cfg.hasStatePath &&
              wcscmp(g_cfg.statePathW, L"D:\\Test\\my state\\sidecar.json") == 0,
              "Config_Load ini7: P6 keys + explicit StatePath parsed");
        Check(g_cfg.p1_1 && g_cfg.p1_4 && g_cfg.candidate == CAND_NONE && g_cfg.actionKeyVk == 120,
              "Config_Load ini7: old P1 keys still parsed alongside new keys");

        // CORE-V2B: frozen P5 card key contract (no P5_Enable key in card; P5_Adapter enables it).
        const char* ini8 =
            "[Core]\r\nLogDir=D:\\Default Project\\projects\\ac4-living-caribbean\\work\\phase2\\core\\selftest_tmp\\logs8\r\n"
            "[Probe]\r\nCard=P5\r\n"
            "P5_Adapter=imgui_present\r\n"
            "P5_1_AutoTriggerAtInWorldMs=3000\r\n"
            "P5_TriggerKey=0x4E\r\n"
            "P5_NoticeText=LC-P5-NOTICE-01\r\n"
            "P5_NoticeDurationMs=3000\r\n"
            "P5_NoticeFadeMs=500\r\n"
            "P5_2_Cycles=0\r\n"
            "P5_2_NoticeDurationMs=1500\r\n"
            "P5_2_NoticeFadeMs=300\r\n"
            "AllFeatureSubsystems=0\r\n";
        swprintf_s(g_iniPathW, _countof(g_iniPathW), L"%s\\ini8.ini", tmp);
        WriteIni(g_iniPathW, ini8);
        ok = Config_Load();
        Check(ok && g_cfg.p5Enable && g_cfg.p5AdapterSupported &&
              strcmp(g_cfg.p5Adapter, "imgui_present") == 0 && g_cfg.p5AutoTriggerMs == 3000 &&
              g_cfg.p5TriggerKey == 0x4E && strcmp(g_cfg.p5NoticeText, "LC-P5-NOTICE-01") == 0 &&
              g_cfg.p5NoticeDurationMs == 3000 && g_cfg.p5NoticeFadeMs == 500 &&
              g_cfg.p5Cycles == 0 && g_cfg.p5CyclesDurationMs == 1500 && g_cfg.p5CyclesFadeMs == 300,
              "Config_Load ini8: frozen P5 card keys parsed (hex P5_TriggerKey 0x4E, adapter enables P5)");

        // Frozen P2 card key contract.
        const char* ini9 =
            "[Core]\r\nLogDir=D:\\Default Project\\projects\\ac4-living-caribbean\\work\\phase2\\core\\selftest_tmp\\logs9\r\n"
            "[Probe]\r\nCard=P2\r\n"
            "P2_1_Route=cached_builder_clone\r\n"
            "P2_1_RequestedOffset=2.0,0.0,0.0\r\n"
            "P2_1_HoldSeconds=30\r\n"
            "P2_2_FightSettingsProbe=0\r\n"
            "P2_3_Cycles=0\r\n"
            "LegacyPadIdHook=1\r\n"
            "AllFeatureSubsystems=0\r\n";
        swprintf_s(g_iniPathW, _countof(g_iniPathW), L"%s\\ini9.ini", tmp);
        WriteIni(g_iniPathW, ini9);
        ok = Config_Load();
        Check(ok && g_cfg.p2Enable && g_cfg.p2AutoSpawn && g_cfg.p2RoutePresent &&
              strcmp(g_cfg.p2Route, "cached_builder_clone") == 0 &&
              g_cfg.p2OffsetX == 2.0f && g_cfg.p2OffsetY == 0.0f && g_cfg.p2OffsetZ == 0.0f &&
              g_cfg.p2HoldSeconds == 30 && g_cfg.p2FightSettingsProbe == 0 && g_cfg.p2Cycles == 0 &&
              g_cfg.legacyPadIdHookPresent && g_cfg.legacyPadIdHook == 1,
              "Config_Load ini9: frozen P2 card keys parsed (P2_1_Route enables P2 + auto-spawn)");

        // Frozen P3 card key contract.
        const char* ini10 =
            "[Core]\r\nLogDir=D:\\Default Project\\projects\\ac4-living-caribbean\\work\\phase2\\core\\selftest_tmp\\logs10\r\n"
            "[Probe]\r\nCard=P3\r\n"
            "P3_SpawnRoute=cached_builder_clone\r\n"
            "P3_1_Enable=1\r\n"
            "P3_1_ObserveSeconds=30\r\n"
            "P3_2_ScriptedAggro=0\r\n"
            "P3_3_PatrolObserve=0\r\n"
            "P3_ObserveMethod=poll\r\n"
            "LegacyPadIdHook=1\r\n"
            "AllFeatureSubsystems=0\r\n";
        swprintf_s(g_iniPathW, _countof(g_iniPathW), L"%s\\ini10.ini", tmp);
        WriteIni(g_iniPathW, ini10);
        ok = Config_Load();
        Check(ok && g_cfg.p3Requested && g_cfg.p2Enable && g_cfg.p2AutoSpawn && g_cfg.observeEnable &&
              g_cfg.snapshotEnable && g_cfg.p3ObserveSeconds == 30 && g_cfg.p3ScriptedAggro == 0 &&
              g_cfg.p3PatrolObserve == 0 && strcmp(g_cfg.p3ObserveMethod, "poll") == 0 &&
              strcmp(g_cfg.p3SpawnRoute, "cached_builder_clone") == 0,
              "Config_Load ini10: frozen P3 card keys parsed (P3_1_Enable implies clone spawn + observer)");

        // Frozen P4 card key contract.
        const char* ini11 =
            "[Core]\r\nLogDir=D:\\Default Project\\projects\\ac4-living-caribbean\\work\\phase2\\core\\selftest_tmp\\logs11\r\n"
            "[Probe]\r\nCard=P4\r\n"
            "P4_1_ReadNotoriety=1\r\n"
            "P4_2_WriteNotoriety=0\r\n"
            "P4_2_Delta=1\r\n"
            "P4_3_FactionRead=0\r\n"
            "P4_4_TimeRoundTrip=0\r\n"
            "P4_4_DeltaHours=6.0\r\n"
            "AllFeatureSubsystems=0\r\n";
        swprintf_s(g_iniPathW, _countof(g_iniPathW), L"%s\\ini11.ini", tmp);
        WriteIni(g_iniPathW, ini11);
        ok = Config_Load();
        Check(ok && g_cfg.p4Enable && g_cfg.p4ReadRequested && !g_cfg.p4WriteRequested &&
              g_cfg.p4WriteDelta == 1 && !g_cfg.p4FactionRequested && !g_cfg.p4TimeRequested &&
              g_cfg.p4DeltaHours == 6.0f,
              "Config_Load ini11: frozen P4 card keys parsed (P4_1_ReadNotoriety enables read poll)");

        // Frozen P6 card key contract.
        const char* ini12 =
            "[Probe]\r\nCard=P6\r\n"
            "P6_SidecarPath=D:\\Test\\p6 state\\sidecar.json\r\n"
            "P6_TriggerKey=0x53\r\n"
            "P6_1_StateWrite=1\r\n"
            "P6_2_FallbackCase=none\r\n"
            "P6_3_SaveSlotHint=0\r\n"
            "P6_4_HashOnly=0\r\n"
            "[Core]\r\nLogDir=D:\\Default Project\\projects\\ac4-living-caribbean\\work\\phase2\\core\\selftest_tmp\\logs12\r\n"
            "AllFeatureSubsystems=0\r\n";
        swprintf_s(g_iniPathW, _countof(g_iniPathW), L"%s\\ini12.ini", tmp);
        WriteIni(g_iniPathW, ini12);
        ok = Config_Load();
        Check(ok && g_cfg.p6Enable && g_cfg.p6SidecarPathAlias && g_cfg.p6TriggerIsCardKey &&
              g_cfg.p6SaveKeyVk == 0x53 && g_cfg.hasStatePath &&
              wcscmp(g_cfg.statePathW, L"D:\\Test\\p6 state\\sidecar.json") == 0 &&
              strcmp(g_cfg.p6FallbackCase, "none") == 0 && !g_cfg.p6SaveSlotHint && !g_cfg.p6HashOnly,
              "Config_Load ini12: frozen P6 card keys parsed (SidecarPath, hex TriggerKey 0x53, StateWrite)");

        // P5_Enable alias + P5_2 cycle keys + unsupported adapter fail-config.
        const char* ini13 =
            "[Core]\r\nLogDir=D:\\Default Project\\projects\\ac4-living-caribbean\\work\\phase2\\core\\selftest_tmp\\logs13\r\n"
            "[Probe]\r\nCard=P5\r\nP5_Enable=1\r\nP5_2_Cycles=20\r\nP5_2_NoticeDurationMs=1500\r\n"
            "P5_2_NoticeFadeMs=300\r\nAllFeatureSubsystems=0\r\n";
        swprintf_s(g_iniPathW, _countof(g_iniPathW), L"%s\\ini13.ini", tmp);
        WriteIni(g_iniPathW, ini13);
        ok = Config_Load();
        Check(ok && g_cfg.p5Enable && g_cfg.p5AdapterSupported &&
              strcmp(g_cfg.p5Adapter, "imgui_present") == 0 && g_cfg.p5Cycles == 20 &&
              g_cfg.p5CyclesDurationMs == 1500 && g_cfg.p5CyclesFadeMs == 300,
              "Config_Load ini13: P5_Enable alias defaults adapter imgui_present, P5_2_Cycles=20");

        const char* ini14 =
            "[Core]\r\nLogDir=D:\\Default Project\\projects\\ac4-living-caribbean\\work\\phase2\\core\\selftest_tmp\\logs14\r\n"
            "[Probe]\r\nCard=P5\r\nP5_Adapter=hosted_panel\r\nAllFeatureSubsystems=0\r\n";
        swprintf_s(g_iniPathW, _countof(g_iniPathW), L"%s\\ini14.ini", tmp);
        WriteIni(g_iniPathW, ini14);
        ok = Config_Load();
        Check(ok && g_cfg.p5Enable && !g_cfg.p5AdapterSupported &&
              strcmp(g_cfg.p5Adapter, "hosted_panel") == 0,
              "Config_Load ini14: unsupported P5_Adapter recorded as enabled+unsupported (fail config)");

        swprintf_s(g_iniPathW, _countof(g_iniPathW), L"%s\\does-not-exist.ini", tmp);
        Check(!Config_Load(), "Config_Load missing ini -> false");
    }

    // 8. Log open + emit + readback (journal line must be valid JSON object; plain first lines).
    wchar_t dir[MAX_PATH * 2];
    GetCurrentDirectoryW(_countof(dir), dir);
    wchar_t tmp[MAX_PATH * 2], logs[MAX_PATH * 2];
    swprintf_s(tmp, _countof(tmp), L"%s\\selftest_tmp", dir);
    swprintf_s(logs, _countof(logs), L"%s\\logs_emit", tmp);
    CreateDirRecursiveW(logs);
    {
        wchar_t oldJournal[MAX_PATH * 2];
        swprintf_s(oldJournal, _countof(oldJournal), L"%s\\oracle-journal.jsonl", logs);
        DeleteFileW(oldJournal);
    }
    char logsA[MAX_PATH * 4];
    Utf8FromWide(logs, logsA, sizeof(logsA));
    bool opened = Log_OpenW(logs);
    Check(opened, "Log_OpenW creates journal + plain log");
    Log_Plain("[Build] asi=%s commit=%s tree=%s", g_asiSha, g_commit, g_tree);
    Log_Plain("[Gate] expected=%s actual=%s verdict=%s hooks_installed=%d",
              ACLC_KNOWN_EXE_SHA256, ACLC_KNOWN_EXE_SHA256, "MATCH", 0);
    Journal_Emit("P1", "module_loaded", "info", "\"image_base\":\"0x00400000\"", nullptr);
    Journal_Emit("P1", "exe_gate", "pass",
                 "\"sha_expected\":\"bc11ad7924e1eca7363ee86aa3332c05386d0a05896c0b7370131daee9ab5150\","
                 "\"sha_actual\":\"bc11ad7924e1eca7363ee86aa3332c05386d0a05896c0b7370131daee9ab5150\","
                 "\"verdict\":\"MATCH\",\"hooks_installed\":0", nullptr);

    // 9. P6 sidecar persistence: missing -> save -> backup -> restart round-trip -> corrupt/truncated/schema.
    wchar_t stDir[MAX_PATH * 2], stPath[MAX_PATH * 2];
    swprintf_s(stDir, _countof(stDir), L"%s\\state_test", tmp);
    CreateDirRecursiveW(stDir);
    swprintf_s(stPath, _countof(stPath), L"%s\\living-caribbean-state.json", stDir);
    wchar_t bakPath[MAX_PATH * 2];
    swprintf_s(bakPath, _countof(bakPath), L"%s.bak", stPath);
    DeleteFileW(stPath);
    DeleteFileW(bakPath);
    swprintf_s(g_cfg.statePathW, _countof(g_cfg.statePathW), L"%s", stPath);
    strcpy_s(g_cfg.p6Note, sizeof(g_cfg.p6Note), "unit");
    strcpy_s(g_asiSha, sizeof(g_asiSha), "unit-asi-sha");
    wchar_t journalPath[MAX_PATH * 2];
    swprintf_s(journalPath, _countof(journalPath), L"%s\\oracle-journal.jsonl", logs);

    bool loaded = State_LoadAndLog();
    StateInfo si;
    State_GetInfo(&si);
    Check(loaded && si.loaded && !si.corruptFallback && si.runCount == 1 && si.p6Counter == 1,
          "State missing -> fresh loaded, run_count=1, counter=1");
    Check(GetFileAttributesW(stPath) == INVALID_FILE_ATTRIBUTES, "State missing load does not create file");
    Check(FileContains(journalPath, "\"event\":\"state_load\""), "journal has state_load event");

    char firstContents[2048] = { 0 };
    bool saved1 = State_Save("unit1");
    Check(saved1, "State_Save unit1 returns true");
    Check(ReadAll(stPath, firstContents, sizeof(firstContents)), "state file exists after save");
    Check(strstr(firstContents, "\"schema\":1") != nullptr &&
          strstr(firstContents, "\"build_sha256\":\"unit-asi-sha\"") != nullptr &&
          strstr(firstContents, "\"run_count\":1") != nullptr &&
          strstr(firstContents, "\"probe\":{\"p6_counter\":1,\"p6_note\":\"unit\"}") != nullptr &&
          strstr(firstContents, "\"manhunt\":{}") != nullptr &&
          strstr(firstContents, "\"nemesis\":{\"roster\":[]}") != nullptr &&
          strstr(firstContents, "\"contracts\":{}") != nullptr &&
          strstr(firstContents, "\"empire\":{}") != nullptr,
          "state v1 JSON contains all schema keys/counters/note");
    Check(!DirHasSuffixFile(stDir, L".tmp"), "no temp file left after atomic save");
    Check(FileContains(journalPath, "\"event\":\"state_save\"") &&
          FileContains(journalPath, "\"atomic\":1"), "journal has state_save atomic:1");

    bool saved2 = State_Save("unit2");
    char bakContents[2048] = { 0 };
    Check(saved2 && ReadAll(bakPath, bakContents, sizeof(bakContents)) &&
          strcmp(bakContents, firstContents) == 0,
          "second save keeps one .bak copy of previous valid state");

    // Simulate restart: reload valid sidecar -> counters increment from loaded values.
    bool loaded2 = State_LoadAndLog();
    State_GetInfo(&si);
    Check(loaded2 && si.loaded && !si.corruptFallback && si.runCount == 2 && si.p6Counter == 2,
          "State reload valid -> run_count/counter incremented (2/2)");
    bool saved3 = State_Save("unit3");
    char reloadContents[2048] = { 0 };
    Check(saved3 && ReadAll(stPath, reloadContents, sizeof(reloadContents)) &&
          strstr(reloadContents, "\"run_count\":2") != nullptr &&
          strstr(reloadContents, "\"p6_counter\":2") != nullptr,
          "state after reload+save has run_count=2, p6_counter=2");

    // Truncated fallback: preserved at load, quarantined on successful save.
    wchar_t trDir[MAX_PATH * 2], trPath[MAX_PATH * 2];
    swprintf_s(trDir, _countof(trDir), L"%s\\state_trunc", tmp);
    CreateDirRecursiveW(trDir);
    swprintf_s(trPath, _countof(trPath), L"%s\\living-caribbean-state.json", trDir);
    const char* truncBody = "{\"schema\":1,\"build_sha256\":\"x\",\"run_count\":3,\"probe\":{\"p6_coun";
    WriteBytes(trPath, truncBody);
    swprintf_s(g_cfg.statePathW, _countof(g_cfg.statePathW), L"%s", trPath);
    bool trLoaded = State_LoadAndLog();
    State_GetInfo(&si);
    char trAfterLoad[256] = { 0 };
    ReadAll(trPath, trAfterLoad, sizeof(trAfterLoad));
    Check(!trLoaded && si.corruptFallback && si.runCount == 1 && si.p6Counter == 1,
          "State truncated -> corrupt fallback fresh (run_count=1)");
    Check(strcmp(trAfterLoad, truncBody) == 0, "State truncated file preserved (not overwritten) on load");
    Check(FileContains(journalPath, "\"event\":\"state_corrupt_fallback\"") &&
          FileContains(journalPath, "\"error\":\"truncated\""), "journal has state_corrupt_fallback error=truncated");
    bool trSaved = State_Save("after_trunc");
    Check(trSaved && DirHasSuffixFile(trDir, L".corrupt-"), "save after truncated load quarantines corrupt copy");
    char trAfterSave[2048] = { 0 };
    ReadAll(trPath, trAfterSave, sizeof(trAfterSave));
    Check(strstr(trAfterSave, "\"schema\":1") != nullptr && strstr(trAfterSave, "\"run_count\":1") != nullptr,
          "fresh valid state written after truncated fallback");

    // Corrupt (invalid JSON) fallback.
    wchar_t coDir[MAX_PATH * 2], coPath[MAX_PATH * 2];
    swprintf_s(coDir, _countof(coDir), L"%s\\state_corrupt", tmp);
    CreateDirRecursiveW(coDir);
    swprintf_s(coPath, _countof(coPath), L"%s\\living-caribbean-state.json", coDir);
    WriteBytes(coPath, "{\"schema\":1,\"bad\": }");
    swprintf_s(g_cfg.statePathW, _countof(g_cfg.statePathW), L"%s", coPath);
    bool coLoaded = State_LoadAndLog();
    State_GetInfo(&si);
    char coAfter[256] = { 0 };
    ReadAll(coPath, coAfter, sizeof(coAfter));
    Check(!coLoaded && si.corruptFallback && strcmp(coAfter, "{\"schema\":1,\"bad\": }") == 0,
          "State corrupt JSON -> fallback fresh, bad file preserved until save");

    // Wrong schema fallback.
    wchar_t scDir[MAX_PATH * 2], scPath[MAX_PATH * 2];
    swprintf_s(scDir, _countof(scDir), L"%s\\state_schema", tmp);
    CreateDirRecursiveW(scDir);
    swprintf_s(scPath, _countof(scPath), L"%s\\living-caribbean-state.json", scDir);
    WriteBytes(scPath, "{\"schema\":99,\"run_count\":5,\"probe\":{\"p6_counter\":7}}");
    swprintf_s(g_cfg.statePathW, _countof(g_cfg.statePathW), L"%s", scPath);
    bool scLoaded = State_LoadAndLog();
    State_GetInfo(&si);
    Check(!scLoaded && si.corruptFallback && si.runCount == 1,
          "State wrong schema -> fallback fresh (schema_unsupported)");
    Check(FileContains(journalPath, "\"error\":\"schema_unsupported\""),
          "journal has schema_unsupported fallback error");

    // CORE-V2B: frozen P6 card alias events.
    Check(FileContains(journalPath, "\"event\":\"sidecar_write\"") &&
          FileContains(journalPath, "\"schema_version\":1") &&
          FileContains(journalPath, "\"temp_path\":"),
          "journal has sidecar_write alias with schema_version/temp_path");
    Check(FileContains(journalPath, "\"event\":\"sidecar_load\"") &&
          FileContains(journalPath, "\"outcome\":\"missing\"") &&
          FileContains(journalPath, "\"fallback\":\"clean\"") &&
          FileContains(journalPath, "\"warning\":1") &&
          FileContains(journalPath, "\"state\":\"default\""),
          "journal has sidecar_load alias (missing -> fallback clean warning)");
    Check(FileContains(journalPath, "\"outcome\":\"truncated\""),
          "journal has sidecar_load alias outcome=truncated");
    Check(FileContains(journalPath, "\"event\":\"sidecar_restore\"") &&
          FileContains(journalPath, "\"exact_roundtrip\":0"),
          "journal has sidecar_restore alias with honest exact_roundtrip:0");
    Check(FileContains(journalPath, "\"event\":\"sidecar_path_check\"") &&
          FileContains(journalPath, "\"inside_game_dir\":"),
          "journal has sidecar_path_check alias (P6-4 path audit)");
    Check(FileContains(journalPath, "\"after_state_valid\":1"),
          "journal state_save has after_state_valid:1 for fallback recovery");
    Log_Close();
    printf("     log dir: %s\n", logsA);

    printf("\nSELFTEST RESULT: pass=%d fail=%d\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}
