// A log of the game's script macros that collect things (ap_script_trace.h).
//
// The global scripts (permanent\global.bld, listed with skylanders-giants-ap tools/disc/strings.py
// on 2026-12-07) keep every collectible through "Save - Collection Get/Set - <kind>" (Hat
// Collectable "hat id", Card "card id", Lucky Charm "charm id", Legendary Treasure, Story Tablet,
// Fairy Token, Champion Token, UpgradeOTron Widget "widget id"), the level objectives (stars)
// through "Save - Completion Get/Set Objective Complete" ("objective index") and "Game - Objective
// Completed", chests through "Loot - Set Treasure Chest Value", the challenges through "System -
// Get Challenge Reward". A Get/Set macro is used to read as well as to write, so the use alone
// isn't a pickup: the Soul Gem's was found by the macro its pickup script uses right after it
// (soul_gem_hook.cpp). This log shows those orders in play: each use of a macro of the list below
// with the level, and the names of the parameters bound for it.
//
// The definition's name is compared once per definition and the answer kept (as soul_gem_hook.cpp
// does, for the same reason: this runs for every macro use of every script). Off by default; with it
// off each call is one setting read.

#include "archipelago/ap_script_trace.h"

#include <array>
#include <atomic>
#include <chrono>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <string>
#include <string_view>
#include <unordered_map>

#include <rex/cvar.h>
#include <rex/logging.h>
#include <rex/memory/utils.h>

#include "archipelago/guest_read.h"

#include "dev/where.h"

REXCVAR_DEFINE_BOOL(archipelago_script_trace, false, "Archipelago",
                    "Developer: log the game's collection, objective and challenge script macros as they "
                    "run, to find the signal for each Archipelago check");

namespace giantsrecomp::ap {
namespace {

constexpr std::string_view kPrefixes[] = {
    "Save - Collection Get/Set",
    "Save - Completion Get/Set",
    "Save - Toy Collection - Collect Toy",
    "Save - Check/Set Expansion Level Unlocked",
    "Save - Get Adventure Stars",
    "Save - Accolade Check",
    "Game - Objective Completed",
    "Objective Just Complete",
    "System - Level Objective Check Macro",
    "System - Objective On Complete Macro",
    "Loot - Set Treasure Chest Value",
    "Loot - Start Collection Sequence",
    "System - Get Challenge Reward",
    "System - Specify Challenge Reward",
    "System - Achievements",
    "Store Purchase",
    "Card Game - Rewards",
    "Card Game - Unique Reward",
    "Portal - Display Location Piece Unlock",
    "Portal - Set/Clear Heroic Challenge Keep Tag",
    // The pickup popups (UI_TheatricalReports_*.ai, in every level): Hat, Soul Gem, Story Scroll,
    // Charm (also the Winged Sapphire's), Reward Card (Skystones), as in Level_201 and Level_213.
    "UI - Theatrical Report - ",
    "UI - TR - ",
    "Card Game - Award Card Data",
    "Arena - Set XPs for Challenge Arenas",
};

bool GuestHeap(uint32_t a) { return a >= 0x40000000u && a <= 0xBFFFFF00u; }

// The name at a tagged pointer, up to 120 bytes, when it lies in the guest's heap or image.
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

bool Interesting(std::string_view name) {
  // A popup's callbacks run every frame while it shows: its Create is enough.
  if (name.find("Callback") != std::string_view::npos || name.find(" - Update") != std::string_view::npos) return false;
  for (std::string_view p : kPrefixes) {
    if (name.substr(0, p.size()) == p) return true;
  }
  return false;
}

// Per definition (its address and name pointer together, as soul_gem_hook.cpp): 1 interesting, 2 not.
std::array<std::atomic<uint64_t>, 8192> g_keys{};
std::array<std::atomic<uint8_t>, 8192> g_answers{};

bool InterestingDef(const uint8_t* base, uint32_t def, std::string_view* name_out) {
  const uint32_t name = rex::memory::load_and_swap<uint32_t>(base + def + 8);
  const uint64_t key = (uint64_t(def) << 32) | name;
  const size_t slot = (def >> 2) % g_keys.size();
  if (g_keys[slot].load(std::memory_order_relaxed) == key) {
    const uint8_t answer = g_answers[slot].load(std::memory_order_relaxed);
    if (answer == 2) return false;
    if (answer == 1) {
      *name_out = NameAt(base, name);
      return true;
    }
  }
  const std::string_view text = NameAt(base, name);
  const bool yes = Interesting(text);
  g_answers[slot].store(yes ? 1 : 2, std::memory_order_relaxed);
  g_keys[slot].store(key, std::memory_order_relaxed);
  *name_out = text;
  return yes;
}

std::mutex g_mutex;
int g_lines = 0;
std::unordered_map<std::string, std::chrono::steady_clock::time_point> g_seen;

// One line, unless the same line was written in the last 2 s (a menu or a portal swap reads every
// card and hat in one go: a sweep is one line each instead of hundreds), and at most 100000 a session.
void Line(std::string text) {
  std::lock_guard lock(g_mutex);
  const auto now = std::chrono::steady_clock::now();
  auto [it, fresh] = g_seen.try_emplace(text, now);
  if (!fresh) {
    const bool recent = now - it->second < std::chrono::seconds(2);
    it->second = now;
    if (recent) return;
  }
  if (g_seen.size() > 50000) g_seen.clear();
  if (++g_lines > 100000) return;
  REXLOG_INFO("AP trace: {}", text);
}
}  // namespace

void TraceMacroUse(uint8_t* base, uint32_t def) {
  if (!REXCVAR_GET(archipelago_script_trace) || !GuestHeap(def)) return;
  std::string_view name;
  if (!InterestingDef(base, def, &name)) return;
  Line("use \"" + std::string(name) + "\" in " + skylanders::dev::CurrentLevel());
}

void TraceParameter(uint8_t* base, uint32_t param) {
  if (!REXCVAR_GET(archipelago_script_trace) || !GuestHeap(param)) return;
  const uint32_t macro = rex::memory::load_and_swap<uint32_t>(base + param + 0x38);
  if (!GuestHeap(macro)) return;
  std::string_view name;
  if (!InterestingDef(base, macro, &name)) return;
  const std::string_view param_name = NameAt(base, rex::memory::load_and_swap<uint32_t>(base + param + 0x1C));
  Line("  param \"" + std::string(param_name) + "\" of \"" + std::string(name) + "\"");
}

void TraceParameterValue(uint8_t* base, uint32_t param, uint32_t value) {
  if (!REXCVAR_GET(archipelago_script_trace) || !GuestHeap(param) || !GuestHeap(value)) return;
  const uint32_t macro = rex::memory::load_and_swap<uint32_t>(base + param + 0x38);
  if (!GuestHeap(macro)) return;
  std::string_view name;
  if (!InterestingDef(base, macro, &name)) return;
  const std::string_view param_name = NameAt(base, rex::memory::load_and_swap<uint32_t>(base + param + 0x1C));
  // The layout as nightmare_hook.cpp: a variant's value stack +8; a stack's count +8, its items
  // +0x14, a literal +0x20; a variable's name +0x1C.
  const uint32_t stack = rex::memory::load_and_swap<uint32_t>(base + value + 8);
  if (!GuestHeap(stack)) return;
  const uint32_t count = rex::memory::load_and_swap<uint32_t>(base + stack + 8);
  std::string what;
  if (count == 0) {
    const uint32_t literal = rex::memory::load_and_swap<uint32_t>(base + stack + 0x20);
    float as_float = 0;
    std::memcpy(&as_float, &literal, 4);
    what = "literal " + std::to_string(int32_t(literal));
    if (literal > 0x00FFFFFFu && literal != 0xFFFFFFFFu) what += " (float " + std::to_string(as_float) + ")";
  } else if (count <= 16) {
    const uint32_t items = rex::memory::load_and_swap<uint32_t>(base + stack + 0x14);
    if (!GuestHeap(items)) return;
    what = "variable";
    for (uint32_t i = 0; i < count; ++i) {
      const uint32_t item = rex::memory::load_and_swap<uint32_t>(base + items + 4 * i);
      if (!GuestHeap(item)) break;
      std::string_view part = NameAt(base, rex::memory::load_and_swap<uint32_t>(base + item + 0x1C));
      char fallback[16];
      if (part.empty() || part.size() > 100) {
        std::snprintf(fallback, sizeof fallback, "@%08X", item);
        part = fallback;
      }
      what += (i ? "." : " ") + std::string(part);
    }
  } else {
    return;
  }
  Line("  value \"" + std::string(param_name) + "\" of \"" + std::string(name) + "\" = " + what);
}

namespace {

bool PickupWord(std::string_view name) {
  static constexpr std::string_view kWords[] = {"chest", "treasure", "hat", "tablet", "scroll", "fairy",
                                                "charm", "sapphire", "gem", "card", "stone", "objective",
                                                "star", "collected", "found", "widget", "challenge"};
  std::string lower(name.substr(0, 120));
  for (char& ch : lower) ch = char(std::tolower(static_cast<unsigned char>(ch)));
  for (std::string_view w : kWords) {
    if (lower.find(w) != std::string::npos) return true;
  }
  return false;
}

std::array<std::atomic<uint64_t>, 8192> g_var_keys{};
std::array<std::atomic<uint8_t>, 8192> g_var_answers{};

}  // namespace

void TraceAssignment(uint8_t* base, uint32_t target) {
  if (!REXCVAR_GET(archipelago_script_trace) || !GuestHeap(target)) return;
  const uint32_t name = rex::memory::load_and_swap<uint32_t>(base + target + 0x1C);
  const uint64_t key = (uint64_t(target) << 32) | name;
  const size_t slot = (target >> 2) % g_var_keys.size();
  std::string_view text;
  if (g_var_keys[slot].load(std::memory_order_relaxed) == key) {
    if (g_var_answers[slot].load(std::memory_order_relaxed) == 2) return;
    text = NameAt(base, name);
  } else {
    text = NameAt(base, name);
    const bool yes = !text.empty() && PickupWord(text);
    g_var_answers[slot].store(yes ? 1 : 2, std::memory_order_relaxed);
    g_var_keys[slot].store(key, std::memory_order_relaxed);
    if (!yes) return;
  }
  Line("set \"" + std::string(text) + "\" in " + skylanders::dev::CurrentLevel());
}

}  // namespace giantsrecomp::ap
