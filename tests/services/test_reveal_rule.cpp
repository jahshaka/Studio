// project.reveal_rule — THE REVEAL, THE PURE RULE (SHADER-SYSTEM-1 stage 7.3; services/opendialog.h).
//
// An interactive open reveals (the cover drops, its dialog closes, the Player plays) at the first step turn whose
// frame says THE SET HAS LANDED, or at THE BOUND: kBoundMs (5 s, the owner's number) on the dialog's own UI clock
// since the step's start, whichever comes first. The clock is INJECTED (a function pointer): no wall time here.
// LAWS: (1) a set that never lands reveals by the bound exactly at kBoundMs after the start - never a turn before;
// (2) a set that lands first reveals by the predicate at that turn; (3) a set landing on the bound's own turn is the
// predicate's reveal; (4) the bound counts from the step's start, not from the clock's zero. It carries the law of
// the signed card row project.open_bound (folded here). RED with the bound removed: (1) and (4).
#include "services/opendialog.h"

#include <cstdio>
#include <string_view>

static int failures = 0;
#define CHECK(cond, ...) do { if (cond) { std::printf("ok:   "); std::printf(__VA_ARGS__); std::printf("\n"); } \
    else { std::printf("FAIL: "); std::printf(__VA_ARGS__); std::printf("\n"); ++failures; } std::fflush(stdout); } while (0)

static long long gNowMs = 0;
static long long fakeNow() { return gNowMs; }

using opendialog::End;

/// Turns of `stepMs` from `startMs` with the set landing at `landAtMs` (-1: never); the first non-None end and when.
struct Outcome { End end = End::None; long long atMs = -1; int turns = 0; };
static Outcome run(long long startMs, long long stepMs, long long landAtMs, long long untilMs)
{
    opendialog::OpenClock clock{ &fakeNow };
    gNowMs = startMs;
    clock.start();
    Outcome o;
    for (long long t = startMs; t <= untilMs; t += stepMs) {
        gNowMs = t;
        ++o.turns;
        const End e = clock.decide(landAtMs >= 0 && t >= landAtMs);
        if (e != End::None) { o.end = e; o.atMs = t; return o; }
    }
    return o;
}

int main()
{
    const long long B = opendialog::kBoundMs;
    CHECK(B == 5000, "the bound is the owner's number, 5000 ms (%lld)", B);
    // THE DEFAULT PINNED (the lead's ruling on app.openBound): a clock nobody tuned holds the owner's number
    CHECK(opendialog::OpenClock{}.boundMs == 5000, "an untuned open's bound is 5000 ms (%lld)", opendialog::OpenClock{}.boundMs);

    // (1) NEVER LANDS: turns of 1 ms from 0; the bound's turn and not one before.
    const Outcome never = run(0, 1, -1, 2 * B);
    CHECK(never.end == End::Bound && never.atMs == B,
          "(1) a set that never lands reveals by the bound at %lld ms (got %s at %lld after %d turns)", B,
          opendialog::endName(never.end), never.atMs, never.turns);

    // (2) LANDS FIRST: the set lands at 1200 ms.
    const Outcome early = run(0, 16, 1200, 2 * B);
    CHECK(early.end == End::Predicate && early.atMs >= 1200 && early.atMs < 1200 + 16,
          "(2) a set landing first reveals by the predicate at its turn (%s at %lld)",
          opendialog::endName(early.end), early.atMs);

    // (3) LANDS ON THE BOUND's TURN: the predicate wins.
    const Outcome tie = run(0, 1000, B, 2 * B);
    CHECK(tie.end == End::Predicate && tie.atMs == B,
          "(3) a set landing on the bound's own turn is the predicate's reveal (%s at %lld)",
          opendialog::endName(tie.end), tie.atMs);

    // (4) THE START REBASES: a step started at 100000 ms is not over at 104999 and is at 105000.
    const Outcome late = run(100000, 1, -1, 100000 + 2 * B);
    CHECK(late.end == End::Bound && late.atMs == 100000 + B,
          "(4) the bound counts from the step's start (%s at %lld, want %lld)", opendialog::endName(late.end),
          late.atMs, 100000 + B);

    // CONTROL: the names the verb reports.
    CHECK(std::string_view(opendialog::endName(End::Predicate)) == "predicate" &&
              std::string_view(opendialog::endName(End::Bound)) == "bound" &&
              std::string_view(opendialog::endName(End::None)).empty(),
          "CONTROL: app.openStats().end reads predicate / bound / empty");

    std::printf(failures ? "project.reveal_rule: FAILED (%d)\n" : "project.reveal_rule: PASSED\n", failures);
    return failures ? 1 : 0;
}
