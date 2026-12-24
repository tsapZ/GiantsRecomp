// A third player, first step (experimental, off by default: extra_players). Giants keeps its players in a script list, not
// in tables two wide as Spyro's Adventure does, and most of its scripts walk that list. So the list gets a third entry and
// the game's own scripts do the rest: a third pad's A joins, and the third Skylander is spawned by "Portal - Enter Object".
//
// What works like that, and what does not yet: player 3 has an entry and a pad of his own, but no figure of his own. The
// game keeps two characters loaded (the count at 0x820C4970), so he plays a copy of player 1's. Known gaps: his health
// panel lies over player 1's, the camera and the leash follow players 1 and 2 only, he cannot leave, and player 1's figure
// must not be swapped while he plays (his copy is made from what that figure loaded). His Skylander gets no targeting set
// either ("Activate/Deactivate Minion" hands those out for the first and second controller only). Not run yet.
//
// How the scripts work here (Alchemy script objects; read 2026-12-24 in the recompiled code and Level_214 snapshots):
//  - An op has its left side's path at +0x1C and its right side at +0x20 or +0x24. A path or list has its count at +8 and
//    its items at +0x14 (script_objects.h). Every op's execute is slot 27 of its vtable, r3 = the op.
//  - A struct (vtable 820E1038) has its list of fields at +0x18, a field its name at +8 (bit 0 is a tag). A number (820DF500)
//    has its value at +0x20, a reference (820DF750) and an actor reference (820DF7C0) their object at +0x1C.
//  - The objects' own addresses change from level to level: they are found by name, from the op that is running.
//
// The parts:
//  1. The entry. Twice a frame the players' update walks the list with a loop of a fixed two ("loop value (2)", then "set
//     player data scratch to player data"). At that op the list is found; one with exactly the game's two entries grows to
//     three with the game's own count setter, and the loop runs three times. The game then offers the third entry the join
//     it offers player 2: any pad that belongs to nobody, its A button.
//  2. "Player 2" is written as "the last entry" in the leash, camera and XP scripts: last answers the second entry.
//     Only while player 3's own Skylander is made does it mean the third, told by the controller handed to the macro.
//  3. The portal's own scripts count players against figures and know two: they see two playing entries.
//  4. The copy: the portal looks for loaded objects that wait to enter. There, player 1's is copied into one more entry
//     that belongs to player 3; once he is on the field the entry is taken out of the list again, as "Portal - Exit Object"
//     takes every owner but player 1 for player 2 and would remove the wrong Skylander.
//
// All of it runs on the scripts' one thread. With the setting off every hook goes straight to the game's function.

#include <chrono>
#include <cstdint>
#include <string>
#include <string_view>

#include <rex/cvar.h>
#include <rex/hook.h>
#include <rex/logging.h>
#include <rex/memory.h>
#include <rex/memory/utils.h>
#include <rex/ppc/context.h>
#include <rex/system/kernel_state.h>

REXCVAR_DEFINE_BOOL(extra_players, false, "Gameplay",
                    "Experimental, not finished: with two players in, a third controller's A joins as player 3, with a copy "
                    "of player 1's Skylander");

// The value loop's execute (vtable 820E1538 slot 27): sets the turns (+0x24) from its expression and the turn (+0x1C) to 0.
// The end of each turn, sub_821E25C0, counts +0x1C up and leaves the loop when it equals +0x24.
extern "C" void __imp__sub_821E2530(PPCContext& __restrict ctx, uint8_t* base);
// A list's "last" (the accessor at BFBE95F0): r3 = the list, r4 = where the item goes. sub_821D4890 is "first".
extern "C" void __imp__sub_821D4938(PPCContext& __restrict ctx, uint8_t* base);
// Execute of "find subset" (820E14C0), "check reference" (820DF910), "set reference" (820DF988), "increase" (820E12E0).
extern "C" void __imp__sub_821E2720(PPCContext& __restrict ctx, uint8_t* base);
extern "C" void __imp__sub_821D7948(PPCContext& __restrict ctx, uint8_t* base);
extern "C" void __imp__sub_821D8408(PPCContext& __restrict ctx, uint8_t* base);
extern "C" void __imp__sub_821E1208(PPCContext& __restrict ctx, uint8_t* base);
// The path resolver (out, path, items left off at the end, 0): every op calls it for its own paths; returns 0 when a part
// of the path is missing, else the object is at *out. The "change membership" op gets its list with exactly this call.
extern "C" void sub_821DFB08(PPCContext& __restrict ctx, uint8_t* base);
// The setter of a list's count (list, &count): makes the missing items from the list's own definition (+0x18), each with
// fields of its own (sub_821DC2C8 builds them one by one), so nothing is shared with the entries that are there.
extern "C" void sub_821D4580(PPCContext& __restrict ctx, uint8_t* base);
// The list's resize (list, count): a smaller count releases the items behind it.
extern "C" void sub_82259330(PPCContext& __restrict ctx, uint8_t* base);
// Assign to a counted pointer (&pointer, object): takes a reference to the new object, releases the old.
extern "C" void sub_82187250(PPCContext& __restrict ctx, uint8_t* base);

namespace {

using GuestFunction = void (*)(PPCContext& __restrict, uint8_t*);

constexpr uint32_t kStruct = 0x820E1038, kNumber = 0x820DF500, kReference = 0x820DF750, kActorReference = 0x820DF7C0;
constexpr uint32_t kList = 0x820DF480;        // ScriptSetList
constexpr uint32_t kSetReference = 0x820DF988;
constexpr uint32_t kFindVariable = 0x820DFB68;  // its name at +0x24
constexpr uint32_t kLoopValue = 0x820E1538;
constexpr uint32_t kLoopValueSize = 0x28;  // the class' registered size (sub_821B1B70)
// Where "check reference" leaves the object its left side was (its class' static _cachedObj; stw r10,7944 in sub_821D7948).
constexpr uint32_t kCheckedObject = 0x82671F08;

// Read once: switched in a running game, a third entry would stay behind without the hooks that look after it.
bool On() {
  static const bool on = REXCVAR_GET(extra_players);
  return on;
}

uint32_t g_players = 0;           // the players' list with three entries, as seen by the last loop; 0 = none
uint32_t g_loop = 0;              // the players' loop that ran last
uint32_t g_third_controller = 0;  // player 3's controller object while he plays, else 0
bool g_third_enters = false;      // the macro that runs was handed player 3's controller
bool g_last_is_third = false;     // for the one op that runs now
uint32_t g_refused_list = 0;      // a list that would not grow, not tried again
uint32_t g_copy = 0;              // player 3's loaded object while it is in the portal's list
uint32_t g_scratch = 0;           // 16 guest bytes to hand values over in

uint32_t Word(uint8_t* base, uint32_t address) { return rex::memory::load_and_swap<uint32_t>(base + address); }
void SetWord(uint8_t* base, uint32_t address, uint32_t value) { rex::memory::store_and_swap<uint32_t>(base + address, value); }
// Where the game's heaps and script objects lie; anything else is no object.
bool Object(uint32_t v) { return v >= 0x40000000 && v < 0xC0000000 && !(v & 3); }
bool Is(uint8_t* base, uint32_t object, uint32_t vtable) { return Object(object) && Word(base, object) == vtable; }

// Whether the name pointer at `address` points to exactly `text`.
bool Named(uint8_t* base, uint32_t address, std::string_view text) {
  const uint32_t name = Word(base, address) & ~1u;
  if (name < 0x40000000 || name >= 0xC0000000) return false;
  for (size_t i = 0; i <= text.size(); ++i) {
    if (char(base[name + uint32_t(i)]) != (i < text.size() ? text[i] : '\0')) return false;
  }
  return true;
}

uint32_t Count(uint8_t* base, uint32_t list) { return Object(list) ? Word(base, list + 8) : 0; }

// Item `index` of a path or list, or 0.
uint32_t Item(uint8_t* base, uint32_t list, uint32_t index) {
  const uint32_t count = Count(base, list);
  if (index >= count || count > 1024) return 0;
  const uint32_t items = Word(base, list + 0x14);
  const uint32_t item = Object(items) ? Word(base, items + 4 * index) : 0;
  return Object(item) ? item : 0;
}

// Whether a path is `first`, one item long: a script's own variable or a macro's parameter (name at +0x1C).
bool PathIs(uint8_t* base, uint32_t path, std::string_view first) {
  const uint32_t item = Count(base, path) == 1 ? Item(base, path, 0) : 0;
  return item && Named(base, item + 0x1C, first);
}

// Whether a path is "portal data ref.<list>.<any entry>.<field>": how the portal's scripts (PortalManager.ai) look for the
// entries of a list with some value; the entry itself is an empty item.
bool PortalPathIs(uint8_t* base, uint32_t path, std::string_view list, std::string_view field) {
  if (Count(base, path) != 4 || Item(base, path, 2)) return false;
  const uint32_t a = Item(base, path, 0), b = Item(base, path, 1), c = Item(base, path, 3);
  return a && b && c && Named(base, b + 0x1C, list) && Named(base, c + 0x1C, field) &&
         Named(base, a + 0x1C, "portal data ref");
}

// A list of structs of that definition (the definition at +0x18, its name at +8).
bool ListOf(uint8_t* base, uint32_t list, std::string_view definition) {
  if (!Is(base, list, kList)) return false;
  const uint32_t type = Word(base, list + 0x18);
  return Object(type) && Named(base, type + 8, definition);
}

// A struct's field by name, or 0.
uint32_t Field(uint8_t* base, uint32_t structure, std::string_view name) {
  if (!Is(base, structure, kStruct)) return 0;
  const uint32_t fields = Word(base, structure + 0x18);
  const uint32_t count = Count(base, fields);
  if (count > 400) return 0;
  for (uint32_t i = 0; i < count; ++i) {
    const uint32_t field = Item(base, fields, i);
    if (field && Named(base, field + 8, name)) return field;
  }
  return 0;
}

// A number field's value, -1 when there is no such field.
int32_t Number(uint8_t* base, uint32_t structure, std::string_view name) {
  const uint32_t field = Field(base, structure, name);
  return Is(base, field, kNumber) ? int32_t(Word(base, field + 0x20)) : -1;
}

bool SetNumber(uint8_t* base, uint32_t structure, std::string_view name, int32_t value) {
  const uint32_t field = Field(base, structure, name);
  if (!Is(base, field, kNumber)) return false;
  SetWord(base, field + 0x20, uint32_t(value));
  return true;
}

// What a reference field points at, or 0.
uint32_t Target(uint8_t* base, uint32_t structure, std::string_view name) {
  const uint32_t field = Field(base, structure, name);
  if (!Is(base, field, kReference) && !Is(base, field, kActorReference)) return 0;
  const uint32_t target = Word(base, field + 0x1C);
  return Object(target) ? target : 0;
}

// A call into the game from inside one of its functions: every register is as before afterwards.
uint32_t Call(GuestFunction function, PPCContext& ctx, uint8_t* base, uint32_t r3, uint32_t r4, uint32_t r5 = 0, uint32_t r6 = 0) {
  const PPCContext saved = ctx;
  ctx.r3.u64 = r3;
  ctx.r4.u64 = r4;
  ctx.r5.u64 = r5;
  ctx.r6.u64 = r6;
  function(ctx, base);
  const uint32_t result = ctx.r3.u32;
  ctx = saved;
  return result;
}

uint32_t Scratch() {
  if (!g_scratch) g_scratch = rex::system::kernel_state()->memory()->SystemHeapAlloc(16);
  return g_scratch;
}

// The list a path leads to, `left_off` items before its end, or 0.
uint32_t ListAt(PPCContext& ctx, uint8_t* base, uint32_t path, uint32_t left_off) {
  if (!Object(path) || !Scratch()) return 0;
  SetWord(base, g_scratch, 0);
  if (!Call(sub_821DFB08, ctx, base, g_scratch, path, left_off)) return 0;
  const uint32_t list = Word(base, g_scratch);
  return Is(base, list, kList) ? list : 0;
}

// Grows a list by one with the game's count setter; the new last item, or 0.
uint32_t Grow(PPCContext& ctx, uint8_t* base, uint32_t list) {
  const uint32_t count = Count(base, list);
  if (!Scratch()) return 0;
  SetWord(base, g_scratch, count + 1);
  Call(sub_821D4580, ctx, base, list, g_scratch);
  return Count(base, list) == count + 1 ? Item(base, list, count) : 0;
}

// ---- 1. The third entry -----------------------------------------------------------------------------------------------

// Whether the op is the players' loop: the op behind it (the script's ops lie one after the other, in both loops, as the
// level file has them; anything else there is no such loop) sets "player data scratch" to an entry of "player data".
bool PlayersLoop(uint8_t* base, uint32_t op, uint32_t& next) {
  next = op + kLoopValueSize;
  return Object(op) && Word(base, next) == kSetReference && PathIs(base, Word(base, next + 0x1C), "player data scratch") &&
         PathIs(base, Word(base, next + 0x20), "player data");
}

// Whether the list has a third entry; gives it one when it is the game's list as it loads: two entries, players 0 and 1.
// The new entry is what an absent player 2 is: not playing, no Skylander. Its controller is empty until he joins:
// "System - TRG - Specify Player Controller" hands him the pad that pressed, and does nothing more for a player number
// that is neither 0 nor 1.
bool ThirdEntry(PPCContext& ctx, uint8_t* base, uint32_t list) {
  if (!ListOf(base, list, "Player Joined Data")) return false;
  const uint32_t count = Count(base, list);
  if (count == 3) return Number(base, Item(base, list, 2), "player") == 2;
  if (count != 2 || list == g_refused_list) return false;
  if (Number(base, Item(base, list, 0), "player") != 0 || Number(base, Item(base, list, 1), "player") != 1) return false;
  const uint32_t entry = Grow(ctx, base, list);
  if (entry && SetNumber(base, entry, "player", 2) && SetNumber(base, entry, "playing", 0)) {
    REXLOG_INFO("Extra players: the players' list {:08X} has a third entry, {:08X}", list, entry);
    return true;
  }
  if (Count(base, list) == 3) Call(sub_82259330, ctx, base, list, 2);
  g_refused_list = list;
  REXLOG_WARN("Extra players: the players' list {:08X} did not take a third entry", list);
  return false;
}

// The list in the log: a line when who plays with what changes, and where all three are every two seconds.
void LogPlayers(uint8_t* base) {
  using Clock = std::chrono::steady_clock;
  static std::string told;
  static Clock::time_point placed;
  std::string state, places;
  bool all = true;
  for (uint32_t i = 0; i < 3; ++i) {
    const uint32_t entry = Item(base, g_players, i);
    const uint32_t actor = Target(base, entry, "minion");
    state += fmt::format("{}{}: playing {} controller {:08X} actor {:08X} loaded {:08X}", i ? "; " : "", i + 1,
                         Number(base, entry, "playing"), Target(base, entry, "controller"), actor,
                         Target(base, entry, "loaded data"));
    all = all && actor;
    if (!actor) continue;
    // An actor's place is at +0x3C, y up (player_place_hook.cpp).
    float at[3];
    for (uint32_t k = 0; k < 3; ++k) at[k] = rex::memory::load_and_swap<float>(base + actor + 0x3C + 4 * k);
    places += fmt::format("{}{} at {:.2f} {:.2f} {:.2f}", i ? "; " : "", i + 1, at[0], at[1], at[2]);
  }
  if (state != told) {
    told = state;
    REXLOG_INFO("Extra players: {}", state);
  }
  if (const auto now = Clock::now(); all && now - placed >= std::chrono::seconds(2)) {
    placed = now;
    REXLOG_INFO("Extra players: {}", places);
  }
}

// ---- 4. Player 3's Skylander: a copy of player 1's --------------------------------------------------------------------

// Called when the portal's scripts look for loaded objects that changed ("In Game - Logic - 0 - Need to Enter Object": they
// then run "Portal - Enter Object" for each with an object info and without "no entry", and clear "changed").
void OfferCopy(PPCContext& ctx, uint8_t* base, uint32_t op) {
  const uint32_t first = Item(base, g_players, 0), third = Item(base, g_players, 2);
  if (!g_third_controller && !g_copy) return;
  const uint32_t objects = ListAt(ctx, base, Word(base, op + 0x1C), Word(base, op + 0x28));
  if (!ListOf(base, objects, "Portal Loaded Data")) return;
  const uint32_t count = Count(base, objects);
  if (g_copy && (count != 4 || Item(base, objects, 3) != g_copy)) g_copy = 0;  // another level's list
  if (g_copy) {
    // On the field: out of the portal's list. Player 3's "loaded data" keeps the struct.
    if (Number(base, g_copy, "entered") != 1 || Number(base, g_copy, "changed") != 0) return;
    Call(sub_82259330, ctx, base, objects, 3);
    REXLOG_INFO("Extra players: player 3's copy {:08X} has entered", g_copy);
    g_copy = 0;
    return;
  }
  if (count != 3 || Target(base, third, "loaded data") || Target(base, third, "minion")) return;
  const uint32_t source = Target(base, first, "loaded data");
  if (!source || !Target(base, first, "minion") || !Target(base, source, "object info") ||
      Number(base, source, "entered") != 1 || Number(base, source, "changed") != 0) {
    return;  // player 1 is not on the field
  }
  const uint32_t copy = Grow(ctx, base, objects);
  if (!copy) return;
  // The object info has the actor to clone ("spawned object", not player 1's own actor) and the Skylander's data, the tag
  // data the figure's: both players play the same figure.
  bool good = true;
  for (const std::string_view name : {"object info", "tag data", "load string base", "load stream base", "load stream"}) {
    const uint32_t field = Field(base, copy, name);
    good = good && Is(base, field, kReference);
    if (good) Call(sub_82187250, ctx, base, field + 0x1C, Target(base, source, name));
  }
  for (const std::string_view name : {"load slot", "load state"}) {
    good = good && SetNumber(base, copy, name, Number(base, source, name));
  }
  // "owner" is the index into the players' list; "changed" last, it starts the entry.
  good = good && SetNumber(base, copy, "owner", 2) && SetNumber(base, copy, "no entry", 0) &&
         SetNumber(base, copy, "entered", 0) && SetNumber(base, copy, "changed", 1);
  if (!good) {
    Call(sub_82259330, ctx, base, objects, 3);
    g_players = g_third_controller = 0;
    REXLOG_WARN("Extra players: player 1's loaded object {:08X} could not be copied", source);
    return;
  }
  g_copy = copy;
  REXLOG_INFO("Extra players: player 3 gets a copy {:08X} of player 1's loaded object {:08X}", copy, source);
}

}  // namespace

REX_HOOK_RAW(sub_821E2530) {
  uint32_t next = 0;
  const uint32_t op = ctx.r3.u32;
  if (!On() || !PlayersLoop(base, op, next)) return __imp__sub_821E2530(ctx, base);
  g_loop = op;
  g_third_enters = false;
  // Before the loop itself: what the path resolver leaves behind is what any op before this one would have left.
  const uint32_t list = ListAt(ctx, base, Word(base, next + 0x20), 0);
  g_players = ThirdEntry(ctx, base, list) ? list : 0;
  const uint32_t third = Item(base, g_players, 2);
  g_third_controller = Number(base, third, "playing") == 1 ? Target(base, third, "controller") : 0;
  static bool told = false;
  if (g_players) {
    LogPlayers(base);
  } else if (!told && !ListOf(base, list, "Player Joined Data")) {
    told = true;  // without this line a run could not tell "no list" from "nobody joined"
    REXLOG_WARN("Extra players: the players' loop {:08X} leads to {:08X}, which is not the players' list", op, list);
  }
  __imp__sub_821E2530(ctx, base);
  if (g_players && Word(base, op + 0x24) == 2) SetWord(base, op + 0x24, 3);
}

// "players playing" counts to 2 in the scripts' tests for co-op (== 2): it stays there when the third one joins, which
// happens in the loop's third turn ("Portal - Join/Unjoin Player" finds the number by its name and increases it).
REX_HOOK_RAW(sub_821E1208) {
  if (On() && g_players && Is(base, g_loop, kLoopValue) && Word(base, g_loop + 0x1C) == 2 && Word(base, g_loop + 0x24) == 3) {
    const uint32_t path = Word(base, ctx.r3.u32 + 0x1C);
    const uint32_t item = Count(base, path) == 1 ? Item(base, path, 0) : 0;
    if (Is(base, item, kFindVariable) && Named(base, item + 0x24, "players playing")) return;
  }
  __imp__sub_821E1208(ctx, base);
}

// ---- 2. "Last" is player 2 ----------------------------------------------------------------------------------------------

REX_HOOK_RAW(sub_821D4938) {
  const uint32_t list = ctx.r3.u32;
  if (!On() || !g_players || list != g_players || g_last_is_third || Count(base, list) != 3) {
    return __imp__sub_821D4938(ctx, base);
  }
  // The function reads items[count - 1] and asks that entry for itself; nothing in between looks at the list.
  SetWord(base, list + 8, 2);
  __imp__sub_821D4938(ctx, base);
  SetWord(base, list + 8, 3);
}

// "Game - Activate/Deactivate Minion" asks first whether its parameter "player", a controller, is player 1's, else it takes
// the last entry. So the answer to that check says whose Skylander is made or removed. It holds for the rest of the
// macro (no script runs in between) and ends with the players' next loop.
REX_HOOK_RAW(sub_821D7948) {
  if (!On() || !g_third_controller) return __imp__sub_821D7948(ctx, base);
  const uint32_t path = Word(base, ctx.r3.u32 + 0x1C);
  __imp__sub_821D7948(ctx, base);
  if (PathIs(base, path, "player")) g_third_enters = Word(base, kCheckedObject) == g_third_controller;
}

// That macro's two ways to the entry: "joined scratch" is set to it, and "return joined data.<last>.minion" gets the actor.
REX_HOOK_RAW(sub_821D8408) {
  if (!On() || !g_third_enters) return __imp__sub_821D8408(ctx, base);
  const uint32_t item = Item(base, Word(base, ctx.r3.u32 + 0x1C), 0);
  g_last_is_third = item && (Named(base, item + 0x1C, "joined scratch") || Named(base, item + 0x1C, "return joined data"));
  __imp__sub_821D8408(ctx, base);
  g_last_is_third = false;
}

// ---- 3. The portal sees two players -------------------------------------------------------------------------------------

REX_HOOK_RAW(sub_821E2720) {
  if (!On() || !g_players) return __imp__sub_821E2720(ctx, base);
  const uint32_t op = ctx.r3.u32, path = Word(base, op + 0x1C);
  if (PortalPathIs(base, path, "loaded objects", "changed")) OfferCopy(ctx, base, op);
  // One figure for each playing entry is what "Num Tags = Num Players", "Too Many Minions" and "P2 Need A Minion" ask for.
  // The subset is a list of its own, made while the op runs.
  const uint32_t players = g_players;
  if (!players || Count(base, players) != 3 || !PortalPathIs(base, path, "player joined data", "playing")) {
    return __imp__sub_821E2720(ctx, base);
  }
  SetWord(base, players + 8, 2);
  __imp__sub_821E2720(ctx, base);
  SetWord(base, players + 8, 3);
}
