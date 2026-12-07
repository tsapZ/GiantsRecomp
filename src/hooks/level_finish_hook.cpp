// A story level finished, for the Soul Gem run (Core of Light #71; skylanders-portal run_rules.h:
// a first finish frees Skylanders the game has no Soul Gem for).
//
// Giants says so in a script: at a level's end the global scripts (permanent\global.bld) call the
// macro "System - Achievements - Level Complete" with the parameter "completed adventure" (found
// 2026-11-17 in global.bld's level.bld, as in Trap Team, whose hook was checked in its dev kit). A
// macro parameter is bound in sub_821C8930 (nightmare_hook.cpp hooks inside it), r3 the parameter:
// its name at +0x1C and its macro at +0x38, a macro's name at +8 (a name's pointer may carry a tag
// bit). The level is the adventure level the player was in last (where_hook.cpp), as the call may
// come while the ship already loads.
//
// This runs for every parameter of every macro call: the parameter's name is read directly (the game
// is binding it, the pointer is the parameter's own) and compared from its first byte; only on
// "completed adventure" are the pointers past it checked (system calls) and the macro's name read.
// Reads only.

#include "hooks/level_finish_hook.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#include <rex/hook.h>
#include <rex/logging.h>
#include <rex/memory.h>
#include <rex/memory/utils.h>
#include <rex/ppc/context.h>

#include "archipelago/ap_script_trace.h"
#include "archipelago/ap_state.h"
#include "hooks/where_hook.h"
#include "portal_rex/portal_menu.h"
#include "portal_rex/run_rules.h"

#if defined(SKYLANDERS_DEVKIT)
#include <mutex>
#include <unordered_set>
#endif

namespace {

// The story adventures, as the game lists them (global.bld's Level_AdventureTitles, without the
// expansions 003, 008, 036 and 046), by their level files' names. The run spreads the locked
// Skylanders over these.
const std::vector<std::string> kStoryLevels = {
    "Level_200",          "Level_201",          "Level_202_ArkeyanCopter",  "Level_203_The_Machine",
    "Level_204_Choices",  "Level_205_PirateCards", "Level_206",             "Level_207_Arkus_Adventure",
    "Level_208_Ice",      "Level_209_GiantRobot",  "Level_210_TheVillage",  "Level_211_Final_Level",
    "Level_212_Defend_the_Ship", "Level_215_Enter_Arkus",
};
// The tutorial's two levels aren't in the game's adventure list: they count when the call comes
// there, and aren't in the list above.
const std::vector<std::string> kAlsoLevels = {"Level_213_Tutotial", "Level_214_Tutotial_2"};

constexpr char kParameter[] = "completed adventure";
constexpr char kMacro[] = "System - Achievements - Level Complete";

// The guest bytes at `address`, or null when they aren't all readable.
const uint8_t* Readable(uint8_t* base, uint32_t address, uint32_t size) {
  if (address < 0x10000 || address > 0xFFFFFFFFu - size) return nullptr;
  for (const uint32_t at : {address, address + size - 1}) {
    size_t length = 1;
    rex::memory::PageAccess access = rex::memory::PageAccess::kNoAccess;
    if (!rex::memory::QueryProtect(base + at, length, access) || access == rex::memory::PageAccess::kNoAccess) {
      return nullptr;
    }
  }
  return base + address;
}

bool ReadU32(uint8_t* base, uint32_t address, uint32_t& out) {
  const uint8_t* p = Readable(base, address, 4);
  if (!p) return false;
  out = rex::memory::load_and_swap<uint32_t>(p);
  return true;
}

// Whether the name pointer at `address` points to exactly `text` (with its terminator).
bool NameIs(uint8_t* base, uint32_t address, const char* text) {
  uint32_t string = 0;
  if (!ReadU32(base, address, string)) return false;
  const uint32_t size = uint32_t(std::strlen(text)) + 1;
  const uint8_t* p = Readable(base, string & ~1u, size);
  return p && std::memcmp(p, text, size) == 0;
}

void LevelComplete() {
  const std::string level = giantsrecomp::LastAdventureLevel();
  const bool story = std::find(kStoryLevels.begin(), kStoryLevels.end(), level) != kStoryLevels.end() ||
                     std::find(kAlsoLevels.begin(), kAlsoLevels.end(), level) != kAlsoLevels.end();
  // The parameter may be bound more than once for one call: one line a level for a while.
  static std::string last;
  static std::chrono::steady_clock::time_point last_at;
  const auto now = std::chrono::steady_clock::now();
  if (level == last && now - last_at < std::chrono::seconds(30)) return;
  last = level;
  last_at = now;
  REXLOG_INFO("Level finished (script): {}{}", level.empty() ? "unknown level" : level,
              story ? "" : " (not a story level)");
  // Archipelago: the chapter's Complete location, the adventure packs' too (ap_state.h).
  giantsrecomp::ap::LevelFinished(level);
  if (story) skylanders::LevelFinished(level);
}

#if defined(SKYLANDERS_DEVKIT)
// The developer kit logs each macro the first time one of its parameters is bound (to see the hook
// work in any level).
void LogMacro(uint8_t* base, uint32_t param) {
  static std::mutex mutex;
  static std::unordered_set<uint32_t> seen;
  // The parameter's own field, read directly; only a macro not seen yet gets the checked reads.
  const uint32_t macro = rex::memory::load_and_swap<uint32_t>(base + param + 0x38);
  uint32_t name = 0;
  {
    std::lock_guard lock(mutex);
    if (seen.size() > 2000 || !seen.insert(macro).second) return;
  }
  if (!ReadU32(base, macro + 8, name)) return;
  const uint8_t* text = Readable(base, name & ~1u, 1);
  if (!text) return;
  const auto* s = reinterpret_cast<const char*>(text);
  REXLOG_INFO("Kit: macro used: {}", std::string(s, strnlen(s, 96)));
}
#endif

void ParameterBound(uint8_t* base, uint32_t param) {
#if defined(SKYLANDERS_DEVKIT)
  LogMacro(base, param);
#endif
  giantsrecomp::ap::TraceParameter(base, param);  // archipelago_script_trace only
  const uint32_t name = rex::memory::load_and_swap<uint32_t>(base + param + 0x1C) & ~1u;
  if (name < 0x10000 || base[name] != kParameter[0] ||
      std::strncmp(reinterpret_cast<const char*>(base + name), kParameter, sizeof(kParameter)) != 0) {
    return;
  }
  uint32_t macro = 0;
  if (!ReadU32(base, param + 0x38, macro) || !NameIs(base, macro + 8, kMacro)) return;
  LevelComplete();
}

}  // namespace

namespace giantsrecomp {

void InstallLevelFinish() { skylanders::run::SetStoryLevels(kStoryLevels); }

}  // namespace giantsrecomp

extern "C" void __imp__sub_821C8930(PPCContext& __restrict ctx, uint8_t* base);

REX_HOOK_RAW(sub_821C8930) {
  ParameterBound(base, ctx.r3.u32);
  __imp__sub_821C8930(ctx, base);
}
