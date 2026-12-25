#pragma once

// The game's own pictures for the portal menu: the collection screen's portraits of every
// Skylander, sidekick and magic item, and the element symbols, read from the disc's archives (see
// toy_portraits.cpp).

#include <cstdint>
#include <filesystem>
#include <memory>

namespace skylanders {
struct FigureImage;
}

namespace giantsrecomp {

// Loads the pictures from the game's files in `rom_dir` on a background thread and registers the
// portal menu's figure and art picture providers. Until they are loaded (or if they can't be read)
// the menu draws its own symbols. Call once.
void InstallToyPortraits(const std::filesystem::path& rom_dir);

// The pictures of the game's Soul Gems for the shop page (art keys "soulgem:frame" and "soulgem:<toy id>"), read once on a
// background thread; asked for when the hub's seller is made, since they lie in the big level archives.
void LoadSoulGemPictures();

// A figure's portrait, null while the pictures are being read or when there is none.
std::shared_ptr<const skylanders::FigureImage> PortraitOf(uint16_t id, uint16_t variant);

}  // namespace giantsrecomp
