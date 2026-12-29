// log.h: every line arrives once and in order from several threads, a line costs the caller next to nothing, and a file that can't be
// opened holds nobody up.
#include "../log.h"
#include <vector>
#include <algorithm>
#include <thread>
static int bad, n; static void ok(bool b, const char* w) { ++n; if (!b) { ++bad; printf("FAIL %s\n", w); } }
static std::string all() { std::string r; FILE* f = nullptr; if (fopen_s(&f, g_log, "rb") || !f) return r; char b[65536]; size_t k; while ((k = fread(b, 1, sizeof b, f)) > 0) r.append(b, k); fclose(f); return r; }
int main() {
    char d[MAX_PATH]; GetTempPathA(MAX_PATH, d); sprintf_s(g_log, "%slog_test_%lu.log", d, GetCurrentProcessId()); DeleteFileA(g_log);
    LogLine("before the thread"); LogStart();
    std::vector<std::thread> th; for (int t = 0; t < 4; ++t) th.emplace_back([t] { char b[64]; for (int i = 0; i < 2000; ++i) { sprintf_s(b, "t%d %d.", t, i); LogLine(b); if (i % 100 == 0) Sleep(1); } });
    for (auto& t : th) t.join(); LogFlush();
    std::string s = all(); ok(std::count(s.begin(), s.end(), '\n') == 8001, "8001 lines"); ok(s.find("before the thread") < 20, "first line first");
    bool order = true; for (int t = 0; t < 4; ++t) { size_t at = 0; char b[64]; for (int i = 0; i < 2000; ++i) { sprintf_s(b, "] t%d %d.", t, i); at = s.find(b, at); if (at == std::string::npos) { order = false; break; } } } ok(order, "in order");
    HANDLE h = CreateFileA(g_log, GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr); ok(h != INVALID_HANDLE_VALUE, "hold the file");   // nobody else can open it now
    LARGE_INTEGER f, a, b; QueryPerformanceFrequency(&f); double most = 0;
    for (int i = 0; i < 300; ++i) { QueryPerformanceCounter(&a); LogLine("while the file is held"); QueryPerformanceCounter(&b); most = (std::max)(most, (b.QuadPart - a.QuadPart) * 1000.0 / f.QuadPart); Sleep(1); }
    printf("slowest line %.3f ms\n", most); ok(most < 5, "no caller waits"); CloseHandle(h);
    LogLine("after"); Sleep(400); s = all(); ok(s.find("after") != std::string::npos, "the writer goes on by itself");
    DeleteFileA(g_log); printf("log: %d checks, %d wrong\n", n, bad); return bad != 0;
}
