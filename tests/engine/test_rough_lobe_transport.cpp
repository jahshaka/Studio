// engine.rough_lobe_transport — THE ROUGH LOBE's HISTORY IS CARRIED TO THE CURRENT VIEW BEFORE IT IS BLENDED
// (ROUGH-LOBE-HISTORY-1, V2 plan 1.8; irisgl engine/src/RoughLobeCarry.h, the shader's one-line update as a pure function -
// source.rough_lobe_transport pins rq_probe_integrate.comp's lines to it). No device, no Ogre: a CPU code row.
//
// THE MODEL (the preflight's): at one surface point the lobe moves linearly under a walk, L_t = L0 + t dL; a frame's
// estimate is L(V) + n_t, its noise n_t (sigma) THE FRAME's TAPS' - shared by both views evaluated on them, so the
// carry's delta is L_t - L_(t-1). The blend is the gather's: 1 / (n + 1) while young (a true running mean, the first frame
// whole), floored at alpha = 1 / N (N = 10, the history's frames).
// THE LAWS (the closed forms):
//   (a) THE CARRIED MEAN's EXPECTATION IS L_t, young and at the floor (e_t = (1 - a) e_(t-1) + a n_t telescopes for any
//       L) - within 3 SE of 8,192 walks; with no noise to float rounding. Its spread at the floor is the EMA's,
//       sigma sqrt(a / (2 - a)).
//   (b) NEGATIVE CONTROL - THE BARE BLEND LAGS, by n dL / 2 at count n while young and by dL (1 - a) / a = (N - 1) dL at
//       the floor (within 3 SE): it breaks (a)'s law, which the row therefore can see.
//   (c) AT REST NOTHING MOVES: without a carry (no history, or the eye's view unmoved: the camera's bits equal) the delta
//       is the literal +0.0, the carried history is the stored one bit for bit and the mean is the bare mix's bits; with a
//       carry and equal lobes the delta is +0.0 too (x - x).
//   (d) THE SURFACE STEP (stage 2A): across a roughness step rho_a -> rho_b the carried mean's expectation is f( now ) up
//       to the byte's residue (1 - a)^n |f( rho_a ) - f( rho_h )| (rho_h the stored byte's decode) + 3 SE; NEGATIVE
//       CONTROL: stage 1's form (the history side at this rho) errs by (1 - a)^n |f( rho_a ) - f( rho_b )|, past it.
//   (e) THE REST WITH THE SURFACE: equal bytes and an unmoved eye -> no carry (the literal +0.0, the bare mix's bits); equal
//       bytes -> the history side's roughness IS this pixel's, bit for bit; CONTROL: one byte apart opens the gate.
//   (f) THE BYTE: round( y * 255 ), exact on every byte value's y and half a step around it, clamped; its decode monotone.
//   (g) THE FACING STEP (stage 3): a top pixel whose nearest texel holds its side face's history (the same byte, facing Na)
//       with its own surface's texel (facing Nb) in the footprint: the carried mean's expectation is f( now ) within 3 SE;
//       NEGATIVE CONTROL: 2A's form (the nearest always) errs by (1 - a)^n |f( Na ) - f( Nb )|, past that bound.
//   (h) THE REST: the nearest texel the own surface -> the pick IS the nearest, for every word (an interior pixel is 2A
//       bit for bit); no own-surface texel -> THE RESTART (-1: the count 0, the first frame whole - the mean IS this
//       frame's lobe: a pixel never carries another surface's history, the lead's ruling 10); never a texel that is not
//       valid (off the eye's layer, no history, another surface); CONTROL: a valid own texel beside a foreign nearest is
//       picked.
//   (i) THE CODE: the worst decode error over the sphere is under the 20-degree threshold (printed), so a normal 1e-3
//       from the history's always matches (an axis normal with +-1e-3 of noise keeps its facing); a 90-degree pair never
//       matches (a top against its side).
// (Each eye's own previous camera and one call site a lobe evaluator are the shader's text: source.rough_lobe_transport.)
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include "RoughLobeCarry.h"

using namespace jahshaka::engine::detail;

namespace {
int gFail = 0;
void check(bool ok, const char *what)
{
    std::printf("%s: %s\n", ok ? "ok" : "FAIL", what);
    if (!ok)
        ++gFail;
}
uint32_t bits(float f) { uint32_t u; std::memcpy(&u, &f, 4); return u; }

struct Pcg {   // a deterministic stream: the row's numbers are the code's
    uint64_t s;
    explicit Pcg(uint64_t seed) : s(seed * 2862933555777941757ull + 3037000493ull) {}
    float u()
    {
        s = s * 6364136223846793005ull + 1442695040888963407ull;
        return float((s >> 40) & 0xFFFFFFull) / 16777216.0f;
    }
    float n() { return (u() + u() + u() - 1.5f) * 2.0f; }   // zero mean, sigma 1
};

constexpr float kL0 = 0.5f, kDL = 0.004f, kSigma = 0.05f, kAlpha = 0.1f;   // N = 10
constexpr int kFrames = 200, kWalks = 8192;
float Lat(int t) { return kL0 + float(t) * kDL; }
float blendAt(int count) { return count == 0 ? 1.0f : std::fmax(1.0f / float(count + 1), kAlpha); }

// one walk: both histories from a first frame (count 0) on; each frame's estimate at the current and the previous view
// on the same taps
void walk(uint64_t seed, float noise, float *carriedOut, float *bareOut)
{
    Pcg rng(seed);
    float carried = 0.0f, bare = 0.0f;
    for (int t = 0; t <= kFrames; ++t) {
        const float n = noise * rng.n();
        const float lobeNow = Lat(t) + n, lobeAtPrev = Lat(t - 1) + n;
        const bool history = t > 0;
        const float b = blendAt(t);
        const float delta = roughLobeDelta(lobeNow, lobeAtPrev, history);
        carried = roughLobeMean(history ? roughLobeCarried(carried, delta) : 0.0f, lobeNow, b);
        bare = roughLobeMean(history ? bare : 0.0f, lobeNow, b);
        carriedOut[t] = carried;
        bareOut[t] = bare;
    }
}
} // namespace

int main()
{
    static float c[kFrames + 1], b[kFrames + 1];
    static double sc[kFrames + 1], sc2[kFrames + 1], sb[kFrames + 1], sb2[kFrames + 1];

    // (a) NO NOISE: the carried mean IS L_t to float rounding at every frame
    walk(1u, 0.0f, c, b);
    float worst = 0.0f;
    for (int t = 0; t <= kFrames; ++t)
        worst = std::fmax(worst, std::fabs(c[t] - Lat(t)));
    std::printf("no noise: |carried - L_t| worst %.3g over %d frames; the bare form at t %d: %+.6f (closed form %+.6f)\n",
                worst, kFrames + 1, kFrames, b[kFrames] - Lat(kFrames), -kDL * (1.0f - kAlpha) / kAlpha);
    check(worst < 4e-6f, "(a) no noise: the carried mean equals L_t to float rounding, young and at the floor");

    for (int w = 0; w < kWalks; ++w) {
        walk(uint64_t(w) + 2u, kSigma, c, b);
        for (int t = 0; t <= kFrames; ++t) {
            sc[t] += c[t]; sc2[t] += double(c[t]) * c[t];
            sb[t] += b[t]; sb2[t] += double(b[t]) * b[t];
        }
    }
    auto stats = [](const double *s, const double *s2, int t, double &mean, double &se, double &sd) {
        mean = s[t] / kWalks;
        sd = std::sqrt(std::fmax(s2[t] / kWalks - mean * mean, 0.0));
        se = sd / std::sqrt(double(kWalks));
    };
    // young frames (count n <= 9: blend 1 / (n + 1)) and the floor's (t 14, 28, 59 - the card rows' walk frames - and 200)
    for (int t : { 4, 9, 14, 28, 59, kFrames }) {
        double mc, sec, sdc, mb, seb, sdb;
        stats(sc, sc2, t, mc, sec, sdc);
        stats(sb, sb2, t, mb, seb, sdb);
        const double eC = mc - Lat(t), eB = mb - Lat(t);
        // the bare form's closed form: n dL / 2 while young; at the floor from t = 9 on, e_t = (1 - a)(e_(t-1) - dL) from
        // e_9 = -9 dL / 2, whose limit is -dL (1 - a) / a
        double lag = 0.0;
        if (t <= 9)
            lag = -double(t) * kDL / 2.0;
        else {
            lag = -9.0 * kDL / 2.0;
            for (int u = 10; u <= t; ++u)
                lag = (1.0 - kAlpha) * (lag - kDL);
        }
        std::printf("t %3d: L %.4f | carried E %+.6f (3 SE %.6f; sd %.5f, the floor's closed form %.5f) | bare E %+.6f "
                    "(closed form %+.6f, 3 SE %.6f)\n",
                    t, Lat(t), eC, 3.0 * sec, sdc, kSigma * std::sqrt(kAlpha / (2.0 - kAlpha)), eB, lag, 3.0 * seb);
        char what[200];
        std::snprintf(what, sizeof what, "(a) t %d: the carried mean's expectation is L_t within 3 SE", t);
        check(std::fabs(eC) <= 3.0 * sec + 1e-6, what);
        std::snprintf(what, sizeof what, "(b) t %d: the bare blend lags by its closed form within 3 SE", t);
        check(std::fabs(eB - lag) <= 3.0 * seb + 1e-6, what);
        if (t > 0) {
            std::snprintf(what, sizeof what, "(b) t %d: NEGATIVE CONTROL - the bare blend breaks (a)'s law", t);
            check(std::fabs(eB) > 3.0 * seb + 1e-6, what);
        }
    }
    {
        double mc, sec, sdc;
        stats(sc, sc2, kFrames, mc, sec, sdc);
        const double closed = kSigma * std::sqrt(kAlpha / (2.0 - kAlpha));
        check(std::fabs(sdc - closed) <= 0.05 * closed, "(a) the carried mean's spread at the floor is sigma sqrt(a / (2 - a)) within 5 %");
    }

    // (c) AT REST: no carry -> +0.0 literal, the stored history's bits, the bare mix's bits; equal lobes -> +0.0
    {
        const float stored = 0.4321f, lobe = 0.4567f;
        const float d0 = roughLobeDelta(0.7f, 0.3f, false);
        check(bits(d0) == 0u, "(c) no carry: the delta is +0.0 bit-exact (never evaluated)");
        check(bits(roughLobeCarried(stored, d0)) == bits(stored), "(c) no carry: the carried history IS the stored one, bit for bit");
        check(bits(roughLobeMean(roughLobeCarried(stored, d0), lobe, kAlpha)) == bits(roughLobeMean(stored, lobe, kAlpha)),
              "(c) no carry: the mean IS the bare mix's, bit for bit");
        check(bits(roughLobeDelta(lobe, lobe, true)) == 0u, "(c) a carry between equal lobes: +0.0 (x - x)");
        check(bits(roughLobeDelta(lobe, std::nextafter(lobe, 1.0f), true)) != 0u,
              "(c) CONTROL: a carry between lobes one ulp apart is not zero");
    }

    // (d) THE SURFACE STEP (2A): a history converged on rho_a's surface (its G-buffer y not a byte value: the byte's decode
    // rho_h is the history side's only error), the pixel steps to rho_b under a walk; f( rho ) a lobe of the roughness, the
    // view's change dL a frame on top, the noise the frame's taps' (shared by both evaluations). After n frames past the step
    // the carried mean's error is (1 - a)^n ( f( rho_a ) - f( rho_h ) ) (the closed form: the step frame carries
    // f( rho_b ) - f( rho_h ), then every frame's delta is exact) - bounded here by its magnitude + 3 SE. NEGATIVE CONTROL:
    // stage 1's form (the history side at THIS rho) errs by (1 - a)^n ( f( rho_a ) - f( rho_b ) ), past that bound.
    {
        auto f = [](float rho) { return 0.2f + 0.6f * rho * rho; };
        const float ya = 0.3011f, yb = 0.6f;
        const unsigned ba = roughByte(ya), bb = roughByte(yb);
        const float rhoA = std::sqrt(std::fmax(ya * 0.999f + 0.001f, 1e-6f)), rhoB = roughOfByte(bb);
        const float rhoH = roughOfByte(ba);
        constexpr int kStep = 60, kAfter = 12, kW = 4096;
        static double s2a[2][kAfter + 1], s2b[2][kAfter + 1];
        for (int stage1 = 0; stage1 < 2; ++stage1)
            for (int w = 0; w < kW; ++w) {
                Pcg rng(uint64_t(w) * 7u + 3u);
                float mean = 0.0f;
                unsigned stored = 0u;
                for (int t = 0; t <= kStep + kAfter; ++t) {
                    const float n = kSigma * rng.n();
                    const bool onB = t >= kStep;
                    const unsigned byteNow = onB ? bb : ba;
                    const float rho = onB ? rhoB : rhoA;
                    const bool history = t > 0;
                    const bool carry = roughLobeCarryGate(history, true, stored, byteNow);   // (a walk: the view moves)
                    const float rh = stage1 ? rho : roughLobeHistRough(stored, byteNow, rho);
                    const float lobeNow = f(rho) + float(t) * kDL + n;
                    const float lobeAtPrev = f(rh) + float(t - 1) * kDL + n;
                    const float delta = roughLobeDelta(lobeNow, lobeAtPrev, carry);
                    mean = roughLobeMean(history ? roughLobeCarried(mean, delta) : 0.0f, lobeNow, blendAt(t));
                    stored = byteNow;
                    if (t >= kStep) {
                        const double e = double(mean) - double(f(rhoB) + float(t) * kDL);
                        s2a[stage1][t - kStep] += e;
                        s2b[stage1][t - kStep] += e * e;
                    }
                }
            }
        const double byteErr = std::fabs(double(f(rhoA)) - double(f(rhoH)));
        const double stepErr = std::fabs(double(f(rhoA)) - double(f(rhoB)));
        std::printf("surface step: rho_a %.5f (byte %u decodes to %.5f), rho_b %.5f (byte %u): f(rho_a) - f(rho_h) %.6f, "
                    "f(rho_a) - f(rho_b) %.6f\n", rhoA, ba, rhoH, rhoB, bb, byteErr, stepErr);
        for (int n : { 1, 3, 10 }) {
            const double decay = std::pow(1.0 - kAlpha, double(n + 1));   // (the step frame itself, then n more)
            double m[2], se[2];
            for (int s = 0; s < 2; ++s) {
                m[s] = s2a[s][n] / kW;
                se[s] = std::sqrt(std::fmax(s2b[s][n] / kW - m[s] * m[s], 0.0) / kW);
            }
            const double bound = decay * byteErr + 3.0 * se[0] + 1e-6;
            std::printf("  %2d frames past the step: carried E err %+.6f (bound %.6f) | stage 1's form %+.6f (closed form %.6f)\n",
                        n, m[0], bound, m[1], decay * stepErr);
            char what[200];
            std::snprintf(what, sizeof what, "(d) %d frames past a surface step: the carried mean's expectation is f( now ) "
                          "within the byte's residue (1 - a)^n |f(rho_a) - f(rho_h)| + 3 SE", n);
            check(std::fabs(m[0]) <= bound, what);
            std::snprintf(what, sizeof what, "(d) %d frames past the step: NEGATIVE CONTROL - stage 1's form (the history "
                          "side at this rho) breaks that bound", n);
            check(std::fabs(m[1]) > bound, what);
        }
    }

    // (e) THE REST WITH THE SURFACE: equal bytes and an unmoved eye -> no carry, the literal +0.0, the bare mix's bits;
    // equal bytes and a moved eye -> the history side's roughness IS this pixel's (bit-equal: stage 1's evaluation); a
    // one-byte difference with an unmoved eye opens the gate (CONTROL: a non-zero delta).
    {
        const float rho = roughOfByte(77u), stored = 0.4321f, lobe = 0.4567f;
        auto f = [](float r) { return 0.2f + 0.6f * r * r; };
        const bool gRest = roughLobeCarryGate(true, false, 77u, 77u);
        check(!gRest, "(e) equal bytes, the eye unmoved: no carry");
        const float d = roughLobeDelta(f(rho), f(roughLobeHistRough(77u, 77u, rho)), gRest);
        check(bits(d) == 0u && bits(roughLobeMean(roughLobeCarried(stored, d), lobe, kAlpha)) ==
                                   bits(roughLobeMean(stored, lobe, kAlpha)),
              "(e) at rest: the delta is +0.0 bit-exact and the mean IS the bare mix's, bit for bit");
        check(bits(roughLobeHistRough(77u, 77u, 0.123456f)) == bits(0.123456f),
              "(e) equal bytes: the history side's roughness IS this pixel's (never the byte's decode), bit for bit");
        check(roughLobeCarryGate(true, true, 77u, 77u), "(e) equal bytes, the eye moved: the carry runs (stage 1's)");
        check(!roughLobeCarryGate(false, true, 77u, 78u), "(e) no history: no carry, whatever the byte");
        const bool gSeam = roughLobeCarryGate(true, false, 78u, 77u);
        const float dSeam = roughLobeDelta(f(rho), f(roughLobeHistRough(78u, 77u, rho)), gSeam);
        check(gSeam && bits(dSeam) != 0u, "(e) CONTROL: one byte apart, the eye unmoved: the gate opens, the delta is not zero");
    }

    // (f) THE BYTE: round( y * 255 ) - every byte value's y gives its byte, half a step either side the same byte, the
    // ends clamped; the decode is monotone
    {
        bool exact = true, half = true, mono = true;
        for (unsigned b = 0u; b < 256u; ++b) {
            const float y = float(b) / 255.0f;
            exact = exact && roughByte(y) == b;
            half = half && roughByte(y - 0.49f / 255.0f) == b && roughByte(y + 0.49f / 255.0f) == b;
            if (b > 0u)
                mono = mono && roughOfByte(b) > roughOfByte(b - 1u);
        }
        check(exact, "(f) every byte value's y stores its own byte");
        check(half, "(f) a y within half a step of a byte value stores that byte");
        check(roughByte(-0.5f) == 0u && roughByte(1.5f) == 255u, "(f) y outside [0, 1] is clamped");
        check(mono, "(f) the byte's decode rises with the byte");
    }

    // (g) THE FACING STEP (stage 3): a strip's top pixel (facing Nb) and its side face (facing Na), one box: the same byte.
    // Both histories converge from frame 0 under a walk; at the step frame the top pixel's NEAREST texel is the face's
    // (the footprint holds its own texel too), then its own again. The lobe is f( N ) + t dL + the taps' noise, both views
    // on THIS pixel's normal (one N, the carry's delta dL). Stage 3 reads the own texel: the mean's expectation is f( now );
    // 2A's form (the nearest always) keeps the face's history, (1 - a)^n ( f( Na ) - f( Nb ) ) n frames past the step.
    {
        auto f = [](float ny) { return 0.2f + 0.5f * ny; };   // a lobe of the normal: the side 0.2, the top 0.7
        const float na[3] = { 1.0f, 0.0f, 0.0f }, nb[3] = { 0.0f, 1.0f, 0.0f };
        const unsigned byte = roughByte(0.3f);
        const unsigned wFace = roughWord(byte, roughFacingCode(na[0], na[1], na[2]), byte);
        const unsigned wTop = roughWord(byte, roughFacingCode(nb[0], nb[1], nb[2]), byte);
        constexpr int kStep = 60, kAfter = 12, kW = 4096;
        static double s1[2][kAfter + 1], s2[2][kAfter + 1];
        int picked[2] = { -1, -1 };
        for (int form2A = 0; form2A < 2; ++form2A)
            for (int w = 0; w < kW; ++w) {
                Pcg rng(uint64_t(w) * 11u + 5u);
                float top = 0.0f, face = 0.0f;
                for (int t = 0; t <= kStep + kAfter; ++t) {
                    const float n = kSigma * rng.n(), m = kSigma * rng.n();
                    const bool history = t > 0;
                    const float b = blendAt(t);
                    // the top pixel: at the step its footprint is { the face's texel (nearest), its own }
                    float stored = top;
                    if (t == kStep) {
                        const unsigned word[4] = { wFace, wTop, 0u, 0u };
                        const bool valid[4] = { true, true, false, false };
                        const float dist2[4] = { 0.1f, 0.4f, 0.6f, 0.9f };
                        const int i = form2A ? 0 : roughHistoryPick(word, valid, dist2, 0, wTop, nb[0], nb[1], nb[2]);
                        picked[form2A] = i;
                        stored = i == 0 ? face : top;
                    }
                    const float lobeNow = f(nb[1]) + float(t) * kDL + n;
                    const float delta = roughLobeDelta(lobeNow, f(nb[1]) + float(t - 1) * kDL + n,
                                                       roughLobeCarryGate(history, true, byte, byte));
                    top = roughLobeMean(history ? roughLobeCarried(stored, delta) : 0.0f, lobeNow, b);
                    // the face's own pixel: its own history, every frame (after the top read last frame's)
                    const float lobeFace = f(na[1]) + float(t) * kDL + m;
                    face = roughLobeMean(history ? roughLobeCarried(face, roughLobeDelta(lobeFace, lobeFace - kDL, true))
                                                 : 0.0f, lobeFace, b);
                    if (t >= kStep) {
                        const double e = double(top) - double(f(nb[1]) + float(t) * kDL);
                        s1[form2A][t - kStep] += e;
                        s2[form2A][t - kStep] += e * e;
                    }
                }
            }
        const double faceErr = std::fabs(double(f(na[1])) - double(f(nb[1])));
        std::printf("facing step: the face's code %u, the top's %u (one byte %u): the pick at the step %d (2A's form %d); "
                    "f(Na) - f(Nb) %.4f\n", wFace >> 8u, wTop >> 8u, byte, picked[0], picked[1], faceErr);
        check(picked[0] == 1 && picked[1] == 0, "(g) the pick reads the own texel; 2A's form the nearest (the face's)");
        for (int n : { 0, 1, 3, 10 }) {
            const double decay = std::pow(1.0 - kAlpha, double(n + 1));
            double m[2], se[2];
            for (int s = 0; s < 2; ++s) {
                m[s] = s1[s][n] / kW;
                se[s] = std::sqrt(std::fmax(s2[s][n] / kW - m[s] * m[s], 0.0) / kW);
            }
            const double bound = 3.0 * se[0] + 1e-6;
            std::printf("  %2d frames past the step: stage 3 E err %+.6f (3 SE %.6f) | 2A's form %+.6f (closed form %+.6f)\n",
                        n, m[0], bound, m[1], -decay * faceErr);
            char what[200];
            std::snprintf(what, sizeof what, "(g) %d frames past a facing step: the mean's expectation is f( now ) within 3 SE", n);
            check(std::fabs(m[0]) <= bound, what);
            std::snprintf(what, sizeof what, "(g) %d frames past the step: NEGATIVE CONTROL - 2A's form errs by its closed form "
                          "(1 - a)^n |f(Na) - f(Nb)| within 3 SE, past the bound", n);
            check(std::fabs(m[1] + decay * faceErr) <= 3.0 * se[1] + 1e-6 && std::fabs(m[1]) > bound, what);
        }
    }

    // (h) THE REST: for every word (256 bytes x 256 facing codes, this pixel's normal the code's own decode) a nearest texel
    // that is the own surface IS the pick, whatever the other three hold (own-surface words nearer included: the nearest is
    // never passed over); a footprint with no own-surface texel is the RESTART (-1); the pick is the nearest or a VALID own
    // texel, never another (a texel off the eye's layer is never valid). CONTROL: a valid own texel beside a foreign nearest
    // is picked.
    {
        Pcg rng(77u);
        bool nearestKept = true, noneNearest = true, onlyValid = true, control = true;
        for (unsigned b = 0u; b < 256u; ++b)
            for (unsigned c = 0u; c < 256u; ++c) {
                const RoughFacing nf = roughFacingOf(c);
                const unsigned wNow = roughWord(b, c, b);
                const int nearest = int(rng.u() * 4.0f) & 3;
                unsigned word[4];
                bool valid[4];
                float dist2[4];
                for (int i = 0; i < 4; ++i) {
                    if (rng.u() < 0.5f) {
                        word[i] = wNow;
                    } else {
                        const unsigned other = b ^ (1u + (unsigned(rng.u() * 255.0f) & 0xFEu));
                        word[i] = roughWord(other, c, other);
                    }
                    valid[i] = rng.u() < 0.7f;
                    dist2[i] = rng.u();
                }
                // the nearest own: the pick is the nearest
                unsigned wn[4] = { word[0], word[1], word[2], word[3] };
                wn[nearest] = wNow;
                nearestKept = nearestKept && roughHistoryPick(wn, valid, dist2, nearest, wNow, nf.x, nf.y, nf.z) == nearest;
                // no own texel (every byte another): the nearest
                unsigned wf[4];
                for (int i = 0; i < 4; ++i)
                    wf[i] = roughWord(b ^ 0x80u, c, b ^ 0x80u);
                noneNearest = noneNearest && roughHistoryPick(wf, valid, dist2, nearest, wNow, nf.x, nf.y, nf.z) == -1;
                // any footprint: the nearest, or a valid own texel
                const int k = roughHistoryPick(word, valid, dist2, nearest, wNow, nf.x, nf.y, nf.z);
                onlyValid = onlyValid && k >= -1 && k < 4 &&
                            (k == -1 || (k == nearest && roughOwnSurface(word[k], wNow, nf.x, nf.y, nf.z)) ||
                             (valid[k] && roughOwnSurface(word[k], wNow, nf.x, nf.y, nf.z)));
                // CONTROL: a foreign nearest, one valid own texel
                unsigned wc[4] = { roughWord(b ^ 0x80u, c, b ^ 0x80u), roughWord(b ^ 0x80u, c, b ^ 0x80u), roughWord(b ^ 0x80u, c, b ^ 0x80u),
                                   roughWord(b ^ 0x80u, c, b ^ 0x80u) };
                const int own = (nearest + 1 + int(rng.u() * 3.0f) % 3) & 3;
                wc[own] = wNow;
                const bool vc[4] = { true, true, true, true };
                control = control && roughHistoryPick(wc, vc, dist2, nearest, wNow, nf.x, nf.y, nf.z) == own;
            }
        check(nearestKept, "(h) every word: the nearest texel the own surface -> the pick IS the nearest (2A bit for bit)");
        check(noneNearest, "(h) every word: no own-surface texel in the footprint -> THE RESTART (-1)");
        {
            const float lobe = 0.4567f;
            check(bits(roughLobeMean(0.0f, lobe, blendAt(0))) == bits(lobe),
                  "(h) the restart: the count 0, the first frame whole - the mean IS this frame's lobe (no other surface's)");
        }
        check(onlyValid, "(h) the pick is the own nearest, a valid own-surface texel or the restart - never another texel "
                         "(per eye: never off the layer)");
        check(control, "(h) CONTROL: a valid own-surface texel beside a foreign nearest is picked");
    }

    // (i) THE CODE: the worst decode error over the sphere (a Fibonacci lattice of 1,000,000 directions) under the
    // threshold's 20 degrees; a normal 1e-3 off the history's always matches; an axis normal with +-1e-3 of noise keeps its
    // facing; a 90-degree pair (a top against its side) never matches
    {
        constexpr int kN = 1000000;
        const double golden = 3.14159265358979323846 * (3.0 - std::sqrt(5.0));
        const double thresholdDeg = std::acos(double(kRoughFacingCos)) * 180.0 / 3.14159265358979323846;
        double worstDeg = 0.0;
        bool nearAlways = true;
        Pcg rng(91u);
        for (int i = 0; i < kN; ++i) {
            const double z = 1.0 - (2.0 * i + 1.0) / kN, r = std::sqrt(std::fmax(1.0 - z * z, 0.0)), ph = golden * i;
            const float nx = float(r * std::cos(ph)), ny = float(r * std::sin(ph)), nz = float(z);
            const RoughFacing d = roughFacingOf(roughFacingCode(nx, ny, nz));
            const double c = std::fmin(std::fmax(double(d.x) * nx + double(d.y) * ny + double(d.z) * nz, -1.0), 1.0);
            worstDeg = std::fmax(worstDeg, std::acos(c) * 180.0 / 3.14159265358979323846);
            // a history 1e-3 away (its code may differ): it matches
            float hx = nx + 1e-3f * rng.n(), hy = ny + 1e-3f * rng.n(), hz = nz + 1e-3f * rng.n();
            const float l = std::sqrt(hx * hx + hy * hy + hz * hz);
            hx /= l; hy /= l; hz /= l;
            nearAlways = nearAlways && roughOwnSurface(roughWord(9u, roughFacingCode(hx, hy, hz), 9u),
                                                       roughWord(9u, roughFacingCode(nx, ny, nz), 9u), nx, ny, nz);
        }
        std::printf("facing code: the worst decode error %.3f degrees over %d directions (the threshold %.3f; the named "
                    "limit: surfaces under %.1f degrees apart may read as one)\n", worstDeg, kN, thresholdDeg,
                    worstDeg + thresholdDeg);
        check(worstDeg < thresholdDeg, "(i) the code's worst decode error over the sphere is under the 20-degree threshold");
        check(nearAlways, "(i) a history normal 1e-3 off this pixel's always matches (its code equal or decoded within it)");
        const float ax[6][3] = { { 1, 0, 0 }, { -1, 0, 0 }, { 0, 1, 0 }, { 0, -1, 0 }, { 0, 0, 1 }, { 0, 0, -1 } };
        bool axisKeeps = true, rightNever = true;
        for (int a = 0; a < 6; ++a)
            for (int k = 0; k < 64; ++k) {
                float v[3] = { ax[a][0] + 1e-3f * (rng.u() * 2.0f - 1.0f), ax[a][1] + 1e-3f * (rng.u() * 2.0f - 1.0f),
                               ax[a][2] + 1e-3f * (rng.u() * 2.0f - 1.0f) };
                const float l = std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
                v[0] /= l; v[1] /= l; v[2] /= l;
                const unsigned wAxis = roughWord(40u, roughFacingCode(ax[a][0], ax[a][1], ax[a][2]), 40u);
                const unsigned wNoisy = roughWord(40u, roughFacingCode(v[0], v[1], v[2]), 40u);
                axisKeeps = axisKeeps && roughOwnSurface(wNoisy, wAxis, ax[a][0], ax[a][1], ax[a][2]) &&
                            roughOwnSurface(wAxis, wNoisy, v[0], v[1], v[2]);
                for (int o = 0; o < 6; ++o) {
                    if (ax[a][0] * ax[o][0] + ax[a][1] * ax[o][1] + ax[a][2] * ax[o][2] != 0.0f)
                        continue;   // (the four axes at 90 degrees)
                    rightNever = rightNever && !roughOwnSurface(wNoisy, roughWord(40u, roughFacingCode(ax[o][0], ax[o][1], ax[o][2]), 40u),
                                                                ax[o][0], ax[o][1], ax[o][2]);
                }
            }
        check(axisKeeps, "(i) an axis normal with +-1e-3 of noise keeps its facing (both ways)");
        check(rightNever, "(i) a 90-degree pair (a top against its side) never matches");
    }

    std::printf("%s\n", gFail ? "engine.rough_lobe_transport: FAILED" : "engine.rough_lobe_transport: PASSED");
    return gFail ? 1 : 0;
}
