// The level cap (ap_bridge.h LevelCap): an XP award that would take the Skylander on the portal past
// the cap's top XP is cut to what fits, and none is given once it is there.

#pragma once

namespace giantsrecomp::ap {

// The part of an XP award (the XP the Skylander would get) that may be given now. The figures on the
// emulated portal hold the XP the game wrote last (it writes at area changes), so the awards given
// since are counted on top, per figure, until its XP on the portal changes. With several Skylanders on
// the portal the highest counts. `award` itself when there is no cap or no figure to read.
double CapXpAward(double award);

}  // namespace giantsrecomp::ap
