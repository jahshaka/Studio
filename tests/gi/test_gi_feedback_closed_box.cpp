// gi.feedback_closed_box.<part> and gi.feedback_facing_pair (BISTRO-REST-1, the owner's order 2026-11-02: "create a real
// test and test it with that first") - PHOTON'S FEEDBACK AGAINST CLOSED FORMS: THE FIXED POINT IS THE PHYSICS, A CHANGE
// NEVER RISES, AND A REST IS A REST. The voxel store read directly (Scene::giVoxelLight: the half store), at the RAY TIER
// (the voxel sides gathered by TLAS rays through the one hit read, jah_rq_hit.glsl), Epic. One part a row (the argument,
// <scene>[.<step>]: one step a process, the fixture's 10 s budget).
//
// THE BOX (parts box, scroll, lamp, room): a SEALED 8 x 4 x 8 m room (0.3 m slabs, every seam overlapped - gi.bounce_series'
// room) whose inner walls EMIT a uniform radiance E = 0.1 and reflect with albedo rho = 0.9 at roughness 1 (a dielectric,
// F0 0.04), no sky. Its lobe-true fixed point is GATHER-TRUTH-1's reference, box_feedback.ref (tests/gi/reference/: the
// transport solved on the exact lobe, Form B's coupled diffuse and the GGX specular, per cell of the store's grid; within
// -0.055 .. +0.011 % of the Lambertian E / (1 - a'), whose limit gi.reference_lambert_limit holds). a' the material's
// WHOLE lobe integral, Form B's rho ( 1 - Es-bar ) + Es-bar (irisgl/lab/ggx_albedo.h's CoupledLobe): 0.90190 - the operator's
// spectral radius (a sealed room of one a': L* is its eigenvector).
// THE PAIR (parts pair.*, gi.feedback_facing_pair.*): TWO CONCENTRIC SPHERES - the inner (radius 1 m, its faces outward)
// emitting E1 = 0.1 with albedo 0.9 (a1 = 0.90190), the outer (radius 3 m, its faces inward) not emitting, albedo 0.98
// (a2 = 0.98038), nothing else; its lobe-true fixed point pair_feedback.ref (each sphere's M, uniform by the symmetry).
// The pair's two-surface Jacobi matrix [[0, a1], [a2 F21, a2 (1 - F21)]] (F21 = (r1 / r2)^2) has eigenvalues
// (a2 (1 - F21) +- sqrt( (a2 (1 - F21))^2 + 4 a1 a2 F21 )) / 2 = +0.973, -0.101: the operator's spectral radius 0.973, and
// a sign-flipping mode (-s) - the two-surface exchange the iteration must not orbit in.
// THE STEPPED PARTS' OUTER ALBEDO IS 0.7 (pair.up, pair.down: a2 = 0.70570; the eigenvalues +0.725, -0.098 - the facing
// pair and its exchange kept), BY THEIR FRAMES (the lead's rulings 2026-11-29, launches 3 and 4): the frames to a rest go
// as 1 / (1 - rho). THE UP PART at a2 0.98038: 1,150 frames in 14.98 s (its record at b4-train 349b7d165), its two
// convergences (from zero, to 2E) ~547 + 524 = 1,071 frames of them (the down part's, the same two); at rho 0.725
// ~1,071 x 0.0275 / 0.275 ~ 107 frames, the row ~107 + 79 ~ 186 frames ~ 6.6 s; MEASURED 252 frames in 3.84 s (rests
// 79 / 95 / 2; spikes/m2/pair-up-arms/). THE DOWN PART: MEASURED at
// a2 0.98038 (rho 0.9725): its three convergences 547 + 524 + 674 = 1,745 frames, the row 1,861 frames in 22.45 s, and
// a 2E-start variant 1,341 frames in 17.51 s - so a frame ~9.5 ms and the boot ~4.8 s (spikes/m2/pair-down-arms/). At
// rho 0.725 the convergences take 1,745 x 0.0275 / 0.275 ~ 175 frames, the row ~175 + 160 (the (iii) windows, the last
// rest, the run(2)s) ~ 335 frames ~ 8.0 s: inside the engine class's 10 s with a fifth to spare (rho 0.814 at albedo 0.8
// predicts 8.8 s; 0.9's 0.902, 11.0 s). Its bars follow from the same formulae at the scene's largest lobe a', now the
// inner's a1 (THE BAND below: the write hold 5.10 steps, B = 7.08 q), the up part's too. The fixed part keeps 0.98
// (pair.fixed's reference is at it).
// THE OPEN PLANE (part open, (iv) alone): the box's emitting floor slab under a ONE-SIDED open quad whose back it sees -
// the control of GATHER-TRUTH-1 stage 1's mark (a half hidden only where its start lies inside closed geometry).
// THE PARTS: box.fixed / pair.fixed ((i) alone), pair.small ((i) alone on the OUTER of a 0.1 m inner at E1 10, its own
// pair_small_feedback.ref: the gather's small bright emitter, GATHER-TRUTH-1 stage 4; its outer's albedo 0.9, the
// inner's: the operator's radius 0.902, so (i)'s truncation needs N 67 door passes, not the 0.98 outer's 348), open ((iv) alone), box.up / box.down (the emission stepped up; the down row steps it up to
// its rest and back), pair.up / pair.down (the same, the spheres), scroll (gi.scroll_slab
// G's ingredients: a two-cascade 64-cell chain at High - 5 m / 20 m - the roof open to a sun of 5 and a sky of 0.05, an
// emissive panel in the slab a pinned cascade-0 scroll brings in), lamp.up / lamp.down (an interior lamp 8 -> 12 and,
// from its rest at 12, back to 8; the field on, a
// 1-m window in the +z wall to a sky of 0.5, the picture 64 x 64 - a guard: photon-7 bursts three times, this lane's tip
// none) and room (the lamp's up step with the cards on and the picture at gi.hold_after_stop's 960 x 540 - (f)'s ingredient:
// the gather's probe grid at the picture's real size; `geom` as a third argument puts it in photon-room's shell).
// THE LAWS, on the surface voxels (the box's: a cell inside a face, a metre from its edges, its room-facing half covered;
// the spheres': a cell within a cell of the sphere, its half facing along the radius covered; L = that half's light over
// its coverage):
//   (i)  THE FIXED POINT IS THE OPERATOR's (box.fixed, pair.fixed - GATHER-TRUTH-1 stage 0, its rulings 2 and 4: judged
//        AT THE OPERATOR, at the first rest): the measuring door gi.bounceJacobi on cascade 0, the write hold lifted inside
//        it (LightVctBounceInject_piece_cs.any: the door's passes iterate the operator itself), restarted from the direct
//        term E, for N TRACED passes (the cascade's own pass count: a waited frame is no pass since NO-RAY-CUT-1 stage 3's
//        carry), then every surface voxel against the lobe-true reference T (its .ref cell) within
//            bar = the reference's bound + 0.01 T + 0.5 / (1 - rho) store steps at T
//        - THE TRUNCATION: from E the N-pass iterate is the series' partial sum, its tail at most rho^N L (rho the
//        operator's spectral radius: the box's a' 0.902, the pair's 0.973), so N = ceil( ln 1e-3 / ln rho ) holds it
//        under a tenth of a code (67 at the box, 252 at the pair); THE CODE, 0.01 T: what the gather's own estimator
//        may read off the operator - the law's bar since BISTRO-REST-1; THE ORBIT FLOOR: round-to-nearest cannot bring a
//        contraction rho closer to its fixed point than 0.5 / (1 - rho) store steps (the inject's THE ROUNDING ORBIT),
//        the derived fp16 floor of ruling 3 (5.1 steps at the box, 18.5 at the pair). Never re-barred: a red is the
//        model's amount, read and handed to its stage.
//   (ii') MONOTONE TO THE NEW FIXED POINT (box, pair, lamp; up and down), per voxel: after a step UP of the sources the old
//        fixed point is a SUB-solution, x_old = A x_old + b_old <= A x_old + b_new, and for a positive A every update in
//        ANY order - Jacobi, Gauss-Seidel, the feedback's asynchronous slices - keeps x non-decreasing and <= x* (by
//        induction): no voxel moves down and none passes its new fixed point (the value it rests at). A step DOWN mirrors
//        it (the old fixed point a SUPER-solution). The one allowance is THE WRITE HOLD: a half's write is skipped within
//        max( 1, 0.5 / (1 - r) ) store steps of what it stores (capped at 0.8 of a code), r <= the scene's largest lobe
//        a', so the store follows its iterate only to within hold = max( 1, 0.5 / (1 - a') ) steps - 5.097 at the box's
//        a' 0.902 (derived at monotoneLaw). A scheduler's pause cannot break it; an orbit, an overshoot or a read of a
//        stale or mixed state can. The box's and the pair's steps are MATERIAL SWAPS (setNodeMaterial: the emission doubled, then halved
//        back); each frame of a step prints its against / past counts beside what ran (a STEP line).
//   (e) TWO HISTORIES AT EQUAL INPUTS (the down parts and box.same; the store's rest law (A), FeedbackRestLaw.h): the last
//        rest ends at the first rest's inputs by another history, so every half-store word holds within 2B codes of the
//        first rest's, B = 2 q + h / (1 - a') (7.08 q at the box's a' 0.902). box.same swaps the emitters to NEW materials
//        EQUAL to the old at the first rest: any move is the swap's path's own, its box listed as a Material region
//        (MATERIAL-SWAP-1 stage 4: its own bricks wake, no occlusion reach; the words they moved printed); its controls, the
//        swap's changed region listed or rebuilt above zero (the swap reached the store) and a swap to a different material
//        moving words. Every swap composes no slot row-less to its rest, and its Material region takes no in-frame region
//        passes to its rest (MATERIAL-SWAP-1 stage 5).
//   (w)  A SWAP FROM A MATERIAL THAT RE-EMITS NOTHING WAKES ITS BRICKS (box.wake; the B6 train's final read): a 1 m cube in
//        the box, BLACK and non-specular from the build (albedo 0, kS 0: no voxel of its bricks re-emits, so their
//        sensitivity - the feedback state's word 5 - measured 0) and lit by nothing but the walls' bounce, swapped at the
//        first rest to the walls' white material of the same coverage (a Material region: no in-frame passes). Word 5
//        measured the OLD material: a brick refused on it never passes, and the cube stays dark until a whole build. The
//        law is (e)'s: the swap's rest against a WHOLE BUILD of the same scene (GI off and on at the same placement: every
//        brick fresh) - two histories at equal inputs within 2B. Its top face lies ON a brick boundary of cascade 0
//        (y 2.5: the voxeliser's conservative test writes the cell past it, a brick the cube's box alone does not meet).
//        Its controls: the swap listed Material in its first 3 closes with no in-frame passes (swapLaws), and the whole
//        build's cube re-emits (its mean half light above the black rest's).
//   (w') ...AND SO WHEN THE ENVIRONMENT CHANGES ON THE FRAMES ITS REGION IS SERVICED (box.wake_ambient; the B6 train's
//        second final read): (w) with a NEW AMBIENT SH before each of kWakeAmbientFrames frames from the swap (0.01 and 0
//        in turn, ending at 0 - the first rest's ambient, so the whole build's inputs are (w)'s): an environment change
//        activates every brick (a whole activation: runFeedback(true)) on the frame the swap's region is serviced, and
//        the swap's bricks are fresh on that path too - fresh is the brick's own state, whatever activation meets it.
//        Its law is (w)'s; its controls (w)'s and the swap's every region rebuild inside the window (the rebuilds counted
//        at its end equal those at the rest, above zero), every frame of it closing with the sky overflow.
//   (iii) A REST IS A REST (every part): from the first frame the chain and the feedback owe nothing (GiStatus::chainOwed /
//        feedbackOwed false), for 2 x lightWorkFrames + 2 frames nothing is owed, the half store does not change by a
//        bit (Scene::giHalfStoreWords: its words as stored, compared word for word) and no brick resumes or passes - the window is the floor share's bound on how late an owed brick is
//        passed (GiQualityFacts::lightWorkFrames: a cascade's floor alone pays its volume in 2 x lightWorkFrames frames;
//        a slab's rounding and the round's own frame the +2), so a write still owed when the rest was read lands in it.
//   THE PICTURE (lamp.up, room): its per-frame mean change after the lamp's step up goes to <work>/lamp_picture.txt for the
//        row's wrapper to judge by tests/support/rise_law.py (gi.hold_after_stop (f)'s law), with a PIC line a frame (the
//        store's own sum of |delta| over the strip's voxels, the field's restarts that frame, its dispatch and owed
//        restarts, the store's active bricks: what wrote that frame).
// A fixture: one offscreen view - StillPicture in the picture parts (the editor's own picture), Live in the store parts
// (store laws only, the view exists to tick the frame), the screen-probe gather in both (ROUTE-ROWS-1) - each part's
// route declared and asserted on its first frame (enginetest::declareRoutes, URGENT #146) -
// GI live at the shipped default updateBudget 1 (the GI state), the rays on; the cards off but in the room part, the
// field off but in the lamp and room parts.
#include "jahshaka/engine/Engine.h"
#include "jahshaka/engine/GiParams.h"
#include "jahshaka/engine/GiStatus.h"
#include "jahshaka/engine/GiVoxels.h"
#include "jahshaka/engine/Materials.h"
#include "jahshaka/engine/Mesh.h"
#include "jahshaka/engine/Pictures.h"
#include "jahshaka/engine/Published.h"
#include "../../irisgl/tests/support/enginetesthelpers.h"
#include "../../irisgl/tests/support/session.h"
#include "../../irisgl/lab/ggx_albedo.h"
#include "../../irisgl/engine/src/FeedbackRestLaw.h"
#include "../../irisgl/referee/lawline.h"
#include "reference/ref_cells.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

using namespace jahshaka::engine;

static int failures = 0;
#define CHECK(cond, msg)                                                                                              \
    do {                                                                                                              \
        if (cond) std::printf("  ok   %s\n", msg);                                                                    \
        else { std::printf("  FAIL %s\n", msg); ++failures; }                                                         \
    } while (0)

namespace {
const float kE = 0.1f;
const float kRho = 0.9f, kRhoOuter = 0.98f, kRhoOuterStepped = 0.7f;
const float kHalfX = 4.0f;
const float kHalfZ = 4.0f, kHeight = 4.0f, kThick = 0.3f;
const float kR1 = 1.0f, kR2 = 3.0f;
const Vec3 kSphereCentre(0.0f, 4.0f, 0.0f);
const float kOpenHeight = 0.5f, kOpenSide = 6.0f;
// (box.wake's cube: a brick and more from every wall; its top at y 2.5, a brick boundary of cascade 0 - (w) above)
const Vec3 kCubeCentre(1.0f, 2.0f, -1.5f);
const float kCubeSide = 1.0f;
// (box.wake_ambient's window - (w'): the frames from the swap with a new ambient each; even, so it ends at the first rest's 0)
const int kWakeAmbientFrames = 8;

double storeStep(double L)
{
    const double a = std::fabs(L);
    return a < 6.1035156e-5 ? 5.9604645e-8 : std::ldexp(1.0, int(std::floor(std::log2(a))) - 10);
}
double lobe(double rho)
{
    static const ggxalbedo::CoupledLobe l = ggxalbedo::coupledLobe(1.0);
    return l.whole(rho);
}
MaterialId material(Scene *s, float rho, float emission)
{
    PbrParams p;
    p.albedo = Colour(rho, rho, rho);
    p.roughness = 1.0f;
    p.emissive = Colour(emission, emission, emission);
    return s->createPbrMaterial(p);
}
NodeId slab(Scene *s, const Vec3 &centre, const Vec3 &size, float emission)
{
    const NodeId n = s->createNode();
    s->attachMesh(n, s->createMesh(enginetest::unitCubeMesh()), material(s, kRho, emission));
    enginetest::setNodePosition(s, n, centre);
    enginetest::setNodeScale(s, n, size);
    return n;
}
/// a UV sphere of radius r, its faces outward (or inward: the winding and the normals flipped)
MeshData sphereMesh(float r, bool inward, int seg = 96, int rings = 48)
{
    MeshData d;
    for (int j = 0; j <= rings; ++j) {
        const float th = float(M_PI) * float(j) / float(rings);
        for (int i = 0; i <= seg; ++i) {
            const float ph = 2.0f * float(M_PI) * float(i) / float(seg);
            const float n[3] = { std::sin(th) * std::cos(ph), std::cos(th), std::sin(th) * std::sin(ph) };
            d.positions.insert(d.positions.end(), { r * n[0], r * n[1], r * n[2] });
            const float sg = inward ? -1.0f : 1.0f;
            d.normals.insert(d.normals.end(), { sg * n[0], sg * n[1], sg * n[2] });
        }
    }
    for (int j = 0; j < rings; ++j)
        for (int i = 0; i < seg; ++i) {
            const unsigned a = unsigned(j * (seg + 1) + i), b = a + unsigned(seg + 1);
            // (counter-clockwise seen from the side the faces look to: the engine's front, unitCubeMesh's winding)
            if (inward) d.indices.insert(d.indices.end(), { a, b, a + 1, a + 1, b, b + 1 });
            else d.indices.insert(d.indices.end(), { a, a + 1, b, a + 1, b + 1, b });
        }
    return d;
}
/// a ONE-SIDED unit quad in the y = 0 plane (x, z in [-0.5, 0.5]), its one face looking +y (unitCubeMesh's +y face's
/// winding): an open surface, no solid behind it
MeshData quadMesh()
{
    MeshData d;
    d.positions = { -0.5f, 0.0f, 0.5f, 0.5f, 0.0f, 0.5f, 0.5f, 0.0f, -0.5f, -0.5f, 0.0f, -0.5f };
    d.normals = { 0.0f, 1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 1.0f, 0.0f };
    d.indices = { 0u, 1u, 2u, 0u, 2u, 3u };
    return d;
}

/// a half-float word's value (IEEE binary16)
double halfValue(std::uint16_t h)
{
    const int e = (h >> 10) & 0x1f, m = h & 0x3ff;
    const double v = e == 0 ? std::ldexp(double(m), -24) : e == 31 ? (m ? NAN : INFINITY) : std::ldexp(double(m | 0x400), e - 25);
    return (h & 0x8000) ? -v : v;
}
/// the surface voxels of cascade 0: per voxel the covered half that faces into the free space, its light over its
/// coverage, and which surface (0 the box / the inner sphere, 1 the outer sphere)
struct Reading {
    bool ok = false;
    std::vector<float> L;
    std::vector<int> surface;
    std::vector<float> pos, in;   // (each voxel's centre and its face's inward normal: its reference cell's key)
    double mean[2] = { 0.0, 0.0 };
    size_t count[2] = { 0, 0 };
};
/// `strip`: the per-frame read (ii') takes - only one strip's cells downloaded and decoded (Scene::giVoxelLight's world
/// box: the box's floor, the spheres' equator), so a frame's read stays in the row's budget; else the whole cascade
Reading read(Scene *s, bool spheres, bool strip = false, float r1 = kR1)
{
    Reading r;
    GiVoxelVolume v;
    if (strip) {
        const float lo[3] = { spheres ? kSphereCentre.x - kR2 - 0.5f : -kHalfX, spheres ? kSphereCentre.y - 0.1f : -0.3f,
                              spheres ? kSphereCentre.z - kR2 - 0.5f : -kHalfZ };
        const float hi[3] = { spheres ? kSphereCentre.x + kR2 + 0.5f : kHalfX, spheres ? kSphereCentre.y + 0.1f : 0.3f,
                              spheres ? kSphereCentre.z + kR2 + 0.5f : kHalfZ };
        if (!s->giVoxelLight(0, v, lo, hi) || !v.available || v.halfLight.empty()) return r;
    } else if (!s->giVoxelLight(0, v) || !v.available || v.halfLight.empty()) {
        return r;
    }
    const float cell = v.cell[0];
    for (int z = 0; z < v.depth; ++z)
        for (int y = 0; y < v.height; ++y)
            for (int x = 0; x < v.width; ++x) {
                const float p[3] = { v.origin[0] + cell * (x + 0.5f), v.origin[1] + cell * (y + 0.5f),
                                     v.origin[2] + cell * (z + 0.5f) };
                float in[3] = { 0.0f, 0.0f, 0.0f };   // the direction into the free space
                int surf = 0;
                if (spheres) {
                    const float q[3] = { p[0] - kSphereCentre.x, p[1] - kSphereCentre.y, p[2] - kSphereCentre.z };
                    const float rad = std::sqrt(q[0] * q[0] + q[1] * q[1] + q[2] * q[2]);
                    if (std::fabs(rad - r1) < cell) surf = 0;
                    else if (std::fabs(rad - kR2) < cell) surf = 1;
                    else continue;
                    const float sg = surf == 0 ? 1.0f : -1.0f;
                    for (int k = 0; k < 3; ++k) in[k] = sg * q[k] / std::max(rad, 1e-6f);
                } else if (!refcells::innerSkin(p, cell, in)) {   // (the box's inner skin: the reference's own predicate)
                    continue;
                }
                // the dominant axis of the free-space direction, its half (axis a's -a half at block 2a, +a at 2a + 1)
                const int a = std::fabs(in[0]) >= std::fabs(in[1]) && std::fabs(in[0]) >= std::fabs(in[2]) ? 0
                              : std::fabs(in[1]) >= std::fabs(in[2])                                       ? 1 : 2;
                const size_t b = size_t(2 * a + (in[a] > 0.0f ? 1 : 0));
                const float *side = &v.halfLight[(((size_t(z) * v.height + y) * 6u + b) * v.width + x) * 4u];
                // (an uncovered half keeps its slot, NaN: the strip's voxel set is the geometry's alone, so a law over
                // the frames counts every voxel whole - a coverage change never restarts a history)
                const float L = side[3] > 0.5f ? std::max(std::max(side[0], side[1]), side[2]) / side[3] : NAN;
                r.L.push_back(L);
                r.surface.push_back(surf);
                r.pos.insert(r.pos.end(), { p[0], p[1], p[2] });
                r.in.insert(r.in.end(), { in[0], in[1], in[2] });
                if (!(side[3] > 0.5f)) continue;
                r.mean[surf] += L;
                ++r.count[surf];
            }
    for (int k = 0; k < 2; ++k) if (r.count[k]) r.mean[k] /= double(r.count[k]);
    r.ok = !r.L.empty();
    return r;
}
/// THE HIDDEN HALVES as the two stores hold them (GATHER-TRUTH-1 stage 1): cascade 0's covered halves (coverage > 0)
/// whose LIGHT is (0, 0, 0, 0) - the mark's form - each by its half-texel index; `directKept` those of them whose DIRECT
/// term is not all zero (the mark's law: none); `covered` every covered half; `onSkin` those of them that are the box's
/// INNER-SKIN halves (read()'s: the half facing into the room of a cell the reference keys - a surface the room sees)
struct Hidden {
    bool ok = false;
    std::vector<size_t> halves;
    size_t covered = 0, directKept = 0, onSkin = 0;
    double directSum = 0.0;   // (every half's direct term, its third channel summed: a relight's sign)
};
Hidden hiddenHalves(Scene *s)
{
    Hidden h;
    GiVoxelVolume v;
    if (!s->giVoxelVolume(0, v) || !v.available || v.halfLight.empty() || v.halfDirect.size() != v.halfLight.size() ||
        v.coverageP.empty() || v.coverageN.empty())
        return h;
    for (size_t i = 2; i < v.halfDirect.size(); i += 4) h.directSum += v.halfDirect[i];
    for (int z = 0; z < v.depth; ++z)
        for (int y = 0; y < v.height; ++y)
            for (int x = 0; x < v.width; ++x) {
                const size_t c = (size_t(z) * v.height + y) * v.width + x;
                for (int b = 0; b < 6; ++b) {   // (block 2a the -a half, 2a + 1 the +a half)
                    const int a = b / 2;
                    const float k = (b & 1) ? v.coverageP[4 * c + a] : v.coverageN[4 * c + a];
                    if (!(k > 0.0f)) continue;
                    ++h.covered;
                    const size_t t = (((size_t(z) * v.height + y) * 6u + size_t(b)) * v.width + x) * 4u;
                    const float *L = &v.halfLight[t], *D = &v.halfDirect[t];
                    if (L[0] != 0.0f || L[1] != 0.0f || L[2] != 0.0f || L[3] != 0.0f) continue;
                    h.halves.push_back(t);
                    if (D[0] != 0.0f || D[1] != 0.0f || D[2] != 0.0f || D[3] != 0.0f) ++h.directKept;
                    const float p[3] = { v.origin[0] + v.cell[0] * (x + 0.5f), v.origin[1] + v.cell[1] * (y + 0.5f),
                                         v.origin[2] + v.cell[2] * (z + 0.5f) };
                    float in[3] = { 0.0f, 0.0f, 0.0f };
                    if (refcells::innerSkin(p, v.cell[0], in)) {
                        const int ia = std::fabs(in[0]) >= std::fabs(in[1]) && std::fabs(in[0]) >= std::fabs(in[2]) ? 0
                                       : std::fabs(in[1]) >= std::fabs(in[2])                                       ? 1 : 2;
                        if (b == 2 * ia + (in[ia] > 0.0f ? 1 : 0)) ++h.onSkin;
                    }
                }
            }
    h.ok = true;
    return h;
}
/// THE CUBE's LIGHT (box.wake): over cascade 0's covered halves in the cube's box and 0.2 m around it, the mean of a half's
/// light over its coverage (its brightest channel) - the cube's own re-emission, its surroundings' air uncovered; `dark`
/// the halves holding no light, the lowest and highest cell centre y among them (printed: where a brick stayed asleep)
struct CubeLight {
    bool ok = false;
    double mean = 0.0;
    size_t count = 0, dark = 0;
    float darkLoY = 1e9f, darkHiY = -1e9f;
};
CubeLight cubeLight(Scene *s)
{
    CubeLight c;
    GiVoxelVolume v;
    const float r = 0.5f * kCubeSide + 0.2f;
    const float lo[3] = { kCubeCentre.x - r, kCubeCentre.y - r, kCubeCentre.z - r };
    const float hi[3] = { kCubeCentre.x + r, kCubeCentre.y + r, kCubeCentre.z + r };
    if (!s->giVoxelLight(0, v, lo, hi) || !v.available || v.halfLight.empty()) return c;
    for (int z = 0; z < v.depth; ++z)
        for (int y = 0; y < v.height; ++y)
            for (int b = 0; b < 6; ++b)
                for (int x = 0; x < v.width; ++x) {
                    const float *h = &v.halfLight[(((size_t(z) * v.height + y) * 6u + size_t(b)) * v.width + x) * 4u];
                    if (!(h[3] > 0.5f)) continue;
                    const float L = std::max(std::max(h[0], h[1]), h[2]) / h[3];
                    c.mean += double(L);
                    ++c.count;
                    if (L > 0.0f) continue;
                    ++c.dark;
                    const float py = v.origin[1] + v.cell[0] * (float(y) + 0.5f);
                    c.darkLoY = std::min(c.darkLoY, py);
                    c.darkHiY = std::max(c.darkHiY, py);
                }
    if (c.count) c.mean /= double(c.count);
    c.ok = c.count > 0u;
    return c;
}
}   // namespace

int main(int argc, char **argv)
{
    // the part: <scene>[.<step>] - the scene box, pair, scroll, lamp or room; the step up or down (each its own row, the
    // fixture's 10 s budget: one step a process). A SESSION (TEST-COST-1 B2, the lead's ruling 2026-12-08), run through
    // irisgl/tests/support/session_run.py: `--session <row> <scene> <step>...` - each step a verdict `<row>.<step>` on this ONE boot
    // (its own view and scene, destroyed after it; irisgl/tests/support/session.h prints its ARM lines)
    const bool sessionMode = argc > 1 && std::string(argv[1]) == "--session";
    if (sessionMode && argc < 5) { std::printf("FAIL: usage: --session <row> <scene> <step>...\n"); return 1; }
    const std::string work = !sessionMode && argc > 2 ? argv[2] : ".";
    std::string err;
    const auto cfg = enginetest::testEngineConfig(std::string("test-gi-feedback-") +
                                                  (sessionMode ? argv[2] : argc > 1 ? argv[1] : "box.up") + "-ogre.log");
    auto engine = Engine::create(cfg, err);
    if (!engine) { std::printf("FAIL: engine create: %s\n", err.c_str()); return 1; }
    Engine *e = engine.get();
    // ONE PART on this boot: its view and scene, its laws, both destroyed after it
    const auto runPart = [&](const std::string &part) {
    const std::string scene = part.substr(0, part.find('.'));
    const std::string step = part.find('.') == std::string::npos ? std::string() : part.substr(part.find('.') + 1);
    const bool spheres = scene == "pair";
    // THE SMALL PAIR (pair.small, GATHER-TRUTH-1 stage 4): the inner a SMALL BRIGHT emitter, r1 0.1 m at E1 10 (the
    // base inner's power r1^2 E1 = 0.1, in a hundredth of its area), the outer the base's radius at albedo 0.9; its cone from the outer a
    // share (r1 / r2)^2 = 1/900, which the 16 cosine rays never meet (the innermost holds u 1/32)
    const bool small = spheres && step == "small";
    const float r1 = small ? 0.1f : kR1, e1 = small ? 10.0f : kE;
    int rendered = 0;   // (the row's FRAMES: every frame it renders, counted)
    const auto run = [&](int n) { enginetest::frames(e, n); rendered += n; };
    // (the room part: hold_after_stop's 960 x 540 picture - the gather's probes are the picture's, so its size is an
    // ingredient; the others a 64 x 64 view)
    const bool room = scene == "room";
    // THE ROOM's SHELL (the lead's ruling 2026-11-02: gi.hold_after_stop (f) reproduced in our own rows, its ingredients
    // added one at a time - photon-room's shell red alone, its ceiling at 7 m inside cascade 0 green; its camera and the
    // lab's sun and sky no further cause): the third argument `geom` - an 8 m cube room, 0.3 m walls, the 1 x 1 m opening
    // at 3.5-4.5 m, every surface matte rho 0.5, no emission; the lamp 6 m up, range 20 (irisgl/lab/envs/photon_room.cpp)
    const std::string ingredients = room && argc > 3 ? "," + std::string(argv[3]) + "," : std::string();
    const auto has = [&](const char *k) { return ingredients.find("," + std::string(k) + ",") != std::string::npos; };
    // THE ROUTE: every part's view runs the screen-probe GATHER at this ray chain (ROUTE-ROWS-1: every view of a ray
    // scene gathers; the contract is no input of the route). The picture parts (lamp, room) declare StillPicture - the
    // editor's own picture, no meter history. The store parts (box, pair, scroll): their laws read the store alone; the
    // view exists to tick the frame (Live).
    const bool picturePart = scene == "lamp" || room;
    View *view = e->createOffscreenView("feedback", room ? 960 : 64, room ? 540 : 64, Colour(0, 0, 0),
                                        picturePart ? OffscreenContract::StillPicture : OffscreenContract::Live);
    Scene *s = e->createScene("feedback");
    if (!view || !s) { std::printf("FAIL: the view and the scene\n"); ++failures; return; }
    view->setScene(s);
    // THE DECLARED ROUTE (URGENT #146; enginetest::declareRoutes): the view's chain and the GI state, asserted on the
    // first frame - the gather in every part; no ray reflection (an offscreen view
    // has no post chain, so no SSR row); GI live (updateBudget 1, the shipped default); the voxel store (GiMode::Vct)
    // live within kRouteProductFrames. The field (the lamp and room parts) and the cards (the room part) are declared
    // at the first rest (requireRoutes below), where they are built whatever their start-up takes.
    enginetest::Routes route = enginetest::Routes().gather().store();
    enginetest::declareRoutes(view, s, route, ("gi.feedback " + part + "'s view").c_str());
    float sh[27] = {};
    s->setAmbientSh(sh);   // no sky
    std::vector<NodeId> emitters;
    NodeId cube = 0;   // (box.wake's: (w))
    double radius = 0.0;   // (the operator's spectral radius: (i)'s truncation and its orbit floor)
    // (the pair's outer albedo: the stepped parts' by their frames, THE STEPPED PARTS' OUTER ALBEDO above; the small
    // pair's outer at the inner's albedo: its law is the small cone's light on the outer, and the fewest door passes that
    // law needs are the operator's radius's - ln 1e-3 / ln 0.902, 67, against 348 at the 0.98 outer)
    const float rhoOuter = (step == "up" || step == "down") ? kRhoOuterStepped : small ? kRho : kRhoOuter;
    const double a1 = lobe(kRho), a2 = lobe(rhoOuter);
    if (spheres) {
        const NodeId in = s->createNode();
        s->attachMesh(in, s->createMesh(sphereMesh(r1, false)), material(s, kRho, e1));
        enginetest::setNodePosition(s, in, kSphereCentre);
        emitters.push_back(in);
        const NodeId out = s->createNode();
        s->attachMesh(out, s->createMesh(sphereMesh(kR2, true)), material(s, rhoOuter, 0.0f));
        enginetest::setNodePosition(s, out, kSphereCentre);
        const double F21 = (r1 / kR2) * (r1 / kR2);
        const double tr = a2 * (1.0 - F21), disc = std::sqrt(tr * tr + 4.0 * a1 * a2 * F21);
        radius = 0.5 * (tr + disc);
        std::printf("   the pair: a1 %.5f, a2 %.5f, F21 %.5f; the Jacobi's eigenvalues %+.4f, %+.4f\n",
                    a1, a2, F21, 0.5 * (tr + disc), 0.5 * (tr - disc));
        enginetest::testCameraLookAt(view, Vec3(kSphereCentre.x, kSphereCentre.y, kSphereCentre.z + 2.0f), kSphereCentre);
    } else if (has("geom")) {
        // photon-room's shell (irisgl/lab/envs/photon_room.cpp roomShell), matte rho 0.5 at roughness 1
        const MaterialId m = material(s, 0.5f, 0.0f);
        const auto box = [&](const Vec3 &lo, const Vec3 &hi) {
            const NodeId n = s->createNode();
            s->attachMesh(n, s->createMesh(enginetest::unitCubeMesh()), m);
            enginetest::setNodePosition(s, n, Vec3(0.5f * (lo.x + hi.x), 0.5f * (lo.y + hi.y), 0.5f * (lo.z + hi.z)));
            enginetest::setNodeScale(s, n, Vec3(hi.x - lo.x, hi.y - lo.y, hi.z - lo.z));
        };
        const float t = 0.3f, h = 4.0f, top = 8.0f;
        box(Vec3(-h - t, -t, -h - t), Vec3(h + t, 0, h + t));
        box(Vec3(-h - t, top, -h - t), Vec3(h + t, top + t, h + t));
        box(Vec3(-h - t, 0, -h - t), Vec3(-h, top, h + t));   // the x walls fill the corner columns, as roomShell's
        box(Vec3(h, 0, -h - t), Vec3(h + t, top, h + t));
        box(Vec3(-h, 0, -h - t), Vec3(h, top, -h));
        box(Vec3(-h, 0, h), Vec3(-0.5f, top, h + t));
        box(Vec3(0.5f, 0, h), Vec3(h, top, h + t));
        box(Vec3(-0.5f, 0, h), Vec3(0.5f, 3.5f, h + t));
        box(Vec3(-0.5f, 4.5f, h), Vec3(0.5f, top, h + t));
        float sky[27] = {};
        sky[0] = sky[1] = sky[2] = 0.5f;
        s->setAmbientSh(sky);
        enginetest::testCameraLookAt(view, Vec3(0.0f, 2.0f, 0.0f), Vec3(0.0f, 2.0f, -3.0f));
    } else if (scene == "open") {
        // THE OPEN PLANE (the control of GATHER-TRUTH-1 stage 1's mark): the box's emitting floor slab (a closed solid,
        // E, rho) under a ONE-SIDED OPEN quad kOpenSide wide at kOpenHeight, its one face looking UP - the floor's top
        // sees the quad's BACK; no sky, nothing else
        emitters.push_back(slab(s, Vec3(0.0f, -0.5f * kThick, 0.0f), Vec3(2.0f * kHalfX + 2.0f * kThick, kThick,
                                                                         2.0f * kHalfZ + 2.0f * kThick), kE));
        const NodeId q = s->createNode();
        s->attachMesh(q, s->createMesh(quadMesh()), material(s, kRho, 0.0f));
        enginetest::setNodePosition(s, q, Vec3(0.0f, kOpenHeight, 0.0f));
        enginetest::setNodeScale(s, q, Vec3(kOpenSide, 1.0f, kOpenSide));
        enginetest::testCameraLookAt(view, Vec3(0.0f, 2.0f, 0.0f), Vec3(0.0f, 0.0f, -3.0f));
    } else {
        const float w = 2.0f * kHalfX + 2.0f * kThick, d = 2.0f * kHalfZ + 2.0f * kThick;
        emitters.push_back(slab(s, Vec3(0.0f, -0.5f * kThick, 0.0f), Vec3(w, kThick, d), kE));
        if (scene != "scroll")   // (the scroll part: the roof OPEN to the sun and the sky - gi.scroll_slab's open scene)
            emitters.push_back(slab(s, Vec3(0.0f, kHeight + 0.5f * kThick, 0.0f), Vec3(w, kThick, d), kE));
        emitters.push_back(slab(s, Vec3(-kHalfX - 0.5f * kThick, 0.5f * kHeight, 0.0f), Vec3(kThick, kHeight + 2.0f * kThick, d), kE));
        emitters.push_back(slab(s, Vec3(kHalfX + 0.5f * kThick, 0.5f * kHeight, 0.0f), Vec3(kThick, kHeight + 2.0f * kThick, d), kE));
        emitters.push_back(slab(s, Vec3(0.0f, 0.5f * kHeight, -kHalfZ - 0.5f * kThick), Vec3(w, kHeight + 2.0f * kThick, kThick), kE));
        if (scene == "lamp" || room) {
            // THE LAMP PART's OPENING (photon-room's ingredient, gi.hold_after_stop (f)): a 1 x 1 m window in the +z wall,
            // its centre at 2 m, to a sky of radiance 0.5 (the four slabs around it)
            const float zc = kHalfZ + 0.5f * kThick, hw = 0.5f * w;
            emitters.push_back(slab(s, Vec3(-0.5f * (hw + 0.5f), 0.5f * kHeight, zc), Vec3(hw - 0.5f, kHeight + 2.0f * kThick, kThick), kE));
            emitters.push_back(slab(s, Vec3(0.5f * (hw + 0.5f), 0.5f * kHeight, zc), Vec3(hw - 0.5f, kHeight + 2.0f * kThick, kThick), kE));
            emitters.push_back(slab(s, Vec3(0.0f, 0.5f * (1.5f - kThick), zc), Vec3(1.0f, 1.5f + kThick, kThick), kE));
            emitters.push_back(slab(s, Vec3(0.0f, 0.5f * (2.5f + kHeight + kThick), zc), Vec3(1.0f, kHeight + kThick - 2.5f, kThick), kE));
            float sky[27] = {};
            sky[0] = sky[1] = sky[2] = 0.5f;
            s->setAmbientSh(sky);
        } else {
            emitters.push_back(slab(s, Vec3(0.0f, 0.5f * kHeight, kHalfZ + 0.5f * kThick), Vec3(w, kHeight + 2.0f * kThick, kThick), kE));
        }
        if (scene == "box" && (step == "wake" || step == "wake_ambient")) {
            // (w)'s CUBE, black and non-specular (albedo 0, kS 0, no emission): it re-emits nothing
            PbrParams black;
            black.albedo = Colour(0.0f, 0.0f, 0.0f);
            black.roughness = 1.0f;
            black.specularColour = Colour(0.0f, 0.0f, 0.0f);
            cube = s->createNode();
            s->attachMesh(cube, s->createMesh(enginetest::unitCubeMesh()), s->createPbrMaterial(black));
            enginetest::setNodePosition(s, cube, kCubeCentre);
            enginetest::setNodeScale(s, cube, Vec3(kCubeSide, kCubeSide, kCubeSide));
        }
        radius = a1;
        if (scene == "scroll") {
            // THE SCROLL'S PANEL (gi.scroll_slab G's): an emissive panel in the slab cascade 0's scroll brings in
            const NodeId glow = s->createNode();
            PbrParams gp;
            gp.albedo = Colour(0.8f, 0.8f, 0.8f);
            gp.roughness = 0.35f;
            gp.emissive = Colour(2.5f, 1.2f, 0.4f);
            s->attachMesh(glow, s->createMesh(enginetest::unitCubeMesh()), s->createPbrMaterial(gp));
            enginetest::setNodePosition(s, glow, Vec3(3.5f, 1.6f, -1.0f));
            enginetest::setNodeScale(s, glow, Vec3(0.1f, 1.2f, 1.6f));
            // ...THE SUN AND THE SKY through the open roof (gi.scroll_slab's: a sun of 5, an ambient of 0.05)
            enginetest::addDirectionalLight(s, Vec3(0.3f, -1.0f, -0.5f), 5.0f);
            s->setAmbient(Colour(0.05f, 0.05f, 0.05f), Colour(0.05f, 0.05f, 0.05f));
        }
        std::printf("   the box: a' %.5f (diffuse %.5f + specular %.5f, by integration): the operator's spectral radius\n", a1,
                    a1 - lobe(0.0), lobe(0.0));
        enginetest::testCameraLookAt(view, Vec3(0.0f, 2.0f, 0.0f), Vec3(0.0f, 2.0f, -3.0f));
    }
    GiParams gi;
    gi.mode = GiMode::Vct;
    gi.quality = GiQuality::Epic;
    if (scene == "scroll") {
        // THE SCROLL ACROSS A TWO-CASCADE SEAM (gi.scroll_slab G's chain): cascade 0 of 5 m and cascade 1 of 20 m, 64 cells
        // each, at High - the 8 m room is wider than cascade 0, so its emitting walls cross cascade 0's faces and a
        // scroll's slab lights them
        gi.quality = GiQuality::High;
        gi.cascadeCount = 2;
        gi.cascadeSet[0] = GiParams::GiCascadeDesc{ 5.0f, 64, 0.0f };
        gi.cascadeSet[1] = GiParams::GiCascadeDesc{ 20.0f, 64, 0.0f };
    }
    gi.ddgi = (scene == "lamp" || room) ? GiToggle::On : GiToggle::Off;
    // (the room part: the cards on - photon-room's pipeline; the gather is on at every ray chain)
    gi.cards = room;
    // (box.first: the bounce off - the chain's own owed light is then all its published rest can owe)
    gi.bounces = part != "box.first";
    // (THE GI STATE: live, the shipped default updateBudget 1 - a row measures what the user runs; no law here needs GI
    // paused. Paused, the field's owed restarts converge inline and its dispatch counter reads 0 whatever happened, so the
    // picture would be measured on a path no user runs. A material swap arms no Settle either way: setNodeMaterial's
    // invalidation is its path - OgreScene::setNodeMaterial -> PhotonComponent::invalidateGiCaches.)
    if (!s->setGlobalIllumination(gi)) { std::printf("FAIL: the GI\n"); ++failures; return; }
    e->waitForAsyncShaders();
    const unsigned lwf = giQualityFacts(gi.quality).lightWorkFrames;
    const int window = int(2u * lwf + 2u);
    const auto owes = [&]() { const GiStatus g = s->published().gi; return g.cascades.empty() || g.chainOwed || g.feedbackOwed; };
    // THE FIRST BUILD's REST, READ WITH NO GRACE (gi.feedback_closed_box.first; GATHER-TRUTH-1 stage 7, the B5 train's
    // chainOwed finding): a cascade's first injection cannot judge its halves (the side tracer needs the cascade built:
    // PhotonComponent::injectCascade's judge block), so its cells go in unjudged, OWED (VctCascade::markOwed), and their
    // light lands the next frame (relightAndFeedback's (2')). The law: from the build's first frame, the first frame the
    // published status says the chain owes nothing (GiStatus::chainOwed 0, the cascades published) IS a rest - every
    // cascade's half store word for word the same over the window after it. A landing after that frame moves the words
    // of the cascade it lands in. (No grace frame: before the build publishes its cascades the predicate owes by
    // `cascades.empty()`, so the read never meets the status a frame late.)
    if (part == "box.first") {
        int f = 0;
        for (; f < 300; ++f) {
            run(1);
            const GiStatus g = s->published().gi;
            if (!g.cascades.empty() && !g.chainOwed) break;
        }
        const size_t nc = s->published().gi.cascades.size();
        std::printf("   the first build: the chain published at rest on frame %d (%zu cascades)\n", f + 1, nc);
        CHECK(f < 300 && nc > 0u, "the first build: the chain says rest within 300 frames");
        std::vector<std::vector<std::uint16_t>> w0(nc), w1(nc);
        bool read = nc > 0u;
        for (size_t c = 0; c < nc; ++c) read = read && s->giHalfStoreWords(int(c), w0[c]) && !w0[c].empty();
        run(window);
        for (size_t c = 0; c < nc; ++c) read = read && s->giHalfStoreWords(int(c), w1[c]) && w1[c].size() == w0[c].size();
        CHECK(read, "the first build: every cascade's half store read word for word, both ends of the window");
        size_t moved = 0, total = 0;
        for (size_t c = 0; c < nc && read; ++c) {
            size_t m = 0;
            for (size_t i = 0; i < w0[c].size(); ++i) m += w0[c][i] != w1[c][i] ? 1u : 0u;
            std::printf("   cascade %zu: %zu of %zu words moved over the %d-frame window\n", c, m, w0[c].size(), window);
            moved += m;
            total += w0[c].size();
        }
        // (the control: the store holds the box's light at the window's end - a non-zero word in every cascade)
        size_t litCascades = 0;
        for (size_t c = 0; c < nc && read; ++c) {
            bool lit = false;
            for (std::uint16_t v : w1[c]) lit = lit || v != 0u;
            litCascades += lit ? 1u : 0u;
        }
        std::printf("   the control: %zu of %zu cascades hold light at the window's end\n", litCascades, nc);
        enginetest::lawLine("box.first_moved_words", double(moved), "words", "==", 0.0);
        CHECK(read && litCascades == nc, "the control: every cascade's store holds the box's light");
        CHECK(read && moved == 0u, "THE FIRST REST IS A REST: no cascade's light lands after the chain said it owed nothing");
        std::printf("   %d frames rendered\n", rendered);
        e->destroyView(view);
        e->destroyScene(s);
        return;
    }
    const auto counters = [&](unsigned long long &resumes, unsigned long long &passes) {
        resumes = passes = 0;
        for (const auto &c : s->published().gi.cascades) { resumes += c.feedbackResumes; passes += c.feedbackPasses; }
    };
    // THE REST and (iii) after it: frames until nothing is owed, then the window - the half store compared WORD FOR WORD
    // (Scene::giHalfStoreWords: its RGBA16F words as stored, exact, no decode), the moved words' worst |delta| in store
    // steps printed beside the count
    int rests = 0;
    const auto restLaw = [&](const char *what, int cap) {
        ++rests;
        run(2);   // (a change reaches the published status a frame late: never read the predicate in the change's frame)
        int f = 2;
        for (; f < cap && owes(); ++f) run(1);
        char m[200];
        std::snprintf(m, sizeof m, "%s: the chain and the feedback come to rest (cap %d frames)", what, cap);
        CHECK(!owes(), m);
        std::vector<std::uint16_t> w0, w1;
        const bool read0 = s->giHalfStoreWords(0, w0);
        unsigned long long res0, pas0;
        counters(res0, pas0);
        int owedFrames = 0, firstOwed = -1;
        for (int k = 0; k < window; ++k) {
            run(1);
            if (owes()) { ++owedFrames; if (firstOwed < 0) firstOwed = k + 1; }
        }
        const bool read1 = s->giHalfStoreWords(0, w1);
        unsigned long long res1, pas1;
        counters(res1, pas1);
        std::snprintf(m, sizeof m, "%s: the half store read word for word, both ends of the window", what);
        CHECK(read0 && read1 && !w0.empty() && w0.size() == w1.size(), m);
        size_t moved = 0;
        double worst = 0.0;
        for (size_t i = 0; i < w0.size() && i < w1.size(); ++i)
            if (w0[i] != w1[i]) {
                ++moved;
                const double a = halfValue(w0[i]), b = halfValue(w1[i]);
                worst = std::max(worst, std::fabs(b - a) / storeStep(std::max(std::fabs(a), std::fabs(b))));
            }
        std::printf("   %s: rest after %d frames; (iii) over the %d-frame window: the half store moved in %zu of %zu words "
                    "(the worst %.2f steps), %llu resumes, %llu passes, owed on %d frames (the first %d)\n", what, f, window,
                    moved, w0.size(), worst, res1 - res0, pas1 - pas0, owedFrames, firstOwed);
        const std::string law = part + ".rest" + std::to_string(rests);
        enginetest::lawLine((law + "_moved_words").c_str(), double(moved), "words", "==", 0.0);
        enginetest::lawLine((law + "_resumes").c_str(), double(res1 - res0), "resumes", "==", 0.0);
        std::snprintf(m, sizeof m, "(iii) %s: A REST IS A REST - nothing written, resumed, passed or owed for the window", what);
        CHECK(moved == 0 && res1 == res0 && pas1 == pas0 && owedFrames == 0, m);
    };
    // (ii') frame by frame from a step to the next rest, PER VOXEL: after a step UP no voxel moves down and none passes
    // its new fixed point (the value it rests at); after a step DOWN the mirror - each within the write hold (above).
    // `dir` +1 up, -1 down, 0 no monotone law (the scroll: light enters and leaves). The lamp's up step also writes the
    // picture's per-frame change for the wrapper's rise law. Every strip voxel is counted whole (an uncovered half keeps
    // its slot); the history restarts only when the strip's voxel set changes - a cascade's placement, the scroll part's.
    // THE ALLOWANCE IS THE WRITE HOLD (LightVctBounceInject_piece_cs.any (a)): a half's write is skipped while its target
    // lies within max( 1, min( 0.5 / (1 - r), 0.8 code / step ) ) store steps of what it stores, r its brick's contraction -
    // at most the operator's bound, the scene's largest lobe a' (the brick's prior and every measured ratio are under it).
    // So the store follows its iterate only to within that hold: a held half released by a later write meets it from up to
    // a hold away, and a resting half sits up to a hold off its fixed point - the law allows hold = max( 1, 0.5 / (1 - a') )
    // steps (the code cap only lowers it): 5.097 at a' 0.902 (the box, the lamp rooms, the pair's
    // stepped parts: their inner's a1 is the larger), 1.019 at photon-room's shell (`geom`, rho 0.5: 0.510).
    const double aMax = spheres ? std::max(a1, a2) : (has("geom") ? lobe(0.5) : a1);
    const double hold = jahshaka::engine::detail::restlaw::holdSteps(aMax);
    // THE BAND (the store's rest law (A), FeedbackRestLaw.h): B = 2 q + h / (1 - r) at r = the operator's bound a'; two
    // histories that end at equal inputs hold within 2B per half (the down rows' first rest against their last, below)
    const double band = jahshaka::engine::detail::restlaw::bandCodes(aMax);
    std::printf("   THE BAND: a' %.5f, the write hold %.3f steps (%.4f q), B = %.3f q, two histories 2B = %.3f q\n", aMax, hold,
                jahshaka::engine::detail::restlaw::holdCodes(aMax), band, 2.0 * band);
    // TWO HISTORIES AT EQUAL INPUTS (MATERIAL-SWAP-1 stage 0 (e), (c)): every half-store word of one rest within 2B codes
    // of the other's (a code: 1 % of the word's value, its floor the shader's 5.96e-6); the moved words counted beside it
    const auto twoHistories = [&](const char *what, const std::vector<std::uint16_t> &a, const std::vector<std::uint16_t> &b) {
        char m[220];
        std::snprintf(m, sizeof m, "%s: both rests' half stores read, the same size", what);
        CHECK(!a.empty() && a.size() == b.size(), m);
        size_t moved = 0, over = 0;
        double worst = 0.0;
        for (size_t i = 0; i < a.size() && i < b.size(); ++i) {
            if (a[i] == b[i]) continue;
            ++moved;
            const double x = halfValue(a[i]), y = halfValue(b[i]);
            const double q = std::fabs(y - x) / (0.01 * std::max(std::max(std::fabs(x), std::fabs(y)), 5.9604645e-6));
            worst = std::max(worst, q);
            if (q > 2.0 * band) ++over;
        }
        std::printf("   %s: %zu of %zu half-store words differ, the worst %.3f q; past 2B = %.3f q: %zu\n", what, moved, a.size(),
                    worst, 2.0 * band, over);
        enginetest::lawLine((part + "_two_histories").c_str(), double(over), "words", "==", 0.0);
        std::snprintf(m, sizeof m, "%s: TWO HISTORIES AT EQUAL INPUTS HOLD WITHIN 2B (%.3f q)", what, 2.0 * band);
        CHECK(over == 0, m);
    };
    const auto monotoneLaw = [&](const char *what, int dir, bool picture) {
        std::vector<std::vector<float>> hist;
        std::vector<double> pic;
        Image last;
        if (picture) enginetest::readLinear(view, last);
        unsigned long long restarts0 = s->published().gi.ifdRestarts;
        std::vector<unsigned long long> ran0;   // (per cascade: the feedback's bricks run, cumulative)
        // (and the wakes refused: the stopped bricks an activation met that cannot move - MATERIAL-SWAP-1 stage 1)
        std::vector<unsigned long long> ref0;
        for (const auto &c : s->published().gi.cascades) {
            ran0.push_back(c.feedbackBricksRan);
            ref0.push_back(c.feedbackRefused);
        }
        if (picture)
            for (size_t c = 0; c < s->published().gi.cascades.size(); ++c) {
                const auto &cs = s->published().gi.cascades[c];
                std::printf("   PIC cascade %zu: half-size %.2f m, cell %.4f m, centre (%.2f, %.2f, %.2f)\n", c, double(cs.halfSize),
                            double(cs.cell), double(cs.centre.x), double(cs.centre.y), double(cs.centre.z));
            }
        hist.push_back(read(s, spheres, true).L);
        // (MATERIAL-SWAP-1 stage 0 (b): what ran each frame of the step - the voxel sides' waited passes, each cascade's
        // active bricks and the bricks its feedback ran - printed beside that frame's against / past counts below)
        std::vector<std::string> ranLine;
        std::vector<unsigned long long> ranF = ran0, refF = ref0;
        unsigned long long waits0 = s->published().gi.voxelSides.waits;
        int quiet = 0, k = 0;
        bool rested = false;
        for (; k < 900; ++k) {
            run(1);
            const Reading cur = read(s, spheres, true);
            if (!cur.ok || cur.L.size() != hist.back().size()) { hist.clear(); ranLine.clear(); hist.push_back(cur.L); continue; }
            const bool same = std::memcmp(cur.L.data(), hist.back().data(), cur.L.size() * sizeof(float)) == 0;
            double storeDelta = 0.0;   // (the store's own change that frame: the strip voxels' sum of |delta|)
            for (size_t i = 0; i < cur.L.size(); ++i)
                if (std::isfinite(cur.L[i]) && std::isfinite(hist.back()[i]))
                    storeDelta += std::fabs(double(cur.L[i]) - double(hist.back()[i]));
            hist.push_back(cur.L);
            {
                const GiStatus g = s->published().gi;
                std::string l = "waits " + std::to_string(g.voxelSides.waits - waits0) + ";";
                waits0 = g.voxelSides.waits;
                for (size_t c = 0; c < g.cascades.size(); ++c) {
                    const unsigned long long was = c < ranF.size() ? ranF[c] : 0ull;
                    const unsigned long long refWas = c < refF.size() ? refF[c] : 0ull;
                    l += " c" + std::to_string(c) + " a" + std::to_string(g.cascades[c].feedbackActive) + " ran" +
                         std::to_string(g.cascades[c].feedbackBricksRan - was) + " refused" +
                         std::to_string(g.cascades[c].feedbackRefused - refWas);
                    if (c < ranF.size()) ranF[c] = g.cascades[c].feedbackBricksRan;
                    if (c < refF.size()) refF[c] = g.cascades[c].feedbackRefused;
                }
                ranLine.push_back(l);
            }
            if (picture) {
                Image img;
                if (enginetest::readLinear(view, img) && img.rgba.size() == last.rgba.size()) {
                    double m = 0.0;
                    for (size_t i = 0; i < img.rgba.size(); i += 4)
                        for (int c = 0; c < 3; ++c) m += std::abs(int(img.rgba[i + c]) - int(last.rgba[i + c]));
                    pic.push_back(m / double(img.rgba.size() / 4 * 3));
                    last = img;
                    // (what wrote that frame: the store's own change over the strip's voxels, the field's restarts
                    // that frame, its dispatch and owed restarts, the store's active bricks)
                    const GiStatus g = s->published().gi;
                    unsigned active = 0;
                    for (const auto &c : g.cascades) active += c.feedbackActive;
                    const unsigned long long restarts = g.ifdRestarts - restarts0;
                    restarts0 = g.ifdRestarts;
                    std::string perCascade;   // (each cascade's active bricks and the bricks its feedback ran that frame)
                    for (size_t c = 0; c < g.cascades.size(); ++c) {
                        const unsigned long long was = c < ran0.size() ? ran0[c] : 0ull;
                        const unsigned long long refWas = c < ref0.size() ? ref0[c] : 0ull;
                        perCascade += " c" + std::to_string(c) + " a" + std::to_string(g.cascades[c].feedbackActive) + " ran" +
                                      std::to_string(g.cascades[c].feedbackBricksRan - was) + " refused" +
                                      std::to_string(g.cascades[c].feedbackRefused - refWas);
                        if (c < ran0.size()) ran0[c] = g.cascades[c].feedbackBricksRan;
                        if (c < ref0.size()) ref0[c] = g.cascades[c].feedbackRefused;
                    }
                    std::printf("   PIC frame %d change %.4f store sum|d| %.6f over %zu voxels; field restarts %llu dispatched %u "
                                "owed restarts %u working %d; store active bricks %u;%s\n", k + 1, pic.back(), storeDelta,
                                cur.L.size(), restarts, g.ifdDispatchedLastFrame, g.ifdOwedRestarts, g.ifdWorking ? 1 : 0,
                                active, perCascade.c_str());
                }
            }
            quiet = owes() ? 0 : quiet + 1;
            if (quiet >= 2 && same) { rested = true; break; }
        }
        std::printf("   (ii') %s: %d frames to the next rest (%s); %zu voxels over %zu frames\n", what, k + 1,
                    rested ? "rested" : "NOT rested in 900", hist.back().size(), hist.size());
        char m[200];
        std::snprintf(m, sizeof m, "(ii') %s: the step comes to rest (cap 900 frames)", what);
        CHECK(rested, m);
        if (dir != 0 && hist.size() >= 2) {
            const std::vector<float> &fin = hist.back();
            size_t against = 0, past = 0;
            double worstAgainst = 0.0, worstPast = 0.0;
            for (size_t t = 1; t < hist.size(); ++t) {
                size_t againstT = 0, pastT = 0;
                for (size_t i = 0; i < fin.size(); ++i) {
                    const double now = hist[t][i], was = hist[t - 1][i];
                    if (!std::isfinite(now) || !std::isfinite(was) || !std::isfinite(fin[i])) continue;   // (uncovered)
                    const double st = storeStep(std::max(std::fabs(now), std::fabs(was)));
                    const double moved = dir * (now - was);   // > 0: with the step
                    if (moved < -hold * st) { ++againstT; worstAgainst = std::max(worstAgainst, -moved / st); }
                    const double beyond = dir * (now - double(fin[i]));
                    const double sf = storeStep(std::fabs(double(fin[i])));
                    if (beyond > hold * sf) { ++pastT; worstPast = std::max(worstPast, beyond / sf); }
                }
                against += againstT;
                past += pastT;
                std::printf("   STEP frame %zu: against %zu past %zu | %s\n", t, againstT, pastT,
                            t - 1 < ranLine.size() ? ranLine[t - 1].c_str() : "");
            }
            std::printf("   (ii') %s: voxel moves AGAINST the step past the write hold (%.3f steps): %zu (the worst %.2f steps); "
                        "values PAST the new fixed point past it: %zu (the worst %.2f steps)\n", what, hold, against, worstAgainst,
                        past, worstPast);
            enginetest::lawLine((part + "_against").c_str(), double(against), "moves", "==", 0.0);
            enginetest::lawLine((part + "_past").c_str(), double(past), "values", "==", 0.0);
            std::snprintf(m, sizeof m, "(ii') %s: MONOTONE TO THE NEW FIXED POINT - no voxel against the step, none past it", what);
            CHECK(against == 0 && past == 0, m);
        }
        if (picture) {
            const std::string path = work + "/lamp_picture.txt";
            if (FILE *fp = std::fopen(path.c_str(), "w")) {
                for (double v : pic) std::fprintf(fp, "%.6f\n", v);
                std::fclose(fp);
            }
            std::printf("   (ii) %s: the picture's per-frame mean change (%zu frames) -> %s\n", what, pic.size(), path.c_str());
        }
    };
    // (i) THE FIXED POINT IS THE OPERATOR's (the header's law): the door on cascade 0, N traced passes, every surface voxel
    // against its reference cell within the bar
    const auto fixedPointLaw = [&]() {
        refcells::Table ref;
        std::string err;
        const std::string file = std::string(JAH_GI_REFERENCE_DIR) +
                                 (small ? "pair_small_feedback.ref" : spheres ? "pair_feedback.ref" : "box_feedback.ref");
        if (!refcells::load(file, ref, err)) { std::printf("FAIL: the reference: %s\n", err.c_str()); ++failures; return; }
        const int N = int(std::ceil(std::log(1e-3) / std::log(radius)));
        const double orbit = 0.5 / (1.0 - radius);
        const unsigned long long p0 = s->published().gi.cascades[0].feedbackPasses;
        const int cap = 2 * N + 60;   // (the bound: a pass a frame, the waits of a cold ray build and the status's lag)
        e->setArm("gi.bounceJacobi", 1.0);
        int f = 0;
        for (; f < cap && s->published().gi.cascades[0].feedbackPasses - p0 < (unsigned long long)N; ++f) run(1);
        const unsigned long long passes = s->published().gi.cascades[0].feedbackPasses - p0;
        const Reading j = read(s, spheres, false, r1);
        e->setArm("gi.bounceJacobi", 0.0);
        run(2);
        char m[240];
        std::snprintf(m, sizeof m, "(i) the door ran %d traced passes of cascade 0 (%llu in %d frames, cap %d)", N, passes, f, cap);
        CHECK(passes >= (unsigned long long)N, m);
        if (!j.ok) { std::printf("FAIL: the surfaces read back\n"); ++failures; return; }
        const double C = s->published().gi.cascades[0].cell;
        size_t over = 0, missing = 0, n[2] = { 0, 0 };
        double worst = 0.0, mean[2] = { 0, 0 }, refMean[2] = { 0, 0 };
        for (size_t i = 0; i < j.L.size(); ++i) {
            if (!std::isfinite(j.L[i])) continue;   // (an uncovered half's slot)
            const int k = j.surface[i];
            double T = 0.0, bound = 0.0;
            if (spheres) {
                const auto it = ref.singles.find(k ? "1" : "0");
                if (it == ref.singles.end()) { ++missing; continue; }
                T = it->second.first;
                bound = it->second.second;
            } else {
                refcells::Key key;
                if (!refcells::boxKey(&j.pos[3 * i], &j.in[3 * i], C, key) || !ref.find(C, key, T, bound)) { ++missing; continue; }
            }
            const double off = std::fabs(double(j.L[i]) - T);
            // (the small pair's law reads the OUTER, the receiver of the small cone; its 0.1 m inner is a few cells
            // across, printed for its reason - gi.small_emitter is the small object's coverage row)
            if (!small || k == 1) {
                if (off > bound + 0.01 * T + orbit * storeStep(T)) ++over;
                worst = std::max(worst, off / (0.01 * T));
            }
            mean[k] += j.L[i];
            refMean[k] += T;
            ++n[k];
        }
        for (int k = 0; k < (spheres ? 2 : 1); ++k) {
            if (!n[k]) continue;
            std::printf("   (i) %s: %zu voxels; the reference's mean %.6f, the door's %.6f (%+.3f %%)\n",
                        spheres ? (k ? "the outer sphere" : "the inner sphere") : "the box", n[k], refMean[k] / n[k],
                        mean[k] / n[k], 100.0 * (mean[k] / refMean[k] - 1.0));
        }
        std::printf("   (i) N %d (rho %.4f), the orbit floor %.2f steps; the worst voxel %.2f codes off its reference; %zu of %zu "
                    "past the bar; %zu without a reference cell (cell %.6f m)\n", N, radius, orbit, worst, over, j.L.size(),
                    missing, C);
        enginetest::lawLine((part + "_worst").c_str(), worst, "codes");
        CHECK(missing == 0 && n[small ? 1 : 0] > 0, "(i) every surface voxel has its reference cell (the reference's lattice)");
        if (small) {
            // THE CONTROL (above zero): the lever reaches the receiver - the outer's store holds the inner's light, more
            // than the outer's own bounce of nothing would (the outer emits 0: without the inner's cone its store is 0)
            const double outer = n[1] ? mean[1] / n[1] : 0.0;
            std::snprintf(m, sizeof m, "(i) THE CONTROL: the outer's store holds the small inner's light (%.6f > 0)", outer);
            CHECK(outer > 0.0, m);
        }
        // (i') THE MARK (GATHER-TRUTH-1 stage 1): no surface half the room sees is hidden - every inner-skin half read
        // holds its light (a hidden one would leave its slot NaN and the law above would skip it) - and the box's
        // hidden halves, the faces inside the overlapping slabs (the control: above zero), hold nothing in EITHER store.
        // THE BOX's LAW ALONE (its inner skin and its slabs: the pair has neither), so the pair's parts never read it - its
        // read is the whole giVoxelVolume download (every voxeliser volume decoded: ~2 s in Debug, Engine.h's
        // giVoxelDirect note), which put pair.fixed's verdict at 10.03-10.14 s over the engine class's 10 s with its
        // frames unchanged: the frames are (i)'s own (the engine's rest predicate, then N door passes).
        if (!spheres) {
            const Hidden hid = hiddenHalves(s);
            std::printf("   (i') the mark: %zu of %zu covered halves hidden (%zu of them inner-skin halves), %zu with a direct "
                        "term\n", hid.halves.size(), hid.covered, hid.onSkin, hid.directKept);
            CHECK(hid.ok && hid.onSkin == 0, "(i') every inner-skin half the room sees holds its light (none hidden)");
            CHECK(hid.ok && !hid.halves.empty() && hid.directKept == 0,
                  "(i') THE HIDDEN HALVES (inside the slabs) hold nothing in either store - the light and the direct term");
        }
        CHECK(over == 0, "(i) THE FIXED POINT IS THE OPERATOR's: every surface voxel within the reference's bound, a code and the "
                         "orbit floor of its reference");
    };

    // (iv) A HALF IS HIDDEN ONLY WHERE ITS START LIES INSIDE CLOSED GEOMETRY (the open part; GATHER-TRUTH-1 stage 1's
    // mark, CODING_RULES 1: what blocks blocks): the floor's top under the open quad starts in free space, so its half is
    // visible and keeps its light - its stored light over its coverage at least its own emission E (every other term of
    // the transport is non-negative: L = E + rho (the gather) >= E), within a code (0.01 E). A mark that hid it (its light
    // zeroed) leaves the covered half with no light. Read on the cells under the quad at least half a metre inside its
    // edges, whose +y half the voxeliser covered (the floor's top).
    const auto openLaw = [&]() {
        GiVoxelVolume v;
        const float in = 0.5f * kOpenSide - 0.5f;   // (the cells whose centre lies half a metre inside the quad's edges)
        if (!s->giVoxelVolume(0, v) || !v.available || v.halfLight.empty() || v.coverageP.empty()) {
            std::printf("FAIL: the open part's cells read back\n");
            ++failures;
            return;
        }
        size_t n = 0, lost = 0, low = 0;
        double mean = 0.0, least = 1e30;
        for (int z = 0; z < v.depth; ++z)
            for (int y = 0; y < v.height; ++y)
                for (int x = 0; x < v.width; ++x) {
                    const size_t c = (size_t(z) * v.height + y) * v.width + x;
                    const float px = v.origin[0] + v.cell[0] * (x + 0.5f), py = v.origin[1] + v.cell[1] * (y + 0.5f),
                                pz = v.origin[2] + v.cell[2] * (z + 0.5f);
                    if (std::fabs(px) > in || std::fabs(pz) > in || std::fabs(py) > v.cell[1]) continue;
                    if (!(v.coverageP[4 * c + 1] > 0.5f)) continue;   // (the floor's top: its +y half covered)
                    ++n;
                    const float *side = &v.halfLight[(((size_t(z) * v.height + y) * 6u + 3u) * v.width + x) * 4u];
                    if (!(side[3] > 0.5f)) { ++lost; continue; }
                    const double L = std::max(std::max(side[0], side[1]), side[2]) / side[3];
                    mean += L;
                    least = std::min(least, L);
                    if (L < 0.99 * kE) ++low;
                }
        std::printf("   (iv) the open plane: %zu floor-top halves under the quad; %zu hold no light, %zu under 0.99 E; their "
                    "mean %.6f, the least %.6f (E %.3f)\n", n, lost, low, n > lost ? mean / double(n - lost) : 0.0,
                    n > lost ? least : 0.0, double(kE));
        enginetest::lawLine((part + "_lost").c_str(), double(lost + low), "halves", "==", 0.0);
        CHECK(n > 0, "(iv) the floor's top under the open quad is read (the control: covered halves found)");
        CHECK(lost == 0 && low == 0, "(iv) A VISIBLE HALF KEEPS ITS LIGHT: every floor-top half under the open quad holds at "
                                     "least its emission");
    };

    // (v) A RELIGHT KEEPS THE MARK (the relight part, GATHER-TRUTH-1 stage 1): a lamp switched on in the sealed box at
    // its first rest is a whole injection of both stores - every half the mark hid before it holds nothing in EITHER
    // store on the frames the relight writes (the light injection reads the mark: no hidden half's direct term comes
    // back for the frames until the bounce's next pass of its brick - the dip of the edges a reader filters, shown red
    // with the injection's read of the mark removed: spikes/m1d/red-once/gi.feedback_closed_box.relight.txt); the
    // landing seen by its control, the relit voxels and the halves' direct terms rising.
    const auto relightLaw = [&]() {
        const Hidden before = hiddenHalves(s);
        const double direct0 = before.directSum;
        const NodeId l = s->createNode();
        LightDesc d;
        d.type = LightType::Point;
        d.colour = Colour(1.0f, 1.0f, 1.0f);
        d.intensity = 8.0f;
        d.range = 12.0f;
        s->setNodeTransform(l, Vec3(0.0f, 2.0f, 0.0f), Quat(), Vec3(1, 1, 1));
        s->setLight(l, d);
        // (the stores read whole: every hidden half's two texels, and the direct terms' sum - the relight's sign)
        const auto readBack = [&](size_t &back, double &direct) {
            GiVoxelVolume v;
            back = 0;
            direct = 0.0;
            if (!s->giVoxelVolume(0, v) || v.halfDirect.size() != v.halfLight.size() ||
                (!before.halves.empty() && before.halves.back() + 4u > v.halfLight.size())) {
                back = before.halves.size() + 1u;
                return;
            }
            for (size_t t : before.halves) {
                const float *L = &v.halfLight[t], *D = &v.halfDirect[t];
                if (L[3] != 0.0f || D[0] != 0.0f || D[1] != 0.0f || D[2] != 0.0f || D[3] != 0.0f) ++back;
            }
            for (size_t i = 2; i < v.halfDirect.size(); i += 4) direct += v.halfDirect[i];
        };
        const auto judge = [&](const char *when, size_t back, double direct) {
            std::printf("   (v) %s: %zu of %zu halves hidden before the lamp hold light or a direct term; the direct terms' "
                        "sum %.3f (before the lamp %.3f)\n", when, back, before.halves.size(), direct, direct0);
            enginetest::lawLine((part + "_" + when + "_back").c_str(), double(back), "halves", "==", 0.0);
            char m[200];
            std::snprintf(m, sizeof m, "(v) %s: A RELIGHT KEEPS THE MARK - no hidden half's light or direct term back", when);
            CHECK(back == 0, m);
        };
        CHECK(before.ok && !before.halves.empty(), "(v) the box's hidden halves found before the lamp (the control)");
        // THE RELIGHT IS SPREAD over frames (GiQualityFacts::lightWorkFrames: a slab of the owed box a frame): read the
        // stores on the FIRST frame cascade 0's relight shows in them (its relit voxels rose; bound 120 frames) - the
        // frame a restored half would read before the bounce's next pass zeroes it again
        const auto relit = [&]() { return s->published().gi.cascades[0].relightVoxels; };
        const unsigned long long v0 = relit();
        int g = 0;
        for (; g < 120 && relit() == v0; ++g) run(1);
        // (the stores hold it a frame or more after the status counts it: read each frame until its direct terms rose,
        // bound 10 frames)
        size_t back = 0;
        double direct = direct0;
        int h = 0;
        for (; h < 10 && !(direct > direct0); ++h) {
            run(1);
            readBack(back, direct);
        }
        std::printf("   (v) the relight's first slab counted %d frames after the lamp, in the stores %d frames later\n", g, h);
        CHECK(relit() > v0 && direct > direct0, "(v) the lamp relit the box (the control: its relit voxels and the direct "
                                                "terms rose)");
        judge("first", back, direct);
    };

    const bool stepped = scene == "box" || scene == "pair" || scene == "lamp";
    const bool fixedPart = ((scene == "box" || scene == "pair") && step == "fixed") || (scene == "open" && step.empty()) ||
                           (scene == "box" && step == "relight") || small;
    const bool samePart = scene == "box" && (step == "same" || step == "wake" || step == "wake_ambient");
    if ((stepped && step != "up" && step != "down" && !fixedPart && !samePart) || (room && !step.empty() && step != "up") ||
        (scene == "scroll" && !step.empty()) || (!stepped && !room && scene != "scroll" && !fixedPart)) {
        std::printf("FAIL: the part %s (box.fixed|box.relight|box.up|box.down|box.same|box.wake|box.wake_ambient|pair.fixed|"
                    "pair.small|pair.up|"
                    "pair.down|lamp.up|lamp.down|room|scroll|open)\n", part.c_str());
        ++failures;
        return;
    }
    // (the lamp and room parts: an interior lamp of 8 at the room's centre from the start - the first rest is the lamp's)
    const bool lit = scene == "lamp" || room;
    NodeId lamp = 0;
    LightDesc ld;
    if (lit) {
        lamp = s->createNode();
        ld.type = LightType::Point;
        ld.colour = Colour(1.0f, 1.0f, 1.0f);
        ld.intensity = 8.0f;
        ld.range = has("geom") ? 20.0f : 12.0f;
        s->setNodeTransform(lamp, Vec3(0.0f, has("geom") ? 6.0f : 2.0f, 0.0f), Quat(), Vec3(1, 1, 1));
        s->setLight(lamp, ld);
    }
    if (fixedPart) {
        // (the .fixed parts: (i) alone, at the first rest - its wait bounded, no (iii) law here)
        run(2);
        int f = 2;
        for (; f < 900 && owes(); ++f) run(1);
        CHECK(!owes(), "the first rest: the chain and the feedback owe nothing (cap 900 frames)");
    } else {
        restLaw(lit ? "the lamp at rest (the first rest)" : "the first rest", 900);
    }
    // THE PUBLISHED BAND (MATERIAL-SWAP-1 stage 4; GiStatus::CascadeStatus::bandCodes): the engine's B at its own r - the
    // largest operator bound a' the passes met (LightVctBounceInject's args [17]), the inner cascade's at the first rest.
    // ITS LAW IS ENERGY CONSERVATION: no voxel re-emits more than the largest lobe of its surfaces, so the engine's a' is
    // at most the scene's largest lobe a' (box: the walls' 0.9; pair: the inner sphere's 0.9 over the outer's 0.7) and
    // its B at most bandCodes(a' + d) (B rises with r). d, derived: the voxel's albedo rounds DOWN onto the merge's grid
    // (Voxelizer_piece_cs.any, THE LOBES ROUND DOWN), then the RGBA16_UNORM store rounds to nearest, up by at most
    // 0.5 / 65535 = 7.63e-6, re-emitted x (1 - Es-bar) <= 7.63e-6; the shader's Es-bar is the table's
    // (PhotonSpecularAlbedo.h, r = 1: 0.0190222) against the fixture's quadrature (0.0190136), above it by 8.61e-6, which
    // moves a' by that x (1 - rho) = 8.6e-7: d = 8.5e-6 (~9e-4 codes of B at 0.902, dB/dr ~ 0.1 / (1 - r)^3 ~ 104). B's own
    // float rounding (a' a 32-bit float: ~1e-4 codes) is inside it. ITS CONTROL: a published band reads above B(0) - a
    // voxel that re-emits anything published its a' (the red-once arm deletes the publication: 0).
    if (scene == "box" || scene == "pair") {
        const double published = s->published().gi.cascades.empty() ? 0.0 : s->published().gi.cascades[0].bandCodes;
        const double bandAt = jahshaka::engine::detail::restlaw::bandCodes(aMax + 8.5e-6);
        const double bandNone = jahshaka::engine::detail::restlaw::bandCodes(0.0);
        std::printf("   THE PUBLISHED BAND: cascade 0 B = %.5f q, at most %.5f q (the scene's largest lobe a' %.5f), above %.5f q\n",
                    published, bandAt, aMax, bandNone);
        enginetest::lawLine("published_band", published, "codes", "<=", bandAt);
        CHECK(published <= bandAt, "THE PUBLISHED BAND: no voxel re-emits more than the largest lobe of its surfaces");
        CHECK(published > bandNone, "THE PUBLISHED BAND's control: the band is published (above B at a' 0)");
    }
    // (the down and same parts end at the first rest's inputs by another history: its half store, kept for 2B)
    std::vector<std::uint16_t> firstRest;
    if (step == "down" || step == "same") s->giHalfStoreWords(0, firstRest);
    // A SWAP CONVERTS IN ITS OWN FRAME (MATERIAL-SWAP-1 stage 4): setNodeMaterial queues its slot for the frame's own
    // conversion, so no slot is composed with no material row on any frame from the swap to its rest
    // (GpuSceneStatus::noRowComposes, ever: unmoved across them - nothing else attaches here after the first rest).
    // A MATERIAL REGION TAKES NO IN-FRAME PASSES (MATERIAL-SWAP-1 stage 5): a swap moved no surface, so its region's bounce
    // converges by the feedback's own passes, never by a region rebuild's in-frame ones (CascadeStatus::regionBounceRuns,
    // the host's count of the rebuilds that recorded them, summed over the cascades: unmoved from the swap to its rest -
    // nothing else rebuilds a region here; the region rebuilds themselves are counted beside it, its control)
    struct SwapMark { unsigned long long noRow = 0ull, regionRuns = 0ull, regionRebuilds = 0ull; };
    const auto swapMark = [&]() {
        SwapMark m;
        m.noRow = s->published().gpuScene.noRowComposes;
        for (const auto &c : s->published().gi.cascades) {
            m.regionRuns += c.regionBounceRuns;
            m.regionRebuilds += c.regionRebuilds;
        }
        return m;
    };
    const auto swapLaws = [&](const char *what, const SwapMark &before) {
        const SwapMark now = swapMark();
        const unsigned long long rowLess = now.noRow - before.noRow, passes = now.regionRuns - before.regionRuns,
                                 rebuilds = now.regionRebuilds - before.regionRebuilds;
        std::printf("   %s: %llu row-less composes; %llu region rebuilds, %llu of them ran in-frame passes, to its rest\n",
                    what, rowLess, rebuilds, passes);
        enginetest::lawLine((part + "_row_less").c_str(), double(rowLess), "composes", "==", 0.0);
        enginetest::lawLine((part + "_region_passes").c_str(), double(passes), "rebuilds", "==", 0.0);
        enginetest::lawLine((part + "_region_rebuilds").c_str(), double(rebuilds), "rebuilds", ">", 0.0);
        char m[160];
        std::snprintf(m, sizeof m, "%s: A SWAP CONVERTS IN ITS OWN FRAME - no row-less compose to its rest", what);
        CHECK(rowLess == 0, m);
        std::snprintf(m, sizeof m, "%s: A MATERIAL REGION TAKES NO IN-FRAME PASSES - none to its rest", what);
        CHECK(passes == 0, m);
        std::snprintf(m, sizeof m, "%s: (control) the swap's region was rebuilt", what);
        CHECK(rebuilds > 0, m);
    };
    const auto endTwoHistories = [&](const char *what) {
        std::vector<std::uint16_t> last;
        s->giHalfStoreWords(0, last);
        twoHistories(what, firstRest, last);
    };
    // (the scene's products at the first rest, all of the declaration at once: the field where ddgi is on, the cards where
    // they are on - built by now, so a product missing here is a premise broken, never a start-up)
    if (gi.ddgi == GiToggle::On) route.field();
    if (gi.cards) route.cards();
    enginetest::requireRoutes(view, s, route, ("gi.feedback " + part + "'s view at the first rest").c_str());
    if (scene == "open") {
        openLaw();
    } else if (step == "relight") {
        relightLaw();
    } else if (fixedPart) {
        fixedPointLaw();
    } else if (step == "same") {
        // THE IDENTICAL-PARAMETERS SWAP (MATERIAL-SWAP-1 stage 0 (c)): every emitter swapped to a NEW material equal to
        // its old one - the inputs do not change, so any move of the store is the swap's path's own; the law is the
        // band's (two histories at equal inputs within 2B). ITS CONTROL: the swap reached the store - the changed-region
        // list's closes that listed it (GiStatus::regionClosesListing) and the region rebuilds that re-voxelised it
        // (CascadeStatus::regionRebuilds, summed), counted above zero
        const auto regionWork = [&](unsigned long long &listed, unsigned long long &rebuilt) {
            const GiStatus g = s->published().gi;
            listed = g.regionClosesListing;
            rebuilt = 0;
            for (const auto &c : g.cascades) rebuilt += c.regionRebuilds;
        };
        unsigned long long listed0, rebuilt0, listed1, rebuilt1;
        regionWork(listed0, rebuilt0);
        const SwapMark mark0 = swapMark();
        for (NodeId n : emitters) s->setNodeMaterial(n, material(s, kRho, kE));
        // A SWAP IS A MATERIAL REGION (MATERIAL-SWAP-1 stage 4, ruling 4): two materials that cover alike move no occluder,
        // so the swap's box is listed Material (its own bricks wake, no occlusion reach) - read in the closes of the swap's
        // first frames (the swap's own note closes in its frame, the region rebuild's listing in the next: 3 bound them)
        unsigned materialListed = 0;
        for (int k = 0; k < 3; ++k) {
            run(1);
            materialListed += s->published().gi.regionsByKind[unsigned(GiRegionKind::Material)];
        }
        std::printf("   the identical swap: %u Material regions in its first 3 closes\n", materialListed);
        enginetest::lawLine((part + "_material_regions").c_str(), double(materialListed), "regions", ">", 0.0);
        CHECK(materialListed > 0, "A SWAP IS A MATERIAL REGION: the identical swap's box listed Material");
        restLaw("after the identical swap", 900);
        regionWork(listed1, rebuilt1);
        swapLaws("the identical swap", mark0);
        std::printf("   the swap: %llu region-list closes listed it, %llu region rebuilds to its rest\n", listed1 - listed0,
                    rebuilt1 - rebuilt0);
        CHECK(listed1 + rebuilt1 > listed0 + rebuilt0, "(control) the identical swap reached the store: its region listed or rebuilt");
        // (e) TWO HISTORIES AT EQUAL INPUTS: the identical swap's rest within 2B of the first rest's - a woken brick at its
        // rest may write: its hold is max(1, 0.5 / (1 - r)) steps at ITS OWN r, one step where r is small, and it rests within
        // h / (1 - r) of its fixed point (the rest law (A)), so "nothing moves" is no law of the store; the words a Material
        // region's own bricks moved are PRINTED (MATERIAL-SWAP-1 stage 4: the Edit's occlusion reach woke more - 33 words at
        // 0.309 q at the base, LAUNCH-1). ITS CONTROL: a swap to a DIFFERENT material (the emission doubled) moves words
        // within 30 frames
        endTwoHistories("(e) the identical swap's rest against the first rest");
        std::vector<std::uint16_t> same;
        s->giHalfStoreWords(0, same);
        size_t sameMoved = 0;
        double sameWorst = 0.0;
        for (size_t i = 0; i < same.size() && i < firstRest.size(); ++i) {
            if (same[i] == firstRest[i]) continue;
            if (++sameMoved <= 8) {   // (the word's texel: four words a texel, the six halves' volumes in turn - GiVoxels.h)
                const size_t t = i / 4u, cells = same.size() / 24u, c = t % cells;
                const size_t side = size_t(std::llround(std::cbrt(double(cells))));
                std::printf("   moved word %zu: half %zu cell (%zu,%zu,%zu) lane %zu: %.6g -> %.6g\n", i, t / cells, c % side,
                            c / side % side, c / side / side, i % 4u, halfValue(firstRest[i]), halfValue(same[i]));
            }
            const double x = halfValue(firstRest[i]), y = halfValue(same[i]);
            sameWorst = std::max(sameWorst, std::fabs(y - x) / (0.01 * std::max(std::max(std::fabs(x), std::fabs(y)), 5.9604645e-6)));
        }
        const GiStatus::CascadeStatus &c0 = s->published().gi.cascades[0];
        std::printf("   the identical swap's own bricks moved %zu of %zu half-store words (the worst %.3f q; cascade 0 centre "
                    "(%.3f,%.3f,%.3f), cell %.4f m)\n", sameMoved, same.size(), sameWorst, double(c0.centre.x),
                    double(c0.centre.y), double(c0.centre.z), double(c0.cell));
        enginetest::lawLine((part + "_identical_moved").c_str(), double(sameMoved), "words");
        for (NodeId n : emitters) s->setNodeMaterial(n, material(s, kRho, 2.0f * kE));
        size_t diffMoved = 0;
        for (int k = 0; k < 30 && diffMoved == 0; ++k) {
            run(1);
            std::vector<std::uint16_t> now;
            s->giHalfStoreWords(0, now);
            for (size_t i = 0; i < now.size() && i < same.size(); ++i) diffMoved += now[i] != same[i];
        }
        std::printf("   (control) a different material (the emission doubled): %zu half-store words moved (bound 30 frames)\n",
                    diffMoved);
        CHECK(diffMoved > 0, "(e)'s control: a swap to a different material moves the store");
    } else if (step == "wake" || step == "wake_ambient") {
        // (w) THE BLACK CUBE SWAPPED TO WHITE at the first rest (the header's (w)): its bricks' word 5 is the black's, 0;
        // (w') with an environment change on every frame of the swap's window
        const auto refusedNow = [&]() {
            unsigned long long r = 0;
            for (const auto &c : s->published().gi.cascades) r += c.feedbackRefused;
            return r;
        };
        const CubeLight black = cubeLight(s);
        const unsigned long long refused0 = refusedNow();
        const SwapMark mark0 = swapMark();
        s->setNodeMaterial(cube, material(s, kRho, 0.0f));
        // (w') A NEW AMBIENT before every frame of the window - 0.01 and 0 in turn, the last back at the first rest's 0
        const bool ambient = step == "wake_ambient";
        const int window = ambient ? kWakeAmbientFrames : 3;
        unsigned materialListed = 0, skyCloses = 0;
        for (int k = 0; k < window; ++k) {
            if (ambient) {
                float a[27] = {};
                a[0] = a[1] = a[2] = k % 2 == 0 ? 0.01f : 0.0f;
                s->setAmbientSh(a);
            }
            run(1);
            const GiStatus g = s->published().gi;
            if (k < 3) materialListed += g.regionsByKind[unsigned(GiRegionKind::Material)];
            skyCloses += (g.regionOverflow & kGiRegionOverflowSky) != 0u ? 1u : 0u;
        }
        const SwapMark windowEnd = swapMark();
        std::printf("   the swap to white: %u Material regions in its first 3 closes\n", materialListed);
        CHECK(materialListed > 0, "(w)'s control: the black cube's swap to white is listed a Material region");
        restLaw("after the swap to white", 900);
        swapLaws("the swap to white", mark0);
        if (ambient) {
            // (w')'s CONTROLS: the swap's every region rebuild fell inside the window (none after it, one at least), and
            // the window's frames closed with the sky overflow (the environment changed on them)
            const SwapMark rest = swapMark();
            std::printf("   (w') the window: %d frames, %u closed with the sky overflow; the swap's region rebuilds %llu in "
                        "the window, %llu to its rest\n", window, skyCloses, windowEnd.regionRebuilds - mark0.regionRebuilds,
                        rest.regionRebuilds - mark0.regionRebuilds);
            enginetest::lawLine((part + "_sky_closes").c_str(), double(skyCloses), "closes", ">=", double(window - 1));
            CHECK(windowEnd.regionRebuilds > mark0.regionRebuilds && windowEnd.regionRebuilds == rest.regionRebuilds,
                  "(w')'s control: the swap's region rebuilds all fell inside the window of environment changes");
            CHECK(int(skyCloses) >= window - 1, "(w')'s control: the window's frames closed with the sky overflow");
        }
        const unsigned long long refused1 = refusedNow();
        const CubeLight swapped = cubeLight(s);
        std::vector<std::uint16_t> swapRest;
        s->giHalfStoreWords(0, swapRest);
        // THE WHOLE BUILD of the same scene at the same placement (the pin holds each cascade's builtCam): GI off, then on
        GiPlacementPin pin;
        pin.on = true;
        for (const GiStatus::CascadeStatus &cs : s->published().gi.cascades) pin.cascadeBuiltCam.push_back(cs.builtCam);
        s->setGiPlacementPin(pin);
        GiParams off;
        off.mode = GiMode::Off;
        s->setGlobalIllumination(off);
        run(2);
        if (!s->setGlobalIllumination(gi)) { std::printf("FAIL: the GI again\n"); ++failures; return; }
        restLaw("the whole build", 900);
        const CubeLight built = cubeLight(s);
        std::vector<std::uint16_t> builtRest;
        s->giHalfStoreWords(0, builtRest);
        std::printf("   the cube's mean half light: black %.5f (%zu halves), swapped to white %.5f (%zu), the whole build "
                    "%.5f (%zu); the swap's wakes refused %llu\n", black.mean, black.count, swapped.mean, swapped.count,
                    built.mean, built.count, refused1 - refused0);
        std::printf("   the cube's dark halves (no light): black %zu, swapped %zu, the whole build %zu\n", black.dark, swapped.dark,
                    built.dark);
        if (swapped.dark)
            std::printf("   the swapped cube's dark halves lie at cell y %.3f .. %.3f\n", double(swapped.darkLoY),
                        double(swapped.darkHiY));
        enginetest::lawLine((part + "_cube_swapped").c_str(), swapped.mean, "radiance");
        enginetest::lawLine((part + "_cube_built").c_str(), built.mean, "radiance");
        enginetest::lawLine((part + "_refused").c_str(), double(refused1 - refused0), "bricks");
        CHECK(black.ok && built.ok && built.mean > black.mean,
              "(w)'s control: the whole build's white cube re-emits (its light above the black rest's)");
        twoHistories("(w) the swap's rest against a whole build's", swapRest, builtRest);
    } else if (scene == "box" || scene == "pair") {
        // the steps: the emission doubled (UP); for the DOWN row, doubled to its rest and then halved back
        // (the UP row: the step from the first rest - a verified one; (i) is the .fixed parts')
        const SwapMark mark0 = swapMark();
        for (NodeId n : emitters) s->setNodeMaterial(n, material(s, kRho, 2.0f * kE));
        if (step == "up") {
            monotoneLaw("the emission doubled (up)", +1, false);
            restLaw("after the step up", 900);
            swapLaws("the swap up", mark0);
        } else {
            restLaw("the emission doubled, at its rest", 900);
            swapLaws("the swap up", mark0);
            const SwapMark mark1 = swapMark();
            for (NodeId n : emitters) s->setNodeMaterial(n, material(s, kRho, kE));
            monotoneLaw("the emission halved back (down)", -1, false);
            restLaw("after the step down", 900);
            swapLaws("the swap down", mark1);
            endTwoHistories("(e) the last rest against the first (the same emission by another history)");
        }
    } else if (scene == "scroll") {
        // A STEP THAT SCROLLS CASCADE 0 ALONE (gi.scroll_slab G's): a placement pin holds cascade 1 at its own camera and
        // places cascade 0 for a camera 1.05 of its steps along x - its commit over the bricks it changed
        const GiStatus pre = s->published().gi;
        const GiStatus::CascadeStatus &c0 = pre.cascades[0];
        const Vec3 target(c0.centre.x + 1.05f * c0.step, 2.0f, 0.0f);
        GiPlacementPin pin;
        pin.on = true;
        pin.cascadeBuiltCam.push_back(target);
        for (size_t k = 1; k < pre.cascades.size(); ++k) pin.cascadeBuiltCam.push_back(pre.cascades[k].builtCam);
        s->setGiPlacementPin(pin);
        const unsigned long long scrolls0 = c0.scrolls;
        enginetest::testCameraLookAt(view, target, Vec3(target.x, 2.0f, -3.0f));
        monotoneLaw("the scroll", 0, false);
        const unsigned long long scrolls1 = s->published().gi.cascades[0].scrolls;
        std::printf("   the scroll part: cascade 0 (%.2f m cells, step %.2f m) committed %llu scrolls\n", double(c0.cell),
                    double(c0.step), scrolls1 - scrolls0);
        CHECK(scrolls1 > scrolls0, "the camera's step scrolled the chain (the part's premise)");
        restLaw("after the scroll", 900);
    } else {
        // the lamp at rest (the first rest); then stepped 8 -> 12 (gi.hold_after_stop (f)'s step); for the DOWN row, to
        // its rest at 12 and back to 8
        ld.intensity = 12.0f;
        s->setLight(lamp, ld);
        if (step != "down") {
            monotoneLaw("the lamp stepped 8 -> 12 (up)", +1, true);
            // (the rest after the step: the lamp rows' law - the room's own law is the picture, its rest held there)
            if (!room) restLaw("after the lamp step up", 900);
        } else {
            restLaw("the lamp at 12, at its rest", 900);
            ld.intensity = 8.0f;
            s->setLight(lamp, ld);
            monotoneLaw("the lamp stepped 12 -> 8 (down)", -1, false);
            restLaw("after the lamp step down", 900);
            endTwoHistories("(e) the last rest against the first (the same lamp by another history)");
        }
    }
    std::printf("   the %s rendered %d frames\n", sessionMode ? "verdict" : "row", rendered);
    e->destroyView(view);
    e->destroyScene(s);
    };

    if (!sessionMode) {
        const std::string part = argc > 1 ? argv[1] : "box.up";
        runPart(part);
        std::printf("gi.feedback_%s: %s\n", part.c_str(), failures ? "FAIL" : "PASS");
        return failures ? 1 : 0;
    }
    enginetest::Session session(argv[2]);
    for (int a = 4; a < argc; ++a) {
        const int before = failures;
        session.begin(argv[a]);
        runPart(std::string(argv[3]) + "." + argv[a]);
        session.end(argv[a], failures == before);
    }
    std::printf("%s: %s\n", argv[2], session.exitCode() ? "FAILED" : "PASSED");
    return session.exitCode();
}
