// gi.card_face_index (GT1-CARDINDEX, the lead's ruling 2026-12-01) - THE INDEXED CARD PICK IS THE FULL SCAN's, BIT FOR BIT.
// jahCardPick (irisgl rayquery/include/jah_rq_card.glsl) reads only the face buckets of the hit's instance whose cone can
// pass the facing floor (irisgl engine/src/CardFaceIndex.h: the index, its cone bound and its proof), and breaks a tie of
// facings by the LOWEST card index. THE LAW: over generated instances (axis-aligned boxes, rotated boxes split into many
// cards, random axes, any partition into buckets, mirror pairs whose facings tie bit for bit across buckets) and hits
// (random normals, a card's own axis, normals whose facing with a card sits within float steps of 0.05), with every other
// test of the pick (captured, inside the card, the depth window) a random verdict per card and hit, the indexed scan's card
// equals the full scan's (the first card in index order with the largest facing over 0.05) on EVERY hit. Both scans are
// written here in the shader's order with its float arithmetic; the index is the engine's own builder.
// THE CONTROLS (each must read above zero): buckets skipped by their cone, ties resolved across buckets to the lower index,
// hits with a passing facing within 1e-4 of the floor.
#include "irisgl/engine/src/CardFaceIndex.h"

#include <cmath>
#include <cstdio>
#include <random>

using jahshaka::engine::detail::CardFaceIndex;
using jahshaka::engine::detail::buildCardFaceIndex;
using jahshaka::engine::detail::kCardFaceBuckets;

namespace {

struct Card {
    float a[3];
    unsigned char bucket;
    bool captured;
};

float dot3(const float *a, const float *n) { return a[0] * n[0] + a[1] * n[1] + a[2] * n[2]; }

/// jah_rq_card.glsl's jahCardBucket (SurfaceCache's bucketOf).
unsigned char bucketOf(const float *n) {
    const float ax = std::fabs(n[0]), ay = std::fabs(n[1]), az = std::fabs(n[2]);
    const unsigned axis = (ax >= ay && ax >= az) ? 0u : (ay >= az ? 1u : 2u);
    return static_cast<unsigned char>(2u * axis + (n[axis] < 0.0f ? 1u : 0u));
}

void normalise(float *v) {
    const float l = std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
    v[0] /= l; v[1] /= l; v[2] /= l;
}

/// THE FULL SCAN, as jahCardPick read before the index: index order, strict >.
int fullScan(const std::vector<Card> &cards, const float *n, const std::vector<char> &pass) {
    int best = -1;
    float bestFacing = 0.05f;
    for (unsigned i = 0; i < cards.size(); ++i) {
        if (!cards[i].captured) continue;
        const float facing = dot3(cards[i].a, n);
        if (facing <= bestFacing) continue;
        if (!pass[i]) continue;
        best = int(i);
        bestFacing = facing;
    }
    return best;
}

struct Counts {
    long long skipped = 0, crossTies = 0, edges = 0;
};

/// THE INDEXED SCAN, as jahCardPick reads now: the buckets in order, a bucket only past its cone, the tie to the lower index.
int indexedScan(const std::vector<Card> &cards, const CardFaceIndex &fx, const float *n, const std::vector<char> &pass,
                Counts &counts) {
    int best = -1;
    float bestFacing = 0.05f;
    for (unsigned b = 0; b < kCardFaceBuckets; ++b) {
        const float *cone = fx.cone[b].data();
        if (!(dot3(cone, n) > cone[3])) {
            if (fx.count[b]) ++counts.skipped;
            continue;
        }
        for (unsigned k = 0; k < fx.count[b]; ++k) {
            const unsigned i = fx.order[fx.first[b] + k];
            if (!cards[i].captured) continue;
            const float facing = dot3(cards[i].a, n);
            if (facing < bestFacing || (facing == bestFacing && !(best >= 0 && int(i) < best))) continue;
            if (!pass[i]) continue;
            if (best >= 0 && facing == bestFacing) ++counts.crossTies;
            best = int(i);
            bestFacing = facing;
        }
    }
    return best;
}

}   // namespace

int main() {
    std::mt19937 rng(0x6a1c4d5u);
    std::uniform_real_distribution<float> u01(0.0f, 1.0f), u11(-1.0f, 1.0f);
    auto randomUnit = [&](float *v) {
        do { v[0] = u11(rng); v[1] = u11(rng); v[2] = u11(rng); } while (v[0] * v[0] + v[1] * v[1] + v[2] * v[2] < 0.01f);
        normalise(v);
    };
    const float box[6][3] = { { 1, 0, 0 }, { -1, 0, 0 }, { 0, 1, 0 }, { 0, -1, 0 }, { 0, 0, 1 }, { 0, 0, -1 } };
    const unsigned kInstances = 6000u, kHits = 96u;
    long long hits = 0, fails = 0;
    Counts counts;
    for (unsigned inst = 0; inst < kInstances; ++inst) {
        const unsigned kind = inst % 5u;
        std::vector<Card> cards;
        auto add = [&](const float *a, unsigned splits) {
            for (unsigned s = 0; s < splits; ++s) {
                Card c{};
                c.a[0] = a[0]; c.a[1] = a[1]; c.a[2] = a[2];
                c.bucket = bucketOf(a);
                c.captured = u01(rng) < 0.9f;
                cards.push_back(c);
            }
        };
        if (kind == 0u || kind == 1u) {
            // a box's six faces, axis-aligned or turned by a random rotation (the axis of a unit quaternion's turn), each
            // face split into 1..4 cards - and in a random face order (the layout's)
            float q[4];
            q[0] = u11(rng); q[1] = u11(rng); q[2] = u11(rng); q[3] = u11(rng);
            const float ql = std::sqrt(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3]);
            for (float &x : q) x /= ql;
            for (unsigned f = 0; f < 6u; ++f) {
                const float *v = box[(f + inst) % 6u];
                float a[3] = { v[0], v[1], v[2] };
                if (kind == 1u) {
                    // v' = v + 2 w x (w x v + s v), w = q.xyz, s = q.w
                    const float w[3] = { q[0], q[1], q[2] }, s = q[3];
                    const float t[3] = { w[1] * v[2] - w[2] * v[1] + s * v[0], w[2] * v[0] - w[0] * v[2] + s * v[1],
                                         w[0] * v[1] - w[1] * v[0] + s * v[2] };
                    a[0] = v[0] + 2.0f * (w[1] * t[2] - w[2] * t[1]);
                    a[1] = v[1] + 2.0f * (w[2] * t[0] - w[0] * t[2]);
                    a[2] = v[2] + 2.0f * (w[0] * t[1] - w[1] * t[0]);
                }
                add(a, 1u + unsigned(u01(rng) * 4.0f) % 4u);
            }
        } else if (kind == 2u) {
            const unsigned m = 1u + unsigned(u01(rng) * 40.0f) % 40u;
            for (unsigned k = 0; k < m; ++k) {
                float a[3];
                randomUnit(a);
                add(a, 1u);
            }
        } else if (kind == 3u) {
            // MIRROR PAIRS: ( p, q, r ) in one bucket and ( q, p, r ) in another, the later-visited bucket's card FIRST in
            // index order - a normal with equal x and y faces both by the same float (a sum's order does not round)
            const unsigned m = 1u + unsigned(u01(rng) * 6.0f) % 6u;
            for (unsigned k = 0; k < m; ++k) {
                float p[3];
                randomUnit(p);
                float a[3] = { std::fabs(p[0]), std::fabs(p[1]), p[2] };
                if (a[0] > a[1]) std::swap(a[0], a[1]);   // ( small, large ): bucket +y or a z bucket
                const float b[3] = { a[1], a[0], a[2] };
                add(a, 1u);
                add(b, 1u);
            }
        } else {
            // ANY PARTITION: random axes in random buckets (the cones of many, and of cancelling, axes)
            const unsigned m = 1u + unsigned(u01(rng) * 24.0f) % 24u;
            for (unsigned k = 0; k < m; ++k) {
                float a[3];
                randomUnit(a);
                add(a, 1u);
                cards.back().bucket = static_cast<unsigned char>(unsigned(u01(rng) * 6.0f) % 6u);
            }
        }
        std::vector<float> axes(cards.size() * 3u);
        std::vector<unsigned char> buckets(cards.size());
        for (size_t i = 0; i < cards.size(); ++i) {
            for (unsigned j = 0; j < 3u; ++j) axes[3u * i + j] = cards[i].a[j];
            buckets[i] = cards[i].bucket;
        }
        CardFaceIndex fx;
        buildCardFaceIndex(axes.data(), buckets.data(), unsigned(cards.size()), fx);

        std::vector<char> pass(cards.size());
        for (unsigned h = 0; h < kHits; ++h) {
            float n[3];
            const unsigned hk = h % 4u;
            const Card &ref = cards[unsigned(u01(rng) * float(cards.size())) % cards.size()];
            if (hk == 0u) {
                randomUnit(n);
            } else if (hk == 1u) {
                n[0] = ref.a[0]; n[1] = ref.a[1]; n[2] = ref.a[2];   // a card's own axis
                normalise(n);
            } else if (hk == 2u) {
                // equal x and y (the mirror pairs' tie), any z
                const float xy = u11(rng), z = u11(rng);
                n[0] = xy; n[1] = xy; n[2] = z;
                if (std::fabs(xy) < 0.05f) n[0] = n[1] = 0.5f;
                normalise(n);
            } else {
                // THE FLOOR's EDGE: a normal whose facing with a card is 0.05 to within float steps
                float p[3];
                randomUnit(p);
                const float a[3] = { ref.a[0], ref.a[1], ref.a[2] };
                const float d = dot3(p, a);
                float t[3] = { p[0] - d * a[0], p[1] - d * a[1], p[2] - d * a[2] };
                if (t[0] * t[0] + t[1] * t[1] + t[2] * t[2] < 1e-6f) { t[0] = a[1]; t[1] = a[2]; t[2] = a[0]; }
                normalise(t);
                const float c = 0.05f + (u01(rng) - 0.5f) * 2e-6f, s = std::sqrt(1.0f - c * c);
                n[0] = c * a[0] + s * t[0]; n[1] = c * a[1] + s * t[1]; n[2] = c * a[2] + s * t[2];
                normalise(n);
            }
            for (size_t i = 0; i < cards.size(); ++i) pass[i] = u01(rng) < 0.7f;
            const int want = fullScan(cards, n, pass);
            const int got = indexedScan(cards, fx, n, pass, counts);
            ++hits;
            if (want >= 0) {
                const float f = dot3(cards[unsigned(want)].a, n);
                if (f > 0.05f && f <= 0.0501f) ++counts.edges;
            }
            if (got != want) {
                if (fails < 8)
                    std::printf("FAIL: instance %u (kind %u, %zu cards) hit %u n (%.9g, %.9g, %.9g): the indexed pick %d, "
                                "the full scan %d\n", inst, kind, cards.size(), h, n[0], n[1], n[2], got, want);
                ++fails;
            }
        }
    }
    std::printf("%lld hits over %u instances: %lld differ; controls: %lld buckets skipped, %lld cross-bucket ties to the "
                "lower index, %lld picks within 1e-4 of the floor\n",
                hits, kInstances, fails, counts.skipped, counts.crossTies, counts.edges);
    if (counts.skipped <= 0 || counts.crossTies <= 0 || counts.edges <= 0) {
        std::printf("FAIL: a control read zero\n");
        ++fails;
    }
    std::printf("gi.card_face_index: %s\n", fails ? "FAIL" : "PASS");
    return fails ? 1 : 0;
}
