// The store of maps, on real files in a temporary folder.   g++ -std=c++17 maps_test.cpp -o maps_test && ./maps_test
//   maps_test edits <kind>   writes the edits.json of an untouched map of that kind (for building templates)
#include <math.h>
#include <string.h>
#include "../maps.h"
namespace fs = std::filesystem;
static int bad, n; static void ok(bool c, const char* w) { ++n; if (!c) { ++bad; printf("WRONG: %s\n", w); } }
static void put(const fs::path& p, const std::string& s) { fs::create_directories(p.parent_path()); std::ofstream(p, std::ios::binary) << s; }
static std::string get(const fs::path& p) { std::ifstream f(p, std::ios::binary); return { std::istreambuf_iterator<char>(f), {} }; }
int main(int c, char** a) {
    if (c == 3 && !strcmp(a[1], "edits")) { for (auto& k : kMapKinds) if (!strcmp(k.key, a[2])) { fputs(MapStore::edits(k).c_str(), stdout); return 0; } return 1; }
    const fs::path t = fs::temp_directory_path() / "maps_test"; fs::remove_all(t); const char* F = MapStore::kForge;
    MapStore s; s.root = t / "MapCreator"; s.mod = t / "Mods" / "MapCreatorMap"; s.log = [](const std::string&) {};
    // as it is on the PC today: one map in maps\creator, installed, no map.txt
    put(s.dir("creator") / "own.txt", "DataPC_Cozumel.forge\nCell00340\n{}\n\n"); put(s.dir("creator") / "title.txt", "Pirate Cove\n"); put(s.dir("creator") / "ground.txt", "S land 1 2 3 1 2 1\nP sand 1 2 3 1 0 1\n");
    put(s.dir("creator") / "ground_saved.txt", "1\n"); put(s.dir("creator") / "placed.txt", "Barrel|A1|1 2 3 90|1 0 0 0 0 1 0 0 0 0 1 0 1 2 3 1|Cell1\n"); put(s.dir("creator") / "placed_saved.txt", "1\n");
    fs::create_directories(s.dir("editor") / "CaribbeanSea"); put(s.mod / F, "OLD"); put(s.mod / "livetiles.txt", "oldtiles"); put(s.mod / "edge.txt", "oldedge");
    ok(s.loaded() == "creator" && s.start() == "creator" && get(s.mod / F) == "OLD", "nothing asked: nothing moves");
    { auto l = s.list(); ok(l.size() == 1 && l[0].title == "Pirate Cove" && l[0].loaded && l[0].built && l[0].changed && l[0].pieces == 1 && l[0].touches == 2, "the one map, with changes"); auto d = s.dots("creator", 100); ok(d.size() == 3 && d[0].land && !d[1].land && d[2].r == 0 && d[2].x == 1 && d[2].y == 2, "its picture"); }
    // new maps
    put(s.root / "templates" / "island" / F, "ISL"); put(s.root / "templates" / "island" / "livetiles.txt", "isltiles");
    const std::string m = s.create(kMapKinds[0]), q = s.create(kMapKinds[0]), u = s.create(kMapKinds[1]);
    ok(m == "m2" && q == "m3" && u == "m4" && s.built(m) && s.built(q) && !s.built(u), "made: with and without a template");
    { auto l = s.list(); ok(l.size() == 4 && l[1].title == "Small island" && l[2].title == "Small island 2" && l[3].title == "Open sea" && !l[1].changed && !l[1].loaded, "their names"); }
    ok(!s.want(u) && !s.want("nothing") && !s.want("..") && s.wanted() == "creator", "only a built map can be asked for");
    { float a[3], d; ok(s.start(m, a, d) && a[0] == 40 && a[2] == 3.5f && d == 0 && !s.start("creator", a, d), "where Edward arrives"); }
    // switching
    ok(s.want(m) && s.wanted() == m && s.start() == m && s.loaded() == m && get(s.mod / F) == "ISL" && get(s.mod / "livetiles.txt") == "isltiles" && !fs::exists(s.mod / "edge.txt"), "the new map goes in, without the old one's edge");
    ok(get(s.dir("creator") / "ready" / F) == "OLD" && get(s.dir("creator") / "ready" / "edge.txt") == "oldedge" && s.built("creator"), "the old one is kept beside its map");
    ok(s.start() == m && get(s.root / "templates" / "island" / F) == "ISL" && get(s.dir(q) / "ready" / F) == "ISL", "again: nothing; the template and the other map keep theirs");
    // a save of the loaded map, then away and back: the new build comes in
    put(s.dir(m) / "build" / "Mods" / "MapCreatorMap" / F, "ISL-NEW"); ok(s.list()[0].id == m && s.list()[0].pending, "a save waits for the next start");
    ok(s.want("creator") && s.start() == "creator" && get(s.mod / F) == "OLD" && get(s.mod / "edge.txt") == "oldedge", "back to the first");
    ok(s.want(m) && s.start() == m && get(s.mod / F) == "ISL-NEW" && !fs::exists(s.dir(m) / "ready"), "the newest build is the one that loads");
    // copy, rename
    const std::string k = s.copy("creator"); ok(k == "m5" && s.built(k) && get(s.dir(k) / "ground.txt") == get(s.dir("creator") / "ground.txt") && s.list().back().title == "Pirate Cove 2", "copy"); ok(s.rename(k, "Cove two") && !s.rename(k, "") && s.list().back().title == "Cove two", "rename");
    { put(s.dir(k) / "placed.txt", ""); ok(get(s.dir("creator") / "placed.txt").size() > 5, "a copy is its own"); }
    // delete: the loaded map's file stays until another takes its place (a save may stand on it)
    ok(s.remove(m) && !s.exists(m) && s.loaded() == m && s.start() == m && get(s.mod / F) == "ISL-NEW", "the loaded map deleted: its file stays in the game"); ok(s.deleted().size() == 1 && s.deleted()[0].title == "Small island", "it is among the deleted");
    ok(s.want(q) && s.start() == q && get(s.mod / F) == "ISL" && !fs::exists(s.root / "maps" / "leaving" / F) && !fs::exists(s.dir(m)), "another takes its place"); ok(s.restore(m) && s.exists(m) && !s.built(m) && s.deleted().empty(), "brought back: to be built again");
    ok(s.create(kMapKinds[1]) == "m6", "a number is never used twice"); ok(s.remove(u) && s.create(kMapKinds[1]) == "m7", "nor after deleting");
    // trouble: the wanted files are gone; a swap cut off half way; no maps at all
    ok(s.want("creator"), "ask"); fs::remove(s.dir("creator") / "ready" / F); ok(s.start() == q && get(s.mod / F) == "ISL", "not there: the loaded one stays");
    fs::rename(s.mod / F, s.dir(q) / "ready.tmp"); fs::create_directories(s.dir(q) / "ready"); fs::rename(s.dir(q) / "ready.tmp", s.dir(q) / "ready" / F); ok(s.loaded().empty() && !s.start().empty() && fs::exists(s.mod / F), "cut off: a map is in the game again");
    { MapStore e; e.root = t / "none"; e.mod = t / "none" / "Mods" / "MapCreatorMap"; ok(e.start().empty() && e.list().empty() && e.create(kMapKinds[1]) == "m2", "from nothing"); e.keepTemplate(kMapKinds[1], "m2"); put(e.dir("m2") / "build" / "Mods" / "MapCreatorMap" / F, "SEA"); e.keepTemplate(kMapKinds[1], "m2"); ok(e.built(e.create(kMapKinds[1])) && e.start() == "m2" && get(e.mod / F) == "SEA", "the first build is the next one's template"); }
    {   // an older version as a map of its own; a map that never opened
        const std::string own = "DataPC_Cozumel.forge\nCell1\n{}\n\n", gr = "S land 1 2 3 1 2 1\n", pk = "AC4MAP 1\n@@ own.txt " + std::to_string(own.size()) + "\n" + own + "\n@@ ground.txt " + std::to_string(gr.size()) + "\n" + gr + "\n@@ title.txt 5\nCove\n\n";
        const fs::path b = s.root / "backup" / q; put(b / "2026-12-28 10.00.00.ac4map", pk); put(b / "2026-12-28 10.00.00.json", "{\"adds\":[]}"); put(b / "2026-12-28 11.00.00.ac4map", pk); put(b / "bad.ac4map", "AC4MAP 1\n@@ ..\\x 1\na\n"); put(b / "bad.json", "{}");
        ok(s.versions(q).size() == 2 && s.versions("..").empty(), "versions: only those that can be built"); const std::string o = s.openVersion(q, "2026-12-28 10.00.00");
        ok(!o.empty() && !s.built(o) && get(s.dir(o) / "own.txt") == own && get(s.dir(o) / "ground.txt") == gr && get(s.dir(o) / "edits.json") == "{\"adds\":[]}", "an older version opened"); for (auto& x : s.list()) if (x.id == o) ok(x.title == "Cove" && !x.changed && x.touches == 1, "with nothing unsaved");
        ok(s.openVersion(q, "bad").empty() && s.openVersion(q, "2026-12-28 11.00.00").empty(), "a damaged one, or one without its build file, is not");
        auto stuck = [&](const std::string& i) { for (auto& x : s.list()) if (x.id == i) return x.stuck; return false; }; s.leaving(o); const bool a1 = stuck(o); const std::string cp = s.copy(o); const bool a2 = stuck(cp); s.arrived(o); ok(a1 && !a2 && !stuck(o), "sent there, and arrived"); }
    {   // a friend's file as a map of its own
        auto part = [](const std::string& f, const std::string& b) { return "@@ " + f + " " + std::to_string(b.size()) + "\n" + b + "\n"; };
        const std::string own = "DataPC_Cozumel.forge\nCell1\n{\"like\":\"Cozumel\"}\n\n", pl = "a|1\nb|2\nc|3\n", js = "{\"adds\":[{\"into\":\"Cell1\",\"name\":\"My \\\"best\\\" C:/x\"}]}";
        auto file = [&](const std::string& o, const std::string& j) { return "AC4MAP 1\n" + part("own.txt", o) + part("placed.txt", pl) + part("title.txt", "Cove") + (j.empty() ? "" : part("edits.json", j)) + part("placed_saved.txt", "2\n") + part("removed.txt", "1\n"); };
        const fs::path d = s.root / "shared"; const char* why = ""; ok(s.shared().empty() && s.openShared("x", why).empty(), "no files yet");
        put(d / "good.ac4map", file(own, js)); put(d / "old.ac4map", file(own, "")); put(d / "sea.ac4map", "AC4MAP 1\n" + part("placed.txt", pl)); put(d / "note.txt", "x");
        ok(s.shared().size() == 3 && s.shared()[0] == "good", "only map files are offered");
        const std::string g = s.openShared("good", why); ok(!g.empty() && get(s.dir(g) / "edits.json") == js && get(s.dir(g) / "own.txt") == own && get(s.dir(g) / "placed.txt") == pl && get(s.dir(g) / "placed_saved.txt") == "2\n" && !s.built(g), "opened, to be built");
        for (auto& x : s.list()) if (x.id == g) ok(x.changed && x.title.compare(0, 4, "Cove") == 0, "the piece after its last save is told apart");
        ok(s.openShared("old", why).empty() && strstr(why, "older"), "from an older editor: said"); ok(s.openShared("sea", why).empty() && strstr(why, "Caribbean"), "a Caribbean one: said"); ok(s.openShared("../shared/good", why).empty(), "no paths");
        const size_t before = s.list().size(); int k = 0;
        for (const std::string& bad_ : { file("..\\x.forge\nCell1\n{}\n", js), file("C:x.forge\nCell1\n{}\n", js), file(own, "{\"adds\":[{\"from\":\"..\\\\x\"}]}"), file(own, "{\"adds\":[{\"from\":\"a/b\"}]}"), file(own, "{\"adds\":[{\"datafile\":\"C:x\"}]}"), file(own, "{\"adds\":["), file(own, "[]"), file(own, js) + part("own.txt", own), file(own, js) + part("maps.txt", "x"), file(own, js) + "@@ start.txt 999\n", file("DataPC_A.forge\nCell1\n{\"like\":\"../a\"}\n", js) }) {
            put(d / "bad.ac4map", bad_); ok(s.openShared("bad", why).empty(), ("turned away " + std::to_string(k++)).c_str()); }
        ok(s.list().size() == before, "and nothing is left behind"); for (auto& kd : kMapKinds) ok(MapStore::plainEdits(MapStore::edits(kd)), "the kinds' own lists are plain");
        for (int i = 2; i < c; ++i) ok(MapStore::plainEdits(get(a[i])), a[i]);
    }
    {   // the loaded map never finished loading: the next start leaves it out, and it can be asked for again
        const std::string in = s.loaded(); s.want(in); s.leaving(in); ok(s.start() == in, "killed on the way: it stays"); s.stuck(in); const std::string st = s.start();
        ok(s.isStuck(in) && !st.empty() && st != in && s.loaded() == st && fs::exists(s.mod / F) && s.aside == in && fs::exists(s.dir(in) / "ready" / F), "stuck: another map takes its place"); ok(s.start() == st && s.built(in), "and stays at the start after that");
        ok(s.want(in) && !s.isStuck(in) && s.start() == in && s.loaded() == in, "asked for again: loaded");
        MapStore o; o.root = t / "one"; o.mod = t / "one" / "Mods" / "MapCreatorMap"; put(o.root / "templates" / "island" / F, "ISL"); const std::string a = o.create(kMapKinds[0]); o.want(a); ok(o.start() == a, "one map only"); o.stuck(a); const std::string b = o.start(); ok(!b.empty() && b != a && o.loaded() == b && o.list().size() == 2 && get(o.mod / F) == "ISL", "stuck: a new one takes its place"); ok(o.start() == b && o.list().size() == 2, "once"); }
    for (auto& kd : kMapKinds) { const std::string j = MapStore::edits(kd); int d = 0; bool fine = true; for (char ch : j) { d += ch == '{' || ch == '['; d -= ch == '}' || ch == ']'; if (d < 0) fine = false; } const std::string g = kd.ground; size_t w = 0, at = 0; while ((at = j.find("\"radius\"", at)) != std::string::npos) ++w, ++at; ok(fine && !d && (size_t)std::count(g.begin(), g.end(), '\n') == w, kd.key); }
    fs::remove_all(t); printf("maps: %d checks, %d wrong\n", n, bad); return bad != 0;
}
