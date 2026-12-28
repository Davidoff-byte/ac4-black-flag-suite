// AC4LivingCaribbean - see native_pages.h. The page (work\phase6\ui\LivingCaribbean.as) asks through the Get hook of native_ui.cpp:
//   ALC_VER               a number that grows when any text changed
//   ALC_TABS              "<tab>~<title>" lines, only the tabs that are on
//   ALC_ROWS <tab>        "<id>~<name>" lines
//   ALC_INFO <tab>:<id>   the panel's html
//   ALC_ACT  <tab>:<id>   "<what A does>~<what X does>"
//   ALC_CHART             "P~x~y~dx~dy" (only when krys's place is known), then "<id>~<mark>~x~y~<rgb>" lines
//   ALC_STATE             "<tab>:<id>" of the last visit
// The worker and the probe loop write, the menu threads read: one lock, held only for copying.
#include "common.h"
#include "native_pages.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>

namespace {
SRWLOCK g_lock = SRWLOCK_INIT;
PageRow g_rows[PAGE_TABS][PAGE_ROWS_MAX];
int g_n[PAGE_TABS] = {};
bool g_on[PAGE_TABS] = { true, true, true, true, true, false, false, false };
const char* const kTitle[PAGE_TABS] = { "sea chart", "captains", "places", "contracts", "war", "ventures", "your ship", "your legend" };
const int kOrder[PAGE_TABS] = { PAGE_WORD, PAGE_CONTRACTS, PAGE_EMPIRE, PAGE_SEA, PAGE_CAPTAINS, PAGE_VENTURES, PAGE_SHIP, PAGE_LEGEND };
volatile LONG g_ver = 1, g_open = 0; bool g_built[PAGE_TABS] = {}; DWORD g_openAt = 0;   // N30: built = this tab's rows were made since the page opened
int g_lastTab = PAGE_WORD, g_lastRow = -1;   // the war first
bool g_havePl = false; float g_px = 0, g_py = 0, g_pdx = 0, g_pdy = 0;

struct Out {
    wchar_t* p; size_t cap; size_t n;
    void add(const char* fmt, ...)
    {
        char t[2200]; va_list v; va_start(v, fmt); _vsnprintf_s(t, sizeof(t), _TRUNCATE, fmt, v); va_end(v);
        if (n + 1 >= cap) return;
        const int k = MultiByteToWideChar(CP_UTF8, 0, t, -1, p + n, (int)(cap - n));
        if (k > 0) n += k - 1; else p[n] = 0;   // a line that does not fit is left out whole
    }
};
const PageRow* Find(const wchar_t* p1, int* tab)   // "<tab>:<id>", lock held
{
    int t = -1, id = -1;
    if (!p1 || swscanf_s(p1, L"%d:%d", &t, &id) != 2 || t < 0 || t >= PAGE_TABS) return nullptr;
    *tab = t;
    for (int i = 0; i < g_n[t]; ++i) if (g_rows[t][i].id == id) return &g_rows[t][i];
    return nullptr;
}
}  // namespace

void Html(char* out, size_t cap, const char* fmt, ...)
{
    const size_t n = strlen(out); if (n + 1 >= cap) return;
    va_list v; va_start(v, fmt); _vsnprintf_s(out + n, cap - n, _TRUNCATE, fmt, v); va_end(v);
}

void Pages_Set(int tab, const PageRow* r, int n)
{
    if (tab < 0 || tab >= PAGE_TABS) return;
    if (n > PAGE_ROWS_MAX) n = PAGE_ROWS_MAX; if (n < 0) n = 0;
    bool same; {
    WriteLock held(&g_lock);
    same = g_n[tab] == n; g_built[tab] = true;
    for (int i = 0; i < n && same; ++i) {
        const PageRow &a = g_rows[tab][i], &b = r[i];
        same = a.id == b.id && a.mark == b.mark && a.color == b.color && a.wx == b.wx && a.wy == b.wy && !strcmp(a.name, b.name) && !strcmp(a.info, b.info) && !strcmp(a.a, b.a) && !strcmp(a.x, b.x);
    }
    if (!same) { memcpy(g_rows[tab], r, sizeof(PageRow) * (size_t)n); g_n[tab] = n; }
    }
    if (!same) InterlockedIncrement(&g_ver);
}
void Pages_SetPlayer(bool have, float x, float y, float dx, float dy)
{
    AcquireSRWLockExclusive(&g_lock); g_havePl = have; g_px = x; g_py = y; g_pdx = dx; g_pdy = dy; ReleaseSRWLockExclusive(&g_lock);
}
void Pages_Show(int tab, bool on) { if (tab >= 0 && tab < PAGE_TABS && g_on[tab] != on) { g_on[tab] = on; InterlockedIncrement(&g_ver); } }
void Pages_Start(int tab, int row) { if (tab < 0 || tab >= PAGE_TABS) return; g_lastTab = tab; g_lastRow = row; }
bool Pages_IsOpen() { return g_open != 0; }
void Pages_Opened(bool on) { if (on) { WriteLock held(&g_lock); memset(g_built, 0, sizeof(g_built)); g_openAt = GetTickCount(); } InterlockedExchange(&g_open, on ? 1 : 0); }

bool Pages_Answer(const wchar_t* name, const wchar_t* p1, wchar_t* out, size_t cap)
{
    out[0] = 0; Out o = { out, cap, 0 }; bool known = true;
    SharedLock held(&g_lock);
    int t = p1 ? _wtoi(p1) : 0;
    if (!wcscmp(name, L"ALC_VER")) o.add("%ld", g_ver);
    else if (!wcscmp(name, L"ALC_TABS")) { for (int i : kOrder) if (g_on[i]) o.add("%s%d~%s", o.n ? "\n" : "", i, kTitle[i]); }
    else if (!wcscmp(name, L"ALC_ROWS")) { if (t >= 0 && t < PAGE_TABS) for (int i = 0; i < g_n[t]; ++i) o.add("%s%d~%s", o.n ? "\n" : "", g_rows[t][i].id, g_rows[t][i].name); }
    else if (!wcscmp(name, L"ALC_EMPTY")) o.add("%d", t >= 0 && t < PAGE_TABS && !g_n[t] && (g_built[t] || GetTickCount() - g_openAt > 1500));   // N30: 1 = there really is nothing, 0 = not known yet
    else if (!wcscmp(name, L"ALC_INFO")) { if (const PageRow* r = Find(p1, &t)) o.add("%s", r->info); }
    else if (!wcscmp(name, L"ALC_ACT")) { if (const PageRow* r = Find(p1, &t)) o.add("%s~%s%s", r->a, r->a[0] && r->x[0] ? "\xC2\xA0\xC2\xA0\xC2\xA0\xC2\xA0" : "", r->x); }   // a gap between two prompts side by side
    else if (!wcscmp(name, L"ALC_CHART")) {
        if (g_havePl) o.add("P~%.0f~%.0f~%.2f~%.2f", g_px, g_py, g_pdx, g_pdy);
        for (int pass = 0; pass < 2; ++pass) for (int i = 0; i < g_n[PAGE_SEA]; ++i) { const PageRow& r = g_rows[PAGE_SEA][i]; if (r.mark && (r.mark == PM_FORT || r.mark == PM_PORT) == (pass == 1)) o.add("%s%d~%d~%.0f~%.0f~%u", o.n ? "\n" : "", r.id, r.mark, r.wx, r.wy, r.color); }
    }
    else if (!wcscmp(name, L"ALC_STATE")) o.add("%d:%d", g_on[g_lastTab] ? g_lastTab : PAGE_WORD, g_lastRow);
    else known = false;
    return known;
}

bool Pages_Send(const char* id, int* tab, int* row, char* button)
{
    char b = 0; int t = 0, r = 0;
    if (sscanf_s(id, "alc_at_%d_%d", &t, &r) == 2) { if (t >= 0 && t < PAGE_TABS) { g_lastTab = t; g_lastRow = r; } *button = 0; return true; }
    if (sscanf_s(id, "alc_do_%d_%d_%c", &t, &r, &b, 1) != 3 || t < 0 || t >= PAGE_TABS || (b != 'a' && b != 'x')) return false;
    *tab = t; *row = r; *button = b; return true;
}
