// engine.texture_table — THE SCENE TEXTURE TABLE's LOGICAL IDS, as a pure structure (PHOTON-S1 b;
// irisgl/engine/src/TextureTable.h says the laws). No device, no Ogre: a pool is a fake whose slices follow Ogre's own
// rule (TextureGpuManager::_reserveSlotForTexture: a released slice first, else the next unused one).
// LAWS: (1) two textures of one pool answer ONE id, each with its own slice; another pool another id. (2) a destroyed
// pool's id is NOT handed to a new pool while a frame in flight can read it (frames in flight = 3: freed at F, held at
// F, F+1, F+2, across the counter's wrap too). (3) a new pool after the hold reuses it (the smallest). (4) a set bound
// of 2 with 3 pools: the third is out of the set and counted. (5) the generation moves on a create and a destroy only.
// THE CONTROLS: distinct live pools never share an id; the reused id is the freed one (not a constant answer).
#include <cstdint>
#include <cstdio>
#include <vector>

#include "TextureTable.h"

using jahshaka::engine::detail::kNoTextureArray;
using jahshaka::engine::detail::TextureRef;
using jahshaka::engine::detail::TextureTableIds;

static int gFail = 0;
static void check(bool ok, const char *what) { std::printf("%s: %s\n", ok ? "ok" : "FAIL", what); if (!ok) ++gFail; }

namespace {
/// A pool as Ogre slices it: a released slice first, else the next unused one (OgreTextureGpuManager.cpp).
struct FakePool {
    uint32_t usedMemory = 0u;
    std::vector<uint32_t> availableSlots;
    uint32_t reserve() {
        if (!availableSlots.empty()) { const uint32_t s = availableSlots.back(); availableSlots.pop_back(); return s; }
        return usedMemory++;
    }
};
constexpr uint32_t kInFlight = 3u;
}   // namespace

int main()
{
    // 1. ONE ID A POOL, OGRE's SLICES
    {
        TextureTableIds t(kInFlight);
        FakePool a, b;
        const uint32_t ia = t.poolCreated(&a, 1u);
        const uint32_t ib = t.poolCreated(&b, 1u);
        const uint32_t s0 = a.reserve(), s1 = a.reserve(), sb = b.reserve();
        const TextureRef r0 = t.refOf(&a, s0), r1 = t.refOf(&a, s1), rb = t.refOf(&b, sb);
        check(r0.arrayId == ia && r1.arrayId == ia, "two textures of one pool answer the pool's one id");
        check(r0.slice == 0u && r1.slice == 1u, "each answers its own slice, Ogre's (0 and 1)");
        check(rb.arrayId == ib && ib != ia, "a second pool answers another id (control)");
        check(t.refOf(reinterpret_cast<const void *>(0x10), 4u).arrayId == kNoTextureArray,
              "a pool the table does not hold answers no array");
        check(t.poolCreated(&a, 2u) == ia, "a pool created twice keeps its id");
        check(t.poolAt(ia) == &a && t.poolAt(ib) == &b, "each id names its pool");
    }
    // 2-3. THE HOLD AND THE REUSE
    {
        TextureTableIds t(kInFlight);
        FakePool a, b, c, d, e;
        const uint32_t ia = t.poolCreated(&a, 5u);
        t.poolCreated(&b, 5u);
        t.poolDestroyed(&a, 10u);
        check(t.idOf(&a) == kNoTextureArray && t.poolAt(ia) == nullptr, "a destroyed pool's id is freed");
        const uint32_t ic = t.poolCreated(&c, 10u);
        check(ic != ia, "freed at F = 10: not reused at frame 10");
        const uint32_t id = t.poolCreated(&d, 12u);
        check(id != ia && id != ic, "freed at F = 10: not reused at frame 12 (F + frames in flight - 1)");
        const uint32_t ie = t.poolCreated(&e, 13u);
        check(ie == ia, "freed at F = 10: reused at frame 13 (F + frames in flight), the freed id itself");
        std::printf("    ids: a %u, c %u, d %u, e %u\n", ia, ic, id, ie);
    }
    {
        TextureTableIds t(kInFlight);
        FakePool a, b, c, d;
        t.poolCreated(&a, 0xFFFFFFF0u);
        const uint32_t ib = t.poolCreated(&b, 0xFFFFFFF0u);
        t.poolCreated(&c, 0xFFFFFFF0u);
        t.poolDestroyed(&b, 0xFFFFFFFEu);
        check(t.poolCreated(&d, 0u) != ib, "across the counter's wrap: freed at 2^32 - 2, held at frame 0");
        t.poolDestroyed(&d, 0u);
        FakePool f;
        check(t.poolCreated(&f, 1u) == ib, "across the counter's wrap: reused at frame 1, the smallest free id");
    }
    // 4. THE SET's BOUND
    {
        TextureTableIds t(kInFlight);
        FakePool a, b, c;
        t.setSetBound(2u);
        const uint32_t ia = t.poolCreated(&a, 1u), ib = t.poolCreated(&b, 1u), ic = t.poolCreated(&c, 1u);
        check(t.inSet(ia) && t.inSet(ib), "a bound of 2: the first two pools are in the set");
        check(!t.inSet(ic), "a bound of 2: the third pool is out of the set");
        check(t.outOfSetCount() == 1u && t.liveCount() == 3u, "the out-of-set count is 1 of 3 live pools");
        t.poolDestroyed(&c, 2u);
        check(t.outOfSetCount() == 0u, "the out-of-set pool destroyed: the count falls to 0");
    }
    // 5. THE GENERATION
    {
        TextureTableIds t(kInFlight);
        FakePool a;
        const uint64_t g0 = t.generation();
        t.poolCreated(&a, 1u);
        const uint64_t g1 = t.generation();
        t.poolCreated(&a, 1u);
        const uint64_t g2 = t.generation();
        t.poolDestroyed(reinterpret_cast<const void *>(0x10), 1u);
        const uint64_t g3 = t.generation();
        t.poolDestroyed(&a, 2u);
        check(g1 != g0 && t.generation() != g3, "the generation moves on a create and a destroy");
        check(g2 == g1 && g3 == g2, "...and not on a pool created again or an unknown pool destroyed");
    }
    if (gFail) std::printf("engine.texture_table: FAILED (%d)\n", gFail);
    else std::printf("engine.texture_table: PASSED\n");
    return gFail ? 1 : 0;
}
