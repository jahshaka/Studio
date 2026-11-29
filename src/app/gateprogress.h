#pragma once
// THE STARTUP GATE's BAR (SHADER-SYSTEM-1 stage 7.2): the whole gate's progress over its n steps, each step's share filled
// by its landed of requested (the splash's line: "Preparing shaders — N of M", the gate's sums). A pure
// function of what the engine publishes each frame (AsyncShaderStats::sets, 7.4a), so its law is a CPU row
// (app.gate_progress, tests/app/test_gate_progress.cpp): no Qt, no engine.
//
// THE STEP's WORK is what the two FRAME sets - Materials (the frames' graphics permutations) and Lighting (their compute
// permutations), the sets a step's end reads (services/openset.h) - took in since the step began: every batch that
// opened inside it, with its total as the engine fixes it at its intake's close (a batch's total never falls, nor its
// landings; a closed batch never reopens - a later request opens the next one, and the one before moves to
// batches[1]). A batch already open when the step began counts only what it took in and landed after.
//
// THE BAR = (step index + landed / total) / n, scaled to kScale: never back (a total that grows while its intake is open
// lowers landed / total - the bar holds), and NEVER 0 WHILE WORK REMAINS (the domain rule: the first step's first
// request in flight already moves it off zero).

namespace gateprogress {

constexpr int kScale = 1000;
/// The frame sets the step's work counts, in AsyncShaderStats::sets order: Materials, Lighting.
constexpr int kSets = 2;

/// One batch as published (AsyncShaderStats::BuildSet::Batch).
struct Batch {
    unsigned landed = 0, total = 0, inFlight = 0;
    bool intakeOpen = false;
};
/// One set's two newest batches as published: batches[0] and batches[1].
struct Set {
    Batch newest, before;
};

/// The step's work, fed after every frame.
class Work {
public:
    /// The step begins: what the sets hold now is not the step's.
    void begin(const Set (&sets)[kSets])
    {
        for (int i = 0; i < kSets; ++i) mSeen[i] = sets[i].newest;
        mLanded = mTotal = 0;
        mInFlight = inFlight(sets);
    }
    void feed(const Set (&sets)[kSets])
    {
        for (int i = 0; i < kSets; ++i) {
            const Batch &now = sets[i].newest;
            // A CLOSED BATCH NEVER REOPENS: closed before and open now is a new batch, and the one seen is batches[1]
            if (!mSeen[i].intakeOpen && now.intakeOpen) {
                add(sets[i].before, mSeen[i]);
                mSeen[i] = Batch();
            }
            add(now, mSeen[i]);
            mSeen[i] = now;
        }
        mInFlight = inFlight(sets);
    }
    unsigned total() const { return mTotal; }
    unsigned landed() const { return mLanded < mTotal ? mLanded : mTotal; }
    /// The domain rule's remaining: the larger of what is not landed and what is in flight.
    unsigned remaining() const
    {
        const unsigned open = mTotal - landed();
        return open > mInFlight ? open : mInFlight;
    }

private:
    static unsigned inFlight(const Set (&sets)[kSets])
    {
        unsigned n = 0;
        for (int i = 0; i < kSets; ++i) n += sets[i].newest.inFlight + sets[i].before.inFlight;
        return n;
    }
    void add(const Batch &now, const Batch &seen)
    {
        if (now.total > seen.total) mTotal += now.total - seen.total;
        if (now.landed > seen.landed) mLanded += now.landed - seen.landed;
    }
    Batch mSeen[kSets];
    unsigned mLanded = 0, mTotal = 0, mInFlight = 0;
};

/// The bar, fed after every frame: its value in [0, kScale].
class Bar {
public:
    int feed(int index, int count, unsigned landed, unsigned total, unsigned remaining)
    {
        int v = 0;
        if (count > 0) {
            const double inStep = total > 0 ? double(landed < total ? landed : total) / double(total) : 0.0;
            v = int(double(kScale) * (double(index) + inStep) / double(count));
        }
        v = v < 0 ? 0 : (v > kScale ? kScale : v);
        if (remaining > 0 && v == 0) v = 1;   // never 0 while work remains
        if (v > mValue) mValue = v;           // never back
        return mValue;
    }
    int value() const { return mValue; }

private:
    int mValue = 0;
};

}   // namespace gateprogress
