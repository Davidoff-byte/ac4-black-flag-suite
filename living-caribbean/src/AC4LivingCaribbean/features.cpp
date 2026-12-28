// AC4LivingCaribbean - CORE-V3 Phase 3 feature orchestrator (FEATURE-DESIGN sections 2 & 7).
// Owns config validation/deps, the copied FeatureWorldView, queued health records, ordered 1 Hz
// tick (Manhunt -> Nemesis -> Contracts -> Empire), feature event queue, Feature_Notify (sanitize
// <=191 B, dedupe (feature,code) within 2 s, overlay notice + journal + [Notify]), panel rebuild
// and Feature_PanelKeyVK polling, and sidecar dirty/periodic/exit persistence.
// Worker thread only; all calls are guarded by g_cfg.featureAny so feature-off probe runs keep
// their exact event/log/schema-v1 behaviour.
#include "features.h"
#include "native_war.h"
#include "native_pages.h"
#include "common.h"
#include "..\overlay\overlay_api.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// N20 pause page (native.cpp, native_fleet.cpp, native_naval.cpp)
int Native_View();
int Fleet_PanelView(int view, char lines[][160], int maxLines);
int Naval_PanelLines(char lines[][160], int maxLines);
bool Fleet_Chart(OverlayChart* o);

namespace {

FeatureState g_feat;
FeatureWorldView g_wv;
bool g_featuresInited = false;
bool g_enabled[4] = { false, false, false, false };  // manhunt, nemesis, contracts, empire
bool g_overlayOk = true;
bool g_p6Loaded = false;

const int kFeatureEventCap = 64;
FeatureEvent g_events[kFeatureEventCap];
int g_eventCount = 0;

FeatureHealthRecord g_healthQ[FEATURE_MAX_HEALTH_QUEUE];
int g_hqStart = 0;
int g_hqCount = 0;

bool g_keyEdges[8] = { false, false, false, false, false, false, false, false };
bool g_keyWasAccept = false;
bool g_keyWasAbandon = false;
bool g_keyWasCycle = false;
bool g_keyWasPanel = false;

bool g_featureStateDirty = false;
bool g_pendingSave = false;
uint64_t g_lastFeatureSaveMs = 0;
bool g_wasActive = false;
bool g_enumeratedThisTick = false;
bool g_overlayUnavailableLogged = false;

// clone spawn request/result plumbing
bool g_clonePending = false;
int g_clonePendingReq = 0;
uint32_t g_clonePendingWorld = 0;
uint32_t g_clonePendingPlayer = 0;
FeatureCloneSpawnResult g_cloneRes[3];
bool g_cloneResReady[3] = { false, false, false };

// Feature_Notify dedupe table (feature, code) within 2 s.
struct NoticeDedupeEnt {
    char feature[32];
    char code[64];
    uint64_t tickMs;
};
const int kDedupeCap = 64;
NoticeDedupeEnt g_dedupe[kDedupeCap];
int g_dedupeCount = 0;
int g_noticeSeq = 0;

// Panel state.
bool g_panelDirty = true;
int g_lastPanelVisible = 0;
int g_panelLineCount = 0;
char g_panelTitle[FEAT_STR_TITLE] = "Living Caribbean - Director";

const char* kFeatureNames[4] = { "manhunt", "nemesis", "contracts", "empire" };

int FeatureIndex(const char* feature)
{
    if (!feature) return -1;
    for (int i = 0; i < 4; ++i) if (strcmp(feature, kFeatureNames[i]) == 0) return i;
    return -1;
}

int FeatureInitialCheckIdx(const char* feature)
{
    const int idx = FeatureIndex(feature);
    return idx >= 0 ? idx : 0;
}

const char* FeatureInitialCheckStr(int idx)
{
    switch (idx) {
        case 1: return "O3-1";
        case 2: return "O4-1";
        case 3: return "O5-1";
        default: return "O2-1";
    }
}

void FeatureEmitConfig(const char* feature, bool enabled, bool keysOk, bool depsOk)
{
    const int idx = FeatureInitialCheckIdx(feature);
    char fields[256];
    _snprintf_s(fields, sizeof(fields), _TRUNCATE,
                "\"feature\":\"%s\",\"enabled\":%d,\"keys_ok\":%d,\"deps_ok\":%d",
                feature, enabled ? 1 : 0, keysOk ? 1 : 0, depsOk ? 1 : 0);
    Feature_EmitEvent(Feature_CardForFeature(feature), FeatureInitialCheckStr(idx),
                      "feature_config", "info", fields);
    Log_Plain("[Features] config feature=%s enabled=%d keys_ok=%d deps_ok=%d",
              feature, enabled ? 1 : 0, keysOk ? 1 : 0, depsOk ? 1 : 0);
}

void FeatureEmitError(const char* feature, const char* check, const char* code, const char* detail)
{
    char cE[128], dE[512];
    JsonEscape(code ? code : "", cE, sizeof(cE));
    JsonEscape(detail ? detail : "", dE, sizeof(dE));
    char fields[768];
    _snprintf_s(fields, sizeof(fields), _TRUNCATE,
                "\"feature\":\"%s\",\"code\":\"%s\",\"detail\":\"%s\"",
                feature, cE, dE);
    Feature_EmitEvent(Feature_CardForFeature(feature), check, "feature_error", "error", fields);
    Log_Plain("[Features] error feature=%s check=%s code=%s detail=%s",
              feature, check, code ? code : "", detail ? detail : "");
}

void FeatureEmitManhuntConfig(const char* effectiveSource)
{
    char spUtf8[MAX_PATH * 4] = "";
    if (g_cfg.statePathW[0]) Utf8FromWide(g_cfg.statePathW, spUtf8, sizeof(spUtf8));
    char spE[MAX_PATH * 8];
    JsonEscape(spUtf8, spE, sizeof(spE));
    char fields[2048];
    _snprintf_s(fields, sizeof(fields), _TRUNCATE,
                "\"enable\":1,\"source\":\"%s\",\"heat_source\":\"%s\","
                "\"heat_per_npc_damage\":%.3f,\"heat_per_kill_bonus\":%.3f,"
                "\"tier2_heat\":%.3f,\"tier3_heat\":%.3f,"
                "\"heat_per_notoriety\":%.3f,\"notoriety_delta_min\":%d,\"calm_seconds\":%d,"
                "\"calm_decay_per_sec\":%.3f,\"cooldown_seconds\":%d,\"dispatch_delay_seconds\":%d,"
                "\"max_active_tier1\":%d,\"max_active_tier2\":%d,\"max_active_tier3\":%d,"
                "\"hunter_timeout_seconds\":%d,\"state_path\":\"%s\","
                "\"deps\":{\"p6\":%d,\"observe\":%d,\"snapshot\":%d,\"p4\":%d,\"p2_clone\":%d,"
                "\"p2_route_verified\":%d}",
                effectiveSource ? effectiveSource : "conscript",
                g_cfg.manhuntHeatSource, (double)g_cfg.manhuntHeatPerNpcDamage,
                (double)g_cfg.manhuntHeatPerKillBonus,
                (double)g_cfg.manhuntTier2Heat, (double)g_cfg.manhuntTier3Heat,
                (double)g_cfg.manhuntHeatPerNotoriety, g_cfg.manhuntNotorietyDeltaMin,
                g_cfg.manhuntCalmSeconds, (double)g_cfg.manhuntCalmDecayPerSec,
                g_cfg.manhuntCooldownSeconds, g_cfg.manhuntDispatchDelaySeconds,
                g_cfg.manhuntMaxActiveTier1, g_cfg.manhuntMaxActiveTier2,
                g_cfg.manhuntMaxActiveTier3, g_cfg.manhuntHunterTimeoutSeconds, spE,
                g_p6Loaded ? 1 : 0, g_cfg.observeEnable ? 1 : 0, g_cfg.snapshotEnable ? 1 : 0,
                g_cfg.p4Enable ? 1 : 0,
                (effectiveSource && strcmp(effectiveSource, "clone") == 0) ? 1 : 0,
                Probe_FeatureRouteVerified() ? 1 : 0);
    Feature_EmitEvent("O2", "O2-1", "manhunt_config", "info", fields);
    Log_Plain("[Manhunt] config source=%s heat_source=%s tier2=%.1f tier3=%.1f dispatch_delay=%ds cooldown=%ds",
              effectiveSource ? effectiveSource : "conscript", g_cfg.manhuntHeatSource,
              (double)g_cfg.manhuntTier2Heat,
              (double)g_cfg.manhuntTier3Heat, g_cfg.manhuntDispatchDelaySeconds,
              g_cfg.manhuntCooldownSeconds);
}

void FeatureEmitOverlayUnavailable(const char* feature)
{
    if (g_overlayUnavailableLogged) return;
    g_overlayUnavailableLogged = true;
    const int idx = FeatureInitialCheckIdx(feature);
    char fields[512];
    _snprintf_s(fields, sizeof(fields), _TRUNCATE,
                "\"feature\":\"%s\",\"code\":\"overlay_unavailable\",\"text\":\"\",\"shown\":0,"
                "\"notice_seq\":0,\"color_rgb\":\"0x000000\",\"duration_ms\":0,"
                "\"reason\":\"overlay_unavailable\"",
                feature);
    Feature_EmitEvent(Feature_CardForFeature(feature), FeatureInitialCheckStr(idx),
                      "feature_notice", "fail", fields);
    Log_Plain("[Notify] feature=%s code=overlay_unavailable shown=0 reason=overlay_unavailable",
              feature);
}

const char* PanelCheck()
{
    if ((g_featuresInited ? g_enabled[2] : g_cfg.contractsEnable)) return "O4-5";
    if ((g_featuresInited ? g_enabled[3] : g_cfg.empireEnable)) return "O5-5";
    if ((g_featuresInited ? g_enabled[1] : g_cfg.nemesisEnable)) return "O3-2";
    return "O2-1";
}

void EmitPanelEvent(const char* reason, int visible, int lineCount, const char* patch)
{
    char titleE[256];
    JsonEscape(g_panelTitle, titleE, sizeof(titleE));
    const char* check = PanelCheck();
    char fields[768];
    _snprintf_s(fields, sizeof(fields), _TRUNCATE,
                "\"feature\":\"panel\",\"visible\":%d,\"line_count\":%d,\"title\":\"%s\",\"reason\":\"%s\"",
                visible, lineCount, titleE, reason ? reason : "");
    if (patch && patch[0]) {
        /* reserved for per-feature attribution in future card versions */
    }
    Feature_EmitEvent(Feature_CardForCheck(check), check, "feature_panel", "info", fields);
    Log_Plain("[Notify] panel visible=%d lines=%d reason=%s title=%s",
              visible, lineCount, reason ? reason : "", g_panelTitle);
}

void BuildPanelLines(char lines[64][160], int* countOut)
{
    int n = 0;
    int maxLines = g_cfg.featurePanelLines;
    if (maxLines < 1) maxLines = 1;
    if (maxLines > 64) maxLines = 64;

    auto addLine = [&](const char* text) {
        if (n >= maxLines || n >= 64) return;
        Feature_StrCopy(lines[n], 160, text ? text : "");
        ++n;
    };
    char buf[256];
    // N20: one view per item of the pause page (native.cpp): 0 sea chart, 1 captains, 2 contracts, 3 ports, 4 tidings
    const int view = Native_View();
    static const char* const kTitles[5] = { "sea chart", "captains", "contracts", "places", "news" };
    strcpy_s(g_panelTitle, kTitles[view >= 0 && view < 5 ? view : 0]);
    if (view == 0 || view == 1 || view == 4) {
        static char fl[64][160];
        const int k = Fleet_PanelView(view, fl, view == 0 ? 7 : (view == 1 ? 17 : 24));
        if (view == 1) addLine("# Pirates, nearest first");
        for (int i = 0; i < k; ++i) addLine(fl[i]);
        if (view == 1) {
            const int c = Naval_PanelLines(fl, 6);
            addLine("# Navy captains");
            for (int i = 0; i < c; ++i) addLine(fl[i]);
            if (!c) addLine("~ None met yet: they command frigates and larger");
        }
        *countOut = n;
        return;
    }
    if (view == 2) {
        const FeatureContractsState& cs = g_feat.contracts;
        const FeatureContractOffer* act = nullptr;
        for (int i = 0; i < cs.offer_count && i < FEAT_OFFERS_CAP; ++i) if (cs.active_id[0] && !strcmp(cs.offers[i].id, cs.active_id)) act = &cs.offers[i];
        addLine("# In progress");
        if (act) { _snprintf_s(buf, sizeof(buf), _TRUNCATE, "* %s\t%d R", act->title, act->reward); addLine(buf); _snprintf_s(buf, sizeof(buf), _TRUNCATE, "~ %s", act->desc); addLine(buf); }
        else addLine("~ No contract accepted");
        addLine("# On offer");
        int shown = 0;
        for (int i = 0; i < cs.offer_count && i < FEAT_OFFERS_CAP; ++i) {
            const FeatureContractOffer& o = cs.offers[i];
            if (&o == act || strcmp(o.status, "offered")) continue;
            _snprintf_s(buf, sizeof(buf), _TRUNCATE, "%s%s\t%d R", shown ? "" : "* ", o.title, o.reward); addLine(buf);
            _snprintf_s(buf, sizeof(buf), _TRUNCATE, "~ %s", o.desc); addLine(buf);
            ++shown;
        }
        if (!shown) addLine("~ Nothing on offer now. New contracts come in while you play");
        else addLine("~ Accept and refuse act on the first one, in gold");
        _snprintf_s(buf, sizeof(buf), _TRUNCATE, "Completed %d, failed %d", cs.completed_count, cs.failed_count); addLine("# Record"); addLine(buf);
        *countOut = n;
        return;
    }
    const FeatureEmpireState& em = g_feat.empire;
    addLine("# Who holds each port");
    for (int i = 0; i < em.territory_count && i < FEAT_TERR_CAP; ++i) {
        const FeatureEmpireTerritory& t = em.territories[i];
        const bool ours = !strcmp(t.owner, "brotherhood");
        _snprintf_s(buf, sizeof(buf), _TRUNCATE, "%s%s\t%s, influence %d%s", ours ? "* " : "", t.name[0] ? t.name : t.id, ours ? "the Brotherhood" : "the navy", t.influence, !strcmp(t.id, em.current_territory) ? ", here" : "");
        addLine(buf);
    }
    addLine("~ Completed contracts win influence. A port the Brotherhood holds pays better");
    *countOut = n;
}

void RebuildPanelIfDirty()
{
    if (!g_panelDirty) return;
    g_panelDirty = false;
    if (!g_cfg.featureAny) return;
    char lines[64][160];
    int count = 0;
    BuildPanelLines(lines, &count);
    const int visible = g_overlayOk ? Overlay_IsPanelVisible() : 0;
    if (g_overlayOk) {
        Overlay_PanelClear();
        Overlay_PanelSetTitle(g_panelTitle);
        for (int i = 0; i < count; ++i) Overlay_PanelAddLine(lines[i]);
        static OverlayChart chart;
        Overlay_SetChart(Native_View() == 0 && Fleet_Chart(&chart) ? &chart : nullptr);
    }
    g_panelLineCount = count;
    EmitPanelEvent("rebuild", visible, count, nullptr);
}

void ClearHealthQueue()
{
    g_hqStart = 0;
    g_hqCount = 0;
}

void QueueCloneResult(int req, const FeatureCloneSpawnResult& r)
{
    if (req < 1 || req > 2) return;
    g_cloneRes[req] = r;
    g_cloneResReady[req] = true;
}

}  // namespace

// ---- time / string helpers -----------------------------------------------------------------
int64_t Feature_NowUtcMs()
{
    FILETIME ft;
    GetSystemTimeAsFileTime(&ft);
    ULARGE_INTEGER u;
    u.LowPart = ft.dwLowDateTime;
    u.HighPart = ft.dwHighDateTime;
    const uint64_t ticks = (uint64_t)u.QuadPart; // 100 ns since 1601-01-01
    const uint64_t unix100ns = ticks - 116444736000000000ULL;
    return (int64_t)(unix100ns / 10000ULL);
}

void Feature_FormatUtcMs(int64_t ms, char out[FEAT_STR_LONG])
{
    if (!out) return;
    out[0] = 0;
    const uint64_t unix100ns = (uint64_t)(ms > 0 ? ms : 0) * 10000ULL;
    ULARGE_INTEGER u;
    u.QuadPart = unix100ns + 116444736000000000ULL;
    FILETIME ft;
    ft.dwLowDateTime = u.LowPart;
    ft.dwHighDateTime = u.HighPart;
    SYSTEMTIME st;
    ZeroMemory(&st, sizeof(st));
    if (!FileTimeToSystemTime(&ft, &st)) { strcpy_s(out, FEAT_STR_LONG, ""); return; }
    _snprintf_s(out, FEAT_STR_LONG, _TRUNCATE, "%04u-%02u-%02uT%02u:%02u:%02u.%03uZ",
                (unsigned)st.wYear, (unsigned)st.wMonth, (unsigned)st.wDay,
                (unsigned)st.wHour, (unsigned)st.wMinute, (unsigned)st.wSecond,
                (unsigned)st.wMilliseconds);
}

bool Feature_ParseUtcMs(const char* iso, int64_t* outMs)
{
    if (outMs) *outMs = 0;
    if (!iso || !iso[0]) return false;
    unsigned y = 0, mo = 0, d = 0, h = 0, mi = 0, s = 0, ms = 0;
    int got = sscanf_s(iso, "%u-%u-%uT%u:%u:%u.%uZ", &y, &mo, &d, &h, &mi, &s, &ms);
    if (got != 7) {
        got = sscanf_s(iso, "%u-%u-%uT%u:%u:%uZ", &y, &mo, &d, &h, &mi, &s);
        if (got != 6) return false;
        ms = 0;
    }
    if (y < 1601 || mo < 1 || mo > 12 || d < 1 || d > 31 || h > 23 || mi > 59 || s > 59) return false;
    SYSTEMTIME st;
    ZeroMemory(&st, sizeof(st));
    st.wYear = (WORD)y;
    st.wMonth = (WORD)mo;
    st.wDay = (WORD)d;
    st.wHour = (WORD)h;
    st.wMinute = (WORD)mi;
    st.wSecond = (WORD)s;
    st.wMilliseconds = (WORD)ms;
    FILETIME ft;
    if (!SystemTimeToFileTime(&st, &ft)) return false;
    ULARGE_INTEGER u;
    u.LowPart = ft.dwLowDateTime;
    u.HighPart = ft.dwHighDateTime;
    if (u.QuadPart < 116444736000000000ULL) return false;
    if (outMs) *outMs = (int64_t)((u.QuadPart - 116444736000000000ULL) / 10000ULL);
    return true;
}

void Feature_StrCopy(char* dst, size_t cap, const char* src)
{
    if (!dst || cap == 0) return;
    if (!src) src = "";
    size_t n = strlen(src);
    if (n >= cap) n = cap - 1;
    memcpy(dst, src, n);
    dst[n] = 0;
}

const char* Feature_CardForFeature(const char* feature)
{
    const int idx = FeatureIndex(feature);
    switch (idx) {
        case 0: return "O2";
        case 1: return "O3";
        case 2: return "O4";
        case 3: return "O5";
        default: return "O2";
    }
}

const char* Feature_CardForCheck(const char* check)
{
    if (check && check[0] == 'O') {
        if (check[1] == '3') return "O3";
        if (check[1] == '4') return "O4";
        if (check[1] == '5') return "O5";
    }
    return "O2";
}

bool Feature_IsEnabled(const char* feature)
{
    const int idx = FeatureIndex(feature);
    if (idx < 0) return false;
    if (g_featuresInited) return g_enabled[idx];
    switch (idx) {
        case 0: return g_cfg.manhuntEnable;
        case 1: return g_cfg.nemesisEnable;
        case 2: return g_cfg.contractsEnable;
        default: return g_cfg.empireEnable;
    }
}

void Feature_EmitEvent(const char* card, const char* check, const char* event,
                       const char* outcome, const char* fieldsJson)
{
    Journal_EmitCard(card, check, event, outcome, fieldsJson, nullptr);
}

void Feature_ClearEvents()
{
    g_eventCount = 0;
}

void Feature_QueueEvent(const FeatureEvent& ev)
{
    if (g_eventCount >= kFeatureEventCap) return;
    g_events[g_eventCount++] = ev;
}

int Feature_EventCount()
{
    return g_eventCount;
}

const FeatureEvent* Feature_EventAt(int i)
{
    if (i < 0 || i >= g_eventCount) return nullptr;
    return &g_events[i];
}

bool Feature_ConsumeKeyEdge(int which)
{
    if (which < 0 || which >= 8) return false;
    const bool v = g_keyEdges[which];
    g_keyEdges[which] = false;
    return v;
}

void Feature_InjectKeyEdge(int which)
{
    if (which < 0 || which >= 8) return;
    g_keyEdges[which] = true;
}

// CORE-V5 contracts board (N4-v2): a press on the native pause page latches the director's own edge and asks the probe
// loop (the thread that owns g_feat and runs Features_Tick) to run the contract director once now. The 1 Hz tick does
// not run while the game is paused (N4-v1 run G: all three presses applied only after resume).
static volatile LONG g_boardPending = 0;
void Feature_InjectBoardEdge(int which)
{
    if (which < 0 || which >= 8) return;
    g_keyEdges[which] = true;
    InterlockedExchange(&g_boardPending, 1);
}

// ---- the contracts page (native_pages.h). Row ids: the offer's own number, so a choice survives a changed list -------------
static volatile LONG g_pageAct = 0;   // row * 4 + 1 (A) or 2 (X), 0 none
static int ContractRowId(const char* id) { unsigned h = 0; for (; *id; ++id) h = h * 31u + (unsigned char)*id; return (int)(h % 100000u) + 1; }
void Contracts_PageAct(int row, char button) { InterlockedExchange(&g_pageAct, row * 4 + (button == 'a' ? 1 : 2)); }
void Contracts_Pick(const char* id);
static void ContractsPage()
{
    static PageRow r[PAGE_ROWS_MAX]; int n = 0;
    const FeatureContractsState& cs = g_feat.contracts; n = War_Rows(r, 8); const int sea = n;
    for (int pass = 0; pass < 2; ++pass) for (int i = 0; i < cs.offer_count && i < FEAT_OFFERS_CAP && n < 28; ++i) {
        const FeatureContractOffer& o = cs.offers[i]; const bool act = cs.active_id[0] && !strcmp(o.id, cs.active_id);
        if (act != (pass == 0) || (!act && strcmp(o.status, "offered"))) continue;
        PageRow& p = r[n++]; p = PageRow{}; p.id = ContractRowId(o.id); strncpy_s(p.name, o.title, _TRUNCATE);
        Html(p.info, sizeof(p.info), "<font size='28' color='#E8C878'>%s</font><br><font color='%s'>%s</font><br><br>%s<br><br>Pays <font color='#E8C878'>%d R</font>", o.title, act ? "#FF7A55" : "#B7C4C9", act ? "In progress" : "On offer", o.desc, o.reward);
        if (act) Html(p.info, sizeof(p.info), "<br>Now: %d of 5", o.duration_s);
        if (act) strcpy_s(p.x, "give up this contract"); else if (!cs.active_id[0]) strcpy_s(p.a, "accept");
        if (!act && cs.active_id[0]) Html(p.info, sizeof(p.info), "<br><br>One contract on land at a time.");
    }
    if (!g_cfg.contractsLand) {   // switched off: nothing about land on the page
        if (n == 0) { PageRow& p = r[n++]; p = PageRow{}; p.id = 0; strcpy_s(p.name, "no contracts right now"); Html(p.info, sizeof(p.info), "<font size='28' color='#E8C878'>No contracts right now</font><br><br>New contracts appear while you play."); }
        Pages_Set(PAGE_CONTRACTS, r, n); return;
    }
    if (n == sea) { PageRow& p = r[n++]; p = PageRow{}; p.id = 0; strcpy_s(p.name, "on land: nothing on offer"); Html(p.info, sizeof(p.info), "<font size='28' color='#E8C878'>On land: nothing on offer</font><br><br>New contracts appear while you play on land."); }
    PageRow& p = r[n++]; p = PageRow{}; p.id = 100001; strcpy_s(p.name, "Contracts on land");
    Html(p.info, sizeof(p.info), "<font size='28' color='#E8C878'>Contracts on land</font><br><br>Contracts completed: %d<br>Contracts failed: %d", cs.completed_count, cs.failed_count);
    Pages_Set(PAGE_CONTRACTS, r, n);
}

void Features_BoardPump()
{
    if (g_cfg.featureAny && g_featuresInited && g_enabled[2]) {
        const LONG a = InterlockedExchange(&g_pageAct, 0);
        if (a) {
            const FeatureContractsState& cs = g_feat.contracts;
            for (int i = 0; i < cs.offer_count && i < FEAT_OFFERS_CAP; ++i) if (ContractRowId(cs.offers[i].id) == a / 4) {
                const bool act = cs.active_id[0] && !strcmp(cs.offers[i].id, cs.active_id);
                Contracts_Pick(cs.offers[i].id);
                Feature_InjectBoardEdge(act ? FEAT_KEY_ABANDON : ((a & 3) == 1 ? FEAT_KEY_ACCEPT : FEAT_KEY_REJECT));
                break;
            }
        }
        if (Pages_IsOpen()) { static DWORD last = 0; if (a || GetTickCount() - last >= 500) { last = GetTickCount(); ContractsPage(); } }
    }
    // N20e: the page's view changes while the game is paused, when no feature tick runs (N20-S2: every item kept showing the sea chart)
    if (g_cfg.featureAny && g_featuresInited && g_panelDirty && g_overlayOk && Overlay_IsPanelVisible()) RebuildPanelIfDirty();
    if (!g_cfg.featureAny || !g_featuresInited || !g_enabled[2]) return;
    if (!InterlockedExchange(&g_boardPending, 0)) return;
    Feature_ClearEvents();
    Contracts_Tick(Feature_NowUtcMs(), &g_wv, &g_feat);
    Feature_ClearEvents();
    if (g_featureStateDirty) {
        State_StoreFeatures(&g_feat);
        State_MarkDirty();
        g_featureStateDirty = false;
        g_pendingSave = true;
    }
    RebuildPanelIfDirty();
}

bool Feature_HotkeyStep(bool armed, bool keyDown, bool ctrlDown, bool altDown, bool* wasDown)
{
    const bool combo = keyDown && ctrlDown && altDown;
    bool edge = false;
    if (armed && combo && !(wasDown && *wasDown)) edge = true;
    if (wasDown) *wasDown = combo;
    return edge;
}

void Feature_MarkDirty()
{
    g_featureStateDirty = true;
    g_pendingSave = true;
}

void Feature_MarkPanelDirty()
{
    g_panelDirty = true;
}

void Feature_RequestShowPanel(const char* reason)
{
    (void)reason;
    g_panelDirty = true;
    if (g_overlayOk) Overlay_SetPanelVisible(1);
}

// ---- Feature_Notify --------------------------------------------------------------------------
bool Feature_Notify(const char* feature, const char* check, const char* code, const char* text,
                    unsigned int colorRgb, int durationMs)
{
    if (!feature) feature = "manhunt";
    if (!code) code = "";
    if (durationMs < 0) durationMs = g_cfg.featureNoticeDurationMs;

    // sanitize to one line <= 191 bytes
    char clean[192];
    size_t o = 0;
    const char* in = text ? text : "";
    for (const unsigned char* p = (const unsigned char*)in; *p && o < 191; ++p) {
        unsigned char c = *p;
        if (c == '\r' || c == '\n' || c == '\t' || c < 0x20 || c == 0x7F) c = ' ';
        clean[o++] = (char)c;
    }
    clean[o] = 0;

    // dedupe identical (feature, code) within 2 s
    const uint64_t nowTick = GetTickCount64();
    NoticeDedupeEnt* ent = nullptr;
    for (int i = 0; i < g_dedupeCount; ++i) {
        if (strcmp(g_dedupe[i].feature, feature) == 0 && strcmp(g_dedupe[i].code, code) == 0) {
            ent = &g_dedupe[i];
            break;
        }
    }
    if (ent) {
        if (nowTick >= ent->tickMs && nowTick - ent->tickMs < 2000ULL) return false;
        ent->tickMs = nowTick;
    } else {
        if (g_dedupeCount < kDedupeCap) {
            ent = &g_dedupe[g_dedupeCount++];
        } else {
            int oldest = 0;
            for (int i = 1; i < kDedupeCap; ++i) {
                if (g_dedupe[i].tickMs < g_dedupe[oldest].tickMs) oldest = i;
            }
            ent = &g_dedupe[oldest];
        }
        ZeroMemory(ent, sizeof(*ent));
        Feature_StrCopy(ent->feature, sizeof(ent->feature), feature);
        Feature_StrCopy(ent->code, sizeof(ent->code), code);
        ent->tickMs = nowTick;
    }

    // krys, KRYS-2: 27 of 28 messages were hunter bookkeeping ("Tier 3 heat 95"). On screen now: one plain line when soldiers set out, at most every 5 minutes;
    // everything still goes to the journal with shown 0. New offers are on the contracts page, so they need no message either.
    bool quiet = false;
    if (!strcmp(feature, "manhunt")) {
        static uint64_t lastHunters = 0;
        quiet = strncmp(code, "dispatch_", 9) != 0 || (lastHunters && nowTick - lastHunters < 300000ULL);
        if (!quiet) { lastHunters = nowTick; quiet = true; }
    } else if (!strcmp(feature, "contracts") && strstr(clean, "offers available")) quiet = true;
    const bool shown = g_overlayOk && !quiet;
    if (shown) {
        Ui_Notice(clean, (float)durationMs / 1000.0f, colorRgb);
    }
    const int seq = ++g_noticeSeq;
    char textE[512], codeE[160], featE[64];
    JsonEscape(clean, textE, sizeof(textE));
    JsonEscape(code, codeE, sizeof(codeE));
    JsonEscape(feature, featE, sizeof(featE));
    char fields[1280];
    if (shown) {
        _snprintf_s(fields, sizeof(fields), _TRUNCATE,
                    "\"feature\":\"%s\",\"code\":\"%s\",\"text\":\"%s\",\"shown\":1,"
                    "\"notice_seq\":%d,\"color_rgb\":\"0x%06X\",\"duration_ms\":%d",
                    featE, codeE, textE, seq, colorRgb & 0xFFFFFFu, durationMs);
    } else {
        _snprintf_s(fields, sizeof(fields), _TRUNCATE,
                    "\"feature\":\"%s\",\"code\":\"%s\",\"text\":\"%s\",\"shown\":0,"
                    "\"notice_seq\":%d,\"color_rgb\":\"0x%06X\",\"duration_ms\":%d,"
                    "\"reason\":\"%s\"",
                    featE, codeE, textE, seq, colorRgb & 0xFFFFFFu, durationMs, quiet ? "quiet" : "overlay_unavailable");
    }
    Feature_EmitEvent(Feature_CardForFeature(feature), check ? check : "O2-1",
                      "feature_notice", shown || quiet ? "info" : "fail", fields);
    Log_Plain("[Notify] feature=%s code=%s shown=%d seq=%d text=%s",
              feature, code, shown ? 1 : 0, seq, clean);
    return true;
}

// ---- health record queue --------------------------------------------------------------------
void Feature_OnHookRecord(int cand, uint32_t selfPtr, int lifeArg, int lifeBefore, bool okBefore,
                          int lifeAfter, bool okAfter, int maxLife, bool okMax,
                          uint32_t playerHp, bool playerHpValid)
{
    if (!g_cfg.featureAny) return;
    if (cand != CAND_HEALTH_SETTER && cand != CAND_PLAYER_HEALTH_SETTER) return;
    if (g_hqCount >= FEATURE_MAX_HEALTH_QUEUE) {
        // bounded queue: drop oldest
        g_hqStart = (g_hqStart + 1) % FEATURE_MAX_HEALTH_QUEUE;
        g_hqCount -= 1;
    }
    const int idx = (g_hqStart + g_hqCount) % FEATURE_MAX_HEALTH_QUEUE;
    FeatureHealthRecord& r = g_healthQ[idx];
    r.cand = cand;
    r.self_ptr = selfPtr;
    r.life_arg = lifeArg;
    r.life_before = lifeBefore;
    r.life_after = lifeAfter;
    r.max_life = maxLife;
    r.ok_before = okBefore ? 1 : 0;
    r.ok_after = okAfter ? 1 : 0;
    r.ok_max = okMax ? 1 : 0;
    r.player_hp = playerHp;
    r.player_hp_valid = playerHpValid ? 1 : 0;
    g_hqCount += 1;
}

// ---- clone spawn request plumbing ------------------------------------------------------------
bool Feature_TakeCloneSpawnResult(int requester, FeatureCloneSpawnResult* out)
{
    if (requester < 1 || requester > 2 || !out) return false;
    if (!g_cloneResReady[requester]) return false;
    *out = g_cloneRes[requester];
    g_cloneResReady[requester] = false;
    ZeroMemory(&g_cloneRes[requester], sizeof(g_cloneRes[requester]));
    return true;
}

void Feature_BeginCloneSpawn(int requester, uint32_t world, uint32_t player)
{
    if (requester < 1 || requester > 2) return;
    if (g_clonePending || g_cloneResReady[requester]) return;
    if (g_enumeratedThisTick) {
        // Never spawn on a tick that enumerates entities; defer to Features_ProcessDeferred
        // at the end of a 50 ms loop iteration that did not enumerate.
        g_clonePending = true;
        g_clonePendingReq = requester;
        g_clonePendingWorld = world;
        g_clonePendingPlayer = player;
        return;
    }
    FeatureCloneSpawnResult r;
    ZeroMemory(&r, sizeof(r));
    if (!Probe_FeatureSpawnClone(world, player, &r)) r.ok = 0;
    QueueCloneResult(requester, r);
}

// ---- orchestrator ----------------------------------------------------------------------------
void Features_ResetNotifyForTest()
{
    ZeroMemory(g_dedupe, sizeof(g_dedupe));
    g_dedupeCount = 0;
    g_noticeSeq = 0;
    g_panelDirty = true;
    g_lastPanelVisible = 0;
    g_overlayUnavailableLogged = false;
}

void Features_ResetAllForTest()
{
    ZeroMemory(&g_feat, sizeof(g_feat));
    FeatureState_ResetDefaults(&g_feat);
    ZeroMemory(&g_wv, sizeof(g_wv));
    for (int i = 0; i < 4; ++i) g_enabled[i] = false;
    g_featuresInited = false;
    g_overlayOk = true;
    g_p6Loaded = false;
    g_eventCount = 0;
    ClearHealthQueue();
    for (int i = 0; i < 8; ++i) g_keyEdges[i] = false;
    g_keyWasAccept = g_keyWasAbandon = g_keyWasCycle = g_keyWasPanel = false;
    g_featureStateDirty = false;
    g_pendingSave = false;
    g_lastFeatureSaveMs = 0;
    g_wasActive = false;
    g_enumeratedThisTick = false;
    g_clonePending = false;
    g_clonePendingReq = 0;
    g_clonePendingWorld = g_clonePendingPlayer = 0;
    ZeroMemory(g_cloneRes, sizeof(g_cloneRes));
    for (int i = 0; i < 3; ++i) g_cloneResReady[i] = false;
    g_panelDirty = true;
    g_lastPanelVisible = 0;
    g_panelLineCount = 0;
    Feature_StrCopy(g_panelTitle, sizeof(g_panelTitle), "Living Caribbean - Director");
    Features_ResetNotifyForTest();
}

void Features_Init(bool overlayOk, bool p6Loaded)
{
    if (!g_cfg.featureAny) {
        g_featuresInited = false;
        return;
    }
    g_featuresInited = true;
    g_overlayOk = overlayOk;
    g_p6Loaded = p6Loaded;
    for (int i = 0; i < 4; ++i) g_enabled[i] = false;
    ClearHealthQueue();
    Feature_ClearEvents();
    for (int i = 0; i < 8; ++i) g_keyEdges[i] = false;
    g_keyWasAccept = g_keyWasAbandon = g_keyWasCycle = g_keyWasPanel = false;
    g_featureStateDirty = false;
    g_pendingSave = false;
    g_lastFeatureSaveMs = 0;
    g_wasActive = false;
    g_enumeratedThisTick = false;
    g_clonePending = false;
    g_overlayUnavailableLogged = false;
    ZeroMemory(&g_wv, sizeof(g_wv));
    ZeroMemory(&g_feat, sizeof(g_feat));
    FeatureState rawLoaded;
    State_PeekFeatures(&rawLoaded);   // raw sections for disabled-feature preservation
    State_LoadFeatures(&g_feat);      // clears session-local pointers per design for enabled features

    // Validate the sidecar gate: P6_Enable=1 + explicit [Core] StatePath under the run dir
    // (not inside game dir / saves / .forge) + [Core] LogDir present.
    bool baseOk = false;
    if (g_cfg.p6Enable && g_cfg.hasStatePath && g_cfg.statePathW[0] && g_logDirW[0]) {
        int insideSaves = 0, insideGame = 0, isForge = 0;
        State_PathCheckFlags(g_cfg.statePathW, &insideSaves, &insideGame, &isForge);
        baseOk = (insideSaves == 0 && insideGame == 0 && isForge == 0);
    }

    const bool hadValid = State_HadValidFile();
    bool anyEnabled = false;

    // ----- Manhunt (O2) -----
    {
        const bool cfgEn = g_cfg.manhuntEnable;
        bool keysOk = true, depsOk = true;
        bool disabled = false;
        char src[32];
        Feature_StrCopy(src, sizeof(src), g_cfg.manhuntHunterSource[0] ? g_cfg.manhuntHunterSource : "conscript");
        const char* heatSource = g_cfg.manhuntHeatSource[0] ? g_cfg.manhuntHeatSource : "observer_hp";
        const bool heatIsNotoriety = (strcmp(heatSource, "notoriety") == 0);
        const bool heatIsObserverHp = (strcmp(heatSource, "observer_hp") == 0);
        if (cfgEn) {
            if (!baseOk) {
                depsOk = false;
                disabled = true;
                FeatureEmitError("manhunt", "O2-1", "state_path_required",
                                 "P6_Enable=1, [Core] LogDir and explicit [Core] StatePath under the run dir are required");
            } else {
                if (strcmp(src, "conscript") != 0 && strcmp(src, "clone") != 0) {
                    keysOk = false;
                    disabled = true;
                    FeatureEmitError("manhunt", "O2-1", "invalid_source",
                                     "Manhunt_HunterSource must be conscript or clone");
                }
                if (!heatIsNotoriety && !heatIsObserverHp) {
                    keysOk = false;
                    disabled = true;
                    FeatureEmitError("manhunt", "O2-1", "invalid_heat_source",
                                     "Manhunt_HeatSource must be observer_hp or notoriety");
                }
                // observer_hp heats from queued observer health records (Observe+Snapshot only;
                // P4 not required). notoriety keeps the legacy P4 world_state delta path.
                const bool depsPresent = heatIsObserverHp
                    ? (g_cfg.observeEnable && g_cfg.snapshotEnable)
                    : (g_cfg.observeEnable && g_cfg.snapshotEnable && g_cfg.p4Enable);
                if (depsOk && !depsPresent) {
                    depsOk = false;
                    disabled = true;
                    FeatureEmitError("manhunt", "O2-1", "dep_conflict",
                                     heatIsObserverHp
                                         ? "required Observe_Enable/Snapshot_Enable explicitly disabled"
                                         : "required Observe_Enable/Snapshot_Enable/P4_Enable explicitly disabled");
                }
                if (strcmp(src, "clone") == 0 && !disabled) {
                    if (!Probe_FeatureRouteVerified() || !Probe_FeaturePadHookInstalled() || !g_cfg.p2Enable) {
                        FeatureEmitError("manhunt", "O2-1", "clone_unavailable",
                                         "P2 clone route/pad hook unavailable; falling back to conscript");
                        Feature_StrCopy(src, sizeof(src), "conscript");
                    }
                }
            }
            if (!disabled) {
                g_enabled[0] = true;
                anyEnabled = true;
                FeatureEmitConfig("manhunt", true, keysOk, depsOk);
                FeatureEmitManhuntConfig(src);
                Manhunt_Init(&g_feat, hadValid, src);
            } else {
                FeatureEmitConfig("manhunt", false, keysOk, depsOk);
            }
        } else {
            FeatureEmitConfig("manhunt", false, true, true);
        }
    }

    // ----- Nemesis (O3) -----
    {
        const bool cfgEn = g_cfg.nemesisEnable;
        bool keysOk = true, depsOk = true;
        bool disabled = false;
        char src[32];
        Feature_StrCopy(src, sizeof(src), g_cfg.nemesisHunterSource[0] ? g_cfg.nemesisHunterSource : "conscript");
        if (cfgEn) {
            if (!baseOk) {
                depsOk = false;
                disabled = true;
                FeatureEmitError("nemesis", "O3-1", "state_path_required",
                                 "P6_Enable=1, [Core] LogDir and explicit [Core] StatePath under the run dir are required");
            } else {
                if (strcmp(src, "conscript") != 0 && strcmp(src, "clone") != 0) {
                    keysOk = false;
                    disabled = true;
                    FeatureEmitError("nemesis", "O3-1", "invalid_source",
                                     "Nemesis_HunterSource must be conscript or clone");
                }
                if (depsOk && !(g_cfg.observeEnable && g_cfg.snapshotEnable)) {
                    depsOk = false;
                    disabled = true;
                    FeatureEmitError("nemesis", "O3-1", "dep_conflict",
                                     "required Observe_Enable/Snapshot_Enable explicitly disabled");
                }
                if (strcmp(src, "clone") == 0 && !disabled) {
                    if (!Probe_FeatureRouteVerified() || !Probe_FeaturePadHookInstalled() || !g_cfg.p2Enable) {
                        FeatureEmitError("nemesis", "O3-1", "clone_unavailable",
                                         "P2 clone route/pad hook unavailable; falling back to conscript");
                        Feature_StrCopy(src, sizeof(src), "conscript");
                    }
                }
                if (!disabled && g_cfg.nemesisShipVariant != 0) {
                    FeatureEmitError("nemesis", "O3-1", "ship_unproven",
                                     "Nemesis_ShipVariant nonzero: ship captains are land-only MVP (unproven seam)");
                }
            }
            if (!disabled) {
                g_enabled[1] = true;
                anyEnabled = true;
                FeatureEmitConfig("nemesis", true, keysOk, depsOk);
                Nemesis_Init(&g_feat, hadValid, src);
            } else {
                FeatureEmitConfig("nemesis", false, keysOk, depsOk);
            }
        } else {
            FeatureEmitConfig("nemesis", false, true, true);
        }
    }

    // ----- Contracts (O4) -----
    {
        const bool cfgEn = g_cfg.contractsEnable;
        bool keysOk = true, depsOk = true;
        bool disabled = false;
        if (cfgEn) {
            if (!baseOk) {
                depsOk = false;
                disabled = true;
                FeatureEmitError("contracts", "O4-1", "state_path_required",
                                 "P6_Enable=1, [Core] LogDir and explicit [Core] StatePath under the run dir are required");
            } else if (g_cfg.contractsLand && !(g_cfg.observeEnable && g_cfg.snapshotEnable)) {   // N29r: only the contract on land reads people. With land off (the release) this switched the whole contracts page off: no list, so no contract at sea could be taken
                depsOk = false;
                disabled = true;
                FeatureEmitError("contracts", "O4-1", "dep_conflict",
                                 "required Observe_Enable/Snapshot_Enable explicitly disabled");
            }
            if (!disabled) {
                g_enabled[2] = true;
                anyEnabled = true;
                FeatureEmitConfig("contracts", true, keysOk, depsOk);
                Contracts_Init(&g_feat, hadValid);
            } else {
                FeatureEmitConfig("contracts", false, keysOk, depsOk);
            }
        } else {
            FeatureEmitConfig("contracts", false, true, true);
        }
    }

    // ----- Empire (O5) -----
    {
        const bool cfgEn = g_cfg.empireEnable;
        bool keysOk = true, depsOk = true;
        bool disabled = false;
        if (cfgEn) {
            if (!baseOk) {
                depsOk = false;
                disabled = true;
                FeatureEmitError("empire", "O5-1", "state_path_required",
                                 "P6_Enable=1, [Core] LogDir and explicit [Core] StatePath under the run dir are required");
            } else {
                const char* tid = g_cfg.empireCurrentTerritory;
                const bool validTid = (strcmp(tid, "havana") == 0 || strcmp(tid, "nassau") == 0 ||
                                       strcmp(tid, "kingston") == 0 || strcmp(tid, "charlestown") == 0);
                if (!validTid) {
                    keysOk = false;
                    disabled = true;
                    FeatureEmitError("empire", "O5-1", "invalid_territory",
                                     "Empire_CurrentTerritory must be havana|nassau|kingston|charlestown");
                }
            }
            if (!disabled) {
                g_enabled[3] = true;
                anyEnabled = true;
                FeatureEmitConfig("empire", true, keysOk, depsOk);
                Empire_Init(&g_feat, hadValid);
            } else {
                FeatureEmitConfig("empire", false, keysOk, depsOk);
            }
        } else {
            FeatureEmitConfig("empire", false, true, true);
        }
    }

    // Disabled features keep their loaded sections byte/value-preserved (no session clearing) so a
    // schema-2 save never loses data for features that were disabled by validation.
    if (!g_enabled[0]) g_feat.manhunt = rawLoaded.manhunt;
    if (!g_enabled[1]) g_feat.nemesis = rawLoaded.nemesis;
    if (!g_enabled[2]) g_feat.contracts = rawLoaded.contracts;
    if (!g_enabled[3]) g_feat.empire = rawLoaded.empire;

    if (!g_overlayOk) {
        const char* pick = anyEnabled ? nullptr : "manhunt";
        if (!pick) {
            if (g_enabled[0]) pick = "manhunt";
            else if (g_enabled[1]) pick = "nemesis";
            else if (g_enabled[2]) pick = "contracts";
            else if (g_enabled[3]) pick = "empire";
            else pick = "manhunt";
        }
        FeatureEmitOverlayUnavailable(pick);
    }

    g_lastPanelVisible = g_overlayOk ? Overlay_IsPanelVisible() : 0;
    g_panelDirty = true;
    RebuildPanelIfDirty();
    if (!anyEnabled && g_cfg.featureAny) {
        // Configured features were all disabled by validation; loaded feature sections are still
        // preserved on save (Features_OnExit stores g_feat unchanged).
    }
}

void Features_SetOverlayOk(bool ok)
{
    g_overlayOk = ok;
}

void Features_SetNotorietySample(int valueRaw, bool readable, uint32_t world, uint32_t player)
{
    if (!g_cfg.featureAny) return;
    g_wv.notoriety_sig = valueRaw;
    g_wv.notoriety_valid = readable ? 1 : 0;
    g_wv.notoriety_readable = readable ? 1 : 0;
    if (world) g_wv.world_ptr = world;
    if (player) g_wv.player_ptr = player;
}

void Features_SetEntitySnapshot(const FeatureSoldier* soldiers, int soldierCount,
                                const FeatureSoldier* npcs, int npcCount, int npcTotal,
                                uint32_t clonePtr, uint32_t world, uint32_t player)
{
    if (!g_cfg.featureAny) return;
    if (soldierCount < 0) soldierCount = 0;
    if (soldierCount > FEATURE_MAX_SOLDIERS) soldierCount = FEATURE_MAX_SOLDIERS;
    ZeroMemory(g_wv.soldiers, sizeof(g_wv.soldiers));
    if (soldiers && soldierCount > 0) {
        for (int i = 0; i < soldierCount; ++i) g_wv.soldiers[i] = soldiers[i];
    }
    g_wv.soldier_count = soldierCount;
    // CORE-V3D: health-bound NPC candidate pool (falls back to this when no soldier is eligible).
    if (npcCount < 0) npcCount = 0;
    if (npcCount > FEATURE_MAX_NPCS) npcCount = FEATURE_MAX_NPCS;
    ZeroMemory(g_wv.npcs, sizeof(g_wv.npcs));
    if (npcs && npcCount > 0) {
        for (int i = 0; i < npcCount; ++i) g_wv.npcs[i] = npcs[i];
    }
    g_wv.npc_count = npcCount;
    g_wv.npc_total = (npcTotal < npcCount) ? npcCount : npcTotal;
    g_wv.snapshot_valid = 1;
    g_wv.clone_ptr = clonePtr;
    if (world) g_wv.world_ptr = world;
    if (player) g_wv.player_ptr = player;
}

void Features_SetSoldierSnapshot(const FeatureSoldier* arr, int count, uint32_t clonePtr,
                                 uint32_t world, uint32_t player)
{
    // Legacy entry point: keeps the old signature and clears the CORE-V3D npc pool.
    Features_SetEntitySnapshot(arr, count, nullptr, 0, 0, clonePtr, world, player);
}

void Features_SetPlayerState(int hp, int maxHp, bool hpValid, const float pos[3], bool posValid,
                             uint32_t world, uint32_t player)
{
    if (!g_cfg.featureAny) return;
    g_wv.player_hp_valid = hpValid ? 1 : 0;
    if (hpValid) {
        g_wv.player_hp = hp;
        g_wv.player_hp_max = maxHp;
    }
    g_wv.player_pos_valid = posValid ? 1 : 0;
    if (posValid && pos) {
        g_wv.player_pos[0] = pos[0];
        g_wv.player_pos[1] = pos[1];
        g_wv.player_pos[2] = pos[2];
    }
    if (world) g_wv.world_ptr = world;
    if (player) g_wv.player_ptr = player;
}

void Features_OnActiveWorldEnter(int worldSeq, uint32_t world, uint32_t player)
{
    if (!g_cfg.featureAny) return;
    if (g_wasActive || g_wv.active) Features_OnLeave();
    ZeroMemory(&g_wv, sizeof(g_wv));
    g_wv.active = 1;
    g_wv.world_seq = worldSeq;
    g_wv.world_ptr = world;
    g_wv.player_ptr = player;
    g_wasActive = true;
    Feature_MarkPanelDirty();
}

void Features_OnLeave()
{
    if (!g_cfg.featureAny) return;
    if (g_featuresInited) {
        if (g_enabled[0]) Manhunt_OnWorldLeave(&g_feat);
        if (g_enabled[1]) Nemesis_OnWorldLeave(&g_feat);
        if (g_enabled[2]) Contracts_OnWorldLeave(&g_feat);
        if (g_enabled[3]) Empire_OnWorldLeave(&g_feat);
    }
    const bool was = g_wasActive || g_wv.active != 0;
    g_wv.active = 0;
    g_wv.soldier_count = 0;
    g_wv.npc_count = 0;
    g_wv.npc_total = 0;
    g_wv.snapshot_valid = 0;
    g_wv.notoriety_valid = 0;
    g_wv.player_hp_valid = 0;
    g_wv.player_pos_valid = 0;
    g_wv.clone_ptr = 0;
    g_wasActive = false;
    if (was) RebuildPanelIfDirty();
}

void Features_OnExit()
{
    if (!g_cfg.featureAny || !g_featuresInited) return;
    // Store latest feature state so the existing P6 exit save writes schema 2 once (no double write).
    State_StoreFeatures(&g_feat);
    State_MarkDirty();
}

void Features_Tick(uint64_t nowMonoMs, bool activeNow, bool enumeratedThisTick)
{
    if (!g_cfg.featureAny || !g_featuresInited) return;
    if (!activeNow) {
        if (g_wasActive || g_wv.active) Features_OnLeave();
        return;
    }
    g_enumeratedThisTick = enumeratedThisTick;

    // 1) Queued health records first (structs only; no engine calls/file I/O).
    FeatureHealthRecord recs[FEATURE_MAX_HEALTH_QUEUE];
    int recCount = 0;
    while (g_hqCount > 0 && recCount < FEATURE_MAX_HEALTH_QUEUE) {
        recs[recCount++] = g_healthQ[g_hqStart];
        g_hqStart = (g_hqStart + 1) % FEATURE_MAX_HEALTH_QUEUE;
        g_hqCount -= 1;
    }
    for (int i = 0; i < recCount; ++i) {
        if (g_enabled[0]) Manhunt_OnHealthRecord(recs[i]);
        if (g_enabled[1]) Nemesis_OnHealthRecord(recs[i]);
        if (g_enabled[2]) Contracts_OnHealthRecord(recs[i]);
    }

    // 2) Ordered 1 Hz modules: Manhunt -> Nemesis -> Contracts -> Empire.
    Feature_ClearEvents();
    const int64_t nowUtc = Feature_NowUtcMs();
    if (g_enabled[0]) Manhunt_Tick(nowUtc, &g_wv, &g_feat);
    if (g_enabled[1]) Nemesis_Tick(nowUtc, &g_wv, &g_feat);
    if (g_enabled[2]) Contracts_Tick(nowUtc, &g_wv, &g_feat);
    if (g_enabled[3]) Empire_Tick(nowUtc, &g_wv, &g_feat);
    Feature_ClearEvents();
    g_enumeratedThisTick = false;

    // 3) Persist feature state: dirty -> store + at most one periodic save per 5 s.
    if (g_featureStateDirty) {
        State_StoreFeatures(&g_feat);
        State_MarkDirty();
        g_featureStateDirty = false;
        g_pendingSave = true;
    }
    if (g_pendingSave) {
        if (g_lastFeatureSaveMs == 0) {
            g_lastFeatureSaveMs = nowMonoMs;
        } else if (nowMonoMs >= g_lastFeatureSaveMs && nowMonoMs - g_lastFeatureSaveMs >= 5000ULL) {
            if (g_p6Loaded && State_IsDirty()) State_Save("periodic");
            g_lastFeatureSaveMs = nowMonoMs;
            g_pendingSave = false;
        }
    }

    // 4) Panel rebuild only when dirty.
    RebuildPanelIfDirty();
}

void Features_LoopTick(uint64_t nowMonoMs, bool hotkeysArmed)
{
    (void)nowMonoMs;
    if (!g_cfg.featureAny) return;

    const bool ctrlDown = (ALC_KEY(VK_CONTROL) & 0x8000) != 0;
    const bool altDown = (ALC_KEY(VK_MENU) & 0x8000) != 0;
    if (g_cfg.featurePanelKeyVk > 0) {
        const bool kd = (ALC_KEY(g_cfg.featurePanelKeyVk) & 0x8000) != 0;
        if (Feature_HotkeyStep(hotkeysArmed, kd, ctrlDown, altDown, &g_keyWasPanel)) {
            // Overlay's panel_toggle_vk (plain VK poll in Present) handles foreground toggles when
            // Present is running; only fall back to the API toggle when no Present hook exists yet.
            if (g_overlayOk && (!Overlay_IsInitialized() || !Overlay_IsPresentSeen())) {
                Overlay_TogglePanel();
            }
        }
    }
    if (g_cfg.contractsAcceptKeyVk > 0) {
        const bool kd = (ALC_KEY(g_cfg.contractsAcceptKeyVk) & 0x8000) != 0;
        if (Feature_HotkeyStep(hotkeysArmed, kd, ctrlDown, altDown, &g_keyWasAccept))
            g_keyEdges[FEAT_KEY_ACCEPT] = true;
    }
    if (g_cfg.contractsAbandonKeyVk > 0) {
        const bool kd = (ALC_KEY(g_cfg.contractsAbandonKeyVk) & 0x8000) != 0;
        if (Feature_HotkeyStep(hotkeysArmed, kd, ctrlDown, altDown, &g_keyWasAbandon))
            g_keyEdges[FEAT_KEY_ABANDON] = true;
    }
    if (g_cfg.empireCycleKeyVk > 0) {
        const bool kd = (ALC_KEY(g_cfg.empireCycleKeyVk) & 0x8000) != 0;
        if (Feature_HotkeyStep(hotkeysArmed, kd, ctrlDown, altDown, &g_keyWasCycle))
            g_keyEdges[FEAT_KEY_EMPIRE_CYCLE] = true;
    }

    // Panel visibility change logging (covers overlay key toggle + ShowPanelOnFlip).
    if (g_overlayOk) {
        const int vis = Overlay_IsPanelVisible();
        if (vis != g_lastPanelVisible) {
            g_lastPanelVisible = vis;
            EmitPanelEvent("toggle", vis, g_panelLineCount, nullptr);
        }
    }
}

void Features_ProcessDeferred(bool enumeratedThisIteration)
{
    if (!g_cfg.featureAny) return;
    if (!g_clonePending) return;
    if (enumeratedThisIteration) return;
    const int req = g_clonePendingReq;
    const uint32_t world = g_clonePendingWorld;
    const uint32_t player = g_clonePendingPlayer;
    g_clonePending = false;
    g_clonePendingReq = 0;
    g_clonePendingWorld = 0;
    g_clonePendingPlayer = 0;
    if (req < 1 || req > 2) return;
    // Drop a stale request if the world/player changed while it was pending.
    if (!g_wv.active || g_wv.world_ptr != world || g_wv.player_ptr != player) return;
    FeatureCloneSpawnResult r;
    ZeroMemory(&r, sizeof(r));
    if (!Probe_FeatureSpawnClone(world, player, &r)) r.ok = 0;
    QueueCloneResult(req, r);
}
