// A shop character in the hub (seller_hook.cpp), behind run_seller, off by default. All on the game's thread.

#pragma once

#include <cstdint>
#include <string>

#include <rex/ppc/context.h>

namespace giantsrecomp {

// Before the script system's update (where_hook.cpp), every frame: the level, and whether its player has been put in his
// place and nothing loads.
void SellerFrame(PPCContext& ctx, uint8_t* base, const std::string& level, bool settled);

// The update of one actor (player_place_hook.cpp): before it, true for the seller himself, then SellerActorDone after it.
bool SellerActor(uint8_t* base, uint32_t actor);
void SellerActorDone();

// The script op `op` sets the reference kept in the structure at `where` to `source` (health_hook.cpp).
void SellerReference(uint8_t* base, uint32_t where, uint32_t source, uint32_t op);

}  // namespace giantsrecomp
