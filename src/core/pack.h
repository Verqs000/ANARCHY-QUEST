// What is needed to hand results to somebody: names taken out, files in one zip.
#pragma once
#include "util.h"
namespace anarchy {
/// Takes the Windows user name and the PC name out of a text.
std::string hideNames(std::string text, const std::wstring& user, const std::wstring& pc);
Bytes makeZip(const std::vector<std::pair<std::string, std::string>>& files);
}
