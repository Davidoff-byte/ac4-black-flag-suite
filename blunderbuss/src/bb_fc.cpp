#include <intrin.h>
// AC4BBLab - Freedom Cry (dlc_10) content addons in Edward's campaign. AC4BFSP.exe 1.08 VAs (imagebase 0x400000).
// Static facts (IDA AC4BFSP.exe.i64, 2026-12-15) + live RPM of a main-campaign game (rpm_cm.py):
//   [0x2ABE4D4] = ContentManager (vt 0x1E52004, ctor 0x58A300). +0x38 = ContentLoadingThread (vt 0x1E423A8, ctor 0x4540A0).
//   thread +0x13C SmallArray<obj*>; obj+56 SmallArray<HC*> of ContentPackage. Package: +8 PackageID, +0xC InstallMode,
//   +0x10 SmallArray<ContentAddonHolder*>. Holder: +8 AddonClassID, +0xC HC* Addon, +0x10 Mode, +0x14 HC* Package, +0x18 Active.
//   Default selection sub_437800 takes only InstallMode 0 packages: dlc_10 (InstallMode 1) holders stay inactive in the
//   main campaign [L RPM: 48 holders, Active 0, addon objects not loaded].
//   Engine path per holder (sub_76E290 on the loading thread): sub_4F7FF0 (request the addon load, keeps a ref at +0x1C),
//   sub_4F8090 (addon vt+0x38), sub_4F80B0 (addon vt+0x3C = Apply, Active = 1). All thiscall(holder), no args.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>
#include "aw.h"

namespace aw {
void DescribeTypeVisual(int type);
void HideType(int type, bool hide);
void SwapLookOnto(int type, uint64_t mesh);
void FlagTypeVisual(int type, uint32_t andm, uint32_t orm);
extern uint32_t g_flagAnd, g_flagOr;
bool GiveByCell(uint32_t slot, int n, const char* why);
bool TakeByCell(uint32_t slot, int n, const char* why);
void LogStatus(const char* why);
uint32_t PlayerHuman();
uint32_t PlayerEntity();
uint32_t EntOfTypeX(uint32_t human, int type);
int WeaponTypeOfX(uint32_t ent);
int SelectEquip(uint32_t h, int v);
}

namespace {
template <class T> bool Rd(uintptr_t a, T& out) {
    if (a < 0x10000) return false;
    __try { out = *(const T*)a; return true; } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
template <class T> T RdOr(uintptr_t a, T d) { T v; return Rd(a, v) ? v : d; }
uint32_t HcObj(uint32_t hc) { uint32_t o = 0; int32_t f = 0; if (!hc || !Rd(hc, o) || !Rd(hc + 8, f)) return 0; return o & (uint32_t)(f >> 31); }
uint64_t HcId(uint32_t hc) { return hc ? ((uint64_t)RdOr<uint32_t>(hc + 0x10, 0) << 32) | RdOr<uint32_t>(hc + 0xC, 0) : 0; }

constexpr uintptr_t kCmGlobal = 0x02ABE4D4;
constexpr uint32_t kCmVt = 0x01E52004;
constexpr uintptr_t kHolderLoad = 0x004F7FF0, kHolderPrep = 0x004F8090, kHolderApply = 0x004F80B0;

// every ContentAddonHolder of every PackageID-10 package
int FcHolders(uint32_t* out, int cap) {
    const uint32_t cm = RdOr<uint32_t>(kCmGlobal, 0);
    if (!cm || RdOr<uint32_t>(cm, 0) != kCmVt) return -1;
    const uint32_t lst = cm + 0x38 + 0x13C;
    const uint32_t a = RdOr<uint32_t>(lst, 0); const uint16_t n = RdOr<uint16_t>(lst + 6, 0);
    int k = 0;
    for (uint16_t i = 0; a && i < n && i < 256; ++i) {
        const uint32_t c = RdOr<uint32_t>(a + 4u * i, 0);
        const uint32_t pa = RdOr<uint32_t>(c + 56, 0); const uint16_t pn = RdOr<uint16_t>(c + 62, 0);
        for (uint16_t j = 0; pa && j < pn && j < 256; ++j) {
            const uint32_t pk = HcObj(RdOr<uint32_t>(pa + 4u * j, 0));
            if (!pk || RdOr<uint32_t>(pk + 8, 0) != 10) continue;
            const uint32_t ha = RdOr<uint32_t>(pk + 0x10, 0); const uint16_t hn = RdOr<uint16_t>(pk + 0x16, 0);
            for (uint16_t q = 0; ha && q < hn && q < 256; ++q) { const uint32_t h = RdOr<uint32_t>(ha + 4u * q, 0); if (h && k < cap) out[k++] = h; }
        }
    }
    return k;
}
void LogHolders() {
    uint32_t hs[256]; const int n = FcHolders(hs, 256);
    Log("---- dlc_10 holders: %d", n);
    for (int i = 0; i < n; ++i) {
        const uint32_t h = hs[i], ad = RdOr<uint32_t>(h + 0xC, 0);
        Log("  holder %08X addon %llX cls %08X mode %u active %u loaded %08X", h, (unsigned long long)HcId(ad), RdOr<uint32_t>(h + 8, 0),
            RdOr<uint32_t>(h + 0x10, 0), RdOr<uint8_t>(h + 0x18, 0), HcObj(ad));
    }
}
uint32_t HolderOf(uint64_t addonId) {
    uint32_t hs[256]; const int n = FcHolders(hs, 256);
    for (int i = 0; i < n; ++i) if (HcId(RdOr<uint32_t>(hs[i] + 0xC, 0)) == addonId) return hs[i];
    return 0;
}
bool Call(uintptr_t fn, uint32_t self) { __try { ((void(__fastcall*)(uint32_t, void*))fn)(self, nullptr); return true; } __except (1) { return false; } }

// addon activation queue (one at a time)
uint64_t g_q[64]; int g_qn = 0;
struct { int st = 0, ticks = 0; uint32_t h = 0; uint64_t id = 0; } g_a;

// ESS InventoryItemList (ESS +0x40): the handle slot of an item id
constexpr uintptr_t kEss = 0x04E3C820;
uint32_t EssSlot(uint64_t id) {
    const uint32_t ess = RdOr<uint32_t>(kEss, 0);
    if (!ess) return 0;
    const uint32_t a = RdOr<uint32_t>(ess + 0x40, 0); const uint16_t n = RdOr<uint16_t>(ess + 0x46, 0);
    for (uint16_t i = 0; a && i < n; ++i) if (HcId(RdOr<uint32_t>(a + 4u * i, 0)) == id) return a + 4u * i;
    return 0;
}
// ---- inventory containers (live Human inventory) [V IDA 2026-12-15]
// sub_133EFD0 cdecl(entity) -> Inventory component (class crc 0x54577342 in the entity component list); +8 = container list
// object: +0xC ptr, +0x12 u16 count (sub_155AB10 reads this+4 / this+10 on inv+8). Container: +4 Category, +8 level, +0xC count.
// Rechargeable vt 0x0269E140 (ctor 0x11A1EB0), plain ctor 0x151A450; both 0x28 bytes from sub_A085B0(0x28,4,[0x4DD5EE0]) +
// sub_4061F0(0x28,4,mem). sub_155AB10 thiscall(inv+8, src list) merges src containers by category (new one when missing:
// the class of the src object decides rechargeable vs plain). Cap = 0x14E4E90 thiscall(container).
// ESS +0x60 InventoryItemContainerSettingsRepository: +0x64 ptr, +0x6A count; settings +8 Category, +0xC NbLevel, +0x28 IsAdditive.
uint32_t InvOf(uint32_t ent) { __try { return ((uint32_t(__cdecl*)(uint32_t))0x0133EFD0)(ent); } __except (1) { return 0; } }
int CapOf(uint32_t c) { __try { return ((int(__fastcall*)(uint32_t, void*))0x014E4E90)(c, nullptr); } __except (1) { return -9; } }
uint32_t PlayerEnt() { __try { const uint32_t w = ((uint32_t(__cdecl*)())0x0054D4D0)(); return w ? ((uint32_t(__fastcall*)(uint32_t, void*))0x0070E810)(w, nullptr) : 0; } __except (1) { return 0; } }
void LogInv(int onlyCat) {
    const uint32_t p = PlayerEnt(), inv = InvOf(p);
    const uint32_t a = RdOr<uint32_t>(inv + 0xC, 0); const uint16_t n = RdOr<uint16_t>(inv + 0x12, 0);
    Log("---- inventory of player %08X: component %08X containers %u", p, inv, n);
    for (uint16_t i = 0; a && i < n && i < 200; ++i) {
        const uint32_t c = RdOr<uint32_t>(a + 4u * i, 0);
        if (!c) continue;
        const uint32_t cat = RdOr<uint32_t>(c + 4, 0);
        if (onlyCat >= 0 && (int)cat != onlyCat) continue;
        Log("  cont %08X vt %08X cat %3u level %u count %u items %u cap %d", c, RdOr<uint32_t>(c, 0), cat, RdOr<uint32_t>(c + 8, 0), RdOr<uint32_t>(c + 0xC, 0),
            RdOr<uint16_t>(c + 0x16, 0), CapOf(c));
    }
    const uint32_t ess = RdOr<uint32_t>(kEss, 0);
    const uint32_t ra = RdOr<uint32_t>(ess + 0x64, 0); const uint16_t rn = RdOr<uint16_t>(ess + 0x6A, 0);
    for (uint16_t i = 0; ra && i < rn && i < 200; ++i) {
        const uint32_t st = RdOr<uint32_t>(ra + 4u * i, 0);
        const uint32_t cat = RdOr<uint32_t>(st + 8, 0);
        if (onlyCat >= 0 ? (int)cat == onlyCat : (cat == 11 || cat >= 76))
            Log("  ESS container settings %08X cat %u levels %u additive %u", st, cat, RdOr<uint32_t>(st + 0xC, 0), RdOr<uint8_t>(st + 0x28, 0));
    }
}
void AddContainer(uint32_t cat, bool rechargeable) {
    const uint32_t p = PlayerEnt(), inv = InvOf(p);
    if (!inv) { Log("fccont: no inventory"); return; }
    uint32_t src = 0;
    __try {
        const uint32_t mem = ((uint32_t(__cdecl*)(uint32_t, uint32_t, uint32_t))0x00A085B0)(0x28, 4, RdOr<uint32_t>(0x04DD5EE0, 0));
        const uint32_t obj = ((uint32_t(__cdecl*)(uint32_t, uint32_t, uint32_t))0x004061F0)(0x28, 4, mem);
        src = obj ? ((uint32_t(__fastcall*)(uint32_t, void*))(rechargeable ? 0x011A1EB0 : 0x0151A450))(obj, nullptr) : 0;
    } __except (1) { Log("fccont: EXCEPTION making the source container"); return; }
    if (!src) { Log("fccont: no source container"); return; }
    *(uint32_t*)(src + 4) = cat; *(uint32_t*)(src + 8) = 0;
    static uint32_t list[4]; static uint32_t arr[1];
    arr[0] = src; list[0] = 0; list[1] = (uint32_t)arr; list[2] = (1u << 16) | 0x4001; list[3] = 0;   // +4 ptr, +8 cap (fixed bit), +10 count 1
    bool ok = true;
    __try { ((void(__fastcall*)(uint32_t, void*, uint32_t))0x0155AB10)(inv + 8, nullptr, (uint32_t)list); } __except (1) { ok = false; }
    Log("fccont: category %u %s source %08X (vt %08X) merged into inventory %08X: %s", cat, rechargeable ? "rechargeable" : "plain", src, RdOr<uint32_t>(src, 0), inv, ok ? "ok" : "EXCEPTION");
    LogInv((int)cat);
}

// Human weapon slots: Human+0x208 + 20*slot {+0 storage, +4 cap/flags, +6 count, +8 max, +0xC used, +0x10 mode}.
// sub_16A0380 builds each slot's max from skeleton bones: slot 36 (WeaponType 33, sub_1801C50) gets bone 0xCD3BF5DF,
// which Edward's skeleton lacks -> max 0 -> sub_16E9510 refuses the blunderbuss entity. Add a bone of his instead.
uint32_t SkelOf(uint32_t human) {
    __try { const uint32_t c = ((uint32_t(__fastcall*)(uint32_t, void*))0x005FC110)(RdOr<uint32_t>(human + 264, 0), nullptr); return c ? RdOr<uint32_t>(c + 36, 0) : 0; }
    __except (1) { return 0; }
}
bool AddSlotBone(uint32_t human, int slot, uint32_t crc) {
    const uint32_t skel = SkelOf(human);
    if (!skel) return false;
    uint32_t ref[2] = {0, 0};
    uint32_t sl = human + 0x208 + 20 * slot;
    bool ok = false;
    __try {
        ((void(__fastcall*)(uint32_t, void*, uint32_t*, uint32_t))0x004234A0)(skel, nullptr, ref, crc);
        if (((bool(__fastcall*)(uint32_t*, void*))0x0049DAD0)(ref, nullptr)) {
            uint32_t* pr = ref;
            __asm {
                sub esp, 8
                mov ecx, esp
                push pr
                mov eax, 0x004A22C0
                call eax
                mov ecx, sl
                mov eax, 0x0144D410
                call eax
            }
            ok = true;
        }
        ((void(__fastcall*)(uint32_t*, void*))0x016A8F70)(ref, nullptr);
    } __except (1) { Log("slot bone: EXCEPTION"); return false; }
    return ok;
}
void LogSlot(uint32_t human, int slot) {
    const uint32_t sl = human + 0x208 + 20 * slot;
    Log("slot %d: storage %08X cnt %u max %u used %u mode %u", slot, RdOr<uint32_t>(sl, 0), RdOr<uint16_t>(sl + 6, 0), RdOr<uint32_t>(sl + 8, 0),
        RdOr<uint32_t>(sl + 12, 0), RdOr<uint32_t>(sl + 16, 0));
}

// Hook sub_16A0380 (thiscall Human, builds the 38 slot attach lists from skeleton bones; ret, no args):
// after it runs, slot 36 (blunderbuss) gets room on Edward too, before the inventory fills the slots.
uint32_t g_slotBone = 0;
typedef void(__fastcall* SlotBonesFn)(uint32_t, void*);
SlotBonesFn oSlotBones = nullptr;
void __fastcall HkSlotBones(uint32_t human, void* edx) {
    oSlotBones(human, edx);
    if (g_slotBone && RdOr<uint32_t>(human + 0x208 + 20 * 36 + 8, 1) == 0) AddSlotBone(human, 36, g_slotBone);
}
bool HookSlotBones() {
    static const uint8_t exp[9] = {0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x08, 0x53, 0x56, 0x8B};
    const uintptr_t at = 0x016A0380;
    __try { if (memcmp((void*)at, exp, 9)) { Log("slot-bone hook: unexpected bytes, not hooked"); return false; } } __except (1) { return false; }
    uint8_t* tr = (uint8_t*)VirtualAlloc(0, 64, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    memcpy(tr, (void*)at, 6); tr[6] = 0xE9; *(int32_t*)(tr + 7) = (int32_t)(at + 6 - (uintptr_t)(tr + 11));
    DWORD op; VirtualProtect((void*)at, 6, PAGE_EXECUTE_READWRITE, &op);
    uint8_t* p = (uint8_t*)at; p[0] = 0xE9; *(int32_t*)(p + 1) = (int32_t)((uintptr_t)HkSlotBones - (at + 5)); p[5] = 0x90;
    VirtualProtect((void*)at, 6, op, &op); FlushInstructionCache(GetCurrentProcess(), (void*)at, 6);
    oSlotBones = (SlotBonesFn)tr;
    Log("slot-bone hook ok @%08X, slot 36 fallback bone %08X", (unsigned)at, g_slotBone);
    return true;
}

// Back pose. sub_16E9510 (put entity in Human slot) attaches with sub_6352C0(entity, boneRef, &localMatrix, 0, 0, 0) at 0x16E9B2C;
// the local matrix at [ebp-160h] is identity (xmmword_26E2930..60, row-major, row 3 = translation) for every slot but 24/6.
// FC places the gun on Adewale's own back bone 0xCD3BF5DF, which Edward lacks, so on his bone the gun sat through his chest.
// Hook 0x16E9B14 (lea eax,[ebp-160h]): for slot 36 ([ebx+0Ch]) point eax at our matrix from [FC] BackRot / BackPos
// (degrees about x, y, z, then metres), re-read from the ini on every attach so it can be tuned live.
alignas(16) float g_backMat[16] = {1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1};
static void BuildBackMat() {
    char b[96]; float r[3] = {0, 0, 0}, t[3] = {0, 0, 0};
    GetPrivateProfileStringA("FC", "BackRot", "0 0 0", b, sizeof b, g_ini); sscanf_s(b, "%f %f %f", &r[0], &r[1], &r[2]);
    GetPrivateProfileStringA("FC", "BackPos", "0 0 0", b, sizeof b, g_ini); sscanf_s(b, "%f %f %f", &t[0], &t[1], &t[2]);
    const float d = 3.14159265f / 180.f, cx = cosf(r[0] * d), sx = sinf(r[0] * d), cy = cosf(r[1] * d), sy = sinf(r[1] * d), cz = cosf(r[2] * d), sz = sinf(r[2] * d);
    // row vectors (v' = v * M): M = Rx * Ry * Rz
    const float m[9] = { cy * cz, cy * sz, -sy,
                         sx * sy * cz - cx * sz, sx * sy * sz + cx * cz, sx * cy,
                         cx * sy * cz + sx * sz, cx * sy * sz - sx * cz, cx * cy };
    for (int i = 0; i < 3; ++i) { for (int j = 0; j < 3; ++j) g_backMat[4 * i + j] = m[3 * i + j]; g_backMat[4 * i + 3] = 0; g_backMat[12 + i] = t[i]; }
    g_backMat[15] = 1;
    // BackM = 12 numbers (rows x, y, z, then position) overrides BackRot/BackPos when present
    char mb[256]; float q[12]; GetPrivateProfileStringA("FC", "BackM", "", mb, sizeof mb, g_ini);
    if (sscanf_s(mb, "%f %f %f %f %f %f %f %f %f %f %f %f", &q[0], &q[1], &q[2], &q[3], &q[4], &q[5], &q[6], &q[7], &q[8], &q[9], &q[10], &q[11]) == 12)
        for (int i = 0; i < 4; ++i) { for (int j = 0; j < 3; ++j) g_backMat[4 * i + j] = q[3 * i + j]; g_backMat[4 * i + 3] = i == 3 ? 1.f : 0.f; }
}
static void __stdcall BackMatFor() { BuildBackMat(); }
static const uintptr_t kBackRet = 0x016E9B1A;
__declspec(naked) void HkBackMat() {
    __asm {
        lea eax, [ebp - 160h]
        cmp dword ptr [ebx + 0Ch], 36
        jne done
        pushad
        call BackMatFor
        popad
        lea eax, g_backMat
    done:
        jmp kBackRet
    }
}
bool HookBackMat() {
    static const uint8_t exp[6] = {0x8D, 0x85, 0xA0, 0xFE, 0xFF, 0xFF};
    const uintptr_t at = 0x016E9B14;
    __try { if (memcmp((void*)at, exp, 6)) { Log("back-pose hook: unexpected bytes, not hooked"); return false; } } __except (1) { return false; }
    DWORD op; VirtualProtect((void*)at, 6, PAGE_EXECUTE_READWRITE, &op);
    uint8_t* p = (uint8_t*)at; p[0] = 0xE9; *(int32_t*)(p + 1) = (int32_t)((uintptr_t)HkBackMat - (at + 5)); p[5] = 0x90;
    VirtualProtect((void*)at, 6, op, &op); FlushInstructionCache(GetCurrentProcess(), (void*)at, 6);
    BuildBackMat();
    Log("back-pose hook ok @%08X: rows %.2f %.2f %.2f | %.2f %.2f %.2f | %.2f %.2f %.2f | pos %.2f %.2f %.2f", (unsigned)at,
        g_backMat[0], g_backMat[1], g_backMat[2], g_backMat[4], g_backMat[5], g_backMat[6], g_backMat[8], g_backMat[9], g_backMat[10], g_backMat[12], g_backMat[13], g_backMat[14]);
    return true;
}

// sub_56B270 thiscall(ContentManager, int pack) retn 4: "is DLC mode <pack> on" = bit (pack-1) of CM+0x224 (pack 10 = Freedom Cry).
// Replaced by HkMode (same result) so a test can log who asks about Freedom Cry mode and answer yes to chosen callers.
volatile LONG g_modeLog = 0, g_modeForce = 0;   // force: 1 = every pack-10 caller, 2 = only the allow list
uint32_t g_modeAllow[64]; volatile LONG g_modeAllowN = 0;
uint32_t g_modeSeen[1024]; volatile LONG g_modeSeenN = 0;
bool __fastcall HkMode(uint32_t* cm, void*, int pack) {
    const uint32_t m = cm[137];
    bool r = (!pack || pack == 255) ? m == 0 : ((1u << (pack - 1)) & m) != 0;
    if (pack == 10 && !r) {
        const uint32_t ra = (uint32_t)(uintptr_t)_ReturnAddress();
        if (g_modeLog) {
            bool seen = false; const LONG n = g_modeSeenN;
            for (LONG i = 0; i < n && i < 1024; ++i) if (g_modeSeen[i] == ra) { seen = true; break; }
            if (!seen && n < 1024) { g_modeSeen[n] = ra; InterlockedIncrement(&g_modeSeenN); Log("fcmode? caller %08X (force %ld)", ra, g_modeForce); }
        }
        if (g_modeForce == 1) r = true;
        else if (g_modeForce == 2) { const LONG n = g_modeAllowN; for (LONG i = 0; i < n; ++i) if (g_modeAllow[i] == ra) { r = true; break; } }
    }
    return r;
}
bool HookMode() {
    static const uint8_t exp[9] = {0x55, 0x8B, 0xEC, 0x8B, 0x81, 0x24, 0x02, 0x00, 0x00};
    const uintptr_t at = 0x0056B270;
    __try { if (memcmp((void*)at, exp, 9)) { Log("mode hook: unexpected bytes"); return false; } } __except (1) { return false; }
    DWORD op; VirtualProtect((void*)at, 5, PAGE_EXECUTE_READWRITE, &op);
    uint8_t* p = (uint8_t*)at; p[0] = 0xE9; *(int32_t*)(p + 1) = (int32_t)((uintptr_t)HkMode - (at + 5));
    VirtualProtect((void*)at, 5, op, &op); FlushInstructionCache(GetCurrentProcess(), (void*)at, 5);
    Log("mode hook ok @%08X", (unsigned)at);
    return true;
}

// sub_16DEE60 = Human weapon shot (FX via sub_16D05D0, shot resolve; a7 = WeaponType). Logged to learn which caller fires.
volatile LONG g_fireN = 0;
uint8_t g_lastShot[0x60]; volatile LONG g_haveShot = 0;
// sub_16DEE60 thiscall(Human*, HC** target, const void* shot /*0x60 bytes*/, int weaponType) retn 0Ch [V: callers 1593EC0/1B14A00/13DA140]
volatile LONG g_pistolAsBB = 0;   // 1: a pistol shot (type 26/14/30/31) is fired as the blunderbuss (33)
void __cdecl LogFire(uint32_t ecx, uint32_t* sp) {
    if (g_pistolAsBB && (sp[3] == 26 || sp[3] == 14 || sp[3] == 30 || sp[3] == 31)) { Log("FIRE: pistol shot type %u -> 33", sp[3]); sp[3] = 33; }
    const uint32_t ret = sp[0], tgt = sp[1], shot = sp[2], type = sp[3];
    if (InterlockedIncrement(&g_fireN) > 200) return;
    uint32_t hc = RdOr<uint32_t>(tgt, 0);
    Log("FIRE 16DEE60: this %08X type %u from %08X target HC %08X obj %08X", ecx, type, ret, hc, hc ? (RdOr<uint32_t>(hc, 0) & (uint32_t)((int32_t)RdOr<uint32_t>(hc + 8, 0) >> 31)) : 0);
    char l[1024]; int k = sprintf_s(l, "  shot:");
    for (int i = 0; i < 24; ++i) k += sprintf_s(l + k, sizeof l - k, " %08X", RdOr<uint32_t>(shot + 4u * i, 0));
    Log("%s", l);
    if (type != 33) { __try { memcpy(g_lastShot, (const void*)shot, 0x60); g_haveShot = 1; } __except (1) {} }
}
uintptr_t g_fireCont = 0x016DEE66;
__declspec(naked) void HkFire() {
    __asm {
        pushad
        pushfd
        lea eax, [esp + 36]
        push eax
        push ecx
        call LogFire
        add esp, 8
        popfd
        popad
        push ebx
        mov ebx, esp
        sub esp, 8
        jmp dword ptr [g_fireCont]
    }
}
// Fire the held weapon of `type` from Human h now, with the last captured shot block (or a zeroed one, +0x50 = 100 as sub_1B14A00 does).
int g_shotAxis = 1;
int ShotFilter(EXCEPTION_POINTERS* e) {
    const CONTEXT* c = e->ContextRecord;
    Log("shot exception %08X at %08X (read/write %08X) eax %08X ebx %08X ecx %08X edx %08X esi %08X edi %08X esp %08X",
        e->ExceptionRecord->ExceptionCode, (uint32_t)(uintptr_t)e->ExceptionRecord->ExceptionAddress,
        e->ExceptionRecord->NumberParameters > 1 ? (uint32_t)e->ExceptionRecord->ExceptionInformation[1] : 0,
        c->Eax, c->Ebx, c->Ecx, c->Edx, c->Esi, c->Edi, c->Esp);
    char l[512]; int k = sprintf_s(l, "  stack:"); const uint32_t* sp = (const uint32_t*)(uintptr_t)c->Esp;
    for (int i = 0, n = 0; i < 256 && n < 14; ++i) { uint32_t v = RdOr<uint32_t>((uintptr_t)(sp + i), 0); if (v > 0x401000 && v < 0x1E3A000) { k += sprintf_s(l + k, sizeof l - k, " %X", v); ++n; } }
    Log("%s", l);
    return 1;
}
// Camera [V, AC4-ROPE run 4]: sub_417650 publishes camera position to 0x2ABE530 and rotation quaternion (x,y,z,w) to
// 0x2ABE540; the forward axis is the quaternion's +Y row (live: no other axis ever won). Read without the lock 0x2ABE550.
bool CameraFwd(float out[3]) {
    float q[4] = {};
    for (int i = 0; i < 4; ++i) q[i] = RdOr<float>(0x02ABE540 + 4u * i, 0);
    const float n = sqrtf(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3]);
    if (n < 0.5f || n > 1.5f) return false;
    const float x = q[0] / n, y = q[1] / n, z = q[2] / n, w = q[3] / n;
    out[0] = 2 * (x * y - w * z); out[1] = 1 - 2 * (x * x + z * z); out[2] = 2 * (y * z + w * x);
    return true;
}
bool g_shotCam = false, g_shotFacing = false;
uint32_t* g_shotTarget = nullptr;   // HC* slot of the target (as sub_13DA140 passes sub_1D94630(*(Human+0x9B0))), or null = free aim
bool CallShot(uint32_t h, int type) {
    // shot block, 16-byte aligned (sub_16AC150 reads +0x10/+0x20 with aligned SSE): byte0 = 1 (no target), +0x10 origin, +0x20 aim point,
    // +0x50 = 100 (as sub_1B14A00 / the pistol shot). Origin/aim from the player entity: +0x40 position, +0x20 row = forward [U: axis checked live].
    __declspec(align(16)) uint8_t shot[0x60] = {};
    const uint32_t ent = RdOr<uint32_t>(RdOr<uint32_t>(h + 0x108, 0) + 4, 0);
    float* o = (float*)(shot + 0x10); float* t = (float*)(shot + 0x20);
    const float px = RdOr<float>(ent + 0x40, 0), py = RdOr<float>(ent + 0x44, 0), pz = RdOr<float>(ent + 0x48, 0);
    const int ax = g_shotAxis; float fx = RdOr<float>(ent + 0x10 + 16u * ax, 0), fy = RdOr<float>(ent + 0x14 + 16u * ax, 0), fz = RdOr<float>(ent + 0x18 + 16u * ax, 0);
    float cf[3]; if (g_shotCam && CameraFwd(cf)) {
        // the fight camera looks down at Edward: keep the pitch at or above -10 degrees so the cone (sub_1AC4EE0) runs at body height
        if (cf[2] < -0.17f) { const float hl = sqrtf(cf[0] * cf[0] + cf[1] * cf[1]); if (hl > 1e-3f) { const float k = 0.985f / hl; cf[0] *= k; cf[1] *= k; cf[2] = -0.17f; } }
        fx = cf[0]; fy = cf[1]; fz = cf[2]; }
    o[0] = px; o[1] = py; o[2] = pz + 1.4f; t[0] = px + fx * 20.f; t[1] = py + fy * 20.f; t[2] = pz + 1.4f + fz * 20.f;
    // byte0 = 0: sub_1619090 overwrites origin (+0x10) with the muzzle (sub_15E5E90) and the aim point (+0x20) with the
    // target (sub_15E64E0) or, with no target, Edward's facing (xmmword_26D80D0 * sub_425B70(Human) + origin) [static read].
    // byte0 = 1 keeps our camera aim (E44: the fight camera is not behind Edward, so it shot sideways).
    shot[0] = (g_shotTarget || g_shotFacing) ? 0 : 1; *(uint32_t*)(shot + 0x50) = 100;   // byte0 0 + target: sub_1619090 aims at the target (sub_15E64E0)
    Log("shot: entity %08X pos %.2f %.2f %.2f fwd(row %d) %.2f %.2f %.2f", ent, px, py, pz, ax, fx, fy, fz);
    uint32_t nullHc = 0x04DD5F8C;
    __try { ((void(__fastcall*)(uint32_t, void*, uint32_t*, void*, int))0x016DEE60)(h, nullptr, g_shotTarget ? g_shotTarget : &nullHc, shot, type); return true; }
    __except (ShotFilter(GetExceptionInformation())) { return false; }
}
// sub_13AB140 thiscall(int* statechartHandle, int value) = "BhvAssassin" equipment-select message (9 callers; sub_1AB5BC0 sends 1
// then draws type 26 = pistol). Logged to learn which value the weapon wheel sends for the blunderbuss gadget.
volatile LONG g_equipVal = -1, g_equipN = 0;
void __cdecl LogEquip(uint32_t ecx, uint32_t* sp) {
    const int v = (int)sp[1];
    InterlockedExchange(&g_equipVal, v);
    if (InterlockedIncrement(&g_equipN) <= 300) Log("EQUIP 13AB140: value %d from %08X handle %08X", v, sp[0], RdOr<uint32_t>(ecx, 0));
}
uintptr_t g_equipCont = 0x013AB146;
__declspec(naked) void HkEquip() {
    __asm {
        pushad
        pushfd
        lea eax, [esp + 36]
        push eax
        push ecx
        call LogEquip
        add esp, 8
        popfd
        popad
        push ebx
        mov ebx, esp
        sub esp, 8
        jmp dword ptr [g_equipCont]
    }
}
bool HookEquip() {
    static const uint8_t exp[6] = {0x53, 0x8B, 0xDC, 0x83, 0xEC, 0x08};
    const uintptr_t at = 0x013AB140;
    if (memcmp((void*)at, exp, 6)) { Log("equip hook: unexpected bytes"); return false; }
    DWORD op; VirtualProtect((void*)at, 6, PAGE_EXECUTE_READWRITE, &op);
    uint8_t* p = (uint8_t*)at; p[0] = 0xE9; *(int32_t*)(p + 1) = (int32_t)((uintptr_t)HkEquip - (at + 5)); p[5] = 0x90;
    VirtualProtect((void*)at, 6, op, &op); FlushInstructionCache(GetCurrentProcess(), (void*)at, 6);
    Log("equip hook ok @%08X", (unsigned)at);
    return true;
}
bool HookFire() {
    static const uint8_t exp[6] = {0x53, 0x8B, 0xDC, 0x83, 0xEC, 0x08};
    const uintptr_t at = 0x016DEE60;
    if (memcmp((void*)at, exp, 6)) { Log("fire hook: unexpected bytes"); return false; }
    DWORD op; VirtualProtect((void*)at, 6, PAGE_EXECUTE_READWRITE, &op);
    uint8_t* p = (uint8_t*)at; p[0] = 0xE9; *(int32_t*)(p + 1) = (int32_t)((uintptr_t)HkFire - (at + 5)); p[5] = 0x90;
    VirtualProtect((void*)at, 6, op, &op); FlushInstructionCache(GetCurrentProcess(), (void*)at, 6);
    Log("fire hook ok @%08X", (unsigned)at);
    return true;
}
// sub_F968F0 cdecl(weaponEntity, x) -> sound set (component of class sub_19C55B0, field +0x3C/+0x40/+0x44 by sub_13F2A60(x));
// sub_16DEE60 plays its +0xC70 (SoundFire) with sub_6FC9A0 after finding the type-33 slot's weapon. Diag: which entity/set.
typedef int(__cdecl* SsFn)(uint32_t, uint32_t);
SsFn oSs = nullptr;
int g_keepRange = 1; int g_sndLog = 0, g_shotSound = 0, g_shotDonor = 26; uint32_t g_fireEv = 0; uint32_t g_cycle[16]; int g_cycleN = 0, g_cycleI = 0;
int __cdecl HkSs(uint32_t ent, uint32_t x) {
    const int r = oSs(ent, x); const uint32_t ra = (uint32_t)(uintptr_t)_ReturnAddress();
    // [D4/D5 2026-12-15] FC's DLC_CN_WeaponSoundSet_Gun_Shotgun (0xf90f8a78b) ships with every SoundEvent empty (event id 0
    // after type 0x83ec6c6d in the data; live +0xC78 = 0), so sub_6FC7F0 plays nothing on the shot. ShotSound=1 copies the
    // donor weapon's SoundFire event (default type 26 = Edward's flintlock, same F968F0 call) into the empty set, once.
    if (g_shotSound && r && ra >= 0x016DEE60 && ra < 0x016DF100 && !RdOr<uint32_t>(r + 0xC78, 1)) {
        __try {
            if (aw::WeaponTypeOfX(ent) == 33) {
                const uint32_t de = aw::EntOfTypeX(aw::PlayerHuman(), g_shotDonor); const int d = de ? oSs(de, x) : 0;
                if (d && d != r && RdOr<uint32_t>(d + 0xC78, 0)) {
                    // FC's own blunderbuss events (standalone FC WeaponSoundSet_Gun_Pistol_BlunderBuss 0xdfbc1db64: entry 119 fire
                    // 0x26976680 r50, 120-122 reload 0x42224C/F/E r12) live in BF's sounds_sfx.pck bank 3F0F875D. Template = donor's
                    // SoundFire struct (flags, +4 ptr), then id (+8) and range (+0x10) per entry; +0x14 (play handle) cleared.
                    const uint32_t ids[4] = {g_fireEv, 0x0042224C, 0x0042224F, 0x0042224E}; const float rng[4] = {50.f, 12.f, 12.f, 12.f};
                    // D14 (same run, pistol control 0.62 peak): FC's fire event 26976680 plays only its two click layers (0.24); its
                    // blast layer (Layer 01C40F5A -> RanSeq 2BA48DDE) stays silent in BF. ShotSoundEvent=0 keeps the donor's fire
                    // event (audible blast) and still gives the blunderbuss FC's own reload events (simple Sound nodes).
                    for (int k = 0; k < 4; ++k) {
                        uint8_t* e = (uint8_t*)(uintptr_t)(r + 0xC70 + 0x18 * k);
                        memcpy(e, (void*)(uintptr_t)(d + 0xC70), 0x14); *(uint32_t*)(e + 0x14) = 0;
                        if (k || g_fireEv) { *(uint32_t*)(e + 8) = ids[k]; if (!g_keepRange) *(float*)(e + 0x10) = rng[k]; }
                    }
                    Log("shot sound: blunderbuss set %08X had no fire event; fire event now %08X (reload %08X), template from type %d set %08X (donor flags %08X range %.1f)", r, RdOr<uint32_t>(r + 0xC78, 0), RdOr<uint32_t>(r + 0xC90, 0), g_shotDonor, d, RdOr<uint32_t>(d + 0xC70, 0), RdOr<float>(d + 0xC80, 0.f));
                } else Log("shot sound: no donor (type %d entity %08X set %08X)", g_shotDonor, de, d);
            }
        } __except (1) { Log("shot sound: fault"); }
    }
    if (g_shotSound && r && ra >= 0x016DEE60 && ra < 0x016DF100 && g_cycleN) {   // diag: try one candidate event per shot
        __try { if (aw::WeaponTypeOfX(ent) == 33 && RdOr<uint32_t>(r + 0xC78, 0)) { const uint32_t ev = g_cycle[g_cycleI++ % g_cycleN];
            *(uint32_t*)(uintptr_t)(r + 0xC78) = ev; *(uint32_t*)(uintptr_t)(r + 0xC84) = 0; Log("shot sound: cycle %d event %08X", g_cycleI - 1, ev); } } __except (1) {}
    }
    if (!g_sndLog) return r;
    if (r) { char hx[3 * 24 + 1] = {0}; for (int i = 0; i < 24; ++i) sprintf_s(hx + 3 * i, 4, "%02X ", RdOr<uint8_t>(r + 0xC70 + i, 0));
             Log("snd F968F0: from %08X entity %08X (item %llX) -> set %08X SoundFire +C70: %s", ra, ent, (unsigned long long)aw::ItemIdOfEnt(ent), r, hx); }
    if (ra >= 0x016DEE60 && ra < 0x016DF100) {
        uint32_t comp = 0; __try { comp = ((uint32_t(__cdecl*)(uint32_t, uint32_t))0x005200C0)(ent, (uint32_t)(uintptr_t)((void*(*)())0x019C55B0)()); } __except (1) {}
        Log("snd F968F0 from shot: entity %08X (item %llX) x %08X -> soundset %08X (vt %08X); comp %08X +3C %08X +40 %08X +44 %08X", ent, (unsigned long long)aw::ItemIdOfEnt(ent), x, r, RdOr<uint32_t>(r, 0),
            comp, comp ? RdOr<uint32_t>(RdOr<uint32_t>(comp + 0x3C, 0), 0) : 0, comp ? RdOr<uint32_t>(RdOr<uint32_t>(comp + 0x40, 0), 0) : 0, comp ? RdOr<uint32_t>(RdOr<uint32_t>(comp + 0x44, 0), 0) : 0);
    }
    return r;
}
bool HookSs() {
    static const uint8_t exp[7] = {0x55, 0x8B, 0xEC, 0x56, 0x8B, 0x75, 0x08};
    const uintptr_t at = 0x00F968F0;
    if (memcmp((void*)at, exp, 7)) { Log("ss hook: unexpected bytes"); return false; }
    uint8_t* tr = (uint8_t*)VirtualAlloc(0, 64, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    memcpy(tr, (void*)at, 7); tr[7] = 0xE9; *(int32_t*)(tr + 8) = (int32_t)(at + 7 - (uintptr_t)(tr + 12));
    DWORD op; VirtualProtect((void*)at, 7, PAGE_EXECUTE_READWRITE, &op);
    uint8_t* q = (uint8_t*)at; q[0] = 0xE9; *(int32_t*)(q + 1) = (int32_t)((uintptr_t)HkSs - (at + 5)); q[5] = 0x90; q[6] = 0x90;
    VirtualProtect((void*)at, 7, op, &op); FlushInstructionCache(GetCurrentProcess(), (void*)at, 7);
    oSs = (SsFn)tr; Log("ss hook ok @%08X", (unsigned)at); return true;
}
// sub_13CF350 thiscall(action, a2) retn 4: builds a sound action from a2's sound set (*(a2+0x40)) + 0xC70 = WeaponSoundSet
// SoundFire (refl: WeaponSoundSet +0xC70 SoundFire). Diag hook: which object / sound set the blunderbuss shot sound comes from.
typedef int(__fastcall* SndFn)(uint32_t, void*, uint32_t);
SndFn oSnd = nullptr;
int __fastcall HkSnd(uint32_t self, void* edx, uint32_t a2) {
    const uint32_t ss = RdOr<uint32_t>(a2 + 0x40, 0);
    Log("snd 13CF350: action %08X a2 %08X (vt %08X) soundset %08X (vt %08X) fire %08X %08X %08X from %08X", self, a2, RdOr<uint32_t>(a2, 0), ss,
        RdOr<uint32_t>(ss, 0), RdOr<uint32_t>(ss + 0xC70, 0), RdOr<uint32_t>(ss + 0xC74, 0), RdOr<uint32_t>(ss + 0xC78, 0), (uint32_t)(uintptr_t)_ReturnAddress());
    return oSnd(self, edx, a2);
}
bool HookSnd() {
    static const uint8_t exp[6] = {0x55, 0x8B, 0xEC, 0x56, 0x8B, 0xF1};
    const uintptr_t at = 0x013CF350;
    if (memcmp((void*)at, exp, 6)) { Log("snd hook: unexpected bytes"); return false; }
    uint8_t* tr = (uint8_t*)VirtualAlloc(0, 64, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    memcpy(tr, (void*)at, 6); tr[6] = 0xE9; *(int32_t*)(tr + 7) = (int32_t)(at + 6 - (uintptr_t)(tr + 11));
    DWORD op; VirtualProtect((void*)at, 6, PAGE_EXECUTE_READWRITE, &op);
    uint8_t* q = (uint8_t*)at; q[0] = 0xE9; *(int32_t*)(q + 1) = (int32_t)((uintptr_t)HkSnd - (at + 5)); q[5] = 0x90;
    VirtualProtect((void*)at, 6, op, &op); FlushInstructionCache(GetCurrentProcess(), (void*)at, 6);
    oSnd = (SndFn)tr; Log("snd hook ok @%08X", (unsigned)at); return true;
}
}  // namespace

namespace aw {
void FcRun(int op, uint64_t arg, int n) {
    switch ((Op)op) {
    case Op::FcHolders: LogHolders(); break;
    case Op::FcAddon: if (g_qn < 64) g_q[g_qn++] = arg; Log("addon %llX queued (%d in queue)", (unsigned long long)arg, g_qn); break;
    case Op::FcGive: {
        const uint32_t slot = EssSlot(arg);
        const uint32_t ess = RdOr<uint32_t>(kEss, 0);
        Log("fcgive %llX x%d: ESS %08X list n %u slot %08X settings %08X", (unsigned long long)arg, n, ess, ess ? RdOr<uint16_t>(ess + 0x46, 0) : 0, slot,
            slot ? HcObj(RdOr<uint32_t>(slot, 0)) : 0);
        if (slot) { if (n < 0) TakeByCell(slot, -n, "fcgive"); else GiveByCell(slot, n, "fcgive"); }
        break;
    }
    case Op::FcStatus: LogStatus("fc"); LogInv(-1); break;
    case Op::FcInv: LogInv((int)arg); break;
    case Op::FcCont: AddContainer((uint32_t)arg, n != 0); break;
    case Op::FcMode: {
        const int what = (int)(arg >> 32), v = (int)(uint32_t)arg;
        if (what == 0) { g_modeLog = v; if (v) g_modeSeenN = 0; }
        else if (what == 1) g_modeForce = v;
        else if (what == 2 && g_modeAllowN < 64) g_modeAllow[g_modeAllowN++] = (uint32_t)v;
        Log("fcmode: log %ld force %ld allow %ld", g_modeLog, g_modeForce, g_modeAllowN);
        break;
    }
    case Op::FcDump: {   // arg = tag number: dump human 0x2000, human+0x108->+4 (c) 0x400, sub_5220D0(c) 0x800 to plugins\\dump_<tag>_*.bin
        const uint32_t h = PlayerHuman();
        uint32_t c = 0, v5 = 0;
        __try { c = RdOr<uint32_t>(RdOr<uint32_t>(h + 0x108, 0) + 4, 0); if (c) v5 = ((uint32_t(__fastcall*)(uint32_t, void*))0x005220D0)(c, nullptr); } __except (1) {}
        const uint32_t addrs[3] = {h, c, v5}; const uint32_t sizes[3] = {0x2000, 0x400, 0x800}; const char* nm[3] = {"human", "ent", "sc"};
        for (int i = 0; i < 3; ++i) {
            if (!addrs[i]) continue;
            char fn[MAX_PATH]; sprintf_s(fn, "%s\\dump_%u_%s.bin", g_dir, (unsigned)arg, nm[i]);
            static uint8_t buf[0x2000]; memset(buf, 0, sizeof buf);
            for (uint32_t o = 0; o < sizes[i]; o += 4) *(uint32_t*)(buf + o) = RdOr<uint32_t>(addrs[i] + o, 0xDEADDEAD);
            FILE* f = nullptr; if (!fopen_s(&f, fn, "wb") && f) { fwrite(buf, 1, sizes[i], f); fclose(f); }
        }
        Log("dump %u: human %08X ent %08X sc %08X", (unsigned)arg, h, c, v5); break;
    }
    case Op::FcKit: {   // n: 0 status, 1 load datafile arg, 2 push action block arg into ActionKit 0x8099a (sub_4914D0, as the
                        // DynamicActionBlockPusher component does in sub_4F9EE0: thiscall(kit object, HC** block))
        const uint32_t ko = KitObj(KitHc(0x8099aull));
        if (n == 1) { Log("kit: load datafile %llX: %s", (unsigned long long)arg, KitLoad(arg) ? "queued" : "FAIL"); break; }
        if (n == 2) {
            uint32_t hc = KitHc(arg); const uint32_t bo = KitObj(hc);
            if (!ko || !bo) { Log("kit: push %llX: kit obj %08X block obj %08X - not loaded", (unsigned long long)arg, ko, bo); break; }
            bool ok = true;
            __try { ((void(__thiscall*)(uint32_t, uint32_t*))0x004914D0)(ko, &hc); } __except (1) { ok = false; }
            Log("kit: push block %llX (obj %08X vt %08X) into kit %08X: %s; kit +0x10 list %08X n %u", (unsigned long long)arg, bo, RdOr<uint32_t>(bo, 0), ko,
                ok ? "ok" : "EXCEPTION", RdOr<uint32_t>(ko + 0x10, 0), RdOr<uint16_t>(ko + 0x16, 0));
            break;
        }
        static const uint64_t ids[] = {0xa58c76da9ull, 0x8c87b0afbull, 0x8c87b10beull, 0xc449c76f7ull, 0x86ec9bbf7ull};
        Log("kit: ActionKit 8099A obj %08X vt %08X  +0x10 list %08X n %u", ko, RdOr<uint32_t>(ko, 0), RdOr<uint32_t>(ko + 0x10, 0), RdOr<uint16_t>(ko + 0x16, 0));
        for (uint64_t id : ids) { const uint32_t o = KitObj(KitHc(id)); Log("kit:   %llX obj %08X vt %08X", (unsigned long long)id, o, RdOr<uint32_t>(o, 0)); }
        break;
    }
    case Op::FcMat: {   // world matrices (row-major, row 3 = position): entity e -> [e+8] ? *([e+8]+64)+16 : e+16 (sub_413460 / sub_6BC3A0)
        auto logm = [](const char* what, uint32_t e) {
            if (!e) { Log("mat %s: none", what); return; }
            const uint32_t p = RdOr<uint32_t>(e + 8, 0); const uint32_t m = p ? RdOr<uint32_t>(p + 64, 0) + 16 : e + 16;
            float v[16] = {}; for (int i = 0; i < 16; ++i) v[i] = RdOr<float>(m + 4 * i, 0.f);
            Log("mat %s %08X: x %.3f %.3f %.3f | y %.3f %.3f %.3f | z %.3f %.3f %.3f | p %.3f %.3f %.3f", what, e,
                v[0], v[1], v[2], v[4], v[5], v[6], v[8], v[9], v[10], v[12], v[13], v[14]);
        };
        logm("player", PlayerEntity()); logm("gun", EntOfTypeX(PlayerHuman(), 33));
        break;
    }
    case Op::FcWheel: {   // UIWheelItemTool objects (vtable 0x026C7778): Value +0x48, FlashIconName (UTF-16 LString ptr) +0x10, name id +0x34.
        // E56: the live wheel has a value-20 item with no icon; Freedom Cry's wheel data (loaded, not shown) has one named
        // IconWeaponsDLC_Shotgun, which Black Flag's HUD icon library "blud" does not contain. n=2: rewrite FC's string in place as
        // a blud icon (IconWeapons_Musket, shorter) and swap the buffers so each item still owns exactly one (no double free).
        MEMORY_BASIC_INFORMATION mi; uintptr_t a = 0x10000; int cnt = 0; uint32_t empty20 = 0, fc20 = 0;
        while (a < 0xFFFE0000u && VirtualQuery((void*)a, &mi, sizeof mi)) {
            const uintptr_t base = (uintptr_t)mi.BaseAddress, end = base + mi.RegionSize;
            if (mi.State == MEM_COMMIT && (mi.Protect & PAGE_READWRITE) && !(mi.Protect & PAGE_GUARD)) {
                __try {
                    for (uintptr_t p = base; p + 0x4C <= end; p += 4) if (*(const uint32_t*)p == 0x026C7778u) {
                        const uint32_t ls = *(const uint32_t*)(p + 0x10); char nm[40] = {0};
                        __try { for (int i = 0; i < 39; ++i) { wchar_t c = *(const wchar_t*)(uintptr_t)(ls + 2 * i); if (!c) break; nm[i] = (c >= 32 && c < 127) ? (char)c : '?'; } } __except (1) { strcpy_s(nm, "-"); }
                        const int v = *(const int32_t*)(p + 0x48);
                        if (n == 0) Log("wheel: tool item %08X value %d icon [%s] name id %08X", (unsigned)p, v, nm, *(const uint32_t*)(p + 0x34));
                        if (v == 20 && !ls && !empty20) empty20 = (uint32_t)p;
                        if (v == 20 && ls && !strcmp(nm, "IconWeaponsDLC_Shotgun")) fc20 = (uint32_t)p;
                        ++cnt;
                    }
                } __except (1) {}
            }
            a = end;
        }
        Log("wheel: %d tool items; live value-20 item %08X, Freedom Cry value-20 item %08X", cnt, empty20, fc20);
        if (n == 2 && empty20 && fc20) {
            const uint32_t buf = RdOr<uint32_t>(fc20 + 0x10, 0); const wchar_t* icon = L"IconWeapons_Musket";
            __try {
                for (size_t i = 0; i <= wcslen(icon); ++i) *(wchar_t*)(uintptr_t)(buf + 2 * i) = icon[i];
                *(uint32_t*)(uintptr_t)(empty20 + 0x10) = buf; *(uint32_t*)(uintptr_t)(fc20 + 0x10) = 0;
                *(uint32_t*)(uintptr_t)(empty20 + 0x34) = RdOr<uint32_t>(fc20 + 0x34, 0xFFFFFFFF);
                Log("wheel: live item %08X now shows IconWeapons_Musket (buffer %08X), name id %08X", empty20, buf, RdOr<uint32_t>(empty20 + 0x34, 0));
            } __except (1) { Log("wheel: icon patch EXCEPTION"); }
        }
        break;
    }
    case Op::FcIcon: {   // find the FC wheel item's flash icon name in memory (ASCII and UTF-16) and point it at a BF icon
        const char* from = arg == 2 ? "PoisonedDarts" : "IconWeaponsDLC_Shotgun"; const size_t FL = strlen(from) + 1; const char* to = arg == 1 ? "RegularPistol" : "IconWeapons_Musket";
        int na = 0, nw = 0; MEMORY_BASIC_INFORMATION mi; uintptr_t a = 0x10000;
        while (a < 0xFFFE0000u && VirtualQuery((void*)a, &mi, sizeof mi)) {
            const uintptr_t base = (uintptr_t)mi.BaseAddress, end = base + mi.RegionSize;
            if (mi.State == MEM_COMMIT && (mi.Protect & (PAGE_READWRITE | PAGE_WRITECOPY)) && !(mi.Protect & PAGE_GUARD)) {
                __try {
                    for (uintptr_t p = base; p + 48 < end; ++p) {
                        if (*(const char*)p == from[0] && !memcmp((void*)p, from, FL)) { if (n) { memcpy((void*)p, to, strlen(to) + 1); } ++na; Log("icon: ascii at %08X", (unsigned)p); }
                        else if (*(const char*)p == from[0] && *(const char*)(p + 1) == 0 && *(const char*)(p + 2) == from[1]) {
                            bool m = true; for (size_t i = 0; i < FL; ++i) if (*(const wchar_t*)(p + 2 * i) != (wchar_t)from[i]) { m = false; break; }
                            if (m) { if (n) { size_t L = strlen(to); for (size_t i = 0; i <= L; ++i) *(wchar_t*)(p + 2 * i) = (wchar_t)to[i]; } ++nw; Log("icon: utf16 at %08X", (unsigned)p); }
                        }
                    }
                } __except (1) {}
            }
            a = end;
        }
        Log("icon: %d ascii + %d utf16 copies of %s %s", na, nw, from, n ? "replaced" : "found");
        break;
    }
    case Op::FcBone: {   // does Edward's skeleton have bone crc arg? (0x4234A0 lookup, as AddSlotBone)
        const uint32_t h = PlayerHuman(), skel = SkelOf(h); uint32_t ref[2] = {0, 0}; bool has = false;
        __try { ((void(__fastcall*)(uint32_t, void*, uint32_t*, uint32_t))0x004234A0)(skel, nullptr, ref, (uint32_t)arg);
                has = ((bool(__fastcall*)(uint32_t*, void*))0x0049DAD0)(ref, nullptr); ((void(__fastcall*)(uint32_t*, void*))0x016A8F70)(ref, nullptr); } __except (1) {}
        Log("bone %08X on skeleton %08X: %s", (unsigned)arg, skel, has ? "YES" : "no");
        if (n == 2 && has) {   // retarget slot 36: drop its attach list (cnt +6, max +8) and add this bone as entry 0
            const uint32_t sl = h + 0x208 + 20 * 36; __try { *(uint16_t*)(uintptr_t)(sl + 6) = 0; *(uint32_t*)(uintptr_t)(sl + 8) = 0; } __except (1) {}
            Log("slot 36 rebound to bone %08X: %s", (unsigned)arg, AddSlotBone(h, 36, (uint32_t)arg) ? "ok" : "FAIL"); LogSlot(h, 36);
        }
        if (arg == 0) {   // dump every (crc, index) pair: skeleton instance +0x128 -> sorted table +40, count +46 (sub_44DB80)
            const uint32_t t = RdOr<uint32_t>(skel + 0x128, 0), arr = t ? RdOr<uint32_t>(t + 40, 0) : 0; const uint16_t cnt = t ? RdOr<uint16_t>(t + 46, 0) : 0;
            Log("bones: table %08X arr %08X count %u", t, arr, cnt);
            for (uint16_t i = 0; i < cnt && i < 400; ++i) Log("bones: %08X %u", RdOr<uint32_t>(arr + 8 * i, 0), RdOr<uint8_t>(arr + 8 * i + 4, 0));
        }
        break;
    }
    case Op::FcAsBB: { g_pistolAsBB = (LONG)arg; Log("pistol-as-blunderbuss %ld", g_pistolAsBB); break; }
    case Op::FcShot: {
        const uint32_t h = PlayerHuman();
        if ((arg >> 8) & 0xFF) g_shotAxis = (int)((arg >> 8) & 0xFF) - 1;
        Log("fcshot type %d from human %08X: %s", (int)(arg & 0xFF), h, h && CallShot(h, (int)(arg & 0xFF)) ? "called" : "EXCEPTION/no human");
        break;
    }
    case Op::FcPeek: {
        const uint32_t a = (uint32_t)arg; if (n <= 0) n = 8;
        char l[1024]; int k = sprintf_s(l, "peek %08X:", a);
        for (int i = 0; i < n && i < 64 && k < 1000; ++i) k += sprintf_s(l + k, sizeof l - k, " %08X", RdOr<uint32_t>(a + 4u * i, 0));
        Log("%s", l); break;
    }
    case Op::FcFlag: { FlagTypeVisual((int)arg, g_flagAnd, g_flagOr); break; }
    case Op::FcSwap: { SwapLookOnto((int)(int8_t)(arg >> 56), arg & 0xFFFFFFFFFFull); break; }
    case Op::FcHide: { HideType((int)(arg >> 8), (arg & 1) != 0); break; }
    case Op::FcVis: { DescribeTypeVisual((int)arg); break; }
    case Op::FcDraw: {
        // iface (Human+0x10C) vt+496 = move slot a -> slot b (one of them a hand: 1 right, 2 left), sub_16AF850 family
        const uint32_t h = PlayerHuman(); if (!h) break;
        const uint32_t io = h + 0x10C; const uint32_t vt = RdOr<uint32_t>(io, 0);
        const int from = (int)(arg >> 16) & 0xFFFF, to = (int)arg & 0xFFFF;
        char ok = 0;
        __try { ok = ((char(__fastcall*)(uint32_t, void*, int, int))RdOr<uint32_t>(vt + 496, 0))(io, nullptr, from, to); } __except (1) { Log("fcdraw: EXCEPTION"); }
        Log("fcdraw %d -> %d: %d (fn %08X)", from, to, ok, RdOr<uint32_t>(vt + 496, 0));
        LogSlot(h, 1); LogSlot(h, 36);
        break;
    }
    case Op::FcSlot: {
        const uint32_t h = PlayerHuman();
        if (!h) { Log("fcslot: no human"); break; }
        LogSlot(h, 36);
        if (arg) { const bool ok = AddSlotBone(h, 36, (uint32_t)arg); Log("fcslot: bone %08X -> slot 36 %s", (uint32_t)arg, ok ? "added" : "NOT FOUND"); LogSlot(h, 36); }
        break;
    }
    default: break;
    }
}
// [FC] BootAddons = comma list of addon object ids, activated as soon as the dlc_10 holders exist (title screen),
// before the save loads: a save that holds Freedom Cry items needs them in the economic settings when it is read.
void FcPreWorld() {
    static int s_state = 0;   // 0 = not read, 1 = waiting for holders, 2 = queued
    if (s_state == 0) {
        char b[1024]; GetPrivateProfileStringA("FC", "BootAddons", "", b, sizeof b, g_ini);
        char* ctx = nullptr; int k = 0;
        for (char* t = strtok_s(b, ", ;", &ctx); t; t = strtok_s(nullptr, ", ;", &ctx)) { if (g_qn < 64) { g_q[g_qn++] = _strtoui64(t, 0, 16); ++k; } }
        Log("boot addons: %d from the ini", k);
        char sb[32]; GetPrivateProfileStringA("FC", "SlotBone", "0", sb, sizeof sb, g_ini); g_slotBone = strtoul(sb, 0, 16);
        if (g_slotBone) HookSlotBones();
        if (GetPrivateProfileIntA("FC", "BackPose", 0, g_ini)) HookBackMat();
        if (GetPrivateProfileIntA("FC", "ModeHook", 0, g_ini)) HookMode();
        if (GetPrivateProfileIntA("FC", "FireLog", 0, g_ini)) HookFire();
        if (GetPrivateProfileIntA("FC", "EquipLog", 0, g_ini)) HookEquip();
        g_sndLog = GetPrivateProfileIntA("FC", "SndLog", 0, g_ini); g_shotSound = GetPrivateProfileIntA("FC", "ShotSound", 0, g_ini); g_shotDonor = GetPrivateProfileIntA("FC", "ShotSoundDonor", 26, g_ini); g_keepRange = GetPrivateProfileIntA("FC", "ShotSoundKeepRange", 1, g_ini); { char eb[24]; GetPrivateProfileStringA("FC", "ShotSoundEvent", "26976680", eb, sizeof eb, g_ini); g_fireEv = strtoul(eb, 0, 16); }
        { char cb[256]; GetPrivateProfileStringA("FC", "ShotSoundCycle", "", cb, sizeof cb, g_ini); for (char* t = strtok(cb, ","); t && g_cycleN < 16; t = strtok(0, ",")) g_cycle[g_cycleN++] = strtoul(t, 0, 16); }
        if (g_sndLog) HookSnd();
        if (g_sndLog || g_shotSound) HookSs();
        { char ab[1024]; GetPrivateProfileStringA("FC", "ModeAllow", "", ab, sizeof ab, g_ini); char* c2 = nullptr;
          for (char* t = strtok_s(ab, ", ;", &c2); t && g_modeAllowN < 64; t = strtok_s(nullptr, ", ;", &c2)) g_modeAllow[g_modeAllowN++] = strtoul(t, 0, 16);
          g_modeForce = GetPrivateProfileIntA("FC", "ModeForce", 0, g_ini); g_modeLog = GetPrivateProfileIntA("FC", "ModeLog", 0, g_ini); }
        s_state = k ? 1 : 2;
    }
    if (s_state == 1) {
        uint32_t hs[4]; const int n = FcHolders(hs, 4);
        if (n <= 0) return;
        Log("boot addons: dlc_10 holders present (%d+), activating before the world", n);
        s_state = 2;
    }
    FcTick();
}
// ---- blunderbuss in play ([FC] BBFire=1). Selected = the last BhvAssassin equipment message was 20 (sub_13AB140 hook;
// sub_180F6D0 picks 20 as the default gadget in Freedom Cry mode). Aim = LT / right mouse, fire = RT / left mouse.
// Per shot: the gun goes to the right hand (iface vt+496 36 -> 1), the game's shot code runs with type 33 aimed down the
// camera, one shell (inventory container category 77, +0xC count) is used; ReloadMs between shots. Aim released for
// HolsterMs -> the gun goes back to slot 36 (his back).
uint32_t g_owedCont = 0, g_owedFrom = 0; DWORD g_owedAt = 0;
uint32_t ShellCont() {
    const uint32_t inv = InvOf(PlayerEnt()); const uint32_t a = RdOr<uint32_t>(inv + 0xC, 0); const uint16_t n = RdOr<uint16_t>(inv + 0x12, 0);
    for (uint16_t i = 0; a && i < n && i < 200; ++i) { const uint32_t c = RdOr<uint32_t>(a + 4u * i, 0); if (c && RdOr<uint32_t>(c + 4, 0) == 77) return c; }
    return 0;
}
bool MoveSlot(uint32_t h, int from, int to) {
    const uint32_t io = h + 0x10C; const uint32_t fn = RdOr<uint32_t>(RdOr<uint32_t>(io, 0) + 496, 0);
    if (!fn) return false;
    __try { return ((char(__fastcall*)(uint32_t, void*, int, int))fn)(io, nullptr, from, to) != 0; } __except (1) { return false; }
}
// Freedom Cry blast level. FC's fire event 26976680 plays its blast through Layer 01C40F5A (volume prop -6 dB) -> RanSeq
// 2BA48DDE -> Sounds 09A2EE06 / 0CE63123 with no gain, while BF's pistol blast Sound 06FFBBE0 carries +5 (prop 0x21);
// in BF's mix the FC blast sat about 16 dB under the pistol and was masked (D24-D27: action retargets and media swaps
// show FC media and nodes both play; layer volume -6 -> +10 gave peak 0.54-0.56 vs pistol 0.57-0.64, FC spectrum).
// Wwise node index: *(0x4DDABCC) table 0 = 193 buckets at +24, node next +8, id +12; node +0x28 = props block
// {count byte, ids[count], pad to 4, float values}. Set the layer's prop 0 (volume) to [FC] ShotBlastDb; re-checked
// every 2 s because the index is rebuilt when banks reload.
static void FcBlastLevel() {
    static int s_db = -1000; static DWORD s_at = 0; static bool s_logged = false;
    if (s_db == -1000) s_db = GetPrivateProfileIntA("FC", "ShotBlastDb", 0, g_ini);
    if (!s_db || GetTickCount() - s_at < 2000) return; s_at = GetTickCount();
    __try {
        const uint32_t idx = *(uint32_t*)0x04DDABCC; if (!idx) return;
        const uint32_t id = 0x01C40F5A; uint32_t n = *(uint32_t*)(uintptr_t)(idx + 24 + 4 * (id % 193));
        for (int k = 0; n && k < 5000 && *(uint32_t*)(uintptr_t)(n + 12) != id; ++k) n = *(uint32_t*)(uintptr_t)(n + 8);
        if (!n) return;
        const uint32_t pp = *(uint32_t*)(uintptr_t)(n + 0x28); if (!pp) return;
        const uint8_t cnt = *(uint8_t*)(uintptr_t)pp; if (!cnt || cnt > 8) return;
        int slot = -1; for (int i = 0; i < cnt; ++i) if (*(uint8_t*)(uintptr_t)(pp + 1 + i) == 0) slot = i;
        if (slot < 0) return;
        float* v = (float*)(uintptr_t)(pp + ((1 + cnt + 3) & ~3) + 4 * slot);
        if (*v != (float)s_db) { const float old = *v; *v = (float)s_db; Log("fc blast: layer 01C40F5A volume %.1f -> %d dB", old, s_db); s_logged = true; }
        // The blast action 2B448E61 (FC event 26976680 -> Layer 01C40F5A) carries a 100 ms delay (bank prop 0x0E = 100;
        // runtime action node +0x30 = 4800 samples at 48 kHz, +0x1C = target id). krys: the shot sound lags. Set it to
        // [FC] ShotBlastDelayMs (0). Actions are index table 4 (idx + 4 * 0x320).
        static int s_delay = -2; if (s_delay == -2) s_delay = GetPrivateProfileIntA("FC", "ShotBlastDelayMs", -1, g_ini);
        if (s_delay >= 0) {
            const uint32_t t4 = idx + 4 * 0x320, aid = 0x2B448E61; uint32_t an = *(uint32_t*)(uintptr_t)(t4 + 24 + 4 * (aid % 193));
            for (int k = 0; an && k < 5000 && *(uint32_t*)(uintptr_t)(an + 12) != aid; ++k) an = *(uint32_t*)(uintptr_t)(an + 8);
            if (an && *(uint32_t*)(uintptr_t)(an + 0x1C) == 0x01C40F5A) {
                uint32_t* d = (uint32_t*)(uintptr_t)(an + 0x30); const uint32_t want = (uint32_t)s_delay * 48;
                if (*d != want && *d <= 48000) { Log("fc blast: action 2B448E61 delay %u -> %u samples", *d, want); *d = want; }
            }
        }
    } __except (1) { if (!s_logged) { Log("fc blast: EXCEPTION reading the sound index"); s_logged = true; } }
}

void BBTick() {
    FcBlastLevel();
    static int s_on = -1, s_reloadMs = 1500, s_holsterMs = 1500;
    if (s_on < 0) { s_on = GetPrivateProfileIntA("FC", "BBFire", 0, g_ini); s_reloadMs = GetPrivateProfileIntA("FC", "ReloadMs", 1500, g_ini);
                    s_holsterMs = GetPrivateProfileIntA("FC", "HolsterMs", 1500, g_ini); if (s_on) Log("bb: fire logic on (reload %d ms, holster %d ms)", s_reloadMs, s_holsterMs); }
    if (!s_on) return;
    static bool s_rtWas = false; static DWORD s_lastShot = 0, s_lastAim = 0, s_lastMove = 0;
    const uint32_t h = PlayerHuman(); if (!h) return;
    int lt = 0, rt = 0; aw::ReadTriggers(lt, rt);
    const bool sel = g_equipVal == 20, aim = sel && lt > 100, fire = rt > 100;
    const DWORD now = GetTickCount();
    // where the gun is: slot 36 (back) "used" +12 (E19: 36 -> 1 leaves slot 36 used 0, slot 1 used 1)
    const auto used = [&](int sl) { return RdOr<uint32_t>(h + 0x208 + 20 * sl + 12, 0); };
    const bool onBack = used(36) != 0;
    if (g_owedCont) {   // settle the shell of the last shot
        static int s_wait = -1; if (s_wait < 0) s_wait = GetPrivateProfileIntA("FC", "ShellWaitMs", 6000, g_ini);
        const uint32_t cur = RdOr<uint32_t>(g_owedCont + 0xC, 0);
        if (cur < g_owedFrom) { Log("bb: shell taken by the game's reload (%u -> %u)", g_owedFrom, cur); g_owedCont = 0; }
        else if (now - g_owedAt > (DWORD)s_wait || (aim && fire && !s_rtWas)) {
            if (cur) { __try { *(uint32_t*)(g_owedCont + 0xC) = cur - 1; } __except (1) {} }
            Log("bb: shell taken by the mod (%u -> %u, no game reload)", cur, cur ? cur - 1 : 0); g_owedCont = 0;
        }
    }
    static int s_diag = -1; if (s_diag < 0) s_diag = GetPrivateProfileIntA("FC", "SlotDiag", 0, g_ini);
    if (s_diag && s_lastShot && now - s_lastShot < 9000) {   // log every slot "used" change for 9 s after a shot
        static uint32_t s_u[48]; static DWORD s_seenShot = 0;
        if (s_seenShot != s_lastShot) { s_seenShot = s_lastShot; for (int i = 0; i < 48; ++i) s_u[i] = used(i); }
        for (int i = 0; i < 48; ++i) { const uint32_t u = used(i); if (u != s_u[i]) { Log("slot %d used %u -> %u (+%lu ms, aim %d, ent %08X)", i, s_u[i], u, now - s_lastShot, aim, RdOr<uint32_t>(RdOr<uint32_t>(h + 0x208 + 20 * i, 0), 0)); s_u[i] = u; } }
    }
    if (aim) {
        s_lastAim = now;
        static int s_nat = -1; if (s_nat < 0) s_nat = GetPrivateProfileIntA("FC", "NativeOnly", 0, g_ini);   // D2: the pushed FC moves fire natively (sub_13DA140)
        if (!s_nat && onBack && now - s_lastMove > 2000) {
            s_lastMove = now; const bool ok = MoveSlot(h, 36, 1);
            Log("bb: aim - gun to right hand: %s (slot 1 used %u, 36 used %u)", ok ? "ok" : "FAIL", used(1), used(36));
        }
        if (s_nat && fire && !s_rtWas) { s_lastShot = now; Log("bb: RT while aiming (native only: no mod shot)"); }
        if (!s_nat && fire && !s_rtWas) {
            const uint32_t c = ShellCont(); const uint32_t shells = c ? RdOr<uint32_t>(c + 0xC, 0) : 0;
            if (now - s_lastShot < (DWORD)s_reloadMs) Log("bb: fire ignored - reloading (%lu ms since the last shot)", now - s_lastShot);
            else if (!shells) Log("bb: fire - no shells (container %08X)", c);
            else {
                // combat target, as the pistol shot gets it (sub_13DA140: sub_1D94630(*(Human+0x9B0)) -> HC slot)
                uint32_t* tp = nullptr; uint32_t tobj = 0;
                __try { const uint32_t tc = *(uint32_t*)(h + 0x9B0); if (tc) tp = ((uint32_t*(__fastcall*)(uint32_t, void*))0x01D94630)(tc, nullptr); } __except (1) { tp = nullptr; }
                if (tp) { const uint32_t hc = RdOr<uint32_t>((uint32_t)(uintptr_t)tp, 0); tobj = hc ? (RdOr<uint32_t>(hc, 0) & (uint32_t)((int32_t)RdOr<uint32_t>(hc + 8, 0) >> 31)) : 0; }
                g_shotTarget = tobj ? tp : nullptr;
                static int s_aimMode = -1; if (s_aimMode < 0) s_aimMode = GetPrivateProfileIntA("FC", "AimMode", 1, g_ini);   // 1 facing, 0 camera
                g_shotFacing = s_aimMode == 1;
                g_shotCam = true; g_shotAxis = 1; const bool ok = CallShot(h, 33); g_shotCam = false; g_shotTarget = nullptr; g_shotFacing = false;
                // R3/R4: the game's own reload (the pushed Freedom Cry moves) takes a shell 2-5 s after most shots, not all. Exactly one
                // shell per shot: remember what is owed; if the game has not taken it within ShellWaitMs, take it here.
                if (ok) { g_owedCont = c; g_owedFrom = shells; g_owedAt = now; s_lastShot = now; }
                Log("bb: FIRE %s, target %08X, gun %s, shells %u", ok ? "ok" : "EXCEPTION", tobj, onBack ? "on back" : "in hand", shells);
            }
        }
    } else if (!GetPrivateProfileIntA("FC", "NativeOnly", 0, g_ini) && !onBack && used(1) && s_lastAim && now - s_lastAim > (DWORD)s_holsterMs && now - s_lastMove > 2000) {
        s_lastMove = now; s_lastAim = 0; const bool ok = MoveSlot(h, 1, 36);   // once per aim release (E44: repeated every 2 s)
        Log("bb: holster - gun to slot 36: %s (slot 1 used %u, 36 used %u)", ok ? "ok" : "FAIL", used(1), used(36));
    }
    s_rtWas = fire;
}
void FcTick() {
    __try { BBTick(); } __except (1) { Log("bb: exception %08X in BBTick", GetExceptionCode()); }
    static uint32_t s_bone = 0xFFFFFFFF; static int s_n = 0;
    // [FC] WorldAddon = addon id activated in the world whenever the CodeNoir addon global 0x4E1CC54 is empty
    // (set by the addon object at 0x182779C, cleared at 0x1801F7F; the blunderbuss FX come from it via sub_1329DA0).
    // Activating it at the title screen hangs the game (E36); in the world it loads in 2 ticks (E38).
    static uint64_t s_wa = ~0ull; static DWORD s_waAt = 0;
    if (s_wa == ~0ull) { char b[32]; GetPrivateProfileStringA("FC", "WorldAddon", "0", b, sizeof b, g_ini); s_wa = _strtoui64(b, 0, 16); }
    // E40: queued 7 s after continue, still loading (FcTick also runs from FcPreWorld) -> game hung. Only after "in world" + 3 s.
    static DWORD s_worldAt = 0;
    if (!PlayerSeen()) s_worldAt = 0; else if (!s_worldAt) s_worldAt = GetTickCount();
    if (s_wa && s_worldAt && GetTickCount() - s_worldAt > 3000 && !g_a.st && !g_qn && RdOr<uint32_t>(0x04E1CC54, 1) == 0 && GetTickCount() - s_waAt > 5000) {
        s_waAt = GetTickCount(); g_q[g_qn++] = s_wa; Log("world addon %llX: CodeNoir global empty - activating", (unsigned long long)s_wa);
    }
    // [FC] ShotgunKitData = datafile holding Adewale's blunderbuss action blocks (DLC_CN_CHR_P_Adewale 0x86ec9bbf7).
    // Once loaded, each block is added to the player ActionKit 0x8099a with sub_4914D0 (thiscall(kit, HC** block)), the call
    // Freedom Cry's DynamicActionBlockPusher component makes (sub_4F9EE0). E47 vs control E48: aim/fire/reload poses appear.
    static uint64_t s_kd = ~0ull; static int s_kst = 0; static int s_kn = 0;
    if (s_kd == ~0ull) { char b[32]; GetPrivateProfileStringA("FC", "ShotgunKitData", "0", b, sizeof b, g_ini); s_kd = _strtoui64(b, 0, 16); }
    if (s_kd && s_kst < 2 && s_worldAt && GetTickCount() - s_worldAt > 3000) {
        if (s_kst == 0) { s_kst = 1; Log("kit: loading datafile %llX for the blunderbuss action blocks: %s", (unsigned long long)s_kd, KitLoad(s_kd) ? "queued" : "FAIL"); }
        else if ((++s_kn % 30) == 0) {
            // [FC] HurtBlock = extra block pushed with them: DLC_CN_ShootingHurtReactions 0xf80eb66e4 (same datafile) holds the
            // actions ACGA_DLC_CN_ShotgunReceiveActionMap (0xabac2ea7c, entries 0x0B09F0A7.., 0x7973003D..) maps a blunderbuss hit to.
            static uint64_t blocks[5] = {0xa58c76da9ull, 0x8c87b0afbull, 0x8c87b10beull, 0xc449c76f7ull, 0}; static int nb = -1;
            if (nb < 0) { char hb[32]; GetPrivateProfileStringA("FC", "HurtBlock", "0", hb, sizeof hb, g_ini); blocks[4] = _strtoui64(hb, 0, 16); nb = blocks[4] ? 5 : 4; }
            const uint32_t ko = KitObj(KitHc(0x8099aull)); bool all = ko != 0;
            for (int i = 0; i < nb; ++i) if (!KitObj(KitHc(blocks[i]))) { if (i == 4) Log("kit: hurt block %llX not loaded", (unsigned long long)blocks[i]); all = false; }
            if (all) {
                const uint16_t n0 = RdOr<uint16_t>(ko + 0x16, 0);
                for (int i = 0; i < nb; ++i) { const uint64_t id = blocks[i]; uint32_t hc = KitHc(id); __try { ((void(__thiscall*)(uint32_t, uint32_t*))0x004914D0)(ko, &hc); } __except (1) { Log("kit: push %llX EXCEPTION", (unsigned long long)id); } }
                Log("kit: blunderbuss action blocks added to ActionKit %08X (%u -> %u)", ko, n0, RdOr<uint16_t>(ko + 0x16, 0)); s_kst = 2;
            } else if (s_kn > 30 * 120) { Log("kit: blocks not loaded after 120 s - giving up"); s_kst = 2; }
        }
    }
    // [FC] WheelIcon=1: once per world entry (+6 s), give the live wheel's empty value-20 item a Black Flag icon (FcWheel n=2, E57).
    static int s_wi = -1; static bool s_wiDone = false; static DWORD s_wiRe = 0;
    if (s_wi < 0) s_wi = GetPrivateProfileIntA("FC", "WheelIcon", 0, g_ini);
    if (!s_worldAt) s_wiDone = false;
    else if (s_wi && !s_wiDone && GetTickCount() - s_worldAt > 6000) { s_wiDone = true; Request(Op::FcWheel, 0, 2); if (g_equipVal == 20) s_wiRe = GetTickCount(); }
    // R2: the gadget box keeps the blank icon it drew at load while the blunderbuss stays selected; E57: a switch away and
    // back redraws it. Only when the game's own load-time selection (sub_13AB140 value 20) is the blunderbuss.
    if (s_wiRe && GetTickCount() - s_wiRe > 500) {
        static int s_step = 0;
        if (s_step == 0) { s_step = 1; Request(Op::Equip, 1); Log("wheel: blunderbuss was selected at load - reselecting it to redraw the icon"); }
        else if (GetTickCount() - s_wiRe > 1300) { Request(Op::Equip, 20); s_wiRe = 0; s_step = 0; }
    }
    // shell count watcher (log only)
    { static uint32_t s_lastSh = 0xFFFFFFFF; const uint32_t c = s_worldAt ? ShellCont() : 0; const uint32_t v = c ? RdOr<uint32_t>(c + 0xC, 0) : 0xFFFFFFFF;
      if (v != s_lastSh) { if (s_lastSh != 0xFFFFFFFF && v != 0xFFFFFFFF) Log("shells: %u -> %u", s_lastSh, v); s_lastSh = v; } }
    // [FC] GiveGun=<item id>: once per world entry (+8 s) hand Edward the blunderbuss if his inventory has none (FcGive route),
    // and make the shell pouch (container category 77, AddContainer) if missing; StartShells = shells put in an EMPTY pouch.
    static uint64_t s_gg = ~0ull; static int s_ss = -1; static bool s_ggDone = false;
    if (s_gg == ~0ull) { char b[32]; GetPrivateProfileStringA("FC", "GiveGun", "0", b, sizeof b, g_ini); s_gg = _strtoui64(b, 0, 16); s_ss = GetPrivateProfileIntA("FC", "StartShells", 0, g_ini); }
    if (!s_worldAt) s_ggDone = false;
    else if (s_gg && !s_ggDone && GetTickCount() - s_worldAt > 8000) {
        s_ggDone = true;
        const uint32_t hh = PlayerHuman(); const bool had = OwnsItem(s_gg) || (hh && EquippedItemOfType(hh, 33) == s_gg);   // R1: OwnsItem alone missed it
        if (!had) Request(Op::FcGive, s_gg, 1);
        uint32_t c = ShellCont();
        if (!c) { AddContainer(77, false); c = ShellCont(); }
        const uint32_t n0 = c ? RdOr<uint32_t>(c + 0xC, 0) : 0;
        if (c && !n0 && s_ss > 0) { __try { *(uint32_t*)(c + 0xC) = (uint32_t)s_ss; } __except (1) {} }
        Log("give: blunderbuss %s; shell pouch %08X, shells %u -> %u", had ? "already owned" : "given", c, n0, c ? RdOr<uint32_t>(c + 0xC, 0) : 0);
    }
    if (s_bone == 0xFFFFFFFF) { char b[32]; GetPrivateProfileStringA("FC", "SlotBone", "0", b, sizeof b, g_ini); s_bone = strtoul(b, 0, 16); }
    if (s_bone && (++s_n % 30) == 0) {
        const uint32_t h = PlayerHuman();
        if (h && RdOr<uint32_t>(h + 0x208 + 20 * 36 + 8, 1) == 0 && SkelOf(h)) {
            const bool ok = AddSlotBone(h, 36, 0xCD3BF5DF) || AddSlotBone(h, 36, s_bone);
            Log("slot 36 of human %08X had no room: bone added %s", h, ok ? "ok" : "FAIL"); LogSlot(h, 36);
        }
    }
    if (!g_a.st && g_qn) {
        g_a = {}; g_a.id = g_q[0];
        for (int i = 1; i < g_qn; ++i) g_q[i - 1] = g_q[i];
        --g_qn;
        g_a.h = HolderOf(g_a.id);
        if (!g_a.h) { Log("addon %llX: no dlc_10 holder - skipped", (unsigned long long)g_a.id); return; }
        if (RdOr<uint8_t>(g_a.h + 0x18, 0)) { Log("addon %llX: holder %08X already active", (unsigned long long)g_a.id, g_a.h); return; }
        const bool ok = Call(kHolderLoad, g_a.h);
        Log("addon %llX: holder %08X cls %08X mode %u: load request %s", (unsigned long long)g_a.id, g_a.h, RdOr<uint32_t>(g_a.h + 8, 0),
            RdOr<uint32_t>(g_a.h + 0x10, 0), ok ? "sent" : "EXCEPTION");
        g_a.st = ok ? 1 : 0;
        return;
    }
    if (g_a.st == 1) {
        const uint32_t obj = HcObj(RdOr<uint32_t>(g_a.h + 0xC, 0));
        ++g_a.ticks;
        if (!obj) { if (g_a.ticks % 60 == 0) Log("addon %llX: not loaded yet (%d ticks)", (unsigned long long)g_a.id, g_a.ticks); if (g_a.ticks > 30 * 60) { Log("addon %llX: never loaded - FAIL", (unsigned long long)g_a.id); g_a.st = 0; } return; }
        Log("addon %llX: loaded %08X vt %08X after %d ticks", (unsigned long long)g_a.id, obj, RdOr<uint32_t>(obj, 0), g_a.ticks);
        const bool p = Call(kHolderPrep, g_a.h);
        const bool a = p && Call(kHolderApply, g_a.h);
        Log("addon %llX: prepare %s, apply %s, active %u", (unsigned long long)g_a.id, p ? "ok" : "EXCEPTION", a ? "ok" : (p ? "EXCEPTION" : "skipped"), RdOr<uint8_t>(g_a.h + 0x18, 0));
        g_a.st = 0;
    }
}
}  // namespace aw
