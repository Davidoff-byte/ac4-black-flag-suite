#pragma once
// The maps made here, and which one is in the game. Files only (no game, no Windows), so asi/test/maps_test.cpp runs it anywhere.
//
// The game has one free place for an own map, and reads its file only when it starts. So one map is loaded; the others keep their
// built file beside them, and changing maps is a swap of files at the next start: no building, no copying of a gigabyte.
//   MapCreator\maps\<id>\        a map: own.txt, title.txt, ground.txt, placed.txt ... (the first one's id is "creator")
//   MapCreator\maps\<id>\ready\  its built files while another map is loaded
//   MapCreator\maps\wanted.txt   the map to load at the next start
//   MapCreator\maps\deleted\     deleted maps (can be brought back; their built files are thrown away)
//   MapCreator\templates\<kind>\ the built files of an untouched new map
//   Mods\MapCreatorMap\          the loaded map's built files, and map.txt: whose they are
// A save game can stand on the own map: a loaded map's file is replaced, and only taken away when the game got stuck loading it.
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <sstream>
#include <string>
#include <system_error>
#include <vector>

struct MapKind { const char* key; const char* name; const char* about; const char* own; const char* ground; };
// own: own.txt (forge, top cell, "own" object, more of "ground"); ground: ground.txt, one touch a line (SaveGround)
#include "map_kinds.h"

struct MapCard { std::string id, title; int pieces = 0, touches = 0; bool loaded = false, built = false, changed = false, pending = false, stuck = false; };   // changed: edits the built files lack; pending: a save the next start puts in; stuck: Edward was sent there and never arrived
struct MapDot { float x, y, r; bool land; std::string op; };   // r > 0: a touch of the ground, else a piece

class MapStore {
    using path = std::filesystem::path;
public:
    static constexpr const char* kForge = "DataPC_MapCreatorMap.forge";
    std::string aside;   // the map start() left out because it did not open
    path root, mod; std::function<void(const std::string&)> log = [](const std::string&) {};

    path dir(const std::string& id) const { return root / "maps" / id; }
    bool exists(const std::string& id) const { return good(id) && is(dir(id) / "own.txt"); }
    std::string loaded() const { if (!is(mod / kForge)) return ""; const std::string t = word(mod / "map.txt"); return t.empty() ? "creator" : t; }
    // the map the next start loads
    std::string wanted() const { const std::string w = word(root / "maps" / "wanted.txt"); return exists(w) ? w : loaded(); }
    bool want(const std::string& id) { if (!exists(id) || !built(id) || !put(root / "maps" / "wanted.txt", id)) return false; arrived(id); return true; }   // (asked for again: a map that got stuck may try once more)
    bool built(const std::string& id) const { return good(id) && (loaded() == id || is(dir(id) / "ready" / kForge) || is(fresh(id) / kForge)); }

    std::vector<MapCard> list() const {
        std::vector<MapCard> v; std::error_code e; const std::string in = loaded();
        for (std::filesystem::directory_iterator it(root / "maps", e), end; !e && it != end; it.increment(e)) {
            const std::string id = it->path().filename().string(); if (!exists(id)) continue;
            MapCard c; c.id = id; c.title = line(dir(id) / "title.txt"); if (c.title.empty()) c.title = "Map without a name";
            c.pieces = lines(dir(id) / "placed.txt"); c.touches = lines(dir(id) / "ground.txt"); c.loaded = id == in; c.built = built(id);
            c.stuck = is(dir(id) / "arriving"); c.pending = c.loaded && is(fresh(id) / kForge); c.changed = is(dir(id) / "changed") || is(dir(id) / "removed.txt") || c.pieces != number(dir(id) / "placed_saved.txt", 0) || c.touches != number(dir(id) / "ground_saved.txt", 0);
            v.push_back(c);
        }
        std::sort(v.begin(), v.end(), [](const MapCard& a, const MapCard& b) { return a.loaded != b.loaded ? a.loaded : order(a.id) < order(b.id); });
        return v;
    }

    // A new map; "" if it could not be made. Built at once when its template is there.
    std::string create(const MapKind& k) {
        const std::string id = freeId(); std::error_code e; std::filesystem::create_directories(dir(id), e); if (e) return "";
        const std::string g = k.ground; const int n = (int)std::count(g.begin(), g.end(), '\n');
        if (!put(dir(id) / "title.txt", freeTitle(k.name)) || !put(dir(id) / "ground.txt", g) || !put(dir(id) / "ground_saved.txt", std::to_string(n) + "\n") || !put(dir(id) / "placed_saved.txt", "0\n") ||
            !put(dir(id) / "edits.json", edits(k)) || !put(dir(id) / "own.txt", k.own)) { std::filesystem::remove_all(dir(id), e); return ""; }   // own.txt last: without it a folder is no map
        put(dir(id) / "kind.txt", k.key); link(root / "templates" / k.key, dir(id) / "ready"); log("maps: new " + id + " (" + k.key + ")" + (built(id) ? "" : ", to be built")); return id;
    }
    std::string copy(const std::string& from) {
        if (!exists(from)) return ""; const std::string id = freeId(); std::error_code e; std::filesystem::create_directories(dir(id), e); if (e) return "";
        for (std::filesystem::directory_iterator it(dir(from), e), end; !e && it != end; it.increment(e)) {
            const std::string f = it->path().filename().string(); if (!it->is_regular_file() || f == "own.txt" || f == "title.txt" || f == "arriving" || f == "build.log" || f.find(".new") != std::string::npos) continue;
            std::error_code c; std::filesystem::copy_file(it->path(), dir(id) / f, c); if (c) { std::filesystem::remove_all(dir(id), c); return ""; }
        }
        if (e || !put(dir(id) / "title.txt", freeTitle(line(dir(from) / "title.txt"))) || !put(dir(id) / "own.txt", all(dir(from) / "own.txt"))) { std::filesystem::remove_all(dir(id), e); return ""; }
        link(loaded() == from ? mod : is(fresh(from) / kForge) ? fresh(from) : dir(from) / "ready", dir(id) / "ready"); log("maps: " + id + " is a copy of " + from); return id;
    }
    // Sent to a map (a mark in its folder) and arrived (the mark goes). Still there at the next start: the map did not open.
    void leaving(const std::string& id) const { if (exists(id)) put(dir(id) / "arriving", "1\n"); }
    void stuck(const std::string& id) const { if (exists(id)) put(dir(id) / "arriving", "stuck\n"); }   // the loading screen never ended: the next start leaves this map out (start)
    bool isStuck(const std::string& id) const { return good(id) && word(dir(id) / "arriving") == "stuck"; }
    void arrived(const std::string& id) const { std::error_code e; if (good(id)) std::filesystem::remove(dir(id) / "arriving", e); }
    // Older versions: every save keeps backup\<id>\<date time>.ac4map (the map's own files in one) and the .json it was built from.
    std::vector<std::string> versions(const std::string& id) const {   // newest first
        std::vector<std::string> v; std::error_code e; if (!good(id)) return v;
        for (std::filesystem::directory_iterator it(root / "backup" / id, e), end; !e && it != end; it.increment(e)) if (it->path().extension() == ".ac4map" && is(std::filesystem::path(it->path()).replace_extension(".json"))) v.push_back(it->path().stem().string());
        std::sort(v.rbegin(), v.rend()); return v;
    }
    // One of them as a map of its own, to be built: the map it came from is left as it is.
    std::string openVersion(const std::string& from, const std::string& when) {
        const auto v = versions(from); if (std::find(v.begin(), v.end(), when) == v.end()) return "";
        const std::string id = unpack(all(root / "backup" / from / (when + ".ac4map")), all(root / "backup" / from / (when + ".json"))); if (!id.empty()) log("maps: " + id + " is " + from + " as it was " + when); return id;
    }
    // Map files in MapCreator\shared: what "Make a file to send to a friend" writes, and where a friend's file goes.
    std::vector<std::string> shared() const {
        std::vector<std::string> v; std::error_code e; for (std::filesystem::directory_iterator it(root / "shared", e), end; !e && it != end; it.increment(e)) if (it->path().extension() == ".ac4map" && v.size() < 200) try { v.push_back(it->path().stem().string()); } catch (...) {}   // (a name this PC's letters can't spell is passed over)
        std::sort(v.begin(), v.end()); return v;
    }
    // One of them as a map of its own, to be built. The file can come from anyone: only known parts, and a build list that is plain (plainEdits).
    std::string openShared(const std::string& name, const char*& why) {
        why = "That file could not be read"; const auto v = shared(); if (std::find(v.begin(), v.end(), name) == v.end()) return "";
        std::error_code e; const path f = root / "shared" / (name + ".ac4map"); if (std::filesystem::file_size(f, e) > (64u << 20) || e) return "";
        const std::string p = all(f); if (p.find("\n@@ own.txt ") == std::string::npos) { why = "That one was made on the Caribbean: open it in the Map Editor there"; return ""; }
        if (p.find("\n@@ edits.json ") == std::string::npos) { why = "Made with an older editor. Ask your friend to update and send it again"; return ""; }
        const std::string id = unpack(p, ""); if (!id.empty()) log("maps: " + id + " is " + name); return id;
    }
    // The build list of a stranger's map: texts may say anything, every other word is a name of the game's (they end up in file names).
    static bool plainEdits(const std::string& j) {
        std::string key; bool after = false; int depth = 0; if (j.empty() || j[0] != '{') return false;
        for (size_t i = 0; i < j.size(); ++i) {
            const char c = j[i]; if (c == '{' || c == '[') { if (++depth > 32) return false; } else if (c == '}' || c == ']') { if (--depth < 0) return false; }
            if (c == ',' || c == '{') after = false; else if (c == ':') after = true; if (c != '"') continue;
            std::string s; bool esc = false; for (++i; i < j.size() && j[i] != '"'; ++i) { if (j[i] == '\\') { esc = true; ++i; } if (i < j.size()) s += j[i]; } if (i >= j.size()) return false;
            if (!after) { if (esc) return false; key = s; continue; }
            if (key == "name" || key == "text" || key == "word" || key == "about" || key == "title" || key == "who") continue;
            if (esc || s.size() > 120 || s.find("..") != std::string::npos || std::any_of(s.begin(), s.end(), [](unsigned char q) { return q < 32 || strchr("/\\:*?\"<>|", q); })) return false;
        }
        return depth == 0;
    }
private:
    std::string unpack(const std::string& p, std::string js) {
        if (p.compare(0, 9, "AC4MAP 1\n")) return "";
        static const char* const known[] = { "own.txt", "placed.txt", "ground.txt", "settings.txt", "title.txt", "quest.txt", "start.txt", "edge.txt", "changes.txt", "edits.json", "placed_saved.txt", "ground_saved.txt", "removed.txt" };
        const bool friends = js.empty(); int savedP = -1, savedG = -1; std::vector<std::string> seen;
        std::vector<std::pair<std::string, std::string>> parts; std::string own, title;
        for (size_t at = 9; at < p.size();) {
            const size_t nl = p.find('\n', at); char fn[64] = {}; unsigned len = 0;
            if (nl == std::string::npos || sscanf(p.substr(at, nl - at).c_str(), "@@ %63s %u", fn, &len) != 2 || len > p.size() - nl - 1 || std::none_of(std::begin(known), std::end(known), [&](const char* k) { return !strcmp(k, fn); })) return "";
            const std::string b = p.substr(nl + 1, len); at = nl + 1 + len + 1; if (std::find(seen.begin(), seen.end(), fn) != seen.end()) return ""; seen.push_back(fn);
            if (!strcmp(fn, "own.txt")) own = b; else if (!strcmp(fn, "edits.json")) { if (friends) js = b; } else if (!strcmp(fn, "placed_saved.txt")) savedP = atoi(b.c_str()); else if (!strcmp(fn, "ground_saved.txt")) savedG = atoi(b.c_str()); else if (!strcmp(fn, "title.txt")) title = b.substr(0, b.find_first_of("\r\n")); else parts.push_back({ fn, b });
        }
        if (own.empty() || js.size() < 2 || (friends && (!plainOwn(own) || !plainEdits(js)))) return "";
        const std::string id = freeId(); std::error_code e; std::filesystem::create_directories(dir(id), e); bool good_ = !e;
        for (auto& q : parts) good_ = good_ && put(dir(id) / q.first, q.second);
        good_ = good_ && put(dir(id) / "edits.json", js) && put(dir(id) / "placed_saved.txt", std::to_string(saved(savedP, lines(dir(id) / "placed.txt"))) + "\n") && put(dir(id) / "ground_saved.txt", std::to_string(saved(savedG, lines(dir(id) / "ground.txt"))) + "\n") &&
            put(dir(id) / "title.txt", freeTitle(title)) && put(dir(id) / "own.txt", own);
        if (!good_) { std::filesystem::remove_all(dir(id), e); return ""; }
        return id;
    }
    static int saved(int said, int n) { return said < 0 || said > n ? n : said; }   // how many lines the build list has: all, unless the file says fewer
    static bool plainOwn(const std::string& t) {   // forge, its top cell, the "own" object: the first two are a file name and a cell name
        std::istringstream f(t); std::string a, b, c; for (auto* s : { &a, &b, &c }) { std::getline(f, *s); while (!s->empty() && (unsigned char)s->back() <= ' ') s->pop_back(); }
        auto plain = [](const std::string& s, const char* also) { return !s.empty() && s.size() < 100 && s.find("..") == std::string::npos && std::all_of(s.begin(), s.end(), [&](unsigned char q) { return isalnum(q) || strchr(also, q); }); };
        return plain(a, "_.") && a.size() > 6 && a.compare(a.size() - 6, 6, ".forge") == 0 && plain(b, "_") && !c.empty() && c[0] == '{' && plainEdits(c);
    }
public:
    bool rename(const std::string& id, const std::string& title) { return exists(id) && !title.empty() && put(dir(id) / "title.txt", title); }
    bool remove(const std::string& id) {
        if (!exists(id)) return false; std::error_code e; std::filesystem::create_directories(root / "maps" / "deleted", e);
        const path to = root / "maps" / "deleted" / id; std::filesystem::remove_all(to, e); std::filesystem::rename(dir(id), to, e);
        if (e) { log("maps: " + id + " not deleted: " + e.message()); return false; }
        std::filesystem::remove_all(to / "ready", e); std::filesystem::remove_all(to / "build", e); log("maps: deleted " + id); return true;
    }
    std::vector<MapCard> deleted() const {
        std::vector<MapCard> v; std::error_code e;
        for (std::filesystem::directory_iterator it(root / "maps" / "deleted", e), end; !e && it != end; it.increment(e))
            if (is(it->path() / "own.txt")) { MapCard c; c.id = it->path().filename().string(); c.title = line(it->path() / "title.txt"); if (c.title.empty()) c.title = "Map without a name"; v.push_back(c); }
        std::sort(v.begin(), v.end(), [](const MapCard& a, const MapCard& b) { return order(a.id) > order(b.id); }); return v;
    }
    bool restore(const std::string& id) {
        const path from = root / "maps" / "deleted" / id; if (!good(id) || !is(from / "own.txt") || std::filesystem::exists(dir(id))) return false;
        std::error_code e; std::filesystem::rename(from, dir(id), e); if (!e) log("maps: brought back " + id); return !e;
    }

    // At the start of the game, before anything reads the Mods folder: the wanted map's files take the place of the loaded one's.
    // Returns the map that is loaded then. If anything goes wrong the one that was loaded stays.
    std::string start() {
        const std::string mine = word(mod / "map.txt"); std::string have = loaded(); std::string to = word(root / "maps" / "wanted.txt"); if (!exists(to)) to = have.empty() ? mine : have;
        // A save game on a map that never finishes loading would lock the player out of the whole game: the map's file goes back
        // beside its map and another map takes its place. (Another one, not none: with no own map at all that save game does not
        // load either, tried 2026-12-28.)
        if (!have.empty() && to == have && isStuck(have)) {
            if (!move(mod, dir(have) / "ready")) { log("maps: " + have + " did not open and could not be put away"); return have; }
            std::error_code e; std::filesystem::remove(mod / "map.txt", e); aside = have; log("maps: " + have + " did not open last time, it is left out"); have.clear();
        }
        if (isStuck(to) && !have.empty()) return have;
        if (isStuck(to)) {
            to.clear(); for (auto& c : list()) if (to.empty() && c.built && !isStuck(c.id)) to = c.id;
            for (auto& k : kMapKinds) if (to.empty() && is(root / "templates" / k.key / kForge)) to = create(k);   // no other map: a new one
            if (!built(to)) { log("maps: no other map to put in its place"); return ""; }
        }
        if (have.empty() && !built(to)) for (auto& c : list()) if (c.built && !isStuck(c.id)) { to = c.id; break; }   // a swap that was cut off: any map rather than none
        if (to == have || !exists(to)) return have;
        const path from = is(fresh(to) / kForge) ? fresh(to) : dir(to) / "ready"; if (!is(from / kForge)) { log("maps: " + to + " is not built, " + have + " stays"); return have; }
        std::error_code e; std::filesystem::create_directories(mod, e);
        // a deleted map's files go to a place of their own until the new ones are in
        const path away = have.empty() ? path() : exists(have) ? dir(have) / "ready" : root / "maps" / "leaving";
        if (!have.empty() && !move(mod, away)) { log("maps: " + have + " could not be put away, it stays"); return have; }
        if (!move(from, mod)) { log("maps: " + to + " could not be put in, " + have + " stays"); if (!have.empty()) move(away, mod); return loaded(); }
        put(mod / "map.txt", to); if (!have.empty() && !exists(have)) std::filesystem::remove_all(away, e);
        std::filesystem::remove(from, e); std::filesystem::remove_all(dir(to) / "ready", e);   // an older build of it
        log("maps: " + to + " is loaded now (was " + (have.empty() ? "none" : have) + ")"); return to;
    }

    // A map just built without a template becomes the template: the next of its kind is there at once.
    void keepTemplate(const MapKind& k, const std::string& id) const { if (!is(root / "templates" / k.key / kForge)) link(fresh(id), root / "templates" / k.key); }
    std::vector<MapDot> dots(const std::string& id, size_t most) const {   // the map from above, for its picture
        std::vector<MapDot> v = dotsOf(all(dir(id) / "ground.txt")); float x, y;
        std::ifstream p(dir(id) / "placed.txt"); std::string q;
        while (std::getline(p, q)) { size_t a = q.find('|'); if (a != std::string::npos) a = q.find('|', a + 1); if (a != std::string::npos && sscanf(q.c_str() + a + 1, "%f %f", &x, &y) == 2) v.push_back({ x, y, 0, false, "" }); }
        if (v.size() > most && most) { std::vector<MapDot> f; for (size_t i = 0; i < most; ++i) f.push_back(v[i * v.size() / most]); return f; } return v;
    }
    static std::vector<MapDot> dotsOf(const std::string& ground) {
        std::vector<MapDot> v; std::istringstream g(ground); std::string t, op; float x, y, r, s, l; int st;
        while (g >> t >> op >> x >> y >> r >> s >> l >> st) if (t == "P" || op == "land" || op == "raise" || op == "hills" || op == "crags") v.push_back({ x, y, r, t != "P", op });
        return v;
    }
    bool start(const std::string& id, float at[3], float& turn) const {   // where Edward arrives: start.txt, else own.txt
        turn = 0; if (sscanf(all(dir(id) / "start.txt").c_str(), "%f %f %f %f", &at[0], &at[1], &at[2], &turn) == 4) return true;
        const std::string o = all(dir(id) / "own.txt"); const size_t a = o.find("\"start\":["), b = o.find("\"turn\":"); if (b != std::string::npos) turn = (float)atof(o.c_str() + b + 7);
        return a != std::string::npos && sscanf(o.c_str() + a + 9, "%f,%f,%f", &at[0], &at[1], &at[2]) == 3;
    }
    // edits.json of an untouched map: what ac4map.exe build-mod builds (the same shape SaveThread writes)
    static std::string edits(const MapKind& k) {
        std::string l[4]; { std::string o = k.own; size_t a = 0; for (auto& q : l) { const size_t b = o.find('\n', a); if (b == std::string::npos) break; q = o.substr(a, b - a); a = b + 1; } }
        std::string sc, pa; char t[160]; for (const char* c = k.ground; *c;) {
            char w[4], op[16]; float x, y, r, s, z; int st, n = 0; if (sscanf(c, "%3s %15s %f %f %f %f %f %d\n%n", w, op, &x, &y, &r, &s, &z, &st, &n) != 8 || !n) break; c += n;
            if (w[0] == 'P') { snprintf(t, sizeof t, "%s{\"x\":%.2f,\"y\":%.2f,\"radius\":%.2f,\"strength\":%.3f,\"kind\":\"%s\"}", pa.empty() ? "" : ",", x, y, r, s, op); pa += t; }
            else { snprintf(t, sizeof t, "%s{\"x\":%.2f,\"y\":%.2f,\"radius\":%.2f,\"strength\":%.3f,\"op\":\"%s\",\"level\":%.2f}", sc.empty() ? "" : ",", x, y, r, s, op, z); sc += t; } }
        return "{\"adds\":[],\"moves\":[],\"hides\":[],\"own\":" + l[2] + ",\"ground\":{" + l[3] + (l[3].empty() ? "" : ",") + "\"sculpt\":[" + sc + "],\"paint\":[" + pa + "]}}\n";
    }
    static int order(const std::string& id) { return id == "creator" ? 0 : id[0] == 'm' ? atoi(id.c_str() + 1) : 1 << 20; }

private:
    static const char* const* files() { static const char* const f[] = { kForge, "livetiles.txt", "edge.txt", "mapsettings.txt", nullptr }; return f; }   // the forge first: it decides
    path fresh(const std::string& id) const { return dir(id) / "build" / "Mods" / "MapCreatorMap"; }   // a save that the next start puts in
    static bool is(const path& p) { std::error_code e; return std::filesystem::is_regular_file(p, e); }
    static bool good(const std::string& id) { return !id.empty() && id.size() < 32 && id != "editor" && id != "deleted" && id != "leaving" && std::all_of(id.begin(), id.end(), [](unsigned char c) { return isalnum(c) || c == '_' || c == '-'; }); }
    static std::string all(const path& p) { std::ifstream f(p, std::ios::binary); return { std::istreambuf_iterator<char>(f), {} }; }
    static std::string line(const path& p) { std::ifstream f(p); std::string s; std::getline(f, s); while (!s.empty() && (unsigned char)s.back() <= ' ') s.pop_back(); return s; }
    static std::string word(const path& p) { std::ifstream f(p); std::string s; f >> s; return s; }
    static int number(const path& p, int none) { std::ifstream f(p); int n; return f >> n ? n : none; }
    static int lines(const path& p) { std::ifstream f(p); std::string s; int n = 0; while (std::getline(f, s)) n += !s.empty(); return n; }
    static bool put(const path& p, const std::string& s) {   // beside it, then in its place
        const path t = p.string() + ".new"; { std::ofstream f(t, std::ios::binary); f << s; f.close(); if (!f) return false; }
        std::error_code e; std::filesystem::rename(t, p, e); return !e;
    }
    // All of a build's files from one folder to another. The forge first; if that fails nothing has moved.
    bool move(const path& a, const path& b) {
        std::error_code e; std::filesystem::create_directories(b, e);
        for (auto f = files(); *f; ++f) {
            if (!is(a / *f)) { if (f != files()) std::filesystem::remove(b / *f, e); continue; }
            std::filesystem::rename(a / *f, b / *f, e); if (e) { log("maps: " + (a / *f).string() + ": " + e.message()); if (f == files()) return false; }
        }
        return true;
    }
    // The same built files under a second name (a build is replaced, never changed, so they can be shared).
    static void link(const path& a, const path& b) {
        if (!is(a / kForge)) return; std::error_code e; std::filesystem::create_directories(b, e);
        for (auto f = files(); *f; ++f) if (is(a / *f)) { std::filesystem::create_hard_link(a / *f, b / *f, e); if (e && f == files()) { std::filesystem::remove_all(b, e); return; } if (e) std::filesystem::copy_file(a / *f, b / *f, e); }
    }
    std::string freeId() const { for (int n = 2;; ++n) { const std::string id = "m" + std::to_string(n); std::error_code e; if (!std::filesystem::exists(dir(id), e) && !std::filesystem::exists(root / "maps" / "deleted" / id, e) && !std::filesystem::exists(root / "backup" / id, e)) return id; } }
    std::string freeTitle(std::string t) const {
        if (t.empty()) t = "Map"; const auto v = list(); auto used = [&](const std::string& q) { return std::any_of(v.begin(), v.end(), [&](const MapCard& c) { return c.title == q; }); };
        if (!used(t)) return t; size_t e = t.size(); while (e && isdigit((unsigned char)t[e - 1])) --e; if (e && e < t.size() && t[e - 1] == ' ') t.resize(e - 1);
        for (int n = 2;; ++n) if (const std::string q = t + " " + std::to_string(n); !used(q)) return q;
    }
};
