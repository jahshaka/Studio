// engine.bindless_nonuniform (PHOTON-S1 a) - A NON-UNIFORM INDEX INTO ONE UNSIZED, PARTIALLY BOUND, VARIABLE-COUNT BINDING
// OF TEXTURE ARRAYS READS THE ARRAY IT NAMES: the read the scene texture table (PHOTON-S1 b) will make of Ogre's pools.
// THE JOB (Engine::bindlessLaw, rq_bindless_law.comp through the ONE bindless read, jah_bindless.glsl: PHOTON-S1 ruling
// 1): K = 5 R32_SFLOAT texture arrays (4 x 4 texels, 3 slices), array k cleared to a distinct code (a finite normal float,
// held bit for bit) in every texel of every slice; ONE binding of sampled images, unsized in the shader,
// allocated K + 1 long and written K long (its last entry never written); 256 lanes, lane i reads array (i mod 5) at a
// texel and a slice of its own through nonuniformEXT - the index differs between neighbouring lanes of every subgroup.
// THE LAWS: (1) the device REPORTS the four descriptor-indexing bits the read needs and the fork ENABLED exactly those
// (update-after-bind off; Engine::deviceInfo); (2) EVERY lane returns its array's EXACT code (a code is data, not a
// sample: exact); (0) under the validation layer (its presence proved, JAH_EXPECT_VALIDATION) and no "Validation Error"
// and no "Validation Warning" in the run (the row's FAIL_REGULAR_EXPRESSION): the layer checks every bit the job uses
// against the enabled features, and every set it allocates (a variable-count set without its count warns: red once in
// spikes/photon-s1a/red-once/engine.bindless_nonuniform.warning.txt, DescriptorPoolPlan::create's proof allocation).
// RED ONCE (spikes/photon-s1a/red-once/engine.bindless_nonuniform.txt): the index taken from the subgroup's first lane
// (subgroupBroadcastFirst) - every lane reads its subgroup leader's array and 4 of 5 lanes return a wrong code.
// The fewest frames: 2 (the ray tier opens in a frame).
#include "jahshaka/engine/Engine.h"
#include "../../irisgl/tests/support/enginetesthelpers.h"
#include "../../irisgl/tests/support/validationproof.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

using namespace jahshaka::engine;

static int failures = 0;
#define CHECK(cond, ...) do { if (cond) { std::printf("ok:   "); std::printf(__VA_ARGS__); std::printf("\n"); } \
    else { std::printf("FAIL: "); std::printf(__VA_ARGS__); std::printf("\n"); ++failures; } std::fflush(stdout); } while (0)

static int finish()
{
    if (failures) std::printf("engine.bindless_nonuniform: FAILED (%d)\n", failures);
    else std::printf("engine.bindless_nonuniform: PASSED\n");
    std::fflush(stdout);
    return failures ? 1 : 0;
}

int main()
{
    std::printf("== engine.bindless_nonuniform: texture arrays read through one bindless binding by a non-uniform index\n");
    std::fflush(stdout);
    std::string err;
    auto engine = Engine::create(enginetest::testEngineConfig("test-engine-bindless-nonuniform-ogre.log"), err);
    if (!engine) { std::printf("FAIL: engine create: %s\n", err.c_str()); ++failures; return finish(); }
    Engine *e = engine.get();
    View *view = e->createOffscreenView("bindless", 64u, 64u, Colour(0, 0, 0), OffscreenContract::Live);
    CHECK(view != nullptr, "an offscreen view makes the device (%s)", e->lastError().c_str());
    if (!view) return finish();
    CHECK(enginetest::validationProof(*e), "(0) the validation layer is live on the device");
    Scene *scene = e->createScene("bindless");
    view->setScene(scene);
    enginetest::frames(e, 2);   // (the ray tier opens in a frame)

    // ---- (1) THE DEVICE's BITS -------------------------------------------------------------------------------------
    const DeviceInfo dev = e->deviceInfo();
    const DescriptorIndexingBits &rep = dev.indexingReported, &on = dev.indexingEnabled;
    std::printf("  device: %s, driver %s (%s)\n", dev.deviceName.c_str(), dev.driverVersion.c_str(), dev.vendor.c_str());
    std::printf("  reported: runtimeDescriptorArray %d, sampledImageNonUniformIndexing %d, partiallyBound %d, "
                "variableDescriptorCount %d, sampledImageUpdateAfterBind %d\n",
                rep.runtimeDescriptorArray, rep.sampledImageNonUniformIndexing, rep.partiallyBound,
                rep.variableDescriptorCount, rep.sampledImageUpdateAfterBind);
    std::printf("  enabled:  runtimeDescriptorArray %d, sampledImageNonUniformIndexing %d, partiallyBound %d, "
                "variableDescriptorCount %d, sampledImageUpdateAfterBind %d\n",
                on.runtimeDescriptorArray, on.sampledImageNonUniformIndexing, on.partiallyBound,
                on.variableDescriptorCount, on.sampledImageUpdateAfterBind);
    CHECK(rep.runtimeDescriptorArray && rep.sampledImageNonUniformIndexing && rep.partiallyBound &&
              rep.variableDescriptorCount,
          "(1) the driver reports the four bits the bindless read needs");
    CHECK(on.runtimeDescriptorArray && on.sampledImageNonUniformIndexing && on.partiallyBound &&
              on.variableDescriptorCount && !on.sampledImageUpdateAfterBind,
          "(1) the device enabled exactly those four (update-after-bind off)");
    CHECK(e->rayQueryAvailable(), "(1) the device holds every ray fact, descriptor-indexing among them (%s)",
          e->rayQueryWhy().c_str());

    // ---- (2) THE READ ----------------------------------------------------------------------------------------------
    constexpr unsigned kArrays = 5u, kLanes = 256u;
    // distinct finite normal floats (an R32_SFLOAT texel holds each bit for bit: a clear and a texelFetch convert nothing)
    const std::vector<float> codes = { 0.5f, 1.25f, -3.0f, 1024.75f, 6.103515625e-5f };
    const auto bitsOf = [](float f) { uint32_t u; std::memcpy(&u, &f, sizeof u); return u; };
    std::vector<float> got;
    if (!e->bindlessLaw(codes, kLanes, got) || got.size() != kLanes) {
        std::printf("FAIL: (2) bindlessLaw: %s\n", e->takeLastError().c_str());
        ++failures;
        return finish();
    }
    unsigned wrong = 0, first = kLanes;
    for (unsigned i = 0; i < kLanes; ++i)
        if (bitsOf(got[i]) != bitsOf(codes[i % kArrays])) {
            ++wrong;
            if (first == kLanes) first = i;
        }
    if (first < kLanes)
        std::printf("  first wrong lane %u: read %.9g (0x%08x), its array %u holds %.9g (0x%08x)\n", first, double(got[first]),
                    bitsOf(got[first]), first % kArrays, double(codes[first % kArrays]), bitsOf(codes[first % kArrays]));
    CHECK(wrong == 0u, "(2) every one of %u lanes over %u arrays returns its array's exact code (%u wrong)", kLanes,
          kArrays, wrong);
    engine.reset();
    return finish();
}
