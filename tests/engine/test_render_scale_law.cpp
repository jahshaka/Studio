// engine.render_scale_law — THE RENDER SCALE's CLAMP, as a pure function (UPSCALER-U1; irisgl/engine/src/RenderScaleLaw.h).
// No device, no Ogre.
// LAW: a scale inside [0.5, 1] passes untouched (the exact float: the chain's sizes are ceilf(extent x that float)); a
// finite scale outside it is clamped to the nearer bound (0, a negative, a tiny or a large one); a scale that is not a
// number at all - a quiet or signalling NaN of either sign, an infinity of either sign - is 1, native.
// THE CONTROL: the in-range scales come back as themselves (the law does not answer a constant).
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <limits>
#include "RenderScaleLaw.h"

using jahshaka::engine::detail::renderScaleLaw;
static int gFail = 0;
static void check(bool ok, const char *what, float in, float out)
{
    std::printf("%s: %s (%g -> %g)\n", ok ? "ok" : "FAIL", what, double(in), double(out));
    if (!ok) ++gFail;
}
static float fromBits(std::uint32_t b) { float f; std::memcpy(&f, &b, sizeof f); return f; }
static std::uint32_t bitsOf(float f) { std::uint32_t b; std::memcpy(&b, &f, sizeof b); return b; }

int main()
{
    // 1. THE CONTROL: inside the range, the same float, bit for bit
    for (float s : { 0.5f, 0.5000001f, 0.75f, 0.8f, 0.9999999f, 1.0f })
        check(bitsOf(renderScaleLaw(s)) == bitsOf(s), "a scale inside [0.5, 1] passes untouched", s, renderScaleLaw(s));
    // 2. finite and below: the lower bound (a 0 made zero-size targets, a negative one a huge unsigned size)
    for (float s : { 0.0f, -0.0f, 0.4999999f, 0.1f, std::numeric_limits<float>::denorm_min(), -0.5f, -1.0f,
                     -std::numeric_limits<float>::max() })
        check(renderScaleLaw(s) == 0.5f, "a finite scale below 0.5 is 0.5", s, renderScaleLaw(s));
    // 3. finite and above: the upper bound
    for (float s : { 1.0000001f, 2.0f, std::numeric_limits<float>::max() })
        check(renderScaleLaw(s) == 1.0f, "a finite scale above 1 is 1", s, renderScaleLaw(s));
    // 4. not a number at all, read by its bits: native
    for (std::uint32_t b : { 0x7FC00000u, 0xFFC00000u, 0x7F800001u, 0xFF800001u, 0x7FFFFFFFu, 0x7F800000u, 0xFF800000u })
        check(bitsOf(renderScaleLaw(fromBits(b))) == bitsOf(1.0f), "a NaN or an infinity (by its bits) is 1", fromBits(b),
              renderScaleLaw(fromBits(b)));
    if (gFail) std::printf("engine.render_scale_law: FAILED (%d)\n", gFail);
    else std::printf("engine.render_scale_law: PASSED\n");
    return gFail ? 1 : 0;
}
