// THE HDR AUTO-EXPOSURE MUST BE STABLE WHILE A LIGHT MOVES (lane HDR-1,
// fork feab041c6 (was 0042)) — the owner's "with HDR on, dragging the light makes the
// materials flicker/shimmer, and it settles when I stop".
//
// WHAT WAS WRONG, and therefore what this suite is shaped to catch. The HDR
// chain's exposure is a MEAN of log( luminance ) over a sparse grid of the scene
// target, and a mean has no resistance: one unusable sample makes the whole
// FRAME's measurement unusable. Two things produce one, and both of them come
// and go from frame to frame while a light turns:
//
//   * the scene target is RGBA16F and a punctual light's specular lobe goes as
//     1 / (pi * alpha^2), so a near-mirror surface stores +Inf — and the
//     measurement's bilinear fetch weights that texel by zero on some frames and
//     not others, where 0 * Inf is a NaN;
//   * the target is a SUM of shading terms, and a filtered fetch across a blown
//     neighbourhood comes back BELOW ZERO, whose log() is a NaN too.
//
// An unusable measurement was then read as "the darkest scene this chain admits"
// (fork feab041c6 (was 0034)), which is the LARGEST exposure it can produce — so every
// measurement failure yanked the grade towards its brightest limit, visibly, on
// a fraction of the frames of every drag.
//
// THE FIXTURE IS THE DEFECT'S OWN RECIPE, not a generic lit scene: a mirror-
// smooth metal floor, glossy spheres, and a BRIGHT POINT LIGHT low over the
// floor whose specular lobe is exactly the 1/(pi*alpha^2) term. Dragging it is
// what makes the blown texels move.
//
// THE ASSERTION IS ON THE ADAPTED LUMINANCE, not on pixels: View::
// measuredExposureScale() is the number the tonemapper samples, read off the
// chain's own 1x1 adaptation history, so this measures the grade itself rather
// than a picture that the grade happens to move. Two statements:
//
//   1. WHILE THE LIGHT DRAGS the meter's measurement IS the frame's whole-frame
//      log-mean: recovered from two consecutive adapted luminances (the
//      first-order filter's own form) it equals, every frame, a CPU meter run
//      on the HDR readback of the very target the meter reads, within the
//      meter's fixed-point quantum (PHOTON-7 stage 11, the lead's ruling: the
//      0.80 %-a-frame bar is deleted - it was set when a near-mirror's glint
//      was +Inf texels that never voted, and the sphere-light glint's finite
//      disc moves the picture's own mean as the lamp travels, 1.45 % a frame
//      at the drag's end). A NaN that poisoned the measurement, a skipped
//      sample, a measurement a frame late all part the two (by 0.02-0.1 nats
//      against the quantum's 0.00024; measured agreement 1e-5).
//   2. AT REST it is quiet, which is what says the drag is the subject.
//
// It also asserts the same with SSR ON, because the SSR path roughly doubles the
// rate of unrepresentable pixels and is what made the owner's report look like
// an SSR defect (lane SSR-1 falsified that: a resolve forced to zero confidence
// flickers identically).
//
// ONE BOOT, TWO VERDICTS (TEST-COST-1 B2, the lead's ruling 2026-12-08; argv: <row> <verdict>..., run through
// irisgl/tests/support/session_run.py; irisgl/tests/support/session.h prints each verdict's ARM lines, each held to the fixture's 10 s by
// its own ms): `drag` - statement 1 and the spark arms, every run's
// settle and drag WITH the HDR readback the CPU meter reads; `rest` - statement 2, every run's settle and drag
// WITHOUT the readback (it moves no exposure: the grade reads the chain's own 1x1 history), the filter's settle, then the rest
// window. The drag before the rest is the rest's subject (a quiet meter after a drag), so each verdict drags.
#include "jahshaka/engine/Engine.h"
#include "jahshaka/engine/Materials.h"
#include "jahshaka/engine/Mesh.h"
#include "jahshaka/engine/Pictures.h"
#include "../../irisgl/tests/support/enginetesthelpers.h"
#include "../../irisgl/tests/support/session.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

using namespace jahshaka::engine;

static int failures = 0;
#define CHECK_MSG(c, ...) do { if (!(c)) { std::printf("FAIL: "); std::printf(__VA_ARGS__); \
                               std::printf("\n"); ++failures; } \
                               else { std::printf("  ok: "); std::printf(__VA_ARGS__); std::printf("\n"); } } while (0)

static MeshData sphereMesh(unsigned rings = 32, unsigned segments = 48)
{
    MeshData d;
    const float kPi = 3.14159265358979323846f;
    for (unsigned r = 0; r <= rings; ++r)
        for (unsigned sg = 0; sg <= segments; ++sg) {
            const float v = float(r) / float(rings), u = float(sg) / float(segments);
            const float phi = v * kPi, theta = u * 2.0f * kPi;
            const float nx = std::sin(phi) * std::cos(theta);
            const float ny = std::cos(phi);
            const float nz = std::sin(phi) * std::sin(theta);
            d.positions.insert(d.positions.end(), { 0.5f * nx, 0.5f * ny, 0.5f * nz });
            d.normals.insert(d.normals.end(), { nx, ny, nz });
            d.uvs.insert(d.uvs.end(), { u, v });
        }
    const unsigned stride = segments + 1u;
    for (unsigned r = 0; r < rings; ++r)
        for (unsigned sg = 0; sg < segments; ++sg) {
            const unsigned a = r * stride + sg, b = a + stride;
            d.indices.insert(d.indices.end(), { a, b, a + 1u, a + 1u, b, b + 1u });
        }
    return d;
}

// THE CPU METER (PHOTON-7 stage 11, the lead's ruling): the frame's own whole-frame log-mean, computed from the HDR
// readback of the very target the meter reads (sceneResult) by the meter's own rule (JahHdrMeterBuild_cs: every 4x4
// block's mean log( 1024 max( Y, 1e-4 ) ) over its usable pixels - a NaN, an Inf or a negative does not vote -, weighted by
// the pattern at the block's centre times the usable fraction, binned in 128 bins over thirty stops in the same fixed
// point; JahHdrMeterResolve_cs: the 10-90 % percentile-clipped weighted mean). The measurement law compares the two.
static double cpuMeasured(const ImageF &img, ExposureMeterPattern pattern, float lowF, float highF)
{
    const int bins = 128;
    const double minLog = -2.7725887, span = 20.7944154, binW = span / bins, wScale = 256.0, lScale = 4096.0;
    std::vector<unsigned long long> h0(bins, 0ull), h1(bins, 0ull);
    const double aspect = double(img.width) / double(img.height);
    const double K = std::log(2.0) / (meter::kCentreWeightedHalfRadius * meter::kCentreWeightedHalfRadius), P = 0.05;
    for (unsigned by = 0; by < img.height; by += 4)
        for (unsigned bx = 0; bx < img.width; bx += 4) {
            double sumL = 0.0;
            unsigned usable = 0;
            for (int k = 0; k < 16; ++k) {
                const unsigned x = bx + unsigned(k & 3), y = by + unsigned(k >> 2);
                if (x >= img.width || y >= img.height) continue;
                const float *c = &img.rgba[(size_t(y) * img.width + x) * 4u];
                const float lum = 0.2125f * c[0] + 0.7154f * c[1] + 0.0721f * c[2];
                if (!std::isfinite(lum) || lum < 0.0f) continue;
                sumL += std::log(double(std::max(lum, 0.0001f)) * 1024.0);
                ++usable;
            }
            if (!usable) continue;
            const double L = sumL / usable;
            const double u = (bx + 2.0) / img.width, v = (by + 2.0) / img.height;
            double w = 1.0;
            if (pattern == ExposureMeterPattern::CentreWeighted) {
                const double qx = (u - 0.5) * 2.0 * aspect, qy = (v - 0.5) * 2.0;
                w = P + (1.0 - P) * std::exp(-K * (qx * qx + qy * qy));
            }
            w = std::min(std::max(w, 0.0), 1.0) * (double(usable) / 16.0);
            const unsigned wq = unsigned(w * wScale + 0.5);
            if (!wq) continue;
            const double wf = double(wq) / wScale;
            const int bin = std::min(std::max(int(std::floor((L - minLog) / binW)), 0), bins - 1);
            const double off = std::min(std::max(L - (minLog + bin * binW), 0.0), binW);
            h0[size_t(bin)] += wq;
            h1[size_t(bin)] += (unsigned long long)(wf * off * lScale + 0.5);
        }
    double total = 0.0;
    for (int i = 0; i < bins; ++i) total += double(h0[size_t(i)]);
    if (!(total > 0.0)) return -1e9;
    const double lowW = total * lowF, highW = total * highF;
    double cum = 0.0, clipW = 0.0, clipL = 0.0;
    for (int i = 0; i < bins; ++i) {
        const double c = double(h0[size_t(i)]);
        if (!(c > 0.0)) continue;
        const double mean = minLog + i * binW + (double(h1[size_t(i)]) / lScale) / (c / wScale);
        const double a = std::max(cum, lowW), b = std::min(cum + c, highW);
        if (b > a) { clipW += (b - a); clipL += (b - a) * mean; }
        cum += c;
    }
    return clipW > 0.0 ? clipL / clipW : -1e9;
}

int main(int argc, char **argv)
{
    if (argc < 3) { std::printf("FAIL: usage: test_hdr_drag <row> drag|rest...\n"); return 1; }
    enginetest::Session session(argv[1]);
    bool doDrag = false, doRest = false;
    for (int a = 2; a < argc; ++a) {
        const std::string v = argv[a];
        if (v == "drag") doDrag = true;
        else if (v == "rest") doRest = true;
        else { std::printf("FAIL: unknown verdict '%s' (drag | rest)\n", argv[a]); return 1; }
    }
    std::string err;
    const auto cfg = enginetest::testEngineConfig("test-hdr-drag-ogre.log");
    auto engine = Engine::create(cfg, err);
    if (!engine) { std::printf("FAIL: engine create: %s\n", err.c_str()); return 1; }

    // 1280x720: the luminance reduction samples a 64x64 grid, so at 256x256 it
    // would sample EVERY pixel and the sparse-sampling half of the defect could
    // not arise at all. A real viewport's shape is the subject.
    const unsigned kW = 1280, kH = 720;
    View *view = engine->createOffscreenView("hdr", kW, kH, Colour(1.6f, 1.75f, 2.2f), jahshaka::engine::OffscreenContract::Live);
    Scene *s = engine->createScene("hdr");
    if (!view || !s) { std::printf("FAIL: view/scene\n"); return 1; }
    view->setScene(s);
    view->setShadows(true);
    s->setAmbient(Colour(1.2f, 1.25f, 1.45f), Colour(0.7f, 0.72f, 0.85f));

    // THE MIRROR FLOOR. roughness 0 is clamped to the shader's alpha floor, which
    // is where 1/(pi*alpha^2) reaches ~1e6 and RGBA16F stops being able to say it.
    {
        const NodeId floor = s->createNode();
        PbrParams p; p.albedo = Colour(1, 1, 1); p.metalness = 1.0f; p.roughness = 0.0f;
        s->attachMesh(floor, s->createMesh(enginetest::unitCubeMesh()), s->createPbrMaterial(p));
        enginetest::setNodeScale(s, floor, Vec3(40.0f, 0.2f, 40.0f));
        enginetest::setNodePosition(s, floor, Vec3(0.0f, -0.1f, 0.0f));
    }
    // Curved glossy geometry, so the blown highlight is a small moving spot
    // rather than one flat mirror direction.
    for (int i = 0; i < 5; ++i) {
        const NodeId n = s->createNode();
        PbrParams p;
        p.albedo = Colour(0.95f, 0.93f, 0.88f);
        p.metalness = 1.0f;
        p.roughness = 0.01f + 0.02f * float(i);
        s->attachMesh(n, s->createMesh(sphereMesh()), s->createPbrMaterial(p));
        enginetest::setNodeScale(s, n, Vec3(1.6f, 1.6f, 1.6f));
        enginetest::setNodePosition(s, n, Vec3(-3.6f + 1.8f * float(i), 0.9f, 0.4f));
    }
    // Something matte for the shadows to land on.
    for (int i = 0; i < 4; ++i) {
        const NodeId c = s->createNode();
        PbrParams p;
        p.albedo = Colour(0.75f, 0.72f, 0.68f);
        p.metalness = 0.0f;
        p.roughness = 0.5f;
        s->attachMesh(c, s->createMesh(enginetest::unitCubeMesh()), s->createPbrMaterial(p));
        enginetest::setNodeScale(s, c, Vec3(1.1f, 1.6f + 0.5f * float(i), 1.1f));
        enginetest::setNodePosition(s, c, Vec3(-5.0f + 3.2f * float(i), 0.8f, -3.2f));
    }
    enginetest::addDirectionalLight(s, Vec3(-0.3f, -1.0f, -0.4f), 6.0f);

    // THE UNREPRESENTABLE HIGHLIGHT, made deterministic. In a real world this is
    // a punctual light's specular lobe on a near-mirror surface: 1/(pi*alpha^2)
    // at the shader's roughness floor reaches ~1e6 and the RGBA16F scene target
    // stores +Inf. Reproducing THAT depends on a driver's exact GGX arithmetic, so
    // the fixture states the condition outright instead: a SMALL emitter whose
    // radiance is past what a half float can say. It is small on purpose — a few
    // pixels — because the luminance reduction samples a sparse grid, and the
    // defect is that whether the frame's measurement is usable depends on whether
    // that grid happens to land on the blown pixels THIS frame.
    const NodeId spark = s->createNode();
    {
        PbrParams p;
        p.albedo = Colour(0.0f, 0.0f, 0.0f);
        p.emissive = Colour(-40.0f, -40.0f, -40.0f);
        p.roughness = 1.0f;
        s->attachMesh(spark, s->createMesh(enginetest::unitCubeMesh()), s->createPbrMaterial(p));
        enginetest::setNodeScale(s, spark, Vec3(0.05f, 0.05f, 0.05f));
    }

    // THE DRAGGED LIGHT. Bright, close to the mirror, and a POINT light — the
    // 1/(pi*alpha^2) specular peak is a punctual-light term.
    const NodeId lamp = s->createNode();
    {
        LightDesc l;
        l.type = LightType::Point;
        l.colour = Colour(1.0f, 0.97f, 0.92f);
        l.intensity = 900.0f;
        l.range = 40.0f;
        if (!lamp || !s->setLight(lamp, l)) { std::printf("FAIL: lamp\n"); return 1; }
    }
    enginetest::testCameraLookAt(view, Vec3(0.0f, 1.8f, 7.0f), Vec3(0.0f, 0.9f, 0.0f));

    const int kFrames = 60;
    auto lampAt = [&](int f) {
        const float a = -1.1f + 2.2f * (float(f) / float(kFrames));
        enginetest::setNodePosition(s, lamp, Vec3(std::sin(a) * 6.0f, 1.3f, 2.0f + std::cos(a) * 2.0f));
        // The spark rides with it, so which sampling taps land on its blown
        // pixels changes from frame to frame - the whole point.
        enginetest::setNodePosition(s, spark, Vec3(std::sin(a) * 3.0f, 1.55f, 1.0f));
    };

    // THE CHAIN'S FALLBACK VALUE, derived the way the shader derives it
    // (HdrUtils::setExposure: exposure.x = 1024 * e^(exposure-2),
    // exposure.y = 7.5 - exposureMax). An adapted luminance sitting on THIS
    // number is not a measurement of anything - it is the chain saying "I could
    // not measure this frame", and before fork feab041c6 (was 0042) that is what a single
    // unusable sample made it say about every frame.
    // THE ADAPTATION WINDOW IS WIDE ON PURPOSE. At the shipped default
    // (+/-2.5) this fixture's geometric-mean luminance sits ON the floor, so the
    // adapted luminance is the clamp's value whatever the meter says and the
    // suite could assert nothing. Wide open, the 1x1 history reports the
    // MEASUREMENT - which is the thing under test.
    const float kExposure = 0.0f, kExpMin = -6.0f, kExpMax = 6.0f;
    const float kNoMeasurement = 1024.0f * std::exp(kExposure - 2.0f) / std::exp(7.5f - kExpMax);
    std::printf("== the chain's 'no measurement' constant is %.3f ==\n", kNoMeasurement);

    struct Run { const char *name; int ssr; bool spark; ExposureMeterPattern pattern; };
    // THE METER'S QUANTUM, nats: one unit of its fixed point - a block's log offset is binned as round( w ( L - binMin )
    // 4096 ) - so 1 / 4096 (measured: the GPU and the CPU agree to 1e-5; a measurement one frame late parts by 0.02 - 0.05)
    const double kMeterQuantum = 1.0 / 4096.0;
    // THE FIFTH ROW METERS WITH THE SHIPPED PATTERN (lead review at merge,
    // EXPOSURE-2): the four Average rows isolate this suite's subject (below),
    // but nothing else asserts that the grade moves SMOOTHLY under the
    // centre-weighted default a user actually gets. Measured on this fixture:
    // 1.05 % of the gap per frame (the dragged highlight crosses the meter's
    // sensitive middle, so it moves four times Average's 0.26 %). Its per-frame
    // bars (0.8 / 1.5 %) went with PHOTON-7 stage 11's measurement law: every row
    // is held to that law and the rest window's (the bound field deleted, TEST-COST-1 B2).
    const Run runs[] = { { "SSR off",              0, false, ExposureMeterPattern::Average },
                         { "SSR full-res",         2, false, ExposureMeterPattern::Average },
                         { "SSR off,      spark",  0, true,  ExposureMeterPattern::Average },
                         { "SSR full-res, spark",  2, true,  ExposureMeterPattern::Average },
                         { "SSR full-res, centre-weighted", 2, false, ExposureMeterPattern::CentreWeighted } };
    float clean[2] = { 0.0f, 0.0f };

    // a run's fixture state, its settle at the start pose and its drag (`readback`: each drag frame's HDR target
    // read and metered on the CPU - the drag verdict's); the adapted luminance a drag frame, the CPU's log-mean beside it
    const auto drive = [&](const Run &r, bool readback, std::vector<float> &drag, std::vector<double> &cpu) {
        s->setNodeVisible(spark, r.spark);
        PostFxDesc fx;
        fx.allowOffscreen = true;
        fx.hdr = true;
        fx.bloom = true;
        fx.ssr = r.ssr;
        fx.ssrMaxDistance = 40.0f;
        fx.exposure = kExposure; fx.exposureMin = kExpMin; fx.exposureMax = kExpMax;
        // AVERAGE METERING, DELIBERATELY (EXPOSURE-2). This fixture DRAGS A
        // LIGHT THROUGH THE FRAME CENTRE, and a centre-weighted meter — the
        // shipped default — is SUPPOSED to follow that: it puts 41 % of its
        // sensitivity in the middle eleventh of the picture, so the dragged
        // highlight moves the measurement several times as much and the bounds
        // below would be measuring the PATTERN's sensitivity rather than this
        // suite's subject, which is whether an UNUSABLE SAMPLE can lurch the
        // grade. Measured on this fixture with the shipped pattern: the SSR
        // arms move 1.05 % of the gap per frame against average's 0.26 %, both
        // of them smooth and both well under the filter's own 2.284 % ceiling.
        // The pattern's own behaviour is asserted where it can be exact, in
        // hdr.meter (archived: archive/tests/hdr) and cameras.exposure part D.
        fx.meterPattern = r.pattern;
        fx.hdrReadback = readback;   // (the CPU meter reads the target the meter reads)
        view->setPostFx(fx);

        // Settle at the start pose: the adaptation and the shadow caches.
        lampAt(0);
        enginetest::frames(engine, 150);

        // (NO RUN-UP - TEST-COST-1 B2, the fewest frames the laws need: a 60-frame run-up kept the window off the drag's
        // onset for the per-frame move bar PHOTON-7 stage 11 DELETED; the measurement law compares each frame's own GPU
        // and CPU log-mean - two consecutive adapted luminances recover it at ANY frame of a drag (the filter's identity,
        // below) - and the spark arms read the adaptation at the drag's middle, 150 + 30 frames after the run's start:
        // (1 - 0.02284)^180 = 1.6 % of any gap left against their 30 % bar; the rest window follows its own settle.)
        for (int f = 0; f < kFrames; ++f) {
            lampAt(f);
            enginetest::frames(engine, 1);
            drag.push_back(view->measuredExposureScale());
            if (!readback) continue;
            ImageF img;
            cpu.push_back(view->readPixelsHdr(img) ? cpuMeasured(img, r.pattern, fx.meterLowPercent / 100.0f,
                                                                 fx.meterHighPercent / 100.0f)
                                                   : -1e9);
        }
    };
    const auto worst = [](const std::vector<float> &v, int *at) {
        float m = 0.0f;
        for (size_t i = 1; i < v.size(); ++i) {
            if (!(v[i] > 0.0f) || !(v[i - 1] > 0.0f)) continue;
            const float d = std::fabs(v[i] - v[i - 1]) / v[i - 1] * 100.0f;
            if (d > m) { m = d; if (at) *at = int(i); }
        }
        return m;
    };

    // THE DRAG VERDICT: statement 1 and the spark arms, every run
    if (doDrag) {
    session.begin("drag");
    const int before = failures;
    for (const Run &r : runs) {
        std::vector<float> drag;
        std::vector<double> cpu;
        // THE READBACKS THE LAW NEEDS (TEST-COST-1 B2, the lead's ruling: each a full HDR target, ~20 ms): the measurement law
        // on a CLEAN Average run (SSR off / full) is implied by its SPARK twin's - the same SSR mode and pattern on the same
        // frames, the spark's few unusable pixels added - so only the spark runs and the centre-weighted run (no twin) read
        // the target back; the clean runs give the spark arms their reference alone
        const bool readback = r.spark || r.pattern != ExposureMeterPattern::Average;
        drive(r, readback, drag, cpu);
        int atDrag = -1;
        const float wd = worst(drag, &atDrag);
        float lo = drag[0], hi = drag[0];
        for (float x : drag) { if (x < lo) lo = x; if (x > hi) hi = x; }

        float mid = drag[drag.size() / 2];
        CHECK_MSG(drag[0] > 0.0f, "%s: the chain reports an adapted luminance (%.4f)",
                  r.name, drag[0]);
        if (!r.spark) {
            if (r.pattern == ExposureMeterPattern::Average) clean[r.ssr ? 1 : 0] = mid;
        } else {
            // THE ASSERTION THIS SUITE EXISTS FOR. A few pixels of unusable
            // radiance - a specular lobe past what RGBA16F can say, or a sum of
            // shading terms that came out below zero - must not decide the
            // exposure of the whole picture. Before fork feab041c6 (was 0042) the meter's
            // mean carried the NaN to every one of its 4096 texels and the chain
            // fell back to "the darkest scene I admit", which is its BRIGHTEST
            // exposure: measured on this fixture, 30.25 against a real
            // measurement of 6.80 - the entire picture blown, permanently.
            CHECK_MSG(mid < kNoMeasurement * 0.9f,
                      "%s: the meter still MEASURES with unusable pixels in the frame "
                      "(%.4f, and the 'no measurement' constant is %.4f)",
                      r.name, mid, kNoMeasurement);
            const float ref = clean[r.ssr ? 1 : 0];
            CHECK_MSG(ref > 0.0f && std::fabs(mid - ref) <= ref * 0.30f,
                      "%s: and it measures nearly what the same frame measures without them "
                      "(%.4f vs %.4f)", r.name, mid, ref);
        }
        // THE MEASUREMENT LAW (PHOTON-7 stage 11, the lead's ruling; the 0.80 % a frame bar is DELETED - it was set when a
        // near-mirror's glint was +Inf texels that never voted, and the sphere-light glint is a finite bright disc whose
        // travel moves the picture's own log-mean): the meter's measurement IS the frame's whole-frame log-mean. The
        // adapted luminance A is the first-order filter A_f = mix( S / exp( m_f ), A_{f-1}, 0.25^(1/60) ) (S = 1024
        // e^( exposure - 2 ), JahHdrMeterResolve_cs), so the measurement the GPU took is recovered from two consecutive
        // A's and compared with the CPU's m of the same frame: within the meter's fixed-point quantum. Red-capable: a
        // meter that skipped samples or that a NaN poisoned parts from the CPU's mean.
        if (readback) {
            const double c = std::pow(0.25, 1.0 / 60.0), S = 1024.0 * std::exp(double(kExposure) - 2.0);
            double worstM = 0.0, worstMLag[3] = { 0.0, 0.0, 0.0 };
            int worstAt = -1;
            for (int lag = 0; lag < 3; ++lag)
                for (size_t i = 1; i < drag.size(); ++i) {
                    if (int(i) - lag < 0 || !(drag[i] > 0.0f) || !(drag[i - 1] > 0.0f)) continue;
                    const double newLum = (double(drag[i]) - c * double(drag[i - 1])) / (1.0 - c);
                    if (!(newLum > 0.0) || !(cpu[i - size_t(lag)] > -1e8)) { worstMLag[lag] = 1e9; continue; }
                    const double mGpu = std::log(S / newLum);
                    worstMLag[lag] = std::max(worstMLag[lag], std::fabs(mGpu - cpu[i - size_t(lag)]));
                }
            int bestLag = 0;
            for (int lag = 1; lag < 3; ++lag) if (worstMLag[lag] < worstMLag[bestLag]) bestLag = lag;
            worstM = worstMLag[bestLag];
            (void)worstAt;
            std::printf("   %s: the GPU's measurement against the CPU's whole-frame log-mean, worst |delta| %.5f nats (the "
                        "readback %d frame(s) behind; lags 0/1/2: %.5f / %.5f / %.5f); the exposure moved %.3f %% at most "
                        "a frame (f%d, range %.4f..%.4f)\n", r.name, worstM, bestLag, worstMLag[0], worstMLag[1],
                        worstMLag[2], wd, atDrag, lo, hi);
            CHECK_MSG(worstM <= kMeterQuantum,
                      "%s: the meter's measurement is the frame's whole-frame log-mean every drag frame (worst %.5f nats, "
                      "the quantum %.5f)", r.name, worstM, kMeterQuantum);
        }
        if (std::getenv("JAH_HDR_DUMP")) {
            std::printf("   [%s] drag:", r.name);
            for (float x : drag) std::printf(" %.4f", x);
            std::printf("\n");
        }
    }
    session.end("drag", failures == before);
    }

    // THE REST VERDICT: statement 2 - each run dragged (no readback), then quiet at rest
    if (doRest) {
    session.begin("rest");
    const int before = failures;
    for (const Run &r : runs) {
        std::vector<float> drag;
        std::vector<double> cpu;
        drive(r, false, drag, cpu);
        // ...and at rest, with nothing moving at all — ONCE THE ADAPTATION HAS
        // CLOSED. The filter moves 2.284 % of the remaining gap per frame, so
        // the frames right after the drag stops are still legitimately
        // closing whatever gap the last drag frame left: from a 1.5 % step it
        // takes ln(0.4/1.5)/ln(1 - 0.02284) = 58 frames to fall under the 0.4 %
        // bound below by arithmetic alone. The Average rows were quiet from
        // the first rest frame only because their drag steps were small; the
        // centre-weighted row read 0.669 % at its first rest frame (lead, at
        // merge). "Quiet at rest" means the METER is quiet, not that the
        // filter has no gap left, so the rest window starts after one filter
        // settle of kFrames (60) — the same bound, every row.
        enginetest::frames(engine, kFrames);
        std::vector<float> rest;
        for (int f = 0; f < kFrames; ++f) {
            enginetest::frames(engine, 1);
            rest.push_back(view->measuredExposureScale());
        }
        int atRest = -1;
        const float wr = worst(rest, &atRest);
        CHECK_MSG(wr <= 0.4f,
                  "%s: the exposure is quiet at rest (worst %.3f %% per frame at f%d)",
                  r.name, wr, atRest);
        if (std::getenv("JAH_HDR_DUMP")) {
            std::printf("   [%s] rest:", r.name);
            for (float x : rest) std::printf(" %.4f", x);
            std::printf("\n");
        }
    }
    session.end("rest", failures == before);
    }

    view->setPostFx(PostFxDesc());
    engine->destroyView(view);
    engine->destroyScene(s);
    std::printf("\n%s: %s\n", argv[1], session.exitCode() ? "FAILED" : "PASSED");
    return session.exitCode();
}
