// The link to the Skylanders Giants Client (ap_bridge.h).

#include "archipelago/ap_bridge.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <fstream>
#include <mutex>
#include <sstream>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include <fmt/format.h>
#include <rex/logging.h>

#include "archipelago/ap_ids.h"
#include "archipelago/ap_state.h"

namespace giantsrecomp::ap {
namespace {

namespace fs = std::filesystem;

// More pop-ups at once than this (the game was closed while they came, or a release): the newest
// few, and one line for the rest (Trim).
constexpr size_t kCatchUpPopups = 5;

struct Stamp {
  fs::file_time_type time{};
  uintmax_t size = UINTMAX_MAX;
  bool operator==(const Stamp&) const = default;
};

Stamp StampOf(const fs::path& path) {
  std::error_code ec;
  Stamp s;
  s.time = fs::last_write_time(path, ec);
  if (ec) return {};
  s.size = fs::file_size(path, ec);
  if (ec) return {};
  return s;
}

std::optional<std::string> ReadAll(const fs::path& path) {
  std::ifstream in(path, std::ios::binary);
  if (!in) return std::nullopt;
  std::ostringstream text;
  text << in.rdbuf();
  return text.str();
}

std::vector<std::string_view> Split(std::string_view text, char separator) {
  std::vector<std::string_view> parts;
  size_t start = 0;
  while (start <= text.size()) {
    const size_t end = text.find(separator, start);
    if (end == std::string_view::npos) {
      parts.push_back(text.substr(start));
      break;
    }
    parts.push_back(text.substr(start, end - start));
    start = end + 1;
  }
  return parts;
}

// Whole lines only: a last line without its line break is left for the next read.
std::vector<std::string_view> Lines(std::string_view text) {
  std::vector<std::string_view> lines;
  size_t start = 0;
  for (size_t end; (end = text.find('\n', start)) != std::string_view::npos; start = end + 1) {
    std::string_view line = text.substr(start, end - start);
    if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
    if (!line.empty()) lines.push_back(line);
  }
  return lines;
}

int64_t ToInt(std::string_view s) {
  int64_t v = 0;
  bool any = false;
  for (char c : s) {
    if (c < '0' || c > '9') break;
    v = v * 10 + (c - '0');
    any = true;
  }
  return any ? v : -1;
}

constexpr int kFlagProgression = 1;

struct State {
  fs::path base;
  std::function<void()> popup_ready;

  std::mutex mutex;  // everything below
  std::unordered_map<std::string, std::string> session;
  fs::path folder;  // the slot's, empty before a client connected one
  bool connected = false;
  std::unordered_map<std::string, int> item_counts;
  std::unordered_set<std::string> pool;  // slot_data.pool_figures
  std::unordered_map<int64_t, Scout> scouts;
  std::deque<Popup> popups;
  // Gold and XP items: how much arrived, and how much the game paid out already (shown.txt), so a
  // restart doesn't pay them again. `rewards_dirty`: shown.txt to be written on the next poll.
  int64_t gold_received = 0, xp_received = 0;
  int64_t gold_given = 0, xp_given = 0;
  bool rewards_dirty = false;

  // The reading thread's own (no lock needed).
  Stamp session_stamp, items_stamp, scouts_stamp;
  size_t shown_items = 0;
  uintmax_t shown_bytes = 0;
  bool shown_known = false;  // shown.txt was there, or this slot's files were looked at once

  std::thread thread;
  std::mutex stop_mutex;
  std::condition_variable stop_cv;
  bool stop = false;
};
State* g = nullptr;
// Whether gold or XP is waiting, for the scripts' hooks (read thousands of times a frame, no lock).
std::atomic<bool> g_rewards_pending{false};

// Gold and XP Boosts received, for the scripts' hooks.
std::atomic<int> g_boosts{0};

// The level cap (0: none), for the scripts' hooks.
std::atomic<int> g_level_cap{0};

// Under g->mutex: slot_data.level_cap on, the cap from 5 up by 2 for each Level Cap Increase, at most 15
// (skylanders-giants-ap items.py LEVEL_CAP_START, LEVEL_CAP_STEP, LEVEL_CAP_MAX).
void UpdateLevelCap() {
  const auto it = g->session.find("slot_data.level_cap");
  const bool on = it != g->session.end() && !it->second.empty() && it->second != "0";
  int cap = 0;
  if (on) {
    const auto count = g->item_counts.find("Level Cap Increase");
    cap = std::min(15, 5 + 2 * (count == g->item_counts.end() ? 0 : count->second));
  }
  if (g_level_cap.exchange(cap) != cap) REXLOG_INFO("Archipelago: level cap {}", cap ? std::to_string(cap) : "off");
}

// Under g->mutex.
void UpdatePending() {
  g_rewards_pending.store(g->gold_received > g->gold_given || g->xp_received > g->xp_given);
}

// The gold or XP a filler item is worth ("Gold (250)" 250 gold, "XP (500)" 500 XP).
int64_t AmountIn(std::string_view name, std::string_view prefix) {
  if (name.size() < prefix.size() + 2 || name.substr(0, prefix.size()) != prefix || name.back() != ')') return 0;
  return std::max<int64_t>(0, ToInt(name.substr(prefix.size(), name.size() - prefix.size() - 1)));
}

void ReadShown() {
  g->shown_items = 0;
  g->shown_bytes = 0;
  g->shown_known = false;
  int64_t gold = 0, xp = 0;
  if (const auto text = ReadAll(g->folder / "shown.txt")) {
    g->shown_known = true;
    for (std::string_view line : Lines(*text)) {
      const auto f = Split(line, '\t');
      if (f.size() < 2) continue;
      if (f[0] == "items") g->shown_items = size_t(std::max<int64_t>(0, ToInt(f[1])));
      if (f[0] == "messages") g->shown_bytes = uintmax_t(std::max<int64_t>(0, ToInt(f[1])));
      if (f[0] == "gold") gold = std::max<int64_t>(0, ToInt(f[1]));
      if (f[0] == "xp") xp = std::max<int64_t>(0, ToInt(f[1]));
    }
  }
  std::lock_guard lock(g->mutex);
  g->gold_given = gold;
  g->xp_given = xp;
  g->rewards_dirty = false;
  UpdatePending();
}

void WriteShown() {
  const fs::path path = g->folder / "shown.txt";
  const fs::path temp = g->folder / "shown.txt.tmp";
  int64_t gold = 0, xp = 0;
  {
    std::lock_guard lock(g->mutex);
    gold = g->gold_given;
    xp = g->xp_given;
    g->rewards_dirty = false;
  }
  {
    std::ofstream out(temp, std::ios::binary | std::ios::trunc);
    out << "items\t" << g->shown_items << "\nmessages\t" << g->shown_bytes << "\ngold\t" << gold << "\nxp\t"
        << xp << "\n";
    if (!out) return;
  }
  std::error_code ec;
  fs::rename(temp, path, ec);
}

// Many at once (the game was closed while they came, or a release): the newest few, and one line for
// the rest.
void Trim(std::vector<Popup>& fresh) {
  if (fresh.size() <= kCatchUpPopups) return;
  const size_t skipped = fresh.size() - (kCatchUpPopups - 1);
  int received = 0, sent = 0;
  for (size_t i = 0; i < skipped; ++i) (fresh[i].kind == Popup::Kind::kSent ? sent : received)++;
  Popup summary;
  summary.kind = received >= sent ? Popup::Kind::kReceived : Popup::Kind::kSent;
  summary.item = fmt::format("{} more items", skipped);
  fresh.erase(fresh.begin(), fresh.begin() + skipped);
  fresh.insert(fresh.begin(), std::move(summary));
}

void Push(std::vector<Popup>& out, Popup popup) {
  REXLOG_INFO("Archipelago: pop-up {} \"{}\" {}", popup.kind == Popup::Kind::kSent    ? "sent"
                                                  : popup.kind == Popup::Kind::kFound ? "found"
                                                                                      : "received",
              popup.item, popup.player);
  out.push_back(std::move(popup));
}

// session.txt: which slot, and its folder.
void PollSession() {
  const fs::path path = g->base / "session.txt";
  const Stamp stamp = StampOf(path);
  if (stamp == g->session_stamp) return;
  const auto text = ReadAll(path);
  if (!text) return;
  g->session_stamp = stamp;
  std::unordered_map<std::string, std::string> session;
  for (std::string_view line : Lines(*text)) {
    const size_t tab = line.find('\t');
    if (tab == std::string_view::npos) continue;
    session.emplace(std::string(line.substr(0, tab)), std::string(line.substr(tab + 1)));
  }
  const std::string folder_name = session.count("folder") ? session["folder"] : std::string();
  const fs::path folder = folder_name.empty() ? fs::path() : g->base / fs::path(std::u8string(folder_name.begin(), folder_name.end()));
  const bool connected = session.count("connected") && session["connected"] == "1";
  std::unordered_set<std::string> pool;
  if (auto it = session.find("slot_data.pool_figures"); it != session.end()) {
    for (std::string_view name : Split(it->second, ';')) {
      if (!name.empty()) pool.emplace(name);
    }
  }
  bool new_folder = false;
  {
    std::lock_guard lock(g->mutex);
    if (connected != g->connected) {
      REXLOG_INFO("Archipelago: the client is {} (slot {} \"{}\")", connected ? "connected" : "not connected",
                  session.count("slot") ? session["slot"] : "?", session.count("player") ? session["player"] : "");
    }
    g->connected = connected;
    g->pool = std::move(pool);
    g->session = std::move(session);
    UpdateLevelCap();
    if (!folder.empty() && folder != g->folder) {
      g->folder = folder;
      g->item_counts.clear();
      g->scouts.clear();
      new_folder = true;
    }
  }
  if (new_folder) {
    std::error_code ec;
    fs::create_directories(folder, ec);
    UseFolder(folder);
    g->items_stamp = {};
    g->scouts_stamp = {};
    ReadShown();
  }
}

void PollItems(std::vector<Popup>& popups) {
  const fs::path path = g->folder / "items.txt";
  const Stamp stamp = StampOf(path);
  if (stamp == g->items_stamp) return;
  const auto text = ReadAll(path);
  if (!text) return;
  g->items_stamp = stamp;
  std::string player;
  {
    std::lock_guard lock(g->mutex);
    if (auto it = g->session.find("player"); it != g->session.end()) player = it->second;
  }
  std::unordered_map<std::string, int> counts;
  std::vector<Popup> fresh;
  size_t total = 0;
  for (std::string_view line : Lines(*text)) {
    const auto f = Split(line, '\t');
    if (f.size() < 6) continue;
    const int64_t index = ToInt(f[0]);
    if (index < 0) continue;
    ++counts[std::string(f[2])];
    total = std::max(total, size_t(index) + 1);
    if (size_t(index) < g->shown_items) continue;
    // The starting figures come "from Archipelago" with no location: no pop-up for them.
    if (f[3] == "Archipelago" && f[4].empty()) continue;
    Popup p;
    p.item = std::string(f[2]);
    p.player = std::string(f[3]);
    p.kind = p.player == player ? Popup::Kind::kFound : Popup::Kind::kReceived;
    if (p.kind == Popup::Kind::kFound) p.player.clear();
    p.progression = (ToInt(f[5]) & kFlagProgression) != 0;
    fresh.push_back(std::move(p));
  }
  for (Popup& p : fresh) Push(popups, std::move(p));
  int64_t gold = 0, xp = 0;
  for (const auto& [name, count] : counts) {
    gold += AmountIn(name, "Gold (") * count;
    xp += AmountIn(name, "XP (") * count;
  }
  {
    std::lock_guard lock(g->mutex);
    g->item_counts = std::move(counts);
    g->gold_received = gold;
    g->xp_received = xp;
    UpdatePending();
    UpdateLevelCap();
    const auto boosts = g->item_counts.find("Gold and XP Boost");
    g_boosts.store(boosts == g->item_counts.end() ? 0 : boosts->second);
  }
  if (total > g->shown_items || !g->shown_known) {
    g->shown_items = std::max(total, g->shown_items);
    g->shown_known = true;
    WriteShown();
  }
}

void PollMessages(std::vector<Popup>& popups) {
  const fs::path path = g->folder / "messages.txt";
  std::error_code ec;
  const uintmax_t size = fs::file_size(path, ec);
  if (ec || size == g->shown_bytes) return;
  if (size < g->shown_bytes) g->shown_bytes = 0;  // a new file
  std::ifstream in(path, std::ios::binary);
  if (!in) return;
  in.seekg(std::streamoff(g->shown_bytes));
  std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
  const size_t last_break = text.rfind('\n');
  if (last_break == std::string::npos) return;
  text.resize(last_break + 1);
  std::vector<Popup> fresh;
  for (std::string_view line : Lines(text)) {
    const auto f = Split(line, '\t');
    if (f.size() < 3 || f[0] != "sent") continue;
    Popup p;
    p.kind = Popup::Kind::kSent;
    p.item = std::string(f[1]);
    p.player = std::string(f[2]);
    p.progression = f.size() > 3 && (ToInt(f[3]) & kFlagProgression) != 0;
    fresh.push_back(std::move(p));
  }
  for (Popup& p : fresh) Push(popups, std::move(p));
  g->shown_bytes += last_break + 1;
  WriteShown();
}

void PollScouts() {
  const fs::path path = g->folder / "scouts.txt";
  const Stamp stamp = StampOf(path);
  if (stamp == g->scouts_stamp) return;
  const auto text = ReadAll(path);
  if (!text) return;
  g->scouts_stamp = stamp;
  std::string player;
  std::unordered_map<int64_t, Scout> scouts;
  {
    std::lock_guard lock(g->mutex);
    if (auto it = g->session.find("player"); it != g->session.end()) player = it->second;
  }
  for (std::string_view line : Lines(*text)) {
    const auto f = Split(line, '\t');
    if (f.size() < 3) continue;
    const int64_t location = ToInt(f[0]);
    if (location <= 0) continue;
    scouts[location] = Scout{std::string(f[1]), std::string(f[2]), f[2] == player};
  }
  std::lock_guard lock(g->mutex);
  g->scouts = std::move(scouts);
}

// game.txt beside session.txt: the game's heartbeat for the client ("running" 1 and the time in
// Unix milliseconds, once a second; "running" 0 when the game closes), so the client can say whether
// the game is there.
void WriteHeartbeat(bool running) {
  const auto now_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                          std::chrono::system_clock::now().time_since_epoch()).count();
  std::string folder;
  {
    std::lock_guard lock(g->mutex);
    folder = g->folder.empty() ? std::string() : g->folder.filename().string();
  }
  std::error_code ec;
  fs::create_directories(g->base, ec);
  const fs::path temp = g->base / "game.txt.tmp";
  {
    std::ofstream out(temp, std::ios::binary | std::ios::trunc);
    out << "running\t" << (running ? 1 : 0) << "\nheartbeat\t" << now_ms << "\nfolder\t" << folder << "\n";
    if (!out) return;
  }
  fs::rename(temp, g->base / "game.txt", ec);
}

void Run() {
  auto last_beat = std::chrono::steady_clock::time_point{};
  while (true) {
    {
      std::unique_lock lock(g->stop_mutex);
      if (g->stop_cv.wait_for(lock, std::chrono::milliseconds(500), [] { return g->stop; })) {
        WriteHeartbeat(false);
        return;
      }
    }
    PollSession();
    if (std::chrono::steady_clock::now() - last_beat >= std::chrono::seconds(1)) {
      last_beat = std::chrono::steady_clock::now();
      WriteHeartbeat(true);
    }
    if (g->folder.empty()) continue;  // only this thread changes it
    std::vector<Popup> popups;
    PollItems(popups);
    PollMessages(popups);
    PollScouts();
    bool dirty = false;
    {
      std::lock_guard lock(g->mutex);
      dirty = g->rewards_dirty;
    }
    if (dirty) WriteShown();
    if (popups.empty()) continue;
    Trim(popups);
    {
      std::lock_guard lock(g->mutex);
      for (Popup& p : popups) g->popups.push_back(std::move(p));
    }
    if (g->popup_ready) g->popup_ready();
  }
}

// The figures the APWorld lists, by toy and variant, and each toy's plain release.
struct FigureTable {
  std::unordered_map<uint32_t, const Figure*> exact;
  std::unordered_map<uint16_t, const Figure*> base;
};
const FigureTable& Figures() {
  static const FigureTable table = [] {
    FigureTable t;
    for (const Figure& f : kFigures) {
      t.exact.emplace(uint32_t(f.toy) << 16 | f.variant, &f);
      if (f.base) t.base.emplace(f.toy, &f);
    }
    return t;
  }();
  return table;
}

}  // namespace

void InstallBridge(const fs::path& user_data_root, std::function<void()> popup_ready) {
  if (!Enabled() || g) return;
  g = new State();
  g->base = user_data_root / "Archipelago";
  g->popup_ready = std::move(popup_ready);
  PollSession();  // the slot's checks file before the game's first check
  g->thread = std::thread(Run);
}

void StopBridge() {
  if (!g) return;
  {
    std::lock_guard lock(g->stop_mutex);
    g->stop = true;
  }
  g->stop_cv.notify_all();
  if (g->thread.joinable()) g->thread.join();
}

bool ClientConnected() {
  if (!g) return false;
  std::lock_guard lock(g->mutex);
  return g->connected;
}

bool HasItem(std::string_view name) { return ItemCount(name) > 0; }

int Boosts() { return g ? g_boosts.load(std::memory_order_relaxed) : 0; }

int LevelCap() { return g ? g_level_cap.load(std::memory_order_relaxed) : 0; }

bool RewardsPending() { return g && g_rewards_pending.load(std::memory_order_relaxed); }

int64_t TakeGold() {
  if (!RewardsPending()) return 0;
  std::lock_guard lock(g->mutex);
  const int64_t amount = std::max<int64_t>(0, g->gold_received - g->gold_given);
  if (!amount) return 0;
  g->gold_given = g->gold_received;
  g->rewards_dirty = true;
  UpdatePending();
  REXLOG_INFO("Archipelago: {} gold from received items added to a gold pickup", amount);
  return amount;
}

int64_t TakeXp() {
  if (!RewardsPending()) return 0;
  std::lock_guard lock(g->mutex);
  const int64_t amount = std::max<int64_t>(0, g->xp_received - g->xp_given);
  if (!amount) return 0;
  g->xp_given = g->xp_received;
  g->rewards_dirty = true;
  UpdatePending();
  REXLOG_INFO("Archipelago: {} XP from received items added to an XP award", amount);
  return amount;
}

int ItemCount(std::string_view name) {
  if (!g) return 0;
  std::lock_guard lock(g->mutex);
  const auto it = g->item_counts.find(std::string(name));
  return it == g->item_counts.end() ? 0 : it->second;
}

std::string SlotData(std::string_view key) {
  if (!g) return {};
  std::lock_guard lock(g->mutex);
  const auto it = g->session.find("slot_data." + std::string(key));
  return it == g->session.end() ? std::string() : it->second;
}

std::optional<Popup> NextPopup() {
  if (!g) return std::nullopt;
  std::lock_guard lock(g->mutex);
  if (g->popups.empty()) return std::nullopt;
  Popup p = std::move(g->popups.front());
  g->popups.pop_front();
  return p;
}

std::optional<Scout> Scouted(int64_t location) {
  if (!g) return std::nullopt;
  std::lock_guard lock(g->mutex);
  const auto it = g->scouts.find(location);
  if (it == g->scouts.end()) return std::nullopt;
  return it->second;
}

bool FigureLocked(uint16_t toy, uint16_t variant, bool german, std::string* why) {
  if (!g) return false;
  const FigureTable& table = Figures();
  const Figure* figure = nullptr;
  if (auto it = table.exact.find(uint32_t(toy) << 16 | variant); it != table.exact.end()) {
    figure = it->second;
  } else if (auto base = table.base.find(toy); base != table.base.end()) {
    figure = base->second;  // a variant the APWorld doesn't list counts as its plain release
  }
  bool in_pool = true;
  {
    std::lock_guard lock(g->mutex);
    if (g->folder.empty()) return false;
    // A figure the APWorld doesn't list at all (another version of a sidekick, a later game's toy):
    // no item frees it, so it stays locked (playtest 2026-12-08: Mini Jini's second version was free).
    if (figure && g->item_counts.count(figure->item)) return false;
    in_pool = figure && (g->pool.empty() || g->pool.count(figure->item));
  }
  if (!figure) {
    if (why) {
      *why = german ? std::string("Diese Figur ist in Archipelago nicht dabei.")
                    : std::string("This figure isn't part of Archipelago.");
    }
    return true;
  }
  if (why) {
    if (!in_pool) {
      *why = german ? fmt::format("{} ist in dieser Multiwelt nicht dabei.", figure->item)
                    : fmt::format("{} isn't part of this multiworld.", figure->item);
    } else {
      *why = german ? fmt::format("{} ist gesperrt, bis es in der Multiwelt gefunden wird.", figure->item)
                    : fmt::format("{} is locked until it's found in the multiworld.", figure->item);
    }
  }
  return true;
}

}  // namespace giantsrecomp::ap
