#pragma once
// ONE CODE AT A LEVEL (gi.photon_window, PHOTON-7 10-4; shared since REDS-1): the display's 8-bit sRGB step at linear
// radiance L - the width of the code L falls in. ITS ONE HOME is the engine's jahshaka/engine/Reference.h
// (referenceOneCode: the reference's convergence target reads the same function as the law's half-code floor; the engine
// cannot include Studio's src/), PHOTON-S0R; the rows' names forward to it.
#include "jahshaka/engine/Reference.h"

namespace enginetest {
inline double srgbEncode(double L) { return jahshaka::engine::referenceSrgbEncode(L); }
inline double srgbDecode(double v) { return jahshaka::engine::referenceSrgbDecode(v); }
inline double oneCodeAt(double L) { return jahshaka::engine::referenceOneCode(L); }
}   // namespace enginetest
