// A third and a fourth player (experimental, off by default: extra_players, extra_players_four). Giants keeps its players in a script list, not
// in tables two wide as Spyro's Adventure does, and most of its scripts walk that list. So the list gets a third entry and
// the game's own scripts do the rest: a third pad's A joins, and the third Skylander is spawned by "Portal - Enter Object".
//
// What should work like that, and what does not yet: player 3 has an entry and a pad of his own. He comes in with a copy of
// player 1's Skylander and changes to his own once a third figure stands on the portal and is loaded (18.); it wears no hat.
// He comes along into the next level. Known gap:
// nobody can leave while three play ("Portal - Update Portal UI" asks for exactly two). First run 2026-12-24: he comes in
// and stands in the world. 8. and 9. were wrong there; with them the hub was right on 2026-12-25, but he stayed behind in the
// next two levels; 10. ran the same day.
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
//  2. "Player 2" is written as "the last entry" in the leash, camera and XP scripts: last answers the second entry, in the
//     players' list and in the copies of it that some scripts make. Only while player 3's own Skylander is made does it mean
//     the third, told by the controller handed to the macro.
//  3. The portal's own scripts count players against figures and know two: they see two playing entries.
//  4. The copy: the portal looks for loaded objects that wait to enter. There, player 1's is copied into one more entry
//     that belongs to player 3; once he is on the field the entry is taken out of the list again: the portal's scripts know
//     three things on a portal and would count a fourth.
//  5. His actor. The scripts keep the players' actors in two named references, "Minion - Player 1" and "Minion - Player 2",
//     and "Activate/Deactivate Minion" takes its player's old one off the field before it makes a new one. It knows player 1
//     and "else": for player 3 it would take player 2's Skylander. He gets a third value of that kind, here.
//  6. Leaving the field. "Portal - Exit Object" finds the entry by the object's owner (right for player 3), but takes actor
//     and controller of every owner but the first from player 2. For player 3 it gets his.
//  7. The level change. "Portal - Clean Up on Level Transition" lets every loaded object leave, "Game - Init Minions in
//     Level" lets every player with loaded data enter again. Player 3's object is not in that list (4.), would keep its
//     "entered" and so never enter: the clean-up's walk over the list sees it as a fourth.
//  8. His pad. "Minion - setup pre descriptions" (ops 53 to 56) and "Anim - Initialize Character Locomotions" (132 to 135) ask
//     whether the actor is player 1's and else take the second controller: player 3 walked with player 2's pad. When that was
//     asked about his actor, the second controller is his.
//  9. His place. Everybody is put at the first free direction around player 1 or the level's start, and characters do not
//     count as in the way: player 3 came in on player 2's head. His search starts on the other side.
// 10. Left behind. In a level nobody is made again as long as he stands somewhere: a level or a scene moves the actors of
//     players 1 and 2, and the leash ("Camera - Tether - Update") warps player 2 to player 1 when he is too far away, which
//     is an "Exit Object", a new place and an "Enter Object". Neither knows player 3. So when he is too far from player 1,
//     or should play and is not in the field, he comes in once more the way he joined (4.); "Activate/Deactivate Minion"
//     takes his old Skylander off the field before it makes the new one, as for a figure that is changed. The same when player 1
//     changes the figure he plays a copy of: the new character takes the old one's place in memory, his Skylander goes with it,
//     and as soon as player 1 is back on the field he comes in as a copy of the new one.
// 11. Fighting. Whom an attack can hit is in a targeting set, which "Activate/Deactivate Minion" gives to the first and the
//     second controller's Skylander only (ops 409 to 416). Player 3 takes player 2's: the same enemies, and op 418 takes him
//     off his own friends. Enemies need nothing: he is in their sets as every player (op 401 adds him).
// 12. The figure's record. Players 1 and 3 play one figure. Each Skylander has a health number of its own, but the players'
//     update stores each one's changes in the figure's record (its ops 409 to 411), from which the next Skylander of that figure
//     starts: it stays player 1's. A defeat asks for the figure to be taken off the portal, by the tag numbers in the loaded
//     object: player 3's object has a number that no figure has, so nobody has to take player 1's off. What he earns goes to
//     that figure as it is ("Award Experience": everybody but player 2 is the first; gold: by the entry's tag data).
// 13. Defeated. "Finalize Minion Defeat Sequence" takes the Skylander away and sets the entry's "respawning"; the game then waits
//     for another figure. Player 3 comes in again (10.) as long as player 1 stands.
// 14. The camera. It looks at the middle of a list of targets and goes back until the outermost is in the picture, for any
//     number of them; "Activate/Deactivate Minion" adds the first and the second controller's (ops 228 to 254). Player 3's is
//     added the same way, but under no player number: 1 and 2 are looked up as the first and the last player again and again.
//     "Calc - Get Center of Mass" takes the middle of the first and the last target when these two weigh the same, whatever is
//     between them: his weighs a little less and stands last, then all count.
// 15. His leash. Players 1 and 2 are held as ever, by each other only. Player 3 is held at player 1 with the camera control's
//     own distances, by the entry's "immobilize", which "Minion - Check for Minion Appropriate Ground" acts on (it measures
//     everybody but player 1 against player 1). When the others leave him behind, his camera target goes over to player 1, so
//     the picture gets no wider than for two, and a few seconds later he is fetched (10.).
// 16. His panel. Everything the game shows of a player hangs on the entry's "hud main container", which "Portal - Join/Unjoin
//     Player" puts into the lower left corner, and for player 2 into the lower right. Player 3's goes to the middle between them.
//     With player 4 all four stand in one row at the bottom, in the order 1, 3, 4, 2 and a little smaller, and the circle of the magic
//     item stands above the row.
// 17. Room for a figure of his own. The game makes two places for characters when it starts. With the setting on it makes four,
//     with player 4 five, and as many for hats.
// 18. A figure of his own. While players 1 and 2 have theirs on the portal, the first Skylander there that belongs to nobody is
//     player 3's, after three seconds and not while one of them has to change: a new figure of theirs may stand beside the old one for
//     a moment. The five scripts that count figures against two players do not see it; the save script does, it reads and
//     writes that toy as every other. It is loaded with the game's own queue: an entry in "load requests", which "Portal - Manage
//     Load Queue" works off, into character place 3, or 2 when he plays the one in 3: so he can change the figure as
//     well. The loaded character enters its own description into our loaded object, which then is what his copies are made
//     from (4.) instead of player 1's. Taken off the portal he plays on, with a message, and what he earned goes to the toy when it is
//     back: the game's own way after the portal was away, which allows less than 500 gold or experience.
//     The portal's scripts go on using character places 0 and 1: where they pick one, the others are left out of the list.
//     Player 4 the same way, with the next Skylander that belongs to nobody. The two share three places: the next figure loads into
//     the one that is free. Each one's record is his alone (ClaimFigures), so what he earns goes to his toy only.
// 19. Experience. The balls go to the first or the last player, whoever has less this session, and "Award Experience" gives them
//     to player 2's figure when that one's actor collected them, else to player 1's. With a figure of his own player 3 takes his
//     turn as "the last", and what his actor collects goes to his figure. As a copy he earns for player 1's figure.
// 20. Player 4 (extra_players_four). All of the above once more: what is remembered for player 3 stands in a struct (Extra), and there are
//     two of it. A script that is about one of them tells which: by the controller it was handed, by the actor or by the loaded object.
//     The players' list has room for four. The portal's has room for four too: its own three (two Skylanders and the item) and one
//     place that players 3 and 4 use one after the other, only until they are on the field. So the item's place stays the item's.
// 21. The rings on the ground. "Minion - Create Player Marker" makes a grey ring with a glow for every entry, and gives the first
//     entry's glow and number orange, the second's blue. Players 3 and 4 get the colours they have in Spyro's Adventure. No number: the
//     game has a model for a 1 and one for a 2 only.
//
// All of it runs on the scripts' one thread, 17. when the game starts, before there are scripts. With the setting off every hook goes straight to the game's function.

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <string>
#include <string_view>

#include <rex/chrono/clock.h>
#include <rex/cvar.h>
#include <rex/hook.h>
#include <rex/logging.h>
#include <rex/memory.h>
#include <rex/memory/utils.h>
#include <rex/ppc/context.h>
#include <rex/system/kernel_state.h>
#include <rex/system/xmemory.h>

#include "game/portal_prompt_watch.h"
#include "hooks/shop_store_hook.h"
#include "portal/player_ring.h"
#include "portal_rex/portal_menu.h"
#include "script_objects.h"

REXCVAR_DEFINE_BOOL(extra_players, false, "Gameplay",
                    "Experimental, not finished: with two players in, a third controller's A joins as player 3, with a copy "
                    "of player 1's Skylander until a third figure is on the portal");
REXCVAR_DEFINE_BOOL(extra_players_four, false, "Gameplay",
                    "Experimental, not finished, with extra_players: a fourth controller's A joins as player 4, with a copy of "
                    "player 1's Skylander until a fourth figure is on the portal");

// The value loop's execute (vtable 820E1538 slot 27): sets the turns (+0x24) from its expression and the turn (+0x1C) to 0.
// The end of each turn, sub_821E25C0, counts +0x1C up and leaves the loop when it equals +0x24.
extern "C" void __imp__sub_821E2530(PPCContext& __restrict ctx, uint8_t* base);
// A list's "last" (the accessor at BFBE95F0): r3 = the list, r4 = where the item goes. sub_821D4890 is "first".
extern "C" void __imp__sub_821D4938(PPCContext& __restrict ctx, uint8_t* base);
// Execute of "find subset" (820E14C0), "check reference" (820DF910), "set reference" (820DF988), "increase" (820E12E0).
extern "C" void __imp__sub_821E2720(PPCContext& __restrict ctx, uint8_t* base);
extern "C" void __imp__sub_821D8408(PPCContext& __restrict ctx, uint8_t* base);
extern "C" void __imp__sub_821E1208(PPCContext& __restrict ctx, uint8_t* base);
// Execute of "decrease" (820E1358 slot 27), the twin of sub_821E1208, and of "for each" (820DF408 slot 27): that one has its
// path at +0x20 and copies the list into one of its own (+0x2C, with a reference to each item) before the first turn.
extern "C" void __imp__sub_821E1348(PPCContext& __restrict ctx, uint8_t* base);
extern "C" void __imp__sub_821D5468(PPCContext& __restrict ctx, uint8_t* base);
// The path resolver (out, path, items left off at the end, 0): every op calls it for its own paths; returns 0 when a part
// of the path is missing, else the object is at *out. The "change membership" op gets its list with exactly this call.
extern "C" void sub_821DFB08(PPCContext& __restrict ctx, uint8_t* base);
// The setter of a list's count (list, &count): makes the missing items from the list's own definition (+0x18), each with
// fields of its own (sub_821DC2C8 builds them one by one), so nothing is shared with the entries that are there.
extern "C" void sub_821D4580(PPCContext& __restrict ctx, uint8_t* base);
// The list's resize (list, count): a smaller count releases the items behind it.
extern "C" void sub_82259330(PPCContext& __restrict ctx, uint8_t* base);
// Makes the table of the streams' kinds (&list, pool, 5) from the exe's records at 0x820C48A0: "permanent", "level", "character",
// "outfit", "item", "misc", each with its sizes and how many of it there are. Its one caller, sub_8217D860, then takes the memory
// of every place out of the game's two big pools, once, before the first level.
extern "C" void __imp__sub_8223DD20(PPCContext& __restrict ctx, uint8_t* base);
extern "C" void __imp__sub_8217D860(PPCContext& __restrict ctx, uint8_t* base);
// A vector's room (&vector, count), as sub_8223DD20 calls it for each kind.
extern "C" void sub_82276920(PPCContext& __restrict ctx, uint8_t* base);
// The memory manager's pool for a number (manager, number, -1 = as things stand).
extern "C" void sub_82266B18(PPCContext& __restrict ctx, uint8_t* base);
// A list's own ways to change, all keep the references counted: take out one item (list, index), add an object that is not in it yet
// (list, &object). "Change membership" (sub_821D5B00) ends in these two.
extern "C" void sub_822593D0(PPCContext& __restrict ctx, uint8_t* base);
extern "C" void sub_8225F5F0(PPCContext& __restrict ctx, uint8_t* base);
// Assign to a counted pointer (&pointer, object): takes a reference to the new object, releases the old.
extern "C" void sub_82187250(PPCContext& __restrict ctx, uint8_t* base);

namespace {

using GuestFunction = void (*)(PPCContext& __restrict, uint8_t*);

constexpr uint32_t kStruct = 0x820E1038, kNumber = 0x820DF500, kReference = 0x820DF750, kActorReference = 0x820DF7C0;
constexpr uint32_t kList = 0x820DF480;        // ScriptSetList
constexpr uint32_t kSet = 0x820DF2A8, kSetList = 0x18;  // ScriptSet, a named set of the scripts, and where its list is
constexpr uint32_t kSetReference = 0x820DF988;
constexpr uint32_t kNamedMacro = 0x820DFE40;    // OpDefineMacroSpecialization: a macro as the scripts' sets hold it
constexpr uint32_t kSetValue = 0x820E1178;      // its right side, an expression (kExpression) lying in the op, at +0x20
constexpr uint32_t kFindVariable = 0x820DFB68;  // its name at +0x24
constexpr uint32_t kFindSubset = 0x820E14C0;
constexpr uint32_t kCheckSize = 0x48;           // from a "check reference" to the op behind it (B81CF8E0, B81D1EA8)
// The scripts' position: a check that fails adds the ops to skip to it (lwz r11,7716 at the end of sub_821D7948).
constexpr uint32_t kScriptPosition = 0x82671E24;
constexpr uint32_t kFoundVariable = 0x38;       // in a find variable: what it found (its getter sub_821D6688: lwz r10,56(r3))
constexpr uint32_t kExpression = 0x820DD808;    // its left side's path at +8
constexpr uint32_t kLoopValueSize = 0x28;       // the class' registered size (sub_821B1B70)
// Where "check reference" leaves the object its left side was (its class' static _cachedObj; stw r10,7944 in sub_821D7948).
constexpr uint32_t kCheckedObject = 0x82671F08;
// Where the path resolver leaves the object that a reference at the path's end points to: sub_821D7948 reads it right after
// that call (lwz r10,6336) and keeps it in kCheckedObject.
constexpr uint32_t kResolvedObject = 0x826718C0;
// "Second controller" is an accessor whose getter (sub_821D2300) reads a static index into the game's list of controllers
// (lwz r11,4 behind 0x82656544; -1 = none). A controller has its own index at +0x134: the accessor's setter sub_821D2350
// stores that very word there, and in the Level_214 snapshot the four controllers have 0 to 3.
constexpr uint32_t kSecondControllerGetter = 0x821D2300, kSecondController = 0x82656548, kControllerIndex = 0x134;

// Read once: switched in a running game, a third entry would stay behind without the hooks that look after it.
bool On() {
  static const bool on = REXCVAR_GET(extra_players);
  return on;
}

// How many entries the players' list gets. Read once as well.
uint32_t Seats() {
  static const uint32_t seats = REXCVAR_GET(extra_players_four) ? 4 : 3;
  return seats;
}

uint32_t g_players = 0;           // the players' list with the extra entries, as seen by the last loop; 0 = none
enum class Aim { kNone, kReference, kNumber };

// An extra player: player 3 is the first, player 4 the second. Everything a hook remembers about one of them stands here, once for
// each; the hooks ask which of the two a script is about.
struct Extra {
  uint32_t index;           // of the entry in the players' list, which is also the "owner" of a loaded object
  uint32_t slots;           // where the counted pointers begin in g_scratch
  uint32_t controller = 0;  // the controller object while this one plays, else 0
  uint32_t pad = 0;         // the last one: "Unjoin" clears "playing" before the Skylander is taken off
  uint32_t held = 0;        // since which tick the leash holds this one, 0: it does not; moved on while its macro runs
  bool held_told = false;
  bool camera_away = false;   // the camera target follows player 1 for now
  bool plays_copy = false;    // what this one came in with last was made from player 1's figure, not from an own one
  bool copies_again = false;  // the figure that is played is not this one's any more: player 1's Skylander again
  uint32_t looked = 0;        // when OfferCopy last looked whether this one has to come in again
  uint32_t lost_at = 0;       // ForgetLostActor
  uint32_t fine = 0, tries = 0, told = 0;  // ComesAgain
  // 18. A figure of its own.
  uint32_t waits_since = 0;   // the loop at which the figure in kWaitingSlot was first seen
  uint32_t claimed_at = 0;    // the loop at which this one's figure became its own
  bool drop_load = false;     // the character that loads is of a figure that is not this one's any more
  int32_t known_serial = 0;   // the figure that was surely this one's and is off the portal, 0: none
  int32_t known_id = 0;
  int32_t failed_toy = 0;     // the serial number of a figure that could not be loaded, and how often: three times, then only when put on anew
  uint32_t failed_times = 0;
  bool portal_gone = false;   // it went together with player 1's and 2's: the portal itself was away
  bool others_there = false;  // players 1 and 2 had theirs on the portal when this one's was last seen there
  uint32_t load_from = 0;     // the loop at which the load that runs was asked for
  uint32_t load_busy = 0;     // the last loop at which the game loaded anything, or that one
  uint32_t played = 0;        // OwnFigures
  bool earned = false;        // EvenSum
  const char* wait_why = nullptr;  // TellLoadWaits
  uint32_t wait_from = 0;
  bool wait_told = false;
  uint32_t offered_at = 0;    // when this one last came in: until then the Skylander before stood in its old place (StartLoad)
  uint32_t on_at = 0, off_told_at = 0;  // TellFigureOff
  int Player() const { return int(index) + 1; }
};

// Guest bytes: values to hand over, the counted pointers of each extra player, then room for the items of a list (With).
constexpr uint32_t kValuesSize = 16, kSlotsSize = 32, kLentAt = kValuesSize + 2 * kSlotsSize, kLent = 8;
constexpr uint32_t kScratchSize = kLentAt + 4 * kLent;
constexpr uint32_t kActorSlot = 0;    // "Minion - Player 3" or 4: the actor from its spawn until it is taken off the field
constexpr uint32_t kObjectSlot = 4;   // the loaded object, also when "Unjoin" has cleared the entry's "loaded data"
constexpr uint32_t kTagSlot = 8;      // the figure's "Portal - Tag Data"; counted, or a new figure's could lie at the same address
constexpr uint32_t kFigureSlot = 12;  // the loaded object of that figure, complete: the copies are made from it
constexpr uint32_t kLoadingSlot = 16; // the same while it loads
constexpr uint32_t kFirstTagSlot = 20;   // the records of player 1's and 2's figures when this one's became its own
constexpr uint32_t kSecondTagSlot = 24;
constexpr uint32_t kWaitingSlot = 28;    // the record of a figure that may become this one's
uint32_t g_scratch = 0;

std::array<Extra, 2> g_extras{{{2, kValuesSize}, {3, kValuesSize + kSlotsSize}}};

// Which of the two the running script is about, null: neither. All of them end with the players' next loop.
Extra* g_enters = nullptr;   // the macro that runs was handed this one's controller
Extra* g_exits = nullptr;    // "Portal - Exit Object" runs for this one's object
Extra* g_asked = nullptr;    // the check "is this actor player 1's?" was about this one's when it was last asked
uint32_t g_asked_at = 0;     // that check
Extra* g_placed = nullptr;   // the scripts look for a place for this one
Extra* g_last = nullptr;     // "last" means this one, for the one op that runs now
Extra* g_shares = nullptr;   // takes a turn as the last in the macro that shares out experience
uint32_t g_shares_in = 0;    // that macro
Extra* g_awarded = nullptr;  // "Award Experience" runs for this one's actor
Extra* g_aims_for = nullptr;  // this one's camera target is being added
Aim g_aims = Aim::kNone;     // and what of player 2's there is still to be kept away
Extra* g_reconnects = nullptr;  // "Save - Attempt Reconnect Tag" has found this one's object and not linked it yet
uint32_t g_refused_list = 0;  // a list that would not grow, not tried again
uint32_t g_copy = 0;          // a loaded object of an extra player while it is in the portal's list; one at a time
Extra* g_copy_of = nullptr;   // whose
uint32_t g_copy_again = 0;    // how often it was offered again, see OfferAgain
uint32_t g_room = 0;                  // the game's places for characters, once it has made some for the extra players
uint32_t g_loops = 0;                 // the players' loops so far, two a frame
// The measure of time that stands still with the scripts: 120 a second, what the loops are at 60 frames. All waiting times compare with
// it, so they are the same at 30 and at 165 frames. Never 0, which means "not yet" in many places.
uint32_t g_ticks = 1;

// Moves g_ticks on with the game's clock, once a loop. A longer gap is a pause or a load, in which no script ran: it counts as 50 ms.
void MoveTicks() {
  static uint64_t last = 0;
  static uint32_t rest = 0;  // thousandths of a tick
  const uint64_t now = rex::chrono::Clock::QueryGuestUptimeMillis();
  const uint32_t gone = last && now > last ? uint32_t(std::min<uint64_t>(now - last, 50)) : 0;
  last = now;
  rest += gone * 120;
  g_ticks += rest / 1000;
  rest %= 1000;
}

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
bool PortalPathIs(uint8_t* base, uint32_t path, std::string_view list, std::string_view field,
                  std::string_view portal = "portal data ref") {
  if (Count(base, path) != 4 || Item(base, path, 2)) return false;
  const uint32_t a = Item(base, path, 0), b = Item(base, path, 1), c = Item(base, path, 3);
  return a && b && c && Named(base, b + 0x1C, list) && Named(base, c + 0x1C, field) &&
         Named(base, a + 0x1C, portal);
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

uint32_t Scratch(uint8_t* base) {
  if (!g_scratch) {
    g_scratch = rex::system::kernel_state()->memory()->SystemHeapAlloc(kScratchSize);
    // The counted assign releases what was there before: the slots have to start empty.
    for (uint32_t i = 0; g_scratch && i < kScratchSize; i += 4) SetWord(base, g_scratch + i, 0);
  }
  return g_scratch;
}

// The list a path leads to, `left_off` items before its end, or 0.
uint32_t ListAt(PPCContext& ctx, uint8_t* base, uint32_t path, uint32_t left_off) {
  if (!Object(path) || !Scratch(base)) return 0;
  SetWord(base, g_scratch, 0);
  if (!Call(sub_821DFB08, ctx, base, g_scratch, path, left_off)) return 0;
  const uint32_t list = Word(base, g_scratch);
  return Is(base, list, kList) ? list : 0;
}

// Grows a list by one with the game's count setter; the new last item, or 0.
uint32_t Grow(PPCContext& ctx, uint8_t* base, uint32_t list) {
  const uint32_t count = Count(base, list);
  if (!Scratch(base)) return 0;
  SetWord(base, g_scratch, count + 1);
  Call(sub_821D4580, ctx, base, list, g_scratch);
  return Count(base, list) == count + 1 ? Item(base, list, count) : 0;
}

// An extra player's actor, loaded object and the others (kActorSlot to kWaitingSlot), kept with the game's own counted assign: none can be
// freed while it stands here, as with the game's references.
uint32_t Kept(uint8_t* base, const Extra& p, uint32_t slot) { return g_scratch ? Word(base, g_scratch + p.slots + slot) : 0; }
void Keep(PPCContext& ctx, uint8_t* base, const Extra& p, uint32_t slot, uint32_t object) {
  if (Scratch(base)) Call(sub_82187250, ctx, base, g_scratch + p.slots + slot, object);
}

// The extra player for whom `is` holds, or null.
template <typename Is>
Extra* Which(Is is) {
  for (Extra& p : g_extras) {
    if (is(p)) return &p;
  }
  return nullptr;
}
bool AnyPlays() {
  return Which([](const Extra& p) { return p.controller != 0; }) != nullptr;
}
Extra* ByController(uint32_t controller) {
  return controller ? Which([&](const Extra& p) { return p.controller == controller; }) : nullptr;
}
Extra* ByEntry(uint8_t* base, uint32_t entry) {
  return entry ? Which([&](const Extra& p) { return Item(base, g_players, p.index) == entry; }) : nullptr;
}
// By what is kept of him: the actor (kActorSlot) or the loaded object (kObjectSlot).
Extra* ByKept(uint8_t* base, uint32_t slot, uint32_t object) {
  return object ? Which([&](const Extra& p) { return Kept(base, p, slot) == object; }) : nullptr;
}

// The named actor reference "Minion - Player 1" or "2" when that is the whole path, or 0. A global's name is at +8.
uint32_t PlayerActor(uint8_t* base, uint32_t path, std::string_view name) {
  const uint32_t item = Count(base, path) == 1 ? Item(base, path, 0) : 0;
  return Is(base, item, kActorReference) && Named(base, item + 8, name) ? item : 0;
}
uint32_t SecondActor(uint8_t* base, uint32_t path) { return PlayerActor(base, path, "Minion - Player 2"); }

// What a path to a reference points to. Asked right after the op that set it: the resolver writes only what every op sets
// anew for itself.
uint32_t ObjectAt(PPCContext& ctx, uint8_t* base, uint32_t path) {
  if (!Scratch(base)) return 0;
  SetWord(base, g_scratch, 0);
  return Call(sub_821DFB08, ctx, base, g_scratch, path) ? Word(base, kResolvedObject) : 0;
}

// Whether the path is "portal control data.<list>": the first is a global reference of that name to the portal's struct.
bool PortalControlPathIs(uint8_t* base, uint32_t path, std::string_view list) {
  if (Count(base, path) != 2) return false;
  const uint32_t a = Item(base, path, 0), b = Item(base, path, 1);
  return Is(base, a, kReference) && b && Named(base, b + 0x1C, list) && Named(base, a + 8, "portal control data");
}

// ---- The macro that runs, and lists with something left out ------------------------------------------------------------------

// A use-macro op (sub_821C4490) puts its macro here (lis -32149, addi -6780) and the one before into the macro's +0x34; the end of
// the macro (sub_821C4738) puts that one back. A macro's name is at +8. So any op's hook can ask in which macro the op stands.
constexpr uint32_t kRunningMacro = 0x826AE584, kMacroBefore = 0x34;

enum class Macro : uint8_t { kOther, kPicksPlace, kCountsFigures, kSharesExperience, kAwardsExperience, kReconnects, kAccolades, kClearsForFight, kUpdatesScreen };
struct MacroName {
  std::string_view name;
  Macro macro;
};
constexpr MacroName kMacros[] = {
    // Both take 1 minus the place of the first character that is loaded (ops 39 and 40; 6 to 19).
    {"Portal - Load Portal Object NEW", Macro::kPicksPlace},
    {"Portal - Load Replacement Character Stream", Macro::kPicksPlace},
    // The first four open the portal screen when there are more Skylanders than playing or loaded ones, or keep it open; the last
    // gives each figure that has no loaded object a free one, which would be the item's. Nothing else asks: "Tags need to be
    // loaded" compares the same list with what stands on the portal and has to see all.
    {"Portal Control - In Game - Logic - 0 - Condition - Extra Tags", Macro::kCountsFigures},
    {"Portal Control - Portal - Logic - 70 - Condition - Too Many Minions", Macro::kCountsFigures},
    {"Portal Control - Portal - Logic - 80 - Condition - Num Tags = Num Players", Macro::kCountsFigures},
    {"Portal Control - Portal - Logic - 90 - Condition - Unassigned Tag", Macro::kCountsFigures},
    {"Portal Control - Global - Action - Create Loaded Object", Macro::kCountsFigures},
    {"XP Balls - Distibute Evenly in Co-Op", Macro::kSharesExperience},  // the game's own spelling
    {"Game - Award Experience", Macro::kAwardsExperience},
    {"Save - Attempt Reconnect Tag", Macro::kReconnects},
    {"Minion - Accolades - Accolade Progress For All Players Playing", Macro::kAccolades},
    // Lets every entry of the players' list join (ops 5 to 17): one without a controller would play as a ghost.
    {"Portal Control - Portal - PVP - Action - Clear Portal", Macro::kClearsForFight},
    // Takes a player out who has no figure on the portal and presses the button, when exactly two play (op 58).
    {"Portal - Update Portal UI", Macro::kUpdatesScreen},
};

// Asked for some of the ops only. Each macro's name is compared once: kept by the macro's address and its name's, as a level's macros
// go and their memory is used again.
Macro RunningMacro(uint8_t* base) {
  struct Known {
    uint64_t key = 0;
    Macro macro = Macro::kOther;
  };
  static std::array<Known, 1024> seen;
  const uint32_t running = Word(base, kRunningMacro);
  if (!Object(running)) return Macro::kOther;
  const uint64_t key = uint64_t(running) << 32 | Word(base, running + 8);
  Known& known = seen[(running >> 2) % seen.size()];
  if (known.key == key) return known.macro;
  known = {key, Macro::kOther};
  for (const MacroName& each : kMacros) {
    if (Named(base, running + 8, each.name)) known.macro = each.macro;
  }
  return known.macro;
}

// While this stands, a list is without the items that `hide` picks: the others move up, the count goes down, and both are as before
// afterwards. For one op that only reads the list; what it takes out of it, it counts itself.
class Without {
 public:
  template <typename Hide>
  Without(uint8_t* base, uint32_t list, Hide hide) : base_(base), list_(list) {
    const uint32_t count = Count(base, list), items = count && count <= kMost ? Word(base, list + 0x14) : 0;
    if (!Object(items)) return;
    std::array<uint32_t, kMost> hidden;
    uint32_t kept = 0;
    for (uint32_t i = 0; i < count; ++i) {
      all_[i] = Word(base, items + 4 * i);
      if (Object(all_[i]) && hide(all_[i])) {
        hidden[i - kept] = all_[i];
      } else {
        SetWord(base, items + 4 * kept++, all_[i]);
      }
    }
    for (uint32_t i = kept; i < count; ++i) SetWord(base, items + 4 * i, hidden[i - kept]);
    SetWord(base, list + 8, kept);
    count_ = count;
  }
  ~Without() {
    if (!count_) return;
    const uint32_t items = Word(base_, list_ + 0x14);
    for (uint32_t i = 0; i < count_; ++i) SetWord(base_, items + 4 * i, all_[i]);
    SetWord(base_, list_ + 8, count_);
  }
  Without(const Without&) = delete;
  Without& operator=(const Without&) = delete;

 private:
  static constexpr uint32_t kMost = 64;
  uint8_t* base_;
  uint32_t list_, count_ = 0;
  std::array<uint32_t, kMost> all_;
};

// While this stands, a list has some more items at its end. They lie in an array of our own, so it does not matter how much room the list
// has. For one op that only reads the list and makes its own of it: "for each" (sub_821D5468, sub_821D3C78) and "find subset"
// (sub_821E2720) both take the count at +8 and the items behind +0x14, each item with a reference of its own.
class With {
 public:
  With(uint8_t* base, uint32_t list) : base_(base), list_(list), count_(Count(base, list)), items_(Word(base, list + 0x14)) {}
  bool Add(uint32_t item) {
    const uint32_t count = Count(base_, list_);
    if (!Object(items_) || !Scratch(base_) || count >= kLent) return false;
    for (uint32_t i = 0; i < count; ++i) SetWord(base_, g_scratch + kLentAt + 4 * i, Word(base_, Word(base_, list_ + 0x14) + 4 * i));
    SetWord(base_, g_scratch + kLentAt + 4 * count, item);
    SetWord(base_, list_ + 0x14, g_scratch + kLentAt);
    SetWord(base_, list_ + 8, count + 1);
    return true;
  }
  ~With() {
    SetWord(base_, list_ + 0x14, items_);
    SetWord(base_, list_ + 8, count_);
  }
  With(const With&) = delete;
  With& operator=(const With&) = delete;

 private:
  uint8_t* base_;
  uint32_t list_, count_, items_;
};

// A set's list, or 0.
uint32_t SetList(uint8_t* base, uint32_t set) {
  const uint32_t list = Is(base, set, kSet) ? Word(base, set + kSetList) : 0;
  return Is(base, list, kList) ? list : 0;
}

// The list <set> of the global struct <name>, when a path starts with these two, or 0.
uint32_t StartsAt(uint8_t* base, uint32_t path, std::string_view name, std::string_view set) {
  if (Count(base, path) < 2) return 0;
  const uint32_t a = Item(base, path, 0), b = Item(base, path, 1);
  if (!Is(base, a, kStruct) || !b || !Named(base, b + 0x1C, set) || !Named(base, a + 8, name)) return 0;
  return SetList(base, Field(base, a, set));
}

// ---- The camera control -----------------------------------------------------------------------------------------------

// The scripts' global variables that are not reached from the players' list, found by class and name. Their addresses hold for
// one language only: 0xB817CE7C, 0xB81ACF24 and 0xB81A3810 in five German memory pictures, not in the English run of
// 2026-12-26 (its loaded objects lay 0x1800 lower). Each class and name is there once in all five pictures. They are always
// loaded data, so one look is enough; each use checks class and name again and looks anew, at most every ten seconds.
struct Global {
  uint32_t vtable;
  const char* name;
  uint32_t at = 0;
};
Global g_camera_control{kReference, "camera control data"};
Global g_minions{kSet, "Minions"};
Global g_cutscene{kNumber, "Cutscene State"};
// For 18., looked for the same way on 2026-12-26: once each in the five pictures.
Global g_portal_control{kReference, "portal control data"};
Global g_save_control{kStruct, "portal save control"};
Global g_streams{kStruct, "Level Stream Tracking"};
Global g_updates{kStruct, "System Update Controls"};
Global g_load_queue{kNamedMacro, "Portal - Manage Load Queue"};

bool IsGlobal(uint8_t* base, uint32_t at, const Global& global) {
  return Word(base, at) == global.vtable && giantsrecomp::script::NameIs(base, at + 8, global.name);
}

// The physical memory around the scripts (0xB6EF56AC to 0xB87xxxxx in every run), 64 MB, only pages the game has.
void FindGlobals(uint8_t* base) {
  constexpr uint32_t kStart = 0xB6000000, kEnd = 0xBA000000, kStep = 0x10000;
  const auto begin = std::chrono::steady_clock::now();
  Global* const globals[] = {&g_camera_control, &g_minions, &g_cutscene, &g_portal_control,
                             &g_save_control,   &g_streams, &g_updates,  &g_load_queue};
  for (Global* global : globals) global->at = 0;
  rex::memory::Memory* memory = rex::system::kernel_memory();
  for (uint32_t at = kStart; memory && at < kEnd;) {
    rex::memory::BaseHeap* heap = memory->LookupHeap(at);
    rex::memory::HeapAllocationInfo info{};
    uint64_t end = at + kStep;
    if (heap && heap->QueryRegionInfo(at, &info) && info.region_size) {
      end = std::min<uint64_t>(uint64_t(at & ~(heap->page_size() - 1)) + info.region_size, kEnd);
      const bool readable = (info.state & rex::memory::kMemoryAllocationCommit) && (info.protect & rex::memory::kMemoryProtectRead);
      for (uint64_t a = at; readable && a + 0x24 <= end; a += 4) {
        const uint32_t word = Word(base, uint32_t(a));
        if (word != kReference && word != kSet && word != kNumber && word != kStruct && word != kNamedMacro) continue;
        for (Global* global : globals) {
          if (word == global->vtable && !global->at && IsGlobal(base, uint32_t(a), *global)) global->at = uint32_t(a);
        }
      }
    }
    at = uint32_t(std::max<uint64_t>(end, uint64_t(at) + 4));
  }
  const auto took = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - begin).count();
  std::string found;
  for (const Global* global : globals) found += fmt::format("'{}' at {:08X}, ", global->name, global->at);
  REXLOG_INFO("Extra players: {}found in {} ms", found, took);
}

uint32_t Find(uint8_t* base, Global& global) {
  static uint32_t looked = 0;
  if (global.at && IsGlobal(base, global.at, global)) return global.at;
  global.at = 0;
  if (!looked || g_ticks - looked >= 1200) {
    looked = g_ticks;
    FindGlobals(base);
  }
  return global.at;
}

// The struct behind the global reference "camera control data", or 0.
uint32_t CameraControl(uint8_t* base) {
  const uint32_t reference = Find(base, g_camera_control);
  const uint32_t control = reference ? Word(base, reference + 0x1C) : 0;
  return Is(base, control, kStruct) ? control : 0;
}

// The leash's distances in metres, as the place the players are in has set them ("Camera - Tether - Set Properties"; feet, the
// hold is 60 on the ship, 80 at the village's shop, 40 in it).
struct Leash {
  bool on = false;                                // read, and not switched off by a script
  float slide = 0, hold = 0, warp = 0, up = 0;
  float Out() const { return std::min(hold + 3.0f, warp); }  // further away he is out of the picture
};
const Leash& TheLeash(uint8_t* base) {
  static Leash leash;
  static uint32_t read_at = 0;
  if (read_at && g_ticks - read_at < 30) return leash;
  read_at = g_ticks;
  const uint32_t control = CameraControl(base);
  const auto metres = [&](std::string_view name) { return float(Number(base, control, name)) * 0.3048f; };
  leash.slide = metres("tether horiz dist slide");
  leash.hold = metres("tether horiz dist");
  leash.warp = metres("tether horiz dist warp");
  leash.up = metres("warp vert dist ground");
  const int32_t disabled = Number(base, control, "tether disabled");
  leash.on = control && disabled == 0 && leash.slide > 0 && leash.hold >= leash.slide && leash.warp >= leash.hold && leash.up > 0;
  static std::string told;
  const std::string now = fmt::format("{}: camera control {:08X}, disabled {}, slide {:.1f} hold {:.1f} warp {:.1f} up {:.1f}",
                                      leash.on ? "on" : "off", control, disabled, leash.slide, leash.hold, leash.warp, leash.up);
  if (now != told) {
    told = now;
    REXLOG_INFO("Extra players: player 3's leash is {}", now);
  }
  return leash;
}

// How far two actors are from each other, along the ground and up. An actor's place is at +0x3C, in metres, y up.
void Apart(uint8_t* base, uint32_t a, uint32_t b, float& along, float& up) {
  const auto place = [&](uint32_t actor, uint32_t k) { return rex::memory::load_and_swap<float>(base + actor + 0x3C + 4 * k); };
  along = std::hypot(place(a, 0) - place(b, 0), place(a, 2) - place(b, 2));
  up = std::fabs(place(a, 1) - place(b, 1));
}

// ---- 17. The game's memory ----------------------------------------------------------------------------------------------

// The two big pools (igMemoryPool: size +0x14, in use +0x3C), asked for with the numbers that sub_8217D860 uses for the places'
// memory: 9 (0x826569B8) for data, 11 (0x826569C0) for pictures.
std::array<uint32_t, 2> g_pools{};
uint32_t FreeKilobytes(uint8_t* base, uint32_t pool) { return (Word(base, pool + 0x14) - Word(base, pool + 0x3C)) >> 10; }

void LogPools(PPCContext& ctx, uint8_t* base, const char* when) {
  constexpr uint32_t kManager = 0x826F4264;
  constexpr uint32_t kNumbers[2] = {0x826569B8, 0x826569C0};
  for (uint32_t i = 0; i < 2; ++i) {
    const uint32_t pool = Call(sub_82266B18, ctx, base, Word(base, kManager), Word(base, kNumbers[i]), uint32_t(-1));
    if (!Object(pool)) continue;
    g_pools[i] = pool;
    REXLOG_INFO("Extra players: memory {}: pool {:08X} number {}, {} of {} KB in use, {} KB free", when, pool, Word(base, kNumbers[i]),
                Word(base, pool + 0x3C) >> 10, Word(base, pool + 0x14) >> 10, FreeKilobytes(base, pool));
  }
}

// Whether the extra players' places leave enough for a big level: a line each time a pool has a megabyte less than ever before.
void LogLeastMemory(uint8_t* base) {
  static std::array<uint32_t, 2> least{~0u, ~0u};
  if (g_loops % 120 || !g_pools[0] || !g_pools[1]) return;
  bool less = false;
  for (uint32_t i = 0; i < 2; ++i) {
    const uint32_t free = FreeKilobytes(base, g_pools[i]);
    if (least[i] != ~0u && free + 1024 > least[i]) continue;
    least[i] = free;
    less = true;
  }
  if (less) REXLOG_INFO("Extra players: memory, the least so far: {} KB free for data, {} KB for pictures", least[0], least[1]);
}

// ---- 1. The third entry -----------------------------------------------------------------------------------------------

// Whether the op is the players' loop: the op behind it (the script's ops lie one after the other, in both loops, as the
// level file has them; anything else there is no such loop) sets "player data scratch" to an entry of "player data".
bool PlayersLoop(uint8_t* base, uint32_t op, uint32_t& next) {
  next = op + kLoopValueSize;
  return Object(op) && Word(base, next) == kSetReference && PathIs(base, Word(base, next + 0x1C), "player data scratch") &&
         PathIs(base, Word(base, next + 0x20), "player data");
}

// Whether the list has the extra players' entries; gives it these when it is the game's list as it loads: two entries, players 0 and 1.
// A new entry is what an absent player 2 is: not playing, no Skylander. Its controller is empty until he joins:
// "System - TRG - Specify Player Controller" hands him the pad that pressed, and does nothing more for a player number
// that is neither 0 nor 1. Two pads in one frame are two players: "Join/Unjoin Player" takes the first pad out of the free
// ones at once (its op 16), before the next turn of the loop asks. The list has room for four.
bool ExtraEntries(PPCContext& ctx, uint8_t* base, uint32_t list) {
  if (!ListOf(base, list, "Player Joined Data")) return false;
  const uint32_t count = Count(base, list);
  if (count == Seats()) return Number(base, Item(base, list, count - 1), "player") == int32_t(count - 1);
  if (count != 2 || list == g_refused_list) return false;
  if (Number(base, Item(base, list, 0), "player") != 0 || Number(base, Item(base, list, 1), "player") != 1) return false;
  for (uint32_t i = 2; i < Seats(); ++i) {
    const uint32_t entry = Grow(ctx, base, list);
    if (entry && SetNumber(base, entry, "player", int32_t(i)) && SetNumber(base, entry, "playing", 0)) {
      REXLOG_INFO("Extra players: the players' list {:08X} has an entry for player {}, {:08X}", list, i + 1, entry);
      continue;
    }
    if (Count(base, list) > 2) Call(sub_82259330, ctx, base, list, 2);
    g_refused_list = list;
    REXLOG_WARN("Extra players: the players' list {:08X} did not take an entry for player {}", list, i + 1);
    return false;
  }
  return true;
}

// The controller an entry's Skylander listens to: minion local desc.Controller Tracker.info controller ref.
uint32_t ListensTo(uint8_t* base, uint32_t entry) {
  return Target(base, Field(base, Target(base, entry, "minion local desc"), "Controller Tracker"), "info controller ref");
}

// Which toy an entry's gold and experience go to, for the log: its number, "off" when the save script no longer has that record.
std::string EarnsFor(uint8_t* base, uint32_t entry) {
  const uint32_t tag = Target(base, Target(base, Target(base, entry, "loaded data"), "object info"), "tag data");
  if (!tag) return "nobody";
  const uint32_t tags = SetList(base, Field(base, Find(base, g_save_control), "tag data"));
  bool on = false;
  for (uint32_t i = 0; i < Count(base, tags); ++i) on = on || Item(base, tags, i) == tag;
  return fmt::format("{}{}", Number(base, tag, "toy id"), on ? "" : " (off)");
}

// The list in the log: a line when who plays with what changes, and where all are every two seconds.
void LogPlayers(uint8_t* base) {
  using Clock = std::chrono::steady_clock;
  static std::string told;
  static Clock::time_point placed;
  std::string state, places;
  bool both = true, extra = false;  // players 1 and 2 are on the field, and one of the others
  float first[3] = {};
  for (uint32_t i = 0; i < Count(base, g_players); ++i) {
    const uint32_t entry = Item(base, g_players, i);
    const uint32_t actor = Target(base, entry, "minion");
    state += fmt::format("{}{}: playing {} controller {:08X} actor {:08X} listens to {:08X} loaded {:08X}", i ? "; " : "", i + 1,
                         Number(base, entry, "playing"), Target(base, entry, "controller"), actor, ListensTo(base, entry),
                         Target(base, entry, "loaded data"));
    (i < 2 ? both : extra) = i < 2 ? both && actor : extra || actor;
    if (!actor) continue;
    // An actor's place is at +0x3C, y up (player_place_hook.cpp).
    float at[3];
    for (uint32_t k = 0; k < 3; ++k) at[k] = rex::memory::load_and_swap<float>(base + actor + 0x3C + 4 * k);
    places += fmt::format("{}{} at {:.2f} {:.2f} {:.2f}", i ? "; " : "", i + 1, at[0], at[1], at[2]);
    for (uint32_t k = 0; i == 0 && k < 3; ++k) first[k] = at[k];
    if (i >= 2 && both) {
      places += fmt::format(", {:.1f} from player 1", std::hypot(at[0] - first[0], at[1] - first[1], at[2] - first[2]));
    }
  }
  if (state != told) {
    told = state;
    REXLOG_INFO("Extra players: {}", state);
  }
  // Who was hit, and who got what: "player stat tracking" counts what the entry's own Skylander did.
  static std::string told_fight;
  static Clock::time_point fought;
  if (const auto now = Clock::now(); AnyPlays() && now - fought >= std::chrono::milliseconds(500)) {
    fought = now;
    std::string fight;
    for (uint32_t i = 0; i < Count(base, g_players); ++i) {
      const uint32_t entry = Item(base, g_players, i), health = Target(base, entry, "hp");
      const uint32_t stats = Field(base, entry, "player stat tracking");
      fight += fmt::format("{}{}: health {} defeated {} beat {} xp {} loot {} for toy {}", i ? "; " : "", i + 1,
                           Is(base, health, kNumber) ? int32_t(Word(base, health + 0x20)) : -1,
                           Number(base, stats, "champions lost"), Number(base, stats, "enemies defeated"),
                           Number(base, stats, "exp collected"), Number(base, stats, "loot collected"), EarnsFor(base, entry));
    }
    if (fight != told_fight) {
      told_fight = fight;
      REXLOG_INFO("Extra players: {}", fight);
    }
  }
  if (const auto now = Clock::now(); both && extra && now - placed >= std::chrono::seconds(2)) {
    placed = now;
    REXLOG_INFO("Extra players: {}", places);
  }
}

// ---- 18. A figure of his own --------------------------------------------------------------------------------------------

bool Contains(uint8_t* base, uint32_t list, uint32_t item) {
  const uint32_t count = item ? Count(base, list) : 0;
  for (uint32_t i = 0; i < count; ++i) {
    if (Item(base, list, i) == item) return true;
  }
  return false;
}

bool SetTarget(PPCContext& ctx, uint8_t* base, uint32_t structure, std::string_view name, uint32_t object) {
  const uint32_t field = Field(base, structure, name);
  if (!Is(base, field, kReference)) return false;
  Call(sub_82187250, ctx, base, field + 0x1C, object);
  return true;
}

// The list behind a field of the portal's struct ("portal control data"), or 0.
uint32_t PortalList(uint8_t* base, std::string_view name) {
  const uint32_t reference = Find(base, g_portal_control);
  return SetList(base, reference ? Field(base, Word(base, reference + 0x1C), name) : 0);
}

// Whether an extra player is on the field, or was last, with the figure that is his own.
bool PlaysOwn(uint8_t* base, Extra& p) {
  const uint32_t info = Target(base, Kept(base, p, kFigureSlot), "object info");
  return p.controller && info && Target(base, Kept(base, p, kObjectSlot), "object info") == info;
}

// Whether what he earns has a figure of its own to go to. "Award Experience" (ops 19 and 30) and "Award Money" (20 and 48) both write to
// the entry's "loaded data.object info.tag data": so the entry is asked, not the figure loaded last, which he may not play yet (it
// loads, a scene runs, player 1 is not in the field). While he plays a copy both entries have the same object info, and the script's
// "else, player 1" is right. Only reads.
bool EarnsForHimself(uint8_t* base, Extra& p) {
  const auto played = [&](uint32_t i) { return Target(base, Target(base, Item(base, g_players, i), "loaded data"), "object info"); };
  const uint32_t info = played(p.index);
  return p.controller && info && info != played(0);
}

// "XP Balls - Distibute Evenly in Co-Op" gives to the one who got the least so far. "Join" sets that sum to 0 for players 1 and 2, who begin
// together. An extra player who begins to earn later would get everything until the sums are even: so they begin with the least of
// theirs. Without a controller it goes back to 0, as at the title screen for the other two.
void EvenSum(uint8_t* base, Extra& p) {
  constexpr std::string_view kSum = "Co-Op XP this session";
  const uint32_t entry = Item(base, g_players, p.index);
  if (!p.controller) {
    if (p.earned) SetNumber(base, entry, kSum, 0);
    p.earned = false;
    return;
  }
  const bool earns = EarnsForHimself(base, p);
  if (earns && !p.earned) {
    int32_t least = 0x7FFFFFFF;
    for (uint32_t i = 0; i < 2; ++i) {
      const uint32_t other = Item(base, g_players, i);
      if (Number(base, other, "playing") == 1) least = std::min(least, Number(base, other, kSum));
    }
    if (least != 0x7FFFFFFF && least > Number(base, entry, kSum)) {
      SetNumber(base, entry, kSum, least);
      REXLOG_INFO("Extra players: player {} begins to earn with the others' {} experience", p.Player(), least);
    }
    p.earned = true;
  }
}

// Whether an extra player's figure gets accolades of its own. "Accolade Progress For All Players Playing" (op 6) goes through all entries and
// counts for each one's "minion description": a copy's is player 1's own ("minion additional info" of the same "object info"), and player 1's
// toy would get everything twice. Without a description the macro behind it looks for a player itself.
bool HasOwnAccolades(uint8_t* base, Extra& p) {
  const auto figure = [&](uint32_t i) { return Target(base, Item(base, g_players, i), "minion description"); };
  const uint32_t own = figure(p.index), first = figure(0);
  return own && own != first && Target(base, own, "tag data") != Target(base, first, "tag data");
}

// Everything of a loaded figure that says which toy it is: experience, gold and the rest are read from and written to it. All of
// it, or the figure is not used.
bool BelongsTo(PPCContext& ctx, uint8_t* base, uint32_t object, uint32_t tag) {
  const uint32_t info = Target(base, object, "object info");
  return SetTarget(ctx, base, object, "tag data", tag) && SetTarget(ctx, base, info, "tag data", tag) &&
         SetTarget(ctx, base, Target(base, info, "minion additional info"), "tag data", tag);
}

// Two records of one toy, by the two numbers the game compares ("Save - Attempt Reconnect Tag" ops 5 and 6). Two files of one toy too.
bool SameToy(uint8_t* base, uint32_t a, uint32_t b) {
  const int32_t serial = Number(base, a, "toy serial");
  return serial != 0 && serial != -1 && serial == Number(base, b, "toy serial") && Number(base, a, "toy id") == Number(base, b, "toy id");
}

// Whether a figure on the portal is one of the portal's own three: player 1's, player 2's or the item. Not his own waiting object.
bool IsTaken(uint8_t* base, uint32_t tag) {
  const uint32_t objects = PortalList(base, "loaded objects");
  if (!objects) return true;
  for (uint32_t i = 0; i < Count(base, objects); ++i) {
    const uint32_t object = Item(base, objects, i), other = Target(base, object, "tag data");
    if (object != g_copy && other && (other == tag || SameToy(base, other, tag))) return true;
  }
  return false;
}

// Players 1 and 2 play, and the records of their figures are among `tags`.
bool BothHaveTheirs(uint8_t* base, uint32_t tags) {
  for (uint32_t i = 0; i < 2; ++i) {
    const uint32_t entry = Item(base, g_players, i);
    if (Number(base, entry, "playing") != 1) return false;
    if (!Contains(base, tags, Target(base, Target(base, entry, "loaded data"), "tag data"))) return false;
  }
  return true;
}

bool AnyHasTheirs(uint8_t* base, uint32_t tags) {
  for (uint32_t i = 0; i < 2; ++i) {
    if (Contains(base, tags, Target(base, Target(base, Item(base, g_players, i), "loaded data"), "tag data"))) return true;
  }
  return false;
}

// Whether a new figure may be meant for player 1 or 2: one of them is defeated ("respawning", set when the falling is over, or no
// health), or the portal screen is up (portal_prompt_watch.cpp, the state's name in the game's portal script).
bool OthersMayChange(uint8_t* base) {
  if (giantsrecomp::PortalPromptActive()) return true;
  for (uint32_t i = 0; i < 2; ++i) {
    const uint32_t entry = Item(base, g_players, i), health = Target(base, entry, "hp");
    if (Number(base, entry, "respawning") == 1 || (Is(base, health, kNumber) && int32_t(Word(base, health + 0x20)) <= 0)) return true;
  }
  return false;
}

// How many new figures are meant for players 1 and 2: two, less the Skylanders the portal's own list has already. Not asked of the
// players' entries: a new figure is in that list about a second before its player has it. The figure of one who is defeated does not
// count, he needs another.
uint32_t OthersWithout(uint8_t* base, uint32_t tags) {
  const uint32_t objects = PortalList(base, "loaded objects");
  uint32_t count = 2;
  for (uint32_t i = 0; i < Count(base, objects); ++i) {
    const uint32_t object = Item(base, objects, i), tag = Target(base, object, "tag data");
    if (object == g_copy || !Contains(base, tags, tag) || Number(base, tag, "is item") != 0) continue;
    bool down = false;
    for (uint32_t k = 0; k < 2; ++k) {
      const uint32_t entry = Item(base, g_players, k), health = Target(base, entry, "hp");
      if (Target(base, entry, "loaded data") != object) continue;
      down = Number(base, entry, "respawning") == 1 || (Is(base, health, kNumber) && int32_t(Word(base, health + 0x20)) <= 0);
    }
    if (count && !down) --count;
  }
  return count;
}

// In ticks, 120 a second. Three seconds is long enough to put a new figure beside the old one and take the
// old one off; five more, and it is surely this player's.
constexpr uint32_t kWait = 360, kUnsure = 600;
void Claim(PPCContext& ctx, uint8_t* base, Extra& p, uint32_t tag) {
  Keep(ctx, base, p, kTagSlot, tag);
  Keep(ctx, base, p, kWaitingSlot, 0);
  p.known_serial = 0;
  for (uint32_t i = 0; i < 2; ++i) {
    Keep(ctx, base, p, i ? kSecondTagSlot : kFirstTagSlot, Target(base, Target(base, Item(base, g_players, i), "loaded data"), "tag data"));
  }
  p.claimed_at = g_ticks;
  p.failed_times = 0;
  REXLOG_INFO("Extra players: figure {} on the portal is player {}'s", Number(base, tag, "toy id"), p.Player());
}

// The figure of player 1 or 2 went off right after a third one became an extra player's: the third was their new one, put on before the
// old one was off. It is theirs, the portal's scripts see it again at once. What he plays gets player 1's record from before: if that
// figure is still on, he earns for it as a copy does, else for a record that is no longer in the save script's list and is never
// written, as with every figure that was taken off. Then he comes in again as a copy.
void GiveBack(PPCContext& ctx, uint8_t* base, Extra& p, uint32_t tag) {
  const uint32_t live = Kept(base, p, kObjectSlot);
  if (Target(base, live, "tag data") == tag) {
    BelongsTo(ctx, base, live, Kept(base, p, kFirstTagSlot));
    p.copies_again = true;
  }
  p.drop_load = Kept(base, p, kLoadingSlot) != 0;
  Keep(ctx, base, p, kFigureSlot, 0);
  Keep(ctx, base, p, kTagSlot, 0);
  REXLOG_INFO("Extra players: figure {} was not meant for player {}, another player's went off: he gives it back", Number(base, tag, "toy id"),
              p.Player());
}

// Whether a figure is one that an extra player has already, or another file of that toy: then it is nobody's.
bool IsAnothers(uint8_t* base, uint32_t tag) {
  return Which([&](const Extra& p) {
           const uint32_t his = Kept(base, p, kTagSlot);
           return his && (his == tag || SameToy(base, his, tag));
         }) != nullptr;
}

// Player 1's (`which` 0) or player 2's figure went off, and a figure that became an extra player's a moment ago was meant for them: he
// gives it back. With two such figures it is the one that came last, and only that one. The other player keeps his; for him the figure
// that was given back is player 1's or 2's from now on, or it would be his turn in the next moment.
void GiveOneBack(PPCContext& ctx, uint8_t* base, uint32_t tags, uint32_t which) {
  const uint32_t watched = which ? kSecondTagSlot : kFirstTagSlot;
  const auto unsure = [&](const Extra& p) {
    return Contains(base, tags, Kept(base, p, kTagSlot)) && g_ticks - p.claimed_at < kUnsure && !Contains(base, tags, Kept(base, p, watched));
  };
  Extra* last = nullptr;
  for (Extra& p : g_extras) {
    if (unsure(p) && (!last || int32_t(p.claimed_at - last->claimed_at) >= 0)) last = &p;
  }
  if (!last) return;
  const uint32_t tag = Kept(base, *last, kTagSlot);
  for (Extra& p : g_extras) {
    if (&p != last && unsure(p)) Keep(ctx, base, p, watched, tag);
  }
  GiveBack(ctx, base, *last, tag);
}

// Whether `tag` is the toy that player 1 or 2 plays and that is not on the portal now, `tags` being the ones that are.
bool OthersMiss(uint8_t* base, uint32_t tags, uint32_t tag) {
  for (uint32_t i = 0; i < 2; ++i) {
    const uint32_t entry = Item(base, g_players, i), theirs = Target(base, Target(base, entry, "loaded data"), "tag data");
    if (Number(base, entry, "playing") == 1 && theirs && (theirs == tag || !Contains(base, tags, theirs)) && SameToy(base, theirs, tag)) return true;
  }
  return false;
}

// Looks which figure is player 3's and which is player 4's, `tags` being "portal save control.tag data", one record for each figure on the
// portal. Not while player 1's or 2's is missing there or may be changed: then the next one is theirs. The figure he had is his again
// at once, known by its numbers. A portal that was away for a moment takes all records with it ("Save - Manage Portal Tags" ops 98 to
// 109), and the figures come back one by one: then his does not wait for the others, or "Create Loaded Object" would give it a place of
// theirs. New ones go to the extra players who have none, player 3 first, in the order they came onto the portal.
void ClaimFigures(PPCContext& ctx, uint8_t* base, uint32_t tags) {
  for (uint32_t i = 0; i < 2; ++i) GiveOneBack(ctx, base, tags, i);
  const bool can = g_players && g_room, both = BothHaveTheirs(base, tags);
  bool without = false;  // somebody has none and could get one
  for (Extra& p : g_extras) {
    if (const uint32_t tag = Kept(base, p, kTagSlot)) {
      if (Contains(base, tags, tag)) {
        p.others_there = both;
        continue;
      }
      REXLOG_INFO("Extra players: player {}'s figure {} is off the portal; he plays on, and nothing is saved until it is back", p.Player(),
                  Number(base, tag, "toy id"));
      // Not one that was his for a moment only: it goes through the wait again.
      const bool sure = g_ticks - p.claimed_at >= kUnsure;
      p.known_serial = sure ? Number(base, tag, "toy serial") : 0;
      p.known_id = Number(base, tag, "toy id");
      p.portal_gone = p.others_there && !AnyHasTheirs(base, tags);
      Keep(ctx, base, p, kTagSlot, 0);
    }
    if (!p.controller || !can) continue;
    if (both) p.portal_gone = false;
    for (uint32_t i = 0; p.known_serial && i < Count(base, tags); ++i) {
      const uint32_t tag = Item(base, tags, i);
      if (Number(base, tag, "toy serial") != p.known_serial || Number(base, tag, "toy id") != p.known_id) continue;
      // What was earned meanwhile is linked to it only here: waiting for player 1's or 2's figure would lose it.
      if (!both && !p.portal_gone && OthersMiss(base, tags, tag)) break;
      if (IsTaken(base, tag) || IsAnothers(base, tag)) {
        // Somebody else plays it now and earns with it. When it is this one's again, the toy's own gold and experience count, not what the
        // old record has ("Save - Attempt Reconnect Tag" would write that over them): so it goes through the wait like a new one.
        if (PortalList(base, "loaded objects")) p.known_serial = 0;
        break;
      }
      const uint32_t claimed_at = p.claimed_at;
      Claim(ctx, base, p, tag);  // ends the loop: nothing is known of him any more
      p.claimed_at = claimed_at;  // nothing to be unsure about
    }
    without = without || !Kept(base, p, kTagSlot);
  }
  if (!without) return;

  std::array<uint32_t, 8> loose;  // the Skylanders that belong to nobody, the oldest first
  uint32_t count = 0;
  for (uint32_t i = 0; count < loose.size() && i < Count(base, tags); ++i) {
    // "toy load hint" is the last that the save script sets from a figure's first block, "is item" just before. A Sidekick is an item for
    // the game too (toy 519, Trigger Snappy, in the runs 12d1 to 12d5): it takes the item's place, nobody can play it. "error state": the
    // game could not read or write it (1, 2) or found another toy's data on it (10).
    const uint32_t tag = Item(base, tags, i);
    if (Number(base, tag, "is item") != 0 || Number(base, tag, "toy serial") == 0 || !Target(base, tag, "toy load hint")) continue;
    if (Number(base, tag, "error state") > 0 || IsTaken(base, tag) || IsAnothers(base, tag)) continue;
    if (std::none_of(loose.begin(), loose.begin() + count, [&](uint32_t other) { return SameToy(base, other, tag); })) loose[count++] = tag;
  }
  // While player 1 or 2 has to change, the game must see the figure that is meant for him. With three players that is every new one. With
  // four there may be two, and the game would put the second into the item's place: so only the newest are shown, as many as are
  // needed, and the older one waits.
  const bool ready = both && !OthersMayChange(base);
  const uint32_t theirs = ready ? 0 : g_extras[1].controller ? OthersWithout(base, tags) : count;
  const uint32_t ours = count > theirs ? count - theirs : 0;
  std::array<uint32_t, 2> found{};
  for (uint32_t i = 0; i < 2; ++i) {  // who waits for one goes on waiting for it
    const Extra& p = g_extras[i];
    const uint32_t waits = p.controller && !Kept(base, p, kTagSlot) ? Kept(base, p, kWaitingSlot) : 0;
    if (waits && std::find(loose.begin(), loose.begin() + ours, waits) != loose.begin() + ours) found[i] = waits;
  }
  for (uint32_t i = 0; i < 2; ++i) {
    Extra& p = g_extras[i];
    if (!p.controller || !can || Kept(base, p, kTagSlot)) continue;
    for (uint32_t k = 0; !found[i] && k < ours; ++k) {
      if (loose[k] != found[1 - i]) found[i] = loose[k];
    }
    if (found[i] != Kept(base, p, kWaitingSlot)) {
      Keep(ctx, base, p, kWaitingSlot, found[i]);
      p.waits_since = g_ticks;
      const char* const which = p.index == 2 ? "third" : "fourth";
      if (found[i]) {
        REXLOG_INFO("Extra players: a {} figure is on the portal, it waits", which);
      } else {
        REXLOG_INFO("Extra players: no {} figure waits for player {} any more", which, p.Player());
      }
    }
    if (!ready) p.waits_since = g_ticks;
    if (found[i] && g_ticks - p.waits_since >= kWait) Claim(ctx, base, p, found[i]);
  }
}

// An extra player's figure, or one that may become his: neither is counted against two players.
bool IsExtraFigure(uint8_t* base, uint32_t tag) {
  return tag && Which([&](const Extra& p) { return tag == Kept(base, p, kTagSlot) || tag == Kept(base, p, kWaitingSlot); });
}

// The list of figures when a path leads to it from one of the scripts that count them and an extra player's is in it, else 0.
uint32_t FiguresCounted(PPCContext& ctx, uint8_t* base, uint32_t path) {
  if (!Which([&](const Extra& p) { return p.controller || Kept(base, p, kTagSlot); })) return 0;
  const uint32_t tags = StartsAt(base, path, "portal save control", "tag data");
  if (!tags || RunningMacro(base) != Macro::kCountsFigures) return 0;
  ClaimFigures(ctx, base, tags);
  for (uint32_t i = 0; i < Count(base, tags); ++i) {
    if (IsExtraFigure(base, Item(base, tags, i))) return tags;
  }
  return 0;
}

// Runs an op with the extra players' figures left out of that list.
void WithoutExtraFigures(GuestFunction function, PPCContext& ctx, uint8_t* base, uint32_t tags) {
  const Without theirs(base, tags, [&](uint32_t item) { return IsExtraFigure(base, item); });
  function(ctx, base);
}

// "Save - Attempt Reconnect Tag" runs for each figure whose first two blocks were just read ("Save - Manage Portal Tags" op 384). It looks
// in "loaded objects" for the same toy (ops 5 and 6), hands what was earned and not yet saved over to the new record (ops 8 to 52: only
// where the game allows a difference, below 500) and links the object to it (55 to 57). An extra player's object is not in that list, so
// for the op that looks it is shown as one more (With). Only for the record that is his by ClaimFigures' rules, or player 1 would share
// his toy's record. The fourth in the list can be the other one's Skylander on its way to the field.
// Returns the list when that is to be done, whose figure it is and the object.
uint32_t ReconnectsHis(PPCContext& ctx, uint8_t* base, uint32_t path, Extra*& whose, uint32_t& object) {
  if (Count(base, path) != 5 || Item(base, path, 2) || RunningMacro(base) != Macro::kReconnects) return 0;
  const uint32_t a = Item(base, path, 0), b = Item(base, path, 1), c = Item(base, path, 4);
  if (!Is(base, a, kReference) || !Named(base, a + 8, "portal control data") || !b || !Named(base, b + 0x1C, "loaded objects") || !c ||
      !Named(base, c + 0x1C, "toy serial")) {
    return 0;
  }
  const uint32_t control = Find(base, g_save_control), tag = Target(base, control, "loading tag data");
  const uint32_t tags = SetList(base, Field(base, control, "tag data")), objects = PortalList(base, "loaded objects");
  if (!tag || !tags || !objects) return 0;
  ClaimFigures(ctx, base, tags);
  whose = ByKept(base, kTagSlot, tag);
  if (!whose) return 0;
  object = Kept(base, *whose, PlaysOwn(base, *whose) ? kObjectSlot : kFigureSlot);
  const uint32_t before = Target(base, object, "tag data");
  if (before == tag || !SameToy(base, before, tag) || Contains(base, objects, object)) return 0;
  return Count(base, objects) == 3 || Count(base, objects) == 4 ? objects : 0;
}
// The macro's "set reference" to the new record. Another difference than the game allows sets "error state" 10 (op 54): players 1 and 2
// then get the toy as it is, through the portal screen, and "Create Loaded Object" (op 13) sets it back to 0. Nobody does that for
// an extra player, and the portal screen would come again and again: so it is done here. The toy's own values count then.
void Reconnected(uint8_t* base) {
  Extra& p = *g_reconnects;
  const uint32_t tag = Kept(base, p, kTagSlot);
  const bool differs = Number(base, tag, "error state") == 10;
  if (differs) SetNumber(base, tag, "error state", 0);
  g_reconnects = nullptr;
  REXLOG_INFO("Extra players: player {}'s figure {} is back on the portal, {}", p.Player(), Number(base, tag, "toy id"),
              differs ? "what he earned without it is lost: too much, or not only gold and experience" : "with what he earned without it");
}

// "Portal - Manage Load Queue" runs once a frame while it is in this set. The game puts it there with each request ("Portal - Load
// Portal Object Stream" op 34) and takes it out with the last one, or at a level change: so it is put there again as long as we wait.
bool RunLoadQueue(PPCContext& ctx, uint8_t* base) {
  const uint32_t set = SetList(base, Field(base, Find(base, g_updates), "update macros")), macro = Find(base, g_load_queue);
  if (!set || !macro || !Scratch(base)) return false;
  SetWord(base, g_scratch, macro);
  Call(sub_8225F5F0, ctx, base, set, g_scratch);
  return true;
}

void GiveUpLoad(PPCContext& ctx, uint8_t* base, Extra& p, const char* why) {
  const int32_t toy = Number(base, Field(base, Kept(base, p, kLoadingSlot), "tag"), "rfid");
  p.failed_times = toy == p.failed_toy ? p.failed_times + 1 : 1;
  p.failed_toy = toy;
  Keep(ctx, base, p, kLoadingSlot, 0);
  REXLOG_WARN("Extra players: player {}'s figure is not loaded: {}. He keeps the Skylander he has", p.Player(), why);
}

// The character place an extra player's next figure loads into, 0: none now. Loading takes away what is there, so it is one that he does
// not play from and that the other one neither plays from nor has a figure in. Three places for two players: when nothing is free, the
// other one is about to change into the figure he has loaded, and the place he leaves is free then. Place 2 is as good as the others,
// only its hat place is not free.
int32_t FreePlace(uint8_t* base, const Extra& p) {
  for (const int32_t place : {3, 2, 4}) {
    if (uint32_t(place) >= g_room || Number(base, Kept(base, p, kObjectSlot), "load slot") == place) continue;
    const Extra* const user = Which([&](const Extra& other) {
      const auto in = [&](uint32_t slot) { return Number(base, Kept(base, other, slot), "load slot") == place; };
      return &other != &p && (in(kObjectSlot) || in(kFigureSlot) || in(kLoadingSlot));
    });
    if (!user) return place;
  }
  return 0;
}

// A figure that has waited two seconds for its load: what it waits for, once per reason.
void TellLoadWaits(Extra& p, const char* why, int32_t number) {
  if (p.wait_why != why) {
    p.wait_why = why;
    p.wait_from = g_ticks;
    p.wait_told = false;
  }
  if (p.wait_told || g_ticks - p.wait_from < 240) return;
  p.wait_told = true;
  REXLOG_INFO("Extra players: player {}'s figure waits to load: {} ({})", p.Player(), why, number);
}

// Asks for the figure's character as "Portal - Load Portal Object NEW" and "Portal - Load Portal Object Stream" do. Differences: the
// place is ours, a legendary figure loads as the normal one of its kind, and no hat is loaded (both only change its looks).
void StartLoad(PPCContext& ctx, uint8_t* base, Extra& p, uint32_t tag) {
  const uint32_t live = Kept(base, p, kObjectSlot), streams = Find(base, g_streams);
  const uint32_t objects = PortalList(base, "loaded objects"), requests = PortalList(base, "load requests");
  const uint32_t loaded = SetList(base, Field(base, streams, "level streams loaded"));
  const uint32_t queue = SetList(base, Field(base, streams, "level stream queue"));
  const uint32_t cutscene = Find(base, g_cutscene);
  if (!objects || !requests || !loaded || !queue || !cutscene) {
    static bool told = false;
    if (!told) {
      REXLOG_WARN("Extra players: no figure can be loaded: loaded objects {:08X}, load requests {:08X}, streams {:08X}, queue {:08X}, "
                  "'Cutscene State' {:08X}", objects, requests, loaded, queue, cutscene);
    }
    told = true;
    return;
  }
  // One extra player after the other: between the queue and its description a figure is in none of the lists below. And for two seconds
  // after the other one has come in his Skylander from before may still stand in the place he left.
  constexpr uint32_t kLeft = 240;
  if (Which([&](const Extra& other) {
        return &other != &p && (Kept(base, other, kLoadingSlot) || (other.offered_at && g_ticks - other.offered_at < kLeft));
      })) {
    return TellLoadWaits(p, "the other one's figure loads or has just come in", 0);
  }
  // Only while he is on the field and nothing else loads or waits to.
  if (g_copy) return TellLoadWaits(p, "a copy is in the portal's list", g_copy_of ? g_copy_of->Player() : 0);
  if (Number(base, live, "entered") != 1) return TellLoadWaits(p, "his Skylander has not entered", Number(base, live, "entered"));
  if (Count(base, objects) != 3) return TellLoadWaits(p, "the portal's list has not three", int32_t(Count(base, objects)));
  if (Count(base, requests)) return TellLoadWaits(p, "the game has requests of its own", int32_t(Count(base, requests)));
  if (Count(base, queue)) return TellLoadWaits(p, "the streams' queue is not empty", int32_t(Count(base, queue)));
  if (Target(base, streams, "loading level stream")) return TellLoadWaits(p, "a stream loads", 0);
  if (Word(base, cutscene + 0x20)) return TellLoadWaits(p, "'Cutscene State' is not 0", int32_t(Word(base, cutscene + 0x20)));
  const int32_t place = FreePlace(base, p);
  if (!place) return TellLoadWaits(p, "no place is free", int32_t(g_room));
  if (Number(base, Kept(base, p, kFigureSlot), "load slot") == place) Keep(ctx, base, p, kFigureSlot, 0);
  // "System - Level Stream - Mark Unloaded": the queue takes a character that is listed with this place as loaded already.
  for (uint32_t i = Count(base, loaded); i-- > 0;) {
    const uint32_t stream = Item(base, loaded, i);
    if (Number(base, stream, "type") == 0 && Number(base, stream, "slot") == place) Call(sub_822593D0, ctx, base, loaded, i);
  }
  const uint32_t name = Target(base, Target(base, tag, "toy load hint"), "level");
  // A loaded object as the portal's list makes them, but not left in it.
  const uint32_t object = Grow(ctx, base, objects);
  Keep(ctx, base, p, kLoadingSlot, object);
  Call(sub_82259330, ctx, base, objects, 3);
  const uint32_t numbers = Field(base, object, "tag");
  const int32_t serial = Number(base, tag, "toy serial"), id = Number(base, tag, "toy id");
  bool good = SetNumber(base, numbers, "rfid", serial) && SetNumber(base, numbers, "prodid", id) && name &&
              SetTarget(ctx, base, object, "tag data", tag) && SetTarget(ctx, base, object, "object info", 0) &&
              SetTarget(ctx, base, object, "load string base", name) && SetNumber(base, object, "owner", int32_t(p.index)) &&
              SetNumber(base, object, "load slot", place) && SetNumber(base, object, "load state", 1);
  if (good) {
    const uint32_t request = Grow(ctx, base, requests);
    // "wait for level register": until the character's own script has found this object ("Portal - Register Object Stream Load").
    good = SetTarget(ctx, base, request, "load string", name) && SetTarget(ctx, base, request, "loaded data", object) &&
           SetNumber(base, request, "is outfit", 0) && SetNumber(base, request, "started load", 0) &&
           SetNumber(base, request, "wait for level register", 1) && RunLoadQueue(ctx, base);
    if (!good) Call(sub_82259330, ctx, base, requests, 0);
  }
  if (!good) return GiveUpLoad(ctx, base, p, "a field is not as expected");
  p.load_from = p.load_busy = g_ticks;
  p.drop_load = false;
  REXLOG_INFO("Extra players: player {}'s figure {} loads into character place {}", p.Player(), id, place);
}

void WatchLoad(PPCContext& ctx, uint8_t* base, Extra& p) {
  // Ten seconds at 60 frames in which the game loads nothing at all: what was asked for does not come any more. A level change can take the
  // stream away, or the character's script did not find our object. A load that was seen took 24 loops. No limit while something
  // loads: a stream that never ends holds up the game's own loads as well, and is not ours to stop.
  constexpr uint32_t kTooLong = 1200;
  const uint32_t object = Kept(base, p, kLoadingSlot), requests = PortalList(base, "load requests"), streams = Find(base, g_streams);
  if (!requests || !streams) return;
  if (Target(base, streams, "loading level stream") || Count(base, SetList(base, Field(base, streams, "level stream queue")))) {
    p.load_busy = g_ticks;
  }
  const bool over = g_ticks - p.load_busy > kTooLong;
  for (uint32_t i = 0; i < Count(base, requests); ++i) {
    if (Target(base, Item(base, requests, i), "loaded data") != object) continue;
    RunLoadQueue(ctx, base);
    // Players 1 and 2 wait behind this request. Never taken out while its character still loads: that one enters itself into the
    // object of the first request, whosever that is then.
    if (over) {
      Call(sub_822593D0, ctx, base, requests, i);
      GiveUpLoad(ctx, base, p, "its character did not come");
    }
    return;
  }
  // The queue is done with it. The rest as in "Portal Control - Magic Moment - 3 - Action - Display Minion On Portal" (ops 5, 6, 130).
  const uint32_t tag = Target(base, object, "tag data"), info = Target(base, object, "object info");
  // "Portal - Define Minion" takes the request away in its op 55 already and has written the description by op 113.
  if ((!Target(base, info, "spawned object") || !Target(base, info, "minion additional info")) && !over) return;
  if (p.drop_load) {  // given back meanwhile: the character is there, but the figure's record is another player's now
    p.drop_load = false;
    Keep(ctx, base, p, kLoadingSlot, 0);
    return;
  }
  if (!tag || !info || Number(base, info, "type") != 0 || !Target(base, info, "spawned object") || !BelongsTo(ctx, base, object, tag)) {
    return GiveUpLoad(ctx, base, p, "its character has no description");
  }
  SetTarget(ctx, base, info, "load hint structure", Target(base, tag, "toy load hint"));
  SetNumber(base, object, "load state", 3);
  Keep(ctx, base, p, kFigureSlot, object);
  Keep(ctx, base, p, kLoadingSlot, 0);
  REXLOG_INFO("Extra players: player {}'s figure {} is loaded, object {:08X}, info {:08X}, after {} ticks; it wears no hat", p.Player(),
              Number(base, tag, "toy id"), object, info, g_ticks - p.load_from);
}

// He plays a figure that is not on the portal. The game stops players 1 and 2 then and asks for theirs; its scripts for that know two
// players. So he plays on, and a message says that it has to go back: after two seconds, not for a change of figures, and again every
// minute. Put back, "Save - Attempt Reconnect Tag" gives the toy what he earned, but only below 500 of each. Not while the portal is
// away: the game's own screen says that.
void TellFigureOff(uint8_t* base, Extra& p) {
  constexpr uint32_t kOff = 240, kAgain = 7200;
  if (Kept(base, p, kTagSlot) || !PlaysOwn(base, p) || p.portal_gone) {
    p.on_at = g_ticks;
    p.off_told_at = 0;
    return;
  }
  if (g_ticks - p.on_at < kOff || (p.off_told_at && g_ticks - p.off_told_at < kAgain)) return;
  p.off_told_at = g_ticks;
  const std::string english = fmt::format("Player {}'s Skylander is off the portal.\nPut it back, or what it earns is lost.", p.Player());
  const std::string german = fmt::format("Der Skylander von Spieler {} steht nicht auf dem Portal.\nStell ihn zur\xC3\xBC" "ck, sonst geht "
                                         "verloren, was er verdient.", p.Player());
  skylanders::PostPortalToast(english.c_str(), german.c_str(), 6.0f);  // copies the text
  REXLOG_INFO("Extra players: a message says that player {}'s figure is off the portal", p.Player());
}

// One extra player's part of OwnFigures; `tags` as in ClaimFigures, or 0.
void OwnFigure(PPCContext& ctx, uint8_t* base, Extra& p, uint32_t tags) {
  if (Kept(base, p, kLoadingSlot)) return WatchLoad(ctx, base, p);
  if (!p.controller) {
    // He has left: the figure is one too many for the game again, as it is without him.
    if (g_ticks - p.played > 240 && (Kept(base, p, kTagSlot) || Kept(base, p, kFigureSlot) || Kept(base, p, kWaitingSlot))) {
      for (const uint32_t slot : {kTagSlot, kFigureSlot, kWaitingSlot, kFirstTagSlot, kSecondTagSlot}) Keep(ctx, base, p, slot, 0);
      p.known_serial = 0;
      REXLOG_INFO("Extra players: player {} has left, his figure is nobody's", p.Player());
    }
    return;
  }
  if (!tags) return;
  TellFigureOff(base, p);
  const uint32_t tag = Kept(base, p, kTagSlot), own = Kept(base, p, kFigureSlot);
  if (!tag || Number(base, tag, "initial load complete") != 1) return;
  const int32_t serial = Number(base, tag, "toy serial");
  const uint32_t numbers = Field(base, own, "tag");
  if (!own || Number(base, numbers, "rfid") != serial || Number(base, numbers, "prodid") != Number(base, tag, "toy id")) {
    if (serial != p.failed_toy || p.failed_times < 3) StartLoad(ctx, base, p, tag);
    return;
  }
  if (Target(base, own, "tag data") == tag) return;
  // The same figure again, and "Save - Attempt Reconnect Tag" has not linked it (or only the object he plays): its record is a new one,
  // read from the toy, and from here on that one counts.
  const bool playing = PlaysOwn(base, p);
  if (BelongsTo(ctx, base, own, tag) && (!playing || BelongsTo(ctx, base, Kept(base, p, kObjectSlot), tag))) {
    REXLOG_INFO("Extra players: player {}'s figure is back on the portal, it is saved again", p.Player());
  }
}

// Before each turn of the players' loop.
void OwnFigures(PPCContext& ctx, uint8_t* base) {
  for (Extra& p : g_extras) {
    if (p.controller) p.played = g_ticks;
  }
  if (g_loops % 8 || !g_room) return;
  const uint32_t tags = SetList(base, Field(base, Find(base, g_save_control), "tag data"));
  if (tags && AnyPlays()) ClaimFigures(ctx, base, tags);  // while a character loads too: the figure may go back
  for (Extra& p : g_extras) OwnFigure(ctx, base, p, tags);
}

// His own figure is loaded and he still plays another, or he gave back the one he plays. A scene comes to its end first.
bool ChangesFigure(uint8_t* base, Extra& p) {
  const uint32_t cutscene = Find(base, g_cutscene);
  return (p.copies_again || (Target(base, Kept(base, p, kFigureSlot), "object info") && !PlaysOwn(base, p))) &&
         Number(base, Kept(base, p, kObjectSlot), "entered") == 1 && cutscene && !Word(base, cutscene + 0x20);
}

// A defeated Skylander has 0 health in "tag stored data", which the next one with these numbers starts from ("Activate/Deactivate
// Minion" ops 349 to 357). The game wants another figure then; he comes in again with his, so it gets its full health back.
void Heal(uint8_t* base, Extra& p) {
  const uint32_t stored = PortalList(base, "tag stored data"), tag = Target(base, Kept(base, p, kFigureSlot), "tag data");
  for (uint32_t i = 0; tag && i < Count(base, stored); ++i) {
    const uint32_t data = Item(base, stored, i);
    if (Number(base, data, "rfid") != Number(base, tag, "toy serial") || Number(base, data, "prodid") != Number(base, tag, "toy id")) {
      continue;
    }
    const int32_t most = Number(base, data, "data max");
    if (most > 0) SetNumber(base, data, "data", most);
    REXLOG_INFO("Extra players: player {}'s figure starts with {} health", p.Player(), most);
  }
}

// ---- 4. Player 3's Skylander: a copy of player 1's --------------------------------------------------------------------

// Before each turn of the players' loop. A new figure of player 1 loads into the character place of the old one, and all that the old
// character had made goes with it, player 3's copy too: the engine empties the scripts' references to it, his entry's "minion" among
// them (run 12d1, 2026-12-26: both actors gone in the same loop, right after the load began). It does not know kActorSlot. That actor lay in the
// place's own memory (actors of place 0 at BA64B3CC to BA66A83C, of place 1 at BA86FC2C, of place 3 at BACE0308; a place has 2.2 MB),
// which is the new character's now: a counted release would change a word of it. So the pointer is dropped without one. While his character is
// still there (its "spawned object", what copies are made from) the count is real, and he is let go of the normal way, half a second later:
// then nothing is being taken away any more. In a loop the slot and "minion" are the same actor otherwise, no script runs in between.
void ForgetLostActor(PPCContext& ctx, uint8_t* base, Extra& p) {
  if (!Kept(base, p, kActorSlot) || Target(base, Item(base, g_players, p.index), "minion")) {
    p.lost_at = 0;
    return;
  }
  if (!Target(base, Target(base, Kept(base, p, kObjectSlot), "object info"), "spawned object")) {
    REXLOG_INFO("Extra players: player {}'s actor {:08X} is gone with its character", p.Player(), Kept(base, p, kActorSlot));
    SetWord(base, g_scratch + p.slots + kActorSlot, 0);
  } else if (!p.lost_at) {
    p.lost_at = g_ticks;
  } else if (g_ticks - p.lost_at > 60) {
    REXLOG_INFO("Extra players: player {}'s actor {:08X} is gone, its character is there", p.Player(), Kept(base, p, kActorSlot));
    Keep(ctx, base, p, kActorSlot, 0);
  }
}

// Whether he plays a copy of a figure that player 1 no longer plays, `first` being player 1's loaded object, on the field: then he comes in
// again at once, without a button. After the change his object's "object info" is empty, or the old figure's if that is still loaded.
// Not in a scene, and not while he falls: a defeat has its own way back (13.).
bool CopyIsOld(uint8_t* base, Extra& p, uint32_t first, uint32_t third) {
  const uint32_t object = Kept(base, p, kObjectSlot), health = Target(base, third, "hp"), cutscene = Find(base, g_cutscene);
  if (!p.plays_copy || !p.controller || !object || Target(base, third, "loaded data") != object) return false;
  if (Target(base, object, "object info") == Target(base, first, "object info") || Number(base, object, "entered") != 1) return false;
  const bool falls = Target(base, third, "minion") && Is(base, health, kNumber) && int32_t(Word(base, health + 0x20)) <= 0;
  return !falls && Number(base, third, "respawning") != 1 && cutscene && !Word(base, cutscene + 0x20);
}

// His camera target when his Skylander went without "Activate/Deactivate Minion", whose op 74 takes it out of "cam target defs". The next
// Skylander gets a new target ("Camera - Generate Player Cam Target" op 5 removes the old actor), and the old entry would stay behind
// with nobody in it. The cameras' own lists follow by themselves: "Update Cam Targets" (45 to 62) runs when the new one is added.
void DropCameraTarget(PPCContext& ctx, uint8_t* base, Extra& p) {
  const uint32_t defs = SetList(base, Field(base, CameraControl(base), "cam target defs"));
  const uint32_t target = Target(base, Field(base, Item(base, g_players, p.index), "cam control data"), "cam target");
  for (uint32_t i = target ? Count(base, defs) : 0; i-- > 0;) {
    if (Target(base, Item(base, defs, i), "target") == target) Call(sub_822593D0, ctx, base, defs, i);
  }
}

// 10. Whether an extra player has to come in again. Asked while player 1 is on the field, so his place is worth something.
bool ComesAgain(uint8_t* base, Extra& p, uint32_t first, uint32_t third) {
  // The leash warps player 2 at "tether horiz dist warp" and "warp vert dist ground". Players 1 and 2 cannot walk away from
  // each other further than "tether horiz dist"; from player 3 they can, so he is fetched from there on, only later.
  const Leash& leash = TheLeash(base);
  // Two seconds too far away: a warp or a level's start is over by then. Five out of the picture: he may be running after
  // them. Ten without being on the field: "Init Minions in Level" lets everybody in within the first of them. Three after a
  // defeat: the falling and its sounds are over when "respawning" is set.
  constexpr uint32_t kFar = 240, kOut = 600, kGone = 1200, kFallen = 360, kTries = 3;
  // The global "Cutscene State" is above 0 while a scene runs. The game's leash does nothing in a scene either (its ops 10 to
  // 47): scenes move the players about.
  const uint32_t object = Kept(base, p, kObjectSlot);
  if (!p.controller || !object || Target(base, third, "loaded data") != object) {
    p.fine = g_ticks;
    p.tries = 0;
    return false;
  }
  // 13. Not while player 1 is down as well: his figure is to be changed then, and with it what the copy is made from.
  const uint32_t health = Target(base, first, "hp");
  const bool fallen = Number(base, third, "respawning") == 1;
  if (fallen && (!Is(base, health, kNumber) || int32_t(Word(base, health + 0x20)) <= 0)) {
    p.fine = g_ticks;
    return false;
  }
  float along = 0.0f, up = 0.0f;
  const uint32_t to = Target(base, first, "minion"), from = Target(base, third, "minion");
  // "entered" and no actor: his Skylander went without a script (ForgetLostActor), and not by a change of player 1's figure.
  const bool gone = fallen || Number(base, object, "entered") == 0 || !from;
  if (!gone && to && from) Apart(base, to, from, along, up);
  const bool far = leash.on && (along >= leash.warp || up >= leash.up);
  if (!gone && !far && !(leash.on && along > leash.Out())) {
    p.fine = g_ticks;
    p.tries = 0;
    return false;
  }
  const uint32_t cutscene = Find(base, g_cutscene);
  const uint32_t scene = cutscene ? Word(base, cutscene + 0x20) : 1;
  // What was said last, as 1 for no number, else the scene's number + 2.
  if (const uint32_t say = cutscene ? scene + 2 : 1; say != p.told) {
    p.told = say;
    REXLOG_INFO("Extra players: player {} is {:.1f} along and {:.1f} up from player 1, 'Cutscene State' at {:08X} is {}: {}", p.Player(),
                along, up, cutscene, scene, scene ? "he is not fetched now" : "he is fetched soon");
  }
  if (scene) {
    p.fine = g_ticks;
    return false;
  }
  if (g_ticks - p.fine < (fallen ? kFallen : gone ? kGone : far ? kFar : kOut) || p.tries > kTries) return false;
  p.fine = g_ticks;
  if (++p.tries > kTries) {
    REXLOG_WARN("Extra players: player {} did not get back to the others in {} tries", p.Player(), kTries);
    return false;
  }
  if (fallen) {
    REXLOG_INFO("Extra players: player {} was defeated, he comes in again", p.Player());
  } else if (gone) {
    REXLOG_INFO("Extra players: player {} plays but is not on the field, he comes in again", p.Player());
  } else {
    REXLOG_INFO("Extra players: player {} is left behind, {:.1f} along and {:.1f} up from player 1, he comes in again", p.Player(), along, up);
  }
  return true;
}

// "Portal - Enter Object" (op 118) looks for a place around the first of the set "Minions", the actors on the field. That can be
// player 3's own old Skylander, which "Activate/Deactivate Minion" takes out only later (op 43; the ones behind it move up, op
// 163 adds the new one at the end). Run of 2026-12-25: left behind by a level, he came in at his old place, and only the second
// time beside player 2. So player 1's actor changes places with his. Swapping two items
// of the set leaves every reference counted right.
void NotAroundHimself(uint8_t* base, Extra& p) {
  const uint32_t list = SetList(base, Find(base, g_minions)), old = Kept(base, p, kActorSlot);
  const uint32_t count = Is(base, list, kList) ? Count(base, list) : 0;
  if (!old || count < 2 || count > 8 || Item(base, list, 0) != old) return;
  const uint32_t first = Target(base, Item(base, g_players, 0), "minion");
  uint32_t with = count - 1;
  for (uint32_t i = 1; i < count; ++i) {
    if (Item(base, list, i) == first) with = i;
  }
  const uint32_t items = Word(base, list + 0x14);
  SetWord(base, items, Word(base, items + 4 * with));
  SetWord(base, items + 4 * with, old);
  REXLOG_INFO("Extra players: player {}'s old actor was the first on the field, {:08X} is now", p.Player(), Word(base, items));
}

// Puts a loaded object for an extra player into the portal's list when he needs one: `objects` with the portal's own three. True when it
// did, or could not.
uint32_t g_offer_failed_at = 0;
bool Offer(PPCContext& ctx, uint8_t* base, Extra& p, uint32_t objects) {
  if (!p.controller) return false;
  const uint32_t first = Item(base, g_players, 0), entry = Item(base, g_players, p.index);
  // Usually he has a Skylander: then this is looked at twice a second only.
  const bool has = Target(base, entry, "loaded data") || Target(base, entry, "minion");
  if (has && g_ticks - p.looked < 60) return false;
  p.looked = g_ticks;
  uint32_t source = Target(base, first, "loaded data");
  if (!source || !Target(base, first, "minion") || !Target(base, source, "object info") ||
      Number(base, source, "entered") != 1 || Number(base, source, "changed") != 0) {
    return false;  // player 1 is not on the field
  }
  const uint32_t health = Target(base, first, "hp");
  if (!has && Is(base, health, kNumber) && int32_t(Word(base, health + 0x20)) <= 0) return false;  // his copy would have no health either
  // Joined and without a Skylander; or with one that has to be made again. Then the old object, let go by the entry's "loaded
  // data" when the new one enters and by kObjectSlot below, is gone with its last reference.
  const bool changes = has && ChangesFigure(base, p), old = has && !changes && CopyIsOld(base, p, source, entry);
  if (has && !changes && !old && !ComesAgain(base, p, first, entry)) return false;
  if (old) REXLOG_INFO("Extra players: player 1 plays another figure, player {} comes in again as its copy", p.Player());
  bool copies = true;
  if (const uint32_t own = Kept(base, p, kFigureSlot); Target(base, own, "object info")) {
    source = own;
    copies = false;
    if (changes) REXLOG_INFO("Extra players: player {} changes to his own figure", p.Player());
    if (Number(base, entry, "respawning") == 1) Heal(base, p);
  }
  NotAroundHimself(base, p);
  if (!Target(base, entry, "minion")) DropCameraTarget(ctx, base, p);
  const uint32_t copy = Grow(ctx, base, objects);
  // The object info has the actor to clone ("spawned object", not player 1's own actor) and the Skylander's data, the tag
  // data the figure's: both players play the same figure.
  bool good = copy != 0;
  for (const std::string_view name : {"object info", "tag data", "load string base", "load stream base", "load stream"}) {
    const uint32_t field = Field(base, copy, name);
    good = good && Is(base, field, kReference);
    if (good) Call(sub_82187250, ctx, base, field + 0x1C, Target(base, source, name));
  }
  for (const std::string_view name : {"load slot", "load state"}) {
    good = good && SetNumber(base, copy, name, Number(base, source, name));
  }
  // "owner" is the index into the players' list; "changed" last, it starts the entry.
  good = good && SetNumber(base, copy, "owner", int32_t(p.index)) && SetNumber(base, copy, "no entry", 0) &&
         SetNumber(base, copy, "entered", 0) && SetNumber(base, copy, "changed", 1);
  if (!good) {
    // The players' list still has its entries: g_players stays, or the scripts' "last" would mean an extra player until the next loop (2.).
    if (Count(base, objects) > 3) Call(sub_82259330, ctx, base, objects, 3);
    g_offer_failed_at = g_ticks;
    REXLOG_WARN("Extra players: the loaded object {:08X} could not be copied", source);
    return true;
  }
  g_copy = copy;
  g_copy_of = &p;
  g_copy_again = 0;
  p.offered_at = g_ticks;
  p.plays_copy = copies;
  p.copies_again = false;
  Keep(ctx, base, p, kObjectSlot, copy);
  REXLOG_INFO("Extra players: player {} gets a copy {:08X} of {} loaded object {:08X}", p.Player(), copy,
              source == Kept(base, p, kFigureSlot) ? "his own" : "player 1's", source);
  return true;
}

// The copy never came in. He goes on with the object his entry has, and kObjectSlot is that one again: with the copy in it nothing would
// ever be offered or loaded for him ("entered" 0, and not what the entry plays). ChangesFigure and CopyIsOld then ask for a new copy.
void ForgetCopy(PPCContext& ctx, uint8_t* base) {
  Extra& p = *g_copy_of;
  const uint32_t played = g_players ? Target(base, Item(base, g_players, p.index), "loaded data") : 0;
  if (played && Kept(base, p, kObjectSlot) == g_copy) Keep(ctx, base, p, kObjectSlot, played);
  g_copy = 0;
}

// The copy still waits, but the scripts no longer see it: its "changed" is 0 or its "no entry" 1. When a figure comes on or off the
// portal in the moment a copy is offered, the portal leaves its state "In Game" for a second, and "World Entry - Enter -> In Game" (ops 25
// and 30) sets both without letting the copy in. Without this the player stayed away for good, and as only one copy is offered at a time,
// nobody else came in or got a figure any more. Half a second apart; after ten times it is taken back, and he gets a new one.
void OfferAgain(PPCContext& ctx, uint8_t* base, uint32_t objects) {
  // "Create Loaded Object" empties every object in the list whose figure went off.
  const bool empty = !Target(base, g_copy, "object info");
  if (!empty && Number(base, g_copy, "changed") == 1 && Number(base, g_copy, "no entry") == 0) return;
  if (!empty && g_ticks - g_copy_of->offered_at < 60) return;
  if (empty || ++g_copy_again > 10) {
    REXLOG_WARN("Extra players: player {}'s copy {:08X} {}, it is taken back", g_copy_of->Player(), g_copy,
                empty ? "was emptied" : "does not come in");
    SetNumber(base, g_copy, "changed", 0);
    ForgetCopy(ctx, base);  // before the list lets it go: the entry's object is counted by then
    Call(sub_82259330, ctx, base, objects, 3);
    g_offer_failed_at = g_ticks;
    return;
  }
  REXLOG_INFO("Extra players: player {}'s copy {:08X} was passed over (changed {}, no entry {}), it is offered again",
              g_copy_of->Player(), g_copy, Number(base, g_copy, "changed"), Number(base, g_copy, "no entry"));
  g_copy_of->offered_at = g_ticks;
  SetNumber(base, g_copy, "no entry", 0);
  SetNumber(base, g_copy, "changed", 1);
}

// Called when the portal's scripts look for loaded objects that changed ("In Game - Logic - 0 - Need to Enter Object": they
// then run "Portal - Enter Object" for each with an object info and without "no entry", and clear "changed").
void OfferCopy(PPCContext& ctx, uint8_t* base, uint32_t op) {
  if (!AnyPlays() && !g_copy) return;
  const uint32_t objects = ListAt(ctx, base, Word(base, op + 0x1C), Word(base, op + 0x28));
  if (!ListOf(base, objects, "Portal Loaded Data")) return;
  const uint32_t count = Count(base, objects);
  if (g_copy && (count != 4 || Item(base, objects, 3) != g_copy)) {  // another level's list
    if (Number(base, g_copy, "entered") == 1) {
      g_copy = 0;
    } else {
      ForgetCopy(ctx, base);
    }
  }
  if (g_offer_failed_at && g_ticks - g_offer_failed_at < 1200) return;  // ten seconds
  // He left before he came in. "Portal - Enter Object" (ops 67 to 74) gives an object whose owner does not play to player 2, whose gold
  // and experience would go to that figure from then on. So it goes out of the list before that script looks for objects that
  // changed. Asked of the entry itself: "Unjoin" (op 49) clears "playing" between two of the players' loops. The object is not in the
  // field (its "entered" is 0), and the list's own resize lets it go. kObjectSlot stays: "Exit Object" may still have to know him.
  if (g_copy && Number(base, g_copy, "entered") != 1 && Number(base, Item(base, g_players, g_copy_of->index), "playing") != 1) {
    SetNumber(base, g_copy, "changed", 0);
    Call(sub_82259330, ctx, base, objects, 3);
    REXLOG_INFO("Extra players: player {} left before {:08X} has entered, it is taken back", g_copy_of->Player(), g_copy);
    g_copy = 0;
    return;
  }
  if (g_copy) {
    // On the field: out of the portal's list. The entry's "loaded data" keeps the struct.
    if (Number(base, g_copy, "entered") != 1) return OfferAgain(ctx, base, objects);
    if (Number(base, g_copy, "changed") != 0) return;
    Call(sub_82259330, ctx, base, objects, 3);
    REXLOG_INFO("Extra players: player {}'s copy {:08X} has entered", g_copy_of->Player(), g_copy);
    g_copy = 0;
    return;
  }
  if (count != 3) return;
  for (Extra& p : g_extras) {
    if (Offer(ctx, base, p, objects)) return;  // one at a time
  }
}

// ---- 12. One figure, two players ----------------------------------------------------------------------------------------

// Before each turn of the players' loop. The record's "hp" is what "minion description.hp" points to, for both the same number;
// both numbers are of one type (checked), so the word is copied as it is.
void KeepRecord(uint8_t* base, Extra& p) {
  constexpr uint32_t kNumberType = 0x1C;
  constexpr int32_t kNoFigure = 0x7FFFFFFF;  // a toy's serial number is compared with it, nothing is looked up by it
  const uint32_t object = Kept(base, p, kObjectSlot);
  if (!p.controller || !object) return;  // not only while he has an actor: a defeat stores its zero as that one goes
  const uint32_t first = Item(base, g_players, 0);
  const uint32_t live = Target(base, first, "hp"), stored = Target(base, Target(base, first, "minion description"), "hp");
  if (Target(base, first, "minion") && live != stored && Is(base, live, kNumber) && Is(base, stored, kNumber) &&
      Word(base, live + kNumberType) == Word(base, stored + kNumberType)) {
    SetWord(base, stored + 0x20, Word(base, live + 0x20));
  }
  // "Activate/Deactivate Minion" writes the figure's number (op 347) and finds the record with it in the same turn (op 349).
  // His own figure too: "Kill Minion" (op 36) puts this number on the list of defeated figures that have to come off the portal, in
  // the frame he falls, but he comes in again with it. While he plays, saves go by "tag data", not by this number.
  if (Number(base, object, "entered") == 1) SetNumber(base, Field(base, object, "tag"), "rfid", kNoFigure);
}

// ---- 14. and 15. The camera and his leash -----------------------------------------------------------------------------------

// An extra player's camera target: an actor of its own ("Camera - Generate Player Cam Target") that follows "target loc".
uint32_t CameraOf(uint8_t* base, Extra& p) { return Field(base, Item(base, g_players, p.index), "cam control data"); }

// Before each turn of the players' loop, which moves every player's camera target a part of the way to its "target loc"
// ("Camera - Update Player Cam Target"): so it glides over to player 1 while player 3 is out of the picture, and back.
void AimCamera(PPCContext& ctx, uint8_t* base, Extra& p) {
  const uint32_t third = Item(base, g_players, p.index), camera = CameraOf(base, p);
  const uint32_t own = Target(base, third, "minion"), other = Target(base, Item(base, g_players, 0), "minion");
  const uint32_t follows = Target(base, camera, "target loc");
  // His Skylander went with its character: the picture stays with player 1 until he is back, not at the place where he stood.
  const uint32_t aim = Field(base, camera, "target loc");
  if (p.controller && !own && !follows && other && aim && Target(base, camera, "cam target")) {
    Call(sub_82187250, ctx, base, aim + 0x1C, other);
  }
  if (!p.controller || !own || !other || !follows) return;
  // A scene, an arena or another level: the leash's macro no longer runs, so it does not free him either.
  if (p.held && g_ticks - p.held > 120) {
    p.held = 0;
    SetNumber(base, third, "immobilize", 0);
    REXLOG_INFO("Extra players: player {} is free again, the leash is off", p.Player());
  }
  const Leash& leash = TheLeash(base);
  float along = 0, up = 0;
  Apart(base, own, other, along, up);
  const bool gone = Number(base, third, "respawning") == 1;
  // One metre between out and in, or a player at the edge would pull the picture back and forth.
  const float limit = leash.Out() - (p.camera_away ? 1.0f : 0.0f);
  const bool out = gone || (leash.on && (along > limit || up > leash.hold));
  const uint32_t to = out ? other : own;
  if (out != p.camera_away) REXLOG_INFO("Extra players: the camera {} player {}", out ? "lets go of" : "follows", p.Player());
  p.camera_away = out;
  if (follows != to) Call(sub_82187250, ctx, base, Field(base, camera, "target loc") + 0x1C, to);
}

// The leash's macro runs ten times a second, and past its own tests: no arena, not switched off, no scene.
void Hold(uint8_t* base, Extra& p) {
  const uint32_t third = Item(base, g_players, p.index);
  const uint32_t own = Target(base, third, "minion"), other = Target(base, Item(base, g_players, 0), "minion");
  if (const uint32_t cutscene = Find(base, g_cutscene); cutscene && Word(base, cutscene + 0x20)) {
    p.held = 0;
    return;
  }
  const Leash& leash = TheLeash(base);
  if (!p.held_told) {
    p.held_told = true;
    REXLOG_INFO("Extra players: the leash's script runs, player {}'s actor {:08X}, player 1's {:08X}", p.Player(), own, other);
  }
  if (!own || !other || !leash.on) return;
  float along = 0, up = 0;
  Apart(base, own, other, along, up);
  const bool held = p.held != 0;
  if (held) p.held = g_ticks;
  // Held at "tether horiz dist", free below "slide", as players 1 and 2. While he is held, the ground macro lets him walk only
  // where he gets nearer to player 1, and slide around him.
  if (held ? along >= leash.slide : along < leash.hold) return;
  SetNumber(base, third, "immobilize", held ? 0 : 1);
  p.held = held ? 0 : g_ticks;
  REXLOG_INFO("Extra players: player {} is {} {:.1f} from player 1", p.Player(), held ? "free again" : "held", along);
}

// "Camera - Tether - Update" asks for "cam control.tether" (its op 56).
bool IsTether(uint8_t* base, uint32_t path) {
  if (Count(base, path) != 2) return false;
  const uint32_t a = Item(base, path, 0), b = Item(base, path, 1);
  return a && b && Named(base, b + 0x1C, "tether") && Named(base, a + 0x1C, "cam control");
}

// The new entry in "cam target defs" has player 2's number for a moment: "Camera - System - Update Cam Targets", the next one to
// walk a list, would put player 2's target into it.
void NumberCamera(uint8_t* base, Extra& p) {
  const uint32_t defs = SetList(base, Field(base, CameraControl(base), "cam target defs"));
  const uint32_t target = Target(base, CameraOf(base, p), "cam target");
  for (uint32_t i = 0; target && i < Count(base, defs); ++i) {
    const uint32_t def = Item(base, defs, i);
    if (Target(base, def, "target") != target) continue;
    SetNumber(base, def, "player number", 0);
    g_aims = Aim::kNone;
    REXLOG_INFO("Extra players: the camera has {} targets, player {}'s is one", Count(base, defs), p.Player());
    return;
  }
}

// A camera is about to look for the middle of its targets ("Update Look At Position", op 9: "game cam info" is set).
void WeighCamera(uint8_t* base, Extra& p, uint32_t info) {
  // 1, then 0.999 for player 3 and 0.998 for player 4, as floats: should they stand first and last, these two do not weigh the same either.
  constexpr uint32_t kOne = 0x3F800000;
  const uint32_t less = p.index == 2 ? 0x3F7FBE77 : 0x3F7F7CEE;
  const uint32_t list = SetList(base, Field(base, info, "New Actor and Mass Set"));
  const uint32_t target = Target(base, CameraOf(base, p), "cam target");
  const uint32_t count = Count(base, list);
  if (!target || count < 2 || count > 32) return;
  for (uint32_t i = 0; i < count; ++i) {
    const uint32_t item = Item(base, list, i);
    if (Target(base, item, "actor") != target) continue;
    const uint32_t mass = Field(base, item, "mass");
    if (Is(base, mass, kNumber) && Word(base, mass + 0x20) == kOne) SetWord(base, mass + 0x20, less);
    if (i + 1 < count) {  // the list's two pointers change places, nothing is counted
      const uint32_t items = Word(base, list + 0x14);
      SetWord(base, items + 4 * i, Word(base, items + 4 * (count - 1)));
      SetWord(base, items + 4 * (count - 1), item);
    }
    return;
  }
}

// ---- 16. The panels -------------------------------------------------------------------------------------------------------

// The container is a tfbSpriteInfo (820E22E8). The scripts' "alignment" (accessor BFBFBEC4, setter sub_821EF0F8) is bits 8 to 11
// of the word at +0xA8, "align to parent" (BFBFBEEC, sub_821EF128) bits 12 to 15, both counted top-left, top-middle, top-right
// and so on: the join writes 6 (bottom left) into both, for player 2 then 8 (bottom right). 7 is the middle of that row. The place
// (BFBFBD20, sub_821EEE40) is two shorts at +0xA4, in sixteenths, y downwards; the scale (BFBFBD04, sub_821EEFD8) three floats at
// +0xBC, in percent. The setters write these words and nothing else, so this does what some more lines in that script would do.
// sub_821F2368 works out each sprite's place anew from its parent's: a child's place and size are both multiplied by the parent's scale,
// so the container takes the whole panel with it, held at its own corner.
constexpr uint32_t kSprite = 0x820E22E8, kSpritePlace = 0xA4, kSpriteProperties = 0xA8, kSpriteScale = 0xBC;

void PlaceSprite(uint8_t* base, uint32_t sprite, int32_t x, int32_t y) {
  const uint32_t place = uint32_t(x * 16) << 16 | (uint32_t(y * 16) & 0xFFFF);
  if (Word(base, sprite + kSpritePlace) != place) SetWord(base, sprite + kSpritePlace, place);
}

// Each join makes a new container: looked at before each turn of the players' loop. The screen's safe area, which the panels' corners
// lie in, is 768 by 432 of these units, a panel 237 by 96 (memory pictures); what is drawn of one goes from 11 left of it to 227 (a
// picture of the run giants_p3t_1). Four at 80 percent, 198 apart, leave 7 or 8 between them. Without player 4 players 1 and 2
// are left alone, and player 3 stands in the middle as ever.
void PlacePanels(uint8_t* base) {
  constexpr uint32_t kBoth = 0xFF00, kLeft = 0x6600, kMiddle = 0x7700, kWhole = 0x42C80000, kSmall = 0x42A00000;  // 100 and 80 as floats
  constexpr int32_t kApart = 198, kItemUp = -84, kItemUpWhole = -104;  // above panels of 80 and of 100 percent
  const auto panel = [&](uint32_t i) {
    const uint32_t container = Target(base, Item(base, g_players, i), "hud main container");
    return Is(base, container, kSprite) ? container : 0;
  };
  const bool row = Number(base, Item(base, g_players, 3), "playing") == 1 && panel(3);
  const bool third = !row && Number(base, Item(base, g_players, 2), "playing") == 1 && panel(2);
  static bool was_row = false;
  static int32_t was_up = 0;
  for (uint32_t i = 0; i < Count(base, g_players); ++i) {
    const uint32_t container = panel(i);
    if (!container) continue;
    if (row || was_row) {
      for (const uint32_t axis : {0u, 4u}) SetWord(base, container + kSpriteScale + axis, row ? kSmall : kWhole);
    }
    if (i < 2) continue;
    const uint32_t properties = Word(base, container + kSpriteProperties), now = properties & kBoth, wanted = row ? kLeft : kMiddle;
    if (now != wanted && (now == kLeft || now == kMiddle)) {
      SetWord(base, container + kSpriteProperties, (properties & ~kBoth) | wanted);
      REXLOG_INFO("Extra players: player {}'s panel {:08X} goes {}", i + 1, container, row ? "into the row" : "to the middle");
    }
    if (row || was_row) PlaceSprite(base, container, row ? kApart * int32_t(i - 1) : 0, 0);
  }
  // "Portal - Activate/Deactivate Item" (ops 100 to 115) puts the item's circle, 88 by 88, into the middle of the same line: where player 3's
  // panel is. So it stands above the panels from the third player on, as in Spyro's Adventure. A new item is a new circle at 0.
  const int32_t up = row ? kItemUp : third ? kItemUpWhole : 0;
  if (up || was_up) {
    const uint32_t reference = Find(base, g_portal_control);
    const uint32_t control = reference ? Target(base, Word(base, reference + 0x1C), "item control data") : 0;
    const uint32_t circle = Target(base, control, "item main container");
    if (Is(base, circle, kSprite)) PlaceSprite(base, circle, 0, up);
  }
  was_up = up;
  if (row != was_row) REXLOG_INFO("Extra players: the panels {}", row ? "stand in one row" : "are in their old places again");
  was_row = row;
}

// ---- 21. The rings on the ground ------------------------------------------------------------------------------------------

// "Minion - Create Player Marker" (B81CF508), each time a Skylander comes in, goes through all entries: it takes the old markers away and
// makes the actors "PlayerMarker" (the ring) and "PlayerMarkerGlow" (its glow, op 19 puts it into the entry). In the loop's turn 0 it adds
// "PlayerMarkerP1" and colours that and the glow FF9500 (ops 24 to 27), in turn 1 "PlayermarkerP2" and 0000FF (32 to 35), in the others
// nothing. These four are all the marker models there are in five memory pictures: no 3, no 4.
// Whether the op puts a glow into an entry: its path is "Current Player.Player Marker.PlayerMarkerGlow".
bool IsRingGlow(uint8_t* base, uint32_t path) {
  if (Count(base, path) != 3) return false;
  const uint32_t a = Item(base, path, 0), b = Item(base, path, 1), c = Item(base, path, 2);
  return a && b && c && Named(base, c + 0x1C, "PlayerMarkerGlow") && Named(base, b + 0x1C, "Player Marker") &&
         Named(base, a + 0x1C, "Current Player");
}

// Right after that op, in every turn: an extra player's glow that is there gets its colour, once more does no harm. An actor's colour is
// red, green, blue and alpha in the four bytes at +0xC8: the accessor BFBF0FEC's setter sub_821CC078 stores the four bytes of the
// script's colour there and does nothing else. The alpha stays, "Update Player Marker Alpha" looks after it. Only an actor of the class
// that player 1's glow has: his is made in turn 0.
void ColourRings(uint8_t* base) {
  constexpr uint32_t kColour = 0xC8;
  const auto glow = [&](uint32_t i) { return Target(base, Field(base, Item(base, g_players, i), "Player Marker"), "PlayerMarkerGlow"); };
  const uint32_t first = glow(0);
  for (const Extra& p : g_extras) {
    const uint32_t his = glow(p.index);
    if (!first || !his || Word(base, his) != Word(base, first)) continue;
    // Green and pink: Spyro's Adventure's light blue and yellow are close to this game's blue (player 2) and orange (player 1).
    const uint32_t value = p.Player() == 3 ? 0x40FF59 : 0xFF40E6;
    const uint32_t old = Word(base, his + kColour);
    if (old >> 8 == value) continue;
    SetWord(base, his + kColour, value << 8 | (old & 0xFF));
    REXLOG_INFO("Extra players: player {}'s ring {:08X} is {:06X} instead of {:06X}", p.Player(), his, value, old >> 8);
  }
}

// ---- 9. A place of his own ----------------------------------------------------------------------------------------------

// Whether the loop tries places around an actor: "loop value (8)", and one of the next ops sets the angle to 45 times this
// loop's turn (a set value with an expression whose right side, +0x10, is the loop itself). The two that place a player:
// "Portal - Enter Object" (op 126, around the first of "Minions") and "Portal - Minion Entry Find Safe Location" (op 5, around
// the level's start). Their angle ops lie 0x28 and 0x128 behind the loop.
bool LooksAround(uint8_t* base, uint32_t op) {
  for (uint32_t at = op + kLoopValueSize; at < op + 0x180; at += 4) {
    if (Word(base, at) != kSetValue) continue;
    const uint32_t angle = Word(base, at + 0x20);
    const uint32_t factor = Is(base, angle, kExpression) ? Word(base, angle + 0x10) : 0;
    if (Count(base, factor) == 1 && Item(base, factor, 0) == op) return true;
  }
  return false;
}

// The turn to start with. The game takes the first direction with floor: 0 degrees for everybody, and its rays do not see
// Skylanders, so player 3 stood on player 2 (run of 2026-12-24: both at -9.14 21.15, player 1 at -9.14 18.10). The step is 10
// feet along (sin, cos) of the angle in x and z (op "move" sub_821CD6B8, its +0x20 = 0: the world's axes), which is what
// those numbers show. The opposite side first; a direction that ends at another player is passed over. At a level's start
// the others may not stand there yet: then it is the opposite side. Player 4 starts a quarter turn from there: the level's start is
// not among the places that are tried from, so player 3 beside it would not be noticed.
uint32_t FreeTurn(uint8_t* base, const Extra& p) {
  constexpr float kStep = 3.048f, kNear = 1.5f, kEighth = 0.785398f;
  constexpr uint32_t kOrder[2][7] = {{4, 2, 6, 3, 5, 1, 7}, {2, 6, 4, 3, 5, 1, 7}};
  const auto& order = kOrder[p.index - 2];
  float x[3], z[3];
  uint32_t others = 0;
  for (uint32_t i = 0; i < std::min(Count(base, g_players), 4u); ++i) {
    const uint32_t actor = i == p.index ? 0 : Target(base, Item(base, g_players, i), "minion");
    if (!actor) continue;
    x[others] = rex::memory::load_and_swap<float>(base + actor + 0x3C);
    z[others++] = rex::memory::load_and_swap<float>(base + actor + 0x44);
  }
  for (const uint32_t turn : order) {
    const float dx = kStep * std::sin(kEighth * float(turn)), dz = kStep * std::cos(kEighth * float(turn));
    bool free = true;
    for (uint32_t from = 0; from < others; ++from) {
      for (uint32_t to = 0; to < others; ++to) free = free && std::hypot(x[from] + dx - x[to], z[from] + dz - z[to]) > kNear;
    }
    if (free) return turn;
  }
  return order[0];
}

}  // namespace

REX_HOOK_RAW(sub_821E2530) {
  uint32_t next = 0;
  const uint32_t op = ctx.r3.u32;
  if (!On() || !PlayersLoop(base, op, next)) {
    // 18. "Create Loaded Object" goes through the figures by number (ops 84 and 85): the count here, the figure in "set reference".
    const uint32_t turns = On() ? Word(base, op + 0x20) : 0;
    if (const uint32_t tags = Is(base, turns, kExpression) ? FiguresCounted(ctx, base, Word(base, turns + 8)) : 0) {
      return WithoutExtraFigures(__imp__sub_821E2530, ctx, base, tags);
    }
    __imp__sub_821E2530(ctx, base);
    // Eight turns still, from another one on: the angle goes past 360 degrees, nothing else in these loops uses the turn.
    if (g_placed && g_players && Word(base, op + 0x24) == 8 && Word(base, op + 0x1C) == 0 && LooksAround(base, op)) {
      const uint32_t turn = FreeTurn(base, *g_placed);
      SetWord(base, op + 0x1C, turn);
      SetWord(base, op + 0x24, turn + 8);
      REXLOG_INFO("Extra players: player {}'s place is looked for from {} degrees on", g_placed->Player(), 45 * turn);
      g_placed = nullptr;
    }
    return;
  }
  ++g_loops;
  MoveTicks();
  g_enters = g_exits = g_asked = g_placed = g_shares = g_awarded = g_aims_for = g_reconnects = nullptr;
  g_aims = Aim::kNone;
  // Before the loop itself: what the path resolver leaves behind is what any op before this one would have left.
  const uint32_t list = ListAt(ctx, base, Word(base, next + 0x20), 0);
  g_players = ExtraEntries(ctx, base, list) ? list : 0;
  for (Extra& p : g_extras) {
    const uint32_t entry = Item(base, g_players, p.index);
    p.controller = Number(base, entry, "playing") == 1 ? Target(base, entry, "controller") : 0;
    if (p.controller) p.pad = p.controller;
  }
  static bool told = false;
  if (g_players) {
    for (Extra& p : g_extras) {
      ForgetLostActor(ctx, base, p);
      KeepRecord(base, p);
      EvenSum(base, p);
    }
    OwnFigures(ctx, base);
    PlacePanels(base);
    LogLeastMemory(base);
    for (Extra& p : g_extras) AimCamera(ctx, base, p);
    LogPlayers(base);
  } else if (!told && !ListOf(base, list, "Player Joined Data")) {
    told = true;  // without this line a run could not tell "no list" from "nobody joined"
    REXLOG_WARN("Extra players: the players' loop {:08X} leads to {:08X}, which is not the players' list", op, list);
  }
  __imp__sub_821E2530(ctx, base);
  if (g_players && Word(base, op + 0x24) == 2) SetWord(base, op + 0x24, Count(base, g_players));
}

// "players playing" is asked for exactly 2 by the scripts' tests for co-op: it stays the count of players 1 and 2. "Portal -
// Join/Unjoin Player" finds the number by its name, and changes it right after it wrote the entry's "playing" (its ops 25 to
// 27 and 49 to 83). So when the number already says what those two entries say, the change was for player 3 and is left out.
// Neither op has anything to do with the script's flow: both just return.
namespace {

bool CountedAlready(uint8_t* base, uint32_t op) {
  if (Count(base, g_players) < 3) return false;
  const uint32_t path = Word(base, op + 0x1C);
  const uint32_t item = Count(base, path) == 1 ? Item(base, path, 0) : 0;
  if (!Is(base, item, kFindVariable) || !Named(base, item + 0x24, "players playing")) return false;
  const uint32_t number = Word(base, item + kFoundVariable);
  if (!Is(base, number, kNumber)) {
    REXLOG_WARN("Extra players: 'players playing' leads to {:08X}, which is no number", number);
    return false;
  }
  const int32_t value = int32_t(Word(base, number + 0x20));
  const int32_t first = Number(base, Item(base, g_players, 0), "playing");
  const int32_t second = Number(base, Item(base, g_players, 1), "playing");
  const bool counted = value == first + second;
  REXLOG_INFO("Extra players: 'players playing' is {}, players 1 and 2 play {} and {}: {}", value, first, second,
              counted ? "left as it is" : "the game changes it");
  return counted;
}

}  // namespace

REX_HOOK_RAW(sub_821E1208) {
  if (On() && CountedAlready(base, ctx.r3.u32)) return;
  __imp__sub_821E1208(ctx, base);
}

REX_HOOK_RAW(sub_821E1348) {
  if (On() && CountedAlready(base, ctx.r3.u32)) return;
  __imp__sub_821E1348(ctx, base);
}

// ---- 2. "Last" is player 2 ----------------------------------------------------------------------------------------------

namespace {

// Whether a list holds just the players' entries, in their order: the players' list itself, or a copy. Scripts work on copies
// as well: "Game - Get Player Joined Data (OLD)" adds the whole list to "return joined data" (its op 22), which "Activate/
// Deactivate Minion" (ops 191 and 192) and the leash ("New Player Joined Data Set") then ask for the last one. Adding a list
// to an empty one copies it in order (sub_821D3C78).
bool AllPlayers(uint8_t* base, uint32_t list) {
  const uint32_t count = Count(base, g_players);
  if (count < 3 || Count(base, list) != count) return false;
  if (list == g_players) return true;
  for (uint32_t i = 0; i < count; ++i) {
    const uint32_t entry = Item(base, g_players, i);
    if (!entry || Item(base, list, i) != entry) return false;
  }
  return true;
}

}  // namespace

REX_HOOK_RAW(sub_821D4938) {
  const uint32_t list = ctx.r3.u32;
  if (!On() || !g_players || !AllPlayers(base, list)) return __imp__sub_821D4938(ctx, base);
  const Extra* last = g_last;
  // 19. In that macro, and in the one it calls: a macro's parameters are worked out when it runs already.
  if (!last && g_shares) {
    const uint32_t running = Word(base, kRunningMacro);
    if (running == g_shares_in || (Object(running) && Word(base, running + kMacroBefore) == g_shares_in)) last = g_shares;
  }
  // The function reads items[count - 1] and asks that entry for itself; nothing in between looks at the list.
  const uint32_t count = Count(base, list);
  SetWord(base, list + 8, last ? last->index + 1 : 2);
  __imp__sub_821D4938(ctx, base);
  SetWord(base, list + 8, count);
}

namespace {

// Whether a path is just the accessor "second controller".
bool IsSecondController(uint8_t* base, uint32_t path) {
  const uint32_t accessor = Count(base, path) == 1 ? Item(base, path, 0) : 0;
  return accessor && Word(base, accessor + 0x14) == kSecondControllerGetter;
}

// An op's execute, with an extra player's controller as the second one while it runs. False when his has no index of the game's four:
// then it ran as it is.
bool WithController(GuestFunction function, PPCContext& ctx, uint8_t* base, Extra& p) {
  const uint32_t index = Object(p.controller) ? Word(base, p.controller + kControllerIndex) : 4;
  if (index > 3) {
    function(ctx, base);
    return false;
  }
  const uint32_t second = Word(base, kSecondController);
  SetWord(base, kSecondController, index);
  function(ctx, base);
  SetWord(base, kSecondController, second);
  return true;
}

// An op, with an extra player's actor behind "Minion - Player 2" while it runs. The getter (sub_821D6FC8) takes the pointer at
// +0x1C and goes on in that object, and the op holds a reference of its own to it: a pointer swapped and put back stays
// counted right. The place an actor reference keeps next to its pointer is copied from the actor (setter sub_821D73B0).
void WithActor(GuestFunction function, PPCContext& ctx, uint8_t* base, Extra& p, uint32_t reference) {
  const uint32_t second = Word(base, reference + 0x1C);
  SetWord(base, reference + 0x1C, Kept(base, p, kActorSlot));
  function(ctx, base);
  SetWord(base, reference + 0x1C, second);
}

}  // namespace

// "Game - Activate/Deactivate Minion" asks first whether its parameter "player", a controller, is player 1's, else it takes
// the last entry. So the answer to that check says whose Skylander is made or removed. It holds for the rest of the
// macro (no script runs in between) and ends with the players' next loop.
REX_HOOK_RAW(sub_821D7948) {
  if (!On() || !AnyPlays()) return giantsrecomp::StoreChecksReference(ctx, base);
  const uint32_t op = ctx.r3.u32, left = Word(base, op + 0x1C), right = Word(base, op + 0x24);
  if (IsTether(base, left)) {
    for (Extra& p : g_extras) {
      if (p.controller) Hold(base, p);
    }
  }
  // 19. "Did player 2's actor collect it?" (op 6): yes for an extra player's, and the last player it takes then is he (op 7).
  if (const uint32_t second = PathIs(base, left, "minion") ? SecondActor(base, right) : 0;
      second && RunningMacro(base) == Macro::kAwardsExperience) {
    Extra* const p = ByKept(base, kActorSlot, ObjectAt(ctx, base, left));
    if (p && EarnsForHimself(base, *p)) {
      g_awarded = p;
      return WithActor(giantsrecomp::StoreChecksReference, ctx, base, *p, second);
    }
  }
  // 14. The first "is it the second controller's?" has player 2's actor reference behind it, then its camera target (op 242).
  if (const uint32_t next = op + kCheckSize; g_enters && Word(base, next) == kSetReference &&
                                             IsSecondController(base, right) && SecondActor(base, Word(base, next + 0x1C))) {
    const uint32_t position = Word(base, kScriptPosition);
    const uint32_t control = CameraControl(base), defs = Field(base, control, "cam target defs");
    const bool can = SetList(base, defs) != 0;
    if (can) {
      WithController(giantsrecomp::StoreChecksReference, ctx, base, *g_enters);
    } else {
      giantsrecomp::StoreChecksReference(ctx, base);
    }
    const uint32_t after = Word(base, kScriptPosition);
    if (can && after == position) {
      g_aims = Aim::kReference;
      g_aims_for = g_enters;
    } else {
      REXLOG_WARN("Extra players: player {} did not get a camera target: {}, camera control {:08X}, its 'cam target defs' {:08X} "
                  "with list {:08X}, script position {:08X} then {:08X}, compared {:08X} with his controller {:08X}",
                  g_enters->Player(), can ? "the check failed" : "no list of targets", control, defs,
                  Is(base, defs, kSet) ? Word(base, defs + kSetList) : 0, position, after, Word(base, kCheckedObject), g_enters->controller);
    }
    return;
  }
  // 11. "Else, is it the second controller's?", asked twice for the Skylander that is made; the one with a "find subset" behind
  // it gives out player 2's targeting set (op 414).
  if (g_enters && Word(base, op + kCheckSize) == kFindSubset && IsSecondController(base, right)) {
    const uint32_t position = Word(base, kScriptPosition);
    WithController(giantsrecomp::StoreChecksReference, ctx, base, *g_enters);
    REXLOG_INFO("Extra players: player {}'s Skylander {} player 2's targets", g_enters->Player(),
                Word(base, kScriptPosition) == position ? "gets" : "did not get");
    return;
  }
  giantsrecomp::StoreChecksReference(ctx, base);
  if (PathIs(base, left, "player")) g_enters = ByController(Word(base, kCheckedObject));
  // 8. "Is this actor player 1's?", either way round, asked for an extra player's actor: the "else" behind it means player 2.
  if (PlayerActor(base, right, "Minion - Player 1")) {
    g_asked = ByKept(base, kActorSlot, Word(base, kCheckedObject));
    g_asked_at = op;
  } else if (PlayerActor(base, left, "Minion - Player 1")) {
    g_asked = ByKept(base, kActorSlot, ObjectAt(ctx, base, right));
    g_asked_at = op;
  }
}

// ---- 2., 5. and 6. The scripts' "set reference" ------------------------------------------------------------------------

namespace {

// "Portal - Exit Object" sets "joined scr" to portal control data.player joined data[input loaded data.owner] (its op 14).
bool ExitFindsPlayer(uint8_t* base, uint32_t op) {
  if (!PathIs(base, Word(base, op + 0x1C), "joined scr") ||
      !PortalControlPathIs(base, Word(base, op + 0x20), "player joined data")) {
    return false;
  }
  const uint32_t index = Word(base, op + 0x24);
  const uint32_t path = Is(base, index, kExpression) ? Word(base, index + 8) : 0;
  if (Count(base, path) != 2) return false;
  const uint32_t a = Item(base, path, 0), b = Item(base, path, 1);
  return a && b && Named(base, a + 0x1C, "input loaded data") && Named(base, b + 0x1C, "owner");
}

}  // namespace

REX_HOOK_RAW(sub_821D8408) {
  if (!On() || !g_players || !Which([&](const Extra& p) { return p.controller || Kept(base, p, kObjectSlot); })) {
    return __imp__sub_821D8408(ctx, base);
  }
  const uint32_t op = ctx.r3.u32, target = Word(base, op + 0x1C), source = Word(base, op + 0x20);

  if (const uint32_t tags = FiguresCounted(ctx, base, source)) return WithoutExtraFigures(__imp__sub_821D8408, ctx, base, tags);  // 18.
  if (g_reconnects && PathIs(base, source, "connect tag")) Reconnected(base);
  if (IsRingGlow(base, target)) {
    __imp__sub_821D8408(ctx, base);
    return ColourRings(base);
  }

  if (g_awarded && PathIs(base, target, "joined data")) {
    g_last = g_awarded;
    __imp__sub_821D8408(ctx, base);
    g_last = nullptr;
    static uint32_t told = 0;
    if (told++ < 5) REXLOG_INFO("Extra players: experience for player {}'s figure", g_awarded->Player());
    g_awarded = nullptr;
    return;
  }
  // 19. The sharing macro takes the last player's sum (op 5) before it asks who has less.
  if (PathIs(base, target, "P2 XP Val") && RunningMacro(base) == Macro::kSharesExperience) {
    int32_t least = Number(base, Item(base, g_players, 1), "Co-Op XP this session");
    g_shares = nullptr;
    g_shares_in = Word(base, kRunningMacro);
    for (Extra& p : g_extras) {
      const uint32_t entry = Item(base, g_players, p.index);
      const int32_t his = Number(base, entry, "Co-Op XP this session");
      if (!EarnsForHimself(base, p) || !Target(base, entry, "minion") || his >= least) continue;
      least = his;
      g_shares = &p;
    }
  }

  // 9. Whose place is looked for next: "Portal - Exit Object", "Portal - Respawn Player" and "Game - Init Minions in Level"
  // set "joined scr" to the player's entry (ops 14, 8 and 141), "Portal - Enter Object" sets the entry's "loaded data" to the
  // object that enters (op 74).
  if (PathIs(base, target, "joined scr")) {
    const bool exits = ExitFindsPlayer(base, op);
    __imp__sub_821D8408(ctx, base);
    g_placed = ByEntry(base, ObjectAt(ctx, base, target));
    if (!exits) return;
    g_exits = g_placed;
    if (g_exits) {
      if (!g_exits->controller) g_exits->controller = g_exits->pad;  // for the check of "player" that follows, until the next loop
      REXLOG_INFO("Extra players: player {} leaves the field, actor {:08X}", g_exits->Player(), Kept(base, *g_exits, kActorSlot));
    }
    return;
  }
  if (PathIs(base, source, "input loaded data")) {
    __imp__sub_821D8408(ctx, base);
    g_placed = ByKept(base, kObjectSlot, ObjectAt(ctx, base, source));
    return;
  }

  if (AnyPlays() && PathIs(base, target, "game cam info")) {
    __imp__sub_821D8408(ctx, base);
    const uint32_t info = ObjectAt(ctx, base, target);
    for (Extra& p : g_extras) WeighCamera(base, p, info);
    return;
  }

  // 8. The "else" right behind "is this actor player 1's?" (sub_821D7948 above; 0xB0 and 0x70 behind it in the two scripts)
  // takes the second controller. Scripts that ask the same for other reasons have no such op there.
  if (g_asked && op - g_asked_at < 0x100 && IsSecondController(base, source)) {
    const bool done = WithController(__imp__sub_821D8408, ctx, base, *g_asked);
    REXLOG_INFO("Extra players: player {}'s Skylander {} controller {:08X}", g_asked->Player(), done ? "listens to" : "did not get",
                g_asked->controller);
    g_asked = nullptr;
    return;
  }

  if (g_exits) {
    Extra& p = *g_exits;
    // Its ops 35 and 36: "Actor Scratch G1" gets the actor, "controller scr" the controller, which then goes into
    // "Activate/Deactivate Minion" as "player".
    if (const uint32_t second = SecondActor(base, source)) return WithActor(__imp__sub_821D8408, ctx, base, p, second);
    if (PathIs(base, target, "controller scr")) {
      g_exits = nullptr;
      if (!IsSecondController(base, source) || !WithController(__imp__sub_821D8408, ctx, base, p)) {
        REXLOG_WARN("Extra players: player {}'s controller {:08X} was not handed on", p.Player(), p.controller);
      }
      return;
    }
  }

  if (!g_enters) return __imp__sub_821D8408(ctx, base);
  Extra& p = *g_enters;

  // "Activate/Deactivate Minion" for an extra player. Its ops 36 and 37: "actor scratch" gets the player's old actor, which it then
  // takes off the field, and the named reference is cleared.
  if (const uint32_t second = SecondActor(base, source); second && PathIs(base, target, "actor scratch")) {
    return WithActor(__imp__sub_821D8408, ctx, base, p, second);
  }
  if (SecondActor(base, target)) {
    if (g_aims == Aim::kReference) {  // op 243: the reference stays player 2's, this one's actor is known since op 192
      g_aims = Aim::kNumber;
      return;
    }
    Keep(ctx, base, p, kActorSlot, 0);
    return;
  }
  // Its two ways to the entry: "joined scratch" is set to it, and "return joined data.<last>.minion" gets the new actor
  // (ops 191 and 192). Players 1 and 2 have the same actor in the named references (ops 229 and 243), an extra player has it here.
  const uint32_t item = Item(base, target, 0);
  const bool returned = item && Named(base, item + 0x1C, "return joined data");
  g_last = returned || (item && Named(base, item + 0x1C, "joined scratch")) ? &p : nullptr;
  __imp__sub_821D8408(ctx, base);
  g_last = nullptr;
  const uint32_t field = returned && Count(base, target) == 3 ? Item(base, target, 2) : 0;
  if (field && Named(base, field + 0x1C, "minion")) {
    const uint32_t actor = Target(base, Item(base, g_players, p.index), "minion");
    Keep(ctx, base, p, kActorSlot, actor);
    REXLOG_INFO("Extra players: player {}'s Skylander is actor {:08X}", p.Player(), actor);
  }
}

// ---- 7. The level change ------------------------------------------------------------------------------------------------

// Four scripts walk "portal control data.loaded objects": the clean-up at a level change and the switch to the title screen
// (both let each object leave), "Init Minions in Level" (does something for items only) and the tuning macro (takes the first
// that fits). The op copies the list while it runs, so the objects of players 3 and 4 have to be in it no longer than that. One that
// is on its way to the field is in it anyway.
REX_HOOK_RAW(sub_821D5468) {
  if (g_aims == Aim::kNumber) NumberCamera(base, *g_aims_for);
  if (const uint32_t tags = On() && g_players ? FiguresCounted(ctx, base, Word(base, ctx.r3.u32 + 0x20)) : 0) {
    return WithoutExtraFigures(__imp__sub_821D5468, ctx, base, tags);  // 18.
  }
  const uint32_t path = On() && g_players ? Word(base, ctx.r3.u32 + 0x20) : 0;
  // Accolades: the loop goes through players 1 and 2, and through the others only with a figure of their own. It makes its copy of the
  // list before the first turn.
  if (path && RunningMacro(base) == Macro::kAccolades && PortalControlPathIs(base, path, "player joined data") &&
      Count(base, g_players) >= 3 && ListAt(ctx, base, path, 0) == g_players) {
    const Without copies(base, g_players, [&](uint32_t entry) {
      Extra* const p = ByEntry(base, entry);
      return p && !HasOwnAccolades(base, *p);
    });
    return __imp__sub_821D5468(ctx, base);
  }
  if (path && Count(base, g_players) >= 3 && RunningMacro(base) == Macro::kClearsForFight && ListAt(ctx, base, path, 0) == g_players) {
    const Without absent(base, g_players, [&](uint32_t entry) {
      Extra* const p = ByEntry(base, entry);
      return p && !p->controller;
    });
    return __imp__sub_821D5468(ctx, base);
  }
  if (!path || !PortalControlPathIs(base, path, "loaded objects") || !Which([&](const Extra& p) { return Kept(base, p, kObjectSlot) != 0; })) {
    return __imp__sub_821D5468(ctx, base);
  }
  const uint32_t objects = ListAt(ctx, base, path, 0);
  if (!ListOf(base, objects, "Portal Loaded Data") || Count(base, objects) < 3 || Count(base, objects) > 4) {
    return __imp__sub_821D5468(ctx, base);
  }
  With all(base, objects);
  for (const Extra& p : g_extras) {
    const uint32_t object = Kept(base, p, kObjectSlot);
    if (Number(base, object, "entered") != 1 || Contains(base, objects, object)) continue;
    if (all.Add(object)) REXLOG_INFO("Extra players: player {}'s object {:08X} goes with the portal's three", p.Player(), object);
  }
  __imp__sub_821D5468(ctx, base);
}

// ---- 3. The portal sees two players -------------------------------------------------------------------------------------

REX_HOOK_RAW(sub_821E2720) {
  if (!On() || !g_players) return __imp__sub_821E2720(ctx, base);
  const uint32_t op = ctx.r3.u32, path = Word(base, op + 0x1C);
  if (PortalPathIs(base, path, "loaded objects", "changed")) OfferCopy(ctx, base, op);
  if (const uint32_t tags = FiguresCounted(ctx, base, path)) return WithoutExtraFigures(__imp__sub_821E2720, ctx, base, tags);  // 18.
  uint32_t object = 0;
  Extra* whose = nullptr;
  if (const uint32_t objects = ReconnectsHis(ctx, base, path, whose, object)) {  // 18.
    With his(base, objects);
    if (his.Add(object)) g_reconnects = whose;
    return __imp__sub_821E2720(ctx, base);
  }
  // The scripts change between character places 0 and 1: they do not see what is loaded into the others.
  if (const uint32_t streams = StartsAt(base, path, "Level Stream Tracking", "level streams loaded");
      streams && RunningMacro(base) == Macro::kPicksPlace) {
    const Without others(base, streams, [&](uint32_t stream) {
      return Number(base, stream, "type") == 0 && Number(base, stream, "slot") >= 2;
    });
    return __imp__sub_821E2720(ctx, base);
  }
  // One figure for each playing entry is what "Num Tags = Num Players", "Too Many Minions" and "P2 Need A Minion" ask for.
  // The subset is a list of its own, made while the op runs.
  const uint32_t players = g_players, count = Count(base, players);
  // Players 1 and 2 leave as in a game for two; for the others the title screen is the way out.
  const bool leaves = count >= 3 && RunningMacro(base) == Macro::kUpdatesScreen &&
                      PortalPathIs(base, path, "player joined data", "playing", "manage portal data");
  if (count < 3 || (!leaves && !PortalPathIs(base, path, "player joined data", "playing"))) {
    return __imp__sub_821E2720(ctx, base);
  }
  SetWord(base, players + 8, 2);
  __imp__sub_821E2720(ctx, base);
  SetWord(base, players + 8, count);
}

// ---- 17. Room for a figure of his own -----------------------------------------------------------------------------------

// A place for a character takes 2.2 MB of data and 8 MB of pictures, one for an outfit 0.1 and 0.4 (the records above). In five
// memory pictures with two places the pools have 62 and 36 MB free at the fullest; five places take 6.6 and 24 MB of that
// (LogLeastMemory says what is left). The counts are changed in the table that was just made, not in the exe's records; the scripts ask
// for a place by kind and number (sub_8217D548), so the later kinds may move up. Four characters, not three: a hat goes into the
// outfit place with its character's number, and outfit place 2 is the levels' own ("Portal - Load Hat"), so player 3's number will be 3.
// With player 4 there are three for the two of them, so that each can change (FreePlace).
REX_HOOK_RAW(sub_8223DD20) {
  constexpr uint32_t kPlaces = 0x24, kContexts = 0x28;
  const uint32_t wanted = Seats() + 1;
  const uint32_t result = ctx.r3.u32;
  __imp__sub_8223DD20(ctx, base);
  if (!On()) return;
  const uint32_t kinds = Word(base, result);
  for (uint32_t i = 0; i < Count(base, kinds); ++i) {
    const uint32_t kind = Item(base, kinds, i);
    if (!kind || (!Named(base, kind + 8, "character") && !Named(base, kind + 8, "outfit"))) continue;
    const uint32_t places = Word(base, kind + kPlaces);
    if (places != 2 && places != 3) continue;
    SetWord(base, kind + kPlaces, wanted);
    Call(sub_82276920, ctx, base, kind + kContexts, wanted);
    if (Named(base, kind + 8, "character")) g_room = wanted;
    REXLOG_INFO("Extra players: kind {} has {} places instead of {}", i, wanted, places);
  }
}

REX_HOOK_RAW(sub_8217D860) {
  if (!On()) return __imp__sub_8217D860(ctx, base);
  LogPools(ctx, base, "before the places");
  __imp__sub_8217D860(ctx, base);
  LogPools(ctx, base, "after them");
}
