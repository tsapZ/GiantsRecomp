// The run's shop in the game's own shop menu, Auric's (shop_store_hook.cpp). All on the game's thread.

#pragma once

#include <cstdint>

#include <rex/ppc/context.h>

namespace giantsrecomp {

// An actor of the hub (seller_hook.cpp, every frame while the seller is wanted): the real Auric has the list of the shop's items.
void StoreActor(uint8_t* base, uint32_t actor);

// The seller `actor` was talked to by `player`: true when the game's shop opens for this visit. His script then has to go on as after
// a press on the real one.
bool StoreOpens(uint8_t* base, uint32_t actor, uint32_t player, uint32_t visit);

// Every frame in the hub; outside of it (`hub` false) the shop is over.
void StoreFrame(uint8_t* base, bool hub);

// The player in the shop as a bit, 0 for none. The game hides their Skylander while its menu is up.
uint32_t StoreVisitor();

// The scripts' use of a macro (sub_821C4490, soul_gem_hook.cpp): true when it is left out.
bool StoreUses(uint8_t* base, uint32_t op);

// The scripts' check of a reference (sub_821D7948), the game's own with the shop's part around it.
void StoreChecksReference(PPCContext& __restrict ctx, uint8_t* base);

// After the scripts' check of a value (sub_821E2438, seller_hook.cpp); `before`: the script's position before it.
void StoreChecked(PPCContext& ctx, uint8_t* base, uint32_t op, uint32_t before);

}  // namespace giantsrecomp
