// Small shared helpers: strings, hashing, files, registry, handles.
#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <algorithm>
#include <winsock2.h>
#include <windows.h>
#include <cstdint>
#include <functional>
#include <map>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace anarchy {
using u8 = uint8_t; using u16 = uint16_t; using u32 = uint32_t; using u64 = uint64_t; using i64 = int64_t;
using Bytes = std::vector<u8>;
using Evidence = std::map<std::string, std::string>;

std::string  U(std::wstring_view w);            // UTF-16 -> UTF-8
std::wstring W(std::string_view s);             // UTF-8  -> UTF-16
std::wstring lower(std::wstring s);
std::string  lower(std::string s);
bool ieq(std::wstring_view a, std::wstring_view b);
bool istarts(std::wstring_view s, std::wstring_view prefix);
bool iends(std::wstring_view s, std::wstring_view suffix);
bool icontains(std::wstring_view s, std::wstring_view part);
std::string hex(const u8* p, size_t n);
std::string hexnum(u64 v);
std::string fmt(const char* f, ...) __attribute__((format(gnu_printf, 1, 2)));
std::string fnum(double v);                     // shortest sensible decimal, always with '.'

struct Handle {                                 // owning HANDLE
    HANDLE h = nullptr;
    Handle() = default; explicit Handle(HANDLE x) : h(x == INVALID_HANDLE_VALUE ? nullptr : x) {}
    Handle(Handle&& o) noexcept : h(o.h) { o.h = nullptr; }
    Handle& operator=(Handle&& o) noexcept { if (this != &o) { reset(); h = o.h; o.h = nullptr; } return *this; }
    Handle(const Handle&) = delete; Handle& operator=(const Handle&) = delete;
    ~Handle() { reset(); }
    void reset() { if (h) CloseHandle(h); h = nullptr; }
    explicit operator bool() const { return h != nullptr; }
    operator HANDLE() const { return h; }
};

// ---- hashing (BCrypt) ----
class Hasher {
public:
    explicit Hasher(const wchar_t* alg); ~Hasher();
    void add(const void* p, size_t n); std::string done();     // upper-case hex
    Hasher(const Hasher&) = delete; Hasher& operator=(const Hasher&) = delete;
private: void* alg_ = nullptr; void* hash_ = nullptr; u32 len_ = 0;
};
std::string sha256(const void* p, size_t n);
std::string sha256(const std::string& s);
std::string hmac256(const Bytes& key, const std::string& data);
struct FileHash { std::string sha1, sha256; u64 size = 0; bool ok = false; };
FileHash hashFile(const std::wstring& path, bool wantSha1 = false);
Bytes randomBytes(size_t n);

// ---- files ----
bool exists(const std::wstring& p); bool isDir(const std::wstring& p);
std::optional<Bytes> readFile(const std::wstring& p, size_t maxBytes = 512u << 20);
std::string readText(const std::wstring& p, size_t maxBytes = 64u << 20);
bool writeFileAtomic(const std::wstring& p, const void* data, size_t n);
bool writeText(const std::wstring& p, const std::string& s);
std::wstring join(const std::wstring& a, const std::wstring& b);
std::wstring fileName(const std::wstring& p); std::wstring dirName(const std::wstring& p); std::wstring extension(const std::wstring& p);
/// Calls f(path, find-data) for every entry. depth 0 = this folder only. Never follows junctions or symlinks.
void walk(const std::wstring& dir, int depth, const std::function<void(const std::wstring&, const WIN32_FIND_DATAW&)>& f);
std::wstring env(const wchar_t* name);
std::wstring windowsDir(); std::wstring exePath(); std::wstring dataDir();   // %LOCALAPPDATA%\AnarchyChecker
void overrideDataDir(const std::wstring& p);
/// Removes \\?\ and resolves device, \SystemRoot and environment prefixes to a drive path.
std::wstring dosPath(const std::wstring& p);
/// Pulls the program out of a command line ("C:\a b\x.exe" -arg).
std::wstring programOf(const std::wstring& commandLine);

// ---- registry ----
struct RegValue { std::wstring name; DWORD type = 0; Bytes data; std::wstring str() const; u32 dword() const; };
std::optional<RegValue> regGet(HKEY root, const std::wstring& key, const std::wstring& value);
std::vector<RegValue> regValues(HKEY root, const std::wstring& key);
std::vector<std::wstring> regKeys(HKEY root, const std::wstring& key);
std::optional<u64> regWriteTime(HKEY root, const std::wstring& key);            // FILETIME

// ---- time ----
double nowSeconds();                            // monotonic
i64 unixNow();
i64 filetimeToUnix(u64 ft); inline u64 ft64(const FILETIME& f) { return (u64(f.dwHighDateTime) << 32) | f.dwLowDateTime; }
std::string timeText(i64 unix);                 // "2026-01-31 12:00:00" UTC
std::string shortId();

bool isElevated();
bool enablePrivilege(const wchar_t* name, bool on = true);
template<class T> T ntdll(const char* name) { return reinterpret_cast<T>(reinterpret_cast<void*>(GetProcAddress(GetModuleHandleW(L"ntdll.dll"), name))); }
template<class T> T rd(const u8* p) { T v; memcpy(&v, p, sizeof v); return v; }
}
