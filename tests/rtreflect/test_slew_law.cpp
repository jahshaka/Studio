// rtreflect.slew_law (REDS-C8, the lead's ruling 8') - THE REFLECTION's CODE-A-FRAME SLEW MOVES WHAT IS SHOWN BY AT MOST
// ONE DISPLAY CODE A FRAME, AND ARRIVES.
//
// THIS ROW RUNS THE SHIPPED TEXT ON THE GPU (Engine::giLaw(GiLaw::Slew): rq_slew_law.comp compiles jah_reflect_rest.glsl's
// refineSlew - the held output's walk, rq_reflect_filter.comp jahShow, and B2's refinement, rq_reflect_temporal.comp - on
// the display tables the reflection's ReflectParams carry, at the default grade under a tonemap) and walks it frame by
// frame here, each frame's answer STORED as the rgba16f store keeps it (jahHalfStored: rounded half away from zero, the
// truncating store), against THE EXACT DISPLAY CODE of a grey (the tonemap pass's grade, PostFx.h filmToneGrey and the
// sRGB encode: OgreRayQuery.cpp displayCodeGrey at the default grade, whose grade terms are the identity).
// THE LAWS, every walk of the grid:
//   (1) ONE CODE A FRAME: every frame's move of the shown value, in exact display codes, is at most 1 + kSlack, kSlack =
//       1e-4: the step ends at a code node (the curve's inverse at a whole code, rounded UP to a float by the host) or one
//       half's unit past one; what is not exact is float rounding - the node over the exposure (one rounding, 2^-24
//       relative) and the exposure times the value (another): 2 x 2^-24 relative in x, times the curve's steepest slope
//       in codes per ln x (under 100 at the default grade: 255 x the film's toe-to-shoulder slope 0.88 x ln-to-log10 0.434
//       x the encode's gain at its foot, ~ 98) = 1.2e-5 codes, under kSlack with its margin.
//   (2) ARRIVAL: every walk reaches T as stored (jahHalfStored(T)) within 2 frames a code of its way plus 4 (a node takes
//       at most two frames: the last half under it, then the half over it - refineSlew's comment), and then stays.
//   CONTROL (a pass of small steps is no proof): the largest move over the grid reads at least 0.99 codes (the walk moves
//   whole codes, not slivers).
// The grid: x = E L in 600 log steps from 1e-3 to 30 (codes ~0..255), exposures E 1 and 2.5,
// targets T = L x (1.03, 1.3, 4, 0.97, 0.7, 0.25), and the walk to the white (x 100) and to black (0) - 9,600 walks, one
// dispatch a frame for every walk still walking.
// RED ONCE: the step sized from the measured density (irisgl 56e44906's jahCodesAlong) restored: 166.8 codes in one frame
// on a long way up (code 2.3 toward the white: its four midpoints measure a way of many codes short), beside its residue
// in the film's shoulder (offline 1.50 codes at code 253.5) - spikes/reds-c8/red-once/rtreflect.slew_law.txt.

#include "jahshaka/engine/Engine.h"
#include "jahshaka/engine/GiCards.h"
#include "jahshaka/engine/PostFx.h"
#include "../support/enginetesthelpers.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

using namespace jahshaka::engine;

namespace {
/// THE DISPLAY CODE OF A GREY at pre-exposed luma x, the default grade (contrast 1, shadows and highlights 0: the
/// identity) under the film curve and the exact sRGB encode.
double displayCode(double x)
{
    const ImageGrade g;
    double v = std::max(filmToneGrey(std::max(x, 0.0), g.filmSlope, g.filmToe, g.filmShoulder, g.filmBlackClip,
                                     g.filmWhiteClip), 0.0);
    v = std::min(v, 1.0);
    return 255.0 * (v <= 0.0031308 ? 12.92 * v : 1.055 * std::pow(v, 1.0 / 2.4) - 0.055);
}
uint32_t bitsOf(float f) { uint32_t b; std::memcpy(&b, &f, 4); return b; }
float floatOf(uint32_t b) { float f; std::memcpy(&f, &b, 4); return f; }
/// WHAT AN RGBA16F STORE OF jahRoundHalf( v ) HOLDS (jah_half_round.glsl jahHalfStored), for v >= 0
float halfStored(float v)
{
    v = std::min(v, 65504.0f);
    const float r = floatOf(bitsOf(v) + 0x1000u);
    return r >= 6.1035156e-5f ? floatOf(bitsOf(r) & 0xFFFFE000u) : std::floor(r * 16777216.0f) / 16777216.0f;
}
struct Walk { float E, d, T, goal; int frames, bound; bool done; };
}   // namespace

int main()
{
    std::string err;
    const auto cfg = enginetest::testEngineConfig("test-slew-law-ogre.log");
    auto engine = Engine::create(cfg, err);
    if (!engine) { std::printf("FAIL: engine create: %s\n", err.c_str()); return 1; }
    Engine *e = engine.get();
    View *view = e->createOffscreenView("slewlaw", 64, 64, Colour(0, 0, 0), OffscreenContract::Live);
    Scene *scene = e->createScene("slewlaw");
    view->setScene(scene);
    // THE ROUTE (R16): the law is one dispatch of its own beside the empty scene's live view (its frame record: {cards})
    enginetest::declareRoutes(view, scene, enginetest::Routes().cards());
    enginetest::frames(e, 2);   // (the ray tier opens in a frame)

    std::vector<Walk> walks;
    const float Es[2] = { 1.0f, 2.5f };
    const float fs[6] = { 1.03f, 1.3f, 4.0f, 0.97f, 0.7f, 0.25f };
    for (float E : Es)
        for (int i = 0; i < 600; ++i) {
            const double x = std::exp(std::log(1e-3) + (std::log(30.0) - std::log(1e-3)) * i / 599.0);
            const float L = float(x / E), d = halfStored(L);
            std::vector<float> Ts(fs, fs + 6);
            for (float &f : Ts) f *= L;
            Ts.push_back(float(100.0 / E));
            Ts.push_back(0.0f);
            for (float T : Ts) {
                const double way = std::fabs(displayCode(double(E) * T) - displayCode(double(E) * d));
                walks.push_back({ E, d, T, halfStored(T), 0, int(2.0 * std::ceil(way)) + 4, d == halfStored(T) });
            }
        }
    const double kSlack = 1e-4;
    double worst = 0.0;
    std::string at;
    int fails = 0, frames = 0, stalls = 0;
    std::vector<size_t> live;
    for (size_t k = 0; k < walks.size(); ++k)
        if (!walks[k].done) live.push_back(k);
    while (!live.empty() && frames < 1200) {
        std::vector<GiLawQuestion> qs(live.size());
        for (size_t j = 0; j < live.size(); ++j) {
            const Walk &w = walks[live[j]];
            qs[j].q[0] = w.d; qs[j].q[1] = w.T; qs[j].q[2] = w.E;
        }
        std::vector<GiLawAnswer> as;
        if (!e->giLaw(GiLaw::Slew, qs, as) || as.size() != qs.size()) {
            std::printf("FAIL: giLaw(Slew): %s\n", e->takeLastError().c_str());
            return 1;
        }
        ++frames;
        std::vector<size_t> next;
        for (size_t j = 0; j < live.size(); ++j) {
            Walk &w = walks[live[j]];
            const float r = halfStored(as[j].a[0]);   // (what the store keeps)
            const double move = std::fabs(displayCode(double(w.E) * r) - displayCode(double(w.E) * w.d));
            if (!(move <= worst)) {
                worst = move;
                char where[200];
                std::snprintf(where, sizeof(where), "E %.1f, from %.9g (code %.4f) toward %.9g (code %.4f): to %.9g (code %.4f)",
                              w.E, w.d, displayCode(double(w.E) * w.d), w.T, displayCode(double(w.E) * w.T), r,
                              displayCode(double(w.E) * r));
                at = where;
            }
            if (!(move <= 1.0 + kSlack)) {
                if (fails < 8)
                    std::printf("FAIL: (1) a frame moved %.6f codes: E %.1f, %.9g -> %.9g toward %.9g\n", move, w.E, w.d, r, w.T);
                ++fails;
            }
            w.d = r;
            ++w.frames;
            if (w.d == w.goal) {
                w.done = true;
                if (w.frames > w.bound) {
                    if (fails < 8)
                        std::printf("FAIL: (2) a walk took %d frames, over its bound %d: E %.1f toward %.9g\n", w.frames,
                                    w.bound, w.E, w.T);
                    ++fails;
                }
            } else {
                next.push_back(live[j]);
            }
        }
        live.swap(next);
    }
    for (size_t k : live) {
        if (stalls < 8)
            std::printf("FAIL: (2) a walk did not arrive in %d frames: E %.1f at %.9g toward %.9g\n", frames, walks[k].E,
                        walks[k].d, walks[k].T);
        ++stalls;
    }
    // (2) ...and STAYS: one more frame of every arrived walk answers its goal
    {
        std::vector<GiLawQuestion> qs(walks.size());
        for (size_t k = 0; k < walks.size(); ++k) {
            qs[k].q[0] = walks[k].goal; qs[k].q[1] = walks[k].T; qs[k].q[2] = walks[k].E;
        }
        std::vector<GiLawAnswer> as;
        if (!e->giLaw(GiLaw::Slew, qs, as) || as.size() != qs.size()) {
            std::printf("FAIL: giLaw(Slew): %s\n", e->takeLastError().c_str());
            return 1;
        }
        for (size_t k = 0; k < walks.size(); ++k)
            if (halfStored(as[k].a[0]) != walks[k].goal) {
                if (stalls < 8) std::printf("FAIL: (2) an arrived walk moved on: E %.1f at %.9g\n", walks[k].E, walks[k].goal);
                ++stalls;
            }
    }
    std::printf("(1) one code a frame: the largest move %.6f codes (the law: <= 1 + %.0e) at %s\n", worst, kSlack, at.c_str());
    std::printf("(2) arrival: %d walks, %d frames dispatched, %d not arrived or not staying\n", int(walks.size()), frames, stalls);
    std::printf("control: the largest move %.6f codes (bar >= 0.99)\n", worst);
    if (!(worst >= 0.99)) { std::printf("FAIL: the control reads %.6f: the walk moves slivers\n", worst); ++fails; }
    fails += stalls;
    std::printf("rtreflect.slew_law: %s\n", fails ? ("FAILED (" + std::to_string(fails) + ")").c_str() : "PASSED");
    return fails ? 1 : 0;
}
