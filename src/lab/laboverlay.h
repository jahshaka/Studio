// jahlab — THE F3 ROWS (LAB-1 stage 1): a pure function of the engine's readouts (RenderStats + the scene's
// AtomDrawStatus) and the lab's state, drawn through the engine's own overlay (View::setOverlay(ViewOverlayDesc
// {lines})). The shape of the app's rows (src/viewport/statsrows.h compose — copied as a function, not linked):
// same numbers in, same strings out.
#pragma once

#include "jahshaka/engine/Shaders.h"   // BuildProgressRow: a header-only struct (no engine link here)

#include <string>
#include <vector>

namespace lab {

using BuildRows = std::vector<jahshaka::engine::BuildProgressRow>;

struct OverlayInput
{
    double frameMs = 0.0, fps = 0.0;              ///< RenderStats' rolling average
    bool counted = false;                         ///< RenderStats::metricsRecording (false = the counts read "-")
    unsigned long long sceneTriangles = 0;        ///< the document's level-0 triangles (the authored content)
    unsigned long long submittedTriangles = 0, draws = 0;
    bool atomOn = false, cutValid = false;
    unsigned atomItems = 0, pbsItems = 0, pending = 0;
    unsigned long long cutTriangles = 0;
    unsigned cutClusters = 0, occluded = 0, disoccluded = 0;
    std::string tier, view;
    bool gi = true, occlusion = true, draw = true;
    float cam[3] = {}, target[3] = {};
    unsigned long long frame = 0;
    /// the engine script (LAB-SCRIPTS-1): its place in the scripts folder ("2 of 5: demo.js"; empty: no js row), the
    /// folder, its state ("loaded", "ran ok, 3 checks", "FAILED (1)", "ran: no checks", "no scripts in <folder>") and
    /// the first error line of its last run
    std::string js, jsFolder, jsState, jsError;
    /// WHAT BUILDS (lab 0.4): the engine's ONE rule's answer, buildProgressRows (empty: no work, no row)
    BuildRows building;
};

/// The rows, top to bottom.
std::vector<std::string> overlayRows(const OverlayInput &in);

/// LAB 0.4, THE LAB SAYS WHAT IT BUILDS - every word from the engine's ONE rule's rows (jahshaka/engine/Shaders.h
/// buildProgressRows: remaining never 0 while a set's work is in flight; done = intake closed and remaining 0).
/// One row's words: "<set> <remaining> left (<landed> of <total>)", "<set> done (<landed> of <total>)"; the set's
/// older batch (batch 1) is named "<set> (older batch)".
std::string buildingLine(const jahshaka::engine::BuildProgressRow &r);
/// The LAB BUILDING lines to print now, ONCE PER CHANGE: "LAB BUILDING " + each row of `now` whose words differ from
/// the same set's same batch in `prev` (the caller's previous answer) or that `prev` did not have.
std::vector<std::string> buildingPrints(const BuildRows &now, const BuildRows &prev);
/// A set's NEWEST batch ENDED in this answer: a batch-0 row of one of `sets` done now that `prev` did not show done
/// (the rule shows a set done only after an answer that showed it working). Lab 0.5's save at a batch's end.
bool batchEnded(const BuildRows &now, const BuildRows &prev, const std::vector<std::string> &sets);
/// A count with thousands separators ("1,234,567").
std::string grouped(unsigned long long n);

}   // namespace lab
