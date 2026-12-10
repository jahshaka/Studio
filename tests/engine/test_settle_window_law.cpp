// engine.settle_window_law — THE REFLECTION ACCUMULATOR's WINDOW as closed forms (the settle rebuild, sub-step A;
// SPECS/team/architect/DECISION-settle-rebuild.md laws 1-3; irisgl/engine/src/rayquery/include/jah_reflect_rest.glsl).
// No device, no Ogre: the shader's window and standard-error expressions are read from its source BY EXPRESSION (never by
// line), and the recurrence they define is run here in double precision.
// THE RECURRENCE: the accumulator starts at its seed (the moving history H of count N, its mean's variance var / (2N - 1)
// - the exponential mean's at blend 1 / N) and sample k = 1..v folds in with blend 1 / W(k - 1), W(u) = max( N, 1 + u / 2 ).
// LAWS: (1) the source holds the window, the fold's divisor and the SE factor as spelled below; (2) the weights (the seed's
// and every sample's) sum to 1; (3) v = 0 is the moving estimator: the first fold's blend is 1 / N; (4) THE FORGETTING:
// in the grown window what was folded before sample v0 keeps exactly v0 ( v0 + 1 ) / ( v ( v + 1 ) ) of the weight
// (~ ( v0 / v )^2; the cumulative mean kept v0 / v); (5) n_eff: in the grown window ( v >= 2 ( N - 1 ) ) the samples'
// n_eff = 1 / sum w_i^2 >= 3 v / 4, and = 3 v ( v + 1 ) / ( 2 ( 2 v + 1 ) ) exactly where the window grows from the
// first sample (N <= 1); (6) THE SE LAW IS CONSERVATIVE: the mean's variance over var, sum w_i^2 + w_seed^2 / (2N - 1),
// never exceeds the shader's factor, over the state's whole N field (0.125 .. 31.875) and v up to 4,096 - and equals it
// (to 1e-9) in a window grown from the first sample. NEGATIVE CONTROL: the cumulative mean (W = v) breaks law (4).
// usage: test_settle_window_law <jah_reflect_rest.glsl>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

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

// The shader's two functions, spelled as law (1) reads them from its source.
static double window(double vPrev, double n) { return std::max(n, 1.0 + 0.5 * vPrev); }
static double seFactor(double v, double n) { return 2.0 / (3.0 * window(v - 1.0, n)) * (1.0 + 0.5 / std::max(v, 1.0)); }

// The weights after v folds: [0] the seed's, [i] sample i's; the fold of sample k blends 1 / win(k - 1).
template <class Win> static std::vector<double> weights(int v, double n, Win win)
{
    std::vector<double> w(size_t(v) + 1, 0.0);
    w[0] = 1.0;
    for (int k = 1; k <= v; ++k) {
        const double b = 1.0 / win(double(k - 1), n);
        for (int i = 0; i < k; ++i) w[size_t(i)] *= 1.0 - b;
        w[size_t(k)] = b;
    }
    return w;
}

int main(int argc, char **argv)
{
    if (argc < 2) { std::printf("usage: test_settle_window_law <jah_reflect_rest.glsl>\n"); return 2; }
    const std::string src = slurp(argv[1]);
    check(!src.empty(), "the rest header read");
    // (1) THE SOURCE's EXPRESSIONS
    const char *exprs[] = {
        "return max( Nmov, 1.0 + 0.5 * vPrev );",
        "const float W = jahRestWindow( vPrev, Nmov );",
        "MD += ( sD - MD ) / W;",
        "q += ( sL * sL - q ) / W;",
        "return 2.0 / ( 3.0 * jahRestWindow( v - 1.0, Nmov ) ) * ( 1.0 + 0.5 / max( v, 1.0 ) );",
        "return sqrt( jahRestVarD( s ) * jahRestSeFactor( v, Nmov ) );",
    };
    for (const char *e : exprs) check(src.find(e) != std::string::npos, std::string("the shader reads \"") + e + "\"");

    const int kV = 4096;
    double worstSum = 0.0, worstSe = -1.0, worstSeN = 0.0, worstExact = 0.0;
    int worstSeV = 0;
    bool forgetOk = true, neffOk = true, exactOk = true, blendOk = true;
    // the state's N field: 5.3 fixed, 0.125 .. 31.875 (jah_reflect_state.glsl)
    for (int q = 1; q <= 255; q += (q < 24 ? 1 : 7)) {
        const double n = q * 0.125;
        // (2) the sum, at v = 512 (past every N's grown start)
        {
            const std::vector<double> w = weights(512, n, window);
            double sum = 0.0;
            for (double x : w) sum += x;
            worstSum = std::max(worstSum, std::fabs(sum - 1.0));
        }
        // (3) v = 0: the first fold's blend is the moving estimator's 1 / N (N >= 1; under 1 the first sample is whole)
        const double b1 = 1.0 / window(0.0, n);
        if (std::fabs(b1 - 1.0 / std::max(n, 1.0)) > 1e-15) blendOk = false;
        // (6) and (5): the SE factor against the exact variance at every v; n_eff in the grown window. A fold scales every
        // earlier weight by (1 - b) and adds b: the samples' sum of squares s2 and the seed's weight w0 follow exactly.
        double s2 = 0.0, w0 = 1.0;
        for (int v = 1; v <= kV; ++v) {
            const double b = 1.0 / window(double(v - 1), n);
            s2 = s2 * (1.0 - b) * (1.0 - b) + b * b;
            w0 *= 1.0 - b;
            const double seedVar = n >= 1.0 ? 1.0 / (2.0 * n - 1.0) : 0.0;   // (under N 1 the seed's weight is 0)
            const double f = s2 + w0 * w0 * seedVar;
            const double margin = seFactor(v, n) - f;
            if (worstSe < 0.0 || margin < worstSe) { worstSe = margin; worstSeN = n; worstSeV = v; }
            if (n <= 1.0) {
                worstExact = std::max(worstExact, std::fabs(seFactor(v, n) - f));
                const double exact = 3.0 * v * (v + 1.0) / (2.0 * (2.0 * v + 1.0));
                if (std::fabs(1.0 / s2 - exact) > 1e-6 * exact) exactOk = false;
            }
            if (v >= 2.0 * (n - 1.0) && 1.0 / s2 < 0.75 * v - 1e-9) neffOk = false;
        }
        // (4) the forgetting, in the grown window: v0 from where the window grows
        const int g = int(std::ceil(std::max(2.0 * (n - 1.0), 1.0)));
        // (the weight the state after v0 samples keeps at v: every later fold scales it by 1 - 1 / W)
        for (int v0 = g; v0 <= 2048; v0 *= 2) {
            double before = 1.0;
            for (int v = v0 + 1; v <= kV; ++v) {
                before *= 1.0 - 1.0 / window(double(v - 1), n);
                const double law = double(v0) * (v0 + 1.0) / (double(v) * (v + 1.0));
                if (std::fabs(before - law) > 1e-9) forgetOk = false;
            }
        }
    }
    check(worstSum < 1e-9, "(2) every N: the weights sum to 1 (worst |sum - 1| " + std::to_string(worstSum) + ")");
    check(blendOk, "(3) v = 0 is the moving estimator: the first fold's blend is 1 / N");
    check(forgetOk, "(4) the forgetting: what was folded before v0 keeps v0 (v0 + 1) / (v (v + 1)) in the grown window");
    check(neffOk, "(5) n_eff >= 3 v / 4 in the grown window, every N");
    check(exactOk, "(5) n_eff = 3 v (v + 1) / (2 (2 v + 1)) where the window grows from the first sample");
    check(worstSe >= -1e-12, "(6) the SE factor is never under the exact variance (worst margin " + std::to_string(worstSe) +
                                 " at N " + std::to_string(worstSeN) + ", v " + std::to_string(worstSeV) + ")");
    check(worstExact < 1e-9, "(6) and equals it where the window grows from the first sample (worst " +
                                 std::to_string(worstExact) + ")");
    // NEGATIVE CONTROL: the cumulative mean (W = v + 1 at vPrev = v) keeps v0 / v of the past - law (4) breaks
    {
        const auto cumulative = [](double vPrev, double) { return vPrev + 1.0; };
        const std::vector<double> wc = weights(1024, 1.0, cumulative);
        double before = 0.0;
        for (int i = 0; i <= 64; ++i) before += wc[size_t(i)];
        const double law = 64.0 * 65.0 / (1024.0 * 1025.0);
        std::printf("control: the cumulative mean keeps %.6f of the first 64 of 1,024 samples, the window %.6f\n", before, law);
        check(before > 10.0 * law, "negative control: the cumulative mean fails the forgetting law (the check can fail)");
    }
    std::printf("engine.settle_window_law: %s\n", gFail ? ("FAILED (" + std::to_string(gFail) + ")").c_str() : "PASSED");
    return gFail ? 1 : 0;
}
