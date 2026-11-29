// THE REFERENCE's CELLS (GATHER-TRUTH-1 stage 0): the closed rooms' inner skin - ONE predicate for the fixtures that read
// it (test_gi_feedback_closed_box.cpp, test_gi_bounce_series.cpp, test_gi_mirror_closed_form.cpp), the generator that
// writes the mirror room's cells (lobe_reference.cpp) and the row that proves the map whole (gi.reference_lookup) - and
// the generator's data files (run.sh writes them) read, a skin voxel mapped to its row. Pure arithmetic: no engine.
#pragma once
#include <cmath>
#include <cstdio>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <tuple>

namespace refcells {
// the closed rooms' inner box: the sealed 8 x 4 x 8 m room of gi.feedback_closed_box, gi.bounce_series and
// gi.mirror_closed_form (its floor at y = 0, centred on x and z)
constexpr float kHalfX = 4.0f, kHalfZ = 4.0f, kHeight = 4.0f;

/// THE INNER SKIN: a cell of size `cell` centred at p inside the room's inner box grown by a cell and not inside it shrunk
/// by a cell, a metre from every edge of the face it is on (the corners' gather sees another mix); `in` returns the
/// inward normal of the face it lies on (the nearest). False: not a skin cell.
inline bool innerSkin(const float p[3], float cell, float in[3])
{
    const bool inGrown = std::fabs(p[0]) < kHalfX + cell && std::fabs(p[2]) < kHalfZ + cell && p[1] > -cell &&
                         p[1] < kHeight + cell;
    const bool inShrunk = std::fabs(p[0]) < kHalfX - cell && std::fabs(p[2]) < kHalfZ - cell && p[1] > cell &&
                          p[1] < kHeight - cell;
    if (!inGrown || inShrunk) return false;
    int near = 0;
    near += std::fabs(p[0]) > kHalfX - 1.0f ? 1 : 0;
    near += std::fabs(p[2]) > kHalfZ - 1.0f ? 1 : 0;
    near += (p[1] < 1.0f || p[1] > kHeight - 1.0f) ? 1 : 0;
    if (near > 1) return false;
    in[0] = in[1] = in[2] = 0.0f;
    const float dx = kHalfX - std::fabs(p[0]), dz = kHalfZ - std::fabs(p[2]), dy0 = p[1], dy1 = kHeight - p[1];
    const float dmin = std::fmin(std::fmin(std::fabs(dx), std::fabs(dz)), std::fmin(std::fabs(dy0), std::fabs(dy1)));
    if (dmin == std::fabs(dy0)) in[1] = 1.0f;
    else if (dmin == std::fabs(dy1)) in[1] = -1.0f;
    else if (dmin == std::fabs(dx)) in[0] = p[0] > 0.0f ? -1.0f : 1.0f;
    else in[2] = p[2] > 0.0f ? -1.0f : 1.0f;
    return true;
}

/// gi.mirror_closed_form's grid: the five matte faces' 0.5 m midpoint grid (card_closed_form's, in proportion to the
/// area), the -z wall (the mirror's) excluded - `each(face, x, y, z, nx, ny, nz)`, face 0 floor, 1 ceiling, 2 -x, 3 +x, 5 +z
template <typename F> void mirrorGrid(F &&each)
{
    for (float a = -3.75f; a < 4.0f; a += 0.5f)
        for (float b = -3.75f; b < 4.0f; b += 0.5f) {
            each(0, a, 0.0f, b, 0.0f, 1.0f, 0.0f);
            each(1, a, kHeight, b, 0.0f, -1.0f, 0.0f);
        }
    for (float a = -3.75f; a < 4.0f; a += 0.5f)
        for (float y = 0.25f; y < kHeight; y += 0.5f) {
            each(2, -kHalfX, y, a, 1.0f, 0.0f, 0.0f);
            each(3, kHalfX, y, a, -1.0f, 0.0f, 0.0f);
            each(5, a, y, kHalfZ, 0.0f, 0.0f, -1.0f);
        }
}

/// a coordinate's cell on a lattice of size C whose centres sit at (k + 0.5) C: k = floor(t / C), refused (false) when t
/// is not a centre to a thousandth of a cell (a voxel off the reference's lattice)
inline bool cellOf(double t, double C, int &k)
{
    k = int(std::floor(t / C));
    return std::fabs(t / C - (k + 0.5)) < 1e-3;
}

/// THE CELL's KEY in a data file: the closed box's (box_feedback.ref, room_bounce_series.ref; folded by the box's
/// symmetry) - floor and ceiling 'F' (floor(|x| / C), floor(|z| / C)), a wall x = +-HX 'W' (floor(|z| / C), floor(y / C)),
/// a wall z = +-HZ 'W' (floor(|x| / C), floor(y / C)); the mirror room's (mirror_room.ref; folded in x and y alone, the
/// mirror on the -z wall) - 'F' (floor(|x| / C), floor(z / C)), the +-x walls 'X' (floor(z / C), floor(y / C)), the +z wall
/// 'Z' (floor(|x| / C), floor(y / C)), the mirror's face none
struct Key {
    char face = 0;
    int k1 = 0, k2 = 0;
};
inline bool boxKey(const float p[3], const float in[3], double C, Key &key)
{
    const double x = std::fabs(p[0]), y = p[1], z = std::fabs(p[2]);
    key.face = in[1] != 0.0f ? 'F' : 'W';
    if (in[1] != 0.0f) return cellOf(x, C, key.k1) && cellOf(z, C, key.k2);
    return cellOf(in[0] != 0.0f ? z : x, C, key.k1) && cellOf(y, C, key.k2);
}
inline bool mirrorKey(const float p[3], const float in[3], double C, Key &key)
{
    if (in[2] > 0.5f) return false;   // (the mirror's own face)
    const double x = std::fabs(p[0]), y = p[1], z = p[2];
    key.face = in[1] != 0.0f ? 'F' : in[0] != 0.0f ? 'X' : 'Z';
    if (in[1] != 0.0f) return cellOf(x, C, key.k1) && cellOf(z, C, key.k2);
    return cellOf(in[0] != 0.0f ? z : x, C, key.k1) && cellOf(y, C, key.k2);
}

/// A DATA FILE: its sources' sha (the header's "sources sha256 <16 hex>"), its cell rows per cell size C ('C <size>' opens
/// a size; '<face> k1 k2 M bound'), and its single rows ('<word> M bound': the pair's surfaces '0' / '1', the mirror room's
/// 'G0' / 'G1' grid means)
struct Table {
    std::string sha;
    std::map<std::tuple<long, char, int, int>, std::pair<double, double>> cells;   // (C in 1e-6 m, face, k1, k2)
    std::map<std::string, std::pair<double, double>> singles;
    static long sizeKey(double C) { return std::lround(C * 1e6); }
    bool find(double C, const Key &k, double &M, double &bound) const
    {
        const auto it = cells.find({ sizeKey(C), k.face, k.k1, k.k2 });
        if (it == cells.end()) return false;
        M = it->second.first;
        bound = it->second.second;
        return true;
    }
};
inline bool load(const std::string &path, Table &t, std::string &err)
{
    std::ifstream f(path);
    if (!f) { err = "cannot read " + path; return false; }
    std::string line;
    long size = -1;
    while (std::getline(f, line)) {
        if (line.empty()) continue;
        if (line[0] == '#') {
            const size_t at = line.find("sources sha256 ");
            if (at != std::string::npos && t.sha.empty()) t.sha = line.substr(at + 15, 16);
            continue;
        }
        std::istringstream in(line);
        std::string word;
        in >> word;
        if (word == "C") {
            double C = 0.0;
            in >> C;
            size = Table::sizeKey(C);
            continue;
        }
        if (word.size() == 1 && (word[0] == 'F' || word[0] == 'W' || word[0] == 'X' || word[0] == 'Z')) {
            int k1 = 0, k2 = 0;
            double M = 0.0, b = 0.0;
            if (size < 0 || !(in >> k1 >> k2 >> M >> b)) { err = path + ": a cell row outside a size: " + line; return false; }
            t.cells[{ size, word[0], k1, k2 }] = { M, b };
            continue;
        }
        double M = 0.0, b = 0.0;
        if (!(in >> M >> b)) { err = path + ": an unread row: " + line; return false; }
        t.singles[word] = { M, b };
    }
    if (t.sha.size() != 16) { err = path + ": no sources sha in its header"; return false; }
    return true;
}
}   // namespace refcells
