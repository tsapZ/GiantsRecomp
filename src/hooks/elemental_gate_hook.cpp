// Elemental gates open for everyone (run_gates_open, a rule of a run or a Challenge, off by default).
//
// All levels share one script for the walls in front of an elemental area, ElementalWallController.ai. Every few frames it
// goes through the players' Skylanders:
//
//   check [return joined data.loaded data.tag data.toy load hint.element] == [this wall's actor.element]
//     add him to "Correct Element Minions"
//     nearer than 20: Correct Element Minion Found = 1, the wall goes down, the area counts as opened
//
// Read 2026-12-27 from the Level_214 snapshot (kit giants_set_targets.py "Correct Element Minion Found", then
// giants_op_around.py): the check is the op at B91CBFC4 there. With the rule on it comes out true; how near he has to be, the
// scene, the sound and what the save keeps stay the script's. Nothing else is changed, and only the result in r3 is written.
#include "elemental_gate_hook.h"

#include <chrono>
#include <memory>

#include <rex/logging.h>
#include <rex/memory/utils.h>

#include "portal_rex/run_rules.h"
#include "script_objects.h"

namespace giantsrecomp::elemental_gate {
namespace {

using rex::memory::load_and_swap;
using script::NameIs;

const bool g_offered = (skylanders::run::OfferOpenGates(), true);

constexpr uint32_t kMember = 0x820DFA78;     // a structure's member, its name at +0x1C
constexpr uint32_t kParameter = 0x820DFFB0;  // a macro's parameter
constexpr uint32_t kNumber = 0x820DDA18;     // a whole number of an actor (its element among them)

// The path's items, or 0 when it doesn't have `count` of them.
uint32_t Items(uint8_t* base, uint32_t path, uint32_t count) {
  return path && load_and_swap<uint32_t>(base + path + 8) == count ? load_and_swap<uint32_t>(base + path + 0x14) : 0;
}

// The cheap tests come first and read only what the game has just used for the compare; the names ask the memory's page table.
bool IsGateCheck(uint8_t* base, uint32_t op) {
  if (load_and_swap<uint32_t>(base + op + 0x20) != 1) return false;  // ==
  const uint32_t left = Items(base, load_and_swap<uint32_t>(base + op + 0x1C), 5);
  if (!left) return false;
  const uint32_t first = load_and_swap<uint32_t>(base + left), hint = load_and_swap<uint32_t>(base + left + 12),
                 last = load_and_swap<uint32_t>(base + left + 16);
  if (!first || !hint || !last || load_and_swap<uint32_t>(base + first) != kParameter ||
      load_and_swap<uint32_t>(base + last) != kMember) {
    return false;
  }
  const uint32_t rhs = load_and_swap<uint32_t>(base + op + 0x24);
  const uint32_t right = rhs ? Items(base, load_and_swap<uint32_t>(base + rhs + 8), 2) : 0;
  const uint32_t number = right ? load_and_swap<uint32_t>(base + right + 4) : 0;
  return number && load_and_swap<uint32_t>(base + number) == kNumber && NameIs(base, last + 0x1C, "element") &&
         NameIs(base, hint + 0x1C, "toy load hint");
}

}  // namespace

void Check(uint8_t* base, uint32_t op, PPCRegister& r3) {
  if (r3.s32 >= 1) return;  // the right element, or another check that came out true
  // Each op is looked at once; its sides' pointers tell another level's op at the same address from it.
  struct Seen {
    uint32_t op;
    bool gate;
    uint64_t sides;
  };
  constexpr uint32_t kSlots = 16384;  // the index below is the hash's top 14 bits
  thread_local std::unique_ptr<Seen[]> table;
  if (!table) table.reset(new Seen[kSlots]());
  const uint64_t sides =
      (uint64_t(load_and_swap<uint32_t>(base + op + 0x1C)) << 32) | load_and_swap<uint32_t>(base + op + 0x24);
  Seen& seen = table[(op * 2654435761u) >> 18];
  if (seen.op != op || seen.sides != sides) seen = {op, IsGateCheck(base, op), sides};
  if (!seen.gate) return;
  r3.u64 = 1;
  thread_local std::chrono::steady_clock::time_point last{};
  const auto now = std::chrono::steady_clock::now();
  if (now - last > std::chrono::seconds(10)) REXLOG_INFO("Elemental gates: open for a Skylander of another element");
  last = now;
}

}  // namespace giantsrecomp::elemental_gate
