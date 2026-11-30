// engine.cascade_level_bound — THE LEVEL's BOUND OF A CASCADE's CACHE RAYS, as a pure function (GATHER-TRUTH-1 stage 6;
// irisgl/engine/src/photon/CascadeLevelBound.h). No device, no Ogre.
// LAW: a voxel side's lift holds, beyond the point's own error, the bound of the level its cascade voxelised against the
// traced level 0 - the level rule's tolerance (kCascadeLodCellFraction of the cell, Mesh.h allowedWorldError) grown by
// the bake's drift law (rayOriginLevelLift, kLevelDriftOverBound) - and 0 when the cascade voxelises level 0 itself.
// Never a cell: the lift beyond it is the point's (its quantum and its distance behind its own surface, in the shader).
#include <cmath>
#include <cstdio>
#include <initializer_list>
#include <limits>
#include "photon/CascadeLevelBound.h"

using jahshaka::engine::allowedWorldError;
using jahshaka::engine::kLevelDriftOverBound;
using jahshaka::engine::detail::cascadeLevelBound;
using jahshaka::engine::detail::kCascadeLodCellFraction;
static int gFail = 0;
static void check(bool ok, const char *what) { std::printf("%s: %s\n", ok ? "ok" : "FAIL", what); if (!ok) ++gFail; }

int main()
{
    // 1. THE TRUTH TABLE: Epic's finest cell, High's, a coarse cascade's
    const float cells[] = { 0.078125f, 0.15625f, 0.3125f, 1.25f, 5.0f };
    bool table = true;
    for (float c : cells) {
        const float want = 2.0f * c / 256.0f;
        const float got = cascadeLevelBound(c, true);
        std::printf("   cell %.6f m: the level bound %.9f m (2 x cell / 256 = %.9f)\n", c, got, want);
        table = table && std::fabs(got - want) <= 1e-6f * want;
    }
    check(table, "the LOD on: the bound is kLevelDriftOverBound x kCascadeLodCellFraction x the cell (2 / 256 of it)");
    // 2. THE LOD OFF: the cascade voxelises level 0, the level traced - no bound
    bool off = true;
    for (float c : cells) off = off && cascadeLevelBound(c, false) == 0.0f;
    check(off, "the LOD off: 0 at every cell");
    // 3. A CELL THAT IS NO LENGTH: 0, never a NaN or a negative lift
    const float nan = std::numeric_limits<float>::quiet_NaN();
    check(cascadeLevelBound(0.0f, true) == 0.0f && cascadeLevelBound(-1.0f, true) == 0.0f &&
              cascadeLevelBound(nan, true) == 0.0f,
          "a cell of 0, -1 or NaN: 0");
    // 4. IT BOUNDS EVERY LEVEL THE RULE ACCEPTS: a level of stored bound b (mesh units) at scale s is voxelised only when
    //    b < allowedWorldError( fraction, cell, s ); its drift from level 0 in the world, kLevelDriftOverBound x b x s,
    //    is then under the cascade's bound
    bool bounds = true;
    for (float c : cells)
        for (float s : { 0.01f, 0.5f, 1.0f, 3.0f, 100.0f }) {
            const float allowed = allowedWorldError(kCascadeLodCellFraction, c, s);
            for (float f : { 0.0f, 0.25f, 0.5f, 0.9f, 0.999f }) {
                const float b = f * allowed;
                bounds = bounds && kLevelDriftOverBound * b * s <= cascadeLevelBound(c, true) * (1.0f + 1e-6f);
            }
        }
    check(bounds, "every level the rule accepts drifts from level 0 by at most the bound (5 cells x 5 scales x 5 bounds)");
    // 5. NEVER A CELL: the bound is the level's, a hundredth of the cell at most
    bool small = true;
    for (float c : cells) small = small && cascadeLevelBound(c, true) <= 0.01f * c;
    check(small, "the bound is at most a hundredth of its cell (never the whole-cell lift)");
    // NEGATIVE CONTROL: the base's lift (the finest cell at every cascade) breaks law 5 - the check above can fail
    check(!(0.078125f <= 0.01f * 0.078125f), "negative control: the base's whole-cell lift is over a hundredth of the cell");
    std::printf("%s\n", gFail ? "engine.cascade_level_bound: FAILED" : "engine.cascade_level_bound: PASSED");
    return gFail ? 1 : 0;
}
