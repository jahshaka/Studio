// engine.compile_reasons - THE COMPILE REPORT's CLASSIFIERS (SHADER-SYSTEM-1 stage 8; Shaders.h, CompileReasons.cpp).
// The fork records a compile's raw facts (its kind, the call's result, the driver's creation-feedback bits); the
// engine names them. THE LAWS, each its own case:
//   OUTCOME  a share is "shared" (no create); a deadline past is "deferred", never a miss; an error is "failed"; a
//            shader compile or an Hlms parse that ran is a "miss" (nothing served it); a pipeline WITHOUT the
//            driver's account (no extension, or the VALID bit clear) is "unknown", never a miss nor a hit; with it,
//            the cache-hit bit says "hit", its absence "miss".
//   REASON   a miss's: its layer stood -> "new"; nothing on disk -> "cold"; on disk but not taken -> "dropped";
//            any other outcome is its own reason.
//   LAYER    a shader's is the microcode layer, a parse's the hlms layer, a pipeline's the pipeline layer.
// CPU, no engine.
#include "jahshaka/engine/Shaders.h"

#include <cstdio>
#include <string>

using namespace jahshaka::engine;

namespace {
int failures = 0;
void expect(const char *what, const std::string &got, const char *want) {
    const bool ok = got == want;
    std::printf("%s %s: %s (want %s)\n", ok ? "ok  " : "FAIL", what, got.c_str(), want);
    if (!ok) ++failures;
}
// The fork's raw facts (OgreRenderSystem.h)
enum { Shader = 0, Parse = 1, Graphics = 2, Compute = 3, Ray = 4, Atom = 5 };
enum { Made = 0, Deferred = 1, Failed = 2, Shared = 3 };
enum { On = 1, Valid = 2, Hit = 4 };
}   // namespace

int main() {
    // OUTCOME
    expect("a compute share", compileOutcome(Compute, Shared, On | Valid | Hit), "shared");
    expect("a graphics create past its deadline", compileOutcome(Graphics, Deferred, On), "deferred");
    expect("a deadline past with no create asked", compileOutcome(Graphics, Deferred, 0), "deferred");
    expect("a failed ray create", compileOutcome(Ray, Failed, On | Valid), "failed");
    expect("a shader compiled", compileOutcome(Shader, Made, 0), "miss");
    expect("an Hlms parse", compileOutcome(Parse, Made, 0), "miss");
    expect("a pipeline with no extension", compileOutcome(Graphics, Made, 0), "unknown");
    expect("a pipeline whose feedback is not valid", compileOutcome(Atom, Made, On | Hit), "unknown");
    expect("a pipeline the cache served", compileOutcome(Compute, Made, On | Valid | Hit), "hit");
    expect("a pipeline the driver compiled", compileOutcome(Ray, Made, On | Valid), "miss");
    // REASON
    expect("a miss in a layer that stood", compileReason("miss", true, 4096), "new");
    expect("a miss with nothing on disk", compileReason("miss", false, 0), "cold");
    expect("a miss in a layer on disk but not taken", compileReason("miss", false, 4096), "dropped");
    expect("a hit's reason", compileReason("hit", true, 4096), "hit");
    expect("a share's reason", compileReason("shared", false, 0), "shared");
    expect("a deferred's reason", compileReason("deferred", true, 1), "deferred");
    expect("a failure's reason", compileReason("failed", true, 1), "failed");
    expect("an unknown's reason", compileReason("unknown", false, 0), "unknown");
    // LAYER and KIND
    expect("a shader's layer", compileLayerOf(Shader), "microcode");
    expect("a parse's layer", compileLayerOf(Parse), "hlms");
    expect("a graphics pipeline's layer", compileLayerOf(Graphics), "pipeline");
    expect("an atom pipeline's layer", compileLayerOf(Atom), "pipeline");
    expect("kind 4's name", compileKindName(Ray), "ray");
    std::printf("engine.compile_reasons: %s\n", failures ? ("FAILED (" + std::to_string(failures) + ")").c_str() : "PASSED");
    return failures ? 1 : 0;
}
