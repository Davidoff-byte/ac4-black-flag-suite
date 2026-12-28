// See page_builder_v2.h. The page is an edit of a few menu records of the game. page.dat holds only our changes and says which
// records they apply to; the records are read from the player's own archives. The result must have the tested hash, or it is not
// written. A changed page needs a new page.dat (..\tools\make_page_dat_v2.py), not a change here.
#include "page_builder_v2.h"
#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <exception>
#include <map>
#include <memory>
#include <stdexcept>
#include <vector>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace {
typedef std::vector<uint8_t> Bytes;
const uint64_t kMagic = 0x1004FA9957FBAA33ULL;
const int kSlots = 5000, kSetAt = 1094, kHeadAt = 0x41A;
const size_t kMaxRead = 64u << 20;   // far above any record used here

[[noreturn]] void Fail(const std::string& why) { throw std::runtime_error(why); }

// ---- files
#ifdef _WIN32
const wchar_t kSep = L'\\';
struct File {
    HANDLE h;
    explicit File(const PagePath& p)
        : h(CreateFileW(p.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr)) {}
    ~File() { if (ok()) CloseHandle(h); }
    bool ok() const { return h != INVALID_HANDLE_VALUE; }
    int64_t size() const { LARGE_INTEGER n; return GetFileSizeEx(h, &n) ? n.QuadPart : -1; }
    bool read(int64_t at, uint8_t* to, size_t n) {
        LARGE_INTEGER p; p.QuadPart = at;
        if (!SetFilePointerEx(h, p, nullptr, FILE_BEGIN)) return false;
        while (n) { DWORD k = 0; if (!ReadFile(h, to, (DWORD)n, &k, nullptr) || !k) return false; to += k; n -= k; }
        return true;
    }
private:
    File(const File&); File& operator=(const File&);
};
bool WriteWhole(const PagePath& path, const Bytes& b) {
    const PagePath tmp = path + L".tmp";
    HANDLE h = CreateFileW(tmp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    DWORD k = 0; const bool ok = WriteFile(h, b.data(), (DWORD)b.size(), &k, nullptr) && k == b.size();
    CloseHandle(h);
    if (ok) SetFileAttributesW(path.c_str(), FILE_ATTRIBUTE_NORMAL);   // a read-only old page can't be replaced; fails harmlessly if there is none
    if (ok && MoveFileExW(tmp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) return true;
    DeleteFileW(tmp.c_str()); return false;
}
void Remove(const PagePath& path) { SetFileAttributesW(path.c_str(), FILE_ATTRIBUTE_NORMAL); DeleteFileW(path.c_str()); }
#else
const char kSep = '/';
struct File {
    FILE* f;
    explicit File(const PagePath& p) : f(fopen(p.c_str(), "rb")) {}
    ~File() { if (f) fclose(f); }
    bool ok() const { return f != nullptr; }
    int64_t size() const { fseeko(f, 0, SEEK_END); return ftello(f); }
    bool read(int64_t at, uint8_t* to, size_t n) { return !fseeko(f, at, SEEK_SET) && fread(to, 1, n, f) == n; }
};
bool WriteWhole(const PagePath& path, const Bytes& b) {
    const PagePath tmp = path + ".tmp"; FILE* f = fopen(tmp.c_str(), "wb"); if (!f) return false;
    const bool ok = fwrite(b.data(), 1, b.size(), f) == b.size();
    if (fclose(f) == 0 && ok && !rename(tmp.c_str(), path.c_str())) return true;
    remove(tmp.c_str()); return false;
}
void Remove(const PagePath& path) { remove(path.c_str()); }
#endif

// ---- bounds-checked reads and writes (x86 is little-endian)
void Need(const Bytes& b, size_t at, size_t n) { if (at > b.size() || n > b.size() - at) Fail("a menu file has an unexpected layout"); }
template <class T> T Get(const Bytes& b, size_t at) { Need(b, at, sizeof(T)); T v; memcpy(&v, &b[at], sizeof v); return v; }
template <class T> void Set(Bytes& b, size_t at, T v) { Need(b, at, sizeof(T)); memcpy(&b[at], &v, sizeof v); }
template <class T> void Add(Bytes& b, T v) { const uint8_t* p = (const uint8_t*)&v; b.insert(b.end(), p, p + sizeof v); }
void AddAll(Bytes& b, const Bytes& v) { b.insert(b.end(), v.begin(), v.end()); }
void AddText(Bytes& b, const std::string& v) { b.insert(b.end(), v.begin(), v.end()); }
Bytes Cut(const Bytes& b, size_t at, size_t n) { Need(b, at, n); return Bytes(b.begin() + at, b.begin() + at + n); }
void Put(Bytes& b, size_t at, const void* v, size_t n) { Need(b, at, n); if (n) memcpy(&b[at], v, n); }

Bytes ReadAt(File& f, int64_t at, int64_t n) {
    const int64_t size = f.size();
    if (at < 0 || n < 0 || n > (int64_t)kMaxRead || at > size || n > size - at) Fail("a game archive is damaged or of another version");
    Bytes b((size_t)n); if (n && !f.read(at, b.data(), b.size())) Fail("a game archive could not be read");
    return b;
}

// ---- SHA-256
std::string Hex(const Bytes& in) {
    static const uint32_t K[64] = {
        0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,
        0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,
        0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,
        0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
        0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,
        0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2 };
    uint32_t h[8] = { 0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19 };
    Bytes m(in); const uint64_t bits = (uint64_t)in.size() * 8;
    m.push_back(0x80); while (m.size() % 64 != 56) m.push_back(0);
    for (int i = 7; i >= 0; --i) m.push_back((uint8_t)(bits >> (8 * i)));
#define PAGE_ROR(x, n) (((x) >> (n)) | ((x) << (32 - (n))))
    for (size_t o = 0; o < m.size(); o += 64) {
        uint32_t w[64], s[8]; memcpy(s, h, sizeof s);
        for (int i = 0; i < 16; ++i) w[i] = (uint32_t)m[o+4*i] << 24 | (uint32_t)m[o+4*i+1] << 16 | (uint32_t)m[o+4*i+2] << 8 | m[o+4*i+3];
        for (int i = 16; i < 64; ++i)
            w[i] = w[i-16] + (PAGE_ROR(w[i-15],7) ^ PAGE_ROR(w[i-15],18) ^ (w[i-15] >> 3)) + w[i-7] + (PAGE_ROR(w[i-2],17) ^ PAGE_ROR(w[i-2],19) ^ (w[i-2] >> 10));
        for (int i = 0; i < 64; ++i) {
            const uint32_t a = s[7] + (PAGE_ROR(s[4],6) ^ PAGE_ROR(s[4],11) ^ PAGE_ROR(s[4],25)) + ((s[4] & s[5]) ^ (~s[4] & s[6])) + K[i] + w[i];
            const uint32_t b = (PAGE_ROR(s[0],2) ^ PAGE_ROR(s[0],13) ^ PAGE_ROR(s[0],22)) + ((s[0] & s[1]) ^ (s[0] & s[2]) ^ (s[1] & s[2]));
            s[7] = s[6]; s[6] = s[5]; s[5] = s[4]; s[4] = s[3] + a; s[3] = s[2]; s[2] = s[1]; s[1] = s[0]; s[0] = a + b;
        }
        for (int i = 0; i < 8; ++i) h[i] += s[i];
    }
#undef PAGE_ROR
    std::string t; for (int i = 0; i < 8; ++i) for (int k = 28; k >= 0; k -= 4) t += "0123456789abcdef"[(h[i] >> k) & 15];
    return t;
}

// ---- the game's archive format
struct Entry { int64_t offset; uint64_t id; int32_t size; std::string name; Bytes info; };
struct Rec { uint64_t id; uint32_t cls, nameHigh; std::string name; Bytes prefix, body, prefetch, extra; };

std::vector<Entry> Entries(File& f) {
    const Bytes h = ReadAt(f, 0, kHeadAt + 44);
    if (memcmp(h.data(), "scimitar", 8) || Get<uint32_t>(h, 9) != 27) Fail("a game archive is of another version");
    std::vector<Entry> all; int64_t set = Get<int64_t>(h, kHeadAt + 0x24);
    for (int sets = 0; set >= 0; ++sets) {
        if (sets > 1000) Fail("a game archive is damaged");
        const Bytes s = ReadAt(f, set, 48); const int32_t n = Get<int32_t>(s, 0);
        const Bytes ix = ReadAt(f, Get<int64_t>(s, 8), 20LL * n), inf = ReadAt(f, Get<int64_t>(s, 0x20), 192LL * n);
        for (int32_t i = 0; i < n; ++i) {
            Entry e; e.offset = Get<int64_t>(ix, 20u * i); e.id = Get<uint64_t>(ix, 20u * i + 8); e.size = Get<int32_t>(ix, 20u * i + 16);
            e.info = Cut(inf, 192u * i, 192); size_t z = 0x2C; while (z < 0xAC && e.info[z]) ++z;
            e.name.assign((const char*)&e.info[0x2C], z - 0x2C); all.push_back(e);
        }
        set = Get<int64_t>(s, 0x10);
    }
    return all;
}

struct Lzo {   // LZO1X, one block
    const Bytes& s; size_t ip; Bytes& o; size_t op, start, end;
    Lzo(const Bytes& in, Bytes& out, size_t at, size_t len) : s(in), ip(0), o(out), op(at), start(at), end(at + len) {}
    int next() { if (ip >= s.size()) Fail("bad compressed block"); return s[ip++]; }
    int run(int t, int mask) { if (t) return t; t = mask; int b; while (!(b = next())) t += 255; return t + b; }
    void lit(int n) { Need(s, ip, n); if (op + n > end) Fail("bad compressed block"); if (n) memcpy(&o[op], &s[ip], n); op += n; ip += n; }
    void go() {
        int state = 0, t = next();
        if (t > 17) { const int n = t - 17; lit(n); state = std::min(n, 4); t = next(); }
        for (;;) {
            int cnt, dist;
            if (t >= 64) { cnt = (t >> 5) + 1; dist = ((t >> 2) & 7) + (next() << 3) + 1; }
            else if (t >= 32) { cnt = run(t & 31, 31) + 2; const int lo = next(), hi = next(); dist = ((hi << 8 | lo) >> 2) + 1; t = lo; }
            else if (t >= 16) {
                cnt = run(t & 7, 7) + 2; const int lo = next(), hi = next(), d = ((t & 8) << 11) + ((hi << 8 | lo) >> 2);
                if (!d) break;
                dist = d + 16384; t = lo;
            }
            else if (state == 0) { lit(run(t, 15) + 3); state = 4; t = next(); continue; }
            else if (state < 4) { cnt = 2; dist = (t >> 2) + (next() << 2) + 1; }
            else { cnt = 3; dist = (t >> 2) + (next() << 2) + 2049; }
            if ((size_t)dist > op - start || op + cnt > end) Fail("bad compressed block");
            for (int k = 0; k < cnt; ++k, ++op) o[op] = o[op - dist];
            state = t & 3; lit(state); t = next();
        }
        if (op != end) Fail("bad compressed block");
    }
};

Bytes Decode(const Bytes& b, size_t at, size_t* next) {
    if (Get<uint64_t>(b, at) != kMagic) Fail("a menu file has an unexpected layout");
    const int n = Get<uint16_t>(b, at + 15); size_t pos = at + 17 + 4u * n, total = 0, op = 0;
    for (int i = 0; i < n; ++i) total += Get<uint16_t>(b, at + 17 + 4u * i);
    Bytes o(total);
    for (int i = 0; i < n; ++i) {
        const size_t raw = Get<uint16_t>(b, at + 17 + 4u * i), packed = Get<uint16_t>(b, at + 19 + 4u * i);
        if (packed >= raw) { Need(b, pos + 4, raw); Put(o, op, b.data() + pos + 4, raw); }
        else { const Bytes in = Cut(b, pos + 4, packed); Lzo(in, o, op, raw).go(); }
        pos += 4 + packed; op += raw;
    }
    *next = pos; return o;
}

uint32_t Adler(const uint8_t* p, size_t n) {
    uint32_t a = 0, s = 0;
    while (n) { size_t k = std::min<size_t>(n, 5552); n -= k; while (k--) { a += *p++; s += a; } a %= 65521; s %= 65521; }
    return s << 16 | a;
}

void AddEncoded(Bytes& o, const Bytes& d) {   // every block stored
    const size_t M = 0x8000, n = (d.size() + M - 1) / M;
    Add(o, kMagic); Add<uint16_t>(o, 1); Add<uint8_t>(o, 0); Add<uint16_t>(o, (uint16_t)M); Add<uint16_t>(o, (uint16_t)M); Add<uint16_t>(o, (uint16_t)n);
    for (size_t i = 0; i < n; ++i) { const uint16_t k = (uint16_t)std::min(M, d.size() - i * M); Add(o, k); Add(o, k); }
    for (size_t i = 0; i < n; ++i) { const size_t k = std::min(M, d.size() - i * M); const uint8_t* p = d.data() + i * M; Add(o, Adler(p, k)); o.insert(o.end(), p, p + k); }
}

Rec Load(File& f, const std::vector<Entry>& all, const char* name) {
    const Entry* hit = nullptr;
    for (size_t i = 0; i < all.size(); ++i) if (all[i].name == name) { if (hit) Fail(std::string(name) + " is in the game's archive twice"); hit = &all[i]; }
    if (!hit) Fail(std::string(name) + " is not in the game's archive");
    const Bytes s = ReadAt(f, hit->offset, hit->size); const uint32_t pl = Get<uint32_t>(s, 0); size_t nx, end;
    Rec r; r.prefetch = Cut(s, 4, pl);
    const Bytes table = Decode(s, 4u + pl, &nx), data = Decode(s, nx, &end);
    if (Get<uint16_t>(table, 0) != 1) Fail(std::string(name) + " has an unexpected layout");
    r.id = Get<uint64_t>(table, 2); r.extra = Cut(table, 14, 2 + 2u * Get<uint16_t>(table, 14));
    r.cls = Get<uint32_t>(data, 0); const size_t body = Get<uint32_t>(data, 4); const uint32_t nl = Get<uint32_t>(data, 8);
    const size_t ln = nl & 0xFFFFFF; r.nameHigh = nl & 0xFF000000; const Bytes nm = Cut(data, 12, ln); r.name.assign(nm.begin(), nm.end());
    if (body > data.size() || 12 + ln > data.size() - body) Fail(std::string(name) + " has an unexpected layout");
    r.prefix = Cut(data, 12 + ln, data.size() - body - 12 - ln); r.body = Cut(data, data.size() - body, body);
    return r;
}

Bytes Store(const Rec& r) {
    Bytes t, d, o;
    Add<uint16_t>(t, 1); Add(t, r.id); Add<uint32_t>(t, (uint32_t)(12 + r.name.size() + r.prefix.size() + r.body.size())); AddAll(t, r.extra);
    Add(d, r.cls); Add<uint32_t>(d, (uint32_t)r.body.size()); Add<uint32_t>(d, r.nameHigh | (uint32_t)r.name.size()); AddText(d, r.name); AddAll(d, r.prefix); AddAll(d, r.body);
    Add<uint32_t>(o, (uint32_t)r.prefetch.size()); AddAll(o, r.prefetch); AddEncoded(o, t); AddEncoded(o, d);
    return o;
}

// ---- page.dat
struct Reader {
    Bytes b; size_t at;
    template <class T> T get() { const T v = Get<T>(b, at); at += sizeof(T); return v; }
    Bytes take(size_t n) { const Bytes v = Cut(b, at, n); at += n; return v; }
    std::string text(size_t n) { const Bytes v = take(n); return std::string(v.begin(), v.end()); }
    std::string shortText() { return text(get<uint8_t>()); }
};

// The menu file sits in the record as: 13 bytes, u32 length, "UEF" + the file from byte 3, then a tail.
void Patch(Rec& r, Reader& p) {
    const std::string want = p.text(64); const uint32_t outLen = p.get<uint32_t>(), ops = p.get<uint32_t>();
    const uint32_t n = Get<uint32_t>(r.body, 13); Bytes src = Cut(r.body, 17, n); Put(src, 0, "FWS", 3);
    if (Hex(src) != want) Fail(r.name + " differs from the one this mod was made for: the game is another version, or another mod has replaced its menus");
    Bytes o;
    for (uint32_t i = 0; i < ops; ++i) {
        const uint32_t from = p.get<uint32_t>(), len = p.get<uint32_t>();
        AddAll(o, from == 0xFFFFFFFFu ? p.take(len) : Cut(src, from, len));
    }
    if (o.size() != outLen) Fail("page.dat is damaged");
    Put(o, 0, "UEF", 3);
    Bytes b(r.body.begin(), r.body.begin() + 13); Add(b, outLen); AddAll(b, o); b.insert(b.end(), r.body.begin() + 17 + n, r.body.end()); r.body.swap(b);
}

uint64_t Fnv(const std::string& s) { uint64_t h = 0xcbf29ce484222325ULL; for (size_t i = 0; i < s.size(); ++i) h = (h ^ (uint8_t)s[i]) * 0x100000001b3ULL; return h; }

// Behind the movie: 24 bytes, u32 count, rows of 25 bytes (a page's file list, or menuMaster's page table). A row's file id is at 13.
size_t RowsAt(const Rec& r, uint32_t* count) {
    const size_t t = 17u + (size_t)Get<uint32_t>(r.body, 13) + 24; *count = Get<uint32_t>(r.body, t);
    if (r.body.size() != t + 4 + 25ull * *count) Fail(r.name + " has an unexpected layout");
    return t;
}
void AddRow(Rec& r, const Bytes& row) { uint32_t n; const size_t t = RowsAt(r, &n); Set(r.body, t, n + 1); AddAll(r.body, row); }
void MergeRows(Rec& r, const Rec& from) {   // the rows of `from` whose file id is not listed yet
    uint32_t n; const size_t t = RowsAt(from, &n);
    for (uint32_t i = 0; i < n; ++i) {
        const Bytes row = Cut(from.body, t + 4 + 25u * i, 25); uint32_t have; const size_t at = RowsAt(r, &have); bool listed = false;
        for (uint32_t k = 0; k < have && !listed; ++k) listed = Get<uint64_t>(r.body, at + 4 + 25u * k + 13) == Get<uint64_t>(row, 13);
        if (!listed) AddRow(r, row);
    }
}

struct Archive { File file; std::vector<Entry> entries; explicit Archive(const PagePath& p) : file(p) {} };
struct Game {
    PagePath dir; std::map<std::string, std::unique_ptr<Archive>> open;
    Archive& archive(const std::string& name) {   // plain file names only, so page.dat can't point outside the game folder
        std::unique_ptr<Archive>& a = open[name]; if (a) return *a;
        for (size_t i = 0; i < name.size(); ++i) if (!isalnum((unsigned char)name[i]) && name[i] != '_' && name[i] != '.') Fail("page.dat is damaged");
        std::unique_ptr<Archive> n(new Archive(dir + kSep + PagePath(name.begin(), name.end())));
        if (!n->file.ok()) Fail(name + " could not be opened");
        n->entries = Entries(n->file); a = std::move(n); return *a;
    }
    Rec record(const std::string& arc, const std::string& name) { Archive& a = archive(arc); return Load(a.file, a.entries, name.c_str()); }
};

Bytes Build(const PagePath& gameDir, Reader& p, uint32_t stamp, const std::string& wantForge) {
    Game game; game.dir = gameDir; std::vector<Rec> recs; Bytes meta, metaInfo;
    for (int left = p.get<uint8_t>(); left > 0; --left) {
        const std::string arc = p.shortText(), name = p.shortText(); Rec r = game.record(arc, name);
        if (p.get<uint8_t>()) Patch(r, p);
        for (int n = p.get<uint8_t>(); n > 0; --n) { const std::string a = p.shortText(), from = p.shortText(); MergeRows(r, game.record(a, from)); }
        for (int n = p.get<uint8_t>(); n > 0; --n) AddRow(r, p.take(25));
        const uint64_t id = p.get<uint64_t>(); const std::string newName = p.shortText();
        if (id) { r.id = id; r.name = newName; Set(r.body, 1, id); }
        recs.push_back(r);
    }
    if (recs.empty() || recs.size() > 100 || p.at != p.b.size()) Fail("page.dat is damaged");
    {
        Archive& a = game.archive("DataPC_TitleScreen.forge");
        for (size_t i = 0; i < a.entries.size() && metaInfo.empty(); ++i) if (a.entries[i].id == 16) { meta = ReadAt(a.file, a.entries[i].offset, a.entries[i].size); metaInfo = a.entries[i].info; }
        if (metaInfo.empty()) Fail("DataPC_TitleScreen.forge has an unexpected layout");
    }
    const int count = (int)recs.size() + 1, indexAt = kSetAt + 48, infoAt = indexAt + kSlots * 20, infoEnd = infoAt + kSlots * 192;
    std::vector<Bytes> data(1, meta); for (size_t i = 0; i < recs.size(); ++i) data.push_back(Store(recs[i]));
    size_t total = infoEnd; for (size_t i = 0; i < data.size(); ++i) total += data[i].size();
    total = (total + 0x7FFF) / 0x8000 * 0x8000;
    Bytes o(total); Put(o, 0, "scimitar", 8); Set<int32_t>(o, 9, 27); Set<int64_t>(o, 13, kHeadAt); Set<int64_t>(o, 21, 16); Set<int32_t>(o, 29, 1);
    Set<int32_t>(o, kHeadAt, count); Set<int32_t>(o, kHeadAt + 4, 2); Set<int32_t>(o, kHeadAt + 0x14, -1); Set<int32_t>(o, kHeadAt + 0x18, -1);
    Set<int32_t>(o, kHeadAt + 0x1C, kSlots); Set<int32_t>(o, kHeadAt + 0x20, 1); Set<int64_t>(o, kHeadAt + 0x24, kSetAt);
    Set<int32_t>(o, kSetAt, count); Set<int32_t>(o, kSetAt + 4, 2); Set<int64_t>(o, kSetAt + 8, indexAt); Set<int64_t>(o, kSetAt + 16, -1);
    Set<int32_t>(o, kSetAt + 24, 0); Set<int32_t>(o, kSetAt + 28, kSlots - 1); Set<int64_t>(o, kSetAt + 32, infoAt); Set<int64_t>(o, kSetAt + 40, infoEnd);
    size_t off = infoEnd;
    for (int i = 0; i < count; ++i) {
        const Bytes& d = data[i]; Put(o, off, d.data(), d.size());
        const size_t x = indexAt + 20u * i, m = infoAt + 192u * i;
        Set<int64_t>(o, x, off); Set<uint64_t>(o, x + 8, i ? recs[i - 1].id : 16); Set<uint32_t>(o, x + 16, (uint32_t)d.size());
        if (!i) Put(o, m, metaInfo.data(), metaInfo.size());
        else {
            const Rec& r = recs[i - 1]; Set(o, m + 4, Fnv(r.name)); Set(o, m + 0x10, r.cls); Set(o, m + 0x28, stamp);
            if (r.name.size() > 0x7F) Fail("page.dat is damaged");
            Put(o, m + 0x2C, r.name.data(), r.name.size()); Set<int32_t>(o, m + 0xAC, 4); Set<int32_t>(o, m + 0xB8, 4);
        }
        Set<int32_t>(o, m + 0x1C, i + 1 < count ? i + 1 : -1); Set<int32_t>(o, m + 0x20, i - 1); Set<uint32_t>(o, m, (uint32_t)d.size());
        off += d.size();
    }
    if (Hex(o) != wantForge) Fail("the page came out different from the tested one, so it was not used: the game is probably another version");
    return o;
}
}  // namespace

PageResult Page_Ensure(const PagePath& gameDir, const PagePath& pageDat, const PagePath& outForge, std::string& error) {
    bool stale = false;   // an old or foreign page is there; the game must not load it if ours can't be made
    try {
        Reader p; p.at = 0;
        { File f(pageDat); if (!f.ok()) Fail("page.dat could not be opened"); p.b = ReadAt(f, 0, f.size()); }
        if (p.text(4) != "ALC2") Fail("page.dat is damaged");
        const uint32_t stamp = p.get<uint32_t>(); const std::string want = p.text(64);
        {
            File f(outForge);
            if (f.ok() && f.size() > 0 && f.size() <= (int64_t)kMaxRead && Hex(ReadAt(f, 0, f.size())) == want) return PAGE_READY;
            stale = f.ok();
        }
        const Bytes o = Build(gameDir, p, stamp, want);
        if (!WriteWhole(outForge, o)) Fail("the menu page could not be written. Check that its folder exists and can be written to");
        return PAGE_BUILT;
    } catch (const std::exception& e) { error = e.what(); } catch (...) { error = "unknown error"; }
    if (stale) Remove(outForge);
    return PAGE_FAILED;
}
