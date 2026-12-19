// engine.frame_ring (PHOTON-S1 d; irisgl engine/src/FrameRing.h, the lead's ruling of 2026-12-19) - THE HOST NEVER
// REWRITES A RING SLOT A FRAME IN FLIGHT BOUND. The ray tier's hit table and material table are rings of host-written
// buffers; a job reads the slot published when it RECORDED. A job recorded EARLY in a frame (the GI step's voxel-side
// gathers run before updateRayQuery publishes) binds the slot the frame's publish then leaves.
// THE LAW, on the ring's own bookkeeping over counted frames (framesInFlight 3, three slots, Ogre's frame counter): every
// write the ring lets into a HELD slot at frame w finds that slot's last bind b with w - b >= framesInFlight (frame b
// retired: the pin's flushGpuDelayedBlocks law); a write the ring refuses (pick -1) takes a fresh buffer.
//   (1) a table written every frame (a scrolling material), no early job: the law, and the ring re-makes NOTHING once
//       full (decision 16.2's: one write a frame reuses the slot left framesInFlight frames ago). CONTROL: its writes
//       rewrite held slots (above zero).
//   (2) written every frame, an early job every frame: the law (no write lands in a slot a frame in flight bound).
//   (3) written every frame, an early job every fourth frame (a cascade rebuild now and then): the law.
//   (4) written, left unwritten for frames, written again (decision 14.7's case), early jobs every frame: the law.
// RED ONCE (spikes/photon-s1e/red-once/engine.frame_ring.txt): the publish stamping the leaving slot "now - 1" (the
// rule before the ruling) - (2), (3) and (4) FAIL with writes into slots their own frame bound.
#include "FrameRing.h"

#include <cstdio>

using jahshaka::engine::detail::FrameRingSlots;

static int failures = 0;
#define CHECK(cond, ...) do { if (cond) { std::printf("ok:   "); std::printf(__VA_ARGS__); std::printf("\n"); } \
    else { std::printf("FAIL: "); std::printf(__VA_ARGS__); std::printf("\n"); ++failures; } std::fflush(stdout); } while (0)

namespace {

constexpr unsigned kSlots = 3u;
constexpr unsigned kInFlight = 3u;

struct Run {
    unsigned violations = 0u;   ///< writes into a held slot a frame still in flight bound
    unsigned rewrites = 0u;     ///< writes into a held slot (the control)
    unsigned fresh = 0u;        ///< writes the ring refused a held slot for (a fresh buffer)
    unsigned freshAfterFill = 0u;
};

/// Frames 1..frames: an early job (when early(w)) binds the published slot; the table is written (when written(w)) -
/// the ring's pick, else a fresh buffer in the next slot; the frame's later jobs bind the published slot.
template <class Early, class Written> Run run(unsigned frames, Early early, Written written) {
    FrameRingSlots<kSlots> ring;
    unsigned lastBind[kSlots] = {};   // per slot: the last frame a job bound its buffer (0: none)
    bool held[kSlots] = {};
    Run r;
    for (unsigned w = 1u; w <= frames; ++w) {
        if (early(w) && ring.published >= 0) {
            ring.bound(w);
            lastBind[ring.published] = w;
        }
        if (written(w)) {
            int s = ring.pick(w, kInFlight);
            if (s < 0) {
                s = (ring.published + 1) % int(kSlots);
                held[s] = false;   // (a fresh buffer: the old one retires behind the fence)
                lastBind[s] = 0u;
                ++r.fresh;
                if (w > kSlots) ++r.freshAfterFill;
            }
            if (held[s]) {
                ++r.rewrites;
                if (lastBind[s] != 0u && w - lastBind[s] < kInFlight) {
                    ++r.violations;
                    std::printf("  frame %u: slot %d rewritten, bound at frame %u (in flight)\n", w, s, lastBind[s]);
                }
            }
            held[s] = true;
            ring.publish(s, w);
        } else {
            ring.bound(w);
        }
        lastBind[ring.published] = w;   // the frame's jobs after the publish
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
        const Run r = run(30u, never, every);
        CHECK(r.violations == 0u, "(1) written every frame, no early job: no slot rewritten in flight (%u)", r.violations);
        CHECK(r.freshAfterFill == 0u, "(1) the full ring re-makes nothing (%u fresh after the fill)", r.freshAfterFill);
        CHECK(r.rewrites > 0u, "(1) CONTROL: the writes rewrite held slots (%u)", r.rewrites);
    }
    {
        const Run r = run(30u, every, every);
        CHECK(r.violations == 0u, "(2) written every frame, an early job every frame: no slot rewritten in flight (%u; "
              "%u fresh buffers)", r.violations, r.fresh);
    }
    {
        const Run r = run(30u, [](unsigned w) { return w % 4u == 0u; }, every);
        CHECK(r.violations == 0u, "(3) written every frame, an early job every fourth: no slot rewritten in flight (%u; "
              "%u fresh, %u rewrites)", r.violations, r.fresh, r.rewrites);
    }
    {
        const Run r = run(30u, every, [](unsigned w) { return w <= 3u || (w >= 10u && w <= 12u) || w == 20u || w == 22u; });
        CHECK(r.violations == 0u, "(4) written, unwritten for frames, written again, early jobs: no slot rewritten in "
              "flight (%u; %u rewrites)", r.violations, r.rewrites);
    }
    if (failures) std::printf("engine.frame_ring: FAILED (%d)\n", failures);
    else std::printf("engine.frame_ring: PASSED\n");
    std::fflush(stdout);
    return failures ? 1 : 0;
}
