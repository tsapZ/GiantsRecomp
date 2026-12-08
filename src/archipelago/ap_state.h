// The Archipelago side of the game (skylanders-giants-ap): the checks the game's own signals send,
// kept on disk until a client hands them to the server. Off unless `archipelago` is on.
//
// The hooks only call the functions below; they know nothing of the network. The checks found are
// kept in the connected slot's folder, <user data>\Archipelago\<seed>_<slot>\checks.txt (one
// "id<TAB>name" per line; <user data>\Archipelago\checks.txt before any client ever connected), so a
// check found while the client is away is sent once it is back: the server takes a location sent
// twice as one.

#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include "archipelago/ap_ids.h"

namespace giantsrecomp::ap {

// Reads the checks found so far; before the game runs.
void Install(const std::filesystem::path& user_data_root);

// The slot the client connected (ap_bridge.h): checks are kept in <folder>\checks.txt from now on,
// and the ones found so far for it are read from there. Any thread.
void UseFolder(const std::filesystem::path& folder);

// Whether the game is played for Archipelago (the setting `archipelago`).
bool Enabled();

// The chapter (story or adventure pack) a level file belongs to, or null.
const Chapter* ChapterOfLevel(std::string_view level);

// A location's id by its APWorld name, or 0.
int64_t LocationId(std::string_view name);

// A location was reached: recorded once (any later call is ignored) and logged. Any thread. False
// when the name isn't an APWorld location (logged as a warning: the two sides disagree).
bool Check(std::string_view location);

// The game's signals, as the hooks see them; each turns into its check.
void LevelFinished(std::string_view level);        // "<chapter>: Complete"
void SoulGemPickedUp(std::string_view level);      // "<chapter>: Soul Gem"
void AchievementUnlocked(uint32_t id);              // "Achievement: <name>" (Achievementsanity)

// Whether a location (by name) was checked already. Any thread.
bool IsChecked(std::string_view location);

// Which location a pickup with an id of its own (a hat: its hat id) filled in a level, kept in the slot's
// pickups.txt ("level<TAB>id<TAB>location"), so the same pickup is known as checked when the level asks
// again whether it was collected. Any thread.
void RememberPickup(std::string_view level, int32_t id, std::string_view location);
std::string PickupLocation(std::string_view level, int32_t id);

// Every location id checked so far, in the order found. Any thread.
std::vector<int64_t> CheckedLocations();

}  // namespace giantsrecomp::ap
