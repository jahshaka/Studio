// gi.card_face_index (GT1-CARDINDEX, the lead's ruling (b) 2026-12-01) - THE GRID PICK IS THE FULL SCAN's, BIT FOR BIT.
// jahCardPick (irisgl rayquery/include/jah_rq_card.glsl) reads, per face grid the hit's instance holds a card of, only the
// cell the hit's position names and the neighbour across an edge within 1/64 cell (irisgl engine/src/CardGrid.h: the
// record, its builder and the proof), each candidate with the full scan's tests, a tie of facings to the LOWER card index.
// THE LAW: over generated instances (1-5 grids of 1-4 x 1-4 cells, axis-aligned and rotated frames, near the origin and
// up to 9 km out, unsplit cells from 5 mm, coplanar overlapping grids whose facings tie bit for bit, a quarter of the
// cells HOLES) and hits (inside a card, ON an inner cell edge and corner within float steps, on the grid's outer edge,
// anywhere around; the card's own axis, a turned one, any), with the captured flag and the depth tests a random verdict
// per card and hit, the grid pick's card equals the full scan's (the first card in index order with the largest facing
// over 0.05 whose u and v lie in [0, 1]) on EVERY hit. The card rows are syncBuffers' float arithmetic, the cells' centres
// layoutCards', the grid records the engine's own builder (buildCardGrids), the pick the shader's order.
// THE BOUND (CardGrid.h): every passing card's u (v) differs from the grid's f minus its column by under 1/128 cell.
// THE CONTROLS (each must read above zero): answers from a NEIGHBOUR cell (the edge rule), ties a lower index won, hole
// candidates, grids the span rejected, answers at the far instances (origins up to 9 km out).
#include "irisgl/engine/src/CardGrid.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <random>
#include <vector>

using namespace jahshaka::engine::detail;

namespace {

struct V3 {
    float x, y, z;
};
// Ogre's Vector3 arithmetic, component by component, and its dotProduct's order
V3 add(V3 a, V3 b) { return V3{ a.x + b.x, a.y + b.y, a.z + b.z }; }
V3 mul(V3 a, float s) { return V3{ a.x * s, a.y * s, a.z * s }; }
float dotV(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
float dot3(const float *a, const float *p) { return a[0] * p[0] + a[1] * p[1] + a[2] * p[2]; }

struct Card {
    CardGridCard g;
    float rowU[4], rowV[4], axis[3];   ///< its GPU record's rows (syncBuffers' arithmetic)
    bool captured;
    unsigned grid, cellU, cellV;       ///< the record it went into, its cell
};

/// syncBuffers' card record rows (OgreSurfaceCache.cpp, the same float arithmetic).
void cardRows(Card &c) {
    const V3 centre{ c.g.centre[0], c.g.centre[1], c.g.centre[2] }, u{ c.g.u[0], c.g.u[1], c.g.u[2] },
        v{ c.g.v[0], c.g.v[1], c.g.v[2] };
    const float invU = 1.0f / (2.0f * c.g.halfU), invV = 1.0f / (2.0f * c.g.halfV);
    c.rowU[0] = u.x * invU; c.rowU[1] = u.y * invU; c.rowU[2] = u.z * invU;
    c.rowU[3] = 0.5f - dotV(centre, u) * invU;
    c.rowV[0] = v.x * invV; c.rowV[1] = v.y * invV; c.rowV[2] = v.z * invV;
    c.rowV[3] = 0.5f - dotV(centre, v) * invV;
    std::memcpy(c.axis, c.g.d, sizeof(c.axis));
}

bool inside(const Card &c, const float *p) {
    const float u = dot3(c.rowU, p) + c.rowU[3], v = dot3(c.rowV, p) + c.rowV[3];
    return !(u < 0.0f || u > 1.0f || v < 0.0f || v > 1.0f);
}

/// THE FULL SCAN, as jahCardPick read before the grids: index order, strict >.
int fullScan(const std::vector<Card> &cards, unsigned firstCard, const float *p, const float *n,
             const std::vector<char> &pass) {
    int best = -1;
    float bestFacing = 0.05f;
    for (unsigned k = 0; k < cards.size(); ++k) {
        const Card &c = cards[k];
        if (!c.captured) continue;
        const float facing = dot3(c.axis, n);
        if (facing <= bestFacing) continue;
        if (!inside(c, p) || !pass[k]) continue;
        best = int(firstCard + k);
        bestFacing = facing;
    }
    return best;
}

struct Counts {
    long long neighbour = 0, ties = 0, holes = 0, spanRejected = 0, far = 0, candidates = 0;
};

float bitsF(unsigned w) {
    float f;
    std::memcpy(&f, &w, sizeof(f));
    return f;
}

/// THE GRID PICK, as jahCardPick reads now (its order, its tests).
int gridPick(const std::vector<Card> &cards, unsigned firstCard, const std::vector<unsigned> &recs, unsigned grids,
             const float *p, const float *n, const std::vector<char> &pass, Counts &counts) {
    bool ok = false;
    unsigned best = 0xFFFFFFFFu;
    float bestFacing = 0.05f;
    bool fromNeighbour = false;
    for (unsigned g = 0; g < grids; ++g) {
        const unsigned *rec = &recs[size_t(g) * 4u * kCardGridEntries];
        const float axis[3] = { bitsF(rec[8]), bitsF(rec[9]), bitsF(rec[10]) };
        const float gridFacing = dot3(axis, n);
        if (gridFacing < bestFacing || (gridFacing == bestFacing && !ok)) continue;
        const float ru[4] = { bitsF(rec[0]), bitsF(rec[1]), bitsF(rec[2]), bitsF(rec[3]) };
        const float rv[4] = { bitsF(rec[4]), bitsF(rec[5]), bitsF(rec[6]), bitsF(rec[7]) };
        const unsigned splitU = std::min(rec[11] & 0xFFu, 4u), splitV = std::min(rec[11] >> 8u, 4u);
        const float fu = dot3(ru, p) + ru[3], fv = dot3(rv, p) + rv[3];
        unsigned u0, u1, v0, v1;
        if (!cardGridSpan(fu, splitU, u0, u1) || !cardGridSpan(fv, splitV, v0, v1)) {
            ++counts.spanRejected;
            continue;
        }
        for (unsigned q = 0; q < 4u; ++q) {
            const unsigned cu = u0 + (q & 1u), cv = v0 + (q >> 1u);
            if (cu > u1 || cv > v1) continue;
            const unsigned i = cardGridCell(rec, cu + splitU * cv);
            if (i == kCardGridHole) {
                ++counts.holes;
                continue;
            }
            ++counts.candidates;
            const Card &c = cards[i - firstCard];
            if (!c.captured) continue;
            const float facing = dot3(c.axis, n);
            const bool wins = facing > bestFacing || (facing == bestFacing && ok && i < best);
            if (!wins) {
                if (ok && facing == bestFacing && inside(c, p) && pass[i - firstCard]) ++counts.ties;
                continue;
            }
            if (!inside(c, p) || !pass[i - firstCard]) continue;
            ok = true;
            best = i;
            bestFacing = facing;
            fromNeighbour = (splitU > 1u && float(cu) != std::floor(fu)) || (splitV > 1u && float(cv) != std::floor(fv));
        }
    }
    if (ok && fromNeighbour) ++counts.neighbour;
    return ok ? int(best) : -1;
}

}   // namespace

int main() {
    std::mt19937 rng(0x6a1c4d6u);
    std::uniform_real_distribution<float> u01(0.0f, 1.0f), u11(-1.0f, 1.0f);
    auto randomUnit = [&](float *v) {
        float l2;
        do {
            v[0] = u11(rng); v[1] = u11(rng); v[2] = u11(rng);
            l2 = v[0] * v[0] + v[1] * v[1] + v[2] * v[2];
        } while (l2 < 0.01f || l2 > 1.0f);
        const float l = std::sqrt(l2);
        v[0] /= l; v[1] /= l; v[2] /= l;
    };
    const V3 triad[3][3] = { { { 0, 1, 0 }, { 0, 0, 1 }, { 1, 0, 0 } },
                             { { 0, 0, 1 }, { 1, 0, 0 }, { 0, 1, 0 } },
                             { { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 } } };
    const unsigned kInstances = 4000u, kHits = 96u;
    long long hits = 0, fails = 0;
    double maxDev = 0.0;
    Counts counts;
    std::vector<unsigned> recs;
    for (unsigned inst = 0; inst < kInstances; ++inst) {
        const bool far = inst % 8u == 7u;
        const unsigned G = 1u + unsigned(u01(rng) * 5.0f) % 5u;
        const unsigned firstCard = unsigned(u01(rng) * 200.0f);
        std::vector<CardGridCard> layout;
        V3 u{}, v{}, d{}, origin{};
        float faceHalfU = 0.0f, faceHalfV = 0.0f;
        for (unsigned g = 0; g < G; ++g) {
            if (g > 0u && u01(rng) < 0.3f) {
                // A COPLANAR NEIGHBOUR (a second desc along the same axis): the same frame's floats, overlapping the last
                origin = add(add(origin, mul(u, u11(rng) * faceHalfU)), mul(v, u11(rng) * faceHalfV));
            } else {
                const unsigned t = unsigned(u01(rng) * 3.0f) % 3u;
                const float sign = u01(rng) < 0.5f ? -1.0f : 1.0f;
                u = triad[t][0]; v = triad[t][1]; d = mul(triad[t][2], sign);
                if (inst % 2u == 1u) {
                    // turned by a random unit quaternion (Ogre's rot * axis, through its matrix)
                    float q[4];
                    q[0] = u11(rng); q[1] = u11(rng); q[2] = u11(rng); q[3] = u11(rng);
                    const float ql = std::sqrt(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3]);
                    for (float &x : q) x /= ql;
                    const float x = q[0], y = q[1], z = q[2], w = q[3];
                    const float m[3][3] = { { 1 - 2 * (y * y + z * z), 2 * (x * y - w * z), 2 * (x * z + w * y) },
                                            { 2 * (x * y + w * z), 1 - 2 * (x * x + z * z), 2 * (y * z - w * x) },
                                            { 2 * (x * z - w * y), 2 * (y * z + w * x), 1 - 2 * (x * x + y * y) } };
                    auto turn = [&](V3 a) {
                        return V3{ m[0][0] * a.x + m[0][1] * a.y + m[0][2] * a.z, m[1][0] * a.x + m[1][1] * a.y + m[1][2] * a.z,
                                   m[2][0] * a.x + m[2][1] * a.y + m[2][2] * a.z };
                    };
                    u = turn(u); v = turn(v); d = turn(d);
                }
                const float reach = far ? 9000.0f : 20.0f;
                origin = V3{ u11(rng) * reach, u11(rng) * reach, u11(rng) * reach };
            }
            const unsigned splitU = 1u + unsigned(u01(rng) * 4.0f) % 4u, splitV = 1u + unsigned(u01(rng) * 4.0f) % 4u;
            // a SPLIT side's cell is at least 1 m (layoutCards' split rule); an unsplit one any card's size
            const float cellU = splitU > 1u ? 0.5f + 2.5f * u01(rng) : 0.005f + 3.0f * u01(rng);
            const float cellV = splitV > 1u ? 0.5f + 2.5f * u01(rng) : 0.005f + 3.0f * u01(rng);
            faceHalfU = cellU * float(splitU);
            faceHalfV = cellV * float(splitV);
            const unsigned gridFirst = unsigned(layout.size());
            for (unsigned sv2 = 0; sv2 < splitV; ++sv2) {
                for (unsigned su2 = 0; su2 < splitU; ++su2) {
                    // layoutCards' cell: its half sizes and its centre, in its float arithmetic
                    CardGridCard c{};
                    c.halfU = faceHalfU / float(splitU);
                    c.halfV = faceHalfV / float(splitV);
                    const V3 centre = add(add(origin, mul(u, (2.0f * su2 + 1.0f - float(splitU)) * c.halfU)),
                                          mul(v, (2.0f * sv2 + 1.0f - float(splitV)) * c.halfV));
                    c.centre[0] = centre.x; c.centre[1] = centre.y; c.centre[2] = centre.z;
                    c.u[0] = u.x; c.u[1] = u.y; c.u[2] = u.z;
                    c.v[0] = v.x; c.v[1] = v.y; c.v[2] = v.z;
                    c.d[0] = d.x; c.d[1] = d.y; c.d[2] = d.z;
                    c.index = unsigned(layout.size());
                    c.gridFirst = gridFirst;
                    c.splitU = splitU;
                    c.splitV = splitV;
                    layout.push_back(c);
                }
            }
        }
        // THE RESIDENT SUBSET (a quarter of the cells holes), in layout order: the card table's block
        std::vector<Card> cards;
        std::vector<CardGridCard> heldG;
        for (const CardGridCard &g : layout) {
            if (u01(rng) < 0.25f) continue;
            Card c{};
            c.g = g;
            cardRows(c);
            c.captured = u01(rng) < 0.9f;
            cards.push_back(c);
            heldG.push_back(g);
        }
        if (cards.empty()) continue;
        recs.assign(size_t(cards.size()) * 4u * kCardGridEntries, 0u);
        const unsigned grids = buildCardGrids(heldG.data(), unsigned(heldG.size()), firstCard, recs.data());
        for (unsigned g = 0; g < grids; ++g) {   // (each card's record and cell, for the bound)
            const unsigned *rec = &recs[size_t(g) * 4u * kCardGridEntries];
            const unsigned sU = rec[11] & 0xFFu;
            for (unsigned cell = 0; cell < kCardGridCells; ++cell) {
                if (cardGridCell(rec, cell) == kCardGridHole) continue;
                Card &c = cards[cardGridCell(rec, cell) - firstCard];
                c.grid = g;
                c.cellU = cell % sU;
                c.cellV = cell / sU;
            }
        }

        std::vector<char> pass(cards.size());
        for (unsigned h = 0; h < kHits; ++h) {
            const Card &ref = cards[unsigned(u01(rng) * float(cards.size())) % cards.size()];
            const V3 cu{ ref.g.u[0], ref.g.u[1], ref.g.u[2] }, cv{ ref.g.v[0], ref.g.v[1], ref.g.v[2] },
                cd{ ref.g.d[0], ref.g.d[1], ref.g.d[2] }, cc{ ref.g.centre[0], ref.g.centre[1], ref.g.centre[2] };
            const unsigned hk = h % 5u;
            float s = u11(rng), t = u11(rng);
            const float tiny = 4e-6f;
            if (hk == 1u) {
                s = (u01(rng) < 0.5f ? -1.0f : 1.0f) + u11(rng) * tiny;   // ON an edge of the cell (inner or outer)
            } else if (hk == 2u) {
                s = (u01(rng) < 0.5f ? -1.0f : 1.0f) + u11(rng) * tiny;   // ON a corner
                t = (u01(rng) < 0.5f ? -1.0f : 1.0f) + u11(rng) * tiny;
            } else if (hk == 3u) {
                s *= 3.0f;   // anywhere around it
                t *= 3.0f;
            }
            V3 P = add(add(add(cc, mul(cu, s * ref.g.halfU)), mul(cv, t * ref.g.halfV)), mul(cd, u11(rng) * 0.1f));
            if (hk == 4u) P = add(cc, mul(cd, 0.01f));   // the card's centre (a coplanar neighbour's tie)
            const float p[3] = { P.x, P.y, P.z };
            float n[3];
            const float nk = u01(rng);
            if (nk < 0.6f) {
                n[0] = ref.g.d[0]; n[1] = ref.g.d[1]; n[2] = ref.g.d[2];   // the card's own axis
            } else if (nk < 0.85f) {
                float r[3];
                randomUnit(r);
                n[0] = ref.g.d[0] + 0.4f * r[0]; n[1] = ref.g.d[1] + 0.4f * r[1]; n[2] = ref.g.d[2] + 0.4f * r[2];
                const float l = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
                n[0] /= l; n[1] /= l; n[2] /= l;
            } else {
                randomUnit(n);
            }
            for (size_t k = 0; k < cards.size(); ++k) pass[k] = u01(rng) < 0.85f;
            const int want = fullScan(cards, firstCard, p, n, pass);
            const int got = gridPick(cards, firstCard, recs, grids, p, n, pass, counts);
            ++hits;
            if (far && want >= 0) ++counts.far;
            // THE BOUND: each card inside, its u (v) against its grid's f less its column (row)
            for (const Card &c : cards) {
                if (!inside(c, p)) continue;
                const unsigned *rec = &recs[size_t(c.grid) * 4u * kCardGridEntries];
                const float ru[4] = { bitsF(rec[0]), bitsF(rec[1]), bitsF(rec[2]), bitsF(rec[3]) };
                const float rv[4] = { bitsF(rec[4]), bitsF(rec[5]), bitsF(rec[6]), bitsF(rec[7]) };
                const double du = double(dot3(c.rowU, p) + c.rowU[3]) - (double(dot3(ru, p) + ru[3]) - c.cellU);
                const double dv = double(dot3(c.rowV, p) + c.rowV[3]) - (double(dot3(rv, p) + rv[3]) - c.cellV);
                if ((rec[11] & 0xFFu) > 1u) maxDev = std::max(maxDev, std::fabs(du));
                if ((rec[11] >> 8u) > 1u) maxDev = std::max(maxDev, std::fabs(dv));
            }
            if (got != want) {
                if (fails < 8)
                    std::printf("FAIL: instance %u (%zu cards, %u grids%s) hit %u p (%.9g, %.9g, %.9g) n (%.9g, %.9g, "
                                "%.9g): the grid pick %d, the full scan %d\n",
                                inst, cards.size(), grids, far ? ", far" : "", h, p[0], p[1], p[2], n[0], n[1], n[2], got,
                                want);
                ++fails;
            }
        }
    }
    std::printf("%lld hits over %u instances: %lld differ; %.2f candidates a hit; the bound: %.3g cell (under 1/128 "
                "wanted)\ncontrols: %lld neighbour answers, %lld ties to the lower index, %lld hole candidates, %lld "
                "grids the span rejected, %lld answers at the far instances\n",
                hits, kInstances, fails, double(counts.candidates) / double(std::max(1LL, hits)), maxDev,
                counts.neighbour, counts.ties, counts.holes, counts.spanRejected, counts.far);
    if (!(maxDev < 1.0 / 128.0)) {
        std::printf("FAIL: the bound read %.3g cell\n", maxDev);
        ++fails;
    }
    if (counts.neighbour <= 0 || counts.ties <= 0 || counts.holes <= 0 || counts.spanRejected <= 0 || counts.far <= 0) {
        std::printf("FAIL: a control read zero\n");
        ++fails;
    }
    std::printf("gi.card_face_index: %s\n", fails ? "FAIL" : "PASS");
    return fails ? 1 : 0;
}
