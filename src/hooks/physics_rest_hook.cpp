// Slowly turning and moving things at any frame rate.
//
// Havok, the physics library in the game, puts a body to rest that hardly moves any more: it remembers where the body
// was, and after every 4th and every 16th physics step looks how far it got since then. Hardly anything, and the check
// counts as "at rest"; a few of those in a row, and the body stands still until something wakes it. The counts are steps,
// not time, and the game does one step per frame: at 120 FPS a body gets a quarter as far between two checks as at 30.
// Found in Swap Force, where a slow wheel of Motleyville stood still at 60 FPS (Core of Light #256, its
// src/hooks/physics_rest_hook.cpp); Trap Team has the same fix, and this game the same two functions.
//
// Here the checks run 30 times a second, as in the other two games. Every body in a step gets the same answer (the step's
// own times decide), so it doesn't matter on which thread it is integrated. At 30 FPS and below nothing changes.

#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>

#include <rex/cvar.h>
#include <rex/logging.h>
#include <rex/memory/utils.h>
#include <rex/ppc/context.h>
#include <rex/system/kernel_state.h>

REXCVAR_DEFINE_BOOL(fix_physics_rest, true, "Game",
                    "Above 30 FPS, keep the physics from stopping things that turn or move slowly (it counts frames "
                    "until something is at rest, tuned for 30 FPS)");
REXCVAR_DEFINE_BOOL(log_physics_rest, false, "Debug",
                    "Log every second how often the physics checks for things at rest, and how many are (developer tool)");

namespace {

// log_physics_rest: what the checks did, once a second. A body at rest is left out of the steps, so the number to compare is
// how many bodies a step has left, second by second after a level starts: about the same at every frame rate.
struct Report {
  std::atomic<uint32_t> last_step{0};
  std::atomic<uint32_t> steps{0}, bodies{0}, counted{0}, resting{0};
  std::atomic<int64_t> since{0};
};
Report g_report;

// `step` names the physics step, `counted` whether it takes part in the checks, `resting` whether this body's last checks
// said "at rest".
void Note(uint32_t step, bool counted, bool resting) {
  constexpr auto kRelaxed = std::memory_order_relaxed;
  if (g_report.last_step.exchange(step, kRelaxed) != step) g_report.steps.fetch_add(1, kRelaxed);
  g_report.bodies.fetch_add(1, kRelaxed);
  if (counted) g_report.counted.fetch_add(1, kRelaxed);
  if (resting) g_report.resting.fetch_add(1, kRelaxed);
  using namespace std::chrono;
  const int64_t now = duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
  int64_t since = g_report.since.load(kRelaxed);
  if (now - since < 1000 || !g_report.since.compare_exchange_strong(since, now, kRelaxed)) return;
  const double seconds = double(now - since) / 1000.0;
  const double steps = g_report.steps.exchange(0, kRelaxed);
  const double bodies = g_report.bodies.exchange(0, kRelaxed);
  const double counted_bodies = g_report.counted.exchange(0, kRelaxed);
  const double resting_bodies = g_report.resting.exchange(0, kRelaxed);
  if (since == 0 || bodies == 0 || steps == 0) return;  // the first report only starts the clock
  REXLOG_INFO("Physics rest: {:.0f} steps a second, {:.1f} counted, {:.1f} bodies a step, {:.1f} % of them resting",
              steps / seconds, steps / seconds * counted_bodies / bodies, bodies / steps, 100.0 * resting_bodies / bodies);
}

// True when the step's count and check are skipped; `step` is the physics step's info: its start, its end and its
// length in seconds.
bool SkipRestCheck(const uint8_t* base, uint32_t step) {
  if (!REXCVAR_GET(fix_physics_rest)) return false;
  const double start = rex::memory::load_and_swap<float>(base + step);
  const double end = rex::memory::load_and_swap<float>(base + step + 4);
  const double length = rex::memory::load_and_swap<float>(base + step + 8);
  constexpr double kRate = 30.0;
  // A step of about 1/30 s or a longer one: every step, as the game does it. Nonsense isn't ours to correct.
  if (!(length > 0.0) || length * kRate > 0.95 || !(end > start)) return false;
  return std::floor(start * kRate) == std::floor(end * kRate);
}

}  // namespace

// Where a body's step counter is about to go up, the step's info and the body's motion in registers. The motion's +10 and
// +12 hold in their low 7 bits how many checks in a row said "at rest" (every 4th step, every 16th).
bool PhysicsRestHook(PPCRegister& step, PPCRegister& motion) {
  const uint8_t* base = rex::system::kernel_state()->memory()->virtual_membase();
  const bool skip = SkipRestCheck(base, step.u32);
  if (REXCVAR_GET(log_physics_rest)) {
    const uint32_t often = rex::memory::load_and_swap<uint16_t>(base + motion.u32 + 10);
    const uint32_t seldom = rex::memory::load_and_swap<uint16_t>(base + motion.u32 + 12);
    Note(rex::memory::load_and_swap<uint32_t>(base + step.u32), !skip, ((often | seldom) & 0x7F) != 0);
  }
  return skip;
}
