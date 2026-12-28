// AC4LivingCaribbean - Phase 1 probe plugin (P1 card) DLL entry point.
// DllMain is minimal: DisableThreadLibraryCalls + _beginthreadex. All work (exe basename check,
// config, exe-sha gate, logging, probe loop) runs on the worker thread so the game thread is
// never blocked and launch-chain processes that load this ASI stay inert and silent.
#include "common.h"

#include <process.h>

namespace {
HANDLE g_thread = nullptr;
}

extern HMODULE g_self;   // cp_module.cpp

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID reserved)
{
    (void)reserved;
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(instance);
        g_self = (HMODULE)instance;
        uintptr_t h = _beginthreadex(nullptr, 0, ProbeThreadEntry, (void*)instance, 0, nullptr);
        if (h) g_thread = (HANDLE)h;
    } else if (reason == DLL_PROCESS_DETACH) {
        InterlockedExchange(&g_stop, 1);
        if (g_thread) {
            DWORD w = WaitForSingleObject(g_thread, 2500);
            CloseHandle(g_thread);
            g_thread = nullptr;
            if (w == WAIT_OBJECT_0) {
                // If the worker was terminated before it could write clean_exit (e.g. ExitProcess
                // terminates other threads before DLL_PROCESS_DETACH), write it best-effort here.
                if (InterlockedCompareExchange(&g_gateMatched, 0, 0) != 0 &&
                    InterlockedCompareExchange(&g_cleanExitWritten, 0, 0) == 0) {
                    Probe_WriteCleanExitDirect();
                }
            }
        }
    }
    return TRUE;
}
