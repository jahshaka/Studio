#include "laboverlay.h"

#include <cstdio>

namespace lab {

std::string grouped(unsigned long long n)
{
    std::string s = std::to_string(n);
    for (int i = int(s.size()) - 3; i > 0; i -= 3) s.insert(size_t(i), ",");
    return s;
}

std::vector<std::string> overlayRows(const OverlayInput &in)
{
    std::vector<std::string> rows;
    char b[256];
    std::snprintf(b, sizeof b, "%.1f ms/frame   %.0f fps   frame %llu", in.frameMs, in.fps, in.frame);
    rows.push_back(b);
    rows.push_back(grouped(in.sceneTriangles) + " scene tris   " +
                   (in.counted ? grouped(in.submittedTriangles) : std::string("-")) + " submitted   " +
                   (in.counted ? grouped(in.draws) : std::string("-")) + " draws");
    if (in.atomOn) {
        rows.push_back("atom: " + (in.cutValid ? grouped(in.cutTriangles) : std::string("-")) + " cut tris   " +
                       (in.cutValid ? grouped(in.cutClusters) : std::string("-")) + " clusters   " +
                       grouped(in.atomItems) + " atom / " + grouped(in.pbsItems) + " pbs objects" +
                       (in.pending ? "   " + grouped(in.pending) + " pending" : std::string()));
        rows.push_back("hidden: " + (in.cutValid ? grouped(in.occluded) : std::string("-")) + " objects occluded   " +
                       (in.cutValid ? grouped(in.disoccluded) : std::string("-")) + " disoccluded");
    } else {
        rows.push_back("atom: off (every object on stock PBS)");
    }
    rows.push_back("tier " + in.tier + "   view " + in.view + "   gi " + (in.gi ? "on" : "off") + "   occlusion " +
                   (in.occlusion ? "on" : "off") + "   draw " + (in.draw ? "on" : "off"));
    std::snprintf(b, sizeof b, "camera %.2f,%.2f,%.2f -> %.2f,%.2f,%.2f", in.cam[0], in.cam[1], in.cam[2], in.target[0],
                  in.target[1], in.target[2]);
    rows.push_back(b);
    if (!in.js.empty()) {
        rows.push_back("js " + in.js + "   F9 run   F10 next   " + in.jsState);
        rows.push_back("scripts: " + in.jsFolder);
        if (!in.jsError.empty()) rows.push_back("js error: " + in.jsError);
    }
    if (!in.building.empty()) {
        std::string row = "building:";
        for (const jahshaka::engine::BuildProgressRow &r : in.building) row += "   " + buildingLine(r);
        rows.push_back(row);
    }
    return rows;
}

std::string buildingLine(const jahshaka::engine::BuildProgressRow &r)
{
    const std::string set = r.name + (r.batch ? " (older batch)" : "");
    const std::string counts = "(" + std::to_string(r.landed) + " of " + std::to_string(r.total) + ")";
    return r.done() ? set + " done " + counts : set + " " + std::to_string(r.remaining) + " left " + counts;
}

std::vector<std::string> buildingPrints(const BuildRows &now, const BuildRows &prev)
{
    std::vector<std::string> out;
    for (const jahshaka::engine::BuildProgressRow &r : now) {
        const std::string line = buildingLine(r);
        bool same = false;
        for (const jahshaka::engine::BuildProgressRow &p : prev)
            same = same || (p.name == r.name && p.batch == r.batch && buildingLine(p) == line);
        if (!same) out.push_back("LAB BUILDING " + line);
    }
    return out;
}

bool batchEnded(const BuildRows &now, const BuildRows &prev, const std::vector<std::string> &sets)
{
    for (const jahshaka::engine::BuildProgressRow &r : now) {
        if (r.batch != 0 || !r.done()) continue;
        bool watched = false, shownDone = false;
        for (const std::string &s : sets) watched = watched || s == r.name;
        // the rule shows a set done only after an answer that showed it working: done now and not done before = ended
        for (const jahshaka::engine::BuildProgressRow &p : prev)
            shownDone = shownDone || (p.name == r.name && p.batch == 0 && p.done());
        if (watched && !shownDone) return true;
    }
    return false;
}

}   // namespace lab
