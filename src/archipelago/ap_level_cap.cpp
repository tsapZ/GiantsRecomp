// The level cap (ap_level_cap.h).

#include "archipelago/ap_level_cap.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <mutex>
#include <optional>
#include <unordered_map>

#include <rex/logging.h>

#include "archipelago/ap_bridge.h"
#include "portal/figure_stats.h"
#include "portal/software/software_portal.h"
#include "portal_rex/portal_rex.h"

namespace giantsrecomp::ap {
namespace {

// Total XP each level starts at (skylanders-portal figure_stats.cpp kLevelXpTable, levels 1 to 16):
// level L's last XP is kLevelStart[L] - 1.
constexpr std::array<uint32_t, 16> kLevelStart = {0,     1000,  2200,  3800,  6000,  9000,  13000, 18200,
                                                  24800, 33000, 42700, 53900, 66600, 80800, 96500, 113700};

struct Seen {
  uint32_t xp = 0;       // on the figure, as the game wrote it last
  double given = 0.0;    // awarded since
};

std::mutex g_mutex;
std::unordered_map<uint32_t, Seen> g_seen;  // by the figure's UID

uint32_t UidOf(const skylanders::portal::FigureData& data) {
  return uint32_t(data[0]) << 24 | uint32_t(data[1]) << 16 | uint32_t(data[2]) << 8 | data[3];
}

}  // namespace

double CapXpAward(double award) {
  const int cap = LevelCap();
  if (cap <= 0 || cap >= int(kLevelStart.size()) || !(award > 0.0)) return award;
  skylanders::portal::SoftwarePortal* portal = skylanders::GetSoftwarePortal();
  if (!portal) return award;
  std::lock_guard lock(g_mutex);
  Seen* highest = nullptr;
  double highest_xp = -1.0;
  for (int slot = 0; slot < skylanders::portal::kMaxFigures; ++slot) {
    const std::optional<skylanders::portal::FigureData> data = portal->Figure(slot);
    if (!data) continue;
    const auto stats = skylanders::portal::ParseFigureStats(*data);
    if (!stats) continue;
    Seen& seen = g_seen[UidOf(*data)];
    if (seen.xp != stats->xp) seen = {stats->xp, 0.0};  // the game wrote it: what it holds now
    const double xp = double(seen.xp) + seen.given;
    if (xp > highest_xp) {
      highest_xp = xp;
      highest = &seen;
    }
  }
  if (!highest) return award;
  const double top = double(kLevelStart[cap]) - 1.0;
  const double allowed = std::clamp(top - highest_xp, 0.0, award);
  highest->given += allowed;
  if (allowed < award) {
    static int logged = 0;
    if (logged++ < 5) {
      REXLOG_INFO("Archipelago: level cap {}: an XP award of {} cut to {}", cap, award, allowed);
    }
  }
  return allowed;
}

}  // namespace giantsrecomp::ap
