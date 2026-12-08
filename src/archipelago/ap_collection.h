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

// From the value store hook (health_hook.cpp ScriptStoreValueHook, 0x821E4328 in sub_821E42D8): an
// evaluated value about to be stored, its 4 bytes at `cell`, its type descriptor `type`, into
// `target` (of type `target_type`). Reads a hat's id, and for a pickup whose check was sent already
// turns the game's "collected?" question (-1) into 1, so the pickup doesn't appear again.
void CollectionValueStored(uint8_t* base, uint32_t cell, uint32_t type, uint32_t target, uint32_t target_type);

// From the use-macro hook (soul_gem_hook.cpp, sub_821C4490), before the macro runs: true when it
// is to be left out. With `archipelago_keep_local_rewards` off (the default), a hat or a Soul Gem picked
// up is only a check: its save write ("Save - Collection Get/Set Internal" right after the hat's or the
// Champion Token's "collected" 1) and its pop-up ("UI - Theatrical Report - Hat - Create", "... - Soul
// Gem - Create") don't run, so the game neither grants it nor shows it. The item comes from the
// multiworld instead.
bool SkipMacro(uint8_t* base, uint32_t def);

}  // namespace giantsrecomp::ap
