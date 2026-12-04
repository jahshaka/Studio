// engine.ray_predicate — THE ONE RAY PREDICATE, as a pure function (NO-RAY-CUT-1 stages 2 and 5; irisgl/engine/src/
// RayPredicate.h). No device, no Ogre. There is no rays-off route (CODING_RULES § 1), so whether the engine traces is the
// DEVICE's answer alone - no switch, no project row, no process latch is an input - and that answer is EVERY fact the
// ray tier needs (stage 5: the facts RayQueryTier::open once refused itself, after the view was made):
//   a device holding every fact        -> traces, no reason, not refused;
//   the headless NULL render system    -> does not trace, "headless", NOT refused (it renders nothing: the API dump and
//                                         the CPU rows run there);
//   a rendering device failing ONE fact -> does not trace, REFUSED with the one start-up sentence NAMING THAT FACT - one
//                                         case per fact (the Vulkan render system, API 1.2, VK_KHR_ray_query, the
//                                         acceleration-structure entry points, the compute subgroup operations, frames
//                                         in flight within the rings, the history storage formats); the first fact
//                                         failed names the refusal;
//   the test door (JAHSHAKA_RAY_DENY)  -> denyRayFact takes the named fact as not held, and names no other.
#include <cstdio>
#include <cstring>
#include <string>
#include "RayPredicate.h"

using namespace jahshaka::engine::detail;
static int gFail = 0;
static void check(bool ok, const std::string &what)
{
    std::printf("%s: %s\n", ok ? "ok" : "FAIL", what.c_str());
    if (!ok) ++gFail;
}

static RayDeviceFacts allHeld()
{
    RayDeviceFacts f;
    for (bool &h : f.held) h = true;
    return f;
}

int main()
{
    const RayDeviceFacts every = allHeld();
    const RayQueryAnswer rays = rayQueryAnswer(false, every);
    std::printf("every fact held: {%d, '%s', %d}\n", int(rays.available), rays.why, int(rays.refused));
    check(rays.available && rays.why[0] == '\0' && !rays.refused,
          "a device holding every fact traces: no reason, not refused");
    const RayQueryAnswer headless = rayQueryAnswer(true, RayDeviceFacts{});
    const RayQueryAnswer headlessAsked = rayQueryAnswer(true, every);
    check(!headless.available && std::strcmp(headless.why, kRayQueryHeadless) == 0 && !headless.refused &&
              !headlessAsked.available && std::strcmp(headlessAsked.why, kRayQueryHeadless) == 0 &&
              !headlessAsked.refused,
          "the headless NULL engine never traces and is never refused (its why: \"headless\", whatever a device said)");

    // ONE CASE PER FACT: every fact held but this one -> refused, with this fact's sentence (and no other's)
    for (unsigned i = 0; i < kRayFactCount; ++i) {
        RayDeviceFacts f = every;
        f.held[i] = false;
        const RayQueryAnswer a = rayQueryAnswer(false, f);
        std::printf("  without '%s': {%d, '%s', %d}\n", kRayFacts[i].name, int(a.available), a.why, int(a.refused));
        check(!a.available && a.refused && a.why == kRayFacts[i].sentence,
              std::string("a rendering device without '") + kRayFacts[i].name +
                  "' is REFUSED with that fact's sentence");
    }
    // THE FIRST FACT FAILED NAMES THE REFUSAL (a device that measured nothing is refused for the Vulkan render system)
    const RayQueryAnswer none = rayQueryAnswer(false, RayDeviceFacts{});
    check(!none.available && none.refused && none.why == kRayFacts[unsigned(RayFact::Vulkan)].sentence,
          "a device holding no fact is refused for the first one (the Vulkan render system)");
    RayDeviceFacts lastTwo = every;
    lastTwo.held[unsigned(RayFact::SubgroupOps)] = false;
    lastTwo.held[unsigned(RayFact::StorageFormats)] = false;
    check(rayQueryAnswer(false, lastTwo).why == kRayFacts[unsigned(RayFact::SubgroupOps)].sentence,
          "of two facts failed, the earlier in the order names the refusal (subgroup-ops before storage-formats)");

    // THE SENTENCES: each one sentence, distinct, naming Vulkan ray query (the user's one line) and its own fact
    bool distinct = true, named = true;
    for (unsigned i = 0; i < kRayFactCount; ++i) {
        named = named && std::strlen(kRayFacts[i].sentence) > 80 && std::strstr(kRayFacts[i].sentence, "ray query");
        for (unsigned j = 0; j < i; ++j)
            distinct = distinct && std::strcmp(kRayFacts[i].sentence, kRayFacts[j].sentence) != 0 &&
                       std::strcmp(kRayFacts[i].name, kRayFacts[j].name) != 0;
    }
    check(named && distinct, "every fact's sentence names Vulkan ray query, and no two facts share a name or a sentence");

    // THE TEST DOOR's PURE HALF: the named fact denied, no other; an unknown name denies nothing
    for (unsigned i = 0; i < kRayFactCount; ++i) {
        RayDeviceFacts f = every;
        const bool named = denyRayFact(f, kRayFacts[i].name);
        unsigned heldCount = 0;
        for (bool h : f.held) heldCount += h ? 1u : 0u;
        check(named && !f.held[i] && heldCount == kRayFactCount - 1u,
              std::string("JAHSHAKA_RAY_DENY=") + kRayFacts[i].name + " denies that fact alone");
    }
    RayDeviceFacts unknown = every;
    check(!denyRayFact(unknown, "no-such-fact") && !denyRayFact(unknown, nullptr) &&
              !denyRayFact(unknown, kRayDenyTierOpen) && rayQueryAnswer(false, unknown).available,
          "a deny naming no fact denies nothing - nor does the door's tier name, \"tier-open\" (the tier's own open, "
          "engine.ray_tier_latch's), which leaves the predicate whole (THE CONTROL: the door is not a blanket refusal)");

    if (gFail) std::printf("\nengine.ray_predicate: FAILED (%d)\n", gFail);
    else       std::printf("\nengine.ray_predicate: PASSED\n");
    return gFail ? 1 : 0;
}
