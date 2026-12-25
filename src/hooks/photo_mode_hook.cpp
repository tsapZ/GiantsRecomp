// The photo mode: the game stands still without its display, and the camera flies (skylanders-portal portal_rex/photo_mode.h
// has the menu, the controls and the pictures).
//
// All of it is the game's own, found in the recompiled code and its class lists (2026-12-24/25):
//   - Its time: seven systems (the scripts, the bodies, the sprites, the camera ...) ask sub_8223C6C0 once a frame for the frame's
//     time (r3 = where to), the game's speed (r4 = where to) and whether its logic runs (the answer). The pause menu makes it
//     answer 0, "stopped". While the mode is open all seven get 0, 0 and "stopped".
//   - Its camera: every traversal that draws the level asks sub_82198DB0 for it (r3 = where to: the view matrix, then at +0x40
//     near, far, the picture's horizontal angle in degrees and its shape). While the mode is open the answer is the photo
//     camera's. The engine's second axis is up; the game's scripts, the levels' places and the photo camera count that one
//     last (dev kit and where_hook.cpp: x y z = the engine's third, first, second).
//   - Its display, all sprites (health, coins, prompts, names, fades), is gathered once a frame by the sprite traversal's
//     sub_821937F0, one after the other by sub_821915A8. While the mode is open none goes in.
//   - sub_82190EC0 sets the sprites' own camera up, once a frame: there the photo camera moves.

#include "hooks/photo_mode_hook.h"

#include <atomic>
#include <cstdint>

#include <rex/hook.h>
#include <rex/logging.h>
#include <rex/memory/utils.h>
#include <rex/ppc/context.h>

#include "dev/where.h"
#include "portal/photo_view.h"
#include "portal_rex/photo_mode.h"

extern "C" void __imp__sub_8223C6C0(PPCContext& __restrict ctx, uint8_t* base);
extern "C" void __imp__sub_82198DB0(PPCContext& __restrict ctx, uint8_t* base);
extern "C" void __imp__sub_821937F0(PPCContext& __restrict ctx, uint8_t* base);
extern "C" void __imp__sub_821915A8(PPCContext& __restrict ctx, uint8_t* base);
extern "C" void __imp__sub_82190EC0(PPCContext& __restrict ctx, uint8_t* base);

namespace {

constexpr uint32_t kNear = 0x40, kFar = 0x44, kAngle = 0x48, kShape = 0x4C;  // behind the view matrix
constexpr float kUnits = 1;   // as large as in Spyro's Adventure
constexpr float kAhead = 15;  // the ball the camera stays in is around the point this far in front of it
constexpr float kDegrees = 57.2957795f;

float LoadFloat(uint8_t* base, uint32_t address) { return rex::memory::load_and_swap<float>(base + address); }
void StoreFloat(uint8_t* base, uint32_t address, float v) { rex::memory::store_and_swap<float>(base + address, v); }

// The logic ran at the last question: no pause menu, no load.
std::atomic<bool> g_runs{false};
// The mode is on: time stopped, display away, the camera's answers ours.
std::atomic<bool> g_active{false};
std::atomic<bool> g_left_out{false};  // logged once

// The drawing thread's.
bool g_read = false;  // the game's own camera of this frame is in g_game
struct {
  float view[16];
  float angle = 0, shape = 0;  // degrees, width by height
} g_game, g_ours;
skylanders::portal::PhotoPose g_first;

// The engine's axes to the photo camera's (x y z = third, first, second) and back: a matrix' first three rows change places,
// which keeps it a turn.
void ToPhoto(const float in[16], float out[16]) {
  constexpr int kFrom[4] = {2, 0, 1, 3};
  for (int row = 0; row < 4; ++row)
    for (int i = 0; i < 4; ++i) out[4 * row + i] = in[4 * kFrom[row] + i];
}
void FromPhoto(const float in[16], float out[16]) {
  constexpr int kFrom[4] = {1, 2, 0, 3};
  for (int row = 0; row < 4; ++row)
    for (int i = 0; i < 4; ++i) out[4 * row + i] = in[4 * kFrom[row] + i];
}

// Starts from the camera the game drew the last frame with.
void Begin() {
  using namespace skylanders::portal;
  float view[16];
  ToPhoto(g_game.view, view);
  if (!PoseOfView(view, kUnits, g_first) || !(g_game.angle > 1 && g_game.angle < 175) || !(g_game.shape > 0.2f && g_game.shape < 10)) {
    skylanders::EndPhotoMode("the camera can't be read");
    return;
  }
  g_first.fov = VerticalFov(g_game.angle / kDegrees, g_game.shape);
  g_ours = g_game;
  g_active = true;
  REXLOG_INFO("Photo mode: the game's time stands still, camera at {} {} {}, {} degrees", g_first.eye.x, g_first.eye.y,
              g_first.eye.z, g_first.fov);
}

void Frame() {
  using namespace skylanders::portal;
  const PhotoVec middle{g_first.eye.x + g_first.forward.x * kAhead, g_first.eye.y + g_first.forward.y * kAhead,
                        g_first.eye.z + g_first.forward.z * kAhead};
  const PhotoPose pose = skylanders::PhotoCameraFrame(g_first, middle, {});
  float view[16];
  ViewOfPose(pose, kUnits, view);
  FromPhoto(view, g_ours.view);
  g_ours.angle = HorizontalFov(pose.fov, g_game.shape) * kDegrees;
}

}  // namespace

namespace giantsrecomp {

bool PhotoModeCanOpen() { return g_runs && skylanders::dev::HasPlayer(); }

}  // namespace giantsrecomp

// The frame's time, the game's speed, and whether its logic runs.
REX_HOOK_RAW(sub_8223C6C0) {
  const uint32_t step = ctx.r3.u32, speed = ctx.r4.u32;
  __imp__sub_8223C6C0(ctx, base);
  if (!g_active) {
    g_runs = (ctx.r3.u32 & 0xFF) != 0;
    return;
  }
  StoreFloat(base, step, 0);
  StoreFloat(base, speed, 0);
  ctx.r3.u64 = 0;
}

// The sprites' camera, once a frame.
REX_HOOK_RAW(sub_82190EC0) {
  const bool open = skylanders::PhotoModeOpen();
  if (open && !g_active && g_read) Begin();
  if (!open && g_active) {
    g_active = false;
    REXLOG_INFO("Photo mode: the game's time goes on");
  }
  if (g_active) Frame();
  g_read = false;
  __imp__sub_82190EC0(ctx, base);
}

// The level's camera for one traversal: r3 = where to.
REX_HOOK_RAW(sub_82198DB0) {
  const uint32_t out = ctx.r3.u32;
  __imp__sub_82198DB0(ctx, base);
  // Nothing drawn (sub_821984B0 leaves then as well).
  if (!(LoadFloat(base, out + kFar) > LoadFloat(base, out + kNear))) return;
  if (g_active) {
    for (uint32_t i = 0; i < 16; ++i) StoreFloat(base, out + 4 * i, g_ours.view[i]);
    StoreFloat(base, out + kAngle, g_ours.angle);
  } else if (!g_read && skylanders::PhotoModeOpen()) {
    for (uint32_t i = 0; i < 16; ++i) g_game.view[i] = LoadFloat(base, out + 4 * i);
    g_game.angle = LoadFloat(base, out + kAngle);
    g_game.shape = LoadFloat(base, out + kShape);
    g_read = true;
  }
}

// The sprites to draw: the step runs, as it also clears what the last frame gathered, but no sprite goes in.
thread_local bool t_gathers = false;
REX_HOOK_RAW(sub_821937F0) {
  t_gathers = true;
  __imp__sub_821937F0(ctx, base);
  t_gathers = false;
}
REX_HOOK_RAW(sub_821915A8) {
  if (t_gathers && g_active) {
    if (!g_left_out.exchange(true)) REXLOG_INFO("Photo mode: the display is left out");
    return;
  }
  __imp__sub_821915A8(ctx, base);
}
