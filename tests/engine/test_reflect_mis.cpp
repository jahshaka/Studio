// engine.reflect_mis_expectation / engine.reflect_white_furnace (REFLECT-ESTIMATOR-1 stage 0b) - THE REFLECTION's LOBE
// ESTIMATOR IS UNBIASED: its next-event estimation by the balance heuristic has the BRDF-only estimator's expectation, and
// the draw's gain integrates a white field to one. CPU only: the SHIPPED texts jah_reflect_draw.glsl (the VNDF draw, its
// density, the folded density and target, the gain), jah_gather_nee.glsl (the cone's draw) and jah_rq_emitters.glsl (the
// table's pick: W, p_l of the BRDF's direction, the NEE's direction and its p_l) COMPILED as C++ (tests/support/
// glsl_as_cpp.h, the engine's own unwrap step), the emitter table a CPU word array of ONE target (the includer's
// JAH_HIT_TABLE). THE GATE AND THE PAIR'S COMBINATION are rq_reflect.comp's main-body text (:912-926, :1250-1296), which
// the shim cannot compile: lobePartOf() and neePartOf() below MODEL them line for line (the lead's ruling (5):
// rtreflect.nee_pair is the card guard of the shipped gate).
//
// THE SETTING: a flat surface (shading normal N = geometric g = +z) seen at mu = N.V, GGX alpha, the centre ray's chance 0
// (the coin's other branch, the centre ray, carries no NEE and is not this law's), a black world but ONE emissive sphere of
// radiance Le whose cone (half-angle 10 degrees) is centred on the mirror direction R: E( L ) = Le inside the cone, 0
// outside (the sphere's silhouette IS its cone from the shading point - jahEmitterConeHolds).
//
// (m) engine.reflect_mis_expectation - E[ NEE + MIS ] = E[ BRDF only ] at every (alpha, mu) of the grid alpha {0.01, 0.1,
//     0.3, 0.6} x mu {0.05, 0.3, 0.7, 1}. The pair on a VNDF draw L (density q) and the NEE draw L_l (density p_l):
//         BRDF part  gain( L ) E( L ) w_b,     w_b = q( L ) / ( q( L ) + p_l( L ) )
//         NEE part   gain( L_l ) E( L_l ) q( L_l ) / ( q( L_l ) + p_l( L_l ) )
//     with gain = t / ( q ab ): E[ BRDF ] = int( q gain E w_b ) and E[ NEE ] = int( p_l gain E q / ( q + p_l ) ) sum to
//     int( t E ) / ab = E[ BRDF only ] - PROVIDED the NEE is drawn on EVERY lobe draw. A draw that left the surface (no
//     density there: its BRDF part is 0 by gain) still owes its NEE: drawn only on `vndf` (the gate before 0b,
//     rq_reflect.comp:916) the NEE part is short by P_below x E[ NEE ] (the RED). Both draws are independent (the BRDF
//     draw's seed and jahNeeSample3's are separate hashes), so E[ NEE + MIS ] = E_u[ BRDF part ] + P( the gate opens ) x
//     E_u3[ NEE part ], each a quadrature below.
// (f) engine.reflect_white_furnace - E[ gain ] = 1 at L = 1: the draw's gain t / ( q ab ) averaged over its own draws is
//     int( t ) / ab, and int( t ) over the folded hemisphere is int( pv G2/G1 ) over the shading one = A + B (the fold moves
//     the lobe's mass, never changes it), so with ab = A + B computed INDEPENDENTLY of the draw (below) E[ gain ] = 1 iff
//     jahGgxVndfPdf and the folded density are the density of jahGgxVndf's draws. On g = N and on a geometric normal
//     tilted 15 degrees toward V (a normal-mapped surface: draws under g are folded about it, rq_reflect.comp:888-893
//     modelled). CONTROL: var( gain ) > 0 (the gain is not a constant 1).
//
// THE QUADRATURES AND THEIR OWN ERROR (the bar). Every expectation is a midpoint rule on an n x n grid of the draw's two
// uniforms (the u the shipped jahGgxVndf / jahConeDraw take). On a cell where the integrand is smooth the midpoint rule's
// error is - h^2 / 24 ( f_uu + f_vv ) per unit area, and the mean of the cell's four corners less its midpoint is
// h^2 / 8 ( f_uu + f_vv ) + O( h^4 ): so | corners - mid | / 3 bounds the cell's error to leading order. On a cell a
// DISCONTINUITY crosses (the cone's silhouette: E jumps by Le; the hemisphere's edge) the error is at most the cell's area
// x the jump, and the jump is at most the largest | f | of its five samples (the integrand is 0 on one side). A cell is
// called crossed when any of its five samples differs from the others in a membership flag (inside the cone, above the
// surface). THE BAR of an expectation is the sum of its cells' bounds; a law compares two expectations within the sum of
// their bars (+ 1e-6 of the value: float). ab = int( D G2 / ( 4 mu ) ) is a separate quadrature in double over the GGX
// distribution's own uniforms ( xi, phi ) (tan^2 theta_h = alpha^2 xi / ( 1 - xi ): D cos theta_h dw_h = dxi dphi / 2 pi),
// with dw_L = 4 V.H dw_h: ab = int G2( V, L( H ) ) V.H / ( mu cos theta_h ) dxi dphi / ( 2 pi ), its bar the same rule's.
// (k) THE PICK OVER EVERY KIND (REFLECT-ESTIMATOR-1 stage 3, a CASE of (m)): the table holds an emitter (cone 8 degrees,
//     12 degrees off R in the plane of incidence), a portal (12 degrees, 6 off on the other side: the two overlap) and a
//     lamp's image (6 degrees, 19 off R out of the plane; its lamp on x's side of its mirror: it counts where the pixel's
//     lobe cone meets it - ruling 9: at alpha 0.01 it does not, its light the BRDF draw's alone), and the field
//     along L is the emitter's Le where its cone holds L (it stands in front), else the image's lamp lobe, else the
//     portal's sky, else 0. The shipped jahReflectNeePick draws among all three by lmax Omega / W, and each kind's
//     component pairs with the BRDF draw at its own density (the emitters' p_E, the portals' p_P, the image's P( k ) p_k,
//     its glint lobe's: jahReflectImagePdfAt), rq_reflect.comp's combination modelled: E[ NEE + MIS ] = E[ BRDF only ] at
//     every (alpha, mu) of (m)'s grid; E[ NEE ] = the sum over the targets of P( i ) x its draw's quadrature with the pick
//     inside i's interval (the pick is piecewise constant in u.x). ONE FUNCTION ON BOTH SIDES: where the gate leaves the
//     image out its BRDF-side density is 0, where it counts it is non-zero at every BRDF direction well inside THE CUT (the
//     lobe's slope disc: at (k)'s normal incidence the plane disc of radius K r d1 / D, atan( K r / D ) from x) and 0 at
//     every direction outside the cut's sphere of K r about the image (its cone from x) - the rim between not judged -
//     and at the pick's own image draws it is the pick's pdfL bit for bit. CONTROLS: each kind's pick adds above 0
//     somewhere; the lobe gate leaves the image out at alpha 0.01 while its light is there, and takes it at 0.10.
// (g) THE GLINT's OWN LOBE (REFLECT-ESTIMATOR-1 stage 3, a CASE of (m)): C2 - the hit's lobe - at a MATTE wall point x
//     (roughness 1: alpha 1 about its normal) beside a MIRROR FLOOR (the plane z = 0) holding ONE lamp's glint: the field
//     along L is jahCardLampLobe's - the lamp's widened GGX at the floor point L meets, through the fork's shipped
//     jahSphereLightWiden and jahSpecularLobe (jah_rq_card_lights.glsl's sum for that lamp, its shadow and window 1) - and
//     the hit's two strategies are jah_rq_hit_radiance.glsl's (its lobe draw at weight q / ( q + p_k ), the shipped
//     jahImagePick's draw at its pdf; the shader's combination modelled line for line). Every sample of both is
//     s( L ) = f g / ( q + p ), f the lobe's target over ab. At two wall points (the crease's two clusters: 0.4 m and 1.5 m
//     above the floor), 2^19 independent samples each (the shipped hash on the sample's index):
//     (i)  THE SAME QUANTITY: the combined estimator's mean equals the lobe-only estimator's (gain x g, the BRDF draw
//          alone) within 3 SE of their paired difference;
//     (ii) THE SECOND MOMENT: E[ S^2 ] <= E_p[ ( f g / p )^2 ] + E[ O^2 ; L_lobe outside the cut ] + mu^2 / 2, S =
//          s( L_lobe ) + s( L_image ), O the lobe draw's alone. The bound of ANY density that covers the glint inside the
//          cut C (the lobe truncated to its slope disc and the cone of the sphere of K r about the image: jah_rq_emitters.glsl
//          jahImageLobeAt): E[ s_B^2 ] + E[ s_I^2 ] = int f^2 g^2 / ( q + p ) <= int_C f^2 g^2 / p + int_C' f^2 g^2 / q,
//          the second term exactly E[ O^2 ] over the lobe draws outside C (C by the case's own geometry, independent of
//          the shipped draw; taken at + 3 SE; the derivation's ( 1 + t_c^2 )^-3 E[ O^2 ] printed beside it), and the
//          two independent draws' cross term 2 E[ s_B ] E[ s_I ] <= ( E[ s_B ] + E[ s_I ] )^2 / 2. For a density
//          proportional to the glint E_p[ ( f g / p )^2 ] is E_p[ f^2 ] ( int g )^2: the image's draw estimates the glint
//          at an almost constant weight. A density 0 over part of the glint INSIDE the cut breaks it - there the lobe
//          draw keeps f g / q at weight 1 (the left side) and nothing of it reaches the right. Its first term by the midpoint rule
//          over the image draw's own two uniforms (its bar added), the left side's 3 SE and mu's added: the bound taken at
//          its largest;
//     (iii) CONTROL (the case has teeth): the glint's mass outside the lamp's disc (the image's cone from x) over 0.5,
//          by the case's own quadrature of g over the floor in polar coordinates about the mirror point.
// RED ONCE (spikes/reflect-estimator-1/red-once/): (m) with the gate put back to `vndf`; (f) with the folded density's
// p( R L ) term dropped from the shipped text; (k) with the BRDF direction's portal density dropped from the shipped pick
// (engine.reflect_mis_expectation.kinds.txt), and with the lobe gate dropped from jahReflectImagePdfAt alone (the BRDF draw
// weighing an image the pick never draws: the ONE-GATE lines red - engine.reflect_mis_expectation.lobegate.txt); (g) on
// the image's CONE draw (the shipped draw before stage 3 put back, a scratch arm: its (ii) red at both points -
// engine.reflect_mis_expectation.glintlobe.txt). CONTROL of (m): P_below > 1e-3 at mu 0.05, alpha 0.6 (the red's size).
// usage: test_reflect_mis mis|furnace
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>

#include "glsl_as_cpp.h"
#include "photon/voxel/PhotonSpecularAlbedo.h"

// (the fork's JahSpecularAlbedo text reads the shipped table through it - (g)'s glint)
#define JAH_SPEC_ALBEDO(k) (::Ogre::PhotonSpecularAlbedo::kTable[(k)])
namespace jahglsl {
// THE INCLUDER's DECLARATIONS (what rq_reflect.comp's includes give the texts): the hit table's section of ONE target
const uint kJahHitLightWords = 32u;   // (jah_rq_card_lights.glsl: the images' lamp read, the light table at word 64)
uint gTable[96];
struct JahHitTableRef {
    const uint *u;
    explicit JahHitTableRef(uvec2) : u(gTable) {}
};
#define JAH_HIT_TABLE uvec2(1u, 1u)
#include "jah_reflect_mis_texts.h"
}   // namespace jahglsl

namespace {
using namespace jahglsl;
int gFail = 0;
void check(bool ok, const std::string &what)
{
    std::printf("%s: %s\n", ok ? "ok" : "FAIL", what.c_str());
    if (!ok) ++gFail;
}
const double kPi = 3.14159265358979323846;
const int kN = 512;            // the grids' cells per axis
const int kNMax = 512;         // (the corner arrays' size; (k) runs at kNKinds)
const int kNKinds = 192;       // case (k)'s grid: its 4 x 16 quadratures inside the CPU row's 10 s (its bar is the rule's own at that grid)
const float kLe = 1.0f;        // the sphere's radiance
const double kConeDeg = 10.0;  // its cone's half-angle
const float kImageCutK = 5.0f;  // an image's lobe cut K (OgreRayQuery.cpp kImageCutK: the record's word 10 = K r)

// THE TABLE: one target (the reflection's sphere = the gather's), slot 7, radiance Le
void setTarget(vec3 c, float r)
{
    std::memset(gTable, 0, sizeof gTable);
    gTable[5] = 8u;   // the section's first word
    gTable[6] = 1u;   // one target
    const float w[12] = { c.x, c.y, c.z, r, kLe, kLe, kLe, 0.0f, c.x, c.y, c.z, r };
    for (int i = 0; i < 12; ++i) gTable[8 + i] = floatBitsToUint(w[i]);
    gTable[8 + 7] = 7u;   // the slot (an instance's, never a portal's or an image's)
}

struct Quad {
    double sum = 0.0;   // the midpoint rule's value
    double bar = 0.0;   // its own error bound (THE QUADRATURES above)
};
// THE MIDPOINT RULE WITH ITS BOUND over [0,1)^2: f(u, v, flags&) returns the integrand and ORs its membership flags
template <class F> Quad quad(F f, int n = kN)
{
    static float corner[kNMax + 1][kNMax + 1];
    static unsigned cornerFlags[kNMax + 1][kNMax + 1];
    for (int j = 0; j <= n; ++j)
        for (int i = 0; i <= n; ++i) {
            unsigned fl = 0u;
            // (a corner on the unit square's edge is taken a hair inside: the draws' inputs are [0, 1))
            const float u = std::fmin(float(i) / n, 1.0f - 1e-7f), v = std::fmin(float(j) / n, 1.0f - 1e-7f);
            corner[j][i] = f(u, v, fl);
            cornerFlags[j][i] = fl;
        }
    Quad q;
    const double area = 1.0 / (double(n) * n);
    for (int j = 0; j < n; ++j)
        for (int i = 0; i < n; ++i) {
            unsigned fl = 0u;
            const double m = f((i + 0.5f) / n, (j + 0.5f) / n, fl);
            q.sum += m * area;
            const double c4[4] = { corner[j][i], corner[j][i + 1], corner[j + 1][i], corner[j + 1][i + 1] };
            const unsigned f4[4] = { cornerFlags[j][i], cornerFlags[j][i + 1], cornerFlags[j + 1][i], cornerFlags[j + 1][i + 1] };
            bool crossed = false;
            double big = std::fabs(m), mean = 0.0;
            for (int k = 0; k < 4; ++k) {
                crossed = crossed || f4[k] != fl;
                big = std::fmax(big, std::fabs(c4[k]));
                mean += 0.25 * c4[k];
            }
            q.bar += crossed ? area * big : area * std::fabs(mean - m) / 3.0;
        }
    return q;
}

// THE SETTING at ( alpha, mu ): N = g = +z (or g tilted toward V), V in the xz plane
struct Setting {
    vec3 N, g, V, x;
    float alpha;
    float ab;
};
// the flags (membership)
const unsigned kFlagInside = 1u, kFlagAbove = 2u;

// THE LOBE DRAW (jahReflectDraw's !centre branch, the shipped functions) and the trace's fold about g
// (rq_reflect.comp:888-893, modelled): L, and vndf (L a VNDF draw above the shading surface)
vec3 lobeDraw(const Setting &s, float u0, float u1, bool &vndf)
{
    vec3 T, B;
    jahReflectFrame(s.N, T, B);
    const vec3 Ve(dot(s.V, T), dot(s.V, B), dot(s.V, s.N));
    const vec3 Ht = jahGgxVndf(Ve, max(s.alpha, 1e-4), vec2(u0, u1));
    const vec3 H = normalize(Ht.x * T + Ht.y * B + Ht.z * s.N);
    vec3 L = reflect(-s.V, H);
    vndf = dot(L, s.N) > 0.0f;
    if (!vndf) L = reflect(-s.V, s.N);   // (the lobe left the surface: the mirror, a sample of no light)
    if (dot(L, s.g) < 0.0f) L = L - (2.0f * dot(L, s.g)) * s.g;
    return L;
}

// THE PAIR's TWO PARTS, the gate and the combination as rq_reflect.comp's NEE block, its trace and its corrB write them
// (modelled; the pick the shipped jahReflectNeePick - one emitter in this table, so each kind's density is the emitters'). THE GATE: 0b's `neeArm && !centre` - the NEE drawn on every lobe draw (kGateIsVndf false); the gate before
// 0b, `neeArm && vndf`, is kGateIsVndf true (the RED ONCE's arm, never committed)
const bool kGateIsVndf = false;
// the BRDF draw's share of the pair after its balance weight (its gain x E x w_b)
double lobePartOf(const Setting &s, float u0, float u1, unsigned &flags)
{
    const bool gateIsVndf = kGateIsVndf;
    bool vndf = false;
    const vec3 L = lobeDraw(s, u0, u1, vndf);
    const float lobeAlpha = max(s.alpha, 1e-4);
    const float gainB = vndf ? jahReflectGain(s.N, s.g, s.V, L, lobeAlpha, s.ab) : 0.0f;
    JahNeePick nee;
    nee.ok = false; nee.W = 0.0f; nee.pdfB = 0.0f; nee.L = s.g; nee.pdfL = 0.0f; nee.slot = 0xFFFFFFFFu;
    float neeQB = 0.0f;
    const bool gate = gateIsVndf ? vndf : true;   // (the centre ray is not this law's: !centre always here)
    if (gate) {
        nee = jahReflectNeePick(s.x, s.g, reflect(-s.V, s.N), lobeAlpha, L, vec3(0.5f, 0.5f, 0.5f));
        if (nee.W > 0.0f && vndf) neeQB = jahReflectFoldedPdf(s.N, s.g, s.V, L, lobeAlpha);
    }
    const bool neeActive = gateIsVndf ? nee.W > 0.0f && neeQB > 0.0f : nee.W > 0.0f;
    const float den = neeQB + nee.pdfB;
    const float neeWb = neeActive ? (den > 0.0f ? neeQB / den : 1.0f) : 1.0f;
    // E at the BRDF's hit: the sphere's cone holds L
    JahEmitter e;
    e.c = vec3(uintBitsToFloat(gTable[8]), uintBitsToFloat(gTable[9]), uintBitsToFloat(gTable[10]));
    e.r = uintBitsToFloat(gTable[11]);
    const bool inside = jahEmitterConeHolds(jahEmitterConeFrom(e, s.x), s.g, L);
    flags |= (inside ? kFlagInside : 0u) | (vndf ? kFlagAbove : 0u);
    const double E = inside ? kLe : 0.0;
    // the BRDF's answer gainB E, less ( 1 - w_b ) of the emission it found where the NEE covers it (corrB)
    const double corr = neeActive && nee.pdfB > 0.0f ? -double(gainB) * (1.0 - neeWb) * E : 0.0;
    return double(gainB) * E + corr;
}
// the NEE's sample at its draw u3 = ( the pick, the cone's two ), given the pair is active
double neePartOf(const Setting &s, float u1, float u2, unsigned &flags)
{
    const float lobeAlpha = max(s.alpha, 1e-4);
    const vec3 R = reflect(-s.V, s.N);
    const JahNeePick nee = jahReflectNeePick(s.x, s.g, R, lobeAlpha, R, vec3(0.5f, u1, u2));
    const float neeQL = nee.ok ? jahReflectFoldedPdf(s.N, s.g, s.V, nee.L, lobeAlpha) : 0.0f;
    flags |= neeQL > 0.0f ? kFlagAbove : 0u;
    if (!(nee.ok && neeQL > 0.0f)) return 0.0;   // (neeTrace false: a draw under the surface is a sample of 0, no ray)
    // E( L_l ) = Le: the draw lies in the target's cone, the sphere is the first surface along it
    return double(kLe) * (neeQL / (neeQL + nee.pdfL)) * jahReflectGain(s.N, s.g, s.V, nee.L, lobeAlpha, s.ab);
}

// ab = A + B = int( D G2 / ( 4 mu ) ) over the shading hemisphere, in double, by the GGX distribution's own uniforms
// (independent of the shipped draw); its bar the same rule's
Quad trueAb(double alpha, double mu)
{
    const double a2 = alpha * alpha;
    const auto lambda = [a2](double c) { return (std::sqrt(a2 + (1.0 - a2) * c * c) - c) / (2.0 * c); };
    const double vx = std::sqrt(std::fmax(0.0, 1.0 - mu * mu)), vz = mu;
    return quad([&](float xi, float ph, unsigned &fl) -> float {
        const double t2 = a2 * double(xi) / std::fmax(1.0 - double(xi), 1e-300);
        const double ch = 1.0 / std::sqrt(1.0 + t2), sh = std::sqrt(std::fmax(0.0, 1.0 - ch * ch));
        const double phi = 2.0 * kPi * double(ph);
        const double hx = sh * std::cos(phi), hy = sh * std::sin(phi), hz = ch;
        const double vh = vx * hx + vz * hz;
        const double lz = 2.0 * vh * hz - vz;   // L = 2 (V.H) H - V
        if (!(vh > 0.0) || !(lz > 0.0)) return 0.0f;
        fl |= kFlagAbove;
        const double g2 = 1.0 / (1.0 + lambda(mu) + lambda(lz));
        return float(g2 * vh / (mu * ch));   // (dxi dphi / 2 pi is the unit square's measure)
    });
}

Setting settingAt(float alpha, float mu, float tiltDeg)
{
    Setting s;
    s.alpha = alpha;
    s.N = vec3(0.0f, 0.0f, 1.0f);
    const float t = float(tiltDeg * kPi / 180.0);
    s.g = vec3(std::sin(t), 0.0f, std::cos(t));   // (toward V: V stays above the geometric plane)
    s.V = vec3(std::sqrt(std::fmax(0.0f, 1.0f - mu * mu)), 0.0f, mu);
    s.x = vec3(0.0f, 0.0f, 0.0f);
    return s;
}

int furnace()
{
    const float alphas[] = { 0.01f, 0.1f, 0.3f, 0.6f }, mus[] = { 0.05f, 0.3f, 0.7f, 1.0f }, tilts[] = { 0.0f, 15.0f };
    double varMax = 0.0;
    for (float tilt : tilts)
        for (float alpha : alphas)
            for (float mu : mus) {
                Setting s = settingAt(alpha, mu, tilt);
                if (!(dot(s.V, s.g) > 0.0f)) continue;
                const Quad ab = trueAb(alpha, mu);
                s.ab = float(ab.sum);
                const Quad m1 = quad([&](float u0, float u1, unsigned &fl) -> float {
                    bool vndf = false;
                    const vec3 L = lobeDraw(s, u0, u1, vndf);
                    fl |= vndf ? kFlagAbove : 0u;
                    return vndf ? jahReflectGain(s.N, s.g, s.V, L, max(alpha, 1e-4), s.ab) : 0.0f;
                });
                const Quad m2 = quad([&](float u0, float u1, unsigned &fl) -> float {
                    bool vndf = false;
                    const vec3 L = lobeDraw(s, u0, u1, vndf);
                    fl |= vndf ? kFlagAbove : 0u;
                    const float gn = vndf ? jahReflectGain(s.N, s.g, s.V, L, max(alpha, 1e-4), s.ab) : 0.0f;
                    return gn * gn;
                });
                varMax = std::fmax(varMax, m2.sum - m1.sum * m1.sum);
                // E[ gain ] = int( t ) / ab: its bar the draw's quadrature's and ab's (relative, through the quotient)
                const double bar = m1.bar + ab.bar / ab.sum + 1e-6;
                char what[200];
                std::snprintf(what, sizeof what,
                              "(f) tilt %2.0f alpha %.2f mu %.2f: E[ gain ] %.6f (A + B %.5f +- %.1e) within %.1e of 1",
                              tilt, alpha, mu, m1.sum, ab.sum, ab.bar, bar);
                check(std::fabs(m1.sum - 1.0) <= bar, what);
            }
    char ctl[120];
    std::snprintf(ctl, sizeof ctl, "(f) CONTROL: var( gain ) > 0 (the largest %.4f)", varMax);
    check(varMax > 1e-4, ctl);
    std::printf("engine.reflect_white_furnace: %s\n", gFail ? "FAILED" : "PASSED");
    return gFail ? 1 : 0;
}

// ---- (k) THE PICK OVER EVERY KIND (stage 3): a table of an emitter, a portal and a lamp's image ----
// The field along a direction L from x: inside the emitter's cone the emitter (it stands in front of all: E = kLeE), else
// inside the image's cone its mirror (the image's lamp lobe g = kLeI), else inside the portal's cone an escape (the sky
// kLeP), else a black hit. Each kind's component is that one function on both strategies (rq_reflect.comp's model).
const float kLeE = 1.0f, kLeP = 0.6f, kLeI = 3.0f;
const unsigned kFlagE = 4u, kFlagI = 8u, kFlagP = 16u;
struct Kinds {
    JahEmitterCone cE, cP, cI;
    unsigned idxI;
};
// the table: [0] the emitter (slot 7), [1] the portal (kJahPortalSlot), [2] the image (kJahImageSlot: mirror slot 9,
// lamp 0, its weight word 4); the light table at word 64 (one lamp, its position)
void setKinds(vec3 cE, float rE, vec3 cP, float rP, vec3 cI, float rI, vec3 lamp, float weightI)
{
    std::memset(gTable, 0, sizeof gTable);
    gTable[2] = 64u;   // the light table
    gTable[5] = 8u;
    gTable[6] = 3u;
    const float e[12] = { cE.x, cE.y, cE.z, rE, kLeE, kLeE, kLeE, 0.0f, cE.x, cE.y, cE.z, rE };
    const float pt[12] = { cP.x, cP.y, cP.z, rP, kLeP, kLeP, kLeP, 0.0f, cP.x, cP.y, cP.z, rP };
    // (the image's words 8 / 9 / 10: its mirror's lobe alpha at the read's floor, the widening's constant and the lobe's
    // cut K r, as the host writes them - RayQueryTier::updateHitTable)
    const float im[12] = { cI.x, cI.y, cI.z, rI, weightI, 0.0f, 0.0f, 0.0f, 0.001f, kJahSphereLobeK, kImageCutK * rI, 0.0f };
    for (int i = 0; i < 12; ++i) {
        gTable[8 + i] = floatBitsToUint(e[i]);
        gTable[20 + i] = floatBitsToUint(pt[i]);
        gTable[32 + i] = floatBitsToUint(im[i]);
    }
    gTable[8 + 7] = 7u;
    gTable[20 + 7] = kJahPortalSlot;
    gTable[32 + 5] = 9u;   // the mirror's instance slot
    gTable[32 + 6] = 0u;   // the lamp's index in the light table
    gTable[32 + 7] = kJahImageSlot;
    gTable[64] = floatBitsToUint(lamp.x);
    gTable[65] = floatBitsToUint(lamp.y);
    gTable[66] = floatBitsToUint(lamp.z);
}
// the field's three components at L from the setting's x (each is ONE function on both strategies)
struct Field { double E = 0.0, I = 0.0, P = 0.0; unsigned flags = 0u; };
Field fieldAt(const Setting &s, const Kinds &k, vec3 L)
{
    Field f;
    const bool inE = jahEmitterConeHolds(k.cE, s.g, L), inI = jahEmitterConeHolds(k.cI, s.g, L),
               inP = jahEmitterConeHolds(k.cP, s.g, L);
    f.flags = (inE ? kFlagE : 0u) | (inI ? kFlagI : 0u) | (inP ? kFlagP : 0u);
    if (inE) f.E = kLeE;
    else if (inI) f.I = kLeI;
    else if (inP) f.P = kLeP;
    return f;
}
// THE BRDF DRAW's PART (rq_reflect.comp's combination, modelled): its answer less each component's ( 1 - w_b ) share
double kindsLobePart(const Setting &s, const Kinds &k, float u0, float u1, unsigned &flags)
{
    bool vndf = false;
    const vec3 L = lobeDraw(s, u0, u1, vndf);
    const float lobeAlpha = max(s.alpha, 1e-4);
    const float gainB = vndf ? jahReflectGain(s.N, s.g, s.V, L, lobeAlpha, s.ab) : 0.0f;
    const vec3 R = reflect(-s.V, s.N);
    const JahNeePick nee = jahReflectNeePick(s.x, s.g, R, lobeAlpha, L, vec3(0.5f, 0.5f, 0.5f));
    const float q = nee.W > 0.0f && vndf ? jahReflectFoldedPdf(s.N, s.g, s.V, L, lobeAlpha) : 0.0f;
    const auto wB = [q](float p) { return q + p > 0.0f ? double(q) / double(q + p) : 1.0; };
    const Field f = fieldAt(s, k, L);
    flags |= f.flags | (vndf ? kFlagAbove : 0u);
    const double pI = jahReflectImagePdfAt(k.idxI, s.x, s.g, R, lobeAlpha, L, nee.W);
    const double whole = f.E + f.I + f.P;
    if (!(nee.W > 0.0f)) return double(gainB) * whole;
    return double(gainB) * (whole - (1.0 - wB(nee.pdfB)) * f.E - (1.0 - wB(nee.pdfBSky)) * f.P - (1.0 - wB(float(pI))) * f.I);
}
// THE PICK's PART at its draw u = ( the pick, the cone's two ): the chosen kind's component at q / ( q + p_c ) x gain
double kindsNeePart(const Setting &s, const Kinds &k, float ux, float u1, float u2, unsigned &flags)
{
    const float lobeAlpha = max(s.alpha, 1e-4);
    const JahNeePick nee = jahReflectNeePick(s.x, s.g, reflect(-s.V, s.N), lobeAlpha, s.g, vec3(ux, u1, u2));
    const float qL = nee.ok ? jahReflectFoldedPdf(s.N, s.g, s.V, nee.L, lobeAlpha) : 0.0f;
    flags |= qL > 0.0f ? kFlagAbove : 0u;
    if (!(nee.ok && qL > 0.0f)) return 0.0;
    const Field f = fieldAt(s, k, nee.L);
    flags |= f.flags;
    const double c = nee.slot == kJahImageSlot ? f.I : nee.slot == kJahPortalSlot ? f.P : f.E;
    return c * (double(qL) / (double(qL) + double(nee.pdfL))) * jahReflectGain(s.N, s.g, s.V, nee.L, lobeAlpha, s.ab);
}
// a rotation of a by deg about the unit axis (Rodrigues)
vec3 rotated(vec3 a, vec3 axis, double deg)
{
    const float c = float(std::cos(deg * kPi / 180.0)), s = float(std::sin(deg * kPi / 180.0));
    return a * c + cross(axis, a) * s + axis * (dot(axis, a) * (1.0f - c));
}
// (k): E[ NEE + MIS ] = E[ BRDF only ] with the pick over every kind, at every (alpha, mu) of the grid
// (k)'s quadratures, at its own grid
template <class F> Quad quadK(F f) { return quad(f, kNKinds); }
void kindsCase(double &ctlE, double &ctlP, double &ctlI, double &gateOut, bool &gateIn)
{
    const float alphas[] = { 0.01f, 0.1f, 0.3f, 0.6f }, mus[] = { 0.05f, 0.3f, 0.7f, 1.0f };
    for (float alpha : alphas)
        for (float mu : mus) {
            Setting s = settingAt(alpha, mu, 0.0f);
            s.ab = float(trueAb(alpha, mu).sum);
            const vec3 R = reflect(-s.V, s.N);
            const vec3 y(0.0f, 1.0f, 0.0f), side = normalize(cross(R, y) + vec3(1e-6f, 0.0f, 0.0f));
            const float d = 2.0f;
            const vec3 cE = rotated(R, y, 12.0) * d, cP = rotated(R, y, -6.0) * d, cI = rotated(R, side, 19.0) * d;
            const float rE = float(d * std::sin(8.0 * kPi / 180.0)), rP = float(d * std::sin(12.0 * kPi / 180.0)),
                        rI = float(d * std::sin(6.0 * kPi / 180.0));
            setKinds(cE, rE, cP, rP, cI, rI, cI * 0.3f, 0.5f);
            Kinds k;
            JahEmitter e;
            e.c = cE; e.r = rE; k.cE = jahEmitterConeFrom(e, s.x);
            e.c = cP; e.r = rP; k.cP = jahEmitterConeFrom(e, s.x);
            e.c = cI; e.r = rI; k.cI = jahEmitterConeFrom(e, s.x);
            k.idxI = 2u;
            const float lobeAlpha = max(alpha, 1e-4);
            // E[ BRDF only ]: the field whole at the BRDF draw's gain
            const Quad only = quadK([&](float u0, float u1, unsigned &fl) -> float {
                bool vndf = false;
                const vec3 L = lobeDraw(s, u0, u1, vndf);
                const Field f = fieldAt(s, k, L);
                fl |= f.flags | (vndf ? kFlagAbove : 0u);
                const float gainB = vndf ? jahReflectGain(s.N, s.g, s.V, L, lobeAlpha, s.ab) : 0.0f;
                return float(gainB * (f.E + f.I + f.P));
            });
            const Quad lobe = quadK([&](float u0, float u1, unsigned &fl) -> float {
                return float(kindsLobePart(s, k, u0, u1, fl));
            });
            // E[ NEE ] = sum over the counting targets of P( i ) x the cone draw's quadrature at a pick inside i's interval
            double W = 0.0;
            for (uint i = 0u; i < 3u; ++i) {
                const JahTarget t = jahTargetAt(i, s.x, s.g, R, lobeAlpha);
                if (t.counts) W += double(t.lmax) * double(t.k.omega);
            }
            double nee = 0.0, neeBar = 0.0, acc = 0.0;
            double share[3] = { 0.0, 0.0, 0.0 };
            for (uint i = 0u; i < 3u; ++i) {
                const JahTarget t = jahTargetAt(i, s.x, s.g, R, lobeAlpha);
                if (!t.counts || !(W > 0.0)) continue;
                const double w = double(t.lmax) * double(t.k.omega);
                const float ux = float((acc + 0.5 * w) / W);
                acc += w;
                const Quad qi = quadK([&](float u1, float u2, unsigned &fl) -> float {
                    return float(kindsNeePart(s, k, ux, u1, u2, fl));
                });
                share[i] = (w / W) * qi.sum;
                nee += share[i];
                neeBar += (w / W) * qi.bar;
            }
            // THE GATE's CONTROL: at alpha 0.01 the image's cone misses the lobe cone (it does not count: its light is the
            // BRDF draw's alone, and that light is there), at 0.10 it counts
            if (alpha == 0.01f && !jahTargetAt(2u, s.x, s.g, R, lobeAlpha).counts)
                gateOut = std::fmax(gateOut, quadK([&](float u0, float u1, unsigned &fl) -> float {
                                         bool vndf = false;
                                         const vec3 L = lobeDraw(s, u0, u1, vndf);
                                         const Field f = fieldAt(s, k, L);
                                         fl |= f.flags | (vndf ? kFlagAbove : 0u);
                                         return vndf ? float(jahReflectGain(s.N, s.g, s.V, L, lobeAlpha, s.ab) * f.I) : 0.0f;
                                     }).sum);
            if (alpha == 0.1f) gateIn = gateIn || jahTargetAt(2u, s.x, s.g, R, lobeAlpha).counts;
            // ONE GATE AND ONE FUNCTION ON BOTH STRATEGIES: the image's density at a BRDF direction (jahReflectImagePdfAt,
            // what rq_reflect.comp weighs the BRDF hit's image component by) is 0 where the gate leaves it out; where it
            // counts it is non-zero at every direction well inside THE CUT and 0 at every direction outside the cut's
            // sphere (x, the lamp and the image lie on the mirror's normal: the cut's disc is atan( K r / D ) from x, the
            // sphere's cone asin( K r / D ); the rim between is not judged) - read on a 64 x 64 grid of BRDF draws (an
            // expectation's bar cannot see it: a target the gate leaves out lies in the lobe's 1 % tail) and toward the
            // image's centre - and at the pick's OWN image draws it is the pick's pdfL
            {
                const JahNeePick w = jahReflectNeePick(s.x, s.g, R, lobeAlpha, R, vec3(0.5f));
                const JahTarget t = jahTargetAt(2u, s.x, s.g, R, lobeAlpha);
                const vec3 axisI = normalize(cI);
                const double DI = double(std::sqrt(dot(cI, cI))), cutI = double(kImageCutK) * double(rI);
                const double thDisc = std::atan(cutI / DI), thCone = std::asin(std::fmin(cutI / DI, 1.0));
                int bad = 0, read = 0;
                const auto judge = [&](vec3 L) {
                    const float got = jahReflectImagePdfAt(2u, s.x, s.g, R, lobeAlpha, L, w.W);
                    const double th = std::acos(std::fmax(-1.0, std::fmin(1.0, double(dot(L, axisI)))));
                    if (t.counts && th < 0.98 * thDisc)
                        bad += !(got > 0.0f);
                    else if (!t.counts || th > 1.001 * thCone)
                        bad += got != 0.0f;
                    ++read;
                };
                for (int j = 0; j < 64; ++j)
                    for (int i = 0; i < 64; ++i) {
                        bool vndf = false;
                        judge(lobeDraw(s, (i + 0.5f) / 64.0f, (j + 0.5f) / 64.0f, vndf));
                    }
                // ...directly toward the image's centre (a BRDF draw there is possible: its light is the BRDF's)
                judge(normalize(cI));
                // ...and the pick's own image draws (the image counts last in the table: the pick's remainder takes it)
                if (t.counts)
                    for (int j = 0; j < 16; ++j)
                        for (int i = 0; i < 16; ++i) {
                            const JahNeePick d = jahReflectNeePick(s.x, s.g, R, lobeAlpha, R,
                                                                   vec3(0.999999f, (i + 0.5f) / 16.0f, (j + 0.5f) / 16.0f));
                            bad += !(d.slot == kJahImageSlot && d.ok &&
                                     jahReflectImagePdfAt(2u, s.x, s.g, R, lobeAlpha, d.L, d.W) == d.pdfL);
                            ++read;
                        }
                char g1[200];
                std::snprintf(g1, sizeof g1, "(k) alpha %.2f mu %.2f: the image's BRDF-side density is the pick's (%s by the gate): %d "
                              "of %d directions differ", alpha, mu, t.counts ? "counted" : "left out", bad, read);
                check(bad == 0, g1);
            }
            ctlE = std::fmax(ctlE, share[0]);
            ctlP = std::fmax(ctlP, share[1]);
            ctlI = std::fmax(ctlI, share[2]);
            const double eMis = lobe.sum + nee;
            const double bar = only.bar + lobe.bar + neeBar + 1e-6 * std::fabs(only.sum);
            char what[260];
            std::snprintf(what, sizeof what,
                          "(k) alpha %.2f mu %.2f: E[ NEE + MIS ] %.6f (the picks' E / P / I %.6f / %.6f / %.6f) = E[ BRDF only ] "
                          "%.6f within %.1e",
                          alpha, mu, eMis, share[0], share[1], share[2], only.sum, bar);
            check(std::fabs(eMis - only.sum) <= bar, what);
        }
}

// ---- (g) THE GLINT's OWN LOBE (stage 3): C2 at a matte wall point beside a mirror floor holding one lamp's glint ----
const float kGlintF0 = 0.9f;          // the floor's F0 (the crease's metal floor, W 0.90)
const float kGlintI = 1.0f;           // the lamp's intensity (the laws are linear in it)
const float kGlintCardAlpha = 0.001f; // the floor card's alpha (a mirror: the read's floor, jahCardLampLobe's + 0.001)
const int kGlintSamples = 1 << 19;
struct Glint {
    vec3 x, lamp, Nw, V;   // the wall point, the lamp, the wall's normal (C2's S = N = g), C2's view at the hit
    float r;               // the lamp's radius
    float ab;              // A + B of C2's lobe at ( N.V, roughness 1 )
};
// the table: [0] the image (kJahImageSlot: the lamp through z = 0, mirror slot 9, lamp 0, its words as the host writes
// them); the light table at word 64 (the lamp's position)
void setGlint(const Glint &G)
{
    std::memset(gTable, 0, sizeof gTable);
    gTable[2] = 64u;
    gTable[5] = 8u;
    gTable[6] = 1u;
    const float im[12] = { G.lamp.x, G.lamp.y, -G.lamp.z, G.r, float(kGlintI / (kPi * G.r * G.r)), 0.0f, 0.0f, 0.0f,
                           kGlintCardAlpha, kJahSphereLobeK, kImageCutK * G.r, 0.0f };
    for (int i = 0; i < 12; ++i) gTable[8 + i] = floatBitsToUint(im[i]);
    gTable[8 + 5] = 9u;
    gTable[8 + 6] = 0u;
    gTable[8 + 7] = kJahImageSlot;
    gTable[64] = floatBitsToUint(G.lamp.x);
    gTable[65] = floatBitsToUint(G.lamp.y);
    gTable[66] = floatBitsToUint(G.lamp.z);
}
// THE FIELD along L from x: the lamp's glint at the floor point L meets (z = 0, x above it), jahCardLampLobe's one-lamp
// sum - mu vis sNorm I f_s( alpha' ), the widen and the lobe the fork's shipped text, vis = 1 / d^2 (no window)
double glintAt(const Glint &G, vec3 L)
{
    if (!(L.z < 0.0f)) return 0.0;
    const float t = -G.x.z / L.z;
    const vec3 y = G.x + L * t;
    const vec3 d = G.lamp - y;
    const float dist = std::sqrt(dot(d, d));
    const vec3 Ld = d * (1.0f / dist), N(0.0f, 0.0f, 1.0f);
    const float mu = dot(N, Ld);
    if (!(mu > 0.0f)) return 0.0;
    float aW = 0.0f;
    const vec3 F0(kGlintF0);
    const vec3 sNorm = jahSphereLightWiden(kGlintCardAlpha, G.r, dist, mu, F0, 1.0f, aW);
    const vec3 f = jahSpecularLobe(N, Ld, -L, std::sqrt(aW), F0, 1.0f);
    return double(mu) * double(sNorm.x) * double(kGlintI) / (double(dist) * dist) * double(f.x);
}
// THE HIT's LOBE STRATEGY at its draw ( u0, u1 ) and ITS IMAGE DRAW at u3 (jah_rq_hit_radiance.glsl's combination,
// modelled): S = the pair's two samples, O = the lobe draw's gain x g alone (the BRDF-only estimator)
struct C2Sample {
    double S = 0.0, O = 0.0, Oout = 0.0;   // Oout: O where the lobe draw's direction lies outside the cut
};
// THE CUT by the case's own geometry (independent of the shipped draw; jah_rq_emitters.glsl jahImageLobeAt's map): L
// meets the floor at y, its slope m from y's offset to the exact mirror point y0 (m1 = K cos t delta.T, m2 = K / cos t
// delta.B, K = ( 1 / d1 + 1 / d2 ) / 2), inside the slope disc | m | <= K_cut r / ( 2 d2 ) AND the cone of the sphere of
// K_cut r about the image. `tc` the cut's slope radius over alpha' (the derivation's t_c).
bool glintInCut(const Glint &G, vec3 L, double *tc = nullptr)
{
    const double hx = G.x.z, hl = G.lamp.z, cut = double(kImageCutK) * double(G.r);
    const double c[3] = { G.lamp.x - G.x.x, G.lamp.y - G.x.y, -G.lamp.z - G.x.z };   // x -> the image
    const double D = std::sqrt(c[0] * c[0] + c[1] * c[1] + c[2] * c[2]);
    const double w0[3] = { c[0] / D, c[1] / D, c[2] / D };
    const double cosT = (hx + hl) / D, d1 = D * hx / (hx + hl), d2 = D * hl / (hx + hl), K = 0.5 * (1.0 / d1 + 1.0 / d2);
    const double mc = 0.5 * cut / d2;
    if (tc) {
        const double ks = double(kJahSphereLobeK) * std::asin(std::fmin(double(G.r) / d2, 1.0));
        *tc = mc / std::sqrt(double(kGlintCardAlpha) * kGlintCardAlpha + ks * ks);
    }
    const double Ld[3] = { L.x, L.y, L.z };
    const double dc = Ld[0] * c[0] + Ld[1] * c[1] + Ld[2] * c[2];
    if (!(Ld[2] < 0.0) || !(dc > 0.0) || dc * dc < D * D - cut * cut) return false;
    double T[3] = { w0[0], w0[1], w0[2] + cosT };   // w0 + cos t n, n = +z
    const double tl = std::sqrt(T[0] * T[0] + T[1] * T[1] + T[2] * T[2]);
    for (double &v : T) v /= tl;
    const double B[3] = { -T[1], T[0], 0.0 };       // n x T
    const double t = -hx / Ld[2];
    double dy[3];
    for (int k = 0; k < 3; ++k) dy[k] = Ld[k] * t - w0[k] * d1;   // y - y0 (x the origin)
    const double m1 = (dy[0] * T[0] + dy[1] * T[1] + dy[2] * T[2]) * K * cosT;
    const double m2 = (dy[0] * B[0] + dy[1] * B[1] + dy[2] * B[2]) * K / cosT;
    return m1 * m1 + m2 * m2 <= mc * mc;
}
C2Sample c2At(const Glint &G, float u0, float u1, vec3 u3)
{
    const float alpha = 1.0f;
    Setting s;
    s.N = s.g = G.Nw;
    s.V = G.V;
    s.x = G.x;
    s.alpha = alpha;
    s.ab = G.ab;
    bool vndf = false;
    const vec3 L2 = lobeDraw(s, u0, u1, vndf);   // (a draw that left the surface: gain 0, qB 0, no ray)
    const JahImagePick img = jahImagePick(G.x, G.Nw, u3);
    const float qB = vndf ? jahReflectFoldedPdf(G.Nw, G.Nw, G.V, L2, alpha) : 0.0f;
    const float gain = vndf ? jahReflectGain(G.Nw, G.Nw, G.V, L2, alpha, G.ab) : 0.0f;
    C2Sample c;
    const double g2 = vndf ? glintAt(G, L2) : 0.0;
    c.O = double(gain) * g2;
    c.Oout = vndf && !glintInCut(G, L2) ? c.O : 0.0;
    double cut = 0.0;   // imageCut: the BRDF hit's image component at ( 1 - qB / ( qB + p_k ) )
    if (img.W > 0.0f && g2 > 0.0) {
        const float pk = jahImagePdfAt(0u, G.x, G.Nw, L2, img.W);
        if (pk > 0.0f) cut = g2 * (1.0 - double(qB) / std::fmax(double(qB) + double(pk), 1e-30));
    }
    c.S = double(gain) * (g2 - cut);
    if (img.ok && dot(img.L, G.Nw) > 0.0f && G.ab > 1e-4f) {
        const double gI = glintAt(G, img.L);   // (the image ray's first hit is the floor: its mirror)
        const float qL = jahReflectFoldedPdf(G.Nw, G.Nw, G.V, img.L, alpha);
        c.S += gI * double(jahReflectFoldedTarget(G.Nw, G.Nw, G.V, img.L, alpha)) /
               (double(G.ab) * std::fmax(double(qL) + double(img.pdf), 1e-30));
    }
    return c;
}
float unitOf(uint h) { return float(h & 0xFFFFFFu) * (1.0f / 16777216.0f); }
// one wall point: the laws (i) - (iii); returns the control's mass outside the disc
double glintCase(const Glint &G, const char *name)
{
    setGlint(G);
    // (i) and (ii)'s left side: the samples, each the shipped hash of its index (four independent streams)
    double sumD = 0.0, sumD2 = 0.0, sumS = 0.0, sumS2 = 0.0, sumS4 = 0.0, sumO = 0.0, sumO2 = 0.0, sumC2 = 0.0, sumC4 = 0.0;
    for (int i = 0; i < kGlintSamples; ++i) {
        const uint h0 = jahReflectPcg(uint(i) * 4u + 0x9E3779B9u), h1 = jahReflectPcg(h0 ^ 0x85EBCA6Bu),
                   h2 = jahReflectPcg(h1 ^ 0xC2B2AE35u), h3 = jahReflectPcg(h2 ^ 0x27D4EB2Fu);
        const vec3 u3(unitOf(h2), float(h3 & 0xFFFFu) / 65536.0f, float(h3 >> 16u) / 65536.0f);
        const C2Sample c = c2At(G, unitOf(h0), unitOf(h1), u3);
        const double D = c.S - c.O;
        sumD += D;
        sumD2 += D * D;
        sumS += c.S;
        sumS2 += c.S * c.S;
        sumS4 += c.S * c.S * c.S * c.S;
        sumO += c.O;
        sumO2 += c.O * c.O;
        sumC2 += c.Oout * c.Oout;
        sumC4 += c.Oout * c.Oout * c.Oout * c.Oout;
    }
    const double M = kGlintSamples;
    const double meanD = sumD / M, seD = std::sqrt(std::fmax(sumD2 / M - meanD * meanD, 0.0) / M);
    const double meanS = sumS / M, seS = std::sqrt(std::fmax(sumS2 / M - meanS * meanS, 0.0) / M);
    const double m2 = sumS2 / M, seM2 = std::sqrt(std::fmax(sumS4 / M - m2 * m2, 0.0) / M);
    char what[420];
    std::snprintf(what, sizeof what,
                  "(g) %s: (i) the pair's mean %.6g = the lobe draw's alone %.6g within 3 SE (difference %.3g, SE %.3g)", name,
                  meanS, sumO / M, meanD, seD);
    check(seD > 0.0 && std::fabs(meanD) <= 3.0 * seD, what);
    // (ii)'s first term over the image draw's own two uniforms (one image: its pick takes it whatever u.x)
    const Quad bound = quad([&](float a, float b, unsigned &fl) -> float {
        const JahImagePick img = jahImagePick(G.x, G.Nw, vec3(0.5f, a, b));
        if (!(img.ok && dot(img.L, G.Nw) > 0.0f)) return 0.0f;
        fl |= kFlagAbove;
        const double g = glintAt(G, img.L);
        fl |= g > 0.0 ? kFlagI : 0u;
        const double f = double(jahReflectFoldedTarget(G.Nw, G.Nw, G.V, img.L, 1.0f)) / double(G.ab);
        const double v = f * g / double(img.pdf);
        return float(v * v);
    }, 256);
    const double mu = std::fabs(meanS) + 3.0 * seS;
    // the cut's term: the lobe draw's second moment outside the cut, at + 3 SE; the derivation's ( 1 + t_c^2 )^-3 beside
    const double cutM2 = sumC2 / M, seCut = std::sqrt(std::fmax(sumC4 / M - cutM2 * cutM2, 0.0) / M);
    double tc = 0.0;
    glintInCut(G, vec3(0.0f, 0.0f, -1.0f), &tc);
    const double rhs = bound.sum + bound.bar + cutM2 + 3.0 * seCut + 0.5 * mu * mu;
    std::snprintf(what, sizeof what,
                  "(g) %s: (ii) E[ S^2 ] %.4g (SE %.2g; the lobe draw alone %.4g) <= E_p[ ( f g / p )^2 ] %.4g + the cut's "
                  "%.4g (%.3g of the lobe's; ( 1 + t_c^2 )^-3 %.3g at t_c %.3f) + mu^2 / 2 %.4g", name, m2, seM2, sumO2 / M,
                  bound.sum, cutM2, sumO2 > 0.0 ? sumC2 / sumO2 : 0.0, std::pow(1.0 + tc * tc, -3.0), tc, 0.5 * mu * mu);
    check(m2 - 3.0 * seM2 <= rhs, what);
    // (iii) THE CONTROL: g over the floor about the mirror point y0 (polar: radius R0 v / ( 1 - v ), R0 the disc's
    // footprint d1 r / D), solid angle dw = cos_y dA / t^2; inside the disc = inside the image's cone from x
    const vec3 c(G.lamp.x, G.lamp.y, -G.lamp.z);
    const vec3 toC = c - G.x;
    const double Dl = std::sqrt(double(dot(toC, toC)));
    const vec3 w0 = toC * float(1.0 / Dl);
    const double d1 = Dl * G.x.z / (G.x.z + G.lamp.z), R0 = d1 * G.r / Dl;
    const vec3 y0 = G.x + w0 * float(d1);
    const double cosDisc = std::sqrt(1.0 - double(G.r) * G.r / (Dl * Dl));
    double all = 0.0, in = 0.0;
    const int nv = 4096, nphi = 64;
    for (int j = 0; j < nphi; ++j) {
        const double phi = 2.0 * kPi * (j + 0.5) / nphi;
        for (int i = 0; i < nv; ++i) {
            const double v = (i + 0.5) / nv, rho = R0 * v / (1.0 - v), drho = R0 / ((1.0 - v) * (1.0 - v));
            const vec3 y = y0 + vec3(float(rho * std::cos(phi)), float(rho * std::sin(phi)), 0.0f);
            const vec3 dx = y - G.x;
            const double t2 = double(dot(dx, dx));
            const vec3 L = dx * float(1.0 / std::sqrt(t2));
            const double w = glintAt(G, L) * double(-L.z) / t2 * rho * drho;   // (dA = rho drho dphi; the common factors cancel)
            all += w;
            if (double(dot(L, w0)) >= cosDisc) in += w;
        }
    }
    const double outside = all > 0.0 ? 1.0 - in / all : 0.0;
    std::printf("(g) %s: the glint's integral %.5g (its mass outside the disc %.3f)\n", name, all * (1.0 / nv) * (2.0 * kPi / nphi),
                outside);
    return outside;
}
void glintLobeCase(double &outsideMin)
{
    const float heights[] = { 0.4f, 1.5f };
    for (float h : heights) {
        Glint G;
        G.x = vec3(0.0f, 0.0f, h);
        G.lamp = vec3(2.0f, 0.6f, 6.0f);
        G.r = 0.1f;
        G.Nw = vec3(1.0f, 0.0f, 0.0f);
        G.V = normalize(vec3(0.5f, -0.3f, 0.4f));
        G.ab = float(trueAb(1.0, double(dot(G.V, G.Nw))).sum);
        char name[40];
        std::snprintf(name, sizeof name, "wall point %.1f m over the mirror", h);
        outsideMin = std::fmin(outsideMin, glintCase(G, name));
    }
}

int mis()
{
    const float alphas[] = { 0.01f, 0.1f, 0.3f, 0.6f }, mus[] = { 0.05f, 0.3f, 0.7f, 1.0f };
    double pBelowCtl = -1.0;
    for (float alpha : alphas)
        for (float mu : mus) {
            Setting s = settingAt(alpha, mu, 0.0f);
            s.ab = float(trueAb(alpha, mu).sum);
            // the sphere on the mirror direction, its cone 10 degrees
            const vec3 R = reflect(-s.V, s.N);
            const float d = 2.0f, r = float(d * std::sin(kConeDeg * kPi / 180.0));
            setTarget(R * d, r);
            // E[ BRDF only ] (reflect.nee 0: neeArm false - the BRDF's answer whole)
            const Quad only = quad([&](float u0, float u1, unsigned &fl) -> float {
                bool vndf = false;
                const vec3 L = lobeDraw(s, u0, u1, vndf);
                JahEmitter e;
                e.c = R * d;
                e.r = r;
                const bool inside = jahEmitterConeHolds(jahEmitterConeFrom(e, s.x), s.g, L);
                fl |= (inside ? kFlagInside : 0u) | (vndf ? kFlagAbove : 0u);
                const float gainB = vndf ? jahReflectGain(s.N, s.g, s.V, L, max(alpha, 1e-4), s.ab) : 0.0f;
                return inside ? gainB * kLe : 0.0f;
            });
            // E[ NEE + MIS ] = E_u[ BRDF part ] + P( the pair is active ) x E_u3[ NEE part ]; the pair is active where
            // the gate opens and the table reaches (W > 0: a function of x and g alone, never of the draw), so
            // P = [ W > 0 ] x ( 1 under 0b's gate, 1 - P_below under the gate before it )
            const Quad lobe = quad([&](float u0, float u1, unsigned &fl) -> float {
                return float(lobePartOf(s, u0, u1, fl));
            });
            const Quad below = quad([&](float u0, float u1, unsigned &fl) -> float {
                bool vndf = false;
                lobeDraw(s, u0, u1, vndf);
                fl |= vndf ? kFlagAbove : 0u;
                return vndf ? 0.0f : 1.0f;
            });
            const bool reaches = jahReflectNeePick(s.x, s.g, R, max(alpha, 1e-4), R, vec3(0.5f)).W > 0.0f;
            const double open = reaches ? (kGateIsVndf ? 1.0 - below.sum : 1.0) : 0.0;
            const double openBar = reaches && kGateIsVndf ? below.bar : 0.0;
            const Quad nee = quad([&](float u1, float u2, unsigned &fl) -> float { return float(neePartOf(s, u1, u2, fl)); });
            const double eMis = lobe.sum + open * nee.sum;
            const double barMis = lobe.bar + openBar * nee.sum + open * nee.bar;
            const double bar = only.bar + barMis + 1e-6 * std::fabs(only.sum);
            if (alpha == 0.6f && mu == 0.05f) pBelowCtl = below.sum;
            char what[240];
            std::snprintf(what, sizeof what,
                          "(m) alpha %.2f mu %.2f: E[ NEE + MIS ] %.6f (NEE %.6f x P %.4f) = E[ BRDF only ] %.6f within %.1e "
                          "(P_below %.4f)",
                          alpha, mu, eMis, nee.sum, open, only.sum, bar, below.sum);
            check(std::fabs(eMis - only.sum) <= bar, what);
        }
    char ctl[120];
    std::snprintf(ctl, sizeof ctl, "(m) CONTROL: P_below > 1e-3 at mu 0.05, alpha 0.6 (%.4f)", pBelowCtl);
    check(pBelowCtl > 1e-3, ctl);
    double ctlE = 0.0, ctlP = 0.0, ctlI = 0.0, gateOut = 0.0;
    bool gateIn = false;
    kindsCase(ctlE, ctlP, ctlI, gateOut, gateIn);
    char ctg[200];
    std::snprintf(ctg, sizeof ctg, "(k) CONTROL: the lobe gate leaves the image out at alpha 0.01 with its light there (BRDF only %.5f) "
                  "and takes it at 0.10 (%s)", gateOut, gateIn ? "yes" : "no");
    check(gateOut > 1e-4 && gateIn, ctg);
    char ctk[160];
    std::snprintf(ctk, sizeof ctk, "(k) CONTROL: each kind's pick adds above 0 somewhere (E %.5f, P %.5f, I %.5f)", ctlE, ctlP,
                  ctlI);
    check(ctlE > 1e-4 && ctlP > 1e-4 && ctlI > 1e-4, ctk);
    double outsideMin = 1.0;
    glintLobeCase(outsideMin);
    char ctgl[160];
    std::snprintf(ctgl, sizeof ctgl, "(g) CONTROL: the glint's mass outside the lamp's disc over 0.5 at both points (the least %.3f)",
                  outsideMin);
    check(outsideMin > 0.5, ctgl);
    std::printf("engine.reflect_mis_expectation: %s\n", gFail ? "FAILED" : "PASSED");
    return gFail ? 1 : 0;
}
}   // namespace

int main(int argc, char **argv)
{
    const std::string mode = argc > 1 ? argv[1] : "";
    if (mode == "mis") return mis();
    if (mode == "furnace") return furnace();
    std::printf("usage: test_reflect_mis mis|furnace\n");
    return 2;
}
