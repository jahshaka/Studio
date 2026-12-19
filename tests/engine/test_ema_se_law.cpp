// engine.ema_se_law — THE REFLECTION HISTORY's PUBLISHED ERROR as a law of the maths (PHOTON-S2 (a),
// SPECS/PHOTON_S2_DESIGN.md; irisgl/engine/src/rayquery/include/jah_reflect_ema.glsl, rq_reflect_temporal.comp).
// No device, no Ogre: the shader's recurrence and its error are read from its source BY EXPRESSION (never by line), and
// the recurrence they define is run here in double precision on a stationary stream of known sigma.
// THE RECURRENCE (the temporal pass at a confidence of 1, a still texel inside its box): N = min( N_hist + 1, MaxFrames ),
// b = 1 / N, m' = mix( m, x, b ), v' = ( 1 - b ) ( v + b ( x - m )^2 ); a texel with no history takes its sample whole
// with N = 0 (the next fold's N is 1).
// LAWS: (1) the sources hold the count, the blend, the folds and the published error as spelled below; (A) THE MEAN's
// VARIANCE: over R independent streams of Gaussian samples (mean mu, sigma), each folded 40 N + 40 times (the transient's
// weight (1 - 1/N)^(80 N) under e^-80), the streams' sample variance of the mean s^2 is sigma^2 / ( 2N - 1 ) within its
// CHI-SQUARE bound: ( R - 1 ) s^2 / ( sigma^2 / ( 2N - 1 ) ) ~ chi^2( R - 1 ) (the mean is a linear combination of
// Gaussians), the Wilson-Hilferty quantiles at z = 5 (two-sided 5.7e-7), N in { 1, 2, 12 }; (B) THE PUBLISHED ERROR is
// UNBIASED: the streams' mean of the header's SE^2 = v / ( 2 ( N - 1 ) ) equals sigma^2 / ( 2N - 1 ) within 5 of its
// standard errors (the CLT over R streams), N in { 2, 12 } (at N = 1 the fold takes the sample whole, v = 0 and the
// published error is 0: the deterministic lobe MaxFrames 1 is for, whose sigma is 0).
// THE CONTROL (the check can fail): the design's first form v / ( 2N - 1 ) is outside law (B)'s bound at N = 2 and 12 -
// the stored v's expectation is 2 ( N - 1 ) / ( 2N - 1 ) sigma^2 (jah_reflect_ema.glsl's derivation).
// The streams are a fixed sequence (splitmix64, Box-Muller): the row's numbers are the same on every run.
// usage: test_ema_se_law <jah_reflect_ema.glsl> <rq_reflect_temporal.comp>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>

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

// The shader's functions, spelled as law (1) reads them from its sources.
static double frames(double histN, double confidence, double maxFrames) { return std::min(histN * confidence + 1.0, maxFrames); }
static double varFold(double histVar, double x, double kept, double blend)
{
    return (1.0 - blend) * (histVar + blend * (x - kept) * (x - kept));
}
static double se2(double var, double n) { return n > 1.0 ? var / (2.0 * (n - 1.0)) : 0.0; }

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
    double meanVar = 0.0;    // the streams' sample variance of the mean
    double se2Mean = 0.0;    // the mean of the published SE^2
    double se2Sd = 0.0;      // ...its standard error over the streams
    double biasedMean = 0.0, biasedSd = 0.0;   // the control's v / ( 2N - 1 )
};

static Run run(int capN, int streams, double mu, double sigma, uint64_t seed)
{
    Gauss g(seed);
    const int folds = 40 * capN + 40;
    double sm = 0.0, smm = 0.0, ss = 0.0, sss = 0.0, sb = 0.0, sbb = 0.0;
    for (int r = 0; r < streams; ++r) {
        // no history: the first sample whole, N = 0
        double m = mu + sigma * g.next(), v = 0.0, n = 0.0;
        for (int k = 0; k < folds; ++k) {
            const double x = mu + sigma * g.next();
            const double f = frames(n, 1.0, double(capN));
            const double b = 1.0 / f;
            v = varFold(v, x, m, b);
            m = m + b * (x - m);   // mix( m, x, b )
            n = f;
        }
        const double e = se2(v, n), c = v / (2.0 * n - 1.0);
        sm += m; smm += m * m;
        ss += e; sss += e * e;
        sb += c; sbb += c * c;
    }
    const double R = double(streams);
    Run out;
    out.meanVar = (smm - sm * sm / R) / (R - 1.0);
    out.se2Mean = ss / R;
    out.se2Sd = std::sqrt(std::max(sss / R - out.se2Mean * out.se2Mean, 0.0) / R);
    out.biasedMean = sb / R;
    out.biasedSd = std::sqrt(std::max(sbb / R - out.biasedMean * out.biasedMean, 0.0) / R);
    return out;
}

int main(int argc, char **argv)
{
    if (argc < 3) { std::printf("usage: test_ema_se_law <jah_reflect_ema.glsl> <rq_reflect_temporal.comp>\n"); return 2; }
    const std::string ema = slurp(argv[1]), pass = slurp(argv[2]);
    check(!ema.empty() && !pass.empty(), "the header and the pass read");
    // (1) THE SOURCES' EXPRESSIONS
    const char *emaExprs[] = {
        "return min( histN * confidence + 1.0, maxFrames );",
        "return ( 1.0 - blend ) * ( histVar + blend * ( x - kept ) * ( x - kept ) );",
        "return N > 1.0 ? var / ( 2.0 * ( N - 1.0 ) ) : 0.0;",
    };
    for (const char *e : emaExprs) check(ema.find(e) != std::string::npos, std::string("the header reads \"") + e + "\"");
    const char *passExprs[] = {
        "const float frames = jahReflectFrames( histN, confidence, maxFrames );",
        "const float blend = 1.0 / frames;",
        "storeMean( tc, mix( jahFromYCoCg( hYc ), curD, blend ), jahReflectVarFold( histVar, curLuma, lKept, blend ), frames,",
        "storeMean( tc, curD, 0.0, 0.0, resolved.w, resumed, st, maxFrames );",
        "if( count >= capFrames )",
        "const float seD = sqrt( jahReflectSe2( max( var, 0.0 ), count ) );",
    };
    for (const char *e : passExprs) check(pass.find(e) != std::string::npos, std::string("the pass reads \"") + e + "\"");

    const int R = 100000;
    const double mu = 3.0, sigma = 0.5, z = 5.0;
    const double k = double(R - 1);
    const double wh = 2.0 / (9.0 * k);
    const double lo = std::pow(1.0 - wh - z * std::sqrt(wh), 3.0), hi = std::pow(1.0 - wh + z * std::sqrt(wh), 3.0);
    const int caps[] = { 1, 2, 12 };
    for (int capN : caps) {
        const Run r = run(capN, R, mu, sigma, 0x5EED0000ull + uint64_t(capN));
        const double law = sigma * sigma / (2.0 * capN - 1.0);
        const double ratio = r.meanVar / law;
        char line[320];
        std::snprintf(line, sizeof line,
                      "(A) N %d: the mean's variance %.6g, sigma^2 / (2N - 1) %.6g, ratio %.5f within the chi-square "
                      "bound [%.5f, %.5f]", capN, r.meanVar, law, ratio, lo, hi);
        check(ratio >= lo && ratio <= hi, line);
        if (capN == 1) {
            std::snprintf(line, sizeof line, "(B) N 1: the stored variance is 0 and the published SE^2 is 0 (%.3g)",
                          r.se2Mean);
            check(r.se2Mean == 0.0, line);
            continue;
        }
        std::snprintf(line, sizeof line,
                      "(B) N %d: the published SE^2's mean %.6g against sigma^2 / (2N - 1) %.6g: %.2f of its standard "
                      "errors (%.3g), within %.0f", capN, r.se2Mean, law, std::fabs(r.se2Mean - law) / r.se2Sd, r.se2Sd, z);
        check(std::fabs(r.se2Mean - law) <= z * r.se2Sd, line);
        std::snprintf(line, sizeof line,
                      "control N %d: v / (2N - 1)'s mean %.6g is %.1f of its standard errors off the law (over %.0f: the "
                      "check can fail; its expectation %.6g)", capN, r.biasedMean,
                      std::fabs(r.biasedMean - law) / r.biasedSd, z,
                      law * 2.0 * (capN - 1.0) / (2.0 * capN - 1.0));
        check(std::fabs(r.biasedMean - law) > z * r.biasedSd, line);
    }
    std::printf("engine.ema_se_law: %s\n", gFail ? ("FAILED (" + std::to_string(gFail) + ")").c_str() : "PASSED");
    return gFail ? 1 : 0;
}
