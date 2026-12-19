// engine.texture_table — THE SCENE TEXTURE TABLE's LOGICAL IDS, as a pure structure (PHOTON-S1 b;
// irisgl/engine/src/TextureTable.h says the laws). No device, no Ogre: a pool is a fake whose slices follow Ogre's own
// rule (TextureGpuManager::_reserveSlotForTexture: a released slice first, else the next unused one).
// LAWS: (1) two textures of one pool answer ONE id, each with its own slice; another pool another id. (2) a destroyed
// pool's id is NOT handed to a new pool while a frame in flight can read it (frames in flight = 3: freed at F, held at
// F, F+1, F+2, across the counter's wrap too). (3) a new pool after the hold reuses it, THE SMALLEST free id (two freed,
// both holds passed: the smaller is taken, then the larger). (4) a set bound of 2 with 3 pools: the third is past the
// bound and counted. (4') IN THE SET = WRITTEN IN THE LAST BUILT SET and alive (PHOTON-S1 c): a pool created after the
// build reads false (a new id past the built count, and a reused id the build left unwritten), an id the build did not
// write (no view) reads false, a destroyed pool reads false; the next build that writes them reads true. (5) the
// generation moves on a create and a destroy only. (6) a held array's residency move (PHOTON-S1 d): dropped, it leaves
// the set at once; either way the generation moves; an unknown array moves nothing.
// THE CONTROLS: distinct live pools never share an id; the reused id is the freed one (not a constant answer); the
// built ids read true (inSet is not a constant false).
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
    {
        // THE SMALLEST: ids 1 and 3 freed (3 first, so a scan by free order or from the top answers 3), both holds passed
        TextureTableIds t(kInFlight);
        FakePool p0, p1, p2, p3, p4, n0, n1;
        t.poolCreated(&p0, 1u);
        const uint32_t i1 = t.poolCreated(&p1, 1u);
        t.poolCreated(&p2, 1u);
        const uint32_t i3 = t.poolCreated(&p3, 1u);
        t.poolCreated(&p4, 1u);
        t.poolDestroyed(&p3, 2u);
        t.poolDestroyed(&p1, 3u);
        const uint32_t first = t.poolCreated(&n0, 10u), second = t.poolCreated(&n1, 10u);
        check(first == i1 && i1 < i3, "two ids free past their holds: a new pool takes the SMALLER (1, not 3)");
        check(second == i3, "...and the next new pool the other freed id (3), not a new one");
    }
    // 4. THE SET's BOUND
    {
        TextureTableIds t(kInFlight);
        FakePool a, b, c;
        t.setSetBound(2u);
        const uint32_t ia = t.poolCreated(&a, 1u), ib = t.poolCreated(&b, 1u), ic = t.poolCreated(&c, 1u);
        check(t.inBound(ia) && t.inBound(ib), "a bound of 2: the first two pools are within it");
        check(!t.inBound(ic), "a bound of 2: the third pool is past it");
        check(t.outOfSetCount() == 1u && t.liveCount() == 3u, "the out-of-set count is 1 of 3 live pools");
        t.poolDestroyed(&c, 2u);
        check(t.outOfSetCount() == 0u, "the out-of-set pool destroyed: the count falls to 0");
    }
    // 4'. IN THE SET = WRITTEN IN THE SET THE READER BINDS
    {
        TextureTableIds t(kInFlight);
        FakePool a, b, c, d, e;
        t.setSetBound(16u);
        const uint32_t ia = t.poolCreated(&a, 1u), ib = t.poolCreated(&b, 1u), ic = t.poolCreated(&c, 1u);
        check(!t.inSet(ia), "no set built yet: a pool within the bound is NOT in the set");
        t.setBuilt({ia, ib});   // the backend built the set: c's master had no view, its entry unwritten
        check(t.inSet(ia) && t.inSet(ib), "the built set wrote a and b: both in the set (control)");
        check(!t.inSet(ic) && t.inBound(ic), "c within the bound but left unwritten (no view): NOT in the set");
        const uint32_t id = t.poolCreated(&d, 2u);
        check(!t.inSet(id) && t.inBound(id), "a pool created AFTER the build (a new id within the bound): NOT in the set");
        t.poolDestroyed(&b, 2u);
        check(!t.inSet(ib), "a destroyed pool: NOT in the set, though the built set wrote it");
        const uint32_t ie = t.poolCreated(&e, 5u);   // b's id, its hold passed - reused after the build
        check(ie == ib && !t.inSet(ie), "a pool created after the build on a REUSED id: NOT in the set");
        t.setBuilt({ia, ic, id, ie});
        check(t.inSet(ic) && t.inSet(id) && t.inSet(ie), "the next build wrote them: in the set");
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
    // 6. A RESIDENCY MOVE (PHOTON-S1 d): a held array's images dropped leave the set at once and move the generation (the
    // next build rewrites it); re-made, the generation moves again; an array the table does not hold changes nothing
    {
        TextureTableIds t(kInFlight);
        FakePool a, b;
        t.setSetBound(16u);
        const uint32_t ia = t.poolCreated(&a, 1u), ib = t.poolCreated(&b, 1u);
        t.setBuilt({ia, ib});
        const uint64_t g0 = t.generation();
        t.residencyMoved(&a, false);
        const uint64_t g1 = t.generation();
        check(!t.inSet(ia) && g1 != g0, "a held array's images dropped: NOT in the set, and the generation moved");
        check(t.inSet(ib), "...the other array stays in the set (control)");
        t.residencyMoved(&a, true);
        const uint64_t g2 = t.generation();
        check(g2 != g1 && !t.inSet(ia), "re-made: the generation moves (the next build writes its new view)");
        t.residencyMoved(reinterpret_cast<const void *>(0x20), false);
        check(t.generation() == g2, "an array the table does not hold: the generation stays");
        t.setBuilt({ia, ib});
        check(t.inSet(ia) && t.idOf(&a) == ia, "the next build wrote it: in the set, its id unchanged");
    }
    if (gFail) std::printf("engine.texture_table: FAILED (%d)\n", gFail);
    else std::printf("engine.texture_table: PASSED\n");
    return gFail ? 1 : 0;
}
