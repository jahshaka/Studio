#ifndef LIVECOMPILES_H
#define LIVECOMPILES_H

// A SHADER COMPILE THE USER WAITS FOR IS A DEFECT, AND IT IS SAID (SHADER-WARM-2).
//
// The owner's shape (2026-10-05, "the Unreal way"): the startup gate compiles the
// global set behind the splash; a project open compiles the project's set behind its
// dialog; after that, nothing compiles on the thread that draws. A compile that lands
// on the UI thread outside those windows froze the window for as long as glslang and
// spirv-opt took, and nothing used to name it — the owner's heartbeat lines said
// "(stage: -)".
//
// So the engine's running compile total is read at every FRAME (the one render loop,
// and the scripted frames that bypass it) and at every WINDOW BOUNDARY (an open's
// ledger beginning or ending, a Sanctioned scope — a compile dialog — opening or
// closing). Once the startup gate has armed it, whatever the total moved by outside a
// window is LIVE: logged as "[shader] ... a UI-thread compile is a defect", counted in
// app.shaderCache().liveCompiles (shader.live_compiles fails on it), and the heartbeat
// names a long gap that compiled ("stage: shader compilation (N)") instead of "-".
// Whatever it moved by inside a window is that window's, and is not counted.
//
// Header-only, UI-thread state, and it includes nothing of ours: the driver, the
// viewport's scripted frames, the heartbeat, the open ledger and the gate all reach it
// without a link dependency (a suite that compiles loadtimeline.cpp links nothing new).

#include <QtGlobal>

#include <atomic>
#include <chrono>
#include <functional>
#include <string>
#include <vector>

namespace livecompiles
{

struct State
{
    std::function<unsigned()> total;          ///< the engine's running compile total
    bool                      armed = false;  ///< the startup gate has returned
    int                       windows = 0;    ///< open sanctioned windows
    std::atomic<unsigned>     observed{ 0 };  ///< the total at the last check
    std::atomic<unsigned>     live{ 0 };      ///< compiles counted as live (defects)
    /// THE COMPILES A CHECK SAW MOVE (WINDOW-FREEZE): what the total moved by between two reads, a window's and a live
    /// one alike - never arm()'s first read, which is the startup gate's whole count (observed jumps from 0 to it). The
    /// heartbeat names a gap's compiles from this; reading `observed` it named every gap that spanned the gate's end
    /// "shader compilation (117)", the gate's own count.
    std::atomic<unsigned>     seen{ 0 };
    /// ASYNC-SHADERS-1: the editor's view compiles in the BACKGROUND outside a window
    /// (the engine's compile service; a placeholder draws until a shader lands). On for an
    /// interactive session, off for a scripted run (its frames are deterministic pictures)
    /// unless the script asks (app.setAsyncShaders).
    bool                      asyncPolicy = false;
    /// WHAT THE FRAMES HAD BUILT WHEN THE GATE RETURNED (SHADER-SYSTEM-1 stage 7a): the engine's in-frame running totals
    /// (AsyncShaderStats) at that moment, so a script reads what the editor's frames built since - its first act runs
    /// after the editor's first frames, never at the gate's end.
    struct GateEnd {
        unsigned long long graphicsBuiltInFrame = 0, graphicsCompiledInFrame = 0, lowLevelBuiltInFrame = 0,
                           computeParsedInFrame = 0, computePsoInFrame = 0;
        /// When the gate returned: the editor's first presented frame is said against it (the owner's rule - the
        /// editor shows its view AT ONCE).
        std::chrono::steady_clock::time_point at{};
        bool noted = false;
        /// THE CORE SET's RECORD (SHADER-SYSTEM-1 stage 7.2): the global pass ran (every launch with a library: the
        /// gate's `db`), and each core step in its order: its frames, the shaders it
        /// compiled, its wall ms (reported, never a law) and how it ENDED - "predicate" (the open's rule,
        /// services/openset.h), "bound" (its kPhaseFrames, LOUD) or "skipped" (the pass did not run).
        bool passRan = false;
        struct Phase {
            std::string name, ended;
            int frames = 0;
            unsigned compiled = 0;
            long long ms = 0;
        };
        std::vector<Phase> phases;
        /// The bar's values the splash received, in order (app/gateprogress.h: per kScale), each with the step's work
        /// remaining when it was shown.
        struct Progress {
            int value = 0;
            unsigned remaining = 0;
        };
        std::vector<Progress> progress;
        /// The editor's first presented frame, ms after the gate returned (the viewport's one read of it,
        /// enginesceneviewport.cpp); -1 = no window presented (a headless or offscreen boot).
        long long firstPresentMs = -1;
        /// THE WINDOW AT THE UI THREAD's FIRST TURN after the gate returned (SHADER-REDS-2: the editor shows at once):
        /// 1 shown, 0 not yet, -1 the loop has not turned. Every path shows the window before the loop turns; a wait
        /// for anything in between turns it first (QSplashScreen::finish waited out its 1-s bound for a window not
        /// shown yet, on every launch: REDS-C2 f763f003e).
        int windowAtFirstTurn = -1;
        /// THE GATE's WORST UI-THREAD GAP (WINDOW-FREEZE): the heartbeat's worst gap between its own ticks as the gate
        /// returned, the gap still running included - the window answering THROUGH THE GATE, read at its end, before
        /// anything after it (the editor's first entry) can stand the UI thread still. -1 = no heartbeat ran.
        double heartbeatMaxGapMs = -1.0;
    } gateEnd;
};

inline State &state()
{
    static State s;
    return s;
}

/// Reads the total and attributes whatever it moved by since the last read: to the
/// open window if there is one, else (once armed) to the live count, said in the log.
/// `where` names the site for the log line.
inline void check(const char *where)
{
    State &s = state();
    if (!s.total) return;
    const unsigned now = s.total();
    const unsigned before = s.observed.exchange(now, std::memory_order_relaxed);
    if (now > before) s.seen.fetch_add(now - before, std::memory_order_relaxed);
    if (now <= before || !s.armed || s.windows > 0) return;
    const unsigned n = now - before;
    s.live.fetch_add(n, std::memory_order_relaxed);
    qWarning("[shader] %u shader(s) compiled on the UI thread after the splash, outside a "
             "compile dialog (%s; %u this session) — a UI-thread compile is a defect "
             "(SHADER-WARM-2)",
             n, where, s.live.load(std::memory_order_relaxed));
}

/// The in-frame totals as the gate returned (State::gateEnd), and the record of them.
inline void noteGateEnd(const State::GateEnd &g) { state().gateEnd = g; state().gateEnd.noted = true; }
inline const State::GateEnd &gateEnd() { return state().gateEnd; }
/// The first present's ms, stored at the viewport's one read of it (USAGE-STATS-1 stage 2: the boot's record).
inline void noteFirstPresent(long long ms) { state().gateEnd.firstPresentMs = ms; }
/// Whether the main window was shown at the UI thread's first turn after the gate (main.cpp's one probe).
inline void noteFirstTurn(bool windowShown) { state().gateEnd.windowAtFirstTurn = windowShown ? 1 : 0; }

/// The startup gate is over. `total` reads the engine's running compile count; what the
/// gate built is the gate's.
inline void arm(std::function<unsigned()> total)
{
    State &s = state();
    s.total = std::move(total);
    s.observed.store(s.total ? s.total() : 0u, std::memory_order_relaxed);    s.armed = true;
}
inline bool armed() { return state().armed; }

/// THE COMPILE MODE OF THE EDITOR'S AND THE PLAYER'S VIEWS (ASYNC-SHADERS-1). Startup compiles BLOCKING (the
/// splash); after it a view compiles in the background and never freezes the window - an
/// interactive open included (SHADER-SYSTEM-1 7.1: the open's world compiles on the service
/// while its step draws frames; a compile window only names where a compile is counted). The
/// editor's viewport and the Player's view apply it to their views before the frames they draw.
inline void setAsyncPolicy(bool on) { state().asyncPolicy = on; }
inline bool asyncPolicy() { return state().asyncPolicy; }
inline bool asyncNow()
{
    const State &s = state();
    return s.asyncPolicy && s.armed;
}

/// A window in which compiling on the UI thread is the contract (a compile dialog is up,
/// an open is in flight). Entering it settles what came before; leaving it keeps what
/// it built as its own.
inline void enterWindow() { check("before a compile window"); ++state().windows; }
inline void leaveWindow()
{
    State &s = state();
    if (s.windows > 0) --s.windows;
    if (s.windows == 0 && s.total) {
        const unsigned now = s.total();
        const unsigned before = s.observed.exchange(now, std::memory_order_relaxed);
        if (now > before) s.seen.fetch_add(now - before, std::memory_order_relaxed);   // the window's, seen
    }
}
inline bool inWindow() { return state().windows > 0; }

class Sanctioned
{
public:
    Sanctioned() { enterWindow(); }
    ~Sanctioned() { leaveWindow(); }
    Sanctioned(const Sanctioned &) = delete;
    Sanctioned &operator=(const Sanctioned &) = delete;
};

/// Live compiles counted this session.
inline unsigned live() { return state().live.load(std::memory_order_relaxed); }
/// The compiles the checks saw move, arm()'s baseline never among them (the heartbeat's namer compares it tick to tick).
inline unsigned seen() { return state().seen.load(std::memory_order_relaxed); }

}  // namespace livecompiles

#endif // LIVECOMPILES_H
