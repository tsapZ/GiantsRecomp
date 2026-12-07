// Collectibles picked up, from the game's own scripts, as Archipelago checks (ap_collection.cpp).

#pragma once

#include <cstdint>

namespace giantsrecomp::ap {

// From the parameter value hook (nightmare_hook.cpp, 0x821C8990): `value` about to be bound to
// `param`. Cheap for every other parameter.
void CollectionParameterValue(uint8_t* base, uint32_t param, uint32_t value);

}  // namespace giantsrecomp::ap
