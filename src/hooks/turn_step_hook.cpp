// What the levels' scripts turn a little in every frame turns by time (GiantsRecomp #43).
//
// The level scripts run once per frame. Many of them turn a thing by a fixed amount each time: rotating blades and
// their arms, rolling barrels, spinning blocks and debris, windmills. That is right at 60 FPS, which the scripts are made
// for (the game has a value "Frame Rate Scale" for them, the frame's time times 60, and some scripts use it), and twice as
// fast at 120. Read 2026-12-28 from the scripts of all levels and characters. They do it in two ways:
//
//   - set (relative facing | relative tilt | relative roll) to X. Reading these properties gives 0, and setting one turns the
//     thing by X degrees from where it is (sub_821C7138, sub_821C7230, sub_821C7348).
//   - set (facing | tilt | roll) to itself plus or minus X (setters sub_821C6DD8, sub_821C6F18, sub_821C7058).
//
// So this sits in those six setters, the one place all of them come through. X is a step only when
//   - the same turn was set on the same thing in the frame before: a single turn (a clone set down at an angle) stays whole
//   - that angle is still what the last step left. Some scripts attach a thing to another one in every frame (which gives it
//     that one's angles) and then turn it by an offset: that is no step, and the angle has changed in between
//   - X is less than 45 degrees
//   - X doesn't know the time already ("Frame Rate Scale", or a variable the scripts work out from the time: Timed below)
// A step then counts as the part of a 60th of a second the frame lasts, never as more than one. With a frame rate limit up
// to 60 (30, the default, too) nothing is touched at all.
//
// The frame's time comes from the game clock (game_clock_hook.cpp), without slow motion: the scripts put that in themselves.

#include "hooks/turn_step_hook.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <iterator>
#include <memory>

#include <rex/cvar.h>
#include <rex/hook.h>
#include <rex/logging.h>
#include <rex/memory/utils.h>
#include <rex/ppc/context.h>

#include "script_objects.h"

REXCVAR_DECLARE(int32_t, frame_rate_limit);

REXCVAR_DEFINE_BOOL(fix_frame_steps, true, "Game",
                    "Blades, barrels and other things the levels turn a little in every frame turn as fast at any frame rate "
                    "as at 60 FPS");
// For test runs: how far each thing turned in a second, once a second.
REXCVAR_DEFINE_BOOL(log_turn_steps, false, "Debug", "Log how fast the levels' scripts turn things, once a second");

// The properties' getters: the angle of the thing r3 goes to the float at r4.
extern "C" void __imp__sub_821C6D78(PPCContext& __restrict ctx, uint8_t* base);  // facing
extern "C" void __imp__sub_821C6EB8(PPCContext& __restrict ctx, uint8_t* base);  // tilt
extern "C" void __imp__sub_821C6FF8(PPCContext& __restrict ctx, uint8_t* base);  // roll
// Their setters, hooked below.
extern "C" void __imp__sub_821C7138(PPCContext& __restrict ctx, uint8_t* base);
extern "C" void __imp__sub_821C7230(PPCContext& __restrict ctx, uint8_t* base);
extern "C" void __imp__sub_821C7348(PPCContext& __restrict ctx, uint8_t* base);
extern "C" void __imp__sub_821C6DD8(PPCContext& __restrict ctx, uint8_t* base);
extern "C" void __imp__sub_821C6F18(PPCContext& __restrict ctx, uint8_t* base);
extern "C" void __imp__sub_821C7058(PPCContext& __restrict ctx, uint8_t* base);
extern "C" void __imp__sub_821E1168(PPCContext& __restrict ctx, uint8_t* base);

namespace {

using giantsrecomp::script::LastItem;
using giantsrecomp::script::NameIs;
using giantsrecomp::script::ReadU32;
using rex::memory::load_and_swap;
using rex::memory::store_and_swap;
using GuestFunction = void (*)(PPCContext& __restrict, uint8_t*);

constexpr uint32_t kFrameRateScale = 0x821AF4C8;  // getters of the scripts' time properties
constexpr uint32_t kGameTimeScale = 0x821DE970;
constexpr uint32_t kExpression = 0x820DD808;  // an expression: left +8, operator +0xC (0 plus, 1 minus), right +0x10

// The game's thread only, all of it: scripts run on no other.
double g_seconds = 1.0 / 60.0;
uint32_t g_frame = 1;

// What the set-value op that runs now means for a turn.
struct SetOp {
  bool timed = false;  // its value knows the time
  bool own = false;    // it sets something to itself plus or minus a value
};
SetOp g_set;

bool IsNamed(uint8_t* base, uint32_t item, const char* name) {
  return NameIs(base, item + 8, name) || NameIs(base, item + 0x1C, name);  // a variable's, a macro parameter's
}

// Whether a side of an expression knows the time: the game's own time properties, or one of the variables that all scripts
// which turn something by them have worked out from the time before (every such script of the disc was looked through).
// "scratch" is one of those too, but not in the rotating blades' "scratch * direction" and "spin speed * scratch".
bool Timed(uint8_t* base, uint32_t item, uint32_t other) {
  uint32_t getter = 0;
  if (!item) return false;
  if (ReadU32(base, item + 0xC, getter) && (getter == kFrameRateScale || getter == kGameTimeScale)) return true;
  for (const char* name : {"math scratch", "math scratch 2", "math scratch 3", "math scratch(1)", "tmp", "pivot turn rate",
                           "projectile time scale", "projectile frame rate scale"}) {
    if (IsNamed(base, item, name)) return true;
  }
  return IsNamed(base, item, "scratch") && !(other && (IsNamed(base, other, "direction") || IsNamed(base, other, "spin speed")));
}

// Whether two paths are the same variable or property of the same thing.
bool SamePath(uint8_t* base, uint32_t a, uint32_t b) {
  uint32_t n = 0, m = 0, as = 0, bs = 0;
  if (!ReadU32(base, a + 8, n) || !ReadU32(base, b + 8, m) || !n || n != m || n > 16 || !ReadU32(base, a + 0x14, as) ||
      !ReadU32(base, b + 0x14, bs)) {
    return false;
  }
  for (uint32_t i = 0; i < n; ++i) {
    uint32_t x = 0, y = 0;
    if (!ReadU32(base, as + 4 * i, x) || !ReadU32(base, bs + 4 * i, y) || x != y) return false;
  }
  return true;
}

// The set-value op: its target's path is at +0x1C, its expression at +0x20.
SetOp Classify(uint8_t* base, uint32_t target, uint32_t expression) {
  SetOp out;
  uint32_t type = 0, sign = 0, left_path = 0;
  if (!ReadU32(base, expression, type) || type != kExpression) return out;
  const uint32_t left = LastItem(base, expression + 8), right = LastItem(base, expression + 0x10);
  out.timed = Timed(base, left, right) || Timed(base, right, left);
  out.own = right && ReadU32(base, expression + 0xC, sign) && sign <= 1 && ReadU32(base, expression + 8, left_path) &&
            SamePath(base, target, left_path);
  if (!out.own) return out;
  // Haunted Approach's coil and ring turn by a "Spin Amount" from the time; the pirate ship's blades have one per frame.
  uint32_t first = giantsrecomp::script::StackItem(base, expression + 8, 0);
  out.timed |= first && (IsNamed(base, first, "My Coil") || IsNamed(base, first, "My Ring"));
  return out;
}

// Thousands of sets run in a frame, few of them a turn: an op is looked at when it first sets one, and its answer is kept in a
// direct-mapped table, with its two pointers to tell another level's op at the same address.
SetOp Look(uint8_t* base, uint32_t op) {
  struct Slot {
    uint32_t op, target, expression;
    SetOp what;
  };
  constexpr uint32_t kSlots = 4096;  // the index below is the hash's top 12 bits
  static std::unique_ptr<Slot[]> table(new Slot[kSlots]());
  const uint32_t target = load_and_swap<uint32_t>(base + op + 0x1C), expression = load_and_swap<uint32_t>(base + op + 0x20);
  Slot& slot = table[(op * 2654435761u) >> 20];
  if (slot.op != op || slot.target != target || slot.expression != expression) {
    slot = {op, target, expression, Classify(base, target, expression)};
  }
  return slot.what;
}

uint32_t g_op = 0;  // the set-value op that runs now, or 0

struct Angles {
  float at[3] = {};  // facing, tilt, roll
};

// The thing's angles, by the game's own getters. `scratch` is guest stack the hook has set aside.
Angles Read(PPCContext& ctx, uint8_t* base, uint64_t thing, uint32_t scratch) {
  Angles out;
  constexpr GuestFunction kGetters[] = {__imp__sub_821C6D78, __imp__sub_821C6EB8, __imp__sub_821C6FF8};
  for (int i = 0; i < 3; ++i) {
    ctx.r3.u64 = thing;
    ctx.r4.u64 = scratch;
    kGetters[i](ctx, base);
    out.at[i] = load_and_swap<float>(base + scratch);
  }
  return out;
}

// What was turned lately. Kinds 0 to 2 are the relative turns, 3 to 5 the sets of an angle to itself plus something.
struct Thing {
  uint32_t object = 0;
  uint32_t seen = 0;          // the frame of its last turn
  uint32_t turned[6] = {};    // the frame of each kind's last turn
  bool steady[6] = {};        // whether that one was a step
  uint32_t changed[3] = {};   // the frame in which something else was found to have set the angle
  Angles left;                // the angles the last turn left
  // log_turn_steps
  std::chrono::steady_clock::time_point since{};
  double degrees[6] = {};
  int calls[6] = {};
};

Thing& Find(uint32_t object) {
  constexpr uint32_t kThings = 2048, kWays = 4;
  static std::unique_ptr<Thing[]> things(new Thing[kThings]());
  Thing* row = &things[((object * 2654435761u) >> 21) & ~(kWays - 1)];
  Thing* oldest = row;
  for (uint32_t i = 0; i < kWays; ++i) {
    if (row[i].object == object) return row[i];
    if (row[i].seen < oldest->seen) oldest = &row[i];
  }
  *oldest = Thing{};
  oldest->object = object;
  return *oldest;
}

void Log(Thing& thing, int kind, double degrees, double factor) {
  static constexpr const char* kKinds[] = {"relative facing", "relative tilt", "relative roll", "facing", "tilt", "roll"};
  const auto now = std::chrono::steady_clock::now();
  const double seconds = std::chrono::duration<double>(now - thing.since).count();
  if (seconds > 1.5) {  // it stood still: a new count
    std::fill(std::begin(thing.degrees), std::end(thing.degrees), 0.0);
    std::fill(std::begin(thing.calls), std::end(thing.calls), 0);
    thing.since = now;
  } else if (seconds >= 1.0) {
    for (int k = 0; k < 6; ++k) {
      if (!thing.calls[k]) continue;
      REXLOG_INFO("Turn step {:08X} {}: {:.2f} degrees a second, {} calls in {:.3f} s, factor {:.3f}", thing.object, kKinds[k],
                  thing.degrees[k] / seconds, thing.calls[k], seconds, factor);
      thing.degrees[k] = 0;
      thing.calls[k] = 0;
    }
    thing.since = now;
  }
  thing.degrees[kind] += degrees;
  ++thing.calls[kind];
}

// The part of a step this frame counts for.
double FrameFactor() {
  if (!REXCVAR_GET(fix_frame_steps) || REXCVAR_GET(frame_rate_limit) <= 60) return 1.0;
  const double steps = g_seconds * 60.0;
  // Never more than one step, as in the game, and never nothing.
  return steps >= 1.0 ? 1.0 : std::max(steps, 0.01);
}

// Instead of a setter: r3 is the thing (or, with the lowest bit set, its angles), r4 points to the value.
void Turn(PPCContext& ctx, uint8_t* base, int axis, bool relative, GuestFunction setter) {
  const double factor = FrameFactor();
  if (factor == 1.0 && !REXCVAR_GET(log_turn_steps)) return setter(ctx, base);
  const SetOp op = g_op ? Look(base, g_op) : SetOp{};  // without an op it is a slider that runs: no time in its value
  if (op.timed || (!relative && !op.own)) return setter(ctx, base);

  const uint64_t thing_register = ctx.r3.u64, value_register = ctx.r4.u64, stack = ctx.r1.u64;
  const float value = load_and_swap<float>(base + ctx.r4.u32);
  // Room of our own on the guest's stack: the value may be a script's constant, which has to stay as it is.
  ctx.r1.u64 = stack - 0x90;
  const uint32_t scratch = ctx.r1.u32 + 0x70;

  const Angles before = Read(ctx, base, thing_register, scratch);
  Thing& thing = Find(uint32_t(thing_register));
  if (thing.seen + 1 >= g_frame) {
    for (int i = 0; i < 3; ++i) {
      // Not to the last digit: a body the physics moves gets its angles back from a matrix.
      if (std::abs(std::remainder(before.at[i] - thing.left.at[i], 360.0f)) > 0.01f) thing.changed[i] = g_frame;
    }
  }
  const int kind = axis + (relative ? 0 : 3);
  const double step = relative ? value : double(value) - before.at[axis];
  if (thing.turned[kind] != g_frame) {
    thing.steady[kind] = thing.turned[kind] + 1 == g_frame && thing.changed[axis] != g_frame;
    thing.turned[kind] = g_frame;
  }
  const bool scaled = thing.steady[kind] && std::abs(step) < 45.0;
  const double turned = scaled ? step * factor : step;
  store_and_swap<float>(base + scratch, scaled && factor != 1.0 ? float(relative ? turned : before.at[axis] + turned) : value);

  ctx.r3.u64 = thing_register;
  ctx.r4.u64 = scratch;
  setter(ctx, base);
  const uint64_t result = ctx.r3.u64;
  thing.left = Read(ctx, base, thing_register, scratch);
  thing.seen = g_frame;
  if (REXCVAR_GET(log_turn_steps) && thing.steady[kind]) Log(thing, kind, turned, factor);
  ctx.r1.u64 = stack;
  ctx.r3.u64 = result;
  ctx.r4.u64 = value_register;
}

}  // namespace

namespace giantsrecomp {

void TurnStepFrame(double seconds) {
  ++g_frame;
  if (seconds > 0.0) g_seconds = seconds;
}

}  // namespace giantsrecomp

// The set-value op's execute (vtable 0x820E1178, slot 27), r3 = the op: only remembered, for the setters it calls.
REX_HOOK_RAW(sub_821E1168) {
  const uint32_t outer = g_op;
  g_op = ctx.r3.u32;
  __imp__sub_821E1168(ctx, base);
  g_op = outer;
}

// The six setters, found 2026-12-28 where the game registers these properties by name (sub_821C6950).
REX_HOOK_RAW(sub_821C7138) { Turn(ctx, base, 0, true, __imp__sub_821C7138); }   // relative facing
REX_HOOK_RAW(sub_821C7230) { Turn(ctx, base, 1, true, __imp__sub_821C7230); }   // relative tilt
REX_HOOK_RAW(sub_821C7348) { Turn(ctx, base, 2, true, __imp__sub_821C7348); }   // relative roll
REX_HOOK_RAW(sub_821C6DD8) { Turn(ctx, base, 0, false, __imp__sub_821C6DD8); }  // facing
REX_HOOK_RAW(sub_821C6F18) { Turn(ctx, base, 1, false, __imp__sub_821C6F18); }  // tilt
REX_HOOK_RAW(sub_821C7058) { Turn(ctx, base, 2, false, __imp__sub_821C7058); }  // roll
