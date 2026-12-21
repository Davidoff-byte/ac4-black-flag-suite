// AC4LivingCaribbean - P6 sidecar persistence (versioned JSON, atomic write, corrupt fallback).
// CORE-V2: schema v1 (probe-only, byte-identical legacy format):
// {"schema":1,...,"probe":{"p6_counter":C,"p6_note":...},"manhunt":{},"nemesis":{"roster":[]},
//  "contracts":{},"empire":{}}
// CORE-V3: schema v2 for feature-enabled runs (or a schema-2 file loaded while features are off).
// Loader accepts schema 1 and schema 2; schema not in {1,2} => schema_unsupported fallback; malformed
// feature JSON / wrong types / over-cap => corrupt fallback. Feature-off runs keep writing schema 1
// (exact current format) unless a schema-2 file was loaded (preserved, no downgrade).
#include "common.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

namespace {

CRITICAL_SECTION g_stateCs;
volatile LONG g_stateCsInit = 0;

struct StateData {
    bool loaded;
    bool corruptFallback;
    bool corruptOnDisk;
    bool dirty;
    bool hadValidFile;
    int fileSchema;        // 0=none/corrupt, 1 or 2
    unsigned long long runCount;
    unsigned long long p6Counter;
    unsigned long lastPid;
    char sessionId[48];
    char updatedUtc[32];
    char savedAtUtc[32];
    char note[128];
    FeatureState feat;
};
StateData g_st;

void EnsureStateCs()
{
    if (InterlockedCompareExchange(&g_stateCsInit, 1, 0) == 0) {
        InitializeCriticalSection(&g_stateCs);
    }
}

void MakeSessionId(char out[48])
{
    LARGE_INTEGER qpc;
    QueryPerformanceCounter(&qpc);
    _snprintf_s(out, 48, _TRUNCATE, "s-%08lX-%08lX-%08lX",
                (unsigned long)GetCurrentProcessId(),
                (unsigned long)(GetTickCount64() & 0xFFFFFFFFull),
                (unsigned long)(qpc.LowPart));
    out[47] = 0;
}

void ParentDirOf(const wchar_t* path, wchar_t* out, size_t cap)
{
    out[0] = 0;
    if (!path) return;
    wcsncpy_s(out, cap, path, _TRUNCATE);
    wchar_t* slash = wcsrchr(out, L'\\');
    if (slash) *slash = 0;
    else out[0] = 0;
}

// ---- minimal JSON parser (for load validation/extraction) -----------------------------------
struct ParseCtx {
    const char* p;
    const char* end;
    bool endedEarly;
};

void JSkipWs(ParseCtx& c)
{
    while (c.p < c.end && (*c.p == ' ' || *c.p == '\t' || *c.p == '\r' || *c.p == '\n')) ++c.p;
}

bool JStringTrack(ParseCtx& c, char* out, size_t cap, size_t* fullLenOut)
{
    JSkipWs(c);
    if (c.p >= c.end) { c.endedEarly = true; return false; }
    if (*c.p != '"') return false;
    ++c.p;
    size_t o = 0;
    size_t full = 0;
    if (out && cap) out[0] = 0;
    while (true) {
        if (c.p >= c.end) { c.endedEarly = true; return false; }
        unsigned char ch = (unsigned char)*c.p++;
        if (ch == '"') break;
        if (ch < 0x20) return false;
        if (ch == '\\') {
            if (c.p >= c.end) { c.endedEarly = true; return false; }
            char e = *c.p++;
            char mapped = 0;
            switch (e) {
                case '"': mapped = '"'; break;
                case '\\': mapped = '\\'; break;
                case '/': mapped = '/'; break;
                case 'b': mapped = '\b'; break;
                case 'f': mapped = '\f'; break;
                case 'n': mapped = '\n'; break;
                case 'r': mapped = '\r'; break;
                case 't': mapped = '\t'; break;
                case 'u': {
                    if (c.end - c.p < 4) { c.endedEarly = true; return false; }
                    for (int i = 0; i < 4; ++i) {
                        char h = c.p[i];
                        if (!((h >= '0' && h <= '9') || (h >= 'a' && h <= 'f') || (h >= 'A' && h <= 'F')))
                            return false;
                    }
                    c.p += 4;
                    mapped = '?';
                    break;
                }
                default: return false;
            }
            ++full;
            if (out && o + 1 < cap) out[o++] = mapped;
        } else {
            ++full;
            if (out && o + 1 < cap) out[o++] = (char)ch;
        }
    }
    if (out && cap) out[o] = 0;
    if (fullLenOut) *fullLenOut = full;
    return true;
}

bool JString(ParseCtx& c, char* out, size_t cap)
{
    return JStringTrack(c, out, cap, nullptr);
}

bool JNumber(ParseCtx& c, bool* isInt, long long* intVal, double* dblVal)
{
    JSkipWs(c);
    if (c.p >= c.end) { c.endedEarly = true; return false; }
    const char* start = c.p;
    if (*c.p == '-') ++c.p;
    if (c.p >= c.end) { c.endedEarly = true; return false; }
    if (*c.p == '0') {
        ++c.p;
    } else if (*c.p >= '1' && *c.p <= '9') {
        while (c.p < c.end && *c.p >= '0' && *c.p <= '9') ++c.p;
    } else {
        return false;
    }
    bool integral = true;
    if (c.p < c.end && *c.p == '.') {
        integral = false;
        ++c.p;
        if (c.p >= c.end) { c.endedEarly = true; return false; }
        if (!(*c.p >= '0' && *c.p <= '9')) return false;
        while (c.p < c.end && *c.p >= '0' && *c.p <= '9') ++c.p;
    }
    if (c.p < c.end && (*c.p == 'e' || *c.p == 'E')) {
        integral = false;
        ++c.p;
        if (c.p < c.end && (*c.p == '+' || *c.p == '-')) ++c.p;
        if (c.p >= c.end) { c.endedEarly = true; return false; }
        if (!(*c.p >= '0' && *c.p <= '9')) return false;
        while (c.p < c.end && *c.p >= '0' && *c.p <= '9') ++c.p;
    }
    if (isInt) *isInt = integral;
    char tmp[64];
    const size_t n = (size_t)(c.p - start);
    if (n >= sizeof(tmp)) return false;
    memcpy(tmp, start, n);
    tmp[n] = 0;
    if (intVal) *intVal = integral ? _strtoi64(tmp, nullptr, 10) : 0;
    if (dblVal) *dblVal = strtod(tmp, nullptr);
    return true;
}

bool JLiteral(ParseCtx& c, const char* lit)
{
    JSkipWs(c);
    size_t n = strlen(lit);
    if ((size_t)(c.end - c.p) < n) {
        // only a prefix of the literal remains -> truncated input
        c.endedEarly = true;
        return false;
    }
    if (memcmp(c.p, lit, n) != 0) return false;
    c.p += n;
    return true;
}

bool JValue(ParseCtx& c, int depth);

bool JObject(ParseCtx& c, int depth)
{
    if (depth > 16) return false;
    JSkipWs(c);
    if (c.p >= c.end) { c.endedEarly = true; return false; }
    if (*c.p != '{') return false;
    ++c.p;
    JSkipWs(c);
    if (c.p >= c.end) { c.endedEarly = true; return false; }
    if (*c.p == '}') { ++c.p; return true; }
    while (true) {
        if (!JString(c, nullptr, 0)) return false;
        JSkipWs(c);
        if (c.p >= c.end) { c.endedEarly = true; return false; }
        if (*c.p != ':') return false;
        ++c.p;
        if (!JValue(c, depth + 1)) return false;
        JSkipWs(c);
        if (c.p >= c.end) { c.endedEarly = true; return false; }
        if (*c.p == ',') { ++c.p; continue; }
        if (*c.p == '}') { ++c.p; return true; }
        return false;
    }
}

bool JArray(ParseCtx& c, int depth)
{
    if (depth > 16) return false;
    JSkipWs(c);
    if (c.p >= c.end) { c.endedEarly = true; return false; }
    if (*c.p != '[') return false;
    ++c.p;
    JSkipWs(c);
    if (c.p >= c.end) { c.endedEarly = true; return false; }
    if (*c.p == ']') { ++c.p; return true; }
    while (true) {
        if (!JValue(c, depth + 1)) return false;
        JSkipWs(c);
        if (c.p >= c.end) { c.endedEarly = true; return false; }
        if (*c.p == ',') { ++c.p; continue; }
        if (*c.p == ']') { ++c.p; return true; }
        return false;
    }
}

bool JValue(ParseCtx& c, int depth)
{
    JSkipWs(c);
    if (c.p >= c.end) { c.endedEarly = true; return false; }
    char ch = *c.p;
    if (ch == '"') return JString(c, nullptr, 0);
    if (ch == '{') return JObject(c, depth);
    if (ch == '[') return JArray(c, depth);
    if (ch == 't') return JLiteral(c, "true");
    if (ch == 'f') return JLiteral(c, "false");
    if (ch == 'n') return JLiteral(c, "null");
    if (ch == '-' || (ch >= '0' && ch <= '9')) return JNumber(c, nullptr, nullptr, nullptr);
    return false;
}

struct ParsedState {
    bool haveSchema;
    long long schema;
    bool haveRunCount;
    unsigned long long runCount;
    bool haveProbe;
    bool haveCounter;
    unsigned long long counter;
};

// Top-level object parser that extracts the fields we need while validating everything else.
bool ParseStateJson(const char* data, size_t len, ParsedState* out, bool* truncated)
{
    ZeroMemory(out, sizeof(*out));
    *truncated = false;
    ParseCtx c;
    c.p = data;
    c.end = data + len;
    c.endedEarly = false;
    // tolerate UTF-8 BOM
    if (len >= 3 && (unsigned char)data[0] == 0xEF && (unsigned char)data[1] == 0xBB &&
        (unsigned char)data[2] == 0xBF) {
        c.p += 3;
    }
    JSkipWs(c);
    if (c.p >= c.end) { *truncated = true; return false; }
    if (*c.p != '{') return false;
    ++c.p;
    JSkipWs(c);
    if (c.p >= c.end) { *truncated = true; return false; }
    bool closed = false;
    if (*c.p == '}') { ++c.p; closed = true; }
    while (!closed) {
        char key[64];
        if (!JString(c, key, sizeof(key))) { *truncated = c.endedEarly; return false; }
        JSkipWs(c);
        if (c.p >= c.end) { *truncated = true; return false; }
        if (*c.p != ':') return false;
        ++c.p;
        JSkipWs(c);
        if (strcmp(key, "schema") == 0) {
            bool isInt = false;
            long long v = 0;
            if (!JNumber(c, &isInt, &v, nullptr)) { *truncated = c.endedEarly; return false; }
            if (!isInt) return false;
            out->haveSchema = true;
            out->schema = v;
        } else if (strcmp(key, "run_count") == 0) {
            bool isInt = false;
            long long v = 0;
            if (!JNumber(c, &isInt, &v, nullptr)) { *truncated = c.endedEarly; return false; }
            if (!isInt || v < 0) return false;
            out->haveRunCount = true;
            out->runCount = (unsigned long long)v;
        } else if (strcmp(key, "probe") == 0) {
            if (c.p >= c.end) { *truncated = true; return false; }
            if (*c.p != '{') return false;
            ++c.p;
            JSkipWs(c);
            if (c.p >= c.end) { *truncated = true; return false; }
            out->haveProbe = true;
            bool pclosed = false;
            if (*c.p == '}') { ++c.p; pclosed = true; }
            while (!pclosed) {
                char pkey[64];
                if (!JString(c, pkey, sizeof(pkey))) { *truncated = c.endedEarly; return false; }
                JSkipWs(c);
                if (c.p >= c.end) { *truncated = true; return false; }
                if (*c.p != ':') return false;
                ++c.p;
                JSkipWs(c);
                if (strcmp(pkey, "p6_counter") == 0) {
                    bool isInt = false;
                    long long v = 0;
                    if (!JNumber(c, &isInt, &v, nullptr)) { *truncated = c.endedEarly; return false; }
                    if (!isInt || v < 0) return false;
                    out->haveCounter = true;
                    out->counter = (unsigned long long)v;
                } else {
                    if (!JValue(c, 2)) { *truncated = c.endedEarly; return false; }
                }
                JSkipWs(c);
                if (c.p >= c.end) { *truncated = true; return false; }
                if (*c.p == ',') { ++c.p; JSkipWs(c); continue; }
                if (*c.p == '}') { ++c.p; pclosed = true; continue; }
                return false;
            }
        } else {
            if (!JValue(c, 1)) { *truncated = c.endedEarly; return false; }
        }
        JSkipWs(c);
        if (c.p >= c.end) { *truncated = true; return false; }
        if (*c.p == ',') { ++c.p; JSkipWs(c); continue; }
        if (*c.p == '}') { ++c.p; closed = true; continue; }
        return false;
    }
    JSkipWs(c);
    if (c.p != c.end) return false;
    return true;
}

// ---- CORE-V3 schema v2 strict feature-section parser ----------------------------------------
// Parses the four feature sections of a syntax-valid schema-2 file. Any wrong type, over-cap
// array/string or malformed nested object returns false -> caller maps to corrupt fallback.
// Missing optional keys keep the defaults already installed by FeatureState_ResetDefaults.
typedef bool (*V2FieldFn)(ParseCtx& c, const char* key, void* ctx);

bool V2SkipUnknown(ParseCtx& c)
{
    return JValue(c, 4);
}

bool V2Obj(ParseCtx& c, V2FieldFn fn, void* ctx)
{
    JSkipWs(c);
    if (c.p >= c.end) { c.endedEarly = true; return false; }
    if (*c.p != '{') return false;
    ++c.p;
    JSkipWs(c);
    if (c.p >= c.end) { c.endedEarly = true; return false; }
    if (*c.p == '}') { ++c.p; return true; }
    while (true) {
        char key[64];
        size_t klen = 0;
        if (!JStringTrack(c, key, sizeof(key), &klen)) return false;
        if (klen >= sizeof(key)) return false;
        JSkipWs(c);
        if (c.p >= c.end) { c.endedEarly = true; return false; }
        if (*c.p != ':') return false;
        ++c.p;
        if (!fn(c, key, ctx)) return false;
        JSkipWs(c);
        if (c.p >= c.end) { c.endedEarly = true; return false; }
        if (*c.p == ',') { ++c.p; JSkipWs(c); continue; }
        if (*c.p == '}') { ++c.p; return true; }
        return false;
    }
}

bool V2Arr(ParseCtx& c, bool (*elemFn)(ParseCtx&, void*), void* ctx, int* count, int cap)
{
    JSkipWs(c);
    if (c.p >= c.end) { c.endedEarly = true; return false; }
    if (*c.p != '[') return false;
    ++c.p;
    JSkipWs(c);
    if (c.p >= c.end) { c.endedEarly = true; return false; }
    if (*c.p == ']') { ++c.p; return true; }
    while (true) {
        if (*count >= cap) return false;   // over-cap array
        if (!elemFn(c, ctx)) return false;
        ++(*count);
        JSkipWs(c);
        if (c.p >= c.end) { c.endedEarly = true; return false; }
        if (*c.p == ',') { ++c.p; JSkipWs(c); continue; }
        if (*c.p == ']') { ++c.p; return true; }
        return false;
    }
}

bool V2Str(ParseCtx& c, char* out, size_t cap)
{
    char tmp[512];
    size_t len = 0;
    if (!JStringTrack(c, tmp, sizeof(tmp), &len)) return false;
    if (len >= cap || len >= sizeof(tmp)) return false;  // over-cap string
    memcpy(out, tmp, len + 1);
    return true;
}

bool V2IntRange(ParseCtx& c, int* out, long long lo, long long hi)
{
    bool isInt = false;
    long long v = 0;
    if (!JNumber(c, &isInt, &v, nullptr)) return false;
    if (!isInt || v < lo || v > hi) return false;
    *out = (int)v;
    return true;
}

bool V2Double(ParseCtx& c, double* out)
{
    bool isInt = false;
    long long iv = 0;
    double v = 0.0;
    if (!JNumber(c, &isInt, &iv, &v)) return false;
    (void)isInt;
    (void)iv;
    if (!(v == v) || v > 1e12 || v < -1e12) return false;
    *out = v;
    return true;
}

bool V2PtrString(ParseCtx& c, uint32_t* out)
{
    char tmp[64];
    size_t len = 0;
    if (!JStringTrack(c, tmp, sizeof(tmp), &len)) return false;
    if (len == 0 || len >= sizeof(tmp)) return false;
    char* end = nullptr;
    unsigned long v = 0;
    if (tmp[0] == '0' && (tmp[1] == 'x' || tmp[1] == 'X')) v = strtoul(tmp + 2, &end, 16);
    else v = strtoul(tmp, &end, 16);
    if (end == tmp || (end && *end != 0)) return false;
    *out = (uint32_t)v;
    return true;
}

bool V2Null(ParseCtx& c)
{
    return JLiteral(c, "null");
}

// ---- active_hunter -------------------------------------------------------------------------
bool V2ActiveHunterField(ParseCtx& c, const char* key, void* ctx)
{
    FeatureActiveHunter* h = (FeatureActiveHunter*)ctx;
    if (strcmp(key, "hunter_id") == 0) return V2Str(c, h->hunter_id, sizeof(h->hunter_id));
    if (strcmp(key, "source") == 0) return V2Str(c, h->source, sizeof(h->source));
    if (strcmp(key, "entity_ptr") == 0) return V2PtrString(c, &h->entity_ptr);
    if (strcmp(key, "kind") == 0) return V2IntRange(c, &h->kind, -100000, 100000);
    if (strcmp(key, "role") == 0) return V2IntRange(c, &h->role, -100000, 100000);
    if (strcmp(key, "health_ptr") == 0) return V2PtrString(c, &h->health_ptr);
    if (strcmp(key, "hp_last") == 0) return V2IntRange(c, &h->hp_last, -100000, 1000000);
    if (strcmp(key, "hp_max") == 0) return V2IntRange(c, &h->hp_max, -100000, 1000000);
    if (strcmp(key, "state") == 0) return V2Str(c, h->state, sizeof(h->state));
    if (strcmp(key, "spawned_utc") == 0) return V2Str(c, h->spawned_utc, sizeof(h->spawned_utc));
    if (strcmp(key, "last_seen_utc") == 0) return V2Str(c, h->last_seen_utc, sizeof(h->last_seen_utc));
    if (strcmp(key, "pos") == 0) {
        JSkipWs(c);
        if (c.p >= c.end) { c.endedEarly = true; return false; }
        if (*c.p != '[') return false;
        ++c.p;
        double nums[3] = { 0.0, 0.0, 0.0 };
        for (int i = 0; i < 3; ++i) {
            if (i > 0) {
                JSkipWs(c);
                if (c.p >= c.end) { c.endedEarly = true; return false; }
                if (*c.p != ',') return false;
                ++c.p;
            }
            if (!V2Double(c, &nums[i])) return false;
        }
        JSkipWs(c);
        if (c.p >= c.end) { c.endedEarly = true; return false; }
        if (*c.p != ']') return false;
        ++c.p;
        for (int i = 0; i < 3; ++i) h->pos[i] = (float)nums[i];
        return true;
    }
    if (strcmp(key, "distance_m") == 0) {
        double d = 0.0;
        if (!V2Double(c, &d)) return false;
        h->distance_m = (float)d;
        return true;
    }
    if (strcmp(key, "hp_drop_count") == 0) return V2IntRange(c, &h->hp_drop_count, 0, 1000000);
    if (strcmp(key, "player_hp_drop_count") == 0) return V2IntRange(c, &h->player_hp_drop_count, 0, 1000000);
    return V2SkipUnknown(c);
}

bool V2ParseActiveHunter(ParseCtx& c, void* ctx)
{
    FeatureActiveHunter* h = (FeatureActiveHunter*)ctx;
    ZeroMemory(h, sizeof(*h));
    return V2Obj(c, V2ActiveHunterField, h);
}

// ---- manhunt -------------------------------------------------------------------------------
bool V2ManhuntField(ParseCtx& c, const char* key, void* ctx)
{
    FeatureManhuntState* m = (FeatureManhuntState*)ctx;
    if (strcmp(key, "version") == 0) return V2IntRange(c, &m->version, 0, 1000);
    if (strcmp(key, "heat") == 0) return V2Double(c, &m->heat);
    if (strcmp(key, "tier") == 0) return V2IntRange(c, &m->tier, 0, 100);
    if (strcmp(key, "offense_count") == 0) return V2IntRange(c, &m->offense_count, 0, 1000000000);
    if (strcmp(key, "notoriety_last") == 0) {
        bool isInt = false;
        long long v = 0;
        if (!JNumber(c, &isInt, &v, nullptr)) return false;
        if (!isInt || v < -2147483648LL || v > 4294967295LL) return false;
        if (v >= -2147483648LL && v <= 2147483647LL) m->notoriety_last = (int)v;
        else m->notoriety_last = (int)(uint32_t)v;
        return true;
    }
    if (strcmp(key, "last_offense_utc") == 0) return V2Str(c, m->last_offense_utc, sizeof(m->last_offense_utc));
    if (strcmp(key, "spawn_count") == 0) return V2IntRange(c, &m->spawn_count, 0, 1000000000);
    if (strcmp(key, "kill_count") == 0) return V2IntRange(c, &m->kill_count, 0, 1000000000);
    if (strcmp(key, "player_death_count") == 0) return V2IntRange(c, &m->player_death_count, 0, 1000000000);
    if (strcmp(key, "survived_count") == 0) return V2IntRange(c, &m->survived_count, 0, 1000000000);
    if (strcmp(key, "next_spawn_utc") == 0) return V2Str(c, m->next_spawn_utc, sizeof(m->next_spawn_utc));
    if (strcmp(key, "cooldown_until_utc") == 0) return V2Str(c, m->cooldown_until_utc, sizeof(m->cooldown_until_utc));
    if (strcmp(key, "active_hunter") == 0) {
        JSkipWs(c);
        if (c.p >= c.end) { c.endedEarly = true; return false; }
        if (*c.p == 'n') {
            if (!V2Null(c)) return false;
            m->has_active_hunter = 0;
            ZeroMemory(&m->active_hunter, sizeof(m->active_hunter));
            return true;
        }
        if (!V2ParseActiveHunter(c, &m->active_hunter)) return false;
        m->has_active_hunter = 1;
        return true;
    }
    if (strcmp(key, "last_result") == 0) return V2Str(c, m->last_result, sizeof(m->last_result));
    if (strcmp(key, "last_result_utc") == 0) return V2Str(c, m->last_result_utc, sizeof(m->last_result_utc));
    return V2SkipUnknown(c);
}

// ---- nemesis -------------------------------------------------------------------------------
bool V2CaptainField(ParseCtx& c, const char* key, void* ctx);

struct V2StatDeltaCtx { int* hp; int* dmg; };
bool V2StatDeltaField(ParseCtx& c, const char* key, void* ctx)
{
    V2StatDeltaCtx* d = (V2StatDeltaCtx*)ctx;
    if (strcmp(key, "hp_bonus") == 0) return V2IntRange(c, d->hp, -1000000, 1000000);
    if (strcmp(key, "damage_bonus") == 0) return V2IntRange(c, d->dmg, -1000000, 1000000);
    return V2SkipUnknown(c);
}

struct V2DirectorModsCtx { double* scale; int* escort; };
bool V2DirectorModsField(ParseCtx& c, const char* key, void* ctx)
{
    V2DirectorModsCtx* d = (V2DirectorModsCtx*)ctx;
    if (strcmp(key, "cooldown_scale") == 0) return V2Double(c, d->scale);
    if (strcmp(key, "escort_bonus") == 0) return V2IntRange(c, d->escort, -1000000, 1000000);
    return V2SkipUnknown(c);
}

bool V2CaptainField(ParseCtx& c, const char* key, void* ctx)
{
    FeatureNemesisCaptain* k = (FeatureNemesisCaptain*)ctx;
    if (strcmp(key, "captain_id") == 0) return V2Str(c, k->captain_id, sizeof(k->captain_id));
    if (strcmp(key, "name") == 0) return V2Str(c, k->name, sizeof(k->name));
    if (strcmp(key, "title") == 0) return V2Str(c, k->title, sizeof(k->title));
    if (strcmp(key, "trait") == 0) return V2Str(c, k->trait, sizeof(k->trait));
    if (strcmp(key, "template") == 0) return V2Str(c, k->template_name, sizeof(k->template_name));
    if (strcmp(key, "status") == 0) return V2Str(c, k->status, sizeof(k->status));
    if (strcmp(key, "promoted_utc") == 0) return V2Str(c, k->promoted_utc, sizeof(k->promoted_utc));
    if (strcmp(key, "promoted_reason") == 0) return V2Str(c, k->promoted_reason, sizeof(k->promoted_reason));
    if (strcmp(key, "encounters") == 0) return V2IntRange(c, &k->encounters, 0, 1000000000);
    if (strcmp(key, "wins") == 0) return V2IntRange(c, &k->wins, 0, 1000000000);
    if (strcmp(key, "losses") == 0) return V2IntRange(c, &k->losses, 0, 1000000000);
    if (strcmp(key, "escapes") == 0) return V2IntRange(c, &k->escapes, 0, 1000000000);
    if (strcmp(key, "stat_delta") == 0) {
        V2StatDeltaCtx d = { &k->stat_hp_bonus, &k->stat_damage_bonus };
        return V2Obj(c, V2StatDeltaField, &d);
    }
    if (strcmp(key, "director_mods") == 0) {
        V2DirectorModsCtx d = { &k->director_cooldown_scale, &k->director_escort_bonus };
        return V2Obj(c, V2DirectorModsField, &d);
    }
    if (strcmp(key, "last_seen_utc") == 0) return V2Str(c, k->last_seen_utc, sizeof(k->last_seen_utc));
    if (strcmp(key, "last_spawn_utc") == 0) return V2Str(c, k->last_spawn_utc, sizeof(k->last_spawn_utc));
    if (strcmp(key, "last_result") == 0) return V2Str(c, k->last_result, sizeof(k->last_result));
    if (strcmp(key, "retired_utc") == 0) return V2Str(c, k->retired_utc, sizeof(k->retired_utc));
    return V2SkipUnknown(c);
}

struct V2RosterCtx { FeatureNemesisState* n; };
bool V2RosterElem(ParseCtx& c, void* ctx)
{
    V2RosterCtx* r = (V2RosterCtx*)ctx;
    FeatureNemesisCaptain cap;
    ZeroMemory(&cap, sizeof(cap));
    cap.director_cooldown_scale = 1.0;
    strcpy_s(cap.template_name, sizeof(cap.template_name), "veteran");
    strcpy_s(cap.status, sizeof(cap.status), "active");
    strcpy_s(cap.last_result, sizeof(cap.last_result), "none");
    if (!V2Obj(c, V2CaptainField, &cap)) return false;
    r->n->roster[r->n->roster_count] = cap;
    return true;
}

bool V2NemesisField(ParseCtx& c, const char* key, void* ctx)
{
    FeatureNemesisState* n = (FeatureNemesisState*)ctx;
    if (strcmp(key, "version") == 0) return V2IntRange(c, &n->version, 0, 1000);
    if (strcmp(key, "next_seq") == 0) return V2IntRange(c, &n->next_seq, 0, 1000000000);
    if (strcmp(key, "active_id") == 0) return V2Str(c, n->active_id, sizeof(n->active_id));
    if (strcmp(key, "next_ambush_utc") == 0) return V2Str(c, n->next_ambush_utc, sizeof(n->next_ambush_utc));
    if (strcmp(key, "cooldown_until_utc") == 0) return V2Str(c, n->cooldown_until_utc, sizeof(n->cooldown_until_utc));
    if (strcmp(key, "last_result") == 0) return V2Str(c, n->last_result, sizeof(n->last_result));
    if (strcmp(key, "roster") == 0) {
        n->roster_count = 0;
        V2RosterCtx r = { n };
        return V2Arr(c, V2RosterElem, &r, &n->roster_count, FEAT_ROSTER_CAP);
    }
    return V2SkipUnknown(c);
}

// ---- contracts -----------------------------------------------------------------------------
struct V2TargetCtx { FeatureContractTarget* t; };
bool V2TargetField(ParseCtx& c, const char* key, void* ctx)
{
    FeatureContractTarget* t = (FeatureContractTarget*)ctx;
    if (strcmp(key, "spec") == 0) return V2Str(c, t->spec, sizeof(t->spec));
    if (strcmp(key, "entity_ptr") == 0) return V2PtrString(c, &t->entity_ptr);
    if (strcmp(key, "health_ptr") == 0) return V2PtrString(c, &t->health_ptr);
    if (strcmp(key, "kind") == 0) return V2IntRange(c, &t->kind, -100000, 100000);
    if (strcmp(key, "role") == 0) return V2IntRange(c, &t->role, -100000, 100000);
    return V2SkipUnknown(c);
}

bool V2OfferField(ParseCtx& c, const char* key, void* ctx)
{
    FeatureContractOffer* o = (FeatureContractOffer*)ctx;
    if (strcmp(key, "id") == 0) return V2Str(c, o->id, sizeof(o->id));
    if (strcmp(key, "template") == 0) return V2Str(c, o->template_name, sizeof(o->template_name));
    if (strcmp(key, "status") == 0) return V2Str(c, o->status, sizeof(o->status));
    if (strcmp(key, "title") == 0) return V2Str(c, o->title, sizeof(o->title));
    if (strcmp(key, "desc") == 0) return V2Str(c, o->desc, sizeof(o->desc));
    if (strcmp(key, "reward") == 0) return V2IntRange(c, &o->reward, -1000000000, 1000000000);
    if (strcmp(key, "expires_utc") == 0) return V2Str(c, o->expires_utc, sizeof(o->expires_utc));
    if (strcmp(key, "duration_s") == 0) return V2IntRange(c, &o->duration_s, 0, 1000000000);
    if (strcmp(key, "target") == 0) {
        JSkipWs(c);
        if (c.p >= c.end) { c.endedEarly = true; return false; }
        if (*c.p == 'n') {
            if (!V2Null(c)) return false;
            ZeroMemory(&o->target, sizeof(o->target));
            return true;
        }
        ZeroMemory(&o->target, sizeof(o->target));
        return V2Obj(c, V2TargetField, &o->target);
    }
    return V2SkipUnknown(c);
}

struct V2OffersCtx { FeatureContractsState* cs; };
bool V2OfferElem(ParseCtx& c, void* ctx)
{
    V2OffersCtx* oc = (V2OffersCtx*)ctx;
    FeatureContractOffer offer;
    ZeroMemory(&offer, sizeof(offer));
    strcpy_s(offer.status, sizeof(offer.status), "offered");
    strcpy_s(offer.target.spec, sizeof(offer.target.spec), "soldier");
    if (!V2Obj(c, V2OfferField, &offer)) return false;
    oc->cs->offers[oc->cs->offer_count] = offer;
    return true;
}

bool V2ContractsField(ParseCtx& c, const char* key, void* ctx)
{
    FeatureContractsState* cs = (FeatureContractsState*)ctx;
    if (strcmp(key, "version") == 0) return V2IntRange(c, &cs->version, 0, 1000);
    if (strcmp(key, "seed") == 0) return V2IntRange(c, &cs->seed, -2147483647, 2147483647);
    if (strcmp(key, "next_seq") == 0) return V2IntRange(c, &cs->next_seq, 0, 1000000000);
    if (strcmp(key, "offers") == 0) {
        cs->offer_count = 0;
        V2OffersCtx oc = { cs };
        return V2Arr(c, V2OfferElem, &oc, &cs->offer_count, FEAT_OFFERS_CAP);
    }
    if (strcmp(key, "active_id") == 0) return V2Str(c, cs->active_id, sizeof(cs->active_id));
    if (strcmp(key, "active_accepted_utc") == 0) return V2Str(c, cs->active_accepted_utc, sizeof(cs->active_accepted_utc));
    if (strcmp(key, "active_deadline_utc") == 0) return V2Str(c, cs->active_deadline_utc, sizeof(cs->active_deadline_utc));
    if (strcmp(key, "offers_refresh_utc") == 0) return V2Str(c, cs->offers_refresh_utc, sizeof(cs->offers_refresh_utc));
    if (strcmp(key, "completed_count") == 0) return V2IntRange(c, &cs->completed_count, 0, 1000000000);
    if (strcmp(key, "failed_count") == 0) return V2IntRange(c, &cs->failed_count, 0, 1000000000);
    if (strcmp(key, "credits") == 0) return V2IntRange(c, &cs->credits, 0, 1000000000);
    if (strcmp(key, "credits_lifetime") == 0) return V2IntRange(c, &cs->credits_lifetime, 0, 1000000000);
    if (strcmp(key, "last_result") == 0) return V2Str(c, cs->last_result, sizeof(cs->last_result));
    if (strcmp(key, "last_result_utc") == 0) return V2Str(c, cs->last_result_utc, sizeof(cs->last_result_utc));
    return V2SkipUnknown(c);
}

// ---- empire --------------------------------------------------------------------------------
bool V2EffectsField(ParseCtx& c, const char* key, void* ctx)
{
    FeatureEmpireTerritory* t = (FeatureEmpireTerritory*)ctx;
    if (strcmp(key, "heat_decay_mult") == 0) return V2Double(c, &t->heat_decay_mult);
    if (strcmp(key, "contract_reward_mult") == 0) return V2Double(c, &t->contract_reward_mult);
    return V2SkipUnknown(c);
}

bool V2TerritoryField(ParseCtx& c, const char* key, void* ctx)
{
    FeatureEmpireTerritory* t = (FeatureEmpireTerritory*)ctx;
    if (strcmp(key, "id") == 0) return V2Str(c, t->id, sizeof(t->id));
    if (strcmp(key, "name") == 0) return V2Str(c, t->name, sizeof(t->name));
    if (strcmp(key, "owner") == 0) return V2Str(c, t->owner, sizeof(t->owner));
    if (strcmp(key, "influence") == 0) return V2IntRange(c, &t->influence, 0, 1000000000);
    if (strcmp(key, "flips") == 0) return V2IntRange(c, &t->flips, 0, 1000000000);
    if (strcmp(key, "last_flip_utc") == 0) return V2Str(c, t->last_flip_utc, sizeof(t->last_flip_utc));
    if (strcmp(key, "last_flip_by") == 0) return V2Str(c, t->last_flip_by, sizeof(t->last_flip_by));
    if (strcmp(key, "effects") == 0) return V2Obj(c, V2EffectsField, t);
    return V2SkipUnknown(c);
}

struct V2TerrsCtx { FeatureEmpireState* e; };
bool V2TerritoryElem(ParseCtx& c, void* ctx)
{
    V2TerrsCtx* tc = (V2TerrsCtx*)ctx;
    FeatureEmpireTerritory t;
    ZeroMemory(&t, sizeof(t));
    strcpy_s(t.owner, sizeof(t.owner), "navy");
    t.heat_decay_mult = 1.0;
    t.contract_reward_mult = 1.0;
    if (!V2Obj(c, V2TerritoryField, &t)) return false;
    tc->e->territories[tc->e->territory_count] = t;
    return true;
}

bool V2EmpireField(ParseCtx& c, const char* key, void* ctx)
{
    FeatureEmpireState* e = (FeatureEmpireState*)ctx;
    if (strcmp(key, "version") == 0) return V2IntRange(c, &e->version, 0, 1000);
    if (strcmp(key, "current_territory") == 0) return V2Str(c, e->current_territory, sizeof(e->current_territory));
    if (strcmp(key, "ownership_rev") == 0) return V2IntRange(c, &e->ownership_rev, 0, 1000000000);
    if (strcmp(key, "last_result") == 0) return V2Str(c, e->last_result, sizeof(e->last_result));
    if (strcmp(key, "last_result_utc") == 0) return V2Str(c, e->last_result_utc, sizeof(e->last_result_utc));
    if (strcmp(key, "territories") == 0) {
        e->territory_count = 0;
        V2TerrsCtx tc = { e };
        return V2Arr(c, V2TerritoryElem, &tc, &e->territory_count, FEAT_TERR_CAP);
    }
    return V2SkipUnknown(c);
}

bool V2RootField(ParseCtx& c, const char* key, void* ctx)
{
    FeatureState* fs = (FeatureState*)ctx;
    if (strcmp(key, "manhunt") == 0) return V2Obj(c, V2ManhuntField, &fs->manhunt);
    if (strcmp(key, "nemesis") == 0) return V2Obj(c, V2NemesisField, &fs->nemesis);
    if (strcmp(key, "contracts") == 0) return V2Obj(c, V2ContractsField, &fs->contracts);
    if (strcmp(key, "empire") == 0) return V2Obj(c, V2EmpireField, &fs->empire);
    return V2SkipUnknown(c);
}

bool ParseFeatureSections(const char* data, size_t len, FeatureState* out)
{
    FeatureState_ResetDefaults(out);
    ParseCtx c;
    c.p = data;
    c.end = data + len;
    c.endedEarly = false;
    if (len >= 3 && (unsigned char)data[0] == 0xEF && (unsigned char)data[1] == 0xBB &&
        (unsigned char)data[2] == 0xBF) {
        c.p += 3;
    }
    if (!V2Obj(c, V2RootField, out)) return false;
    JSkipWs(c);
    if (c.p != c.end) return false;
    return true;
}

// ---- JSON string builder (growable; deterministic stable key order) --------------------------
struct JsonBuf {
    char* p;
    size_t len;
    size_t cap;
    bool oom;
};

void JbInit(JsonBuf& b, size_t cap)
{
    b.p = (char*)malloc(cap);
    b.len = 0;
    b.cap = (b.p ? cap : 0);
    b.oom = (b.p == nullptr);
    if (b.p) b.p[0] = 0;
}

void JbFree(JsonBuf& b)
{
    if (b.p) free(b.p);
    b.p = nullptr;
    b.len = 0;
    b.cap = 0;
}

bool JbReserve(JsonBuf& b, size_t extra)
{
    if (b.oom) return false;
    if (b.len + extra + 1 <= b.cap) return true;
    size_t ncap = b.cap ? b.cap : 1024;
    while (ncap < b.len + extra + 1) {
        if (ncap > (size_t)8 * 1024 * 1024) { b.oom = true; return false; }
        ncap *= 2;
    }
    char* np = (char*)realloc(b.p, ncap);
    if (!np) { b.oom = true; return false; }
    b.p = np;
    b.cap = ncap;
    return true;
}

void JbAppendN(JsonBuf& b, const char* s, size_t n)
{
    if (!JbReserve(b, n)) return;
    memcpy(b.p + b.len, s, n);
    b.len += n;
    b.p[b.len] = 0;
}

void JbAppend(JsonBuf& b, const char* s)
{
    if (!s) return;
    JbAppendN(b, s, strlen(s));
}

void JbFmt(JsonBuf& b, const char* fmt, ...)
{
    char tmp[1024];
    va_list ap;
    va_start(ap, fmt);
    int w = _vsnprintf_s(tmp, sizeof(tmp), _TRUNCATE, fmt, ap);
    va_end(ap);
    if (w < 0) { tmp[sizeof(tmp) - 1] = 0; w = (int)strlen(tmp); }
    JbAppendN(b, tmp, (size_t)w);
}

void JbJStr(JsonBuf& b, const char* s)
{
    JbAppendN(b, "\"", 1);
    if (!s) s = "";
    for (const unsigned char* p = (const unsigned char*)s; *p; ++p) {
        unsigned char c = *p;
        if (c == '"' || c == '\\') {
            char esc[2] = { '\\', (char)c };
            JbAppendN(b, esc, 2);
        } else if (c == '\n') {
            JbAppendN(b, "\\n", 2);
        } else if (c == '\r') {
            JbAppendN(b, "\\r", 2);
        } else if (c == '\t') {
            JbAppendN(b, "\\t", 2);
        } else if (c < 0x20) {
            char esc[8];
            _snprintf_s(esc, sizeof(esc), _TRUNCATE, "\\u%04x", (unsigned)c);
            JbAppend(b, esc);
        } else {
            char ch = (char)c;
            JbAppendN(b, &ch, 1);
        }
    }
    JbAppendN(b, "\"", 1);
}

void EmitState(const char* event, const char* outcome, const char* fields, bool direct)
{
    if (direct) Journal_TryDirect("P6", event, outcome, fields);
    else Journal_Emit("P6", event, outcome, fields, nullptr);
}

void LogStatePlain(const char* line, bool direct)
{
    if (direct) {
        char buf[1024];
        _snprintf_s(buf, sizeof(buf), _TRUNCATE, "%s\r\n", line);
        Log_WriteRawFromDetach(buf);
    } else {
        Log_Plain("%s", line);
    }
}

// Feature-enabled runs and previously-loaded schema-2 files write schema 2; legacy probe-only runs
// keep the byte-identical schema-1 format.
int CurrentWriteSchema()
{
    return (g_cfg.featureAny || g_st.fileSchema == 2) ? 2 : 1;
}

void BuildStateJsonV1(char* out, size_t cap)
{
    char noteEsc[320];
    JsonEscape(g_cfg.p6Note[0] ? g_cfg.p6Note : g_st.note, noteEsc, sizeof(noteEsc));
    char sessEsc[128];
    JsonEscape(g_st.sessionId, sessEsc, sizeof(sessEsc));
    char sha[65];
    strcpy_s(sha, sizeof(sha), g_asiSha[0] ? g_asiSha : "(hash-failed)");

    _snprintf_s(out, cap, _TRUNCATE,
                "{\"schema\":1,\"build_sha256\":\"%s\",\"updated_utc\":\"%s\",\"run_count\":%llu,"
                "\"last_pid\":%lu,\"session_id\":\"%s\",\"saved_at_utc\":\"%s\","
                "\"probe\":{\"p6_counter\":%llu,\"p6_note\":\"%s\"},"
                "\"manhunt\":{},\"nemesis\":{\"roster\":[]},\"contracts\":{},\"empire\":{}}\n",
                sha, g_st.updatedUtc, (unsigned long long)g_st.runCount,
                (unsigned long)g_st.lastPid, sessEsc, g_st.savedAtUtc,
                (unsigned long long)g_st.p6Counter, noteEsc);
}

void JbAppendManhunt(JsonBuf& b, const FeatureManhuntState& m)
{
    JbFmt(b, "\"manhunt\":{\"version\":%d,\"heat\":%.3f,\"tier\":%d,\"offense_count\":%d,"
             "\"notoriety_last\":%d,\"last_offense_utc\":",
          m.version, m.heat, m.tier, m.offense_count, m.notoriety_last);
    JbJStr(b, m.last_offense_utc);
    JbFmt(b, ",\"spawn_count\":%d,\"kill_count\":%d,\"player_death_count\":%d,"
             "\"survived_count\":%d,\"next_spawn_utc\":",
          m.spawn_count, m.kill_count, m.player_death_count, m.survived_count);
    JbJStr(b, m.next_spawn_utc);
    JbAppend(b, ",\"cooldown_until_utc\":");
    JbJStr(b, m.cooldown_until_utc);
    JbAppend(b, ",\"active_hunter\":");
    if (m.has_active_hunter) {
        const FeatureActiveHunter& h = m.active_hunter;
        JbAppend(b, "{\"hunter_id\":");
        JbJStr(b, h.hunter_id);
        JbAppend(b, ",\"source\":");
        JbJStr(b, h.source);
        JbFmt(b, ",\"entity_ptr\":\"0x%08X\",\"kind\":%d,\"role\":%d,\"health_ptr\":\"0x%08X\","
                 "\"hp_last\":%d,\"hp_max\":%d,\"state\":",
              (unsigned)h.entity_ptr, h.kind, h.role, (unsigned)h.health_ptr, h.hp_last, h.hp_max);
        JbJStr(b, h.state);
        JbAppend(b, ",\"spawned_utc\":");
        JbJStr(b, h.spawned_utc);
        JbAppend(b, ",\"last_seen_utc\":");
        JbJStr(b, h.last_seen_utc);
        JbFmt(b, ",\"pos\":[%.3f,%.3f,%.3f],\"distance_m\":%.3f,\"hp_drop_count\":%d,"
                 "\"player_hp_drop_count\":%d}",
              (double)h.pos[0], (double)h.pos[1], (double)h.pos[2], (double)h.distance_m,
              h.hp_drop_count, h.player_hp_drop_count);
    } else {
        JbAppend(b, "null");
    }
    JbAppend(b, ",\"last_result\":");
    JbJStr(b, m.last_result);
    JbAppend(b, ",\"last_result_utc\":");
    JbJStr(b, m.last_result_utc);
    JbAppend(b, "}");
}

void JbAppendNemesis(JsonBuf& b, const FeatureNemesisState& n)
{
    JbFmt(b, "\"nemesis\":{\"version\":%d,\"next_seq\":%d,\"active_id\":", n.version, n.next_seq);
    JbJStr(b, n.active_id);
    JbAppend(b, ",\"next_ambush_utc\":");
    JbJStr(b, n.next_ambush_utc);
    JbAppend(b, ",\"cooldown_until_utc\":");
    JbJStr(b, n.cooldown_until_utc);
    JbAppend(b, ",\"last_result\":");
    JbJStr(b, n.last_result);
    JbAppend(b, ",\"roster\":[");
    const int cnt = (n.roster_count < 0) ? 0 : (n.roster_count > FEAT_ROSTER_CAP ? FEAT_ROSTER_CAP : n.roster_count);
    for (int i = 0; i < cnt; ++i) {
        const FeatureNemesisCaptain& k = n.roster[i];
        if (i) JbAppend(b, ",");
        JbAppend(b, "{\"captain_id\":");
        JbJStr(b, k.captain_id);
        JbAppend(b, ",\"name\":");
        JbJStr(b, k.name);
        JbAppend(b, ",\"title\":");
        JbJStr(b, k.title);
        JbAppend(b, ",\"trait\":");
        JbJStr(b, k.trait);
        JbAppend(b, ",\"template\":");
        JbJStr(b, k.template_name);
        JbAppend(b, ",\"status\":");
        JbJStr(b, k.status);
        JbAppend(b, ",\"promoted_utc\":");
        JbJStr(b, k.promoted_utc);
        JbAppend(b, ",\"promoted_reason\":");
        JbJStr(b, k.promoted_reason);
        JbFmt(b, ",\"encounters\":%d,\"wins\":%d,\"losses\":%d,\"escapes\":%d,"
                 "\"stat_delta\":{\"hp_bonus\":%d,\"damage_bonus\":%d},"
                 "\"director_mods\":{\"cooldown_scale\":%.3f,\"escort_bonus\":%d},"
                 "\"last_seen_utc\":",
              k.encounters, k.wins, k.losses, k.escapes, k.stat_hp_bonus, k.stat_damage_bonus,
              k.director_cooldown_scale, k.director_escort_bonus);
        JbJStr(b, k.last_seen_utc);
        JbAppend(b, ",\"last_spawn_utc\":");
        JbJStr(b, k.last_spawn_utc);
        JbAppend(b, ",\"last_result\":");
        JbJStr(b, k.last_result);
        JbAppend(b, ",\"retired_utc\":");
        JbJStr(b, k.retired_utc);
        JbAppend(b, "}");
    }
    JbAppend(b, "]}");
}

void JbAppendContracts(JsonBuf& b, const FeatureContractsState& c)
{
    JbFmt(b, "\"contracts\":{\"version\":%d,\"seed\":%d,\"next_seq\":%d,\"offers\":[",
          c.version, c.seed, c.next_seq);
    const int cnt = (c.offer_count < 0) ? 0 : (c.offer_count > FEAT_OFFERS_CAP ? FEAT_OFFERS_CAP : c.offer_count);
    for (int i = 0; i < cnt; ++i) {
        const FeatureContractOffer& o = c.offers[i];
        if (i) JbAppend(b, ",");
        JbAppend(b, "{\"id\":");
        JbJStr(b, o.id);
        JbAppend(b, ",\"template\":");
        JbJStr(b, o.template_name);
        JbAppend(b, ",\"status\":");
        JbJStr(b, o.status);
        JbAppend(b, ",\"title\":");
        JbJStr(b, o.title);
        JbAppend(b, ",\"desc\":");
        JbJStr(b, o.desc);
        JbFmt(b, ",\"reward\":%d,\"expires_utc\":", o.reward);
        JbJStr(b, o.expires_utc);
        JbFmt(b, ",\"duration_s\":%d,\"target\":{\"spec\":", o.duration_s);
        JbJStr(b, o.target.spec);
        JbFmt(b, ",\"entity_ptr\":\"0x%08X\",\"health_ptr\":\"0x%08X\",\"kind\":%d,\"role\":%d}}",
              (unsigned)o.target.entity_ptr, (unsigned)o.target.health_ptr,
              o.target.kind, o.target.role);
    }
    JbAppend(b, "],\"active_id\":");
    JbJStr(b, c.active_id);
    JbAppend(b, ",\"active_accepted_utc\":");
    JbJStr(b, c.active_accepted_utc);
    JbAppend(b, ",\"active_deadline_utc\":");
    JbJStr(b, c.active_deadline_utc);
    JbAppend(b, ",\"offers_refresh_utc\":");
    JbJStr(b, c.offers_refresh_utc);
    JbFmt(b, ",\"completed_count\":%d,\"failed_count\":%d,\"credits\":%d,\"credits_lifetime\":%d,"
             "\"last_result\":",
          c.completed_count, c.failed_count, c.credits, c.credits_lifetime);
    JbJStr(b, c.last_result);
    JbAppend(b, ",\"last_result_utc\":");
    JbJStr(b, c.last_result_utc);
    JbAppend(b, "}");
}

void JbAppendEmpire(JsonBuf& b, const FeatureEmpireState& e)
{
    JbFmt(b, "\"empire\":{\"version\":%d,\"current_territory\":", e.version);
    JbJStr(b, e.current_territory);
    JbFmt(b, ",\"ownership_rev\":%d,\"last_result\":", e.ownership_rev);
    JbJStr(b, e.last_result);
    JbAppend(b, ",\"last_result_utc\":");
    JbJStr(b, e.last_result_utc);
    JbAppend(b, ",\"territories\":[");
    const int cnt = (e.territory_count < 0) ? 0 : (e.territory_count > FEAT_TERR_CAP ? FEAT_TERR_CAP : e.territory_count);
    for (int i = 0; i < cnt; ++i) {
        const FeatureEmpireTerritory& t = e.territories[i];
        if (i) JbAppend(b, ",");
        JbAppend(b, "{\"id\":");
        JbJStr(b, t.id);
        JbAppend(b, ",\"name\":");
        JbJStr(b, t.name);
        JbAppend(b, ",\"owner\":");
        JbJStr(b, t.owner);
        JbFmt(b, ",\"influence\":%d,\"flips\":%d,\"last_flip_utc\":", t.influence, t.flips);
        JbJStr(b, t.last_flip_utc);
        JbAppend(b, ",\"last_flip_by\":");
        JbJStr(b, t.last_flip_by);
        JbFmt(b, ",\"effects\":{\"heat_decay_mult\":%.3f,\"contract_reward_mult\":%.3f}}",
              t.heat_decay_mult, t.contract_reward_mult);
    }
    JbAppend(b, "]}");
}

bool BuildStateJsonV2(JsonBuf& b)
{
    JbInit(b, 4096);
    if (b.oom) return false;
    char sha[65];
    strcpy_s(sha, sizeof(sha), g_asiSha[0] ? g_asiSha : "(hash-failed)");
    JbAppend(b, "{\"schema\":2,\"build_sha256\":");
    JbJStr(b, sha);
    JbAppend(b, ",\"updated_utc\":");
    JbJStr(b, g_st.updatedUtc);
    JbFmt(b, ",\"run_count\":%llu,\"last_pid\":%lu,\"session_id\":",
          (unsigned long long)g_st.runCount, (unsigned long)g_st.lastPid);
    JbJStr(b, g_st.sessionId);
    JbAppend(b, ",\"saved_at_utc\":");
    JbJStr(b, g_st.savedAtUtc);
    JbFmt(b, ",\"probe\":{\"p6_counter\":%llu,\"p6_note\":",
          (unsigned long long)g_st.p6Counter);
    JbJStr(b, g_cfg.p6Note[0] ? g_cfg.p6Note : g_st.note);
    JbAppend(b, "},");
    JbAppendManhunt(b, g_st.feat.manhunt);
    JbAppend(b, ",");
    JbAppendNemesis(b, g_st.feat.nemesis);
    JbAppend(b, ",");
    JbAppendContracts(b, g_st.feat.contracts);
    JbAppend(b, ",");
    JbAppendEmpire(b, g_st.feat.empire);
    JbAppend(b, "}\n");
    return !b.oom;
}

void MapSidecarReason(const char* reason, char* out, size_t cap)
{
    if (!out || cap == 0) return;
    if (reason && strcmp(reason, "key") == 0) strcpy_s(out, cap, "event");
    else strcpy_s(out, cap, reason ? reason : "");
}

void EmitSidecarLoadAlias(const char* pathEsc, const char* outcome, bool fallbackClean, int warning,
                          const char* stateStr, bool quarantinePending, const char* errorStr,
                          int schemaVersion)
{
    char fields[2048];
    if (errorStr && errorStr[0]) {
        _snprintf_s(fields, sizeof(fields), _TRUNCATE,
                    "\"path\":\"%s\",\"outcome\":\"%s\",\"fallback\":\"%s\",\"warning\":%d,"
                    "\"state\":\"%s\",\"quarantine_path\":\"none\",\"quarantine_pending\":%d,"
                    "\"error\":\"%s\",\"schema_version\":%d,\"pid\":%lu",
                    pathEsc, outcome, fallbackClean ? "clean" : "none", warning, stateStr,
                    quarantinePending ? 1 : 0, errorStr, schemaVersion,
                    (unsigned long)GetCurrentProcessId());
    } else {
        _snprintf_s(fields, sizeof(fields), _TRUNCATE,
                    "\"path\":\"%s\",\"outcome\":\"%s\",\"fallback\":\"%s\",\"warning\":%d,"
                    "\"state\":\"%s\",\"quarantine_path\":\"none\",\"quarantine_pending\":0,"
                    "\"schema_version\":%d,\"pid\":%lu",
                    pathEsc, outcome, fallbackClean ? "clean" : "none", warning, stateStr,
                    schemaVersion, (unsigned long)GetCurrentProcessId());
    }
    EmitState("sidecar_load", "info", fields, false);
}

void ComputePathFlags(const char* pathUtf8, int* insideSaves, int* insideGameDir, int* isForge)
{
    char norm[MAX_PATH * 4];
    size_t n = strlen(pathUtf8);
    if (n >= sizeof(norm)) n = sizeof(norm) - 1;
    for (size_t i = 0; i < n; ++i) {
        char c = pathUtf8[i];
        if (c == '/') c = '\\';
        if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
        norm[i] = c;
    }
    norm[n] = 0;
    *insideSaves = (strstr(norm, "\\saves\\") != nullptr || strstr(norm, "\\savegames\\") != nullptr) ? 1 : 0;
    char exeDir[1024] = "";
    if (g_exePathW[0]) {
        char exeUtf8[MAX_PATH * 4];
        Utf8FromWide(g_exePathW, exeUtf8, sizeof(exeUtf8));
        size_t el = strlen(exeUtf8);
        for (size_t i = 0; i < el; ++i) {
            char c = exeUtf8[i];
            if (c == '/') c = '\\';
            if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
            exeUtf8[i] = c;
        }
        char* sl = strrchr(exeUtf8, '\\');
        if (sl) {
            size_t dl = (size_t)(sl - exeUtf8);
            if (dl < sizeof(exeDir)) {
                memcpy(exeDir, exeUtf8, dl);
                exeDir[dl] = 0;
            }
        }
    }
    *insideGameDir = 0;
    if (exeDir[0]) {
        size_t dl = strlen(exeDir);
        if (_strnicmp(norm, exeDir, dl) == 0 && (norm[dl] == '\\' || norm[dl] == 0)) *insideGameDir = 1;
    }
    *isForge = 0;
    size_t np = strlen(norm);
    if (np >= 6 && strcmp(norm + np - 6, ".forge") == 0) *isForge = 1;
}

void EmitSidecarPathCheck(const char* pathUtf8, const char* pathEsc)
{
    int insideSaves = 0, insideGameDir = 0, isForge = 0;
    ComputePathFlags(pathUtf8, &insideSaves, &insideGameDir, &isForge);
    char fields[2048];
    _snprintf_s(fields, sizeof(fields), _TRUNCATE,
                "\"sidecar_path\":\"%s\",\"inside_saves\":%d,\"inside_game_dir\":%d,"
                "\"sidecar_is_forge\":%d",
                pathEsc, insideSaves, insideGameDir, isForge);
    EmitState("sidecar_path_check", "info", fields, false);
}

bool SaveLocked(const char* reason, bool direct)
{
    const wchar_t* pathW = g_cfg.statePathW;
    char reasonCard[64];
    MapSidecarReason(reason, reasonCard, sizeof(reasonCard));
    const int outSchema = CurrentWriteSchema();
    if (!pathW || !pathW[0]) {
        char fields[512];
        _snprintf_s(fields, sizeof(fields), _TRUNCATE,
                    "\"stage\":\"save\",\"code\":\"state_path_empty\",\"path\":\"\"");
        EmitState("state_error", "error", fields, direct);
        _snprintf_s(fields, sizeof(fields), _TRUNCATE,
                    "\"path\":\"\",\"ok\":0,\"bytes\":0,\"reason\":\"%s\"", reasonCard);
        EmitState("state_save", "fail", fields, direct);
        _snprintf_s(fields, sizeof(fields), _TRUNCATE,
                    "\"path\":\"\",\"ok\":0,\"bytes\":0,\"reason\":\"%s\",\"schema_version\":%d,"
                    "\"atomic\":0,\"pid\":%lu", reasonCard, outSchema,
                    (unsigned long)GetCurrentProcessId());
        EmitState("sidecar_write", "fail", fields, direct);
        return false;
    }
    char pathUtf8[MAX_PATH * 4];
    Utf8FromWide(pathW, pathUtf8, sizeof(pathUtf8));
    char pathEsc[MAX_PATH * 4 * 2];
    JsonEscape(pathUtf8, pathEsc, sizeof(pathEsc));

    wchar_t dirW[MAX_PATH * 2];
    ParentDirOf(pathW, dirW, _countof(dirW));
    if (dirW[0]) CreateDirRecursiveW(dirW);

    char quarantineUtf8[MAX_PATH * 4] = "";
    if (g_st.corruptOnDisk) {
        wchar_t qW[MAX_PATH * 2 + 64];
        _snprintf_s(quarantineUtf8, sizeof(quarantineUtf8), _TRUNCATE, "%s.corrupt-%lu-%llu",
                    pathUtf8, (unsigned long)GetCurrentProcessId(),
                    (unsigned long long)GetTickCount64());
        MultiByteToWideChar(CP_UTF8, 0, quarantineUtf8, -1, qW, (int)_countof(qW));
        if (MoveFileExW(pathW, qW, MOVEFILE_REPLACE_EXISTING)) {
            g_st.corruptOnDisk = false;
        } else {
            quarantineUtf8[0] = 0;
        }
    } else if (GetFileAttributesW(pathW) != INVALID_FILE_ATTRIBUTES) {
        // keep one backup of the previous (valid) sidecar
        wchar_t bakW[MAX_PATH * 2];
        swprintf_s(bakW, _countof(bakW), L"%s.bak", pathW);
        CopyFileW(pathW, bakW, FALSE);
    }

    // Serialize (schema 1 keeps the exact legacy 2048-byte string; schema 2 uses a growable builder).
    char jsonV1[2048];
    JsonBuf jb;
    ZeroMemory(&jb, sizeof(jb));
    const char* jsonPtr = nullptr;
    size_t jsonLen = 0;
    if (outSchema == 1) {
        BuildStateJsonV1(jsonV1, sizeof(jsonV1));
        jsonPtr = jsonV1;
        jsonLen = strlen(jsonV1);
    } else {
        if (!BuildStateJsonV2(jb)) {
            JbFree(jb);
            char ef[512];
            _snprintf_s(ef, sizeof(ef), _TRUNCATE,
                        "\"stage\":\"serialize\",\"code\":\"json_too_large\",\"path\":\"%s\"", pathEsc);
            EmitState("state_error", "error", ef, direct);
            char sf[1024];
            _snprintf_s(sf, sizeof(sf), _TRUNCATE,
                        "\"path\":\"%s\",\"ok\":0,\"bytes\":0,\"reason\":\"%s\"", pathEsc, reasonCard);
            EmitState("state_save", "fail", sf, direct);
            return false;
        }
        jsonPtr = jb.p;
        jsonLen = jb.len;
    }
    const DWORD bytes = (DWORD)jsonLen;

    wchar_t tmpW[MAX_PATH * 2];
    swprintf_s(tmpW, _countof(tmpW), L"%s.%lu.tmp", pathW, (unsigned long)GetCurrentProcessId());
    bool writeOk = false;
    DWORD lastErr = 0;
    HANDLE h = CreateFileW(tmpW, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                           FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) {
        lastErr = GetLastError();
    } else {
        DWORD written = 0;
        if (WriteFile(h, jsonPtr, bytes, &written, nullptr) && written == bytes) {
            FlushFileBuffers(h);
            writeOk = true;
        } else {
            lastErr = GetLastError();
        }
        CloseHandle(h);
    }
    bool moveOk = false;
    if (writeOk) {
        if (MoveFileExW(tmpW, pathW, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
            moveOk = true;
        } else {
            lastErr = GetLastError();
            DeleteFileW(tmpW);
        }
    } else {
        DeleteFileW(tmpW);
    }
    JbFree(jb);

    char tempUtf8[MAX_PATH * 4];
    Utf8FromWide(tmpW, tempUtf8, sizeof(tempUtf8));
    char tempEsc[MAX_PATH * 4 * 2];
    JsonEscape(tempUtf8, tempEsc, sizeof(tempEsc));

    if (!moveOk) {
        char ef[512];
        _snprintf_s(ef, sizeof(ef), _TRUNCATE,
                    "\"stage\":\"%s\",\"code\":\"0x%08X\",\"path\":\"%s\"",
                    writeOk ? "move" : "write", (unsigned)lastErr, pathEsc);
        EmitState("state_error", "error", ef, direct);
        char sf[1536];
        _snprintf_s(sf, sizeof(sf), _TRUNCATE,
                    "\"path\":\"%s\",\"ok\":0,\"bytes\":0,\"reason\":\"%s\",\"our_reason\":\"%s\"",
                    pathEsc, reasonCard, reason ? reason : "");
        EmitState("state_save", "fail", sf, direct);
        _snprintf_s(sf, sizeof(sf), _TRUNCATE,
                    "\"path\":\"%s\",\"ok\":0,\"bytes\":0,\"reason\":\"%s\",\"our_reason\":\"%s\","
                    "\"schema_version\":%d,\"atomic\":0,\"temp_path\":\"%s\",\"pid\":%lu,"
                    "\"error\":\"0x%08X\"",
                    pathEsc, reasonCard, reason ? reason : "", outSchema, tempEsc,
                    (unsigned long)GetCurrentProcessId(), (unsigned)lastErr);
        EmitState("sidecar_write", "fail", sf, direct);
        char plain[1024];
        _snprintf_s(plain, sizeof(plain), _TRUNCATE,
                    "[State] save FAILED reason=%s err=0x%08X path=%s", reason ? reason : "",
                    (unsigned)lastErr, pathUtf8);
        LogStatePlain(plain, direct);
        return false;
    }

    char sha[65] = { 0 };
    if (!Sha256FileW(pathW, sha)) strcpy_s(sha, sizeof(sha), "");
    g_st.dirty = false;

    char qEsc[MAX_PATH * 4 * 2 + 32];
    JsonEscape(quarantineUtf8, qEsc, sizeof(qEsc));
    char qField[MAX_PATH * 4 * 2 + 40];
    if (quarantineUtf8[0]) _snprintf_s(qField, sizeof(qField), _TRUNCATE, "\"%s\"", qEsc);
    else strcpy_s(qField, sizeof(qField), "null");
    char sf[4096];
    _snprintf_s(sf, sizeof(sf), _TRUNCATE,
                "\"path\":\"%s\",\"ok\":1,\"bytes\":%lu,\"reason\":\"%s\",\"schema\":%d,"
                "\"atomic\":1,\"sha256\":\"%s\",\"run_count\":%llu,\"counter\":%llu,"
                "\"pid\":%lu,\"temp_cleaned\":1,\"quarantine_path\":%s,\"after_state_valid\":1",
                pathEsc, (unsigned long)bytes, reason ? reason : "", outSchema, sha,
                (unsigned long long)g_st.runCount, (unsigned long long)g_st.p6Counter,
                (unsigned long)GetCurrentProcessId(), qField);
    EmitState("state_save", "info", sf, direct);
    // Frozen P6 card alias event (schema_version field, reason key->event mapping, temp_path).
    _snprintf_s(sf, sizeof(sf), _TRUNCATE,
                "\"reason\":\"%s\",\"our_reason\":\"%s\",\"path\":\"%s\",\"bytes\":%lu,"
                "\"sha256\":\"%s\",\"canonical_sha256\":\"%s\",\"schema_version\":%d,\"atomic\":1,"
                "\"temp_path\":\"%s\",\"temp_cleaned\":1,\"pid\":%lu,\"quarantine_path\":%s,"
                "\"after_state_valid\":1,\"run_count\":%llu,\"counter\":%llu",
                reasonCard, reason ? reason : "", pathEsc, (unsigned long)bytes, sha, sha,
                outSchema, tempEsc, (unsigned long)GetCurrentProcessId(), qField,
                (unsigned long long)g_st.runCount, (unsigned long long)g_st.p6Counter);
    EmitState("sidecar_write", "info", sf, direct);
    char plain[1024];
    _snprintf_s(plain, sizeof(plain), _TRUNCATE,
                "[State] save reason=%s ok=1 bytes=%lu run_count=%llu counter=%llu path=%s",
                reason ? reason : "", (unsigned long)bytes,
                (unsigned long long)g_st.runCount, (unsigned long long)g_st.p6Counter, pathUtf8);
    LogStatePlain(plain, direct);
    return true;
}

}  // namespace

void State_InitLock()
{
    EnsureStateCs();
}

bool State_LoadAndLog()
{
    EnsureStateCs();
    EnterCriticalSection(&g_stateCs);
    ZeroMemory(&g_st, sizeof(g_st));
    g_st.note[0] = 0;
    strcpy_s(g_st.note, sizeof(g_st.note), "probe");
    MakeSessionId(g_st.sessionId);
    FeatureState_ResetDefaults(&g_st.feat);

    const wchar_t* pathW = g_cfg.statePathW;
    char pathUtf8[MAX_PATH * 4] = "";
    if (pathW && pathW[0]) Utf8FromWide(pathW, pathUtf8, sizeof(pathUtf8));
    char pathEsc[MAX_PATH * 4 * 2];
    JsonEscape(pathUtf8, pathEsc, sizeof(pathEsc));
    if (pathUtf8[0]) EmitSidecarPathCheck(pathUtf8, pathEsc);
    const int missingAliasSchema = g_cfg.featureAny ? 2 : 1;

    if (!pathW || !pathW[0]) {
        char fields[512];
        _snprintf_s(fields, sizeof(fields), _TRUNCATE,
                    "\"stage\":\"load\",\"code\":\"state_path_empty\"");
        EmitState("state_error", "error", fields, false);
        g_st.loaded = false;
        LeaveCriticalSection(&g_stateCs);
        return false;
    }

    bool missing = false;
    bool readOk = false;
    char* data = nullptr;
    DWORD fileSize = 0;
    DWORD openErr = 0;
    HANDLE h = CreateFileW(pathW, GENERIC_READ,
                           FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                           OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) {
        openErr = GetLastError();
        if (openErr == ERROR_FILE_NOT_FOUND || openErr == ERROR_PATH_NOT_FOUND ||
            openErr == ERROR_INVALID_NAME) {
            missing = true;
        }
    } else {
        fileSize = GetFileSize(h, nullptr);
        if (fileSize != INVALID_FILE_SIZE && fileSize > 0 && fileSize <= 1024 * 1024) {
            data = (char*)malloc(fileSize + 1);
            if (data) {
                DWORD got = 0;
                if (ReadFile(h, data, fileSize, &got, nullptr) && got == fileSize) {
                    data[fileSize] = 0;
                    readOk = true;
                }
            }
        }
        CloseHandle(h);
    }

    if (missing) {
        g_st.loaded = true;
        g_st.runCount = 1;
        g_st.p6Counter = 1;
        g_st.lastPid = (unsigned long)GetCurrentProcessId();
        strcpy_s(g_st.note, sizeof(g_st.note), "probe");
        UtcNowIso(g_st.updatedUtc);
        g_st.dirty = true;
        g_st.hadValidFile = false;
        g_st.fileSchema = 0;
        FeatureState_ResetDefaults(&g_st.feat);
        char fields[2048];
        _snprintf_s(fields, sizeof(fields), _TRUNCATE,
                    "\"path\":\"%s\",\"existed\":0,\"ok\":1,\"missing\":1,\"schema\":0,"
                    "\"run_count\":0,\"counter\":0,\"next_run_count\":1,\"next_counter\":1",
                    pathEsc);
        EmitState("state_load", "info", fields, false);
        EmitSidecarLoadAlias(pathEsc, "missing", true, 1, "default", false, nullptr,
                             missingAliasSchema);
        Log_Plain("[State] load missing=1 fresh run_count=1 counter=1 path=%s", pathUtf8);
        LeaveCriticalSection(&g_stateCs);
        return true;
    }

    if (openErr != 0 || !readOk) {
        // unreadable or empty/oversized file -> treat as truncated/corrupt fallback
        const char* errStr = (openErr != 0) ? "open_failed" : "truncated";
        char fields[1024];
        _snprintf_s(fields, sizeof(fields), _TRUNCATE,
                    "\"path\":\"%s\",\"existed\":1,\"ok\":0,\"schema\":0,\"run_count\":0,\"counter\":0,"
                    "\"error\":\"%s\"", pathEsc, errStr);
        EmitState("state_load", "info", fields, false);
        {
            const char* cardOutcome = (strcmp(errStr, "truncated") == 0) ? "truncated" : "corrupt";
            EmitSidecarLoadAlias(pathEsc, cardOutcome, true, 1, "default", true, errStr,
                                 missingAliasSchema);
        }
        _snprintf_s(fields, sizeof(fields), _TRUNCATE, "\"path\":\"%s\",\"error\":\"%s\"",
                    pathEsc, errStr);
        EmitState("state_corrupt_fallback", "info", fields, false);
        Log_Plain("[State] WARNING corrupt fallback error=%s path=%s (fresh state, file preserved until save)",
                  errStr, pathUtf8);
        g_st.loaded = true;
        g_st.corruptFallback = true;
        g_st.corruptOnDisk = true;
        g_st.runCount = 1;
        g_st.p6Counter = 1;
        g_st.dirty = true;
        g_st.hadValidFile = false;
        g_st.fileSchema = 0;
        FeatureState_ResetDefaults(&g_st.feat);
        if (data) free(data);
        LeaveCriticalSection(&g_stateCs);
        return false;
    }

    ParsedState ps;
    bool truncated = false;
    const bool syntaxOk = ParseStateJson(data, fileSize, &ps, &truncated);

    const char* errStr = nullptr;
    bool featureParseOk = true;
    if (!syntaxOk) {
        errStr = truncated ? "truncated" : "corrupt";
    } else if (!ps.haveSchema) {
        errStr = "corrupt";
    } else if (ps.schema != 1 && ps.schema != 2) {
        errStr = "schema_unsupported";
    } else if (!ps.haveRunCount || !ps.haveProbe || !ps.haveCounter) {
        errStr = "corrupt";
    } else if (ps.schema == 2) {
        featureParseOk = ParseFeatureSections(data, fileSize, &g_st.feat);
        if (!featureParseOk) errStr = "corrupt";
    }
    free(data);
    data = nullptr;

    if (errStr) {
        char fields[1024];
        _snprintf_s(fields, sizeof(fields), _TRUNCATE,
                    "\"path\":\"%s\",\"existed\":1,\"ok\":0,\"schema\":%lld,"
                    "\"run_count\":0,\"counter\":0,\"error\":\"%s\"",
                    pathEsc, ps.haveSchema ? ps.schema : 0LL, errStr);
        EmitState("state_load", "info", fields, false);
        {
            const char* cardOutcome = (strcmp(errStr, "truncated") == 0) ? "truncated" : "corrupt";
            EmitSidecarLoadAlias(pathEsc, cardOutcome, true, 1, "default", true, errStr,
                                 missingAliasSchema);
        }
        char cf[1024];
        _snprintf_s(cf, sizeof(cf), _TRUNCATE, "\"path\":\"%s\",\"error\":\"%s\"", pathEsc, errStr);
        EmitState("state_corrupt_fallback", "info", cf, false);
        Log_Plain("[State] WARNING corrupt fallback error=%s path=%s (fresh state, file preserved until save)",
                  errStr, pathUtf8);
        g_st.loaded = true;
        g_st.corruptFallback = true;
        g_st.corruptOnDisk = true;
        g_st.runCount = 1;
        g_st.p6Counter = 1;
        g_st.dirty = true;
        g_st.hadValidFile = false;
        g_st.fileSchema = 0;
        FeatureState_ResetDefaults(&g_st.feat);
        LeaveCriticalSection(&g_stateCs);
        return false;
    }

    const unsigned long long oldRun = ps.runCount;
    const unsigned long long oldCounter = ps.counter;
    const int loadedSchema = (int)ps.schema;
    g_st.loaded = true;
    g_st.corruptFallback = false;
    g_st.corruptOnDisk = false;
    g_st.hadValidFile = true;
    g_st.fileSchema = loadedSchema;
    if (loadedSchema == 1) FeatureState_ResetDefaults(&g_st.feat);
    g_st.runCount = oldRun + 1;
    g_st.p6Counter = oldCounter + 1;
    g_st.lastPid = (unsigned long)GetCurrentProcessId();
    g_st.dirty = true;
    {
        char fields[2048];
        _snprintf_s(fields, sizeof(fields), _TRUNCATE,
                    "\"path\":\"%s\",\"existed\":1,\"ok\":1,\"schema\":%d,"
                    "\"run_count\":%llu,\"counter\":%llu,\"next_run_count\":%llu,\"next_counter\":%llu,"
                    "\"bytes\":%lu",
                    pathEsc, loadedSchema, oldRun, oldCounter, g_st.runCount, g_st.p6Counter,
                    (unsigned long)fileSize);
        EmitState("state_load", "info", fields, false);
        EmitSidecarLoadAlias(pathEsc, "ok", false, 0, "loaded", false, nullptr, loadedSchema);
        char fileSha[65] = { 0 };
        if (!Sha256FileW(pathW, fileSha)) strcpy_s(fileSha, sizeof(fileSha), "");
        char rf[2048];
        if (loadedSchema == 2) {
            _snprintf_s(rf, sizeof(rf), _TRUNCATE,
                        "\"path\":\"%s\",\"schema_version\":2,\"sha256\":\"%s\","
                        "\"canonical_sha256\":\"%s\",\"fields_compared\":4,\"exact_roundtrip\":0,"
                        "\"pid\":%lu,\"roundtrip_note\":\"feature state v2: counters increment per launch; "
                        "feature sections parsed/preserved (session pointers cleared on feature load)\"",
                        pathEsc, fileSha, fileSha, (unsigned long)GetCurrentProcessId());
        } else {
            _snprintf_s(rf, sizeof(rf), _TRUNCATE,
                        "\"path\":\"%s\",\"schema_version\":1,\"sha256\":\"%s\","
                        "\"canonical_sha256\":\"%s\",\"fields_compared\":4,\"exact_roundtrip\":0,"
                        "\"pid\":%lu,\"roundtrip_note\":\"probe state v1: counters increment per launch; "
                        "fixture fields (manhunt/nemesis/contracts/empire values) are not preserved\"",
                        pathEsc, fileSha, fileSha, (unsigned long)GetCurrentProcessId());
        }
        EmitState("sidecar_restore", "info", rf, false);
    }
    Log_Plain("[State] load ok schema=%d run_count=%llu counter=%llu -> next run_count=%llu counter=%llu path=%s",
              loadedSchema, oldRun, oldCounter, g_st.runCount, g_st.p6Counter, pathUtf8);
    LeaveCriticalSection(&g_stateCs);
    return true;
}

bool State_Save(const char* reason)
{
    EnsureStateCs();
    EnterCriticalSection(&g_stateCs);
    bool ok = SaveLocked(reason, false);
    LeaveCriticalSection(&g_stateCs);
    return ok;
}

bool State_TrySaveDirect(const char* reason)
{
    EnsureStateCs();
    if (!TryEnterCriticalSection(&g_stateCs)) return false;
    bool ok = SaveLocked(reason, true);
    LeaveCriticalSection(&g_stateCs);
    return ok;
}

bool State_IsDirty()
{
    EnsureStateCs();
    EnterCriticalSection(&g_stateCs);
    bool d = g_st.dirty;
    LeaveCriticalSection(&g_stateCs);
    return d;
}

void State_MarkDirty()
{
    EnsureStateCs();
    EnterCriticalSection(&g_stateCs);
    g_st.dirty = true;
    LeaveCriticalSection(&g_stateCs);
}

void State_GetInfo(StateInfo* out)
{
    if (!out) return;
    ZeroMemory(out, sizeof(*out));
    EnsureStateCs();
    EnterCriticalSection(&g_stateCs);
    out->loaded = g_st.loaded;
    out->corruptFallback = g_st.corruptFallback;
    out->runCount = g_st.runCount;
    out->p6Counter = g_st.p6Counter;
    strcpy_s(out->sessionId, sizeof(out->sessionId), g_st.sessionId);
    strcpy_s(out->note, sizeof(out->note), g_cfg.p6Note[0] ? g_cfg.p6Note : g_st.note);
    LeaveCriticalSection(&g_stateCs);
}

// ---- CORE-V3 schema v2 feature APIs (worker thread only) -----------------------------------
void State_LoadFeatures(FeatureState* out)
{
    if (!out) return;
    EnsureStateCs();
    EnterCriticalSection(&g_stateCs);
    *out = g_st.feat;
    FeatureState_ClearSessionPointers(out);
    LeaveCriticalSection(&g_stateCs);
}

void State_PeekFeatures(FeatureState* out)
{
    if (!out) return;
    EnsureStateCs();
    EnterCriticalSection(&g_stateCs);
    *out = g_st.feat;
    LeaveCriticalSection(&g_stateCs);
}

void State_StoreFeatures(const FeatureState* in)
{
    if (!in) return;
    EnsureStateCs();
    EnterCriticalSection(&g_stateCs);
    g_st.feat = *in;
    LeaveCriticalSection(&g_stateCs);
}

int State_LoadedSchema()
{
    EnsureStateCs();
    EnterCriticalSection(&g_stateCs);
    int s = g_st.fileSchema;
    if (s < 1 || s > 2) s = 1;
    LeaveCriticalSection(&g_stateCs);
    return s;
}

bool State_HadValidFile()
{
    EnsureStateCs();
    EnterCriticalSection(&g_stateCs);
    bool v = g_st.hadValidFile;
    LeaveCriticalSection(&g_stateCs);
    return v;
}

bool State_WasSchema2()
{
    EnsureStateCs();
    EnterCriticalSection(&g_stateCs);
    bool v = (g_st.fileSchema == 2);
    LeaveCriticalSection(&g_stateCs);
    return v;
}

bool State_PathCheckFlags(const wchar_t* pathW, int* insideSaves, int* insideGameDir, int* isForge)
{
    if (insideSaves) *insideSaves = 0;
    if (insideGameDir) *insideGameDir = 0;
    if (isForge) *isForge = 0;
    if (!pathW || !pathW[0]) return false;
    char pathUtf8[MAX_PATH * 4] = "";
    Utf8FromWide(pathW, pathUtf8, sizeof(pathUtf8));
    if (!pathUtf8[0]) return false;
    int a = 0, b = 0, c = 0;
    ComputePathFlags(pathUtf8, &a, &b, &c);
    if (insideSaves) *insideSaves = a;
    if (insideGameDir) *insideGameDir = b;
    if (isForge) *isForge = c;
    return true;
}


