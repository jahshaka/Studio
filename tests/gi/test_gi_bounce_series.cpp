// gi.bounce_series (PHOTON-7 stage 4; SPECS/PHOTON_7_SPEC.md stage 4) — THE BOUNCES CONVERGE BY FEEDBACK TO THE SERIES'
// LIMIT, read in the voxel STORE (Scene::giVoxelLight, the total alone - the view's gather, the field and the picture
// are not read).
//
// A SEALED 8 x 4 x 8 m room (0.3 m slabs, every seam overlapped) whose inner walls EMIT a uniform radiance E and
// reflect with albedo rho = 0.5 at roughness 1 under a uniform sky of radiance S (setAmbientSh's constant band - what
// an escaping cone sees; no lamp): a wall voxel's surface radiance is
//     L = E + a' ( (1 - e) L + e S )
// (a' the surface's WHOLE lobe's re-emission of what it gathers - Form B's rho (1 - Es-bar) + Es-bar = 0.5095 at rho 0.5,
// roughness 1: irisgl/lab/ggx_albedo.h's CoupledLobe - and e the share of the voxel's gather - its sides' TLAS rays -
// that ESCAPES the sealed room), so  L = ( E + a' e S ) / ( 1 - a' (1 - e) ).
// THREE ARMS a tier, each a fresh room run to the feedback's rest:
//   MAIN (E 1, S 0) - the series' limit E / (1 - a'(1 - e));
//   THE SKY-LEAK ARM (E 0, S 1) - the escape share it MEASURES: L_sky = a' e S / (1 - a'(1 - e)), so
//       e = L_sky (1 - a') / (a' (S - L_sky)), per cascade (printed);
//   THE OPERATOR'S OWN ARM (E 1, S = S* = E / (1 - a')) - the sky held at the room's answer, so an escaping cone sees what
//       the walls would: the store converges to S* whatever e is.
// THE LAWS, per tier (Low, Medium, High, Epic), each on cascade 0's inner-wall voxels (covered, a cell inside the
// room's faces, a metre from its edges), surface radiance = the store's total over its coverage:
//   (1) FEEDBACK = A 64-PASS JACOBI WITHIN ONE CODE (main arm): the feedback run to its rest (no brick active) against 64
//       Jacobi passes of cascade 0 from its direct term (the measuring door gi.bounceJacobi set to 1, 64 frames: the outer
//       cascades are not forced - they resume only where cascade 0, read by their short rays, moves, and are back at
//       their rest with it - so both answers are fixed points of one operator), every voxel within 1 % of the
//       Jacobi's radiance - the stop law's own bound (a brick stops once the tail of its series is under a code); the
//       door is seen to run (every brick of cascade 0 that can move a frame, no outer cascade forced);
//   (2) THE SERIES' LIMIT WITH NO ESCAPE (PHOTON-7 10-3 R12: physics, not a picked 3 % around a measured e): a sealed
//       room escapes nothing, so the reference is the room's LOBE-TRUE fixed point (GATHER-TRUTH-1 stage 0:
//       irisgl/tests/gi/reference/room_bounce_series.ref, the transport on the exact lobe per cell of the store's grid, -0.136 ..
//       +0.028 % of the Lambertian E / (1 - a'), a' the material's WHOLE lobe: the coupled diffuse's rho (1 - Es-bar) + the
//       dielectric's 4 % specular layer Es-bar) over the voxels read - the Jacobi within ONE STORE STEP of it
//       (2^(floor(log2 L) - 10)), the feedback within that and its stop law's code. The voxels are read on their ROOM-FACING side (the preflight's W3: a two-sided voxel's light is its
//       two sides' mean, which averaged the void-lit outer face in - the old "escape": now c0 e = 0.000 exactly).
//       DECLARED RED (OPEN_REDS, plan 1.6): on the gather the Jacobi reads -0.363 % of the limit at High and Epic, 5.92 q
//       (ROUTE-ROWS-1 stage 2, 2026-11-29). REDS-1 fixed three causes: the diffuse lobe's fit to Ogre's DFG
//       table (closed form now), the RGBA8 albedo volume (0.5 stored 0.498039; RGBA16_UNORM now) and the truncating
//       half-float store (rounded now). Two remain, measured: HIDDEN FACES at the overlapped seams (buried pieces at L
//       = E in the walls' edge strips, 2 % dark; a butted room is worse, its contact faces) and the voxel route's
//       gather deficit WITHOUT hidden faces (one closed shell room: a' 0.369896 against 0.371728, -0.29 % of the
//       limit) - both the voxel route's next spec. (The specular input is exact: a white rough metal room re-emits
//       0.99812 of its own stored material, the dielectric 0.99815 - the old "-11 % specular" was a subtraction.)
//   (2b) THE OPERATOR'S ARM AT THE SAME LIMIT (E 1, S = S*): with no escape the sky is never seen, so its store holds
//       (2)'s limit whatever S is, within a step and the stop law's code;
//   (2c) THE INJECTION ALONE (R12): the bounces off, the inner walls hold E within a store step (measured 1.000000);
//   (3) THE FEEDBACK STOPS: the chain owes nothing at its rest (its brick-passes printed; the old "fewer than the
//       Jacobi's 64 a brick" could not fail - 1.2-2.1 a brick - and is DELETED: the stop and resume rules are (1)'s and
//       (4)'s).
//   (4) A STOPPED BRICK BESIDE A MOVING ONE RESUMES (stage 4's read R3; the main arm's room after its Jacobi and the
//       feedback's rest; High and Epic - see the arm): a lamp
//       of 200 switched on 0.5 m over the floor's centre at the room's rest (range 3 m: only its sphere's bricks are
//       activated, every other brick of the room stopped) moves the light of the walls outside its range by more than a
//       code (counted: the arm fails when nothing outside moves), which can only reach the feedback through the stopped
//       bricks' resume (what their gather sees move, accumulated); at the feedback's rest every inner-wall voxel within
//       one code of a 64-pass Jacobi of the same state - the stop law's bound with the resume's own error in it. RED on
//       the resume's old weight (the centres' distance, one face: 316 voxels over a code, the worst 2.36, no brick of
//       cascade 0 resumed - High). (The coupling is the store's: at 50 the walls outside moved 0.72 codes at most.)
//   (6) A SUSTAINED CHANGE NEVER STARVES CASCADE 0 (PHOTON-7 stage 5's read A2: the outermost-first spend of the frame's
//       relight count gave the outer cascades all of it while every frame's change restarted the rounds): through (5)'s
//       fade - the lamp changing every frame, its sphere meeting every cascade - cascade 0's relight goes round its owed
//       box at least every 2 x lightWorkFrames + 2 frames (its FLOOR share alone pays its volume in 2 x lightWorkFrames;
//       a slab's rounding and the round's own frame the +2);
//   (5) THE SLOW FADE ENDS WHERE THE STEP ENDS (PHOTON-7 stage 4's fix, the lead's bar; High and Epic, after the resume
//       arm): the lamp from 400 to 200 in one frame, and - from kFadeFrom at rest - FADED to 200 linearly over kFadeFrames, slow
//       enough that every inner-wall voxel, inside the range and beyond it, moves under ONE STEP of the half-float store
//       a frame (2^-10 of its value; printed: the end states' difference over the frames); at each arm's rest every
//       inner-wall voxel beyond the lamp's range box within one code of a 64-pass Jacobi of the end state. RED where a
//       slow change is dropped (a move under a step recorded as none never resumes the bricks beyond the range, which
//       stay at the old light).
//   (7) A CARRIED BRICK'S INJECTION REACHES ITS STOPPED NEIGHBOURS (PHOTON-7 stage 5's read A2 (i); High and Epic, after
//       (5)): the lamp FADED from 200 to 400 over kCarryFadeFrames - a sustained change, the floor on - with the test door
//       gi.feedbackCarriedRoute set: a brick its injection moved in a frame is CARRIED that frame (never passed), and
//       the stopped bricks accumulate the selection's carried section alone, so a carried brick's delta is the ONLY
//       route to the stopped bricks beyond the range (a later pass's move is measured from the total the delta
//       already wrote: it never sees the delta). At the rest, every inner-wall voxel beyond the range box within one
//       code of a 64-pass Jacobi of the end state; the arm can fail (the voxels beyond move over a code). RED with the
//       carried section unread (High: 296 voxels over a code, the worst 2.25; the door's other half alone,
//       the passed bricks' moves read, is green either way: under a 120-frame fade the bounces' moves alone resume them).
//   (9) THE FADE NEVER FLIPS A DIRECT TERM'S SIGN (NONDET-1 stage 2; the part `fade`): a voxel's direct term is affine in the
//       lamp with non-negative terms (its halves' cosine, visibility, albedo and the lamp's colour all >= 0, the emissive
//       independent of the lamp), so a relight's relative change of it (the brick mask's word 0, jahBrickChange: |b - a| /
//       max(|a|, |b|)) is at most 1 - 200/400 at the lamp's step and far less a fade frame; OVER 100 % (100 codes) it needs
//       an old and a new term of OPPOSITE signs, which no input makes. Read over the fade and its rest by the detector
//       gi.foreignDetect. RED on the injection's dynamically indexed local arrays on NVIDIA (12 of 14 first fades of a
//       process; the fault is a process's FIRST fade only - a second fresh chain in the same process never showed it, so a
//       run proves one first fade: the miss rate on a broken build is 2 in 14 a row, ~2 % for the two rows together).
//   (8) THE VOXEL SIDES BY TLAS RAYS (PHOTON-7 stage 10, 10-2b; the part `series`, on its sky-leak arm): the voxel sides
//       are gathered by TLAS rays (rq_voxel_sides.comp): the sides' gather ran (its dispatches and sides read back,
//       GiStatus::voxelSides), and the inner-wall voxels of cascades 0 and 1 read under 1 % of the sky (L9's bar; e
//       printed per cascade - no TLAS ray inside the watertight room escapes, and the residue is the hit read's
//       FOOTPRINT: a long ray reads a coarse level, whose texel holds a wall's two sides as one; the coarser cascades'
//       inner-wall cells hold both faces of the 0.3 m walls themselves and are printed only). The TLAS gather's
//       convergence is law (1).
// (A pass-1 reading is never the operator: the outer cascades run first in a frame, so an inner cascade's first pass
// already reads an outer one's bounce.)
// ONE TIER A ROW (gi.bounce_series.<tier>, the argument; none = every tier). A fixture (the engine alone, one small
// offscreen view on the gather; the field and the cards off). Counted in frames. ONE SESSION A TIER (TEST-COST-1 B2, the
// lead's ruling 2026-12-08; run through irisgl/tests/support/session_run.py): `<tier> --session <row> <part>...` runs the tier's
// parts on ONE boot, each a verdict `<row>.<part>` (irisgl/tests/support/session.h), each part as its own row ran it.
#include "jahshaka/engine/Engine.h"
#include "jahshaka/engine/Photon.h"
#include "jahshaka/engine/PhotonStatus.h"
#include "jahshaka/engine/GiVoxels.h"
#include "jahshaka/engine/Materials.h"
#include "jahshaka/engine/Published.h"
#include "../../irisgl/tests/support/enginetesthelpers.h"
#include "../../irisgl/lab/ggx_albedo.h"
#include "../../irisgl/referee/lawline.h"
#include "../../irisgl/tests/support/session.h"
#include "../../irisgl/tests/gi/reference/ref_cells.h"

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <memory>
#include <sstream>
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
const float kE = 1.0f;       // the walls' emission (radiance), the main and the operator's arms
const float kRho = 0.5f;     // their albedo
const float kHalfX = 4.0f, kHalfZ = 4.0f, kHeight = 4.0f, kThick = 0.3f;

// a' = THE WHOLE LOBE's re-emission of a uniform field (Form B, the coupled diffuse: irisgl/lab/ggx_albedo.h derives
// it): rho (1 - Es-bar) + Es-bar - the diffuse share and the dielectric's specular layer, which the store re-emits both
const ggxalbedo::CoupledLobe kLobe = ggxalbedo::coupledLobe(1.0);
const double kA = kLobe.whole(kRho);
const int kCarryFadeFrames = 120;   // (7): a sustained change, the injected bricks carried in their frames
// (5): every inner-wall voxel under a step of the store a frame (printed) - THE FEWEST FRAMES THE LAW NEEDS, DERIVED
// (TEST-COST-1 B2): a voxel's light is affine in the lamp with non-negative terms, L(I) = A + B I (A the walls' own
// emission and its bounces, B >= 0 the lamp's share, (9)'s argument), so a fade from I0 to 200 travels
// |L(I0) - L(200)| / L(200) = (I0 - 200) B / (A + 200 B) <= (I0 - 200) / 200 for EVERY voxel (the bound only where the lamp
// is all its light). THE TRAVEL AS MEASURED reads two STORED values, each the half-float store's rounding of its own
// (round to nearest: a relative error q = 2^-11 at most), so with t = (I0 - 200) / 200 the measured travel is at most
// (t + q (1 + t) + q) / (1 - q) <= t + q (2 + 2 t) (first order; q t^2 far under a code). Under one step of the store
// (2^-10 of the value) a frame for every voxel it needs kFadeFrames > 1024 (t + q (2 + 2 t)) = 1024 t + 1 + t.
// THE TRAVEL (REDS-C9, the lead's rulings 2026-12-08: the same law over a shorter travel, the verdict under its 10 s; the
// store's rounding in the bound, the final read of cf441d982): I0 = 250, t = 1/4 -> kFadeFrames > 256 + 1.25: 258 (the
// travel's bound 0.25122 = 25.12 codes, 0.997 of a step a frame at 258; measured 25.03 codes at 257, 2026-12-08). It ends
// at the resume arm's lamp of 200, so the end state's Jacobi (lj), the step arm and (7) are unchanged. NOT VACUOUS: from
// the 400 -> 200 fade's reading (inside the range 99.57 codes, beyond it 83.87) the same affine law gives 24.9 codes inside
// and 21.0 beyond at 250 -> 200 (measured 25.03 / 21.00) - a sub-step move every frame, and a dropped one leaves the voxels
// beyond the range ~21 codes from their Jacobi against the bar of one.
const float kFadeFrom = 250.0f;
const int kFadeFrames = 258;

NodeId slab(Scene *s, const Vec3 &centre, const Vec3 &size, float emission)
{
    PbrParams p;
    p.albedo = Colour(kRho, kRho, kRho);
    p.roughness = 1.0f;
    p.emissive = Colour(emission, emission, emission);
    const NodeId n = s->createNode();
    s->attachMesh(n, s->createMesh(enginetest::unitCubeMesh()), s->createPbrMaterial(p));
    enginetest::setNodePosition(s, n, centre);
    enginetest::setNodeScale(s, n, size);
    return n;
}

struct Reading {
    bool ok = false;
    size_t voxels = 0;
    double mean = 0.0;
    std::vector<float> L;   // the selected voxels' surface radiance (the brightest channel), in selection order
    std::vector<float> pos, in;   // (each voxel's centre and its face's inward normal: its reference cell's key)
};

/// A cascade's inner-wall voxels: centred within one of its cells inside a face of the room, a metre from its edges, their
/// ROOM-FACING HALF covered (k > 0.5); L = that half's light / its coverage (the half store is premultiplied by k).
Reading read(Scene *s, int cascade = 0)
{
    Reading r;
    GiVoxelVolume v;
    if (!s->giVoxelLight(cascade, v) || !v.available || v.halfLight.empty()) return r;
    const float cell = v.cell[0];
    for (int z = 0; z < v.depth; ++z)
        for (int y = 0; y < v.height; ++y)
            for (int x = 0; x < v.width; ++x) {
                const float p[3] = { v.origin[0] + cell * (x + 0.5f), v.origin[1] + cell * (y + 0.5f),
                                     v.origin[2] + cell * (z + 0.5f) };
                // the inner skin, a metre from every edge of the face it is on (refcells::innerSkin: the reference's own
                // predicate) - and THE ROOM-FACING HALF (PHOTON-7 10-3 R12, the preflight's W3; VOXEL-R13's half store): a
                // wall cell read whole would average the outer face (lit by the void) into the inner one - the "escape" the
                // old law measured. The half whose faces look INTO the room is read: on the face's axis, the half looking
                // inward (`in`, the inward normal of the face the cell lies on).
                float in[3];
                if (!refcells::innerSkin(p, cell, in)) continue;
                // (the half store: axis a's -a half at block 2a, its +a half at 2a + 1)
                const int a = std::fabs(in[0]) > 0.5f ? 0 : std::fabs(in[1]) > 0.5f ? 1 : 2;
                const size_t b = size_t(2 * a + (in[a] > 0.0f ? 1 : 0));
                const float *side = &v.halfLight[(((size_t(z) * v.height + y) * 6u + b) * v.width + x) * 4u];
                const float c = side[3];
                if (!(c > 0.5f)) continue;
                const float L = std::max(std::max(side[0], side[1]), side[2]) / c;
                r.L.push_back(L);
                r.pos.insert(r.pos.end(), { p[0], p[1], p[2] });
                r.in.insert(r.in.end(), { in[0], in[1], in[2] });
                r.mean += L;
            }
    r.voxels = r.L.size();
    r.ok = r.voxels > 0;
    if (r.ok) r.mean /= double(r.voxels);
    return r;
}
}   // namespace

int main(int argc, char **argv)
{
    std::string err;
    const auto cfg = enginetest::testEngineConfig("test-gi-bounce-series-ogre.log");
    auto engine = Engine::create(cfg, err);
    if (!engine) { std::printf("FAIL: engine create: %s\n", err.c_str()); return 1; }
    Engine *e = engine.get();
    // NONDET-1's INSTRUMENT: JAH_TEST_ARMS="name=value,name=value" sets measuring arms for the whole process (a measuring
    // run's command line - one binary carries every arm of a side branch). Unset in every gate run.
    if (const char *arms = std::getenv("JAH_TEST_ARMS")) {
        std::stringstream list(arms);
        std::string item;
        while (std::getline(list, item, ',')) {
            const size_t eq = item.find('=');
            if (eq == std::string::npos) continue;
            const std::string name = item.substr(0, eq);
            const double value = std::atof(item.c_str() + eq + 1);
            std::printf("JAH_TEST_ARMS: %s = %g\n", name.c_str(), value);
            e->setArm(name, value);
        }
    }
    int frames = 1;
    const auto run = [&](int n) { enginetest::frames(e, n); frames += n; };
    const GiQuality tiers[4] = { GiQuality::Low, GiQuality::Medium, GiQuality::High, GiQuality::Epic };
    const char *names[4] = { "low", "medium", "high", "epic" };
    // ONE ROOM, ONE ARM: built, its chain run to the feedback's rest (the chain owes nothing for 8 frames in a row, cap
    // 900), its cascades read; the room stays up for the caller and is torn down by `drop`.
    struct Arm {
        View *view = nullptr;
        Scene *scene = nullptr;
        int restFrames = -1;
        GiStatus status;
        std::vector<Reading> cascades;
    };
    // (the store's door downloads every volume of a cascade: an arm reads only the cascades its law needs)
    const auto arm = [&](GiQuality tier, float E, float S, bool everyCascade, bool bounces = true) {
        Arm a;
        a.view = e->createOffscreenView("bounce_series", 64, 64, Colour(0, 0, 0), jahshaka::engine::OffscreenContract::Live);
        a.scene = e->createScene("bounce_series");
        if (!a.view || !a.scene) return a;
        Scene *s = a.scene;
        a.view->setScene(s);
        // THE ROUTE EVERY ARM MEASURES (CODING_RULES section 6, source.testing_rules R16): the gather (every view of a ray
        // scene gathers) over the store, GI paused (updateBudget 0); asserted on the arm's first frame
        enginetest::declareRoutes(a.view, s, enginetest::Routes().gather().store().paused(), "the room");
        float sh[27] = {};
        sh[0] = sh[1] = sh[2] = S;   // a uniform environment of radiance S (Engine.h, setAmbientSh)
        s->setAmbientSh(sh);
        const float w = 2.0f * kHalfX + 2.0f * kThick, d = 2.0f * kHalfZ + 2.0f * kThick;
        slab(s, Vec3(0.0f, -0.5f * kThick, 0.0f), Vec3(w, kThick, d), E);                      // the floor
        slab(s, Vec3(0.0f, kHeight + 0.5f * kThick, 0.0f), Vec3(w, kThick, d), E);             // the ceiling
        slab(s, Vec3(-kHalfX - 0.5f * kThick, 0.5f * kHeight, 0.0f), Vec3(kThick, kHeight + 2.0f * kThick, d), E);
        slab(s, Vec3(kHalfX + 0.5f * kThick, 0.5f * kHeight, 0.0f), Vec3(kThick, kHeight + 2.0f * kThick, d), E);
        slab(s, Vec3(0.0f, 0.5f * kHeight, -kHalfZ - 0.5f * kThick), Vec3(w, kHeight + 2.0f * kThick, kThick), E);
        slab(s, Vec3(0.0f, 0.5f * kHeight, kHalfZ + 0.5f * kThick), Vec3(w, kHeight + 2.0f * kThick, kThick), E);
        enginetest::testCameraLookAt(a.view, Vec3(0.0f, 2.0f, 0.0f), Vec3(0.0f, 2.0f, -3.0f));
        GiParams gi;
        gi.mode = GiMode::Vct;
        gi.quality = tier;
        gi.ddgi = GiToggle::Off;
        gi.cards = false;
        gi.bounces = bounces;
        gi.updateBudget = 0;
        if (!s->setGlobalIllumination(gi)) return a;
        e->waitForAsyncShaders();
        int f = 0, quiet = 0;
        for (; f < 900 && quiet < 8; ++f) {
            run(1);
            const GiStatus g = s->published().gi;
            quiet = (!g.cascades.empty() && !g.chainOwed && !g.feedbackOwed) ? quiet + 1 : 0;
        }
        a.restFrames = quiet >= 8 ? f - quiet : -1;
        a.status = s->published().gi;
        for (size_t c = 0; c < (everyCascade ? a.status.cascades.size() : size_t(1)); ++c) a.cascades.push_back(read(s, int(c)));
        return a;
    };
    const auto drop = [&](Arm &a) {
        if (a.scene) {
            GiParams off;
            off.mode = GiMode::Off;
            a.scene->setGlobalIllumination(off);
            run(2);
            e->destroyScene(a.scene);
        }
        if (a.view) e->destroyView(a.view);
        run(2);
        a = Arm();
    };
    // e FROM THE SKY-LEAK ARM: L_sky = a' e S / (1 - a'(1 - e))  =>  e = L_sky (1 - a') / (a' (S - L_sky)).
    const auto escapeOf = [](double lSky, double S) { return lSky * (1.0 - kA) / (kA * (S - lSky)); };
    const double sStar = kE / (1.0 - kA);
    // ONE TIER A ROW (gi.bounce_series.<tier>: a fixture's 10 s budget, source.row_budget), named by the argument;
    // none = every tier. AND AT HIGH AND EPIC ONE PART A ROW (the second argument; PHOTON-7 stage 7: past the 10 s budget
    // whole): `series` - the sky-leak, main and operator arms and the resume arm, laws (1)-(4); `fade` - the main room to
    // its rest and the resume arm's state rebuilt (unjudged: the lamp arms start from it), then (5)'s FADE arm and (6),
    // which rides on the fade; `lamp` - the same state, then (5)'s STEP arm and (7), the carried route from the step's end
    // (the lamp at 200 at rest - the world the fade also ends in, within (5)'s code). None = every part.
    // ONE PART of the tiers named (the loop below), as its own row ran it
    const auto runPart = [&](const std::string &part) {
    const bool doSeries = part.empty() || part == "series";
    // NONDET-1's INSTRUMENT (`fade` with JAH_TRIALS set by a measuring run's caller; unset in every gate run): the fade's
    // state, then JAH_TRIALS trials in this one process in place of the fade arm, each a FRESH chain (GI off and on: no
    // store carried from the last trial) at the lamp of 400 at rest, the fade over JAH_TRIAL_FRAMES frames to 200, its rest
    // judged by (5)'s own law against the resume arm's Jacobi, and the detector gi.foreignDetect (JAH_FOREIGN_BAR codes)
    // read per cascade, with the rest's digests.
    const bool doTrials = (part.empty() || part == "fade") && std::getenv("JAH_TRIALS") != nullptr;
    const bool doFade = (part.empty() || part == "fade") && !doTrials;
    const bool doStep = part.empty() || part == "lamp";
    const bool doLamp = doFade || doStep || doTrials;
    for (int t = 0; t < 4; ++t) {
        if (argc > 1 && std::string(argv[1]) != names[t]) continue;
        // THE LAW LINES (HARNESS-3 (b); irisgl/referee/lawline.h): <tier>.<law>, the numbers each law below judges
        const auto law = [&](const char *what, double v, const char *unit, const char *op = nullptr, double bar = 0.0) {
            enginetest::lawLine((std::string(names[t]) + "." + what).c_str(), v, unit, op, bar);
        };
        std::printf("\n== %s ==\n", names[t]);
        const auto tierT0 = std::chrono::steady_clock::now();
        const int tierF0 = frames;
        // THE SKY-LEAK ARM: the escape share, per cascade (the series half) - and (8), the voxel sides' TLAS gather on it
        std::vector<double> esc, skyL;
        if (doSeries) {
        Arm sky = arm(tiers[t], 0.0f, 1.0f, true);
        if (!sky.scene || sky.cascades.empty() || !sky.cascades[0].ok) {
            CHECK(false, "the sky-leak arm's room and store");
            drop(sky);
            continue;
        }
        CHECK(sky.restFrames >= 0, "the sky-leak arm comes to rest");
        std::printf("   the sky-leak arm (E 0, S 1) at rest in %d frames: the ESCAPE e per cascade (a' %.4f):", sky.restFrames,
                    kA);
        size_t inner = 0, lit = 0;
        double peak01 = 0.0;   // (8): the brightest inner-wall voxel of cascades 0 and 1
        for (size_t c = 0; c < sky.cascades.size(); ++c) {
            const Reading &r = sky.cascades[c];
            esc.push_back(r.ok ? escapeOf(r.mean, 1.0) : -1.0);
            skyL.push_back(r.ok ? r.mean : -1.0);
            double cp = 0.0;
            for (float L : r.L) cp = std::max(cp, double(L));
            if (c < 2u) {
                inner += r.voxels;
                for (float L : r.L) lit += L != 0.0f ? 1u : 0u;
                peak01 = std::max(peak01, cp);
            }
            std::printf("  c%zu %.3f (L %.4f, the brightest %.6g, cell %.3f m)", c, esc.back(), r.mean, cp,
                        double(sky.status.cascades[c].cell));
        }
        std::printf("\n");
        const GiStatus::VoxelSideCounts vs = sky.status.voxelSides;
        std::printf("   (8) the sides' TLAS gather: %llu dispatches, %llu rays - %llu cards, %llu cascades, %llu back "
                    "faces, %llu no sample, %llu sky; %llu sides (%llu with no sample), %llu waits\n",
                    vs.dispatches, vs.rays, vs.card, vs.voxel, vs.backFaces, vs.noSample, vs.sky, vs.sides,
                    vs.emptySides, vs.waits);
        CHECK(vs.dispatches > 0ull && vs.sides > 0ull && vs.waits == 0ull,
              "(8) the voxel sides' TLAS gather ran (its counts read back, no pass waited)");
        std::printf("   (8) cascades 0 and 1: %zu inner-wall voxels, %zu lit at all, the brightest %.6g (%.4f %% of the sky)\n",
                    inner, lit, peak01, 100.0 * peak01);
        law("ray_inner_peak", 100.0 * peak01, "%sky", "<", 1.0);
        CHECK(inner > 0u && peak01 < 0.01,
              "(8) no inner-wall voxel of cascades 0 and 1 reads 1 % of the sky (no TLAS ray inside the watertight room "
              "escapes)");
        drop(sky);
        }

        // THE MAIN ARM: the feedback to its rest, then the 64-pass Jacobi
        Arm m = arm(tiers[t], kE, 0.0f, false);
        if (!m.scene || m.cascades.empty() || !m.cascades[0].ok) {
            CHECK(false, "the main arm's room and store");
            drop(m);
            continue;
        }
        const GiStatus atRest = m.status;   // (a copy: the arm is dropped below)
        const unsigned long long passes = atRest.cascades[0].feedbackPasses;
        const unsigned long long bricksRan = atRest.cascades[0].feedbackBricksRan;
        const unsigned bricks0 = atRest.cascades[0].bricks;
        std::printf("   the feedback came to rest in %d frames: cascade 0 ran %llu passes over %llu bricks (%u bricks; %.1f "
                    "brick-passes a brick), %llu stops, %llu resumes, %llu saturated\n", m.restFrames, passes, bricksRan,
                    bricks0, bricks0 ? double(bricksRan) / bricks0 : 0.0, atRest.cascades[0].feedbackStops,
                    atRest.cascades[0].feedbackResumes, atRest.cascades[0].feedbackSaturated);
        if (doSeries) CHECK(m.restFrames >= 0, "THE FEEDBACK STOPS: the chain owes nothing at its rest");
        const Reading fb = m.cascades[0];
        // THE LAMP PART STARTS FROM THE MAIN ARM's OWN FEEDBACK REST (V2 plan 0.2, the lead's ruling 2026-11-21: the row
        // read 10.8 s against the fixture's 10 s): the Jacobi-64 below and its tail to rest are the SERIES' laws ((1)-(3):
        // j64 and the door's count are judged under doSeries only) - the STEP arm's laws (5) and (7) are judged against the
        // resume arm's OWN Jacobi (lj, the lamp at 200), and the room at the feedback's rest has every brick stopped, which
        // is all the resume arm asks. So `lamp` alone skips them, and its resume arm reads the feedback's rest (fb) where the
        // series reads the Jacobi's (j64: the voxel set's count, the moved-voxel prints). Gated on part "lamp" ONLY: the
        // series and the fade (NONDET-1's) run every call they ran before, in the same order.
        const bool lampOnly = part == "lamp";
        Reading j64 = fb;
        if (!lampOnly) {
        // THE JACOBI OVER CASCADE 0 (the door set to 1): restarted from its direct term, every brick a pass a frame, the
        // outer cascades holding their state - the feedback's rest, so cascade 0's two answers are fixed points of one
        // operator.
        e->setArm("gi.bounceJacobi", 1.0);
        run(56);   // the arm latches at the frame's top: its first frame restarts from the direct term, then a pass a frame
        const GiStatus doorLate = m.scene->published().gi;   // (the door's last 8 frames: their books, below)
        run(8);
        const GiStatus doorEnd = m.scene->published().gi;
        j64 = read(m.scene);
        e->setArm("gi.bounceJacobi", 0.0);
        run(2);
        // THE DOOR RAN (the arm can fail): cascade 0 ran EVERY BRICK THAT CAN MOVE a frame through the window (its books
        // land a few frames late: 56 of the 64 at least), and the cascades outside it were NOT FORCED. THE MOVABLE BRICKS
        // (derived from the door's PRE, PhotonBrickFeedback_cs.glsl mode 1): the door meets every brick of cascade 0 each
        // pass (act.all); a met brick starts unless it is stopped and CANNOT MOVE (its last pass found no voxel re-emitting:
        // word 5, the sensitivity, 0, no pass pending - its pass would write its direct term alone, which its injection
        // already wrote), and such a brick is counted refused (args [16]: GiStatus feedbackRefused, per reading). So every
        // door pass splits cascade 0 into the bricks active (each passed: the door lifts the budget) and the refused ones:
        // movable = bricks - refused a pass. The refused a pass is read from the door's OWN books over its last 8 frames
        // (every reading landed there is a door pass's: the books lag under 8 frames), divided by the readings that landed
        // (feedbackReadings) - so the door's run is jRan >= 56 x movable, its floor as before. The door forces the innermost
        // N alone (PhotonGi.cpp runFeedback: act.all = forceAll && i < forceInner). An outer cascade still RESUMES by its own
        // rule when what its gather sees moves: its voxel sides' TLAS rays read the store by their footprint (the mip whose
        // texel is that wide: jah_rq_hit_radiance.glsl, THE CURRENCY IS THE FOOTPRINT), so a short ray of cascade 1 reads
        // cascade 0, which the door restarted. The bar is the forced pass's own floor: an outer cascade forced would run
        // 56 brick-passes a brick at least, a resume-only one far fewer (High, measured: 2,231 over cascade 1's 4,096 bricks).
        const GiStatus afterJ = m.scene->published().gi;
        const unsigned long long jRan = afterJ.cascades[0].feedbackBricksRan - bricksRan;
        const unsigned long long outerRan =
            afterJ.cascades.size() > 1 ? afterJ.cascades[1].feedbackBricksRan - atRest.cascades[1].feedbackBricksRan : 0ull;
        const unsigned bricks1 = atRest.cascades.size() > 1 ? atRest.cascades[1].bricks : 0u;
        const unsigned long long lateReadings =
            doorEnd.cascades[0].feedbackReadings - doorLate.cascades[0].feedbackReadings;
        const double refusedPass = lateReadings ? double(doorEnd.cascades[0].feedbackRefused -
                                                         doorLate.cascades[0].feedbackRefused) / double(lateReadings)
                                                : 0.0;
        const double ranPass = lateReadings ? double(doorEnd.cascades[0].feedbackBricksRan -
                                                     doorLate.cascades[0].feedbackBricksRan) / double(lateReadings)
                                            : 0.0;
        const double movable0 = double(bricks0) - refusedPass;
        std::printf("   the door's last 8 frames: %llu readings, %.1f bricks refused a pass (cannot move), %.1f ran a pass: "
                    "%.1f movable of cascade 0's %u bricks\n", lateReadings, refusedPass, ranPass, movable0, bricks0);
        std::printf("   the Jacobi's window: cascade 0 ran %llu brick-passes (%.1f a movable brick), cascade 1 %llu (%.2f a "
                    "brick)\n", jRan, movable0 > 0.0 ? double(jRan) / movable0 : 0.0, outerRan,
                    bricks1 ? double(outerRan) / bricks1 : 0.0);
        if (doSeries)
            CHECK(lateReadings > 0ull && movable0 > 0.0 && double(jRan) >= 56.0 * movable0 && outerRan < 56ull * bricks1,
                  "the Jacobi door ran every movable brick of cascade 0 a frame and forced no outer cascade");
        }
        // (4) THE RESUME ARM: a lamp over the floor's centre, the room at its rest (the Jacobi's tail stopped first, so
        // every brick the lamp's sphere does not activate is STOPPED) - at the ray tiers' chain only (High, Epic: 128^3, a
        // 0.625 m brick); at Low and Medium (64^3, 1.25 m bricks) the walls a brick outside the range sit at the room's own
        // walls and the lamp moves none of them by a code (Medium 0.07 at a lamp of 500, range 2): the arm could not fail.
        size_t lampOver = 0, lampMovedOutside = 0, lampMovedAll = 0;
        double lampMeanBefore = 0.0, lampMeanAfter = 0.0, lampOutsideMax = 0.0;
        double lampWorst = 0.0;
        int lampRest = -1;
        bool lampOk = false;
        const bool lampArm = tiers[t] == GiQuality::High || tiers[t] == GiQuality::Epic;
        NodeId lampNode = 0;
        std::vector<char> outside;
        Reading lj;   // the resume arm's Jacobi (the lamp at 200): the fade's start
        if (lampArm) {
            for (int f = 0, quiet = 0; !lampOnly && f < 900 && quiet < 8; ++f) {   // the Jacobi's tail to its rest (none run: lamp)
                run(1);
                const GiStatus g = m.scene->published().gi;
                quiet = (!g.chainOwed && !g.feedbackOwed) ? quiet + 1 : 0;
            }
            const float lampY = 0.5f, lampRange = 3.0f;
            lampNode = m.scene->createNode();
            const NodeId lamp = lampNode;
            LightDesc ld;
            ld.type = LightType::Point;
            ld.colour = Colour(1.0f, 1.0f, 1.0f);
            ld.intensity = 200.0f;
            ld.range = lampRange;
            m.scene->setNodeTransform(lamp, Vec3(0.0f, lampY, 0.0f), Quat(), Vec3(1, 1, 1));
            m.scene->setLight(lamp, ld);
            const GiStatus before = m.scene->published().gi;
            int f = 0, quiet = 0;
            for (; f < 900 && quiet < 8; ++f) {
                run(1);
                const GiStatus g = m.scene->published().gi;
                quiet = (!g.chainOwed && !g.feedbackOwed) ? quiet + 1 : 0;
            }
            lampRest = quiet >= 8 ? f - quiet : -1;
            const GiStatus after = m.scene->published().gi;
            for (size_t c = 0; c < after.cascades.size() && c < before.cascades.size(); ++c)
                std::printf("   the resume arm's cascade %zu: %llu passes, %llu bricks run, %llu stops, %llu resumes, %llu carried, "
                            "the relight carried %llu frames\n", c,
                            after.cascades[c].feedbackPasses - before.cascades[c].feedbackPasses,
                            after.cascades[c].feedbackBricksRan - before.cascades[c].feedbackBricksRan,
                            after.cascades[c].feedbackStops - before.cascades[c].feedbackStops,
                            after.cascades[c].feedbackResumes - before.cascades[c].feedbackResumes,
                            after.cascades[c].feedbackCarried - before.cascades[c].feedbackCarried,
                            after.cascades[c].relightCarried - before.cascades[c].relightCarried);
            const Reading lf = read(m.scene);
            e->setArm("gi.bounceJacobi", 1.0);
            run(64);
            lj = read(m.scene);
            e->setArm("gi.bounceJacobi", 0.0);
            run(2);
            lampOk = lf.ok && lj.ok && lf.voxels == lj.voxels && lj.voxels == j64.voxels;
            if (lampOk) {
                // the voxels' positions in the selection's order, re-derived to tell the lamp's box from the rest
                GiVoxelVolume v;
                if (m.scene->giVoxelLight(0, v) && v.available) {
                    const float cell = v.cell[0];
                    for (int z = 0; z < v.depth; ++z)
                        for (int y = 0; y < v.height; ++y)
                            for (int x = 0; x < v.width; ++x) {
                                const float p[3] = { v.origin[0] + cell * (x + 0.5f), v.origin[1] + cell * (y + 0.5f),
                                                     v.origin[2] + cell * (z + 0.5f) };
                                const bool inGrown = std::fabs(p[0]) < kHalfX + cell && std::fabs(p[2]) < kHalfZ + cell &&
                                                     p[1] > -cell && p[1] < kHeight + cell;
                                const bool inShrunk = std::fabs(p[0]) < kHalfX - cell && std::fabs(p[2]) < kHalfZ - cell &&
                                                      p[1] > cell && p[1] < kHeight - cell;
                                if (!inGrown || inShrunk) continue;
                                int near = 0;
                                near += std::fabs(p[0]) > kHalfX - 1.0f ? 1 : 0;
                                near += std::fabs(p[2]) > kHalfZ - 1.0f ? 1 : 0;
                                near += (p[1] < 1.0f || p[1] > kHeight - 1.0f) ? 1 : 0;
                                if (near > 1) continue;
                                const size_t i = ((size_t(z) * v.height + y) * v.width + x) * 4u;
                                if (!(v.light[i + 3] > 0.5f)) continue;
                                // outside the lamp's range box, by a brick (the activation's own boxes are whole bricks)
                                const float pad = lampRange + 8.0f * cell;
                                outside.push_back(std::fabs(p[0]) > pad || std::fabs(p[2]) > pad ||
                                                  std::fabs(p[1] - lampY) > pad ? 1 : 0);
                            }
                }
                for (size_t i = 0; i < lf.voxels; ++i) {
                    const double rel = std::fabs(double(lf.L[i]) - double(lj.L[i])) / std::max(double(lj.L[i]), 1e-6);
                    lampWorst = std::max(lampWorst, rel);
                    lampOver += rel > 0.01 ? 1u : 0u;
                    const double moved = std::fabs(double(lj.L[i]) - double(j64.L[i])) / std::max(double(j64.L[i]), 1e-6);
                    if (i < outside.size() && outside[i] && moved > 0.01) ++lampMovedOutside;
                    if (moved > 0.01) ++lampMovedAll;
                    if (i < outside.size() && outside[i]) lampOutsideMax = std::max(lampOutsideMax, moved);
                }
                lampMeanBefore = j64.mean;
                lampMeanAfter = lj.mean;
            }
            std::printf("   the resume arm (a lamp of 200, range %.1f m, %.1f m over the floor): at rest in %d frames - cascade 0 "
                        "resumed %llu bricks, stopped %llu; %zu inner-wall voxels outside its range moved over a code; "
                        "feedback vs Jacobi-64: worst voxel %.3f codes, %zu over one code (moved anywhere %zu; the inner "
                        "walls' mean %.5f -> %.5f; outside, the most moved %.3f codes of %zu); stopped on the operator's "
                        "bound (r never measured): %u before the lamp, %u at its rest\n", lampRange, lampY, lampRest,
                        after.cascades[0].feedbackResumes - before.cascades[0].feedbackResumes,
                        after.cascades[0].feedbackStops - before.cascades[0].feedbackStops, lampMovedOutside,
                        100.0 * lampWorst, lampOver, lampMovedAll, lampMeanBefore, lampMeanAfter, 100.0 * lampOutsideMax,
                        size_t(std::count(outside.begin(), outside.end(), char(1))), before.cascades[0].feedbackOnPrior,
                        after.cascades[0].feedbackOnPrior);
        }
        // (5) THE SLOW FADE: from the lamp at 400 at rest, to 200 in one frame, and - from kFadeFrom at rest - FADED to 200 over
        // kFadeFrames; each arm's rest against a 64-pass Jacobi of the end state (the resume arm's, the lamp at 200) at every
        // inner-wall voxel beyond the lamp's range box (the resume arm's set). The fade is slow enough that every voxel
        // of the room - the bricks inside the range (the sources the bricks beyond resume from) and beyond it - moves
        // under one step of the store a frame (the end states' difference over the frames, printed).
        size_t stepOver = 0, fadeOver = 0, beyond = 0;
        size_t carryOver = 0, carryMoved = 0;
        double carryWorst = 0.0;
        int carryRest = -1;
        unsigned long long fadeSignReadings = 0;   // (9): the direct-term readings of the fade over the sign bar
        unsigned fadeSignCascades = 0;
        bool fadeSignRead = false;
        unsigned long long carryResumes = 0, carryCarried = 0;
        bool carryOk = false;
        int fadeRoundGap = -1, fadeRounds = 0, fadeRoundBound = 0;
        double stepWorst = 0.0, fadeWorst = 0.0, travelBeyond = 0.0, travelInside = 0.0;
        int stepRest = -1, fadeRest = -1;
        bool fadeOk = false;
        if (lampArm && lampOk && doLamp) {
            const auto toRest = [&](int cap) {
                int f = 0, quiet = 0;
                for (; f < cap && quiet < 8; ++f) {
                    run(1);
                    const GiStatus g = m.scene->published().gi;
                    quiet = (!g.chainOwed && !g.feedbackOwed) ? quiet + 1 : 0;
                }
                return quiet >= 8 ? f - quiet : -1;
            };
            const auto setLamp = [&](float intensity) {
                LightDesc ld;
                ld.type = LightType::Point;
                ld.colour = Colour(1.0f, 1.0f, 1.0f);
                ld.intensity = intensity;
                ld.range = 3.0f;
                m.scene->setLight(lampNode, ld);
            };
            toRest(900);   // the resume arm's Jacobi tail (the lamp at 200)
            // THE START of the step and the trials: the lamp at 400, at rest (the fade starts at kFadeFrom, below)
            if (doStep || doTrials) {
                setLamp(400.0f);
                toRest(900);
            }
            if (doTrials) {
                const auto envInt = [](const char *n, int d) { const char *v = std::getenv(n); return v ? std::atoi(v) : d; };
                const int trials = std::max(1, envInt("JAH_TRIALS", 5));
                // (the trials fade 400 -> 200: a travel of 1, so kFadeFrames' derivation gives 1024 x 1 + 1)
                const int fadeFrames = std::max(2, envInt("JAH_TRIAL_FRAMES", 1025));
                const char *barEnv = std::getenv("JAH_FOREIGN_BAR");
                const double bar = barEnv ? std::atof(barEnv) : 50.0;   // (READ-9's bound: a relight moves D by 50 codes at most)
                GiParams gi;
                gi.mode = GiMode::Vct;
                gi.quality = tiers[t];
                gi.ddgi = GiToggle::Off;
                gi.cards = false;
                gi.bounces = true;
                gi.updateBudget = 0;
                int fails = 0, detected = 0, both = 0;
                bool signDumped = false;   // (one sign dump a process)
                // THE INPUTS AT THE FLAGGED VOXEL (the injection's own-voxel inputs, the voxeliser's level 0 and the halves'
                // faces), read back at the sign dump and at the same fade frame of the NEXT trial (the clean control)
                int inC = -1, inFrame = -1;
                size_t inX = 0, inY = 0, inZ = 0, inHalf = 0;
                const auto dumpInputs = [&](const char *tag) {
                    GiVoxelVolume v, hv;
                    const bool okV = m.scene->giVoxelVolume(inC, v), okH = m.scene->giVoxelHalves(inC, hv);
                    if (!okV || !okH || v.width <= 0) {
                        std::printf("     INPUTS %s c%d: no readback\n", tag, inC);
                        return;
                    }
                    const size_t w = size_t(v.width), h = size_t(v.height);
                    const size_t i = (inZ * h + inY) * w + inX, a = inHalf / 2u;
                    const auto q = [&](const std::vector<float> &arr, size_t idx) {
                        static char buf[96];
                        if (arr.size() < 4u * idx + 4u) return std::string("-");
                        std::snprintf(buf, sizeof buf, "(%.6g %.6g %.6g %.6g)", double(arr[4u * idx]), double(arr[4u * idx + 1u]),
                                      double(arr[4u * idx + 2u]), double(arr[4u * idx + 3u]));
                        return std::string(buf);
                    };
                    std::printf("     INPUTS %s c%d voxel (%zu,%zu,%zu) half %zu at world (%.3f, %.3f, %.3f): albedo %s emissive %s "
                                "emitP %s emitN %s covP %s covN %s posP %s posN %s halfSide[%zu] %s halfNormal[%zu] %s\n",
                                tag, inC, inX, inY, inZ, inHalf, double(v.origin[0] + v.cell[0] * (float(inX) + 0.5f)),
                                double(v.origin[1] + v.cell[1] * (float(inY) + 0.5f)), double(v.origin[2] + v.cell[2] * (float(inZ) + 0.5f)),
                                q(v.albedo, i).c_str(), q(v.emissive, i).c_str(), q(v.emitP, i).c_str(), q(v.emitN, i).c_str(),
                                q(v.coverageP, i).c_str(), q(v.coverageN, i).c_str(), q(v.positionP, i).c_str(), q(v.positionN, i).c_str(),
                                a, q(hv.halfSide[a], i).c_str(), a, q(hv.halfNormal[a], i).c_str());
                    for (size_t b = 0; b < 6u; ++b) {
                        const size_t t = ((inZ * h + inY) * 6u + b) * w + inX;
                        std::printf("       half %zu: total %s direct %s\n", b, q(v.halfLight, t).c_str(), q(hv.halfDirect, t).c_str());
                    }
                };
                for (int k = 0; k < trials; ++k) {
                    GiParams off;
                    off.mode = GiMode::Off;
                    m.scene->setGlobalIllumination(off);
                    setLamp(400.0f);   // (the last trial's fade ended at 200: every trial starts at 400, at rest)
                    run(2);
                    m.scene->setGlobalIllumination(gi);
                    e->waitForAsyncShaders();
                    const int buildRest = toRest(900);
                    e->setArm("gi.foreignDetect", bar);
                    const GiStatus g0 = m.scene->published().gi;   // (the feedback's bricks so far: the fade's work below)
                    const unsigned long long fadeStart = m.scene->published().frame;
                    std::printf("     FADE MARK trial %d: the fade begins at engine frame %llu\n", k, fadeStart);
                    std::fflush(stdout);
                    for (int f = 1; f <= fadeFrames; ++f) {
                        setLamp(400.0f - 200.0f * float(f) / float(fadeFrames));
                        run(1);
                        if (f % 100 == 0) {   // (the engine's own log lines - a compile in the frame - fall between these)
                            std::printf("     FADE MARK trial %d: fade frame %d\n", k, f);
                            std::fflush(stdout);
                        }
                        if (signDumped && inC >= 0 && k > 0 && inFrame == f) {
                            dumpInputs("CONTROL (this trial, the same fade frame)");
                            inC = -1;
                        }
                        if (signDumped) continue;
                        const GiStatus gs = m.scene->published().gi;
                        for (size_t c = 0; c < gs.cascades.size() && !signDumped; ++c) {
                            if (!gs.cascades[c].signFirstFrame) continue;
                            signDumped = true;
                            GiVoxelVolume v;
                            if (!m.scene->giVoxelDirect(int(c), v) || v.halfDirect.empty()) {
                                std::printf("     SIGN DUMP c%zu at fade frame %d: no readback\n", c, f);
                                break;
                            }
                            // (the half direct store: ((z * height + y) * 6 + half) * width + x, four floats a texel)
                            float lo = 0.0f;
                            size_t at = 0, negatives = 0, texels = v.halfDirect.size() / 4u;
                            for (size_t t = 0; t < texels; ++t)
                                for (int ch = 0; ch < 3; ++ch) {
                                    const float x = v.halfDirect[4u * t + size_t(ch)];
                                    if (x < 0.0f) ++negatives;
                                    if (x < lo) { lo = x; at = t; }
                                }
                            const size_t w = size_t(v.width), h = size_t(v.height);
                            const size_t x = at % w, rest = at / w, half = rest % 6u, y = (rest / 6u) % h, z = rest / 6u / h;
                            const size_t bw = (w + 7u) / 8u, bh = (h + 7u) / 8u;
                            std::printf("     SIGN DUMP c%zu (first over 100 at fade frame %lld, brick %u): read back at fade frame %d - "
                                        "%zu negative channels of %zu texels; the smallest %.6g at voxel (%zu,%zu,%zu) half %zu = brick %zu\n",
                                        c, (long long)gs.cascades[c].signFirstFrame - (long long)fadeStart, gs.cascades[c].signFirstBrick,
                                        f, negatives, texels, double(lo), x, y, z, half, x / 8u + bw * (y / 8u + bh * (z / 8u)));
                            inC = int(c);
                            inFrame = f;
                            inX = x;
                            inY = y;
                            inZ = z;
                            inHalf = half;
                            dumpInputs("AT THE SIGN");
                        }
                    }
                    const unsigned long long fadeEnd = m.scene->published().frame;
                    const int rest = toRest(900);
                    const GiStatus g = m.scene->published().gi;
                    e->setArm("gi.foreignDetect", 0.0);
                    const Reading fe = read(m.scene);
                    double worst = 0.0;
                    size_t over = 0;
                    const bool same = fe.ok && fe.voxels == lj.voxels && lj.voxels == outside.size();
                    for (size_t i = 0; same && i < fe.voxels; ++i) {
                        if (!outside[i]) continue;
                        const double rf = std::fabs(double(fe.L[i]) - double(lj.L[i])) / std::max(double(lj.L[i]), 1e-6);
                        worst = std::max(worst, rf);
                        over += rf > 0.01 ? 1u : 0u;
                    }
                    const bool fail = !same || rest < 0 || over != 0u;
                    bool hit = false;
                    unsigned signs = 0;
                    for (const GiStatus::CascadeStatus &c : g.cascades) {
                        hit = hit || c.foreignFirstFrame != 0u;
                        signs += c.signReadings ? 1u : 0u;
                    }
                    fails += fail ? 1 : 0;
                    detected += hit ? 1 : 0;
                    both += (fail && hit) ? 1 : 0;
                    auto dg = std::make_shared<GiVoxelDigests>();
                    m.scene->requestGiVoxelDigests(dg);
                    for (int w = 0; w < 120 && !dg->ready; ++w) run(1);
                    std::printf("   TRIAL %d %s: built at rest in %d, the fade %d frames (engine frames %llu-%llu), rest %d after: beyond, "
                                "worst %.3f codes, %zu over one | detector (bar %.1f codes) %s, SIGN in %u cascades\n", k, fail ? "FAIL" : "pass",
                                buildRest, fadeFrames, fadeStart, fadeEnd, rest, 100.0 * worst, over, bar, hit ? "FIRED" : "quiet",
                                signs);
                    {   // THE FEEDBACK'S WORK over the fade and its rest: bricks listed (each a bounce group when it runs)
                        unsigned long long ran = 0;
                        for (size_t c = 0; c < g.cascades.size() && c < g0.cascades.size(); ++c)
                            ran += g.cascades[c].feedbackBricksRan - g0.cascades[c].feedbackBricksRan;
                        std::printf("     the feedback listed %llu brick-passes over the fade and its rest (%.1f a fade frame)\n", ran,
                                    double(ran) / double(fadeFrames));
                    }
                    for (size_t c = 0; c < g.cascades.size(); ++c) {
                        const GiStatus::CascadeStatus &cs = g.cascades[c];
                        std::printf("     c%zu: readings %llu (skipped %llu), word0 max %.3f (brick %u), word1 max %.3f (brick %u) codes; "
                                    "first over %.0f: fade frame %lld word %u brick %u %.3f codes, %u bricks over (skipped by then "
                                    "%llu); SIGN (word0 > 100): %llu readings, first at fade frame %lld brick %u %.3f codes, %u "
                                    "bricks; digests direct %s light %s\n",
                                    c, cs.foreignReadings, cs.brickReadingsSkipped, double(cs.foreignDirectMax),
                                    cs.foreignDirectMaxBrick, double(cs.foreignBounceMax), cs.foreignBounceMaxBrick, bar,
                                    cs.foreignFirstFrame ? (long long)cs.foreignFirstFrame - (long long)fadeStart : -1ll,
                                    cs.foreignFirstWord, cs.foreignFirstBrick, double(cs.foreignFirstCodes), cs.foreignFirstCount,
                                    cs.foreignFirstSkipped, cs.signReadings,
                                    cs.signFirstFrame ? (long long)cs.signFirstFrame - (long long)fadeStart : -1ll,
                                    cs.signFirstBrick, double(cs.signFirstCodes), cs.signFirstCount,
                                    dg->ready && c < dg->direct.size() ? dg->direct[c].substr(0, 16).c_str() : "-",
                                    dg->ready && c < dg->light.size() ? dg->light[c].substr(0, 16).c_str() : "-");
                    }
                    std::fflush(stdout);
                }
                std::printf("   TRIALS %d: %d FAIL by (5)'s law, the detector fired in %d, both in %d (missed fails %d, false fires %d)\n",
                            trials, fails, detected, both, fails - both, detected - both);
                CHECK(fails == 0, "TRIALS: every trial's fade ends where its Jacobi says");
            }
            Reading oStart, sEnd, fEnd;
            // THE STEP ARM: 400 -> 200 in one frame
            if (doStep) {
                setLamp(200.0f);
                stepRest = toRest(900);
                sEnd = read(m.scene);
            }
            if (doFade) {
                // THE FADE's START: the lamp at kFadeFrom, at rest, and (the fade's travel) its Jacobi
                setLamp(kFadeFrom);
                toRest(900);
                e->setArm("gi.bounceJacobi", 1.0);
                run(64);
                oStart = read(m.scene);
                e->setArm("gi.bounceJacobi", 0.0);
                run(2);
                toRest(900);
            }
            if (doFade) {
            // THE FADE ARM: kFadeFrom -> 200 linearly over kFadeFrames - and (6) cascade 0's relight rounds through it
            unsigned long long rounds0 = m.scene->published().gi.cascades.empty()
                                             ? 0ull : m.scene->published().gi.cascades[0].relightRounds;
            int lastRound = 0, roundGap = 0, roundsDone = 0;
            // (9)'s DETECTOR over the fade and its rest: every brick reading of the injection's relative change of the
            // direct term (gi.foreignDetect, 50 codes; the sign bar at 100)
            e->setArm("gi.foreignDetect", 50.0);
            for (int f = 1; f <= kFadeFrames; ++f) {
                setLamp(kFadeFrom - (kFadeFrom - 200.0f) * float(f) / float(kFadeFrames));
                run(1);
                const GiStatus g = m.scene->published().gi;
                const unsigned long long r0 = g.cascades.empty() ? 0ull : g.cascades[0].relightRounds;
                if (r0 != rounds0) {
                    roundGap = std::max(roundGap, f - lastRound);
                    lastRound = f;
                    rounds0 = r0;
                    ++roundsDone;
                }
            }
            roundGap = std::max(roundGap, kFadeFrames + 1 - lastRound);   // (the tail: no round since the last)
            const unsigned lwf = giQualityFacts(tiers[t]).lightWorkFrames;
            fadeRoundGap = roundGap;
            fadeRounds = roundsDone;
            fadeRoundBound = int(2u * lwf + 2u);
            fadeRest = toRest(900);
            fEnd = read(m.scene);
            {
                const GiStatus gs = m.scene->published().gi;
                fadeSignReadings = 0;
                for (const GiStatus::CascadeStatus &c : gs.cascades) fadeSignReadings += c.signReadings;
                fadeSignCascades = 0;
                for (const GiStatus::CascadeStatus &c : gs.cascades) fadeSignCascades += c.signReadings ? 1 : 0;
                fadeSignRead = !gs.cascades.empty() && gs.cascades[0].foreignReadings > 0u;
            }
            e->setArm("gi.foreignDetect", 0.0);
            }
            // each arm against the end state's Jacobi (the resume arm's, the lamp at 200), beyond the range
            fadeOk = lj.voxels == outside.size() && (!doFade || (oStart.ok && fEnd.ok && oStart.voxels == lj.voxels &&
                                                                 fEnd.voxels == lj.voxels)) &&
                     (!doStep || (sEnd.ok && sEnd.voxels == lj.voxels));
            if (fadeOk)
                for (size_t i = 0; i < lj.voxels; ++i) {
                    const double o = std::max(double(lj.L[i]), 1e-6);
                    const double travel = doFade ? std::fabs(double(oStart.L[i]) - double(lj.L[i])) / o : 0.0;
                    if (!outside[i]) { travelInside = std::max(travelInside, travel); continue; }
                    ++beyond;
                    travelBeyond = std::max(travelBeyond, travel);
                    if (doStep) {
                        const double rs = std::fabs(double(sEnd.L[i]) - double(lj.L[i])) / o;
                        stepWorst = std::max(stepWorst, rs);
                        stepOver += rs > 0.01 ? 1u : 0u;
                    }
                    if (doFade) {
                        const double rf = std::fabs(double(fEnd.L[i]) - double(lj.L[i])) / o;
                        fadeWorst = std::max(fadeWorst, rf);
                        fadeOver += rf > 0.01 ? 1u : 0u;
                    }
                }
            std::printf("   the slow fade (the lamp %.0f -> 200 over %d frames): the inner-wall voxels move %.2f codes at most "
                        "inside the range (%.3f steps of the store a frame) and %.3f beyond it (%.3f steps a frame; %zu "
                        "voxels) | the STEP arm at rest in %d frames: beyond, worst %.3f codes, %zu over one | the FADE arm at "
                        "rest %d frames after: beyond, worst %.3f codes, %zu over one\n", double(kFadeFrom), kFadeFrames, 100.0 * travelInside,
                        travelInside * 1024.0 / kFadeFrames, 100.0 * travelBeyond, travelBeyond * 1024.0 / kFadeFrames,
                        beyond, stepRest, 100.0 * stepWorst, stepOver, fadeRest, 100.0 * fadeWorst, fadeOver);
            // (7) THE CARRIED ROUTE: from the step's end (the lamp at 200, at rest - the world the fade also ends in),
            // FADED to 400 with the carry door set
            if (doStep) {
            const GiStatus c0 = m.scene->published().gi;
            e->setArm("gi.feedbackCarriedRoute", 1.0);
            for (int f = 1; f <= kCarryFadeFrames; ++f) {
                setLamp(200.0f + 200.0f * float(f) / float(kCarryFadeFrames));
                run(1);
            }
            carryRest = toRest(900);
            e->setArm("gi.feedbackCarriedRoute", 0.0);
            const GiStatus c1 = m.scene->published().gi;
            if (!c0.cascades.empty() && !c1.cascades.empty()) {
                carryResumes = c1.cascades[0].feedbackResumes - c0.cascades[0].feedbackResumes;
                carryCarried = c1.cascades[0].feedbackCarried - c0.cascades[0].feedbackCarried;
            }
            const Reading cEnd = read(m.scene);
            e->setArm("gi.bounceJacobi", 1.0);
            run(64);
            const Reading cJ = read(m.scene);
            e->setArm("gi.bounceJacobi", 0.0);
            run(2);
            carryOk = cEnd.ok && cJ.ok && cEnd.voxels == lj.voxels && cJ.voxels == lj.voxels && lj.voxels == outside.size();
            if (carryOk)
                for (size_t i = 0; i < lj.voxels; ++i) {
                    if (!outside[i]) continue;
                    const double o = std::max(double(cJ.L[i]), 1e-6);
                    const double rel = std::fabs(double(cEnd.L[i]) - double(cJ.L[i])) / o;
                    carryWorst = std::max(carryWorst, rel);
                    carryOver += rel > 0.01 ? 1u : 0u;
                    carryMoved += std::fabs(double(cJ.L[i]) - double(lj.L[i])) / o > 0.01 ? 1u : 0u;
                }
            std::printf("   (7) the carried route (the lamp 200 -> 400 over %d frames, every injected brick carried in its "
                        "frame, the carried section the only route): at rest in %d frames - cascade 0 resumed %llu bricks, carried %llu; beyond the range %zu "
                        "voxels moved over a code; vs Jacobi-64 worst %.3f codes, %zu over one\n", kCarryFadeFrames,
                        carryRest, carryResumes, carryCarried, carryMoved, 100.0 * carryWorst, carryOver);
            }
        }
        std::vector<double> mainL;
        for (const Reading &r : m.cascades) mainL.push_back(r.ok ? r.mean : -1.0);
        drop(m);

        // THE OPERATOR'S ARM: the sky held at the room's answer (the series half)
        bool opOk = !doSeries;
        double lOp = 0.0;
        if (doSeries) {
            Arm op = arm(tiers[t], kE, float(sStar), false);
            opOk = op.scene && !op.cascades.empty() && op.cascades[0].ok;
            lOp = opOk ? op.cascades[0].mean : 0.0;
            drop(op);
        }

        if (!fb.ok || !j64.ok || fb.voxels != j64.voxels || !opOk) {
            CHECK(false, "the store reads back the same inner-wall voxels in every arm");
            continue;
        }
        if (doSeries) {
        const double ec = esc[0];
        const double limit = kE / (1.0 - kA * (1.0 - ec));
        double worst = 0.0;
        size_t over = 0;
        for (size_t i = 0; i < fb.voxels; ++i) {
            const double rel = std::fabs(double(fb.L[i]) - double(j64.L[i])) / std::max(double(j64.L[i]), 1e-6);
            worst = std::max(worst, rel);
            over += rel > 0.01 ? 1u : 0u;
        }
        // (the two arms' own fit, printed - the mean field's: a' e = L_sky / L_main, a'(1 - e) = 1 - E / L_main)
        if (mainL[0] > 0.0 && skyL[0] >= 0.0) {
            const double ae = skyL[0] / mainL[0], a1e = 1.0 - kE / mainL[0];
            std::printf("   the two arms' fit on cascade 0: a' %.4f, e %.3f\n", ae + a1e, ae + a1e > 0.0 ? ae / (ae + a1e) : 0.0);
        }
        std::printf("   %zu inner-wall voxels (cell %.4f m), e %.4f: the limit E / (1 - a'(1 - e)) = %.5f; feedback %.5f (%+.2f %%), "
                    "Jacobi-64 %.5f (%+.2f %%); feedback vs Jacobi-64: worst voxel %.3f codes, %zu voxels over one code\n",
                    fb.voxels, double(atRest.cascades[0].cell), ec, limit, fb.mean, 100.0 * (fb.mean / limit - 1.0),
                    j64.mean, 100.0 * (j64.mean / limit - 1.0), 100.0 * worst, over);
        std::printf("   the operator's arm (E 1, S* = E / (1 - a') = %.5f): the store %.5f (%+.2f %% of S*)\n", sStar, lOp,
                    100.0 * (lOp / sStar - 1.0));
        law("feedback_vs_jacobi_worst", 100.0 * worst, "codes");
        law("feedback_vs_jacobi_over", double(over), "voxels", "==", 0.0);
        CHECK(over == 0u, "(1) FEEDBACK = A 64-PASS JACOBI WITHIN ONE CODE at every inner-wall voxel");
        // THE PHYSICS' OWN LIMIT (R12; GATHER-TRUTH-1 stage 0): a sealed room escapes NOTHING, so the reference is the
        // room's LOBE-TRUE fixed point - room_bounce_series.ref (tests/gi/reference/: the transport solved on the exact lobe,
        // Form B's coupled diffuse and the GGX specular, per cell of the store's grid), its mean over the very voxels the
        // Jacobi read - and the bar the store's QUANTUM at it (one half-float step: 2^(floor(log2 L) - 10)) beside the
        // Jacobi's 64-pass truncation (a'^64 L, nothing) - never a picked 3 % around a measured escape. The feedback adds its
        // stop law's own bound, (1)'s one code. (Printed beside it: the Lambertian E / (1 - a'), a' the material's whole
        // lobe by direct integration - the reference's limit, gi.reference_lambert_limit's.)
        const double aTrue = kA;
        const double lambert = kE / (1.0 - aTrue);
        double limit0 = 0.0;
        size_t refMissing = 0;
        {
            refcells::Table ref;
            std::string err;
            const bool loaded = refcells::load(std::string(JAH_GI_REFERENCE_DIR) + "room_bounce_series.ref", ref, err);
            if (!loaded) std::printf("FAIL: the reference: %s\n", err.c_str());
            const double C = atRest.cascades[0].cell;
            size_t n = 0;
            for (size_t i = 0; loaded && i < j64.voxels; ++i) {
                refcells::Key key;
                double M = 0.0, b = 0.0;
                if (!refcells::boxKey(&j64.pos[3 * i], &j64.in[3 * i], C, key) || !ref.find(C, key, M, b)) { ++refMissing; continue; }
                limit0 += M;
                ++n;
            }
            limit0 = n ? limit0 / double(n) : 0.0;
            refMissing += loaded ? 0u : 1u;
        }
        CHECK(refMissing == 0 && limit0 > 0.0, "(2) every inner-wall voxel has its reference cell (the reference's lattice)");
        const double q0 = std::ldexp(1.0, int(std::floor(std::log2(std::max(limit0, 1e-6)))) - 10);
        std::printf("   THE LOBE-TRUE LIMIT (room_bounce_series.ref over the Jacobi's voxels) %.5f (q %.6f; the Lambertian E / "
                    "(1 - a'), a' %.5f = diffuse %.5f + specular %.5f: %.5f): the Jacobi-64 %+.6f (%+.3f %%), the feedback %+.6f, "
                    "the operator's arm %.5f; the store's own a' %.5f\n", limit0, q0, aTrue, kRho * kLobe.albedoHemi(),
                    kLobe.esBar(), lambert, j64.mean - limit0, 100.0 * (j64.mean / limit0 - 1.0), fb.mean - limit0, lOp,
                    j64.mean > 0.0 ? 1.0 - kE / j64.mean : -1.0);
        law("jacobi_vs_limit", std::fabs(j64.mean - limit0) / q0, "q", "<=", 1.0);
        law("feedback_vs_limit", std::fabs(fb.mean - limit0) / q0, "q", "<=", 1.0 + 0.01 * limit0 / q0);
        law("operator_vs_limit", std::fabs(lOp - limit0) / q0, "q", "<=", 1.0 + 0.01 * limit0 / q0);
        CHECK(std::fabs(j64.mean - limit0) <= q0 && std::fabs(fb.mean - limit0) <= q0 + 0.01 * limit0,
              "(2) THE SERIES' LIMIT WITH NO ESCAPE: the Jacobi within one store step of the lobe-true reference, the feedback "
              "within that and its stop law's code");
        CHECK(std::fabs(lOp - limit0) <= q0 + 0.01 * limit0,
              "(2b) THE OPERATOR'S ARM AT THE SAME LIMIT, within a store step and the stop law's code (a sealed room's sky "
              "is never seen: whatever S is)");
        {   // (2c) THE INJECTION ALONE (R12): the bounces off - the direct store holds the emission E, exactly
            Arm d = arm(tiers[t], kE, 0.0f, false, false);
            const double lD = d.scene && !d.cascades.empty() && d.cascades[0].ok ? d.cascades[0].mean : -1.0;
            drop(d);
            const double qE = std::ldexp(1.0, int(std::floor(std::log2(double(kE)))) - 10);
            std::printf("   the injection alone (the bounces off): the store %.6f against E %.1f (%+.3f %%)\n", lD,
                        double(kE), 100.0 * (lD / kE - 1.0));
            law("injection_vs_E", std::fabs(lD - kE) / qE, "q", "<=", 1.0);
            CHECK(lD >= 0.0 && std::fabs(lD - kE) <= qE,
                  "(2c) THE INJECTION: with the bounces off the inner walls hold E within a store step");
        }
        if (lampArm) {
            CHECK(lampOk && lampRest >= 0 && lampMovedOutside > 0u,
                  "(4) the resume arm: the lamp's light moves inner-wall voxels outside its range, and the feedback comes to rest");
            law("resume_over", double(lampOver), "voxels", "==", 0.0);
            CHECK(lampOk && lampOver == 0u,
                  "(4) A STOPPED BRICK BESIDE A MOVING ONE RESTS WITHIN ONE CODE OF A 64-PASS JACOBI at every inner-wall voxel");
        }
        }
        if (lampArm && doFade) {
            std::printf("   (6) the fade is a SUSTAINED change: cascade 0's relight went round its owed box %d times in %d frames, the "
                        "longest wait %d frames (the floor's bound: 2 x lightWorkFrames + 2 = %d)\n", fadeRounds, kFadeFrames,
                        fadeRoundGap, fadeRoundBound);
            law("fade_round_gap", fadeRoundGap, "frames", "<=", fadeRoundBound);
            law("fade_over", double(fadeOver), "voxels", "==", 0.0);
            CHECK(fadeRoundGap >= 0 && fadeRoundGap <= fadeRoundBound,
                  "(6) A SUSTAINED CHANGE NEVER STARVES CASCADE 0: its relight rounds within the floor's bound");
            CHECK(fadeOk && travelInside * 1024.0 / kFadeFrames < 1.0 && travelBeyond * 1024.0 / kFadeFrames < 1.0 &&
                      travelBeyond > 0.01 && fadeRest >= 0,
                  "(5) the slow fade moves the voxels beyond the range over a code in all, every voxel under a step a frame");
            CHECK(fadeOk && fadeOver == 0u,
                  "(5) THE SLOW FADE ENDS WHERE THE STEP ENDS: beyond the range, the FADE arm within one code of a 64-pass Jacobi");
            std::printf("   (9) the fade's direct-term readings over the sign bar (100 codes): %llu, in %u cascades\n",
                        fadeSignReadings, fadeSignCascades);
            law("fade_sign_readings", double(fadeSignReadings), "readings", "==", 0.0);
            CHECK(fadeSignRead && fadeSignReadings == 0ull,
                  "(9) A RELIGHT NEVER FLIPS A DIRECT TERM'S SIGN: no brick reading of the fade over 100 codes");
        }
        if (lampArm && doStep) {
            law("step_over", double(stepOver), "voxels", "==", 0.0);
            law("carry_over", double(carryOver), "voxels", "==", 0.0);
            CHECK(fadeOk && stepRest >= 0 && stepOver == 0u,
                  "(5) THE SLOW FADE ENDS WHERE THE STEP ENDS: beyond the range, the STEP arm within one code of a 64-pass Jacobi");
            CHECK(carryOk && carryRest >= 0 && carryMoved > 0u,
                  "(7) the carried route: the fade moves voxels beyond the range over a code, and the feedback comes to rest");
            CHECK(carryOk && carryOver == 0u,
                  "(7) A CARRIED BRICK'S INJECTION REACHES ITS STOPPED NEIGHBOURS: beyond the range, within one code of a 64-pass Jacobi");
        }
        std::printf("   (the tier's three arms: %d frames, %.1f s)\n", frames - tierF0,
                    std::chrono::duration<double>(std::chrono::steady_clock::now() - tierT0).count());
    }
    };
    if (argc > 3 && std::string(argv[2]) == "--session") {   // THE SESSION: argv[3] the row, argv[4...] its parts
        enginetest::Session session(argv[3]);
        for (int a = 4; a < argc; ++a) {
            const int before = failures;
            session.begin(argv[a]);
            runPart(argv[a]);
            session.end(argv[a], failures == before);
        }
        std::printf("\nframes %d\n%s: %s\n", frames, argv[3], session.exitCode() ? "FAILED" : "PASSED");
        return session.exitCode();
    }
    runPart(argc > 2 ? argv[2] : "");
    std::printf("\nframes %d\n%s (%d failure%s)\n", frames, failures ? "FAILED" : "PASSED", failures,
                failures == 1 ? "" : "s");
    return failures ? 1 : 0;
}
