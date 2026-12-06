// rtreflect.slew_law (REDS-C8, the lead's rulings 8' and 19) - THE SHOWN PIXEL's WALK MOVES WHAT IS SHOWN BY AT MOST ONE
// DISPLAYED CODE A FRAME IN EVERY CHANNEL, AND ARRIVES.
//
// THIS ROW RUNS THE SHIPPED TEXT ON THE GPU (Engine::giLaw(GiLaw::Slew): rq_slew_law.comp compiles jah_reflect_walk.glsl's
// jahWalkStep - rq_reflect_walk.comp's step - with the tonemap block at the default grade under a tonemap) and walks it
// frame by frame here, each frame's answer STORED as the rgba16f store keeps it (jahHalfStored: rounded half away from
// zero, the truncating store), against THE DISPLAYED COLOUR: the tonemap pass's colour path (JahToneColour.glsl, the
// fork's FinalToneMapping quad's one text: the ACES AP0/AP1 matrices, the RRT glow and red modifier, the desaturations,
// the film curve) and the exact sRGB encode, PORTED HERE as the law's oracle (displayCodes below, at the default grade).
// THE LAWS, every walk of the grid - GREYS AND COLOURS (a coloured pixel's channels are coupled by the path: the grey
// per channel let a displayed red move two codes, spikes/reds-c8/walk17/NOTES.md):
//   (1) ONE CODE A FRAME: every frame's move of every displayed channel, in exact codes, is at most 1 + kSlack, kSlack =
//       1e-4 (float rounding of the GPU's path against this double port, far under it).
//   (2) ARRIVAL: every walk reaches T as stored (jahHalfStored(T)) within ceil(V / kProgress) + 4 frames, and then
//       stays. V = the segment's displayed WAY: the walk moves along D -> T, so what it must cover is the path's total
//       variation in its largest-moving channel, V = the sum over the segment of max_k |dc_k| (sampled at 512 log-spaced
//       fractions, the walk's own search axis; V >= the end points' largest channel distance - the binding channel can
//       change along the way: a saturated red's green binds early, measured). kProgress, derived: a frame's step aims
//       its largest channel at 1 - the margin = 0.875 codes (the host's walkMarginOf at the default grade: 0.125); the log bisection of its 14 evaluations resolves the
//       fraction to 0.4 % of itself, and the store's rounding toward D gives back at most the margin's 0.118 - so a frame
//       covers at least 0.875 x 0.996 - 0.118 = 0.75 of V; kProgress = 0.65.
//   CONTROL (a pass of small steps is no proof): the largest move over the grid reads at least 0.85 codes (the walk
//   moves near-whole codes, not slivers).
// The grid: E 1 and 2.5; 200 luminances x = E L in log steps from 1e-3 to 30; five tints (grey, warm, cool, a saturated
// red, a saturated green) times L for D; targets T = D x (1.3, 4, 0.7, 0.25), the tint's white (x 100) and black (0), and
// the next tint at L (a hue change) - 14,000 walks, one dispatch a frame for every walk still walking.
// RED ONCE: the step measured on a GREY curve per channel (jahWalkCodes as each channel's grey: the bound the walk had
// before ruling 19) - spikes/reds-c8/red-once/rtreflect.slew_law.txt.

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
/// THE TONEMAP PASS's COLOUR PATH AND ENCODE at the default grade (JahToneColour.glsl jahToneColour with the block all
/// zeros: no vignette, the identity white balance, saturation and contrast 1, no shadow or highlight gain; the film's
/// slope 0.88, toe 0.3, shoulder 0.26, black clip 0, white clip 0.04), in displayed codes 0..255 per channel. GLSL's
/// `v * mat3( a0 .. a8 )` takes each written row as an output row: out_j = sum_i v_i a[3 j + i].
struct V3 { double r, g, b; };
V3 mul(const V3 &v, const double (&a)[9]) {
    return { v.r * a[0] + v.g * a[1] + v.b * a[2], v.r * a[3] + v.g * a[4] + v.b * a[5], v.r * a[6] + v.g * a[7] + v.b * a[8] };
}
const double kSrgbToAp1[9] = { 0.6131486203, 0.3394883591, 0.0473630206, 0.0702074147, 0.9163424763, 0.0134501090,
                               0.0206231422, 0.1095899890, 0.8697868689 };
const double kAp1ToSrgb[9] = { 1.7050473375, -0.6217891459, -0.0832581917, -0.1302575067, 1.1408060644, -0.0105485577,
                               -0.0240032831, -0.1289688126, 1.1529720957 };
const double kAp1ToAp0[9] = { 0.6954522414, 0.1406786965, 0.1638690622, 0.0447945634, 0.8596711185, 0.0955343182,
                              -0.0055258826, 0.0040252103, 1.0015006723 };
const double kAp0ToAp1[9] = { 1.4514393161, -0.2365107469, -0.2149285693, -0.0765537734, 1.1762296998, -0.0996759264,
                              0.0083161484, -0.0060324498, 0.9977163014 };
const V3 kAp1Luma = { 0.2722287168, 0.6740817658, 0.0536895174 };
double dot(const V3 &a, const V3 &b) { return a.r * b.r + a.g * b.g + a.b * b.b; }
double smoothstep(double e0, double e1, double x) {
    const double t = std::min(std::max((x - e0) / (e1 - e0), 0.0), 1.0);
    return t * t * (3.0 - 2.0 * t);
}
double film1(double w, double slope, double toe, double shoulder, double blackClip, double whiteClip) {
    const double toeScale = 1.0 + blackClip - toe, shoulderScale = 1.0 + whiteClip - shoulder;
    const double inMatch = 0.18, outMatch = 0.18;
    double toeMatch;
    if (toe > 0.8) toeMatch = (1.0 - toe - outMatch) / slope + std::log(inMatch) * 0.4342944819;
    else {
        const double bt = (outMatch + blackClip) / toeScale - 1.0;
        toeMatch = std::log(inMatch) * 0.4342944819 - 0.5 * std::log((1.0 + bt) / (1.0 - bt)) * (toeScale / slope);
    }
    const double straightMatch = (1.0 - toe) / slope - toeMatch;
    const double shoulderMatch = shoulder / slope - straightMatch;
    const double logColor = std::log(std::max(w, 1e-10)) * 0.4342944819;
    const double straightColor = slope * (logColor + straightMatch);
    double toeColor = -blackClip + (2.0 * toeScale) / (1.0 + std::exp((-2.0 * slope / toeScale) * (logColor - toeMatch)));
    double shoulderColor = (1.0 + whiteClip) - (2.0 * shoulderScale) /
                           (1.0 + std::exp((2.0 * slope / shoulderScale) * (logColor - shoulderMatch)));
    toeColor = logColor < toeMatch ? toeColor : straightColor;
    shoulderColor = logColor > shoulderMatch ? shoulderColor : straightColor;
    double t = std::min(std::max((logColor - toeMatch) / (shoulderMatch - toeMatch), 0.0), 1.0);
    t = shoulderMatch < toeMatch ? 1.0 - t : t;
    t = (3.0 - 2.0 * t) * t * t;
    return toeColor + (shoulderColor - toeColor) * t;
}
V3 filmToneMap(const V3 &colorAp1) {
    V3 c0 = mul(colorAp1, kAp1ToAp0);
    const double mi = std::min(std::min(c0.r, c0.g), c0.b), ma = std::max(std::max(c0.r, c0.g), c0.b);
    const double saturation = (std::max(ma, 1e-10) - std::max(mi, 1e-10)) / std::max(ma, 1e-2);
    const double chroma = std::sqrt(std::max(c0.b * (c0.b - c0.g) + c0.g * (c0.g - c0.r) + c0.r * (c0.r - c0.b), 0.0));
    const double ycIn = (c0.b + c0.g + c0.r + 1.75 * chroma) / 3.0;
    const double x = (saturation - 0.4) / 0.2;
    const double tt = std::max(1.0 - std::fabs(0.5 * x), 0.0);
    const double s = 0.5 * (1.0 + (x > 0 ? 1.0 : (x < 0 ? -1.0 : 0.0)) * (1.0 - tt * tt));
    const double glowGain = 0.05 * s, glowMid = 0.08;
    const double glow = ycIn <= 2.0 / 3.0 * glowMid ? glowGain : (ycIn >= 2.0 * glowMid ? 0.0 : glowGain * (glowMid / ycIn - 0.5));
    c0 = { c0.r * (1.0 + glow), c0.g * (1.0 + glow), c0.b * (1.0 + glow) };
    double hue = 0.0;
    if (!(c0.r == c0.g && c0.g == c0.b)) {
        hue = 57.2957795131 * std::atan2(1.7320508076 * (c0.g - c0.b), 2.0 * c0.r - c0.g - c0.b);
        if (hue < 0.0) hue += 360.0;
    }
    const double centered = hue > 180.0 ? hue - 360.0 : hue;
    double hw = smoothstep(0.0, 1.0, 1.0 - std::fabs(2.0 * centered / 135.0));
    hw *= hw;
    c0.r += hw * saturation * (0.03 - c0.r) * (1.0 - 0.82);
    V3 w = mul(c0, kAp0ToAp1);
    w = { std::max(w.r, 0.0), std::max(w.g, 0.0), std::max(w.b, 0.0) };
    double l = dot(w, kAp1Luma);
    w = { l + (w.r - l) * 0.96, l + (w.g - l) * 0.96, l + (w.b - l) * 0.96 };
    V3 t = { film1(w.r, 0.88, 0.3, 0.26, 0.0, 0.04), film1(w.g, 0.88, 0.3, 0.26, 0.0, 0.04),
             film1(w.b, 0.88, 0.3, 0.26, 0.0, 0.04) };
    l = dot(t, kAp1Luma);
    t = { l + (t.r - l) * 0.93, l + (t.g - l) * 0.93, l + (t.b - l) * 0.93 };
    return { std::max(t.r, 0.0), std::max(t.g, 0.0), std::max(t.b, 0.0) };
}
double encode(double v) {
    v = std::min(std::max(v, 0.0), 1.0);
    return 255.0 * (v <= 0.0031308 ? 12.92 * v : 1.055 * std::pow(v, 1.0 / 2.4) - 0.055);
}
V3 displayCodes(const V3 &x, double E) {
    V3 c = { std::max(x.r, 0.0) * E, std::max(x.g, 0.0) * E, std::max(x.b, 0.0) * E };
    V3 w = mul(c, kSrgbToAp1);   // (the grade at its default is the identity: max( mix( luma, w, 1 ), 0 ), a power of 1)
    w = { std::max(w.r, 0.0), std::max(w.g, 0.0), std::max(w.b, 0.0) };
    w = filmToneMap(w);
    const V3 o = mul(w, kAp1ToSrgb);
    return { encode(std::max(o.r, 0.0)), encode(std::max(o.g, 0.0)), encode(std::max(o.b, 0.0)) };
}
double maxMove(const V3 &a, const V3 &b) {
    return std::max(std::fabs(a.r - b.r), std::max(std::fabs(a.g - b.g), std::fabs(a.b - b.b)));
}
/// THE SEGMENT's DISPLAYED WAY (law (2)): the total variation of the largest-moving channel along D -> T, sampled at the
/// fractions s = 2^( -24 (1 - k / 512) ) (and 0): the walk's own log axis.
double segmentWay(const V3 &d, const V3 &t, double E) {
    V3 prev = displayCodes(d, E);
    double way = 0.0;
    for (int k = 0; k <= 512; ++k) {
        const double s = std::exp2(-24.0 * (1.0 - double(k) / 512.0));
        const V3 x = { d.r + (t.r - d.r) * s, d.g + (t.g - d.g) * s, d.b + (t.b - d.b) * s };
        const V3 c = displayCodes(x, E);
        way += maxMove(c, prev);
        prev = c;
    }
    return way;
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
struct C3 { float r, g, b; };
C3 stored(const C3 &c) { return { halfStored(c.r), halfStored(c.g), halfStored(c.b) }; }
V3 v3(const C3 &c) { return { c.r, c.g, c.b }; }
bool same(const C3 &a, const C3 &b) { return a.r == b.r && a.g == b.g && a.b == b.b; }
struct Walk { float E; C3 d, T, goal; int frames, bound; bool done; };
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
    const C3 tints[5] = { { 1.0f, 1.0f, 1.0f }, { 1.0f, 0.55f, 0.35f }, { 0.35f, 0.55f, 1.0f }, { 1.0f, 0.08f, 0.06f },
                          { 0.1f, 0.9f, 0.15f } };
    const float fs[4] = { 1.3f, 4.0f, 0.7f, 0.25f };
    const double kProgress = 0.65;
    for (float E : Es)
        for (int i = 0; i < 200; ++i) {
            const double x = std::exp(std::log(1e-3) + (std::log(30.0) - std::log(1e-3)) * i / 199.0);
            const float L = float(x / E);
            for (int k = 0; k < 5; ++k) {
                const C3 &tn = tints[k], &next = tints[(k + 1) % 5];
                const C3 d = stored({ L * tn.r, L * tn.g, L * tn.b });
                std::vector<C3> Ts;
                for (float f : fs) Ts.push_back({ d.r * f, d.g * f, d.b * f });
                Ts.push_back({ float(100.0 / E) * tn.r, float(100.0 / E) * tn.g, float(100.0 / E) * tn.b });
                Ts.push_back({ 0.0f, 0.0f, 0.0f });
                Ts.push_back({ L * next.r, L * next.g, L * next.b });
                for (const C3 &T : Ts) {
                    const C3 goal = stored(T);
                    const double way = segmentWay(v3(d), v3(goal), E);
                    walks.push_back({ E, d, T, goal, 0, int(std::ceil(way / kProgress)) + 4, same(d, goal) });
                }
            }
        }
    const double kSlack = 1e-4;
    double worst = 0.0;
    std::string at;
    int fails = 0, frames = 0, stalls = 0;
    std::vector<size_t> live;
    for (size_t k = 0; k < walks.size(); ++k)
        if (!walks[k].done) live.push_back(k);
    const auto ask = [&](const C3 &d, const C3 &T, float E) {
        GiLawQuestion q;
        q.q[0] = d.r; q.q[1] = d.g; q.q[2] = d.b; q.q[3] = E;
        q.u[0] = 0u; q.u[1] = bitsOf(T.r); q.u[2] = bitsOf(T.g); q.u[3] = bitsOf(T.b);
        return q;
    };
    while (!live.empty() && frames < 1200) {
        std::vector<GiLawQuestion> qs(live.size());
        for (size_t j = 0; j < live.size(); ++j) {
            const Walk &w = walks[live[j]];
            qs[j] = ask(w.d, w.T, w.E);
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
            const C3 r = stored({ as[j].a[0], as[j].a[1], as[j].a[2] });   // (what the store keeps)
            const V3 c0 = displayCodes(v3(w.d), w.E), c1 = displayCodes(v3(r), w.E);
            const double move = maxMove(c1, c0);
            if (!(move <= worst)) {
                worst = move;
                char where[260];
                std::snprintf(where, sizeof(where), "E %.1f, from (%.6g %.6g %.6g) codes (%.3f %.3f %.3f) toward (%.6g %.6g %.6g): "
                              "codes (%.3f %.3f %.3f)", w.E, w.d.r, w.d.g, w.d.b, c0.r, c0.g, c0.b, w.T.r, w.T.g, w.T.b,
                              c1.r, c1.g, c1.b);
                at = where;
            }
            if (!(move <= 1.0 + kSlack)) {
                if (fails < 8)
                    std::printf("FAIL: (1) a frame moved a displayed channel %.6f codes: E %.1f, (%.6g %.6g %.6g) -> "
                                "(%.6g %.6g %.6g) toward (%.6g %.6g %.6g)\n", move, w.E, w.d.r, w.d.g, w.d.b, r.r, r.g, r.b,
                                w.T.r, w.T.g, w.T.b);
                ++fails;
            }
            w.d = r;
            ++w.frames;
            if (same(w.d, w.goal)) {
                w.done = true;
                if (w.frames > w.bound) {
                    if (fails < 8)
                        std::printf("FAIL: (2) a walk took %d frames, over its bound %d: E %.1f toward (%.6g %.6g %.6g)\n",
                                    w.frames, w.bound, w.E, w.T.r, w.T.g, w.T.b);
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
            std::printf("FAIL: (2) a walk did not arrive in %d frames: E %.1f toward (%.6g %.6g %.6g)\n", frames, walks[k].E,
                        walks[k].T.r, walks[k].T.g, walks[k].T.b);
        ++stalls;
    }
    // (2) ...and STAYS: one more frame of every arrived walk answers its goal
    {
        std::vector<GiLawQuestion> qs(walks.size());
        for (size_t k = 0; k < walks.size(); ++k) qs[k] = ask(walks[k].goal, walks[k].T, walks[k].E);
        std::vector<GiLawAnswer> as;
        if (!e->giLaw(GiLaw::Slew, qs, as) || as.size() != qs.size()) {
            std::printf("FAIL: giLaw(Slew): %s\n", e->takeLastError().c_str());
            return 1;
        }
        for (size_t k = 0; k < walks.size(); ++k)
            if (!same(stored({ as[k].a[0], as[k].a[1], as[k].a[2] }), walks[k].goal)) {
                if (stalls < 8) std::printf("FAIL: (2) an arrived walk moved on: E %.1f\n", walks[k].E);
                ++stalls;
            }
    }
    std::printf("(1) one code a frame: the largest move %.6f codes (the law: <= 1 + %.0e) at %s\n", worst, kSlack, at.c_str());
    std::printf("(2) arrival: %d walks, %d frames dispatched, %d not arrived or not staying\n", int(walks.size()), frames, stalls);
    std::printf("control: the largest move %.6f codes (bar >= 0.85)\n", worst);
    if (!(worst >= 0.85)) { std::printf("FAIL: the control reads %.6f: the walk moves slivers\n", worst); ++fails; }
    fails += stalls;
    std::printf("rtreflect.slew_law: %s\n", fails ? ("FAILED (" + std::to_string(fails) + ")").c_str() : "PASSED");
    return fails ? 1 : 0;
}
