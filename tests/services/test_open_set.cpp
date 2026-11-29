// project.set_landed_rule — THE SET HAS LANDED, THE PURE RULE (SHADER-SYSTEM-1 stage 7.1; services/openset.h).
//
// An interactive open's step ends on the frame that publishes: no attach owed, the Materials and Lighting intakes
// closed (the engine's batch close, two quiet publishes), no placeholder drawn and no draw skipped (terms 1, 2), the
// sky's environment landed. Rays, textures and deferred compute (terms 4, 8, 32, 64) stream and never hold it.
// THE SEQUENCES are recorded shapes no live run orders on demand: requests growing before the intake closes, the
// terms set then clear, the sky late, a texture still streaming. LAW: the first landed frame of each is the first
// frame at which every holding input is clear - never earlier (a one-frame rule that reads the picture alone lands
// at the first clean picture, with the intake still open or the sky still pending: RED), never later.
#include "services/openset.h"

#include <cstdio>
#include <vector>

static int failures = 0;
#define CHECK(cond, ...) do { if (cond) { std::printf("ok:   "); std::printf(__VA_ARGS__); std::printf("\n"); } \
    else { std::printf("FAIL: "); std::printf(__VA_ARGS__); std::printf("\n"); ++failures; } std::fflush(stdout); } while (0)

/// The index of the first frame the rule lands on, or -1.
static int firstLanded(const std::vector<openset::Frame> &frames)
{
    for (size_t i = 0; i < frames.size(); ++i)
        if (openset::landed(frames[i])) return int(i);
    return -1;
}

static openset::Frame frame(unsigned owed, bool materials, bool lighting, unsigned terms, bool env)
{
    openset::Frame f;
    f.attachesOwed = owed;
    f.materialsIntakeOpen = materials;
    f.lightingIntakeOpen = lighting;
    f.terms = terms;
    f.environmentPending = env;
    return f;
}

int main()
{
    // (1) THE OPEN's ORDER: the mirror streams its attaches, the materials' requests grow (intake open) and draw
    // placeholders, the lighting's arrive later, the picture clears before the lighting intake closes.
    const std::vector<openset::Frame> order = {
        frame(40, true, false, 1u, true),     // 0: attaches owed, materials asking, placeholders
        frame(12, true, true, 1u | 2u, true), // 1
        frame(0, true, true, 1u, true),       // 2: the mirror done; both intakes open
        frame(0, false, true, 0u, true),      // 3: a clean picture - the lighting intake still open, the sky pending
        frame(0, false, false, 0u, true),     // 4: both closed - the sky still pending
        frame(0, false, false, 0u, false),    // 5: LANDED
        frame(0, false, false, 0u, false),
    };
    const int o = firstLanded(order);
    CHECK(o == 5, "the open's order lands at frame 5, the first with every holding input clear (landed at %d)", o);

    // (2) THE TERMS SET THEN CLEAR, the intake closed early: the placeholders hold the open until they stop.
    const std::vector<openset::Frame> terms = {
        frame(0, false, false, 1u, false),
        frame(0, false, false, 2u, false),
        frame(0, false, false, 1u | 2u, false),
        frame(0, false, false, 0u, false),    // 3: LANDED
    };
    const int t = firstLanded(terms);
    CHECK(t == 3, "a placeholder or a skipped draw holds the open until the frame that drew neither (landed at %d)", t);

    // (3) THE SKY LATE: everything else clear from frame 0; the environment lands at frame 4.
    std::vector<openset::Frame> sky(4, frame(0, false, false, 0u, true));
    sky.push_back(frame(0, false, false, 0u, false));
    const int k = firstLanded(sky);
    CHECK(k == 4, "a sky environment still pending holds the open until it lands (landed at %d)", k);

    // (4) WHAT STREAMS NEVER HOLDS: a ray build in flight (4), a texture awaited (8), a ray input refused (32), a
    // compute dispatch deferred (64) - the open lands on frame 0 with all four set.
    const std::vector<openset::Frame> streams = { frame(0, false, false, 4u | 8u | 32u | 64u, false) };
    const int s = firstLanded(streams);
    CHECK(s == 0, "rays, textures, refused ray inputs and deferred compute stream: they never hold the open (landed at %d)",
          s);

    // (5) EACH HOLDING INPUT ALONE holds it (a rule that dropped one lands where this one does not).
    CHECK(!openset::landed(frame(1, false, false, 0u, false)), "one attach owed holds the open");
    CHECK(!openset::landed(frame(0, true, false, 0u, false)), "the materials intake open holds the open");
    CHECK(!openset::landed(frame(0, false, true, 0u, false)), "the lighting intake open holds the open");
    CHECK(!openset::landed(frame(0, false, false, 1u, false)), "a placeholder drawn holds the open");
    CHECK(!openset::landed(frame(0, false, false, 2u, false)), "a draw skipped holds the open");
    CHECK(!openset::landed(frame(0, false, false, 0u, true)), "the sky's environment pending holds the open");

    if (failures) std::printf("project.set_landed_rule: FAILED (%d)\n", failures);
    else std::printf("project.set_landed_rule: PASSED\n");
    return failures ? 1 : 0;
}
