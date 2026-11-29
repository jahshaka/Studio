// app.gate_progress (SHADER-SYSTEM-1 stage 7.2; CPU, no engine) - THE STARTUP GATE's BAR, "step i of n" then "landed of
// requested" inside the step (src/app/gateprogress.h says why). The laws:
//   (1) NEVER BACK over an adversarial sequence: a total that grows while its intake is open (landed / total falls), a
//       step that requested nothing, the next step's start - the bar never reads below a value it read before (RED on
//       the old splash function: done of the last session's total, which fell when this run's total grew);
//   (2) NEVER 0 WHILE WORK REMAINS: the first step, nothing landed, one request in flight, reads above 0; with nothing
//       requested and nothing in flight it reads 0;
//   (3) the bar is (step index + landed / total) / n: at step 2 of 5 with 3 of 6 landed it reads 500 of 1000; the last
//       step all landed reads 1000;
//   (4) THE STEP's WORK counts the batches opened inside the step, each total as the intake fixed it: what a set held
//       when the step began is not the step's; a closed batch that moves to batches[1] while the next one opens keeps
//       its count; two sets add.
#include "app/gateprogress.h"

#include <cstdio>

static int gFailures = 0;
#define CHECK(cond, ...) do { if (cond) { std::printf("ok:   "); std::printf(__VA_ARGS__); std::printf("\n"); } \
    else { std::printf("FAIL: "); std::printf(__VA_ARGS__); std::printf("\n"); ++gFailures; } } while (0)

using gateprogress::Bar;
using gateprogress::Batch;
using gateprogress::Set;
using gateprogress::Work;

static Batch batch(unsigned landed, unsigned total, unsigned inFlight, bool open)
{
    Batch b;
    b.landed = landed;
    b.total = total;
    b.inFlight = inFlight;
    b.intakeOpen = open;
    return b;
}

int main()
{
    {   // (1) never back
        Bar bar;
        int last = 0;
        bool back = false;
        // step 0 of 5: 1 of 2, then the intake takes 8 more (1 of 10), then lands; step 1 requests nothing; step 2 starts
        const unsigned seq[][4] = { { 0, 1, 2, 2 }, { 0, 1, 10, 9 }, { 0, 5, 10, 5 }, { 0, 10, 10, 0 },
                                    { 1, 0, 0, 0 }, { 2, 0, 3, 3 }, { 2, 0, 40, 40 }, { 2, 40, 40, 0 } };
        for (const auto &s : seq) {
            const int v = bar.feed(int(s[0]), 5, s[1], s[2], s[3]);
            back = back || v < last;
            last = v;
        }
        CHECK(!back, "(1) the bar never reads below a value it read before (last %d)", last);
    }
    {   // (2) never 0 while work remains
        Bar bar;
        CHECK(bar.feed(0, 5, 0, 0, 0) == 0, "(2) nothing requested, nothing in flight: 0");
        CHECK(bar.feed(0, 5, 0, 1000, 1000) > 0, "(2) the first step, nothing landed of 1000 in flight: above 0 (%d)",
              bar.value());
    }
    {   // (3) the formula
        Bar bar;
        CHECK(bar.feed(2, 5, 3, 6, 3) == 500, "(3) step 2 of 5, 3 of 6 landed: 500 (%d)", bar.value());
        CHECK(bar.feed(4, 5, 7, 7, 0) == 1000, "(3) the last step all landed: 1000 (%d)", bar.value());
    }
    {   // (4) the step's work
        Set sets[2];
        sets[0].newest = batch(4, 4, 0, false);   // before the step: Materials' batch closed at 4 of 4
        sets[1].newest = batch(1, 3, 2, false);   // Lighting's closed at 1 of 3, two in flight
        Work w;
        w.begin(sets);
        CHECK(w.total() == 0 && w.landed() == 0, "(4) what the sets held when the step began is not the step's");
        CHECK(w.remaining() == 2, "(4) ...but what was in flight is work that remains (%u)", w.remaining());
        sets[0].before = sets[0].newest;
        sets[0].newest = batch(0, 5, 5, true);    // the step's first request opens Materials' next batch: 5 taken in
        w.feed(sets);
        CHECK(w.total() == 5 && w.landed() == 0, "(4) a batch opened in the step counts its requests (%u of %u)", w.landed(),
              w.total());
        sets[0].newest = batch(2, 7, 5, true);    // two more taken in, two landed
        sets[1].before = sets[1].newest;
        sets[1].newest = batch(0, 2, 2, true);    // Lighting opens a batch too
        w.feed(sets);
        CHECK(w.total() == 9 && w.landed() == 2, "(4) two sets add (%u of %u)", w.landed(), w.total());
        sets[0].newest = batch(7, 7, 0, false);   // Materials' intake closes, all landed
        w.feed(sets);
        sets[0].before = sets[0].newest;          // ...and a later request opens the next batch: the closed one moves
        sets[0].newest = batch(0, 1, 1, true);
        w.feed(sets);
        CHECK(w.total() == 10 && w.landed() == 7, "(4) the closed batch keeps its count when the next one opens (%u of %u)",
              w.landed(), w.total());
        CHECK(w.remaining() >= 3, "(4) what remains: the larger of not landed and in flight (%u)", w.remaining());
    }
    std::printf(gFailures ? "app.gate_progress: FAILED (%d)\n" : "app.gate_progress: PASSED\n", gFailures);
    return gFailures ? 1 : 0;
}
