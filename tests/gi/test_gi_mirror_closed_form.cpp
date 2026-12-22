// gi.mirror_closed_form (PHOTON-7 11-2 (7): A MIRROR WALL CONSERVES ENERGY IN THE STORE) - bounce_series' sealed emitting
// room (card_closed_form's: 8 x 4 x 8 m, 0.3 m slabs, every wall emitting E and carded, a black world, the ray tier at High,
// the cards on) built TWICE in one process: ALL MATTE (rho 0.5, roughness 1), and with its -z wall a NEAR-MIRROR (metal,
// F0 0.95, roughness 0) still emitting E. A card texel is a view-independent cache, so a near-mirror's holds no specular
// (11-2 (7)); the light the mirror reflects reaches the room only through its readers' CONTINUATION - one ray along the
// mirror direction, its hit read by the store (jah_rq_hit_radiance.glsl jahHitMirrorContinue). If a reader went black at
// the mirror the matte walls would lose the room the mirror shows them; if the mirror's card re-emitted its reflection
// alike in every direction the energy would land where the mirror does not send it.
// THE REFERENCE, LOBE-TRUE (GATHER-TRUTH-1 stage 0): tests/gi/reference/mirror_room.ref - the generator's seeded path
// trace of this room ON THE EXACT LOBE (lobe_reference.cpp runMirror, run by hand): a matte point's M = E + (1/pi) INT Lin
// A(mu) cos dw (what a card texel and a half hold), every matte vertex by HlmsPbs BRDF_Default's own lobe (Form B's coupled
// diffuse and the GGX specular, lobe.h), the mirror by its delta, R(mu) = F0 A(mu, 0) + B(mu, 0) (BRDF_Default at alpha
// 1e-3 by direct integration) along the mirror direction - no sphere assumption (in a cube with one mirror the matte walls
// do not hold E / (1 - a')). It holds the five matte faces' grid mean of each room (refcells::mirrorGrid) and the mirror
// room's inner-skin cells; the all-matte room's skin is room_bounce_series.ref's (the same room: E 1, rho 0.5).
// THE LAW IS THE RATIO (the lead's ruling): (the matte faces' area mean with the mirror wall) / (the same faces' area mean
// in the all-matte room, the same build, the same frames) within q of the reference's ratio - the room's own residues
// (bounce_series and card_closed_form are declared at 1 - 3.7 q: the lobe tables, the gather's deficit) cancel in it to
// first order. q is the store's quantum at the mirror room's mean (one half-float step) as a fraction of it. The
// reference's Monte Carlo error (the data file's standard error) is printed, held under q / 4.
// DECLARED (REDS-1, the lead's ruling): law (1) at 1.44 q - the ratio +0.0009 under the cards' RGBA16F Indirect/Flat
// layers; under the old R11G11B10F layers it read 0.09-0.68 q, the 6-bit grid's rounding landing well (the two rooms'
// values sit at different offsets on it): the cards' real bias in the mirror room, the matte walls reading the mirror's
// light 0.09 % high, cause unmeasured (the continuation's read in the cards' gather, or the mirror card's diffuse half).
// Law (2), the voxel skin's ratio, at 9-10 q (+0.0065): NOT the cross-cascade deficit (every hit read at c0: +0.0057),
// which is real in the store's LEVEL (the all-matte room 1.5275 -> 1.5865 under that arm) and cancels in the ratio.
// A fixture (the engine alone, one 128 x 128 offscreen view; 10 s budget). Counted in frames.
#include "jahshaka/engine/Engine.h"
#include "jahshaka/engine/GiCards.h"
#include "jahshaka/engine/GiParams.h"
#include "jahshaka/engine/GiStatus.h"
#include "jahshaka/engine/GiVoxels.h"
#include "jahshaka/engine/Materials.h"
#include "jahshaka/engine/Mesh.h"
#include "jahshaka/engine/Published.h"
#include "../../irisgl/tests/support/enginetesthelpers.h"
#include "../../irisgl/lab/ggx_albedo.h"
#include "reference/ref_cells.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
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
const float kE = 1.0f, kRho = 0.5f, kF0 = 0.95f;
const float kHalfX = 4.0f, kHalfZ = 4.0f, kHeight = 4.0f, kThick = 0.3f;
const int kMirrorWall = 4;   // the -z wall (walls[] below)

double quantumOf(double R) { return R > 0.0 ? std::ldexp(1.0, int(std::floor(std::log2(R))) - 10) : 0.0; }

NodeId slab(Scene *s, const Vec3 &centre, const Vec3 &size, bool mirror)
{
    PbrParams p;
    p.albedo = mirror ? Colour(kF0, kF0, kF0) : Colour(kRho, kRho, kRho);
    p.metalness = mirror ? 1.0f : 0.0f;
    p.roughness = mirror ? 0.0f : 1.0f;
    p.emissive = Colour(kE, kE, kE);
    const NodeId n = s->createNode();
    MeshData d = enginetest::unitCubeMesh();
    d.cards = enginetest::boxCards(0.5f);
    s->attachMesh(n, s->createMesh(d), s->createPbrMaterial(p));
    enginetest::poseRegistry()[s][n] = enginetest::NodePose{};
    enginetest::setNodePosition(s, n, centre);
    enginetest::setNodeScale(s, n, size);
    return n;
}

/// THE VOXEL STORE's matte skin (bounce_series' read: cascade 0's covered inner-skin cells off the room's edges, the
/// ROOM-FACING HALF, VOXEL-R13's half store), the mirror's face excluded: each cell's point on its face, its inward
/// normal, its L
struct Skin { std::vector<float> p, in; std::vector<double> L; double cell = 0.0; };
Skin voxelSkin(Scene *s)
{
    Skin r;
    GiVoxelVolume v;
    const float lo[3] = { -kHalfX - 0.5f, -0.5f, -kHalfZ - 0.5f }, hi[3] = { kHalfX + 0.5f, kHeight + 0.5f, kHalfZ + 0.5f };
    if (!s->giVoxelHalves(0, v, lo, hi) || !v.available || v.halfLight.empty()) return r;
    const float cell = v.cell[0];
    r.cell = cell;
    for (int z = 0; z < v.depth; ++z)
        for (int y = 0; y < v.height; ++y)
            for (int x = 0; x < v.width; ++x) {
                const float p[3] = { v.origin[0] + cell * (x + 0.5f), v.origin[1] + cell * (y + 0.5f),
                                     v.origin[2] + cell * (z + 0.5f) };
                float in[3];
                if (!refcells::innerSkin(p, cell, in)) continue;   // (the reference's own predicate)
                if (in[2] > 0.5f) continue;   // the -z face: the mirror's
                // the half whose faces look into the room: axis a's +a half (block 2a + 1) where the inward normal is +a
                const int a = std::fabs(in[0]) > 0.5f ? 0 : std::fabs(in[1]) > 0.5f ? 1 : 2;
                const size_t b = size_t(2 * a + (in[a] > 0.0f ? 1 : 0));
                const float *side = &v.halfLight[(((size_t(z) * v.height + y) * 6u + b) * v.width + x) * 4u];
                const float c = side[3];
                if (!(c > 0.5f)) continue;
                r.p.insert(r.p.end(), { p[0], p[1], p[2] });
                r.in.insert(r.in.end(), { in[0], in[1], in[2] });
                r.L.push_back(double(std::max(std::max(side[0], side[1]), side[2]) / c));
            }
    return r;
}
}   // namespace

int main(int, char **)
{
    // ---- THE REFERENCE (the generator's data files) ------------------------------------------------------------
    refcells::Table mref, bref;
    {
        std::string err;
        if (!refcells::load(std::string(JAH_GI_REFERENCE_DIR) + "mirror_room.ref", mref, err) ||
            !refcells::load(std::string(JAH_GI_REFERENCE_DIR) + "room_bounce_series.ref", bref, err) ||
            !mref.singles.count("G0") || !mref.singles.count("G1")) {
            std::printf("FAIL: the reference: %s\n", err.empty() ? "mirror_room.ref has no grid rows" : err.c_str());
            return 1;
        }
    }
    const double refMean[2] = { mref.singles["G0"].first, mref.singles["G1"].first };
    const double refErr[2] = { mref.singles["G0"].second, mref.singles["G1"].second };
    const double aP = ggxalbedo::coupledLobe(1.0).whole(double(kRho));
    const double refRatio = refMean[1] / refMean[0];
    const double refRatioErr = refRatio * std::sqrt(std::pow(refErr[0] / refMean[0], 2) + std::pow(refErr[1] / refMean[1], 2));
    const double qRel = quantumOf(refMean[1]) / refMean[1];
    std::printf("   the reference (mirror_room.ref): the matte faces' grid mean %.5f +- %.5f all matte, %.5f +- %.5f with the "
                "mirror; the ratio %.5f +- %.5f (q %.5f of it); a' = %.5f (the all-matte Lambertian limit E / (1 - a') = %.5f)\n",
                refMean[0], refErr[0], refMean[1], refErr[1], refRatio, refRatioErr, qRel * refRatio, aP,
                double(kE) / (1.0 - aP));

    // ---- THE ENGINE -----------------------------------------------------------------------------------------------
    std::string err;
    auto engine = Engine::create(enginetest::testEngineConfig("test-gi-mirror-closed-form-ogre.log"), err);
    if (!engine) { std::printf("FAIL: engine create: %s\n", err.c_str()); return 1; }
    Engine *e = engine.get();
    int frames = 1;
    const auto run = [&](int n) { enginetest::frames(e, n); frames += n; };
    double mean[2] = { 0, 0 };
    bool ok[2] = { false, false };
    Skin skin[2];
    for (int room = 0; room < 2; ++room) {
        View *in = e->createOffscreenView("mirror_in", 128, 128, Colour(0, 0, 0), OffscreenContract::StillPicture);
        Scene *s = e->createScene("mirror_closed_form");
        if (!in || !s) { std::printf("FAIL: view/scene\n"); return 1; }
        in->setScene(s);
        if (!enginetest::requireRays(e, "the cards' gather and the continuation are traced")) return 1;
        {
            PostFxDesc fx;
            fx.allowOffscreen = true;
            fx.ssr = 1;
            in->setPostFx(fx);
        }
        float sh[27] = { 0 };
        s->setAmbientSh(sh);   // the black world
        const float t = kThick;
        const bool m = room == 1;
        const NodeId walls[6] = {
            slab(s, Vec3(0.0f, -0.5f * t, 0.0f), Vec3(2.0f * kHalfX + 2.0f * t, t, 2.0f * kHalfZ + 2.0f * t), false),
            slab(s, Vec3(0.0f, kHeight + 0.5f * t, 0.0f), Vec3(2.0f * kHalfX + 2.0f * t, t, 2.0f * kHalfZ + 2.0f * t), false),
            slab(s, Vec3(-kHalfX - 0.5f * t, 0.5f * kHeight, 0.0f), Vec3(t, kHeight + 2.0f * t, 2.0f * kHalfZ + 2.0f * t), false),
            slab(s, Vec3(kHalfX + 0.5f * t, 0.5f * kHeight, 0.0f), Vec3(t, kHeight + 2.0f * t, 2.0f * kHalfZ + 2.0f * t), false),
            slab(s, Vec3(0.0f, 0.5f * kHeight, -kHalfZ - 0.5f * t), Vec3(2.0f * kHalfX + 2.0f * t, kHeight + 2.0f * t, t), m),
            slab(s, Vec3(0.0f, 0.5f * kHeight, kHalfZ + 0.5f * t), Vec3(2.0f * kHalfX + 2.0f * t, kHeight + 2.0f * t, t), false) };
        // inside, from a lower corner up across the room toward the -z wall
        enginetest::testCameraLookAt(in, Vec3(3.0f, 0.8f, 3.0f), Vec3(-3.0f, 2.6f, -3.0f));
        GiParams gi;
        gi.mode = GiMode::Vct;
        gi.quality = GiQuality::High;
        gi.ddgi = GiToggle::On;
        gi.cards = true;
        gi.bounces = true;
        gi.updateBudget = 0;
        if (!s->setGlobalIllumination(gi)) { std::printf("FAIL: GI\n"); return 1; }
        int rest = -1;
        unsigned long long relights = ~0ull, admitted = ~0ull;
        for (int f = 0, quiet = 0; f < 600; ++f) {
            run(1);
            const GiStatus g = s->published().gi;
            const bool still = g.cards.relights == relights && g.cards.admitted == admitted && g.cards.queueLength == 0u;
            relights = g.cards.relights;
            admitted = g.cards.admitted;
            quiet = (!g.cascades.empty() && !g.chainOwed && !g.feedbackOwed && !g.ifdWorking && still) ? quiet + 1 : 0;
            if (quiet >= 30) { rest = f + 1 - quiet; break; }
        }
        double sum = 0.0, lo = 1e30, hi = 0.0;
        size_t n = 0;
        bool seen[6] = { false, false, false, false, false, false };
        refcells::mirrorGrid([&](int k, float px, float py, float pz, float nx, float ny, float nz) {
            const Vec3 p(px, py, pz), nrm(nx, ny, nz);
            CardSample cs;
            if (!s->readCardAt(p, nrm, cs, walls[k]) || !cs.ok || !cs.lit) return;
            const double L = std::max(std::max(double(cs.radiance[0]), double(cs.radiance[1])), double(cs.radiance[2]));
            sum += L;
            lo = std::min(lo, L);
            hi = std::max(hi, L);
            ++n;
            seen[k] = true;
        });
        size_t faces = 0;
        for (int k = 0; k < 6; ++k) faces += (k != kMirrorWall && seen[k]) ? 1u : 0u;
        mean[room] = n ? sum / double(n) : 0.0;
        skin[room] = voxelSkin(s);
        ok[room] = rest >= 0 && faces == 5u;
        std::printf("   ENGINE %s: at rest after %d frames | %zu points on %zu matte faces, the mean %.5f (the reference "
                    "%.5f, %+.3f %%), the texels %.5f .. %.5f\n", m ? "MIRROR room" : "all-matte room", rest, n, faces,
                    mean[room], refMean[room], 100.0 * (mean[room] / refMean[room] - 1.0), n ? lo : 0.0, hi);
        GiParams off;
        off.mode = GiMode::Off;
        s->setGlobalIllumination(off);
        run(2);
        in->setScene(nullptr);
        e->destroyView(in);
        e->destroyScene(s);
        run(2);
    }
    const double ratio = mean[0] > 0.0 ? mean[1] / mean[0] : 0.0;
    std::printf("   THE RATIO: engine %.5f against the reference %.5f: %+.4f (%.2f q; the reference's MC error %.2f q)\n", ratio,
                refRatio, ratio - refRatio, std::fabs(ratio - refRatio) / (qRel * refRatio), refRatioErr / (qRel * refRatio));
    // (2) THE VOXEL STORE - its matte skin fed by the ray tier's SIDES' rays, a reader with no C2 of its own (the probe
    // gathers are the same class; (7) as built read -5.7 % here). A side's ray reads THE CASCADES ALONE at its hit
    // (rq_voxel_sides.comp). THE RATIO, as (1): the skin's mean in the mirror room / in the all-matte room, against the
    // lobe-true reference's ratio AT THE SKIN's OWN CELLS (mirror_room.ref's cells over the mirror room's skin,
    // room_bounce_series.ref's over the all-matte room's) - the store's own residue (its lobe a_v, read from the all-matte
    // room and printed) cancels in it to first order. DECLARED, PRINTED (the
    // lead's ruling, 2026-10-29): the voxel skin's ratio reads +0.60 % (9.8 q) over its reference with the directional
    // re-emission (+0.36 %, 5.9 q, with a Lambertian one) - THE VOXEL ROUTE's CROSS-CASCADE RESIDUE, REDS-1's: cascade 0
    // holds no cell within 1.5 m of the mirror, the excess grows with the mirror a face sees (floor / ceiling +0.60 %,
    // the +-x walls +0.32 %, the +z wall facing it +0.90 %) - a mirror lengthens the paths, so a side's continued ray is
    // answered by a coarser cascade whose deficit differs from c0's. (7) as built read -5.7 % here (a black mirror), the
    // fix +0.6 %; REDS-1's c0-clamped arm measures the residue.
    double vox[2] = { 0, 0 }, voxRef[2] = { 0, 0 }, voxVar[2] = { 0, 0 }, aV = 0.0;
    size_t voxMissing = 0;
    for (int room = 0; room < 2; ++room) {
        for (const double L : skin[room].L) vox[room] += L;
        vox[room] = skin[room].L.empty() ? 0.0 : vox[room] / double(skin[room].L.size());
        // the reference at the room's own skin cells: the mirror room's by mirror_room.ref, the all-matte room's by
        // room_bounce_series.ref (the same room); the mean's error from each cell's (independent paths)
        for (size_t i = 0; i < skin[room].L.size(); ++i) {
            refcells::Key key;
            double M = 0.0, b = 0.0;
            const float *p = &skin[room].p[3 * i], *in = &skin[room].in[3 * i];
            const bool found = room ? refcells::mirrorKey(p, in, skin[room].cell, key) && mref.find(skin[room].cell, key, M, b)
                                    : refcells::boxKey(p, in, skin[room].cell, key) && bref.find(skin[room].cell, key, M, b);
            if (!found) { ++voxMissing; continue; }
            voxRef[room] += M;
            voxVar[room] += b * b;
        }
        const double n = double(std::max<size_t>(skin[room].L.size(), 1u));
        voxRef[room] /= n;
        voxVar[room] /= n * n;
    }
    if (vox[0] > double(kE)) aV = 1.0 - double(kE) / vox[0];   // (printed: the store's own lobe, its residue against the BRDF)
    CHECK(voxMissing == 0 && !skin[0].L.empty() && !skin[1].L.empty(),
          "(2) every skin cell of both rooms has its reference cell (the reference's lattice)");
    const double voxRatio = vox[0] > 0.0 ? vox[1] / vox[0] : 0.0, voxRefRatio = voxRef[0] > 0.0 ? voxRef[1] / voxRef[0] : 0.0;
    const double voxErr = voxRefRatio * std::sqrt(voxVar[1] / std::max(voxRef[1] * voxRef[1], 1e-18) +
                                                  voxVar[0] / std::max(voxRef[0] * voxRef[0], 1e-18));
    const double qV = quantumOf(voxRef[1]) / std::max(voxRef[1], 1e-9) * voxRefRatio;
    std::printf("   THE VOXEL STORE (the sides' rays): %zu / %zu skin cells, the voxel's lobe a_v %.5f (all-matte %.5f); the mirror room "
                "%.5f against the reference at its cells %.5f (all-matte %.5f): the ratio %.5f against %.5f +- %.5f (%+.4f, %.2f q)\n",
                skin[0].L.size(), skin[1].L.size(), aV, vox[0], vox[1], voxRef[1], voxRef[0], voxRatio, voxRefRatio, voxErr,
                voxRatio - voxRefRatio, qV > 0.0 ? std::fabs(voxRatio - voxRefRatio) / qV : 0.0);
    CHECK(refRatioErr <= 0.25 * qRel * refRatio && voxErr <= 0.25 * qV,
          "(0) the references' Monte Carlo error under q / 4");
    CHECK(ok[0] && ok[1] && std::fabs(ratio - refRatio) <= qRel * refRatio,
          "(1) A MIRROR WALL CONSERVES ENERGY IN THE STORE: the matte faces' mean, mirror room / all-matte room, within q "
          "of the lobe-true reference's ratio");
    // (2) is PRINTED, DECLARED by the lead (2026-10-29): not asserted, not loosened - see its head above
    std::printf("\ngi.mirror_closed_form: %d frames, %d failure(s)\n", frames, failures);
    return failures ? 1 : 0;
}
