// AC4LivingCaribbean - logging, hashing, config (Phase 1 probe plugin).
#include "common.h"
#include "crash.h"

#include <bcrypt.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#ifndef BCRYPT_SUCCESS
#define BCRYPT_SUCCESS(Status) (((NTSTATUS)(Status)) >= 0)
#endif
#ifndef STATUS_SUCCESS
#define STATUS_SUCCESS ((NTSTATUS)0x00000000L)
#endif

namespace {

const DWORD kHashChunk = 1024 * 1024;

CRITICAL_SECTION g_cs;
volatile LONG g_csInit = 0;
HANDLE g_journal = INVALID_HANDLE_VALUE;
HANDLE g_plain = INVALID_HANDLE_VALUE;
DWORD g_pid = 0;

char g_plainPathUtf8[MAX_PATH * 4] = { 0 };
char g_journalPathUtf8[MAX_PATH * 4] = { 0 };

void AppendStr(char* buf, size_t cap, size_t* pos, const char* s)
{
    if (!s || *pos >= cap) return;
    size_t n = strlen(s);
    if (*pos + n >= cap) n = cap - *pos - 1;
    memcpy(buf + *pos, s, n);
    *pos += n;
    buf[*pos] = 0;
}

void AppendFmt(char* buf, size_t cap, size_t* pos, const char* fmt, ...)
{
    if (*pos >= cap) return;
    va_list ap;
    va_start(ap, fmt);
    int w = _vsnprintf_s(buf + *pos, cap - *pos, _TRUNCATE, fmt, ap);
    va_end(ap);
    if (w < 0) {
        *pos = cap - 1;
        buf[*pos] = 0;
    } else {
        *pos += (size_t)w;
    }
}

void WriteAll(HANDLE h, const char* data, size_t len)
{
    if (h == INVALID_HANDLE_VALUE || !data || len == 0) return;
    static char s_buf[20000];   // under g_cs; the Windows user name never goes into a log
    if (len <= sizeof(s_buf)) { memcpy(s_buf, data, len); Blank_User(s_buf, len); data = s_buf; }
    DWORD written = 0;
    WriteFile(h, data, (DWORD)len, &written, nullptr);   // no FlushFileBuffers: Windows keeps the data when only the game dies
}

void BuildJournalLine(char* out, size_t cap, const char* ts, const char* card, const char* check,
                      const char* event, const char* outcome, const char* fieldsJson)
{
    size_t pos = 0;
    out[0] = 0;
    AppendStr(out, cap, &pos, "{\"ts_utc\":\"");
    AppendStr(out, cap, &pos, ts);
    AppendFmt(out, cap, &pos,
              "\",\"pid\":%lu,\"module\":\"%s\",\"asi_sha256\":\"%s\",\"exe_sha256\":\"%s\","
              "\"card\":\"%s\",\"check\":\"%s\",\"event\":\"%s\",\"outcome\":\"%s\"",
              (unsigned long)g_pid, ACLC_MODULE_NAME, g_asiSha[0] ? g_asiSha : "(hash-failed)",
              g_exeSha[0] ? g_exeSha : "(hash-failed)",
              (card && card[0]) ? card : ACLC_CARD_NAME, check, event, outcome);
    if (fieldsJson && fieldsJson[0]) {
        AppendStr(out, cap, &pos, ",");
        AppendStr(out, cap, &pos, fieldsJson);
    }
    AppendStr(out, cap, &pos, "}\n");
}

bool HexNibble(wchar_t c, int* out)
{
    if (c >= L'0' && c <= L'9') { *out = (int)(c - L'0'); return true; }
    if (c >= L'a' && c <= L'f') { *out = 10 + (int)(c - L'a'); return true; }
    if (c >= L'A' && c <= L'F') { *out = 10 + (int)(c - L'A'); return true; }
    return false;
}

void TrimInPlaceW(wchar_t* s)
{
    if (!s) return;
    // Strip trailing comment (; or #) first, then trim whitespace and surrounding quotes.
    for (wchar_t* p = s; *p; ++p) {
        if (*p == L';' || *p == L'#') { *p = 0; break; }
    }
    size_t len = wcslen(s);
    while (len > 0 && (s[len - 1] == L' ' || s[len - 1] == L'\t' || s[len - 1] == L'\r' ||
                       s[len - 1] == L'\n' || s[len - 1] == L'"')) {
        s[--len] = 0;
    }
    size_t start = 0;
    while (s[start] == L' ' || s[start] == L'\t' || s[start] == L'"') ++start;
    if (start > 0) {
        size_t n = wcslen(s + start);
        memmove(s, s + start, (n + 1) * sizeof(wchar_t));
    }
}

#include "ini_release.inl"
bool g_releaseDefaults = false;
#ifdef ALC_TESTBUILD   // N29r: <log folder>\settings-used.txt, every setting asked for and its answer: a test run has to have the release's own
struct Used { wchar_t s[24], k[48], v[72]; }; Used g_used[400]; volatile LONG g_usedN = 0; SRWLOCK g_usedLock = SRWLOCK_INIT;
void NoteUsed(const wchar_t* s, const wchar_t* k, const wchar_t* v) { AcquireSRWLockExclusive(&g_usedLock); int i = 0; for (; i < g_usedN; ++i) if (!_wcsicmp(g_used[i].s, s) && !_wcsicmp(g_used[i].k, k)) break; if (i == g_usedN && i < 400) { wcsncpy_s(g_used[i].s, s, _TRUNCATE); wcsncpy_s(g_used[i].k, k, _TRUNCATE); wcsncpy_s(g_used[i].v, v[0] ? v : L"(as in the code)", _TRUNCATE); InterlockedIncrement(&g_usedN); } ReleaseSRWLockExclusive(&g_usedLock); }
#endif
bool ReadIniW(const wchar_t* section, const wchar_t* key, wchar_t* out, DWORD capChars)
{
    if (!out || capChars == 0) return false;
    out[0] = 0;
    GetPrivateProfileStringW(section, key, L"", out, capChars, g_iniPathW);
    TrimInPlaceW(out);
    if (!out[0] && g_releaseDefaults) for (const auto& r : kRelease) if (!_wcsicmp(r.section, section) && !_wcsicmp(r.key, key)) { wcsncpy_s(out, capChars, r.value, _TRUNCATE); break; }
#ifdef ALC_TESTBUILD
    NoteUsed(section, key, out);
#endif
    return out[0] != 0;
}

int IniIntW(const wchar_t* section, const wchar_t* key, int defVal)
{
    wchar_t buf[128];
    if (!ReadIniW(section, key, buf, (DWORD)(sizeof(buf) / sizeof(buf[0])))) return defVal;
    wchar_t* end = nullptr;
    int base = 10;
    const wchar_t* p = buf;
    if (p[0] == L'0' && (p[1] == L'x' || p[1] == L'X')) base = 16;
    long v = wcstol(buf, &end, base);
    if (end == buf) return defVal;
    return (int)v;
}

float IniFloatW(const wchar_t* section, const wchar_t* key, float defVal)
{
    wchar_t buf[128];
    if (!ReadIniW(section, key, buf, (DWORD)(sizeof(buf) / sizeof(buf[0])))) return defVal;
    wchar_t* end = nullptr;
    double v = wcstod(buf, &end);
    if (end == buf) return defVal;
    if (v != v || v > 1e9 || v < -1e9) return defVal;
    return (float)v;
}

}  // namespace

// ---- util -----------------------------------------------------------------------------------
void Utf8FromWide(const wchar_t* in, char* out, size_t cap)
{
    if (!out || cap == 0) return;
    out[0] = 0;
    if (!in) return;
    int n = WideCharToMultiByte(CP_UTF8, 0, in, -1, out, (int)cap, nullptr, nullptr);
    if (n <= 0) {
        out[0] = 0;
        return;
    }
    out[cap - 1] = 0;
}

void JsonEscape(const char* in, char* out, size_t cap)
{
    if (!out || cap == 0) return;
    size_t o = 0;
    out[0] = 0;
    if (!in) return;
    for (const unsigned char* p = (const unsigned char*)in; *p && o + 7 < cap; ++p) {
        unsigned char c = *p;
        if (c == '"' || c == '\\') {
            out[o++] = '\\';
            out[o++] = (char)c;
        } else if (c == '\n') {
            out[o++] = '\\'; out[o++] = 'n';
        } else if (c == '\r') {
            out[o++] = '\\'; out[o++] = 'r';
        } else if (c == '\t') {
            out[o++] = '\\'; out[o++] = 't';
        } else if (c < 0x20) {
            o += (size_t)_snprintf_s(out + o, cap - o, _TRUNCATE, "\\u%04x", (unsigned)c);
        } else {
            out[o++] = (char)c;
        }
    }
    out[o] = 0;
}

void UtcNowIso(char out[32])
{
    SYSTEMTIME st;
    GetSystemTime(&st);
    _snprintf_s(out, 32, _TRUNCATE, "%04u-%02u-%02uT%02u:%02u:%02u.%03uZ",
                (unsigned)st.wYear, (unsigned)st.wMonth, (unsigned)st.wDay,
                (unsigned)st.wHour, (unsigned)st.wMinute, (unsigned)st.wSecond,
                (unsigned)st.wMilliseconds);
}

void FileTimeToIso(const FILETIME* ft, char out[32])
{
    SYSTEMTIME st;
    ZeroMemory(&st, sizeof(st));
    if (ft && FileTimeToSystemTime(ft, &st)) {
        _snprintf_s(out, 32, _TRUNCATE, "%04u-%02u-%02uT%02u:%02u:%02u.%03uZ",
                    (unsigned)st.wYear, (unsigned)st.wMonth, (unsigned)st.wDay,
                    (unsigned)st.wHour, (unsigned)st.wMinute, (unsigned)st.wSecond,
                    (unsigned)st.wMilliseconds);
    } else {
        UtcNowIso(out);
    }
}

void NormaliseHexLower(const char* in, char out[65])
{
    out[0] = 0;
    if (!in) return;
    size_t n = strlen(in);
    if (n != 64) return;
    for (size_t i = 0; i < 64; ++i) {
        char c = in[i];
        if (c >= 'A' && c <= 'F') c = (char)(c - 'A' + 'a');
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return;
        out[i] = c;
    }
    out[64] = 0;
}

bool IsValidSha256Hex(const char* s)
{
    char tmp[65];
    NormaliseHexLower(s, tmp);
    return tmp[0] != 0;
}

bool Gate_Decide(const Config& cfg, const char* actualExeSha, char expectedOut[65],
                 const char** sourceOut)
{
    const char* src = "default";
    if (cfg.gateTestMismatch) {
        if (cfg.hasOverride) {
            strcpy_s(expectedOut, 65, cfg.overrideSha);
            src = "override";
        } else {
            strcpy_s(expectedOut, 65, ACLC_ZERO_SHA256);
            src = "mismatch_zero";
        }
    } else if (cfg.hasOverride) {
        strcpy_s(expectedOut, 65, cfg.overrideSha);
        src = "override";
    } else if (cfg.expectedExeSha[0]) {
        strcpy_s(expectedOut, 65, cfg.expectedExeSha);
        src = "ini";
    } else {
        strcpy_s(expectedOut, 65, ACLC_KNOWN_EXE_SHA256);
        src = "default";
    }
    if (sourceOut) *sourceOut = src;
    if (!actualExeSha || strlen(actualExeSha) != 64) return false;
    return _stricmp(expectedOut, actualExeSha) == 0;
}

// ---- SHA-256 (BCrypt CNG, streamed, same approach as co-op build_gate.cpp) ------------------
bool Sha256FileW(const wchar_t* path, char hex[65])
{
    if (!hex) return false;
    hex[0] = 0;
    if (!path) return false;

    HANDLE file = CreateFileW(path, GENERIC_READ,
                              FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                              nullptr, OPEN_EXISTING,
                              FILE_ATTRIBUTE_NORMAL | FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;

    BCRYPT_ALG_HANDLE alg = nullptr;
    BCRYPT_HASH_HANDLE hash = nullptr;
    PUCHAR obj = nullptr;
    PUCHAR buf = nullptr;
    bool ok = false;

    do {
        if (!BCRYPT_SUCCESS(BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, nullptr, 0)))
            break;
        DWORD objLen = 0, written = 0;
        if (!BCRYPT_SUCCESS(BCryptGetProperty(alg, BCRYPT_OBJECT_LENGTH, (PUCHAR)&objLen,
                                              sizeof(objLen), &written, 0)))
            break;
        obj = (PUCHAR)HeapAlloc(GetProcessHeap(), 0, objLen);
        buf = (PUCHAR)HeapAlloc(GetProcessHeap(), 0, kHashChunk);
        if (!obj || !buf) break;
        if (!BCRYPT_SUCCESS(BCryptCreateHash(alg, &hash, obj, objLen, nullptr, 0, 0))) break;

        bool readOk = true;
        for (;;) {
            DWORD got = 0;
            if (!ReadFile(file, buf, kHashChunk, &got, nullptr)) { readOk = false; break; }
            if (got == 0) break;
            if (!BCRYPT_SUCCESS(BCryptHashData(hash, buf, got, 0))) { readOk = false; break; }
        }
        if (!readOk) break;

        BYTE digest[32] = { 0 };
        if (!BCRYPT_SUCCESS(BCryptFinishHash(hash, digest, (ULONG)sizeof(digest), 0))) break;
        static const char* kHex = "0123456789abcdef";
        for (int i = 0; i < 32; ++i) {
            hex[i * 2] = kHex[(digest[i] >> 4) & 0xF];
            hex[i * 2 + 1] = kHex[digest[i] & 0xF];
        }
        hex[64] = 0;
        ok = true;
    } while (0);

    if (hash) BCryptDestroyHash(hash);
    if (obj) HeapFree(GetProcessHeap(), 0, obj);
    if (buf) HeapFree(GetProcessHeap(), 0, buf);
    if (alg) BCryptCloseAlgorithmProvider(alg, 0);
    CloseHandle(file);
    return ok;
}

// ---- directory creation ----------------------------------------------------------------------
bool CreateDirRecursiveW(const wchar_t* path)
{
    if (!path || !path[0]) return false;
    if (GetFileAttributesW(path) != INVALID_FILE_ATTRIBUTES) {
        DWORD a = GetFileAttributesW(path);
        return (a != INVALID_FILE_ATTRIBUTES) && ((a & FILE_ATTRIBUTE_DIRECTORY) != 0);
    }
    wchar_t tmp[MAX_PATH * 2];
    size_t n = wcslen(path);
    if (n >= sizeof(tmp) / sizeof(tmp[0])) return false;
    memcpy(tmp, path, (n + 1) * sizeof(wchar_t));
    for (size_t i = 1; i <= n; ++i) {
        if (tmp[i] == L'\\' || tmp[i] == L'/' || tmp[i] == 0) {
            wchar_t saved = tmp[i];
            tmp[i] = 0;
            if (tmp[0] && !(wcslen(tmp) == 2 && tmp[1] == L':')) {
                CreateDirectoryW(tmp, nullptr);
            }
            tmp[i] = saved;
            if (saved == 0) break;
        }
    }
    DWORD attr = GetFileAttributesW(path);
    return (attr != INVALID_FILE_ATTRIBUTES) && ((attr & FILE_ATTRIBUTE_DIRECTORY) != 0);
}

// ---- config ----------------------------------------------------------------------------------
bool g_noSave = false;   // N26: no folder for the state files could be made
bool Config_Load()
{
    ZeroMemory(&g_cfg, sizeof(g_cfg));
    g_cfg.candidate = CAND_NONE;

    if (!g_releaseDefaults && GetFileAttributesW(g_iniPathW) == INVALID_FILE_ATTRIBUTES) return false;

    wchar_t wbuf[MAX_PATH * 2];
    char ubuf[MAX_PATH * 8];

    if (ReadIniW(L"Core", L"ExpectedExeSha256", wbuf, (DWORD)(sizeof(wbuf) / sizeof(wbuf[0])))) {
        Utf8FromWide(wbuf, ubuf, sizeof(ubuf));
        NormaliseHexLower(ubuf, g_cfg.expectedExeSha);
    }
    if (ReadIniW(L"Core", L"ExpectedExeSha256Override", wbuf, (DWORD)(sizeof(wbuf) / sizeof(wbuf[0])))) {
        Utf8FromWide(wbuf, ubuf, sizeof(ubuf));
        NormaliseHexLower(ubuf, g_cfg.overrideSha);
        g_cfg.hasOverride = g_cfg.overrideSha[0] != 0;
    }

    const int gateMismatch = IniIntW(L"Core", L"GateTestMismatch", 0);
    const int p12Mismatch = IniIntW(L"Probe", L"P1_2_GateMismatch", 0);
    g_cfg.gateTestMismatch = (gateMismatch != 0) || (p12Mismatch != 0);

    if (ReadIniW(L"Core", L"LogDir", wbuf, (DWORD)(sizeof(wbuf) / sizeof(wbuf[0])))) {
        wcsncpy_s(g_logDirW, _countof(g_logDirW), wbuf, _TRUNCATE);
        Utf8FromWide(g_logDirW, g_logDirUtf8, sizeof(g_logDirUtf8));
    } else {
        // N26: no LogDir in the ini = the player's own data folder; if that cannot be made, logs go to the temp folder and nothing is saved
        wchar_t base[MAX_PATH] = L"";
        g_logDirW[0] = 0; g_logDirUtf8[0] = 0;
        for (int k = 0; k < 2 && !g_logDirW[0]; ++k) {
            const DWORD n = GetEnvironmentVariableW(k ? L"TEMP" : L"LOCALAPPDATA", base, _countof(base));
            if (!n || n >= _countof(base) - 80) continue;
            wchar_t d[MAX_PATH * 2]; swprintf_s(d, _countof(d), L"%s\\LivingCaribbean\\logs", base);
            if (!CreateDirRecursiveW(d)) continue;
            wcscpy_s(g_logDirW, _countof(g_logDirW), d); Utf8FromWide(g_logDirW, g_logDirUtf8, sizeof(g_logDirUtf8));
            wchar_t s[MAX_PATH * 2]; swprintf_s(s, _countof(s), L"%s\\LivingCaribbean\\state", base);
            g_noSave = k == 1 || !CreateDirRecursiveW(s);
        }
    }

    if (ReadIniW(L"Probe", L"Card", wbuf, (DWORD)(sizeof(wbuf) / sizeof(wbuf[0])))) {
        Utf8FromWide(wbuf, g_cfg.card, sizeof(g_cfg.card));
    }
    g_cfg.p1_1 = IniIntW(L"Probe", L"P1_1_Enable", 0) != 0;
    g_cfg.p1_4 = IniIntW(L"Probe", L"P1_4_Enable", 0) != 0;
    g_cfg.allFeatureSubsystems = IniIntW(L"Probe", L"AllFeatureSubsystems", 0) != 0;
    g_cfg.actionKeyVk = IniIntW(L"Probe", L"ActionKeyVK", 0);
    if (g_cfg.actionKeyVk < 0 || g_cfg.actionKeyVk > 255) g_cfg.actionKeyVk = 0;

    if (ReadIniW(L"Probe", L"P1_3_Candidate", wbuf, (DWORD)(sizeof(wbuf) / sizeof(wbuf[0])))) {
        Utf8FromWide(wbuf, g_cfg.candidateRaw, sizeof(g_cfg.candidateRaw));
    } else {
        g_cfg.candidateRaw[0] = 0;
    }
    for (char* p = g_cfg.candidateRaw; *p; ++p) {
        if (*p >= 'A' && *p <= 'Z') *p = (char)(*p - 'A' + 'a');
    }
    if (g_cfg.candidateRaw[0] == 0 || strcmp(g_cfg.candidateRaw, "none") == 0) {
        g_cfg.candidate = CAND_NONE;
    } else if (strcmp(g_cfg.candidateRaw, "event_send") == 0) {
        g_cfg.candidate = CAND_EVENT_SEND;
    } else if (strcmp(g_cfg.candidateRaw, "damage_reaction") == 0) {
        g_cfg.candidate = CAND_DAMAGE_REACTION;
    } else if (strcmp(g_cfg.candidateRaw, "health_setter") == 0) {
        g_cfg.candidate = CAND_HEALTH_SETTER;
    } else if (strcmp(g_cfg.candidateRaw, "player_health_setter") == 0) {
        g_cfg.candidate = CAND_PLAYER_HEALTH_SETTER;
    } else {
        g_cfg.candidate = -1; // unknown -> reported as error, no hook
    }

    // ---- CORE-V2 keys (all default off / safe; existing P1 configs unaffected) ----------------
    g_cfg.p2EnablePresent = ReadIniW(L"Probe", L"P2_Enable", wbuf, (DWORD)(sizeof(wbuf) / sizeof(wbuf[0])));
    g_cfg.p2Enable = IniIntW(L"Probe", L"P2_Enable", 0) != 0;
    g_cfg.p2AutoSpawn = IniIntW(L"Probe", L"P2_AutoSpawn", 0) != 0;
    g_cfg.p2SpawnKeyVk = IniIntW(L"Probe", L"P2_SpawnKeyVK", 0);
    if (g_cfg.p2SpawnKeyVk < 0 || g_cfg.p2SpawnKeyVk > 255) g_cfg.p2SpawnKeyVk = 0;
    g_cfg.p2DespawnKeyVk = IniIntW(L"Probe", L"P2_DespawnKeyVK", 0);
    if (g_cfg.p2DespawnKeyVk < 0 || g_cfg.p2DespawnKeyVk > 255) g_cfg.p2DespawnKeyVk = 0;
    g_cfg.p2OffsetX = 2.0f;
    g_cfg.p2OffsetY = 0.0f;
    g_cfg.p2OffsetZ = 0.0f;
    // Frozen P2 card alias: P2_1_RequestedOffset=2.0,0.0,0.0 (individual P2_Offset* keys win).
    if (ReadIniW(L"Probe", L"P2_1_RequestedOffset", wbuf, (DWORD)(sizeof(wbuf) / sizeof(wbuf[0])))) {
        char ob[128];
        Utf8FromWide(wbuf, ob, sizeof(ob));
        float ox = 2.0f, oy = 0.0f, oz = 0.0f;
        if (sscanf_s(ob, "%f,%f,%f", &ox, &oy, &oz) == 3) {
            g_cfg.p2OffsetX = ox; g_cfg.p2OffsetY = oy; g_cfg.p2OffsetZ = oz;
            g_cfg.p2CardRequested = true;
        }
    }
    g_cfg.p2OffsetX = IniFloatW(L"Probe", L"P2_OffsetX", g_cfg.p2OffsetX);
    g_cfg.p2OffsetY = IniFloatW(L"Probe", L"P2_OffsetY", g_cfg.p2OffsetY);
    g_cfg.p2OffsetZ = IniFloatW(L"Probe", L"P2_OffsetZ", g_cfg.p2OffsetZ);

    // Frozen P2 card keys: P2_1_Route / P2_1_HoldSeconds / P2_2_FightSettingsProbe / P2_3_Cycles.
    if (ReadIniW(L"Probe", L"P2_1_Route", wbuf, (DWORD)(sizeof(wbuf) / sizeof(wbuf[0])))) {
        Utf8FromWide(wbuf, g_cfg.p2Route, sizeof(g_cfg.p2Route));
        for (char* p = g_cfg.p2Route; *p; ++p) if (*p >= 'A' && *p <= 'Z') *p = (char)(*p - 'A' + 'a');
        g_cfg.p2RoutePresent = true;
        g_cfg.p2CardRequested = true;
        if (strcmp(g_cfg.p2Route, "cached_builder_clone") == 0) g_cfg.p2Enable = true;
        else if (g_cfg.p2Route[0]) g_cfg.p2Enable = true; // request recorded; spawn refuses unsupported route
    }
    g_cfg.p2HoldSeconds = IniIntW(L"Probe", L"P2_1_HoldSeconds", 0);
    g_cfg.p2FightSettingsProbe = IniIntW(L"Probe", L"P2_2_FightSettingsProbe", 0);
    g_cfg.p2Cycles = IniIntW(L"Probe", L"P2_3_Cycles", 0);
    if (g_cfg.p2FightSettingsProbe || g_cfg.p2Cycles) g_cfg.p2CardRequested = true;
    // Frozen P2 card configs have no P2_AutoSpawn key; P2_1_Route implies auto-spawn unless
    // P2_AutoSpawn is explicitly given.
    if (g_cfg.p2RoutePresent &&
        !ReadIniW(L"Probe", L"P2_AutoSpawn", wbuf, (DWORD)(sizeof(wbuf) / sizeof(wbuf[0])))) {
        g_cfg.p2AutoSpawn = true;
    }
    g_cfg.legacyPadIdHook = 1;
    if (ReadIniW(L"Probe", L"LegacyPadIdHook", wbuf, (DWORD)(sizeof(wbuf) / sizeof(wbuf[0])))) {
        g_cfg.legacyPadIdHookPresent = true;
        wchar_t* end = nullptr;
        long v = wcstol(wbuf, &end, 10);
        if (end != wbuf) g_cfg.legacyPadIdHook = (int)v;
    }

    g_cfg.observeEnablePresent = ReadIniW(L"Probe", L"Observe_Enable", wbuf, (DWORD)(sizeof(wbuf) / sizeof(wbuf[0])));
    g_cfg.snapshotEnablePresent = ReadIniW(L"Probe", L"Snapshot_Enable", wbuf, (DWORD)(sizeof(wbuf) / sizeof(wbuf[0])));
    g_cfg.observeEnable = IniIntW(L"Probe", L"Observe_Enable", 0) != 0;
    g_cfg.observeEventSend = IniIntW(L"Probe", L"Observe_EventSend", 0) != 0;
    g_cfg.snapshotEnable = IniIntW(L"Probe", L"Snapshot_Enable", 0) != 0;

    // Frozen P3 card aliases: P3_1_Enable=1 implies P2 clone auto-spawn + Observer + snapshot.
    g_cfg.p3ObserveSeconds = 30;
    strcpy_s(g_cfg.p3ObserveMethod, sizeof(g_cfg.p3ObserveMethod), "poll");
    if (ReadIniW(L"Probe", L"P3_SpawnRoute", wbuf, (DWORD)(sizeof(wbuf) / sizeof(wbuf[0])))) {
        Utf8FromWide(wbuf, g_cfg.p3SpawnRoute, sizeof(g_cfg.p3SpawnRoute));
        for (char* p = g_cfg.p3SpawnRoute; *p; ++p) if (*p >= 'A' && *p <= 'Z') *p = (char)(*p - 'A' + 'a');
    }
    g_cfg.p3Requested = IniIntW(L"Probe", L"P3_1_Enable", 0) != 0;
    g_cfg.p3ObserveSeconds = IniIntW(L"Probe", L"P3_1_ObserveSeconds", 30);
    if (g_cfg.p3ObserveSeconds < 0 || g_cfg.p3ObserveSeconds > 3600) g_cfg.p3ObserveSeconds = 30;
    g_cfg.p3ScriptedAggro = IniIntW(L"Probe", L"P3_2_ScriptedAggro", 0);
    g_cfg.p3PatrolObserve = IniIntW(L"Probe", L"P3_3_PatrolObserve", 0);
    if (ReadIniW(L"Probe", L"P3_ObserveMethod", wbuf, (DWORD)(sizeof(wbuf) / sizeof(wbuf[0])))) {
        Utf8FromWide(wbuf, g_cfg.p3ObserveMethod, sizeof(g_cfg.p3ObserveMethod));
        for (char* p = g_cfg.p3ObserveMethod; *p; ++p) if (*p >= 'A' && *p <= 'Z') *p = (char)(*p - 'A' + 'a');
    }
    if (g_cfg.p3Requested) {
        g_cfg.p2Enable = true;
        g_cfg.p2AutoSpawn = true;
        g_cfg.observeEnable = true;
        g_cfg.snapshotEnable = true;
    }

    g_cfg.p4EnablePresent = ReadIniW(L"Probe", L"P4_Enable", wbuf, (DWORD)(sizeof(wbuf) / sizeof(wbuf[0])));
    g_cfg.p4Enable = IniIntW(L"Probe", L"P4_Enable", 0) != 0;
    g_cfg.p4ReadKeyVk = IniIntW(L"Probe", L"P4_ReadKeyVK", 0);
    if (g_cfg.p4ReadKeyVk < 0 || g_cfg.p4ReadKeyVk > 255) g_cfg.p4ReadKeyVk = 0;
    // Frozen P4 card aliases.
    g_cfg.p4ReadRequested = IniIntW(L"Probe", L"P4_1_ReadNotoriety", 0) != 0;
    if (g_cfg.p4ReadRequested) g_cfg.p4Enable = true;
    g_cfg.p4WriteRequested = IniIntW(L"Probe", L"P4_2_WriteNotoriety", 0) != 0;
    g_cfg.p4WriteDelta = IniIntW(L"Probe", L"P4_2_Delta", 1);
    g_cfg.p4FactionRequested = IniIntW(L"Probe", L"P4_3_FactionRead", 0) != 0;
    g_cfg.p4TimeRequested = IniIntW(L"Probe", L"P4_4_TimeRoundTrip", 0) != 0;
    g_cfg.p4DeltaHours = IniFloatW(L"Probe", L"P4_4_DeltaHours", 6.0f);

    g_cfg.p6Enable = IniIntW(L"Probe", L"P6_Enable", 0) != 0;
    g_cfg.p6AutoSave = IniIntW(L"Probe", L"P6_AutoSave", 0) != 0;
    g_cfg.p6SaveKeyVk = IniIntW(L"Probe", L"P6_SaveKeyVK", 0);
    if (g_cfg.p6SaveKeyVk < 0 || g_cfg.p6SaveKeyVk > 255) g_cfg.p6SaveKeyVk = 0;
    if (ReadIniW(L"Probe", L"P6_Note", wbuf, (DWORD)(sizeof(wbuf) / sizeof(wbuf[0])))) {
        Utf8FromWide(wbuf, g_cfg.p6Note, sizeof(g_cfg.p6Note));
    }
    if (g_cfg.p6Note[0] == 0) strcpy_s(g_cfg.p6Note, sizeof(g_cfg.p6Note), "probe");

    // Frozen P6 card aliases: P6_SidecarPath / P6_TriggerKey / P6_1_StateWrite / P6_2_FallbackCase /
    // P6_3_SaveSlotHint / P6_4_HashOnly.
    wchar_t cardSidecarPath[MAX_PATH * 2] = { 0 };
    if (ReadIniW(L"Probe", L"P6_SidecarPath", wbuf, (DWORD)(sizeof(wbuf) / sizeof(wbuf[0])))) {
        wcsncpy_s(cardSidecarPath, _countof(cardSidecarPath), wbuf, _TRUNCATE);
        g_cfg.p6SidecarPathAlias = cardSidecarPath[0] != 0;
        g_cfg.p6Enable = true;
    }
    {
        const int cardTrigger = IniIntW(L"Probe", L"P6_TriggerKey", -1);
        if (cardTrigger >= 0) {
            if (cardTrigger > 0 && cardTrigger <= 255) {
                g_cfg.p6TriggerIsCardKey = true;
                if (g_cfg.p6SaveKeyVk == 0) g_cfg.p6SaveKeyVk = cardTrigger;
            }
            g_cfg.p6Enable = true;
        }
    }
    if (IniIntW(L"Probe", L"P6_1_StateWrite", 0) != 0) g_cfg.p6Enable = true;
    if (ReadIniW(L"Probe", L"P6_2_FallbackCase", wbuf, (DWORD)(sizeof(wbuf) / sizeof(wbuf[0])))) {
        Utf8FromWide(wbuf, g_cfg.p6FallbackCase, sizeof(g_cfg.p6FallbackCase));
    }
    g_cfg.p6SaveSlotHint = IniIntW(L"Probe", L"P6_3_SaveSlotHint", 0) != 0;
    g_cfg.p6HashOnly = IniIntW(L"Probe", L"P6_4_HashOnly", 0) != 0;

    // ---- CORE-V2B P5 overlay keys (frozen P5 card names + P5_Enable/Overlay_Enable aliases) --
    strcpy_s(g_cfg.p5Adapter, sizeof(g_cfg.p5Adapter), "");
    g_cfg.p5AdapterSupported = false;
    {
        bool hasAdapter = false;
        if (ReadIniW(L"Probe", L"P5_Adapter", wbuf, (DWORD)(sizeof(wbuf) / sizeof(wbuf[0])))) {
            Utf8FromWide(wbuf, g_cfg.p5Adapter, sizeof(g_cfg.p5Adapter));
            for (char* p = g_cfg.p5Adapter; *p; ++p) if (*p >= 'A' && *p <= 'Z') *p = (char)(*p - 'A' + 'a');
            hasAdapter = true;
            if (strcmp(g_cfg.p5Adapter, "imgui_present") == 0) {
                g_cfg.p5Enable = true;
                g_cfg.p5AdapterSupported = true;
            } else if (strcmp(g_cfg.p5Adapter, "none") == 0 || strcmp(g_cfg.p5Adapter, "off") == 0 ||
                       strcmp(g_cfg.p5Adapter, "disabled") == 0 || g_cfg.p5Adapter[0] == 0) {
                g_cfg.p5Enable = false;
                g_cfg.p5AdapterSupported = false;
            } else {
                g_cfg.p5Enable = true;      // requested but unsupported adapter -> fail config
                g_cfg.p5AdapterSupported = false;
            }
        }
        const int p5En = IniIntW(L"Probe", L"P5_Enable", 0);
        const int overlayEn = IniIntW(L"Probe", L"Overlay_Enable", 0);
        if (p5En != 0 || overlayEn != 0) {
            g_cfg.p5Enable = true;
            if (!hasAdapter) {
                strcpy_s(g_cfg.p5Adapter, sizeof(g_cfg.p5Adapter), "imgui_present");
                g_cfg.p5AdapterSupported = true;
            }
        }
    }
    g_cfg.p5AutoTriggerMs = IniIntW(L"Probe", L"P5_1_AutoTriggerAtInWorldMs", 0);
    if (g_cfg.p5AutoTriggerMs < 0 || g_cfg.p5AutoTriggerMs > 3600000) g_cfg.p5AutoTriggerMs = 0;
    g_cfg.p5TriggerKey = IniIntW(L"Probe", L"P5_TriggerKey", 0x4E);
    if (g_cfg.p5TriggerKey < 0 || g_cfg.p5TriggerKey > 255) g_cfg.p5TriggerKey = 0x4E;
    if (ReadIniW(L"Probe", L"P5_NoticeText", wbuf, (DWORD)(sizeof(wbuf) / sizeof(wbuf[0])))) {
        Utf8FromWide(wbuf, g_cfg.p5NoticeText, sizeof(g_cfg.p5NoticeText));
    }
    if (g_cfg.p5NoticeText[0] == 0) strcpy_s(g_cfg.p5NoticeText, sizeof(g_cfg.p5NoticeText), "LC-P5-NOTICE-01");
    g_cfg.p5NoticeDurationMs = IniIntW(L"Probe", L"P5_NoticeDurationMs", 3000);
    if (g_cfg.p5NoticeDurationMs < 50 || g_cfg.p5NoticeDurationMs > 600000) g_cfg.p5NoticeDurationMs = 3000;
    g_cfg.p5NoticeFadeMs = IniIntW(L"Probe", L"P5_NoticeFadeMs", 500);
    if (g_cfg.p5NoticeFadeMs < 0 || g_cfg.p5NoticeFadeMs > 60000) g_cfg.p5NoticeFadeMs = 500;
    g_cfg.p5Cycles = IniIntW(L"Probe", L"P5_2_Cycles", 0);
    if (g_cfg.p5Cycles < 0 || g_cfg.p5Cycles > 100) g_cfg.p5Cycles = 0;
    g_cfg.p5CyclesDurationMs = IniIntW(L"Probe", L"P5_2_NoticeDurationMs", 1500);
    if (g_cfg.p5CyclesDurationMs < 50 || g_cfg.p5CyclesDurationMs > 600000) g_cfg.p5CyclesDurationMs = 1500;
    g_cfg.p5CyclesFadeMs = IniIntW(L"Probe", L"P5_2_NoticeFadeMs", 300);
    if (g_cfg.p5CyclesFadeMs < 0 || g_cfg.p5CyclesFadeMs > 60000) g_cfg.p5CyclesFadeMs = 300;

    // ---- CORE-V4 P5c native-HUD probe keys (default off; P5c-only mode) ---------------------
    g_cfg.p5cEnable = IniIntW(L"Probe", L"P5c_Enable", 0) != 0;
    g_cfg.p5cText[0] = 0;
    if (ReadIniW(L"Probe", L"P5c_Text", wbuf, (DWORD)(sizeof(wbuf) / sizeof(wbuf[0])))) {
        wcsncpy_s(g_cfg.p5cText, _countof(g_cfg.p5cText), wbuf, _TRUNCATE);
    }
    if (g_cfg.p5cText[0] == 0) {
        wcsncpy_s(g_cfg.p5cText, _countof(g_cfg.p5cText), L"WANTED: Tier 1 heat 19", _TRUNCATE);
    }
    if (wcslen(g_cfg.p5cText) > 120) g_cfg.p5cText[120] = 0;
    g_cfg.p5cDurationSec = P5c_ClampDurationSec(IniFloatW(L"Probe", L"P5c_DurationSec", 4.0f));
    g_cfg.p5cDelayAfterWorldSec = P5c_ClampDelaySec(IniIntW(L"Probe", L"P5c_DelayAfterWorldSec", 3));
    g_cfg.p5cReadyTimeoutSec = P5c_ClampReadyTimeoutSec(IniIntW(L"Probe", L"P5c_ReadyTimeoutSec", 120));
    g_cfg.p5cScreenshotNote[0] = 0;
    if (ReadIniW(L"Probe", L"P5c_ScreenshotNote", wbuf, (DWORD)(sizeof(wbuf) / sizeof(wbuf[0])))) {
        Utf8FromWide(wbuf, g_cfg.p5cScreenshotNote, sizeof(g_cfg.p5cScreenshotNote));
    }
    if (g_cfg.p5cScreenshotNote[0] == 0) {
        strcpy_s(g_cfg.p5cScreenshotNote, sizeof(g_cfg.p5cScreenshotNote),
                 "P5c native HUD notice shot at notice+~1.5s");
    }
    strcpy_s(g_cfg.p5cHookSite, sizeof(g_cfg.p5cHookSite), "0x45C130");
    if (ReadIniW(L"Probe", L"P5c_HookSite", wbuf, (DWORD)(sizeof(wbuf) / sizeof(wbuf[0])))) {
        Utf8FromWide(wbuf, g_cfg.p5cHookSite, sizeof(g_cfg.p5cHookSite));
    }
    g_cfg.p5cConfigConflict = false;
    g_cfg.p5cConflictReason[0] = 0;

    g_cfg.hasStatePath = false;
    g_cfg.statePathW[0] = 0;
    if (ReadIniW(L"Core", L"StatePath", wbuf, (DWORD)(sizeof(wbuf) / sizeof(wbuf[0])))) {
        wcsncpy_s(g_cfg.statePathW, _countof(g_cfg.statePathW), wbuf, _TRUNCATE);
        g_cfg.hasStatePath = g_cfg.statePathW[0] != 0;
    } else if (cardSidecarPath[0]) {
        wcsncpy_s(g_cfg.statePathW, _countof(g_cfg.statePathW), cardSidecarPath, _TRUNCATE);
        g_cfg.hasStatePath = true;
    }
    if (!g_cfg.hasStatePath) {
        // Default: the player's own data folder, never the game folder. If that cannot be made: no path, nothing is saved.
        wchar_t base[MAX_PATH] = L"", d[MAX_PATH * 2];
        const DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", base, _countof(base));
        if (n && n < _countof(base) - 80) {
            swprintf_s(d, _countof(d), L"%s\\LivingCaribbean\\state", base);
            if (CreateDirRecursiveW(d)) { swprintf_s(g_cfg.statePathW, _countof(g_cfg.statePathW), L"%s\\living-caribbean-state.json", d); g_cfg.hasStatePath = true; }
        }
    }

    // ---- CORE-V3 Phase 3 [Features] keys (all default off / safe; no legacy key collisions) ---
    {
        // Defaults first (also used when the section/key is absent).
        g_cfg.featureSeed = 7331;
        g_cfg.featurePanelKeyVk = 0;
        g_cfg.featureNoticeDurationMs = 4000;
        g_cfg.featureNoticeFadeMs = 500;
        g_cfg.featurePanelLines = 64;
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
        g_cfg.contractsSeed = 4242;
        g_cfg.contractsLand = false;
        g_cfg.contractsRewardSoldiers = 400;
        g_cfg.contractsAcceptKeyVk = 0;
        g_cfg.contractsAbandonKeyVk = 0;
        strcpy_s(g_cfg.empireCurrentTerritory, sizeof(g_cfg.empireCurrentTerritory), "havana");
        g_cfg.empireFlipThreshold = 100;
        g_cfg.empireInfluencePerContract = 40;
        g_cfg.empireInfluencePerHunterKill = 25;
        g_cfg.empireBrotherhoodHeatDecayMult = 0.5f;
        g_cfg.empireBrotherhoodRewardMult = 1.25f;
        g_cfg.empireCycleKeyVk = 0;
        g_cfg.empireShowPanelOnFlip = true;

        g_cfg.featureSeed = IniIntW(L"Features", L"Feature_Seed", g_cfg.featureSeed);
        g_cfg.featurePanelKeyVk = IniIntW(L"Features", L"Feature_PanelKeyVK", 0);
        if (g_cfg.featurePanelKeyVk < 0 || g_cfg.featurePanelKeyVk > 255) g_cfg.featurePanelKeyVk = 0;
        g_cfg.featureNoticeDurationMs = IniIntW(L"Features", L"Feature_NoticeDurationMs", 4000);
        if (g_cfg.featureNoticeDurationMs < 50 || g_cfg.featureNoticeDurationMs > 600000)
            g_cfg.featureNoticeDurationMs = 4000;
        g_cfg.featureNoticeFadeMs = IniIntW(L"Features", L"Feature_NoticeFadeMs", 500);
        if (g_cfg.featureNoticeFadeMs < 0 || g_cfg.featureNoticeFadeMs > 60000)
            g_cfg.featureNoticeFadeMs = 500;
        g_cfg.featurePanelLines = IniIntW(L"Features", L"Feature_PanelLines", 64);
        if (g_cfg.featurePanelLines < 1 || g_cfg.featurePanelLines > 64) g_cfg.featurePanelLines = 64;

        g_cfg.manhuntEnable = false;   // N28: out. It sent nobody: it called the nearest soldier a hunter (facts/S3-land.md H). Its saved block is kept as read
        if (ReadIniW(L"Features", L"Manhunt_HeatSource", wbuf, (DWORD)(sizeof(wbuf) / sizeof(wbuf[0])))) {
            Utf8FromWide(wbuf, g_cfg.manhuntHeatSource, sizeof(g_cfg.manhuntHeatSource));
            for (char* p = g_cfg.manhuntHeatSource; *p; ++p)
                if (*p >= 'A' && *p <= 'Z') *p = (char)(*p - 'A' + 'a');
        }
        g_cfg.manhuntHeatPerNpcDamage = IniFloatW(L"Features", L"Manhunt_HeatPerNpcDamage", 1.0f);
        if (g_cfg.manhuntHeatPerNpcDamage < 0.0f || g_cfg.manhuntHeatPerNpcDamage > 10.0f)
            g_cfg.manhuntHeatPerNpcDamage = 1.0f;
        g_cfg.manhuntHeatPerKillBonus = IniFloatW(L"Features", L"Manhunt_HeatPerKillBonus", 0.0f);
        if (g_cfg.manhuntHeatPerKillBonus < 0.0f || g_cfg.manhuntHeatPerKillBonus > 100.0f)
            g_cfg.manhuntHeatPerKillBonus = 0.0f;
        g_cfg.manhuntHeatPerNotoriety = IniFloatW(L"Features", L"Manhunt_HeatPerNotoriety", 10.0f);
        if (g_cfg.manhuntHeatPerNotoriety < 0.0f || g_cfg.manhuntHeatPerNotoriety > 1000.0f)
            g_cfg.manhuntHeatPerNotoriety = 10.0f;
        g_cfg.manhuntNotorietyDeltaMin = IniIntW(L"Features", L"Manhunt_NotorietyDeltaMin", 1);
        if (g_cfg.manhuntNotorietyDeltaMin < 0 || g_cfg.manhuntNotorietyDeltaMin > 1000000)
            g_cfg.manhuntNotorietyDeltaMin = 1;
        g_cfg.manhuntTier2Heat = IniFloatW(L"Features", L"Manhunt_Tier2Heat", 35.0f);
        if (g_cfg.manhuntTier2Heat < 0.0f || g_cfg.manhuntTier2Heat > 100.0f) g_cfg.manhuntTier2Heat = 35.0f;
        g_cfg.manhuntTier3Heat = IniFloatW(L"Features", L"Manhunt_Tier3Heat", 70.0f);
        if (g_cfg.manhuntTier3Heat < 0.0f || g_cfg.manhuntTier3Heat > 100.0f) g_cfg.manhuntTier3Heat = 70.0f;
        if (g_cfg.manhuntTier3Heat <= g_cfg.manhuntTier2Heat)
            g_cfg.manhuntTier3Heat = g_cfg.manhuntTier2Heat + 1.0f;
        if (g_cfg.manhuntTier3Heat > 100.0f) g_cfg.manhuntTier3Heat = 100.0f;
        if (g_cfg.manhuntTier3Heat <= g_cfg.manhuntTier2Heat) g_cfg.manhuntTier2Heat = g_cfg.manhuntTier3Heat - 1.0f;
        g_cfg.manhuntCalmSeconds = IniIntW(L"Features", L"Manhunt_CalmSeconds", 45);
        if (g_cfg.manhuntCalmSeconds < 0 || g_cfg.manhuntCalmSeconds > 86400) g_cfg.manhuntCalmSeconds = 45;
        g_cfg.manhuntCalmDecayPerSec = IniFloatW(L"Features", L"Manhunt_CalmDecayPerSec", 0.5f);
        if (g_cfg.manhuntCalmDecayPerSec < 0.0f || g_cfg.manhuntCalmDecayPerSec > 100.0f)
            g_cfg.manhuntCalmDecayPerSec = 0.5f;
        g_cfg.manhuntCooldownSeconds = IniIntW(L"Features", L"Manhunt_CooldownSeconds", 90);
        if (g_cfg.manhuntCooldownSeconds < 0 || g_cfg.manhuntCooldownSeconds > 86400) g_cfg.manhuntCooldownSeconds = 90;
        g_cfg.manhuntDispatchDelaySeconds = IniIntW(L"Features", L"Manhunt_DispatchDelaySeconds", 5);
        if (g_cfg.manhuntDispatchDelaySeconds < 0 || g_cfg.manhuntDispatchDelaySeconds > 3600)
            g_cfg.manhuntDispatchDelaySeconds = 5;
        g_cfg.manhuntMaxActiveTier1 = IniIntW(L"Features", L"Manhunt_MaxActiveTier1", 1);
        if (g_cfg.manhuntMaxActiveTier1 < 1 || g_cfg.manhuntMaxActiveTier1 > 8) g_cfg.manhuntMaxActiveTier1 = 1;
        g_cfg.manhuntMaxActiveTier2 = IniIntW(L"Features", L"Manhunt_MaxActiveTier2", 2);
        if (g_cfg.manhuntMaxActiveTier2 < 1 || g_cfg.manhuntMaxActiveTier2 > 8) g_cfg.manhuntMaxActiveTier2 = 2;
        g_cfg.manhuntMaxActiveTier3 = IniIntW(L"Features", L"Manhunt_MaxActiveTier3", 3);
        if (g_cfg.manhuntMaxActiveTier3 < 1 || g_cfg.manhuntMaxActiveTier3 > 8) g_cfg.manhuntMaxActiveTier3 = 3;
        if (ReadIniW(L"Features", L"Manhunt_HunterSource", wbuf, (DWORD)(sizeof(wbuf) / sizeof(wbuf[0])))) {
            Utf8FromWide(wbuf, g_cfg.manhuntHunterSource, sizeof(g_cfg.manhuntHunterSource));
            for (char* p = g_cfg.manhuntHunterSource; *p; ++p)
                if (*p >= 'A' && *p <= 'Z') *p = (char)(*p - 'A' + 'a');
        }
        g_cfg.manhuntConscriptMinDistM = IniFloatW(L"Features", L"Manhunt_ConscriptMinDistM", 4.0f);
        if (g_cfg.manhuntConscriptMinDistM < 0.0f || g_cfg.manhuntConscriptMinDistM > 10000.0f)
            g_cfg.manhuntConscriptMinDistM = 4.0f;
        g_cfg.manhuntConscriptMaxDistM = IniFloatW(L"Features", L"Manhunt_ConscriptMaxDistM", 60.0f);
        if (g_cfg.manhuntConscriptMaxDistM < 0.0f || g_cfg.manhuntConscriptMaxDistM > 10000.0f)
            g_cfg.manhuntConscriptMaxDistM = 60.0f;
        if (g_cfg.manhuntConscriptMaxDistM < g_cfg.manhuntConscriptMinDistM)
            g_cfg.manhuntConscriptMaxDistM = g_cfg.manhuntConscriptMinDistM;
        g_cfg.manhuntHunterTimeoutSeconds = IniIntW(L"Features", L"Manhunt_HunterTimeoutSeconds", 90);
        if (g_cfg.manhuntHunterTimeoutSeconds < 1 || g_cfg.manhuntHunterTimeoutSeconds > 86400)
            g_cfg.manhuntHunterTimeoutSeconds = 90;

        g_cfg.nemesisEnable = false;   // N28: out, the same trick
        g_cfg.nemesisSeed = IniIntW(L"Features", L"Nemesis_Seed", 7331);
        if (ReadIniW(L"Features", L"Nemesis_HunterSource", wbuf, (DWORD)(sizeof(wbuf) / sizeof(wbuf[0])))) {
            Utf8FromWide(wbuf, g_cfg.nemesisHunterSource, sizeof(g_cfg.nemesisHunterSource));
            for (char* p = g_cfg.nemesisHunterSource; *p; ++p)
                if (*p >= 'A' && *p <= 'Z') *p = (char)(*p - 'A' + 'a');
        }
        g_cfg.nemesisPromoteOnPlayerDeath = IniIntW(L"Features", L"Nemesis_PromoteOnPlayerDeath", 1) != 0;
        g_cfg.nemesisPromoteOnEscape = IniIntW(L"Features", L"Nemesis_PromoteOnEscape", 1) != 0;
        g_cfg.nemesisAmbushCooldownSeconds = IniIntW(L"Features", L"Nemesis_AmbushCooldownSeconds", 120);
        if (g_cfg.nemesisAmbushCooldownSeconds < 0 || g_cfg.nemesisAmbushCooldownSeconds > 86400)
            g_cfg.nemesisAmbushCooldownSeconds = 120;
        g_cfg.nemesisAmbushMinDistM = IniFloatW(L"Features", L"Nemesis_AmbushMinDistM", 4.0f);
        if (g_cfg.nemesisAmbushMinDistM < 0.0f || g_cfg.nemesisAmbushMinDistM > 10000.0f)
            g_cfg.nemesisAmbushMinDistM = 4.0f;
        g_cfg.nemesisAmbushMaxDistM = IniFloatW(L"Features", L"Nemesis_AmbushMaxDistM", 60.0f);
        if (g_cfg.nemesisAmbushMaxDistM < 0.0f || g_cfg.nemesisAmbushMaxDistM > 10000.0f)
            g_cfg.nemesisAmbushMaxDistM = 60.0f;
        if (g_cfg.nemesisAmbushMaxDistM < g_cfg.nemesisAmbushMinDistM)
            g_cfg.nemesisAmbushMaxDistM = g_cfg.nemesisAmbushMinDistM;
        g_cfg.nemesisMaxActive = IniIntW(L"Features", L"Nemesis_MaxActive", 1);
        if (g_cfg.nemesisMaxActive < 1 || g_cfg.nemesisMaxActive > 8) g_cfg.nemesisMaxActive = 1;
        g_cfg.nemesisRetireOnKill = IniIntW(L"Features", L"Nemesis_RetireOnKill", 1) != 0;
        g_cfg.nemesisShipVariant = IniIntW(L"Features", L"Nemesis_ShipVariant", 0);
        if (g_cfg.nemesisShipVariant < 0) g_cfg.nemesisShipVariant = 0;

        g_cfg.contractsEnable = IniIntW(L"Features", L"Contracts_Enable", 0) != 0;
        g_cfg.contractsSeed = IniIntW(L"Features", L"Contracts_Seed", 4242);
        g_cfg.contractsLand = IniIntW(L"Features", L"Contracts_Land", 0) != 0;
        g_cfg.contractsRewardSoldiers = IniIntW(L"Features", L"Contracts_RewardSoldiers", 400);
        if (g_cfg.contractsRewardSoldiers < 0 || g_cfg.contractsRewardSoldiers > 100000) g_cfg.contractsRewardSoldiers = 400;
        g_cfg.contractsAcceptKeyVk = IniIntW(L"Features", L"Contracts_AcceptKeyVK", 0);
        if (g_cfg.contractsAcceptKeyVk < 0 || g_cfg.contractsAcceptKeyVk > 255) g_cfg.contractsAcceptKeyVk = 0;
        g_cfg.contractsAbandonKeyVk = IniIntW(L"Features", L"Contracts_AbandonKeyVK", 0);
        if (g_cfg.contractsAbandonKeyVk < 0 || g_cfg.contractsAbandonKeyVk > 255) g_cfg.contractsAbandonKeyVk = 0;

        g_cfg.empireEnable = IniIntW(L"Features", L"Empire_Enable", 0) != 0;
        if (ReadIniW(L"Features", L"Empire_CurrentTerritory", wbuf, (DWORD)(sizeof(wbuf) / sizeof(wbuf[0])))) {
            Utf8FromWide(wbuf, g_cfg.empireCurrentTerritory, sizeof(g_cfg.empireCurrentTerritory));
            for (char* p = g_cfg.empireCurrentTerritory; *p; ++p)
                if (*p >= 'A' && *p <= 'Z') *p = (char)(*p - 'A' + 'a');
        }
        g_cfg.empireFlipThreshold = IniIntW(L"Features", L"Empire_FlipThreshold", 100);
        if (g_cfg.empireFlipThreshold < 1 || g_cfg.empireFlipThreshold > 1000000) g_cfg.empireFlipThreshold = 100;
        g_cfg.empireInfluencePerContract = IniIntW(L"Features", L"Empire_InfluencePerContract", 40);
        if (g_cfg.empireInfluencePerContract < 0 || g_cfg.empireInfluencePerContract > 100000)
            g_cfg.empireInfluencePerContract = 40;
        g_cfg.empireInfluencePerHunterKill = IniIntW(L"Features", L"Empire_InfluencePerHunterKill", 25);
        if (g_cfg.empireInfluencePerHunterKill < 0 || g_cfg.empireInfluencePerHunterKill > 100000)
            g_cfg.empireInfluencePerHunterKill = 25;
        g_cfg.empireBrotherhoodHeatDecayMult = IniFloatW(L"Features", L"Empire_BrotherhoodHeatDecayMult", 0.5f);
        if (g_cfg.empireBrotherhoodHeatDecayMult < 0.0f || g_cfg.empireBrotherhoodHeatDecayMult > 10.0f)
            g_cfg.empireBrotherhoodHeatDecayMult = 0.5f;
        g_cfg.empireBrotherhoodRewardMult = IniFloatW(L"Features", L"Empire_BrotherhoodRewardMult", 1.25f);
        if (g_cfg.empireBrotherhoodRewardMult < 0.0f || g_cfg.empireBrotherhoodRewardMult > 10.0f)
            g_cfg.empireBrotherhoodRewardMult = 1.25f;
        g_cfg.empireCycleKeyVk = IniIntW(L"Features", L"Empire_CycleKeyVK", 0);
        if (g_cfg.empireCycleKeyVk < 0 || g_cfg.empireCycleKeyVk > 255) g_cfg.empireCycleKeyVk = 0;
        g_cfg.empireShowPanelOnFlip = IniIntW(L"Features", L"Empire_ShowPanelOnFlip", 1) != 0;

        g_cfg.featureAny = g_cfg.manhuntEnable || g_cfg.nemesisEnable ||
                           g_cfg.contractsEnable || g_cfg.empireEnable;

        // Auto-wire required read/observer dependencies only when no conflicting explicit key is set
        // (Observe_EventSend is never auto-enabled; P6_Enable + explicit StatePath stay required).
        // N29q: only for the parts that use them. With all of them off (the release) the hook on every soldier's health and a walk through all
        // people of the world each second ran for nothing, in every deck fight too.
        if (g_cfg.manhuntEnable || g_cfg.nemesisEnable || g_cfg.empireEnable || (g_cfg.contractsEnable && g_cfg.contractsLand)) {
            if (!g_cfg.observeEnable && !g_cfg.observeEnablePresent) g_cfg.observeEnable = true;
            if (!g_cfg.snapshotEnable && !g_cfg.snapshotEnablePresent) g_cfg.snapshotEnable = true;
            if (!g_cfg.p4Enable && !g_cfg.p4EnablePresent) g_cfg.p4Enable = true;
            const bool needClone =
                (g_cfg.manhuntEnable && strcmp(g_cfg.manhuntHunterSource, "clone") == 0) ||
                (g_cfg.nemesisEnable && strcmp(g_cfg.nemesisHunterSource, "clone") == 0);
            if (needClone && !g_cfg.p2Enable && !g_cfg.p2EnablePresent) g_cfg.p2Enable = true;
        }
    }

    // CORE-V4 P5c conflict derivation (only when P5c_Enable=1; P5c-off path untouched).
    if (g_cfg.p5cEnable) {
        const char* conflict = nullptr;
        if (g_cfg.allFeatureSubsystems) conflict = "allfeaturesubsystems_nonzero";
        else if (g_cfg.p5Enable) conflict = "p5_overlay_enabled";
        else if (g_cfg.featureAny) conflict = "features_enabled";
        else if (g_cfg.p2Enable) conflict = "p2_enabled";
        else if (g_cfg.p4Enable) conflict = "p4_enabled";
        else if (g_cfg.p6Enable) conflict = "p6_enabled";
        else if (g_cfg.observeEnable || g_cfg.snapshotEnable) conflict = "observer_enabled";
        else if (g_cfg.candidate > CAND_NONE || g_cfg.p1_1 || g_cfg.p1_4) conflict = "p1_probe_enabled";
        else if (_stricmp(g_cfg.p5cHookSite, "0x45C130") != 0) conflict = "hook_site_not_allowed";
        else if (wcslen(g_cfg.p5cText) == 0) conflict = "empty_text";
        if (conflict) {
            g_cfg.p5cConfigConflict = true;
            strcpy_s(g_cfg.p5cConflictReason, sizeof(g_cfg.p5cConflictReason), conflict);
        }
    }

    g_cfg.ok = g_logDirW[0] != 0;
    return g_cfg.ok;
}

// ---- log file lifecycle ----------------------------------------------------------------------
void Log_InitCs()
{
    if (InterlockedCompareExchange(&g_csInit, 1, 0) == 0) {
        InitializeCriticalSection(&g_cs);
    }
}

bool Log_OpenW(const wchar_t* logDirW)
{
    Log_InitCs();
    g_pid = GetCurrentProcessId();

    wchar_t journalPath[MAX_PATH * 2];
    wchar_t plainPath[MAX_PATH * 2];
    swprintf_s(journalPath, _countof(journalPath), L"%s\\oracle-journal.jsonl", logDirW);
    swprintf_s(plainPath, _countof(plainPath), L"%s\\AC4LivingCaribbean_%lu.log",
               logDirW, (unsigned long)g_pid);
    Utf8FromWide(journalPath, g_journalPathUtf8, sizeof(g_journalPathUtf8));
    Utf8FromWide(plainPath, g_plainPathUtf8, sizeof(g_plainPathUtf8));

    EnterCriticalSection(&g_cs);
    g_journal = CreateFileW(journalPath, FILE_APPEND_DATA,
                            FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_ALWAYS,
                            FILE_ATTRIBUTE_NORMAL, nullptr);
    g_plain = CreateFileW(plainPath, FILE_APPEND_DATA,
                          FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_ALWAYS,
                          FILE_ATTRIBUTE_NORMAL, nullptr);
    LeaveCriticalSection(&g_cs);
    return (g_journal != INVALID_HANDLE_VALUE) || (g_plain != INVALID_HANDLE_VALUE);
}

bool Log_IsOpen()
{
    return g_journal != INVALID_HANDLE_VALUE || g_plain != INVALID_HANDLE_VALUE;
}

void Log_Close()
{
    if (!g_csInit) return;
    EnterCriticalSection(&g_cs);
    if (g_journal != INVALID_HANDLE_VALUE) { CloseHandle(g_journal); g_journal = INVALID_HANDLE_VALUE; }
    if (g_plain != INVALID_HANDLE_VALUE) { CloseHandle(g_plain); g_plain = INVALID_HANDLE_VALUE; }
    LeaveCriticalSection(&g_cs);
}

int Ini_Int(const wchar_t* section, const wchar_t* key, int def) { return IniIntW(section, key, def); }
void Ini_ReleaseDefaults(bool on) { g_releaseDefaults = on; }
#ifdef ALC_TESTBUILD
void Ini_WriteUsed()
{
    wchar_t p[MAX_PATH * 2 + 32]; swprintf_s(p, L"%s\\settings-used.txt", g_logDirW); FILE* f = nullptr; if (_wfopen_s(&f, p, L"w") || !f) return;
    AcquireSRWLockShared(&g_usedLock); fprintf(f, "defaults of the release: %d\n", g_releaseDefaults ? 1 : 0); for (int i = 0; i < g_usedN; ++i) fprintf(f, "%ls|%ls=%ls\n", g_used[i].s, g_used[i].k, g_used[i].v); ReleaseSRWLockShared(&g_usedLock); fclose(f);
}
#endif
static bool Verbose() { static const int v = GetPrivateProfileIntW(L"Core", L"VerboseLog", 0, g_iniPathW) != 0; return v != 0; }
static bool WatchOnly(const char* s, const char* const* list) { for (; *list; ++list) if (!strncmp(s, *list, strlen(*list))) return true; return false; }
static const char* const kWatchEvents[] = { "entity_snapshot", "world_state", "ui_gets", "notoriety_sample", "health_crosscheck", "hook_event", "health_bind", nullptr };
static const char* const kWatchLines[] = { "[P4] world_state", "[Observe] entity_snapshot", "[Observe] health_bind", "[Health]", nullptr };

void Log_Plain(const char* fmt, ...)
{
    if (!g_csInit) return;
    if (!Verbose() && WatchOnly(fmt, kWatchLines)) return;
    char msg[4096];
    va_list ap;
    va_start(ap, fmt);
    int n = _vsnprintf_s(msg, sizeof(msg) - 2, _TRUNCATE, fmt, ap);
    va_end(ap);
    if (n < 0) { msg[sizeof(msg) - 2] = 0; n = (int)sizeof(msg) - 2; }
    if (n > (int)sizeof(msg) - 4) n = (int)sizeof(msg) - 4;
    msg[n++] = '\r';
    msg[n++] = '\n';
    msg[n] = 0;

    EnterCriticalSection(&g_cs);
    WriteAll(g_plain, msg, (size_t)n);
    LeaveCriticalSection(&g_cs);
}

void Journal_Emit(const char* check, const char* event, const char* outcome,
                  const char* fieldsJson, const char* tsOverride)
{
    Journal_EmitCard(ACLC_CARD_NAME, check, event, outcome, fieldsJson, tsOverride);
}

void Journal_EmitCard(const char* card, const char* check, const char* event,
                      const char* outcome, const char* fieldsJson, const char* tsOverride)
{
    if (!g_csInit) return;
    if (!Verbose() && WatchOnly(event, kWatchEvents)) return;
    char ts[32];
    if (tsOverride && tsOverride[0]) {
        strcpy_s(ts, sizeof(ts), tsOverride);
    } else {
        UtcNowIso(ts);
    }
    static char line[16384];   // under g_cs: 16 KB is too much for the small stack of an engine job thread
    EnterCriticalSection(&g_cs);
    BuildJournalLine(line, sizeof(line), ts, card, check, event, outcome, fieldsJson);
    WriteAll(g_journal, line, strlen(line));
    { char k[400]; const int n = _snprintf_s(k, sizeof(k), _TRUNCATE, "%s %s %s %s", ts, event, outcome ? outcome : "", fieldsJson ? fieldsJson : ""); Crash_NoteLine(event, k, n < 0 ? strlen(k) : (size_t)n); }
    LeaveCriticalSection(&g_cs);
}

bool Journal_TryDirect(const char* check, const char* event, const char* outcome,
                       const char* fieldsJson)
{
    if (!g_csInit || g_journal == INVALID_HANDLE_VALUE) return false;
    if (!TryEnterCriticalSection(&g_cs)) return false;
    char ts[32];
    UtcNowIso(ts);
    char line[8192];
    BuildJournalLine(line, sizeof(line), ts, ACLC_CARD_NAME, check, event, outcome, fieldsJson);
    WriteAll(g_journal, line, strlen(line));
    LeaveCriticalSection(&g_cs);
    return true;
}

void Log_WriteRawFromDetach(const char* line)
{
    if (!g_csInit || !line) return;
    if (!TryEnterCriticalSection(&g_cs)) return;
    WriteAll(g_plain, line, strlen(line));
    LeaveCriticalSection(&g_cs);
}

// ---- small SEH memory helpers ----------------------------------------------------------------
bool ReadableMem(const void* p, size_t n)
{
    if (!p || n == 0) return false;
    __try {
        volatile char first = ((const volatile char*)p)[0];
        volatile char last = ((const volatile char*)p)[n - 1];
        (void)first;
        (void)last;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

bool ReadMemGuarded(uintptr_t addr, void* out, size_t n)
{
    if (!addr || !out || n == 0) return false;
    __try {
        memcpy(out, (const void*)addr, n);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
