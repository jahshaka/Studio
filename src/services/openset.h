#ifndef OPENSET_H
#define OPENSET_H

// THE SET HAS LANDED (SHADER-SYSTEM-1 stage 7.1): the one rule that ends an open's step - an interactive open
// draws its world while the world's shaders compile on the service, and it is over when this says so (or at the
// step's bound, EngineSceneViewport::kOpenStepFrames). Called by the step (EngineSceneViewport::stepOpen) over
// what the frame just drawn published; the open's dialog (7.3) and the headset (7.6) read the same answer.
//
//   (a) THE INTAKE CLOSED: the mirror owes no attach (SceneMirror::attachesOwed) and the two frame sets' newest
//       batches - Materials (the frame's graphics permutations) and Lighting (its compute permutations) - have
//       closed their intake: the engine closes a batch after two publishes with no new request (BuildSets.h,
//       kQuietFramesToClose; app.asyncShaders().sets), so "requests stopped moving" is the engine's one rule,
//       never a second count here.
//   (b) THE PICTURE: the frame just drawn drew no placeholder and skipped no draw (Completeness::terms 1 and 2
//       clear) and the sky's environment landed (PublishedFrame::environmentPending false).
// Rays (terms 4, 32), textures (8) and deferred compute dispatches (64) STREAM: they never hold an open.
//
// Header-only and pure: no Qt, no engine - its CPU row (project.set_landed_rule) feeds recorded sequences.

namespace openset {

/// What one frame published, as the step reads it.
struct Frame {
    unsigned attachesOwed = 0;
    bool materialsIntakeOpen = false;
    bool lightingIntakeOpen = false;
    unsigned terms = 0;              ///< PublishedFrame::Completeness::terms of the frame just drawn
    bool environmentPending = false;
};

/// Completeness::terms' bits that hold an open: a placeholder drawn, a pending draw skipped.
constexpr unsigned kHoldingTerms = 1u | 2u;

inline bool landed(const Frame &f)
{
    return f.attachesOwed == 0 && !f.materialsIntakeOpen && !f.lightingIntakeOpen &&
           (f.terms & kHoldingTerms) == 0 && !f.environmentPending;
}

}   // namespace openset

#endif   // OPENSET_H
