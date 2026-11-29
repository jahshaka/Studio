#pragma once
// THE STARTUP GATE's SETTLE, ON PUBLISHED STATE (COLD-BOOT-1 stage 4). A pure function of what the engine publishes each
// frame (AsyncShaderStats), so its law is a CPU test (tests/app/test_gate_settle.cpp) and the gate never JOINS anything:
// it renders frames, pumps the splash's events between them, and reads this.
//
// WHY. The gate's scene used to compile in its frames: a compute job on its dispatch, a ray pipeline at its consumer's
// first call - and the reflection's two cold driver compiles were one join of 100 s on the render thread with the UI
// thread waiting on it (spikes/cold-boot-1/S1b: the longest UI block 104 s of a 154-s gate). Now the gate's scene is
// ASYNCHRONOUS for the whole gate (its permutations build on the background compiler, its ray pipelines on their
// builders, started at the gate's first frame: Engine::prepareRayPipelines, never waited for - SHADER-SYSTEM-1 7.2) and a
// frame is cheap. A core step ends on the open's predicate (services/openset.h); before a scene goes, the gate's drain
// waits here for its requests to land (destroying a compute job cancels its request):
//   SETTLED (a frame's work is all there) - nothing of the frame's own on the background compiler (hlmsOutstanding
//            less replayOutstanding: 0), and since the frame before: no compute dispatch deferred, no draw with a
//            placeholder (but in the placeholders' step, which draws them by design: placeholdersByDesign), no pending
//            skip. THE REPLAY IS NOT WAITED FOR (SHADER-SYSTEM-1 7.5): a warm boot's recorded compute programs replay
//            in the REPLAY class, last and one at a time, and a frame that needs one BOOSTS it into its own class -
//            so a replay job still queued is no frame's work, and a frame's need of it shows as a deferral.
//   STALLED  (the hang guard, never a settle) - NOTHING HAS LANDED for kStallMs of the WALL: no compile finished
//            (completed), no shader counted built (compiled), no ray pipeline build finished (rayBuildsInFlight fell). A
//            deferral, a placeholder draw or a skipped draw is NOT movement: those counters rise on every frame of a gate
//            that is waiting, and they rose on every frame of the livelock that never landed anything (a convolution
//            whose requests were cancelled by their own try: spikes/cold-boot-1/S4arm, 48,363 frames) - a guard that
//            counted them could never fire. A driver compile publishes nothing while it runs (one cold rq_reflect:
//            55.5 s beside its twin), so no frame count can tell a long compile from a hang: the wall decides.
//   PAST THE CEILING - the gate has run kCeilingMs of the wall in all, landing or not: it ENDS, loudly (the caller's FAIL
//            line names what is still pending: describe()). A gate that cannot settle never spins.
// Either way the window answers throughout (the events are pumped): the editor opens with the work still landing in
// the background - never a freeze, never a splash that does not end.

#include <algorithm>
#include <cstdio>
#include <string>

namespace gatesettle {

/// One frame's published reading (from Engine::published().shaders, after the frame).
struct Sample {
    unsigned hlmsOutstanding = 0;            ///< pending minus the ray builds: the background compiler's queue
    unsigned replayOutstanding = 0;          ///< of those, the REPLAY class's (requests - resolved - boosted): never waited for
    unsigned rayBuildsInFlight = 0;          ///< the ray pipeline builds started and not joined
    unsigned long long computeDeferred = 0;  ///< running total
    unsigned long long placeholderDraws = 0; ///< running total
    unsigned long long pendingSkips = 0;     ///< running total
    unsigned long long completed = 0;        ///< the background compiler's finished jobs (running total)
    unsigned compiled = 0;                   ///< shaders compiled + served (the splash's count)
};

/// The hang guard: this long with NOTHING LANDING ends a wait with the work still landing (see the header). Derived from
/// the longest single uninterruptible driver compile the gate starts - rq_reflect, 55.5 s cold beside its twin on this
/// class of card (spikes/cold-boot-1/S4arm) - times two for a slower CPU: nothing else lands while the last two run.
/// IT MUST STAY ABOVE THE LONGEST SINGLE PIPELINE BUILD: a build longer than it reads as a stall and opens the editor
/// with the work still landing. That number is measured by the cold gate's own log lines ("rayquery: compute pipelines
/// ... this one (<name>) <ms> ms", one per ray pipeline; spikes/cold-boot-1/S1b/tools/sum.py and S4arm/tools/sum4.py
/// read them) - re-read it whenever a ray shader grows (REFLECT-ESTIMATOR-1 owns rq_reflect's 55 s).
constexpr long long kStallMs = 120000;
/// The ceiling of the whole gate, landing or not: four times the old cold gate (154.2 s, spikes/cold-boot-1/S1b), which
/// serialised every one of its compiles.
constexpr long long kCeilingMs = 600000;

class Settle {
public:
    /// Feeds the reading after a frame and the wall clock (ms) at it. Returns settled() of that frame.
    bool feed(const Sample &s, long long nowMs)
    {
        const bool first = !mHave;
        // MOVEMENT IS A LANDING (the header's STALLED): never a deferral, a placeholder or a skip
        const bool landed = first || s.completed > mLast.completed || s.compiled > mLast.compiled ||
                            s.rayBuildsInFlight < mLast.rayBuildsInFlight;
        mQuietFrame = !first && s.computeDeferred == mLast.computeDeferred && s.pendingSkips == mLast.pendingSkips;
        if (first) mFirstMs = nowMs;
        if (landed) mLastMoveMs = nowMs;
        mFrameDeferred = first ? 0 : s.computeDeferred - mLast.computeDeferred;
        mFramePlaceholders = first ? 0 : s.placeholderDraws - mLast.placeholderDraws;
        mFrameSkips = first ? 0 : s.pendingSkips - mLast.pendingSkips;
        mLast = s;
        mHave = true;
        mNow = nowMs;
        return settled();
    }
    /// The gate has run kCeilingMs of the wall in all (the header's PAST THE CEILING).
    bool pastCeiling() const { return mHave && mNow - mFirstMs >= kCeilingMs; }
    /// THE GATE's WAITS END HERE, and only here: settled, stalled or past the ceiling (every gate loop's condition).
    bool waitOver() const { return settled() || stalled() || pastCeiling(); }
    /// The wait ended without settling: the caller's FAIL line.
    bool failed() const { return !settled() && (stalled() || pastCeiling()); }
    /// What is still pending, for the caller's FAIL line: the background compiler's queue, the ray builds in flight, and
    /// what the last frame deferred, drew with a placeholder or skipped; with the ms since anything landed.
    std::string describe() const
    {
        char b[384];
        std::snprintf(b, sizeof b,
                      "%u on the background compiler (%u of them replay jobs, not waited for), %u ray pipeline build(s) "
                      "in flight; the last frame deferred %llu compute dispatch(es), drew %llu placeholder(s), skipped "
                      "%llu draw(s); nothing landed for %lld ms",
                      mLast.hlmsOutstanding, mLast.replayOutstanding, mLast.rayBuildsInFlight, mFrameDeferred,
                      mFramePlaceholders, mFrameSkips, mNow - mLastMoveMs);
        return b;
    }
    /// The last frame's work is all there (the header's SETTLED).
    bool settled() const
    {
        return mHave && mQuietFrame && (mPlaceholdersByDesign || mFramePlaceholders == 0) && framesOwn() == 0;
    }
    /// The background compiler's jobs that are a frame's own: its queue less the REPLAY class's (the header's SETTLED).
    unsigned framesOwn() const
    {
        return mLast.hlmsOutstanding - std::min(mLast.hlmsOutstanding, mLast.replayOutstanding);
    }
    /// THE PLACEHOLDERS' STEP DRAWS PLACEHOLDERS BY DESIGN (the compiler's placeholders-only mode: every draw takes the
    /// placeholder for its pass and nothing else), so while it is on a placeholder draw is no unfinished work and that
    /// step's drain settles on the queue, the deferrals and the skips. Counted, it never settled: the drain ended at
    /// kStallMs, 120 s of every cold gate (SHADER-SYSTEM-1 7.2, spikes/shader-system-1/w1/g5/repro-shadercache.app.cold).
    void placeholdersByDesign(bool on) { mPlaceholdersByDesign = on; }
    /// Nothing has moved for kStallMs (the header's STALLED).
    bool stalled() const { return mHave && mNow - mLastMoveMs >= kStallMs; }
    const Sample &last() const { return mLast; }

private:
    Sample mLast;
    bool mHave = false, mQuietFrame = false, mPlaceholdersByDesign = false;
    long long mLastMoveMs = 0, mNow = 0, mFirstMs = 0;
    unsigned long long mFrameDeferred = 0, mFramePlaceholders = 0, mFrameSkips = 0;
};

/// A CORE STEP's BOUND (SHADER-SYSTEM-1 7.2). The step's predicate (services/openset.h) is a law in FRAMES only while
/// the background compiler is idle: an intake closes two publishes after its last request, the core world's attaches
/// stream in a few frames. While permutations are on the compiler the step waits on WALL work, which no frame count can
/// bound (the header's STALLED): on a cold driver the editor helpers' 59 compiles took 6.3 s, 596 of the step's first
/// 600 frames with permutations on the compiler (spikes/shader-system-1/w1/g6/repro-gate-step4), and a bound in all
/// frames ended the step with its draws still waiting - a FAIL on every first launch on a new machine or driver. So
/// the bound counts the IDLE frames (nothing on the background compiler), and the wall work is bounded where every
/// other wait of the gate is: the settle's stall and ceiling.
class StepBound {
public:
    explicit StepBound(int idleFrames) : mBound(idleFrames) {}
    /// After each of the step's frames, `settle` fed with that frame: true once the step is past its bound.
    bool feed(const Settle &settle)
    {
        if (settle.framesOwn() == 0) ++mIdle;
        return mIdle >= mBound || settle.stalled() || settle.pastCeiling();
    }
    int idleFrames() const { return mIdle; }

private:
    int mBound = 0, mIdle = 0;
};

}  // namespace gatesettle
