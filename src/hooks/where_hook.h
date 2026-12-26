// Where the player is, for problem reports: the level and player 1's position (where_hook.cpp).

#pragma once

#include <filesystem>
#include <string>

namespace giantsrecomp {

// Names the level after the level file the game opened last (skylanders-portal dev/where.h),
// spelled as in <game data>\level.
void InstallWhere(const std::filesystem::path& game_data_root, const std::filesystem::path& user_data_root);

// The adventure level (any Level_ but the hub stages: the story and the expansions) the player was in last, also after
// the ship began to load; empty before the first. Any thread.
std::string LastAdventureLevel();

}  // namespace giantsrecomp
