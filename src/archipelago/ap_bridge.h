// The link to the Skylanders Giants Client (skylanders-giants-ap client.py), which talks to the
// Archipelago server. The two share plain text files in <user data>\Archipelago:
//
//   session.txt         the client: the slot it connected ("key<TAB>value": seed, slot, player, folder,
//                       connected, slot_data.<option>).
//   <folder>\checks.txt  the game (ap_state.h): the checks found.
//   <folder>\items.txt   the client: every item received, "index, item id, name, sender, location, flags".
//   <folder>\scouts.txt  the client: what each of this slot's locations holds, "location, item, player, flags".
//   <folder>\messages.txt the client: "sent<TAB>item<TAB>player<TAB>flags" when a check here sent an item away.
//   game.txt            the game: "running" 1/0, "heartbeat" (Unix ms, once a second), "folder", so the
//                       client can say whether the game is there.
//   <folder>\shown.txt   the game: how many items and message bytes were shown already, so a restart
//                        doesn't show them again.
//
// A thread reads them twice a second; the client writes each whole (a temporary file renamed over
// the old one), so a read never sees half a file. Off unless `archipelago` is on.

#pragma once

#include <cstdint>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <string_view>

namespace giantsrecomp::ap {

// A pop-up for the player: "Received" Bouncer "from Friend".
struct Popup {
  enum class Kind { kReceived, kSent, kFound };
  Kind kind = Kind::kReceived;
  std::string item;    // the item's name
  std::string player;  // who sent it, or who it went to; empty for the slot's own find
  bool progression = false;
};

// Starts the reading thread (nothing while `archipelago` is off). `popup_ready` is called (on that
// thread) whenever NextPopup has something new.
void InstallBridge(const std::filesystem::path& user_data_root, std::function<void()> popup_ready);
void StopBridge();

// Whether the client says it is connected to the server now.
bool ClientConnected();

// The received items: whether `name` arrived, and how often. Any thread.
bool HasItem(std::string_view name);
int ItemCount(std::string_view name);

// Gold and XP items ("Gold (250)", "XP (500)"): paid out with the game's next gold pickup or XP award
// (multiplier_cheats_hook.cpp), so the game adds and saves them to the Skylander as its own. Whether any
// is waiting (cheap, any thread), and taking all of it (marked paid, kept in shown.txt).
bool RewardsPending();
int64_t TakeGold();
int64_t TakeXp();

// Gold and XP Boosts received: each raises all gold and XP the game gives by 1%. Cheap, any thread.
int Boosts();

// The level cap (slot_data.level_cap with its Level Cap Increase items), 0 when off. Cheap, any thread.
int LevelCap();

// A slot_data value from session.txt ("" when there is none).
std::string SlotData(std::string_view key);

// The oldest pop-up not taken yet. Any thread.
std::optional<Popup> NextPopup();

// What one of this slot's locations holds, from scouts.txt (for the game's own pick-up pop-ups).
struct Scout {
  std::string item;
  std::string player;
  bool own = false;  // the item is for this slot
};
std::optional<Scout> Scouted(int64_t location);

// The figure lock (portal_rex/run_rules.h SetOutsideLock): a figure Archipelago knows is locked until
// its item arrives (a paint-only variant with its base figure). A figure the APWorld doesn't list
// (by its toy id at all) is always locked; nothing is locked before the client first connected a slot.
bool FigureLocked(uint16_t toy, uint16_t variant, bool german, std::string* why);

}  // namespace giantsrecomp::ap
