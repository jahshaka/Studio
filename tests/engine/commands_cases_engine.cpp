// script.commands - THE ENGINE FAMILY's CASES (SCRIPT-IN-ENGINE-1 stage 2; test_script_commands.cpp runs them, in its
// fixed order): the engine-wide commands' declared domains refused by name on the null engine, every engine-wide one
// refused for an OUTSIDE client (Commands::engineWide) and reaching the engine otherwise, the answers' tables in order
// and round-tripping, and what the headless engine answers (each case prints what it read); engine.frames' keep-going poll
// at each frame boundary (MCP-ON-HOST-1 stage 3: a caller's cancel).
#include "script_commands.h"
#include "script/records_engine.h"
#include "jahshaka/engine/Lights.h"

#include <cstdio>
#include <utility>
#include <vector>

namespace scriptcommands {

void casesEngine(Fixture &f)
{
    // 1. THE ANSWERS' TABLES
    {
        std::string w1, w2;
        TextureMemoryEntry t;
        t.name = "a"; t.resource = "b.png"; t.width = 2; t.height = 3; t.depth = 4; t.slices = 5; t.mipmaps = 6; t.msaa = 4;
        t.format = "PFG_RGBA8"; t.bytes = 1ull << 40; t.renderTarget = true; t.uav = true; t.manual = true; t.pooled = true;
        t.residency = "Resident";
        ValidationStatus v;
        v.requested = true; v.active = true; v.layers = {"libVkLayer_khronos_validation.so"}; v.drawEntry = "x";
        const auto trip = [](const auto &in) {
            std::decay_t<decltype(in)> back;
            std::string why;
            return Record<std::decay_t<decltype(in)>>::table().fromValue(toValue(in), back, "", why) && toValue(back) == toValue(in);
        };
        check(Record<TextureMemoryEntry>::table().inOrder(w1) && Record<ValidationStatus>::table().inOrder(w2) &&
                  trip(TextureMemoryEntry()) && trip(t) && trip(ValidationStatus()) && trip(v),
              "TextureMemoryEntry and ValidationStatus: their tables in declaration order, their defaults and filled values "
              "round-trip" + w1 + w2);
        // THE COMPILE REPORT's four (SHADER-SYSTEM-1 stage 8)
        std::string w3, w4, w5, w6;
        CompileReport rep;
        rep.feedback = true; rep.cap = 4096; rep.dropped = 7;
        CompileEntry e;
        e.name = "100000003PixelShader_ps"; e.kind = "graphics"; e.outcome = "miss"; e.layer = "pipeline"; e.reason = "cold";
        e.thread = "frameGraphics"; e.inFrame = true; e.ms = 1.5; e.hostMs = 1.75; e.startMs = 250.0; e.aheadId = 3;
        e.vsKey = "00000000000000ab"; e.psKey = "00000000000000cd";
        rep.entries = {e, CompileEntry()};
        CompileTotal tot;
        tot.kind = "ray"; tot.outcome = "hit"; tot.count = 28; tot.ms = 0.5; tot.hostMs = 0.75;
        rep.totals = {tot};
        CompileLayerRead l;
        l.layer = "microcode"; l.bytes = 1ull << 33; l.readMs = 2.5; l.loadMs = 3.5; l.loaded = true;
        rep.layers = {l, CompileLayerRead()};
        check(Record<CompileEntry>::table().inOrder(w3) && Record<CompileTotal>::table().inOrder(w4) &&
                  Record<CompileLayerRead>::table().inOrder(w5) && Record<CompileReport>::table().inOrder(w6) &&
                  trip(CompileReport()) && trip(rep) && trip(e) && trip(tot) && trip(l),
              "CompileReport, CompileEntry, CompileTotal and CompileLayerRead: their tables in declaration order, their "
              "defaults and filled values round-trip" + w3 + w4 + w5 + w6);
    }

    // 2. THE DECLARED DOMAINS (no engine) and THE TEST DOOR shut
    {
        const struct { Result r; const char *text; } refused[] = {
            {f.none.call("engine.shaders.flushCache", {Value(-1)}), "engine.shaders.flushCache: budgetMs -1 is outside 0..60000 ms"},
            {f.none.call("engine.shaders.flushCache", {Value(70000)}), "budgetMs 70000 is outside 0..60000 ms"},
            {f.none.call("engine.display.setPeriod", {Value(-0.5)}), "seconds -0.5 is outside >= 0 s"},
            {f.none.call("engine.publishRenderStats", {Value(-1)}), "frames -1 is outside 0..1000000 frames"},
            {f.none.call("engine.publishShadowStatus", {Value(2.5)}), "frames must be an integer"},
            {f.none.call("engine.shaders.placeholdersOnly", {Value(true)}),
             "engine.shaders.placeholdersOnly: a test door: this host was not started with --test-doors"},
            {f.none.call("engine.rayQuery", {Value(1)}), "engine.rayQuery"},
        };
        std::string missed;
        for (const auto &x : refused)
            if (!failedWith(x.r, x.text)) missed += "\n      " + std::string(x.text) + " <- " + x.r.message;
        check(missed.empty(), "the engine-wide commands refuse their declared domains by name, the placeholders' door shut "
                              "without --test-doors" + missed);
    }

    // 3. AN ENGINE-WIDE COMMAND IS REFUSED FOR AN OUTSIDE CLIENT, by name, before the engine is asked; THE CONTROL: the
    //    same call in a host that serves no outside client reaches the engine (absent here: "did not start")
    {
        const struct { const char *name; Value::Array args; } wide[] = {
            {"engine.shaders.wait", {}}, {"engine.shaders.saveCache", {}}, {"engine.shaders.flushCache", {Value(0)}},
            {"engine.shaders.prepareRays", {}},
            {"engine.display.setPeriod", {Value(1.0 / 60.0)}}, {"engine.takeLastError", {}},
            {"engine.publishRenderStats", {Value(2)}}, {"engine.publishShadowStatus", {Value(2)}}};
        std::string missed;
        int refusedHere = 0, reached = 0;
        for (const auto &w : wide) {
            const Result out = f.outside.call(w.name, w.args), in = f.none.call(w.name, w.args);
            if (failedWith(out, std::string(w.name) + ": engine-wide: this host serves an outside client")) ++refusedHere;
            else missed += "\n      " + std::string(w.name) + " <- " + out.message;
            if (in.message.find("the engine did not start") != std::string::npos) ++reached;
        }
        check(missed.empty() && reached == int(sizeof wide / sizeof wide[0]),
              "every engine-wide setter (" + std::to_string(refusedHere) + ") is refused for an outside client; THE CONTROL: "
              "each reaches the engine in a host that serves none (" + std::to_string(reached) + ")" + missed);
    }

    // 3b. THE PLACEHOLDERS' DOOR: a TEST door AND engine-wide - an outside client is refused it with the doors open
    //     (Options::outsideClient and the test doors are independent); a door-open host's own call acts (below)
    {
        Host::Options o;
        o.outsideClient = true;
        Host outsideDoors(o);
        outsideDoors.setConsole([](const std::string &) {});
        registerEngineCommands(outsideDoors, nullptr, "no engine: an outside client with the test doors open", true);
        const Result r = outsideDoors.call("engine.shaders.placeholdersOnly", {Value(true)});
        check(failedWith(r, "engine.shaders.placeholdersOnly: engine-wide: this host serves an outside client"),
              "engine.shaders.placeholdersOnly is refused for an outside client WITH the test doors open (" + r.message + ")");
    }

    // 4. ON THE HEADLESS ENGINE
    if (!f.engine) {
        check(false, "the engine family's headless cases need the headless engine");
        return;
    }
    Host &h = f.headless;
    const Result wait = h.call("engine.shaders.wait", {});
    const Result progress = h.call("engine.shaders.progress", {});
    const Result save = h.call("engine.shaders.saveCache", {});
    const Result flush = h.call("engine.shaders.flushCache", {Value(0)});
    const Result rays = h.call("engine.shaders.prepareRays", {});
    const Result period = h.call("engine.display.setPeriod", {Value(1.0 / 90.0)});
    const Result stats = h.call("engine.publishRenderStats", {Value(2)});
    const Result shadow = h.call("engine.publishShadowStatus", {Value(2)});
    const Result rq = h.call("engine.rayQuery", {});
    const Result mem = h.call("engine.textureMemory", {});
    const Result val = h.call("engine.validation", {});
    const Result report = h.call("engine.shaders.compileReport", {});
    std::printf("Q: engine.shaders.compileReport on the headless engine: %s (cap %lld, %zu entries, %zu layers)\n",
                report.status == Status::Ok ? "ok" : report.message.c_str(),
                report.value["cap"].kind() == Kind::Int ? (long long)report.value["cap"].asInt() : -1ll,
                report.value["entries"].kind() == Kind::Array ? report.value["entries"].asArray().size() : 0,
                report.value["layers"].kind() == Kind::Array ? report.value["layers"].asArray().size() : 0);
    check(report.status == Status::Ok && report.value["cap"] == Value(4096) &&
              report.value["entries"].kind() == Kind::Array && report.value["totals"].kind() == Kind::Array &&
              report.value["layers"].kind() == Kind::Array,
          "engine.shaders.compileReport answers the headless engine's report: {cap 4096, entries, totals, layers}");
    std::printf("Q: the headless engine's engine-wide commands: wait %s, progress %s, saveCache %s, flushCache %s, rayQuery %s, "
                "textureMemory %s (%zu), validation %s\n", wait.status == Status::Ok ? "ok" : wait.message.c_str(),
                progress.status == Status::Ok ? "ok" : progress.message.c_str(), save.value == Value(true) ? "true" : "false",
                flush.value == Value(true) ? "true" : "false",
                rq.status == Status::Ok ? ("{available " + std::string(rq.value["available"] == Value(true) ? "true" : "false") +
                                           ", why '" + (rq.value["why"].kind() == Kind::String ? rq.value["why"].asString()
                                                                                                : std::string("?")) + "'}").c_str()
                                        : rq.message.c_str(),
                mem.status == Status::Ok ? "ok" : mem.message.c_str(), mem.value.kind() == Kind::Array ? mem.value.asArray().size() : 0,
                val.status == Status::Ok ? "ok" : val.message.c_str());
    check(wait.status == Status::Ok && progress.status == Status::Ok && progress.value["compiled"].kind() == Kind::Int &&
              progress.value["expected"].kind() == Kind::Int && save.status == Status::Ok && flush.value == Value(true) &&
              rays.status == Status::Ok && period.status == Status::Ok && stats.status == Status::Ok &&
              shadow.status == Status::Ok && rq.value["available"] == Value(false) &&
              rq.value["why"] == Value(std::string("headless")) && val.value["requested"].kind() == Kind::Bool &&
              val.value["active"] == Value(false),
          "the engine-wide commands act on the headless engine: the shaders' wait, progress {compiled, fromCache, expected}, "
          "save, an idle writer's flush (true), the ray pipelines (a no-op), the display period, both subscriptions; the "
          "NULL render system traces no rays - engine.rayQuery {available false, why \"headless\"}: never the rays-less "
          "device's refusal - and runs no validation layer (false)");
    // THE SINK IS TAKEN AND CLEARED: drained first (whatever an earlier case left), then a refusal that WRITES it
    // (OgreDecals.cpp:418, "setDecal: unknown node"): the take answers exactly its words, a second take answers ""
    Scene *sc = f.engine->createScene("q-engine-sink");
    h.call("engine.takeLastError", {});
    const bool refusedNow = !sc->setDecal(NodeId(0xFFFFFF), DecalDesc{});
    const Result take1 = h.call("engine.takeLastError", {}), take2 = h.call("engine.takeLastError", {});
    f.engine->destroyScene(sc);
    const std::string said = take1.value.kind() == Kind::String ? take1.value.asString() : take1.message;
    check(refusedNow && said.find("setDecal: unknown node") != std::string::npos && take2.value == Value(""),
          "engine.takeLastError answers the engine's last refusal (" + said + ") and clears it: the second take answers \"\"");
    // THE CANCEL POLL (MCP-ON-HOST-1 stage 3; engine.frames, commands_engine.cpp): the keep-going hook is asked at each
    // frame boundary - a hook that answers false once `done` reaches 3 stops engine.frames(10) there, by name, having seen
    // done = 0, 1, 2, 3 of 10; the hook is REMOVED after (the fixture's host is shared by the families after this one)
    {
        std::vector<std::pair<double, double>> saw;
        h.setKeepGoing([&saw](double done, double total) {
            saw.emplace_back(done, total);
            return done < 3;
        });
        const Result cancelled = h.call("engine.frames", {Value(10)});
        h.setKeepGoing(nullptr);
        const std::vector<std::pair<double, double>> want{{0, 10}, {1, 10}, {2, 10}, {3, 10}};
        check(failedWith(cancelled, "engine.frames: cancelled at frame 3 of 10") && saw == want,
              "engine.frames polls the keep-going hook at each frame boundary: cancelled at frame 3 of 10 (" +
                  cancelled.message + "), the hook asked " + std::to_string(saw.size()) + " times (THE CONTROL: > 0), "
                  "done = 0, 1, 2, 3 of 10");
    }
    // THE PLACEHOLDERS' DOOR ACTS in a door-open host (on, then back off: it is engine-wide and outlives the host)
    {
        Host run;
        run.setConsole([](const std::string &) {});
        makeEngineCommands(run, f.engine, "", true);
        const Result on = run.call("engine.shaders.placeholdersOnly", {Value(true)});
        const Result off = run.call("engine.shaders.placeholdersOnly", {Value(false)});
        check(on.status == Status::Ok && off.status == Status::Ok,
              "engine.shaders.placeholdersOnly acts in a host with the test doors open (on, then off): " + on.message + off.message);
    }
}

}  // namespace scriptcommands
