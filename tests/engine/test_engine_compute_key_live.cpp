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
//
// engine.compute_key_lightings (`lightings`; SHADER-REDS-2, OPEN_REDS 0.9 "compute templates RE-PARSED in the frame") - N
// LIGHTINGS OF ONE SIZE ON A SHARED JOB ARE ONE PARSE. The VCT lightings share their compute jobs: the bounce injection is
// ONE global job ("VCT/LightVctBounceInject", PhotonVoxelLighting) and the anisotropic mip steps are pooled clones (by
// their key); each lighting binds ITS OWN textures into them before its dispatch. A cold boot parsed the bounce template 8
// times in its frames (spikes/route-rows-1/ab-gate/RESULT.txt) - a key on the BOUND textures, not on what the template reads.
// THE SCRIPT: one engine, COLD (no shader cache), two scenes of the same shape - a floor, a block and a sun under the VCT
// cascades with a bounce - each in a SYNCHRONOUS offscreen view (every compute permutation built in the frame) for kVctFrames.
// THE LAWS:
//  (1) ONE PARSE PER CODE: the VCT records filed during A (a record is filed by a parse whose key was new) equal their
//      distinct programs;
//  (2) B's LIGHTINGS ARE A's SHAPE: B's frames parse 0 compute templates and file 0 VCT records - its lightings meet the
//      shared jobs with other bound textures only.
//  CONTROLS: A filed VCT records (>= 1) and dispatched the bounce job in at least two lightings (N >= 2 on the one job);
//      B dispatched the bounce job too - else (1)-(2) prove nothing.
//  RED (at 7d45b8776): the job's texture pieces of every earlier binding stayed in its piece map (the fork's
//      HlmsComputeJob::clearAutoProperties cleared a texture's _data_type piece only for uavs), and the pieces are in the
//      key: 21 records for 12 programs. A red prints each split program with the reads and the key's other inputs.
//
// engine.compute_readset_order (`readset`; SHADER-REDS-2, the lead's ruling) - ONE PROGRAM's READ SET IS THE SAME WHATEVER
// THE BUILD ORDER. 7.7's read window ran through C++ reads made only when the program was not built yet (hlms_skeleton,
// hlms_pose), so a parse that found its program built filed it under fewer names. THE SCRIPT: the VCT scene above, then the
// bounce job given a property its template never reads (a new PSO permutation, the same code) while the chained key hook
// salts every key (a lookup no record serves), four more frames. THE LAW: every VCT program's records carry one read set.
// CONTROL: the bounce parsed again under a new key and found its program built.
#include "jahshaka/engine/Engine.h"
#include "jahshaka/engine/GiParams.h"
#include "jahshaka/engine/Materials.h"
#include "jahshaka/engine/Mesh.h"
#include "jahshaka/engine/Published.h"
#include "jahshaka/engine/Shaders.h"
#include "jahshaka/engine/Sky.h"
#include "../support/enginetesthelpers.h"

#include <OgreHlmsCompute.h>
#include <OgreHlmsComputeJob.h>
#include <OgreHlmsManager.h>
#include <OgreRoot.h>

#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>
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
/// (lightings) The bounce job's dispatches: each by the lighting's own output (its bound uav 0).
static const std::string kBounce = "VCT/LightVctBounceInject";
static std::set<const void *> gBounceOutputs;
static unsigned gBounceDispatches = 0;
static void dispatchHook(const Ogre::HlmsComputeJob *job)
{
    if (gChained) gChained(job);
    if (job->getNameStr() == kBounce) {
        ++gBounceDispatches;
        gBounceOutputs.insert(job->getNumUavUnits() ? static_cast<const void *>(job->getUavTexture(0)) : nullptr);
        return;
    }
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

/// The records of the jobs named `prefix`...: their input keys and their distinct program keys.
static void records(const std::string &prefix, std::set<std::pair<Ogre::uint64, Ogre::uint64>> &inputs,
                    std::set<std::pair<Ogre::uint64, Ogre::uint64>> &programs)
{
    Ogre::vector<Ogre::HlmsCompute::JahCodeRecordPtr>::type recs;
    gHc->getJahRecords(recs);
    inputs.clear();
    programs.clear();
    for (const auto &r : recs) {
        if (r->name.compare(0, prefix.size(), prefix) != 0) continue;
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

/// (lightings) A blocking engine's frames per scene: every cascade injects in the first 8 (engine.compute_switch_cached's
/// measure), the bounce after; the count is a bound of the script, the controls say the bounce ran.
static constexpr int kVctFrames = 24;
static const std::string kVct = "VCT/";

/// (lightings) A floor, a block and a sun under the VCT cascades with a bounce, in a synchronous offscreen view.
static Scene *vctScene(Engine *e, const char *name)
{
    View *v = e->createOffscreenView(name, 128, 128, Colour(0, 0, 0), OffscreenContract::Live);
    Scene *s = v ? e->createScene(name) : nullptr;
    if (!s) return nullptr;
    v->setAsyncShaders(false);
    v->setScene(s);
    s->setAmbient(Colour(0.2f, 0.2f, 0.2f), Colour(0.15f, 0.15f, 0.15f));
    const auto box = [s](const Vec3 &at, const Vec3 &size) {
        PbrParams p;
        p.albedo = Colour(0.6f, 0.6f, 0.6f);
        p.roughness = 0.8f;
        const NodeId n = s->createNode();
        if (!n || !s->attachMesh(n, s->createMesh(enginetest::unitCubeMesh()), s->createPbrMaterial(p))) return false;
        enginetest::poseRegistry()[s][n] = enginetest::NodePose{};
        enginetest::setNodePosition(s, n, at);
        enginetest::setNodeScale(s, n, size);
        return true;
    };
    GiParams gi;
    gi.mode = GiMode::Vct;
    gi.quality = GiQuality::High;
    gi.bounces = true;
    const bool built = box(Vec3(0.0f, -0.2f, 0.0f), Vec3(12.0f, 0.4f, 12.0f)) &&
                       box(Vec3(0.0f, 1.0f, 0.0f), Vec3(2.0f, 2.0f, 2.0f)) &&
                       enginetest::addDirectionalLight(s, Vec3(0.3f, -1.0f, 0.2f), 2.0f) != 0 &&
                       s->setGlobalIllumination(gi);
    if (!built) return nullptr;
    enginetest::testCameraLookAt(v, Vec3(0.0f, 6.0f, 6.0f), Vec3(0.0f, 0.0f, 0.0f));
    return s;
}

/// (lightings) What each input key was made of (the key hook, chained): a red names the read that split one program.
struct KeyMade { Ogre::Hlms::JahPropertyReads reads; std::map<Ogre::uint32, std::string> pieces; std::string rest; };
static std::map<std::pair<Ogre::uint64, Ogre::uint64>, KeyMade> gKeyReads;
static void (*gChainedKey)(const Ogre::HlmsCompute::JahKeyInputs &, Ogre::uint64[2]) = nullptr;
/// (readset) While set, every key is salted: a lookup the records cannot serve, for code already built.
static bool gSaltKeys = false;
static void keyHook(const Ogre::HlmsCompute::JahKeyInputs &in, Ogre::uint64 out[2])
{
    gChainedKey(in, out);
    if (gSaltKeys) out[0] ^= 0x5a17c0deu;
    KeyMade &m = gKeyReads[{ out[0], out[1] }];
    if (in.reads) m.reads = *in.reads;
    m.pieces.clear();
    for (const auto &c : *in.cppPieces) m.pieces[c.first.getU32Value()] = c.second;
    // the key's other inputs, by size and a digest each: the template, the piece files, the C++ pieces, the root layout
    char buf[160];
    std::snprintf(buf, sizeof buf, "T%zu/%zx F%zu C%zu L%zu/%zx", in.templateText->size(),
                  std::hash<std::string>()(*in.templateText), in.pieceFiles->size(), in.cppPieces->size(),
                  in.rootLayout->size(), std::hash<std::string>()(*in.rootLayout));
    m.rest = buf;
}

/// (lightings) Every program filed under more than one input key: its records and the reads their keys differ in.
static void printSplits()
{
    Ogre::vector<Ogre::HlmsCompute::JahCodeRecordPtr>::type recs;
    gHc->getJahRecords(recs);
    std::map<std::pair<Ogre::uint64, Ogre::uint64>, std::vector<Ogre::HlmsCompute::JahCodeRecordPtr>> byProgram;
    for (const auto &r : recs)
        if (r->name.compare(0, kVct.size(), kVct) == 0) byProgram[{ r->programKey[0], r->programKey[1] }].push_back(r);
    for (const auto &p : byProgram) {
        if (p.second.size() < 2u) continue;
        const KeyMade &first = gKeyReads[{ p.second[0]->inputKey[0], p.second[0]->inputKey[1] }];
        for (size_t i = 1; i < p.second.size(); ++i) {
            const KeyMade &other = gKeyReads[{ p.second[i]->inputKey[0], p.second[i]->inputKey[1] }];
            std::printf("    one program, two keys: '%s' (%zu reads; %s) and '%s' (%zu reads; %s)", p.second[0]->name.c_str(),
                        first.reads.size(), first.rest.c_str(), p.second[i]->name.c_str(), other.reads.size(),
                        other.rest.c_str());
            // name hash -> (its value, INT32_MIN absent at the start, INT32_MAX not read) in each key
            std::map<Ogre::uint32, std::pair<int, int>> diff;
            for (const auto &r : first.reads) diff.try_emplace(r.name, INT32_MAX, INT32_MAX).first->second.first = r.present ? r.value : INT32_MIN;
            for (const auto &r : other.reads) diff.try_emplace(r.name, INT32_MAX, INT32_MAX).first->second.second = r.present ? r.value : INT32_MIN;
            for (const auto &d : diff)
                if (d.second.first != d.second.second)
                    std::printf(" [0x%08x: %d vs %d]", d.first, d.second.first, d.second.second);
            // the C++ pieces the keys differ in: name hash -> its content in each ('-' none)
            std::map<Ogre::uint32, std::pair<std::string, std::string>> pdiff;
            for (const auto &c : first.pieces) pdiff.try_emplace(c.first, "-", "-").first->second.first = c.second;
            for (const auto &c : other.pieces) pdiff.try_emplace(c.first, "-", "-").first->second.second = c.second;
            for (const auto &d : pdiff)
                if (d.second.first != d.second.second)
                    std::printf(" {piece 0x%08x: '%s' vs '%s'}", d.first, d.second.first.c_str(), d.second.second.c_str());
            std::printf("\n");
        }
    }
}

/// (lightings) One scene's frames: its parses, the VCT records it filed and the bounce lightings it dispatched.
struct VctRun { unsigned long long parsed = 0; size_t records = 0, programs = 0, lightings = 0; unsigned bounces = 0; };
static VctRun runVct(Engine *e)
{
    std::set<std::pair<Ogre::uint64, Ogre::uint64>> in0, prog0, in1, prog1;
    records(kVct, in0, prog0);
    gBounceOutputs.clear();
    gBounceDispatches = 0;
    const unsigned long long parsed0 = e->published().shaders.computeParsedInFrame;
    enginetest::frames(e, kVctFrames);
    VctRun r;
    r.parsed = e->published().shaders.computeParsedInFrame - parsed0;
    records(kVct, in1, prog1);
    r.records = in1.size() - in0.size();
    for (const auto &p : prog1) r.programs += prog0.count(p) ? 0u : 1u;
    r.lightings = gBounceOutputs.size();
    r.bounces = gBounceDispatches;
    return r;
}

static int lightingsMain()
{
    std::printf("== engine.compute_key_lightings: N lightings of one size on a shared job are one parse\n");
    EngineConfig cfg = enginetest::testEngineConfig("test-compute-key-lightings-ogre.log",
                                                    enginetest::EngineOverrides().shaderCacheOff());
    std::string err;
    auto engine = Engine::create(cfg, err);
    CHECK(engine != nullptr, "engine created (%s)", err.c_str());
    if (!engine) return 1;
    Engine *e = engine.get();
    Scene *a = vctScene(e, "compute-lightings-a");
    CHECK(a != nullptr, "scene A: the VCT cascades with a bounce (%s)", e->lastError().c_str());
    if (!a) return 1;
    gHc = Ogre::Root::getSingleton().getHlmsManager()->getComputeHlms();
    CHECK(gHc != nullptr, "the compute Hlms");
    if (!gHc) return 1;
    gChained = Ogre::HlmsCompute::msJahDispatchHook;
    Ogre::HlmsCompute::msJahDispatchHook = &dispatchHook;
    gChainedKey = Ogre::HlmsCompute::msJahComputeKeyHook;
    CHECK(gChainedKey != nullptr, "the engine keys its compute records (msJahComputeKeyHook)");
    if (!gChainedKey) return 1;
    Ogre::HlmsCompute::msJahComputeKeyHook = &keyHook;
    const VctRun ra = runVct(e);
    std::printf("    scene A: %d frames; parsed %llu; VCT records filed %zu, their programs %zu; the bounce dispatched %u "
                "time(s) in %zu lighting(s)\n", kVctFrames, ra.parsed, ra.records, ra.programs, ra.bounces, ra.lightings);
    CHECK(ra.records >= 1u && ra.lightings >= 2u,
          "CONTROL: A parsed the VCT templates (%zu records) and dispatched the shared bounce job in %zu lightings (bar 2)",
          ra.records, ra.lightings);
    CHECK(ra.records == ra.programs, "(1) one parse per code: the VCT records filed in A (%zu) equal their programs (%zu)",
          ra.records, ra.programs);
    if (ra.records != ra.programs) printSplits();
    Scene *b = vctScene(e, "compute-lightings-b");
    CHECK(b != nullptr, "scene B: A's shape (%s)", e->lastError().c_str());
    if (!b) return 1;
    const VctRun rb = runVct(e);
    std::printf("    scene B: %d frames; parsed %llu; VCT records filed %zu; the bounce dispatched %u time(s) in %zu "
                "lighting(s)\n", kVctFrames, rb.parsed, rb.records, rb.bounces, rb.lightings);
    CHECK(rb.lightings >= 1u, "CONTROL: B dispatched the shared bounce job (%zu lightings)", rb.lightings);
    CHECK(rb.parsed == 0u && rb.records == 0u,
          "(2) B's lightings of A's shape parsed %llu template(s) and filed %zu VCT record(s) (bar 0, 0)", rb.parsed,
          rb.records);
    Ogre::HlmsCompute::msJahDispatchHook = gChained;
    Ogre::HlmsCompute::msJahComputeKeyHook = gChainedKey;
    enginetest::poseRegistry().erase(a);
    enginetest::poseRegistry().erase(b);
    std::printf("engine.compute_key_lightings: %s\n", failures ? "FAIL" : "PASS");
    return failures ? 1 : 0;
}

/// (readset) Every VCT program's records: does each record of one program carry the same read set?
struct ReadSets { size_t programs = 0, split = 0; };
static ReadSets readSetsByProgram()
{
    Ogre::vector<Ogre::HlmsCompute::JahCodeRecordPtr>::type recs;
    gHc->getJahRecords(recs);
    std::map<std::pair<Ogre::uint64, Ogre::uint64>, std::vector<Ogre::HlmsCompute::JahCodeRecordPtr>> byProgram;
    for (const auto &r : recs)
        if (r->name.compare(0, kVct.size(), kVct) == 0) byProgram[{ r->programKey[0], r->programKey[1] }].push_back(r);
    ReadSets s;
    s.programs = byProgram.size();
    for (const auto &p : byProgram) {
        bool same = true;
        for (const auto &r : p.second) same = same && r->readNames == p.second[0]->readNames;
        if (same) continue;
        ++s.split;
        std::printf("    one program, %zu records, read sets of", p.second.size());
        for (const auto &r : p.second) std::printf(" %zu", r->readNames.size());
        std::printf(" names ('%s')\n", p.second[0]->name.c_str());
    }
    return s;
}

static int readsetMain()
{
    std::printf("== engine.compute_readset_order: one program's read set is the same whatever the build order\n");
    EngineConfig cfg = enginetest::testEngineConfig("test-compute-readset-order-ogre.log",
                                                    enginetest::EngineOverrides().shaderCacheOff());
    std::string err;
    auto engine = Engine::create(cfg, err);
    CHECK(engine != nullptr, "engine created (%s)", err.c_str());
    if (!engine) return 1;
    Engine *e = engine.get();
    Scene *a = vctScene(e, "compute-readset");
    CHECK(a != nullptr, "the VCT cascades with a bounce (%s)", e->lastError().c_str());
    if (!a) return 1;
    gHc = Ogre::Root::getSingleton().getHlmsManager()->getComputeHlms();
    CHECK(gHc != nullptr, "the compute Hlms");
    if (!gHc) return 1;
    gChainedKey = Ogre::HlmsCompute::msJahComputeKeyHook;
    CHECK(gChainedKey != nullptr, "the engine keys its compute records (msJahComputeKeyHook)");
    if (!gChainedKey) return 1;
    Ogre::HlmsCompute::msJahComputeKeyHook = &keyHook;
    enginetest::frames(e, kVctFrames);
    // THE SECOND BUILD ORDER: the bounce job given a property its template never reads (a new permutation for the PSO
    // cache, the same code) while every key is salted (the chained hook: a lookup no record serves) - its next
    // dispatches parse and find their programs BUILT.
    Ogre::HlmsComputeJob *bounce = gHc->findComputeJob(kBounce.c_str());
    CHECK(bounce != nullptr, "the bounce job '%s'", kBounce.c_str());
    if (!bounce) return 1;
    std::set<std::pair<Ogre::uint64, Ogre::uint64>> in0, prog0, in1, prog1;
    records(kBounce, in0, prog0);
    bounce->setProperty("jah_readset_probe", 1);
    gSaltKeys = true;
    enginetest::frames(e, 4);
    gSaltKeys = false;
    Ogre::HlmsCompute::msJahComputeKeyHook = gChainedKey;
    records(kBounce, in1, prog1);
    size_t builtBefore = 0;
    for (const auto &k : in1)
        if (!in0.count(k)) builtBefore += 1;
    const ReadSets s = readSetsByProgram();
    std::printf("    the bounce: %zu record(s) before the probe, %zu after (%zu program(s) before, %zu after); VCT programs %zu, "
                "with a split read set %zu\n", in0.size(), in1.size(), prog0.size(), prog1.size(), s.programs, s.split);
    CHECK(builtBefore >= 1u && prog1.size() == prog0.size(),
          "CONTROL: the bounce parsed again under the new key (%zu new record(s)) and found its program built (programs "
          "%zu -> %zu)", builtBefore, prog0.size(), prog1.size());
    CHECK(s.split == 0u, "every VCT program's records carry one read set (%zu of %zu split)", s.split, s.programs);
    enginetest::poseRegistry().erase(a);
    std::printf("engine.compute_readset_order: %s\n", failures ? "FAIL" : "PASS");
    return failures ? 1 : 0;
}

int main(int argc, char **argv)
{
    if (argc > 1 && std::strcmp(argv[1], "lightings") == 0) return lightingsMain();
    if (argc > 1 && std::strcmp(argv[1], "readset") == 0) return readsetMain();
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
    records(kIbl, inputs0, programs0);
    const Run ra = runScene(e, a);
    records(kIbl, inputsA, programsA);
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
