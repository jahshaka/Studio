// engine.build_sets (SHADER-SYSTEM-1 stage 7.4a; the notice's engine fact; CPU, no engine) - THE SETS' BATCHES
// (irisgl engine/src/BuildSets.h says why). One set's BuildBatches fed as the engine's publish feeds it (the class's
// requests and landings so far, its work in flight now) over a recorded ADVERSARIAL sequence; the laws:
//   (1) idle: no batch (0 of 0, intake closed);
//   (2) a request opens a batch, its intake OPEN; requests while it is open join it (its total rises);
//   (3) kQuietFramesToClose publishes with no request CLOSE the intake and FIX the total (one quiet publish does not);
//   (4) A REQUEST ONE PUBLISH AFTER THE CLOSE OPENS A NEW BATCH: the closed one moves to batches[1], its total fixed,
//       and the new one counts only its own requests;
//   (5) the set's landings fill its batches OLDEST FIRST: the new batch lands nothing until the old one is whole;
//   (6) NEITHER landed NOR total EVER FALLS for a batch, publish to publish (RED on BuildBurst fed the same: its total
//       restarts at a new burst);
//   (7) inFlight is carried as fed on every published batch, so the remaining a reader computes,
//       max(total - landed, inFlight, 1 while inFlight), reads >= 1 on the publish where every request of the batch is
//       landed while the class still holds work (the never-zero law's case, met here on purpose: the CONTROL);
//   (8) done: the intake closed, landed == total, inFlight 0;
//   (9) a set fed from a LEVEL (BuildSets.h LevelTotals: Textures, "Lighting the world"): rises are requests, falls landings.
#include "BuildSets.h"

#include <algorithm>
#include <cstdio>

static int gFailures = 0;
#define CHECK(cond, ...) do { if (cond) { std::printf("ok:   "); std::printf(__VA_ARGS__); std::printf("\n"); } \
    else { std::printf("FAIL: "); std::printf(__VA_ARGS__); std::printf("\n"); ++gFailures; } std::fflush(stdout); } while (0)

using jahshaka::engine::AsyncShaderStats;
using jahshaka::engine::BuildBatches;
using Batch = AsyncShaderStats::BuildSet::Batch;

/// The remaining a reader shows: the one rule the hosts call (Shaders.h buildProgressRows, 7.4b-1), over a set whose
/// newest batch is `b` (no row: a set with nothing open and no previous answer - remaining 0)
static unsigned remaining(const Batch &b)
{
    AsyncShaderStats s;
    s.sets[0].name = "x";
    s.sets[0].batches[0] = b;
    const std::vector<jahshaka::engine::BuildProgressRow> rows = jahshaka::engine::buildProgressRows(s, {});
    return rows.empty() ? 0u : rows[0].remaining;
}

int main()
{
    BuildBatches set;
    AsyncShaderStats::BuildSet out;
    // THE RECORDED SEQUENCE: { requests so far, landings so far, in flight now } per publish
    struct Step { unsigned long long requests, landed; unsigned inFlight; };
    const Step seq[] = {
        { 0, 0, 0 },     // 0  idle
        { 3, 0, 3 },     // 1  three requests: a batch opens
        { 5, 1, 4 },     // 2  two more join it, one lands
        { 5, 2, 3 },     // 3  quiet 1: still open
        { 5, 3, 2 },     // 4  quiet 2: CLOSED, total fixed at 5
        { 7, 3, 4 },     // 5  a request one publish after the close: a NEW batch (2)
        { 7, 5, 2 },     // 6  quiet 1; the old batch whole, the new one nothing (oldest first)
        { 7, 6, 1 },     // 7  quiet 2: the new batch closed; it lands one
        { 7, 7, 1 },     // 8  every request landed, one job of the class still awaiting its publish (the case)
        { 7, 7, 0 },     // 9  nothing in flight
        { 7, 7, 0 },     // 10 done
    };
    Batch prev[2];
    bool fell = false, caseMet = false, caseHeld = true;
    for (unsigned i = 0; i < sizeof seq / sizeof seq[0]; ++i) {
        set.feed(seq[i].requests, seq[i].landed, seq[i].inFlight);
        set.publish(out);
        const Batch &n = out.batches[0], &o = out.batches[1];
        // (6): batch identity across a publish - the newest is the same batch but at the recorded open (publish 5: the
        // old newest is then batches[1])
        const bool opened = i == 5u;
        const Batch &sameAsPrev0 = opened ? o : n;
        if (sameAsPrev0.landed < prev[0].landed || sameAsPrev0.total < prev[0].total) fell = true;
        if (!opened && (o.landed < prev[1].landed || o.total < prev[1].total)) fell = true;
        if (n.total && n.landed == n.total && n.inFlight > 0u) {
            caseMet = true;
            caseHeld = caseHeld && remaining(n) >= 1u;
        }
        prev[0] = n;
        prev[1] = o;
        switch (i) {
        case 0: CHECK(n.total == 0u && n.landed == 0u && !n.intakeOpen, "(1) idle: %u of %u, no intake", n.landed, n.total); break;
        case 1: CHECK(n.total == 3u && n.landed == 0u && n.intakeOpen, "(2) a batch opens: %u of %u, intake open", n.landed, n.total); break;
        case 2: CHECK(n.total == 5u && n.landed == 1u && n.intakeOpen, "(2) two more join it: %u of %u", n.landed, n.total); break;
        case 3: CHECK(n.intakeOpen && n.total == 5u, "(3) one quiet publish: the intake still open"); break;
        case 4: CHECK(!n.intakeOpen && n.total == 5u, "(3) two quiet publishes: closed, the total fixed at %u", n.total); break;
        case 5:
            CHECK(n.intakeOpen && n.total == 2u && n.landed == 0u && !o.intakeOpen && o.total == 5u && o.landed == 3u,
                  "(4) a request one publish after the close: a NEW batch %u of %u; the old one in batches[1] %u of %u",
                  n.landed, n.total, o.landed, o.total);
            break;
        case 6: CHECK(o.landed == 5u && n.landed == 0u, "(5) oldest first: the old batch %u of %u, the new %u of %u", o.landed,
                      o.total, n.landed, n.total); break;
        case 7: CHECK(n.landed == 1u && n.total == 2u, "(5) the new batch lands its own: %u of %u", n.landed, n.total); break;
        case 8: CHECK(n.landed == 2u && n.inFlight == 1u && remaining(n) == 1u,
                      "(7) every request landed, one job in flight: the remaining reads %u (never 0)", remaining(n)); break;
        case 10:
            CHECK(!n.intakeOpen && n.landed == n.total && n.inFlight == 0u && remaining(n) == 0u,
                  "(8) done: intake closed, %u of %u, nothing in flight", n.landed, n.total);
            break;
        default: break;
        }
    }
    CHECK(!fell, "(6) no batch's landed or total fell over the sequence");
    CHECK(caseMet && caseHeld, "(7) CONTROL: the case met (a batch whole with work in flight) and its remaining >= 1");
    // (9) A SET FED FROM A LEVEL (LevelTotals: Textures, "Lighting the world"): the first lighting arm staged (4 stages),
    // two run, then the rest, then a second arm staged and run whole - each rise is that many requests, each fall that
    // many landings, so requests - landed is the level at every publish
    jahshaka::engine::LevelTotals gi;
    const unsigned levels[] = { 0, 4, 3, 2, 0, 4, 0 };
    bool levelHeld = true;
    for (unsigned l : levels) {
        gi.feed(l);
        levelHeld = levelHeld && gi.requests - gi.landed == gi.level && gi.level == l;
    }
    CHECK(levelHeld && gi.requests == 8u && gi.landed == 8u,
          "(9) a level's sets: requests %llu, landed %llu (8 and 8), requests - landed the level at every publish",
          gi.requests, gi.landed);
    if (gFailures) std::printf("\nengine.build_sets: FAILED (%d)\n", gFailures);
    else std::printf("\nengine.build_sets: PASSED\n");
    return gFailures ? 1 : 0;
}
