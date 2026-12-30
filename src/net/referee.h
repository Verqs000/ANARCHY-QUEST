// The referee's side. The referee's own PC is the server: players log in to it with a join code, and report while they play.
#pragma once
#include "../core/util.h"
#include <atomic>
#include <mutex>
#include <nlohmann/json.hpp>
#include <set>
#include <thread>
namespace anarchy::net {
enum class Grade { Ok, Note, Look, Strong, Proof }; const char* gradeName(Grade g);
struct Item { std::string group, name, verdict, why; Grade grade = Grade::Note; i64 when = 0; bool block = false; std::string package = {}, file = {}; };   // package: may be uninstalled, file: may be deleted
std::string base64(const std::string& s); std::string unbase64(const std::string& s);
Bytes seal(const Bytes& plain); std::optional<Bytes> unseal(const Bytes& b);                 // for this Windows user only (DPAPI)

Bytes sealMessage(const Bytes& key, const Bytes& nonce, const std::string& text); std::optional<std::string> openMessage(const Bytes& key, const Bytes& m);   // AES-128-GCM: nonce, then text and tag
struct JoinCode { int port = 0; Bytes key; std::vector<std::string> hosts; bool ok() const { return port && key.size() == 16 && !hosts.empty(); } };
std::string writeJoinCode(const JoinCode& c); JoinCode readJoinCode(const std::string& t);

/// Who a player is: a key made once on their PC. Nobody can log in as somebody else without that PC, whatever name they type.
struct Identity { Bytes secret, open; std::string id() const; bool ok() const { return !secret.empty(); } }; Identity makeIdentity(); Identity loadIdentity();
Bytes sign(const Identity& i, const std::string& text); bool signedBy(const Bytes& open, const std::string& text, const Bytes& sig);

enum class Entry { Waiting, In, Refused };
struct Row { int state = 0; std::string title, detail; };                                      // a check before the match: 0 fine, 1 look, 2 stops the match
struct Player {
    std::string id, name, app, steam, steamName, version, model, game, hash, status; Bytes key; Entry entry = Entry::Waiting; i64 joined = 0, seen = 0; int n = 0; std::vector<Item> found; std::vector<Row> checks; std::map<std::string, i64> counts; std::string scan, ask;
    std::string code, log, prev; Bytes matchKey; int lines = 0, wifiOff = 0, stalls = 0; bool broken = false, locked = false, ended = false, inGame = false; i64 started = 0, live = 0; int before = 0, beforeStrong = 0; bool strongSaid = false;
    Grade worst() const { Grade g = Grade::Ok; for (auto& i : found) g = std::max(g, i.grade); return g; } int count(Grade g) const { int k = 0; for (auto& i : found) k += i.grade == g; return k; }
};
/// Players this referee has met. Kept in one file on the referee's PC.
struct Known { std::string name; std::set<std::string> names, steam; i64 first = 0, last = 0; int matches = 0, strong = 0; bool let = false, banned = false; std::string note; };
/// Everything the referee knows. Takes and gives plain JSON, so it is tested without a network.
class Table {
public:
    std::string answer(const std::string& json, i64 now); std::vector<Player> players() const; std::map<std::string, Known> known() const;
    void open(const Bytes& roomKey, std::wstring knownFile = {}); void let(const std::string& id, bool in); void ban(const std::string& id, bool on); void ask(const std::string& id, const std::string& what); void remove(const std::string& id); void clear();
    std::atomic<bool> askFirst{ true };                                                             // new players wait until the referee lets them in
    static std::string state(const Player& p, i64 now); static Grade stateGrade(const Player& p, i64 now);
private:
    mutable std::mutex m_; std::map<std::string, Player> p_; std::map<std::string, Known> k_; std::string room_; std::wstring file_;
    void put(Player& p, Item i); void line(Player& p, const std::string& l); void compare(Player& p, i64 now); void save(); std::string login(const nlohmann::json& j, i64 now); std::string report(const nlohmann::json& j, i64 now);
};
class Server {
public:
    explicit Server(Table& t) : table(t) {} ~Server() { stop(); } Table& table; std::string start(int port, const Bytes& key); void stop(); bool running() const { return on_; } std::atomic<int> refused{ 0 };
private: void serve(u64 s); std::atomic<bool> on_{ false }; std::atomic<int> busy_{ 0 }; u64 sock_ = ~0ull; std::thread thread_; Bytes key_; std::mutex m_; std::set<std::string> seen_;
};
/// One question to the referee. "" when nobody answered.
std::string askHost(const JoinCode& c, const std::string& json, int ms = 4000);
std::vector<std::string> ownAddresses(); bool privateAddress(const std::string& ip); void firewall(int port, bool open);
/// Asks the router to let players in. `pub` gets the address on the internet. Returns "" or what is wrong.
struct Router { std::string control, service, local; int port = 0; }; std::string openRouter(int port, Router& r, std::string& pub); void closeRouter(const Router& r);
std::string refereeReport(const Table& t, i64 now);

/// A record line: number|clock|since start-up|awake|kind|level|text|seal. Each seal covers the one before.
std::string recordLine(const Bytes& key, std::string& prev, int n, i64 wall, i64 elapsed, const std::string& kind, int level, const std::string& text);
}
