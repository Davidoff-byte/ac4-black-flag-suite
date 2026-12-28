// AC4LivingCaribbean N29 - see native_war.h. Once per played second War::Second; its requests become the objective line, the sea marker, a fleet fight, the purse,
// messages and the captains of native_fleet.cpp. Its state is war.txt beside fleets.txt (written to a side file, then swapped in). The first time it takes over
// the older waters.txt and the captains. Worker thread, except War_Rows, War_Row and War_PageAct.
#include "common.h"
#include "features.h"
#include "native_ask.h"
#include "native_fx.h"
#include "native_pages.h"
#include "native_world_menu.h"
#include "world_spots.h"
#include "native_war.h"
#include "places.h"
#include "war.h"

#include <algorithm>
#include <math.h>
#include <stdio.h>
#include <string>
#include <vector>

void Tick_RequestMoney(int amount);
void Tick_RequestTake(int amount);
void Tick_RequestRepair();
int Tick_PurseSoon();
void Tick_TestHull(int pm);
bool Native_RealesOn();
bool Fleet_Active();
bool Forts_Captured(uint32_t* mask);
void Ui_Say(const char* title, const char* text, float seconds);

namespace {
void KeepOffAll();
using std::string; using std::vector;
war::War g_war; bool g_warOn = false; wchar_t g_dir[MAX_PATH * 2] = {}; bool g_wDirty = false; uint32_t g_lastS = 0, g_savedS = 0; int g_still = 0, g_forts = -1;
string g_goal, g_markT, g_said; int g_saidTab = -1, g_orders = -1, g_posts = -1, g_saidCap = -1, g_postBase = 1000, g_aliasRow = -1, g_aliasCap = -1; bool g_mark = false; float g_mx = 0, g_my = 0;
int g_ask = 0; war::Request g_fightR; uint32_t g_askAt = 0; int g_missed = 0, g_away = 0, g_awaySunk = 0; string g_told[3];
bool g_squad = false; int g_owed = 0, g_calm = 0;   // N29i: the fight is a hunter squad's, not the contract's; money lost with the Jackdaw, booked after the reload (before it, the reload would bring the money back); quiet seconds since the world is there
// g_ask, g_fightR: the fight the war asked for: 0 none, 1 has to be passed on, 2 the fleet has it
struct Act { int tab, row; char b; }; Act g_acts[8]; volatile LONG g_lock = 0; int g_actN = 0; PageRow g_offer[8]; int g_offerN = 0;
const char* const kGold = "#E8C878"; const char* const kRed = "#FF7A55"; const char* const kDim = "#B7C4C0";
const char* const kNotOpen = "Those waters are not open to you yet.";

void Lock() { while (InterlockedCompareExchange(&g_lock, 1, 0)) Sleep(0); }
void Unlock() { InterlockedExchange(&g_lock, 0); }
void Emit(const char* e, const char* o, const string& f) { Journal_EmitCard("N29", "war", e, o, f.c_str(), nullptr); }
string N(int n) { return std::to_string(n); }
string Q(const string& s) { string r; for (char c : s) if (c == '"' || c == '\\') r += '\''; else if ((unsigned char)c >= 32) r += c; else r += ' '; return "\"" + r + "\""; }
bool OpenW(void*, float x, float y) { return Fleet_Reach(x, y); }
bool ReadAll(const wchar_t* name, string* out)
{
    out->clear(); if (!g_dir[0]) return false; wchar_t p[MAX_PATH * 2 + 32]; wcscpy_s(p, g_dir); wcscat_s(p, name); FILE* f = nullptr; if (_wfopen_s(&f, p, L"rb") || !f) return false;
    char b[4096]; size_t n; while ((n = fread(b, 1, sizeof(b), f)) > 0 && out->size() < 1000000) out->append(b, n); fclose(f); return true;
}
// what the player can spend: the purse less what is still to be booked, -1 = not known
int Purse() { const int p = Tick_PurseSoon(); return p < 0 ? -1 : p > g_owed ? p - g_owed : 0; }
void SaveNow(bool early = false)   // early: before the war is on; g_wDirty tells if it is on the disk
{
    if (early) g_wDirty = true; if (!g_dir[0]) { if (early) g_wDirty = false; return; } if (!g_warOn && !early) return; wchar_t p[MAX_PATH * 2 + 32], t[MAX_PATH * 2 + 32]; wcscpy_s(p, g_dir); wcscat_s(p, L"war.txt"); wcscpy_s(t, p); wcscat_s(t, L".tmp");
    const string s = "host\t1\t" + N(g_forts) + "\t" + N(g_owed) + "\n" + g_war.Save(); FILE* f = nullptr; if (_wfopen_s(&f, t, L"wb") || !f) return; const bool ok = fwrite(s.data(), 1, s.size(), f) == s.size();
    if (fclose(f) == 0 && ok) { MoveFileExW(t, p, MOVEFILE_REPLACE_EXISTING); g_wDirty = false; g_savedS = g_lastS; }
}
void SyncCap(int i)
{
    if (i < 0 || i >= (int)g_war.caps.size()) return; const war::Cap& k = g_war.caps[i]; FleetCap c = { k.power, k.level, k.grudge, k.post, k.born, k.state == war::READY, k.state == war::HURT }; char nm[64] = "";
    const bool made = Fleet_Set(i, c, nm, sizeof(nm)); g_war.names[i] = nm; if (made) { const string t = string("New captain: ") + nm + ", " + war::PowerName(k.power); Fleet_News(t.c_str()); }
}
vector<war::Cap> g_seen;   // the captains as the fleet knows them
void SyncChanged()   // the war posts captains and moves their level without a word (War::Turn): compared after every second of it
{
    if (g_seen.size() != g_war.caps.size()) g_seen.assign(g_war.caps.size(), war::Cap());
    for (size_t i = 0; i < g_seen.size(); ++i) { const war::Cap& a = g_war.caps[i]; war::Cap& b = g_seen[i]; if (a.power != b.power || a.level != b.level || a.state != b.state || a.post != b.post || a.grudge != b.grudge || a.born != b.born || a.loot != b.loot || a.held != b.held) { b = a; SyncCap((int)i); } }
}
void SyncAll() { g_seen = g_war.caps; for (size_t i = 0; i < g_war.caps.size(); ++i) SyncCap((int)i); }

bool g_lost = false;     // the fight that is being told to the war was lost with the Jackdaw
void Drain()   // everything the war wants now
{
    for (int round = 0; round < 6; ++round) {
        const auto r = g_war.Take(); if (r.empty()) break; g_wDirty = true;
        for (const auto& q : r) switch (q.kind) {
        case war::NOTE: { if (q.title == "Contract done") { const string w = g_war.Title(g_war.active); const string k = w.substr(0, w.find(':')) + " done"; Fleet_News((k + ": " + q.text).c_str()); Ui_Say(k.c_str(), q.text.c_str(), 5.0f + (float)q.text.size() / 20.0f); Emit("war_note", "info", "\"title\":" + Q(q.title) + ",\"text\":" + Q(q.text)); break; }
            const string t = q.n ? q.text : q.title + ": " + q.text; Fleet_News(t.c_str()); if (!q.n) Ui_Say(q.title.c_str(), q.text.c_str(), 5.0f + (float)q.text.size() / 20.0f); Emit("war_note", "info", "\"title\":" + Q(q.title) + ",\"text\":" + Q(q.text)); break; }
        case war::OBJECTIVE: g_goal = q.text; break;
        case war::MARK: g_mark = true; g_mx = q.x; g_my = q.y; g_markT = q.title; break;
        case war::UNMARK: g_mark = false; break;
        case war::MONEY: if (q.n < 0 && g_lost) { g_owed -= q.n; Emit("war_owed", "info", "\"n\":" + N(g_owed)); break; }
            if (Native_RealesOn()) { if (q.n > 0) Tick_RequestMoney(q.n); else { const int p = Tick_PurseSoon(), n = -q.n; Tick_RequestTake(p >= 0 && n > p ? p : n); } } Emit("war_money", "info", "\"n\":" + N(q.n)); break;
        case war::FIGHT: g_ask = 1; g_fightR = q; g_squad = !(g_war.on && g_war.step < (int)g_war.active.steps.size() && g_war.active.steps[g_war.step].kind == war::FIGHT_STEP);   // war.h sends no squad during a fight step
             g_askAt = 0; g_missed = g_away = g_awaySunk = 0; Emit("war_fight", "info", "\"strength\":" + N(q.n) + ",\"power\":" + N(q.power) + ",\"captain\":" + N(q.captain) + ",\"place\":" + N(q.place) + ",\"squad\":" + N(g_squad)); break;
        case war::CAPTAIN: break;   // SyncChanged
        }
    }
    SyncChanged();
    if (!g_war.on) g_mark = false;
    if (!g_war.on && !g_squad) { g_goal.clear(); if (g_ask == 1 || (g_ask == 2 && !Fleet_WarOn())) { if (g_ask == 2) Fleet_WarCancel(); g_ask = 0; } }
}
// the contract cannot go on, and it is not the player's doing: it ends without counting as failed
void Cancel(const char* why)
{
    if (g_squad) { Emit("war_squad_gone", "info", "\"why\":" + Q(why)); if (g_ask == 2) Fleet_WarCancel(); g_ask = 0; g_squad = false; g_war.Fought(war::ESCAPED); Drain(); return; }   // the hunters have gone; a contract behind them goes on
    if (!g_war.on) return; const string t = g_war.Title(g_war.active); Drain(); const int f = g_war.failed; g_war.Drop(); g_war.failed = f; auto r = g_war.Take(); (void)r;
    Emit("contract_cancelled", "info", "\"contract\":" + Q(t) + ",\"why\":" + Q(why)); g_goal.clear(); g_mark = false; if (g_ask == 2) Fleet_WarCancel(); g_ask = 0; g_wDirty = true;
    Ui_Say("Contract cancelled", (t + ". " + why).c_str(), 7.0f); Fleet_News(("Contract cancelled: " + t).c_str());
}

// ---- pages ------------------------------------------------------------------------------------------------------------
string Esc(const string& s) { string r; for (char c : s) r += c == '&' ? "&amp;" : c == '<' ? "&lt;" : c == '>' ? "&gt;" : c == '~' ? string("-") : string(1, c); return r; }
void Line(char* o, size_t n, const string& l)   // the war's line marks to the panel's html
{
    string t = l; const char* col = nullptr; bool head = false; if (t.size() > 1 && t[1] == ' ') { if (t[0] == '#') head = true; else if (t[0] == '*') col = kGold; else if (t[0] == '!') col = kRed; else if (t[0] == '~') col = kDim; if (head || col) t = t.substr(2); }
    if (head) { Html(o, n, "<font size='28' color='%s'>%s</font><br>", kGold, Esc(t).c_str()); return; }
    const size_t p = t.find('\t'); const string a = Esc(p == string::npos ? t : t.substr(0, p)), b = p == string::npos ? "" : Esc(t.substr(p + 1));
    if (col && b.empty()) Html(o, n, "<font color='%s'>%s</font><br>", col, a.c_str()); else if (b.empty()) Html(o, n, "%s<br>", a.c_str());
    else Html(o, n, "%s: <font color='%s'>%s</font><br>", a.c_str(), col ? col : kGold, b.c_str());
}
const char* SaidColor()   // red = nothing was done
{
    for (const char* w : { "You need ", "You have no", "Not ", "No bounty", "No tribute", "No relief", "not yours", "not open", "already", "are taken", "highest", "contract first", "every place first", "can't", "no longer available", "are full", "is full", "is attacking" }) if (g_said.find(w) != string::npos) return kRed;
    return kGold;
}
void Said(int tab, PageRow& r) { if (g_saidTab == tab && !g_said.empty()) Html(r.info, sizeof(r.info), "<font color='%s'>%s</font><br><br>", SaidColor(), Esc(g_said).c_str()); }
PageRow& Row(PageRow* r, int& n, int id, const string& name) { PageRow& p = r[n < PAGE_ROWS_MAX ? n++ : PAGE_ROWS_MAX - 1]; p = PageRow{}; p.id = id; strncpy_s(p.name, Esc(name).c_str(), _TRUNCATE); return p; }
void Btn(char (&b)[36], const string& t) { strncpy_s(b, t.c_str(), _TRUNCATE); }
int OfferId(const war::Contract& c) { unsigned h = 17; for (int v : { c.type, c.place, c.captain, c.strength, c.pay, c.rules }) h = h * 131u + (unsigned)(v + 7); return kWarRow + 1 + (int)(h % 90000u); }
void ContractInfo(const war::Contract& c, bool on, PageRow& p)
{
    Said(PAGE_CONTRACTS, p); Line(p.info, sizeof(p.info), "# " + g_war.Title(c)); Line(p.info, sizeof(p.info), on ? "! In progress" : "~ On offer"); Html(p.info, sizeof(p.info), "<br>%s<br><br>", Esc(g_war.Text(c)).c_str());
    if (on) { Line(p.info, sizeof(p.info), "Now\t" + g_war.Objective()); Line(p.info, sizeof(p.info), "Step\t" + N(g_war.step + 1) + " of " + N((int)c.steps.size())); if (c.minutes) { const int left = c.minutes * 60 - g_war.used; Line(p.info, sizeof(p.info), "Time left\t" + N(left > 0 ? (left + 59) / 60 : 0) + " min"); } }
    Line(p.info, sizeof(p.info), "Pays\t" + N(c.pay) + " R");
}
// a relief contract may be taken in the middle of another one, but not while ships are being fought for that one
bool Urgent(const war::Contract& c) { return c.type == war::RELIEF && g_war.on && !Fleet_WarOn() && !(g_war.active.type == war::RELIEF && g_war.active.place == c.place); }
const char* Swap() { return g_ask || g_war.active.type == war::ASSAULT ? "Your current contract ends." : "Your current contract goes back on the list."; }
string Take(int i)
{
    if (g_squad) return "Not while hunters are after you.";
    if (g_war.on && Urgent(g_war.offers[i])) {
        const int pl = g_war.offers[i].place; if (g_ask) { if (g_ask == 2) Fleet_WarCancel(); g_ask = 0; g_war.Drop(); Drain(); i = -1; for (size_t k = 0; k < g_war.offers.size(); ++k) if (g_war.offers[k].type == war::RELIEF && g_war.offers[k].place == pl) i = (int)k; if (i < 0) return "This contract is no longer available."; }
    }
    KeepOffAll(); const string t = g_war.Accept(i); if (g_war.on) Fleet_ClearHunt(); return t;
}
void BuildOffers()
{
    static PageRow r[8]; int n = 0; if (g_war.on) { PageRow& p = r[n++]; p = PageRow{}; p.id = kWarRow; strncpy_s(p.name, (Esc(g_war.Title(g_war.active)) + " (active)").c_str(), _TRUNCATE); ContractInfo(g_war.active, true, p); if (!Fleet_WarOn()) Btn(p.x, "drop this contract"); }
    for (const auto& c : g_war.offers) if (n < 8) { PageRow& p = r[n++]; p = PageRow{}; p.id = OfferId(c); strncpy_s(p.name, Esc(g_war.Title(c)).c_str(), _TRUNCATE); ContractInfo(c, false, p); if (!g_war.on) Btn(p.a, "accept"); else if (Urgent(c)) { Btn(p.a, "accept now"); Line(p.info, sizeof(p.info), string("~ ") + Swap()); } else Line(p.info, sizeof(p.info), "~ Drop your current contract first (X on its row)."); }
    Lock(); memcpy(g_offer, r, sizeof(PageRow) * n); g_offerN = n; Unlock();
}
// N29i: ways to spend. A row under a place, a side, a captain or the base: what it does, its price, and the button only when it is possible now
struct Spend { string name; int cost; const char* button; string now, does; };
void SpendRow(PageRow* r, int& n, int tab, int id, const string& head, const Spend& s)
{
    PageRow& o = Row(r, n, id, "- " + s.name); Said(tab, o); Line(o.info, sizeof(o.info), "# " + head); if (!s.now.empty()) Line(o.info, sizeof(o.info), s.now); if (!s.does.empty()) Line(o.info, sizeof(o.info), "~ " + s.does);
    if (s.cost <= 0) { Line(o.info, sizeof(o.info), "~ Not possible now."); return; }
    Line(o.info, sizeof(o.info), "Cost\t" + N(s.cost) + " R"); const int purse = Purse(); if (purse >= 0) Line(o.info, sizeof(o.info), string(purse < s.cost ? "! " : "") + "You have\t" + N(purse) + " R"); Btn(o.a, string(s.button) + ", " + N(s.cost) + " R");
}
enum { kPerPlace = 16, kBaseRow = 900, kSideRow = 10 };
const char* const kUpName[] = { "guns", "barracks", "warehouse", "shipyard" }; const char* const kUpDoes[] = { "Stronger against a siege.", "Larger garrison, and it grows faster.", "Supplies last longer.", "More tribute." };
const char* const kBaseName[] = { "captains' hall", "lookout", "dock" }; const char* const kBaseDoes[] = { "Two more captains can join you.", "Six more minutes to answer a siege.", "Hired fleets cost 15 percent less." };
void UpRows(PageRow* r, int& n, int cap, int i)   // k 3..6
{
    const war::Hold& h = g_war.holds[i]; for (int u = 0; u < war::UPGRADES && n < cap; ++u) { const bool full = h.up[u] > 2; const Spend s = { string(kUpName[u]) + (full ? ": full" : ": level " + N(h.up[u] + 1)), h.siegeBy >= 0 ? 0 : g_war.BuildCost(i, u), "build", "Level\t" + N(h.up[u]) + " of 3", kUpDoes[u] }; SpendRow(r, n, PAGE_EMPIRE, 200 + i * kPerPlace + 3 + u, kPlace[i].name, s); }
}
void FleetRow(PageRow* r, int& n, int i)   // k 7
{
    const war::Hold& h = g_war.holds[i]; const bool own = h.owner == war::PLAYER; const Spend s = { own ? "hire a fleet against the siege" : "hire a fleet to attack", g_war.FleetCost(i), "hire a fleet", g_war.fleetTo >= 0 ? string("Hired fleet\t") + kPlace[g_war.fleetTo].name + ", " + N(g_war.fleetIn) + " min" : string(), own ? "Arrives in 5 minutes and weakens the attackers." : "Arrives in 5 minutes. If it wins, garrison and supplies fall." }; SpendRow(r, n, PAGE_EMPIRE, 200 + i * kPerPlace + 7, kPlace[i].name, s);
}
void BribeRow(PageRow* r, int& n, int i)   // k 8
{
    const int c = g_war.holds[i].post[0]; if (c < 0) return; const Spend s = { "bribe the commander", g_war.BribeCost(i), "bribe", "Commander\t" + g_war.names[c] + ", level " + N(g_war.caps[c].level), "The commander leaves this place." }; SpendRow(r, n, PAGE_EMPIRE, 200 + i * kPerPlace + 8, kPlace[i].name, s);
}
void BaseRows(PageRow* r, int& n, int cap)
{
    if (n >= cap) return; const bool open = g_orders == kBaseRow; PageRow& p = Row(r, n, kBaseRow, "Great Inagua (your base)"); Said(PAGE_EMPIRE, p); Line(p.info, sizeof(p.info), "# Great Inagua"); for (int w = 0; w < war::BASEWORKS; ++w) { string t = kBaseName[w]; t[0] -= 32; Line(p.info, sizeof(p.info), t + "\tlevel " + N(g_war.base[w]) + " of 2"); } Line(p.info, sizeof(p.info), "Most captains\t" + N(g_war.SwornLimit())); Btn(p.a, open ? "close the list" : "build");
    if (open) for (int w = 0; w < war::BASEWORKS && n < cap; ++w) { const Spend s = { string(kBaseName[w]) + (g_war.base[w] > 1 ? ": full" : ": level " + N(g_war.base[w] + 1)), g_war.BaseCost(w), "build", "Level\t" + N(g_war.base[w]) + " of 2", kBaseDoes[w] }; SpendRow(r, n, PAGE_EMPIRE, kBaseRow + 1 + w, "Great Inagua", s); }
}
uint32_t PowerColor(int p) { return p == war::PLAYER ? 0x8FD98F : p == war::SPAIN ? 0xE0B050 : p == war::BRITAIN ? 0xD98A8A : 0xB9A6E0; }

int ReliefAt(int p) { for (size_t i = 0; i < g_war.offers.size(); ++i) if (g_war.offers[i].type == war::RELIEF && g_war.offers[i].place == p) return (int)i; return -1; }
void PlaceDo(int p, int order, char b)   // order -1: the row of the place itself
{
    if (p < 0 || p >= kPlaces) return; const int purse = Purse() < 0 ? 0 : Purse(); const bool own = g_war.holds[p].owner == war::PLAYER;
    if (own && b == 'x' && g_war.holds[p].siegeBy >= 0) { const int o = ReliefAt(p); g_said = o >= 0 ? Take(o) : "No relief contract on offer now."; }
    else if (own && b == 'x') { const int n = g_war.Collect(); g_said = n > 0 ? "Tribute collected: " + N(n) + " R." : "No tribute to collect."; }
    else if (own && order < 0) g_orders = g_orders == p ? -1 : p;
    else if (order == 7) g_said = g_war.HireFleet(p, purse);
    else if (!own && order == 8) g_said = g_war.Bribe(p, purse);
    else if (own && order >= 3 && order <= 6) g_said = g_war.Build(p, order - 3, purse);
    else if (order > 2 || (!own && order >= 0)) g_said = "Not possible now.";
    else if (own) g_said = order == 0 ? g_war.Reinforce(p, purse) : order == 1 ? g_war.Resupply(p, purse) : g_war.Fortify(p, purse);
    else if (b == 'a') g_said = g_war.target == p ? g_war.Aim(-1) : g_war.Aim(p);
    else { g_said = g_war.Assault(p); if (g_war.on) Fleet_ClearHunt(); }
}
void Do(const Act& a)
{
    g_said.clear(); g_saidTab = a.tab;
    if (a.tab == PAGE_CONTRACTS) {
        if (a.row == kWarRow) { if (a.b == 'x') { if (g_squad) g_said = "Not while hunters are after you."; else if (Fleet_WarOn()) g_said = "Not during the fight."; else { if (g_ask == 2) Fleet_WarCancel(); g_ask = 0; g_said = g_war.Drop(); } } }
        else if (a.b == 'a') { g_said = "This contract is no longer available."; for (size_t i = 0; i < g_war.offers.size(); ++i) if (OfferId(g_war.offers[i]) == a.row) { g_said = Take((int)i); break; } }
    } else if (a.tab == PAGE_EMPIRE) { if (a.row == kBaseRow) g_orders = g_orders == kBaseRow ? -1 : kBaseRow; else if (a.row > kBaseRow) g_said = g_war.BuildBase(a.row - kBaseRow - 1, Purse()); else if (a.row >= 200) PlaceDo((a.row - 200) / kPerPlace, (a.row - 200) % kPerPlace, a.b); else PlaceDo(a.row, -1, a.b); }
    else if (a.tab == PAGE_WORD && a.row == 1 && a.b == 'a') { g_said = g_war.NewWar(); SyncAll(); }
    else if (a.tab == PAGE_WORD && a.row >= kSideRow && a.row < kSideRow + war::POWERS) g_said = a.b == 'x' ? g_war.Truce(a.row - kSideRow, Purse()) : g_war.PayBounty(a.row - kSideRow, Purse());
    Emit("war_page", "info", "\"tab\":" + N(a.tab) + ",\"row\":" + N(a.row) + ",\"button\":\"" + string(1, a.b) + "\",\"said\":" + Q(g_said));
    Drain(); SaveNow(); War_BuildPages(); BuildOffers(); Fleet_BuildPages();
}

// ---- the start: war.txt, or what the older builds left ---------------------------------------------------------------------
void Import(int* places, int* sworn)
{
    int lost = 0, met = 0; bool old = false;
    const int n = (int)g_war.caps.size(); string s; vector<int> own; for (auto& h : g_war.holds) own.push_back(h.owner); int hold[kPlaces]; for (int& h : hold) h = -99; int gar[kPlaces] = {};
    if (ReadAll(L"waters.txt", &s)) old = true; if (old) for (size_t at = 0; at < s.size();) {   // place holder garrison ..: holder -1 Spain, -2 Britain, -3 the player, 0 and up a captain
        size_t e = s.find('\n', at); if (e == string::npos) e = s.size(); const string l = s.substr(at, e - at); at = e + 1; int i = -1, h = -99, g = 0;
        if (l[0] == '!') { if (sscanf_s(l.c_str() + 1, "%d", &g) == 1 && g >= 0) g_forts = g; continue; }
        if (l.empty() || l[0] < '0' || l[0] > '9' || sscanf_s(l.c_str(), "%d %d %d", &i, &h, &g) != 3 || i < 0 || i >= kPlaces) continue; hold[i] = h; gar[i] = g; own[i] = h == -1 ? war::SPAIN : h == -2 ? war::BRITAIN : h == -3 ? war::PLAYER : war::PIRATES;
    }
    g_war.SetSides(own);
    for (int i = 0; i < n; ++i) { FleetOld o; if (!Fleet_Old(i, &o)) continue; war::Cap& c = g_war.caps[i]; c = war::Cap(); c.power = i % 3 == 2 ? war::PIRATES : o.side == 1 ? war::SPAIN : war::BRITAIN; c.level = war::Clamp(o.strength, 1, 12); c.born = o.born; c.grudge = o.grudge ? 1 : 0;
        if (o.sworn) { c.power = war::PLAYER; c.grudge = 0; ++*sworn; } else if (o.gone) { c.state = war::DEAD; c.back = 5 + i; } }
    for (int i = 0; i < kPlaces; ++i) { if (hold[i] == -99) continue; war::Hold& h = g_war.holds[i]; h.garrison = war::Clamp(gar[i] < 25 ? 25 : gar[i], 0, 60 + 8 * h.works); if (hold[i] == -3) ++*places; if (hold[i] >= 0) ++lost; if (hold[i] >= 0 && hold[i] < n && g_war.caps[hold[i]].state == war::READY && g_war.caps[hold[i]].post < 0 && g_war.caps[hold[i]].power != war::PLAYER) { g_war.caps[hold[i]].power = war::PIRATES; g_war.caps[hold[i]].post = i; h.post[0] = hold[i]; } }
    if (!old) return; (void)met; Fleet_NewsClear(); if (*places || lost)
    g_told[0] = "Places: " + (*places ? N(*places) + " yours, as before." : string()) + (lost ? (*places ? " " : "") + N(lost) + " that captains held now belong to the pirates." : "");
    g_told[1] = "Captains: names and levels as before. Each now fights for Spain, Britain or the pirates."; if (*sworn) g_told[2] = "Your captains: " + N(*sworn) + ". Give them a place to guard on the captains page.";
    for (int i = 2; i >= 0; --i) if (!g_told[i].empty()) Fleet_News(g_told[i].c_str());   // the news keeps them; the box waits for a quiet moment
}
// N29i8: forts still hostile in the game shoot at the Jackdaw, also when the war map already counts them as krys's. Goals that are
// not about attacking that fort move to the nearest known open water out of its range; a fort taken in the game is welcome.
bool g_ownForts = false;
void RestForts()   // N29p: the forts that are the player's here and still hostile in the game
{
    uint32_t m = 0; if (g_ownForts && g_warOn && g_forts >= 0) for (int i = 0; i < kForts && i < (int)g_war.holds.size(); ++i) if (g_war.holds[i].owner == war::PLAYER && !(g_forts >> i & 1)) m |= 1u << i;
    static uint32_t was = 0; if (m != was) { was = m; Emit("war_own_forts", "info", "\"mask\":" + N((int)m)); } Fx_OwnForts(m);
}
enum { GUNS_M = 1400 };
bool HostileNear(float x, float y, float m) { for (int i = 0; i < kForts; ++i) if (g_forts < 0 || !(g_forts >> i & 1)) { if (hypotf((float)kPlace[i].xy[0] - x, (float)kPlace[i].xy[1] - y) < m) return true; } return false; }
int KeepOff(war::Contract& c)
{
    if (c.type == war::RAID || c.type == war::ASSAULT || c.type == war::OFFICER || c.type == war::HUNT) return 0;   // a relief moves too: the walls of a place that is only the player's on the war map still shoot
    int moved = 0;
    for (size_t k = 0; k < c.steps.size(); ++k) {
        war::Step& s = c.steps[k]; if ((s.kind != war::GO && s.kind != war::HAUL) || !HostileNear(s.x, s.y, (float)GUNS_M)) continue;
        float bd = 1e9f; const war::Spot* best = nullptr;
        for (const war::Spot& q : g_war.spots) {
            const float d = hypotf(q.x - s.x, q.y - s.y); if (d >= bd || HostileNear(q.x, q.y, (float)GUNS_M) || !Fleet_Reach(q.x, q.y)) continue;
            bool other = false; for (size_t j = 0; j < c.steps.size(); ++j) other |= j != k && (c.steps[j].kind == war::GO || c.steps[j].kind == war::HAUL) && hypotf(c.steps[j].x - q.x, c.steps[j].y - q.y) < 1200.0f;
            if (!other) { bd = d; best = &q; }
        }
        if (best) { Emit("war_keep_off", "info", "\"type\":" + N(c.type) + ",\"place\":" + N(s.place) + ",\"from\":[" + N((int)s.x) + "," + N((int)s.y) + "],\"to\":[" + N((int)best->x) + "," + N((int)best->y) + "]"); s.x = best->x; s.y = best->y; s.place = -1; ++moved; }   // the goal is no longer the place: the line says "Sail to the marker"
    }
    return moved;
}
void KeepOffAll() { for (auto& c : g_war.offers) if (KeepOff(c)) g_wDirty = true; }
void FortsLook()   // a fort taken in the game's own way is the player's here too, once
{
    uint32_t now = 0; if (!Forts_Captured(&now)) return; const bool first = g_forts < 0; const uint32_t add = now & ~(uint32_t)(first ? 0 : g_forts); if (!add && !first) return; int n = 0;
    if (first) { vector<int> own; for (auto& h : g_war.holds) own.push_back(h.owner); for (int i = 0; i < kForts; ++i) if (add >> i & 1) { n += own[i] != war::PLAYER; own[i] = war::PLAYER; } Drain(); g_war.SetSides(own); SyncAll(); if (n) { const string t = "Forts already taken: " + N(n) + ". They are yours here too."; Ui_Say("Places", t.c_str(), 7.0f); Fleet_News(t.c_str()); } }
    else for (int i = 0; i < kForts; ++i) if (add >> i & 1) { ++n; g_war.Taken(i); }
    g_forts = (int)((first ? 0u : (uint32_t)g_forts) | now); Emit("war_forts", "info", "\"mask\":" + N((int)now) + ",\"first\":" + N(first) + ",\"new\":" + N(n)); Drain(); g_wDirty = true;
}
bool PassFight()   // the fight belongs to the last spot the contract led to; a hunt has none
{
    if (g_squad) return Fleet_WarSquad(g_fightR.n, g_fightR.power, g_fightR.captain);
    float at[2]; const char* where = ""; bool have = false;
    for (int i = 0; i < g_war.step && i < (int)g_war.active.steps.size(); ++i) { const war::Step& s = g_war.active.steps[i]; if (s.kind == war::GO || s.kind == war::HAUL) { at[0] = s.x; at[1] = s.y; where = s.place >= 0 ? kPlace[s.place].name : "the marker"; have = true; } }
    return Fleet_WarFight(g_fightR.n, g_fightR.power, g_fightR.captain, g_fightR.captain >= 0 && !have, have ? at : nullptr, where);
}
#include "native_points.inl"
#include "native_world_points.inl"
war::World NowWorld(const FleetNow& f)
{
    GameNow g; const bool gn = Game_Now(&g); war::World w; w.sea = f.sea; w.busy = !gn || g.busy != 0 || Fleet_Active() || Pages_IsOpen(); w.x = f.x; w.y = f.y; w.wanted = f.wanted; w.money = Purse(); w.allies = true; w.open = OpenW;   // N29i: allied ships are part of this build
    return w;
}
}  // namespace

void War_Install(uint32_t seed)
{
    if (g_cfg.statePathW[0]) { wcscpy_s(g_dir, g_cfg.statePathW); if (wchar_t* q = wcsrchr(g_dir, L'\\')) q[1] = 0; else g_dir[0] = 0; }
    vector<war::PlaceDef> pl; for (int i = 0; i < kPlaces; ++i) pl.push_back({ kPlace[i].name, (float)kPlace[i].xy[0], (float)kPlace[i].xy[1], i >= kForts, kPlace[i].wealth });
    static float sp[128][2]; const int ns = Fleet_Spots(sp, 128); vector<war::Spot> ss; for (int i = 0; i < ns; ++i) ss.push_back({ sp[i][0], sp[i][1] });
    const int nc = Fleet_Captains(); g_war = war::War(); g_war.Start(pl, ss, nc, (seed ^ GetTickCount()) | 1); g_war.names.assign(nc, ""); g_forts = -1; g_ask = 0; g_squad = false; g_owed = g_calm = 0; g_mark = false; g_goal.clear(); g_orders = -1; g_lastS = 0;
    string s; int places = 0, sworn = 0; const char* from = "new"; bool ok = false;
    if (ReadAll(L"war.txt", &s)) {
        const size_t e = s.find('\n'); int v = 0, f = -1, owed = 0; if (e != string::npos && sscanf_s(s.c_str(), "host\t%d\t%d\t%d", &v, &f, &owed) >= 2 && v == 1 && g_war.Restore(s.substr(e + 1))) { ok = true; g_forts = f; g_owed = war::Clamp(owed, 0, 10000000); from = "war.txt"; }
        if (!ok && g_dir[0]) { wchar_t a[MAX_PATH * 2 + 32], b[MAX_PATH * 2 + 32]; wcscpy_s(a, g_dir); wcscat_s(a, L"war.txt"); wcscpy_s(b, a); wcscat_s(b, L".bad"); MoveFileExW(a, b, MOVEFILE_REPLACE_EXISTING); from = "war.txt unreadable, kept as war.txt.bad; older files"; }
    }
    bool thin = false; if (ok) { const bool m = !g_war.moved.empty(); if (m) { g_war.offers.clear(); SaveNow(true); }   /* some offers were hunts for captains who are gone: an empty list is filled anew at once, not in 15 minutes */ { vector<int> old = g_war.moved; if (old.empty()) for (int i = 0; i < nc; ++i) old.push_back(i); thin = Fleet_Thin(old.data(), (int)old.size()); if (thin && m) { g_war.moved.clear(); SaveNow(true); } } }   // N29s, a save with more captains: war.txt with the old numbers beside the new ones first, then fleets.txt, then war.txt without them; a crash in between goes on from there
    else { Fleet_ThinOwn(); Import(&places, &sworn); }
    g_warOn = true; SyncAll(); g_war.Take(); if (!ok) SaveNow();
    Emit("war_on", "pass", "\"from\":" + Q(from) + ",\"yours\":" + N(g_war.Count(war::PLAYER)) + ",\"imported\":" + N(places) + ",\"sworn\":" + N(sworn) + ",\"captains\":" + N(nc) + ",\"level\":" + N(g_war.level) + ",\"contract\":" + N(g_war.on)); War_BuildPages(); BuildOffers();
}

void War_Tick()   // every worker loop
{
    { const int a = Ask_Take(); if (a != -1 && g_ptAsk >= 0) PointAnswer(a); else if (a != -1) Emit("ask_test_answer", a != -2 ? "pass" : "fail", "\"n\":" + N(a)); }   // only the test command asks
    if (!g_warOn) return;
    for (;;) { Act a; Lock(); const bool have = g_actN > 0; if (have) { a = g_acts[0]; for (int i = 1; i < g_actN; ++i) g_acts[i - 1] = g_acts[i]; --g_actN; } Unlock(); if (!have) break; Do(a); }
    static DWORD pagesAt = 0; if (GetTickCount() - pagesAt >= 1000) { pagesAt = GetTickCount(); if (!Pages_IsOpen()) { g_said.clear(); g_orders = -1; if (g_posts >= 0 || g_aliasCap >= 0) { g_posts = g_aliasCap = g_aliasRow = -1; Fleet_BuildPages(); } } KeepOffAll(); War_BuildPages(); BuildOffers(); RestForts(); }
    PointsTick(false); WorldPointsTick(false);
    FleetNow f; if (!Fleet_Now(&f) || !f.live) return;
    if (!g_lastS || f.playS < g_lastS) g_lastS = f.playS; if (f.playS == g_lastS) return;
    uint32_t n = f.playS - g_lastS; if (n > 3) n = 3; g_lastS = f.playS; const war::World w = NowWorld(f);
    static bool turned = false; if (Fleet_TakeTurnedBack()) turned = true;
    if (turned && !w.busy) { turned = false; if (g_war.on && ((g_mark && !Fleet_Reach(g_mx, g_my)) || (g_ask && !g_squad && g_fightR.captain >= 0 && g_fightR.place < 0 && !Fleet_CapReach(g_fightR.captain)))) Cancel(kNotOpen); if (g_war.target >= 0 && !Fleet_Reach(g_war.places[g_war.target].x, g_war.places[g_war.target].y)) { g_war.Aim(-1); g_wDirty = true; } }
    if (!g_told[1].empty() && !w.busy) { for (string& t : g_told) if (!t.empty()) { const size_t k = t.find(':'); Ui_Say(t.substr(0, k).c_str(), t.substr(k + 2).c_str(), 9.0f); t.clear(); } }
    FortsLook();
    {   // N29-C1: under the guns of a fort the game counts as busy; sailing there and staying there go on all the same
        war::World s = w; GameNow g; const bool haul = g_war.on && g_war.step < (int)g_war.active.steps.size() && g_war.active.steps[g_war.step].kind == war::HAUL;
        if (w.busy && !haul && Game_Now(&g) && g.fire && !Fleet_Active() && !Pages_IsOpen()) s.busy = false;
        for (uint32_t i = 0; i < n; ++i) g_war.Second(s);
    }
    {   // N29i: the money lost with the Jackdaw, once the world is back and quiet for ten seconds
        g_calm = !w.busy && Tick_PurseSoon() >= 0 ? g_calm + (int)n : 0;
        if (g_owed > 0 && g_calm >= 10) { const int p = Tick_PurseSoon(), take = g_owed < p ? g_owed : p; g_owed = 0; SaveNow(); if (Native_RealesOn() && take > 0) Tick_RequestTake(take); Emit("war_loss_booked", "pass", "\"n\":" + N(take) + ",\"had\":" + N(p)); }
    }
    g_still = f.onDeck && f.speed < 1.5f ? g_still + (int)n : 0;
    if (g_still >= 10 && !w.busy && g_war.Haul()) { g_still = 0; Emit("war_haul", "pass", "\"by\":\"stopped\""); }   // the same as holding LB, for a keyboard
    Drain();
    if (g_ask && !Fleet_WarOn() && g_fightR.captain >= 0) { const war::Cap& c = g_war.caps[g_fightR.captain]; if (c.state != war::READY || c.power == war::PLAYER) Cancel("The captain is out of action."); }
    if (g_ask && !Fleet_CanFight()) Cancel("Fleet fights are not available in this game.");
    if (g_ask == 1 && g_lastS >= g_askAt) { if (PassFight()) g_ask = 2; else g_askAt = g_lastS + 5; }
    if (g_wDirty ? g_lastS - g_savedS >= 5 : g_lastS - g_savedS >= 60) SaveNow();
}
void War_OwnForts(bool on) { g_ownForts = on; }
void War_WorldMenus(bool on) { g_worldMenus = on; WMenu_Enable(on); }
bool War_NearGuns(float x, float y) { return g_warOn && HostileNear(x, y, 1200.0f); }
void War_PadLB(bool on) { g_lbOn = on; }
void War_HoldLB()
{
    if (g_warOn && g_pt >= 0) { PointsTick(true); return; }
    if (g_warOn && g_wp >= 0) { WorldPointsTick(true); return; }
    FleetNow f; if (!g_warOn || Fleet_Active() || Pages_IsOpen() || !Fleet_Now(&f) || !f.live || !f.onDeck || f.speed > 3.0f) return;
    if (g_war.Haul()) { Emit("war_haul", "pass", "\"by\":\"LB\""); Drain(); }
}
void War_OnFight(int end, bool asked, int cap)
{
    if (!g_warOn) return; Emit("war_fight_end", "info", "\"end\":" + N(end) + ",\"asked\":" + N(asked) + ",\"captain\":" + N(cap));
    if (asked && g_ask) { if (const int k = end == FE_NOT_FOUGHT ? Fleet_TakenAway() : 0) {   // the game took the flagship away: twice the fight is offered again, then the ships that were sunk win it; a named captain can't be called beaten
            g_awaySunk += k - 1; ++g_away; Emit("war_ships_gone", "info", "\"times\":" + N(g_away) + ",\"sunk\":" + N(g_awaySunk));
            if (g_away > 2) { if (cap >= 0) SyncCap(cap); const bool won = g_awaySunk > 0 && g_fightR.captain < 0; g_away = g_awaySunk = 0; if (won) { g_ask = 0; g_missed = 0; g_squad = false; g_war.Fought(war::WON_SUNK); return; } Cancel("The enemy ships are gone."); return; }
            g_ask = 1; g_askAt = g_lastS + 10; if (cap >= 0) SyncCap(cap); return; }
        if (end == FE_NOT_FOUGHT) { g_ask = 1; g_askAt = g_lastS + 10; if (cap >= 0) SyncCap(cap); if (++g_missed >= 4) { g_missed = 0; Cancel("The enemy ships did not come."); } return; } g_ask = 0; g_missed = 0; g_squad = false; g_lost = end == FE_LOST; g_war.Fought((war::Result)end); }
    else if (cap >= 0 && end != FE_NOT_FOUGHT) { g_lost = end == FE_LOST; g_war.CaptainFought(cap, (war::Result)end); }
    if (end == FE_JOINED && cap >= 0) { const bool j = g_war.caps[cap].power == war::PLAYER; char sh[48]; Fleet_ShipOf(cap, sh, sizeof(sh)); Emit("captain_joined", j ? "pass" : "info", "\"captain\":" + N(cap) + ",\"name\":" + Q(g_war.names[cap]) + ",\"joined\":" + N(j) + ",\"ship\":" + Q(sh) + ",\"sails_along\":" + N(g_war.With(cap)) + ",\"allies\":" + N((int)g_war.allies.size()) + ",\"sworn\":" + N(g_war.Sworn()) + ",\"places\":" + N(g_war.SwornLimit())); }
    if (g_lost) g_calm = 0;
    Drain(); g_lost = false; if (cap >= 0) SyncCap(cap); SaveNow();
}
void War_ShipTaken(int power, int rank) { if (g_warOn) { g_war.Sank(power, 2 * rank); g_wDirty = true; } }
const char* War_Objective() { return g_pt >= 0 && !g_ptLine.empty() ? g_ptLine.c_str() : g_goal.c_str(); }
bool War_Mark(float* x, float* y, char* title, size_t cap) { if (!g_warOn || !g_war.on || !g_mark) return false; *x = g_mx; *y = g_my; strncpy_s(title, cap, g_markT.c_str(), _TRUNCATE); return true; }
bool War_Truce(int power) { return g_warOn && power >= 0 && power < war::POWERS && g_war.truce[power] > 0; }
int War_Owner(int p) { return g_warOn && p >= 0 && p < kPlaces ? g_war.holds[p].owner : -1; }
bool War_Target(int cap) { return g_warOn && g_war.on && cap >= 0 && g_war.active.captain == cap; }
void War_CapSaid(int i, char* html, size_t n) { if (g_saidTab == PAGE_CAPTAINS && !g_said.empty() && (g_saidCap < 0 || g_saidCap == i)) Html(html, n, "<font color='%s'>%s</font><br>", SaidColor(), Esc(g_said).c_str()); }

void War_CapInfo(int i, char* html, size_t n)
{
    if (!g_warOn || i < 0 || i >= (int)g_war.caps.size()) return; const war::Cap& c = g_war.caps[i]; const auto v = g_war.CaptainLines(i);
    for (size_t k = 1; k < v.size(); ++k) { if (v[k].compare(0, 13, "You beat them") == 0) { Line(html, n, "Fights\twon " + N(c.beaten) + ", lost " + N(c.beatYou)); ++k; } else Line(html, n, v[k]); }   // one line for both
}
void War_Order(int i, bool on) { if (!g_warOn || !on) return; g_posts = g_posts == i ? -1 : i; }   // A on an own captain: the list of posts opens or closes
int War_RansomCost(int i) { return g_warOn && i >= 0 && i < (int)g_war.caps.size() ? g_war.RansomCost(i) : 0; }
bool War_Look(int cap, bool warFight, FightLook* o)
{
    *o = FightLook{ 0, 100, 0, { -1, -1, -1, -1 }, false, false, false, false, false, false }; if (!g_warOn) return false; war::Request r; if (warFight) r = g_fightR; else if (cap < (int)g_war.caps.size()) { r.captain = cap; g_war.Shape(r); }   // -1: a patrol
    *o = FightLook{ r.escorts, r.hull, 0, { -1, -1, -1, -1 }, r.heavy, r.night, r.storm, r.guard, r.captain >= 0 && g_war.TraitOf(r.captain) == war::RICH, warFight && !g_squad && g_war.on && (g_war.active.type == war::ASSAULT || g_war.active.type == war::RELIEF) };
    for (int a : r.allies) if (o->allies < 4) o->ally[o->allies++] = a; return true;
}
static_assert((int)FE_KILLED == war::WON_KILLED && (int)FE_SPARED == war::WON_SPARED && (int)FE_JOINED == war::WON_JOINED && (int)FE_SUNK == war::WON_SUNK && (int)FE_LOST == war::LOST && (int)FE_ESCAPED == war::ESCAPED && war::MOST_ALLIES == 4, "the ends of a fight as war.h has them");
bool War_On() { return g_warOn; }
bool War_With(int i) { return g_warOn && g_war.With(i); }
int War_Room() { if (!g_warOn) return -1; const int n = g_war.SwornLimit() - g_war.Sworn(); return n > 0 ? n : 0; }
void War_AllyLost(int i) { if (!g_warOn || i < 0 || i >= (int)g_war.caps.size() || g_war.caps[i].power != war::PLAYER) return; g_war.caps[i].state = war::HURT; g_war.caps[i].back = 30; g_war.Leave(i); SyncCap(i); g_wDirty = true; }
int War_SpyCost(int i) { return g_warOn && i >= 0 && i < (int)g_war.caps.size() ? g_war.SpyCost(i) : 0; }
void War_Spy(int i) { if (!War_SpyCost(i)) return; g_saidTab = PAGE_CAPTAINS; g_saidCap = i; g_said = g_war.Spy(i, Purse()); Emit("war_spy", "info", "\"captain\":" + N(i) + ",\"said\":" + Q(g_said)); Drain(); SyncCap(i); SaveNow(); }
void War_Ransom(int i) { if (!War_RansomCost(i)) return; g_saidTab = PAGE_CAPTAINS; g_saidCap = i; g_said = g_war.Ransom(i, Purse()); Emit("war_ransom", "info", "\"captain\":" + N(i) + ",\"said\":" + Q(g_said)); Drain(); SyncCap(i); SaveNow(); }
void War_PlaceAct(int p, char b) { Act a = { PAGE_EMPIRE, p, b }; if (War_Owner(p) == war::PLAYER && b == 'a') return; Do(a); }

int War_CapRowId(int i) { return i == g_aliasCap ? g_aliasRow : i; }
int War_CapOfRow(int row) { return g_aliasCap >= 0 && row == g_aliasRow ? g_aliasCap : row; }
// captains page, ids 1000 (or 4000) + captain * 32 + place (31 = leave the post). The page keeps its cursor by row id: after a choice the captain's own row carries
// the id of the row that was chosen, and the next list uses the other range of ids.
int War_PostRows(PageRow* r, int n, int cap, int i)
{
    if (!g_warOn || g_posts != i || i < 0 || i >= (int)g_war.caps.size()) return n; const war::Cap& c = g_war.caps[i];
    if (n < cap) { const Spend s = { string("outfit the ship"), g_war.OutfitCost(i), "outfit", "Level\t" + N(c.level) + " of 12", "Raises the level by one." }; SpendRow(r, n, PAGE_CAPTAINS, g_postBase + i * 32 + 30, g_war.names[i], s); }
    if (n < cap) { const bool with = g_war.With(i); PageRow& p = Row(r, n, g_postBase + i * 32 + 29, with ? "- end sailing with you" : "- sail with you"); Said(PAGE_CAPTAINS, p); Line(p.info, sizeof(p.info), "# " + g_war.names[i]); { char sh[48]; Fleet_ShipOf(i, sh, sizeof(sh)); Line(p.info, sizeof(p.info), string("Ship\t") + sh); Line(p.info, sizeof(p.info), "Sailing with you\t" + N((int)g_war.allies.size()) + " of " + N((int)war::MOST_ALLIES)); } for (int a : g_war.allies) if (a != i) Line(p.info, sizeof(p.info), "~ " + g_war.names[a]); Line(p.info, sizeof(p.info), "~ Fights beside you at sea. Double wages."); if (c.post >= 0) Line(p.info, sizeof(p.info), string("~ Leaves the post at ") + kPlace[c.post].name + "."); Btn(p.a, with ? "send away" : "sail with you"); }
    if (c.post >= 0 && n < cap) { PageRow& p = Row(r, n, g_postBase + i * 32 + 31, "- leave the post"); Said(PAGE_CAPTAINS, p); Line(p.info, sizeof(p.info), "# " + g_war.names[i]); Line(p.info, sizeof(p.info), string("Post\t") + kPlace[c.post].name); Btn(p.a, "leave the post"); }
    for (int k = 0; k < kPlaces && n < cap; ++k) {
        const war::Hold& h = g_war.holds[k]; if (h.owner != war::PLAYER || k == c.post) continue; int free = 0, used = 0; for (int s : h.post) s < 0 ? ++free : ++used;
        PageRow& p = Row(r, n, g_postBase + i * 32 + k, string("- ") + kPlace[k].name + (free ? "" : " (full)")); Said(PAGE_CAPTAINS, p); Line(p.info, sizeof(p.info), string("# ") + kPlace[k].name); Line(p.info, sizeof(p.info), "Garrison\t" + N(h.garrison) + " of " + N(war::Clamp(g_war.MostMen(h), h.garrison, 100))); Line(p.info, sizeof(p.info), "Defences\t" + N(h.works) + " of 5");
        Line(p.info, sizeof(p.info), "Captains posted\t" + N(used) + " of " + N(free + used)); for (int s : h.post) if (s >= 0) Line(p.info, sizeof(p.info), "~ " + g_war.names[s] + ", level " + N(g_war.caps[s].level)); if (h.siegeBy >= 0) Line(p.info, sizeof(p.info), "! Under siege: " + N(h.siegeLeft) + " min left"); if (free) Btn(p.a, "guard this place");
    }
    return n;
}
bool War_PostAct(int row)
{
    if (row < 1000 || !g_warOn || War_CapOfRow(row) != row) return false; if (g_posts < 0 || row < g_postBase || row >= g_postBase + 3000) return true; const int i = (row - g_postBase) / 32, k = (row - g_postBase) % 32; if (i >= (int)g_war.caps.size() || g_war.caps[i].power != war::PLAYER || (k < 29 && (k >= kPlaces || g_war.holds[k].owner != war::PLAYER))) return true;
    g_saidTab = PAGE_CAPTAINS; g_saidCap = i; g_said = k == 29 ? g_war.CallCaptain(i) : k == 30 ? g_war.Outfit(i, Purse()) : g_war.PostCaptain(i, k == 31 ? -1 : k); g_posts = -1; g_aliasCap = i; g_aliasRow = row; g_postBase = g_postBase == 1000 ? 4000 : 1000; Emit("war_order", "info", "\"captain\":" + N(i) + ",\"place\":" + N(k == 31 ? -1 : k) + ",\"outfit\":" + N(k == 30) + ",\"said\":" + Q(g_said)); Drain(); SyncCap(i); SaveNow(); return true;
}
bool War_PostsOpen(int i) { return g_posts == i; }
int War_PlaceRows(PageRow* r, int cap, bool chart)
{
    if (!g_warOn) return 0; int n = 0; const int tab = PAGE_EMPIRE; FleetNow f; const bool pos = Fleet_Now(&f) && f.live; (void)pos;
    int wait = 0; for (auto& h : g_war.holds) if (h.owner == war::PLAYER && h.siegeBy < 0) wait += h.tribute;
    for (int pass = 0; pass < (chart ? 1 : 4); ++pass) for (int i = 0; i < kPlaces && n < cap; ++i) {   // under siege, the target, the player's, the rest; on the chart in their own order
        const war::Hold& h = g_war.holds[i]; const bool own = h.owner == war::PLAYER, sieged = h.siegeBy >= 0, aim = g_war.target == i, open = Fleet_Reach((float)kPlace[i].xy[0], (float)kPlace[i].xy[1]);
        if (!chart && (own && sieged ? 0 : aim ? 1 : own ? 2 : 3) != pass) continue;
        const string name = string(kPlace[i].name) + (own && sieged ? ": siege, " + N(h.siegeLeft) + " min" : aim ? " (target)" : own ? " (yours)" : ""); PageRow& p = Row(r, n, i, name);
        p.wx = (float)kPlace[i].xy[0]; p.wy = (float)kPlace[i].xy[1]; p.mark = i >= kForts ? PM_PORT : PM_FORT; p.color = own && sieged ? 0xFF7A55 : aim ? 0xE8C878 : PowerColor(h.owner);
        if (chart) {   // the box beside the chart: a heading and four lines
            Html(p.info, sizeof(p.info), "<font size='28' color='%s'>%s</font><br>%s, held by %s<br>Garrison %d, supplies %d, defences %d<br>", kGold, kPlace[i].name, i >= kForts ? "Port" : "Fort", own ? "you" : war::PowerName(h.owner), h.garrison, h.supply, h.works);
            if (!own && !open) Html(p.info, sizeof(p.info), "<font color='%s'>%s</font>", kRed, kNotOpen); else if (sieged) Html(p.info, sizeof(p.info), "<font color='%s'>Attacked by %s, %d min left</font>", kRed, war::PowerName(h.siegeBy), h.siegeLeft); else if (!own) Html(p.info, sizeof(p.info), "Assault strength: %d of 12", g_war.AssaultStrength(i)); else Html(p.info, sizeof(p.info), "Tribute: %d R", h.tribute);
        } else { Said(tab, p); const auto v = g_war.PlaceLines(i); for (const auto& l : v) Line(p.info, sizeof(p.info), l); if (!own && !open) Line(p.info, sizeof(p.info), string("! ") + kNotOpen); }
        if (own) { if (!chart) Btn(p.a, g_orders == i ? "close orders" : "orders"); if (sieged) { const int o = ReliefAt(i); if (o >= 0 && (!g_war.on || Urgent(g_war.offers[o]))) { Btn(p.x, "break the siege"); if (g_war.on && !chart) Line(p.info, sizeof(p.info), string("~ ") + Swap()); } } else if (wait > 0) Btn(p.x, "collect all tribute, " + N(wait) + " R"); }
        else if (open) { Btn(p.a, aim ? "clear the target" : "set as target"); if (!g_war.on && !sieged) Btn(p.x, "assault, strength " + N(g_war.AssaultStrength(i))); }
        if (!chart && !own && aim && open) { if (n < cap) FleetRow(r, n, i); if (n < cap) BribeRow(r, n, i); }   // the target: ways to weaken it with money
        if (chart || !own || g_orders != i) continue;
        if (sieged && n < cap) FleetRow(r, n, i);
        for (int k = 0; k < 3 && n < cap; ++k) {
            const int most = g_war.MostMen(h), cost = k == 0 ? g_war.ReinforceCost(h) : k == 1 ? g_war.ResupplyCost(h) : g_war.FortifyCost(h); const bool full = k == 0 ? h.garrison >= most : k == 1 ? h.supply >= 100 : h.works >= 5;
            PageRow& o = Row(r, n, 200 + i * kPerPlace + k, string(k == 0 ? "- reinforce: " : k == 1 ? "- resupply: " : "- fortify: ") + (full ? "full" : k == 0 ? "garrison +" + N(g_war.ReinforceBy(h)) : k == 1 ? "supplies +" + N(g_war.ResupplyBy(h)) : string("defences +1"))); Said(tab, o); Line(o.info, sizeof(o.info), string("# ") + kPlace[i].name);
            Line(o.info, sizeof(o.info), k == 0 ? "Garrison\t" + N(h.garrison) + " of " + N(most) : k == 1 ? "Supplies\t" + N(h.supply) + " of 100" : "Defences\t" + N(h.works) + " of 5"); if (k == 0) Line(o.info, sizeof(o.info), "~ The highest garrison grows with the defences.");
            if (full) Line(o.info, sizeof(o.info), "~ Full."); else { Line(o.info, sizeof(o.info), "Cost\t" + N(cost) + " R"); const int purse = Purse(); if (purse >= 0) Line(o.info, sizeof(o.info), "You have\t" + N(purse) + " R"); if (k == 1 && sieged) Line(o.info, sizeof(o.info), "! Not during a siege."); else Btn(o.a, (k == 0 ? "reinforce, " : k == 1 ? "resupply, " : "fortify, ") + N(cost) + " R"); }
        }
        UpRows(r, n, cap, i);
    }
    if (!chart) BaseRows(r, n, cap);
    return n;
}
// a news line for the list: its first sentence, and no more than fits; the panel shows all of it
string Short(const string& t) { size_t e = t.find(". "); string s = e == string::npos ? t : t.substr(0, e); if (s.size() > 34) { const size_t k = s.find_last_of(' ', 33); s = s.substr(0, k == string::npos ? 33 : k); while (!s.empty() && (s.back() == ',' || s.back() == ':')) s.pop_back(); } if (!s.empty() && s.back() == '.') s.pop_back(); return s; }
// the war at a glance: what is on now first, then the sides, one line each (made from war.h's own lines)
vector<string> WarNow()
{
    vector<string> v = g_war.WarLines(), o; size_t i = 0; if (!v.empty()) { o.push_back(v[0]); i = 1; }
    if (g_war.on) o.push_back("Contract\t" + g_war.Title(g_war.active)); if (g_war.target >= 0) o.push_back(string("Target\t") + kPlace[g_war.target].name);
    int under = 0, first = -1; for (int k = 0; k < kPlaces; ++k) if (g_war.holds[k].owner == war::PLAYER && g_war.holds[k].siegeBy >= 0) { ++under; if (first < 0 || g_war.holds[k].siegeLeft < g_war.holds[first].siegeLeft) first = k; }
    if (under) o.push_back("! " + string(kPlace[first].name) + " is under siege: " + N(g_war.holds[first].siegeLeft) + " min left" + (under > 1 ? ", " + N(under - 1) + " more" : ""));
    for (; i < v.size(); ++i) {
        string l = v[i]; const size_t t = l.find("\t1 places"); if (t != string::npos) l = l.substr(0, t) + "\t1 place" + l.substr(t + 9);
        size_t k = l.find("War chest\t"); if (k != string::npos && !o.empty()) { o.back() += ", war chest " + l.substr(k + 10); continue; }
        k = l.find("Bounty on you\t"); if (k != string::npos && !o.empty()) { const string b = l.substr(k + 14); o.back() += ", bounty " + b.substr(0, b.find(',')); continue; }   // the side's own row says the rest
        if (!l.compare(0, 9, "Wars won\t") && !o.empty()) { if (g_war.wars) o.back() += ", wars won " + l.substr(9); continue; }
        if (!l.compare(0, 6, "Truce\t") && !o.empty()) { if (o.back().find("bounty") == string::npos) o.back() += ", truce " + l.substr(6); continue; }
        o.push_back(l);
    }
    return o;
}
void War_BuildPages()
{
    if (!g_warOn) return; static PageRow r[PAGE_ROWS_MAX]; int n = War_PlaceRows(r, PAGE_ROWS_MAX, false); Pages_Set(PAGE_EMPIRE, r, n);
    n = 0; { PageRow& p = Row(r, n, 0, "War level " + N(g_war.level)); Said(PAGE_WORD, p); for (const auto& l : WarNow()) Line(p.info, sizeof(p.info), l); int b = 0, e = 0; Fleet_Totals(&b, &e); Line(p.info, sizeof(p.info), "Captains beaten\t" + N(b)); }
    if (g_war.Won() && !g_war.on) { PageRow& p = Row(r, n, 1, "New war"); Said(PAGE_WORD, p); Line(p.info, sizeof(p.info), "# New war"); Line(p.info, sizeof(p.info), "Next war level\t" + N(war::Clamp(g_war.level + 1, 1, 10))); Line(p.info, sizeof(p.info), "All places go back to Spain, Britain and the pirates."); Line(p.info, sizeof(p.info), "Your captains stay with you."); Btn(p.a, "start a new war"); }
    for (int s = 0; s < war::POWERS; ++s) if (s != war::PLAYER) {
        PageRow& p = Row(r, n, kSideRow + s, string(war::PowerName(s)) + (g_war.truce[s] > 0 ? ": truce, " + N(g_war.truce[s]) + " min" : g_war.bounty[s] > 0 ? ": bounty " + N(g_war.bounty[s]) + " R" : "")); Said(PAGE_WORD, p); Line(p.info, sizeof(p.info), string("# ") + war::PowerName(s)); Line(p.info, sizeof(p.info), "Places\t" + N(g_war.Count(s)));
        const int b = g_war.bounty[s], tc = g_war.TruceCost(s), purse = Purse(); Line(p.info, sizeof(p.info), "Bounty on you\t" + N(b) + " R"); const int hl = war::War::HunterLevel(b); Line(p.info, sizeof(p.info), hl ? "! Hunters\tlevel " + N(hl) + " of 3" : string("Hunters\tnone"));
        if (g_war.truce[s] > 0) Line(p.info, sizeof(p.info), "* Truce\t" + N(g_war.truce[s]) + " min left"); if (purse >= 0) Line(p.info, sizeof(p.info), "You have\t" + N(purse) + " R"); if (tc > 0) Line(p.info, sizeof(p.info), "~ A truce stops sieges and hunters of this side for 60 minutes. Beating their ships ends it.");
        if (b > 0) Btn(p.a, "pay the bounty, " + N(b) + " R"); if (tc > 0) Btn(p.x, "truce, " + N(tc) + " R");
    }
    const char* t = ""; const int m = Fleet_NewsAt(-1, &t);
    for (int i = 0; i < m && n < PAGE_ROWS_MAX; ++i) { Fleet_NewsAt(i, &t); string s = t; PageRow& p = Row(r, n, 100 + i, Short(s)); Line(p.info, sizeof(p.info), i ? "# News" : "# Latest news"); Html(p.info, sizeof(p.info), "<br>%s", Esc(s).c_str()); }
    if (!m) { PageRow& p = Row(r, n, 100, "no news yet"); Line(p.info, sizeof(p.info), "# No news yet"); }
    Pages_Set(PAGE_WORD, r, n);
}
int War_Rows(PageRow* r, int cap) { Lock(); const int n = g_offerN < cap ? g_offerN : cap; memcpy(r, g_offer, sizeof(PageRow) * n); Unlock(); return n; }
bool War_Row(int row) { return row >= kWarRow; }
void War_PageAct(int tab, int row, char b) { Lock(); if (g_actN < 8) { g_acts[g_actN].tab = tab; g_acts[g_actN].row = row; g_acts[g_actN].b = b; ++g_actN; } Unlock(); }

// TestCommands=1: "war_place <place> <owner> <garrison> <supply>", "war_cap <captain> <power> <level> <grudge> <beaten>", "war_siege <place> <by> <strength> <minutes>", "war_post <captain> <place>",
// "war_take <type>" (accepts an offer of that type), "war_minutes <n>", "war_act <tab> <row> <a|x>", "war_haul", "war_repair", "war_wanted <steps>", "war_state"
bool War_TestCommand(const char* t)
{
    int a = 0, b = 0, c = 0, d = 0, e = 0; char k = 0; if (strncmp(t, "war_", 4) || !g_warOn) return false; auto pl = [](int p) { return p >= 0 && p < kPlaces; }; auto cp = [](int i) { return i >= 0 && i < (int)g_war.caps.size(); }; bool ok = true;
    if (sscanf_s(t, "war_place %d %d %d %d", &a, &b, &c, &d) == 4 && pl(a) && b >= 0 && b < war::POWERS) { vector<int> own; for (auto& h : g_war.holds) own.push_back(h.owner); own[a] = b; Drain(); g_war.SetSides(own); g_war.holds[a].garrison = war::Clamp(c, 0, 100); g_war.holds[a].supply = war::Clamp(d, 0, 100); SyncAll(); }
    else if (sscanf_s(t, "war_cap %d %d %d %d %d", &a, &b, &c, &d, &e) == 5 && cp(a) && b >= 0 && b < war::POWERS) { war::Cap& q = g_war.caps[a]; if (q.post >= 0) { for (int& s : g_war.holds[q.post].post) if (s == a) s = -1; q.post = -1; } q.power = b; q.level = war::Clamp(c, 1, 12); q.grudge = war::Clamp(d, 0, 5); q.beaten = e; q.state = war::READY; q.back = 0; SyncCap(a); }
    else if (sscanf_s(t, "war_siege %d %d %d %d", &a, &b, &c, &d) == 4 && pl(a) && b >= 0 && b < war::POWERS && b != g_war.holds[a].owner) { war::Hold& h = g_war.holds[a]; h.siegeBy = b; h.siegeCap = -1; h.siegeStr = war::Clamp(c, 1, 12); h.siegeLeft = d < 1 ? 1 : d; g_war.offers.clear(); }
    else if (sscanf_s(t, "war_post %d %d", &a, &b) == 2 && cp(a) && pl(b) && g_war.caps[a].state == war::READY) { war::Cap& q = g_war.caps[a]; if (q.post >= 0) for (int& s : g_war.holds[q.post].post) if (s == a) s = -1; q.post = b; q.power = g_war.holds[b].owner; g_war.holds[b].post[0] = a; SyncAll(); }
    else if (sscanf_s(t, "war_take %d", &a) == 1) { FleetNow f; ok = false; if (!g_war.on && Fleet_Now(&f)) { war::World w = NowWorld(f); w.busy = true; for (int i = 0; i < 400 && !ok; ++i) { g_war.offers.clear(); g_war.Second(w); for (size_t j = 0; j < g_war.offers.size(); ++j) if (g_war.offers[j].type == a) { KeepOffAll(); g_war.Accept((int)j); ok = true; break; } } } }
    else if (sscanf_s(t, "war_busy %d", &a) == 1) g_busyTest = a != 0;
    else if (sscanf_s(t, "war_minutes %d", &a) == 1 && a > 0 && a <= 600) { FleetNow f; if (Fleet_Now(&f)) { war::World w = NowWorld(f); w.busy = true; for (int i = 0; i < a * 60; ++i) g_war.Second(w); } }
    else if (sscanf_s(t, "war_act %d %d %c", &a, &b, &k, 1) == 3) { const Act q = { a, b, k }; Do(q); return true; }
    else if (sscanf_s(t, "war_bounty %d %d", &a, &b) == 2 && a >= 0 && a < war::POWERS && a != war::PLAYER) g_war.bounty[a] = war::Clamp(b, 0, 6000);
    else if (sscanf_s(t, "war_squad %d %d", &a, &b) == 2 && a >= 0 && a < war::POWERS && a != war::PLAYER && !g_squad && !g_war.on) { g_war.bounty[a] = war::Clamp(b, 250, 6000); g_war.chest[a] = 200; FleetNow f; if (Fleet_Now(&f)) { war::World w = NowWorld(f); w.busy = false; w.sea = true; w.wanted = 0; for (int i = 0; i < 1200 && !g_squad; ++i) { g_war.offers.clear(); g_war.Second(w); Drain(); } } ok = g_squad; }
    else if (sscanf_s(t, "war_held %d %d", &a, &b) == 2 && cp(a) && b >= 0 && b < war::POWERS && b != war::PLAYER) { war::Cap& q = g_war.caps[a]; q.state = war::HURT; q.held = b; q.back = 30; SyncCap(a); }
    else if (sscanf_s(t, "war_ransom %d", &a) == 1 && cp(a)) War_Ransom(a);
    else if (sscanf_s(t, "war_outfit %d", &a) == 1 && cp(a)) { g_posts = a; ok = War_PostAct(g_postBase + a * 32 + 30); }   // the row "outfit the ship"
    else if (sscanf_s(t, "war_spend %d", &a) == 1) Tick_RequestTake(a);
    else if (sscanf_s(t, "war_cap_state %d", &a) == 1 && cp(a)) { const war::Cap& q = g_war.caps[a]; Emit("war_cap", "info", "\"captain\":" + N(a) + ",\"power\":" + N(q.power) + ",\"level\":" + N(q.level) + ",\"state\":" + N(q.state) + ",\"held\":" + N(q.held) + ",\"post\":" + N(q.post) + ",\"truce\":[" + N(g_war.truce[0]) + "," + N(g_war.truce[1]) + "," + N(g_war.truce[3]) + "],\"garrison0\":" + N(g_war.holds[0].garrison)); }
    else if (!strcmp(t, "war_haul")) ok = g_war.Haul();
    else if (sscanf_s(t, "war_ally %d", &a) == 1 && cp(a)) { g_said = g_war.CallCaptain(a); ok = g_war.With(a) || g_said.find("no longer") != string::npos; Drain(); SyncCap(a); Emit("war_ally", ok ? "pass" : "fail", "\"captain\":" + N(a) + ",\"said\":" + Q(g_said)); }
    else if (sscanf_s(t, "war_rules %d", &a) == 1 && g_war.on) g_war.active.rules |= a & (war::NIGHT | war::STORM);
    else if (!strcmp(t, "war_repair")) Tick_RequestRepair();
    else if (sscanf_s(t, "war_hull %d", &a) == 1 && a >= 1 && a <= 1000) Tick_TestHull(a);
    else if (sscanf_s(t, "war_wanted %d", &a) == 1) Fleet_JobWanted(a);
    Drain(); g_wDirty = true; War_BuildPages(); BuildOffers();
    FleetNow f; GameNow g; const bool fn = Fleet_Now(&f), gn = Game_Now(&g); string s = "\"cmd\":" + Q(t) + ",\"on\":" + N(g_war.on) + ",\"contract\":" + Q(g_war.on ? g_war.Title(g_war.active) : "") + ",\"type\":" + N(g_war.on ? g_war.active.type : -1) + ",\"step\":" + N(g_war.step) + ",\"goal\":" + Q(g_goal) + ",\"ask\":" + N(g_ask) + ",\"mark\":" + (g_mark ? "[" + N((int)g_mx) + "," + N((int)g_my) + "]" : "0")
        + ",\"yours\":" + N(g_war.Count(war::PLAYER)) + ",\"done\":" + N(g_war.done) + ",\"failed\":" + N(g_war.failed) + ",\"level\":" + N(g_war.level) + ",\"target\":" + N(g_war.target) + ",\"offers\":" + N((int)g_war.offers.size()) + ",\"purse\":" + N(Tick_PurseSoon()) + ",\"squad\":" + N(g_squad) + ",\"owed\":" + N(g_owed) + ",\"wages\":" + N(g_war.Wages()) + ",\"unpaid\":" + N(g_war.unpaid) + ",\"bounty\":[" + N(g_war.bounty[0]) + "," + N(g_war.bounty[1]) + "," + N(g_war.bounty[3]) + "]";
    if (fn) { char x[160]; _snprintf_s(x, sizeof(x), _TRUNCATE, ",\"sea\":%d,\"deck\":%d,\"foot\":%d,\"x\":%.0f,\"y\":%.0f,\"wanted\":%d,\"played\":%u", f.sea, f.onDeck, f.foot, f.x, f.y, f.wanted, f.playS); s += x; } if (gn) s += string(",\"busy\":") + Q(Game_BusyText(g.busy)) + ",\"hull\":" + N((int)(g.hull * 100));
    Emit("war_state", ok ? "pass" : "fail", s); return true;
}
