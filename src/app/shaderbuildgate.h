#ifndef SHADERBUILDGATE_H
#define SHADERBUILDGATE_H

// The startup shader build happens BEHIND THE LAUNCH SCREEN. Always.
//
// Owner decision, 2026-09-04: "shader building at startup must happen behind
// the startup screen, even incremental rebuilds", with a countdown on the
// splash. The rationale is not cosmetic — the open.responsive gate's warm
// budget has about 6 ms of headroom, and shader compilation racing that budget
// inside the live window is a flake generator. Moving the whole burst in front
// of the window removes the race instead of tuning it.
//
// WHAT THIS IS (SHADER-SYSTEM-1 stage 7.2). After MainWindow is constructed (which starts the engine, creates the
// views and registers the Hlms) but before the splash is dismissed, the gate draws its own frames on a small view that
// stands in for the editor's window - the window's events pumped between them - and builds THE CORE SET, a constant
// list of five steps (shaderbuildgate.cpp, CoreStep): the window's chain, overlay and cover; the sky's environment;
// the placeholders of every tier; the editor's helpers; the recorder's view. Each step ends on the open's predicate
// (services/openset.h) or its bound; everything else streams after the splash (a world's own shaders behind its
// open's step, the GI's compute set and the ray pipelines in the frames that ask for them).
//
//   first-ever launch : the five steps, behind the splash.
//   warm launch       : the five steps again, over the warm cache: the global pass (3-5) runs on every launch
//                       (SHADER-REDS: a pipeline object is the process's own; the warm-pass record is never read).
//
// The splash says "Preparing shaders — N of M", the whole gate's landed of requested (the owner's wording,
// 2026-11-29), its bar the whole gate's progress, (step index + landed / total) / n, never back and never 0 while work
// remains (app/gateprogress.h). The record -
// the steps, how each ended, the bar's values - is app.asyncShaders().atGate (services/livecompiles.h, GateEnd).

#include "services/livecompiles.h"   // GateEnd: the core set's record

#include <QtGlobal>

class QApplication;
class QString;
class VersionSplashScreen;
class Database;

/// Pumps the event loop until the startup shader build settles. Returns the
/// number of shaders built or served (0 when no engine is running — headless
/// runs return immediately). Safe to call when the cache is disabled: the
/// counters run regardless, and the gate simply waits for the same burst.
/// `db` is the library the templates' documents are built against (their floors
/// wear the shipped, BAKED cube); null skips the core world (steps 3-5). `record` receives the core set's record
/// (GateEnd::passRan, phases, progress).
unsigned holdSplashForShaderBuild(QApplication &app, VersionSplashScreen &splash, Database *db,
                                  livecompiles::State::GateEnd &record);

/// THE STARTUP PASS's KEY, NO DEVICE (SHADER-SYSTEM-1 stage 6a): the pass's code id (JAH_STARTUP_PASS_CODE_ID: its
/// sources, the engine's build id and its ray SPIR-V's id), the staged media by content (jahshaka::engine::mediaDigest) and
/// the shader cache's build terms (jahshaka::engine::shaderIdentity().fingerprint) - CONTENT only. The pass writes it
/// into warm-pass.key once it completes (the gate never reads it: the pass runs on every launch); a driver or a card is
/// no term of it (the cache drops the layers those move).
QString startupPassKey(const QString &mediaDigest);

/// `Jahshaka --print-shader-identity`: prints, one `<name> <value>` line each, the engine's identity lines
/// (jahshaka::engine::shaderIdentityText: `shader-identity 1`, the four layer keys, `cache`, `engine`, `ray-spirv`, `media`,
/// `engine-identity`), then the app's own: `pass-code`, `pass-sources` (the pass's own closure without the engine's terms:
/// the warm-up's key, TEST-COST-1 stage A) and `identity <startupPassKey>` (exactly what the pass writes into
/// warm-pass.key) - for the binary's own `mediaDir`. No window, no engine, no GPU (main.cpp proves it: exit 3 when a Vulkan driver is
/// mapped). Returns the exit code (0).
int printShaderIdentity(const QString &mediaDir);

#endif // SHADERBUILDGATE_H
