// Finds Steam apps and verifies them against Steam's own depot manifests. A new game build brings its own manifest, so this
// follows Gorilla Tag and SteamVR updates by itself; nothing has to be published for a new version.
#pragma once
#include "trust.h"
namespace anarchy {
struct SteamApp { u32 appId = 0; std::wstring steam, library, dir; std::string buildId, name; bool busy = false; std::string busyWhy; std::vector<std::pair<u32, u64>> depots; };
std::optional<std::wstring> steamPath();
std::vector<std::wstring> steamLibraries();
std::optional<SteamApp> findApp(u32 appId);
std::optional<SteamApp> parseAppManifest(const std::string& acf);         // everything except the folders
struct ManifestFile { std::wstring path; u64 size = 0; std::string sha1; bool dir = false; };
struct DepotManifest { u32 depot = 0; u64 id = 0; std::vector<ManifestFile> files; };
std::optional<DepotManifest> parseManifest(const Bytes& data, std::string& error);
struct Verification {
    bool available = false; std::string detail, buildId, fingerprint;      // fingerprint: identical on every honest PC with this build
    std::map<std::wstring, std::string> reference;                          // lower-case full path -> sha256 ("" = modified)
    std::vector<std::wstring> modified, missing, extra; size_t checked = 0;
    bool clean() const { return available && modified.empty() && missing.empty(); }
};
/// Every file Steam installed for the app, lower case and relative to its folder. Nothing when Steam's lists cannot be read.
std::optional<std::set<std::wstring>> steamFiles(const SteamApp& app);
bool loadsCode(const std::wstring& rel);                                   // files a cheat could use to run code or change behaviour
Verification verifyApp(const SteamApp& app, const std::function<void(size_t, size_t)>& progress = {});
}
