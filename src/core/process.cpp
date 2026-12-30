#include "process.h"
#include <psapi.h>
#include <tlhelp32.h>
#include <aclapi.h>
#include <sddl.h>
#include <algorithm>
namespace anarchy {
std::vector<ProcInfo> processes(bool paths) {
    std::vector<ProcInfo> r; Handle s(CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0)); PROCESSENTRY32W e{}; e.dwSize = sizeof e;
    if (s && Process32FirstW(s, &e)) do { ProcInfo p{ e.th32ProcessID, e.th32ParentProcessID, e.szExeFile, L"" }; if (paths && p.pid > 4) p.path = processPath(p.pid); r.push_back(std::move(p)); } while (Process32NextW(s, &e)); return r;
}
std::wstring processPath(u32 pid) { Handle h(OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid)); if (!h) return {}; std::wstring s(32768, 0); DWORD n = (DWORD)s.size(); if (!QueryFullProcessImageNameW(h, 0, s.data(), &n)) return {}; s.resize(n); return s; }
i64 processStart(HANDLE h) { FILETIME c, e, k, u; return GetProcessTimes(h, &c, &e, &k, &u) ? filetimeToUnix(ft64(c)) : 0; }
std::wstring mappedPath(HANDLE h, u64 a) { wchar_t b[1024]; DWORD n = GetMappedFileNameW(h, (void*)a, b, 1024); return n ? dosPath({ b, n }) : L""; }
size_t readMem(HANDLE h, u64 at, void* out, size_t n) {
    SIZE_T got = 0; if (ReadProcessMemory(h, (void*)at, out, n, &got) && got == n) return n;
    size_t done = 0; while (done < n) { size_t c = std::min<size_t>(n - done, 4096 - ((at + done) & 4095)); got = 0; if (!ReadProcessMemory(h, (void*)(at + done), (u8*)out + done, c, &got) || got != c) break; done += c; } return done;
}
MemoryMap MemoryMap::capture(HANDLE h, std::map<u64, std::wstring>& cache) {
    MemoryMap m; m.regions.reserve(8192); MEMORY_BASIC_INFORMATION b; u64 a = 0x10000; std::set<u64> seen;
    while (a < 0x7FFFFFFE0000ull && VirtualQueryEx(h, (void*)a, &b, sizeof b) == sizeof b) {
        u64 base = (u64)b.BaseAddress, alloc = (u64)b.AllocationBase; if (!b.RegionSize || base + b.RegionSize <= a) break;
        if (b.State == MEM_COMMIT) { m.regions.push_back({ base, alloc, b.RegionSize, b.Protect, b.Type });
            if (b.Type == MEM_IMAGE) { if (m.images.empty() || m.images.back().base != alloc) { auto i = cache.find(alloc); if (i == cache.end() || i->second.empty()) i = cache.insert_or_assign(alloc, mappedPath(h, alloc)).first; m.images.push_back({ alloc, 0, i->second }); seen.insert(alloc); } m.images.back().size = base + b.RegionSize - alloc; } }
        a = base + b.RegionSize;
    }
    for (auto i = cache.begin(); i != cache.end();) i = seen.count(i->first) ? std::next(i) : cache.erase(i); return m;
}
const Image* MemoryMap::image(u64 a) const { auto i = std::upper_bound(images.begin(), images.end(), a, [](u64 x, const Image& r) { return x < r.base; }); if (i == images.begin()) return nullptr; --i; return a < i->base + i->size ? &*i : nullptr; }
const Region* MemoryMap::region(u64 a) const { auto i = std::upper_bound(regions.begin(), regions.end(), a, [](u64 x, const Region& r) { return x < r.base; }); if (i == regions.begin()) return nullptr; --i; return a < i->end() ? &*i : nullptr; }
std::vector<ThreadInfo> threads(u32 pid) {
    using Q = LONG(NTAPI*)(HANDLE, int, void*, ULONG, ULONG*); static Q q = ntdll<Q>("NtQueryInformationThread"); std::vector<ThreadInfo> r; Handle s(CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0)); THREADENTRY32 e{}; e.dwSize = sizeof e;
    if (s && Thread32First(s, &e)) do { if (e.th32OwnerProcessID != pid) continue; Handle t(OpenThread(THREAD_QUERY_INFORMATION, FALSE, e.th32ThreadID)); void* a = nullptr; if (t && q && q(t, 9, &a, sizeof a, nullptr) >= 0) r.push_back({ e.th32ThreadID, (u64)a }); } while (Thread32Next(s, &e)); return r;
}
namespace { struct HandleEntry { void* object; ULONG_PTR pid, handle; ULONG access; USHORT creator, type; ULONG attributes, reserved; }; }
std::vector<ForeignHandle> foreignHandles(HANDLE game, u32 mask, bool& complete) {
    using Q = LONG(NTAPI*)(int, void*, ULONG, ULONG*); static Q q = ntdll<Q>("NtQuerySystemInformation"); static Bytes buf(4 << 20); static std::mutex mx; std::lock_guard l(mx);
    std::vector<ForeignHandle> r; complete = false; LONG s; ULONG need = 0; while ((s = q(64, buf.data(), (ULONG)buf.size(), &need)) == (LONG)0xC0000004) buf.resize(std::max<size_t>(buf.size() * 2, need + (1u << 20))); if (s < 0) return r;
    u64 n = std::min<u64>(rd<u64>(buf.data()), (buf.size() - 16) / sizeof(HandleEntry)); auto e = (const HandleEntry*)(buf.data() + 16); const u32 self = GetCurrentProcessId(), pid = GetProcessId(game); u16 type = 0; void* object = nullptr;
    for (u64 i = 0; i < n; i++) if (e[i].pid == self && e[i].handle == (ULONG_PTR)game) { type = e[i].type; object = e[i].object; break; } if (!type) return r;
    enablePrivilege(L"SeDebugPrivilege"); std::map<u32, Handle> holders; complete = true;
    for (u64 i = 0; i < n; i++) { auto& x = e[i]; u32 p = (u32)x.pid; if (x.type != type || !(x.access & mask) || p == self || p == pid || p <= 4) continue;
        if (object) { if (x.object == object) r.push_back({ p, x.handle, x.access, processPath(p) }); continue; }   // administrators see kernel addresses: exact match, no holder escapes
        auto h = holders.find(p); if (h == holders.end()) h = holders.emplace(p, Handle(OpenProcess(PROCESS_DUP_HANDLE, FALSE, p))).first; if (!h->second) { complete = false; continue; }
        HANDLE d = nullptr; if (DuplicateHandle(h->second, (HANDLE)x.handle, GetCurrentProcess(), &d, PROCESS_QUERY_LIMITED_INFORMATION, FALSE, 0)) { if (GetProcessId(d) == pid) r.push_back({ p, x.handle, x.access, processPath(p) }); CloseHandle(d); } }
    return r;
}
bool closeForeign(const ForeignHandle& f) { enablePrivilege(L"SeDebugPrivilege"); Handle h(OpenProcess(PROCESS_DUP_HANDLE, FALSE, f.pid)); HANDLE d = nullptr; if (!h || !DuplicateHandle(h, (HANDLE)f.value, GetCurrentProcess(), &d, 0, FALSE, DUPLICATE_CLOSE_SOURCE)) return false; CloseHandle(d); return true; }
bool processRunning(const wchar_t* n) { for (auto& p : processes(false)) if (ieq(p.name, n)) return true; return false; }
static std::wstring sidOfUser() { HANDLE t; if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &t)) return {}; Handle o(t); Bytes b(256); DWORD n; if (!GetTokenInformation(t, TokenUser, b.data(), 256, &n)) return {}; LPWSTR s; if (!ConvertSidToStringSidW(((TOKEN_USER*)b.data())->User.Sid, &s)) return {}; std::wstring r = s; LocalFree(s); return r; }
bool lockProcess(HANDLE h, u32 deny) {
    // The deny entry comes first; the OWNER RIGHTS entry stops the owner from simply rewriting this list.
    u32 allow = PROCESS_ALL_ACCESS & ~deny; auto a = W(hexnum(allow)); std::wstring s = L"D:P(D;;" + W(hexnum(deny)) + L";;;WD)(A;;" + a + L";;;" + sidOfUser() + L")(A;;" + a + L";;;SY)(A;;" + a + L";;;BA)(A;;0x20000;;;OW)";
    PSECURITY_DESCRIPTOR sd; if (!ConvertStringSecurityDescriptorToSecurityDescriptorW(s.c_str(), 1, &sd, nullptr)) return false; bool ok = SetKernelObjectSecurity(h, DACL_SECURITY_INFORMATION, sd); LocalFree(sd); return ok;
}
bool hardenSelf() {
    Handle me(OpenProcess(WRITE_DAC | READ_CONTROL, FALSE, GetCurrentProcessId())); bool ok = me && lockProcess(me, kInjectRights | PROCESS_VM_READ | PROCESS_DUP_HANDLE);
    // Only Microsoft-independent settings that cannot break graphics drivers: no old-style input hooks, no DLLs from network or low-trust places.
    PROCESS_MITIGATION_EXTENSION_POINT_DISABLE_POLICY x{}; x.DisableExtensionPoints = 1; SetProcessMitigationPolicy(ProcessExtensionPointDisablePolicy, &x, sizeof x);
    PROCESS_MITIGATION_IMAGE_LOAD_POLICY i{}; i.NoRemoteImages = 1; i.NoLowMandatoryLabelImages = 1; i.PreferSystem32Images = 1; SetProcessMitigationPolicy(ProcessImageLoadPolicy, &i, sizeof i); return ok;
}
}
