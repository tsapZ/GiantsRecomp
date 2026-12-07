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
#include <cstring>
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

void PickedUp(Kind kind) {
  const std::string level = skylanders::dev::CurrentLevel();
  const Chapter* c = ChapterOfLevel(level);
  if (!c) return;  // the hub or a challenge: no location of this kind there
  const std::string chapter = c->name;
  switch (kind) {
    case kHat:
      for (int k = 1; k <= 8; ++k) {
        const std::string name = chapter + ": Hat " + std::to_string(k);
        if (!LocationId(name)) break;
        if (!IsChecked(name)) {
          Check(name);
          return;
        }
      }
      return;
    case kStoryScroll: Check(chapter + ": Story Scroll"); return;
    case kWingedSapphire: Check(chapter + ": Winged Sapphire"); return;
    case kLegendaryTreasure: Check(chapter + ": Legendary Treasure"); return;
    default: return;
  }
}

}  // namespace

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
