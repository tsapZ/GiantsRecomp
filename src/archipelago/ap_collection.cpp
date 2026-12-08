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
#include <string>
#include <string_view>
#include <unordered_set>

#include <rex/cvar.h>
#include <rex/logging.h>
#include <rex/memory/utils.h>

#include "archipelago/guest_read.h"

#include "archipelago/ap_state.h"
#include "dev/where.h"

REXCVAR_DEFINE_BOOL(archipelago_keep_local_rewards, false, "Archipelago",
                    "Testing: hats and Soul Gems picked up are also granted by the game itself, with its own pop-ups "
                    "(off: they are only checks, and the multiworld gives the items)");

namespace giantsrecomp::ap {
namespace {

enum Kind : uint8_t { kUnknown = 0, kNone, kHat, kStoryScroll, kWingedSapphire, kLegendaryTreasure, kLuckOTron, kSoulGem };

bool GuestHeap(uint32_t a) { return a >= 0x40000000u && a <= 0xBFFFFF00u; }

std::string_view NameAt(const uint8_t* base, uint32_t name) {
  name &= ~1u;
  if (!GuestHeap(name)) return {};
  return GuestText(base, name);  // guest_read.h: page by page, from readable pages only
}

Kind KindOfMacro(std::string_view name) {
  constexpr std::string_view kPrefix = "Save - Collection Get/Set - ";
  if (name.substr(0, kPrefix.size()) != kPrefix) return kNone;
  const std::string_view kind = name.substr(kPrefix.size());
  if (kind.starts_with("Hat Collectable")) return kHat;
  if (kind.starts_with("Story Tablet")) return kStoryScroll;
  if (kind.starts_with("Fairy Token")) return kWingedSapphire;
  if (kind.starts_with("Legendary Treasure")) return kLegendaryTreasure;  // its name ends in a space
  // The Luck-O-Tron wheel (play test 2026-12-07 17:42, Level_213): "collected" 1 when picked up.
  if (kind.starts_with("UpgradeOTron Widget")) return kLuckOTron;
  // The Soul Gem's own set (its check comes from soul_gem_hook.cpp); here only to keep it unsaved.
  if (kind.starts_with("Champion Token")) return kSoulGem;
  return kNone;
}

// SkipMacro: a hat's or Soul Gem's save, armed by its "collected" 1, for the next 50 ms of this thread.
thread_local std::chrono::steady_clock::time_point g_hold_save_until{};
enum Skip : uint8_t { kSkipUnknown = 0, kSkipNever, kSkipSave, kSkipAlways };
std::array<std::atomic<uint64_t>, 4096> g_skip_keys{};
std::array<std::atomic<uint8_t>, 4096> g_skip_kind{};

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

std::string NextOf(const std::string& chapter, const char* label, int most) {
  for (int k = 1; k <= most; ++k) {
    const std::string name = chapter + ": " + label + " " + std::to_string(k);
    if (!LocationId(name)) return {};
    if (!IsChecked(name)) {
      Check(name);
      return name;
    }
  }
  return {};
}

// The id bound to a hat's "hat id" just before its "collected" (the macro's parameters go in that
// order), from the value store hook; this script thread's.
thread_local int32_t g_hat_id = 0;
thread_local bool g_hat_id_known = false;

// A parameter of a collection macro being bound on this thread, for the value store hook
// (CollectionValueStored), which sees its evaluated value right after.
enum Role : uint8_t { kNoRole = 0, kRoleId, kRoleCollected };
struct Pending {
  Kind kind = kUnknown;
  Role role = kNoRole;
};
thread_local Pending g_pending;

void PickedUp(Kind kind) {
  const std::string level = skylanders::dev::CurrentLevel();
  const Chapter* c = ChapterOfLevel(level);
  if (!c) return;  // the hub or a challenge: no location of this kind there
  const std::string chapter = c->name;
  switch (kind) {
    case kHat: {
      const std::string location = NextOf(chapter, "Hat", 8);
      if (!location.empty() && g_hat_id_known) RememberPickup(level, g_hat_id, location);
      return;
    }
    case kStoryScroll: Check(chapter + ": Story Scroll"); return;
    case kWingedSapphire: Check(chapter + ": Winged Sapphire"); return;
    case kLegendaryTreasure: Check(chapter + ": Legendary Treasure"); return;
    case kLuckOTron: Check(chapter + ": Luck-O-Tron Wheel"); return;
    default: return;
  }
}

// Chests (play tests 2026-12-07, Level_213 and Level_214): opening one sets, in its own script,
// "Chest Spin Amount" and right after it (the same millisecond) "Treasure Sequence State", then
// "Treasure Pitch" and "Treasure Spread"; no collection macro runs. Every chest's state is the same
// variable (the second and third chest of a level set the address the first did), so a chest is
// that pair: a state set within 50 ms of a spin set. One per 2 s at most. The chapter's chests fill
// Chest 1, 2, ... in the order opened.
enum ChestVar : uint8_t { kOther = 1, kState, kSpin };

std::array<std::atomic<uint64_t>, 4096> g_var_keys{};
std::array<std::atomic<uint8_t>, 4096> g_var_kind{};

ChestVar ChestVarOf(const uint8_t* base, uint32_t target) {
  const uint32_t name = rex::memory::load_and_swap<uint32_t>(base + target + 0x1C);
  const uint64_t key = (uint64_t(target) << 32) | name;
  const size_t slot = (target >> 2) % g_var_keys.size();
  if (g_var_keys[slot].load(std::memory_order_relaxed) == key) return ChestVar(g_var_kind[slot].load(std::memory_order_relaxed));
  const std::string_view text = NameAt(base, name);
  const ChestVar kind = text == "Treasure Sequence State" ? kState : text == "Chest Spin Amount" ? kSpin : kOther;
  g_var_kind[slot].store(kind, std::memory_order_relaxed);
  g_var_keys[slot].store(key, std::memory_order_relaxed);
  return kind;
}

std::mutex g_chest_mutex;
std::chrono::steady_clock::time_point g_last_spin{}, g_last_chest{};

}  // namespace

void CollectionAssignment(uint8_t* base, uint32_t target) {
  if (!Enabled() || !GuestHeap(target)) return;
  const ChestVar kind = ChestVarOf(base, target);
  if (kind == kOther) return;
  const auto now = std::chrono::steady_clock::now();
  {
    std::lock_guard lock(g_chest_mutex);
    if (kind == kSpin) {
      g_last_spin = now;
      return;
    }
    if (now - g_last_spin > std::chrono::milliseconds(50) || now - g_last_chest < std::chrono::seconds(2)) return;
    g_last_chest = now;
  }
  const Chapter* c = ChapterOfLevel(skylanders::dev::CurrentLevel());
  if (c) (void)NextOf(c->name, "Chest", 8);
}

void CollectionParameterValue(uint8_t* base, uint32_t param, uint32_t value) {
  g_pending = {};
  if (!Enabled() || !GuestHeap(param) || !GuestHeap(value)) return;
  static constexpr char kCollected[] = "collected";
  static constexpr char kHatId[] = "hat id";
  const uint32_t name = rex::memory::load_and_swap<uint32_t>(base + param + 0x1C) & ~1u;
  if (!GuestHeap(name)) return;
  Role role = kNoRole;
  if (base[name] == 'c' && std::memcmp(base + name, kCollected, sizeof(kCollected)) == 0) role = kRoleCollected;
  if (base[name] == 'h' && std::memcmp(base + name, kHatId, sizeof(kHatId)) == 0) role = kRoleId;
  if (role == kNoRole) return;
  const uint32_t macro = rex::memory::load_and_swap<uint32_t>(base + param + 0x38);
  if (!GuestHeap(macro)) return;
  const Kind kind = KindOfDefinition(base, macro);
  if (kind == kNone || kind == kUnknown) return;
  if (role == kRoleId) {
    if (kind != kHat) return;
    g_hat_id_known = false;
    g_pending = {kind, role};
    return;
  }
  g_pending = {kind, role};
  // The value: a literal (a ValueRHSVariant's stack with no items, its literal at +0x20).
  const uint32_t stack = rex::memory::load_and_swap<uint32_t>(base + value + 8);
  if (!GuestHeap(stack) || rex::memory::load_and_swap<uint32_t>(base + stack + 8) != 0) return;
  const int32_t literal = int32_t(rex::memory::load_and_swap<uint32_t>(base + stack + 0x20));
  if (literal < 1) return;
  g_pending = {};  // a pickup: nothing to answer
  if (kind == kHat || kind == kSoulGem) g_hold_save_until = std::chrono::steady_clock::now() + std::chrono::milliseconds(50);
  if (kind != kSoulGem) PickedUp(kind);
}

namespace {

// Whether this level's pickup of `kind` (a hat: the one with the id just bound) was checked already.
bool AlreadyChecked(Kind kind, std::string& location) {
  const std::string level = skylanders::dev::CurrentLevel();
  const Chapter* c = ChapterOfLevel(level);
  if (!c) return false;  // the hub (its hat list, the shop) asks too: left to the game
  const std::string chapter = c->name;
  switch (kind) {
    case kHat:
      if (!g_hat_id_known) return false;
      location = PickupLocation(level, g_hat_id);
      break;
    case kStoryScroll: location = chapter + ": Story Scroll"; break;
    case kWingedSapphire: location = chapter + ": Winged Sapphire"; break;
    case kLegendaryTreasure: location = chapter + ": Legendary Treasure"; break;
    case kLuckOTron: location = chapter + ": Luck-O-Tron Wheel"; break;
    case kSoulGem: location = chapter + ": Soul Gem"; break;
    default: return false;
  }
  return !location.empty() && IsChecked(location);
}

}  // namespace

void CollectionValueStored(uint8_t* base, uint32_t cell, uint32_t type, uint32_t target, uint32_t target_type) {
  if (g_pending.role == kNoRole) return;  // every other store: one thread-local read
  const Pending pending = g_pending;
  g_pending = {};
  // A parameter's own value slot is its own type (sub_821C8930 passes it as both).
  if (target != target_type || !type) return;
  const uint32_t int_type = rex::memory::load_and_swap<uint32_t>(base + 0x826721D8u);
  if (type != int_type) return;
  const int32_t value = int32_t(rex::memory::load_and_swap<uint32_t>(base + cell));
  if (pending.role == kRoleId) {
    g_hat_id = value;
    g_hat_id_known = true;
    return;
  }
  // "collected" -1 asks whether the pickup is collected (whether to show it). A checked one says yes:
  // the value becomes 1, so the macro takes its set path, whose save is left out (SkipMacro), and the
  // script sees "collected".
  if (value != -1 || REXCVAR_GET(archipelago_keep_local_rewards)) return;
  std::string location;
  if (!AlreadyChecked(pending.kind, location)) return;
  rex::memory::store_and_swap<uint32_t>(base + cell, 1u);
  g_hold_save_until = std::chrono::steady_clock::now() + std::chrono::milliseconds(50);
  static std::mutex told_mutex;
  static std::unordered_set<std::string> told;
  std::lock_guard lock(told_mutex);
  if (told.insert(location).second) {
    REXLOG_INFO("Archipelago: \"{}\" is checked: the game is told it was collected (no new pickup)", location);
  }
}

bool SkipMacro(uint8_t* base, uint32_t def) {
  if (!Enabled() || REXCVAR_GET(archipelago_keep_local_rewards) || !GuestHeap(def)) return false;
  const uint32_t name = rex::memory::load_and_swap<uint32_t>(base + def + 8);
  const uint64_t key = (uint64_t(def) << 32) | name;
  const size_t slot = (def >> 2) % g_skip_keys.size();
  Skip skip;
  if (g_skip_keys[slot].load(std::memory_order_relaxed) == key) {
    skip = Skip(g_skip_kind[slot].load(std::memory_order_relaxed));
  } else {
    const std::string_view text = NameAt(base, name);
    skip = text == "Save - Collection Get/Set Internal"            ? kSkipSave
           : text == "UI - Theatrical Report - Hat - Create"      ? kSkipAlways
           : text == "UI - Theatrical Report - Soul Gem - Create" ? kSkipAlways
                                                                   : kSkipNever;
    g_skip_kind[slot].store(skip, std::memory_order_relaxed);
    g_skip_keys[slot].store(key, std::memory_order_relaxed);
  }
  if (skip == kSkipNever) return false;
  if (skip == kSkipSave) {
    // Only the save right after a hat's or Soul Gem's "collected" 1, on this script thread.
    if (std::chrono::steady_clock::now() > g_hold_save_until) return false;
    g_hold_save_until = {};
  }
  REXLOG_INFO("Archipelago: left out \"{}\" (the multiworld gives this pickup)", NameAt(base, name));
  return true;
}

}  // namespace giantsrecomp::ap
