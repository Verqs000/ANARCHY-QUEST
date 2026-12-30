// Anarchy Quest: checks a standalone headset over the debug connection the player allows, gets it ready for a match, and reads
// what the headset remembers. Everything that decides something works on plain text, so it is tested with a scripted headset.
#pragma once
#include "core/engine.h"
#include "net/client.h"
namespace anarchy::quest {
using net::Item; using net::Grade; using net::gradeName; using net::base64; using net::unbase64;
inline constexpr const char* kVersion = "1.2.0", *kGame = "com.AnotherAxiom.GorillaTag", *kApp = "gg.anarchy.quest";
/// Who signs the real Gorilla Tag. Android refuses an update signed by anyone else, so game updates need no new checker.
inline constexpr const char* kGameCert = "53FC84C076009020B9152F3C81ADD1EC1BE0A23E207FBCE48D124F7419F4EE98";

struct Reply { int code = -1; std::string out; bool ok() const { return code == 0; } };
struct Adb { virtual ~Adb() = default; virtual Reply run(const std::vector<std::string>& args, int ms = 20000) = 0; };
std::unique_ptr<Adb> openAdb(const std::wstring& exe); std::wstring findAdb();
/// Downloads Google's own adb and accepts it only with Google's signature. Returns "" or what went wrong.
std::string fetchAdb();
struct Headset { std::string serial, state, model; }; std::vector<Headset> headsets(Adb& a);

struct AppInfo { std::string name, version, path, installer, initiator; i64 code = 0, first = 0, last = 0; bool system = false, debuggable = false; std::set<std::string> perms; bool store() const; };
struct Setting { std::string name, value; bool allowed = true; };

// ---- reading what the headset prints ----
std::map<std::string, std::string> parseProps(const std::string& t);
std::map<std::string, AppInfo> parsePackages(const std::string& t, int zoneSeconds);
bool settingWatched(const std::string& n); bool settingAllowed(const std::string& n, const std::string& v);
struct AppEvent { i64 when = 0; std::string package, what; };
std::vector<AppEvent> parseBattery(const std::string& t, int zoneSeconds);            // apps added and removed, from the battery history
std::map<std::string, i64> parseUsage(const std::string& t, int zoneSeconds);          // app -> last time it was used, also for removed apps
struct ShellProgram { int pid = 0; std::string text; };
std::vector<ShellProgram> shellPrograms(const std::string& ps);                         // programs that kept running with debug rights
/// A headset menu setting that matters in a match and looks switched on. Meta does not publish the names, so they are matched by what they are about.
std::vector<Setting> menuSettings(const std::string& list);
i64 parseTime(const std::string& t, int zoneSeconds);
/// Certificates (SHA-256) from an APK's signature block. `read(offset, count)` returns bytes of the file.
std::vector<std::string> apkCerts(const std::function<std::string(u64, size_t)>& read, u64 size);
std::vector<std::string> apkFiles(const std::function<std::string(u64, size_t)>& read, u64 size);
/// What an APK says about itself, read from the file and not from what the headset was told.
struct Apk { bool read = false, debuggable = false, vpn = false, accessibility = false; std::string package; i64 code = 0; std::set<std::string> perms, words; std::vector<std::string> files, certs; bool publicKey = false; };
/// Reads the compiled AndroidManifest.xml.
bool parseManifest(const std::string& xml, Apk& a);
/// The words worth finding in an app's code, as a pattern for grep, and what each one means.
std::string codePattern();
/// How much an app from outside the store looks like a cheat, from what it can do and what it carries. Names of apps do not matter.
double appRisk(const AppInfo& a, bool vpn, bool accessibility, const std::vector<std::string>& files, std::string& why, const std::set<std::string>& words = {});
/// The same for an APK file that lies on the headset.
double fileRisk(const Apk& a, std::string& why);

struct LogLine { int n = 0; i64 wall = 0, elapsed = 0, awake = 0; std::string kind, text; int level = 0; };
struct LogCheck { bool intact = false; std::string problem; std::vector<LogLine> lines; double minutes = 0; bool locked = false, ended = false; };
LogCheck checkLog(const std::string& text, const Bytes& key);

struct Match { std::string code, serial, boot; Bytes key; i64 started = 0; std::map<std::string, i64> apps; bool open = false; };
struct Result { std::vector<Item> items; std::vector<Setting> settings; std::map<std::string, AppInfo> apps; std::string model, os, gameVersion, gameHash; i64 time = 0; int count(Grade g) const { int n = 0; for (auto& i : items) n += i.grade == g; return n; } bool blocked() const { for (auto& i : items) if (i.block) return true; return false; } };

class Client {
public:
    Client(Adb& a, std::string serial, EventLog& log) : adb(a), serial(std::move(serial)), log(log) {}
    std::function<void(std::string)> step = [](std::string) {}; std::atomic<bool>* cancel = nullptr;
    Result check(bool history);                              // history: also what the headset remembers
    std::vector<std::string> fix();                          // puts settings outside the rules back; returns what was changed
    std::string uninstall(const std::string& package);      // refuses the game, store apps and system apps
    std::string removeFile(const std::string& path);         // an app file in the shared storage, nothing else
    std::string installApp(const Bytes& apk);                // the headset part, byte for byte the one this program carries
    std::string begin(Match& m, const Bytes& apk, const std::string& join = "", const std::string& player = "", const std::function<std::string(const Match&)>& announce = {});   // "" when the match is protected
    Result collect(Match& m, const Bytes& apk);              // the match's record, plus a full check
    std::string sh(const std::string& cmd, int ms = 20000); std::string call(const std::string& method, const std::string& arg = "");
    bool appGenuine(const Bytes& apk);
private:
    Adb& adb; std::string serial; EventLog& log; int zone_ = 0; Reply on(std::vector<std::string> args, int ms = 20000); std::string bytes(const std::string& path, u64 size, u64 at, size_t n); void history(Result& r); Apk open(const std::string& path); void looseFiles(Result& r); void accounts(Result& r, const std::set<std::string>& user); void note(const std::string& kind, const std::string& text, Level l = Level::Info, Evidence e = {});
};
Match loadMatch(); void saveMatch(const Match& m); void clearMatch();
Bytes carriedApp();                                          // the APK inside this program
std::string reportText(const Result& r, const EventLog& log);
std::string quoted(const std::string& s);                    // for the headset's shell
}
