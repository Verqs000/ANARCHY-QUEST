#include "scripts.h"
#include "process.h"
#include <shlobj.h>
#include <winternl.h>
namespace anarchy {
/// Python writes ["adb", "shell", "svc", "wifi", "disable"], batch files write it plainly. Both become the same words.
static std::string words(const std::string& t) { std::string r; for (char c : t) { if (c == '^' || c == '`' || c == '\0') continue; char x = strchr("\"',[]()+;&|\t\r\n{}", c) ? ' ' : (char)tolower((u8)c); if (x != ' ' || (!r.empty() && r.back() != ' ')) r += x; } return r; }
ScriptUse scriptUse(const std::string& t, std::string& why) {
    auto w = words(t); auto has = [&](const char* s) { return w.find(s) != std::string::npos; }; auto any = [&](std::initializer_list<const char*> l) { for (auto s : l) if (has(s)) return true; return false; }; auto is = [&](ScriptUse u, const char* t) { why = t; return u; }; bool loop = any({ "while", "loop", "goto", "sleep", "timeout", "hotkey", "keyboard", "pynput", "getasynckeystate" });
    // Repair scripts switch the network off and on once. A lag switch waits for a key, or goes round and round.
    bool key = any({ "hotkey", "keyboard", "pynput", "getasynckeystate" }); for (size_t i = 1; i + 1 < t.size() && !key; i++) key = t[i] == ':' && t[i + 1] == ':' && isalnum((u8)t[i - 1]) && (i + 2 == t.size() || t[i + 2] == '\n' || t[i + 2] == '\r' || t[i + 2] == ' '); bool again = key || any({ "while ", "goto" }), repair = any({ "flushdns", "winsock reset", "int ip reset" });
    // the headset
    if (any({ "adb", " shell ", "svc wifi" })) { if (any({ "svc wifi", "cmd wifi", "cmd -w wifi", "set-wifi-enabled", "svc data", "airplane_mode_on", "connectivity airplane-mode", "wlan0 down" })) return is(ScriptUse::Cheat, "it switches the headset's Wi-Fi off and on, which works as a lag switch"); if (any({ "iptables", "tc qdisc" })) return is(ScriptUse::Cheat, "it holds back the headset's network traffic"); if (has("frida")) return is(ScriptUse::Cheat, "it loads Frida into the headset"); if (has("setprop debug.oculus")) return loop ? is(ScriptUse::Cheat, "it changes hidden headset settings over and over") : is(ScriptUse::Suspicious, "it changes hidden headset settings"); if (any({ "adb tcpip", "adb.exe tcpip", " tcpip 5" })) return is(ScriptUse::Suspicious, "it opens the headset's debug connection over Wi-Fi"); }
    // this PC's network
    if (any({ "pydivert", "windivert" })) return is(ScriptUse::Cheat, "it catches network packets and can hold them back, as a lag switch does"); bool game = any({ "gorilla tag", "gorillatag", "gorilla_tag" });
    bool off = any({ "disable-netadapter", "admin=disable", "admin=disabled", "admin = disable", "netsh wlan disconnect", "ipconfig /release" }) || (has("netsh interface set interface") && has("disable")) || (has("netadapter") && has("disable")) || (any({ "devcon disable", "pnputil /disable-device" }) && has("net")), on = any({ "enable-netadapter", "admin=enable", "netsh wlan connect", "ipconfig /renew" }) || (has("netsh interface set interface") && has("enable")) || (has("netadapter") && has("enable"));
    if (off && on && (key || (again && !repair))) return is(ScriptUse::Cheat, "it switches this PC's network off and on again, which works as a lag switch"); bool rule = (has("advfirewall firewall add rule") && has("action=block")) || (has("new-netfirewallrule") && has("block")) || (has("firewall") && has("enable=yes") && has("enable=no")); if (rule && (game || key)) return is(ScriptUse::Cheat, "it blocks the network in the firewall and lets it through again, which works as a lag switch"); if (rule || (off && loop && !repair)) return is(ScriptUse::Suspicious, "it cuts the network on this PC");
    // the game's memory, and SteamVR's play space
    if (any({ "pymem", "readprocessmemory", "writeprocessmemory", "readwritememory" }) && game) return is(ScriptUse::Cheat, "it reads or changes Gorilla Tag's memory"); if (has("setworkingstandingzeroposetorawtrackingpose") && loop) return is(ScriptUse::Suspicious, "it moves the SteamVR play space"); return ScriptUse::None;
}
bool scriptFile(const std::wstring& p) { auto e = extension(p); for (auto x : { L".bat", L".cmd", L".ps1", L".py", L".pyw", L".ahk", L".vbs", L".js", L".sh", L".psm1", L".lua" }) if (ieq(e, x)) return true; return false; }
std::string scriptText(const std::wstring& f) { auto t = readText(f, 2u << 20); if (t.size() > 2 && (u8)t[0] == 0xFF && (u8)t[1] == 0xFE) return U(std::wstring((const wchar_t*)(t.data() + 2), (t.size() - 2) / 2)); return t; }
std::vector<Script> findScripts(std::vector<std::wstring> dirs, const std::function<bool()>& stop) {
    if (dirs.empty()) for (auto& id : { FOLDERID_Desktop, FOLDERID_Downloads, FOLDERID_Documents }) { PWSTR p = nullptr; if (SUCCEEDED(SHGetKnownFolderPath(id, 0, nullptr, &p))) dirs.push_back(p); CoTaskMemFree(p); }
    std::vector<Script> r; int read = 0; double end = nowSeconds() + 60; for (auto& d : dirs) walk(d, 4, [&](const std::wstring& f, const WIN32_FIND_DATAW& x) { if ((x.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || !scriptFile(f) || x.nFileSizeHigh || x.nFileSizeLow > 2u << 20 || read > 20000 || nowSeconds() > end || stop()) return; read++; std::string why; if (auto u = scriptUse(scriptText(f), why); u != ScriptUse::None) r.push_back({ f, why, u, filetimeToUnix(ft64(x.ftLastWriteTime)) }); }); return r;
}
std::wstring processCommand(u32 pid) {
    static auto q = ntdll<NTSTATUS(NTAPI*)(HANDLE, int, void*, ULONG, ULONG*)>("NtQueryInformationProcess"); if (!q) return L""; if (Handle p(OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid)); p) { Bytes b(1 << 17); ULONG n = 0; if (q(p, 60, b.data(), (ULONG)b.size(), &n) >= 0) { auto u = (UNICODE_STRING*)b.data(); if (u->Buffer && u->Length) return std::wstring(u->Buffer, u->Length / 2); } }
    // The other way, for systems that do not answer the question above: read it where the process itself keeps it.
    Handle p(OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, FALSE, pid)); PROCESS_BASIC_INFORMATION i{}; if (!p || q(p, 0, &i, sizeof i, nullptr) < 0) return L""; auto rd = [&](const void* at, void* to, size_t n) { SIZE_T g = 0; return ReadProcessMemory(p, at, to, n, &g) && g == n; }; void* pp = nullptr; UNICODE_STRING u{}; if (!rd((u8*)i.PebBaseAddress + 0x20, &pp, 8) || !rd((u8*)pp + 0x70, &u, sizeof u) || !u.Buffer) return L""; std::wstring t(u.Length / 2, 0); return rd(u.Buffer, t.data(), u.Length) ? t : L"";
}
std::vector<RunningScript> runningScripts() {
    std::vector<RunningScript> r; u32 me = GetCurrentProcessId(); for (auto& p : processes(false)) {
        if (p.pid == me || !p.pid) continue; RunningScript s; s.pid = p.pid; s.name = p.name; s.adb = ieq(p.name, L"adb.exe"); bool host = istarts(p.name, L"AutoHotkey"), shell = ieq(p.name, L"netsh.exe") || ieq(p.name, L"ipconfig.exe"); for (auto h : { L"cmd.exe", L"python.exe", L"pythonw.exe", L"py.exe", L"powershell.exe", L"pwsh.exe", L"wscript.exe", L"cscript.exe", L"node.exe", L"bash.exe", L"lua.exe" }) host |= ieq(p.name, h); if (!s.adb && !host && !shell) continue;
        s.command = processCommand(p.pid); s.use = scriptUse((s.adb ? "adb " : "") + U(s.command), s.why); if (host && s.use != ScriptUse::Cheat) { int n = 0; if (auto a = CommandLineToArgvW(s.command.c_str(), &n)) { for (int i = 1; i < n; i++) { std::wstring f = a[i]; while (!f.empty() && f[0] == L'"') f.erase(0, 1); if (!scriptFile(f) || !exists(f)) continue; std::string w; if (auto x = scriptUse(scriptText(f), w); x > s.use) { s.use = x; s.why = w; s.file = f; } } LocalFree(a); } } r.push_back(std::move(s));
    } return r;
}
}
