// reference.law_arithmetic (PHOTON-REBUILD S0 a1) - THE REFERENCE LAW JUDGES EACH DEFECT BY ITS OWN TERM, AND PURE NOISE
// NOT AT ALL: src/referee/referencelaw.h on SYNTHETIC pictures (CPU, no engine), where the truth T, the noise and the
// defect are known by construction. T is a ramp in display codes along x (so the half-code floor is the encoding's own:
// src/referee/displaycode.h) or a TWO-TONE of 64-px blocks (a lit / shadowed room); every 37th column is IMPURE and
// carries a 10x error (it must never be judged). The reference is built as the design builds it: B = 32 batch means
// T (1 + SE_ref sqrt(B) g) a pixel, R their mean, SE_ref their sd / sqrt(B), RA / RB the odd / even batches' means. The
// engine: THREE independent takes T (1 + b + SE_true n) + an additive offset, n white or box-blurred (a denoised take), or
// one n for all three (FROZEN: a deterministic engine), and its stated SE_est T. Arms (each its own seed; g, n standard
// normals; codes and SEs relative to T):
//   noise        ramp 100-220, every SE 1 %                                -> every law passes
//   bias         a uniform 2 % relative bias at SE 20 %                    -> BIAS fails, alone (per pixel 0.07 sigma)
//   offset       two-tone 60 / 220, an ADDITIVE 2 % of mean T, SE 0.1 %    -> BIAS and OUTSIDE fail (per pixel it is past
//                the 1 % floor); STRUCTURE passes: the fit removes an offset (centring alone did; plain products did not)
//   scale        two-tone 60 / 220, a RELATIVE 2 %, SE 0.1 %               -> BIAS and OUTSIDE fail; STRUCTURE passes:
//                the fit removes a scale (centring alone read it 1.74 %, red)
//   structure    codes 20-30, a +-2 % 8 x 8 checker, SE 0.1 %              -> STRUCTURE fails, alone (every |d| under half
//                a code: 2.77 % of T at code 30)
//   cards        codes 14-18, +-3 % random-sign BRICKS 20-25 x 8 px (the cards' fixed-set aliasing: the lead repo's
//                spikes/mirror-m2/REPORT.md, "blocks about 20-25 px wide and ~8 px tall"), SE 0.1 % -> STRUCTURE fails,
//                alone (half a code is 3.75-4.3 % of T at codes 18-14)
//   patch        codes 8-10, the bricks at +-4.5 % on the top EIGHTH of the region only, SE 0.05 % -> STRUCTURE fails,
//                alone: its bound is the NOISE's (the products' own tile spread would hold the pattern's own spread: blind)
//   quads        codes 14-18, a +-3 % 2 x 2 checker (a half-resolution pass) -> STRUCTURE fails, alone - at LAG 2 and
//                only two-sided (C_2 = -b^2): lag 1 is blind to it
//   pixels       the same, a +-3 % 1 x 1 checker                           -> STRUCTURE fails, alone (C_1 = -b^2,
//                C_2 = +b^2)
//   outside      every SE stated 1 %, the engine's true noise 3 %          -> OUTSIDE fails, alone
//   noise64      64 x 64 (8-px tiles), the engine's noise 30 %             -> every law passes (no structure at all, while
//                sqrt(|C|) reads past the 1 % floor: the 4-SE bound holds it)
//   exact        an EXACT engine (both takes T, no SE_est), SE_ref 1 % from 32 batches -> every law passes: OUTSIDE by
//                the reference's variance pooled over like neighbours, P the t tail at Satterthwaite's count (~0.28 %)
//   exactdark    an EXACT engine at codes 20-22, SE_ref 3 % (under half a code: converged) -> every law passes: the fit's
//                scale corrected for the half's own noise (plain least squares leaves a positive C on an exact engine)
//   key          the noise arm with one byte of the light rows changed      -> REFUSED "stale key", a failing LAW line
//   correlated   (SWEEPS: 40 seeds at 256^2 and 40 at 128^2, COUNTED) the takes' noise an 8 x 8 box of white noise, 10 %
//                stated and true, SE_ref 0.5 %, no bias -> every law passes in every seed: the tile SEs hold correlated
//                noise (the products' own SE read STRUCTURE red in 9 / 40 and 12 / 40)
//   correlatedwide (a SWEEP: 60 seeds at 256^2) the takes' noise a 16 x 16 box (half a tile), 10 %, no bias -> every law
//                passes: OUTSIDE's share error is the exceedances' TILE SE (the binomial alone read it red in 1 of these 60;
//                its rate at 128^2 with an 8-px box: 4 of 1000, the tile SE's 0 of 1000)
//   cardscorr    (a SWEEP: 20 seeds) the cards' bricks at +-3 % under 8-px correlated take noise of 5 % on the ramp 100-220
//                -> STRUCTURE FAILS in at least 19 of 20, BIAS passes in all (OUTSIDE not counted: the pattern's per-pixel
//                excess may reach it): the noise proxy from the THIRD take (one eta in both factors held bars of 4.0-4.3 %
//                here, and the pattern passed 20 of 20)
//   frozenwhite  (a SWEEP: 20 seeds at 256^2) FROZEN takes, a WHITE error of 10 % (no pattern), its SE stated honestly ->
//                every law passes: STRUCTURE's pointwise SE holds a shared white error's spread (the noise alone, 0 for
//                frozen takes, read it red in 10 of 20)
//   frozenwhite64 (a SWEEP: 40 seeds) the same at 20 % on a FLAT 64^2 region (code 60) -> every law passes (without the
//                pointwise SE: 40 of 40 red), and the fit's scale is 1 in every seed: no contrast above the reference's
//                noise (the bare dA > 0 fitted b != 1 in 26 of 40; b = 15.9 read STRUCTURE red at 4.2 SE in a probe)
//   frozenunder  FROZEN takes, a white error of 20 % stated as 1 % -> OUTSIDE FAILS, alone: a shared white error is
//                OUTSIDE's and BIAS's to judge, never STRUCTURE's
//   frozencards  (a SWEEP: 20 seeds) FROZEN takes, 5 % white error + the cards at +-3 % -> STRUCTURE FAILS in at least
//                19 of 20, BIAS passes in all
//   skewsmooth   (a SWEEP: 8 seeds at 256^2) an EXACT engine against a reference whose 32 batch means are the furnace's
//                own, SKEWED (furnaceBatchMeans), SE_ref 1 % -> every law passes in every seed: OUTSIDE's pool holds the
//                skew (the pixel's own SE over-counts it: a mean share of 0.654 % against t_31's 0.529 %, red in 32 of 40
//                seeds; the pool's 0.295 % against its P of 0.280 %, 0 of 40: the lead repo's spikes/photon-s0b/
//                outside5/shares40.txt)
//   skewedge     (8 seeds at 128^2) the same, the right half's reference noise 3x (ONE sharp noise edge) -> every law
//                passes
//   skewedges    (8 seeds at 128^2) the same, the noise 3x on every other block of an 8-px checker (MANY edges) -> every
//                law passes: the like-neighbour pool never mixes a loud side with a quiet one (the plain 5 x 5 pool does:
//                red in 8 of 8)
//   skewunder    the skewedges reference, an engine whose noise is 3 % while it states 1 % (THREE TIMES ITS NOISE) ->
//                OUTSIDE FAILS, alone
// plus the key's and the refusals' own rules. ONE ROW PER PROOF (CODING_RULES § 5: the arms together ran 14 s against a
// class budget of 10), `--row <name>` runs that row's arms, every arm and every seed kept:
//   terms           noise .. exactdark and the t tail: each defect fails by its own term, pure noise and an exact engine
//                   by none
//   key             key and the key's and the refusals' rules: a stale or missing key, a reference with no two halves refuse
//   correlated      correlated256, correlated128: the tile SEs hold an 8-px correlated take noise (0 reds in 80 seeds)
//   correlatedwide  correlatedwide: OUTSIDE's share error holds a half-tile correlated noise (0 reds in 60 seeds)
//   cards           cardscorr, frozencards: STRUCTURE sees the cards' pattern under correlated and under frozen error
//   frozen          frozenwhite, frozenwhite64, frozenunder: a shared white error is OUTSIDE's and BIAS's, never
//                   STRUCTURE's, and a flat truth's fit keeps its scale 1
//   skew            skewsmooth, skewedge, skewedges, skewunder: OUTSIDE's pool over like neighbours holds a right tracer's
//                   skewed batch means, smooth and at sharp noise edges, and fails three times the noise
// `--arm <name>` judges ONE arm as a real comparison would (every law expected to pass, nothing refused): the red-once
// arms - each defect arm FAILS there by its own term (kept in the lead repo's spikes/photon-s0b/red-once/).
#include "displaycode.h"
#include "referencelaw.h"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

using namespace enginetest;

namespace {

int g_fail = 0;
constexpr int kBatches = 32;   // the design's minimum before an SE is published

void check(bool ok, const std::string &what)
{
    std::printf("  %s %s\n", ok ? "ok  " : "FAIL", what.c_str());
    std::fflush(stdout);
    if (!ok) ++g_fail;
}

/// splitmix64 + Box-Muller: the same numbers on every standard library (std::normal_distribution is not specified).
struct Rng {
    uint64_t s;
    bool cached = false;
    double spare = 0.0;
    uint64_t next()
    {
        uint64_t z = (s += 0x9e3779b97f4a7c15ull);
        z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ull;
        z = (z ^ (z >> 27)) * 0x94d049bb133111ebull;
        return z ^ (z >> 31);
    }
    double uniform() { return (double(next() >> 11) + 0.5) * (1.0 / 9007199254740992.0); }   // (0, 1)
    double normal()
    {
        if (cached) {
            cached = false;
            return spare;
        }
        const double rad = std::sqrt(-2.0 * std::log(uniform())), phi = 6.283185307179586 * uniform();
        spare = rad * std::sin(phi);
        cached = true;
        return rad * std::cos(phi);
    }
};

enum class Truth { Ramp, TwoTone };
enum class Pattern { None, Checker, Bricks };

struct Arm {
    const char *row;                 ///< the row that runs it (`--row`): one row per proof
    const char *name;
    int size;
    Truth truth;
    double code0, code1;             ///< the ramp along x / the two tones, display codes
    double seRef, seEst, seTrue;     ///< relative: the reference's SE, the engine's stated SE, the engine's true noise
    double relBias, absBias;         ///< a uniform bias: relative to T; additive, in units of mean T
    Pattern pattern;
    int block;                       ///< the checker's block, px
    double amp;                      ///< the pattern's +- relative bias
    int rows;                        ///< > 0: the pattern only on the region's top `rows` rows
    int box;                        ///< the takes' noise box-blurred over box x box px (1 = white)
    int seeds;                       ///< > 1: a counted sweep of that many seeds
    bool stale;                      ///< the live scene's key differs by one byte of the light rows
    bool biasOk, outsideOk, structureOk, refused;   ///< what the law must answer
    bool frozen = false;             ///< the three takes are ONE picture (a deterministic engine: its error all shared)
    int minRed = 0;                  ///< a sweep: a law expected to FAIL fails in at least this many seeds (a law expected
                                     ///< to pass passes in every seed)
    const char *judges = "BOS";      ///< a sweep: the laws it counts (B, O, S); a law left out is not this arm's proof
    bool skew = false;               ///< the reference's batch means SKEWED: the furnace's own (furnaceBatchMeans)
    int loud = 0;                    ///< the reference's noise 3x on: -1 the right half (one sharp noise edge), > 0 every
                                     ///< other block of a checker of that many px (many edges)
};

constexpr Truth R = Truth::Ramp, TT = Truth::TwoTone;
constexpr Pattern NO = Pattern::None, CH = Pattern::Checker, BR = Pattern::Bricks;

const Arm kArms[] = {
    {"terms", "noise", 256, R, 100, 220, 0.01, 0.01, 0.01, 0, 0, NO, 0, 0, 0, 1, 1, false, true, true, true, false},
    {"terms", "bias", 256, R, 100, 220, 0.20, 0.20, 0.20, 0.02, 0, NO, 0, 0, 0, 1, 1, false, false, true, true, false},
    {"terms", "offset", 256, TT, 60, 220, 0.001, 0.001, 0.001, 0, 0.02, NO, 0, 0, 0, 1, 1, false, false, false, true,
     false},
    {"terms", "scale", 256, TT, 60, 220, 0.001, 0.001, 0.001, 0.02, 0, NO, 0, 0, 0, 1, 1, false, false, false, true,
     false},
    {"terms", "structure", 256, R, 20, 30, 0.001, 0.001, 0.001, 0, 0, CH, 8, 0.02, 0, 1, 1, false, true, true, false,
     false},
    {"terms", "cards", 256, R, 14, 18, 0.001, 0.001, 0.001, 0, 0, BR, 0, 0.03, 0, 1, 1, false, true, true, false, false},
    {"terms", "patch", 256, R, 8, 10, 0.0005, 0.0005, 0.0005, 0, 0, BR, 0, 0.045, 32, 1, 1, false, true, true, false,
     false},
    {"terms", "quads", 256, R, 14, 18, 0.001, 0.001, 0.001, 0, 0, CH, 2, 0.03, 0, 1, 1, false, true, true, false, false},
    {"terms", "pixels", 256, R, 14, 18, 0.001, 0.001, 0.001, 0, 0, CH, 1, 0.03, 0, 1, 1, false, true, true, false, false},
    {"terms", "outside", 256, R, 100, 220, 0.01, 0.01, 0.03, 0, 0, NO, 0, 0, 0, 1, 1, false, true, false, true, false},
    {"terms", "noise64", 64, R, 100, 220, 0.01, 0.30, 0.30, 0, 0, NO, 0, 0, 0, 1, 1, false, true, true, true, false},
    {"terms", "exact", 256, R, 100, 220, 0.01, 0, 0, 0, 0, NO, 0, 0, 0, 1, 1, false, true, true, true, false},
    {"terms", "exactdark", 256, R, 20, 22, 0.03, 0, 0, 0, 0, NO, 0, 0, 0, 1, 1, false, true, true, true, false},
    {"key", "key", 256, R, 100, 220, 0.01, 0.01, 0.01, 0, 0, NO, 0, 0, 0, 1, 1, true, true, true, true, true},
    {"correlated", "correlated256", 256, R, 100, 220, 0.005, 0.10, 0.10, 0, 0, NO, 0, 0, 0, 8, 40, false, true, true,
     true, false},
    {"correlated", "correlated128", 128, R, 100, 220, 0.005, 0.10, 0.10, 0, 0, NO, 0, 0, 0, 8, 40, false, true, true,
     true, false},
    {"correlatedwide", "correlatedwide", 256, R, 100, 220, 0.005, 0.10, 0.10, 0, 0, NO, 0, 0, 0, 16, 60, false, true,
     true, true, false},
    {"cards", "cardscorr", 256, R, 100, 220, 0.005, 0.05, 0.05, 0, 0, BR, 0, 0.03, 0, 8, 20, false, true, true, false,
     false, false, 19, "BS"},
    {"frozen", "frozenwhite", 256, R, 100, 220, 0.005, 0.10, 0.10, 0, 0, NO, 0, 0, 0, 1, 20, false, true, true, true,
     false, true},
    {"frozen", "frozenwhite64", 64, R, 60, 60, 0.005, 0.20, 0.20, 0, 0, NO, 0, 0, 0, 1, 40, false, true, true, true,
     false, true},
    {"frozen", "frozenunder", 256, R, 100, 220, 0.005, 0.01, 0.20, 0, 0, NO, 0, 0, 0, 1, 1, false, true, false, true,
     false, true},
    {"cards", "frozencards", 256, R, 100, 220, 0.005, 0.05, 0.05, 0, 0, BR, 0, 0.03, 0, 1, 20, false, true, true, false,
     false, true, 19, "BS"},
    {"skew", "skewsmooth", 256, R, 100, 220, 0.01, 0, 0, 0, 0, NO, 0, 0, 0, 1, 8, false, true, true, true, false, false,
     0, "BOS", true, 0},
    {"skew", "skewedge", 128, R, 100, 220, 0.01, 0, 0, 0, 0, NO, 0, 0, 0, 1, 8, false, true, true, true, false, false, 0,
     "BOS", true, -1},
    {"skew", "skewedges", 128, R, 100, 220, 0.01, 0, 0, 0, 0, NO, 0, 0, 0, 1, 8, false, true, true, true, false, false, 0,
     "BOS", true, 8},
    {"skew", "skewunder", 128, R, 100, 220, 0.01, 0.01, 0.03, 0, 0, NO, 0, 0, 0, 1, 1, false, true, false, true, false,
     false, 0, "BOS", true, 8},
};

/// THE FURNACE's BATCH MEANS, standardised (mean 0, sd 1): 8192 batches of 64 paths of the reference kernel's roulette walk
/// in a sealed box of albedo 0.5 emitting 0.25 (every vertex adds E x throughput; from the third vertex a path survives with
/// q = clamp(throughput, 0.05, 1) and is divided by it: the kernel lane's model, the lead repo's spikes/photon-s0a3/
/// final-read/pool.py). A batch mean of such paths is SKEWED, and the SE a pixel takes from 32 of them rises with its
/// mean: the case the OUTSIDE law's pool exists for (src/referee/referencelaw.h, OUTSIDE).
const std::vector<double> &furnaceBatchMeans()
{
    static const std::vector<double> table = [] {
        Rng rng{0x5eedull};
        std::vector<double> t(8192);
        double sum = 0.0, sum2 = 0.0;
        for (double &v : t) {
            double s = 0.0;
            for (int p = 0; p < 64; ++p) {
                double tot = 0.0, thr = 1.0;
                for (int vtx = 0; vtx < 64; ++vtx) {
                    tot += thr * 0.25;
                    thr *= 0.5;
                    if (vtx >= 2) {
                        const double q = std::min(std::max(thr, 0.05), 1.0);
                        if (!(rng.uniform() < q)) break;
                        thr /= q;
                    }
                }
                s += tot;
            }
            v = s / 64.0;
            sum += v;
            sum2 += v * v;
        }
        const double m = sum / double(t.size()), sd = std::sqrt(sum2 / double(t.size()) - m * m);
        for (double &v : t) v = (v - m) / sd;
        return t;
    }();
    return table;
}

std::vector<RefKeyPart> sceneParts()
{
    std::vector<RefKeyPart> parts;
    for (const std::string &n : referenceKeyParts()) parts.push_back({n, "rows of " + n});
    return parts;
}

/// White noise box-blurred over r x r px (periodic), unit sd: the sum of r^2 unit normals over r.
std::vector<double> noiseField(Rng &rng, int w, int h, int r)
{
    std::vector<double> g(size_t(w) * h), row(size_t(w) * h), o(size_t(w) * h);
    for (double &v : g) v = rng.normal();
    if (r == 1) return g;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            double s = 0.0;
            for (int d = 0; d < r; ++d) s += g[size_t(y) * w + (x + d) % w];
            row[size_t(y) * w + x] = s;
        }
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            double s = 0.0;
            for (int d = 0; d < r; ++d) s += row[size_t((y + d) % h) * w + x];
            o[size_t(y) * w + x] = s / double(r);
        }
    return o;
}

/// The pattern's sign at each pixel: a checker of `block` px, or bricks 8 px tall and 20-25 px wide, each row of bricks
/// shifted at random, each brick's sign at random.
std::vector<double> patternField(const Arm &a, Rng &rng, int w, int h)
{
    std::vector<double> p(size_t(w) * h, 0.0);
    if (a.pattern == Pattern::Checker)
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x) p[size_t(y) * w + x] = ((x / a.block + y / a.block) & 1) ? 1.0 : -1.0;
    if (a.pattern == Pattern::Bricks)
        for (int y0 = 0; y0 < h; y0 += 8) {
            int x = -int(rng.next() % 25);
            while (x < w) {
                const int width = 20 + int(rng.next() % 6);
                const double sign = (rng.next() & 1) ? 1.0 : -1.0;
                for (int y = y0; y < std::min(y0 + 8, h); ++y)
                    for (int xx = std::max(x, 0); xx < std::min(x + width, w); ++xx) p[size_t(y) * w + xx] = sign;
                x += width;
            }
        }
    return p;
}

RefLawInput build(const Arm &a, uint64_t seed)
{
    const int w = a.size, h = a.size;
    const size_t N = size_t(w) * h;
    Rng rng{seed};
    RefLawInput in;
    for (RefPlane *p : {&in.ref, &in.refSe, &in.refHalfA, &in.refHalfB, &in.take1, &in.take2, &in.take3, &in.halfCode}) {
        p->w = w;
        p->h = h;
        p->v.assign(N, 0.0);
    }
    if (a.seEst > 0.0) {
        in.estSe.w = w;
        in.estSe.h = h;
        in.estSe.v.assign(N, 0.0);
    }
    in.refBatches = kBatches;
    in.pure.assign(N, 1);
    std::vector<double> T(N);
    double meanT = 0.0;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const double code = a.truth == Truth::Ramp ? a.code0 + (a.code1 - a.code0) * x / double(w - 1)
                                                       : ((((x / 64) + (y / 64)) & 1) ? a.code1 : a.code0);
            T[size_t(y) * w + x] = srgbDecode(code / 255.0);
            meanT += T[size_t(y) * w + x] / double(N);
        }
    const std::vector<double> pat = patternField(a, rng, w, h);
    const std::vector<double> n1 = noiseField(rng, w, h, a.box);
    const std::vector<double> n2 = a.frozen ? n1 : noiseField(rng, w, h, a.box);
    const std::vector<double> n3 = a.frozen ? n1 : noiseField(rng, w, h, a.box);
    const double batchSd = a.seRef * std::sqrt(double(kBatches));
    const std::vector<double> &skew = furnaceBatchMeans();
    for (size_t i = 0; i < N; ++i) {
        const int x = int(i % size_t(w)), y = int(i / size_t(w));
        const bool loud = (a.loud < 0 && x >= w / 2) || (a.loud > 0 && ((x / a.loud + y / a.loud) & 1));
        const double sd = batchSd * (loud ? 3.0 : 1.0);
        double sa = 0.0, sb = 0.0, s2 = 0.0;
        for (int k = 0; k < kBatches; ++k) {
            const double m = T[i] * (1.0 + sd * (a.skew ? skew[rng.next() % skew.size()] : rng.normal()));
            (k & 1 ? sb : sa) += m;
            s2 += m * m;
        }
        const double Rm = (sa + sb) / kBatches;
        in.refHalfA.v[i] = sa / (kBatches / 2);
        in.refHalfB.v[i] = sb / (kBatches / 2);
        in.ref.v[i] = Rm;
        in.refSe.v[i] = std::sqrt(std::max(s2 - kBatches * Rm * Rm, 0.0) / (kBatches - 1) / kBatches);
        const double b = a.relBias + ((a.rows == 0 || int(i / size_t(w)) < a.rows) ? a.amp * pat[i] : 0.0);
        in.take1.v[i] = T[i] * (1.0 + b + a.seTrue * n1[i]) + a.absBias * meanT;
        in.take2.v[i] = T[i] * (1.0 + b + a.seTrue * n2[i]) + a.absBias * meanT;
        in.take3.v[i] = T[i] * (1.0 + b + a.seTrue * n3[i]) + a.absBias * meanT;
        if (!in.estSe.v.empty()) in.estSe.v[i] = a.seEst * T[i];
        in.halfCode.v[i] = 0.5 * oneCodeAt(Rm);
        if (int(i % size_t(w)) % 37 == 5) {   // an impure pixel: a 10x error the law must never see
            in.pure[i] = 0;
            in.take1.v[i] = in.take2.v[i] = in.take3.v[i] = 10.0 * T[i];
        }
    }
    std::vector<RefKeyPart> parts = sceneParts();
    in.storedKey = referenceKey(parts);
    if (a.stale) parts[1].bytes[0] ^= 1;
    in.liveKey = referenceKey(parts);
    return in;
}

void armLine(const Arm &a, const RefLawResult &r)
{
    if (r.refused) return;
    std::printf("arm %s: bias %+.4f %% (bar %.4f), outside %.4f %% (bar %.4f, P %.4f %%, %.2f %% on their own SE), "
                "structure %.4f %% (bar %.4f; lag %s, C %.3g, its bound %.3g, %ld pairs; tile %d px; fit b %.4f / %.4f), "
                "%ld pure\n",
                a.name, r.bias, r.biasBar, r.outside, r.outsideBar, 100.0 * r.tail, r.ownShare, r.structure,
                r.structureBar, r.lag.c_str(), r.c, r.cBound, r.pairs, r.tile, r.fitB1, r.fitB2, r.n);
    std::fflush(stdout);
}

/// One arm: judged once, or (a sweep) once a seed with the reds counted.
void runArm(const Arm &a, uint64_t seed, bool asReal)
{
    if (a.seeds > 1) {   // a counted sweep: each law it judges, the seeds that FAIL it
        struct Term {
            char key;
            const char *name, *law;
            bool expectOk;
            bool (RefLawResult::*ok)() const;
        };
        const Term terms[] = {{'B', "BIAS", "bias", a.biasOk, &RefLawResult::biasOk},
                              {'O', "OUTSIDE", "outside", a.outsideOk, &RefLawResult::outsideOk},
                              {'S', "STRUCTURE", "structure", a.structureOk, &RefLawResult::structureOk}};
        int red[3] = {0, 0, 0}, judged = 0, scaled = 0;
        for (int s = 0; s < a.seeds; ++s) {
            const RefLawResult r = judgeAgainstReference(build(a, 1000 + uint64_t(s)));
            judged += r.refused ? 0 : 1;
            scaled += (r.fitB1 != 1.0 || r.fitB2 != 1.0) ? 1 : 0;
            bool surprise = false;
            for (int t = 0; t < 3; ++t) {
                if (!std::strchr(a.judges, terms[t].key)) continue;
                const bool fails = !(r.*terms[t].ok)();
                red[t] += fails ? 1 : 0;
                surprise = surprise || fails == terms[t].expectOk;
            }
            if (surprise) armLine(a, r);
        }
        check(judged == a.seeds, std::string("sweep ") + a.name + ": every seed judged (" + std::to_string(judged) +
                                     " of " + std::to_string(a.seeds) + ")");
        if (a.code0 == a.code1) {   // a FLAT truth: no contrast above the reference's noise, so the fit's scale is 1
            lawLine((std::string("ref.") + a.name + ".fit_scaled_seeds").c_str(), scaled, "x", "==", 0.0);
            check(scaled == 0, std::string("sweep ") + a.name + ": a flat truth's fitted scale is 1 in every seed (" +
                                   std::to_string(a.seeds - scaled) + " of " + std::to_string(a.seeds) + ")");
        }
        for (int t = 0; t < 3; ++t) {
            if (!std::strchr(a.judges, terms[t].key)) continue;
            const std::string law = std::string("ref.") + a.name + "." + terms[t].law + "_red_seeds";
            if (terms[t].expectOk) {
                lawLine(law.c_str(), red[t], "x", "==", 0.0);
                check(red[t] == 0, std::string("sweep ") + a.name + ": " + terms[t].name + " passes in " +
                                       std::to_string(a.seeds - red[t]) + " of " + std::to_string(a.seeds) + " seeds");
            } else {
                lawLine(law.c_str(), red[t], "x", ">=", double(a.minRed));
                check(red[t] >= a.minRed, std::string("sweep ") + a.name + ": " + terms[t].name + " FAILS in " +
                                              std::to_string(red[t]) + " of " + std::to_string(a.seeds) +
                                              " seeds (at least " + std::to_string(a.minRed) + ")");
            }
        }
        return;
    }
    const RefLawResult r = judgeAgainstReference(build(a, seed));
    printReferenceLaws(a.name, r);
    armLine(a, r);
    if (asReal) {   // the red-once: this arm judged as a real comparison - every law must pass, nothing refused
        check(!r.refused, std::string("arm ") + a.name + " is judged (" + (r.refused ? r.why : "keyed") + ")");
        check(r.biasOk(), std::string("arm ") + a.name + ": BIAS within its bar");
        check(r.outsideOk(), std::string("arm ") + a.name + ": OUTSIDE within its bar");
        check(r.structureOk(), std::string("arm ") + a.name + ": STRUCTURE within its bar");
        return;
    }
    if (a.refused) {
        check(r.refused && r.why == "stale key",
              std::string("arm ") + a.name + ": a stale key REFUSES the comparison (\"" + r.why + "\")");
        return;
    }
    check(!r.refused, std::string("arm ") + a.name + " is judged");
    check(r.biasOk() == a.biasOk, std::string("arm ") + a.name + ": BIAS " + (a.biasOk ? "passes" : "FAILS"));
    check(r.outsideOk() == a.outsideOk, std::string("arm ") + a.name + ": OUTSIDE " + (a.outsideOk ? "passes" : "FAILS"));
    check(r.structureOk() == a.structureOk,
          std::string("arm ") + a.name + ": STRUCTURE " + (a.structureOk ? "passes" : "FAILS"));
}

void keyRules()
{
    const std::vector<RefKeyPart> parts = sceneParts();
    const std::string k = referenceKey(parts);
    check(k.size() == 64 && referenceKey(parts) == k, "the key is a sha256 (64 hex) and the same parts give the same key");
    // THE HASH IS SHA-256 (src/referee/referencelaw.h Sha256, std-only since the law moved out of tests/, PHOTON-S0V):
    // FIPS 180-4's examples, one block ("abc") and two (the 448-bit message: its padding spills into a second block)
    const auto sha = [](const std::string &m) { Sha256 h; h.add(m.data(), m.size()); return h.hex(); };
    check(sha("abc") == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad", "SHA-256(\"abc\") is FIPS 180-4's");
    check(sha("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq") ==
              "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1",
          "SHA-256 of the two-block example is FIPS 180-4's");
    std::vector<RefKeyPart> missing(parts.begin(), parts.end() - 1);
    check(referenceKey(missing).empty(), "a part missing (no seed) gives NO key");
    std::vector<RefKeyPart> swapped = parts;
    std::swap(swapped[0], swapped[1]);
    check(referenceKey(swapped).empty(), "the parts out of their order give NO key");
    std::vector<RefKeyPart> moved = parts;   // one byte moved from one part's end to the next part's start: framed apart
    moved[0].bytes.push_back(moved[1].bytes[0]);
    moved[1].bytes.erase(0, 1);
    check(referenceKey(moved) != k, "the same bytes split between two parts differently give another key");
    RefLawInput in = build(kArms[0], 1);
    in.storedKey.clear();
    RefLawResult r = judgeAgainstReference(in);
    check(r.refused && r.why == "no key", "a take with no stored key is REFUSED (\"" + r.why + "\")");
    in = build(kArms[0], 1);
    in.refBatches = 1;
    r = judgeAgainstReference(in);
    printReferenceLaws("one_batch", r);   // a refusal other than the key: `.refused 1 x == 0` fails, `.key` is 1
    check(r.refused && r.why.rfind("the reference has no two equal halves", 0) == 0,
          "a reference of one batch is REFUSED (\"" + r.why + "\")");
    in = build(kArms[0], 1);
    in.refBatches = 33;
    r = judgeAgainstReference(in);
    check(r.refused && r.why.rfind("the reference has no two equal halves", 0) == 0,
          "a reference of an odd batch count is REFUSED (\"" + r.why + "\")");
}

/// The Student-t tail against its closed forms: nu = 1 (Cauchy: 1 - 2 atan(x) / pi), nu = 2 (1 - x / sqrt(2 + x^2)), and
/// the normal's erfc(x / sqrt 2) as nu grows.
void tailRules()
{
    const double pi = 3.14159265358979323846;
    check(std::fabs(studentTwoSidedTail(3.0, 1) - (1.0 - 2.0 * std::atan(3.0) / pi)) < 1e-14, "the t_1 tail is Cauchy's");
    check(std::fabs(studentTwoSidedTail(3.0, 2) - (1.0 - 3.0 / std::sqrt(11.0))) < 1e-14, "the t_2 tail is closed form");
    // the tail's excess over the normal's is phi(x) (x^3 + x) / (2 nu) to first order: 2.5e-5 of the tail at x = 3,
    // nu = 1e6, so 1e-4 holds it and fails a wrong sum
    const double big = studentTwoSidedTail(3.0, 1000001), normal = std::erfc(3.0 / std::sqrt(2.0));
    check(std::fabs(big / normal - 1.0) < 1e-4, "the t tail tends to the normal's (nu 1000001: " + std::to_string(big) +
                                                    " vs " + std::to_string(normal) + ")");
    lawLine("ref.t31_tail_at_3", 100.0 * studentTwoSidedTail(3.0, 31), "%");
}

// ---- PHOTON-S0R: THE LAW HARDENED FOR LARGE PICTURES (three rows, one proof each) ---------------------------------
/// A flat truth (code 128) at 256^2, an EXACT engine unless `takeNoise` is given; the reference's 32 batch means the
/// furnace's (skewed) at relative sd `seRef` x sqrt(32) x `scale(x, y)`, with `hitsPerPixel` lamp hits a pixel (Poisson,
/// each the pixel's whole value over the take's expectation: the balance heuristic's small-lamp hit) when above 0.
RefLawInput flatInput(Rng &rng, int size, double seRef, double (*scale)(int, int), double hitsPerPixel)
{
    const int w = size, h = size;
    const size_t N = size_t(w) * h;
    RefLawInput in;
    for (RefPlane *p : {&in.ref, &in.refSe, &in.refHalfA, &in.refHalfB, &in.take1, &in.take2, &in.take3, &in.halfCode}) {
        p->w = w;
        p->h = h;
        p->v.assign(N, 0.0);
    }
    in.refBatches = kBatches;
    in.pure.assign(N, 1);
    const double T = srgbDecode(128.0 / 255.0), batchSd = seRef * std::sqrt(double(kBatches));
    const std::vector<double> &skew = furnaceBatchMeans();
    const double perBatch = hitsPerPixel / kBatches;   // a batch's expected hits
    for (size_t i = 0; i < N; ++i) {
        const double sd = batchSd * scale(int(i % size_t(w)), int(i / size_t(w)));
        double sa = 0.0, sb = 0.0, s2 = 0.0;
        for (int k = 0; k < kBatches; ++k) {
            double m = T * (1.0 + sd * skew[rng.next() % skew.size()]);
            if (hitsPerPixel > 0.0) {   // NEE carries (1 - eps) T, the hits eps T on average: eps = the hits' share
                int K = 0;
                for (double u = -std::log(rng.uniform()); u < perBatch; u -= std::log(rng.uniform())) ++K;
                const double eps = 0.5;
                m = m * (1.0 - eps) + eps * T * double(K) / perBatch;
            }
            (k & 1 ? sb : sa) += m;
            s2 += m * m;
        }
        const double Rm = (sa + sb) / kBatches;
        in.refHalfA.v[i] = sa / (kBatches / 2);
        in.refHalfB.v[i] = sb / (kBatches / 2);
        in.ref.v[i] = Rm;
        in.refSe.v[i] = std::sqrt(std::max(s2 - kBatches * Rm * Rm, 0.0) / (kBatches - 1) / kBatches);
        in.take1.v[i] = in.take2.v[i] = in.take3.v[i] = T;
        in.halfCode.v[i] = 0.5 * oneCodeAt(Rm);
    }
    std::vector<RefKeyPart> parts = sceneParts();
    in.storedKey = in.liveKey = referenceKey(parts);
    return in;
}

double scaleOne(int, int) { return 1.0; }
double scaleStripes2(int x, int) { return ((x / 2) & 1) ? 2.0 : 1.0; }   // 2-px stripes of 2x noise
double scaleStripes1(int x, int) { return (x & 1) ? 2.0 : 1.0; }         // 1-px stripes of 2x noise

/// stripes: OUTSIDE's pool at DENSE noise edges (the spec's owed 2x-noise-stripes arm at 256^2): an exact engine against
/// a skewed reference whose noise is 2x on every other 2-px (and 1-px) stripe passes OUTSIDE in every seed - the median
/// classifier and the halves' measured null (referenceoutside.h); the smooth control passes with N0 near P.
void rowStripes()
{
    struct Field { const char *name; double (*scale)(int, int); };
    const Field fields[] = {{"smooth", scaleOne}, {"stripes2x2", scaleStripes2}, {"stripes1x2", scaleStripes1}};
    for (const Field &f : fields) {
        int reds = 0;
        double share = 0.0, P = 0.0, null = 0.0;
        for (int s = 0; s < 4; ++s) {
            Rng rng{0x57a1ull + uint64_t(s) * 977u};
            const RefLawResult r = judgeAgainstReference(flatInput(rng, 256, 0.01, f.scale, 0.0));
            reds += !r.outsideOk();
            share += r.outside / 4.0;
            P += 100.0 * r.tail / 4.0;
            null += r.nullShare / 4.0;
        }
        std::printf("stripes %s: share %.4f %%, P %.4f %%, the halves' null %.4f %% (4 seeds at 256^2)\n", f.name, share, P,
                    null);
        lawLine((std::string("stripes.") + f.name + ".reds").c_str(), reds, "x", "==", 0.0);
        check(reds == 0, std::string("stripes ") + f.name + ": OUTSIDE passes an exact engine in every seed");
    }
}

/// fireflies: a take that PUBLISHES its SE, its noise Gaussian 2 % plus spikes of 20 sd at 1e-3 a pixel blurred 3 x 3,
/// stated honestly - OUTSIDE is REFUSED by name in every seed (judged it reads red: ff.py 40 of 40); the control, the
/// same take without spikes, is judged and passes (the gate reads a Gaussian take as one).
void rowFireflies()
{
    for (int spikes = 1; spikes >= 0; --spikes) {
        int refusedN = 0, passN = 0;
        double kurt = 0.0, bound = 0.0;
        for (int s = 0; s < 4; ++s) {
            Rng rng{0xf1ffull + uint64_t(s) * 131u};
            RefLawInput in = flatInput(rng, 256, 0.005, scaleOne, 0.0);
            const int w = 256, h = 256;
            const double T = in.take1.v[0], p = 1e-3, M = 20.0, sg = 0.02;
            const double sd = sg * std::sqrt(1.0 + (spikes ? p * (1.0 - p) * M * M : 0.0));
            in.estSe = in.ref;
            for (double &v : in.estSe.v) v = sd * T;
            for (RefPlane *t : {&in.take1, &in.take2, &in.take3}) {
                std::vector<double> sp(size_t(w) * h, 0.0), g = noiseField(rng, w, h, 1);
                for (double &v : sp) v = spikes ? ((rng.uniform() < p) ? M : 0.0) - p * M : 0.0;
                for (int y = 0; y < h; ++y)
                    for (int x = 0; x < w; ++x) {
                        double b = 0.0;   // the 3 x 3 box: a sum of 9 over 3 keeps a white field's variance
                        for (int dy = 0; dy < 3; ++dy)
                            for (int dx = 0; dx < 3; ++dx) b += sp[size_t((y + dy) % h) * w + size_t((x + dx) % w)];
                        t->v[size_t(y) * w + x] = T * (1.0 + sg * (g[size_t(y) * w + x] + b / 3.0));
                    }
            }
            const RefLawResult r = judgeAgainstReference(in);
            refusedN += r.outsideRefused;
            passN += r.outsideOk();
            kurt += r.kurtosis / 4.0;
            bound += r.kurtosisBound / 4.0;
        }
        std::printf("fireflies %s: kurtosis %.3f (bound %.3f), OUTSIDE refused in %d of 4, passed in %d of 4\n",
                    spikes ? "on" : "off (the control)", kurt, bound, refusedN, passN);
        if (spikes) check(refusedN == 4, "fireflies: OUTSIDE refused by name in every seed (a heavy-tailed take)");
        else check(refusedN == 0 && passN == 4, "fireflies control: a Gaussian take with its SE is judged and passes");
    }
}

/// hits: THE HIT-COUNT FLOOR. (1) the Poisson tail's arithmetic at lambda 0.7: 1 - e^-0.7 (1 + 0.7 + 0.245 + 0.0571667)
/// = 0.0057535; (2) a reference whose lamp is hit 0.05 times a pixel (the 1 cm lamp): OUTSIDE REFUSED "lamp hits under
/// the floor", BIAS passes; the same take with no hits plane (the floor removed) reads OUTSIDE RED - the floor is what
/// stands between the law and a false red; (3) 400 hits a pixel: judged, passes, the floor printed.
void rowHits()
{
    const double t07 = poissonTwoSidedTail(0.7, 3.0);
    std::printf("hits: the Poisson tail at lambda 0.7 %.7f (closed form 0.0057535)\n", t07);
    check(std::fabs(t07 - 0.0057535) < 2e-6, "hits: the Poisson two-sided tail at lambda 0.7 is its closed form");
    for (double lambda : {0.05, 400.0}) {
        Rng rng{0x417ull};
        RefLawInput in = flatInput(rng, 128, 0.002, scaleOne, lambda);
        RefLawInput bare = in;
        in.hits = in.ref;
        for (double &v : in.hits.v) v = lambda;
        const RefLawResult r = judgeAgainstReference(in), b = judgeAgainstReference(bare);
        printReferenceLaws(lambda < 1.0 ? "hits.small" : "hits.large", r);
        std::printf("hits %.2f: the lamp excess %.4f %%, the floor %.3f; with no hits plane OUTSIDE %.4f %% (bar %.4f)\n",
                    lambda, r.lampExcess, r.hitsFloor, b.outside, b.outsideBar);
        if (lambda < 1.0) {
            check(r.outsideRefused && r.outsideWhy == "lamp hits under the floor",
                  "hits 0.05: OUTSIDE refused by name (lamp hits under the floor)");
            check(r.biasOk(), "hits 0.05: BIAS still judged, and passes (the estimate is unbiased)");
            check(!b.outsideOk(), "hits 0.05: with the floor removed OUTSIDE reads red (the control)");
            check(lambda < r.hitsFloor, "hits 0.05: under the derived floor");
        } else {
            check(!r.outsideRefused && r.outsideOk(), "hits 400: above the floor, OUTSIDE judged and passes");
            check(lambda > r.hitsFloor, "hits 400: above the derived floor");
        }
    }
}

} // namespace

int main(int argc, char **argv)
{
    const bool byRow = argc == 3 && std::strcmp(argv[1], "--row") == 0;
    const bool byArm = argc == 3 && std::strcmp(argv[1], "--arm") == 0;
    if (!byRow && !byArm) {
        std::printf("usage: test_reference_law --row terms|key|correlated|correlatedwide|cards|frozen|skew|stripes|"
                    "fireflies|hits "
                    "| --arm <arm>\n");
        return 2;
    }
    const std::string name = std::string("reference.law_arithmetic") + (byRow ? std::string(".") + argv[2] : "");
    int armIndex = 0, ran = 0;
    for (const Arm &a : kArms) {
        const uint64_t seed = uint64_t(++armIndex);   // every arm keeps its seed whichever row runs it
        if (std::strcmp(argv[2], byRow ? a.row : a.name) != 0) continue;
        ++ran;
        runArm(a, seed, byArm);
    }
    if (byRow && std::strcmp(argv[2], "stripes") == 0) { rowStripes(); ++ran; }
    if (byRow && std::strcmp(argv[2], "fireflies") == 0) { rowFireflies(); ++ran; }
    if (byRow && std::strcmp(argv[2], "hits") == 0) { rowHits(); ++ran; }
    if (ran == 0) check(false, std::string(byRow ? "no row named " : "no arm named ") + argv[2]);
    if (byRow && std::strcmp(argv[2], "key") == 0) keyRules();
    if (byRow && std::strcmp(argv[2], "terms") == 0) tailRules();
    if (g_fail) std::printf("%s: FAILED (%d)\n", name.c_str(), g_fail);
    else std::printf("%s: PASSED\n", name.c_str());
    return g_fail ? 1 : 0;
}
