// lab.building_rows — THE LAB SAYS WHAT IT BUILDS (SHADER-SYSTEM-1 lab 0.4; irisgl/lab/laboverlay.h buildingLine /
// buildingPrints / batchEnded). CPU: the engine's ONE rule (irisgl/engine/src/BuildProgress.cpp buildProgressRows,
// compiled in) over recorded published sets, then the lab's words over its rows.
// LAWS:
//   (1) HIDDEN AT NO WORK: no set with work -> no rule row, no overlay "building:" row, nothing printed;
//   (2) NEVER "0 left" OR "done" WHILE WORK REMAINS: at every step of the sequence, a set with work in flight or not
//       landed prints and shows a line whose remaining is above zero (the rule's never-zero max, here with every job landed
//       but one still in flight, and an intake open with more in flight than requested);
//   (3) ONCE PER CHANGE: the same answer again prints nothing; one set's change prints exactly its one line;
//   (4) A BATCH's END IS SEEN ONCE (lab 0.5's save): the step its newest batch turns done, never on the step after,
//       never for a set outside the watched three.
// CONTROL: the sequence printed lines (above zero) and the overlay showed its row.
#include <cstdio>
#include <string>
#include "laboverlay.h"

using jahshaka::engine::AsyncShaderStats;
using jahshaka::engine::buildProgressRows;

static int gFail = 0;
static void check(bool ok, const std::string &what) { std::printf("%s: %s\n", ok ? "ok" : "FAIL", what.c_str()); if (!ok) ++gFail; }

static AsyncShaderStats sets()
{
    AsyncShaderStats s;
    const char *names[5] = { "Materials", "Lighting", "Ray tracing", "Textures", "Lighting the world" };
    for (int i = 0; i < 5; ++i) s.sets[i].name = names[i];
    return s;
}
static void batch(AsyncShaderStats &s, int set, unsigned landed, unsigned total, unsigned inFlight, bool open)
{
    AsyncShaderStats::BuildSet::Batch &b = s.sets[set].batches[0];
    b.landed = landed;
    b.total = total;
    b.inFlight = inFlight;
    b.intakeOpen = open;
}
static bool hasBuildingRow(const lab::BuildRows &rows)
{
    lab::OverlayInput in;
    in.building = rows;
    for (const std::string &r : lab::overlayRows(in))
        if (r.rfind("building:", 0) == 0) return true;
    return false;
}

int main()
{
    const std::vector<std::string> watched = { "Materials", "Lighting", "Ray tracing" };
    // (1) no work
    lab::BuildRows prev;
    const lab::BuildRows none = buildProgressRows(sets(), prev);
    check(none.empty() && !hasBuildingRow(none) && lab::buildingPrints(none, prev).empty() &&
              !lab::batchEnded(none, prev, watched),
          "(1) no work: no rule row, no overlay row, nothing printed, no batch end");

    // THE SEQUENCE: Materials' intake opens with more in flight than requested, closes, lands all but one job still in
    // flight, then lands; Textures works and ends beside it (not a watched set)
    struct Step { unsigned landed, total, inFlight; bool open; unsigned tLanded, tTotal, tInFlight; };
    const Step seq[] = {
        { 0, 2, 3, true, 0, 0, 0 },    // intake open: 3 in flight, 2 requested
        { 0, 2, 3, true, 0, 0, 0 },    // the same answer again
        { 1, 4, 3, false, 0, 1, 1 },   // closed at 4; Textures asks for 1
        { 4, 4, 1, false, 0, 1, 1 },   // all landed, one still in flight (awaiting its publish)
        { 4, 4, 0, false, 1, 1, 0 },   // Materials done; Textures done
        { 4, 4, 0, false, 1, 1, 0 },   // the step after
    };
    int printed = 0, zeroWhileWork = 0, endsAt = -1, ends = 0, rowShown = 0;
    std::vector<std::string> atStep[6];
    for (int i = 0; i < 6; ++i) {
        AsyncShaderStats s = sets();
        batch(s, 0, seq[i].landed, seq[i].total, seq[i].inFlight, seq[i].open);
        batch(s, 3, seq[i].tLanded, seq[i].tTotal, seq[i].tInFlight, false);
        const lab::BuildRows rows = buildProgressRows(s, prev);
        atStep[i] = lab::buildingPrints(rows, prev);
        printed += int(atStep[i].size());
        if (hasBuildingRow(rows)) ++rowShown;
        const bool works = seq[i].inFlight > 0 || seq[i].landed < seq[i].total || seq[i].open;
        // "0 left" or "done" said of Materials while its work remains, on the overlay's row or a printed line
        const auto saysNone = [](const std::string &l) {
            return l.find("Materials") != std::string::npos &&
                   (l.find(" 0 left") != std::string::npos || l.find(" done ") != std::string::npos);
        };
        for (const jahshaka::engine::BuildProgressRow &r : rows)
            if (works && saysNone(lab::buildingLine(r))) ++zeroWhileWork;
        for (const std::string &l : atStep[i])
            if (works && saysNone(l)) ++zeroWhileWork;
        if (lab::batchEnded(rows, prev, watched)) { ++ends; if (endsAt < 0) endsAt = i; }
        for (const std::string &l : atStep[i]) std::printf("  step %d: %s\n", i, l.c_str());
        prev = rows;
    }
    check(zeroWhileWork == 0, "(2) never a Materials \"0 left\" or \"done\" while its work remains (" +
                                  std::to_string(zeroWhileWork) + " lines)");
    check(atStep[3].size() == 1 && atStep[3][0] == "LAB BUILDING Materials 1 left (4 of 4)",
          "(2) all landed with one in flight reads \"1 left (4 of 4)\" (" + (atStep[3].empty() ? std::string("-") : atStep[3][0]) + ")");
    check(atStep[0].size() == 1 && atStep[0][0] == "LAB BUILDING Materials 3 left (0 of 2)",
          "(2) an open intake with 3 in flight of 2 requested reads \"3 left (0 of 2)\"");
    check(atStep[1].empty(), "(3) the same answer again prints nothing (" + std::to_string(atStep[1].size()) + ")");
    check(atStep[2].size() == 2, "(3) Materials' change and Textures' first row print their two lines (" +
                                     std::to_string(atStep[2].size()) + ")");
    check(atStep[4].size() == 2 && atStep[4][0] == "LAB BUILDING Materials done (4 of 4)",
          "(3) the end prints each set's done line once");
    check(atStep[5].empty(), "(3) after the end nothing more (" + std::to_string(atStep[5].size()) + ")");
    check(ends == 1 && endsAt == 4, "(4) Materials' batch end seen once, at its step (" + std::to_string(ends) + " at step " +
                                        std::to_string(endsAt) + "); Textures' end never (not watched)");
    check(printed > 0 && rowShown > 0, "CONTROL: lines printed (" + std::to_string(printed) + ") and the overlay row shown (" +
                                           std::to_string(rowShown) + " steps)");

    if (gFail) { std::printf("lab.building_rows: FAILED (%d)\n", gFail); return 1; }
    std::printf("lab.building_rows: PASSED\n");
    return 0;
}
