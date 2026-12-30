// Scripts that cheat from outside the game: they pull the network away for a moment, reach into a headset, or into the game's memory.
#pragma once
#include "util.h"
namespace anarchy {
enum class ScriptUse { None, Suspicious, Cheat };
/// What a script or command line does, from its text. Works whatever the file is called.
ScriptUse scriptUse(const std::string& text, std::string& why);
bool scriptFile(const std::wstring& path); std::string scriptText(const std::wstring& path); std::wstring processCommand(u32 pid);
struct Script { std::wstring path; std::string why; ScriptUse use = ScriptUse::None; i64 when = 0; }; std::vector<Script> findScripts(std::vector<std::wstring> dirs, const std::function<bool()>& stop);   // empty = Desktop, Downloads, Documents
struct RunningScript { u32 pid = 0; std::wstring name, command, file; std::string why; ScriptUse use = ScriptUse::None; bool adb = false; }; std::vector<RunningScript> runningScripts();
}
