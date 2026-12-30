// The engine: runs the modules on a schedule, combines their signals per subject, and decides.
#pragma once
#include "process.h"
#include "trust.h"
#include "steam.h"
#include <atomic>
#include <memory>
#include <thread>
namespace anarchy {
enum class Level { Info, Suspicious, High, Confirmed };
const char* levelName(Level l);
struct Signal {
    std::string module, kind, subject, summary; double weight = 0; bool conclusive = false; Evidence evidence; std::wstring file;
    std::function<std::string()> remedy;                    // run once when the level reaches Suspicious; returns what it did ("" = nothing)
};
struct Event { i64 time = 0; std::string id, module, kind, subject, summary, action; Level level = Level::Info; double score = 0; Evidence evidence; std::string prev, hash; };
struct ScoreResult { double score = 0; Level level = Level::Info; };
/// Independent kinds combine as 1 - product(1 - w). "Confirmed" needs two kinds, or one that is conclusive by itself.
ScoreResult combine(const std::vector<std::pair<double, bool>>& kinds);

class EventLog {                                            // hash-chained file: removing or editing a line breaks the chain
public:
    explicit EventLog(std::wstring dir); void append(Event& e); std::vector<Event> recent(size_t n = 500) const;
    static std::string verify(const std::wstring& file);   // "" = intact
    std::wstring file() const { return file_; }
    std::string verifyLive() const;
private: mutable std::mutex m_; std::wstring file_; std::string last_, fileHead_; std::vector<Event> all_; Bytes key_; u64 bytes_ = 0;
};

struct Session {
    u32 pid = 0; Handle game; SteamApp app; std::wstring exe; double started = 0; std::string id; MemoryMap map; std::map<u64, std::wstring> paths; double mapTime = -1;
    void refresh(double maxAge = 2.0) { if (nowSeconds() - mapTime > maxAge) { map = MemoryMap::capture(game, paths); mapTime = nowSeconds(); } }
    bool alive() const { return game && WaitForSingleObject(game, 0) == WAIT_TIMEOUT; }
    double age() const { return nowSeconds() - started; }
};
class Engine;
class Module {
public:
    Module(const char* n, const char* t, const char* d, double iv, bool req = false) : name(n), title(t), description(d), interval(iv), required(req) {}
    virtual ~Module() = default; virtual void attach(Engine&, Session&) {} virtual void tick(Engine&, Session&) = 0; virtual void detach(Engine&, Session&) {}
    const char *name, *title, *description; double interval; bool required;
    // written by the scheduler / module under Engine::status()
    std::string detail = "Waiting for a session"; bool degraded = false; int failures = 0; double next = 0, lastOk = 0, avgMs = 0, maxMs = 0; u64 ticks = 0; int signals = 0;
};
struct ModuleStatus { std::string name, title, description, detail; bool running = false, degraded = false, failed = false; double avgMs = 0, maxMs = 0; int signals = 0; };

class Engine {
public:
    Engine(TrustService& t, EventLog& l) : trust(t), log(l) {} ~Engine() { stop("Anarchy Checker closed"); }
    TrustService& trust; EventLog& log; std::vector<std::unique_ptr<Module>> modules;
    bool start(std::unique_ptr<Session> s); void stop(const std::string& why, bool closeGame = true); bool running() const { return running_; }
    void report(Signal s); void info(const std::string& module, const std::string& kind, const std::string& text, Evidence e = {});
    void detail(Module& m, std::string text, bool degraded = false);
    Level verdict() const { return (Level)verdict_.load(); } std::string endReason() const { std::lock_guard l(m_); return endReason_; }
    std::vector<ModuleStatus> status() const; double cpuPercent() const { return cpu_; } u32 gamePid() const { return pid_; }
    std::function<void(const Session&)> ended;              // called once the game is closed and the protections are off
    bool enforce = true;                                    // only the test program changes this
private:
    void loop(); void finish(); mutable std::mutex m_; struct Subject { std::map<std::string, Signal> kinds; Level level = Level::Info; std::set<std::string> remedied; };
    std::map<std::string, Subject> subjects_; std::unique_ptr<Session> s_; std::thread thread_; std::atomic<bool> stop_{ false }, running_{ false }; std::atomic<int> verdict_{ 0 }; std::atomic<double> cpu_{ 0 }; std::atomic<u32> pid_{ 0 }; std::string endReason_; bool closeGame_ = true;
};
}
