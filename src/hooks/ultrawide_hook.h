#pragma once

#include <cstdint>

// Ultrawide field of view (src/hooks/ultrawide_hook.cpp).

namespace giantsrecomp {

// True when ultrawide_fov is on and the resolution is wider than 16:9: the camera then shows more
// to the sides and the picture has to fill the window (no letterbox).
bool UltrawideActive();

// A movie starts or ends: with ultrawide active the presenter shows it with black bars at the
// sides instead of stretched (BinkOpen's and BinkClose's hooks).
void MovieOpened(uint32_t width, uint32_t height);
void MovieClosed();

// A figure's arrival on its stage starts or ends (the portal script's state, portal_prompt_watch):
// with ultrawide active it shows in 16:9 with bars at the sides, as the console shows it (the
// stage is built for 16:9; wider, its walls end short of the window's sides).
void FigureArrivalShowing(bool showing);

// UltrawideActive and no arrival showing in 16:9: whether the camera and the HUD widen now.
bool UltrawideWideNow();

}  // namespace giantsrecomp
