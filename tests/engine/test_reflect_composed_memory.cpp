// engine.reflect_composed_memory (FLAT-MIRROR-1 stage 4) — THE MOVING MIRROR's MEMORY FOLLOWS THE COMPOSED LOBE: the shipped
// jah_reflect_draw.glsl (jahReflectHitDraw, jahReflectComposedChance, jahReflectMaxFrames - the one text the temporal pass's
// MaxFrames and the spatial filter's support read, mono and per eye alike: no eye enters it) compiled as C++ (the shim,
// irisgl/tests/support/glsl_as_cpp.h), against the stage's laws:
//   (1) a mirror of a SHARP METAL keeps ONE frame: the primary at the packing floor (p = 1) and its hit at the floor (C2
//       draws its centre ray, q = 0) - MaxFrames 1, the filter's support factor ( 1 - p ) 0;
//   (2) a mirror of a ROUGH hit takes Lumen's 12: the hit's lobe (alpha 0.25, thrown 1 m) outgrows a texel - q 1,
//       MaxFrames 12 (the CONTROL that reads above zero: the primary's chance alone gives 1 here - the red the stage
//       closes, rtreflect.flat_mirror.moving's one-frame memory);
//   (3) between, CONTINUOUSLY: the hit's alpha swept from the floor to 0.5 in 20,000 steps - MaxFrames never falls, and no
//       step moves it by a frame or more (a switch would, at any step size);
//   (4) the CLEARED message keeps the primary's chance (the lead's ruling on the carrier, reflectNee.w: a fresh or cut
//       view's image is cleared to 0, so a texel never reads an undefined q): q = 0 gives p exactly, at p 0, 0.3, 1;
//   (5) a C2 draw that left the surface (thrown 0: a sample of no light) above the floor is a draw (q 1); a rough
//       PRIMARY (p 0) keeps 12 whatever its hit.
// RED ONCE (spikes/fm1-s4/red-once/engine.reflect_composed_memory.txt): jahReflectComposedChance returning p alone.
// CPU only.
#include <cmath>
#include <cstdio>

#include "glsl_as_cpp.h"

namespace jahglsl {
#include "jah_reflect_draw_text.h"
}   // namespace jahglsl

using namespace jahglsl;

namespace {

int gFail = 0;

void check(bool ok, const char *what)
{
    std::printf("  %s: %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) ++gFail;
}

// a 480 x 270 trace (flat_mirror.sh's size) seen by a 60-degree vertical field: one texel's angle
const float kTexel = 1.0472f / 270.0f;
const float kEye = 3.0f;      // the eye's distance to the mirror plus the primary's throw (the hit's image)
const float kLumen = 12.0f;   // MaxFrames of a stochastic lobe (the temporal pass's 1 / knobs2.w)

float memoryOf(float p, float hitAlpha, float hitThrow)
{
    return jahReflectMaxFrames(jahReflectComposedChance(p, jahReflectHitDraw(hitAlpha, hitThrow, kEye, kTexel, true)),
                               kLumen);
}

}   // namespace

int main()
{
    char line[256];
    const float floorA = 0.001f;   // the G-buffer's packing floor (alpha 0.001 <= kMirrorPackAlpha)
    {
        const float q = jahReflectHitDraw(floorA, 1.0f, kEye, kTexel, true);
        const float c = jahReflectComposedChance(1.0f, q);
        std::snprintf(line, sizeof line, "(1) a mirror of a sharp metal: q %.3f, composed p %.3f, MaxFrames %.3f = 1, support "
                      "factor %.3f = 0", q, c, jahReflectMaxFrames(c, kLumen), 1.0f - c);
        check(q == 0.0f && c == 1.0f && jahReflectMaxFrames(c, kLumen) == 1.0f, line);
    }
    {
        const float q = jahReflectHitDraw(0.25f, 1.0f, kEye, kTexel, true);
        const float m = memoryOf(1.0f, 0.25f, 1.0f);
        const float alone = jahReflectMaxFrames(1.0f, kLumen);
        std::snprintf(line, sizeof line, "(2) a mirror of a rough hit (alpha 0.25, 1 m): q %.3f, MaxFrames %.3f = 12; CONTROL "
                      "the primary's chance alone %.3f (the one-frame memory the stage replaces)", q, m, alone);
        check(q == 1.0f && m == kLumen && alone == 1.0f, line);
    }
    {
        const int kSteps = 20000;
        float prev = memoryOf(1.0f, floorA, 1.0f), worst = 0.0f, lo = prev, hi = prev;
        bool monotone = true;
        for (int i = 1; i <= kSteps; ++i) {
            const float a = floorA + (0.5f - floorA) * float(i) / float(kSteps);
            const float m = memoryOf(1.0f, a, 1.0f);
            if (m < prev) monotone = false;
            worst = std::fmax(worst, std::fabs(m - prev));
            lo = std::fmin(lo, m);
            hi = std::fmax(hi, m);
            prev = m;
        }
        std::snprintf(line, sizeof line, "(3) the hit's alpha from the floor to 0.5 (%d steps): MaxFrames %.3f .. %.3f, never "
                      "falling, the largest step %.4f < 1 frame", kSteps, lo, hi, worst);
        check(monotone && lo == 1.0f && hi == kLumen && worst < 1.0f, line);
    }
    {
        const float ps[3] = { 0.0f, 0.3f, 1.0f };
        bool same = true;
        for (float p : ps)
            same = same && jahReflectComposedChance(p, 0.0f) == p &&
                   jahReflectMaxFrames(jahReflectComposedChance(p, 0.0f), kLumen) == jahReflectMaxFrames(p, kLumen);
        std::snprintf(line, sizeof line, "(4) the cleared message (q 0) keeps the primary's chance at p 0, 0.3, 1");
        check(same, line);
    }
    {
        const float q = jahReflectHitDraw(0.01f, 0.0f, kEye, kTexel, true);
        const float m = memoryOf(0.0f, floorA, 1.0f);
        std::snprintf(line, sizeof line, "(5) a C2 draw that left the surface (alpha 0.01, thrown 0): q %.3f = 1; a rough "
                      "primary (p 0) of a sharp hit: MaxFrames %.3f = 12", q, m);
        check(q == 1.0f && m == kLumen, line);
    }
    if (gFail) std::printf("engine.reflect_composed_memory: FAILED (%d)\n", gFail);
    else std::printf("engine.reflect_composed_memory: PASSED\n");
    return gFail ? 1 : 0;
}
