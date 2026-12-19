#pragma once
// THE REFERENCE LAW's ARITHMETIC (PHOTON-REBUILD S0 a1; the design: the lead repo's SPECS/team/architect/DESIGN-photon-S0.md
// § 2). A picture E of the engine is judged against a converged REFERENCE R of the same view (an independent, unbiased
// estimator: B batch means, B even, R their mean, SE_ref = sd(batch means) / sqrt(B), RA and RB the means of its odd and
// even batches: two equal, independent halves), over the PURE pixels of a region, by three laws and one refusal.
// A REFERENCE ROW SUPPLIES THREE ENGINE TAKES AND TWO REFERENCE HALVES: E1 = E, E2 and E3, taken far enough apart that their
// noise is independent (equal takes - a frozen picture - make the engine's error all bias, which it is; a part the takes
// share is bias too), and RA / RB. WHY THREE: STRUCTURE multiplies take 1's residual by take 2's, and its error is read from
// the noise alone - two noise fields, each with ONE take's covariance, INDEPENDENT of each other and free of the bias. Two
// takes give one such field (E1 - E2); the third gives the second. With one field in both factors the null's products
// have the noise's own autocovariance as their mean, which follows the picture's brightness: the tiles read it as error,
// and the bound was ~5x high on a contrasted picture (a 3 % cards pattern under correlated take noise passed 20 of 20
// seeds: the lead repo's spikes/photon-s0b/FINAL-READ-7c31f161c.md A1-1). d = E - R; sigma_i^2 = SE_ref^2 + SE_est^2.
//
// THE NOISE, ALONE: eta = (E1 - E2) / sqrt 2 and eta2 = (E1 + E2 - 2 E3) / sqrt 6 are orthogonal contrasts of three takes:
//   for independent takes of one covariance each has exactly that covariance, NO bias (the coefficients sum to 0), and the
//   two are uncorrelated (1 x 1 - 1 x 1 + 0 x -2 = 0; independent for Gaussian noise). (A proxy that leaves out its own
//   factor's take - (E2 - E3) and (E1 - E3) - shares E3: the two correlate by half, and their product's mean is half the
//   noise's autocovariance again.) rho = (RA - RB) / sqrt 2 is the same for a half's noise. An error's SE is read from
//   these, never from d or the products themselves: a structured bias would inflate its own bound there (measured: a +-0.5
//   sd block pattern over 25 % of a 256^2 region is past 4 SE in 0 of 50 seeds by the products' own tile SE, in 50 of 50
//   by the noise's: the lead repo's spikes/photon-s0b/REPORT.md).
// TILES - the error of a MEAN over a picture whose noise is spatially correlated (a denoised, filtered or reprojected take):
//   the summands are cut into square tiles of side t = floor(min(w, h) / 8) (32 px at 256^2, 16 px at 128^2, 135 px at
//   1920 x 1080), so a region has at least 8 x 8 = 64 tiles. The SE of a pair- or pixel-weighted mean M = sum S_t / sum n_t
//   is the cluster form SE^2 = m / (m - 1) x V / (sum n_t)^2, e_t = S_t - M n_t, V = sum e_t^2 + 2 sum over right and down
//   NEIGHBOUR tiles of e_t e_u (taken only where it raises V): the variance of a sum of tiles is their variances plus their
//   covariances; tiles further apart than a neighbour are independent while the correlation is shorter than a tile.
//   WHY min / 8: the SE is ESTIMATED from m >= 64 tiles, about 63 degrees of freedom: a 4-SE bound then holds a one-sided
//   tail P(t_63 > 4) = 8.5e-5 (the normal's 3.2e-5; at 16 tiles P(t_15 > 4) = 5.8e-4: fewer tiles cost the bound its
//   meaning), and the tile is as large as 64 tiles allow, so the correlation it holds reaches as far as the region can
//   give. Without the neighbour term a correlation of r px (an r-box field's products: mean lag r / 4) understates the SE
//   by about sqrt(1 + r / t) (measured, 300 seeds: 16-px tiles, an 8-px box: true sd / SE 1.14 plain, 1.05 with it). A
//   take correlated beyond a tile is under-stated: judge a larger region.
//
//   BIAS       bias = 100 x mean(d) / mean(R) %. Law: |bias| <= 1 % + k x SE(mean d) / mean R, SE(mean d) = the larger of
//              sqrt(sum sigma_i^2) / N (every pixel's error independent, the published SEs) and the TILE SE of the mean of
//              d's noise alone, eta - rho / sqrt 2 (what the published SEs miss: a correlated take, an engine that publishes
//              no SE yet). The 1 % floor: a sampled estimate within 1 % of its law is the method working; the second term:
//              the miss must exceed its own error.
//   OUTSIDE    the share of pixels with |d| > max(k sigma_i, 1 % R_i, half a display code at i), sigma_i^2 = SE_est,i^2 +
//              s_i^2, s_i^2 the REFERENCE's variance at i POOLED OVER ITS LIKE NEIGHBOURS (outsideSigma below: ONE law with
//              two callers, this judge and the reference's own rows against closed forms, tests/engine/
//              test_engine_reference.cpp). Law: <= outsideBar = P + k x the share's own error, P = the MEAN over the
//              judged pixels of each one's two-sided STUDENT-t tail at k, P(|t_nu_i| > k).
//              WHY NOT THE PIXEL's OWN SE_ref: a path sum is SKEWED (a roulette walk, a rare bright hit), and the SE a pixel
//              takes from its own B batch means rises with its own mean (the batches that raise the mean raise the spread),
//              so d / SE_ref,i has tails heavier than t_{B-1}: the studentised mean's known bias on skewed data (the
//              reference's own furnace paths, B = 32: |z| > 3 at 0.61-0.75 % against t_31's 0.529 %; the lead repo's
//              spikes/photon-s0b/outside5/sim.py, and the kernel lane's FINAL-READ-2b236ef43.md (2)).
//              THE POOL: s_i^2 = the mean SE_ref,j^2 over the judged pixels j != i of i's 5 x 5 window whose SE_ref,j^2 is
//              within a factor 4 of SE_ref,i^2 (its LIKE neighbours), when there are at least 4; else s_i = SE_ref,i with
//              nu_i = B - 1 (an isolated pixel: its own noise). i itself is left out, so d_i and s_i are independent and
//              d_i / s_i is a Student t for Gaussian batch means, nu_i = Satterthwaite's count (sum s_j^2)^2 / sum (s_j^4 /
//              (B - 1)) (24 x 31 = 744 for a full window of equal noise at B = 32: P = 0.279 % at k = 3): the coupling of a
//              pixel's mean and its SE is gone. WHY ONLY LIKE NEIGHBOURS: a pool estimates its members' mean variance, not
//              i's; at a NOISE EDGE (a shadow's rim, a texture, a mirror image's edge) the plain 5 x 5 pool reads the loud
//              side's pixels against a quieter noise (false reds) and the quiet side's against a louder one (a defect
//              hidden): the furnace's paths in 8-px blocks of 1x and 3x noise, 0.54-0.59 % against its 0.28 %. THE TEST: for
//              like noise and Gaussian batch means SE_j^2 / SE_i^2 is F(B - 1, B - 1), so at B = 32 a like neighbour is
//              dropped with P(F(31, 31) outside [1/4, 4]) = 2.2e-4 and one across a 3x noise step (9x the variance) kept
//              with P(F(31, 31) <= 4 / 9) = 1.4 % (outside5/fratio.py); the set depends on SE_ref,i only through that
//              near-certain split, so the coupling it brings back is small. Measured on the furnace's paths, 64^2, six
//              pictures a field (outside5/sim6.txt), share against P: smooth 0.228 / 0.280 %, one noise edge 0.330 / 0.281,
//              8-px stripes 0.317 / 0.283, 4-px stripes 0.334 / 0.285, an 8-px checker 0.301 / 0.285, a 1-3x gradient
//              0.273 / 0.280 - inside the bar; the pixel's own SE (0.61-0.75 %) and the plain pool (up to 0.60 %) are not.
//              Fewer batches widen F's spread: more like neighbours dropped (a smaller pool, its nu said), more kept across a
//              step (B >= 32 is the design's minimum). A known SE_est added makes each tail lighter, so P is conservative.
//              The share's own error is the binomial sqrt(P (1 - P) / N) (pixels independent) times the DESIGN EFFECT of
//              d's noise alone, read where its exceedances are plentiful: the TILE SE of the share of |eta - rho / sqrt 2| >
//              thr_i x 2 / k (that proxy has d's noise covariance under the null; 2 sigma: about 16x P's events) over its
//              own binomial, sqrt(P (1 - P) / (p2 (1 - p2))) x tileSE(p2), and never under the binomial. WHY: a correlated
//              take clusters its exceedances, and the binomial, which counts N independent pixels, under-states their spread
//              (an 8-px box, sigma 10 %, 128^2: OUTSIDE red in 2 of 100 null seeds); the tile SE of the 3-sigma exceedances
//              themselves is the spread of a handful of clusters (128^2, an 8-px box: about two clusters a picture), small
//              exactly when few fell, so it under-states too once P is honest (OUTSIDE red in 12 of 600 such seeds, and 5 of
//              600 for a 16-px box at 256^2: outside5/rates600.txt; the t_31 tail's over-stated P had hidden it). At 2
//              sigma there are ~16x the events, and the design effect is no smaller than at 3: Gaussian noise is tail-
//              independent, so the correlation of two pixels' exceedance indicators falls as the threshold rises (Sibuya
//              1960): the bound errs on the safe side. Never d's own exceedances: a localised defect would widen its own
//              bar. The 1 % and half-code floors only make the share smaller.
//              THE POOL's CLASSIFIER AND THE MEASURED NULL (PHOTON-S0R; referenceoutside.h says why and what was
//              measured): a like neighbour is chosen against the MEDIAN of i's 3 x 3 neighbours' SE^2, never i's own, and
//              the bar stands on max(P, N0), N0 the share of the reference's OWN halves' contrast |(RA - RB) / 2| past the
//              same thresholds: dense noise edges (1-2 px stripes, a 2-px checker) the pool misreads are read by N0 too.
//              THE HIT-COUNT FLOOR (the final read of S0A5): a sized lamp's BRDF hits each carry about the whole pixel
//              value, so a pixel whose take expects few of them (`hits`, lambda: the kernel's sum of p_B / p_L at its
//              visible NEE samples, the importance estimate of the chance a BRDF draw meets the lamp, over the take's
//              paths) has a Poisson error, not a Gaussian one. Each pixel's exact two-sided Poisson tail at k over P is
//              added to P (the law then holds it); when that excess passes the bar's own allowance k sqrt(P (1 - P) / N)
//              OUTSIDE is REFUSED by name ("lamp hits under the floor": more paths) and BIAS and STRUCTURE are still
//              judged (a summed error stays valid). The derived floor printed: the least lambda above which the Poisson
//              tail stays under P + the allowance (the 0.1 m lamp at 5 m, ~0.7 hits at 2048 paths, is under it).
//              THE FIREFLY GATE: a take that PUBLISHES its SE (S2 on) is judged by a Gaussian tail, which clustered
//              outliers break whatever the design effect (spikes of 20 sd at 1e-3 a pixel, 3 x 3 blurred, honestly
//              stated: 0.94 % against P 0.28 %, red in 40 of 40 null seeds at 256^2: spikes/photon-s0r/ff.py); its noise
//              proxy's kurtosis past 3 + 4 tile SEs REFUSES OUTSIDE by name. With no published SE the engine's whole
//              error is error, and the share judges it as it is.
//   STRUCTURE  the residual of each engine take against ITS OWN half of the reference, the uniform part removed:
//              f1 = E1 - (a1 + b1 RA), f2 = E2 - (a2 + b2 RB), (a, b) fitted per factor over the pure pixels (factor 1 holds
//              only E1 and RA, factor 2 only E2 and RB: their noises stay independent). A constant offset (a) and a uniform
//              relative bias (b) are BIAS's, never STRUCTURE's (the lead's ruling 2026-12-14). b = cov(E, RA) / (var(RA) -
//              var of RA's own noise): plain least squares would shrink b by var(T) / (var(T) + noise) (the error in the
//              regressor) and leave (1 - b)(T - mean T) in BOTH factors - a positive C of up to noise / 4 on an EXACT engine
//              (a dark, low-contrast region at half a display code reads past the 1 % floor). A half's noise variance is
//              2 SE_ref^2 (two equal halves: SE_ref^2 = (var A + var B) / 4). b = 1 unless the contrast var(RA) - that
//              noise is past 4 x its own error under no contrast, sqrt(sum 2 (2 SE_ref^2)^2) / N (the sample variance of
//              N independent normals of variance s_i^2 has variance sum 2 s_i^4 / N^2): a flat picture's scale is its
//              offset, and a denominator at its noise is a random number (a flat 64^2 region, frozen white error 20 %:
//              b = 15.9, STRUCTURE red at 4.2 SE; with the gate, b = 1).
//              C_D = the mean over pure pairs (i, i + D) of f1_i f2_{i+D}, for D = 1 and 2 px along x and along y. The two
//              factors' noises are independent, so E[C_D] = the residual bias's AUTOCOVARIANCE at D, 0 for an unbiased
//              estimator whatever its noise, however correlated within a take. Its error, 4 SE(C_D), takes the larger of
//              two SEs, one for each null an unbiased engine can show:
//              (1) INDEPENDENT TAKES - the TILE SE of the same lag's products of the noise alone,
//              (eta - b1 rho)_i (eta2 - b2 rho)_{i+D}: each factor's proxy has its factor's noise covariance (the take's
//              plus b^2 the half's), the two are independent, so the products have the null's mean (0) and covariance
//              (gamma1(i, j) gamma2(i + D, j + D)) at every pair; the tiles then hold a correlated take. Only the
//              reference's part, b1 b2 rho_i rho_{i+D}, uses one field twice (two halves give one contrast): exact for a
//              reference whose noise is white (a pixel-independent path tracer); a correlated reference would over-state
//              it - the safe side.
//              (2) A SHARED, WHITE ERROR - the POINTWISE SE sqrt(sum p^2) / pairs of the residual products p themselves.
//              A part the takes share (a frozen picture: all of it) cancels from eta and eta2, so (1) cannot see it; it is
//              bias, and STRUCTURE judges only its PATTERN. A white field b has no pattern, but C_D still carries its
//              sampling spread: p_i = b_i b_{i+D} and p_j are uncorrelated for i != j at D >= 1 (they share at most one
//              factor, of mean 0), so Var(C_D) = E[p^2] / pairs, estimated by sum p^2 / pairs^2 (without it a frozen white
//              error of 10 % read STRUCTURE red in 18 of 40 seeds at 256^2, of 20 % in 40 of 40). A pattern does not
//              mask itself here (as the products' TILE spread would): its sum p^2 grows as b^4, its C as b^2 x pairs, so
//              the pointwise SE is 1 / sqrt(pairs) of the pattern's own C; a frozen CORRELATED error is a pattern, red.
//              WHY TWO LAGS, TWO-SIDED: a +-b checker of s-px blocks along an axis gives E[C_L] = b^2 (1 - 2 L / s) for
//              L <= s (the square wave's triangular autocovariance, periodic in 2 s). Lag 1 alone is BLIND to s = 2 (2 x 2
//              quads: a half-resolution pass's error, E[C_1] = 0), sees s = 1 (a pixel checker) only as a NEGATIVE
//              C_1 = -b^2, and s = 3 at b^2 / 3. Lags 1 and 2 read two-sided give max |E[C]| >= b^2 / 3 for EVERY s (s = 1:
//              -b^2 at L = 1, +b^2 at L = 2; s = 2: -b^2 at L = 2; s = 3: b^2 / 3 at both; s >= 4: (1 - 2 / s) b^2 >= b^2 / 2
//              at L = 1): no block size is blind (one-sided, s = 2 would be). Random-sign blocks of s px (the cards'
//              fixed-set aliasing, 20-25 x 8 px) give b^2 (1 - L / s) >= 0, seen at lag 1. What no lag sees is an error
//              independent from pixel to pixel: no pattern; per pixel it is OUTSIDE's. structure_D = 100 x sqrt(|C_D|) /
//              mean(R) %, the RMS of the pattern in % of mean R. RED when for some D BOTH structure_D > 1 % (the floor) AND
//              |C_D| > 4 SE(C_D) (its own error), so bar_D = max(1 %, 100 x sqrt(4 SE) / mean R); the line reports the D
//              with the largest structure_D / bar_D. A false red under the null: 4 lags x 2 sides x P(t_63 > 4) = 6.8e-4 a
//              judgement for Gaussian products (the OPERATING RANGE: what is measured).
// THE OPERATING RANGE (what a row's author may rely on; measured by the lead repo's spikes/photon-s0b/a1-third-take/
//   probe.cpp, runs.txt, and the row's arms):
//   - the takes' noise: white, or correlated over up to HALF a tile (an 8-px box at 128^2, 8 and 16 px at 256^2),
//     independent between takes, plus any part they SHARE (frozen takes: a deterministic engine, eta = eta2 = 0), on a
//     ramp, a flat or a two-tone truth. The null's false reds a judgement: white takes 0 of 2000 (128^2); 8-px correlated
//     takes, STRUCTURE 1 of 1000 and OUTSIDE 0 of 1000 at 256^2, STRUCTURE 4 of 2000 at 128^2 (the tile SEs are
//     estimated from 64 tiles of heavy-tailed products: ~3x the Gaussian rate; judge 256^2 or more); OUTSIDE under the
//     pooled law and its design effect (the fifth round), 1 of 600 at 128^2 (8-px) and 0 of 600 at 256^2 (16-px)
//     (outside5/rates600-design.txt); 16-px at 256^2, 0 of 100; frozen white error 10 %, 0 of 1000 (256^2), 20 %, 0 of
//     400 (64^2, flat and two-tone); the reference's batch means SKEWED (the furnace's), smooth and at sharp noise edges,
//     OUTSIDE 0 of 40 at 128^2, 1 of 40 at 256^2 on one edge, the share 1-5 % over its P (outside5/shares40.txt: the
//     like set's residual coupling to the pixel's own SE). OUTSIDE the range: a
//     correlation of a WHOLE tile (an 8-px box at 64^2, 16 px at 128^2: OUTSIDE red in 1-2 of 100), and a correlated
//     take on a small region (64^2, 8-px tiles, a 4-px box: STRUCTURE red in 3 of 400) - a correlated take is judged on
//     128^2 or more.
//   - the patterns SEEN at 3 % RMS (red in every seed measured): checkers of 1, 2, 3 and 128 px and a 128 x 256 step (half
//     the region) under 5 % white noise; the cards' bricks under 10 % white noise, under 5 % 8-px correlated noise
//     (20 of 20 on a ramp and a two-tone), and on frozen takes. NOT seen, by construction: an error independent from pixel
//     to pixel (OUTSIDE's), a whole-region block (a constant: BIAS's), a pattern proportional to the truth (the fit's:
//     BIAS's), anything under the 1 % floor, and a pattern under its noise's bound: bar = sqrt(4 SE(C)) / mean R, about
//     sigma x sqrt(4 sqrt(sum rho^2 / pairs)) - 2.9 % for 10 % 8-px correlated noise at 256^2.
//     THE LAW's REACH (the third final read's measurement, the lead repo's spikes/photon-s0b/final-read-7177bbaa5/
//     runs.txt): a 3 % cards pattern under 10 % 8-px correlated take noise fails STRUCTURE in 7 of 20 seeds - the limit of
//     a correct 4-SE test, the pattern sitting at its own bound - and in 20 of 20 at 5 % noise: A REFERENCE ROW TAKES
//     TAKES QUIET ENOUGH THAT THIS BAR IS AT MOST HALF THE PATTERN IT HUNTS (the bar scales with sigma: about 1.8 to
//     2.1 % at 5 % - a mean bar of 1.77 % on the ramp and 2.13 % on the two-tone at 256^2, the fourth final read's runs
//     - where the 3 % pattern was seen in every seed, the bar at 0.59-0.71 of it).
//   - NOT covered: take noise correlated beyond a tile (the bound is under-stated: judge a larger region), a reference
//     with correlated noise (its part over-stated: the safe side), a region thinner than 8 tiles of a useful size.
//   THE KEY    a stored take answers only the scene it was taken of: KEY = sha256 over the parts below, in their order;
//              a stored key that is missing or differs from the key of the LIVE scene REFUSES the comparison. THE
//              CONTRACT (a5 builds the parts): every part hashes CONTENT, never an id, an index or a name - `materials` the
//              material rows AND the bytes of every texture they read; `lights` the light rows; `sky` its parameters
//              AND every table of it the kernel reads (the sun disc's cone and colour, the atmosphere's constants and its
//              sky-view table's texels);
//              `instances` the TLAS transforms AND each instance's geometry bytes (its vertex and index buffers); `cameras`
//              the view (every eye's matrices); `size` the picture's; `kernel` the tracer's version (its SPIR-V bytes and any
//              table it reads that the SPIR-V does not hold); `seed`. A rebaked mesh or an edited texture under the same id
//              is a new key.
// ANY REFUSAL (a key, sizes, a dark or empty region, a reference without two equal halves) prints a FAILING LAW line,
// `ref.<name>.refused 1 x == 0`, and no law number: a reader of the LAW lines alone never sees a refusal as green.
// Every non-finite d counts OUTSIDE and makes the bias non-finite (never inside a bar by NaN's comparisons).
#include "lawline.h"
#include "referenceoutside.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>
#include <string>
#include <vector>

namespace enginetest {

/// One channel of linear radiance over a w x h picture, row-major. An EMPTY plane reads 0 everywhere (an engine part that
/// publishes no SE yet: SE_est = 0 until S2, the law then on its stricter side).
struct RefPlane {
    int w = 0, h = 0;
    std::vector<double> v;
    double at(size_t i) const { return v.empty() ? 0.0 : v[i]; }
};

struct RefLawInput {
    RefPlane ref, refSe, refHalfA, refHalfB;   ///< the stored take: its mean, its SE, its two independent halves
    int refBatches = 0;                        ///< the batch means its SE is taken from: nu = refBatches - 1
    RefPlane take1, take2, take3, estSe;       ///< the engine's THREE takes (take1 is E) and its published SE (empty = 0)
    RefPlane halfCode;                         ///< the linear width of HALF a display code at each pixel (the view's tonemap)
    RefPlane hits;                             ///< the take's EXPECTED BRDF hits on a sized lamp a pixel (empty: none)
    std::vector<uint8_t> pure;                 ///< 1 = a pure pixel: judged
    std::string storedKey, liveKey;            ///< the take's key and the live scene's (referenceKey)
    double k = 3.0;
};

struct RefLawResult {
    bool refused = false;
    std::string why;                           ///< the refusal: "no key", "stale key", "sizes differ", "no pure pixel", ...
    long n = 0, pairs = 0;                     ///< the pure pixels; the pairs of the reported lag
    int tile = 0;                              ///< the tile's side, px
    double meanR = 0.0;
    double bias = 0.0, biasBar = 0.0;          ///< signed %, of mean R; the law on |bias|
    double outside = 0.0, outsideBar = 0.0;    ///< % of the pure pixels
    double tail = 0.0;                         ///< P: the mean over the pure pixels of each one's Student-t tail at k
    double ownShare = 0.0;                     ///< % of the pure pixels on their own SE_ref (fewer than 4 like neighbours)
    double nullShare = 0.0;                    ///< %: the reference's halves' own exceedances (THE MEASURED NULL)
    double lampExcess = 0.0;                   ///< %: the lamp hits' Poisson tail over P, the mean over the pure pixels
    double hitsMin = -1.0, hitsFloor = 0.0;    ///< the least expected hits of a pure pixel a lamp reaches; the floor
    double kurtosis = 0.0, kurtosisBound = 0.0;///< a published-SE take's noise proxy: its kurtosis and 3 + 4 SE
    bool outsideRefused = false;               ///< OUTSIDE alone refused (bias and structure still judged)
    std::string outsideWhy;
    double structure = 0.0, structureBar = 0.0;///< % of mean R, at the reported lag
    std::string lag;                           ///< the reported lag: x1, y1, x2, y2
    double c = 0.0, cBound = 0.0;              ///< its product mean and its 4-SE bound (radiance^2)
    double fitB1 = 0.0, fitB2 = 0.0;           ///< the two factors' fitted scales (1 + the uniform relative bias)
    double seRefCodes = 0.0, pureShare = 0.0;  ///< the median SE_ref in display codes; the pure share, %
    bool biasOk() const { return !refused && std::fabs(bias) <= biasBar; }
    bool outsideOk() const { return !refused && !outsideRefused && outside <= outsideBar; }
    bool structureOk() const { return !refused && structure <= structureBar; }
    bool pass() const { return biasOk() && outsideOk() && structureOk(); }
};

/// The tile's side for a w x h region (TILES, above).
inline int referenceTile(int w, int h) { return std::max(1, std::min(w, h) / 8); }

/// A mean accumulated by tiles, and its SE (TILES, above).
struct TileMean {
    int t = 1, tx = 0, ty = 0;
    std::vector<double> s, n;
    TileMean(int w, int h, int tile)
        : t(tile), tx((w + tile - 1) / tile), ty((h + tile - 1) / tile), s(size_t(tx) * size_t(ty), 0.0),
          n(size_t(tx) * size_t(ty), 0.0)
    {
    }
    void add(int x, int y, double v)
    {
        const size_t k = size_t(y / t) * size_t(tx) + size_t(x / t);
        s[k] += v;
        n[k] += 1.0;
    }
    double count() const
    {
        double c = 0.0;
        for (double v : n) c += v;
        return c;
    }
    double mean() const
    {
        double a = 0.0;
        for (double v : s) a += v;
        return a / count();
    }
    double se() const
    {
        const double N = count(), M = mean();
        std::vector<double> e(s.size());
        double v = 0.0, adj = 0.0;
        int m = 0;
        for (size_t k = 0; k < s.size(); ++k) {
            e[k] = s[k] - M * n[k];
            v += e[k] * e[k];
            if (n[k] > 0.0) ++m;
        }
        for (int y = 0; y < ty; ++y)
            for (int x = 0; x < tx; ++x) {
                const size_t k = size_t(y) * size_t(tx) + size_t(x);
                if (x + 1 < tx) adj += e[k] * e[k + 1];
                if (y + 1 < ty) adj += e[k] * e[k + size_t(tx)];
            }
        if (m < 2) return std::numeric_limits<double>::infinity();
        return std::sqrt(std::max(v, v + 2.0 * adj) * double(m) / double(m - 1)) / N;
    }
};

constexpr double kOutsideDesignK = 2.0;   ///< the threshold, in sigmas, where OUTSIDE reads its design effect (OUTSIDE)

inline RefLawResult judgeAgainstReference(const RefLawInput &in)
{
    RefLawResult r;
    auto refuse = [&r](const char *why) { r.refused = true; r.why = why; return r; };
    if (in.storedKey.empty() || in.liveKey.empty()) return refuse("no key");
    if (in.storedKey != in.liveKey) return refuse("stale key");
    if (in.refBatches < 2 || in.refBatches % 2) return refuse("the reference has no two equal halves (odd or < 2 batches)");
    const int w = in.ref.w, h = in.ref.h;
    const size_t N = size_t(std::max(w, 0)) * size_t(std::max(h, 0));
    auto sized = [&](const RefPlane &p, bool optional) {
        return (optional && p.v.empty()) || (p.w == w && p.h == h && p.v.size() == N);
    };
    if (N == 0 || !sized(in.ref, false) || !sized(in.refSe, false) || !sized(in.refHalfA, false) ||
        !sized(in.refHalfB, false) || !sized(in.take1, false) || !sized(in.take2, false) || !sized(in.take3, false) ||
        !sized(in.estSe, true) || !sized(in.hits, true) ||
        !sized(in.halfCode, false) || in.pure.size() != N)
        return refuse("sizes differ");
    r.tile = referenceTile(w, h);
    std::vector<double> se2(N);
    for (size_t i = 0; i < N; ++i) se2[i] = in.refSe.v[i] * in.refSe.v[i];
    const OutsideSigma pooled = outsideSigma(w, h, se2, in.pure, in.refBatches, in.k);

    // BIAS and OUTSIDE: one pass over the pure pixels; the noise alone and the fit's means on the way.
    const double rootHalf = std::sqrt(0.5), rootSixth = std::sqrt(1.0 / 6.0);
    TileMean dNoise(w, h, r.tile), exceed(w, h, r.tile);
    std::vector<double> eta(N, 0.0), eta2(N, 0.0), rho(N, 0.0);
    double sumD = 0.0, sumR = 0.0, sumVar = 0.0, sumSe2 = 0.0, sumSe4 = 0.0, sA = 0.0, sB = 0.0, s1 = 0.0, s2 = 0.0;
    long out = 0, nullOut = 0;
    double lampExcess = 0.0;
    std::vector<double> seCodes;
    struct Standard {   // a published-SE take's noise proxy over its stated sigma, and where (THE FIREFLY GATE)
        double z = 0.0;
        int x = 0, y = 0;
    };
    std::vector<Standard> z;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const size_t i = size_t(y) * size_t(w) + size_t(x);
            if (!in.pure[i]) continue;
            ++r.n;
            const double R = in.ref.v[i], d = in.take1.v[i] - R;
            const double var = in.refSe.v[i] * in.refSe.v[i] + in.estSe.at(i) * in.estSe.at(i);
            sumD += d;
            sumR += R;
            sumVar += var;
            sumSe2 += in.refSe.v[i] * in.refSe.v[i];
            sumSe4 += in.refSe.v[i] * in.refSe.v[i] * in.refSe.v[i] * in.refSe.v[i];
            eta[i] = rootHalf * (in.take1.v[i] - in.take2.v[i]);
            eta2[i] = rootSixth * (in.take1.v[i] + in.take2.v[i] - 2.0 * in.take3.v[i]);
            rho[i] = rootHalf * (in.refHalfA.v[i] - in.refHalfB.v[i]);
            const double dn = eta[i] - rootHalf * rho[i];
            dNoise.add(x, y, dn);
            const double thr = std::max({in.k * std::sqrt(pooled.var[i] + in.estSe.at(i) * in.estSe.at(i)),
                                         0.01 * std::fabs(R), in.halfCode.v[i]});
            if (!(std::fabs(d) <= thr)) ++out;
            if (!(std::fabs(rootHalf * rho[i]) <= thr)) ++nullOut;   // (RA - RB) / 2: the reference's noise alone
            exceed.add(x, y, std::fabs(dn) <= thr * (kOutsideDesignK / in.k) ? 0.0 : 1.0);
            if (!in.hits.v.empty()) {
                const double lambda = in.hits.v[i];
                lampExcess += std::max(poissonTwoSidedTail(lambda, in.k) - pooled.tail, 0.0);
                if (lambda > 0.0 && (r.hitsMin < 0.0 || lambda < r.hitsMin)) r.hitsMin = lambda;
            }
            if (!in.estSe.v.empty()) {
                z.push_back({dn / std::sqrt(pooled.var[i] + in.estSe.v[i] * in.estSe.v[i]), x, y});
            }
            seCodes.push_back(in.halfCode.v[i] > 0.0 ? in.refSe.v[i] / (2.0 * in.halfCode.v[i])
                                                     : std::numeric_limits<double>::infinity());
            sA += in.refHalfA.v[i];
            sB += in.refHalfB.v[i];
            s1 += in.take1.v[i];
            s2 += in.take2.v[i];
        }
    if (r.n == 0) return refuse("no pure pixel");
    if (!(sumR > 0.0)) return refuse("the reference is dark");
    const double n = double(r.n);
    r.meanR = sumR / n;
    r.bias = 100.0 * sumD / sumR;
    r.biasBar = 1.0 + 100.0 * in.k * std::max(std::sqrt(sumVar) / n, dNoise.se()) / r.meanR;
    r.tail = pooled.tail;
    r.ownShare = 100.0 * double(pooled.own) / n;
    r.outside = 100.0 * double(out) / n;
    // the design effect of the noise's exceedances, read at kOutsideDesignK where they are plentiful, scales the binomial
    const double pLo = exceed.mean(), seLo = exceed.se();
    const double clusterSe = pLo > 0.0 && pLo < 1.0 ? seLo * std::sqrt(r.tail * (1.0 - r.tail) / (pLo * (1.0 - pLo))) : 0.0;
    // THE HIT-COUNT FLOOR: the lamp hits' Poisson tail over P joins P (the law then holds them); past the bar's own
    // allowance OUTSIDE is refused by name - the share would judge the lamp's rare hits, not the engine
    const double allowance = in.k * std::sqrt(r.tail * (1.0 - r.tail) / n);
    lampExcess /= n;
    r.lampExcess = 100.0 * lampExcess;
    r.nullShare = 100.0 * double(nullOut) / n;
    r.outsideBar = 100.0 * outsideBar(r.tail + lampExcess, n, in.k, clusterSe, double(nullOut) / n);
    if (!in.hits.v.empty()) {
        r.hitsFloor = poissonHitFloor(in.k, r.tail + allowance);
        if (lampExcess > allowance) {
            r.outsideRefused = true;
            r.outsideWhy = "lamp hits under the floor";
        }
    }
    // THE FIREFLY GATE: a take that PUBLISHES its SE is judged by a Gaussian tail; its noise proxy's kurtosis past 3 by
    // 4 of its own (tile) SEs is a heavy tail the share cannot judge - refused by name (with no published SE every engine
    // error is error, and the law stands)
    if (!z.empty()) {
        double m2 = 0.0, m4 = 0.0;
        for (const Standard &s : z) {
            m2 += s.z * s.z / double(z.size());
            m4 += s.z * s.z * s.z * s.z / double(z.size());
        }
        TileMean u(w, h, r.tile);   // the kurtosis's linearisation, its error by tiles (a correlated take's too)
        for (const Standard &s : z) u.add(s.x, s.y, s.z * s.z * s.z * s.z / (m2 * m2) - 2.0 * m4 * s.z * s.z / (m2 * m2 * m2));
        r.kurtosis = m2 > 0.0 ? m4 / (m2 * m2) : 0.0;
        r.kurtosisBound = 3.0 + 4.0 * u.se();
        if (!(r.kurtosis <= r.kurtosisBound) && !r.outsideRefused) {
            r.outsideRefused = true;
            r.outsideWhy = "a heavy-tailed take (its published SE's kurtosis)";
        }
    }
    std::nth_element(seCodes.begin(), seCodes.begin() + seCodes.size() / 2, seCodes.end());
    r.seRefCodes = seCodes[seCodes.size() / 2];
    r.pureShare = 100.0 * n / double(N);

    // STRUCTURE: each factor's affine fit against its own half (centred sums), then its residual.
    const double mA = sA / n, mB = sB / n, m1 = s1 / n, m2 = s2 / n, halfNoise = 2.0 * sumSe2 / n;
    double vA = 0.0, vB = 0.0, c1A = 0.0, c2B = 0.0;
    for (size_t i = 0; i < N; ++i) {
        if (!in.pure[i]) continue;
        const double a = in.refHalfA.v[i] - mA, b = in.refHalfB.v[i] - mB;
        vA += a * a;
        vB += b * b;
        c1A += a * (in.take1.v[i] - m1);
        c2B += b * (in.take2.v[i] - m2);
    }
    const double dA = vA / n - halfNoise, dB = vB / n - halfNoise, contrastSe = std::sqrt(8.0 * sumSe4) / n;
    r.fitB1 = dA > 4.0 * contrastSe ? (c1A / n) / dA : 1.0;
    r.fitB2 = dB > 4.0 * contrastSe ? (c2B / n) / dB : 1.0;
    const double a1 = m1 - r.fitB1 * mA, a2 = m2 - r.fitB2 * mB;
    std::vector<double> f1(N, 0.0), f2(N, 0.0);
    for (size_t i = 0; i < N; ++i) {
        if (!in.pure[i]) continue;
        f1[i] = in.take1.v[i] - (a1 + r.fitB1 * in.refHalfA.v[i]);
        f2[i] = in.take2.v[i] - (a2 + r.fitB2 * in.refHalfB.v[i]);
    }
    struct Lag {
        const char *name = nullptr;
        int dx = 0, dy = 0;
    };
    static const Lag kLags[] = {{"x1", 1, 0}, {"y1", 0, 1}, {"x2", 2, 0}, {"y2", 0, 2}};
    double worst = -1.0;
    for (const Lag &L : kLags) {
        TileMean products(w, h, r.tile), noise(w, h, r.tile);
        double p2 = 0.0;
        for (int y = 0; y + L.dy < h; ++y)
            for (int x = 0; x + L.dx < w; ++x) {
                const size_t i = size_t(y) * size_t(w) + size_t(x);
                const size_t j = size_t(y + L.dy) * size_t(w) + size_t(x + L.dx);
                if (!in.pure[i] || !in.pure[j]) continue;
                const double p = f1[i] * f2[j];
                products.add(x, y, p);
                p2 += p * p;
                noise.add(x, y, (eta[i] - r.fitB1 * rho[i]) * (eta2[j] - r.fitB2 * rho[j]));
            }
        const double pairs = products.count();
        if (pairs == 0.0) continue;
        const double c = products.mean(), bound = 4.0 * std::max(noise.se(), std::sqrt(p2) / pairs);
        const double s = 100.0 * std::sqrt(std::fabs(c)) / r.meanR;
        const double bar = std::max(1.0, 100.0 * std::sqrt(bound) / r.meanR);
        const double ratio = s / bar;
        if (!(ratio <= worst)) {   // NaN wins: a non-finite C is reported, and fails its bar
            worst = std::isnan(ratio) ? std::numeric_limits<double>::infinity() : ratio;
            r.lag = L.name;
            r.c = c;
            r.cBound = bound;
            r.structure = s;
            r.structureBar = bar;
            r.pairs = long(pairs);
        }
    }
    if (r.lag.empty()) return refuse("no adjacent pure pair");
    return r;
}

/// The result as LAW lines `ref.<name>.*` (src/referee/lawline.h). `.refused` is always printed and FAILS on any refusal
/// (with the why on a REFUSED line, and no law number after it).
inline void printReferenceLaws(const std::string &name, const RefLawResult &r)
{
    const std::string p = "ref." + lawName(name);
    const bool keyed = !(r.refused && (r.why == "no key" || r.why == "stale key"));
    lawLine((p + ".refused").c_str(), r.refused ? 1.0 : 0.0, "x", "==", 0.0);
    lawLine((p + ".key").c_str(), keyed ? 1.0 : 0.0, "x", "==", 1.0);
    if (r.refused) {
        std::printf("REFUSED %s: %s\n", p.c_str(), r.why.c_str());
        std::fflush(stdout);
        return;
    }
    lawLine((p + ".bias").c_str(), std::fabs(r.bias), "%", "<=", r.biasBar);
    if (r.outsideRefused) {
        lawLine((p + ".outside.refused").c_str(), 1.0, "x", "==", 0.0);
        std::printf("REFUSED %s.outside: %s\n", p.c_str(), r.outsideWhy.c_str());
        std::fflush(stdout);
    } else {
        lawLine((p + ".outside").c_str(), r.outside, "%", "<=", r.outsideBar);
    }
    lawLine((p + ".null").c_str(), r.nullShare, "%");
    if (r.hitsMin >= 0.0) {
        lawLine((p + ".hits").c_str(), r.hitsMin, "x");
        lawLine((p + ".hits_floor").c_str(), r.hitsFloor, "x");
    }
    lawLine((p + ".structure").c_str(), r.structure, "%", "<=", r.structureBar);
    lawLine((p + ".se_ref").c_str(), r.seRefCodes, "codes");
    lawLine((p + ".pure").c_str(), r.pureShare, "%");
}

/// THE KEY's parts, in their one order (their CONTENT: THE KEY's contract, above).
inline const std::vector<std::string> &referenceKeyParts()
{
    static const std::vector<std::string> parts = {"materials", "lights", "sky",    "instances",
                                                   "cameras",   "size",   "kernel", "seed"};
    return parts;
}

struct RefKeyPart {
    std::string name;
    std::string bytes;
};

/// SHA-256 (FIPS 180-4), streamed: the key's hash in std C++ alone (the referee's home is std-only: the lab, the selftest
/// runner and the rows include it; src/referee/). Its digest is the standard one, byte for byte (the row
/// reference.law_arithmetic.key holds it against the FIPS 180-4 example "abc").
struct Sha256 {
    uint32_t h[8] = {0x6a09e667u, 0xbb67ae85u, 0x3c6ef372u, 0xa54ff53au, 0x510e527fu, 0x9b05688cu, 0x1f83d9abu, 0x5be0cd19u};
    unsigned char block[64] = {};
    size_t used = 0;
    uint64_t total = 0;
    static uint32_t rotr(uint32_t x, int n) { return (x >> n) | (x << (32 - n)); }
    void compress()
    {
        static const uint32_t k[64] = {
            0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u, 0x3956c25bu, 0x59f111f1u, 0x923f82a4u, 0xab1c5ed5u,
            0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u, 0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u,
            0xe49b69c1u, 0xefbe4786u, 0x0fc19dc6u, 0x240ca1ccu, 0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
            0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u, 0xc6e00bf3u, 0xd5a79147u, 0x06ca6351u, 0x14292967u,
            0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u, 0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u,
            0xa2bfe8a1u, 0xa81a664bu, 0xc24b8b70u, 0xc76c51a3u, 0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
            0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u, 0x391c0cb3u, 0x4ed8aa4au, 0x5b9cca4fu, 0x682e6ff3u,
            0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u, 0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u};
        uint32_t w[64];
        for (int i = 0; i < 16; ++i)
            w[i] = uint32_t(block[4 * i]) << 24 | uint32_t(block[4 * i + 1]) << 16 | uint32_t(block[4 * i + 2]) << 8 |
                   uint32_t(block[4 * i + 3]);
        for (int i = 16; i < 64; ++i) {
            const uint32_t s0 = rotr(w[i - 15], 7) ^ rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
            const uint32_t s1 = rotr(w[i - 2], 17) ^ rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
            w[i] = w[i - 16] + s0 + w[i - 7] + s1;
        }
        uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4], f = h[5], g = h[6], hh = h[7];
        for (int i = 0; i < 64; ++i) {
            const uint32_t t1 = hh + (rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25)) + ((e & f) ^ (~e & g)) + k[i] + w[i];
            const uint32_t t2 = (rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22)) + ((a & b) ^ (a & c) ^ (b & c));
            hh = g; g = f; f = e; e = d + t1; d = c; c = b; b = a; a = t1 + t2;
        }
        h[0] += a; h[1] += b; h[2] += c; h[3] += d; h[4] += e; h[5] += f; h[6] += g; h[7] += hh;
    }
    void add(const void *data, size_t n)
    {
        const unsigned char *p = static_cast<const unsigned char *>(data);
        total += n;
        while (n) {
            const size_t take = std::min(n, size_t(64) - used);
            std::memcpy(block + used, p, take);
            used += take; p += take; n -= take;
            if (used == 64) { compress(); used = 0; }
        }
    }
    std::string hex()
    {
        const uint64_t bits = total * 8u;
        const unsigned char one = 0x80u, zero = 0u;
        add(&one, 1);
        while (used != 56) add(&zero, 1);
        unsigned char len[8];
        for (int i = 0; i < 8; ++i) len[i] = (unsigned char)(bits >> (56 - 8 * i));
        add(len, 8);
        static const char *const digits = "0123456789abcdef";
        std::string s;
        for (uint32_t v : h)
            for (int i = 28; i >= 0; i -= 4) s += digits[(v >> i) & 0xfu];
        return s;
    }
};

/// sha256 over every part, each framed as its name, a zero byte, its length (8 bytes, little-endian) and its bytes - so no
/// two different part lists frame to the same stream. "" (NO KEY) when a part is missing, extra or out of order.
inline std::string referenceKey(const std::vector<RefKeyPart> &parts)
{
    const std::vector<std::string> &names = referenceKeyParts();
    if (parts.size() != names.size()) return {};
    Sha256 h;
    for (size_t i = 0; i < parts.size(); ++i) {
        if (parts[i].name != names[i]) return {};
        h.add(names[i].c_str(), names[i].size() + 1);
        const uint64_t len = parts[i].bytes.size();
        char le[8];
        for (int b = 0; b < 8; ++b) le[b] = char((len >> (8 * b)) & 0xffu);
        h.add(le, 8);
        h.add(parts[i].bytes.data(), parts[i].bytes.size());
    }
    return h.hex();
}

} // namespace enginetest
