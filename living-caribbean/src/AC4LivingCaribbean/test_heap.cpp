// Test build only (ALC_TESTBUILD), empty in a release: every small block of our own objects (string, vector, ...) gets a page of its own with a closed page behind it,
// and a freed page stays closed until about 12000 others were freed. Reading or writing past the end or after the free stops at once with a crash report.
#ifdef ALC_TESTBUILD
#include "common.h"
#include <malloc.h>
#include <new>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace {
const int kSlots = 12288; const size_t kPage = 4096;   // two pages each: 96 MB of addresses, memory only for the blocks in use
SRWLOCK g_l = SRWLOCK_INIT; char* g_base = nullptr; bool g_tried = false;
unsigned short g_size[kSlots], g_free[kSlots]; unsigned char g_used[kSlots]; int g_head = 0, g_tail = 0, g_n = 0;
volatile LONG g_all = 0, g_freed = 0, g_plain = 0, g_live = 0;
__declspec(noinline) void Bad() { *(volatile int*)8 = 0; }
void* Get(size_t n)
{
    if (!n) n = 1;
    if (n <= kPage) {
        AcquireSRWLockExclusive(&g_l);
        if (!g_tried) { g_tried = true; g_base = (char*)VirtualAlloc(nullptr, kSlots * 2 * kPage, MEM_RESERVE, PAGE_NOACCESS); if (g_base) { for (int i = 0; i < kSlots; ++i) g_free[i] = (unsigned short)i; g_n = kSlots; } }
        int s = -1; if (g_base && g_n > 256) { s = g_free[g_head]; g_head = (g_head + 1) % kSlots; --g_n; }
        if (s >= 0) {
            char* p = g_base + (size_t)s * 2 * kPage;
            if (VirtualAlloc(p, kPage, MEM_COMMIT, PAGE_READWRITE)) {
                g_used[s] = 1; g_size[s] = (unsigned short)n; ReleaseSRWLockExclusive(&g_l); InterlockedIncrement(&g_all); InterlockedIncrement(&g_live);
                const size_t off = (kPage - n) & ~(size_t)7; memset(p, 0xE7, kPage); return p + off;
            }
            g_free[g_tail] = (unsigned short)s; g_tail = (g_tail + 1) % kSlots; ++g_n;
        }
        ReleaseSRWLockExclusive(&g_l);
    }
    InterlockedIncrement(&g_plain); return malloc(n);
}
void Put(void* q)
{
    if (!q) return;
    char* c = (char*)q; if (!g_base || c < g_base || c >= g_base + (size_t)kSlots * 2 * kPage) { free(q); return; }
    const int s = (int)((size_t)(c - g_base) / (2 * kPage)); char* p = g_base + (size_t)s * 2 * kPage;
    AcquireSRWLockExclusive(&g_l);
    const size_t n = g_size[s], off = (kPage - n) & ~(size_t)7; bool ok = g_used[s] == 1 && c == p + off;
    if (ok) { for (size_t i = 0; i < off && ok; ++i) ok = (unsigned char)p[i] == 0xE7; for (size_t i = off + n; i < kPage && ok; ++i) ok = (unsigned char)p[i] == 0xE7; }
    if (ok) { g_used[s] = 0; ok = VirtualFree(p, kPage, MEM_DECOMMIT) != 0; g_free[g_tail] = (unsigned short)s; g_tail = (g_tail + 1) % kSlots; ++g_n; }
    ReleaseSRWLockExclusive(&g_l); InterlockedIncrement(&g_freed); InterlockedDecrement(&g_live);
    if (!ok) Bad();
}
}

void* operator new(size_t n) { void* p = Get(n); if (!p) throw std::bad_alloc(); return p; }
void* operator new[](size_t n) { return operator new(n); }
void* operator new(size_t n, const std::nothrow_t&) noexcept { return Get(n); }
void* operator new[](size_t n, const std::nothrow_t&) noexcept { return Get(n); }
void operator delete(void* p) noexcept { Put(p); }
void operator delete[](void* p) noexcept { Put(p); }
void operator delete(void* p, size_t) noexcept { Put(p); }
void operator delete[](void* p, size_t) noexcept { Put(p); }

// "heap": what the memory check has seen, and Windows' own check of the process heap. "heap over" / "heap after": breaks the rule on purpose, to prove that the check bites.
bool Heap_Test(const char* t)
{
    if (strncmp(t, "heap", 4)) return false;
    if (!strcmp(t, "heap over")) { volatile char* p = (volatile char*)operator new(64); p[64] = 1; return true; }
    if (!strcmp(t, "heap after")) { volatile char* p = (volatile char*)operator new(64); operator delete((void*)p); p[3] = 1; return true; }
    const BOOL v = HeapValidate(GetProcessHeap(), 0, nullptr);
    char f[200]; _snprintf_s(f, sizeof(f), _TRUNCATE, "\"valid\":%d,\"blocks\":%ld,\"freed\":%ld,\"live\":%ld,\"unguarded\":%ld", v ? 1 : 0, g_all, g_freed, g_live, g_plain);
    Journal_EmitCard("N29", "heap", "heap_check", v && g_base ? "pass" : "fail", f, nullptr); return true;
}
#endif
