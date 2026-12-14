// engine.reference_furnace / _lamp_plane / _mirror / _seeds / _streams / _cull / _back_face / _sky (PHOTON-REBUILD S0
// a3, a4; SPECS/team/architect/DESIGN-photon-S0.md § 5) - THE REFERENCE AGAINST CLOSED FORMS. Scene::reference
// (rq_reference.comp, a plain path tracer over the scene's own TLAS and tables) on scenes whose radiance is known exactly;
// one row a proof, a 64 x 64 picture, 32 batches of 64 paths a pixel.
// THE LAW OF A PICTURE, for an estimate E_i of a known L_i with its published SE_i, over the N judged pixels of ONE
// channel (a grey scene's channels are the same paths, never independent judges); eps L_i the fp32 floor (eps = 1e-5 a
// row of fp32 sums: a batch's 64 samples summed in fp32 before the double fold, 64 roundings of 2^-24 = 3.8e-6, x 2.6 for
// the hit point's float error through a falloff):
//   (a) OUTSIDE: the share with |E_i - L_i| > 3 sigma_i is at most outsideBar = p + 3 sqrt(p (1 - p) / N), sigma_i^2 =
//       s_i^2 + (eps L_i)^2, s_i^2 THE REFEREE's ONE OUTSIDE LAW (tests/support/referenceoutside.h outsideSigma; its
//       derivation in tests/support/referencelaw.h, OUTSIDE): the mean SE_j^2 of i's LIKE neighbours (the judged pixels
//       j != i of its 5 x 5 window with SE_j^2 within 4x of SE_i^2, at least 4 of them; else SE_i itself), p the mean
//       over the judged pixels of P(|t_nu_i| > 3), nu_i Satterthwaite's count of the pool (744 for a full window at 32
//       batches: 0.279 %). WHY NOT THE PIXEL's OWN SE: SE_i is estimated from 32 batch means of a SKEWED path sum, and
//       the estimate is correlated with the pixel's own mean (the paths that raise a batch's mean raise its spread), so
//       (E_i - L_i) / SE_i has tails heavier than even a Student t_31 (measured on the furnace, the lit boxes, the mirror:
//       |z| > 3 at 0.68-0.95 % against t_31's 0.53 %; the studentised mean's known bias on skewed data). WHY LIKE
//       NEIGHBOURS, i LEFT OUT: the pool is independent of E_i, and a noise edge never pools a loud side with a quiet one
//       (the plain 5 x 5 pool false-reds the loud side: the referencelaw.h derivation). 3 sqrt(p (1 - p) / N) the
//       binomial error of a share of N independent pixels.
//   (b) BIAS: z = sum(E_i - L_i) / sqrt(sum (SE_i^2 + (eps L_i)^2)) within 3 (a sum of N independent errors: Gaussian);
//   and the answer is never refused: no path or ray cut, nothing non-finite, no stray hit, no sky escape.
// THE SCENES (every Lambert material kS = 0: JahBrdf's coupled lobe is then rho / pi exactly; the ambient black, so a
// constant black sky, unless the row says):
//   furnace    - a SEALED BOX (six slabs) of albedo rho = 0.5 emitting E = 0.25 everywhere, seen from inside: every
//                pixel L = sum_k E rho^k = E / (1 - rho) = 0.5 (each bounce returns rho of what arrives, the box
//                closed). Proves the bounces, the roulette (an undivided survivor is biased low) and the bound (a cut
//                path refuses). Energy is conserved to the row's SE: a tracer that loses or gains it fails here.
//   lamp_plane - ONE POINT LAMP of intensity I over a Lambert plane of albedo rho, from straight above: the lamp's row
//                carries colour x I x pi (OgreScene::setLight's power scale), the kernel's kD is rho / pi, so
//                L = rho I cos / d^2 x the window saturate(1 - (d / R)^4)^2 (JahBrdf jahLightAttenuation; its source
//                clamp max(d^2, r^2) out of reach at d >= 2 > r = 0.01), averaged over the pixel on a 16 x 16 grid. A
//                plane sees nothing of itself and the sky is black: no indirect term. Proves the light rows, the NEE,
//                its cosine and its shadow ray.
//   mirror     - A METAL PLANE (metalness 1, albedo = F0 = (0.9, 0.6, 0.3), roughness 0: the GGX alpha floor 0.001)
//                under a box EMITTING 3.0 (albedo 0): L = 3 F(mu), F = F0 + (1 - F0)(1 - mu)^5 (JahBrdf's lobe, w = 1,
//                whose directional albedo at alpha 0.001 is F to 1e-5), where the whole lobe lands on the box; 0 where
//                none of it does. The GGX lobe has heavy tails: a half-vector's slope along one axis is a Student t of
//                two degrees of freedom scaled by alpha, P(s > t) = (1 - t / sqrt(a^2 + t^2)) / 2 ~ a^2 / (4 t^2), and
//                the reflected ray turns by twice the half-vector. INSIDE: every 4 x 4 sub-ray's reflection 0.2 rad
//                inside the box's image (t = 100 a: 2.5e-5 an edge, 1e-4 for four) - L = 3 F within eps 1e-4.
//                OUTSIDE: 0.032 rad outside (t = 16 a: 9.8e-4) - L under 3e-3 F + 3 SE. The edge's other pixels are
//                not judged. Proves the BRDF draw and its mixture pdf on a near-delta lobe. Channel 0 (red) judged.
//   seeds      - the furnace three times: seeds 1 and 2 at 64 paths a batch, seed 3 at 16. (i) z_i = (A_i - B_i) /
//                sqrt(SEa_i^2 + SEb_i^2) is a Welch t of ~62 degrees of freedom, variance 62 / 60, its sample
//                variance over N within 4 sqrt(2 / N) x 1.2 (the chi-square spread of a variance, widened for the t's
//                fourth moment) - THE SE IS HONEST; (ii) THE VARIANCE LAW: a batch mean of n paths has variance
//                sigma^2 / n, so sum SE_C^2 / sum SE_A^2 = 64 / 16 = 4 (each SE^2 unbiased), within 6 sqrt(2 x 2 / 31 / N)
//                (each sum's relative spread sqrt(2 / 31 / N), two sums, 4 sd x 1.5 for the batch means' kurtosis).
//   streams    - THE PIXELS ARE INDEPENDENT (S0 a4 (1): every random number a hash of its whole key, jah_ref_random.glsl):
//                the furnace K = 64 times at seeds 100..163 (16 paths a batch). Each take's PICTURE-WIDE error
//                z_k = sum_i (E_i - L) / sqrt(sum_i (SE_i^2 + (eps L)^2)) over all N = 4096 pixels (L = 0.5 at every one,
//                edges included). If the pixels' errors are independent, var(sum) = sum var_i, which sum SE_i^2 estimates
//                unbiased with N x 31 degrees of freedom (its own error 0.4 %): z_k is a standard normal (a sum of 4096
//                x 512 paths), so the mean of z_k^2 over K is 1 within 3 sqrt(2 / K) = 0.53 (the chi-square of K, 3 sd).
//                Pixels that share streams add their covariances: a share f of pixels in twin pairs whose paths agree
//                (a furnace's path value is a function of its random numbers alone) gives E[z^2] = 1 + f - the
//                picture-wide SE would be understated. (a3's state shared at f = N x 2048 / 2^32 = 0.002 here, under
//                this row's reach: engine.reference_stream_keys counts it on the keys at 1080p.)
//   cull       - THE CAMERA VERTEX's CULL (the lead's ruling (4)): the camera inside a cube C (albedo 0.5, emitting 0.25)
//                with a wall W emitting 3.0 (albedo 0) beyond it. C Back-culled: every camera ray passes C's back face
//                as the raster does and sees W: L = 3.0 exactly. C TwoSided: C's inside is drawn and shades, a
//                furnace: L = 0.25 / (1 - 0.5) = 0.5. C Front-culled (the mirrored case): its inside is what it draws,
//                so the same furnace, 0.5.
//   back_face  - A ONE-SIDED SURFACE's BACK AT A LATER VERTEX BLOCKS AND RETURNS NO LIGHT (ruling (4); the engine's
//                gi.back_face_blocks): the camera and a Lambert slab S (rho 0.5, its top seen) inside a cube C emitting
//                1.0 (albedo 0). C Back-culled: the camera passes C's back, and every bounce from S's top meets C's
//                inside - L = 0 exactly. The control, C TwoSided: S's top sees C's emitting inside over its whole
//                hemisphere, L = rho x 1.0 = 0.5.
//   sky        - THE SKY (ruling (5)): (i) the furnace SEALED under a drawn atmosphere sky is ACCEPTED, 0.5, no escape;
//                (ii) a Lambert plane (rho 0.5) under a CONSTANT sky of radiance 0.8 (a uniform ambient, sh[0..2]) is
//                read: L = rho x 0.8 = 0.4 (its top sees the sky's whole hemisphere); (iii) the same plane under the
//                atmosphere sky is REFUSED by name, its escapes counted above 0 (the control that reads non-zero).
// RED ONCE (spikes/photon-s0a3/red-once/<row>.txt): furnace - the roulette's survivor left undivided; lamp_plane - the
// NEE's cosine dropped; mirror - the metal's F0 taken as the dielectric 0.04; seeds - the batch left out of the path's
// stream (every batch the same: SE 0); cull - the camera vertex's cull test removed; back_face - the later vertex's
// block removed; sky - the escape count removed; streams (spikes/photon-s0a4/red-once/) - the pixel left out of the key.
#include "jahshaka/engine/Engine.h"
#include "jahshaka/engine/Reference.h"
#include "jahshaka/engine/Sky.h"
#include "../support/enginetesthelpers.h"
#include "../support/referenceoutside.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

using namespace jahshaka::engine;

static int gFailures = 0;
#define CHECK(cond, ...) do { if (cond) { std::printf("ok:   "); std::printf(__VA_ARGS__); std::printf("\n"); } \
    else { std::printf("FAIL: "); std::printf(__VA_ARGS__); std::printf("\n"); ++gFailures; } std::fflush(stdout); } while (0)

namespace {

constexpr unsigned kSize = 64;
constexpr double kEps = 1e-5;
constexpr double kTailP = 0.002786;   // P(|t_775| > 3): mirror_outside's tail, 25 pixels x 31
constexpr unsigned kBatches = 32;     // the tail above is for 31 degrees of freedom a pixel: the questions ask exactly 32

struct V3 { double x, y, z; };
V3 operator+(V3 a, V3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
V3 operator-(V3 a, V3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
V3 operator*(V3 a, double s) { return {a.x * s, a.y * s, a.z * s}; }
double dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
V3 norm(V3 a) { return a * (1.0 / std::sqrt(dot(a, a))); }

NodeId slab(Scene *s, const PbrParams &p, const Vec3 &pos, const Vec3 &scale)
{
    const NodeId node = s->createNode();
    const MeshId mesh = s->createMesh(enginetest::unitCubeMesh());
    const MaterialId mat = s->createPbrMaterial(p);
    if (!node || !mesh || !mat || !s->attachMesh(node, mesh, mat)) return 0;
    s->setNodeTransform(node, pos, Quat(), scale);
    return node;
}

PbrParams lambert(float rho, float emit)
{
    PbrParams p;
    p.albedo = Colour(rho, rho, rho);
    p.metalness = 0.0f;
    p.roughness = 1.0f;
    p.specularColour = Colour(0.0f, 0.0f, 0.0f);   // kS 0: the coupled lobe is Lambert exactly (JahBrdf)
    p.emissive = Colour(emit, emit, emit);
    return p;
}

/// A pinhole of vertical field `fovDeg`, square: x = right tan, y = up tan, z = forward.
ReferenceCamera pinhole(V3 o, V3 forward, V3 up, double fovDeg)
{
    const V3 f = norm(forward), u0 = norm(up);
    const V3 r = norm(V3{f.y * u0.z - f.z * u0.y, f.z * u0.x - f.x * u0.z, f.x * u0.y - f.y * u0.x});
    const V3 u = V3{r.y * f.z - r.z * f.y, r.z * f.x - r.x * f.z, r.x * f.y - r.y * f.x};
    const double t = std::tan(fovDeg * 3.14159265358979 / 360.0);
    ReferenceCamera c;
    const V3 x = r * t, y = u * t;
    c.origin[0] = float(o.x); c.origin[1] = float(o.y); c.origin[2] = float(o.z);
    c.x[0] = float(x.x); c.x[1] = float(x.y); c.x[2] = float(x.z);
    c.y[0] = float(y.x); c.y[1] = float(y.y); c.y[2] = float(y.z);
    c.z[0] = float(f.x); c.z[1] = float(f.y); c.z[2] = float(f.z);
    return c;
}
/// The ray through (px, py) of the picture (row 0 the top), as the kernel makes it.
V3 rayOf(const ReferenceCamera &c, double px, double py)
{
    const double nx = 2.0 * px / kSize - 1.0, ny = 1.0 - 2.0 * py / kSize;
    return norm(V3{c.x[0] * nx + c.y[0] * ny + c.z[0], c.x[1] * nx + c.y[1] * ny + c.z[1],
                   c.x[2] * nx + c.y[2] * ny + c.z[2]});
}

ReferenceQuestion question(const ReferenceCamera &cam, uint32_t seed, unsigned samples = 64)
{
    ReferenceQuestion q;
    q.width = q.height = kSize;
    q.camera[0] = cam;
    q.batches = kBatches;
    q.samplesPerBatch = samples;
    q.seed = seed;
    return q;
}

struct Judge {
    struct Px { size_t i; double d, se2, floor2; };
    std::vector<Px> px;
    void add(size_t i, double e, double se, double L, double eps)
    {
        px.push_back({i, e - L, se * se, (eps * L) * (eps * L)});
    }
    void verdict(const char *what, size_t atLeast)
    {
        // (a) each pixel against the reference's variance pooled over its LIKE neighbours: the ONE law,
        // tests/support/referenceoutside.h (the header says why)
        std::vector<double> se2(size_t(kSize) * kSize, 0.0);
        std::vector<uint8_t> judged(se2.size(), 0);
        for (const Px &p : px) {
            se2[p.i] = p.se2;
            judged[p.i] = 1;
        }
        const enginetest::OutsideSigma pooled =
            enginetest::outsideSigma(int(kSize), int(kSize), se2, judged, int(kBatches), 3.0);
        size_t outside = 0;
        double sumD = 0.0, sumS2 = 0.0;
        for (const Px &p : px) {
            if (!(std::fabs(p.d) <= 3.0 * std::sqrt(pooled.var[p.i] + p.floor2))) ++outside;
            sumD += p.d;
            sumS2 += p.se2 + p.floor2;
        }
        const size_t n = px.size();
        const double share = n ? double(outside) / double(n) : 1.0;
        const double bar = enginetest::outsideBar(pooled.tail, double(n ? n : 1), 3.0, 0.0);
        const double z = sumS2 > 0.0 ? sumD / std::sqrt(sumS2) : (sumD == 0.0 ? 0.0 : 1e30);
        std::printf("%s: P %.4f %%, %ld of %ld pixels on their own SE\n", what, 100.0 * pooled.tail, pooled.own, pooled.n);
        std::printf("LAW reference.%s.outside %.4f %% <= %.4f\n", what, 100.0 * share, 100.0 * bar);
        std::printf("LAW reference.%s.bias_z %.3f x <= 3\n", what, z);
        CHECK(n >= atLeast, "%s: %zu pixels judged (at least %zu)", what, n, atLeast);
        CHECK(share <= bar, "%s: (a) %zu of %zu outside 3 sigma (%.3f %%, the bar %.3f %%)", what, outside, n,
              100.0 * share, 100.0 * bar);
        CHECK(std::fabs(z) <= 3.0, "%s: (b) the summed error z = %.3f within 3", what, z);
    }
};

double meanOf(const ReferenceAnswer &a, size_t i, int c) { return a.mean[size_t(ReferenceTerm::Whole)][i * 3u + c]; }
double seOf(const ReferenceAnswer &a, size_t i, int c) { return a.se[size_t(ReferenceTerm::Whole)][i * 3u + c]; }

std::string refusalsOf(const ReferenceAnswer &a)
{
    std::string names;
    for (const ReferenceRefused &r : a.refusals) names += std::string(" \"") + referenceRefusalName(r.what) + "\"";
    return names.empty() ? std::string(" none") : names;
}

/// Asks, times (WALL) and prints; true when answered (refused or not).
bool ask(Engine *e, Scene *s, const ReferenceQuestion &q, ReferenceAnswer &a, const char *what)
{
    const auto t0 = std::chrono::steady_clock::now();
    const bool ok = s->reference(q, a);
    const double sec = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    const double paths = double(q.width) * q.height * q.cameras * q.batches * q.samplesPerBatch;
    std::printf("%s: %ux%u x %u camera(s), %u batches of %u paths: %.3f s WALL, %.1f ns a path; refusals%s; cut %llu, "
                "non-finite %llu, stray %llu, sky escapes %llu\n",
                what, q.width, q.height, q.cameras, q.batches, q.samplesPerBatch, sec, 1e9 * sec / paths,
                refusalsOf(a).c_str(), a.cutPaths, a.nonFinite, a.strays, a.skyEscapes);
    CHECK(ok, "%s: Scene::reference answered (%s)", what, ok ? "" : e->lastError().c_str());
    if (ok && a.refusals.empty()) {   // the noise a path carries (the cost law's input: the report's numbers)
        std::vector<double> rel;
        for (size_t i = 0; i < a.pure.size(); ++i) {
            const double m = a.mean[size_t(ReferenceTerm::Whole)][i * 3u], s = a.se[size_t(ReferenceTerm::Whole)][i * 3u];
            if (a.pure[i] && m > 0.0) rel.push_back(s / m);
        }
        if (!rel.empty()) {
            std::nth_element(rel.begin(), rel.begin() + long(rel.size() / 2), rel.end());
            const double r = rel[rel.size() / 2];
            std::printf("%s: the median relative SE %.5f at %.0f paths a pixel: a path's relative sd %.3f\n", what, r,
                        double(q.batches) * q.samplesPerBatch, r * std::sqrt(double(q.batches) * q.samplesPerBatch));
        }
    }
    return ok;
}
/// Asks and requires an answer that is not refused.
bool answered(Engine *e, Scene *s, const ReferenceQuestion &q, ReferenceAnswer &a, const char *what)
{
    if (!ask(e, s, q, a, what)) return false;
    CHECK(a.refusals.empty(), "%s: not refused", what);
    return a.refusals.empty();
}

/// Every pure pixel's red channel against one constant L.
void judgeConstant(const ReferenceAnswer &a, double L, const char *what)
{
    Judge j;
    for (size_t i = 0; i < size_t(kSize) * kSize; ++i)
        if (a.pure[i]) j.add(i, meanOf(a, i, 0), seOf(a, i, 0), L, kEps);
    j.verdict(what, 1000);
}

void furnaceScene(Scene *s, float rho, float emit)
{
    const PbrParams w = lambert(rho, emit);
    slab(s, w, Vec3{0.0f, -1.1f, 0.0f}, Vec3{2.4f, 0.2f, 2.4f});
    slab(s, w, Vec3{0.0f, 1.1f, 0.0f}, Vec3{2.4f, 0.2f, 2.4f});
    slab(s, w, Vec3{-1.1f, 0.0f, 0.0f}, Vec3{0.2f, 2.4f, 2.4f});
    slab(s, w, Vec3{1.1f, 0.0f, 0.0f}, Vec3{0.2f, 2.4f, 2.4f});
    slab(s, w, Vec3{0.0f, 0.0f, -1.1f}, Vec3{2.4f, 2.4f, 0.2f});
    slab(s, w, Vec3{0.0f, 0.0f, 1.1f}, Vec3{2.4f, 2.4f, 0.2f});
}
const ReferenceCamera kFurnaceCam = pinhole(V3{0.0, 0.0, 0.0}, V3{0.0, 0.0, -1.0}, V3{0.0, 1.0, 0.0}, 90.0);

/// A Lambert plane (a 20 x 1 x 20 slab, its top y = 0) and the camera 3 m above it, looking straight down.
void planeScene(Scene *s, float rho) { slab(s, lambert(rho, 0.0f), Vec3{0.0f, -0.5f, 0.0f}, Vec3{20.0f, 1.0f, 20.0f}); }
const ReferenceCamera kPlaneCam = pinhole(V3{0.0, 3.0, 0.0}, V3{0.0, -1.0, 0.0}, V3{0.0, 0.0, -1.0}, 60.0);

}   // namespace

int main(int argc, char **argv)
{
    const std::string mode = argc > 1 ? argv[1] : "";
    std::string err;
    const auto cfg = enginetest::testEngineConfig("test-engine-reference-" + mode + "-ogre.log");
    auto engine = Engine::create(cfg, err);
    if (!engine) { std::printf("FAIL: engine create: %s\n", err.c_str()); return 1; }
    Engine *e = engine.get();
    View *view = e->createOffscreenView("reference", 64, 64, Colour(0, 0, 0), OffscreenContract::Live);
    Scene *scene = e->createScene("reference");
    view->setScene(scene);
    scene->setAmbient(Colour(0, 0, 0), Colour(0, 0, 0));   // a constant black sky
    enginetest::frames(e, 1);
    if (!enginetest::requireRays(e, "the reference traces the scene's own structure")) return 1;

    if (mode == "furnace") {
        furnaceScene(scene, 0.5f, 0.25f);
        enginetest::frames(e, 2);   // the structure is built in a frame
        ReferenceAnswer a;
        if (answered(e, scene, question(kFurnaceCam, 1u), a, "furnace")) judgeConstant(a, 0.25 / (1.0 - 0.5), "furnace");
    } else if (mode == "seeds") {
        furnaceScene(scene, 0.5f, 0.25f);
        enginetest::frames(e, 2);
        ReferenceAnswer A, B, C;
        if (answered(e, scene, question(kFurnaceCam, 1u), A, "seeds.A") &&
            answered(e, scene, question(kFurnaceCam, 2u), B, "seeds.B") &&
            answered(e, scene, question(kFurnaceCam, 3u, 16u), C, "seeds.C")) {
            double s1 = 0.0, s2 = 0.0, seA = 0.0, seC = 0.0;
            size_t n = 0;
            for (size_t i = 0; i < size_t(kSize) * kSize; ++i) {
                if (!A.pure[i] || !B.pure[i] || !C.pure[i]) continue;
                const double sa = seOf(A, i, 0), sb = seOf(B, i, 0);
                const double z = (meanOf(A, i, 0) - meanOf(B, i, 0)) / std::sqrt(sa * sa + sb * sb);
                s1 += z;
                s2 += z * z;
                seA += sa * sa;
                seC += seOf(C, i, 0) * seOf(C, i, 0);
                ++n;
            }
            const double var = n > 1 ? (s2 - s1 * s1 / double(n)) / double(n - 1) : 0.0;
            const double want = 62.0 / 60.0, band = 4.0 * std::sqrt(2.0 / double(n ? n : 1)) * 1.2;
            std::printf("LAW reference.seeds.z_variance %.4f x <= %.4f\n", var, want + band);
            CHECK(n >= 1000, "seeds: %zu pure pixels in all three", n);
            CHECK(std::isfinite(var) && std::fabs(var - want) <= band,
                  "seeds: (i) var(z) %.4f within %.4f of %.4f - the SE is honest", var, band, want);
            const double ratio = seA > 0.0 ? seC / seA : 0.0;
            const double rband = 6.0 * std::sqrt(2.0 * 2.0 / 31.0 / double(n ? n : 1));
            std::printf("LAW reference.seeds.se_ratio %.4f x (want 4 within %.2f %%)\n", ratio, 100.0 * rband);
            CHECK(std::fabs(ratio / 4.0 - 1.0) <= rband,
                  "seeds: (ii) sum SE^2 at 16 paths / at 64 = %.4f, 4 within %.2f %% - the variance falls as 1 / n",
                  ratio, 100.0 * rband);
        }
    } else if (mode == "streams") {
        furnaceScene(scene, 0.5f, 0.25f);
        enginetest::frames(e, 2);
        constexpr unsigned kTakes = 64;
        const double L = 0.25 / (1.0 - 0.5);
        double sumZ2 = 0.0;
        unsigned takes = 0;
        const auto t0 = std::chrono::steady_clock::now();
        for (unsigned k = 0; k < kTakes; ++k) {
            ReferenceAnswer a;
            if (!scene->reference(question(kFurnaceCam, 100u + k, 16u), a) || !a.refusals.empty()) {
                CHECK(false, "streams: take %u answered and not refused (%s;%s)", k, e->lastError().c_str(),
                      refusalsOf(a).c_str());
                break;
            }
            double sumD = 0.0, sumS2 = 0.0;
            for (size_t i = 0; i < size_t(kSize) * kSize; ++i) {
                const double se = seOf(a, i, 0);
                sumD += meanOf(a, i, 0) - L;
                sumS2 += se * se + (kEps * L) * (kEps * L);
            }
            const double z = sumD / std::sqrt(sumS2);
            sumZ2 += z * z;
            ++takes;
        }
        const double sec = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        const double meanZ2 = takes ? sumZ2 / takes : 0.0, band = 3.0 * std::sqrt(2.0 / kTakes);
        std::printf("streams: %u takes of the 64 x 64 furnace, 32 batches of 16 paths: %.3f s WALL\n", takes, sec);
        std::printf("LAW reference.streams.picture_z2 %.4f x (want 1 within %.4f)\n", meanZ2, band);
        CHECK(takes == kTakes && std::fabs(meanZ2 - 1.0) <= band,
              "streams: the picture-wide mean's error over its pixels' SEs combined, mean z^2 %.4f over %u takes, 1 "
              "within %.4f - the pixels are independent", meanZ2, takes, band);
    } else if (mode == "lamp_plane") {
        const float rho = 0.5f, I = 4.0f, R = 50.0f;
        planeScene(scene, rho);
        const NodeId lamp = scene->createNode();
        const V3 lp{0.5, 2.0, 0.3};
        scene->setNodeTransform(lamp, Vec3{float(lp.x), float(lp.y), float(lp.z)}, Quat(), Vec3{1, 1, 1});
        LightDesc l;
        l.type = LightType::Point;
        l.intensity = I;
        l.range = R;
        l.sourceRadius = 0.01f;
        l.castShadows = true;
        if (!scene->setLight(lamp, l)) { std::printf("FAIL: setLight\n"); return 1; }
        enginetest::frames(e, 2);
        const ReferenceQuestion q = question(kPlaneCam, 1u);
        ReferenceAnswer a;
        if (answered(e, scene, q, a, "lamp_plane")) {
            Judge j;
            const V3 o{q.camera[0].origin[0], q.camera[0].origin[1], q.camera[0].origin[2]};
            for (unsigned py = 0; py < kSize; ++py)
                for (unsigned px = 0; px < kSize; ++px) {
                    const size_t i = size_t(py) * kSize + px;
                    if (!a.pure[i]) continue;
                    double L = 0.0;
                    for (int sy = 0; sy < 16; ++sy)
                        for (int sx = 0; sx < 16; ++sx) {
                            const V3 d = rayOf(q.camera[0], px + (sx + 0.5) / 16.0, py + (sy + 0.5) / 16.0);
                            const V3 p = o + d * (-o.y / d.y);
                            const V3 toL = lp - p;
                            const double dist = std::sqrt(dot(toL, toL));
                            const double x = dist / R, x4 = x * x * x * x;
                            const double win = std::pow(std::max(0.0, 1.0 - x4), 2.0);
                            L += rho * I * (toL.y / dist) * win / (dist * dist);
                        }
                    j.add(i, meanOf(a, i, 0), seOf(a, i, 0), L / 256.0, kEps);
                }
            j.verdict("lamp_plane", 1000);
        }
    } else if (mode == "mirror") {
        PbrParams metal;
        metal.albedo = Colour(0.9f, 0.6f, 0.3f);
        metal.metalness = 1.0f;
        metal.roughness = 0.0f;   // the datablock's 1e-4: the pixel's GGX alpha floor 0.001
        slab(scene, metal, Vec3{0.0f, -0.5f, 0.0f}, Vec3{100.0f, 1.0f, 100.0f});
        // the emitter: a box of radiance 3, x in [-6, 6], y in [0.1, 5], z in [-7, -6] (720 pixels judged inside, 1126
        // outside: spikes/photon-s0a3/mirror_count.py)
        const V3 bmin{-6.0, 0.1, -7.0}, bmax{6.0, 5.0, -6.0};
        slab(scene, lambert(0.0f, 3.0f), Vec3{0.0f, 2.55f, -6.5f}, Vec3{12.0f, 4.9f, 1.0f});
        enginetest::frames(e, 2);
        const V3 o{0.0, 1.0, 2.0};
        const ReferenceQuestion q = question(pinhole(o, V3{0.0, -0.45, -1.0}, V3{0.0, 1.0, 0.0}, 60.0), 1u);
        ReferenceAnswer a;
        if (answered(e, scene, q, a, "mirror")) {
            const auto hitsBox = [&](V3 p, V3 d) {
                double t0 = 0.0, t1 = 1e30;
                const double pa[3] = {p.x, p.y, p.z}, da[3] = {d.x, d.y, d.z};
                const double lo[3] = {bmin.x, bmin.y, bmin.z}, hi[3] = {bmax.x, bmax.y, bmax.z};
                for (int k = 0; k < 3; ++k) {
                    if (std::fabs(da[k]) < 1e-12) { if (pa[k] < lo[k] || pa[k] > hi[k]) return false; continue; }
                    double ta = (lo[k] - pa[k]) / da[k], tb = (hi[k] - pa[k]) / da[k];
                    if (ta > tb) std::swap(ta, tb);
                    t0 = std::max(t0, ta);
                    t1 = std::min(t1, tb);
                }
                return t0 <= t1;
            };
            // How many of the cone's 17 rays (the axis and 16 around it at `delta`, widened by 1 / cos(pi / 16) so
            // the polygon holds the circle) meet the box: 17 = the whole cone inside, 0 = none.
            const auto coneHits = [&](V3 p, V3 d, double delta) {
                const V3 ax = std::fabs(d.x) < 0.9 ? V3{1.0, 0.0, 0.0} : V3{0.0, 1.0, 0.0};
                const V3 u1 = norm(V3{d.y * ax.z - d.z * ax.y, d.z * ax.x - d.x * ax.z, d.x * ax.y - d.y * ax.x});
                const V3 u2{d.y * u1.z - d.z * u1.y, d.z * u1.x - d.x * u1.z, d.x * u1.y - d.y * u1.x};
                const double t = std::tan(delta) / std::cos(3.14159265358979 / 16.0);
                int n = hitsBox(p, d) ? 1 : 0;
                for (int k = 0; k < 16; ++k) {
                    const double ph = 2.0 * 3.14159265358979 * k / 16.0;
                    n += hitsBox(p, norm(d + (u1 * std::cos(ph) + u2 * std::sin(ph)) * t)) ? 1 : 0;
                }
                return n;
            };
            const double F0 = 0.9;   // channel 0
            Judge in;
            size_t outN = 0, outOver = 0;
            for (unsigned py = 0; py < kSize; ++py)
                for (unsigned px = 0; px < kSize; ++px) {
                    const size_t i = size_t(py) * kSize + px;
                    int inside = 0, outside = 0, skip = 0;
                    double F = 0.0;
                    for (int sy = 0; sy < 4; ++sy)
                        for (int sx = 0; sx < 4; ++sx) {
                            const V3 d = rayOf(q.camera[0], px + (sx + 0.5) / 4.0, py + (sy + 0.5) / 4.0);
                            if (hitsBox(o, d) || !(d.y < 0.0)) { ++skip; continue; }
                            const V3 p = o + d * (-o.y / d.y);
                            if (std::fabs(p.x) > 49.0 || std::fabs(p.z) > 49.0) { ++skip; continue; }   // off the floor
                            const V3 r{d.x, -d.y, d.z};
                            if (coneHits(p, r, 0.2) == 17) ++inside;
                            if (coneHits(p, r, 0.032) == 0) ++outside;
                            const double mu = -d.y, f5 = std::pow(1.0 - mu, 5.0);
                            F += (F0 + (1.0 - F0) * f5) / 16.0;
                        }
                    if (skip || !a.pure[i]) continue;
                    const double est = meanOf(a, i, 0), se = seOf(a, i, 0);
                    if (inside == 16) in.add(i, est, se, 3.0 * F, 1e-4);
                    if (outside == 16) {
                        ++outN;
                        if (est > 3e-3 * F + 3.0 * se + kEps) ++outOver;
                    }
                }
            in.verdict("mirror_inside", 500);
            const double outShare = outN ? double(outOver) / double(outN) : 1.0;
            const double outBar = kTailP + 3.0 * std::sqrt(kTailP / double(outN ? outN : 1));
            std::printf("LAW reference.mirror_outside.over %.4f %% <= %.4f\n", 100.0 * outShare, 100.0 * outBar);
            CHECK(outN >= 500 && outShare <= outBar, "mirror: outside the image, %zu of %zu over 3e-3 F + 3 SE", outOver,
                  outN);
        }
    } else if (mode == "cull") {
        // C: the camera's cube (side 2, inside x, y, z in [-1, 1]); W: the wall beyond it, its front at z = -4.5
        const NodeId cube = slab(scene, lambert(0.5f, 0.25f), Vec3{0.0f, 0.0f, 0.0f}, Vec3{2.0f, 2.0f, 2.0f});
        slab(scene, lambert(0.0f, 3.0f), Vec3{0.0f, 0.0f, -5.0f}, Vec3{40.0f, 40.0f, 1.0f});
        const ReferenceCamera cam = pinhole(V3{0.0, 0.0, 0.0}, V3{0.0, 0.0, -1.0}, V3{0.0, 1.0, 0.0}, 60.0);
        const struct { FaceCull cull; const char *what; double L; } arms[3] = {
            {FaceCull::Back, "cull_back", 3.0}, {FaceCull::TwoSided, "cull_two_sided", 0.5},
            {FaceCull::Front, "cull_front", 0.5}};
        for (const auto &arm : arms) {
            scene->setNodeFaceCull(cube, arm.cull);
            enginetest::frames(e, 2);
            ReferenceAnswer a;
            if (answered(e, scene, question(cam, 1u), a, arm.what)) judgeConstant(a, arm.L, arm.what);
        }
    } else if (mode == "back_face") {
        // C: the cube round the camera and the slab (inside x, y, z in [-2, 2]); S: the slab, its top at y = -1
        const NodeId cube = slab(scene, lambert(0.0f, 1.0f), Vec3{0.0f, 0.0f, 0.0f}, Vec3{4.0f, 4.0f, 4.0f});
        slab(scene, lambert(0.5f, 0.0f), Vec3{0.0f, -1.25f, 0.0f}, Vec3{3.0f, 0.5f, 3.0f});
        const ReferenceCamera cam = pinhole(V3{0.0, 1.0, 0.0}, V3{0.0, -1.0, 0.0}, V3{0.0, 0.0, -1.0}, 60.0);
        const struct { FaceCull cull; const char *what; double L; } arms[2] = {
            {FaceCull::Back, "back_face_blocks", 0.0}, {FaceCull::TwoSided, "back_face_two_sided", 0.5}};
        for (const auto &arm : arms) {
            scene->setNodeFaceCull(cube, arm.cull);
            enginetest::frames(e, 2);
            ReferenceAnswer a;
            if (!answered(e, scene, question(cam, 1u), a, arm.what)) continue;
            // the slab's top fills the picture: x, z in [-1.5, 1.5] 2 m below the camera, and tan 30 deg x 2 = 1.15
            judgeConstant(a, arm.L, arm.what);
        }
    } else if (mode == "sky") {
        // (ii) and (iii): the plane, first under the constant sky, then under the atmosphere
        planeScene(scene, 0.5f);
        float sh[27] = {};
        sh[0] = sh[1] = sh[2] = 0.8f;
        scene->setAmbientSh(sh);
        enginetest::frames(e, 2);
        ReferenceAnswer a;
        if (answered(e, scene, question(kPlaneCam, 1u), a, "sky_constant")) judgeConstant(a, 0.5 * 0.8, "sky_constant");
        SkyDesc sky;
        sky.mode = SkyMode::Atmosphere;
        CHECK(scene->setSky(sky), "an atmosphere sky (%s)", e->lastError().c_str());
        enginetest::frames(e, 4);
        ReferenceAnswer open;
        if (ask(e, scene, question(kPlaneCam, 1u), open, "sky_open")) {
            const bool byName = open.refusals.size() == 1u && open.refusals[0].what == ReferenceRefusal::SkyNotConstant;
            CHECK(byName && open.skyEscapes > 0u,
                  "sky_open: the plane under a sky that is not constant is refused by name alone (%llu escapes;%s)",
                  open.skyEscapes, refusalsOf(open).c_str());
        }
        // (i): the furnace sealed under the same sky, in its own scene and view
        View *v2 = e->createOffscreenView("reference-sealed", 64, 64, Colour(0, 0, 0), OffscreenContract::Live);
        Scene *sealed = e->createScene("reference-sealed");
        v2->setScene(sealed);
        sealed->setAmbient(Colour(0, 0, 0), Colour(0, 0, 0));
        CHECK(sealed->setSky(sky), "an atmosphere sky over the sealed box (%s)", e->lastError().c_str());
        furnaceScene(sealed, 0.5f, 0.25f);
        enginetest::frames(e, 4);
        ReferenceAnswer s;
        if (answered(e, sealed, question(kFurnaceCam, 1u), s, "sky_sealed")) {
            CHECK(s.skyEscapes == 0u, "sky_sealed: no path reached the sky (%llu)", s.skyEscapes);
            judgeConstant(s, 0.25 / (1.0 - 0.5), "sky_sealed");
        }
    } else {
        std::printf("usage: test_engine_reference furnace|seeds|streams|lamp_plane|mirror|cull|back_face|sky\n");
        return 2;
    }
    const std::string name = "engine.reference_" + mode;
    if (gFailures) std::printf("\n%s: FAILED (%d)\n", name.c_str(), gFailures);
    else std::printf("\n%s: PASSED\n", name.c_str());
    return gFailures ? 1 : 0;
}
