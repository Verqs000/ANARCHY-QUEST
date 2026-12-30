#include "steam.h"
#include <algorithm>
#include <array>
#include <regex>
#include <thread>
#include <atomic>
namespace anarchy {
std::optional<std::wstring> steamPath() {
    std::vector<std::wstring> c; if (auto v = regGet(HKEY_CURRENT_USER, L"Software\\Valve\\Steam", L"SteamPath")) c.push_back(v->str());
    // An administrator launcher can run under another account: also look at every loaded user and the machine key.
    for (auto& sid : regKeys(HKEY_USERS, L"")) if (auto v = regGet(HKEY_USERS, sid + L"\\Software\\Valve\\Steam", L"SteamPath")) c.push_back(v->str());
    for (auto k : { L"SOFTWARE\\WOW6432Node\\Valve\\Steam", L"SOFTWARE\\Valve\\Steam" }) if (auto v = regGet(HKEY_LOCAL_MACHINE, k, L"InstallPath")) c.push_back(v->str());
    for (auto& p : c) { std::replace(p.begin(), p.end(), L'/', L'\\'); while (!p.empty() && p.back() == L'\\') p.pop_back(); if (isDir(p)) return p; }
    return {};
}
static std::string unescape(std::string s) { std::string r; for (size_t i = 0; i < s.size(); i++) { if (s[i] == '\\' && i + 1 < s.size()) i++; r += s[i]; } return r; }
std::vector<std::wstring> steamLibraries() {
    std::vector<std::wstring> r; auto s = steamPath(); if (!s) return r; r.push_back(*s); auto t = readText(join(*s, L"steamapps\\libraryfolders.vdf"));
    static const std::regex re("\"path\"\\s+\"((?:[^\"\\\\]|\\\\.)+)\""); for (std::sregex_iterator i(t.begin(), t.end(), re), e; i != e; ++i) { auto p = W(unescape((*i)[1])); if (std::none_of(r.begin(), r.end(), [&](auto& x) { return ieq(x, p); })) r.push_back(p); }
    return r;
}
static std::string field(const std::string& t, const char* k) { std::regex re(std::string("\"") + k + "\"\\s+\"([^\"]*)\"", std::regex::icase); std::smatch m; return std::regex_search(t, m, re) ? m[1].str() : std::string(); }
std::optional<SteamApp> parseAppManifest(const std::string& t) {
    SteamApp a; a.appId = strtoul(field(t, "appid").c_str(), nullptr, 10); a.buildId = field(t, "buildid"); a.name = field(t, "installdir"); if (a.name.empty()) return {};
    if (a.name.find_first_of("\\/:") != std::string::npos || a.name == ".." || a.name == ".") return {};
    u32 st = strtoul(field(t, "StateFlags").c_str(), nullptr, 10); a.busy = !(st & 4) || (st & ~(4u | 64u)); if (a.busy) a.busyWhy = fmt("Steam is still updating or checking %s (state %u)", a.name.c_str(), st);
    auto i = t.find("\"InstalledDepots\""); if (i != std::string::npos && (i = t.find('{', i)) != std::string::npos) {
        size_t e = i + 1; for (int d = 1; e < t.size() && d; e++) d += t[e] == '{' ? 1 : t[e] == '}' ? -1 : 0; auto b = t.substr(i + 1, e - i - 1);
        static const std::regex re("\"(\\d+)\"\\s*\\{[^{}]*?\"manifest\"\\s+\"(\\d+)\""); for (std::sregex_iterator k(b.begin(), b.end(), re), z; k != z; ++k) a.depots.push_back({ (u32)strtoul((*k)[1].str().c_str(), nullptr, 10), strtoull((*k)[2].str().c_str(), nullptr, 10) }); }
    return a;
}
std::optional<SteamApp> findApp(u32 id) {
    for (auto& lib : steamLibraries()) { auto t = readText(lib + L"\\steamapps\\appmanifest_" + std::to_wstring(id) + L".acf"); if (t.empty()) continue; auto a = parseAppManifest(t); if (!a) continue;
        a->appId = id; a->steam = *steamPath(); a->library = lib; a->dir = lib + L"\\steamapps\\common\\" + W(a->name); if (isDir(a->dir)) return a; }
    return {};
}
namespace {
struct Pb { const u8* p; const u8* e; bool bad = false; u32 num = 0; int wire = 0; u64 v = 0; const u8* b = nullptr; size_t n = 0;
    u64 varint() { u64 r = 0; for (int s = 0; s < 64; s += 7) { if (p >= e) { bad = true; return 0; } u8 x = *p++; r |= (u64)(x & 0x7F) << s; if (x < 128) return r; } bad = true; return 0; }
    bool next() { if (p >= e || bad) return false; u64 t = varint(); num = (u32)(t >> 3); wire = t & 7; auto skip = [&](u64 k) { if ((u64)(e - p) < k) { bad = true; return; } b = p; n = (size_t)k; p += k; };
        if (wire == 0) v = varint(); else if (wire == 1) skip(8); else if (wire == 2) skip(varint()); else if (wire == 5) skip(4); else bad = true; return !bad; } };
u32 crc32(const u8* p, size_t n, u32 c) { static const auto t = [] { std::array<u32, 256> r{}; for (u32 i = 0; i < 256; i++) { u32 x = i; for (int k = 0; k < 8; k++) x = x & 1 ? 0xEDB88320u ^ (x >> 1) : x >> 1; r[i] = x; } return r; }(); while (n--) c = t[(c ^ *p++) & 255] ^ (c >> 8); return c; }
}
std::optional<DepotManifest> parseManifest(const Bytes& d, std::string& err) {
    err = "it is not a Steam depot manifest"; const u8 *pay = nullptr, *meta = nullptr; u32 pn = 0, mn = 0; size_t at = 0;
    while (true) { if (at + 4 > d.size()) return {}; u32 m = rd<u32>(&d[at]); at += 4; if (m == 851711403u) break; if (at + 4 > d.size()) return {}; u32 n = rd<u32>(&d[at]); at += 4; if (n > d.size() - at) return {};
        const u8* c = d.data() + at; at += n; if (m == 1911953360u) { pay = c; pn = n; } else if (m == 524817086u) { meta = c; mn = n; } else if (m != 461486103u) return {}; }
    if (!pay || !meta) return {};
    DepotManifest r; bool enc = false, has = false; u32 crc = 0; Pb q{ meta, meta + mn }; while (q.next()) { if (q.num == 1) r.depot = (u32)q.v; else if (q.num == 2) r.id = q.v; else if (q.num == 4) enc = q.v; else if (q.num == 9) { crc = (u32)q.v; has = true; } }
    if (q.bad) return {}; if (enc) { err = "its file names are encrypted"; return {}; }
    if (!has || ~crc32(pay, pn, crc32((const u8*)&pn, 4, ~0u)) != crc) { err = "its checksum is wrong, so it was edited or is damaged"; return {}; }
    Pb f{ pay, pay + pn }; while (f.next()) { if (f.num != 1 || f.wire != 2) continue; ManifestFile x; u64 flags = 0; Pb s{ f.b, f.b + f.n };
        while (s.next()) { if (s.num == 1 && s.wire == 2) x.path = W({ (const char*)s.b, s.n }); else if (s.num == 2) x.size = s.v; else if (s.num == 3) flags = s.v; else if (s.num == 5 && s.wire == 2 && s.n == 20) x.sha1 = hex(s.b, 20); }
        if (s.bad) { err = "a file entry is damaged"; return {}; } std::replace(x.path.begin(), x.path.end(), L'/', L'\\'); while (!x.path.empty() && x.path.back() == L'\\') x.path.pop_back(); x.dir = flags & 64;
        if (x.path.empty() || x.path[0] == L'\\' || x.path.find(L':') != std::wstring::npos || (L"\\" + x.path + L"\\").find(L"\\..\\") != std::wstring::npos) { err = "it lists an invalid path"; return {}; }
        if (!x.dir && x.sha1.empty()) { err = "an entry has no hash"; return {}; } r.files.push_back(std::move(x)); }
    if (f.bad) { err = "the file list is damaged"; return {}; } err.clear(); return r;
}
bool loadsCode(const std::wstring& rel) {
    auto e = extension(rel); for (auto x : { L".dll", L".exe", L".sys", L".winmd", L".vrdrivermanifest", L".vrresources" }) if (e == x) return true;
    auto l = lower(rel); if (fileName(l) == L"boot.config" || l.find(L"monobleedingedge\\") != std::wstring::npos) return true;
    // Unity content: edited assets and settings are how "no-code" cheats ship
    if (l.find(L"_data\\") != std::wstring::npos) return e != L".log" && e != L".tmp"; return false;
}
static std::optional<Bytes> depotList(const SteamApp& a, u32 dep, u64 id) {
    auto name = std::to_wstring(dep) + L"_" + std::to_wstring(id) + L".manifest"; for (auto& d : { a.steam + L"\\depotcache\\", a.library + L"\\depotcache\\", a.library + L"\\steamapps\\depotcache\\" }) if (auto b = readFile(d + name)) return b; return {};
}
std::optional<std::set<std::wstring>> steamFiles(const SteamApp& a) {
    if (a.depots.empty()) return {}; std::set<std::wstring> r; for (auto& [dep, id] : a.depots) { auto b = depotList(a, dep, id); std::string err; auto m = b ? parseManifest(*b, err) : std::nullopt; if (!m || m->depot != dep || m->id != id) return {}; for (auto& f : m->files) if (!f.dir) r.insert(lower(f.path)); } return r;
}
Verification verifyApp(const SteamApp& a, const std::function<void(size_t, size_t)>& progress) {
    Verification v; v.buildId = a.buildId; if (a.busy) { v.detail = a.busyWhy; return v; } if (a.depots.empty()) { v.detail = "Steam's install record lists no content"; return v; }
    std::map<std::wstring, ManifestFile> want; std::set<std::wstring> known;
    for (auto& [dep, id] : a.depots) {
        auto b = depotList(a, dep, id);
        if (!b) { v.detail = fmt("Steam's file list for depot %u is not on this PC. In Steam: right-click the game > Properties > Installed Files > Verify", dep); return v; }
        std::string err; auto m = parseManifest(*b, err); if (!m) { v.detail = "Steam's file list for depot " + std::to_string(dep) + " cannot be used: " + err; return v; }
        if (m->depot != dep || m->id != id) { v.detail = fmt("The file list stored for depot %u belongs to something else", dep); return v; }
        for (auto& f : m->files) if (!f.dir) { auto k = lower(f.path); known.insert(k); if (loadsCode(f.path)) want[k] = f; }
    }
    std::vector<std::pair<std::wstring, ManifestFile>> todo(want.begin(), want.end()); std::vector<FileHash> got(todo.size()); std::atomic<size_t> next{ 0 }, done{ 0 };
    auto work = [&] { for (size_t i; (i = next++) < todo.size();) { got[i] = hashFile(join(a.dir, todo[i].second.path), true); done++; } };
    std::vector<std::thread> pool; for (unsigned i = 0, n = std::clamp(std::thread::hardware_concurrency() / 2, 1u, 6u); i < n; i++) pool.emplace_back(work);
    while (done < todo.size()) { if (progress) progress(done, todo.size()); Sleep(30); } for (auto& t : pool) t.join();
    std::string finger;
    for (size_t i = 0; i < todo.size(); i++) { auto& [k, f] = todo[i]; auto full = lower(join(a.dir, f.path)); finger += U(k) + ":" + f.sha1 + "\n";
        if (!got[i].ok) { (exists(join(a.dir, f.path)) ? v.modified : v.missing).push_back(f.path); v.reference[full] = ""; continue; }
        bool same = got[i].size == f.size && (f.size == 0 || got[i].sha1 == f.sha1); v.reference[full] = same ? got[i].sha256 : ""; if (!same) v.modified.push_back(f.path); }
    walk(a.dir, 12, [&](const std::wstring& p, const WIN32_FIND_DATAW& d) { if (d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) return; auto rel = p.substr(a.dir.size() + 1); if (!known.count(lower(rel)) && loadsCode(rel)) v.extra.push_back(rel); });
    v.available = true; v.checked = todo.size(); v.fingerprint = sha256(finger).substr(0, 12);
    v.detail = v.clean() ? fmt("%zu files identical to Steam's", v.checked) : fmt("%zu changed, %zu missing of %zu files", v.modified.size(), v.missing.size(), v.checked); return v;
}
}
