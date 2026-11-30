// engine.own_time_law — A MONITORED ROW's OWN GPU TIME, as a pure function (lab.monitor law (5);
// irisgl/engine/src/OwnTimeLaw.h). No device, no Ogre.
// LAW: own = span - |the UNION of the children's intervals| (siblings timed TOP_OF_PIPE..BOTTOM_OF_PIPE overlap, so their
// SUM may pass the span while the union never does); a child outside its parent beyond the rounding is a BREACH, read as
// minus the time outside - never clamped, never hidden by the union. A span is { begin, duration }: a leaf owns its
// whole duration EXACTLY at any begin, an epoch-scale device clock included (REDS-C's final read). An AGGREGATE row
// (it records nothing of its own) also counts the stretch before its first child as covered: the earlier work's drain.
#include <cmath>
#include <cstdio>
#include "OwnTimeLaw.h"

using jahshaka::engine::detail::OwnTimeSpan;
using jahshaka::engine::detail::ownTimeMs;
static int gFail = 0;
static void check(bool ok, const char *what) { std::printf("%s: %s\n", ok ? "ok" : "FAIL", what); if (!ok) ++gFail; }
static bool near(double a, double b) { return std::fabs(a - b) < 1e-9; }

int main()
{
    const double eps = 1e-3;   // the timestamps' rounding (FramePass::kSelfEpsilonMs)
    // 1. OVERLAPPING SIBLINGS INSIDE THEIR PARENT (the TOP_OF_PIPE case): the sum 1.1 passes the span 1.0, the union is 1.0
    check(near(ownTimeMs({ 10.0, 1.0 }, { { 10.0, 0.6 }, { 10.5, 0.5 } }, eps), 0.0),
          "two siblings overlapping by 0.1 ms that cover their parent's 1.0 ms: own 0, never -0.1");
    // 2. THE GAPS are the row's own: [0.2, 0.6] and [1.0, 1.5] in a 2-ms span leave 1.1 ms
    check(near(ownTimeMs({ 0.0, 2.0 }, { { 1.0, 0.5 }, { 0.2, 0.4 } }, eps), 1.1),
          "two disjoint children (out of order) in a 2.0-ms span: own 2.0 - 0.9 = 1.1");
    // 3. a chain of three overlapping children with one nested in another: the union is their hull pieces
    check(near(ownTimeMs({ 0.0, 3.0 }, { { 0.5, 1.0 }, { 0.7, 0.3 }, { 1.4, 0.6 }, { 2.5, 0.1 } }, eps), 3.0 - 1.5 - 0.1),
          "nested and chained children: own = 3.0 - |[0.5, 2.0]| - |[2.5, 2.6]| = 1.4");
    // 4. no children: the whole span
    check(near(ownTimeMs({ 4.0, 0.25 }, {}, eps), 0.25), "a leaf: its own time is its span");
    // 5. A BREACH: a child ending 0.01 ms past its parent is reported as -0.01 (a misparented or double-counted sample)
    check(near(ownTimeMs({ 0.0, 1.0 }, { { 0.2, 0.81 } }, eps), -0.01), "a child 0.01 ms past its parent's end: -0.01");
    check(near(ownTimeMs({ 0.0, 1.0 }, { { -0.05, 0.35 }, { 0.3, 0.1 } }, eps), -0.05),
          "a child beginning 0.05 ms before its parent: -0.05 (the largest time outside)");
    // 6. inside the rounding: a child 0.0005 ms past is no breach, and the own time's -0.0005 is 0
    check(near(ownTimeMs({ 0.0, 1.0 }, { { 0.0, 1.0005 } }, eps), 0.0), "a child 0.0005 ms past (inside the rounding): own 0");
    // 7. AN EPOCH-SIZED BEGIN (a device clock read as ms since an epoch: 1.76e12 ms, a double's ulp there 2.4e-4 ms): a leaf
    //    of a float's 0.1 ms owns exactly its duration (begin + ms - begin is 0.1000977 there: 9.8e-5 ms lost, the leak
    //    REDS-C's final read counted on 254 of 1418 tokens), and a child a quarter-ms in leaves exactly the rest
    const double epoch = 1759312345678.123, leaf = double(0.1f);
    check(ownTimeMs({ epoch, leaf }, {}, eps) == leaf, "a leaf at an epoch-sized begin: its own time is its duration, bit for bit");
    check(near(ownTimeMs({ epoch, 1.0 }, { { epoch + 0.25, 0.5 } }, eps), 0.5),
          "a child 0.25 ms into a 1.0-ms row at an epoch-sized begin: own 0.5");
    // 8. AN AGGREGATE's LEADING STRETCH (OwnTimeLaw.h; REDS-C: cards.light's 0.29 ms before its first child was the earlier
    //    work's drain under its TOP_OF_PIPE begin): a 1.0-ms aggregate whose children cover [0.3, 0.8] owns only the
    //    0.2 ms after them; the same row NOT an aggregate (it may record before its first child) owns 0.3 + 0.2
    check(near(ownTimeMs({ 0.0, 1.0 }, { { 0.5, 0.3 }, { 0.3, 0.3 } }, eps, true), 0.2),
          "an aggregate: its stretch before its first child (0.3 ms) is not its own, its tail (0.2 ms) is");
    check(near(ownTimeMs({ 0.0, 1.0 }, { { 0.5, 0.3 }, { 0.3, 0.3 } }, eps, false), 0.5),
          "control: a row that is not an aggregate keeps its leading gap (own 0.5)");
    check(near(ownTimeMs({ 0.0, 0.25 }, {}, eps, true), 0.25), "a childless aggregate owns its whole span");
    check(near(ownTimeMs({ 0.0, 1.0 }, { { 0.2, 0.81 } }, eps, true), -0.01), "an aggregate's breach stays a breach (-0.01)");
    // NEGATIVE CONTROL: the old rule (span - SUM) reads case 1 as an overrun, the red lab.monitor showed on every frame
    const double sumRule = 1.0 - (0.6 + 0.5);
    check(sumRule < -eps, "negative control: span - sum reads case 1 as an overrun of 0.1 ms");
    if (gFail) std::printf("engine.own_time_law: FAILED (%d)\n", gFail);
    else std::printf("engine.own_time_law: PASSED\n");
    return gFail ? 1 : 0;
}
