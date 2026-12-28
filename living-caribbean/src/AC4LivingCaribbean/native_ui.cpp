// AC4LivingCaribbean - native UI bridge ([Native] UiGet, default 0): live text for our pages, and the game's own messages.
//
// Get: a page asks Scimitar.getString("ALC_...", [params]) = fscommand2("Get", name, params..., "acVar"); the page host answers in
//   sub_807140 thiscall(this, int* out, int, u16 count, wchar_t** args, IResult* r), ret 14h, prologue 55 8B EC 83 EC 18 (6 clean
//   bytes, read from the exe 2026-12-22). Answer = r->vtable[1](r, text), *out = 0, return out (its own "TEXT_" case does the same).
//   The pause host's override 0x012ABA40 passes every name it does not know on to this one. Everything not "ALC_" goes through.
// Messages, called on the game tick only (signatures and call sites: work\phase7\facts\A3-hud.md):
//   0x00FBF550 cdecl(body, title, type 3, float s, link 0, &0x04DD5F8C, 0, -1)          message box, as at 0x00FF3850
//   0x00FAC1C0 cdecl(38, &text, &text, op 0, 0, 0, float s, &cell, 0); op 4 clears it   objective line, as at 0x0151DAE0
//   0x00F97E40 cdecl(count, &text, withCount, icon)                                     item line, as at 0x00FF1800
#include "common.h"
#include "crash.h"
#include "../overlay/overlay_api.h"
#include "features.h"
#include "native_pages.h"
#include "native_ask.h"
#include "native_world_menu.h"

#include <stdio.h>
#include <string.h>
#include <wchar.h>

bool Fleet_BoardText(char* out, size_t cap);   // native_fleet.cpp
namespace {
const uintptr_t kGet = 0x00807140u;
const uint8_t kGetPro[6] = { 0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x18 };
typedef int* (__fastcall* GetFn)(void* self, void* edx, int* out, int a3, int count, wchar_t** args, void* r);
GetFn g_getOrig = nullptr;
int g_test = 0;
volatile LONG g_gets = 0, g_getTid = 0, g_getFail = 0;
wchar_t g_long[16400];

void Emit(const char* e, const char* o, const char* f) { Journal_EmitCard("N22", "ui", e, o, f, nullptr); }

bool Reply(void* r, const wchar_t* text)
{
    __try { ((void(__thiscall*)(void*, const wchar_t*))(*(void***)r)[1])(r, text); return true; } __except (Own_Fault(GetExceptionInformation(), "page answer")) { return false; }
}

// TestCommands only: ALC_PING -> fixed text, ALC_LEN n -> n letters ending in 'Z', ALC_TIME -> milliseconds
bool BoardAnswer(const wchar_t* name, wchar_t* out, size_t cap)   // the choice page asks when it opens
{
    if (wcscmp(name, L"ALC_BOARD")) return false;
    char t[1000]; out[0] = 0;
    if (Fleet_BoardText(t, sizeof(t)) && !MultiByteToWideChar(CP_UTF8, 0, t, -1, out, (int)cap)) out[0] = 0;
    return true;
}
const wchar_t* TestAnswer(const wchar_t* name, const wchar_t* p1, wchar_t* buf, size_t cap)
{
    if (!wcscmp(name, L"ALC_PING")) return L"Ahoy, caf\u00E9 & <b>co</b>";
    if (!wcscmp(name, L"ALC_TIME")) { _snwprintf_s(buf, cap, _TRUNCATE, L"%lu", GetTickCount()); return buf; }
    if (!wcscmp(name, L"ALC_LEN")) {
        int n = p1 ? _wtoi(p1) : 0; if (n < 1) n = 1; if (n > 16000) n = 16000;
        for (int i = 0; i < n; ++i) g_long[i] = (wchar_t)(L'a' + i % 26);
        g_long[n - 1] = L'Z'; g_long[n] = 0; return g_long;
    }
    return L"";
}

static bool Answer(const wchar_t* name, const wchar_t* p1, wchar_t* buf)
{
    __try { if (!wcscmp(name, L"ALC_ASK")) return Ask_Page(buf, 16000); if (WMenu_Page(name, buf, 16000)) return true;
          return Pages_Answer(name, p1, buf, 16000) || BoardAnswer(name, buf, 16000); } __except (Own_Fault(GetExceptionInformation(), "page text")) { buf[0] = 0; return true; }
}
int* __fastcall GetHook(void* self, void* edx, int* out, int a3, int count, wchar_t** args, void* r)
{
    Hook_Seen(HK_TEXT);
    wchar_t name[48] = {}, p1[48] = {};
    bool ours = false;
    __try {
        const int n = (uint16_t)count;
        if (n && args && args[0] && !wcsncmp(args[0], L"ALC_", 4)) {
            wcsncpy_s(name, args[0], _TRUNCATE); ours = true;
            if (n > 1 && args[1]) wcsncpy_s(p1, args[1], _TRUNCATE);
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) { ours = false; }
    if (!ours) return g_getOrig(self, edx, out, a3, count, args, r);
    InterlockedIncrement(&g_gets); InterlockedExchange(&g_getTid, (LONG)GetCurrentThreadId());
    static thread_local wchar_t* buf = nullptr;   // the longest answer is a list of 48 lines; 16,000 letters are proven to arrive whole
    if (!buf) buf = (wchar_t*)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, 16000 * sizeof(wchar_t));
    const wchar_t* t = L"";
    if (buf) { if (Answer(name, p1, buf)) t = buf; else if (g_test) t = TestAnswer(name, p1, buf, 256); }
    if (!r || !Reply(r, t)) InterlockedIncrement(&g_getFail);
    if (out) *out = 0;
    return out;
}

struct Msg { int kind; wchar_t title[64]; wchar_t body[256]; };
Msg g_msg;
volatile LONG g_msgReady = 0;
}  // namespace

int Ui_InstallGet(int test, char* how, size_t cap)
{
    g_test = test;
    return Patch_Jump(kGet, kGetPro, 6, (void*)&GetHook, (void**)&g_getOrig, how, cap);
}

// worker: "box a|b", "obj a", "objclear", "item a" (TestCommands only)
bool Ui_TestCommand(const char* t)
{
    int kind = 0; const char* rest = "";
    if (!strncmp(t, "box ", 4)) { kind = 1; rest = t + 4; }
    else if (!strncmp(t, "obj ", 4)) { kind = 2; rest = t + 4; }
    else if (!strcmp(t, "objclear")) kind = 3;
    else if (!strncmp(t, "item ", 5)) { kind = 4; rest = t + 5; }
    else return false;
    if (g_msgReady) return true;
    char a[256]; strncpy_s(a, rest, _TRUNCATE); char* b = strchr(a, '|'); if (b) *b++ = 0;
    MultiByteToWideChar(CP_UTF8, 0, a, -1, g_msg.title, 64);
    MultiByteToWideChar(CP_UTF8, 0, b ? b : "", -1, g_msg.body, 256);
    g_msg.kind = kind; InterlockedExchange(&g_msgReady, 1);
    return true;
}

// ---- the release's messages ---------------------------------------------------------------------------------------------
bool Hunt_MissionOwnsWaves();
LONG Tick_PlayerTicks();
namespace {
struct Line { wchar_t title[64]; wchar_t body[256]; float sec; DWORD at, keep; };
Line g_q[8]; int g_qHead = 0, g_qLen = 0; SRWLOCK g_qLock = SRWLOCK_INIT; volatile LONG g_qCount = 0; DWORD g_nextAt = 0;
wchar_t g_objWant[128] = {}, g_objShown[128] = {}; volatile LONG g_objDirty = 0; DWORD g_objAt = 0;
// N28q: a loaded save builds the game's HUD anew, without our line, and its text has not changed (N28-L1: the venture's line never came back).
// g_uiWorlds counts the world changes (probe.cpp; a pause is none). After one the line is removed, and shown again a second later.
volatile LONG g_objDrop = 0;
int g_gameMsg = -1;
bool GameMessages()
{
    if (g_gameMsg < 0) g_gameMsg = Ini_Int(L"Native", L"GameMessages", 1) != 0 && Ini_Int(L"Native", L"GameTick", 0) != 0 ? 1 : 0;
    return g_gameMsg == 1 && Tick_PlayerTicks() > 0;
}
bool Objective(int op, float sec)   // game tick; op 2 = show for sec, 4 = remove
{
    static wchar_t s[128]; static wchar_t* p = s; static int* cell; wcscpy_s(s, g_objShown); cell = (int*)0x04DD5F8Cu;
    __try { InterlockedIncrement((volatile LONG*)0x04DD5F90u); ((int(__cdecl*)(int, wchar_t**, wchar_t**, int, int, int, float, int**, int))0x00FAC1C0u)(38, &p, &p, op, 0, 0, sec, &cell, 0); return true; }
    __except (Own_Fault(GetExceptionInformation(), "objective")) { return false; }   // N29q: a fault inside the game goes on to the crash report; swallowed, one of its locks could stay taken
}
}  // namespace
volatile LONG g_uiWorlds = 0;

void Ui_Notice(const char* text, float seconds, uint32_t color)
{
    if (!GameMessages()) { Overlay_PushNotice(text, seconds, color); return; }
    char t[320]; strncpy_s(t, text, _TRUNCATE); const char* title = "living caribbean"; const char* body = t;
    if (char* c = strstr(t, ": ")) if (c - t < 26) { *c = 0; title = t; body = c + 2; }
    WriteLock held(&g_qLock);
    if (g_qLen < 8) {
        Line& l = g_q[(g_qHead + g_qLen) % 8]; ++g_qLen; l.sec = seconds; l.at = GetTickCount(); l.keep = 60000;
        if (!MultiByteToWideChar(CP_UTF8, 0, title, -1, l.title, 64)) l.title[0] = 0;
        if (!MultiByteToWideChar(CP_UTF8, 0, body, -1, l.body, 256)) l.body[0] = 0;
    }
    InterlockedExchange(&g_qCount, g_qLen);
}
// N28: a message with its own title (the story's words); it waits up to 5 minutes for its turn
void Ui_Say(const char* title, const char* text, float seconds)
{
    if (!GameMessages()) { char t[320]; _snprintf_s(t, sizeof(t), _TRUNCATE, "%s: %s", title, text); Overlay_PushNotice(t, seconds, 0xE8C878); return; }
    WriteLock held(&g_qLock);
    if (g_qLen < 8) {
        Line& l = g_q[(g_qHead + g_qLen) % 8]; ++g_qLen; l.sec = seconds; l.at = GetTickCount(); l.keep = 300000;
        if (!MultiByteToWideChar(CP_UTF8, 0, title, -1, l.title, 64)) l.title[0] = 0;
        if (!MultiByteToWideChar(CP_UTF8, 0, text, -1, l.body, 256)) l.body[0] = 0;
    }
    InterlockedExchange(&g_qCount, g_qLen);
}
void Ui_Objective(const char* text)
{
    if (!GameMessages()) return;
    wchar_t w[128] = {}; MultiByteToWideChar(CP_UTF8, 0, text, -1, w, 128);
    WriteLock held(&g_qLock);
    static LONG worlds = 0; static DWORD drop = 0; const DWORD now = GetTickCount();
    if (g_uiWorlds != worlds) { worlds = g_uiWorlds; drop = now + 2000; if (!drop) drop = 1; }
    if (wcscmp(w, g_objWant)) { wcscpy_s(g_objWant, w); InterlockedExchange(&g_objDirty, 1); }
    if (drop && (LONG)(now - drop) >= 0) { drop = 0; if (g_objShown[0]) { InterlockedExchange(&g_objDrop, 1); InterlockedExchange(&g_objDirty, 1); } }
    else if (!drop && !g_objDirty && g_objWant[0] && !g_objShown[0] && now - g_objAt >= 1500 && !Hunt_MissionOwnsWaves()) InterlockedExchange(&g_objDirty, 1);   // also after a mission that kept it away
}
static void Ui_Lines()   // game tick
{
    const DWORD now = GetTickCount();
    if (g_objDirty && now - g_objAt >= 1000 && TryAcquireSRWLockExclusive(&g_qLock)) {
        wchar_t w[128]; wcscpy_s(w, g_objWant); InterlockedExchange(&g_objDirty, 0); ReleaseSRWLockExclusive(&g_qLock);
        if (InterlockedExchange(&g_objDrop, 0)) w[0] = 0;   // the next look finds it missing and shows it again
        g_objAt = now; bool ok = true;
        if (g_objShown[0]) ok = Objective(4, 0.0f);
        if (w[0] && Hunt_MissionOwnsWaves()) w[0] = 0;   // a mission has its own objectives
        wcscpy_s(g_objShown, w); if (w[0]) ok = Objective(2, 8.0f) && ok;
        char u[160] = {}; WideCharToMultiByte(CP_UTF8, 0, w, -1, u, sizeof(u) - 1, nullptr, nullptr);
        char f[220]; _snprintf_s(f, sizeof(f), _TRUNCATE, "\"text\":\"%s\"", u); Emit("ui_objective", ok ? "pass" : "fail", f);
    }
    if (!g_qCount || (LONG)(now - g_nextAt) < 0 || !TryAcquireSRWLockExclusive(&g_qLock)) return;
    static Line l; bool have = false; const bool hold = Hunt_MissionOwnsWaves();
    while (g_qLen && !have) {
        if (now - g_q[g_qHead].at > g_q[g_qHead].keep) { g_qHead = (g_qHead + 1) % 8; --g_qLen; continue; }   // old news
        if (hold) break;
        l = g_q[g_qHead]; g_qHead = (g_qHead + 1) % 8; --g_qLen; have = true;
    }
    InterlockedExchange(&g_qCount, g_qLen); ReleaseSRWLockExclusive(&g_qLock);
    if (!have) { g_nextAt = now + 1000; return; }
    g_nextAt = now + (DWORD)(l.sec * 1000.0f) + 1000;
    int ret = 0; bool ok = true;
    __try { InterlockedIncrement((volatile LONG*)0x04DD5F90u); ret = ((int(__cdecl*)(const wchar_t*, const wchar_t*, int, float, void*, int*, int, int))0x00FBF550u)(l.body, l.title, 3, l.sec, nullptr, (int*)0x04DD5F8Cu, 0, -1); }
    __except (Own_Fault(GetExceptionInformation(), "message")) { ok = false; }
    char u[300] = {}; WideCharToMultiByte(CP_UTF8, 0, l.body, -1, u, sizeof(u) - 1, nullptr, nullptr); for (char* p = u; *p; ++p) if (*p == '"' || *p == '\\') *p = ' ';
    char f[400]; _snprintf_s(f, sizeof(f), _TRUNCATE, "\"ret\":%d,\"text\":\"%s\"", ret, u); Emit("ui_box", ok ? "pass" : "fail", f);
}

bool Ui_Want() { return g_msgReady != 0 || g_qCount != 0 || g_objDirty != 0; }
void Ui_GameTick()
{
    Ui_Lines();
    if (!g_msgReady) return;
    int ret = 0; bool ok = true;
    static wchar_t* s; s = g_msg.title;
    int* cell = (int*)0x04DD5F8Cu;
    __try {
        if (g_msg.kind == 1) { InterlockedIncrement((volatile LONG*)0x04DD5F90u); ret = ((int(__cdecl*)(const wchar_t*, const wchar_t*, int, float, void*, int*, int, int))0x00FBF550u)(g_msg.body, g_msg.title, 3, 6.0f, nullptr, cell, 0, -1); }
        else if (g_msg.kind == 2 || g_msg.kind == 3) { InterlockedIncrement((volatile LONG*)0x04DD5F90u); ret = ((int(__cdecl*)(int, wchar_t**, wchar_t**, int, int, int, float, int**, int))0x00FAC1C0u)(38, &s, &s, g_msg.kind == 3 ? 4 : 2, 0, 0, 20.0f, &cell, 0); }
        else if (g_msg.kind == 4) ret = ((char(__cdecl*)(int, wchar_t**, int, int))0x00F97E40u)(1, &s, 0, 0);
    } __except (Own_Fault(GetExceptionInformation(), "test message")) { ok = false; }
    char f[96]; _snprintf_s(f, sizeof(f), _TRUNCATE, "\"kind\":%d,\"ret\":%d,\"ok\":%d", g_msg.kind, ret, ok ? 1 : 0);
    Emit("ui_message", ok ? "pass" : "fail", f);
    InterlockedExchange(&g_msgReady, 0);
}

void Ui_Report()
{
    static LONG last = -1; const LONG n = g_gets;
    if (n == last) return;
    last = n;
    char f[96]; _snprintf_s(f, sizeof(f), _TRUNCATE, "\"gets\":%ld,\"tid\":%ld,\"failed\":%ld", n, g_getTid, g_getFail);
    Emit("ui_gets", g_getFail ? "warn" : "info", f);
}
