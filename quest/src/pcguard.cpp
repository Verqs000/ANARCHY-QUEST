#include "pcguard.h"
#include "core/process.h"
namespace anarchy::quest {
std::vector<Item> scriptItems(const std::function<void(std::string)>& step, std::atomic<bool>* cancel, std::vector<std::wstring> dirs) { step("Looking for scripts that control the headset"); std::vector<Item> r; for (auto& s : findScripts(std::move(dirs), [&] { return cancel && *cancel; })) r.push_back({ "PC", U(fileName(s.path)), s.use == ScriptUse::Cheat ? "Cheat script" : "Unusual script", U(s.path) + ": " + s.why, s.use == ScriptUse::Cheat ? Grade::Strong : Grade::Look, s.when }); return r; }
std::vector<Item> PcGuard::look(bool stop) {
    std::vector<Item> r; auto say = [&](const std::wstring& key, Item i) { if (said_.insert(key).second) { i.when = unixNow(); r.push_back(std::move(i)); } }; auto end = [&](u32 pid) { if (!stop) return false; Handle p(OpenProcess(PROCESS_TERMINATE, FALSE, pid)); return p && TerminateProcess(p, 1); };
    if (processRunning(L"Gorilla Tag.exe")) say(L"pcgame", { "PC", "Gorilla Tag on the PC", "Running", "The PC version was running during a match that should be played on the headset", Grade::Strong });
    for (auto& s : runningScripts()) { auto what = s.file.empty() ? s.command : s.file; auto name = U(s.file.empty() ? s.name : fileName(s.file)); if (s.use == ScriptUse::Cheat) { bool ok = end(s.pid); say(what, { "PC", name, ok ? "Script stopped" : "Script running", U(what).substr(0, 260) + ": " + s.why, Grade::Strong }); } else if (s.adb) { if (end(s.pid)) say(L"adb", { "PC", "Debug connection", "Closed", "A program on the PC kept a debug connection for the headset during the match. It was closed", Grade::Note }); } else if (s.use == ScriptUse::Suspicious) say(what, { "PC", name, "Unusual script", U(what).substr(0, 260) + ": " + s.why, Grade::Look }); } return r;
}
}
