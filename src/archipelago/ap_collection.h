// Collectibles picked up, from the game's own scripts, as Archipelago checks (ap_collection.cpp).

#pragma once

#include <cstdint>

namespace giantsrecomp::ap {

// From the parameter value hook (nightmare_hook.cpp, 0x821C8990): `value` about to be bound to
// `param`. Cheap for every other parameter.
void CollectionParameterValue(uint8_t* base, uint32_t param, uint32_t value);

// From the set-value hook (health_hook.cpp): `target` the variable about to be set. A chest's
// script uses no collection macro; its "Treasure Sequence State" is first set when it opens.
void CollectionAssignment(uint8_t* base, uint32_t target);

}  // namespace giantsrecomp::ap
