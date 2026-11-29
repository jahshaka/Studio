// app.gate_settle (COLD-BOOT-1 stage 4; CPU, no engine) - THE STARTUP GATE's SETTLE ON PUBLISHED STATE
// (src/app/gatesettle.h says why). The laws:
//   (1) a frame with the background compiler busy is not settled; nor one in which a compute dispatch was deferred, a draw
//       took the placeholder or a draw was skipped (each a frame whose work did not all happen); the first frame never is;
//   (2) a quiet frame with nothing outstanding is settled - the ray builds are never waited for (SHADER-SYSTEM-1 7.2);
//   (3) the hang guard: nothing LANDING for kStallMs of the wall is a stall; a landing - a compile finished, a shader
//       counted built, a ray build finished - restarts it; a long driver compile with frames flowing and nothing landing
//       IS a stall only after kStallMs (never a frame count);
//   (4) THE LIVELOCK: deferrals, placeholders and skips rising every frame with nothing landing are no movement - the
//       gate's wait (waitOver) ends at kStallMs, and describe() names what is pending (RED on the first cut, which
//       counted them as movement: the startup gate spun 48,363 frames, spikes/cold-boot-1/S4arm);
//   (5) a ray build STARTING (the in-flight count rising) is no landing;
//   (6) the ceiling: a gate that lands something every frame and never settles still ends, at kCeilingMs;
//   (7) the placeholders' step draws placeholders by design: they never hold its settle (RED on 7.2's first cut: its
//       drain ended at kStallMs, 120 s of every cold gate); a deferral or a skip still does;
//   (8) a core step's bound (StepBound) counts only its frames with nothing on the background compiler: compiles landing
//       over thousands of frames never reach it, its idle frames do, and a compiler that lands nothing is the stall's;
//   (9) the REPLAY class's jobs (SHADER-SYSTEM-1 7.5) hold neither the settle nor a step's bound: no frame's work.
#include "app/gatesettle.h"

#include <cstdio>

static int gFailures = 0;
#define CHECK(cond, ...) do { if (cond) { std::printf("ok:   "); std::printf(__VA_ARGS__); std::printf("\n"); } \
    else { std::printf("FAIL: "); std::printf(__VA_ARGS__); std::printf("\n"); ++gFailures; } } while (0)

using gatesettle::Sample;
using gatesettle::Settle;

int main()
{
    Sample s;
    {
        Settle g;
        CHECK(!g.feed(s, 0), "(1) the first frame is never settled (no frame before it to compare)");
        CHECK(g.feed(s, 10), "(2) a quiet frame with nothing outstanding is settled");
        Sample busy = s; busy.hlmsOutstanding = 3;
        CHECK(!g.feed(busy, 20), "(1) the background compiler busy: not settled");
        Sample landed = busy; landed.hlmsOutstanding = 0; landed.completed = 3;
        CHECK(g.feed(landed, 30), "(2) its jobs landed and the frame quiet: settled");
        Sample deferred = landed; deferred.computeDeferred = 1;
        CHECK(!g.feed(deferred, 40), "(1) a compute dispatch deferred in the frame: not settled");
        CHECK(g.feed(deferred, 50), "(2) ...the next frame defers none: settled");
        Sample ph = deferred; ph.placeholderDraws = 7;
        CHECK(!g.feed(ph, 60), "(1) a draw with the placeholder in the frame: not settled");
        Sample skip = ph; skip.pendingSkips = 1;
        CHECK(!g.feed(skip, 70), "(1) a draw skipped in the frame: not settled");
        CHECK(g.feed(skip, 80), "(2) ...the next frame quiet: settled");
    }
    {
        Settle g;
        Sample ray = s; ray.rayBuildsInFlight = 2;
        g.feed(ray, 0);
        CHECK(g.feed(ray, 10), "(2) a ray pipeline build in flight never holds the settle (the rays stream)");
    }
    {
        Settle g;
        Sample ray = s; ray.rayBuildsInFlight = 1;
        g.feed(ray, 0);
        long long t = 0;
        bool early = false;
        for (int f = 0; f < 10000; ++f) {   // frames flowing over a 50-s driver compile: nothing lands
            t += 5;
            g.feed(ray, t);
            if (g.stalled()) early = true;
        }
        CHECK(!early, "(3) a 50-s driver compile with 10,000 frames flowing and nothing landing is no stall");
        g.feed(ray, gatesettle::kStallMs - 1);
        CHECK(!g.stalled(), "(3) ...nor at kStallMs - 1 ms");
        g.feed(ray, gatesettle::kStallMs);
        CHECK(g.stalled(), "(3) nothing moving for kStallMs of the wall: stalled");
        Sample moved = ray; moved.completed = 1;
        g.feed(moved, gatesettle::kStallMs + 1);
        CHECK(!g.stalled(), "(3) a compile landing restarts the guard");
    }
    {
        // (4) THE LIVELOCK (spikes/cold-boot-1/S4arm): every frame defers its compute dispatches and draws placeholders,
        // one job sits on the compiler, and NOTHING EVER LANDS. The gate's wait (waitOver, the loop's one condition) must
        // end at kStallMs as a stall - counting the deferrals as movement it never ended (48,363 frames).
        Settle g;
        Sample live = s; live.hlmsOutstanding = 1;
        long long t = 0;
        int frames = 0;
        g.feed(live, t);
        while (!g.waitOver() && frames < 1000000) {   // the test's own guard: 5 ms frames, 5000 s
            t += 5;
            ++frames;
            live.computeDeferred += 12;
            live.placeholderDraws += 3;
            live.pendingSkips += 1;
            g.feed(live, t);
        }
        CHECK(g.stalled() && g.failed() && t == gatesettle::kStallMs,
              "(4) deferrals rising, nothing landing: the wait ENDS as a stall at kStallMs (%lld ms, %d frames)", t, frames);
        const std::string why = g.describe();
        CHECK(why.find("1 on the background compiler") != std::string::npos &&
                  why.find("deferred 12 compute") != std::string::npos,
              "(4) the FAIL line names what is pending: %s", why.c_str());
    }
    {
        // (5) A RAY BUILD STARTING IS NOT A LANDING: the in-flight count rising (a launch) never restarts the guard.
        Settle g;
        Sample ray = s; ray.hlmsOutstanding = 1;
        g.feed(ray, 0);
        ray.rayBuildsInFlight = 6;
        g.feed(ray, gatesettle::kStallMs);
        CHECK(g.stalled(), "(5) the ray builds launched, nothing landed for kStallMs: stalled");
    }
    {
        // (6) THE CEILING: something lands every frame but the gate never settles (a job always on the compiler): no
        // stall, and the wait still ends - at kCeilingMs, loudly.
        Settle g;
        Sample churn = s; churn.hlmsOutstanding = 1;
        long long t = 0;
        g.feed(churn, t);
        bool stalledOnce = false;
        while (!g.waitOver() && t < 10 * gatesettle::kCeilingMs) {
            t += 100;
            ++churn.completed;
            g.feed(churn, t);
            stalledOnce = stalledOnce || g.stalled();
        }
        CHECK(!stalledOnce && g.pastCeiling() && g.failed() && t == gatesettle::kCeilingMs,
              "(6) a landing every frame and never settled: no stall, the wait ends at the ceiling (%lld ms)", t);
    }
    {
        // (7) THE PLACEHOLDERS' STEP (SHADER-SYSTEM-1 7.2): the compiler in its placeholders-only mode draws every object
        // with its placeholder BY DESIGN - frames drawing placeholders with the queue empty and nothing deferred or skipped
        // settle at once (counted, the step's drain never settled and ended at kStallMs, 120 s of every cold gate); a
        // deferral or a skip still holds it, and with the mode off again a placeholder draw holds it as in (1).
        Settle g;
        Sample ph = s;
        g.placeholdersByDesign(true);
        g.feed(ph, 0);
        ph.placeholderDraws += 6;
        CHECK(g.feed(ph, 10) && g.waitOver() && !g.failed(),
              "(7) placeholders by design: 6 placeholder draws, the queue empty, nothing deferred: settled at once");
        ph.placeholderDraws += 6; ph.computeDeferred += 1;
        CHECK(!g.feed(ph, 20), "(7) ...a compute dispatch deferred in such a frame still holds it");
        ph.placeholderDraws += 6; ph.pendingSkips += 1;
        CHECK(!g.feed(ph, 30), "(7) ...and a skipped draw");
        g.placeholdersByDesign(false);
        ph.placeholderDraws += 6;
        g.feed(ph, 40);
        ph.placeholderDraws += 6;
        CHECK(!g.feed(ph, 50), "(7) the mode off again: a placeholder draw holds the settle (law (1))");
    }
    {
        // (8) A CORE STEP's BOUND COUNTS ITS IDLE FRAMES (SHADER-SYSTEM-1 7.2; gatesettle::StepBound): the cold driver's
        // step 4 - 2,185 frames of ~3 ms, its permutations on the compiler in 596 of the first 600, a compile landing
        // every ~100 ms - is not bounded while they land (RED on 7.2's cut, which counted every frame: the step ended on its
        // bound with its draws still waiting, spikes/shader-system-1/w1/g6/repro-gate-step4); 600 idle frames bound it; and
        // with permutations on the compiler and nothing landing, the settle's stall does.
        Settle g;
        gatesettle::StepBound bound(600);
        Sample cold = s; cold.hlmsOutstanding = 2;
        long long t = 0;
        int frames = 0;
        bool reached = false;
        for (; frames < 2185 && !reached; ++frames) {
            t += 3;
            if (frames % 33 == 0) ++cold.completed;   // a compile lands every ~100 ms
            g.feed(cold, t);
            reached = bound.feed(g);
        }
        CHECK(!reached, "(8) 2,185 frames with permutations on the compiler, landing: not bounded (%d frames)", frames);
        Sample idle = cold; idle.hlmsOutstanding = 0;
        int idleFrames = 0;
        for (reached = false; !reached && idleFrames < 100000; ++idleFrames) {
            t += 3;
            g.feed(idle, t);
            reached = bound.feed(g);
        }
        CHECK(reached && idleFrames == 600 && bound.idleFrames() == 600,
              "(8) ...then nothing on the compiler: bounded at its 600th idle frame (%d)", idleFrames);
        Settle h;
        gatesettle::StepBound stuck(600);
        Sample hung = s; hung.hlmsOutstanding = 1;
        h.feed(hung, 0);
        CHECK(!stuck.feed(h), "(8) a job on the compiler, nothing landed yet: not bounded");
        h.feed(hung, gatesettle::kStallMs);
        CHECK(stuck.feed(h) && stuck.idleFrames() == 0, "(8) nothing landing for kStallMs: bounded by the stall, 0 idle frames");
    }
    {
        // (9) THE REPLAY IS NOT WAITED FOR (SHADER-SYSTEM-1 7.5): a warm boot's replay jobs still queued on the compiler
        // hold neither the settle nor a step's idle count; a frame's own job beside them still does, and describe() names
        // them. RED ONCE: settled() and StepBound on hlmsOutstanding alone.
        Settle g;
        gatesettle::StepBound bound(1);
        Sample replay = s; replay.hlmsOutstanding = 40; replay.replayOutstanding = 40;
        g.feed(replay, 0);
        CHECK(g.feed(replay, 10) && bound.feed(g),
              "(9) 40 replay jobs on the compiler and nothing of the frame's own: settled, an idle frame of the step");
        Sample own = replay; own.hlmsOutstanding = 41;
        CHECK(!g.feed(own, 20), "(9) ...one of the frame's own beside them: not settled");
        CHECK(g.describe().find("41 on the background compiler (40 of them replay jobs") != std::string::npos,
              "(9) describe() names the replay jobs (%s)", g.describe().c_str());
    }
    std::printf(gFailures ? "RESULT: %d FAILURE(S)\n" : "RESULT: PASS\n", gFailures);
    return gFailures ? 1 : 0;
}
