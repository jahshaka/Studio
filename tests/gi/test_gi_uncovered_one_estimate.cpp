// gi.uncovered_one_estimate (OLDWAYS-O1; SPECS/team/architect/DECISION-old-ways-out.md sections 1-3) - AN UNCOVERED
// PIXEL's ONE STORED ESTIMATE IS ITS OWN HISTORY, and it converges to the covered estimate of the same surface.
//
// The screen-probe gather answers a pixel from the probes around it; a pixel whose probes fail the support floor this
// frame is NO SAMPLE (its history holds, its count unchanged) and its cell's ONE twin goes to the unanswered pixel of
// LOWEST HISTORY COUNT (rq_probe_place.comp), so every surface of a cell is served in turn. The irradiance field's
// fallback and the 8 per-pixel rays that answered such a pixel before are deleted: one estimator a pixel.
//
// THE FIXTURE (gi.gather_sliver's room): a 200 m sunlit floor and a 16 m wall 12 m ahead of a camera 8 m up, the field
// off, the environment black; a PILLAR 6 m ahead (x 0.05 .. 1.5 m) - another surface, 6 m off the wall's plane. BLACK
// plates half a metre ahead of the camera cover the view from x = 96 but for two 1-px columns THREE PIXELS APART:
// x = 128 sees the wall, x = 131 the pillar. The two slits share one probe cell (16 px at High) on 13 frames of 16 of
// the grid's jitter, and no uniform probe of that cell sits on either (the plates hold them): the cell asks for its one
// twin and TWO SURFACES want it. THE TRUTH is the same view with no plates (the wall and the pillar probed whole).
// THE LAWS (High: 256 x 256):
//   (1) ONE ESTIMATE, THE SURFACE'S: at rest (held, the rest N = 256 frames long: the measuring door
//       gather.restFrames, as gi.gather_sliver (3)), each slit column's held irradiance - the mean of each pixel's OWN
//       rest samples, n_own of them (rq_probe_integrate.comp restTake; GatherStatus::restSamples, printed) - is within
//       max(1 %, 3 SE) of the same column of the truth, every channel: a same-run comparison, never cross-run equality.
//       THE BAR's DERIVATION (the architect's addendum 1 (3)): the slit shares its cell's one twin with the other slit,
//       so it is sampled on n_own of the N rest frames and its column mean's standard error is SE_full x sqrt(N / n_own),
//       SE_full the error at full sampling. The error is MEASURED from the column itself: its 256 rows lie in 16 probe
//       cell rows; within a cell row the pixels share their twin's samples, across cell rows the twins' rays are separate
//       draws, so the 16 cell-row means of the ratio slit / truth (the truth's row divides out the wall's real gradient)
//       scatter with sd s and SE_own = s / sqrt(16) = SE_full x sqrt(N / n_own). (The filter's taps reach the next cell
//       row's twin, so neighbouring cell rows correlate POSITIVELY and s / sqrt(16) UNDER-states the error: the bar is
//       tighter than 3 SE, never looser.) 3 SE: a bias test at three standard errors; the 1 % floor is a display code.
//       RED with the twin's draw removed (the scan order breaks the tie: at the count's ceiling the two slits tie and
//       the first pixel takes the twin for ever): the other slit stops sampling and its few early samples hold.
//   (2) EVERY SURFACE SERVED BY THE HOLD: at the held frame no slit pixel reached the hold without a rest sample
//       (GatherStatus::starvedDiffuse 0) and none shows the relaxed read (GatherStatus::relaxed 0); THE CONTROL that
//       reads NON-ZERO: on the plated view's first gathered frames (no history yet, the twin on one surface) the
//       relaxed reads are counted (> 0).
// And PRINTED (the claimed red "(perf) the gather's fallback rays cost ~15 ms a frame in motion"; the lead judges it):
// the integrate's GPU ms (the monitor's gather.integrate) and the trace's, the median of 32 frames of a camera trucking
// 1 cm a frame past the plates, 960 x 540 at High. "Rays traced by the integrate = 0" holds by construction: the
// integrate declares no ray query (rq_probe_integrate.comp), so it cannot trace.
// A fixture (the engine alone, offscreen views). Counted in frames.
#include "jahshaka/engine/Engine.h"
#include "jahshaka/engine/GiGather.h"
#include "jahshaka/engine/GiParams.h"
#include "jahshaka/engine/GiStatus.h"
#include "jahshaka/engine/Materials.h"
#include "jahshaka/engine/Published.h"
#include "../support/enginetesthelpers.h"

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
constexpr unsigned kW = 256u, kH = 256u;
constexpr float kEyeY = 8.0f, kPlateDepth = 0.5f, kFovDeg = 60.0f;
constexpr unsigned kSlits[2] = { 128u, 131u };
constexpr unsigned kRestFrames = 256u;
constexpr unsigned kCellPx = 16u, kCellRows = kH / kCellPx;   // (High's probe cell, and the column's cell rows)

NodeId addBox(Scene *s, const Colour &albedo, const Vec3 &pos, const Vec3 &scale)
{
    const NodeId node = s->createNode();
    const MeshId mesh = s->createMesh(enginetest::unitCubeMesh());
    PbrParams p;
    p.albedo = albedo;
    p.metalness = 0.0f;
    p.roughness = 0.9f;
    const MaterialId mat = s->createPbrMaterial(p);
    if (!node || !mesh || !mat || !s->attachMesh(node, mesh, mat)) return 0;
    s->setNodeTransform(node, pos, Quat(), scale);
    return node;
}

/// a pixel BOUNDARY's world x on the plates' plane (the camera at x 0 looking down -z, a square view)
float boundaryX(unsigned b)
{
    return (float(b) / float(kW / 2u) - 1.0f) * kPlateDepth * std::tan(0.5f * kFovDeg * 3.14159265f / 180.0f);
}

void frames(Engine *e, int n, int &count) { enginetest::frames(e, n); count += n; }

/// the room, the pillar, and (plates) the black plates with their two slits; the sun; High, the field off
bool buildScene(Scene *scene, bool plates)
{
    scene->setAmbient(Colour(0, 0, 0), Colour(0, 0, 0));
    const Colour white(0.8f, 0.8f, 0.8f), black(0.0f, 0.0f, 0.0f);
    addBox(scene, white, Vec3(0.0f, -0.1f, -10.0f), Vec3(200.0f, 0.2f, 20.0f));    // the floor, z -20..0
    addBox(scene, white, Vec3(0.0f, 8.0f, -12.1f), Vec3(200.0f, 16.0f, 0.2f));     // the wall, its face at z -12
    addBox(scene, white, Vec3(0.775f, 8.0f, -6.1f), Vec3(1.45f, 16.0f, 0.2f));     // the pillar, its face at z -6
    if (plates) {
        // their FRONT faces on the pixel boundaries 96 | 128, 129 | 131 and 132 | 256 (half a pixel from every centre)
        const float zc = -kPlateDepth - 0.001f, t = 0.002f, h = 0.8f;
        const unsigned edges[3][2] = { { 96u, 128u }, { 129u, 131u }, { 132u, 256u } };
        for (const auto &ab : edges) {
            const float a = boundaryX(ab[0]), b = boundaryX(ab[1]);
            addBox(scene, black, Vec3(0.5f * (a + b), kEyeY, zc), Vec3(b - a, h, t));
        }
    }
    // (the sun from the left: the pillar's shadow falls on the wall 3 m to its right, clear of the slit at x 128)
    enginetest::addDirectionalLight(scene, Vec3(0.287f, -0.766f, -0.575f), 3.0f);
    GiParams gi;
    gi.mode = GiMode::Vct;
    gi.quality = GiQuality::High;
    gi.ddgi = GiToggle::Off;
    gi.bounces = true;
    gi.cards = false;   // the hits read the voxels: the gather's own estimate is the subject
    gi.updateBudget = 0;
    return scene->setGlobalIllumination(gi);
}

struct Run {
    bool ok = false;
    int settle = -1;
    unsigned relaxedFirst = 0u;           ///< (2)'s control: the most relaxed reads on the first gathered frames
    unsigned relaxedHeld = 0u, starvedHeld = 0u;
    double held[2][3] = { { 0, 0, 0 }, { 0, 0, 0 } };
    unsigned heldPixels[2] = { 0u, 0u };
    std::vector<double> rows[2];                       ///< (1)'s SE: each slit column's held rgb, row by row
    double nOwn[2] = { 0.0, 0.0 };                     ///< (1): each slit column's mean own rest samples
    unsigned nOwnMin[2] = { 0u, 0u }, nOwnMax[2] = { 0u, 0u };
};

bool runOnce(Engine *e, bool plates, Run &out, int &count, unsigned stride = 0u)
{
    const char *name = plates ? "uncovered" : stride ? "uncovered_reference" : "uncovered_truth";
    e->setArm("gather.stride", double(stride));   // MEASURING ARM (OLDWAYS-O1): 2 = a probe every other pixel
    View *view = e->createOffscreenView(name, kW, kH, Colour(0, 0, 0), OffscreenContract::StillPicture);
    Scene *scene = e->createScene(name);
    if (!view || !scene) return false;
    view->setScene(scene);
    {
        PostFxDesc fx;   // the chain, so the gather runs
        fx.allowOffscreen = true;
        fx.ssr = 1;
        view->setPostFx(fx);
    }
    CameraDesc cam;
    cam.position = Vec3(0.0f, kEyeY, 0.0f);   // identity: looking down -z
    cam.fovDegrees = kFovDeg;
    cam.nearClip = 0.05f;
    view->setCamera(cam);
    if (!buildScene(scene, plates)) return false;
    // (2)'s control: the first gathered frames, before any pixel has a history
    for (int k = 0; k < 6; ++k) {
        frames(e, 1, count);
        out.relaxedFirst = std::max(out.relaxedFirst, scene->published().gi.gather.relaxed);
    }
    // the GI at rest: the chain owes nothing for 30 frames
    int quiet = 0, f = 0;
    for (; f < 900 && quiet < 30; ++f) {
        frames(e, 1, count);
        const GiStatus g = scene->published().gi;
        quiet = !g.chainOwed && !g.feedbackOwed ? quiet + 1 : 0;
    }
    out.settle = quiet >= 30 ? f - quiet : -1;
    // (1)(2): the rest mean, held - its picture read back
    e->setArm("gather.irradianceReadback", 1.0);
    e->setArm("gather.restFrames", double(kRestFrames));
    int held = 0;
    for (int k = 0; k < int(kRestFrames) + 120 && held < 4; ++k) {
        frames(e, 1, count);
        const GatherStatus &gs = scene->published().gi.gather;
        held = gs.restFrames > kRestFrames + 1u ? held + 1 : 0;
    }
    const GatherStatus &gs = scene->published().gi.gather;
    out.relaxedHeld = gs.relaxed;
    out.starvedHeld = gs.starvedDiffuse;
    const bool counted = gs.restSamples.size() == size_t(kW) * kH;
    if (held >= 4 && gs.irradiance.size() == size_t(kW) * kH * 4u)
        for (int s = 0; s < 2; ++s) {
            out.nOwnMin[s] = ~0u;
            for (unsigned y = 0; y < kH; ++y) {
                const size_t p = size_t(y) * kW + kSlits[s];
                for (int c = 0; c < 3; ++c) {
                    out.held[s][c] += gs.irradiance[p * 4u + size_t(c)];
                    out.rows[s].push_back(gs.irradiance[p * 4u + size_t(c)]);
                }
                ++out.heldPixels[s];
                const unsigned n = counted ? gs.restSamples[p] : 0u;
                out.nOwn[s] += double(n) / double(kH);
                out.nOwnMin[s] = std::min(out.nOwnMin[s], n);
                out.nOwnMax[s] = std::max(out.nOwnMax[s], n);
            }
            for (int c = 0; c < 3; ++c) out.held[s][c] /= std::max(double(out.heldPixels[s]), 1.0);
        }
    e->setArm("gather.irradianceReadback", 0.0);
    e->setArm("gather.restFrames", 0.0);
    e->setArm("gather.stride", 0.0);
    out.ok =out.settle >= 0 && held >= 4 && counted;
    e->destroyView(view);
    e->destroyScene(scene);
    return out.ok;
}

/// THE PRICE IN MOTION: the integrate's and the trace's GPU ms, the median of 32 frames of a camera trucking 1 cm a frame
/// past the plates (960 x 540, High)
void priceInMotion(Engine *e, int &count, float &integrateMs, float &traceMs)
{
    integrateMs = traceMs = -1.0f;
    View *view = e->createOffscreenView("uncovered_price", 960u, 540u, Colour(0, 0, 0), OffscreenContract::StillPicture);
    Scene *scene = e->createScene("uncovered_price");
    if (!view || !scene) return;
    view->setScene(scene);
    PostFxDesc fx;
    fx.allowOffscreen = true;
    fx.ssr = 1;
    view->setPostFx(fx);
    CameraDesc cam;
    cam.position = Vec3(0.0f, kEyeY, 0.0f);
    cam.fovDegrees = kFovDeg;
    cam.nearClip = 0.05f;
    view->setCamera(cam);
    if (!buildScene(scene, true)) return;
    frames(e, 8, count);
    {
        enginetest::GpuTimingWindow window(e);
        std::vector<float> integ, trace;
        for (int k = 0; k < 40; ++k) {
            cam.position = Vec3(0.01f * float(k), kEyeY, 0.0f);
            view->setCamera(cam);
            frames(e, 1, count);
            const GatherStatus &gs = scene->published().gi.gather;
            if (k < 8) continue;
            if (gs.integrateMs >= 0.0f) integ.push_back(gs.integrateMs);
            if (gs.traceMs >= 0.0f) trace.push_back(gs.traceMs);
        }
        const auto median = [](std::vector<float> &v) {
            if (v.empty()) return -1.0f;
            std::sort(v.begin(), v.end());
            return v[v.size() / 2u];
        };
        integrateMs = median(integ);
        traceMs = median(trace);
    }
    e->destroyView(view);
    e->destroyScene(scene);
}
}  // namespace

int main()
{
    std::string err;
    const auto cfg = enginetest::testEngineConfig("test-gi-uncovered-one-estimate-ogre.log");
    auto engine = Engine::create(cfg, err);
    if (!engine) { std::printf("FAIL: engine create: %s\n", err.c_str()); return 1; }
    Engine *e = engine.get();
    int count = 1;

    Run sl, tr;
    const bool okS = runOnce(e, true, sl, count);
    const bool okT = runOnce(e, false, tr, count);
    std::printf("   the plated view: GI at rest in %d frames | the truth (no plates): %d frames\n", sl.settle, tr.settle);
    CHECK(okS && okT, "both views came to rest and were read");
    const char *what[2] = { "x 128 (the wall)", "x 131 (the pillar)" };
    bool within = okS && okT;
    for (int s = 0; s < 2 && okS && okT; ++s) {
        // (1)'s SE, per channel: the 16 cell-row means of the row ratio slit / truth, their sd over sqrt(16)
        double worst = 0.0, seOwn[3] = { 0, 0, 0 };
        for (int c = 0; c < 3; ++c) {
            double m[kCellRows] = {}, sum = 0.0, sq = 0.0;
            for (unsigned y = 0; y < kH; ++y)
                m[y / kCellPx] += sl.rows[s][y * 3u + unsigned(c)] / std::max(tr.rows[s][y * 3u + unsigned(c)], 5.9604645e-6) /
                                  double(kCellPx);
            for (double r : m) { sum += r; sq += r * r; }
            const double mean = sum / kCellRows;
            seOwn[c] = std::sqrt(std::max(sq / kCellRows - mean * mean, 0.0) * kCellRows / (kCellRows - 1.0)) /
                       std::sqrt(double(kCellRows));
            const double t = std::max(tr.held[s][c], 5.9604645e-6);
            const double bar = std::max(0.01, 3.0 * seOwn[c]);
            worst = std::max(worst, std::fabs(sl.held[s][c] - tr.held[s][c]) / (bar * t));
        }
        within = within && worst <= 1.0;
        const double n = std::max(sl.nOwn[s], 1e-9);
        std::printf("   (1) the slit at %s, held (the mean of its own rest samples): %.5f %.5f %.5f against its truth "
                    "%.5f %.5f %.5f (%u px) | n_own %.1f (%u..%u) of N %u | SE_full %.3f %% (green), so SE at n_own "
                    "%.3f %% | %.2f of the bar max(1 %%, 3 SE)\n", what[s], sl.held[s][0], sl.held[s][1], sl.held[s][2],
                    tr.held[s][0], tr.held[s][1], tr.held[s][2], sl.heldPixels[s], sl.nOwn[s], sl.nOwnMin[s],
                    sl.nOwnMax[s], kRestFrames, 100.0 * seOwn[1] * std::sqrt(n / double(kRestFrames)), 100.0 * seOwn[1],
                    worst);
    }
    CHECK(within, "(1) ONE ESTIMATE, THE SURFACE'S: each slit column's held irradiance within max(1 %, 3 SE at its own "
                  "rest samples) of the same column of the plate-free view");
    // MEASURING ARM (OLDWAYS-O1, the lead's ruling 2026-12-11): whose bias - the sample's or the truth's interpolation.
    // The converged reference: the plate-free view with a probe every 2 px (gather.stride's floor), the same rest.
    {
        Run rf;
        const bool okR = runOnce(e, false, rf, count, 2u);
        std::printf("   ARM the reference (stride 2): at rest in %d frames, read %d\n", rf.settle, okR ? 1 : 0);
        for (int s = 0; s < 2 && okS && okT && okR; ++s) {
            double seR[3] = { 0, 0, 0 }, worstR = 0.0;
            for (int c = 0; c < 3; ++c) {
                double m[kCellRows] = {}, sum = 0.0, sq = 0.0;
                for (unsigned y = 0; y < kH; ++y)
                    m[y / kCellPx] += sl.rows[s][y * 3u + unsigned(c)] /
                                      std::max(rf.rows[s][y * 3u + unsigned(c)], 5.9604645e-6) / double(kCellPx);
                for (double r : m) { sum += r; sq += r * r; }
                const double mean = sum / kCellRows;
                seR[c] = std::sqrt(std::max(sq / kCellRows - mean * mean, 0.0) * kCellRows / (kCellRows - 1.0)) /
                         std::sqrt(double(kCellRows));
                const double t = std::max(rf.held[s][c], 5.9604645e-6);
                worstR = std::max(worstR, std::fabs(sl.held[s][c] - rf.held[s][c]) / (std::max(0.01, 3.0 * seR[c]) * t));
            }
            const auto pct = [](double a, double b) { return 100.0 * (a - b) / std::max(b, 5.9604645e-6); };
            std::printf("   ARM %s green: uncovered %.5f | truth %.5f | reference %.5f || miss (unc-truth) %+.3f %% | "
                        "truth off ref %+.3f %% | unc off ref %+.3f %% | SE at n_own vs ref %.3f %% | %.2f of the bar vs ref\n",
                        what[s], sl.held[s][1], tr.held[s][1], rf.held[s][1], pct(sl.held[s][1], tr.held[s][1]),
                        pct(tr.held[s][1], rf.held[s][1]), pct(sl.held[s][1], rf.held[s][1]), 100.0 * seR[1], worstR);
            std::printf("   ARM %s rgb: uncovered %.5f %.5f %.5f | truth %.5f %.5f %.5f | reference %.5f %.5f %.5f\n",
                        what[s], sl.held[s][0], sl.held[s][1], sl.held[s][2], tr.held[s][0], tr.held[s][1],
                        tr.held[s][2], rf.held[s][0], rf.held[s][1], rf.held[s][2]);
        }
    }
    std::printf("   (2) relaxed reads: %u on the first frames (the control), %u at the hold | starved at the hold %u\n",
                sl.relaxedFirst, sl.relaxedHeld, sl.starvedHeld);
    CHECK(okS && sl.relaxedFirst > 0u, "(2) THE CONTROL: the relaxed reads are counted on the first gathered frames");
    CHECK(okS && sl.relaxedHeld == 0u && sl.starvedHeld == 0u,
          "(2) EVERY SURFACE SERVED BY THE HOLD: no pixel reached the hold without a rest sample, none shows the relaxed read");

    float integ = -1.0f, trace = -1.0f;
    priceInMotion(e, count, integ, trace);
    std::printf("   THE PRICE IN MOTION (960 x 540, High, the median of 32 frames): gather.integrate %.4f ms, gather.trace "
                "%.4f ms\n", double(integ), double(trace));

    std::printf("\nframes %d\n%s (%d failure%s)\n", count, failures ? "FAILED" : "PASSED", failures,
                failures == 1 ? "" : "s");
    return failures ? 1 : 0;
}
