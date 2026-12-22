// THE SMOOTHED SMAA (AA-PROFILES-1 stage 3; AaMethod::SmaaSmoothed, irisgl JahSmaaSmooth_ps.glsl says the law). One binary,
// a row per proof (its first argument); every row headless, offscreen Live views with the chain allowed offscreen, SMAA
// at preset 2 (High: SMAA's luma edge threshold 0.1, so the pixel dead-band is 0.05 of luma = 12.75 codes), and its
// PLAIN ARM a second view of the same scene in the same process (AaMethod::Smaa) - the converged picture by the method's
// own design. Every comparison is exact display codes (RGB).
//
// THE NEAR-THRESHOLD EDGE (hold, pixel_gate, shot, lamp): an emissive cube 2 degrees off square (long sloped edges:
// SMAA's sub-pixel case) whose emissive SATURATES the tonemap (its code C holds at every exposure), on a dark background
// - the view's FIXED EXPOSURE (hdr, tonemapFixed, the dither off) placing the background one code either side of SMAA's
// edge flip. THE INPUT STEPS ARE THAT EXPOSURE, never a scene edit: a material or lamp edit is a REAL change and resets
// the smoothing (the lead's ruling, OgreView::smaaSmoothGates), and the view's background rebuilds its chain
// (OgreView::applyBackground: a new workspace, its histories re-seeded); the exposure is a uniform (ChainDesc's
// equality leaves it out) - the stand-in for the GI's own walk and the meter's adaptation, an estimate's 1-2 code steps.
// THE FLIP IS MEASURED, NOT ASSUMED: calibrate (below) bisects the exposure against the input arm (AA none) and the plain
// arm for the darkest background with no edge and the one a code darker with one (through the HDR chain: 55 codes of
// contrast, cube 255 / background 200 - not the 29 the plain encode flips at, spikes/aa-profiles-1/s3/flip-probe.txt:
// cause unverified). The smoothed arms are born after the calibration's probes (their histories hold none of them).
// That one-code step is exactly what flips SMAA's weights (rtreflect.still_after_stop.hold's red: 1-2 codes in, 19-30
// out). The codes are display codes; the rows assert the input arm's codes before they judge anything (the instrument's
// own control). The edit row keeps the plain encode (hdr off): its cube 88 / 89 on a background of 60, the edit its step.
//
//   hold        engine.smaa_smooth_hold - THE STEP IS BOUNDED AND THE HOLD CONVERGES EXACTLY (the spec's (a), [R 14]).
//               The input stepped by one code for three frames (edge, none, edge: the calibrated exposures) then held. Per pixel and
//               frame: |S_t - S_t-1| <= ceil(F_w / 16) + dIn_t + 1, where
//                 F_w  = the pixel's largest plain-arm step over the run: the weight flip's effect on the output plus the
//                        input's own (|P_t - P_t-1| <= F_w(weights) + dIn by the triangle inequality, so this F_w bounds
//                        the flip's part from above);
//                 dIn_t = the input arm's (AA none) largest step this frame over the pixel's 3x3 neighbourhood (the
//                        blend mixes a pixel with its neighbours: its colour part passes through unsmoothed, the blend
//                        being linear in the colour);
//                 / 16 = the smoothing's step a = 1/16 (TSR's history weight), applied to |c - h| <= the largest single
//                        flip (the history lies between the weights it has seen);
//                 + 1  = the output store's rounding to a code.
//               Then, within 16 ln(65535) + 16 = 194 frames of the hold's input (each frame leaves at most 15/16 of the
//               distance until it is under 16 codes of the UNORM16 history, then at least one code a frame: OPEN CALL 5),
//               the smoothed picture EQUALS the plain one bit for bit, and still does the frame after. CONTROLS: the
//               plain arm's flip F_w >= 4 somewhere (else no bound can be broken), and the smoothed picture differs from
//               the plain one during the step (the smoothing engaged). RED ONCE: the history in RGBA8 (it freezes
//               short of c: never equal) and no smoothing (the gate always shut: the step F_w).
//   motion      engine.smaa_smooth_motion - A MOVING EYE TAKES PLAIN SMAA (the spec's (b)): a white cube on black, the
//               camera translated one pixel of the cube's distance a frame (three times the gate's travel quantum, the
//               pixel at 1 m) -> every moving frame equals the plain arm, exact. CONTROL: the plain picture moves each
//               frame. RED ONCE: the view gate removed (the eye always open).
//   pixel_gate  engine.smaa_smooth_pixel_gate - AN INPUT PAST THE DEAD-BAND SHOWS AT ONCE (PREFLIGHT-2 § 3.5's twin,
//               the lead's yes): the camera still, the near-threshold cube's outline made an edge by the exposure's
//               one-code step (every edge texel smoothing), then three frames later the background's input jumps 40
//               codes (past the dead-band, the edge kept): every pixel whose blend reads only weights of moved texels
//               (READS: the pixel, its right neighbour and its two vertical ones all moved past the dead-band, per the
//               input arm) equals the plain arm in that frame; the rest keeps its history (CONTROL: the cube's own edge
//               texels, whose luma held, still differ from plain).
//               RED ONCE: the dead-band removed (every pixel smoothing whatever its input did).
//   mover       engine.smaa_smooth_mover - A MOVED OBJECT SHOWS AT ONCE (the lead's ruling on the queue's BACK): the camera
//               still, NINE white cubes 2 degrees off square slide along their long edges one pixel a frame for 20
//               frames, then stop (nine: more than an eye's 8 reset rects, so the WHOLESALE path is this row's proof):
//               on every frame of the slide and the two after it the smoothed picture is within SMAA's dead-band (12
//               codes at preset 2) of plain SMAA. The pixel test alone misses the run's middle (its luma
//               holds while the run's ends move its weights: JahSmaaSmooth_ps.glsl); the scene's real change resets it
//               (OgreView::smaaSmoothGates) - here wholesale: nine movers, more than the rects hold.
//   mover_rect  engine.smaa_smooth_mover_rect - the same law with ONE mover: its swept box the list's one entry a frame,
//               reset as a RECT (the per-region path; the rect in the upper half, so an upside-down rect misses it);
//               then again under a camera that constrains its aspect (letterboxed: the rect maps through the picture's
//               rect, the final read's B1; RED ONCE mapped over the whole target).
//               CONTROL: the plain picture moves every frame. RED ONCE: the reset removed (Studio b6693df4d's code).
//   edit        engine.smaa_smooth_edit - A MATERIAL EDIT IS A REAL CHANGE (the lead's ruling, REDS-C8's split): the
//               near-threshold cube's emissive edited one code up, down, up (SMAA's edge flips each frame) in a scene with
//               no GI (no region names the edit: the reset is the fallback's, the scene's material edit serial) - every
//               frame equals plain SMAA exactly. CONTROL: each edit flips plain SMAA. RED ONCE: the fallback without the
//               edit serials (Studio dcc7f7e6e's code).
//   lamp        engine.smaa_smooth_lamp - A LAMP WRITE IS A REAL CHANGE (the lead's ruling, the final read): the hold's
//               one-code step with a write on a lamp that lights nothing visible (its range over the cube) in the same
//               frame equals plain SMAA (the write's Lamp box resets its rect - a scene with no GI lists it too); the
//               step back without a write differs (the CONTROL: the smoothing engaged). RED ONCE: the light-write reset
//               removed (the Lamp kinds and the light write serial both).
//   shot        engine.smaa_smooth_shot - A SINGLE SHOT IS PLAIN SMAA (the spec's (d), [R 11]): a view born
//               PictureHistory::SingleShot asking SmaaSmoothed equals the plain arm on every frame through the one-code
//               step. CONTROL: a Frames view asking SmaaSmoothed differs from the plain arm in the same frames. RED ONCE:
//               the single shot smoothing (OgreView::chainDesc's line removed).
#include "jahshaka/engine/Engine.h"
#include "jahshaka/engine/GiStatus.h"
#include "jahshaka/engine/Lights.h"
#include "jahshaka/engine/Materials.h"
#include "jahshaka/engine/Pictures.h"
#include "../../irisgl/tests/support/enginetesthelpers.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>
using namespace jahshaka::engine;

static int failures = 0;
#define CHECK(cond, ...) do { if (cond) { std::printf("ok:   "); std::printf(__VA_ARGS__); std::printf("\n"); } \
    else { std::printf("FAIL: "); std::printf(__VA_ARGS__); std::printf("\n"); ++failures; } std::fflush(stdout); } while (0)

static constexpr unsigned kSize = 128;
static constexpr int kPreset = 2;              ///< High: SMAA's luma threshold 0.1 (SMAA.hlsl SMAA_PRESET_HIGH)
static constexpr int kCubeCode = 89;           ///< the edit row's cube: 29 codes over its background, an edge
static constexpr int kBgEdge = 60;             ///< the edit row's background (the cube 28 codes over it: no edge)
static constexpr int kSettleFrames = 6;        ///< a new workspace's first frame (shut) and the scene's first draws
static constexpr int kConvergeBound = 194;     ///< 16 ln(65535) + 16 (the header)

/// The linear value whose display code is `code` (the sRGB decode at the code's centre).
static float linearOf(int code)
{
    const float c = float(code) / 255.0f;
    return c <= 0.04045f ? c / 12.92f : std::pow((c + 0.055f) / 1.055f, 2.4f);
}

struct Engineered {
    std::unique_ptr<Engine> engine;
    Engine *e = nullptr;
    Scene *s = nullptr;
};

static bool boot(Engineered &x, const char *log)
{
    EngineConfig cfg = enginetest::testEngineConfig(log, enginetest::EngineOverrides().realDestroy());
    std::string err;
    x.engine = Engine::create(cfg, err);
    if (!x.engine) { std::printf("FAIL: engine (%s)\n", err.c_str()); return false; }
    x.e = x.engine.get();
    x.s = x.e->createScene("smaa-smooth");
    if (!x.s) { std::printf("FAIL: scene (%s)\n", x.e->lastError().c_str()); return false; }
    x.s->setAmbient(Colour(0, 0, 0), Colour(0, 0, 0));
    return true;
}

static void shutdown(Engineered &x)
{
    enginetest::poseRegistry().erase(x.s);
    x.engine.reset();
}

/// A view of the scene asking `aa` at kPreset (None: the input arm).
static View *makeView(Engineered &x, const char *name, AaMethod aa, int backgroundCode,
                      PictureHistory history = PictureHistory::Frames, unsigned width = kSize)
{
    const float b = linearOf(backgroundCode);
    View *v = x.e->createOffscreenView(name, width, kSize, Colour(b, b, b), OffscreenContract::Live,
                                       TargetFormat::Rgba8Unorm, history);
    if (!v) { std::printf("FAIL: view %s (%s)\n", name, x.e->lastError().c_str()); return nullptr; }
    v->setScene(x.s);
    PostFxDesc fx;
    fx.allowOffscreen = true;
    fx.aa = aa;
    fx.aaQuality = aa == AaMethod::None ? 0 : kPreset;
    v->setPostFx(fx);
    return v;
}

/// An emissive cube of display code `code` at x, 2 degrees off square. Returns its material.
static MaterialId addCube(Engineered &x, int code, float atX, float scale)
{
    const MeshId cube = x.s->createMesh(enginetest::unitCubeMesh());
    PbrParams glow;
    glow.albedo = Colour(0, 0, 0);
    const float l = linearOf(code);
    glow.emissive = Colour(l, l, l);
    const MaterialId mat = x.s->createPbrMaterial(glow);
    const NodeId n = x.s->createNode();
    x.s->attachMesh(n, cube, mat);
    x.s->setNodeTransform(n, Vec3(atX, 0, 0), Quat(0, 0, 0.0174524f, 0.9998477f), Vec3(scale, scale, scale));
    return mat;
}

static bool read(View *v, Image &img)
{
    return v->readPixels(img) && img.width >= kSize && img.height == kSize &&
           img.rgba.size() == size_t(img.width) * kSize * 4u;
}

/// The largest RGB code difference at pixel (px, py).
static int stepAt(const Image &a, const Image &b, unsigned px, unsigned py)
{
    const size_t i = (size_t(py) * a.width + px) * 4u;
    int m = 0;
    for (int c = 0; c < 3; ++c) m = std::max(m, std::abs(int(a.rgba[i + c]) - int(b.rgba[i + c])));
    return m;
}

/// Pixels whose RGB codes differ.
static int differing(const Image &a, const Image &b)
{
    int n = 0;
    for (unsigned py = 0; py < a.height; ++py)
        for (unsigned px = 0; px < a.width; ++px)
            if (stepAt(a, b, px, py) != 0) ++n;
    return n;
}

static int codeAt(const Image &a, unsigned px, unsigned py) { return a.rgba[(size_t(py) * a.width + px) * 4u]; }

/// The views' fixed exposure (the chain's natural-log axis, PostFxDesc::exposure): the input step, no scene edit.
static void setExposure(std::initializer_list<View *> views, float e)
{
    for (View *v : views) {
        PostFxDesc fx = v->pushedPostFx();
        fx.hdr = true;
        fx.tonemapFixed = true;
        fx.ditherOff = true;   // (a per-pixel dither would put the edge's contrast on both sides of the flip)
        fx.exposure = e;
        v->setPostFx(fx);
    }
}

/// THE EXPOSURE LEVELS, calibrated against the input arm (AA none) and the plain arm: the cube's tonemapped code C (its
/// emissive saturates the curve: C holds at every level), the exposures either side of SMAA's FLIP - the darkest
/// background at which plain SMAA finds no edge on the cube's outline and the one a code darker at which it does (found
/// by bisection on the exposure: the flip's contrast is measured here, not assumed - through the HDR chain it is not the
/// 29 codes of the plain encode) - and, for the pixel gate, the exposure 40 codes darker still (past the dead-band, the
/// edge kept). One frame a probe.
struct Levels {
    int cube = -1, bgNoEdge = -1, bgEdge = -1, bgJump = -1;
    float noEdge = 0.0f, edge = 0.0f, jump = 0.0f;
};
static int bgAt(Engineered &x, std::initializer_list<View *> all, View *input, float e, int *cube = nullptr,
                View *plain = nullptr, bool *edges = nullptr)
{
    setExposure(all, e);
    enginetest::frames(x.e, 1);
    Image img, pimg;
    if (!read(input, img)) return -1;
    if (cube) *cube = codeAt(img, kSize / 2, kSize / 2);
    if (plain && edges) *edges = read(plain, pimg) && differing(pimg, img) > 0;
    return codeAt(img, 2, 2);
}
static bool calibrate(Engineered &x, std::initializer_list<View *> all, View *input, View *plain, Levels &l, bool jump)
{
    bgAt(x, all, input, 4.0f, &l.cube);   // (the first hdr push builds the chain once)
    bool edgesLo = false, edgesHi = true;
    float lo = 1.0f, hi = 6.0f;   // lo: a dark background (edges), hi: one near the cube (none)
    bgAt(x, all, input, lo, nullptr, plain, &edgesLo);
    bgAt(x, all, input, hi, nullptr, plain, &edgesHi);
    bool ok = l.cube > 100 && edgesLo && !edgesHi;
    for (int i = 0; ok && i < 24; ++i) {
        const float mid = 0.5f * (lo + hi);
        bool edges = false;
        bgAt(x, all, input, mid, nullptr, plain, &edges);
        (edges ? lo : hi) = mid;
    }
    int cube = -1;
    l.edge = lo;
    l.noEdge = hi;
    l.bgEdge = bgAt(x, all, input, l.edge, &cube);
    ok = ok && cube == l.cube;
    l.bgNoEdge = bgAt(x, all, input, l.noEdge, &cube);
    ok = ok && cube == l.cube && l.bgNoEdge - l.bgEdge == 1;
    if (ok && jump) {
        float a = -8.0f, b = l.edge;
        for (int i = 0; i < 24; ++i) {
            const float mid = 0.5f * (a + b);
            (bgAt(x, all, input, mid) < l.bgEdge - 40 ? a : b) = mid;
        }
        l.jump = b;
        l.bgJump = bgAt(x, all, input, l.jump, &cube);
        ok = l.bgJump == l.bgEdge - 40 && cube == l.cube;
    }
    CHECK(ok, "the instrument: the exposures calibrated - the cube %d at every level, the background %d (no edge) / %d "
          "(SMAA's edge: %d codes of contrast)%s%d (exposures %.4f / %.4f / %.4f)", l.cube, l.bgNoEdge, l.bgEdge,
          l.cube - l.bgEdge, jump ? " / the jump " : " (no jump) ", l.bgJump, double(l.noEdge), double(l.edge),
          double(l.jump));
    return ok;
}

/// The near-threshold scene of the exposure rows: the bright cube (its emissive saturates the tonemap) on a dark
/// background.
static void addBrightCube(Engineered &x)
{
    const MeshId cube = x.s->createMesh(enginetest::unitCubeMesh());
    PbrParams glow;
    glow.albedo = Colour(0, 0, 0);
    glow.emissive = Colour(400.0f, 400.0f, 400.0f);
    const MaterialId mat = x.s->createPbrMaterial(glow);
    const NodeId n = x.s->createNode();
    x.s->attachMesh(n, cube, mat);
    x.s->setNodeTransform(n, Vec3(0, 0, 0), Quat(0, 0, 0.0174524f, 0.9998477f), Vec3(0.9f, 0.9f, 0.9f));
}


/// THE INSTRUMENT's CONTROL: the input arm shows the background and the cube at their designed codes.
static bool inputCodes(const Image &in, int bgCode, int cubeCode, const char *what)
{
    const int bg = codeAt(in, 2, 2), cube = codeAt(in, kSize / 2, kSize / 2);
    CHECK(bg == bgCode && cube == cubeCode, "the input arm draws %s: background %d (asked %d), cube %d (asked %d)",
          what, bg, bgCode, cube, cubeCode);
    return bg == bgCode && cube == cubeCode;
}

// ---- hold ------------------------------------------------------------------------------------------------------------
static int hold()
{
    std::printf("== engine.smaa_smooth_hold: a one-code step's output step is bounded; the hold converges to plain SMAA\n");
    Engineered x;
    if (!boot(x, "test-engine-smaa-smooth-hold-ogre.log")) return 1;
    addBrightCube(x);
    View *pv = makeView(x, "plain", AaMethod::Smaa, kBgEdge);
    View *nv = makeView(x, "input", AaMethod::None, kBgEdge);
    if (!pv || !nv) return 1;
    for (View *v : { pv, nv }) enginetest::testCameraLookAt(v, Vec3(0, 0, 3.0f), Vec3(0, 0, 0));
    Levels lv;
    if (!calibrate(x, { pv, nv }, nv, pv, lv, false)) { shutdown(x); return 1; }
    // THE SMOOTHED ARM, born after the calibration (its history holds none of the probes' edges)
    View *sv = makeView(x, "smooth", AaMethod::SmaaSmoothed, kBgEdge);
    if (!sv) return 1;
    enginetest::testCameraLookAt(sv, Vec3(0, 0, 3.0f), Vec3(0, 0, 0));
    setExposure({ sv, pv, nv }, lv.noEdge);
    enginetest::frames(x.e, kSettleFrames);
    Image s0, p0, n0;
    if (!read(sv, s0) || !read(pv, p0) || !read(nv, n0)) { std::printf("FAIL: read\n"); return 1; }
    if (!inputCodes(n0, lv.bgNoEdge, lv.cube, "the edge under the threshold")) { shutdown(x); return 1; }
    CHECK(differing(s0, p0) == 0, "settled under the threshold: smoothed equals plain (%d px differ)", differing(s0, p0));

    // THE RUN: frames 1-3 the step (edge, none, edge), then the hold at the edge until convergence + 1.
    const float steps[3] = { lv.edge, lv.noEdge, lv.edge };
    std::vector<Image> S{ s0 }, P{ p0 }, N{ n0 };
    int converged = -1, duringStep = 0;
    for (int t = 1; t <= 3 + kConvergeBound + 1; ++t) {
        if (t <= 3) setExposure({ sv, pv, nv }, steps[t - 1]);
        enginetest::frames(x.e, 1);
        Image si, pi, ni;
        if (!read(sv, si) || !read(pv, pi) || !read(nv, ni)) { std::printf("FAIL: read at frame %d\n", t); return 1; }
        if (t <= 3) duringStep = std::max(duringStep, differing(si, pi));
        S.push_back(std::move(si)); P.push_back(std::move(pi)); N.push_back(std::move(ni));
        if (t > 3 && differing(S.back(), P.back()) == 0) {
            if (converged < 0) converged = t;
            else break;   // equal, and still equal the frame after
        } else if (t > 3) {
            converged = -1;
        }
    }
    const int frames = int(S.size()) - 1;
    std::printf("    plain SMAA changed the input at %d px settled (under the threshold) and %d px at the hold (over it)\n",
                differing(P.front(), N.front()), differing(P.back(), N.back()));
    CHECK(inputCodes(N.back(), lv.bgEdge, lv.cube, "the edge over the threshold at the hold"), "(the hold's input)");

    // THE BOUND, per pixel and frame.
    int worstFw = 0, over = 0, worstExcess = 0;
    for (unsigned py = 0; py < kSize; ++py)
        for (unsigned px = 0; px < kSize; ++px) {
            int fw = 0;
            for (int t = 1; t <= frames; ++t) fw = std::max(fw, stepAt(P[t], P[t - 1], px, py));
            worstFw = std::max(worstFw, fw);
            for (int t = 1; t <= frames; ++t) {
                int dIn = 0;
                for (int dy = -1; dy <= 1; ++dy)
                    for (int dx = -1; dx <= 1; ++dx) {
                        const int qx = int(px) + dx, qy = int(py) + dy;
                        if (qx < 0 || qy < 0 || qx >= int(kSize) || qy >= int(kSize)) continue;
                        dIn = std::max(dIn, stepAt(N[t], N[t - 1], unsigned(qx), unsigned(qy)));
                    }
                const int bound = (fw + 15) / 16 + dIn + 1;
                const int step = stepAt(S[t], S[t - 1], px, py);
                if (step > bound) {
                    if (over < 5)
                        std::printf("    over: (%u, %u) frame %d step %d > bound %d (F_w %d, dIn %d)\n", px, py, t, step,
                                    bound, fw, dIn);
                    ++over;
                    worstExcess = std::max(worstExcess, step - bound);
                }
            }
        }
    std::printf("    %d frames after the settle; the plain arm's largest flip F_w %d codes; smoothed vs plain during the "
                "step: %d px; converged at frame %d (the hold's input at frame 3)\n", frames, worstFw, duringStep,
                converged);
    CHECK(worstFw >= 4, "the instrument: a one-code input step flips plain SMAA's output by F_w %d >= 4 codes", worstFw);
    CHECK(duringStep > 0, "the instrument: the smoothed picture differs from plain during the step (%d px)", duringStep);
    CHECK(over == 0, "every frame's smoothed step <= ceil(F_w / 16) + dIn + 1 (%d pixel-frames over, worst by %d)", over,
          worstExcess);
    CHECK(converged > 0 && converged - 3 <= kConvergeBound,
          "the smoothed picture equals plain SMAA exactly %d frames after the hold's input (-1: never; bound %d), and the "
          "frame after", converged > 0 ? converged - 3 : -1, kConvergeBound);
    shutdown(x);
    std::printf("engine.smaa_smooth_hold: %s\n", failures ? "FAIL" : "PASS");
    return failures ? 1 : 0;
}

// ---- motion ----------------------------------------------------------------------------------------------------------
static int motion()
{
    std::printf("== engine.smaa_smooth_motion: a moving eye takes plain SMAA, exact codes\n");
    Engineered x;
    if (!boot(x, "test-engine-smaa-smooth-motion-ogre.log")) return 1;
    addCube(x, 255, 0.0f, 0.9f);
    View *sv = makeView(x, "smooth", AaMethod::SmaaSmoothed, 0);
    View *pv = makeView(x, "plain", AaMethod::Smaa, 0);
    if (!sv || !pv) return 1;
    // One pixel at the cube's distance (3 m) at the helper's 45-degree fov: three of the gate's travel quantum (a pixel
    // at 1 m), so the eye's gate shuts on every moving frame.
    const float pixel = 2.0f * 3.0f * std::tan(22.5f * 3.14159265f / 180.0f) / float(kSize);
    float camX = 0.0f;
    for (View *v : { sv, pv }) enginetest::testCameraLookAt(v, Vec3(camX, 0, 3.0f), Vec3(camX, 0, 0));
    enginetest::frames(x.e, kSettleFrames);
    Image sPrev, pPrev;
    if (!read(sv, sPrev) || !read(pv, pPrev)) { std::printf("FAIL: read\n"); return 1; }
    CHECK(differing(sPrev, pPrev) == 0, "settled still: smoothed equals plain (%d px differ)", differing(sPrev, pPrev));
    int worst = 0, moved = int(kSize * kSize);
    for (int t = 1; t <= 8; ++t) {
        camX += pixel;
        for (View *v : { sv, pv }) enginetest::testCameraLookAt(v, Vec3(camX, 0, 3.0f), Vec3(camX, 0, 0));
        enginetest::frames(x.e, 1);
        Image si, pi;
        if (!read(sv, si) || !read(pv, pi)) { std::printf("FAIL: read at frame %d\n", t); return 1; }
        const int d = differing(si, pi), m = differing(pi, pPrev);
        std::printf("    frame %d: smoothed vs plain %d px; the plain picture moved %d px\n", t, d, m);
        worst = std::max(worst, d);
        moved = std::min(moved, m);
        pPrev = std::move(pi);
    }
    CHECK(moved > 0, "the instrument: the plain picture moves on every frame (at least %d px)", moved);
    CHECK(worst == 0, "every moving frame equals plain SMAA exactly (worst %d px differ)", worst);
    shutdown(x);
    std::printf("engine.smaa_smooth_motion: %s\n", failures ? "FAIL" : "PASS");
    return failures ? 1 : 0;
}

// ---- pixel_gate ------------------------------------------------------------------------------------------------------
static int pixelGate()
{
    std::printf("== engine.smaa_smooth_pixel_gate: a pixel whose input moves past the dead-band takes plain SMAA at once\n");
    Engineered x;
    if (!boot(x, "test-engine-smaa-smooth-pixel-ogre.log")) return 1;
    addBrightCube(x);
    View *pv = makeView(x, "plain", AaMethod::Smaa, kBgEdge);
    View *nv = makeView(x, "input", AaMethod::None, kBgEdge);
    if (!pv || !nv) return 1;
    for (View *v : { pv, nv }) enginetest::testCameraLookAt(v, Vec3(0, 0, 3.0f), Vec3(0, 0, 0));
    Levels lv;
    if (!calibrate(x, { pv, nv }, nv, pv, lv, true)) { shutdown(x); return 1; }
    View *sv = makeView(x, "smooth", AaMethod::SmaaSmoothed, kBgEdge);   // (born after the calibration's probes)
    if (!sv) return 1;
    enginetest::testCameraLookAt(sv, Vec3(0, 0, 3.0f), Vec3(0, 0, 0));
    setExposure({ sv, pv, nv }, lv.noEdge);
    enginetest::frames(x.e, kSettleFrames);
    Image n0;
    if (!read(nv, n0) || !inputCodes(n0, lv.bgNoEdge, lv.cube, "the edge under the threshold")) { shutdown(x); return 1; }
    // The background one code down: the cube's outline becomes an edge and every edge texel smooths toward it, three
    // frames (the cube's pixels keep their luma: saturated, no scene edit).
    setExposure({ sv, pv, nv }, lv.edge);
    enginetest::frames(x.e, 3);
    Image nBefore;
    if (!read(nv, nBefore)) { std::printf("FAIL: read\n"); return 1; }
    // The background's input jumps 40 codes darker: past the dead-band (12.75 codes at preset 2), the edge kept (69
    // codes of contrast). The cube's own pixels do not move: their texels keep their history.
    setExposure({ sv, pv, nv }, lv.jump);
    enginetest::frames(x.e, 1);
    Image si, pi, ni;
    if (!read(sv, si) || !read(pv, pi) || !read(nv, ni)) { std::printf("FAIL: read\n"); return 1; }
    CHECK(inputCodes(ni, lv.bgJump, lv.cube, "the background past the dead-band"), "(the jump)");
    // MOVED: the texel's input luma moved past the dead-band (the shader's own test, in display codes: SMAA's threshold
    // 0.1 / 2 of luma = 12.75 codes; grey, so the luma is the code).
    const auto moved = [&](int qx, int qy) {
        if (qx < 0 || qy < 0 || qx >= int(kSize) || qy >= int(kSize)) return false;
        return std::abs(codeAt(ni, unsigned(qx), unsigned(qy)) - codeAt(nBefore, unsigned(qx), unsigned(qy))) > 12.75;
    };
    // THE TEXELS A PIXEL's BLEND READS (SMAA.hlsl SMAANeighborhoodBlendingVS/PS): its own weights (left, bottom), its
    // right neighbour's and its vertical neighbour's (offset = texcoord + (1, 0), + (0, 1) in texture space). Both
    // vertical neighbours are asked: this row does not depend on the readback's row order matching the texture's v.
    const auto reads = [&](int qx, int qy) {
        return moved(qx, qy) && moved(qx + 1, qy) && moved(qx, qy + 1) && moved(qx, qy - 1);
    };
    int judged = 0, wrong = 0, keptA = 0;
    for (int py = 0; py < int(kSize); ++py)
        for (int px = 0; px < int(kSize); ++px) {
            const bool all = reads(px, py);
            const int d = stepAt(si, pi, unsigned(px), unsigned(py));
            if (all) {
                ++judged;
                if (d != 0) ++wrong;
            } else if (d != 0) {
                ++keptA;
            }
        }
    // The judged pixels that hold an edge's weights: those where plain SMAA changed the input (else equality is free).
    int judgedEdge = 0;
    for (int py = 0; py < int(kSize); ++py)
        for (int px = 0; px < int(kSize); ++px)
            if (reads(px, py) &&
                stepAt(pi, ni, unsigned(px), unsigned(py)) != 0)
                ++judgedEdge;
    std::printf("    every texel its blend reads moved past the dead-band: %d px (%d of them where plain SMAA blends); "
                "differing from plain there: %d; the rest differing from plain (its history kept): %d px\n", judged, judgedEdge, wrong,
                keptA);
    CHECK(judgedEdge > 0, "the instrument: plain SMAA blends %d of the moved pixels (an edge's weights are judged)",
          judgedEdge);
    CHECK(keptA > 0, "the rest keeps its history: the cube's edge texels still differ from plain (%d px)", keptA);
    CHECK(wrong == 0, "every moved pixel equals plain SMAA in the frame its input moved (%d of %d differ)", wrong, judged);
    shutdown(x);
    std::printf("engine.smaa_smooth_pixel_gate: %s\n", failures ? "FAIL" : "PASS");
    return failures ? 1 : 0;
}

// ---- shot ------------------------------------------------------------------------------------------------------------
static int shot()
{
    std::printf("== engine.smaa_smooth_shot: a single shot asking the smoothed SMAA draws plain SMAA, exact codes\n");
    Engineered x;
    if (!boot(x, "test-engine-smaa-smooth-shot-ogre.log")) return 1;
    addBrightCube(x);
    View *pv = makeView(x, "plain", AaMethod::Smaa, kBgEdge);
    View *nv = makeView(x, "input", AaMethod::None, kBgEdge);
    if (!pv || !nv) return 1;
    for (View *v : { pv, nv }) enginetest::testCameraLookAt(v, Vec3(0, 0, 3.0f), Vec3(0, 0, 0));
    Levels lv;
    if (!calibrate(x, { pv, nv }, nv, pv, lv, false)) { shutdown(x); return 1; }
    // the smoothed arms, born after the calibration's probes
    View *shotView = makeView(x, "shot", AaMethod::SmaaSmoothed, kBgEdge, PictureHistory::SingleShot);
    View *cv = makeView(x, "frames", AaMethod::SmaaSmoothed, kBgEdge);
    if (!shotView || !cv) return 1;
    for (View *v : { shotView, cv }) enginetest::testCameraLookAt(v, Vec3(0, 0, 3.0f), Vec3(0, 0, 0));
    setExposure({ shotView, pv, cv, nv }, lv.noEdge);
    enginetest::frames(x.e, kSettleFrames);
    Image n0;
    if (!read(nv, n0) || !inputCodes(n0, lv.bgNoEdge, lv.cube, "the edge under the threshold")) { shutdown(x); return 1; }
    setExposure({ shotView, pv, cv, nv }, lv.edge);
    int worstShot = 0, control = 0;
    for (int t = 1; t <= 3; ++t) {
        enginetest::frames(x.e, 1);
        Image si, pi, ci;
        if (!read(shotView, si) || !read(pv, pi) || !read(cv, ci)) { std::printf("FAIL: read at frame %d\n", t); return 1; }
        const int d = differing(si, pi), c = differing(ci, pi);
        std::printf("    frame %d after the step: the shot vs plain %d px; the Frames view vs plain %d px\n", t, d, c);
        worstShot = std::max(worstShot, d);
        control = std::max(control, c);
    }
    CHECK(control > 0, "the instrument: a Frames view asking the smoothed SMAA differs from plain (%d px)", control);
    CHECK(worstShot == 0, "the single shot equals plain SMAA exactly on every frame (worst %d px differ)", worstShot);
    shutdown(x);
    std::printf("engine.smaa_smooth_shot: %s\n", failures ? "FAIL" : "PASS");
    return failures ? 1 : 0;
}

// ---- mover -----------------------------------------------------------------------------------------------------------
// `rects` false: NINE movers, one more than the rects an eye holds (K = 8) - the reset's WHOLESALE path; true: ONE mover
// (no sun, no GI: the list holds its one swept box a frame) - the PER-REGION path, the rect placed in the upper half so
// a rect placed upside down misses it.
static int moverCase(bool rects, bool letterbox)
{
    const char *row = rects ? "engine.smaa_smooth_mover_rect" : "engine.smaa_smooth_mover";
    std::printf("== %s%s: a moved object shows at once - camera still, %s along its edge\n", row,
                letterbox ? " (letterboxed)" : "", rects ? "one mover slides" : "nine movers slide");
    // THE LETTERBOX CASE (the final read's B1): a 384 x 128 target, the camera constraining a 1:1 aspect - the picture
    // drawn in the centre 128 x 128 (bars left and right: chain::letterboxRect), the mover right of the picture's
    // centre (ndc.x ~ 0.6). A rect mapped over the whole target lands ~77 px right of the mover, past SMAA's reach (33 px
    // at preset 2) and the mover's own width - it misses; mapped through the picture's rect, it covers it.
    const unsigned width = letterbox ? 3u * kSize : kSize;
    Engineered x;
    if (!boot(x, letterbox ? "test-engine-smaa-smooth-mover-lb-ogre.log"
                           : rects ? "test-engine-smaa-smooth-mover-rect-ogre.log" : "test-engine-smaa-smooth-mover-ogre.log"))
        return 1;
    const MeshId cube = x.s->createMesh(enginetest::unitCubeMesh());
    PbrParams glow;
    glow.albedo = Colour(0, 0, 0);
    glow.emissive = Colour(1, 1, 1);
    const MaterialId mat = x.s->createPbrMaterial(glow);
    const Quat tilt(0, 0, 0.0174524f, 0.9998477f);   // 2 degrees: long near-horizontal runs
    const Vec3 size = letterbox ? Vec3(0.3f, 0.2f, 0.2f) : rects ? Vec3(0.8f, 0.4f, 0.4f) : Vec3(0.36f, 0.16f, 0.16f);
    const int kMovers = rects ? 1 : 9;
    NodeId movers[9] = {};
    float atX = letterbox ? 0.6f : rects ? -0.5f : -0.75f;
    bool built = true;
    const auto place = [&]() {
        for (int m = 0; m < kMovers; ++m)
            x.s->setNodeTransform(movers[m], rects ? Vec3(atX, 0.5f, 0)
                                                   : Vec3(atX + 0.6f * float(m % 3), 0.55f - 0.5f * float(m / 3), 0),
                                  tilt, size);
    };
    for (int m = 0; m < kMovers; ++m) {
        movers[m] = x.s->createNode();
        built = built && x.s->attachMesh(movers[m], cube, mat);
    }
    place();
    View *sv = makeView(x, "smooth", AaMethod::SmaaSmoothed, 0, PictureHistory::Frames, width);
    View *pv = makeView(x, "plain", AaMethod::Smaa, 0, PictureHistory::Frames, width);
    if (!built || !sv || !pv) return 1;
    for (View *v : { sv, pv }) {
        CameraDesc c = enginetest::testCameraDescLookAt(Vec3(0, 0, 3.0f), Vec3(0, 0, 0));
        c.constrainAspect = letterbox;
        c.aspect = 1.0f;
        v->setCamera(c);
    }
    enginetest::frames(x.e, kSettleFrames);
    Image si, pi;
    if (!read(sv, si) || !read(pv, pi)) { std::printf("FAIL: read\n"); return 1; }
    CHECK(differing(si, pi) == 0, "settled still: smoothed equals plain (%d px differ)", differing(si, pi));
    // THE SLIDE: along x, the cube's long edges' direction, one pixel of its distance (3 m) a frame - the run's ends
    // move and its middle keeps its luma (the pixel test's blind spot). Then still for two frames.
    const float pixel = 2.0f * 3.0f * std::tan(22.5f * 3.14159265f / 180.0f) / float(kSize);
    // THE LAW: the smoothed picture within the dead-band of plain SMAA on every frame of the slide and the frames after
    // the stop (a real change shows at once: SMAA's threshold 0.1 / 2 at preset 2 = 12.75 codes, a whole code 12).
    constexpr int kDeadBandCodes = 12;
    int worst = 0, worstAfter = 0, moved = int(kSize * kSize), regionsSeen = 0, othersSeen = 0;
    bool listAvailable = false;
    Image pPrev = pi;
    for (int t = 1; t <= 22; ++t) {
        if (t <= 20) {
            atX += pixel;
            place();
        }
        enginetest::frames(x.e, 1);
        if (!read(sv, si) || !read(pv, pi)) { std::printf("FAIL: read at frame %d\n", t); return 1; }
        GiChangedRegions list;
        if (t <= 20 && x.s->giChangedRegions(list) && list.available) {
            listAvailable = true;
            int movesListed = 0;
            for (const GiChangedRegion &r : list.regions) {
                movesListed += r.kind == GiRegionKind::Mover ? 1 : 0;
                othersSeen += r.kind == GiRegionKind::Mover ? 0 : 1;
            }
            othersSeen += list.overflow || list.restart ? 1 : 0;
            regionsSeen = t == 1 ? movesListed : (rects ? std::max(regionsSeen, movesListed) : std::min(regionsSeen, movesListed));
        }
        int w = 0;
        for (unsigned py = 0; py < si.height; ++py)
            for (unsigned px = 0; px < si.width; ++px) w = std::max(w, stepAt(si, pi, px, py));
        if (t <= 20) { worst = std::max(worst, w); moved = std::min(moved, differing(pi, pPrev)); }
        else worstAfter = std::max(worstAfter, w);
        if (t == 1 || t == 10 || t == 20 || t > 20)
            std::printf("    frame %d%s: smoothed vs plain worst %d codes (%d px differ)\n", t, t > 20 ? " (still)" : "",
                        w, differing(si, pi));
        pPrev = pi;
    }
    std::printf("    the scene's changed-region list: %s, %s %d mover box(es) a frame of the slide, %d other entries\n",
                listAvailable ? "available" : "none", rects ? "at most" : "at least", regionsSeen, othersSeen);
    if (rects)
        CHECK(listAvailable && regionsSeen == 1 && othersSeen == 0, "the instrument: the PER-REGION path - the list holds "
              "the mover's one swept box a frame and nothing else (%d, %d others)", regionsSeen, othersSeen);
    else
        CHECK(!listAvailable || regionsSeen > 8, "the instrument: the WHOLESALE path - more movers a frame than an eye's 8 "
              "rects (%d), or no list", regionsSeen);
    CHECK(moved > 0, "the instrument: the plain picture moves on every frame of the slide (at least %d px)", moved);
    CHECK(worst <= kDeadBandCodes, "every frame of the slide within the dead-band of plain SMAA (worst %d codes, bar %d)",
          worst, kDeadBandCodes);
    CHECK(worstAfter <= kDeadBandCodes, "the frames after the stop within the dead-band of plain SMAA (worst %d codes, "
          "bar %d)", worstAfter, kDeadBandCodes);
    shutdown(x);
    return failures ? 1 : 0;
}

// `rects`: the one-mover row runs its case twice - the camera filling its target, then letterboxed (the final read's
// B1: the rects map through the picture's rect).
static int mover(bool rects)
{
    moverCase(rects, false);
    if (rects) moverCase(true, true);
    std::printf("%s: %s\n", rects ? "engine.smaa_smooth_mover_rect" : "engine.smaa_smooth_mover", failures ? "FAIL" : "PASS");
    return failures ? 1 : 0;
}

// ---- edit ------------------------------------------------------------------------------------------------------------
/// The cube's material to display code `code` (an EDIT of the scene: a real change).
static void setCubeCode(Engineered &x, MaterialId mat, int code)
{
    PbrParams glow;
    glow.albedo = Colour(0, 0, 0);
    const float l = linearOf(code);
    glow.emissive = Colour(l, l, l);
    x.s->setPbrMaterial(mat, glow);
}

static int edit()
{
    std::printf("== engine.smaa_smooth_edit: a material edit is a real change - plain SMAA in its frame, never smoothed\n");
    Engineered x;
    if (!boot(x, "test-engine-smaa-smooth-edit-ogre.log")) return 1;
    const MaterialId mat = addCube(x, kCubeCode - 1, 0.0f, 0.9f);   // 28 codes over the background: no edge
    View *sv = makeView(x, "smooth", AaMethod::SmaaSmoothed, kBgEdge);
    View *pv = makeView(x, "plain", AaMethod::Smaa, kBgEdge);
    if (!sv || !pv) return 1;
    for (View *v : { sv, pv }) enginetest::testCameraLookAt(v, Vec3(0, 0, 3.0f), Vec3(0, 0, 0));
    enginetest::frames(x.e, kSettleFrames);
    // THE EDITS: the cube's emissive one code up and down (29, 28, 29 codes of contrast: SMAA's edge flips each frame),
    // each a material edit in a scene with no GI - no region names it, so the reset is the fallback's (the scene's
    // material edit serial: wholesale). THE LAW: every frame of the edits and the two after equals plain SMAA exactly.
    const int steps[3] = { kCubeCode, kCubeCode - 1, kCubeCode };
    int worst = 0, flips = 0;
    Image pPrev;
    if (!read(pv, pPrev)) { std::printf("FAIL: read\n"); return 1; }
    for (int t = 1; t <= 5; ++t) {
        if (t <= 3) setCubeCode(x, mat, steps[t - 1]);
        enginetest::frames(x.e, 1);
        Image si, pi;
        if (!read(sv, si) || !read(pv, pi)) { std::printf("FAIL: read at frame %d\n", t); return 1; }
        const int d = differing(si, pi);
        int step = 0;
        for (unsigned py = 0; py < pi.height; ++py)
            for (unsigned px = 0; px < pi.width; ++px) step = std::max(step, stepAt(pi, pPrev, px, py));
        std::printf("    frame %d: smoothed vs plain %d px; the plain picture's largest step %d codes\n", t, d, step);
        worst = std::max(worst, d);
        if (t <= 3 && step >= 4) ++flips;
        pPrev = std::move(pi);
    }
    CHECK(flips == 3, "the instrument: each edit flips plain SMAA's edge (a step of 4 codes or more on %d of 3 frames)",
          flips);
    CHECK(worst == 0, "every frame of the edits and after equals plain SMAA exactly (worst %d px differ)", worst);
    shutdown(x);
    std::printf("engine.smaa_smooth_edit: %s\n", failures ? "FAIL" : "PASS");
    return failures ? 1 : 0;
}

// ---- lamp ------------------------------------------------------------------------------------------------------------
static int lamp()
{
    std::printf("== engine.smaa_smooth_lamp: a lamp write is a real change - plain SMAA in its frame, never smoothed\n");
    Engineered x;
    if (!boot(x, "test-engine-smaa-smooth-lamp-ogre.log")) return 1;
    addBrightCube(x);
    // THE LAMP: a point light at the cube, its range (1 m) over it, that lights nothing visible (the cube's albedo is
    // black, the background unlit): its write moves no pixel. MEASURED: a scene with no GI still lists the write's Lamp
    // box (its range sphere, old joined with new), so the reset is that box's rect (it covers the cube); the scene's
    // light write serial is the fallback for a write the list does not carry.
    const NodeId lampNode = x.s->createNode();
    x.s->setNodeTransform(lampNode, Vec3(0, 0, 0), Quat(0, 0, 0, 1), Vec3(1, 1, 1));
    LightDesc light;
    light.type = LightType::Point;
    light.intensity = 1.0f;
    light.range = 1.0f;
    const bool lit = x.s->setLight(lampNode, light);
    View *pv = makeView(x, "plain", AaMethod::Smaa, kBgEdge);
    View *nv = makeView(x, "input", AaMethod::None, kBgEdge);
    if (!lit || !pv || !nv) return 1;
    for (View *v : { pv, nv }) enginetest::testCameraLookAt(v, Vec3(0, 0, 3.0f), Vec3(0, 0, 0));
    Levels lv;
    if (!calibrate(x, { pv, nv }, nv, pv, lv, false)) { shutdown(x); return 1; }
    View *sv = makeView(x, "smooth", AaMethod::SmaaSmoothed, kBgEdge);   // (born after the calibration's probes)
    if (!sv) return 1;
    enginetest::testCameraLookAt(sv, Vec3(0, 0, 3.0f), Vec3(0, 0, 0));
    setExposure({ sv, pv, nv }, lv.noEdge);
    enginetest::frames(x.e, kSettleFrames);
    // FRAME A: the one-code input step (the edge appears) WITH a lamp write in the same frame - a real change: the
    // reset (the Lamp box's rect over the cube) - plain SMAA in the frame.
    // FRAME B, THE CONTROL: the step back WITHOUT a write - the smoothing engaged: it differs from plain.
    int lampsListed = 0;
    const auto step = [&](float e, bool write) {
        setExposure({ sv, pv, nv }, e);
        if (write) {
            light.intensity += 1.0f;
            x.s->setLight(lampNode, light);
        }
        enginetest::frames(x.e, 1);
        GiChangedRegions list;
        if (write && x.s->giChangedRegions(list) && list.available)
            for (const GiChangedRegion &r : list.regions)
                lampsListed += r.kind == GiRegionKind::Lamp || r.kind == GiRegionKind::LampShadow ? 1 : 0;
        Image si, pi;
        return read(sv, si) && read(pv, pi) ? differing(si, pi) : -1;
    };
    const int withWrite = step(lv.edge, true);
    const int without = step(lv.noEdge, false);
    std::printf("    frame A (the step and a lamp write): smoothed vs plain %d px; frame B (the step back, no write): %d px; "
                "lamp boxes listed with the write: %d\n", withWrite, without, lampsListed);
    CHECK(lampsListed == 1, "the instrument: the write lists its Lamp box (%d)", lampsListed);
    CHECK(without > 0, "the control: a step with no write smooths - it differs from plain (%d px)", without);
    CHECK(withWrite == 0, "the frame of a lamp write equals plain SMAA exactly (%d px differ)", withWrite);
    shutdown(x);
    std::printf("engine.smaa_smooth_lamp: %s\n", failures ? "FAIL" : "PASS");
    return failures ? 1 : 0;
}

int main(int argc, char **argv)
{
    const char *mode = argc > 1 ? argv[1] : "";
    if (std::strcmp(mode, "hold") == 0) return hold();
    if (std::strcmp(mode, "motion") == 0) return motion();
    if (std::strcmp(mode, "pixel_gate") == 0) return pixelGate();
    if (std::strcmp(mode, "shot") == 0) return shot();
    if (std::strcmp(mode, "mover") == 0) return mover(false);
    if (std::strcmp(mode, "mover_rect") == 0) return mover(true);
    if (std::strcmp(mode, "edit") == 0) return edit();
    if (std::strcmp(mode, "lamp") == 0) return lamp();
    std::printf("usage: test_engine_smaa_smooth hold|motion|pixel_gate|shot|mover|mover_rect|edit|lamp\n");
    return 2;
}
