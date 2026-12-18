// AC4Outfits.asi - unlocks the new outfit slots that AC4 Outfit Studio exports.
//
// A new slot is a mod package (Mods\<Name>\DataPC_<Name>.forge) with its own InventoryItemSettings. The wardrobe
// status of an item is sub_1265C10 (AC4BFSP.exe 1.08, read in IDA): 0 owned, 1 for sale, 2 locked.
//   locked  = the item object's byte +0x38 (FastLoad sub_19CD650; every retail outfit ships 1, the save / story
//             rewards clear it at run time: live read 2026-12-14, retail Templar armour object +0x38 = 0, ours 1).
//   owned   = sub_13AE1D0 -> sub_17F0500: economy manager (*0x4DEEDDC) + 0x23C lists one record per inventory owner
//             (record +0x40 = owner handle); record + 0x20 is an array of item handles (ptr, +4 cap & 0x3FFF,
//             +6 u16 count, grown by sub_A09AB0); owned when the item's handle is in it (sub_15DFF10) and +0x38 is 0.
// For each item in Mods\*\AC4Outfit.txt (written by the exporter) this plugin clears +0x38 and adds the item handle
// to the player's record: the record that holds the Default outfit item 0xC249AB649 (always owned; PPM mapping).
// Item handles come from the economy list *(int*)0x4E3C820 + 0x40 (EconomicSystemSettingsDLCAddon, sub_141C270);
// a handle container's id is at +0xC (sub_A0BBF0), its object at +0 when +8 has the top bit.
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <vector>
#include <string>

static char g_dir[MAX_PATH], g_log[MAX_PATH];
static void Log(const char* fmt, ...) {
    FILE* f = nullptr; if (fopen_s(&f, g_log, "a") || !f) return;
    SYSTEMTIME t; GetLocalTime(&t);
    fprintf(f, "[%02d:%02d:%02d] ", t.wHour, t.wMinute, t.wSecond);
    va_list a; va_start(a, fmt); vfprintf(f, fmt, a); va_end(a);
    fputc('\n', f); fclose(f);
}

constexpr uintptr_t kEconomyMgr = 0x4DEEDDC, kEconomySys = 0x4E3C820, kGrow = 0xA09AB0, kAlloc = 0x4DD5EE0;
constexpr uint64_t kDefaultOutfitItem = 0xC249AB649;
using GrowFn = void(__thiscall*)(void* arr, uint32_t cap, uint32_t elem, uint32_t alloc, uint32_t zero);

// Custom menu texts (AC4Outfit.txt "text <id> <utf-8>"), served by a hook on the game's localization lookup
// sub_6B1270 (thiscall LocalizationManager, int id, wchar_t** out, int; retn 0Ch; IDA 2026-12-15). It writes the text
// with sub_406A40 (thiscall wchar_t** out, const wchar_t*: frees the old buffer, game-allocates a copy).
struct Text { uint32_t id; std::wstring s; };
static std::vector<Text> g_texts;
struct Item { uint64_t id; char name[64]; uint32_t lastRec; uint64_t builder, tmpl; };
static std::vector<Item> g_items;
static void LoadLists(const char* gameDir) {
    char pat[MAX_PATH]; sprintf_s(pat, "%sMods\\*", gameDir);
    WIN32_FIND_DATAA fd; HANDLE h = FindFirstFileA(pat, &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || fd.cFileName[0] == '.') continue;
        char p[MAX_PATH]; sprintf_s(p, "%sMods\\%s\\AC4Outfit.txt", gameDir, fd.cFileName);
        FILE* f = nullptr; if (fopen_s(&f, p, "r") || !f) continue;
        char line[2048];
        while (fgets(line, sizeof line, f)) {
            if (line[0] == '#') continue;
            if (!strncmp(line, "text ", 5)) {
                char* end = nullptr;
                const uint32_t id = strtoul(line + 5, &end, 16);
                if (!id || !end || *end != ' ') continue;
                std::string u = end + 1;
                while (!u.empty() && (u.back() == '\n' || u.back() == '\r')) u.pop_back();
                for (size_t k; (k = u.find("\\n")) != std::string::npos;) u.replace(k, 2, "\n");
                const int n = MultiByteToWideChar(CP_UTF8, 0, u.c_str(), -1, nullptr, 0);
                std::wstring w(n > 0 ? n - 1 : 0, L'\0');
                if (n > 1) MultiByteToWideChar(CP_UTF8, 0, u.c_str(), -1, &w[0], n);
                g_texts.push_back({id, w});
                Log("text %X: %s", id, u.c_str());
                continue;
            }
            Item it{}; char nm[64] = "";
            if (sscanf_s(line, "%llx %63s %llx %llx", &it.id, nm, (unsigned)sizeof nm, &it.builder, &it.tmpl) >= 1 && it.id) {
                strcpy_s(it.name, nm); g_items.push_back(it);
                Log("listed %llX %s (%s)", it.id, it.name, fd.cFileName);
            }
        }
        fclose(f);
    } while (FindNextFileA(h, &fd));
    FindClose(h);
}

static bool BytesAre(uintptr_t a, const uint8_t* b, size_t n) { __try { return !memcmp((void*)a, b, n); } __except (1) { return false; } }

static uint32_t FindHandle(uintptr_t eco, uint64_t id) {
    const uint32_t* arr = *(uint32_t**)(eco + 0x40);
    const unsigned n = *(uint16_t*)(eco + 0x46);
    for (unsigned i = 0; arr && i < n; ++i) {
        const uint32_t h = arr[i];
        if (h && *(uint32_t*)(h + 0xC) == (uint32_t)id && *(uint32_t*)(h + 0x10) == (uint32_t)(id >> 32)) return h;
    }
    return 0;
}
static bool Holds(uint32_t rec, uint32_t h) {
    const uint32_t* a = *(uint32_t**)(rec + 0x20);
    const unsigned n = *(uint16_t*)(rec + 0x26);
    for (unsigned i = 0; a && i < n; ++i) if (a[i] == h) return true;
    return false;
}
// The player's records: every record that holds the Default outfit item. A loaded save has two with the same
// 253 items (live read 2026-12-14, owners differ); the one seen at the title screen is replaced on load.
static int PlayerRecords(uintptr_t mgr, uint32_t def, uint32_t* out, int max) {
    const uint32_t* l = *(uint32_t**)(mgr + 0x23C);
    const unsigned n = *(uint16_t*)(mgr + 0x242);
    int hits = 0;
    for (unsigned i = 0; l && i < n; ++i) if (l[i] && Holds(l[i], def) && hits < max) out[hits++] = l[i];
    static int lastHits = -1;
    if (hits != lastHits) { Log("records holding the Default outfit: %d (of %u)", hits, n); lastHits = hits; }
    return hits;
}

// Registering the builder. Equip (sub_195E320, AC4BFSP 1.08, IDA) keeps the requested builder only if
// sub_12DD5E0(PPM) finds it: PPM+0xB8 is an array of PlayerAttributesBuilder objects (u16 count +0xBE), each +8 =
// builder handle, +12 = character handle; anything else falls back to default Edward (live 2026-12-15: our builder
// was never requested; retail Templar 0x972CB4873 is in the list, ours was not). Retail DLC adds entries with
// PlayerProgressionManagerDLCAddon::OnInstall (sub_1C7F7E0): append to PPM+0xB8, then sub_12DD800(PPM, entry)
// (appends to PPM+0x244). We do the same with a new PlayerAttributesBuilder (descriptor *0x2AA905C, size 0xC0,
// created by sub_A38120(desc, 0)) whose +12 and flag bytes +0xAC..+0xBD are the template outfit's entry's.
constexpr uintptr_t kPABDescPtr = 0x2AA905C, kCreate = 0xA38120, kAddToIdList = 0x12DD800;
static uint64_t HandleId(uint32_t h) { return h ? *(uint64_t*)(h + 0xC) : 0; }
static uint32_t FindAttr(uintptr_t mgr, uint64_t builder) {
    const uint32_t* a = *(uint32_t**)(mgr + 0xB8);
    const unsigned n = *(uint16_t*)(mgr + 0xBE);
    for (unsigned i = 0; a && i < n; ++i) if (a[i] && HandleId(*(uint32_t*)(a[i] + 8)) == builder) return a[i];
    return 0;
}
static uint32_t MappingBuilder(uintptr_t mgr, uint64_t item) {
    const uint32_t* a = *(uint32_t**)(mgr + 0x16C);
    const unsigned n = *(uint16_t*)(mgr + 0x172);
    for (unsigned i = 0; a && i < n; ++i) if (a[i] && HandleId(*(uint32_t*)a[i]) == item) return *(uint32_t*)(a[i] + 4);
    return 0;
}
static void SetHandle(uint32_t slot, uint32_t h) {
    InterlockedIncrement((volatile LONG*)(h + 4));
    const uint32_t old = InterlockedExchange((volatile LONG*)slot, (LONG)h);
    if (old) InterlockedDecrement((volatile LONG*)(old + 4)); // old is the null handle 0x4DD5F8C from the constructor
}
static void Register(uintptr_t mgr, Item& it) {
    if (!it.builder || !it.tmpl || FindAttr(mgr, it.builder)) return;
    const uint32_t tmpl = FindAttr(mgr, it.tmpl);
    const uint32_t bh = MappingBuilder(mgr, it.id);
    if (!tmpl || !bh || HandleId(bh) != it.builder) return; // not loaded yet
    const uint32_t desc = *(uint32_t*)kPABDescPtr;
    const uint32_t obj = ((uint32_t(__cdecl*)(uint32_t, uint32_t))kCreate)(desc, 0);
    if (!obj || *(uint32_t*)obj != 0x2728F00) { Log("%s: could not create a PlayerAttributesBuilder (%08X)", it.name, obj); return; }
    SetHandle(obj + 8, bh);
    SetHandle(obj + 12, *(uint32_t*)(tmpl + 12));
    memcpy((void*)(obj + 0xAC), (void*)(tmpl + 0xAC), 0xC0 - 0xAC);
    const unsigned cnt = *(uint16_t*)(mgr + 0xBE), cap = *(uint32_t*)(mgr + 0xBC) & 0x3FFF;
    if (cnt + 1 > cap) {
        ((GrowFn)kGrow)((void*)(mgr + 0xB8), cap >= 0x18 ? cap + cap / 3 : cap + 4, 4, *(uint32_t*)kAlloc, 0);
        if ((*(uint32_t*)(mgr + 0xBC) & 0x3FFF) < cnt + 1) { Log("%s: could not grow the builder list", it.name); return; }
    }
    (*(uint32_t**)(mgr + 0xB8))[cnt] = obj;
    *(uint16_t*)(mgr + 0xBE) = (uint16_t)(cnt + 1);
    ((void(__thiscall*)(uintptr_t, uint32_t))kAddToIdList)(mgr, obj);
    Log("%s: builder %llX registered (entry %08X from template %llX, list %u -> %u)", it.name, it.builder, obj, it.tmpl, cnt, cnt + 1);
}

// One pass: for each listed item, clear its lock byte and put it in the player's owned items.
static void Pass() {
    const uintptr_t mgr = *(volatile uintptr_t*)kEconomyMgr, eco = *(volatile uintptr_t*)kEconomySys;
    if (!mgr || !eco) return;
    const uint32_t def = FindHandle(eco, kDefaultOutfitItem);
    if (!def) return;
    uint32_t recs[8];
    const int nrec = PlayerRecords(mgr, def, recs, 8);
    for (auto& it : g_items) {
        Register(mgr, it);
        const uint32_t h = FindHandle(eco, it.id);
        if (!h || !(*(int32_t*)(h + 8) < 0)) continue;
        uint8_t* obj = *(uint8_t**)h;
        if (!obj) continue;
        if (obj[0x38]) { obj[0x38] = 0; Log("%s: lock byte cleared", it.name); }
        for (int r = 0; r < nrec; ++r) {
        const uint32_t rec = recs[r];
        if (Holds(rec, h)) continue;
        const unsigned cnt = *(uint16_t*)(rec + 0x26), cap = *(uint32_t*)(rec + 0x24) & 0x3FFF;
        if (cnt + 1 > cap) {
            const uint32_t nc = cap >= 0x18 ? cap + cap / 3 : cap + 4;
            ((GrowFn)kGrow)((void*)(rec + 0x20), nc, 4, *(uint32_t*)kAlloc, 0);
            if (((*(uint32_t*)(rec + 0x24)) & 0x3FFF) < cnt + 1) { Log("%s: could not grow the owned list", it.name); continue; }
        }
        InterlockedIncrement((volatile LONG*)(h + 4));
        (*(uint32_t**)(rec + 0x20))[cnt] = h;
        *(uint16_t*)(rec + 0x26) = (uint16_t)(cnt + 1);
        Log("%s: added to the player's owned items (record %08X, %u -> %u)", it.name, rec, cnt, cnt + 1);
        }
    }
}



constexpr uintptr_t kLocLookup = 0x6B1270, kAssignWide = 0x406A40;
using LookupFn = char(__fastcall*)(void* self, void* edx, int id, wchar_t** out, int a4);
static LookupFn g_lookupOrig;
static char __fastcall LookupHook(void* self, void* edx, int id, wchar_t** out, int a4) {
    for (auto& t : g_texts) {
        if ((int)t.id == id && out) {
            ((void(__thiscall*)(wchar_t**, const wchar_t*))kAssignWide)(out, t.s.c_str());
            return 1;
        }
    }
    return g_lookupOrig(self, edx, id, out, a4);
}
static void HookTexts() {
    static const uint8_t pro[] = {0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x14};
    if (!BytesAre(kLocLookup, pro, sizeof pro)) { Log("text lookup 0x6B1270 already patched or differs - custom texts off"); return; }
    uint8_t* tr = (uint8_t*)VirtualAlloc(nullptr, 16, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!tr) return;
    memcpy(tr, pro, sizeof pro);
    tr[6] = 0xE9; *(int32_t*)(tr + 7) = (int32_t)(kLocLookup + 6 - ((uintptr_t)tr + 11));
    g_lookupOrig = (LookupFn)tr;
    DWORD old;
    if (!VirtualProtect((void*)kLocLookup, 6, PAGE_EXECUTE_READWRITE, &old)) return;
    uint8_t* p = (uint8_t*)kLocLookup;
    p[0] = 0xE9; *(int32_t*)(p + 1) = (int32_t)((uintptr_t)&LookupHook - (kLocLookup + 5)); p[5] = 0x90;
    VirtualProtect((void*)kLocLookup, 6, old, &old);
    FlushInstructionCache(GetCurrentProcess(), (void*)kLocLookup, 6);
    Log("text lookup hooked (%u custom texts)", (unsigned)g_texts.size());
}
static DWORD WINAPI Worker(LPVOID) {
    for (;;) {
        __try { Pass(); } __except (1) { Log("exception 0x%08X in a pass", GetExceptionCode()); Sleep(10000); }
        Sleep(2000);
    }
    return 0;
}

BOOL APIENTRY DllMain(HMODULE h, DWORD r, LPVOID) {
    if (r != DLL_PROCESS_ATTACH) return TRUE;
    DisableThreadLibraryCalls(h);
    GetModuleFileNameA(h, g_dir, MAX_PATH);
    if (char* s = strrchr(g_dir, '\\')) s[1] = 0;
    sprintf_s(g_log, "%sAC4Outfits.log", g_dir);
    Log("---- AC4Outfits loaded (%s %s)", __DATE__, __TIME__);
    // sub_17F0500 must read the owned records exactly as above (mov esi,[4DEEDDC] .. [esi+242h] / [esi+23Ch])
    static const uint8_t own[] = {0x8B, 0x35, 0xDC, 0xED, 0xDE, 0x04};
    static const uint8_t own2[] = {0x0F, 0xB7, 0x8E, 0x42, 0x02, 0x00, 0x00, 0x8B, 0x86, 0x3C, 0x02, 0x00, 0x00};
    // sub_1C7F7E0 appends to PPM+0xB8 and calls sub_12DD800 with ecx = PPM (mov ecx,[4DEEDDC]; push eax; call)
    static const uint8_t reg1[] = {0x8B, 0x0D, 0xDC, 0xED, 0xDE, 0x04, 0x50, 0xE8};
    static const uint8_t desc[] = {0x68, 0xD5, 0xAA, 0x02};
    if (!BytesAre(0x1C7F872, reg1, sizeof reg1) || !BytesAre(0x2AA905C, desc, sizeof desc)) { Log("builder registration code differs - off"); return TRUE; }
    if (!BytesAre(0x17F0505, own, sizeof own) || !BytesAre(0x17F051D, own2, sizeof own2)) { Log("not AC4BFSP.exe 1.08 - off"); return TRUE; }
    char game[MAX_PATH]; GetModuleFileNameA(nullptr, game, MAX_PATH);
    if (char* s = strrchr(game, '\\')) s[1] = 0;
    LoadLists(game);
    if (!g_texts.empty()) HookTexts();
    if (g_items.empty()) { Log("no Mods\\*\\AC4Outfit.txt - nothing to unlock"); return TRUE; }
    CreateThread(nullptr, 0, Worker, nullptr, 0, nullptr);
    return TRUE;
}
