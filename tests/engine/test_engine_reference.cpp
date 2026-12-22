// engine.reference_furnace / _lamp_plane / _lamp_small / _mirror / _seeds / _streams / _cull / _back_face / _sky / _lamp_mis /
// _rect_mis / _rect_plane / _texture / _normal_map / _cutout (PHOTON-REBUILD S0 a3, a4; SPECS/team/architect/
// DESIGN-photon-S0.md § 5) - THE REFERENCE
// AGAINST CLOSED FORMS. Scene::reference
// (rq_reference.comp, a plain path tracer over the scene's own TLAS and tables) on scenes whose radiance is known exactly;
// one row a proof, a 64 x 64 picture, 32 batches of 64 paths a pixel.
// THE LAW OF A PICTURE, for an estimate E_i of a known L_i with its published SE_i, over the N judged pixels of ONE
// channel (a grey scene's channels are the same paths, never independent judges); eps L_i the fp32 floor (eps = 1e-5 a
// row of fp32 sums: a batch's 64 samples summed in fp32 before the double fold, 64 roundings of 2^-24 = 3.8e-6, x 2.6 for
// the hit point's float error through a falloff):
//   (a) OUTSIDE: the share with |E_i - L_i| > 3 sigma_i is at most outsideBar = p + 3 sqrt(p (1 - p) / N), sigma_i^2 =
//       s_i^2 + (eps L_i)^2, s_i^2 THE REFEREE's ONE OUTSIDE LAW (irisgl/referee/referenceoutside.h outsideSigma; its
//       derivation in irisgl/referee/referencelaw.h, OUTSIDE): the mean SE_j^2 of i's LIKE neighbours (the judged pixels
//       j != i of its 5 x 5 window with SE_j^2 within 4x of SE_i^2, at least 4 of them; else SE_i itself), p the mean
//       over the judged pixels of P(|t_nu_i| > 3), nu_i Satterthwaite's count of the pool (744 for a full window at 32
//       batches: 0.279 %). WHY NOT THE PIXEL's OWN SE: SE_i is estimated from 32 batch means of a SKEWED path sum, and
//       the estimate is correlated with the pixel's own mean (the paths that raise a batch's mean raise its spread), so
//       (E_i - L_i) / SE_i has tails heavier than even a Student t_31 (measured on the furnace, the lit boxes, the mirror:
//       |z| > 3 at 0.68-0.95 % against t_31's 0.53 %; the studentised mean's known bias on skewed data). WHY LIKE
//       NEIGHBOURS, i LEFT OUT: the pool is independent of E_i, and a noise edge never pools a loud side with a quiet one
//       (the plain 5 x 5 pool false-reds the loud side: the referencelaw.h derivation). 3 sqrt(p (1 - p) / N) the
//       binomial error of a share of N independent pixels.
//   (b) BIAS: z = sum(E_i - L_i) / sqrt(sum SE_i^2 + (sum eps L_i)^2) within 3 (a sum of N independent errors: Gaussian;
//       the fp32 floor ONE COMMON error, the same rounding at every pixel of a uniform scene - its variance in the sum is
//       (sum eps L_i)^2, not sum (eps L_i)^2: normal_map's noiseless first run read z -16.1 with the floor taken as
//       independent, a common 2.5e-6 of L);
//   and the answer is never refused: no path or ray cut, nothing non-finite, no stray hit, no sky escape.
// THE SCENES (every Lambert material kS = 0: JahBrdf's coupled lobe is then rho / pi exactly; the ambient black, so a
// constant black sky, unless the row says):
//   furnace    - a SEALED BOX (six slabs) of albedo rho = 0.5 emitting E = 0.25 everywhere, seen from inside: every
//                pixel L = sum_k E rho^k = E / (1 - rho) = 0.5 (each bounce returns rho of what arrives, the box
//                closed). Proves the bounces, the roulette (an undivided survivor is biased low) and the bound (a cut
//                path refuses). Energy is conserved to the row's SE: a tracer that loses or gains it fails here.
//   lamp_plane - ONE POINT LAMP of intensity I over a Lambert plane of albedo rho, from straight above: the lamp's row
//                carries colour x I x pi (OgreScene::setLight's power scale), the kernel's kD is rho / pi. The lamp is a
//                SPHERE of radius r = 0.3 and radiance (colour x I x pi) / (pi r^2) (S0 a4 (2)); a sphere wholly above a
//                surface subtends a cap whose projected solid angle is pi (r / d)^2 cos, so it irradiates the surface to
//                pi I cos / d^2 exactly, as the raster's point does: L = rho I cos / d^2 x the window
//                saturate(1 - (d / R)^4)^2 (JahBrdf's jahLightWindow at the centre's distance, d >= 2 > r), averaged
//                over the pixel on a 16 x 16 grid. A plane sees nothing of itself and the sky is black: no indirect
//                term. Proves the light rows, the sphere's NEE and BRDF hits under MIS, the cosine and the shadow ray.
//                WHY r = 0.3 (a4 (2)'s first card run): the balance heuristic's BRDF hits on a lamp carry ~the whole
//                value with the BRDF draw's chance of meeting it, ~p_B x its solid angle a path; for r = 0.01 that
//                was 2.4e-5, ~0.05 hits a pixel at 2048 paths - a rare whole-value event that makes a pixel's error
//                heavy-tailed (23 of 4096 over 3 sigma against 11 expected, the bias z 0.67: unbiased), against law
//                (a)'s near-Gaussian premise; at r = 0.3 a pixel's paths meet it ~30 times. lamp_plane also proves
//                ReferenceAnswer::lampHits against its closed form (the row's comment); lamp_small (PHOTON-S0R) keeps
//                r = 0.01 as the row that passes UNDER THE HIT-COUNT FLOOR: law (a) refused by name, (b) judged.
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
//   sky        - THE SKY (ruling (5); S0 a4 (4)): (i) the furnace SEALED under a drawn atmosphere sky is ACCEPTED, 0.5,
//                no escape; (ii) a Lambert plane (rho 0.5) under a CONSTANT sky of radiance 0.8 (a uniform ambient,
//                sh[0..2]) is read: L = rho x 0.8 = 0.4 (its top sees the sky's whole hemisphere); (iii) THE SAME PLANE
//                UNDER THE ATMOSPHERE IS READ: its top sees the whole upper hemisphere of sky and nothing else, so L =
//                rho / pi x E, E = int_{y > 0} L_sky(w) w.y dw - and E is measured by the reference's OWN camera rays: the
//                five faces of a cube over the upper hemisphere (up, and the upper halves of the four sides: each
//                direction in one face, the horizon on a pixel boundary), 64 x 64 each, E = sum_pixels emit_i W_i, W_i =
//                int_pixel max(w.y, 0) |dw / dndc| dndc on a 16 x 16 grid, emit_i the pixel's mean over its ndc square.
//                The quadrature's error is the covariance of L_sky and w.y |J| inside a pixel, (D^2 / 12) |grad ln L|
//                |grad ln w| <= 7e-4 relative (D = 2 / 64, each log gradient under 3): the floor eps 2e-3. One answer
//                (the camera's) and the other (a bounce's) read the sky through the SAME text: a bounce that saw another
//                sky, or the disc, fails it; (iv) a CLOUD LAYER over the air is NOT read: refused by name, its escapes
//                above 0; (v) THE SUN DISC a camera ray sees: a 20-degree disc of radiance 5 drawn over the air, the
//                emit term with it less the emit term without it (two independent takes, sigma^2 = SEa^2 + SEb^2) is
//                5 at every pixel whose 16 x 16 rays are all inside the disc's inner cone (cos of 0.88 r), 0 at every
//                pixel whose rays are all outside its outer cone (JahSunDisc_ps.glsl's smoothstep).
//                (streams (ii): a question past 2^32 paths a pixel is refused before a batch runs - the path index, a
//                word of the key, never wraps.)
//   lamp_mis   - MIS's FIRST USE (S0 a4 (2)): a SPHERE lamp (r 0.3, I 2) 1 m over the GLOSSY plane (albedo 0.5, F0 0.04,
//                roughness 0.3, both lobes), its highlight in view. A sized lamp is found by NEE (a direction uniform in
//                its cone) and by the BRDF draw's ray meeting it; the test door reference.lampStrategy answers with
//                each alone (1 NEE, 2 BRDF) and with both by the balance heuristic (0), each at its own seed. All three
//                estimate the SAME integral, so (A) each PAIR agrees: Judge on d_i = A_i - B_i against sigma_i^2 =
//                SE_a^2 + SE_b^2 (the two answers independent; the same laws (a), (b) as a closed form's). And (B) THE
//                HEURISTIC's BOUND (Veach 1997, theorem 9.2): with n_i samples of each strategy, the balance
//                heuristic's variance is at most ANY other combination's of the same samples plus (1 / min n_i -
//                1 / sum n_i) mu^2; the kernel draws one of each at a vertex (the BRDF draw is the path's next ray), and
//                NEE alone and BRDF alone ARE combinations of those samples (weights (1, 0) and (0, 1)), so with n = 1
//                and 1 a path's variance V_mis <= min(V_nee, V_brdf) + mu^2 / 2 at each pixel (given the pixel's
//                jitter; over it the bound holds with E[mu(x)^2] >= mu^2: the law as written is the stricter side),
//                and so summed over the pixels: sum V_mis <= min(sum V_nee, sum V_brdf) + sum mu^2 / 2. V = SE^2 x
//                the pixel's paths; each sum's own error from 32 batch means, var(V) = 2 V^2 / 31 a pixel, its 3 sd
//                x 1.5 for the batch means' kurtosis. The plane sees only the lamp under a black sky: mu is the
//                lamp's light. (iii) THE LAMP CUT BY THE PLANE: points inside its sphere refuse the answer by name.
//   rect_mis   - the same for an AREA light's rectangle (0.8 x 0.8, I 2, shining down from 1 m): NEE draws a point
//                uniform on its area (density dist^2 / (area cos)).
//   texture    - THE MATERIAL's MAP (S0 a4 (3)): a quad (uvs u = (x + h) / 2h, v = (z + h) / 2h) of albedo 0.5 x an
//                sRGB checker map (64 x 64 texels, cells of 16, codes 255 and 0: the sampler's decode of each is exact,
//                1 and 0, by the format's own definition - the sRGB ruling, PHOTON_REBUILD_SPEC.md) through the uv
//                transform (tiling 2, rotation 90 degrees, offset (0.25, 0): uv' = R (uv x s) + b, b = R (o - 0.5) +
//                0.5, applyPbr's form), wrapped, under a directional light of irradiance I = 2 straight down: L = rho c
//                I, c the cell's value - at every pixel whose 16 x 16 rays all fall in one cell at least 1 texel from
//                its edge (bilinear reads a cell's own value there). The plane sees only a black sky: nothing else.
//   normal_map - THE NORMAL MAP (S0 a4 (3)): the same quad (its tangent (1, 0, 0, 1)), albedo 0.5, a uniform RG8 unorm
//                normal map of codes (200, 60): n = (2 c / 255 - 1, z = sqrt(1 - x^2 - y^2)) (getTSNormal's rg_unorm),
//                in the raster's frame T = +x, B = cross(N, T) x w = -z, N = +y: Nm = (x, z, -y); a directional light
//                toward l = (1, 1, 1) / sqrt 3 of irradiance 2: L = rho I max(Nm . l, 0) at every pixel (0.9975 rho I,
//                where the unmapped normal gives 0.577 rho I and B turned the other way 0.386 rho I).
//   cutout     - THE CUT-OUT (S0 a4 (3)): a quad of albedo 0 at y = 1, Cutout at 0.5, its albedo map's ALPHA a checker
//                (64 x 64, cells of 16, alpha 255 / 0), over the Lambert plane (rho 0.5, y = 0), under a directional
//                light of irradiance 2 straight down: a camera ray through a SOLID cell sees black (0); through a HOLE
//                it meets the plane, lit (rho I) where the light's vertical ray back up passes a hole and dark (0) where
//                it meets a solid cell - judged where every 16 x 16 ray of the pixel agrees and both crossings sit at
//                least 1 texel from a cell's edge. Proves the candidate test on the camera's ray AND the shadow ray.
//   rect_plane - AN AREA LIGHT's RADIANCE: a rectangle (1.0 x 0.6, I 2) 1 m over the Lambert plane (rho 0.5), shining
//                down. Its LTC loop lights a Lambert surface to rho / pi x (colour x I x pi) x the face's form factor
//                (AreaLights_LTC_piece_ps.any), a face of radiance Le to rho Le x the same: Le = I. L = rho I F(x) x
//                the window at the centre's distance, F Lambert's polygon form factor (1 / 2 pi) |sum theta_k n .
//                u_k| (exact for a polygon above the horizon), on the 16 x 16 grid. Turned UP one-sided it lights the
//                plane NOT AT ALL (0 exactly); turned up double-sided, the closed form again.
// RED ONCE (spikes/photon-s0a3/red-once/<row>.txt): furnace - the roulette's survivor left undivided; lamp_plane - the
// NEE's cosine dropped; mirror - the metal's F0 taken as the dielectric 0.04; seeds - the batch left out of the path's
// stream (every batch the same: SE 0); cull - the camera vertex's cull test removed; back_face - the later vertex's
// block removed; sky - the escape count removed; streams (spikes/photon-s0a4/red-once/) - the pixel left out of the key;
// (spikes/photon-s0a5/red-once/) lamp_mis and rect_mis - the BRDF hit's weight 1 under MIS (the lamp counted twice);
// rect_plane - the one-sided face's test removed; streams (ii) - the host's 2^32 bound removed. (spikes/photon-s0a6/
// red-once/) texture - the uv transform dropped; normal_map - the map's normal not applied; cutout - every candidate
// confirmed; sky - a bounce's sky read as black and the disc dropped; lamp_mis / rect_mis (the door's control) - the
// strategy door not passed to the kernel.
#include "jahshaka/engine/Engine.h"
#include "jahshaka/engine/Reference.h"
#include "jahshaka/engine/Sky.h"
#include "../../irisgl/tests/support/enginetesthelpers.h"
#include "../../irisgl/referee/referenceoutside.h"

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
        // irisgl/referee/referenceoutside.h (the header says why)
        std::vector<double> se2(size_t(kSize) * kSize, 0.0);
        std::vector<uint8_t> judged(se2.size(), 0);
        for (const Px &p : px) {
            se2[p.i] = p.se2;
            judged[p.i] = 1;
        }
        const enginetest::OutsideSigma pooled =
            enginetest::outsideSigma(int(kSize), int(kSize), se2, judged, int(kBatches), 3.0);
        size_t outside = 0;
        double sumD = 0.0, sumS2 = 0.0, sumFloor = 0.0;
        for (const Px &p : px) {
            if (!(std::fabs(p.d) <= 3.0 * std::sqrt(pooled.var[p.i] + p.floor2))) ++outside;
            sumD += p.d;
            sumS2 += p.se2;
            sumFloor += std::sqrt(p.floor2);
        }
        sumS2 += sumFloor * sumFloor;   // the floor: one common error (law (b))
        const size_t n = px.size();
        const double nd = double(n ? n : 1);
        const double share = n ? double(outside) / double(n) : 1.0;
        // THE HIT-COUNT FLOOR (referencelaw.h OUTSIDE): each pixel's lamp-hit Poisson tail over P joins P; past the bar's
        // allowance law (a) is refused by name and (b) alone judges
        double excess = 0.0, hitsMin = -1.0;
        for (const Px &p : px)
            if (!hits.empty()) {
                excess += std::max(enginetest::poissonTwoSidedTail(hits[p.i], 3.0) - pooled.tail, 0.0) / nd;
                if (hits[p.i] > 0.0 && (hitsMin < 0.0 || hits[p.i] < hitsMin)) hitsMin = hits[p.i];
            }
        const double allowance = 3.0 * std::sqrt(pooled.tail * (1.0 - pooled.tail) / nd);
        const double bar = enginetest::outsideBar(pooled.tail + excess, nd, 3.0, 0.0, -1.0);
        const double z = sumS2 > 0.0 ? sumD / std::sqrt(sumS2) : (sumD == 0.0 ? 0.0 : 1e30);
        floorRefused = !hits.empty() && excess > allowance;
        std::printf("%s: P %.4f %%, %ld of %ld pixels on their own SE\n", what, 100.0 * pooled.tail, pooled.own, pooled.n);
        if (!hits.empty()) {
            std::printf("LAW reference.%s.hits %.6g x\n", what, hitsMin);
            std::printf("LAW reference.%s.hits_floor %.6g x\n", what,
                        enginetest::poissonHitFloor(3.0, pooled.tail + allowance));
            std::printf("%s: the lamp hits' Poisson excess %.4f %% against the allowance %.4f %%\n", what, 100.0 * excess,
                        100.0 * allowance);
        }
        if (floorRefused)
            std::printf("REFUSED reference.%s.outside: lamp hits under the floor (the share %.4f %%, not judged)\n", what,
                        100.0 * share);
        else
            std::printf("LAW reference.%s.outside %.4f %% <= %.4f\n", what, 100.0 * share, 100.0 * bar);
        std::printf("LAW reference.%s.bias_z %.3f x <= 3\n", what, z);
        CHECK(n >= atLeast, "%s: %zu pixels judged (at least %zu)", what, n, atLeast);
        if (!floorRefused)
            CHECK(share <= bar, "%s: (a) %zu of %zu outside 3 sigma (%.3f %%, the bar %.3f %%)", what, outside, n,
                  100.0 * share, 100.0 * bar);
        CHECK(std::fabs(z) <= 3.0, "%s: (b) the summed error z = %.3f within 3", what, z);
    }
    std::vector<double> hits;   ///< the take's expected BRDF lamp hits a pixel (ReferenceAnswer::lampHits); empty: none
    bool floorRefused = false;  ///< law (a) refused: the lamp hits under the floor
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

/// A lamp node at `at` (a light shines down its node's -Y: OgreScene::setLight's child node), `turned` 180 degrees about x
NodeId lampAt(Scene *s, V3 at, const LightDesc &l, bool turned = false)
{
    const NodeId n = s->createNode();
    s->setNodeTransform(n, Vec3{float(at.x), float(at.y), float(at.z)}, turned ? Quat(1.0f, 0.0f, 0.0f, 0.0f) : Quat(),
                        Vec3{1, 1, 1});
    return n && s->setLight(n, l) ? n : 0;
}

/// THE GLOSSY PLANE (a 20 x 1 x 20 slab, its top y = 0: albedo 0.5, a dielectric of F0 0.04, roughness 0.3, kS 1 - both
/// lobes) and the camera that sees a sized lamp's highlight on it (the lamp at (0, 1, 0): its mirror image (0, -1, 0)
/// meets the plane in view at z = 1.2), every pixel on the plane.
PbrParams glossy()
{
    PbrParams p;
    p.albedo = Colour(0.5f, 0.5f, 0.5f);
    p.metalness = 0.0f;
    p.roughness = 0.3f;
    p.specularColour = Colour(1.0f, 1.0f, 1.0f);
    return p;
}
const ReferenceCamera kGlossCam = pinhole(V3{0.0, 1.5, 3.0}, V3{0.0, -1.5, -2.2}, V3{0.0, 1.0, 0.0}, 40.0);
constexpr unsigned kMisPaths = 512;   // a batch's paths a pixel in the strategy rows

/// THE THREE STRATEGIES of a sized lamp (the test door reference.lampStrategy: 0 MIS, 1 NEE alone, 2 BRDF hits alone),
/// each its own seed (independent answers)
bool threeStrategies(Engine *e, Scene *s, const ReferenceCamera &cam, ReferenceAnswer out[3], const char *what)
{
    static const char *const kNames[3] = {"mis", "nee", "hits"};
    bool ok = true;
    for (int k = 0; k < 3; ++k) {
        const bool set = e->setArm("reference.lampStrategy", double(k));
        CHECK(set, "%s: the strategy arm set to %d", what, k);
        enginetest::frames(e, 1);   // an arm goes live at a frame's start (ArmRegistry: pending, then live)
        const std::string w = std::string(what) + "_" + kNames[k];
        ok = set && answered(e, s, question(cam, 1u + unsigned(k), kMisPaths), out[k], w.c_str()) && ok;
    }
    e->setArm("reference.lampStrategy", 0.0);   // live again at the caller's next frame
    return ok;
}

/// The strategy rows' two laws over the pixels pure in all three answers (channel 0; the header derives both):
/// (A) each pair of estimates agrees - Judge with sigma^2 = SE_a^2 + SE_b^2; (B) THE BALANCE HEURISTIC's BOUND,
/// sum V_mis <= min(sum V_nee, sum V_brdf) + sum mu^2 / 2 + its estimate's 3 sd.
void judgeStrategies(const ReferenceAnswer a[3], const char *what)
{
    static const char *const kNames[3] = {"mis", "nee", "hits"};
    const size_t n = size_t(kSize) * kSize;
    const auto pureAll = [&](size_t i) { return a[0].pure[i] && a[1].pure[i] && a[2].pure[i]; };
    const int pairs[3][2] = {{0, 1}, {0, 2}, {1, 2}};
    for (const auto &pr : pairs) {
        Judge j;
        for (size_t i = 0; i < n; ++i) {
            if (!pureAll(i)) continue;
            const double sa = seOf(a[pr[0]], i, 0), sb = seOf(a[pr[1]], i, 0);
            j.add(i, meanOf(a[pr[0]], i, 0), std::sqrt(sa * sa + sb * sb), meanOf(a[pr[1]], i, 0), kEps);
        }
        const std::string w = std::string(what) + "_" + kNames[pr[0]] + "_" + kNames[pr[1]];
        j.verdict(w.c_str(), 1000);
    }
    const double paths = double(kBatches) * kMisPaths;
    double V[3] = {0.0, 0.0, 0.0}, err2[3] = {0.0, 0.0, 0.0}, mu2 = 0.0;
    for (size_t i = 0; i < n; ++i) {
        if (!pureAll(i)) continue;
        for (int k = 0; k < 3; ++k) {
            const double se = seOf(a[k], i, 0), v = se * se * paths;   // a path's variance: SE^2 x the pixel's paths
            V[k] += v;
            err2[k] += 2.0 * v * v / double(kBatches - 1);           // a variance from 32 batch means: 2 v^2 / 31
        }
        const double mu = meanOf(a[0], i, 0);
        mu2 += mu * mu;
    }
    // THE DOOR TOOK EFFECT (the S0A5 read's owed control: a row whose three answers were all MIS passes (A) and (B)
    // vacuously): BRDF hits alone find a lamp only where a draw meets it, so their variance is above MIS's by far more
    // than either estimate's 3 sd (a5's card: 14165 against 72; 181 against 3.1)
    const double door = 3.0 * std::sqrt(err2[0] + err2[2]);
    std::printf("LAW reference.%s.door %.6g x > %.6g\n", what, V[2] - V[0], door);
    CHECK(V[2] - V[0] > door, "%s: the strategy door took effect - V_hits %.6g above V_mis %.6g by more than 3 sd (%.6g)",
          what, V[2], V[0], door);
    const int best = V[1] <= V[2] ? 1 : 2;
    const double bound = V[best] + 0.5 * mu2, slack = 3.0 * 1.5 * std::sqrt(err2[0] + err2[best]);
    std::printf("%s: a path's variance summed over the pixels - mis %.6g, nee %.6g, hits %.6g; sum mu^2 / 2 %.6g\n", what,
                V[0], V[1], V[2], 0.5 * mu2);
    std::printf("LAW reference.%s.mis_variance %.6g x <= %.6g\n", what, V[0], bound + slack);
    CHECK(V[0] <= bound + slack,
          "%s: (B) the balance heuristic's variance %.6g within the better single strategy's (%s, %.6g) + sum mu^2 / 2 "
          "(%.6g) + 3 sd of the estimate (%.6g)", what, V[0], kNames[best], V[best], 0.5 * mu2, slack);
}

/// THE FORM FACTOR of a polygon (unit corner vectors v_k from the point) to a surface of unit normal nrm - Lambert's
/// closed form, (1 / 2 pi) |sum_k theta_k nrm . (v_k x v_k+1) / |v_k x v_k+1||, theta_k the angle between v_k and v_k+1
double polygonFormFactor(V3 x, const V3 *corner, int count, V3 nrm)
{
    double sum = 0.0;
    for (int k = 0; k < count; ++k) {
        const V3 a = norm(corner[k] - x), b = norm(corner[(k + 1) % count] - x);
        const V3 c{a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
        const double s = std::sqrt(dot(c, c));
        if (s > 0.0) sum += std::acos(std::max(-1.0, std::min(1.0, dot(a, b)))) * dot(nrm, c) / s;
    }
    return std::fabs(sum) / (2.0 * 3.14159265358979);
}

/// A QUAD of half-size h in the plane y = 0 facing +y: uvs u = (x + h) / 2h, v = (z + h) / 2h, the tangent (1, 0, 0, 1) -
/// the raster's frame T = +x, B = cross(N, T) x w = -z, N = +y.
MeshData quadMesh(float h)
{
    MeshData d;
    d.positions = {-h, 0.0f, -h, h, 0.0f, -h, h, 0.0f, h, -h, 0.0f, h};
    d.normals = {0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1, 0};
    d.uvs = {0, 0, 1, 0, 1, 1, 0, 1};
    d.tangents = {1, 0, 0, 1, 1, 0, 0, 1, 1, 0, 0, 1, 1, 0, 0, 1};
    d.indices = {0, 2, 1, 0, 3, 2};   // counter-clockwise seen from +y: its front faces up
    return d;
}
constexpr float kQuadHalf = 3.0f;
NodeId quadAt(Scene *s, MaterialId mat, float y)
{
    const NodeId node = s->createNode();
    const MeshId mesh = s->createMesh(quadMesh(kQuadHalf));
    if (!node || !mesh || !mat || !s->attachMesh(node, mesh, mat)) return 0;
    s->setNodeTransform(node, Vec3{0.0f, y, 0.0f}, Quat(), Vec3{1, 1, 1});
    return node;
}
/// A DIRECTIONAL light of irradiance I (a facing surface's) shining along -toLight: its node's -Y turned onto it
NodeId sunToward(Scene *s, V3 toLight, float I)
{
    const V3 l = norm(toLight), y{0.0, 1.0, 0.0};
    const V3 axis{y.y * l.z - y.z * l.y, y.z * l.x - y.x * l.z, y.x * l.y - y.y * l.x};
    const double sn = std::sqrt(dot(axis, axis)), half = 0.5 * std::atan2(sn, dot(y, l));
    const V3 a = sn > 0.0 ? axis * (1.0 / sn) : V3{1.0, 0.0, 0.0};
    const NodeId n = s->createNode();
    s->setNodeTransform(n, Vec3{0.0f, 5.0f, 0.0f},
                        Quat(float(a.x * std::sin(half)), float(a.y * std::sin(half)), float(a.z * std::sin(half)),
                             float(std::cos(half))), Vec3{1, 1, 1});
    LightDesc d;
    d.type = LightType::Directional;
    d.intensity = I;
    return n && s->setLight(n, d) ? n : 0;
}
/// A 64 x 64 CHECKER of 16-texel cells: cell (cx + cy) even = `on` (rgb and alpha), odd = `off`
constexpr int kTexels = 64, kCell = 16;
std::vector<unsigned char> checker(const unsigned char on[4], const unsigned char off[4])
{
    std::vector<unsigned char> px(size_t(kTexels) * kTexels * 4u);
    for (int y = 0; y < kTexels; ++y)
        for (int x = 0; x < kTexels; ++x)
            for (int c = 0; c < 4; ++c)
                px[(size_t(y) * kTexels + x) * 4u + c] = ((x / kCell + y / kCell) & 1) == 0 ? on[c] : off[c];
    return px;
}
/// Where a uv lands on the checker: its cell's parity (0 = `on`) and its distance in texels to the nearest cell edge
/// (wrapped: the texture repeats)
struct CellAt { int parity; double margin; };
CellAt cellAt(double u, double v)
{
    const double tx = (u - std::floor(u)) * kTexels, ty = (v - std::floor(v)) * kTexels;
    const double ex = std::fabs(tx - kCell * std::round(tx / kCell)), ey = std::fabs(ty - kCell * std::round(ty / kCell));
    return {(int(std::floor(tx / kCell)) + int(std::floor(ty / kCell))) & 1, std::min(ex, ey)};
}
/// The quad's uv at a world point (x, z) on it (quadMesh's)
void quadUv(double x, double z, double &u, double &v)
{
    u = (x + kQuadHalf) / (2.0 * kQuadHalf);
    v = (z + kQuadHalf) / (2.0 * kQuadHalf);
}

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
        // (ii) THE PATH INDEX NEVER WRAPS (a word of the key): a question past 2^32 paths a pixel - 2^20 + 1 batches of
        // 4096 on one pixel - is refused before any batch runs (without the bound it would run, and wrap)
        ReferenceQuestion big = question(kFurnaceCam, 1u, 4096u);
        big.width = big.height = 1;
        big.batches = (1u << 20) + 1u;
        ReferenceAnswer none;
        const bool ran = scene->reference(big, none);
        const std::string why = ran ? std::string() : e->lastError();
        CHECK(!ran && why.find("2^32") != std::string::npos,
              "streams: %u batches of %u paths a pixel (past 2^32) refused before a batch runs (%s)", big.batches,
              big.samplesPerBatch, why.c_str());
    } else if (mode == "lamp_plane" || mode == "lamp_small") {
        // lamp_small (PHOTON-S0R): the same scene with the 1 cm lamp - its BRDF hits ~0.05 a pixel, UNDER THE HIT-COUNT
        // FLOOR: law (a) refused by name, (b) still judged and passing (the estimate is unbiased)
        const bool small = mode == "lamp_small";
        const float rho = 0.5f, I = 4.0f, R = 50.0f, r = small ? 0.01f : 0.3f;
        planeScene(scene, rho);
        const NodeId lamp = scene->createNode();
        const V3 lp{0.5, 2.0, 0.3};
        scene->setNodeTransform(lamp, Vec3{float(lp.x), float(lp.y), float(lp.z)}, Quat(), Vec3{1, 1, 1});
        LightDesc l;
        l.type = LightType::Point;
        l.intensity = I;
        l.range = R;
        l.sourceRadius = r;
        l.castShadows = true;
        if (!scene->setLight(lamp, l)) { std::printf("FAIL: setLight\n"); return 1; }
        enginetest::frames(e, 2);
        const ReferenceQuestion q = question(kPlaneCam, 1u);
        ReferenceAnswer a;
        if (answered(e, scene, q, a, mode.c_str())) {
            Judge j;
            if (small) j.hits = a.lampHits;
            // THE LAMP HITS' IDENTITY (r 0.3; the kernel's sum of p_B / p_L at its NEE samples): E[p_B / p_L] over the
            // cone's uniform draw is the integral of p_B over the lamp's solid angle. The plane's lobe (kS 0, roughness 1)
            // mixes p_s VNDF + (1 - p_s) cosine with p_s = clamp(0, 0.1, 0.9) = 0.1 (E_s = 0 at kS 0); at alpha 1 GGX's
            // D = 1 / pi and G1(V) = 2 mu_V / (1 + mu_V), so the VNDF pdf G1 D / (4 mu_V) = 1 / (2 pi (1 + mu_V)) is a
            // CONSTANT over L: its integral is Omega / (2 pi (1 + mu_V)), Omega = 2 pi (1 - cos alpha), sin alpha = r / d.
            // The cosine's integral over a sphere's cap wholly above the plane is its projected solid angle over pi:
            // (r / d)^2 cos theta_c. So lambda_i = N_paths x the pixel's mean of 0.1 Omega / (2 pi (1 + mu_V)) + 0.9 (r /
            // d)^2 cos theta_c. Its SE: the sample's spread over the pixel (the 16 x 16 grid's) and over the cone (cos
            // theta over a cone of half-angle alpha about theta_c: relative sd tan theta_c alpha / 2) over sqrt(N_paths).
            const double nPaths = double(q.batches) * double(q.samplesPerBatch);
            size_t hitsOut = 0, hitsN = 0;
            double hitsSum = 0.0, hitsWant = 0.0;
            const V3 o{q.camera[0].origin[0], q.camera[0].origin[1], q.camera[0].origin[2]};
            for (unsigned py = 0; py < kSize; ++py)
                for (unsigned px = 0; px < kSize; ++px) {
                    const size_t i = size_t(py) * kSize + px;
                    if (!a.pure[i]) continue;
                    double L = 0.0, h = 0.0, h2 = 0.0, cone2 = 0.0;
                    for (int sy = 0; sy < 16; ++sy)
                        for (int sx = 0; sx < 16; ++sx) {
                            const V3 d = rayOf(q.camera[0], px + (sx + 0.5) / 16.0, py + (sy + 0.5) / 16.0);
                            const V3 p = o + d * (-o.y / d.y);
                            const V3 toL = lp - p;
                            const double dist = std::sqrt(dot(toL, toL));
                            const double x = dist / R, x4 = x * x * x * x;
                            const double win = std::pow(std::max(0.0, 1.0 - x4), 2.0);
                            L += rho * I * (toL.y / dist) * win / (dist * dist);
                            const double s = double(r) / dist, cosC = toL.y / dist, muV = -d.y;
                            const double omega = 2.0 * 3.14159265358979 * s * s / (1.0 + std::sqrt(1.0 - s * s));
                            const double hv = 0.1 * omega / (2.0 * 3.14159265358979 * (1.0 + muV)),
                                         hc = 0.9 * s * s * cosC;
                            h += hv + hc;
                            h2 += (hv + hc) * (hv + hc);
                            const double relSd = std::sqrt(1.0 - cosC * cosC) / cosC * std::asin(s) / 2.0;
                            cone2 += hc * relSd * hc * relSd;
                        }
                    j.add(i, meanOf(a, i, 0), seOf(a, i, 0), L / 256.0, kEps);
                    if (small) continue;
                    const double mean = h / 256.0, var = std::max(h2 / 256.0 - mean * mean, 0.0) + cone2 / 256.0;
                    const double want = nPaths * mean, se = std::sqrt(nPaths * var) + 1e-5 * want;   // + fp32's floor
                    ++hitsN;
                    hitsSum += a.lampHits[i];
                    hitsWant += want;
                    if (!(std::fabs(a.lampHits[i] - want) <= 3.0 * se)) ++hitsOut;
                }
            if (!small) {
                // the share outside 3 SE against the normal's 0.27 % + its binomial error at 3 sd
                const double share = hitsN ? double(hitsOut) / double(hitsN) : 1.0, P = 0.0027;
                const double bar = P + 3.0 * std::sqrt(P * (1.0 - P) / double(hitsN ? hitsN : 1));
                std::printf("LAW reference.lamp_plane.hits_identity %.4f %% <= %.4f (the picture's hits %.1f, the closed "
                            "form %.1f)\n", 100.0 * share, 100.0 * bar, hitsSum, hitsWant);
                CHECK(hitsN >= 1000 && share <= bar,
                      "lamp_plane: the lamp hits of %zu pixels against N x the integral of p_B over the lamp's cone, %zu "
                      "outside 3 SE (%.3f %%, the bar %.3f %%)", hitsN, hitsOut, 100.0 * share, 100.0 * bar);
            }
            j.verdict(mode.c_str(), 1000);
            if (small)
                CHECK(j.floorRefused, "lamp_small: the 1 cm lamp's hits are under the floor - law (a) refused by name");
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
        // (iii) the plane under the atmosphere, READ: L = rho / pi x E, E from the reference's own camera rays
        ReferenceAnswer open;
        const bool openOk = answered(e, scene, question(kPlaneCam, 1u), open, "sky_atmosphere");
        const V3 eye{0.0, 0.5, 0.0};
        const struct { V3 f, up; bool upper; } faces[5] = {
            {{0, 1, 0}, {0, 0, -1}, false}, {{1, 0, 0}, {0, 1, 0}, true}, {{-1, 0, 0}, {0, 1, 0}, true},
            {{0, 0, 1}, {0, 1, 0}, true}, {{0, 0, -1}, {0, 1, 0}, true}};
        double E = 0.0, E2 = 0.0;
        bool facesOk = true;
        for (int f = 0; f < 5; ++f) {
            const ReferenceCamera c = pinhole(eye, faces[f].f, faces[f].up, 90.0);
            ReferenceAnswer a;
            const std::string w = "sky_face" + std::to_string(f);
            if (!answered(e, scene, question(c, 10u + unsigned(f), 16u), a, w.c_str())) { facesOk = false; continue; }
            for (unsigned py = 0; py < (faces[f].upper ? kSize / 2u : kSize); ++py)
                for (unsigned px = 0; px < kSize; ++px) {
                    double W = 0.0;
                    for (int sy = 0; sy < 16; ++sy)
                        for (int sx = 0; sx < 16; ++sx) {
                            const double nx = 2.0 * (px + (sx + 0.5) / 16.0) / kSize - 1.0;
                            const double ny = 1.0 - 2.0 * (py + (sy + 0.5) / 16.0) / kSize;
                            const V3 d = rayOf(c, px + (sx + 0.5) / 16.0, py + (sy + 0.5) / 16.0);
                            const double J = 1.0 / std::pow(1.0 + nx * nx + ny * ny, 1.5);   // dw / dndc, tan 45 = 1
                            W += std::max(0.0, d.y) * J * (2.0 / kSize / 16.0) * (2.0 / kSize / 16.0);
                        }
                    const size_t i = size_t(py) * kSize + px;
                    const double m = a.mean[size_t(ReferenceTerm::Emit)][i * 3u];
                    const double se = a.se[size_t(ReferenceTerm::Emit)][i * 3u];
                    E += m * W;
                    E2 += se * se * W * W;
                }
        }
        std::printf("sky_atmosphere: E over the upper hemisphere %.6f (SE %.2g) from the cube's five faces\n", E,
                    std::sqrt(E2));
        std::printf("LAW reference.sky_atmosphere.E %.6f\n", E);
        CHECK(facesOk && E > 0.0, "sky_atmosphere: the sky's irradiance read from the camera rays, %.6f > 0", E);
        if (openOk && facesOk) {
            const double L = 0.5 / 3.14159265358979 * E;
            Judge j;
            for (size_t i = 0; i < size_t(kSize) * kSize; ++i)
                if (open.pure[i]) {
                    const double se = seOf(open, i, 0);
                    j.add(i, meanOf(open, i, 0), std::sqrt(se * se + 0.25 / 9.8696 * E2), L, 2e-3);
                }
            j.verdict("sky_atmosphere", 1000);
        }
        // (v) THE SUN DISC over the air, for camera rays: emit with it less emit without it
        const V3 toSun = norm(V3{0.0, 1.0, -1.0});
        const ReferenceCamera sunCam = pinhole(eye, toSun, V3{0.0, 1.0, 0.0}, 60.0);
        ReferenceAnswer bare, disc;
        const bool bareOk = answered(e, scene, question(sunCam, 20u, 16u), bare, "sky_disc_bare");
        SkyDesc withSun = sky;
        withSun.sun.enabled = true;
        withSun.sun.dir[0] = float(toSun.x); withSun.sun.dir[1] = float(toSun.y); withSun.sun.dir[2] = float(toSun.z);
        withSun.sun.angularDiameterDeg = 20.0f;
        withSun.sun.colour = Colour(5.0f, 5.0f, 5.0f);
        CHECK(scene->setSky(withSun), "sky_disc: a 20-degree sun disc of radiance 5 (%s)", e->lastError().c_str());
        enginetest::frames(e, 4);
        if (bareOk && answered(e, scene, question(sunCam, 21u, 16u), disc, "sky_disc")) {
            const double r = 10.0 * 3.14159265358979 / 180.0, cosOuter = std::cos(r), cosInner = std::cos(0.88 * r);
            Judge j;
            size_t in = 0;
            for (unsigned py = 0; py < kSize; ++py)
                for (unsigned px = 0; px < kSize; ++px) {
                    int inside = 0, outside = 0;
                    for (int sy = 0; sy < 16; ++sy)
                        for (int sx = 0; sx < 16; ++sx) {
                            const double c = dot(rayOf(sunCam, px + (sx + 0.5) / 16.0, py + (sy + 0.5) / 16.0), toSun);
                            inside += c >= cosInner ? 1 : 0;
                            outside += c <= cosOuter ? 1 : 0;
                        }
                    if (inside != 256 && outside != 256) continue;
                    const size_t i = size_t(py) * kSize + px;
                    const double ea = disc.mean[size_t(ReferenceTerm::Emit)][i * 3u];
                    const double eb = bare.mean[size_t(ReferenceTerm::Emit)][i * 3u];
                    const double sa = disc.se[size_t(ReferenceTerm::Emit)][i * 3u];
                    const double sb = bare.se[size_t(ReferenceTerm::Emit)][i * 3u];
                    j.add(i, ea - eb, std::sqrt(sa * sa + sb * sb),
                          inside == 256 ? 5.0 : 0.0, kEps);
                    in += inside == 256 ? 1u : 0u;
                }
            CHECK(in >= 100u, "sky_disc: %zu pixels wholly inside the disc's inner cone (at least 100)", in);
            j.verdict("sky_disc", 1000);
        }
        // (iv) a CLOUD LAYER over the air is not read: refused by name alone, its escapes counted (the control)
        SkyDesc clouded = sky;
        clouded.clouds.enabled = true;
        CHECK(scene->setSky(clouded), "sky_clouds: a cloud layer over the air (%s)", e->lastError().c_str());
        enginetest::frames(e, 4);
        ReferenceAnswer cl;
        if (ask(e, scene, question(kPlaneCam, 1u, 16u), cl, "sky_clouds")) {
            const bool byName = cl.refusals.size() == 1u && cl.refusals[0].what == ReferenceRefusal::SkyNotRead;
            CHECK(byName && cl.skyEscapes > 0u,
                  "sky_clouds: the plane under clouds is refused by name alone (%llu escapes;%s)", cl.skyEscapes,
                  refusalsOf(cl).c_str());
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
    } else if (mode == "lamp_mis") {
        // (i)-(ii): a sphere lamp (r 0.3, I 2) at (0, 1, 0) over the glossy plane, its three strategies
        slab(scene, glossy(), Vec3{0.0f, -0.5f, 0.0f}, Vec3{20.0f, 1.0f, 20.0f});
        LightDesc l;
        l.type = LightType::Point;
        l.intensity = 2.0f;
        l.range = 50.0f;
        l.sourceRadius = 0.3f;
        const NodeId lamp = lampAt(scene, V3{0.0, 1.0, 0.0}, l);
        CHECK(lamp != 0, "lamp_mis: the sphere lamp set (%s)", e->lastError().c_str());
        enginetest::frames(e, 2);
        ReferenceAnswer a[3];
        if (threeStrategies(e, scene, kGlossCam, a, "lamp_mis")) judgeStrategies(a, "lamp_mis");
        // (iii) THE LAMP CUT BY THE PLANE: the plane's points inside its sphere refuse the answer by name alone
        scene->setNodeTransform(lamp, Vec3{0.0f, 0.1f, 0.0f}, Quat(), Vec3{1, 1, 1});
        enginetest::frames(e, 2);
        ReferenceAnswer in;
        if (ask(e, scene, question(kGlossCam, 1u, 16u), in, "lamp_mis_inside")) {
            const bool byName = in.refusals.size() == 1u && in.refusals[0].what == ReferenceRefusal::InsideLamp;
            CHECK(byName, "lamp_mis_inside: the plane cutting the lamp's sphere is refused by name alone (%s)",
                  refusalsOf(in).c_str());
        }
    } else if (mode == "rect_mis") {
        // an area light (0.8 x 0.8, I 2) at (0, 1, 0) shining down over the glossy plane, its three strategies
        slab(scene, glossy(), Vec3{0.0f, -0.5f, 0.0f}, Vec3{20.0f, 1.0f, 20.0f});
        LightDesc l;
        l.type = LightType::Area;
        l.intensity = 2.0f;
        l.range = 50.0f;
        l.rectWidth = l.rectHeight = 0.8f;
        CHECK(lampAt(scene, V3{0.0, 1.0, 0.0}, l) != 0, "rect_mis: the area light set (%s)", e->lastError().c_str());
        enginetest::frames(e, 2);
        ReferenceAnswer a[3];
        if (threeStrategies(e, scene, kGlossCam, a, "rect_mis")) judgeStrategies(a, "rect_mis");
    } else if (mode == "rect_plane") {
        const float rho = 0.5f, I = 2.0f, R = 50.0f, hw = 0.5f, hh = 0.3f;
        planeScene(scene, rho);
        LightDesc l;
        l.type = LightType::Area;
        l.intensity = I;
        l.range = R;
        l.rectWidth = 2.0f * hw;    // along x
        l.rectHeight = 2.0f * hh;   // along z
        const V3 c{0.0, 1.0, 0.0};
        const NodeId lamp = lampAt(scene, c, l);
        CHECK(lamp != 0, "rect_plane: the area light set (%s)", e->lastError().c_str());
        const V3 corner[4] = {c + V3{-hw, 0.0, -hh}, c + V3{hw, 0.0, -hh}, c + V3{hw, 0.0, hh}, c + V3{-hw, 0.0, hh}};
        const ReferenceQuestion q = question(kPlaneCam, 1u);
        const V3 o{q.camera[0].origin[0], q.camera[0].origin[1], q.camera[0].origin[2]};
        // the plane's radiance under the face: rho x Le x the form factor x the window, Le = I (the row's colour x I x
        // pi over pi), averaged over the pixel on a 16 x 16 grid
        const auto lit = [&](unsigned px, unsigned py) {
            double L = 0.0;
            for (int sy = 0; sy < 16; ++sy)
                for (int sx = 0; sx < 16; ++sx) {
                    const V3 d = rayOf(q.camera[0], px + (sx + 0.5) / 16.0, py + (sy + 0.5) / 16.0);
                    const V3 x = o + d * (-o.y / d.y);
                    const V3 toC = c - x;
                    const double dist = std::sqrt(dot(toC, toC)), x4 = std::pow(dist / R, 4.0);
                    const double win = std::pow(std::max(0.0, 1.0 - x4), 2.0);
                    L += rho * I * polygonFormFactor(x, corner, 4, V3{0.0, 1.0, 0.0}) * win;
                }
            return L / 256.0;
        };
        // (i) the face down: the closed form; (ii) turned up, one-sided: 0 exactly; (iii) turned up, double-sided: the
        // closed form again
        const struct { bool turned, two; const char *what; bool dark; } arms[3] = {
            {false, false, "rect_plane_down", false}, {true, false, "rect_plane_up", true},
            {true, true, "rect_plane_up_two_sided", false}};
        for (const auto &arm : arms) {
            l.doubleSided = arm.two;
            scene->setNodeTransform(lamp, Vec3{float(c.x), float(c.y), float(c.z)},
                                    arm.turned ? Quat(1.0f, 0.0f, 0.0f, 0.0f) : Quat(), Vec3{1, 1, 1});
            CHECK(scene->setLight(lamp, l), "%s: the light set", arm.what);
            enginetest::frames(e, 2);
            ReferenceAnswer a;
            if (!answered(e, scene, q, a, arm.what)) continue;
            Judge j;
            for (unsigned py = 0; py < kSize; ++py)
                for (unsigned px = 0; px < kSize; ++px) {
                    const size_t i = size_t(py) * kSize + px;
                    if (a.pure[i]) j.add(i, meanOf(a, i, 0), seOf(a, i, 0), arm.dark ? 0.0 : lit(px, py), kEps);
                }
            j.verdict(arm.what, 1000);
        }
    } else if (mode == "texture") {
        const float rho = 0.5f, I = 2.0f;
        const unsigned char white[4] = {255, 255, 255, 255}, black[4] = {0, 0, 0, 255};
        const std::vector<unsigned char> px = checker(white, black);
        const TextureId tex = scene->createTexture(kTexels, kTexels, px.data(), true);
        PbrParams p = lambert(rho, 0.0f);
        p.uvScale[0] = p.uvScale[1] = 2.0f;
        p.uvRotation = 90.0f;
        p.uvOffset[0] = 0.25f; p.uvOffset[1] = 0.0f;
        const MaterialId mat = scene->createPbrMaterial(p);
        CHECK(tex != 0 && mat != 0 && scene->setPbrTexture(mat, PbrTextureSlot::Albedo, tex) && quadAt(scene, mat, 0.0f),
              "texture: the checker quad (%s)", e->lastError().c_str());
        CHECK(sunToward(scene, V3{0.0, 1.0, 0.0}, I) != 0, "texture: the light (%s)", e->lastError().c_str());
        enginetest::frames(e, 2);
        // applyPbr's transform, in double: uv' = R (uv x s) + b, b = R (o - 0.5) + 0.5
        const double th = 90.0 * 3.14159265358979 / 180.0, c = std::cos(th), sn = std::sin(th);
        const double bx = c * (0.25 - 0.5) - sn * (0.0 - 0.5) + 0.5, by = sn * (0.25 - 0.5) + c * (0.0 - 0.5) + 0.5;
        const ReferenceQuestion q = question(kPlaneCam, 1u);
        const V3 o{q.camera[0].origin[0], q.camera[0].origin[1], q.camera[0].origin[2]};
        ReferenceAnswer a;
        if (answered(e, scene, q, a, "texture")) {
            Judge j;
            size_t lit = 0;
            for (unsigned py = 0; py < kSize; ++py)
                for (unsigned pxl = 0; pxl < kSize; ++pxl) {
                    int parity = -1;
                    bool keep = true;
                    for (int sy = 0; sy < 16 && keep; ++sy)
                        for (int sx = 0; sx < 16 && keep; ++sx) {
                            const V3 d = rayOf(q.camera[0], pxl + (sx + 0.5) / 16.0, py + (sy + 0.5) / 16.0);
                            const V3 x = o + d * (-o.y / d.y);
                            double u, v;
                            quadUv(x.x, x.z, u, v);
                            const CellAt at = cellAt(c * (u * 2.0) - sn * (v * 2.0) + bx, sn * (u * 2.0) + c * (v * 2.0) + by);
                            keep = at.margin > 1.0 && (parity < 0 || parity == at.parity);
                            parity = at.parity;
                        }
                    const size_t i = size_t(py) * kSize + pxl;
                    if (!keep || !a.pure[i]) continue;
                    lit += parity == 0 ? 1u : 0u;
                    j.add(i, meanOf(a, i, 0), seOf(a, i, 0), parity == 0 ? double(rho) * I : 0.0, kEps);
                }
            CHECK(lit >= 300u, "texture: %zu judged pixels on white cells (at least 300)", lit);
            j.verdict("texture", 1000);
        }
    } else if (mode == "normal_map") {
        const float rho = 0.5f, I = 2.0f;
        const unsigned char code[4] = {200, 60, 0, 255};
        const std::vector<unsigned char> px = checker(code, code);   // uniform
        const TextureId tex = scene->createTexture(kTexels, kTexels, px.data(), false);
        const MaterialId mat = scene->createPbrMaterial(lambert(rho, 0.0f));
        CHECK(tex != 0 && mat != 0 && scene->setPbrTexture(mat, PbrTextureSlot::Normal, tex) && quadAt(scene, mat, 0.0f),
              "normal_map: the mapped quad (%s)", e->lastError().c_str());
        const V3 l = norm(V3{1.0, 1.0, 1.0});
        CHECK(sunToward(scene, l, I) != 0, "normal_map: the light (%s)", e->lastError().c_str());
        enginetest::frames(e, 2);
        const double x = 2.0 * 200.0 / 255.0 - 1.0, y = 2.0 * 60.0 / 255.0 - 1.0, z = std::sqrt(1.0 - x * x - y * y);
        const V3 Nm{x, z, -y};   // T x + B y + N z, T = +x, B = -z, N = +y
        const double L = rho * I * std::max(0.0, dot(Nm, l));
        std::printf("normal_map: Nm . l %.6f (unmapped %.6f): L %.6f\n", dot(Nm, l), l.y, L);
        ReferenceAnswer a;
        if (answered(e, scene, question(kPlaneCam, 1u), a, "normal_map")) judgeConstant(a, L, "normal_map");
    } else if (mode == "cutout") {
        const float rho = 0.5f, I = 2.0f;
        planeScene(scene, rho);
        const unsigned char solid[4] = {255, 255, 255, 255}, hole[4] = {255, 255, 255, 0};
        const std::vector<unsigned char> px = checker(solid, hole);
        const TextureId tex = scene->createTexture(kTexels, kTexels, px.data(), true);
        PbrParams p = lambert(0.0f, 0.0f);
        p.alphaMode = PbrAlphaMode::Cutout;
        p.alphaCutoff = 0.5f;
        const MaterialId mat = scene->createPbrMaterial(p);
        CHECK(tex != 0 && mat != 0 && scene->setPbrTexture(mat, PbrTextureSlot::Albedo, tex) && quadAt(scene, mat, 1.0f),
              "cutout: the cut-out quad at y = 1 (%s)", e->lastError().c_str());
        CHECK(sunToward(scene, V3{0.0, 1.0, 0.0}, I) != 0, "cutout: the light (%s)", e->lastError().c_str());
        enginetest::frames(e, 2);
        const ReferenceQuestion q = question(kPlaneCam, 1u);
        const V3 o{q.camera[0].origin[0], q.camera[0].origin[1], q.camera[0].origin[2]};
        ReferenceAnswer a;
        if (answered(e, scene, q, a, "cutout")) {
            Judge j;
            size_t lit = 0;
            for (unsigned py = 0; py < kSize; ++py)
                for (unsigned pxl = 0; pxl < kSize; ++pxl) {
                    int value = -1;   // 0 dark, 1 lit
                    bool keep = true;
                    for (int sy = 0; sy < 16 && keep; ++sy)
                        for (int sx = 0; sx < 16 && keep; ++sx) {
                            const V3 d = rayOf(q.camera[0], pxl + (sx + 0.5) / 16.0, py + (sy + 0.5) / 16.0);
                            const V3 x1 = o + d * ((1.0 - o.y) / d.y);
                            double u, v;
                            quadUv(x1.x, x1.z, u, v);
                            const CellAt at1 = cellAt(u, v);
                            int val = 0;
                            double margin = at1.margin;
                            if (at1.parity == 1) {   // a hole: the plane below, its light's vertical ray back up
                                const V3 x0 = o + d * (-o.y / d.y);
                                quadUv(x0.x, x0.z, u, v);
                                const CellAt at0 = cellAt(u, v);
                                margin = std::min(margin, at0.margin);
                                val = at0.parity == 1 ? 1 : 0;
                            }
                            keep = margin > 1.0 && (value < 0 || value == val);
                            value = val;
                        }
                    const size_t i = size_t(py) * kSize + pxl;
                    if (!keep || !a.pure[i]) continue;
                    lit += value == 1 ? 1u : 0u;
                    j.add(i, meanOf(a, i, 0), seOf(a, i, 0), value == 1 ? double(rho) * I : 0.0, kEps);
                }
            CHECK(lit >= 100u, "cutout: %zu judged pixels lit through two holes (at least 100)", lit);
            j.verdict("cutout", 1000);
        }
    } else {
        std::printf("usage: test_engine_reference furnace|seeds|streams|lamp_plane|lamp_small|mirror|cull|back_face|sky|lamp_mis|"
                    "rect_mis|rect_plane|texture|normal_map|cutout\n");
        return 2;
    }
    const std::string name = "engine.reference_" + mode;
    if (gFailures) std::printf("\n%s: FAILED (%d)\n", name.c_str(), gFailures);
    else std::printf("\n%s: PASSED\n", name.c_str());
    return gFailures ? 1 : 0;
}
