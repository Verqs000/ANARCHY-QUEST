// The player's PC during a Quest match: scripts that reach for the headset or cut the network are ended.
#pragma once
#include "core/scripts.h"
#include "quest.h"
namespace anarchy::quest {
std::vector<Item> scriptItems(const std::function<void(std::string)>& step, std::atomic<bool>* cancel, std::vector<std::wstring> dirs = {});   // looks where people keep files; changes nothing
/// Runs while a match is open: ends scripts that reach for the headset, and other debug connections. `stop` false = only look.
class PcGuard { public: std::vector<Item> look(bool stop); private: std::set<std::wstring> said_; };
}
