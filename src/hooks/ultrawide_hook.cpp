// Ultrawide: a wider field of view for the game's 3D camera when the window is wider than 16:9.
//
// SwapForceRecomp's hook (its src/hooks/ultrawide_hook.cpp has how the camera was found there):
// every frame the renderer sets up the scene camera, stores the display's aspect ratio (16:9) and
// the field of view, and builds the projection with the perspective builder (r3 = matrix, f1 =
// horizontal FOV, f2 = vertical FOV, f3 = aspect, f4 = near, f5 = far; radians; the horizontal FOV
// when f1 >= 0). The guest frame stays 16:9; with present_letterbox off (the app turns it off while
// this is active, unless set by hand) the presenter stretches it across the wider window, so the
// camera has to see that much more to the sides for the picture to keep its proportions ("Hor+"):
// the hook at the call widens the aspect and, if the call gives a horizontal FOV, that one too,
// keeping the vertical FOV. The HUD is drawn into the same 16:9 frame and is stretched.
//
// Found 2026-10-21: the builder sub_822D0240 in a dump of this game's code by Swap Force's
// (42 of its first 48 instructions the same); the calls with a probe, a hook at each of the
// builder's callers logging its arguments in play: all four run with the display's 16:9 and a
// horizontal FOV that follows the camera (the vertical one passed as -1 degree, unset):
// 0x82198530 every frame with the camera's FOV, 0x82198580 every frame with 40 degrees more (a
// wider frustum, presumably for culling), 0x82199988 and 0x821999B0 every third frame with the
// camera's FOV. All four are widened alike, so nothing the wider view shows is culled.
//
// The HUD (ultrawide_hud): the UI is laid out on a screen object 1280 x 720 (+180 width, +184
// height, floats), and the UI camera's set-up (sub_821910A8) takes its size from there into the
// camera (+112 / +116) and builds its orthographic projection with it (0 .. width; bl
// sub_822D0100 at 0x82191188). The idea, from GiantsRecomp by TheBiemGamer (its
// src/hooks/ultrawide_hook.cpp sets that width in its ortho hook; read, not copied): give the
// screen object the window's width at the UI's height, 720 x the window's aspect. The game then
// lays its UI out for a wider screen, with what it anchors to the right edge at the new right
// edge, and the projection squeezes those 1707 units into the 16:9 frame, which the presenter
// stretches back: the HUD keeps its proportions and sits at the window's edges. The hook, before
// the set-up reads the size (lfs f0,184(r11) at 0x821910E8, r11 = the screen object), writes that
// width and puts the game's own back when ultrawide is off.
//
// Movies: the logos and the opening movie are 16:9 Bink movies drawn into the 16:9 frame, which
// the presenter would stretch across the window like the 3D picture. While one plays the
// presenter keeps black bars at the sides instead (present_use_actual_aspect off and
// present_letterbox on just for that time, not saved). BinkOpen's header hook
// (intro_skip_hook.cpp) marks the start, the start of BinkClose (sub_82155B08, called only from the
// game's movie close sub_82334CB0, which then clears the movie's handle) the end.
//
// A figure's arrival: the portal screens and the arrival show a stage built for 16:9, whose
// camera (sub_8219F8A8) takes its aspect from the UI screen object's width every frame; wide, the
// stage's walls ended short of the window's sides. While the portal script is in such a state
// (portal_prompt_watch.cpp), the bars come on as for a movie, the FOV hook leaves the camera alone
// and the width goes back to the game's own; the switch writes the width itself, since the UI
// camera's set-up (the HUD hook's spot) doesn't run then. Found 2026-11-29: at
// --ultrawide_hud=false the stage filled the 16:9; pictures every 0.4 s against the states.

#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <mutex>
#include <string>

#include "ultrawide_hook.h"

#include <rex/cvar.h>
#include <rex/graphics/video_mode_util.h>
#include <rex/logging.h>
#include <rex/memory.h>
#include <rex/memory/utils.h>
#include <rex/ppc/context.h>
#include <rex/ui/flags.h>
#include <rex/system/kernel_state.h>

REXCVAR_DECLARE(std::string, resolution);

REXCVAR_DEFINE_BOOL(ultrawide_fov, true, "Graphics",
                    "On a window wider than 16:9 (resolution), show more to the sides instead of "
                    "black bars: a wider field of view and the picture stretched across the "
                    "window");
REXCVAR_DEFINE_BOOL(ultrawide_hud, true, "Graphics",
                    "With ultrawide_fov on a wider window, the HUD and the menus at the window's "
                    "edges in their own proportions instead of stretched");

namespace {

// Why the presenter shows black bars at the sides right now (bits of g_bars, guarded by
// g_bars_mutex; a movie and an arrival can overlap), and the aspect setting changed for them, to
// put back when the last reason ends.
constexpr uint32_t kBarsMovie = 1, kBarsArrival = 2;
std::mutex g_bars_mutex;
uint32_t g_bars = 0;
bool g_bars_actual_aspect = true;
// True while a figure's arrival shows with bars (g_bars has kBarsArrival; set with it, under the
// lock): the hooks then leave the 16:9 frame as it is.
std::atomic<bool> g_arrival_bars{false};
// The UI's screen object (UltrawideHudHook's r11; one in this game, the same in every run) and its
// size before anything was written to it.
std::atomic<uint32_t> g_screen_object{0};
std::atomic<float> g_own_width{0}, g_own_height{0};

float LoadFloat(const uint8_t* p) {
  const uint32_t bits = rex::memory::load_and_swap<uint32_t>(p);
  float v;
  std::memcpy(&v, &bits, 4);
  return v;
}

void StoreFloat(uint8_t* p, float v) {
  uint32_t bits;
  std::memcpy(&bits, &v, 4);
  rex::memory::store_and_swap<uint32_t>(p, bits);
}

constexpr double kGameAspect = 16.0 / 9.0;

// The window's aspect ratio from `resolution`, or 0 if it isn't set.
double WindowAspect() {
  int32_t width = 0, height = 0;
  if (!rex::graphics::video_mode_util::TryParseResolutionPreset(REXCVAR_GET(resolution), width,
                                                                height) ||
      width <= 0 || height <= 0) {
    return 0;
  }
  return double(width) / double(height);
}

}  // namespace

namespace giantsrecomp {

// Whether the picture should fill a wider window (the presenter then must not letterbox).
bool UltrawideActive() {
  return REXCVAR_GET(ultrawide_fov) && WindowAspect() > kGameAspect * 1.01;
}

namespace {

// Bars at the sides for `reason` on or off; true if `reason` now has them.
bool SetBars(uint32_t reason, bool on) {
  std::lock_guard lock(g_bars_mutex);
  const uint32_t before = g_bars;
  if (on && (before & reason)) return true;
  if (!on && !(before & reason)) return false;
  if (on && !before) {
    // Only when the picture fills the wider window (the app turned the bars off for ultrawide).
    if (!UltrawideActive() || REXCVAR_GET(present_letterbox)) return false;
    // The presenter takes the frame's aspect from the window's size (present_use_actual_aspect),
    // so the 16:9 frame counts as wide as the window: off for this time, the console's 16:9
    // video mode then gives the aspect and present_letterbox the bars (not saved).
    g_bars_actual_aspect = rex::cvar::Query<bool>("present_use_actual_aspect");
    rex::cvar::SetFlagByName("present_use_actual_aspect", "false");
    rex::cvar::SetFlagByName("present_letterbox", "true");
  }
  g_bars = on ? before | reason : before & ~reason;
  g_arrival_bars.store((g_bars & kBarsArrival) != 0, std::memory_order_relaxed);
  if (before && !g_bars) {
    rex::cvar::SetFlagByName("present_letterbox", "false");
    rex::cvar::SetFlagByName("present_use_actual_aspect", g_bars_actual_aspect ? "true" : "false");
  }
  return on;
}

}  // namespace

bool UltrawideWideNow() {
  return UltrawideActive() && !g_arrival_bars.load(std::memory_order_relaxed);
}

namespace {

// The UI screen object's width as it should be now: the window's aspect at the UI's height while
// the HUD widens, else the game's own. From the HUD hook every frame the UI's camera is set up,
// and from the arrival switch: that set-up doesn't run while a portal screen or an arrival shows
// (the HUD is off then), while the stage's camera (sub_8219F8A8, lfs f31,180 at 0x8219FA2C) and
// the UI layout read the width every frame. The object is the one the hook saw last; it is
// written only while it still holds the game's height and a width between its own and four times
// that (the window's size can change), so a freed or moved object is left alone. Returns the
// width it should have, or 0 if the object isn't known (yet) or doesn't look like it any more.
float SetScreenWidth() {
  const uint32_t object = g_screen_object.load(std::memory_order_relaxed);
  const float own = g_own_width.load(std::memory_order_relaxed);
  const float own_height = g_own_height.load(std::memory_order_relaxed);
  if (!object || own <= 0 || own_height <= 0) return 0;
  uint8_t* screen = rex::system::kernel_state()->memory()->virtual_membase() + object;
  const float width = LoadFloat(screen + 180), height = LoadFloat(screen + 184);
  const float wide = float(double(own_height) * WindowAspect());
  if (height != own_height || !(width >= own && width <= own * 4)) return 0;
  const float want = REXCVAR_GET(ultrawide_hud) && UltrawideWideNow() ? wide : own;
  if (want != width) StoreFloat(screen + 180, want);
  return want;
}

}  // namespace

void MovieOpened(uint32_t width, uint32_t height) {
  if (SetBars(kBarsMovie, true)) {
    REXLOG_INFO("Ultrawide: movie {}x{} with bars at the sides", width, height);
  }
}

void MovieClosed() {
  SetBars(kBarsMovie, false);
}

void FigureArrivalShowing(bool showing) {
  const bool bars = SetBars(kBarsArrival, showing);
  const float width = SetScreenWidth();
  static std::atomic<bool> logged{false};
  if (bars && !logged.exchange(true)) {
    REXLOG_INFO("Ultrawide: a figure's arrival in 16:9 with bars at the sides (UI width {})", width);
  }
}

}  // namespace giantsrecomp

// At 0x82198530, 0x82198580, 0x82199988 and 0x821999B0 (bl sub_822D0240): f1 = horizontal FOV
// (radians; negative when the vertical one is given), f2 = vertical FOV, f3 = aspect.
void UltrawideFovHook(PPCRegister& f1, PPCRegister& f2, PPCRegister& f3) {
  static std::atomic<bool> logged{false};
  if (!logged.exchange(true)) {
    REXLOG_INFO("Ultrawide: camera FOV h {} v {}, aspect {}", f1.f64, f2.f64, f3.f64);
  }
  if (!giantsrecomp::UltrawideWideNow() || f3.f64 <= 0) return;
  const double wide = WindowAspect();
  if (wide <= f3.f64) return;
  const double scale = wide / f3.f64;
  if (f1.f64 >= 0) {
    // Same vertical FOV: tan(h'/2) = tan(h/2) * scale.
    f1.f64 = double(float(2.0 * std::atan(std::tan(f1.f64 * 0.5) * scale)));
  }
  f3.f64 = double(float(wide));
}

// At 0x821910E8 (lfs f0,184(r11) in sub_821910A8): r11 = the UI's screen object, +180 its width,
// +184 its height.
void UltrawideHudHook(PPCRegister& r11) {
  if (!r11.u32) return;
  // The game's own size: what the fields hold the first time, before anything was written to them
  // (taken once; later the width holds what was written here). 1280 x 720 in every run.
  if (g_own_width.load(std::memory_order_relaxed) == 0) {
    const uint8_t* screen = rex::system::kernel_state()->memory()->virtual_membase() + r11.u32;
    g_own_height.store(LoadFloat(screen + 184), std::memory_order_relaxed);
    g_own_width.store(LoadFloat(screen + 180), std::memory_order_relaxed);
  }
  g_screen_object.store(r11.u32, std::memory_order_relaxed);
  const float width = giantsrecomp::SetScreenWidth();
  static std::atomic<bool> logged{false};
  if (width > 0 && width != g_own_width.load() && !logged.exchange(true)) {
    REXLOG_INFO("Ultrawide: UI screen {} x {} -> {} wide", g_own_width.load(), g_own_height.load(),
                width);
  }
}

// At the start of BinkClose (sub_82155B08): the movie is over (or skipped).
void BinkCloseHook() {
  giantsrecomp::MovieClosed();
}
