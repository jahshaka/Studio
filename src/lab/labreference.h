// jahlab — THE REFEREE's VERB (PHOTON-REBUILD S0 a5; the lead repo's SPECS/team/architect/DESIGN-photon-S0.md § 2):
// `reference take | compare | region` (labcommands.h parses them) run against an engine, a scene and the view that draws
// it - Session::exec hands its own in, a row hands its fixture's (tests/lab/test_lab_reference_verb.cpp). The take is
// Scene::reference through View::referenceCamera, stored as a .jref with its KEY; the comparison is the ONE law of
// src/referee/referencelaw.h (judgeAgainstReference, printReferenceLaws, referenceKey), linked, never copied.
//
// THE FILE `<dir>/<file>.jref`: a text header, one `<word> <values>` a line - `jref 1`, `key <sha256 hex>`, `size <w> <h>`,
// `cameras <n>`, `batches <B>`, `samples <paths a batch>`, `seed <s>`, `target <codes>`, `converged <share>`, `counts <cut>
// <non-finite> <strays> <sky escapes>`, `end` - then the doubles, little-endian: the pure mask (w x h x cameras bytes),
// then for each term in ReferenceTerm's order its mean, its SE and its EVEN half (w x h x cameras x 3 doubles each; the
// odd half is 2 x mean - even: B is even). A stored take answers only the scene its key was taken of.
#pragma once

#include "labcommands.h"

#include <functional>
#include <string>

namespace jahshaka { namespace engine { class Engine; class Scene; class View; } }

namespace lab {

/// What a verb runs against: the engine, the scene the view draws, the view (its camera and its radiance), the picture's
/// size, the folder takes live in (<data root>/reference), and the lab's frame (n frames drawn: the takes' gap).
struct ReferenceContext {
    jahshaka::engine::Engine *engine = nullptr;
    jahshaka::engine::Scene *scene = nullptr;
    jahshaka::engine::View *view = nullptr;
    unsigned width = 0, height = 0;
    std::string dir;
    std::function<void(int)> frames;
};

/// What a verb answered: done (a take stored, a comparison judged - its laws may still fail), or REFUSED with the reason
/// (an unconverged take, a missing file, a stale key, a refused scene...); `laws` whether every LAW line it printed held.
struct ReferenceOutcome {
    bool refused = false;
    std::string why;
    bool laws = true;
    double bias = 0.0, outside = 0.0;   ///< the comparison's last judged channel (the row's control)
};

/// THE ENGINE's TAKES ARE THIS MANY FRAMES APART (referencelaw.h: three takes whose noise is independent; no part
/// publishes its history's length yet, so the gap is the lab's - a frozen picture's takes are equal whatever it is).
constexpr int kReferenceTakeGapFrames = 8;

ReferenceOutcome runReference(const ReferenceContext &ctx, const ReferenceCommand &cmd);

}   // namespace lab
