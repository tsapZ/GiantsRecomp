// Where the player is, for problem reports (skylanders-portal dev/where.h).
//
// The level: the level file the game opened last (rom\level: Level_*, Challenge_Level_*,
// Arena_Challenge_*, PvP_Level_*, Title; not the ship's parts, the challenge and arena meshes,
// which load beside a level). The game asks for them in lower case; the names are spelled as on the
// disc.
//
// The player: the static word 0x826710BC holds an object whose +0x50 points at the one with the
// player's position at +0x3C (Trap Team's chain has the same shape). Found 2026-10-29 from memory
// snapshots on the ship of the owner's save (Level_214) while walking; the same in a fresh run and
// in the hub's first stage. That object stays over a level change, with the old level's place while
// the new one loads, so a new level's place counts once the player was put at the level's start (a
// jump of more than 20 in one frame; walking is about 0.13) and has been there for 2 s, or after 30
// s in the level without one (put somewhere else later, a scene's end or a respawn, it gets one
// more line once it has stayed put for 10 s; the chain follows the camera's cuts in a scene), and
// only while the level loader is idle (no script's archive request waiting at 0x826721DC, the
// request holder kept at 0x826F425C with no name at its +8, as the developer kit's level_loaded).
// The title has no player. Read at the start of sub_821E93F8, the script system's update, once a
// frame.

#include "hooks/where_hook.h"

#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <mutex>
#include <regex>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include <rex/hook.h>
#include <rex/logging.h>
#include <rex/memory/utils.h>
#include <rex/ppc/context.h>
#include <rex/system/kernel_state.h>
#include <rex/system/xmemory.h>

#include "dev/where.h"
#include "hooks/save_now_hook.h"
#include "hooks/seller_hook.h"
#include "hooks/gem_mark_hook.h"
#include "portal/save_stars.h"
#include "portal_rex/soul_gems.h"

namespace {

constexpr uint32_t kPlayerGlobal = 0x826710BC;
constexpr uint32_t kPlayerLink = 0x50;
constexpr uint32_t kPlayerPosition = 0x3C;
constexpr uint32_t kPendingArchive = 0x826721DC;
constexpr uint32_t kHolderPointer = 0x826F425C;

std::unordered_map<std::string, std::string> g_spelling;  // lower case -> as on the disc; set before the game runs

uint32_t Load32(uint8_t* base, uint32_t address) { return rex::memory::load_and_swap<uint32_t>(base + address); }
float LoadFloat(uint8_t* base, uint32_t address) { return rex::memory::load_and_swap<float>(base + address); }
bool GuestPointer(uint32_t v) { return v >= 0x40000000 && v < 0xC0000000; }

// Committed, readable guest memory: the chain is read beside the game's own code, so a word in it
// may point at a page nobody allocated (an object freed while a level changes), and reading that
// would take the game down.
bool Committed(uint32_t address, uint32_t length) {
  auto* memory = rex::system::kernel_state() ? rex::system::kernel_memory() : nullptr;
  auto* heap = memory ? memory->LookupHeap(address) : nullptr;
  rex::memory::HeapAllocationInfo info{};
  if (!heap || !heap->QueryRegionInfo(address, &info)) return false;
  return (info.state & rex::memory::kMemoryAllocationCommit) && (info.protect & rex::memory::kMemoryProtectRead) &&
         uint64_t(address) + length <= uint64_t(info.base_address) + info.region_size;
}
bool Readable(uint32_t address, uint32_t length) { return GuestPointer(address) && Committed(address, length); }

std::string Lower(std::string s) {
  for (char& c : s) c = char(std::tolower(static_cast<unsigned char>(c)));
  return s;
}

// "D:\level\level_214_tutotial_2.bld" -> "Level_214_Tutotial_2"; "" for any other file.
std::string LevelOfArchive(std::string_view path) {
  static const std::regex level(
      R"([\\/]level[\\/]((?:level|arena_challenge|challenge_level|pvp_level)_[^\\/.]+|title)\.(?:bld|arc)$)",
      std::regex::icase);
  std::cmatch m;
  if (!std::regex_search(path.data(), path.data() + path.size(), m, level)) return {};
  const std::string name = m[1].str();
  const auto it = g_spelling.find(Lower(name));
  return it != g_spelling.end() ? it->second : name;
}

// The Soul Gem movies (skylanders-portal soul_gems.h): movies\<Name>.mov, one per Skylander
// (Bash.mov, TreeRex.mov); only the catalog's names count (not ATVInewlogo_640, FMV01).
std::string SoulGemOf(std::string_view path) {
  if (!skylanders::InFolder(path, "movies")) return {};
  const std::string_view stem = skylanders::FileStem(path, ".mov");
  return stem.empty() ? std::string() : skylanders::SkylanderNamed(stem);
}

// The profiles' slot saves (Save_Slot_1 to 4), for the stars of the levels (portal/save_stars.h). Runs on the library's watcher thread:
// nothing here may throw, so increment(ec).
std::filesystem::path g_user_data;  // set before the game runs

std::vector<std::filesystem::path> SlotFiles() {
  std::vector<std::filesystem::path> out;
  std::error_code ec;
  for (std::filesystem::directory_iterator it(g_user_data, ec), end; !ec && it != end; it.increment(ec)) {
    const auto slots = it->path() / "415608DA" / "00000001";
    std::error_code ec2;
    for (int n = 1; n <= 4; ++n) {
      const std::string name = "Save_Slot_" + std::to_string(n);
      const auto file = slots / name / (name + ".xsg");
      if (std::filesystem::is_regular_file(file, ec2)) out.push_back(file);
    }
  }
  return out;
}

// The size of every slot file; one still being written is read again.
bool WholeSlot(std::span<const uint8_t> slot) { return slot.size() == 716; }

// The level a request for an archive names (UTF-16; "Level_214_Tutotial_2", or with a folder before it), "" for any other
// archive: the figures' and the scenes' go through the same request.
std::string LevelAsked(uint8_t* base, uint32_t name) {
  constexpr size_t kLongest = 128;
  std::string text;
  // Not only where the game's own objects lie: a name in the SDK's system heap is below 0x40000000.
  if (!Committed(name, 2)) return text;
  for (uint32_t at = name; text.size() < kLongest; at += 2) {
    if (!(at & 0xFFF) && !Committed(at, 2)) return {};
    const uint16_t c = rex::memory::load_and_swap<uint16_t>(base + at);
    if (!c) break;
    if (c > ' ' || !text.empty()) text += c < 128 ? char(c) : '?';
  }
  if (text.find('/') == std::string::npos) text = "level/" + text;  // as the game does
  return LevelOfArchive("/" + text + ".bld");
}

// A level is asked for: true when it is the one the player is in.
bool SameLevelAsked(const std::string& level) {
  const std::string now = skylanders::dev::CurrentLevel();
  REXLOG_INFO("Level start: {} asked for, the level is {}", level, now.empty() ? "none" : now);
  return level == now;
}

// The same level once more, for what a run counts per level.
//
// Every level comes by a request: a script puts one at 0x826721DC, sub_821E93F8 moves its name to the request holder's +8 once
// that is free, the main loop opens the archive, and the word is -1, then 0 again when that is done. The scripts' "Portal -
// Restart Chapter Confirm" and "Menu - Restart Challenge Level" put a level there without a level's end. So a request for the
// level the player is in is a new start. A respawn at a checkpoint and a fall ask for nothing, a swap and a join for a figure's
// archive, not a level's. Read from the scripts and the code 2026-12-26. "Portal - Clean Up on Level Transition" would not do:
// it runs several times for one level and says nothing about which. Only looks; it counts once the load is done, so a fall of
// the old level's last moment stays in it. This is the name being loaded, 0 for none.
uint32_t ArchiveAsked(uint8_t* base) {
  const uint32_t holder = Load32(base, kHolderPointer);
  const uint32_t name = Readable(holder + 8, 4) ? Load32(base, holder + 8) : 0;
  return name != ~0u ? name : 0;
}

// The last adventure level seen (LastAdventureLevel), written by the frame hook on a level change.
std::mutex g_adventure_mutex;
std::string g_adventure_level;

}  // namespace

namespace giantsrecomp {

std::string LastAdventureLevel() {
  std::lock_guard lock(g_adventure_mutex);
  return g_adventure_level;
}

void InstallWhere(const std::filesystem::path& game_data_root, const std::filesystem::path& user_data_root) {
  std::error_code ec;
  for (const auto& e : std::filesystem::directory_iterator(game_data_root / "level", ec)) {
    if (e.path().extension() == ".bld") {
      const std::string stem = e.path().stem().string();
      g_spelling[Lower(stem)] = stem;
    }
  }
  skylanders::dev::WatchLevelArchives(&LevelOfArchive);
  skylanders::WatchSoulGems(&SoulGemOf);
  g_user_data = user_data_root;
  skylanders::WatchStarSaves(&skylanders::portal::GiantsStars);
  // Only for the stars: a Soul Gem tells itself by the pickup script (soul_gem_hook.cpp).
  skylanders::WatchSoulGemSaves(&SlotFiles, nullptr, &WholeSlot);
}

}  // namespace giantsrecomp

extern "C" void __imp__sub_821E93F8(PPCContext& __restrict ctx, uint8_t* base);

REX_HOOK_RAW(sub_821E93F8) {
  using Clock = std::chrono::steady_clock;
  // The game's thread only: since when the loader is idle, the level and the place last seen,
  // when it came, whether and when the player was put somewhere since.
  static Clock::time_point idle_since, level_since, jumped_at, moved_logged;
  static bool was_idle = false, jumped = false, have_last = false, moved = false, reported = false;
  static std::string seen_level;
  static float last[3] = {}, told[3] = {};  // the place last seen, the place last told
  const auto now = Clock::now();
  const uint32_t request_holder = Load32(base, kHolderPointer);
  const bool idle = !Load32(base, kPendingArchive) && Readable(request_holder + 8, 4) && !Load32(base, request_holder + 8);
  if (idle && !was_idle) idle_since = now;
  was_idle = idle;
  const std::string level = skylanders::dev::ArchiveLevel();
  if (!level.empty()) {
    if (level != seen_level) {
      seen_level = level;
      if (level.rfind("Level_", 0) == 0 && level.find("_Hub_") == std::string::npos) {
        std::lock_guard lock(g_adventure_mutex);
        g_adventure_level = level;
      }
      level_since = now;
      jumped = false;
      reported = false;
    }
    const uint32_t holder = Load32(base, kPlayerGlobal);
    const uint32_t object = Readable(holder + kPlayerLink, 4) ? Load32(base, holder + kPlayerLink) : 0;
    bool player = false;
    float place[3] = {};
    if (Readable(object + kPlayerPosition, 12)) {
      for (int i = 0; i < 3; ++i) place[i] = LoadFloat(base, object + kPlayerPosition + 4 * i);
      if (have_last && std::fabs(place[0] - last[0]) + std::fabs(place[1] - last[1]) + std::fabs(place[2] - last[2]) > 20) {
        jumped = true;
        jumped_at = now;
        // Put somewhere else after the level's place was told (a respawn, a scene's end; a scene's
        // cuts move it every few seconds): one more line once it stays put for 10 s.
        if (reported) moved = true;
      }
      std::memcpy(last, place, sizeof(last));
      have_last = true;
      const bool settled = (jumped && now - jumped_at >= std::chrono::seconds(2)) ||
                           now - level_since >= std::chrono::seconds(30);
      player = settled && idle && now - idle_since >= std::chrono::seconds(2) && level != "Title";
    }
    skylanders::dev::ReportPlace(level, player, place[0], place[1], place[2]);
    if (moved && player && now - jumped_at >= std::chrono::seconds(10) &&
        now - moved_logged >= std::chrono::seconds(10)) {
      moved = false;
      // Back where it was told (a camera's cut and back): nothing new.
      if (std::fabs(place[0] - told[0]) + std::fabs(place[1] - told[1]) + std::fabs(place[2] - told[2]) > 5) {
        moved_logged = now;
        std::memcpy(told, place, sizeof(told));
        skylanders::dev::LogPlace("moved");
      }
    }
    if (player && !reported) {
      reported = true;
      std::memcpy(told, place, sizeof(told));
    }
  }
  // The shop character in the hub (seller_hook.cpp).
  giantsrecomp::SellerFrame(ctx, base, level, idle);
  // Random Soul Gems (run_gem_random): the question mark in the gems and the pickup's message (gem_mark_hook.cpp).
  giantsrecomp::GemMarkFrame(base);
  // The same level once more (ArchiveAsked).
  static bool again = false;
  const bool asked = ArchiveAsked(base) != 0;
  if (again && !asked) {
    again = false;
    skylanders::dev::LevelStartedAgain("asked for once more");
  }
  // What the figures still have to save (save_now_hook.cpp).
  giantsrecomp::SaveNowFrame(base, idle);
  __imp__sub_821E93F8(ctx, base);
  if (!asked) {
    const std::string next = LevelAsked(base, ArchiveAsked(base));
    if (!next.empty()) again = SameLevelAsked(next);
  }
}
