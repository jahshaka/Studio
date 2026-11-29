// engine.compute_key_live — THE COMPUTE KEY ON WHAT THE COMPILER SEES, LIVE (SHADER-SYSTEM-1 stage 7.7; it folds the
// signed engine.compute_parse_once and engine.ibl_pipeline_shared). A sky's convolution CLONES the IBL specular job per
// mip of its output cube (fork CompositorPassIblSpecular::setupComputeShaders: IblSpecular/Integrate/<id>/mipN); the mips
// differ in properties the template never reads (their thread-group counts, sized from the uav's mip:
// HlmsComputeJob::_calculateNumThreadGroupsBasedOnSetting), so their code is one. The parse is keyed on what the template
// READ (the fork's read set) and the driver pipeline is shared by program (the Vulkan render system's share).
// THE SCRIPT: one engine, COLD (no shader cache: a cache's records would serve the parse this row counts); scene A (an
// atmosphere sky) in a SYNCHRONOUS offscreen view - every compute permutation built in the frame, on the main thread -
// until its environment has landed; then scene B, the same sky, in a second synchronous view, until B has landed. The
// fork's dispatch hook reads, at each IBL mip's dispatch, the group counts its bound PSO carries.
// THE LAWS:
//  (1) ONE PARSE PER CODE: the IBL template's records filed during A (a record is filed by a parse whose key was new)
//      equal its distinct programs. RED with the properties term back to every property: one per mip (8).
//  (2) EACH MIP DISPATCHES ITS OWN COUNTS (the lead's condition, 2026-11-29): at every IBL mip's dispatch the bound PSO's
//      group counts are that job's own (as sized from its uav's mip). The IBL clones size their own dispatch (BUGS-6:
//      setInformHlmsOfTextureSize(false), the fork's HlmsCompute::dispatch writes the job's counts into its entry before
//      the hook), so no shared parse can reach them; the counts a PERMUTATION carries (a job told its sizes) are held
//      by engine.compute_record_hit's law (15), shown red once with the counts forced to the record's.
//  (3) THE SHARE: B's frames create 0 driver compute pipelines and parse 0 templates (B's clones are other jobs of the
//      same code). RED with the share off.
//  CONTROLS (the zero-pass rule): A parsed the IBL template (records >= 1), created driver compute pipelines (> 0) and
//      dispatched at least two IBL mips with at least two distinct counts - else (1)-(3) prove nothing.
#include "jahshaka/engine/Engine.h"
#include "jahshaka/engine/Published.h"
#include "jahshaka/engine/Shaders.h"
#include "jahshaka/engine/Sky.h"
#include "../support/enginetesthelpers.h"

#include <OgreHlmsCompute.h>
#include <OgreHlmsComputeJob.h>
#include <OgreHlmsManager.h>
#include <OgreRoot.h>

#include <array>
#include <cstdio>
#include <map>
#include <set>
#include <string>
#include <utility>

using namespace jahshaka::engine;

static int failures = 0;
#define CHECK(cond, ...) do { if (cond) { std::printf("ok:   "); std::printf(__VA_ARGS__); std::printf("\n"); } \
    else { std::printf("FAIL: "); std::printf(__VA_ARGS__); std::printf("\n"); ++failures; } std::fflush(stdout); } while (0)

/// The hang guard of a scene's wait (never a bar).
static constexpr int kFrameCap = 3000;
static const std::string kIbl = "IblSpecular/Integrate/";

/// (2) Every IBL mip dispatch: its bound PSO's counts, and the job's own.
struct Dispatch { std::array<Ogre::uint32, 3> pso, own; };
static Ogre::HlmsCompute *gHc = nullptr;
static std::map<std::string, Dispatch> gIblDispatches;
static void (*gChained)(const Ogre::HlmsComputeJob *) = nullptr;
static void dispatchHook(const Ogre::HlmsComputeJob *job)
{
    if (gChained) gChained(job);
    if (job->getNameStr().compare(0, kIbl.size(), kIbl) != 0) return;
    const Ogre::HlmsComputePso *pso = gHc->getJahBoundPso(job);
    if (!pso) return;
    const Ogre::uint32 *own = job->getNumThreadGroups();
    gIblDispatches[job->getNameStr()] = { { { pso->mNumThreadGroups[0], pso->mNumThreadGroups[1], pso->mNumThreadGroups[2] } },
                                          { { own[0], own[1], own[2] } } };
}

static Scene *skyScene(Engine *e, const char *name)
{
    View *v = e->createOffscreenView(name, 64, 64, Colour(0, 0, 0), OffscreenContract::Live);
    Scene *s = v ? e->createScene(name) : nullptr;
    if (!s) return nullptr;
    v->setAsyncShaders(false);
    v->setScene(s);
    v->setCamera(enginetest::testCameraDescLookAt(Vec3(0.0f, 1.6f, 3.0f), Vec3(0.0f, 1.6f, 0.0f)));
    SkyDesc sky;
    sky.mode = SkyMode::Atmosphere;
    return s->setSky(sky) ? s : nullptr;
}

static bool landed(Engine *e, Scene *s)
{
    return !s->published().environmentPending && s->published().skyAmbientShValid && e->published().shaders.pending == 0u;
}

/// The IBL template's records: their input keys and their distinct program keys.
static void iblRecords(std::set<std::pair<Ogre::uint64, Ogre::uint64>> &inputs,
                       std::set<std::pair<Ogre::uint64, Ogre::uint64>> &programs)
{
    Ogre::vector<Ogre::HlmsCompute::JahCodeRecordPtr>::type recs;
    gHc->getJahRecords(recs);
    inputs.clear();
    programs.clear();
    for (const auto &r : recs) {
        if (r->name.compare(0, kIbl.size(), kIbl) != 0) continue;
        inputs.insert({ r->inputKey[0], r->inputKey[1] });
        programs.insert({ r->programKey[0], r->programKey[1] });
    }
}

struct Run { int frames = 0; bool landed = false; unsigned long long parsed = 0, driverPsos = 0; };

static Run runScene(Engine *e, Scene *s)
{
    const AsyncShaderStats before = e->published().shaders;
    Run r;
    for (; r.frames < kFrameCap && !landed(e, s); ++r.frames) enginetest::frames(e, 1);
    const AsyncShaderStats after = e->published().shaders;
    r.landed = landed(e, s);
    r.parsed = after.computeParsedInFrame - before.computeParsedInFrame;
    r.driverPsos = after.computePsos - before.computePsos;
    return r;
}

int main()
{
    std::printf("== engine.compute_key_live: one parse per code, each mip its own counts, one driver pipeline per program\n");
    EngineConfig cfg = enginetest::testEngineConfig("test-compute-key-live-ogre.log", enginetest::EngineOverrides().shaderCacheOff());
    std::string err;
    auto engine = Engine::create(cfg, err);
    CHECK(engine != nullptr, "engine created (%s)", err.c_str());
    if (!engine) return 1;
    Engine *e = engine.get();

    // ---- scene A ----
    Scene *a = skyScene(e, "compute-key-a");
    CHECK(a != nullptr, "scene A: an atmosphere sky (%s)", e->lastError().c_str());
    if (!a) return 1;
    // The compute Hlms exists once the first view does; the hook goes on before any frame.
    gHc = Ogre::Root::getSingleton().getHlmsManager()->getComputeHlms();
    CHECK(gHc != nullptr, "the compute Hlms");
    if (!gHc) return 1;
    gChained = Ogre::HlmsCompute::msJahDispatchHook;
    Ogre::HlmsCompute::msJahDispatchHook = &dispatchHook;
    std::set<std::pair<Ogre::uint64, Ogre::uint64>> inputs0, programs0, inputsA, programsA;
    iblRecords(inputs0, programs0);
    const Run ra = runScene(e, a);
    iblRecords(inputsA, programsA);
    const size_t recordsA = inputsA.size() - inputs0.size();
    std::printf("    scene A: landed %d after %d frames; parsed %llu, driver compute pipelines %llu; IBL records filed %zu, "
                "IBL programs %zu; IBL mips dispatched %zu\n", ra.landed ? 1 : 0, ra.frames, ra.parsed, ra.driverPsos,
                recordsA, programsA.size(), gIblDispatches.size());
    CHECK(ra.landed, "scene A's environment landed within %d frames", kFrameCap);

    std::set<std::array<Ogre::uint32, 3>> distinctCounts;
    size_t own = 0;
    for (const auto &d : gIblDispatches) {
        distinctCounts.insert(d.second.own);
        if (d.second.pso == d.second.own) ++own;
        else std::printf("    %s dispatched %ux%ux%u, its own counts %ux%ux%u\n", d.first.c_str(), d.second.pso[0],
                         d.second.pso[1], d.second.pso[2], d.second.own[0], d.second.own[1], d.second.own[2]);
    }
    CHECK(recordsA >= 1u && ra.driverPsos > 0u && gIblDispatches.size() >= 2u && distinctCounts.size() >= 2u,
          "CONTROL: A parsed the IBL template (%zu records), created %llu driver compute pipeline(s) and dispatched %zu IBL "
          "mips with %zu distinct counts (each above its floor)", recordsA, ra.driverPsos, gIblDispatches.size(),
          distinctCounts.size());
    CHECK(recordsA == programsA.size(),
          "(1) one parse per code: the IBL template's records filed in A (%zu) equal its distinct programs (%zu)", recordsA,
          programsA.size());
    CHECK(own == gIblDispatches.size(), "(2) each IBL mip's dispatch carries its own group counts (%zu of %zu)", own,
          gIblDispatches.size());

    // ---- scene B ----
    Scene *b = skyScene(e, "compute-key-b");
    CHECK(b != nullptr, "scene B: the same sky (%s)", e->lastError().c_str());
    if (!b) return 1;
    const Run rb = runScene(e, b);
    std::printf("    scene B: landed %d after %d frames; parsed %llu, driver compute pipelines %llu\n", rb.landed ? 1 : 0,
                rb.frames, rb.parsed, rb.driverPsos);
    CHECK(rb.landed, "scene B's environment landed within %d frames", kFrameCap);
    CHECK(rb.driverPsos == 0u && rb.parsed == 0u,
          "(3) the share: B's frames created %llu driver compute pipeline(s) and parsed %llu template(s) (bar 0, 0)",
          rb.driverPsos, rb.parsed);

    Ogre::HlmsCompute::msJahDispatchHook = gChained;
    enginetest::poseRegistry().erase(a);
    enginetest::poseRegistry().erase(b);
    if (failures) std::printf("engine.compute_key_live: FAIL (%d)\n", failures);
    else std::printf("engine.compute_key_live: PASS\n");
    return failures ? 1 : 0;
}
