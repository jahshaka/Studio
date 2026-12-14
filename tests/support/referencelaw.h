#pragma once
// THE REFERENCE LAW's ARITHMETIC (PHOTON-REBUILD S0 a1; the design: the lead repo's SPECS/team/architect/DESIGN-photon-S0.md
// § 2). A picture E of the engine is judged against a converged REFERENCE R of the same view (an independent, unbiased
// estimator with its own published error), over the PURE pixels of a region, by three laws and one refusal:
//   BIAS       d = E - R; bias = 100 x mean(d) / mean(R) %. Law: |bias| <= 1 % + k x sqrt(sum(SE_ref^2 + SE_est^2)) / (N mean R)
//              (the 1 % floor: a sampled estimate within 1 % of its law is the method working; the second term is the SE of
//              mean(d) when every pixel's error is independent: the miss must exceed its own derived error to be one).
//   OUTSIDE    the share of pixels with |d| > max(k sigma_i, 1 % R_i, half a display code at i), sigma_i^2 = SE_ref^2 +
//              SE_est^2. Law: <= P + k sqrt(P (1 - P) / N), P = erfc(k / sqrt 2) the two-sided Gaussian tail at k (0.27 % at
//              k = 3) and its binomial error - derived, not chosen; the 1 % and half-code floors only make the share smaller.
//   STRUCTURE  C1 = mean over horizontally and vertically adjacent pure pairs (i, j) of (E1_i - RA_i - m1)(E2_j - RB_j - m2):
//              RA, RB the reference's two independent halves, E1, E2 two engine takes far enough apart that their noise is
//              independent, m1, m2 the factors' means over the pure pixels. Every noise term is independent across the two
//              factors, so E[C1] is the lag-1 AUTOCOVARIANCE of the bias b_i (centred: a constant offset is BIAS's term,
//              never this one's) and 0 for an unbiased estimator whatever its noise. structure = 100 x sqrt(max(C1, 0)) /
//              mean(R) %. Law: RED only when BOTH structure > 1 % (the floor) AND C1 > 4 x sd(products) / sqrt(pairs) (its
//              own error: the products are uncorrelated under the null, since a shared pixel's partner factors are
//              independent and of mean 0) - so the bar on `structure` is max(1 %, 100 x sqrt(that bound) / mean(R)).
//   THE KEY    a stored take answers only the scene it was taken of: KEY = sha256 over the parts below, in their order;
//              a stored key that is missing or differs from the key of the LIVE scene REFUSES the comparison (never green
//              by default), and a refusal prints no law number.
// Every non-finite d counts OUTSIDE and makes the bias non-finite (never inside a bar by NaN's comparisons).
#include "lawline.h"

#include <QByteArray>
#include <QByteArrayView>
#include <QCryptographicHash>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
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
    RefPlane take1, take2, estSe;              ///< the engine's two takes (take1 is E) and its published SE (empty = 0)
    RefPlane halfCode;                         ///< the linear width of HALF a display code at each pixel (the view's tonemap)
    std::vector<uint8_t> pure;                 ///< 1 = a pure pixel: judged
    std::string storedKey, liveKey;            ///< the take's key and the live scene's (referenceKey)
    double k = 3.0;
};

struct RefLawResult {
    bool refused = false;
    std::string why;                           ///< the refusal: "no key", "stale key", "sizes differ", "no pure pixel", ...
    long n = 0, pairs = 0;
    double meanR = 0.0;
    double bias = 0.0, biasBar = 0.0;          ///< signed %, of mean R; the law on |bias|
    double outside = 0.0, outsideBar = 0.0;    ///< % of the pure pixels
    double structure = 0.0, structureBar = 0.0;///< % of mean R
    double c1 = 0.0, c1Bar = 0.0;              ///< the centred lag-1 product mean and its 4-sigma bound (radiance^2)
    double seRefCodes = 0.0, pureShare = 0.0;  ///< the median SE_ref in display codes; the pure share, %
    bool biasOk() const { return !refused && std::fabs(bias) <= biasBar; }
    bool outsideOk() const { return !refused && outside <= outsideBar; }
    bool structureOk() const { return !refused && structure <= structureBar; }
    bool pass() const { return biasOk() && outsideOk() && structureOk(); }
};

inline RefLawResult judgeAgainstReference(const RefLawInput &in)
{
    RefLawResult r;
    auto refuse = [&r](const char *why) { r.refused = true; r.why = why; return r; };
    if (in.storedKey.empty() || in.liveKey.empty()) return refuse("no key");
    if (in.storedKey != in.liveKey) return refuse("stale key");
    const int w = in.ref.w, h = in.ref.h;
    const size_t N = size_t(std::max(w, 0)) * size_t(std::max(h, 0));
    auto sized = [&](const RefPlane &p, bool optional) {
        return (optional && p.v.empty()) || (p.w == w && p.h == h && p.v.size() == N);
    };
    if (N == 0 || !sized(in.ref, false) || !sized(in.refSe, false) || !sized(in.refHalfA, false) ||
        !sized(in.refHalfB, false) || !sized(in.take1, false) || !sized(in.take2, false) || !sized(in.estSe, true) ||
        !sized(in.halfCode, false) || in.pure.size() != N)
        return refuse("sizes differ");

    // BIAS and OUTSIDE: one pass over the pure pixels; the factors' means for STRUCTURE on the way.
    double sumD = 0.0, sumR = 0.0, sumVar = 0.0, sumF1 = 0.0, sumF2 = 0.0;
    long out = 0;
    std::vector<double> seCodes;
    for (size_t i = 0; i < N; ++i) {
        if (!in.pure[i]) continue;
        ++r.n;
        const double R = in.ref.v[i], d = in.take1.v[i] - R;
        const double var = in.refSe.v[i] * in.refSe.v[i] + in.estSe.at(i) * in.estSe.at(i);
        sumD += d;
        sumR += R;
        sumVar += var;
        const double thr = std::max({in.k * std::sqrt(var), 0.01 * std::fabs(R), in.halfCode.v[i]});
        if (!(std::fabs(d) <= thr)) ++out;
        seCodes.push_back(in.halfCode.v[i] > 0.0 ? in.refSe.v[i] / (2.0 * in.halfCode.v[i])
                                                 : std::numeric_limits<double>::infinity());
        sumF1 += in.take1.v[i] - in.refHalfA.v[i];
        sumF2 += in.take2.v[i] - in.refHalfB.v[i];
    }
    if (r.n == 0) return refuse("no pure pixel");
    if (!(sumR > 0.0)) return refuse("the reference is dark");
    r.meanR = sumR / double(r.n);
    r.bias = 100.0 * sumD / sumR;
    r.biasBar = 1.0 + 100.0 * in.k * std::sqrt(sumVar) / sumR;
    const double tail = std::erfc(in.k / std::sqrt(2.0));
    r.outside = 100.0 * double(out) / double(r.n);
    r.outsideBar = 100.0 * (tail + in.k * std::sqrt(tail * (1.0 - tail) / double(r.n)));
    std::nth_element(seCodes.begin(), seCodes.begin() + seCodes.size() / 2, seCodes.end());
    r.seRefCodes = seCodes[seCodes.size() / 2];
    r.pureShare = 100.0 * double(r.n) / double(N);

    // STRUCTURE: the centred lag-1 products over adjacent pure pairs, right and down.
    const double m1 = sumF1 / double(r.n), m2 = sumF2 / double(r.n);
    double sumP = 0.0, sumP2 = 0.0;
    auto pair = [&](size_t i, size_t j) {
        const double p = (in.take1.v[i] - in.refHalfA.v[i] - m1) * (in.take2.v[j] - in.refHalfB.v[j] - m2);
        sumP += p;
        sumP2 += p * p;
        ++r.pairs;
    };
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const size_t i = size_t(y) * size_t(w) + size_t(x);
            if (!in.pure[i]) continue;
            if (x + 1 < w && in.pure[i + 1]) pair(i, i + 1);
            if (y + 1 < h && in.pure[i + size_t(w)]) pair(i, i + size_t(w));
        }
    if (r.pairs == 0) return refuse("no adjacent pure pair");
    r.c1 = sumP / double(r.pairs);
    const double sd = std::sqrt(std::max(sumP2 / double(r.pairs) - r.c1 * r.c1, 0.0));
    r.c1Bar = 4.0 * sd / std::sqrt(double(r.pairs));
    r.structure = 100.0 * std::sqrt(std::max(r.c1, 0.0)) / r.meanR;
    r.structureBar = std::max(1.0, 100.0 * std::sqrt(std::max(r.c1Bar, 0.0)) / r.meanR);
    return r;
}

/// The result as LAW lines `ref.<name>.*` (tests/support/lawline.h); a refusal prints `.key` (or its why) and no law number.
inline void printReferenceLaws(const std::string &name, const RefLawResult &r)
{
    const std::string p = "ref." + lawName(name);
    const bool keyed = !(r.refused && (r.why == "no key" || r.why == "stale key"));
    lawLine((p + ".key").c_str(), keyed ? 1.0 : 0.0, "x", "==", 1.0);
    if (r.refused) {
        std::printf("REFUSED %s: %s\n", p.c_str(), r.why.c_str());
        std::fflush(stdout);
        return;
    }
    lawLine((p + ".bias").c_str(), std::fabs(r.bias), "%", "<=", r.biasBar);
    lawLine((p + ".outside").c_str(), r.outside, "%", "<=", r.outsideBar);
    lawLine((p + ".structure").c_str(), r.structure, "%", "<=", r.structureBar);
    lawLine((p + ".se_ref").c_str(), r.seRefCodes, "codes");
    lawLine((p + ".pure").c_str(), r.pureShare, "%");
}

/// THE KEY's parts, in their one order: the material rows, the light rows, the sky's parameters, the TLAS instances'
/// transforms and geometry ids, the cameras, the size, the kernel's SPIR-V, the seed.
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

/// sha256 over every part, each framed as its name, a zero byte, its length (8 bytes, little-endian) and its bytes - so no
/// two different part lists frame to the same stream. "" (NO KEY) when a part is missing, extra or out of order.
inline std::string referenceKey(const std::vector<RefKeyPart> &parts)
{
    const std::vector<std::string> &names = referenceKeyParts();
    if (parts.size() != names.size()) return {};
    QCryptographicHash h(QCryptographicHash::Sha256);
    for (size_t i = 0; i < parts.size(); ++i) {
        if (parts[i].name != names[i]) return {};
        h.addData(QByteArrayView(names[i].c_str(), qsizetype(names[i].size() + 1)));
        const uint64_t len = parts[i].bytes.size();
        char le[8];
        for (int b = 0; b < 8; ++b) le[b] = char((len >> (8 * b)) & 0xffu);
        h.addData(QByteArrayView(le, 8));
        h.addData(QByteArrayView(parts[i].bytes.data(), qsizetype(parts[i].bytes.size())));
    }
    return h.result().toHex().toStdString();
}

} // namespace enginetest
