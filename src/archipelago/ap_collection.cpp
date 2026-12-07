// Collectibles picked up, from the game's own scripts, as Archipelago checks.
//
// The global scripts keep every collectible through "Save - Collection Get/Set - <kind>", whose
// parameter "collected" is the literal -1 to read and 1 to set (play test 2026-12-07 with
// archipelago_script_trace: a hat box sets "Hat Collectable" with collected = 1 once, at 15:07:23.524,
// then the hat popup opens; every read in menus, portal swaps and the charm polling every 4 s binds -1).
// So the binding of "collected" to a literal of 1 or more is the pickup. Which hat it was isn't read
// yet (its id is a variable): a chapter's pickups of one kind fill its locations in order (Hat 1, 2, ...),
// the next one not yet checked.
//
// Reads only. The parameter's name pointer is read directly (the game binds that parameter now); the
// macro's name is compared once per definition and the answer kept.

#include "archipelago/ap_collection.h"

#include <array>
#include <atomic>
#include <chrono>
#include <cstring>
#include <mutex>
#include <unordered_set>
#include <string>
#include <string_view>

#include <rex/memory/utils.h>

#include "archipelago/guest_read.h"

#include "archipelago/ap_state.h"
#include "dev/where.h"

namespace giantsrecomp::ap {
namespace {

enum Kind : uint8_t { kUnknown = 0, kNone, kHat, kStoryScroll, kWingedSapphire, kLegendaryTreasure };

bool GuestHeap(uint32_t a) { return a >= 0x40000000u && a <= 0xBFFFFF00u; }

std::string_view NameAt(const uint8_t* base, uint32_t name) {
  name &= ~1u;
  if (!GuestHeap(name)) return {};
  // Asked of the guest's page table first (committed, readable): a pointer field of an object that isn't what it seems (an
  // assignment's target without a name) can hold any value in range, and reading an unmapped page
  // crashed the game at its title (2026-12-07, a guest read of 0x480003BE in strnlen).
  if (!GuestReadable(name, 1)) return {};
  // Up to the end of the committed region at most (a short name may end just before it).
  rex::memory::HeapAllocationInfo info{};
  auto* heap = rex::system::kernel_memory()->LookupHeap(name);
  if (!heap || !heap->QueryRegionInfo(name, &info)) return {};
  const uint64_t room = uint64_t(info.base_address) + info.region_size - name;
  const auto* text = reinterpret_cast<const char*>(base + name);
  return std::string_view(text, strnlen(text, size_t(room < 120 ? room : 120)));
}

Kind KindOfMacro(std::string_view name) {
  constexpr std::string_view kPrefix = "Save - Collection Get/Set - ";
  if (name.substr(0, kPrefix.size()) != kPrefix) return kNone;
  const std::string_view kind = name.substr(kPrefix.size());
  if (kind.starts_with("Hat Collectable")) return kHat;
  if (kind.starts_with("Story Tablet")) return kStoryScroll;
  if (kind.starts_with("Fairy Token")) return kWingedSapphire;
  if (kind.starts_with("Legendary Treasure")) return kLegendaryTreasure;  // its name ends in a space
  return kNone;
}

std::array<std::atomic<uint64_t>, 4096> g_keys{};
std::array<std::atomic<uint8_t>, 4096> g_kinds{};

Kind KindOfDefinition(const uint8_t* base, uint32_t def) {
  const uint32_t name = rex::memory::load_and_swap<uint32_t>(base + def + 8);
  const uint64_t key = (uint64_t(def) << 32) | name;
  const size_t slot = (def >> 2) % g_keys.size();
  if (g_keys[slot].load(std::memory_order_relaxed) == key) return Kind(g_kinds[slot].load(std::memory_order_relaxed));
  const Kind kind = KindOfMacro(NameAt(base, name));
  g_kinds[slot].store(kind, std::memory_order_relaxed);
  g_keys[slot].store(key, std::memory_order_relaxed);
  return kind;
}

void NextOf(const std::string& chapter, const char* label, int most) {
  for (int k = 1; k <= most; ++k) {
    const std::string name = chapter + ": " + label + " " + std::to_string(k);
    if (!LocationId(name)) return;
    if (!IsChecked(name)) {
      Check(name);
      return;
    }
  }
}

void PickedUp(Kind kind) {
  const std::string level = skylanders::dev::CurrentLevel();
  const Chapter* c = ChapterOfLevel(level);
  if (!c) return;  // the hub or a challenge: no location of this kind there
  const std::string chapter = c->name;
  switch (kind) {
    case kHat: NextOf(chapter, "Hat", 8); return;
    case kStoryScroll: Check(chapter + ": Story Scroll"); return;
    case kWingedSapphire: Check(chapter + ": Winged Sapphire"); return;
    case kLegendaryTreasure: Check(chapter + ": Legendary Treasure"); return;
    default: return;
  }
}

// Chests (play test 2026-12-07 15:47, Level_214): opening one sets, in its own script, "Chest Spin
// Amount", then "Treasure Sequence State" (with a level objective check right before), "Treasure
// Pitch" and "Treasure Spread"; no collection macro runs. Each chest is an object of its own, so its
// state variable is too: the first set of one chest's "Treasure Sequence State" after the level has
// run for 15 s (a level's start may set every chest's state) is that chest opened. The chapter's
// chests fill Chest 1, 2, ... in the order opened. Not yet confirmed with a second chest.
std::mutex g_chest_mutex;
std::string g_chest_level;
std::chrono::steady_clock::time_point g_chest_level_at;
std::unordered_set<uint32_t> g_chests_seen;

std::array<std::atomic<uint64_t>, 4096> g_var_keys{};
std::array<std::atomic<uint8_t>, 4096> g_var_yes{};

bool IsChestState(const uint8_t* base, uint32_t target) {
  const uint32_t name = rex::memory::load_and_swap<uint32_t>(base + target + 0x1C);
  const uint64_t key = (uint64_t(target) << 32) | name;
  const size_t slot = (target >> 2) % g_var_keys.size();
  if (g_var_keys[slot].load(std::memory_order_relaxed) == key) return g_var_yes[slot].load(std::memory_order_relaxed) == 1;
  const bool yes = NameAt(base, name) == "Treasure Sequence State";
  g_var_yes[slot].store(yes ? 1 : 2, std::memory_order_relaxed);
  g_var_keys[slot].store(key, std::memory_order_relaxed);
  return yes;
}

}  // namespace

void CollectionAssignment(uint8_t* base, uint32_t target) {
  if (!Enabled() || !GuestHeap(target) || !IsChestState(base, target)) return;
  const std::string level = skylanders::dev::CurrentLevel();
  const auto now = std::chrono::steady_clock::now();
  {
    std::lock_guard lock(g_chest_mutex);
    if (level != g_chest_level) {
      g_chest_level = level;
      g_chest_level_at = now;
      g_chests_seen.clear();
    }
    const bool fresh = g_chests_seen.insert(target).second;
    if (!fresh || now - g_chest_level_at < std::chrono::seconds(15)) return;
  }
  const Chapter* c = ChapterOfLevel(level);
  if (c) NextOf(c->name, "Chest", 8);
}

void CollectionParameterValue(uint8_t* base, uint32_t param, uint32_t value) {
  if (!Enabled() || !GuestHeap(param) || !GuestHeap(value)) return;
  static constexpr char kCollected[] = "collected";
  const uint32_t name = rex::memory::load_and_swap<uint32_t>(base + param + 0x1C) & ~1u;
  if (!GuestHeap(name) || base[name] != 'c' ||
      std::memcmp(base + name, kCollected, sizeof(kCollected)) != 0) {
    return;
  }
  const uint32_t macro = rex::memory::load_and_swap<uint32_t>(base + param + 0x38);
  if (!GuestHeap(macro)) return;
  const Kind kind = KindOfDefinition(base, macro);
  if (kind == kNone || kind == kUnknown) return;
  // The value: a literal (a ValueRHSVariant's stack with no items, its literal at +0x20).
  const uint32_t stack = rex::memory::load_and_swap<uint32_t>(base + value + 8);
  if (!GuestHeap(stack) || rex::memory::load_and_swap<uint32_t>(base + stack + 8) != 0) return;
  const int32_t literal = int32_t(rex::memory::load_and_swap<uint32_t>(base + stack + 0x20));
  if (literal >= 1) PickedUp(kind);
}

}  // namespace giantsrecomp::ap
