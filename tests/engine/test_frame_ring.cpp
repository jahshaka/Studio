// engine.frame_ring (PHOTON-S1 d; irisgl engine/src/FrameRing.h, the lead's rulings of 2026-12-19) - THE HOST NEVER
// REWRITES A RING SLOT A FRAME IN FLIGHT BOUND. The ray tier's hit table and material table are rings of host-written
// buffers; a job reads the slot published when it RECORDED, and gets its address only through the ring's ONE DOOR,
// bind(), which stamps the slot (OgreRayQuery.cpp: hitTableOf; the material ring's readers the same). A job recorded
// EARLY in a frame (the GI step's voxel-side gathers run before updateRayQuery publishes) binds the slot the frame's
// publish then leaves.
// THE LAW, on the ring's own bookkeeping over counted frames (framesInFlight 3, Ogre's frame counter; the engine's ring
// is kTableRingSlots = 4 slots): every write the ring lets into a HELD slot at frame w finds that slot's last bind b
// with w - b >= framesInFlight (frame b retired: the pin's flushGpuDelayedBlocks law); a write the ring refuses (pick -1)
// takes a fresh buffer. Every job - early or late - binds through bind(); the oracle (lastBind) is the test's own record
// of which slot each returned ADDRESS names, never the ring's stamps; a sync that writes nothing binds nothing.
//   (1) a table written every frame (a scrolling material), no early job: the law, and the ring re-makes NOTHING once
//       full (decision 16.2's). CONTROL: its writes rewrite held slots (above zero).
//   (2) written every frame, an early job every frame: the law.
//   (3) written every frame, an early job every fourth frame (a cascade rebuild now and then): the law.
//   (4) written, left unwritten for frames, written again (decision 14.7's case), early jobs every frame: the law.
//   (5) THE FOURTH SLOT (the lead's ruling for (d) piece 3): a table written every frame under an early job every frame
//       allocates NOTHING after the warm-up (no fresh buffer, no whole-table copy mid-frame: a headset's stutter).
//       CONTROL: the same frames on a ring of framesInFlight slots (the ring before the ruling) take fresh buffers.
//   (6) A FRAME-0 BIND IS A STAMP: a slot bound at Ogre's frame 0 is not read as never bound.
// RED ONCE (spikes/photon-s1f/red-once/engine.frame_ring.txt): bind() returning the address without its stamp (the
// door's stamp deleted) - the early-job cases FAIL with writes into slots their own frame bound. (Before: spikes/
// photon-s1e/red-once/engine.frame_ring.txt, the publish's old "now - 1" stamp.)
#include "FrameRing.h"

#include <cstdint>
#include <cstdio>

using jahshaka::engine::detail::FrameRingSlots;

static int failures = 0;
#define CHECK(cond, ...) do { if (cond) { std::printf("ok:   "); std::printf(__VA_ARGS__); std::printf("\n"); } \
    else { std::printf("FAIL: "); std::printf(__VA_ARGS__); std::printf("\n"); ++failures; } std::fflush(stdout); } while (0)

namespace {

constexpr unsigned kInFlight = 3u;
constexpr unsigned kRingSlots = kInFlight + 1u;   // (OgreRayQuery.cpp kTableRingSlots)

struct Run {
    unsigned violations = 0u;   ///< writes into a held slot a frame still in flight bound
    unsigned rewrites = 0u;     ///< writes into a held slot (the control)
    unsigned fresh = 0u;        ///< writes the ring refused a held slot for (a fresh buffer)
    unsigned freshAfterFill = 0u;
};

/// Frames 1..frames: an early job (when early(w)) binds; the table is written (when written(w)) - the ring's pick, else
/// a fresh buffer in the next slot - and published; the frame's later jobs bind. A buffer's address names its slot and
/// its generation (a fresh buffer is a new address); each bind's slot is read back from the ADDRESS it returned.
template <unsigned N, class Early, class Written> Run run(unsigned frames, Early early, Written written)
{
    FrameRingSlots<N> ring;
    uint64_t address[N] = {};          // per slot: its buffer's address (0: none)
    unsigned lastBind[N] = {};         // per slot: the last frame a job bound its buffer (0: none)
    bool held[N] = {};
    uint64_t nextAddress = 0x1000u;
    Run r;
    const auto bindAt = [&](unsigned w) {
        const uint64_t a = ring.bind(w);
        for (unsigned s = 0; s < N; ++s)
            if (a != 0u && address[s] == a) lastBind[s] = w;
    };
    for (unsigned w = 1u; w <= frames; ++w) {
        if (early(w)) bindAt(w);
        if (written(w)) {
            int s = ring.pick(w, kInFlight);
            if (s < 0) {
                s = (ring.published() + 1) % int(N);
                held[s] = false;   // (a fresh buffer: the old one retires behind the fence)
                address[s] = 0u;
                lastBind[s] = 0u;
                ++r.fresh;
                if (w > N) ++r.freshAfterFill;
            }
            if (held[s]) {
                ++r.rewrites;
                if (lastBind[s] != 0u && w - lastBind[s] < kInFlight) {
                    ++r.violations;
                    std::printf("  frame %u: slot %d rewritten, bound at frame %u (in flight)\n", w, s, lastBind[s]);
                }
            }
            if (!address[s]) address[s] = nextAddress++;
            held[s] = true;
            ring.publish(s, w, address[s]);
        }
        bindAt(w);   // the frame's jobs after the publish
    }
    return r;
}

}   // namespace

int main()
{
    std::printf("== engine.frame_ring: the host never rewrites a ring slot a frame in flight bound\n");
    std::fflush(stdout);
    const auto every = [](unsigned) { return true; };
    const auto never = [](unsigned) { return false; };
    {
        const Run r = run<kRingSlots>(30u, never, every);
        CHECK(r.violations == 0u, "(1) written every frame, no early job: no slot rewritten in flight (%u)", r.violations);
        CHECK(r.freshAfterFill == 0u, "(1) the full ring re-makes nothing (%u fresh after the fill)", r.freshAfterFill);
        CHECK(r.rewrites > 0u, "(1) CONTROL: the writes rewrite held slots (%u)", r.rewrites);
    }
    {
        const Run r = run<kRingSlots>(30u, every, every);
        CHECK(r.violations == 0u, "(2) written every frame, an early job every frame: no slot rewritten in flight (%u; "
              "%u fresh buffers)", r.violations, r.fresh);
    }
    {
        const Run r = run<kRingSlots>(30u, [](unsigned w) { return w % 4u == 0u; }, every);
        CHECK(r.violations == 0u, "(3) written every frame, an early job every fourth: no slot rewritten in flight (%u; "
              "%u fresh, %u rewrites)", r.violations, r.fresh, r.rewrites);
    }
    {
        const Run r = run<kRingSlots>(
            30u, every, [](unsigned w) { return w <= 3u || (w >= 10u && w <= 12u) || w == 20u || w == 22u; });
        CHECK(r.violations == 0u, "(4) written, unwritten for frames, written again, early jobs: no slot rewritten in "
              "flight (%u; %u rewrites)", r.violations, r.rewrites);
    }
    {
        const Run r = run<kRingSlots>(30u, every, every);
        const Run c = run<kInFlight>(30u, every, every);
        CHECK(r.freshAfterFill == 0u && r.rewrites > 0u, "(5) THE FOURTH SLOT: written every frame under an early job "
              "every frame, nothing allocated after the warm-up (%u fresh after the fill; %u rewrites)",
              r.freshAfterFill, r.rewrites);
        CHECK(c.freshAfterFill > 0u && c.violations == 0u, "(5) CONTROL: a ring of framesInFlight slots takes fresh "
              "buffers there (%u after the fill), still within the law (%u)", c.freshAfterFill, c.violations);
    }
    {
        FrameRingSlots<kRingSlots> ring;
        ring.publish(0, 0u, 0x1000u);
        ring.bind(0u);   // a job at Ogre's frame 0
        ring.publish(1, 1u, 0x2000u);
        const int s = ring.pick(1u, kInFlight);
        CHECK(s != 0, "(6) a slot bound at frame 0 is held at frame 1 (pick %d)", s);
    }
    if (failures) std::printf("engine.frame_ring: FAILED (%d)\n", failures);
    else std::printf("engine.frame_ring: PASSED\n");
    std::fflush(stdout);
    return failures ? 1 : 0;
}
