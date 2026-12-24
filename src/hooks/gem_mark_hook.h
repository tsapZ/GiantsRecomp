#pragma once

// A question mark in the Soul Gems while they bring random Skylanders (gem_mark_hook.cpp).

#include <cstdint>
#include <filesystem>

namespace giantsrecomp {

// The disc's files, for the question mark. Before the game runs.
void InstallGemMark(const std::filesystem::path& rom_dir);

// Once a frame on the script thread (where_hook.cpp).
void GemMarkFrame(uint8_t* base);

}  // namespace giantsrecomp
