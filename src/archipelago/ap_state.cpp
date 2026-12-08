// The Archipelago side of the game (ap_state.h).

#include "archipelago/ap_state.h"

#include <fstream>
#include <mutex>
#include <sstream>
#include <unordered_map>
#include <unordered_set>

#include <rex/cvar.h>
#include <rex/logging.h>

REXCVAR_DEFINE_BOOL(archipelago, false, "Archipelago",
                    "Play for an Archipelago multiworld (skylanders-giants-ap): the game's pickups and "
                    "finished levels become checks, kept in the user data folder (Archipelago\\checks.txt) until a "
                    "client sends them");

namespace giantsrecomp::ap {
namespace {

std::mutex g_mutex;
std::filesystem::path g_file;
std::vector<int64_t> g_checked;
std::unordered_set<int64_t> g_checked_set;
std::unordered_map<std::string, std::string> g_pickups;  // "level<TAB>id" -> location

std::string PickupKey(std::string_view level, int32_t id) { return std::string(level) + '\t' + std::to_string(id); }

void LoadPickups() {
  g_pickups.clear();
  std::ifstream in(g_file.parent_path() / "pickups.txt", std::ios::binary);
  std::string line;
  while (std::getline(in, line)) {
    if (!line.empty() && line.back() == '\r') line.pop_back();
    const size_t a = line.find('\t'), b = a == std::string::npos ? a : line.find('\t', a + 1);
    if (b == std::string::npos) continue;
    g_pickups[line.substr(0, b)] = line.substr(b + 1);
  }
}

const std::unordered_map<std::string_view, int64_t>& LocationTable() {
  static const auto* table = [] {
    auto* t = new std::unordered_map<std::string_view, int64_t>();
    for (const NamedId& l : kLocations) t->emplace(l.name, l.id);
    return t;
  }();
  return *table;
}

void Load() {
  std::ifstream in(g_file, std::ios::binary);
  std::string line;
  while (std::getline(in, line)) {
    std::istringstream fields(line);
    int64_t id = 0;
    if (fields >> id && id > 0 && g_checked_set.insert(id).second) g_checked.push_back(id);
  }
}

// Appends one line; the file only grows, so a crash can lose at most the line being written.
void Append(int64_t id, std::string_view name) {
  if (g_file.empty()) return;
  std::error_code ec;
  std::filesystem::create_directories(g_file.parent_path(), ec);
  std::ofstream out(g_file, std::ios::binary | std::ios::app);
  out << id << '\t' << name << '\n';
  if (!out) REXLOG_WARN("Archipelago: could not write {}", g_file.string());
}

}  // namespace

void Install(const std::filesystem::path& user_data_root) {
  std::lock_guard lock(g_mutex);
  g_file = user_data_root / "Archipelago" / "checks.txt";
  Load();
  LoadPickups();
  if (REXCVAR_GET(archipelago)) {
    REXLOG_INFO("Archipelago: on (APWorld {}), {} checks found so far, kept in {}", kWorldVersion, g_checked.size(),
                g_file.string());
  }
}

void UseFolder(const std::filesystem::path& folder) {
  std::lock_guard lock(g_mutex);
  const std::filesystem::path file = folder / "checks.txt";
  if (file == g_file) return;
  g_file = file;
  g_checked.clear();
  g_checked_set.clear();
  Load();
  LoadPickups();
  REXLOG_INFO("Archipelago: slot folder {}, {} checks found so far", folder.string(), g_checked.size());
}

bool Enabled() { return REXCVAR_GET(archipelago); }

const Chapter* ChapterOfLevel(std::string_view level) {
  for (const Chapter& c : kChapters) {
    if (level == c.level) return &c;
  }
  return nullptr;
}

int64_t LocationId(std::string_view name) {
  const auto& table = LocationTable();
  const auto it = table.find(name);
  return it == table.end() ? 0 : it->second;
}

bool Check(std::string_view location) {
  if (!Enabled()) return false;
  const int64_t id = LocationId(location);
  if (id == 0) {
    REXLOG_WARN("Archipelago: \"{}\" is no location of APWorld {}", location, kWorldVersion);
    return false;
  }
  std::lock_guard lock(g_mutex);
  if (!g_checked_set.insert(id).second) return true;
  g_checked.push_back(id);
  Append(id, location);
  REXLOG_INFO("Archipelago: check \"{}\" ({})", location, id);
  return true;
}

void LevelFinished(std::string_view level) {
  if (const Chapter* c = ChapterOfLevel(level)) Check(std::string(c->name) + ": Complete");
}

void SoulGemPickedUp(std::string_view level) {
  const Chapter* c = ChapterOfLevel(level);
  if (c && c->number > 0) Check(std::string(c->name) + ": Soul Gem");  // the packs have no gem
}

bool IsChecked(std::string_view location) {
  const int64_t id = LocationId(location);
  std::lock_guard lock(g_mutex);
  return id && g_checked_set.count(id);
}

void AchievementUnlocked(uint32_t id) {
  for (const Achievement& a : kAchievements) {
    if (a.id == id) {
      Check(std::string("Achievement: ") + a.name);
      return;
    }
  }
}

void RememberPickup(std::string_view level, int32_t id, std::string_view location) {
  std::lock_guard lock(g_mutex);
  const std::string key = PickupKey(level, id);
  if (g_pickups.count(key) || g_file.empty()) return;
  g_pickups[key] = std::string(location);
  std::ofstream out(g_file.parent_path() / "pickups.txt", std::ios::binary | std::ios::app);
  out << key << '\t' << location << '\n';
  REXLOG_INFO("Archipelago: {} id {} is \"{}\"", level, id, location);
}

std::string PickupLocation(std::string_view level, int32_t id) {
  std::lock_guard lock(g_mutex);
  const auto it = g_pickups.find(PickupKey(level, id));
  return it == g_pickups.end() ? std::string() : it->second;
}

std::vector<int64_t> CheckedLocations() {
  std::lock_guard lock(g_mutex);
  return g_checked;
}

}  // namespace giantsrecomp::ap
