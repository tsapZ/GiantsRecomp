// A shop character in the hub, first step (run_seller, off by default): a second Auric beside the hub's own one, with the
// game's own button over the head. A press on it ends up in TalkedTo below, not in Auric's talk. When he is made and who has
// the shop is the library's (portal_rex/run_seller.h); here is only what Giants does for it. The shop is the game's own menu
// (shop_store_hook.cpp), or the library's page where that can't open. Read in the recompiled code and in two memory snapshots.
//
// How the game makes a character:
//
// - Everybody in a level is an actor (vtable 820D83B0): +0x08 the name (bit 0 a tag), +0x24 the place it is to be put to and
//   +0x3C the place now, both {x, y up, z, ?, turn in degrees, ?}, +0x54 the state (0 and 1 play, 3 and 4 gone, 5 a template
//   that only gets copied), +0x5C the actor it was copied from, +0x9C the scene it belongs to: the update skips actors of a
//   scene below the one that plays (sub_821E93F8).
// - The scripts' spawn (sub_821CCA60) is sub_821CA8B8(actor, place, turn): a new actor with the old one's name, model and
//   script, at the place, playing. The turn is an expression, whose value function is at +0x14; one that answers 0 leaves the
//   old actor's turn. Copies of actors that play are usual (in the snapshot four "Dummy_Inviso" come from one in state 1).
//
// The button and the press: Auric's script (Auric.ai) makes a "Dialogue Data" for himself and asks in every frame
// `check status.activated > 0`. The game's own loop over all of these (Dialogue_UI.ai) shows the button of the nearest one,
// and on a press - no other talk, no menu, nobody dying - it sets that one's `status data.activated` to 1 and its `status
// data.activator` to the presser's Skylander. The copy runs the same script, so it gets its own data and button. Two hooks:
//
// - SellerReference sees each `dialogue scratch.status data.activator` being set: the structure it is in, and by whom.
// - sub_821E2438, the scripts' check of a value, is not asked for `status.activated` while the copy's own script runs: the
//   answer is no (the op skips the next +0x1A ops, as the game's does) unless the shop's menu is to open.
//   The game's check still runs first, and when it turns to yes the button was his: the `activator` set at the same time is
//   then known as his, and every later press into it is one on him. Auric's own check is untouched.
//
// `activated` stays 1 until everybody has left the button's range, which only the script would read; the loop shows the
// button again a second after a press either way. Nothing of the game's is written but the new actor's turn and scene.

#include "hooks/seller_hook.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <unordered_map>

#include <rex/cvar.h>
#include <rex/hook.h>
#include <rex/logging.h>
#include <rex/memory/utils.h>

#include "game/toy_portraits.h"
#include "hooks/script_objects.h"
#include "hooks/shop_store_hook.h"
#include "portal_rex/run_seller.h"
#include "portal_rex/run_shop.h"

REXCVAR_DECLARE(bool, run_seller);  // the library's (portal_rex/run_rules.cpp)
REXCVAR_DECLARE(bool, run_shop);
REXCVAR_DECLARE(bool, run_soul_gems);

extern "C" void __imp__sub_821E2438(PPCContext& __restrict ctx, uint8_t* base);
extern "C" void __imp__sub_821CAD98(PPCContext& __restrict ctx, uint8_t* base);
extern "C" void sub_821CA8B8(PPCContext& __restrict ctx, uint8_t* base);  // copy(actor, place, turn) -> the new actor

namespace giantsrecomp {
namespace {

bool SellerWanted() { return REXCVAR_GET(run_seller) && REXCVAR_GET(run_shop) && REXCVAR_GET(run_soul_gems); }

using script::NameIs;
using script::Readable;
using script::StackItem;

constexpr uint32_t kActor = 0x820D83B0;           // the actors' vtable
constexpr uint32_t kActorReference = 0x820DF7C0;  // the vtable of a script's reference to an actor, its target at +0x1C
constexpr uint32_t kName = 0x08, kPutPlace = 0x24, kPlace = 0x3C, kState = 0x54, kScene = 0x9C, kActorSize = 0xA0;
constexpr uint32_t kTurn = 0x10;           // of a place
constexpr uint32_t kReach = 0xD0;          // of an actor: how near a player has to come (sub_821E93F8), times the factor below
constexpr uint32_t kReachFactor = 0x820D0104;
constexpr uint32_t kNear = 1;              // up to this state a player is in reach. Out of it a copied actor is deleted by the
                                           // game (sub_821CAD98: leaving 0/1 with a list of copies at the original makes it 4), so
                                           // he is only made beside an Auric that is near, and again when somebody comes back
constexpr uint32_t kGone = 3;              // from this state on
constexpr uint32_t kTemplate = 5;          // never plays, only gets copied
constexpr uint32_t kNoValue = 0x82305CB0;  // the game's own `li r3,0; blr`

// The scripts' references to the Skylanders on the field: in the data that is loaded once at the start. Read only.
script::Named g_skylander[] = {{kActorReference, "Minion - Player 1"}, {kActorReference, "Minion - Player 2"}};
uint32_t g_frames_to_look = 0;  // until they are looked for again (frames, no clock: two linked copies do the same)

// How many ops the running script skips (sub_821E2438 and all the others add to it).
constexpr uint32_t kSkipOps = 0x82671E24;

// From Auric towards the player and to the side, so that he doesn't stand in front of the real one's counter.
constexpr float kTowards = 3.0f, kAside = 4.0f;
// On the ship, made from the template, which floats 22 above the deck: the free corner between the crates and the hatch, six
// steps from where the players arrive (kArrival), who he looks at. As in memory {x, y up, z}; the deck is as high in the first
// stage as in the fourth (landed on it at 23 11 and other spots in both, 2026-12-25).
constexpr std::array<float, 3> kDeck = {8.0f, -12.61f, 28.0f};
constexpr std::array<float, 2> kArrival = {11.4f, 23.2f};  // x, z

uint32_t g_model = 0;     // the Auric who plays near a player, as seen in the last frame's update
uint32_t g_template = 0;  // "Auric(Template)" in the open hub, the one the hub's own scripts copy; he is not drawn himself
uint32_t g_copy = 0;     // the seller
uint32_t g_name = 0;     // his name's address, to tell him from another actor in the same memory later
uint32_t g_place_of = 0;  // the template, when this frame's copy is made from it
bool g_watch = false;    // in the hub, with the setting on or the seller there
bool g_seen = false;     // his update has run
bool g_lost = false;     // the game took the last one away: the library has him made again
bool g_running = false;  // it runs now
uint32_t g_pressed_in = 0, g_pressed_by = 0;  // the last press: the variable `activator` it was put into and the Skylander
int g_press_checks = 0;                       // how often the seller's script has asked since then
uint32_t g_own_activator = 0;                 // the seller's own `activator`, known from his first press
bool g_active = false;                        // the last answer of his `status.activated > 0`
int g_rose = 0;                               // it turned to yes this many checks ago or less
constexpr int kTogether = 3;                  // checks within which `activated` and `activator` are one press

uint32_t Load(uint8_t* base, uint32_t at) { return rex::memory::load_and_swap<uint32_t>(base + at); }
void Store(uint8_t* base, uint32_t at, uint32_t v) { rex::memory::store_and_swap<uint32_t>(base + at, v); }
float LoadFloat(uint8_t* base, uint32_t at) { return rex::memory::load_and_swap<float>(base + at); }
void StoreFloat(uint8_t* base, uint32_t at, float v) { rex::memory::store_and_swap<float>(base + at, v); }

// An actor that plays.
bool Plays(uint8_t* base, uint32_t actor) {
  return Readable(base, actor, kActorSize) && Load(base, actor) == kActor && Load(base, actor + kState) < kGone;
}

// Whether the game would let a copy of `model` play now, with this Skylander: its own rule in sub_821E93F8.
bool InReach(uint8_t* base, uint32_t model, uint32_t skylander) {
  const float reach = LoadFloat(base, model + kReach) * LoadFloat(base, kReachFactor);
  if (!(reach > 0)) return LoadFloat(base, model + kReach + 4) == 0;  // no reach at all: always there
  float far = 0;
  for (uint32_t k = 0; k < 12; k += 4) {
    const float d = LoadFloat(base, model + kPlace + k) - LoadFloat(base, skylander + kPlace + k);
    far += d * d;
  }
  return far < reach * reach;
}

// A player's Skylander on the field, 0 for none.
uint32_t Skylander(uint8_t* base, size_t player) {
  if (!g_skylander[player].Valid(base)) return 0;
  const uint32_t actor = Load(base, g_skylander[player].at + 0x1C);
  return actor && Plays(base, actor) ? actor : 0;
}

// Calls into the game from a hook, on a frame below the caller's; every register and the floating-point mode are as before
// afterwards.
class GuestCall {
 public:
  GuestCall(PPCContext& ctx) : ctx_(ctx), saved_(ctx) { ctx_.r1.u64 = saved_.r1.u64 - 512; }
  ~GuestCall() {
    ctx_ = saved_;
    ctx_.fpscr.restoreGuestBits(saved_.fpscr.csr);
  }
  GuestCall(const GuestCall&) = delete;
  GuestCall& operator=(const GuestCall&) = delete;
  uint32_t scratch() const { return saved_.r1.u32 - 256; }  // 256 bytes

 private:
  PPCContext& ctx_;
  PPCContext saved_;
};

void MakeSeller(PPCContext& ctx, uint8_t* base, uint32_t model, uint32_t skylander) {
  const float x = LoadFloat(base, model + kPlace), y = LoadFloat(base, model + kPlace + 4),
              z = LoadFloat(base, model + kPlace + 8);
  float turn = LoadFloat(base, model + kPlace + kTurn);
  float dx = LoadFloat(base, skylander + kPlace) - x, dz = LoadFloat(base, skylander + kPlace + 8) - z;
  const float far = std::sqrt(dx * dx + dz * dz);
  if (!(far > 0.01f)) {
    dx = 1, dz = 0;
  } else {
    dx /= far, dz /= far;
  }
  const float towards = std::min(kTowards, far / 2);
  // The template is not where anybody could stand; beside an Auric who plays there is room to the side.
  const bool deck = model == g_place_of;
  const float at[3] = {deck ? kDeck[0] : x + dx * towards - dz * kAside, deck ? kDeck[1] : y,
                       deck ? kDeck[2] : z + dz * towards + dx * kAside};
  if (deck) turn = std::atan2(kArrival[0] - kDeck[0], kArrival[1] - kDeck[2]) * 57.29578f;
  uint32_t made;
  {
    GuestCall call(ctx);
    const uint32_t place = call.scratch(), facing = place + 0x20;
    for (uint32_t k = 0; k < 3; ++k) StoreFloat(base, place + 4 * k, at[k]);
    for (uint32_t k = 0; k < 0x20; k += 4) Store(base, facing + k, 0);
    Store(base, facing + 0x14, kNoValue);
    ctx.r3.u64 = model;
    ctx.r4.u64 = place;
    ctx.r5.u64 = facing;
    sub_821CA8B8(ctx, base);
    made = ctx.r3.u32;
  }
  if (!made || !Plays(base, made)) {
    REXLOG_WARN("Seller: the game made no copy of Auric");
    return;
  }
  for (const uint32_t which : {kPutPlace, kPlace}) StoreFloat(base, made + which + kTurn, turn);
  Store(base, made + kScene, Load(base, model + kScene));
  g_copy = made;
  g_name = Load(base, made + kName);
  g_seen = g_lost = false;
  g_own_activator = g_pressed_in = 0;  // a new one has a structure of his own
  g_active = false;
  g_rose = 0;
  REXLOG_INFO("Seller: placed at {:.2f} {:.2f} {:.2f} (Auric at {:.2f} {:.2f} {:.2f}, turn {:.0f})", at[0], at[1], at[2], x, y,
              z, turn);
}

// Whether the op's path at `path_field` has exactly these names. The answer is kept per op, with its path's pointer to tell
// another level's op at the same address from it (reading the names in every frame is too slow, health_hook.cpp).
template <size_t N>
bool PathIs(uint8_t* base, uint32_t op, const std::array<const char*, N>& names) {
  struct Seen {
    uint32_t path;
    bool fits;
  };
  static std::unordered_map<uint32_t, Seen> seen;  // one per number of names, and there is one path of each
  const uint32_t field = op + 0x1C, path = Load(base, field);
  if (const auto it = seen.find(op); it != seen.end() && it->second.path == path) return it->second.fits;
  bool fits = path && Readable(base, path, 0x18) && Load(base, path + 8) == N;
  for (size_t k = 0; fits && k < N; ++k) {
    const uint32_t item = StackItem(base, field, int(k));
    fits = item && NameIs(base, item + 0x1C, names[k]);
  }
  if (seen.size() > 65536) seen.clear();
  seen[op] = {path, fits};
  return fits;
}

// True when his script is to go on: the game's own menu opens.
bool TalkedTo(uint8_t* base, uint32_t player) {
  const auto answer = skylanders::run::SellerTalkedTo(player);
  if (!answer.open) return false;
  if (StoreOpens(base, g_copy, player, answer.visit)) return true;
  skylanders::run::OpenShopPage(player, answer.visit);
  return false;
}

// The seller's script asks whether his button was pressed; `yes`: the game's own answer. True when it is to go on as after a press.
bool Asked(uint8_t* base, bool yes) {
  if (yes && !g_active) g_rose = kTogether;
  g_active = yes;
  const bool rose = g_rose > 0;
  if (g_rose > 0) --g_rose;
  if (!g_pressed_in) return false;
  if (rose && g_own_activator != g_pressed_in) {
    g_own_activator = g_pressed_in;
    REXLOG_INFO("Seller: his own button is known ({:08X})", g_own_activator);
  }
  if (g_pressed_in != g_own_activator) {
    if (++g_press_checks < kTogether) return false;
    REXLOG_INFO("Seller: a press on another character ({:08X}, the seller's is {:08X})", g_pressed_in, g_own_activator);
    g_pressed_in = 0;
    return false;
  }
  const uint32_t by = g_pressed_by;
  g_pressed_in = 0;
  g_rose = 0;
  for (uint32_t player = 0; player < std::size(g_skylander); ++player) {
    if (by && by == Skylander(base, player)) return TalkedTo(base, player);
  }
  REXLOG_WARN("Seller: talked to by {:08X}, which is no player's Skylander", by);
  return false;
}

}  // namespace

void SellerFrame(PPCContext& ctx, uint8_t* base, const std::string& level, bool idle) {
  const uint32_t near_one = g_model;
  g_model = 0;
  static std::string hub;
  if (level != hub) {  // another stage of the hub has its own
    hub = level;
    g_template = 0;
  }
  // Noted while the level loads and kept (NoteTemplate), so looked at again before each use.
  if (g_template && !(Readable(base, g_template, kActorSize) && Load(base, g_template) == kActor &&
                      Load(base, g_template + kState) == kTemplate && NameIs(base, g_template + kName, "Auric(Template)"))) {
    REXLOG_INFO("Seller: the hub's place for Auric is gone");
    g_template = 0;
  }
  const uint32_t hub_one = g_template;
  if (!level.starts_with("Level_Hub_")) {
    g_watch = g_lost = false;
    g_copy = g_pressed_in = 0;
    StoreFrame(base, false);
    skylanders::run::SellerFrame({});
    return;
  }
  if (g_copy && (!Plays(base, g_copy) || Load(base, g_copy + kName) != g_name)) {
    // The players went out of his reach (kNear).
    REXLOG_INFO("Seller: the game took the character away ({})",
                Plays(base, g_copy) ? "another one is in his memory" : "he no longer plays");
    g_copy = 0;
    g_lost = true;
  }
  g_watch = g_copy || SellerWanted();
  if (!g_watch) return;
  if (g_frames_to_look) {
    --g_frames_to_look;
  } else if (!g_skylander[0].Valid(base) || !g_skylander[1].Valid(base)) {
    g_frames_to_look = 600;
    if (script::FindNamed(base, g_skylander)) {
      REXLOG_INFO("Seller: the players' Skylanders are told at {:08X} and {:08X}", g_skylander[0].at, g_skylander[1].at);
    }
  }
  StoreFrame(base, true);
  skylanders::run::SellerSight sight;
  const uint32_t first = Skylander(base, 0);
  sight.in_hub = true;
  // The game's own state only, no clock of the PC's: two linked copies make him in the same frame.
  g_place_of = hub_one && first && InReach(base, hub_one, first) ? hub_one : 0;
  const uint32_t model = g_place_of ? g_place_of : near_one && Plays(base, near_one) ? near_one : 0;
  sight.calm = idle && first && model;
  sight.there = g_copy && g_seen;
  sight.gone = g_lost;
  sight.may_open = idle;  // the press itself only gets through without another talk and without a menu
  sight.players = (first ? 1u : 0u) | (Skylander(base, 1) ? 2u : 0u) | StoreVisitor();
  if (skylanders::run::SellerFrame(sight).make && sight.calm) {
    LoadSoulGemPictures();  // for the shop page, before anybody can open it
    MakeSeller(ctx, base, model, first);
  }
}

bool SellerActor(uint8_t* base, uint32_t actor) {
  if (!g_watch || !actor) return false;
  if (actor == g_copy) {
    g_seen = g_running = true;
    return true;
  }
  const uint32_t state = Load(base, actor + kState);
  if (g_copy || (g_model && g_template) || Load(base, actor) != kActor || state == kGone || state == kGone + 1) return false;
  // "Auric(Template)" for one the hub's scripts made, "Auric_store" and "Auric- Store" where the level holds him.
  const uint32_t name = Load(base, actor + kName);
  for (const char* auric : {"Auric(Template)", "Auric_store", "Auric- Store", "Auric"}) {
    // The first letters without asking whether they are readable: the actor plays, and there are hundreds of them.
    if (!name || rex::memory::load_and_swap<uint32_t>(base + (name & ~1u)) != 0x41757269u) break;  // "Auri"
    if (NameIs(base, actor + kName, auric)) {
      if (state == kTemplate) {
        g_template = actor;
      } else if (state <= kNear) {
        g_model = actor;
      }
      break;
    }
  }
  return false;
}

void SellerActorDone() { g_running = false; }

namespace {
// The one the hub's scripts copy never plays and so gets no update (SellerActor); the game only asks for his state, once while
// the level loads.
void NoteTemplate(uint8_t* base, uint32_t actor) {
  const uint32_t name = Load(base, actor + kName);
  if (!name || rex::memory::load_and_swap<uint32_t>(base + (name & ~1u)) != 0x41757269u) return;  // "Auri"
  const uint32_t state = Load(base, actor + kState);
  if (Load(base, actor) != kActor || state != kTemplate || !NameIs(base, actor + kName, "Auric(Template)")) return;
  g_template = actor;
  static uint32_t told = ~0u;
  if (told != state) {
    told = state;
    REXLOG_INFO("Seller: the hub's place for Auric is there (state {}, reach {:.1f} {:.1f})", state, LoadFloat(base, actor + kReach),
                LoadFloat(base, actor + kReach + 4));
  }
}
}  // namespace

void SellerReference(uint8_t* base, uint32_t where, uint32_t source, uint32_t op) {
  static constexpr std::array<const char*, 3> kActivator = {"dialogue scratch", "status data", "activator"};
  if (!g_copy || !source || !PathIs(base, op, kActivator)) return;
  g_pressed_in = where;
  g_pressed_by = source;
  g_press_checks = 0;
}

}  // namespace giantsrecomp

// The state an actor is to have (r3 the actor, r4 the state): the actors' loop (sub_821E93F8) calls it for everybody of the scene in
// every frame, right before the update of those who play, and the level's start (sub_821E8AD8) once for everybody.
REX_HOOK_RAW(sub_821CAD98) {
  if (giantsrecomp::g_watch && !giantsrecomp::g_template && ctx.r3.u32) giantsrecomp::NoteTemplate(base, ctx.r3.u32);
  if (giantsrecomp::g_watch && ctx.r3.u32) giantsrecomp::StoreActor(base, ctx.r3.u32);
  __imp__sub_821CAD98(ctx, base);
}

// The scripts' check of a value (r3 the op: +0x1C the path, +0x20 the comparison, 4 is >, +0x1A how many ops a no skips).
REX_HOOK_RAW(sub_821E2438) {
  using namespace giantsrecomp;
  static constexpr std::array<const char*, 2> kActivated = {"status", "activated"};
  const uint32_t op = ctx.r3.u32;
  const uint32_t before = Load(base, kSkipOps);
  if (!g_running || Load(base, op + 0x20) != 4 || !PathIs(base, op, kActivated)) {
    __imp__sub_821E2438(ctx, base);
    StoreChecked(ctx, base, op, before);
    return;
  }
  __imp__sub_821E2438(ctx, base);
  const bool goes_on = Asked(base, Load(base, kSkipOps) == before);  // the game's no is that it skips the ops of a yes
  Store(base, kSkipOps, goes_on ? before : before + rex::memory::load_and_swap<uint16_t>(base + op + 0x1A));
}
