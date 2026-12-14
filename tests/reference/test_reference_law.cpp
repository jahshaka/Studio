// reference.law_arithmetic (PHOTON-REBUILD S0 a1) - THE REFERENCE LAW JUDGES EACH DEFECT BY ITS OWN TERM, AND PURE NOISE
// NOT AT ALL: tests/support/referencelaw.h on SYNTHETIC pictures (CPU, no engine), where the truth T, the noise and the
// defect are known by construction. 256 x 256; T a ramp in display codes along x (so the half-code floor is the encoding's
// own: tests/support/displaycode.h); every 37th column IMPURE and carrying a 10x error (it must never be judged). The
// reference: two independent halves T (1 + sqrt2 SE_ref g), its mean R and SE_ref T. The engine: two independent takes
// T (1 + b + SE_true g) and its stated SE_est T. Arms (each its own seed; g a standard normal):
//   noise      SE_ref = SE_est = SE_true = 1 %, b = 0                    -> every law passes
//   bias       SE 20 % each, b = 2 % everywhere                            -> BIAS fails, alone (the mean sees 2 % at
//              SE 0.12 %; per pixel 2 % is 0.07 sigma: the outside share moves 0.27 -> 0.277 %, under its 0.331 % bar)
//   structure  codes 20-30, SE 0.1 % each, b = +-2 % on an 8 x 8 checker    -> STRUCTURE fails, alone (the cards'
//              fixed-set aliasing's shape: zero mean, so no bias; every |d| under half a code, 2.77 % of T at code 30)
//   outside    SE_ref = SE_est = 1 % stated, the engine's true noise 3 %    -> OUTSIDE fails, alone (no bias, no structure)
//   key        the noise arm with one byte of the light rows changed        -> REFUSED "stale key", no law number
// plus the key's own rules (same parts = same key; a part missing or out of order = NO key; no stored key = refused).
// `--arm <name>` judges ONE arm as a real comparison would (every law expected to pass): the red-once arms - each defect
// arm FAILS there by its own term (kept in the lead repo's spikes/photon-s0b/red-once/).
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

void check(bool ok, const std::string &what)
{
    std::printf("  %s %s\n", ok ? "ok  " : "FAIL", what.c_str());
    std::fflush(stdout);
    if (!ok) ++g_fail;
}

/// splitmix64 + Box-Muller: the same numbers on every standard library (std::normal_distribution is not specified).
struct Rng {
    uint64_t s;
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
        const double u1 = uniform(), u2 = uniform();
        return std::sqrt(-2.0 * std::log(u1)) * std::cos(6.283185307179586 * u2);
    }
};

struct Arm {
    const char *name;
    double code0, code1;             ///< the truth's ramp along x, display codes
    double seRef, seEst, seTrue;     ///< relative: the reference's SE, the engine's stated SE, the engine's true noise
    double offset, block;            ///< relative bias: everywhere, and +- on an 8 x 8 checker
    bool stale;                      ///< the live scene's key differs by one byte of the light rows
    bool biasOk, outsideOk, structureOk, refused;   ///< what the law must answer
};

const Arm kArms[] = {
    {"noise", 100, 220, 0.01, 0.01, 0.01, 0.0, 0.0, false, true, true, true, false},
    {"bias", 100, 220, 0.20, 0.20, 0.20, 0.02, 0.0, false, false, true, true, false},
    {"structure", 20, 30, 0.001, 0.001, 0.001, 0.0, 0.02, false, true, true, false, false},
    {"outside", 100, 220, 0.01, 0.01, 0.03, 0.0, 0.0, false, true, false, true, false},
    {"key", 100, 220, 0.01, 0.01, 0.01, 0.0, 0.0, true, true, true, true, true},
};

std::vector<RefKeyPart> sceneParts()
{
    std::vector<RefKeyPart> parts;
    for (const std::string &n : referenceKeyParts()) parts.push_back({n, "rows of " + n});
    return parts;
}

RefLawInput build(const Arm &a, uint64_t seed)
{
    const int w = 256, h = 256;
    const size_t N = size_t(w) * h;
    Rng rng{seed};
    RefLawInput in;
    for (RefPlane *p : {&in.ref, &in.refSe, &in.refHalfA, &in.refHalfB, &in.take1, &in.take2, &in.estSe, &in.halfCode}) {
        p->w = w;
        p->h = h;
        p->v.assign(N, 0.0);
    }
    in.pure.assign(N, 1);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const size_t i = size_t(y) * w + x;
            const double T = srgbDecode((a.code0 + (a.code1 - a.code0) * x / double(w - 1)) / 255.0);
            const double ra = T * (1.0 + std::sqrt(2.0) * a.seRef * rng.normal());
            const double rb = T * (1.0 + std::sqrt(2.0) * a.seRef * rng.normal());
            const double b = a.offset + a.block * (((x / 8 + y / 8) & 1) ? 1.0 : -1.0);
            in.refHalfA.v[i] = ra;
            in.refHalfB.v[i] = rb;
            in.ref.v[i] = 0.5 * (ra + rb);
            in.refSe.v[i] = a.seRef * T;
            in.take1.v[i] = T * (1.0 + b + a.seTrue * rng.normal());
            in.take2.v[i] = T * (1.0 + b + a.seTrue * rng.normal());
            in.estSe.v[i] = a.seEst * T;
            in.halfCode.v[i] = 0.5 * oneCodeAt(in.ref.v[i]);
            if (x % 37 == 5) {   // an impure pixel: a 10x error the law must never see
                in.pure[i] = 0;
                in.take1.v[i] = in.take2.v[i] = 10.0 * T;
            }
        }
    std::vector<RefKeyPart> parts = sceneParts();
    in.storedKey = referenceKey(parts);
    if (a.stale) parts[1].bytes[0] ^= 1;
    in.liveKey = referenceKey(parts);
    return in;
}

RefLawResult judgeArm(const Arm &a, uint64_t seed)
{
    const RefLawResult r = judgeAgainstReference(build(a, seed));
    printReferenceLaws(a.name, r);
    if (!r.refused)
        std::printf("arm %s: bias %+.4f %% (bar %.4f), outside %.4f %% (bar %.4f), structure %.4f %% (bar %.4f; C1 %.3g, "
                    "its bound %.3g), %ld pure, %ld pairs\n",
                    a.name, r.bias, r.biasBar, r.outside, r.outsideBar, r.structure, r.structureBar, r.c1, r.c1Bar, r.n,
                    r.pairs);
    std::fflush(stdout);
    return r;
}

void keyRules()
{
    const std::vector<RefKeyPart> parts = sceneParts();
    const std::string k = referenceKey(parts);
    check(k.size() == 64 && referenceKey(parts) == k, "the key is a sha256 (64 hex) and the same parts give the same key");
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
    const RefLawResult r = judgeAgainstReference(in);
    check(r.refused && r.why == "no key", "a take with no stored key is REFUSED (\"" + r.why + "\")");
}

} // namespace

int main(int argc, char **argv)
{
    const char *only = (argc == 3 && std::strcmp(argv[1], "--arm") == 0) ? argv[2] : nullptr;
    int armIndex = 0, ran = 0;
    for (const Arm &a : kArms) {
        const uint64_t seed = uint64_t(++armIndex);
        if (only && std::strcmp(only, a.name) != 0) continue;
        ++ran;
        const RefLawResult r = judgeArm(a, seed);
        if (only) {   // the red-once: this arm judged as a real comparison - every law must pass, nothing refused
            check(!r.refused, std::string("arm ") + a.name + " is judged (" + (r.refused ? r.why : "keyed") + ")");
            check(r.biasOk(), std::string("arm ") + a.name + ": BIAS within its bar");
            check(r.outsideOk(), std::string("arm ") + a.name + ": OUTSIDE within its bar");
            check(r.structureOk(), std::string("arm ") + a.name + ": STRUCTURE within its bar");
            continue;
        }
        if (a.refused) {
            check(r.refused && r.why == "stale key",
                  std::string("arm ") + a.name + ": a stale key REFUSES the comparison (\"" + r.why + "\")");
            continue;
        }
        check(!r.refused, std::string("arm ") + a.name + " is judged");
        check(r.biasOk() == a.biasOk, std::string("arm ") + a.name + ": BIAS " + (a.biasOk ? "passes" : "FAILS"));
        check(r.outsideOk() == a.outsideOk,
              std::string("arm ") + a.name + ": OUTSIDE " + (a.outsideOk ? "passes" : "FAILS"));
        check(r.structureOk() == a.structureOk,
              std::string("arm ") + a.name + ": STRUCTURE " + (a.structureOk ? "passes" : "FAILS"));
    }
    if (only && ran == 0) check(false, std::string("no arm named ") + only);
    if (!only) keyRules();
    if (g_fail) std::printf("reference.law_arithmetic: FAILED (%d)\n", g_fail);
    else std::printf("reference.law_arithmetic: PASSED\n");
    return g_fail ? 1 : 0;
}
