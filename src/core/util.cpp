#include "util.h"
#include <bcrypt.h>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <algorithm>
#include <shlobj.h>
namespace anarchy {
std::string U(std::wstring_view w) {
    if (w.empty()) return {};
    int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    std::string s(n, 0); WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), s.data(), n, nullptr, nullptr); return s;
}
std::wstring W(std::string_view s) {
    if (s.empty()) return {};
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
    std::wstring w(n, 0); MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), w.data(), n); return w;
}
std::wstring lower(std::wstring s) { if (!s.empty()) CharLowerBuffW(s.data(), (DWORD)s.size()); return s; }
std::string lower(std::string s) { for (auto& c : s) if (c >= 'A' && c <= 'Z') c += 32; return s; }
bool ieq(std::wstring_view a, std::wstring_view b) { return a.size() == b.size() && CompareStringOrdinal(a.data(), (int)a.size(), b.data(), (int)b.size(), TRUE) == CSTR_EQUAL; }
bool istarts(std::wstring_view s, std::wstring_view p) { return s.size() >= p.size() && ieq(s.substr(0, p.size()), p); }
bool iends(std::wstring_view s, std::wstring_view p) { return s.size() >= p.size() && ieq(s.substr(s.size() - p.size()), p); }
bool icontains(std::wstring_view s, std::wstring_view p) { return lower(std::wstring(s)).find(lower(std::wstring(p))) != std::wstring::npos; }
std::string hex(const u8* p, size_t n) { static const char d[] = "0123456789ABCDEF"; std::string s(n * 2, 0); for (size_t i = 0; i < n; i++) { s[i * 2] = d[p[i] >> 4]; s[i * 2 + 1] = d[p[i] & 15]; } return s; }
std::string hexnum(u64 v) { return fmt("0x%llX", (unsigned long long)v); }
std::string fmt(const char* f, ...) {
    va_list a; va_start(a, f); va_list b; va_copy(b, a);
    int n = vsnprintf(nullptr, 0, f, a); va_end(a);
    std::string s(n > 0 ? n : 0, 0); if (n > 0) vsnprintf(s.data(), n + 1, f, b); va_end(b); return s;
}
std::string fnum(double v) { auto s = fmt("%.3f", v); while (s.size() > 1 && s.back() == '0') s.pop_back(); if (s.back() == '.') s.pop_back(); return s; }

Hasher::Hasher(const wchar_t* alg) {
    BCRYPT_ALG_HANDLE a = nullptr; BCRYPT_HASH_HANDLE h = nullptr; DWORD cb = 0;
    if (BCryptOpenAlgorithmProvider(&a, alg, nullptr, 0) < 0) return;
    alg_ = a; BCryptGetProperty(a, BCRYPT_HASH_LENGTH, (PUCHAR)&len_, 4, &cb, 0);
    if (BCryptCreateHash(a, &h, nullptr, 0, nullptr, 0, 0) >= 0) hash_ = h;
}
Hasher::~Hasher() { if (hash_) BCryptDestroyHash(hash_); if (alg_) BCryptCloseAlgorithmProvider(alg_, 0); }
void Hasher::add(const void* p, size_t n) { auto b = (const u8*)p; while (hash_ && n) { ULONG c = (ULONG)std::min<size_t>(n, 1u << 30); BCryptHashData(hash_, (PUCHAR)b, c, 0); b += c; n -= c; } }
std::string Hasher::done() { if (!hash_) return {}; Bytes out(len_); if (BCryptFinishHash(hash_, out.data(), len_, 0) < 0) return {}; return hex(out.data(), out.size()); }
std::string sha256(const void* p, size_t n) { Hasher h(BCRYPT_SHA256_ALGORITHM); h.add(p, n); return h.done(); }
std::string sha256(const std::string& s) { return sha256(s.data(), s.size()); }
std::string hmac256(const Bytes& key, const std::string& data) {
    BCRYPT_ALG_HANDLE a = nullptr; BCRYPT_HASH_HANDLE h = nullptr; u8 out[32]{}; std::string r;
    if (BCryptOpenAlgorithmProvider(&a, BCRYPT_SHA256_ALGORITHM, nullptr, BCRYPT_ALG_HANDLE_HMAC_FLAG) < 0) return r;
    if (BCryptCreateHash(a, &h, nullptr, 0, (PUCHAR)key.data(), (ULONG)key.size(), 0) >= 0) {
        BCryptHashData(h, (PUCHAR)data.data(), (ULONG)data.size(), 0);
        if (BCryptFinishHash(h, out, 32, 0) >= 0) r = hex(out, 32);
        BCryptDestroyHash(h);
    }
    BCryptCloseAlgorithmProvider(a, 0); return r;
}
FileHash hashFile(const std::wstring& path, bool wantSha1) {
    FileHash r; Handle f(CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr));
    if (!f) return r;
    Hasher s2(BCRYPT_SHA256_ALGORITHM); std::optional<Hasher> s1; if (wantSha1) s1.emplace(BCRYPT_SHA1_ALGORITHM);
    Bytes buf(1 << 20); DWORD n = 0;
    while (true) { if (!ReadFile(f, buf.data(), (DWORD)buf.size(), &n, nullptr)) return r; if (!n) break; s2.add(buf.data(), n); if (s1) s1->add(buf.data(), n); r.size += n; }
    r.sha256 = s2.done(); if (s1) r.sha1 = s1->done(); r.ok = !r.sha256.empty(); return r;
}
Bytes randomBytes(size_t n) { Bytes b(n); if (BCryptGenRandom(nullptr, b.data(), (ULONG)n, BCRYPT_USE_SYSTEM_PREFERRED_RNG) < 0) abort(); return b; }

bool exists(const std::wstring& p) { return !p.empty() && GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES; }
bool isDir(const std::wstring& p) { DWORD a = p.empty() ? INVALID_FILE_ATTRIBUTES : GetFileAttributesW(p.c_str()); return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY); }
std::optional<Bytes> readFile(const std::wstring& p, size_t maxBytes) {
    Handle f(CreateFileW(p.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr));
    LARGE_INTEGER sz; if (!f || !GetFileSizeEx(f, &sz) || (u64)sz.QuadPart > maxBytes) return {};
    Bytes b((size_t)sz.QuadPart); size_t at = 0;
    while (at < b.size()) { DWORD n = 0; if (!ReadFile(f, b.data() + at, (DWORD)std::min<size_t>(b.size() - at, 16u << 20), &n, nullptr)) return {}; if (!n) break; at += n; }
    b.resize(at); return b;
}
std::string readText(const std::wstring& p, size_t m) {
    auto b = readFile(p, m); if (!b) return {};
    if (b->size() >= 3 && (*b)[0] == 0xEF && (*b)[1] == 0xBB && (*b)[2] == 0xBF) return { b->begin() + 3, b->end() };
    if (b->size() >= 2 && (*b)[0] == 0xFF && (*b)[1] == 0xFE) return U({ (const wchar_t*)(b->data() + 2), (b->size() - 2) / 2 });
    return { b->begin(), b->end() };
}
bool writeFileAtomic(const std::wstring& p, const void* data, size_t n) {
    std::wstring tmp = p + L".tmpnew";
    { Handle f(CreateFileW(tmp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr)); DWORD w = 0;
      if (!f || !WriteFile(f, data, (DWORD)n, &w, nullptr) || w != n) { f.reset(); DeleteFileW(tmp.c_str()); return false; } FlushFileBuffers(f); }
    if (MoveFileExW(tmp.c_str(), p.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) return true;
    DeleteFileW(tmp.c_str()); return false;
}
bool writeText(const std::wstring& p, const std::string& s) { return writeFileAtomic(p, s.data(), s.size()); }
std::wstring join(const std::wstring& a, const std::wstring& b) { return a.empty() ? b : (a.back() == L'\\' || a.back() == L'/') ? a + b : a + L"\\" + b; }
std::wstring fileName(const std::wstring& p) { auto i = p.find_last_of(L"\\/"); return i == std::wstring::npos ? p : p.substr(i + 1); }
std::wstring dirName(const std::wstring& p) { auto i = p.find_last_of(L"\\/"); return i == std::wstring::npos ? L"" : p.substr(0, i); }
std::wstring extension(const std::wstring& p) { auto n = fileName(p); auto i = n.rfind(L'.'); return i == std::wstring::npos ? L"" : lower(n.substr(i)); }
void walk(const std::wstring& dir, int depth, const std::function<void(const std::wstring&, const WIN32_FIND_DATAW&)>& f) {
    WIN32_FIND_DATAW d; HANDLE h = FindFirstFileExW(join(dir, L"*").c_str(), FindExInfoBasic, &d, FindExSearchNameMatch, nullptr, FIND_FIRST_EX_LARGE_FETCH);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        std::wstring n = d.cFileName; if (n == L"." || n == L"..") continue;
        auto p = join(dir, n); f(p, d);
        if ((d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && !(d.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) && depth > 0) walk(p, depth - 1, f);
    } while (FindNextFileW(h, &d));
    FindClose(h);
}
std::wstring env(const wchar_t* n) { DWORD c = GetEnvironmentVariableW(n, nullptr, 0); if (!c) return {}; std::wstring s(c, 0); s.resize(GetEnvironmentVariableW(n, s.data(), c)); return s; }
std::wstring windowsDir() { static const std::wstring w = [] { wchar_t b[MAX_PATH]; UINT n = GetSystemWindowsDirectoryW(b, MAX_PATH); return std::wstring(b, n); }(); return w; }
std::wstring exePath() { std::wstring s(32768, 0); s.resize(GetModuleFileNameW(nullptr, s.data(), (DWORD)s.size())); return s; }
static std::wstring g_data;
void overrideDataDir(const std::wstring& p) { g_data = p; }
std::wstring dataDir() {
    if (g_data.empty()) { PWSTR p = nullptr; if (SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &p) == S_OK) g_data = join(p, L"AnarchyChecker"); CoTaskMemFree(p); }
    CreateDirectoryW(g_data.c_str(), nullptr); return g_data;
}
std::wstring dosPath(const std::wstring& in) {
    std::wstring p = in;
    if (istarts(p, L"\\??\\") || istarts(p, L"\\\\?\\")) p = p.substr(4);
    if (istarts(p, L"\\SystemRoot\\")) p = windowsDir() + p.substr(11);
    else if (istarts(p, L"System32\\")) p = windowsDir() + L"\\" + p;
    if (p.find(L'%') != std::wstring::npos) { DWORD n = ExpandEnvironmentStringsW(p.c_str(), nullptr, 0); std::wstring e(n, 0); n = ExpandEnvironmentStringsW(p.c_str(), e.data(), n); if (n) { e.resize(n - 1); p = e; } }
    if (istarts(p, L"\\Device\\")) {
        static std::mutex m; static std::map<std::wstring, std::wstring> map; std::lock_guard l(m);
        auto find = [&]() -> bool { for (auto& [dev, drive] : map) if (istarts(p, dev + L"\\")) { p = drive + p.substr(dev.size()); return true; } return false; };
        if (!find()) { for (wchar_t c = L'A'; c <= L'Z'; c++) { wchar_t d[3] = { c, L':', 0 }, t[1024]; if (QueryDosDeviceW(d, t, 1024)) map[t] = d; } find(); }
    }
    return p;
}
std::wstring programOf(const std::wstring& c) {
    std::wstring s = c; while (!s.empty() && s.front() == L' ') s.erase(0, 1);
    if (s.empty()) return {};
    if (s[0] == L'"') { auto e = s.find(L'"', 1); return dosPath(s.substr(1, e == std::wstring::npos ? e : e - 1)); }
    auto full = dosPath(s); if (exists(full)) return full;
    for (size_t i = s.find(L' '); i != std::wstring::npos; i = s.find(L' ', i + 1)) { auto t = dosPath(s.substr(0, i)); if (exists(t) && !isDir(t)) return t; if (exists(t + L".exe")) return t + L".exe"; }
    auto low = lower(s); auto x = low.find(L".exe"); if (x != std::wstring::npos) return dosPath(s.substr(0, x + 4));
    return dosPath(s.substr(0, s.find(L' ')));
}

static HKEY openKey(HKEY root, const std::wstring& key, REGSAM extra) { HKEY k = nullptr; return RegOpenKeyExW(root, key.c_str(), 0, extra | KEY_WOW64_64KEY, &k) == ERROR_SUCCESS ? k : nullptr; }
std::wstring RegValue::str() const { if (type != REG_SZ && type != REG_EXPAND_SZ && type != REG_MULTI_SZ) return {}; std::wstring s((const wchar_t*)data.data(), data.size() / 2); return s.c_str(); }
u32 RegValue::dword() const { return data.size() >= 4 ? rd<u32>(data.data()) : 0; }
std::optional<RegValue> regGet(HKEY root, const std::wstring& key, const std::wstring& value) {
    HKEY k = openKey(root, key, KEY_QUERY_VALUE); if (!k) return {};
    RegValue v; v.name = value; DWORD n = 0; LSTATUS s = RegQueryValueExW(k, value.c_str(), nullptr, &v.type, nullptr, &n);
    if (s == ERROR_SUCCESS) { v.data.resize(n + 2); s = RegQueryValueExW(k, value.c_str(), nullptr, &v.type, v.data.data(), &n); v.data.resize(n); }
    RegCloseKey(k); if (s != ERROR_SUCCESS) return {}; return v;
}
std::vector<RegValue> regValues(HKEY root, const std::wstring& key) {
    std::vector<RegValue> r; HKEY k = openKey(root, key, KEY_QUERY_VALUE); if (!k) return r;
    DWORD maxName = 0, maxData = 0; RegQueryInfoKeyW(k, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, &maxName, &maxData, nullptr, nullptr);
    for (DWORD i = 0;; i++) { RegValue v; v.name.resize(maxName + 2); v.data.resize(maxData + 2); DWORD a = maxName + 1, b = maxData;
        if (RegEnumValueW(k, i, v.name.data(), &a, nullptr, &v.type, v.data.data(), &b) != ERROR_SUCCESS) break; v.name.resize(a); v.data.resize(b); r.push_back(std::move(v)); }
    RegCloseKey(k); return r;
}
std::vector<std::wstring> regKeys(HKEY root, const std::wstring& key) {
    std::vector<std::wstring> r; HKEY k = openKey(root, key, KEY_ENUMERATE_SUB_KEYS); if (!k) return r;
    for (DWORD i = 0;; i++) { wchar_t n[512]; DWORD c = 512; if (RegEnumKeyExW(k, i, n, &c, nullptr, nullptr, nullptr, nullptr) != ERROR_SUCCESS) break; r.emplace_back(n, c); }
    RegCloseKey(k); return r;
}
std::optional<u64> regWriteTime(HKEY root, const std::wstring& key) {
    HKEY k = openKey(root, key, KEY_QUERY_VALUE); if (!k) return {}; FILETIME f{};
    LSTATUS s = RegQueryInfoKeyW(k, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, &f); RegCloseKey(k);
    if (s != ERROR_SUCCESS) return {}; return ft64(f);
}

double nowSeconds() { static LARGE_INTEGER q = [] { LARGE_INTEGER x; QueryPerformanceFrequency(&x); return x; }(); LARGE_INTEGER c; QueryPerformanceCounter(&c); return (double)c.QuadPart / q.QuadPart; }
i64 filetimeToUnix(u64 ft) { return ft ? (i64)(ft / 10000000ULL) - 11644473600LL : 0; }
i64 unixNow() { FILETIME f; GetSystemTimeAsFileTime(&f); return filetimeToUnix(ft64(f)); }
std::string timeText(i64 u) {
    if (u <= 0) return "unknown time"; u64 v = (u64)(u + 11644473600LL) * 10000000ULL; FILETIME f{ (DWORD)v, (DWORD)(v >> 32) }; SYSTEMTIME s;
    if (!FileTimeToSystemTime(&f, &s)) return "unknown time"; return fmt("%04d-%02d-%02d %02d:%02d:%02d", s.wYear, s.wMonth, s.wDay, s.wHour, s.wMinute, s.wSecond);
}
std::string shortId() { auto b = randomBytes(6); return lower(hex(b.data(), b.size())); }
bool isElevated() { HANDLE t; if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &t)) return false; Handle o(t); TOKEN_ELEVATION e{}; DWORD n; return GetTokenInformation(t, TokenElevation, &e, sizeof e, &n) && e.TokenIsElevated; }
bool enablePrivilege(const wchar_t* name, bool on) {
    HANDLE t; if (!OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &t)) return false; Handle o(t);
    TOKEN_PRIVILEGES p{}; p.PrivilegeCount = 1; p.Privileges[0].Attributes = on ? SE_PRIVILEGE_ENABLED : 0;
    return LookupPrivilegeValueW(nullptr, name, &p.Privileges[0].Luid) && AdjustTokenPrivileges(t, FALSE, &p, 0, nullptr, nullptr) && GetLastError() == ERROR_SUCCESS;
}
}
