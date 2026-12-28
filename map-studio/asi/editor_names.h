#pragma once
// The Library's shelves: a readable name for each piece, and the kind it is under. Pure text, tested by asi/test/names_test.cpp.
// "SF_Dt_Floor01D" and "SF_Dt_Floor02A" are one tile, "Floor", with two looks: the game's own numbers say nothing to a player.
#include <ctype.h>
#include <initializer_list>
#include <string.h>
#include <string>
#include <vector>

enum LibCat { cRecent, cGround, cNature, cBuildings, cHarbour, cProps, cPeople, cShips, cSets, cQuest, cCats };
static const char* const kCatNames[cCats] = { "Recent", "Ground", "Nature", "Buildings", "Harbour", "Things", "People and animals", "Ships", "My sets", "Quest items" };

inline std::vector<std::string> NameWords(const std::string& n) {   // "WoodenFence 01A (Havana)" -> wooden, fence, 01A
    std::string s = n; const size_t p = s.rfind(" ("); if (p != std::string::npos && s.back() == ')') s.resize(p);
    std::vector<std::string> w; std::string cur;
    auto end = [&] { if (!cur.empty()) w.push_back(cur); cur.clear(); };
    for (size_t i = 0; i < s.size(); ++i) {
        const unsigned char c = s[i], q = i ? s[i - 1] : 0, x = i + 1 < s.size() ? s[i + 1] : 0;
        if (!isalnum(c) && c != '\'') { end(); continue; }
        const bool digits = !cur.empty() && isdigit((unsigned char)cur[0]);
        if (!cur.empty() && ((isdigit(c) && !digits) || (isupper(c) && islower(q) && !digits) || (isupper(c) && isupper(q) && islower(x) && !digits && cur.size() > 1))) end();
        cur += (char)c;
    }
    end(); return w;
}
inline std::string LowerWord(std::string w) { for (auto& c : w) c = (char)tolower((unsigned char)c); return w; }
inline std::string FriendlyName(const std::string& n) {
    static const char* const code[] = { "mf", "sf", "ng", "sr", "dt", "ph", "pg", "sq", "gen", "cn", "nan", "bld", "prop", "gp", "tw", "nav", "mod", "module", "always", "int", "st", "fc", "f", "t", "a", "b", "c", "d", "v", "m" };
    static const char* const place[] = { "ambre", "bahia", "navassa", "jiguey", "charlotte", "juan", "kingston", "havana", "nassau", "mayan", "cayman", "tortuga", "principe", "africa", "campanario" };
    static const char* const say[][2] = { { "dmg", "broken" }, { "scafolding", "scaffolding" }, { "med", "medium" }, { "bg", "big" }, { "stjuan", "Juan" } };
    std::string out;
    for (auto& raw : NameWords(n)) {
        std::string w = LowerWord(raw); if (isdigit((unsigned char)w[0])) { if (w.find('x') == std::string::npos && !(w.size() <= 3 && w.back() == 'm')) continue; }
        bool drop = false; for (auto c : code) if (w == c) drop = true; if (drop) continue;
        for (auto& y : say) if (w == y[0]) w = y[1];
        for (auto p : place) if (w == p) w[0] = (char)toupper((unsigned char)w[0]);
        out += (out.empty() ? "" : " ") + w;
    }
    if (out.empty()) return n;
    out[0] = (char)toupper((unsigned char)out[0]); return out;
}
// Pieces that build nothing: markers and blockers the game's own makers used.
inline bool HiddenPiece(const std::string& n) {
    for (const char* k : { "Blocker", "blocker", "BLOCKER", "Placeholder", "PlaceHolder", "PLACEHOLDER", "Collectible", "COLLECTIBLE" }) if (strstr(n.c_str(), k)) return true;
    return false;
}
// What belongs on a wall: put against one it turns to face away from it.
inline bool HangsOnWall(const std::string& n) {
    bool yes = false;
    for (auto& raw : NameWords(n)) { const std::string w = LowerWord(raw);
        for (auto q : { "ceiling", "floor", "ground", "climb", "pole", "beam", "torchere", "corner", "stage", "roof", "stand", "post", "house", "mansion", "wall0" }) if (w.compare(0, strlen(q), q) == 0) return false;
        for (auto q : { "lantern", "lamp", "torch", "tiki", "sign", "awning", "shutter", "window", "balcony", "candle", "chandelier", "banner", "hanging", "carpet", "painting" }) if (w.compare(0, strlen(q), q) == 0) yes = true; }
    return yes;
}
inline LibCat PieceKind(const std::string& n) {   // for the Objects tab, which held all of these in one list
    auto any = [&](std::initializer_list<const char*> k) { for (auto& raw : NameWords(n)) { const std::string w = LowerWord(raw); for (auto q : k) if (w.compare(0, strlen(q), q) == 0) return true; } return false; };
    if (n.compare(0, 8, "Sound - ") == 0) return cProps;
    if (any({ "dock", "boat", "rowboat", "pier", "harbo", "mast", "net", "anchor", "buoy", "shipyard", "naval", "wreck", "rampart", "crane" })) return cHarbour;
    if (any({ "crate", "barrel", "sack", "table", "chair", "bench", "chest", "lantern", "bed", "pot", "cart", "cage", "bundle", "rope", "bottle", "mug", "candle", "chandelier", "statue", "rug", "cloth", "basket", "cannon", "gun", "rack", "sign", "flag", "debris", "rubble", "skeleton", "body", "manuscript", "bell", "treasure", "cargo" })) return cProps;
    if (any({ "house", "roof", "wall", "mansion", "door", "stair", "tower", "church", "temple", "pillar", "awning", "balcony", "extension", "floor", "tavern", "ware", "gate", "arch", "window", "facade", "chimney", "beam", "platform", "bridge", "barrack", "fence", "ruin", "building", "room", "tent", "ceiling", "terrace", "plank", "ladder", "scaf", "hall", "corridor", "tomb", "altar", "column", "store", "storage", "prison", "pub", "rail", "support", "base", "stand", "entrance", "campanario", "firstfloor", "shed", "hut", "wooden", "elevator", "court", "plantation", "brick", "foundation", "corner" })) return cBuildings;
    if (any({ "rock", "stone", "cave", "cenote", "seabed", "cliff" })) return cNature;
    if (any({ "shrub", "stalking", "trunk", "log", "leaf", "leaves", "jungle", "branch", "log", "hide", "coral", "seaweed", "root" })) return cNature;
    return cProps;
}
