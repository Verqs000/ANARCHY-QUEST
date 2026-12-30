#include "client.h"
namespace anarchy::net {
using nlohmann::json;
SteamUser steamUser() {
    SteamUser u; auto v = regGet(HKEY_CURRENT_USER, L"Software\\Valve\\Steam\\ActiveProcess", L"ActiveUser"); auto p = regGet(HKEY_CURRENT_USER, L"Software\\Valve\\Steam", L"SteamPath"); if (v && v->dword()) u.id = std::to_string(76561197960265728ull + v->dword()); if (!p) return u; auto t = readText(join(p->str(), L"config\\loginusers.vdf"), 1 << 20);
    auto value = [&](size_t from, size_t to, const char* k) { auto i = t.find(std::string("\"") + k + "\"", from); if (i == std::string::npos || i > to) return std::string(); i = t.find('"', i + strlen(k) + 2); auto e = i == std::string::npos ? i : t.find('"', i + 1); return e == std::string::npos ? std::string() : t.substr(i + 1, e - i - 1); };
    if (u.id.empty()) for (size_t i = 0; (i = t.find("\"7656119", i)) != std::string::npos; i++) { auto e = t.find('}', i); if (value(i, e, "MostRecent") == "1") { u.id = t.substr(i + 1, 17); break; } } if (!u.id.empty()) if (auto i = t.find("\"" + u.id + "\""); i != std::string::npos) u.name = value(i, t.find('}', i), "PersonaName"); return u;
}
static json items(const std::vector<Item>& v) { json a = json::array(); for (auto& i : v) a.push_back({ (int)i.grade, i.group, i.name, i.verdict, i.why, i.when }); return a; }
static std::string dump(const json& j) { return j.dump(-1, ' ', false, json::error_handler_t::replace); }
static std::string b64(const Bytes& b) { return base64(std::string(b.begin(), b.end())); }
std::string Link::login(const std::string& code, const std::string& name) {
    logout(); auto h = readJoinCode(code); if (!h.ok()) return "That join code is not complete. Copy it again from the referee"; if (name.find_first_not_of(' ') == std::string::npos) return "Type your name first, so the referee knows who you are"; auto me = loadIdentity(); if (!me.ok()) return "This PC could not make a player ID"; { std::lock_guard l(m_); host_ = h; name_ = name; text_ = code; me_ = me; key_ = randomBytes(32); n_ = 0; pending_.clear(); s_ = {}; s_.id = me.id(); next_ = kept_; }
    if (auto e = send({}); !e.empty()) return e; { std::lock_guard l(m_); s_.on = true; } stop_ = false; thread_ = std::thread([this] { loop(); }); return "";
}
/// An empty body means: log in.
std::string Link::send(json body) {
    std::string msg; JoinCode h; { std::lock_guard l(m_); h = host_; if (body.is_null() || body.empty()) { auto u = steamUser(); auto b = dump({ { "room", sha256(h.key.data(), h.key.size()) }, { "key", b64(key_) }, { "name", name_ }, { "app", app_ }, { "version", version_ }, { "steam", u.id }, { "steamName", u.name } }); msg = dump({ { "type", "login" }, { "body", b }, { "open", b64(me_.open) }, { "sig", b64(sign(me_, b)) } }); } else { auto b = body.get<std::string>(); msg = dump({ { "type", "pc" }, { "id", s_.id }, { "body", b }, { "proof", hmac256(key_, b) } }); } }
    auto t = askHost(h, msg); if (t.empty()) return "The referee cannot be reached. Check the code, and that the referee is hosting"; auto j = json::parse(t, nullptr, false); if (!j.is_object()) return "The referee's answer was not understood"; if (j.contains("error")) return "The referee refused: " + j.value("error", ""); std::string ask; { std::lock_guard l(m_); auto was = s_.entry; s_.entry = j.value("state", ""); s_.answering = true; s_.match = j.value("code", ""); if (s_.entry == "in" && was != "in") { json k = kept_; k.update(next_); next_ = k; sent_ = 0; } ask = j.value("ask", ""); } if (!ask.empty()) asked(ask); return "";
}
bool Link::talk() {
    std::lock_guard one(talk_); std::string b; { std::lock_guard l(m_); if (pending_.empty()) { json x = next_; x["n"] = ++n_; if (!wait_.empty()) { size_t k = std::min<size_t>(wait_.size(), 200); x["items"] = items({ wait_.begin(), wait_.begin() + k }); wait_.erase(wait_.begin(), wait_.begin() + k); } next_ = json::object(); pending_ = dump(x); } b = pending_; }
    auto e = send(json(b)); if (e.empty()) { std::lock_guard l(m_); pending_.clear(); s_.note.clear(); return true; }
    bool again = e.find("unknown player") != std::string::npos; if (again) { if (send({}).empty()) { std::lock_guard l(m_); json k = kept_; k.update(next_); next_ = k; sent_ = 0; return false; } } std::lock_guard l(m_); if (e.rfind("The referee refused", 0) == 0) pending_.clear(); else s_.answering = false; s_.note = e; return false;
}
void Link::live() {
    std::string msg; JoinCode h; { std::lock_guard l(m_); if (!own_ || match_.empty()) return; std::string t; for (size_t i = sent_; i < lines_.size() && i < (size_t)sent_ + 200; i++) t += lines_[i] + "\n"; if (t.empty()) return; h = host_; msg = dump({ { "type", "live" }, { "code", match_ }, { "from", sent_ }, { "lines", t } }); } auto j = json::parse(askHost(h, msg), nullptr, false); if (j.is_object() && j.contains("have")) { std::lock_guard l(m_); sent_ = std::clamp(j.value("have", 0), 0, (int)lines_.size()); }
}
void Link::loop() { for (int i = 0; !stop_; i++) { try { talk(); if (state().in()) live(); } catch (const std::exception&) { } for (int k = 0; k < 25 && !stop_; k++) { bool now; { std::lock_guard l(m_); now = !wait_.empty() && s_.answering && k > 5; } if (now) break; Sleep(100); } } }
void Link::logout() { stop_ = true; if (thread_.joinable()) thread_.join(); if (state().in() && state().answering) try { talk(); live(); } catch (const std::exception&) { } std::lock_guard l(m_); if (s_.on) s_ = {}; }
Link::State Link::state() const { std::lock_guard l(m_); return s_; } std::string Link::code() const { std::lock_guard l(m_); return text_; }
void Link::push(const std::vector<Item>& v) { std::lock_guard l(m_); if (!s_.on) return; for (auto& i : v) if (wait_.size() < 1000) wait_.push_back(i); }
void Link::set(const std::string& k, json v) { std::lock_guard l(m_); kept_[k] = v; next_[k] = std::move(v); }
std::string Link::beginMatch(const std::string& code, const Bytes& key, bool own) {
    { std::lock_guard l(m_); match_ = code; matchKey_ = key; own_ = own; lines_.clear(); prev_.clear(); sent_ = 0; began_ = (i64)GetTickCount64(); } set("match", { { "code", code }, { "key", b64(key) } }); if (!state().in()) return "The referee has not let you in yet"; for (int i = 0; i < 3; i++) { talk(); if (state().match == code) return ""; } auto n = state().note; return n.empty() ? "The referee stopped answering" : n;
}
void Link::record(const std::string& kind, int lv, const std::string& t) { std::lock_guard l(m_); if (!own_ || match_.empty()) return; lines_.push_back(recordLine(matchKey_, prev_, (int)lines_.size(), unixNow() * 1000, (i64)GetTickCount64() - began_, kind, lv, t)); }
void Link::endMatch(const std::string& t) { record("end", 0, t); std::lock_guard l(m_); kept_.erase("match"); next_.erase("match"); }
}
