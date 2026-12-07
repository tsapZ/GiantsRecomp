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

}  // namespace giantsrecomp::ap
