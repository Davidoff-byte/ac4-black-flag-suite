// AC4LivingCaribbean N29s - more than four ships in one of our fights (krys, 2026-12-26: "aim for 15 ships at a time as a limit"). Included by native_fleet.cpp inside
// its namespace. Read in the game: work/phase7/n29s/SHIP-LIMIT.md. Two numbers, both only while a fight of ours with ships on the player's side runs:
// 1. the hunter spawner builds while fewer than 4 hunters are out: cmp dword ptr [ebp-4], 4 at 0x013CE325, the 4 is the byte at 0x013CE328. Our own queue counts the ships
//    (one wave ship = one entry), and its last entry puts the 4 back before the spawner looks again, so the game's own hunters never use the higher number.
// 2. how many ships the world wants: the BlobSettings object of the world, +0x14 CrowdMaxNumShips (10), +0xAC a value that wins over it (-1 = none), and the copy for the
//    build gate at 0x0275A480 (one more than that may be at sea, the Jackdaw).
int g_most = 15;                 // [Native] MostShips, 4..15: ships at sea in our fights, the Jackdaw and passing ships with them. 4 = the game's own number of hunters
const uint8_t kLimCode[10] = { 0x83, 0x7D, 0xFC, 0x04, 0x0F, 0x83, 0x50, 0x01, 0x00, 0x00 };
const uint32_t kBlobVt = 0x0269E348u;
#ifdef ALC_HOST_TEST             // the simulator holds the bytes and the object
#define LIM_AT ((uintptr_t)g_hostCode)
#define COPY_AT ((uintptr_t)&g_hostCopy)
bool SameCode() { return true; }
bool BlobNow(uintptr_t* s, int* all, int* pass) { if (!g_hostBlobOn) return false; *s = (uintptr_t)g_hostBlob; *all = g_hostAll; *pass = g_hostPass; return true; }
#else
#define LIM_AT ((uintptr_t)0x013CE325u)
#define COPY_AT ((uintptr_t)0x0275A480u)
bool SameCode()                  // the readers of the second number are the ones that were read
{
    static const uint8_t get[15] = { 0x8B, 0x81, 0xAC, 0, 0, 0, 0x83, 0xF8, 0xFF, 0x75, 0x03, 0x8B, 0x41, 0x14, 0xC3 }, gate[17] = { 0x8B, 0x15, 0x84, 0xA4, 0x75, 0x02, 0x03, 0x15, 0x80, 0xA4, 0x75, 0x02, 0x5B, 0x3B, 0xC2, 0x0F, 0x92 };
    uint8_t a[15], b[17]; return Rd(0x011A9BC0u, a, 15) && Rd(0x0197B9FCu, b, 17) && !memcmp(a, get, 15) && !memcmp(b, gate, 17);
}
bool BlobNow(uintptr_t* s, int* all, int* pass)   // game tick
{
    const uint32_t M = Hunt_FreshM(), N = M ? Rd32(M + 0x10C) : 0, H = N ? Rd32(N + 0x1F4) : 0, S = H ? Rd32(H + 0x70) : 0; if (!S || Rd32(S) != kBlobVt) return false;
    const int p = (int)Rd32(H + 0x118); int n = -1;
    __try { const uint32_t list = ((uint32_t(__cdecl*)())0x00504C50u)(); if (list) n = ((int(__thiscall*)(uint32_t))0x004FB3F0u)(list); } __except (Own_Fault(GetExceptionInformation(), "ship count")) { return false; }
    if (n < 0 || n > 200 || p < 0 || p > n) return false; *s = S; *all = n; *pass = p; return true;
}
#endif
SRWLOCK g_limLock = SRWLOCK_INIT;
volatile LONG g_limOn = 0;       // this fight may use the higher numbers
int g_limNow = 4;                // the byte as we left it
bool LimPut(int v)               // under the lock
{
    uint8_t c[10]; if (!Rd(LIM_AT, c, 10)) return false; const uint8_t is = c[3]; c[3] = 4; if (memcmp(c, kLimCode, 10) || is != (uint8_t)g_limNow) return false; if (is == v) return true;
    DWORD old; if (!VirtualProtect((void*)LIM_AT, 10, PAGE_EXECUTE_READWRITE, &old)) return false;
    *(volatile uint8_t*)(LIM_AT + 3) = (uint8_t)v; g_limNow = v; VirtualProtect((void*)LIM_AT, 10, old, &old); FlushInstructionCache(GetCurrentProcess(), (void*)LIM_AT, 10); return true;
}
bool Lim_Can() { AcquireSRWLockExclusive(&g_limLock); const bool ok = g_most > 4 && LimPut(4) && SameCode(); ReleaseSRWLockExclusive(&g_limLock); return ok; }   // before a fight: everything is as it was read, else the fight stays with four
bool Lim_Up() { AcquireSRWLockExclusive(&g_limLock); const bool ok = g_limOn && LimPut(g_most - 1); ReleaseSRWLockExclusive(&g_limLock); return ok; }              // spawner thread, with one of our ships
void Lim_Down() { AcquireSRWLockExclusive(&g_limLock); if (g_limNow != 4) LimPut(4); ReleaseSRWLockExclusive(&g_limLock); }                                    // any thread
struct Touched { uintptr_t s; int32_t v; } g_blob[8] = {}; int g_blobN = 0; volatile LONG g_blobOn = 0; int32_t g_copyPut = 0; bool g_copyOn = false;
int g_seaAll = -1, g_seaPass = -1, g_seaPeak = 0;   // the last count, for the log
bool Blob_Want() { return g_limOn || g_blobOn; }
void Blob_Tick(bool fight)       // game tick
{
    static DWORD at = 0; if (fight && g_limOn) { if (GetTickCount() - at < 100) return; at = GetTickCount(); }
    uintptr_t S = 0; int all = 0, pass = 0; const bool have = BlobNow(&S, &all, &pass);
    if (fight && g_limOn) {
        if (!have) return; g_seaAll = all; g_seaPass = pass; if (all > g_seaPeak) g_seaPeak = all;
        const int32_t own = *(int32_t*)(S + 0x14), most = g_most - 1 > own ? g_most - 1 : own; int32_t v = all - pass + 2; if (v < own) v = own; if (v > most) v = most;   // two more than there are, so that passing ships don't fill the sea first
        int k = -1; for (int i = 0; i < g_blobN; ++i) if (g_blob[i].s == S) k = i;
        const int32_t is = *(int32_t*)(S + 0xAC); if (k < 0) { if (is != -1 || g_blobN >= 8 || own < 1 || own > 64) return; k = g_blobN++; g_blob[k].s = S; g_blob[k].v = -1; } else if (is != g_blob[k].v && is != -1) return;   // not ours
        InterlockedExchange(&g_blobOn, 1); if (is != v) *(int32_t*)(S + 0xAC) = v; g_blob[k].v = v; if (*(int32_t*)COPY_AT != v) *(int32_t*)COPY_AT = v; g_copyPut = v; g_copyOn = true; return;
    }
    if (!g_blobOn) return; int left = 0;
    for (int i = 0; i < g_blobN; ++i) { int32_t vt = 0, is = 0; if (Rd(g_blob[i].s, &vt, 4) && (uint32_t)vt == kBlobVt && Rd(g_blob[i].s + 0xAC, &is, 4) && is == g_blob[i].v) { __try { *(int32_t*)(g_blob[i].s + 0xAC) = -1; } __except (EXCEPTION_EXECUTE_HANDLER) { g_blob[left++] = g_blob[i]; } } }   // a world that is gone took its object along; a new one starts with -1
    g_blobN = left;
    if (g_copyOn) { if (*(int32_t*)COPY_AT != g_copyPut) g_copyOn = false; else if (have) { *(int32_t*)COPY_AT = *(int32_t*)(S + 0x14); g_copyOn = false; } }   // no world yet: at the next look
    if (!g_blobN && !g_copyOn) InterlockedExchange(&g_blobOn, 0);
}
