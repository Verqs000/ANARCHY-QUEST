#include "engine.h"
#include "policy.h"
#include <nlohmann/json.hpp>
#include <algorithm>
#include <dpapi.h>
namespace anarchy {
using json = nlohmann::json;
const char* levelName(Level l) { static const char* n[] = { "Info", "Suspicious", "High", "Confirmed" }; return n[(int)l]; }
ScoreResult combine(const std::vector<std::pair<double, bool>>& k) {
    double miss = 1; bool sure = false; for (auto [w, c] : k) { miss *= 1 - std::clamp(w, 0.0, 1.0); sure |= c && w >= 0.9; } double s = 1 - miss;
    Level l = s >= .9 ? Level::Confirmed : s >= .7 ? Level::High : s >= .35 ? Level::Suspicious : Level::Info; if (l == Level::Confirmed && k.size() < 2 && !sure) l = Level::High; return { s, l };
}
static std::string dump(const json& j) { return j.dump(-1, ' ', false, json::error_handler_t::replace); }
static json body(const Event& e) { return { {"t", e.time}, {"id", e.id}, {"m", e.module}, {"k", e.kind}, {"s", e.subject}, {"x", e.summary}, {"a", e.action}, {"l", (int)e.level}, {"w", e.score}, {"e", e.evidence}, {"p", e.prev} }; }
static Bytes logKey(const std::wstring& dir) {
    auto p = join(dir, L"log.key"); DATA_BLOB in{}, out{};
    if (auto b = readFile(p, 4096)) { in = { (DWORD)b->size(), b->data() }; if (CryptUnprotectData(&in, nullptr, nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &out)) { Bytes k(out.pbData, out.pbData + out.cbData); LocalFree(out.pbData); if (k.size() == 32) return k; } }
    auto k = randomBytes(32); in = { 32, k.data() }; if (CryptProtectData(&in, L"AnarchyChecker", nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &out)) { writeFileAtomic(p, out.pbData, out.cbData); LocalFree(out.pbData); } return k;
}
EventLog::EventLog(std::wstring dir) { CreateDirectoryW(dir.c_str(), nullptr); key_ = logKey(dir); auto t = timeText(unixNow()); std::replace(t.begin(), t.end(), ':', '-'); std::replace(t.begin(), t.end(), ' ', '_'); file_ = join(dir, W("log-" + t + "-" + shortId().substr(0, 4) + ".jsonl")); last_ = "start"; }
void EventLog::append(Event& e) {
    std::lock_guard l(m_); if (!e.time) e.time = unixNow(); if (e.id.empty()) e.id = shortId(); e.prev = last_; auto j = body(e); e.hash = hmac256(key_, dump(j)); j["h"] = e.hash; last_ = e.hash; auto line = dump(j) + "\n";
    Handle f(CreateFileW(file_.c_str(), FILE_APPEND_DATA, FILE_SHARE_READ, nullptr, OPEN_ALWAYS, 0, nullptr)); DWORD w = 0; if (f && WriteFile(f, line.data(), (DWORD)line.size(), &w, nullptr)) bytes_ += w; all_.push_back(e); if (all_.size() > 5000) all_.erase(all_.begin(), all_.begin() + 1000);
}
std::vector<Event> EventLog::recent(size_t n) const { std::lock_guard l(m_); return { all_.end() - std::min(n, all_.size()), all_.end() }; }
std::string EventLog::verify(const std::wstring& file) {
    auto key = logKey(dirName(file)); auto t = readText(file); std::string prev = "start"; size_t at = 0; int line = 0;
    while (at < t.size()) { auto e = t.find('\n', at); if (e == std::string::npos) return fmt("line %d is cut off", line + 1); line++; auto j = json::parse(t.substr(at, e - at), nullptr, false); at = e + 1; if (!j.is_object() || !j["h"].is_string() || !j["p"].is_string()) return fmt("line %d is not a log entry", line);
        std::string h = j["h"]; j.erase("h"); if (j["p"] != prev) return fmt("entries are missing before line %d", line); if (hmac256(key, dump(j)) != h) return fmt("line %d was edited", line); prev = h; } return {};
}
std::string EventLog::verifyLive() const { std::lock_guard l(m_); if (!bytes_) return {}; auto e = verify(file_); if (!e.empty()) return e; WIN32_FILE_ATTRIBUTE_DATA d{}; if (!GetFileAttributesExW(file_.c_str(), GetFileExInfoStandard, &d)) return "the log file was deleted"; return ((u64)d.nFileSizeHigh << 32 | d.nFileSizeLow) == bytes_ ? "" : "the log file was shortened or extended by another program"; }

void Engine::info(const std::string& m, const std::string& k, const std::string& t, Evidence e) { Event x; x.module = m; x.kind = k; x.subject = "info"; x.summary = t; x.evidence = std::move(e); log.append(x); }
void Engine::detail(Module& m, std::string t, bool d) { std::lock_guard l(m_); m.detail = std::move(t); m.degraded = d; }
std::vector<ModuleStatus> Engine::status() const { std::lock_guard l(m_); std::vector<ModuleStatus> r; for (auto& m : modules) r.push_back({ m->name, m->title, m->description, m->detail, running_, m->degraded, m->failures >= 3, m->avgMs, m->maxMs, m->signals }); return r; }
void Engine::report(Signal s) {
    Event e; std::function<std::string()> remedy; bool end = false;
    { std::lock_guard l(m_); for (auto& m : modules) if (s.module == m->name) m->signals++; auto& sub = subjects_[s.subject]; auto it = sub.kinds.find(s.kind); if (it != sub.kinds.end() && it->second.weight >= s.weight) { if (!s.remedy) return; }
      else sub.kinds[s.kind] = s; std::vector<std::pair<double, bool>> k; std::string kinds; for (auto& [n, x] : sub.kinds) { k.push_back({ x.weight, x.conclusive }); kinds += (kinds.empty() ? "" : ", ") + n; } auto r = combine(k); if (r.level == Level::Confirmed && policy::onlyFlag(s.subject)) r.level = Level::High; bool repeat = it != sub.kinds.end() && r.level <= sub.level; sub.level = r.level;
      e.level = r.level; e.score = r.score; e.module = s.module; e.kind = s.kind; e.subject = s.subject; e.summary = s.summary; e.evidence = s.evidence; if (k.size() > 1) e.evidence["allSignals"] = kinds; if (!s.file.empty()) e.evidence["file"] = U(s.file);
      if (repeat && !s.remedy) return; if (r.level >= Level::Suspicious && s.remedy && enforce) remedy = s.remedy; if ((int)r.level > verdict_) verdict_ = (int)r.level; end = r.level == Level::Confirmed && policy::kEndSessionOnConfirmed && enforce && running_; }
    if (remedy) { try { e.action = remedy(); } catch (...) { e.action = "The automatic fix failed"; } }
    if (end) e.action += (e.action.empty() ? "" : "; ") + std::string("Game closed"); else if (e.action.empty()) e.action = e.level == Level::Info ? "Noted" : "Flagged for review"; log.append(e);
    if (end) { std::lock_guard l(m_); if (endReason_.empty()) endReason_ = "Closed by Anarchy Checker: " + s.summary; if (s_ && s_->game) TerminateProcess(s_->game, 0xA3A3A3); stop_ = true; }
}
bool Engine::start(std::unique_ptr<Session> s) {
    if (running_) return false; if (thread_.joinable()) thread_.join(); { std::lock_guard l(m_); s_ = std::move(s); subjects_.clear(); endReason_.clear(); verdict_ = 0; for (auto& m : modules) { m->failures = 0; m->next = 0; m->ticks = 0; m->avgMs = m->maxMs = 0; m->signals = 0; m->detail = "Starting"; m->degraded = false; } }
    s_->started = nowSeconds(); s_->id = shortId(); pid_ = s_->pid; stop_ = false; closeGame_ = true; running_ = true; info("engine", "session-start", "Protection started", { {"pid", std::to_string(s_->pid)}, {"game", U(s_->exe)}, {"build", s_->app.buildId}, {"policy", fmt("built-in revision %d", policy::kRevision)}, {"administrator", isElevated() ? "yes" : "no"} });
    thread_ = std::thread([this] { loop(); }); return true;
}
void Engine::loop() {
    // Below-normal priority and small slices: the checker must lose every fight for CPU time against the game.
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL); for (auto& m : modules) { try { m->attach(*this, *s_); } catch (const std::exception& x) { m->failures = 3; detail(*m, std::string("Could not start: ") + x.what(), true); } }
    double busy = 0, since = nowSeconds();
    while (!stop_) {
        if (!s_->alive()) { std::lock_guard l(m_); if (endReason_.empty()) endReason_ = "Game closed"; break; }
        for (auto& m : modules) { if (stop_) break; double t = nowSeconds(); if (t < m->next) continue; bool ok = true; std::string err; try { m->tick(*this, *s_); } catch (const std::exception& x) { ok = false; err = x.what(); } catch (...) { ok = false; err = "unknown error"; }
            double ms = (nowSeconds() - t) * 1000; busy += ms / 1000; if (!ok && !s_->alive()) break; int fail; { std::lock_guard l(m_); m->ticks++; m->avgMs += (ms - m->avgMs) / std::min<u64>(m->ticks, 50); m->maxMs = std::max(m->maxMs, ms); m->next = nowSeconds() + m->interval; if (ok) { m->failures = 0; m->lastOk = t; } else { m->failures++; m->detail = "Error: " + err; m->degraded = true; } fail = m->failures; }
            if (fail == 3 && m->required) report({ "engine", "protection-lost", "protection:" + std::string(m->name), std::string("A required protection stopped working: ") + m->title + " (" + err + ")", 0.95, true, {}, {}, {} }); }
        if (double n = nowSeconds(); n - since > 5) { cpu_ = busy / (n - since) * 100; busy = 0; since = n; } Sleep(50);
    }
    finish();
}
void Engine::finish() {
    { Evidence sum; for (auto& m : status()) sum[m.title] = m.detail + fmt(" | average %.1f ms, longest %.1f ms", m.avgMs, m.maxMs); sum["Checker CPU"] = fmt("%.2f%% of a core", cpuPercent()); info("engine", "session-summary", "State of every protection when the match ended", sum); }
    for (auto& m : modules) { try { m->detach(*this, *s_); } catch (...) {} } if (closeGame_ && enforce && s_->alive()) TerminateProcess(s_->game, 0);
    if (closeGame_ && enforce) WaitForSingleObject(s_->game, 8000); DWORD code = 0;
    if (GetExitCodeProcess(s_->game, &code) && code >= 0xC0000000u && code != 0xC000013Au) { std::lock_guard l(m_); if (endReason_ == "Game closed") { endReason_ = fmt("Gorilla Tag crashed (code %08lx)", code) + (s_->age() < 90 ? " while it was starting" : ""); info("engine", "game-crashed", endReason_, { {"code", fmt("%08lx", code)}, {"after", fmt("%.0f seconds", s_->age())} }); } }
    if (ended) { try { ended(*s_); } catch (...) {} } std::string why = endReason(); info("engine", "session-end", "Protection ended: " + why, { {"verdict", levelName(verdict())}, {"minutes", fnum((nowSeconds() - s_->started) / 60)} });
    std::lock_guard l(m_); s_.reset(); pid_ = 0; running_ = false; for (auto& m : modules) { m->detail = "Waiting for a session"; m->degraded = false; }
}
void Engine::stop(const std::string& why, bool close) { if (running_) { { std::lock_guard l(m_); if (endReason_.empty()) endReason_ = why; } closeGame_ = close; stop_ = true; } if (thread_.joinable() && thread_.get_id() != std::this_thread::get_id()) thread_.join(); }
}
