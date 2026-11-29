// project.open_bar_rule — THE OPEN's BAR, THE PURE RULE (SHADER-SYSTEM-1 stage 7.3; services/opendialog.h).
//
// The open's dialog bar: the slices fill 0 -> 80, the step 80 -> 100 by the Materials set's newest batch (its
// buildProgressRows row), held while that batch's intake is open. THE SEQUENCE is the recorded shape of one open no
// live run orders on demand: the worker's model reads and the slices (a later stage's start below an earlier
// stage's end, a stage above the slices' top), a step with nothing to build yet, a batch taking requests, its
// landings, and a SECOND batch opening after the first had nearly landed (its share starts again from 80).
// LAWS over every step of it: (1) never back; (2) the slices never past 80; (3) held while preparing; (4) under 100
// while the batch's remaining is at least 1, 100 when it is 0 with its intake closed. CONTROL: the bar moved in the
// step (a held-only sequence would pass (1) by standing still). RED with "never back" removed: (1).
#include "services/opendialog.h"

#include <cstdio>
#include <vector>

static int failures = 0;
#define CHECK(cond, ...) do { if (cond) { std::printf("ok:   "); std::printf(__VA_ARGS__); std::printf("\n"); } \
    else { std::printf("FAIL: "); std::printf(__VA_ARGS__); std::printf("\n"); ++failures; } std::fflush(stdout); } while (0)

/// One input: a slice's percent, or a step turn's Materials row.
struct In {
    bool slice = false;
    int percent = 0;
    opendialog::Materials m;
};
static In slice(int percent) { In i; i.slice = true; i.percent = percent; return i; }
static In step(bool shown, unsigned total, unsigned remaining, bool intakeOpen)
{
    In i;
    i.m.shown = shown;
    i.m.total = total;
    i.m.remaining = remaining;
    i.m.intakeOpen = intakeOpen;
    return i;
}

int main()
{
    std::vector<In> seq;
    // The worker's model reads (5 + 35 (i+1)/n), the registrations (45 + 10 k/n), the stages; "Lighting" was 90.
    for (int p : { 5, 12, 19, 26, 33, 40, 45, 47, 50, 55, 50, 60, 65, 70, 75, 90, 80 }) seq.push_back(slice(p));
    // The step: nothing to build yet, then a batch taking requests (its total growing).
    seq.push_back(step(false, 0, 0, false));
    seq.push_back(step(true, 0, 1, true));
    for (unsigned n : { 4u, 9u, 17u, 30u }) seq.push_back(step(true, n, n, true));
    // The intake closes at 30; the batch lands (remaining never 0 while in flight).
    for (unsigned r : { 30u, 25u, 18u, 9u, 3u, 1u }) seq.push_back(step(true, 30, r, false));
    // A SECOND batch opens (the newest row) before the first is done, then closes and lands to 0.
    seq.push_back(step(true, 3, 3, true));
    for (unsigned r : { 5u, 4u, 2u, 1u, 0u }) seq.push_back(step(true, 5, r, false));

    int shown = 0, back = 0, slicesOver = 0, heldMoved = 0, fullEarly = 0, stepMin = 101, stepMax = -1;
    bool reached100 = false;
    for (size_t i = 0; i < seq.size(); ++i) {
        const In &in = seq[i];
        const int next = in.slice ? opendialog::slicePercent(shown, in.percent) : opendialog::stepPercent(shown, in.m);
        if (next < shown) { ++back; std::printf("info: turn %zu went back %d -> %d\n", i, shown, next); }
        if (in.slice && next > opendialog::kSlicesTop) ++slicesOver;
        if (!in.slice) {
            if (opendialog::preparing(in.m) && next != std::max(shown, opendialog::kSlicesTop)) ++heldMoved;
            if (in.m.remaining > 0 && next >= 100) ++fullEarly;
            if (!opendialog::preparing(in.m) && in.m.remaining == 0) reached100 = next == 100;
            stepMin = std::min(stepMin, next);
            stepMax = std::max(stepMax, next);
        }
        shown = next;
    }
    CHECK(back == 0, "(1) the bar never went back over %zu turns (%d went back)", seq.size(), back);
    CHECK(slicesOver == 0, "(2) the slices never past %d (%d over)", opendialog::kSlicesTop, slicesOver);
    CHECK(heldMoved == 0, "(3) held while preparing (%d moved)", heldMoved);
    CHECK(fullEarly == 0 && reached100, "(4) under 100 while work remains (%d at 100 early), 100 when done (%s)",
          fullEarly, reached100 ? "yes" : "no");
    CHECK(stepMin == opendialog::kSlicesTop && stepMax == 100,
          "CONTROL: the step moved the bar %d -> %d", stepMin, stepMax);

    std::printf(failures ? "project.open_bar_rule: FAILED (%d)\n" : "project.open_bar_rule: PASSED\n", failures);
    return failures ? 1 : 0;
}
