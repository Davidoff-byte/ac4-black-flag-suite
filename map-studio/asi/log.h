// The log file, written by a thread of its own. Until 2026-12-29 Log opened, wrote and closed the file in the calling thread, and a
// camera line came nearly every frame: on a hard disk single writes took 30 to 90 ms, and the game stood still that long.
// LogLine only puts the line into memory. The writer opens the file once for everything that has gathered, at most ten times a second.
#pragma once
#include <windows.h>
#include <cstdio>
#include <string>
static char g_log[MAX_PATH];
static SRWLOCK g_logL = SRWLOCK_INIT, g_logFileL = SRWLOCK_INIT;   // the waiting lines / the file; the file's lock is always taken first
static std::string* g_logQ; static unsigned g_logLost; static HANDLE g_logEv;
static const size_t kLogMost = 1u << 20;   // more than this only waits when the disk does not answer: lines are dropped then, and counted
static void LogFlush() {   // everything so far into the file, in the calling thread: for the writer, and right before the game is ended
    AcquireSRWLockExclusive(&g_logFileL);
    std::string t; unsigned lost;
    AcquireSRWLockExclusive(&g_logL); if (g_logQ) t.swap(*g_logQ); lost = g_logLost; g_logLost = 0; ReleaseSRWLockExclusive(&g_logL);
    if (!t.empty() || lost) {
        FILE* f = nullptr;
        if (!fopen_s(&f, g_log, "ab") && f) { fwrite(t.data(), 1, t.size(), f); if (lost) fprintf(f, "(%u lines lost: the disk did not keep up)\r\n", lost); fclose(f); }
    }
    ReleaseSRWLockExclusive(&g_logFileL);
}
static DWORD WINAPI LogThread(LPVOID) { for (;;) { WaitForSingleObject(g_logEv, INFINITE); LogFlush(); Sleep(100); } }
static void LogStart() {   // may be called in DllMain: the thread begins when that is over, the lines wait until then
    g_logEv = CreateEventA(nullptr, FALSE, FALSE, nullptr);
    if (HANDLE h = CreateThread(nullptr, 0, LogThread, nullptr, 0, nullptr)) CloseHandle(h);
}
static void LogLine(const char* text) {
    SYSTEMTIME t; GetLocalTime(&t); char at[24]; sprintf_s(at, "[%02d:%02d:%02d.%03d] ", t.wHour, t.wMinute, t.wSecond, t.wMilliseconds);
    AcquireSRWLockExclusive(&g_logL);
    if (!g_logQ) g_logQ = new std::string;   // never freed: other threads may log while the game shuts down
    if (g_logQ->size() > kLogMost) ++g_logLost; else { *g_logQ += at; *g_logQ += text; *g_logQ += "\r\n"; }
    ReleaseSRWLockExclusive(&g_logL);
    if (g_logEv) SetEvent(g_logEv);
}
