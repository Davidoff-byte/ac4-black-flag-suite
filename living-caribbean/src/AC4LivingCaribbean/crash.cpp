// AC4LivingCaribbean N26 - crash report, own-fault containment, code patching.
//
// Community Patches' CrashHandler (SetUnhandledExceptionFilter, source read 2026-12-22) shows a box and writes its own
// CrashReport.log. We install after it, write our files first and then call it, so both stay. The files are written by a
// thread made at the start: the faulting thread may have no stack left.
#include "common.h"
#include "crash.h"
#include "build_info.h"
#include "../overlay/overlay_api.h"

#include <dbghelp.h>
#include <ctype.h>
#include <intrin.h>
#include <process.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <tlhelp32.h>
#include <shlobj.h>
#include <initializer_list>

void Guards_Describe(char* out, size_t cap);
void Board_Describe(char* out, size_t cap);   // native_tick.cpp: the last boarding in one line
HookSeen g_hookSeen[HK_N] = {};

namespace {

typedef BOOL(WINAPI* DumpFn)(HANDLE, DWORD, HANDLE, MINIDUMP_TYPE, PMINIDUMP_EXCEPTION_INFORMATION, PMINIDUMP_USER_STREAM_INFORMATION, PMINIDUMP_CALLBACK_INFORMATION);

uintptr_t g_lo = 0, g_hi = 0;                    // our own module
LPTOP_LEVEL_EXCEPTION_FILTER g_prev = nullptr;
HANDLE g_go = nullptr, g_done = nullptr;
EXCEPTION_POINTERS* volatile g_ep = nullptr;
volatile DWORD g_tid = 0;
volatile LONG g_once = 0;
DumpFn g_dump = nullptr;
wchar_t g_dir[MAX_PATH * 2] = {};
char g_user[64] = {};

const int kLines = 50;
char g_last[kLines][400] = {};
volatile LONG g_lastN = 0;

char g_txt[256 * 1024]; size_t g_n = 0;
void P(const char* fmt, ...)
{
    va_list a; va_start(a, fmt);
    const int w = _vsnprintf_s(g_txt + g_n, sizeof(g_txt) - g_n, _TRUNCATE, fmt, a);
    va_end(a);
    g_n = w < 0 ? strlen(g_txt) : g_n + (size_t)w;
}

struct Mod { uintptr_t lo, hi; char name[64]; char path[260]; };   // path only for files outside Windows and the game's folder
Mod g_mod[400]; int g_modN = 0;

void ListModules()
{
    g_modN = 0;
    HANDLE s = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE, GetCurrentProcessId());
    if (s == INVALID_HANDLE_VALUE) return;
    MODULEENTRY32W m = {}; m.dwSize = sizeof(m);
    for (BOOL ok = Module32FirstW(s, &m); ok && g_modN < 400; ok = Module32NextW(s, &m)) {
        Mod& o = g_mod[g_modN++]; o.lo = (uintptr_t)m.modBaseAddr; o.hi = o.lo + m.modBaseSize;
        size_t k = 0; for (; m.szModule[k] && k < sizeof(o.name) - 1; ++k) o.name[k] = m.szModule[k] < 0x7F ? (char)m.szModule[k] : '?';
        o.name[k] = 0; o.path[0] = 0;
        static wchar_t win[MAX_PATH], own[MAX_PATH]; static size_t wn = 0, on = 0;
        if (!wn) { wn = GetWindowsDirectoryW(win, MAX_PATH); on = GetModuleFileNameW(nullptr, own, MAX_PATH); while (on && own[on - 1] != L'\\') --on; }
        if ((wn && !_wcsnicmp(m.szExePath, win, wn)) || (on && !_wcsnicmp(m.szExePath, own, on))) continue;
        for (k = 0; m.szExePath[k] && k < sizeof(o.path) - 1; ++k) o.path[k] = m.szExePath[k] < 0x7F ? (char)m.szExePath[k] : '?';
        o.path[k] = 0;
    }
    CloseHandle(s);
}
const Mod* ModOf(uintptr_t a) { for (int i = 0; i < g_modN; ++i) if (a >= g_mod[i].lo && a < g_mod[i].hi) return &g_mod[i]; return nullptr; }

void Where(uintptr_t a)
{
    const Mod* m = ModOf(a);
    if (m) P("%08X  %s+0x%X", (unsigned)a, m->name, (unsigned)(a - m->lo)); else P("%08X  (no module)", (unsigned)a);
}

bool IsCode(uintptr_t a)   // the address follows a call instruction and lies in executable memory
{
    MEMORY_BASIC_INFORMATION b;
    if (!VirtualQuery((void*)(a - 7), &b, sizeof(b)) || b.State != MEM_COMMIT || !(b.Protect & (PAGE_EXECUTE | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY))) return false;
    uint8_t c[7]; if (!ReadMemGuarded(a - 7, c, 7)) return false;
    return c[2] == 0xE8 || c[5] == 0xFF || c[4] == 0xFF || c[1] == 0xFF || c[0] == 0xFF;
}

void Machine()   // from the registry and the game's settings file: the graphics card itself is not asked
{
    HKEY c; if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}", 0, KEY_READ, &c) == ERROR_SUCCESS) {
        for (int i = 0; i < 8; ++i) {
            char n[128] = "", v[64] = "", d[64] = ""; DWORD z = sizeof(n) - 1;
            char ka[8]; sprintf_s(ka, "%04d", i); if (RegGetValueA(c, ka, "DriverDesc", RRF_RT_REG_SZ, nullptr, n, &z) != ERROR_SUCCESS) continue;
            z = sizeof(v) - 1; RegGetValueA(c, ka, "DriverVersion", RRF_RT_REG_SZ, nullptr, v, &z); z = sizeof(d) - 1; RegGetValueA(c, ka, "DriverDate", RRF_RT_REG_SZ, nullptr, d, &z);
            P("graphics     %s, driver %s of %s\r\n", n, v, d);
        }
        RegCloseKey(c);
    }
    wchar_t f[MAX_PATH * 2]; if (SHGetFolderPathW(nullptr, CSIDL_PERSONAL, nullptr, 0, f) != S_OK) return;
    wcscat_s(f, L"\\Assassin's Creed IV Black Flag\\GFXSettings.AC4BFSP.xml"); HANDLE h = CreateFileW(f, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr); if (h == INVALID_HANDLE_VALUE) return;
    static wchar_t x[32 * 1024]; DWORD got = 0; ReadFile(h, x, sizeof(x) - 2, &got, nullptr); CloseHandle(h); x[got / 2] = 0;
    P("settings    ");
    for (const wchar_t* k : { L"APEX_PARTICLES", L"VSYNC", L"RESOLUTION", L"DISPLAY_MODE", L"WINDOWED" }) {   // Name="..." ... Value="..."
        wchar_t q[48]; swprintf_s(q, L"Name=\"%s\"", k); const wchar_t* a = wcsstr(x, q); const wchar_t* e = a ? wcschr(a, L'>') : nullptr; const wchar_t* v = a ? wcsstr(a, L" Value=\"") : nullptr; if (!v || (e && v > e)) continue;
        char o[40] = ""; v += 8; for (int i = 0; i < 39 && v[i] && v[i] != L'"'; ++i) { o[i] = v[i] < 0x7F ? (char)v[i] : '?'; o[i + 1] = 0; } P(" %ls=%s", k, o);
    }
    P("\r\n");
}

void Ours()
{
    char d[1200]; __try { Overlay_Describe(d, sizeof(d)); P("drawing      %s\r\n", d); } __except (EXCEPTION_EXECUTE_HANDLER) { P("drawing      (not readable)\r\n"); }
    static const char* const k[HK_N] = { "player update", "camera", "pause menu", "texts", "boarding menu", "boarding result", "pad" }; const DWORD now = GetTickCount();
    P("our hooks    "); for (int i = 0; i < HK_N; ++i) if (g_hookSeen[i].n) P("%s %ld times, last %lu ms ago on thread %lu; ", k[i], g_hookSeen[i].n, now - g_hookSeen[i].at, g_hookSeen[i].tid); P("\r\n");
}

void Head(const char* what, const SYSTEMTIME& t)
{
    g_n = 0; g_txt[0] = 0;
    ListModules();
    P("Living Caribbean %s report\r\nThis file stays on this PC. Nothing is sent anywhere.\r\n\r\n", what);
    P("time (UTC)   %04d-%02d-%02d %02d:%02d:%02d\r\nmod          %s\r\nbuild        " ACLC_BUILD_NAME ", source " ACLC_BUILD_SOURCE "\r\ngame         %s\r\n", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond, g_asiSha, g_exeSha);
    typedef LONG(WINAPI * VerFn)(OSVERSIONINFOW*);
    OSVERSIONINFOW v = {}; v.dwOSVersionInfoSize = sizeof(v);
    if (VerFn f = (VerFn)GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "RtlGetVersion")) f(&v);
    SYSTEM_INFO si; GetSystemInfo(&si);
    MEMORYSTATUSEX ms = {}; ms.dwLength = sizeof(ms); GlobalMemoryStatusEx(&ms);
    P("windows      %lu.%lu.%lu\r\nprocessors   %lu\r\nmemory       %llu MB free of %llu MB; game address space %llu MB free of %llu MB\r\n",
      v.dwMajorVersion, v.dwMinorVersion, v.dwBuildNumber, si.dwNumberOfProcessors, ms.ullAvailPhys >> 20, ms.ullTotalPhys >> 20, ms.ullAvailVirtual >> 20, ms.ullTotalVirtual >> 20);
    { size_t big = 0; MEMORY_BASIC_INFORMATION b; for (uintptr_t a = 0x10000; a < 0xFFFE0000u && VirtualQuery((void*)a, &b, sizeof(b)); ) { if (b.State == MEM_FREE && b.RegionSize > big) big = b.RegionSize; const uintptr_t nx = (uintptr_t)b.BaseAddress + b.RegionSize; if (nx <= a) break; a = nx; }
      P("largest gap  %u MB\r\n", (unsigned)(big >> 20)); }
    Machine(); Ours();
}

void Journal()
{
    P("\r\nlast %d lines of our journal\r\n", kLines);
    const LONG n = g_lastN;
    for (LONG i = n > kLines ? n - kLines : 0; i < n; ++i) P("  %s\r\n", g_last[i % kLines]);
    P("\r\nloaded modules\r\n");
    for (int i = 0; i < g_modN; ++i) P("  %08X %7u KB  %s%s%s\r\n", (unsigned)g_mod[i].lo, (unsigned)((g_mod[i].hi - g_mod[i].lo) >> 10), g_mod[i].name, g_mod[i].path[0] ? "  " : "", g_mod[i].path);
    Blank_User(g_txt, g_n);
}

void Returns(uintptr_t esp, uintptr_t bytes, int most)
{
    int shown = 0;
    for (uintptr_t a = esp & ~(uintptr_t)3; a < esp + bytes && shown < most; a += 4) {
        uint32_t w; if (!ReadMemGuarded(a, &w, 4)) break;
        if (w < 0x10000 || !IsCode(w)) continue;
        P("  +%04X  ", (unsigned)(a - esp)); Where(w); P("\r\n"); ++shown;
    }
}

// N29r: the rest of the stack up to its end, only what decides whose call it is: ours and everything that sits between the game and the graphics driver
void Deep(uintptr_t esp, uintptr_t from)
{
    MEMORY_BASIC_INFORMATION b; if (!VirtualQuery((void*)esp, &b, sizeof(b))) return; const uintptr_t end = (uintptr_t)b.BaseAddress + b.RegionSize; int shown = 0;
    P("  further up, to the end of the stack at +%X (ours, overlays, dxgi, d3d11, other mods)\r\n", (unsigned)(end - esp));
    for (uintptr_t a = (esp + from) & ~(uintptr_t)3; a + 4 <= end && shown < 80; a += 4) {
        uint32_t w; if (!ReadMemGuarded(a, &w, 4)) break; if (w < 0x10000) continue; const Mod* m = ModOf(w); if (!m) continue;
        bool hit = w >= g_lo && w < g_hi; for (const char* k : { "overlay", "dxgi", "d3d11", "discord", "gameoverlay", "performance", "communitypatches", "dinput8", "nvwgf", "rtss", "obs", "ac4", "zz_" }) hit = hit || !_strnicmp(m->name, k, strlen(k));
        if (!hit || !_strnicmp(m->name, "AC4BFSP", 7) || !IsCode(w)) continue;
        P("  +%04X  ", (unsigned)(a - esp)); Where(w); P("\r\n"); ++shown;
    }
}

void Report(EXCEPTION_POINTERS* ep, const SYSTEMTIME& t)
{
    Head("crash", t);
    const EXCEPTION_RECORD& r = *ep->ExceptionRecord; const CONTEXT& c = *ep->ContextRecord;
    P("\r\nfault        %08lX at ", r.ExceptionCode); Where((uintptr_t)r.ExceptionAddress);
    if (r.ExceptionCode == EXCEPTION_ACCESS_VIOLATION && r.NumberParameters >= 2)
        P("\r\naccess       %s %08X", r.ExceptionInformation[0] == 1 ? "write to" : (r.ExceptionInformation[0] == 8 ? "run at" : "read from"), (unsigned)r.ExceptionInformation[1]);
    P("\r\nthread       %lu\r\n", g_tid);
    P("eax %08lX  ebx %08lX  ecx %08lX  edx %08lX\r\nesi %08lX  edi %08lX  ebp %08lX  esp %08lX  eip %08lX  flags %08lX\r\n", c.Eax, c.Ebx, c.Ecx, c.Edx, c.Esi, c.Edi, c.Ebp, c.Esp, c.Eip, c.EFlags);
    { char bd[300]; Board_Describe(bd, sizeof(bd)); P("boarding     %s\r\n", bd); }
    { char g[600]; Guards_Describe(g, sizeof(g)); P("guards       %s\r\nown faults   %ld\r\n", g, Own_FaultCount()); }
    P("\r\ncalls by frame pointer\r\n");
    uintptr_t bp = c.Ebp;
    for (int i = 0; i < 40; ++i) { uint32_t f[2]; if ((bp & 3) || bp < 0x10000 || !ReadMemGuarded(bp, f, 8)) break; P("  "); Where(f[1]); P("\r\n"); if (f[0] <= bp) break; bp = f[0]; }
    P("\r\nreturn addresses on the stack (some may be old)\r\n");
    Returns(c.Esp, 6000, 60); Deep(c.Esp, 6000);
    Journal();
}

// ---- freeze watchdog
LONG (*g_frames)() = nullptr; DWORD g_freezeMs = 5000; bool g_anyWindow = false;
HANDLE g_page = nullptr;                          // one report at a time: a crash waits for a freeze report to end, 1.5 s at most
struct Fz { DWORD ms; bool over; }; Fz g_fz[8]; volatile LONG g_fzN = 0; LONG g_fzTold = 0;

void FreezeReport(const SYSTEMTIME& t, DWORD still)
{
    Head("freeze", t);
    P("\r\nNo new picture for %lu ms. The game may still have gone on after this.\r\n", still);
    static DWORD id[512]; int n = 0; const DWORD pid = GetCurrentProcessId(), me = GetCurrentThreadId();
    HANDLE s = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0); if (s == INVALID_HANDLE_VALUE) return;
    THREADENTRY32 e = {}; e.dwSize = sizeof(e);
    for (BOOL k = Thread32First(s, &e); k && n < 512; k = Thread32Next(s, &e)) if (e.th32OwnerProcessID == pid && e.th32ThreadID != me) id[n++] = e.th32ThreadID;
    CloseHandle(s);
    DWORD gui = 0; { DWORD p = 0; HWND w = GetForegroundWindow(); const DWORD th = w ? GetWindowThreadProcessId(w, &p) : 0; if (p == pid) gui = th; }
    P("threads      %d, window thread %lu\r\n", n, gui);
    for (int i = 0; i < n && g_n < 200 * 1024; ++i) {
        HANDLE h = OpenThread(THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_QUERY_INFORMATION, FALSE, id[i]); if (!h) continue;
        CONTEXT c = {}; c.ContextFlags = CONTEXT_CONTROL | CONTEXT_INTEGER; BOOL got = FALSE;
        if (SuspendThread(h) != (DWORD)-1) { got = GetThreadContext(h, &c); ResumeThread(h); }   // only for the time of one read
        FILETIME a, b, k, u; ULONGLONG cpu = 0; if (GetThreadTimes(h, &a, &b, &k, &u)) cpu = ((((ULONGLONG)k.dwHighDateTime + u.dwHighDateTime) << 32) + k.dwLowDateTime + (ULONGLONG)u.dwLowDateTime) / 10000;
        CloseHandle(h); if (!got) continue;
        P("\r\nthread %lu%s, %llu ms of work, at ", id[i], id[i] == gui ? " (window)" : "", cpu); Where(c.Eip);
        P("\r\n  eax %08lX  ebx %08lX  ecx %08lX  edx %08lX  esi %08lX  edi %08lX  ebp %08lX  esp %08lX\r\n", c.Eax, c.Ebx, c.Ecx, c.Edx, c.Esi, c.Edi, c.Ebp, c.Esp);
        Returns(c.Esp, cpu > 1000 ? 6000 : 1200, cpu > 1000 ? 40 : 6); if (id[i] == gui || id[i] == g_hookSeen[HK_TICK].tid || id[i] == g_hookSeen[HK_CAMERA].tid || cpu > 5000) Deep(c.Esp, 0);
    }
    Journal();
}

// N29r: with our drawing left out there is no picture to count. Then the game's own window is asked: it answers from the thread that draws.
HWND g_win = nullptr; LONG g_pings = 0;
BOOL CALLBACK EachWindow(HWND w, LPARAM) { DWORD p = 0; GetWindowThreadProcessId(w, &p); RECT r; if (p == GetCurrentProcessId() && IsWindowVisible(w) && GetClientRect(w, &r) && r.right >= 320 && r.bottom >= 200) { g_win = w; return FALSE; } return TRUE; }
LONG Pulse(bool* byWindow)
{
    const LONG f = g_frames(); *byWindow = f == 0; if (f) return f;
    if (!g_win || !IsWindow(g_win)) { g_win = nullptr; EnumWindows(EachWindow, 0); if (!g_win) return 0; }
    DWORD_PTR r; if (SendMessageTimeoutW(g_win, WM_NULL, 0, 0, SMTO_ABORTIFHUNG, 1000, &r)) ++g_pings; return g_pings;
}

unsigned __stdcall Watch(void*)
{
    bool byWindow = false; LONG last = Pulse(&byWindow); DWORD at = GetTickCount(); int made = 0; bool told = false;
    while (g_frames) {
        Sleep(250);
        const LONG f = Pulse(&byWindow); const DWORD now = GetTickCount();
        DWORD p = 0; if (HWND w = GetForegroundWindow()) GetWindowThreadProcessId(w, &p);
        if (f != last || !f || (!told && !g_anyWindow && p != GetCurrentProcessId())) {   // moving, not started, or another window is in front
            if (told) { const LONG i = g_fzN; if (i < 8) { g_fz[i].ms = now - at; g_fz[i].over = true; InterlockedIncrement(&g_fzN); } told = false; }
            last = f; at = now; continue;
        }
        if (told || made >= 3 || now - at < (byWindow && g_freezeMs < 15000 && !g_anyWindow ? 15000 : g_freezeMs) || g_once) continue;   // a loading screen may leave the window without an answer for some seconds
        if (WaitForSingleObject(g_page, 0) != WAIT_OBJECT_0) continue;
        told = true; ++made;
        SYSTEMTIME t; GetSystemTime(&t);
        __try { FreezeReport(t, now - at); } __except (EXCEPTION_EXECUTE_HANDLER) { P("\r\n(the report itself failed here)\r\n"); }
        wchar_t q[MAX_PATH * 2 + 64]; CreateDirectoryW(g_dir, nullptr);
        _snwprintf_s(q, _countof(q), _TRUNCATE, L"%s\\freeze-%04d%02d%02d-%02d%02d%02d.txt", g_dir, t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
        HANDLE o = CreateFileW(q, GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (o != INVALID_HANDLE_VALUE) { DWORD w; WriteFile(o, g_txt, (DWORD)g_n, &w, nullptr); CloseHandle(o); }
        SetEvent(g_page);
        const LONG i = g_fzN; if (i < 8) { g_fz[i].ms = now - at; g_fz[i].over = false; InterlockedIncrement(&g_fzN); }
    }
    return 0;
}

unsigned __stdcall Writer(void*)
{
    WaitForSingleObject(g_go, INFINITE);
    WaitForSingleObject(g_page, 1500);
    SYSTEMTIME t; GetSystemTime(&t);
    wchar_t p[MAX_PATH * 2 + 64];
    __try { Report(g_ep, t); } __except (EXCEPTION_EXECUTE_HANDLER) { P("\r\n(the report itself failed here)\r\n"); }
    CreateDirectoryW(g_dir, nullptr);
    _snwprintf_s(p, _countof(p), _TRUNCATE, L"%s\\crash-%04d%02d%02d-%02d%02d%02d.txt", g_dir, t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
    HANDLE f = CreateFileW(p, GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f != INVALID_HANDLE_VALUE) { DWORD w; WriteFile(f, g_txt, (DWORD)g_n, &w, nullptr); CloseHandle(f); }
    if (g_dump) {
        wcscpy_s(p + wcslen(p) - 4, 5, L".dmp");
        f = CreateFileW(p, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (f != INVALID_HANDLE_VALUE) {
            MINIDUMP_EXCEPTION_INFORMATION x = { g_tid, g_ep, FALSE };
            __try { g_dump(GetCurrentProcess(), GetCurrentProcessId(), f, (MINIDUMP_TYPE)(MiniDumpWithThreadInfo | MiniDumpWithUnloadedModules), &x, nullptr, nullptr); } __except (EXCEPTION_EXECUTE_HANDLER) {}
            CloseHandle(f);
        }
    }
    SetEvent(g_done);
    return 0;
}

LONG WINAPI Filter(EXCEPTION_POINTERS* ep)
{
    static __declspec(thread) bool s_in = false;   // another filter may call us back
    if (s_in) return EXCEPTION_CONTINUE_SEARCH;
    s_in = true;
    const DWORD code = ep->ExceptionRecord->ExceptionCode;
    if (code != EXCEPTION_BREAKPOINT && code != EXCEPTION_SINGLE_STEP && InterlockedCompareExchange(&g_once, 1, 0) == 0) {
        g_tid = GetCurrentThreadId(); g_ep = ep;
        SetEvent(g_go);
        WaitForSingleObject(g_done, 8000);   // N29q: was 20 s, which looks like a freeze
    }
    const LONG r = g_prev ? g_prev(ep) : EXCEPTION_CONTINUE_SEARCH;
    s_in = false;
    return r;
}

// Own faults
struct OwnF { const char* where; uint32_t off; DWORD code; volatile LONG n; bool told; };
OwnF g_own[16]; volatile LONG g_ownN = 0, g_ownAll = 0;

void __cdecl BadParam(const wchar_t*, const wchar_t*, const wchar_t*, unsigned, uintptr_t)
{   // a C library call got a text that does not fit: it returns an error now, it does not end the game
    static const char* k = "text too long";
    InterlockedIncrement(&g_ownAll);
    for (LONG i = 0; i < g_ownN && i < 16; ++i) if (g_own[i].where == k) { InterlockedIncrement(&g_own[i].n); return; }
    const LONG i = InterlockedIncrement(&g_ownN) - 1; if (i >= 16) return;
    g_own[i].where = k; g_own[i].off = (uint32_t)((uintptr_t)_ReturnAddress() - g_lo); g_own[i].n = 1;
}

}  // namespace

void Blank_User(char* t, size_t n)
{
    const size_t u = strlen(g_user); if (!u) return;
    for (size_t i = 1; i + u <= n; ++i)   // only as a folder name: "max" must not vanish from "max_hp"
        if ((t[i - 1] == '\\' || t[i - 1] == '/') && !_strnicmp(t + i, g_user, u) && (i + u == n || !isalnum((unsigned char)t[i + u]))) memset(t + i, '*', u);
}
void Freeze_Watch(LONG (*frames)(), DWORD ms, bool anyWindow)
{
    if (!g_page || g_frames) return;
    g_frames = frames; g_freezeMs = ms; g_anyWindow = anyWindow;
    const uintptr_t h = _beginthreadex(nullptr, 0, Watch, nullptr, 0, nullptr); if (h) CloseHandle((HANDLE)h);
}
bool Freeze_Next(char* fields, size_t cap)
{
    if (g_fzTold >= g_fzN || g_fzTold >= 8) return false;
    const Fz& z = g_fz[g_fzTold++];
    _snprintf_s(fields, cap, _TRUNCATE, "\"over\":%d,\"ms\":%lu", z.over ? 1 : 0, z.ms);
    return true;
}

int Own_Fault(EXCEPTION_POINTERS* ep, const char* where)
{
    const uintptr_t a = (uintptr_t)ep->ExceptionRecord->ExceptionAddress;
    if (a < g_lo || a >= g_hi) return EXCEPTION_CONTINUE_SEARCH;   // the game's own fault stays the game's
    InterlockedIncrement(&g_ownAll);
    const uint32_t off = (uint32_t)(a - g_lo);
    for (LONG i = 0; i < g_ownN && i < 16; ++i) if (g_own[i].off == off) { InterlockedIncrement(&g_own[i].n); return EXCEPTION_EXECUTE_HANDLER; }
    const LONG i = InterlockedIncrement(&g_ownN) - 1;
    if (i < 16) { g_own[i].off = off; g_own[i].code = ep->ExceptionRecord->ExceptionCode; g_own[i].n = 1; g_own[i].where = where; }
    return EXCEPTION_EXECUTE_HANDLER;
}
LONG Own_FaultCount() { return g_ownAll; }
bool Own_NextFault(char* fields, size_t cap)
{
    for (LONG i = 0; i < g_ownN && i < 16; ++i) {
        OwnF& o = g_own[i]; if (o.told || !o.where) continue;
        o.told = true;
        _snprintf_s(fields, cap, _TRUNCATE, "\"where\":\"%s\",\"offset\":\"%X\",\"code\":\"%08lX\",\"count\":%ld", o.where, o.off, o.code, o.n);
        return true;
    }
    return false;
}

void Crash_NoteLine(const char* event, const char* text, size_t n)
{
    if (!strncmp(event, "ui_gets", 7) || !strcmp(event, "health_crosscheck")) return;   // bookkeeping would push the useful lines out
    char* o = g_last[(InterlockedIncrement(&g_lastN) - 1) % kLines];
    const size_t k = n < sizeof(g_last[0]) - 1 ? n : sizeof(g_last[0]) - 1;
    memcpy(o, text, k); o[k] = 0;
    for (size_t i = 0; i < k; ++i) if ((unsigned char)o[i] < 0x20) o[i] = ' ';
}

void Crash_Install(HMODULE self)
{
    g_lo = (uintptr_t)self;
    const IMAGE_NT_HEADERS* nt = (const IMAGE_NT_HEADERS*)(g_lo + ((const IMAGE_DOS_HEADER*)g_lo)->e_lfanew);
    g_hi = g_lo + nt->OptionalHeader.SizeOfImage;
    _set_invalid_parameter_handler(BadParam);
    wcsncpy_s(g_dir, g_logDirW, _TRUNCATE);
    if (wchar_t* s = wcsrchr(g_dir, L'\\')) wcscpy_s(s + 1, _countof(g_dir) - (s + 1 - g_dir), L"crash");
    GetEnvironmentVariableA("USERNAME", g_user, sizeof(g_user));
    if (HMODULE d = LoadLibraryExW(L"dbghelp.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32)) g_dump = (DumpFn)GetProcAddress(d, "MiniDumpWriteDump");
    g_page = CreateEventW(nullptr, FALSE, TRUE, nullptr);
    g_go = CreateEventW(nullptr, FALSE, FALSE, nullptr); g_done = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    const uintptr_t h = _beginthreadex(nullptr, 0, Writer, nullptr, 0, nullptr); if (!h) return;
    CloseHandle((HANDLE)h);
    g_prev = SetUnhandledExceptionFilter(Filter);
}

void Crash_Reassert()
{
    if (!g_go) return;
    const LPTOP_LEVEL_EXCEPTION_FILTER was = SetUnhandledExceptionFilter(Filter);
    if (was != Filter && was) g_prev = was;
}

// Writes n bytes at va (already writable) while every other thread stands still and none of them is inside the len bytes there.
// Offline test (crash_test.cpp): without the pause a thread that had just run the first byte met half of the new jump.
// N29r2: a thread that starts while the others are being paused was not in the list and ran on. NtGetNextThread walks the living threads without taking any lock or
// memory of the process (a paused thread may hold those), so the walk is repeated until a whole pass finds nobody new.
typedef LONG(NTAPI* NextThreadFn)(HANDLE, HANDLE, ACCESS_MASK, ULONG, ULONG, HANDLE*);
volatile LONG g_patchLate = 0;   // threads that only a later pass found
bool Patch_Bytes(uintptr_t va, const uint8_t* b, int n, int len)
{
    enum { MAXT = 1024 }; static HANDLE h[MAXT]; static DWORD id[MAXT]; static bool down[MAXT]; static SRWLOCK one = SRWLOCK_INIT;
    static const NextThreadFn next = (NextThreadFn)GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "NtGetNextThread");
    if (!next) return false;
    const DWORD me = GetCurrentThreadId(); const HANDLE self = GetCurrentProcess(); bool done = false;
    AcquireSRWLockExclusive(&one);
    for (int tries = 0; tries < 200 && !done; ++tries) {
        int c = 0; bool inside = false, full = false, still = false;
        for (int pass = 0; pass < 50 && !inside && !full && !still; ++pass) {
            int fresh = 0; HANDLE at = nullptr; bool own = false;   // own: `at` is not in the list and has to be closed here
            for (;;) {
                HANDLE t = nullptr; const LONG st = next(self, at, THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_QUERY_INFORMATION, 0, 0, &t);
                if (own) CloseHandle(at);
                own = false; if (st < 0 || !t) break;
                const DWORD tid = GetThreadId(t); bool known = tid == me || !tid; for (int i = 0; i < c && !known; ++i) known = id[i] == tid;
                at = t; if (known) { own = true; continue; }
                if (c >= MAXT) { full = own = true; continue; }
                h[c] = t; id[c] = tid; down[c] = SuspendThread(t) != (DWORD)-1; ++fresh;
                if (down[c]) { CONTEXT x; x.ContextFlags = CONTEXT_CONTROL; if (GetThreadContext(t, &x) && x.Eip > va && x.Eip < va + (uintptr_t)len) inside = true; }
                ++c;
            }
            if (pass && fresh) g_patchLate += fresh;
            still = !fresh;
        }
        if (still && !inside && !full) { for (int i = 0; i < n; ++i) ((volatile uint8_t*)va)[i] = b[i]; done = true; }
        for (int i = 0; i < c; ++i) { if (down[i]) ResumeThread(h[i]); }
        for (int i = 0; i < c; ++i) CloseHandle(h[i]);
        if (!done) Sleep(1);
    }
    ReleaseSRWLockExclusive(&one);
    return done;
}

int Patch_Jump(uintptr_t va, const uint8_t* expect, int len, const void* target, void** resume, char* how, size_t cap)
{
    uint8_t cur[16];
    if (len < 5 || len > 16 || !ReadMemGuarded(va, cur, (size_t)len)) { strncpy_s(how, cap, "unreadable", _TRUNCATE); return -1; }
    size_t p = 0; how[0] = 0;
    for (int i = 0; i < len && p + 4 < cap; ++i) p += (size_t)sprintf_s(how + p, cap - p, "%s%02X", i ? " " : "", cur[i]);
    if (memcmp(cur, expect, (size_t)len)) return -4;
    uint8_t* tr = (uint8_t*)VirtualAlloc(nullptr, 32, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!tr) return -2;
    memcpy(tr, cur, (size_t)len);
    tr[len] = 0xE9; *(int32_t*)(tr + len + 1) = (int32_t)(va + (uintptr_t)len - ((uintptr_t)tr + (uintptr_t)len + 5));
    FlushInstructionCache(GetCurrentProcess(), tr, 32);
    if (resume) *resume = tr;
    DWORD old;
    if (!VirtualProtect((void*)va, (SIZE_T)len, PAGE_EXECUTE_READWRITE, &old)) return -3;
    uint8_t j[5] = { 0xE9 }; *(int32_t*)(j + 1) = (int32_t)((uintptr_t)target - (va + 5));
    const bool ok = Patch_Bytes(va, j, 5, len);
    VirtualProtect((void*)va, (SIZE_T)len, old, &old);
    FlushInstructionCache(GetCurrentProcess(), (void*)va, (SIZE_T)len);
    return ok ? 1 : -6;
}
