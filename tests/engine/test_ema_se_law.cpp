// engine.ema_se_law — THE REFLECTION HISTORY's PUBLISHED ERROR as a law of the maths (PHOTON-S2 (a) and (b),
// SPECS/PHOTON_S2_DESIGN.md; irisgl/engine/src/rayquery/include/jah_reflect_ema.glsl, rq_reflect_temporal.comp).
// No device, no Ogre: THE SHADER's HEADER IS COMPILED HERE (float as double: plain scalar GLSL), so the recurrence run
// below is the header's own functions, never a copy; the pass's calls of them are read from its source BY EXPRESSION.
// THE RECURRENCE (the temporal pass at a confidence of 1, a still texel inside its box): n = min( n_hist + 1, MaxFrames ),
// b = 1 / n, m' = mix( m, x, b ), v' = ( 1 - b ) ( v + b ( x - m )^2 ); a texel with no history takes its sample whole
// with n = 0 (the next fold's n is 1: it takes that sample whole too).
// THE ONE LAW (jahReflectSe2, the lead's ruling for (b)): AT THE CAP N, SE^2 = v / ( 2 ( N - 1 ) ); UNDER IT (n < N: the
// plain mean of the last n samples), SE^2 = v / ( n - 1 ); 0 at n <= 1.
// LAWS: (1) the pass calls the header as spelled below; per CASE - THE CAP (N in { 1, 2, 12 }, each stream folded
// 40 N + 40 times: the transient's weight (1 - 1/N)^(80 N) under e^-80) and UNDER THE CAP (n = 4 of a cap of 12: four
// folds from no history) - over R independent streams of Gaussian samples (mean mu, sigma): (A) THE MEAN's VARIANCE: the
// streams' sample variance of the mean s^2 is the regime's law (sigma^2 / ( 2N - 1 ) at the cap; sigma^2 / n under it)
// within its CHI-SQUARE bound: ( R - 1 ) s^2 / law ~ chi^2( R - 1 ) (the mean is a linear combination of Gaussians), the
// Wilson-Hilferty quantiles at z = 5 (two-sided 5.7e-7); (B) THE PUBLISHED ERROR is UNBIASED: the streams' mean of the
// header's SE^2 equals that law within 5 of its standard errors (the CLT over R streams) - at N = 1 the fold takes the
// sample whole, v = 0 and the published error is 0 (the deterministic lobe MaxFrames 1 is for, whose sigma is 0).
// THE CONTROLS (the check can fail): at the cap the design's first form v / ( 2N - 1 ) (the stored v's expectation is
// 2 ( N - 1 ) / ( 2N - 1 ) sigma^2); under the cap the cap's form v / ( 2 ( n - 1 ) ) (half the law) - each outside (B)'s
// bound.
// AND THE GATHER's PER-PROBE ERROR (jah_probe_error.glsl, compiled too): laws G1-G3 at probeRun below.
// The streams are a fixed sequence (splitmix64, Box-Muller): the row's numbers are the same on every run.
// usage: test_ema_se_law <rq_reflect_temporal.comp>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>

// THE SHADERS' HEADERS, compiled: GLSL's float is this row's double, its min / max / sqrt std's.
namespace glsl {
using std::max;
using std::min;
using std::sqrt;
#define float double
#include "jah_reflect_ema.glsl"
#include "jah_probe_error.glsl"
#undef float
}

static int gFail = 0;
static void check(bool ok, const std::string &what)
{
    std::printf("%s: %s\n", ok ? "ok" : "FAIL", what.c_str());
    std::fflush(stdout);
    if (!ok) ++gFail;
}
static std::string slurp(const char *path)
{
    std::ifstream f(path);
    std::stringstream s;
    s << f.rdbuf();
    return s.str();
}

// A fixed Gaussian sequence: splitmix64 to (0, 1], Box-Muller.
struct Gauss {
    uint64_t s;
    bool have = false;
    double spare = 0.0;
    explicit Gauss(uint64_t seed) : s(seed) {}
    double uniform()
    {
        uint64_t z = (s += 0x9E3779B97F4A7C15ull);
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
        z ^= z >> 31;
        return (double(z >> 11) + 1.0) * (1.0 / 9007199254740992.0);
    }
    double next()
    {
        if (have) { have = false; return spare; }
        const double r = std::sqrt(-2.0 * std::log(uniform())), t = 6.283185307179586 * uniform();
        spare = r * std::sin(t);
        have = true;
        return r * std::cos(t);
    }
};

struct Run {
    double n = 0.0;          // the count the streams ended at
    double meanVar = 0.0;    // the streams' sample variance of the mean
    double se2Mean = 0.0;    // the mean of the published SE^2
    double se2Sd = 0.0;      // ...its standard error over the streams
    double ctlMean = 0.0, ctlSd = 0.0;   // the control's form
};

// R streams under a cap of capN, each folded `folds` times from no history; ctlDiv the control's divisor of v given n
static Run run(int capN, int folds, int streams, double mu, double sigma, uint64_t seed, double (*ctlDiv)(double))
{
    Gauss g(seed);
    double sm = 0.0, smm = 0.0, ss = 0.0, sss = 0.0, sb = 0.0, sbb = 0.0, nEnd = 0.0;
    for (int r = 0; r < streams; ++r) {
        double m = mu + sigma * g.next(), v = 0.0, n = 0.0;   // no history: the first sample whole, n = 0
        for (int k = 0; k < folds; ++k) {
            const double x = mu + sigma * g.next();
            const double f = glsl::jahReflectFrames(n, 1.0, double(capN));
            const double b = 1.0 / f;
            v = glsl::jahReflectVarFold(v, x, m, b);
            m = m + b * (x - m);   // mix( m, x, b )
            n = f;
        }
        const double e = glsl::jahReflectSe2(v, n, double(capN)), c = v / ctlDiv(n);
        sm += m; smm += m * m;
        ss += e; sss += e * e;
        sb += c; sbb += c * c;
        nEnd = n;
    }
    const double R = double(streams);
    Run out;
    out.n = nEnd;
    out.meanVar = (smm - sm * sm / R) / (R - 1.0);
    out.se2Mean = ss / R;
    out.se2Sd = std::sqrt(std::max(sss / R - out.se2Mean * out.se2Mean, 0.0) / R);
    out.ctlMean = sb / R;
    out.ctlSd = std::sqrt(std::max(sbb / R - out.ctlMean * out.ctlMean, 0.0) / R);
    return out;
}
static double capFirstForm(double n) { return 2.0 * n - 1.0; }       // the design's first form at the cap
static double capFormUnder(double n) { return 2.0 * (n - 1.0); }     // the cap's form applied under the cap

// THE GATHER's PER-PROBE ERROR (jah_probe_error.glsl): a FIXED FIELD - kTexels texels of fixed anchor weights w_t, each
// with its fixed taps (the own ray at a = 1 and 1..8 neighbours at fixed a in (0, 1]) and its own per-ray sigma_t - and
// R frames of independent Gaussian rays over it. The frame's estimate E = sum w_t mu_t / W (mu_t the taps' weighted
// mean) has the exact variance V = sum w_t^2 sigma_t^2 A2_t / A_t^2 / W^2. Laws: (G1) the frames' sample variance of E
// is V within its chi-square bound (the field is what the row says it is); (G2) the header's frame variance (every
// texel measured: its w2All / w2Measured is 1) averages to V within 5 of its standard errors - and the capped history's
// RELATIVE error the header publishes is sqrt( V / ( 2h - 1 ) ) / E at that mean; (G3) a single tap reads -1 (no
// spread). CONTROL: the per-ray variance S / ( A - A2 / A ) taken for the mean's (A2 / A^2 dropped) is far off V.
struct ProbeRun {
    double V = 0.0, eVar = 0.0, estMean = 0.0, estSd = 0.0, ctlMean = 0.0, ctlSd = 0.0, E = 0.0, W = 0.0;
};
static ProbeRun probeRun(int frames, uint64_t seed)
{
    constexpr int kTexels = 64;
    double w[kTexels], mu[kTexels], sig[kTexels], a[kTexels][9];
    int taps[kTexels];
    Gauss shape(0xF1E1Dull);
    double W = 0.0, Etrue = 0.0, V = 0.0;
    for (int t = 0; t < kTexels; ++t) {
        w[t] = 0.05 + shape.uniform();
        mu[t] = 1.0 + 2.0 * shape.uniform();
        sig[t] = 0.1 + shape.uniform();
        taps[t] = 2 + int(shape.uniform() * 8.0);   // 2..9: the own ray and 1..8 neighbours
        if (taps[t] > 9) taps[t] = 9;
        double A = 0.0, A2 = 0.0;
        for (int j = 0; j < taps[t]; ++j) {
            a[t][j] = j == 0 ? 1.0 : 0.05 + 0.95 * shape.uniform();
            A += a[t][j];
            A2 += a[t][j] * a[t][j];
        }
        W += w[t];
        Etrue += w[t] * mu[t];
        V += w[t] * w[t] * sig[t] * sig[t] * A2 / (A * A);
    }
    Etrue /= W;
    V /= W * W;
    Gauss g(seed);
    double se = 0.0, see = 0.0, sv = 0.0, svv = 0.0, sc = 0.0, scc = 0.0;
    for (int f = 0; f < frames; ++f) {
        double E = 0.0, w2Var = 0.0, w2Meas = 0.0, w2All = 0.0, ctl = 0.0;
        for (int t = 0; t < kTexels; ++t) {
            double A = 0.0, A2 = 0.0, As = 0.0, As2 = 0.0;
            for (int j = 0; j < taps[t]; ++j) {
                const double s = mu[t] + sig[t] * g.next();
                A += a[t][j];
                A2 += a[t][j] * a[t][j];
                As += a[t][j] * s;
                As2 += a[t][j] * s * s;
            }
            const double S = glsl::jahTapSpread(A, As, As2);
            const double var = glsl::jahTapMeanVar(A, A2, S);
            E += w[t] * As / A;
            w2All += w[t] * w[t];
            if (var >= 0.0) { w2Var += w[t] * w[t] * var; w2Meas += w[t] * w[t]; }
            ctl += w[t] * w[t] * S / (A - A2 / A);
        }
        E /= W;
        // the header's frame variance: its relative SE at h = 1 (one frame), times E, squared
        const double rel = glsl::jahProbeRelSe(w2Var, w2Meas, w2All, W, E, 1.0);
        const double est = rel * E * rel * E;
        se += E; see += E * E;
        sv += est; svv += est * est;
        const double c = ctl / (W * W);
        sc += c; scc += c * c;
    }
    const double R = double(frames);
    ProbeRun out;
    out.V = V;
    out.E = Etrue;
    out.W = W;
    out.eVar = (see - se * se / R) / (R - 1.0);
    out.estMean = sv / R;
    out.estSd = std::sqrt(std::max(svv / R - out.estMean * out.estMean, 0.0) / R);
    out.ctlMean = sc / R;
    out.ctlSd = std::sqrt(std::max(scc / R - out.ctlMean * out.ctlMean, 0.0) / R);
    return out;
}

int main(int argc, char **argv)
{
    if (argc < 2) { std::printf("usage: test_ema_se_law <rq_reflect_temporal.comp>\n"); return 2; }
    const std::string pass = slurp(argv[1]);
    check(!pass.empty(), "the pass read");
    // (1) THE PASS CALLS THE HEADER (the published error and the per-texel instrument: the one law)
    const char *passExprs[] = {
        "const float frames = jahReflectFrames( histN, confidence, maxFrames );",
        "const float blend = 1.0 / frames;",
        "storeMean( tc, mix( jahFromYCoCg( hYc ), curD, blend ), jahReflectVarFold( histVar, curLuma, lKept, blend ), frames,",
        "storeMean( tc, curD, 0.0, 0.0, resolved.w, resumed, st, maxFrames );",
        "if( count >= capFrames )",
    };
    for (const char *e : passExprs) check(pass.find(e) != std::string::npos, std::string("the pass reads \"") + e + "\"");
    {
        const std::string call = "const float seD = sqrt( jahReflectSe2( max( var, 0.0 ), count, capFrames ) );";
        size_t k = 0, at = pass.find(call);
        for (; at != std::string::npos; at = pass.find(call, at + 1)) ++k;
        check(k == 2u, "the published error and the instrument both call \"" + call + "\" (" + std::to_string(k) + " calls)");
    }

    const int R = 100000;
    const double mu = 3.0, sigma = 0.5, z = 5.0;
    const double k = double(R - 1);
    const double wh = 2.0 / (9.0 * k);
    const double lo = std::pow(1.0 - wh - z * std::sqrt(wh), 3.0), hi = std::pow(1.0 - wh + z * std::sqrt(wh), 3.0);
    struct Case { const char *name; int cap, folds; double (*ctl)(double); const char *ctlName; };
    const Case cases[] = {
        { "the cap N 1", 1, 80, capFirstForm, "v / (2N - 1)" },
        { "the cap N 2", 2, 120, capFirstForm, "v / (2N - 1)" },
        { "the cap N 12", 12, 520, capFirstForm, "v / (2N - 1)" },
        { "under the cap: n 4 of 12", 12, 4, capFormUnder, "the cap's v / (2 (n - 1))" },
    };
    uint64_t seed = 0x5EED0000ull;
    for (const Case &c : cases) {
        const Run r = run(c.cap, c.folds, R, mu, sigma, ++seed, c.ctl);
        const bool atCap = r.n >= double(c.cap);
        const double law = atCap ? sigma * sigma / (2.0 * c.cap - 1.0) : sigma * sigma / r.n;
        const double ratio = r.meanVar / law;
        char line[360];
        std::snprintf(line, sizeof line,
                      "(A) %s (n %.0f): the mean's variance %.6g, its law %s %.6g, ratio %.5f within the chi-square "
                      "bound [%.5f, %.5f]", c.name, r.n, r.meanVar, atCap ? "sigma^2 / (2N - 1)" : "sigma^2 / n", law,
                      ratio, lo, hi);
        check(ratio >= lo && ratio <= hi, line);
        if (c.cap == 1) {
            std::snprintf(line, sizeof line, "(B) %s: the stored variance is 0 and the published SE^2 is 0 (%.3g)",
                          c.name, r.se2Mean);
            check(r.se2Mean == 0.0, line);
            continue;
        }
        std::snprintf(line, sizeof line,
                      "(B) %s: the published SE^2's mean %.6g against the law %.6g: %.2f of its standard errors (%.3g), "
                      "within %.0f", c.name, r.se2Mean, law, std::fabs(r.se2Mean - law) / r.se2Sd, r.se2Sd, z);
        check(std::fabs(r.se2Mean - law) <= z * r.se2Sd, line);
        std::snprintf(line, sizeof line,
                      "control %s: %s's mean %.6g is %.1f of its standard errors off the law (over %.0f: the check can "
                      "fail)", c.name, c.ctlName, r.ctlMean, std::fabs(r.ctlMean - law) / r.ctlSd, z);
        check(std::fabs(r.ctlMean - law) > z * r.ctlSd, line);
    }
    // THE GATHER's PER-PROBE ERROR (G1-G3)
    {
        const int F = 40000;
        const ProbeRun r = probeRun(F, 0x9A7E0001ull);
        const double kf = double(F - 1), whf = 2.0 / (9.0 * kf);
        const double lof = std::pow(1.0 - whf - z * std::sqrt(whf), 3.0), hif = std::pow(1.0 - whf + z * std::sqrt(whf), 3.0);
        char line[360];
        std::snprintf(line, sizeof line,
                      "(G1) the gather's fixed field: the frames' variance of E %.6g, the exact sum w^2 sigma^2 A2 / A^2 / W^2 "
                      "%.6g, ratio %.5f within [%.5f, %.5f]", r.eVar, r.V, r.eVar / r.V, lof, hif);
        check(r.eVar / r.V >= lof && r.eVar / r.V <= hif, line);
        std::snprintf(line, sizeof line,
                      "(G2) the header's frame variance's mean %.6g against %.6g: %.2f of its standard errors (%.3g), within %.0f",
                      r.estMean, r.V, std::fabs(r.estMean - r.V) / r.estSd, r.estSd, z);
        check(std::fabs(r.estMean - r.V) <= z * r.estSd, line);
        const double h = 10.0, relLaw = std::sqrt(r.V / (2.0 * h - 1.0)) / r.E;
        const double relHdr = glsl::jahProbeRelSe(r.V * r.W * r.W, 1.0, 1.0, r.W, r.E, h);
        std::snprintf(line, sizeof line, "(G2) the capped history's relative SE at h 10: the header %.6g, sqrt( V / 19 ) / E %.6g",
                      relHdr, relLaw);
        check(std::fabs(relHdr - relLaw) <= 1e-12 * relLaw, line);
        check(glsl::jahTapMeanVar(1.0, 1.0, 0.0) == -1.0 && glsl::jahTapMeanVar(0.0, 0.0, 0.0) == -1.0,
              "(G3) one tap (A^2 = A2) and no tap read -1: no spread to read");
        std::snprintf(line, sizeof line,
                      "control: the per-ray variance S / (A - A2 / A) taken for the mean's (A2 / A^2 dropped) %.6g is %.1f of "
                      "its standard errors off %.6g (over %.0f: the check can fail)", r.ctlMean,
                      std::fabs(r.ctlMean - r.V) / r.ctlSd, r.V, z);
        check(std::fabs(r.ctlMean - r.V) > z * r.ctlSd, line);
    }
    std::printf("engine.ema_se_law: %s\n", gFail ? ("FAILED (" + std::to_string(gFail) + ")").c_str() : "PASSED");
    return gFail ? 1 : 0;
}
