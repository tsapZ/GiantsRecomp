// A log of the game's script macros that collect things, to find the signal each check needs
// (developer setting archipelago_script_trace, off). Reads only.

#pragma once

#include <cstdint>

namespace giantsrecomp::ap {

// From the use-macro hook (soul_gem_hook.cpp): `def` the macro's definition (name pointer at +8).
void TraceMacroUse(uint8_t* base, uint32_t def);

// From the parameter hook (level_finish_hook.cpp): `param` a parameter being bound (its name at
// +0x1C, its macro at +0x38).
void TraceParameter(uint8_t* base, uint32_t param);

// From the parameter value hook (nightmare_hook.cpp, 0x821C8990): `value` the ValueRHSVariant
// about to be bound to `param`. Logs the literal (a Get/Set macro's "collected" -1 reads, other
// values write) or the variable it comes from.
void TraceParameterValue(uint8_t* base, uint32_t param, uint32_t value);

// From the set-value hook (health_hook.cpp ScriptAssignEntryHook, sub_821E42D8): `target` the
// variable about to be set. Logs the variables whose names speak of chests, hats, scrolls and the
// other pickups (a chest's script keeps its count in variables and uses no collection macro).
void TraceAssignment(uint8_t* base, uint32_t target);

}  // namespace giantsrecomp::ap
