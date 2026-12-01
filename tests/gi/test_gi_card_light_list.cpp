// gi.card_light_list (GT1-LAMPS; OPEN_REDS 1.15, the lead's ruling (a) 2026-12-01) - A CARD'S LIGHTS ARE A FUNCTION OF
// THE CARD, NEVER OF ITS BATCH.
// The relight sums, for each relit card, the lights of its OWN list (irisgl engine/src/CardLightList.h, the engine's own
// buildFrame, read here as OgreSurfaceCache.cpp's relight calls it): of the frame's lights (every light reaching ANY card
// relit that frame, in THE ORDER) the ones reaching the card's box, its kCardLights largest shares, a tie to the lower
// index, summed in THE ORDER; its lamp table the first 48 point and spot lamps of them by the same rank. The batch's list
// it replaced (the first 64 of THE ORDER reaching any card of the batch) moved a card's lamps with its companions and the
// scale world never came to rest (REDS-C4).
// THE LAW: over generated worlds (point, spot, area and directional lights in a dense district and a sparse field, a
// third of them exact TWINS - the same position, kind and peak, so their shares tie bit for bit - and cards from
// 0.2 m to 40 m across, any axis), each card relit in random batches of 16 (eight shuffles a world), the list the frame
// hands the GPU for the card - its slots read back through the frame's records - and its lamp table name the SAME lights
// in the SAME order in every batch, and equal the ORACLE's: the card's own top kCardLights (256) of every light in the world reaching
// it by (share descending, world index ascending), in world order (the table: the first 48 point and spot lamps of that
// rank, in world order).
// THE CONTROLS (each must read above zero): cards past kCardLights lights (the cap dropped some), cards past the
// table's 48, cards whose last kept and first dropped shares TIE (the index broke it), batches whose frame list held
// over kCardLights lights (where a frame-wide cut would drop lights), kept area lights, kept directional lights.
#include "irisgl/engine/src/CardLightList.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <numeric>
#include <random>
#include <vector>

namespace cl = jahshaka::engine::cardlights;

namespace {

constexpr unsigned kTable = 48u;   // SurfaceCache.h kCardLampTable

struct WorldLight {
    cl::Light l;
    float range = 0.0f;
};
struct Box {
    float lo[3], hi[3];
};

/// SceneLightList::reaches' range cull: a directional light reaches everything; a ranged one reaches a box its range
/// sphere meets (the box's closest point to it within its range).
bool reaches(const WorldLight &w, const Box &b) {
    if (w.l.kind == cl::Kind::Directional) return true;
    float d2 = 0.0f;
    for (int k = 0; k < 3; ++k) {
        const float c = std::min(std::max(w.l.pos[k], b.lo[k]), b.hi[k]);
        d2 += (c - w.l.pos[k]) * (c - w.l.pos[k]);
    }
    return std::sqrt(d2) <= w.range;
}

/// THE ORACLE: the card's own pick over the whole world, in world indices.
void oracle(const std::vector<WorldLight> &world, const cl::CardAt &card, const Box &box, std::vector<unsigned> &list,
            std::vector<unsigned> &table, bool &tieAtCut) {
    std::vector<std::pair<float, unsigned>> c;
    for (unsigned g = 0; g < world.size(); ++g)
        if (reaches(world[g], box)) c.emplace_back(cl::shareAt(world[g].l, card), g);
    std::sort(c.begin(), c.end(), [](const std::pair<float, unsigned> &a, const std::pair<float, unsigned> &b) {
        return a.first != b.first ? a.first > b.first : a.second < b.second;
    });
    tieAtCut = c.size() > cl::kCardLights && c[cl::kCardLights - 1u].first == c[cl::kCardLights].first;
    if (c.size() > cl::kCardLights) c.resize(cl::kCardLights);
    list.clear();
    table.clear();
    for (const auto &e : c) {
        list.push_back(e.second);
        if (world[e.second].l.kind == cl::Kind::PointSpot && table.size() < kTable) table.push_back(e.second);
    }
    std::sort(list.begin(), list.end());
    std::sort(table.begin(), table.end());
}

}   // namespace

int main() {
    std::mt19937 rng(0x1a3b5c7u);
    std::uniform_real_distribution<float> u01(0.0f, 1.0f), u11(-1.0f, 1.0f);
    const unsigned kWorlds = 24u, kCards = 160u, kShuffles = 8u, kBatch = 16u;
    long long compared = 0, fails = 0;
    long long ctlDropped = 0, ctlTableCut = 0, ctlTie = 0, ctlFrameOver = 0, ctlArea = 0, ctlDir = 0;
    for (unsigned wi = 0; wi < kWorlds; ++wi) {
        // ---- THE WORLD: a dense district (a 60 m square, 2-8 m between lamps) and a sparse 400 m field
        std::vector<WorldLight> world;
        const unsigned dirs = wi % 3u;   // 0, 1 or 2 directional lights
        for (unsigned k = 0; k < dirs; ++k) {
            WorldLight w;
            w.l.kind = cl::Kind::Directional;
            w.l.peak = 1.0f + 4.0f * u01(rng);
            world.push_back(w);
        }
        const unsigned lamps = 150u + unsigned(u01(rng) * 250.0f);
        for (unsigned k = 0; k < lamps; ++k) {
            WorldLight w;
            const float r = u01(rng);
            w.l.kind = r < 0.12f ? cl::Kind::Area : cl::Kind::PointSpot;
            const bool district = u01(rng) < 0.6f;
            const float span = district ? 30.0f : 200.0f;
            w.l.pos[0] = span * u11(rng);
            w.l.pos[1] = 0.5f + 6.0f * u01(rng);
            w.l.pos[2] = span * u11(rng);
            // (a few peaks from a small set: equal shares at equal distances)
            w.l.peak = u01(rng) < 0.3f ? float(1u + unsigned(u01(rng) * 3.0f)) : 0.1f + 20.0f * u01(rng);
            w.l.area = w.l.kind == cl::Kind::Area ? 0.05f + 2.0f * u01(rng) : 0.0f;
            w.range = district ? 10.0f + 40.0f * u01(rng) : 5.0f + 30.0f * u01(rng);
            world.push_back(w);
            if (u01(rng) < 0.33f) world.push_back(w);   // AN EXACT TWIN: its share ties bit for bit
        }
        // (THE ORDER is any order a function of the lights alone; the world's index is it here, shuffled once)
        std::shuffle(world.begin(), world.end(), rng);
        // ---- THE CARDS
        std::vector<cl::CardAt> cards(kCards);
        std::vector<Box> boxes(kCards);
        for (unsigned i = 0; i < kCards; ++i) {
            cl::CardAt &c = cards[i];
            const float span = u01(rng) < 0.6f ? 35.0f : 220.0f;
            c.centre[0] = span * u11(rng);
            c.centre[1] = 3.0f * u01(rng);
            c.centre[2] = span * u11(rng);
            float l2;
            do {
                c.axis[0] = u11(rng); c.axis[1] = u11(rng); c.axis[2] = u11(rng);
                l2 = c.axis[0] * c.axis[0] + c.axis[1] * c.axis[1] + c.axis[2] * c.axis[2];
            } while (l2 < 0.01f || l2 > 1.0f);
            if (u01(rng) < 0.3f) {   // an axis-aligned card (the cards' usual frame)
                const int a = int(u01(rng) * 3.0f) % 3;
                c.axis[0] = c.axis[1] = c.axis[2] = 0.0f;
                c.axis[a] = u01(rng) < 0.5f ? -1.0f : 1.0f;
            } else {
                const float l = std::sqrt(l2);
                for (int k = 0; k < 3; ++k) c.axis[k] /= l;
            }
            const float half = u01(rng) < 0.25f ? 5.0f + 15.0f * u01(rng) : 0.1f + 2.0f * u01(rng);
            for (int k = 0; k < 3; ++k) {
                boxes[i].lo[k] = c.centre[k] - half;
                boxes[i].hi[k] = c.centre[k] + half;
            }
        }
        // ---- THE ORACLE per card
        std::vector<std::vector<unsigned>> wantList(kCards), wantTable(kCards);
        for (unsigned i = 0; i < kCards; ++i) {
            bool tie = false;
            oracle(world, cards[i], boxes[i], wantList[i], wantTable[i], tie);
            ctlTie += tie ? 1 : 0;
        }
        // ---- THE BATCHES: the engine's frame over each batch's frame list
        std::vector<unsigned> order(kCards);
        std::iota(order.begin(), order.end(), 0u);
        for (unsigned sh = 0; sh < kShuffles; ++sh) {
            std::shuffle(order.begin(), order.end(), rng);
            for (unsigned b0 = 0; b0 < kCards; b0 += kBatch) {
                const unsigned n = std::min(kBatch, kCards - b0);
                // the frame's list: every world light reaching ANY card of the batch, in THE ORDER (select, no budget)
                std::vector<unsigned> frameIdx;
                for (unsigned g = 0; g < world.size(); ++g)
                    for (unsigned j = 0; j < n; ++j)
                        if (reaches(world[g], boxes[order[b0 + j]])) {
                            frameIdx.push_back(g);
                            break;
                        }
                ctlFrameOver += frameIdx.size() > cl::kCardLights ? 1 : 0;
                std::vector<cl::Light> frameLights;
                for (unsigned g : frameIdx) frameLights.push_back(world[g].l);
                std::vector<cl::CardAt> batch;
                for (unsigned j = 0; j < n; ++j) batch.push_back(cards[order[b0 + j]]);
                std::vector<cl::Card> picks;
                cl::Frame frame;
                cl::buildFrame(frameLights, batch,
                               [&](size_t j, unsigned li) { return reaches(world[frameIdx[li]], boxes[order[b0 + j]]); },
                               kTable, picks, frame);
                for (unsigned j = 0; j < n; ++j) {
                    const unsigned ci = order[b0 + j];
                    // the GPU's list: its slots through the frame's records, to the end mark
                    std::vector<unsigned> gotList, gotTable;
                    for (unsigned k = 0; k < cl::kCardLights; ++k) {
                        const std::uint16_t s = frame.lists[size_t(j) * cl::kCardLights + k];
                        if (s == cl::kListEnd) break;
                        gotList.push_back(s < frame.slotLight.size() ? frameIdx[frame.slotLight[s]] : ~0u);
                    }
                    for (unsigned li : picks[j].table) gotTable.push_back(frameIdx[li]);
                    ++compared;
                    if (gotList != wantList[ci] || gotTable != wantTable[ci]) {
                        if (fails < 5)
                            std::printf("DIFFER: world %u shuffle %u card %u: list %zu vs %zu lights, table %zu vs %zu\n",
                                        wi, sh, ci, gotList.size(), wantList[ci].size(), gotTable.size(),
                                        wantTable[ci].size());
                        ++fails;
                    }
                    if (sh == 0u) {
                        ctlDropped += picks[j].dropped ? 1 : 0;
                        ctlTableCut += picks[j].pointSpot > kTable ? 1 : 0;
                        ctlArea += picks[j].area ? 1 : 0;
                        for (unsigned li : picks[j].list)
                            if (frameLights[li].kind == cl::Kind::Directional) { ++ctlDir; break; }
                    }
                }
            }
        }
    }
    std::printf("THE LAW: %lld card lists compared over %u worlds x %u shuffles, %lld differ from the card's own "
                "(0 is the law)\n",
                compared, kWorlds, kShuffles, fails);
    std::printf("THE CONTROLS (each > 0): past %u %lld, past the table %lld, tie at the cut %lld, frame lists over %u "
                "%lld, area kept %lld, directional kept %lld\n",
                cl::kCardLights, ctlDropped, ctlTableCut, ctlTie, cl::kCardLights, ctlFrameOver, ctlArea, ctlDir);
    const bool controls = ctlDropped > 0 && ctlTableCut > 0 && ctlTie > 0 && ctlFrameOver > 0 && ctlArea > 0 &&
                          ctlDir > 0;
    if (!controls) std::printf("A CONTROL READ 0: the generator no longer reaches what the law guards\n");
    std::fflush(stdout);
    const bool ok = fails == 0 && compared > 0 && controls;
    std::printf("gi.card_light_list: %s\n", ok ? "PASS" : "FAIL");
    return ok ? 0 : 1;
}
