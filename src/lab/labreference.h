// jahlab — THE REFEREE's VERB (PHOTON-REBUILD S0 a5; the lead repo's SPECS/team/architect/DESIGN-photon-S0.md § 2):
// `reference take | compare | region` (labcommands.h parses them) run against an engine, a scene and the view that draws
// it - Session::exec hands its own in, a row hands its fixture's (tests/lab/test_lab_reference_verb.cpp). The take is
// Scene::reference through View::referenceCamera, stored as a .jref with its KEY; the comparison is the ONE law of
// src/referee/referencelaw.h (judgeAgainstReference, printReferenceLaws, referenceKey), linked, never copied.
//
// THE FILE `<dir>/<file>.jref`: a text header, one `<word> <values>` a line - `jref 2`, `key <sha256 hex>`, `size <w> <h>`,
// `cameras <n>`, `batches <B>`, `samples <paths a batch>`, `seed <s>`, `target <codes>`, `converged <share>`, `counts <cut>
// <non-finite> <strays> <sky escapes>`, `end` - then the doubles, little-endian: the pure mask (w x h x cameras bytes),
// then for each term in ReferenceTerm's order its mean, its SE and its EVEN half (w x h x cameras x 3 doubles each; the
// odd half is 2 x mean - even: B is even), then the LAMP HITS (w x h x cameras doubles: ReferenceAnswer::lampHits, the
// hit-count floor's lambda). `jref 3` adds THE ENVIRONMENT it was traced in, `driver <version>` and `gpu <ids>` (a record's
// input includes its environment: CODING_RULES § 5) - a comparison on another driver or card is refused by name. A stored
// take answers only the scene its key was taken of, on the environment it names; a take of another version is refused by
// name, never read (`jref 2` named no environment, `jref 1` had no hits).
#pragma once

#include "labcommands.h"

#include <functional>
#include <string>

namespace jahshaka { namespace engine { class Engine; class Scene; class View; enum class PhotonView; } }

namespace lab {

/// What a verb runs against: the engine, the scene the view draws, the view (its camera and its radiance), the picture's
/// size, the folder takes live in (<data root>/reference), the lab's frame (n frames drawn: the takes' gap), and THE
/// TERM's VIEW: shows the engine's own picture of a term (Scene::setPhotonView) and, when that switched the view, rests
/// the scene again (the switch rebuilds the chain: its histories restart) - false (the reason printed) when it cannot;
/// empty: no term but the one the view shows already can be judged.
struct ReferenceContext {
    jahshaka::engine::Engine *engine = nullptr;
    jahshaka::engine::Scene *scene = nullptr;
    jahshaka::engine::View *view = nullptr;
    unsigned width = 0, height = 0;
    std::string dir;
    std::function<void(int)> frames;
    std::function<bool(jahshaka::engine::PhotonView)> showTerm;
};

/// THE ENVIRONMENT a take is traced in (labreference.h THE FILE, jref 3): the device's driver version as the engine reads
/// it (DeviceInfo::driverVersion) and every display-class PCI device's `vendor:device subvendor:subdevice` (sysfs, in bus
/// order: the records' own card field, scripts/gate_runlog.py _gpu) - "?" where one cannot be read, never equal.
struct ReferenceEnvironment {
    std::string driver, gpu;
    bool operator==(const ReferenceEnvironment &o) const
    {
        return driver == o.driver && gpu == o.gpu && driver != "?" && gpu != "?";
    }
};
ReferenceEnvironment referenceEnvironment(const jahshaka::engine::Engine &engine);

/// What a verb answered: done (a take stored, a comparison judged - its laws may still fail), or REFUSED with the reason
/// (an unconverged take, a missing file, a stale key, a refused scene...); `laws` whether every law it JUDGED held;
/// `outsideWhy` set when a channel's OUTSIDE was refused by name, not judged (the hit-count floor).
struct ReferenceOutcome {
    bool refused = false;
    std::string why;
    bool laws = true;
    std::string outsideWhy;
    double bias = 0.0, outside = 0.0;   ///< the comparison's last judged channel (the row's control)
};

/// THE ENGINE's TAKES' GAP (referencelaw.h: three takes whose noise is independent): FIVE x the history the gather
/// publishes (GatherStatus::historyFrames, GiGather.h: a true mean for h frames, then an EMA at 1 / h - takes 5 h apart
/// share (1 - 1 / h)^(5 h) < e^-5 = 0.7 % of it; 8 frames at h 10 shared 43 %: the S0V final read), read live; when no
/// part publishes one (0: no gather) this floor - a frozen picture's takes are equal whatever the gap.
constexpr int kReferenceTakeHistories = 5;
constexpr int kReferenceTakeGapFloorFrames = 8;

ReferenceOutcome runReference(const ReferenceContext &ctx, const ReferenceCommand &cmd);

}   // namespace lab
