// Measures the game's speed from its own clock (developer tool, game_clock_log).
//
// sub_822F18D8 advances the game clock once per frame (called from sub_8223C4B8, the game update):
// it takes the time since the last frame, scales it by the clock's time scale (+0x0C) and keeps it
// between a maximum (+0x14) and a minimum (+0x10) before it adds it to the clock (+0x18) and stores
// it as this frame's step (+0x1C). The Cemu graphic packs for the Wii U version patch out a clamp
// like that one against a "speed-up above 120 FPS" (cemu_graphic_packs,
// SkylandersGiants/Mods/FPS/patch_dt.asm). Found 2026-10-20 from that hint, among the functions that
// reference the float 120.0 (0x42F00000; here it is where the clock's running time wraps).
//
// In this executable the minimum is 0 (logged once at start), so the clamp never raises a step:
// measured with game_clock_log at 230-240 FPS (resolution scale 1, title and first level), the game
// clock ran exactly as fast as real time (speed 1.000 in every 5 s window), as at 125-130 FPS in
// play. No fix is needed here; the hook stays to measure the speed precisely.
//
// The midasm hook at 0x822F197C (config/default.toml) runs at the minimum's compare
// (fcmpu cr6,f0,f13: f0 = the step, f13 = the minimum, r31 = the clock) and changes nothing.
//
// The physics has a minimum of its own: sub_8223C6C0 keeps the step it hands out each frame (to the
// Havok world and six other per-frame callers) at no less than half the nominal 1/60 s, so above
// 120 FPS the physics ran faster than real time (Core of Light #226; found 2026-12-14).
// PhysicsStepMinimumHook makes that minimum half of the frame's real time when that is less
// (config/default.toml, 0x8223C70C); GameClockMinStepHook measures the real time once per frame.

#include <atomic>
#include <chrono>
#include <cstdint>

#include <rex/cvar.h>
#include <rex/logging.h>
#include <rex/ppc/context.h>

REXCVAR_DEFINE_BOOL(game_clock_log, false, "Debug",
                    "Log every 5 s how much game time passed against real time (developer tool "
                    "for the game speed at high frame rates).");

namespace {

using Clock = std::chrono::steady_clock;

// game_clock_log: game time and frames since the last report (the game thread only).
double g_game_time = 0.0;
uint32_t g_frames = 0;
Clock::time_point g_since{};

// Real time between the last two game clock steps (one per frame), for PhysicsStepMinimumHook; 0
// until two frames ran.
Clock::time_point g_last_frame{};
std::atomic<double> g_real_frame_seconds{0.0};

}  // namespace

void GameClockMinStepHook(PPCRegister& f0, PPCRegister& f13, PPCRegister& r31) {
  static std::atomic<bool> logged{false};
  if (!logged.exchange(true)) {
    REXLOG_INFO("Game clock {:08X}: minimum step {:.6f} s", r31.u32, f13.f64);
  }
  const auto now = Clock::now();
  if (g_last_frame != Clock::time_point{}) {
    g_real_frame_seconds.store(std::chrono::duration<double>(now - g_last_frame).count(),
                               std::memory_order_relaxed);
  }
  g_last_frame = now;
  if (!REXCVAR_GET(game_clock_log)) return;
  if (g_since == Clock::time_point{}) g_since = now;
  g_game_time += f0.f64 > f13.f64 ? f0.f64 : f13.f64;
  ++g_frames;
  const double real = std::chrono::duration<double>(now - g_since).count();
  if (real >= 5.0) {
    REXLOG_INFO("Game clock: {:.3f} s of game time in {:.3f} s ({} frames, {:.1f} FPS), "
                "speed {:.3f}",
                g_game_time, real, g_frames, g_frames / real, g_game_time / real);
    g_game_time = 0.0;
    g_frames = 0;
    g_since = now;
  }
}

// At 0x8223C70C, the store that raises a step shorter than the minimum (f13 = half the nominal 1/60
// s) to it; f0 is the frame's own step, already stored. The minimum becomes half of the frame's real
// time when that is less: at 60 FPS and below it stays the game's own (a slowed or paused step too),
// above it a normal step (about the frame's real time) is kept. True keeps f0 (the jump goes past the
// store); otherwise f13 is the step stored.
bool PhysicsStepMinimumHook(PPCRegister& f0, PPCRegister& f13) {
  const double real = g_real_frame_seconds.load(std::memory_order_relaxed);
  if (real <= 0.0) return false;
  const double floor = real * 0.5 < f13.f64 ? real * 0.5 : f13.f64;
  if (f0.f64 >= floor) return true;
  f13.f64 = floor;
  return false;
}
