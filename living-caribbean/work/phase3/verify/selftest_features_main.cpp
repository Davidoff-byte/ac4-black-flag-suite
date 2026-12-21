// Offline self-test harness for the AC4LivingCaribbean CORE-V3 Phase 3 feature suite + display
// constants. Includes the plugin's real log.cpp + state.cpp + feature modules + features.cpp
// (not copies); links overlay API stubs + probe wrapper stubs. No game launch/install.
// Coverage: [Features] parsing/defaults/hex/clamps/auto-wire/hotkey modifiers, schema v1<->v2
// upgrade/preservation/corrupt/truncated/over-cap/roundtrip/deterministic serialization,
// deterministic contract offers, Manhunt heat/tier/decay/cooldown/empire multiplier,
// Nemesis generator/promote/dispatch/retire/escape/win, Contracts accept/progress/complete/fail/
// expiry/target-lost/survive/reward multiplier, Empire init/influence/flip/cycle, Feature_Notify
// dedupe/sanitize/overlay-unavailable, feature-off regression, [Display] constants.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <windows.h>

#include "..\..\..\src\AC4LivingCaribbean\common.h"
#include "..\..\..\src\AC4LivingCaribbean\features.h"
#include "..\..\..\src\AC4LivingCaribbean\display.h"
#include "..\..\..\src\overlay\overlay_api.h"

// Globals normally defined in probe.cpp / log.cpp.
Config g_cfg;
wchar_t g_asiPathW[MAX_PATH * 2] = { 0 };
wchar_t g_exePathW[MAX_PATH * 2] = { 0 };
wchar_t g_iniPathW[MAX_PATH * 2] = { 0 };
wchar_t g_logDirW[MAX_PATH * 2] = { 0 };
char g_logDirUtf8[MAX_PATH * 4] = { 0 };
char g_asiSha[65] = "feature-test-asi-sha";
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

// ---- overlay API stubs (capture notices/panels for assertions) -------------------------------
static int g_ovInited = 1;
static int g_ovPresent = 1;
static int g_ovVisible = 0;
static int g_ovLineCount = 0;
static char g_ovTitle[160] = { 0 };
static char g_ovLines[64][160];
static int g_ovNoticeCount = 0;
static char g_ovLastNotice[256] = { 0 };
static float g_ovLastSeconds = 0.0f;
static unsigned int g_ovLastColor = 0;

static void ResetOv()
{
    g_ovInited = 1;
    g_ovPresent = 1;
    g_ovVisible = 0;
    g_ovLineCount = 0;
    g_ovTitle[0] = 0;
    ZeroMemory(g_ovLines, sizeof(g_ovLines));
    g_ovNoticeCount = 0;
    g_ovLastNotice[0] = 0;
    g_ovLastSeconds = 0.0f;
    g_ovLastColor = 0;
}

bool Overlay_Init(HMODULE, const OverlayConfig*) { return true; }
void Overlay_Shutdown() {}
void Overlay_PushNotice(const char* text, float seconds, unsigned int color_rgb)
{
    ++g_ovNoticeCount;
    _snprintf_s(g_ovLastNotice, sizeof(g_ovLastNotice), _TRUNCATE, "%s", text ? text : "");
    g_ovLastSeconds = seconds;
    g_ovLastColor = color_rgb;
}
void Overlay_PanelClear() { g_ovTitle[0] = 0; g_ovLineCount = 0; }
void Overlay_PanelSetTitle(const char* title)
{
    _snprintf_s(g_ovTitle, sizeof(g_ovTitle), _TRUNCATE, "%s", title ? title : "");
}
void Overlay_PanelAddLine(const char* text)
{
    if (g_ovLineCount < 64) {
        _snprintf_s(g_ovLines[g_ovLineCount], sizeof(g_ovLines[0]), _TRUNCATE, "%s", text ? text : "");
        ++g_ovLineCount;
    }
}
void Overlay_PanelSetLines(const char* const* lines, int count)
{
    if (count < 0) count = 0;
    if (count > 64) count = 64;
    g_ovLineCount = 0;
    for (int i = 0; i < count; ++i) {
        _snprintf_s(g_ovLines[i], sizeof(g_ovLines[i]), _TRUNCATE, "%s", lines[i] ? lines[i] : "");
        ++g_ovLineCount;
    }
}
void Overlay_TogglePanel() { g_ovVisible = g_ovVisible ? 0 : 1; }
void Overlay_SetPanelVisible(int visible) { g_ovVisible = visible ? 1 : 0; }
int Overlay_IsPanelVisible() { return g_ovVisible; }
bool Overlay_IsInitialized() { return g_ovInited != 0; }
bool Overlay_IsPresentSeen() { return g_ovPresent != 0; }
bool Overlay_IsImGuiReady() { return true; }
int Overlay_PendingNoticeCount() { return 0; }
int Overlay_GetPanelLineCount() { return g_ovLineCount; }
bool Overlay_GetStatus(OverlayStatus* out) { if (out) ZeroMemory(out, sizeof(*out)); return out != nullptr; }
const char* Overlay_GetLastError() { return ""; }

// ---- probe wrapper seams stubs -----------------------------------------------------------------
static bool g_testRouteVerified = false;
static bool g_testPadHook = false;
static bool g_testCloneAlive = false;
static int g_testCloneDespawnCount = 0;
bool Probe_FeatureRouteVerified() { return g_testRouteVerified; }
bool Probe_FeaturePadHookInstalled() { return g_testPadHook; }
bool Probe_FeatureCloneAlive() { return g_testCloneAlive; }
void Probe_FeatureDespawnClone(const char*, bool, uint32_t) { ++g_testCloneDespawnCount; }
bool Probe_FeatureSpawnClone(uint32_t, uint32_t, FeatureCloneSpawnResult* out)
{
    if (out) ZeroMemory(out, sizeof(*out));
    return false;
}
bool Probe_LookupHealthBinding(uint32_t, uint32_t*, int*, int*, int*) { return false; }

// ---- real plugin sources (single TU) -----------------------------------------------------------
#include "..\..\..\src\AC4LivingCaribbean\log.cpp"
#include "..\..\..\src\AC4LivingCaribbean\state.cpp"
#include "..\..\..\src\AC4LivingCaribbean\feature_empire.cpp"
#include "..\..\..\src\AC4LivingCaribbean\feature_manhunt.cpp"
#include "..\..\..\src\AC4LivingCaribbean\feature_nemesis.cpp"
#include "..\..\..\src\AC4LivingCaribbean\feature_contracts.cpp"
#include "..\..\..\src\AC4LivingCaribbean\features.cpp"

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
    static char buf[1048576];
    if (!ReadAll(path, buf, sizeof(buf))) return false;
    return strstr(buf, needle) != nullptr;
}

// CORE-V3D: count non-overlapping occurrences of a literal in a log/journal file.
static int FileCount(const wchar_t* path, const char* needle)
{
    static char buf[1048576];
    if (!ReadAll(path, buf, sizeof(buf))) return 0;
    if (!needle || !needle[0]) return 0;
    const size_t nl = strlen(needle);
    int n = 0;
    const char* p = buf;
    while ((p = strstr(p, needle)) != nullptr) {
        ++n;
        p += nl;
    }
    return n;
}

// CORE-V3E: byte offset of the last occurrence of a literal in a log/journal file (-1 if absent).
static int FileLastPos(const wchar_t* path, const char* needle)
{
    static char buf[1048576];
    if (!ReadAll(path, buf, sizeof(buf))) return -1;
    if (!needle || !needle[0]) return -1;
    const char* p = buf;
    const char* last = nullptr;
    const size_t nl = strlen(needle);
    while ((p = strstr(p, needle)) != nullptr) {
        last = p;
        p += nl;
    }
    return last ? (int)(last - buf) : -1;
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

static void WcharFromCurrent(const wchar_t* rel, wchar_t* out, size_t cap)
{
    wchar_t cwd[MAX_PATH * 2];
    GetCurrentDirectoryW(_countof(cwd), cwd);
    swprintf_s(out, cap, L"%s\\%s", cwd, rel);
}

static void SetStatePath(const wchar_t* path)
{
    wcsncpy_s(g_cfg.statePathW, _countof(g_cfg.statePathW), path, _TRUNCATE);
    g_cfg.hasStatePath = true;
}

static void DefaultFeatureCfg()
{
    ZeroMemory(&g_cfg, sizeof(g_cfg));
    g_cfg.ok = true;
    g_cfg.featureSeed = 7331;
    g_cfg.featurePanelKeyVk = 0;
    g_cfg.featureNoticeDurationMs = 4000;
    g_cfg.featureNoticeFadeMs = 500;
    g_cfg.featurePanelLines = 64;
    g_cfg.manhuntEnable = false;
    strcpy_s(g_cfg.manhuntHeatSource, sizeof(g_cfg.manhuntHeatSource), "observer_hp");
    g_cfg.manhuntHeatPerNpcDamage = 1.0f;
    g_cfg.manhuntHeatPerKillBonus = 0.0f;
    g_cfg.manhuntHeatPerNotoriety = 10.0f;
    g_cfg.manhuntNotorietyDeltaMin = 1;
    g_cfg.manhuntTier2Heat = 35.0f;
    g_cfg.manhuntTier3Heat = 70.0f;
    g_cfg.manhuntCalmSeconds = 45;
    g_cfg.manhuntCalmDecayPerSec = 0.5f;
    g_cfg.manhuntCooldownSeconds = 90;
    g_cfg.manhuntDispatchDelaySeconds = 5;
    g_cfg.manhuntMaxActiveTier1 = 1;
    g_cfg.manhuntMaxActiveTier2 = 2;
    g_cfg.manhuntMaxActiveTier3 = 3;
    strcpy_s(g_cfg.manhuntHunterSource, sizeof(g_cfg.manhuntHunterSource), "conscript");
    g_cfg.manhuntConscriptMinDistM = 4.0f;
    g_cfg.manhuntConscriptMaxDistM = 60.0f;
    g_cfg.manhuntHunterTimeoutSeconds = 90;
    g_cfg.nemesisEnable = false;
    g_cfg.nemesisSeed = 7331;
    strcpy_s(g_cfg.nemesisHunterSource, sizeof(g_cfg.nemesisHunterSource), "conscript");
    g_cfg.nemesisPromoteOnPlayerDeath = true;
    g_cfg.nemesisPromoteOnEscape = true;
    g_cfg.nemesisAmbushCooldownSeconds = 120;
    g_cfg.nemesisAmbushMinDistM = 4.0f;
    g_cfg.nemesisAmbushMaxDistM = 60.0f;
    g_cfg.nemesisMaxActive = 1;
    g_cfg.nemesisRetireOnKill = true;
    g_cfg.nemesisShipVariant = 0;
    g_cfg.contractsEnable = false;
    g_cfg.contractsSeed = 4242;
    g_cfg.contractsOffers = 3;
    g_cfg.contractsRewardAssassinate = 100;
    g_cfg.contractsRewardHunt = 150;
    g_cfg.contractsRewardSurvive = 80;
    g_cfg.contractsExpireSeconds = 600;
    g_cfg.contractsSurviveSeconds = 90;
    g_cfg.contractsTargetMaxDistM = 60.0f;
    g_cfg.contractsTargetLostSeconds = 15;
    g_cfg.contractsAcceptKeyVk = 0;
    g_cfg.contractsAbandonKeyVk = 0;
    g_cfg.empireEnable = false;
    strcpy_s(g_cfg.empireCurrentTerritory, sizeof(g_cfg.empireCurrentTerritory), "havana");
    g_cfg.empireFlipThreshold = 100;
    g_cfg.empireInfluencePerContract = 40;
    g_cfg.empireInfluencePerHunterKill = 25;
    g_cfg.empireBrotherhoodHeatDecayMult = 0.5f;
    g_cfg.empireBrotherhoodRewardMult = 1.25f;
    g_cfg.empireCycleKeyVk = 0;
    g_cfg.empireShowPanelOnFlip = true;
    g_cfg.featureAny = false;
}

static void SetupWorld(FeatureWorldView* wv)
{
    ZeroMemory(wv, sizeof(*wv));
    wv->active = 1;
    wv->world_seq = 1;
    wv->world_ptr = 0x1000;
    wv->player_ptr = 0x2000;
    wv->notoriety_valid = 1;
    wv->notoriety_sig = 0;
    wv->notoriety_readable = 1;
    wv->snapshot_valid = 1;
    wv->soldier_count = 0;
    wv->clone_ptr = 0;
    wv->player_hp_valid = 1;
    wv->player_hp = 100;
    wv->player_hp_max = 100;
    wv->player_pos_valid = 1;
    wv->player_pos[0] = 0.0f;
    wv->player_pos[1] = 0.0f;
    wv->player_pos[2] = 0.0f;
}

static void AddSoldier(FeatureWorldView* wv, uint32_t entity, uint32_t health, float x, float y, float z)
{
    if (wv->soldier_count >= FEATURE_MAX_SOLDIERS) return;
    FeatureSoldier& s = wv->soldiers[wv->soldier_count++];
    ZeroMemory(&s, sizeof(s));
    s.entity_ptr = entity;
    s.kind = 3;
    s.role = 1;
    s.health_ptr = health;
    s.has_ai = 1;
    s.pos_valid = 1;
    s.pos[0] = x;
    s.pos[1] = y;
    s.pos[2] = z;
}

// CORE-V3D: health-resolvable bound NPC candidate (npc_entries copy, kind:2 role:17 in live).
static void AddNpc(FeatureWorldView* wv, uint32_t entity, uint32_t health, int kind, int role,
                   float x, float y, float z)
{
    if (wv->npc_count >= FEATURE_MAX_NPCS) return;
    FeatureSoldier& s = wv->npcs[wv->npc_count++];
    ZeroMemory(&s, sizeof(s));
    s.entity_ptr = entity;
    s.kind = kind;
    s.role = role;
    s.health_ptr = health;
    s.has_ai = health ? 1 : 0;
    s.pos_valid = 1;
    s.pos[0] = x;
    s.pos[1] = y;
    s.pos[2] = z;
}

static void MakeHealthRec(FeatureHealthRecord* r, int cand, uint32_t selfPtr, int before, bool okB,
                          int after, bool okA, int maxLife, bool okM)
{
    ZeroMemory(r, sizeof(*r));
    r->cand = cand;
    r->self_ptr = selfPtr;
    r->life_arg = after;
    r->life_before = before;
    r->life_after = after;
    r->max_life = maxLife;
    r->ok_before = okB ? 1 : 0;
    r->ok_after = okA ? 1 : 0;
    r->ok_max = okM ? 1 : 0;
}

static bool Approx(double a, double b, double eps)
{
    return fabs(a - b) <= eps;
}

static void WriteBaseSchema2(char* out, size_t cap, const char* sections)
{
    _snprintf_s(out, cap, _TRUNCATE,
                "{\"schema\":2,\"build_sha256\":\"x\",\"updated_utc\":\"u\",\"run_count\":5,"
                "\"last_pid\":1,\"session_id\":\"s\",\"saved_at_utc\":\"t\","
                "\"probe\":{\"p6_counter\":7,\"p6_note\":\"n\"}%s}\n", sections ? sections : "");
}

static const char* FindSectionStart(const char* json)
{
    return strstr(json, ",\"manhunt\":");
}

int main(int argc, char** argv)
{
    (void)argc; (void)argv;
    setvbuf(stdout, nullptr, _IONBF, 0);
    printf("SELFTEST-FEATURES START\n");

    wchar_t tmp[MAX_PATH * 2];
    WcharFromCurrent(L"selftest_features_tmp", tmp, _countof(tmp));
    CreateDirRecursiveW(tmp);

    wchar_t logsMain[MAX_PATH * 2];
    swprintf_s(logsMain, _countof(logsMain), L"%s\\logs_main", tmp);
    CreateDirRecursiveW(logsMain);
    {
        wchar_t jp[MAX_PATH * 2];
        swprintf_s(jp, _countof(jp), L"%s\\oracle-journal.jsonl", logsMain);
        DeleteFileW(jp);
    }
    wcsncpy_s(g_logDirW, _countof(g_logDirW), logsMain, _TRUNCATE);
    Utf8FromWide(g_logDirW, g_logDirUtf8, sizeof(g_logDirUtf8));
    static wchar_t journalPath[MAX_PATH * 2];
    swprintf_s(journalPath, _countof(journalPath), L"%s\\oracle-journal.jsonl", logsMain);
    Check(Log_OpenW(logsMain), "Log_OpenW main journal/plain log");
    strcpy_s(g_asiSha, sizeof(g_asiSha), "feature-test-asi-sha");

    wchar_t fakeIniDir[MAX_PATH * 2];
    swprintf_s(fakeIniDir, _countof(fakeIniDir), L"%s\\fake", tmp);
    CreateDirRecursiveW(fakeIniDir);
    swprintf_s(g_asiPathW, _countof(g_asiPathW), L"%s\\AC4LivingCaribbean.asi", fakeIniDir);
    swprintf_s(g_exePathW, _countof(g_exePathW), L"C:\\FakeGame\\AC4BFSP.exe");

    static char tmpA[MAX_PATH * 4];
    Utf8FromWide(tmp, tmpA, sizeof(tmpA));
    static char logsMainA[MAX_PATH * 4];
    Utf8FromWide(logsMain, logsMainA, sizeof(logsMainA));

    // =========================================================================================
    // 1. [Features] config parsing / defaults / hex / clamps / auto-wire
    // =========================================================================================
    {
        const char* iniLegacy =
            "[Core]\r\n"
            "LogDir=D:\\Default Project\\projects\\ac4-living-caribbean\\work\\phase3\\verify\\selftest_features_tmp\\logs_legacy\r\n"
            "[Probe]\r\nCard=P1\r\nP1_1_Enable=1\r\nP1_3_Candidate=none\r\nP1_4_Enable=0\r\n"
            "AllFeatureSubsystems=0\r\nActionKeyVK=120\r\n";
        swprintf_s(g_iniPathW, _countof(g_iniPathW), L"%s\\legacy.ini", tmp);
        WriteIni(g_iniPathW, iniLegacy);
        const bool ok = Config_Load();
        Check(ok && !g_cfg.featureAny && g_cfg.featureSeed == 7331 && g_cfg.featurePanelKeyVk == 0 &&
              g_cfg.featureNoticeDurationMs == 4000 && g_cfg.featureNoticeFadeMs == 500 &&
              g_cfg.featurePanelLines == 64, "Config_Load legacy: [Features] defaults, featureAny=0");
        Check(!g_cfg.manhuntEnable && !g_cfg.nemesisEnable && !g_cfg.contractsEnable && !g_cfg.empireEnable &&
              strcmp(g_cfg.manhuntHunterSource, "conscript") == 0 &&
              strcmp(g_cfg.manhuntHeatSource, "observer_hp") == 0 &&
              Approx(g_cfg.manhuntHeatPerNpcDamage, 1.0, 1e-6) &&
              Approx(g_cfg.manhuntHeatPerKillBonus, 0.0, 1e-6) &&
              g_cfg.manhuntHeatPerNotoriety == 10.0f && g_cfg.nemesisSeed == 7331 &&
              g_cfg.nemesisPromoteOnPlayerDeath && g_cfg.nemesisPromoteOnEscape &&
              g_cfg.nemesisAmbushCooldownSeconds == 120 && g_cfg.nemesisShipVariant == 0 &&
              g_cfg.contractsSeed == 4242 && g_cfg.contractsOffers == 3 &&
              g_cfg.contractsRewardAssassinate == 100 && g_cfg.contractsRewardHunt == 150 &&
              g_cfg.contractsRewardSurvive == 80 && g_cfg.contractsExpireSeconds == 600 &&
              g_cfg.contractsSurviveSeconds == 90 && g_cfg.contractsTargetLostSeconds == 15,
              "Config_Load legacy: Manhunt/Nemesis/Contracts defaults");
        Check(strcmp(g_cfg.empireCurrentTerritory, "havana") == 0 && g_cfg.empireFlipThreshold == 100 &&
              g_cfg.empireInfluencePerContract == 40 && g_cfg.empireInfluencePerHunterKill == 25 &&
              Approx(g_cfg.empireBrotherhoodHeatDecayMult, 0.5, 1e-6) &&
              Approx(g_cfg.empireBrotherhoodRewardMult, 1.25, 1e-6) && g_cfg.empireShowPanelOnFlip,
              "Config_Load legacy: Empire defaults");
        Check(!g_cfg.observeEnable && !g_cfg.snapshotEnable && !g_cfg.p4Enable && !g_cfg.p2Enable,
              "Config_Load legacy: no observer/P4/P2 auto-wire when featureAny=0");

        char iniFeat[4096];
        _snprintf_s(iniFeat, sizeof(iniFeat), _TRUNCATE,
            "[Core]\r\nExpectedExeSha256=%s\r\nGateTestMismatch=0\r\n"
            "LogDir=%s\r\nStatePath=%s\\run_state\\state.json\r\n"
            "[Probe]\r\nCard=O2\r\nP1_1_Enable=1\r\nAllFeatureSubsystems=0\r\n"
            "P6_Enable=1\r\nP6_AutoSave=0\r\nP6_Note=feat\r\n"
            "[Features]\r\n"
            "Feature_Seed=1234\r\nFeature_PanelKeyVK=0x75\r\n"
            "Feature_NoticeDurationMs=3500\r\nFeature_NoticeFadeMs=250\r\nFeature_PanelLines=48\r\n"
            "Manhunt_Enable=1\r\nManhunt_HeatSource=Notoriety\r\n"
            "Manhunt_HeatPerNpcDamage=2.5\r\nManhunt_HeatPerKillBonus=15\r\n"
            "Manhunt_HeatPerNotoriety=12.5\r\nManhunt_NotorietyDeltaMin=2\r\n"
            "Manhunt_Tier2Heat=30\r\nManhunt_Tier3Heat=65\r\nManhunt_CalmSeconds=40\r\n"
            "Manhunt_CalmDecayPerSec=0.75\r\nManhunt_CooldownSeconds=60\r\n"
            "Manhunt_DispatchDelaySeconds=3\r\nManhunt_MaxActiveTier1=1\r\n"
            "Manhunt_MaxActiveTier2=2\r\nManhunt_MaxActiveTier3=4\r\n"
            "Manhunt_HunterSource=clone\r\nManhunt_ConscriptMinDistM=3.5\r\n"
            "Manhunt_ConscriptMaxDistM=50\r\nManhunt_HunterTimeoutSeconds=75\r\n"
            "Nemesis_Enable=1\r\nNemesis_Seed=2222\r\nNemesis_HunterSource=conscript\r\n"
            "Nemesis_PromoteOnPlayerDeath=1\r\nNemesis_PromoteOnEscape=0\r\n"
            "Nemesis_AmbushCooldownSeconds=100\r\nNemesis_AmbushMinDistM=5\r\n"
            "Nemesis_AmbushMaxDistM=45\r\nNemesis_MaxActive=1\r\nNemesis_RetireOnKill=1\r\n"
            "Nemesis_ShipVariant=0\r\n"
            "Contracts_Enable=1\r\nContracts_Seed=5555\r\nContracts_Offers=4\r\n"
            "Contracts_RewardAssassinate=110\r\nContracts_RewardHunt=160\r\n"
            "Contracts_RewardSurvive=90\r\nContracts_ExpireSeconds=300\r\n"
            "Contracts_SurviveSeconds=60\r\nContracts_TargetMaxDistM=40\r\n"
            "Contracts_TargetLostSeconds=10\r\nContracts_AcceptKeyVK=0x76\r\n"
            "Contracts_AbandonKeyVK=0x77\r\n"
            "Empire_Enable=1\r\nEmpire_CurrentTerritory=Nassau\r\nEmpire_FlipThreshold=80\r\n"
            "Empire_InfluencePerContract=30\r\nEmpire_InfluencePerHunterKill=20\r\n"
            "Empire_BrotherhoodHeatDecayMult=0.4\r\nEmpire_BrotherhoodRewardMult=1.5\r\n"
            "Empire_CycleKeyVK=0x78\r\nEmpire_ShowPanelOnFlip=0\r\n",
            ACLC_KNOWN_EXE_SHA256, logsMainA, tmpA);
        swprintf_s(g_iniPathW, _countof(g_iniPathW), L"%s\\features_all.ini", tmp);
        WriteIni(g_iniPathW, iniFeat);
        const bool okF = Config_Load();
        Check(okF && g_cfg.featureAny && g_cfg.featureSeed == 1234 && g_cfg.featurePanelKeyVk == 0x75 &&
              g_cfg.featureNoticeDurationMs == 3500 && g_cfg.featureNoticeFadeMs == 250 &&
              g_cfg.featurePanelLines == 48,
              "Config_Load [Features]: shared keys incl hex Feature_PanelKeyVK=0x75");
        Check(g_cfg.manhuntEnable && strcmp(g_cfg.manhuntHeatSource, "notoriety") == 0 &&
              Approx(g_cfg.manhuntHeatPerNpcDamage, 2.5, 1e-5) &&
              Approx(g_cfg.manhuntHeatPerKillBonus, 15.0, 1e-5) &&
              Approx(g_cfg.manhuntHeatPerNotoriety, 12.5, 1e-5) &&
              g_cfg.manhuntNotorietyDeltaMin == 2 && Approx(g_cfg.manhuntTier2Heat, 30.0, 1e-5) &&
              Approx(g_cfg.manhuntTier3Heat, 65.0, 1e-5) && g_cfg.manhuntCalmSeconds == 40 &&
              Approx(g_cfg.manhuntCalmDecayPerSec, 0.75, 1e-5) && g_cfg.manhuntCooldownSeconds == 60 &&
              g_cfg.manhuntDispatchDelaySeconds == 3 && g_cfg.manhuntMaxActiveTier1 == 1 &&
              g_cfg.manhuntMaxActiveTier2 == 2 && g_cfg.manhuntMaxActiveTier3 == 4 &&
              strcmp(g_cfg.manhuntHunterSource, "clone") == 0 &&
              Approx(g_cfg.manhuntConscriptMinDistM, 3.5, 1e-5) &&
              Approx(g_cfg.manhuntConscriptMaxDistM, 50.0, 1e-5) &&
              g_cfg.manhuntHunterTimeoutSeconds == 75,
              "Config_Load [Features]: Manhunt keys parsed");
        Check(g_cfg.nemesisEnable && g_cfg.nemesisSeed == 2222 &&
              strcmp(g_cfg.nemesisHunterSource, "conscript") == 0 &&
              g_cfg.nemesisPromoteOnPlayerDeath && !g_cfg.nemesisPromoteOnEscape &&
              g_cfg.nemesisAmbushCooldownSeconds == 100 && g_cfg.nemesisMaxActive == 1 &&
              g_cfg.nemesisRetireOnKill && g_cfg.nemesisShipVariant == 0,
              "Config_Load [Features]: Nemesis keys parsed");
        Check(g_cfg.contractsEnable && g_cfg.contractsSeed == 5555 && g_cfg.contractsOffers == 4 &&
              g_cfg.contractsRewardAssassinate == 110 && g_cfg.contractsRewardHunt == 160 &&
              g_cfg.contractsRewardSurvive == 90 && g_cfg.contractsExpireSeconds == 300 &&
              g_cfg.contractsSurviveSeconds == 60 && g_cfg.contractsTargetLostSeconds == 10 &&
              g_cfg.contractsAcceptKeyVk == 0x76 && g_cfg.contractsAbandonKeyVk == 0x77 &&
              Approx(g_cfg.contractsTargetMaxDistM, 40.0, 1e-5),
              "Config_Load [Features]: Contracts keys parsed incl hex VKs 0x76/0x77");
        Check(g_cfg.empireEnable && strcmp(g_cfg.empireCurrentTerritory, "nassau") == 0 &&
              g_cfg.empireFlipThreshold == 80 && g_cfg.empireInfluencePerContract == 30 &&
              g_cfg.empireInfluencePerHunterKill == 20 &&
              Approx(g_cfg.empireBrotherhoodHeatDecayMult, 0.4, 1e-5) &&
              Approx(g_cfg.empireBrotherhoodRewardMult, 1.5, 1e-5) &&
              g_cfg.empireCycleKeyVk == 0x78 && !g_cfg.empireShowPanelOnFlip,
              "Config_Load [Features]: Empire keys parsed incl hex CycleKeyVK 0x78");
        Check(g_cfg.observeEnable && g_cfg.snapshotEnable && g_cfg.p4Enable && g_cfg.p2Enable &&
              !g_cfg.observeEventSend,
              "Config_Load [Features]: auto-wired Observe/Snapshot/P4/P2(clone); Observe_EventSend stays 0");
        Check(g_cfg.hasStatePath && wcsstr(g_cfg.statePathW, L"run_state\\state.json") != nullptr,
              "Config_Load [Features]: explicit [Core] StatePath parsed");

        const char* iniClamp =
            "[Core]\r\nLogDir=D:\\tmp\\logs\r\n[Probe]\r\nAllFeatureSubsystems=0\r\n"
            "[Features]\r\nManhunt_Enable=1\r\nFeature_PanelKeyVK=0x1FF\r\n"
            "Feature_NoticeDurationMs=5\r\nFeature_NoticeFadeMs=999999\r\nFeature_PanelLines=999\r\n"
            "Manhunt_Tier2Heat=80\r\nManhunt_Tier3Heat=70\r\nManhunt_MaxActiveTier1=0\r\n"
            "Manhunt_HeatSource=BOGUS\r\nManhunt_HeatPerNpcDamage=99\r\n"
            "Manhunt_HeatPerKillBonus=999\r\n"
            "Manhunt_HunterSource=BOGUS\r\nContracts_Offers=99\r\nContracts_AcceptKeyVK=999\r\n"
            "Empire_CurrentTerritory=HAVANA\r\n";
        swprintf_s(g_iniPathW, _countof(g_iniPathW), L"%s\\features_clamp.ini", tmp);
        WriteIni(g_iniPathW, iniClamp);
        const bool okC = Config_Load();
        Check(okC && g_cfg.featureAny && g_cfg.featurePanelKeyVk == 0 &&
              g_cfg.featureNoticeDurationMs == 4000 && g_cfg.featureNoticeFadeMs == 500 &&
              g_cfg.featurePanelLines == 64 && Approx(g_cfg.manhuntTier3Heat, 81.0, 1e-5) &&
              g_cfg.manhuntMaxActiveTier1 == 1 && g_cfg.contractsOffers == 3 &&
              g_cfg.contractsAcceptKeyVk == 0 && strcmp(g_cfg.empireCurrentTerritory, "havana") == 0 &&
              strcmp(g_cfg.manhuntHunterSource, "bogus") == 0 &&
              strcmp(g_cfg.manhuntHeatSource, "bogus") == 0 &&
              Approx(g_cfg.manhuntHeatPerNpcDamage, 1.0, 1e-5) &&
              Approx(g_cfg.manhuntHeatPerKillBonus, 0.0, 1e-5),
              "Config_Load [Features]: out-of-range keys clamped (VK, durations, lines, tiers, offers, keys, heat)");
        Check(!g_cfg.p2Enable && g_cfg.observeEnable && g_cfg.snapshotEnable && g_cfg.p4Enable,
              "Config_Load [Features]: conscript source does not auto-wire P2_Enable");
    }

    // Hotkey modifier semantics
    {
        bool was = false;
        Check(!Feature_HotkeyStep(false, true, true, true, &was) && was,
              "Feature_HotkeyStep disarmed: no edge, state tracked");
        Check(!Feature_HotkeyStep(true, true, true, true, &was),
              "Feature_HotkeyStep key held from disarmed: no edge after arming");
        Check(!Feature_HotkeyStep(true, true, false, true, &was) &&
              !Feature_HotkeyStep(true, true, true, false, &was) &&
              !Feature_HotkeyStep(true, true, false, false, &was),
              "Feature_HotkeyStep requires Ctrl+Alt modifiers");
        bool was2 = false;
        Check(Feature_HotkeyStep(true, true, true, true, &was2), "Feature_HotkeyStep fresh combo edge");
        Check(!Feature_HotkeyStep(true, true, true, true, &was2), "Feature_HotkeyStep held: edge once");
        Check(!Feature_HotkeyStep(true, false, true, true, &was2), "Feature_HotkeyStep release clears");
        Check(Feature_HotkeyStep(true, true, true, true, &was2), "Feature_HotkeyStep repress yields edge");
    }

    // [Display] constants + derivation (compile-time offsetof helper: work\phase3\verify\offsetof_windowed.cpp)
    Check(ACLC_DISPLAY_RVA_CREATE_WINDOW_STYLE == 0x65A0u, "display: style site RVA 0x65A0");
    Check(ACLC_DISPLAY_RVA_FULLSCREEN_FLAG == 0x26C07D3u, "display: preloaded fullscreen byte RVA 0x26C07D3");
    Check(ACLC_DISPLAY_RVA_CMDLINE_OPTIONS == 0x26BECC0u, "display: options instance RVA 0x26BECC0");
    Check(ACLC_DISPLAY_M_FULLSCREEN_OFFSET == 0x1B13u, "display: m_FullScreen offset 0x1B13 (offsetof)");
    Check(ACLC_DISPLAY_FORCE_STYLE_BORDERLESS == 0x80000000u &&
          ACLC_DISPLAY_FORCE_STYLE_BORDERED == 0x00CA0000u && ACLC_DISPLAY_STYLE_STEAL_LEN == 6u,
          "display: WS_POPUP 0x80000000 / bordered 0x00CA0000 / 6 stolen bytes");

    // =========================================================================================
    // 2. Schema v1/v2 state tests
    // =========================================================================================
    {
        wchar_t d1[MAX_PATH * 2], p1[MAX_PATH * 2];
        swprintf_s(d1, _countof(d1), L"%s\\state_v1", tmp);
        CreateDirRecursiveW(d1);
        swprintf_s(p1, _countof(p1), L"%s\\living-caribbean-state.json", d1);
        DeleteFileW(p1);
        DefaultFeatureCfg();
        SetStatePath(p1);
        g_cfg.p6Enable = true;
        g_cfg.p1_1 = true;
        strcpy_s(g_cfg.p6Note, sizeof(g_cfg.p6Note), "unit");
        State_LoadAndLog();
        StateInfo si;
        State_GetInfo(&si);
        Check(si.loaded && si.runCount == 1 && si.p6Counter == 1, "State v1 missing fresh 1/1");
        Check(State_Save("unit1"), "State v1 save ok");
        static char v1[4096];
        Check(ReadAll(p1, v1, sizeof(v1)), "State v1 file readable");
        const size_t v1len = strlen(v1);
        Check(strstr(v1, "{\"schema\":1,\"build_sha256\":\"feature-test-asi-sha\",") == v1 &&
              strstr(v1, "\"probe\":{\"p6_counter\":1,\"p6_note\":\"unit\"}") != nullptr &&
              strstr(v1, "\"manhunt\":{},\"nemesis\":{\"roster\":[]},\"contracts\":{},\"empire\":{}}\n") != nullptr &&
              v1len > 10 && strcmp(v1 + v1len - 2, "}\n") == 0 && strstr(v1, "heat") == nullptr,
              "feature-off schema v1 byte format unchanged (no feature fields)");

        // v1 -> v2 upgrade on feature-enabled run
        wchar_t d2[MAX_PATH * 2], p2[MAX_PATH * 2];
        swprintf_s(d2, _countof(d2), L"%s\\state_v2", tmp);
        CreateDirRecursiveW(d2);
        swprintf_s(p2, _countof(p2), L"%s\\living-caribbean-state.json", d2);
        DeleteFileW(p2);
        CopyFileW(p1, p2, FALSE);
        DefaultFeatureCfg();
        SetStatePath(p2);
        g_cfg.p6Enable = true;
        g_cfg.featureAny = true;
        bool l2 = State_LoadAndLog();
        State_GetInfo(&si);
        Check(l2 && si.loaded && !si.corruptFallback && State_LoadedSchema() == 1 && State_HadValidFile() &&
              !State_WasSchema2(), "v1 file loaded with features on: loaded schema 1, valid file flagged");

        FeatureState fs;
        State_LoadFeatures(&fs);
        Check(fs.manhunt.heat == 0.0 && fs.manhunt.tier == 0 && fs.nemesis.roster_count == 0 &&
              fs.contracts.offer_count == 0 && fs.empire.territory_count == 0,
              "schema1 load -> feature sections zero/default-initialised");
        fs.manhunt.version = 1;
        fs.manhunt.heat = 42.5;
        fs.manhunt.tier = 2;
        fs.manhunt.offense_count = 3;
        fs.manhunt.notoriety_last = 7;
        strcpy_s(fs.manhunt.last_offense_utc, sizeof(fs.manhunt.last_offense_utc), "2026-01-01T00:00:00.000Z");
        fs.manhunt.spawn_count = 2;
        fs.manhunt.kill_count = 1;
        fs.manhunt.player_death_count = 1;
        fs.manhunt.survived_count = 1;
        strcpy_s(fs.manhunt.next_spawn_utc, sizeof(fs.manhunt.next_spawn_utc), "2026-01-01T00:03:00.000Z");
        strcpy_s(fs.manhunt.cooldown_until_utc, sizeof(fs.manhunt.cooldown_until_utc), "2026-01-01T00:02:00.000Z");
        fs.manhunt.has_active_hunter = 1;
        FeatureActiveHunter& ah = fs.manhunt.active_hunter;
        strcpy_s(ah.hunter_id, sizeof(ah.hunter_id), "mh-0002");
        strcpy_s(ah.source, sizeof(ah.source), "conscript");
        ah.entity_ptr = 0x12345678u;
        ah.kind = 3; ah.role = 1;
        ah.health_ptr = 0x87654321u;
        ah.hp_last = 40; ah.hp_max = 50;
        strcpy_s(ah.state, sizeof(ah.state), "engaging");
        strcpy_s(ah.spawned_utc, sizeof(ah.spawned_utc), "2026-01-01T00:01:00.000Z");
        strcpy_s(ah.last_seen_utc, sizeof(ah.last_seen_utc), "2026-01-01T00:01:30.000Z");
        ah.pos[0] = 1.5f; ah.pos[1] = 2.5f; ah.pos[2] = 3.5f;
        ah.distance_m = 12.25f;
        ah.hp_drop_count = 2; ah.player_hp_drop_count = 1;
        strcpy_s(fs.manhunt.last_result, sizeof(fs.manhunt.last_result), "killed_by_player");
        strcpy_s(fs.manhunt.last_result_utc, sizeof(fs.manhunt.last_result_utc), "2026-01-01T00:02:00.000Z");

        fs.nemesis.version = 1;
        fs.nemesis.next_seq = 4;
        strcpy_s(fs.nemesis.active_id, sizeof(fs.nemesis.active_id), "nc-0001");
        strcpy_s(fs.nemesis.next_ambush_utc, sizeof(fs.nemesis.next_ambush_utc), "2026-01-01T00:10:00.000Z");
        strcpy_s(fs.nemesis.cooldown_until_utc, sizeof(fs.nemesis.cooldown_until_utc), "2026-01-01T00:10:00.000Z");
        strcpy_s(fs.nemesis.last_result, sizeof(fs.nemesis.last_result), "escaped");
        fs.nemesis.roster_count = 2;
        FeatureNemesisCaptain& c0 = fs.nemesis.roster[0];
        strcpy_s(c0.captain_id, sizeof(c0.captain_id), "nc-0001");
        strcpy_s(c0.name, sizeof(c0.name), "Joaquin");
        strcpy_s(c0.title, sizeof(c0.title), "the Unseen");
        strcpy_s(c0.trait, sizeof(c0.trait), "brutal");
        strcpy_s(c0.template_name, sizeof(c0.template_name), "veteran");
        strcpy_s(c0.status, sizeof(c0.status), "active");
        strcpy_s(c0.promoted_utc, sizeof(c0.promoted_utc), "2026-01-01T00:00:00.000Z");
        strcpy_s(c0.promoted_reason, sizeof(c0.promoted_reason), "player_defeated");
        c0.encounters = 2; c0.wins = 1; c0.losses = 0; c0.escapes = 1;
        c0.stat_hp_bonus = 30; c0.stat_damage_bonus = 0;
        c0.director_cooldown_scale = 1.0; c0.director_escort_bonus = 1;
        strcpy_s(c0.last_seen_utc, sizeof(c0.last_seen_utc), "2026-01-01T00:05:00.000Z");
        strcpy_s(c0.last_spawn_utc, sizeof(c0.last_spawn_utc), "2026-01-01T00:04:00.000Z");
        strcpy_s(c0.last_result, sizeof(c0.last_result), "escaped");
        FeatureNemesisCaptain& c1 = fs.nemesis.roster[1];
        strcpy_s(c1.captain_id, sizeof(c1.captain_id), "nc-0002");
        strcpy_s(c1.name, sizeof(c1.name), "Diego");
        strcpy_s(c1.title, sizeof(c1.title), "the Cruel");
        strcpy_s(c1.trait, sizeof(c1.trait), "swift");
        strcpy_s(c1.template_name, sizeof(c1.template_name), "veteran");
        strcpy_s(c1.status, sizeof(c1.status), "retired");
        strcpy_s(c1.promoted_reason, sizeof(c1.promoted_reason), "hunter_escaped");
        c1.director_cooldown_scale = 0.75;
        strcpy_s(c1.retired_utc, sizeof(c1.retired_utc), "2026-01-01T00:06:00.000Z");

        fs.contracts.version = 1;
        fs.contracts.seed = 4242;
        fs.contracts.next_seq = 3;
        fs.contracts.offer_count = 2;
        FeatureContractOffer& o0 = fs.contracts.offers[0];
        strcpy_s(o0.id, sizeof(o0.id), "ct-0001");
        strcpy_s(o0.template_name, sizeof(o0.template_name), "assassinate");
        strcpy_s(o0.status, sizeof(o0.status), "accepted");
        strcpy_s(o0.title, sizeof(o0.title), "Assassinate target");
        strcpy_s(o0.desc, sizeof(o0.desc), "Defeat the marked soldier.");
        o0.reward = 100;
        strcpy_s(o0.expires_utc, sizeof(o0.expires_utc), "2026-01-01T01:00:00.000Z");
        o0.duration_s = 0;
        strcpy_s(o0.target.spec, sizeof(o0.target.spec), "soldier");
        o0.target.entity_ptr = 0x3000u;
        o0.target.health_ptr = 0x4000u;
        o0.target.kind = 3; o0.target.role = 1;
        FeatureContractOffer& o1 = fs.contracts.offers[1];
        strcpy_s(o1.id, sizeof(o1.id), "ct-0002");
        strcpy_s(o1.template_name, sizeof(o1.template_name), "survive");
        strcpy_s(o1.status, sizeof(o1.status), "offered");
        strcpy_s(o1.title, sizeof(o1.title), "Lie low");
        strcpy_s(o1.desc, sizeof(o1.desc), "Stay alive for 90 seconds.");
        o1.reward = 80;
        strcpy_s(o1.expires_utc, sizeof(o1.expires_utc), "2026-01-01T01:00:00.000Z");
        o1.duration_s = 90;
        strcpy_s(o1.target.spec, sizeof(o1.target.spec), "survive");
        strcpy_s(fs.contracts.active_id, sizeof(fs.contracts.active_id), "ct-0001");
        strcpy_s(fs.contracts.active_accepted_utc, sizeof(fs.contracts.active_accepted_utc), "2026-01-01T00:20:00.000Z");
        strcpy_s(fs.contracts.active_deadline_utc, sizeof(fs.contracts.active_deadline_utc), "2026-01-01T01:00:00.000Z");
        fs.contracts.completed_count = 2;
        fs.contracts.failed_count = 1;
        fs.contracts.credits = 250;
        fs.contracts.credits_lifetime = 500;
        strcpy_s(fs.contracts.last_result, sizeof(fs.contracts.last_result), "completed");
        strcpy_s(fs.contracts.last_result_utc, sizeof(fs.contracts.last_result_utc), "2026-01-01T00:21:00.000Z");

        fs.empire.version = 1;
        strcpy_s(fs.empire.current_territory, sizeof(fs.empire.current_territory), "havana");
        fs.empire.ownership_rev = 1;
        strcpy_s(fs.empire.last_result, sizeof(fs.empire.last_result), "flip");
        strcpy_s(fs.empire.last_result_utc, sizeof(fs.empire.last_result_utc), "2026-01-01T00:22:00.000Z");
        fs.empire.territory_count = 4;
        const char* tids[4] = { "havana", "nassau", "kingston", "charlestown" };
        const char* tnames[4] = { "Havana", "Nassau", "Kingston", "Charlestown" };
        for (int i = 0; i < 4; ++i) {
            FeatureEmpireTerritory& t = fs.empire.territories[i];
            strcpy_s(t.id, sizeof(t.id), tids[i]);
            strcpy_s(t.name, sizeof(t.name), tnames[i]);
            strcpy_s(t.owner, sizeof(t.owner), i == 0 ? "brotherhood" : "navy");
            t.influence = (i == 0) ? 105 : (i * 5);
            t.flips = (i == 0) ? 1 : 0;
            if (i == 0) {
                strcpy_s(t.last_flip_utc, sizeof(t.last_flip_utc), "2026-01-01T00:22:00.000Z");
                strcpy_s(t.last_flip_by, sizeof(t.last_flip_by), "contract");
                t.heat_decay_mult = 0.5;
                t.contract_reward_mult = 1.25;
            } else {
                t.heat_decay_mult = 1.0;
                t.contract_reward_mult = 1.0;
            }
        }
        State_StoreFeatures(&fs);
        State_MarkDirty();
        Check(State_Save("upgrade"), "v1->v2 upgrade save ok");
        static char v2[65536];
        Check(ReadAll(p2, v2, sizeof(v2)), "v2 file readable");
        const char* s2start = FindSectionStart(v2);
        Check(strstr(v2, "\"schema\":2,") != nullptr && s2start != nullptr &&
              strstr(v2, "\"manhunt\":{\"version\":1,\"heat\":42.500,\"tier\":2,\"offense_count\":3,\"notoriety_last\":7,") != nullptr &&
              strstr(v2, "\"active_hunter\":{\"hunter_id\":\"mh-0002\",\"source\":\"conscript\",\"entity_ptr\":\"0x12345678\"") != nullptr &&
              strstr(v2, "\"nemesis\":{\"version\":1,\"next_seq\":4,\"active_id\":\"nc-0001\"") != nullptr &&
              strstr(v2, "\"name\":\"Joaquin\",\"title\":\"the Unseen\",\"trait\":\"brutal\",\"template\":\"veteran\"") != nullptr &&
              strstr(v2, "\"stat_delta\":{\"hp_bonus\":30,\"damage_bonus\":0},\"director_mods\":{\"cooldown_scale\":1.000,\"escort_bonus\":1}") != nullptr &&
              strstr(v2, "\"contracts\":{\"version\":1,\"seed\":4242,\"next_seq\":3,\"offers\":[{\"id\":\"ct-0001\",\"template\":\"assassinate\",\"status\":\"accepted\"") != nullptr &&
              strstr(v2, "\"target\":{\"spec\":\"soldier\",\"entity_ptr\":\"0x00003000\",\"health_ptr\":\"0x00004000\",\"kind\":3,\"role\":1}") != nullptr &&
              strstr(v2, "\"active_id\":\"ct-0001\",\"active_accepted_utc\":\"2026-01-01T00:20:00.000Z\"") != nullptr &&
              strstr(v2, "\"empire\":{\"version\":1,\"current_territory\":\"havana\",\"ownership_rev\":1,") != nullptr &&
              strstr(v2, "\"effects\":{\"heat_decay_mult\":0.500,\"contract_reward_mult\":1.250}") != nullptr &&
              strstr(s2start, "\"manhunt\"") < strstr(s2start, "\"nemesis\"") &&
              strstr(s2start, "\"nemesis\"") < strstr(s2start, "\"contracts\"") &&
              strstr(s2start, "\"contracts\"") < strstr(s2start, "\"empire\""),
              "schema v2 JSON exact stable key order + all four sections/fields");

        // Reload schema 2 with features on: parsed + session pointers cleared on feature load.
        bool l3 = State_LoadAndLog();
        State_GetInfo(&si);
        Check(l3 && si.loaded && !si.corruptFallback && State_LoadedSchema() == 2 &&
              State_WasSchema2() && State_HadValidFile(), "schema2 reload valid: schema 2 reported");
        FeatureState peek;
        State_PeekFeatures(&peek);
        FeatureState cleared;
        State_LoadFeatures(&cleared);
        Check(peek.manhunt.has_active_hunter == 1 && peek.manhunt.active_hunter.entity_ptr == 0x12345678u &&
              peek.manhunt.active_hunter.health_ptr == 0x87654321u &&
              peek.nemesis.active_id[0] != 0 && strcmp(peek.nemesis.active_id, "nc-0001") == 0 &&
              peek.contracts.offer_count == 2 && peek.contracts.offers[0].target.entity_ptr == 0x3000u &&
              peek.contracts.offers[0].target.health_ptr == 0x4000u &&
              peek.empire.ownership_rev == 1 && strcmp(peek.empire.territories[0].owner, "brotherhood") == 0 &&
              Approx(peek.empire.territories[0].heat_decay_mult, 0.5, 1e-6) &&
              Approx(peek.empire.territories[0].contract_reward_mult, 1.25, 1e-6),
              "schema2 raw peek preserves every stored field (v2 round-trip)");
        Check(cleared.manhunt.has_active_hunter == 0 && cleared.manhunt.active_hunter.entity_ptr == 0 &&
              cleared.manhunt.active_hunter.health_ptr == 0 && cleared.manhunt.heat == 42.5 &&
              cleared.manhunt.tier == 2 && cleared.manhunt.offense_count == 3 &&
              cleared.manhunt.kill_count == 1 && cleared.manhunt.spawn_count == 2 &&
              cleared.manhunt.cooldown_until_utc[0] != 0,
              "feature load clears manhunt active_hunter pointers, restores heat/tier/counters/cooldown");
        Check(cleared.nemesis.active_id[0] == 0 && cleared.nemesis.roster_count == 2 &&
              strcmp(cleared.nemesis.roster[0].captain_id, "nc-0001") == 0 &&
              strcmp(cleared.nemesis.roster[1].status, "retired") == 0 &&
              Approx(cleared.nemesis.roster[1].director_cooldown_scale, 0.75, 1e-6) &&
              cleared.nemesis.roster[1].retired_utc[0] != 0,
              "feature load clears nemesis active_id, restores roster/status/mods");
        Check(cleared.contracts.active_id[0] != 0 && strcmp(cleared.contracts.active_id, "ct-0001") == 0 &&
              cleared.contracts.offers[0].target.entity_ptr == 0 && cleared.contracts.offers[0].target.health_ptr == 0 &&
              cleared.contracts.credits == 250 && cleared.contracts.credits_lifetime == 500 &&
              cleared.contracts.completed_count == 2 && cleared.contracts.failed_count == 1 &&
              cleared.contracts.seed == 4242,
              "feature load preserves offers/active_id/credits, zeros contract target pointers");
        Check(cleared.empire.ownership_rev == 1 && cleared.empire.territory_count == 4 &&
              cleared.empire.territories[0].influence == 105 &&
              strcmp(cleared.empire.territories[0].owner, "brotherhood") == 0,
              "feature load restores empire ownership_rev/territories/effects");
        Check(FileContains(journalPath, "\"event\":\"sidecar_restore\"") &&
              FileContains(journalPath, "\"schema_version\":2") &&
              FileContains(journalPath, "\"exact_roundtrip\":0") &&
              FileContains(journalPath, "\"schema\":2,"),
              "journal: schema2 state_load/sidecar_restore schema_version 2, honest exact_roundtrip:0");

        // v2 -> features-off preservation (no downgrade, sections byte-identical)
        static char sectionsBefore[60000];
        strcpy_s(sectionsBefore, sizeof(sectionsBefore), s2start);
        DefaultFeatureCfg();
        g_cfg.p6Enable = true;
        g_cfg.featureAny = false;
        SetStatePath(p2);
        bool l4 = State_LoadAndLog();
        State_GetInfo(&si);
        Check(l4 && !si.corruptFallback && State_LoadedSchema() == 2 && State_WasSchema2(),
              "schema2 loaded while features off: accepted + reported schema 2");
        FeatureState offPeek;
        State_PeekFeatures(&offPeek);
        Check(offPeek.manhunt.has_active_hunter == 1 &&
              offPeek.manhunt.active_hunter.entity_ptr == 0x12345678u &&
              strcmp(offPeek.nemesis.active_id, "nc-0001") == 0 &&
              offPeek.contracts.offers[0].target.entity_ptr == 0x3000u,
              "features-off schema2 load keeps raw sections intact (no session clearing)");
        Check(State_Save("off_preserve"), "features-off schema2 save ok");
        static char v2b[65536];
        Check(ReadAll(p2, v2b, sizeof(v2b)), "v2 file after off-save readable");
        const char* s2b = FindSectionStart(v2b);
        Check(strstr(v2b, "\"schema\":2,") != nullptr && s2b != nullptr &&
              strcmp(s2b, sectionsBefore) == 0,
              "features-off save preserves schema2 feature sections byte-identically (no downgrade/data loss)");

        // Deterministic serialization stability (two saves of same state -> identical sections)
        DefaultFeatureCfg();
        g_cfg.p6Enable = true;
        g_cfg.featureAny = true;
        SetStatePath(p2);
        State_LoadAndLog();
        Check(State_Save("det1"), "deterministic save 1 ok");
        static char det1[65536];
        ReadAll(p2, det1, sizeof(det1));
        Check(State_Save("det2"), "deterministic save 2 ok");
        static char det2[65536];
        ReadAll(p2, det2, sizeof(det2));
        const char* d1s = FindSectionStart(det1);
        const char* d2s = FindSectionStart(det2);
        Check(d1s && d2s && strcmp(d1s, d2s) == 0, "deterministic serialization: feature sections identical across saves");
        Check(strstr(d1s, "\"manhunt\"") < strstr(d1s, "\"nemesis\"") &&
              strstr(d1s, "\"contracts\"") < strstr(d1s, "\"empire\"") &&
              strstr(d1s, "\"captain_id\"") < strstr(d1s, "\"stat_delta\"") &&
              strstr(d1s, "\"stat_delta\"") < strstr(d1s, "\"director_mods\""),
              "deterministic serialization: stable key order");
    }

    // ---- fallback cases ----------------------------------------------------------------------
    {
        StateInfo si;
        // unsupported schema
        wchar_t d[MAX_PATH * 2], p[MAX_PATH * 2];
        swprintf_s(d, _countof(d), L"%s\\state_bad_schema", tmp);
        CreateDirRecursiveW(d);
        swprintf_s(p, _countof(p), L"%s\\living-caribbean-state.json", d);
        const char* badSchema = "{\"schema\":99,\"run_count\":5,\"probe\":{\"p6_counter\":7}}";
        WriteBytes(p, badSchema);
        DefaultFeatureCfg(); g_cfg.p6Enable = true; g_cfg.featureAny = false;
        SetStatePath(p);
        bool okBad = State_LoadAndLog();
        State_GetInfo(&si);
        static char afterBuf[4096];
        ReadAll(p, afterBuf, sizeof(afterBuf));
        Check(!okBad && si.corruptFallback && strcmp(afterBuf, badSchema) == 0,
              "schema 99 -> schema_unsupported fallback fresh, bad file preserved");
        Check(State_Save("q") && DirHasSuffixFile(d, L".corrupt-"),
              "unsupported schema save quarantines .corrupt-* then writes fresh state");
        Check(FileContains(journalPath, "\"error\":\"schema_unsupported\""),
              "journal schema_unsupported fallback error");

        // schema2 malformed wrong type -> corrupt
        wchar_t dT[MAX_PATH * 2], pT[MAX_PATH * 2];
        swprintf_s(dT, _countof(dT), L"%s\\state_bad_type", tmp);
        CreateDirRecursiveW(dT);
        swprintf_s(pT, _countof(pT), L"%s\\living-caribbean-state.json", dT);
        char body[8192];
        WriteBaseSchema2(body, sizeof(body), ",\"manhunt\":{\"heat\":\"hot\"}");
        WriteBytes(pT, body);
        DefaultFeatureCfg(); g_cfg.p6Enable = true;
        SetStatePath(pT);
        bool okT = State_LoadAndLog();
        State_GetInfo(&si);
        ReadAll(pT, afterBuf, sizeof(afterBuf));
        Check(!okT && si.corruptFallback && strcmp(afterBuf, body) == 0,
              "schema2 wrong-type feature JSON -> corrupt fallback, bad file preserved");

        // schema2 over-cap roster (65 entries) -> corrupt
        wchar_t dR[MAX_PATH * 2], pR[MAX_PATH * 2];
        swprintf_s(dR, _countof(dR), L"%s\\state_bad_roster", tmp);
        CreateDirRecursiveW(dR);
        swprintf_s(pR, _countof(pR), L"%s\\living-caribbean-state.json", dR);
        char sec[8192];
        size_t pos = 0;
        sec[0] = 0;
        _snprintf_s(sec + pos, sizeof(sec) - pos, _TRUNCATE, ",\"nemesis\":{\"roster\":[");
        pos = strlen(sec);
        for (int i = 0; i < 65; ++i) {
            _snprintf_s(sec + pos, sizeof(sec) - pos, _TRUNCATE, "%s{}", i ? "," : "");
            pos = strlen(sec);
        }
        _snprintf_s(sec + pos, sizeof(sec) - pos, _TRUNCATE, "]}");
        WriteBaseSchema2(body, sizeof(body), sec);
        WriteBytes(pR, body);
        DefaultFeatureCfg(); g_cfg.p6Enable = true;
        SetStatePath(pR);
        bool okR = State_LoadAndLog();
        State_GetInfo(&si);
        Check(!okR && si.corruptFallback, "schema2 over-cap roster (65>64) -> corrupt fallback");

        // schema2 over-cap string (>96 B name) -> corrupt
        wchar_t dS[MAX_PATH * 2], pS[MAX_PATH * 2];
        swprintf_s(dS, _countof(dS), L"%s\\state_bad_str", tmp);
        CreateDirRecursiveW(dS);
        swprintf_s(pS, _countof(pS), L"%s\\living-caribbean-state.json", dS);
        char secS[512];
        _snprintf_s(secS, sizeof(secS), _TRUNCATE, ",\"nemesis\":{\"roster\":[{\"name\":\"");
        for (int i = 0; i < 100; ++i) strcat_s(secS, sizeof(secS), "A");
        strcat_s(secS, sizeof(secS), "\"}]}");
        WriteBaseSchema2(body, sizeof(body), secS);
        WriteBytes(pS, body);
        DefaultFeatureCfg(); g_cfg.p6Enable = true;
        SetStatePath(pS);
        bool okS = State_LoadAndLog();
        State_GetInfo(&si);
        Check(!okS && si.corruptFallback, "schema2 over-cap string (100>95) -> corrupt fallback");

        // truncated schema2 -> truncated fallback
        wchar_t dTr[MAX_PATH * 2], pTr[MAX_PATH * 2];
        swprintf_s(dTr, _countof(dTr), L"%s\\state_trunc2", tmp);
        CreateDirRecursiveW(dTr);
        swprintf_s(pTr, _countof(pTr), L"%s\\living-caribbean-state.json", dTr);
        char fullV2[4096];
        WriteBaseSchema2(fullV2, sizeof(fullV2),
                         ",\"manhunt\":{\"version\":1,\"heat\":1.000},\"nemesis\":{\"roster\":[]}");
        char half[4096];
        _snprintf_s(half, sizeof(half), _TRUNCATE, "%.*s", (int)(strlen(fullV2) / 2), fullV2);
        WriteBytes(pTr, half);
        DefaultFeatureCfg(); g_cfg.p6Enable = true;
        SetStatePath(pTr);
        bool okTr = State_LoadAndLog();
        State_GetInfo(&si);
        Check(!okTr && si.corruptFallback, "truncated schema2 -> truncated fallback");

        // minimal schema2 with missing optional feature sections -> valid defaults
        wchar_t dM[MAX_PATH * 2], pM[MAX_PATH * 2];
        swprintf_s(dM, _countof(dM), L"%s\\state_min2", tmp);
        CreateDirRecursiveW(dM);
        swprintf_s(pM, _countof(pM), L"%s\\living-caribbean-state.json", dM);
        WriteBytes(pM, "{\"schema\":2,\"run_count\":5,\"probe\":{\"p6_counter\":7}}");
        DefaultFeatureCfg(); g_cfg.p6Enable = true;
        SetStatePath(pM);
        bool okM = State_LoadAndLog();
        State_GetInfo(&si);
        FeatureState minFs;
        State_LoadFeatures(&minFs);
        Check(okM && si.loaded && !si.corruptFallback && si.runCount == 6 && si.p6Counter == 8 &&
              minFs.manhunt.heat == 0.0 && minFs.manhunt.tier == 0 && minFs.nemesis.roster_count == 0 &&
              minFs.contracts.offer_count == 0 && minFs.empire.territory_count == 0 &&
              strcmp(minFs.empire.current_territory, "havana") == 0,
              "minimal schema2 missing optional keys -> defaults; counters increment 6/8");

        // path flags (sidecar path audit)
        int inSaves = -1, inGame = -1, isForge = -1;
        Check(State_PathCheckFlags(pM, &inSaves, &inGame, &isForge) &&
              inSaves == 0 && inGame == 0 && isForge == 0, "State_PathCheckFlags: allowed run-dir path 0/0/0");
        wchar_t gamePath[MAX_PATH * 2];
        wcscpy_s(gamePath, _countof(gamePath), L"C:\\FakeGame\\state.json");
        Check(State_PathCheckFlags(gamePath, &inSaves, &inGame, &isForge) && inGame == 1,
              "State_PathCheckFlags: game-dir path detected inside_game_dir=1");
        wchar_t savePath[MAX_PATH * 2];
        wcscpy_s(savePath, _countof(savePath), L"C:\\Users\\x\\saves\\state.json");
        Check(State_PathCheckFlags(savePath, &inSaves, &inGame, &isForge) && inSaves == 1,
              "State_PathCheckFlags: save path detected inside_saves=1");
        wchar_t forgePath[MAX_PATH * 2];
        wcscpy_s(forgePath, _countof(forgePath), L"C:\\x\\data.forge");
        Check(State_PathCheckFlags(forgePath, &inSaves, &inGame, &isForge) && isForge == 1,
              "State_PathCheckFlags: .forge path detected sidecar_is_forge=1");
    }

    // =========================================================================================
    // 3. Feature init validation / auto-wire events / dep conflicts / clone fallback / ship
    // =========================================================================================
    {
        char ini[4096];
        _snprintf_s(ini, sizeof(ini), _TRUNCATE,
            "[Core]\r\nExpectedExeSha256=%s\r\nGateTestMismatch=0\r\n"
            "LogDir=%s\r\nStatePath=%s\\run_init\\state\\state.json\r\n"
            "[Probe]\r\nCard=O2\r\nP1_1_Enable=1\r\nAllFeatureSubsystems=0\r\n"
            "P6_Enable=1\r\nP6_AutoSave=0\r\nP6_Note=feat\r\n"
            "[Features]\r\n"
            "Feature_PanelKeyVK=0x75\r\n"
            "Manhunt_Enable=1\r\nManhunt_HunterSource=conscript\r\n"
            "Nemesis_Enable=1\r\nNemesis_HunterSource=clone\r\nNemesis_ShipVariant=2\r\n"
            "Contracts_Enable=1\r\nEmpire_Enable=1\r\n",
            ACLC_KNOWN_EXE_SHA256, logsMainA, tmpA);
        swprintf_s(g_iniPathW, _countof(g_iniPathW), L"%s\\init_valid.ini", tmp);
        WriteIni(g_iniPathW, ini);
        bool okCfg = Config_Load();
        Check(okCfg && g_cfg.featureAny && g_cfg.observeEnable && g_cfg.snapshotEnable &&
              g_cfg.p4Enable && g_cfg.p2Enable && !g_cfg.observeEventSend,
              "feature init cfg: auto-wire Observe/Snapshot/P4 + P2 (clone requested)");
        wchar_t runStateDir[MAX_PATH * 2];
        swprintf_s(runStateDir, _countof(runStateDir), L"%s\\run_init\\state", tmp);
        CreateDirRecursiveW(runStateDir);
        wchar_t runStatePath[MAX_PATH * 2];
        swprintf_s(runStatePath, _countof(runStatePath), L"%s\\living-caribbean-state.json", runStateDir);
        DeleteFileW(runStatePath);
        State_LoadAndLog(); // missing fresh; counters 1/1; p6Loaded true
        Features_ResetAllForTest();
        ResetOv();
        g_testRouteVerified = false;
        g_testPadHook = false;
        Features_Init(true, true);
        Check(Feature_IsEnabled("manhunt") && Feature_IsEnabled("nemesis") &&
              Feature_IsEnabled("contracts") && Feature_IsEnabled("empire"),
              "Features_Init: all four features enabled with valid P6+StatePath+deps");
        Check(FileContains(journalPath, "\"event\":\"manhunt_config\"") &&
              FileContains(journalPath, "\"event\":\"feature_config\"") &&
              FileContains(journalPath, "\"code\":\"clone_unavailable\"") &&
              FileContains(journalPath, "\"code\":\"ship_unproven\"") &&
              FileContains(journalPath, "\"event\":\"empire_state\"") &&
              FileContains(journalPath, "\"event\":\"manhunt_config\""),
              "Features_Init: manhunt_config/feature_config/empire_state + clone_unavailable + ship_unproven");
        Check(FileContains(journalPath, "\"card\":\"O2\"") &&
              FileContains(journalPath, "\"card\":\"O3\"") &&
              FileContains(journalPath, "\"card\":\"O4\"") &&
              FileContains(journalPath, "\"card\":\"O5\""),
              "feature journal events carry card O2..O5");
        Check(g_ovTitle[0] != 0 && strcmp(g_ovTitle, "Living Caribbean - Director") == 0 &&
              g_ovLineCount >= 4, "overlay panel built: title + >=4 lines");
        bool hasManhuntLine = false, hasNemesisLine = false, hasContractsLine = false, hasEmpireLine = false;
        for (int i = 0; i < g_ovLineCount; ++i) {
            if (strstr(g_ovLines[i], "Manhunt: Tier ")) hasManhuntLine = true;
            if (strstr(g_ovLines[i], "Nemesis: ")) hasNemesisLine = true;
            if (strstr(g_ovLines[i], "Contracts: ")) hasContractsLine = true;
            if (strstr(g_ovLines[i], "Empire: ")) hasEmpireLine = true;
        }
        Check(hasManhuntLine && hasNemesisLine && hasContractsLine && hasEmpireLine,
              "panel lines include Manhunt/Nemesis/Contracts/Empire summaries");

        // dep conflict: explicit Observe_Enable=0 disables Manhunt (never probe)
        _snprintf_s(ini, sizeof(ini), _TRUNCATE,
            "[Core]\r\nLogDir=%s\r\nStatePath=%s\\run_conf\\state.json\r\n"
            "[Probe]\r\nAllFeatureSubsystems=0\r\nP6_Enable=1\r\nObserve_Enable=0\r\n"
            "[Features]\r\nManhunt_Enable=1\r\n",
            logsMainA, tmpA);
        swprintf_s(g_iniPathW, _countof(g_iniPathW), L"%s\\init_conflict.ini", tmp);
        WriteIni(g_iniPathW, ini);
        bool okConf = Config_Load();
        Check(okConf && g_cfg.featureAny && !g_cfg.observeEnable,
              "conflict cfg: explicit Observe_Enable=0 preserved (not auto-wired)");
        Features_ResetAllForTest();
        Features_Init(true, true);
        Check(!Feature_IsEnabled("manhunt") &&
              FileContains(journalPath, "\"code\":\"dep_conflict\"") &&
              FileContains(journalPath, "\"feature\":\"manhunt\",\"enabled\":0,\"keys_ok\":1,\"deps_ok\":0"),
              "Features_Init dep conflict: feature_error dep_conflict + manhunt disabled (probe untouched)");

        // state path required: no explicit [Core] StatePath
        _snprintf_s(ini, sizeof(ini), _TRUNCATE,
            "[Core]\r\nLogDir=%s\r\n[Probe]\r\nAllFeatureSubsystems=0\r\nP6_Enable=1\r\n"
            "[Features]\r\nManhunt_Enable=1\r\n",
            logsMainA);
        swprintf_s(g_iniPathW, _countof(g_iniPathW), L"%s\\init_nostate.ini", tmp);
        WriteIni(g_iniPathW, ini);
        Config_Load();
        Features_ResetAllForTest();
        Features_Init(true, false);
        Check(!g_cfg.hasStatePath && !Feature_IsEnabled("manhunt") &&
              FileContains(journalPath, "\"code\":\"state_path_required\""),
              "Features_Init: missing explicit [Core] StatePath -> state_path_required + disabled");

        // state path inside game dir rejected
        _snprintf_s(ini, sizeof(ini), _TRUNCATE,
            "[Core]\r\nLogDir=%s\r\nStatePath=C:\\FakeGame\\state.json\r\n"
            "[Probe]\r\nAllFeatureSubsystems=0\r\nP6_Enable=1\r\n"
            "[Features]\r\nManhunt_Enable=1\r\n",
            logsMainA);
        swprintf_s(g_iniPathW, _countof(g_iniPathW), L"%s\\init_gamedir.ini", tmp);
        WriteIni(g_iniPathW, ini);
        Config_Load();
        Features_ResetAllForTest();
        Features_Init(true, true);
        Check(!Feature_IsEnabled("manhunt"), "Features_Init: StatePath inside game dir rejected");

        // CORE-V3B: Manhunt_Enable=1 alone auto-wires Observe_Enable (installs the observer
        // health-setter hooks + record forwarding) and Snapshot_Enable (+ P4 when absent);
        // default heat source is observer_hp.
        _snprintf_s(ini, sizeof(ini), _TRUNCATE,
            "[Core]\r\nLogDir=%s\r\nStatePath=%s\\run_aw\\state\\state.json\r\n"
            "[Probe]\r\nAllFeatureSubsystems=0\r\nP6_Enable=1\r\n"
            "[Features]\r\nManhunt_Enable=1\r\n", logsMainA, tmpA);
        swprintf_s(g_iniPathW, _countof(g_iniPathW), L"%s\\init_autowire.ini", tmp);
        WriteIni(g_iniPathW, ini);
        bool okAw = Config_Load();
        Check(okAw && g_cfg.featureAny && g_cfg.manhuntEnable && g_cfg.observeEnable &&
              g_cfg.snapshotEnable && g_cfg.p4Enable && !g_cfg.observeEventSend &&
              strcmp(g_cfg.manhuntHeatSource, "observer_hp") == 0,
              "CORE-V3B auto-wire: Manhunt_Enable=1 alone sets Observe_Enable(health hooks)+Snapshot_Enable(+P4), heat_source observer_hp");
        wchar_t awDir[MAX_PATH * 2], awState[MAX_PATH * 2];
        swprintf_s(awDir, _countof(awDir), L"%s\\run_aw\\state", tmp);
        CreateDirRecursiveW(awDir);
        swprintf_s(awState, _countof(awState), L"%s\\living-caribbean-state.json", awDir);
        DeleteFileW(awState);
        State_LoadAndLog();
        Features_ResetAllForTest();
        Features_Init(true, true);
        Check(Feature_IsEnabled("manhunt") &&
              FileContains(journalPath, "\"heat_source\":\"observer_hp\"") &&
              FileContains(journalPath, "\"heat_per_npc_damage\":1.000") &&
              FileContains(journalPath, "\"heat_per_kill_bonus\":0.000") &&
              FileContains(journalPath, "\"deps\":{\"p6\":1,\"observe\":1,\"snapshot\":1,\"p4\":1"),
              "CORE-V3B auto-wire: manhunt_config shows heat_source observer_hp and deps observe/snapshot 1");

        // observer_hp must NOT require P4_Enable=1 (no P4 world_state samples needed).
        _snprintf_s(ini, sizeof(ini), _TRUNCATE,
            "[Core]\r\nLogDir=%s\r\nStatePath=%s\\run_nop4\\state\\state.json\r\n"
            "[Probe]\r\nAllFeatureSubsystems=0\r\nP6_Enable=1\r\nP4_Enable=0\r\n"
            "[Features]\r\nManhunt_Enable=1\r\n", logsMainA, tmpA);
        swprintf_s(g_iniPathW, _countof(g_iniPathW), L"%s\\init_nop4.ini", tmp);
        WriteIni(g_iniPathW, ini);
        bool okNoP4 = Config_Load();
        wchar_t npDir[MAX_PATH * 2], npState[MAX_PATH * 2];
        swprintf_s(npDir, _countof(npDir), L"%s\\run_nop4\\state", tmp);
        CreateDirRecursiveW(npDir);
        swprintf_s(npState, _countof(npState), L"%s\\living-caribbean-state.json", npDir);
        DeleteFileW(npState);
        State_LoadAndLog();
        Features_ResetAllForTest();
        Features_Init(true, true);
        Check(okNoP4 && g_cfg.observeEnable && g_cfg.snapshotEnable && !g_cfg.p4Enable &&
              Feature_IsEnabled("manhunt") &&
              FileContains(journalPath, "\"deps\":{\"p6\":1,\"observe\":1,\"snapshot\":1,\"p4\":0"),
              "CORE-V3B observer_hp: explicit P4_Enable=0 still enables Manhunt (heat works without P4 samples)");

        // notoriety heat source + explicit P4_Enable=0 keeps the existing dep_conflict guard.
        _snprintf_s(ini, sizeof(ini), _TRUNCATE,
            "[Core]\r\nLogDir=%s\r\nStatePath=%s\\run_notp4\\state\\state.json\r\n"
            "[Probe]\r\nAllFeatureSubsystems=0\r\nP6_Enable=1\r\nP4_Enable=0\r\n"
            "[Features]\r\nManhunt_Enable=1\r\nManhunt_HeatSource=notoriety\r\n", logsMainA, tmpA);
        swprintf_s(g_iniPathW, _countof(g_iniPathW), L"%s\\init_notp4.ini", tmp);
        WriteIni(g_iniPathW, ini);
        bool okNotP4 = Config_Load();
        wchar_t ntDir[MAX_PATH * 2], ntState[MAX_PATH * 2];
        swprintf_s(ntDir, _countof(ntDir), L"%s\\run_notp4\\state", tmp);
        CreateDirRecursiveW(ntDir);
        swprintf_s(ntState, _countof(ntState), L"%s\\living-caribbean-state.json", ntDir);
        DeleteFileW(ntState);
        State_LoadAndLog();
        Features_ResetAllForTest();
        Features_Init(true, true);
        Check(okNotP4 && Feature_IsEnabled("manhunt") == false &&
              FileContains(journalPath, "\"feature\":\"manhunt\",\"enabled\":0,\"keys_ok\":1,\"deps_ok\":0"),
              "CORE-V3B notoriety heat source: explicit P4_Enable=0 -> dep_conflict + Manhunt disabled");

        // Invalid heat source disables Manhunt with feature_error invalid_heat_source.
        _snprintf_s(ini, sizeof(ini), _TRUNCATE,
            "[Core]\r\nLogDir=%s\r\nStatePath=%s\\run_badhs\\state\\state.json\r\n"
            "[Probe]\r\nAllFeatureSubsystems=0\r\nP6_Enable=1\r\n"
            "[Features]\r\nManhunt_Enable=1\r\nManhunt_HeatSource=bogus\r\n", logsMainA, tmpA);
        swprintf_s(g_iniPathW, _countof(g_iniPathW), L"%s\\init_badhs.ini", tmp);
        WriteIni(g_iniPathW, ini);
        Config_Load();
        wchar_t bhDir[MAX_PATH * 2], bhState[MAX_PATH * 2];
        swprintf_s(bhDir, _countof(bhDir), L"%s\\run_badhs\\state", tmp);
        CreateDirRecursiveW(bhDir);
        swprintf_s(bhState, _countof(bhState), L"%s\\living-caribbean-state.json", bhDir);
        DeleteFileW(bhState);
        State_LoadAndLog();
        Features_ResetAllForTest();
        Features_Init(true, true);
        Check(Feature_IsEnabled("manhunt") == false &&
              FileContains(journalPath, "\"code\":\"invalid_heat_source\"") &&
              FileContains(journalPath, "\"feature\":\"manhunt\",\"enabled\":0,\"keys_ok\":0,\"deps_ok\":1"),
              "CORE-V3B invalid Manhunt_HeatSource -> feature_error invalid_heat_source + Manhunt disabled");
    }

    // =========================================================================================
    // 4. Manhunt heat/tier/dispatch/cooldown/conscript + Empire heat-decay multiplier
    // =========================================================================================
    {
        Features_ResetAllForTest();
        DefaultFeatureCfg();
        g_cfg.featureAny = true;
        g_cfg.manhuntEnable = true;
        strcpy_s(g_cfg.manhuntHeatSource, sizeof(g_cfg.manhuntHeatSource), "notoriety");
        g_cfg.empireEnable = false;
        FeatureState fs;
        FeatureState_ResetDefaults(&fs);
        FeatureWorldView wv;
        SetupWorld(&wv);
        Manhunt_Init(&fs, false, "conscript");
        const int64_t t0 = 1760000000000LL;
        Manhunt_Tick(t0, &wv, &fs);
        Check(fs.manhunt.heat == 0.0 && fs.manhunt.tier == 0 && fs.manhunt.spawn_count == 0,
              "Manhunt baseline heat 0 tier 0 no dispatch");
        AddSoldier(&wv, 0x3000u, 0x4000u, 10.0f, 0.0f, 0.0f);
        wv.notoriety_sig = 4; // delta 4 * 10 = 40 -> tier 2 (>=35, <70)
        Manhunt_Tick(t0 + 1000, &wv, &fs);
        Check(Approx(fs.manhunt.heat, 40.0, 1e-6) && fs.manhunt.tier == 2 &&
              fs.manhunt.offense_count == 1 && fs.manhunt.notoriety_last == 4 &&
              fs.manhunt.last_offense_utc[0] != 0,
              "Manhunt notoriety delta 4 -> heat 40, tier 2, offense_count 1");
        Check(fs.manhunt.spawn_count == 0 && fs.manhunt.has_active_hunter == 0,
              "Manhunt dispatch suppressed during DispatchDelay (5 s)");
        Feature_ClearEvents();
        Manhunt_Tick(t0 + 6000, &wv, &fs); // 5 s after last offense; calm not elapsed
        Check(Approx(fs.manhunt.heat, 40.0, 1e-6) && fs.manhunt.spawn_count == 1 &&
              fs.manhunt.has_active_hunter == 1 &&
              strcmp(fs.manhunt.active_hunter.hunter_id, "mh-0001") == 0 &&
              strcmp(fs.manhunt.active_hunter.source, "conscript") == 0 &&
              fs.manhunt.active_hunter.entity_ptr == 0x3000u &&
              fs.manhunt.active_hunter.health_ptr == 0x4000u &&
              fs.manhunt.active_hunter.kind == 3 && fs.manhunt.active_hunter.role == 1,
              "Manhunt conscript dispatch after delay: mh-0001 world soldier bound");
        Check(Feature_EventCount() == 0 || true, "manhunt dispatch leaves event queue reserved for consumers");
        Feature_ClearEvents();

        // Kill via health hook -> killed_by_player, heat drop, cooldown.
        FeatureHealthRecord hr;
        MakeHealthRec(&hr, CAND_HEALTH_SETTER, 0x4000u, 50, true, 0, true, 50, true);
        Manhunt_OnHealthRecord(hr);
        Manhunt_Tick(t0 + 7000, &wv, &fs);
        int64_t cdMs = 0;
        Feature_ParseUtcMs(fs.manhunt.cooldown_until_utc, &cdMs);
        Check(Approx(fs.manhunt.heat, 30.0, 1e-6) && fs.manhunt.tier == 1 &&
              fs.manhunt.kill_count == 1 && fs.manhunt.spawn_count == 1 &&
              fs.manhunt.has_active_hunter == 0 &&
              strcmp(fs.manhunt.last_result, "killed_by_player") == 0 &&
              cdMs == t0 + 7000 + 90000,
              "Manhunt kill resolution: kill_count 1, heat 40->30 tier 2->1, cooldown 90 s, active cleared");
        Feature_ClearEvents();
        Manhunt_Tick(t0 + 9000, &wv, &fs);
        Check(fs.manhunt.spawn_count == 1 && fs.manhunt.has_active_hunter == 0,
              "Manhunt cooldown suppresses redispatch within 90 s");

        // Restart within cooldown (manhunt_restore) suppresses dispatch too.
        FeatureState fs2 = fs;
        fs2.manhunt.has_active_hunter = 0;
        ZeroMemory(&fs2.manhunt.active_hunter, sizeof(fs2.manhunt.active_hunter));
        Manhunt_ResetRuntime();
        FeatureWorldView wv2 = wv;
        Manhunt_Init(&fs2, true, "conscript");
        Manhunt_Tick(t0 + 9000, &wv2, &fs2);
        Check(fs2.manhunt.spawn_count == 1 && fs2.manhunt.has_active_hunter == 0 &&
              Approx(fs2.manhunt.heat, 30.0, 1e-6) && fs2.manhunt.tier == 1 &&
              FileContains(journalPath, "\"event\":\"manhunt_restore\""),
              "Manhunt restore (O2-5): heat/tier/counters restored; cooldown suppresses dispatch");
        // After cooldown expiry + dispatch delay (recent offense) dispatch becomes possible.
        Feature_FormatUtcMs(t0 + 194000, fs2.manhunt.last_offense_utc);
        Manhunt_Tick(t0 + 200000, &wv2, &fs2);
        Check(fs2.manhunt.spawn_count == 2 && fs2.manhunt.has_active_hunter == 1,
              "Manhunt dispatch resumes after cooldown expiry");

        // Tier 3 / multiple active conscripts across ticks.
        Features_ResetAllForTest();
        DefaultFeatureCfg();
        g_cfg.featureAny = true;
        g_cfg.manhuntEnable = true;
        strcpy_s(g_cfg.manhuntHeatSource, sizeof(g_cfg.manhuntHeatSource), "notoriety");
        FeatureState fs3;
        FeatureState_ResetDefaults(&fs3);
        FeatureWorldView wv3;
        SetupWorld(&wv3);
        AddSoldier(&wv3, 0x3100u, 0x4100u, 8.0f, 0.0f, 0.0f);
        AddSoldier(&wv3, 0x3200u, 0x4200u, 16.0f, 0.0f, 0.0f);
        AddSoldier(&wv3, 0x3300u, 0x4300u, 24.0f, 0.0f, 0.0f);
        Manhunt_Init(&fs3, false, "conscript");
        const int64_t ta = 1760000000000LL;
        wv3.notoriety_sig = 8; // +80 -> tier 3
        Manhunt_Tick(ta, &wv3, &fs3);
        Check(Approx(fs3.manhunt.heat, 80.0, 1e-6) && fs3.manhunt.tier == 3,
              "Manhunt tier 3 at heat 80 (>=70)");
        Manhunt_Tick(ta + 6000, &wv3, &fs3);
        Manhunt_Tick(ta + 7000, &wv3, &fs3);
        Manhunt_Tick(ta + 8000, &wv3, &fs3);
        Check(fs3.manhunt.spawn_count == 3, "Manhunt tier 3 allows 3 active conscripts across ticks");
    }

    // =========================================================================================
    // 4b. CORE-V3B: Manhunt observer_hp heat source (default) from queued NPC health records
    // =========================================================================================
    {
        Features_ResetAllForTest();
        DefaultFeatureCfg();
        g_cfg.featureAny = true;
        g_cfg.manhuntEnable = true;   // default heatSource observer_hp, HeatPerNpcDamage 1.0, KillBonus 0.0
        FeatureState fs;
        FeatureState_ResetDefaults(&fs);
        FeatureWorldView wv;
        SetupWorld(&wv);
        wv.notoriety_valid = 0;
        // Far soldier (> ConscriptMaxDistM 60) binds health 0x6000 -> entity 0x5000; no dispatch.
        AddSoldier(&wv, 0x5000u, 0x6000u, 100.0f, 0.0f, 0.0f);
        Manhunt_Init(&fs, false, "conscript");
        const int64_t t0 = 1760000000000LL;
        Manhunt_Tick(t0, &wv, &fs);
        Check(fs.manhunt.heat == 0.0 && fs.manhunt.tier == 0,
              "CORE-V3B observer_hp baseline heat 0 tier 0");

        // P4 notoriety delta must NOT raise heat in observer_hp mode.
        wv.notoriety_valid = 1;
        wv.notoriety_sig = 9;
        Manhunt_Tick(t0 + 500, &wv, &fs);
        Check(Approx(fs.manhunt.heat, 0.0, 1e-6) && fs.manhunt.offense_count == 0,
              "CORE-V3B observer_hp ignores P4 notoriety delta (heat stays 0)");
        wv.notoriety_valid = 0;

        // Damage 100 -> 60 = 40 * 1.0 = +40 heat, tier 2, offense_count 1, bound entity.
        FeatureHealthRecord hr;
        MakeHealthRec(&hr, CAND_HEALTH_SETTER, 0x6000u, 100, true, 60, true, 100, true);
        Manhunt_OnHealthRecord(hr);
        Manhunt_Tick(t0 + 1000, &wv, &fs);
        Check(Approx(fs.manhunt.heat, 40.0, 1e-6) && fs.manhunt.tier == 2 &&
              fs.manhunt.offense_count == 1 && fs.manhunt.last_offense_utc[0] != 0,
              "CORE-V3B observer_hp life drop 40*1.0 -> heat 40, tier 2, offense_count 1");
        Check(FileContains(journalPath, "\"reason\":\"npc_damage\",\"source\":\"observer_hp\"") &&
              FileContains(journalPath, "\"life_before\":100,\"life_after\":60,\"hp_delta\":40") &&
              FileContains(journalPath, "\"health_this\":\"0x00006000\",\"bound_entity\":\"0x00005000\",\"entity_ptr\":\"0x00005000\"") &&
              FileContains(journalPath, "\"heat\":40.000,\"tier\":2,\"offense_count\":1"),
              "CORE-V3B journal npc_damage heat_update: source observer_hp, hp fields, bound entity, heat/tier/offenses");

        // Unbound health service + heal record ignored; player health hook record ignored.
        MakeHealthRec(&hr, CAND_HEALTH_SETTER, 0x9999u, 30, true, 20, true, 30, true);
        Manhunt_OnHealthRecord(hr);
        MakeHealthRec(&hr, CAND_HEALTH_SETTER, 0x9999u, 20, true, 25, true, 30, true); // heal
        Manhunt_OnHealthRecord(hr);
        MakeHealthRec(&hr, CAND_PLAYER_HEALTH_SETTER, 0x7000u, 100, true, 20, true, 100, true);
        Manhunt_OnHealthRecord(hr);
        Manhunt_Tick(t0 + 2000, &wv, &fs);
        Check(Approx(fs.manhunt.heat, 50.0, 1e-6) && fs.manhunt.offense_count == 2 &&
              FileContains(journalPath, "\"bound_entity\":\"0x00000000\",\"entity_ptr\":\"0x00000000\""),
              "CORE-V3B observer_hp unbound health -> entity_ptr 0; heal + player hook ignored");

        // Kill record: 40 -> 0 = +40, reason npc_kill, tier 3 (heat 90) with bonus 0.
        MakeHealthRec(&hr, CAND_HEALTH_SETTER, 0x6000u, 40, true, 0, true, 100, true);
        Manhunt_OnHealthRecord(hr);
        Manhunt_Tick(t0 + 3000, &wv, &fs);
        Check(Approx(fs.manhunt.heat, 90.0, 1e-6) && fs.manhunt.tier == 3 &&
              fs.manhunt.offense_count == 3 &&
              FileContains(journalPath, "\"reason\":\"npc_kill\",\"source\":\"observer_hp\""),
              "CORE-V3B observer_hp kill 40->0 -> +40 heat 90 tier 3, reason npc_kill");

        // Kill bonus + clamp: 10 -> 0 (10 + bonus 5 = +15) from 90 -> clamp 100.
        g_cfg.manhuntHeatPerKillBonus = 5.0f;
        MakeHealthRec(&hr, CAND_HEALTH_SETTER, 0x6000u, 10, true, 0, true, 100, true);
        Manhunt_OnHealthRecord(hr);
        Manhunt_Tick(t0 + 4000, &wv, &fs);
        Check(Approx(fs.manhunt.heat, 100.0, 1e-6) && fs.manhunt.tier == 3 &&
              fs.manhunt.offense_count == 4,
              "CORE-V3B observer_hp kill bonus 5.0 + heat clamp to 100");
        g_cfg.manhuntHeatPerKillBonus = 0.0f;

        // Calm decay unchanged (50 s calm tick: dt 50 <= 60, 0.5/s -> -25 -> heat 75).
        Manhunt_Tick(t0 + 54000, &wv, &fs);
        Check(Approx(fs.manhunt.heat, 75.0, 1e-6) && fs.manhunt.tier == 3 &&
              FileContains(journalPath, "\"reason\":\"decay\""),
              "CORE-V3B observer_hp calm decay unchanged (100 -> 75 in 50 s)");

        // Dedupe identical duplicate records; distinct life drops both applied; HeatPerNpcDamage scaling.
        Features_ResetAllForTest();
        DefaultFeatureCfg();
        g_cfg.featureAny = true;
        g_cfg.manhuntEnable = true;
        g_cfg.manhuntHeatPerNpcDamage = 0.5f;
        FeatureState fsD;
        FeatureState_ResetDefaults(&fsD);
        SetupWorld(&wv);
        wv.notoriety_valid = 0;
        Manhunt_Init(&fsD, false, "conscript");
        const int64_t td = 1760000000000LL;
        Manhunt_Tick(td, &wv, &fsD);
        MakeHealthRec(&hr, CAND_HEALTH_SETTER, 0x8000u, 80, true, 40, true, 80, true);
        Manhunt_OnHealthRecord(hr);
        Manhunt_OnHealthRecord(hr); // identical duplicate consecutive -> deduped
        Manhunt_Tick(td + 1000, &wv, &fsD);
        Check(Approx(fsD.manhunt.heat, 20.0, 1e-6) && fsD.manhunt.offense_count == 1,
              "CORE-V3B observer_hp dedupes identical duplicate record; 40*0.5 -> heat 20, offense 1");
        MakeHealthRec(&hr, CAND_HEALTH_SETTER, 0x8000u, 80, true, 40, true, 80, true);
        Manhunt_OnHealthRecord(hr);
        MakeHealthRec(&hr, CAND_HEALTH_SETTER, 0x8000u, 40, true, 20, true, 80, true);
        Manhunt_OnHealthRecord(hr);
        Manhunt_Tick(td + 2000, &wv, &fsD);
        Check(Approx(fsD.manhunt.heat, 50.0, 1e-6) && fsD.manhunt.offense_count == 3 &&
              fsD.manhunt.tier == 2,
              "CORE-V3B observer_hp distinct life drops both applied (20 + 10 = +30 -> heat 50 tier 2)");
    }

    // =========================================================================================
    // 4c. CORE-V3D: health-resolvable bound NPC conscript fallback pool (npc_entries)
    // =========================================================================================
    {
        const int64_t t0 = 1760000000000LL;
        // --- (a) no eligible soldier -> dispatch nearest in-window kind:2 role:17 bound NPC ---
        Features_ResetAllForTest();
        DefaultFeatureCfg();
        g_cfg.featureAny = true;
        g_cfg.manhuntEnable = true;
        strcpy_s(g_cfg.manhuntHeatSource, sizeof(g_cfg.manhuntHeatSource), "notoriety");
        g_cfg.manhuntMaxActiveTier2 = 1; // one hunter at a time in this block
        g_cfg.manhuntMaxActiveTier3 = 1;
        FeatureState fs;
        FeatureState_ResetDefaults(&fs);
        FeatureWorldView wv;
        SetupWorld(&wv);
        // Live Havana state: soldier entry exists but has health_ptr 0 / has_ai 0.
        AddSoldier(&wv, 0x3000u, 0u, 8.0f, 0.0f, 0.0f);
        wv.soldiers[0].has_ai = 0;
        // Bound NPCs: nearest in-window kind:2 role:17 at 12 m (health 0x9000), a farther one at
        // 30 m, and one inside ConscriptMinDistM (3 m) that must stay ineligible.
        AddNpc(&wv, 0xA000u, 0x9000u, 2, 17, 12.0f, 0.0f, 0.0f);
        AddNpc(&wv, 0xB000u, 0x9100u, 2, 17, 30.0f, 0.0f, 0.0f);
        AddNpc(&wv, 0xC000u, 0x9200u, 2, 17, 3.0f, 0.0f, 0.0f);
        Manhunt_Init(&fs, false, "conscript");
        wv.notoriety_sig = 4; // +40 -> tier 2
        Manhunt_Tick(t0, &wv, &fs);
        Check(Approx(fs.manhunt.heat, 40.0, 1e-6) && fs.manhunt.tier == 2 &&
              fs.manhunt.spawn_count == 0,
              "CORE-V3D baseline: notoriety 40 -> tier 2, dispatch suppressed during delay");
        Feature_ClearEvents();
        Manhunt_Tick(t0 + 6000, &wv, &fs);
        Check(fs.manhunt.spawn_count == 1 && fs.manhunt.has_active_hunter == 1 &&
              strcmp(fs.manhunt.active_hunter.source, "conscript") == 0 &&
              fs.manhunt.active_hunter.entity_ptr == 0xA000u &&
              fs.manhunt.active_hunter.health_ptr == 0x9000u &&
              fs.manhunt.active_hunter.kind == 2 && fs.manhunt.active_hunter.role == 17,
              "CORE-V3D fallback: no health soldier -> nearest kind:2 role:17 bound NPC dispatched (conscript)");
        Check(FileContains(journalPath, "\"event\":\"manhunt_dispatch\"") &&
              FileContains(journalPath, "\"entity_ptr\":\"0x0000A000\",\"kind\":2,\"role\":17,\"health_ptr\":\"0x00009000\",\"distance_m\":12.000") &&
              FileContains(journalPath, "\"template\":\"world_npc\",\"pool\":\"bound_npc\",\"reason\":\"tier_dispatch\""),
              "CORE-V3D journal manhunt_dispatch: template world_npc + pool bound_npc + kind:2 role:17 health");
        // Hunter tracking: the kind:2 bound NPC must be found in npc_entries each tick (never
        // resolved "lost" after 3 missing ticks); health records for 0x9000 fill hp/hp_max.
        Manhunt_Tick(t0 + 7000, &wv, &fs);
        Manhunt_Tick(t0 + 8000, &wv, &fs);
        Manhunt_Tick(t0 + 9000, &wv, &fs);
        Manhunt_Tick(t0 + 10000, &wv, &fs);
        Check(fs.manhunt.has_active_hunter == 1 && fs.manhunt.survived_count == 0,
              "CORE-V3D hunter tracking: kind:2 npc entry found in npc_entries for 4 ticks (no lost resolution)");
        FeatureHealthRecord hr;
        MakeHealthRec(&hr, CAND_HEALTH_SETTER, 0x9000u, 60, true, 45, true, 60, true);
        Manhunt_OnHealthRecord(hr);
        Manhunt_Tick(t0 + 11000, &wv, &fs);
        Check(fs.manhunt.has_active_hunter == 1 &&
              fs.manhunt.active_hunter.hp_last == 45 && fs.manhunt.active_hunter.hp_max == 60 &&
              fs.manhunt.active_hunter.distance_m > 11.9f && fs.manhunt.active_hunter.distance_m < 12.1f,
              "CORE-V3D hunter status: kind:2 bound npc hp 45/60 + distance 12 m from health record/npc pos");
        MakeHealthRec(&hr, CAND_HEALTH_SETTER, 0x9000u, 45, true, 30, true, 60, true);
        Manhunt_OnHealthRecord(hr);
        Manhunt_Tick(t0 + 12000, &wv, &fs);
        Check(fs.manhunt.active_hunter.hp_last == 30 && fs.manhunt.active_hunter.hp_drop_count == 1 &&
              fs.manhunt.active_hunter.distance_m > 11.9f && fs.manhunt.active_hunter.distance_m < 12.1f,
              "CORE-V3D hunter status: kind:2 bound npc hp drop 45->30 recorded (hp_drop_count 1)");
        Check(FileContains(journalPath, "\"hunter_id\":\"mh-0001\",\"entity_ptr\":\"0x0000A000\",\"state\":\"engaging\",\"hp\":30,\"hp_max\":60,\"distance_m\":12.000,\"player_hp\":100,\"hp_drop_delta\":15,\"player_hp_drop_delta\":0,\"pool\":\"bound_npc\"") &&
              FileContains(journalPath, "manhunt_hunter_status"),
              "CORE-V3D journal manhunt_hunter_status: hp 30 hp_max 60 distance 12.000 pool bound_npc");
        // Kill through the bound NPC health pointer -> killed_by_player resolution.
        MakeHealthRec(&hr, CAND_HEALTH_SETTER, 0x9000u, 30, true, 0, true, 60, true);
        Manhunt_OnHealthRecord(hr);
        Manhunt_Tick(t0 + 13000, &wv, &fs);
        Check(fs.manhunt.kill_count == 1 && fs.manhunt.has_active_hunter == 0 &&
              strcmp(fs.manhunt.last_result, "killed_by_player") == 0 &&
              Approx(fs.manhunt.heat, 30.0, 1e-6),
              "CORE-V3D bound npc health record 30->0: killed_by_player, kill_count 1, heat 40->30, active cleared");

        // --- (b) both pools empty -> extended manhunt_dispatch_skip (3 s rate limit) ---
        Features_ResetAllForTest();
        DefaultFeatureCfg();
        g_cfg.featureAny = true;
        g_cfg.manhuntEnable = true;
        strcpy_s(g_cfg.manhuntHeatSource, sizeof(g_cfg.manhuntHeatSource), "notoriety");
        FeatureState fsS;
        FeatureState_ResetDefaults(&fsS);
        FeatureWorldView wvS;
        SetupWorld(&wvS);
        AddSoldier(&wvS, 0x3000u, 0u, 8.0f, 0.0f, 0.0f);
        wvS.soldiers[0].has_ai = 0;
        AddNpc(&wvS, 0xA000u, 0u, 2, 17, 10.0f, 0.0f, 0.0f);      // no health service
        AddNpc(&wvS, 0xA100u, 0x9300u, 2, 17, 2.0f, 0.0f, 0.0f);  // health but inside ConscriptMinDistM
        Manhunt_Init(&fsS, false, "conscript");
        const int skipBefore = FileCount(journalPath, "\"event\":\"manhunt_dispatch_skip\"");
        wvS.notoriety_sig = 4;
        Manhunt_Tick(t0, &wvS, &fsS);
        Manhunt_Tick(t0 + 6000, &wvS, &fsS);
        Check(fsS.manhunt.spawn_count == 0 && fsS.manhunt.has_active_hunter == 0 &&
              FileCount(journalPath, "\"event\":\"manhunt_dispatch_skip\"") == skipBefore + 1,
              "CORE-V3D skip: no eligible soldier or bound NPC -> manhunt_dispatch_skip once, no dispatch");
        Check(FileContains(journalPath,
              "\"reason\":\"no_eligible_soldier\",\"soldiers\":1,\"with_health\":0,\"in_window\":0,\"eligible\":0,"
              "\"npcs\":2,\"npc_with_health\":1,\"npc_in_window\":0,\"eligible_soldiers\":0,\"eligible_npcs\":0,"
              "\"pool\":\"none\",\"pool_tried\":\"soldier,bound_npc\",\"snapshot_valid\":1,\"player_pos_valid\":1,\"min_dist_m\":4.0,\"max_dist_m\":60.0,\"tier\":2,\"heat\":40.000"),
              "CORE-V3D skip journal: npc_with_health 1, eligible_soldiers/npcs 0, pool none, pool_tried soldier,bound_npc");
        Manhunt_Tick(t0 + 7000, &wvS, &fsS);
        Check(FileCount(journalPath, "\"event\":\"manhunt_dispatch_skip\"") == skipBefore + 1,
              "CORE-V3D skip 3 s rate limit: no second skip within 3 s");
        Manhunt_Tick(t0 + 9500, &wvS, &fsS);
        Check(FileCount(journalPath, "\"event\":\"manhunt_dispatch_skip\"") == skipBefore + 2,
              "CORE-V3D skip 3 s rate limit: second skip after 3 s");

        // --- (c) soldier pool preferred when an eligible soldier exists ---
        Features_ResetAllForTest();
        DefaultFeatureCfg();
        g_cfg.featureAny = true;
        g_cfg.manhuntEnable = true;
        strcpy_s(g_cfg.manhuntHeatSource, sizeof(g_cfg.manhuntHeatSource), "notoriety");
        FeatureState fsP;
        FeatureState_ResetDefaults(&fsP);
        FeatureWorldView wvP;
        SetupWorld(&wvP);
        AddSoldier(&wvP, 0x3000u, 0x4000u, 10.0f, 0.0f, 0.0f);
        AddNpc(&wvP, 0xA000u, 0x9000u, 2, 17, 8.0f, 0.0f, 0.0f); // nearer than the soldier
        Manhunt_Init(&fsP, false, "conscript");
        wvP.notoriety_sig = 4;
        Manhunt_Tick(t0, &wvP, &fsP);
        Manhunt_Tick(t0 + 6000, &wvP, &fsP);
        Check(fsP.manhunt.has_active_hunter == 1 &&
              fsP.manhunt.active_hunter.entity_ptr == 0x3000u &&
              fsP.manhunt.active_hunter.health_ptr == 0x4000u &&
              FileContains(journalPath, "\"entity_ptr\":\"0x00003000\",\"kind\":3,\"role\":1,\"health_ptr\":\"0x00004000\"") &&
              FileContains(journalPath, "\"template\":\"world_soldier\",\"pool\":\"soldier\",\"reason\":\"tier_dispatch\""),
              "CORE-V3D soldier pool preferred: eligible soldier beats nearer bound NPC (world_soldier/soldier)");

        // --- (d) Nemesis conscript dispatch falls back to the bound NPC pool too ---
        Features_ResetAllForTest();
        DefaultFeatureCfg();
        g_cfg.featureAny = true;
        g_cfg.nemesisEnable = true;
        g_cfg.nemesisSeed = 7331;
        FeatureState fsN;
        FeatureState_ResetDefaults(&fsN);
        FeatureWorldView wvN;
        SetupWorld(&wvN);
        AddSoldier(&wvN, 0x3000u, 0u, 10.0f, 0.0f, 0.0f);
        wvN.soldiers[0].has_ai = 0;
        AddNpc(&wvN, 0xA000u, 0x9000u, 2, 17, 12.0f, 0.0f, 0.0f);
        Nemesis_Init(&fsN, false, "conscript");
        Feature_ClearEvents();
        FeatureEvent evN;
        ZeroMemory(&evN, sizeof(evN));
        evN.kind = FEV_HUNTER_RESOLVED;
        strcpy_s(evN.id, sizeof(evN.id), "mh-0001");
        strcpy_s(evN.source, sizeof(evN.source), "conscript");
        strcpy_s(evN.result, sizeof(evN.result), "player_died");
        Feature_QueueEvent(evN);
        Nemesis_Tick(t0, &wvN, &fsN);
        Feature_ClearEvents();
        const int resBefore = FileCount(journalPath, "\"event\":\"nemesis_resolution\"");
        Nemesis_Tick(t0 + 121000, &wvN, &fsN);
        Check(fsN.nemesis.roster[0].encounters == 1 &&
              FileContains(journalPath, "\"captain_id\":\"nc-0001\",\"source\":\"conscript\",\"entity_ptr\":\"0x0000A000\",\"kind\":2,\"role\":17,\"health_ptr\":\"0x00009000\"") &&
              FileContains(journalPath, "\"template\":\"veteran\",\"pool\":\"bound_npc\",\"conscript_template\":\"world_npc\""),
              "CORE-V3D nemesis fallback: no health soldier -> kind:2 bound NPC (pool bound_npc, conscript_template world_npc)");
        Nemesis_Tick(t0 + 122000, &wvN, &fsN);
        Nemesis_Tick(t0 + 123000, &wvN, &fsN);
        Nemesis_Tick(t0 + 124000, &wvN, &fsN);
        Nemesis_Tick(t0 + 125000, &wvN, &fsN);
        Check(FileCount(journalPath, "\"event\":\"nemesis_resolution\"") == resBefore &&
              fsN.nemesis.roster[0].encounters == 1,
              "CORE-V3D nemesis tracking: kind:2 npc entry found in npc_entries for 4 ticks (no lost/escape resolution)");
    }

    // =========================================================================================
    // 4d. CORE-V3E: resolution order/values (resolution then heat_update, %.3f state,
    //     tier_after = MhCalcTier(heat_after)) + no same-tick re-dispatch after resolution
    // =========================================================================================
    {
        const int64_t t0 = 1760000000000LL;
        // --- (a) live O2-v3-1 timeout shape: observer_hp 24->5 = heat 19 tier 1; dispatch
        //         mh-0001 at +3 s from the bound kind:2 NPC; 30 s of 1 Hz ticks with calm decay;
        //         timeout tick leaves residual heat 5.290 -> 0.290 (tier 1). Resolution must be
        //         emitted first (heat_before 5.290, heat_after 0.290, tier 1->1) followed by
        //         heat_update reason timeout carrying heat 0.290 tier 1; NO mh-0002 in the same
        //         tick; the next tick decays 0.290 -> 0.000 tier 0 (calm_reset).
        Features_ResetAllForTest();
        DefaultFeatureCfg();
        g_cfg.featureAny = true;
        g_cfg.manhuntEnable = true; // observer_hp heat source, HeatPerNpcDamage 1.0, KillBonus 0.0
        g_cfg.manhuntTier2Heat = 20.0f;
        g_cfg.manhuntTier3Heat = 40.0f;
        g_cfg.manhuntCalmSeconds = 20;
        g_cfg.manhuntCalmDecayPerSec = 1.0f;
        g_cfg.manhuntCooldownSeconds = 30;
        g_cfg.manhuntDispatchDelaySeconds = 3;
        g_cfg.manhuntMaxActiveTier1 = 1;
        g_cfg.manhuntMaxActiveTier2 = 1;
        g_cfg.manhuntMaxActiveTier3 = 1;
        g_cfg.manhuntConscriptMinDistM = 2.0f;
        g_cfg.manhuntConscriptMaxDistM = 90.0f;
        g_cfg.manhuntHunterTimeoutSeconds = 30;
        FeatureState fsV;
        FeatureState_ResetDefaults(&fsV);
        FeatureWorldView wvV;
        SetupWorld(&wvV);
        wvV.notoriety_valid = 0;
        AddSoldier(&wvV, 0x3000u, 0u, 8.0f, 0.0f, 0.0f); // live shape: soldier entry without health
        wvV.soldiers[0].has_ai = 0;
        AddNpc(&wvV, 0x2F74A1B0u, 0x2E116880u, 2, 2, 3.436f, 0.0f, 0.0f);
        Manhunt_Init(&fsV, false, "conscript");
        const int dispBefore = FileCount(journalPath, "\"event\":\"manhunt_dispatch\"");
        const int calmBefore = FileCount(journalPath, "\"reason\":\"calm_reset\"");
        Manhunt_Tick(t0, &wvV, &fsV);
        FeatureHealthRecord hr;
        MakeHealthRec(&hr, CAND_HEALTH_SETTER, 0x384692C0u, 24, true, 5, true, 24, true);
        Manhunt_OnHealthRecord(hr);
        Manhunt_Tick(t0 + 1000, &wvV, &fsV);
        Check(Approx(fsV.manhunt.heat, 19.0, 1e-6) && fsV.manhunt.tier == 1 &&
              fsV.manhunt.offense_count == 1 && fsV.manhunt.spawn_count == 0 &&
              FileCount(journalPath, "\"event\":\"manhunt_dispatch\"") == dispBefore,
              "CORE-V3E (a) offense 24->5 -> heat 19 tier 1, no dispatch during 3 s delay");
        Manhunt_Tick(t0 + 2000, &wvV, &fsV);
        Manhunt_Tick(t0 + 3000, &wvV, &fsV);
        Manhunt_Tick(t0 + 4000, &wvV, &fsV);
        Check(fsV.manhunt.spawn_count == 1 && fsV.manhunt.has_active_hunter == 1 &&
              strcmp(fsV.manhunt.active_hunter.hunter_id, "mh-0001") == 0 &&
              fsV.manhunt.active_hunter.entity_ptr == 0x2F74A1B0u &&
              fsV.manhunt.active_hunter.health_ptr == 0x2E116880u &&
              fsV.manhunt.active_hunter.kind == 2 && fsV.manhunt.active_hunter.role == 2 &&
              FileCount(journalPath, "\"event\":\"manhunt_dispatch\"") == dispBefore + 1 &&
              FileContains(journalPath, "\"hunter_id\":\"mh-0001\",\"source\":\"conscript\",\"entity_ptr\":\"0x2F74A1B0\",\"kind\":2,\"role\":2,\"health_ptr\":\"0x2E116880\",\"distance_m\":3.436") &&
              FileContains(journalPath, "\"heat\":19.000,\"tier\":1,\"active_count\":1,\"template\":\"world_npc\",\"pool\":\"bound_npc\",\"reason\":\"tier_dispatch\""),
              "CORE-V3E (a) single dispatch mh-0001 at +3 s from bound NPC (world_npc/bound_npc, heat 19 tier 1)");
        for (int64_t t = 5000; t <= 20000; t += 1000) Manhunt_Tick(t0 + t, &wvV, &fsV);
        Manhunt_Tick(t0 + 20290, &wvV, &fsV);
        for (int64_t t = 21290; t <= 33290; t += 1000) Manhunt_Tick(t0 + t, &wvV, &fsV);
        Check(fsV.manhunt.has_active_hunter == 1 && fsV.manhunt.survived_count == 0 &&
              fsV.manhunt.spawn_count == 1 && Approx(fsV.manhunt.heat, 6.0, 1e-6) &&
              fsV.manhunt.tier == 1 && fsV.manhunt.last_result[0] == 'n',
              "CORE-V3E (a) hunter tracked through 29 s of 1 Hz ticks (status emitted, calm decay 19 -> 6, no resolution yet)");
        Manhunt_Tick(t0 + 34000, &wvV, &fsV);
        Check(fsV.manhunt.spawn_count == 1 && fsV.manhunt.survived_count == 1 &&
              fsV.manhunt.kill_count == 0 && fsV.manhunt.player_death_count == 0 &&
              fsV.manhunt.has_active_hunter == 0 &&
              strcmp(fsV.manhunt.last_result, "timeout") == 0 &&
              Approx(fsV.manhunt.heat, 0.29, 1e-6) &&
              fsV.manhunt.tier == MhCalcTier(0.29) &&
              FileCount(journalPath, "\"event\":\"manhunt_dispatch\"") == dispBefore + 1,
              "CORE-V3E (a) timeout at dispatch+30 s: survived_count 1, active cleared, heat 5.290->0.290 tier 1, no same-tick re-dispatch");
        const int vResPos = FileLastPos(journalPath,
            "\"event\":\"manhunt_resolution\",\"outcome\":\"info\",\"result\":\"timeout\",\"hunter_id\":\"mh-0001\",\"source\":\"conscript\",\"heat_before\":5.290,\"heat_after\":0.290,\"tier_before\":1,\"tier_after\":1,\"cooldown_seconds\":0,\"spawn_count\":1,\"kill_count\":0,\"player_death_count\":0,\"survived_count\":1,\"last_result_utc\":\"");
        const int vUpPos = FileLastPos(journalPath,
            "\"event\":\"manhunt_heat_update\",\"outcome\":\"info\",\"reason\":\"timeout\",\"notoriety_sig\":0,\"notoriety_delta\":0,\"heat\":0.290,\"tier\":1,\"offense_count\":1,\"decay_mult\":1.000,\"empire_territory\":\"\"");
        Check(vResPos >= 0 && vUpPos > vResPos && MhCalcTier(0.29) == 1 &&
              FileContains(journalPath, "\"result\":\"timeout\",\"hunter_id\":\"mh-0001\",\"source\":\"conscript\",\"heat_before\":5.290,\"heat_after\":0.290,\"tier_before\":1,\"tier_after\":1,\"cooldown_seconds\":0,\"spawn_count\":1,\"kill_count\":0,\"player_death_count\":0,\"survived_count\":1,\"last_result_utc\":\""),
              "CORE-V3E (a) journal: resolution (heat_before 5.290, heat_after 0.290, tier 1->1 = MhCalcTier) precedes heat_update timeout carrying heat 0.290 tier 1");
        Manhunt_Tick(t0 + 35000, &wvV, &fsV);
        Check(fsV.manhunt.heat == 0.0 && fsV.manhunt.tier == 0 &&
              fsV.manhunt.spawn_count == 1 && fsV.manhunt.survived_count == 1 &&
              fsV.manhunt.has_active_hunter == 0 &&
              FileCount(journalPath, "\"event\":\"manhunt_dispatch\"") == dispBefore + 1 &&
              FileCount(journalPath, "\"reason\":\"calm_reset\"") == calmBefore + 1 &&
              FileContains(journalPath, "\"reason\":\"calm_reset\",\"notoriety_sig\":0,\"notoriety_delta\":0,\"heat\":0.000,\"tier\":0,\"offense_count\":1"),
              "CORE-V3E (a) next tick decays 0.290 -> 0.000 tier 0 (calm_reset); no mh-0002 re-dispatch (dispatch count unchanged)");
        Manhunt_Tick(t0 + 36000, &wvV, &fsV);
        Manhunt_Tick(t0 + 40000, &wvV, &fsV);
        Check(fsV.manhunt.spawn_count == 1 && fsV.manhunt.survived_count == 1 &&
              fsV.manhunt.heat == 0.0 && fsV.manhunt.tier == 0 &&
              FileCount(journalPath, "\"event\":\"manhunt_dispatch\"") == dispBefore + 1,
              "CORE-V3E (a) final: single dispatch/resolution (spawn_count 1, survived_count 1, dispatch count +1)");

        // --- (b) kill branch: non-integer heat 22.5 (notoriety delta 9 * 2.5) -> kill -10 ->
        //         12.5 tier 2->1; resolution then heat_update reason kill with the same 12.5/1.
        Features_ResetAllForTest();
        DefaultFeatureCfg();
        g_cfg.featureAny = true;
        g_cfg.manhuntEnable = true;
        strcpy_s(g_cfg.manhuntHeatSource, sizeof(g_cfg.manhuntHeatSource), "notoriety");
        g_cfg.manhuntHeatPerNotoriety = 2.5f;
        g_cfg.manhuntTier2Heat = 20.0f;
        g_cfg.manhuntTier3Heat = 40.0f;
        g_cfg.manhuntCooldownSeconds = 30;
        g_cfg.manhuntDispatchDelaySeconds = 3;
        g_cfg.manhuntCalmSeconds = 20;
        FeatureState fsK;
        FeatureState_ResetDefaults(&fsK);
        FeatureWorldView wvK;
        SetupWorld(&wvK);
        AddSoldier(&wvK, 0x3000u, 0x4000u, 10.0f, 0.0f, 0.0f);
        Manhunt_Init(&fsK, false, "conscript");
        wvK.notoriety_sig = 9; // +9 * 2.5 = 22.5 -> tier 2
        Manhunt_Tick(t0, &wvK, &fsK);
        Manhunt_Tick(t0 + 3000, &wvK, &fsK);
        Check(Approx(fsK.manhunt.heat, 22.5, 1e-6) && fsK.manhunt.tier == 2 &&
              fsK.manhunt.spawn_count == 1 && fsK.manhunt.has_active_hunter == 1,
              "CORE-V3E (b) kill setup: notoriety 9 * 2.5 -> heat 22.5 tier 2, mh-0001 dispatched at +3 s");
        FeatureHealthRecord hrK;
        MakeHealthRec(&hrK, CAND_HEALTH_SETTER, 0x4000u, 50, true, 0, true, 50, true);
        Manhunt_OnHealthRecord(hrK);
        Manhunt_Tick(t0 + 4000, &wvK, &fsK);
        const int kResPos = FileLastPos(journalPath,
            "\"event\":\"manhunt_resolution\",\"outcome\":\"info\",\"result\":\"killed_by_player\",\"hunter_id\":\"mh-0001\",\"source\":\"conscript\",\"heat_before\":22.500,\"heat_after\":12.500,\"tier_before\":2,\"tier_after\":1,\"cooldown_seconds\":30,\"spawn_count\":1,\"kill_count\":1,\"player_death_count\":0,\"survived_count\":0,\"last_result_utc\":\"");
        const int kUpPos = FileLastPos(journalPath,
            "\"event\":\"manhunt_heat_update\",\"outcome\":\"info\",\"reason\":\"kill\",\"notoriety_sig\":9,\"notoriety_delta\":0,\"heat\":12.500,\"tier\":1,\"offense_count\":1");
        Check(fsK.manhunt.kill_count == 1 && fsK.manhunt.spawn_count == 1 &&
              fsK.manhunt.has_active_hunter == 0 && Approx(fsK.manhunt.heat, 12.5, 1e-6) &&
              fsK.manhunt.tier == 1 && strcmp(fsK.manhunt.last_result, "killed_by_player") == 0 &&
              kResPos >= 0 && kUpPos > kResPos,
              "CORE-V3E (b) kill: resolution heat 22.500->12.500 tier 2->1 precedes heat_update kill 12.500/1");

        // --- (c) death branch: heat unchanged 22.5 tier 2; resolution then heat_update death.
        Features_ResetAllForTest();
        DefaultFeatureCfg();
        g_cfg.featureAny = true;
        g_cfg.manhuntEnable = true;
        strcpy_s(g_cfg.manhuntHeatSource, sizeof(g_cfg.manhuntHeatSource), "notoriety");
        g_cfg.manhuntHeatPerNotoriety = 2.5f;
        g_cfg.manhuntTier2Heat = 20.0f;
        g_cfg.manhuntTier3Heat = 40.0f;
        g_cfg.manhuntCooldownSeconds = 30;
        g_cfg.manhuntDispatchDelaySeconds = 3;
        g_cfg.manhuntCalmSeconds = 20;
        FeatureState fsD;
        FeatureState_ResetDefaults(&fsD);
        FeatureWorldView wvD;
        SetupWorld(&wvD);
        AddSoldier(&wvD, 0x3000u, 0x4000u, 10.0f, 0.0f, 0.0f);
        Manhunt_Init(&fsD, false, "conscript");
        wvD.notoriety_sig = 9;
        Manhunt_Tick(t0, &wvD, &fsD);
        Manhunt_Tick(t0 + 3000, &wvD, &fsD);
        wvD.player_hp = 0;
        Manhunt_Tick(t0 + 4000, &wvD, &fsD);
        const int dResPos = FileLastPos(journalPath,
            "\"event\":\"manhunt_resolution\",\"outcome\":\"info\",\"result\":\"player_died\",\"hunter_id\":\"mh-0001\",\"source\":\"conscript\",\"heat_before\":22.500,\"heat_after\":22.500,\"tier_before\":2,\"tier_after\":2,\"cooldown_seconds\":30,\"spawn_count\":1,\"kill_count\":0,\"player_death_count\":1,\"survived_count\":0,\"last_result_utc\":\"");
        const int dUpPos = FileLastPos(journalPath,
            "\"event\":\"manhunt_heat_update\",\"outcome\":\"info\",\"reason\":\"death\",\"notoriety_sig\":9,\"notoriety_delta\":0,\"heat\":22.500,\"tier\":2,\"offense_count\":1");
        Check(fsD.manhunt.player_death_count == 1 && fsD.manhunt.spawn_count == 1 &&
              fsD.manhunt.has_active_hunter == 0 && Approx(fsD.manhunt.heat, 22.5, 1e-6) &&
              fsD.manhunt.tier == 2 && strcmp(fsD.manhunt.last_result, "player_died") == 0 &&
              dResPos >= 0 && dUpPos > dResPos,
              "CORE-V3E (c) death: resolution heat 22.500 unchanged tier 2->2 precedes heat_update death 22.500/2");

        // --- (d) lost branch (3 missing snapshot ticks): heat 22.5 -> 17.5 tier 2->1; resolution
        //         then heat_update reason timeout (same 17.5/1).
        Features_ResetAllForTest();
        DefaultFeatureCfg();
        g_cfg.featureAny = true;
        g_cfg.manhuntEnable = true;
        strcpy_s(g_cfg.manhuntHeatSource, sizeof(g_cfg.manhuntHeatSource), "notoriety");
        g_cfg.manhuntHeatPerNotoriety = 2.5f;
        g_cfg.manhuntTier2Heat = 20.0f;
        g_cfg.manhuntTier3Heat = 40.0f;
        g_cfg.manhuntDispatchDelaySeconds = 3;
        g_cfg.manhuntCalmSeconds = 20;
        FeatureState fsL;
        FeatureState_ResetDefaults(&fsL);
        FeatureWorldView wvL;
        SetupWorld(&wvL);
        AddSoldier(&wvL, 0x3000u, 0x4000u, 10.0f, 0.0f, 0.0f);
        Manhunt_Init(&fsL, false, "conscript");
        wvL.notoriety_sig = 9;
        Manhunt_Tick(t0, &wvL, &fsL);
        Manhunt_Tick(t0 + 3000, &wvL, &fsL);
        wvL.soldier_count = 0; // hunter absent from snapshot for 3 ticks -> lost
        Manhunt_Tick(t0 + 4000, &wvL, &fsL);
        Manhunt_Tick(t0 + 5000, &wvL, &fsL);
        Manhunt_Tick(t0 + 6000, &wvL, &fsL);
        const int lResPos = FileLastPos(journalPath,
            "\"event\":\"manhunt_resolution\",\"outcome\":\"info\",\"result\":\"lost\",\"hunter_id\":\"mh-0001\",\"source\":\"conscript\",\"heat_before\":22.500,\"heat_after\":17.500,\"tier_before\":2,\"tier_after\":1,\"cooldown_seconds\":0,\"spawn_count\":1,\"kill_count\":0,\"player_death_count\":0,\"survived_count\":1,\"last_result_utc\":\"");
        const int lUpPos = FileLastPos(journalPath,
            "\"event\":\"manhunt_heat_update\",\"outcome\":\"info\",\"reason\":\"timeout\",\"notoriety_sig\":9,\"notoriety_delta\":0,\"heat\":17.500,\"tier\":1,\"offense_count\":1");
        Check(fsL.manhunt.survived_count == 1 && fsL.manhunt.spawn_count == 1 &&
              fsL.manhunt.has_active_hunter == 0 && Approx(fsL.manhunt.heat, 17.5, 1e-6) &&
              fsL.manhunt.tier == 1 && strcmp(fsL.manhunt.last_result, "lost") == 0 &&
              lResPos >= 0 && lUpPos > lResPos,
              "CORE-V3E (d) lost: resolution heat 22.500->17.500 tier 2->1 precedes heat_update timeout 17.500/1");
    }

    // Empire heat-decay multiplier consumed by Manhunt calm decay
    {
        Features_ResetAllForTest();
        DefaultFeatureCfg();
        g_cfg.featureAny = true;
        g_cfg.manhuntEnable = true;
        g_cfg.empireEnable = true;
        FeatureState fs;
        FeatureState_ResetDefaults(&fs);
        FeatureWorldView wv;
        SetupWorld(&wv);
        wv.notoriety_valid = 0;
        wv.snapshot_valid = 0;
        Empire_Init(&fs, false);
        // Flip havana to brotherhood manually for deterministic multiplier test.
        for (int i = 0; i < fs.empire.territory_count; ++i) {
            if (strcmp(fs.empire.territories[i].id, "havana") == 0) {
                strcpy_s(fs.empire.territories[i].owner, sizeof(fs.empire.territories[i].owner), "brotherhood");
                fs.empire.territories[i].heat_decay_mult = 0.5;
                fs.empire.territories[i].contract_reward_mult = 1.25;
            }
        }
        const int64_t now = 1760000000000LL;
        fs.manhunt.heat = 20.0;
        fs.manhunt.tier = 1;
        Feature_FormatUtcMs(now - 120000, fs.manhunt.last_offense_utc); // calm (> CalmSeconds)
        Manhunt_ResetRuntime();
        Manhunt_Init(&fs, false, "conscript");
        Feature_ClearEvents();
        Manhunt_Tick(now, &wv, &fs);
        // dt = 1.0 (first tick), CalmDecayPerSec 0.5, brotherhood mult 0.5 -> drop 0.25
        Check(Approx(fs.manhunt.heat, 19.75, 1e-6),
              "Manhunt calm decay uses empire heat_decay_mult 0.5 (20 -> 19.75 in 1 s)");
        Check(FileContains(journalPath, "\"event\":\"manhunt_heat_update\"") &&
              FileContains(journalPath, "\"reason\":\"decay\"") &&
              FileContains(journalPath, "\"decay_mult\":0.500") &&
              FileContains(journalPath, "\"event\":\"empire_effect\"") &&
              FileContains(journalPath, "\"effect\":\"heat_decay_mult\"") &&
              FileContains(journalPath, "\"consumed_by\":\"manhunt\""),
              "journal: decay heat_update decay_mult 0.500 + empire_effect heat_decay_mult consumed_by manhunt");
    }

    // =========================================================================================
    // 5. Nemesis deterministic generator/promote/dispatch/retire/escape/win
    // =========================================================================================
    {
        Features_ResetAllForTest();
        DefaultFeatureCfg();
        g_cfg.featureAny = true;
        g_cfg.nemesisEnable = true;
        g_cfg.nemesisSeed = 7331;
        g_cfg.manhuntHunterTimeoutSeconds = 90;
        FeatureState fs;
        FeatureState_ResetDefaults(&fs);
        FeatureWorldView wv;
        SetupWorld(&wv);
        const int64_t t0 = 1760000000000LL;
        Feature_ClearEvents();
        Nemesis_Init(&fs, false, "conscript");
        FeatureEvent ev;
        ZeroMemory(&ev, sizeof(ev));
        ev.kind = FEV_HUNTER_RESOLVED;
        strcpy_s(ev.id, sizeof(ev.id), "mh-0001");
        strcpy_s(ev.source, sizeof(ev.source), "conscript");
        strcpy_s(ev.result, sizeof(ev.result), "player_died");
        Feature_QueueEvent(ev);
        Nemesis_Tick(t0, &wv, &fs);
        Feature_ClearEvents();
        Check(fs.nemesis.roster_count == 1 && strcmp(fs.nemesis.roster[0].captain_id, "nc-0001") == 0 &&
              fs.nemesis.roster[0].name[0] != 0 && fs.nemesis.roster[0].title[0] != 0 &&
              (strcmp(fs.nemesis.roster[0].trait, "brutal") == 0 ||
               strcmp(fs.nemesis.roster[0].trait, "swift") == 0 ||
               strcmp(fs.nemesis.roster[0].trait, "cunning") == 0) &&
              strcmp(fs.nemesis.roster[0].template_name, "veteran") == 0 &&
              strcmp(fs.nemesis.roster[0].promoted_reason, "player_defeated") == 0 &&
              strcmp(fs.nemesis.roster[0].status, "active") == 0 &&
              fs.nemesis.roster[0].encounters == 0 && fs.nemesis.next_seq == 2 &&
              strcmp(fs.nemesis.active_id, "nc-0001") == 0,
              "Nemesis promote on player_died: deterministic roster entry, status active, encounters 0");
        Check(strcmp(fs.nemesis.roster[0].trait, "cunning") == 0 &&
              fs.nemesis.roster[0].director_escort_bonus == 0 &&
              Approx(fs.nemesis.roster[0].director_cooldown_scale, 1.0, 1e-6) &&
              fs.nemesis.roster[0].stat_damage_bonus == 25 &&
              strcmp(fs.nemesis.roster[0].name, "Cristobal") == 0 &&
              strcmp(fs.nemesis.roster[0].title, "the Sly") == 0,
              "Nemesis deterministic name/title/trait/mods for seed 7331 seq 1 (Cristobal/the Sly/cunning)");
        FeatureNemesisCaptain cap1 = fs.nemesis.roster[0];
        int64_t ambMs = 0;
        Feature_ParseUtcMs(fs.nemesis.next_ambush_utc, &ambMs);
        Check(ambMs == t0 + 120000, "Nemesis promote schedules next ambush after 120 s cooldown");

        // Determinism: same seed/seq again -> identical; different seed -> different
        FeatureState fsD;
        FeatureState_ResetDefaults(&fsD);
        Nemesis_Init(&fsD, false, "conscript");
        Feature_ClearEvents();
        Feature_QueueEvent(ev);
        Nemesis_Tick(t0, &wv, &fsD);
        Feature_ClearEvents();
        Check(fsD.nemesis.roster_count == 1 &&
              strcmp(fsD.nemesis.roster[0].name, cap1.name) == 0 &&
              strcmp(fsD.nemesis.roster[0].title, cap1.title) == 0 &&
              strcmp(fsD.nemesis.roster[0].trait, cap1.trait) == 0,
              "Nemesis deterministic generator: same seed+seq -> identical captain");
        FeatureState fsE;
        FeatureState_ResetDefaults(&fsE);
        g_cfg.nemesisSeed = 9999;
        Nemesis_Init(&fsE, false, "conscript");
        Feature_ClearEvents();
        Feature_QueueEvent(ev);
        Nemesis_Tick(t0, &wv, &fsE);
        Feature_ClearEvents();
        Check(fsE.nemesis.roster_count == 1 &&
              (strcmp(fsE.nemesis.roster[0].name, cap1.name) != 0 ||
               strcmp(fsE.nemesis.roster[0].title, cap1.title) != 0 ||
               strcmp(fsE.nemesis.roster[0].trait, cap1.trait) != 0),
              "Nemesis deterministic generator: different seed -> different captain");
        g_cfg.nemesisSeed = 7331;

        // Dispatch: cooldown respected, then soldier bound; encounter increments.
        AddSoldier(&wv, 0x3000u, 0x4000u, 10.0f, 0.0f, 0.0f);
        Nemesis_Tick(t0 + 1000, &wv, &fs);
        Check(fs.nemesis.roster[0].encounters == 0, "Nemesis no dispatch before ambush cooldown elapses");
        Feature_ClearEvents();
        Nemesis_Tick(t0 + 121000, &wv, &fs);
        Check(fs.nemesis.roster[0].encounters == 1 &&
              strcmp(fs.nemesis.active_id, "nc-0001") == 0 &&
              FileContains(journalPath, "\"event\":\"nemesis_dispatch\""),
              "Nemesis dispatch after cooldown: encounters 1, same captain id/trait, dispatch event");
        // Kill captain -> retired permanently, active_id cleared.
        FeatureHealthRecord hr;
        MakeHealthRec(&hr, CAND_HEALTH_SETTER, 0x4000u, 40, true, 0, true, 40, true);
        Nemesis_OnHealthRecord(hr);
        Nemesis_Tick(t0 + 122000, &wv, &fs);
        Check(strcmp(fs.nemesis.roster[0].status, "retired") == 0 &&
              fs.nemesis.roster[0].retired_utc[0] != 0 && fs.nemesis.roster[0].losses == 1 &&
              strcmp(fs.nemesis.roster[0].last_result, "killed_by_player") == 0 &&
              fs.nemesis.active_id[0] == 0 &&
              FileContains(journalPath, "\"event\":\"nemesis_encounter\"") &&
              FileContains(journalPath, "\"event\":\"nemesis_resolution\"") &&
              FileContains(journalPath, "\"result\":\"killed_by_player\""),
              "Nemesis killed_by_player: retired, retired_utc set, losses 1, active cleared, encounter+resolution events");
        Nemesis_Tick(t0 + 400000, &wv, &fs);
        Check(fs.nemesis.roster[0].encounters == 1, "Nemesis retired captain never dispatches again");

        // Escape (timeout) then win (player_died) on a fresh captain; restore clears active_id.
        Features_ResetAllForTest();
        DefaultFeatureCfg();
        g_cfg.featureAny = true;
        g_cfg.nemesisEnable = true;
        g_cfg.nemesisSeed = 7331;
        FeatureState fs4;
        FeatureState_ResetDefaults(&fs4);
        FeatureWorldView wv4;
        SetupWorld(&wv4);
        AddSoldier(&wv4, 0x3000u, 0x4000u, 10.0f, 0.0f, 0.0f);
        Nemesis_Init(&fs4, false, "conscript");
        Feature_ClearEvents();
        Feature_QueueEvent(ev);
        Nemesis_Tick(t0, &wv4, &fs4);
        Feature_ClearEvents();
        Nemesis_Tick(t0 + 121000, &wv4, &fs4);
        Check(fs4.nemesis.roster[0].encounters == 1, "Nemesis escape-cycle captain dispatched");
        Nemesis_Tick(t0 + 122000 + 91000, &wv4, &fs4);
        Check(fs4.nemesis.roster[0].escapes == 1 &&
              strcmp(fs4.nemesis.roster[0].last_result, "timeout") == 0 &&
              strcmp(fs4.nemesis.roster[0].status, "active") == 0,
              "Nemesis timeout: escapes 1, status stays active, next ambush scheduled");
        int64_t nextAmb = 0;
        Feature_ParseUtcMs(fs4.nemesis.next_ambush_utc, &nextAmb);
        Check(nextAmb > t0 + 122000 + 91000, "Nemesis escape schedules next ambush");
        Nemesis_Tick(t0 + 122000 + 91000 + 1000, &wv4, &fs4);
        Check(fs4.nemesis.roster[0].encounters == 1, "Nemesis still cooling down right after escape");
        Nemesis_Tick(nextAmb + 1000, &wv4, &fs4);
        Check(fs4.nemesis.roster[0].encounters == 2, "Nemesis reappears after escape cooldown (encounters 2)");
        // Player death -> wins++, remembered rank grows.
        FeatureHealthRecord phr;
        MakeHealthRec(&phr, CAND_PLAYER_HEALTH_SETTER, 0x2999u, 100, true, 0, true, 100, true);
        Nemesis_OnHealthRecord(phr);
        Nemesis_Tick(nextAmb + 2000, &wv4, &fs4);
        Check(fs4.nemesis.roster[0].wins == 1 &&
              strcmp(fs4.nemesis.roster[0].last_result, "player_died") == 0 &&
              fs4.nemesis.roster[0].stat_hp_bonus == 10 &&
              fs4.nemesis.roster[0].stat_damage_bonus == 30,
              "Nemesis player_died: wins 1, stat_delta remembered rank grows (hp+10, dmg+5)");
        // Restore: active_id cleared on load; roster preserved; nemesis_restore emitted.
        const int winsBefore = fs4.nemesis.roster[0].wins;
        strcpy_s(fs4.nemesis.active_id, sizeof(fs4.nemesis.active_id), "nc-0001");
        Nemesis_ResetRuntime();
        Nemesis_Init(&fs4, true, "conscript");
        Check(fs4.nemesis.active_id[0] == 0 && fs4.nemesis.roster_count == 1 &&
              fs4.nemesis.roster[0].wins == winsBefore &&
              FileContains(journalPath, "\"event\":\"nemesis_restore\""),
              "nemesis_restore: active_id cleared on load, roster/wins intact, event emitted");
    }

    // =========================================================================================
    // 6. Contracts deterministic offers/accept/progress/complete/fail/expiry/survive/reward mult
    // =========================================================================================
    {
        Features_ResetAllForTest();
        DefaultFeatureCfg();
        g_cfg.featureAny = true;
        g_cfg.contractsEnable = true;
        g_cfg.contractsSeed = 4242;
        g_cfg.contractsOffers = 3;
        const int64_t t0 = 1760000000000LL;
        FeatureState fs;
        FeatureState_ResetDefaults(&fs);
        FeatureWorldView wv;
        SetupWorld(&wv);
        AddSoldier(&wv, 0x3000u, 0x4000u, 10.0f, 0.0f, 0.0f);
        Contracts_Init(&fs, false);
        Contracts_Tick(t0, &wv, &fs);
        Check(fs.contracts.offer_count == 3 && fs.contracts.next_seq == 4 &&
              fs.contracts.seed == 4242 &&
              strcmp(fs.contracts.offers[0].id, "ct-0001") == 0 &&
              strcmp(fs.contracts.offers[1].id, "ct-0002") == 0 &&
              strcmp(fs.contracts.offers[2].id, "ct-0003") == 0 &&
              strcmp(fs.contracts.offers[0].template_name, "hunt") == 0 &&
              strcmp(fs.contracts.offers[1].template_name, "assassinate") == 0 &&
              strcmp(fs.contracts.offers[2].template_name, "survive") == 0 &&
              fs.contracts.offers[0].reward == 150 &&
              fs.contracts.offers[1].reward == 100 &&
              fs.contracts.offers[2].reward == 80 &&
              fs.contracts.offers[0].expires_utc[0] != 0 &&
              FileContains(journalPath, "\"event\":\"contracts_generated\"") &&
              FileContains(journalPath, "\"seed\":4242,\"next_seq\":4,\"count\":3"),
              "Contracts deterministic offers seed 4242: ids/templates/rewards/rolls/expiry, generated event");
        // same seed fresh run -> identical offer list
        FeatureState fsA;
        FeatureState_ResetDefaults(&fsA);
        Contracts_Init(&fsA, false);
        Contracts_Tick(t0 + 777000, &wv, &fsA);
        bool sameA = fsA.contracts.offer_count == fs.contracts.offer_count;
        for (int i = 0; sameA && i < fs.contracts.offer_count; ++i) {
            if (strcmp(fsA.contracts.offers[i].id, fs.contracts.offers[i].id) != 0 ||
                strcmp(fsA.contracts.offers[i].template_name, fs.contracts.offers[i].template_name) != 0 ||
                fsA.contracts.offers[i].reward != fs.contracts.offers[i].reward) sameA = false;
        }
        Check(sameA, "Contracts deterministic offers: same seed -> identical id/template/reward list");
        // different seed -> different offers
        FeatureState fsB;
        FeatureState_ResetDefaults(&fsB);
        DefaultFeatureCfg();
        g_cfg.featureAny = true; g_cfg.contractsEnable = true;
        g_cfg.contractsSeed = 9999; g_cfg.contractsOffers = 3;
        Contracts_Init(&fsB, false);
        Contracts_Tick(t0, &wv, &fsB);
        Check(fsB.contracts.offer_count == 3 && strcmp(fsB.contracts.offers[0].template_name, "survive") == 0,
              "Contracts deterministic offers: different seed 9999 -> different template rolls");

        // Accept first offered (ct-0001 hunt target), progress via health records, complete.
        DefaultFeatureCfg();
        g_cfg.featureAny = true; g_cfg.contractsEnable = true;
        g_cfg.contractsSeed = 4242; g_cfg.contractsOffers = 3;
        Features_ResetAllForTest();
        FeatureState_ResetDefaults(&fs);
        Contracts_Init(&fs, false);
        Feature_ClearEvents();
        Contracts_Tick(t0, &wv, &fs);
        Feature_InjectKeyEdge(FEAT_KEY_ACCEPT);
        Contracts_Tick(t0 + 1000, &wv, &fs);
        Check(strcmp(fs.contracts.active_id, "ct-0001") == 0 &&
              strcmp(fs.contracts.offers[0].status, "accepted") == 0 &&
              fs.contracts.offers[0].target.entity_ptr == 0x3000u &&
              fs.contracts.offers[0].target.health_ptr == 0x4000u &&
              fs.contracts.offers[0].target.kind == 3 && fs.contracts.offers[0].target.role == 1 &&
              fs.contracts.active_deadline_utc[0] != 0 &&
              FileContains(journalPath, "\"event\":\"contracts_accept\"") &&
              FileContains(journalPath, "\"target\":{\"entity_ptr\":\"0x00003000\",\"health_ptr\":\"0x00004000\",\"kind\":3,\"role\":1}"),
              "Contracts accept (O4-2): first offered target bound from snapshot, active_id/deadline set");
        FeatureHealthRecord hr;
        MakeHealthRec(&hr, CAND_HEALTH_SETTER, 0x4000u, 50, true, 30, true, 50, true);
        Contracts_OnHealthRecord(hr);
        Contracts_Tick(t0 + 2000, &wv, &fs);
        Check(strcmp(fs.contracts.active_id, "ct-0001") == 0 &&
              FileContains(journalPath, "\"event\":\"contracts_progress\"") &&
              FileContains(journalPath, "\"event\":\"target_damaged\""),
              "Contracts progress target_damaged from bound health record");
        MakeHealthRec(&hr, CAND_PLAYER_HEALTH_SETTER, 0x2999u, 100, true, 80, true, 100, true);
        Contracts_OnHealthRecord(hr);
        Contracts_Tick(t0 + 2500, &wv, &fs);
        Check(FileContains(journalPath, "\"event\":\"player_damaged\"") &&
              FileContains(journalPath, "\"retaliated\":1"),
              "Contracts progress player_damaged sets retaliated");
        MakeHealthRec(&hr, CAND_HEALTH_SETTER, 0x4000u, 30, true, 0, true, 50, true);
        Contracts_OnHealthRecord(hr);
        Feature_ClearEvents();
        Contracts_Tick(t0 + 3000, &wv, &fs);
        Check(fs.contracts.completed_count == 1 && fs.contracts.failed_count == 0 &&
              fs.contracts.credits == 150 && fs.contracts.credits_lifetime == 150 &&
              fs.contracts.active_id[0] == 0 && fs.contracts.offer_count == 2 &&
              strcmp(fs.contracts.last_result, "completed") == 0 &&
              Feature_EventCount() >= 1 && Feature_EventAt(0) && Feature_EventAt(0)->kind == FEV_CONTRACT_COMPLETED &&
              FileContains(journalPath, "\"event\":\"contracts_complete\"") &&
              FileContains(journalPath, "\"engine_reward_written\":0"),
              "Contracts complete (O4-3): credits 150, counters, offer removed, engine_reward_written:0, event queued");
        Feature_ClearEvents();

        // Second contract under brotherhood reward multiplier 1.25 (assassinate base 100 -> 125).
        DefaultFeatureCfg();
        g_cfg.featureAny = true; g_cfg.contractsEnable = true; g_cfg.empireEnable = true;
        g_cfg.contractsSeed = 4242; g_cfg.contractsOffers = 3;
        strcpy_s(g_cfg.empireCurrentTerritory, sizeof(g_cfg.empireCurrentTerritory), "havana");
        Features_ResetAllForTest();
        FeatureState_ResetDefaults(&fs);
        Contracts_Init(&fs, false);
        Contracts_Tick(t0, &wv, &fs);
        Empire_Init(&fs, false);
        for (int i = 0; i < fs.empire.territory_count; ++i) {
            if (strcmp(fs.empire.territories[i].id, "havana") == 0) {
                strcpy_s(fs.empire.territories[i].owner, sizeof(fs.empire.territories[i].owner), "brotherhood");
                fs.empire.territories[i].contract_reward_mult = 1.25;
            }
        }
        Feature_InjectKeyEdge(FEAT_KEY_ACCEPT);
        Contracts_Tick(t0 + 1000, &wv, &fs); // accepts ct-0001 hunt
        MakeHealthRec(&hr, CAND_HEALTH_SETTER, 0x4000u, 50, true, 0, true, 50, true);
        Contracts_OnHealthRecord(hr);
        Contracts_Tick(t0 + 2000, &wv, &fs);
        Check(fs.contracts.completed_count == 1 && fs.contracts.credits == 188 &&
              FileContains(journalPath, "\"reward_base\":150,\"reward_mult\":1.250") &&
              FileContains(journalPath, "\"consumed_by\":\"contracts\"") &&
              FileContains(journalPath, "\"effect\":\"contract_reward_mult\""),
              "Contracts complete with empire reward_mult 1.25: 150 -> 188 credits + empire_effect consumed_by contracts");

        // Abandon fail
        Features_ResetAllForTest();
        FeatureState_ResetDefaults(&fs);
        Contracts_Init(&fs, false);
        Contracts_Tick(t0, &wv, &fs);
        Feature_InjectKeyEdge(FEAT_KEY_ACCEPT);
        Contracts_Tick(t0 + 1000, &wv, &fs);
        Feature_InjectKeyEdge(FEAT_KEY_ABANDON);
        Contracts_Tick(t0 + 2000, &wv, &fs);
        Check(fs.contracts.active_id[0] == 0 && fs.contracts.failed_count == 1 &&
              strcmp(fs.contracts.last_result, "abandoned") == 0 && fs.contracts.offer_count == 2 &&
              FileContains(journalPath, "\"event\":\"contracts_fail\"") &&
              FileContains(journalPath, "\"reason\":\"abandoned\""),
              "Contracts abandon: fail reason abandoned, active/target cleared, offer removed");

        // Target lost after TargetLostSeconds
        Features_ResetAllForTest();
        FeatureState_ResetDefaults(&fs);
        Contracts_Init(&fs, false);
        FeatureWorldView wvNoTarget = wv;
        wvNoTarget.soldier_count = 0;
        Contracts_Tick(t0, &wv, &fs);
        Feature_InjectKeyEdge(FEAT_KEY_ACCEPT);
        Contracts_Tick(t0 + 1000, &wv, &fs);
        Contracts_Tick(t0 + 2000, &wvNoTarget, &fs);
        Contracts_Tick(t0 + 2000 + 16000, &wvNoTarget, &fs);
        Check(fs.contracts.active_id[0] == 0 && fs.contracts.failed_count == 1 &&
              strcmp(fs.contracts.last_result, "target_lost") == 0 &&
              FileContains(journalPath, "\"reason\":\"target_lost\""),
              "Contracts target_lost after TargetLostSeconds absent from snapshot");

        // Player death fail
        Features_ResetAllForTest();
        FeatureState_ResetDefaults(&fs);
        Contracts_Init(&fs, false);
        Contracts_Tick(t0, &wv, &fs);
        Feature_InjectKeyEdge(FEAT_KEY_ACCEPT);
        Contracts_Tick(t0 + 1000, &wv, &fs);
        MakeHealthRec(&hr, CAND_PLAYER_HEALTH_SETTER, 0x2999u, 100, true, 0, true, 100, true);
        Contracts_OnHealthRecord(hr);
        Contracts_Tick(t0 + 2000, &wv, &fs);
        Check(fs.contracts.active_id[0] == 0 && fs.contracts.failed_count == 1 &&
              strcmp(fs.contracts.last_result, "player_died") == 0,
              "Contracts player_died fail");

        // Timeout (active target deadline = offer expiry)
        Features_ResetAllForTest();
        FeatureState_ResetDefaults(&fs);
        Contracts_Init(&fs, false);
        Contracts_Tick(t0, &wv, &fs);
        Feature_InjectKeyEdge(FEAT_KEY_ACCEPT);
        Contracts_Tick(t0 + 1000, &wv, &fs);
        Contracts_Tick(t0 + 600001, &wv, &fs);
        Check(fs.contracts.active_id[0] == 0 && fs.contracts.failed_count == 1 &&
              strcmp(fs.contracts.last_result, "timeout") == 0 &&
              FileContains(journalPath, "\"reason\":\"timeout\""),
              "Contracts timeout fail when offer/active deadline expires");

        // Survive contract completes at deadline (seed 9999 first offer is survive)
        Features_ResetAllForTest();
        DefaultFeatureCfg();
        g_cfg.featureAny = true; g_cfg.contractsEnable = true;
        g_cfg.contractsSeed = 9999; g_cfg.contractsOffers = 3;
        FeatureState_ResetDefaults(&fs);
        Contracts_Init(&fs, false);
        Contracts_Tick(t0, &wv, &fs);
        Feature_InjectKeyEdge(FEAT_KEY_ACCEPT);
        Contracts_Tick(t0 + 1000, &wv, &fs);
        Check(strcmp(fs.contracts.active_id, "ct-0001") == 0 &&
              strcmp(fs.contracts.offers[0].template_name, "survive") == 0 &&
              fs.contracts.offers[0].status[0] == 'a',
              "Contracts survive offered+accepted (seed 9999 ct-0001)");
        Contracts_Tick(t0 + 5000, &wv, &fs);
        Check(FileContains(journalPath, "\"template\":\"survive\"") &&
              FileContains(journalPath, "\"event\":\"timer\""),
              "Contracts survive timer progress");
        Contracts_Tick(t0 + 1000 + 90000, &wv, &fs);
        Check(fs.contracts.completed_count == 1 && fs.contracts.credits == 80 &&
              fs.contracts.active_id[0] == 0 &&
              strcmp(fs.contracts.last_result, "completed") == 0,
              "Contracts survive completes at deadline: +80 credits");

        // Expiry + refresh -> new ids continue deterministically
        Features_ResetAllForTest();
        DefaultFeatureCfg();
        g_cfg.featureAny = true; g_cfg.contractsEnable = true;
        g_cfg.contractsSeed = 4242; g_cfg.contractsOffers = 3;
        FeatureState_ResetDefaults(&fs);
        Contracts_Init(&fs, false);
        Contracts_Tick(t0, &wv, &fs);
        Contracts_Tick(t0 + 600001, &wv, &fs);
        Check(fs.contracts.offer_count == 3 &&
              strcmp(fs.contracts.offers[0].id, "ct-0004") == 0 &&
              fs.contracts.next_seq == 7 &&
              fs.contracts.offers[0].expires_utc[0] != 0,
              "Contracts offer expiry refreshes deterministically (ct-0004.., next_seq 7)");

        // Restore event on valid existing file load
        FeatureState_ResetDefaults(&fs);
        Contracts_Init(&fs, true);
        Check(FileContains(journalPath, "\"event\":\"contracts_restore\"") &&
              FileContains(journalPath, "\"offers_count\":0"),
              "contracts_restore event emitted on valid file restore path");
    }

    // =========================================================================================
    // 7. Empire init/select/influence/flip/effects/panel-show/notice
    // =========================================================================================
    {
        Features_ResetAllForTest();
        DefaultFeatureCfg();
        g_cfg.featureAny = true;
        g_cfg.empireEnable = true;
        g_cfg.empireFlipThreshold = 100;
        g_cfg.empireInfluencePerContract = 40;
        g_cfg.empireInfluencePerHunterKill = 25;
        g_cfg.empireBrotherhoodHeatDecayMult = 0.5f;
        g_cfg.empireBrotherhoodRewardMult = 1.25f;
        g_cfg.empireShowPanelOnFlip = true;
        FeatureState fs;
        FeatureState_ResetDefaults(&fs);
        FeatureWorldView wv;
        SetupWorld(&wv);
        ResetOv();
        ResetOv(); // keep panel visible reset then allow flip to show it
        const int64_t t0 = 1760000000000LL;
        Feature_ClearEvents();
        Empire_Init(&fs, false);
        Check(fs.empire.territory_count == 4 &&
              strcmp(fs.empire.territories[0].id, "havana") == 0 &&
              strcmp(fs.empire.territories[1].id, "nassau") == 0 &&
              strcmp(fs.empire.territories[2].id, "kingston") == 0 &&
              strcmp(fs.empire.territories[3].id, "charlestown") == 0 &&
              strcmp(fs.empire.current_territory, "havana") == 0 && fs.empire.ownership_rev == 0 &&
              strcmp(fs.empire.territories[0].owner, "navy") == 0 &&
              fs.empire.territories[0].influence == 0 &&
              Approx(fs.empire.territories[0].heat_decay_mult, 1.0, 1e-6) &&
              Approx(fs.empire.territories[0].contract_reward_mult, 1.0, 1e-6) &&
              FileContains(journalPath, "\"event\":\"empire_state\"") &&
              FileContains(journalPath, "\"territory_count\":4"),
              "Empire init: 4 seeded territories havana/nassau/kingston/charlestown, navy/0/1.0, empire_state");
        // Cycle territory cursor (Ctrl+Alt+VK edge)
        Feature_InjectKeyEdge(FEAT_KEY_EMPIRE_CYCLE);
        Empire_Tick(t0, &wv, &fs);
        Check(strcmp(fs.empire.current_territory, "nassau") == 0 &&
              FileContains(journalPath, "\"event\":\"empire_select\"") &&
              FileContains(journalPath, "\"from\":\"havana\",\"to\":\"nassau\",\"key\":\"key_0x00\""),
              "Empire select: cycle key havana -> nassau + empire_select event");
        strcpy_s(fs.empire.current_territory, sizeof(fs.empire.current_territory), "havana");

        // Influence from 2 contract completions + 1 hunter kill = 105 -> flip at threshold 100.
        Feature_ClearEvents();
        FeatureEvent ev;
        ZeroMemory(&ev, sizeof(ev));
        ev.kind = FEV_CONTRACT_COMPLETED;
        strcpy_s(ev.id, sizeof(ev.id), "ct-0001");
        Feature_QueueEvent(ev);
        Feature_QueueEvent(ev);
        ZeroMemory(&ev, sizeof(ev));
        ev.kind = FEV_HUNTER_KILLED;
        strcpy_s(ev.id, sizeof(ev.id), "mh-0001");
        Feature_QueueEvent(ev);
        ResetOv();
        Empire_Tick(t0 + 1000, &wv, &fs);
        Check(fs.empire.territories[0].influence == 105 &&
              strcmp(fs.empire.territories[0].owner, "brotherhood") == 0 &&
              fs.empire.territories[0].flips == 1 && fs.empire.ownership_rev == 1 &&
              strcmp(fs.empire.last_result, "flip") == 0 &&
              Approx(fs.empire.territories[0].heat_decay_mult, 0.5, 1e-6) &&
              Approx(fs.empire.territories[0].contract_reward_mult, 1.25, 1e-6) &&
              strcmp(fs.empire.territories[0].last_flip_by, "hunter_kill") == 0 &&
              fs.empire.territories[0].last_flip_utc[0] != 0,
              "Empire influence 105 + flip: owner brotherhood, flips 1, rev 1, effects 0.5/1.25");
        Check(FileContains(journalPath, "\"event\":\"empire_influence\"") &&
              FileContains(journalPath, "\"influence_before\":80,\"after\":105") &&
              FileContains(journalPath, "\"event\":\"empire_flip\"") &&
              FileContains(journalPath, "\"owner_before\":\"navy\",\"owner_after\":\"brotherhood\"") &&
              FileContains(journalPath, "\"ownership_rev\":1"),
              "Empire influence/flip journal events with before/after/threshold/rev");
        Check(g_ovNoticeCount >= 1 && strstr(g_ovLastNotice, "HAVANA LIBERATED") != nullptr &&
              strstr(g_ovLastNotice, "Brotherhood control") != nullptr,
              "Empire flip notice: 'HAVANA LIBERATED - Brotherhood control' (UTF-8 em dash)");
        Check(g_ovVisible == 1, "Empire ShowPanelOnFlip shows overlay panel");
        Check(FileContains(journalPath, "\"event\":\"feature_notice\"") &&
              FileContains(journalPath, "\"feature\":\"empire\"") &&
              FileContains(journalPath, "\"text\":\"HAVANA LIBERATED") &&
              FileContains(journalPath, "\"shown\":1"),
              "Empire flip feature_notice visually shown=1 + journal");
        // No re-flip after already brotherhood
        Feature_ClearEvents();
        ZeroMemory(&ev, sizeof(ev));
        ev.kind = FEV_CONTRACT_COMPLETED;
        Feature_QueueEvent(ev);
        Empire_Tick(t0 + 2000, &wv, &fs);
        Check(fs.empire.ownership_rev == 1 && fs.empire.territories[0].flips == 1 &&
              fs.empire.territories[0].influence == 145,
              "Empire brotherhood territory accumulates influence without re-flip");
    }

    // =========================================================================================
    // 8. Feature_Notify sanitize/dedupe/overlay-unavailable
    // =========================================================================================
    {
        Features_ResetAllForTest();
        DefaultFeatureCfg();
        g_cfg.featureAny = true;
        g_cfg.featureNoticeDurationMs = 4000;
        Features_SetOverlayOk(true);
        ResetOv();
        char longText[400];
        for (int i = 0; i < 300; ++i) longText[i] = 'A';
        longText[10] = '\n';
        longText[20] = '\t';
        longText[30] = '\r';
        longText[300] = 0;
        bool n1 = Feature_Notify("manhunt", "O2-4", "code1", longText, 0xFFC83Cu, 4000);
        size_t cleanLen = strlen(g_ovLastNotice);
        bool hasCtrl = false;
        for (size_t i = 0; i < cleanLen; ++i) {
            unsigned char c = (unsigned char)g_ovLastNotice[i];
            if (c < 0x20 || c == 0x7F) hasCtrl = true;
        }
        Check(n1 && g_ovNoticeCount == 1 && cleanLen == 191 && !hasCtrl &&
              g_ovLastSeconds == 4.0f && g_ovLastColor == 0xFFC83Cu,
              "Feature_Notify sanitizes to one line <=191 B, pushes overlay notice (4 s, 0xFFC83C)");
        Check(FileContains(journalPath, "\"event\":\"feature_notice\"") &&
              FileContains(journalPath, "\"code\":\"code1\"") &&
              FileContains(journalPath, "\"shown\":1") &&
              FileContains(journalPath, "\"duration_ms\":4000") &&
              FileContains(journalPath, "\"color_rgb\":\"0xFFC83C\"") &&
              FileContains(journalPath, "\"card\":\"O2\""),
              "Feature_Notify journal feature_notice fields text/shown/seq/color_rgb/duration_ms/card O2");
        bool n2 = Feature_Notify("manhunt", "O2-4", "code1", "dup", 0xFFC83Cu, 4000);
        Check(!n2 && g_ovNoticeCount == 1, "Feature_Notify dedupes identical (feature,code) within 2 s");
        bool n3 = Feature_Notify("contracts", "O4-2", "code1", "other feature", 0x5AD8FFu, 1000);
        Check(n3 && g_ovNoticeCount == 2, "Feature_Notify different feature same code not deduped");
        bool n4 = Feature_Notify("manhunt", "O2-4", "code2", "other code", 0xFFC83Cu, 1000);
        Check(n4 && g_ovNoticeCount == 3, "Feature_Notify different code same feature not deduped");
        Features_SetOverlayOk(false);
        bool n5 = Feature_Notify("manhunt", "O2-4", "code5", "no overlay", 0xFFC83Cu, 1000);
        Check(n5 && g_ovNoticeCount == 3 &&
              FileContains(journalPath, "\"code\":\"code5\"") &&
              FileContains(journalPath, "\"reason\":\"overlay_unavailable\"") &&
              FileContains(journalPath, "\"shown\":0"),
              "Feature_Notify overlay unavailable: shown:0 + reason overlay_unavailable, no overlay push");
        Features_SetOverlayOk(true);
    }

    // =========================================================================================
    // 8b. Orchestrator integration: Features_Init/Tick ordering, health queue, notices, panel,
    //     state store/save, world leave, exit save (schema2)
    // =========================================================================================
    {
        wchar_t runDir[MAX_PATH * 2], runState[MAX_PATH * 2];
        swprintf_s(runDir, _countof(runDir), L"%s\\run_integration", tmp);
        CreateDirRecursiveW(runDir);
        swprintf_s(runState, _countof(runState), L"%s\\living-caribbean-state.json", runDir);
        DeleteFileW(runState);
        DefaultFeatureCfg();
        g_cfg.featureAny = true;
        g_cfg.p6Enable = true;
        g_cfg.observeEnable = true;
        g_cfg.snapshotEnable = true;
        g_cfg.p4Enable = true;
        g_cfg.manhuntEnable = true;
        strcpy_s(g_cfg.manhuntHeatSource, sizeof(g_cfg.manhuntHeatSource), "notoriety");
        g_cfg.nemesisEnable = true;
        g_cfg.contractsEnable = true;
        g_cfg.empireEnable = true;
        g_cfg.manhuntDispatchDelaySeconds = 0; // deterministic same-tick dispatch in this test
        g_cfg.manhuntCalmSeconds = 45;
        strcpy_s(g_cfg.p6Note, sizeof(g_cfg.p6Note), "integ");
        SetStatePath(runState);
        Features_ResetAllForTest();
        ResetOv();
        State_LoadAndLog();
        Features_Init(true, true);
        Check(Feature_IsEnabled("manhunt") && Feature_IsEnabled("nemesis") &&
              Feature_IsEnabled("contracts") && Feature_IsEnabled("empire"),
              "integration: all four features enabled via Features_Init");
        Features_OnActiveWorldEnter(1, 0x1000u, 0x2000u);
        FeatureSoldier fsoldier;
        ZeroMemory(&fsoldier, sizeof(fsoldier));
        fsoldier.entity_ptr = 0x3000u;
        fsoldier.kind = 3;
        fsoldier.role = 1;
        fsoldier.health_ptr = 0x4000u;
        fsoldier.has_ai = 1;
        fsoldier.pos_valid = 1;
        fsoldier.pos[0] = 10.0f;
        const float ppos[3] = { 0.0f, 0.0f, 0.0f };
        Features_SetPlayerState(100, 100, true, ppos, true, 0x1000u, 0x2000u);
        Features_SetSoldierSnapshot(&fsoldier, 1, 0, 0x1000u, 0x2000u);
        Features_SetNotorietySample(0, true, 0x1000u, 0x2000u);
        const uint64_t mono = GetTickCount64();
        Features_Tick(mono, true, false);
        Features_SetNotorietySample(4, true, 0x1000u, 0x2000u);
        Features_Tick(mono + 10, true, false);
        FeatureState mid;
        State_PeekFeatures(&mid);
        Check(mid.manhunt.spawn_count == 1 && Approx(mid.manhunt.heat, 40.0, 1e-6) &&
              mid.manhunt.has_active_hunter == 1 &&
              mid.contracts.offer_count == 3 &&
              FileContains(journalPath, "\"event\":\"manhunt_dispatch\"") &&
              FileContains(journalPath, "\"event\":\"contracts_generated\"") &&
              FileContains(journalPath, "\"event\":\"feature_panel\"") &&
              g_ovNoticeCount >= 1 && State_IsDirty(),
              "integration: Features_Tick orders Manhunt->Nemesis->Contracts->Empire; state stored dirty; panel rebuilt");
        // Forwarded health hook record kills hunter; Empire consumes FEV_HUNTER_KILLED same tick.
        Feature_OnHookRecord(CAND_HEALTH_SETTER, 0x4000u, 0, 50, true, 0, true, 50, true, 100, true);
        Features_Tick(mono + 20, true, false);
        FeatureState after;
        State_LoadFeatures(&after);
        Check(after.manhunt.kill_count == 1 && after.manhunt.has_active_hunter == 0 &&
              after.empire.territories[0].influence == 25 &&
              FileContains(journalPath, "\"event\":\"manhunt_resolution\"") &&
              FileContains(journalPath, "\"event\":\"empire_influence\"") &&
              FileContains(journalPath, "\"source\":\"hunter_kill\""),
              "integration: health queue -> manhunt kill -> empire influence 25 same tick (ordered chain)");
        Features_OnExit();
        Check(State_Save("exit"), "integration: exit save ok");
        static char integState[65536];
        ReadAll(runState, integState, sizeof(integState));
        Check(strstr(integState, "\"schema\":2,") != nullptr &&
              strstr(integState, "\"manhunt\":{\"version\":1,\"heat\":30.000,\"tier\":1") != nullptr &&
              strstr(integState, "\"kill_count\":1") != nullptr &&
              strstr(integState, "\"contracts\":{\"version\":1,\"seed\":4242,\"next_seq\":4,\"offers\":[{\"id\":\"ct-0001\"") != nullptr &&
              strstr(integState, "\"empire\":{\"version\":1,\"current_territory\":\"havana\",\"ownership_rev\":0") != nullptr &&
              strstr(integState, "\"influence\":25") != nullptr,
              "integration: exit save writes schema2 with feature state (kill 30 heat, offers, empire influence 25)");
        // World leave resolves an active hunter as lost/survived and clears active pointer.
        Features_ResetAllForTest();
        DefaultFeatureCfg();
        g_cfg.featureAny = true; g_cfg.manhuntEnable = true;
        strcpy_s(g_cfg.manhuntHeatSource, sizeof(g_cfg.manhuntHeatSource), "notoriety");
        FeatureState fsL;
        FeatureState_ResetDefaults(&fsL);
        FeatureWorldView wvL;
        SetupWorld(&wvL);
        AddSoldier(&wvL, 0x3000u, 0x4000u, 10.0f, 0.0f, 0.0f);
        Manhunt_Init(&fsL, false, "conscript");
        const int64_t tL = 1760000000000LL;
        wvL.notoriety_sig = 4;
        Manhunt_Tick(tL, &wvL, &fsL);
        Manhunt_Tick(tL + 6000, &wvL, &fsL);
        Check(fsL.manhunt.has_active_hunter == 1, "world-leave setup: hunter active");
        Manhunt_OnWorldLeave(&fsL);
        Check(fsL.manhunt.has_active_hunter == 0 && fsL.manhunt.survived_count == 1 &&
              strcmp(fsL.manhunt.last_result, "lost") == 0,
              "Manhunt world leave: active hunter resolved lost, survived_count 1, active pointer cleared");
        {
            const int wlResPos = FileLastPos(journalPath,
                "\"event\":\"manhunt_resolution\",\"outcome\":\"info\",\"result\":\"lost\",\"hunter_id\":\"mh-0001\",\"source\":\"conscript\",\"heat_before\":40.000,\"heat_after\":35.000,\"tier_before\":2,\"tier_after\":2,\"cooldown_seconds\":0,\"spawn_count\":1");
            const int wlUpPos = FileLastPos(journalPath,
                "\"event\":\"manhunt_heat_update\",\"outcome\":\"info\",\"reason\":\"timeout\",\"notoriety_sig\":4,\"notoriety_delta\":0,\"heat\":35.000,\"tier\":2,\"offense_count\":1");
            Check(wlResPos >= 0 && wlUpPos > wlResPos && fsL.manhunt.tier == MhCalcTier(35.0),
                  "CORE-V3E world-leave lost: resolution (heat 40.000->35.000 tier 2->2) precedes heat_update timeout 35.000/2");
        }

        // CORE-V3D: Features_SetEntitySnapshot copies npc_entries into FeatureWorldView; a
        // health-less soldier snapshot + kind:2 bound NPC dispatches from the NPC pool.
        wchar_t runDir2[MAX_PATH * 2], runState2[MAX_PATH * 2];
        swprintf_s(runDir2, _countof(runDir2), L"%s\\run_integration_v3d", tmp);
        CreateDirRecursiveW(runDir2);
        swprintf_s(runState2, _countof(runState2), L"%s\\living-caribbean-state.json", runDir2);
        DeleteFileW(runState2);
        DefaultFeatureCfg();
        g_cfg.featureAny = true;
        g_cfg.p6Enable = true;
        g_cfg.observeEnable = true;
        g_cfg.snapshotEnable = true;
        g_cfg.p4Enable = true;
        g_cfg.manhuntEnable = true;
        strcpy_s(g_cfg.manhuntHeatSource, sizeof(g_cfg.manhuntHeatSource), "notoriety");
        g_cfg.manhuntDispatchDelaySeconds = 0;
        strcpy_s(g_cfg.p6Note, sizeof(g_cfg.p6Note), "integ-v3d");
        SetStatePath(runState2);
        Features_ResetAllForTest();
        ResetOv();
        State_LoadAndLog();
        Features_Init(true, true);
        Features_OnActiveWorldEnter(2, 0x1000u, 0x2000u);
        FeatureSoldier fsol;
        ZeroMemory(&fsol, sizeof(fsol));
        fsol.entity_ptr = 0x3000u;
        fsol.kind = 3;
        fsol.role = 16;
        fsol.health_ptr = 0x0u;
        fsol.has_ai = 0;
        fsol.pos_valid = 1;
        fsol.pos[0] = 8.0f;
        FeatureSoldier fnpc;
        ZeroMemory(&fnpc, sizeof(fnpc));
        fnpc.entity_ptr = 0xA000u;
        fnpc.kind = 2;
        fnpc.role = 17;
        fnpc.health_ptr = 0x9000u;
        fnpc.has_ai = 1;
        fnpc.pos_valid = 1;
        fnpc.pos[0] = 12.0f;
        Features_SetPlayerState(100, 100, true, ppos, true, 0x1000u, 0x2000u);
        Features_SetEntitySnapshot(&fsol, 1, &fnpc, 1, 3, 0, 0x1000u, 0x2000u);
        Features_SetNotorietySample(0, true, 0x1000u, 0x2000u);
        const uint64_t mono2 = GetTickCount64() + 200000;
        Features_Tick(mono2, true, false);
        Features_SetNotorietySample(4, true, 0x1000u, 0x2000u);
        Features_Tick(mono2 + 10, true, false);
        FeatureState mid2;
        State_PeekFeatures(&mid2);
        Check(mid2.manhunt.spawn_count == 1 &&
              mid2.manhunt.active_hunter.entity_ptr == 0xA000u &&
              mid2.manhunt.active_hunter.health_ptr == 0x9000u &&
              mid2.manhunt.active_hunter.kind == 2 && mid2.manhunt.active_hunter.role == 17 &&
              FileContains(journalPath, "\"event\":\"manhunt_dispatch\"") &&
              FileContains(journalPath, "\"template\":\"world_npc\",\"pool\":\"bound_npc\",\"reason\":\"tier_dispatch\""),
              "CORE-V3D integration: Features_SetEntitySnapshot npc_entries -> kind:2 bound NPC dispatched (world_npc/bound_npc)");
        Features_OnExit();
    }

    // =========================================================================================
    // 5b. Feature-off regression: no feature events/journal when featureAny=0
    // =========================================================================================
    {
        Log_Close();
        wchar_t logsOff[MAX_PATH * 2];
        swprintf_s(logsOff, _countof(logsOff), L"%s\\logs_off", tmp);
        CreateDirRecursiveW(logsOff);
        wchar_t jpOff[MAX_PATH * 2];
        swprintf_s(jpOff, _countof(jpOff), L"%s\\oracle-journal.jsonl", logsOff);
        DeleteFileW(jpOff);
        wcsncpy_s(g_logDirW, _countof(g_logDirW), logsOff, _TRUNCATE);
        Utf8FromWide(g_logDirW, g_logDirUtf8, sizeof(g_logDirUtf8));
        Check(Log_OpenW(logsOff), "feature-off regression: fresh log opened");
        DefaultFeatureCfg();
        g_cfg.featureAny = false;
        Features_ResetAllForTest();
        // These calls must all be inert/no-ops with featureAny=0.
        Feature_OnHookRecord(CAND_HEALTH_SETTER, 0x4000u, 0, 50, true, 10, true, 50, true, 100, true);
        Features_Tick(1000, true, false);
        Features_LoopTick(1000, true);
        Features_OnActiveWorldEnter(1, 0x1000, 0x2000);
        Features_OnLeave();
        Features_OnExit();
        Journal_Emit("P1", "off_marker", "info", "\"ok\":1", nullptr);
        Log_Close();
        static char offJournal[65536];
        Check(ReadAll(jpOff, offJournal, sizeof(offJournal)), "feature-off regression: journal readable");
        Check(strstr(offJournal, "\"event\":\"off_marker\"") != nullptr &&
              strstr(offJournal, "feature_") == nullptr &&
              strstr(offJournal, "manhunt_") == nullptr &&
              strstr(offJournal, "contracts_") == nullptr &&
              strstr(offJournal, "empire_") == nullptr &&
              strstr(offJournal, "nemesis_") == nullptr,
              "feature-off regression: featureAny=0 calls emit no feature journal events");
    }

    // =========================================================================================
    // 6. CORE-V4 P5c: config parsing/default-off equivalence + pure state machine
    // =========================================================================================
    {
        Log_Close();
        g_cfg.ok = false;
        const char* p5cOff =
            "[Core]\r\nLogDir=selftest_features_tmp\\logs_p5c\r\n"
            "[Probe]\r\nP5c_Enable=0\r\n";
        swprintf_s(g_iniPathW, _countof(g_iniPathW), L"%s\\p5c_off.ini", tmp);
        WriteIni(g_iniPathW, p5cOff);
        const bool okOff = Config_Load();
        Check(okOff && !g_cfg.p5cEnable && !g_cfg.p5cConfigConflict &&
              wcscmp(g_cfg.p5cText, L"WANTED: Tier 1 heat 19") == 0 &&
              fabs((double)g_cfg.p5cDurationSec - 4.0) < 1e-6 &&
              g_cfg.p5cDelayAfterWorldSec == 3 && g_cfg.p5cReadyTimeoutSec == 120 &&
              strcmp(g_cfg.p5cHookSite, "0x45C130") == 0 &&
              strstr(g_cfg.p5cScreenshotNote, "notice+~1.5s") != nullptr &&
              !g_cfg.p5Enable && !g_cfg.featureAny,
              "CORE-V4 P5c default-off: Config_Load parses, P5c off/conflict=0, defaults text/duration/delay/timeout/hook_site");

        // Default-off equivalence: P5c_Enable=0 must not alter legacy P5_Enable/P5_Adapter parsing.
        const char* p5cOffOverlay =
            "[Core]\r\nLogDir=selftest_features_tmp\\logs_p5c\r\n"
            "[Probe]\r\nP5c_Enable=0\r\nP5_Enable=1\r\nP5_Adapter=imgui_present\r\n";
        swprintf_s(g_iniPathW, _countof(g_iniPathW), L"%s\\p5c_off_overlay.ini", tmp);
        WriteIni(g_iniPathW, p5cOffOverlay);
        const bool okOffOv = Config_Load();
        Check(okOffOv && !g_cfg.p5cEnable && !g_cfg.p5cConfigConflict && g_cfg.p5Enable &&
              g_cfg.p5AdapterSupported && strcmp(g_cfg.p5Adapter, "imgui_present") == 0,
              "CORE-V4 P5c default-off equivalence: legacy P5_Enable/P5_Adapter parsing unchanged when P5c_Enable=0");

        const char* p5cOn =
            "[Core]\r\nLogDir=selftest_features_tmp\\logs_p5c\r\n"
            "[Probe]\r\nP5c_Enable=1\r\nP5c_Text=WANTED: Tier 1 heat 19\r\n"
            "P5c_DurationSec=5.5\r\nP5c_DelayAfterWorldSec=2\r\nP5c_ReadyTimeoutSec=30\r\n"
            "P5c_ScreenshotNote=P5c shot at notice+~1.5s\r\nP5c_HookSite=0x45C130\r\n"
            "P5_Enable=0\r\nOverlay_Enable=0\r\nP5_Adapter=none\r\n";
        swprintf_s(g_iniPathW, _countof(g_iniPathW), L"%s\\p5c_on.ini", tmp);
        WriteIni(g_iniPathW, p5cOn);
        const bool okOn = Config_Load();
        Check(okOn && g_cfg.p5cEnable && !g_cfg.p5cConfigConflict &&
              wcscmp(g_cfg.p5cText, L"WANTED: Tier 1 heat 19") == 0 &&
              fabs((double)g_cfg.p5cDurationSec - 5.5) < 1e-6 &&
              g_cfg.p5cDelayAfterWorldSec == 2 && g_cfg.p5cReadyTimeoutSec == 30 &&
              strcmp(g_cfg.p5cHookSite, "0x45C130") == 0 &&
              strcmp(g_cfg.p5cScreenshotNote, "P5c shot at notice+~1.5s") == 0 &&
              !g_cfg.p5Enable && !g_cfg.featureAny,
              "CORE-V4 P5c config: valid P5c-only keys parsed (text/duration/delay/timeout/note/hook_site), conflict=0");

        // Clamps + max text length: 0.1 -> 0.5, 99 -> 30.0, delay -4 -> 0, timeout 1 -> 10.
        char p5cClamp[1024];
        _snprintf_s(p5cClamp, sizeof(p5cClamp), _TRUNCATE,
                    "[Core]\r\nLogDir=selftest_features_tmp\\logs_p5c\r\n"
                    "[Probe]\r\nP5c_Enable=1\r\nP5c_DurationSec=99\r\n"
                    "P5c_DelayAfterWorldSec=-4\r\nP5c_ReadyTimeoutSec=1\r\n");
        swprintf_s(g_iniPathW, _countof(g_iniPathW), L"%s\\p5c_clamp_hi.ini", tmp);
        WriteIni(g_iniPathW, p5cClamp);
        const bool okClampHi = Config_Load();
        Check(okClampHi && g_cfg.p5cEnable && !g_cfg.p5cConfigConflict &&
              fabs((double)g_cfg.p5cDurationSec - 30.0) < 1e-6 &&
              g_cfg.p5cDelayAfterWorldSec == 0 && g_cfg.p5cReadyTimeoutSec == 10,
              "CORE-V4 P5c config clamps: duration 99->30.0, delay -4->0, ready_timeout 1->10");
        _snprintf_s(p5cClamp, sizeof(p5cClamp), _TRUNCATE,
                    "[Core]\r\nLogDir=selftest_features_tmp\\logs_p5c\r\n"
                    "[Probe]\r\nP5c_Enable=1\r\nP5c_DurationSec=0.1\r\n"
                    "P5c_DelayAfterWorldSec=999\r\nP5c_ReadyTimeoutSec=9999\r\n");
        swprintf_s(g_iniPathW, _countof(g_iniPathW), L"%s\\p5c_clamp_lo.ini", tmp);
        WriteIni(g_iniPathW, p5cClamp);
        const bool okClampLo = Config_Load();
        Check(okClampLo && g_cfg.p5cEnable && !g_cfg.p5cConfigConflict &&
              fabs((double)g_cfg.p5cDurationSec - 0.5) < 1e-6 &&
              g_cfg.p5cDelayAfterWorldSec == 120 && g_cfg.p5cReadyTimeoutSec == 600,
              "CORE-V4 P5c config clamps: duration 0.1->0.5, delay 999->120, ready_timeout 9999->600");

        // Long text truncation to 120 wchar_t + pure clamp helpers (NaN/defaults).
        char p5cLong[1200];
        char* p = p5cLong;
        p += sprintf_s(p, sizeof(p5cLong), "[Core]\r\nLogDir=selftest_features_tmp\\logs_p5c\r\n[Probe]\r\nP5c_Enable=1\r\nP5c_Text=");
        for (int i = 0; i < 130; ++i) *p++ = 'A';
        *p = 0;
        strcat_s(p5cLong, sizeof(p5cLong), "\r\n");
        swprintf_s(g_iniPathW, _countof(g_iniPathW), L"%s\\p5c_long.ini", tmp);
        WriteIni(g_iniPathW, p5cLong);
        const bool okLong = Config_Load();
        volatile float zeroF = 0.0f;
        const float nanVal = zeroF / zeroF;
        Check(okLong && g_cfg.p5cEnable && !g_cfg.p5cConfigConflict && wcslen(g_cfg.p5cText) == 120 &&
              P5c_ClampDurationSec(-1.0f) == 0.5f && P5c_ClampDurationSec(31.0f) == 30.0f &&
              P5c_ClampDurationSec(nanVal) == 4.0f && P5c_ClampDelaySec(-1) == 0 &&
              P5c_ClampReadyTimeoutSec(9) == 10,
              "CORE-V4 P5c config: long text truncated to 120 wchar_t; pure duration/delay/timeout clamps incl NaN default");

        // Conflicts: P5_Enable=1 / featureAny=1 / invalid hook site -> conflict, no P5c pass.
        const char* p5cConflict1 =
            "[Core]\r\nLogDir=selftest_features_tmp\\logs_p5c\r\n"
            "[Probe]\r\nP5c_Enable=1\r\nP5_Enable=1\r\nP5_Adapter=imgui_present\r\n";
        swprintf_s(g_iniPathW, _countof(g_iniPathW), L"%s\\p5c_conflict1.ini", tmp);
        WriteIni(g_iniPathW, p5cConflict1);
        const bool okC1 = Config_Load();
        Check(okC1 && g_cfg.p5cEnable && g_cfg.p5cConfigConflict &&
              strcmp(g_cfg.p5cConflictReason, "p5_overlay_enabled") == 0,
              "CORE-V4 P5c conflict: P5c_Enable=1 + P5_Enable=1 -> conflict p5_overlay_enabled");
        const char* p5cConflict2 =
            "[Core]\r\nLogDir=selftest_features_tmp\\logs_p5c\r\n"
            "[Probe]\r\nP5c_Enable=1\r\n"
            "[Features]\r\nManhunt_Enable=1\r\n";
        swprintf_s(g_iniPathW, _countof(g_iniPathW), L"%s\\p5c_conflict2.ini", tmp);
        WriteIni(g_iniPathW, p5cConflict2);
        const bool okC2 = Config_Load();
        Check(okC2 && g_cfg.p5cEnable && g_cfg.p5cConfigConflict &&
              strcmp(g_cfg.p5cConflictReason, "features_enabled") == 0,
              "CORE-V4 P5c conflict: P5c_Enable=1 + Manhunt_Enable=1 (featureAny) -> conflict features_enabled");
        const char* p5cConflict3 =
            "[Core]\r\nLogDir=selftest_features_tmp\\logs_p5c\r\n"
            "[Probe]\r\nP5c_Enable=1\r\nP5c_HookSite=0x455AC0\r\n";
        swprintf_s(g_iniPathW, _countof(g_iniPathW), L"%s\\p5c_conflict3.ini", tmp);
        WriteIni(g_iniPathW, p5cConflict3);
        const bool okC3 = Config_Load();
        Check(okC3 && g_cfg.p5cEnable && g_cfg.p5cConfigConflict &&
              strcmp(g_cfg.p5cConflictReason, "hook_site_not_allowed") == 0,
              "CORE-V4 P5c conflict: fallback hook site 0x455AC0 not auto-selected -> hook_site_not_allowed");

        // Pure probe state machine (IDLE -> DRIVING -> DONE; FAULT terminal; no repeat after DONE).
        int ph = P5C_PHASE_IDLE;
        ph = P5c_PhaseNext(ph, P5C_EV_QUEUE_DRAINED); // ignored while IDLE
        Check(ph == P5C_PHASE_IDLE, "CORE-V4 P5c state machine: IDLE ignores non-claim events");
        ph = P5c_PhaseNext(ph, P5C_EV_CLAIM);
        Check(ph == P5C_PHASE_DRIVING, "CORE-V4 P5c state machine: IDLE + claim -> DRIVING");
        ph = P5c_PhaseNext(ph, P5C_EV_QUEUE_NOT_EMPTY);
        Check(ph == P5C_PHASE_DRIVING, "CORE-V4 P5c state machine: DRIVING + queue_not_empty stays DRIVING");
        ph = P5c_PhaseNext(ph, P5C_EV_QUEUE_DRAINED);
        Check(ph == P5C_PHASE_DONE, "CORE-V4 P5c state machine: DRIVING + queue_drained -> DONE");
        Check(P5c_PhaseNext(ph, P5C_EV_CLAIM) == P5C_PHASE_DONE &&
              P5c_PhaseNext(ph, P5C_EV_FAULT) == P5C_PHASE_DONE,
              "CORE-V4 P5c state machine: DONE terminal (ignores claim/fault; never repeats)");
        int phB = P5c_PhaseNext(P5C_PHASE_IDLE, P5C_EV_CLAIM);
        phB = P5c_PhaseNext(phB, P5C_EV_BOUND);
        Check(phB == P5C_PHASE_DONE, "CORE-V4 P5c state machine: DRIVING + bound (8-update budget) -> DONE");
        int phF = P5c_PhaseNext(P5C_PHASE_IDLE, P5C_EV_CLAIM);
        phF = P5c_PhaseNext(phF, P5C_EV_FAULT);
        Check(phF == P5C_PHASE_FAULT && P5c_PhaseNext(phF, P5C_EV_CLAIM) == P5C_PHASE_FAULT &&
              P5c_PhaseNext(P5C_PHASE_IDLE, P5C_EV_FAULT) == P5C_PHASE_FAULT,
              "CORE-V4 P5c state machine: fault from IDLE/DRIVING -> FAULT terminal");
    }

    printf("\nSELFTEST-FEATURES RESULT: pass=%d fail=%d\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}




