// AC4Combat compiled as-is (only its DllMain is renamed) + the combat panel (F3 by default).
// The panel lives in this unit so it can read/write AC4Combat's own `g_cfg` directly: every change applies
// live (the hooks read g_cfg on each call, the 500 ms loop re-applies FightSettings / kill-streak mode),
// and Save writes plugins\AC4Combat.ini (the mod's hot reload then re-reads the same values).
// ImGui is included before the combat source so the combat macros (ON, DLOG) cannot touch ImGui's headers.
#include "../third_party/imgui/imgui.h"
#include "ac4mods_host.h"
#define DllMain AC4Combat_DllMain
#include "../combat/ac4combat.cpp"
#undef DllMain
#include <string>
#include <vector>
#include <math.h>
#include <stdarg.h>

// ---------------------------------------------------------------- panel state
static volatile bool g_cShown = false;
static bool g_cHosted = false;   // drawing inside the Community Patches window (Insert > AC4 Mods > Combat)
static int g_cKey = -1;
static Cfg g_cSaved, g_cDef;
static bool g_cInit = false;
static char g_cNote[160] = ""; static DWORD g_cNoteAt = 0;

static Cfg CfgNow() { Cfg c; memcpy(&c, (const void*)&g_cfg, sizeof c); return c; }
static void CfgSet(const Cfg& c) { memcpy((void*)&g_cfg, &c, sizeof c); }
static void CNote(const char* fmt, ...) {
    va_list a; va_start(a, fmt); vsprintf_s(g_cNote, fmt, a); va_end(a);
    g_cNoteAt = GetTickCount(); Log("[panel] %s", g_cNote);
}

int MainCombat_Key() {
    if (g_cKey < 0) {   // plugins\AC4Main.ini [Combat] PanelKey (virtual-key code), default F3 (F9 = Community Patches noclip)
        char p[MAX_PATH]; strcpy_s(p, g_ini); char* s = strrchr(p, '\\'); if (s) s[1] = 0;
        strcat_s(p, "AC4Main.ini");
        g_cKey = GetPrivateProfileIntA("Combat", "PanelKey", VK_F3, p);
    }
    return g_cKey;
}
extern bool g_combatLoaded;
bool MainCombat_Shown() { return g_combatLoaded && g_cShown && !AC4Mods_Hosted(); }   // with Community Patches: its window, no F3
void MainCombat_Toggle() { if (!g_combatLoaded) return; g_cShown = !g_cShown; Log("[panel] combat panel %s", g_cShown ? "open" : "closed"); }

// ---------------------------------------------------------------- ini writer that keeps the comments
// Replaces the value of `key` in `[sec]`, keeping the inline comment and its column. Missing keys are appended
// to their section (or a new section). The whole file is written once, so the mod's hot reload fires once.
struct IniDoc {
    std::vector<std::string> lines;
    bool Load(const char* path) {
        FILE* f = nullptr; if (fopen_s(&f, path, "rb") || !f) return false;
        std::string all; char b[4096]; size_t n;
        while ((n = fread(b, 1, sizeof b, f)) > 0) all.append(b, n);
        fclose(f);
        size_t i = 0;
        while (i < all.size()) {
            size_t e = all.find('\n', i); if (e == std::string::npos) e = all.size();
            std::string l = all.substr(i, e - i); if (!l.empty() && l.back() == '\r') l.pop_back();
            lines.push_back(l); i = e + 1;
        }
        return true;
    }
    bool Save(const char* path) {
        FILE* f = nullptr; if (fopen_s(&f, path, "wb") || !f) return false;
        for (auto& l : lines) { fputs(l.c_str(), f); fputs("\r\n", f); }
        fclose(f); return true;
    }
    static std::string Trim(const std::string& s) {
        size_t a = s.find_first_not_of(" \t"), b = s.find_last_not_of(" \t");
        return a == std::string::npos ? std::string() : s.substr(a, b - a + 1);
    }
    void Put(const char* sec, const char* key, const std::string& val) {
        std::string want = std::string("[") + sec + "]";
        int secLine = -1, lastInSec = -1;
        for (int i = 0; i < (int)lines.size(); i++) {
            std::string t = Trim(lines[i]);
            if (!t.empty() && t[0] == '[') { if (secLine >= 0) break; if (!_stricmp(t.c_str(), want.c_str())) { secLine = i; lastInSec = i; } continue; }
            if (secLine < 0) continue;
            if (!t.empty() && t[0] != ';') lastInSec = i;
            size_t eq = t.find('=');
            if (eq == std::string::npos || t[0] == ';') continue;
            if (_stricmp(Trim(t.substr(0, eq)).c_str(), key)) continue;
            std::string& l = lines[i];
            size_t leq = l.find('='), sc = l.find(';', leq);
            std::string out = l.substr(0, leq + 1) + val;
            if (sc != std::string::npos) {
                size_t col = sc; // keep the comment column when the new value fits
                if (out.size() + 1 > col) col = out.size() + 1;
                out.append(col - out.size(), ' ');
                out += l.substr(sc);
            }
            l = out; return;
        }
        std::string add = std::string(key) + "=" + val;
        if (secLine < 0) { lines.push_back(""); lines.push_back(want); lines.push_back(add); }
        else lines.insert(lines.begin() + lastInSec + 1, add);
    }
};
static std::string FStr(float v) { char b[32]; sprintf_s(b, "%.2f", v); return b; }
static std::string IStr(int v) { char b[32]; sprintf_s(b, "%d", v); return b; }

// [Finishers] ExtraStates: a comma separated list of fight state ids. AC4Combat reads it from the ini on each hot reload
// (LoadLearned), not into Cfg, so the panel keeps it here; it takes effect when saved.
static char g_extraStates[256] = "", g_extraSaved[256] = "";
static void ExtraFrom(const char* path, char* out, size_t n) {   // value only: the inline comment is cut like the mod does
    char b[256]; GetPrivateProfileStringA("Finishers", "ExtraStates", "\x01", b, sizeof b, path);
    if (b[0] == 1 && !b[1]) return;   // key missing: keep the current value
    if (char* sc = strchr(b, ';')) *sc = 0;
    size_t e = strlen(b); while (e && (b[e - 1] == ' ' || b[e - 1] == '\t')) b[--e] = 0;
    strncpy_s(out, n, b, _TRUNCATE);
}
static bool ExtraValid(const char* s) {   // digits, commas, spaces; every number 1..699 (the mod ignores anything else)
    char b[256]; strncpy_s(b, s, _TRUNCATE);
    for (const char* q = b; *q; q++) if (!strchr("0123456789, ", *q)) return false;
    char* ctx = nullptr; for (char* t = strtok_s(b, " ,", &ctx); t; t = strtok_s(nullptr, " ,", &ctx)) { int v = atoi(t); if (v <= 0 || v >= 700) return false; }
    return true;
}
static bool SaveCfgTo(const Cfg& c, const char* path) {
    IniDoc d; d.Load(path);
    d.Put("General", "Enabled", IStr(c.Enabled));
    d.Put("General", "LogDamage", IStr(c.LogDamage));
    d.Put("General", "LogLines", IStr(c.LogLines));
    d.Put("General", "LogStates", IStr(c.LogStates));
    d.Put("Lethal", "Enabled", IStr(c.Lethal));
    d.Put("Lethal", "PlayerDamageMult", FStr(c.PlayerDamageMult));
    d.Put("Lethal", "NPCDamageMult", FStr(c.NPCDamageMult));
    d.Put("Lethal", "RangedDamageMult", FStr(c.RangedDamageMult));
    d.Put("Lethal", "NoPlayerRegen", IStr(c.NoPlayerRegen));
    d.Put("Aggression", "Enabled", IStr(c.Aggro));
    d.Put("Aggression", "AttackDelayScale", FStr(c.AttackDelayScale));
    d.Put("Aggression", "DecisionDelayScale", FStr(c.DecisionDelayScale));
    d.Put("Aggression", "TotalMaxFighters", IStr(c.TotalMaxFighters));
    d.Put("Aggression", "MaxFightersPlayerInner", IStr(c.MaxFightersPlayerInner));
    d.Put("Aggression", "MaxFightersNPCInner", IStr(c.MaxFightersNPCInner));
    d.Put("Aggression", "NPCCombos", IStr(c.NPCCombos));
    d.Put("Parry", "Enabled", IStr(c.Parry));
    d.Put("Parry", "Window", FStr(c.ParryWindow));
    d.Put("Parry", "LogOnly", IStr(c.ParryLogOnly));
    d.Put("Parry", "MissLockout", FStr(c.ParryMissLockout));
    d.Put("Parry", "RangedWindow", FStr(c.RangedWindow));
    d.Put("Block", "Disable", IStr(c.BlockDisable));
    d.Put("GuardBreak", "Enabled", IStr(c.GuardBreak));
    d.Put("GuardBreak", "Speed", FStr(c.GuardBreakSpeed));
    d.Put("GuardBreak", "CounterBreakSpeed", FStr(c.CounterBreakSpeed));   // raw: 0 = same as Speed
    d.Put("GuardBreak", "UseCounterAnim", IStr(c.UseCounterAnim));
    d.Put("GuardBreak", "CounterAnimState", IStr(c.CounterAnimState));
    d.Put("Finishers", "Enabled", IStr(c.Finishers));
    d.Put("Finishers", "Speed", FStr(c.FinisherSpeed));
    d.Put("Finishers", "SyncVictim", IStr(c.FinisherSyncVictim));
    d.Put("Finishers", "ExtraStates", g_extraStates);   // text, not in Cfg: the mod reads it on every hot reload
    d.Put("GuardDefense", "Enabled", IStr(c.GuardDefense));
    d.Put("GuardDefense", "DefenselessScale", FStr(c.DefenselessScale));
    d.Put("GuardDefense", "LateComboBlock", IStr(c.LateComboBlock));
    d.Put("GuardDefense", "BlockChance", FStr(c.BlockChance));
    d.Put("GuardDefense", "BlockEarlier", IStr(c.BlockEarlier));
    d.Put("ChainKills", "Disable", IStr(c.NoChainKills));
    d.Put("DoubleCounters", "Enabled", IStr(c.DoubleCounters));
    d.Put("DoubleCounters", "InitialEvery", IStr(c.DCInitialEvery));
    d.Put("DoubleCounters", "Every", IStr(c.DCEvery));
    d.Put("SlowMo", "Disable", IStr(c.NoSlowMo));
    d.Put("SlowMo", "DisableKillCam", IStr(c.NoKillCam));
    return d.Save(path);
}
static bool SaveCfgToIni(const Cfg& c) { return SaveCfgTo(c, g_ini); }
// [GuardBreak] CounterBreakSpeed: AC4Combat's LoadCfg turns 0 ("same as Speed") into the Speed value, so the live g_cfg
// never holds the 0. The panel keeps the ini/preset choice here and writes it back raw.
static float g_cbRaw = 0.0f, g_cbSavedRaw = 0.0f;
static float CbClamp(float v) { return v < 0.25f ? 0.25f : v > 4.0f ? 4.0f : v; }
static void CbResolve(Cfg& c) { c.CounterBreakSpeed = g_cbRaw > 0.0f ? CbClamp(g_cbRaw) : c.GuardBreakSpeed; }
static Cfg WithRaw(Cfg c) { c.CounterBreakSpeed = g_cbRaw; return c; }
static float CbRawFromIni() { char b[64]; GetPrivateProfileStringA("GuardBreak", "CounterBreakSpeed", "0", b, sizeof b, g_ini); float v = (float)atof(b); return v > 0 ? v : 0.0f; }

// ---------------------------------------------------------------- combat presets: plugins\presets\combat\<name>.ini
// Same keys as AC4Combat.ini. Loading applies live (not saved until Save); keys a preset leaves out keep their value.
static void RdI(const char* path, const char* sec, const char* key, int* v) {
    char b[32]; GetPrivateProfileStringA(sec, key, "", b, sizeof b, path); if (b[0]) *v = atoi(b);
}
static void RdF(const char* path, const char* sec, const char* key, float* v) {
    char b[64]; GetPrivateProfileStringA(sec, key, "", b, sizeof b, path); if (b[0]) *v = (float)atof(b);
}
static Cfg ReadCfgFrom(const char* path, Cfg c) {
    RdI(path, "General", "Enabled", &c.Enabled); RdI(path, "General", "LogDamage", &c.LogDamage); RdI(path, "General", "LogLines", &c.LogLines);
    RdI(path, "Lethal", "Enabled", &c.Lethal); RdF(path, "Lethal", "PlayerDamageMult", &c.PlayerDamageMult);
    RdF(path, "Lethal", "NPCDamageMult", &c.NPCDamageMult); RdF(path, "Lethal", "RangedDamageMult", &c.RangedDamageMult);
    RdI(path, "Lethal", "NoPlayerRegen", &c.NoPlayerRegen);
    RdI(path, "Aggression", "Enabled", &c.Aggro); RdF(path, "Aggression", "AttackDelayScale", &c.AttackDelayScale);
    RdF(path, "Aggression", "DecisionDelayScale", &c.DecisionDelayScale); RdI(path, "Aggression", "TotalMaxFighters", &c.TotalMaxFighters);
    RdI(path, "Aggression", "MaxFightersPlayerInner", &c.MaxFightersPlayerInner); RdI(path, "Aggression", "MaxFightersNPCInner", &c.MaxFightersNPCInner);
    RdI(path, "Aggression", "NPCCombos", &c.NPCCombos);
    RdI(path, "Parry", "Enabled", &c.Parry); RdF(path, "Parry", "Window", &c.ParryWindow); RdI(path, "Parry", "LogOnly", &c.ParryLogOnly);
    RdF(path, "Parry", "MissLockout", &c.ParryMissLockout); RdF(path, "Parry", "RangedWindow", &c.RangedWindow);
    if (c.RangedWindow < 0.05f) c.RangedWindow = 0.05f; if (c.RangedWindow > 1.0f) c.RangedWindow = 1.0f;
    RdI(path, "Finishers", "Enabled", &c.Finishers); RdF(path, "Finishers", "Speed", &c.FinisherSpeed); RdI(path, "Finishers", "SyncVictim", &c.FinisherSyncVictim);
    if (c.FinisherSpeed < 0.25f) c.FinisherSpeed = 0.25f; if (c.FinisherSpeed > 4.0f) c.FinisherSpeed = 4.0f;
    RdI(path, "GuardDefense", "Enabled", &c.GuardDefense); RdF(path, "GuardDefense", "DefenselessScale", &c.DefenselessScale);
    if (c.DefenselessScale < 0.0f) c.DefenselessScale = 0.0f; if (c.DefenselessScale > 4.0f) c.DefenselessScale = 4.0f;
    RdI(path, "GuardDefense", "LateComboBlock", &c.LateComboBlock); RdF(path, "GuardDefense", "BlockChance", &c.BlockChance); RdI(path, "GuardDefense", "BlockEarlier", &c.BlockEarlier);
    if (c.BlockChance < 0.0f) c.BlockChance = 0.0f; if (c.BlockChance > 1.0f) c.BlockChance = 1.0f;
    if (c.BlockEarlier < 0) c.BlockEarlier = 0; if (c.BlockEarlier > 8) c.BlockEarlier = 8;
    RdI(path, "General", "LogStates", &c.LogStates);
    RdI(path, "Block", "Disable", &c.BlockDisable);
    RdI(path, "GuardBreak", "Enabled", &c.GuardBreak); RdF(path, "GuardBreak", "Speed", &c.GuardBreakSpeed);
    RdF(path, "GuardBreak", "CounterBreakSpeed", &c.CounterBreakSpeed);   // raw (0 = same as Speed); callers resolve
    RdI(path, "GuardBreak", "UseCounterAnim", &c.UseCounterAnim); RdI(path, "GuardBreak", "CounterAnimState", &c.CounterAnimState);
    if (c.CounterAnimState != 285 && c.CounterAnimState != 297) c.CounterAnimState = 297;
    if (c.GuardBreakSpeed < 0.25f) c.GuardBreakSpeed = 0.25f; if (c.GuardBreakSpeed > 4.0f) c.GuardBreakSpeed = 4.0f;
    RdI(path, "ChainKills", "Disable", &c.NoChainKills);
    RdI(path, "DoubleCounters", "Enabled", &c.DoubleCounters); RdI(path, "DoubleCounters", "InitialEvery", &c.DCInitialEvery);
    RdI(path, "DoubleCounters", "Every", &c.DCEvery);
    RdI(path, "SlowMo", "Disable", &c.NoSlowMo); RdI(path, "SlowMo", "DisableKillCam", &c.NoKillCam);
    return c;
}
static char g_cpNames[64][64]; static int g_cpN = 0, g_cpSel = -1; static char g_cpNew[64] = ""; static char g_cpDesc[160] = "";
static void CPresetDir(char* out) { strcpy_s(out, MAX_PATH, g_ini); char* s = strrchr(out, '\\'); if (s) s[1] = 0; strcat_s(out, MAX_PATH, "presets\\combat"); }
static void CPresetPath(const char* name, char* out) { char d[MAX_PATH]; CPresetDir(d); sprintf_s(out, MAX_PATH, "%s\\%s.ini", d, name); }
static void CPresetDescRead() {
    g_cpDesc[0] = 0; if (g_cpSel < 0 || g_cpSel >= g_cpN) return;
    char p[MAX_PATH]; CPresetPath(g_cpNames[g_cpSel], p);
    GetPrivateProfileStringA("Preset", "Description", "", g_cpDesc, sizeof g_cpDesc, p);
}
static void CScanPresets() {
    char d[MAX_PATH], pat[MAX_PATH]; CPresetDir(d); sprintf_s(pat, "%s\\*.ini", d);
    g_cpN = 0; WIN32_FIND_DATAA fd; HANDLE h = FindFirstFileA(pat, &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do { if (g_cpN < 64 && !(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) { strncpy_s(g_cpNames[g_cpN], fd.cFileName, _TRUNCATE); char* e = strrchr(g_cpNames[g_cpN], '.'); if (e) *e = 0; g_cpN++; } } while (FindNextFileA(h, &fd));
    FindClose(h);
}

// ---------------------------------------------------------------- widgets
static void CTip(const char* t) { if (t && ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort)) ImGui::SetTooltip("%s", t); }
static const ImVec4 kChanged(1.0f, 0.85f, 0.4f, 1);
static bool Check(const char* label, int* v, int def, const char* tip) {
    bool b = *v != 0, ch = *v != def;
    if (ch) ImGui::PushStyleColor(ImGuiCol_Text, kChanged);
    bool r = ImGui::Checkbox(label, &b);
    if (ch) ImGui::PopStyleColor();
    CTip(tip);
    if (r) *v = b ? 1 : 0;
    return r;
}
static bool SlideF(const char* label, float* v, float lo, float hi, const char* fmt, float def, const char* tip) {
    ImGui::PushID(label);
    bool isDef = fabsf(*v - def) < 1e-4f, r = false;
    ImGui::BeginDisabled(isDef);
    if (ImGui::SmallButton("R")) { *v = def; r = true; }
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (!isDef) ImGui::PushStyleColor(ImGuiCol_Text, kChanged);
    r |= ImGui::SliderFloat(label, v, lo, hi, fmt, ImGuiSliderFlags_AlwaysClamp);
    if (!isDef) ImGui::PopStyleColor();
    if (ImGui::IsItemHovered() && ImGui::IsMouseClicked(ImGuiMouseButton_Right)) { *v = def; r = true; }
    if (tip && ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort)) ImGui::SetTooltip("%s\nR or right-click: default (%.2f) | Ctrl+click: type a value", tip, def);
    ImGui::PopID();
    return r;
}
static bool SlideI(const char* label, int* v, int lo, int hi, const char* fmt, int def, const char* tip) {
    ImGui::PushID(label);
    bool isDef = *v == def, r = false;
    ImGui::BeginDisabled(isDef);
    if (ImGui::SmallButton("R")) { *v = def; r = true; }
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (!isDef) ImGui::PushStyleColor(ImGuiCol_Text, kChanged);
    r |= ImGui::SliderInt(label, v, lo, hi, fmt, ImGuiSliderFlags_AlwaysClamp);
    if (!isDef) ImGui::PopStyleColor();
    if (ImGui::IsItemHovered() && ImGui::IsMouseClicked(ImGuiMouseButton_Right)) { *v = def; r = true; }
    if (tip && ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort)) ImGui::SetTooltip("%s\nR or right-click: default (%d) | Ctrl+click: type a value", tip, def);
    ImGui::PopID();
    return r;
}

// Defaults = the values AC4Combat's LoadCfg uses when a key is missing (read from an empty path).
static Cfg DefaultCfg() {
    Cfg c;
    c.Enabled = 1; c.LogDamage = 1; c.LogLines = 400;
    c.Lethal = 1; c.PlayerDamageMult = 3.0f; c.NPCDamageMult = 3.0f; c.RangedDamageMult = 2.0f; c.NoPlayerRegen = 1;
    c.Aggro = 1; c.AttackDelayScale = 0.4f; c.DecisionDelayScale = 0.5f;
    c.TotalMaxFighters = 0; c.MaxFightersPlayerInner = 0; c.MaxFightersNPCInner = 0; c.NPCCombos = -1;
    c.NoChainKills = 1; c.DoubleCounters = 1; c.DCInitialEvery = 0; c.DCEvery = 0;
    c.Parry = 1; c.ParryWindow = 0.30f; c.ParryLogOnly = 0;
    c.BlockDisable = 1; c.GuardBreak = 1; c.GuardBreakSpeed = 1.15f;
    c.NoSlowMo = 1; c.NoKillCam = 1;
    c.ParryMissLockout = 0.5f; c.Finishers = 1; c.FinisherSpeed = 1.15f; c.FinisherSyncVictim = 1;
    c.GuardDefense = 1; c.DefenselessScale = 0.5f; c.LogStates = 1;
    c.LateComboBlock = 1; c.BlockChance = 0.75f; c.BlockEarlier = 0;
    c.UseCounterAnim = 1; c.CounterAnimState = 297; c.RangedWindow = 0.35f;
    return c;
}

// ---------------------------------------------------------------- the panel (called from the overlay's frame)
void MainCombat_Panel() {
    if (!g_cInit) { g_cSaved = CfgNow(); g_cDef = DefaultCfg(); g_cbRaw = g_cbSavedRaw = CbRawFromIni(); ExtraFrom(g_ini, g_extraStates, sizeof g_extraStates); strcpy_s(g_extraSaved, g_extraStates); g_cInit = true; CScanPresets(); }
    Cfg c = CfgNow(), c0 = c;
    const Cfg& D = g_cDef;
    const bool dirty = memcmp(&c, &g_cSaved, sizeof c) != 0 || g_cbRaw != g_cbSavedRaw || strcmp(g_extraStates, g_extraSaved) != 0;

    ImGuiIO& io = ImGui::GetIO();
    char kn[16]; const int vk = MainCombat_Key(); if (vk >= VK_F1 && vk <= VK_F24) sprintf_s(kn, "F%d", vk - VK_F1 + 1); else sprintf_s(kn, "key 0x%X", vk);
    char title[96]; sprintf_s(title, "AC4 Combat%s  (%s closes)###ac4combat", dirty ? "  *unsaved*" : "", kn);
    if (g_cHosted) ImGui::BeginChild("##ac4combat", ImVec2(0, 0), ImGuiChildFlags_None, ImGuiWindowFlags_MenuBar);
    else {
        ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x - 30, 30), ImGuiCond_FirstUseEver, ImVec2(1, 0));
        ImGui::SetNextWindowSize(ImVec2(520, 0), ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowBgAlpha(0.92f);
        ImGui::Begin(title, nullptr, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_MenuBar);
    }

    bool save = false;
    if (ImGui::BeginMenuBar()) {
        if (ImGui::MenuItem("Save")) save = true;
        if (ImGui::MenuItem("Revert", nullptr, false, dirty)) { CfgSet(g_cSaved); c = c0 = g_cSaved; g_cbRaw = g_cbSavedRaw; strcpy_s(g_extraStates, g_extraSaved); CNote("Reverted to the saved settings"); }
        if (ImGui::BeginMenu("Reset")) {
            if (ImGui::MenuItem("Everything to the mod defaults")) { c = D; g_cbRaw = 0.0f; g_extraStates[0] = 0; CNote("Mod defaults (not saved yet)"); }
            if (ImGui::MenuItem("Vanilla combat (mod off)")) { c.Enabled = 0; CNote("Mod off: vanilla combat (not saved yet)"); }
            ImGui::EndMenu();
        }
        if (g_cHosted && dirty) ImGui::TextColored(ImVec4(1.0f, 0.8f, 0.3f, 1), "*unsaved*");
        ImGui::EndMenuBar();
    }
    ImGui::TextDisabled("Changes apply live. Save keeps them for the next launch (plugins\\AC4Combat.ini).");
    if (ImGui::CollapsingHeader("Presets")) {
        ImGui::SetNextItemWidth(260);
        if (ImGui::BeginCombo("##cpreset", g_cpSel >= 0 && g_cpSel < g_cpN ? g_cpNames[g_cpSel] : "(choose a preset)")) {
            for (int i = 0; i < g_cpN; i++) if (ImGui::Selectable(g_cpNames[i], i == g_cpSel)) { g_cpSel = i; CPresetDescRead(); }
            ImGui::EndCombo();
        }
        const bool sel = g_cpSel >= 0 && g_cpSel < g_cpN;
        ImGui::SameLine(); ImGui::BeginDisabled(!sel);
        if (ImGui::Button("Load##cp")) { char p[MAX_PATH]; CPresetPath(g_cpNames[g_cpSel], p); { Cfg keep = c; c.CounterBreakSpeed = g_cbRaw; c = ReadCfgFrom(p, c); g_cbRaw = c.CounterBreakSpeed > 0 ? c.CounterBreakSpeed : 0.0f; c.CounterBreakSpeed = keep.CounterBreakSpeed; } ExtraFrom(p, g_extraStates, sizeof g_extraStates); CNote("Loaded combat preset %s (applied live, not saved yet)", g_cpNames[g_cpSel]); }
        ImGui::SameLine();
        if (ImGui::Button("Overwrite##cp")) { char p[MAX_PATH]; CPresetPath(g_cpNames[g_cpSel], p); SaveCfgTo(WithRaw(c), p); CNote("Combat preset %s updated", g_cpNames[g_cpSel]); }
        ImGui::EndDisabled();
        if (sel && g_cpDesc[0]) ImGui::TextWrapped("%s", g_cpDesc);
        ImGui::SetNextItemWidth(260); ImGui::InputTextWithHint("##cpnew", "new preset name", g_cpNew, sizeof g_cpNew);
        ImGui::SameLine(); ImGui::BeginDisabled(!g_cpNew[0]);
        if (ImGui::Button("Save current as preset##cp")) {
            for (char* q = g_cpNew; *q; q++) if (strchr("\\/:*?\"<>|", *q)) *q = '_';
            char d[MAX_PATH]; CPresetDir(d); CreateDirectoryA(d, nullptr);
            char p[MAX_PATH]; CPresetPath(g_cpNew, p);
            if (GetFileAttributesA(p) != INVALID_FILE_ATTRIBUTES) CNote("A preset named %s already exists: pick it and use Overwrite", g_cpNew);
            else { SaveCfgTo(WithRaw(c), p); CNote("Saved combat preset %s", g_cpNew); CScanPresets();
                   for (int i = 0; i < g_cpN; i++) if (!_stricmp(g_cpNames[i], g_cpNew)) { g_cpSel = i; CPresetDescRead(); }
                   g_cpNew[0] = 0; }
        }
        ImGui::EndDisabled();
        ImGui::TextDisabled("Files in plugins\\presets\\combat\\ - share them by copying.");
    }

    Check("Combat mod enabled", &c.Enabled, D.Enabled, "Off = every hook passes through and FightSettings go back to the game's values");
    ImGui::BeginDisabled(!c.Enabled);

    if (ImGui::CollapsingHeader("Lethal damage", ImGuiTreeNodeFlags_DefaultOpen)) {
        Check("Enabled##lethal", &c.Lethal, D.Lethal, nullptr);
        ImGui::BeginDisabled(!c.Lethal);
        SlideF("Damage to player", &c.PlayerDamageMult, 0.1f, 10.0f, "x%.2f", D.PlayerDamageMult, "Damage the player takes (melee + ranged). 1.0 = vanilla");
        SlideF("Damage to NPCs", &c.NPCDamageMult, 0.1f, 10.0f, "x%.2f", D.NPCDamageMult, "Damage NPCs take from anyone. 1.0 = vanilla");
        SlideF("Ranged extra", &c.RangedDamageMult, 0.1f, 5.0f, "x%.2f", D.RangedDamageMult, "Extra factor on top for ranged hits (pistols, muskets)");
        Check("No player health regen", &c.NoPlayerRegen, D.NoPlayerRegen, "Blocks partial health increases (full refills still allowed)");
        ImGui::EndDisabled();
    }
    if (ImGui::CollapsingHeader("Enemy aggression", ImGuiTreeNodeFlags_DefaultOpen)) {
        Check("Enabled##aggro", &c.Aggro, D.Aggro, nullptr);
        ImGui::BeginDisabled(!c.Aggro);
        SlideF("Attack delay", &c.AttackDelayScale, 0.05f, 2.0f, "x%.2f", D.AttackDelayScale, "Multiplies the wait before the next attack (0.4 = 2.5x more often). 1.0 = vanilla");
        SlideF("Decision delay", &c.DecisionDelayScale, 0.05f, 2.0f, "x%.2f", D.DecisionDelayScale, "Multiplies the wait before the next fight decision. 1.0 = vanilla");
        SlideI("Max fighters (total)", &c.TotalMaxFighters, 0, 20, c.TotalMaxFighters ? "%d" : "game", D.TotalMaxFighters, "Inner + outer ring cap around the player. 0 = game value");
        SlideI("Max fighters (player inner)", &c.MaxFightersPlayerInner, 0, 20, c.MaxFightersPlayerInner ? "%d" : "game", D.MaxFightersPlayerInner, "Attackers allowed in the player's inner ring. 0 = game value");
        SlideI("Max fighters (NPC inner)", &c.MaxFightersNPCInner, 0, 20, c.MaxFightersNPCInner ? "%d" : "game", D.MaxFightersNPCInner, "Attackers allowed in an NPC's inner ring. 0 = game value");
        static const char* combos[] = { "game value", "off", "on" };
        int ci = c.NPCCombos + 1; if (ci < 0 || ci > 2) ci = 0;
        ImGui::SetNextItemWidth(160);
        if (c.NPCCombos != D.NPCCombos) ImGui::PushStyleColor(ImGuiCol_Text, kChanged);
        if (ImGui::Combo("NPC combos", &ci, combos, 3)) c.NPCCombos = ci - 1;
        if (c.NPCCombos != D.NPCCombos) ImGui::PopStyleColor();
        CTip("Multi-hit NPC combos (FightSettings.EnableNPCCombos)");
        ImGui::EndDisabled();
    }
    if (ImGui::CollapsingHeader("Parry / block", ImGuiTreeNodeFlags_DefaultOpen)) {
        Check("Parry window##parry", &c.Parry, D.Parry, "A counter only works when pressed close to the enemy's hit; too early = the hit lands");
        ImGui::BeginDisabled(!c.Parry);
        SlideF("Window", &c.ParryWindow, 0.05f, 1.0f, "%.2f s", D.ParryWindow, "Seconds before impact in which the counter is accepted (vanilla = the whole wind-up)");
        Check("Log only (change nothing)", &c.ParryLogOnly, D.ParryLogOnly, "Only write parry: lines to AC4Combat.log");
        ImGui::BeginDisabled(c.ParryLogOnly != 0);
        SlideF("Ranged / event counter window", &c.RangedWindow, 0.05f, 1.0f, "%.2f s", D.RangedWindow, "Counters that come from threat events, not melee hits (e.g. shots): the counter press must be at most this old when the event arrives. Outside it the counter is refused and the missed-counter lockout starts");
        ImGui::EndDisabled();
        ImGui::EndDisabled();
        SlideF("Missed-counter lockout", &c.ParryMissLockout, 0.0f, 2.0f, c.ParryMissLockout > 0 ? "%.2f s" : "off", D.ParryMissLockout, "After a missed counter press (too early / nothing to counter) further presses do nothing for this long. 0 = off (spam allowed)");
        Check("No normal block (parry only)", &c.BlockDisable, D.BlockDisable, "Counter outside the parry window does nothing and the hit lands");
    }
    if (ImGui::CollapsingHeader("Guard break", ImGuiTreeNodeFlags_DefaultOpen)) {
        Check("Enabled##gb", &c.GuardBreak, D.GuardBreak, nullptr);
        ImGui::BeginDisabled(!c.GuardBreak);
        SlideF("Speed", &c.GuardBreakSpeed, 0.25f, 4.0f, "x%.2f", D.GuardBreakSpeed, "Playback rate of the player's guard break move. 1.0 = vanilla");
        SlideF("After-counter break speed", &g_cbRaw, 0.0f, 4.0f, g_cbRaw > 0 ? "x%.2f" : "same as guard break speed", 0.0f, "The follow-up moves after a counter that are not the kill. 0 = same as Speed above");
        if (g_cbRaw > 0 && g_cbRaw < 0.25f) g_cbRaw = 0.25f;
        Check("Use the counter's break animation", &c.UseCounterAnim, D.UseCounterAnim, "Experimental. The normal guard break strike plays the after-counter break animation instead. It is learned the first time you do counter + break defence (saved in AC4Combat.learned.ini); until then the normal strike plays. The guard's reaction is unchanged");
        ImGui::BeginDisabled(!c.UseCounterAnim);
        ImGui::TextUnformatted("Copy from:"); ImGui::SameLine();
        if (ImGui::RadioButton("297 (counter + break defence)", c.CounterAnimState == 297)) c.CounterAnimState = 297;
        CTip("State 297: the counter + break defence follow-up, seen in play. Default. If nothing is learned for it yet, the mod uses 285's");
        ImGui::SameLine();
        if (ImGui::RadioButton("285 (other follow-up)", c.CounterAnimState == 285)) c.CounterAnimState = 285;
        CTip("State 285: the other counter follow-up (after 284, the guard plays along in sync). Falls back to 297's if nothing is learned for it");
        ImGui::EndDisabled();
        ImGui::EndDisabled();
    }
    if (ImGui::CollapsingHeader("Finishers", ImGuiTreeNodeFlags_DefaultOpen)) {
        Check("Enabled##fin", &c.Finishers, D.Finishers, nullptr);
        ImGui::BeginDisabled(!c.Finishers);
        SlideF("Finisher speed", &c.FinisherSpeed, 0.25f, 4.0f, "x%.2f", D.FinisherSpeed, "Playback rate of the player's counter kill. 1.0 = vanilla");
        Check("Victim plays at the same speed", &c.FinisherSyncVictim, D.FinisherSyncVictim, "The guard being counter-killed animates at the same rate, so the pair stays in sync");
        {   const bool ok = ExtraValid(g_extraStates), ch = g_extraStates[0] != 0;
            if (ch) ImGui::PushStyleColor(ImGuiCol_Text, ok ? kChanged : ImVec4(1, 0.4f, 0.4f, 1));
            ImGui::SetNextItemWidth(220);
            ImGui::InputTextWithHint("Extra finisher states", "e.g. 470,471", g_extraStates, sizeof g_extraStates, ImGuiInputTextFlags_CharsNoBlank);
            if (ch) ImGui::PopStyleColor();
            CTip("More fight state ids that get the finisher speed, comma separated (1..699). Kill states learned in play are kept in AC4Combat.learned.ini [KillStates] and need no entry here. Applies when you Save");
            if (!ok) ImGui::TextColored(ImVec4(1, 0.4f, 0.4f, 1), "Only numbers 1..699 separated by commas");
        }
        ImGui::EndDisabled();
    }
    if (ImGui::CollapsingHeader("Guard defence", ImGuiTreeNodeFlags_DefaultOpen)) {
        Check("Enabled##gdef", &c.GuardDefense, D.GuardDefense, nullptr);
        ImGui::BeginDisabled(!c.GuardDefense);
        SlideF("Defenceless time", &c.DefenselessScale, 0.0f, 4.0f, "x%.2f", D.DefenselessScale, "Guards' can't-defend time after being hit / staggered. 0.5 = they get their guard back twice as fast. 1.0 = vanilla");
        Check("Block late combo hits", &c.LateComboBlock, D.LateComboBlock, "Every guard can block the late hits of your combo, like the game's one-on-one duelists");
        ImGui::BeginDisabled(!c.LateComboBlock);
        SlideF("Block chance", &c.BlockChance, 0.0f, 1.0f, "%.2f", D.BlockChance, "Chance per hit once the rule applies (0..1)");
        SlideI("Start blocking earlier by", &c.BlockEarlier, 0, 8, c.BlockEarlier == 1 ? "%d hit" : "%d hits", D.BlockEarlier, "Hits earlier than the duelist point (combo length - 1). 0 = same point as the duelists");
        ImGui::EndDisabled();
        ImGui::EndDisabled();
    }
    if (ImGui::CollapsingHeader("Kill streaks / counters", ImGuiTreeNodeFlags_DefaultOpen)) {
        Check("No chain kills", &c.NoChainKills, D.NoChainKills, "No kill-streak chain kills (one-hit kills on the next enemy after a counter kill)");
        Check("Double counters", &c.DoubleCounters, D.DoubleCounters, "On = keep double counters (vanilla)");
        ImGui::BeginDisabled(!c.DoubleCounters);
        SlideI("First double counter after", &c.DCInitialEvery, 0, 20, c.DCInitialEvery ? "%d kills" : "game", D.DCInitialEvery, "NumKillStreaksForInitialDoubleCounter. 0 = game value");
        SlideI("Then every", &c.DCEvery, 0, 20, c.DCEvery ? "%d kills" : "game", D.DCEvery, "NumKillStreaksForDoubleCounter. 0 = game value");
        ImGui::EndDisabled();
    }
    if (ImGui::CollapsingHeader("Slow motion / camera", ImGuiTreeNodeFlags_DefaultOpen)) {
        Check("No counter / final-kill slow motion", &c.NoSlowMo, D.NoSlowMo, nullptr);
        Check("No kill cam", &c.NoKillCam, D.NoKillCam, "MinTargetsForKillCam=255 and DisableSpecialCameras=1");
    }
    ImGui::EndDisabled();
    if (ImGui::CollapsingHeader("Log / live counters")) {
        Check("Log damage lines", &c.LogDamage, D.LogDamage, "Damage / life / delay lines in AC4Combat.log");
        SlideI("Log line budget", &c.LogLines, 0, 5000, "%d", D.LogLines, "Refilled when the ini is saved");
        Check("Log player fight states", &c.LogStates, D.LogStates, "state N (player) lines in AC4Combat.log");
        ImGui::Text("damage computed %ld, scaled lookups %ld, regen blocked %ld", g_nCompute, g_nLookupScaled, g_nRegenBlocked);
        ImGui::Text("parry ok %ld / too early %ld, block denied %ld", g_nParryOk, g_nParryFail, g_nBlockDenied);
        ImGui::Text("slow-mo blocked %ld, streak blocked %ld / allowed %ld, guard breaks %ld", g_nSlowBlocked, g_nStreakBlocked, g_nStreakAllowed, g_nGB);
    }

    CbResolve(c);   // after every edit: 0 follows the guard break speed
    if (memcmp(&c, &c0, sizeof c)) CfgSet(c);
    if (save) {
        Cfg s = CfgNow();
        if (!ExtraValid(g_extraStates)) CNote("Not saved: Extra finisher states must be numbers 1..699 separated by commas");
        else if (SaveCfgToIni(WithRaw(s))) { g_cSaved = s; g_cbSavedRaw = g_cbRaw; strcpy_s(g_extraSaved, g_extraStates); CNote("Saved to AC4Combat.ini"); }
        else CNote("Could not write %s", g_ini);
    }
    if (g_cNote[0] && GetTickCount() - g_cNoteAt < 4000) { ImGui::Separator(); ImGui::TextColored(ImVec4(0.5f, 1, 0.6f, 1), "%s", g_cNote); }
    if (g_cHosted) ImGui::EndChild(); else ImGui::End();
}
bool MainCombat_HostPanel(const AC4ModsUi* ui) {
    return AC4Mods_InHost(ui, [] { g_cHosted = true; MainCombat_Panel(); g_cHosted = false; });
}
