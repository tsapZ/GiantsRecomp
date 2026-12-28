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
//   - The photo camera moves with the first camera that is asked for after a step of the game.

#include "hooks/free_camera_hook.h"
#include "hooks/photo_marks_hook.h"
#include "hooks/photo_mode_hook.h"
#include "hooks/photo_walls_hook.h"

#include <atomic>
#include <cstdint>

#include <rex/hook.h>
#include <rex/logging.h>
#include <rex/memory/utils.h>
#include <rex/ppc/context.h>

#include "dev/where.h"
#include "hooks/script_objects.h"
#include "portal/photo_view.h"
#include "portal_rex/photo_mode.h"

extern "C" void __imp__sub_8223C6C0(PPCContext& __restrict ctx, uint8_t* base);
extern "C" void __imp__sub_82198DB0(PPCContext& __restrict ctx, uint8_t* base);
extern "C" void __imp__sub_821937F0(PPCContext& __restrict ctx, uint8_t* base);
extern "C" void __imp__sub_821915A8(PPCContext& __restrict ctx, uint8_t* base);

namespace {

constexpr uint32_t kNear = 0x40, kFar = 0x44, kAngle = 0x48, kShape = 0x4C;  // behind the view matrix
constexpr float kUnits = 1;   // as large as in Spyro's Adventure
constexpr float kDegrees = 57.2957795f;

float LoadFloat(uint8_t* base, uint32_t address) { return rex::memory::load_and_swap<float>(base + address); }
void StoreFloat(uint8_t* base, uint32_t address, float v) { rex::memory::store_and_swap<float>(base + address, v); }

// The logic ran at the last question: no pause menu, no load.
std::atomic<bool> g_runs{false};
// "Cutscene State", a value of the scripts that are loaded once at the start: the macro "Game - Cutscene" sets it for every cutscene
// and every talk with its box, and it is 0 in play (read from the scripts and seen as 0 in a Level_214 snapshot; the same value in
// Trap Team was 1 with a cutscene running and at a question). Asked once after the mode has opened, on the game's thread; the first
// time it has to be looked for, which takes some tens of milliseconds.
enum class Scene { kNotAsked, kNone, kRuns };
std::atomic<Scene> g_scene{Scene::kNotAsked};
giantsrecomp::script::Named g_scene_state[] = {{0x820DF500, "Cutscene State"}};
constexpr uint32_t kNumber = 0x20;  // of a script's value
// The mode is on: time stopped, display away, the camera's answers ours.
std::atomic<bool> g_active{false};
std::atomic<bool> g_new_frame{false};  // a step of the game since the last camera
std::atomic<bool> g_left_out{false};  // logged once

// The drawing thread's: g_game is the game's own camera.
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

// A talk or a cutscene runs. The game's thread.
bool SceneRuns(uint8_t* base) {
  if (!giantsrecomp::script::FindNamed(base, g_scene_state)) {
    REXLOG_WARN("Photo mode: the scripts' scene state isn't there");
    return false;
  }
  return rex::memory::load_and_swap<uint32_t>(base + g_scene_state[0].at + kNumber) != 0;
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
  giantsrecomp::BeginPhotoWalls(g_first);
  giantsrecomp::BeginPhotoMarks();
}

void Frame(PPCContext& ctx, uint8_t* base, float near_plane) {
  using namespace skylanders::portal;
  const auto around = giantsrecomp::PhotoWallsNow(ctx, base, near_plane);
  const PhotoPose pose = skylanders::PhotoCameraFrame(g_first, around.middle, around.walls);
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
  g_new_frame = true;
  if (g_active && !skylanders::PhotoModeOpen()) {
    g_active = false;
    REXLOG_INFO("Photo mode: the game's time goes on");
  }
  __imp__sub_8223C6C0(ctx, base);
  if (!g_active) {
    g_runs = (ctx.r3.u32 & 0xFF) != 0;
    if (!skylanders::PhotoModeOpen()) {
      g_scene = Scene::kNotAsked;
    } else if (g_scene == Scene::kNotAsked) {
      g_scene = SceneRuns(base) ? Scene::kRuns : Scene::kNone;
      if (g_scene == Scene::kRuns) skylanders::EndPhotoMode("a talk or a cutscene runs", true);
    }
    return;
  }
  StoreFloat(base, step, 0);
  StoreFloat(base, speed, 0);
  ctx.r3.u64 = 0;
}

// The level's camera for one traversal: r3 = where to.
REX_HOOK_RAW(sub_82198DB0) {
  const uint32_t out = ctx.r3.u32;
  __imp__sub_82198DB0(ctx, base);
  // Nothing drawn (sub_821984B0 leaves then as well).
  if (!(LoadFloat(base, out + kFar) > LoadFloat(base, out + kNear))) return;
  // The free camera, also in the frame the photo mode starts from.
  if (!g_active || !skylanders::PhotoModeOpen()) giantsrecomp::TurnFreeCamera(ctx, base, out);
  if (!skylanders::PhotoModeOpen()) return;
  // The first one of a frame moves ours, the others (reflections, shadows) get the same.
  const bool first = g_new_frame.exchange(false);
  if (!g_active) {
    if (!first || g_scene != Scene::kNone) return;
    for (uint32_t i = 0; i < 16; ++i) g_game.view[i] = LoadFloat(base, out + 4 * i);
    g_game.angle = LoadFloat(base, out + kAngle);
    g_game.shape = LoadFloat(base, out + kShape);
    Begin();
  }
  if (!g_active) return;
  if (first) Frame(ctx, base, LoadFloat(base, out + kNear));
  for (uint32_t i = 0; i < 16; ++i) StoreFloat(base, out + 4 * i, g_ours.view[i]);
  StoreFloat(base, out + kAngle, g_ours.angle);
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
