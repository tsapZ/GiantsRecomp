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
// PhysicsStepMinimumHook makes that minimum half of the shortest frame the emulated vblank allows
// when that is less (config/default.toml, 0x8223C70C).

#include <atomic>
#include <chrono>
#include <cstdint>

#include <rex/cvar.h>
#include <rex/logging.h>
#include <rex/ppc/context.h>

// The SDK settings its vblank thread takes its rate from (graphics/graphics_system.cpp): the game
// draws at most that many frames a second.
REXCVAR_DECLARE(int32_t, frame_rate_limit);       // ui/presenter.cpp; 0 is no limit
REXCVAR_DECLARE(double, guest_vblank_rate);       // ui/presenter.cpp; 0 is off
REXCVAR_DECLARE(double, video_mode_refresh_rate);  // ui/window.cpp; 60 by default

REXCVAR_DEFINE_BOOL(game_clock_log, false, "Debug",
                    "Log every 5 s how much game time passed against real time (developer tool "
                    "for the game speed at high frame rates).");

namespace {

using Clock = std::chrono::steady_clock;

// game_clock_log: game time and frames since the last report (the game thread only).
double g_game_time = 0.0;
uint32_t g_frames = 0;
Clock::time_point g_since{};

}  // namespace

void GameClockMinStepHook(PPCRegister& f0, PPCRegister& f13, PPCRegister& r31) {
  static std::atomic<bool> logged{false};
  if (!logged.exchange(true)) {
    REXLOG_INFO("Game clock {:08X}: minimum step {:.6f} s", r31.u32, f13.f64);
  }
  if (!REXCVAR_GET(game_clock_log)) return;
  const auto now = Clock::now();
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

// The emulated vblank's rate as the SDK's vblank thread picks it: the most of the video mode's
// rate, frame_rate_limit and guest_vblank_rate (at most 1000).
static double VblankRate() {
  double rate = REXCVAR_GET(video_mode_refresh_rate);
  const int32_t limit = REXCVAR_GET(frame_rate_limit);
  if (limit > 0 && limit > rate) rate = limit;
  const double guest = REXCVAR_GET(guest_vblank_rate);
  if (guest > rate) rate = guest < 1000.0 ? guest : 1000.0;
  return rate;
}

// At 0x8223C70C, the store that raises a step shorter than the minimum (f13 = half the nominal 1/60
// s) to it; f0 is the frame's own step, already stored. With a vblank up to 120 Hz the game's own
// minimum stays (a slowed or stopped step too). Above, the minimum is half the shortest frame the
// vblank allows, so a normal step is kept and a slowed one still gets half of real time as at 60
// FPS while the PC holds that rate (less when it falls short, but never less than the game's own
// step); never under a fifth of the game's minimum (1/600 s, so the frame rate stops at 600:
// CapFrameRateLimit) and never above it. True keeps f0 (the jump goes past the store); otherwise
// f13 is the step stored.
bool PhysicsStepMinimumHook(PPCRegister& f0, PPCRegister& f13) {
  const double rate = VblankRate();
  if (rate <= 120.0) return false;
  double floor = 0.5 / rate;
  if (floor < f13.f64 * 0.2) floor = f13.f64 * 0.2;
  if (floor > f13.f64) floor = f13.f64;
  if (f0.f64 >= floor) return true;
  f13.f64 = floor;
  return false;
}
