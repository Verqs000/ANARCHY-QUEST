// The player's side of the referee connection. Logs in once, then reports by itself every few seconds.
#pragma once
#include "referee.h"
namespace anarchy::net {
struct SteamUser { std::string id, name; }; SteamUser steamUser();                              // who is logged in to Steam on this PC
class Link {
public:
    Link(std::string app, std::string version) : app_(std::move(app)), version_(std::move(version)) {} ~Link() { logout(); }
    struct State { bool on = false, answering = false; std::string entry, note, id, match; bool in() const { return on && entry == "in"; } };
    std::string login(const std::string& code, const std::string& name); void logout(); State state() const; std::string code() const;
    void push(const std::vector<Item>& v); void set(const std::string& key, nlohmann::json v);                     // sent with the next message, and again after a new login
    /// Tells the referee which match belongs to this player. `own`: this program writes the record (otherwise the headset does).
    std::string beginMatch(const std::string& code, const Bytes& key, bool own); void record(const std::string& kind, int level, const std::string& text); void endMatch(const std::string& text);
    std::function<void(std::string)> asked = [](std::string) {};
private:
    void loop(); bool talk(); void live(); std::string send(nlohmann::json body);
    std::string app_, version_, name_, text_; JoinCode host_; Identity me_; mutable std::mutex m_; std::mutex talk_; State s_; Bytes key_; int n_ = 0; std::string pending_; std::vector<Item> wait_; nlohmann::json next_ = nlohmann::json::object(), kept_ = nlohmann::json::object(); std::thread thread_; std::atomic<bool> stop_{ false };
    bool own_ = false; std::string match_, prev_; Bytes matchKey_; std::vector<std::string> lines_; int sent_ = 0; i64 began_ = 0;
};
}
